// API keys of the site de gestion (2.151, docs/online/API_KEYS.md): « Clés API et outil ». An administrator
// creates a key on the site (cookie session + CSRF) with some rights and an expiry; a script, the command-line
// tool `cosmic-assets` or a scheduled task then calls the site's asset routes over plain HTTPS with
// `Authorization: Bearer cpk_…` instead of the cookie (site.ts requireAccess: one implementation per action).
//
// The key: `cpk_` + 32 random bytes (crypto.getRandomValues, base64url), shown ONCE in the answer of its creation.
// The server keeps its SHA-256, its last 4 characters, its owner, rights, dates — never the key, never in a log.
//
// Every use re-checks, on each request, exactly what a cookie session would: the owner is still an active
// administrator, and their role allows the right the route needs (rightsOfRole); then the key: known, not revoked,
// not expired, holding that right. A refused use answers at once and goes to the Journal (admin_key_refused: at
// most one entry per key and per reason per hour, so that a looping script cannot flood it). Each key is limited
// in calls (RULES.apiKey), each account in creations (RULES.apiKeyCreate), each address in unknown keys
// (RULES.apiKeyBad). `last_used_at` is written at most once a minute per key.

import { audit } from "./auth";
import { randomBytes, sha256Hex, toBase64Url } from "./crypto";
import { ApiError, Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import type { PlayerRow } from "./model";
import { RULES, assertUnderLimit, countFailure, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";
import { Validator } from "./validate";

/** The rights a key may hold, in the order the site lists them. */
export const RIGHTS = ["read", "comment", "propose", "publish"] as const;
export type Right = (typeof RIGHTS)[number];

/** Expiries offered on the site (days). */
export const EXPIRIES = [30, 90, 365] as const;
/** Keys an account may hold at once (neither revoked nor expired). */
export const KEYS_MAX = 20;
export const NAME_MAX = 60;
/** `cpk_` + base64url of 32 bytes (43 characters); longer keys are accepted should a later version make them. */
const KEY_RE = /^cpk_[A-Za-z0-9_-]{43,100}$/;
const BEARER_KEY_RE = /^Bearer\s+(cpk_\S*)$/i;
const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
/** `last_used_at` is written again only after this long. */
const LAST_USED_STEP_MS = 60 * 1000;
/** A refused use of the same key for the same reason goes to the Journal once in this long. */
const REFUSAL_LOG_MS = 3600 * 1000;

export type RefusalReason = "right" | "expired" | "revoked" | "role";

/** The key a request came with (SiteAuth.key): what the Journal and the answers may say of it. */
export interface KeyAuth {
    id: string;
    name: string;
    last4: string;
    rights: Right[];
    expiresAt: string;
}

interface KeyRow {
    id: string;
    player_id: string;
    name: string;
    key_hash: string;
    last4: string;
    rights: string;
    created_at: string;
    expires_at: string;
    last_used_at: string | null;
    revoked_at: string | null;
}

const isActiveAdmin = (p: { role?: string | null; account_status: string }) => p.role === "admin" && p.account_status === "active";

/**
 * The rights the account's role allows a key: an active administrator, every right (the site's cookie routes let
 * them do all four); anyone else, none. The single place to change should finer admin roles come.
 */
export function rightsOfRole(p: { role?: string | null; account_status: string }): Right[] {
    return isActiveAdmin(p) ? [...RIGHTS] : [];
}

function parseRights(text: string): Right[] {
    try {
        const v = JSON.parse(text);
        return Array.isArray(v) ? RIGHTS.filter((r) => v.includes(r)) : [];
    } catch {
        return [];
    }
}

/** What the Journal keeps of a key: never the key, nor its hash. */
function journalKey(k: { id: string; name: string; last4: string; rights: Right[]; expiresAt?: string }) {
    return { id: k.id, name: k.name, last4: k.last4, rights: k.rights, ...(k.expiresAt ? { expires_at: k.expiresAt } : {}) };
}

/** The Journal's « who » of an action made on the site: the account, and the key when it came through one. */
export function actorDetails(auth: SiteAuth): Record<string, unknown> {
    return auth.key
        ? { by_username: auth.player.username, key: journalKey({ ...auth.key, expiresAt: undefined }) }
        : { by_username: auth.player.username };
}

function stateOf(k: KeyRow, now: string): "active" | "expired" | "revoked" {
    if (k.revoked_at) return "revoked";
    return k.expires_at <= now ? "expired" : "active";
}

function keyJson(k: KeyRow, now = nowIso()) {
    return {
        id: k.id,
        name: k.name,
        last4: k.last4,
        masked: `cpk_••••${k.last4}`,
        rights: parseRights(k.rights),
        created_at: k.created_at,
        expires_at: k.expires_at,
        last_used_at: k.last_used_at,
        state: stateOf(k, now),
    };
}

// ------------------------------------------------------------------ authentication

/** Whether the request names an API key (`Authorization: Bearer cpk_…`): then it is the key's, never the cookie's. */
export function hasKey(ctx: Ctx): boolean {
    return BEARER_KEY_RE.test(ctx.request.headers.get("authorization") ?? "");
}

const invalidKey = () => Errors.unauthorized("API_KEY_INVALID", "Clé API inconnue : vérifie-la, ou crée-en une sur le site de gestion (Clés API et outil).");

const REFUSALS: Record<RefusalReason, (right: Right | null) => ApiError> = {
    revoked: () => Errors.unauthorized("API_KEY_REVOKED", "Cette clé API a été révoquée : crée-en une nouvelle sur le site de gestion."),
    expired: () => Errors.unauthorized("API_KEY_EXPIRED", "Cette clé API a expiré : crée-en une nouvelle sur le site de gestion."),
    role: () => Errors.forbidden("API_KEY_OWNER_NOT_ADMIN", "Le compte de cette clé n'est plus administrateur : la clé ne sert plus."),
    right: (right) =>
        new ApiError(403, "API_KEY_RIGHT_MISSING", "Cette clé API n'a pas le droit demandé par cette action.", { right }),
};

/**
 * A refused use: the answer, and the Journal — at most one entry per key and per reason per hour (the row of
 * api_key_refusals is written again only when its last entry is an hour old).
 */
async function refuse(ctx: Ctx, k: KeyRow, owner: { username: string }, reason: RefusalReason, right: Right | null): Promise<never> {
    const now = Date.now();
    const logged = await ctx.env.DB.prepare(
        `INSERT INTO api_key_refusals (key_id, reason, logged_at) VALUES (?1, ?2, ?3)
         ON CONFLICT (key_id, reason) DO UPDATE SET logged_at = excluded.logged_at WHERE api_key_refusals.logged_at <= ?4
         RETURNING key_id`,
    )
        .bind(k.id, reason, new Date(now).toISOString(), new Date(now - REFUSAL_LOG_MS).toISOString())
        .first<{ key_id: string }>();
    if (logged)
        await audit(ctx, k.player_id, "admin_key_refused", {
            by_username: owner.username,
            key: { ...journalKey({ id: k.id, name: k.name, last4: k.last4, rights: parseRights(k.rights) }), ...(right ? { right } : {}) },
            reason,
        });
    throw REFUSALS[reason](right);
}

/**
 * The key of the request, re-checked as a cookie session would be, holding `right` (null: any key that still
 * works, for GET /site/keys/me). The answer is the site's SiteAuth, with `key` set: every route then runs the
 * same code for a key and for a cookie.
 */
export async function requireKey(ctx: Ctx, right: Right | null): Promise<SiteAuth> {
    const m = BEARER_KEY_RE.exec(ctx.request.headers.get("authorization") ?? "");
    const ipBucket = "ip:" + ctx.ip;
    await assertUnderLimit(ctx, RULES.apiKeyBad, ipBucket);
    const token = m?.[1] ?? "";
    if (!KEY_RE.test(token)) {
        await countFailure(ctx, RULES.apiKeyBad, ipBucket);
        throw invalidKey();
    }
    const db = ctx.env.DB;
    const row = await db
        .prepare(
            `SELECT k.id AS k_id, k.player_id AS k_player_id, k.name AS k_name, k.key_hash AS k_key_hash, k.last4 AS k_last4,
                    k.rights AS k_rights, k.created_at AS k_created_at, k.expires_at AS k_expires_at,
                    k.last_used_at AS k_last_used_at, k.revoked_at AS k_revoked_at, p.*
             FROM api_keys k JOIN players p ON p.id = k.player_id WHERE k.key_hash = ?1`,
        )
        .bind(await sha256Hex(token))
        .first<Record<string, unknown>>();
    if (!row) {
        await countFailure(ctx, RULES.apiKeyBad, ipBucket);
        throw invalidKey();
    }
    const k: KeyRow = {
        id: row.k_id as string,
        player_id: row.k_player_id as string,
        name: row.k_name as string,
        key_hash: row.k_key_hash as string,
        last4: row.k_last4 as string,
        rights: row.k_rights as string,
        created_at: row.k_created_at as string,
        expires_at: row.k_expires_at as string,
        last_used_at: (row.k_last_used_at as string | null) ?? null,
        revoked_at: (row.k_revoked_at as string | null) ?? null,
    };
    const player = Object.fromEntries(Object.entries(row).filter(([name]) => !name.startsWith("k_"))) as unknown as PlayerRow;
    // Every call of a key counts, a refused one too: a script looping on a revoked key is stopped all the same.
    await rateLimit(ctx, RULES.apiKey, "key:" + k.id);
    const now = nowIso();
    if (k.revoked_at) return refuse(ctx, k, player, "revoked", right);
    if (k.expires_at <= now) return refuse(ctx, k, player, "expired", right);
    const allowed = rightsOfRole(player);
    if (!allowed.length) return refuse(ctx, k, player, "role", right);
    const rights = parseRights(k.rights).filter((r) => allowed.includes(r));
    if (right && !rights.includes(right)) return refuse(ctx, k, player, "right", right);
    if (!k.last_used_at || Date.parse(k.last_used_at) <= Date.now() - LAST_USED_STEP_MS)
        await db.prepare("UPDATE api_keys SET last_used_at = ?2 WHERE id = ?1").bind(k.id, now).run();
    return {
        player,
        sessionHash: "key:" + k.id,
        expiresAt: k.expires_at,
        key: { id: k.id, name: k.name, last4: k.last4, rights, expiresAt: k.expires_at },
    };
}

// ------------------------------------------------------------------ the site's page « Clés API et outil »

/** GET /site/keys — the account's keys (active and expired; a revoked key is gone from the list, kept in the Journal). */
export async function list(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    const rows = await ctx.env.DB.prepare("SELECT * FROM api_keys WHERE player_id = ?1 AND revoked_at IS NULL ORDER BY created_at DESC, id")
        .bind(auth.player.id)
        .all<KeyRow>();
    const now = nowIso();
    return json(ctx, {
        keys: rows.results.map((k) => keyJson(k, now)),
        rights: RIGHTS,
        rights_allowed: rightsOfRole(auth.player),
        expiries: EXPIRIES,
        max: KEYS_MAX,
        name_max: NAME_MAX,
    });
}

/**
 * POST /site/keys {name, rights, expires_in_days} — a new key for the account: the key itself is in this answer
 * only (`key`), never again. A right the role does not allow is refused. Journal: admin_key_created.
 */
export async function create(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.apiKeyCreate, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 2048);
    const v = new Validator(body, ["name", "rights", "expires_in_days"]);
    const name = v.str("name", { min: 1, max: NAME_MAX, trim: true });
    const days = v.int("expires_in_days", { min: 1, max: 366 });
    if (days !== undefined && !(EXPIRIES as readonly number[]).includes(days)) v.fail("expires_in_days", `valeur attendue : ${EXPIRIES.join(", ")}`);
    const raw = body.rights;
    let rights: Right[] = [];
    if (!Array.isArray(raw) || raw.length === 0 || raw.length > RIGHTS.length) v.fail("rights", "liste de droits attendue (au moins un)");
    else if (raw.some((r) => typeof r !== "string" || !(RIGHTS as readonly string[]).includes(r))) v.fail("rights", `valeurs attendues : ${RIGHTS.join(", ")}`);
    else if (new Set(raw).size !== raw.length) v.fail("rights", "droit en double");
    else rights = RIGHTS.filter((r) => raw.includes(r));
    v.done();
    const allowed = rightsOfRole(auth.player);
    const refused = rights.filter((r) => !allowed.includes(r));
    if (refused.length) throw new ApiError(403, "API_KEY_RIGHT_NOT_ALLOWED", "Ton rôle d'administrateur ne permet pas ce droit : une clé ne fait jamais plus que son rôle.", { rights: refused });
    const db = ctx.env.DB;
    const now = Date.now();
    const created = new Date(now).toISOString();
    const expires = new Date(now + days! * 86400 * 1000).toISOString();
    const key = "cpk_" + toBase64Url(randomBytes(32));
    const id = crypto.randomUUID();
    const r = await db
        .prepare(
            `INSERT INTO api_keys (id, player_id, name, key_hash, last4, rights, created_at, expires_at)
             SELECT ?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8
             WHERE (SELECT COUNT(*) FROM api_keys WHERE player_id = ?2 AND revoked_at IS NULL AND expires_at > ?7) < ?9`,
        )
        .bind(id, auth.player.id, name, await sha256Hex(key), key.slice(-4), JSON.stringify(rights), created, expires, KEYS_MAX)
        .run();
    if (!r.meta.changes) throw Errors.conflict("API_KEYS_FULL", `Tu as déjà ${KEYS_MAX} clés actives : révoques-en une avant d'en créer une autre.`, { max: KEYS_MAX });
    const row: KeyRow = { id, player_id: auth.player.id, name: name!, key_hash: "", last4: key.slice(-4), rights: JSON.stringify(rights), created_at: created, expires_at: expires, last_used_at: null, revoked_at: null };
    await audit(ctx, auth.player.id, "admin_key_created", { by_username: auth.player.username, key: journalKey({ id, name: name!, last4: row.last4, rights, expiresAt: expires }) });
    return json(ctx, { key, api_key: keyJson(row) }, { status: 201 });
}

/** POST /site/keys/revoke {id} — one of the account's keys stops working at once. Journal: admin_key_revoked. */
export async function revoke(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const v = new Validator(await readJsonObject(ctx, 1024), ["id"]);
    const id = v.str("id", { min: 36, max: 36, pattern: ID_RE });
    v.done();
    const db = ctx.env.DB;
    const k = await db.prepare("SELECT * FROM api_keys WHERE id = ?1 AND player_id = ?2").bind(id, auth.player.id).first<KeyRow>();
    if (!k || k.revoked_at) throw Errors.notFound("API_KEY_NOT_FOUND", "Clé introuvable (déjà révoquée ?).");
    const now = nowIso();
    const r = await db.prepare("UPDATE api_keys SET revoked_at = ?2 WHERE id = ?1 AND revoked_at IS NULL").bind(id, now).run();
    if (!r.meta.changes) throw Errors.notFound("API_KEY_NOT_FOUND", "Clé introuvable (déjà révoquée ?).");
    await audit(ctx, auth.player.id, "admin_key_revoked", {
        by_username: auth.player.username,
        key: journalKey({ id: k.id, name: k.name, last4: k.last4, rights: parseRights(k.rights), expiresAt: k.expires_at }),
    });
    return json(ctx, { revoked: keyJson({ ...k, revoked_at: now }, now) });
}

/**
 * GET /site/keys/me — with a key only (`cosmic-assets login` checks it): its name, rights, expiry, its owner and the
 * server. Never the key.
 */
export async function me(ctx: Ctx, auth: SiteAuth, server: unknown): Promise<Response> {
    const k = auth.key!;
    return json(ctx, {
        key: { id: k.id, name: k.name, last4: k.last4, masked: `cpk_••••${k.last4}`, rights: k.rights, expires_at: k.expiresAt },
        player: { id: auth.player.id, username: auth.player.username },
        server,
    });
}

/** Keys revoked or expired a month ago, and their refusal marks (the daily maintenance). */
export function pruneStatements(db: D1Database, now: number): D1PreparedStatement[] {
    const monthAgo = new Date(now - 30 * 86400 * 1000).toISOString();
    return [db.prepare("DELETE FROM api_keys WHERE (revoked_at IS NOT NULL AND revoked_at < ?1) OR expires_at < ?1").bind(monthAgo)];
}
