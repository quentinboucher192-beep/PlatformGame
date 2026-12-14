// The checks of a PNG imported on the site de gestion to replace a texture of the game (assetOverrides.ts,
// docs/online/SITE.md « Textures remplacées »). The game reads its textures with SDL3_image built on stb_image
// (cmake/Dependencies.cmake: SDLIMAGE_BACKEND_STB, no libpng), then converts every surface to RGBA32
// (engine/resources/ResourceManager.cpp); a file passes here only if that decoder reads it the way a browser
// shows it, so that the site's « avant / après » is what the players will see:
//   - the signature, IHDR first (13 bytes), every chunk whole with its right CRC-32, IEND last, nothing after;
//   - the colour formats stb_image reads: grey 1/2/4/8/16 bits, RGB 8/16, palette 1/2/4/8, grey + alpha 8/16,
//     RGBA 8/16 (16 bits are brought down to 8 by the game); no APNG (acTL, fcTL, fdAT: the game would show the
//     first image only); no unknown critical chunk (CgBI…); PLTE, tRNS and IDAT where stb_image wants them
//     (it refuses tRNS on an image with alpha, tRNS after IDAT or before PLTE, a palette image without PLTE);
//   - the pixels: the IDAT stream inflated completely (DecompressionStream "deflate", zlib with its Adler-32)
//     gives exactly the bytes the size and the format call for (one filter byte 0–4 per row, Adam7 passes when
//     interlaced) — never more, never fewer.
// Every check comes back with a French text (`text`), the template it was written from and its arguments
// (`template`, `args`): the site shows the template in the language in use (server/site/fiche.js lists them,
// test/siteI18n.test.ts checks that it lists every one of them).

export interface Check {
    id: string;
    ok: boolean;
    text: string;
    template: string;
    args: (string | number)[];
}

/** At most this many bytes of PNG (×1, ×2 and ×4 alike: 16 MiB was already the limit of 2.149). */
export const PNG_MAX_BYTES = 16 * 1024 * 1024;

// ------------------------------------------------------------------ 2.151: high resolution (×2, ×4)

/** The resolutions a replacement may have over its original: exactly width·s × height·s, the same s on both axes. */
export const SCALES = [1, 2, 4] as const;
export type Scale = (typeof SCALES)[number];
/**
 * The GPU's and memory's limits of a ×2 or ×4 texture: each side, and its pixels (256 MiB once decoded in RGBA). 2.154:
 * 16 384 and 67 108 864 (8192 and 16 777 216 before; engine/resources/HighRes.h): a giant boss's sheet takes ×2, and a
 * graphics card holding less than a file's side reads it smaller. The games before 2.154 skip what is beyond their limits.
 */
export const SCALE_MAX_SIDE = 16_384;
export const SCALE_MAX_PIXELS = 67_108_864;

/**
 * The scales an original of `w × h` accepts, ascending: ×1 always (the game already ships that size), ×2 and ×4 only
 * when both sides stay ≤ SCALE_MAX_SIDE and the pixels ≤ SCALE_MAX_PIXELS. A larger scale needs every smaller one.
 */
export function allowedScales(w: number, h: number): Scale[] {
    return SCALES.filter((s) => s === 1 || (w * s <= SCALE_MAX_SIDE && h * s <= SCALE_MAX_SIDE && w * s * (h * s) <= SCALE_MAX_PIXELS));
}

/** Whether `v` is one of SCALES. */
export const isScale = (v: unknown): v is Scale => typeof v === "number" && (SCALES as readonly number[]).includes(v);

/** The whole multiple of the original's size an image of `w × h` is (the same on both axes), or null. */
export function multipleOf(w: number, h: number, ow: number, oh: number): number | null {
    if (ow <= 0 || oh <= 0 || w % ow !== 0 || h % oh !== 0) return null;
    const k = w / ow;
    return k >= 1 && h / oh === k ? k : null;
}

/**
 * The size check of an imported PNG against its original: ×1 (« Mêmes dimensions… »), ×2 or ×4 within the limits
 * (« Résolution ×s… »); else refused, naming the sizes this file accepts. `scale`: the image's, when accepted.
 */
export function dimensionsCheck(header: { width: number; height: number }, original: { width: number; height: number }): { check: Check; scale: Scale | null } {
    const { width: w, height: h } = header;
    const { width: ow, height: oh } = original;
    const allowed = allowedScales(ow, oh);
    const k = multipleOf(w, h, ow, oh);
    if (k === 1) return { check: check("dimensions", true, "dimensionsOk", w, h), scale: 1 };
    if (k !== null && isScale(k) && allowed.includes(k)) return { check: check("dimensions", true, "dimensionsScaled", k), scale: k };
    if (k !== null && isScale(k))
        return { check: check("dimensions", false, "scaleTooBig", k, w, h, SCALE_MAX_SIDE, SCALE_MAX_PIXELS, allowed[allowed.length - 1]!), scale: null };
    const sizes = allowed.flatMap((s) => [ow * s, oh * s]);
    if (allowed.length === 1) return { check: check("dimensions", false, "dimensionsBad", w, h, ow, oh, SCALE_MAX_SIDE, SCALE_MAX_PIXELS), scale: null };
    return { check: check("dimensions", false, allowed.length === 2 ? "dimensionsBad2" : "dimensionsBad4", w, h, ...sizes), scale: null };
}

const SIGNATURE = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a];

/** Every French template a check may use (the site translates them: server/site/fiche.js). */
export const CHECK_TEXTS = {
    assetOk: "Asset du paquet actuel : image PNG de {0} × {1} pixels",
    assetMissing: "Ce chemin n'est pas dans le paquet d'assets actuel.",
    assetNoPack: "Aucun paquet d'assets n'est encore publié.",
    assetType: "Seules les images PNG peuvent être remplacées : cet asset est de type « {0} ».",
    assetNotPng: "L'original n'est pas un fichier PNG lisible : il ne peut pas être remplacé.",
    unlockedOk: "Affichage seulement : la simulation et les replays ne lisent pas ce fichier, les records restent valables.",
    locked: "Fichier verrouillé ({0}) : le jeu s'en sert comme donnée (simulation, replays ou table), il ne peut pas être remplacé.",
    weightOk: "Poids : {0} Ko, au plus 16 Mo",
    weightTooBig: "Fichier trop lourd : plus de 16 Mo.",
    weightEmpty: "Fichier vide.",
    signatureOk: "Signature PNG",
    signatureBad: "Pas un fichier PNG : sa signature manque.",
    headerOk: "En-tête IHDR en premier : {0} × {1} pixels",
    headerMissing: "En-tête IHDR absent ou mal placé : il doit suivre la signature.",
    headerCrc: "En-tête IHDR abîmé : CRC faux.",
    headerBad: "En-tête IHDR invalide : méthode de compression, de filtre ou d'entrelacement inconnue.",
    headerEmpty: "Image vide : 0 pixel de large ou de haut.",
    chunksOk: "{0} blocs entiers, CRC justes, jusqu'à IEND",
    chunkCrc: "Bloc « {0} » abîmé : CRC faux (octet {1}).",
    chunkTruncated: "Fichier tronqué : le bloc « {0} » dépasse la fin du fichier (octet {1}).",
    chunkNoEnd: "Fichier tronqué : le bloc de fin IEND manque.",
    chunkType: "Type de bloc invalide à l'octet {0}.",
    chunkTrailing: "{0} octets suivent la fin du PNG (IEND) : ils ne font pas partie de l'image.",
    chunkCritical: "Bloc critique inconnu « {0} » : le jeu refuserait l'image.",
    chunkRepeated: "Bloc « {0} » répété.",
    chunkMisplaced: "Bloc « {0} » mal placé : le jeu refuserait l'image.",
    chunkIdatSplit: "Données d'image (IDAT) coupées par d'autres blocs.",
    chunkNoIdat: "Aucune donnée d'image (bloc IDAT).",
    chunkPalette: "Palette (PLTE) invalide pour ce format de couleur.",
    chunkNoPalette: "Image à palette sans palette (PLTE).",
    chunkTransparency: "Transparence (tRNS) invalide pour ce format : le jeu refuserait l'image.",
    chunkEnd: "Bloc de fin IEND invalide (il doit être vide).",
    stillOk: "Image fixe (pas d'APNG)",
    animated: "PNG animé (APNG, bloc « {0} ») : le jeu n'en montrerait que la première image ; enregistre une image fixe.",
    formatRgba: "Format lu par le jeu : RVBA, {0} bits par canal",
    formatRgb: "Format lu par le jeu : RVB, {0} bits par canal",
    formatGrey: "Format lu par le jeu : niveaux de gris, {0} bits",
    formatGreyAlpha: "Format lu par le jeu : gris avec transparence, {0} bits par canal",
    formatPalette: "Format lu par le jeu : palette de {0} couleurs, {1} bits par pixel",
    formatBad: "Format de couleur que le jeu ne lit pas (type {0}, {1} bits).",
    depth16: "16 bits par canal : le jeu les affiche en 8 bits.",
    dimensionsOk: "Mêmes dimensions que l'original : {0} × {1} pixels",
    // 2.151: ×2 and ×4 of the original accepted (allowedScales); a size refused names those this file accepts.
    dimensionsScaled: "Résolution ×{0} de l'original (acceptées : ×1, ×2 ou ×4)",
    dimensionsBad: "Dimensions {0} × {1} : ce fichier n'accepte que la taille de l'original, {2} × {3} pixels (×2 dépasserait {4} pixels de côté ou {5} pixels en tout).",
    dimensionsBad2: "Dimensions {0} × {1} : tailles acceptées pour ce fichier : {2} × {3} (×1) ou {4} × {5} (×2), la même grille à l'échelle.",
    dimensionsBad4: "Dimensions {0} × {1} : tailles acceptées pour ce fichier : {2} × {3} (×1), {4} × {5} (×2) ou {6} × {7} (×4), la même grille à l'échelle.",
    scaleTooBig: "Résolution ×{0} refusée : {1} × {2} pixels dépasse les limites du jeu ({3} pixels de côté, {4} pixels en tout) ; ce fichier accepte ×{5} au plus.",
    pixelsOk: "Décompression complète : {0} octets de pixels, exactement la taille attendue",
    pixelsUnreadable: "Données d'image illisibles : la décompression a échoué.",
    pixelsShort: "Données d'image incomplètes : {0} octets décompressés pour {1} attendus.",
    pixelsLong: "Données d'image en trop : plus que les {0} octets attendus.",
    pixelsFilter: "Filtre de ligne inconnu ({0}) dans les données d'image.",
    newOk: "Différent de l'original et des révisions déjà importées",
    sameAsOriginal: "Identique à l'original : rien à remplacer.",
    sameAsRevision: "Identique à la révision {0} de cet asset.",
    colorProfile: "Profil de couleur ({0}) ignoré par le jeu : il affiche les pixels tels quels, un navigateur peut les montrer un peu autrement.",
    // 2.150: a screenshot of a comment (assetComments.ts).
    captureTooBig: "Capture trop lourde : plus de 2 Mo.",
    captureDimensions: "Capture de {0} × {1} pixels : {2} × {3} au plus.",
} as const;
export type CheckText = keyof typeof CHECK_TEXTS;

/** A check, its French text written from its template. */
export function check(id: string, ok: boolean, key: CheckText, ...args: (string | number)[]): Check {
    const template = CHECK_TEXTS[key];
    const text = template.replace(/\{(\d+)\}/g, (_m, i: string) => {
        const v = args[Number(i)];
        return v === undefined ? "" : typeof v === "number" ? frNumber(v) : v;
    });
    return { id, ok, text, template, args };
}

/** A number written the French way: « 16 777 216 », « 0,5 ». */
export function frNumber(n: number): string {
    if (!Number.isInteger(n)) return String(n).replace(".", ",");
    return String(n).replace(/\B(?=(\d{3})+(?!\d))/g, "\u202f");
}

// ------------------------------------------------------------------ bytes

let crcTable: Uint32Array | null = null;
/** CRC-32 (the PNG's and ZIP's) of d[from, to). */
export function crc32(d: Uint8Array, from = 0, to = d.length): number {
    if (!crcTable) {
        crcTable = new Uint32Array(256);
        for (let i = 0; i < 256; i++) {
            let c = i;
            for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
            crcTable[i] = c >>> 0;
        }
    }
    const t = crcTable;
    let c = 0xffffffff;
    for (let i = from; i < to; i++) c = t[(c ^ d[i]!) & 0xff]! ^ (c >>> 8);
    return (c ^ 0xffffffff) >>> 0;
}

const be32 = (d: Uint8Array, at: number) => ((d[at]! << 24) | (d[at + 1]! << 16) | (d[at + 2]! << 8) | d[at + 3]!) >>> 0;
const typeAt = (d: Uint8Array, at: number) => String.fromCharCode(d[at]!, d[at + 1]!, d[at + 2]!, d[at + 3]!);
const isLetter = (b: number) => (b >= 0x41 && b <= 0x5a) || (b >= 0x61 && b <= 0x7a);

export interface PngHeader {
    width: number;
    height: number;
    depth: number;
    color: number;
    interlace: number;
}

/** The size of a PNG from its first 33 bytes (signature, IHDR first with its CRC); null when they are not those of a PNG. */
export function pngHeader(d: Uint8Array): PngHeader | null {
    if (d.length < 33 || SIGNATURE.some((b, i) => d[i] !== b)) return null;
    if (be32(d, 8) !== 13 || typeAt(d, 12) !== "IHDR" || crc32(d, 12, 29) !== be32(d, 29)) return null;
    return { width: be32(d, 16), height: be32(d, 20), depth: d[24]!, color: d[25]!, interlace: d[28]! };
}

/** Channels of a colour type (0 grey, 2 RGB, 3 palette, 4 grey + alpha, 6 RGBA). */
const CHANNELS: Record<number, number> = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 };
const DEPTHS: Record<number, number[]> = { 0: [1, 2, 4, 8, 16], 2: [8, 16], 3: [1, 2, 4, 8], 4: [8, 16], 6: [8, 16] };

/** The rows the inflated IDAT stream holds: per pass (one, or Adam7's seven), how many and how long (filter byte included). */
export function rowPlan(h: PngHeader): { rows: number; length: number }[] {
    const bits = CHANNELS[h.color]! * h.depth;
    const rowBytes = (w: number) => 1 + Math.ceil((w * bits) / 8);
    if (h.interlace === 0) return [{ rows: h.height, length: rowBytes(h.width) }];
    const passes = [
        [0, 0, 8, 8],
        [4, 0, 8, 8],
        [0, 4, 4, 8],
        [2, 0, 4, 4],
        [0, 2, 2, 4],
        [1, 0, 2, 2],
        [0, 1, 1, 2],
    ];
    const out: { rows: number; length: number }[] = [];
    for (const [x0, y0, dx, dy] of passes) {
        const w = h.width > x0! ? Math.ceil((h.width - x0!) / dx!) : 0;
        const rows = h.height > y0! ? Math.ceil((h.height - y0!) / dy!) : 0;
        if (w > 0 && rows > 0) out.push({ rows, length: rowBytes(w) });
    }
    return out;
}

/** The exact length of the inflated IDAT stream of an image of this header. */
export function expectedPixelBytes(h: PngHeader): number {
    return rowPlan(h).reduce((n, p) => n + p.rows * p.length, 0);
}

// ------------------------------------------------------------------ the checks

export interface PngReport {
    checks: Check[];
    /** Set when every structural check passed (the pixels are checked apart: inflate()). */
    header: PngHeader | null;
    /** The IDAT data, concatenated, when the structure holds. */
    idat: Uint8Array | null;
}

/**
 * The structural checks of `d` (signature, IHDR, chunks, APNG, colour format): each a line of `checks`, in
 * order; a check that cannot be made after a failed one is left out.
 */
export function checkPngStructure(d: Uint8Array): PngReport {
    const checks: Check[] = [];
    const fail = (c: Check): PngReport => {
        checks.push(c);
        return { checks, header: null, idat: null };
    };
    if (d.length < 8 || SIGNATURE.some((b, i) => d[i] !== b)) return fail(check("signature", false, "signatureBad"));
    checks.push(check("signature", true, "signatureOk"));

    if (d.length < 33 || be32(d, 8) !== 13 || typeAt(d, 12) !== "IHDR") return fail(check("header", false, "headerMissing"));
    if (crc32(d, 12, 29) !== be32(d, 29)) return fail(check("header", false, "headerCrc"));
    const header: PngHeader = { width: be32(d, 16), height: be32(d, 20), depth: d[24]!, color: d[25]!, interlace: d[28]! };
    if (d[26] !== 0 || d[27] !== 0 || header.interlace > 1) return fail(check("header", false, "headerBad"));
    if (header.width === 0 || header.height === 0 || header.width > 0x7fffffff || header.height > 0x7fffffff)
        return fail(check("header", false, "headerEmpty"));
    checks.push(check("header", true, "headerOk", header.width, header.height));

    // The chunks one after the other, from IHDR to IEND.
    const chunks: { type: string; at: number; length: number }[] = [];
    let at = 8;
    let ended = false;
    while (at < d.length) {
        if (at + 8 > d.length) return fail(check("chunks", false, "chunkTruncated", "?", at));
        const length = be32(d, at);
        if (![4, 5, 6, 7].every((i) => isLetter(d[at + i]!))) return fail(check("chunks", false, "chunkType", at));
        const type = typeAt(d, at + 4);
        if (length > 0x7fffffff || at + 12 + length > d.length) return fail(check("chunks", false, "chunkTruncated", type, at));
        if (crc32(d, at + 4, at + 8 + length) !== be32(d, at + 8 + length)) return fail(check("chunks", false, "chunkCrc", type, at));
        chunks.push({ type, at, length });
        at += 12 + length;
        if (type === "IEND") {
            ended = true;
            break;
        }
    }
    if (!ended) return fail(check("chunks", false, "chunkNoEnd"));
    if (at < d.length) return fail(check("chunks", false, "chunkTrailing", d.length - at));

    // Where each chunk may be (stb_image's rules, which follow the PNG's).
    const color = header.color;
    let paletteEntries = 0;
    let idatStart = -1;
    let idatEnd = -1;
    let idatBytes = 0;
    const profiles: string[] = [];
    for (let i = 1; i < chunks.length; i++) {
        const c = chunks[i]!;
        switch (c.type) {
            case "IHDR":
                return fail(check("chunks", false, "chunkRepeated", "IHDR"));
            case "PLTE":
                if (paletteEntries > 0) return fail(check("chunks", false, "chunkRepeated", "PLTE"));
                if (idatStart >= 0) return fail(check("chunks", false, "chunkMisplaced", "PLTE"));
                if (color === 0 || color === 4 || c.length === 0 || c.length % 3 !== 0 || c.length > 256 * 3) return fail(check("chunks", false, "chunkPalette"));
                if (color === 3 && c.length / 3 > 2 ** header.depth) return fail(check("chunks", false, "chunkPalette"));
                paletteEntries = c.length / 3;
                break;
            case "tRNS":
                if (idatStart >= 0) return fail(check("chunks", false, "chunkMisplaced", "tRNS"));
                if (color === 3) {
                    if (paletteEntries === 0) return fail(check("chunks", false, "chunkMisplaced", "tRNS"));
                    if (c.length > paletteEntries) return fail(check("chunks", false, "chunkTransparency"));
                } else if (!((color === 0 && c.length === 2) || (color === 2 && c.length === 6))) return fail(check("chunks", false, "chunkTransparency"));
                break;
            case "IDAT":
                if (idatStart >= 0 && idatEnd !== i - 1) return fail(check("chunks", false, "chunkIdatSplit"));
                if (idatStart < 0) {
                    if (color === 3 && paletteEntries === 0) return fail(check("chunks", false, "chunkNoPalette"));
                    idatStart = i;
                }
                idatEnd = i;
                idatBytes += c.length;
                break;
            case "IEND":
                if (c.length !== 0) return fail(check("chunks", false, "chunkEnd"));
                break;
            case "gAMA":
            case "cHRM":
            case "iCCP":
                if (!profiles.includes(c.type)) profiles.push(c.type);
                break;
            default:
                // Lower case first letter: ancillary, skipped by every decoder. Upper case: critical, unknown here.
                if ((d[c.at + 4]! & 0x20) === 0 && !["acTL", "fcTL", "fdAT"].includes(c.type)) return fail(check("chunks", false, "chunkCritical", c.type));
        }
    }
    if (idatStart < 0) return fail(check("chunks", false, "chunkNoIdat"));
    checks.push(check("chunks", true, "chunksOk", chunks.length));

    const apng = chunks.find((c) => c.type === "acTL" || c.type === "fcTL" || c.type === "fdAT");
    if (apng) return fail(check("still", false, "animated", apng.type));
    checks.push(check("still", true, "stillOk"));

    if (!(DEPTHS[color] ?? []).includes(header.depth)) return fail(check("format", false, "formatBad", color, header.depth));
    const formats: Record<number, Check> = {
        0: check("format", true, "formatGrey", header.depth),
        2: check("format", true, "formatRgb", header.depth),
        3: check("format", true, "formatPalette", paletteEntries, header.depth),
        4: check("format", true, "formatGreyAlpha", header.depth),
        6: check("format", true, "formatRgba", header.depth),
    };
    checks.push(formats[color]!);
    if (header.depth === 16) checks.push(check("depth16", true, "depth16"));
    if (profiles.length) checks.push(check("color_profile", true, "colorProfile", profiles.join(", ")));

    const idat = new Uint8Array(idatBytes);
    let o = 0;
    for (let i = idatStart; i <= idatEnd; i++) {
        const c = chunks[i]!;
        idat.set(d.subarray(c.at + 8, c.at + 8 + c.length), o);
        o += c.length;
    }
    return { checks, header, idat };
}

/**
 * Inflates the IDAT stream completely (zlib, its Adler-32 checked) and checks that it gives exactly the bytes
 * `header` calls for, each row starting with a filter byte 0–4. Stops as soon as there are too many.
 */
export async function checkPixels(header: PngHeader, idat: Uint8Array): Promise<Check> {
    const plan = rowPlan(header);
    const expected = plan.reduce((n, p) => n + p.rows * p.length, 0);
    const ds = new DecompressionStream("deflate");
    const writer = ds.writable.getWriter();
    const reader = ds.readable.getReader();
    const writing = (async () => {
        try {
            await writer.write(idat);
            await writer.close();
        } catch {
            // Said by the reader.
        }
    })();
    let total = 0;
    // Where the next byte falls: pass, row of the pass, position in the row.
    let pass = 0;
    let row = 0;
    let inRow = 0;
    let result: Check | null = null;
    try {
        for (;;) {
            const { done, value } = await reader.read();
            if (done) break;
            const chunk = value as Uint8Array;
            if (total + chunk.byteLength > expected) {
                result = check("pixels", false, "pixelsLong", expected);
                break;
            }
            let i = 0;
            while (i < chunk.byteLength) {
                const p = plan[pass]!;
                if (inRow === 0 && chunk[i]! > 4) {
                    result = check("pixels", false, "pixelsFilter", chunk[i]!);
                    break;
                }
                const step = Math.min(p.length - inRow, chunk.byteLength - i);
                i += step;
                inRow += step;
                if (inRow === p.length) {
                    inRow = 0;
                    if (++row === p.rows) {
                        row = 0;
                        ++pass;
                    }
                }
            }
            if (result) break;
            total += chunk.byteLength;
        }
    } catch {
        result = check("pixels", false, "pixelsUnreadable");
    }
    if (result) await reader.cancel().catch(() => {});
    await writing;
    if (result) return result;
    if (total !== expected) return check("pixels", false, "pixelsShort", total, expected);
    return check("pixels", true, "pixelsOk", expected);
}
