// 2.165 « Événements » (liveEvents.ts, docs/online/EVENTS.md): the site's writes and their checks, GET /events (the
// game's contract), « Arrêter maintenant », the challenges counted ×reward_multiplier during a bonus event, and a
// festival's cosmetic won with a verified campaign run received during it.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { periodBounds, periodOf } from "../src/challenges";
import { api, registerPlayer, type TestPlayer } from "./helpers";
import { V, newAdmin, resetSite, site, siteLogin } from "./siteFixture";

beforeEach(resetSite);

const HOUR = 3600 * 1000;
const DAY = 24 * HOUR;
const iso = (ms: number) => new Date(ms).toISOString();

function body(over: Record<string, unknown> = {}): Record<string, unknown> {
    const start = Date.now() + 2 * HOUR;
    return {
        kind: "star_shower",
        title_fr: "Pluie d'étoiles",
        title_en: "Star shower",
        body_fr: "Des étoiles filantes traversent le ciel.",
        body_en: "Shooting stars cross the sky.",
        starts_at: iso(start),
        ends_at: iso(start + 48 * HOUR),
        lumen_multiplier: 2,
        reward_multiplier: 1,
        ambiance: "shooting_stars",
        reward_cosmetic: null,
        ...over,
    };
}

/** An event written directly (its dates anywhere, as if the time had passed). */
async function insertEvent(over: Partial<Record<string, unknown>> & { starts_at: string; ends_at: string }): Promise<string> {
    const e = { id: crypto.randomUUID(), kind: "bonus_weekend", reward_multiplier: 1, reward_cosmetic: null, stopped_at: null, ...over };
    await env.DB.prepare(
        `INSERT INTO live_events (id, kind, title_fr, starts_at, ends_at, lumen_multiplier, reward_multiplier, ambiance, reward_cosmetic, stopped_at, created_at, updated_at)
         VALUES (?1, ?2, 'Test', ?3, ?4, 1, ?5, '', ?6, ?7, ?8, ?8)`,
    )
        .bind(e.id, e.kind, e.starts_at, e.ends_at, e.reward_multiplier, e.reward_cosmetic, e.stopped_at, iso(Date.now()))
        .run();
    return e.id as string;
}

describe("Événements: the site's writes (2.165)", () => {
    it("checks every field, clamps a past start to now, and needs the site's session", async () => {
        const admin = await newAdmin("Admina");
        const cookie = await siteLogin(admin);
        const bad = async (over: Record<string, unknown>, code = "VALIDATION_ERROR") => {
            const r = await site("POST", "/events", cookie, { body: body(over) });
            expect(r.status, JSON.stringify(over)).toBe(400);
            expect(r.body.error.code, JSON.stringify(over)).toBe(code);
        };
        await bad({ kind: "raid" });
        await bad({ title_fr: "" });
        await bad({ title_fr: "x".repeat(61) });
        await bad({ body_en: "y".repeat(241) });
        await bad({ body_fr: "deux\nlignes" });
        await bad({ starts_at: "2026-12-20" });
        await bad({ starts_at: "2027-02-30T10:00:00.000Z" });
        await bad({ ends_at: "demain" });
        await bad({ lumen_multiplier: 0 });
        await bad({ reward_multiplier: 4 });
        await bad({ lumen_multiplier: 1.5 });
        await bad({ ambiance: "rain" });
        await bad({ reward_cosmetic: "suit_inexistante" });
        await bad({ reward_cosmetic: "suit_standard" }); // a category's default is no reward
        await bad({ secret: 1 });
        const start = Date.now() + DAY;
        await bad({ starts_at: iso(start), ends_at: iso(start) }, "EVENT_ENDS_BEFORE_START");
        await bad({ starts_at: iso(start), ends_at: iso(start + 32 * DAY) }, "EVENT_TOO_LONG");
        await bad({ starts_at: iso(Date.now() - 3 * DAY), ends_at: iso(Date.now() - DAY) }, "EVENT_ALREADY_OVER");
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM live_events").first<{ n: number }>())!.n).toBe(0);

        // No site session (a game session, even an admin's, is not one), or no CSRF headers: nothing written.
        expect((await site("POST", "/events", null, { body: body() })).status).toBe(401);
        expect((await site("POST", "/events", null, { body: body(), headers: { authorization: `Bearer ${admin.token}` } })).status).toBe(401);
        expect((await api("POST", `${V}/site/events`, { body: body(), headers: { cookie } })).status).toBe(403);
        expect((await api("GET", `${V}/site/events`)).status).toBe(401);

        // A start already passed becomes « now »; English may be empty; a cosmetic of the catalogue is accepted.
        const before = Date.now();
        const r = await site("POST", "/events", cookie, {
            body: body({ kind: "festival", starts_at: iso(before - HOUR), ends_at: iso(before + DAY), title_en: "", body_en: "", ambiance: "snow", reward_cosmetic: "suit_givre" }),
        });
        expect(r.status, JSON.stringify(r.body)).toBe(201);
        const ev = r.body.data.event;
        expect(Date.parse(ev.starts_at)).toBeGreaterThanOrEqual(before);
        expect(ev).toMatchObject({ kind: "festival", state: "active", title_en: "", ambiance: "snow", reward_cosmetic: "suit_givre", stopped_at: null });
        expect(ev.reward).toMatchObject({ id: "suit_givre", category: "suit" });
        expect(ev.created_by).toEqual({ id: admin.id, username: "Admina" });

        const list = await site("GET", "/events", cookie);
        expect(list.status).toBe(200);
        expect(list.body.data.events.map((e: { id: string }) => e.id)).toEqual([ev.id]);
        expect(list.body.data.kinds).toEqual(["star_shower", "bonus_weekend", "festival", "eclipse", "comet", "wandering_boss", "mystery_egg"]);
        expect(list.body.data.cosmetics.some((c: { id: string }) => c.id === "suit_standard")).toBe(false);

        const journal = await site("GET", "/journal?kind=event", cookie);
        expect(journal.body.data.entries[0]).toMatchObject({ action: "admin_event_created", live_event: { id: ev.id, kind: "festival" } });
    });

    it("edits an event not ended (its start fixed once started), stops one going on, deletes one not started", async () => {
        const cookie = await siteLogin(await newAdmin("Admina"));
        const later = (await site("POST", "/events", cookie, { body: body() })).body.data.event;
        expect(later.state).toBe("upcoming");
        // Edited before it starts: every field, the dates too.
        const start = Date.now() + 3 * DAY;
        const edited = await site("PUT", `/events/${later.id}`, cookie, { body: body({ kind: "bonus_weekend", starts_at: iso(start), ends_at: iso(start + 2 * DAY), reward_multiplier: 2, ambiance: "" }) });
        expect(edited.status, JSON.stringify(edited.body)).toBe(200);
        expect(edited.body.data.event).toMatchObject({ kind: "bonus_weekend", reward_multiplier: 2, starts_at: iso(start), ambiance: "" });
        // Not started: « Arrêter maintenant » is refused (it is deleted instead).
        expect((await site("POST", `/events/${later.id}/stop`, cookie)).body.error.code).toBe("EVENT_NOT_ACTIVE");

        const now = (await site("POST", "/events", cookie, { body: body({ starts_at: iso(Date.now() - 1000), ends_at: iso(Date.now() + DAY) }) })).body.data.event;
        expect(now.state).toBe("active");
        // Started: its start no longer moves, the rest does.
        const moved = await site("PUT", `/events/${now.id}`, cookie, { body: body({ starts_at: iso(Date.now() + HOUR), ends_at: iso(Date.now() + DAY) }) });
        expect(moved.body.error.code).toBe("EVENT_START_LOCKED");
        const longer = await site("PUT", `/events/${now.id}`, cookie, { body: body({ starts_at: now.starts_at, ends_at: iso(Date.now() + 2 * DAY), title_fr: "Pluie d'étoiles prolongée" }) });
        expect(longer.status, JSON.stringify(longer.body)).toBe(200);
        expect(longer.body.data.event.title_fr).toBe("Pluie d'étoiles prolongée");
        // Started: not deleted, stopped.
        expect((await site("DELETE", `/events/${now.id}`, cookie)).body.error.code).toBe("EVENT_STARTED");
        const stopped = await site("POST", `/events/${now.id}/stop`, cookie);
        expect(stopped.status).toBe(200);
        expect(stopped.body.data.event.state).toBe("stopped");
        expect(stopped.body.data.event.stopped_at).not.toBeNull();
        expect((await site("POST", `/events/${now.id}/stop`, cookie)).body.error.code).toBe("EVENT_NOT_ACTIVE");
        expect((await site("PUT", `/events/${now.id}`, cookie, { body: body({ starts_at: now.starts_at }) })).body.error.code).toBe("EVENT_ENDED");

        expect((await site("DELETE", `/events/${later.id}`, cookie)).status).toBe(200);
        expect((await site("DELETE", `/events/${later.id}`, cookie)).body.error.code).toBe("EVENT_NOT_FOUND");
        expect((await site("PUT", "/events/not-an-id", cookie, { body: body() })).body.error.code).toBe("EVENT_NOT_FOUND");

        const actions = (await site("GET", "/journal?kind=event", cookie)).body.data.entries.map((e: { action: string }) => e.action);
        expect(actions.sort()).toEqual(["admin_event_created", "admin_event_created", "admin_event_deleted", "admin_event_stopped", "admin_event_updated", "admin_event_updated"]);
        // The stopped one stays in the site's list (ended within 30 days), the deleted one is gone.
        expect((await site("GET", "/events", cookie)).body.data.events.map((e: { id: string }) => e.id)).toEqual([now.id]);
    });
});

describe("GET /events: the game's contract (2.165)", () => {
    it("gives the events going on and those starting within 7 days, sorted by their start, never a stopped or ended one", async () => {
        const now = Date.now();
        const active = await insertEvent({ kind: "star_shower", starts_at: iso(now - HOUR), ends_at: iso(now + DAY) });
        const soon = await insertEvent({ kind: "festival", starts_at: iso(now + 3 * DAY), ends_at: iso(now + 5 * DAY), reward_cosmetic: "suit_givre" });
        await insertEvent({ starts_at: iso(now + 8 * DAY), ends_at: iso(now + 9 * DAY) }); // too far
        await insertEvent({ starts_at: iso(now - 2 * DAY), ends_at: iso(now - DAY) }); // ended
        await insertEvent({ starts_at: iso(now - HOUR), ends_at: iso(now + DAY), stopped_at: iso(now - 60000) }); // stopped
        const r = await api("GET", `${V}/events`);
        expect(r.status).toBe(200);
        expect(Math.abs(Date.parse(r.body.data.now) - Date.now())).toBeLessThan(60000);
        expect(r.body.data.events.map((e: { id: string }) => e.id)).toEqual([active, soon]);
        expect(Object.keys(r.body.data.events[0]).sort()).toEqual(
            ["ambiance", "body", "body_en", "ends_at", "id", "kind", "lumen_multiplier", "reward_cosmetic", "reward_multiplier", "starts_at", "title", "title_en",
             "planet", "fragments_needed", "boss", "level_id", "goal", "egg_levels", "progress"].sort(),
        );
        expect(r.body.data.events[1]).toMatchObject({ kind: "festival", title: "Test", reward_cosmetic: "suit_givre" });
    });
});

/** A past daily challenge on `date` (inserted directly, like the admin's). */
async function challenge(date: string): Promise<string> {
    const p = periodBounds("daily", periodOf("daily", date))!;
    const id = `daily-${p.period}`;
    await env.DB.prepare(
        `INSERT OR IGNORE INTO challenges (id, kind, period, date, end_date, source, level_source, level_id, level_version, level_hash, level_title,
           hearts, slots, powers, stations, checkpoints, rules_hash, silver_ms, gold_ms, gold_no_damage, created_at, updated_at)
         VALUES (?1, 'daily', ?2, ?3, ?4, 'admin', 'campaign', 'glacior_02', 1, ?5, 'Glacior', 3, 4, '[]', 1, 0, ?6, 90000, 70000, 1, ?7, ?7)`,
    )
        .bind(id, p.period, p.start, p.end, "2".repeat(64), "a".repeat(64), iso(Date.now()))
        .run();
    return id;
}

async function run(who: TestPlayer, challengeId: string, tier: "bronze" | "silver" | "gold", status: string, receivedAt: number) {
    await env.DB.prepare(
        `INSERT INTO challenge_runs (id, challenge_id, player_id, attempt_id, time_ms, deaths, damage_taken, level_hash, rules_hash, game_version,
           tier, status, late, created_at) VALUES (?1, ?2, ?3, ?4, 60000, 0, 0, ?5, ?6, '2.165.0', ?7, ?8, 1, ?9)`,
    )
        .bind(crypto.randomUUID(), challengeId, who.id, crypto.randomUUID(), "2".repeat(64), "a".repeat(64), tier, status, iso(receivedAt))
        .run();
}

const verified = async (p: TestPlayer) => (await api("GET", `${V}/challenges/me`, { token: p.token })).body.data.verified.daily;

describe("bonus events: the challenges count ×reward_multiplier (2.165)", () => {
    it("doubles a challenge only for a verified run received during the event, at the tiers that run reached", async () => {
        const a = await registerPlayer("Nova");
        const t0 = Date.parse("2026-09-05T00:00:00.000Z");
        await insertEvent({ starts_at: iso(t0), ends_at: iso(t0 + 2 * DAY), reward_multiplier: 2 });
        // A stopped ×3 event counts only until its stop.
        await insertEvent({ starts_at: iso(t0 + 10 * DAY), ends_at: iso(t0 + 12 * DAY), stopped_at: iso(t0 + 11 * DAY), reward_multiplier: 3 });
        await run(a, await challenge("2026-09-01"), "gold", "VERIFIED", t0 - 1000); // before: ×1
        await run(a, await challenge("2026-09-02"), "gold", "VERIFIED", t0 + HOUR); // during: gold ×2
        await run(a, await challenge("2026-09-03"), "gold", "PENDING", t0 + HOUR); // not verified: nothing
        await run(a, await challenge("2026-09-04"), "silver", "VERIFIED", t0 + 2 * DAY); // at the end: ×1
        const mixed = await challenge("2026-09-06");
        await run(a, mixed, "bronze", "VERIFIED", t0 + DAY); // bronze during the event
        await run(a, mixed, "gold", "VERIFIED", t0 + 5 * DAY); // gold after it: gold ×1, bronze ×2
        await run(a, await challenge("2026-09-07"), "bronze", "VERIFIED", t0 + 10 * DAY + HOUR); // ×3 event going on
        await run(a, await challenge("2026-09-08"), "bronze", "VERIFIED", t0 + 11 * DAY + HOUR); // after its stop
        expect(await verified(a)).toEqual({ gold: 1 + 2 + 1, silver: 1 + 2 + 1 + 1, bronze: 1 + 2 + 1 + 2 + 3 + 1, best_streak: 0 });

        // « Défiant » (1 gold) and « Champion des défis » (10 golds) as the server decides them: 4 golds, no suit yet.
        const wear = await api("PUT", `${V}/players/me/cosmetics`, { token: a.token, body: { suit: "suit_champion", trail: "trail_none", frame: "frame_simple", title: "title_defiant", victory: "victory_classic" } });
        expect(wear.body.data.cosmetics.title.id).toBe("title_defiant");
        expect(wear.body.data.cosmetics.suit.id).toBe("suit_standard");
    });
});

/** A campaign record of `who` received at `at` with the server's verdict (written directly). */
async function record(who: TestPlayer, status: string, at: number) {
    await env.DB.prepare(
        `INSERT INTO records (id, player_id, level_id, level_version, level_hash, category, time_ms, deaths, game_version, attempt_id, verification_status, created_at)
         VALUES (?1, ?2, 'test_01', 1, ?3, 'ANY_PERCENT', 60000, 0, '2.165.0', ?4, ?5, ?6)`,
    )
        .bind(crypto.randomUUID(), who.id, "a".repeat(64), crypto.randomUUID(), status, iso(at))
        .run();
}

const rewardsOf = async (p: TestPlayer) => (await api("GET", `${V}/players/me/rewards`, { token: p.token })).body.data.rewards as { challenge: { id: string }; ref: string }[];
const wearSuit = async (p: TestPlayer, suit: string) =>
    (await api("PUT", `${V}/players/me/cosmetics`, { token: p.token, body: { suit, trail: "trail_none", frame: "frame_simple", title: "title_none", victory: "victory_classic" } })).body.data.cosmetics.suit.id;

describe("festivals: a cosmetic for a verified campaign run received during the event (2.165)", () => {
    it("is won only with such a run, and kept once the event is over", async () => {
        const [a, b, c] = [await registerPlayer("Nova"), await registerPlayer("Orion"), await registerPlayer("Vega")];
        const now = Date.now();
        const id = await insertEvent({ kind: "festival", starts_at: iso(now - DAY), ends_at: iso(now + DAY), reward_cosmetic: "suit_givre" });
        await record(a, "VERIFIED", now - HOUR); // during: won
        await record(b, "VERIFIED", now - 2 * DAY); // before the event
        await record(b, "PENDING", now - HOUR); // not verified (yet)
        // c: no run at all.
        expect((await rewardsOf(a)).filter((r) => r.challenge.id === `event:${id}`).map((r) => r.ref)).toEqual(["suit_givre"]);
        expect((await rewardsOf(b)).length).toBe(0);
        expect((await rewardsOf(c)).length).toBe(0);
        expect(await wearSuit(a, "suit_givre")).toBe("suit_givre");
        expect(await wearSuit(b, "suit_givre")).toBe("suit_standard");

        // b's run is verified later: received during the event, it counts.
        await env.DB.prepare("UPDATE records SET verification_status = 'VERIFIED' WHERE player_id = ?1 AND verification_status = 'PENDING'").bind(b.id).run();
        expect(await wearSuit(b, "suit_givre")).toBe("suit_givre");

        // The event is over (even stopped early): what was won stays; a run after it wins nothing.
        await env.DB.prepare("UPDATE live_events SET starts_at = ?2, ends_at = ?3, stopped_at = ?3 WHERE id = ?1").bind(id, iso(now - 3 * DAY), iso(now - 30 * HOUR)).run();
        await record(c, "VERIFIED", now - HOUR);
        expect(await wearSuit(a, "suit_givre")).toBe("suit_givre");
        expect((await rewardsOf(c)).length).toBe(0);
        expect(await wearSuit(c, "suit_givre")).toBe("suit_standard");
    });
});
