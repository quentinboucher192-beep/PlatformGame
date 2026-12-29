// 2.178: GET /web/wiki (public): the community site's wiki. The game's content of this version
// (wikiCatalog.generated.json, scripts/wiki-catalog.mjs) with the mechanics' names of the editor (objectTypes.json),
// the relics an administrator set (campaign_unlocks) and the live figures: per campaign level, the verified bests of
// its current version only (never another version's), and the share of players holding each achievement.

import catalog from "./wikiCatalog.generated.json";
import objectTypes from "./objectTypes.json";
import outremonde from "./wikiOutremonde.generated.json";
import cartes from "./wikiOutremondeCartes.generated.json";
import { Errors, json, type Ctx } from "./http";

type LevelStats = { level_id: string; players: number; best_ms: number; best_by: string; average_ms: number };

const TYPES = new Map(objectTypes.types.map((t) => [t.id, t]));
const MECHANICS = catalog.mechanics.map((m) => {
    const t = TYPES.get(m.type);
    return { ...m, name: t?.name ?? m.type, category: t?.category ?? "", help: t?.help ?? "" };
});

export async function wiki(ctx: Ctx): Promise<Response> {
    const db = ctx.env.DB;
    const [bests, runs, unlocks, achieved, players] = await db.batch([
        db.prepare(
            `WITH b AS (SELECT b.level_id, b.time_ms, p.username,
                          ROW_NUMBER() OVER (PARTITION BY b.level_id ORDER BY b.time_ms, b.achieved_at) AS rn,
                          COUNT(*) OVER (PARTITION BY b.level_id) AS n, AVG(b.time_ms) OVER (PARTITION BY b.level_id) AS avg
                        FROM player_bests b JOIN levels l ON l.id = b.level_id AND l.content_hash = b.level_hash
                        JOIN players p ON p.id = b.player_id
                        WHERE b.category = 'ANY_PERCENT' AND p.account_status = 'active')
             SELECT level_id, n AS players, time_ms AS best_ms, username AS best_by, CAST(avg AS INTEGER) AS average_ms FROM b WHERE rn = 1`,
        ),
        db.prepare("SELECT level_id, COUNT(*) AS n FROM records WHERE verification_status = 'VERIFIED' GROUP BY level_id"),
        db.prepare("SELECT key, relics FROM campaign_unlocks"),
        db.prepare(
            `SELECT j.value AS id, COUNT(*) AS n FROM player_achievements a JOIN players p ON p.id = a.player_id, json_each(a.ids) j
             WHERE p.account_status = 'active' GROUP BY j.value`,
        ),
        db.prepare("SELECT COUNT(*) AS n FROM players WHERE account_status = 'active' AND closed_at IS NULL"),
    ]);
    const statsOf = new Map((bests!.results as LevelStats[]).map((s) => [s.level_id, s]));
    const runsOf = new Map((runs!.results as { level_id: string; n: number }[]).map((r) => [r.level_id, r.n]));
    const set = new Map((unlocks!.results as { key: string; relics: number }[]).map((r) => [r.key, r.relics]));
    const holders = new Map((achieved!.results as { id: string; n: number }[]).map((r) => [r.id, r.n]));
    const total = (players!.results[0] as { n: number } | undefined)?.n ?? 0;
    return json(
        ctx,
        {
            players: total,
            planets: catalog.planets.map((p) => ({ ...p, relics: set.get("planet:" + p.id) ?? p.relics })),
            levels: catalog.levels.map((l) => {
                const s = statsOf.get(l.id);
                return {
                    ...l,
                    relics_needed: l.order === 1 ? l.relics_needed : (set.get("level:" + l.id) ?? l.relics_needed),
                    live: { players: s?.players ?? 0, best_ms: s?.best_ms ?? null, best_by: s?.best_by ?? null, average_ms: s?.average_ms ?? null, verified_runs: runsOf.get(l.id) ?? 0 },
                };
            }),
            enemies: catalog.enemies,
            powers: catalog.powers,
            mechanics: MECHANICS,
            achievements: catalog.achievements.map((a) => ({ ...a, holders: holders.get(a.id) ?? 0 })),
            achievement_categories: catalog.achievement_categories,
        },
        { headers: { "cache-control": "public, max-age=300" } },
    );
}

// The wiki of L'Outremonde (docs/online/WIKI_OUTREMONDE.md), public: everything the hidden world of this version holds
// (wikiOutremonde.generated.json, scripts/outremonde-catalog.mjs). The index first — regions, creatures, objects, shops,
// powers, forms — then the rooms of one region at a time: the world grows, the page loads what it shows.
const STATIC = { headers: { "cache-control": "public, max-age=300" } };

export async function wikiOutremonde(ctx: Ctx): Promise<Response> {
    return json(ctx, outremonde.index, STATIC);
}

export async function wikiOutremondeRegion(ctx: Ctx): Promise<Response> {
    const id = ctx.params.id ?? "";
    if (!Object.hasOwn(outremonde.regions, id)) throw Errors.notFound("WIKI_REGION_NOT_FOUND", "Cette région de l'Outremonde n'existe pas.");
    return json(ctx, (outremonde.regions as Record<string, unknown>)[id], STATIC);
}

/** The map of one region: its ground, its decor, its lights and everything a player meets there, each at its place. */
export async function wikiOutremondeCarte(ctx: Ctx): Promise<Response> {
    const id = ctx.params.id ?? "";
    if (!Object.hasOwn(cartes, id)) throw Errors.notFound("WIKI_REGION_NOT_FOUND", "Cette région de l'Outremonde n'existe pas.");
    return json(ctx, (cartes as Record<string, unknown>)[id], STATIC);
}
