// ADMINISTRATION › Modération in the game: the reported comments of every thread (community
// levels, official levels, runs) and the records held for a manual review, handled by an account
// with the administrator role. The role of the session is checked on every request
// (requireAdminRole: for any other account these routes do not exist); every decision is written
// to the Journal (kind « moderation ») with the administrator's username.
//
// The operators' routes with the ADMIN_TOKEN secret (admin.ts, GET/POST /admin/comments…,
// /admin/records…) stay as they were: both share the same queries and decisions
// (workshop.reportedComments / moderateComment, admin.recordsForReview / decideRecord).

import { recordsForReview, countRecords, decideRecord, REVIEW_STATUSES, type ReviewRow } from "./admin";
import { requireAdminRole } from "./adminRoles";
import { audit } from "./auth";
import { Errors, json, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";
import { Validator, paging, queryEnum } from "./validate";
import { COMMENT_REPORT_REASONS, loadComment, moderateComment, reportedCommentCounts, reportedComments, type Store } from "./workshop";

const RECORD_ID_RE = /^[0-9a-f-]{36}$/;
/** What the Journal keeps of a comment's text (the whole text stays in its thread until removed). */
const EXCERPT = 160;

/** The counts of the moderation: the badge of the menu and the dashboard of ADMINISTRATION (and the site's « État du serveur »). */
export async function summaryOf(db: D1Database) {
    const [comments, pending] = await Promise.all([reportedCommentCounts(db), countRecords(db, "PENDING")]);
    return { comments_reported: comments.reported, comments_hidden: comments.hidden, records_pending: pending };
}

/** GET /admin/moderation/summary → {comments_reported, comments_hidden, records_pending} */
export async function summary(ctx: Ctx): Promise<Response> {
    await requireAdminRole(ctx);
    return json(ctx, await summaryOf(ctx.env.DB));
}

// ----------------------------------------------------------------- comments

/** Where a comment was written, as the moderation shows it. */
interface Place {
    /** community: a community level; level: an official level; run / race / coop: an attempt on an official level. */
    kind: "community" | "level" | "run" | "race" | "coop" | "unknown";
    level_id: string | null;
    /** The level's name (null: unknown, or a community level deleted since). */
    level_title: string | null;
    /** The attempt (record, race run, team run) a thread of a run is about. */
    run_id: string | null;
    /** The players of that attempt. */
    players: string[];
}

/** The level of a race or team board ('o:<level>:<hash>'), null for another kind of board. */
const boardLevel = (board: string | null | undefined): string | null => {
    const [k, id] = (board ?? "").split(":");
    return k === "o" && id ? id : null;
};

/**
 * Where each comment was written (by `store.name + "|" + thread key`), resolved with a few batched
 * queries: the community levels' titles, the official levels' names, the attempts' players.
 */
async function placesOf(db: D1Database, threads: { store: Store; key: string }[]): Promise<Map<string, Place>> {
    const community = new Set<string>();
    const official = new Set<string>();
    const runs = new Set<string>();
    const races = new Set<string>();
    const coops = new Set<string>();
    for (const t of threads) {
        if (t.store.name === "community") community.add(t.key);
        else if (t.key.startsWith("level:")) official.add(t.key.slice(6));
        else if (t.key.startsWith("run:")) runs.add(t.key.slice(4));
        else if (t.key.startsWith("race:")) races.add(t.key.slice(5));
        else if (t.key.startsWith("coop:")) coops.add(t.key.slice(5));
    }
    const ids = (s: Set<string>) => JSON.stringify([...s]);
    const [cl, rr, ra, co] = await db.batch([
        db.prepare("SELECT id, title FROM community_levels WHERE id IN (SELECT value FROM json_each(?1))").bind(ids(community)),
        db
            .prepare("SELECT r.id, r.level_id, p.username FROM records r JOIN players p ON p.id = r.player_id WHERE r.id IN (SELECT value FROM json_each(?1))")
            .bind(ids(runs)),
        db
            .prepare("SELECT r.id, r.board, p.username FROM race_runs r JOIN players p ON p.id = r.player_id WHERE r.id IN (SELECT value FROM json_each(?1))")
            .bind(ids(races)),
        db
            .prepare(
                `SELECT r.id, r.board, (SELECT group_concat(p.username, '|') FROM coop_run_members m JOIN players p ON p.id = m.player_id WHERE m.run_id = r.id) AS players
                 FROM coop_runs r WHERE r.id IN (SELECT value FROM json_each(?1))`,
            )
            .bind(ids(coops)),
    ]);
    const titles = new Map((cl!.results as { id: string; title: string }[]).map((r) => [r.id, r.title]));
    const recordRows = rr!.results as { id: string; level_id: string; username: string }[];
    const raceRows = ra!.results as { id: string; board: string; username: string }[];
    const coopRows = co!.results as { id: string; board: string; players: string | null }[];
    for (const r of recordRows) official.add(r.level_id);
    for (const r of [...raceRows, ...coopRows]) {
        const l = boardLevel(r.board);
        if (l) official.add(l);
    }
    const names = new Map(
        (
            await db
                .prepare("SELECT id, name FROM levels WHERE id IN (SELECT value FROM json_each(?1))")
                .bind(ids(official))
                .all<{ id: string; name: string }>()
        ).results.map((r) => [r.id, r.name]),
    );
    const record = new Map(recordRows.map((r) => [r.id, r]));
    const race = new Map(raceRows.map((r) => [r.id, r]));
    const coop = new Map(coopRows.map((r) => [r.id, r]));
    const out = new Map<string, Place>();
    for (const t of threads) {
        const place: Place = { kind: "unknown", level_id: null, level_title: null, run_id: null, players: [] };
        const attempt = (kind: Place["kind"], id: string, level: string | null, players: string[]) => {
            place.kind = kind;
            place.run_id = id;
            place.level_id = level;
            place.level_title = level ? (names.get(level) ?? null) : null;
            place.players = players;
        };
        if (t.store.name === "community") {
            place.kind = "community";
            place.level_id = t.key;
            place.level_title = titles.get(t.key) ?? null;
        } else if (t.key.startsWith("level:")) {
            place.kind = "level";
            place.level_id = t.key.slice(6);
            place.level_title = names.get(place.level_id) ?? null;
        } else if (t.key.startsWith("run:")) {
            const r = record.get(t.key.slice(4));
            attempt("run", t.key.slice(4), r?.level_id ?? null, r ? [r.username] : []);
        } else if (t.key.startsWith("race:")) {
            const r = race.get(t.key.slice(5));
            attempt("race", t.key.slice(5), boardLevel(r?.board), r ? [r.username] : []);
        } else if (t.key.startsWith("coop:")) {
            const r = coop.get(t.key.slice(5));
            attempt("coop", t.key.slice(5), boardLevel(r?.board), r?.players ? r.players.split("|") : []);
        }
        out.set(t.store.name + "|" + t.key, place);
    }
    return out;
}

/** The reasons of a comment's reports, known ones only (COMMENT_REPORT_REASONS), in the order they came. */
const reasonsOf = (raw: string | null): string[] => (raw ?? "").split(",").filter((r) => COMMENT_REPORT_REASONS.includes(r));

/**
 * GET /admin/moderation/comments → {comments, total}: the reported comments of every thread
 * (hidden first, then the most reported; 100 at most, `total` counts them all), each with its
 * author, its text, its reports and where it was written.
 */
export async function listComments(ctx: Ctx): Promise<Response> {
    await requireAdminRole(ctx);
    const db = ctx.env.DB;
    const [rows, counts] = await Promise.all([reportedComments(db), reportedCommentCounts(db)]);
    const places = await placesOf(
        db,
        rows.map((r) => ({ store: r.store, key: r.row.thread_key })),
    );
    return json(ctx, {
        comments: rows.map(({ store, row }) => ({
            id: row.id,
            store: store.name,
            author: { id: row.author_id, username: row.username },
            body: row.body,
            created_at: row.created_at,
            edited_at: row.edited_at,
            reply: row.parent_id !== null,
            report_count: row.report_count,
            reasons: reasonsOf(row.reasons),
            hidden: row.hidden === 1,
            where: places.get(store.name + "|" + row.thread_key) ?? null,
        })),
        total: counts.reported,
    });
}

/**
 * POST /admin/moderation/comments/{commentId} {action: "restore" | "remove"}: restored (visible
 * again, its reports cleared) or removed (as its author would remove it: a comment with replies
 * stays as « supprimé »). A comment removed already, or restored already, changes nothing
 * (`changed: false`, nothing written). Journal: admin_comment_restored / admin_comment_removed.
 */
export async function moderate(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    await rateLimit(ctx, RULES.adminWrite, "player:" + auth.player.id);
    const v = new Validator(await readJsonObject(ctx), ["action"]);
    const action = v.oneOf("action", ["restore", "remove"] as const)!;
    v.done();
    const { c, store } = await loadComment(ctx, ctx.params.commentId ?? "");
    const db = ctx.env.DB;
    if (c.deleted_at !== null || (action === "restore" && c.report_count === 0 && c.hidden === 0))
        return json(ctx, { action, changed: false, summary: await summaryOf(db) });
    const key = store.name === "community" ? c.level_id : (c.thread ?? "");
    const [place, author, reasons] = await Promise.all([
        placesOf(db, [{ store, key }]),
        db.prepare("SELECT username FROM players WHERE id = ?1").bind(c.author_id).first<{ username: string }>(),
        db.prepare(`SELECT group_concat(reason) AS r FROM ${store.reports} WHERE comment_id = ?1`).bind(c.id).first<{ r: string | null }>(),
    ]);
    await moderateComment(ctx, store, c, action);
    const where = place.get(store.name + "|" + key);
    await audit(ctx, auth.player.id, action === "restore" ? "admin_comment_restored" : "admin_comment_removed", {
        target: c.author_id,
        target_username: author?.username ?? null,
        comment: {
            id: c.id,
            kind: where?.kind ?? null,
            level_id: where?.level_id ?? null,
            level_title: where?.level_title ?? null,
            players: where?.players ?? [],
            excerpt: [...c.body].slice(0, EXCERPT).join(""),
            report_count: c.report_count,
            reasons: reasonsOf(reasons?.r ?? null),
        },
        by_username: auth.player.username,
    });
    return json(ctx, { action, changed: true, summary: await summaryOf(db) });
}

// ------------------------------------------------------------------ records

/** The replay's analysis kept by the server ({ok, reasons, stats}), its verdict and reasons only. */
function analysisOf(raw: string | null): { ok: boolean; reasons: string[] } | null {
    if (!raw) return null;
    try {
        const a = JSON.parse(raw) as { ok?: unknown; reasons?: unknown };
        const reasons = Array.isArray(a.reasons) ? a.reasons.filter((x): x is string => typeof x === "string").slice(0, 20) : [];
        return { ok: a.ok === true, reasons };
    } catch {
        return null;
    }
}

function recordView(r: ReviewRow) {
    return {
        id: r.id,
        player: { id: r.player_id, username: r.username, trust_level: r.trust_level },
        level_id: r.level_id,
        level_name: r.level_name,
        level_version: r.level_version,
        category: r.category,
        time_ms: r.time_ms,
        deaths: r.deaths,
        damage_taken: r.damage_taken,
        collectibles: r.collectibles,
        total_collectibles: r.total_collectibles,
        created_at: r.created_at,
        verified_at: r.verified_at,
        verification_status: r.verification_status,
        // Why it waits (« En attente du replay. », « Nouveau record mondial : vérification manuelle. »…), or the decision's note.
        notes: r.verification_notes,
        rejection_reason: r.rejection_reason,
        // The replay sent with the run (its own status), null when none was received.
        replay: r.replay_id && r.replay_status ? { id: r.replay_id, status: r.replay_status } : null,
        analysis: analysisOf(r.analysis),
    };
}

/**
 * GET /admin/moderation/records?status=PENDING|VERIFIED|REJECTED&limit=&offset= → {records, total,
 * has_more, offset, status}: the records held for review oldest first (a queue), the decided
 * ones newest first; 20 by default, 50 at most.
 */
export async function listRecords(ctx: Ctx): Promise<Response> {
    await requireAdminRole(ctx);
    const page = paging(ctx.url, 20, 50);
    const status = queryEnum(ctx.url, "status", REVIEW_STATUSES, "PENDING");
    const db = ctx.env.DB;
    const [rows, total] = await Promise.all([recordsForReview(db, status, page.limit + 1, page.offset, status !== "PENDING"), countRecords(db, status)]);
    return json(ctx, {
        records: rows.slice(0, page.limit).map(recordView),
        total,
        has_more: rows.length > page.limit,
        offset: page.offset,
        status,
    });
}

/**
 * POST /admin/moderation/records/{recordId}/review {decision: "VERIFIED" | "REJECTED", reason?}
 * (reason: 200 characters at most, kept as the rejection's reason): a record held PENDING only
 * (409 NOT_PENDING otherwise). Journal: admin_record_verified / admin_record_rejected.
 */
export async function reviewRecord(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    await rateLimit(ctx, RULES.adminWrite, "player:" + auth.player.id);
    const id = ctx.params.recordId ?? "";
    const v = new Validator(await readJsonObject(ctx), ["decision", "reason"]);
    const decision = v.oneOf("decision", ["VERIFIED", "REJECTED"] as const)!;
    const reason = v.str("reason", { max: 200, optional: true, trim: true }) || undefined;
    v.done();
    if (!RECORD_ID_RE.test(id)) throw Errors.notFound("RECORD_NOT_FOUND", "Record introuvable.");
    const { record: r, ranking } = await decideRecord(ctx, id, decision, reason);
    const db = ctx.env.DB;
    const [player, level] = await Promise.all([
        db.prepare("SELECT username FROM players WHERE id = ?1").bind(r.player_id).first<{ username: string }>(),
        db.prepare("SELECT name FROM levels WHERE id = ?1").bind(r.level_id).first<{ name: string }>(),
    ]);
    await audit(ctx, auth.player.id, decision === "VERIFIED" ? "admin_record_verified" : "admin_record_rejected", {
        target: r.player_id,
        target_username: player?.username ?? null,
        record: { id: r.id, level_id: r.level_id, level_name: level?.name ?? null, category: r.category, time_ms: r.time_ms },
        ...(reason ? { reason } : {}),
        by_username: auth.player.username,
    });
    return json(ctx, { record_id: r.id, verification_status: decision, ranking, summary: await summaryOf(db) });
}
