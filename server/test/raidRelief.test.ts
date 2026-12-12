// Titan 23 / Horloger 6 (docs/RAIDS.md §55 « Le groupe de relève reprend tout tel quel », docs/HORLOGER.md §22): the same
// rules between the groups in both raids. A wiped group spectates for the rest of the raid; a group whose boss fell (the
// Horloger: its world's guardian) spectates; a finished group relieves a wiped one in its very game — the relief's relay
// replays the wiped instance's steps from that relay's own storage (never a game's word) and marks its first own step
// (FLAG_RELIEF); its reports count from that step only. The Horloger relieves even while other groups play in that world.

import { env, runInDurableObject } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { FLAG_RELIEF, FLAG_SKIP, FLAG_VACANT, decodeHistory, emptyFrame, encodeHistory, exportGame, importGame, validClientFrame, type Frame } from "../src/coop";
import { worldCatalog } from "../src/raidHorlogerCatalog";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";
const EMBLEM = { shape: "star", primary: "#FFD27A", secondary: "#a66bff" };
const iso = (minutes: number) => new Date(Date.now() + minutes * 60000).toISOString();
const H1 = "0123456789abcdef";
const SERRE = worldCatalog("horloger_serre")!;
const GLACIER = worldCatalog("horloger_glacier")!;
const FORGE = worldCatalog("horloger_forge")!;

const room = (inst: string) => env.COOP_ROOMS.get(env.COOP_ROOMS.idFromName(inst));
const inRoom = runInDurableObject as unknown as (stub: unknown, cb: (room: any) => void) => Promise<void>;
const create = async (id: string, relieves?: string) =>
    (await (
        await room(id).fetch("https://coop/create", {
            method: "POST",
            headers: { "content-type": "application/json" },
            body: JSON.stringify({
                id,
                host: "p",
                level: { source: "raid", id: "raid:bras_droit", hash: "h", title: "Asterion · Bras droit" },
                raid: { instance_id: id, event_id: crypto.randomUUID(), branch: "bras_droit", revision: 23, ...(relieves ? { relieves } : {}) },
            }),
        })
    ).json()) as { ok?: boolean; prelude?: number; error?: string };

async function clan(tag: string, n: number) {
    const chief = await registerPlayer(`${tag}Chef`);
    const r = await api("POST", `${V}/clans`, { token: chief.token, body: { name: `Clan ${tag}`, tag, motto: "Ensemble.", emblem: EMBLEM, join_policy: "open" } });
    expect(r.status, JSON.stringify(r.body)).toBe(201);
    const id = r.body.data.clan.id as string;
    const players = [chief];
    for (let i = 1; i < n; ++i) {
        const p = await registerPlayer(`${tag}M${i}`);
        expect((await api("POST", `${V}/clans/${id}/join`, { token: p.token, body: {} })).status).toBe(200);
        players.push(p);
    }
    return { id, tag, players };
}

async function horlogerEvent(clans: { id: string; players: TestPlayer[] }[]): Promise<string> {
    const id = crypto.randomUUID();
    const now = new Date().toISOString();
    await env.DB.prepare(
        `INSERT INTO raid_events (id, kind, raid, format, clan_id, starts_at, lock_minutes, lock_at, ends_at, registration_open, capacity, clan_capacity, difficulty, rewards_text, published_at, created_at, updated_at)
         VALUES (?1, 'world', 'horloger', 'standard', NULL, ?2, 30, ?3, ?4, 1, 0, 50, 3, '', ?5, ?5, ?5)`,
    )
        .bind(id, iso(-30), iso(-60), iso(90), now)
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

const joinWorld = (ev: string, p: TestPlayer, world: string) => api("POST", `${V}/raids/events/${ev}/horloger/worlds/${world}/join`, { token: p.token, body: {} });

/** A group's instance of a world, its players seated and active (as its relay writes them), started 10 min ago. */
async function enterWorld(ev: string, players: TestPlayer[], world: string) {
    const j = await joinWorld(ev, players[0]!, world);
    expect(j.status, JSON.stringify(j.body)).toBe(200);
    const inst = j.body.data.instance.id as string;
    await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3 WHERE id = ?1").bind(inst, iso(-10), players.length).run();
    let seat = 0;
    for (const p of players)
        await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 0)")
            .bind(inst, p.id, seat++, iso(-10))
            .run();
    return inst;
}

const report = (p: TestPlayer, inst: string, body: Record<string, unknown>) =>
    api("POST", `${V}/raids/instances/${inst}/reports`, { token: p.token, body: { zone: 1, tick: 6000, hash: H1, ...body } });

/** A world's guardian fallen (its shared health gone: the fall and its objective, as storeBossDamage writes them). */
async function fall(ev: string, world: typeof SERRE, inst: string | null) {
    const now = new Date().toISOString();
    await env.DB.prepare("INSERT OR IGNORE INTO horloger_boss_falls (event_id, world, instance_id, fallen_at) VALUES (?1, ?2, ?3, ?4)").bind(ev, world.id, inst, now).run();
    await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, ?2, ?3, ?4, ?5)")
        .bind(ev, world.id, world.objectives.find((o) => o.role === "gigaboss")!.id, inst, now)
        .run();
}

describe("titan 23 / Horloger 6: the relay of a relief replays the wiped game", () => {
    it("the flag of the relief: the relay's only (a game's frame carrying it is refused), read back from the history", () => {
        const f: Frame = { ...emptyFrame(), flags: FLAG_VACANT | FLAG_RELIEF };
        expect(validClientFrame(f)).toBe(false);
        expect(validClientFrame({ ...emptyFrame(), flags: FLAG_SKIP })).toBe(true);
        expect(decodeHistory(encodeHistory([emptyFrame(), f], 0, 2, 1), 2, 1)).toEqual([emptyFrame(), f]);
    });

    it("its export read back exactly (the steps, the seats' frames, the branch's states); a malformed one is nothing", () => {
        const players = 8;
        const history: Frame[] = [];
        for (let t = 0; t < 700; ++t) for (let s = 0; s < players; ++s) history.push({ ...emptyFrame(), held: s === t % players ? 5 : 0, mx: s < 2 ? 1 : 0, flags: s >= 3 ? FLAG_VACANT : 0 });
        const game = { players, delay: 4, attempt: "a1", next: 700, seats: [], raidStates: [[0, 3, null], [500, 7, null]] as [number, number, number | null][], raidMask: 7, raidHeart: null };
        const back = importGame(exportGame(game, history))!;
        expect(back).not.toBeNull();
        expect(back.game).toMatchObject({ players, delay: 4, attempt: "a1", next: 700, raidMask: 7 });
        expect(back.game.raidStates).toEqual(game.raidStates);
        expect(back.history).toEqual(history);
        const bytes = exportGame(game, history);
        expect(importGame(bytes.subarray(0, bytes.length - 3))).toBeNull();
        expect(importGame(new Uint8Array([1, 2]))).toBeNull();
    });

    it("the relief's relay takes the wiped relay's game (its storage or its memory), its seats free; the relief's flag on its first own step", async () => {
        const wiped = crypto.randomUUID();
        const relief = crypto.randomUUID();
        expect((await create(wiped)).ok).toBe(true);
        // Not wiped: nothing to export.
        expect((await room(wiped).fetch("https://coop/export")).status).toBe(409);
        const steps = 50;
        await inRoom(room(wiped), (r) => {
            r.started = true;
            r.players = 8;
            r.delay = 3;
            r.attempt = "the-wiped-attempt";
            r.history = [];
            for (let t = 0; t < steps; ++t) for (let s = 0; s < 8; ++s) r.history.push({ ...emptyFrame(), held: s < 2 ? t + 1 : 0, flags: s < 2 ? 0 : FLAG_VACANT });
            r.next = steps;
            r.flushed = steps;
            r.raidStates = [[0, 3, null]];
            r.raidMask = 3;
            r.info.raid.wiped = true;
        });
        const made = await create(relief, wiped);
        expect(made.prelude).toBe(steps);
        // Asked again (a second join): the same step, never a second import.
        expect((await create(relief, wiped)).prelude).toBe(steps);
        await inRoom(room(relief), (r) => {
            expect(r.started).toBe(true);
            expect(r.next).toBe(steps);
            expect(r.attempt).toBe("the-wiped-attempt");
            expect(r.players).toBe(8);
            expect(r.history.length).toBe(steps * 8);
            expect(r.history[9].held).toBe(2);
            expect(r.seats.every((s: { vacant: boolean; absent: boolean }) => s.vacant && s.absent)).toBe(true);
            expect(r.info.raid.reliefAt).toBe(steps);
            // Nobody in play: the steps stand still. A player of the relief in play from this step: its first step carries the
            // relief's flag on every seat's frame, the next ones no more.
            const s0 = r.seats[0];
            s0.vacant = false;
            s0.absent = false;
            s0.playerId = "p1";
            s0.pending = [emptyFrame(), emptyFrame()];
            r.flush();
            expect(r.next).toBe(steps + 2);
            for (let k = 0; k < 8; ++k) expect(r.history[steps * 8 + k].flags & FLAG_RELIEF).toBe(FLAG_RELIEF);
            for (let k = 0; k < 8; ++k) expect(r.history[(steps + 1) * 8 + k].flags & FLAG_RELIEF).toBe(0);
        });
        // Its stored game: a restart of the relief's object finds it again.
        const stored = (await room(relief).fetch("https://coop/status").then((x) => x.json())) as { raid: { stored: number } };
        expect(stored.raid.stored).toBeGreaterThanOrEqual(steps);
    });
});

describe("Horloger 6 / 7: the rules between the groups", () => {
    it("Horloger 7: a finished group goes first to a world no group has started (the order of the hours), spectates once every world is taken, then relieves a wiped group while another clan plays there; a wiped player never comes back", { timeout: 180000 }, async () => {
        const a = await clan("RELA", 16); // groups 1 (players 0..7) and 2 (8..15)
        const b = await clan("RELB", 1);
        const ev = await horlogerEvent([a, b]);
        const g1 = a.players.slice(0, 2);
        const g2 = a.players.slice(8, 10);
        const serreA = await enterWorld(ev, g1, SERRE.id);
        const glacierA = await enterWorld(ev, g2, GLACIER.id);
        const serreB = await enterWorld(ev, b.players, SERRE.id);
        expect(new Set([serreA, glacierA, serreB]).size).toBe(3);
        // The Glacier's guardian falls: group 2 finished its world. La Serre and the Glacier are started: it goes to la Forge
        // (the first world nobody started, in the order of the hours), whatever world its player asks.
        await fall(ev, GLACIER, glacierA);
        const sent = await joinWorld(ev, g2[1]!, GLACIER.id);
        expect(sent.status, JSON.stringify(sent.body)).toBe(200);
        expect(sent.body.data.spectator).toBe(false);
        expect(sent.body.data.instance.part).toBe(FORGE.id);
        const forgeA = sent.body.data.instance.id as string;
        expect(forgeA).not.toBe(glacierA);
        const row = await env.DB.prepare("SELECT group_no, clan_id, relieves FROM raid_instances WHERE id = ?1").bind(forgeA).first<{ group_no: number; clan_id: string; relieves: string | null }>();
        expect(row).toMatchObject({ group_no: 2, clan_id: a.id, relieves: null });
        // The whole group goes (its placements, journaled); its games see it at their next look (its spectators' watch).
        const placed = await env.DB.prepare("SELECT instance_id FROM raid_placements WHERE event_id = ?1 AND player_id = ?2").bind(ev, g2[0]!.id).first<{ instance_id: string }>();
        expect(placed!.instance_id).toBe(forgeA);
        const logged = await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_placement_log WHERE event_id = ?1 AND to_instance = ?2 AND reason = 'monde_libre'").bind(ev, forgeA).first<{ n: number }>();
        expect(logged!.n).toBeGreaterThanOrEqual(1);
        const seen = await api("GET", `${V}/raids/instances/${glacierA}/watch`, { token: g2[0]!.token });
        expect(seen.body.data.group).toMatchObject({ state: "en_jeu", instance_id: forgeA, part: FORGE.id, free_world: true, relieves_group: null });
        // Its other player asks the Glacier (its old world) or la Serre: the Forge, where the server sent the group.
        for (const world of [GLACIER.id, SERRE.id]) {
            const j = await joinWorld(ev, g2[0]!, world);
            expect(j.status, JSON.stringify(j.body)).toBe(200);
            expect(j.body.data.spectator).toBe(false);
            expect(j.body.data.instance.id).toBe(forgeA);
        }
        // Every other world started (RELB enters them): the Forge's guardian falls, no world is left to start — group 2
        // spectates, whatever world it asks (never a second one).
        for (const w of ["horloger_ruines", "horloger_archives", "horloger_cadran"]) await enterWorld(ev, b.players, w);
        await fall(ev, FORGE, forgeA);
        for (const world of [FORGE.id, SERRE.id, "horloger_ruines"]) {
            const j = await joinWorld(ev, g2[1]!, world);
            expect(j.status, JSON.stringify(j.body)).toBe(200);
            expect(j.body.data.spectator).toBe(true);
            expect(j.body.data.finished).toBe(true);
            expect(j.body.data.instance.id).toBe(forgeA);
        }
        // Its relay's socket only watches (the generic rule of a finished instance).
        const watch = await api("GET", `${V}/raids/instances/${forgeA}/watch`, { token: g2[0]!.token });
        expect(watch.body.data.group.state).toBe("spectateur");
        expect(watch.body.data.final_open).toBe(false);
        // Group 1 wiped in la Serre (its games' majority), RELB still playing there: group 2 relieves it at once (the server's
        // answer to the call), in la Serre.
        for (const p of g1) await report(p, serreA, { kind: "wipe", zone: 1, tick: 9000 });
        const wipedRow = await env.DB.prepare("SELECT wiped_zone FROM raid_instances WHERE id = ?1").bind(serreA).first<{ wiped_zone: number | null }>();
        expect(wipedRow!.wiped_zone).toBe(1);
        const reliefRow = await env.DB.prepare("SELECT * FROM raid_instances WHERE relieves = ?1").bind(serreA).first<{ id: string; group_no: number; branch: string; clan_id: string }>();
        expect(reliefRow).not.toBeNull();
        expect(reliefRow!.group_no).toBe(2);
        expect(reliefRow!.branch).toBe(SERRE.id);
        expect(reliefRow!.clan_id).toBe(a.id);
        const serreBRow = await env.DB.prepare("SELECT wiped_zone FROM raid_instances WHERE id = ?1").bind(serreB).first<{ wiped_zone: number | null }>();
        expect(serreBRow!.wiped_zone).toBeNull(); // the other group plays on
        // Group 2's players join the relief, whatever world they ask (the Dôme's choice, or the spectator's look).
        const back = await joinWorld(ev, g2[0]!, GLACIER.id);
        expect(back.status, JSON.stringify(back.body)).toBe(200);
        expect(back.body.data.spectator).toBe(false);
        expect(back.body.data.instance.id).toBe(reliefRow!.id);
        expect(back.body.data.instance.part).toBe(SERRE.id);
        expect(back.body.data.instance.relieves).toBe(serreA);
        const relieved = await api("GET", `${V}/raids/instances/${forgeA}/watch`, { token: g2[0]!.token });
        expect(relieved.body.data.group).toMatchObject({ state: "en_jeu", instance_id: reliefRow!.id, relieves_group: 1, free_world: false });
        // A wiped player only watches, for the rest of the raid, in any world.
        for (const world of [SERRE.id, "horloger_forge"]) {
            const j = await joinWorld(ev, g1[0]!, world);
            expect(j.status).toBe(200);
            expect(j.body.data.spectator).toBe(true);
            expect(j.body.data.instance.id).toBe(serreA);
        }
        // A second call is answered by nobody: no finished group is left (the place waits).
        const calls = await api("GET", `${V}/raids/instances/${serreA}/watch`, { token: g1[0]!.token });
        expect(calls.body.data.group.state).toBe("elimine");
    });

    it("Horloger 7: at a guardian's fall the server sends its groups itself — two groups to two worlds in the order of the hours, never twice for one fall; a wiped group's place waits while a world nobody started remains", { timeout: 180000 }, async () => {
        const a = await clan("RELD", 24); // groups 1, 2 and 3
        const ev = await horlogerEvent([a]);
        const g1 = a.players.slice(0, 2);
        const g2 = a.players.slice(8, 10);
        const g3 = a.players.slice(16, 18);
        const serre = await enterWorld(ev, g1, SERRE.id);
        const glacier = await enterWorld(ev, g2, GLACIER.id);
        const forge = await enterWorld(ev, g3, FORGE.id);
        const { answerCallsAfterFall } = await import("../src/raidWipe");
        const { freeWorldOf, worldMasks } = await import("../src/raidHorloger");
        const { doneOf } = await import("../src/raidMap");
        const current = async (group: number) =>
            (await env.DB.prepare("SELECT id, branch, relieves FROM raid_instances WHERE event_id = ?1 AND clan_id = ?2 AND group_no = ?3 ORDER BY created_at DESC, id DESC LIMIT 1")
                .bind(ev, a.id, group)
                .first<{ id: string; branch: string; relieves: string | null }>())!;
        const relieved = (wiped: string) => env.DB.prepare("SELECT group_no FROM raid_instances WHERE relieves = ?1").bind(wiped).first<{ group_no: number }>();
        expect((await freeWorldOf(env.DB, ev, worldMasks(await doneOf(env.DB, ev))))!.id).toBe("horloger_ruines");
        // La Serre's and the Glacier's guardians fall: group 1 to les Ruines, group 2 to les Archives (la Forge is played).
        await fall(ev, SERRE, serre);
        await answerCallsAfterFall(env.DB, ev, SERRE.id);
        await fall(ev, GLACIER, glacier);
        await answerCallsAfterFall(env.DB, ev, GLACIER.id);
        expect((await current(1)).branch).toBe("horloger_ruines");
        expect((await current(2)).branch).toBe("horloger_archives");
        // Told again (another report of the fall): never a second world for the same finished instance.
        await answerCallsAfterFall(env.DB, ev, SERRE.id);
        expect((await current(1)).branch).toBe("horloger_ruines");
        // Group 3 wiped in la Forge: its place waits (nobody finished).
        for (const p of g3) await report(p, forge, { kind: "wipe", zone: 1, tick: 9000 });
        expect(await relieved(forge)).toBeNull();
        // Les Ruines' guardian falls: le Cadran was never started — group 1 goes there, not to the wiped group's place.
        await fall(ev, worldCatalog("horloger_ruines")!, (await current(1)).id);
        await answerCallsAfterFall(env.DB, ev, "horloger_ruines");
        expect((await current(1)).branch).toBe("horloger_cadran");
        expect(await relieved(forge)).toBeNull();
        expect(await freeWorldOf(env.DB, ev, worldMasks(await doneOf(env.DB, ev)))).toBeNull();
        // Les Archives' guardian falls: every world is taken — group 2 spectates, and relieves group 3 in la Forge at once.
        await fall(ev, worldCatalog("horloger_archives")!, (await current(2)).id);
        await answerCallsAfterFall(env.DB, ev, "horloger_archives");
        expect((await relieved(forge))?.group_no).toBe(2);
        expect((await current(2)).branch).toBe(FORGE.id);
        expect((await current(2)).relieves).toBe(forge);
    });

    it("a relief's reports count from its own first step: before it refused, its pace measured on its own steps; one part of a guardian for the chain", { timeout: 60000 }, async () => {
        const a = await clan("RELC", 2);
        const ev = await horlogerEvent([a]);
        const inst = await enterWorld(ev, a.players, SERRE.id);
        const relief = crypto.randomUUID();
        await env.DB.prepare(
            `INSERT INTO raid_instances (id, event_id, clan_id, group_no, branch, zone, players, created_at, updated_at, start_zone, relieves, prelude, started_at)
             VALUES (?1, ?2, ?3, 2, ?4, 1, 2, ?5, ?5, 1, ?6, 60000, ?7)`,
        )
            .bind(relief, ev, a.id, SERRE.id, new Date().toISOString(), inst, iso(-5))
            .run();
        let seat = 0;
        for (const p of a.players)
            await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 60001)")
                .bind(relief, p.id, seat++, iso(-5))
                .run();
        const before = await report(a.players[0]!, relief, { kind: "zone", zone: 1, tick: 59000 });
        expect(before.body.data.status).toBe("rejected");
        expect(before.body.data.reason).toContain("avant la relève");
        // 5 min of its own (36 000 steps) after 60 000 replayed: plausible (it would not be without its prelude).
        const after = await report(a.players[0]!, relief, { kind: "zone", zone: 1, tick: 90000 });
        expect(after.body.data.status).not.toBe("rejected");
        // One part of the Serre's guardian for the wiped instance and its relief (the relief goes on with that part).
        const { damageKeyOf } = await import("../src/raidHorloger");
        expect(await damageKeyOf(env.DB, relief)).toBe(inst);
        expect(await damageKeyOf(env.DB, inst)).toBe(inst);
    });
});
