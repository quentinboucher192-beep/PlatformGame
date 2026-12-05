// The registration of a release's levels (src/levelRegistration.mjs: scripts/levels-migration.mjs and
// POST /admin/levels) and migration 0269. 2.112 changed the generation of the fingerprints; on staging,
// an administrator's revisions of 2.46 (the entity ash_wing) had taken the revision numbers the files of
// 2.112 carry for seven levels: migration 0259 skipped their rows (ON CONFLICT on the number), the
// server kept the old revisions as current, which no game of 2.112 or later can play (their file prints
// differently there): every game played its own file, unknown to the server — « Version du niveau
// différente de celle du serveur », no record, no verification race on L'Arène des Échos.
// A revision is its content hash: the release's content gets the next free number, becomes current,
// and is found by its hash whatever the number of the file.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { levelRegistrationSql, versionKey, versionKeySql } from "../src/levelRegistration.mjs";
import { api, registerPlayer, seedAll, submission } from "./helpers";

const V = "/api/v1";
const MIGRATION = "0269_levels_2_120_0.sql";

beforeEach(seedAll);

/** The seven levels as staging had them (GET /meta, /campaign/revisions, /leaderboards?level_version=). */
const STAGING = [
    { id: "aethra_03", planet: "aethra", file: 9, online: [9, 10], current: "a43c835a9a45b184bfa2b4a409db88f7cac83f08c43c1556ad8b7be1e2bed73a", h: "a57b516056fc280b3c98961669208cb57d66ca9e52c728c4e060dcf246994b6a", next: 11 },
    { id: "noyau_01", planet: "noyau", file: 10, online: [10, 11], current: "500814577628713803118bffd14b10d2cb36be0cc3bb643bc9d64f3d87272c00", h: "c85ef3463967d9352b0ede01517f0f85eddd3e90773718adbfae95d384b63f59", next: 12 },
    { id: "noyau_02", planet: "noyau", file: 9, online: [9, 10, 11], current: "0974b02bed85887c35dc8cc37ba129e1b9f9b142862c20ced6ceeeb3459ee81b", h: "58455b51f5d87d7390c18b6fdbe963e73bf36e80a7aa3397184aedb64e4a51f1", next: 12 },
    { id: "pyralis_01", planet: "pyralis", file: 9, online: [9, 10], current: "260c70789e164fea20e037844d972fb3b2472f53423d14a66ec4b86de8e0ea39", h: "26be39300b7f912a72d837040bb16c6c74b1252a3d5f1af7e73d3d3854ebf18a", next: 11 },
    { id: "pyralis_02", planet: "pyralis", file: 9, online: [9, 10], current: "2a90c7d98db80279d06d65c30569370f7cb4d170233924657124a1768cb8bc70", h: "4fbb15147374200c7a100e8deee1579312cb930439f7222424751027953f9110", next: 11 },
    { id: "pyralis_03", planet: "pyralis", file: 9, online: [9, 10], current: "680113bd2b1878dc7f9be821884ca26fd8347e5873e27308027f8a111663bcee", h: "0765555e9c25fe87d05ebba8b04764673ce275676261d4dc711622b7cd8a32c4", next: 11 },
    { id: "pyralis_04", planet: "pyralis", file: 9, online: [9, 10], current: "1c54300790f22150aa8cca7953cb96763d978b89da263c0dbd41c970fec84726", h: "8a1e7e609066837f14bd0889f148d8cf787edee7ba107782388a6d532a2bdbe5", next: 11 },
] as const;

/** A fake fingerprint for revision `v` of a level (distinct per revision). */
const fake = (v: number) => v.toString(16).padStart(64, "e");

function versionRow(levelId: string, version: number, hash: string, status: string, minGame: string) {
    return env.DB.prepare(
        `INSERT INTO level_versions (level_id, version, content_hash, compatibility_status, min_game_version, total_collectibles,
           total_enemies, time_limit_ms, min_time_ms, bounds_w, bounds_h, spawn_x, spawn_y, exit_x, exit_y, exit_w, exit_h, created_at)
         VALUES (?1, ?2, ?3, ?4, ?5, 50, 24, 1410000, 50000, 7200, 896, 64, 600, 7000, 600, 64, 96, '2026-11-01T00:00:00.000Z')`,
    ).bind(levelId, version, hash, status, minGame);
}

function onlineFile(levelId: string, version: number, hash: string) {
    return env.DB.prepare(
        `INSERT INTO campaign_level_files (level_id, version, content_hash, file_key, file_sha256, file_size, published_by_username, published_at)
         VALUES (?1, ?2, ?3, ?4, ?5, 1000, 'Admin', '2026-11-05T00:00:00.000Z')`,
    ).bind(levelId, version, hash, `campaign/${levelId}/${version}-x.json`, "f".repeat(64));
}

/** Staging before the fix: the releases up to the number below the file's, then the administrator's revisions of 2.46. */
async function stagingState(): Promise<void> {
    const stmts = [];
    for (const l of STAGING) {
        const top = l.online[l.online.length - 1]!;
        stmts.push(
            env.DB.prepare("INSERT INTO levels VALUES (?1, ?2, ?3, ?3, 1, ?4, ?5, 1)").bind(l.id, l.id, l.planet, top, l.current),
            versionRow(l.id, l.file - 1, fake(l.file - 1), "legacy", "2.58.0"),
        );
        for (const v of l.online) {
            const hash = v === top ? l.current : fake(v);
            stmts.push(versionRow(l.id, v, hash, v === top ? "active" : "legacy", "2.46.0"), onlineFile(l.id, v, hash));
        }
    }
    await env.DB.batch(stmts);
}

async function migration(name: string, only?: string): Promise<string[]> {
    const m = env.TEST_MIGRATIONS.find((x) => x.name === name);
    expect(m, name).toBeDefined();
    return m!.queries.filter((q) => !only || q.includes(`'${only}'`));
}

async function run(queries: string[]): Promise<void> {
    for (const q of queries) await env.DB.prepare(q).run();
}

/** Everything a registration may change, to compare two states. */
async function snapshot() {
    const [levels, versions] = await Promise.all([
        env.DB.prepare("SELECT * FROM levels ORDER BY id").all(),
        env.DB.prepare("SELECT level_id, version, content_hash, compatibility_status, min_game_version, race FROM level_versions ORDER BY level_id, version").all(),
    ]);
    return { levels: levels.results, versions: versions.results };
}

const versionOf = (levelId: string, hash: string) =>
    env.DB.prepare("SELECT version, compatibility_status, min_game_version, race FROM level_versions WHERE level_id = ?1 AND content_hash = ?2")
        .bind(levelId, hash)
        .first<{ version: number; compatibility_status: string; min_game_version: string; race: string | null }>();
const levelOf = (levelId: string) =>
    env.DB.prepare("SELECT current_version, content_hash FROM levels WHERE id = ?1").bind(levelId).first<{ current_version: number; content_hash: string }>();

describe("migration 0269: the levels of 2.112 to 2.120 that staging had left unregistered", () => {
    it("0259 alone could not register them: their numbers were the administrator's", async () => {
        await stagingState();
        await run(await migration("0259_levels_2_112_0.sql", "aethra_03"));
        expect(await versionOf("aethra_03", STAGING[0].h)).toBeNull();
        expect(await levelOf("aethra_03")).toEqual({ current_version: 10, content_hash: STAGING[0].current });
    });

    it("gives each one a new current revision, the fingerprint of the file every game of 2.112 to 2.120 plays", async () => {
        await stagingState();
        await run(await migration(MIGRATION));
        for (const l of STAGING) {
            const row = await versionOf(l.id, l.h);
            expect(row, l.id).toMatchObject({ version: l.next, compatibility_status: "active", min_game_version: "2.112.0" });
            expect(await levelOf(l.id)).toEqual({ current_version: l.next, content_hash: l.h });
            // The administrator's revisions stay, archived (never modified, never mixed): legacy.
            const others = await env.DB.prepare("SELECT version, content_hash, compatibility_status FROM level_versions WHERE level_id = ?1 AND content_hash <> ?2")
                .bind(l.id, l.h)
                .all<{ version: number; content_hash: string; compatibility_status: string }>();
            expect(others.results.length).toBe(l.online.length + 1);
            for (const o of others.results) expect(o.compatibility_status, `${l.id} ${o.version}`).toBe("legacy");
            expect(await versionOf(l.id, l.current)).toMatchObject({ version: l.online[l.online.length - 1] });
        }
        // New boards: nothing carried over from the revisions of the old generation.
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM campaign_board_links").first<{ n: number }>())!.n).toBe(0);
        // L'Arène des Échos keeps its verification race; the other six are not EXTRÊME.
        expect(JSON.parse((await versionOf("noyau_01", STAGING[1].h))!.race!).bosses).toHaveLength(16);
        for (const l of STAGING.slice(2)) expect((await versionOf(l.id, l.h))!.race).toBeNull();
    });

    it("what the games read afterwards: the server's revision is the one they play", async () => {
        await stagingState();
        await run(await migration(MIGRATION));
        const meta = await api("GET", `${V}/meta`);
        for (const l of STAGING) expect(meta.body.data.levels.find((m: any) => m.id === l.id), l.id).toMatchObject({ version: l.next, content_hash: l.h });
        // No file to download: the game plays the one it carries (its fingerprint is the server's).
        const manifest = await api("GET", `${V}/campaign/revisions`);
        for (const l of STAGING)
            expect(manifest.body.data.levels.find((m: any) => m.level_id === l.id), l.id).toMatchObject({
                version: l.next,
                content_hash: l.h,
                max_version: l.next,
                file: null,
                kept_hashes: [],
            });
        // CLASSEMENTS › NIVEAU, read with the game's fingerprint.
        const board = await api("GET", `${V}/leaderboards/level/aethra_03?level_hash=${STAGING[0].h}`);
        expect(board.status).toBe(200);
        expect(board.body.data.board).toMatchObject({ version: 11, is_current: true, compatibility_status: "active" });
        // « Course à la vérification » of L'Arène des Échos, solo and Duo, as the game asks for it.
        const race = await api("GET", `${V}/races/board?kind=official&level_id=noyau_01&level_hash=${STAGING[1].h}`);
        expect(race.status).toBe(200);
        expect(race.body.data.race).toMatchObject({ level_id: "noyau_01", version: 12 });
        const duo = await api("GET", `${V}/coop/board?size=2&kind=official&level_id=noyau_01&level_hash=${STAGING[1].h}`);
        expect(duo.status).toBe(200);
        // Without a fingerprint: the current revision's race.
        expect((await api("GET", `${V}/races/board?kind=official&level_id=noyau_01`)).body.data.race.version).toBe(12);
        // A record of the game (its file still says revision 9) is accepted on that revision.
        const p = await registerPlayer("Nova");
        const sub = await api("POST", `${V}/records/submit`, {
            token: p.token,
            body: submission({ level_id: "aethra_03", level_version: 9, level_hash: STAGING[0].h, total_collectibles: 50, collectibles: 10, game_version: "2.120.0" }),
        });
        expect(sub.status).toBe(201);
        expect(sub.body.data.record).toMatchObject({ level_version: 11, level_hash: STAGING[0].h });
        const run2 = await api("POST", `${V}/races/runs`, {
            token: p.token,
            body: { kind: "official", level_id: "noyau_01", level_hash: STAGING[1].h, attempt_id: "attempt-0269", time_ms: 1000, finished: false, bosses: [0], waves: [] },
        });
        expect(run2.status).toBe(201);
    });

    it("applied once more, it changes nothing; it never undoes a later revision of an administrator", async () => {
        await stagingState();
        await run(await migration(MIGRATION));
        const once = await snapshot();
        await run(await migration(MIGRATION));
        expect(await snapshot()).toEqual(once);
        // An administrator then publishes revision 12 of aethra_03 with a game of 2.120: it stays current.
        await env.DB.batch([
            versionRow("aethra_03", 12, fake(12), "active", "2.120.0"),
            onlineFile("aethra_03", 12, fake(12)),
            env.DB.prepare("UPDATE level_versions SET compatibility_status = 'legacy' WHERE level_id = 'aethra_03' AND version = 11"),
            env.DB.prepare("UPDATE levels SET current_version = 12, content_hash = ?1 WHERE id = 'aethra_03'").bind(fake(12)),
        ]);
        const later = await snapshot();
        await run(await migration(MIGRATION));
        expect(await snapshot()).toEqual(later);
    });

    it("a database where 0259 had registered them (no revision of an administrator) is left as it was", async () => {
        await env.DB.batch(STAGING.map((l) => env.DB.prepare("INSERT INTO levels VALUES (?1, ?1, ?2, ?2, 1, 1, ?3, 1)").bind(l.id, l.planet, fake(1))));
        await env.DB.batch(STAGING.map((l) => versionRow(l.id, 1, fake(1), "active", "2.20.0")));
        for (const l of STAGING) await run(await migration("0259_levels_2_112_0.sql", l.id));
        const before = await snapshot();
        for (const l of STAGING) expect(await levelOf(l.id)).toEqual({ current_version: l.file, content_hash: l.h });
        await run(await migration(MIGRATION));
        expect(await snapshot()).toEqual(before);
    });

    it("a row of 2.112 left below a revision of the old generation becomes current", async () => {
        // The content was registered (revision 13, say), but an administrator's revision of 2.46 is
        // current above it: no game of 2.112 or later can play that one.
        await stagingState();
        const l = STAGING[0];
        await env.DB.batch([
            versionRow(l.id, 11, l.h, "active", "2.112.0"),
            versionRow(l.id, 12, fake(12), "active", "2.46.0"),
            onlineFile(l.id, 12, fake(12)),
            env.DB.prepare("UPDATE levels SET current_version = 12, content_hash = ?1 WHERE id = ?2").bind(fake(12), l.id),
        ]);
        await run(await migration(MIGRATION, l.id));
        expect(await levelOf(l.id)).toEqual({ current_version: 11, content_hash: l.h });
        expect(await versionOf(l.id, fake(12))).toMatchObject({ compatibility_status: "legacy" });
    });
});

// ---------------------------------------------------------------- the rules, on any level

const NOW = "2026-12-05T00:00:00.000Z";
const entry = (overrides: Record<string, unknown> = {}) =>
    ({
        id: "new_01", name: "Nouveau", planet_id: "testworld", planet_name: "Monde test", order: 3, version: 5,
        content_hash: "5".repeat(64), total_collectibles: 5, total_enemies: 2, time_limit_ms: 600000, min_time_ms: 20000,
        bounds: [4000, 1000], spawn: [100, 800], exit: [3800, 700, 40, 64], ...overrides,
    }) as any;
const register = (l: any, rankingSince: string | null = "2.112.0", kept: string[] = []) =>
    run(levelRegistrationSql(l, { gameVersion: "2.120.0", rankingSince, kept, now: NOW }));

describe("registration of a release's levels (levels-migration.mjs, POST /admin/levels)", () => {
    it("orders the versions of the game in SQL as in JavaScript", async () => {
        for (const [a, b] of [["2.46.0", "2.112.0"], ["2.9.9", "2.10.0"], ["2.112.0", "2.112.1"], ["1.999.9999", "2.0.0"]]) {
            expect(versionKey(a!)).toBeLessThan(versionKey(b!));
            const row = await env.DB.prepare(`SELECT ${versionKeySql("?1")} AS a, ${versionKeySql("?2")} AS b`).bind(a, b).first<{ a: number; b: number }>();
            expect(row).toEqual({ a: versionKey(a!), b: versionKey(b!) });
        }
    });

    it("a new level and a new revision: the file's number, current; again: nothing changes", async () => {
        await register(entry());
        expect(await levelOf("new_01")).toEqual({ current_version: 5, content_hash: "5".repeat(64) });
        const once = await snapshot();
        await register(entry());
        expect(await snapshot()).toEqual(once);
        await register(entry({ version: 6, content_hash: "6".repeat(64) }));
        expect(await levelOf("new_01")).toEqual({ current_version: 6, content_hash: "6".repeat(64) });
        expect(await versionOf("new_01", "5".repeat(64))).toMatchObject({ version: 5, compatibility_status: "legacy" });
    });

    it("a number taken by an administrator's revision: the next free one, current", async () => {
        await register(entry());
        // Revisions 6 and 7 published online (an entity's revision), current 7.
        await env.DB.batch([
            versionRow("new_01", 6, fake(6), "legacy", "2.120.0"),
            versionRow("new_01", 7, fake(7), "active", "2.120.0"),
            onlineFile("new_01", 6, fake(6)),
            onlineFile("new_01", 7, fake(7)),
            env.DB.prepare("UPDATE level_versions SET compatibility_status = 'legacy' WHERE level_id = 'new_01' AND version = 5"),
            env.DB.prepare("UPDATE levels SET current_version = 7, content_hash = ?1 WHERE id = 'new_01'").bind(fake(7)),
        ]);
        // The next release regenerated the level as revision 6 (it did not know the server's numbers).
        await register(entry({ version: 6, content_hash: "6".repeat(64) }));
        expect(await versionOf("new_01", "6".repeat(64))).toMatchObject({ version: 8, compatibility_status: "active" });
        expect(await levelOf("new_01")).toEqual({ current_version: 8, content_hash: "6".repeat(64) });
        expect(await versionOf("new_01", fake(7))).toMatchObject({ version: 7, compatibility_status: "legacy" });
    });

    it("an administrator's revision on top of an unchanged level of the same generation stays current", async () => {
        await register(entry());
        await env.DB.batch([
            versionRow("new_01", 6, fake(6), "active", "2.115.0"),
            onlineFile("new_01", 6, fake(6)),
            env.DB.prepare("UPDATE level_versions SET compatibility_status = 'legacy' WHERE level_id = 'new_01' AND version = 5"),
            env.DB.prepare("UPDATE levels SET current_version = 6, content_hash = ?1 WHERE id = 'new_01'").bind(fake(6)),
        ]);
        const before = await snapshot();
        await register(entry());
        expect(await snapshot()).toEqual(before);
    });

    it("a current revision of an older generation is replaced by the release's (with ranking_since only)", async () => {
        await register(entry());
        await env.DB.batch([
            versionRow("new_01", 6, fake(6), "active", "2.46.0"),
            onlineFile("new_01", 6, fake(6)),
            env.DB.prepare("UPDATE level_versions SET compatibility_status = 'legacy' WHERE level_id = 'new_01' AND version = 5"),
            env.DB.prepare("UPDATE levels SET current_version = 6, content_hash = ?1 WHERE id = 'new_01'").bind(fake(6)),
        ]);
        await register(entry(), null);
        expect(await levelOf("new_01")).toEqual({ current_version: 6, content_hash: fake(6) });
        await register(entry());
        expect(await levelOf("new_01")).toEqual({ current_version: 5, content_hash: "5".repeat(64) });
        expect(await versionOf("new_01", "5".repeat(64))).toMatchObject({ compatibility_status: "active" });
        expect(await versionOf("new_01", fake(6))).toMatchObject({ compatibility_status: "legacy" });
    });

    it("a disabled revision never becomes current again", async () => {
        await register(entry());
        await env.DB.batch([
            versionRow("new_01", 6, fake(6), "active", "2.46.0"),
            env.DB.prepare("UPDATE level_versions SET compatibility_status = 'disabled' WHERE level_id = 'new_01' AND version = 5"),
            env.DB.prepare("UPDATE levels SET current_version = 6, content_hash = ?1 WHERE id = 'new_01'").bind(fake(6)),
        ]);
        await register(entry());
        expect(await levelOf("new_01")).toEqual({ current_version: 6, content_hash: fake(6) });
    });

    it("the race layout and the records kept follow the fingerprint", async () => {
        const race = { route: [[0, 0], [100, 0]], bosses: [], ambushes: [] };
        await register(entry());
        await env.DB.batch([
            versionRow("new_01", 6, fake(6), "legacy", "2.120.0"),
            onlineFile("new_01", 6, fake(6)),
        ]);
        await register(entry({ version: 6, content_hash: "6".repeat(64), race }), "2.112.0", ["5".repeat(64)]);
        const row = await versionOf("new_01", "6".repeat(64));
        expect(row).toMatchObject({ version: 7 });
        expect(JSON.parse(row!.race!)).toEqual(race);
        const links = await env.DB.prepare("SELECT to_hash, from_hash FROM campaign_board_links WHERE level_id = 'new_01'").all();
        expect(links.results).toEqual([{ to_hash: "6".repeat(64), from_hash: "5".repeat(64) }]);
    });
});

describe("records of a revision registered under another number than its file's", () => {
    async function renumbered(): Promise<void> {
        // test_01: revision 2 published online (with a game of 2.46), then the release's file
        // revision 2 registered as 3.
        await env.DB.batch([
            versionRow("test_01", 2, fake(2), "legacy", "2.46.0"),
            onlineFile("test_01", 2, fake(2)),
        ]);
        await register(entry({ id: "test_01", name: "Niveau test", planet_name: "Monde test", order: 1, version: 2, content_hash: "9".repeat(64), total_collectibles: 10 }));
    }

    it("are found by their fingerprint", async () => {
        await renumbered();
        expect(await levelOf("test_01")).toEqual({ current_version: 3, content_hash: "9".repeat(64) });
        const p = await registerPlayer("Nova");
        const res = await api("POST", `${V}/records/submit`, { token: p.token, body: submission({ level_version: 2, level_hash: "9".repeat(64), game_version: "2.120.0" }) });
        expect(res.status).toBe(201);
        expect(res.body.data.record.level_version).toBe(3);
        // The fingerprint of the replaced revision: retired, whatever number the game gives.
        const old = await api("POST", `${V}/records/submit`, { token: p.token, body: submission({ level_version: 1 }) });
        expect(old.body.error.code).toBe("LEVEL_VERSION_RETIRED");
    });

    it("a release not registered yet whose number an administrator's revision holds is pending, not refused", async () => {
        await env.DB.batch([versionRow("test_01", 2, fake(2), "active", "2.46.0"), onlineFile("test_01", 2, fake(2))]);
        const p = await registerPlayer("Nova");
        const pending = await api("POST", `${V}/records/submit`, {
            token: p.token,
            body: submission({ level_version: 2, level_hash: "9".repeat(64), game_version: "2.120.0" }),
        });
        expect(pending.body.error.code).toBe("LEVEL_VERSION_PENDING");
        // The same game as the administrator's, or a release's number with another content: refused.
        const same = await api("POST", `${V}/records/submit`, { token: p.token, body: submission({ level_version: 2, level_hash: "9".repeat(64), game_version: "2.46.0" }) });
        expect(same.body.error.code).toBe("LEVEL_VERSION_MISMATCH");
        const modified = await api("POST", `${V}/records/submit`, { token: p.token, body: submission({ level_version: 1, level_hash: "9".repeat(64), game_version: "2.120.0" }) });
        expect(modified.body.error.code).toBe("LEVEL_VERSION_MISMATCH");
    });
});
