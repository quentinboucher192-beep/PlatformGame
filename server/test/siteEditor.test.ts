// Éditeur du site de gestion (siteEditor.ts): the site's session only, every operation of Claude checked (known types,
// their properties and bounds), a publication refused without the records choice or with a file the game would not
// read, queued for the administrator's own game, which takes it (claim: never a game older than its types), publishes
// it through the usual route and reports it; the stamp of the content online moves (GET /social/unread, GET /events).

import { env } from "cloudflare:test";
import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import { EXIT, SPAWN, api, registerPlayer, type TestPlayer } from "./helpers";
import { newAdmin, resetSite, site, siteLogin, V } from "./siteFixture";
import objectTypes from "../src/objectTypes.json";
import { checkSiteLevel } from "../src/siteEditor";

beforeEach(async () => {
    await resetSite();
    await env.DB.batch(["site_publications", "ai_usage"].map((t) => env.DB.prepare(`DELETE FROM ${t}`)));
});

afterEach(() => {
    vi.restoreAllMocks();
});

const HASH = "e".repeat(64);
const types = objectTypes.types as { id: string; since: string; props: { key: string; type: string; min?: number; max?: number; options?: string[] }[] }[];

/** A level file of test_01 as the game writes it, its objects all of known types. */
function levelFile(extra: Record<string, unknown>[] = [], revision = 1): string {
    return JSON.stringify(
        {
            format: "cosmic.level",
            formatVersion: 3,
            id: "test_01",
            name: "Niveau test",
            planet: "testworld",
            bounds: [0, 0, 6000, 1200],
            metadata: { revision },
            layers: [{ id: "gameplay", name: "Gameplay", order: 2, visible: true, locked: false }],
            objects: [
                { id: "o1", type: "solid", layer: "terrain", rect: [0, 1100, 6000, 100], props: {} },
                { id: "start", type: "player_start", layer: "gameplay", rect: [80, 1036, 40, 64] },
                { id: "exit", type: "exit", layer: "gameplay", rect: [EXIT.x, EXIT.y, EXIT.w, EXIT.h] },
                ...extra,
            ],
            events: [],
        },
        null,
        1,
    );
}

async function adminWithSite(name: string): Promise<{ admin: TestPlayer; cookie: string }> {
    const admin = await newAdmin(name);
    return { admin, cookie: await siteLogin(admin) };
}

const request = (cookie: string, body: Record<string, unknown>) => site("POST", "/editor/publications", cookie, { body });

describe("Éditeur du site", () => {
    it("accepts every campaign level of the game as it is (the checks are the game's types)", () => {
        const files = import.meta.glob("../../data/levels/*.json", { eager: true, import: "default" }) as Record<string, Record<string, unknown>>;
        let checked = 0;
        for (const [path, level] of Object.entries(files)) {
            if (level.format !== "cosmic.level") continue;
            expect(() => checkSiteLevel(JSON.stringify(level), { id: level.id as string, planet: (level.planet as string) ?? "sylvanox" }), path).not.toThrow();
            checked++;
        }
        expect(checked).toBeGreaterThan(20);
    });

    it("is the site's session only, and its game routes the administrator's game", async () => {
        expect((await site("GET", "/editor/catalog", null)).status).toBe(401);
        const player = await registerPlayer("joueur_ed");
        expect((await api("GET", `${V}/admin/site-publications`, { token: player.token })).status).toBe(404);
        const { cookie } = await adminWithSite("admin_ed");
        const cat = await site("GET", "/editor/catalog", cookie);
        expect(cat.status).toBe(200);
        expect(cat.body.data.types.length).toBeGreaterThan(50);
        expect(cat.body.data.types.every((t: { since: string }) => /^\d+\.\d+\.\d+$/.test(t.since))).toBe(true);
        expect(cat.body.data.levels.find((l: { id: string }) => l.id === "test_01")).toMatchObject({ version: 1, has_file: false });
        // The bundled revision is not on the server: the site says so (the file is opened from the game's folder).
        const lv = await site("GET", "/editor/level?id=test_01", cookie);
        expect(lv.status).toBe(404);
        expect(lv.body.error.code).toBe("LEVEL_FILE_NOT_ON_SERVER");
        // A change without the site's CSRF headers is refused.
        const raw = await api("POST", `${V}/site/editor/check`, { headers: { cookie }, body: { kind: "level", op: { t: "del", id: "o1" } } });
        expect(raw.status).toBe(403);
    });

    it("opens a boss on the game's own definition when none is online (Config › Boss et gardiens, 2.216)", async () => {
        const { cookie } = await adminWithSite("admin_boss");
        const cat = await site("GET", "/editor/catalog", cookie);
        const bosses = cat.body.data.enemies.filter((e: { boss?: boolean }) => e.boss);
        expect(bosses.length).toBeGreaterThan(70);
        expect(bosses.some((e: { id: string }) => e.id === "aieule_racine")).toBe(true);
        // 2.224: what the previews need, the name of each kind of attack and the projectile sheets in the game's order.
        expect(cat.body.data.attack_types.slam).toBeTruthy();
        expect(cat.body.data.projectile_sheets[0]).toBe("animations/projectiles.json");
        const r = await site("GET", "/editor/enemy?id=aieule_racine", cookie);
        expect(r.status).toBe(200);
        expect(r.body.data.revision).toBe(0);
        const doc = JSON.parse(r.body.data.text);
        expect(doc.format).toBe("cosmic.enemy");
        expect(doc.boss.phases.length).toBeGreaterThan(1);
        // An ordinary creature still says that its definition is the game's.
        const plain = cat.body.data.enemies.find((e: { boss?: boolean; created: boolean }) => !e.boss && !e.created);
        expect((await site("GET", `/editor/enemy?id=${plain.id}`, cookie)).body.error.code).toBe("ENEMY_FILE_NOT_ON_SERVER");
        // The form's change goes as a publication request, checked like the editor's.
        doc.hp = 80;
        doc.boss.phases[0].cooldownMultiplier = 0.7;
        const pub = await site("POST", "/editor/publications", cookie, { body: { kind: "enemy", target_id: "aieule_racine", base_version: 0, records: "keep", file: JSON.stringify(doc, null, 1) } });
        expect(pub.status).toBe(201);
        expect(pub.body.data.publication).toMatchObject({ kind: "enemy", target_id: "aieule_racine", status: "pending" });
    });

    it("checks each operation: known types, their properties and bounds", async () => {
        const { cookie } = await adminWithSite("admin_ops");
        const check = async (body: Record<string, unknown>) => (await site("POST", "/editor/check", cookie, { body })).body.data.problems as string[];
        const ranged = types.find((t) => t.props.some((p) => p.type === "float" && (p.max ?? 0) > (p.min ?? 0)))!;
        const prop = ranged.props.find((p) => p.type === "float" && (p.max ?? 0) > (p.min ?? 0))!;
        expect(await check({ kind: "level", op: { t: "add", o: { type: "solid", rect: [0, 0, 32, 32], props: {} } }, bounds: [6000, 1200] })).toEqual([]);
        expect((await check({ kind: "level", op: { t: "add", o: { type: "dragon_volant", rect: [0, 0, 32, 32] } } }))[0]).toContain("type d'objet inconnu");
        expect((await check({ kind: "level", op: { t: "add", o: { type: "player_start", rect: [0, 0, 32, 32] } } }))[0]).toContain("un seul");
        expect((await check({ kind: "level", op: { t: "add", o: { type: "solid", rect: [0, 0, -5, 32] } } }))[0]).toContain("rect");
        expect((await check({ kind: "level", op: { t: "add", o: { type: "solid", rect: [90000, 0, 32, 32] } }, bounds: [6000, 1200] }))[0]).toContain("hors du niveau");
        expect(await check({ kind: "level", op: { t: "set", id: "x1", f: { props: { [prop.key]: prop.min } } }, type: ranged.id })).toEqual([]);
        expect((await check({ kind: "level", op: { t: "set", id: "x1", f: { props: { [prop.key]: prop.max! + 1 } } }, type: ranged.id }))[0]).toContain(`de ${prop.min} à ${prop.max}`);
        expect((await check({ kind: "level", op: { t: "set", id: "x1", f: { props: { inconnue: 1 } } }, type: ranged.id }))[0]).toContain("propriété inconnue");
        expect((await check({ kind: "level", op: { t: "set", id: "x1", f: { type: "exit" } }, type: ranged.id }))[0]).toContain("ne changent pas");
        expect((await check({ kind: "level", op: { t: "set", id: "x1", f: { rect: [0, 0, 8, 8] } } }))[0]).toContain("introuvable");
        expect((await check({ kind: "level", op: { t: "doc", k: "id", v: "autre" } }))[0]).toContain("non modifiable");
        expect(await check({ kind: "level", op: { t: "doc", k: "name", v: "Autre nom" } })).toEqual([]);
        expect(await check({ kind: "enemy", op: { t: "doc", k: "hp", v: 40 } })).toEqual([]);
        expect((await check({ kind: "enemy", op: { t: "doc", k: "id", v: "autre" } }))[0]).toContain("ne change pas");
        expect((await check({ kind: "enemy", op: { t: "del", id: "o1" } }))[0]).toContain("doc");
    });

    it("queues a publication only with the records choice and a file the game reads", async () => {
        const { cookie } = await adminWithSite("admin_pub");
        const ok = { kind: "level", target_id: "test_01", base_version: 1, file: levelFile() };
        const none = await request(cookie, ok);
        expect(none.status).toBe(400);
        expect(JSON.stringify(none.body.error.details)).toContain("records");
        expect((await request(cookie, { ...ok, records: "peut-être" })).status).toBe(400);
        const unknown = await request(cookie, { ...ok, records: "reset", file: levelFile([{ id: "d", type: "dragon_volant", layer: "gameplay", rect: [0, 0, 8, 8] }]) });
        expect(unknown.status).toBe(422);
        expect(JSON.stringify(unknown.body.error.details)).toContain("type d'objet inconnu");
        expect((await request(cookie, { ...ok, records: "reset", file: "{pas du json" })).status).toBe(422);
        expect((await request(cookie, { ...ok, records: "reset", base_version: 7 })).status).toBe(409);
        const queued = await request(cookie, { ...ok, records: "keep" });
        expect(queued.status, JSON.stringify(queued.body)).toBe(201);
        const solid = types.find((t) => t.id === "solid")!;
        expect(queued.body.data.publication).toMatchObject({ status: "pending", records: "keep", mine: true, min_game_version: solid.since });
        // A newer request for the same level replaces the one still waiting.
        const again = await request(cookie, { ...ok, records: "reset" });
        const list = (await site("GET", "/editor/publications", cookie)).body.data.publications;
        expect(list.map((p: { id: number; status: string }) => [p.id, p.status])).toEqual([
            [again.body.data.publication.id, "pending"],
            [queued.body.data.publication.id, "cancelled"],
        ]);
        // An entity: its definition checked as the game's format.
        const bad = await request(cookie, { kind: "enemy", target_id: "golem", base_version: 0, records: "reset", file: JSON.stringify({ format: "cosmic.enemy", id: "autre" }) });
        expect(bad.status).toBe(422);
    });

    it("is published by the administrator's own game, which reports it; garder / réinitialiser les records follow", async () => {
        const { admin, cookie } = await adminWithSite("admin_game");
        const other = await newAdmin("admin_autre");
        const queued = await request(cookie, { kind: "level", target_id: "test_01", base_version: 1, records: "keep", file: levelFile() });
        const id = queued.body.data.publication.id;
        // Only for the account that asked it (the session says who, never the request).
        expect((await api("GET", `${V}/admin/site-publications`, { token: other.token })).body.data.publications).toEqual([]);
        expect((await api("POST", `${V}/admin/site-publications/${id}/claim`, { token: other.token, body: { game_version: "9.0.0" } })).status).toBe(404);
        const unread = await api("GET", `${V}/social/unread`, { token: admin.token });
        expect(unread.body.data.sitePublications).toBe(1);
        const stampBefore = unread.body.data.contentStamp;
        // A game older than the file's types never takes it.
        const old = await api("POST", `${V}/admin/site-publications/${id}/claim`, { token: admin.token, body: { game_version: "1.0.0" } });
        expect(old.status).toBe(426);
        expect(old.body.error.code).toBe("GAME_UPDATE_REQUIRED");
        const claim = await api("POST", `${V}/admin/site-publications/${id}/claim`, { token: admin.token, body: { game_version: "9.0.0" } });
        expect(claim.status, JSON.stringify(claim.body)).toBe(200);
        expect(JSON.parse(claim.body.data.file).id).toBe("test_01");
        expect((await api("POST", `${V}/admin/site-publications/${id}/claim`, { token: admin.token, body: { game_version: "9.0.0" } })).status).toBe(409);
        // A success the server cannot see is refused.
        expect((await api("POST", `${V}/admin/site-publications/${id}/result`, { token: admin.token, body: { ok: true, version: 2 } })).status).toBe(409);
        // The game publishes through the usual route, with the choice made on the site.
        const file = JSON.parse(levelFile([], 2));
        const pub = await api("POST", `${V}/admin/campaign/test_01/revisions`, {
            token: admin.token,
            body: {
                level_file: JSON.stringify(file, null, 1),
                base_version: 1,
                records: claim.body.data.publication.records,
                game_version: "2.172.0",
                manifest: {
                    id: "test_01",
                    name: "Niveau test",
                    planet_id: "testworld",
                    planet_name: "Monde test",
                    order: 1,
                    version: 2,
                    content_hash: HASH,
                    total_collectibles: 10,
                    total_enemies: 20,
                    time_limit_ms: 900000,
                    min_time_ms: 30000,
                    bounds: [6000, 1200],
                    spawn: [SPAWN.x, SPAWN.y],
                    exit: [EXIT.x, EXIT.y, EXIT.w, EXIT.h],
                },
            },
        });
        expect(pub.status, JSON.stringify(pub.body)).toBe(201);
        expect(pub.body.data.records).toBe("keep");
        const done = await api("POST", `${V}/admin/site-publications/${id}/result`, { token: admin.token, body: { ok: true, version: 2 } });
        expect(done.status, JSON.stringify(done.body)).toBe(200);
        const list = (await site("GET", "/editor/publications", cookie)).body.data.publications;
        expect(list[0]).toMatchObject({ id, status: "done", result_version: 2, records: "keep" });
        const change = await env.DB.prepare("SELECT records FROM campaign_level_changes WHERE level_id = 'test_01' ORDER BY id DESC").first<{ records: string }>();
        expect(change?.records).toBe("keep");
        // Every game sees the content online move: with an account (unread), without one (events).
        const after = await api("GET", `${V}/social/unread`, { token: admin.token });
        expect(after.body.data.contentStamp).not.toBe(stampBefore);
        expect(after.body.data.sitePublications).toBe(0);
        const events = await api("GET", `${V}/events`);
        expect(events.body.data.content_stamp).toBe(after.body.data.contentStamp);
        // The site now opens the published revision from the server.
        const lv = await site("GET", "/editor/level?id=test_01", cookie);
        expect(lv.status).toBe(200);
        expect(lv.body.data.version).toBe(2);

        // « Réinitialiser les records »: a failure reported by the game stays visible on the site.
        const reset = await request(cookie, { kind: "level", target_id: "test_01", base_version: 2, records: "reset", file: lv.body.data.text });
        expect(reset.body.data.publication.records).toBe("reset");
        const rid = reset.body.data.publication.id;
        await api("POST", `${V}/admin/site-publications/${rid}/claim`, { token: admin.token, body: { game_version: "9.0.0" } });
        await api("POST", `${V}/admin/site-publications/${rid}/result`, { token: admin.token, body: { ok: false, error: "La révision en ligne a changé" } });
        const last = (await site("GET", "/editor/publications", cookie)).body.data.publications[0];
        expect(last).toMatchObject({ id: rid, status: "failed", records: "reset", error: "La révision en ligne a changé" });
        // Only one's own waiting request is cancelled.
        const third = await request(cookie, { kind: "level", target_id: "test_01", base_version: 2, records: "reset", file: lv.body.data.text });
        const otherCookie = await siteLogin(other);
        expect((await site("POST", `/editor/publications/${third.body.data.publication.id}/cancel`, otherCookie)).status).toBe(409);
        expect((await site("POST", `/editor/publications/${third.body.data.publication.id}/cancel`, cookie)).status).toBe(200);
    });

    it("streams Claude's answer with the key kept on the server, counted under the edited document", async () => {
        const { cookie } = await adminWithSite("admin_ai");
        const calls: { headers: Headers; body: any }[] = [];
        const real = globalThis.fetch;
        vi.spyOn(globalThis, "fetch").mockImplementation(async (input: RequestInfo | URL, init?: RequestInit) => {
            const url = typeof input === "string" ? input : input instanceof URL ? input.href : input.url;
            if (!url.startsWith("https://api.anthropic.com/")) return real(input, init);
            calls.push({ headers: new Headers(init?.headers), body: JSON.parse(String(init?.body)) });
            const text = 'Je déplace la plateforme.\n```ops\n{"t":"set","id":"o1","f":{"rect":[0,1000,6000,100]}}\n```';
            const events = [
                { type: "message_start", message: { model: "claude-opus-5-5", usage: { input_tokens: 100, output_tokens: 0 } } },
                { type: "content_block_start", index: 0, content_block: { type: "text", text: "" } },
                { type: "content_block_delta", index: 0, delta: { type: "text_delta", text } },
                { type: "message_delta", delta: { stop_reason: "end_turn" }, usage: { output_tokens: 40 } },
            ];
            return new Response(events.map((e) => `event: ${e.type}\ndata: ${JSON.stringify(e)}\n\n`).join(""), { headers: { "content-type": "text/event-stream" } });
        });
        const res = await site("POST", "/editor/ai/turn", cookie, { body: { kind: "level", id: "test_01", messages: [{ role: "user", content: "Monte le sol." }] } });
        expect(res.status).toBe(200);
        const stream = typeof res.body === "string" ? res.body : new TextDecoder().decode(res.body as ArrayBuffer);
        expect(stream).toContain('"t\\":\\"set\\"');
        expect(stream).toContain("event: done");
        expect(calls[0]!.headers.get("x-api-key")).toBe("test-claude-key");
        expect(calls[0]!.body.system).toContain("```ops");
        await new Promise((r) => setTimeout(r, 50));
        const usage = await env.DB.prepare("SELECT path FROM ai_usage").first<{ path: string }>();
        expect(usage?.path).toBe("editor:level:test_01");
        expect((await site("POST", "/editor/ai/turn", cookie, { body: { kind: "niveau", id: "test_01", messages: [{ role: "user", content: "x" }] } })).status).toBe(400);
    });
});
