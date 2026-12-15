// Événements (2.165, migration 0342, docs/online/EVENTS.md): events scheduled from the site de gestion (« Événements »)
// and read by the game with GET /events, with no new game release:
//   - « Pluie d'étoiles » (star_shower): shooting stars in the levels' skies, the companion's lumen ×2 (the game);
//   - « Week-end bonus » (bonus_weekend): lumen ×2 (the game) and/or the challenges ×2 toward the rewards of the
//     challenges (reward_multiplier, applied HERE: challengeRewards.ts counts a challenge whose verified run was
//     received during the event `reward_multiplier` times; only server timestamps and verified runs);
//   - « Fête saisonnière » (festival): an ambiance (snow, shadows, fireworks) and optionally an EXISTING cosmetic of
//     the catalogue, won (player_won_rewards « event:<id> », like a gift) by a player with a verified campaign run
//     received during the event; kept for good.
// An event stopped early ends at its stopped_at (gone from GET /events); one that has not started may be deleted.

import { audit } from "./auth";
import cosmeticCatalog from "./cosmeticCatalog.json";
import { prizeItem } from "./challengeRewards";
import { ApiError, Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";
import { UUID_RE, Validator } from "./validate";

export const EVENT_KINDS = ["star_shower", "bonus_weekend", "festival"] as const;
export const AMBIANCES = ["", "shooting_stars", "snow", "shadows", "fireworks"] as const;
export const TITLE_MAX = 60;
export const BODY_MAX = 240;
export const MAX_DAYS = 31;
export const MULTIPLIER_MAX = 3;
const DAY_MS = 86400 * 1000;
/** GET /events: the events going on and those starting within this many days. */
const UPCOMING_DAYS = 7;
/** The site's list: the events ended within this many days. */
const PAST_DAYS = 30;
/** What new Date().toISOString() writes (the server's own dates compare as text). */
const ISO_RE = /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:\.\d{3})?Z$/;
const FIELDS = ["kind", "title_fr", "title_en", "body_fr", "body_en", "starts_at", "ends_at", "lumen_multiplier", "reward_multiplier", "ambiance", "reward_cosmetic"];

export interface LiveEventRow {
    id: string;
    kind: string;
    title_fr: string;
    title_en: string;
    body_fr: string;
    body_en: string;
    starts_at: string;
    ends_at: string;
    lumen_multiplier: number;
    reward_multiplier: number;
    ambiance: string;
    reward_cosmetic: string | null;
    stopped_at: string | null;
    created_by: string | null;
    created_at: string;
    updated_at: string;
}

/** The game's contract (GET /events): the French texts as `title` / `body`, the English beside them (empty: French). */
function publicJson(r: LiveEventRow) {
    return {
        id: r.id,
        kind: r.kind,
        title: r.title_fr,
        title_en: r.title_en,
        body: r.body_fr,
        body_en: r.body_en,
        starts_at: r.starts_at,
        ends_at: r.ends_at,
        lumen_multiplier: r.lumen_multiplier,
        reward_multiplier: r.reward_multiplier,
        ambiance: r.ambiance,
        reward_cosmetic: r.reward_cosmetic,
    };
}

/** GET /events (no account, cached at the edge): `{now, events}`, not stopped, ending after now, starting within 7 days. */
export async function publicList(ctx: Ctx): Promise<Response> {
    const now = Date.now();
    const rows = await ctx.env.DB.prepare("SELECT * FROM live_events WHERE stopped_at IS NULL AND ends_at > ?1 AND starts_at < ?2 ORDER BY starts_at, id")
        .bind(new Date(now).toISOString(), new Date(now + UPCOMING_DAYS * DAY_MS).toISOString())
        .all<LiveEventRow>();
    return json(ctx, { now: new Date(now).toISOString(), events: rows.results.map(publicJson) });
}

/**
 * The cosmetics of the festivals for `playerId`: each event's reward_cosmetic once the player has a VERIFIED campaign
 * run (records) received during that event, written like the other won rewards (INSERT OR IGNORE: never twice, never
 * taken back). Called where the rewards are read (GET /players/me/rewards) and where what may be worn is decided.
 */
export async function grantEventRewards(ctx: Ctx, playerId: string): Promise<void> {
    await ctx.env.DB.prepare(
        `INSERT OR IGNORE INTO player_won_rewards (player_id, challenge_id, reward_kind, reward_ref, granted_at)
         SELECT p.id, 'event:' || e.id, 'item', e.reward_cosmetic, ?2
         FROM live_events e JOIN players p ON p.id = ?1 AND p.account_status = 'active'
         WHERE e.reward_cosmetic IS NOT NULL AND e.starts_at <= ?2
           AND EXISTS (SELECT 1 FROM records r WHERE r.player_id = ?1 AND r.verification_status = 'VERIFIED'
                       AND r.created_at >= e.starts_at AND r.created_at < COALESCE(e.stopped_at, e.ends_at))`,
    )
        .bind(playerId, nowIso())
        .run();
}

// ------------------------------------------------------------------ the site (« Événements »)

type State = "upcoming" | "active" | "ended" | "stopped";
const stateOf = (r: LiveEventRow, now: string): State => (r.stopped_at ? "stopped" : r.ends_at <= now ? "ended" : r.starts_at > now ? "upcoming" : "active");

function siteJson(r: LiveEventRow & { created_by_username?: string | null }, now: string) {
    const item = r.reward_cosmetic ? prizeItem(r.reward_cosmetic) : null;
    return {
        ...publicJson(r),
        title_fr: r.title_fr,
        body_fr: r.body_fr,
        stopped_at: r.stopped_at,
        state: stateOf(r, now),
        reward: item ? { id: item.id, category: item.category, name: item.name } : null,
        created_by: r.created_by ? { id: r.created_by, username: r.created_by_username ?? null } : null,
        created_at: r.created_at,
        updated_at: r.updated_at,
    };
}

/** The cosmetics an event may give: every item of the catalogue but a category's default. */
const REWARD_CHOICES = (cosmeticCatalog as unknown as { items: { id: string; category: string; name: string; default?: boolean }[] }).items
    .filter((i) => !i.default)
    .map((i) => ({ id: i.id, category: i.category, name: i.name }));

/** GET /site/events — the events going on or to come, and those ended within 30 days; what a form may choose. */
export async function siteList(ctx: Ctx): Promise<Response> {
    const now = nowIso();
    const rows = await ctx.env.DB.prepare(
        `SELECT e.*, p.username AS created_by_username FROM live_events e LEFT JOIN players p ON p.id = e.created_by
         WHERE COALESCE(e.stopped_at, e.ends_at) > ?1 ORDER BY e.starts_at DESC, e.id`,
    )
        .bind(new Date(Date.now() - PAST_DAYS * DAY_MS).toISOString())
        .all<LiveEventRow & { created_by_username: string | null }>();
    return json(ctx, {
        now,
        events: rows.results.map((r) => siteJson(r, now)),
        kinds: EVENT_KINDS,
        ambiances: AMBIANCES,
        cosmetics: REWARD_CHOICES,
        limits: { title_max: TITLE_MAX, body_max: BODY_MAX, max_days: MAX_DAYS, multiplier_max: MULTIPLIER_MAX, past_days: PAST_DAYS },
    });
}

/** A date of the body: ISO UTC as toISOString() writes it, a real day and time; its milliseconds. */
function dateOf(v: Validator, field: string): number | undefined {
    const s = v.str(field, { min: 20, max: 24, pattern: ISO_RE });
    if (s === undefined) return undefined;
    const ms = Date.parse(s);
    // 2026-02-30T… would roll over to March: refused.
    if (!Number.isFinite(ms) || new Date(ms).toISOString().slice(0, 19) !== s.slice(0, 19)) {
        v.fail(field, "date invalide");
        return undefined;
    }
    return ms;
}

interface EventFields {
    kind: string;
    title_fr: string;
    title_en: string;
    body_fr: string;
    body_en: string;
    starts: number;
    ends: number;
    lumen_multiplier: number;
    reward_multiplier: number;
    ambiance: string;
    reward_cosmetic: string | null;
}

/** Every field checked (nothing trusted): the kind, the texts, ISO UTC dates, the multipliers, the ambiance, the reward. */
function readFields(body: Record<string, unknown>): EventFields {
    const v = new Validator(body, FIELDS);
    const kind = v.oneOf("kind", EVENT_KINDS);
    const title_fr = v.str("title_fr", { min: 1, max: TITLE_MAX, trim: true });
    const title_en = v.str("title_en", { max: TITLE_MAX, trim: true, optional: true }) ?? "";
    const body_fr = v.str("body_fr", { max: BODY_MAX, trim: true, optional: true }) ?? "";
    const body_en = v.str("body_en", { max: BODY_MAX, trim: true, optional: true }) ?? "";
    const starts = dateOf(v, "starts_at");
    const ends = dateOf(v, "ends_at");
    const lumen = v.int("lumen_multiplier", { min: 1, max: MULTIPLIER_MAX });
    const reward = v.int("reward_multiplier", { min: 1, max: MULTIPLIER_MAX });
    const ambiance = v.oneOf("ambiance", AMBIANCES);
    const cosmetic = v.str("reward_cosmetic", { min: 1, max: 64, optional: true }) ?? null;
    if (cosmetic !== null && !prizeItem(cosmetic)) v.fail("reward_cosmetic", "cosmétique inconnu du catalogue (ou élément par défaut)");
    v.done();
    return {
        kind: kind!,
        title_fr: title_fr!,
        title_en,
        body_fr,
        body_en,
        starts: starts!,
        ends: ends!,
        lumen_multiplier: lumen!,
        reward_multiplier: reward!,
        ambiance: ambiance!,
        reward_cosmetic: cosmetic,
    };
}

/** The dates once the start is known: after now, after the start, 31 days at most. */
function checkDates(starts: number, ends: number, now: number): void {
    if (ends <= now) throw new ApiError(400, "EVENT_ALREADY_OVER", "La fin de l'événement est déjà passée.");
    if (ends <= starts) throw new ApiError(400, "EVENT_ENDS_BEFORE_START", "La fin de l'événement doit venir après son début.");
    if (ends - starts > MAX_DAYS * DAY_MS) throw new ApiError(400, "EVENT_TOO_LONG", `Un événement dure ${MAX_DAYS} jours au plus.`, { max_days: MAX_DAYS });
}

const eventNotFound = () => Errors.notFound("EVENT_NOT_FOUND", "Événement introuvable.");

async function eventOf(ctx: Ctx): Promise<LiveEventRow> {
    const id = ctx.params.id ?? "";
    if (!UUID_RE.test(id)) throw eventNotFound();
    const row = await ctx.env.DB.prepare("SELECT * FROM live_events WHERE id = ?1").bind(id).first<LiveEventRow>();
    if (!row) throw eventNotFound();
    return row;
}

const journalEvent = (r: Pick<LiveEventRow, "id" | "kind" | "title_fr" | "starts_at" | "ends_at" | "stopped_at">) => ({
    id: r.id,
    kind: r.kind,
    title: r.title_fr,
    starts_at: r.starts_at,
    ends_at: r.ends_at,
    stopped_at: r.stopped_at,
});

async function journal(ctx: Ctx, auth: SiteAuth, action: string, r: LiveEventRow): Promise<void> {
    await audit(ctx, auth.player.id, action, { by_username: auth.player.username, event: journalEvent(r) });
}

async function answer(ctx: Ctx, id: string, status = 200): Promise<Response> {
    const row = await ctx.env.DB.prepare("SELECT e.*, p.username AS created_by_username FROM live_events e LEFT JOIN players p ON p.id = e.created_by WHERE e.id = ?1")
        .bind(id)
        .first<LiveEventRow & { created_by_username: string | null }>();
    return json(ctx, { event: siteJson(row!, nowIso()) }, { status });
}

/**
 * POST /site/events — a new event. A start already passed becomes « now » (nothing counts before it is created).
 * Journal: admin_event_created.
 */
export async function siteCreate(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const f = readFields(await readJsonObject(ctx, 4096));
    const now = Date.now();
    const starts = Math.max(f.starts, now);
    checkDates(starts, f.ends, now);
    const id = crypto.randomUUID();
    const at = new Date(now).toISOString();
    const row: LiveEventRow = {
        id,
        kind: f.kind,
        title_fr: f.title_fr,
        title_en: f.title_en,
        body_fr: f.body_fr,
        body_en: f.body_en,
        starts_at: new Date(starts).toISOString(),
        ends_at: new Date(f.ends).toISOString(),
        lumen_multiplier: f.lumen_multiplier,
        reward_multiplier: f.reward_multiplier,
        ambiance: f.ambiance,
        reward_cosmetic: f.reward_cosmetic,
        stopped_at: null,
        created_by: auth.player.id,
        created_at: at,
        updated_at: at,
    };
    await ctx.env.DB.prepare(
        `INSERT INTO live_events (id, kind, title_fr, title_en, body_fr, body_en, starts_at, ends_at, lumen_multiplier, reward_multiplier, ambiance,
           reward_cosmetic, stopped_at, created_by, created_at, updated_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, NULL, ?13, ?14, ?14)`,
    )
        .bind(id, row.kind, row.title_fr, row.title_en, row.body_fr, row.body_en, row.starts_at, row.ends_at, row.lumen_multiplier, row.reward_multiplier, row.ambiance, row.reward_cosmetic, row.created_by, at)
        .run();
    await journal(ctx, auth, "admin_event_created", row);
    return answer(ctx, id, 201);
}

/**
 * PUT /site/events/{id} — every field of an event that has not ended (nor been stopped). Once started, its start no
 * longer changes (the same `starts_at` must be sent). Journal: admin_event_updated.
 */
export async function siteUpdate(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const cur = await eventOf(ctx);
    const f = readFields(await readJsonObject(ctx, 4096));
    const now = Date.now();
    const nowS = new Date(now).toISOString();
    if (cur.stopped_at || cur.ends_at <= nowS) throw Errors.conflict("EVENT_ENDED", "Cet événement est terminé : il ne se modifie plus.");
    const started = cur.starts_at <= nowS;
    if (started && f.starts !== Date.parse(cur.starts_at)) throw Errors.conflict("EVENT_START_LOCKED", "Cet événement a déjà commencé : son début ne change plus.");
    const starts = started ? f.starts : Math.max(f.starts, now);
    checkDates(starts, f.ends, now);
    const row: LiveEventRow = {
        ...cur,
        kind: f.kind,
        title_fr: f.title_fr,
        title_en: f.title_en,
        body_fr: f.body_fr,
        body_en: f.body_en,
        starts_at: new Date(starts).toISOString(),
        ends_at: new Date(f.ends).toISOString(),
        lumen_multiplier: f.lumen_multiplier,
        reward_multiplier: f.reward_multiplier,
        ambiance: f.ambiance,
        reward_cosmetic: f.reward_cosmetic,
        updated_at: nowS,
    };
    const r = await ctx.env.DB.prepare(
        `UPDATE live_events SET kind = ?2, title_fr = ?3, title_en = ?4, body_fr = ?5, body_en = ?6, starts_at = ?7, ends_at = ?8, lumen_multiplier = ?9,
           reward_multiplier = ?10, ambiance = ?11, reward_cosmetic = ?12, updated_at = ?13
         WHERE id = ?1 AND stopped_at IS NULL AND ends_at > ?13 AND starts_at = ?14`,
    )
        .bind(cur.id, row.kind, row.title_fr, row.title_en, row.body_fr, row.body_en, row.starts_at, row.ends_at, row.lumen_multiplier, row.reward_multiplier, row.ambiance, row.reward_cosmetic, nowS, cur.starts_at)
        .run();
    if (!r.meta.changes) throw Errors.conflict("EVENT_CHANGED", "Cet événement vient de changer : recharge la page.");
    await journal(ctx, auth, "admin_event_updated", row);
    return answer(ctx, cur.id);
}

/** POST /site/events/{id}/stop — « Arrêter maintenant »: an event going on ends now. Journal: admin_event_stopped. */
export async function siteStop(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const cur = await eventOf(ctx);
    const now = nowIso();
    const r = await ctx.env.DB.prepare("UPDATE live_events SET stopped_at = ?2, updated_at = ?2 WHERE id = ?1 AND stopped_at IS NULL AND starts_at <= ?2 AND ends_at > ?2")
        .bind(cur.id, now)
        .run();
    if (!r.meta.changes) throw Errors.conflict("EVENT_NOT_ACTIVE", "Seul un événement en cours peut être arrêté (un événement à venir se supprime).");
    await journal(ctx, auth, "admin_event_stopped", { ...cur, stopped_at: now });
    return answer(ctx, cur.id);
}

/** DELETE /site/events/{id} — an event that has not started yet. Journal: admin_event_deleted. */
export async function siteDelete(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const cur = await eventOf(ctx);
    const r = await ctx.env.DB.prepare("DELETE FROM live_events WHERE id = ?1 AND starts_at > ?2").bind(cur.id, nowIso()).run();
    if (!r.meta.changes) throw Errors.conflict("EVENT_STARTED", "Cet événement a déjà commencé : il ne se supprime plus, il s'arrête.");
    await journal(ctx, auth, "admin_event_deleted", cur);
    return json(ctx, { deleted: cur.id });
}
