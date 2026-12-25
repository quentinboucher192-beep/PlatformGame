// Cooperation (2.62, docs/COOP.md): the rooms (host, invited friends only), the relay over
// WebSockets (it orders the inputs, gives everyone the same team frames, decides the standby
// frames of an absent player alone, takes a game back after it caught up), what it refuses
// (bad bits, the Standby flag, unknown messages), and the session it notes for the ranking.

import { env, runDurableObjectAlarm, SELF } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { ACTION_MASK, CAPS_HOLD, CAPS_LOBBY, COUNTDOWN_MS, EndReason, FEATURE_COMPANION, FEATURE_EVENT_COMPANION, FEATURE_LOBBY, companionValid, FEATURE_RESUME, FLAG_STANDBY, Msg, RESUME_IN_PLAY, canonical, emptyFrame, readFrames, writeFrames, type Frame } from "../src/coop";
import { COOP_SIMULATION_VERSION } from "../src/coopRace";
import { EXIT, LEVEL_HASH, SPAWN, api, freshIp, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { LH, PNG, octet, publish, zip } from "./publish";

beforeEach(seedAll);

const V = "/api/v1";

async function befriend(a: TestPlayer, b: TestPlayer): Promise<void> {
    expect((await api("POST", `${V}/friends/request`, { token: a.token, body: { player_id: b.id } })).status).toBe(201);
    expect((await api("POST", `${V}/friends/accept`, { token: b.token, body: { player_id: a.id } })).status).toBe(200);
}

// ------------------------------------------------------------------ bytes

class Bytes {
    b: number[] = [];
    u8(v: number) {
        this.b.push(v & 255);
        return this;
    }
    u16(v: number) {
        return this.u8(v).u8(v >>> 8);
    }
    u32(v: number) {
        for (let i = 0; i < 4; ++i) this.u8(v >>> (8 * i));
        return this;
    }
    str(s: string) {
        const e = new TextEncoder().encode(s);
        this.u8(e.length);
        for (const x of e) this.u8(x);
        return this;
    }
    done() {
        return Uint8Array.from(this.b);
    }
}

const hello = () => new Bytes().u8(Msg.Hello).u8(1).u8(255).str("Test").done();
/** 2.80: a game that says its rules of cooperation (after its account, empty here). */
const helloRules = (rules: number) => new Bytes().u8(Msg.Hello).u8(1).u8(255).str("Test").str("").u8(rules).done();
const ping = (rtt: number) => new Bytes().u8(Msg.Ping).u32(1234).u16(rtt).done();
const ready = () => new Bytes().u8(Msg.Ready).u8(1).done();
const start = () => new Bytes().u8(Msg.Start).u8(2).done();
function input(first: number, frames: Frame[]): Uint8Array {
    const head = new Bytes().u8(Msg.Input).u32(first).u8(frames.length).done();
    // writeFrames writes into the server's own writer: rebuild it here with the same rules.
    const body: number[] = [];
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
        body.push(m);
        const u32 = (v: number) => {
            for (let i = 0; i < 4; ++i) body.push((v >>> (8 * i)) & 255);
        };
        if (m & 1) u32(f.held);
        if (m & 2) u32(f.pressed);
        if (m & 4) u32(f.released);
        if (m & 8) body.push(f.mx & 255);
        if (m & 16) body.push(f.my & 255);
        if (m & 32) body.push(f.flags);
        if (m & 64) body.push(f.choice);
        prev = f;
    }
    return Uint8Array.from([...head, ...body]);
}

/** A game's socket: what it received, by type. */
class Game {
    got: Uint8Array[] = [];
    closed = false;
    constructor(public ws: WebSocket) {
        ws.accept();
        ws.binaryType = "arraybuffer";
        ws.addEventListener("message", (ev) => {
            this.got.push(new Uint8Array(ev.data as ArrayBuffer));
        });
        ws.addEventListener("close", () => {
            this.closed = true;
        });
    }
    send(b: Uint8Array) {
        this.ws.send(b);
    }
    of(type: number) {
        return this.got.filter((m) => m[0] === type);
    }
    /** Every team frame received, step by step (players frames each). */
    frames(players: number): Frame[][] {
        const out: Frame[][] = [];
        for (const m of this.of(Msg.Frames)) {
            const v = new DataView(m.buffer, m.byteOffset, m.byteLength);
            const first = v.getUint32(1, true);
            const n = v.getUint16(5, true);
            const r = { b: m, at: 7, ok: true } as any;
            // the reader of the server module needs its class: reuse readFrames through a shim
            const seats: Frame[][] = [];
            const reader = new (class {
                at = 7;
                ok = true;
                b = m;
                need(k: number) {
                    if (!this.ok || this.at + k > this.b.length) this.ok = false;
                    return this.ok;
                }
                u8() {
                    return this.need(1) ? this.b[this.at++]! : 0;
                }
                u32() {
                    return (this.u8() | (this.u8() << 8) | (this.u8() << 16) | (this.u8() << 24)) >>> 0;
                }
                i8() {
                    const x = this.u8();
                    return x > 127 ? x - 256 : x;
                }
            })();
            void r;
            for (let s = 0; s < players; ++s) seats.push(readFrames(reader as any, n)!);
            for (let i = 0; i < n; ++i) out[first + i] = seats.map((f) => f[i]!);
        }
        return out;
    }
}

const settle = () => new Promise((r) => setTimeout(r, 20));

async function connect(p: TestPlayer, room: string): Promise<Game> {
    const res = await SELF.fetch(`http://cosmic.test${V}/coop/rooms/${room}/socket`, {
        headers: { upgrade: "websocket", authorization: `Bearer ${p.token}`, "cf-connecting-ip": freshIp() },
    });
    expect(res.status).toBe(101);
    return new Game(res.webSocket!);
}

async function roomOf(host: TestPlayer): Promise<string> {
    const r = await api("POST", `${V}/coop/rooms`, { token: host.token, body: { level: { source: "campaign", id: "test_01", hash: LEVEL_HASH, title: "Niveau test" } } });
    expect(r.status).toBe(201);
    return r.body.data.room.id as string;
}

const RIGHT: Frame = { ...emptyFrame(), held: 2, mx: 127 };

describe("coop: frames on the wire", () => {
    it("are compact and read back exactly; bad bits and flags are refused", () => {
        const frames: Frame[] = [RIGHT, RIGHT, { ...RIGHT, pressed: 16, held: 18 }, RIGHT, emptyFrame()];
        const o = { bytes: [] as number[], u8(v: number) { this.bytes.push(v & 255); }, u32(v: number) { for (let i = 0; i < 4; ++i) this.u8(v >>> (8 * i)); } };
        writeFrames(o as any, frames);
        // A repeated step costs one byte.
        expect(o.bytes.length).toBeLessThan(frames.length * 6);
        const reader = { b: Uint8Array.from(o.bytes), at: 0, ok: true, need(k: number) { if (!this.ok || this.at + k > this.b.length) this.ok = false; return this.ok; }, u8() { return this.need(1) ? this.b[this.at++]! : 0; }, u32() { return (this.u8() | (this.u8() << 8) | (this.u8() << 16) | (this.u8() << 24)) >>> 0; }, i8() { const x = this.u8(); return x > 127 ? x - 256 : x; } };
        expect(readFrames(reader as any, frames.length)).toEqual(frames);
        const bad = { ...reader, b: Uint8Array.from([1, 0, 0, 0, 0x80]), at: 0, ok: true };
        expect(readFrames(bad as any, 1)).toBeNull(); // an action bit beyond the recorded ones
        expect(ACTION_MASK).toBe((1 << 21) - 1);
        expect(canonical([RIGHT]).length).toBe(16);
    });
});

describe("coop: rooms", () => {
    it("only the host invites, only an accepted friend, who gets a notification", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        const intrus = await registerPlayer("Intrus");
        await befriend(nova, lyra);
        const room = await roomOf(nova);
        expect((await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: intrus.id } })).status).toBe(403);
        expect((await api("POST", `${V}/coop/rooms/${room}/invite`, { token: lyra.token, body: { player_id: nova.id } })).status).toBe(404);
        expect((await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } })).status).toBe(200);
        const inv = await api("GET", `${V}/coop/invitations`, { token: lyra.token });
        expect(inv.body.data.invitations).toHaveLength(1);
        expect(inv.body.data.invitations[0].room).toBe(room);
        // Nobody else gets into the room.
        const res = await SELF.fetch(`http://cosmic.test${V}/coop/rooms/${room}/socket`, {
            headers: { upgrade: "websocket", authorization: `Bearer ${intrus.token}`, "cf-connecting-ip": freshIp() },
        });
        expect(res.status).toBe(404);
    });
});

describe("coop: the relay", () => {
    it("orders the inputs, gives everyone the same frames, takes an absent player back", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        await befriend(nova, lyra);
        const room = await roomOf(nova);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        const a = await connect(nova, room);
        const b = await connect(lyra, room);
        a.send(hello());
        await settle();
        b.send(hello());
        await settle();
        expect(a.of(Msg.Welcome)[0]![1]).toBe(0); // the host has the first seat
        expect(b.of(Msg.Welcome).at(-1)![1]).toBe(1);
        a.send(ping(40));
        b.send(ping(60));
        b.send(ready());
        await settle();
        a.send(start());
        await settle();
        const go = a.of(Msg.Go)[0]!;
        expect(go).toBeDefined();
        const delay = go[10]!;
        expect(delay).toBeGreaterThanOrEqual(3);
        // Each game sends its inputs from the step `delay` on.
        a.send(input(delay, [RIGHT, RIGHT, RIGHT]));
        await settle();
        expect(a.frames(2).length).toBe(delay); // the empty steps only: player 2 is missing
        b.send(input(delay, [emptyFrame(), emptyFrame()]));
        await settle();
        const fa = a.frames(2);
        const fb = b.frames(2);
        expect(fa).toEqual(fb);
        expect(fa.length).toBe(delay + 2);
        expect(fa[delay]![0]).toEqual(RIGHT);
        // A frame with the Standby flag from a game: refused (the socket is closed).
        b.send(input(delay + 2, [{ ...emptyFrame(), flags: FLAG_STANDBY }]));
        await settle();
        expect(b.closed).toBe(true);
        // Player 2 is absent: its frames are standby frames, decided by the relay alone.
        a.send(input(delay + 3, [RIGHT, RIGHT]));
        await settle();
        const after = a.frames(2);
        expect(after.length).toBeGreaterThan(delay + 3);
        expect(after[delay + 3]![1]!.flags).toBe(FLAG_STANDBY);
        // It comes back: the whole history, then a step of return for everyone.
        const c = await connect(lyra, room);
        c.send(hello());
        await settle();
        expect(c.of(Msg.Go)).toHaveLength(1);
        expect(c.frames(2)).toEqual(a.frames(2));
        c.send(new Bytes().u8(Msg.CatchupDone).u32(after.length - 1).done());
        await settle();
        const rejoin = a.of(Msg.Rejoin)[0]!;
        expect(rejoin[1]).toBe(1);
        const at = new DataView(rejoin.buffer, rejoin.byteOffset).getUint32(2, true);
        expect(at).toBeGreaterThan(after.length);
        // The session is noted for the ranking: the accounts by seat.
        const row = await env.DB.prepare("SELECT players, size FROM coop_sessions").first<{ players: string; size: number }>();
        expect(row?.size).toBe(2);
        expect(JSON.parse(row!.players)).toEqual([nova.id, lyra.id]);
    });
});

// ------------------------------------------------------------------ 2.131: « Rejouer » (AGAIN)

const result = (ticks: number) => new Bytes().u8(Msg.Result).u32(ticks).done();
const again = (on: number) => new Bytes().u8(Msg.Again).u8(on).done();
/** GO's attempt id (u8 type, u64 seed, u8 players, u8 delay, then three strings: level, hash, attempt). */
function attemptOf(go: Uint8Array): string {
    let at = 11;
    for (let k = 0; k < 2; ++k) at += 1 + go[at]!;
    return new TextDecoder().decode(go.subarray(at + 1, at + 1 + go[at]!));
}
/** The last AGAIN a game received: [players, asked bits, gone bits]. */
const againState = (g: Game) => Array.from(g.of(Msg.Again).at(-1)?.subarray(1) ?? []);

/** Two players of a room, their game started (both ready), the first steps played. */
async function startedPair() {
    const nova = await registerPlayer("Nova");
    const lyra = await registerPlayer("Lyra");
    await befriend(nova, lyra);
    const room = await roomOf(nova);
    await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
    const a = await connect(nova, room);
    const b = await connect(lyra, room);
    a.send(hello());
    await settle();
    b.send(hello());
    await settle();
    b.send(ready());
    await settle();
    a.send(start());
    await settle();
    const go = a.of(Msg.Go)[0]!;
    const delay = go[10]!;
    a.send(input(delay, [RIGHT, RIGHT]));
    b.send(input(delay, [emptyFrame(), emptyFrame()]));
    await settle();
    return { nova, lyra, room, a, b, delay, ticks: delay + 2 };
}

describe("coop: « Rejouer » — the same level again for the same team, in the same room (2.131)", () => {
    it("a team room says it can (WELCOME); every player asking after the end starts a new attempt: no lobby, a new session", async () => {
        const { nova, lyra, room, a, b, ticks } = await startedPair();
        expect(a.of(Msg.Welcome)[0]![3]! & 2).toBe(2); // FEATURE_AGAIN
        const first = attemptOf(a.of(Msg.Go)[0]!);
        // Before its game reported the end (RESULT), a « Rejouer » is not believed: nothing changes, the socket stays.
        b.send(again(1));
        await settle();
        expect(b.closed).toBe(false);
        expect(a.of(Msg.Again)).toHaveLength(0);
        a.send(result(ticks));
        b.send(result(ticks));
        await settle();
        expect(againState(a)).toEqual([2, 0, 0]);
        // Nova asks: both games see who waits; Lyra cancels nothing yet, asks too: the room starts the same level again.
        a.send(again(1));
        await settle();
        expect(againState(b)).toEqual([2, 1, 0]);
        expect(a.of(Msg.Go)).toHaveLength(1);
        b.send(again(1));
        await settle();
        expect(a.of(Msg.Go)).toHaveLength(2);
        expect(b.of(Msg.Go)).toHaveLength(2);
        const go2 = a.of(Msg.Go)[1]!;
        expect(go2[9]).toBe(2); // the same seats
        expect(attemptOf(go2)).not.toBe(first);
        expect(attemptOf(b.of(Msg.Go)[1]!)).toBe(attemptOf(go2));
        // Its steps from the first: the empty ones, then the inputs of the new attempt only.
        const delay2 = go2[10]!;
        const at = a.got.indexOf(go2);
        const fresh = a.got.slice(at).filter((m) => m[0] === Msg.Frames);
        expect(new DataView(fresh[0]!.buffer, fresh[0]!.byteOffset).getUint32(1, true)).toBe(0);
        a.send(input(delay2, [emptyFrame()]));
        b.send(input(delay2, [RIGHT]));
        await settle();
        const since = Object.assign(Object.create(Game.prototype) as Game, { got: a.got.slice(at) });
        const frames = since.frames(2);
        expect(frames.length).toBe(delay2 + 1);
        expect(frames[delay2]![1]).toEqual(RIGHT);
        // Each attempt its own session (the same accounts): the first one's result written, the new one waiting for its own.
        const rows = await env.DB.prepare("SELECT attempt_id, players, ticks FROM coop_sessions WHERE room_id = ?1 ORDER BY created_at, rowid").bind(room).all<{ attempt_id: string; players: string; ticks: number | null }>();
        expect(rows.results.map((r) => r.attempt_id)).toEqual([first, attemptOf(go2)]);
        expect(rows.results.every((r) => JSON.parse(r.players).join() === [nova.id, lyra.id].join())).toBe(true);
        expect(rows.results[0]!.ticks).toBe(ticks);
        expect(rows.results[1]!.ticks).toBeNull();
        // The new attempt's end: its own result, and « Rejouer » again from there.
        b.send(result(delay2 + 1));
        await settle();
        const row = await env.DB.prepare("SELECT ticks FROM coop_sessions WHERE attempt_id = ?1").bind(attemptOf(go2)).first<{ ticks: number }>();
        expect(row?.ticks).toBe(delay2 + 1);
    });

    it("a toggle: cancelled, it waits no more; a player who leaves is shown gone to the others and the team cannot start", async () => {
        const { a, b, ticks } = await startedPair();
        a.send(result(ticks));
        b.send(result(ticks));
        await settle();
        a.send(again(1));
        await settle();
        a.send(again(0)); // cancelled
        await settle();
        expect(againState(b)).toEqual([2, 0, 0]);
        b.send(again(1));
        await settle();
        expect(a.of(Msg.Go)).toHaveLength(1); // Nova cancelled: no new attempt
        a.send(again(1));
        await settle();
        expect(a.of(Msg.Go)).toHaveLength(2); // both asking: started
        // The new attempt ends; Lyra asks, then leaves the room (« Quitter le salon »): Nova sees her gone, no start.
        const delay2 = a.of(Msg.Go)[1]![10]!;
        a.send(input(delay2, [emptyFrame()]));
        b.send(input(delay2, [emptyFrame()]));
        await settle();
        a.send(result(delay2 + 1));
        b.send(result(delay2 + 1));
        await settle();
        b.send(again(1));
        await settle();
        expect(againState(a)).toEqual([2, 2, 0]);
        b.send(new Bytes().u8(Msg.Leave).done());
        await settle();
        expect(againState(a)).toEqual([2, 0, 2]); // her request gone with her
        a.send(again(1));
        await settle();
        expect(a.of(Msg.Go)).toHaveLength(2);
        expect(a.closed).toBe(false);
    });

    it("never trusted: in the lobby or malformed, AGAIN closes the socket", async () => {
        const { b, ticks } = await startedPair();
        b.send(result(ticks));
        await settle();
        b.send(new Bytes().u8(Msg.Again).u8(2).done()); // neither on nor off
        await settle();
        expect(b.closed).toBe(true);
        const vega = await registerPlayer("Vega");
        const c = await connect(vega, await roomOf(vega));
        c.send(hello());
        await settle();
        c.send(again(1)); // its game has not started
        await settle();
        expect(c.closed).toBe(true);
    });
});

describe("coop: one version of the rules of cooperation per room (2.80)", () => {
    it("the room plays its host's rules: a game of another version is refused (End « Rules »), the same one is seated", async () => {
        expect(COOP_SIMULATION_VERSION).toBe(19);
        expect(EndReason.Rules).toBe(5);
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        const vega = await registerPlayer("Vega");
        await befriend(nova, lyra);
        await befriend(nova, vega);
        const room = await roomOf(nova);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: vega.id } });
        const a = await connect(nova, room);
        a.send(helloRules(COOP_SIMULATION_VERSION));
        await settle();
        expect(a.of(Msg.Welcome)[0]![1]).toBe(0);
        // A game before 2.80 (no rules in its HELLO: 3 at most): refused, told why.
        const b = await connect(lyra, room);
        b.send(hello());
        await settle();
        expect(b.of(Msg.Welcome)).toHaveLength(0);
        expect(b.of(Msg.End)[0]![1]).toBe(EndReason.Rules);
        // A game of the same rules: seated.
        const c = await connect(vega, room);
        c.send(helloRules(COOP_SIMULATION_VERSION));
        await settle();
        expect(c.of(Msg.Welcome).at(-1)![1]).toBe(1);
    });

    it("a room of a game before 2.80 (rules 3) refuses a game of rules 4", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        await befriend(nova, lyra);
        const room = await roomOf(nova);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        const a = await connect(nova, room);
        a.send(hello());
        await settle();
        expect(a.of(Msg.Welcome)[0]![1]).toBe(0);
        const b = await connect(lyra, room);
        b.send(helloRules(4));
        await settle();
        expect(b.of(Msg.End)[0]![1]).toBe(EndReason.Rules);
    });
});

/** An EXTRÊME (one life) community level, published (version 1, fingerprint LH). */
async function publishExtreme(author: TestPlayer): Promise<string> {
    const route = Array.from({ length: 60 }, (_, i) => [SPAWN.x + ((EXIT.x + 10 - SPAWN.x) * i) / 59, SPAWN.y + ((EXIT.y + 40 - SPAWN.y) * i) / 59]);
    const start = await api("POST", `${V}/community/levels`, {
        token: author.token,
        body: { title: "Le Gouffre Final", planet: "pyralis", difficulty: 5, level_hash: LH, min_game_version: "2.16.0", race: { route, bosses: [], ambushes: [] } },
    });
    expect(start.status).toBe(201);
    const level = JSON.stringify({
        format: "cosmic.level",
        id: "mon_niveau",
        name: "Mon niveau",
        extreme: true,
        lives: 1,
        bounds: [0, 0, 6000, 1200],
        timer: { mode: "limited", limit: 600 },
        objects: [
            { id: "o1", type: "player_start", rect: [SPAWN.x - 5, SPAWN.y - 22, 10, 22] },
            { id: "o2", type: "exit", rect: [EXIT.x, EXIT.y, EXIT.w, EXIT.h] },
        ],
    });
    const data = await zip({
        "COSMIC_LEVEL/manifest.json": JSON.stringify({ format: "cosmic.package", levelId: "mon_niveau" }),
        "COSMIC_LEVEL/level.json": level,
        "COSMIC_LEVEL/metadata/thumbnail.png": PNG,
    });
    const p = await api("PUT", start.body.data.upload.package, { token: author.token, raw: data, headers: octet });
    expect(p.status).toBeLessThan(300);
    return start.body.data.id as string;
}

describe("coop: a community EXTRÊME level (2.63.5)", () => {
    it("only its published version, by its fingerprint; the lobby gives its version so a guest downloads exactly it", async () => {
        const nova = await registerPlayer("Nova");
        const levelId = await publishExtreme(nova);
        const room = (level: Record<string, unknown>) => api("POST", `${V}/coop/rooms`, { token: nova.token, body: { level } });
        // Another fingerprint than the version's: refused (another copy would not play the same run).
        expect((await room({ source: "community", id: levelId, version: 1, hash: "f".repeat(64), title: "Copie" })).status).toBe(409);
        // A version that does not exist, no version, a campaign id: refused.
        expect((await room({ source: "community", id: levelId, version: 2, hash: LH, title: "Copie" })).status).toBe(404);
        expect((await room({ source: "community", id: levelId, hash: LH, title: "Copie" })).status).toBe(400);
        expect((await room({ source: "community", id: "test_01", version: 1, hash: LH, title: "Copie" })).status).toBe(400);
        // 2.121: a community level that is not EXTRÊME plays in a team too (its Duo / Trio boards are by time).
        const plain = await publish(nova, { title: "Niveau tranquille" });
        expect((await room({ source: "community", id: plain.id, version: plain.version, hash: LH, title: "Copie" })).status).toBe(201);
        const ok = await room({ source: "community", id: levelId, version: 1, hash: LH, title: "Titre venu du jeu" });
        expect(ok.status).toBe(201);
        expect(ok.body.data.room.level.title).toBe("Le Gouffre Final"); // the server's, never the game's
        expect(ok.body.data.room.level.version).toBe(1);
        const a = await connect(nova, ok.body.data.room.id as string);
        a.send(hello());
        await settle();
        const lobby = JSON.parse(new TextDecoder().decode(a.of(Msg.Lobby).at(-1)!.subarray(1)));
        expect(lobby.source).toBe("community");
        expect(lobby.level).toBe(levelId);
        expect(lobby.version).toBe(1);
        expect(lobby.hash).toBe(LH);
        expect(lobby.size).toBeGreaterThan(0);
        // The Duo / Trio boards of this version exist (kind community), empty for now.
        const board = await api("GET", `${V}/coop/board?size=2&kind=community&level_id=${levelId}&version=1`);
        expect(board.status).toBe(200);
        expect(board.body.data.race.kind).toBe("community");
        expect(board.body.data.race.version).toBe(1);
        expect(board.body.data.ranking).toEqual([]);
    });
});

// ------------------------------------------------------------------ 2.144: a held game (docs/COOP.md « Partie suspendue »)

const caps = () => new Bytes().u8(Msg.Caps).u8(CAPS_HOLD).done();
const settleSeat = (seat: number) => new Bytes().u8(Msg.Settle).u8(seat).done();
/** HELLO of a game that kept its world: its step, the first step it sends inputs for, its attempt. */
const helloResume = (from: number, inputsFrom: number, attempt: string) =>
    new Bytes().u8(Msg.Hello).u8(1).u8(255).str("Test").str("").u8(COOP_SIMULATION_VERSION).u32(from).u32(inputsFrom).str(attempt).done();
/** The last HOLD a game received: [seat, reason, seconds left] each. */
function holdOf(g: Game): [number, number, number][] {
    const m = g.of(Msg.Hold).at(-1);
    if (!m) return [];
    const out: [number, number, number][] = [];
    for (let k = 0; k < m[1]!; ++k) out.push([m[2 + k * 4]!, m[3 + k * 4]!, m[4 + k * 4]! | (m[5 + k * 4]! << 8)]);
    return out;
}
const steps = (g: Game) => {
    const m = g.of(Msg.Frames).at(-1);
    if (!m) return 0;
    const v = new DataView(m.buffer, m.byteOffset, m.byteLength);
    return v.getUint32(1, true) + v.getUint16(5, true);
};

/** A team of `n` friends of Nova (every game says CAPS: they keep their world), started, the first steps played. */
async function heldTeam(n: 2 | 3) {
    const names = ["Nova", "Lyra", "Orion"].slice(0, n);
    const players = [] as TestPlayer[];
    for (const name of names) players.push(await registerPlayer(name));
    for (const p of players.slice(1)) await befriend(players[0]!, p);
    const room = await roomOf(players[0]!);
    for (const p of players.slice(1)) await api("POST", `${V}/coop/rooms/${room}/invite`, { token: players[0]!.token, body: { player_id: p.id } });
    const games: Game[] = [];
    for (const p of players) {
        const g = await connect(p, room);
        g.send(helloRules(COOP_SIMULATION_VERSION));
        await settle();
        expect(g.of(Msg.Welcome).at(-1)![3]! & FEATURE_RESUME).toBe(FEATURE_RESUME);
        g.send(caps());
        games.push(g);
    }
    for (const g of games.slice(1)) g.send(ready());
    await settle();
    games[0]!.send(start());
    await settle();
    const go = games[0]!.of(Msg.Go)[0]!;
    const delay = go[10]!;
    for (const g of games) g.send(input(delay, [RIGHT, RIGHT]));
    await settle();
    return { players, room, games, delay, attempt: attemptOf(go) };
}

describe("coop: a held game — the team waits 60 s for a player who left, then goes on without them (2.144)", () => {
    it("drop and return within 60 s: no step without them, then only the steps from their kept world (none to catch up)", async () => {
        const { players, room, games, delay, attempt } = await heldTeam(2);
        const [a, b] = games as [Game, Game];
        const kept = steps(b);
        expect(kept).toBe(delay + 2);
        b.ws.close();
        await settle();
        // The others are told who is missing and why, and nothing goes on without them.
        expect(holdOf(a)).toEqual([[1, 0, 60]]);
        a.send(input(delay + 2, [RIGHT, RIGHT, RIGHT]));
        await settle();
        expect(steps(a)).toBe(kept);
        // Back within 60 s with the world they kept: RESUME before GO, no frame before their step, the team in play at once.
        const c = await connect(players[1]!, room);
        c.send(helloResume(kept, delay + 2, attempt));
        await settle();
        const resume = c.of(Msg.Resume)[0]!;
        expect(new DataView(resume.buffer, resume.byteOffset).getUint32(1, true)).toBe(kept);
        expect(resume[5]).toBe(RESUME_IN_PLAY);
        expect(c.of(Msg.Go)).toHaveLength(1);
        expect(c.frames(2).filter((f) => f).length).toBe(0); // zero steps to catch up
        expect(holdOf(a)).toEqual([]);
        c.send(input(delay + 2, [RIGHT, RIGHT, RIGHT]));
        await settle();
        expect(steps(a)).toBe(delay + 5);
        expect(c.frames(2).slice(kept)).toEqual(a.frames(2).slice(kept));
        expect(c.frames(2)[kept]![1]).toEqual(RIGHT); // its own inputs, never a standby frame
    });

    it("after 60 s the seat is settled at the step the team waited at, the same for every game; no return then", async () => {
        const { players, room, games, delay, attempt } = await heldTeam(3);
        const [a, b, c] = games as [Game, Game, Game];
        const stopped = steps(b);
        b.ws.close();
        await settle();
        a.send(input(delay + 2, [RIGHT, RIGHT, RIGHT, RIGHT]));
        c.send(input(delay + 2, [RIGHT, RIGHT, RIGHT, RIGHT]));
        await settle();
        expect(steps(a)).toBe(stopped);
        expect(holdOf(c)).toEqual([[1, 0, 60]]);
        await stubPoll(room, Date.now() + 61_000);
        await settle();
        const fa = a.frames(3);
        const fc = c.frames(3);
        expect(fa.length).toBe(stopped + 4);
        expect(fc.slice(0, fa.length)).toEqual(fa);
        expect(fa[stopped - 1]![1]!.flags).toBe(0);
        for (let t = stopped; t < fa.length; ++t) expect(fa[t]![1]!.flags).toBe(FLAG_STANDBY);
        // Too late: their game is told this game can no longer be rejoined.
        const late = await connect(players[1]!, room);
        late.send(helloResume(stopped, stopped + 1, attempt));
        await settle();
        expect(late.of(Msg.End)[0]?.[1]).toBe(EndReason.Settled);
    });

    it("« Quitter » waits the same; « Continuer sans lui » settles at once for everyone; a wrong attempt is never given the history", async () => {
        const { players, room, games, delay } = await heldTeam(3);
        const [a, b, c] = games as [Game, Game, Game];
        const stopped = steps(b);
        b.send(new Bytes().u8(Msg.Leave).done());
        await settle();
        expect(holdOf(a)).toEqual([[1, 1, 60]]); // left (not a lost link)
        a.send(input(delay + 2, [RIGHT, RIGHT]));
        c.send(input(delay + 2, [RIGHT, RIGHT]));
        await settle();
        expect(steps(a)).toBe(stopped);
        // A game of the room never settles its own seat, nor a seat that is not held (no effect then).
        c.send(settleSeat(1));
        await settle();
        expect(holdOf(a)).toEqual([]);
        const fa = a.frames(3);
        expect(fa.length).toBe(stopped + 2);
        expect(fa[stopped]![1]!.flags).toBe(FLAG_STANDBY);
        expect(c.frames(3).slice(0, fa.length)).toEqual(fa);
        // Another attempt (or a step not given yet): refused, never the whole history instead.
        const wrong = await connect(players[1]!, room);
        wrong.send(helloResume(stopped, stopped + 1, "00000000-0000-4000-8000-000000000000"));
        await settle();
        expect(wrong.of(Msg.End)[0]?.[1]).toBe(EndReason.NoResume);
        expect(wrong.of(Msg.Frames)).toHaveLength(0);
    });

    it("a room where a game cannot keep its world keeps the standby frames (a game before 2.144 is never held)", async () => {
        const { a, b, delay } = await startedPair();
        b.ws.close();
        await settle();
        a.send(input(delay + 2, [RIGHT, RIGHT]));
        await settle();
        expect(a.of(Msg.Hold)).toHaveLength(0);
        expect(a.frames(2)[delay + 2]![1]!.flags).toBe(FLAG_STANDBY);
    });
});

async function stubPoll(room: string, now: number): Promise<void> {
    const res = await env.COOP_ROOMS.get(env.COOP_ROOMS.idFromName(room)).fetch(`https://coop/test/settle?now=${now}`);
    expect(res.status).toBe(200);
}

// ------------------------------------------------------------------ 2.146: the lobby (host « Prêt », start by itself, Nova's poses, suits)

const lobbyOf = (g: Game) => JSON.parse(new TextDecoder().decode(g.of(Msg.Lobby).at(-1)!.subarray(1)));
const unready = () => new Bytes().u8(Msg.Ready).u8(0).done();
const pose = (flags: number, x: number, ev: number) => new Bytes().u8(Msg.Pose).u8(flags).u8(x).u8(ev).done();

/** Host and guest in a room's lobby, both games saying CAPS_LOBBY (a 2.146 game) unless `oldHost`. */
async function lobbyPair(oldHost = false) {
    const nova = await registerPlayer("Nova");
    const lyra = await registerPlayer("Lyra");
    await befriend(nova, lyra);
    const room = await roomOf(nova);
    await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
    const a = await connect(nova, room);
    const b = await connect(lyra, room);
    a.send(hello());
    await settle();
    b.send(hello());
    await settle();
    a.send(new Bytes().u8(Msg.Caps).u8(oldHost ? CAPS_HOLD : CAPS_HOLD | CAPS_LOBBY).done());
    b.send(new Bytes().u8(Msg.Caps).u8(CAPS_HOLD | CAPS_LOBBY).done());
    await settle();
    return { nova, lyra, room, a, b };
}

describe("coop: the lobby — the host says « Prêt », the room starts by itself, each Nova moves (2.146)", () => {
    it("a team room says FEATURE_LOBBY; a 2.146 host is no longer ready by itself, and nothing starts before everyone is", async () => {
        const { a, b } = await lobbyPair();
        expect(a.of(Msg.Welcome)[0]![3]! & FEATURE_LOBBY).toBe(FEATURE_LOBBY);
        b.send(ready());
        await settle();
        let l = lobbyOf(a);
        expect(l.auto).toBe(true);
        expect(l.seats.map((s: { ready: boolean }) => s.ready)).toEqual([false, true]);
        expect(l.countdown).toBeUndefined();
        a.send(start()); // the old « Lancer »: the host is not ready, nothing starts
        await settle();
        expect(a.of(Msg.Go)).toHaveLength(0);
    });

    it("everyone ready: the countdown, then GO by itself; a seat no longer ready stops it", async () => {
        const { room, a, b } = await lobbyPair();
        const alarm = async () => {
            // The games keep pinging (a silent socket is closed after SILENCE_MS), then the room's alarm comes.
            for (let t = 0; t <= COUNTDOWN_MS; t += 700) {
                a.send(ping(40));
                b.send(ping(40));
                await new Promise((r) => setTimeout(r, 700));
            }
            await runDurableObjectAlarm(env.COOP_ROOMS.get(env.COOP_ROOMS.idFromName(room)));
            await settle();
        };
        b.send(ready());
        a.send(ready());
        await settle();
        const l = lobbyOf(b);
        expect(l.seats.every((s: { ready: boolean }) => s.ready)).toBe(true);
        expect(l.countdown).toBeGreaterThan(COUNTDOWN_MS - 1000);
        expect(l.countdown).toBeLessThanOrEqual(COUNTDOWN_MS);
        // Lyra changes her mind: no countdown any more, and no start after it.
        b.send(unready());
        await settle();
        expect(lobbyOf(a).countdown).toBeUndefined();
        await alarm();
        expect(a.of(Msg.Go)).toHaveLength(0);
        // Ready again: the room starts by itself (its alarm), for both.
        b.send(ready());
        await settle();
        expect(lobbyOf(a).countdown).toBeGreaterThan(0);
        await alarm();
        expect(a.of(Msg.Go)).toHaveLength(1);
        expect(b.of(Msg.Go)).toHaveLength(1);
    }, 15000);

    it("a host's game before 2.146: ready by itself, it starts the game itself, never a countdown", async () => {
        const { a, b } = await lobbyPair(true);
        b.send(ready());
        await settle();
        const l = lobbyOf(b);
        expect(l.auto).toBeUndefined();
        expect(l.countdown).toBeUndefined();
        expect(l.seats[0].ready).toBe(true);
        a.send(start());
        await settle();
        expect(a.of(Msg.Go)).toHaveLength(1);
    });

    it("a seat's Nova goes to the others' games only (bounded), never after the start; a malformed POSE closes its socket", async () => {
        const { a, b } = await lobbyPair();
        a.send(pose(3, 0xce, 9)); // crouched, facing left, x = -50; an unknown event is none
        await settle();
        expect(a.of(Msg.Pose)).toHaveLength(0);
        expect(Array.from(b.of(Msg.Pose)[0]!)).toEqual([Msg.Pose, 0, 3, 0xce, 0]);
        for (let i = 0; i < 40; ++i) b.send(pose(0, 10, 1));
        await settle();
        expect(a.of(Msg.Pose).length).toBeLessThanOrEqual(20);
        expect(a.of(Msg.Pose)[0]![1]).toBe(1);
        b.send(new Bytes().u8(Msg.Pose).u8(0).done());
        await settle();
        expect(b.closed).toBe(true);
    });

    it("each seat's suit is its profile's, read by the room (none for a private profile)", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        await befriend(nova, lyra);
        const now = new Date().toISOString();
        await env.DB.prepare("INSERT INTO player_cosmetics (player_id, suit, trail, frame, title, victory, updated_at) VALUES (?1, 'suit_givre', 'trail_none', 'frame_simple', 'title_none', 'victory_classic', ?2)").bind(nova.id, now).run();
        await env.DB.prepare("INSERT INTO player_cosmetics (player_id, suit, trail, frame, title, victory, updated_at) VALUES (?1, 'suit_braise', 'trail_none', 'frame_simple', 'title_none', 'victory_classic', ?2)").bind(lyra.id, now).run();
        await env.DB.prepare("UPDATE players SET profile_visibility = 'private' WHERE id = ?1").bind(lyra.id).run();
        const room = await roomOf(nova);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        const a = await connect(nova, room);
        const b = await connect(lyra, room);
        a.send(hello());
        await settle();
        b.send(hello());
        await settle();
        await settle();
        const l = lobbyOf(b);
        expect(l.seats[0].suit).toBe("givre");
        expect(l.seats[1].suit).toBeUndefined();
    });
});

// ------------------------------------------------------------------ 2.163: each player's companion in the lobby

const companion = (species: number, stage: number, colour: number, stars: number) =>
    new Bytes().u8(Msg.Companion).u8(species).u8(stage).u8(colour).u16(stars).done();

describe("coop: each player's companion (2.163)", () => {
    it("a team room says FEATURE_COMPANION; its LOBBY gives each seat's companion, never after the start", async () => {
        const { a, b } = await lobbyPair();
        expect(a.of(Msg.Welcome)[0]![3]! & FEATURE_COMPANION).toBe(FEATURE_COMPANION);
        a.send(companion(2, 5, 3, 42));
        await settle();
        let l = lobbyOf(b);
        expect(l.seats[0].companion).toEqual([2, 5, 3, 42]);
        expect(l.seats[1].companion).toBeUndefined();
        b.send(companion(255, 0, 0, 0)); // none (an egg, or hidden)
        await settle();
        expect(lobbyOf(a).seats[1].companion).toBeUndefined();
        a.send(companion(3, 1, 0, 0)); // within the second: ignored
        await settle();
        expect(lobbyOf(b).seats[0].companion).toEqual([2, 5, 3, 42]);
    });

    it("2.168: a team room says FEATURE_EVENT_COMPANION and takes an event's companion (the mirage, species 8)", async () => {
        const { a, b } = await lobbyPair();
        expect(a.of(Msg.Welcome)[0]![3]! & FEATURE_EVENT_COMPANION).toBe(FEATURE_EVENT_COMPANION);
        a.send(companion(8, 2, 0, 0));
        await settle();
        expect(lobbyOf(b).seats[0].companion).toEqual([8, 2, 0, 0]);
        expect(a.closed).toBe(false);
    });

    it("a companion out of bounds, or malformed, closes its socket", async () => {
        expect(companionValid(7, 5, 15, 9999)).toBe(true);
        expect(companionValid(8, 5, 15, 9999)).toBe(true); // 2.168: the mirage
        expect(companionValid(255, 0, 0, 0)).toBe(true);
        for (const [sp, st, co, stars] of [[9, 1, 0, 0], [1, 0, 0, 0], [1, 6, 0, 0], [1, 1, 16, 0], [1, 1, 0, 10000]])
            expect(companionValid(sp!, st!, co!, stars!)).toBe(false);
        const { a, b } = await lobbyPair();
        a.send(companion(9, 1, 0, 0));
        b.send(new Bytes().u8(Msg.Companion).u8(1).u8(1).done());
        await settle();
        expect(a.closed).toBe(true);
        expect(b.closed).toBe(true);
    });
});
