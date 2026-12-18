// Cooperation (2.62, docs/COOP.md): the online relay of a team — every level since 2.121 (the campaign's and the
// community's, EXTRÊME or not).
//
// A host creates a room for a level and invites accepted friends (a « coop_invite »
// notification). Each game opens a WebSocket to the room (one Durable Object per room,
// CoopRoom). The room is the relay of a game in lockstep: it orders the inputs of the
// players, gives each step's team frame to everyone, and decides alone, the same for
// everyone, that an absent player's frames are standby frames (the simulation counts the
// 60 s). A game that comes back gets every step given so far, catches up, then plays again
// from a step the room chooses. Everything is in MEMORY only (bounded: 2 h of steps), and
// forgotten when the room empties. For the ranking (stage 4), the room writes in D1 which
// accounts played and the SHA-256 of the inputs it relayed (coop_sessions).
//
// 2.74 (raids, phase 7): a raid instance is not in memory only. Its game is stored (the history in
// parts of 4 s, the seats, the branch's states) every second, and comes back after a restart of its
// object; it outlives its players for 60 s (a group that lost its link comes back to the same
// game); nobody in play means the steps stand still (never standby frames given to nobody); a
// second connection of the same account takes its seat back from a link that died silently.
//
// Nothing a game sends is trusted: the messages are bounded and checked (types, lengths,
// action bits, flags — never Standby —, power choices, steps, rate), a bad one closes its
// socket. The same protocol runs on a PC of the local network (game/coop/CoopRelay.cpp).
//
// 2.80 (raidTests.ts, docs/RAIDS.md « Tester avec des joueurs invités »): an administrator's TEST of Asterion with invited players
// is a room of its own, marked as a test (`test`): 8 seats like a raid instance (the administrator on
// seat 0, the invited players on the others as they come, vacant meanwhile), but nothing of a raid —
// no member written, no branch's state, no report, nothing stored. The relay alone says, at a step
// (TEST_SEATS), where each seat's player plays (their group and seat of the test) and whether the
// administrator made them invincible; every computer of the test applies it at that same step.
//
// 2.95 (raidChat.ts, docs/RAIDS.md §39): the raid's chat. A raid instance's room (and a test's) carries its
// « Groupe » channel itself and gives its « Raid » channel to the event's room (RaidChatRoom), which gives each
// line back to every instance's room of the event; never a step of the game (CHAT_SEND / CHAT_LINE).
//
// 2.131 (docs/COOP.md « Rejouer ensemble »): « Rejouer » at the end of a team room's attempt (AGAIN). A seat whose
// game reported the end (RESULT) asks for the same level again or cancels; every seat of the team connected and
// asking, the room starts a new attempt itself (a new attempt id, its own session row, GO again): no lobby, no new
// room. Never a raid's nor a test's; a seat that leaves asks nothing any more (the others are told: AGAIN).

import { DurableObject } from "cloudflare:workers";
import { requireAuth } from "./auth";
import { cosmeticsOf } from "./cosmetics";
import { toHex } from "./crypto";
import { ApiError, Errors, json, log, nowIso, readJsonObject, type Bindings, type Ctx } from "./http";
import { notify } from "./notifications";
import { RULES, rateLimit } from "./ratelimit";
import { branchMaskOf } from "./raidZones";
import { heartPackFor, isHeart } from "./raidHeart";
import { isHorlogerBranch } from "./raidHorlogerCatalog";
import { stampInvited } from "./invitationPulse";
import { worldBossPackFor } from "./raidHorloger";
import { HASH_RE, LEVEL_ID_RE, Validator } from "./validate";
import {
    CHAT_MAX_CHARS,
    CHAT_SEND,
    ChatChannel,
    ChatHistory,
    ChatRefusal,
    FEATURE_CHAT,
    FLAG_HISTORY,
    blocksOf,
    chatLength,
    chatPeerOf,
    chatRoom,
    cleanChatText,
    decodeChatSend,
    encodeChatLine,
    notice,
    setChatHeaders,
    unixNow,
    type ChatLine,
    type ChatPeer,
} from "./raidChat";

export const PROTOCOL = 1;
export const MAX_PLAYERS = 3;
/** 2.65: a raid instance (raidZones.ts, docs/RAIDS.md): 8 seats, vacant ones flagged. */
export const MAX_RAID_PLAYERS = 8;
export const MAX_BATCH = 255;
export const SILENCE_MS = 3000;
export const MAX_AHEAD = 64;
export const MAX_TICKS = 120 * 7200;
export const STANDBY_LIMIT_TICKS = 60 * 120;
/** Recorded actions: MoveLeft .. PowerSlot8 (InputFrame::kActions = 21 bits). */
export const ACTION_MASK = (1 << 21) - 1;
export const FLAG_SKIP = 1;
export const FLAG_STANDBY = 2;
/** 2.65 (raids): a seat nobody holds; set by the relay only, like Standby. */
export const FLAG_VACANT = 4;
/**
 * Titan 23 / Horloger 6 (raidWipe.ts, docs/RAIDS.md « Le groupe de relève reprend tout tel quel »): the first step a relief
 * instance gives after the wiped instance's steps it replays (every seat's frame): from it the game goes on with the zones
 * exactly as the wiped group left them. Set by the relay only (never accepted from a game).
 */
export const FLAG_RELIEF = 128;
/** Messages of one socket per second at most (inputs come about 60 times a second). */
export const MAX_MESSAGES_PER_SECOND = 200;
export const MAX_MESSAGE_BYTES = 16 * 1024;
/** An invitation is valid this long. */
export const INVITE_TTL_MS = 2 * 3600 * 1000;

/** 2.131: WELCOME's feature of a team room: it starts the same level again for the same team (AGAIN). */
export const FEATURE_AGAIN = 2;
/**
 * 2.144 (docs/COOP.md « Partie suspendue », docs/RAIDS.md « Retour avec le monde gardé »): the room gives the steps from a
 * step on to a game that kept its world (HELLO's resume), holds a team's game while a seat is away (HOLD) and settles it
 * (SETTLE); CAPS is understood. Every room says it.
 */
export const FEATURE_RESUME = 4;
/** 2.144: a test's room: its lobby before the start, the players come after it wait for TEST_RELAUNCH (WAITING_SEAT). */
export const FEATURE_RELAUNCH = 8;
/**
 * 2.145 (docs/COOP.md § 17): a team room checks the level of READY and START — each may end with str the fingerprint of the
 * level its game sees; a READY for another level than the room's leaves its seat not ready, a START for another level
 * starts nothing (the LOBBY is told again). Without it, both are read as before.
 */
export const FEATURE_LEVEL_CHECK = 16;
/**
 * 2.146 (docs/COOP.md § 18, « Le salon d'attente »): a team room counts its host's READY once the host's game said CAPS_LOBBY
 * (the host is no longer ready by itself), starts by itself COUNTDOWN_MS after every seat is ready (LOBBY's countdown), and gives
 * each seat's POSE (its Nova in the lobby, never a step) to the games that said CAPS_LOBBY. Its LOBBY says each seat's suit.
 */
export const FEATURE_LOBBY = 32;
/**
 * 2.163 (docs/COOP.md § 19): a team room takes each game's COMPANION (its player's companion, display only) and its
 * LOBBY says it per seat ("companion": [species, stage, colour, stars]).
 */
export const FEATURE_COMPANION = 64;
/**
 * 2.168 (with FEATURE_COMPANION): a team room takes an event's companion (species 8, the mirage of an « Œuf mystère »); a
 * game of 2.168 sends none in its place to a room that does not say it. A game before 2.168 reads it as no companion.
 */
export const FEATURE_EVENT_COMPANION = 128;
/** 2.163: COMPANION's bounds (a value outside them closes the socket, like any malformed message). */
export const COMPANION_NONE = 255;
export const COMPANION_SPECIES = 9;
export const COMPANION_COLOURS = 16;
export const COMPANION_MAX_STARS = 9999;
/** 2.163: one COMPANION of a seat a second at most (the next ones ignored, never an error). */
export const COMPANION_MIN_MS = 1000;
/** 2.163: COMPANION's values within bounds. */
export function companionValid(species: number, stage: number, colour: number, stars: number): boolean {
    if (colour >= COMPANION_COLOURS || stars > COMPANION_MAX_STARS || stage > 5) return false;
    return species === COMPANION_NONE || (species < COMPANION_SPECIES && stage >= 1);
}
/** 2.144: CAPS — the game shows a held game and keeps its world while a seat is away. */
export const CAPS_HOLD = 1;
/** 2.146: CAPS — the game has its host say « Prêt », shows the countdown and the others' POSE (FEATURE_LOBBY). */
export const CAPS_LOBBY = 2;
/** 2.146: from every seat ready to the start (a seat no longer ready, or gone, stops it). */
export const COUNTDOWN_MS = 3000;
/** 2.146: POSE messages of one seat per second at most (the next ones are ignored, never an error). */
export const MAX_POSES_PER_SECOND = 20;
export const HOLD_LOST = 0;
export const HOLD_LEFT = 1;
export const RESUME_IN_PLAY = 1;
/** 2.144: how long a team's game waits for a held seat before settling it (its player's game keeps its world as long). */
export const HOLD_MS = 60_000;
/** 2.144: WELCOME's seat of a test's invited player come after its start: no seat, no history, the next launch. */
export const WAITING_SEAT = 0xfd;

export const Msg = {
    Hello: 1,
    Input: 2,
    Ping: 3,
    Ready: 4,
    Start: 5,
    CatchupDone: 6,
    Leave: 7,
    Result: 8,
    Welcome: 10,
    Lobby: 11,
    Go: 12,
    Frames: 13,
    Pong: 14,
    Rejoin: 15,
    End: 16,
    RaidState: 18,
    TestSeats: 19,
    TestOrder: 20,
    ChatSend: CHAT_SEND, // 2.95 (raidChat.ts)
    /** 2.131: game → room: u8 on (after its RESULT); room → games: u8 players, u8 asked (a bit per seat), u8 gone. */
    Again: 23,
    /** 2.144: game → room, right after WELCOME (FEATURE_RESUME): u8 caps (CAPS_HOLD). */
    Caps: 24,
    /** 2.144: game → room: u8 seat — « Continuer sans lui »: the held seat settled at once (the same step for everyone). */
    Settle: 25,
    /** 2.144: room → games: u8 n, n × (u8 seat, u8 reason, u16 seconds left): the seats the team's steps wait for. */
    Hold: 26,
    /** 2.144: room → game, before GO: u32 the first step of its frames (its kept world's), u8 RESUME_IN_PLAY or 0. */
    Resume: 27,
    /** 2.144: game → room (a test's administrator): the test again from step 0, the waiting players seated. */
    TestRelaunch: 28,
    /**
     * 2.146 (FEATURE_LOBBY): a seat's Nova in the lobby, display only. Game → room: u8 flags (1 crouched, 2 facing left),
     * u8 x (its place in its card, as an int8 -100..100), u8 event (0 none, 1 a jump, 2 a spin). Room → the other games
     * that said CAPS_LOBBY: u8 seat, then the same three bytes.
     */
    Pose: 29,
    /**
     * 2.163 (FEATURE_COMPANION): game → room, right after CAPS: u8 species (COMPANION_NONE: none), u8 stage (1..5),
     * u8 colour, u16 stars — its player's companion as the others show it. Display only, never a step.
     */
    Companion: 30,
} as const;
/** 2.80 (2.79's orders to the simulated players): the kinds of an order (raid::bots::OrderKind, Follow .. Mark). */
export const ORDER_KINDS = 6;
/** 2.80: Removed — an administrator's test: the administrator removed this player (raidTests.ts). */
/** 2.80: Rules — the game plays another version of the rules of cooperation than the room (it must be updated). */
/** 2.121: Cancelled — the host cancelled this player's invitation (coopRooms.ts): out of the room's lobby. */
/** 2.144: Settled — the team went on without this player (their held seat settled): no return. NoResume — the steps from
 * the kept world's step cannot be given (another attempt, a seat no longer theirs): never the whole history instead. */
export const EndReason = { Finished: 0, HostLeft: 1, TooLong: 2, Refused: 3, Removed: 4, Rules: 5, Cancelled: 6, Settled: 7, NoResume: 8 } as const;
/** 2.80: the rules of cooperation a HELLO without them says (a game before 2.80: 3 at most). */
export const RULES_BEFORE_280 = 3;

const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

// ------------------------------------------------------------------ frames

export interface Frame {
    held: number;
    pressed: number;
    released: number;
    mx: number;
    my: number;
    flags: number;
    choice: number;
}
export const emptyFrame = (): Frame => ({ held: 0, pressed: 0, released: 0, mx: 0, my: 0, flags: 0, choice: 0 });
const validChoice = (c: number) => c === 0 || c === 255 || (c >= 1 && c <= 8);

class Out {
    bytes: number[] = [];
    u8(v: number) {
        this.bytes.push(v & 0xff);
    }
    u16(v: number) {
        this.u8(v);
        this.u8(v >>> 8);
    }
    u32(v: number) {
        for (let i = 0; i < 4; ++i) this.u8(v >>> (8 * i));
    }
    str(s: string, max = 255) {
        const b = new TextEncoder().encode(s).slice(0, max);
        this.u8(b.length);
        for (const x of b) this.u8(x);
    }
    done(): Uint8Array {
        return Uint8Array.from(this.bytes);
    }
}

class In {
    at = 0;
    ok = true;
    constructor(public b: Uint8Array) {}
    need(n: number) {
        if (!this.ok || this.at + n > this.b.length) this.ok = false;
        return this.ok;
    }
    u8() {
        return this.need(1) ? this.b[this.at++]! : 0;
    }
    u16() {
        return this.u8() | (this.u8() << 8);
    }
    u32() {
        return (this.u8() | (this.u8() << 8) | (this.u8() << 16) | (this.u8() << 24)) >>> 0;
    }
    i8() {
        const v = this.u8();
        return v > 127 ? v - 256 : v;
    }
    str(max = 255) {
        const n = this.u8();
        if (n > max || !this.need(n)) {
            this.ok = false;
            return "";
        }
        const s = new TextDecoder("utf-8", { fatal: false, ignoreBOM: true }).decode(this.b.subarray(this.at, this.at + n));
        this.at += n;
        return s;
    }
    end() {
        return this.ok && this.at === this.b.length;
    }
}

/** Frames written against the previous one (game/coop/CoopProtocol.cpp: writeFrames). */
export function writeFrames(o: Out, frames: Frame[]): void {
    let prev = emptyFrame();
    for (const f of frames) {
        let mask = 0;
        if (f.held !== prev.held) mask |= 1;
        if (f.pressed) mask |= 2;
        if (f.released) mask |= 4;
        if (f.mx !== prev.mx) mask |= 8;
        if (f.my !== prev.my) mask |= 16;
        if (f.flags) mask |= 32;
        if (f.choice) mask |= 64;
        o.u8(mask);
        if (mask & 1) o.u32(f.held);
        if (mask & 2) o.u32(f.pressed);
        if (mask & 4) o.u32(f.released);
        if (mask & 8) o.u8(f.mx);
        if (mask & 16) o.u8(f.my);
        if (mask & 32) o.u8(f.flags);
        if (mask & 64) o.u8(f.choice);
        prev = f;
    }
}

/** Reads `count` frames (null if malformed: unknown bits, flags or choices). */
export function readFrames(r: In, count: number): Frame[] | null {
    const out: Frame[] = [];
    let prev = emptyFrame();
    for (let i = 0; i < count; ++i) {
        const mask = r.u8();
        if (!r.ok || mask & 0x80) return null;
        const f: Frame = {
            held: mask & 1 ? r.u32() : prev.held,
            pressed: mask & 2 ? r.u32() : 0,
            released: mask & 4 ? r.u32() : 0,
            mx: mask & 8 ? r.i8() : prev.mx,
            my: mask & 16 ? r.i8() : prev.my,
            flags: mask & 32 ? r.u8() : 0,
            choice: mask & 64 ? r.u8() : 0,
        };
        if (!r.ok) return null;
        if ((f.held | f.pressed | f.released) & ~ACTION_MASK) return null;
        if (f.flags & ~(FLAG_SKIP | FLAG_STANDBY | FLAG_VACANT | FLAG_RELIEF) || !validChoice(f.choice) || f.mx === -128 || f.my === -128) return null;
        out.push(f);
        prev = f;
    }
    return out;
}

/** What a game may send: never the Standby flag (the relay alone decides it). */
export function validClientFrame(f: Frame): boolean {
    return (f.flags & ~FLAG_SKIP) === 0;
}

/** The canonical bytes of frames, for the digest of the inputs played: 16 bytes each (u32 held,
 *  pressed, released, i8 moveX, moveY, u8 flags, choice), step by step, seat by seat. */
export function canonical(frames: Frame[]): Uint8Array {
    const o = new Uint8Array(frames.length * 16);
    const v = new DataView(o.buffer);
    frames.forEach((f, i) => {
        const at = i * 16;
        v.setUint32(at, f.held >>> 0, true);
        v.setUint32(at + 4, f.pressed >>> 0, true);
        v.setUint32(at + 8, f.released >>> 0, true);
        v.setInt8(at + 12, f.mx);
        v.setInt8(at + 13, f.my);
        v.setUint8(at + 14, f.flags);
        v.setUint8(at + 15, f.choice);
    });
    return o;
}

// ------------------------------------------------------------------ the room

interface Seat {
    playerId: string;
    name: string;
    ws: WebSocket | null;
    ready: boolean;
    rtt: number;
    lastSeen: number;
    absent: boolean;
    absentFrom: number;
    /** 2.74: when it became absent (ms): with nobody in play the steps stand still, the 60 s are counted on the clock. */
    absentAt: number;
    rejoinAt: number;
    pending: (Frame | null)[];
    budget: { start: number; count: number };
    /** 2.65 (raids): nobody holds this seat (Vacant frames). */
    vacant: boolean;
    /** 2.131: its game reported the end of the attempt (RESULT), and asks for the same level again (AGAIN). */
    done: boolean;
    again: boolean;
    /** 2.144: its game shows a held game and keeps its world (CAPS). */
    caps: boolean;
    /** 2.146: its game counts the host's « Prêt », shows the countdown and the POSE (CAPS_LOBBY). */
    lobbyCaps: boolean;
    /** 2.146: the suit its player's profile shows (cosmetics.ts: "" for a private profile), read at its arrival. */
    suit: string;
    poses: { start: number; count: number };
    /** 2.163: its game's COMPANION (null: none said), and when (one a second at most). */
    companion: number[] | null;
    companionAt: number;
    /** 2.144: away, the team's steps wait for it (HOLD) from heldAt for HOLD_MS; settled: standby frames, no return. */
    held: boolean;
    settled: boolean;
    holdReason: number;
    heldAt: number;
}

/** 2.144: what a game that kept its world asks in its HELLO (after the rules). */
interface ResumeAsk {
    from: number;
    inputsFrom: number;
    attempt: string;
}

/** 2.65: what makes a room a raid instance (raidZones.ts). */
export interface RaidRoomInfo {
    instance_id: string;
    event_id: string;
    branch: string;
    revision: number;
    /** 2.75 (raidWipe.ts): the group was wiped: no seat any more, its sockets only watch. */
    wiped?: boolean;
    /**
     * Titan 23 / Horloger 6: a relief instance (raidWipe.ts relieve): the wiped instance whose game it replays first (its
     * relay's /export), and the step its own game begins at (FLAG_RELIEF on every seat's frame): 0 when nothing was imported.
     */
    relieves?: string;
    reliefAt?: number;
}

/** 2.75: the seat a watching socket is told (WELCOME): it never holds one (NetCoopLink::kWatcherSeat). */
export const WATCHER_SEAT = 0xfe;
/** 2.144: the socket handler's mark of a test's waiting player (no seat yet: waitLaunch). */
const WAITING = -2;

/**
 * A friend's spectator (spectateRooms.ts, docs/online/API.md §8.7 ter): a watch key the Worker gives after checking the
 * friendship, renewed while it still allows it. The room knows whom a key watches, never who holds it; nobody in the
 * room is told (no counter, no list). Apart from the raid's spectators (their 64) and the seats: never a place taken.
 */
interface FriendLease {
    friend: string;
    until: number;
    ws: WebSocket | null;
    welcomed: boolean;
}
/** A key not renewed for this long ends its spectator (the friendship ended, a block, the setting off). */
export const FRIEND_LEASE_MS = 15_000;
/** Friends' spectators of one room at most (theirs only: never a seat nor a raid spectator less). */
export const MAX_FRIEND_WATCHERS = 32;

/** 2.80: what makes a room an administrator's test (raidTests.ts): never a raid, never reported. */
export interface TestRoomInfo {
    test_id: string;
    /** The groups a player may be placed in (indices 0 .. groups − 1) and the seats of a group (the administrator's place, seat 0, included). */
    groups: number;
    seats: number;
    /** The administrator is invincible (their seat's flag at the start). */
    invincible: boolean;
    ended?: boolean;
}

/** 2.80: where a seat's player plays in a test (TEST_SEATS): a group (-1: nowhere, watching) and whether invincible. */
export interface TestPlace {
    group: number;
    invincible: boolean;
}
/** 2.80: TEST_SEATS's « nowhere » (a seat nobody plays, or a player watching). */
export const TEST_NONE = 0xff;

interface RoomInfo {
    id: string;
    host: string;
    /** 2.63.5: a community level carries its published version and its package's size. */
    level: { source: string; id: string; hash: string; title: string; version?: number; size?: number };
    invited: string[];
    created: number;
    raid?: RaidRoomInfo;
    test?: TestRoomInfo;
    /** 2.121 (coopRooms.ts): a team room is private (invitation only) or public (listed, anyone may join). */
    visibility?: "public" | "private";
    /** 2.121: an EXTRÊME level (ranked by progression) or not (ranked by time): what the list of public rooms says. */
    extreme?: boolean;
}

/** A team room's level (0305: changed in its lobby too, coopRooms.ts updateRoom). */
export type RoomLevel = RoomInfo["level"];

/** 2.121: a public room's line of coop_rooms is written again at least this often while somebody is connected. */
export const ROOM_BEAT_MS = 30_000;

/** 2.74 (raids): steps per stored part of an instance's history (4 s; at most ~65 KB written compact). */
export const HISTORY_CHUNK = 480;
/** 2.74: 60 s on the clock (a seat absent while nobody plays is freed after it). */
export const STANDBY_LIMIT_MS = 60_000;

/** 2.74: a raid instance's game as its storage keeps it (the history is in parts « h:<n> »). */
interface SavedGame {
    players: number;
    delay: number;
    attempt: string;
    next: number;
    seats: { playerId: string; name: string; vacant: boolean; absent: boolean; absentFrom: number; absentAt: number }[];
    /** (step, mask, the Cœur d'Asterion's shared state or null: 2.72, raidHeart.ts); older games stored pairs. */
    raidStates: [number, number, (number | null)?][];
    raidMask: number;
    raidHeart?: number | null;
}

/** 2.74: `count` steps of `players` frames (step by step, seat by seat), compact: each seat's frames in turn. */
export function encodeHistory(history: Frame[], first: number, count: number, players: number): Uint8Array {
    const o = new Out();
    for (let s = 0; s < players; ++s) {
        const seat: Frame[] = [];
        for (let i = 0; i < count; ++i) seat.push(history[(first + i) * players + s]!);
        writeFrames(o, seat);
    }
    return o.done();
}

/** 2.74: the steps of a stored part (null when damaged: the instance then starts again). */
export function decodeHistory(bytes: Uint8Array, count: number, players: number): Frame[] | null {
    const r = new In(bytes);
    const seats: Frame[][] = [];
    for (let s = 0; s < players; ++s) {
        const f = readFrames(r, count);
        if (!f) return null;
        seats.push(f);
    }
    if (!r.end()) return null;
    const out: Frame[] = [];
    for (let i = 0; i < count; ++i) for (let s = 0; s < players; ++s) out.push(seats[s]![i]!);
    return out;
}

/**
 * Titan 23 / Horloger 6: a wiped instance's game for its relief's relay (/export): u32 length of its JSON (players, delay,
 * attempt, next, raidStates, raidMask, raidHeart), that JSON, then its whole history compact (encodeHistory).
 */
export function exportGame(game: SavedGame, history: Frame[]): Uint8Array {
    const meta = new TextEncoder().encode(
        JSON.stringify({ players: game.players, delay: game.delay, attempt: game.attempt, next: game.next, raidStates: game.raidStates, raidMask: game.raidMask, raidHeart: game.raidHeart ?? null }),
    );
    const steps = encodeHistory(history, 0, game.next, game.players);
    const out = new Uint8Array(4 + meta.length + steps.length);
    new DataView(out.buffer).setUint32(0, meta.length, true);
    out.set(meta, 4);
    out.set(steps, 4 + meta.length);
    return out;
}

/** Titan 23 / Horloger 6: exportGame read back (null when malformed: the relief then starts a fresh instance). */
export function importGame(bytes: Uint8Array): { game: SavedGame; history: Frame[] } | null {
    try {
        if (bytes.length < 4) return null;
        const len = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint32(0, true);
        if (4 + len > bytes.length) return null;
        const m = JSON.parse(new TextDecoder().decode(bytes.subarray(4, 4 + len))) as Partial<SavedGame>;
        const players = Number(m.players), next = Number(m.next), delay = Number(m.delay);
        if (!Number.isInteger(players) || players < 1 || players > MAX_RAID_PLAYERS || !Number.isInteger(next) || next < 1 || next >= MAX_TICKS) return null;
        if (!Number.isInteger(delay) || delay < 0 || delay > 15 || typeof m.attempt !== "string" || !Array.isArray(m.raidStates)) return null;
        const history = decodeHistory(bytes.subarray(4 + len), next, players);
        if (!history) return null;
        const game: SavedGame = { players, delay, attempt: m.attempt, next, seats: [], raidStates: m.raidStates, raidMask: Number(m.raidMask) >>> 0, raidHeart: m.raidHeart ?? null };
        return { game, history };
    } catch {
        return null;
    }
}

export class CoopRoom extends DurableObject<Bindings> {
    private info: RoomInfo | null = null;
    /** 2.80: the version of the rules of cooperation the room plays (its first player's: the host's). */
    private rules: number | null = null;
    private seats: Seat[] = [];
    private started = false;
    /** 2.146: when the room starts by itself (every seat ready, FEATURE_LOBBY; the alarm starts it), 0 when not counting down. */
    private countdownAt = 0;
    /** 2.75 (raids): sockets that watch the game (spectators): every message of the game, never a seat. */
    private watchers = new Set<WebSocket>();
    private players = 0;
    private delay = 3;
    private seed = "";
    private attempt = "";
    private next = 0;
    private history: Frame[] = [];
    private flushed = 0;
    private resultWritten = false;
    // 2.65 (raids): the branch's state given so far ((step, mask) in order) and its last poll.
    private raidStates: [number, number, number | null][] = [];
    private raidMask = 0;
    // 2.74 (phase 6): a heart instance: the Cœur d'Asterion's shared state (raidHeart.ts), given with the mask.
    private raidHeart: number | null = null;
    private raidPolled = 0;
    // 2.80 (tests): each player's place (the administrator's choices), the seat of the test each one holds
    // (kept while they come back), the tables given so far ((step, bytes) in order) and the last one.
    private testPlaces = new Map<string, TestPlace>();
    private testSeatOf = new Map<string, { group: number; seat: number }>();
    private testStates: [number, Uint8Array][] = [];
    private testLast = "";
    // 2.80: the administrator's orders to the simulated players (2.79), each given from a step (in order).
    private testOrders: Uint8Array[] = [];
    /** 2.144: a test's invited players come after its start: they wait for its next launch (no history ever). */
    private waiting = new Map<WebSocket, { playerId: string; name: string }>();
    // 2.74 (raids): the parts of the history already stored, the restarts survived, the member
    // writes in order (an « absent » never overtakes the « back » that follows it).
    private savedChunks = 0;
    private storedSteps = 0;
    private restores = 0;
    private memberWrites: Promise<void> = Promise.resolve();
    // 2.95 (raidChat.ts): who each socket is for the chat, the « Groupe » channel's last lines (with the test's
    // group they belong to: 0 in a raid instance), and a test's « Raid » channel (a test is one room).
    private chatPeers = new Map<WebSocket, ChatPeer>();
    private groupChat = new ChatHistory<{ line: ChatLine; group: number }>();
    private testRaidChat = new ChatHistory();
    // A friend's spectators (spectateRooms.ts): the watch keys given (whom each one watches, until when), never who.
    private friendLeases = new Map<string, FriendLease>();
    private friendChecked = 0;

    constructor(ctx: DurableObjectState, env: Bindings) {
        super(ctx, env);
        // 2.74: a raid instance survives a restart (deployment, eviction) of its object: its room and
        // its game come back from storage before any request is served.
        void ctx.blockConcurrencyWhile(() => this.restore());
    }

    async fetch(request: Request): Promise<Response> {
        const url = new URL(request.url);
        switch (url.pathname) {
            case "/create": {
                const body = (await request.json()) as RoomInfo & { host_name: string };
                if (this.info) return Response.json({ error: "exists", prelude: this.info.raid?.reliefAt ?? 0 }, { status: 409 });
                this.info = { id: body.id, host: body.host, level: body.level, invited: [], created: Date.now(), raid: body.raid, test: body.test };
                if (!body.raid && !body.test) {
                    // 2.121 (coopRooms.ts): private unless the host chose public; its line in the list of the rooms.
                    this.info.visibility = body.visibility === "public" ? "public" : "private";
                    this.info.extreme = body.extreme === true;
                    this.syncRoom(true);
                }
                if (this.info.raid?.relieves) await this.importRelief(this.info.raid.relieves); // titan 23 / Horloger 6
                if (this.info.raid) await this.ctx.storage.put("info", this.info); // 2.74: a raid room outlives its object
                if (this.info.test) this.testPlaces.set(body.host, { group: 0, invincible: !!this.info.test.invincible }); // 2.80
                return Response.json({ ok: true, prelude: this.info.raid?.reliefAt ?? 0 });
            }
            case "/export": {
                // Titan 23 / Horloger 6 (raidWipe.ts): a wiped instance's game, for the relay of the instance that relieves it
                // (never routed from outside: the Worker's DO-to-DO request only). Its steps as the storage keeps them.
                if (!this.info?.raid?.wiped) return Response.json({ error: "not wiped" }, { status: 409 });
                const g = this.started && this.players > 0 ? { game: this.savedGame(this.next), history: this.history } : await this.storedGame();
                if (!g || g.game.next < 1) return Response.json({ error: "no game" }, { status: 404 });
                return new Response(exportGame(g.game, g.history), { headers: { "content-type": "application/octet-stream" } });
            }
            case "/test-place": {
                // 2.80 (raidTests.ts, the Worker checked the administrator): a player's group and « Invincible »,
                // given from the first step not given yet (every computer of the test at that same step).
                const body = (await request.json()) as { player_id: string; group: number; invincible: boolean };
                if (!this.info?.test || this.info.test.ended) return Response.json({ error: "gone" }, { status: 404 });
                this.testPlaces.set(body.player_id, { group: body.group, invincible: !!body.invincible });
                if (this.started) this.refreshTestTable();
                return Response.json(this.status());
            }
            case "/test-kick": {
                // 2.80: the administrator cancelled this player's invitation: out of the test at once (a
                // simulated player takes the seat back at the next step), never back in.
                const body = (await request.json()) as { player_id: string };
                if (!this.info?.test) return Response.json({ error: "gone" }, { status: 404 });
                this.info.invited = this.info.invited.filter((p) => p !== body.player_id);
                this.testPlaces.delete(body.player_id);
                this.testSeatOf.delete(body.player_id);
                for (const [w, p] of [...this.waiting]) {
                    if (p.playerId !== body.player_id) continue;
                    this.waiting.delete(w); // 2.144: waiting for the next launch: out too
                    this.endTo(w, EndReason.Removed);
                }
                if (!this.started) {
                    // 2.144: in the test's lobby: out of it at once.
                    const k = this.seats.findIndex((x, i) => i > 0 && x.playerId === body.player_id);
                    if (k > 0) {
                        const ws = this.seats[k]!.ws;
                        this.seats[k]!.ws = null;
                        if (ws) this.endTo(ws, EndReason.Removed);
                        this.disconnected(k);
                    }
                }
                const k = this.seats.findIndex((x, i) => i > 0 && x.playerId === body.player_id && !x.vacant);
                if (k > 0 && this.started) {
                    const ws = this.seats[k]!.ws;
                    this.seats[k]!.ws = null; // its close event must not count it twice
                    this.markAbsent(k);
                    this.freeSeat(k);
                    this.flush();
                    if (ws) this.endTo(ws, EndReason.Removed);
                }
                return Response.json(this.status());
            }
            case "/test-config": {
                // 2.144 (raidTests.ts, the Worker checked the administrator): the test's settings changed in its lobby: its
                // fingerprint and title; every game waiting in it builds the test again (LOBBY's hash), its « prêt » again.
                const body = (await request.json()) as { hash: string; title: string; rev?: number };
                if (!this.info?.test || this.info.test.ended || this.started) return Response.json({ error: "started" }, { status: 409 });
                // Its level id names the settings' revision (« raid_test:<rev> »): a game that built older ones sees it at the GO.
                const rev = Number.isInteger(body.rev) && body.rev! > 0 ? body.rev! : 0;
                this.info.level = {
                    ...this.info.level,
                    id: rev > 0 ? `raid_test:${rev}` : "raid_test",
                    hash: String(body.hash).slice(0, 64),
                    title: String(body.title).slice(0, 64),
                };
                for (const s of this.seats) s.ready = false;
                this.lobby();
                return Response.json(this.status());
            }
            case "/test-end": {
                // 2.80: the administrator ended the test (or left it): every game is told, nothing is kept.
                if (this.info?.test && !this.info.test.ended) this.endTest(EndReason.Finished);
                return Response.json({ ok: true });
            }
            case "/wiped": // 2.75 (raidWipe.ts): the group was wiped: its seats are closed for good
                if (this.info?.raid) {
                    this.info.raid.wiped = true;
                    await this.ctx.storage.put("info", this.info);
                }
                return Response.json({ ok: true });
            case "/raid-state": // the routes and the tests: the branch's state now (else the alarm reads it)
                await this.pollRaidState(true);
                return Response.json(this.status());
            case "/invite": {
                const body = (await request.json()) as { player_id: string };
                if (!this.info) return Response.json({ error: "gone" }, { status: 404 });
                if (!this.info.invited.includes(body.player_id) && this.info.invited.length < 20) this.info.invited.push(body.player_id);
                return Response.json({ ok: true });
            }
            case "/uninvite": {
                // 2.121 (coopRooms.ts, the Worker checked the host): the invitation is cancelled: never in with it again;
                // a player who already sat in the lobby with it leaves at once.
                const body = (await request.json()) as { player_id: string };
                if (!this.info || this.info.raid || this.info.test) return Response.json({ error: "gone" }, { status: 404 });
                this.info.invited = this.info.invited.filter((p) => p !== body.player_id);
                const k = this.seats.findIndex((x, i) => i > 0 && x.playerId === body.player_id);
                if (k > 0 && !this.started) {
                    const ws = this.seats[k]!.ws;
                    if (ws) this.endTo(ws, EndReason.Cancelled);
                    this.disconnected(k);
                } else this.lobby();
                return Response.json(this.status());
            }
            case "/visibility": {
                // 2.121: the host makes the room public or private (before its game starts).
                const body = (await request.json()) as { visibility: string };
                if (!this.info || this.info.raid || this.info.test) return Response.json({ error: "gone" }, { status: 404 });
                if (this.started) return Response.json({ error: "started" }, { status: 409 });
                this.info.visibility = body.visibility === "public" ? "public" : "private";
                this.lobby();
                return Response.json(this.status());
            }
            case "/level": {
                // 0305 (coopRooms.ts, the Worker checked the level and who asks: the host, or an administrator seated
                // here): another level before the game starts. Every seat must say « prêt » again (its game downloads
                // the level when it is missing); the game, its ranking (writeSession) and the room's line play it.
                const body = (await request.json()) as { level: RoomInfo["level"]; extreme: boolean };
                if (!this.info || this.info.raid || this.info.test) return Response.json({ error: "gone" }, { status: 404 });
                if (this.started) return Response.json({ error: "started" }, { status: 409 });
                const before = this.info.level;
                this.info.level = body.level;
                this.info.extreme = body.extreme === true;
                for (const seat of this.seats) seat.ready = false;
                this.syncRoom(true);
                this.lobby();
                return Response.json({ ...this.status(), previous: before });
            }
            case "/status":
                return Response.json(this.status());
            case "/chat-deliver": {
                // 2.95: a line of the event's « Raid » channel (its room checked it): to each socket of this room.
                const line = (await request.json()) as ChatLine;
                this.deliverChat({ ...line, channel: ChatChannel.Raid, flags: 0 }, () => true);
                return Response.json({ listeners: this.chatPeers.size });
            }
            case "/socket":
                return this.socket(request);
            case "/friend-lease": // spectateRooms.ts (the Worker checked the friendship): a friend's spectator's key
                return Response.json(this.friendLease((await request.json()) as { friend: string; key?: string }));
            case "/friend-drop": // spectateRooms.ts: a key (or every key watching a player) ended at once
                this.dropFriendWatchers((await request.json()) as { key?: string; friend?: string });
                return Response.json({ ok: true });
            case "/friend-socket":
                return this.friendSocket(request);
            case "/test/settle": // tests (2.144): the held seats as the alarm checks them, at a given time
                this.settleHeld(Number(url.searchParams.get("now") ?? Date.now()));
                return Response.json(this.status());
            case "/test/poll": // tests: the silences as the alarm checks them
                this.poll(Number(url.searchParams.get("now") ?? Date.now()));
                return Response.json(this.status());
            default:
                return Response.json({ error: "unknown" }, { status: 404 });
        }
    }

    async alarm(): Promise<void> {
        const now = Date.now();
        this.poll(now);
        if (!this.started) this.syncRoom(); // 2.121: a public room's line stays fresh while somebody waits in it
        if (!this.started && this.countdownAt && now >= this.countdownAt) this.countdownDone(); // 2.146: everyone ready long enough
        const raidGame = (!!this.info?.raid || !!this.info?.test) && this.started;
        if (raidGame) {
            // 2.74: nobody in play: the seats absent for 60 s on the clock are freed; once every seat is
            // free and nobody is connected, the instance's game ends (the next player starts a new one).
            // 2.80: a test the same way (it ends when its administrator's seat is freed).
            this.freeIdle(now);
            if (!this.started) return; // 2.80: a test ended by freeIdle
            if (this.seats.every((s) => s.vacant && !s.ws)) {
                if (this.info?.raid?.reliefAt && !this.info.raid.wiped) {
                    // Titan 23 / Horloger 6: a relief instance keeps its game (the wiped group's, then its own) for its players to
                    // come back to, exactly where it is: stored, the alarm stops until a socket comes (never a fresh game).
                    await this.persist();
                    return;
                }
                if (this.info?.test) this.endTest(EndReason.HostLeft);
                else await this.closeGame();
                return;
            }
            await this.pollRaidState(false);
            await this.persist();
        }
        // 2.146: a countdown's end on its time (not up to a second later).
        const next = !this.started && this.countdownAt > now ? Math.min(now + 1000, this.countdownAt) : now + 1000;
        if (this.seats.some((s) => s.ws) || raidGame) await this.ctx.storage.setAlarm(next);
    }

    status() {
        return {
            exists: this.info !== null,
            host: this.info?.host ?? null,
            level: this.info?.level ?? null,
            invited: this.info?.invited ?? [],
            started: this.started,
            visibility: this.info?.visibility ?? "private", // 2.121
            next: this.next,
            // 2.69: `ping` (ms, -1 unknown): the latency each game measured, for the raids' live panel (raidWorld.ts).
            seats: this.seats.map((s, i) => ({ seat: i, player_id: s.playerId, name: s.name, connected: s.ws !== null && !s.absent, absent: s.absent, vacant: s.vacant, ping: s.rtt, ready: s.ready, held: s.held })),
            // 2.144: a test's invited players come after its start, waiting for its next launch (a test only: a coop room's status is unchanged).
            ...(this.info?.test ? { waiting: [...this.waiting.values()].map((w) => ({ player_id: w.playerId, name: w.name })) } : {}),
            raid: this.info?.raid
                ? { mask: this.raidMask, states: this.raidStates.length, heart: this.raidHeart, restores: this.restores, stored: this.storedSteps }
                : null,
            // 2.80: a test: where each seat's player plays now (the last TEST_SEATS), and whether it ended.
            test: this.info?.test
                ? {
                      ended: !!this.info.test.ended,
                      places: this.testEntries().map((e, i) => ({ seat: i, player_id: this.seats[i]?.vacant ? "" : (this.seats[i]?.playerId ?? ""), group: e.group, game_seat: e.seat, invincible: e.invincible })),
                  }
                : null,
        };
    }

    private socket(request: Request): Response {
        const playerId = request.headers.get("x-player-id") ?? "";
        const name = (request.headers.get("x-player-name") ?? "Joueur").slice(0, 24);
        if (!this.info || request.headers.get("upgrade")?.toLowerCase() !== "websocket")
            return Response.json({ error: "no room" }, { status: 404 });
        // A raid instance: the Worker checked the registration (raidZones.ts); a room: invited only.
        if (!this.info.raid && playerId !== this.info.host && !this.info.invited.includes(playerId) && !this.mayEnterPublic(request, playerId))
            return Response.json({ error: "not invited" }, { status: 403 });
        if (this.info.test?.ended) return Response.json({ error: "ended" }, { status: 404 }); // 2.80
        const pair = new WebSocketPair();
        const [client, server] = Object.values(pair) as [WebSocket, WebSocket];
        server.accept();
        server.binaryType = "arraybuffer";  // the messages are binary: never a Blob
        // 2.95: the chat of a raid instance or of a test (who this socket is: the Worker's headers, the session's).
        if (this.info.raid || this.info.test) {
            const peer = chatPeerOf(request.headers, playerId, name);
            this.chatPeers.set(server, peer);
            void blocksOf(this.env.DB, playerId).then((b) => (peer.blocked = b));
            const forget = () => {
                this.chatPeers.delete(server);
            };
            server.addEventListener("close", forget);
            server.addEventListener("error", forget);
        }
        if (this.info.raid && (request.headers.get("x-raid-watch") === "1" || this.info.raid.wiped)) {
            // 2.75: a spectator (the Worker decided): it receives the game, its pings are answered, nothing else.
            let welcomed = false;
            server.addEventListener("message", (ev) => {
                if (typeof ev.data === "string") return;
                const bytes = ArrayBuffer.isView(ev.data) ? new Uint8Array(ev.data.buffer, ev.data.byteOffset, ev.data.byteLength) : new Uint8Array(ev.data as ArrayBuffer);
                if (!welcomed) {
                    welcomed = true;
                    this.watch(server);
                    return;
                }
                if (bytes[0] === CHAT_SEND) {
                    this.chat(server, bytes); // 2.95: a spectator still talks (a malformed one is ignored)
                    return;
                }
                if (bytes[0] === Msg.Ping && bytes.length >= 5) {
                    const r = new In(bytes);
                    r.u8();
                    const clock = r.u32();
                    const o = new Out();
                    o.u8(Msg.Pong);
                    o.u32(clock);
                    this.send(server, o.done());
                }
            });
            const gone = () => this.watchers.delete(server);
            server.addEventListener("close", gone);
            server.addEventListener("error", gone);
            return new Response(null, { status: 101, webSocket: client });
        }
        let seat = -1;
        server.addEventListener("message", (ev) => {
            if (typeof ev.data === "string") return this.drop(server, seat);  // binary messages only
            const bytes = ArrayBuffer.isView(ev.data) ? new Uint8Array(ev.data.buffer, ev.data.byteOffset, ev.data.byteLength) : new Uint8Array(ev.data as ArrayBuffer);
            if (seat === WAITING) {
                // 2.144: a test's waiting player, seated by a relaunch (its socket found on a seat), else still waiting.
                const own = this.seats.findIndex((x) => x.ws === server);
                if (own < 0) return this.waitingMessage(server, bytes);
                seat = own;
            }
            if (seat < 0) {
                seat = this.hello(server, playerId, name, bytes);
                return;
            }
            // 2.121: before the game, a seat that leaves the lobby moves the next ones down (disconnected,
            // an invitation cancelled): this socket's seat is found again, never an older index.
            const own = this.seats.findIndex((x) => x.ws === server);
            if (own >= 0) seat = own;
            this.received(seat, server, bytes);
        });
        const gone = () => {
            if (this.waiting.delete(server)) this.lobby(); // 2.144
            const own = this.seats.findIndex((x) => x.ws === server);
            if (own >= 0) this.disconnected(own);
        };
        server.addEventListener("close", gone);
        server.addEventListener("error", gone);
        void this.ctx.storage.setAlarm(Date.now() + 1000);
        return new Response(null, { status: 101, webSocket: client });
    }

    private send(ws: WebSocket | null, bytes: Uint8Array) {
        if (!ws) return;
        try {
            ws.send(bytes);
        } catch {
            /* closed meanwhile: its close event follows */
        }
    }
    private sendAll(bytes: Uint8Array) {
        for (const s of this.seats) this.send(s.ws, bytes);
        for (const w of this.watchers) this.send(w, bytes);  // 2.75: the spectators see the same game
        this.sendFriendWatchers(bytes); // a friend's spectators too (spectateRooms.ts)
    }

    /** 2.75: a spectator arrives: told it holds no seat, then the game so far (as a return gets it). */
    private watch(ws: WebSocket) {
        if (this.watchers.size >= 64) return this.endTo(ws, EndReason.Refused);
        this.watchers.add(ws);
        const o = new Out();
        o.u8(Msg.Welcome);
        o.u8(WATCHER_SEAT);
        o.u8(PROTOCOL);
        o.u8(FEATURE_CHAT); // 2.95: a raid's room carries the chat
        this.send(ws, o.done());
        this.chatWelcome(ws);
        if (!this.started) return;
        this.send(ws, this.goMessage());
        for (const [t, m, h] of this.raidStates) this.send(ws, this.raidStateMessage(t, m, h));
        for (const [, b] of this.testStates) this.send(ws, b); // 2.80
        for (const b of this.testOrders) this.send(ws, b);
        for (let t = 0; t < this.next; t += MAX_BATCH) this.send(ws, this.framesMessage(t, Math.min(MAX_BATCH, this.next - t)));
    }
    private drop(ws: WebSocket, seat: number) {
        try {
            ws.close(1008, "protocol");
        } catch {
            /* already closed */
        }
        if (seat >= 0 && this.seats[seat]?.ws === ws) this.disconnected(seat);
    }

    private hello(ws: WebSocket, playerId: string, name: string, bytes: Uint8Array): number {
        const r = new In(bytes);
        const type = r.u8();
        const protocol = r.u8();
        r.u8(); // the seat it wants: online, its account decides
        r.str(24);
        if (r.ok && r.at < r.b.length) r.str(64); // the account it says: online, the session's own is used
        // 2.80: the rules of cooperation the game plays (kCoopSimulationVersion; none before 2.80).
        const rules = r.ok && r.at < r.b.length ? r.u8() : RULES_BEFORE_280;
        // 2.144: a game that kept its world: the step of its world, its next input, its attempt (never trusted: checked).
        let ask: ResumeAsk | null = null;
        if (r.ok && r.at < r.b.length) ask = { from: r.u32(), inputsFrom: r.u32(), attempt: r.str(64) };
        if (type !== Msg.Hello || !r.end() || protocol !== PROTOCOL) {
            this.endTo(ws, EndReason.Refused);
            return -1;
        }
        if (!this.info!.raid) {
            // 2.80: a room plays one version of the rules (mixed games would not play the same run). A raid's
            // games check their branch's version themselves (GO's hash).
            if (this.rules === null) this.rules = rules;
            else if (rules !== this.rules) {
                this.endTo(ws, EndReason.Rules);
                return -1;
            }
        }
        if (this.info!.raid?.wiped) {
            // 2.75: a wiped group's seats are closed for good (its players only watch).
            this.endTo(ws, EndReason.Refused);
            return -1;
        }
        const test = this.info!.test;
        if (test && (test.ended || (!this.started && playerId !== this.info!.host && !this.info!.invited.includes(playerId)))) {
            // 2.80: only its administrator and the players who accepted (2.144: they wait in its lobby before the start).
            this.endTo(ws, EndReason.Refused);
            return -1;
        }
        let seat = this.seats.findIndex((s) => s.playerId === playerId && !s.vacant);
        const maxSeats = this.info!.raid || test ? MAX_RAID_PLAYERS : MAX_PLAYERS;
        if (this.started && seat >= 0 && this.seats[seat]!.ws) {
            // 2.74: the same account again while its old connection still counts (a link that died
            // without closing, a game started again at once): the new connection takes the seat back,
            // the old one is closed. The player is absent from the first step not given, then comes
            // back like any return (history, catch-up, REJOIN).
            const old = this.seats[seat]!.ws!;
            this.markAbsent(seat);
            try {
                old.close(1000, "replaced");
            } catch {
                /* closed */
            }
            this.flush();
        }
        if (this.started && test && playerId !== this.info!.host && !(seat >= 0 && ask && this.seats[seat]!.absent)) {
            // 2.144: a test's invited player come after its start (or back without the world they played): never the
            // history; they wait for the next launch (its administrator relaunches the test with them).
            return this.waitLaunch(ws, playerId, name);
        }
        const own = seat >= 0 ? this.seats[seat]! : null;
        if (ask && (!this.started || !own || !own.absent || ask.attempt !== this.attempt || ask.from > this.next || ask.inputsFrom > this.next + MAX_AHEAD)) {
            // 2.144: the steps from the kept world's step cannot be given: never the whole history instead.
            this.endTo(ws, EndReason.NoResume);
            return -1;
        }
        if (this.started && seat >= 0 && this.seats[seat]!.settled) {
            this.endTo(ws, EndReason.Settled); // 2.144: the team went on without this player
            return -1;
        }
        if (this.started && seat >= 0 && this.seats[seat]!.held && !ask) {
            this.endTo(ws, EndReason.NoResume); // 2.144: a held seat comes back with its kept world only
            return -1;
        }
        if (this.started && test && playerId === this.info!.host && seat >= 0 && !ask) {
            this.endTo(ws, EndReason.NoResume); // 2.144: the administrator's test goes on in their kept world only
            return -1;
        }
        if (this.started && (this.info!.raid || test) && seat < 0) {
            // 2.65 (raids): a late join takes a vacant seat (vacant frames until its REJOIN). 2.80: a test
            // keeps seat 0 for its administrator, the invited players take the others.
            seat = test
                ? playerId === this.info!.host
                    ? this.seats[0]?.vacant && !this.seats[0].ws
                        ? 0
                        : -1
                    : this.seats.findIndex((s, i) => i > 0 && s.vacant && !s.ws)
                : this.seats.findIndex((s) => s.vacant && !s.ws);
            if (seat < 0) {
                this.endTo(ws, EndReason.Refused);
                return -1;
            }
            const v = this.seats[seat]!;
            v.playerId = playerId;
            v.rejoinAt = 0;
            v.pending = [];
        } else if (this.started) {
            // Coming back: its own seat, in standby until it caught up.
            if (seat < 0 || !this.seats[seat]!.absent || this.seats[seat]!.ws) {
                this.endTo(ws, EndReason.Refused);
                return -1;
            }
        } else if (seat >= 0) {
            if (this.seats[seat]!.ws) this.drop(this.seats[seat]!.ws!, seat); // a second socket replaces the first
            seat = this.seats.findIndex((s) => s.playerId === playerId);
            if (seat < 0) seat = this.addSeat(playerId, name);
        } else {
            if (this.seats.length >= maxSeats) {
                this.endTo(ws, EndReason.Refused);
                return -1;
            }
            seat = this.addSeat(playerId, name);
        }
        const s = this.seats[seat]!;
        s.ws = ws;
        s.name = name;
        s.lastSeen = Date.now();
        s.holdReason = HOLD_LOST;
        if (!this.started && this.teamRoom() && playerId) void this.loadSuit(playerId); // 2.146
        // The host always has the first seat.
        if (!this.started && playerId === this.info!.host && seat !== 0) {
            this.seats.splice(seat, 1);
            this.seats.unshift(s);
            seat = 0;
        }
        const o = new Out();
        o.u8(Msg.Welcome);
        o.u8(seat);
        o.u8(PROTOCOL);
        const features = this.features(ws); // 2.95: a raid's room (or a test's) carries the chat; 2.131: a team room AGAIN
        if (features) o.u8(features);
        this.send(ws, o.done());
        this.chatWelcome(ws);
        if (this.started && ask) {
            this.resumeSeat(ws, seat, ask); // 2.144: only the steps from its kept world's
            return seat;
        }
        if (this.started) {
            this.send(ws, this.goMessage());
            this.flush();
            for (const [t, m, h] of this.raidStates) this.send(ws, this.raidStateMessage(t, m, h)); // before the frames
            for (const [, b] of this.testStates) this.send(ws, b); // 2.80: a test's tables, before the frames too
            for (const b of this.testOrders) this.send(ws, b); // 2.80: and its orders
            // 2.142: in full batches but the last: the game knows it has the whole history at its first batch not full
            // (NetCoopLink::historyComplete, CoopProtocol.h): keep it so.
            for (let t = 0; t < this.next; t += MAX_BATCH) this.send(ws, this.framesMessage(t, Math.min(MAX_BATCH, this.next - t)));
            if (this.info!.test) this.lobby(); // 2.80: the names of the seats (after GO and the history)
            this.sendAgain(); // 2.131: who asks for the same level again (a game that comes back after the end)
        } else {
            this.welcomeAll();
            this.lobby();
        }
        return seat;
    }

    /**
     * 2.144: a game back with the world it kept (docs/RAIDS.md « Retour avec le monde gardé », docs/COOP.md « Partie
     * suspendue »): GO, the states in force from its step, then only the steps from it. A held seat (a team room) is in
     * play at once, its steps up to its first input neutral (lost with the link: the same for everyone); any other
     * catches the gap up off its main thread, then CATCHUP_DONE and REJOIN as before.
     */
    private resumeSeat(ws: WebSocket, seat: number, ask: ResumeAsk) {
        const s = this.seats[seat]!;
        const inPlay = s.held;
        const o = new Out();
        o.u8(Msg.Resume);
        o.u32(ask.from);
        o.u8(inPlay ? RESUME_IN_PLAY : 0);
        this.send(ws, o.done());
        this.send(ws, this.goMessage());
        const from = ask.from;
        // The state in force at its step (re-dated to it) and the later ones.
        this.raidStates.forEach(([t, m, h], i) => {
            const later = t > from;
            const current = !later && (i + 1 === this.raidStates.length || this.raidStates[i + 1]![0] > from);
            if (later || current) this.send(ws, this.raidStateMessage(later ? t : from, m, h));
        });
        this.testStates.forEach(([t, b], i) => {
            const later = t > from;
            const current = !later && (i + 1 === this.testStates.length || this.testStates[i + 1]![0] > from);
            if (later) this.send(ws, b);
            else if (current) {
                const c = b.slice();
                new DataView(c.buffer).setUint32(1, from, true);
                this.send(ws, c);
            }
        });
        for (const b of this.testOrders) if (new DataView(b.buffer, b.byteOffset).getUint32(1, true) >= from) this.send(ws, b);
        if (inPlay) {
            s.held = false;
            s.absent = false;
            s.rejoinAt = 0;
            for (let t = this.next; t < ask.inputsFrom; ++t) {
                const k = t - this.next;
                while (s.pending.length <= k) s.pending.push(null);
                if (!s.pending[k]) s.pending[k] = emptyFrame();
            }
            void this.writeMember(seat, s.playerId, true, false);
            this.sendHold();
        }
        this.flush();
        for (let t = from; t < this.flushed; t += MAX_BATCH) this.send(ws, this.framesMessage(t, Math.min(MAX_BATCH, this.flushed - t)));
        if (this.info!.test) this.lobby();
        this.sendAgain();
    }

    /** 2.144: a test's invited player come after its start: they wait for its next launch (TEST_RELAUNCH). */
    private waitLaunch(ws: WebSocket, playerId: string, name: string): number {
        for (const [w, p] of this.waiting) if (p.playerId === playerId && w !== ws) this.endTo(w, EndReason.Refused);
        for (const [w, p] of [...this.waiting]) if (p.playerId === playerId && w !== ws) this.waiting.delete(w);
        if (this.waiting.size >= MAX_RAID_PLAYERS) {
            this.endTo(ws, EndReason.Refused);
            return -1;
        }
        this.waiting.set(ws, { playerId, name });
        const o = new Out();
        o.u8(Msg.Welcome);
        o.u8(WAITING_SEAT);
        o.u8(PROTOCOL);
        o.u8(this.features(ws));
        this.send(ws, o.done());
        this.chatWelcome(ws);
        this.lobby();
        return WAITING;
    }

    /** 2.144: a waiting socket's message: its pings answered, LEAVE closes it; nothing else counts (never a step). */
    waitingMessage(ws: WebSocket, bytes: Uint8Array) {
        if (bytes[0] === Msg.Ping && bytes.length === 7) {
            const r = new In(bytes);
            r.u8();
            const o = new Out();
            o.u8(Msg.Pong);
            o.u32(r.u32());
            this.send(ws, o.done());
            return;
        }
        if (bytes[0] !== Msg.Leave) return;
        this.waiting.delete(ws);
        try {
            ws.close(1000, "left");
        } catch {
            /* closed */
        }
        this.lobby();
    }

    /**
     * 2.144: the administrator relaunches the test: every computer from step 0 with the same settings (a new attempt),
     * the players who waited seated on free seats (their groups as the administrator placed them), the absent ones
     * freed. Never the history: everyone starts again together.
     */
    private relaunch() {
        if (!this.info?.test || !this.started || this.info.test.ended) return;
        for (const s of this.seats) {
            if (!s.ws) {
                s.vacant = true;
                s.playerId = "";
            }
        }
        for (const [w, p] of this.waiting) {
            const k = this.seats.findIndex((x, i) => i > 0 && x.vacant && !x.ws);
            if (k < 0) {
                this.endTo(w, EndReason.Refused);
                continue;
            }
            const s = this.seats[k]!;
            s.playerId = p.playerId;
            s.name = p.name;
            s.ws = w;
            s.vacant = false;
            s.lastSeen = Date.now();
            s.ready = true;
        }
        this.waiting.clear();
        for (const s of this.seats) {
            s.absent = s.vacant;
            s.absentFrom = 0;
            s.absentAt = 0;
            s.rejoinAt = 0;
            s.pending = [];
            s.done = false;
            s.again = false;
            s.held = false;
            s.settled = false;
        }
        this.testSeatOf.clear();
        this.testOrders = [];
        this.welcomeAll();
        this.lobby();
        this.launch(this.seats.filter((s) => !s.vacant).length);
    }

    /** 2.144: HOLD to every game: the seats the team's steps wait for, and the seconds before each is settled. */
    private sendHold(now = Date.now()) {
        const held = this.seats.map((s, i) => ({ s, i })).filter(({ s }) => s.held);
        const o = new Out();
        o.u8(Msg.Hold);
        o.u8(held.length);
        for (const { s, i } of held) {
            o.u8(i);
            o.u8(s.holdReason);
            o.u16(Math.max(0, Math.ceil((HOLD_MS - (now - s.heldAt)) / 1000)));
        }
        this.sendAll(o.done());
    }

    /** 2.144: a team room whose every game keeps its world holds its steps for an absent seat (never a raid's, a test's). */
    private holds(): boolean {
        if (!this.info || this.info.raid || this.info.test || !this.started) return false;
        return this.seats.every((s) => s.vacant || s.settled || s.caps);
    }

    /** 2.144: the held seat settled: standby frames from the step the team waited at (the same for every game). */
    private settle(k: number) {
        const s = this.seats[k];
        if (!s || !s.held) return;
        s.held = false;
        s.settled = true;
        s.pending = [];
        s.absentFrom = this.next;
        this.sendHold();
        this.flush();
        this.sendAgain();
    }

    private addSeat(playerId: string, name: string): number {
        this.seats.push({
            playerId,
            name,
            ws: null,
            ready: false,
            rtt: -1,
            lastSeen: Date.now(),
            absent: false,
            absentFrom: 0,
            absentAt: 0,
            rejoinAt: 0,
            pending: [],
            budget: { start: Date.now(), count: 0 },
            vacant: false,
            done: false,
            again: false,
            caps: false,
            lobbyCaps: false,
            suit: "",
            poses: { start: 0, count: 0 },
            companion: null,
            companionAt: 0,
            held: false,
            settled: false,
            holdReason: HOLD_LOST,
            heldAt: 0,
        });
        return this.seats.length - 1;
    }

    /** WELCOME's features: 2.95 the chat (a raid's room, a test's), 2.131 AGAIN and 2.145 LEVEL_CHECK (a team room). */
    private features(ws: WebSocket | null): number {
        let f = 0;
        if (ws && this.chatPeers.has(ws)) f |= FEATURE_CHAT;
        if (this.teamRoom()) f |= FEATURE_AGAIN | FEATURE_LEVEL_CHECK | FEATURE_LOBBY | FEATURE_COMPANION | FEATURE_EVENT_COMPANION;
        f |= FEATURE_RESUME; // 2.144
        if (this.info?.test) f |= FEATURE_RELAUNCH;
        return f;
    }

    /** A team's room (2.63: neither a raid instance nor a test). */
    private teamRoom(): boolean {
        return !!this.info && !this.info.raid && !this.info.test;
    }

    /** 2.146: a seat counted ready — the host by itself unless its game says « Prêt » (CAPS_LOBBY); every seat of a raid's. */
    private counted(s: Seat, i: number): boolean {
        return s.ready || (this.info?.test ? s.playerId === this.info.host : i === 0 && !s.lobbyCaps) || !!this.info?.raid;
    }

    /**
     * 2.146: a team room whose host's game says « Prêt » (CAPS_LOBBY) starts by itself COUNTDOWN_MS after every seat is ready
     * and connected (two at least); a seat no longer ready, gone or come meanwhile stops the countdown (LOBBY tells it).
     */
    private armCountdown() {
        const host = this.seats[0];
        const all =
            this.teamRoom() && !this.started && !!host?.lobbyCaps && this.seats.length >= 2 && this.seats.every((s, i) => s.ws !== null && this.counted(s, i));
        if (!all) this.countdownAt = 0;
        else if (!this.countdownAt) this.countdownAt = Date.now() + COUNTDOWN_MS;
    }

    /** 2.146: the countdown's end (the room's alarm, at its time): the start, if still everyone. */
    private countdownDone() {
        if (!this.countdownAt || this.started) return;
        this.countdownAt = 0;
        this.start();
        if (!this.started) this.lobby();
    }

    /** 2.146: the suit a player's profile shows (none for a private one), for the lobby's cards and the game's players. */
    private async loadSuit(playerId: string) {
        try {
            const suit = (await cosmeticsOf(this.env.DB, [playerId])).get(playerId)?.suit ?? "";
            const s = this.seats.find((t) => t.playerId === playerId);
            if (!s || s.suit === suit) return;
            s.suit = suit;
            if (!this.started) this.lobby();
        } catch (err) {
            log("warn", "coop_suit_failed", { error: err instanceof Error ? err.message : String(err) });
        }
    }

    /** 2.145: READY's and START's optional level (the fingerprint the game sees), null when the message has none. */
    private levelOf(r: In): string | null {
        return r.ok && r.at < r.b.length ? r.str(64) : null;
    }

    private welcomeAll() {
        this.seats.forEach((s, i) => {
            const o = new Out();
            o.u8(Msg.Welcome);
            o.u8(i);
            o.u8(PROTOCOL);
            const features = this.features(s.ws); // 2.95, 2.131
            if (features) o.u8(features);
            this.send(s.ws, o.done());
        });
    }

    private endTo(ws: WebSocket, reason: number) {
        const o = new Out();
        o.u8(Msg.End);
        o.u8(reason);
        this.send(ws, o.done());
        try {
            ws.close(1000, "refused");
        } catch {
            /* closed */
        }
    }

    private received(seat: number, ws: WebSocket, bytes: Uint8Array) {
        const s = this.seats[seat];
        if (!s || s.ws !== ws) return;
        const now = Date.now();
        if (now - s.budget.start > 1000) s.budget = { start: now, count: 0 };
        if (++s.budget.count > MAX_MESSAGES_PER_SECOND || bytes.length === 0 || bytes.length > MAX_MESSAGE_BYTES) return this.drop(ws, seat);
        s.lastSeen = now;
        const r = new In(bytes);
        const type = r.u8();
        switch (type) {
            case Msg.Ping: {
                const clock = r.u32();
                const rtt = r.u16();
                if (!r.end()) return this.drop(ws, seat);
                s.rtt = rtt === 0xffff ? -1 : rtt;
                const o = new Out();
                o.u8(Msg.Pong);
                o.u32(clock);
                this.send(ws, o.done());
                if (!this.started) this.lobby();
                return;
            }
            case Msg.Ready: {
                const on = r.u8();
                // 2.145 (FEATURE_LEVEL_CHECK): the fingerprint of the level this game is ready for — a READY for
                // another level than the room's (changed meanwhile, its LOBBY not seen yet) leaves the seat not ready.
                const level = this.levelOf(r);
                if (!r.end()) return this.drop(ws, seat);
                if (this.started) return; // 2.144: a game ready just as it started (a race): nothing
                s.ready = on !== 0 && (level === null || level === (this.info?.level.hash ?? ""));
                this.lobby();
                return;
            }
            case Msg.Start: {
                r.u8();
                const level = this.levelOf(r); // 2.145: the level the host starts
                // 2.65: any seat starts a raid instance.
                if (!r.end() || this.started || (seat !== 0 && !this.info?.raid)) return this.drop(ws, seat);
                if (level !== null && level !== (this.info?.level.hash ?? "")) {
                    this.lobby(); // another level than the room's: nothing starts, the host sees the room's level again
                    return;
                }
                this.start();
                return;
            }
            case Msg.Input: {
                if (!this.started || !this.input(seat, r)) return this.drop(ws, seat);
                this.flush();
                return;
            }
            case Msg.CatchupDone: {
                r.u32();
                if (!r.end() || !this.started || !s.absent) return this.drop(ws, seat);
                const at = this.next + this.delay + 1;
                if (!s.vacant && at - s.absentFrom > STANDBY_LIMIT_TICKS) {
                    this.endTo(ws, EndReason.Refused);
                    return this.drop(ws, seat);
                }
                s.rejoinAt = at;
                const o = new Out();
                o.u8(Msg.Rejoin);
                o.u8(seat);
                o.u32(at);
                this.sendAll(o.done());
                this.flush(); // 2.74: with nobody else in play, the steps up to its return are given now
                return;
            }
            case Msg.Result: {
                const ticks = r.u32();
                if (!r.end() || !this.started || ticks === 0 || ticks > this.next) return this.drop(ws, seat);
                void this.writeResult(ticks);
                s.done = true; // 2.131: this game ended the attempt: it may ask for the same level again
                this.sendAgain();
                return;
            }
            case Msg.Again: {
                // 2.131: « Rejouer » (a team room only, its game started): counts once this seat's game reported the end
                // of the attempt (RESULT); before, it is not believed (ignored). Every seat asking: a new attempt.
                const on = r.u8();
                if (!r.end() || on > 1 || !this.started || this.info?.raid || this.info?.test) return this.drop(ws, seat);
                if (!s.done) return;
                s.again = on === 1;
                this.sendAgain();
                this.rematch();
                return;
            }
            case Msg.TestOrder: {
                // 2.80: an order of the administrator of a test to its simulated players (2.79: the order wheel), never
                // from anyone else: u8 kind (1..6), u16 x, u16 y (4 px each). Given from the first step not given yet,
                // to every game of the test (the same step everywhere: the same test).
                const kind = r.u8();
                const x = r.u16();
                const y = r.u16();
                if (!r.end() || !this.info?.test || !this.started || seat !== 0 || s.playerId !== this.info.host) return this.drop(ws, seat);
                if (kind < 1 || kind > ORDER_KINDS || x > 2047 || y > 1023) return this.drop(ws, seat);
                const o = new Out();
                o.u8(Msg.TestOrder);
                o.u32(this.next);
                o.u8(kind);
                o.u16(x);
                o.u16(y);
                const msg = o.done();
                if (this.testOrders.length < 20000) this.testOrders.push(msg);
                this.sendAll(msg);
                return;
            }
            case Msg.ChatSend:
                // 2.95: the raid's chat (never a step); a malformed one closes the socket like any other.
                if (!this.chat(ws, bytes)) return this.drop(ws, seat);
                return;
            case Msg.Caps: {
                const c = r.u8();
                if (!r.end()) return this.drop(ws, seat);
                s.caps = (c & CAPS_HOLD) !== 0; // 2.144
                s.lobbyCaps = (c & CAPS_LOBBY) !== 0 && this.teamRoom(); // 2.146
                if (!this.started) this.lobby();
                return;
            }
            case Msg.Pose: {
                // 2.146: a seat's Nova in the lobby (display only, never a step), given to the other games that show it.
                const flags = r.u8();
                const x = r.u8();
                const ev = r.u8();
                if (!r.end() || !this.teamRoom()) return this.drop(ws, seat);
                if (this.started) return; // sent as the game started: nothing
                const now = Date.now();
                if (now - s.poses.start >= 1000) s.poses = { start: now, count: 0 };
                if (++s.poses.count > MAX_POSES_PER_SECOND) return;
                const o = new Out();
                o.u8(Msg.Pose);
                o.u8(seat);
                o.u8(flags & 3);
                o.u8(x);
                o.u8(ev <= 2 ? ev : 0);
                const msg = o.done();
                this.seats.forEach((t, k) => {
                    if (k !== seat && t.lobbyCaps) this.send(t.ws, msg);
                });
                return;
            }
            case Msg.Companion: {
                // 2.163: a seat's companion (display only), said in the LOBBY; out of bounds: closed like any malformed one.
                const species = r.u8();
                const stage = r.u8();
                const colour = r.u8();
                const stars = r.u16();
                if (!r.end() || !this.teamRoom() || !companionValid(species, stage, colour, stars)) return this.drop(ws, seat);
                const now = Date.now();
                if (this.started || now - s.companionAt < COMPANION_MIN_MS) return;
                s.companionAt = now;
                const look = species === COMPANION_NONE ? null : [species, stage, colour, stars];
                if (JSON.stringify(look) === JSON.stringify(s.companion)) return;
                s.companion = look;
                this.lobby();
                return;
            }
            case Msg.Settle: {
                // 2.144: « Continuer sans lui »: any player in play settles a held seat at once (a race with its return or
                // the room's own settling: nothing then).
                const who = r.u8();
                if (!r.end() || !this.started || who >= this.players || who === seat) return this.drop(ws, seat);
                if (this.seats[who]?.held) this.settle(who);
                return;
            }
            case Msg.TestRelaunch: {
                // 2.144: the administrator of a test only (its seat 0, its own account).
                if (!r.end() || !this.info?.test || !this.started || seat !== 0 || s.playerId !== this.info.host) return this.drop(ws, seat);
                this.relaunch();
                return;
            }
            case Msg.Leave:
                s.holdReason = HOLD_LEFT; // 2.144: « Quitter »: the same wait, told as a departure
                return this.drop(ws, seat);
            default:
                return this.drop(ws, seat);
        }
    }

    private input(seat: number, r: In): boolean {
        const s = this.seats[seat]!;
        const first = r.u32();
        const n = r.u8();
        if (!r.ok || n === 0) return false;
        const frames = readFrames(r, n);
        if (!frames || !r.end() || !frames.every(validClientFrame)) return false;
        if (s.absent && s.rejoinAt === 0) return true; // not back yet
        for (let i = 0; i < n; ++i) {
            const t = first + i;
            if (t < this.next || (s.absent && t < s.rejoinAt)) continue;
            const k = t - this.next;
            if (k > MAX_AHEAD) return false;
            while (s.pending.length <= k) s.pending.push(null);
            s.pending[k] = frames[i]!;
        }
        return true;
    }

    private start() {
        const raid = !!this.info?.raid;
        const test = !!this.info?.test; // 2.80: 8 seats like a raid instance, nothing else of one
        const connected = this.seats.filter((s) => s.ws);
        if (connected.length < (raid || test ? 1 : 2) || connected.length !== this.seats.length) return;
        if (!raid && !test && !this.seats.every((s, i) => this.counted(s, i))) return; // 2.146: the host too once it says « Prêt »
        this.countdownAt = 0;
        const held = this.seats.length;
        this.started = true;
        // 2.65 (raids): always 8 seats; those nobody holds are vacant from the first step.
        if (raid || test) while (this.seats.length < MAX_RAID_PLAYERS) this.seats[this.addSeat("", "")]!.vacant = true;
        for (const s of this.seats) if (s.vacant) s.absent = true;
        this.players = this.seats.length;
        this.launch(held);
    }

    /**
     * A new attempt for the seats (`held` of them held, the others vacant): its input delay (the worst link), its id
     * (its own session row), the first empty steps, GO to everyone. 2.131: also the same level again (rematch).
     */
    private launch(held: number) {
        const raid = !!this.info?.raid;
        const test = !!this.info?.test;
        const worst = Math.max(0, ...this.seats.map((s) => s.rtt));
        this.delay = Math.min(15, Math.max(3, Math.ceil((worst + 16) / (1000 / 120))));
        this.attempt = crypto.randomUUID();
        this.history = [];
        // 2.144: a relaunched test's free seats anywhere (never only the last ones).
        for (let t = 0; t < this.delay; ++t)
            for (let k = 0; k < this.players; ++k) this.history.push(k < held && !this.seats[k]?.vacant ? emptyFrame() : { ...emptyFrame(), flags: FLAG_VACANT });
        this.next = this.delay;
        this.flushed = 0;
        this.savedChunks = 0;
        this.storedSteps = 0;
        this.resultWritten = false; // 2.131: each attempt its own result
        this.sendAll(this.goMessage());
        if (raid) {
            this.raidStates = [[0, this.raidMask, this.raidHeart]];
            this.sendAll(this.raidStateMessage(0, this.raidMask, this.raidHeart));
            this.seats.forEach((s, i) => {
                if (!s.vacant) void this.writeMember(i, s.playerId, true, false, 0);
            });
        }
        if (test) {
            this.testStates = [];
            this.testLast = "";
            this.refreshTestTable(0); // 2.80: the administrator's place from the first step
        }
        this.flush();
        if (raid) void this.persist();
        if (!raid && !test) void this.writeSession();
        if (!raid && !test) this.syncRoom(true); // 2.121: a started room leaves the list of the public rooms
    }

    // ------------------------------------------------------------------ 2.131: « Rejouer » (AGAIN)

    /** Who asks for the same level again and who is gone, to every seat (a team room's game, started). */
    private sendAgain() {
        if (!this.started || !this.info || this.info.raid || this.info.test) return;
        let asked = 0;
        let gone = 0;
        this.seats.forEach((s, i) => {
            if (i >= 8) return;
            if (s.again) asked |= 1 << i;
            if (!s.ws) gone |= 1 << i;
        });
        const o = new Out();
        o.u8(Msg.Again);
        o.u8(this.players);
        o.u8(asked);
        o.u8(gone);
        const msg = o.done();
        for (const s of this.seats) this.send(s.ws, msg); // the seats only: never a spectator
    }

    /**
     * Every seat of the team connected, its game ended the attempt and asks again: the same level, the same seats, a
     * new attempt (its own id and session row: its times and records count as a fresh room's). Nothing of the last
     * attempt stays (history, absences); the friends' spectators of the last one are told it is over.
     */
    private rematch() {
        if (!this.started || !this.info || this.info.raid || this.info.test) return;
        if (this.seats.length < 2 || !this.seats.every((s) => s.ws && s.done && s.again)) return;
        this.dropFriendWatchers({});
        for (const s of this.seats) {
            s.done = false;
            s.again = false;
            s.absent = false;
            s.absentFrom = 0;
            s.absentAt = 0;
            s.rejoinAt = 0;
            s.pending = [];
            s.held = false;
            s.settled = false;
        }
        this.players = this.seats.length;
        this.launch(this.seats.length);
    }

    // ------------------------------------------------------------------ 2.80: an administrator's test

    /** Where each seat's player plays now: its group (TEST_NONE: nowhere) and seat of the test, invincible. */
    private testEntries(): { group: number; seat: number; invincible: boolean }[] {
        const t = this.info?.test;
        const out = Array.from({ length: MAX_RAID_PLAYERS }, () => ({ group: TEST_NONE, seat: 0, invincible: false }));
        if (!t || !this.started) return out;
        const taken = new Map<number, Set<number>>();
        const take = (g: number, seat: number) => {
            if (!taken.has(g)) taken.set(g, new Set());
            taken.get(g)!.add(seat);
        };
        const held: { k: number; id: string; place: TestPlace }[] = [];
        this.seats.forEach((s, k) => {
            if (k >= MAX_RAID_PLAYERS || s.vacant || !s.playerId) return;
            const place = this.testPlaces.get(s.playerId);
            if (!place || place.group < 0 || place.group >= t.groups) return;
            held.push({ k, id: s.playerId, place });
        });
        // The administrator's place is seat 0 of their group; an invited player keeps the seat they held in
        // their group (a return), else takes its first seat no real player holds (its simulated player's).
        const placed = new Set<number>();
        for (const h of held) {
            const was = this.testSeatOf.get(h.id);
            const seat = h.k === 0 ? 0 : was && was.group === h.place.group && !taken.get(h.place.group)?.has(was.seat) ? was.seat : -1;
            if (seat < 0) continue;
            take(h.place.group, seat);
            out[h.k] = { group: h.place.group, seat, invincible: h.place.invincible };
            placed.add(h.k);
        }
        for (const h of held) {
            if (placed.has(h.k)) continue;
            let seat = -1;
            for (let c = 1; c < t.seats && seat < 0; ++c) if (!taken.get(h.place.group)?.has(c)) seat = c;
            if (seat < 0) continue; // the group is full of real players: this one watches
            take(h.place.group, seat);
            out[h.k] = { group: h.place.group, seat, invincible: h.place.invincible };
        }
        return out;
    }

    /** TEST_SEATS: u32 step, u8 count, then per seat u8 group (TEST_NONE), u8 seat of the test, u8 flags (1 invincible). */
    private testSeatsMessage(tick: number, entries: { group: number; seat: number; invincible: boolean }[]): Uint8Array {
        const o = new Out();
        o.u8(Msg.TestSeats);
        o.u32(tick);
        o.u8(entries.length);
        for (const e of entries) {
            o.u8(e.group);
            o.u8(e.seat);
            o.u8(e.invincible ? 1 : 0);
        }
        return o.done();
    }

    /** The places now, given from step `tick` (the first one not given yet) when they changed. */
    private refreshTestTable(tick = this.next) {
        if (!this.info?.test || !this.started) return;
        const entries = this.testEntries();
        entries.forEach((e, k) => {
            const id = this.seats[k]?.playerId;
            if (id && e.group !== TEST_NONE && k > 0) this.testSeatOf.set(id, { group: e.group, seat: e.seat });
        });
        const key = JSON.stringify(entries);
        if (key === this.testLast) return;
        this.testLast = key;
        const msg = this.testSeatsMessage(tick, entries);
        this.testStates.push([tick, msg]);
        this.sendAll(msg);
        this.lobby(); // 2.80: who holds each seat (their names), after GO: never taken for a lobby by a game that joins late
    }

    /** The test is over (its administrator ended it, left it for 60 s, or 2 h passed): every game is told. */
    private endTest(reason: number) {
        const t = this.info?.test;
        if (!t) return;
        t.ended = true;
        const o = new Out();
        o.u8(Msg.End);
        o.u8(reason);
        const end = o.done();
        const sockets = [...this.seats.map((s) => s.ws), ...this.waiting.keys()]; // 2.144: the waiting players too
        for (const s of this.seats) s.ws = null; // their close events must not count them again
        this.waiting.clear();
        for (const ws of sockets) {
            if (!ws) continue;
            this.send(ws, end);
            try {
                ws.close(1000, "ended");
            } catch {
                /* closed */
            }
        }
        this.forget();
        this.testPlaces.clear();
        this.testSeatOf.clear();
        const db = this.env.DB;
        const now = nowIso();
        this.ctx.waitUntil(
            db
                .batch([
                    db.prepare("UPDATE raid_tests SET status = 'ended', ended_at = COALESCE(ended_at, ?2) WHERE id = ?1").bind(t.test_id, now),
                    db.prepare("UPDATE raid_test_invitations SET status = 'expired' WHERE test_id = ?1 AND status = 'pending'").bind(t.test_id),
                ])
                .then(
                    () => undefined,
                    () => undefined, // before migration 0195
                ),
        );
    }

    private raidStateMessage(tick: number, mask: number, heart: number | null = null): Uint8Array {
        const o = new Out();
        o.u8(Msg.RaidState);
        o.u32(tick);
        o.u32(mask >>> 0);
        if (heart !== null) o.u32(heart >>> 0); // 2.72: only a heart instance's games read it
        return o.done();
    }

    /** 2.65: the branch's state (raidZones.ts) from D1: a change is given from the next step on. */
    async pollRaidState(force: boolean): Promise<void> {
        const raid = this.info?.raid;
        if (!raid || (!force && Date.now() - this.raidPolled < 3000)) return;
        this.raidPolled = Date.now();
        let mask = 0;
        let heart: number | null = null;
        try {
            mask = await branchMaskOf(this.env.DB, raid.event_id, raid.branch);
            if (isHeart(raid.branch)) heart = await heartPackFor(this.env.DB, raid.event_id, raid.instance_id); // 2.74 (phase 6)
            else if (isHorlogerBranch(raid.branch)) heart = await worldBossPackFor(this.env.DB, raid.event_id, raid.branch, raid.instance_id); // raid 2
        } catch {
            return; /* before migration 0142 */
        }
        if (mask === this.raidMask && heart === this.raidHeart) return;
        this.raidMask = mask;
        this.raidHeart = heart;
        if (!this.started) return;
        this.raidStates.push([this.next, mask, heart]);
        this.sendAll(this.raidStateMessage(this.next, mask, heart));
    }

    /**
     * 2.65: who plays in the instance (the consensus counts its active players). 2.68: `from`, the
     * step from which the player holds the seat (when they take it): their contributions are theirs.
     * 2.74: the player is given (a freed seat forgets its player at once); the writes go in order.
     */
    private writeMember(seat: number, playerId: string, active: boolean, left: boolean, from?: number): Promise<void> {
        const raid = this.info?.raid;
        if (!raid || !this.seats[seat] || !playerId) return Promise.resolve();
        const now = nowIso();
        const players = this.seats.filter((x) => !x.vacant && !x.absent && x.playerId).length;
        const db = this.env.DB;
        const write = async () => {
            try {
                await db.batch([
                    db
                        .prepare(
                            `INSERT INTO raid_instance_members (instance_id, player_id, seat, active, joined_at, left_at, seat_from) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)
                             ON CONFLICT (instance_id, player_id) DO UPDATE SET seat = ?3, active = ?4, left_at = ?6, seat_from = COALESCE(?7, seat_from)`,
                        )
                        .bind(raid.instance_id, playerId, seat, active ? 1 : 0, now, left ? now : null, from ?? null),
                    db.prepare("UPDATE raid_instances SET players = ?2, started_at = COALESCE(started_at, ?3), updated_at = ?3 WHERE id = ?1").bind(raid.instance_id, players, now),
                ]);
            } catch {
                /* before migrations 0142 / 0143 */
            }
        };
        this.memberWrites = this.memberWrites.then(write);
        return this.memberWrites;
    }

    private goMessage(): Uint8Array {
        const o = new Out();
        o.u8(Msg.Go);
        // The seed is the level's (GameWorld: levelSeed): the game computes it; 0 here means so.
        o.u32(0);
        o.u32(0);
        o.u8(this.players);
        o.u8(this.delay);
        o.str(this.info!.level.id, 64);
        o.str(this.info!.level.hash, 64);
        o.str(this.attempt, 64);
        return o.done();
    }

    private framesMessage(first: number, count: number): Uint8Array {
        const o = new Out();
        o.u8(Msg.Frames);
        o.u32(first);
        o.u16(count);
        for (let s = 0; s < this.players; ++s) {
            const seat: Frame[] = [];
            for (let i = 0; i < count; ++i) seat.push(this.history[(first + i) * this.players + s]!);
            writeFrames(o, seat);
        }
        return o.done();
    }

    /** A seat in play: held and not absent, or coming back (its step of return chosen). */
    private static inPlay(s: Seat): boolean {
        return !s.absent || s.rejoinAt !== 0;
    }

    private flush() {
        if (!this.started) return;
        const raid = !!this.info?.raid;
        const test = !!this.info?.test; // 2.80
        for (;;) {
            if (this.next >= MAX_TICKS) {
                if (test) return this.endTest(EndReason.TooLong); // 2.80
                const o = new Out();
                o.u8(Msg.End);
                o.u8(EndReason.TooLong);
                this.sendAll(o.done());
                this.started = false;
                if (raid) void this.closeGame();
                return;
            }
            // 2.74: nobody in play (every seat absent, none coming back): the steps stand still. Before,
            // the relay gave standby frames to nobody as fast as it could, up to the 2 h limit (CPU and
            // memory of the object exhausted when the last player of a room left).
            if (!this.seats.some(CoopRoom.inPlay)) break;
            let complete = true;
            for (let k = 0; k < this.players && complete; ++k) {
                const s = this.seats[k]!;
                // 2.65 (raids): 60 s of absence free the seat (the simulation counts the same). 2.80: a test too.
                if ((raid || test) && s.absent && !s.vacant && s.rejoinAt === 0 && this.next - s.absentFrom > STANDBY_LIMIT_TICKS) this.freeSeat(k);
                if (!this.started) return; // 2.80: a test ended (its administrator's seat freed)
                if (s.held) complete = false; // 2.144: the team waits for it (HOLD)
                if (s.absent && (s.rejoinAt === 0 || this.next < s.rejoinAt)) continue;
                if (!s.pending[0]) complete = false;
            }
            if (!complete) break;
            let taken = false;
            for (let k = 0; k < this.players; ++k) {
                const s = this.seats[k]!;
                let f: Frame;
                if (s.absent && (s.rejoinAt === 0 || this.next < s.rejoinAt)) {
                    f = { ...emptyFrame(), flags: s.vacant ? FLAG_VACANT : FLAG_STANDBY };
                } else {
                    if (s.absent) {
                        // 2.68: a seat taken by a late join is held from this step (the raids' contributions).
                        const late = s.vacant;
                        s.absent = false;
                        s.vacant = false;
                        s.rejoinAt = 0;
                        taken = taken || late;
                        void this.writeMember(k, s.playerId, true, false, late ? this.next : undefined);
                    }
                    f = s.pending[0]!;
                }
                s.pending.shift();
                if (raid && this.next === this.info?.raid?.reliefAt) f = { ...f, flags: f.flags | FLAG_RELIEF }; // titan 23: the relief begins
                this.history.push(f);
            }
            if (taken && test) this.refreshTestTable(this.next); // 2.80: a player takes their seat at this step
            ++this.next;
        }
        while (this.flushed < this.next) {
            const n = Math.min(MAX_BATCH, this.next - this.flushed);
            this.sendAll(this.framesMessage(this.flushed, n));
            this.flushed += n;
        }
    }

    /**
     * 2.65 (raids): the seat is free for anybody (vacant frames). 2.74: its player is forgotten at once
     * (a late join may take it before the write is done), unless that player is connected on it right
     * now, catching up: then it is their late join (the seat from their step of return).
     */
    private freeSeat(k: number) {
        const s = this.seats[k];
        if (!s) return; // 2.80: a test ended meanwhile (its seats are gone)
        const who = s.playerId;
        s.vacant = true;
        if (!s.ws) s.playerId = "";
        void this.writeMember(k, who, false, true);
        if (this.info?.test) {
            // 2.80: a test without its administrator for 60 s is over; an invited player's seat is its
            // simulated player's again from this step.
            if (k === 0) return this.endTest(EndReason.HostLeft);
            this.refreshTestTable(this.next);
        }
    }

    /** 2.74 (raids): with nobody in play, a seat absent for 60 s on the clock is freed. */
    private freeIdle(now: number) {
        if (this.seats.some(CoopRoom.inPlay)) return; // someone plays: the steps count (flush)
        this.seats.forEach((s, k) => {
            if (this.started && s.absent && !s.vacant && !s.ws && now - s.absentAt > STANDBY_LIMIT_MS) this.freeSeat(k);
        });
    }

    /** The seat's player is absent from the first step not given yet (the same for everyone). */
    private markAbsent(seat: number) {
        const s = this.seats[seat]!;
        // 2.144 (docs/COOP.md « Partie suspendue »): a team room whose every game keeps its world waits for the player (no
        // step without their input, the inputs already here kept) for HOLD_MS, then settles the seat.
        const hold = !s.absent && !s.settled && !s.vacant && this.holds();
        if (!s.absent) {
            s.absent = true;
            s.absentFrom = this.next;
            s.absentAt = Date.now();
            void this.writeMember(seat, s.playerId, false, false);
        }
        if (s.vacant) s.playerId = ""; // 2.74: a vacant seat taken, left before its step of return: free again
        s.rejoinAt = 0;
        if (hold) {
            s.held = true;
            s.heldAt = Date.now();
        } else s.pending = [];
        s.ws = null;
        s.done = false; // 2.131: a player who left asks nothing (coming back, its game ends the attempt again)
        s.again = false;
        if (hold) this.sendHold();
    }

    private disconnected(seat: number) {
        const s = this.seats[seat];
        if (!s) return;
        if (!this.started) {
            this.seats.splice(seat, 1);
            this.welcomeAll();
            this.lobby();
            return;
        }
        this.markAbsent(seat);
        this.flush();
        // The room empties: a team room forgets everything. 2.74: a raid instance keeps its game (its
        // players come back within 60 s; its alarm frees their seats, then ends it, and stores it meanwhile).
        if (this.seats.every((x) => !x.ws) && !this.info?.raid && !this.info?.test) this.forget();
        else this.sendAgain(); // 2.131: the others see this player left (their « Rejouer » cannot be answered)
    }

    /** 2.144: a held seat not back within HOLD_MS: settled (the team goes on without it). */
    settleHeld(now: number) {
        this.seats.forEach((s, i) => {
            if (this.started && s.held && now - s.heldAt >= HOLD_MS) this.settle(i);
        });
    }

    poll(now: number) {
        this.settleHeld(now);
        this.seats.forEach((s, i) => {
            if (s.ws && now - s.lastSeen > SILENCE_MS) {
                const ws = s.ws;
                try {
                    ws.close(1001, "silence");
                } catch {
                    /* closed */
                }
                this.disconnected(i);
            }
        });
        this.flush();
    }

    /** The room empties: nothing is kept (the session row in D1 stays for the ranking). */
    private forget() {
        this.dropFriendWatchers({}); // the game is over: its friends' spectators are told (spectateRooms.ts)
        this.started = false;
        this.history = [];
        this.seats = [];
        this.next = 0;
        this.flushed = 0;
        this.savedChunks = 0;
        this.storedSteps = 0;
        this.raidStates = [];
        this.testStates = []; // 2.80
        this.testLast = "";
        this.testOrders = [];
    }

    /** 2.74 (raids): the instance's game is over (every seat free, nobody connected): memory and storage. */
    private async closeGame() {
        // Titan 23 / Horloger 6: a wiped instance's game stays stored (its relief replays it: /export), the rest is forgotten.
        const keep = !!this.info?.raid?.wiped;
        if (keep && this.started) await this.persist().catch(() => undefined);
        this.forget();
        if (this.info?.raid && this.env.RAID_CHAT_ROOMS) // 2.95: its « Raid » lines go no more to this room
            await chatRoom(this.env, this.info.raid.event_id)
                .fetch("https://raid-chat/leave", { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify({ room: this.info.id }) })
                .catch(() => undefined);
        try {
            if (!keep) await this.ctx.storage.deleteAll();
            if (this.info) await this.ctx.storage.put("info", this.info);
        } catch {
            /* the next start overwrites it */
        }
    }

    private savedGame(next: number): SavedGame {
        return {
            players: this.players,
            delay: this.delay,
            attempt: this.attempt,
            next,
            seats: this.seats.map((s) => ({ playerId: s.playerId, name: s.name, vacant: s.vacant, absent: s.absent, absentFrom: s.absentFrom, absentAt: s.absentAt })),
            raidStates: this.raidStates,
            raidMask: this.raidMask,
            raidHeart: this.raidHeart, // 2.74 (phase 6)
        };
    }

    /**
     * 2.74 (raids): stores the game (the alarm, every second): each complete part of the history once,
     * the last one again while it fills, and the seats; one write is atomic, so the stored steps always
     * match the stored state. After a restart the game goes on from the last stored step.
     */
    async persist(): Promise<void> {
        if (!this.info?.raid || !this.started) return;
        const next = this.next;
        const full = Math.floor(next / HISTORY_CHUNK);
        while (this.savedChunks < full) {
            const entries: Record<string, unknown> = {};
            for (let k = 0; k < 100 && this.savedChunks < full; ++k, ++this.savedChunks)
                entries["h:" + this.savedChunks] = encodeHistory(this.history, this.savedChunks * HISTORY_CHUNK, HISTORY_CHUNK, this.players);
            entries.game = this.savedGame(this.savedChunks * HISTORY_CHUNK);
            await this.ctx.storage.put(entries);
        }
        const entries: Record<string, unknown> = { game: this.savedGame(next) };
        const tail = next - full * HISTORY_CHUNK;
        if (tail > 0 && next !== this.storedSteps) entries["h:" + full] = encodeHistory(this.history, full * HISTORY_CHUNK, tail, this.players); // unchanged: not written again
        await this.ctx.storage.put(entries);
        this.storedSteps = next;
    }

    /** Titan 23 / Horloger 6: the game as the storage keeps it (its history decoded), null when none or damaged. */
    private async storedGame(): Promise<{ game: SavedGame; history: Frame[] } | null> {
        const game = (await this.ctx.storage.get("game")) as SavedGame | undefined;
        if (!game || game.players < 1 || game.players > MAX_RAID_PLAYERS) return null;
        const parts = Math.ceil(game.next / HISTORY_CHUNK);
        const history: Frame[] = [];
        for (let at = 0; at < parts; at += 100) {
            const keys: string[] = [];
            for (let c = at; c < Math.min(parts, at + 100); ++c) keys.push("h:" + c);
            const got = await this.ctx.storage.get(keys);
            for (let c = at; c < Math.min(parts, at + 100); ++c) {
                const bytes = got.get("h:" + c);
                const part = bytes instanceof Uint8Array ? decodeHistory(bytes, Math.min(HISTORY_CHUNK, game.next - c * HISTORY_CHUNK), game.players) : null;
                if (!part) return null;
                for (const f of part) history.push(f);
            }
        }
        return { game, history };
    }

    /**
     * Titan 23 / Horloger 6 (docs/RAIDS.md « Le groupe de relève reprend tout tel quel »): a relief instance's relay starts from
     * the wiped instance's game: its steps (every computer of the relief replays them: the same zones, monsters, boss, timers),
     * its seats all free (the relief's players take them as late joins), and FLAG_RELIEF on the first step it gives. Nothing
     * comes from a game: the wiped relay's own storage. Nothing imported (no game stored): a fresh instance, as before.
     */
    private async importRelief(wiped: string): Promise<void> {
        if (!this.info?.raid) return;
        try {
            const res = await stub(this.env, wiped).fetch("https://coop/export");
            if (!res.ok) return;
            const g = importGame(new Uint8Array(await res.arrayBuffer()));
            if (!g) return;
            const now = Date.now();
            this.players = g.game.players;
            this.delay = g.game.delay;
            this.attempt = g.game.attempt;
            this.history = g.history;
            this.next = g.game.next;
            this.flushed = g.game.next;
            this.savedChunks = 0;
            this.storedSteps = 0;
            this.raidStates = g.game.raidStates.map(([t, m, h]) => [t, m, h ?? null] as [number, number, number | null]);
            this.raidMask = g.game.raidMask;
            this.raidHeart = g.game.raidHeart ?? null;
            this.seats = [];
            for (let k = 0; k < this.players; ++k) {
                const s = this.seats[this.addSeat("", "")]!;
                s.vacant = true;
                s.absent = true;
                s.absentFrom = this.next;
                s.absentAt = now;
            }
            this.started = true;
            this.info.raid.reliefAt = this.next;
            await this.persist();
            if ((await this.ctx.storage.getAlarm()) === null) await this.ctx.storage.setAlarm(now + 1000);
            log("info", "coop_relief_imported", { room: this.info.id, from: wiped, steps: this.next });
        } catch (err) {
            log("error", "coop_relief_import_failed", { room: this.info.id, error: err instanceof Error ? err.message : String(err) });
        }
    }

    /**
     * 2.74: after a restart of the object (a deployment, an eviction, a crash): the room (a raid
     * instance) and its game come back from storage. Nobody is connected any more: every player is
     * absent from the first step stored, written so in D1 (the consensus counts only who plays), and
     * comes back like any return (history, catch-up, REJOIN); the seats left free after 60 s.
     */
    private async restore(): Promise<void> {
        try {
            const saved = await this.ctx.storage.get(["info", "game"]);
            const info = saved.get("info") as RoomInfo | undefined;
            if (!info) return;
            this.info = info;
            const game = saved.get("game") as SavedGame | undefined;
            if (!info.raid || !game || game.players < 1 || game.players > MAX_RAID_PLAYERS) return;
            const parts = Math.ceil(game.next / HISTORY_CHUNK);
            const history: Frame[] = [];
            for (let at = 0; at < parts; at += 100) {
                const keys: string[] = [];
                for (let c = at; c < Math.min(parts, at + 100); ++c) keys.push("h:" + c);
                const got = await this.ctx.storage.get(keys);
                for (let c = at; c < Math.min(parts, at + 100); ++c) {
                    const bytes = got.get("h:" + c);
                    const count = Math.min(HISTORY_CHUNK, game.next - c * HISTORY_CHUNK);
                    const part = bytes instanceof Uint8Array ? decodeHistory(bytes, count, game.players) : null;
                    if (!part) {
                        log("error", "coop_restore_damaged", { room: info.id, part: c });
                        return; // damaged: the instance starts again (the branch's state is in D1)
                    }
                    for (const f of part) history.push(f);
                }
            }
            const now = Date.now();
            this.players = game.players;
            this.delay = game.delay;
            this.attempt = game.attempt;
            this.history = history;
            this.next = game.next;
            this.flushed = game.next;
            this.savedChunks = Math.floor(game.next / HISTORY_CHUNK);
            this.storedSteps = game.next;
            this.raidStates = game.raidStates.map(([t, m, h]) => [t, m, h ?? null] as [number, number, number | null]);
            this.raidMask = game.raidMask;
            this.raidHeart = game.raidHeart ?? null; // 2.74 (phase 6): the heart's shared state given so far
            this.seats = game.seats.map((s) => ({
                playerId: s.vacant ? "" : s.playerId,
                name: s.name,
                ws: null,
                ready: true,
                rtt: -1,
                lastSeen: now,
                absent: true,
                absentFrom: s.absent ? Math.min(s.absentFrom, game.next) : game.next,
                absentAt: s.absent ? s.absentAt : now,
                rejoinAt: 0,
                pending: [],
                budget: { start: now, count: 0 },
                vacant: s.vacant,
                done: false,
                again: false,
                caps: false,
                lobbyCaps: false,
                suit: "",
                poses: { start: 0, count: 0 },
                companion: null,
                companionAt: 0,
                held: false,
                settled: false,
                holdReason: HOLD_LOST,
                heldAt: 0,
            }));
            this.started = true;
            this.restores++;
            log("warn", "coop_restored", { room: info.id, steps: game.next });
            this.seats.forEach((s, k) => {
                if (!s.vacant && s.playerId) void this.writeMember(k, s.playerId, false, false);
            });
            await this.memberWrites;
            if ((await this.ctx.storage.getAlarm()) === null) await this.ctx.storage.setAlarm(now + 1000);
        } catch (err) {
            log("error", "coop_restore_failed", { error: err instanceof Error ? err.message : String(err) });
        }
    }

    private lobby() {
        this.armCountdown(); // 2.146
        const data = {
            level: this.info?.level.id ?? "",
            hash: this.info?.level.hash ?? "",
            title: this.info?.level.title ?? "",
            source: this.info?.level.source ?? "campaign",
            version: this.info?.level.version ?? 0,
            size: this.info?.level.size ?? 0,
            started: this.started,
            // 2.146: each seat's suit (its profile's, read here: never a game's word).
            seats: this.seats.map((s, i) => ({ seat: i, name: s.name, account: s.playerId, ready: this.counted(s, i), ping: s.rtt, connected: s.ws !== null, ...(s.suit ? { suit: s.suit } : {}), ...(s.companion ? { companion: s.companion } : {}) })),
            // 2.146: the room starts by itself (its host's game says « Prêt »), in `countdown` ms once everyone is ready.
            ...(this.teamRoom() && this.seats[0]?.lobbyCaps ? { auto: true } : {}),
            ...(this.countdownAt ? { countdown: Math.max(0, this.countdownAt - Date.now()) } : {}),
            // 2.144: a test's players waiting for its next launch (their names: the administrator's « Relancer avec »).
            ...(this.info?.test ? { waiting: [...this.waiting.values()].map((w) => ({ name: w.name, account: w.playerId })) } : {}),
            // 2.121 (coopRooms.ts): public or private.
            visibility: this.info?.visibility ?? "private",
        };
        this.syncRoom();
        const encode = (d: object) => {
            const text = new TextEncoder().encode(JSON.stringify(d));
            const o = new Uint8Array(text.length + 1);
            o[0] = Msg.Lobby;
            o.set(text, 1);
            return o;
        };
        const o = encode(data);
        for (const w of this.waiting.keys()) this.send(w, o); // 2.144: a test's waiting players see it too
        const host = this.info && !this.info.raid && !this.info.test ? this.seats.find((s) => s.playerId === this.info!.host && s.ws) : undefined;
        if (!host) return this.sendAll(o);
        // 2.121: the players invited, to the host only (who cancels an invitation; the others never see whom).
        const forHost = encode({ ...data, invited: this.info!.invited });
        for (const s of this.seats) this.send(s.ws, s === host ? forHost : o);
        for (const w of this.watchers) this.send(w, o);
    }

    // ------------------------------------------------------------------ 2.95: the raid's chat (raidChat.ts)

    /** The « Groupe » a socket's player belongs to here: 0 in a raid instance (its own, else none), their group of a test. */
    private chatGroupOf(peer: ChatPeer): number | null {
        if (this.info?.test) {
            const p = this.testPlaces.get(peer.playerId);
            return p && p.group >= 0 ? p.group : null;
        }
        return peer.member ? 0 : null;
    }

    /** Gives `line` to the sockets `to` keeps, except those of players who blocked its author (or were blocked). */
    private deliverChat(line: ChatLine, to: (p: ChatPeer) => boolean) {
        const bytes = encodeChatLine(line);
        for (const [ws, p] of this.chatPeers) if (to(p) && !(line.account && p.blocked.has(line.account))) this.send(ws, bytes);
    }

    private refuse(ws: WebSocket, channel: number, text: string) {
        this.send(ws, encodeChatLine(notice(channel, text)));
    }

    /** A socket just welcomed: the last lines of its channels (marked as history: the game keeps each one once). */
    private chatWelcome(ws: WebSocket) {
        const peer = this.chatPeers.get(ws);
        if (!peer) return;
        const group = this.chatGroupOf(peer);
        const old = (l: ChatLine) => !(l.account && peer.blocked.has(l.account));
        if (group !== null)
            for (const g of this.groupChat.lines) if (g.group === group && old(g.line)) this.send(ws, encodeChatLine({ ...g.line, flags: FLAG_HISTORY }));
        if (this.info?.test) {
            for (const l of this.testRaidChat.lines) if (old(l)) this.send(ws, encodeChatLine({ ...l, flags: FLAG_HISTORY }));
            return;
        }
        if (!this.info?.raid || !this.env.RAID_CHAT_ROOMS) return;
        // A raid instance: it joins its event's room (its « Raid » lines come here from now on), and the last ones.
        void chatRoom(this.env, this.info.raid.event_id)
            .fetch("https://raid-chat/join", { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify({ room: this.info.id }) })
            .then(async (res) => {
                const r = (await res.json()) as { history?: ChatLine[] };
                if (!this.chatPeers.has(ws)) return;
                for (const l of r.history ?? []) if (old(l)) this.send(ws, encodeChatLine({ ...l, channel: ChatChannel.Raid, flags: FLAG_HISTORY }));
            })
            .catch(() => undefined);
    }

    /**
     * A CHAT_SEND of a socket: false when malformed (its socket is closed). The author is the socket's session; the
     * text cleaned, 200 characters at most, at the pace of CHAT_BURST then one a second; « Groupe » here, « Raid »
     * through the event's room (a test: here too). What is refused is told to its author only (a notice).
     */
    private chat(ws: WebSocket, bytes: Uint8Array): boolean {
        const msg = decodeChatSend(bytes);
        if (!msg) return false;
        const peer = this.chatPeers.get(ws);
        if (!peer) return true; // a room without the chat (never sent: its WELCOME did not say it)
        const text = cleanChatText(msg.text);
        if (!text) return true;
        if (chatLength(text) > CHAT_MAX_CHARS) {
            this.refuse(ws, msg.channel, ChatRefusal.TooLong);
            return true;
        }
        if (msg.channel === ChatChannel.Group) {
            const group = this.chatGroupOf(peer);
            if (group === null) {
                this.refuse(ws, msg.channel, this.info?.test ? ChatRefusal.NoTestGroup : ChatRefusal.NotYourGroup);
                return true;
            }
            if (!peer.bucket.take()) {
                this.refuse(ws, msg.channel, ChatRefusal.TooFast);
                return true;
            }
            const line: ChatLine = { channel: ChatChannel.Group, flags: 0, at: unixNow(), account: peer.playerId, name: peer.name, label: "", text };
            this.groupChat.push({ line, group });
            this.deliverChat(line, (p) => this.chatGroupOf(p) === group);
            return true;
        }
        if (!peer.bucket.take()) {
            this.refuse(ws, msg.channel, ChatRefusal.TooFast);
            return true;
        }
        const line: ChatLine = { channel: ChatChannel.Raid, flags: 0, at: unixNow(), account: peer.playerId, name: peer.name, label: peer.label, text };
        if (this.info?.test) {
            this.testRaidChat.push(line);
            this.deliverChat(line, () => true);
            return true;
        }
        if (!this.info?.raid || !this.env.RAID_CHAT_ROOMS) {
            this.refuse(ws, msg.channel, ChatRefusal.RaidUnavailable);
            return true;
        }
        void chatRoom(this.env, this.info.raid.event_id)
            .fetch("https://raid-chat/post", {
                method: "POST",
                headers: { "content-type": "application/json" },
                body: JSON.stringify({ room: this.info.id, account: line.account, name: line.name, label: line.label, text }),
            })
            .then(async (res) => {
                if (res.ok) return;
                const r = (await res.json().catch(() => ({}))) as { error?: string };
                this.refuse(ws, msg.channel, r.error === "busy" ? ChatRefusal.RaidBusy : r.error === "too_fast" ? ChatRefusal.TooFast : ChatRefusal.RaidUnavailable);
            })
            .catch(() => this.refuse(ws, msg.channel, ChatRefusal.RaidUnavailable));
        return true;
    }

    // ------------------------------------------------------------------ 2.121: public rooms (coopRooms.ts)

    /**
     * A player neither the host nor invited enters a PUBLIC room (the Worker checked them and said so with
     * `x-coop-public`: never a header of the game's), before its game starts; a player who holds a seat comes
     * back to it whatever the room is now.
     */
    private mayEnterPublic(request: Request, playerId: string): boolean {
        if (!this.info || this.info.raid || this.info.test) return false;
        if (this.seats.some((s) => s.playerId === playerId && !s.vacant)) return true;
        return request.headers.get("x-coop-public") === "1" && this.info.visibility === "public" && !this.started;
    }

    private roomSync = { key: "", at: 0 };
    private roomWrites: Promise<void> = Promise.resolve();

    /**
     * What the list of the public rooms knows of this team room (coop_rooms): written when its seats, its
     * visibility or its start change, and every ROOM_BEAT_MS while somebody waits in it (a silent line is
     * never listed: its object went away). In order, never an older state over a newer one.
     */
    private syncRoom(force = false) {
        const info = this.info;
        if (!info || info.raid || info.test) return;
        const members = this.seats.filter((s) => !s.vacant && s.playerId).map((s) => s.playerId);
        const key = JSON.stringify([info.visibility ?? "private", members, this.started, this.rules, info.level.id, info.level.hash]);
        const now = Date.now();
        if (!force && key === this.roomSync.key && now - this.roomSync.at < ROOM_BEAT_MS) return;
        this.roomSync = { key, at: now };
        const l = info.level;
        const db = this.env.DB;
        const write = () =>
            db
                .prepare(
                    `INSERT INTO coop_rooms (id, host_id, visibility, source, level_id, version, title, extreme, members, players, max_players, started, created_at, seen_at, level_hash, rules)
                     VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16)
                     ON CONFLICT (id) DO UPDATE SET visibility = ?3, source = ?4, level_id = ?5, version = ?6, title = ?7, extreme = ?8, members = ?9, players = ?10,
                       started = ?12, seen_at = ?14, level_hash = ?15, rules = ?16`,
                )
                .bind(info.id, info.host, info.visibility ?? "private", l.source === "community" ? "community" : "campaign", l.id, l.version ?? null, l.title,
                    info.extreme ? 1 : 0, JSON.stringify(members), members.length, MAX_PLAYERS, this.started ? 1 : 0, new Date(info.created).toISOString(),
                    new Date(now).toISOString(), l.hash, this.rules)
                .run()
                .then(
                    () => undefined,
                    () => undefined, // before migration 0270: the room plays, it is not listed
                );
        this.roomWrites = this.roomWrites.then(write);
        this.ctx.waitUntil(this.roomWrites);
    }

    // ------------------------------------------------------------------ a friend's spectators (spectateRooms.ts)

    /**
     * Where `friend` plays here and a watch key, renewed for FRIEND_LEASE_MS (`key` when it is still this friend's,
     * else a new one); `live: false` when they do not play here now (a lobby, a test, a wiped group, their seat absent).
     * The Worker checked the friendship and answers the game: the accounts of the seats never leave it.
     */
    private friendLease(body: { friend: string; key?: string }) {
        const now = Date.now();
        this.checkFriendLeases(now, true);
        const info = this.info;
        const k = this.seats.findIndex((s) => s.playerId === body.friend && !s.vacant);
        const s = k >= 0 ? this.seats[k]! : null;
        if (!info || info.test || info.raid?.wiped || !this.started || !s || !s.ws || s.absent) return { live: false };
        let key = body.key && this.friendLeases.get(body.key)?.friend === body.friend ? body.key : "";
        if (!key) {
            if (this.friendLeases.size >= MAX_FRIEND_WATCHERS) return { live: false, full: true };
            key = crypto.randomUUID();
            this.friendLeases.set(key, { friend: body.friend, until: 0, ws: null, welcomed: false });
        }
        this.friendLeases.get(key)!.until = now + FRIEND_LEASE_MS;
        return {
            live: true,
            key,
            lease_ms: FRIEND_LEASE_MS,
            kind: info.raid ? "raid" : "coop",
            level: info.level,
            players: this.players,
            friend_seat: k,
            seats: this.seats.flatMap((x, i) => (x.vacant || !x.playerId ? [] : [{ seat: i, player_id: x.playerId, name: x.name, playing: !!x.ws && !x.absent }])),
        };
    }

    /** Ends the spectators whose key was not renewed in time or whose friend holds no seat here any more (once a second). */
    private checkFriendLeases(now = Date.now(), force = false) {
        if (this.friendLeases.size === 0 || (!force && now - this.friendChecked < 1000)) return;
        this.friendChecked = now;
        for (const [key, l] of [...this.friendLeases]) {
            const seated = this.started && this.seats.some((s) => s.playerId === l.friend && !s.vacant);
            if (now > l.until || !seated) this.dropFriendWatchers({ key });
        }
    }

    /** A key (`key`), every key watching a player (`friend`), or all of them (neither): ended, their sockets told (END). */
    private dropFriendWatchers(which: { key?: string; friend?: string }) {
        for (const [key, l] of [...this.friendLeases]) {
            if ((which.key && key !== which.key) || (which.friend && l.friend !== which.friend)) continue;
            this.friendLeases.delete(key);
            if (l.ws) this.endTo(l.ws, EndReason.Finished);
        }
    }

    /** What every game receives, to the friends' spectators too, never the LOBBY (the accounts of the seats). */
    private sendFriendWatchers(bytes: Uint8Array) {
        if (this.friendLeases.size === 0 || bytes[0] === Msg.Lobby) return;
        this.checkFriendLeases();
        for (const l of this.friendLeases.values()) if (l.ws && l.welcomed) this.send(l.ws, bytes);
    }

    /**
     * The socket of a friend's spectator (its key, the Worker's headers): the game as a raid's spectator gets it (WELCOME
     * with no seat, GO, the history), then every step. It never holds a seat, never plays, never reads or writes the chat:
     * its PING is answered, anything else is ignored. The same key again (a link that died): the newest socket wins.
     */
    private friendSocket(request: Request): Response {
        const key = request.headers.get("x-watch-key") ?? "";
        const friend = request.headers.get("x-watch-friend") ?? "";
        this.checkFriendLeases(Date.now(), true);
        const lease = this.friendLeases.get(key);
        if (!lease || lease.friend !== friend || request.headers.get("upgrade")?.toLowerCase() !== "websocket")
            return Response.json({ error: "no lease" }, { status: 404 });
        if (lease.ws) this.endTo(lease.ws, EndReason.Refused);
        const pair = new WebSocketPair();
        const [client, server] = Object.values(pair) as [WebSocket, WebSocket];
        server.accept();
        server.binaryType = "arraybuffer";
        lease.ws = server;
        lease.welcomed = false;
        const budget = { start: Date.now(), count: 0 };
        server.addEventListener("message", (ev) => {
            if (lease.ws !== server) return;
            const now = Date.now();
            if (now - budget.start > 1000) {
                budget.start = now;
                budget.count = 0;
            }
            if (typeof ev.data === "string" || ++budget.count > MAX_MESSAGES_PER_SECOND) {
                lease.ws = null;
                return this.endTo(server, EndReason.Refused);
            }
            const bytes = ArrayBuffer.isView(ev.data) ? new Uint8Array(ev.data.buffer, ev.data.byteOffset, ev.data.byteLength) : new Uint8Array(ev.data as ArrayBuffer);
            if (!lease.welcomed) return this.welcomeFriend(server, lease, bytes);
            if (bytes[0] === Msg.Ping && bytes.length >= 5) {
                const r = new In(bytes);
                r.u8();
                const o = new Out();
                o.u8(Msg.Pong);
                o.u32(r.u32());
                this.send(server, o.done());
            }
            // An input, a start, a result, a chat line…: ignored (a spectator never plays nor speaks here).
        });
        const gone = () => {
            if (lease.ws !== server) return;
            lease.ws = null;
            lease.welcomed = false;
        };
        server.addEventListener("close", gone);
        server.addEventListener("error", gone);
        return new Response(null, { status: 101, webSocket: client });
    }

    /** A friend's spectator's HELLO: told it holds no seat, then the game so far (a team room: refused with other rules). */
    private welcomeFriend(ws: WebSocket, lease: FriendLease, bytes: Uint8Array) {
        const r = new In(bytes);
        const type = r.u8();
        const protocol = r.u8();
        r.u8();
        r.str(24);
        if (r.ok && r.at < r.b.length) r.str(64);
        const rules = r.ok && r.at < r.b.length ? r.u8() : RULES_BEFORE_280;
        if (type !== Msg.Hello || !r.end() || protocol !== PROTOCOL) {
            lease.ws = null;
            return this.endTo(ws, EndReason.Refused);
        }
        // A team room plays one version of the rules: a game of another one would not replay it the same.
        if (!this.info?.raid && this.rules !== null && rules !== this.rules) {
            lease.ws = null;
            return this.endTo(ws, EndReason.Rules);
        }
        lease.welcomed = true;
        const o = new Out();
        o.u8(Msg.Welcome);
        o.u8(WATCHER_SEAT);
        o.u8(PROTOCOL);
        this.send(ws, o.done());
        if (!this.started) return;
        this.send(ws, this.goMessage());
        for (const [t, m, h] of this.raidStates) this.send(ws, this.raidStateMessage(t, m, h));
        for (let t = 0; t < this.next; t += MAX_BATCH) this.send(ws, this.framesMessage(t, Math.min(MAX_BATCH, this.next - t)));
    }

    private async writeSession() {
        try {
            await this.env.DB.prepare(
                `INSERT OR IGNORE INTO coop_sessions (attempt_id, room_id, level_id, level_hash, size, players, created_at)
                 VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)`,
            )
                .bind(this.attempt, this.info!.id, this.info!.level.id, this.info!.level.hash, this.players, JSON.stringify(this.seats.map((s) => s.playerId)), nowIso())
                .run();
        } catch {
            /* before migration 0140: the game still runs, it is not ranked */
        }
    }

    /** The digest of the steps 0 .. ticks-1 relayed (the team replay must carry exactly these). */
    private async writeResult(ticks: number) {
        if (this.resultWritten) return;
        this.resultWritten = true;
        const attempt = this.attempt; // 2.131: this attempt's, even if the team starts the next one meanwhile
        const digest = await crypto.subtle.digest("SHA-256", canonical(this.history.slice(0, ticks * this.players)));
        try {
            await this.env.DB.prepare("UPDATE coop_sessions SET ticks = ?2, inputs_hash = ?3 WHERE attempt_id = ?1 AND ticks IS NULL")
                .bind(attempt, ticks, toHex(new Uint8Array(digest)))
                .run();
        } catch {
            /* not ranked */
        }
    }
}

// ------------------------------------------------------------------ routes

export function stub(env: Bindings, roomId: string) {
    return env.COOP_ROOMS.get(env.COOP_ROOMS.idFromName(roomId));
}

export async function ask<T>(env: Bindings, roomId: string, path: string, body?: unknown): Promise<T> {
    const res = await stub(env, roomId).fetch("https://coop" + path, body === undefined ? {} : { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify(body) });
    return (await res.json()) as T;
}

/**
 * POST /coop/rooms {level: {source, id, hash, title, version?}, visibility?} : a room hosted by me. 2.63.5: a
 * community level (`id` its online id, `version` a published version) must be published, and `hash` that
 * version's fingerprint: every guest downloads exactly that version (its title and package size come from
 * here, never from the game). 2.121: every level, EXTRÊME or not; `visibility` « private » (by default:
 * invitation only) or « public » (listed for every connected player, coopRooms.ts).
 */
export async function createRoom(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    await rateLimit(ctx, RULES.coopRoom, "player:" + auth.player.id);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["level", "visibility"]);
    const level = body.level as Record<string, unknown> | undefined;
    if (!level || typeof level !== "object" || Array.isArray(level)) v.fail("level", "niveau attendu");
    const visibility = v.oneOf("visibility", ["public", "private"] as const, { optional: true }) ?? "private";
    v.done();
    const { info, extreme } = await readRoomLevel(ctx, level!);
    const roomId = crypto.randomUUID();
    await ask(ctx.env, roomId, "/create", { id: roomId, host: auth.player.id, host_name: auth.player.username, level: info, visibility, extreme });
    return json(ctx, { room: { id: roomId, host: auth.player.id, level: info, visibility } }, { status: 201 });
}

/**
 * The level of a team room as the game sends it ({source, id, hash, title, version?}), checked the same way
 * for a new room (createRoom) and a level changed in its lobby (coopRooms.ts updateRoom): a campaign level
 * by its id and fingerprint (EXTRÊME when that revision has a race; 2.145: its name from the server's levels when it
 * knows it), a community level published in that version with that fingerprint (its title and package size from here,
 * never from the game).
 */
export async function readRoomLevel(ctx: Ctx, level: Record<string, unknown>): Promise<{ info: RoomLevel; extreme: boolean }> {
    const lv = new Validator(level, ["source", "id", "hash", "title", "version"]);
    const source = lv.oneOf("source", ["campaign", "community"] as const)!;
    const id = lv.str("id", { min: 1, max: 64, pattern: source === "community" ? ID_RE : LEVEL_ID_RE })!;
    const hash = lv.str("hash", { min: 64, max: 64, pattern: HASH_RE })!;
    let title = lv.str("title", { min: 1, max: 80 })!;
    const version = lv.int("version", { min: 1, max: 100000, optional: source !== "community" });
    lv.done();
    const info: RoomInfo["level"] = { source, id, hash, title };
    let extreme = false;
    if (source === "community") {
        const row = await ctx.env.DB.prepare(
            `SELECT l.title, l.extreme, l.status, v.level_hash, v.package_size, v.status AS version_status
             FROM community_levels l JOIN community_level_versions v ON v.level_id = l.id AND v.version = ?2 WHERE l.id = ?1`,
        )
            .bind(id, version)
            .first<{ title: string; extreme: number; status: string; level_hash: string; package_size: number | null; version_status: string }>();
        if (!row || row.status !== "published" || row.version_status === "uploading")
            throw Errors.notFound("COMMUNITY_VERSION_NOT_FOUND", "Ce niveau n'est pas publié dans cette version.");
        extreme = !!row.extreme; // 2.121: every level of the community plays in a team
        if (row.level_hash !== hash) throw Errors.conflict("LEVEL_VERSION_MISMATCH", "Cette copie du niveau n'est pas sa version publiée : retéléchargez-la.");
        title = row.title.slice(0, 80);
        info.title = title;
        info.version = version!;
        info.size = row.package_size ?? 0;
    } else {
        // 2.121: a campaign level's revision with a race is EXTRÊME (ranked by progression; the others by time).
        // 2.145: its name from here when the server knows the level (invitations, public rooms, notifications and the
        // lobby of a game that has not got it name it so), never the host's words; the game's title only otherwise.
        const row = await ctx.env.DB.prepare(
            `SELECT (SELECT name FROM levels WHERE id = ?1) AS name,
                    (SELECT race IS NOT NULL FROM level_versions WHERE level_id = ?1 AND content_hash = ?2) AS extreme`,
        )
            .bind(id, hash)
            .first<{ name: string | null; extreme: number | null }>();
        extreme = !!row?.extreme;
        if (row?.name) info.title = row.name.slice(0, 80);
    }
    return { info, extreme };
}

/**
 * POST /coop/rooms/{roomId}/invite {player_id} : the host invites an accepted friend. 2.121: one invitation
 * per room and friend (coop_invitations): inviting again refreshes it and its notification (unread, of
 * now), never a second one.
 */
export async function invite(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    await rateLimit(ctx, RULES.coopInvite, "player:" + auth.player.id);
    const roomId = ctx.params.roomId ?? "";
    if (!ID_RE.test(roomId)) throw Errors.notFound("ROOM_NOT_FOUND", "Salon introuvable.");
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["player_id"]);
    const friend = v.str("player_id", { min: 36, max: 36, pattern: ID_RE })!;
    v.done();
    const st = await ask<{ exists: boolean; host: string | null; level: RoomInfo["level"] | null; started: boolean }>(ctx.env, roomId, "/status");
    if (!st.exists || st.host !== auth.player.id) throw Errors.notFound("ROOM_NOT_FOUND", "Salon introuvable.");
    if (st.started) throw Errors.conflict("ROOM_STARTED", "La partie a déjà commencé.");
    const ok = await ctx.env.DB.prepare(
        `SELECT 1 AS x FROM players p WHERE p.id = ?2 AND p.account_status = 'active'
           AND EXISTS (SELECT 1 FROM player_friends f WHERE f.status = 'accepted'
                       AND ((f.player_id = ?1 AND f.friend_id = ?2) OR (f.player_id = ?2 AND f.friend_id = ?1)))
           AND NOT EXISTS (SELECT 1 FROM player_blocks b WHERE (b.player_id = ?1 AND b.blocked_id = ?2) OR (b.player_id = ?2 AND b.blocked_id = ?1))`,
    )
        .bind(auth.player.id, friend)
        .first();
    if (!ok) throw Errors.forbidden("NOT_FRIENDS", "On ne peut inviter qu'un ami.");
    await ask(ctx.env, roomId, "/invite", { player_id: friend });
    const now = nowIso();
    const title = st.level?.title ?? "";
    const levelId = st.level?.id ?? "";
    try {
        await ctx.env.DB.prepare(
            `INSERT INTO coop_invitations (room_id, player_id, host_id, level_id, title, status, created_at, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, 'pending', ?6, ?6)
             ON CONFLICT (room_id, player_id) DO UPDATE SET status = 'pending', title = ?5, level_id = ?4, updated_at = ?6`,
        )
            .bind(roomId, friend, auth.player.id, levelId, title, now)
            .run();
    } catch {
        /* before migration 0270: the room still lets the friend in */
    }
    // Its notification: the same one refreshed (unread, of now), else a new one with the room's key.
    const data = { room: roomId, title, level: levelId };
    const key = "coop_invite:" + roomId;
    const again = await ctx.env.DB.prepare("UPDATE notifications SET created_at = ?3, read_at = NULL, actor_id = ?4, data = ?5, count = 1 WHERE player_id = ?1 AND group_key = ?2")
        .bind(friend, key, now, auth.player.id, JSON.stringify(data))
        .run();
    if (!again.meta.changes) await notify(ctx, friend, "coop_invite", { actor: auth.player.id, data, groupKey: key });
    await stampInvited(ctx, [friend], now); // 0305: its game knows within seconds, even during a run
    return json(ctx, { invited: friend });
}

/** 2.121: a team room as its object tells it (GET /status). */
export interface RoomStatus {
    exists: boolean;
    host: string | null;
    level: RoomInfo["level"] | null;
    invited: string[];
    started: boolean;
    visibility?: "public" | "private";
    seats: { seat: number; player_id: string; name: string; connected: boolean; vacant: boolean }[];
    raid: unknown;
    test: unknown;
}

/** 2.121: whether `me` and one of `others` blocked the other (either way). */
export async function blockedAmong(ctx: Ctx, me: string, others: string[]): Promise<boolean> {
    const ids = others.filter((x) => x && x !== me);
    if (!ids.length) return false;
    return !!(await ctx.env.DB.prepare(
        `SELECT 1 AS x FROM player_blocks b WHERE (b.player_id = ?1 AND b.blocked_id IN (SELECT value FROM json_each(?2)))
            OR (b.blocked_id = ?1 AND b.player_id IN (SELECT value FROM json_each(?2))) LIMIT 1`,
    )
        .bind(me, JSON.stringify(ids))
        .first());
}

/**
 * 2.121: who opens a team room's socket: its host; a player who holds a seat in it (coming back); a player
 * invited (an invitation cancelled is no longer there); or, a PUBLIC room whose game has not started and
 * that has a free seat, any player — never one blocked by one of its players or who blocked one of them
 * (checked at each entry). « public » for the last one (the room lets them in on this Worker's word
 * only). A raid's or a test's room is never entered here (their own routes check their players).
 */
async function enterRoom(ctx: Ctx, roomId: string, me: string): Promise<"member" | "public" | null> {
    const st = await ask<RoomStatus>(ctx.env, roomId, "/status");
    if (!st.exists || st.raid || st.test) return null;
    const seated = st.seats.filter((x) => !x.vacant && x.player_id).map((x) => x.player_id);
    if (st.host === me || seated.includes(me)) return "member";
    if (await blockedAmong(ctx, me, [st.host ?? "", ...seated])) return null;
    if (st.invited.includes(me)) return "member";
    if (st.visibility !== "public") return null;
    if (st.started) throw Errors.conflict("ROOM_STARTED", "La partie a déjà commencé.");
    if (seated.length >= MAX_PLAYERS) throw Errors.conflict("ROOM_FULL", "Ce salon est complet.");
    return "public";
}

/** GET /coop/rooms/{roomId}/socket : the WebSocket of a game (the host, an invited friend, 2.121: anyone in a public room). */
export async function socket(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const roomId = ctx.params.roomId ?? "";
    if (!ID_RE.test(roomId)) throw Errors.notFound("ROOM_NOT_FOUND", "Salon introuvable.");
    if (ctx.request.headers.get("upgrade")?.toLowerCase() !== "websocket") throw new ApiError(426, "UPGRADE_REQUIRED", "Connexion WebSocket attendue.");
    const headers = new Headers(ctx.request.headers);
    headers.set("x-player-id", auth.player.id);
    headers.set("x-player-name", auth.player.username);
    setChatHeaders(headers, null); // 2.95: a team room has no chat (never the game's own headers)
    headers.delete("x-coop-public"); // 2.121: said by this Worker only (enterRoom), never by a game
    const entry = await enterRoom(ctx, roomId, auth.player.id);
    if (!entry) throw Errors.notFound("ROOM_NOT_FOUND", "Salon introuvable.");
    if (entry === "public") headers.set("x-coop-public", "1");
    const res = await stub(ctx.env, roomId).fetch(new Request("https://coop/socket", { headers }));
    if (res.status === 403 || res.status === 404) throw Errors.notFound("ROOM_NOT_FOUND", "Salon introuvable.");
    return res;
}
