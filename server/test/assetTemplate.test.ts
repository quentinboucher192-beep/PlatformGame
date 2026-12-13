// Site de gestion, step 4 (2.150, assetTemplate.ts, pngCodec.ts, docs/online/SITE.md « Pour une IA d'images »): the
// sheet (.zip) of a texture — a valid ZIP of valid PNGs, the gabarit drawn from the animation JSON of the sheet (grid,
// anchor, ground line; nothing invented when the JSON defines no pivot), the colours of the original, the fiche in
// French and English, a locked file — and the download of the command-line tool cosmic-assets.exe.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { parseAnimation, planSheet } from "../src/assetTemplate";
import { colorsOf, encodePng, paletteOf } from "../src/pngCodec";
import { checkPngStructure } from "../src/pngCheck";
import { listZip, readEntry } from "../src/zip";
import { api } from "./helpers";
import { chunk, makePng } from "./png";
import { ICON, KRAKEN, NOVA, NOVA_ANIM, NOVA_ANIM_JSON, ORIGINALS, SOUND, V, bytesOf, createKey, newAdmin, publishPack, resetSite, site, siteLogin, upload, withKey } from "./siteFixture";

beforeEach(resetSite);

const template = (cookie: string, path: string) => site("GET", `/assets/template?path=${encodeURIComponent(path)}`, cookie);

async function unzip(body: unknown): Promise<Record<string, Uint8Array>> {
    const data = bytesOf(body);
    const out: Record<string, Uint8Array> = {};
    for (const e of listZip(data, 100)) out[e.name] = await readEntry(data, e);
    return out;
}

const text = (b: Uint8Array | undefined) => new TextDecoder().decode(b);

/** The RGBA pixels of a PNG of filter-0 RGBA rows (what encodePng and makePng write). */
async function rgba(png: Uint8Array): Promise<{ width: number; height: number; at: (x: number, y: number) => number[] }> {
    const report = checkPngStructure(png);
    expect(report.checks.every((c) => c.ok), JSON.stringify(report.checks)).toBe(true);
    const { width, height } = report.header!;
    const raw = new Uint8Array(await new Response(new Blob([report.idat!]).stream().pipeThrough(new DecompressionStream("deflate"))).arrayBuffer());
    const stride = 1 + width * 4;
    expect(raw.length).toBe(stride * height);
    for (let y = 0; y < height; y++) expect(raw[y * stride]).toBe(0);
    return { width, height, at: (x, y) => [...raw.subarray(y * stride + 1 + x * 4, y * stride + 1 + x * 4 + 4)] };
}

const GRID = [57, 240, 216, 190];
const GRID_UNUSED = [57, 240, 216, 70];
const GROUND = [255, 179, 71, 235];
const ANCHOR = [255, 77, 109, 255];
const NONE = [0, 0, 0, 0];

describe("Pour une IA d'images › the sheet", () => {
    it("a sheet: original, gabarit (grid, anchor, ground line), colours, fiche in French and English", async () => {
        const cookie = await siteLogin(await newAdmin("Painter"));
        await publishPack();
        const res = await template(cookie, NOVA);
        expect(res.status, JSON.stringify(res.body).slice(0, 300)).toBe(200);
        expect(res.headers.get("content-type")).toBe("application/zip");
        expect(res.headers.get("content-disposition")).toContain("nova-fiche.zip");
        expect(res.headers.get("cache-control")).toBe("private, no-store");
        const files = await unzip(res.body);
        expect(Object.keys(files)).toEqual(["fiche.md", "fiche.en.md", "original.png", "gabarit.png", "palette.png", "palette.txt"]);
        expect(files["original.png"]).toEqual(ORIGINALS[NOVA]);

        // The gabarit: 64 × 48, cells of 16 × 16, pivot (8, 12) in the cells a clip uses.
        const g = await rgba(files["gabarit.png"]!);
        expect([g.width, g.height]).toEqual([64, 48]);
        expect(g.at(0, 0)).toEqual(GRID); // idle, row 0 col 0
        expect(g.at(15, 5)).toEqual(GRID); // its right edge
        expect(g.at(5, 5)).toEqual(NONE);
        expect(g.at(2, 12)).toEqual(GROUND);
        expect(g.at(8, 12)).toEqual(ANCHOR);
        expect(g.at(8, 9)).toEqual(ANCHOR);
        expect(g.at(8, 8)).toEqual(NONE);
        expect(g.at(32, 0)).toEqual(GRID_UNUSED); // row 0 col 2: no clip
        expect(g.at(34, 12)).toEqual(NONE); // no ground in an unused cell
        expect(g.at(0, 16)).toEqual(GRID_UNUSED); // row 1 col 0: walk starts at col 1
        expect(g.at(2, 16 + 12)).toEqual(NONE);
        expect(g.at(16 + 8, 16 + 12)).toEqual(ANCHOR);
        expect(g.at(16 * 2 + 2, 16 + 12)).toEqual(GROUND); // walk: cols 1..3 of row 1
        expect(g.at(16 * 0 + 2, 32 + 12)).toEqual(GROUND); // land: row 2, cols 0..1

        // The colours: 32 at most, each with its share; they add up to the whole visible image.
        const lines = text(files["palette.txt"]).split("\n").filter((l) => l.startsWith("#") && /^#[0-9a-f]{6} /.test(l));
        expect(lines.length).toBeGreaterThan(0);
        expect(lines.length).toBeLessThanOrEqual(32);
        const total = lines.reduce((n, l) => n + Number(/ (\d+\.\d)%$/.exec(l)![1]), 0);
        expect(Math.abs(total - 100)).toBeLessThan(2);
        expect(text(files["palette.txt"])).toContain("Couleurs de l'original");
        const p = await rgba(files["palette.png"]!);
        expect(p.at(4, 4)[3]).toBe(255);
        expect(p.at(0, 0)).toEqual(NONE);

        const fr = text(files["fiche.md"]);
        for (const s of [
            "Chemin : `sprites/player/nova.png`",
            "Taille : 64 × 48 pixels",
            "Cases : 16 × 16 pixels",
            "Grille : 4 colonnes × 3 lignes",
            "Point d'ancrage : (8, 12)",
            "| idle | 1 | 2 | 1–2 | 6 images/s | oui |",
            "| walk | 2 | 3 | 2–4 | 12 images/s | oui |",
            "| land | 3 | 2 | 1–2 | 0,15 s au total (durée par image) | non |",
            "Exactement la même taille : 64 × 48 pixels",
            "seulement visuel",
            "cosmic-assets propose sprites/player/nova.png --file nova_v2.png",
            "Redessine cette planche de sprites",
            "l'original du jeu 2.150.0",
        ])
            expect(fr, s).toContain(s);
        expect(fr).not.toContain("verrouillé");
        const en = text(files["fiche.en.md"]);
        for (const s of ["Frames: 16 × 16 pixels", "Grid: 4 columns × 3 rows", "| walk | 2 | 3 | 2–4 | 12 frames/s | yes |", "display only", "Redraw this sprite sheet", "Anchor point: (8, 12)"])
            expect(en, s).toContain(s);
    });

    it("the published revision is the original of the sheet", async () => {
        const cookie = await siteLogin(await newAdmin("Publisher"));
        await publishPack();
        const png = await makePng({ width: 64, height: 48, seed: 77 });
        const id = (await upload(cookie, NOVA, png)).body.data.revision.id;
        expect((await site("POST", "/assets/revision/publish", cookie, { body: { id } })).status).toBe(200);
        const files = await unzip((await template(cookie, NOVA)).body);
        expect(files["original.png"]).toEqual(png);
        expect(text(files["fiche.md"])).toContain("la révision 1, publiée pour tous les joueurs");
    });

    it("no pivot in the JSON: none is drawn, the fiche says it is not defined", async () => {
        const cookie = await siteLogin(await newAdmin("NoPivot"));
        const { pivot: _p, ...anim } = NOVA_ANIM_JSON;
        await publishPack(anim);
        const files = await unzip((await template(cookie, NOVA)).body);
        const g = await rgba(files["gabarit.png"]!);
        for (let y = 0; y < g.height; y++) for (let x = 0; x < g.width; x++) expect(g.at(x, y)).not.toEqual(ANCHOR);
        expect(g.at(2, 12)).toEqual(NONE);
        expect(g.at(0, 0)).toEqual(GRID);
        expect(text(files["fiche.md"])).toContain("Point d'ancrage : non défini dans les données de cette animation");
        expect(text(files["fiche.en.md"])).toContain("Anchor point: not defined");
    });

    it("a plain image: its outline only", async () => {
        const cookie = await siteLogin(await newAdmin("Plain"));
        await publishPack();
        const files = await unzip((await template(cookie, ICON)).body);
        const g = await rgba(files["gabarit.png"]!);
        expect(g.at(0, 0)[3]).toBeGreaterThan(0);
        expect(g.at(7, 3)[3]).toBeGreaterThan(0);
        expect(g.at(3, 3)).toEqual(NONE);
        const fr = text(files["fiche.md"]);
        expect(fr).toContain("Image simple");
        expect(fr).not.toContain("## Animations");
        expect(fr).toContain("Redessine cette image (original.png)");
    });

    it("a locked file has its sheet; the fiche says it cannot be replaced", async () => {
        const cookie = await siteLogin(await newAdmin("Locked"));
        await publishPack();
        const res = await template(cookie, KRAKEN);
        expect(res.status).toBe(200);
        const files = await unzip(res.body);
        expect(text(files["fiche.md"])).toContain("## Fichier verrouillé");
        expect(text(files["fiche.md"])).not.toContain("## Renvoyer le résultat");
        expect(text(files["fiche.en.md"])).toContain("cannot be replaced");
    });

    it("only for a PNG of the pack, with the site's session or a key with « read »", async () => {
        const cookie = await siteLogin(await newAdmin("Refused"));
        await publishPack();
        for (const path of [SOUND, NOVA_ANIM]) {
            const res = await template(cookie, path);
            expect(res.status, path).toBe(409);
            expect(res.body.error.code).toBe("ASSET_NOT_IMAGE");
        }
        expect((await template(cookie, "sprites/none.png")).status).toBe(404);
        expect((await api("GET", `${V}/site/assets/template?path=${encodeURIComponent(NOVA)}`)).status).toBe(401);
        const reader = (await createKey(cookie, ["read"], "reader")).key;
        const commenter = (await createKey(cookie, ["comment"], "commenter")).key;
        expect((await withKey("GET", `/assets/template?path=${encodeURIComponent(NOVA)}`, reader)).status).toBe(200);
        expect((await withKey("GET", `/assets/template?path=${encodeURIComponent(NOVA)}`, commenter)).status).toBe(403);
    });
});

describe("Pour une IA d'images › reading the data", () => {
    it("reads an animation JSON as the game does, and never guesses a frame size", () => {
        const a = parseAnimation("a.json", JSON.stringify({ frameWidth: 32, frameHeight: 24, pivot: { x: 16, y: 20 }, clips: { run: { row: 2, count: 4 }, hit: { durations: [0.1, "x"], count: 2, loop: false } } }))!;
        expect(a.pivot).toEqual({ x: 16, y: 20 });
        expect(a.clips[0]).toMatchObject({ name: "run", row: 2, start: 0, count: 4, fps: 10, loop: true });
        expect(a.clips[1]).toMatchObject({ name: "hit", row: 0, count: 2, fps: null, loop: false });
        expect(a.clips[1]!.seconds).toBeCloseTo(0.2);
        expect(parseAnimation("b.json", JSON.stringify({ frameHeight: 16, clips: {} }))).toBeNull();
        expect(parseAnimation("c.json", "not json")).toBeNull();
        expect(parseAnimation("d.json", JSON.stringify({ frameWidth: 16, frameHeight: 16 }))!.pivot).toBeNull();
    });

    it("draws the animation named like the image, lists those of another frame size", () => {
        const main = parseAnimation("anim/boss.json", JSON.stringify({ frameWidth: 32, frameHeight: 32, pivot: [16, 30], clips: { idle: { row: 1, start: 2, count: 2 } } }))!;
        const fx = parseAnimation("anim/boss_fx.json", JSON.stringify({ frameWidth: 64, frameHeight: 64, clips: { boom: { count: 2 } } }))!;
        const plan = planSheet("sprites/boss.png", 128, 96, [fx, main]);
        expect(plan.grid).toEqual({ frameWidth: 32, frameHeight: 32, cols: 4, rows: 3 });
        expect(plan.drawn.map((a) => a.path)).toEqual(["anim/boss.json"]);
        expect(plan.others.map((a) => a.path)).toEqual(["anim/boss_fx.json"]);
        expect([...plan.used]).toEqual([0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0]);
        expect(plan.pivots.get(6)).toEqual([{ x: 16, y: 30 }]);
        // A frame larger than the image: no grid.
        expect(planSheet("x.png", 16, 16, [main]).grid).toBeNull();
    });

    it("the colours of a PNG: exact when few, alpha-weighted, transparent pixels left out (palette and tRNS too)", async () => {
        const rgbaPng = await makePng({ width: 4, height: 1, raw: new Uint8Array([0, 255, 0, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255, 0, 0, 0, 0]) });
        const scan = await colorsOf(rgbaPng);
        expect([scan.visible, scan.transparent]).toEqual([3, 1]);
        const pal = paletteOf(scan);
        expect(pal.map((c) => [c.r, c.g, c.b])).toEqual([
            [255, 0, 0],
            [0, 0, 255],
        ]);
        expect(pal[0]!.share).toBeCloseTo(2 / 3);
        const indexed = await makePng({ width: 2, height: 1, color: 3, depth: 8, before: [chunk("PLTE", new Uint8Array([255, 0, 0, 0, 255, 0])), chunk("tRNS", new Uint8Array([255, 0]))], raw: new Uint8Array([0, 0, 1]) });
        const p2 = paletteOf(await colorsOf(indexed));
        expect(p2).toEqual([{ r: 255, g: 0, b: 0, share: 1 }]);
        // Many colours (random, interlaced, 16 bits): 32 at most, the shares add up to 1.
        const many = await makePng({ width: 37, height: 23, depth: 16, color: 6, interlace: 1, seed: 9 });
        const s3 = await colorsOf(many);
        expect(s3.visible + s3.transparent).toBe(37 * 23);
        const p3 = paletteOf(s3);
        expect(p3.length).toBeLessThanOrEqual(32);
        expect(p3.reduce((n, c) => n + c.share, 0)).toBeCloseTo(1);
    });

    it("encodePng writes a PNG the server's own checks accept, row by row", async () => {
        const png = await encodePng(300, 2, (y, px) => px.fill(y ? 255 : 0));
        const img = await rgba(png);
        expect(img.at(299, 1)).toEqual([255, 255, 255, 255]);
        expect(img.at(0, 0)).toEqual(NONE);
    });
});

describe("cosmic-assets.exe", () => {
    async function release(version: string, key: number) {
        await env.DB.prepare(
            "INSERT INTO client_releases (version, version_key, platform, file_key, file_name, size, sha256, notes, published_at) VALUES (?1, ?2, 'windows', 'releases/x.exe', 'x.exe', 1, 'ab', '', '2026-12-13T00:00:00Z')",
        )
            .bind(version, key)
            .run();
    }

    it("the latest published version's tool, a clear 404 while it is not there", async () => {
        const cookie = await siteLogin(await newAdmin("Toolsmith"));
        const none = await site("GET", "/tools/cosmic-assets.exe", cookie);
        expect(none.status).toBe(404);
        expect(none.body.error.code).toBe("TOOL_NOT_PUBLISHED");
        expect((await site("GET", "/tools", cookie)).body.data.cosmic_assets).toEqual({ version: null, available: false, bytes: null, file_name: "cosmic-assets.exe" });
        await release("2.150.0", 2150000);
        await release("2.150.1", 2150001);
        const missing = await site("GET", "/tools/cosmic-assets.exe", cookie);
        expect(missing.status).toBe(404);
        expect(missing.body.error).toMatchObject({ code: "TOOL_NOT_PUBLISHED", details: { version: "2.150.1" } });
        expect(missing.body.error.message).toContain("2.150.1");
        const exe = new Uint8Array([0x4d, 0x5a, 1, 2, 3]);
        await env.STORAGE.put("tools/cosmic-assets/2.150.0/cosmic-assets.exe", new Uint8Array([0x4d, 0x5a]));
        await env.STORAGE.put("tools/cosmic-assets/2.150.1/cosmic-assets.exe", exe);
        const info = await site("GET", "/tools", cookie);
        expect(info.body.data.cosmic_assets).toEqual({ version: "2.150.1", available: true, bytes: 5, file_name: "cosmic-assets.exe" });
        const ok = await site("GET", "/tools/cosmic-assets.exe", cookie);
        expect(ok.status).toBe(200);
        expect(ok.headers.get("content-disposition")).toContain("cosmic-assets.exe");
        expect(ok.headers.get("x-cosmic-version")).toBe("2.150.1");
        expect(bytesOf(ok.body)).toEqual(exe);
        // The site's session only (a key does not download the tool), never without one.
        const { key } = await createKey(cookie, ["read"]);
        expect((await withKey("GET", "/tools/cosmic-assets.exe", key)).status).toBe(401);
        expect((await api("GET", `${V}/site/tools/cosmic-assets.exe`)).status).toBe(401);
    });
});
