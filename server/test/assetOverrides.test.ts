// Site de gestion, step 2 (2.149, assetOverrides.ts, pngCheck.ts, docs/online/SITE.md « Textures remplacées »): a
// texture of the asset pack replaced from the site. The import and each of its checks (a file refused stores
// nothing), the statuses (proposed, trial, published, retired, rejected), one published revision per path, a trial
// seen by its administrator only, the game's routes (the list and its ETag, the file: 404 for a rejected one), the
// counter `assetsGeneration`, the Journal, CSRF and the session, the ZIP of a folder with the published version.

import { env, SELF } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { sha256Hex } from "../src/crypto";
import { crc32 } from "../src/pngCheck";
import { listZip, readEntry } from "../src/zip";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { PNG_SIGNATURE, chunk, concat, deflate, ihdr, makePng, scanlines } from "./png";

const V = "/api/v1";
const ORIGIN = "http://cosmic.test";
const SITE = { origin: ORIGIN, "x-cosmic-site": "1" };
const NOVA = "sprites/player/nova.png";
const ICON = "sprites/ui/icon.png";
const KRAKEN = "sprites/boss/kraken.png";

beforeEach(async () => {
    await seedAll();
    await env.DB.batch(
        ["asset_override_trials", "asset_overrides", "asset_packs", "site_favorites", "site_sessions", "site_login_links"].map((t) => env.DB.prepare(`DELETE FROM ${t}`)),
    );
    await env.DB.prepare("UPDATE asset_override_state SET generation = 0").run();
    // R2 keeps its objects between the tests of a file.
    const old = (await env.STORAGE.list({ prefix: "assetoverrides/" })).objects.map((o) => o.key);
    if (old.length) await env.STORAGE.delete(old);
});

async function newAdmin(name: string): Promise<TestPlayer> {
    const p = await registerPlayer(name);
    await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
    return p;
}

async function siteLogin(admin: TestPlayer): Promise<string> {
    const link = await api("POST", `${V}/admin/site/link`, { token: admin.token, body: {} });
    const token = new URL(link.body.data.url).hash.slice("#login=".length);
    const res = await api("POST", `${V}/site/session`, { body: { token }, headers: SITE });
    expect(res.status, JSON.stringify(res.body)).toBe(200);
    return res.headers.get("set-cookie")!.split(";")[0]!;
}

const site = (method: string, path: string, cookie: string | null, opts: { body?: unknown; headers?: Record<string, string>; raw?: BodyInit } = {}) =>
    api(method, `${V}/site${path}`, { ...opts, headers: { ...(method === "GET" ? {} : SITE), ...(cookie ? { cookie } : {}), ...opts.headers } });

const upload = (cookie: string, path: string, png: Uint8Array, headers: Record<string, string> = {}) =>
    site("POST", `/assets/upload?path=${encodeURIComponent(path)}`, cookie, { raw: png, headers: { "content-type": "image/png", ...headers } });

const bytesOf = (body: unknown) => new Uint8Array(body as ArrayBuffer);

// ------------------------------------------------------------------ fixture pack (real PNG originals)

interface FixtureFile {
    path: string;
    folder: string;
    type: string;
    data: Uint8Array;
    extra?: Record<string, unknown>;
}

let ORIGINALS: Record<string, Uint8Array> = {};

async function files(): Promise<FixtureFile[]> {
    ORIGINALS = {
        [NOVA]: await makePng({ width: 32, height: 48, seed: 100 }),
        [ICON]: await makePng({ width: 8, height: 8, seed: 200 }),
        [KRAKEN]: await makePng({ width: 16, height: 16, seed: 300 }),
    };
    return [
        { path: NOVA, folder: "characters/nova", type: "image", data: ORIGINALS[NOVA]!, extra: { width: 32, height: 48 } },
        {
            path: "sprites/player/nova_anim.json",
            folder: "characters/nova",
            type: "animation",
            data: new TextEncoder().encode('{"frameWidth":16,"frameHeight":16,"clips":{"idle":{"row":0,"start":0,"count":2,"fps":4}}}'),
            extra: { width: 16, height: 16, sheet: NOVA, frames: 2, clips: [{ name: "idle", frames: 2, seconds: 0.5, loop: true }] },
        },
        { path: ICON, folder: "ui", type: "image", data: ORIGINALS[ICON]!, extra: { width: 8, height: 8 } },
        { path: KRAKEN, folder: "boss", type: "image", data: ORIGINALS[KRAKEN]!, extra: { width: 16, height: 16, locked: "simulation" } },
        { path: "audio/sfx/jump.wav", folder: "sounds", type: "sound", data: new Uint8Array(64).fill(7), extra: { durationMs: 120 } },
    ];
}

const FOLDERS = [
    { id: "characters", name: "Personnages", parent: "", order: 0 },
    { id: "characters/nova", name: "Nova", parent: "characters", order: 0 },
    { id: "ui", name: "Interface", parent: "", order: 1 },
    { id: "boss", name: "Boss", parent: "", order: 2 },
    { id: "sounds", name: "Sons", parent: "", order: 3 },
];

async function publishPack(list?: FixtureFile[], publishedAt = new Date().toISOString(), gameVersion = "2.149.0"): Promise<string> {
    const entries = list ?? (await files());
    let at = 0;
    const assets: any[] = [];
    for (const f of entries) {
        assets.push({
            path: f.path,
            name: f.path.slice(f.path.lastIndexOf("/") + 1),
            folder: f.folder,
            type: f.type,
            bytes: f.data.byteLength,
            sha256: await sha256Hex(f.data),
            crc32: crc32(f.data),
            offset: at,
            length: f.data.byteLength,
            width: 0,
            height: 0,
            sheet: "",
            frames: 0,
            clips: [],
            durationMs: 0,
            uses: [],
            unused: false,
            thumb: null,
            ...f.extra,
        });
        at += f.data.byteLength;
    }
    const pack = concat(...entries.map((f) => f.data));
    const sha = await sha256Hex(pack);
    const manifest = {
        format: "cosmic.asset_pack",
        formatVersion: 1,
        gameVersion,
        packSha256: sha,
        packBytes: pack.byteLength,
        folders: FOLDERS.map((f) => ({ ...f, count: 0, bytes: 0 })),
        assets,
    };
    await env.STORAGE.put(`assetpacks/${sha}/pack.bin`, pack);
    await env.STORAGE.put(`assetpacks/${sha}/manifest.json`, JSON.stringify(manifest));
    await env.DB.prepare(
        "INSERT INTO asset_packs (sha256, game_version, pack_key, manifest_key, pack_bytes, asset_count, published_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7) ON CONFLICT (sha256) DO UPDATE SET published_at = excluded.published_at",
    )
        .bind(sha, gameVersion, `assetpacks/${sha}/pack.bin`, `assetpacks/${sha}/manifest.json`, pack.byteLength, assets.length, publishedAt)
        .run();
    return sha;
}

async function generation(): Promise<number> {
    return (await env.DB.prepare("SELECT generation FROM asset_override_state").first<number>("generation"))!;
}

async function rowCount(): Promise<number> {
    return (await env.DB.prepare("SELECT COUNT(*) AS n FROM asset_overrides").first<number>("n"))!;
}

async function r2Keys(): Promise<string[]> {
    return (await env.STORAGE.list({ prefix: "assetoverrides/" })).objects.map((o) => o.key);
}

const game = (path: string, token?: string, headers: Record<string, string> = {}) => api("GET", `${V}${path}`, { token, headers });

// ------------------------------------------------------------------ import

describe("Textures › import", () => {
    it("a valid PNG of the original's size becomes revision 1, proposed: stored in R2 under its hash, journaled", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        const packSha = await publishPack();
        const png = await makePng({ width: 32, height: 48, seed: 7 });
        const sha = await sha256Hex(png);
        const res = await upload(cookie, NOVA, png);
        expect(res.status, JSON.stringify(res.body)).toBe(201);
        const d = res.body.data;
        expect(d.revision).toMatchObject({ path: NOVA, revision: 1, status: "proposed", sha256: sha, bytes: png.byteLength, width: 32, height: 48 });
        expect(d.checks.map((c: any) => c.id)).toEqual(["asset", "unlocked", "weight", "signature", "header", "chunks", "still", "format", "dimensions", "pixels", "new"]);
        expect(d.checks.every((c: any) => c.ok)).toBe(true);
        const pixels = d.checks.find((c: any) => c.id === "pixels");
        expect(pixels.args).toEqual([48 * (1 + 32 * 4)]);
        expect(pixels.template).toBe("Décompression complète : {0} octets de pixels, exactement la taille attendue");
        expect(pixels.text).toContain("6 192");
        expect(await r2Keys()).toEqual([`assetoverrides/${sha}.png`]);
        expect(bytesOf(await (await env.STORAGE.get(`assetoverrides/${sha}.png`))!.arrayBuffer())).toEqual(png);
        const row = await env.DB.prepare("SELECT * FROM asset_overrides").first<any>();
        expect(row).toMatchObject({ path: NOVA, revision: 1, status: "proposed", sha256: sha, base_sha256: await sha256Hex(ORIGINALS[NOVA]!), pack_sha256: packSha, game_version: "2.149.0", crc32: crc32(png) });
        expect(row.created_by).toBe(admin.id);
        // A second version: revision 2.
        const second = await upload(cookie, NOVA, await makePng({ width: 32, height: 48, seed: 8 }));
        expect(second.body.data.revision.revision).toBe(2);
        const log = await api("GET", `${V}/admin/log?kind=asset`, { token: admin.token });
        expect(log.body.data.entries.map((e: any) => e.action)).toEqual(["admin_asset_uploaded", "admin_asset_uploaded"]);
        expect(log.body.data.entries[1].asset).toMatchObject({ path: NOVA, revision: 1, previous_revision: 0, sha256: sha, width: 32, height: 48, bytes: png.byteLength });
        // An upload does not change a live set.
        expect(await generation()).toBe(0);
    });

    it("accepts the formats the game reads: palette, grey, grey + alpha, RGB, 16 bits, interlaced", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        await publishPack();
        const palette = await makePng({ width: 8, height: 8, color: 3, depth: 4, seed: 3, before: [chunk("PLTE", new Uint8Array(16 * 3).fill(9)), chunk("tRNS", new Uint8Array([0, 255]))] });
        const cases: [Uint8Array, string][] = [
            [palette, "Format lu par le jeu : palette de {0} couleurs, {1} bits par pixel"],
            [await makePng({ width: 8, height: 8, color: 0, depth: 1, seed: 4 }), "Format lu par le jeu : niveaux de gris, {0} bits"],
            [await makePng({ width: 8, height: 8, color: 4, seed: 5 }), "Format lu par le jeu : gris avec transparence, {0} bits par canal"],
            [await makePng({ width: 8, height: 8, color: 2, seed: 6, before: [chunk("tRNS", new Uint8Array(6))] }), "Format lu par le jeu : RVB, {0} bits par canal"],
            [await makePng({ width: 8, height: 8, depth: 16, seed: 7 }), "Format lu par le jeu : RVBA, {0} bits par canal"],
            [await makePng({ width: 8, height: 8, interlace: 1, seed: 8 }), "Format lu par le jeu : RVBA, {0} bits par canal"],
        ];
        for (const [png, template] of cases) {
            const res = await upload(cookie, ICON, png);
            expect(res.status, JSON.stringify(res.body)).toBe(201);
            expect(res.body.data.checks.find((c: any) => c.id === "format").template).toBe(template);
        }
        const deep = await upload(cookie, ICON, await makePng({ width: 8, height: 8, depth: 16, seed: 9 }));
        expect(deep.body.data.checks.find((c: any) => c.id === "depth16")).toMatchObject({ ok: true });
        // A colour profile is noted (the game ignores it), not refused.
        const profiled = await upload(cookie, ICON, await makePng({ width: 8, height: 8, seed: 10, before: [chunk("gAMA", new Uint8Array([0, 0, 0xb1, 0x8f]))] }));
        expect(profiled.status).toBe(201);
        expect(profiled.body.data.checks.find((c: any) => c.id === "color_profile")).toMatchObject({ ok: true, args: ["gAMA"] });
        expect(await rowCount()).toBe(8);
    });

    it("refuses a file for each check, with the list of checks (422), and stores nothing", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        await publishPack();
        const good = await makePng({ width: 32, height: 48, seed: 11 });
        const goodRaw = scanlines(32, 48, 8, 6, 0, 11);
        const goodIdat = await deflate(goodRaw);
        const tail = chunk("IEND");
        const idatAt = 8 + 25;
        const withBadCrc = good.slice();
        withBadCrc[idatAt + 9] = withBadCrc[idatAt + 9]! ^ 0xff; // a byte of IDAT's data: its CRC no longer matches
        const badFilter = goodRaw.slice();
        badFilter[1 + 32 * 4] = 5; // the second row's filter byte
        const cases: [string, string, Uint8Array, string, string?][] = [
            ["not in the pack", "sprites/none.png", good, "asset", "Ce chemin n'est pas dans le paquet d'assets actuel."],
            ["not an image", "audio/sfx/jump.wav", good, "asset", "Seules les images PNG peuvent être remplacées : cet asset est de type « {0} »."],
            ["locked", KRAKEN, await makePng({ width: 16, height: 16, seed: 12 }), "unlocked"],
            ["not a PNG", NOVA, new TextEncoder().encode("GIF89a, not a png at all"), "signature"],
            ["IHDR not first", NOVA, concat(PNG_SIGNATURE, chunk("tEXt", new TextEncoder().encode("a\0b")), good.subarray(8)), "header", "En-tête IHDR absent ou mal placé : il doit suivre la signature."],
            ["IHDR's CRC", NOVA, (() => { const b = good.slice(); b[30] = b[30]! ^ 1; return b; })(), "header", "En-tête IHDR abîmé : CRC faux."],
            ["a chunk's CRC", NOVA, withBadCrc, "chunks", "Bloc « {0} » abîmé : CRC faux (octet {1})."],
            ["no IEND", NOVA, good.subarray(0, good.byteLength - 12), "chunks", "Fichier tronqué : le bloc de fin IEND manque."],
            ["truncated", NOVA, good.subarray(0, good.byteLength - 20), "chunks"],
            ["bytes after IEND", NOVA, concat(good, new Uint8Array([1, 2, 3])), "chunks", "{0} octets suivent la fin du PNG (IEND) : ils ne font pas partie de l'image."],
            ["unknown critical chunk", NOVA, await makePng({ width: 32, height: 48, seed: 11, before: [chunk("CgBI", new Uint8Array(4))] }), "chunks", "Bloc critique inconnu « {0} » : le jeu refuserait l'image."],
            ["IDAT split", NOVA, concat(PNG_SIGNATURE, ihdr(32, 48), chunk("IDAT", goodIdat.subarray(0, 10)), chunk("tEXt", new Uint8Array([65, 0, 66])), chunk("IDAT", goodIdat.subarray(10)), tail), "chunks", "Données d'image (IDAT) coupées par d'autres blocs."],
            ["tRNS with alpha", NOVA, await makePng({ width: 32, height: 48, seed: 11, before: [chunk("tRNS", new Uint8Array(2))] }), "chunks", "Transparence (tRNS) invalide pour ce format : le jeu refuserait l'image."],
            ["palette without PLTE", NOVA, await makePng({ width: 32, height: 48, color: 3, seed: 11 }), "chunks", "Image à palette sans palette (PLTE)."],
            ["APNG", NOVA, await makePng({ width: 32, height: 48, seed: 11, before: [chunk("acTL", new Uint8Array(8))] }), "still"],
            ["a colour format the game cannot read", NOVA, await makePng({ width: 32, height: 48, color: 2, depth: 4, seed: 11 }), "format"],
            // 2.151: ×2 and ×4 are accepted (assetHires.test.ts); ×3, or not the same multiple on both axes, is not.
            ["another size", NOVA, await makePng({ width: 96, height: 144, seed: 11 }), "dimensions", "Dimensions {0} × {1} : tailles acceptées pour ce fichier : {2} × {3} (×1), {4} × {5} (×2) ou {6} × {7} (×4), la même grille à l'échelle."],
            ["another shape", NOVA, await makePng({ width: 64, height: 48, seed: 11 }), "dimensions"],
            ["pixels missing", NOVA, await makePng({ width: 32, height: 48, raw: goodRaw.subarray(0, goodRaw.byteLength - 129) }), "pixels", "Données d'image incomplètes : {0} octets décompressés pour {1} attendus."],
            ["pixels in excess", NOVA, await makePng({ width: 32, height: 48, raw: concat(goodRaw, new Uint8Array(129)) }), "pixels", "Données d'image en trop : plus que les {0} octets attendus."],
            ["not zlib", NOVA, await makePng({ width: 32, height: 48, idat: new Uint8Array([1, 2, 3, 4, 5, 6, 7, 8]) }), "pixels", "Données d'image illisibles : la décompression a échoué."],
            ["a bad filter byte", NOVA, await makePng({ width: 32, height: 48, raw: badFilter }), "pixels", "Filtre de ligne inconnu ({0}) dans les données d'image."],
            ["the original itself", NOVA, ORIGINALS[NOVA]!, "new", "Identique à l'original : rien à remplacer."],
            ["empty", NOVA, new Uint8Array(0), "weight", "Fichier vide."],
        ];
        for (const [what, path, png, id, template] of cases) {
            const res = await upload(cookie, path, png);
            expect(res.status, what).toBe(422);
            expect(res.body.error.code, what).toBe("ASSET_CHECKS_FAILED");
            const checks = res.body.error.details.checks;
            const failed = checks.filter((c: any) => !c.ok);
            expect(failed.map((c: any) => c.id), what).toContain(id);
            if (template) expect(failed.find((c: any) => c.id === id).template, what).toBe(template);
            for (const c of checks) expect(typeof c.text === "string" && c.text.length > 0, what).toBe(true);
        }
        expect(await rowCount()).toBe(0);
        expect(await r2Keys()).toEqual([]);
        // The same file as a revision already imported.
        expect((await upload(cookie, NOVA, good)).status).toBe(201);
        const again = await upload(cookie, NOVA, good);
        expect(again.status).toBe(422);
        expect(again.body.error.details.checks.find((c: any) => c.id === "new")).toMatchObject({ ok: false, args: [1] });
        // Too heavy: refused before it is read.
        const big = await upload(cookie, NOVA, new Uint8Array(16 * 1024 * 1024 + 1));
        expect(big.status).toBe(422);
        expect(big.body.error.details.checks.find((c: any) => c.id === "weight")).toMatchObject({ ok: false, template: "Fichier trop lourd : plus de 16 Mo." });
        // Not a PNG body type: 415.
        expect((await upload(cookie, NOVA, good, { "content-type": "text/plain" })).status).toBe(415);
        expect(await rowCount()).toBe(1);
    });

    it("no pack published: the check says so", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        const res = await upload(cookie, NOVA, await makePng({ width: 32, height: 48 }));
        expect(res.status).toBe(422);
        expect(res.body.error.details.checks[0]).toMatchObject({ id: "asset", ok: false, template: "Aucun paquet d'assets n'est encore publié." });
    });
});

// ------------------------------------------------------------------ decisions

describe("Textures › essai, publication, refus, original", () => {
    it("a trial is seen by its administrator only, in the game's list and file", async () => {
        const admin = await newAdmin("NovaAdmin");
        const other = await newAdmin("Orion");
        const player = await registerPlayer("Kestrel");
        const cookie = await siteLogin(admin);
        await publishPack();
        const png = await makePng({ width: 32, height: 48, seed: 21 });
        const sha = await sha256Hex(png);
        const id = (await upload(cookie, NOVA, png)).body.data.revision.id;
        // A proposal is served to nobody.
        expect((await game(`/assets/overrides/file?sha=${sha}`, admin.token)).status).toBe(404);
        const tried = await site("POST", "/assets/revision/try", cookie, { body: { id } });
        expect(tried.status, JSON.stringify(tried.body)).toBe(200);
        const rev = tried.body.data.revisions.find((r: any) => r.id === id);
        expect(rev).toMatchObject({ status: "trial", stored_status: "proposed", mine_trial: true, base_matches: true });
        expect(tried.body.data.my_trial_revision).toBe(1);
        expect(tried.body.data.revisions[0]).toMatchObject({ revision: 0, status: "original", live: true });
        expect(await generation()).toBe(1);
        const mine = await game("/assets/overrides", admin.token);
        expect(mine.status).toBe(200);
        expect(mine.body.data.overrides).toEqual([
            {
                path: NOVA,
                revision: 1,
                sha256: sha,
                bytes: png.byteLength,
                width: 32,
                height: 48,
                baseSha256: await sha256Hex(ORIGINALS[NOVA]!),
                trial: true,
                publishedAt: expect.any(String),
                by: "NovaAdmin",
            },
        ]);
        expect(mine.body.data.generation).toBe(1);
        for (const t of [other.token, player.token, undefined]) {
            expect((await game("/assets/overrides", t)).body.data.overrides).toEqual([]);
            expect((await game(`/assets/overrides/file?sha=${sha}`, t)).status).toBe(404);
        }
        const file = await game(`/assets/overrides/file?sha=${sha}`, admin.token);
        expect(file.status).toBe(200);
        expect(bytesOf(file.body)).toEqual(png);
        expect(file.headers.get("cache-control")).toBe("private, max-age=31536000, immutable");
        // The role lost: the trial is no longer served to that game.
        await env.DB.prepare("UPDATE players SET role = 'player' WHERE id = ?1").bind(admin.id).run();
        expect((await game("/assets/overrides", admin.token)).body.data.overrides).toEqual([]);
        expect((await game(`/assets/overrides/file?sha=${sha}`, admin.token)).status).toBe(404);
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(admin.id).run();
        // Another revision tried: one trial per administrator and per path.
        const cookie2 = await siteLogin(admin);
        const id2 = (await upload(cookie2, NOVA, await makePng({ width: 32, height: 48, seed: 22 }))).body.data.revision.id;
        await site("POST", "/assets/revision/try", cookie2, { body: { id: id2 } });
        expect(await env.DB.prepare("SELECT revision_id FROM asset_override_trials").all()).toMatchObject({ results: [{ revision_id: id2 }] });
        // Ended: my game shows the original again; the revision is a proposal again.
        const ended = await site("POST", "/assets/revision/end-trial", cookie2, { body: { id: id2 } });
        expect(ended.status).toBe(200);
        expect(ended.body.data.revisions.find((r: any) => r.id === id2).status).toBe("proposed");
        expect((await game("/assets/overrides", admin.token)).body.data.overrides).toEqual([]);
        expect((await site("POST", "/assets/revision/end-trial", cookie2, { body: { id: id2 } })).body.error.code).toBe("NO_TRIAL");
        const log = await api("GET", `${V}/admin/log?kind=asset`, { token: admin.token });
        expect(log.body.data.entries.map((e: any) => e.action)).toEqual(["admin_asset_trial_ended", "admin_asset_trial", "admin_asset_uploaded", "admin_asset_trial", "admin_asset_uploaded"]);
    });

    it("publishing: one published revision per path, the previous one retired, the trials of it ended, the file public", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        await publishPack();
        const png1 = await makePng({ width: 32, height: 48, seed: 31 });
        const png2 = await makePng({ width: 32, height: 48, seed: 32 });
        const id1 = (await upload(cookie, NOVA, png1)).body.data.revision.id;
        const id2 = (await upload(cookie, NOVA, png2)).body.data.revision.id;
        await site("POST", "/assets/revision/try", cookie, { body: { id: id1 } });
        const g0 = await generation();
        const pub = await site("POST", "/assets/revision/publish", cookie, { body: { id: id1 } });
        expect(pub.status, JSON.stringify(pub.body)).toBe(200);
        expect(pub.body.data.live_revision).toBe(1);
        expect(pub.body.data.revisions[0].live).toBe(false);
        expect(pub.body.data.revisions.find((r: any) => r.id === id1)).toMatchObject({ status: "published", published_by: { username: "NovaAdmin" }, trials: [] });
        expect(await generation()).toBe(g0 + 1);
        expect(await env.DB.prepare("SELECT COUNT(*) AS n FROM asset_override_trials").first("n")).toBe(0);
        // Everyone gets it: the list and the file (public, immutable, ETag).
        const list = await game("/assets/overrides");
        expect(list.body.data.overrides).toMatchObject([{ path: NOVA, revision: 1, trial: false, sha256: await sha256Hex(png1), by: "NovaAdmin" }]);
        const sha1 = await sha256Hex(png1);
        const file = await game(`/assets/overrides/file?sha=${sha1}`);
        expect(file.status).toBe(200);
        expect(file.headers.get("content-type")).toBe("image/png");
        expect(file.headers.get("cache-control")).toBe("public, max-age=31536000, immutable");
        expect(file.headers.get("etag")).toBe(`"${sha1}"`);
        expect((await game(`/assets/overrides/file?sha=${sha1}`, undefined, { "if-none-match": `"${sha1}"` })).status).toBe(304);
        // The second one published: the first retired (never served any more), one published only.
        const pub2 = await site("POST", "/assets/revision/publish", cookie, { body: { id: id2 } });
        expect(pub2.body.data.revisions.find((r: any) => r.id === id1)).toMatchObject({ status: "retired", decided_by: { username: "NovaAdmin" } });
        expect(await env.DB.prepare("SELECT COUNT(*) AS n FROM asset_overrides WHERE status = 'published'").first("n")).toBe(1);
        expect((await game(`/assets/overrides/file?sha=${sha1}`)).status).toBe(404);
        expect((await game("/assets/overrides")).body.data.overrides.map((o: any) => o.revision)).toEqual([2]);
        expect((await site("POST", "/assets/revision/publish", cookie, { body: { id: id2 } })).body.error.code).toBe("REVISION_LIVE");
        // A trial of another revision replaces the published one in its administrator's list only.
        await site("POST", "/assets/revision/try", cookie, { body: { id: id1 } });
        expect((await game("/assets/overrides", admin.token)).body.data.overrides).toMatchObject([{ revision: 1, trial: true }]);
        expect((await game("/assets/overrides")).body.data.overrides).toMatchObject([{ revision: 2, trial: false }]);
        // Restoring an old revision = publishing it again.
        const back = await site("POST", "/assets/revision/publish", cookie, { body: { id: id1 } });
        expect(back.body.data.revisions.find((r: any) => r.id === id1).status).toBe("published");
        expect(back.body.data.revisions.find((r: any) => r.id === id2).status).toBe("retired");
        const log = await api("GET", `${V}/admin/log?kind=asset`, { token: admin.token });
        const published = log.body.data.entries.filter((e: any) => e.action === "admin_asset_published");
        expect(published.map((e: any) => [e.asset.revision, e.asset.previous_revision])).toEqual([
            [1, 2],
            [2, 1],
            [1, 0],
        ]);
    });

    it("a rejected revision is never served and can be neither tried nor published", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        await publishPack();
        const png = await makePng({ width: 32, height: 48, seed: 41 });
        const sha = await sha256Hex(png);
        const id = (await upload(cookie, NOVA, png)).body.data.revision.id;
        await site("POST", "/assets/revision/try", cookie, { body: { id } });
        const g = await generation();
        const rej = await site("POST", "/assets/revision/reject", cookie, { body: { id } });
        expect(rej.status).toBe(200);
        expect(rej.body.data.revisions.find((r: any) => r.id === id)).toMatchObject({ status: "rejected", trials: [], decided_by: { username: "NovaAdmin" } });
        expect(await generation()).toBe(g + 1); // its trial ended
        expect((await game(`/assets/overrides/file?sha=${sha}`, admin.token)).status).toBe(404);
        expect((await game("/assets/overrides", admin.token)).body.data.overrides).toEqual([]);
        expect((await site("POST", "/assets/revision/publish", cookie, { body: { id } })).body.error.code).toBe("REVISION_REJECTED");
        expect((await site("POST", "/assets/revision/try", cookie, { body: { id } })).body.error.code).toBe("REVISION_REJECTED");
        expect((await site("POST", "/assets/revision/reject", cookie, { body: { id } })).body.error.code).toBe("REVISION_NOT_PENDING");
        // The site still shows its file (history).
        const f = await site("GET", `/assets/revision/file?id=${id}`, cookie);
        expect(f.status).toBe(200);
        expect(bytesOf(f.body)).toEqual(png);
        expect(f.headers.get("content-disposition")).toMatch(/^inline; filename="nova-r1.png"/);
        expect((await site("GET", `/assets/revision/file?id=${id}&download=1`, cookie)).headers.get("content-disposition")).toMatch(/^attachment;/);
        // A published revision cannot be rejected either.
        const id2 = (await upload(cookie, NOVA, await makePng({ width: 32, height: 48, seed: 42 }))).body.data.revision.id;
        await site("POST", "/assets/revision/publish", cookie, { body: { id: id2 } });
        expect((await site("POST", "/assets/revision/reject", cookie, { body: { id: id2 } })).body.error.code).toBe("REVISION_NOT_PENDING");
        expect((await site("POST", "/assets/revision/publish", cookie, { body: { id: 999999 } })).status).toBe(404);
    });

    it("back to the original: the published revision retired, every trial ended, journaled as revision 0", async () => {
        const admin = await newAdmin("NovaAdmin");
        const other = await newAdmin("Orion");
        const cookie = await siteLogin(admin);
        const otherCookie = await siteLogin(other);
        await publishPack();
        const id1 = (await upload(cookie, NOVA, await makePng({ width: 32, height: 48, seed: 51 }))).body.data.revision.id;
        const id2 = (await upload(cookie, NOVA, await makePng({ width: 32, height: 48, seed: 52 }))).body.data.revision.id;
        await site("POST", "/assets/revision/publish", cookie, { body: { id: id1 } });
        await site("POST", "/assets/revision/try", otherCookie, { body: { id: id2 } });
        expect((await game("/assets/overrides", other.token)).body.data.overrides).toMatchObject([{ revision: 2, trial: true }]);
        const g = await generation();
        const res = await site("POST", "/assets/restore-original", cookie, { body: { path: NOVA } });
        expect(res.status, JSON.stringify(res.body)).toBe(200);
        expect(res.body.data.live_revision).toBe(0);
        expect(res.body.data.revisions[0]).toMatchObject({ status: "original", live: true });
        expect(res.body.data.revisions.find((r: any) => r.id === id1).status).toBe("retired");
        expect(res.body.data.revisions.find((r: any) => r.id === id2).status).toBe("proposed");
        expect(await generation()).toBe(g + 1);
        for (const t of [undefined, admin.token, other.token]) expect((await game("/assets/overrides", t)).body.data.overrides).toEqual([]);
        expect((await site("POST", "/assets/restore-original", cookie, { body: { path: NOVA } })).body.error.code).toBe("ALREADY_ORIGINAL");
        expect((await site("POST", "/assets/restore-original", cookie, { body: { path: ICON } })).status).toBe(404);
        const log = await api("GET", `${V}/admin/log?kind=asset`, { token: admin.token });
        expect(log.body.data.entries[0]).toMatchObject({
            action: "admin_asset_restored",
            asset: { path: NOVA, revision: 0, previous_revision: 1, sha256: await sha256Hex(ORIGINALS[NOVA]!), trials_ended: 1 },
        });
    });

    it("the original changed in a newer pack: the old revisions can no longer be tried or published", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        await publishPack(undefined, "2026-12-01T00:00:00.000Z");
        const id = (await upload(cookie, NOVA, await makePng({ width: 32, height: 48, seed: 61 }))).body.data.revision.id;
        const list = await files();
        list[0]!.data = await makePng({ width: 32, height: 48, seed: 999 });
        await publishPack(list, "2026-12-12T00:00:00.000Z", "2.150.0");
        const hist = await site("GET", `/assets/revisions?path=${encodeURIComponent(NOVA)}`, cookie);
        expect(hist.body.data.revisions.find((r: any) => r.id === id).base_matches).toBe(false);
        expect((await site("POST", "/assets/revision/publish", cookie, { body: { id } })).body.error.code).toBe("ORIGINAL_CHANGED");
        expect((await site("POST", "/assets/revision/try", cookie, { body: { id } })).body.error.code).toBe("ORIGINAL_CHANGED");
    });

    it("« Modifiés et propositions », the history and the counter in /social/unread", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        await publishPack();
        const id1 = (await upload(cookie, NOVA, await makePng({ width: 32, height: 48, seed: 71 }))).body.data.revision.id;
        await upload(cookie, ICON, await makePng({ width: 8, height: 8, seed: 72 }));
        await site("POST", "/assets/revision/publish", cookie, { body: { id: id1 } });
        const ch = await site("GET", "/assets/changes", cookie);
        expect(ch.status).toBe(200);
        const byPath = Object.fromEntries(ch.body.data.changes.map((c: any) => [c.path, c]));
        expect(Object.keys(byPath).sort()).toEqual([ICON, NOVA].sort());
        expect(byPath[NOVA]).toMatchObject({ in_pack: true, published: { revision: 1, base_matches: true }, proposals: [] });
        expect(byPath[ICON]).toMatchObject({ published: null, proposals: [{ revision: 1 }] });
        expect(ch.body.data.generation).toBe(await generation());
        const hist = await site("GET", `/assets/revisions?path=${encodeURIComponent(NOVA)}`, cookie);
        expect(hist.body.data.revisions.map((r: any) => [r.revision, r.status])).toEqual([
            [0, "original"],
            [1, "published"],
        ]);
        expect(hist.body.data.asset).toMatchObject({ type: "image", locked: "", width: 32, height: 48 });
        expect(hist.body.data.revisions[1].checks.length).toBeGreaterThan(5);
        expect((await site("GET", "/assets/revisions?path=sprites/none.png", cookie)).status).toBe(404);
        const player = await registerPlayer("Kestrel");
        const unread = await api("GET", `${V}/social/unread`, { token: player.token });
        expect(unread.body.data.assetsGeneration).toBe(await generation());
    });

    it("« Modifiés »: a texture whose only revision was rejected is still listed, with its number of revisions", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        await publishPack();
        const a = (await upload(cookie, ICON, await makePng({ width: 8, height: 8, seed: 91 }))).body.data.revision.id;
        expect((await site("POST", "/assets/revision/reject", cookie, { body: { id: a } })).status).toBe(200);
        let ch = (await site("GET", "/assets/changes", cookie)).body.data.changes;
        expect(ch).toHaveLength(1);
        expect(ch[0]).toMatchObject({ path: ICON, published: null, proposals: [], trials: [], revisions: 1 });
        expect(ch[0].updated_at).toMatch(/^\d{4}-\d{2}-\d{2}T/);
        await upload(cookie, ICON, await makePng({ width: 8, height: 8, seed: 92 }));
        ch = (await site("GET", "/assets/changes", cookie)).body.data.changes;
        expect(ch[0]).toMatchObject({ path: ICON, published: null, proposals: [{ revision: 2 }], revisions: 2 });
        // `since` keeps only the paths with a proposal imported since then (a scheduled task's contract).
        const since = (await site("GET", "/assets/changes?since=2000-01-01T00:00:00Z", cookie)).body.data.changes;
        expect(since.map((c: any) => [c.path, c.proposals.length])).toEqual([[ICON, 1]]);
    });

    it("the game's list has an ETag (304 while nothing changed)", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        await publishPack();
        const empty = await game("/assets/overrides");
        expect(empty.body.data).toEqual({ generation: 0, overrides: [] });
        const etag = empty.headers.get("etag")!;
        expect(etag).toMatch(/^"ao-[0-9a-f]{40}"$/);
        expect((await game("/assets/overrides", undefined, { "if-none-match": etag })).status).toBe(304);
        const id = (await upload(cookie, NOVA, await makePng({ width: 32, height: 48, seed: 81 }))).body.data.revision.id;
        expect((await game("/assets/overrides", undefined, { "if-none-match": etag })).status).toBe(304); // a proposal changes nothing
        await site("POST", "/assets/revision/publish", cookie, { body: { id } });
        const changed = await game("/assets/overrides", undefined, { "if-none-match": etag });
        expect(changed.status).toBe(200);
        expect(changed.headers.get("etag")).not.toBe(etag);
        expect((await game("/assets/overrides/file?sha=nothex")).status).toBe(404);
    });

    it("a folder's ZIP holds the published version of a replaced texture", async () => {
        const cookie = await siteLogin(await newAdmin("NovaAdmin"));
        await publishPack();
        const png = await makePng({ width: 32, height: 48, seed: 91 });
        const id = (await upload(cookie, NOVA, png)).body.data.revision.id;
        await site("POST", "/assets/revision/publish", cookie, { body: { id } });
        const res = await SELF.fetch(`${ORIGIN}${V}/site/assets/zip?folder=characters`, { headers: { cookie, "cf-connecting-ip": "10.77.0.1" } });
        expect(res.status).toBe(200);
        const zip = new Uint8Array(await res.arrayBuffer());
        expect(zip.byteLength).toBe(Number(res.headers.get("content-length")));
        const entries = listZip(zip, 10);
        expect(entries.map((e) => e.name).sort()).toEqual([NOVA, "sprites/player/nova_anim.json"].sort());
        const nova = entries.find((e) => e.name === NOVA)!;
        expect(await readEntry(zip, nova)).toEqual(png);
    });
});

// ------------------------------------------------------------------ security

describe("Textures › sécurité", () => {
    it("CSRF: an import or a decision without the site's header and origin is refused, nothing stored", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        await publishPack();
        const png = await makePng({ width: 32, height: 48, seed: 101 });
        const evil = await api("POST", `${V}/site/assets/upload?path=${encodeURIComponent(NOVA)}`, { raw: png, headers: { cookie, "content-type": "image/png", origin: "https://evil.example", "x-cosmic-site": "1" } });
        expect(evil.status).toBe(403);
        expect(evil.body.error.code).toBe("CSRF_REJECTED");
        const noHeader = await api("POST", `${V}/site/assets/upload?path=${encodeURIComponent(NOVA)}`, { raw: png, headers: { cookie, "content-type": "image/png", origin: ORIGIN } });
        expect(noHeader.status).toBe(403);
        expect(await rowCount()).toBe(0);
        const id = (await upload(cookie, NOVA, png)).body.data.revision.id;
        for (const route of ["/assets/revision/publish", "/assets/revision/try", "/assets/revision/reject"]) {
            const res = await api("POST", `${V}/site${route}`, { body: { id }, headers: { cookie, origin: ORIGIN } });
            expect(res.status, route).toBe(403);
        }
        expect((await api("POST", `${V}/site/assets/restore-original`, { body: { path: NOVA }, headers: { cookie, "x-cosmic-site": "1" } })).status).toBe(403);
        expect(await env.DB.prepare("SELECT status FROM asset_overrides").first("status")).toBe("proposed");
    });

    it("only an administrator's site session: no cookie 401, a game token is not one, the role lost 404", async () => {
        const admin = await newAdmin("NovaAdmin");
        const player = await registerPlayer("Kestrel");
        await publishPack();
        const png = await makePng({ width: 32, height: 48, seed: 111 });
        const routes: [string, string, unknown?][] = [
            ["POST", `/assets/upload?path=${encodeURIComponent(NOVA)}`],
            ["GET", `/assets/revisions?path=${encodeURIComponent(NOVA)}`],
            ["GET", "/assets/revision/file?id=1"],
            ["GET", "/assets/changes"],
            ["POST", "/assets/revision/try", { id: 1 }],
            ["POST", "/assets/revision/end-trial", { id: 1 }],
            ["POST", "/assets/revision/publish", { id: 1 }],
            ["POST", "/assets/revision/reject", { id: 1 }],
            ["POST", "/assets/restore-original", { path: NOVA }],
        ];
        for (const [method, path, body] of routes) {
            const res = await site(method, path, null, body ? { body } : method === "POST" ? { raw: png, headers: { "content-type": "image/png" } } : {});
            expect(res.status, path).toBe(401);
            for (const token of [player.token, admin.token]) {
                const r = await api(method, `${V}/site${path}`, { token, ...(body ? { body } : {}), headers: SITE });
                expect(r.status, path).toBe(401);
            }
        }
        const cookie = await siteLogin(admin);
        expect((await upload(cookie, NOVA, png)).status).toBe(201);
        await env.DB.prepare("UPDATE players SET role = 'player' WHERE id = ?1").bind(admin.id).run();
        const lost = await site("POST", "/assets/revision/publish", cookie, { body: { id: 1 } });
        expect(lost.status).toBe(404);
        expect(await env.DB.prepare("SELECT status FROM asset_overrides").first("status")).toBe("proposed");
        expect(await env.DB.prepare("SELECT COUNT(*) AS n FROM site_sessions").first("n")).toBe(0);
    });

    it("the Journal's « asset » kind lists the texture actions", async () => {
        const admin = await newAdmin("NovaAdmin");
        const cookie = await siteLogin(admin);
        await publishPack();
        const id = (await upload(cookie, NOVA, await makePng({ width: 32, height: 48, seed: 121 }))).body.data.revision.id;
        await site("POST", "/assets/revision/reject", cookie, { body: { id } });
        const res = await site("GET", "/journal?kind=asset", cookie);
        expect(res.body.data.entries.map((e: any) => e.action)).toEqual(["admin_asset_rejected", "admin_asset_uploaded"]);
        expect(res.body.data.entries[0].asset).toMatchObject({ path: NOVA, revision: 1, previous_revision: 0 });
        const all = await site("GET", "/journal?kind=all", cookie);
        expect(all.body.data.entries.map((e: any) => e.action)).toContain("admin_asset_rejected");
    });
});
