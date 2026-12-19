// Site communautaire (2.175, docs/online/SITE.md « Site communautaire »): the public site served at /site/communaute.html,
// for every player, with the game's own account.
//
// Login: the username and password of the game (POST /web/login, the same checks and locks as the game's login, but no
// computer is bound: a browser is not a computer), or « Ouvrir mon compte sur le site » in the game (POST /web/link with
// the game's session → `<origin>/site/communaute.html#web=<token>`, 5 minutes, once; the page posts the token to
// POST /web/session). Either opens a session of 30 days: the cookie cosmic_web (HttpOnly, Secure, SameSite=Strict,
// Path=/api/v1), only its SHA-256 stored (web_sessions). That cookie only opens the routes listed in auth.ts WEB_ROUTES
// (reading, rating, commenting, favourites, the forum, the « À jouer » queue, the level's sheet, the privacy settings),
// each change with the CSRF header and origin; the rest of the API (password, data, computer, administration) needs
// the game's session. Nothing here stores an IP or a location; the Journal keeps its usual salted hash (auth.audit).
//
// The « À jouer » queue (web_queue): « Envoyer au jeu » on the site; the game of the same account sees the count in
// GET /social/unread (siteQueue), downloads each level by the usual route at a safe moment, then marks it delivered.

import { audit, checkPassword, checkWebCsrf, credentialsOf, requireAuth, optionalAuth, webCookie, webCookieOf } from "./auth";
import { randomToken, sha256Hex } from "./crypto";
import { ApiError, Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { playerSummary, privateProfile, type PlayerRow } from "./model";
import { RULES, rateLimit } from "./ratelimit";
import { Validator, normalizeUsername } from "./validate";

export const WEB_SESSION_SECONDS = 30 * 86400;
export const WEB_LINK_SECONDS = 300;
export const QUEUE_MAX = 50;
/** The game is « connecté » while one of its sessions was used this recently (it calls the server every 30 s). */
const GAME_ONLINE_MS = 10 * 60 * 1000;
const TOKEN_RE = /^[A-Za-z0-9_-]{43}$/;
const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

async function openSession(ctx: Ctx, player: PlayerRow, how: string): Promise<Response> {
    const token = randomToken();
    const now = nowIso();
    const db = ctx.env.DB;
    await db.batch([
        db.prepare("DELETE FROM web_sessions WHERE player_id = ?1 AND expires_at <= ?2").bind(player.id, now),
        db
            .prepare("INSERT INTO web_sessions (token_hash, player_id, created_at, expires_at, last_used_at, client_info) VALUES (?1, ?2, ?3, ?4, ?3, ?5)")
            .bind(await sha256Hex(token), player.id, now, new Date(Date.now() + WEB_SESSION_SECONDS * 1000).toISOString(),
                (ctx.request.headers.get("user-agent") ?? "").slice(0, 120)),
    ]);
    await audit(ctx, player.id, "web_login", { how });
    return json(ctx, await meOf(ctx, player), { headers: { "set-cookie": webCookie(token, WEB_SESSION_SECONDS) } });
}

/** POST /web/login {username, password}: the game's account and password (its locks), no computer bound. */
export async function login(ctx: Ctx): Promise<Response> {
    checkWebCsrf(ctx);
    await rateLimit(ctx, RULES.loginIp, ctx.ip);
    const v = new Validator(await readJsonObject(ctx, 2048), ["username", "password"]);
    const username = v.str("username", { min: 1, max: 32, trim: true });
    const password = v.str("password", { min: 1, max: 128 });
    v.done();
    const norm = normalizeUsername(username!);
    await rateLimit(ctx, RULES.loginUser, "user:" + norm);
    const row = await credentialsOf(ctx, norm);
    const checked = await checkPassword(ctx, row, password!);
    const invalid = new ApiError(401, "INVALID_CREDENTIALS", "Pseudonyme ou mot de passe incorrect.");
    if (checked === "unknown" || !row) {
        await audit(ctx, null, "web_login_failed_unknown_user");
        throw invalid;
    }
    if (checked === "locked")
        throw new ApiError(423, "ACCOUNT_LOCKED", "Trop d'échecs de connexion : compte temporairement verrouillé.", { locked_until: row.locked_until });
    if (checked !== "ok") {
        await audit(ctx, row.id, "web_login_failed");
        throw invalid;
    }
    if (row.closed_at) throw Errors.forbidden("ACCOUNT_CLOSED", "Ce compte a été migré vers un autre compte : il est fermé.");
    if (row.account_status !== "active") throw Errors.forbidden("ACCOUNT_SUSPENDED", "Ce compte est suspendu.");
    await ctx.env.DB.prepare("UPDATE player_credentials SET failed_attempts = 0, locked_until = NULL WHERE player_id = ?1").bind(row.id).run();
    const player = await ctx.env.DB.prepare("SELECT * FROM players WHERE id = ?1").bind(row.id).first<PlayerRow>();
    return openSession(ctx, player!, "password");
}

/** POST /web/link {} (the game's session): « Ouvrir mon compte sur le site » → {url, expiresInSec}, once, 5 minutes. */
export async function createLink(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    if (auth.web) throw Errors.forbidden("GAME_SESSION_REQUIRED", "Ce lien s'ouvre depuis le jeu.");
    await rateLimit(ctx, RULES.webLink, "player:" + auth.player.id);
    const token = randomToken();
    const now = Date.now();
    const db = ctx.env.DB;
    await db.batch([
        db.prepare("DELETE FROM web_login_links WHERE player_id = ?1 AND (used_at IS NOT NULL OR expires_at <= ?2)").bind(auth.player.id, new Date(now).toISOString()),
        db
            .prepare("INSERT INTO web_login_links (token_hash, player_id, created_at, expires_at) VALUES (?1, ?2, ?3, ?4)")
            .bind(await sha256Hex(token), auth.player.id, new Date(now).toISOString(), new Date(now + WEB_LINK_SECONDS * 1000).toISOString()),
    ]);
    return json(ctx, { url: `${ctx.url.origin}/site/communaute.html#web=${token}`, expiresInSec: WEB_LINK_SECONDS });
}

/** POST /web/session {token}: the game's link, known, unused, not expired; used once and for all. */
export async function createSession(ctx: Ctx): Promise<Response> {
    checkWebCsrf(ctx);
    await rateLimit(ctx, RULES.webSession, "ip:" + ctx.ip);
    const v = new Validator(await readJsonObject(ctx, 1024), ["token"]);
    const token = v.str("token", { min: 1, max: 100 });
    v.done();
    const refused = (code: string, message: string) => new ApiError(401, code, message);
    if (!token || !TOKEN_RE.test(token)) throw refused("LINK_INVALID", "Ce lien n'est pas valable : ouvrez-en un nouveau depuis le jeu.");
    const hash = await sha256Hex(token);
    const db = ctx.env.DB;
    const link = await db.prepare("SELECT player_id, expires_at, used_at FROM web_login_links WHERE token_hash = ?1").bind(hash).first<{
        player_id: string;
        expires_at: string;
        used_at: string | null;
    }>();
    if (!link) throw refused("LINK_INVALID", "Ce lien n'est pas valable : ouvrez-en un nouveau depuis le jeu.");
    const now = nowIso();
    if (link.used_at) throw refused("LINK_USED", "Ce lien a déjà servi : ouvrez-en un nouveau depuis le jeu.");
    if (link.expires_at <= now) throw refused("LINK_EXPIRED", "Ce lien a expiré (5 minutes) : ouvrez-en un nouveau depuis le jeu.");
    const mark = await db.prepare("UPDATE web_login_links SET used_at = ?2 WHERE token_hash = ?1 AND used_at IS NULL").bind(hash, now).run();
    if (!mark.meta.changes) throw refused("LINK_USED", "Ce lien a déjà servi : ouvrez-en un nouveau depuis le jeu.");
    const player = await db.prepare("SELECT * FROM players WHERE id = ?1").bind(link.player_id).first<PlayerRow>();
    if (!player || player.account_status !== "active" || player.closed_at) throw Errors.forbidden("ACCOUNT_SUSPENDED", "Ce compte est suspendu.");
    return openSession(ctx, player, "game_link");
}

/** POST /web/logout: ends this browser's session and clears the cookie. */
export async function logout(ctx: Ctx): Promise<Response> {
    checkWebCsrf(ctx);
    const token = webCookieOf(ctx);
    let ended = false;
    if (token && TOKEN_RE.test(token)) ended = (await ctx.env.DB.prepare("DELETE FROM web_sessions WHERE token_hash = ?1").bind(await sha256Hex(token)).run()).meta.changes > 0;
    return json(ctx, { logged_out: ended }, { headers: { "set-cookie": webCookie("", 0) } });
}

async function meOf(ctx: Ctx, player: PlayerRow) {
    const since = new Date(Date.now() - GAME_ONLINE_MS).toISOString();
    const [game, queue] = await ctx.env.DB.batch([
        ctx.env.DB.prepare("SELECT 1 AS x FROM player_sessions WHERE player_id = ?1 AND revoked_at IS NULL AND last_used_at > ?2 LIMIT 1").bind(player.id, since),
        ctx.env.DB.prepare("SELECT COUNT(*) AS n FROM web_queue WHERE player_id = ?1 AND delivered_at IS NULL").bind(player.id),
    ]);
    return {
        player: { ...privateProfile(player), role: player.role ?? "player" },
        game_online: (game!.results as unknown[]).length > 0,
        queue_waiting: (queue!.results[0] as { n: number } | undefined)?.n ?? 0,
    };
}

/** GET /web/me: the account of this browser ({player: null} without a session), its game connected or not. */
export async function me(ctx: Ctx): Promise<Response> {
    const auth = await optionalAuth(ctx);
    if (!auth) return json(ctx, { player: null });
    return json(ctx, await meOf(ctx, auth.player));
}

/** GET /web/stats: the home page's counters (public, one minute in caches). */
export async function stats(ctx: Ctx): Promise<Response> {
    const db = ctx.env.DB;
    const since = new Date(Date.now() - GAME_ONLINE_MS).toISOString();
    const rows = await db.batch([
        db.prepare("SELECT COUNT(*) AS n FROM community_levels WHERE status = 'published'"),
        db.prepare("SELECT COUNT(*) AS n FROM players WHERE account_status = 'active' AND closed_at IS NULL"),
        db.prepare("SELECT (SELECT COUNT(*) FROM records WHERE verification_status = 'VERIFIED') + (SELECT COUNT(*) FROM community_records WHERE status = 'REPLAY_OK') AS n"),
        db.prepare(
            "SELECT (SELECT COUNT(*) FROM community_comments WHERE deleted_at IS NULL AND hidden = 0) + (SELECT COUNT(*) FROM campaign_comments WHERE deleted_at IS NULL AND hidden = 0) + (SELECT COUNT(*) FROM forum_posts WHERE deleted_at IS NULL AND hidden = 0) AS n",
        ),
        db.prepare("SELECT COUNT(DISTINCT player_id) AS n FROM player_sessions WHERE revoked_at IS NULL AND last_used_at > ?1").bind(since),
    ]);
    const n = (i: number) => (rows[i]!.results[0] as { n: number } | undefined)?.n ?? 0;
    return json(
        ctx,
        { levels: n(0), players: n(1), verified_times: n(2), comments: n(3), playing_now: n(4) },
        { headers: { "cache-control": "public, max-age=60" } },
    );
}

/**
 * GET /web/activity: « En direct », the last public events: versions of community levels published, comments on
 * them, new topics of the forum. Only what anyone sees anyway (published levels, visible comments, open topics).
 */
export async function activity(ctx: Ctx): Promise<Response> {
    const db = ctx.env.DB;
    const [pub, com, top] = await db.batch([
        db.prepare(
            `SELECT 'publish' AS kind, l.id AS level_id, l.title, v.version, p.username, v.published_at AS at FROM community_level_versions v
             JOIN community_levels l ON l.id = v.level_id JOIN players p ON p.id = l.author_id
             WHERE l.status = 'published' AND v.published_at IS NOT NULL ORDER BY v.published_at DESC LIMIT 8`,
        ),
        db.prepare(
            `SELECT 'comment' AS kind, l.id AS level_id, l.title, p.username, c.created_at AS at FROM community_comments c
             JOIN community_levels l ON l.id = c.level_id JOIN players p ON p.id = c.author_id
             WHERE l.status = 'published' AND c.deleted_at IS NULL AND c.hidden = 0 ORDER BY c.created_at DESC LIMIT 8`,
        ),
        db.prepare(
            `SELECT 'topic' AS kind, t.id AS topic_id, t.title, p.username, t.created_at AS at FROM forum_topics t JOIN players p ON p.id = t.author_id
             WHERE t.status = 'open' ORDER BY t.created_at DESC LIMIT 8`,
        ),
    ]);
    const all = [...pub!.results, ...com!.results, ...top!.results] as { at: string }[];
    all.sort((a, b) => (a.at < b.at ? 1 : a.at > b.at ? -1 : 0));
    return json(ctx, { events: all.slice(0, 12) }, { headers: { "cache-control": "public, max-age=30" } });
}

// ------------------------------------------------------------------ the « À jouer » queue

/** GET /web/queue[?pending=1]: the levels sent from the site, newest first (the game asks the waiting ones). */
export async function listQueue(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const pending = ctx.url.searchParams.get("pending") === "1";
    const rows = await ctx.env.DB.prepare(
        `SELECT q.level_id, q.created_at, q.delivered_at, l.title, l.planet, l.current_version, l.status, l.extreme,
                p.id AS author_id, p.username, p.avatar, p.avatar_custom_key, p.country_code, p.location_visibility
         FROM web_queue q JOIN community_levels l ON l.id = q.level_id JOIN players p ON p.id = l.author_id
         WHERE q.player_id = ?1 AND (?2 = 0 OR (q.delivered_at IS NULL AND l.status = 'published')) ORDER BY q.created_at DESC LIMIT 100`,
    )
        .bind(auth.player.id, pending ? 1 : 0)
        .all<Record<string, unknown> & PlayerRow>();
    return json(ctx, {
        queue: rows.results.map((r) => ({
            level_id: r.level_id,
            title: r.title,
            planet: r.planet,
            version: r.current_version,
            extreme: r.extreme === 1,
            available: r.status === "published",
            author: playerSummary({ ...r, id: r.author_id as string }),
            thumbnail_url: `/api/v1/community/levels/${r.level_id}/thumbnail`,
            sent_at: r.created_at,
            delivered_at: r.delivered_at,
        })),
    });
}

function levelParam(ctx: Ctx, raw: unknown): string {
    if (typeof raw !== "string" || !ID_RE.test(raw)) throw Errors.validation([{ field: "level_id", message: "identifiant de niveau attendu" }]);
    return raw;
}

/** POST /web/queue {level_id}: « Envoyer au jeu » (a published level; sent again: downloaded again). */
export async function addToQueue(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.webQueue, "player:" + me);
    const body = await readJsonObject(ctx, 1024);
    new Validator(body, ["level_id"]).done();
    const id = levelParam(ctx, body.level_id);
    const l = await ctx.env.DB.prepare("SELECT status FROM community_levels WHERE id = ?1").bind(id).first<{ status: string }>();
    if (!l || l.status !== "published") throw Errors.notFound("COMMUNITY_LEVEL_NOT_FOUND", "Niveau introuvable.");
    const waiting = await ctx.env.DB.prepare("SELECT COUNT(*) AS n FROM web_queue WHERE player_id = ?1 AND delivered_at IS NULL AND level_id <> ?2")
        .bind(me, id)
        .first<{ n: number }>();
    if ((waiting?.n ?? 0) >= QUEUE_MAX) throw Errors.conflict("QUEUE_FULL", `Au plus ${QUEUE_MAX} niveaux en attente du jeu.`);
    await ctx.env.DB.prepare(
        `INSERT INTO web_queue (player_id, level_id, created_at) VALUES (?1, ?2, ?3)
         ON CONFLICT (player_id, level_id) DO UPDATE SET created_at = excluded.created_at, delivered_at = NULL`,
    )
        .bind(me, id, nowIso())
        .run();
    return json(ctx, { queued: true }, { status: 201 });
}

/** DELETE /web/queue/{levelId}: taken out of the queue (a level already in the game stays there). */
export async function removeFromQueue(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const id = levelParam(ctx, ctx.params.levelId);
    const r = await ctx.env.DB.prepare("DELETE FROM web_queue WHERE player_id = ?1 AND level_id = ?2").bind(auth.player.id, id).run();
    return json(ctx, { removed: r.meta.changes > 0 });
}

/** POST /web/queue/{levelId}/delivered (the game's session): the level is installed in the game. */
export async function delivered(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const id = levelParam(ctx, ctx.params.levelId);
    const r = await ctx.env.DB.prepare("UPDATE web_queue SET delivered_at = ?3 WHERE player_id = ?1 AND level_id = ?2").bind(auth.player.id, id, nowIso()).run();
    if (!r.meta.changes) throw Errors.notFound("QUEUE_ITEM_NOT_FOUND", "Ce niveau n'est pas dans la file.");
    return json(ctx, { delivered: true });
}

/** The count GET /social/unread gives the game (siteQueue). */
export async function waitingCount(db: D1Database, playerId: string): Promise<number> {
    const r = await db
        .prepare("SELECT COUNT(*) AS n FROM web_queue q JOIN community_levels l ON l.id = q.level_id WHERE q.player_id = ?1 AND q.delivered_at IS NULL AND l.status = 'published'")
        .bind(playerId)
        .first<{ n: number }>();
    return r?.n ?? 0;
}
