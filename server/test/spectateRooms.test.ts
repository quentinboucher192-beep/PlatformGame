// Watching a friend who plays a raid or an online coop room (spectateRooms.ts, docs/online/API.md §8.7 ter): the server
// finds the room from what the relays wrote (never from the game), gives a watch key only between friends who allow it
// (the rules of the solo run), and the spectator's socket only receives: it never takes a seat, never plays, never
// counts against the players or the raid's spectators, and the players watched learn nothing.

import { env, SELF, runInDurableObject } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { EndReason, FRIEND_LEASE_MS, MAX_FRIEND_WATCHERS, Msg, WATCHER_SEAT, emptyFrame, readFrames, type Frame } from "../src/coop";
import { COOP_SIMULATION_VERSION } from "../src/coopRace";
import { LEVEL_HASH, api, freshIp, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { raidGroups } from "./raidGroups";

beforeEach(seedAll);

const V = "/api/v1";
const EMBLEM = { shape: "star", primary: "#FFD27A", secondary: "#a66bff" };
const iso = (minutes: number) => new Date(Date.now() + minutes * 60000).toISOString();

async function befriend(a: TestPlayer, b: TestPlayer): Promise<void> {
    expect((await api("POST", `${V}/friends/request`, { token: a.token, body: { player_id: b.id } })).status).toBe(201);
    expect((await api("POST", `${V}/friends/accept`, { token: b.token, body: { player_id: a.id } })).status).toBe(200);
}
const online = async (p: TestPlayer) => expect((await api("POST", `${V}/presence`, { token: p.token, body: { state: "active" } })).status).toBe(200);

// ------------------------------------------------------------------ bytes on the wire

const u32 = (v: number) => [v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255];
const str = (s: string) => {
    const e = new TextEncoder().encode(s);
    return [e.length, ...e];
};
const hello = (rules = COOP_SIMULATION_VERSION) => Uint8Array.from([Msg.Hello, 1, 255, ...str("Test"), ...str(""), rules]);
const ping = () => Uint8Array.from([Msg.Ping, ...u32(4321), 20, 0]);
const ready = () => Uint8Array.from([Msg.Ready, 1]);
const start = (n: number) => Uint8Array.from([Msg.Start, n]);
const result = (ticks: number) => Uint8Array.from([Msg.Result, ...u32(ticks)]);
const catchupDone = (t: number) => Uint8Array.from([Msg.CatchupDone, ...u32(t)]);

function input(first: number, frames: Frame[]): Uint8Array {
    const out: number[] = [Msg.Input, ...u32(first), frames.length];
    let prev = emptyFrame();
    for (const f of frames) {
        let m = 0;
        if (f.held !== prev.held) m |= 1;
        if (f.pressed) m |= 2;
        if (f.released) m |= 4;
        if (f.mx !== prev.mx) m |= 8;
        if (f.my !== prev.my) m |= 16;
        if (f.flags) m |= 32;
        if (f.choice) m |= 64;
        out.push(m);
        if (m & 1) out.push(...u32(f.held));
        if (m & 2) out.push(...u32(f.pressed));
        if (m & 4) out.push(...u32(f.released));
        if (m & 8) out.push(f.mx & 255);
        if (m & 16) out.push(f.my & 255);
        if (m & 32) out.push(f.flags);
        if (m & 64) out.push(f.choice);
        prev = f;
    }
    return Uint8Array.from(out);
}

const RIGHT: Frame = { ...emptyFrame(), held: 2, mx: 127 };

class Game {
    got: Uint8Array[] = [];
    closed = false;
    constructor(public ws: WebSocket) {
        ws.accept();
        ws.binaryType = "arraybuffer";
        ws.addEventListener("message", (ev) => {
            this.got.push(new Uint8Array(ev.data as ArrayBuffer));
        });
        ws.addEventListener("close", () => (this.closed = true));
        ws.addEventListener("error", () => (this.closed = true));
    }
    send(b: Uint8Array) {
        if (!this.closed) this.ws.send(b);
    }
    of(type: number) {
        return this.got.filter((m) => m[0] === type);
    }
    seat(): number {
        return this.of(Msg.Welcome).at(-1)?.[1] ?? -1;
    }
    delay(): number {
        return this.of(Msg.Go)[0]?.[10] ?? 0;
    }
    /** Every team frame received, step by step. */
    frames(players: number): Frame[][] {
        const out: Frame[][] = [];
        for (const m of this.of(Msg.Frames)) {
            const v = new DataView(m.buffer, m.byteOffset, m.byteLength);
            const first = v.getUint32(1, true);
            const n = v.getUint16(5, true);
            const reader = {
                b: m,
                at: 7,
                ok: true,
                need(k: number) {
                    if (!this.ok || this.at + k > this.b.length) this.ok = false;
                    return this.ok;
                },
                u8() {
                    return this.need(1) ? this.b[this.at++]! : 0;
                },
                u32() {
                    return (this.u8() | (this.u8() << 8) | (this.u8() << 16) | (this.u8() << 24)) >>> 0;
                },
                i8() {
                    const x = this.u8();
                    return x > 127 ? x - 256 : x;
                },
            };
            const seats: Frame[][] = [];
            for (let s = 0; s < players; ++s) seats.push(readFrames(reader as never, n)!);
            for (let i = 0; i < n; ++i) out[first + i] = seats.map((f) => f[i]!);
        }
        return out;
    }
}

const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));
async function until(cond: () => boolean | Promise<boolean>, ms = 3000): Promise<void> {
    const end = Date.now() + ms;
    while (!(await cond())) {
        if (Date.now() > end) throw new Error("condition not reached in time");
        await sleep(10);
    }
}

const coopRoom = (id: string) => env.COOP_ROOMS.get(env.COOP_ROOMS.idFromName(id));
const inRoom = runInDurableObject as unknown as (stub: unknown, cb: (room: any) => void | Promise<void>) => Promise<void>;
async function status(id: string): Promise<any> {
    return await (await coopRoom(id).fetch("https://coop/status")).json();
}

const lease = (p: TestPlayer, friend: TestPlayer, body: Record<string, unknown> = {}) =>
    api("POST", `${V}/spectate/${friend.id}/room`, { token: p.token, body });
async function watchSocket(p: TestPlayer, friend: TestPlayer, room: string, key: string): Promise<{ status: number; game: Game | null }> {
    const res = await SELF.fetch(`http://cosmic.test${V}/spectate/${friend.id}/room/socket?room=${room}&key=${key}`, {
        headers: { upgrade: "websocket", authorization: `Bearer ${p.token}`, "cf-connecting-ip": freshIp() },
    });
    return { status: res.status, game: res.status === 101 ? new Game(res.webSocket!) : null };
}
const friendsOf = async (p: TestPlayer) => (await api("GET", `${V}/friends`, { token: p.token })).body.data.friends as any[];

// ------------------------------------------------------------------ a coop room playing

interface CoopCast {
    nova: TestPlayer;
    lyra: TestPlayer;
    orion: TestPlayer;
    room: string;
    a: Game;
    b: Game;
    delay: number;
}

/** Nova hosts a coop room with Lyra, started; Orion is Nova's friend (not Lyra's), all three online. */
async function coopCast(): Promise<CoopCast> {
    const nova = await registerPlayer("Nova");
    const lyra = await registerPlayer("Lyra");
    const orion = await registerPlayer("Orion");
    await befriend(nova, lyra);
    await befriend(nova, orion);
    for (const p of [nova, lyra, orion]) await online(p);
    const r = await api("POST", `${V}/coop/rooms`, { token: nova.token, body: { level: { source: "campaign", id: "test_01", hash: LEVEL_HASH, title: "Un titre du jeu de l'hôte" } } });
    expect(r.status).toBe(201);
    const room = r.body.data.room.id as string;
    await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
    const sock = async (p: TestPlayer) => {
        const res = await SELF.fetch(`http://cosmic.test${V}/coop/rooms/${room}/socket`, {
            headers: { upgrade: "websocket", authorization: `Bearer ${p.token}`, "cf-connecting-ip": freshIp() },
        });
        expect(res.status).toBe(101);
        return new Game(res.webSocket!);
    };
    const a = await sock(nova);
    a.send(hello());
    await until(() => a.seat() === 0);
    const b = await sock(lyra);
    b.send(hello());
    await until(() => b.seat() === 1);
    b.send(ready());
    a.send(ping());
    b.send(ping());
    await sleep(20);
    a.send(start(2));
    await until(() => a.of(Msg.Go).length === 1 && b.of(Msg.Go).length === 1);
    return { nova, lyra, orion, room, a, b, delay: a.delay() };
}

describe("watching a friend's coop room", () => {
    it("the friends list says it, a watch key, a socket that receives the game and never plays", async () => {
        const { nova, lyra, orion, room, a, b, delay } = await coopCast();
        // SOCIAL › Amis: « en coopération », the level's title as the server knows it (never the host's).
        const entry = (await friendsOf(orion)).find((f) => f.player.id === nova.id);
        expect(entry.playing).toBeUndefined();
        expect(entry.room).toEqual({ kind: "coop", level_title: "Niveau test", level_source: "campaign" });
        // The key: the room the SERVER found, the players by seat, the friend's seat.
        const l = await lease(orion, nova);
        expect(l.status, JSON.stringify(l.body)).toBe(200);
        const d = l.body.data;
        expect(d).toMatchObject({ live: true, kind: "coop", room, friend_seat: 0, players: 2, level: { source: "campaign", id: "test_01", hash: LEVEL_HASH, title: "Niveau test" } });
        expect(d.key).toMatch(/^[0-9a-f-]{36}$/);
        expect(d.seats).toEqual([
            { seat: 0, name: "Nova", friend: true, playing: true },
            { seat: 1, name: "Lyra", friend: false, playing: true },
        ]);
        expect(JSON.stringify(d)).not.toContain(nova.id); // no account id leaves the server
        expect(JSON.stringify(d)).not.toContain(lyra.id);
        // Some steps played before the spectator comes: it gets them as history.
        a.send(input(delay, [RIGHT, RIGHT, RIGHT]));
        b.send(input(delay, [emptyFrame(), emptyFrame(), emptyFrame()]));
        await until(() => a.frames(2).length === delay + 3);
        const w = await watchSocket(orion, nova, room, d.key);
        expect(w.status).toBe(101);
        const o = w.game!;
        o.send(hello());
        await until(() => o.frames(2).length === delay + 3);
        expect(o.seat()).toBe(WATCHER_SEAT);
        expect(o.of(Msg.Welcome)[0]!.length).toBe(3); // no chat feature
        expect(o.of(Msg.Go)).toHaveLength(1);
        expect(o.frames(2)).toEqual(a.frames(2));
        // It only receives: an input, a start, a ready, a catch-up, a result change nothing and take no seat.
        o.send(input(delay + 3, [RIGHT, RIGHT]));
        o.send(start(3));
        o.send(ready());
        o.send(catchupDone(1));
        o.send(result(delay + 3));
        o.send(ping());
        await until(() => o.of(Msg.Pong).length === 1);
        const st = await status(room);
        expect(st.seats).toHaveLength(2);
        expect(st.seats.map((s: any) => s.player_id)).toEqual([nova.id, lyra.id]);
        const row = await env.DB.prepare("SELECT ticks, players FROM coop_sessions WHERE room_id = ?1").bind(room).first<{ ticks: number | null; players: string }>();
        expect(row?.ticks).toBeNull(); // the spectator's RESULT noted nothing
        expect(JSON.parse(row!.players)).toEqual([nova.id, lyra.id]);
        // The game goes on: the spectator gets every step, the same as the players.
        a.send(input(delay + 3, [RIGHT, RIGHT]));
        b.send(input(delay + 3, [emptyFrame(), emptyFrame()]));
        await until(() => o.frames(2).length === delay + 5);
        expect(o.frames(2)).toEqual(b.frames(2));
        expect(o.frames(2)[delay + 3]![0]).toEqual(RIGHT);
        expect(o.closed).toBe(false);
        // The players learn nothing: no message of a kind they did not get before, nothing in the room's status.
        expect(new Set(a.got.map((m) => m[0]))).toEqual(new Set([Msg.Welcome, Msg.Lobby, Msg.Go, Msg.Frames, Msg.Pong]));
        expect(Object.keys(st).sort()).toEqual(["exists", "host", "invited", "level", "next", "raid", "seats", "started", "test", "visibility"]); // 2.121: visibility (coopRooms.ts)
        expect(o.of(Msg.Lobby)).toHaveLength(0); // never the accounts of the seats
        // Renewed: the same key while Nova plays there.
        const again = await lease(orion, nova, { room, key: d.key });
        expect(again.body.data.key).toBe(d.key);
        // Nothing of it is written for Nova: no notification, no audit line.
        expect((await api("GET", `${V}/notifications`, { token: nova.token })).body.data.notifications).toHaveLength(0);
        const audit = await env.DB.prepare("SELECT action FROM audit_log WHERE player_id = ?1").bind(nova.id).all<{ action: string }>();
        expect(audit.results.map((x) => x.action).filter((x) => x.includes("spectat") || x.includes("watch"))).toEqual([]);
        // The room empties: the spectator is told the end.
        a.ws.close();
        b.ws.close();
        await until(() => o.closed);
        expect(o.of(Msg.End).at(-1)?.[1]).toBe(EndReason.Finished);
        expect((await lease(orion, nova)).body.data).toEqual({ live: false });
    });

    it("refused as the solo run: a stranger, the setting off, a hidden presence, a block either way; a player of the room who blocked", async () => {
        const { nova, lyra, orion, room } = await coopCast();
        const vega = await registerPlayer("Vega");
        // A stranger: the same 403 as a solo run, no room, no key.
        const s = await lease(vega, nova);
        expect(s.status).toBe(403);
        expect(s.body.error.code).toBe("SPECTATE_FORBIDDEN");
        expect((await friendsOf(vega)).length).toBe(0);
        // A room id from the game alone opens nothing (no key of the room, or not a room of that friend).
        const k = (await lease(orion, nova)).body.data.key as string;
        expect((await watchSocket(vega, nova, room, k)).status).toBe(403);
        expect((await watchSocket(orion, nova, room, crypto.randomUUID())).status).toBe(404);
        expect((await watchSocket(orion, lyra, room, k)).status).toBe(403); // Orion is not Lyra's friend
        // The setting off: refused, and the socket already open ends at once.
        const w = await watchSocket(orion, nova, room, k);
        expect(w.status).toBe(101);
        w.game!.send(hello());
        await until(() => w.game!.of(Msg.Go).length === 1);
        expect((await api("PATCH", `${V}/players/me`, { token: nova.token, body: { spectate_allowed: false } })).status).toBe(200);
        await until(() => w.game!.closed);
        expect((await lease(orion, nova)).status).toBe(403);
        expect((await friendsOf(orion)).find((f) => f.player.id === nova.id).room).toBeUndefined();
        await api("PATCH", `${V}/players/me`, { token: nova.token, body: { spectate_allowed: true } });
        expect((await lease(orion, nova)).status).toBe(200);
        // A hidden presence: the same.
        await api("PATCH", `${V}/players/me`, { token: nova.token, body: { presence_visible: false } });
        expect((await lease(orion, nova)).status).toBe(403);
        await api("PATCH", `${V}/players/me`, { token: nova.token, body: { presence_visible: true } });
        // A block either way.
        expect((await api("POST", `${V}/social/blocks`, { token: nova.token, body: { player_id: orion.id } })).status).toBe(201);
        expect((await lease(orion, nova)).status).toBe(403);
        await api("DELETE", `${V}/social/blocks/${orion.id}`, { token: nova.token });
        await befriend(nova, orion);
        expect((await lease(orion, nova)).status).toBe(200);
        expect((await api("POST", `${V}/social/blocks`, { token: orion.token, body: { player_id: nova.id } })).status).toBe(201);
        expect((await lease(orion, nova)).status).toBe(403);
        await api("DELETE", `${V}/social/blocks/${nova.id}`, { token: orion.token });
        await befriend(nova, orion);
        // A player of the room and the spectator blocked one another: refused too (the same answer), the key dropped.
        const ok = await lease(orion, nova);
        expect(ok.status).toBe(200);
        expect((await api("POST", `${V}/social/blocks`, { token: lyra.token, body: { player_id: orion.id } })).status).toBe(201);
        const blocked = await lease(orion, nova, { room, key: ok.body.data.key });
        expect(blocked.status).toBe(403);
        expect((await watchSocket(orion, nova, room, ok.body.data.key)).status).toBe(404);
        await api("DELETE", `${V}/social/blocks/${orion.id}`, { token: lyra.token });
        // A player of the room who does not let their own friends watch them: « Joueur 2 » for the spectator.
        await api("PATCH", `${V}/players/me`, { token: lyra.token, body: { spectate_allowed: false } });
        const anon = await lease(orion, nova);
        expect(anon.body.data.seats[1]).toEqual({ seat: 1, name: null, friend: false, playing: true });
        expect(JSON.stringify(anon.body.data)).not.toContain("Lyra");
    });

    it("a room not started, or a game of other rules, is not watched", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        const orion = await registerPlayer("Orion");
        await befriend(nova, lyra);
        await befriend(nova, orion);
        await online(nova);
        const r = await api("POST", `${V}/coop/rooms`, { token: nova.token, body: { level: { source: "campaign", id: "test_01", hash: LEVEL_HASH, title: "x" } } });
        const room = r.body.data.room.id as string;
        const res = await SELF.fetch(`http://cosmic.test${V}/coop/rooms/${room}/socket`, {
            headers: { upgrade: "websocket", authorization: `Bearer ${nova.token}`, "cf-connecting-ip": freshIp() },
        });
        const a = new Game(res.webSocket!);
        a.send(hello());
        await until(() => a.seat() === 0);
        // The lobby: nothing to watch (no session row yet, the room not started).
        expect((await lease(orion, nova)).body.data).toEqual({ live: false });
        expect((await friendsOf(orion)).find((f) => f.player.id === nova.id).room).toBeUndefined();
        // Started with Lyra: a spectator's game of other rules of cooperation is refused (it would not replay it the same).
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        const res2 = await SELF.fetch(`http://cosmic.test${V}/coop/rooms/${room}/socket`, {
            headers: { upgrade: "websocket", authorization: `Bearer ${lyra.token}`, "cf-connecting-ip": freshIp() },
        });
        const b = new Game(res2.webSocket!);
        b.send(hello());
        await until(() => b.seat() === 1);
        b.send(ready());
        await sleep(20);
        a.send(start(2));
        await until(() => a.of(Msg.Go).length === 1);
        const k = (await lease(orion, nova)).body.data.key as string;
        const w = await watchSocket(orion, nova, room, k);
        w.game!.send(hello(COOP_SIMULATION_VERSION - 1));
        await until(() => w.game!.closed);
        expect(w.game!.of(Msg.End)[0]![1]).toBe(EndReason.Rules);
        expect(w.game!.of(Msg.Go)).toHaveLength(0);
    });
});

// ------------------------------------------------------------------ a raid instance playing

async function raidCast() {
    const chief = await registerPlayer("AubeChef");
    const r = await api("POST", `${V}/clans`, { token: chief.token, body: { name: "Clan AUBE", tag: "AUBE", motto: "Ensemble.", emblem: EMBLEM, join_policy: "open" } });
    expect(r.status, JSON.stringify(r.body)).toBe(201);
    const clan = r.body.data.clan.id as string;
    const mate = await registerPlayer("AubeMem");
    expect((await api("POST", `${V}/clans/${clan}/join`, { token: mate.token, body: {} })).status).toBe(200);
    const orion = await registerPlayer("Orion"); // the chief's friend, in no clan, never registered
    await befriend(chief, orion);
    await online(chief);
    await online(orion);
    const now = new Date().toISOString();
    const ev = crypto.randomUUID();
    await env.DB.prepare(
        `INSERT INTO raid_events (id, kind, raid, format, clan_id, starts_at, lock_minutes, lock_at, ends_at, registration_open, capacity, clan_capacity, difficulty, rewards_text, published_at, created_at, updated_at)
         VALUES (?1, 'world', 'asterion', 'standard', NULL, ?2, 30, ?3, ?4, 1, 0, 50, 3, '', ?5, ?5, ?5)`,
    )
        .bind(ev, iso(-10), iso(-40), iso(50), now)
        .run();
    await env.DB.prepare("INSERT INTO raid_clan_entries (event_id, clan_id, registered_by, leader_id, instructions, created_at, updated_at) VALUES (?1, ?2, ?3, ?3, '', ?4, ?4)")
        .bind(ev, clan, chief.id, now)
        .run();
    let k = 0;
    for (const p of [chief, mate])
        await env.DB.prepare("INSERT INTO raid_registrations (event_id, player_id, clan_id, created_at) VALUES (?1, ?2, ?3, ?4)")
            .bind(ev, p.id, clan, new Date(Date.now() - 60000 + ++k * 10).toISOString())
            .run();
    await raidGroups(ev, clan, { bras_droit: [chief, mate] });
    const j = await api("POST", `${V}/raids/events/${ev}/instance`, { token: chief.token, body: {} });
    expect(j.status, JSON.stringify(j.body)).toBe(200);
    const inst = j.body.data.instance.id as string;
    const res = await SELF.fetch(`http://cosmic.test${V}/raids/instances/${inst}/socket`, {
        headers: { upgrade: "websocket", authorization: `Bearer ${chief.token}`, "cf-connecting-ip": freshIp() },
    });
    expect(res.status).toBe(101);
    const g = new Game(res.webSocket!);
    g.send(hello());
    await until(() => g.seat() === 0);
    g.send(start(8));
    await until(() => g.of(Msg.Go).length === 1);
    await until(async () => (await env.DB.prepare("SELECT active FROM raid_instance_members WHERE instance_id = ?1 AND player_id = ?2").bind(inst, chief.id).first<{ active: number }>())?.active === 1);
    return { chief, mate, orion, inst, g, ev };
}

describe("watching a friend's raid", () => {
    it("Asterion: found by the server, a key, a socket that only watches and counts apart", { timeout: 30000 }, async () => {
        const { chief, mate, orion, inst, g } = await raidCast();
        // SOCIAL › Amis: « en raid », its branch, group and zone (the game names them).
        const entry = (await friendsOf(orion)).find((f) => f.player.id === chief.id);
        expect(entry.room).toMatchObject({ kind: "raid", part: "bras_droit", branch_name: "BRAS DROIT", group: 3, event: "world" });
        expect(entry.room.zone).toBeGreaterThan(0);
        expect(entry.room.zone_name).not.toBe("");
        const l = await lease(orion, chief);
        expect(l.status, JSON.stringify(l.body)).toBe(200);
        expect(l.body.data).toMatchObject({ live: true, kind: "raid", room: inst, friend_seat: 0, players: 8, raid: { part: "bras_droit", branch_name: "BRAS DROIT", group: 3, start_zone: 0, event: "world" } });
        expect(l.body.data.level.id).toMatch(/^raid:/);
        expect(l.body.data.seats).toEqual([{ seat: 0, name: "AubeChef", friend: true, playing: true }]);
        const delay = g.delay();
        g.send(input(delay, [RIGHT, RIGHT, RIGHT, RIGHT]));
        await until(() => g.frames(8).length === delay + 4);
        const w = await watchSocket(orion, chief, inst, l.body.data.key);
        expect(w.status).toBe(101);
        const o = w.game!;
        o.send(hello());
        await until(() => o.frames(8).length === delay + 4);
        expect(o.seat()).toBe(WATCHER_SEAT);
        expect(o.of(Msg.Welcome)[0]!.length).toBe(3); // not the raid's chat
        expect(o.of(Msg.RaidState).length).toBeGreaterThan(0);
        expect(o.frames(8)).toEqual(g.frames(8));
        // Never a seat: its inputs and its start change nothing; the instance's members stay its players.
        o.send(input(delay + 4, [RIGHT]));
        o.send(start(8));
        o.send(catchupDone(delay));
        await sleep(30);
        const st = await status(inst);
        expect(st.seats.filter((s: any) => !s.vacant).map((s: any) => s.player_id)).toEqual([chief.id]);
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM raid_instance_members WHERE player_id = ?1").bind(orion.id).first<{ n: number }>())!.n).toBe(0);
        // Apart from the raid's own spectators (their 64) and from the seats: a clan mate still takes a place.
        await inRoom(coopRoom(inst), (room) => {
            expect(room.watchers.size).toBe(0);
            expect(room.friendLeases.size).toBe(1);
        });
        const res = await SELF.fetch(`http://cosmic.test${V}/raids/instances/${inst}/socket`, {
            headers: { upgrade: "websocket", authorization: `Bearer ${mate.token}`, "cf-connecting-ip": freshIp() },
        });
        const m = new Game(res.webSocket!);
        m.send(hello());
        await until(() => m.seat() === 1);
        // The steps go on for the spectator.
        g.send(input(delay + 4, [RIGHT, RIGHT]));
        await until(() => o.frames(8).length >= delay + 6);
        expect(o.frames(8)[delay + 4]![0]).toEqual(RIGHT);
        // A key not renewed in time ends its socket (the friendship may have ended meanwhile): at the next step.
        expect(FRIEND_LEASE_MS).toBe(15_000);
        await inRoom(coopRoom(inst), (room) => {
            for (const lease of room.friendLeases.values()) lease.until = Date.now() - 1;
            room.friendChecked = 0;
        });
        g.send(input(delay + 6, [RIGHT]));
        await until(() => o.closed);
        expect(o.of(Msg.End).at(-1)?.[1]).toBe(EndReason.Finished);
        m.ws.close();
        g.ws.close();
    });

    it("a room full of friends' spectators refuses one more, never a player", { timeout: 30000 }, async () => {
        const { chief, mate, orion, inst, g } = await raidCast();
        await inRoom(coopRoom(inst), (room) => {
            for (let i = 0; i < MAX_FRIEND_WATCHERS; ++i) room.friendLeases.set(crypto.randomUUID(), { friend: chief.id, until: Date.now() + 60000, ws: null, welcomed: false });
        });
        const full = await lease(orion, chief);
        expect(full.status).toBe(409);
        expect(full.body.error.code).toBe("SPECTATE_ROOM_FULL");
        const res = await SELF.fetch(`http://cosmic.test${V}/raids/instances/${inst}/socket`, {
            headers: { upgrade: "websocket", authorization: `Bearer ${mate.token}`, "cf-connecting-ip": freshIp() },
        });
        const m = new Game(res.webSocket!);
        m.send(hello());
        await until(() => m.seat() === 1);
        m.ws.close();
        g.ws.close();
    });
});
