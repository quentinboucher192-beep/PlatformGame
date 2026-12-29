// 2.235: the settings of Nova's forms in L'Outremonde (docs/OUTREMONDE.md « Les formes de Nova », Réglages): every
// number that makes a form (its size, its speeds, its jump, its control in the air, what a blow costs it, the momentum
// of the Boule, the spring of the Ressort, the rotor of the Hélico…), with its value of origin and its bounds. An
// administrator changes them here (Admin › Config › Formes de Nova); the games read them (GET /outremonde/formes,
// public), write them into the next visit built and keep them for offline play. The same table as the game's
// (game/outremonde/FormesReglages.cpp: tests/test_outremonde_reglages.cpp compares them); the French names are the
// site's (site/config.js, FORME_REGLAGES).

import { audit } from "./auth";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";

export type Reglage = { id: string; origine: number; min: number; max: number; entier?: boolean };

/** The forms in the order of the site's sections (the wheel's), each with its settings in the game's order. */
export const FORMES: { forme: string; reglages: Reglage[] }[] = [
    {
        forme: "mini",
        reglages: [
            { id: "mini.largeur", origine: 6, min: 2, max: 32 },
            { id: "mini.hauteur", origine: 10, min: 2, max: 40 },
            { id: "mini.saut", origine: 30, min: 2, max: 200 },
            { id: "mini.vitesse", origine: 0.85, min: 0.1, max: 4 },
            { id: "mini.mur_x", origine: 0.8, min: 0, max: 4 },
            { id: "mini.attaque_x", origine: 14, min: 1, max: 64 },
            { id: "mini.attaque_y", origine: 12, min: 1, max: 64 },
            { id: "mini.recul_x", origine: 0.8, min: 0, max: 4 },
            { id: "mini.recul_y", origine: 0.75, min: 0, max: 4 },
            { id: "mini.coups", origine: 2, min: 1, max: 10, entier: true },
        ],
    },
    {
        forme: "foreuse",
        reglages: [
            { id: "foreuse.largeur", origine: 14, min: 2, max: 32 },
            { id: "foreuse.hauteur", origine: 12, min: 2, max: 40 },
            { id: "foreuse.vitesse", origine: 52, min: 5, max: 600 },
            { id: "foreuse.marche", origine: 36, min: 5, max: 600 },
            { id: "foreuse.air", origine: 0.5, min: 0, max: 4 },
            { id: "foreuse.recul", origine: 0.6, min: 0, max: 4 },
            { id: "foreuse.creuse", origine: 150, min: 10, max: 800 },
            { id: "foreuse.creuse_elan", origine: 1400, min: 50, max: 10000 },
            { id: "foreuse.coups", origine: 1, min: 1, max: 10, entier: true },
        ],
    },
    {
        forme: "boule",
        reglages: [
            { id: "boule.largeur", origine: 14, min: 2, max: 32 },
            { id: "boule.hauteur", origine: 14, min: 2, max: 40 },
            { id: "boule.vitesse", origine: 2, min: 0.1, max: 6 },
            { id: "boule.saut", origine: 40, min: 2, max: 200 },
            { id: "boule.elan", origine: 250, min: 10, max: 4000 },
            { id: "boule.roule", origine: 120, min: 0, max: 4000 },
            { id: "boule.frein", origine: 430, min: 10, max: 8000 },
            { id: "boule.air_pousse", origine: 0.6, min: 0, max: 4 },
            { id: "boule.air_libre", origine: 0.25, min: 0, max: 4 },
            { id: "boule.rebond_min", origine: 60, min: 0, max: 800 },
            { id: "boule.rebond_garde", origine: 0.7, min: 0, max: 1.5 },
            { id: "boule.gouttiere_poids", origine: 0.5, min: 0, max: 4 },
            { id: "boule.gouttiere_pousse", origine: 60, min: 0, max: 2000 },
            { id: "boule.gouttiere_prise", origine: 1.5, min: 0.1, max: 8 },
            { id: "boule.gouttiere_max", origine: 1.4, min: 0.5, max: 5 },
            { id: "boule.gouttiere_choc", origine: 0.5, min: 0, max: 1.5 },
            { id: "boule.battant", origine: 240, min: 0, max: 1000 },
            { id: "boule.coups", origine: 1, min: 1, max: 10, entier: true },
        ],
    },
    {
        forme: "geante",
        reglages: [
            { id: "geante.taille", origine: 2, min: 0.5, max: 4 },
            { id: "geante.vitesse", origine: 0.6, min: 0.1, max: 4 },
            { id: "geante.elan", origine: 0.6, min: 0.05, max: 4 },
            { id: "geante.virage", origine: 0.5, min: 0.05, max: 4 },
            { id: "geante.saut", origine: 34, min: 2, max: 200 },
            { id: "geante.mur_x", origine: 0.6, min: 0, max: 4 },
            { id: "geante.grimpe", origine: 0.6, min: 0, max: 4 },
            { id: "geante.nage", origine: 0.6, min: 0, max: 4 },
            { id: "geante.attaque", origine: 1.8, min: 0.1, max: 6 },
            { id: "geante.degats", origine: 2, min: 0, max: 10 },
            { id: "geante.recul", origine: 0.4, min: 0, max: 4 },
            { id: "geante.ecrase", origine: 0.55, min: 0, max: 2 },
            { id: "geante.brise", origine: 1.5, min: 0, max: 32 },
            { id: "geante.coups", origine: 1, min: 1, max: 10, entier: true },
        ],
    },
    {
        forme: "poisson",
        reglages: [
            { id: "poisson.largeur", origine: 14, min: 2, max: 32 },
            { id: "poisson.hauteur", origine: 10, min: 2, max: 40 },
            { id: "poisson.bond", origine: 14, min: 1, max: 200 },
            { id: "poisson.vitesse", origine: 0.4, min: 0.05, max: 4 },
            { id: "poisson.mur_x", origine: 0.4, min: 0, max: 4 },
            { id: "poisson.grimpe", origine: 0.4, min: 0, max: 4 },
            { id: "poisson.nage", origine: 220, min: 10, max: 1000 },
            { id: "poisson.courant", origine: 0.25, min: 0, max: 2 },
            { id: "poisson.brasse", origine: 900, min: 20, max: 8000 },
            { id: "poisson.arret", origine: 600, min: 20, max: 8000 },
            { id: "poisson.surface", origine: 0.6, min: 0, max: 1 },
            { id: "poisson.coups", origine: 1, min: 1, max: 10, entier: true },
        ],
    },
    {
        forme: "ressort",
        reglages: [
            { id: "ressort.largeur", origine: 10, min: 2, max: 32 },
            { id: "ressort.hauteur", origine: 18, min: 2, max: 40 },
            { id: "ressort.foulee", origine: 130, min: 5, max: 600 },
            { id: "ressort.grimpe", origine: 0.5, min: 0, max: 4 },
            { id: "ressort.pas", origine: 16, min: 1, max: 200 },
            { id: "ressort.saut_court", origine: 40, min: 1, max: 400 },
            { id: "ressort.saut_charge", origine: 150, min: 1, max: 600 },
            { id: "ressort.charge", origine: 0.8, min: 0.05, max: 5 },
            { id: "ressort.mur", origine: 40, min: 0, max: 400 },
            { id: "ressort.mur_libre", origine: 0.35, min: 0, max: 2 },
            { id: "ressort.mur_vitesse", origine: 60, min: 0, max: 800 },
            { id: "ressort.mega", origine: 210, min: 1, max: 800 },
            { id: "ressort.mega_avant", origine: 0.08, min: 0, max: 0.5 },
            { id: "ressort.mega_apres", origine: 0.05, min: 0, max: 0.5 },
            { id: "ressort.coups", origine: 1, min: 1, max: 10, entier: true },
        ],
    },
    {
        forme: "ombre",
        reglages: [
            { id: "ombre.discrete", origine: 60, min: 0, max: 600 },
            { id: "ombre.fond", origine: 0.5, min: 0.01, max: 30 },
            { id: "ombre.coups", origine: 1, min: 1, max: 10, entier: true },
        ],
    },
    {
        forme: "helico",
        reglages: [
            { id: "helico.largeur", origine: 12, min: 2, max: 32 },
            { id: "helico.hauteur", origine: 22, min: 2, max: 40 },
            { id: "helico.vitesse", origine: 110, min: 5, max: 600 },
            { id: "helico.montee", origine: 80, min: 5, max: 600 },
            { id: "helico.montee_elan", origine: 1.5, min: 0.1, max: 8 },
            { id: "helico.rotor", origine: 3, min: 0.1, max: 60 },
            { id: "helico.repos", origine: 1.5, min: 0.01, max: 30 },
            { id: "helico.souffle", origine: 40, min: 0, max: 300 },
            { id: "helico.souffle_temps", origine: 0.4, min: 0.01, max: 10 },
            { id: "helico.coups", origine: 1, min: 1, max: 10, entier: true },
        ],
    },
];

const BY_ID = new Map(FORMES.flatMap((f) => f.reglages).map((r) => [r.id, r]));

/** A value the game may take for `r` (a finite number within its bounds, a whole number where it must be). */
export function valide(r: Reglage, n: unknown): n is number {
    return typeof n === "number" && Number.isFinite(n) && n >= r.min && n <= r.max && (!r.entier || Number.isInteger(n));
}

type Row = { id: string; value: number; updated_by_username: string; updated_at: string };

async function rows(ctx: Ctx): Promise<Row[]> {
    return (await ctx.env.DB.prepare("SELECT id, value, updated_by_username, updated_at FROM outremonde_formes").all<Row>()).results;
}

/** GET /outremonde/formes (public): the values changed by an administrator, {formes: {id: value}} (a row the game no longer knows: left out). */
export async function publicList(ctx: Ctx): Promise<Response> {
    const formes: Record<string, number> = {};
    for (const r of await rows(ctx)) {
        const def = BY_ID.get(r.id);
        if (def && valide(def, r.value)) formes[r.id] = r.value;
    }
    return json(ctx, { formes });
}

/** GET /site/config/formes (site.ts, requireSite): every form, each setting with its origin, its bounds and the value set here. */
export async function siteList(ctx: Ctx): Promise<Response> {
    const set = new Map((await rows(ctx)).map((r) => [r.id, r]));
    return json(ctx, {
        formes: FORMES.map((f) => ({
            forme: f.forme,
            reglages: f.reglages.map((r) => {
                const row = set.get(r.id);
                return {
                    id: r.id,
                    origine: r.origine,
                    min: r.min,
                    max: r.max,
                    entier: r.entier === true,
                    value: row && valide(r, row.value) ? row.value : null,
                    updated_by: row?.updated_by_username ?? null,
                    updated_at: row?.updated_at ?? null,
                };
            }),
        })),
    });
}

/** PUT /site/config/formes (site.ts, requireSite): {id: n (within its bounds) | null (its origin again)}. */
export async function sitePut(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.adminWrite, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 16 * 1024);
    const changes = Object.entries(body);
    if (changes.length === 0 || changes.length > BY_ID.size) throw Errors.validation({ body: "aucun changement" });
    for (const [id, n] of changes) {
        const r = BY_ID.get(id);
        if (!r) throw Errors.validation({ [id]: "réglage inconnu" });
        if (n !== null && !valide(r, n)) throw Errors.validation({ [id]: r.entier ? `un nombre entier entre ${r.min} et ${r.max}` : `un nombre entre ${r.min} et ${r.max}` });
    }
    const now = nowIso();
    await ctx.env.DB.batch(
        changes.map(([id, n]) =>
            n === null
                ? ctx.env.DB.prepare("DELETE FROM outremonde_formes WHERE id = ?1").bind(id)
                : ctx.env.DB.prepare(
                      `INSERT INTO outremonde_formes (id, value, updated_by, updated_by_username, updated_at) VALUES (?1, ?2, ?3, ?4, ?5)
                       ON CONFLICT(id) DO UPDATE SET value = excluded.value, updated_by = excluded.updated_by,
                         updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at`,
                  ).bind(id, n, auth.player.id, auth.player.username, now),
        ),
    );
    await audit(ctx, auth.player.id, "admin_outremonde_formes", { changes: Object.fromEntries(changes), by_username: auth.player.username });
    return siteList(ctx);
}
