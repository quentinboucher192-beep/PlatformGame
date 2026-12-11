// The « Contributions » of a raid being played (raidContributions.ts): my clan's groups, each instance's players with their
// validated record and zone tables (L'Horloger: the missions they took part in), every boss of the raid (fallen, its fights,
// its shared health when the server holds one). Another clan's players stay private; nobody outside the event reads it.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { BOSS_UNITS, missionsOf, worldCatalog } from "../src/raidHorlogerCatalog";
import { CATALOGS } from "../src/raidMap";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";
const EMBLEM = { shape: "star", primary: "#FFD27A", secondary: "#a66bff" };
const iso = (minutes: number) => new Date(Date.now() + minutes * 60000).toISOString();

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

async function event(raid: "asterion" | "horloger", clans: { id: string; players: TestPlayer[] }[]): Promise<string> {
    const id = crypto.randomUUID();
    const now = new Date().toISOString();
    await env.DB.prepare(
        `INSERT INTO raid_events (id, kind, raid, format, clan_id, starts_at, lock_minutes, lock_at, ends_at, registration_open, capacity, clan_capacity, difficulty, rewards_text, published_at, created_at, updated_at)
         VALUES (?1, 'world', ?2, 'standard', NULL, ?3, 30, ?4, ?5, 1, 0, 50, 3, '', ?6, ?6, ?6)`,
    )
        .bind(id, raid, iso(-30), iso(-60), iso(60), now)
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

/** An instance of a clan's group in a branch, its players seated (and placed there), in that order. */
async function instance(ev: string, clanId: string, group: number, branch: string, players: TestPlayer[]): Promise<string> {
    const id = crypto.randomUUID();
    await env.DB.prepare(
        "INSERT INTO raid_instances (id, event_id, clan_id, group_no, branch, zone, players, started_at, created_at, updated_at) VALUES (?1, ?2, ?3, ?4, ?5, 2, ?6, ?7, ?7, ?7)",
    )
        .bind(id, ev, clanId, group, branch, players.length, iso(-20))
        .run();
    let seat = 0;
    for (const p of players) {
        await env.DB.prepare("INSERT INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at) VALUES (?1, ?2, ?3, 1, ?4, NULL)")
            .bind(id, p.id, seat++, iso(-20))
            .run();
        await env.DB.prepare(
            `INSERT OR REPLACE INTO raid_placements (event_id, player_id, clan_id, branch, instance_id, placed_by, reason, created_at, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?2, 'choix', ?6, ?6)`,
        )
            .bind(ev, p.id, clanId, branch, id, iso(-20))
            .run();
    }
    return id;
}

async function record(ev: string, inst: string, seat: number, player: string, n: { damage: number; boss: number; weak: number; gigaboss?: boolean }) {
    await env.DB.prepare(
        `INSERT INTO raid_contributions (instance_id, event_id, seat, from_tick, player_id, damage, boss_damage, avoided, blocks, rescues, vents, weak_points,
            objectives, ticks, gigaboss, score, tick, accepted_at) VALUES (?1, ?2, ?3, 0, ?4, ?5, ?6, 30, 2, 1, 1, ?7, 3, 7200, ?8, 0, 9000, ?9)`,
    )
        .bind(inst, ev, seat, player, n.damage, n.boss, n.weak, n.gigaboss ? 1 : 0, iso(-5))
        .run();
}

async function zoneRow(ev: string, branch: string, inst: string, zone: number, seat: number, player: string, deaths: number | null) {
    await env.DB.prepare(
        `INSERT INTO raid_zone_contributions (instance_id, event_id, branch, zone, seat, from_tick, player_id, boss_damage, damage, support, mechanisms, objectives,
            tick, accepted_at, mini_damage, deaths, revives, revived) VALUES (?1, ?2, ?3, ?4, ?5, 0, ?6, 100, 400, 1, 2, 1, 6000, ?7, 40, ?8, ?9, 0)`,
    )
        .bind(inst, ev, branch, zone, seat, player, iso(-6), deaths, deaths === null ? null : 1)
        .run();
}

describe("the contributions of a raid being played", () => {
    it("Asterion: my clan's groups in detail, every clan's fights, the gigaboss fallen and since when, the heart sealed", async () => {
        const a = await clan("AUBE", 3);
        const b = await clan("NEBU", 1);
        const ev = await event("asterion", [a, b]);
        const crane = CATALOGS[0]!;
        const torse = CATALOGS[3]!;
        const ia = await instance(ev, a.id, 1, crane.id, [a.players[0]!, a.players[1]!]);
        const ia2 = await instance(ev, a.id, 2, torse.id, [a.players[2]!]);
        const ib = await instance(ev, b.id, 1, crane.id, [b.players[0]!]);
        await record(ev, ia, 0, a.players[0]!.id, { damage: 5000, boss: 3200, weak: 2, gigaboss: true });
        await record(ev, ia, 1, a.players[1]!.id, { damage: 1200, boss: 800, weak: 0 });
        await record(ev, ia2, 0, a.players[2]!.id, { damage: 900, boss: 0, weak: 0 });
        await record(ev, ib, 0, b.players[0]!.id, { damage: 7777, boss: 7000, weak: 5 });
        await zoneRow(ev, crane.id, ia, 1, 0, a.players[0]!.id, 2);
        await zoneRow(ev, crane.id, ia, 2, 0, a.players[0]!.id, 1);
        await zoneRow(ev, crane.id, ia, 1, 1, a.players[1]!.id, null); // a table of before 2.78: its four numbers unknown
        const giga = crane.objectives.find((o) => o.role === "gigaboss")!;
        await env.DB.prepare("INSERT INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, ?4, ?5)")
            .bind(ev, crane.id, giga.id, ia, iso(-3))
            .run();
        await env.DB.prepare("INSERT INTO raid_gigaboss_fights (instance_id, event_id, branch, boss, phase, defeated_tick, defeated_at, updated_at) VALUES (?1, ?2, ?3, ?4, 4, 9000, ?5, ?5)")
            .bind(ia, ev, crane.id, crane.gigaboss, iso(-3))
            .run();
        await env.DB.prepare("INSERT INTO raid_gigaboss_fights (instance_id, event_id, branch, boss, phase, defeated_tick, defeated_at, updated_at) VALUES (?1, ?2, ?3, ?4, 2, NULL, NULL, ?5)")
            .bind(ib, ev, crane.id, crane.gigaboss, iso(-2))
            .run();

        const r = await api("GET", `${V}/raids/events/${ev}/contributions`, { token: a.players[1]!.token });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        const d = r.body.data;
        expect(d.raid).toBe("asterion");
        expect(d.my.group).toBe(1);
        expect(d.groups.map((g: { name: string; mine: boolean }) => [g.name, g.mine])).toEqual([
            ["[AUBE]·1", true],
            ["[AUBE]·2", false],
        ]);
        const rows = d.groups[0].instances[0].rows;
        expect(rows).toHaveLength(2);
        expect(rows[0]).toMatchObject({ name: "AUBEChef", me: false, seat: 0 });
        expect(rows[0].record).toMatchObject({ damage: 5000, boss_damage: 3200, weak_points: 2, gigaboss: true, ticks: 7200 });
        expect(rows[0].zones).toMatchObject({ boss_damage: 200, damage: 800, mechanisms: 4, deaths: 3, revives: 2, v2: true, tables: 2 });
        expect(rows[1]).toMatchObject({ name: "AUBEMem1", me: true });
        expect(rows[1].zones.v2).toBe(false);
        expect(d.groups[0].instances[0].fight).toMatchObject({ phase: 4, fallen: true });
        // Another clan's players stay private: never their numbers.
        expect(JSON.stringify(d.groups)).not.toContain("7777");
        expect(JSON.stringify(d.groups)).not.toContain("NEBU");
        // Every boss: Skullmaw fallen (its objective accepted) about 3 minutes ago, both fights (theirs not mine).
        const skull = d.bosses.find((x: { branch: string }) => x.branch === crane.id);
        expect(skull).toMatchObject({ fallen: true, health: 0 });
        expect(skull.fallen_ago).toBeGreaterThanOrEqual(170);
        expect(skull.fights.map((f: { group: string; mine: boolean; phase: number }) => [f.group, f.mine, f.phase])).toEqual([
            ["[AUBE]·1", true, 4],
            ["[NEBU]·1", false, 2],
        ]);
        // A gigaboss still up: its phase only (the server never knows its health).
        const torseBoss = d.bosses.find((x: { branch: string }) => x.branch === torse.id);
        expect(torseBoss).toMatchObject({ fallen: false, health: null, phase: null });
        const heart = d.bosses.find((x: { branch: string }) => x.branch === "asterion_coeur");
        expect(heart).toMatchObject({ open: false, fallen: false, health: null });
        // Outside the event: nothing.
        const stranger = await registerPlayer("Passant");
        expect((await api("GET", `${V}/raids/events/${ev}/contributions`, { token: stranger.token })).status).toBe(404);
        expect((await api("GET", `${V}/raids/events/not-an-id/contributions`, { token: stranger.token })).status).toBe(404);
    });

    it("L'Horloger: each player's missions, a guardian awake with its shared health, another fallen and since when", async () => {
        const a = await clan("AUBE", 2);
        const ev = await event("horloger", [a]);
        const serre = worldCatalog("horloger_serre")!;
        const glacier = worldCatalog("horloger_glacier")!;
        const inst = await instance(ev, a.id, 1, serre.id, a.players);
        const now = iso(0);
        // The Serre repaired (every mission and ambush), its guardian awake, a third of its health taken.
        for (const o of serre.objectives.filter((x) => x.role !== "gigaboss"))
            await env.DB.prepare("INSERT INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, ?4, ?5)")
                .bind(ev, serre.id, o.id, inst, now)
                .run();
        const m0 = missionsOf(serre)[0]!;
        await env.DB.prepare("INSERT INTO horloger_mission_players (event_id, world, mission_id, player_id, instance_id, seat, accepted_at) VALUES (?1, ?2, ?3, ?4, ?5, 1, ?6)")
            .bind(ev, serre.id, m0.id, a.players[1]!.id, inst, now)
            .run();
        await record(ev, inst, 1, a.players[1]!.id, { damage: 300, boss: 0, weak: 0 });
        await env.DB.prepare("INSERT INTO horloger_boss_damage (event_id, world, instance_id, damage, tick, updated_at) VALUES (?1, ?2, ?3, 3000, 100, ?4)")
            .bind(ev, serre.id, inst, now)
            .run();
        // The Glacier's guardian fallen ten minutes ago (written once for every group).
        for (const o of glacier.objectives)
            await env.DB.prepare("INSERT INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, NULL, ?4)")
                .bind(ev, glacier.id, o.id, iso(-10))
                .run();
        await env.DB.prepare("INSERT INTO horloger_boss_falls (event_id, world, instance_id, fallen_at) VALUES (?1, ?2, NULL, ?3)").bind(ev, glacier.id, iso(-10)).run();

        const r = await api("GET", `${V}/raids/events/${ev}/contributions`, { token: a.players[0]!.token });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        const d = r.body.data;
        expect(d.raid).toBe("horloger");
        const rows = d.groups[0].instances[0].rows;
        expect(rows.find((x: { seat: number }) => x.seat === 1).missions).toEqual([`${serre.id}:${m0.id}`]);
        const sb = d.bosses.find((x: { branch: string }) => x.branch === serre.id);
        expect(sb).toMatchObject({ state: "eveille", fallen: false, health: BOSS_UNITS - 3000, phase: 2, repair: 100 });
        const gb = d.bosses.find((x: { branch: string }) => x.branch === glacier.id);
        expect(gb).toMatchObject({ state: "tombe", fallen: true, health: 0 });
        expect(gb.fallen_ago).toBeGreaterThanOrEqual(590);
        const forge = d.bosses.find((x: { branch: string }) => x.branch === "horloger_forge");
        expect(forge).toMatchObject({ state: "endormi", health: null });
        const innomme = d.bosses.find((x: { branch: string }) => x.branch === "horloger_montee");
        if (innomme) expect(innomme).toMatchObject({ state: "scelle", fallen: false, health: null });
    });
});
