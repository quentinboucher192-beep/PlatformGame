// 2.217: an administrator's remarks on the rooms of L'Outremonde. In the game's admin mode (pause › Carte › Mode admin,
// « Commenter cette salle »), an administrator's account sends a remark on the room Nova stands in; the site shows each
// one with how far its handling went (Admin › Config › Commentaires des salles).
//
// The remarks are kept in D1 (outremonde_comments) and copied, all of them, to R2 `outremonde/commentaires.json` after
// each one: the developer reads that copy (wrangler r2 object get) and answers in R2 `outremonde/commentaires_suivi.json`
// ({id: {status, note: {fr, en}, version, rooms}}), which the site reads back. That file is checked like any input: a
// status outside STATUSES, or a field of the wrong kind, is left out.

import { requireAdminRole } from "./adminRoles";
import { audit } from "./auth";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";

export const TEXT_MAX = 1000;
const COPY_KEY = "outremonde/commentaires.json";
const SUIVI_KEY = "outremonde/commentaires_suivi.json";
/** 2.219: the rooms being changed, as the version being made has them (server/scripts/outremonde-apercu.mjs). */
export const APERCU_KEY = "outremonde/apercu.json";
const LIST_MAX = 500;
/** Read, being looked at, fixed (with the version that brings it), not kept. None: sent, not read yet. */
export const STATUSES = ["lu", "en_cours", "corrige", "ecarte"] as const;
const ROOM = /^[a-z0-9_-]{1,40}$/;
const VERSION = /^\d{1,3}\.\d{1,4}\.\d{1,4}$/;

type Row = { id: number; room_id: string; text: string; game_version: string; created_by_username: string; created_at: string };
type Suivi = { status: (typeof STATUSES)[number]; note: { fr: string; en: string }; version: string | null; rooms: string[] };

async function rows(ctx: Ctx): Promise<Row[]> {
    return (
        await ctx.env.DB.prepare(
            "SELECT id, room_id, text, game_version, created_by_username, created_at FROM outremonde_comments ORDER BY id DESC LIMIT ?1",
        )
            .bind(LIST_MAX)
            .all<Row>()
    ).results;
}

const str = (v: unknown, max: number): string => (typeof v === "string" ? v.slice(0, max) : "");

/** The developer's answers, as far as they are well formed (a missing or broken file: none). */
async function suivi(ctx: Ctx): Promise<Map<number, Suivi>> {
    const out = new Map<number, Suivi>();
    const obj = await ctx.env.STORAGE.get(SUIVI_KEY).catch(() => null);
    if (!obj) return out;
    let data: unknown;
    try {
        data = JSON.parse(await obj.text());
    } catch {
        return out;
    }
    if (!data || typeof data !== "object" || Array.isArray(data)) return out;
    for (const [k, v] of Object.entries(data as Record<string, unknown>)) {
        const id = Number(k);
        if (!Number.isInteger(id) || id <= 0 || !v || typeof v !== "object") continue;
        const s = v as Record<string, unknown>;
        if (!STATUSES.includes(s.status as Suivi["status"])) continue;
        const note = s.note && typeof s.note === "object" ? (s.note as Record<string, unknown>) : {};
        const version = typeof s.version === "string" && VERSION.test(s.version) ? s.version : null;
        const rooms = Array.isArray(s.rooms) ? s.rooms.filter((r): r is string => typeof r === "string" && ROOM.test(r)).slice(0, 200) : [];
        out.set(id, { status: s.status as Suivi["status"], note: { fr: str(note.fr, 2000), en: str(note.en, 2000) }, version, rooms });
    }
    return out;
}

/** POST /outremonde/comments (the game, an administrator's session): {room, text, version}. */
export async function post(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    await rateLimit(ctx, RULES.adminWrite, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 8 * 1024);
    const room = body.room, version = body.version;
    const text = typeof body.text === "string" ? body.text.trim() : "";
    if (typeof room !== "string" || !ROOM.test(room)) throw Errors.validation([{ field: "room", message: "salle inconnue" }]);
    if (text.length === 0 || text.length > TEXT_MAX) throw Errors.validation([{ field: "text", message: "un commentaire de 1 à 1 000 caractères" }]);
    if (typeof version !== "string" || !VERSION.test(version)) throw Errors.validation([{ field: "version", message: "version du jeu illisible" }]);
    const now = nowIso();
    const r = await ctx.env.DB.prepare(
        `INSERT INTO outremonde_comments (room_id, text, game_version, created_by, created_by_username, created_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6) RETURNING id`,
    )
        .bind(room, text, version, auth.player.id, auth.player.username, now)
        .first<{ id: number }>();
    await audit(ctx, auth.player.id, "admin_outremonde_comment", { room, id: r?.id ?? null });
    // The developer's copy: every remark, newest first. A failed copy leaves the remark kept (D1); the next one rewrites it.
    await ctx.env.STORAGE.put(COPY_KEY, JSON.stringify({ updated_at: now, comments: await rows(ctx) }, null, 1), {
        httpMetadata: { contentType: "application/json" },
    }).catch(() => undefined);
    return json(ctx, { id: r?.id ?? null }, { status: 201 });
}

/** GET /site/config/comments (site.ts, requireSite): the remarks, newest first, each with its follow-up. */
export async function siteList(ctx: Ctx): Promise<Response> {
    const answers = await suivi(ctx);
    return json(ctx, {
        comments: (await rows(ctx)).map((r) => ({
            id: r.id,
            room: r.room_id,
            text: r.text,
            version: r.game_version,
            by: r.created_by_username,
            at: r.created_at,
            suivi: answers.get(r.id) ?? null,
        })),
    });
}
