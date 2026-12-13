// PNG in the Worker, for the sheet of a texture « Pour une IA d'images » (assetTemplate.ts, 2.150):
//   - walkRows(): every row of a PNG as RGBA 8 bits, read row by row (the IDAT stream inflated by
//     DecompressionStream, each row unfiltered against the previous one, every colour format and Adam7), never the
//     whole image in memory: a 3840 × 2560 sheet costs two rows; colorsOf(): the colours it really shows;
//   - 2.151: decodeRows() (the rows in the image's order) and rescalePng(): a sheet at ×1, ×2 or ×4 of its original
//     (a crisp enlargement, or a mean of each square);
//   - encodePng(): a PNG drawn row by row (RGBA 8 bits, filter 0, the rows deflated by CompressionStream "deflate",
//     CRC-32 of pngCheck.ts), then checked by pngCheck.ts like any imported file.
// The file read is first checked by pngCheck.ts (structure and format): only what the game's decoder reads.

import { checkPixels, checkPngStructure, crc32, pngHeader, rowPlan, type PngHeader } from "./pngCheck";

const SIGNATURE = new Uint8Array([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
const CHANNELS: Record<number, number> = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 };

export class PngError extends Error {}

// ------------------------------------------------------------------ reading

/** The colour histogram of an image: alpha-weighted, every visible pixel (alpha > 0) counted by its alpha. */
export interface ColorScan {
    width: number;
    height: number;
    /** Pixels with alpha > 0, and fully transparent ones. */
    visible: number;
    transparent: number;
    /** Exact colours when the image shows 32 or fewer (null beyond): key 0xRRGGBB → summed alpha. */
    exact: Map<number, number> | null;
    /** 15-bit bins (5 bits per channel): summed alpha, and the alpha-weighted sums of R, G, B (for their means). */
    weight: Float64Array;
    sumR: Float64Array;
    sumG: Float64Array;
    sumB: Float64Array;
}

const be32 = (d: Uint8Array, at: number) => ((d[at]! << 24) | (d[at + 1]! << 16) | (d[at + 2]! << 8) | d[at + 3]!) >>> 0;

/** The PLTE and tRNS of a PNG whose structure pngCheck already accepted. */
function paletteChunks(d: Uint8Array): { plte: Uint8Array | null; trns: Uint8Array | null } {
    let plte: Uint8Array | null = null;
    let trns: Uint8Array | null = null;
    let at = 8;
    while (at + 12 <= d.length) {
        const len = be32(d, at);
        const type = String.fromCharCode(d[at + 4]!, d[at + 5]!, d[at + 6]!, d[at + 7]!);
        if (type === "PLTE") plte = d.subarray(at + 8, at + 8 + len);
        else if (type === "tRNS") trns = d.subarray(at + 8, at + 8 + len);
        else if (type === "IDAT" || type === "IEND") break;
        at += 12 + len;
    }
    return { plte, trns };
}

/** Width of each Adam7 pass (or the image's), in the order of rowPlan(). */
function passWidths(h: PngHeader): number[] {
    if (h.interlace === 0) return [h.width];
    const passes = [
        [0, 0, 8, 8],
        [4, 0, 8, 8],
        [0, 4, 4, 8],
        [2, 0, 4, 4],
        [0, 2, 2, 4],
        [1, 0, 2, 2],
        [0, 1, 1, 2],
    ];
    const out: number[] = [];
    for (const [x0, y0, dx, dy] of passes) {
        const w = h.width > x0! ? Math.ceil((h.width - x0!) / dx!) : 0;
        const rows = h.height > y0! ? Math.ceil((h.height - y0!) / dy!) : 0;
        if (w > 0 && rows > 0) out.push(w);
    }
    return out;
}

function paeth(a: number, b: number, c: number): number {
    const p = a + b - c;
    const pa = Math.abs(p - a);
    const pb = Math.abs(p - b);
    const pc = Math.abs(p - c);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

/** Unfilters `row` (filter byte first) in place against `prev` (same length, zeros for the first row of a pass). */
function unfilter(row: Uint8Array, prev: Uint8Array, bpp: number): void {
    const f = row[0]!;
    const n = row.length;
    switch (f) {
        case 0:
            return;
        case 1:
            for (let i = 1 + bpp; i < n; i++) row[i] = (row[i]! + row[i - bpp]!) & 0xff;
            return;
        case 2:
            for (let i = 1; i < n; i++) row[i] = (row[i]! + prev[i]!) & 0xff;
            return;
        case 3:
            for (let i = 1; i < n; i++) row[i] = (row[i]! + (((i > bpp ? row[i - bpp]! : 0) + prev[i]!) >> 1)) & 0xff;
            return;
        case 4:
            for (let i = 1; i < n; i++) row[i] = (row[i]! + paeth(i > bpp ? row[i - bpp]! : 0, prev[i]!, i > bpp ? prev[i - bpp]! : 0)) & 0xff;
            return;
        default:
            throw new PngError("filtre de ligne inconnu");
    }
}

/**
 * Every row of a PNG checked by pngCheck.ts first (a file the game does not read is refused), in the order of the
 * file (Adam7: pass after pass), each brought to RGBA 8 bits the way the game's decoder does (16 bits to 8, grey and
 * palette expanded, the tRNS colour of a grey or RGB image transparent): `visit(pass, row, rgba, width)`, `rgba` reused
 * from one row to the next. Never the whole image in memory. `maxPixels` bounds the work. Answers the header.
 */
export async function walkRows(
    bytes: Uint8Array,
    maxPixels: number,
    visit: (pass: number, row: number, rgba: Uint8Array, width: number) => void,
): Promise<PngHeader> {
    const report = checkPngStructure(bytes);
    const h = report.header;
    if (!h || !report.idat || report.checks.some((c) => !c.ok)) throw new PngError("PNG illisible");
    if (h.width * h.height > maxPixels) throw new PngError("image trop grande");
    const { plte, trns } = paletteChunks(bytes);
    const channels = CHANNELS[h.color]!;
    const bits = channels * h.depth;
    const bpp = Math.max(1, Math.ceil(bits / 8));
    const plan = rowPlan(h);
    const widths = passWidths(h);
    const maxSample = (1 << Math.min(h.depth, 8)) - 1;
    // tRNS of a grey or RGB image: the one colour drawn transparent (compared at the file's own depth).
    const keyGrey = h.color === 0 && trns && trns.length >= 2 ? (trns[0]! << 8) | trns[1]! : -1;
    const keyRgb = h.color === 2 && trns && trns.length >= 6 ? [(trns[0]! << 8) | trns[1]!, (trns[2]! << 8) | trns[3]!, (trns[4]! << 8) | trns[5]!] : null;

    /** Sample i of a row of samples of `depth` bits (the filter byte excluded). */
    const sample = (row: Uint8Array, i: number): number => {
        switch (h.depth) {
            case 8:
                return row[1 + i]!;
            case 16:
                return (row[1 + 2 * i]! << 8) | row[2 + 2 * i]!;
            default: {
                const bit = i * h.depth;
                const byte = row[1 + (bit >> 3)]!;
                return (byte >> (8 - h.depth - (bit & 7))) & ((1 << h.depth) - 1);
            }
        }
    };
    const to8 = (v: number) => (h.depth === 16 ? v >> 8 : h.depth === 8 ? v : Math.round((v * 255) / maxSample));
    let out = new Uint8Array(widths[0]! * 4);
    const toRgba = (row: Uint8Array, w: number) => {
        const set = (x: number, r: number, g: number, b: number, a: number) => {
            out[4 * x] = r;
            out[4 * x + 1] = g;
            out[4 * x + 2] = b;
            out[4 * x + 3] = a;
        };
        for (let x = 0; x < w; x++) {
            switch (h.color) {
                case 0: {
                    const v = sample(row, x);
                    const g = to8(v);
                    set(x, g, g, g, v === keyGrey ? 0 : 255);
                    break;
                }
                case 2: {
                    const r = sample(row, 3 * x);
                    const g = sample(row, 3 * x + 1);
                    const b = sample(row, 3 * x + 2);
                    const transparent = keyRgb !== null && r === keyRgb[0] && g === keyRgb[1] && b === keyRgb[2];
                    set(x, to8(r), to8(g), to8(b), transparent ? 0 : 255);
                    break;
                }
                case 3: {
                    const i = sample(row, x);
                    const p = plte && 3 * i + 2 < plte.length ? 3 * i : -1;
                    const a = trns && i < trns.length ? trns[i]! : 255;
                    if (p < 0) set(x, 0, 0, 0, 255);
                    else set(x, plte![p]!, plte![p + 1]!, plte![p + 2]!, a);
                    break;
                }
                case 4: {
                    const g = to8(sample(row, 2 * x));
                    set(x, g, g, g, to8(sample(row, 2 * x + 1)));
                    break;
                }
                default:
                    set(x, to8(sample(row, 4 * x)), to8(sample(row, 4 * x + 1)), to8(sample(row, 4 * x + 2)), to8(sample(row, 4 * x + 3)));
            }
        }
    };

    const ds = new DecompressionStream("deflate");
    const writer = ds.writable.getWriter();
    const reader = ds.readable.getReader();
    const writing = (async () => {
        try {
            await writer.write(report.idat!);
            await writer.close();
        } catch {
            // Said by the reader.
        }
    })();
    let pass = 0;
    let rowInPass = 0;
    let row = new Uint8Array(plan[0]!.length);
    let prev = new Uint8Array(plan[0]!.length);
    let filled = 0;
    try {
        for (;;) {
            const { done, value } = await reader.read();
            if (done) break;
            const chunk = value as Uint8Array;
            let i = 0;
            while (i < chunk.byteLength) {
                if (pass >= plan.length) throw new PngError("données d'image en trop");
                const take = Math.min(row.length - filled, chunk.byteLength - i);
                row.set(chunk.subarray(i, i + take), filled);
                filled += take;
                i += take;
                if (filled < row.length) continue;
                unfilter(row, prev, bpp);
                toRgba(row, widths[pass]!);
                visit(pass, rowInPass, out, widths[pass]!);
                filled = 0;
                [row, prev] = [prev, row];
                if (++rowInPass === plan[pass]!.rows) {
                    rowInPass = 0;
                    if (++pass < plan.length) {
                        row = new Uint8Array(plan[pass]!.length);
                        prev = new Uint8Array(plan[pass]!.length);
                        out = new Uint8Array(widths[pass]! * 4);
                    }
                }
            }
        }
    } catch (e) {
        await reader.cancel().catch(() => {});
        await writing;
        throw e instanceof PngError ? e : new PngError("données d'image illisibles");
    }
    await writing;
    if (pass < plan.length) throw new PngError("données d'image incomplètes");
    return h;
}

/**
 * The colours of a PNG (checked by pngCheck.ts first: a file the game does not read is refused). `maxPixels`
 * bounds the work (the asset pack's largest sheets are 10 megapixels).
 */
export async function colorsOf(bytes: Uint8Array, maxPixels = 40_000_000): Promise<ColorScan> {
    const scan: ColorScan = {
        width: 0,
        height: 0,
        visible: 0,
        transparent: 0,
        exact: new Map(),
        weight: new Float64Array(32768),
        sumR: new Float64Array(32768),
        sumG: new Float64Array(32768),
        sumB: new Float64Array(32768),
    };
    const add = (r: number, g: number, b: number, a: number) => {
        if (a === 0) {
            scan.transparent++;
            return;
        }
        scan.visible++;
        const bin = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
        scan.weight[bin] = scan.weight[bin]! + a;
        scan.sumR[bin] = scan.sumR[bin]! + r * a;
        scan.sumG[bin] = scan.sumG[bin]! + g * a;
        scan.sumB[bin] = scan.sumB[bin]! + b * a;
        if (scan.exact) {
            const k = (r << 16) | (g << 8) | b;
            const was = scan.exact.get(k);
            if (was !== undefined) scan.exact.set(k, was + a);
            else if (scan.exact.size >= 32) scan.exact = null;
            else scan.exact.set(k, a);
        }
    };
    const h = await walkRows(bytes, maxPixels, (_pass, _row, px, w) => {
        for (let x = 0; x < w; x++) add(px[4 * x]!, px[4 * x + 1]!, px[4 * x + 2]!, px[4 * x + 3]!);
    });
    scan.width = h.width;
    scan.height = h.height;
    return scan;
}

/** Adam7's passes: first column and row, steps (rowPlan's order, passes of an image too small left out). */
function passGeometry(h: PngHeader): [number, number, number, number][] {
    if (h.interlace === 0) return [[0, 0, 1, 1]];
    const all: [number, number, number, number][] = [
        [0, 0, 8, 8],
        [4, 0, 8, 8],
        [0, 4, 4, 8],
        [2, 0, 4, 4],
        [0, 2, 2, 4],
        [1, 0, 2, 2],
        [0, 1, 1, 2],
    ];
    return all.filter(([x0, y0]) => h.width > x0 && h.height > y0);
}

/**
 * 2.151: the rows of a PNG in the image's order, RGBA 8 bits: `row(y, rgba)` (`rgba` reused). A plain PNG is read row
 * by row (never whole); an interlaced one (Adam7) is put together first, so it may hold `maxInterlacedPixels` at most.
 */
export async function decodeRows(
    bytes: Uint8Array,
    limits: { maxPixels: number; maxInterlacedPixels: number },
    row: (y: number, rgba: Uint8Array) => void,
): Promise<PngHeader> {
    const head = checkPngStructure(bytes).header;
    if (!head) throw new PngError("PNG illisible");
    if (head.interlace === 0) return walkRows(bytes, limits.maxPixels, (_pass, y, px) => row(y, px));
    if (head.width * head.height > Math.min(limits.maxPixels, limits.maxInterlacedPixels)) throw new PngError("image entrelacée trop grande");
    const whole = new Uint8Array(head.width * head.height * 4);
    const geometry = passGeometry(head);
    const h = await walkRows(bytes, limits.maxPixels, (pass, r, px, w) => {
        const [x0, y0, dx, dy] = geometry[pass]!;
        const at = (y0 + r * dy) * head.width;
        for (let i = 0; i < w; i++) whole.set(px.subarray(4 * i, 4 * i + 4), 4 * (at + x0 + i * dx));
    });
    for (let y = 0; y < h.height; y++) row(y, whole.subarray(y * h.width * 4, (y + 1) * h.width * 4));
    return h;
}

/**
 * 2.151: a PNG drawn at scale `from` of its original, brought to scale `to` (1, 2 or 4) of the same original: as it
 * is when the same; larger, each pixel becomes a square of to/from pixels (a crisp enlargement, nothing invented);
 * smaller, each square of from/to pixels becomes their mean (alpha-weighted, so a transparent pixel lends no colour).
 * The result is checked like any imported file (encodePng). `maxPixels` bounds the image read.
 */
export async function rescalePng(bytes: Uint8Array, from: number, to: number, maxPixels: number): Promise<Uint8Array> {
    if (from === to) return bytes;
    // An interlaced image is put together in memory: 64 MiB at most (16 megapixels).
    const limits = { maxPixels, maxInterlacedPixels: 16 * 1024 * 1024 };
    const head = pngHeader(bytes);
    if (!head) throw new PngError("PNG illisible");
    const { width: w, height: h } = head;
    if (to > from) {
        const u = to / from;
        const src = new Uint8Array(w * h * 4);
        await decodeRows(bytes, limits, (y, px) => src.set(px, y * w * 4));
        // Each source row widened once, then copied to its u rows.
        const src32 = new Uint32Array(src.buffer);
        const wide = new Uint8Array(w * u * 4);
        const wide32 = new Uint32Array(wide.buffer);
        let made = -1;
        return encodePng(w * u, h * u, (y, out) => {
            const sy = Math.floor(y / u);
            if (sy !== made) {
                for (let x = 0; x < w; x++) wide32.fill(src32[sy * w + x]!, x * u, (x + 1) * u);
                made = sy;
            }
            out.set(wide);
        });
    }
    const k = from / to;
    if (w % k !== 0 || h % k !== 0) throw new PngError("taille qui ne se divise pas");
    const dw = w / k;
    const dh = h / k;
    const dst = new Uint8Array(dw * dh * 4);
    // Per destination pixel of the row being made: the sums of r·a, g·a, b·a and a.
    const sums = new Float64Array(dw * 4);
    const n = k * k;
    await decodeRows(bytes, limits, (y, px) => {
        for (let x = 0; x < w; x++) {
            const a = px[4 * x + 3]!;
            if (!a) continue;
            const d = 4 * Math.floor(x / k);
            sums[d] = sums[d]! + px[4 * x]! * a;
            sums[d + 1] = sums[d + 1]! + px[4 * x + 1]! * a;
            sums[d + 2] = sums[d + 2]! + px[4 * x + 2]! * a;
            sums[d + 3] = sums[d + 3]! + a;
        }
        if ((y + 1) % k !== 0) return;
        const at = ((y + 1) / k - 1) * dw * 4;
        for (let d = 0; d < dw * 4; d += 4) {
            const a = sums[d + 3]!;
            if (a > 0) {
                dst[at + d] = Math.round(sums[d]! / a);
                dst[at + d + 1] = Math.round(sums[d + 1]! / a);
                dst[at + d + 2] = Math.round(sums[d + 2]! / a);
                dst[at + d + 3] = Math.round(a / n);
            }
        }
        sums.fill(0);
    });
    return encodePng(dw, dh, (y, out) => out.set(dst.subarray(y * dw * 4, (y + 1) * dw * 4)));
}

/** One colour of a palette: its RGB and its share of the visible image (0 to 1). */
export interface PaletteColor {
    r: number;
    g: number;
    b: number;
    share: number;
}

/**
 * The palette of a scan, `max` colours at most, largest share first: the exact colours when the image shows `max`
 * or fewer; else a median cut of the 15-bit bins (the box with the widest channel × weight is cut at its weighted
 * median), each colour the weighted mean of its box. Deterministic.
 */
export function paletteOf(scan: ColorScan, max = 32): PaletteColor[] {
    let total = 0;
    for (let i = 0; i < 32768; i++) total += scan.weight[i]!;
    if (total <= 0) return [];
    const sorted = (list: PaletteColor[]) =>
        list.sort((a, b) => b.share - a.share || ((a.r << 16) | (a.g << 8) | a.b) - ((b.r << 16) | (b.g << 8) | b.b));
    if (scan.exact && scan.exact.size <= max) {
        return sorted([...scan.exact].map(([k, w]) => ({ r: (k >> 16) & 255, g: (k >> 8) & 255, b: k & 255, share: w / total })));
    }
    type Box = { bins: number[]; weight: number };
    const bins: number[] = [];
    for (let i = 0; i < 32768; i++) if (scan.weight[i]! > 0) bins.push(i);
    const channel = (bin: number, c: number) => (c === 0 ? bin >> 10 : c === 1 ? (bin >> 5) & 31 : bin & 31);
    const weightOf = (list: number[]) => list.reduce((n, b) => n + scan.weight[b]!, 0);
    const boxes: Box[] = [{ bins, weight: total }];
    const span = (box: Box): [number, number] => {
        let best = 0;
        let range = -1;
        for (let c = 0; c < 3; c++) {
            let lo = 31;
            let hi = 0;
            for (const b of box.bins) {
                const v = channel(b, c);
                if (v < lo) lo = v;
                if (v > hi) hi = v;
            }
            if (hi - lo > range) {
                range = hi - lo;
                best = c;
            }
        }
        return [best, range];
    };
    while (boxes.length < max) {
        let pick = -1;
        let score = 0;
        let axis = 0;
        boxes.forEach((box, i) => {
            if (box.bins.length < 2) return;
            const [c, range] = span(box);
            const s = range * box.weight;
            if (range > 0 && s > score) {
                score = s;
                pick = i;
                axis = c;
            }
        });
        if (pick < 0) break;
        const box = boxes[pick]!;
        box.bins.sort((a, b) => channel(a, axis) - channel(b, axis) || a - b);
        let acc = 0;
        let cut = 1;
        for (let i = 0; i < box.bins.length - 1; i++) {
            acc += scan.weight[box.bins[i]!]!;
            cut = i + 1;
            if (acc >= box.weight / 2) break;
        }
        const a = box.bins.slice(0, cut);
        const b = box.bins.slice(cut);
        boxes.splice(pick, 1, { bins: a, weight: weightOf(a) }, { bins: b, weight: weightOf(b) });
    }
    return sorted(
        boxes.map((box) => {
            let r = 0;
            let g = 0;
            let b = 0;
            for (const bin of box.bins) {
                r += scan.sumR[bin]!;
                g += scan.sumG[bin]!;
                b += scan.sumB[bin]!;
            }
            return { r: Math.round(r / box.weight), g: Math.round(g / box.weight), b: Math.round(b / box.weight), share: box.weight / total };
        }),
    );
}

// ------------------------------------------------------------------ writing

function chunk(type: string, data: Uint8Array): Uint8Array {
    const out = new Uint8Array(12 + data.length);
    const v = new DataView(out.buffer);
    v.setUint32(0, data.length);
    for (let i = 0; i < 4; i++) out[4 + i] = type.charCodeAt(i);
    out.set(data, 8);
    v.setUint32(8 + data.length, crc32(out, 4, 8 + data.length));
    return out;
}

/**
 * A PNG of width × height, RGBA 8 bits, drawn row by row: `fill(y, px)` writes row y into `px` (width × 4 bytes,
 * transparent when left at 0). The rows are deflated as they come (filter 0), so a large image never sits whole in
 * memory; the result is checked by pngCheck.ts (structure and pixels) before it is returned.
 */
export async function encodePng(width: number, height: number, fill: (y: number, px: Uint8Array) => void): Promise<Uint8Array> {
    if (!(width > 0 && height > 0 && width <= 16384 && height <= 16384)) throw new PngError("dimensions invalides");
    const stride = 1 + width * 4;
    const cs = new CompressionStream("deflate");
    const writer = cs.writable.getWriter();
    const parts: Uint8Array[] = [];
    let total = 0;
    const reading = (async () => {
        const reader = cs.readable.getReader();
        for (;;) {
            const { done, value } = await reader.read();
            if (done) break;
            parts.push(value as Uint8Array);
            total += (value as Uint8Array).byteLength;
        }
    })();
    const rowsPerBlock = Math.max(1, Math.floor((256 * 1024) / stride));
    for (let y = 0; y < height; y += rowsPerBlock) {
        const n = Math.min(rowsPerBlock, height - y);
        const block = new Uint8Array(n * stride);
        for (let k = 0; k < n; k++) fill(y + k, block.subarray(k * stride + 1, (k + 1) * stride));
        await writer.write(block);
    }
    await writer.close();
    await reading;
    const idat = new Uint8Array(total);
    let at = 0;
    for (const p of parts) {
        idat.set(p, at);
        at += p.byteLength;
    }
    const ihdr = new Uint8Array(13);
    const hv = new DataView(ihdr.buffer);
    hv.setUint32(0, width);
    hv.setUint32(4, height);
    ihdr[8] = 8;
    ihdr[9] = 6;
    const pieces = [SIGNATURE, chunk("IHDR", ihdr)];
    for (let o = 0; o < idat.length || o === 0; o += 1 << 20) pieces.push(chunk("IDAT", idat.subarray(o, Math.min(idat.length, o + (1 << 20)))));
    pieces.push(chunk("IEND", new Uint8Array(0)));
    const png = new Uint8Array(pieces.reduce((n, p) => n + p.length, 0));
    at = 0;
    for (const p of pieces) {
        png.set(p, at);
        at += p.length;
    }
    // The same checks as an imported file: a PNG the game's decoder reads, its pixels exactly the size called for.
    const report = checkPngStructure(png);
    if (!report.header || !report.idat || report.checks.some((c) => !c.ok)) throw new PngError("PNG écrit invalide");
    const pixels = await checkPixels(report.header, report.idat);
    if (!pixels.ok) throw new PngError("PNG écrit invalide : " + pixels.text);
    return png;
}
