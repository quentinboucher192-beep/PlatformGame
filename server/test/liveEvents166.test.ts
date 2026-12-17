// 2.166 « Événements » (liveEvents.ts, docs/online/EVENTS.md): the eclipse (a campaign planet), the rare comet (the
// server's draws: one per run, a daily cap, the cosmetic at the threshold) and the wandering boss (the community's
// victories, the cosmetic for each player who took part, once); GET /events/me reads the session's player only.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import type { Ctx } from "../src/http";
import { drawComets, grantEventRewards } from "../src/liveEvents";
import { api, registerPlayer, type TestPlayer } from "./helpers";
import { V, newAdmin, resetSite, site, siteLogin } from "./siteFixture";

const HOUR = 3600 * 1000;
const DAY = 24 * HOUR;
const iso = (ms: number) => new Date(ms).toISOString();
const ctx = { env } as unknown as Ctx;

beforeEach(async () => {
    await resetSite();
    // A level of the campaign planet Glacior, where the Cryowyrm is fought (src/challengeCatalog.json).
    await env.DB.prepare("INSERT INTO levels VALUES ('glacior_01', 'Glacior 1', 'glacior', 'Glacior', 1, 1, ?1, 1)").bind("e".repeat(64)).run();
});

function body(over: Record<string, unknown> = {}): Record<string, unknown> {
    const start = Date.now() + 2 * HOUR;
    return {
        kind: "eclipse",
        title_fr: "Éclipse",
        starts_at: iso(start),
        ends_at: iso(start + 48 * HOUR),
        lumen_multiplier: 1,
        reward_multiplier: 1,
        ambiance: "eclipse",
        reward_cosmetic: null,
        ...over,
    };
}

/** An event written directly (its dates anywhere, as if the time had passed). */
async function insertEvent(e: Record<string, unknown> & { kind: string }): Promise<string> {
    const id = crypto.randomUUID();
    const now = Date.now();
    const v = { starts_at: iso(now - DAY), ends_at: iso(now + DAY), reward_cosmetic: null, stopped_at: null, planet: null, drop_chance: null, daily_cap: null, fragments_needed: null, boss: null, level_id: null, goal: null, ...e };
    await env.DB.prepare(
        `INSERT INTO live_events (id, kind, title_fr, starts_at, ends_at, ambiance, reward_cosmetic, stopped_at, created_at, updated_at,
           planet, drop_chance, daily_cap, fragments_needed, boss, level_id, goal)
         VALUES (?1, ?2, 'Test', ?3, ?4, '', ?5, ?6, ?7, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14)`,
    )
        .bind(id, v.kind, v.starts_at, v.ends_at, v.reward_cosmetic, v.stopped_at, iso(now), v.planet, v.drop_chance, v.daily_cap, v.fragments_needed, v.boss, v.level_id, v.goal)
        .run();
    return id;
}

/** A campaign record (one run = one attempt_id, possibly in several categories) received at `at`. */
async function record(who: TestPlayer, at: number, o: { level?: string; attempt?: string; category?: string; status?: string } = {}): Promise<string> {
    const attempt = o.attempt ?? crypto.randomUUID();
    const level = o.level ?? "test_01";
    await env.DB.prepare(
        `INSERT INTO records (id, player_id, level_id, level_version, level_hash, category, time_ms, deaths, game_version, attempt_id, verification_status, created_at)
         VALUES (?1, ?2, ?3, 1, ?4, ?5, 60000, 0, '2.166.0', ?6, ?7, ?8)`,
    )
        .bind(crypto.randomUUID(), who.id, level, level === "glacior_01" ? "e".repeat(64) : "a".repeat(64), o.category ?? "ANY_PERCENT", attempt, o.status ?? "VERIFIED", iso(at))
        .run();
    return attempt;
}

const won = async (p: TestPlayer, id: string) =>
    ((await api("GET", `${V}/players/me/rewards`, { token: p.token })).body.data.rewards as { challenge: { id: string }; ref: string }[]).filter((r) => r.challenge.id === `event:${id}`).map((r) => r.ref);
const fragments = async (p: TestPlayer, id: string) =>
    (await env.DB.prepare("SELECT COALESCE(SUM(fragment), 0) AS n, COUNT(*) AS runs FROM live_event_runs WHERE event_id = ?1 AND player_id = ?2").bind(id, p.id).first<{ n: number; runs: number }>())!;

describe("the site's checks of the new kinds (2.166)", () => {
    it("eclipse: a campaign planet; comet: its settings and its cosmetic; wandering boss: a boss fought in that level", async () => {
        const cookie = await siteLogin(await newAdmin("Admina"));
        const bad = async (over: Record<string, unknown>, code = "VALIDATION_ERROR") => {
            const r = await site("POST", "/events", cookie, { body: body(over) });
            expect(r.status, JSON.stringify(over)).toBe(400);
            expect(r.body.error.code, JSON.stringify(over)).toBe(code);
        };
        await bad({ kind: "meteor" }); // an unknown kind
        await bad({ ambiance: "rain" });
        await bad({}); // an eclipse without its planet
        await bad({ planet: "mars" }, "EVENT_PLANET_UNKNOWN");
        await bad({ planet: "testworld" }, "EVENT_PLANET_UNKNOWN"); // a level's planet, not the campaign's
        await bad({ kind: "star_shower", planet: "glacior" }); // a field of another kind
        await bad({ planet: "glacior", goal: 5 });
        const comet = { kind: "comet", ambiance: "", reward_cosmetic: "suit_givre" };
        await bad({ ...comet, reward_cosmetic: null }, "EVENT_REWARD_REQUIRED");
        await bad({ ...comet, drop_chance: 0 });
        await bad({ ...comet, drop_chance: 1.5 });
        await bad({ ...comet, drop_chance: "0.5" });
        await bad({ ...comet, daily_cap: 21 });
        await bad({ ...comet, daily_cap: 2.5 });
        await bad({ ...comet, fragments_needed: 0 });
        await bad({ ...comet, fragments_needed: 101 });
        const boss = { kind: "wandering_boss", ambiance: "", boss: "cryowyrm", level_id: "glacior_01", goal: 50 };
        await bad({ ...boss, goal: undefined });
        await bad({ ...boss, goal: 0 });
        await bad({ ...boss, boss: undefined });
        await bad({ ...boss, boss: "kraken" }, "EVENT_BOSS_NOT_IN_LEVEL"); // fought in confins_03
        await bad({ ...boss, boss: "wisp" }, "EVENT_BOSS_NOT_IN_LEVEL"); // not a boss
        await bad({ ...boss, level_id: "test_01" }, "EVENT_BOSS_NOT_IN_LEVEL");
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM live_events").first<{ n: number }>())!.n).toBe(0);

        const e = await site("POST", "/events", cookie, { body: body({ planet: "glacior" }) });
        expect(e.status, JSON.stringify(e.body)).toBe(201);
        expect(e.body.data.event).toMatchObject({ kind: "eclipse", planet: "glacior", ambiance: "eclipse", drop_chance: null, boss: null });
        // A comet left with its defaults: 0.2, 3 a day, 10 fragments.
        const c = await site("POST", "/events", cookie, { body: body(comet) });
        expect(c.status, JSON.stringify(c.body)).toBe(201);
        expect(c.body.data.event).toMatchObject({ kind: "comet", drop_chance: 0.2, daily_cap: 3, fragments_needed: 10, planet: null });
        const b = await site("POST", "/events", cookie, { body: body(boss) });
        expect(b.status, JSON.stringify(b.body)).toBe(201);
        expect(b.body.data.event).toMatchObject({ kind: "wandering_boss", boss: "cryowyrm", level_id: "glacior_01", goal: 50, progress: 0 });
        // Edited into another kind: the fields of the old kind are gone.
        const edited = await site("PUT", `/events/${b.body.data.event.id}`, cookie, { body: body({ ...comet, starts_at: b.body.data.event.starts_at, drop_chance: 0.5, daily_cap: 5, fragments_needed: 20 }) });
        expect(edited.status, JSON.stringify(edited.body)).toBe(200);
        expect(edited.body.data.event).toMatchObject({ kind: "comet", drop_chance: 0.5, daily_cap: 5, fragments_needed: 20, boss: null, level_id: null, goal: null });

        const list = (await site("GET", "/events", cookie)).body.data;
        expect(list.planets).toContainEqual({ id: "glacior", name: "Glacior" });
        expect(list.bosses).toContainEqual({ boss: "cryowyrm", boss_name: "Cryowyrm", level_id: "glacior_01", level_name: expect.any(String), planet: "glacior" });
        expect(list.limits.comet.drop_chance).toEqual({ min: 0.01, max: 1, default: 0.2 });
    });
});

describe("the rare comet: the server's draws (2.166)", () => {
    it("draws each verified run once, with the injected RNG, at most daily_cap a UTC day, and gives the cosmetic at the threshold", async () => {
        const [a, b] = [await registerPlayer("Nova"), await registerPlayer("Orion")];
        const day1 = Date.parse(new Date(Date.now() - DAY).toISOString().slice(0, 10) + "T01:00:00.000Z");
        const id = await insertEvent({ kind: "comet", starts_at: iso(day1 - HOUR), ends_at: iso(Date.now() + DAY), drop_chance: 0.5, daily_cap: 2, fragments_needed: 4, reward_cosmetic: "suit_givre" });
        await record(a, day1 - 2 * HOUR); // before the comet
        const twice = await record(a, day1); // one run, two categories: drawn once
        await record(a, day1 + 1000, { attempt: twice, category: "NO_DEATH" });
        await record(a, day1 + HOUR);
        await record(a, day1 + 2 * HOUR); // day 1: the third run hits too, but the cap is 2
        await record(a, day1 + DAY); // day 2
        await record(a, day1 + DAY + 1000, { status: "PENDING" }); // not verified (yet)
        await drawComets(ctx, a.id, () => 0);
        expect(await fragments(a, id)).toEqual({ n: 3, runs: 4 });
        // Read again: nothing drawn twice.
        await drawComets(ctx, a.id, () => 0);
        expect(await fragments(a, id)).toEqual({ n: 3, runs: 4 });
        expect(await won(a, id)).toEqual([]); // 3 < 4

        // The pending run is verified: drawn now, the 4th fragment wins the cosmetic.
        await env.DB.prepare("UPDATE records SET verification_status = 'VERIFIED' WHERE player_id = ?1 AND verification_status = 'PENDING'").bind(a.id).run();
        await grantEventRewards(ctx, a.id, () => 0);
        expect(await fragments(a, id)).toEqual({ n: 4, runs: 5 });
        expect(await won(a, id)).toEqual(["suit_givre"]);

        // The chance: a draw at or above drop_chance gives nothing, and the run is not drawn again.
        await record(b, day1);
        await record(b, day1 + HOUR);
        const draws = [0.5, 0.49];
        await drawComets(ctx, b.id, () => draws.shift()!);
        expect(await fragments(b, id)).toEqual({ n: 1, runs: 2 });
        await drawComets(ctx, b.id, () => 0);
        expect(await fragments(b, id)).toEqual({ n: 1, runs: 2 });

        // The game reads its part: fragments, the runs counted, the cosmetic won.
        const me = await api("GET", `${V}/events/me`, { token: a.token });
        expect(me.status).toBe(200);
        expect(me.body.data.events).toEqual([{ id, kind: "comet", fragments: 4, contribution: 5, rewarded: true }]);
        expect((await api("GET", `${V}/events`)).body.data.events[0]).toMatchObject({ id, kind: "comet", fragments_needed: 4, progress: null });
    });
});

describe("the wandering boss: the community's goal (2.166)", () => {
    it("counts each verified victory over its level once, then gives the cosmetic once to each player who took part", async () => {
        const [a, b, c] = [await registerPlayer("Nova"), await registerPlayer("Orion"), await registerPlayer("Vega")];
        const now = Date.now();
        const id = await insertEvent({ kind: "wandering_boss", boss: "cryowyrm", level_id: "glacior_01", goal: 3, reward_cosmetic: "suit_givre" });
        const run = await record(a, now - HOUR, { level: "glacior_01" });
        await record(a, now - HOUR + 1000, { level: "glacior_01", attempt: run, category: "NO_DEATH" }); // the same victory
        await record(a, now - 2 * HOUR, { level: "glacior_01" });
        await record(a, now - 2 * DAY, { level: "glacior_01" }); // before the event
        await record(b, now - HOUR, { level: "glacior_01", status: "PENDING" });
        await record(c, now - HOUR); // another level: no part in it
        const progress = async () => (await api("GET", `${V}/events`)).body.data.events.find((e: { id: string }) => e.id === id);
        expect(await progress()).toMatchObject({ boss: "cryowyrm", level_id: "glacior_01", goal: 3, progress: 2 });
        expect(await won(a, id)).toEqual([]);

        await env.DB.prepare("UPDATE records SET verification_status = 'VERIFIED' WHERE player_id = ?1").bind(b.id).run();
        expect((await progress()).progress).toBe(3);
        expect(await won(a, id)).toEqual(["suit_givre"]);
        expect(await won(b, id)).toEqual(["suit_givre"]);
        expect(await won(c, id)).toEqual([]);
        await grantEventRewards(ctx, a.id);
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM player_won_rewards WHERE challenge_id = ?1").bind(`event:${id}`).first<{ n: number }>())!.n).toBe(2);

        const mine = async (p: TestPlayer) => (await api("GET", `${V}/events/me`, { token: p.token })).body.data.events;
        expect(await mine(a)).toEqual([{ id, kind: "wandering_boss", fragments: 0, contribution: 2, rewarded: true }]);
        expect(await mine(c)).toEqual([{ id, kind: "wandering_boss", fragments: 0, contribution: 0, rewarded: false }]);
    });
});

describe("the eclipse: its cosmetic for a run of its planet (2.166)", () => {
    it("is won with a verified run of a level of its planet received during it, not elsewhere", async () => {
        const [a, b] = [await registerPlayer("Nova"), await registerPlayer("Orion")];
        const id = await insertEvent({ kind: "eclipse", planet: "glacior", reward_cosmetic: "suit_givre" });
        await record(a, Date.now() - HOUR, { level: "glacior_01" });
        await record(b, Date.now() - HOUR); // testworld
        expect(await won(a, id)).toEqual(["suit_givre"]);
        expect(await won(b, id)).toEqual([]);
        expect((await api("GET", `${V}/events`)).body.data.events[0]).toMatchObject({ id, kind: "eclipse", planet: "glacior" });
    });
});

describe("GET /events/me (2.166)", () => {
    it("reads the session's player only, the events going on and those ended within 7 days", async () => {
        const [a, b] = [await registerPlayer("Nova"), await registerPlayer("Orion")];
        const now = Date.now();
        const going = await insertEvent({ kind: "festival", reward_cosmetic: "suit_givre" });
        const ended = await insertEvent({ kind: "festival", starts_at: iso(now - 9 * DAY), ends_at: iso(now - 6 * DAY) });
        await insertEvent({ kind: "festival", starts_at: iso(now - 12 * DAY), ends_at: iso(now - 8 * DAY) }); // ended too long ago
        await insertEvent({ kind: "festival", starts_at: iso(now + HOUR), ends_at: iso(now + DAY) }); // to come
        await record(a, now - HOUR);
        expect((await api("GET", `${V}/events/me`)).status).toBe(401);
        // A player named in the request is ignored: b reads b's part.
        const r = await api("GET", `${V}/events/me?player_id=${a.id}`, { token: b.token });
        expect(r.status).toBe(200);
        expect(r.body.data.events).toEqual([
            { id: ended, kind: "festival", fragments: 0, contribution: 0, rewarded: false },
            { id: going, kind: "festival", fragments: 0, contribution: 0, rewarded: false },
        ]);
        expect((await api("GET", `${V}/events/me`, { token: a.token })).body.data.events[1]).toEqual({ id: going, kind: "festival", fragments: 0, contribution: 1, rewarded: true });
    });
});
