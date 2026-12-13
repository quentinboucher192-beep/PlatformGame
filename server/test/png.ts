// Test helpers: real PNG files written here (CompressionStream "deflate" = zlib), and their parts, to check what the
// server accepts as a replacement texture (pngCheck.ts, assetOverrides.ts).

import { crc32 } from "../src/pngCheck";

const SIGNATURE = new Uint8Array([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
const CHANNELS: Record<number, number> = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 };

export function concat(...parts: Uint8Array[]): Uint8Array {
    const out = new Uint8Array(parts.reduce((n, p) => n + p.byteLength, 0));
    let at = 0;
    for (const p of parts) {
        out.set(p, at);
        at += p.byteLength;
    }
    return out;
}

export async function deflate(raw: Uint8Array): Promise<Uint8Array> {
    const cs = new CompressionStream("deflate");
    const writer = cs.writable.getWriter();
    void writer.write(raw);
    void writer.close();
    return new Uint8Array(await new Response(cs.readable).arrayBuffer());
}

/** One chunk: length, type, data, CRC-32 (of type and data). */
export function chunk(type: string, data: Uint8Array = new Uint8Array(0)): Uint8Array {
    const out = new Uint8Array(12 + data.byteLength);
    const v = new DataView(out.buffer);
    v.setUint32(0, data.byteLength);
    for (let i = 0; i < 4; i++) out[4 + i] = type.charCodeAt(i);
    out.set(data, 8);
    v.setUint32(8 + data.byteLength, crc32(out, 4, 8 + data.byteLength));
    return out;
}

export interface PngSpec {
    width: number;
    height: number;
    color?: number;
    depth?: number;
    interlace?: 0 | 1;
    seed?: number;
    /** Chunks between IHDR and IDAT (PLTE, tRNS, gAMA…). */
    before?: Uint8Array[];
    /** Chunks between IDAT and IEND. */
    after?: Uint8Array[];
    /** The scanlines to compress instead of the ones made from the size (filter bytes included). */
    raw?: Uint8Array;
    /** The IDAT data itself instead of the compressed scanlines. */
    idat?: Uint8Array;
}

export function ihdr(width: number, height: number, depth = 8, color = 6, interlace = 0): Uint8Array {
    const d = new Uint8Array(13);
    const v = new DataView(d.buffer);
    v.setUint32(0, width);
    v.setUint32(4, height);
    d[8] = depth;
    d[9] = color;
    d[12] = interlace;
    return chunk("IHDR", d);
}

/** The scanlines of an image of this size and format (filter 0, pixels drawn from `seed`), Adam7 passes when interlaced. */
export function scanlines(width: number, height: number, depth = 8, color = 6, interlace = 0, seed = 1): Uint8Array {
    const bits = CHANNELS[color]! * depth;
    const passes = interlace
        ? [
              [0, 0, 8, 8],
              [4, 0, 8, 8],
              [0, 4, 4, 8],
              [2, 0, 4, 4],
              [0, 2, 2, 4],
              [1, 0, 2, 2],
              [0, 1, 1, 2],
          ]
        : [[0, 0, 1, 1]];
    const rows: Uint8Array[] = [];
    let k = seed;
    for (const [x0, y0, dx, dy] of passes) {
        const w = width > x0! ? Math.ceil((width - x0!) / dx!) : 0;
        const h = height > y0! ? Math.ceil((height - y0!) / dy!) : 0;
        if (!w || !h) continue;
        for (let y = 0; y < h; y++) {
            const row = new Uint8Array(1 + Math.ceil((w * bits) / 8));
            for (let i = 1; i < row.length; i++) row[i] = (k = (k * 1103515245 + 12345) >>> 0) >>> 24;
            rows.push(row);
        }
    }
    return concat(...rows);
}

export async function makePng(spec: PngSpec): Promise<Uint8Array> {
    const depth = spec.depth ?? 8;
    const color = spec.color ?? 6;
    const interlace = spec.interlace ?? 0;
    const raw = spec.raw ?? scanlines(spec.width, spec.height, depth, color, interlace, spec.seed ?? 1);
    const idat = spec.idat ?? (await deflate(raw));
    return concat(SIGNATURE, ihdr(spec.width, spec.height, depth, color, interlace), ...(spec.before ?? []), chunk("IDAT", idat), ...(spec.after ?? []), chunk("IEND"));
}

export const PNG_SIGNATURE = SIGNATURE;
