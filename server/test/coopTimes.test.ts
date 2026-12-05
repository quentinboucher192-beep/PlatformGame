// 2.121 (coopTimes.ts, docs/COOP.md § 13): the Duo and Trio TIME boards of the levels that are not EXTRÊME.
// A team that finished such a level is ranked by its time once its team replay is verified (every
// player's trajectory and inputs, the version of the level, the time against the replay and the level's
// limits; online, the inputs the relay gave) and every player confirmed it with their own account. Duo and
// Trio never mix, nor with solo; a team is its exact players; records of other versions never mix; the
// EXTRÊME levels keep their progression boards.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { COOP_SIMULATION_VERSION, teamInputsHash } from "../src/coopRace";
import { inflateContainer, parseReplay } from "../src/replay";
import { EXIT, LEVEL_HASH, LEVEL_HASH_V2, SPAWN, api, buildReplay, publishV2, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { LH, LH2, octet, publish } from "./publish";

beforeEach(seedAll);

const V = "/api/v1";

async function inflate(data: Uint8Array): Promise<Uint8Array> {
    const stream = new Blob([data.subarray(8)]).stream().pipeThrough(new DecompressionStream("deflate"));
    return new Uint8Array(await new Response(stream).arrayBuffer());
}
async function deflate(data: Uint8Array): Promise<Uint8Array> {
    const stream = new Blob([data]).stream().pipeThrough(new CompressionStream("deflate"));
    return new Uint8Array(await new Response(stream).arrayBuffer());
}

interface Mate {
    /** Its trajectory (else along the route to the exit, beside player 1). */
    path?: (i: number, n: number) => { x: number; y: number };
    events?: { frame: number; type: number; arg: number; value: number }[];
}

interface Spec {
    levelId?: string;
    levelHash?: string;
    attemptId: string;
    durationMs: number;
    finished?: boolean;
    mates: Mate[];
    coopVersion?: number;
    revives?: number;
    leadEvents?: { frame: number; type: number; arg: number; value: number }[];
}

const along = (i: number, n: number) => ({ x: SPAWN.x + ((EXIT.x + 10 - SPAWN.x) * i) / (n - 1), y: SPAWN.y + ((EXIT.y + 40 - SPAWN.y) * i) / (n - 1) });

/** A team replay (format 5) as the game writes it: player 1 (buildReplay), then the others. */
async function teamReplay(s: Spec): Promise<Uint8Array> {
    const solo = await buildReplay({
        levelId: s.levelId ?? "test_01",
        levelHash: s.levelHash ?? LEVEL_HASH,
        attemptId: s.attemptId,
        durationMs: s.durationMs,
        collectibles: 0,
        finish: s.finished !== false,
        extraEvents: s.leadEvents,
        inputFormat: 3,
        exact: true,
    });
    const raw = await inflate(solo);
    const view = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
    const frames = view.getUint32(8, true);
    const levelLen = raw[68]!;
    const gvLen = raw[69 + levelLen]!;
    const eventsAt = 70 + levelLen + gvLen + frames * 12;
    const inputAt = eventsAt + view.getUint32(16, true) * 8;
    const ticks = view.getUint32(inputAt + 12, true);
    const bytes: number[] = [];
    const u8 = (v: number) => bytes.push(v & 255);
    const u16 = (v: number) => (u8(v), u8(v >>> 8));
    const u32 = (v: number) => {
        for (let i = 0; i < 4; ++i) u8(v >>> (8 * i));
    };
    const f32 = (v: number) => {
        for (const x of new Uint8Array(new Float32Array([v]).buffer)) u8(x);
    };
    u8(1 + s.mates.length);
    u16(s.coopVersion ?? COOP_SIMULATION_VERSION);
    u8(0);
    u8(s.revives ?? 0);
    for (const m of s.mates) {
        u32(frames);
        const ev = m.events ?? [];
        u32(ev.length);
        const path = m.path ?? along;
        for (let i = 0; i < frames; ++i) {
            const p = path(i, frames);
            f32(p.x + 14);
            f32(p.y);
            u8(1);
            u8(2);
            u8(10);
            u8(0);
        }
        for (const e of ev) {
            u32(e.frame);
            u8(e.type);
            u8(e.arg);
            u16(e.value);
        }
        const runs: number[] = [];
        for (let left = ticks; left > 0; left -= Math.min(left, 1000)) runs.push(Math.min(left, 1000));
        u32(runs.length);
        for (const r of runs) {
            u16(r);
            u32(2);
            u32(0);
            u32(0);
            u8(127);
            u8(0);
            u8(0);
            u8(0);
        }
    }
    const full = new Uint8Array(raw.length + bytes.length);
    full.set(raw, 0);
    full.set(bytes, raw.length);
    new DataView(full.buffer).setUint16(4, 5, true);
    const body = await deflate(full);
    const out = new Uint8Array(8 + body.length);
    out.set(new TextEncoder().encode("CPRZ"), 0);
    new DataView(out.buffer).setUint32(4, full.length, true);
    out.set(body, 8);
    return out;
}

interface Attempt {
    kind?: "official" | "community";
    levelId?: string;
    levelHash?: string;
    version?: number;
    timeMs?: number;
    mode?: "lan" | "online" | "same_pc";
    confirm?: boolean;
    replay?: Partial<Spec>;
}

/** Declares a team's time, sends its replay; every other player confirms it (unless told not to). */
async function teamTime(team: TestPlayer[], o: Attempt = {}) {
    const attemptId = crypto.randomUUID();
    const timeMs = o.timeMs ?? 45000;
    const kind = o.kind ?? "official";
    const sub = await api("POST", `${V}/coop/times`, {
        token: team[0]!.token,
        body: {
            kind,
            level_id: o.levelId ?? "test_01",
            ...(kind === "official" ? { level_hash: o.levelHash ?? LEVEL_HASH } : { version: o.version ?? 1 }),
            attempt_id: attemptId,
            time_ms: timeMs,
            mode: o.mode ?? "lan",
            players: team.map((p) => p.id),
        },
    });
    expect(sub.status, JSON.stringify(sub.body)).toBe(201);
    const replay = await teamReplay({ attemptId, durationMs: timeMs, mates: team.slice(1).map(() => ({})), ...o.replay });
    const r = await api("PUT", sub.body.data.upload, { token: team[0]!.token, raw: replay, headers: octet });
    expect(r.status, JSON.stringify(r.body)).toBe(200);
    if (o.confirm !== false)
        for (const p of team.slice(1)) expect((await api("POST", `${V}/coop/attempts/${attemptId}/confirm`, { token: p.token })).status).toBe(200);
    return { attemptId, run: r.body.data.run, replay };
}

const board = (size: number, q = "kind=official&level_id=test_01", token?: string) => api("GET", `${V}/coop/times/board?${q}&size=${size}`, { token });
const names = (rows: { players: { username: string }[] }[]) => rows.map((r) => r.players.map((p) => p.username).join("+"));

describe("2.121: Duo and Trio time boards", () => {
    it("ranks a verified team once every player confirmed, by time; Duo, Trio and solo never mix", async () => {
        const [nova, lyra, orion] = await Promise.all(["Nova", "Lyra", "Orion"].map((n) => registerPlayer(n)));
        const { attemptId, run } = await teamTime([nova!, lyra!], { confirm: false });
        expect(run.status, run.reasons.join(", ")).toBe("VERIFIED");
        // Not ranked before Lyra confirmed with her own account; Nova sees it waiting.
        expect((await board(2)).body.data.ranking).toHaveLength(0);
        const waiting = await board(2, "kind=official&level_id=test_01", nova!.token);
        expect(waiting.status, JSON.stringify(waiting.body)).toBe(200);
        expect(waiting.body.data.my_pending).toBe(1);
        await api("POST", `${V}/coop/attempts/${attemptId}/confirm`, { token: lyra!.token });
        const duo = (await board(2, "kind=official&level_id=test_01", lyra!.token)).body.data;
        expect(duo.board).toMatchObject({ kind: "official", level_id: "test_01", level_hash: LEVEL_HASH, title: "Niveau test", size: 2 });
        expect(names(duo.ranking)).toEqual(["Nova+Lyra"]);
        expect(duo.ranking[0]).toMatchObject({ rank: 1, time_ms: 45000, me: true, has_replay: true });
        expect(duo.me).toEqual({ rank: 1, time_ms: 45000 });
        expect(duo.my_pending).toBe(0);
        // Trio: its own board.
        expect((await board(3)).body.data.ranking).toHaveLength(0);
        await teamTime([nova!, lyra!, orion!], { timeMs: 50000 });
        expect(names((await board(3)).body.data.ranking)).toEqual(["Nova+Lyra+Orion"]);
        expect(names((await board(2)).body.data.ranking)).toEqual(["Nova+Lyra"]);
        // Solo knows nothing of them.
        const solo = await api("GET", `${V}/leaderboards/level/test_01`);
        expect(solo.body.data.entries).toHaveLength(0);
        // The replay of a ranked time: anyone.
        const rep = await api("GET", `${V}/coop/times/${duo.ranking[0].run_id}/replay`);
        expect(rep.status).toBe(200);
    });

    it("keeps each team's best time; a team is its exact players; ties go to the earliest", async () => {
        const [a, b, c] = await Promise.all(["Aaa", "Bbb", "Ccc"].map((n) => registerPlayer(n)));
        await teamTime([a!, b!], { timeMs: 60000 });
        await teamTime([b!, a!], { timeMs: 48000 }); // the same team, seats swapped: its best
        await teamTime([a!, c!], { timeMs: 52000 }); // another team
        const duo = (await board(2)).body.data.ranking;
        expect(duo.map((r: { time_ms: number }) => r.time_ms)).toEqual([48000, 52000]);
        expect(names(duo)).toEqual(["Bbb+Aaa", "Aaa+Ccc"]);
    });

    it("refuses what the replay does not prove", async () => {
        const [nova, lyra] = await Promise.all(["Nova", "Lyra"].map((n) => registerPlayer(n)));
        const team = [nova!, lyra!];
        const reasons = async (o: Attempt) => {
            const { run } = await teamTime(team, o);
            expect(run.status).toBe("REJECTED");
            return (run.reasons as string[]).join(" | ");
        };
        // Not finished.
        expect(await reasons({ replay: { finished: false } })).toContain("fin du niveau absente");
        // Under the level's minimum (30 s).
        expect(await reasons({ timeMs: 20000 })).toContain("temps impossible");
        // A time that is not the replay's.
        expect(await reasons({ replay: { durationMs: 41000 } })).toContain("durée du replay différente");
        // Another version of the level, other team rules.
        expect(await reasons({ replay: { levelHash: LEVEL_HASH_V2 } })).toContain("version de niveau différente");
        expect(await reasons({ replay: { coopVersion: COOP_SIMULATION_VERSION - 1 } })).toContain("version des règles de coopération");
        // Rules of cooperation 5 (every heart revived, a tablet that sets only its player aside): an unknown later one refused too.
        expect(COOP_SIMULATION_VERSION).toBe(5);
        expect(await reasons({ replay: { coopVersion: COOP_SIMULATION_VERSION + 1 } })).toContain("version des règles de coopération");
        // A player who jumps across the level without a death, a respawn or a revival.
        const teleport = (i: number, n: number) => (i % 40 === 20 ? { x: 3000, y: 300 } : along(i, n));
        expect(await reasons({ replay: { mates: [{ path: teleport }] } })).toContain("déplacements impossibles (joueur 2)");
        // ... allowed at its deaths and respawns (a checkpoint).
        const back = (i: number, n: number) => (i < 300 ? along(i, n) : i < 320 ? { x: 3000, y: 300 } : along(i, n));
        const ok = await teamTime(team, {
            replay: { mates: [{ path: back, events: [{ frame: 300, type: 3, arg: 0, value: 0 }, { frame: 320, type: 4, arg: 0, value: 0 }] }] },
        });
        expect(ok.run.status, ok.run.reasons.join(", ")).toBe("VERIFIED");
        // A revival the team section does not count.
        expect(await reasons({ replay: { mates: [{ events: [{ frame: 100, type: 3, arg: 0, value: 0 }, { frame: 140, type: 15, arg: 0, value: 0 }] }], revives: 0 } })).toContain(
            "réanimations incohérentes",
        );
        // A solo replay for a team's time.
        const attemptId = crypto.randomUUID();
        const sub = await api("POST", `${V}/coop/times`, {
            token: nova!.token,
            body: { kind: "official", level_id: "test_01", level_hash: LEVEL_HASH, attempt_id: attemptId, time_ms: 45000, mode: "lan", players: [nova!.id, lyra!.id] },
        });
        const solo = await buildReplay({ attemptId, durationMs: 45000, collectibles: 0, inputFormat: 3, exact: true });
        const r = await api("PUT", sub.body.data.upload, { token: nova!.token, raw: solo, headers: octet });
        expect(r.body.data.run.status).toBe("REJECTED");
        expect(r.body.data.run.reasons.join(" ")).toContain("équipe");
        // Nothing of it is ranked.
        expect((await board(2)).body.data.ranking).toHaveLength(1);
    });

    it("refuses the declarations it must: not a member, an EXTRÊME level, a retired version, online without the relay", async () => {
        const [nova, lyra, intrus] = await Promise.all(["Nova", "Lyra", "Intrus"].map((n) => registerPlayer(n)));
        const body = (o: Record<string, unknown> = {}) => ({
            kind: "official",
            level_id: "test_01",
            level_hash: LEVEL_HASH,
            attempt_id: crypto.randomUUID(),
            time_ms: 45000,
            mode: "lan",
            players: [nova!.id, lyra!.id],
            ...o,
        });
        expect((await api("POST", `${V}/coop/times`, { token: intrus!.token, body: body() })).status).toBe(403);
        expect((await api("POST", `${V}/coop/times`, { token: nova!.token, body: body({ players: [nova!.id] }) })).status).toBe(400);
        expect((await api("POST", `${V}/coop/times`, { token: nova!.token, body: body({ mode: "online" }) })).status).toBe(409);
        // A level whose revision is EXTRÊME (a race): its boards are by progression.
        await env.DB.prepare("UPDATE level_versions SET race = '{}' WHERE level_id = 'test_02'").run();
        const ext = await api("POST", `${V}/coop/times`, { token: nova!.token, body: body({ level_id: "test_02", level_hash: "d".repeat(64) }) });
        expect(ext.status).toBe(409);
        expect(ext.body.error.code).toBe("EXTREME_LEVEL");
        expect((await api("GET", `${V}/coop/times/board?kind=official&level_id=test_02&size=2`)).body.error.code).toBe("EXTREME_LEVEL");
        // A ranking switched off; an unknown level.
        expect((await api("POST", `${V}/coop/times`, { token: nova!.token, body: body({ level_id: "locked_01", level_hash: "c".repeat(64) }) })).status).toBe(403);
        expect((await api("POST", `${V}/coop/times`, { token: nova!.token, body: body({ level_id: "nope_01" }) })).status).toBe(404);
        // A new revision: the old one is read, never submitted to; its records never mix with the new one's.
        await teamTime([nova!, lyra!]);
        await publishV2();
        const old = await api("POST", `${V}/coop/times`, { token: nova!.token, body: body() });
        expect(old.body.error.code).toBe("LEVEL_VERSION_RETIRED");
        expect((await board(2)).body.data.ranking).toHaveLength(0); // the current revision
        expect((await board(2, `kind=official&level_id=test_01&level_hash=${LEVEL_HASH}`)).body.data.ranking).toHaveLength(1);
    });

    it("online: the inputs must be those the relay gave, by the players it noted", async () => {
        const [nova, lyra] = await Promise.all(["Nova", "Lyra"].map((n) => registerPlayer(n)));
        const attemptId = crypto.randomUUID();
        const replay = await teamReplay({ attemptId, durationMs: 45000, mates: [{}] });
        const rep = parseReplay(await inflateContainer(replay));
        const session = (players: string[], hash: string | null) =>
            env.DB.prepare(
                `INSERT OR REPLACE INTO coop_sessions (attempt_id, room_id, level_id, level_hash, size, players, ticks, inputs_hash, created_at)
                 VALUES (?1, ?2, 'test_01', ?3, 2, ?4, ?5, ?6, ?7)`,
            )
                .bind(attemptId, crypto.randomUUID(), LEVEL_HASH, JSON.stringify(players), rep.inputs!.ticks, hash, new Date().toISOString())
                .run();
        const declare = () =>
            api("POST", `${V}/coop/times`, {
                token: nova!.token,
                body: { kind: "official", level_id: "test_01", level_hash: LEVEL_HASH, attempt_id: attemptId, time_ms: 45000, mode: "online", players: [nova!.id, lyra!.id] },
            });
        await session([lyra!.id, nova!.id], null);
        expect((await declare()).status).toBe(409); // other seats than the relay's
        await session([nova!.id, lyra!.id], "0".repeat(64));
        const sub = await declare();
        expect(sub.status).toBe(201);
        const bad = await api("PUT", sub.body.data.upload, { token: nova!.token, raw: replay, headers: octet });
        expect(bad.body.data.run.status).toBe("REJECTED");
        expect(bad.body.data.run.reasons.join(" ")).toContain("entrées différentes de celles relayées");
        // The relay's digest: verified.
        const attempt2 = crypto.randomUUID();
        const replay2 = await teamReplay({ attemptId: attempt2, durationMs: 45000, mates: [{}] });
        const rep2 = parseReplay(await inflateContainer(replay2));
        await env.DB.prepare(
            `INSERT INTO coop_sessions (attempt_id, room_id, level_id, level_hash, size, players, ticks, inputs_hash, created_at) VALUES (?1, ?2, 'test_01', ?3, 2, ?4, ?5, ?6, ?7)`,
        )
            .bind(attempt2, crypto.randomUUID(), LEVEL_HASH, JSON.stringify([nova!.id, lyra!.id]), rep2.inputs!.ticks, await teamInputsHash(rep2), new Date().toISOString())
            .run();
        const sub2 = await api("POST", `${V}/coop/times`, {
            token: nova!.token,
            body: { kind: "official", level_id: "test_01", level_hash: LEVEL_HASH, attempt_id: attempt2, time_ms: 45000, mode: "online", players: [nova!.id, lyra!.id] },
        });
        const good = await api("PUT", sub2.body.data.upload, { token: nova!.token, raw: replay2, headers: octet });
        expect(good.body.data.run.status, good.body.data.run.reasons.join(", ")).toBe("VERIFIED");
        // A replay is sent once.
        expect((await api("PUT", sub2.body.data.upload, { token: nova!.token, raw: replay2, headers: octet })).status).toBe(409);
    });

    it("a community level that is not EXTRÊME: a board per version, never mixed", async () => {
        const author = await registerPlayer("Auteur");
        const [nova, lyra] = await Promise.all(["Nova", "Lyra"].map((n) => registerPlayer(n)));
        const level = await publish(author, { title: "Niveau tranquille" });
        const q = (v: number) => `kind=community&level_id=${level.id}&version=${v}`;
        const one = await teamTime([nova!, lyra!], { kind: "community", levelId: level.id, version: 1, replay: { levelId: "mon_niveau", levelHash: LH } });
        expect(one.run.status, one.run.reasons.join(", ")).toBe("VERIFIED");
        expect(names((await board(2, q(1))).body.data.ranking)).toEqual(["Nova+Lyra"]);
        // Version 2: its own board, empty; a replay of version 1 sent for it is refused.
        await publish(author, { communityId: level.id, hash: LH2 });
        expect((await board(2, q(2))).body.data.ranking).toHaveLength(0);
        const wrong = await teamTime([nova!, lyra!], { kind: "community", levelId: level.id, version: 2, replay: { levelId: "mon_niveau", levelHash: LH } });
        expect(wrong.run.status).toBe("REJECTED");
        expect((await board(2, `kind=community&level_id=${level.id}`)).body.data.board.version).toBe(2);
        expect(names((await board(2, q(1))).body.data.ranking)).toEqual(["Nova+Lyra"]);
    });
});
