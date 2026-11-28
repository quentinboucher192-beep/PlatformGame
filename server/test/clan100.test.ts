// §44 (docs/RAIDS.md, migration 0250): a clan counts up to 100 members, and a world event takes up to 100 registered
// players per clan (ADMINISTRATION › Raids: « Joueurs par clan (1 à 100) »). §41 still applies: 56 in play at most
// (seven groups of 8), the others on the waiting list in the order of registration. The bound lives in
// raid_events.clan_slots (1 to 100, checked by the database); clan_capacity keeps a value within its old CHECK.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { MAX_CLAN_MEMBERS } from "../src/clans";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";
const EMBLEM = { shape: "star", primary: "#FFD27A", secondary: "#a66bff" };
const inMin = (m: number) => new Date(Date.now() + m * 60000).toISOString();
const iso = inMin;

async function admin(): Promise<TestPlayer> {
    const p = await registerPlayer("Admin1");
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
    return p;
}

/** `n` members added to a clan straight in the database (players without accounts), registered for `eventId` from `t0`. */
async function fillers(clanId: string, eventId: string, n: number, t0: number): Promise<string[]> {
    const ids: string[] = [];
    const stmts = [];
    for (let k = 0; k < n; ++k) {
        const id = crypto.randomUUID();
        const at = new Date(t0 + k * 10).toISOString();
        ids.push(id);
        stmts.push(
            env.DB.prepare(
                "INSERT INTO players (id, username, username_normalized, tos_version, tos_accepted_at, created_at, last_seen_at) VALUES (?1, ?2, ?3, '2026-11', ?4, ?4, ?4)",
            ).bind(id, `cent${k}`, `cent${k}`, at),
            env.DB.prepare("INSERT INTO clan_members (player_id, clan_id, role, joined_at) VALUES (?1, ?2, 'member', ?3)").bind(id, clanId, at),
            env.DB.prepare("INSERT INTO raid_registrations (event_id, player_id, clan_id, created_at) VALUES (?1, ?2, ?3, ?4)").bind(eventId, id, clanId, at),
        );
    }
    for (let at = 0; at < stmts.length; at += 90) await env.DB.batch(stmts.slice(at, at + 90));
    return ids;
}

describe("§44: clans of 100, world events up to 100 per clan, the waiting list beyond 56", () => {
    it("ADMINISTRATION › Raids: « Joueurs par clan » 1 to 100 (101 refused), kept in clan_slots, the old column within its CHECK", async () => {
        const a = await admin();
        expect(MAX_CLAN_MEMBERS).toBe(100);
        const bad = await api("POST", `${V}/admin/raids`, { token: a.token, body: { format: "standard", starts_at: inMin(600), clan_capacity: 101 } });
        expect(bad.status).toBe(400);
        const c = await api("POST", `${V}/admin/raids`, { token: a.token, body: { format: "standard", starts_at: inMin(600), clan_capacity: 100 } });
        expect(c.status, JSON.stringify(c.body)).toBe(201);
        expect(c.body.data.event.clan_capacity).toBe(100);
        const id = c.body.data.event.id as string;
        const row = await env.DB.prepare("SELECT clan_capacity, clan_slots FROM raid_events WHERE id = ?1").bind(id).first<{ clan_capacity: number; clan_slots: number }>();
        expect(row).toEqual({ clan_capacity: 50, clan_slots: 100 });
        // Edited: 75, then the default of an older row (no clan_slots) read from its column.
        const u = await api("PATCH", `${V}/admin/raids/${id}`, { token: a.token, body: { clan_capacity: 75 } });
        expect(u.status, JSON.stringify(u.body)).toBe(200);
        expect(u.body.data.event.clan_capacity).toBe(75);
        expect(await env.DB.prepare("SELECT clan_capacity, clan_slots FROM raid_events WHERE id = ?1").bind(id).first()).toEqual({ clan_capacity: 50, clan_slots: 75 });
        await env.DB.prepare("UPDATE raid_events SET clan_slots = NULL, clan_capacity = 40 WHERE id = ?1").bind(id).run();
        const list = await api("GET", `${V}/admin/raids`, { token: a.token });
        expect(list.body.data.events.find((e: { id: string }) => e.id === id).clan_capacity).toBe(40);
        // The database refuses what the server never writes.
        await expect(env.DB.prepare("UPDATE raid_events SET clan_slots = 101 WHERE id = ?1").bind(id).run()).rejects.toThrow();
        await expect(env.DB.prepare("UPDATE raid_events SET clan_capacity = 51 WHERE id = ?1").bind(id).run()).rejects.toThrow();
    });

    it("100 registered (the real registration past 50): 56 in play in seven groups of 8, 44 waiting in their order; a waiting player never plays", { timeout: 90000 }, async () => {
        const a = await admin();
        const c = await api("POST", `${V}/admin/raids`, { token: a.token, body: { format: "standard", starts_at: inMin(120), clan_capacity: 100 } });
        expect(c.status, JSON.stringify(c.body)).toBe(201);
        const id = c.body.data.event.id as string;
        expect((await api("POST", `${V}/admin/raids/${id}/publish`, { token: a.token })).status).toBe(200);
        // A clan of 100: its chief, three members with accounts, 96 more straight in the database.
        const chief = await registerPlayer("CentChef");
        const r = await api("POST", `${V}/clans`, { token: chief.token, body: { name: "Clan Cent", tag: "CENT", motto: "Cent.", emblem: EMBLEM, join_policy: "open" } });
        expect(r.status, JSON.stringify(r.body)).toBe(201);
        const clanId = r.body.data.clan.id as string;
        const real: TestPlayer[] = [chief];
        for (let i = 1; i <= 3; ++i) {
            const p = await registerPlayer(`CentM${i}`);
            expect((await api("POST", `${V}/clans/${clanId}/join`, { token: p.token, body: {} })).status).toBe(200);
            real.push(p);
        }
        expect((await api("POST", `${V}/raids/events/${id}/clan`, { token: chief.token, body: {} })).status).toBeLessThan(300);
        // The 96 registered first (their times in the past), then the four through the API: the 97th to the 100th.
        await fillers(clanId, id, 96, Date.now() - 120000);
        const members = await env.DB.prepare("SELECT COUNT(*) AS n FROM clan_members WHERE clan_id = ?1").bind(clanId).first<{ n: number }>();
        expect(members!.n).toBe(100);
        // The clan is full: nobody joins it any more.
        const extra = await registerPlayer("CentDeTrop");
        expect((await api("POST", `${V}/clans/${clanId}/join`, { token: extra.token, body: {} })).body.error.code).toBe("CLAN_FULL");
        for (const p of real) {
            const reg = await api("POST", `${V}/raids/events/${id}/register`, { token: p.token, body: {} });
            expect(reg.status, JSON.stringify(reg.body)).toBeLessThan(300);
        }
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_registrations WHERE event_id = ?1 AND clan_id = ?2").bind(id, clanId).first<{ n: number }>())!.n).toBe(100);
        // The sheet: 56 in play, the 44 others waiting in the order of registration (the four last: ranks 41 to 44).
        const sheet = await api("GET", `${V}/raids/events/${id}`, { token: real[3]!.token });
        expect(sheet.status).toBe(200);
        expect(sheet.body.data.event.my_clan).toMatchObject({ players: 100, in_play: 56, waiting: 44, groups: 7, max_in_play: 56, ready: true });
        const waitlist = sheet.body.data.waitlist as { id: string; rank: number }[];
        expect(waitlist.length).toBe(44);
        expect(waitlist.map((w) => w.rank)).toEqual(Array.from({ length: 44 }, (_, k) => k + 1));
        expect(waitlist.slice(40).map((w) => w.id)).toEqual(real.map((p) => p.id));
        expect(sheet.body.data.groups.map((g: { members: unknown[] }) => g.members.length)).toEqual([8, 8, 8, 8, 8, 8, 8]);
        // The raid starts: the groups are formed at the first entry, with the 56 first only; a waiting player is told
        // their rank and never placed.
        await env.DB.prepare("UPDATE raid_events SET starts_at = ?2, lock_at = ?3, ends_at = ?4 WHERE id = ?1").bind(id, iso(-1), iso(-31), iso(59)).run();
        const waiting = await api("POST", `${V}/raids/events/${id}/join`, { token: real[3]!.token, body: {} });
        expect(waiting.status).toBe(403);
        expect(waiting.body.error.code).toBe("RAID_WAITLIST");
        expect(waiting.body.error.message).toContain("rang 44");
        const placed = await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_placements WHERE event_id = ?1 AND clan_id = ?2").bind(id, clanId).first<{ n: number }>();
        expect(placed!.n).toBe(56);
        for (const p of real)
            expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_placements WHERE event_id = ?1 AND player_id = ?2").bind(id, p.id).first<{ n: number }>())!.n).toBe(0);
        const groups = (
            await env.DB.prepare(
                "SELECT i.group_no, COUNT(p.player_id) AS n FROM raid_instances i LEFT JOIN raid_placements p ON p.instance_id = i.id WHERE i.event_id = ?1 AND i.clan_id = ?2 GROUP BY i.id ORDER BY i.group_no",
            )
                .bind(id, clanId)
                .all<{ group_no: number; n: number }>()
        ).results;
        expect(groups.map((g) => g.n)).toEqual([8, 8, 8, 8, 8, 8, 8]);
    });
});
