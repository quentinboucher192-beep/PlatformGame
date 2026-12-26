// 2.216: the shop prices of L'Outremonde. The world's (data/outremonde/objets.json, carried by the wiki's catalogue of
// this delivery) can be changed here by an administrator (Admin › Config › Prix des boutiques); the games read the
// changed ones (GET /outremonde/prices, public), apply them over the world's at once and keep them for offline play.

import { audit } from "./auth";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";
import outremonde from "./wikiOutremonde.generated.json";

type Row = { item_id: string; price: number; updated_by_username: string; updated_at: string };
type Shop = { id: string; name: string; articles: { id: string; price: number }[] };
type Item = { id: string; name: string; price: number };

const SHOPS = (outremonde.index.shops as Shop[]).filter((s) => s.articles.length > 0);
const ITEMS = new Map((outremonde.index.objects as Item[]).filter((o) => o.price > 0).map((o) => [o.id, o]));
/** What a shop sells: the only objects that take a price. */
const SOLD = new Set(SHOPS.flatMap((s) => s.articles.map((a) => a.id)).filter((id) => ITEMS.has(id)));

async function rows(ctx: Ctx): Promise<Row[]> {
    return (await ctx.env.DB.prepare("SELECT item_id, price, updated_by_username, updated_at FROM outremonde_prices").all<Row>()).results;
}

/** GET /outremonde/prices (public): the prices changed by an administrator, {prices: {id: n}}. */
export async function publicList(ctx: Ctx): Promise<Response> {
    const prices: Record<string, number> = {};
    for (const r of await rows(ctx)) if (SOLD.has(r.item_id)) prices[r.item_id] = r.price; // an object no longer sold: left out
    return json(ctx, { prices });
}

/** GET /site/config/prices (site.ts, requireSite): every shop, each article with the world's price and the one set here. */
export async function siteList(ctx: Ctx): Promise<Response> {
    const set = new Map((await rows(ctx)).map((r) => [r.item_id, r]));
    return json(ctx, {
        shops: SHOPS.map((s) => ({
            id: s.id,
            name: s.name,
            articles: s.articles
                .filter((a) => ITEMS.has(a.id))
                .map((a) => {
                    const r = set.get(a.id);
                    return { id: a.id, name: ITEMS.get(a.id)!.name, default: a.price, price: r ? r.price : null, updated_by: r?.updated_by_username ?? null, updated_at: r?.updated_at ?? null };
                }),
        })),
    });
}

/** PUT /site/config/prices (site.ts, requireSite): {id: n (1…99 999) | null (the world's price again)}. */
export async function sitePut(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.adminWrite, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 16 * 1024);
    const changes = Object.entries(body);
    if (changes.length === 0 || changes.length > SOLD.size) throw Errors.validation({ body: "aucun changement" });
    for (const [id, n] of changes) {
        if (!SOLD.has(id)) throw Errors.validation({ [id]: "objet qu'aucune boutique ne vend" });
        if (n !== null && !(Number.isInteger(n) && (n as number) >= 1 && (n as number) <= 99999)) throw Errors.validation({ [id]: "un prix entre 1 et 99 999 éclats" });
    }
    const now = nowIso();
    await ctx.env.DB.batch(
        changes.map(([id, n]) =>
            n === null
                ? ctx.env.DB.prepare("DELETE FROM outremonde_prices WHERE item_id = ?1").bind(id)
                : ctx.env.DB.prepare(
                      `INSERT INTO outremonde_prices (item_id, price, updated_by, updated_by_username, updated_at) VALUES (?1, ?2, ?3, ?4, ?5)
                       ON CONFLICT(item_id) DO UPDATE SET price = excluded.price, updated_by = excluded.updated_by,
                         updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at`,
                  ).bind(id, n, auth.player.id, auth.player.username, now),
        ),
    );
    await audit(ctx, auth.player.id, "admin_outremonde_prices", { changes: Object.fromEntries(changes), by_username: auth.player.username });
    return siteList(ctx);
}
