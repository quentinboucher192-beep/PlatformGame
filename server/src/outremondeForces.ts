// 2.220: how much stronger the creatures of L'Outremonde are by their distance from the Seuil. The world gives each band
// of 20 rooms +25 % of health and blows (tools/levelgen/outremonde.py force_de, at most +100 %); an administrator can set
// each band's percent here (Admin › Config › Force selon la distance); the games read them (GET /outremonde/forces,
// public), apply them to the next visit built and keep them for offline play. The bosses are set apart (Boss et gardiens).

import { audit } from "./auth";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";

/** The world's percent of each band (force_de), band i covering the rooms 20·i to 20·i + 19 away (the last: and more). */
export const WORLD_PERCENTS = [0, 25, 50, 75, 100];
const MAX_PERCENT = 300; // the game caps a creature's force at × 4

type Row = { band: number; percent: number; updated_by_username: string; updated_at: string };

async function rows(ctx: Ctx): Promise<Row[]> {
    return (await ctx.env.DB.prepare("SELECT band, percent, updated_by_username, updated_at FROM outremonde_forces").all<Row>()).results;
}

/** GET /outremonde/forces (public): the percents changed by an administrator, {forces: {band: percent}}. */
export async function publicList(ctx: Ctx): Promise<Response> {
    const forces: Record<string, number> = {};
    for (const r of await rows(ctx)) if (r.band >= 0 && r.band < WORLD_PERCENTS.length) forces[String(r.band)] = r.percent;
    return json(ctx, { forces });
}

/** GET /site/config/forces (site.ts, requireSite): every band with the world's percent and the one set here. */
export async function siteList(ctx: Ctx): Promise<Response> {
    const set = new Map((await rows(ctx)).map((r) => [r.band, r]));
    return json(ctx, {
        bands: WORLD_PERCENTS.map((d, band) => {
            const r = set.get(band);
            return {
                band,
                from: band * 20,
                to: band === WORLD_PERCENTS.length - 1 ? null : band * 20 + 19,
                default: d,
                percent: r ? r.percent : null,
                updated_by: r?.updated_by_username ?? null,
                updated_at: r?.updated_at ?? null,
            };
        }),
    });
}

/** PUT /site/config/forces (site.ts, requireSite): {band: n (0…300) | null (the world's percent again)}. */
export async function sitePut(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.adminWrite, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 4 * 1024);
    const changes = Object.entries(body);
    if (changes.length === 0 || changes.length > WORLD_PERCENTS.length) throw Errors.validation({ body: "aucun changement" });
    for (const [band, n] of changes) {
        if (!/^[0-4]$/.test(band)) throw Errors.validation({ [band]: "palier inconnu" });
        if (n !== null && !(Number.isInteger(n) && (n as number) >= 0 && (n as number) <= MAX_PERCENT)) throw Errors.validation({ [band]: "un pourcentage entre 0 et 300" });
    }
    const now = nowIso();
    await ctx.env.DB.batch(
        changes.map(([band, n]) =>
            n === null
                ? ctx.env.DB.prepare("DELETE FROM outremonde_forces WHERE band = ?1").bind(Number(band))
                : ctx.env.DB.prepare(
                      `INSERT INTO outremonde_forces (band, percent, updated_by, updated_by_username, updated_at) VALUES (?1, ?2, ?3, ?4, ?5)
                       ON CONFLICT(band) DO UPDATE SET percent = excluded.percent, updated_by = excluded.updated_by,
                         updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at`,
                  ).bind(Number(band), n, auth.player.id, auth.player.username, now),
        ),
    );
    await audit(ctx, auth.player.id, "admin_outremonde_forces", { changes: Object.fromEntries(changes), by_username: auth.player.username });
    return siteList(ctx);
}
