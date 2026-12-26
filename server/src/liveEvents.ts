// Événements (2.165, migration 0342, docs/online/EVENTS.md): events scheduled from the site de gestion (« Événements »)
// and read by the game with GET /events, with no new game release:
//   - « Pluie d'étoiles » (star_shower): shooting stars in the levels' skies, the companion's lumen ×2 (the game);
//   - « Week-end bonus » (bonus_weekend): lumen ×2 (the game) and/or the challenges ×2 toward the rewards of the
//     challenges (reward_multiplier, applied HERE: challengeRewards.ts counts a challenge whose verified run was
//     received during the event `reward_multiplier` times; only server timestamps and verified runs);
//   - « Fête saisonnière » (festival): an ambiance (snow, shadows, fireworks) and optionally an EXISTING cosmetic of
//     the catalogue, won (player_won_rewards « event:<id> », like a gift) by a player with a verified campaign run
//     received during the event; kept for good.
// 2.166 (migration 0344):
//   - « Éclipse » (eclipse): ambiance `eclipse` over one campaign planet (`planet`); its optional cosmetic is won with a
//     verified run of a level of that planet received during it;
//   - « Comète rare » (comet): each verified campaign run received during it draws on the server (crypto RNG) a
//     fragment with probability `drop_chance`, `daily_cap` per player and UTC day (of the run's reception) at most, each
//     run (attempt_id) drawn once (live_event_runs); `fragments_needed` fragments win `reward_cosmetic` (required);
//   - « Boss errant » (wandering_boss): a community goal. A verified campaign run carries no damage dealt to a boss (the
//     replay is checked for plausibility, not re-simulated), so a contribution is a VICTORY: one verified run of
//     `level_id` (where `boss` is fought) received during the event; `goal` victories in all, then every player with
//     one wins the cosmetic.
// 2.168 (migration 0347):
//   - « Œuf mystère » (mystery_egg): no cosmetic (reward_cosmetic refused): a player with a verified campaign run received
//     during it wins its egg, a companion of the game (MYSTERY_EGG, docs/COMPANION.md), written like a festival's
//     cosmetic but with reward_kind 'companion' (a game before 2.168 skips that kind, and this kind of event).
//     2.169.1 (migration 0349): `egg_levels` (1 by default) is how many DIFFERENT campaign levels to finish during it (a level finished before
//     the event counts when finished again during it); the player's `contribution` counts those levels.
// The draws, the cosmetics and the eggs are settled when the player's rewards are read (GET /players/me/rewards, what
// may be worn, GET /events/me): the runs counted are those RECEIVED during the event, whenever they are verified.
// An event stopped early ends at its stopped_at (gone from GET /events); one that has not started may be deleted.

import { audit, requireAuth } from "./auth";
import catalogJson from "./challengeCatalog.json";
import type { ChallengeCatalog } from "./challenges";
import cosmeticCatalog from "./cosmeticCatalog.json";
import enemyCatalog from "./enemyCatalog.json";
import { prizeItem } from "./challengeRewards";
import { ApiError, Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";
import { contentStamp } from "./siteEditor";
import { worldStamp } from "./outremondeMonde";
import type { SiteAuth } from "./site";
import { UUID_RE, Validator } from "./validate";

export const EVENT_KINDS = ["star_shower", "bonus_weekend", "festival", "eclipse", "comet", "wandering_boss", "mystery_egg"] as const;
export const AMBIANCES = ["", "shooting_stars", "snow", "shadows", "fireworks", "eclipse"] as const;
/** A comet's settings: its chance per run, its fragments per player and UTC day, the fragments that win its cosmetic. */
export const COMET = {
    drop_chance: { min: 0.01, max: 1, default: 0.2 },
    daily_cap: { min: 1, max: 20, default: 3 },
    fragments_needed: { min: 1, max: 100, default: 10 },
} as const;
/** A wandering boss's goal: victories of the community. */
export const GOAL_MAX = 1_000_000;
/** 2.168: the egg of an « Œuf mystère », a species of the game's companions (game/companion/Companion.cpp). */
export const MYSTERY_EGG = { species: "mirage", name: "Mirage" } as const;
/** 2.169.1: an « Œuf mystère »'s goal, different campaign levels to finish during it (its `egg_levels`; none: 1). */
export const EGG_LEVELS = { min: 1, max: 50, default: 1 } as const;
/** The runs of a comet drawn per call (the rest at the next read). */
const DRAWS_MAX = 100;
export const TITLE_MAX = 60;
export const BODY_MAX = 240;
export const MAX_DAYS = 31;
export const MULTIPLIER_MAX = 3;
const DAY_MS = 86400 * 1000;
/** GET /events: the events going on and those starting within this many days. */
const UPCOMING_DAYS = 7;
/** GET /events/me: the events ended within this many days. */
const MINE_DAYS = 7;
/** The site's list: the events ended within this many days. */
const PAST_DAYS = 30;
/** What new Date().toISOString() writes (the server's own dates compare as text). */
const ISO_RE = /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:\.\d{3})?Z$/;
const FIELDS = ["kind", "title_fr", "title_en", "body_fr", "body_en", "starts_at", "ends_at", "lumen_multiplier", "reward_multiplier", "ambiance", "reward_cosmetic",
    "planet", "drop_chance", "daily_cap", "fragments_needed", "boss", "level_id", "goal", "egg_levels"];
/** The fields of one kind only (2.166). */
const KIND_FIELDS: Record<string, readonly string[]> = {
    eclipse: ["planet"],
    comet: ["drop_chance", "daily_cap", "fragments_needed"],
    wandering_boss: ["boss", "level_id", "goal"],
    mystery_egg: ["egg_levels"],
};

const CAMPAIGN = catalogJson as ChallengeCatalog;
const ENEMY_NAMES = new Map((enemyCatalog as { enemies: { id: string; name: string }[] }).enemies.map((e) => [e.id, e.name]));
/** An eclipse's choices: the planets of the campaign (src/challengeCatalog.json). */
const PLANETS = Object.entries(CAMPAIGN.planets ?? {}).map(([id, name]) => ({ id, name }));
/** A wandering boss's choices: each boss of the campaign (src/enemyCatalog.json) with a level where it is fought. */
const BOSS_CHOICES = Object.entries(CAMPAIGN.levels).flatMap(([levelId, l]) =>
    (l.bosses ?? []).filter((b) => ENEMY_NAMES.has(b)).map((boss) => ({ boss, boss_name: ENEMY_NAMES.get(boss)!, level_id: levelId, level_name: l.name, planet: l.planet })),
);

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
    planet: string | null;
    drop_chance: number | null;
    daily_cap: number | null;
    fragments_needed: number | null;
    boss: string | null;
    level_id: string | null;
    goal: number | null;
    egg_levels: number | null;
    /** A wandering boss's community progress (PROGRESS), read with the row. */
    progress?: number | null;
}

/** SQL, for an event `e`: a VERIFIED campaign run `r` received during it (one stopped early ends at its stop). */
const RECEIVED = "r.verification_status = 'VERIFIED' AND r.created_at >= e.starts_at AND r.created_at < COALESCE(e.stopped_at, e.ends_at)";
/** SQL: the runs of the player ?1 the event `e` counts: an eclipse's on its planet, a wandering boss's on its level. */
const MY_RUNS = `FROM records r WHERE r.player_id = ?1 AND ${RECEIVED} AND (e.level_id IS NULL OR r.level_id = e.level_id)
    AND (e.planet IS NULL OR r.level_id IN (SELECT l.id FROM levels l WHERE l.planet_id = e.planet))`;
/** SQL: a wandering boss's victories, every player's runs of its level (each run once), else NULL. */
const PROGRESS = `CASE WHEN e.kind = 'wandering_boss' THEN
    (SELECT COUNT(DISTINCT r.player_id || ' ' || r.attempt_id) FROM records r WHERE r.level_id = e.level_id AND ${RECEIVED}) END`;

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
        planet: r.planet,
        fragments_needed: r.fragments_needed,
        boss: r.boss,
        level_id: r.level_id,
        goal: r.goal,
        egg_levels: r.egg_levels,
        progress: r.progress ?? null,
    };
}

/** GET /events (no account, cached at the edge): `{now, events}`, not stopped, ending after now, starting within 7 days. */
export async function publicList(ctx: Ctx): Promise<Response> {
    const now = Date.now();
    const [rows, medals, stamp] = await Promise.all([
        ctx.env.DB.prepare(`SELECT e.*, ${PROGRESS} AS progress FROM live_events e WHERE e.stopped_at IS NULL AND e.ends_at > ?1 AND e.starts_at < ?2 ORDER BY e.starts_at, e.id`)
            .bind(new Date(now).toISOString(), new Date(now + UPCOMING_DAYS * DAY_MS).toISOString())
            .all<LiveEventRow>(),
        // 2.166: when the times of a campaign level's medals last changed: a game that sees it move reads the campaign at once.
        ctx.env.DB.prepare("SELECT MAX(updated_at) AS at FROM campaign_medals").first<{ at: string | null }>(),
        // Éditeur du site (siteEditor.ts): the stamp of the campaign and the entities online, for the games without an account.
        contentStamp(ctx.env.DB).then(async (c) => c + (await worldStamp(ctx))),  // 2.216: and the world's (outremondeMonde.ts)
    ]);
    return json(ctx, {
        now: new Date(now).toISOString(),
        events: rows.results.map(publicJson),
        campaign_medals_at: medals?.at ?? null,
        content_stamp: stamp,
    });
}

/** A draw in [0, 1) from the Worker's crypto RNG (never the client's). */
export const cryptoRandom = (): number => crypto.getRandomValues(new Uint32Array(1))[0]! / 2 ** 32;

/**
 * The comets' draws of `playerId`: each VERIFIED campaign run received during a comet and not drawn yet (one per
 * attempt_id: a run counted in several categories is one run) gives a fragment when `random()` < drop_chance, unless the
 * player already has daily_cap fragments of that comet on the UTC day the run was received. INSERT OR IGNORE on
 * (event, player, run): a run is drawn once, even by two reads at the same time.
 */
export async function drawComets(ctx: Pick<Ctx, "env">, playerId: string, random: () => number = cryptoRandom): Promise<void> {
    const now = nowIso();
    const runs = await ctx.env.DB.prepare(
        `SELECT e.id, e.drop_chance, e.daily_cap, r.attempt_id, MIN(r.created_at) AS at
         FROM live_events e JOIN records r ON r.player_id = ?1 AND ${RECEIVED}
         WHERE e.kind = 'comet' AND e.starts_at <= ?2
           AND NOT EXISTS (SELECT 1 FROM live_event_runs d WHERE d.event_id = e.id AND d.player_id = ?1 AND d.attempt_id = r.attempt_id)
         GROUP BY e.id, r.attempt_id ORDER BY at, r.attempt_id LIMIT ?3`,
    )
        .bind(playerId, now, DRAWS_MAX)
        .all<{ id: string; drop_chance: number; daily_cap: number; attempt_id: string; at: string }>();
    if (!runs.results.length) return;
    await ctx.env.DB.batch(
        runs.results.map((r) =>
            ctx.env.DB.prepare(
                `INSERT OR IGNORE INTO live_event_runs (event_id, player_id, attempt_id, day, fragment, drawn_at)
                 SELECT ?1, ?2, ?3, ?4, CASE WHEN ?5 = 1 AND (SELECT COALESCE(SUM(fragment), 0) FROM live_event_runs
                                                        WHERE event_id = ?1 AND player_id = ?2 AND day = ?4) < ?6 THEN 1 ELSE 0 END, ?7`,
            ).bind(r.id, playerId, r.attempt_id, r.at.slice(0, 10), random() < r.drop_chance ? 1 : 0, r.daily_cap, now),
        ),
    );
}

/**
 * The cosmetics of the events for `playerId`, written like the other won rewards (INSERT OR IGNORE: never twice, never
 * taken back), each event's reward_cosmetic once:
 *   - a comet: the player's fragments reach fragments_needed (drawn first, drawComets);
 *   - a wandering boss: the community's victories reach its goal and the player has one;
 *   - any other event: the player has a VERIFIED campaign run received during it (an eclipse: of a level of its planet);
 *     2.168, an « Œuf mystère »: so too, its egg (reward_kind 'companion', reward_ref MYSTERY_EGG.species) in place of a
 *     cosmetic.
 * Called where the rewards are read (GET /players/me/rewards, GET /events/me) and where what may be worn is decided.
 */
export async function grantEventRewards(ctx: Ctx, playerId: string, random: () => number = cryptoRandom): Promise<void> {
    await drawComets(ctx, playerId, random);
    await ctx.env.DB.prepare(
        `INSERT OR IGNORE INTO player_won_rewards (player_id, challenge_id, reward_kind, reward_ref, granted_at)
         SELECT p.id, 'event:' || e.id, CASE e.kind WHEN 'mystery_egg' THEN 'companion' ELSE 'item' END,
                CASE e.kind WHEN 'mystery_egg' THEN ?3 ELSE e.reward_cosmetic END, ?2
         FROM live_events e JOIN players p ON p.id = ?1 AND p.account_status = 'active'
         WHERE (e.reward_cosmetic IS NOT NULL OR e.kind = 'mystery_egg') AND e.starts_at <= ?2
           AND CASE e.kind
                 WHEN 'comet' THEN (SELECT COALESCE(SUM(d.fragment), 0) FROM live_event_runs d WHERE d.event_id = e.id AND d.player_id = ?1) >= e.fragments_needed
                 WHEN 'wandering_boss' THEN EXISTS (SELECT 1 ${MY_RUNS}) AND ${PROGRESS} >= e.goal
                 WHEN 'mystery_egg' THEN (SELECT COUNT(DISTINCT r.level_id) ${MY_RUNS}) >= COALESCE(e.egg_levels, 1)
                 ELSE EXISTS (SELECT 1 ${MY_RUNS}) END`,
    )
        .bind(playerId, nowIso(), MYSTERY_EGG.species)
        .run();
}

/**
 * GET /events/me — the player of the SESSION only (nothing read from the request): `{now, events: [{id, kind, fragments,
 * contribution, rewarded}]}` for the events going on and those ended within 7 days (2.167: `kind`, for the game's
 * achievements of an event that has ended). `fragments`: a comet's (0 for
 * the others); `contribution`: the player's verified runs the event counts (a wandering boss's: victories over its
 * level); `rewarded`: its cosmetic won (2.168: an « Œuf mystère »'s egg). The draws and rewards due are settled first.
 */
export async function myEvents(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    await grantEventRewards(ctx, auth.player.id);
    const now = Date.now();
    const rows = await ctx.env.DB.prepare(
        `SELECT e.id, e.kind, (SELECT COALESCE(SUM(d.fragment), 0) FROM live_event_runs d WHERE d.event_id = e.id AND d.player_id = ?1) AS fragments,
                CASE e.kind WHEN 'mystery_egg' THEN (SELECT COUNT(DISTINCT r.level_id) ${MY_RUNS})
                            ELSE (SELECT COUNT(DISTINCT r.attempt_id) ${MY_RUNS}) END AS contribution,
                EXISTS (SELECT 1 FROM player_won_rewards w WHERE w.player_id = ?1 AND w.challenge_id = 'event:' || e.id) AS rewarded
         FROM live_events e WHERE e.starts_at <= ?2 AND COALESCE(e.stopped_at, e.ends_at) > ?3 ORDER BY e.starts_at, e.id`,
    )
        .bind(auth.player.id, new Date(now).toISOString(), new Date(now - MINE_DAYS * DAY_MS).toISOString())
        .all<{ id: string; kind: string; fragments: number; contribution: number; rewarded: number }>();
    return json(ctx, {
        now: new Date(now).toISOString(),
        events: rows.results.map((r) => ({ id: r.id, kind: r.kind, fragments: r.fragments, contribution: r.contribution, rewarded: r.rewarded === 1 })),
    });
}

// ------------------------------------------------------------------ the site (« Événements »)

type State = "upcoming" | "active" | "ended" | "stopped";
const stateOf = (r: LiveEventRow, now: string): State => (r.stopped_at ? "stopped" : r.ends_at <= now ? "ended" : r.starts_at > now ? "upcoming" : "active");

function siteJson({ created_by_username, ...r }: LiveEventRow & { created_by_username?: string | null }, now: string) {
    const item = r.reward_cosmetic ? prizeItem(r.reward_cosmetic) : null;
    return {
        ...r,
        state: stateOf(r, now),
        reward: item ? { id: item.id, category: item.category, name: item.name } : null,
        created_by: r.created_by ? { id: r.created_by, username: created_by_username ?? null } : null,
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
        `SELECT e.*, ${PROGRESS} AS progress, p.username AS created_by_username FROM live_events e LEFT JOIN players p ON p.id = e.created_by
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
        planets: PLANETS,
        bosses: BOSS_CHOICES,
        mystery_egg: MYSTERY_EGG,
        limits: { title_max: TITLE_MAX, body_max: BODY_MAX, max_days: MAX_DAYS, multiplier_max: MULTIPLIER_MAX, past_days: PAST_DAYS, comet: COMET, goal_max: GOAL_MAX, egg_levels: EGG_LEVELS },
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
    planet: string | null;
    drop_chance: number | null;
    daily_cap: number | null;
    fragments_needed: number | null;
    boss: string | null;
    level_id: string | null;
    goal: number | null;
    egg_levels: number | null;
}

/**
 * Every field checked (nothing trusted): the kind, the texts, ISO UTC dates, the multipliers, the ambiance, the reward,
 * and the fields of the kind (2.166), refused on another kind: an eclipse's planet of the campaign; a comet's settings
 * (defaults when left out) and its cosmetic; a wandering boss's boss, a campaign level where it is fought, its goal;
 * 2.168, no cosmetic for an « Œuf mystère » (its egg is its reward).
 */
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
    if (cosmetic !== null && kind === "mystery_egg") v.fail("reward_cosmetic", "un œuf mystère offre son œuf, pas de cosmétique");
    const planet = v.str("planet", { min: 1, max: 64, optional: kind !== "eclipse" }) ?? null;
    const drop = v.num("drop_chance", { min: COMET.drop_chance.min, max: COMET.drop_chance.max, optional: true });
    const cap = v.int("daily_cap", { min: COMET.daily_cap.min, max: COMET.daily_cap.max, optional: true });
    const needed = v.int("fragments_needed", { min: COMET.fragments_needed.min, max: COMET.fragments_needed.max, optional: true });
    const boss = v.str("boss", { min: 1, max: 64, optional: kind !== "wandering_boss" }) ?? null;
    const levelId = v.str("level_id", { min: 1, max: 64, optional: kind !== "wandering_boss" }) ?? null;
    const goal = v.int("goal", { min: 1, max: GOAL_MAX, optional: kind !== "wandering_boss" }) ?? null;
    const eggLevels = v.int("egg_levels", { min: EGG_LEVELS.min, max: EGG_LEVELS.max, optional: true });
    const own = (kind && KIND_FIELDS[kind]) ?? [];
    if (kind) for (const f of new Set(Object.values(KIND_FIELDS).flat())) if (!own.includes(f) && v.has(f)) v.fail(f, "réservé à une autre sorte d'événement");
    v.done();
    if (kind === "eclipse" && !PLANETS.some((p) => p.id === planet))
        throw new ApiError(400, "EVENT_PLANET_UNKNOWN", "Une éclipse se fait sur une planète de la campagne.", { planets: PLANETS.map((p) => p.id) });
    if (kind === "comet" && cosmetic === null) throw new ApiError(400, "EVENT_REWARD_REQUIRED", "Une comète rare offre un cosmétique : choisis-le.");
    if (kind === "wandering_boss" && !BOSS_CHOICES.some((c) => c.boss === boss && c.level_id === levelId))
        throw new ApiError(400, "EVENT_BOSS_NOT_IN_LEVEL", "Ce boss n'est pas combattu dans ce niveau de la campagne.");
    const comet = kind === "comet";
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
        planet,
        drop_chance: comet ? (drop ?? COMET.drop_chance.default) : null,
        daily_cap: comet ? (cap ?? COMET.daily_cap.default) : null,
        fragments_needed: comet ? (needed ?? COMET.fragments_needed.default) : null,
        boss,
        level_id: levelId,
        goal,
        egg_levels: kind === "mystery_egg" ? (eggLevels ?? EGG_LEVELS.default) : null,
    };
}

/** The fields an event takes from the form (the same for a creation and an edit). */
const formOf = (f: EventFields) => ({
    kind: f.kind,
    title_fr: f.title_fr,
    title_en: f.title_en,
    body_fr: f.body_fr,
    body_en: f.body_en,
    lumen_multiplier: f.lumen_multiplier,
    reward_multiplier: f.reward_multiplier,
    ambiance: f.ambiance,
    reward_cosmetic: f.reward_cosmetic,
    planet: f.planet,
    drop_chance: f.drop_chance,
    daily_cap: f.daily_cap,
    fragments_needed: f.fragments_needed,
    boss: f.boss,
    level_id: f.level_id,
    goal: f.goal,
    egg_levels: f.egg_levels,
});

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
    const row = await ctx.env.DB.prepare(`SELECT e.*, ${PROGRESS} AS progress, p.username AS created_by_username FROM live_events e LEFT JOIN players p ON p.id = e.created_by WHERE e.id = ?1`)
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
        ...formOf(f),
        starts_at: new Date(starts).toISOString(),
        ends_at: new Date(f.ends).toISOString(),
        stopped_at: null,
        created_by: auth.player.id,
        created_at: at,
        updated_at: at,
    };
    await ctx.env.DB.prepare(
        `INSERT INTO live_events (id, kind, title_fr, title_en, body_fr, body_en, starts_at, ends_at, lumen_multiplier, reward_multiplier, ambiance,
           reward_cosmetic, stopped_at, created_by, created_at, updated_at, planet, drop_chance, daily_cap, fragments_needed, boss, level_id, goal, egg_levels)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, NULL, ?13, ?14, ?14, ?15, ?16, ?17, ?18, ?19, ?20, ?21, ?22)`,
    )
        .bind(id, row.kind, row.title_fr, row.title_en, row.body_fr, row.body_en, row.starts_at, row.ends_at, row.lumen_multiplier, row.reward_multiplier, row.ambiance, row.reward_cosmetic, row.created_by, at,
            row.planet, row.drop_chance, row.daily_cap, row.fragments_needed, row.boss, row.level_id, row.goal, row.egg_levels)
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
        ...formOf(f),
        starts_at: new Date(starts).toISOString(),
        ends_at: new Date(f.ends).toISOString(),
        updated_at: nowS,
    };
    const r = await ctx.env.DB.prepare(
        `UPDATE live_events SET kind = ?2, title_fr = ?3, title_en = ?4, body_fr = ?5, body_en = ?6, starts_at = ?7, ends_at = ?8, lumen_multiplier = ?9,
           reward_multiplier = ?10, ambiance = ?11, reward_cosmetic = ?12, updated_at = ?13, planet = ?15, drop_chance = ?16, daily_cap = ?17,
           fragments_needed = ?18, boss = ?19, level_id = ?20, goal = ?21, egg_levels = ?22
         WHERE id = ?1 AND stopped_at IS NULL AND ends_at > ?13 AND starts_at = ?14`,
    )
        .bind(cur.id, row.kind, row.title_fr, row.title_en, row.body_fr, row.body_en, row.starts_at, row.ends_at, row.lumen_multiplier, row.reward_multiplier, row.ambiance, row.reward_cosmetic, nowS, cur.starts_at,
            row.planet, row.drop_chance, row.daily_cap, row.fragments_needed, row.boss, row.level_id, row.goal, row.egg_levels)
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
