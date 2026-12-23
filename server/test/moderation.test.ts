// ADMINISTRATION › Modération (moderation.ts): the reported comments of every thread and the records held
// for review, handled with the account's admin role (never the ADMIN_TOKEN secret). The routes do not exist
// for another account; every decision is in the Journal (kind « moderation ») with the administrator's name;
// the writes share the administrators' rate limit.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { api, holdClock, registerPlayer, seedAll, verifiedRun, type TestPlayer } from "./helpers";
import { publish } from "./publish";

beforeEach(seedAll);

const V = "/api/v1";

async function makeAdmin(p: TestPlayer): Promise<void> {
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
}

/** `n` players report the comment `id` (each with `reason`). */
async function report(id: string, n: number, reason = "spam", prefix = "Rep"): Promise<void> {
    for (let i = 0; i < n; ++i) {
        const p = await registerPlayer(`${prefix}${i}x`);
        expect((await api("POST", `${V}/community/comments/${id}/report`, { token: p.token, body: { reason } })).status).toBe(200);
    }
}

/** A run made PENDING again, as a record held for review (its best removed, as before its decision). */
async function held(p: TestPlayer, timeMs: number): Promise<string> {
    const run = await verifiedRun(p, timeMs);
    await env.DB.prepare("DELETE FROM player_bests WHERE record_id = ?1").bind(run.recordId).run();
    await env.DB.prepare("UPDATE records SET verification_status = 'PENDING', verified_at = NULL, verification_notes = ?2 WHERE id = ?1")
        .bind(run.recordId, "Nouveau record mondial : vérification manuelle.")
        .run();
    return run.recordId;
}

async function journal(token: string, kind = "moderation") {
    const log = await api("GET", `${V}/admin/log?kind=${kind}`, { token });
    expect(log.status).toBe(200);
    return log.body.data.entries as any[];
}

describe("ADMINISTRATION › Modération", () => {
    it("does not exist for a player, and needs a session", async () => {
        const p = await registerPlayer("Kestrel");
        const id = "00000000-0000-4000-8000-000000000000";
        for (const [m, path, body] of [
            ["GET", `${V}/admin/moderation/summary`, undefined],
            ["GET", `${V}/admin/moderation/comments`, undefined],
            ["POST", `${V}/admin/moderation/comments/${id}`, { action: "restore" }],
            ["GET", `${V}/admin/moderation/records`, undefined],
            ["POST", `${V}/admin/moderation/records/${id}/review`, { decision: "VERIFIED" }],
        ] as const) {
            expect((await api(m, path, { body })).status).toBe(401);
            const res = await api(m, path, { token: p.token, body });
            expect(res.status).toBe(404);
            expect(res.body.error.code).toBe("NOT_FOUND");
        }
        // The operators' secret is not the role: these routes ignore it.
        const token = await api("GET", `${V}/admin/moderation/summary`, { headers: { authorization: `Bearer ${env.ADMIN_TOKEN}` } });
        expect(token.status).toBe(401);
    });

    it("lists the reported comments of every thread with where they are, restores and removes them, journaled", async () => {
        const admin = await registerPlayer("NovaAdmin");
        await makeAdmin(admin);
        const creator = await registerPlayer("Creator");
        const troll = await registerPlayer("Troll");
        const runner = await registerPlayer("Runner");
        const { id: levelId } = await publish(creator, { title: "Forteresse du Néant" });
        // A community level's comment hidden by 3 reports, an official level's comment reported once, a run's comment reported twice.
        const c1 = (await api("POST", `${V}/community/levels/${levelId}/comments`, { token: troll.token, body: { body: "Ligne 1\nLigne 2 spam" } })).body.data.comment;
        const c2 = (await api("POST", `${V}/levels/test_01/comments`, { token: troll.token, body: { body: "Insulte" } })).body.data.comment;
        const run = await verifiedRun(runner, 60000);
        const c3 = (await api("POST", `${V}/records/${run.recordId}/comments`, { token: troll.token, body: { body: "Tricheur" } })).body.data.comment;
        // A comment nobody reported is not listed.
        await api("POST", `${V}/levels/test_01/comments`, { token: creator.token, body: { body: "Joli niveau" } });
        await report(c1.id, 3, "spam", "RepA");
        await report(c2.id, 1, "harassment", "RepB");
        await report(c3.id, 1, "harassment", "RepC");
        await report(c3.id, 1, "other", "RepD");

        const sum = await api("GET", `${V}/admin/moderation/summary`, { token: admin.token });
        expect(sum.status).toBe(200);
        expect(sum.body.data).toEqual({ comments_reported: 3, comments_hidden: 1, records_pending: 0 });

        const list = await api("GET", `${V}/admin/moderation/comments`, { token: admin.token });
        expect(list.status).toBe(200);
        expect(list.body.data.total).toBe(3);
        const comments = list.body.data.comments;
        // Hidden first, then the most reported.
        expect(comments.map((c: { id: string }) => c.id)).toEqual([c1.id, c3.id, c2.id]);
        expect(comments[0]).toMatchObject({
            store: "community",
            author: { id: troll.id, username: "Troll" },
            body: "Ligne 1\nLigne 2 spam",
            report_count: 3,
            reasons: ["spam", "spam", "spam"],
            hidden: true,
            reply: false,
            where: { kind: "community", level_id: levelId, level_title: "Forteresse du Néant", run_id: null, players: [] },
        });
        expect(comments[1]).toMatchObject({
            store: "campaign",
            report_count: 2,
            hidden: false,
            where: { kind: "run", level_id: "test_01", level_title: "Niveau test", run_id: run.recordId, players: ["Runner"] },
        });
        expect([...comments[1].reasons].sort()).toEqual(["harassment", "other"]);
        expect(comments[2]).toMatchObject({ where: { kind: "level", level_id: "test_01", level_title: "Niveau test" }, reasons: ["harassment"] });
        for (const c of comments) expect(c.created_at).toBeTruthy();

        // Restore the hidden one: visible again, its reports cleared.
        expect((await api("GET", `${V}/community/levels/${levelId}/comments`)).body.data.comments).toHaveLength(0);
        const restore = await api("POST", `${V}/admin/moderation/comments/${c1.id}`, { token: admin.token, body: { action: "restore" } });
        expect(restore.status).toBe(200);
        expect(restore.body.data).toMatchObject({ action: "restore", changed: true, summary: { comments_reported: 2, comments_hidden: 0, records_pending: 0 } });
        expect((await api("GET", `${V}/community/levels/${levelId}/comments`)).body.data.comments).toHaveLength(1);
        // Again: nothing to do, nothing written.
        const again = await api("POST", `${V}/admin/moderation/comments/${c1.id}`, { token: admin.token, body: { action: "restore" } });
        expect(again.body.data.changed).toBe(false);

        // Remove the run's comment: gone from its thread and from the list.
        const remove = await api("POST", `${V}/admin/moderation/comments/${c3.id}`, { token: admin.token, body: { action: "remove" } });
        expect(remove.body.data).toMatchObject({ action: "remove", changed: true, summary: { comments_reported: 1 } });
        expect((await api("GET", `${V}/records/${run.recordId}/comments`)).body.data.comments.map((c: { id: string }) => c.id)).not.toContain(c3.id);
        expect((await api("POST", `${V}/admin/moderation/comments/${c3.id}`, { token: admin.token, body: { action: "remove" } })).status).toBe(404);
        const left = await api("GET", `${V}/admin/moderation/comments`, { token: admin.token });
        expect(left.body.data.comments.map((c: { id: string }) => c.id)).toEqual([c2.id]);

        // Bad requests.
        expect((await api("POST", `${V}/admin/moderation/comments/${c2.id}`, { token: admin.token, body: { action: "hide" } })).status).toBe(400);
        expect((await api("POST", `${V}/admin/moderation/comments/${c2.id}`, { token: admin.token, body: { action: "remove", extra: 1 } })).status).toBe(400);
        const unknown = await api("POST", `${V}/admin/moderation/comments/not-a-comment`, { token: admin.token, body: { action: "remove" } });
        expect(unknown.status).toBe(404);
        expect(unknown.body.error.code).toBe("COMMENT_NOT_FOUND");

        // The Journal: who, what, on whose comment, where, with an excerpt; never the IP.
        const entries = await journal(admin.token);
        expect(entries.map((e) => e.action)).toEqual(["admin_comment_removed", "admin_comment_restored"]);
        expect(entries[0]).toMatchObject({
            actor: { id: admin.id, username: "NovaAdmin" },
            target: { id: troll.id, username: "Troll" },
            moderation: {
                comment: { id: c3.id, kind: "run", level_id: "test_01", level_title: "Niveau test", players: ["Runner"], excerpt: "Tricheur", report_count: 2 },
                record: null,
            },
        });
        expect([...entries[0].moderation.comment.reasons].sort()).toEqual(["harassment", "other"]);
        expect(entries[1].moderation.comment).toMatchObject({ kind: "community", level_title: "Forteresse du Néant", report_count: 3, reasons: ["spam", "spam", "spam"] });
        const raw = await env.DB.prepare("SELECT details FROM audit_log WHERE action = 'admin_comment_removed'").first<{ details: string }>();
        expect(JSON.parse(raw!.details).by_username).toBe("NovaAdmin");
        expect(JSON.stringify(entries)).not.toContain("ip_hash");
        // In « Toutes les actions » too.
        expect((await journal(admin.token, "all")).map((e) => e.action)).toContain("admin_comment_removed");
    });

    it("lists the records held for review, verifies and rejects them (same decision as the operators'), journaled", async () => {
        const admin = await registerPlayer("NovaAdmin");
        await makeAdmin(admin);
        const rookie = await registerPlayer("Rookie");
        const other = await registerPlayer("Orion");
        const first = await held(rookie, 50000);
        const second = await held(other, 52000);
        // A decided record is not in the queue.
        await verifiedRun(await registerPlayer("Vega"), 70000);

        const sum = await api("GET", `${V}/admin/moderation/summary`, { token: admin.token });
        expect(sum.body.data.records_pending).toBe(2);
        const list = await api("GET", `${V}/admin/moderation/records?status=PENDING`, { token: admin.token });
        expect(list.status).toBe(200);
        expect(list.body.data).toMatchObject({ total: 2, has_more: false, offset: 0, status: "PENDING" });
        // Oldest first (a queue).
        expect(list.body.data.records.map((r: { id: string }) => r.id)).toEqual([first, second]);
        const r0 = list.body.data.records[0];
        expect(r0).toMatchObject({
            id: first,
            player: { id: rookie.id, username: "Rookie" },
            level_id: "test_01",
            level_name: "Niveau test",
            category: "ANY_PERCENT",
            time_ms: 50000,
            verification_status: "PENDING",
            notes: "Nouveau record mondial : vérification manuelle.",
            replay: { status: "VERIFIED" },
            analysis: { ok: true, reasons: [] },
        });
        expect(r0.created_at).toBeTruthy();
        expect(r0.replay.id).toBeTruthy();
        // Paging.
        const page = await api("GET", `${V}/admin/moderation/records?limit=1`, { token: admin.token });
        expect(page.body.data.records).toHaveLength(1);
        expect(page.body.data.has_more).toBe(true);
        expect((await api("GET", `${V}/admin/moderation/records?status=NOPE`, { token: admin.token })).status).toBe(400);
        expect((await api("GET", `${V}/admin/moderation/records?limit=500`, { token: admin.token })).status).toBe(400);

        // An administrator watches the replay of a record still PENDING (marked, never counted as verified).
        const replay = await api("GET", `${V}/records/${first}/replay`, { token: admin.token });
        expect(replay.status).toBe(200);
        expect(replay.headers.get("x-admin-replay-status")).toBe("PENDING");
        expect((await api("GET", `${V}/records/${first}/replay`, { token: other.token })).status).toBe(404);

        // Verify the first: ranked; reject the second with a reason.
        const ok = await api("POST", `${V}/admin/moderation/records/${first}/review`, { token: admin.token, body: { decision: "VERIFIED" } });
        expect(ok.status).toBe(200);
        expect(ok.body.data).toMatchObject({ record_id: first, verification_status: "VERIFIED", ranking: { rank: 1 }, summary: { records_pending: 1 } });
        const board = await api("GET", `${V}/leaderboards/level/test_01`);
        expect(board.body.data.entries[0]).toMatchObject({ record_id: first });
        const no = await api("POST", `${V}/admin/moderation/records/${second}/review`, {
            token: admin.token,
            body: { decision: "REJECTED", reason: "  Raccourci impossible au milieu du niveau.  " },
        });
        expect(no.status).toBe(200);
        expect(no.body.data.summary.records_pending).toBe(0);
        const row = await env.DB.prepare("SELECT verification_status, rejection_reason FROM records WHERE id = ?1").bind(second).first();
        expect(row).toMatchObject({ verification_status: "REJECTED", rejection_reason: "Raccourci impossible au milieu du niveau." });
        // Decided already: 409, as the operators' route.
        const twice = await api("POST", `${V}/admin/moderation/records/${first}/review`, { token: admin.token, body: { decision: "REJECTED" } });
        expect(twice.status).toBe(409);
        expect(twice.body.error.code).toBe("NOT_PENDING");
        // The decided ones, newest first.
        const rejected = await api("GET", `${V}/admin/moderation/records?status=REJECTED`, { token: admin.token });
        expect(rejected.body.data.records.map((r: { id: string }) => r.id)).toEqual([second]);
        expect(rejected.body.data.records[0]).toMatchObject({ rejection_reason: "Raccourci impossible au milieu du niveau." });
        const verified = await api("GET", `${V}/admin/moderation/records?status=VERIFIED`, { token: admin.token });
        expect(verified.body.data.total).toBe(2);

        // Bad requests.
        const bad = (body: unknown, id = first) => api("POST", `${V}/admin/moderation/records/${id}/review`, { token: admin.token, body });
        expect((await bad({ decision: "MAYBE" })).status).toBe(400);
        expect((await bad({ decision: "REJECTED", reason: "x".repeat(201) })).status).toBe(400);
        expect((await bad({ decision: "REJECTED", reason: "a\u0007b" })).status).toBe(400);
        expect((await bad({ decision: "VERIFIED" }, "not-a-record")).status).toBe(404);
        expect((await bad({ decision: "VERIFIED" }, "00000000-0000-4000-8000-000000000000")).body.error.code).toBe("RECORD_NOT_FOUND");

        // The Journal.
        const entries = await journal(admin.token);
        expect(entries.map((e) => e.action)).toEqual(["admin_record_rejected", "admin_record_verified"]);
        expect(entries[0]).toMatchObject({
            actor: { id: admin.id, username: "NovaAdmin" },
            target: { id: other.id, username: "Orion" },
            reason: "Raccourci impossible au milieu du niveau.",
            moderation: { comment: null, record: { id: second, level_id: "test_01", level_name: "Niveau test", category: "ANY_PERCENT", time_ms: 52000 } },
        });
        expect(entries[1]).toMatchObject({ target: { username: "Rookie" }, reason: null, moderation: { record: { id: first, time_ms: 50000 } } });
    });

    it("the writes share the administrators' rate limit", async () => {
        const admin = await registerPlayer("NovaAdmin");
        await makeAdmin(admin);
        const rookie = await registerPlayer("Rookie");
        const id = await held(rookie, 50000);
        holdClock(); // counted in a fixed 5-minute window: the write counted here and the refused one are in the same
        expect((await api("POST", `${V}/admin/moderation/comments/00000000-0000-4000-8000-000000000000`, { token: admin.token, body: { action: "remove" } })).status).toBe(404);
        await env.DB.prepare("UPDATE rate_limits SET count = 60 WHERE bucket LIKE 'admin_write:%'").run();
        const limited = await api("POST", `${V}/admin/moderation/records/${id}/review`, { token: admin.token, body: { decision: "VERIFIED" } });
        expect(limited.status).toBe(429);
        expect((await env.DB.prepare("SELECT verification_status FROM records WHERE id = ?1").bind(id).first())!.verification_status).toBe("PENDING");
        // Reading is not limited by it.
        expect((await api("GET", `${V}/admin/moderation/records`, { token: admin.token })).status).toBe(200);
    });

    it("the operators' routes (ADMIN_TOKEN) are unchanged and share the same queue", async () => {
        const nova = await registerPlayer("Nova");
        const c = (await api("POST", `${V}/levels/test_01/comments`, { token: nova.token, body: { body: "Spam spam" } })).body.data.comment;
        await report(c.id, 3);
        const rookie = await registerPlayer("Rookie");
        const id = await held(rookie, 50000);
        const headers = { authorization: `Bearer ${env.ADMIN_TOKEN}` };
        const queue = await api("GET", `${V}/admin/comments`, { headers });
        expect(queue.body.data.comments[0]).toMatchObject({ id: c.id, thread: "level:test_01", level_id: null, hidden: 1, report_count: 3, username: "Nova" });
        const records = await api("GET", `${V}/admin/records`, { headers });
        expect(records.body.data.records[0]).toMatchObject({ id, username: "Rookie", verification_status: "PENDING" });
        expect(typeof records.body.data.records[0].analysis).toBe("string");
        const review = await api("POST", `${V}/admin/records/${id}/review`, { headers, body: { decision: "VERIFIED" } });
        expect(review.body.data).toMatchObject({ record_id: id, verification_status: "VERIFIED" });
        expect((await api("POST", `${V}/admin/comments/${c.id}/moderate`, { headers, body: { action: "restore" } })).body.data).toEqual({ action: "restore" });
        // Not the in-game Journal (no administrator account did it).
        const admin = await registerPlayer("NovaAdmin");
        await makeAdmin(admin);
        expect(await journal(admin.token)).toHaveLength(0);
    });
});
