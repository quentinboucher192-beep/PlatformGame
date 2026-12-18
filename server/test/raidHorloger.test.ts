// Raid 2 « L'HORLOGER » (docs/HORLOGER.md, raidHorloger.ts): reserved to the administrators' tests (never published), so
// its events are written straight in the database here. The Dôme (six worlds in the order of the hours, the Serre, the Glacier, the
// Forge, the Ruines and the Archives open, the others closed with their reason, the final route sealed), entering a world (my group's own instance, the relay's level
// and hash), the reports « mission » (the instance's consensus, once for the whole event, who took part, refused before its
// ambushes, a minority refused), the world repaired told once, its boss's shared health (only once repaired, in its arena,
// the largest part per instance, its fall once for every group).

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import {
    BOSS_UNITS,
    HORLOGER,
    HORLOGER_MINUTES,
    HORLOGER_PUBLIC,
    HORLOGER_REVISION,
    WORLD_CATALOGS,
    bossState,
    missionsOf,
    repairLockOpen,
    repairOf,
    repairedIn,
    worldCatalog,
} from "../src/raidHorlogerCatalog";
import { bossReportProblem, fallenCount, innommeState, worldBossPackFor, worldMasks } from "../src/raidHorloger";
import { catalogById, doneOf, levelHashOf, lockOpenIn, maskOfIds, outcomeOf, reachableIn, stateMaskOf, type Catalog } from "../src/raidMap";
import { timesOf } from "../src/raids";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";
const EMBLEM = { shape: "star", primary: "#FFD27A", secondary: "#a66bff" };
const iso = (minutes: number) => new Date(Date.now() + minutes * 60000).toISOString();
const H1 = "0123456789abcdef";
const H2 = "fedcba9876543210";
const TICK = 150000;
const SERRE = worldCatalog("horloger_serre")!;
const missions = missionsOf(SERRE);
const ambushes = SERRE.objectives.filter((o) => o.role === "ambush");
const boss = SERRE.objectives.find((o) => o.role === "gigaboss")!;
const arena = SERRE.zones.find((z) => z.boss)!.id;
const maskOf = (ids: string[]) => maskOfIds(SERRE as unknown as Catalog, ids);
const GLACIER = worldCatalog("horloger_glacier")!;
const glacierMask = (ids: string[]) => maskOfIds(GLACIER as unknown as Catalog, ids);

async function clan(tag: string, n: number) {
    const chief = await registerPlayer(`${tag}Chef`);
    const r = await api("POST", `${V}/clans`, { token: chief.token, body: { name: `Clan ${tag}`, tag, motto: "Ensemble.", emblem: EMBLEM, join_policy: "open" } });
    expect(r.status, JSON.stringify(r.body)).toBe(201);
    const id = r.body.data.clan.id as string;
    const players = [chief];
    for (let i = 1; i < n; ++i) {
        const p = await registerPlayer(`${tag}Mem${i}`);
        expect((await api("POST", `${V}/clans/${id}/join`, { token: p.token, body: {} })).status).toBe(200);
        players.push(p);
    }
    return { id, tag, players };
}

/** An event of the Horloger running, published by the test (the game never publishes one), its clans registered. */
async function horlogerEvent(clans: { id: string; players: TestPlayer[] }[], published = true): Promise<string> {
    const id = crypto.randomUUID();
    const now = new Date().toISOString();
    await env.DB.prepare(
        `INSERT INTO raid_events (id, kind, raid, format, clan_id, starts_at, lock_minutes, lock_at, ends_at, registration_open, capacity, clan_capacity, difficulty, rewards_text, published_at, created_at, updated_at)
         VALUES (?1, 'world', 'horloger', 'standard', NULL, ?2, 30, ?3, ?4, 1, 0, 50, 3, '', ?5, ?6, ?6)`,
    )
        .bind(id, iso(-30), iso(-60), iso(90), published ? now : null, now)
        .run();
    let k = 0;
    for (const c of clans) {
        await env.DB.prepare("INSERT INTO raid_clan_entries (event_id, clan_id, registered_by, leader_id, instructions, created_at, updated_at) VALUES (?1, ?2, ?3, ?3, '', ?4, ?4)")
            .bind(id, c.id, c.players[0]!.id, now)
            .run();
        for (const p of c.players)
            await env.DB.prepare("INSERT INTO raid_registrations (event_id, player_id, clan_id, created_at) VALUES (?1, ?2, ?3, ?4)")
                .bind(id, p.id, c.id, new Date(Date.now() - 60000 + ++k * 10).toISOString())
                .run();
    }
    return id;
}

async function accept(ev: string, objective: string) {
    await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
        .bind(ev, SERRE.id, objective, new Date().toISOString())
        .run();
}

/** A clan's group in the Serre: joined through the Dôme's route, its players seated and active. */
async function serreInstance(ev: string, c: { players: TestPlayer[] }) {
    const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_serre/join`, { token: c.players[0]!.token, body: {} });
    expect(j.status, JSON.stringify(j.body)).toBe(200);
    const inst = j.body.data.instance.id as string;
    await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3 WHERE id = ?1").bind(inst, iso(-25), c.players.length).run();
    let seat = 0;
    for (const p of c.players)
        await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 0)")
            .bind(inst, p.id, seat++, iso(-25))
            .run();
    const send = (p: TestPlayer, body: Record<string, unknown>) =>
        api("POST", `${V}/raids/instances/${inst}/reports`, { token: p.token, body: { zone: 1, tick: TICK, hash: H1, ...body } });
    return { inst, send, join: j };
}

const SEATS3 = [1, 1, 0, 0, 0, 0, 0, 0];

describe("raid 2: L'Horloger", () => {
    it("its catalog: six worlds in the order of the hours, the Serre's missions weigh 100, its portal and boss follow the repair", () => {
        expect(HORLOGER.worlds.map((w) => w.hour)).toEqual([2, 4, 6, 8, 10, 12]);
        expect(HORLOGER.worlds.filter((w) => w.open).map((w) => w.id)).toEqual(["horloger_serre", "horloger_glacier", "horloger_forge", "horloger_ruines", "horloger_archives", "horloger_cadran"]);
        for (const w of HORLOGER.worlds.filter((x) => !x.open)) expect(w.reason.length).toBeGreaterThan(10);
        expect(WORLD_CATALOGS.map((c) => c.id)).toEqual(["horloger_serre", "horloger_glacier", "horloger_forge", "horloger_ruines", "horloger_archives", "horloger_cadran"]);
        expect(HORLOGER_PUBLIC).toBe(true);
        expect(HORLOGER_MINUTES).toBe(120);
        expect(missions.length).toBeGreaterThanOrEqual(4);
        expect(new Set(missions.map((m) => m.mission))).toEqual(new Set(["carry", "wind", "hold", "defend"]));
        expect(missions.reduce((n, m) => n + (m.weight ?? 0), 0)).toBe(100);
        expect(ambushes.length).toBeGreaterThan(0);
        // Every mission waits for ambushes of its world (the gates between it and the well), all of them known.
        for (const m of missions) {
            expect(m.ambushes?.length ?? 0).toBeGreaterThan(0);
            for (const a of m.ambushes!) expect(ambushes.some((x) => x.id === a)).toBe(true);
        }
        // Repair: the weights of the missions done; the portal (lock « repair ») with every mission AND every ambush.
        expect(repairOf(SERRE, 0)).toBe(0);
        const allMissions = maskOf(missions.map((m) => m.id));
        expect(repairOf(SERRE, allMissions)).toBe(100);
        expect(repairedIn(SERRE, allMissions)).toBe(true);
        expect(repairLockOpen(SERRE, allMissions)).toBe(false);
        const everything = maskOf([...missions, ...ambushes].map((o) => o.id));
        expect(repairLockOpen(SERRE, everything)).toBe(true);
        expect(lockOpenIn(SERRE as unknown as Catalog, "repair", everything)).toBe(true);
        expect(reachableIn(SERRE as unknown as Catalog, allMissions)[arena]).toBeFalsy();
        expect(reachableIn(SERRE as unknown as Catalog, everything)[arena]).toBe(true);
        expect(bossState(SERRE, allMissions)).toBe("endormi");
        expect(bossState(SERRE, everything)).toBe("eveille");
        expect(bossState(SERRE, everything | maskOf([boss.id]))).toBe("tombe");
        // A world is a branch of the same format: the relay's level and its hash (the Horloger's revision).
        expect(catalogById("horloger_serre")?.id).toBe("horloger_serre");
        expect(levelHashOf(catalogById("horloger_serre")!)).toBe(`${SERRE.revision}.${HORLOGER_REVISION}`);
        // Two hours, whatever its format.
        const t = timesOf(Date.parse("2027-01-01T20:00:00Z"), 30, "court", "horloger");
        expect(t.ends_at).toBe("2027-01-01T22:00:00.000Z");
    });

    it("le Glacier de Demain: its catalog of the same format — four kinds of missions weighing 100, each after its ambushes, its portal and its guardian (the Frost Colossus) following the repair", () => {
        expect(GLACIER.id).toBe("horloger_glacier");
        expect(GLACIER.gigaboss).toBe("Le Colosse de givre");
        const gm = missionsOf(GLACIER);
        const ga = GLACIER.objectives.filter((o) => o.role === "ambush");
        const gb = GLACIER.objectives.find((o) => o.role === "gigaboss")!;
        expect(gb.id).toBe("glacier_colosse");
        expect(gm.length).toBe(11);
        expect(ga.length).toBe(10);
        expect(new Set(gm.map((m) => m.mission))).toEqual(new Set(["carry", "wind", "hold", "defend"]));
        expect(gm.reduce((n, m) => n + (m.weight ?? 0), 0)).toBe(100);
        for (const m of gm) {
            expect(m.ambushes?.length ?? 0).toBeGreaterThan(0);
            for (const a of m.ambushes!) expect(ga.some((x) => x.id === a)).toBe(true);
        }
        const allMissions = glacierMask(gm.map((m) => m.id));
        const everything = glacierMask([...gm, ...ga].map((o) => o.id));
        expect(repairOf(GLACIER, allMissions)).toBe(100);
        expect(repairLockOpen(GLACIER, allMissions)).toBe(false);
        expect(repairLockOpen(GLACIER, everything)).toBe(true);
        expect(bossState(GLACIER, allMissions)).toBe("endormi");
        expect(bossState(GLACIER, everything)).toBe("eveille");
        expect(bossState(GLACIER, everything | glacierMask([gb.id]))).toBe("tombe");
        // Its own relay's hash: its world's revision with the Horloger's (an instance never mixes two maps).
        expect(levelHashOf(catalogById("horloger_glacier")!)).toBe(`${GLACIER.revision}.${HORLOGER_REVISION}`);
        // No mission or objective id shared with the Serre (one state per world, its bits its own).
        const serreIds = new Set(SERRE.objectives.map((o) => o.id));
        for (const o of GLACIER.objectives) expect(serreIds.has(o.id)).toBe(false);
    });

    it("le Glacier de Demain: entering gives my group's own instance of the Glacier, its guardian asleep until it is repaired", async () => {
        const a = await clan("GLAC", 3);
        const ev = await horlogerEvent([a]);
        const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_glacier/join`, { token: a.players[0]!.token, body: {} });
        expect(j.status, JSON.stringify(j.body)).toBe(200);
        expect(j.body.data.instance).toMatchObject({ branch: "horloger_glacier", level: "raid:horloger_glacier", group: 1, clan_tag: "GLAC" });
        const dome = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token });
        expect(dome.status).toBe(200);
        expect(dome.body.data.my).toMatchObject({ world: "horloger_glacier", group: 1 });
        const glacier = dome.body.data.worlds.find((w: { part: string }) => w.part === "horloger_glacier");
        expect(glacier.boss.state).toBe("endormi");
    });

    it("complete (2.135): the administrators' publication publishes it, its Dôme then answers its players", async () => {
        const a = await clan("PUBL", 1);
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(a.players[0]!.id).run();
        const ev = await horlogerEvent([a], false);
        await env.DB.prepare("UPDATE raid_events SET starts_at = ?2, lock_at = ?3, ends_at = ?4 WHERE id = ?1").bind(ev, iso(600), iso(570), iso(720)).run();
        const r = await api("POST", `${V}/admin/raids/${ev}/publish`, { token: a.players[0]!.token, body: {} });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        expect((await env.DB.prepare("SELECT published_at FROM raid_events WHERE id = ?1").bind(ev).first<{ published_at: string | null }>())?.published_at).not.toBeNull();
        // Published: its Dôme answers its registered players.
        expect((await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token })).status).toBe(200);
    });

    it("the Dôme: six worlds, the Serre open at 0 %, the others closed with their reason, the final route sealed", async () => {
        const a = await clan("DOME", 2);
        const ev = await horlogerEvent([a]);
        const r = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[1]!.token });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        const d = r.body.data;
        expect(d.minutes).toBe(120);
        expect(d.worlds.map((w: { part: string }) => w.part)).toEqual(HORLOGER.worlds.map((w) => w.part));
        const serre = d.worlds[0];
        expect(serre).toMatchObject({ part: "horloger_serre", open: true, repair: 0, groups: 0, mine: false });
        expect(serre.boss).toEqual({ name: "Le Jardinier", state: "endormi", health: BOSS_UNITS });
        expect(serre.missions.length).toBe(missions.length);
        expect(serre.missions.every((m: { done: boolean; by: string }) => !m.done && m.by === "")).toBe(true);
        // Le Glacier de Demain, open too (its map and its guardian, the Frost Colossus); la Forge en Boucle, les Ruines
        // d'Aethra, les Archives Figées and le Cadran Central (their own tests below).
        const glacier = d.worlds[1];
        expect(glacier).toMatchObject({ part: "horloger_glacier", open: true, repair: 0, groups: 0, mine: false });
        expect(glacier.boss).toEqual({ name: "Le Colosse de givre", state: "endormi", health: BOSS_UNITS });
        expect(glacier.missions.length).toBe(missionsOf(GLACIER).length);
        for (const w of d.worlds.slice(2)) {
            if (w.part === "horloger_forge" || w.part === "horloger_ruines" || w.part === "horloger_archives" || w.part === "horloger_cadran") continue; // their own tests below
            expect(w.open).toBe(false);
            expect(w.reason).toBeTruthy();
        }
        expect(d.final).toMatchObject({ id: "horloger_montee", open: false, fallen: 0, total: 6 });
        expect(d.innomme.open).toBe(false);
        expect(d.my).toMatchObject({ registered: true, clan_tag: "DOME", world: null });
        // A stranger: nothing.
        const s = await registerPlayer("DomeInconnu");
        expect((await api("GET", `${V}/raids/events/${ev}/horloger`, { token: s.token })).status).toBe(404);
    });

    it("entering: the Serre gives my group's own instance and its relay; a closed world, the final route and Asterion's route refuse", async () => {
        const a = await clan("ENTR", 3);
        const ev = await horlogerEvent([a]);
        const tok = a.players[0]!.token;
        // A world still closed (the first one, whichever it is as the worlds open one after another).
        const shut = HORLOGER.worlds.find((w) => !w.open);
        if (shut) {
            const closed = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/${shut.id}/join`, { token: tok, body: {} });
            expect(closed.status).toBe(409);
            expect(closed.body.error.code).toBe("WORLD_CLOSED");
        }
        const final = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_montee/join`, { token: tok, body: {} });
        expect(final.status).toBe(409);
        expect(final.body.error.code).toBe("HORLOGER_FINAL_SEALED");
        expect((await api("POST", `${V}/raids/events/${ev}/horloger/worlds/nulle_part/join`, { token: tok, body: {} })).status).toBe(404);
        const asterion = await api("POST", `${V}/raids/events/${ev}/join`, { token: tok, body: {} });
        expect(asterion.status).toBe(409);
        expect(asterion.body.error.code).toBe("HORLOGER_DOME");
        // A stranger to the event: refused.
        const s = await registerPlayer("EntrInconnu");
        expect((await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_serre/join`, { token: s.token, body: {} })).status).toBe(403);

        const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_serre/join`, { token: tok, body: {} });
        expect(j.status, JSON.stringify(j.body)).toBe(200);
        expect(j.body.data.instance).toMatchObject({ branch: "horloger_serre", level: "raid:horloger_serre", group: 1, clan_tag: "ENTR" });
        expect(j.body.data.instance.hash).toBe(`${SERRE.revision}.${HORLOGER_REVISION}.d3`);
        // The same group: the same instance, whoever of it enters; one instance per group and world.
        const j2 = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_serre/join`, { token: a.players[2]!.token, body: {} });
        expect(j2.body.data.instance.id).toBe(j.body.data.instance.id);
        const n = await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_instances WHERE event_id = ?1").bind(ev).first<{ n: number }>();
        expect(n?.n).toBe(1);
        // Groups of 8 full (a clan of 8 plays together): the ninth registered opens group 2, its own copy of the world.
        for (let k = 0; k < 6; ++k) {
            const p = await registerPlayer(`EntrPlus${k}`);
            expect((await api("POST", `${V}/clans/${a.id}/join`, { token: p.token, body: {} })).status).toBe(200);
            await env.DB.prepare("INSERT INTO raid_registrations (event_id, player_id, clan_id, created_at) VALUES (?1, ?2, ?3, ?4)").bind(ev, p.id, a.id, iso(-1 + k / 100)).run();
            a.players.push(p);
        }
        const eighth = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_serre/join`, { token: a.players[7]!.token, body: {} });
        expect(eighth.body.data.instance).toMatchObject({ id: j.body.data.instance.id, group: 1 });
        const ninth = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_serre/join`, { token: a.players[8]!.token, body: {} });
        expect(ninth.status, JSON.stringify(ninth.body)).toBe(200);
        expect(ninth.body.data.instance.group).toBe(2);
        expect(ninth.body.data.instance.id).not.toBe(j.body.data.instance.id);
        const dome = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: tok });
        expect(dome.body.data.my).toMatchObject({ world: "horloger_serre", group: 1, instance_id: j.body.data.instance.id });
        expect(dome.body.data.worlds[0].mine).toBe(true);
    });

    it("a mission: by the instance's majority, once for every group, who took part kept; never before its ambushes", async () => {
        const a = await clan("MISS", 3);
        const b = await clan("AUTB", 2);
        const ev = await horlogerEvent([a, b]);
        const A = await serreInstance(ev, a);
        const m = missions.find((x) => x.mission === "wind")!;
        // Before the ambushes it waits for: refused.
        const early = await A.send(a.players[0]!, { kind: "mission", objective: m.id, seats: SEATS3 });
        expect(early.body.data.status).toBe("rejected");
        expect(early.body.data.reason).toContain("embuscades");
        // An ambush reported as a mission, a mission reported as an objective: refused.
        const amb = m.ambushes![0]!;
        expect((await A.send(a.players[0]!, { kind: "mission", objective: amb, seats: SEATS3 })).body.data.reason).toContain("pas une mission");
        expect((await A.send(a.players[0]!, { kind: "objective", objective: m.id })).body.data.reason).toContain("« mission »");
        // Without its seats: refused (400).
        expect((await A.send(a.players[0]!, { kind: "mission", objective: m.id })).status).toBe(400);
        // Its ambushes: this instance's own acceptances count (two of three agree on each).
        for (const id of m.ambushes!) {
            expect((await A.send(a.players[0]!, { kind: "objective", objective: id, tick: TICK - 1000 })).body.data.status).toBe("pending");
            expect((await A.send(a.players[1]!, { kind: "objective", objective: id, tick: TICK - 1000 })).body.data.status).toBe("accepted");
        }
        const first = await A.send(a.players[0]!, { kind: "mission", objective: m.id, seats: SEATS3 });
        expect(first.body.data.status).toBe("pending");
        const second = await A.send(a.players[1]!, { kind: "mission", objective: m.id, seats: SEATS3 });
        expect(second.body.data.status).toBe("accepted");
        // The third says otherwise: minority, refused.
        const third = await A.send(a.players[2]!, { kind: "mission", objective: m.id, seats: [1, 1, 1, 0, 0, 0, 0, 0] });
        expect(third.body.data.status).toBe("rejected");
        // Who took part: the seats at 1 (seat 0 and 1), not the third.
        const who = (await env.DB.prepare("SELECT player_id, seat FROM horloger_mission_players WHERE event_id = ?1 AND mission_id = ?2 ORDER BY seat").bind(ev, m.id).all<{ player_id: string; seat: number }>()).results;
        expect(who).toEqual([
            { player_id: a.players[0]!.id, seat: 0 },
            { player_id: a.players[1]!.id, seat: 1 },
        ]);
        // Counted for the world: every relay gives it; the Dôme says who.
        expect((await stateMaskOf(env.DB, ev, SERRE.id)) & (1 << m.index)).not.toBe(0);
        const dome = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        const dm = dome.body.data.worlds[0].missions.find((x: { id: string }) => x.id === m.id);
        expect(dm).toMatchObject({ done: true, by: "[MISS]·1" });
        expect(dome.body.data.worlds[0].repair).toBe(repairOf(SERRE, maskOf([m.id])));
        // Another clan's group does it too: accepted for its instance, never counted twice nor credited to it.
        const B = await serreInstance(ev, b);
        for (const p of b.players) expect((await B.send(p, { kind: "mission", objective: m.id, seats: [1, 1, 0, 0, 0, 0, 0, 0], hash: H2 })).status).toBe(200);
        const rows = await env.DB.prepare("SELECT COUNT(*) AS n FROM horloger_mission_players WHERE event_id = ?1 AND mission_id = ?2").bind(ev, m.id).first<{ n: number }>();
        expect(rows?.n).toBe(2);
        const counted = await env.DB.prepare("SELECT instance_id FROM raid_branch_objectives WHERE event_id = ?1 AND objective_id = ?2").bind(ev, m.id).first<{ instance_id: string }>();
        expect(counted?.instance_id).toBe(A.inst);
    });

    it("the world repaired: told once; its boss wakes, its shared health falls once for every group", async () => {
        const a = await clan("REPA", 2);
        const b = await clan("REPB", 2);
        const ev = await horlogerEvent([a, b]);
        const A = await serreInstance(ev, a);
        const B = await serreInstance(ev, b);
        for (const o of ambushes) await accept(ev, o.id);
        // The boss sleeps: no part of its health before the repair, nor outside its arena.
        expect((await A.send(a.players[0]!, { kind: "world_boss", zone: arena, damage: 1000 })).body.data.reason).toContain("réparé");
        const [last, ...rest] = [...missions].reverse();
        for (const o of rest) await accept(ev, o.id);
        const mid = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token });
        expect(mid.body.data.worlds[0].repair).toBe(100 - (last!.weight ?? 0));
        expect(mid.body.data.worlds[0].boss.state).toBe("endormi");
        // The last mission, by the instance's majority: the world repaired, journaled and told once.
        for (const p of a.players) await A.send(p, { kind: "mission", objective: last!.id, seats: [1, 1, 0, 0, 0, 0, 0, 0] });
        for (const p of b.players) await B.send(p, { kind: "mission", objective: last!.id, seats: [1, 1, 0, 0, 0, 0, 0, 0] });
        const repairs = await env.DB.prepare("SELECT instance_id FROM horloger_world_repairs WHERE event_id = ?1").bind(ev).all<{ instance_id: string }>();
        expect(repairs.results).toEqual([{ instance_id: A.inst }]);
        const told = await env.DB.prepare("SELECT COUNT(*) AS n FROM notifications WHERE player_id = ?1 AND data LIKE '%horloger_world_repaired%'").bind(b.players[1]!.id).first<{ n: number }>();
        expect(told?.n).toBe(1);
        const after = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token });
        expect(after.body.data.worlds[0].repair).toBe(100);
        expect(after.body.data.worlds[0].boss.state).toBe("eveille");
        // Outside its arena: refused.
        expect((await A.send(a.players[0]!, { kind: "world_boss", zone: 1, damage: 1000 })).body.data.status).toBe("rejected");
        // Never by an objective report: a game cannot make the guardian fall without its shared health.
        const giga = SERRE.objectives.find((o) => o.role === "gigaboss")!;
        for (const p of a.players) {
            const r = await A.send(p, { kind: "objective", objective: giga.id, zone: giga.zone });
            expect(r.body.data.status).toBe("rejected");
            expect(r.body.data.reason).toContain("vie partagée");
        }
        expect((await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token })).body.data.worlds[0].boss.state).toBe("eveille");
        // Each instance's part by its majority, the largest kept; the relay gives the others' part.
        for (const p of a.players) expect((await A.send(p, { kind: "world_boss", zone: arena, damage: 6000 })).status).toBe(200);
        for (const p of a.players) await A.send(p, { kind: "world_boss", zone: arena, damage: 4000, tick: TICK + 10 });
        const kept = await env.DB.prepare("SELECT damage FROM horloger_boss_damage WHERE instance_id = ?1").bind(A.inst).first<{ damage: number }>();
        expect(kept?.damage).toBe(6000);
        expect((await worldBossPackFor(env.DB, ev, SERRE.id, B.inst)) & 0xffff).toBe(6000);
        expect((await worldBossPackFor(env.DB, ev, SERRE.id, A.inst)) & 0xffff).toBe(0);
        const half = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token });
        expect(half.body.data.worlds[0].boss).toMatchObject({ state: "eveille", health: BOSS_UNITS - 6000 });
        // The other group's part reaches its whole health: it falls once, for everyone.
        for (const p of b.players) await B.send(p, { kind: "world_boss", zone: arena, damage: 4500, hash: H2 });
        const falls = await env.DB.prepare("SELECT instance_id FROM horloger_boss_falls WHERE event_id = ?1").bind(ev).all<{ instance_id: string }>();
        expect(falls.results).toEqual([{ instance_id: B.inst }]);
        expect((await stateMaskOf(env.DB, ev, SERRE.id)) & (1 << boss.index)).not.toBe(0);
        const fallen = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        expect(fallen.body.data.worlds[0].boss).toMatchObject({ state: "tombe", health: 0 });
        expect(fallen.body.data.final).toMatchObject({ open: false, fallen: 1 });
        // Frozen once fallen: a late part changes nothing.
        const late = await A.send(a.players[0]!, { kind: "world_boss", zone: arena, damage: 9000, tick: TICK + 20 });
        expect(late.body.data.status).toBe("frozen");
        expect((await worldBossPackFor(env.DB, ev, SERRE.id, A.inst)) >>> 16 & 0xff).toBe(5);
    });

    it("an Asterion branch refuses the Horloger's reports", async () => {
        const a = await clan("ASTE", 1);
        const ev = await horlogerEvent([a]);
        const A = await serreInstance(ev, a);
        await env.DB.prepare("UPDATE raid_instances SET branch = 'asterion_bras_droit' WHERE id = ?1").bind(A.inst).run();
        const r = await A.send(a.players[0]!, { kind: "mission", objective: missions[0]!.id, seats: SEATS3 });
        expect(r.body.data.status).toBe("rejected");
    });
});

// La Forge en Boucle (docs/HORLOGER.md « La Forge en Boucle »): its catalog generated with the Serre's (raidHorloger.json), the
// Dôme, entering it, its missions, and its guardian, the Forgeron-fourneau, whose rewind never makes a part go down: the
// server keeps the largest part each instance reported (the game reports only what no rewind can take back).
const FORGE = worldCatalog("horloger_forge")!;
const forgeMissions = missionsOf(FORGE);
const forgeAmbushes = FORGE.objectives.filter((o) => o.role === "ambush");
const forgeBoss = FORGE.objectives.find((o) => o.role === "gigaboss")!;
const forgeArena = FORGE.zones.find((z) => z.boss)!.id;
const forgeMask = (ids: string[]) => maskOfIds(FORGE as unknown as Catalog, ids);

async function forgeInstance(ev: string, c: { players: TestPlayer[] }) {
    const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_forge/join`, { token: c.players[0]!.token, body: {} });
    expect(j.status, JSON.stringify(j.body)).toBe(200);
    const inst = j.body.data.instance.id as string;
    await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3 WHERE id = ?1").bind(inst, iso(-25), c.players.length).run();
    let seat = 0;
    for (const p of c.players)
        await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 0)")
            .bind(inst, p.id, seat++, iso(-25))
            .run();
    const send = (p: TestPlayer, body: Record<string, unknown>) =>
        api("POST", `${V}/raids/instances/${inst}/reports`, { token: p.token, body: { zone: 1, tick: TICK, hash: H1, ...body } });
    return { inst, send, join: j };
}

async function acceptForge(ev: string, objective: string) {
    await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
        .bind(ev, FORGE.id, objective, new Date().toISOString())
        .run();
}

describe("raid 2: L'Horloger, la Forge en Boucle", () => {
    it("its catalog: open at 6, its eleven missions of four kinds weigh 100, each after its ambushes; its portal and its guardian follow its repair", () => {
        const w = HORLOGER.worlds.find((x) => x.part === "horloger_forge")!;
        expect(w).toMatchObject({ hour: 6, open: true, reason: "", boss_enemy: "forgeron_fourneau" });
        expect(FORGE.revision).toBe(2);  // 2: its arena and vestiaire of the board (HORLOGER_REVISION 3)
        expect(FORGE.gigaboss).toBe("Le Forgeron-fourneau");
        expect(forgeMissions.length).toBe(11);
        expect(new Set(forgeMissions.map((m) => m.mission))).toEqual(new Set(["carry", "wind", "hold", "defend"]));
        expect(forgeMissions.reduce((n, m) => n + (m.weight ?? 0), 0)).toBe(100);
        expect(forgeAmbushes.length).toBe(10);
        for (const m of forgeMissions) {
            expect(m.ambushes?.length ?? 0).toBeGreaterThan(0);
            for (const a of m.ambushes!) expect(forgeAmbushes.some((x) => x.id === a)).toBe(true);
        }
        expect(forgeBoss.id).toBe("forge_forgeron");
        const allMissions = forgeMask(forgeMissions.map((m) => m.id));
        const everything = forgeMask([...forgeMissions, ...forgeAmbushes].map((o) => o.id));
        expect(repairOf(FORGE, allMissions)).toBe(100);
        expect(repairLockOpen(FORGE, allMissions)).toBe(false);
        expect(repairLockOpen(FORGE, everything)).toBe(true);
        expect(reachableIn(FORGE as unknown as Catalog, everything)[forgeArena]).toBe(true);
        expect(bossState(FORGE, everything)).toBe("eveille");
        expect(bossState(FORGE, everything | forgeMask([forgeBoss.id]))).toBe("tombe");
        expect(levelHashOf(catalogById("horloger_forge")!)).toBe(`${FORGE.revision}.${HORLOGER_REVISION}`);
        // Never the same ids as the Serre's: each world its own state.
        for (const o of FORGE.objectives) expect(SERRE.objectives.some((x) => x.id === o.id)).toBe(false);
    });

    it("the Dôme shows it open at 0 %, its guardian asleep; entering gives my group's own instance in it", async () => {
        const a = await clan("FORG", 2);
        const ev = await horlogerEvent([a]);
        const r = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[1]!.token });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        const forge = r.body.data.worlds.find((w: { part: string }) => w.part === "horloger_forge");
        expect(forge).toMatchObject({ open: true, repair: 0, groups: 0, mine: false });
        expect(forge.boss).toEqual({ name: "Le Forgeron-fourneau", state: "endormi", health: BOSS_UNITS });
        expect(forge.missions.length).toBe(forgeMissions.length);
        const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_forge/join`, { token: a.players[0]!.token, body: {} });
        expect(j.status, JSON.stringify(j.body)).toBe(200);
        expect(j.body.data.instance).toMatchObject({ branch: "horloger_forge", level: "raid:horloger_forge", group: 1, clan_tag: "FORG" });
        expect(j.body.data.instance.hash).toBe(`${FORGE.revision}.${HORLOGER_REVISION}.d3`);
        // Its Serre instance is another one (a group, a world, an instance).
        const s2 = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_serre/join`, { token: a.players[0]!.token, body: {} });
        expect(s2.body.data.instance.id).not.toBe(j.body.data.instance.id);
    });

    it("a Forge mission by the instance's majority, never before its ambushes; never counted for the Serre", async () => {
        const a = await clan("FMIS", 3);
        const ev = await horlogerEvent([a]);
        const A = await forgeInstance(ev, a);
        const m = forgeMissions.find((x) => x.mission === "hold")!;
        expect((await A.send(a.players[0]!, { kind: "mission", objective: m.id, seats: SEATS3 })).body.data.status).toBe("rejected");
        for (const id of m.ambushes!) await acceptForge(ev, id);
        expect((await A.send(a.players[0]!, { kind: "mission", objective: m.id, seats: SEATS3 })).body.data.status).toBe("pending");
        expect((await A.send(a.players[1]!, { kind: "mission", objective: m.id, seats: SEATS3 })).body.data.status).toBe("accepted");
        expect((await stateMaskOf(env.DB, ev, FORGE.id)) & (1 << m.index)).not.toBe(0);
        expect(await stateMaskOf(env.DB, ev, SERRE.id)).toBe(0);
        // A Serre mission reported in the Forge: refused.
        expect((await A.send(a.players[0]!, { kind: "mission", objective: missions[0]!.id, seats: SEATS3 })).body.data.status).toBe("rejected");
    });

    it("its guardian: the largest part of each instance kept (a rewound smith never lowers a part), its fall once for every group", async () => {
        const a = await clan("FBOA", 2);
        const b = await clan("FBOB", 2);
        const ev = await horlogerEvent([a, b]);
        const A = await forgeInstance(ev, a);
        const B = await forgeInstance(ev, b);
        for (const o of [...forgeAmbushes, ...forgeMissions]) await acceptForge(ev, o.id);
        const dome = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token });
        expect(dome.body.data.worlds.find((w: { part: string }) => w.part === "horloger_forge").boss.state).toBe("eveille");
        // Never by an objective report.
        for (const p of a.players) expect((await A.send(p, { kind: "objective", objective: forgeBoss.id, zone: forgeBoss.zone })).body.data.status).toBe("rejected");
        // A part, then a smaller one (as a client that would report its health after a rewind): the largest stays.
        for (const p of a.players) expect((await A.send(p, { kind: "world_boss", zone: forgeArena, damage: 3000 })).status).toBe(200);
        for (const p of a.players) await A.send(p, { kind: "world_boss", zone: forgeArena, damage: 2000, tick: TICK + 10 });
        const kept = await env.DB.prepare("SELECT damage FROM horloger_boss_damage WHERE instance_id = ?1").bind(A.inst).first<{ damage: number }>();
        expect(kept?.damage).toBe(3000);
        expect((await worldBossPackFor(env.DB, ev, FORGE.id, B.inst)) & 0xffff).toBe(3000);
        // Its health in the Dôme: what every instance took, never more than its whole.
        const mid = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        expect(mid.body.data.worlds.find((w: { part: string }) => w.part === "horloger_forge").boss).toMatchObject({ state: "eveille", health: BOSS_UNITS - 3000 });
        // The other group's part reaches its whole health: it falls once, for everyone; the Serre's guardian still sleeps.
        for (const p of b.players) await B.send(p, { kind: "world_boss", zone: forgeArena, damage: 7000, hash: H2 });
        const falls = await env.DB.prepare("SELECT instance_id, world FROM horloger_boss_falls WHERE event_id = ?1").bind(ev).all<{ instance_id: string; world: string }>();
        expect(falls.results.map((f) => f.instance_id)).toEqual([B.inst]);
        expect((await stateMaskOf(env.DB, ev, FORGE.id)) & (1 << forgeBoss.index)).not.toBe(0);
        const fallen = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        expect(fallen.body.data.worlds.find((w: { part: string }) => w.part === "horloger_forge").boss).toMatchObject({ state: "tombe", health: 0 });
        expect(fallen.body.data.worlds[0].boss.state).toBe("endormi");
        expect(fallen.body.data.final).toMatchObject({ open: false, fallen: 1 });
    });
});

describe("raid 2: L'Horloger, la Montée vers l'atelier et l'Innommé", () => {
    const FINAL = worldCatalog("horloger_montee")!;
    const finalArena = FINAL.zones.find((z) => z.boss)!.id;
    const innomme = FINAL.objectives.find((o) => o.role === "gigaboss")!;
    const sixMapped = WORLD_CATALOGS.length >= HORLOGER.worlds.length;

    /** Every objective of a world accepted (repaired, its guardian fallen) and its repair at `minute` (the order of repair). */
    async function fallenWorld(ev: string, c: (typeof WORLD_CATALOGS)[number], minute: number) {
        for (const o of c.objectives)
            await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
                .bind(ev, c.id, o.id, iso(minute))
                .run();
        await env.DB.prepare("INSERT OR IGNORE INTO horloger_world_repairs (event_id, world, instance_id, repaired_at) VALUES (?1, ?2, NULL, ?3)").bind(ev, c.id, iso(minute)).run();
    }

    /** A clan's group on the final route: joined through the Dôme's route, its players seated and active. */
    async function finalInstance(ev: string, c: { players: TestPlayer[] }) {
        const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_montee/join`, { token: c.players[0]!.token, body: {} });
        expect(j.status, JSON.stringify(j.body)).toBe(200);
        const inst = j.body.data.instance.id as string;
        await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3 WHERE id = ?1").bind(inst, iso(-25), c.players.length).run();
        let seat = 0;
        for (const p of c.players)
            await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 0)")
                .bind(inst, p.id, seat++, iso(-25))
                .run();
        const send = (p: TestPlayer, body: Record<string, unknown>) =>
            api("POST", `${V}/raids/instances/${inst}/reports`, { token: p.token, body: { zone: finalArena, tick: TICK, hash: H1, ...body } });
        return { inst, send, join: j };
    }

    it("its catalog: apart from the six worlds (never a guardian counted), two zones — the climb without ambush, the workshop's arena — and l'Innommé's objective", () => {
        expect(HORLOGER.final).toMatchObject({ id: "horloger_montee", dir: "montee", open: true });
        expect(WORLD_CATALOGS.some((c) => c.id === FINAL.id)).toBe(false);
        expect(catalogById(FINAL.id)?.id).toBe(FINAL.id);
        expect(FINAL.zones.map((z) => z.id)).toEqual([1, 2]);
        expect(FINAL.objectives.filter((o) => o.role === "ambush")).toEqual([]);
        expect(FINAL.objectives.filter((o) => o.role === "mission")).toEqual([]);
        expect(innomme).toMatchObject({ zone: finalArena, role: "gigaboss" });
        // Its objective done never counts as a guardian fallen.
        const masks = worldMasks(new Map([[FINAL.id, new Set([innomme.id])]]));
        expect(fallenCount(masks)).toBe(0);
        expect(innommeState(masks, 1 << innomme.index)).toBe("repousse");
        expect(innommeState(masks, 0)).toBe("scelle");
        // Its reports: in its arena, only once the six guardians fell, at a pace a group keeps.
        expect(bossReportProblem(FINAL, finalArena, 0, 1000, TICK, false)).toContain("scellé");
        expect(bossReportProblem(FINAL, 1, 0, 1000, TICK, true)).toContain("pas dans cette zone");
        expect(bossReportProblem(FINAL, finalArena, 0, 1000, TICK, true)).toBe("");
        expect(bossReportProblem(FINAL, finalArena, 0, BOSS_UNITS, 120, true)).toContain("impossibles");
        // Its fall is the raid's victory (written once for everyone), as the Cœur's for Asterion.
        expect(outcomeOf({ ends_at: iso(60) }, new Date().toISOString(), new Map([[FINAL.id, new Set([innomme.id])]]), null).id).toBe("victoire");
        expect(outcomeOf({ ends_at: iso(-1) }, new Date().toISOString(), new Map(), null).id).toBe("defaite_temps");
    });

    it("sealed until the six guardians fell: the Dôme says so, entering is refused, the order of repair follows the server's repairs", async () => {
        const a = await clan("SCEL", 2);
        const ev = await horlogerEvent([a]);
        // Two worlds repaired, the Glacier first: the order of l'Innommé's phases.
        await fallenWorld(ev, GLACIER, -20);
        await fallenWorld(ev, SERRE, -10);
        const d = (await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token })).body.data;
        expect(d.order).toEqual(["horloger_glacier", "horloger_serre"]);
        expect(d.final).toMatchObject({ id: "horloger_montee", open: false, fallen: 2, total: 6, groups: 0, mine: false });
        expect(d.innomme).toMatchObject({ open: false, state: "scelle", health: BOSS_UNITS });
        const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_montee/join`, { token: a.players[0]!.token, body: {} });
        expect(j.status).toBe(409);
        expect(j.body.error.code).toBe("HORLOGER_FINAL_SEALED");
        expect(j.body.error.message).toContain("2 / 6");
        expect(j.body.error.message).not.toContain("prochaine version");
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_instances WHERE event_id = ?1").bind(ev).first<{ n: number }>())?.n).toBe(0);
    });

    // Once the six worlds have their maps (the next steps of the raid), the whole end: open, entered, fought by every group.
    it.skipIf(!sixMapped)("the six guardians fallen: the route opens, each group's own instance with the order of repair; l'Innommé's health shared, pushed back once for everyone", async () => {
        const a = await clan("FINA", 2);
        const b = await clan("FINB", 2);
        const ev = await horlogerEvent([a, b]);
        // Repaired in the reverse order of the hours (le Cadran first).
        const ordered = [...WORLD_CATALOGS].reverse();
        for (let k = 0; k < ordered.length; ++k) await fallenWorld(ev, ordered[k]!, -30 + k);
        const order = ordered.map((c) => HORLOGER.worlds.findIndex((w) => w.id === c.id));
        const d = (await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token })).body.data;
        expect(d.final).toMatchObject({ open: true, fallen: 6 });
        expect(d.innomme).toMatchObject({ open: true, state: "ouvert", health: BOSS_UNITS });
        expect(d.order).toEqual(ordered.map((c) => c.id));
        const A = await finalInstance(ev, a);
        const B = await finalInstance(ev, b);
        expect(A.join.body.data.instance).toMatchObject({ branch: "horloger_montee", level: "raid:horloger_montee", group: 1, order });
        expect(B.inst).not.toBe(A.inst);
        // Its shared health: the largest part of each instance kept, the others' part given by the relay.
        for (const p of a.players) expect((await A.send(p, { kind: "world_boss", damage: 6000 })).status).toBe(200);
        for (const p of a.players) await A.send(p, { kind: "world_boss", damage: 3000, tick: TICK + 10 });
        expect((await env.DB.prepare("SELECT damage FROM horloger_boss_damage WHERE instance_id = ?1").bind(A.inst).first<{ damage: number }>())?.damage).toBe(6000);
        expect((await worldBossPackFor(env.DB, ev, FINAL.id, B.inst)) & 0xffff).toBe(6000);
        const mid = (await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token })).body.data;
        expect(mid.innomme).toMatchObject({ state: "ouvert", health: BOSS_UNITS - 6000 });
        expect(mid.final).toMatchObject({ groups: 2, mine: true });
        // Never by an objective report.
        for (const p of a.players) expect((await A.send(p, { kind: "objective", objective: innomme.id })).body.data.status).toBe("rejected");
        // The other group's part reaches its whole health: pushed back once, for everyone; the raid won.
        for (const p of b.players) await B.send(p, { kind: "world_boss", damage: 4500, hash: H2 });
        const falls = await env.DB.prepare("SELECT instance_id FROM horloger_boss_falls WHERE event_id = ?1 AND world = ?2").bind(ev, FINAL.id).all<{ instance_id: string }>();
        expect(falls.results).toEqual([{ instance_id: B.inst }]);
        expect((await stateMaskOf(env.DB, ev, FINAL.id)) & (1 << innomme.index)).not.toBe(0);
        const told = await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_world_journal WHERE event_id = ?1 AND code = 'horloger_innomme_pushed'").bind(ev).first<{ n: number }>();
        expect(told?.n).toBe(1);
        const after = (await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token })).body.data;
        expect(after.innomme).toMatchObject({ state: "repousse", health: 0 });
        expect(outcomeOf({ ends_at: iso(60) }, new Date().toISOString(), await doneOf(env.DB, ev), null).id).toBe("victoire");
        // Frozen once pushed back; nobody enters any more.
        expect((await A.send(a.players[0]!, { kind: "world_boss", damage: 9000, tick: TICK + 20 })).body.data.status).toBe("frozen");
        const late = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_montee/join`, { token: a.players[1]!.token, body: {} });
        expect(late.status).toBe(409);
        expect(late.body.error.code).toBe("HORLOGER_INNOMME_PUSHED");
    });
});

// Les Ruines d'Aethra (docs/HORLOGER.md « Les Ruines d'Aethra et leur gardien, le Pèlerin »): its catalog generated with the
// others (raidHorloger.json), the Dôme, entering it, its missions, and its guardian, the Pèlerin, whose annulation takes the
// players back to where they were and never its health: a part reported is never lowered, its fall once for every group.
const RUINES = worldCatalog("horloger_ruines")!;
const ruinesMissions = missionsOf(RUINES);
const ruinesAmbushes = RUINES.objectives.filter((o) => o.role === "ambush");
const ruinesBoss = RUINES.objectives.find((o) => o.role === "gigaboss")!;
const ruinesArena = RUINES.zones.find((z) => z.boss)!.id;
const ruinesMask = (ids: string[]) => maskOfIds(RUINES as unknown as Catalog, ids);

async function ruinesInstance(ev: string, c: { players: TestPlayer[] }) {
    const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_ruines/join`, { token: c.players[0]!.token, body: {} });
    expect(j.status, JSON.stringify(j.body)).toBe(200);
    const inst = j.body.data.instance.id as string;
    await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3 WHERE id = ?1").bind(inst, iso(-25), c.players.length).run();
    let seat = 0;
    for (const p of c.players)
        await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 0)")
            .bind(inst, p.id, seat++, iso(-25))
            .run();
    const send = (p: TestPlayer, body: Record<string, unknown>) =>
        api("POST", `${V}/raids/instances/${inst}/reports`, { token: p.token, body: { zone: 1, tick: TICK, hash: H1, ...body } });
    return { inst, send, join: j };
}

async function acceptRuines(ev: string, objective: string) {
    await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
        .bind(ev, RUINES.id, objective, new Date().toISOString())
        .run();
}

describe("raid 2: L'Horloger, les Ruines d'Aethra", () => {
    it("its catalog: open at 8, its eleven missions of four kinds weigh 100, each after its ambushes; its portal and its guardian follow its repair", () => {
        const w = HORLOGER.worlds.find((x) => x.part === "horloger_ruines")!;
        expect(w).toMatchObject({ hour: 8, open: true, reason: "", boss_enemy: "pelerin" });
        expect(RUINES.revision).toBe(2);  // 2: its arena and vestiaire of the board (HORLOGER_REVISION 3)
        expect(RUINES.gigaboss).toBe("Le Pèlerin");
        expect(ruinesMissions.length).toBe(11);
        expect(new Set(ruinesMissions.map((m) => m.mission))).toEqual(new Set(["carry", "wind", "hold", "defend"]));
        expect(ruinesMissions.reduce((n, m) => n + (m.weight ?? 0), 0)).toBe(100);
        expect(ruinesAmbushes.length).toBe(10);
        for (const m of ruinesMissions) {
            expect(m.ambushes?.length ?? 0).toBeGreaterThan(0);
            for (const a of m.ambushes!) expect(ruinesAmbushes.some((x) => x.id === a)).toBe(true);
        }
        expect(ruinesBoss.id).toBe("ruines_pelerin");
        const allMissions = ruinesMask(ruinesMissions.map((m) => m.id));
        const everything = ruinesMask([...ruinesMissions, ...ruinesAmbushes].map((o) => o.id));
        expect(repairOf(RUINES, allMissions)).toBe(100);
        expect(repairLockOpen(RUINES, allMissions)).toBe(false);
        expect(repairLockOpen(RUINES, everything)).toBe(true);
        expect(reachableIn(RUINES as unknown as Catalog, everything)[ruinesArena]).toBe(true);
        expect(bossState(RUINES, everything)).toBe("eveille");
        expect(bossState(RUINES, everything | ruinesMask([ruinesBoss.id]))).toBe("tombe");
        expect(levelHashOf(catalogById("horloger_ruines")!)).toBe(`${RUINES.revision}.${HORLOGER_REVISION}`);
        // Never the same ids as another world's: each world its own state.
        for (const o of RUINES.objectives) {
            expect(SERRE.objectives.some((x) => x.id === o.id)).toBe(false);
            expect(FORGE.objectives.some((x) => x.id === o.id)).toBe(false);
        }
    });

    it("the Dôme shows it open at 0 %, its guardian asleep; entering gives my group's own instance in it", async () => {
        const a = await clan("RUIN", 2);
        const ev = await horlogerEvent([a]);
        const r = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[1]!.token });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        const ruines = r.body.data.worlds.find((w: { part: string }) => w.part === "horloger_ruines");
        expect(ruines).toMatchObject({ open: true, repair: 0, groups: 0, mine: false });
        expect(ruines.boss).toEqual({ name: "Le Pèlerin", state: "endormi", health: BOSS_UNITS });
        expect(ruines.missions.length).toBe(ruinesMissions.length);
        const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_ruines/join`, { token: a.players[0]!.token, body: {} });
        expect(j.status, JSON.stringify(j.body)).toBe(200);
        expect(j.body.data.instance).toMatchObject({ branch: "horloger_ruines", level: "raid:horloger_ruines", group: 1, clan_tag: "RUIN" });
        expect(j.body.data.instance.hash).toBe(`${RUINES.revision}.${HORLOGER_REVISION}.d3`);
        // Its Forge instance is another one (a group, a world, an instance).
        const f2 = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_forge/join`, { token: a.players[0]!.token, body: {} });
        expect(f2.body.data.instance.id).not.toBe(j.body.data.instance.id);
    });

    it("a Ruines mission by the instance's majority, never before its ambushes; never counted for another world", async () => {
        const a = await clan("RMIS", 3);
        const ev = await horlogerEvent([a]);
        const A = await ruinesInstance(ev, a);
        const m = ruinesMissions.find((x) => x.mission === "carry")!;
        expect((await A.send(a.players[0]!, { kind: "mission", objective: m.id, seats: SEATS3 })).body.data.status).toBe("rejected");
        for (const id of m.ambushes!) await acceptRuines(ev, id);
        expect((await A.send(a.players[0]!, { kind: "mission", objective: m.id, seats: SEATS3 })).body.data.status).toBe("pending");
        expect((await A.send(a.players[1]!, { kind: "mission", objective: m.id, seats: SEATS3 })).body.data.status).toBe("accepted");
        expect((await stateMaskOf(env.DB, ev, RUINES.id)) & (1 << m.index)).not.toBe(0);
        expect(await stateMaskOf(env.DB, ev, SERRE.id)).toBe(0);
        expect(await stateMaskOf(env.DB, ev, FORGE.id)).toBe(0);
        // A Forge mission reported in the Ruines: refused.
        expect((await A.send(a.players[0]!, { kind: "mission", objective: forgeMissions[0]!.id, seats: SEATS3 })).body.data.status).toBe("rejected");
    });

    it("its guardian: never by an objective report, the largest part of each instance kept, its fall once for every group", async () => {
        const a = await clan("RBOA", 2);
        const b = await clan("RBOB", 2);
        const ev = await horlogerEvent([a, b]);
        const A = await ruinesInstance(ev, a);
        const B = await ruinesInstance(ev, b);
        for (const o of [...ruinesAmbushes, ...ruinesMissions]) await acceptRuines(ev, o.id);
        const dome = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token });
        expect(dome.body.data.worlds.find((w: { part: string }) => w.part === "horloger_ruines").boss.state).toBe("eveille");
        for (const p of a.players) expect((await A.send(p, { kind: "objective", objective: ruinesBoss.id, zone: ruinesBoss.zone })).body.data.status).toBe("rejected");
        // A part, then a smaller one (a client that would « annul » its damage): the largest stays.
        for (const p of a.players) expect((await A.send(p, { kind: "world_boss", zone: ruinesArena, damage: 2500 })).status).toBe(200);
        for (const p of a.players) await A.send(p, { kind: "world_boss", zone: ruinesArena, damage: 1000, tick: TICK + 10 });
        const kept = await env.DB.prepare("SELECT damage FROM horloger_boss_damage WHERE instance_id = ?1").bind(A.inst).first<{ damage: number }>();
        expect(kept?.damage).toBe(2500);
        expect((await worldBossPackFor(env.DB, ev, RUINES.id, B.inst)) & 0xffff).toBe(2500);
        const mid = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        expect(mid.body.data.worlds.find((w: { part: string }) => w.part === "horloger_ruines").boss).toMatchObject({ state: "eveille", health: BOSS_UNITS - 2500 });
        // The other group's part reaches its whole health: it falls once, for everyone; the other guardians still sleep.
        for (const p of b.players) await B.send(p, { kind: "world_boss", zone: ruinesArena, damage: 7500, hash: H2 });
        const falls = await env.DB.prepare("SELECT instance_id, world FROM horloger_boss_falls WHERE event_id = ?1").bind(ev).all<{ instance_id: string; world: string }>();
        expect(falls.results.map((f) => f.instance_id)).toEqual([B.inst]);
        expect((await stateMaskOf(env.DB, ev, RUINES.id)) & (1 << ruinesBoss.index)).not.toBe(0);
        const fallen = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        const worlds = fallen.body.data.worlds as { part: string; boss: { state: string } }[];
        expect(worlds.find((w) => w.part === "horloger_ruines")!.boss).toMatchObject({ state: "tombe", health: 0 });
        for (const w of worlds.filter((x) => x.part !== "horloger_ruines")) expect(w.boss.state).toBe("endormi");
        expect(fallen.body.data.final).toMatchObject({ open: false, fallen: 1 });
    }, 15000);  // a long scenario (two clans, three instances): over 5 s on a slow CI runner
});

// Le Cadran Central (docs/HORLOGER.md « Le Cadran Central et sa gardienne, la Sentinelle »): its catalog generated with the
// others (raidHorloger.json), the Dôme, entering it, its missions, and its guardian, la Sentinelle, whose health falls once for
// every group. Its rooms that change rule are the game's only (dealt by the instance's seed): nothing the server keeps.
const CADRAN = worldCatalog("horloger_cadran")!;
const cadranMissions = missionsOf(CADRAN);
const cadranAmbushes = CADRAN.objectives.filter((o) => o.role === "ambush");
const cadranBoss = CADRAN.objectives.find((o) => o.role === "gigaboss")!;
const cadranArena = CADRAN.zones.find((z) => z.boss)!.id;
const cadranMask = (ids: string[]) => maskOfIds(CADRAN as unknown as Catalog, ids);

async function cadranInstance(ev: string, c: { players: TestPlayer[] }) {
    const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_cadran/join`, { token: c.players[0]!.token, body: {} });
    expect(j.status, JSON.stringify(j.body)).toBe(200);
    const inst = j.body.data.instance.id as string;
    await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3 WHERE id = ?1").bind(inst, iso(-25), c.players.length).run();
    let seat = 0;
    for (const p of c.players)
        await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 0)")
            .bind(inst, p.id, seat++, iso(-25))
            .run();
    const send = (p: TestPlayer, body: Record<string, unknown>) =>
        api("POST", `${V}/raids/instances/${inst}/reports`, { token: p.token, body: { zone: 1, tick: TICK, hash: H1, ...body } });
    return { inst, send, join: j };
}

async function acceptCadran(ev: string, objective: string) {
    await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
        .bind(ev, CADRAN.id, objective, new Date().toISOString())
        .run();
}

describe("raid 2: L'Horloger, le Cadran Central", () => {
    it("its catalog: open at 12, its eleven missions of four kinds weigh 100, each after its ambushes; its portal and its guardian follow its repair", () => {
        const w = HORLOGER.worlds.find((x) => x.part === "horloger_cadran")!;
        expect(w).toMatchObject({ hour: 12, open: true, reason: "", boss: "La Sentinelle", boss_enemy: "sentinelle_cadran" });
        expect(CADRAN.revision).toBe(2);  // 2: its arena and vestiaire of the board (HORLOGER_REVISION 3)
        expect(CADRAN.gigaboss).toBe("La Sentinelle");
        expect(cadranMissions.length).toBe(11);
        expect(new Set(cadranMissions.map((m) => m.mission))).toEqual(new Set(["carry", "wind", "hold", "defend"]));
        expect(cadranMissions.reduce((n, m) => n + (m.weight ?? 0), 0)).toBe(100);
        expect(cadranAmbushes.length).toBe(10);
        for (const m of cadranMissions) {
            expect(m.ambushes?.length ?? 0).toBeGreaterThan(0);
            for (const a of m.ambushes!) expect(cadranAmbushes.some((x) => x.id === a)).toBe(true);
        }
        expect(cadranBoss.id).toBe("cadran_sentinelle");
        const allMissions = cadranMask(cadranMissions.map((m) => m.id));
        const everything = cadranMask([...cadranMissions, ...cadranAmbushes].map((o) => o.id));
        expect(repairOf(CADRAN, allMissions)).toBe(100);
        expect(repairLockOpen(CADRAN, allMissions)).toBe(false);
        expect(repairLockOpen(CADRAN, everything)).toBe(true);
        expect(reachableIn(CADRAN as unknown as Catalog, allMissions)[cadranArena]).toBeFalsy();
        expect(reachableIn(CADRAN as unknown as Catalog, everything)[cadranArena]).toBe(true);
        expect(bossState(CADRAN, allMissions)).toBe("endormi");
        expect(bossState(CADRAN, everything)).toBe("eveille");
        expect(bossState(CADRAN, everything | cadranMask([cadranBoss.id]))).toBe("tombe");
        expect(levelHashOf(catalogById("horloger_cadran")!)).toBe(`${CADRAN.revision}.${HORLOGER_REVISION}`);
        // Never the same ids as another world's: each world its own state.
        for (const o of CADRAN.objectives) {
            expect(SERRE.objectives.some((x) => x.id === o.id)).toBe(false);
            expect(FORGE.objectives.some((x) => x.id === o.id)).toBe(false);
        }
    });

    it("the Dôme shows it open at 0 %, its guardian asleep; entering gives my group's own instance in it", async () => {
        const a = await clan("CADR", 2);
        const ev = await horlogerEvent([a]);
        const r = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[1]!.token });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        const cadran = r.body.data.worlds.find((w: { part: string }) => w.part === "horloger_cadran");
        expect(cadran).toMatchObject({ open: true, repair: 0, groups: 0, mine: false });
        expect(cadran.boss).toEqual({ name: "La Sentinelle", state: "endormi", health: BOSS_UNITS });
        expect(cadran.missions.length).toBe(cadranMissions.length);
        const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_cadran/join`, { token: a.players[0]!.token, body: {} });
        expect(j.status, JSON.stringify(j.body)).toBe(200);
        expect(j.body.data.instance).toMatchObject({ branch: "horloger_cadran", level: "raid:horloger_cadran", group: 1, clan_tag: "CADR" });
        expect(j.body.data.instance.hash).toBe(`${CADRAN.revision}.${HORLOGER_REVISION}.d3`);
        // Its Forge instance is another one (a group, a world, an instance).
        const f2 = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_forge/join`, { token: a.players[0]!.token, body: {} });
        expect(f2.body.data.instance.id).not.toBe(j.body.data.instance.id);
    });

    it("a Cadran mission by the instance's majority, never before its ambushes; never counted for another world", async () => {
        const a = await clan("CMIS", 3);
        const ev = await horlogerEvent([a]);
        const A = await cadranInstance(ev, a);
        const m = cadranMissions.find((x) => x.mission === "wind")!;
        expect((await A.send(a.players[0]!, { kind: "mission", objective: m.id, seats: SEATS3 })).body.data.status).toBe("rejected");
        for (const id of m.ambushes!) await acceptCadran(ev, id);
        expect((await A.send(a.players[0]!, { kind: "mission", objective: m.id, seats: SEATS3 })).body.data.status).toBe("pending");
        expect((await A.send(a.players[1]!, { kind: "mission", objective: m.id, seats: SEATS3 })).body.data.status).toBe("accepted");
        expect((await stateMaskOf(env.DB, ev, CADRAN.id)) & (1 << m.index)).not.toBe(0);
        expect(await stateMaskOf(env.DB, ev, FORGE.id)).toBe(0);
        // A Forge mission reported in the Cadran: refused.
        expect((await A.send(a.players[0]!, { kind: "mission", objective: forgeMissions[0]!.id, seats: SEATS3 })).body.data.status).toBe("rejected");
    });

    it("its guardian, la Sentinelle: each instance's part kept, never by an objective report; her fall once for every group", async () => {
        const a = await clan("CBOA", 2);
        const b = await clan("CBOB", 2);
        const ev = await horlogerEvent([a, b]);
        const A = await cadranInstance(ev, a);
        const B = await cadranInstance(ev, b);
        const asleep = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token });
        expect(asleep.body.data.worlds.find((w: { part: string }) => w.part === "horloger_cadran").boss.state).toBe("endormi");
        for (const o of [...cadranAmbushes, ...cadranMissions]) await acceptCadran(ev, o.id);
        const dome = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token });
        expect(dome.body.data.worlds.find((w: { part: string }) => w.part === "horloger_cadran").boss.state).toBe("eveille");
        for (const p of a.players) expect((await A.send(p, { kind: "objective", objective: cadranBoss.id, zone: cadranBoss.zone })).body.data.status).toBe("rejected");
        for (const p of a.players) expect((await A.send(p, { kind: "world_boss", zone: cadranArena, damage: 4000 })).status).toBe(200);
        const kept = await env.DB.prepare("SELECT damage FROM horloger_boss_damage WHERE instance_id = ?1").bind(A.inst).first<{ damage: number }>();
        expect(kept?.damage).toBe(4000);
        expect((await worldBossPackFor(env.DB, ev, CADRAN.id, B.inst)) & 0xffff).toBe(4000);
        const mid = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        expect(mid.body.data.worlds.find((w: { part: string }) => w.part === "horloger_cadran").boss).toMatchObject({ state: "eveille", health: BOSS_UNITS - 4000 });
        for (const p of b.players) await B.send(p, { kind: "world_boss", zone: cadranArena, damage: 6000, hash: H2 });
        const falls = await env.DB.prepare("SELECT instance_id, world FROM horloger_boss_falls WHERE event_id = ?1").bind(ev).all<{ instance_id: string; world: string }>();
        expect(falls.results.map((f) => f.instance_id)).toEqual([B.inst]);
        expect((await stateMaskOf(env.DB, ev, CADRAN.id)) & (1 << cadranBoss.index)).not.toBe(0);
        const fallen = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        expect(fallen.body.data.worlds.find((w: { part: string }) => w.part === "horloger_cadran").boss).toMatchObject({ state: "tombe", health: 0 });
        expect(fallen.body.data.worlds.find((w: { part: string }) => w.part === "horloger_forge").boss.state).toBe("endormi");
        expect(fallen.body.data.final).toMatchObject({ open: false, fallen: 1 });
    });

    it("repaired with its guardian fallen, le Cadran counts among the six for the final route and in l'Innommé's order of repair", async () => {
        const a = await clan("CFIN", 2);
        const ev = await horlogerEvent([a]);
        // The Forge repaired first, then le Cadran: the order of l'Innommé's phases (its instability among them).
        for (const [c, minute] of [[FORGE, -20], [CADRAN, -10]] as const) {
            for (const o of c.objectives)
                await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
                    .bind(ev, c.id, o.id, iso(minute))
                    .run();
            await env.DB.prepare("INSERT OR IGNORE INTO horloger_world_repairs (event_id, world, instance_id, repaired_at) VALUES (?1, ?2, NULL, ?3)").bind(ev, c.id, iso(minute)).run();
        }
        const d = (await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[0]!.token })).body.data;
        expect(d.order).toEqual(["horloger_forge", "horloger_cadran"]);
        expect(d.final).toMatchObject({ open: false, fallen: 2, total: 6 });
        expect(d.worlds.find((w: { part: string }) => w.part === "horloger_cadran").boss.state).toBe("tombe");
        const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_montee/join`, { token: a.players[0]!.token, body: {} });
        expect(j.status).toBe(409);
        expect(j.body.error.message).toContain("2 / 6");
    });
});

// Les Archives Figées (docs/HORLOGER.md « Les Archives Figées et leur gardien, le Bibliothécaire »): the fifth world, open at 10 —
// its missions, its two registers (role « archive »: a sequence of three mechanisms shown by a book, reported as an objective
// by the instance's majority, never before its ambushes, never in the repair; once accepted, every other group's room shows its
// transcription), and its guardian, the Bibliothécaire, whose shared health falls once for every group.
const ARCHIVES = worldCatalog("horloger_archives")!;
const archivesMissions = missionsOf(ARCHIVES);
const archivesAmbushes = ARCHIVES.objectives.filter((o) => o.role === "ambush");
const archivesRegisters = ARCHIVES.objectives.filter((o) => o.role === "archive");
const archivesBoss = ARCHIVES.objectives.find((o) => o.role === "gigaboss")!;
const archivesArena = ARCHIVES.zones.find((z) => z.boss)!.id;
const archivesMask = (ids: string[]) => maskOfIds(ARCHIVES as unknown as Catalog, ids);

async function archivesInstance(ev: string, c: { players: TestPlayer[] }, hash = H1) {
    const j = await api("POST", `${V}/raids/events/${ev}/horloger/worlds/horloger_archives/join`, { token: c.players[0]!.token, body: {} });
    expect(j.status, JSON.stringify(j.body)).toBe(200);
    const inst = j.body.data.instance.id as string;
    await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3 WHERE id = ?1").bind(inst, iso(-25), c.players.length).run();
    let seat = 0;
    for (const p of c.players)
        await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 0)")
            .bind(inst, p.id, seat++, iso(-25))
            .run();
    const send = (p: TestPlayer, body: Record<string, unknown>) =>
        api("POST", `${V}/raids/instances/${inst}/reports`, { token: p.token, body: { zone: 1, tick: TICK, hash, ...body } });
    return { inst, send, join: j };
}

async function acceptArchives(ev: string, objective: string) {
    await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
        .bind(ev, ARCHIVES.id, objective, new Date().toISOString())
        .run();
}

describe("raid 2: L'Horloger, les Archives Figées", () => {
    it("its catalog: open at 10, eleven missions of four kinds weigh 100, two registers after their ambushes outside the repair; its guardian follows the repair", () => {
        const w = HORLOGER.worlds.find((x) => x.part === "horloger_archives")!;
        expect(w).toMatchObject({ hour: 10, open: true, reason: "", boss_enemy: "bibliothecaire" });
        expect(ARCHIVES.revision).toBe(2);  // 2: its arena and vestiaire of the board (HORLOGER_REVISION 3)
        expect(ARCHIVES.gigaboss).toBe("Le Bibliothécaire");
        expect(archivesMissions.length).toBe(11);
        expect(new Set(archivesMissions.map((m) => m.mission))).toEqual(new Set(["carry", "wind", "hold", "defend"]));
        expect(archivesMissions.reduce((n, m) => n + (m.weight ?? 0), 0)).toBe(100);
        expect(archivesAmbushes.length).toBe(10);
        for (const m of [...archivesMissions, ...archivesRegisters]) {
            expect(m.ambushes?.length ?? 0).toBeGreaterThan(0);
            for (const a of m.ambushes!) expect(archivesAmbushes.some((x) => x.id === a)).toBe(true);
        }
        // Two registers, never weighed in the repair nor asked by the portal.
        expect(archivesRegisters.map((r) => r.id)).toEqual(["archives_registre_2_ouest", "archives_registre_4_est"]);
        for (const r of archivesRegisters) expect(r.weight ?? 0).toBe(0);
        expect(ARCHIVES.objectives.length).toBeLessThanOrEqual(24);
        expect(archivesBoss.id).toBe("archives_bibliothecaire");
        const allMissions = archivesMask(archivesMissions.map((m) => m.id));
        const everything = archivesMask([...archivesMissions, ...archivesAmbushes].map((o) => o.id));
        expect(repairOf(ARCHIVES, archivesMask(archivesRegisters.map((r) => r.id)))).toBe(0);
        expect(repairOf(ARCHIVES, allMissions)).toBe(100);
        expect(repairLockOpen(ARCHIVES, allMissions)).toBe(false);
        expect(repairLockOpen(ARCHIVES, everything)).toBe(true);
        expect(reachableIn(ARCHIVES as unknown as Catalog, everything)[archivesArena]).toBe(true);
        expect(bossState(ARCHIVES, allMissions)).toBe("endormi");
        expect(bossState(ARCHIVES, everything)).toBe("eveille");
        expect(levelHashOf(catalogById("horloger_archives")!)).toBe(`${ARCHIVES.revision}.${HORLOGER_REVISION}`);
        for (const o of ARCHIVES.objectives) expect([SERRE, GLACIER, FORGE, RUINES].some((c) => c.objectives.some((x) => x.id === o.id))).toBe(false);
    });

    it("the Dôme shows it open at 0 %, the Bibliothécaire asleep; entering gives my group's own instance in it", async () => {
        const a = await clan("ARCH", 2);
        const ev = await horlogerEvent([a]);
        const r = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: a.players[1]!.token });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        const arch = r.body.data.worlds.find((w: { part: string }) => w.part === "horloger_archives");
        expect(arch).toMatchObject({ open: true, repair: 0, groups: 0, mine: false });
        expect(arch.boss).toEqual({ name: "Le Bibliothécaire", state: "endormi", health: BOSS_UNITS });
        expect(arch.missions.length).toBe(archivesMissions.length);
        const A = await archivesInstance(ev, a);
        expect(A.join.body.data.instance).toMatchObject({ branch: "horloger_archives", level: "raid:horloger_archives", group: 1, clan_tag: "ARCH" });
        expect(A.join.body.data.instance.hash).toBe(`${ARCHIVES.revision}.${HORLOGER_REVISION}.d3`);
    });

    it("a register: by the instance's majority as an objective, never before its ambushes nor as a mission; once for every group (their transcription)", async () => {
        const a = await clan("REGA", 3);
        const b = await clan("REGB", 2);
        const ev = await horlogerEvent([a, b]);
        const A = await archivesInstance(ev, a);
        const reg = archivesRegisters.find((r) => r.id === "archives_registre_2_ouest")!;
        // Before its ambushes: refused, whatever the instance says.
        const early = await A.send(a.players[0]!, { kind: "objective", objective: reg.id });
        expect(early.body.data.status).toBe("rejected");
        expect(early.body.data.reason).toContain("embuscades");
        // Never a mission (no weight in the repair).
        expect((await A.send(a.players[0]!, { kind: "mission", objective: reg.id, seats: SEATS3 })).body.data.reason).toContain("pas une mission");
        // Its ambushes beaten by this very instance (two of three agree): then the register, by the majority.
        for (const id of reg.ambushes!) {
            expect((await A.send(a.players[0]!, { kind: "objective", objective: id, tick: TICK - 1000 })).body.data.status).toBe("pending");
            expect((await A.send(a.players[1]!, { kind: "objective", objective: id, tick: TICK - 1000 })).body.data.status).toBe("accepted");
        }
        expect((await A.send(a.players[0]!, { kind: "objective", objective: reg.id })).body.data.status).toBe("pending");
        expect((await A.send(a.players[1]!, { kind: "objective", objective: reg.id })).body.data.status).toBe("accepted");
        // Counted for the world (the other groups' rooms show its transcription), never for its repair.
        expect((await stateMaskOf(env.DB, ev, ARCHIVES.id)) & (1 << reg.index)).not.toBe(0);
        const dome = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        expect(dome.body.data.worlds.find((w: { part: string }) => w.part === "horloger_archives").repair).toBe(0);
        // Another group reports it too: accepted for its instance, counted once (to the first).
        const B = await archivesInstance(ev, b, H2);
        for (const p of b.players) expect((await B.send(p, { kind: "objective", objective: reg.id })).status).toBe(200);
        const counted = await env.DB.prepare("SELECT instance_id FROM raid_branch_objectives WHERE event_id = ?1 AND objective_id = ?2").bind(ev, reg.id).all<{ instance_id: string }>();
        expect(counted.results.map((c) => c.instance_id)).toEqual([A.inst]);
        // The other register still waits for its own ambushes.
        const other = archivesRegisters.find((r) => r.id !== reg.id)!;
        expect((await B.send(b.players[0]!, { kind: "objective", objective: other.id })).body.data.status).toBe("rejected");
    });

    it("its guardian: never by an objective, the largest part of each instance kept, its fall once for every group", async () => {
        const a = await clan("BIBA", 2);
        const b = await clan("BIBB", 2);
        const ev = await horlogerEvent([a, b]);
        const A = await archivesInstance(ev, a);
        const B = await archivesInstance(ev, b, H2);
        // Asleep: its shared health refused until the world is repaired.
        for (const p of a.players) expect((await A.send(p, { kind: "world_boss", zone: archivesArena, damage: 1000 })).body.data.status).toBe("rejected");
        for (const o of [...archivesAmbushes, ...archivesMissions]) await acceptArchives(ev, o.id);
        for (const p of a.players) expect((await A.send(p, { kind: "objective", objective: archivesBoss.id, zone: archivesBoss.zone })).body.data.status).toBe("rejected");
        for (const p of a.players) expect((await A.send(p, { kind: "world_boss", zone: archivesArena, damage: 4000 })).status).toBe(200);
        for (const p of a.players) await A.send(p, { kind: "world_boss", zone: archivesArena, damage: 2500, tick: TICK + 10 });
        const kept = await env.DB.prepare("SELECT damage FROM horloger_boss_damage WHERE instance_id = ?1").bind(A.inst).first<{ damage: number }>();
        expect(kept?.damage).toBe(4000);
        expect((await worldBossPackFor(env.DB, ev, ARCHIVES.id, B.inst)) & 0xffff).toBe(4000);
        for (const p of b.players) await B.send(p, { kind: "world_boss", zone: archivesArena, damage: 6000 });
        const falls = await env.DB.prepare("SELECT instance_id FROM horloger_boss_falls WHERE event_id = ?1").bind(ev).all<{ instance_id: string }>();
        expect(falls.results.map((f) => f.instance_id)).toEqual([B.inst]);
        const fallen = await api("GET", `${V}/raids/events/${ev}/horloger`, { token: b.players[0]!.token });
        expect(fallen.body.data.worlds.find((w: { part: string }) => w.part === "horloger_archives").boss).toMatchObject({ state: "tombe", health: 0 });
        expect(fallen.body.data.final).toMatchObject({ open: false, fallen: 1 });
    });
});
