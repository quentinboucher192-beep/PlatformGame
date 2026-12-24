// Accounts and sessions: registration, login, token refresh with rotation and reuse
// detection, logout, current player. The player is ALWAYS identified from the session,
// never from an id sent by the client.

import { DEFAULT_PBKDF2_ITERATIONS, dummyPasswordCheck, hashIp, hashPassword, randomToken, sha256Hex, verifyPassword } from "./crypto";
import { ApiError, Errors, json, log, nowIso, readJsonObject, type Ctx } from "./http";
import { bindAtLogin, checkFreeDevice, readDevice } from "./devices";
import { privateProfile, type PlayerRow } from "./model";
import { RULES, rateLimit } from "./ratelimit";
import {
    AVATAR_RE,
    COUNTRY_RE,
    LOCATION_VISIBILITY,
    PROFILE_VISIBILITY,
    REGION_RE,
    USERNAME_RE,
    Validator,
    isReservedUsername,
    normalizeUsername,
} from "./validate";

export interface AuthInfo {
    player: PlayerRow;
    sessionId: string;
    /** 2.175: the session of the site communautaire (cookie cosmic_web, web.ts), not the game's. */
    web?: boolean;
}

const MAX_FAILED_LOGINS = 10;
const LOCK_MINUTES = 15;
const REFRESH_GRACE_SECONDS = 120;

function iterations(ctx: Ctx): number {
    const n = Number(ctx.env.PBKDF2_ITERATIONS ?? DEFAULT_PBKDF2_ITERATIONS);
    return Number.isInteger(n) && n >= 10_000 && n <= DEFAULT_PBKDF2_ITERATIONS ? n : DEFAULT_PBKDF2_ITERATIONS;
}

export async function audit(ctx: Ctx, playerId: string | null, action: string, details?: Record<string, unknown>): Promise<void> {
    const ipHash = await hashIp(ctx.ip, ctx.env.IP_HASH_SALT ?? "");
    await ctx.env.DB.prepare("INSERT INTO audit_log (player_id, action, ip_hash, details, created_at) VALUES (?1, ?2, ?3, ?4, ?5)")
        .bind(playerId, action, ipHash, details ? JSON.stringify(details) : null, nowIso())
        .run();
    log("info", "audit", { action, player_id: playerId, request_id: ctx.requestId });
}

// ------------------------------------------------------------------ sessions

interface IssuedSession {
    access_token: string;
    access_expires_at: string;
    refresh_token: string;
    refresh_expires_at: string;
}

function ttl(ctx: Ctx): { accessMs: number; refreshMs: number } {
    const access = Number(ctx.env.ACCESS_TOKEN_TTL_SECONDS);
    const refresh = Number(ctx.env.REFRESH_TOKEN_TTL_DAYS);
    return {
        accessMs: (Number.isFinite(access) && access > 0 ? access : 3600) * 1000,
        refreshMs: (Number.isFinite(refresh) && refresh > 0 ? refresh : 30) * 86400 * 1000,
    };
}

async function newTokens(ctx: Ctx) {
    const access = randomToken();
    const refresh = randomToken();
    const { accessMs, refreshMs } = ttl(ctx);
    const now = Date.now();
    return {
        access,
        refresh,
        accessHash: await sha256Hex(access),
        refreshHash: await sha256Hex(refresh),
        accessExpires: new Date(now + accessMs).toISOString(),
        refreshExpires: new Date(now + refreshMs).toISOString(),
    };
}

function clientInfo(ctx: Ctx): string {
    return (ctx.request.headers.get("user-agent") ?? "").slice(0, 120);
}

const CLIENT_VERSION = /^CosmicPlatformer\/(\d{1,3}\.\d{1,3}\.\d{1,4})$/;

/**
 * 2.51: the game version the client declares (header X-Cosmic-Client, or its User-Agent),
 * shown to administrators in the Joueurs tab. Declarative only: never used to allow anything.
 */
export function declaredClientVersion(ctx: Ctx): string | null {
    for (const h of ["x-cosmic-client", "user-agent"]) {
        const m = CLIENT_VERSION.exec((ctx.request.headers.get(h) ?? "").trim());
        if (m && m[1]) return m[1];
    }
    return null;
}

function rememberClientVersion(ctx: Ctx, playerId: string, now: string): D1PreparedStatement | null {
    const version = declaredClientVersion(ctx);
    if (!version) return null;
    return ctx.env.DB.prepare("UPDATE players SET client_version = ?1, client_version_at = ?2 WHERE id = ?3").bind(version, now, playerId);
}

export async function createSession(ctx: Ctx, playerId: string, deviceId: string | null = null): Promise<IssuedSession> {
    const t = await newTokens(ctx);
    const now = nowIso();
    await ctx.env.DB.prepare(
        `INSERT INTO player_sessions (id, player_id, token_hash, refresh_hash, created_at, expires_at, refresh_expires_at, last_used_at, client_info, device_id)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?5, ?8, ?9)`,
    )
        .bind(crypto.randomUUID(), playerId, t.accessHash, t.refreshHash, now, t.accessExpires, t.refreshExpires, clientInfo(ctx), deviceId)
        .run();
    const version = rememberClientVersion(ctx, playerId, now);
    if (version) await version.run();
    return { access_token: t.access, access_expires_at: t.accessExpires, refresh_token: t.refresh, refresh_expires_at: t.refreshExpires };
}

function bearer(ctx: Ctx): string | null {
    const h = ctx.request.headers.get("authorization");
    if (!h) return null;
    const m = /^Bearer ([A-Za-z0-9_-]{20,100})$/.exec(h);
    if (!m || !m[1]) throw Errors.unauthorized("INVALID_TOKEN", "Jeton d'accès invalide.");
    return m[1];
}

/** Resolves the session of the request; null when the request carries no token. */
export async function optionalAuth(ctx: Ctx): Promise<AuthInfo | null> {
    const token = bearer(ctx);
    if (token === null) return webAuth(ctx);
    const row = await ctx.env.DB.prepare(
        `SELECT s.id AS session_id, s.expires_at AS session_expires, s.last_used_at AS session_used, p.*
         FROM player_sessions s JOIN players p ON p.id = s.player_id
         WHERE s.token_hash = ?1 AND s.revoked_at IS NULL`,
    )
        .bind(await sha256Hex(token))
        .first<PlayerRow & { session_id: string; session_expires: string; session_used: string }>();
    if (!row) throw Errors.unauthorized("INVALID_TOKEN", "Session inconnue ou révoquée.");
    if (Date.parse(row.session_expires) <= Date.now())
        throw Errors.unauthorized("TOKEN_EXPIRED", "Jeton expiré : utilisez le jeton de renouvellement.");
    if (row.account_status !== "active") throw Errors.forbidden("ACCOUNT_SUSPENDED", "Ce compte est suspendu.");
    // Activity timestamps are refreshed at most every 5 minutes (fewer writes); the declared
    // game version right away when it changed (a new installer), otherwise with them.
    const stale = Date.now() - Date.parse(row.session_used) > 5 * 60 * 1000;
    const declared = declaredClientVersion(ctx);
    const versionChanged = declared !== null && declared !== (row.client_version ?? null);
    if (stale || versionChanged) {
        const now = nowIso();
        const writes = [ctx.env.DB.prepare("UPDATE player_sessions SET last_used_at = ?1 WHERE id = ?2").bind(now, row.session_id)];
        writes.push(ctx.env.DB.prepare("UPDATE players SET last_seen_at = ?1 WHERE id = ?2").bind(now, row.id));
        const version = rememberClientVersion(ctx, row.id, now);
        if (version) writes.push(version);
        ctx.exec.waitUntil(ctx.env.DB.batch(writes));
    }
    const { session_id, session_expires: _e, session_used: _u, ...player } = row;
    return { player: player as PlayerRow, sessionId: session_id };
}

// ------------------------------------------------------------------ site communautaire (2.175, web.ts)

export const WEB_COOKIE = "cosmic_web";

/**
 * The routes the site communautaire's cookie opens (method, path under /api/v1): what the site does, nothing more.
 * Everything else (the account's password and data, the computer, the administration…) needs the game's session.
 */
const WEB_ROUTES: [RegExp, RegExp][] = [
    [/^GET$/, /^\/api\/v1\/(web|forum|community|notifications|leaderboards|levels|races|creators|players\/[^/]+(\/(creations|followers|following|records|statistics|playtime))?$)/],
    [/^(POST|DELETE)$/, /^\/api\/v1\/web\/(logout|queue(\/[^/]+)?)$/],
    [/^(POST|DELETE)$/, /^\/api\/v1\/forum\//],
    [/^PATCH$/, /^\/api\/v1\/community\/levels\/[^/]+$/],
    [/^(POST|DELETE)$/, /^\/api\/v1\/community\/levels\/[^/]+\/(rate|favorite|comments|report)$/],
    [/^(POST|PUT|PATCH|DELETE)$/, /^\/api\/v1\/community\/comments\/[^/]+(\/(pin|reaction|report))?$/],
    [/^(PUT|POST)$/, /^\/api\/v1\/levels\/[^/]+\/(rating|comments)$/],
    [/^POST$/, /^\/api\/v1\/notifications\/(read-all|[^/]+\/read)$/],
    [/^DELETE$/, /^\/api\/v1\/notifications\/[^/]+$/],
    [/^(POST|DELETE)$/, /^\/api\/v1\/players\/[^/]+\/follow$/],
    [/^PATCH$/, /^\/api\/v1\/players\/me$/],
    [/^GET$/, /^\/api\/v1\/players\/me\/outremonde$/],  // 2.200: one's own progress in L'Outremonde, on the wiki's map (read only)
    [/^POST$/, /^\/api\/v1\/site\/session\/web$/],  // 2.180: an administrator's login on the site opens the administration
];

export function webRouteAllowed(method: string, path: string): boolean {
    return WEB_ROUTES.some(([m, p]) => m.test(method) && p.test(path));
}

export function webCookieOf(ctx: Ctx): string | null {
    for (const part of (ctx.request.headers.get("cookie") ?? "").split(";")) {
        const eq = part.indexOf("=");
        if (eq > 0 && part.slice(0, eq).trim() === WEB_COOKIE) return part.slice(eq + 1).trim();
    }
    return null;
}

/** A request of the site that changes something: its header and the Worker's own origin (no cross-site request can). */
export function checkWebCsrf(ctx: Ctx): void {
    const m = ctx.request.method;
    if (m === "GET" || m === "HEAD") return;
    if (ctx.request.headers.get("x-cosmic-site") !== "1" || ctx.request.headers.get("origin") !== ctx.url.origin)
        throw Errors.forbidden("CSRF_REJECTED", "Requête refusée : elle ne vient pas du site.");
}

/**
 * The site communautaire's session (cookie cosmic_web): only on WEB_ROUTES, CSRF-checked, the account still active.
 * Null without the cookie or on another route (that route then sees no session, as without a token).
 */
async function webAuth(ctx: Ctx): Promise<AuthInfo | null> {
    const token = webCookieOf(ctx);
    if (!token || !webRouteAllowed(ctx.request.method, ctx.url.pathname)) return null;
    checkWebCsrf(ctx);
    const expired = () => new ApiError(401, "WEB_SESSION_EXPIRED", "Session du site expirée : reconnectez-vous.", undefined, { "set-cookie": webCookie("", 0) });
    if (!/^[A-Za-z0-9_-]{43}$/.test(token)) throw expired();
    const row = await ctx.env.DB.prepare(
        "SELECT s.token_hash AS web_hash, s.expires_at AS web_expires, s.last_used_at AS web_used, p.* FROM web_sessions s JOIN players p ON p.id = s.player_id WHERE s.token_hash = ?1",
    )
        .bind(await sha256Hex(token))
        .first<PlayerRow & { web_hash: string; web_expires: string; web_used: string }>();
    if (!row || row.web_expires <= nowIso() || row.account_status !== "active" || row.closed_at) throw expired();
    if (Date.now() - Date.parse(row.web_used) > 5 * 60 * 1000)
        ctx.exec.waitUntil(ctx.env.DB.prepare("UPDATE web_sessions SET last_used_at = ?2 WHERE token_hash = ?1").bind(row.web_hash, nowIso()).run());
    const { web_hash, web_expires: _e, web_used: _u, ...player } = row;
    return { player: player as PlayerRow, sessionId: "web:" + web_hash, web: true };
}

/** The cookie of the site communautaire: HttpOnly, Secure, SameSite=Strict, for the API only. */
export function webCookie(value: string, maxAge: number): string {
    return `${WEB_COOKIE}=${value}; HttpOnly; Secure; SameSite=Strict; Path=/api/v1; Max-Age=${maxAge}`;
}

export async function requireAuth(ctx: Ctx): Promise<AuthInfo> {
    const auth = await optionalAuth(ctx);
    if (!auth) throw Errors.unauthorized();
    return auth;
}

// ------------------------------------------------------------------ passwords

export type CredentialRow = PlayerRow & {
    password_hash: string;
    password_salt: string;
    password_iterations: number;
    failed_attempts: number;
    locked_until: string | null;
};

/** The account of a normalised username with its password hash (null: no such account). */
export async function credentialsOf(ctx: Ctx, normalized: string): Promise<CredentialRow | null> {
    return ctx.env.DB.prepare(
        `SELECT p.*, c.password_hash, c.password_salt, c.password_iterations, c.failed_attempts, c.locked_until
         FROM players p JOIN player_credentials c ON c.player_id = p.id WHERE p.username_normalized = ?1`,
    )
        .bind(normalized)
        .first<CredentialRow>();
}

/**
 * The password check of the login, shared by the migration to a new account (2.50): the same
 * PBKDF2 work for an unknown account, nothing checked while the account is locked, a wrong
 * password counted towards the lock (10 in a row: 15 minutes). « wrong_locked »: that wrong
 * password locked it.
 */
export async function checkPassword(
    ctx: Ctx,
    row: CredentialRow | null,
    password: string,
): Promise<"ok" | "unknown" | "locked" | "wrong" | "wrong_locked"> {
    if (!row) {
        await dummyPasswordCheck(password, iterations(ctx));
        return "unknown";
    }
    if (row.locked_until && Date.parse(row.locked_until) > Date.now()) return "locked";
    if (await verifyPassword(password, { hash: row.password_hash, salt: row.password_salt, iterations: row.password_iterations })) return "ok";
    const failed = row.failed_attempts + 1;
    const lock = failed >= MAX_FAILED_LOGINS ? new Date(Date.now() + LOCK_MINUTES * 60000).toISOString() : null;
    await ctx.env.DB.prepare("UPDATE player_credentials SET failed_attempts = ?1, locked_until = ?2 WHERE player_id = ?3")
        .bind(lock ? 0 : failed, lock, row.id)
        .run();
    return lock ? "wrong_locked" : "wrong";
}

// ------------------------------------------------------------------ usernames of closed accounts

/** 2.50: the username of an account closed by a migration stays reserved this long, then is free. */
export const USERNAME_RESERVED_DAYS = 30;

export function usernameReservedSince(now = Date.now()): string {
    return new Date(now - USERNAME_RESERVED_DAYS * 86400000).toISOString();
}

/**
 * Frees the usernames of the accounts closed more than 30 days ago (every one: the daily
 * maintenance; or only `normalized`: a registration or a rename that wants it). The closed
 * account keeps its displayed username; its unique key becomes '~' || id, never a username.
 */
export function releaseClosedUsernames(db: D1Database, normalized?: string): D1PreparedStatement {
    return normalized === undefined
        ? db
              .prepare(
                  `UPDATE players SET username_normalized = '~' || id
                   WHERE closed_at IS NOT NULL AND closed_at < ?1 AND substr(username_normalized, 1, 1) <> '~'`,
              )
              .bind(usernameReservedSince())
        : db
              .prepare("UPDATE players SET username_normalized = '~' || id WHERE username_normalized = ?2 AND closed_at IS NOT NULL AND closed_at < ?1")
              .bind(usernameReservedSince(), normalized);
}

// ------------------------------------------------------------------- routes

export async function countryExists(ctx: Ctx, code: string): Promise<boolean> {
    return (await ctx.env.DB.prepare("SELECT 1 AS x FROM countries WHERE code = ?1").bind(code).first()) !== null;
}

/**
 * Tells whether a username can be registered (same rules as /auth/register), so the game
 * can say so while the player types. Rate limited per IP; never reveals more than "taken".
 */
export async function usernameAvailable(ctx: Ctx): Promise<Response> {
    await rateLimit(ctx, RULES.usernameCheck, ctx.ip);
    const username = (ctx.url.searchParams.get("username") ?? "").trim();
    const answer = (available: boolean, reason: "invalid" | "reserved" | "taken" | null, message: string) =>
        json(ctx, { username, available, reason, message });
    if (username.length < 3 || username.length > 20 || !USERNAME_RE.test(username))
        return answer(false, "invalid", "3 à 20 caractères : lettres, chiffres, « _ », « . » ou « - » (pas au début ni à la fin).");
    if (isReservedUsername(username)) return answer(false, "reserved", "Ce pseudonyme est réservé.");
    // 2.50: an account closed by a migration keeps its username 30 days, no more.
    const row = await ctx.env.DB.prepare("SELECT closed_at FROM players WHERE username_normalized = ?1")
        .bind(normalizeUsername(username))
        .first<{ closed_at: string | null }>();
    if (row && !(row.closed_at && row.closed_at < usernameReservedSince())) return answer(false, "taken", "Ce pseudonyme est déjà utilisé.");
    return answer(true, null, "Pseudonyme disponible.");
}

export async function register(ctx: Ctx): Promise<Response> {
    await rateLimit(ctx, RULES.register, ctx.ip);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, [
        "username", "password", "avatar", "country_code", "region_code", "location_visibility",
        "profile_visibility", "allow_friend_requests", "accept_tos", "tos_version", "device",
    ]);
    const username = v.str("username", { min: 3, max: 20, pattern: USERNAME_RE, trim: true });
    const password = v.str("password", { min: 8, max: 128 });
    const avatar = v.str("avatar", { max: 16, pattern: AVATAR_RE, optional: true }) ?? "avatar_01";
    const country = v.str("country_code", { max: 2, pattern: COUNTRY_RE, optional: true });
    const region = v.str("region_code", { max: 6, pattern: REGION_RE, optional: true });
    const locVis = v.oneOf("location_visibility", LOCATION_VISIBILITY, { optional: true }) ?? "hidden";
    const profVis = v.oneOf("profile_visibility", PROFILE_VISIBILITY, { optional: true }) ?? "public";
    const allowFriends = v.bool("allow_friend_requests", { optional: true }) ?? true;
    const accept = v.bool("accept_tos");
    const tos = v.str("tos_version", { max: 32 });
    if (accept === false) v.fail("accept_tos", "les conditions d'utilisation doivent être acceptées");
    if (tos !== undefined && tos !== ctx.env.TOS_VERSION) v.fail("tos_version", "version des conditions obsolète");
    if (username && isReservedUsername(username)) v.fail("username", "pseudonyme réservé");
    if (password && username && password.toLowerCase().includes(username.toLowerCase()))
        v.fail("password", "le mot de passe ne doit pas contenir le pseudonyme");
    if (region && (!country || !region.startsWith(country + "-"))) v.fail("region_code", "la région doit appartenir au pays choisi");
    if (locVis !== "hidden" && !country) v.fail("location_visibility", "un pays est nécessaire pour être visible");
    v.done();
    // 2.47: the account is bound to this computer, which must not have one already.
    const device = readDevice(body.device);
    if (country && !(await countryExists(ctx, country)))
        throw Errors.validation([{ field: "country_code", message: "pays inconnu" }]);
    await checkFreeDevice(ctx, device);

    const id = crypto.randomUUID();
    const now = nowIso();
    const pwd = await hashPassword(password!, iterations(ctx));
    try {
        await ctx.env.DB.batch([
            // 2.50: the username of an account closed more than 30 days ago is free again.
            releaseClosedUsernames(ctx.env.DB, normalizeUsername(username!)),
            ctx.env.DB.prepare(
                `INSERT INTO players (id, username, username_normalized, avatar, country_code, region_code, location_visibility,
                   profile_visibility, allow_friend_requests, tos_version, tos_accepted_at, created_at, last_seen_at, device_id, device_name, device_bound_at)
                 VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?11, ?11, ?12, ?13, ?11)`,
            ).bind(id, username!, normalizeUsername(username!), avatar, country ?? null, region ?? null, locVis, profVis,
                allowFriends ? 1 : 0, tos!, now, device.id, device.name),
            ctx.env.DB.prepare(
                "INSERT INTO player_credentials (player_id, password_hash, password_salt, password_iterations, updated_at) VALUES (?1, ?2, ?3, ?4, ?5)",
            ).bind(id, pwd.hash, pwd.salt, pwd.iterations, now),
        ]);
    } catch (e) {
        if (String(e).includes("device_id")) throw Errors.conflict("DEVICE_BOUND", "Cet ordinateur est déjà lié à un compte : un seul compte par ordinateur.");
        if (String(e).includes("UNIQUE")) throw Errors.conflict("USERNAME_TAKEN", "Ce pseudonyme est déjà utilisé.");
        throw e;
    }
    const session = await createSession(ctx, id, device.id);
    await audit(ctx, id, "register");
    const player = await ctx.env.DB.prepare("SELECT * FROM players WHERE id = ?1").bind(id).first<PlayerRow>();
    return json(ctx, { player: privateProfile(player!), session }, { status: 201 });
}

export async function login(ctx: Ctx): Promise<Response> {
    await rateLimit(ctx, RULES.loginIp, ctx.ip);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["username", "password", "device"]);
    const username = v.str("username", { min: 1, max: 32, trim: true });
    const password = v.str("password", { min: 1, max: 128 });
    v.done();
    const device = readDevice(body.device);
    const norm = normalizeUsername(username!);
    await rateLimit(ctx, RULES.loginUser, "user:" + norm);
    const row = await credentialsOf(ctx, norm);
    const invalid = new ApiError(401, "INVALID_CREDENTIALS", "Pseudonyme ou mot de passe incorrect.");
    const checked = await checkPassword(ctx, row, password!);
    if (checked === "unknown" || !row) {
        await audit(ctx, null, "login_failed_unknown_user");
        throw invalid;
    }
    if (checked === "locked") {
        await audit(ctx, row.id, "login_blocked_locked");
        throw new ApiError(423, "ACCOUNT_LOCKED", "Trop d'échecs de connexion : compte temporairement verrouillé.", {
            locked_until: row.locked_until,
        });
    }
    if (checked !== "ok") {
        await audit(ctx, row.id, checked === "wrong_locked" ? "login_failed_locked" : "login_failed");
        throw invalid;
    }
    // 2.50: an account whose data was migrated to another one is closed (said only after the right password).
    if (row.closed_at) throw Errors.forbidden("ACCOUNT_CLOSED", "Ce compte a été migré vers un autre compte : il est fermé.");
    if (row.account_status !== "active") throw Errors.forbidden("ACCOUNT_SUSPENDED", "Ce compte est suspendu.");
    // 2.47: the account's own computer (bound at its first login with a 2.47 game), never another one.
    await bindAtLogin(ctx, row, device);
    const now = nowIso();
    const updates = [
        ctx.env.DB.prepare("UPDATE player_credentials SET failed_attempts = 0, locked_until = NULL WHERE player_id = ?1").bind(row.id),
        ctx.env.DB.prepare("UPDATE players SET last_seen_at = ?1 WHERE id = ?2").bind(now, row.id),
    ];
    // Transparent upgrade of older hashes to the current iteration count.
    if (row.password_iterations < iterations(ctx)) {
        const pwd = await hashPassword(password!, iterations(ctx));
        updates.push(
            ctx.env.DB.prepare("UPDATE player_credentials SET password_hash = ?1, password_salt = ?2, password_iterations = ?3, updated_at = ?4 WHERE player_id = ?5")
                .bind(pwd.hash, pwd.salt, pwd.iterations, now, row.id),
        );
    }
    await ctx.env.DB.batch(updates);
    const session = await createSession(ctx, row.id, device.id);
    await audit(ctx, row.id, "login");
    const player = await ctx.env.DB.prepare("SELECT * FROM players WHERE id = ?1").bind(row.id).first<PlayerRow>();
    return json(ctx, { player: privateProfile(player!), session });
}

export async function refresh(ctx: Ctx): Promise<Response> {
    await rateLimit(ctx, RULES.refresh, ctx.ip);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["refresh_token"]);
    const token = v.str("refresh_token", { min: 20, max: 100, pattern: /^[A-Za-z0-9_-]+$/ });
    v.done();
    const hash = await sha256Hex(token!);
    const now = nowIso();
    type SessionRow = { id: string; player_id: string; refresh_expires_at: string; rotated_at: string | null; account_status: string };
    let s = await ctx.env.DB.prepare(
        `SELECT s.id, s.player_id, s.refresh_expires_at, s.rotated_at, p.account_status FROM player_sessions s
         JOIN players p ON p.id = s.player_id WHERE s.refresh_hash = ?1 AND s.revoked_at IS NULL`,
    )
        .bind(hash)
        .first<SessionRow>();
    if (!s) {
        // A refresh token that was already rotated: legitimate retry within a short grace
        // period (lost response), otherwise a possible theft -> the whole session is revoked.
        const prev = await ctx.env.DB.prepare(
            `SELECT s.id, s.player_id, s.refresh_expires_at, s.rotated_at, p.account_status FROM player_sessions s
             JOIN players p ON p.id = s.player_id WHERE s.previous_refresh_hash = ?1 AND s.revoked_at IS NULL`,
        )
            .bind(hash)
            .first<SessionRow>();
        if (prev && prev.rotated_at && Date.now() - Date.parse(prev.rotated_at) < REFRESH_GRACE_SECONDS * 1000) {
            s = prev;
        } else {
            if (prev) {
                await ctx.env.DB.prepare("UPDATE player_sessions SET revoked_at = ?1 WHERE id = ?2").bind(now, prev.id).run();
                await audit(ctx, prev.player_id, "refresh_token_reuse_revoked");
                throw Errors.unauthorized("SESSION_REVOKED", "Session révoquée par sécurité : reconnectez-vous.");
            }
            throw Errors.unauthorized("INVALID_REFRESH_TOKEN", "Jeton de renouvellement invalide.");
        }
    }
    if (Date.parse(s.refresh_expires_at) <= Date.now()) throw Errors.unauthorized("SESSION_EXPIRED", "Session expirée : reconnectez-vous.");
    if (s.account_status !== "active") throw Errors.forbidden("ACCOUNT_SUSPENDED", "Ce compte est suspendu.");
    const t = await newTokens(ctx);
    // Rotation: the refresh token presented becomes "previous"; the expiry of the refresh
    // token slides forward.
    const res = await ctx.env.DB.prepare(
        `UPDATE player_sessions SET token_hash = ?1, refresh_hash = ?2, previous_refresh_hash = ?3, rotated_at = ?4,
           expires_at = ?5, refresh_expires_at = ?6, last_used_at = ?4 WHERE id = ?7 AND revoked_at IS NULL`,
    )
        .bind(t.accessHash, t.refreshHash, hash, now, t.accessExpires, t.refreshExpires, s.id)
        .run();
    if (!res.meta.changes) throw Errors.unauthorized("SESSION_REVOKED", "Session révoquée.");
    const version = rememberClientVersion(ctx, s.player_id, now);
    if (version) await version.run();
    return json(ctx, {
        session: { access_token: t.access, access_expires_at: t.accessExpires, refresh_token: t.refresh, refresh_expires_at: t.refreshExpires },
    });
}

export async function logout(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    let all = false;
    if (ctx.request.headers.get("content-type")?.startsWith("application/json")) {
        const body = await readJsonObject(ctx);
        const v = new Validator(body, ["all"]);
        all = v.bool("all", { optional: true }) ?? false;
        v.done();
    }
    const now = nowIso();
    if (all)
        await ctx.env.DB.batch([
            ctx.env.DB.prepare("UPDATE player_sessions SET revoked_at = ?1 WHERE player_id = ?2 AND revoked_at IS NULL").bind(now, auth.player.id),
            ctx.env.DB.prepare("DELETE FROM web_sessions WHERE player_id = ?1").bind(auth.player.id),  // 2.175: the site's too
        ]);
    else await ctx.env.DB.prepare("UPDATE player_sessions SET revoked_at = ?1 WHERE id = ?2").bind(now, auth.sessionId).run();
    await audit(ctx, auth.player.id, all ? "logout_all" : "logout");
    return json(ctx, { logged_out: true, all_sessions: all });
}

export async function me(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    return json(ctx, { player: privateProfile(auth.player) });
}
