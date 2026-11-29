// « Supprimer… » (ADMINISTRATION › Ennemis, enemyDeletion.ts): an entity made online deleted by an administrator.
// A tombstone: its revisions and files kept (old level versions, their replays and records still verify), its id
// never taken again, gone from the public manifest (listed as deleted) and from what a definition or a level may
// name. The levels holding it (a campaign level revised online, a community level) get a new version without its
// objects, in one batch, their older versions untouched and their boards new; a file that is not exactly « the
// old one without the entity's objects » is refused, as a list of levels that is not exactly theirs. Never a
// native; never for a player.

import { SELF, env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { toBase64 } from "../src/crypto";
import { EXIT, SPAWN, api, buildReplay, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { PNG, octet, zip } from "./publish";

beforeEach(seedAll);

const V = "/api/v1";
const H = (c: string) => c.repeat(64);

async function makeAdmin(p: TestPlayer): Promise<void> {
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
}

function definition(id: string, extra: Record<string, unknown> = {}): string {
    return JSON.stringify({ format: "cosmic.enemy", id, name: `Entité ${id}`, family: "ground", animation: "animations/glowmite.json", size: [12, 12], hp: 3, movement: "patrol", attacks: [], ...extra }, null, 2) + "\n";
}

async function createEntity(admin: TestPlayer, id: string, extra: Record<string, unknown> = {}) {
    const res = await api("POST", `${V}/admin/enemies`, {
        token: admin.token,
        body: { definition: definition(id, extra), base_revision: 0, origin: "new", game_version: "2.106.0" },
    });
    expect(res.status, JSON.stringify(res.body)).toBe(201);
}

const ENTITY = { id: "e1", type: "enemy", layer: "gameplay", rect: [900, 1000, 24, 24], props: { enemy: "doomed_mob" } };
const ENTITY2 = { id: "e2", type: "enemy", layer: "gameplay", rect: [1400, 1000, 24, 24], props: { enemy: "doomed_mob", patrol: 80 } };
const OTHER = { id: "g1", type: "enemy", layer: "gameplay", rect: [1200, 1000, 24, 24], props: { enemy: "glowmite" } };

/** test_01 as a campaign revision online (planet testworld), its objects given. */
function campaignFile(revision: number, objects: unknown[]): string {
    return JSON.stringify(
        {
            format: "cosmic.level",
            formatVersion: 3,
            id: "test_01",
            name: "Niveau test",
            planet: "testworld",
            bounds: [0, 0, 6000, 1200],
            metadata: { revision },
            objects: [
                { id: "o1", type: "solid", layer: "terrain", rect: [0, 1100, 6000, 100], props: { material: "ruin_stone" } },
                { id: "start", type: "player_start", layer: "gameplay", rect: [80, 1036, 40, 64] },
                { id: "exit", type: "exit", layer: "gameplay", rect: [EXIT.x, EXIT.y, EXIT.w, EXIT.h] },
                ...objects,
            ],
            events: [],
        },
        null,
        1,
    );
}

function manifest(version: number, hash: string) {
    return {
        id: "test_01",
        name: "Niveau test",
        planet_id: "testworld",
        planet_name: "Monde test",
        order: 1,
        version,
        content_hash: hash,
        total_collectibles: 10,
        total_enemies: 20,
        time_limit_ms: 900000,
        min_time_ms: 30000,
        bounds: [6000, 1200],
        spawn: [SPAWN.x, SPAWN.y],
        exit: [EXIT.x, EXIT.y, EXIT.w, EXIT.h],
    };
}

/** A community level's level.json, its objects given. */
function communityLevel(objects: unknown[]): string {
    return JSON.stringify({
        format: "cosmic.level",
        id: "mon_niveau",
        name: "Mon niveau",
        bounds: [0, 0, 6000, 1200],
        timer: { mode: "limited", limit: 600 },
        objects: [
            { id: "o1", type: "player_start", rect: [SPAWN.x - 5, SPAWN.y - 22, 10, 22] },
            { id: "o2", type: "exit", rect: [EXIT.x, EXIT.y, EXIT.w, EXIT.h] },
            { id: "o3", type: "solid", rect: [0, 500, 6000, 100] },
            ...objects,
        ],
    });
}

async function communityPackage(objects: unknown[]) {
    return zip({
        "COSMIC_LEVEL/manifest.json": JSON.stringify({ format: "cosmic.package", levelId: "mon_niveau" }),
        "COSMIC_LEVEL/level.json": communityLevel(objects),
        "COSMIC_LEVEL/metadata/thumbnail.png": PNG,
    });
}

async function publishCommunity(author: TestPlayer, objects: unknown[], hash: string): Promise<string> {
    const start = await api("POST", `${V}/community/levels`, {
        token: author.token,
        body: { title: "La Tour Ardente", description: "", planet: "pyralis", difficulty: 3, level_hash: hash, min_game_version: "2.2.0" },
    });
    expect(start.status).toBe(201);
    const { id, upload } = start.body.data;
    expect((await api("PUT", upload.package, { token: author.token, raw: await communityPackage(objects), headers: octet })).status).toBe(200);
    const replay = await buildReplay({ levelId: "mon_niveau", levelHash: hash, attemptId: crypto.randomUUID(), durationMs: 62000, exact: true });
    const r = await api("PUT", upload.replay, { token: author.token, raw: replay, headers: octet });
    expect(r.body.data.published).toBe(true);
    return id as string;
}

async function remove(admin: TestPlayer, id: string, body: Record<string, unknown>) {
    return api("POST", `${V}/admin/enemies/${id}/delete`, { token: admin.token, body: { confirm: id, game_version: "2.106.0", campaign: [], community: [], ...body } });
}

describe("deleting an entity made online (admin)", () => {
    it("does not exist for a player, and never deletes a native", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        await createEntity(admin, "doomed_mob");
        const p = await registerPlayer("Kestrel");
        expect((await api("GET", `${V}/admin/enemies/doomed_mob/usage`)).status).toBe(401);
        for (const [m, path] of [
            ["GET", `${V}/admin/enemies/doomed_mob/usage`],
            ["POST", `${V}/admin/enemies/doomed_mob/delete`],
        ] as const) {
            const res = await api(m, path, { token: p.token, body: m === "POST" ? { confirm: "doomed_mob", game_version: "2.106.0" } : undefined });
            expect(res.status).toBe(404);
            expect(res.body.error.code).toBe("NOT_FOUND");
        }
        const native = await remove(admin, "glowmite", {});
        expect(native.status).toBe(409);
        expect(native.body.error.code).toBe("NATIVE_ENTITY");
        expect((await api("GET", `${V}/admin/enemies/glowmite/usage`, { token: admin.token })).body.error.code).toBe("NATIVE_ENTITY");
        // The confirmation: its id typed again.
        const unconfirmed = await remove(admin, "doomed_mob", { confirm: "doomed" });
        expect(unconfirmed.status).toBe(400);
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM enemy_deletions").first<{ n: number }>())?.n).toBe(0);
    });

    it("keeps a tombstone: files kept, gone from the manifest and from every new use, its id never taken again", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        await createEntity(admin, "doomed_mob");
        const usage = await api("GET", `${V}/admin/enemies/doomed_mob/usage`, { token: admin.token });
        expect(usage.status).toBe(200);
        expect(usage.body.data).toMatchObject({ enemy_id: "doomed_mob", campaign: [], community: [], used_by: [] });
        const res = await remove(admin, "doomed_mob", {});
        expect(res.status, JSON.stringify(res.body)).toBe(200);
        // The manifest: no longer downloaded, listed as deleted; its revision file still served.
        const m = await api("GET", `${V}/enemies/revisions`);
        expect(m.body.data.enemies.find((e: any) => e.enemy_id === "doomed_mob")).toBeUndefined();
        expect(m.body.data.deleted).toEqual(["doomed_mob"]);
        expect((await SELF.fetch(`http://localhost${V}/enemies/doomed_mob/revisions/1/file`)).status).toBe(200);
        const list = await api("GET", `${V}/admin/enemies`, { token: admin.token });
        expect(list.body.data.enemies.find((e: any) => e.enemy_id === "doomed_mob")).toBeUndefined();
        expect(list.body.data.deleted).toEqual(["doomed_mob"]);
        // No new revision, no new entity with its id, no definition naming it.
        const rev = await api("POST", `${V}/admin/enemies/doomed_mob/revisions`, {
            token: admin.token,
            body: { definition: definition("doomed_mob", { hp: 5 }), base_revision: 1, game_version: "2.106.0", levels: [] },
        });
        expect(rev.body.error.code).toBe("ENEMY_DELETED");
        const again = await api("POST", `${V}/admin/enemies`, {
            token: admin.token,
            body: { definition: definition("doomed_mob"), base_revision: 0, origin: "new", game_version: "2.106.0" },
        });
        expect(again.body.error.code).toBe("ENEMY_DELETED");
        const summoner = await api("POST", `${V}/admin/enemies`, {
            token: admin.token,
            body: {
                definition: definition("summoner_mob", { attacks: [{ id: "a", type: "summon", summonId: "doomed_mob" }] }),
                base_revision: 0,
                origin: "new",
                game_version: "2.106.0",
            },
        });
        expect(summoner.status).toBe(422);
        expect(summoner.body.error.details.join(" ")).toContain("entité « doomed_mob » inconnue");
        expect((await remove(admin, "doomed_mob", {})).body.error.code).toBe("ENEMY_DELETED");
        // A community level placing it: refused.
        const author = await registerPlayer("Kestrel");
        const start = await api("POST", `${V}/community/levels`, {
            token: author.token,
            body: { title: "La Tour Ardente", description: "", planet: "pyralis", difficulty: 3, level_hash: H("a"), min_game_version: "2.2.0" },
        });
        const up = await api("PUT", start.body.data.upload.package, { token: author.token, raw: await communityPackage([ENTITY]), headers: octet });
        expect(up.status).toBe(422);
        expect(up.body.error.code).toBe("ENEMY_DELETED");
        // The Journal.
        const log = await api("GET", `${V}/admin/log?kind=enemy`, { token: admin.token });
        expect(log.body.data.entries[0]).toMatchObject({ action: "admin_enemy_deleted", enemy: { enemy_id: "doomed_mob", levels: [] } });
    });

    it("refuses while another entity summons it", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        await createEntity(admin, "doomed_mob");
        await createEntity(admin, "summoner_mob", { attacks: [{ id: "a", type: "summon", summonId: "doomed_mob" }] });
        const usage = await api("GET", `${V}/admin/enemies/doomed_mob/usage`, { token: admin.token });
        expect(usage.body.data.used_by).toEqual([{ enemy_id: "summoner_mob", name: "Entité summoner_mob" }]);
        const res = await remove(admin, "doomed_mob", {});
        expect(res.status).toBe(409);
        expect(res.body.error.code).toBe("ENEMY_IN_USE");
    });

    it("gives the levels holding it a new version without its objects; older versions and their boards untouched", async () => {
        const admin = await registerPlayer("NovaRider");
        await makeAdmin(admin);
        await createEntity(admin, "doomed_mob");
        // A campaign revision online placing it twice (with another entity), and a community level placing it once.
        const camp = await api("POST", `${V}/admin/campaign/test_01/revisions`, {
            token: admin.token,
            body: { level_file: campaignFile(2, [ENTITY, OTHER, ENTITY2]), base_version: 1, records: "reset", game_version: "2.106.0", manifest: manifest(2, H("2")) },
        });
        expect(camp.status, JSON.stringify(camp.body)).toBe(201);
        const author = await registerPlayer("Kestrel");
        const communityId = await publishCommunity(author, [ENTITY], H("a"));
        const usage = await api("GET", `${V}/admin/enemies/doomed_mob/usage`, { token: admin.token });
        expect(usage.status).toBe(200);
        expect(usage.body.data.campaign).toEqual([expect.objectContaining({ level_id: "test_01", version: 2, next_version: 3, objects: 2, content_hash: H("2") })]);
        expect(usage.body.data.community).toEqual([expect.objectContaining({ level_id: communityId, version: 1, next_version: 2, objects: 1, author: "Kestrel" })]);

        const campaignItem = (objects: unknown[], hash = H("3")) => ({
            level_id: "test_01",
            base_version: 2,
            level_file: campaignFile(3, objects),
            manifest: manifest(3, hash),
            rating: { version: 2, score: 2.5 },
        });
        const communityItem = async (objects: unknown[], hash = H("b")) => ({
            level_id: communityId,
            base_version: 1,
            package: toBase64(await communityPackage(objects)),
            level_hash: hash,
        });
        // Not exactly its levels: refused.
        const missing = await remove(admin, "doomed_mob", { campaign: [campaignItem([OTHER])] });
        expect(missing.status).toBe(409);
        expect(missing.body.error.code).toBe("USAGE_CHANGED");
        // A file that removes more than its objects, or keeps one: refused with why.
        const tooMuch = await remove(admin, "doomed_mob", { campaign: [campaignItem([])], community: [await communityItem([])] });
        expect(tooMuch.status).toBe(422);
        expect(tooMuch.body.error.code).toBe("LEVEL_INVALID");
        const kept = await remove(admin, "doomed_mob", { campaign: [campaignItem([OTHER])], community: [await communityItem([ENTITY])] });
        expect(kept.status).toBe(422);
        expect(kept.body.error.details.join(" ")).toContain("objects");
        const sameHash = await remove(admin, "doomed_mob", { campaign: [campaignItem([OTHER])], community: [await communityItem([], H("a"))] });
        expect(sameHash.status).toBe(422);
        expect((await env.DB.prepare("SELECT COUNT(*) AS n FROM enemy_deletions").first<{ n: number }>())?.n).toBe(0);

        const ok = await remove(admin, "doomed_mob", { campaign: [campaignItem([OTHER])], community: [await communityItem([])] });
        expect(ok.status, JSON.stringify(ok.body)).toBe(200);
        expect(ok.body.data.campaign).toEqual([{ level_id: "test_01", version: 3, content_hash: H("3") }]);
        expect(ok.body.data.community).toEqual([{ level_id: communityId, version: 2, level_hash: H("b") }]);
        // The campaign level: revision 3 current, revision 2 kept (legacy), its file kept.
        const lvl = await env.DB.prepare("SELECT current_version, content_hash FROM levels WHERE id = 'test_01'").first<{ current_version: number; content_hash: string }>();
        expect(lvl).toEqual({ current_version: 3, content_hash: H("3") });
        const v2 = await env.DB.prepare("SELECT compatibility_status FROM level_versions WHERE level_id = 'test_01' AND version = 2").first<{ compatibility_status: string }>();
        expect(v2?.compatibility_status).toBe("legacy");
        const f2 = await SELF.fetch(`http://localhost${V}/campaign/levels/test_01/revisions/2/file`);
        expect(f2.status).toBe(200);
        expect(await f2.text()).toBe(campaignFile(2, [ENTITY, OTHER, ENTITY2]));
        const change = await env.DB.prepare("SELECT action, records FROM campaign_level_changes WHERE level_id = 'test_01' AND version = 3").first();
        expect(change).toEqual({ action: "publish", records: "reset" });
        // The community level: version 2 current, version 1 superseded (its package kept), a new board.
        const cl = await env.DB.prepare("SELECT current_version FROM community_levels WHERE id = ?1").bind(communityId).first<{ current_version: number }>();
        expect(cl?.current_version).toBe(2);
        const versions = await env.DB.prepare("SELECT version, status, level_hash FROM community_level_versions WHERE level_id = ?1 ORDER BY version").bind(communityId).all();
        expect(versions.results).toEqual([
            { version: 1, status: "superseded", level_hash: H("a") },
            { version: 2, status: "published", level_hash: H("b") },
        ]);
        const pkg = await SELF.fetch(`http://localhost${V}/community/levels/${communityId}/package`);
        expect(pkg.status).toBe(200);
        expect(pkg.headers.get("x-level-hash")).toBe(H("b"));
        expect((await SELF.fetch(`http://localhost${V}/community/levels/${communityId}/package?version=1`)).headers.get("x-level-hash")).toBe(H("a"));
        // The tombstone and the Journal, with each level.
        const row = await env.DB.prepare("SELECT deleted_by_username, levels FROM enemy_deletions WHERE enemy_id = 'doomed_mob'").first<{ deleted_by_username: string; levels: string }>();
        expect(row?.deleted_by_username).toBe("NovaRider");
        expect(JSON.parse(row!.levels).map((l: any) => [l.kind, l.level_id, l.from_version, l.version, l.objects])).toEqual([
            ["campaign", "test_01", 2, 3, 2],
            ["community", communityId, 1, 2, 1],
        ]);
        const log = await api("GET", `${V}/admin/log?kind=enemy`, { token: admin.token });
        expect(log.body.data.entries[0]).toMatchObject({ action: "admin_enemy_deleted", enemy: { enemy_id: "doomed_mob" } });
    });
});
