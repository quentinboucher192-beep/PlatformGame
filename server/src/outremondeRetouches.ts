// 2.228: a room of L'Outremonde touched up by an administrator in the game's level editor (pause › Carte › Mode admin ›
// « Éditer cette salle », docs/OUTREMONDE_VOYAGE.md « Éditer une salle »). The game sends the room's own objects and
// events; nothing of it is trusted: the room must be one of this server's world (wikiOutremonde.generated.json), every
// object a well-formed one whose centre is in that room by the rule the game and the generator share (the smallest room
// holding it, a recoin two tiles deeper), every event started by one of those objects.
//
// Kept in D1 (outremonde_retouches: who, when, how much) and R2 `outremonde/retouches/<id>.json` (the touch-up, rebuilt
// from the checked fields only), with an index of all of them in `outremonde/retouches.json` for the developer's pull
// (tools/release/pull_retouches.sh). The site lists them with where each one is (Admin › Config › Retouches des salles):
// in the world when the world bundled here or the world published since (R2 `outremonde/actuel.json`) names it.

import outremonde from "./wikiOutremonde.generated.json";
import { requireAdminRole } from "./adminRoles";
import { byteHeaders } from "./assetPack";
import { audit } from "./auth";
import { ApiError, Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";

const INDEX_KEY = "outremonde/retouches.json";
const MANIFEST_KEY = "outremonde/actuel.json";
const key = (id: number) => `outremonde/retouches/${id}.json`;
export const MAX_BYTES = 1024 * 1024;
export const MAX_OBJECTS = 4000;
export const MAX_EVENTS = 500;
const LIST_MAX = 500;
const ID = /^[A-Za-z0-9_.:-]{1,64}$/;
const TYPE = /^[a-z0-9_]{1,48}$/;
const LAYER = /^[A-Za-z0-9_-]{1,40}$/;
const WORD = /^[a-z0-9_]{1,40}$/;
const VERSION = /^\d{1,3}\.\d{1,4}\.\d{1,4}$/;
/** The game's own layer and start (game/outremonde/Retouche.h): never part of what is sent. */
const LOCKED_LAYER = "retouche_autour";
const ADDED_START = "retouche_depart";

type Box = [number, number, number, number];
type Room = { id: string; region: string; box: Box };
/** Every room of the world this server was delivered with, its box as the game counts it (a recoin: two tiles deeper). */
const ROOMS: Room[] = Object.values(outremonde.regions).flatMap((g) =>
    g.rooms.map((r) => {
        const [x, y, w, h] = r.rect as Box;
        return { id: r.id, region: r.region, box: [x, y, w, h + (r.id.startsWith("recoin_") ? 32 : 0)] as Box };
    }),
);
const BY_ID = new Map(ROOMS.map((r) => [r.id, r]));

const inBox = (b: Box, px: number, py: number) => b[0] <= px && px < b[0] + b[2] && b[1] <= py && py < b[1] + b[3];
const overlaps = (a: Box, b: Box) => a[0] < b[0] + b[2] && b[0] < a[0] + a[2] && a[1] < b[1] + b[3] && b[1] < a[1] + a[3];

/** The id of the room that owns the point among `near`: the smallest holding it (Layout::roomAt). */
function owner(near: Room[], px: number, py: number): string | null {
    let best: Room | null = null;
    for (const r of near) if (inBox(r.box, px, py) && (!best || r.box[2] * r.box[3] < best.box[2] * best.box[3])) best = r;
    return best?.id ?? null;
}

const refuse = (code: string, message: string, details?: unknown) => new ApiError(400, code, message, details);
const isObj = (v: unknown): v is Record<string, unknown> => !!v && typeof v === "object" && !Array.isArray(v);
const finite = (v: unknown, lim = 1e6): v is number => typeof v === "number" && Number.isFinite(v) && Math.abs(v) <= lim;

/** One object, rebuilt from its checked fields only. */
function cleanObject(o: unknown, i: number): Record<string, unknown> {
    if (!isObj(o)) throw refuse("RETOUCHE_OBJET", "Un objet de la retouche est illisible.", { index: i });
    const { id, type, layer, rect, rotation, flipX, z, props } = o;
    if (typeof id !== "string" || !ID.test(id) || id === ADDED_START) throw refuse("RETOUCHE_OBJET", "Un objet de la retouche est illisible.", { index: i });
    if (typeof type !== "string" || !TYPE.test(type)) throw refuse("RETOUCHE_OBJET", "Un objet de la retouche est illisible.", { id });
    if (layer !== undefined && (typeof layer !== "string" || !LAYER.test(layer) || layer === LOCKED_LAYER))
        throw refuse("RETOUCHE_OBJET", "Un objet de la retouche est illisible.", { id });
    if (!Array.isArray(rect) || rect.length !== 4 || !rect.every((n) => finite(n)) || !((rect as Box)[2] > 0 && (rect as Box)[3] > 0) || (rect as Box)[2] > 1e5 || (rect as Box)[3] > 1e5)
        throw refuse("RETOUCHE_OBJET", "Un objet de la retouche est illisible.", { id });
    if ((rotation !== undefined && !finite(rotation, 360)) || (flipX !== undefined && typeof flipX !== "boolean"))
        throw refuse("RETOUCHE_OBJET", "Un objet de la retouche est illisible.", { id });
    if ((z !== undefined && !(Number.isInteger(z) && Math.abs(z as number) <= 1000)) || (props !== undefined && !isObj(props)))
        throw refuse("RETOUCHE_OBJET", "Un objet de la retouche est illisible.", { id });
    const out: Record<string, unknown> = { id, type, layer: layer ?? "gameplay", rect };
    if (rotation) out.rotation = rotation;
    if (flipX) out.flipX = true;
    if (z) out.z = z;
    if (props && Object.keys(props).length) out.props = props;
    return out;
}

/** One event, rebuilt the same way; its source must be one of the room's objects sent. */
function cleanEvent(e: unknown, ids: Set<string>): Record<string, unknown> {
    if (!isObj(e)) throw refuse("RETOUCHE_EVENEMENT", "Un événement de la retouche est illisible.");
    const { id, name, source, trigger, once, delay, params, actions } = e;
    if (typeof id !== "string" || !ID.test(id) || typeof trigger !== "string" || !WORD.test(trigger))
        throw refuse("RETOUCHE_EVENEMENT", "Un événement de la retouche est illisible.", { id });
    if (typeof source !== "string" || !ids.has(source))
        throw refuse("RETOUCHE_EVENEMENT", "Un événement part d'un objet qui n'est pas dans la salle.", { id, source });
    if ((once !== undefined && typeof once !== "boolean") || (delay !== undefined && !(finite(delay, 3600) && delay >= 0)))
        throw refuse("RETOUCHE_EVENEMENT", "Un événement de la retouche est illisible.", { id });
    if ((name !== undefined && (typeof name !== "string" || name.length > 80)) || (params !== undefined && !isObj(params)))
        throw refuse("RETOUCHE_EVENEMENT", "Un événement de la retouche est illisible.", { id });
    if (!Array.isArray(actions) || actions.length > 64 || !actions.every((a) => isObj(a) && typeof a.type === "string" && WORD.test(a.type)))
        throw refuse("RETOUCHE_EVENEMENT", "Un événement de la retouche est illisible.", { id });
    const out: Record<string, unknown> = { id, source, trigger, once: once ?? true, actions };
    if (name) out.name = name;
    if (delay) out.delay = delay;
    if (params && Object.keys(params).length) out.params = params;
    return out;
}

/** What is kept of a touch-up the game sent: the room, its objects and events, all checked (throws otherwise). */
export function cleanRetouche(body: Record<string, unknown>): { room: Room; objects: Record<string, unknown>[]; events: Record<string, unknown>[] } {
    const room = typeof body.room === "string" ? BY_ID.get(body.room) : undefined;
    if (!room) throw refuse("RETOUCHE_SALLE", "Cette salle n'est pas dans le monde du serveur.");
    if (!Array.isArray(body.objects) || body.objects.length === 0 || body.objects.length > MAX_OBJECTS)
        throw refuse("RETOUCHE_OBJETS", "La retouche doit tenir entre 1 et 4 000 objets.");
    if (!Array.isArray(body.events) || body.events.length > MAX_EVENTS) throw refuse("RETOUCHE_EVENEMENTS", "La retouche tient au plus 500 événements.");
    const near = ROOMS.filter((r) => overlaps(r.box, room.box));
    const objects = body.objects.map(cleanObject);
    const ids = new Set<string>();
    for (const o of objects) {
        const id = o.id as string;
        if (ids.has(id)) throw refuse("RETOUCHE_DOUBLON", "Deux objets de la retouche ont le même identifiant.", { id });
        ids.add(id);
        const [x, y, w, h] = o.rect as Box;
        if (owner(near, x + w / 2, y + h / 2) !== room.id) throw refuse("RETOUCHE_HORS_SALLE", "Un objet est hors de la salle : remets-le dedans.", { id });
    }
    const events = body.events.map((e) => cleanEvent(e, ids));
    const eventIds = new Set<string>();
    for (const e of events) {
        if (eventIds.has(e.id as string)) throw refuse("RETOUCHE_DOUBLON", "Deux événements de la retouche ont le même identifiant.", { id: e.id });
        eventIds.add(e.id as string);
    }
    return { room, objects, events };
}

type Row = { id: number; room_id: string; game_version: string; objects: number; events: number; created_by_username: string; created_at: string };

async function rows(ctx: Ctx): Promise<Row[]> {
    return (
        await ctx.env.DB.prepare(
            "SELECT id, room_id, game_version, objects, events, created_by_username, created_at FROM outremonde_retouches ORDER BY id DESC LIMIT ?1",
        )
            .bind(LIST_MAX)
            .all<Row>()
    ).results;
}

/** POST /outremonde/retouches (the game, an administrator's session): {room, objects, events, version}. */
export async function post(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    await rateLimit(ctx, RULES.adminWrite, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, MAX_BYTES);
    if (typeof body.version !== "string" || !VERSION.test(body.version)) throw Errors.validation([{ field: "version", message: "version du jeu illisible" }]);
    const { room, objects, events } = cleanRetouche(body);
    const now = nowIso();
    const r = await ctx.env.DB.prepare(
        `INSERT INTO outremonde_retouches (room_id, game_version, objects, events, created_by, created_by_username, created_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7) RETURNING id`,
    )
        .bind(room.id, body.version, objects.length, events.length, auth.player.id, auth.player.username, now)
        .first<{ id: number }>();
    const id = r!.id;
    const stored = { format: "cosmic-outremonde-retouche", id, room: room.id, rect: room.box, version: body.version, by: auth.player.username, at: now, objects, events };
    try {
        await ctx.env.STORAGE.put(key(id), JSON.stringify(stored), { httpMetadata: { contentType: "application/json" } });
    } catch {
        // Without its file the row means nothing: taken back, and the game is told it was not kept.
        await ctx.env.DB.prepare("DELETE FROM outremonde_retouches WHERE id = ?1").bind(id).run();
        throw new ApiError(503, "STORAGE_UNAVAILABLE", "La retouche n'a pas pu être gardée : réessaie dans un moment.");
    }
    await audit(ctx, auth.player.id, "admin_outremonde_retouche", { room: room.id, id, objects: objects.length });
    // The developer's index of all of them, newest first; a failed copy is rewritten by the next touch-up.
    await ctx.env.STORAGE.put(INDEX_KEY, JSON.stringify({ updated_at: now, retouches: await rows(ctx) }, null, 1), {
        httpMetadata: { contentType: "application/json" },
    }).catch(() => undefined);
    return json(ctx, { id, room: room.id }, { status: 201 });
}

/** room → id of the touch-up in it, from a world summary (`retouches`), only what is well formed. */
function appliedFrom(o: unknown, into: Map<string, number>) {
    if (!isObj(o)) return;
    for (const [room, id] of Object.entries(o)) if (BY_ID.has(room) && Number.isInteger(id) && (id as number) > 0) into.set(room, Math.max(into.get(room) ?? 0, id as number));
}

/** The touch-ups in the world players get: the one bundled with this server, or the one published since. */
async function applied(ctx: Ctx): Promise<Map<string, number>> {
    const out = new Map<string, number>();
    appliedFrom((outremonde.index.world as { retouches?: unknown }).retouches, out);
    const obj = await ctx.env.STORAGE.get(MANIFEST_KEY).catch(() => null);
    if (obj) {
        try {
            appliedFrom((JSON.parse(await obj.text()) as { retouches?: unknown }).retouches, out);
        } catch {
            // a manifest that does not read names none
        }
    }
    return out;
}

/** GET /site/config/retouches (site.ts, requireSite): every touch-up, newest first, with where it is. */
export async function siteList(ctx: Ctx): Promise<Response> {
    const inWorld = await applied(ctx);
    const newest = new Map<string, number>();
    const list = (await rows(ctx)).map((r) => {
        const etat = inWorld.get(r.room_id) === r.id ? "appliquee" : (newest.get(r.room_id) ?? 0) > r.id ? "remplacee" : "en_attente";
        if (!newest.has(r.room_id)) newest.set(r.room_id, r.id);
        const room = BY_ID.get(r.room_id);
        return { id: r.id, room: r.room_id, region: room?.region ?? null, rect: room?.box ?? null, version: r.game_version, by: r.created_by_username, at: r.created_at, objects: r.objects, events: r.events, etat };
    });
    return json(ctx, { retouches: list });
}

/** GET /site/config/retouches/{id}: the touch-up as kept (its objects, for the drawing), never cached. */
export async function siteFile(ctx: Ctx, idText: string): Promise<Response> {
    const id = Number(idText);
    if (!/^\d{1,9}$/.test(idText) || id <= 0) throw Errors.notFound("NO_RETOUCHE", "Retouche introuvable.");
    const obj = await ctx.env.STORAGE.get(key(id)).catch(() => null);
    if (!obj) throw Errors.notFound("NO_RETOUCHE", "Retouche introuvable.");
    return new Response(obj.body, {
        headers: byteHeaders(ctx, { "content-type": "application/json; charset=utf-8", "content-length": String(obj.size), "cache-control": "private, no-store" }),
    });
}
