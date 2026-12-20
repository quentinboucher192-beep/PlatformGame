// 2.178: the campaign opens with secret relics found (then « Débloquer » in the game). The game's numbers
// (campaignUnlocks.json, copied from data/planets by the test) can be changed here by an administrator; the games read
// the changed ones (GET /campaign/unlocks, public) and keep them for offline play.

import defaults from "./campaignUnlocks.json";
import { audit } from "./auth";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";

type Row = { key: string; relics: number; updated_by_username: string; updated_at: string };

const KNOWN = new Set(defaults.flatMap((p) => ["planet:" + p.id, ...p.levels.map((l) => "level:" + l.id)]));

async function rows(ctx: Ctx): Promise<Row[]> {
    return (await ctx.env.DB.prepare("SELECT key, relics, updated_by_username, updated_at FROM campaign_unlocks").all<Row>()).results;
}

/** GET /campaign/unlocks (public): the numbers changed by an administrator, {planets: {id: n}, levels: {id: n}}. */
export async function publicList(ctx: Ctx): Promise<Response> {
    const out = { planets: {} as Record<string, number>, levels: {} as Record<string, number> };
    for (const r of await rows(ctx)) {
        if (!KNOWN.has(r.key)) continue;  // a planet or level gone since
        const at = r.key.indexOf(":");
        (r.key.startsWith("planet:") ? out.planets : out.levels)[r.key.slice(at + 1)] = r.relics;
    }
    return json(ctx, out);
}

/** GET /site/config/unlocks (site.ts, requireSite): every planet and level, the game's number and the one set here (null: none). */
export async function siteList(ctx: Ctx): Promise<Response> {
    const set = new Map((await rows(ctx)).map((r) => [r.key, r]));
    const one = (key: string, relics: number) => {
        const r = set.get(key);
        return { default: relics, relics: r ? r.relics : null, updated_by: r?.updated_by_username ?? null, updated_at: r?.updated_at ?? null };
    };
    return json(ctx, {
        planets: defaults.map((p) => ({
            id: p.id,
            name: p.name,
            ...one("planet:" + p.id, p.relics),
            levels: p.levels.map((l, i) => ({ id: l.id, name: l.name, first: i === 0, ...one("level:" + l.id, l.relics) })),
        })),
    });
}

/** PUT /site/config/unlocks (site.ts, requireSite): {"planet:<id>" | "level:<id>": n (0…999) | null (the game's number again)}. */
export async function sitePut(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.adminWrite, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 16 * 1024);
    const changes = Object.entries(body);
    if (changes.length === 0 || changes.length > KNOWN.size) throw Errors.validation({ body: "aucun changement" });
    for (const [key, n] of changes) {
        if (!KNOWN.has(key)) throw Errors.validation({ [key]: "planète ou niveau inconnu" });
        if (n !== null && !(Number.isInteger(n) && (n as number) >= 0 && (n as number) <= 999))
            throw Errors.validation({ [key]: "un nombre de reliques entre 0 et 999" });
    }
    const now = nowIso();
    await ctx.env.DB.batch(
        changes.map(([key, n]) =>
            n === null
                ? ctx.env.DB.prepare("DELETE FROM campaign_unlocks WHERE key = ?1").bind(key)
                : ctx.env.DB.prepare(
                      `INSERT INTO campaign_unlocks (key, relics, updated_by, updated_by_username, updated_at) VALUES (?1, ?2, ?3, ?4, ?5)
                       ON CONFLICT(key) DO UPDATE SET relics = excluded.relics, updated_by = excluded.updated_by,
                         updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at`,
                  ).bind(key, n, auth.player.id, auth.player.username, now),
        ),
    );
    await audit(ctx, auth.player.id, "admin_campaign_unlocks", { changes: Object.fromEntries(changes), by_username: auth.player.username });
    return siteList(ctx);
}
