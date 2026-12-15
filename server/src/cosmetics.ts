// What a player wears online (2.23), chosen in the game's Collection: the avatar frame and the
// title follow them on their profile and in the leaderboards, the suit on their profile and
// their ghosts. The server never trusts the game: each id must exist in its own catalogue
// (src/cosmeticCatalog.json, generated from the game's data) and be unlocked by the
// achievements the player declared (player_achievements) or, from 2.35, by the challenge
// results this server verified itself (challenge_runs, challengeRewards.ts: never the game's
// word), or (2.43) won as the reward of one challenge (player_won_rewards). From 2.43 a title
// may also be one an administrator created on the server ("srv:<id>"), worn only by the
// players who won it, and a suit one created in ADMINISTRATION › Créations ("srvsuit:<id>",
// creations.ts), worn the same way; 2.59, a trail ("srvtrail:<id>"), an avatar frame
// ("srvframe:<id>") or a victory effect ("srvvictory:<id>") created there too. Anything else
// becomes the category's default before it is stored; names shown are always the catalogue's
// (or the server title's or creation's). A creation's look is its reference: the games draw it
// from its colours and style (GET /creations).
import achievementCatalog from "./achievementCatalog.json";
import catalog from "./cosmeticCatalog.json";
import {
    challengeRewardProgress,
    resultsMet,
    creationOfRef,
    creationRef,
    streakMet,
    titleIdOf,
    type CreationKind,
    wonRewards,
    type ChallengeRewardProgress,
    type ResultsCondition,
    type StreakCondition,
    type WonRewards,
} from "./challengeRewards";
import { requireAuth } from "./auth";
import { grantEventRewards } from "./liveEvents";
import { json, nowIso, readJsonObject, type Bindings, type Ctx } from "./http";
import { rateLimit, RULES } from "./ratelimit";
import { Validator } from "./validate";

export const COSMETIC_CATEGORIES = ["suit", "trail", "frame", "title", "victory"] as const;
export type CosmeticCategory = (typeof COSMETIC_CATEGORIES)[number];

export interface CosmeticItem {
    id: string;
    category: string;
    look: string;
    name: string;
    default?: boolean;
    stars?: number | "all";
    achievement?: string;
    /** 2.35: challenges with a verified run at a tier or better. */
    challenge?: ResultsCondition;
    /** 2.35: periods in a row with a verified run received in time. */
    challengeStreak?: StreakCondition;
    /** 2.68: a reward of the clan raids: only once granted and claimed (player_won_rewards). */
    raid?: string;
}

const ITEMS: CosmeticItem[] = (catalog as unknown as { items: CosmeticItem[] }).items;
const BY_ID = new Map(ITEMS.map((i) => [i.id, i]));
const DEFAULTS = new Map(ITEMS.filter((i) => i.default).map((i) => [i.category, i]));
/** Every star of the server's achievement catalogue (« Constellation »). */
const ALL_STARS = Object.values((achievementCatalog as { stars: Record<string, number> }).stars).reduce((s, v) => s + v, 0);
/** An item of the catalogue, (2.43) a title created on the server, or a creation of the server (a suit; 2.59 a trail, a frame, a victory effect). */
const ID_RE = /^(?:[a-z0-9_]{1,64}|srv:[1-9][0-9]{0,9}|srv(?:suit|trail|frame|victory):[1-9][0-9]{0,9})$/;

export type Equipped = Record<CosmeticCategory, string>;

/**
 * What unlocks the rewards: the declared achievements (their stars, counted by the server, and
 * their ids) and the challenge results the server verified (none known: those stay locked).
 */
export interface CosmeticProgress {
    stars: number;
    ids: Set<string>;
    challenges?: ChallengeRewardProgress;
    /** 2.43: the rewards of single challenges won (never taken back). */
    won?: WonRewards;
}

export function defaultItem(category: CosmeticCategory): CosmeticItem {
    return DEFAULTS.get(category)!;
}

export function unlocked(item: CosmeticItem, p: CosmeticProgress): boolean {
    if (item.default) return true;
    if (p.won?.items.has(item.id)) return true;
    if (item.raid) return false; // 2.68: claimed raid rewards only (won above)
    if (item.achievement) return p.ids.has(item.achievement);
    if (item.challenge) return !!p.challenges && resultsMet(p.challenges, item.challenge);
    if (item.challengeStreak) return !!p.challenges && streakMet(p.challenges, item.challengeStreak);
    if (item.stars === "all") return ALL_STARS > 0 && p.stars >= ALL_STARS;
    return p.stars >= (item.stars ?? Number.MAX_SAFE_INTEGER);
}

/** The item a category shows: the id if known in this category, else the default. */
function shown(category: CosmeticCategory, id: string | null | undefined): CosmeticItem {
    const i = id ? BY_ID.get(id) : undefined;
    return i && i.category === category ? i : defaultItem(category);
}

/** What may be worn: unknown (newer game) or locked ids give way to the default. */
export function effective(wanted: Partial<Record<CosmeticCategory, string>>, p: CosmeticProgress): Equipped {
    const out = {} as Equipped;
    for (const c of COSMETIC_CATEGORIES) {
        const i = wanted[c] ? BY_ID.get(wanted[c]!) : undefined;
        out[c] = i && i.category === c && unlocked(i, p) ? i.id : defaultItem(c).id;
        // 2.43: a server title, only when won; a creation of the server (a suit; 2.59 a trail, a
        // frame, a victory effect) the same way, and only in its own category.
        if (c === "title" && titleIdOf(wanted.title) !== null && p.won?.titles.has(wanted.title!)) out.title = wanted.title!;
        const made = creationOfRef(wanted[c]);
        if (made && made.kind === c && (c === "suit" ? p.won?.suits : p.won?.looks)?.has(wanted[c]!)) out[c] = wanted[c]!;
    }
    return out;
}

export async function progressOf(ctx: Ctx, playerId: string): Promise<CosmeticProgress> {
    const r = await ctx.env.DB.prepare("SELECT ids, stars FROM player_achievements WHERE player_id = ?1").bind(playerId).first<{ ids: string; stars: number }>();
    let ids: unknown = [];
    try {
        ids = JSON.parse(r?.ids ?? "[]");
    } catch {
        ids = [];
    }
    return {
        stars: r?.stars ?? 0,
        ids: new Set(Array.isArray(ids) ? ids.filter((v): v is string => typeof v === "string") : []),
        challenges: await challengeRewardProgress(ctx, playerId),
        // 2.165: a festival's cosmetic, once a verified campaign run was received during it (liveEvents.ts).
        won: await grantEventRewards(ctx, playerId).then(() => wonRewards(ctx, playerId)),
    };
}

/** A title created on the server ("srv:<id>"), worn: its text and its colour. */
export interface ServerTitleLook {
    id: string;
    text: string;
    color: string;
}

/** The server titles among `refs` ("srv:<id>"; anything else ignored), by reference. */
export async function serverTitles(ctx: Ctx, refs: Iterable<string | null | undefined>): Promise<Map<string, ServerTitleLook>> {
    const ids = [...new Set([...refs].map(titleIdOf).filter((i): i is number => i !== null))];
    const out = new Map<string, ServerTitleLook>();
    if (ids.length === 0) return out;
    const rows = await ctx.env.DB.prepare("SELECT id, text, color FROM server_titles WHERE id IN (SELECT value FROM json_each(?1))")
        .bind(JSON.stringify(ids))
        .all<{ id: number; text: string; color: string }>();
    for (const r of rows.results) out.set(`srv:${r.id}`, { id: `srv:${r.id}`, text: r.text, color: r.color });
    return out;
}

/**
 * A creation of the server (ADMINISTRATION › Créations: a suit "srvsuit:<id>"; 2.59 a trail
 * "srvtrail:<id>", a frame "srvframe:<id>", a victory effect "srvvictory:<id>"), worn: its name.
 */
export interface ServerCreationLook {
    id: string;
    kind: CreationKind;
    name: string;
}

/** The creations of the server among `refs` (anything else ignored; a reference of the wrong kind too), by reference. */
export async function serverCreations(ctx: Ctx, refs: Iterable<string | null | undefined>): Promise<Map<string, ServerCreationLook>> {
    const wanted = new Set([...refs].filter((r): r is string => !!r && creationOfRef(r) !== null));
    const out = new Map<string, ServerCreationLook>();
    if (wanted.size === 0) return out;
    const ids = [...new Set([...wanted].map((r) => creationOfRef(r)!.id))];
    const rows = await ctx.env.DB.prepare("SELECT id, kind, name FROM creations WHERE id IN (SELECT value FROM json_each(?1))")
        .bind(JSON.stringify(ids))
        .all<{ id: number; kind: CreationKind; name: string }>();
    for (const r of rows.results) {
        const ref = creationRef(r.kind, r.id);
        if (wanted.has(ref)) out.set(ref, { id: ref, kind: r.kind, name: r.name });
    }
    return out;
}

type StoredRow = Record<CosmeticCategory, string>;

async function stored(ctx: Ctx, playerId: string): Promise<StoredRow | null> {
    return ctx.env.DB.prepare("SELECT suit, trail, frame, title, victory FROM player_cosmetics WHERE player_id = ?1").bind(playerId).first<StoredRow>();
}

async function store(ctx: Ctx, playerId: string, e: Equipped): Promise<void> {
    await ctx.env.DB.prepare(
        `INSERT INTO player_cosmetics (player_id, suit, trail, frame, title, victory, updated_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)
         ON CONFLICT (player_id) DO UPDATE SET suit = excluded.suit, trail = excluded.trail, frame = excluded.frame,
           title = excluded.title, victory = excluded.victory, updated_at = excluded.updated_at`,
    )
        .bind(playerId, e.suit, e.trail, e.frame, e.title, e.victory, nowIso())
        .run();
}

/**
 * {suit: {id, look, name}, ...}: what the profile shows (defaults when nothing was sent). A
 * server title (2.43): `{ id: "srv:<n>", look: its text, name: its text, color }` (`titles`:
 * the server titles known; one that is not falls back to the default). A creation of the
 * server (a suit; 2.59 a trail, a frame, a victory effect): `{ id: "srv<kind>:<n>", look: the
 * same reference, name }` (its colours and style: GET /creations).
 */
export function cosmeticsJson(
    row: Partial<StoredRow> | null,
    titles: Map<string, ServerTitleLook> = new Map(),
    creations: Map<string, ServerCreationLook> = new Map(),
) {
    const out = {} as Record<CosmeticCategory, { id: string; look: string; name: string; color?: string }>;
    for (const c of COSMETIC_CATEGORIES) {
        const t = c === "title" ? titles.get(row?.title ?? "") : undefined;
        if (t) {
            out[c] = { id: t.id, look: t.text, name: t.text, color: t.color };
            continue;
        }
        const s = creations.get(row?.[c] ?? "");
        if (s && s.kind === c) {
            out[c] = { id: s.id, look: s.id, name: s.name };
            continue;
        }
        const i = shown(c, row?.[c]);
        out[c] = { id: i.id, look: i.look, name: i.name };
    }
    return out;
}

export async function profileCosmetics(ctx: Ctx, playerId: string) {
    const row = await stored(ctx, playerId);
    return cosmeticsJson(row, await serverTitles(ctx, [row?.title]), await serverCreations(ctx, [row?.suit, row?.trail, row?.frame, row?.victory]));
}

/** PUT /players/me/cosmetics {suit, trail, frame, title, victory}: item ids. */
export async function putCosmetics(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.cosmetics, "player:" + me);
    const body = await readJsonObject(ctx, 1024);
    const v = new Validator(body, COSMETIC_CATEGORIES);
    const wanted: Partial<Record<CosmeticCategory, string>> = {};
    for (const c of COSMETIC_CATEGORIES) wanted[c] = v.str(c, { min: 1, max: 64, pattern: ID_RE });
    v.done();
    const e = effective(wanted, await progressOf(ctx, me));
    await store(ctx, me, e);
    return json(ctx, { cosmetics: cosmeticsJson(e, await serverTitles(ctx, [e.title]), await serverCreations(ctx, [e.suit, e.trail, e.frame, e.victory])) });
}

/**
 * After the declared achievements changed: what they no longer unlock goes back to the
 * default (never the other way: the game sends its choice again).
 */
export async function revalidateCosmetics(ctx: Ctx, playerId: string): Promise<void> {
    const row = await stored(ctx, playerId);
    if (!row) return;
    const e = effective(row, await progressOf(ctx, playerId));
    if (COSMETIC_CATEGORIES.some((c) => e[c] !== row[c])) await store(ctx, playerId, e);
}

/**
 * In a leaderboard entry's `player`: the look of the frame and the suit (a suit created on the
 * server: its reference "srvsuit:<n>"; 2.59 a frame "srvframe:<n>"), the title (2.43: a server
 * title's colour) and (2.59) the trail, drawn behind the player's ghost (a trail created on the
 * server: "srvtrail:<n>").
 */
export interface BoardCosmetics {
    frame?: string;
    title?: { id: string; name: string; color?: string } | null;
    suit?: string;
    trail?: string;
    /** 2.66: the player's clan tag (shown as [TAG] next to the username), whatever the profile's privacy. */
    clan_tag?: string;
}

/**
 * The leaderboard decorations of some players. A private profile gets no cosmetics (the game
 * then draws the simple frame and no title); its clan tag (2.66) is public, like the clan's page.
 */
export async function boardCosmetics(ctx: Ctx, playerIds: Iterable<string>): Promise<Map<string, BoardCosmetics>> {
    return cosmeticsOf(ctx.env.DB, playerIds);
}

/** 2.146: boardCosmetics from the database alone (a coop room reads its players' suits). */
export async function cosmeticsOf(db: Bindings["DB"], playerIds: Iterable<string>): Promise<Map<string, BoardCosmetics>> {
    const ids = [...new Set(playerIds)];
    const out = new Map<string, BoardCosmetics>();
    for (let at = 0; at < ids.length; at += 90) {
        const chunk = ids.slice(at, at + 90);
        const rows = await db.prepare(
            `SELECT p.id, p.profile_visibility, kc.tag AS clan_tag, c.suit, c.frame, c.title, c.trail, t.text AS title_text, t.color AS title_color,
                    s.id AS server_suit, f.id AS server_frame, tr.id AS server_trail
             FROM players p LEFT JOIN player_cosmetics c ON c.player_id = p.id AND p.profile_visibility <> 'private'
             LEFT JOIN clan_members km ON km.player_id = p.id LEFT JOIN clans kc ON kc.id = km.clan_id
             LEFT JOIN server_titles t ON c.title LIKE 'srv:%' AND t.id = CAST(substr(c.title, 5) AS INTEGER)
             LEFT JOIN creations s ON c.suit LIKE 'srvsuit:%' AND s.kind = 'suit' AND s.id = CAST(substr(c.suit, 9) AS INTEGER)
             LEFT JOIN creations f ON c.frame LIKE 'srvframe:%' AND f.kind = 'frame' AND f.id = CAST(substr(c.frame, 10) AS INTEGER)
             LEFT JOIN creations tr ON c.trail LIKE 'srvtrail:%' AND tr.kind = 'trail' AND tr.id = CAST(substr(c.trail, 10) AS INTEGER)
             WHERE (p.profile_visibility <> 'private' OR kc.tag IS NOT NULL) AND p.id IN (${chunk.map((_, i) => `?${i + 1}`).join(", ")})`,
        )
            .bind(...chunk)
            .all<{
                id: string;
                profile_visibility: string;
                clan_tag: string | null;
                suit: string | null;
                frame: string | null;
                title: string | null;
                trail: string | null;
                title_text: string | null;
                title_color: string | null;
                server_suit: number | null;
                server_frame: number | null;
                server_trail: number | null;
            }>();
        for (const r of rows.results) {
            const clan = r.clan_tag ? { clan_tag: r.clan_tag } : {};
            if (r.profile_visibility === "private") {
                out.set(r.id, clan);
                continue;
            }
            const title = shown("title", r.title);
            out.set(r.id, {
                ...clan,
                // 2.59: a frame created on the server: its reference (drawn from GET /creations).
                frame: r.server_frame && r.frame ? r.frame : shown("frame", r.frame).look,
                // 2.43: a server title shows its text in its colour.
                title:
                    r.title_text && r.title
                        ? { id: r.title, name: r.title_text, color: r.title_color ?? "gold" }
                        : title.default || !title.look
                          ? null
                          : { id: title.id, name: title.name },
                // A suit created on the server: its reference (the games draw it from GET /creations).
                suit: r.server_suit && r.suit ? r.suit : shown("suit", r.suit).look,
                // 2.59: the trail, behind the player's ghost (one created on the server: its reference).
                trail: r.server_trail && r.trail ? r.trail : shown("trail", r.trail).look,
            });
        }
    }
    return out;
}

/** `player` with its decorations when the profile is visible. */
export function withCosmetics<T extends { id: string }>(player: T, decorations: Map<string, BoardCosmetics>): T & Partial<BoardCosmetics> {
    const d = decorations.get(player.id);
    return d ? { ...player, ...d } : player;
}
