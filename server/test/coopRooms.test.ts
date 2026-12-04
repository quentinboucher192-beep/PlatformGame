// 2.121 (coopRooms.ts, docs/COOP.md § 13): the rooms of the cooperation around their invitations. One
// invitation per room and invited player (inviting again refreshes it and its notification, never a
// second one); the host cancels it (the invited player no longer sees it, nor enters with it); public or
// private rooms (a public room is listed for every connected player until it is full or started, anyone
// may enter it — never players blocked either way); an administrator's invitations to a test of Asterion
// come with the coop's own.

import { env, SELF } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { EndReason, Msg } from "../src/coop";
import { LEVEL_HASH, api, freshIp, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";

async function befriend(a: TestPlayer, b: TestPlayer): Promise<void> {
    expect((await api("POST", `${V}/friends/request`, { token: a.token, body: { player_id: b.id } })).status).toBe(201);
    expect((await api("POST", `${V}/friends/accept`, { token: b.token, body: { player_id: a.id } })).status).toBe(200);
}

async function block(a: TestPlayer, b: TestPlayer): Promise<void> {
    await env.DB.prepare("INSERT INTO player_blocks (player_id, blocked_id, created_at) VALUES (?1, ?2, ?3)").bind(a.id, b.id, new Date().toISOString()).run();
}

const hello = () => Uint8Array.from([Msg.Hello, 1, 255, 4, ...new TextEncoder().encode("Test")]);
const ready = () => Uint8Array.from([Msg.Ready, 1]);
const start = () => Uint8Array.from([Msg.Start, 2]);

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
        if (!this.closed) this.ws.send(b);
    }
    of(type: number) {
        return this.got.filter((m) => m[0] === type);
    }
    lobby(): { seats: { account: string }[]; visibility: string; invited: string[] } | null {
        const m = this.of(Msg.Lobby).at(-1);
        return m ? JSON.parse(new TextDecoder().decode(m.subarray(1))) : null;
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

function socketOf(p: TestPlayer, room: string): Promise<Response> {
    return SELF.fetch(`http://cosmic.test${V}/coop/rooms/${room}/socket`, {
        headers: { upgrade: "websocket", authorization: `Bearer ${p.token}`, "cf-connecting-ip": freshIp(), "x-coop-public": "1" },
    });
}

/** Connects and sits (HELLO): the seat is the player's once the room welcomed it. */
async function sit(p: TestPlayer, room: string): Promise<Game> {
    const res = await socketOf(p, room);
    expect(res.status, `${p.username} enters`).toBe(101);
    const g = new Game(res.webSocket!);
    g.send(hello());
    await until(() => g.of(Msg.Welcome).length > 0 && g.lobby() !== null);
    return g;
}

async function roomOf(host: TestPlayer, visibility?: "public" | "private"): Promise<string> {
    const r = await api("POST", `${V}/coop/rooms`, {
        token: host.token,
        body: { level: { source: "campaign", id: "test_01", hash: LEVEL_HASH, title: "Niveau test" }, ...(visibility ? { visibility } : {}) },
    });
    expect(r.status, JSON.stringify(r.body)).toBe(201);
    return r.body.data.room.id as string;
}

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const publicList = async (p: TestPlayer) => (await api("GET", `${V}/coop/rooms/public`, { token: p.token })).body.data.rooms as any[];
const listed = async (p: TestPlayer, room: string) => (await publicList(p)).some((r) => r.room === room);
const invitationsOf = async (p: TestPlayer) => (await api("GET", `${V}/coop/invitations`, { token: p.token })).body.data;
async function coopNotes(p: TestPlayer) {
    const n = await api("GET", `${V}/notifications`, { token: p.token });
    return (n.body.data.notifications as { kind: string; read: boolean; id: string }[]).filter((x) => x.kind === "coop_invite");
}

describe("2.121: one invitation per room and invited player", () => {
    it("inviting again refreshes the invitation and its notification, never a second one", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        await befriend(nova, lyra);
        const room = await roomOf(nova);
        for (let i = 0; i < 3; ++i) expect((await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } })).status).toBe(200);
        const inv = await invitationsOf(lyra);
        expect(inv.invitations).toHaveLength(1);
        expect(inv.invitations[0]).toMatchObject({ room, title: "Niveau test", level: "test_01", host: { username: "Nova" }, started: false, max_players: 3 });
        let notes = await coopNotes(lyra);
        expect(notes).toHaveLength(1);
        // Read, then invited again: the same notification, unread again.
        await api("POST", `${V}/notifications/${notes[0]!.id}/read`, { token: lyra.token });
        expect((await coopNotes(lyra))[0]!.read).toBe(true);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        notes = await coopNotes(lyra);
        expect(notes).toHaveLength(1);
        expect(notes[0]!.read).toBe(false);
        expect(await env.DB.prepare("SELECT COUNT(*) AS n FROM coop_invitations WHERE room_id = ?1").bind(room).first("n")).toBe(1);
        // Two rooms: two invitations (one each).
        const other = await roomOf(nova);
        await api("POST", `${V}/coop/rooms/${other}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        expect((await invitationsOf(lyra)).invitations.map((x: { room: string }) => x.room).sort()).toEqual([room, other].sort());
        expect(await coopNotes(lyra)).toHaveLength(2);
    });

    it("the invited player of a room no longer open does not see it; a host blocked since does not show", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        await befriend(nova, lyra);
        const room = await roomOf(nova);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        expect((await invitationsOf(lyra)).invitations).toHaveLength(1);
        await block(lyra, nova);
        expect((await invitationsOf(lyra)).invitations).toHaveLength(0);
    });
});

describe("2.121: the host cancels an invitation", () => {
    it("the invited player no longer sees it (nor its notification) and cannot enter with it", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        const intrus = await registerPlayer("Intrus");
        await befriend(nova, lyra);
        const room = await roomOf(nova);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        // Only the host, only an invitation that exists.
        expect((await api("DELETE", `${V}/coop/rooms/${room}/invitations/${lyra.id}`, { token: intrus.token })).status).toBe(404);
        expect((await api("DELETE", `${V}/coop/rooms/${room}/invitations/${intrus.id}`, { token: nova.token })).status).toBe(404);
        const host = await sit(nova, room);
        expect(host.lobby()!.invited).toEqual([lyra.id]);
        const del = await api("DELETE", `${V}/coop/rooms/${room}/invitations/${lyra.id}`, { token: nova.token });
        expect(del.status).toBe(200);
        expect((await invitationsOf(lyra)).invitations).toHaveLength(0);
        expect(await coopNotes(lyra)).toHaveLength(0);
        expect((await socketOf(lyra, room)).status).toBe(404);
        await until(() => host.lobby()!.invited.length === 0);
        // Invited again: back in.
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        expect((await invitationsOf(lyra)).invitations).toHaveLength(1);
    });

    it("a player already in the lobby with it leaves at once (END « invitation annulée »)", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        await befriend(nova, lyra);
        const room = await roomOf(nova);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        const host = await sit(nova, room);
        const guest = await sit(lyra, room);
        await until(() => host.lobby()!.seats.length === 2);
        // Whom the host invited: the host's lobby only.
        expect(host.lobby()!.invited).toEqual([lyra.id]);
        await until(() => guest.lobby()!.seats.length === 2);
        expect(guest.lobby()!.invited).toBeUndefined();
        expect((await api("DELETE", `${V}/coop/rooms/${room}/invitations/${lyra.id}`, { token: nova.token })).status).toBe(200);
        await until(() => guest.of(Msg.End).length > 0);
        expect(guest.of(Msg.End).at(-1)![1]).toBe(EndReason.Cancelled);
        await until(() => host.lobby()!.seats.length === 1);
    });

    it("the players after the one who left keep their seats: ready, the game starts", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        const orion = await registerPlayer("Orion");
        await befriend(nova, lyra);
        await befriend(nova, orion);
        const room = await roomOf(nova);
        for (const p of [lyra, orion]) await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: p.id } });
        const host = await sit(nova, room);
        await sit(lyra, room);
        const third = await sit(orion, room);
        await until(() => host.lobby()!.seats.length === 3);
        expect((await api("DELETE", `${V}/coop/rooms/${room}/invitations/${lyra.id}`, { token: nova.token })).status).toBe(200);
        await until(() => host.lobby()!.seats.length === 2);
        // Orion moved from the third seat to the second: his messages still count.
        third.send(ready());
        await until(() => (host.lobby() as unknown as { seats: { account: string; ready: boolean }[] }).seats.some((s) => s.account === orion.id && s.ready));
        host.send(start());
        await until(() => host.of(Msg.Go).length === 1 && third.of(Msg.Go).length === 1);
    });

    it("never once the game started", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        await befriend(nova, lyra);
        const room = await roomOf(nova);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        const host = await sit(nova, room);
        const guest = await sit(lyra, room);
        guest.send(ready());
        await until(() => host.lobby()!.seats.length === 2);
        await sleep(30);
        host.send(start());
        await until(() => host.of(Msg.Go).length === 1);
        expect((await api("DELETE", `${V}/coop/rooms/${room}/invitations/${lyra.id}`, { token: nova.token })).status).toBe(409);
    });
});

describe("2.121: public and private rooms", () => {
    it("a private room (the default) is never listed; a public one is, for every connected player, and anyone enters it", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        const orion = await registerPlayer("Orion");
        const priv = await roomOf(nova);
        await sit(nova, priv);
        const pub = await roomOf(nova, "public");
        const host = await sit(nova, pub);
        expect(host.lobby()!.visibility).toBe("public");
        await until(() => listed(lyra, pub));
        expect(await listed(lyra, priv)).toBe(false);
        expect(await listed(nova, pub)).toBe(false); // never one's own room
        const line = (await publicList(lyra)).find((r) => r.room === pub);
        expect(line).toMatchObject({ host: { username: "Nova" }, level: { source: "campaign", id: "test_01", title: "Niveau test", hash: LEVEL_HASH }, mode: "time", players: 1, max_players: 3 });
        // Without an account: nothing.
        expect((await api("GET", `${V}/coop/rooms/public`)).status).toBe(401);
        // A private room: not without an invitation (the game's own « x-coop-public » header is never believed).
        expect((await socketOf(lyra, priv)).status).toBe(404);
        // The public one: Lyra enters without being invited, then Orion.
        await sit(lyra, pub);
        await until(async () => (await publicList(orion)).find((r) => r.room === pub)?.players === 2);
        expect(await listed(lyra, pub)).toBe(false); // not a room one already sits in
        await sit(orion, pub);
        // Full: no longer listed, nobody more.
        const late = await registerPlayer("Vega");
        await until(async () => !(await listed(late, pub)));
        const full = await socketOf(late, pub);
        expect(full.status).toBe(409);
    });

    it("the host makes it private again (and public), before the game only", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        const room = await roomOf(nova, "public");
        const host = await sit(nova, room);
        await until(() => listed(lyra, room));
        expect((await api("PATCH", `${V}/coop/rooms/${room}`, { token: lyra.token, body: { visibility: "private" } })).status).toBe(404);
        expect((await api("PATCH", `${V}/coop/rooms/${room}`, { token: nova.token, body: { visibility: "secret" } })).status).toBe(400);
        const p = await api("PATCH", `${V}/coop/rooms/${room}`, { token: nova.token, body: { visibility: "private" } });
        expect(p.status).toBe(200);
        expect(p.body.data.room.visibility).toBe("private");
        await until(() => host.lobby()!.visibility === "private");
        await until(async () => !(await listed(lyra, room)));
        expect((await socketOf(lyra, room)).status).toBe(404);
        expect((await api("PATCH", `${V}/coop/rooms/${room}`, { token: nova.token, body: { visibility: "public" } })).status).toBe(200);
        await until(() => listed(lyra, room));
        // Started: no longer listed, nobody new enters, no more change.
        const guest = await sit(lyra, room);
        guest.send(ready());
        await sleep(30);
        host.send(start());
        await until(() => host.of(Msg.Go).length === 1);
        const orion = await registerPlayer("Orion");
        await until(async () => !(await listed(orion, room)));
        expect((await socketOf(orion, room)).status).toBe(409);
        expect((await api("PATCH", `${V}/coop/rooms/${room}`, { token: nova.token, body: { visibility: "private" } })).status).toBe(409);
    });

    it("players blocked either way never see nor enter each other's rooms", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        const orion = await registerPlayer("Orion");
        const vega = await registerPlayer("Vega");
        const room = await roomOf(nova, "public");
        await sit(nova, room);
        await until(() => listed(orion, room));
        // Lyra blocked the host; the host blocked Orion: neither sees it nor enters.
        await block(lyra, nova);
        await block(nova, orion);
        expect(await listed(lyra, room)).toBe(false);
        expect(await listed(orion, room)).toBe(false);
        expect((await socketOf(lyra, room)).status).toBe(404);
        expect((await socketOf(orion, room)).status).toBe(404);
        // Vega enters; Lyra's friend Altaïr was blocked by Vega: the room (where Vega sits) is no longer his.
        await sit(vega, room);
        const altair = await registerPlayer("Altair");
        await until(async () => (await publicList(altair)).some((r) => r.room === room));
        await block(vega, altair);
        expect(await listed(altair, room)).toBe(false);
        expect((await socketOf(altair, room)).status).toBe(404);
    });

    it("a room of a raid or of a test is never entered by the coop's route", async () => {
        const nova = await registerPlayer("Nova");
        const room = await roomOf(nova, "public");
        await sit(nova, room);
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(nova.id).run();
        const t = await api("POST", `${V}/admin/raid-tests`, {
            token: nova.token,
            body: { mode: "zone", fingerprint: "2.80.0|s17|c3|t7", config: { skill: 1, invincible: true, bots_invincible: false, branch: "asterion_bras_droit", zone: 4, players: 3, start_phase: 1, parts: 127, relics: 0 } },
        });
        expect(t.status).toBe(201);
        expect((await socketOf(nova, t.body.data.test.id)).status).toBe(404);
    });
});

describe("2.121: an administrator's invitations to a test of Asterion, with the coop's", () => {
    it("are listed in « Invitations reçues » until answered, and the answer works", async () => {
        const admin = await registerPlayer("TestAdmin");
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(admin.id).run();
        const p = await registerPlayer("Joueuse");
        await env.DB.prepare("UPDATE players SET presence_state = 'active', presence_at = ?2, presence_visible = 1 WHERE id = ?1").bind(p.id, new Date().toISOString()).run();
        const FP = "2.80.0|s17|c3|t7";
        const t = await api("POST", `${V}/admin/raid-tests`, {
            token: admin.token,
            body: { mode: "zone", fingerprint: FP, config: { skill: 1, invincible: true, bots_invincible: false, branch: "asterion_bras_droit", zone: 4, players: 3, start_phase: 1, parts: 127, relics: 0 } },
        });
        const test = t.body.data.test.id as string;
        // The administrator's game starts the test on its seat (the invitations leave then).
        const res = await SELF.fetch(`http://cosmic.test${V}/raid-tests/${test}/socket`, {
            headers: { upgrade: "websocket", authorization: `Bearer ${admin.token}`, "cf-connecting-ip": freshIp() },
        });
        expect(res.status).toBe(101);
        const g = new Game(res.webSocket!);
        g.send(hello());
        await until(() => g.of(Msg.Welcome).length > 0);
        g.send(Uint8Array.from([Msg.Start, 8]));
        await until(() => g.of(Msg.Go).length === 1);
        expect((await api("POST", `${V}/admin/raid-tests/${test}/invitations`, { token: admin.token, body: { player_id: p.id } })).status).toBe(201);
        // Where the player looks: the coop's « Invitations reçues » (and NOTIFICATIONS, the unread messages).
        const mine = await invitationsOf(p);
        expect(mine.invitations).toHaveLength(0);
        expect(mine.raid_tests).toHaveLength(1);
        expect(mine.raid_tests[0]).toMatchObject({ test_id: test, mode: "zone", status: "pending", admin: { username: "TestAdmin" }, fingerprint: FP });
        expect((await api("GET", `${V}/social/unread`, { token: p.token })).body.data.raid_test_invitations).toHaveLength(1);
        const notes = await api("GET", `${V}/notifications?filter=raids`, { token: p.token });
        expect(notes.body.data.notifications[0]).toMatchObject({ kind: "raid", data: { event: "test_invite", test_id: test } });
        // « Accepter et rejoindre »: accepted (shown to come back while the test lasts), the relay lets the player in.
        const ok = await api("POST", `${V}/raid-tests/${test}/accept`, { token: p.token, body: { fingerprint: FP } });
        expect(ok.status).toBe(200);
        expect((await invitationsOf(p)).raid_tests[0].status).toBe("accepted");
        const join = await SELF.fetch(`http://cosmic.test${V}/raid-tests/${test}/socket`, {
            headers: { upgrade: "websocket", authorization: `Bearer ${p.token}`, "cf-connecting-ip": freshIp() },
        });
        expect(join.status).toBe(101);
        new Game(join.webSocket!).ws.close();
        // « Refuser » another one: gone from the list.
        const q = await registerPlayer("Autre");
        await env.DB.prepare("UPDATE players SET presence_state = 'active', presence_at = ?2, presence_visible = 1 WHERE id = ?1").bind(q.id, new Date().toISOString()).run();
        expect((await api("POST", `${V}/admin/raid-tests/${test}/invitations`, { token: admin.token, body: { player_id: q.id } })).status).toBe(201);
        expect((await invitationsOf(q)).raid_tests).toHaveLength(1);
        expect((await api("POST", `${V}/raid-tests/${test}/decline`, { token: q.token })).status).toBe(200);
        expect((await invitationsOf(q)).raid_tests).toHaveLength(0);
    });
});
