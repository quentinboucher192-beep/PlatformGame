// 0305 (invitationPulse.ts, docs/RAIDS.md « Tester avec des joueurs invités », docs/COOP.md « Salons en ligne »): an
// invitation is told within seconds, even during a run. Every invitation stamps its player (players.invited_at),
// GET /invitations/pulse gives it back for ONE read of D1 (the session's) and no write; a test's invitation
// reaches the game even when the raids' notifications are muted; the administrator sees when the invited
// game received it (seen_at); the texts name the raid of the test (Asterion or L'Horloger).

import { env, SELF } from "cloudflare:test";
import { beforeEach, describe, expect, it, vi } from "vitest";
import { Msg } from "../src/coop";
import { pulse } from "../src/invitationPulse";
import { api, freshIp, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { bodyOf, countingDb, directCtx } from "./d1count";

beforeEach(seedAll);

const V = "/api/v1";
const FP = "2.80.0|s17|c3|t7";
const ZONE = { skill: 1, invincible: true, bots_invincible: false, branch: "asterion_bras_droit", zone: 4, players: 3, start_phase: 1, parts: 127, relics: 0 };
const HORLOGER_ZONE = { ...ZONE, branch: "horloger_serre", zone: 1 };

async function admin(name: string): Promise<TestPlayer> {
    const p = await registerPlayer(name);
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
    return p;
}

async function online(p: TestPlayer): Promise<void> {
    await env.DB.prepare("UPDATE players SET presence_state = 'active', presence_at = ?2, presence_visible = 1 WHERE id = ?1").bind(p.id, new Date().toISOString()).run();
}

const hello = () => Uint8Array.from([Msg.Hello, 1, 255, 4, ...new TextEncoder().encode("Test")]);
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));
async function until(cond: () => boolean, ms = 3000): Promise<void> {
    const end = Date.now() + ms;
    while (!cond()) {
        if (Date.now() > end) throw new Error("condition not reached in time");
        await sleep(10);
    }
}

/** A test of the administrator, started on their seat (its invitations leave then). */
async function startedTest(a: TestPlayer, mode: "zone" | "raid", config: Record<string, unknown>): Promise<{ id: string; ws: WebSocket }> {
    const r = await api("POST", `${V}/admin/raid-tests`, { token: a.token, body: { mode, config, fingerprint: FP } });
    expect(r.status, JSON.stringify(r.body)).toBe(201);
    const id = r.body.data.test.id as string;
    const res = await SELF.fetch(`http://cosmic.test${V}/raid-tests/${id}/socket`, {
        headers: { upgrade: "websocket", authorization: `Bearer ${a.token}`, "cf-connecting-ip": freshIp() },
    });
    expect(res.status).toBe(101);
    const ws = res.webSocket!;
    ws.accept();
    ws.binaryType = "arraybuffer";
    const got: number[] = [];
    ws.addEventListener("message", (ev) => got.push(new Uint8Array(ev.data as ArrayBuffer)[0]!));
    ws.send(hello());
    await until(() => got.includes(Msg.Welcome));
    ws.send(Uint8Array.from([Msg.Start, 8]));
    await until(() => got.includes(Msg.Go));
    return { id, ws };
}

const pulseOf = async (p: TestPlayer, ip?: string) => api("GET", `${V}/invitations/pulse`, { token: p.token, ip });
const rateRows = async () => (await env.DB.prepare("SELECT COUNT(*) AS n, COALESCE(SUM(count), 0) AS total FROM rate_limits").first<{ n: number; total: number }>())!;

describe("0305: the pulse of the invitations", () => {
    it("costs one read of D1 (the session's) and no write; the global limit of the reads does not count it", async () => {
        const p = await registerPlayer("Pulsar");
        const { db, stats } = countingDb(env.DB);
        const { ctx, waits } = directCtx({ method: "GET", path: `${V}/invitations/pulse`, params: {}, token: p.token, db });
        const data = await bodyOf(await pulse(ctx));
        await Promise.all(waits);
        expect(data).toMatchObject({ invited_at: null, poll_seconds: 4 });
        expect(stats.calls).toBe(1);
        expect(stats.queries[0]!.sql).toMatch(/FROM player_sessions s JOIN players p/);
        // Through the router: no rate_limits row (a GET elsewhere writes one).
        const before = await rateRows();
        const ip = freshIp();
        for (let i = 0; i < 5; ++i) expect((await pulseOf(p, ip)).status).toBe(200);
        expect(await rateRows()).toEqual(before);
        await api("GET", `${V}/social/unread`, { token: p.token, ip });
        expect((await rateRows()).total).toBeGreaterThan(before.total);
    });

    it("asks a session, and is bounded per player in memory (429 past 40 a minute)", async () => {
        expect((await api("GET", `${V}/invitations/pulse`)).status).toBe(401);
        const p = await registerPlayer("Presse");
        let status = 200;
        let n = 0;
        // The limit counts in fixed minutes: the clock held at the start of one, the loop never straddles two.
        const minute = Math.floor(Date.now() / 60_000) * 60_000 + 1_000;
        const clock = vi.spyOn(Date, "now").mockReturnValue(minute);
        try {
            for (; n < 60 && status === 200; ++n) status = (await pulseOf(p)).status;
        } finally {
            clock.mockRestore();
        }
        expect(status).toBe(429);
        expect(n - 1).toBe(40);
    });

    it("changes when a friend invites me to their room, and « Invitations reçues » has it at once", async () => {
        const nova = await registerPlayer("Nova");
        const lyra = await registerPlayer("Lyra");
        expect((await api("POST", `${V}/friends/request`, { token: nova.token, body: { player_id: lyra.id } })).status).toBe(201);
        expect((await api("POST", `${V}/friends/accept`, { token: lyra.token, body: { player_id: nova.id } })).status).toBe(200);
        expect((await pulseOf(lyra)).body.data.invited_at).toBeNull();
        const r = await api("POST", `${V}/coop/rooms`, { token: nova.token, body: { level: { source: "campaign", id: "test_01", hash: "a".repeat(64), title: "Niveau test" } } });
        const room = r.body.data.room.id as string;
        expect((await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } })).status).toBe(200);
        const first = (await pulseOf(lyra)).body.data.invited_at as string;
        expect(first).toBeTruthy();
        expect((await api("GET", `${V}/coop/invitations`, { token: lyra.token })).body.data.invitations[0]).toMatchObject({ room, title: "Niveau test" });
        await sleep(5);
        await api("POST", `${V}/coop/rooms/${room}/invite`, { token: nova.token, body: { player_id: lyra.id } });
        expect((await pulseOf(lyra)).body.data.invited_at > first).toBe(true);
        // The host is never stamped.
        expect((await pulseOf(nova)).body.data.invited_at).toBeNull();
    });
});

describe("0305: an administrator's invitation to a test", () => {
    it("reaches the game even when the raids' notifications are muted; only its notification is left out", async () => {
        const a = await admin("TestAdmin");
        const p = await registerPlayer("Muette");
        await online(p);
        await env.DB.prepare("UPDATE players SET notifications_off = 'raid' WHERE id = ?1").bind(p.id).run();
        const { id, ws } = await startedTest(a, "zone", ZONE);
        expect((await api("POST", `${V}/admin/raid-tests/${id}/invitations`, { token: a.token, body: { player_id: p.id } })).status).toBe(201);
        expect((await pulseOf(p)).body.data.invited_at).toBeTruthy();
        const unread = await api("GET", `${V}/social/unread`, { token: p.token });
        expect(unread.body.data.raid_test_invitations).toHaveLength(1);
        expect(unread.body.data.raid_test_invitations[0]).toMatchObject({ test_id: id, raid: "asterion", mode: "zone", title: "Asterion · une zone" });
        const notes = await api("GET", `${V}/notifications`, { token: p.token });
        expect(notes.body.data.notifications.filter((n: { kind: string }) => n.kind === "raid")).toHaveLength(0);
        ws.close();
    });

    it("the administrator sees when the invited game received it (seen_at), written once", async () => {
        const a = await admin("TestAdmin");
        const p = await registerPlayer("Joueuse");
        await online(p);
        const { id, ws } = await startedTest(a, "zone", ZONE);
        await api("POST", `${V}/admin/raid-tests/${id}/invitations`, { token: a.token, body: { player_id: p.id } });
        const view = async () => (await api("GET", `${V}/admin/raid-tests/${id}`, { token: a.token })).body.data.invitations[0];
        expect(await view()).toMatchObject({ status: "pending", seen_at: null });
        // The administrator's own reads never mark it: only the invited player's game.
        expect((await view()).seen_at).toBeNull();
        await api("GET", `${V}/raid-tests/invitations`, { token: p.token });
        const seen = (await view()).seen_at as string;
        expect(seen).toBeTruthy();
        await sleep(5);
        await api("GET", `${V}/coop/invitations`, { token: p.token });
        expect((await view()).seen_at).toBe(seen);
        // Declined: the status says it; invited again: not seen yet.
        expect((await api("POST", `${V}/raid-tests/${id}/decline`, { token: p.token })).status).toBe(200);
        expect(await view()).toMatchObject({ status: "declined" });
        await api("POST", `${V}/admin/raid-tests/${id}/invitations`, { token: a.token, body: { player_id: p.id } });
        expect(await view()).toMatchObject({ status: "pending", seen_at: null });
        ws.close();
    });

    it("names the raid of the test: L'Horloger for its worlds and its whole raid, Asterion otherwise", async () => {
        const a = await admin("TestAdmin");
        const p = await registerPlayer("Joueuse");
        await online(p);
        const zone = await startedTest(a, "zone", HORLOGER_ZONE);
        await api("POST", `${V}/admin/raid-tests/${zone.id}/invitations`, { token: a.token, body: { player_id: p.id } });
        let mine = (await api("GET", `${V}/raid-tests/invitations`, { token: p.token })).body.data.invitations;
        expect(mine[0]).toMatchObject({ raid: "horloger", title: "L'Horloger · une zone" });
        let note = (await api("GET", `${V}/notifications`, { token: p.token })).body.data.notifications.find((n: { kind: string }) => n.kind === "raid");
        expect(note.data).toMatchObject({ event: "test_invite", raid: "horloger", mode: "zone" });
        expect(note.text).toBe("TestAdmin vous invite à un test de L'Horloger (une zone) : répondez dans les 3 minutes");
        zone.ws.close();
        // The whole raid of the Horloger simulated (a new test ends the older one of the administrator).
        const full = await startedTest(a, "raid", { skill: 1, invincible: true, bots_invincible: false, players: 16, raid: "horloger" });
        const q = await registerPlayer("Autre");
        await online(q);
        expect((await api("POST", `${V}/admin/raid-tests/${full.id}/invitations`, { token: a.token, body: { player_id: q.id } })).status).toBe(201);
        mine = (await api("GET", `${V}/raid-tests/invitations`, { token: q.token })).body.data.invitations;
        expect(mine[0]).toMatchObject({ raid: "horloger", mode: "raid", title: "L'Horloger · raid complet simulé" });
        note = (await api("GET", `${V}/notifications`, { token: q.token })).body.data.notifications.find((n: { kind: string }) => n.kind === "raid");
        expect(note.text).toBe("TestAdmin vous invite à un test de L'Horloger (raid complet simulé) : répondez dans les 3 minutes");
        full.ws.close();
        // Asterion's.
        const ast = await startedTest(a, "zone", ZONE);
        const r = await registerPlayer("Troisieme");
        await online(r);
        await api("POST", `${V}/admin/raid-tests/${ast.id}/invitations`, { token: a.token, body: { player_id: r.id } });
        note = (await api("GET", `${V}/notifications`, { token: r.token })).body.data.notifications.find((n: { kind: string }) => n.kind === "raid");
        expect(note.text).toBe("TestAdmin vous invite à un test d'Asterion (une zone) : répondez dans les 3 minutes");
        ast.ws.close();
    });
});
