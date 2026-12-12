// 0305 (coopRooms.ts updateRoom, docs/COOP.md « Changer le niveau d'un salon »): the level of a team room changes in
// its lobby, before its game starts — by its host, or by an active administrator seated in it (the session's role).
// The level is checked like a new room's; every seat says « prêt » again; the lobby, the invitations and the line of
// the public rooms name the new level; the game launched plays it (its ranking too); the journal of the administration
// keeps the change of an administrator in someone else's room.
// 2.145 (docs/COOP.md § 17): READY and START may say the level their game sees (FEATURE_LEVEL_CHECK) — a READY or a START
// for a level the room left is not taken; a campaign level's title is the server's, never the host's.

import { env, SELF } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { FEATURE_LEVEL_CHECK, Msg } from "../src/coop";
import { LEVEL2_HASH, LEVEL_HASH, api, freshIp, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";
const LEVEL1 = { source: "campaign", id: "test_01", hash: LEVEL_HASH, title: "Niveau test" };
const LEVEL2 = { source: "campaign", id: "test_02", hash: LEVEL2_HASH, title: "Niveau test 2" };

async function befriend(a: TestPlayer, b: TestPlayer): Promise<void> {
    expect((await api("POST", `${V}/friends/request`, { token: a.token, body: { player_id: b.id } })).status).toBe(201);
    expect((await api("POST", `${V}/friends/accept`, { token: b.token, body: { player_id: a.id } })).status).toBe(200);
}

const hello = () => Uint8Array.from([Msg.Hello, 1, 255, 4, ...new TextEncoder().encode("Test")]);
const ready = () => Uint8Array.from([Msg.Ready, 1]);
const start = () => Uint8Array.from([Msg.Start, 2]);

interface Lobby {
    level: string;
    hash: string;
    title: string;
    source: string;
    version: number;
    seats: { account: string; ready: boolean }[];
}

class Game {
    got: Uint8Array[] = [];
    constructor(public ws: WebSocket) {
        ws.accept();
        ws.binaryType = "arraybuffer";
        ws.addEventListener("message", (ev) => this.got.push(new Uint8Array(ev.data as ArrayBuffer)));
    }
    send(b: Uint8Array) {
        this.ws.send(b);
    }
    of(type: number) {
        return this.got.filter((m) => m[0] === type);
    }
    lobby(): Lobby | null {
        const m = this.of(Msg.Lobby).at(-1);
        return m ? (JSON.parse(new TextDecoder().decode(m.subarray(1))) as Lobby) : null;
    }
}

const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));
async function until(cond: () => boolean, ms = 3000): Promise<void> {
    const end = Date.now() + ms;
    while (!cond()) {
        if (Date.now() > end) throw new Error("condition not reached in time");
        await sleep(10);
    }
}

async function sit(p: TestPlayer, room: string): Promise<Game> {
    const res = await SELF.fetch(`http://cosmic.test${V}/coop/rooms/${room}/socket`, {
        headers: { upgrade: "websocket", authorization: `Bearer ${p.token}`, "cf-connecting-ip": freshIp() },
    });
    expect(res.status, `${p.username} enters`).toBe(101);
    const g = new Game(res.webSocket!);
    g.send(hello());
    await until(() => g.lobby() !== null);
    return g;
}

async function roomOf(host: TestPlayer, visibility: "public" | "private" = "private"): Promise<string> {
    const r = await api("POST", `${V}/coop/rooms`, { token: host.token, body: { level: LEVEL1, visibility } });
    expect(r.status, JSON.stringify(r.body)).toBe(201);
    return r.body.data.room.id as string;
}

const change = (p: TestPlayer, room: string, level: unknown) => api("PATCH", `${V}/coop/rooms/${room}`, { token: p.token, body: { level } });

/** The host and an invited friend, both seated; the friend says « prêt ». */
async function lobbyOfTwo(visibility: "public" | "private" = "private") {
    const host = await registerPlayer("Hote");
    const guest = await registerPlayer("Invitee");
    await befriend(host, guest);
    const room = await roomOf(host, visibility);
    expect((await api("POST", `${V}/coop/rooms/${room}/invite`, { token: host.token, body: { player_id: guest.id } })).status).toBe(200);
    const h = await sit(host, room);
    const g = await sit(guest, room);
    g.send(ready());
    await until(() => h.lobby()!.seats.length === 2 && h.lobby()!.seats[1]!.ready);
    return { host, guest, room, h, g };
}

describe("0305: the level of a room changes in its lobby", () => {
    it("by its host: checked, told to every seat, everyone « prêt » again, the invitations name it", async () => {
        const { host, guest, room, h, g } = await lobbyOfTwo();
        const r = await change(host, room, LEVEL2);
        expect(r.status, JSON.stringify(r.body)).toBe(200);
        expect(r.body.data.room).toMatchObject({ id: room, level: { source: "campaign", id: "test_02", title: "Niveau test 2" }, extreme: false });
        await until(() => g.lobby()!.level === "test_02");
        expect(g.lobby()).toMatchObject({ level: "test_02", hash: LEVEL2_HASH, title: "Niveau test 2", source: "campaign" });
        expect(g.lobby()!.seats[1]!.ready).toBe(false);
        expect(h.lobby()!.level).toBe("test_02");
        const inv = (await api("GET", `${V}/coop/invitations`, { token: guest.token })).body.data.invitations;
        expect(inv[0]).toMatchObject({ room, level: "test_02", title: "Niveau test 2" });
        expect(await env.DB.prepare("SELECT title FROM coop_invitations WHERE room_id = ?1").bind(room).first("title")).toBe("Niveau test 2");
        const note = (await api("GET", `${V}/notifications`, { token: guest.token })).body.data.notifications.find((n: { kind: string }) => n.kind === "coop_invite");
        expect(note.data).toMatchObject({ room, title: "Niveau test 2", level: "test_02" });
        // The launch waits for « prêt » again; then the game (GO) plays the new level.
        h.send(start());
        await sleep(100);
        expect(h.of(Msg.Go)).toHaveLength(0);
        g.send(ready());
        await until(() => h.lobby()!.seats[1]!.ready);
        h.send(start());
        await until(() => h.of(Msg.Go).length > 0);
        const go = new TextDecoder().decode(h.of(Msg.Go)[0]!);
        expect(go).toContain("test_02");
        expect(go).toContain(LEVEL2_HASH);
        // Started: the level no longer changes.
        const late = await change(host, room, LEVEL1);
        expect(late.status).toBe(409);
        expect(late.body.error.code).toBe("ROOM_STARTED");
        h.ws.close();
        g.ws.close();
    });

    it("refuses a level the server does not know, a wrong fingerprint, a community copy that is not its published version", async () => {
        const { host, room, g } = await lobbyOfTwo();
        expect((await change(host, room, { ...LEVEL2, hash: "e".repeat(64) })).status).toBe(200); // campaign: an unknown revision plays unranked, as at creation
        expect((await change(host, room, { ...LEVEL2, id: "../x" })).status).toBe(400);
        expect((await change(host, room, { source: "raid", id: "x", hash: LEVEL_HASH, title: "x" })).status).toBe(400);
        expect((await change(host, room, "test_02")).status).toBe(400);
        const cid = crypto.randomUUID();
        const now = new Date().toISOString();
        await env.DB.batch([
            env.DB.prepare(
                `INSERT INTO community_levels (id, author_id, title, title_norm, planet, status, current_version, created_at, updated_at, extreme)
                 VALUES (?1, ?2, 'Tour de cristal', 'tour de cristal', 'glacior', 'published', 1, ?3, ?3, 1)`,
            ).bind(cid, host.id, now),
            env.DB.prepare(
                `INSERT INTO community_level_versions (level_id, version, status, level_hash, min_game_version, created_at, published_at, package_size)
                 VALUES (?1, 1, 'published', ?2, '2.1.0', ?3, ?3, 4321)`,
            ).bind(cid, "f".repeat(64), now),
        ]);
        const community = { source: "community", id: cid, version: 1, hash: "f".repeat(64), title: "Titre du jeu" };
        const bad = await change(host, room, { ...community, hash: "c".repeat(64) });
        expect(bad.status).toBe(409);
        expect(bad.body.error.code).toBe("LEVEL_VERSION_MISMATCH");
        expect((await change(host, room, { ...community, version: 2 })).status).toBe(404);
        const ok = await change(host, room, community);
        expect(ok.status, JSON.stringify(ok.body)).toBe(200);
        // Its title and size from the server, never from the game; EXTRÊME as the level is.
        expect(ok.body.data.room).toMatchObject({ level: { source: "community", id: cid, version: 1, title: "Tour de cristal", size: 4321 }, extreme: true });
        await until(() => g.lobby()!.level === cid);
        expect(g.lobby()).toMatchObject({ source: "community", version: 1, title: "Tour de cristal" });
        g.ws.close();
    });

    it("an administrator seated in the room changes it (the journal keeps it); a guest or an outsider cannot", async () => {
        const { host, guest, room, g, h } = await lobbyOfTwo();
        // A guest: refused (the room is theirs to see, not to change).
        const refused = await change(guest, room, LEVEL2);
        expect(refused.status).toBe(403);
        expect(refused.body.error.code).toBe("NOT_ROOM_HOST");
        // An administrator who is not in the room: the room does not exist for them.
        const outsider = await registerPlayer("AdminDehors");
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(outsider.id).run();
        expect((await change(outsider, room, LEVEL2)).status).toBe(404);
        // The guest becomes an administrator (the session's role, read on each request): allowed now.
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(guest.id).run();
        // Only the host makes the room public.
        expect((await api("PATCH", `${V}/coop/rooms/${room}`, { token: guest.token, body: { level: LEVEL2, visibility: "public" } })).status).toBe(403);
        const ok = await change(guest, room, LEVEL2);
        expect(ok.status, JSON.stringify(ok.body)).toBe(200);
        await until(() => h.lobby()!.level === "test_02");
        const log = await api("GET", `${V}/admin/log?kind=coop`, { token: guest.token });
        expect(log.status).toBe(200);
        expect(log.body.data.entries).toHaveLength(1);
        expect(log.body.data.entries[0]).toMatchObject({
            action: "admin_coop_level_changed",
            actor: { id: guest.id },
            target: { id: host.id, username: "Hote" },
            coop: { room, from: { id: "test_01", title: "Niveau test" }, to: { id: "test_02", title: "Niveau test 2" } },
        });
        // The host's own changes are not the administration's.
        expect((await change(host, room, LEVEL1)).status).toBe(200);
        expect((await api("GET", `${V}/admin/log?kind=coop`, { token: guest.token })).body.data.entries).toHaveLength(1);
        // A suspended administrator is a plain guest again.
        await env.DB.prepare("UPDATE players SET role = 'player' WHERE id = ?1").bind(guest.id).run();
        expect((await change(guest, room, LEVEL2)).status).toBe(403);
        g.ws.close();
        h.ws.close();
    });

    it("the list of the public rooms shows the new level", async () => {
        const { host, room, h, g } = await lobbyOfTwo("public");
        const other = await registerPlayer("Passant");
        expect((await change(host, room, LEVEL2)).status).toBe(200);
        await sleep(50);
        const rooms = (await api("GET", `${V}/coop/rooms/public`, { token: other.token })).body.data.rooms as { room: string; level: unknown; title: string }[];
        const line = rooms.find((r) => r.room === room);
        expect(line).toBeTruthy();
        expect(JSON.stringify(line)).toContain("test_02");
        expect(JSON.stringify(line)).toContain(LEVEL2_HASH);
        h.ws.close();
        g.ws.close();
    });

    it("the visibility alone still works, and an empty change is refused", async () => {
        const host = await registerPlayer("Hote");
        const room = await roomOf(host);
        expect((await api("PATCH", `${V}/coop/rooms/${room}`, { token: host.token, body: { visibility: "public" } })).body.data.room.visibility).toBe("public");
        expect((await api("PATCH", `${V}/coop/rooms/${room}`, { token: host.token, body: {} })).status).toBe(400);
        expect((await api("PATCH", `${V}/coop/rooms/${room}`, { token: host.token, body: { name: "x" } })).status).toBe(400);
    });
});

const enc = (text: string) => [...new TextEncoder().encode(text)];
/** 2.145: READY / START that say the level their game sees. */
const readyFor = (hash: string) => Uint8Array.from([Msg.Ready, 1, hash.length, ...enc(hash)]);
const startFor = (hash: string) => Uint8Array.from([Msg.Start, 2, hash.length, ...enc(hash)]);

describe("2.145: the level of READY and START, the server's name of a campaign level", () => {
    it("a team room says it checks the level; a READY or a START for the level before the change is not taken", async () => {
        const { host, room, h, g } = await lobbyOfTwo();
        const welcome = g.of(Msg.Welcome).at(-1)!;
        expect(welcome[3]! & FEATURE_LEVEL_CHECK).toBe(FEATURE_LEVEL_CHECK);
        expect((await change(host, room, LEVEL2)).status).toBe(200);
        await until(() => h.lobby()!.level === "test_02");
        expect(h.lobby()!.seats[1]!.ready).toBe(false);
        // The guest's game had not seen the change yet: « prêt » for the first level — the seat stays not ready.
        let seen = h.of(Msg.Lobby).length;
        g.send(readyFor(LEVEL_HASH));
        await until(() => h.of(Msg.Lobby).length > seen);
        expect(h.lobby()!.seats[1]!.ready).toBe(false);
        // The host's START for the level before: nothing starts, the lobby is told again (the socket stays).
        g.send(readyFor(LEVEL2_HASH));
        await until(() => h.lobby()!.seats[1]!.ready);
        seen = h.of(Msg.Lobby).length;
        h.send(startFor(LEVEL_HASH));
        await until(() => h.of(Msg.Lobby).length > seen);
        await sleep(50);
        expect(h.of(Msg.Go)).toHaveLength(0);
        expect(h.ws.readyState).toBe(WebSocket.OPEN);
        // For the room's level: GO plays it.
        h.send(startFor(LEVEL2_HASH));
        await until(() => h.of(Msg.Go).length > 0);
        expect(new TextDecoder().decode(h.of(Msg.Go)[0]!)).toContain(LEVEL2_HASH);
        h.ws.close();
        g.ws.close();
    });

    it("a campaign level's title is the server's, never the host's (an unknown level keeps the game's)", async () => {
        const host = await registerPlayer("Hote");
        const guest = await registerPlayer("Invitee");
        await befriend(host, guest);
        const r = await api("POST", `${V}/coop/rooms`, { token: host.token, body: { level: { ...LEVEL1, title: "Titre forgé par l'hôte" } } });
        expect(r.status, JSON.stringify(r.body)).toBe(201);
        const room = r.body.data.room.id as string;
        expect(r.body.data.room.level.title).toBe("Niveau test");
        expect((await api("POST", `${V}/coop/rooms/${room}/invite`, { token: host.token, body: { player_id: guest.id } })).status).toBe(200);
        expect((await api("GET", `${V}/coop/invitations`, { token: guest.token })).body.data.invitations[0]).toMatchObject({ room, title: "Niveau test" });
        const h = await sit(host, room);
        expect(h.lobby()!.title).toBe("Niveau test");
        const c = await change(host, room, { ...LEVEL2, title: "Autre titre forgé" });
        expect(c.body.data.room.level.title).toBe("Niveau test 2");
        await until(() => h.lobby()!.title === "Niveau test 2");
        const note = (await api("GET", `${V}/notifications`, { token: guest.token })).body.data.notifications.find((n: { kind: string }) => n.kind === "coop_invite");
        expect(note.data.title).toBe("Niveau test 2");
        // A campaign level this server does not know (a newer game's): its title as the game says it.
        const u = await change(host, room, { source: "campaign", id: "zz_inconnu_01", hash: LEVEL_HASH, title: "Niveau d'une version plus récente" });
        expect(u.body.data.room.level.title).toBe("Niveau d'une version plus récente");
        h.ws.close();
    });
});
