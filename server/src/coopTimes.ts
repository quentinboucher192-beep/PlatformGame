// 2.121: the Duo and Trio TIME boards of the levels that are not EXTRÊME (docs/COOP.md § 12).
//
// A team of 2 or 3 that FINISHES a level of the campaign or of the community that is not EXTRÊME is ranked
// by its time, like the solo boards — but Duo and Trio never mix with each other nor with solo (their own
// tables, coop_time_runs, migration 0271; the solo records stay untouched). A team is its exact players
// (team_key). The board is the level's exact version (an official level's content hash, with the revisions
// it carried with « Garder les records » as its solo boards; a community level's version): records of
// incompatible versions never mix. The EXTRÊME levels keep their progression boards (coopRace.ts).
//
// Nothing the game says is believed: the team replay (format 5) is checked as the coop attempts are —
// every player's trajectory and inputs, the level's version and exit, the time against the replay's
// duration and the level's limits — and, for an online game, its inputs must be those the relay gave
// (coop_sessions). Each player confirms the attempt with their own account (coop_confirms, POST
// /coop/attempts/{attempt}/confirm): the team is ranked once all of them did.

import { optionalAuth, requireAuth } from "./auth";
import { pseudoVersionOf } from "./community";
import { COOP_SIMULATION_VERSION, teamInputsHash } from "./coopRace";
import { ApiError, Errors, json, nowIso, readJsonObject, readLimited, type Ctx } from "./http";
import type { LevelVersionRow } from "./model";
import { IN_KEYS, officialKeys } from "./race";
import { RULES, rateLimit } from "./ratelimit";
import { EventType, inflateContainer, MAX_REPLAY_UPLOAD, parseReplay, ReplayError, type Replay } from "./replay";
import { HASH_RE, LEVEL_ID_RE, Validator } from "./validate";

const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
const Revive = 15;
const Regroup = 16;
const Standby = 17;
const Return = 18;
/** Teams listed on a board at most. */
export const MAX_TEAMS = 100;

/** A time board: one version of one level that is not EXTRÊME. */
export interface TimeBoard {
    key: string;
    /** The boards it counts (an official level: itself and the revisions it carried). */
    keys: string[];
    kind: "official" | "community";
    levelId: string;
    version: number;
    hash: string;
    title: string;
    level: LevelVersionRow;
    /** An official revision that is no longer the current one (« legacy »): read, never submitted to. */
    retired: boolean;
    rankingEnabled: boolean;
}

/** The board of `levelId` (its version or hash; else its current one). An EXTRÊME level has none (409). */
export async function loadTimeBoard(ctx: Ctx, kind: string, levelId: string, version: number | null, levelHash: string | null): Promise<TimeBoard> {
    const db = ctx.env.DB;
    if (kind === "community") {
        if (!ID_RE.test(levelId)) throw Errors.notFound("LEVEL_NOT_FOUND", "Niveau introuvable.");
        const l = await db
            .prepare("SELECT id, title, extreme, current_version, status FROM community_levels WHERE id = ?1")
            .bind(levelId)
            .first<{ id: string; title: string; extreme: number; current_version: number; status: string }>();
        if (!l || l.status !== "published") throw Errors.notFound("LEVEL_NOT_FOUND", "Niveau introuvable.");
        if (l.extreme) throw Errors.conflict("EXTREME_LEVEL", "Un niveau EXTRÊME se classe à la progression (course à la vérification), pas au temps.");
        const v = version ?? l.current_version;
        const row = await db
            .prepare("SELECT * FROM community_level_versions WHERE level_id = ?1 AND version = ?2 AND status <> 'uploading'")
            .bind(l.id, v)
            .first<Record<string, unknown>>();
        if (!row) throw Errors.notFound("COMMUNITY_VERSION_NOT_FOUND", "Version introuvable.");
        const key = `c:${l.id}:${v}`;
        return {
            key,
            keys: [key],
            kind: "community",
            levelId: l.id,
            version: v,
            hash: String(row.level_hash),
            title: l.title,
            level: pseudoVersionOf(row),
            retired: false,
            rankingEnabled: true,
        };
    }
    if (kind === "official") {
        if (!LEVEL_ID_RE.test(levelId)) throw Errors.notFound("LEVEL_NOT_FOUND", "Niveau introuvable.");
        if (levelHash !== null && !HASH_RE.test(levelHash)) throw Errors.validation([{ field: "level_hash", message: "64 caractères hexadécimaux" }]);
        const lvl = await db.prepare("SELECT name, ranking_enabled FROM levels WHERE id = ?1").bind(levelId).first<{ name: string; ranking_enabled: number }>();
        if (!lvl) throw Errors.notFound("LEVEL_NOT_FOUND", "Niveau introuvable.");
        const row = await db
            .prepare(
                levelHash
                    ? "SELECT * FROM level_versions WHERE level_id = ?1 AND content_hash = ?2"
                    : "SELECT * FROM level_versions WHERE level_id = ?1 AND compatibility_status = 'active' ORDER BY version DESC LIMIT 1",
            )
            .bind(levelId, ...(levelHash ? [levelHash] : []))
            .first<LevelVersionRow & { race: string | null }>();
        if (!row) throw Errors.notFound("LEVEL_VERSION_NOT_FOUND", "Version du niveau introuvable.");
        if (row.race) throw Errors.conflict("EXTREME_LEVEL", "Un niveau EXTRÊME se classe à la progression (course à la vérification), pas au temps.");
        return {
            key: `o:${levelId}:${row.content_hash}`,
            keys: await officialKeys(ctx, levelId, row.content_hash),
            kind: "official",
            levelId,
            version: row.version,
            hash: row.content_hash,
            title: lvl.name,
            level: row,
            retired: row.compatibility_status !== "active",
            rankingEnabled: lvl.ranking_enabled === 1,
        };
    }
    throw Errors.validation([{ field: "kind", message: "official ou community" }]);
}

export interface TimeAnalysis {
    reasons: string[];
    revives: number;
    deaths: number;
    incomplete: boolean;
}

/**
 * Checks a team's replay (format 5) for a time board, as a solo record's (consistency and plausibility, no
 * re-simulation): the team and its rules, the level's version, the attempt, the time (the replay's
 * duration; never under the level's minimum, never over its limit), the end of the level reached (player
 * 1's Finish, a player in the exit), every player's trajectory (from the start, inside the level, no
 * impossible move but at a death, a respawn, a revival, a return to the team or from standby, a
 * teleport) and every player's inputs for every step.
 */
export function analyzeTeamTime(rep: Replay, attemptId: string, timeMs: number, size: number, level: LevelVersionRow): TimeAnalysis {
    const reasons: string[] = [];
    const team = rep.team;
    if (!team) reasons.push("replay d'équipe attendu (format 5)");
    else {
        if (team.size !== size) reasons.push("taille d'équipe différente du replay");
        if (team.coopVersion !== COOP_SIMULATION_VERSION) reasons.push("version des règles de coopération différente");
    }
    if (!rep.inputs) reasons.push("entrées des joueurs absentes du replay");
    if (rep.levelHash !== level.content_hash) reasons.push("version de niveau différente");
    if (rep.attemptId !== attemptId) reasons.push("tentative différente");
    if (rep.challengeRules !== null) reasons.push("partie de défi : elle ne compte que pour son défi");
    if (Math.abs(rep.durationMs - timeMs) > 500) reasons.push("durée du replay différente du temps soumis");
    if (level.min_time_ms > 0 && timeMs < level.min_time_ms) reasons.push("temps impossible (sous le minimum du niveau)");
    if (level.time_limit_ms > 0 && timeMs > level.time_limit_ms) reasons.push("temps au-delà de la limite du niveau");
    const expectedFrames = (rep.durationMs * rep.sampleHz) / 1000;
    if (Math.abs(rep.frames.length - expectedFrames) > rep.sampleHz * 1.5) reasons.push("nombre d'images incohérent avec la durée");
    if (rep.inputs) {
        const stepsMs = (rep.inputs.ticks * 1000) / rep.inputs.tickHz;
        if (stepsMs + 500 < rep.durationMs) reasons.push("entrées enregistrées plus courtes que la partie");
    }
    const players = team ? team.players : [{ frames: rep.frames, events: rep.events, runs: new Uint8Array() }];
    let revives = 0;
    let deaths = 0;
    let finishFrame = -1;
    const step = (level.max_speed_px_s / rep.sampleHz) * 1.25 + 4;
    players.forEach((p, i) => {
        const who = `joueur ${i + 1}`;
        let last = 0;
        const jumps = new Set<number>();
        for (const e of p.events) {
            if (e.frame < last || e.frame >= p.frames.length) {
                reasons.push(`événements incohérents (${who})`);
                break;
            }
            last = e.frame;
            if (e.type === EventType.Death) {
                ++deaths;
                jumps.add(e.frame);
            } else if (e.type === Revive) {
                ++revives;
                jumps.add(e.frame);
            } else if (e.type === EventType.Respawn || e.type === Regroup || e.type === Standby || e.type === Return || e.type === EventType.Teleport)
                jumps.add(e.frame);
            if (i === 0 && e.type === EventType.Finish) finishFrame = e.frame;
        }
        const first = p.frames[0];
        if (first && Math.hypot(first.x - level.spawn_x, first.y - level.spawn_y) > 96 + 3 * 18) reasons.push(`départ éloigné du point de départ (${who})`);
        let tooFast = 0;
        for (let k = 0; k < p.frames.length; ++k) {
            const f = p.frames[k]!;
            if (!Number.isFinite(f.x) || !Number.isFinite(f.y) || f.x < -512 || f.y < -1024 || f.x > level.bounds_w + 512 || f.y > level.bounds_h + 1024) {
                reasons.push(`position hors du niveau (${who})`);
                break;
            }
            if (k > 0 && !(jumps.has(k) || jumps.has(k - 1) || jumps.has(k + 1))) {
                const q = p.frames[k - 1]!;
                if (Math.hypot(f.x - q.x, f.y - q.y) > step + 200) ++tooFast;
            }
        }
        if (tooFast > 2) reasons.push(`déplacements impossibles (${who})`);
    });
    if (team && revives !== team.revives) reasons.push("réanimations incohérentes");
    // The level finished: player 1's Finish near the end, and a player in its exit.
    const m = 160;
    const inExit = (f: { x: number; y: number } | undefined) =>
        !!f && f.x >= level.exit_x - m && f.x <= level.exit_x + level.exit_w + m && f.y >= level.exit_y - m && f.y <= level.exit_y + level.exit_h + m;
    if (finishFrame < 0 || finishFrame < rep.frames.length - rep.sampleHz || !players.some((p) => inExit(p.frames[p.frames.length - 1])))
        reasons.push("fin du niveau absente du replay");
    return { reasons: [...new Set(reasons)], revives, deaths, incomplete: team?.incomplete ?? false };
}

/**
 * POST /coop/times {kind, level_id, level_hash | version, attempt_id, time_ms, mode, players} : a team that
 * finished a level that is not EXTRÊME declares its time (its replay follows, PUT /coop/times/{id}/replay).
 * The players by seat, 2 or 3, me among them; online, exactly those the relay noted.
 */
export async function submitTime(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.raceSubmit, "player:" + me);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["kind", "level_id", "version", "level_hash", "attempt_id", "time_ms", "mode", "players"]);
    const kind = v.oneOf("kind", ["community", "official"] as const)!;
    const levelId = v.str("level_id", { min: 1, max: 64 })!;
    const version = v.int("version", { min: 1, max: 100000, optional: true }) ?? null;
    const levelHash = v.str("level_hash", { min: 64, max: 64, pattern: HASH_RE, optional: kind === "community" }) ?? null;
    const attemptId = v.str("attempt_id", { min: 36, max: 36, pattern: ID_RE })!;
    const timeMs = v.int("time_ms", { min: 1000, max: 7200 * 1000 })!;
    const mode = v.oneOf("mode", ["online", "lan", "same_pc"] as const)!;
    const players = body.players;
    if (!Array.isArray(players) || players.length < 2 || players.length > 3 || !players.every((p) => typeof p === "string" && ID_RE.test(p)) ||
        new Set(players).size !== players.length)
        v.fail("players", "2 ou 3 joueurs distincts");
    if (kind === "community" && version === null) v.fail("version", "version attendue");
    v.done();
    const ids = players as string[];
    if (!ids.includes(me)) throw Errors.forbidden("NOT_IN_TEAM", "Vous n'êtes pas dans cette équipe.");
    const db = ctx.env.DB;
    const found = await db
        .prepare(`SELECT COUNT(*) AS n FROM players WHERE id IN (SELECT value FROM json_each(?1)) AND account_status = 'active'`)
        .bind(JSON.stringify(ids))
        .first<{ n: number }>();
    if ((found?.n ?? 0) !== ids.length) throw Errors.validation([{ field: "players", message: "joueur inconnu" }]);
    const board = await loadTimeBoard(ctx, kind, levelId, version, levelHash);
    if (!board.rankingEnabled) throw Errors.forbidden("RANKING_DISABLED", "Le classement de ce niveau est désactivé.");
    if (board.retired) throw Errors.conflict("LEVEL_VERSION_RETIRED", "Cette version du niveau n'est plus classée : mettez le jeu à jour.");
    if (mode === "online") {
        // Online, the relay noted who played: exactly these players, in this order, on this level.
        const s = await db.prepare("SELECT players, level_hash FROM coop_sessions WHERE attempt_id = ?1").bind(attemptId).first<{ players: string; level_hash: string }>();
        if (!s || s.players !== JSON.stringify(ids)) throw Errors.conflict("SESSION_MISMATCH", "Cette partie en ligne n'a pas été jouée par cette équipe.");
        if (s.level_hash !== board.hash) throw Errors.conflict("SESSION_MISMATCH", "Cette partie en ligne n'a pas été jouée sur ce niveau.");
    }
    const id = crypto.randomUUID();
    const now = nowIso();
    try {
        await db.batch([
            db
                .prepare(
                    `INSERT INTO coop_time_runs (id, board, size, team_key, attempt_id, submitter_id, mode, time_ms, created_at)
                     VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)`,
                )
                .bind(id, board.key, ids.length, [...ids].sort().join("+"), attemptId, me, mode, timeMs, now),
            ...ids.map((p, seat) => db.prepare("INSERT INTO coop_time_members (run_id, seat, player_id) VALUES (?1, ?2, ?3)").bind(id, seat, p)),
            db.prepare("INSERT OR IGNORE INTO coop_confirms (attempt_id, player_id, created_at) VALUES (?1, ?2, ?3)").bind(attemptId, me, now),
        ]);
    } catch (e) {
        if (String(e).includes("UNIQUE")) throw Errors.conflict("RUN_EXISTS", "Cette tentative a déjà été envoyée.");
        throw e;
    }
    return json(ctx, { run: { id, status: "PENDING" }, upload: `/api/v1/coop/times/${id}/replay` }, { status: 201 });
}

/** The verified best of every team (all its players confirmed) of a board, by time. */
async function timeRanking(ctx: Ctx, keys: string[], size: number) {
    const rows = await ctx.env.DB.prepare(
        `WITH ok AS (
           SELECT r.* FROM coop_time_runs r
           WHERE r.board ${IN_KEYS(1)} AND r.size = ?2 AND r.status = 'VERIFIED'
             AND NOT EXISTS (SELECT 1 FROM coop_time_members m WHERE m.run_id = r.id
                             AND NOT EXISTS (SELECT 1 FROM coop_confirms c WHERE c.attempt_id = r.attempt_id AND c.player_id = m.player_id))
             AND NOT EXISTS (SELECT 1 FROM coop_time_members m JOIN players p ON p.id = m.player_id WHERE m.run_id = r.id AND p.account_status <> 'active')),
         best AS (SELECT ok.*, ROW_NUMBER() OVER (PARTITION BY team_key ORDER BY time_ms ASC, verified_at ASC, id ASC) AS n FROM ok)
         SELECT id, team_key, time_ms, revives, deaths, incomplete, verified_at, replay_key IS NOT NULL AS has_replay
         FROM best WHERE n = 1 ORDER BY time_ms ASC, verified_at ASC, id ASC LIMIT ${MAX_TEAMS}`,
    )
        .bind(JSON.stringify(keys), size)
        .all<{ id: string; team_key: string; time_ms: number; revives: number; deaths: number; incomplete: number; verified_at: string; has_replay: number }>();
    const ids = rows.results.map((r) => r.id);
    const members = ids.length
        ? await ctx.env.DB.prepare(
              `SELECT m.run_id, m.seat, p.id, p.username, p.avatar FROM coop_time_members m JOIN players p ON p.id = m.player_id
               WHERE m.run_id IN (SELECT value FROM json_each(?1)) ORDER BY m.run_id, m.seat`,
          )
              .bind(JSON.stringify(ids))
              .all<{ run_id: string; seat: number; id: string; username: string; avatar: string }>()
        : { results: [] };
    return rows.results.map((r) => ({ ...r, players: members.results.filter((m) => m.run_id === r.id).map((m) => ({ id: m.id, username: m.username, avatar: m.avatar })) }));
}

/** PUT /coop/times/{runId}/replay : the team replay; the server checks it (analyzeTeamTime) and decides. */
export async function uploadTimeReplay(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.raceSubmit, "player:" + me);
    const runId = ctx.params.runId ?? "";
    const db = ctx.env.DB;
    const run = ID_RE.test(runId)
        ? await db.prepare("SELECT * FROM coop_time_runs WHERE id = ?1").bind(runId).first<{
              id: string;
              board: string;
              size: number;
              team_key: string;
              attempt_id: string;
              submitter_id: string;
              mode: string;
              time_ms: number;
              replay_key: string | null;
              status: string;
          }>()
        : null;
    if (!run || run.submitter_id !== me) throw Errors.notFound("RUN_NOT_FOUND", "Tentative introuvable.");
    if (run.replay_key || run.status !== "PENDING") throw Errors.conflict("REPLAY_EXISTS", "Le replay de cette tentative a déjà été envoyé.");
    const type = (ctx.request.headers.get("content-type") ?? "").toLowerCase();
    if (!type.startsWith("application/octet-stream")) throw new ApiError(415, "UNSUPPORTED_MEDIA_TYPE", "Le replay doit être envoyé en application/octet-stream.");
    const data = await readLimited(ctx.request, MAX_REPLAY_UPLOAD);
    let rep: Replay;
    try {
        rep = parseReplay(await inflateContainer(data));
    } catch (e) {
        if (e instanceof ReplayError) throw new ApiError(422, "REPLAY_MALFORMED", `Replay illisible : ${e.message}.`);
        throw e;
    }
    const [kind, levelId, rest] = run.board.split(":") as [string, string, string];
    const board = await loadTimeBoard(ctx, kind === "c" ? "community" : "official", levelId, kind === "c" ? Number(rest) : null, kind === "o" ? rest : null);
    const a = analyzeTeamTime(rep, run.attempt_id, run.time_ms, run.size, board.level);
    if (run.mode === "online") {
        // The inputs must be those the relay gave, for exactly as many steps.
        const s = await db.prepare("SELECT ticks, inputs_hash FROM coop_sessions WHERE attempt_id = ?1").bind(run.attempt_id).first<{ ticks: number | null; inputs_hash: string | null }>();
        const hash = await teamInputsHash(rep);
        if (!s || s.ticks === null || s.ticks !== rep.inputs?.ticks || s.inputs_hash !== hash) a.reasons.push("entrées différentes de celles relayées en ligne");
    }
    const ok = a.reasons.length === 0;
    const now = nowIso();
    let key: string | null = null;
    if (ok) {
        key = `coop-times/${run.board.replace(/:/g, "_")}/${run.id}.cprz`;
        await ctx.env.STORAGE.put(key, data, { httpMetadata: { contentType: "application/octet-stream" } });
    }
    await db
        .prepare(
            `UPDATE coop_time_runs SET replay_key = ?2, status = ?3, revives = ?4, deaths = ?5, incomplete = ?6, reasons = ?7, verified_at = ?8
             WHERE id = ?1 AND status = 'PENDING'`,
        )
        .bind(run.id, key, ok ? "VERIFIED" : "REJECTED", a.revives, a.deaths, a.incomplete ? 1 : 0, ok ? null : JSON.stringify(a.reasons.slice(0, 8)), ok ? now : null)
        .run();
    // Its place once every player confirmed it (else null: the board shows it once they did).
    let rank: number | null = null;
    if (ok) {
        const ranking = await timeRanking(ctx, board.keys, run.size);
        const at = ranking.findIndex((r) => r.team_key === run.team_key && r.id === run.id);
        rank = at >= 0 ? at + 1 : null;
    }
    return json(ctx, { run: { id: run.id, status: ok ? "VERIFIED" : "REJECTED", time_ms: run.time_ms, rank, reasons: ok ? [] : a.reasons.slice(0, 8) } });
}

/**
 * GET /coop/times/board?kind=official|community&level_id=&level_hash=|version=&size=2|3 : the Duo or Trio
 * time board of a level that is not EXTRÊME (its current version by default): the best time of each team
 * whose players all confirmed it, then (signed in) my own team's best place and my attempts still waiting.
 */
export async function getTimeBoard(ctx: Ctx): Promise<Response> {
    const viewer = await optionalAuth(ctx);
    const me = viewer?.player.id ?? "";
    const q = ctx.url.searchParams;
    const size = Number(q.get("size") ?? "2");
    if (size !== 2 && size !== 3) throw Errors.validation([{ field: "size", message: "2 (Duo) ou 3 (Trio)" }]);
    const ver = q.get("version");
    const version = ver !== null ? Number(ver) : null;
    if (version !== null && (!Number.isSafeInteger(version) || version < 1)) throw Errors.validation([{ field: "version", message: "entier attendu" }]);
    const board = await loadTimeBoard(ctx, q.get("kind") ?? "", q.get("level_id") ?? "", version, q.get("level_hash"));
    const rows = await timeRanking(ctx, board.keys, size);
    const pending = me
        ? await ctx.env.DB.prepare(
              `SELECT COUNT(*) AS n FROM coop_time_runs r JOIN coop_time_members m ON m.run_id = r.id
               WHERE r.board ${IN_KEYS(1)} AND r.size = ?2 AND m.player_id = ?3
                 AND (r.status = 'PENDING' OR (r.status = 'VERIFIED' AND EXISTS (SELECT 1 FROM coop_time_members x WHERE x.run_id = r.id
                      AND NOT EXISTS (SELECT 1 FROM coop_confirms c WHERE c.attempt_id = r.attempt_id AND c.player_id = x.player_id))))`,
          )
              .bind(JSON.stringify(board.keys), size, me)
              .first<{ n: number }>()
        : null;
    const ranking = rows.map((r, i) => ({
        rank: i + 1,
        run_id: r.id,
        players: r.players,
        time_ms: r.time_ms,
        revives: r.revives ?? 0,
        incomplete: r.incomplete === 1,
        at: r.verified_at,
        has_replay: r.has_replay === 1,
        me: r.players.some((p) => p.id === me),
    }));
    const mine = ranking.find((r) => r.me) ?? null;
    return json(ctx, {
        board: { kind: board.kind, level_id: board.levelId, version: board.version, level_hash: board.hash, title: board.title, size, retired: board.retired },
        ranking,
        me: mine ? { rank: mine.rank, time_ms: mine.time_ms } : null,
        my_pending: pending?.n ?? 0,
    });
}

/** GET /coop/times/{runId}/replay : the replay of a verified team time (its players: theirs, whatever its status). */
export async function downloadTimeReplay(ctx: Ctx): Promise<Response> {
    const viewer = await optionalAuth(ctx);
    const id = ctx.params.runId ?? "";
    if (!ID_RE.test(id)) throw Errors.notFound("RUN_NOT_FOUND", "Tentative introuvable.");
    const r = await ctx.env.DB.prepare("SELECT status, replay_key FROM coop_time_runs WHERE id = ?1").bind(id).first<{ status: string; replay_key: string | null }>();
    const member = viewer
        ? await ctx.env.DB.prepare("SELECT 1 AS x FROM coop_time_members WHERE run_id = ?1 AND player_id = ?2").bind(id, viewer.player.id).first()
        : null;
    if (!r || (r.status !== "VERIFIED" && !member)) throw Errors.notFound("RUN_NOT_FOUND", "Tentative introuvable.");
    if (!r.replay_key) throw Errors.notFound("REPLAY_NOT_FOUND", "Aucun replay pour cette tentative.");
    const obj = await ctx.env.STORAGE.get(r.replay_key);
    if (!obj) throw Errors.notFound("REPLAY_NOT_FOUND", "Fichier de replay absent.");
    return new Response(obj.body, {
        headers: { "content-type": "application/octet-stream", "content-length": String(obj.size), "cache-control": "private, max-age=3600", "x-content-type-options": "nosniff" },
    });
}
