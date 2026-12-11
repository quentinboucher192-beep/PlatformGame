// Raids, docs/RAIDS.md §52 (raids.ts deleteEvent): « Supprimer l'événement ». An event is no longer cancelled but
// deleted, with every row that depends on it, in one batch: ADMINISTRATION › Raids (administrators only, the role read
// from the session) deletes a draft at once, a published event not started with its registrations, groups, invitations
// and reminders (every registered player and each registered clan's chief told), a finished one with its catch-up
// sessions (the rewards already granted stay); never one being played. A clan raid cancelled by its organizer is deleted
// the same way. Migration 0301 deletes the events cancelled before. The notifications that link to a deleted event say so.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { raidTick } from "../src/raids";
import { PARTICIPATION_TICKS } from "../src/raidRewards";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";
const EMBLEM = { shape: "star", primary: "#FFD27A", secondary: "#a66bff" };
const iso = (minutes: number) => new Date(Date.now() + minutes * 60000).toISOString();

interface Team {
    id: string;
    tag: string;
    chief: TestPlayer;
    off: TestPlayer[];
    mem: TestPlayer[];
}

/** A clan with its chief, officers and members (all through the API). */
async function team(tag: string, officers: number, members: number): Promise<Team> {
    const chief = await registerPlayer(`${tag}Chef`);
    const r = await api("POST", `${V}/clans`, {
        token: chief.token,
        body: { name: `Clan ${tag}`, tag, motto: "Une phase à la fois.", emblem: EMBLEM, join_policy: "open" },
    });
    expect(r.status, JSON.stringify(r.body)).toBe(201);
    const id = r.body.data.clan.id as string;
    const off: TestPlayer[] = [];
    const mem: TestPlayer[] = [];
    for (let i = 0; i < officers + members; ++i) {
        const p = await registerPlayer(i < officers ? `${tag}Off${i + 1}` : `${tag}Mem${i - officers + 1}`);
        expect((await api("POST", `${V}/clans/${id}/join`, { token: p.token, body: {} })).status).toBe(200);
        if (i < officers) {
            expect((await api("PATCH", `${V}/clans/${id}/members/${p.id}`, { token: chief.token, body: { role: "officer" } })).status).toBe(200);
            off.push(p);
        } else mem.push(p);
    }
    return { id, tag, chief, off, mem };
}

async function admin(name = "AdminSuppr"): Promise<TestPlayer> {
    const p = await registerPlayer(name);
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
    return p;
}

/** A draft of `a` starting in `minutes`. */
async function draft(a: TestPlayer, minutes = 3 * 24 * 60, extra: Record<string, unknown> = {}): Promise<string> {
    const c = await api("POST", `${V}/admin/raids`, { token: a.token, body: { format: "standard", starts_at: iso(minutes), difficulty: 4, ...extra } });
    expect(c.status, JSON.stringify(c.body)).toBe(201);
    return c.body.data.event.id as string;
}

/** A world event published by `a`, starting in `minutes`. */
async function published(a: TestPlayer, minutes = 3 * 24 * 60, extra: Record<string, unknown> = {}): Promise<string> {
    const id = await draft(a, minutes, extra);
    const p = await api("POST", `${V}/admin/raids/${id}/publish`, { token: a.token });
    expect(p.status, JSON.stringify(p.body)).toBe(200);
    return id;
}

/** An event written straight into the database, from `start` to `end` (minutes from now). */
async function rawEvent(start: number, end: number, o: { kind?: "world" | "clan"; clan?: string; catchupOf?: string; published?: boolean } = {}): Promise<string> {
    const id = crypto.randomUUID();
    const now = new Date().toISOString();
    await env.DB.prepare(
        `INSERT INTO raid_events (id, kind, raid, format, clan_id, starts_at, lock_minutes, lock_at, ends_at, registration_open, capacity, clan_capacity, difficulty,
           rewards_text, published_at, created_at, updated_at, catchup_of)
         VALUES (?1, ?2, 'asterion', 'standard', ?3, ?4, 30, ?5, ?6, 1, 0, 50, 3, '', ?7, ?8, ?8, ?9)`,
    )
        .bind(id, o.kind ?? "world", o.clan ?? null, iso(start), iso(start - 30), iso(end), o.published === false ? null : now, now, o.catchupOf ?? null)
        .run();
    return id;
}

/** `t` registered to `ev` (its chief as the entry's author), and `players` of it. */
async function enter(ev: string, t: Team, players: TestPlayer[]): Promise<void> {
    const now = new Date().toISOString();
    await env.DB.prepare("INSERT INTO raid_clan_entries (event_id, clan_id, registered_by, leader_id, instructions, created_at, updated_at) VALUES (?1, ?2, ?3, ?3, 'Groupe 1 : bras droit.', ?4, ?4)")
        .bind(ev, t.id, t.chief.id, now)
        .run();
    let k = 0;
    for (const p of players)
        await env.DB.prepare("INSERT INTO raid_registrations (event_id, player_id, clan_id, created_at) VALUES (?1, ?2, ?3, ?4)")
            .bind(ev, p.id, t.id, new Date(Date.now() - 60000 + ++k * 10).toISOString())
            .run();
}

/**
 * One row in every table that depends on an event (those with a foreign key to raid_events and the two without), as a
 * played raid leaves them: an instance with its member, reports, acceptances and refusals, placements, objectives,
 * contributions, a gigaboss fight, the heart, the world's journal, a spectator, a review, the Horloger's tables.
 */
async function played(ev: string, t: Team, p: TestPlayer): Promise<string> {
    const inst = crypto.randomUUID();
    const at = iso(-60);
    const s = (sql: string, ...b: unknown[]) => env.DB.prepare(sql).bind(...b);
    await env.DB.batch([
        s("INSERT INTO raid_instances (id, event_id, clan_id, group_no, branch, zone, players, started_at, created_at, updated_at) VALUES (?1, ?2, ?3, 1, 'asterion_bras_droit', 1, 1, ?4, ?4, ?4)", inst, ev, t.id, at),
        s("INSERT INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, seat_from) VALUES (?1, ?2, 0, 1, ?3, 0)", inst, p.id, at),
        s("INSERT INTO raid_reports (instance_id, report_key, player_id, value, tick, created_at) VALUES (?1, 'r:100', ?2, 'x', 100, ?3)", inst, p.id, at),
        s("INSERT INTO raid_accepted (instance_id, report_key, value, accepted_at) VALUES (?1, 'r:100', 'x', ?2)", inst, at),
        s("INSERT INTO raid_report_rejections (instance_id, report_key, player_id, value, reason, created_at) VALUES (?1, 'r:90', ?2, 'y', 'test', ?3)", inst, p.id, at),
        s("INSERT INTO raid_placements (event_id, player_id, clan_id, branch, instance_id, reason, created_at, updated_at) VALUES (?1, ?2, ?3, 'bras_droit', ?4, 'choix', ?5, ?5)", ev, p.id, t.id, inst, at),
        s("INSERT INTO raid_placement_log (event_id, player_id, to_instance, reason, created_at) VALUES (?1, ?2, ?3, 'choix', ?4)", ev, p.id, inst, at),
        s("INSERT INTO raid_branch_objectives (event_id, branch, objective_id, instance_id, accepted_at) VALUES (?1, 'asterion_bras_droit', 'o1', ?2, ?3)", ev, inst, at),
        s(
            `INSERT INTO raid_contributions (instance_id, event_id, seat, from_tick, player_id, damage, boss_damage, ticks, tick, accepted_at)
             VALUES (?1, ?2, 0, 0, ?3, 900, 500, ?4, 1000, ?5)`,
            inst, ev, p.id, PARTICIPATION_TICKS, at,
        ),
        s("INSERT INTO raid_gigaboss_fights (instance_id, event_id, branch, boss, phase, updated_at) VALUES (?1, ?2, 'asterion_bras_droit', 'Pyroclast', 2, ?3)", inst, ev, at),
        s("INSERT INTO raid_heart_damage (event_id, instance_id, damage, tick, accepted_at) VALUES (?1, ?2, 100, 1, ?3)", ev, inst, at),
        s("INSERT INTO raid_heart_events (event_id, opened_at) VALUES (?1, ?2)", ev, at),
        s("INSERT INTO raid_zone_completions (event_id, branch, zone, instance_id, completed_at) VALUES (?1, 'asterion_bras_droit', 1, ?2, ?3)", ev, inst, at),
        s(
            `INSERT INTO raid_zone_contributions (instance_id, event_id, branch, zone, seat, from_tick, player_id, mechanisms, tick, accepted_at)
             VALUES (?1, ?2, 'asterion_bras_droit', 1, 0, 0, ?3, 2, 1000, ?4)`,
            inst, ev, p.id, at,
        ),
        s("INSERT INTO raid_world_journal (event_id, kind, code, message, created_at) VALUES (?1, 'info', 'start', 'Début', ?2)", ev, at),
        s("INSERT INTO raid_spectators (event_id, player_id, instance_id, branch, zone, created_at) VALUES (?1, ?2, ?3, 'asterion_bras_droit', 1, ?4)", ev, p.id, inst, at),
        s("INSERT INTO raid_reviews (id, event_id, player_id, stars, body, created_at) VALUES (?1, ?2, ?3, 4, 'Bien.', ?4)", crypto.randomUUID(), ev, p.id, at),
        s("INSERT INTO raid_reminders_sent (event_id, player_id, offset_minutes, starts_at, sent_at) VALUES (?1, ?2, 60, ?3, ?3)", ev, p.id, at),
        s("INSERT INTO horloger_mission_players (event_id, world, mission_id, player_id, instance_id, seat, accepted_at) VALUES (?1, 'w1', 'm1', ?2, ?3, 0, ?4)", ev, p.id, inst, at),
        s("INSERT INTO horloger_world_repairs (event_id, world, instance_id, repaired_at) VALUES (?1, 'w1', ?2, ?3)", ev, inst, at),
        s("INSERT INTO horloger_boss_damage (event_id, world, instance_id, damage, updated_at) VALUES (?1, 'w1', ?2, 10, ?3)", ev, inst, at),
        s("INSERT INTO horloger_boss_falls (event_id, world, instance_id, fallen_at) VALUES (?1, 'w1', ?2, ?3)", ev, inst, at),
    ]);
    return inst;
}

/** Every table that depends on an event, with its column naming the event. */
const DEPENDENT: [string, string][] = [
    ["raid_clan_entries", "event_id"],
    ["raid_registrations", "event_id"],
    ["raid_invitations", "event_id"],
    ["raid_reminders_sent", "event_id"],
    ["raid_instances", "event_id"],
    ["raid_placements", "event_id"],
    ["raid_placement_log", "event_id"],
    ["raid_branch_objectives", "event_id"],
    ["raid_contributions", "event_id"],
    ["raid_gigaboss_fights", "event_id"],
    ["raid_heart_damage", "event_id"],
    ["raid_heart_events", "event_id"],
    ["raid_zone_completions", "event_id"],
    ["raid_zone_contributions", "event_id"],
    ["raid_world_journal", "event_id"],
    ["raid_event_results", "event_id"],
    ["raid_spectators", "event_id"],
    ["raid_reviews", "event_id"],
    ["horloger_mission_players", "event_id"],
    ["horloger_world_repairs", "event_id"],
    ["horloger_boss_damage", "event_id"],
    ["horloger_boss_falls", "event_id"],
    ["raid_events", "id"],
    ["raid_events", "catchup_of"],
];
const count = async (sql: string, ...binds: unknown[]) => (await env.DB.prepare(sql).bind(...binds).first<{ n: number }>())!.n;
/** The rows left about `ev` in every dependent table (the tables of its instances included), only those not empty. */
async function leftOf(ev: string): Promise<Record<string, number>> {
    const out: Record<string, number> = {};
    for (const [t, c] of DEPENDENT) {
        const n = await count(`SELECT COUNT(*) AS n FROM ${t} WHERE ${c} = ?1`, ev);
        if (n) out[`${t}.${c}`] = n;
    }
    for (const t of ["raid_instance_members", "raid_reports", "raid_accepted", "raid_report_rejections"]) {
        const n = await count(`SELECT COUNT(*) AS n FROM ${t} WHERE instance_id IN (SELECT id FROM raid_instances WHERE event_id = ?1)`, ev);
        if (n) out[t] = n;
    }
    return out;
}

const del = (a: TestPlayer, id: string, body: Record<string, unknown> = {}) => api("DELETE", `${V}/admin/raids/${id}`, { token: a.token, body });

async function raidNotes(p: TestPlayer): Promise<{ text: string; data: Record<string, unknown> }[]> {
    const r = await api("GET", `${V}/notifications?filter=raids&limit=50`, { token: p.token });
    expect(r.status).toBe(200);
    return r.body.data.notifications;
}
const cancelledNotes = async (p: TestPlayer) => (await raidNotes(p)).filter((n) => n.data.event === "cancelled");

async function journal(a: TestPlayer) {
    const log = await api("GET", `${V}/admin/log?kind=raid`, { token: a.token });
    expect(log.status).toBe(200);
    return log.body.data.entries as { action: string; reason: string | null; raid: Record<string, unknown> }[];
}

describe("raids §52: « Supprimer l'événement », administrators only", () => {
    it("anyone else: the route does not exist (the role read from the session, never from the request); nothing deleted", async () => {
        const a = await admin();
        const aube = await team("AUBE", 1, 0);
        const id = await published(a);
        expect((await api("DELETE", `${V}/admin/raids/${id}`, { body: {} })).status).toBe(401);
        for (const p of [aube.chief, aube.off[0]!]) {
            const r = await api("DELETE", `${V}/admin/raids/${id}`, { token: p.token, body: { role: "admin" }, headers: { "x-role": "admin" } });
            expect(r.status).toBe(404);
        }
        // An administrator whose role was taken back, with the same session.
        await env.DB.prepare("UPDATE players SET role = 'player' WHERE id = ?1").bind(a.id).run();
        expect((await del(a, id)).status).toBe(404);
        // A clan raid is not deleted through the administrators' route.
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(a.id).run();
        const clanRaid = await rawEvent(24 * 60, 25 * 60, { kind: "clan", clan: aube.id });
        expect((await del(a, clanRaid)).status).toBe(404);
        expect((await del(a, "pas-un-id")).status).toBe(404);
        expect(await count("SELECT COUNT(*) AS n FROM raid_events")).toBe(2);
        expect((await journal(a)).some((e) => e.action === "admin_raid_deleted")).toBe(false);
    });

    it("a draft: deleted at once, nobody told; the Journal keeps it with its reason", async () => {
        const a = await admin();
        const aube = await team("AUBE", 0, 1);
        const id = await draft(a);
        const r = await del(a, id, { reason: "Erreur d'horaire" });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        expect(r.body.data).toEqual({ deleted: true, state: "brouillon", notified: 0, catchups: 0 });
        expect(await leftOf(id)).toEqual({});
        expect((await api("GET", `${V}/admin/raids`, { token: a.token })).body.data.events).toEqual([]);
        expect(await raidNotes(aube.chief)).toEqual([]);
        expect((await del(a, id)).status).toBe(404); // already gone
        const entry = (await journal(a)).find((e) => e.action === "admin_raid_deleted")!;
        expect(entry.reason).toBe("Erreur d'horaire");
        expect(entry.raid).toMatchObject({ id, name: "Asterion", format: "standard", state: "brouillon", notified: 0, players: 0, clans: 0, catchups: 0 });
    });

    it("published, not started: deleted with its registrations, groups, invitations and reminders; the registered players and each registered clan's chief told", async () => {
        const a = await admin();
        const aube = await team("AUBE", 1, 2);
        const nebu = await team("NEBU", 0, 1);
        const solo = await team("SOLO", 0, 0);
        const id = await published(a);
        const ev = (await api("GET", `${V}/admin/raids/${id}`, { token: a.token })).body.data.event;
        // AUBE registered by its officer (its chief and officer not registered as players), NEBU by its chief.
        expect((await api("POST", `${V}/raids/events/${id}/clan`, { token: aube.off[0]!.token })).status).toBe(201);
        expect((await api("POST", `${V}/raids/events/${id}/clan`, { token: nebu.chief.token })).status).toBe(201);
        for (const p of [aube.mem[0]!, aube.mem[1]!, nebu.chief, nebu.mem[0]!])
            expect((await api("POST", `${V}/raids/events/${id}/register`, { token: p.token })).status).toBe(201);
        expect((await api("PATCH", `${V}/raids/events/${id}/clan`, { token: aube.off[0]!.token, body: { leader_id: aube.mem[0]!.id, instructions: "Bras droit." } })).status).toBe(200);
        // A registered player who turned the raid notifications off is not told; a reminder already sent is forgotten.
        expect((await api("PUT", `${V}/notifications/settings`, { token: aube.mem[1]!.token, body: { raid: false } })).status).toBe(200);
        await env.DB.prepare("INSERT INTO raid_reminders_sent (event_id, player_id, offset_minutes, starts_at, sent_at) VALUES (?1, ?2, 1440, ?3, ?4)")
            .bind(id, aube.mem[0]!.id, ev.starts_at, new Date().toISOString())
            .run();
        expect(Object.keys(await leftOf(id)).sort()).toEqual(["raid_clan_entries.event_id", "raid_events.id", "raid_registrations.event_id", "raid_reminders_sent.event_id"]);
        // The event's sheet (its groups) exists for the members.
        expect((await api("GET", `${V}/raids/events/${id}`, { token: aube.mem[0]!.token })).body.data.groups.length).toBeGreaterThan(0);

        const r = await del(a, id);
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        expect(r.body.data).toEqual({ deleted: true, state: "a_venir", notified: 4, catchups: 0 });
        expect(await leftOf(id)).toEqual({});
        // Told: AUBE's two players minus the one who turned them off, AUBE's chief, NEBU's chief (once) and member.
        const expected = "Événement annulé : Asterion (raid standard)";
        for (const p of [aube.mem[0]!, aube.chief, nebu.chief, nebu.mem[0]!]) {
            const notes = await cancelledNotes(p);
            expect(notes.map((n) => n.text), p.username).toEqual([expected]);
            expect(notes[0]!.data).toMatchObject({ event: "cancelled", event_id: id, raid_name: "Asterion", format: "standard", starts_at: ev.starts_at, event_gone: true });
        }
        for (const p of [aube.off[0]!, aube.mem[1]!, solo.chief]) expect(await cancelledNotes(p), p.username).toEqual([]);
        // The announcement every clan received now says the event is gone (the game no longer opens it).
        const announced = (await raidNotes(solo.chief)).find((n) => n.data.event === "world")!;
        expect(announced.data.event_gone).toBe(true);
        // It is gone everywhere: the tab of every clan, its sheet, the administrators' list; no reminder at its time.
        const o = await api("GET", `${V}/raids`, { token: aube.mem[0]!.token });
        expect([o.body.data.world, o.body.data.clan_events, o.body.data.history]).toEqual([[], [], []]);
        expect((await api("GET", `${V}/raids/events/${id}`, { token: aube.mem[0]!.token })).status).toBe(404);
        expect((await api("POST", `${V}/raids/events/${id}/register`, { token: aube.off[0]!.token })).status).toBe(404);
        expect((await api("GET", `${V}/admin/raids`, { token: a.token })).body.data.events).toEqual([]);
        expect(await raidTick(env.DB, Date.parse(ev.starts_at) - 1440 * 60000)).toBe(0);
        expect(await raidTick(env.DB, Date.parse(ev.starts_at))).toBe(0);
        const entry = (await journal(a)).find((e) => e.action === "admin_raid_deleted")!;
        expect(entry.raid).toMatchObject({ id, state: "a_venir", notified: 4, players: 4, clans: 2, catchups: 0 });
        expect(entry.reason).toBeNull();
    });

    it("registrations closed, or locked a few minutes before the start: not started, deleted the same way", async () => {
        const a = await admin();
        const aube = await team("AUBE", 0, 1);
        const closed = await published(a);
        expect((await api("POST", `${V}/raids/events/${closed}/clan`, { token: aube.chief.token })).status).toBe(201);
        expect((await api("POST", `${V}/raids/events/${closed}/register`, { token: aube.mem[0]!.token })).status).toBe(201);
        expect((await api("PATCH", `${V}/admin/raids/${closed}`, { token: a.token, body: { registration_open: false } })).status).toBe(200);
        const r1 = await del(a, closed);
        expect(r1.body.data).toMatchObject({ state: "a_venir", notified: 2 });
        // Imminent: the registrations locked, the start in 10 min.
        const imminent = await rawEvent(10, 70);
        await enter(imminent, aube, [aube.mem[0]!]);
        const r2 = await del(a, imminent);
        expect(r2.status, JSON.stringify(r2.body)).toBe(200);
        expect(r2.body.data).toMatchObject({ state: "a_venir", notified: 2 });
        expect(await leftOf(imminent)).toEqual({});
        expect((await cancelledNotes(aube.mem[0]!)).length).toBe(2);
    });

    it("in progress (suspended or not), or in the 10 min after its end: refused, nothing deleted, nobody told", async () => {
        const a = await admin();
        const aube = await team("AUBE", 0, 1);
        const running = await rawEvent(-20, 40);
        await enter(running, aube, [aube.chief, aube.mem[0]!]);
        await played(running, aube, aube.mem[0]!);
        const before = await leftOf(running);
        const r = await del(a, running);
        expect(r.status).toBe(409);
        expect(r.body.error.code).toBe("RAID_IN_PROGRESS");
        expect(r.body.error.message).toBe("L'événement est en cours : il ne peut pas être supprimé avant sa fin.");
        await env.DB.prepare("UPDATE raid_events SET suspended_at = ?2, suspended_reason = 'test' WHERE id = ?1").bind(running, iso(-5)).run();
        expect((await del(a, running)).body.error.code).toBe("RAID_IN_PROGRESS");
        expect(await leftOf(running)).toEqual(before);
        const closing = await rawEvent(-65, -5);
        await enter(closing, aube, [aube.mem[0]!]);
        const c = await del(a, closing);
        expect(c.status).toBe(409);
        expect(c.body.error.code).toBe("RAID_CLOSING");
        expect(await count("SELECT COUNT(*) AS n FROM raid_events WHERE id = ?1", closing)).toBe(1);
        expect(await cancelledNotes(aube.mem[0]!)).toEqual([]);
        expect((await journal(a)).some((e) => e.action === "admin_raid_deleted")).toBe(false);
    });

    it("finished: it leaves the lists and the history with every row that depends on it and its catch-up sessions; the rewards granted stay", async () => {
        const a = await admin();
        const aube = await team("AUBE", 0, 2);
        const ev = await rawEvent(-180, -120);
        await enter(ev, aube, [aube.chief, aube.mem[0]!, aube.mem[1]!]);
        await played(ev, aube, aube.mem[0]!);
        // Closed long ago: its result frozen, its rewards granted (one claimed, one waiting), the clan's title.
        await env.DB.prepare("INSERT INTO raid_event_results (event_id, outcome, data, frozen_at, rewards_at, notified_at) VALUES (?1, 'survecu', '{}', ?2, ?2, ?2)")
            .bind(ev, iso(-100))
            .run();
        await env.DB.batch([
            env.DB.prepare("INSERT INTO raid_reward_grants (player_id, reward, event_id, reason, granted_at, claimed_at) VALUES (?1, 'asterion_ecorce', ?2, 'test', ?3, ?3)").bind(aube.mem[0]!.id, ev, iso(-100)),
            env.DB.prepare("INSERT INTO raid_reward_grants (player_id, reward, event_id, reason, granted_at) VALUES (?1, 'asterion_participation', ?2, 'test', ?3)").bind(aube.mem[1]!.id, ev, iso(-100)),
            env.DB.prepare("INSERT INTO player_won_rewards (player_id, challenge_id, reward_kind, reward_ref, granted_at) VALUES (?1, ?2, 'item', 'suit_ecorce_asterion', ?3)").bind(aube.mem[0]!.id, `raid:${ev}`, iso(-100)),
            env.DB.prepare("INSERT INTO raid_clan_titles (clan_id, event_id, title, rank, granted_at) VALUES (?1, ?2, 'title_devoreurs_devores', 1, ?3)").bind(aube.id, ev, iso(-100)),
        ]);
        // A catch-up session, over too, played as well.
        const cu = await rawEvent(-110, -60, { catchupOf: ev });
        await enter(cu, aube, [aube.mem[1]!]);
        await played(cu, aube, aube.mem[1]!);
        expect((await api("GET", `${V}/raids`, { token: aube.mem[0]!.token })).body.data.history.map((e: { id: string }) => e.id)).toContain(ev);
        expect((await api("GET", `${V}/clans/${aube.id}/raids`, { token: aube.mem[0]!.token })).body.data.raids.map((e: { id: string }) => e.id)).toContain(ev);

        const r = await del(a, ev);
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        expect(r.body.data).toEqual({ deleted: true, state: "termine", notified: 0, catchups: 1 });
        expect(await leftOf(ev)).toEqual({});
        expect(await leftOf(cu)).toEqual({});
        // Out of every list and of the history; nobody told of a « cancellation ».
        const o = await api("GET", `${V}/raids`, { token: aube.mem[0]!.token });
        expect([o.body.data.world, o.body.data.clan_events, o.body.data.history]).toEqual([[], [], []]);
        expect((await api("GET", `${V}/clans/${aube.id}/raids`, { token: aube.mem[0]!.token })).body.data.raids).toEqual([]);
        expect((await api("GET", `${V}/clans/${aube.id}/raids/${ev}/recap`, { token: aube.mem[0]!.token })).status).toBe(404);
        expect((await api("GET", `${V}/raids/events/${ev}/world`, { token: aube.mem[0]!.token })).status).toBe(404);
        for (const p of [aube.chief, aube.mem[0]!, aube.mem[1]!]) expect(await cancelledNotes(p)).toEqual([]);
        // The rewards already granted stay: claimed (the suit in the vestiaire), waiting (still to claim), the clan's title.
        expect(await count("SELECT COUNT(*) AS n FROM raid_reward_grants WHERE event_id = ?1", ev)).toBe(2);
        expect(await count("SELECT COUNT(*) AS n FROM player_won_rewards WHERE challenge_id = ?1", `raid:${ev}`)).toBe(1);
        expect(await count("SELECT COUNT(*) AS n FROM raid_clan_titles WHERE event_id = ?1", ev)).toBe(1);
        const waiting = (await api("GET", `${V}/raids`, { token: aube.mem[1]!.token })).body.data.rewards;
        expect(waiting.map((g: { reward: string }) => g.reward)).toEqual(["asterion_participation"]);
        const claim = await api("POST", `${V}/raids/rewards/claim`, { token: aube.mem[1]!.token, body: {} });
        expect(claim.status).toBe(200);
        expect(claim.body.data.claimed).toBe(1);
        const entry = (await journal(a)).find((e) => e.action === "admin_raid_deleted")!;
        expect(entry.raid).toMatchObject({ id: ev, state: "termine", notified: 0, catchups: 1, players: 3, clans: 1 });
    });

    it("finished but not closed yet: its result frozen and its rewards granted first, then it goes", async () => {
        const a = await admin();
        const aube = await team("AUBE", 0, 1);
        const ev = await rawEvent(-90, -30);
        await enter(ev, aube, [aube.chief, aube.mem[0]!]);
        await played(ev, aube, aube.mem[0]!); // 5 min of validated combat: the suit of the official event
        expect(await count("SELECT COUNT(*) AS n FROM raid_reward_grants WHERE event_id = ?1", ev)).toBe(0);
        const r = await del(a, ev);
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        expect(await count("SELECT COUNT(*) AS n FROM raid_events WHERE id = ?1", ev)).toBe(0);
        // The suit of the official event (5 min of validated combat), and the title of the top 10 for its only clan ranked.
        const granted = await env.DB.prepare("SELECT player_id, reward FROM raid_reward_grants WHERE event_id = ?1 ORDER BY reward")
            .bind(ev)
            .all<{ player_id: string; reward: string }>();
        expect(granted.results).toEqual([
            { player_id: aube.mem[0]!.id, reward: "asterion_clan_top10" },
            { player_id: aube.mem[0]!.id, reward: "asterion_ecorce" },
        ]);
        expect(await count("SELECT COUNT(*) AS n FROM raid_clan_titles WHERE event_id = ?1 AND clan_id = ?2", ev, aube.id)).toBe(1);
        // The official result's notification sent at the close links to an event that is gone: the game does not open it.
        const results = (await raidNotes(aube.mem[0]!)).filter((n) => n.data.event === "results");
        expect(results.every((n) => n.data.event_gone === true)).toBe(true);
    });

    it("a catch-up session in progress: neither it nor its official event is deleted; once over, a session goes alone", async () => {
        const a = await admin();
        const ev = await rawEvent(-3000, -2940);
        const cu = await rawEvent(-60, 7 * 1440, { catchupOf: ev });
        const r = await del(a, ev);
        expect(r.status).toBe(409);
        expect(r.body.error.code).toBe("CATCHUP_IN_PROGRESS");
        expect((await del(a, cu)).body.error.code).toBe("RAID_IN_PROGRESS");
        expect(await count("SELECT COUNT(*) AS n FROM raid_events")).toBe(2);
        // Over: the session alone, its official event stays.
        await env.DB.prepare("UPDATE raid_events SET ends_at = ?2, lock_at = ?2 WHERE id = ?1").bind(cu, iso(-30)).run();
        const s = await del(a, cu);
        expect(s.status, JSON.stringify(s.body)).toBe(200);
        expect(s.body.data).toMatchObject({ state: "termine", catchups: 0 });
        expect(await count("SELECT COUNT(*) AS n FROM raid_events WHERE id = ?1", ev)).toBe(1);
    });
});

describe("raids §52: a clan raid cancelled by its organizer is deleted", () => {
    /** A clan raid scheduled before 2.77.4 (the route now refuses it), starting in `start` minutes. */
    async function clanRaid(t: Team, start = 24 * 60): Promise<string> {
        const id = await rawEvent(start, start + 30, { kind: "clan", clan: t.id });
        await env.DB.prepare("INSERT INTO raid_clan_entries (event_id, clan_id, registered_by, leader_id, instructions, created_at, updated_at) VALUES (?1, ?2, ?3, ?3, '', ?4, ?4)")
            .bind(id, t.id, t.chief.id, new Date().toISOString())
            .run();
        return id;
    }

    it("its chief or an officer only; registrants, the clans taking part and those still invited told; nothing lingers", async () => {
        const aube = await team("AUBE", 1, 2);
        const nebu = await team("NEBU", 1, 1);
        const vega = await team("VEGA", 1, 0);
        const id = await clanRaid(aube);
        expect((await api("POST", `${V}/raids/events/${id}/invites`, { token: aube.off[0]!.token, body: { tag: "NEBU" } })).status).toBe(201);
        expect((await api("POST", `${V}/raids/events/${id}/invites`, { token: aube.off[0]!.token, body: { tag: "VEGA" } })).status).toBe(201);
        expect((await api("POST", `${V}/raids/events/${id}/invitation`, { token: nebu.chief.token, body: { accept: true } })).status).toBe(200);
        for (const p of [aube.mem[0]!, nebu.mem[0]!]) expect((await api("POST", `${V}/raids/events/${id}/register`, { token: p.token })).status).toBe(201);
        // Neither a member, nor another clan (taking part or invited).
        expect((await api("DELETE", `${V}/raids/events/${id}`, { token: aube.mem[0]!.token })).body.error.code).toBe("NOT_CLAN_OFFICER");
        expect((await api("DELETE", `${V}/raids/events/${id}`, { token: nebu.chief.token })).body.error.code).toBe("NOT_ORGANIZER");
        expect((await api("DELETE", `${V}/raids/events/${id}`, { token: vega.chief.token })).body.error.code).toBe("NOT_ORGANIZER");
        expect((await api("DELETE", `${V}/raids/events/${id}`)).status).toBe(401);
        expect(await count("SELECT COUNT(*) AS n FROM raid_events WHERE id = ?1", id)).toBe(1);

        const r = await api("DELETE", `${V}/raids/events/${id}`, { token: aube.off[0]!.token });
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        expect(r.body.data).toMatchObject({ deleted: true, notified: 6 });
        expect(await leftOf(id)).toEqual({});
        const expected = "Événement annulé : Asterion (raid standard)";
        // Registered (AUBE, NEBU), the chiefs of the two clans taking part, VEGA's chief and officer (still invited).
        for (const p of [aube.mem[0]!, nebu.mem[0]!, aube.chief, nebu.chief, vega.chief, vega.off[0]!])
            expect((await cancelledNotes(p)).map((n) => n.text), p.username).toEqual([expected]);
        // The officer who deleted it is not told; neither is an officer of a clan taking part who did not register.
        for (const p of [aube.off[0]!, nebu.off[0]!, aube.mem[1]!]) expect(await cancelledNotes(p), p.username).toEqual([]);
        for (const p of [aube.mem[0]!, nebu.chief, vega.chief]) {
            const o = await api("GET", `${V}/raids`, { token: p.token });
            expect([o.body.data.clan_events, o.body.data.invitations, o.body.data.history], p.username).toEqual([[], [], []]);
        }
        expect((await api("GET", `${V}/raids/events/${id}`, { token: aube.mem[0]!.token })).status).toBe(404);
        // The invitation VEGA received links to nothing any more.
        expect((await raidNotes(vega.chief)).find((n) => n.data.event === "invite")!.data.event_gone).toBe(true);
    });

    it("never once started: in progress refused, finished kept in the clan's history", async () => {
        const aube = await team("AUBE", 0, 1);
        const running = await clanRaid(aube, -10);
        const r = await api("DELETE", `${V}/raids/events/${running}`, { token: aube.chief.token });
        expect(r.status).toBe(409);
        expect(r.body.error.code).toBe("RAID_IN_PROGRESS");
        const over = await clanRaid(aube, -120);
        const f = await api("DELETE", `${V}/raids/events/${over}`, { token: aube.chief.token });
        expect(f.status).toBe(409);
        expect(f.body.error.code).toBe("RAID_FINISHED");
        expect(await count("SELECT COUNT(*) AS n FROM raid_events")).toBe(2);
    });
});

describe("migration 0301: the events cancelled before are deleted", () => {
    it("with every row that depends on them; the other events and the rewards granted stay", async () => {
        const aube = await team("AUBE", 0, 1);
        const cancelled = await rawEvent(-300, -240);
        await enter(cancelled, aube, [aube.mem[0]!]);
        await played(cancelled, aube, aube.mem[0]!);
        await env.DB.prepare("UPDATE raid_events SET cancelled_at = ?2 WHERE id = ?1").bind(cancelled, iso(-280)).run();
        await env.DB.prepare("INSERT INTO raid_reward_grants (player_id, reward, event_id, reason, granted_at) VALUES (?1, 'asterion_participation', ?2, 'test', ?3)")
            .bind(aube.mem[0]!.id, cancelled, iso(-250))
            .run();
        const cancelledClan = await rawEvent(600, 660, { kind: "clan", clan: aube.id });
        await enter(cancelledClan, aube, [aube.mem[0]!]);
        await env.DB.prepare("UPDATE raid_events SET cancelled_at = ?2 WHERE id = ?1").bind(cancelledClan, iso(-10)).run();
        const kept = await rawEvent(-200, -140);
        await enter(kept, aube, [aube.mem[0]!]);
        await played(kept, aube, aube.mem[0]!);
        const keptRows = await leftOf(kept);

        const all = (env as unknown as { TEST_MIGRATIONS: { name: string; queries: string[] }[] }).TEST_MIGRATIONS;
        const m = all.find((x) => x.name.startsWith("0301_"));
        expect(m, "migration 0301").toBeTruthy();
        await env.DB.batch(m!.queries.map((q) => env.DB.prepare(q)));

        expect(await leftOf(cancelled)).toEqual({});
        expect(await leftOf(cancelledClan)).toEqual({});
        expect(await leftOf(kept)).toEqual(keptRows);
        expect(await count("SELECT COUNT(*) AS n FROM raid_reward_grants WHERE event_id = ?1", cancelled)).toBe(1);
        expect(await count("SELECT COUNT(*) AS n FROM raid_events WHERE cancelled_at IS NOT NULL")).toBe(0);
    });
});
