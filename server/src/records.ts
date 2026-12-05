// Record submission and verification.
//
// Validation levels (in order): schema -> level exists and is ranked -> exact level
// revision (id + version + content hash) -> compatible game version -> category rules ->
// progression consistency -> duplicate attempt -> impossible times -> replay analysis and
// trust level. The client is never trusted: a submitted time is only VERIFIED by the
// server's own decision.

import { audit, requireAuth, type AuthInfo } from "./auth";
import { sha256Hex } from "./crypto";
import { ApiError, Errors, json, nowIso, readJsonObject, readLimited, type Ctx } from "./http";
import { ensureRankingEnabled, getLevel } from "./levels";
import { playerSummary, recordJson, type LevelRow, type LevelVersionRow, type PlayerRow, type RecordRow } from "./model";
import { adminReplayHeaders, adminViewing, auditAdminView, statusLock, usernameOf, type AdminLock } from "./adminView";
import { notify } from "./notifications";
import { RULES, rateLimit } from "./ratelimit";
import { MAX_REPLAY_UPLOAD, ReplayError, analyzeReplay, inflateContainer, parseReplay, type ReplayAnalysis } from "./replay";
import {
    CATEGORIES,
    HASH_RE,
    LEVEL_ID_RE,
    MODES,
    SEMVER_RE,
    UUID_RE,
    Validator,
    compareVersions,
} from "./validate";

export type ReplayState = "none" | "valid" | "invalid";

export interface Decision {
    status: RecordRow["verification_status"];
    reason: string | null;
    note: string | null;
}

/**
 * Trust levels: 0 new account, 1 has verified runs with replays, 2 long clean history,
 * 3 set by moderators. On an established board (ESTABLISHED_BOARD players or more), a new
 * world record by an account below level 2, or any record crushing the world record, is
 * reviewed manually. On a young board the world record is not a meaningful reference yet
 * (one casual run): the impossible-time floor of the level and the replay analysis decide.
 */
export const ESTABLISHED_BOARD = 5;
export const HELD_FOR_REVIEW_PREFIX = "Record mondial battu de plus de 20 %";
export interface BoardContext {
    /** Rank this time would take among the verified bests of other players. */
    rank: number;
    /** Number of players ranked on the board. */
    size: number;
    /** Current world record (ms), null on an empty board. */
    worldRecordMs: number | null;
}

/** `opts.needsReplay`: only VERIFIED once the server has checked the replay (the challenges' runs). */
export function decide(trust: number, replay: ReplayState, timeMs: number, board: BoardContext, opts: { needsReplay?: boolean } = {}): Decision {
    if (replay === "invalid") return { status: "REJECTED", reason: "REPLAY_INVALID", note: null };
    if (opts.needsReplay && replay !== "valid") return { status: "PENDING", reason: null, note: "En attente du replay." };
    const established = board.size >= ESTABLISHED_BOARD;
    if (established && board.rank === 1 && board.worldRecordMs !== null && timeMs < board.worldRecordMs * 0.8 && trust < 3)
        return { status: "PENDING", reason: null, note: HELD_FOR_REVIEW_PREFIX + " : vérification manuelle." };
    if (established && board.rank === 1 && trust < 2)
        return { status: "PENDING", reason: null, note: "Nouveau record mondial : vérification manuelle." };
    if (replay === "valid") return { status: "VERIFIED", reason: null, note: null };
    if (trust >= 2) return { status: "VERIFIED", reason: null, note: null };
    return { status: "PENDING", reason: null, note: "En attente du replay." };
}

/** Position this time would take on the board (other players' verified bests). */
async function boardContext(ctx: Ctx, levelHash: string, category: string, timeMs: number, playerId: string): Promise<BoardContext> {
    const row = await ctx.env.DB.prepare(
        `SELECT SUM(CASE WHEN b.time_ms <= ?3 THEN 1 ELSE 0 END) AS better, COUNT(*) AS size, MIN(b.time_ms) AS wr
         FROM player_bests b JOIN players p ON p.id = b.player_id
         WHERE b.level_hash = ?1 AND b.category = ?2 AND b.player_id <> ?4 AND p.account_status = 'active'`,
    )
        .bind(levelHash, category, timeMs, playerId)
        .first<{ better: number | null; size: number; wr: number | null }>();
    return { rank: (row?.better ?? 0) + 1, size: row?.size ?? 0, worldRecordMs: row?.wr ?? null };
}

/** Current rank of a player on a board (null when not ranked). */
export async function playerRank(ctx: Ctx, levelHash: string, category: string, playerId: string): Promise<number | null> {
    const row = await ctx.env.DB.prepare(
        `SELECT (SELECT COUNT(*) FROM player_bests o JOIN players p ON p.id = o.player_id
                 WHERE o.level_hash = b.level_hash AND o.category = b.category AND p.account_status = 'active'
                   AND (o.time_ms < b.time_ms OR (o.time_ms = b.time_ms AND (o.achieved_at < b.achieved_at
                        OR (o.achieved_at = b.achieved_at AND o.player_id < b.player_id))))) + 1 AS rank
         FROM player_bests b WHERE b.player_id = ?1 AND b.level_hash = ?2 AND b.category = ?3`,
    )
        .bind(playerId, levelHash, category)
        .first<{ rank: number }>();
    return row ? row.rank : null;
}

async function boardSize(ctx: Ctx, levelHash: string, category: string): Promise<number> {
    const row = await ctx.env.DB.prepare(
        `SELECT COUNT(*) AS n FROM player_bests b JOIN players p ON p.id = b.player_id
         WHERE b.level_hash = ?1 AND b.category = ?2 AND p.account_status = 'active'`,
    )
        .bind(levelHash, category)
        .first<{ n: number }>();
    return row?.n ?? 0;
}

const CATEGORY_LABELS: Record<string, string> = {
    ANY_PERCENT: "Any%",
    HUNDRED_PERCENT: "100 %",
    NO_DEATH: "sans mort",
    NO_DAMAGE: "sans dégât",
};

/** m:ss,mmm, as the game shows times. */
export function formatRunTime(ms: number): string {
    const m = Math.floor(ms / 60000);
    const s = Math.floor((ms % 60000) / 1000);
    const r = ms % 1000;
    return `${m}:${String(s).padStart(2, "0")},${String(r).padStart(3, "0")}`;
}

/** The current world record of a leaderboard (verified bests of active accounts), or null. */
async function worldRecord(ctx: Ctx, levelHash: string, category: string): Promise<{ player_id: string; time_ms: number } | null> {
    return await ctx.env.DB.prepare(
        `SELECT b.player_id, b.time_ms FROM player_bests b JOIN players p ON p.id = b.player_id
         WHERE b.level_hash = ?1 AND b.category = ?2 AND p.account_status = 'active'
         ORDER BY b.time_ms ASC, b.achieved_at ASC LIMIT 1`,
    )
        .bind(levelHash, category)
        .first<{ player_id: string; time_ms: number }>();
}

/**
 * A verified time takes the world record from another player: the former holder is told
 * (notification « record_beaten », can be turned off). Never for a PENDING time.
 */
async function tellDethroned(ctx: Ctx, r: RecordRow, before: { player_id: string; time_ms: number } | null): Promise<void> {
    if (!before || before.player_id === r.player_id || r.time_ms >= before.time_ms) return;
    const now = await worldRecord(ctx, r.level_hash, r.category);
    if (!now || now.player_id !== r.player_id) return;
    const level = await ctx.env.DB.prepare("SELECT name FROM levels WHERE id = ?1").bind(r.level_id).first<{ name: string }>();
    await notify(ctx, before.player_id, "record_beaten", {
        actor: r.player_id,
        data: {
            official: r.level_id,
            title: level?.name ?? r.level_id,
            category: r.category,
            category_label: CATEGORY_LABELS[r.category] ?? r.category,
            time: formatRunTime(r.time_ms),
            previous: formatRunTime(before.time_ms),
            time_ms: r.time_ms,
            previous_ms: before.time_ms,
        },
    });
}

/** Updates the historic best of the player if this verified record improves it. */
async function updateBest(ctx: Ctx, r: RecordRow): Promise<{ improved: boolean; previousMs: number | null }> {
    const prev = await ctx.env.DB.prepare("SELECT time_ms FROM player_bests WHERE player_id = ?1 AND level_hash = ?2 AND category = ?3")
        .bind(r.player_id, r.level_hash, r.category)
        .first<{ time_ms: number }>();
    if (prev && prev.time_ms <= r.time_ms) return { improved: false, previousMs: prev.time_ms };
    await ctx.env.DB.prepare(
        `INSERT INTO player_bests (player_id, level_id, level_hash, category, record_id, time_ms, achieved_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)
         ON CONFLICT (player_id, level_hash, category) DO UPDATE SET record_id = ?5, time_ms = ?6, achieved_at = ?7
         WHERE excluded.time_ms < player_bests.time_ms`,
    )
        .bind(r.player_id, r.level_id, r.level_hash, r.category, r.id, r.time_ms, r.created_at)
        .run();
    // 2.45: the revisions published with « Garder les records » after this one count it too.
    await ctx.env.DB.prepare(
        `INSERT INTO player_bests (player_id, level_id, level_hash, category, record_id, time_ms, achieved_at)
         SELECT ?1, ?2, l.to_hash, ?4, ?5, ?6, ?7 FROM campaign_board_links l WHERE l.from_hash = ?3
         ON CONFLICT (player_id, level_hash, category) DO UPDATE SET record_id = excluded.record_id, time_ms = excluded.time_ms,
           achieved_at = excluded.achieved_at WHERE excluded.time_ms < player_bests.time_ms`,
    )
        .bind(r.player_id, r.level_id, r.level_hash, r.category, r.id, r.time_ms, r.created_at)
        .run();
    return { improved: true, previousMs: prev ? prev.time_ms : null };
}

/** Promotes / demotes the trust level after a verification decision. */
async function updateTrust(ctx: Ctx, playerId: string): Promise<void> {
    const stats = await ctx.env.DB.prepare(
        `SELECT
           (SELECT COUNT(*) FROM records WHERE player_id = ?1 AND verification_status = 'VERIFIED' AND replay_id IS NOT NULL) AS verified,
           (SELECT COUNT(*) FROM records WHERE player_id = ?1 AND verification_status = 'REJECTED' AND created_at >= ?2) AS rejected,
           (SELECT trust_level FROM players WHERE id = ?1) AS trust`,
    )
        .bind(playerId, new Date(Date.now() - 30 * 86400000).toISOString())
        .first<{ verified: number; rejected: number; trust: number }>();
    if (!stats) return;
    let trust = stats.trust;
    if (stats.rejected > 0) trust = Math.min(trust, 0);
    else if (trust < 3) {
        if (stats.verified >= 15) trust = Math.max(trust, 2);
        else if (stats.verified >= 3) trust = Math.max(trust, 1);
    }
    if (trust !== stats.trust) {
        await ctx.env.DB.prepare("UPDATE players SET trust_level = ?1 WHERE id = ?2").bind(trust, playerId).run();
        await audit(ctx, playerId, "trust_level_changed", { from: stats.trust, to: trust });
    }
}

export interface RankingChange {
    previous_rank: number | null;
    rank: number | null;
    total: number;
    personal_best_improved: boolean;
    previous_best_ms: number | null;
}

/** Applies a decision to a stored record; maintains bests and trust. */
export async function applyDecision(ctx: Ctx, r: RecordRow, d: Decision): Promise<RankingChange> {
    const previousRank = await playerRank(ctx, r.level_hash, r.category, r.player_id);
    const now = nowIso();
    await ctx.env.DB.prepare(
        "UPDATE records SET verification_status = ?1, rejection_reason = ?2, verification_notes = ?3, verified_at = ?4 WHERE id = ?5",
    )
        .bind(d.status, d.reason, d.note, d.status === "VERIFIED" ? now : null, r.id)
        .run();
    r.verification_status = d.status;
    r.rejection_reason = d.reason;
    r.verification_notes = d.note;
    r.verified_at = d.status === "VERIFIED" ? now : null;
    let improved = false;
    let previousMs: number | null = null;
    if (d.status === "VERIFIED") {
        const before = await worldRecord(ctx, r.level_hash, r.category);
        ({ improved, previousMs } = await updateBest(ctx, r));
        if (improved) await tellDethroned(ctx, r, before);
    }
    else {
        const best = await ctx.env.DB.prepare("SELECT time_ms FROM player_bests WHERE player_id = ?1 AND level_hash = ?2 AND category = ?3")
            .bind(r.player_id, r.level_hash, r.category)
            .first<{ time_ms: number }>();
        previousMs = best?.time_ms ?? null;
    }
    if (d.status !== "PENDING") await updateTrust(ctx, r.player_id);
    return {
        previous_rank: previousRank,
        rank: await playerRank(ctx, r.level_hash, r.category, r.player_id),
        total: await boardSize(ctx, r.level_hash, r.category),
        personal_best_improved: improved,
        previous_best_ms: previousMs,
    };
}

/**
 * Re-applies the current rules to a record held PENDING although its replay was verified
 * (rules changed, or the board grew/shrank since). Manual decisions are never undone:
 * only PENDING records are concerned. Returns true when the status changed.
 */
export async function recheckHeld(ctx: Ctx, r: RecordRow): Promise<boolean> {
    if (r.verification_status !== "PENDING" || !r.replay_id) return false;
    const meta = await ctx.env.DB.prepare("SELECT verification_status FROM replay_metadata WHERE id = ?1")
        .bind(r.replay_id)
        .first<{ verification_status: string }>();
    if (meta?.verification_status !== "VERIFIED") return false;
    const player = await ctx.env.DB.prepare("SELECT trust_level FROM players WHERE id = ?1").bind(r.player_id).first<{ trust_level: number }>();
    const board = await boardContext(ctx, r.level_hash, r.category, r.time_ms, r.player_id);
    const d = decide(player?.trust_level ?? 0, "valid", r.time_ms, board);
    if (d.status === "PENDING" && d.note === r.verification_notes) return false;
    await applyDecision(ctx, r, d);
    await audit(ctx, r.player_id, "record_rechecked", { record_id: r.id, status: d.status });
    return d.status !== "PENDING";
}

// -------------------------------------------------------------------- submit

/**
 * A revision the server does not know (no row with its content hash) is a release not
 * registered yet when no revision of the server has its file's number and that number is
 * above the current one (as before), or when an administrator's online revision, made by an
 * older game, holds that number (the release's levels are then registered under the next free
 * number). Anything else (a modified file, an old copy) is refused for good.
 */
async function registrationPending(ctx: Ctx, level: LevelRow, fileRevision: number, gameVersion: string): Promise<boolean> {
    const same = await ctx.env.DB.prepare(
        `SELECT v.min_game_version,
                EXISTS (SELECT 1 FROM campaign_level_files f WHERE f.level_id = v.level_id AND f.content_hash = v.content_hash) AS online
         FROM level_versions v WHERE v.level_id = ?1 AND v.version = ?2`,
    )
        .bind(level.id, fileRevision)
        .first<{ min_game_version: string; online: number }>();
    if (!same) return fileRevision > level.current_version;
    return same.online === 1 && compareVersions(gameVersion, same.min_game_version) > 0;
}

export async function submit(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    await rateLimit(ctx, RULES.submit, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 4 * 1024);
    // `player_id` is deliberately not accepted: the player comes from the session.
    const v = new Validator(body, [
        "level_id", "level_version", "level_hash", "mode", "category", "time_ms", "deaths", "damage_taken",
        "collectibles", "total_collectibles", "kills", "score", "game_version", "attempt_id", "has_replay",
    ]);
    const levelId = v.str("level_id", { max: 64, pattern: LEVEL_ID_RE });
    const levelVersion = v.int("level_version", { min: 1, max: 1_000_000 });
    const levelHash = v.str("level_hash", { min: 64, max: 64, pattern: HASH_RE });
    const mode = v.oneOf("mode", MODES, { optional: true }) ?? "STANDARD";
    const category = v.oneOf("category", CATEGORIES);
    const timeMs = v.int("time_ms", { min: 1, max: 24 * 3600 * 1000 });
    const deaths = v.int("deaths", { min: 0, max: 9999 });
    const damage = v.int("damage_taken", { min: 0, max: 1_000_000, optional: true }) ?? 0;
    const collectibles = v.int("collectibles", { min: 0, max: 10_000, optional: true }) ?? 0;
    const totalCollectibles = v.int("total_collectibles", { min: 0, max: 10_000, optional: true }) ?? 0;
    const kills = v.int("kills", { min: 0, max: 100_000, optional: true }) ?? 0;
    const score = v.int("score", { min: 0, max: 100_000_000, optional: true }) ?? 0;
    const gameVersion = v.str("game_version", { max: 16, pattern: SEMVER_RE });
    const attemptId = v.str("attempt_id", { min: 36, max: 36, pattern: UUID_RE });
    const hasReplay = v.bool("has_replay", { optional: true }) ?? false;
    v.done();

    // Level and exact revision: the content hash is the revision (it holds the file's own
    // revision number). The server's number of that revision may differ from the file's: a
    // release registered after an administrator's online revisions took its number gets the
    // next free one (scripts/levels-migration.mjs, docs/online/CAMPAIGN_REVISIONS.md § 6).
    const level = await getLevel(ctx, levelId!);
    ensureRankingEnabled(level);
    const version = await ctx.env.DB.prepare("SELECT * FROM level_versions WHERE level_id = ?1 AND content_hash = ?2")
        .bind(level.id, levelHash)
        .first<LevelVersionRow>();
    // A revision the server does not have yet: the game was updated before the server
    // registered its levels. Temporary: the game keeps the run and sends it again later.
    if (!version && (await registrationPending(ctx, level, levelVersion!, gameVersion!)))
        throw Errors.conflict("LEVEL_VERSION_PENDING", "Cette révision du niveau n'est pas encore enregistrée sur le serveur.", {
            current_version: level.current_version,
        });
    if (!version)
        throw Errors.conflict("LEVEL_VERSION_MISMATCH", "Cette version du niveau n'est pas reconnue par le serveur.", {
            current_version: level.current_version,
        });
    if (version.compatibility_status !== "active")
        throw Errors.conflict("LEVEL_VERSION_RETIRED", "Cette version du niveau n'est plus classée.", {
            current_version: level.current_version,
        });
    if (compareVersions(gameVersion!, version.min_game_version) < 0 || compareVersions(gameVersion!, ctx.env.MIN_GAME_VERSION) < 0)
        throw new ApiError(426, "GAME_VERSION_UNSUPPORTED", "Version du jeu trop ancienne pour le classement en ligne.", {
            min_game_version: version.min_game_version,
        });

    // Category rules: a client that submits a run in a category it does not meet is buggy
    // or modified; nothing is stored.
    const ruleErrors: string[] = [];
    if (category === "HUNDRED_PERCENT" && collectibles < version.total_collectibles) ruleErrors.push("tous les objets ne sont pas récupérés");
    if ((category === "NO_DEATH" || category === "NO_DAMAGE") && deaths! > 0) ruleErrors.push("le run contient des morts");
    if (category === "NO_DAMAGE" && damage > 0) ruleErrors.push("le run contient des dégâts");
    if (ruleErrors.length) throw new ApiError(422, "CATEGORY_RULES_NOT_MET", "Le run ne respecte pas les règles de la catégorie.", ruleErrors);
    // Progression consistency with the level revision.
    if (totalCollectibles !== version.total_collectibles || collectibles > version.total_collectibles)
        throw new ApiError(422, "INCONSISTENT_PROGRESS", "Données de progression incohérentes avec le niveau.");

    // Idempotence: the same attempt can be resubmitted (lost response, offline queue).
    const existing = await ctx.env.DB.prepare("SELECT * FROM records WHERE player_id = ?1 AND attempt_id = ?2")
        .bind(auth.player.id, attemptId)
        .all<RecordRow>();
    for (const r of existing.results) {
        if (r.time_ms !== timeMs || r.deaths !== deaths || r.level_hash !== levelHash)
            throw Errors.conflict("ATTEMPT_CONFLICT", "Cette tentative a déjà été soumise avec d'autres données.");
        if (r.category === category) {
            return json(ctx, {
                duplicate: true,
                record: recordJson(r, { owner: true }),
                replay: { required: r.replay_id === null && r.verification_status === "PENDING", upload_path: `/api/v1/records/${r.id}/replay` },
                ranking: null,
            });
        }
    }

    const record: RecordRow = {
        id: crypto.randomUUID(),
        player_id: auth.player.id,
        level_id: level.id,
        level_version: version.version,
        level_hash: version.content_hash,
        mode,
        category: category!,
        time_ms: timeMs!,
        deaths: deaths!,
        damage_taken: damage,
        collectibles,
        total_collectibles: totalCollectibles,
        kills,
        score,
        game_version: gameVersion!,
        attempt_id: attemptId!,
        verification_status: "PENDING",
        rejection_reason: null,
        verification_notes: null,
        replay_id: existing.results.find((r) => r.replay_id)?.replay_id ?? null,
        created_at: nowIso(),
        verified_at: null,
    };
    try {
        await ctx.env.DB.prepare(
            `INSERT INTO records (id, player_id, level_id, level_version, level_hash, mode, category, time_ms, deaths, damage_taken,
               collectibles, total_collectibles, kills, score, game_version, attempt_id, verification_status, replay_id, created_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, 'PENDING', ?17, ?18)`,
        )
            .bind(record.id, record.player_id, record.level_id, record.level_version, record.level_hash, record.mode, record.category,
                record.time_ms, record.deaths, record.damage_taken, record.collectibles, record.total_collectibles, record.kills,
                record.score, record.game_version, record.attempt_id, record.replay_id, record.created_at)
            .run();
    } catch (e) {
        // Two identical submissions racing each other.
        if (String(e).includes("UNIQUE")) throw Errors.conflict("DUPLICATE_SUBMISSION", "Tentative déjà enregistrée.");
        throw e;
    }

    let decision: Decision;
    if (record.time_ms < version.min_time_ms) {
        decision = { status: "REJECTED", reason: "IMPOSSIBLE_TIME", note: null };
        await audit(ctx, auth.player.id, "record_rejected_impossible_time", { record_id: record.id, time_ms: record.time_ms });
    } else if (record.time_ms > version.time_limit_ms) {
        decision = { status: "REJECTED", reason: "TIME_OVER_LIMIT", note: null };
    } else {
        // A replay already analysed for this attempt (another category) counts here too.
        let replayState: ReplayState = "none";
        if (record.replay_id) {
            const meta = await ctx.env.DB.prepare("SELECT verification_status FROM replay_metadata WHERE id = ?1")
                .bind(record.replay_id)
                .first<{ verification_status: string }>();
            replayState = meta?.verification_status === "VERIFIED" ? "valid" : meta?.verification_status === "REJECTED" ? "invalid" : "none";
        }
        const board = await boardContext(ctx, record.level_hash, record.category, record.time_ms, auth.player.id);
        decision = decide(auth.player.trust_level, replayState, record.time_ms, board);
    }
    const ranking = await applyDecision(ctx, record, decision);
    return json(
        ctx,
        {
            duplicate: false,
            record: recordJson(record, { owner: true }),
            replay: {
                required: record.replay_id === null && record.verification_status === "PENDING",
                accepted: hasReplay,
                upload_path: `/api/v1/records/${record.id}/replay`,
            },
            ranking,
        },
        { status: 201 },
    );
}

// ----------------------------------------------------------------------- get

async function loadRecord(ctx: Ctx, id: string): Promise<RecordRow & { owner_visibility: string; owner_status: string }> {
    if (!/^[0-9a-f-]{36}$/.test(id)) throw Errors.notFound("RECORD_NOT_FOUND", "Record introuvable.");
    const r = await ctx.env.DB.prepare(
        `SELECT r.*, p.profile_visibility AS owner_visibility, p.account_status AS owner_status
         FROM records r JOIN players p ON p.id = r.player_id WHERE r.id = ?1`,
    )
        .bind(id)
        .first<RecordRow & { owner_visibility: string; owner_status: string }>();
    if (!r) throw Errors.notFound("RECORD_NOT_FOUND", "Record introuvable.");
    return r;
}

/** Others only see VERIFIED records of public profiles; the owner sees everything. */
function canView(r: RecordRow & { owner_visibility: string; owner_status: string }, viewer: AuthInfo | null): boolean {
    if (viewer && viewer.player.id === r.player_id) return true;
    return r.verification_status === "VERIFIED" && r.owner_status === "active";
}

/**
 * 2.75.3: what would stop another player on this record or its replay — a masked profile, an
 * account not active, a record pending or refused — that an administrator goes through.
 */
function recordLocks(r: RecordRow & { owner_visibility: string; owner_status: string }, replayStatus: string | null = null): AdminLock[] {
    const out: AdminLock[] = [];
    if (r.owner_visibility === "private") out.push("profile_private");
    if (r.owner_status !== "active") out.push("account_inactive");
    const sl = statusLock(r.verification_status !== "VERIFIED" ? r.verification_status : replayStatus);
    if (sl) out.push(sl);
    return out;
}

export async function getRecord(ctx: Ctx, viewer: AuthInfo | null): Promise<Response> {
    let r = await loadRecord(ctx, ctx.params.recordId!);
    const owner = viewer?.player.id === r.player_id;
    // 2.75: an administrator reads a verified record of an account that is not active (moderation; its replay journaled).
    // 2.75.3: and any record (pending, refused) of any profile, with `admin_view` (the session's role, never a parameter).
    const admin = !owner && adminViewing(viewer, r.player_id);
    if (!canView(r, viewer) && !admin) throw Errors.notFound("RECORD_NOT_FOUND", "Record introuvable.");
    // The game polls its PENDING records: a record held by an outdated rule is re-decided.
    if (owner && (await recheckHeld(ctx, r))) r = await loadRecord(ctx, r.id);
    const p = await ctx.env.DB.prepare("SELECT * FROM players WHERE id = ?1").bind(r.player_id).first<PlayerRow>();
    const rank = r.verification_status === "VERIFIED" ? await playerRank(ctx, r.level_hash, r.category, r.player_id) : null;
    const best = await ctx.env.DB.prepare("SELECT record_id FROM player_bests WHERE player_id = ?1 AND level_hash = ?2 AND category = ?3")
        .bind(r.player_id, r.level_hash, r.category)
        .first<{ record_id: string }>();
    return json(ctx, {
        record: recordJson(r, { owner }),
        player: playerSummary(p!),
        is_personal_best: best?.record_id === r.id,
        rank: best?.record_id === r.id ? rank : null,
        ...(admin
            ? { admin_view: { locks: recordLocks(r), status: r.verification_status, rejection_reason: r.rejection_reason, verification_notes: r.verification_notes } }
            : {}),
    });
}

// ------------------------------------------------------------------- replays

export async function uploadReplay(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    await rateLimit(ctx, RULES.replayUpload, "player:" + auth.player.id);
    const r = await loadRecord(ctx, ctx.params.recordId!);
    if (r.player_id !== auth.player.id) throw Errors.forbidden("NOT_OWNER", "Ce record ne vous appartient pas.");
    if (r.replay_id) throw Errors.conflict("REPLAY_EXISTS", "Un replay est déjà associé à cette tentative.");
    if (r.verification_status === "REJECTED") throw Errors.conflict("RECORD_REJECTED", "Ce record a été refusé.");
    const type = (ctx.request.headers.get("content-type") ?? "").toLowerCase();
    if (!type.startsWith("application/octet-stream"))
        throw new ApiError(415, "UNSUPPORTED_MEDIA_TYPE", "Le replay doit être envoyé en application/octet-stream.");
    const data = await readLimited(ctx.request, MAX_REPLAY_UPLOAD);
    const version = await ctx.env.DB.prepare("SELECT * FROM level_versions WHERE level_id = ?1 AND content_hash = ?2")
        .bind(r.level_id, r.level_hash)
        .first<LevelVersionRow>();
    if (!version) throw Errors.notFound("LEVEL_VERSION_NOT_FOUND", "Version de niveau inconnue.");

    let analysis: ReplayAnalysis;
    let frameCount = 0;
    let durationMs = 0;
    let formatVersion = 1;
    try {
        const replay = parseReplay(await inflateContainer(data));
        frameCount = replay.frames.length;
        durationMs = replay.durationMs;
        formatVersion = replay.formatVersion;
        analysis = analyzeReplay(replay, r, version);
    } catch (e) {
        if (!(e instanceof ReplayError)) throw e;
        // An unreadable file is a client error: nothing is stored, the client may retry.
        throw new ApiError(422, "REPLAY_MALFORMED", `Replay illisible : ${e.message}.`);
    }

    const replayId = crypto.randomUUID();
    const key = `replays/${r.player_id}/${r.attempt_id}.cprz`;
    const digest = await sha256Hex(data);
    // R2 is private: the object is only ever served through GET /records/{id}/replay.
    await ctx.env.STORAGE.put(key, data, {
        httpMetadata: { contentType: "application/octet-stream" },
        customMetadata: { record_id: r.id, sha256: digest, format: "CPRZ/CPRP" },
    });
    const status = analysis.ok ? "VERIFIED" : "REJECTED";
    try {
        await ctx.env.DB.batch([
            ctx.env.DB.prepare(
                `INSERT INTO replay_metadata (id, record_id, player_id, attempt_id, storage_key, file_size, sha256, format_version,
                   frame_count, duration_ms, verification_status, analysis, created_at)
                 VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?13, ?8, ?9, ?10, ?11, ?12)`,
            ).bind(replayId, r.id, r.player_id, r.attempt_id, key, data.byteLength, digest, frameCount, durationMs, status,
                JSON.stringify(analysis), nowIso(), formatVersion),
            ctx.env.DB.prepare("UPDATE records SET replay_id = ?1 WHERE player_id = ?2 AND attempt_id = ?3").bind(replayId, r.player_id, r.attempt_id),
        ]);
    } catch (e) {
        if (String(e).includes("UNIQUE")) throw Errors.conflict("REPLAY_EXISTS", "Un replay est déjà associé à cette tentative.");
        throw e;
    }
    if (!analysis.ok) await audit(ctx, r.player_id, "replay_rejected", { record_id: r.id, reasons: analysis.reasons.slice(0, 5) });

    // Re-evaluate every record of this attempt that is still pending.
    const siblings = await ctx.env.DB.prepare(
        "SELECT * FROM records WHERE player_id = ?1 AND attempt_id = ?2 AND verification_status = 'PENDING'",
    )
        .bind(r.player_id, r.attempt_id)
        .all<RecordRow>();
    const fresh = await ctx.env.DB.prepare("SELECT trust_level FROM players WHERE id = ?1").bind(r.player_id).first<{ trust_level: number }>();
    const results = [];
    for (const s of siblings.results) {
        s.replay_id = replayId;
        const board = await boardContext(ctx, s.level_hash, s.category, s.time_ms, s.player_id);
        const d = decide(fresh?.trust_level ?? 0, analysis.ok ? "valid" : "invalid", s.time_ms, board);
        if (!analysis.ok) d.note = analysis.reasons.join(" ; ").slice(0, 500);
        const ranking = await applyDecision(ctx, s, d);
        results.push({ record: recordJson(s, { owner: true }), ranking });
    }
    return json(ctx, { replay_id: replayId, verification_status: status, analysis, records: results }, { status: 201 });
}

export async function downloadReplay(ctx: Ctx, viewer: AuthInfo | null): Promise<Response> {
    const r = await loadRecord(ctx, ctx.params.recordId!);
    const isOwner = viewer?.player.id === r.player_id;
    // 2.75: an administrator (the session's role, never a parameter) watches through the privacy locks — a
    // hidden profile, an account that is not active — for moderation, journaled. 2.75.3: and a record or a
    // replay not verified (pending, refused: `x-admin-replay-status`, never counted as verified). A
    // technical impossibility stays one: no replay sent, its file gone (REPLAY_NOT_FOUND, with its reason).
    const admin = !isOwner && adminViewing(viewer, r.player_id);
    if (!canView(r, viewer) && !admin) throw Errors.notFound("RECORD_NOT_FOUND", "Record introuvable.");
    if (!isOwner && !admin && r.owner_visibility === "private") throw Errors.forbidden("PROFILE_PRIVATE", "Le joueur a masqué son profil.");
    if (!r.replay_id) throw Errors.notFound("REPLAY_NOT_FOUND", "Aucun replay pour ce record.");
    const meta = await ctx.env.DB.prepare("SELECT storage_key, sha256, verification_status FROM replay_metadata WHERE id = ?1")
        .bind(r.replay_id)
        .first<{ storage_key: string; sha256: string; verification_status: string }>();
    if (!meta || (!isOwner && !admin && meta.verification_status !== "VERIFIED")) throw Errors.notFound("REPLAY_NOT_FOUND", "Aucun replay pour ce record.");
    const obj = await ctx.env.STORAGE.get(meta.storage_key);
    if (!obj) throw Errors.notFound("REPLAY_NOT_FOUND", "Fichier de replay absent.");
    let adminHeaders: Record<string, string> = {};
    if (admin) {
        const locks = recordLocks(r, meta.verification_status);
        if (locks.length) {
            const title = await ctx.env.DB.prepare("SELECT name FROM levels WHERE id = ?1").bind(r.level_id).first<{ name: string }>();
            await auditAdminView(ctx, viewer!, "admin_replay_viewed", { id: r.player_id, username: await usernameOf(ctx, r.player_id) }, locks, {
                item: title?.name ?? r.level_id,
                record_id: r.id,
            });
            const status = r.verification_status !== "VERIFIED" ? r.verification_status : meta.verification_status !== "VERIFIED" ? meta.verification_status : null;
            adminHeaders = adminReplayHeaders(locks, status);
        }
    }
    return new Response(obj.body, {
        headers: {
            "content-type": "application/octet-stream",
            "content-length": String(obj.size),
            "x-replay-sha256": meta.sha256,
            "cache-control": "private, max-age=3600",
            "x-content-type-options": "nosniff",
            ...adminHeaders,
        },
    });
}
