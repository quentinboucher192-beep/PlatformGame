// Moderation routes, enabled only when the ADMIN_TOKEN secret is set (wrangler secret put).
// The token is never distributed with the game: these routes are for the operators.

import { refreshAllClanPoints } from "./clans";
import { audit } from "./auth";
import { secretsEqual } from "./crypto";
import { ApiError, Errors, json, readJsonObject, type Ctx } from "./http";
import type { RecordRow } from "./model";
import { levelRegistrationSql } from "./levelRegistration.mjs";
import { parseLayout } from "./race";
import { applyDecision, type RankingChange } from "./records";
import { HASH_RE, LEVEL_ID_RE, PLANET_ID_RE, SEMVER_RE, Validator, paging } from "./validate";

export async function requireAdmin(ctx: Ctx): Promise<void> {
    const secret = ctx.env.ADMIN_TOKEN;
    if (!secret || secret.length < 32) throw Errors.notFound();
    const h = ctx.request.headers.get("authorization") ?? "";
    const token = h.startsWith("Bearer ") ? h.slice(7) : "";
    if (!token || !(await secretsEqual(token, secret))) {
        await audit(ctx, null, "admin_auth_failed");
        throw Errors.unauthorized();
    }
}

export const REVIEW_STATUSES = ["PENDING", "VERIFIED", "REJECTED"] as const;
export type ReviewStatus = (typeof REVIEW_STATUSES)[number];

/** A record as the moderation lists it: its row, its player, its level's name, its replay's status and analysis. */
export type ReviewRow = RecordRow & {
    username: string;
    trust_level: number;
    /** The replay's analysis by the server (JSON text: {ok, reasons, stats}), null without a replay. */
    analysis: string | null;
    /** The replay's own verification status (replay_metadata), null without a replay. */
    replay_status: string | null;
    level_name: string | null;
};

/**
 * The records of a verification status (shared by the operators' route and ADMINISTRATION ›
 * Modération): oldest first (a queue), or newest first.
 */
export async function recordsForReview(db: D1Database, status: ReviewStatus, limit: number, offset: number, newestFirst = false): Promise<ReviewRow[]> {
    const rows = await db
        .prepare(
            `SELECT r.*, p.username, p.trust_level, m.analysis, m.verification_status AS replay_status, l.name AS level_name
             FROM records r JOIN players p ON p.id = r.player_id
             LEFT JOIN replay_metadata m ON m.id = r.replay_id LEFT JOIN levels l ON l.id = r.level_id
             WHERE r.verification_status = ?1 ORDER BY r.created_at ${newestFirst ? "DESC" : "ASC"} LIMIT ?2 OFFSET ?3`,
        )
        .bind(status, limit, offset)
        .all<ReviewRow>();
    return rows.results;
}

/** How many records have that verification status. */
export async function countRecords(db: D1Database, status: ReviewStatus): Promise<number> {
    const row = await db.prepare("SELECT COUNT(*) AS n FROM records WHERE verification_status = ?1").bind(status).first<{ n: number }>();
    return row?.n ?? 0;
}

/**
 * A moderator's decision on a record held PENDING (shared by the operators' route and
 * ADMINISTRATION › Modération): the bests, ranks and trust levels follow (applyDecision).
 */
export async function decideRecord(
    ctx: Ctx,
    recordId: string,
    decision: "VERIFIED" | "REJECTED",
    reason: string | undefined,
): Promise<{ record: RecordRow; ranking: RankingChange }> {
    const r = await ctx.env.DB.prepare("SELECT * FROM records WHERE id = ?1").bind(recordId).first<RecordRow>();
    if (!r) throw Errors.notFound("RECORD_NOT_FOUND", "Record introuvable.");
    if (r.verification_status !== "PENDING") throw new ApiError(409, "NOT_PENDING", "Ce record n'est pas en attente.");
    const ranking = await applyDecision(ctx, r, {
        status: decision,
        reason: decision === "REJECTED" ? (reason ?? "MODERATION") : null,
        note: reason ?? "Vérifié manuellement.",
    });
    return { record: r, ranking };
}

/** GET /admin/records?status=PENDING */
export async function listForReview(ctx: Ctx): Promise<Response> {
    await requireAdmin(ctx);
    const page = paging(ctx.url, 50, 200);
    const status = ctx.url.searchParams.get("status") ?? "PENDING";
    if (!(REVIEW_STATUSES as readonly string[]).includes(status)) throw Errors.validation([{ field: "status", message: "statut inconnu" }]);
    const rows = await recordsForReview(ctx.env.DB, status as ReviewStatus, page.limit, page.offset);
    return json(ctx, { records: rows });
}

/** POST /admin/records/{id}/review {"decision": "VERIFIED"|"REJECTED", "reason": "..."} */
export async function review(ctx: Ctx): Promise<Response> {
    await requireAdmin(ctx);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["decision", "reason"]);
    const decision = v.oneOf("decision", ["VERIFIED", "REJECTED"] as const);
    const reason = v.str("reason", { max: 200, optional: true });
    v.done();
    const { record: r, ranking } = await decideRecord(ctx, ctx.params.recordId!, decision!, reason);
    await audit(ctx, r.player_id, "moderation_review", { record_id: r.id, decision });
    return json(ctx, { record_id: r.id, verification_status: decision, ranking });
}

export interface ManifestLevel {
    id: string;
    name: string;
    planet_id: string;
    planet_name: string;
    order: number;
    version: number;
    content_hash: string;
    total_collectibles: number;
    total_enemies: number;
    time_limit_ms: number;
    min_time_ms: number;
    bounds: [number, number];
    spawn: [number, number];
    exit: [number, number, number, number];
}

/** An entry of `CosmicPlatformer --online-manifest` (also the one of a campaign revision, 2.45). */
export function parseManifestLevel(raw: unknown, index: number | string): ManifestLevel {
    const where = typeof index === "number" ? `levels[${index}]` : index;
    if (raw === null || typeof raw !== "object" || Array.isArray(raw)) throw Errors.validation([{ field: where, message: "objet attendu" }]);
    const o = raw as Record<string, unknown>;
    const v = new Validator(o, ["id", "name", "planet_id", "planet_name", "order", "version", "content_hash", "total_collectibles",
        "total_enemies", "time_limit_ms", "min_time_ms", "bounds", "spawn", "exit"]);
    v.str("id", { max: 64, pattern: LEVEL_ID_RE });
    v.str("name", { min: 1, max: 80 });
    v.str("planet_id", { max: 64, pattern: PLANET_ID_RE });
    v.str("planet_name", { max: 80, optional: true });
    v.int("order", { min: 0, max: 1000 });
    v.int("version", { min: 1, max: 1_000_000 });
    v.str("content_hash", { min: 64, max: 64, pattern: HASH_RE });
    v.int("total_collectibles", { min: 0, max: 10_000 });
    v.int("total_enemies", { min: 0, max: 100_000 });
    v.int("time_limit_ms", { min: 1000, max: 24 * 3600 * 1000 });
    v.int("min_time_ms", { min: 0, max: 24 * 3600 * 1000 });
    const nums = (k: string, n: number) => {
        const a = o[k];
        if (!Array.isArray(a) || a.length !== n || !a.every((x) => typeof x === "number" && Number.isFinite(x))) v.fail(k, `${n} nombres attendus`);
    };
    nums("bounds", 2);
    nums("spawn", 2);
    nums("exit", 4);
    if (v.errors.length) throw Errors.validation(v.errors.map((e) => ({ field: `${where}.${e.field}`, message: e.message })));
    return o as unknown as ManifestLevel;
}

/**
 * POST /admin/levels: registers the level revisions of a game release (body = the output
 * of `CosmicPlatformer --online-manifest`: `levels`, `game_version`, `ranking_since`), with the
 * rules of scripts/levels-migration.mjs (src/levelRegistration.mjs): a revision is its content
 * hash; a new content gets the file's revision number, or the next free one when an
 * administrator's online revision took it, and becomes current; older ones become legacy
 * (their leaderboards stay readable, never mixed). Re-registering is idempotent.
 */
export async function registerLevels(ctx: Ctx): Promise<Response> {
    await requireAdmin(ctx);
    const body = await readJsonObject(ctx, 256 * 1024);
    if (!Array.isArray(body.levels) || body.levels.length === 0 || body.levels.length > 500)
        throw Errors.validation([{ field: "levels", message: "liste de 1 à 500 niveaux attendue" }]);
    const levels = body.levels.map((raw, i) => {
        // The race layout of an EXTRÊME level (--online-manifest writes it next to the entry).
        const o = raw !== null && typeof raw === "object" && !Array.isArray(raw) ? { ...(raw as Record<string, unknown>) } : raw;
        let race: unknown = undefined;
        if (o !== null && typeof o === "object" && !Array.isArray(o) && (o as Record<string, unknown>).race !== undefined) {
            race = parseLayout((o as Record<string, unknown>).race);
            if (!race) throw Errors.validation([{ field: `levels[${i}].race`, message: "tracé de course invalide" }]);
            delete (o as Record<string, unknown>).race;
        }
        return { ...parseManifestLevel(o, i), ...(race ? { race } : {}) };
    });
    const minGameVersion = typeof body.game_version === "string" && SEMVER_RE.test(body.game_version) ? body.game_version : ctx.env.MIN_GAME_VERSION;
    const rankingSince = typeof body.ranking_since === "string" && SEMVER_RE.test(body.ranking_since) ? body.ranking_since : null;
    const report: { id: string; version: number; file_version: number; result: string }[] = [];
    const now = new Date().toISOString();
    const stateOf = (l: ManifestLevel) =>
        ctx.env.DB.prepare(
            `SELECT (SELECT version FROM level_versions WHERE level_id = ?1 AND content_hash = ?2) AS version,
                    (SELECT content_hash FROM levels WHERE id = ?1) AS current_hash`,
        )
            .bind(l.id, l.content_hash)
            .first<{ version: number | null; current_hash: string | null }>();
    for (const l of levels) {
        const before = await stateOf(l);
        const sql = levelRegistrationSql(l, { gameVersion: minGameVersion, rankingSince, now });
        await ctx.env.DB.batch(sql.map((s) => ctx.env.DB.prepare(s)));
        const after = await stateOf(l);
        const result =
            before?.version != null
                ? before.current_hash !== l.content_hash && after?.current_hash === l.content_hash
                    ? "current"
                    : "unchanged"
                : after?.current_hash === l.content_hash
                  ? "current"
                  : "added_as_legacy";
        report.push({ id: l.id, version: after?.version ?? l.version, file_version: l.version, result });
    }
    // 2.66: the clans' points follow the current revision of the EXTRÊME levels.
    await refreshAllClanPoints(ctx.env.DB);
    await audit(ctx, null, "levels_registered", { count: levels.length });
    return json(ctx, { levels: report });
}
