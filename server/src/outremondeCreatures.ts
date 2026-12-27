// 2.222: each creature of L'Outremonde by its distance from the Seuil. For each ordinary creature (not a boss) and each
// band of 20 rooms, an administrator sets its health and blows added (in %, instead of the band's, outremondeForces.ts)
// and the attacks it may use (instead of those its definition opens at that band, « outremondeDes »): Admin › Config ›
// Créatures selon la distance. The games read them (GET /outremonde/creatures, public), apply them to the next visit
// built and keep them for offline play. 2.223: an attack of another creature too (« creature:attack », simulation 42).

import { audit } from "./auth";
import catalog from "./creatureCatalog.json";
import format from "./enemyFormat.json";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { WORLD_PERCENTS } from "./outremondeForces";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";

type Attack = { id: string; name: string; des: number };
type Creature = { id: string; name: string; region: string; attacks: Attack[] };
const CREATURES = new Map((catalog.creatures as Creature[]).map((c) => [c.id, c]));
const BANDS = WORLD_PERCENTS.length;
const MAX_PERCENT = 300; // the game caps a creature's force at × 4
const MAX_ATTACKS = 24; // in one band, its own and those borrowed

/** 2.223: the attacks `c` may use: its own (« id »), and those of every other creature (« creature:id », Enemy::keepAttacks). */
function usable(c: Creature): Set<string> {
    const ids = new Set(c.attacks.map((a) => a.id));
    for (const o of CREATURES.values()) if (o.id !== c.id) for (const a of o.attacks) ids.add(`${o.id}:${a.id}`);
    return ids;
}

type Row = { enemy: string; band: number; pv: number | null; coups: number | null; attaques: string | null; updated_by_username: string; updated_at: string };
/** What a band of a creature changes: null, the band's (or the world's) value. */
type Setting = { pv: number | null; coups: number | null; attaques: string[] | null };

async function rows(ctx: Ctx, enemy?: string): Promise<Row[]> {
    const q = "SELECT enemy, band, pv, coups, attaques, updated_by_username, updated_at FROM outremonde_creatures";
    const st = enemy ? ctx.env.DB.prepare(q + " WHERE enemy = ?1").bind(enemy) : ctx.env.DB.prepare(q);
    return (await st.all<Row>()).results;
}

function setting(r: Row): Setting {
    let attaques: string[] | null = null;
    if (r.attaques !== null) {
        try {
            const a = JSON.parse(r.attaques);
            if (Array.isArray(a)) attaques = a.filter((x) => typeof x === "string");
        } catch {
            attaques = null;
        }
    }
    return { pv: r.pv, coups: r.coups, attaques };
}

/** GET /outremonde/creatures (public): {creatures: {enemy: {band: {pv?, coups?, attaques?}}}}, what an administrator set. */
export async function publicList(ctx: Ctx): Promise<Response> {
    const creatures: Record<string, Record<string, Partial<Setting>>> = {};
    for (const r of await rows(ctx)) {
        if (!CREATURES.has(r.enemy) || r.band < 0 || r.band >= BANDS) continue;
        const s = setting(r);
        const out: Partial<Setting> = {};
        if (s.pv !== null) out.pv = s.pv;
        if (s.coups !== null) out.coups = s.coups;
        if (s.attaques !== null) out.attaques = s.attaques;
        (creatures[r.enemy] ??= {})[String(r.band)] = out;
    }
    return json(ctx, { creatures });
}

/** GET /site/config/creatures (site.ts, requireSite): every creature with its attacks and the bands set. */
export async function siteList(ctx: Ctx): Promise<Response> {
    const set = new Map<string, Row[]>();
    for (const r of await rows(ctx)) (set.get(r.enemy) ?? set.set(r.enemy, []).get(r.enemy)!).push(r);
    return json(ctx, {
        bands: WORLD_PERCENTS.map((d, band) => ({ band, from: band * 20, to: band === BANDS - 1 ? null : band * 20 + 19, default: d })),
        types: format.labels.attackType, // 2.223: the name of each kind of attack (its preview)
        creatures: [...CREATURES.values()].map((c) => ({
            ...c,
            set: Object.fromEntries((set.get(c.id) ?? []).map((r) => [String(r.band), { ...setting(r), updated_by: r.updated_by_username, updated_at: r.updated_at }])),
        })),
    });
}

const percent = (n: unknown) => n === null || (Number.isInteger(n) && (n as number) >= 0 && (n as number) <= MAX_PERCENT);

/**
 * PUT /site/config/creatures (site.ts, requireSite): {enemy, bands: {band: {pv, coups, attaques} | null}}. A field null:
 * the band's value; a band null: all three back to the world's.
 */
export async function sitePut(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.adminWrite, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 16 * 1024);
    const c = typeof body.enemy === "string" ? CREATURES.get(body.enemy) : undefined;
    if (!c) throw Errors.validation({ enemy: "créature inconnue" });
    const bands = body.bands;
    if (!bands || typeof bands !== "object" || Array.isArray(bands)) throw Errors.validation({ bands: "aucun changement" });
    const changes = Object.entries(bands as Record<string, unknown>);
    if (changes.length === 0 || changes.length > BANDS) throw Errors.validation({ bands: "aucun changement" });
    const ids = usable(c);
    const writes: { band: number; s: Setting | null }[] = [];
    for (const [band, v] of changes) {
        if (!/^[0-4]$/.test(band)) throw Errors.validation({ [band]: "palier inconnu" });
        if (v === null) {
            writes.push({ band: Number(band), s: null });
            continue;
        }
        if (typeof v !== "object" || Array.isArray(v)) throw Errors.validation({ [band]: "réglage invalide" });
        const { pv = null, coups = null, attaques = null } = v as Record<string, unknown>;
        if (!percent(pv) || !percent(coups)) throw Errors.validation({ [band]: "un pourcentage entre 0 et 300" });
        if (attaques !== null && !(Array.isArray(attaques) && attaques.every((a) => typeof a === "string" && ids.has(a)) && new Set(attaques).size === attaques.length))
            throw Errors.validation({ [band]: "une attaque que cette créature n'a pas" });
        if (Array.isArray(attaques) && attaques.length > MAX_ATTACKS) throw Errors.validation({ [band]: `au plus ${MAX_ATTACKS} attaques` });
        const s = { pv: pv as number | null, coups: coups as number | null, attaques: attaques as string[] | null };
        writes.push({ band: Number(band), s: s.pv === null && s.coups === null && s.attaques === null ? null : s });
    }
    const now = nowIso();
    await ctx.env.DB.batch(
        writes.map(({ band, s }) =>
            s === null
                ? ctx.env.DB.prepare("DELETE FROM outremonde_creatures WHERE enemy = ?1 AND band = ?2").bind(c.id, band)
                : ctx.env.DB.prepare(
                      `INSERT INTO outremonde_creatures (enemy, band, pv, coups, attaques, updated_by, updated_by_username, updated_at)
                       VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)
                       ON CONFLICT(enemy, band) DO UPDATE SET pv = excluded.pv, coups = excluded.coups, attaques = excluded.attaques,
                         updated_by = excluded.updated_by, updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at`,
                  ).bind(c.id, band, s.pv, s.coups, s.attaques === null ? null : JSON.stringify(s.attaques), auth.player.id, auth.player.username, now),
        ),
    );
    await audit(ctx, auth.player.id, "admin_outremonde_creatures", { enemy: c.id, bands, by_username: auth.player.username });
    return siteList(ctx);
}
