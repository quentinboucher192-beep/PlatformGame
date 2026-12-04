// Watching a friend who plays a RAID (an instance of Asterion: a clan raid, a world event) or an online COOP room
// (docs/online/API.md §8.7 ter, docs/RAIDS.md §45, docs/COOP.md §11). The solo run streams itself (spectate.ts); a
// raid or a coop room already runs on a relay (coop.ts, the CoopRoom Durable Object) that gives every step to its
// games, so a friend watches it there: a socket that only receives, the game re-simulated from the relay's history
// exactly as a raid's spectator does it (NetCoopLink::kWatcherSeat).
//
// The same rules as the solo run (spectate.ts: mayWatch): an accepted friendship, no block either way, the friend's
// « Mes amis peuvent me regarder jouer » and a visible presence, checked at the start and at every renewal. The
// SERVER finds the room the friend plays in, from what the relays wrote (raid_instance_members for a raid instance,
// coop_sessions for a team room), then asks that room whether the friend holds a seat and plays there now: a room id
// from the game is only ever compared with those. The room gives a WATCH KEY (random, valid FRIEND_LEASE_MS: 15 s) that
// the game renews every few seconds through this route; a key not renewed (the friendship ended, a block, the setting
// off) ends its socket. Turning the setting off or hiding the presence ends them at once (players.ts).
//
// The player watched is never told: no counter, no list, no log; the room knows whom a key watches, never who holds
// it. A friend's spectator never holds a seat, never sends an input, never reads the chat, and is counted apart (32 per
// room at most): never a place less for a player or a raid's spectator. The other players of the room are shown by
// their pseudonym only if they let their own friends watch them (setting on, presence visible); else « Joueur N ». A
// block between the spectator and any player of the room refuses the watch (the same 403 whatever the reason).

import { requireAuth } from "./auth";
import { ApiError, Errors, json, log, readJsonObject, type Bindings, type Ctx } from "./http";
import type { PlayerRow } from "./model";
import brasDroitJson from "./raidBranches.json";
import titanJson from "./raidTitan.json";
import { RULES, rateLimit } from "./ratelimit";
import { mayWatch, spectatable } from "./spectate";
import { Validator } from "./validate";

const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
/** The game renews its watch key this often (the room keeps one 15 s: three renewals may be lost). */
export const RENEW_SECONDS = 4;
/** A team game lasts 2 h at most (coop.ts MAX_TICKS): its session row is older, it is over. */
const COOP_WINDOW_MS = 2 * 3600 * 1000 + 10 * 60 * 1000;
/** Rooms asked at most for one answer (the friend's most recent first). */
const CANDIDATES = 3;

interface CatalogNames {
    id: string;
    name: string;
    zones: { id: number; name: string }[];
}
const TITAN = titanJson as unknown as {
    branches: { part: string; id: string }[];
    heart?: { part: string; id: string };
    catalogs: CatalogNames[];
    heart_catalog?: CatalogNames;
};
const CATALOG_NAMES: CatalogNames[] = [brasDroitJson as unknown as CatalogNames, ...TITAN.catalogs, ...(TITAN.heart_catalog ? [TITAN.heart_catalog] : [])];
/** The titan's part of a branch (« bras_droit », the folder the game loads), "" when unknown. */
const partOf = (branch: string) => TITAN.branches.find((b) => b.id === branch)?.part ?? (TITAN.heart?.id === branch ? TITAN.heart.part : "");
/** A branch's name and a zone's (« BRAS DROIT », « Biceps de basalte »: the catalog's, translated by the game). */
function namesOf(branch: string, zone: number): { branch_name: string; zone_name: string } {
    const c = CATALOG_NAMES.find((x) => x.id === branch);
    return { branch_name: c?.name ?? "", zone_name: c?.zones.find((z) => z.id === zone)?.name ?? "" };
}

interface RaidCandidate {
    kind: "raid";
    room: string;
    player: string;
    branch: string;
    group_no: number;
    zone: number;
    seat_zones: string | null;
    start_zone: number | null;
    event_kind: string;
}
interface CoopCandidate {
    kind: "coop";
    room: string;
    player: string;
}
type Candidate = RaidCandidate | CoopCandidate;

interface Lease {
    live: boolean;
    full?: boolean;
    key?: string;
    lease_ms?: number;
    kind?: "raid" | "coop";
    level?: { source: string; id: string; hash: string; title: string; version?: number };
    players?: number;
    friend_seat?: number;
    seats?: { seat: number; player_id: string; name: string; playing: boolean }[];
}

interface Status {
    exists: boolean;
    started: boolean;
    level: { source: string; id: string; title: string } | null;
    raid: unknown;
    test: unknown;
    seats: { seat: number; player_id: string; connected: boolean; vacant: boolean }[];
}

const room = (env: Bindings, id: string) => env.COOP_ROOMS.get(env.COOP_ROOMS.idFromName(id));

async function ask<T>(env: Bindings, id: string, path: string, body?: unknown): Promise<T> {
    const res = await room(env, id).fetch("https://coop" + path, body === undefined ? {} : { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify(body) });
    return (await res.json()) as T;
}

/**
 * The raid instances and team rooms where `players` play now, as the relays wrote it (the most recent first): a raid
 * instance of an event running, their seat held and in play, the group not wiped; a team room started less than 2 h ago.
 * Only candidates: the room itself says whether they play there now. `inPlayOnly` false: their seat absent too.
 */
async function candidatesOf(db: D1Database, players: string[], inPlayOnly = true): Promise<Candidate[]> {
    if (!players.length) return [];
    const now = new Date();
    const ids = JSON.stringify(players);
    const out: Candidate[] = [];
    try {
        const raids = await db
            .prepare(
                `SELECT m.player_id AS player, i.id AS room, i.branch, i.group_no, i.zone, i.seat_zones, i.start_zone, e.kind AS event_kind
                 FROM raid_instance_members m JOIN raid_instances i ON i.id = m.instance_id JOIN raid_events e ON e.id = i.event_id
                 WHERE m.player_id IN (SELECT value FROM json_each(?1)) AND m.left_at IS NULL AND (m.active = 1 OR ?3 = 0) AND i.wiped_zone IS NULL
                   AND e.published_at IS NOT NULL AND e.cancelled_at IS NULL AND e.starts_at <= ?2 AND e.ends_at > ?2
                 ORDER BY m.joined_at DESC LIMIT 60`,
            )
            .bind(ids, now.toISOString(), inPlayOnly ? 1 : 0)
            .all<Omit<RaidCandidate, "kind">>();
        for (const r of raids.results) out.push({ kind: "raid", ...r });
    } catch {
        /* before the raids' migrations */
    }
    try {
        const coops = await db
            .prepare(
                `SELECT s.room_id AS room, j.value AS player FROM coop_sessions s, json_each(s.players) j
                 WHERE s.created_at >= ?2 AND j.value IN (SELECT value FROM json_each(?1)) ORDER BY s.created_at DESC LIMIT 60`,
            )
            .bind(ids, new Date(now.getTime() - COOP_WINDOW_MS).toISOString())
            .all<{ room: string; player: string }>();
        for (const r of coops.results) if (ID_RE.test(r.room)) out.push({ kind: "coop", room: r.room, player: r.player });
    } catch {
        /* before migration 0140 */
    }
    return out;
}

/** The friend's zone in a raid instance (seat_zones, else the instance's zone). */
function zoneOf(c: RaidCandidate, seat: number): number {
    const z = (c.seat_zones ?? "").split(",").map((x) => Number(x));
    const mine = z[seat];
    return mine !== undefined && Number.isInteger(mine) && mine > 0 ? mine : c.zone;
}

/** A campaign level's name as the server knows it (never the title a host's game gave its room). */
async function campaignTitle(db: D1Database, id: string): Promise<string> {
    const row = await db.prepare("SELECT name FROM levels WHERE id = ?1").bind(id).first<{ name: string }>();
    return row?.name ?? "";
}

function forbidden(): never {
    throw Errors.forbidden("SPECTATE_FORBIDDEN", "Vous ne pouvez pas regarder ce joueur.");
}

/**
 * POST /spectate/{playerId}/room {room?, key?}: the raid instance or coop room this friend plays in now and a watch key
 * for its socket (`live: true`), or `live: false`. With the `room` and `key` of the previous answer: the same key
 * renewed while the friend still plays there (else a new room and key: the game reconnects). 403 SPECTATE_FORBIDDEN as
 * GET /spectate/{playerId}, or when a player of the room and the spectator blocked one another.
 */
export async function lease(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const other = ctx.params.playerId!;
    if (!ID_RE.test(other)) throw Errors.notFound("PLAYER_NOT_FOUND", "Joueur introuvable.");
    await rateLimit(ctx, RULES.spectateRoom, "player:" + me);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["room", "key"]);
    const wanted = v.str("room", { min: 36, max: 36, pattern: ID_RE, optional: true });
    const oldKey = v.str("key", { min: 36, max: 36, pattern: ID_RE, optional: true });
    v.done();
    const db = ctx.env.DB;
    const drop = async (roomId: string, key: string) => {
        await ask(ctx.env, roomId, "/friend-drop", { key, friend: other }).catch(() => undefined);
    };
    if (!(await mayWatch(db, me, other))) {
        // The key ends now (a key is bound to its friend: nobody else's), in a room of that player only (the server's rows).
        if (wanted && oldKey && (await candidatesOf(db, [other], false)).some((c) => c.room === wanted)) await drop(wanted, oldKey);
        forbidden();
    }
    const all = (await candidatesOf(db, [other])).filter((c) => c.player === other);
    const seen = new Set<string>();
    const order = [...all.filter((c) => c.room === wanted), ...all.filter((c) => c.room !== wanted)].filter((c) => !seen.has(c.room) && seen.add(c.room));
    let found: { c: Candidate; a: Lease } | null = null;
    let full = false;
    for (const c of order.slice(0, CANDIDATES)) {
        const a = await ask<Lease>(ctx.env, c.room, "/friend-lease", { friend: other, ...(c.room === wanted && oldKey ? { key: oldKey } : {}) });
        if (a.live) {
            found = { c, a };
            break;
        }
        full = full || !!a.full;
    }
    if (wanted && oldKey && found?.c.room !== wanted && all.some((c) => c.room === wanted)) await drop(wanted, oldKey);
    if (!found) {
        if (full) throw Errors.conflict("SPECTATE_ROOM_FULL", "Trop de spectateurs regardent déjà cette partie : réessayez dans un instant.");
        return json(ctx, { live: false });
    }
    const { c, a } = found;
    // The players of the room: a block with the spectator refuses the watch; a player who does not let their own friends
    // watch them (or hides their presence) is « Joueur N » here.
    const seats = a.seats ?? [];
    const rows = await db
        .prepare(
            `SELECT p.id, p.username, p.account_status, p.spectate_allowed, p.presence_visible,
               EXISTS (SELECT 1 FROM player_blocks b WHERE (b.player_id = ?1 AND b.blocked_id = p.id) OR (b.player_id = p.id AND b.blocked_id = ?1)) AS blocked
             FROM players p WHERE p.id IN (SELECT value FROM json_each(?2))`,
        )
        .bind(me, JSON.stringify(seats.map((s) => s.player_id)))
        .all<Pick<PlayerRow, "id" | "username" | "account_status" | "spectate_allowed" | "presence_visible"> & { blocked: number }>();
    const byId = new Map(rows.results.map((r) => [r.id, r]));
    if (rows.results.some((r) => r.blocked)) {
        await drop(c.room, a.key!);
        forbidden();
    }
    const shown = seats.map((s) => {
        const p = byId.get(s.player_id);
        const friend = s.player_id === other;
        const visible = friend || (!!p && p.account_status === "active" && spectatable(p));
        return { seat: s.seat, name: visible ? (p?.username ?? s.name) : null, friend, playing: s.playing };
    });
    const level = a.level ?? { source: "", id: "", hash: "", title: "" };
    const answer: Record<string, unknown> = {
        live: true,
        kind: a.kind,
        room: c.room,
        key: a.key,
        renew_seconds: RENEW_SECONDS,
        players: a.players,
        friend_seat: a.friend_seat,
        seats: shown,
    };
    if (c.kind === "raid") {
        const zone = zoneOf(c, a.friend_seat ?? 0);
        answer.raid = {
            branch: c.branch,
            part: partOf(c.branch),
            ...namesOf(c.branch, zone),
            group: c.group_no,
            zone,
            start_zone: c.start_zone ?? 0,
            event: c.event_kind,
        };
        answer.level = { source: "raid", id: level.id, hash: level.hash };
    } else {
        const title = level.source === "campaign" ? await campaignTitle(db, level.id) : level.title;
        answer.level = { source: level.source, id: level.id, hash: level.hash, title, ...(level.version ? { version: level.version } : {}) };
    }
    return json(ctx, answer);
}

/**
 * GET /spectate/{playerId}/room/socket?room=&key=: the WebSocket of a friend's spectator (the access token in the
 * Authorization header). The friendship checked again, `room` one where the friend plays (the server's rows), `key` the
 * room's: else 403 / 404. It only receives the game (WELCOME with no seat, GO, the history, every step).
 */
export async function socket(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const other = ctx.params.playerId!;
    if (!ID_RE.test(other)) throw Errors.notFound("PLAYER_NOT_FOUND", "Joueur introuvable.");
    if (ctx.request.headers.get("upgrade")?.toLowerCase() !== "websocket") throw new ApiError(426, "UPGRADE_REQUIRED", "Connexion WebSocket attendue.");
    const roomId = ctx.url.searchParams.get("room") ?? "";
    const key = ctx.url.searchParams.get("key") ?? "";
    if (!ID_RE.test(roomId) || !ID_RE.test(key)) throw Errors.notFound("SPECTATE_ROOM_GONE", "Cette partie n'est plus regardable.");
    if (!(await mayWatch(ctx.env.DB, me, other))) forbidden();
    if (!(await candidatesOf(ctx.env.DB, [other])).some((c) => c.player === other && c.room === roomId))
        throw Errors.notFound("SPECTATE_ROOM_GONE", "Cette partie n'est plus regardable.");
    const headers = new Headers(ctx.request.headers);
    headers.set("x-watch-key", key);
    headers.set("x-watch-friend", other);
    const res = await room(ctx.env, roomId).fetch(new Request("https://coop/friend-socket", { headers }));
    if (res.status !== 101) throw Errors.notFound("SPECTATE_ROOM_GONE", "Cette partie n'est plus regardable.");
    return res;
}

/** What GET /friends says of a friend playing a raid or a coop room now (`room`; the solo run is `playing`). */
export type RoomPlaying =
    | { kind: "raid"; branch: string; part: string; branch_name: string; group: number; zone: number; zone_name: string; event: string }
    | { kind: "coop"; level_title: string; level_source: string };

/**
 * For GET /friends: the friends among `ids` who play a raid instance or a coop room now (their seat held, in play: each
 * room asked once). No key is given here: « Regarder » asks for one.
 */
export async function roomsNow(env: Bindings, db: D1Database, ids: string[]): Promise<Map<string, RoomPlaying>> {
    const out = new Map<string, RoomPlaying>();
    const cands = await candidatesOf(db, ids);
    const rooms = [...new Set(cands.map((c) => c.room))].slice(0, 30);
    const statuses = new Map<string, Status | null>();
    await Promise.all(
        rooms.map(async (r) =>
            statuses.set(
                r,
                await ask<Status>(env, r, "/status").catch((e) => {
                    log("warn", "spectate_room_status", { error: e instanceof Error ? e.message : String(e) });
                    return null;
                }),
            ),
        ),
    );
    const titles = new Map<string, string>();
    for (const c of cands) {
        if (out.has(c.player)) continue; // the most recent room first
        const st = statuses.get(c.room);
        if (!st || !st.exists || !st.started || st.test) continue;
        const seat = st.seats.find((s) => s.player_id === c.player && !s.vacant && s.connected);
        if (!seat) continue;
        if (c.kind === "raid") {
            if (!st.raid) continue;
            const zone = zoneOf(c, seat.seat);
            out.set(c.player, { kind: "raid", branch: c.branch, part: partOf(c.branch), ...namesOf(c.branch, zone), group: c.group_no, zone, event: c.event_kind });
        } else {
            if (st.raid || !st.level) continue;
            let title = st.level.title;
            if (st.level.source === "campaign") {
                if (!titles.has(st.level.id)) titles.set(st.level.id, await campaignTitle(db, st.level.id));
                title = titles.get(st.level.id)!;
            }
            out.set(c.player, { kind: "coop", level_title: title, level_source: st.level.source });
        }
    }
    return out;
}

/** The setting turned off or the presence hidden (players.ts): every friend's spectator of this player ends at once. */
export async function endRoomWatchers(env: Bindings, playerId: string): Promise<void> {
    const rooms = new Set((await candidatesOf(env.DB, [playerId], false)).map((c) => c.room));
    await Promise.all([...rooms].map((r) => ask(env, r, "/friend-drop", { friend: playerId }).catch(() => undefined)));
}
