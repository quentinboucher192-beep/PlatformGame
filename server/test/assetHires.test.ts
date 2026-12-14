// Site de gestion, step 6 (2.151, docs/ASSET_OVERRIDES.md « Haute résolution », docs/online/SITE.md): a texture replaced
// by a PNG 2 or 4 times the original's size. The import finds the scale (×1, ×2, ×4; ×3, another shape or a size beyond
// the game's limits refused, naming the sizes accepted; a locked file at every scale); the scale stored, in the history,
// « Modifiés et propositions » and the Journal; the game's list: an old game (no `scales`) never gets a revision whose
// scale is not 1 and its answer is that of 2.150, a new one gets them, the two ETags differ; the sheet for an image AI
// at ×2 / ×4 (original.png enlarged without smoothing, or the published revision itself, or its mean per square;
// gabarit.png at the scale; the fiche in pixels of the scale); the PNG codec on every format the game reads.

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { sha256Hex } from "../src/crypto";
import { rescalePng } from "../src/pngCodec";
import { checkPngStructure } from "../src/pngCheck";
import { listZip, readEntry } from "../src/zip";
import { api, registerPlayer } from "./helpers";
import { chunk, concat, makePng } from "./png";
import { ICON, KRAKEN, NOVA, ORIGINALS, V, bytesOf, journal, newAdmin, publishPack, resetSite, site, siteLogin, upload, type FixtureFile } from "./siteFixture";

beforeEach(resetSite);

const NONE_PX = [0, 0, 0, 0];

const DIMENSIONS_SCALED = "Résolution ×{0} de l'original (acceptées : ×1, ×2 ou ×4)";
const DIMENSIONS_BAD = "Dimensions {0} × {1} : ce fichier n'accepte que la taille de l'original, {2} × {3} pixels (×2 dépasserait {4} pixels de côté ou {5} pixels en tout).";
const DIMENSIONS_BAD2 = "Dimensions {0} × {1} : tailles acceptées pour ce fichier : {2} × {3} (×1) ou {4} × {5} (×2), la même grille à l'échelle.";
const DIMENSIONS_BAD4 = "Dimensions {0} × {1} : tailles acceptées pour ce fichier : {2} × {3} (×1), {4} × {5} (×2) ou {6} × {7} (×4), la même grille à l'échelle.";
const SCALE_TOO_BIG = "Résolution ×{0} refusée : {1} × {2} pixels dépasse les limites du jeu ({3} pixels de côté, {4} pixels en tout) ; ce fichier accepte ×{5} au plus.";

/** 8192 × 16: ×2 is 16 384 wide (the limit), ×4 would be 32 768. */
const WIDE = "sprites/backgrounds/wide.png";
/** 4100 × 4100: ×2 would be 67,24 megapixels. */
const HUGE = "sprites/backgrounds/huge.png";

/** Two large originals (grey, 1 bit, all black: small to store) beside the fixture pack. */
async function largeOriginals(): Promise<FixtureFile[]> {
    const grey = async (w: number, h: number) => makePng({ width: w, height: h, color: 0, depth: 1, raw: new Uint8Array(h * (1 + Math.ceil(w / 8))) });
    return [
        { path: WIDE, folder: "ui", type: "image", data: await grey(8192, 16), extra: { width: 8192, height: 16 } },
        { path: HUGE, folder: "ui", type: "image", data: await grey(4100, 4100), extra: { width: 4100, height: 4100 } },
    ];
}

/** The PNG header of a size with any IDAT: the size check refuses it before its pixels are ever inflated. */
const headerOnly = (width: number, height: number) => makePng({ width, height, idat: new Uint8Array([0x78, 0x9c, 3, 0, 0, 0, 0, 1]) });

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

/** Filter-0 RGBA rows of an image drawn by `px(x, y)`. */
function rowsOf(width: number, height: number, px: (x: number, y: number) => number[]): Uint8Array {
    const raw = new Uint8Array(height * (1 + width * 4));
    for (let y = 0; y < height; y++) for (let x = 0; x < width; x++) raw.set(px(x, y), y * (1 + width * 4) + 1 + x * 4);
    return raw;
}

const failedCheck = (res: { body: any }, id: string) => res.body.error.details.checks.find((c: any) => c.id === id && !c.ok);

// ------------------------------------------------------------------ import

describe("Haute résolution › import", () => {
    it("×2 and ×4 of the original are accepted with their scale; ×1 keeps its check; the history gives the sizes accepted", async () => {
        const cookie = await siteLogin(await newAdmin("Painter"));
        await publishPack();
        const x2 = await upload(cookie, NOVA, await makePng({ width: 128, height: 96, seed: 1 }));
        expect(x2.status, JSON.stringify(x2.body)).toBe(201);
        expect(x2.body.data.revision).toMatchObject({ revision: 1, width: 128, height: 96, scale: 2 });
        expect(x2.body.data.checks.find((c: any) => c.id === "dimensions")).toMatchObject({ ok: true, template: DIMENSIONS_SCALED, args: [2] });
        // The pixels inflated at the size of the file: every row of 128 RGBA pixels.
        expect(x2.body.data.checks.find((c: any) => c.id === "pixels")).toMatchObject({ ok: true, args: [96 * (1 + 128 * 4)] });
        const x4 = await upload(cookie, NOVA, await makePng({ width: 256, height: 192, seed: 2 }));
        expect(x4.status, JSON.stringify(x4.body)).toBe(201);
        expect(x4.body.data.revision.scale).toBe(4);
        const x1 = await upload(cookie, NOVA, await makePng({ width: 64, height: 48, seed: 3 }));
        expect(x1.body.data.revision.scale).toBe(1);
        expect(x1.body.data.checks.find((c: any) => c.id === "dimensions")).toMatchObject({ ok: true, template: "Mêmes dimensions que l'original : {0} × {1} pixels" });
        const rows = await env.DB.prepare("SELECT revision, scale, width, height FROM asset_overrides ORDER BY revision").all();
        expect(rows.results).toEqual([
            { revision: 1, scale: 2, width: 128, height: 96 },
            { revision: 2, scale: 4, width: 256, height: 192 },
            { revision: 3, scale: 1, width: 64, height: 48 },
        ]);
        // The Journal says the scale of each import.
        expect((await journal("admin_asset_uploaded")).map((e) => e.details.asset.scale)).toEqual([1, 4, 2]);
        // The history: the scale of each version, the sizes an import may have.
        const h = await site("GET", `/assets/revisions?path=${encodeURIComponent(NOVA)}`, cookie);
        expect(h.body.data.asset.accepted_sizes).toEqual([
            { scale: 1, width: 64, height: 48 },
            { scale: 2, width: 128, height: 96 },
            { scale: 4, width: 256, height: 192 },
        ]);
        expect(h.body.data.revisions.map((r: any) => r.scale)).toEqual([1, 2, 4, 1]);
        // A locked file accepts none.
        const locked = await site("GET", `/assets/revisions?path=${encodeURIComponent(KRAKEN)}`, cookie);
        expect(locked.body.data.asset.accepted_sizes).toEqual([]);
    });

    it("refuses ×3, another shape, ×8, a scale beyond the game's limits (naming the largest accepted) and a locked file at every scale", async () => {
        const cookie = await siteLogin(await newAdmin("Refused"));
        await publishPack(undefined, undefined, await largeOriginals());
        const cases: [string, string, Uint8Array, string, (string | number)[]][] = [
            ["×3", NOVA, await makePng({ width: 192, height: 144, seed: 4 }), DIMENSIONS_BAD4, [192, 144, 64, 48, 128, 96, 256, 192]],
            ["×8", NOVA, await headerOnly(512, 384), DIMENSIONS_BAD4, [512, 384, 64, 48, 128, 96, 256, 192]],
            ["×2 wide, ×1 high", NOVA, await makePng({ width: 128, height: 48, seed: 5 }), DIMENSIONS_BAD4, [128, 48, 64, 48, 128, 96, 256, 192]],
            ["smaller", NOVA, await makePng({ width: 32, height: 24, seed: 6 }), DIMENSIONS_BAD4, [32, 24, 64, 48, 128, 96, 256, 192]],
            // 8192 × 16: ×4 would be 32 768 pixels wide.
            ["×4 too wide", WIDE, await headerOnly(32768, 64), SCALE_TOO_BIG, [4, 32768, 64, 16384, 67108864, 2]],
            ["×3 of a ×2-at-most", WIDE, await headerOnly(24576, 48), DIMENSIONS_BAD2, [24576, 48, 8192, 16, 16384, 32]],
            // 4100 × 4100: ×2 would be 67 240 000 pixels.
            ["×2 too many pixels", HUGE, await headerOnly(8200, 8200), SCALE_TOO_BIG, [2, 8200, 8200, 16384, 67108864, 1]],
            ["×3 of a ×1-only", HUGE, await headerOnly(12300, 12300), DIMENSIONS_BAD, [12300, 12300, 4100, 4100, 16384, 67108864]],
        ];
        for (const [what, path, png, template, args] of cases) {
            const res = await upload(cookie, path, png);
            expect(res.status, what).toBe(422);
            const dims = failedCheck(res, "dimensions");
            expect(dims, what).toMatchObject({ template, args });
            // Never inflated: the size is refused first.
            expect(res.body.error.details.checks.find((c: any) => c.id === "pixels"), what).toBeUndefined();
        }
        // The French text names the limits the French way.
        const tooBig = failedCheck(await upload(cookie, WIDE, await headerOnly(32768, 64)), "dimensions");
        expect(tooBig.text).toBe("Résolution ×4 refusée : 32 768 × 64 pixels dépasse les limites du jeu (16 384 pixels de côté, 67 108 864 pixels en tout) ; ce fichier accepte ×2 au plus.");
        // ×2 at the very limit is accepted (16 384 pixels wide).
        const edge = await upload(cookie, WIDE, await makePng({ width: 16384, height: 32, color: 0, depth: 1, raw: new Uint8Array(32 * (1 + 2048)) }));
        expect(edge.status, JSON.stringify(edge.body)).toBe(201);
        expect(edge.body.data.revision.scale).toBe(2);
        // A locked file stays refused at every scale.
        for (const size of [16, 32, 64]) {
            const res = await upload(cookie, KRAKEN, await makePng({ width: size, height: size, seed: size }));
            expect(res.status).toBe(422);
            expect(failedCheck(res, "unlocked")).toBeTruthy();
        }
        expect(await env.DB.prepare("SELECT COUNT(*) AS n FROM asset_overrides").first("n")).toBe(1);
    }, 30_000); // 2.154: the large originals (16 384 wide, 16,8 megapixels) take a few seconds to pack
});

// ------------------------------------------------------------------ the game

describe("Haute résolution › le jeu", () => {
    const list = (q = "", token?: string, headers: Record<string, string> = {}) => api("GET", `${V}/assets/overrides${q}`, { token, headers });

    it("an old game never gets a revision whose scale is not 1, and its answer is unchanged; a new one gets them; the ETags differ", async () => {
        const admin = await newAdmin("Publisher");
        const cookie = await siteLogin(admin);
        await publishPack();
        const novaPng = await makePng({ width: 128, height: 96, seed: 10 });
        const iconPng = await makePng({ width: 8, height: 8, seed: 11 });
        const nova = (await upload(cookie, NOVA, novaPng)).body.data.revision.id;
        const icon = (await upload(cookie, ICON, iconPng)).body.data.revision.id;
        for (const id of [nova, icon]) expect((await site("POST", "/assets/revision/publish", cookie, { body: { id } })).status).toBe(200);

        const old = await list();
        expect(old.status).toBe(200);
        // Exactly the entries of 2.150: no `scale`, the ×2 left out (the old game keeps its original of nova.png).
        expect(old.body.data.overrides).toEqual([
            {
                path: ICON,
                revision: 1,
                sha256: await sha256Hex(iconPng),
                bytes: iconPng.byteLength,
                width: 8,
                height: 8,
                baseSha256: await sha256Hex(ORIGINALS[ICON]!),
                trial: false,
                publishedAt: expect.any(String),
                by: "Publisher",
            },
        ]);
        const fresh = await list("?scales=1,2,4");
        expect(fresh.body.data.overrides.map((o: any) => [o.path, o.revision, o.scale, o.width, o.height])).toEqual([
            [NOVA, 1, 2, 128, 96],
            [ICON, 1, 1, 8, 8],
        ]);
        const oldTag = old.headers.get("etag")!;
        const freshTag = fresh.headers.get("etag")!;
        expect(oldTag).toMatch(/^"ao-[0-9a-f]{40}"$/);
        expect(freshTag).not.toBe(oldTag);
        expect((await list("?scales=1,2,4", undefined, { "if-none-match": freshTag })).status).toBe(304);
        expect((await list("?scales=1,2,4", undefined, { "if-none-match": oldTag })).status).toBe(200);
        expect((await list("", undefined, { "if-none-match": freshTag })).status).toBe(200);
        expect((await list("", undefined, { "if-none-match": oldTag })).status).toBe(304);
        // `scales=1`: the same revisions as an old game, with their scale, under another ETag; unknown values ignored.
        const one = await list("?scales=1");
        expect(one.body.data.overrides).toMatchObject([{ path: ICON, scale: 1 }]);
        expect(one.headers.get("etag")).not.toBe(oldTag);
        expect((await list("?scales=3,abc,99,-2")).body.data.overrides.map((o: any) => o.path)).toEqual([ICON]);
        expect((await list("?scales=4,2")).body.data.overrides.map((o: any) => o.scale)).toEqual([2, 1]);
        // The ×2 file is served to whoever asks for it by its hash (only a new game knows it).
        const file = await api("GET", `${V}/assets/overrides/file?sha=${await sha256Hex(novaPng)}`);
        expect(file.status).toBe(200);
        expect(bytesOf(file.body)).toEqual(novaPng);
    });

    it("an administrator trying a ×2 over a published ×1: an old game of theirs keeps the published ×1", async () => {
        const admin = await newAdmin("Tester");
        const player = await registerPlayer("Kestrel");
        const cookie = await siteLogin(admin);
        await publishPack();
        const live = (await upload(cookie, NOVA, await makePng({ width: 64, height: 48, seed: 20 }))).body.data.revision.id;
        await site("POST", "/assets/revision/publish", cookie, { body: { id: live } });
        const hires = (await upload(cookie, NOVA, await makePng({ width: 256, height: 192, seed: 21 }))).body.data.revision.id;
        expect((await site("POST", "/assets/revision/try", cookie, { body: { id: hires } })).status).toBe(200);
        expect((await list("", admin.token)).body.data.overrides).toMatchObject([{ path: NOVA, revision: 1, trial: false }]);
        expect((await list("?scales=1,2,4", admin.token)).body.data.overrides).toMatchObject([{ path: NOVA, revision: 2, trial: true, scale: 4 }]);
        expect((await list("?scales=1,2,4", player.token)).body.data.overrides).toMatchObject([{ path: NOVA, revision: 1, trial: false, scale: 1 }]);
    });

    it("« Modifiés et propositions » and the Journal carry the scale", async () => {
        const cookie = await siteLogin(await newAdmin("Journalist"));
        await publishPack();
        const id = (await upload(cookie, NOVA, await makePng({ width: 128, height: 96, seed: 30 }))).body.data.revision.id;
        await upload(cookie, NOVA, await makePng({ width: 256, height: 192, seed: 31 }));
        await site("POST", "/assets/revision/publish", cookie, { body: { id } });
        const changes = await site("GET", "/assets/changes", cookie);
        const c = changes.body.data.changes.find((x: any) => x.path === NOVA);
        expect(c.published).toMatchObject({ revision: 1, scale: 2 });
        expect(c.proposals).toMatchObject([{ revision: 2, scale: 4 }]);
        expect((await journal("admin_asset_published"))[0]!.details.asset).toMatchObject({ path: NOVA, revision: 1, scale: 2, width: 128, height: 96, previous_revision: 0 });
        // The Journal as the site and the game read it (GET …/journal): the scale too.
        const log = await site("GET", "/journal?kind=asset", cookie);
        expect(log.body.data.entries.map((e: any) => [e.action, e.asset.revision, e.asset.scale])).toEqual([
            ["admin_asset_published", 1, 2],
            ["admin_asset_uploaded", 2, 4],
            ["admin_asset_uploaded", 1, 2],
        ]);
        // Back to the original: the original's scale, 1.
        await site("POST", "/assets/restore-original", cookie, { body: { path: NOVA } });
        expect((await journal("admin_asset_restored"))[0]!.details.asset).toMatchObject({ revision: 0, scale: 1, previous_revision: 1 });
    });
});

// ------------------------------------------------------------------ the sheet for an image AI

describe("Haute résolution › fiche pour une IA d'images", () => {
    const template = (cookie: string, path: string, scale?: number | string) =>
        site("GET", `/assets/template?path=${encodeURIComponent(path)}${scale === undefined ? "" : `&scale=${scale}`}`, cookie);
    const GRID = [57, 240, 216, 190];
    const GROUND = [255, 179, 71, 235];
    const ANCHOR = [255, 77, 109, 255];
    const NONE = [0, 0, 0, 0];

    it("×2: original.png enlarged without smoothing, gabarit.png at ×2, the fiche in pixels of ×2", async () => {
        const cookie = await siteLogin(await newAdmin("Painter"));
        await publishPack();
        const res = await template(cookie, NOVA, 2);
        expect(res.status, JSON.stringify(res.body).slice(0, 300)).toBe(200);
        expect(res.headers.get("content-disposition")).toContain("nova-fiche-x2.zip");
        const files = await unzip(res.body);
        const orig = await rgba(ORIGINALS[NOVA]!);
        const big = await rgba(files["original.png"]!);
        expect([big.width, big.height]).toEqual([128, 96]);
        for (const [x, y] of [
            [0, 0],
            [5, 7],
            [63, 47],
            [31, 20],
        ] as const)
            for (const [dx, dy] of [
                [0, 0],
                [1, 0],
                [0, 1],
                [1, 1],
            ] as const)
                expect(big.at(2 * x + dx, 2 * y + dy)).toEqual(orig.at(x, y));
        // The gabarit: each pixel of the ×1 drawing a 2 × 2 square (lines, anchor and ground as thick as a pixel of the original).
        const g = await rgba(files["gabarit.png"]!);
        expect([g.width, g.height]).toEqual([128, 96]);
        expect(g.at(0, 0)).toEqual(GRID);
        expect(g.at(1, 1)).toEqual(GRID);
        expect(g.at(2, 2)).toEqual(NONE);
        expect(g.at(31, 10)).toEqual(GRID); // the right edge of the first cell (x 15 at ×1)
        expect(g.at(16, 24)).toEqual(ANCHOR);
        expect(g.at(17, 25)).toEqual(ANCHOR);
        expect(g.at(16, 18)).toEqual(ANCHOR); // (8, 9) at ×1
        expect(g.at(16, 16)).toEqual(NONE);
        expect(g.at(4, 24)).toEqual(GROUND);
        expect(g.at(5, 25)).toEqual(GROUND);
        const fr = text(files["fiche.md"]);
        for (const s of [
            "Taille : 128 × 96 pixels, ×2 de l'original (64 × 48 pixels)",
            "Cases : 32 × 32 pixels",
            "Grille : 4 colonnes × 3 lignes",
            "Tailles acceptées à l'import : 64 × 48 (×1), 128 × 96 (×2), 256 × 192 (×4)",
            "Point d'ancrage : (16, 24)",
            "la ligne du sol passe à y = 24",
            "1. Exactement 128 × 96 pixels, en PNG : ×2 de l'original, la même grille à cette échelle.",
            "2. La même grille : chaque image reste dans sa case de 32 × 32",
            "6. Haute résolution : le jeu dessine cette image à la taille de l'original (un pixel de l'original = 2 × 2 pixels ici)",
            "l'image actuelle agrandie ×2 sans lissage (chaque pixel devient un carré de 2 × 2)",
            "chaque trait de `gabarit.png` a l'épaisseur d'un pixel de l'original (2 pixels)",
            "un PNG de 128 × 96 pixels découpé en cases de 32 × 32 pixels (4 colonnes × 3 lignes)",
            "un pixel de l'original vaut 2 × 2 pixels ici",
        ])
            expect(fr, s).toContain(s);
        const en = text(files["fiche.en.md"]);
        for (const s of ["Size: 128 × 96 pixels, ×2 the original (64 × 48 pixels)", "Frames: 32 × 32 pixels", "Sizes accepted on import: 64 × 48 (×1)", "enlarged ×2 without smoothing", "6. High resolution"])
            expect(en, s).toContain(s);
        // The colours are those of what the players see, whatever the scale.
        const one = await unzip((await template(cookie, NOVA)).body);
        expect(text(files["palette.txt"])).toBe(text(one["palette.txt"]));
        expect(text(one["fiche.md"])).toContain("Tailles acceptées à l'import : 64 × 48 (×1), 128 × 96 (×2), 256 × 192 (×4)");
        expect(text(one["fiche.md"])).not.toContain("Haute résolution");
    });

    it("×4: 256 × 192; a plain image too", async () => {
        const cookie = await siteLogin(await newAdmin("Painter"));
        await publishPack();
        const files = await unzip((await template(cookie, NOVA, 4)).body);
        expect((await rgba(files["original.png"]!)).width).toBe(256);
        expect((await rgba(files["gabarit.png"]!)).height).toBe(192);
        expect(text(files["fiche.md"])).toContain("Cases : 64 × 64 pixels");
        const icon = await unzip((await template(cookie, ICON, 4)).body);
        const g = await rgba(icon["gabarit.png"]!);
        expect([g.width, g.height]).toEqual([32, 32]);
        expect(g.at(3, 3)[3]).toBeGreaterThan(0); // the outline, 4 pixels thick
        expect(g.at(4, 4)).toEqual(NONE);
        expect(text(icon["fiche.md"])).toContain("en gardant exactement sa taille (32 × 32 pixels)");
    });

    it("a published ×4: ×4 gives it as it is, ×2 and ×1 the mean of each square (alpha-weighted); a published ×2 is enlarged for ×4", async () => {
        const cookie = await siteLogin(await newAdmin("Painter"));
        await publishPack();
        // 256 × 192: each 4 × 4 square of one colour, but the first: transparent red on its left half, blue on its right.
        const color = (x: number, y: number) => [(x * 7) & 255, (y * 13) & 255, 100, 255];
        const px = (x: number, y: number) => (x < 4 && y < 4 ? (x < 2 ? [255, 0, 0, 0] : [0, 0, 255, 255]) : color(x >> 2, y >> 2));
        const hires = await makePng({ width: 256, height: 192, raw: rowsOf(256, 192, px) });
        const id = (await upload(cookie, NOVA, hires)).body.data.revision.id;
        expect((await site("POST", "/assets/revision/publish", cookie, { body: { id } })).status).toBe(200);

        const x4 = await unzip((await template(cookie, NOVA, 4)).body);
        expect(x4["original.png"]).toEqual(hires);
        expect(text(x4["fiche.md"])).toContain("la révision 1, publiée pour tous les joueurs (×4 de l'original)");
        expect(text(x4["fiche.md"])).toContain("- `original.png` : l'image actuelle, à redessiner.");

        const x1 = await unzip((await template(cookie, NOVA)).body);
        const one = await rgba(x1["original.png"]!);
        expect([one.width, one.height]).toEqual([64, 48]);
        expect(one.at(0, 0)).toEqual([0, 0, 255, 128]); // no red: the transparent half lends no colour
        expect(one.at(5, 3)).toEqual(color(5, 3));
        expect(one.at(63, 47)).toEqual(color(63, 47));
        expect(text(x1["fiche.md"])).toContain("l'image actuelle (×4 de l'original) réduite à ×1, chaque carré de 4 × 4 pixels ramené à sa moyenne");
        expect(text(x1["fiche.md"])).toContain("Taille : 64 × 48 pixels");

        const x2 = await unzip((await template(cookie, NOVA, 2)).body);
        const two = await rgba(x2["original.png"]!);
        expect([two.width, two.height]).toEqual([128, 96]);
        expect(two.at(0, 0)).toEqual(NONE);
        expect(two.at(1, 0)).toEqual([0, 0, 255, 255]);
        expect(two.at(10, 6)).toEqual(color(5, 3));

        const half = await makePng({ width: 128, height: 96, raw: rowsOf(128, 96, (x, y) => color(x >> 1, y >> 1)) });
        const id2 = (await upload(cookie, NOVA, half)).body.data.revision.id;
        await site("POST", "/assets/revision/publish", cookie, { body: { id: id2 } });
        const up = await unzip((await template(cookie, NOVA, 4)).body);
        const four = await rgba(up["original.png"]!);
        expect(four.at(4 * 5 + 3, 4 * 3 + 1)).toEqual(color(5, 3));
        expect(text(up["fiche.md"])).toContain("agrandie ×2 sans lissage");
    });

    it("refused: a scale that is not 1, 2 or 4; a locked file above ×1; a scale beyond the game's limits (with the sizes accepted)", async () => {
        const cookie = await siteLogin(await newAdmin("Refused"));
        await publishPack(undefined, undefined, await largeOriginals());
        for (const bad of [3, 0, 8, "x", "2.0"]) expect((await template(cookie, NOVA, bad)).status, String(bad)).toBe(400);
        const locked = await template(cookie, KRAKEN, 2);
        expect(locked.status).toBe(409);
        expect(locked.body.error.code).toBe("ASSET_LOCKED");
        expect((await template(cookie, KRAKEN, 1)).status).toBe(200);
        const wide = await template(cookie, WIDE, 4);
        expect(wide.status).toBe(409);
        expect(wide.body.error).toMatchObject({ code: "SCALE_NOT_ALLOWED", details: { scales: [1, 2] } });
        expect(wide.body.error.message).toContain("8192 × 16 (×1), 16384 × 32 (×2)");
        const ok = await template(cookie, WIDE, 2);
        expect(ok.status).toBe(200);
        expect((await rgba((await unzip(ok.body))["gabarit.png"]!)).width).toBe(16384);
        // An original beyond what a sheet reads (16 megapixels): none at any scale.
        expect((await template(cookie, HUGE, 2)).body.error.code).toBe("ASSET_TOO_LARGE");
    });
});

// ------------------------------------------------------------------ the codec

describe("Haute résolution › PNG codec", () => {
    /** Adam7's passes of an image drawn by `px` (RGBA 8 bits), filter 0. */
    function adam7Rows(width: number, height: number, px: (x: number, y: number) => number[]): Uint8Array {
        const passes = [
            [0, 0, 8, 8],
            [4, 0, 8, 8],
            [0, 4, 4, 8],
            [2, 0, 4, 4],
            [0, 2, 2, 4],
            [1, 0, 2, 2],
            [0, 1, 1, 2],
        ];
        const rows: Uint8Array[] = [];
        for (const [x0, y0, dx, dy] of passes) {
            for (let y = y0!; y < height; y += dy!) {
                const xs: number[] = [];
                for (let x = x0!; x < width; x += dx!) xs.push(x);
                if (!xs.length) continue;
                const row = new Uint8Array(1 + xs.length * 4);
                xs.forEach((x, i) => row.set(px(x, y), 1 + 4 * i));
                rows.push(row);
            }
        }
        return concat(...rows);
    }

    it("enlarges and reduces every format the game reads alike: interlaced, palette with tRNS, grey, 16 bits", async () => {
        const W = 11;
        const H = 9;
        const px = (x: number, y: number) => [(x * 23 + y) & 255, (y * 31) & 255, (x * y) & 255, (x + y) % 3 ? 255 : 0];
        const plain = await makePng({ width: W, height: H, raw: rowsOf(W, H, px) });
        const interlaced = await makePng({ width: W, height: H, interlace: 1, raw: adam7Rows(W, H, px) });
        const reference = await rescalePng(plain, 1, 4, 1 << 24);
        expect(await rescalePng(interlaced, 1, 4, 1 << 24)).toEqual(reference);
        const big = await rgba(reference);
        expect([big.width, big.height]).toEqual([44, 36]);
        expect(big.at(4 * 7 + 3, 4 * 2)).toEqual(px(7, 2));

        // A palette of 4 colours (2 bits), the third transparent: the same as its RGBA.
        const plte = [10, 20, 30, 200, 100, 50, 0, 255, 0, 9, 9, 9];
        const trns = [255, 255, 0];
        const index = (x: number, y: number) => (x + 2 * y) % 4;
        const packed = new Uint8Array(H * 4);
        for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) packed[y * 4 + 1 + (x >> 2)]! |= index(x, y) << (6 - 2 * (x & 3));
        const palette = await makePng({ width: W, height: H, color: 3, depth: 2, before: [chunk("PLTE", new Uint8Array(plte)), chunk("tRNS", new Uint8Array(trns))], raw: packed });
        const asRgba = (x: number, y: number) => {
            const i = index(x, y);
            return [plte[3 * i]!, plte[3 * i + 1]!, plte[3 * i + 2]!, trns[i] ?? 255];
        };
        expect(await rescalePng(palette, 1, 2, 1 << 24)).toEqual(await rescalePng(await makePng({ width: W, height: H, raw: rowsOf(W, H, asRgba) }), 1, 2, 1 << 24));

        // 16 bits per channel: brought to 8 (the high byte), as the game does.
        const deep = new Uint8Array(H * (1 + W * 8));
        for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) px(x, y).forEach((v, c) => deep.set([v, 0x5a], y * (1 + W * 8) + 1 + x * 8 + 2 * c));
        expect(await rescalePng(await makePng({ width: W, height: H, depth: 16, raw: deep }), 1, 2, 1 << 24)).toEqual(await rescalePng(plain, 1, 2, 1 << 24));

        // Reduced: the alpha-weighted mean of each square; a square fully transparent stays so.
        const quad = await makePng({
            width: 4,
            height: 2,
            raw: rowsOf(4, 2, (x, y) => (x < 2 ? [0, 0, 0, 0] : x === 2 && y === 0 ? [200, 0, 0, 255] : [0, 100, 0, 255])),
        });
        const small = await rgba(await rescalePng(quad, 2, 1, 1 << 24));
        expect([small.width, small.height]).toEqual([2, 1]);
        expect(small.at(0, 0)).toEqual(NONE_PX);
        expect(small.at(1, 0)).toEqual([50, 75, 0, 255]);
        // The same scale: the file itself.
        expect(await rescalePng(plain, 2, 2, 1 << 24)).toBe(plain);
    });
});
