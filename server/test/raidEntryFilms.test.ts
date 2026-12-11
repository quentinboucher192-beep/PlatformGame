// Titan 20 / Horloger 4 (docs/RAIDS.md §50, src/raidEntryFilms.ts): the entry film of each raid's gigaboss holds its arena a
// fixed number of steps at the group's first arrival (game/raid/EntryFilms.h). The server knows the same steps per catalog
// and refuses a report of the fight whose step comes before the hold is over (from the instance's « zones » report of that
// arrival); an instance that began in the arena (a retake there) plays no film.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { ENTRY_FILMS, ENTRY_SLACK_TICKS, arrivalTick, entryFilmOf, entryHoldProblem, holdTicksOf } from "../src/raidEntryFilms";
import { catalogById } from "../src/raidMap";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { raidGroups } from "./raidGroups";

beforeEach(seedAll);

const V = "/api/v1";
const EMBLEM = { shape: "star", primary: "#FFD27A", secondary: "#a66bff" };
const iso = (minutes: number) => new Date(Date.now() + minutes * 60000).toISOString();
const H1 = "0123456789abcdef";

describe("titan 20 / Horloger 4: the entry films' holds", () => {
    it("names the fifteen gigaboss, each of a catalog with its arena, with the game's steps", () => {
        expect(ENTRY_FILMS).toHaveLength(15);
        expect(new Set(ENTRY_FILMS.map((f) => f.catalog)).size).toBe(15);
        expect(new Set(ENTRY_FILMS.map((f) => f.bit))).toEqual(new Set([...Array(15).keys()]));
        for (const f of ENTRY_FILMS) {
            const cat = catalogById(f.catalog);
            expect(cat, f.catalog).toBeDefined();
            expect(cat!.zones.some((z) => (z as { boss?: boolean }).boss), f.catalog).toBe(true);
            expect(f.hold_ticks).toBe(holdTicksOf(f));
            expect(f.seconds).toBeGreaterThanOrEqual(8);
            expect(f.seconds).toBeLessThanOrEqual(12);
        }
        expect(entryFilmOf("asterion_crane")?.boss).toBe("skullmaw");
        expect(entryFilmOf("horloger_montee")?.boss).toBe("innomme");
        expect(entryFilmOf("inconnu")).toBeUndefined();
    });

    it("takes the first arrival in the arena from the « zones » reports, and refuses the fight before the hold is over", () => {
        const values = ["7:9000:" + H1 + ":7,7,0,0,0,0,0,0", "8:9600:" + H1 + ":8,7,0,0,0,0,0,0", "8:9500:" + H1 + ":8,0,0,0,0,0,0,0", "x"];
        expect(arrivalTick(values, 8)).toBe(9500);
        expect(arrivalTick(values, 2)).toBeUndefined();
        const f = entryFilmOf("asterion_crane")!;
        const end = 9500 + f.hold_ticks;
        expect(entryHoldProblem(f, 0, 8, 9500, end - ENTRY_SLACK_TICKS - 1)).toContain("film d'entrée");
        expect(entryHoldProblem(f, 0, 8, 9500, end - ENTRY_SLACK_TICKS)).toBe("");
        expect(entryHoldProblem(f, 0, 8, 9500, end + 600)).toBe("");
        // Begun in the arena (a retake there): no film; no arrival known: nothing to compare with.
        expect(entryHoldProblem(f, 8, 8, 9500, 9501)).toBe("");
        expect(entryHoldProblem(f, null, 8, undefined, 9501)).toBe("");
    });
});

// ------------------------------------------------------------------------------------------------ through the reports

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
    return { id, players };
}

async function runningEvent(c: { id: string; players: TestPlayer[] }): Promise<string> {
    const id = crypto.randomUUID();
    const now = new Date().toISOString();
    await env.DB.prepare(
        `INSERT INTO raid_events (id, kind, raid, format, clan_id, starts_at, lock_minutes, lock_at, ends_at, registration_open, capacity, clan_capacity, difficulty, rewards_text, published_at, created_at, updated_at)
         VALUES (?1, 'world', 'asterion', 'standard', NULL, ?2, 30, ?3, ?4, 1, 0, 50, 3, '', ?5, ?5, ?5)`,
    )
        .bind(id, iso(-30), iso(-60), iso(50), now)
        .run();
    await env.DB.prepare("INSERT INTO raid_clan_entries (event_id, clan_id, registered_by, leader_id, instructions, created_at, updated_at) VALUES (?1, ?2, ?3, ?3, '', ?4, ?4)")
        .bind(id, c.id, c.players[0]!.id, now)
        .run();
    let k = 0;
    for (const p of c.players)
        await env.DB.prepare("INSERT INTO raid_registrations (event_id, player_id, clan_id, created_at) VALUES (?1, ?2, ?3, ?4)")
            .bind(id, p.id, c.id, new Date(Date.now() - 60000 + ++k * 10).toISOString())
            .run();
    await raidGroups(id, c.id, { bras_droit: c.players });
    // The lair of the right arm reachable (its wrist broken, the Épaule's guard beaten).
    for (const o of ["epaule_arene", "poignet_verrou", "poignet_embuscade_1", "poignet_embuscade_2", "poignet_embuscade_3", "poignet_galerie_1", "veine_generateur", "avantbras_generateur"])
        await env.DB.prepare("INSERT OR IGNORE INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, 'asterion_bras_droit', ?3, NULL, ?2)")
            .bind(id, now, o)
            .run();
    return id;
}

async function instanceOf(event: string, players: TestPlayer[], startZone: number | null): Promise<string> {
    const r = await api("POST", `${V}/raids/events/${event}/instance`, { token: players[0]!.token, body: {} });
    expect(r.status, JSON.stringify(r.body)).toBe(200);
    const id = r.body.data.instance.id as string;
    await env.DB.prepare("UPDATE raid_instances SET started_at = ?2, players = ?3, start_zone = ?4 WHERE id = ?1").bind(id, iso(-25), players.length, startZone).run();
    let seat = 0;
    for (const p of players)
        await env.DB.prepare("INSERT OR REPLACE INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, 1, ?4, NULL, 0)")
            .bind(id, p.id, seat++, iso(-25))
            .run();
    return id;
}

const send = (p: TestPlayer, inst: string, body: Record<string, unknown>) =>
    api("POST", `${V}/raids/instances/${inst}/reports`, { token: p.token, body: { zone: 8, hash: H1, ...body } });
const seats8 = [8, 0, 0, 0, 0, 0, 0, 0];

describe("titan 20: a report of Pyroclast's fight waits for its entry film", () => {
    it("refuses the fight's start before the hold is over, accepts it after", async () => {
        const a = await clan("FILM", 1);
        const ev = await runningEvent(a);
        const inst = await instanceOf(ev, a.players, 0);
        const p = a.players[0]!;
        const hold = entryFilmOf("asterion_bras_droit")!.hold_ticks;
        expect((await send(p, inst, { kind: "zones", tick: 60000, seats: seats8 })).body.data.status).toBe("accepted");
        const early = await send(p, inst, { kind: "boss", phase: 1, tick: 60000 + 30 });
        expect(early.body.data).toMatchObject({ status: "rejected", reason: "combat avant la fin du film d'entrée de l'arène" });
        const late = await send(p, inst, { kind: "boss", phase: 2, tick: 60000 + hold + 240 });
        expect(late.body.data.status).toBe("accepted");
    });

    it("plays no film in an instance begun in the arena (a retake there)", async () => {
        const a = await clan("REPR", 1);
        const ev = await runningEvent(a);
        const inst = await instanceOf(ev, a.players, 8);
        const p = a.players[0]!;
        expect((await send(p, inst, { kind: "zones", tick: 60000, seats: seats8 })).body.data.status).toBe("accepted");
        expect((await send(p, inst, { kind: "boss", phase: 1, tick: 60000 + 30 })).body.data.status).toBe("accepted");
    });
});
