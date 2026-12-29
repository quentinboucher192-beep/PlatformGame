// Site de gestion, step 1 (docs/online/SITE.md): the administrators' web site, served by this Worker at
// /site/, in read-only mode (the game's assets, the Journal, the server's state) plus each one's
// favourite assets.
//
// Login: the game (ADMINISTRATION › Assets › « Ouvrir le site de gestion ») asks POST /admin/site/link
// with its session and the admin role; the server answers a link `<origin>/site/#login=<token>` valid
// 5 minutes, once, for that account (only the token's SHA-256 is stored). The site posts the token to
// POST /site/session, which opens a session of 8 hours: the cookie `cosmic_site` (HttpOnly, Secure,
// SameSite=Strict, Path=/api/v1/site), only its SHA-256 stored. Every other route of /site/ checks that
// cookie AND that the account still holds an active admin role, on each request: a role lost ends the
// sessions (404, like the admin routes). Every request that changes something carries `X-Cosmic-Site: 1`
// and the Worker's own Origin (no cross-site request can). Nothing here stores an IP or a location; the
// Journal keeps its usual salted hash (auth.audit).
//
// Step 2 (2.149, assetOverrides.ts): textures replaced online. Step 4 (2.150, docs/online/API_KEYS.md): every asset
// route also takes an API key (`Authorization: Bearer cpk_…`, apiKeys.ts) holding the right it needs (requireAccess:
// read, comment, propose or publish; the CSRF headers belong to the cookie only), with one implementation per
// action; the keys themselves are managed with the cookie only. Comments under an asset (assetComments.ts), the
// sheet for an image AI (assetTemplate.ts) and the download of the command-line tool cosmic-assets.exe.

import { logEntries, playerTotals, requireAdminRole, type Role } from "./adminRoles";
import * as ai from "./aiDraw";
import * as apiKeys from "./apiKeys";
import type { KeyAuth, Right } from "./apiKeys";
import * as comments from "./assetComments";
import * as overrides from "./assetOverrides";
import * as templates from "./assetTemplate";
import { byteHeaders, dispositionOf, loadCurrentPack, packInfo, serveFile, serveThumb, serveZip, currentPackRow, ZIP_MAX_BYTES, ZIP_MAX_FILES, type LoadedPack } from "./assetPack";
import { audit, optionalAuth } from "./auth";
import { backupSummary } from "./backups";
import { randomToken, sha256Hex } from "./crypto";
import { API_VERSION, ApiError, Errors, json, nowIso, readJsonObject, readLimited, type Ctx } from "./http";
import type { PlayerRow } from "./model";
import { summaryOf } from "./moderation";
import * as campaignUnlocks from "./campaignUnlocks";
import * as outremondeComments from "./outremondeComments";
import * as outremondeCreatures from "./outremondeCreatures";
import * as outremondeForces from "./outremondeForces";
import * as outremondeFormes from "./outremondeFormes";
import * as outremondePrices from "./outremondePrices";
import * as outremondeRetouches from "./outremondeRetouches";
import * as liveEvents from "./liveEvents";
import * as editor from "./siteEditor";
import { RULES, memoryLimit, rateLimit } from "./ratelimit";
import { Validator } from "./validate";

export const SITE_COOKIE = "cosmic_site";
export const LINK_TTL_SECONDS = 300;
export const SESSION_TTL_SECONDS = 8 * 3600;
export const FAVORITES_MAX = 1000;
/** randomToken(): 32 random bytes, base64url. */
const TOKEN_RE = /^[A-Za-z0-9_-]{43}$/;
const PATH_MAX = 300;

export interface SiteAuth {
    player: PlayerRow;
    /** The cookie's SHA-256; for an API key, "key:<its id>" (the per-session memory limits). */
    sessionHash: string;
    expiresAt: string;
    /** 2.150: set when the request came with an API key (apiKeys.ts) instead of the cookie. */
    key?: KeyAuth;
}

const notFound = () => new ApiError(404, "NOT_FOUND", "Route inconnue.");

function cookieHeader(value: string, maxAge: number): string {
    return `${SITE_COOKIE}=${value}; HttpOnly; Secure; SameSite=Strict; Path=/api/v1/site; Max-Age=${maxAge}`;
}
const CLEAR_COOKIE = cookieHeader("", 0);

/** A request that changes something must come from the site itself: its header and the Worker's own origin. */
function checkCsrf(ctx: Ctx): void {
    const m = ctx.request.method;
    if (m === "GET" || m === "HEAD") return;
    if (ctx.request.headers.get("x-cosmic-site") !== "1" || ctx.request.headers.get("origin") !== ctx.url.origin)
        throw Errors.forbidden("CSRF_REJECTED", "Requête refusée : elle ne vient pas du site de gestion.");
}

function siteToken(ctx: Ctx): string | null {
    for (const part of (ctx.request.headers.get("cookie") ?? "").split(";")) {
        const eq = part.indexOf("=");
        if (eq > 0 && part.slice(0, eq).trim() === SITE_COOKIE) return part.slice(eq + 1).trim();
    }
    return null;
}

const isActiveAdmin = (p: { role?: string | null; account_status: string }) => p.role === "admin" && p.account_status === "active";

/**
 * The site's session, re-checked on each request: the cookie, its expiry (8 h, never extended), the account
 * still an active administrator. A role lost ends every site session of the account (404, like the admin routes).
 */
export async function requireSite(ctx: Ctx): Promise<SiteAuth> {
    checkCsrf(ctx);
    const token = siteToken(ctx);
    if (!token) throw Errors.unauthorized("SITE_SESSION_REQUIRED", "Connexion au site de gestion requise.");
    const expired = () =>
        new ApiError(401, "SITE_SESSION_EXPIRED", "Session du site de gestion expirée : ouvrez un nouveau lien depuis le jeu.", undefined, {
            "set-cookie": CLEAR_COOKIE,
        });
    if (!TOKEN_RE.test(token)) throw expired();
    const hash = await sha256Hex(token);
    const row = await ctx.env.DB.prepare(
        "SELECT s.expires_at AS site_expires_at, p.* FROM site_sessions s JOIN players p ON p.id = s.player_id WHERE s.token_hash = ?1",
    )
        .bind(hash)
        .first<PlayerRow & { site_expires_at: string }>();
    if (!row || row.site_expires_at <= nowIso()) throw expired();
    if (!isActiveAdmin(row)) {
        await ctx.env.DB.prepare("DELETE FROM site_sessions WHERE player_id = ?1").bind(row.id).run();
        throw notFound();
    }
    const { site_expires_at, ...player } = row;
    return { player: player as PlayerRow, sessionHash: hash, expiresAt: site_expires_at };
}

/**
 * 2.150: the site's session (cookie + CSRF, requireSite) OR an API key (`Authorization: Bearer cpk_…`, apiKeys.ts)
 * holding `right`. A request that names a key is the key's alone (its cookie, if any, is not read; CSRF concerns
 * cookies only). Both are re-checked on each request: the account still an active administrator, its role allowing
 * the action. Every asset route of the site goes through here, so that each action has one implementation.
 */
export async function requireAccess(ctx: Ctx, right: Right): Promise<SiteAuth> {
    return apiKeys.hasKey(ctx) ? apiKeys.requireKey(ctx, right) : requireSite(ctx);
}

/** The deployed server: its API version, its environment, the Worker version Cloudflare runs (when bound). */
function serverInfo(ctx: Ctx) {
    const v = ctx.env.CF_VERSION_METADATA;
    return {
        api_version: API_VERSION,
        environment: ctx.env.ENVIRONMENT,
        worker_version: v && typeof v.id === "string" && v.id ? { id: v.id, tag: v.tag || null, uploaded_at: v.timestamp || null } : null,
    };
}

function meJson(ctx: Ctx, player: PlayerRow, expiresAt: string) {
    return {
        player: { id: player.id, username: player.username, role: (player.role ?? "player") as Role },
        environment: ctx.env.ENVIRONMENT,
        server: serverInfo(ctx),
        session: { expires_at: expiresAt },
    };
}

// ------------------------------------------------------------------ login

/**
 * POST /admin/site/link {} — the game's session with the admin role (404 without it, 401 without a session).
 * → {url: "<origin>/site/#login=<token>", expiresInSec: 300}. The token: 32 random bytes, once, 5 minutes, this
 * account; only its SHA-256 stored (2.180: the administration lives at /site/admin, the public site at /site/). Journal: admin_site_link.
 */
export async function createLink(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    await rateLimit(ctx, RULES.siteLink, "player:" + auth.player.id);
    // The body is {} (or nothing): any field is refused.
    if ((ctx.request.headers.get("content-type") ?? "").toLowerCase().startsWith("application/json")) new Validator(await readJsonObject(ctx, 1024), []).done();
    else if ((await readLimited(ctx.request, 1024)).byteLength > 0) throw new ApiError(415, "UNSUPPORTED_MEDIA_TYPE", "Le corps doit être du JSON (application/json).");
    const token = randomToken();
    const now = Date.now();
    const db = ctx.env.DB;
    await db.batch([
        // The account's old links (used or expired) go: the table only holds what can still open a session.
        db.prepare("DELETE FROM site_login_links WHERE player_id = ?1 AND (used_at IS NOT NULL OR expires_at <= ?2)").bind(auth.player.id, new Date(now).toISOString()),
        db
            .prepare("INSERT INTO site_login_links (token_hash, player_id, created_at, expires_at) VALUES (?1, ?2, ?3, ?4)")
            .bind(await sha256Hex(token), auth.player.id, new Date(now).toISOString(), new Date(now + LINK_TTL_SECONDS * 1000).toISOString()),
    ]);
    await audit(ctx, auth.player.id, "admin_site_link", { by_username: auth.player.username });
    return json(ctx, { url: `${ctx.url.origin}/site/admin#login=${token}`, expiresInSec: LINK_TTL_SECONDS });
}

const linkRefused = (code: string, message: string) => new ApiError(401, code, message, undefined, { "set-cookie": CLEAR_COOKIE });

/**
 * POST /site/session {token} — the link's token: known, unused, not expired, its account still an active
 * administrator; used once and for all. Opens a session of 8 hours (cookie cosmic_site). Journal: site_login
 * (« Connexion au site de gestion »).
 */
export async function createSession(ctx: Ctx): Promise<Response> {
    checkCsrf(ctx);
    await rateLimit(ctx, RULES.siteLogin, "ip:" + ctx.ip);
    const v = new Validator(await readJsonObject(ctx, 1024), ["token"]);
    const token = v.str("token", { min: 1, max: 100 });
    v.done();
    const invalid = () => linkRefused("LINK_INVALID", "Ce lien de connexion n'est pas valable : ouvrez-en un nouveau depuis le jeu.");
    if (!token || !TOKEN_RE.test(token)) throw invalid();
    const hash = await sha256Hex(token);
    const db = ctx.env.DB;
    const link = await db
        .prepare(
            "SELECT l.player_id, l.expires_at, l.used_at, p.role, p.account_status FROM site_login_links l JOIN players p ON p.id = l.player_id WHERE l.token_hash = ?1",
        )
        .bind(hash)
        .first<{ player_id: string; expires_at: string; used_at: string | null; role: string | null; account_status: string }>();
    if (!link) throw invalid();
    const now = nowIso();
    const used = () => linkRefused("LINK_USED", "Ce lien de connexion a déjà servi : ouvrez-en un nouveau depuis le jeu.");
    if (link.used_at) throw used();
    if (link.expires_at <= now) throw linkRefused("LINK_EXPIRED", "Ce lien de connexion a expiré (5 minutes) : ouvrez-en un nouveau depuis le jeu.");
    // Once and for all, even when two requests bring it at the same time.
    const mark = await db.prepare("UPDATE site_login_links SET used_at = ?2 WHERE token_hash = ?1 AND used_at IS NULL").bind(hash, now).run();
    if (!mark.meta.changes) throw used();
    if (!isActiveAdmin(link)) throw invalid();
    const player = await db.prepare("SELECT * FROM players WHERE id = ?1").bind(link.player_id).first<PlayerRow>();
    if (!player) throw invalid();
    return openSiteSession(ctx, player, "link");
}

/**
 * POST /site/session/web {} — 2.180, one site: the site's own login (cookie cosmic_web, web.ts) of an active
 * administrator opens the administration's session too, without a link from the game. Any other account: 404 (the
 * administration stays unseen); no login on the site: 401. Journal: site_login (via « web »).
 */
export async function createSessionFromWeb(ctx: Ctx): Promise<Response> {
    checkCsrf(ctx);
    await rateLimit(ctx, RULES.siteLogin, "ip:" + ctx.ip);
    const auth = await optionalAuth(ctx);
    if (!auth?.web) throw Errors.unauthorized("WEB_SESSION_REQUIRED", "Connectez-vous d'abord sur le site avec un compte administrateur.");
    if (!isActiveAdmin(auth.player)) throw notFound();
    return openSiteSession(ctx, auth.player, "web");
}

async function openSiteSession(ctx: Ctx, player: PlayerRow, via: "link" | "web"): Promise<Response> {
    const db = ctx.env.DB;
    const now = nowIso();
    const session = randomToken();
    const expiresAt = new Date(Date.now() + SESSION_TTL_SECONDS * 1000).toISOString();
    await db.batch([
        db.prepare("DELETE FROM site_sessions WHERE player_id = ?1 AND expires_at <= ?2").bind(player.id, now),
        db
            .prepare("INSERT INTO site_sessions (token_hash, player_id, created_at, expires_at) VALUES (?1, ?2, ?3, ?4)")
            .bind(await sha256Hex(session), player.id, now, expiresAt),
    ]);
    await audit(ctx, player.id, "site_login", { by_username: player.username, via });
    return json(ctx, meJson(ctx, player, expiresAt), { headers: { "set-cookie": cookieHeader(session, SESSION_TTL_SECONDS) } });
}

/** POST /site/logout — ends this session (whatever the role now) and clears the cookie. */
export async function logout(ctx: Ctx): Promise<Response> {
    checkCsrf(ctx);
    const token = siteToken(ctx);
    let ended = false;
    if (token && TOKEN_RE.test(token)) {
        const r = await ctx.env.DB.prepare("DELETE FROM site_sessions WHERE token_hash = ?1").bind(await sha256Hex(token)).run();
        ended = r.meta.changes > 0;
    }
    return json(ctx, { logged_out: ended }, { headers: { "set-cookie": CLEAR_COOKIE } });
}

/** GET /site/me — the account, its role, the environment, the server's version, the session's end. */
export async function me(ctx: Ctx): Promise<Response> {
    const auth = await requireSite(ctx);
    return json(ctx, meJson(ctx, auth.player, auth.expiresAt));
}

// ------------------------------------------------------------------ assets

const NO_PACK = () => Errors.conflict("NO_ASSET_PACK", "Aucun paquet d'assets n'est encore publié.");

/** The `path` of the query: an exact path of the current manifest (never an R2 key built from it). */
function assetOf(ctx: Ctx, pack: LoadedPack) {
    const path = ctx.url.searchParams.get("path") ?? "";
    if (!path || path.length > PATH_MAX) throw Errors.validation([{ field: "path", message: "chemin d'asset attendu" }]);
    const asset = pack.byPath.get(path);
    if (!asset) throw Errors.notFound("ASSET_NOT_FOUND", "Cet asset n'est pas dans le paquet d'assets actuel.");
    return asset;
}

/**
 * GET /site/assets/manifest — the current pack's manifest (offsets left out) and the pack ({sha256, game_version,
 * published_at, bytes, asset_count, dropped}); {pack: null, folders: [], assets: []} when none is published.
 */
export async function manifest(ctx: Ctx): Promise<Response> {
    await requireAccess(ctx, "read");
    const pack = await loadCurrentPack(ctx.env);
    if (!pack) return json(ctx, { pack: null, folders: [], assets: [], zip: { max_bytes: ZIP_MAX_BYTES, max_files: ZIP_MAX_FILES } });
    const etag = `"m-${pack.row.sha256}"`;
    const headers: Record<string, string> = {
        "content-type": "application/json; charset=utf-8",
        "x-content-type-options": "nosniff",
        "referrer-policy": "no-referrer",
        "cache-control": "private, no-cache",
        etag,
    };
    if (ctx.request.headers.get("if-none-match") === etag) return new Response(null, { status: 304, headers });
    // The manifest is serialised once per pack (assetPack.ts); the envelope is the usual one.
    const zip = JSON.stringify({ max_bytes: ZIP_MAX_BYTES, max_files: ZIP_MAX_FILES });
    const body = `{"ok":true,"data":${pack.publicJson.slice(0, -1)},"zip":${zip}},"request_id":${JSON.stringify(ctx.requestId)}}`;
    return new Response(body, { headers });
}

/** GET /site/assets/file?path=…[&download=1] — the asset's bytes, read by range from pack.bin. */
export async function file(ctx: Ctx): Promise<Response> {
    const auth = await requireAccess(ctx, "read");
    memoryLimit(ctx, RULES.siteBytes, auth.sessionHash);
    const pack = await loadCurrentPack(ctx.env);
    if (!pack) throw NO_PACK();
    return serveFile(ctx, pack, assetOf(ctx, pack), ctx.url.searchParams.get("download") === "1");
}

/** GET /site/assets/thumb?path=… — the asset's thumbnail (404 when it has none). */
export async function thumb(ctx: Ctx): Promise<Response> {
    const auth = await requireAccess(ctx, "read");
    memoryLimit(ctx, RULES.siteBytes, auth.sessionHash);
    const pack = await loadCurrentPack(ctx.env);
    if (!pack) throw NO_PACK();
    return serveThumb(ctx, pack, assetOf(ctx, pack));
}

/** GET /site/assets/zip?folder=<folder id> — the folder and its sub-folders, a STORED ZIP (300 MB at most). */
export async function zip(ctx: Ctx): Promise<Response> {
    const auth = await requireAccess(ctx, "read");
    await rateLimit(ctx, RULES.siteZip, "player:" + auth.player.id);
    const pack = await loadCurrentPack(ctx.env);
    if (!pack) throw NO_PACK();
    const id = ctx.url.searchParams.get("folder") ?? "";
    const folder = id.length <= 200 ? pack.folders.find((f) => f.id === id) : undefined;
    if (!folder) throw Errors.notFound("FOLDER_NOT_FOUND", "Ce dossier n'est pas dans le paquet d'assets actuel.");
    // 2.149: a texture replaced online is in the ZIP in its published version (assetOverrides.ts).
    return serveZip(ctx, pack, folder, await overrides.publishedFiles(ctx.env.DB));
}

// ------------------------------------------------------------------ textures replaced (2.149, assetOverrides.ts)

/** POST /site/assets/upload?path=… (the PNG as the body): checked, then revision n of the path, « proposed ». */
export async function uploadAsset(ctx: Ctx): Promise<Response> {
    return overrides.upload(ctx, await requireAccess(ctx, "propose"));
}

/** GET /site/assets/revisions?path=… — the path's history, the original first. */
export async function assetRevisions(ctx: Ctx): Promise<Response> {
    return overrides.revisions(ctx, await requireAccess(ctx, "read"));
}

/** GET /site/assets/revision/file?id=…[&download=1] — the PNG of one revision. */
export async function revisionFile(ctx: Ctx): Promise<Response> {
    const auth = await requireAccess(ctx, "read");
    memoryLimit(ctx, RULES.siteBytes, auth.sessionHash);
    return overrides.revisionFile(ctx, auth);
}

/** GET /site/assets/changes — « Modifiés et propositions ». */
export async function assetChanges(ctx: Ctx): Promise<Response> {
    return overrides.changes(ctx, await requireAccess(ctx, "read"));
}

/** POST /site/assets/revision/try {id} — in my own game only. */
export async function tryRevision(ctx: Ctx): Promise<Response> {
    return overrides.tryRevision(ctx, await requireAccess(ctx, "publish"));
}

/** POST /site/assets/revision/end-trial {id} — my game shows what the players see again. */
export async function endTrial(ctx: Ctx): Promise<Response> {
    return overrides.endTrial(ctx, await requireAccess(ctx, "publish"));
}

/** POST /site/assets/revision/publish {id} — for every player. */
export async function publishRevision(ctx: Ctx): Promise<Response> {
    return overrides.publish(ctx, await requireAccess(ctx, "publish"));
}

/** POST /site/assets/revision/reject {id} — never served to the game. */
export async function rejectRevision(ctx: Ctx): Promise<Response> {
    return overrides.reject(ctx, await requireAccess(ctx, "publish"));
}

/** POST /site/assets/restore-original {path} — the original again for everyone. */
export async function restoreOriginal(ctx: Ctx): Promise<Response> {
    return overrides.restoreOriginal(ctx, await requireAccess(ctx, "publish"));
}

// ------------------------------------------------------------------ 2.150: API keys (apiKeys.ts), comments, template, tool

/** GET /site/keys — the account's keys (the site's session only: a key never manages keys). */
export async function listKeys(ctx: Ctx): Promise<Response> {
    return apiKeys.list(ctx, await requireSite(ctx));
}

/** POST /site/keys {name, rights, expires_in_days} — a new key, shown once in the answer. */
export async function createKey(ctx: Ctx): Promise<Response> {
    return apiKeys.create(ctx, await requireSite(ctx));
}

/** POST /site/keys/revoke {id} — one of the account's keys stops working at once. */
export async function revokeKey(ctx: Ctx): Promise<Response> {
    return apiKeys.revoke(ctx, await requireSite(ctx));
}

/** GET /site/keys/me — with an API key only: what that key is (cosmic-assets login checks it). */
export async function keyMe(ctx: Ctx): Promise<Response> {
    if (!apiKeys.hasKey(ctx)) throw Errors.unauthorized("API_KEY_REQUIRED", "Cette route demande une clé API (Authorization: Bearer cpk_…).");
    return apiKeys.me(ctx, await apiKeys.requireKey(ctx, null), serverInfo(ctx));
}

/** GET /site/assets/comments?path=… — the « Avis » of an asset, newest first, with their replies. */
export async function listComments(ctx: Ctx): Promise<Response> {
    return comments.list(ctx, await requireAccess(ctx, "read"));
}

/** POST /site/assets/comments {path, text, parent?, revision_id?, images?} — a comment (never a decision). */
export async function postComment(ctx: Ctx): Promise<Response> {
    return comments.post(ctx, await requireAccess(ctx, "comment"));
}

/** POST /site/assets/comment-images (the PNG as the body) — a screenshot for a comment to come: its id. */
export async function uploadCommentImage(ctx: Ctx): Promise<Response> {
    return comments.uploadImage(ctx, await requireAccess(ctx, "comment"));
}

/** GET /site/assets/comment-images/file?id=… — a screenshot of a comment (private). */
export async function commentImageFile(ctx: Ctx): Promise<Response> {
    const auth = await requireAccess(ctx, "read");
    memoryLimit(ctx, RULES.siteBytes, auth.sessionHash);
    return comments.imageFile(ctx, auth);
}

/** Atelier Claude (aiDraw.ts): the site's session only (an API key never spends the Claude credit). */
export async function aiStatus(ctx: Ctx): Promise<Response> {
    return ai.status(ctx, await requireSite(ctx));
}

export async function aiPlan(ctx: Ctx): Promise<Response> {
    return ai.plan(ctx, await requireSite(ctx));
}

export async function aiTurn(ctx: Ctx): Promise<Response> {
    return ai.turn(ctx, await requireSite(ctx));
}

// The holds, with a key too: a drawing made outside the site (cosmic-assets, Claude Code) is marked ✎ like the atelier's.
export async function aiLocks(ctx: Ctx): Promise<Response> {
    return ai.locks(ctx, await requireAccess(ctx, "read"));
}

export async function aiHoldLocks(ctx: Ctx): Promise<Response> {
    return ai.holdLocks(ctx, await requireAccess(ctx, "propose"));
}

/** Éditeur (siteEditor.ts): the site's session only, as the Atelier (an API key never spends the Claude credit nor publishes). */
export const editorCatalog = async (ctx: Ctx) => editor.catalog(ctx, await requireSite(ctx));
export const editorLevel = async (ctx: Ctx) => editor.levelFile(ctx, await requireSite(ctx));
export const editorEnemy = async (ctx: Ctx) => editor.enemyFile(ctx, await requireSite(ctx));
export const editorCheck = async (ctx: Ctx) => editor.check(ctx, await requireSite(ctx));
export const editorTurn = async (ctx: Ctx) => editor.aiTurn(ctx, await requireSite(ctx));
export const editorPublish = async (ctx: Ctx) => editor.requestPublication(ctx, await requireSite(ctx));
export const editorPublications = async (ctx: Ctx) => editor.listPublications(ctx, await requireSite(ctx));
export const editorCancel = async (ctx: Ctx) => editor.cancelPublication(ctx, await requireSite(ctx));

/** GET /site/assets/template?path=… — « Pour une IA d'images »: the sheet (.zip) of a texture. */
export async function assetTemplate(ctx: Ctx): Promise<Response> {
    return templates.template(ctx, await requireAccess(ctx, "read"));
}

/** The R2 key of the command-line tool of a game version (the release script uploads it there). */
export const toolKey = (version: string) => `tools/cosmic-assets/${version}/cosmic-assets.exe`;
const VERSION_RE = /^\d{1,3}\.\d{1,3}\.\d{1,4}$/;

/** The latest Windows release and whether its cosmic-assets.exe is in R2. */
async function toolOf(ctx: Ctx): Promise<{ version: string | null; object: R2Object | null }> {
    const version = await ctx.env.DB.prepare("SELECT version FROM client_releases WHERE platform = 'windows' ORDER BY version_key DESC LIMIT 1").first<string>("version");
    if (!version || !VERSION_RE.test(version)) return { version: null, object: null };
    return { version, object: await ctx.env.STORAGE.head(toolKey(version)).catch(() => null) };
}

/** GET /site/tools — whether cosmic-assets.exe can be downloaded: the latest game version, its size. */
export async function tools(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    const { version, object } = await toolOf(ctx);
    return json(ctx, { cosmic_assets: { version, available: !!object, bytes: object?.size ?? null, file_name: "cosmic-assets.exe" } });
}

/**
 * GET /site/tools/cosmic-assets.exe — the command-line tool of the latest published game version (R2
 * tools/cosmic-assets/<version>/cosmic-assets.exe, uploaded by the release script); a clear 404 while it is not there.
 */
export async function toolDownload(ctx: Ctx): Promise<Response> {
    const auth = await requireSite(ctx);
    await rateLimit(ctx, RULES.siteZip, "player:" + auth.player.id);
    const { version } = await toolOf(ctx);
    if (!version) throw Errors.notFound("TOOL_NOT_PUBLISHED", "Aucune version du jeu n'est encore publiée : cosmic-assets.exe arrive avec la première.");
    const obj = await ctx.env.STORAGE.get(toolKey(version)).catch(() => null);
    if (!obj)
        throw new ApiError(404, "TOOL_NOT_PUBLISHED", `cosmic-assets.exe n'est pas encore en ligne pour la version ${version} : il arrive avec la publication de cette version.`, { version });
    return new Response(ctx.request.method === "HEAD" ? null : obj.body, {
        headers: byteHeaders(ctx, {
            "content-type": "application/vnd.microsoft.portable-executable",
            "content-disposition": dispositionOf("attachment", "cosmic-assets.exe"),
            "content-length": String(obj.size),
            "cache-control": "private, no-store",
            "x-cosmic-version": version,
        }),
    });
}

// ------------------------------------------------------------------ Événements (2.165, liveEvents.ts)

/** GET /site/events — the events (going on, to come, ended within 30 days) and what a form may choose. */
export async function listEvents(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    return liveEvents.siteList(ctx);
}

/** POST /site/events — a new event (docs/online/EVENTS.md). */
export async function createEvent(ctx: Ctx): Promise<Response> {
    return liveEvents.siteCreate(ctx, await requireSite(ctx));
}

/** PUT /site/events/{id} — an event that has not ended. */
export async function updateEvent(ctx: Ctx): Promise<Response> {
    return liveEvents.siteUpdate(ctx, await requireSite(ctx));
}

/** POST /site/events/{id}/stop — « Arrêter maintenant ». */
export async function stopEvent(ctx: Ctx): Promise<Response> {
    return liveEvents.siteStop(ctx, await requireSite(ctx));
}

/** DELETE /site/events/{id} — an event that has not started. */
export async function deleteEvent(ctx: Ctx): Promise<Response> {
    return liveEvents.siteDelete(ctx, await requireSite(ctx));
}

/** GET /site/config/unlocks — Config: the relics that open each planet and level (campaignUnlocks.ts). */
export async function listUnlocks(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    return campaignUnlocks.siteList(ctx);
}

/** PUT /site/config/unlocks — numbers changed, or put back to the game's (null). */
export async function putUnlocks(ctx: Ctx): Promise<Response> {
    return campaignUnlocks.sitePut(ctx, await requireSite(ctx));
}

/** GET /site/config/prices — Config: the shop prices of L'Outremonde (outremondePrices.ts, 2.216). */
export async function listPrices(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    return outremondePrices.siteList(ctx);
}

/** PUT /site/config/prices — prices changed, or put back to the world's (null). */
export async function putPrices(ctx: Ctx): Promise<Response> {
    return outremondePrices.sitePut(ctx, await requireSite(ctx));
}

/** GET /site/config/forces — Config: the creatures' force by distance from the Seuil, by band (2.220). */
export async function listForces(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    return outremondeForces.siteList(ctx);
}

/** PUT /site/config/forces — percents changed, or put back to the world's (null). */
export async function putForces(ctx: Ctx): Promise<Response> {
    return outremondeForces.sitePut(ctx, await requireSite(ctx));
}

/** GET /site/config/formes — Config: the settings of Nova's forms, form by form, with their origin and bounds (2.235). */
export async function listFormes(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    return outremondeFormes.siteList(ctx);
}

/** PUT /site/config/formes — settings changed, or put back to their origin (null). */
export async function putFormes(ctx: Ctx): Promise<Response> {
    return outremondeFormes.sitePut(ctx, await requireSite(ctx));
}

/** GET /site/config/creatures — Config: each creature's health, blows and attacks by distance from the Seuil (2.222). */
export async function listCreatures(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    return outremondeCreatures.siteList(ctx);
}

/** PUT /site/config/creatures — one creature's bands changed, or put back to the world's (null). */
export async function putCreatures(ctx: Ctx): Promise<Response> {
    return outremondeCreatures.sitePut(ctx, await requireSite(ctx));
}

/** GET /site/config/comments — Config: the room comments sent from the game's admin mode, with their follow-up (2.217). */
export async function listRoomComments(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    return outremondeComments.siteList(ctx);
}

/**
 * GET /site/config/comments/apercu — the rooms being changed as the version being made has them (2.219): R2
 * `outremonde/apercu.json`, written by server/scripts/outremonde-apercu.mjs and uploaded by the developer; a 404 while
 * there is none. Given as stored (the site reads it like the wiki's map); never cached.
 */
export async function roomCommentsPreview(ctx: Ctx): Promise<Response> {
    const auth = await requireSite(ctx);
    await rateLimit(ctx, RULES.siteBytes, "player:" + auth.player.id);
    const obj = await ctx.env.STORAGE.get(outremondeComments.APERCU_KEY).catch(() => null);
    if (!obj) throw Errors.notFound("NO_PREVIEW", "Aucun aperçu des salles en cours n'est en ligne.");
    return new Response(obj.body, {
        headers: byteHeaders(ctx, { "content-type": "application/json; charset=utf-8", "content-length": String(obj.size), "cache-control": "private, no-store" }),
    });
}

/** GET /site/config/retouches — Config: the rooms touched up in the game's level editor, with where each one is (2.228). */
export async function listRetouches(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    return outremondeRetouches.siteList(ctx);
}

/** GET /site/config/retouches/{id} — one touch-up as kept, for its drawing (2.228). */
export async function retoucheFile(ctx: Ctx, id: string): Promise<Response> {
    const auth = await requireSite(ctx);
    await rateLimit(ctx, RULES.siteBytes, "player:" + auth.player.id);
    return outremondeRetouches.siteFile(ctx, id);
}

// ------------------------------------------------------------------ favourites

/** GET /site/favorites — the account's favourites: those of the current pack, and those it no longer has. */
export async function listFavorites(ctx: Ctx): Promise<Response> {
    const auth = await requireSite(ctx);
    const [rows, pack] = await Promise.all([
        ctx.env.DB.prepare("SELECT asset_path, created_at FROM site_favorites WHERE player_id = ?1 ORDER BY created_at DESC, asset_path")
            .bind(auth.player.id)
            .all<{ asset_path: string; created_at: string }>(),
        loadCurrentPack(ctx.env),
    ]);
    const all = rows.results.map((r) => ({ path: r.asset_path, created_at: r.created_at }));
    return json(ctx, {
        favorites: all.filter((f) => pack?.byPath.has(f.path)),
        missing: all.filter((f) => !pack?.byPath.has(f.path)),
        max: FAVORITES_MAX,
    });
}

/** PUT /site/favorites {path} — a path of the current manifest; 1000 at most per account. */
export async function addFavorite(ctx: Ctx): Promise<Response> {
    const auth = await requireSite(ctx);
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const v = new Validator(await readJsonObject(ctx, 2048), ["path"]);
    const path = v.str("path", { min: 1, max: PATH_MAX });
    v.done();
    const pack = await loadCurrentPack(ctx.env);
    if (!pack) throw NO_PACK();
    if (!pack.byPath.has(path!)) throw Errors.notFound("ASSET_NOT_FOUND", "Cet asset n'est pas dans le paquet d'assets actuel.");
    const now = nowIso();
    const db = ctx.env.DB;
    const r = await db
        .prepare(
            `INSERT INTO site_favorites (player_id, asset_path, created_at)
             SELECT ?1, ?2, ?3 WHERE (SELECT COUNT(*) FROM site_favorites WHERE player_id = ?1) < ?4
             ON CONFLICT (player_id, asset_path) DO NOTHING`,
        )
        .bind(auth.player.id, path, now, FAVORITES_MAX)
        .run();
    if (!r.meta.changes) {
        const had = await db.prepare("SELECT created_at FROM site_favorites WHERE player_id = ?1 AND asset_path = ?2").bind(auth.player.id, path).first<{ created_at: string }>();
        if (!had)
            throw Errors.conflict("FAVORITES_FULL", `Vous avez déjà ${FAVORITES_MAX} favoris : retirez-en avant d'en ajouter.`, { max: FAVORITES_MAX });
        return json(ctx, { favorite: { path, created_at: had.created_at }, added: false });
    }
    return json(ctx, { favorite: { path, created_at: now }, added: true });
}

/** DELETE /site/favorites?path=… — a path of the current manifest, or one of the account's favourites the pack no longer has. */
export async function removeFavorite(ctx: Ctx): Promise<Response> {
    const auth = await requireSite(ctx);
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const path = ctx.url.searchParams.get("path") ?? "";
    if (!path || path.length > PATH_MAX) throw Errors.validation([{ field: "path", message: "chemin d'asset attendu" }]);
    const r = await ctx.env.DB.prepare("DELETE FROM site_favorites WHERE player_id = ?1 AND asset_path = ?2").bind(auth.player.id, path).run();
    if (!r.meta.changes) {
        const pack = await loadCurrentPack(ctx.env);
        if (!pack?.byPath.has(path)) throw Errors.notFound("ASSET_NOT_FOUND", "Cet asset n'est pas dans le paquet d'assets actuel.");
    }
    return json(ctx, { removed: r.meta.changes > 0 });
}

// ------------------------------------------------------------------ Journal, state of the server

/** GET /site/journal?kind=&actor=&limit=&offset= — the admin Journal, exactly as GET /admin/log gives it. */
export async function journal(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    return json(ctx, await logEntries(ctx));
}

/**
 * GET /site/status — what is true now: the deployed server, D1 (a query timed), the current asset pack and
 * whether R2 holds its files, the latest installer, and the figures of the game's Tableau de bord read the
 * same way (players, moderation, backups).
 */
export async function status(ctx: Ctx): Promise<Response> {
    await requireSite(ctx);
    const db = ctx.env.DB;
    const started = Date.now();
    await db.prepare("SELECT 1").first();
    const d1Ms = Date.now() - started;
    const [row, packs, release, players, moderation, backups] = await Promise.all([
        currentPackRow(db),
        db.prepare("SELECT COUNT(*) AS n FROM asset_packs").first<{ n: number }>(),
        db
            .prepare("SELECT version, file_name, size, published_at FROM client_releases WHERE platform = 'windows' ORDER BY version_key DESC LIMIT 1")
            .first<{ version: string; file_name: string; size: number; published_at: string }>(),
        playerTotals(db),
        summaryOf(db),
        backupSummary(db),
    ]);
    let pack = null;
    if (row) {
        const [p, m] = await Promise.all([ctx.env.STORAGE.head(row.pack_key).catch(() => null), ctx.env.STORAGE.head(row.manifest_key).catch(() => null)]);
        pack = {
            ...packInfo(row, row.asset_count),
            published_count: packs?.n ?? 1,
            storage: { pack_present: !!p, pack_size_matches: !!p && p.size === row.pack_bytes, manifest_present: !!m },
        };
    }
    return json(ctx, {
        server: { ...serverInfo(ctx), time: nowIso() },
        database: { ok: true, query_ms: d1Ms },
        asset_pack: pack,
        latest_release: release ?? null,
        players,
        moderation,
        backups,
    });
}

/** Expired links and sessions, and (2.150) the API keys revoked or expired a month ago (the daily maintenance). */
export function pruneStatements(db: D1Database, now: string): D1PreparedStatement[] {
    return [
        db.prepare("DELETE FROM site_login_links WHERE expires_at < ?1").bind(now),
        db.prepare("DELETE FROM site_sessions WHERE expires_at < ?1").bind(now),
        // 2.175: the site communautaire's (web.ts).
        db.prepare("DELETE FROM web_login_links WHERE expires_at < ?1").bind(now),
        db.prepare("DELETE FROM web_sessions WHERE expires_at < ?1").bind(now),
        ...apiKeys.pruneStatements(db, Date.parse(now)),
    ];
}
