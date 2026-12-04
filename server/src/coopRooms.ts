// 2.121: the rooms of the cooperation, around their invitations (docs/COOP.md § 14).
//
// * One invitation per room and invited player (coop_invitations, migration 0270): inviting again
//   refreshes it and its notification, never a second one (coop.ts invite). « Invitations reçues »
//   (GET /coop/invitations) reads that table — no longer the notifications — and only the rooms still
//   open that still invite the player.
// * The host cancels an invitation (DELETE /coop/rooms/{room}/invitations/{player}): the room forgets
//   it (a player already in its lobby with it leaves), the invited player no longer sees it nor its
//   notification, and cannot enter with it any more.
// * A room is private (invitation only, the default) or public (PATCH /coop/rooms/{room}): a public
//   room is listed for every connected player (GET /coop/rooms/public) until it is full or its game
//   starts; anyone may enter it then (coop.ts enterRoom) — never a player blocked by one of its players,
//   or who blocked one of them, who neither sees it nor enters it.
// * The invitations of an administrator to a test of Asterion (raidTests.ts) come with the coop's own
//   (`raid_tests`), so that « Invitations reçues » shows them too.
//
// The player is always the session's; a room is always asked to its object (its host, its seats, its
// invitations, its visibility): nothing the game sends about a room is believed.

import { requireAuth } from "./auth";
import { INVITE_TTL_MS, MAX_PLAYERS, ask, type RoomStatus } from "./coop";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { RULES, rateLimit } from "./ratelimit";
import { pendingSummary } from "./raidTests";
import { Validator } from "./validate";

const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
/** A room whose line was not written again for this long is not listed (its object went away). */
export const ROOM_SILENCE_MS = 90_000;
/** Public rooms listed at most. */
export const MAX_PUBLIC_ROOMS = 30;

/** The room `roomId` hosted by me, before its game starts (else 404 / 409). */
async function myOpenRoom(ctx: Ctx, me: string): Promise<{ roomId: string; st: RoomStatus }> {
    const roomId = ctx.params.roomId ?? "";
    if (!ID_RE.test(roomId)) throw Errors.notFound("ROOM_NOT_FOUND", "Salon introuvable.");
    const st = await ask<RoomStatus>(ctx.env, roomId, "/status");
    if (!st.exists || st.raid || st.test || st.host !== me) throw Errors.notFound("ROOM_NOT_FOUND", "Salon introuvable.");
    if (st.started) throw Errors.conflict("ROOM_STARTED", "La partie a déjà commencé.");
    return { roomId, st };
}

/**
 * GET /coop/invitations : the rooms I was invited to in the last 2 hours, one line per room (the newest
 * invitation of it), still open and still inviting me, never a host I blocked or who blocked me; a room
 * whose game started only while I hold a seat in it (to come back). 2.121: `raid_tests`, an
 * administrator's invitations to a test of Asterion still to answer (raidTests.ts pendingJson).
 */
export async function invitations(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const since = new Date(Date.now() - INVITE_TTL_MS).toISOString();
    let rows: { room_id: string; level_id: string; title: string; updated_at: string; host_id: string; host: string }[] = [];
    try {
        rows = (
            await ctx.env.DB.prepare(
                `SELECT i.room_id, i.level_id, i.title, i.updated_at, p.id AS host_id, p.username AS host
                 FROM coop_invitations i JOIN players p ON p.id = i.host_id
                 WHERE i.player_id = ?1 AND i.status = 'pending' AND i.updated_at >= ?2 AND p.account_status = 'active'
                   AND NOT EXISTS (SELECT 1 FROM player_blocks b WHERE (b.player_id = ?1 AND b.blocked_id = p.id) OR (b.player_id = p.id AND b.blocked_id = ?1))
                 ORDER BY i.updated_at DESC LIMIT 10`,
            )
                .bind(me, since)
                .all<{ room_id: string; level_id: string; title: string; updated_at: string; host_id: string; host: string }>()
        ).results;
    } catch {
        rows = []; // before migration 0270
    }
    const out = [];
    for (const r of rows) {
        const st = await ask<RoomStatus>(ctx.env, r.room_id, "/status");
        if (!st.exists || st.raid || st.test || !st.invited.includes(me)) continue;
        const seated = st.seats.filter((s) => !s.vacant && s.player_id).map((s) => s.player_id);
        if (st.started && !seated.includes(me)) continue;
        out.push({
            room: r.room_id,
            title: r.title,
            level: r.level_id,
            host: { id: r.host_id, username: r.host },
            started: st.started,
            players: seated.length,
            max_players: MAX_PLAYERS,
            at: r.updated_at,
        });
    }
    return json(ctx, { invitations: out, raid_tests: await pendingSummary(ctx.env.DB, me), server_time: nowIso() });
}

/**
 * DELETE /coop/rooms/{roomId}/invitations/{playerId} : the host cancels an invitation they sent, before the
 * game starts. The room forgets it (a player already in its lobby with it leaves at once: END « invitation
 * annulée »), the invitation and its notification disappear for the invited player.
 */
export async function cancelInvitation(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.coopInvite, "player:" + me);
    const { roomId, st } = await myOpenRoom(ctx, me);
    const target = ctx.params.playerId ?? "";
    if (!ID_RE.test(target) || !st.invited.includes(target)) throw Errors.notFound("INVITATION_NOT_FOUND", "Invitation introuvable.");
    await ask(ctx.env, roomId, "/uninvite", { player_id: target });
    const db = ctx.env.DB;
    try {
        await db
            .prepare("UPDATE coop_invitations SET status = 'cancelled', updated_at = ?3 WHERE room_id = ?1 AND player_id = ?2")
            .bind(roomId, target, nowIso())
            .run();
    } catch {
        /* before migration 0270 */
    }
    // Its notification too (with the room's key since 2.121, by its data before).
    await db
        .prepare(
            `DELETE FROM notifications WHERE player_id = ?1 AND kind = 'coop_invite'
               AND (group_key = ?2 OR json_extract(data, '$.room') = ?3)`,
        )
        .bind(target, "coop_invite:" + roomId, roomId)
        .run();
    return json(ctx, { cancelled: target });
}

/** PATCH /coop/rooms/{roomId} {visibility: "public" | "private"} : the host opens the room to everyone, or closes it to invitations only. */
export async function updateRoom(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.coopWrite, "player:" + me);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["visibility"]);
    const visibility = v.oneOf("visibility", ["public", "private"] as const)!;
    v.done();
    const { roomId } = await myOpenRoom(ctx, me);
    const st = await ask<RoomStatus & { error?: string }>(ctx.env, roomId, "/visibility", { visibility });
    if (st.error === "started") throw Errors.conflict("ROOM_STARTED", "La partie a déjà commencé.");
    return json(ctx, { room: { id: roomId, visibility: st.visibility ?? visibility } });
}

interface PublicRow {
    id: string;
    host_id: string;
    host: string;
    source: string;
    level_id: string;
    version: number | null;
    title: string;
    extreme: number;
    players: number;
    max_players: number;
    level_hash: string | null;
    rules: number | null;
    created_at: string;
}

/**
 * GET /coop/rooms/public : the public rooms a connected player may join now — not full, not started, heard
 * from in the last 90 s —, newest first, never my own, never one where a player blocked me or I blocked one
 * of its players. Each says its level (campaign or community, its version and fingerprint), its host, its
 * places taken out of 3, its mode (EXTRÊME: ranked by progression; else by time) and the rules of
 * cooperation it plays (a game of another version cannot join it).
 */
export async function publicRooms(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const fresh = new Date(Date.now() - ROOM_SILENCE_MS).toISOString();
    let rows: PublicRow[] = [];
    try {
        rows = (
            await ctx.env.DB.prepare(
                `SELECT r.id, r.host_id, p.username AS host, r.source, r.level_id, r.version, r.title, r.extreme, r.players, r.max_players,
                        r.level_hash, r.rules, r.created_at
                 FROM coop_rooms r JOIN players p ON p.id = r.host_id
                 WHERE r.visibility = 'public' AND r.started = 0 AND r.players >= 1 AND r.players < r.max_players AND r.seen_at >= ?2
                   AND p.account_status = 'active' AND r.host_id <> ?1
                   AND NOT EXISTS (SELECT 1 FROM json_each(r.members) m WHERE m.value = ?1)
                   AND NOT EXISTS (SELECT 1 FROM player_blocks b
                                   WHERE (b.player_id = ?1 AND (b.blocked_id = r.host_id OR b.blocked_id IN (SELECT value FROM json_each(r.members))))
                                      OR (b.blocked_id = ?1 AND (b.player_id = r.host_id OR b.player_id IN (SELECT value FROM json_each(r.members)))))
                 ORDER BY r.created_at DESC LIMIT ?3`,
            )
                .bind(me, fresh, MAX_PUBLIC_ROOMS)
                .all<PublicRow>()
        ).results;
    } catch {
        rows = []; // before migration 0270
    }
    return json(ctx, {
        rooms: rows.map((r) => ({
            room: r.id,
            host: { id: r.host_id, username: r.host },
            level: { source: r.source, id: r.level_id, version: r.version, title: r.title, hash: r.level_hash ?? "" },
            mode: r.extreme ? "extreme" : "time",
            players: r.players,
            max_players: r.max_players,
            rules: r.rules,
            created_at: r.created_at,
        })),
        server_time: nowIso(),
    });
}
