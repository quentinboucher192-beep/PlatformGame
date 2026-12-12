// 2.144 (raidTests.ts, coop.ts, docs/RAIDS.md « Tester avec des joueurs invités »): the lobby of an administrator's test.
// Its invitations leave from its settings, before « Lancer », and last until the launch; the players who accept wait in
// its lobby (their game says « prêt ») and see who is invited; everyone starts at step 0 together; a player accepting
// after the launch waits for the next one (TEST_RELAUNCH), never the history; a game that lost its link comes back with
// the world it kept (only the steps from it). Only the administrator changes, launches or relaunches; a player acts on
// their own invitation only.

import { env, SELF } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { EndReason, FEATURE_RELAUNCH, FEATURE_RESUME, Msg, WAITING_SEAT } from "../src/coop";
import { INVITE_TTL_MS, LOBBY_IDLE_MS, LOBBY_TTL_MS } from "../src/raidTests";
import { api, freshIp, registerPlayer, seedAll, type TestPlayer } from "./helpers";

beforeEach(seedAll);

const V = "/api/v1";
const FP = "2.80.0|s17|c3|t7";
const ZONE = { skill: 1, invincible: true, bots_invincible: false, branch: "asterion_bras_droit", zone: 4, players: 3, start_phase: 1, parts: 127, relics: 0 };

async function admin(name: string): Promise<TestPlayer> {
    const p = await registerPlayer(name);
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
    return p;
}
async function online(p: TestPlayer): Promise<void> {
    await env.DB.prepare("UPDATE players SET presence_state = 'active', presence_at = ?2, presence_visible = 1 WHERE id = ?1").bind(p.id, new Date().toISOString()).run();
}
async function createTest(a: TestPlayer): Promise<string> {
    const r = await api("POST", `${V}/admin/raid-tests`, { token: a.token, body: { mode: "zone", config: ZONE, fingerprint: FP } });
    expect(r.status, JSON.stringify(r.body)).toBe(201);
    return r.body.data.test.id as string;
}

const enc = (s: string) => [s.length, ...new TextEncoder().encode(s)];
const u32 = (v: number) => [v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255];
const hello = () => Uint8Array.from([Msg.Hello, 1, 255, ...enc("Test")]);
const helloResume = (from: number, inputsFrom: number, attempt: string) =>
    Uint8Array.from([Msg.Hello, 1, 255, ...enc("Test"), ...enc(""), 3 /* the rules the test's helloes say (none: 3) */, ...u32(from), ...u32(inputsFrom), ...enc(attempt)]);
const start = () => Uint8Array.from([Msg.Start, 8]);
const ready = () => Uint8Array.from([Msg.Ready, 1]);
const idle = (first: number, n: number) => Uint8Array.from([Msg.Input, ...u32(first), n, ...Array.from({ length: n }, () => 0)]);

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
    seat(): number {
        return this.of(Msg.Welcome).at(-1)?.[1] ?? -1;
    }
    features(): number {
        return this.of(Msg.Welcome).at(-1)?.[3] ?? 0;
    }
    lobby(): Record<string, unknown> {
        const m = this.of(Msg.Lobby).at(-1);
        return m ? (JSON.parse(new TextDecoder().decode(m.subarray(1))) as Record<string, unknown>) : {};
    }
    /** The first step of each FRAMES received. */
    firsts(): number[] {
        return this.of(Msg.Frames).map((m) => new DataView(m.buffer, m.byteOffset, m.byteLength).getUint32(1, true));
    }
    count(): number {
        const m = this.of(Msg.Frames).at(-1);
        if (!m) return 0;
        const v = new DataView(m.buffer, m.byteOffset, m.byteLength);
        return v.getUint32(1, true) + v.getUint16(5, true);
    }
    level(): string {
        const go = this.of(Msg.Go).at(-1)!;
        return new TextDecoder().decode(go.subarray(12, 12 + go[11]!));
    }
    attempt(): string {
        const go = this.of(Msg.Go).at(-1)!;
        let at = 11;
        for (let k = 0; k < 2; ++k) at += 1 + go[at]!;
        return new TextDecoder().decode(go.subarray(at + 1, at + 1 + go[at]!));
    }
    endReason(): number {
        return this.of(Msg.End).at(-1)?.[1] ?? -1;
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
async function socketOf(p: TestPlayer, test: string): Promise<Response> {
    return await SELF.fetch(`http://cosmic.test${V}/raid-tests/${test}/socket`, {
        headers: { upgrade: "websocket", authorization: `Bearer ${p.token}`, "cf-connecting-ip": freshIp() },
    });
}
async function connect(p: TestPlayer, test: string): Promise<Game> {
    const res = await socketOf(p, test);
    expect(res.status).toBe(101);
    return new Game(res.webSocket!);
}
async function play(games: Game[], from: number, to: number, watch: Game) {
    for (let t = from; t < to; t += 16) {
        const n = Math.min(16, to - t);
        await until(() => watch.count() >= t + n - 48, 5000);
        for (const g of games) g.send(idle(t, n));
    }
}

/** The test, `p` invited and accepted in its lobby, its game connected there. */
async function lobbyWith(a: TestPlayer, p: TestPlayer) {
    const test = await createTest(a);
    expect((await api("POST", `${V}/admin/raid-tests/${test}/invitations`, { token: a.token, body: { player_id: p.id } })).status).toBe(201);
    const acc = await api("POST", `${V}/raid-tests/${test}/accept`, { token: p.token, body: { fingerprint: FP } });
    expect(acc.status, JSON.stringify(acc.body)).toBe(200);
    expect(acc.body.data.test.started).toBe(false);
    const gp = await connect(p, test);
    gp.send(hello());
    await until(() => gp.seat() >= 0 && gp.of(Msg.Lobby).length >= 1);
    return { test, gp };
}

async function launchAndStart(a: TestPlayer, test: string): Promise<Game> {
    expect((await api("POST", `${V}/admin/raid-tests/${test}/launch`, { token: a.token, body: { fingerprint: FP } })).status).toBe(200);
    const ga = await connect(a, test);
    ga.send(hello());
    await until(() => ga.seat() === 0);
    ga.send(start());
    await until(() => ga.of(Msg.Go).length === 1);
    return ga;
}

describe("2.144: the lobby of a test", () => {
    it("invitations leave before the launch and last until it; the players wait in the lobby, ready, and see who is invited", async () => {
        const a = await admin("TestAdmin");
        const p = await registerPlayer("Joueuse");
        const q = await registerPlayer("Curieux");
        await online(p);
        await online(q);
        const test = await createTest(a);
        const before = Date.now();
        const inv = await api("POST", `${V}/admin/raid-tests/${test}/invitations`, { token: a.token, body: { player_id: p.id } });
        expect(inv.status).toBe(201);
        expect(Date.parse(inv.body.data.invitation.expires_at)).toBeGreaterThanOrEqual(before + LOBBY_TTL_MS - 5000);
        expect((await api("POST", `${V}/admin/raid-tests/${test}/invitations`, { token: a.token, body: { player_id: q.id } })).status).toBe(201);
        // Accepted before the launch (the test's lobby), with the test's fingerprint only.
        expect((await api("POST", `${V}/raid-tests/${test}/accept`, { token: p.token, body: { fingerprint: "2.79.0|s17|c3|t7" } })).body.error.code).toBe("RAID_TEST_VERSION");
        expect((await api("POST", `${V}/raid-tests/${test}/accept`, { token: p.token, body: { fingerprint: FP } })).status).toBe(200);
        // The waiting room: its raid, its administrator, the invited players by name and state (never their accounts).
        const room = await api("GET", `${V}/raid-tests/${test}/lobby`, { token: p.token });
        expect(room.status, JSON.stringify(room.body)).toBe(200);
        expect(room.body.data.test).toMatchObject({ lobby: true, started: false, mode: "zone", raid: "asterion", admin: { username: "TestAdmin" } });
        expect(room.body.data.me).toEqual({ group: 0, invincible: false });
        const names = room.body.data.invitations.map((x: { player: { username: string }; status: string }) => [x.player.username, x.status]);
        expect(names).toEqual([
            ["Joueuse", "accepted"],
            ["Curieux", "pending"],
        ]);
        expect(JSON.stringify(room.body.data)).not.toContain(q.id);
        // Not accepted (pending), or not invited: no waiting room.
        expect((await api("GET", `${V}/raid-tests/${test}/lobby`, { token: q.token })).status).toBe(404);
        // Its game waits in the test's relay (before the start) and says « prêt »: the administrator sees it.
        const gp = await connect(p, test);
        gp.send(hello());
        await until(() => gp.seat() >= 0);
        expect(gp.features() & (FEATURE_RESUME | FEATURE_RELAUNCH)).toBe(FEATURE_RESUME | FEATURE_RELAUNCH);
        gp.send(ready());
        await until(async () => (await api("GET", `${V}/admin/raid-tests/${test}`, { token: a.token })).body.data.invitations[0].lobby?.ready === true);
        // The settings change in the lobby: every waiting game builds the test again (the LOBBY's fingerprint), « prêt » again.
        expect((await api("POST", `${V}/admin/raid-tests/${test}/config`, { token: p.token, body: { mode: "zone", config: ZONE, fingerprint: FP } })).status).toBe(404);
        const changed = await api("POST", `${V}/admin/raid-tests/${test}/config`, { token: a.token, body: { mode: "zone", config: { ...ZONE, players: 4 }, fingerprint: "2.80.0|s17|c3|t8" } });
        expect(changed.status, JSON.stringify(changed.body)).toBe(200);
        expect(changed.body.data.test.config_rev).toBe(1); // its relay's level « raid_test:1 », checked by every game at its GO
        await until(() => gp.lobby().hash === "2.80.0|s17|c3|t8");
        expect((gp.lobby().seats as { ready: boolean }[]).find((s, i) => i === gp.seat())?.ready).toBe(false);
        // Launched with the fingerprint of the settings now; its pending invitations get their 3 minutes from now.
        expect((await api("POST", `${V}/admin/raid-tests/${test}/launch`, { token: a.token, body: { fingerprint: FP } })).body.error.code).toBe("RAID_TEST_CHANGED");
        const launched = await api("POST", `${V}/admin/raid-tests/${test}/launch`, { token: a.token, body: { fingerprint: "2.80.0|s17|c3|t8" } });
        expect(launched.status).toBe(200);
        expect(launched.body.data.test.lobby).toBe(false);
        const pending = launched.body.data.invitations.find((x: { player: { id: string } }) => x.player.id === q.id);
        expect(Date.parse(pending.expires_at)).toBeLessThanOrEqual(Date.now() + INVITE_TTL_MS + 1000);
        expect((await api("POST", `${V}/admin/raid-tests/${test}/config`, { token: a.token, body: { mode: "zone", config: ZONE, fingerprint: FP } })).body.error.code).toBe("RAID_TEST_STARTED");
        // The administrator starts it: the game in the lobby gets GO and the steps from 0 (never a catch-up).
        const ga = await connect(a, test);
        ga.send(hello());
        await until(() => ga.seat() === 0 && gp.seat() === 1);
        ga.send(start());
        await until(() => gp.of(Msg.Go).length === 1 && gp.of(Msg.Frames).length >= 1);
        expect(gp.firsts()[0]).toBe(0);
        expect(gp.of(Msg.Go)[0]).toEqual(ga.of(Msg.Go)[0]);
        expect(gp.level()).toBe("raid_test:1");
        // « Quitter »: the player leaves; the administrator sees it, its socket is closed.
        expect((await api("POST", `${V}/raid-tests/${test}/leave`, { token: q.token, body: {} })).status).toBe(200); // a pending one: declined
        expect((await api("POST", `${V}/raid-tests/${test}/leave`, { token: p.token, body: {} })).status).toBe(200);
        await until(() => gp.endReason() === EndReason.Removed);
        const got = await api("GET", `${V}/admin/raid-tests/${test}`, { token: a.token });
        expect(got.body.data.invitations.map((x: { status: string }) => x.status)).toEqual(["declined", "declined"]);
        expect((await socketOf(p, test)).status).toBe(404);
    });

    it("a lobby whose settings were left (no sign of life for 3 minutes) ends, its invitations with it", async () => {
        const a = await admin("TestAdmin");
        const p = await registerPlayer("Joueuse");
        await online(p);
        const test = await createTest(a);
        expect((await api("POST", `${V}/admin/raid-tests/${test}/invitations`, { token: a.token, body: { player_id: p.id } })).status).toBe(201);
        // Polled (its settings open): still there.
        await env.DB.prepare("UPDATE raid_tests SET active_at = ?2 WHERE id = ?1").bind(test, new Date(Date.now() - LOBBY_IDLE_MS + 30_000).toISOString()).run();
        expect((await api("GET", `${V}/admin/raid-tests/${test}`, { token: a.token })).body.data.test.status).toBe("open");
        // Left alone 3 minutes: ended for its invited player too.
        await env.DB.prepare("UPDATE raid_tests SET active_at = ?2 WHERE id = ?1").bind(test, new Date(Date.now() - LOBBY_IDLE_MS - 1000).toISOString()).run();
        const got = await api("GET", `${V}/raid-tests/invitations`, { token: p.token });
        expect(got.status).toBe(200);
        expect((await api("POST", `${V}/raid-tests/${test}/accept`, { token: p.token, body: { fingerprint: FP } })).body.error.code).toBe("RAID_TEST_ENDED");
    });

    it("a player accepting after the launch waits for the next one; « Relancer avec » seats them, everyone from step 0", async () => {
        const a = await admin("TestAdmin");
        const p = await registerPlayer("Joueuse");
        await online(p);
        const test = await createTest(a);
        const ga = await launchAndStart(a, test);
        await play([ga], 0, 150, ga);
        expect((await api("POST", `${V}/admin/raid-tests/${test}/invitations`, { token: a.token, body: { player_id: p.id } })).status).toBe(201);
        expect((await api("POST", `${V}/raid-tests/${test}/accept`, { token: p.token, body: { fingerprint: FP } })).body.data.test.started).toBe(true);
        const gp = await connect(p, test);
        gp.send(hello());
        await until(() => gp.seat() === WAITING_SEAT);
        await until(() => ((ga.lobby().waiting as { name: string }[] | undefined) ?? []).length === 1);
        expect(gp.of(Msg.Frames)).toHaveLength(0); // never the history
        // Only the administrator relaunches (a waiting game's message is never a step).
        gp.send(Uint8Array.from([Msg.TestRelaunch]));
        await sleep(30);
        expect(ga.of(Msg.Go)).toHaveLength(1);
        const old = ga.attempt();
        ga.send(Uint8Array.from([Msg.TestRelaunch]));
        await until(() => gp.seat() === 1 && gp.of(Msg.Go).length === 1 && ga.of(Msg.Go).length === 2);
        expect(ga.attempt()).not.toBe(old);
        expect(gp.attempt()).toBe(ga.attempt());
        await play([ga, gp], 0, 60, ga);
        await until(() => gp.count() >= 40);
        expect(gp.firsts()[0]).toBe(0);
    });

    it("a game that lost its link comes back with the world it kept: only the steps from it, never the history", async () => {
        const a = await admin("TestAdmin");
        const p = await registerPlayer("Joueuse");
        await online(p);
        const { test, gp } = await lobbyWith(a, p);
        const ga = await launchAndStart(a, test);
        await until(() => gp.of(Msg.Go).length === 1);
        await play([ga, gp], 0, 200, ga);
        await until(() => gp.count() >= 150);
        const kept = gp.count();
        const attempt = gp.attempt();
        gp.ws.close();
        await play([ga], 200, 320, ga);
        // Back with its kept world: RESUME before GO, then the frames from its step only.
        const back = await connect(p, test);
        back.send(helloResume(kept, kept + 5, attempt));
        await until(() => back.of(Msg.Resume).length === 1 && back.of(Msg.Frames).length >= 1);
        const resume = back.of(Msg.Resume)[0]!;
        expect(new DataView(resume.buffer, resume.byteOffset).getUint32(1, true)).toBe(kept);
        expect(back.firsts()[0]).toBe(kept);
        expect(Math.min(...back.firsts())).toBe(kept);
        back.send(Uint8Array.from([Msg.CatchupDone, ...u32(back.count())]));
        await until(() => back.of(Msg.Rejoin).length >= 1);
        // A step not given yet, or another attempt: refused, never the history instead. Without a kept world: waiting.
        back.ws.close();
        await sleep(30);
        const wrong = await connect(p, test);
        wrong.send(helloResume(kept, kept + 5, "00000000-0000-4000-8000-000000000000"));
        await until(() => wrong.endReason() === EndReason.NoResume);
        expect(wrong.of(Msg.Frames)).toHaveLength(0);
        const closed = await connect(p, test);
        closed.send(hello());
        await until(() => closed.seat() === WAITING_SEAT);
        expect(closed.of(Msg.Frames)).toHaveLength(0);
    });
});
