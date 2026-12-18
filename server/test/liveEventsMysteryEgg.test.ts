// 2.168 « Œuf mystère » (liveEvents.ts, migration 0347, docs/online/EVENTS.md): a player with a verified campaign run
// received during the event wins its egg, a companion of the game (reward_kind 'companion', ref « mirage »), once and
// for good; never with a run before its start, after its end or its stop; the other kinds keep their cosmetics; the
// site refuses a cosmetic for it.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { wonRewards } from "../src/challengeRewards";
import type { Ctx } from "../src/http";
import { MYSTERY_EGG, grantEventRewards } from "../src/liveEvents";
import { api, registerPlayer, type TestPlayer } from "./helpers";
import { V, newAdmin, resetSite, site, siteLogin } from "./siteFixture";

const HOUR = 3600 * 1000;
const DAY = 24 * HOUR;
const iso = (ms: number) => new Date(ms).toISOString();
const ctx = { env } as unknown as Ctx;

beforeEach(resetSite);

function body(over: Record<string, unknown> = {}): Record<string, unknown> {
    const start = Date.now() + 2 * HOUR;
    return {
        kind: "mystery_egg",
        title_fr: "Œuf mystère",
        title_en: "Mystery egg",
        body_fr: "Termine un niveau de la campagne pendant l'événement.",
        starts_at: iso(start),
        ends_at: iso(start + 7 * DAY),
        lumen_multiplier: 1,
        reward_multiplier: 1,
        ambiance: "",
        reward_cosmetic: null,
        ...over,
    };
}

/** An event written directly (its dates anywhere, as if the time had passed). */
async function insertEvent(e: Record<string, unknown> & { kind: string }): Promise<string> {
    const id = crypto.randomUUID();
    const now = Date.now();
    const v = { starts_at: iso(now - DAY), ends_at: iso(now + DAY), reward_cosmetic: null, stopped_at: null, ...e };
    await env.DB.prepare(
        `INSERT INTO live_events (id, kind, title_fr, starts_at, ends_at, ambiance, reward_cosmetic, stopped_at, created_at, updated_at)
         VALUES (?1, ?2, 'Test', ?3, ?4, '', ?5, ?6, ?7, ?7)`,
    )
        .bind(id, v.kind, v.starts_at, v.ends_at, v.reward_cosmetic, v.stopped_at, iso(now))
        .run();
    return id;
}

/** A campaign record of `who` received at `at` with the server's verdict (written directly). */
async function record(who: TestPlayer, at: number, status = "VERIFIED", level = "test_01"): Promise<void> {
    await env.DB.prepare(
        `INSERT INTO records (id, player_id, level_id, level_version, level_hash, category, time_ms, deaths, game_version, attempt_id, verification_status, created_at)
         VALUES (?1, ?2, ?7, 1, ?3, 'ANY_PERCENT', 60000, 0, '2.168.0', ?4, ?5, ?6)`,
    )
        .bind(crypto.randomUUID(), who.id, "a".repeat(64), crypto.randomUUID(), status, iso(at), level)
        .run();
}

interface Won {
    challenge: { id: string };
    kind: string;
    ref: string;
    item: unknown;
    companion?: { id: string; name: string };
}
const rewardsOf = async (p: TestPlayer, id: string) =>
    ((await api("GET", `${V}/players/me/rewards`, { token: p.token })).body.data.rewards as Won[]).filter((r) => r.challenge.id === `event:${id}`);
const rows = async (p: TestPlayer) =>
    (await env.DB.prepare("SELECT reward_kind AS kind, reward_ref AS ref FROM player_won_rewards WHERE player_id = ?1").bind(p.id).all<{ kind: string; ref: string }>()).results;
const mine = async (p: TestPlayer, id: string) =>
    ((await api("GET", `${V}/events/me`, { token: p.token })).body.data.events as { id: string; rewarded: boolean; contribution: number }[]).find(
        (e) => e.id === id,
    );

describe("« Œuf mystère »: the site (2.168)", () => {
    it("schedules one without a cosmetic, refuses one with a cosmetic or another kind's field, and says its egg", async () => {
        const cookie = await siteLogin(await newAdmin("Admina"));
        const bad = async (over: Record<string, unknown>) => {
            const r = await site("POST", "/events", cookie, { body: body(over) });
            expect(r.status, JSON.stringify(over)).toBe(400);
            expect(r.body.error.code, JSON.stringify(over)).toBe("VALIDATION_ERROR");
            return r.body.error;
        };
        const refused = await bad({ reward_cosmetic: "suit_givre" });
        expect(JSON.stringify(refused)).toContain("reward_cosmetic");
        await bad({ planet: "glacior" });
        await bad({ goal: 10 }); // the wandering boss's
        await bad({ egg_levels: 0 });
        await bad({ egg_levels: 51 }); // 2.169.1: 1 to 50 different levels
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM live_events").first<{ n: number }>())!.n).toBe(0);

        const r = await site("POST", "/events", cookie, { body: body() });
        expect(r.status, JSON.stringify(r.body)).toBe(201);
        const ev = r.body.data.event;
        expect(ev).toMatchObject({ kind: "mystery_egg", state: "upcoming", reward_cosmetic: null, reward: null });

        // Changed into an egg while it gives a cosmetic: refused, the event unchanged.
        const fest = (await site("POST", "/events", cookie, { body: body({ kind: "festival", ambiance: "snow", reward_cosmetic: "suit_givre" }) })).body.data.event;
        const put = await site("PUT", `/events/${fest.id}`, cookie, { body: body({ starts_at: fest.starts_at, ends_at: fest.ends_at, reward_cosmetic: "suit_givre" }) });
        expect(put.status).toBe(400);
        expect((await env.DB.prepare("SELECT kind FROM live_events WHERE id = ?1").bind(fest.id).first<{ kind: string }>())!.kind).toBe("festival");

        const list = (await site("GET", "/events", cookie)).body.data;
        expect(list.kinds).toContain("mystery_egg");
        expect(list.mystery_egg).toEqual({ species: "mirage", name: "Mirage" });

        // The game's contract: the kind as it is (a game before 2.168 leaves out a kind it does not know).
        await env.DB.prepare("UPDATE live_events SET starts_at = ?2 WHERE id = ?1").bind(ev.id, iso(Date.now() - HOUR)).run();
        const pub = (await api("GET", `${V}/events`)).body.data.events as { id: string; kind: string; reward_cosmetic: unknown }[];
        expect(pub.find((e) => e.id === ev.id)).toMatchObject({ kind: "mystery_egg", reward_cosmetic: null });
    });

    it("the database refuses a cosmetic on an egg event and an unknown reward kind (migration 0347)", async () => {
        await expect(insertEvent({ kind: "mystery_egg", reward_cosmetic: "suit_givre" })).rejects.toThrow();
        const a = await registerPlayer("Nova");
        await expect(
            env.DB.prepare("INSERT INTO player_won_rewards (player_id, challenge_id, reward_kind, reward_ref, granted_at) VALUES (?1, 'event:x', 'pet', 'mirage', ?2)")
                .bind(a.id, iso(Date.now()))
                .run(),
        ).rejects.toThrow();
    });
});

describe("« Œuf mystère »: its egg, won with a verified campaign run received during it (2.168)", () => {
    it("is granted once, only for such a run, kept after the event; never before its start, after its end or its stop", async () => {
        const [a, b, c, d] = [await registerPlayer("Nova"), await registerPlayer("Orion"), await registerPlayer("Vega"), await registerPlayer("Lyra")];
        const now = Date.now();
        const id = await insertEvent({ kind: "mystery_egg", starts_at: iso(now - DAY), ends_at: iso(now + DAY) });
        await record(a, now - HOUR); // during: won
        await record(b, now - 2 * DAY); // before its start
        await record(c, now - HOUR, "PENDING"); // not verified (yet)
        // d: no run at all.

        const got = await rewardsOf(a, id);
        expect(got).toHaveLength(1);
        expect(got[0]).toMatchObject({ kind: "companion", ref: MYSTERY_EGG.species, item: null, companion: { id: "mirage", name: "Mirage" } });
        expect((await mine(a, id))?.rewarded).toBe(true);
        for (const p of [b, c, d]) {
            expect(await rewardsOf(p, id)).toEqual([]);
            expect((await mine(p, id))?.rewarded).toBe(false);
        }
        // Read again and again: one row, the egg is no cosmetic.
        await grantEventRewards(ctx, a.id);
        await rewardsOf(a, id);
        expect(await rows(a)).toEqual([{ kind: "companion", ref: "mirage" }]);
        expect([...(await wonRewards(ctx, a.id)).items]).toEqual([]);

        // c's run is verified later: received during the event, it counts.
        await env.DB.prepare("UPDATE records SET verification_status = 'VERIFIED' WHERE player_id = ?1").bind(c.id).run();
        expect((await rewardsOf(c, id)).map((r) => r.ref)).toEqual(["mirage"]);

        // Stopped early, then over: what was won stays; a run after its stop wins nothing.
        await env.DB.prepare("UPDATE live_events SET stopped_at = ?2 WHERE id = ?1").bind(id, iso(now - 30 * 60 * 1000)).run();
        await record(d, now - 10 * 60 * 1000); // after the stop, before the planned end
        expect(await rewardsOf(d, id)).toEqual([]);
        await env.DB.prepare("UPDATE live_events SET starts_at = ?2, ends_at = ?3, stopped_at = NULL WHERE id = ?1").bind(id, iso(now - 3 * DAY), iso(now - 2 * HOUR)).run();
        await record(d, now - HOUR); // after its end
        expect(await rewardsOf(d, id)).toEqual([]);
        expect((await rewardsOf(a, id)).map((r) => r.ref)).toEqual(["mirage"]);
    });

    it("an event to come gives nothing yet, and the other kinds keep their cosmetic (an item, never an egg)", async () => {
        const a = await registerPlayer("Nova");
        const now = Date.now();
        const later = await insertEvent({ kind: "mystery_egg", starts_at: iso(now + HOUR), ends_at: iso(now + DAY) });
        const fest = await insertEvent({ kind: "festival", reward_cosmetic: "suit_givre" });
        const plain = await insertEvent({ kind: "festival" }); // no cosmetic: nothing to win
        await record(a, now - 10 * 60 * 1000);
        expect(await rewardsOf(a, later)).toEqual([]);
        expect(await rewardsOf(a, plain)).toEqual([]);
        const f = await rewardsOf(a, fest);
        expect(f.map((r) => [r.kind, r.ref])).toEqual([["item", "suit_givre"]]);
        expect(f[0]!.companion).toBeUndefined();
        expect(await rows(a)).toEqual([{ kind: "item", ref: "suit_givre" }]);
        expect((await mine(a, later))).toBeUndefined(); // not started: not in /events/me
    });
});

describe("« Œuf mystère »: how many different levels to finish (2.169.1)", () => {
    it("the site keeps the goal, the egg waits for that many different levels; the same level twice counts once", async () => {
        const cookie = await siteLogin(await newAdmin("Admina"));
        const made = await site("POST", "/events", cookie, { body: body({ egg_levels: 3 }) });
        expect(made.status, JSON.stringify(made.body)).toBe(201);
        expect(made.body.data.event.egg_levels).toBe(3);
        expect((await site("POST", "/events", cookie, { body: body() })).body.data.event.egg_levels).toBe(1); // left out: 1
        expect((await site("GET", "/events", cookie)).body.data.limits.egg_levels).toEqual({ min: 1, max: 50, default: 1 });

        await env.DB.prepare("INSERT INTO levels VALUES ('egg_03', 'Niveau 3', 'testworld', 'Monde test', 3, 1, ?1, 1)").bind("c".repeat(64)).run();
        const a = await registerPlayer("Nova");
        const now = Date.now();
        const id = await insertEvent({ kind: "mystery_egg" });
        await env.DB.prepare("UPDATE live_events SET egg_levels = 3 WHERE id = ?1").bind(id).run();
        await record(a, now - 2 * DAY, "VERIFIED", "test_02"); // before it: not counted
        await record(a, now - HOUR);
        await record(a, now - HOUR); // test_01 again: still one level
        await record(a, now - HOUR, "VERIFIED", "test_02");
        expect(await rewardsOf(a, id)).toEqual([]);
        expect(await mine(a, id)).toMatchObject({ contribution: 2, rewarded: false });
        await record(a, now - 10 * 60 * 1000, "VERIFIED", "egg_03");
        expect((await rewardsOf(a, id)).map((r) => r.ref)).toEqual(["mirage"]);
        expect(await mine(a, id)).toMatchObject({ contribution: 3, rewarded: true });
    });
});
