// The asset pack of the game (site de gestion, docs/online/SITE.md): every file of the game's assets
// concatenated in one R2 object, `assetpacks/<sha256>/pack.bin` (the files, then their thumbnails),
// described by `assetpacks/<sha256>/manifest.json`. Both are written by the release script with a row
// of `asset_packs`; the current pack is the row published last.
//
// The manifest is data from our own release, read defensively all the same: its sizes and offsets
// must stay inside the pack, its paths must be plain relative paths, an entry that does not hold is
// left out (and counted). A client never names an R2 key: it names an asset path, looked up in the
// current manifest, and the bytes are read with a RANGE read of pack.bin at the manifest's offset.

import { safeEntryName } from "./zip";
import { ApiError, log, type Ctx } from "./http";

export const ASSET_TYPES = ["image", "animation", "sound", "music", "font", "data", "text", "other"] as const;
export type AssetType = (typeof ASSET_TYPES)[number];

/** A ZIP of a folder: at most this many bytes of files (the site says so before offering it). */
export const ZIP_MAX_BYTES = 300 * 1024 * 1024;
/** And at most this many files (no ZIP64). */
export const ZIP_MAX_FILES = 20000;
/** R2 reads of one ZIP: neighbouring files are read together (the subrequests of a request are limited). */
const ZIP_MAX_READS = 400;

export interface PackRow {
    sha256: string;
    game_version: string;
    pack_key: string;
    manifest_key: string;
    pack_bytes: number;
    asset_count: number;
    published_at: string;
}

export interface PackFolder {
    id: string;
    name: string;
    parent: string;
    order: number;
    count: number;
    bytes: number;
}

export interface PackClip {
    name: string;
    frames: number;
    seconds: number;
    loop: boolean;
}

export interface PackUse {
    kind: string;
    name: string;
    count: number;
}

export interface PackAsset {
    path: string;
    name: string;
    folder: string;
    type: AssetType;
    bytes: number;
    sha256: string;
    crc32: number;
    offset: number;
    length: number;
    width: number;
    height: number;
    sheet: string;
    frames: number;
    clips: PackClip[];
    durationMs: number;
    uses: PackUse[];
    unused: boolean;
    /** Why the file may not be replaced ("simulation": the simulation or the replays read it); "" when it may. */
    locked: string;
    thumb: { offset: number; length: number; width: number; height: number } | null;
}

export interface LoadedPack {
    row: PackRow;
    gameVersion: string;
    folders: PackFolder[];
    assets: PackAsset[];
    byPath: Map<string, PackAsset>;
    folderIds: Set<string>;
    /** Entries of the manifest left out because they did not hold (bad path, size, offset…). */
    dropped: number;
    /** The manifest as the site reads it (offsets left out), serialised once. */
    publicJson: string;
}

const HEX64 = /^[0-9a-f]{64}$/;
// eslint-disable-next-line no-control-regex
const CONTROL = /[\u0000-\u001f\u007f]/;
const MAX_THUMB_BYTES = 4 * 1024 * 1024;

const isObj = (v: unknown): v is Record<string, unknown> => typeof v === "object" && v !== null && !Array.isArray(v);
const isCount = (v: unknown): v is number => typeof v === "number" && Number.isSafeInteger(v) && v >= 0;
const str = (v: unknown, max: number): string | null => (typeof v === "string" && v.length <= max && !CONTROL.test(v) ? v : null);
const num = (v: unknown, def = 0): number => (typeof v === "number" && Number.isFinite(v) && v >= 0 ? v : def);

/**
 * `locked` of a manifest entry (2.149, the game's catalog through pack_assets.py: "simulation" for a PNG the
 * simulation or the replays read): its reason; a value that is there but not a plain word still locks the file.
 */
function lockedOf(v: unknown): string {
    if (v === undefined || v === null || v === false || v === "") return "";
    if (typeof v === "string" && /^[A-Za-z0-9_ -]{1,32}$/.test(v)) return v;
    return "simulation";
}

/** The current pack (the row published last), null when none was published yet. */
export async function currentPackRow(db: D1Database): Promise<PackRow | null> {
    return db.prepare("SELECT * FROM asset_packs ORDER BY published_at DESC, sha256 DESC LIMIT 1").first<PackRow>();
}

/** The R2 keys a row may name: those the release script writes, under the pack's own hash. */
function rowHolds(row: PackRow): boolean {
    return (
        HEX64.test(row.sha256) &&
        row.pack_key === `assetpacks/${row.sha256}/pack.bin` &&
        row.manifest_key === `assetpacks/${row.sha256}/manifest.json` &&
        isCount(row.pack_bytes) &&
        isCount(row.asset_count)
    );
}

const unavailable = (message: string) => new ApiError(503, "ASSET_PACK_UNAVAILABLE", message, undefined, { "retry-after": "60" });

/** The validated manifest of `row` (throws 503 when the pack cannot be read). Pure: tested directly. */
export function parseManifest(row: PackRow, text: string): LoadedPack {
    let raw: unknown;
    try {
        raw = JSON.parse(text);
    } catch {
        throw unavailable("Le manifeste du paquet d'assets est illisible.");
    }
    if (!isObj(raw) || raw.format !== "cosmic.asset_pack" || raw.formatVersion !== 1)
        throw unavailable("Le manifeste du paquet d'assets n'a pas le format attendu.");
    const packBytes = raw.packBytes;
    if (!isCount(packBytes) || packBytes !== row.pack_bytes || (raw.packSha256 !== undefined && raw.packSha256 !== row.sha256))
        throw unavailable("Le manifeste ne correspond pas au paquet publié.");
    const inside = (offset: unknown, length: unknown) => isCount(offset) && isCount(length) && offset + length <= packBytes;
    let dropped = 0;

    const folders: PackFolder[] = [];
    const folderIds = new Set<string>();
    for (const f of Array.isArray(raw.folders) ? raw.folders.slice(0, 20000) : []) {
        const id = isObj(f) ? str(f.id, 200) : null;
        const name = isObj(f) ? str(f.name, 200) : null;
        const parent = isObj(f) ? str(f.parent ?? "", 200) : null;
        if (!isObj(f) || !id || name === null || parent === null || folderIds.has(id) || parent === id) {
            ++dropped;
            continue;
        }
        folderIds.add(id);
        folders.push({ id, name, parent, order: num(f.order), count: isCount(f.count) ? f.count : 0, bytes: isCount(f.bytes) ? f.bytes : 0 });
    }
    // A parent that is not listed (or listed after its child) makes its child top-level: the tree stays a tree.
    const seen = new Set<string>();
    for (const f of folders) {
        if (f.parent !== "" && !seen.has(f.parent)) f.parent = "";
        seen.add(f.id);
    }

    const assets: PackAsset[] = [];
    const byPath = new Map<string, PackAsset>();
    for (const a of Array.isArray(raw.assets) ? raw.assets.slice(0, 200000) : []) {
        if (!isObj(a)) {
            ++dropped;
            continue;
        }
        const path = str(a.path, 300);
        const ok =
            path !== null &&
            safeEntryName(path) &&
            !byPath.has(path) &&
            inside(a.offset, a.length) &&
            a.bytes === a.length &&
            typeof a.crc32 === "number" &&
            Number.isInteger(a.crc32) &&
            a.crc32 >= 0 &&
            a.crc32 <= 0xffffffff;
        if (!ok) {
            ++dropped;
            continue;
        }
        let thumb: PackAsset["thumb"] = null;
        if (isObj(a.thumb)) {
            const t = a.thumb;
            if (inside(t.offset, t.length) && (t.length as number) > 0 && (t.length as number) <= MAX_THUMB_BYTES)
                thumb = { offset: t.offset as number, length: t.length as number, width: num(t.width), height: num(t.height) };
        }
        const clips: PackClip[] = [];
        for (const c of Array.isArray(a.clips) ? a.clips.slice(0, 200) : []) {
            const name = isObj(c) ? str(c.name, 64) : null;
            if (!isObj(c) || name === null || !isCount(c.frames) || c.frames < 1 || c.frames > 10000) continue;
            clips.push({ name, frames: c.frames, seconds: num(c.seconds), loop: c.loop === true });
        }
        const uses: PackUse[] = [];
        for (const u of Array.isArray(a.uses) ? a.uses.slice(0, 500) : []) {
            const kind = isObj(u) ? str(u.kind, 64) : null;
            const name = isObj(u) ? str(u.name, 200) : null;
            if (!isObj(u) || kind === null || name === null) continue;
            uses.push({ kind, name, count: isCount(u.count) ? u.count : 1 });
        }
        const type = (ASSET_TYPES as readonly string[]).includes(a.type as string) ? (a.type as AssetType) : "other";
        const asset: PackAsset = {
            path: path!,
            name: str(a.name, 200) ?? path!.slice(path!.lastIndexOf("/") + 1),
            folder: str(a.folder, 200) ?? "",
            type,
            bytes: a.bytes as number,
            sha256: typeof a.sha256 === "string" && HEX64.test(a.sha256) ? a.sha256 : "",
            crc32: a.crc32 as number,
            offset: a.offset as number,
            length: a.length as number,
            width: Math.floor(num(a.width)),
            height: Math.floor(num(a.height)),
            sheet: str(a.sheet, 300) ?? "",
            frames: Math.floor(num(a.frames)),
            clips,
            durationMs: Math.floor(num(a.durationMs)),
            uses,
            unused: a.unused === true,
            locked: lockedOf(a.locked),
            thumb,
        };
        assets.push(asset);
        byPath.set(asset.path, asset);
    }
    if (dropped > 0) log("warn", "asset_pack_entries_dropped", { sha256: row.sha256, dropped });

    const gameVersion = str(raw.gameVersion, 32) ?? row.game_version;
    const publicJson = JSON.stringify({
        pack: packInfo(row, assets.length, dropped),
        folders,
        assets: assets.map((a) => ({
            path: a.path,
            name: a.name,
            folder: a.folder,
            type: a.type,
            bytes: a.bytes,
            sha256: a.sha256,
            width: a.width,
            height: a.height,
            sheet: a.sheet,
            frames: a.frames,
            clips: a.clips,
            durationMs: a.durationMs,
            uses: a.uses,
            unused: a.unused,
            locked: a.locked,
            thumb: a.thumb ? { width: a.thumb.width, height: a.thumb.height } : null,
        })),
    });
    return { row, gameVersion, folders, assets, byPath, folderIds, dropped, publicJson };
}

/** What the site says of a pack. */
export function packInfo(row: PackRow, count: number, dropped = 0) {
    return {
        sha256: row.sha256,
        game_version: row.game_version,
        published_at: row.published_at,
        bytes: row.pack_bytes,
        asset_count: count,
        dropped,
    };
}

/** The last manifest read, by pack hash (a pack never changes under its hash). */
let cached: LoadedPack | null = null;

/** The current pack with its manifest; null when none was published yet. */
export async function loadCurrentPack(env: Pick<Env, "DB" | "STORAGE">): Promise<LoadedPack | null> {
    const row = await currentPackRow(env.DB);
    if (!row) return null;
    if (cached && cached.row.sha256 === row.sha256 && cached.row.published_at === row.published_at) return cached;
    if (!rowHolds(row)) throw unavailable("Le paquet d'assets publié est mal enregistré.");
    const obj = await env.STORAGE.get(row.manifest_key);
    if (!obj) throw unavailable("Le manifeste du paquet d'assets est introuvable sur le serveur.");
    if (obj.size > 64 * 1024 * 1024) throw unavailable("Le manifeste du paquet d'assets est trop volumineux.");
    const pack = parseManifest(row, await obj.text());
    cached = pack;
    return pack;
}

/** Tests: forget the manifest kept in memory. */
export function forgetCachedPack(): void {
    cached = null;
}

// ------------------------------------------------------------------ reading the bytes

const CONTENT_TYPES: Record<string, string> = {
    png: "image/png",
    jpg: "image/jpeg",
    jpeg: "image/jpeg",
    gif: "image/gif",
    webp: "image/webp",
    bmp: "image/bmp",
    svg: "image/svg+xml",
    ico: "image/x-icon",
    ogg: "audio/ogg",
    oga: "audio/ogg",
    opus: "audio/ogg",
    wav: "audio/wav",
    mp3: "audio/mpeg",
    flac: "audio/flac",
    ttf: "font/ttf",
    otf: "font/otf",
    woff: "font/woff",
    woff2: "font/woff2",
    json: "application/json",
    txt: "text/plain; charset=utf-8",
    md: "text/plain; charset=utf-8",
    csv: "text/csv; charset=utf-8",
    glsl: "text/plain; charset=utf-8",
    frag: "text/plain; charset=utf-8",
    vert: "text/plain; charset=utf-8",
    ini: "text/plain; charset=utf-8",
    xml: "text/plain; charset=utf-8",
};

/** The Content-Type of a path, by its extension (application/octet-stream when unknown). */
export function contentTypeOf(path: string): string {
    const dot = path.lastIndexOf(".");
    const ext = dot >= 0 ? path.slice(dot + 1).toLowerCase() : "";
    return CONTENT_TYPES[ext] ?? "application/octet-stream";
}

/** Headers of every byte served from the pack: never run as a page, never sniffed. */
export function byteHeaders(ctx: Ctx, extra: Record<string, string>): Headers {
    const h = new Headers({
        "x-content-type-options": "nosniff",
        "referrer-policy": "no-referrer",
        "cross-origin-resource-policy": "same-origin",
        // An SVG or an HTML-looking file opened on its own runs nothing in the site's origin.
        "content-security-policy": "default-src 'none'; img-src 'self' data:; media-src 'self'; style-src 'unsafe-inline'; sandbox",
        "x-request-id": ctx.requestId,
        ...extra,
    });
    return h;
}

/** `Content-Disposition` with an ASCII fallback and the UTF-8 name. */
export function dispositionOf(kind: "inline" | "attachment", name: string): string {
    const ascii = name.replace(/[^\x20-\x7e]/g, "_").replace(/["\\;]/g, "_") || "asset";
    return `${kind}; filename="${ascii}"; filename*=UTF-8''${encodeURIComponent(name)}`;
}

/** A single `bytes=` range of a resource of `size` bytes: [start, end] inclusive; null = the whole; "bad" = 416. */
export function parseRange(header: string | null, size: number): [number, number] | null | "bad" {
    if (!header) return null;
    const m = /^bytes=(\d*)-(\d*)$/.exec(header.trim());
    if (!m) return null; // several ranges or another unit: the whole resource (RFC 9110 allows it)
    const [, a = "", b = ""] = m;
    if (a === "" && b === "") return null;
    if (size === 0) return "bad";
    if (a === "") {
        const n = Number(b);
        if (n === 0) return "bad";
        return [Math.max(0, size - n), size - 1];
    }
    const start = Number(a);
    const end = b === "" ? size - 1 : Math.min(Number(b), size - 1);
    if (start >= size || end < start) return "bad";
    return [start, end];
}

export async function readRange(ctx: Ctx, pack: LoadedPack, offset: number, length: number): Promise<R2ObjectBody> {
    let obj: R2ObjectBody | null;
    try {
        obj = await ctx.env.STORAGE.get(pack.row.pack_key, { range: { offset, length } });
    } catch (e) {
        log("error", "asset_pack_read_failed", { sha256: pack.row.sha256, error: e instanceof Error ? e.message : String(e) });
        obj = null;
    }
    if (!obj) throw unavailable("Le paquet d'assets est introuvable sur le serveur.");
    return obj;
}

/** GET …/assets/file: the asset's bytes (HTTP Range for the audio players), inline or as a download. */
export async function serveFile(ctx: Ctx, pack: LoadedPack, asset: PackAsset, download: boolean): Promise<Response> {
    const etag = `"${asset.sha256 || pack.row.sha256 + "-" + asset.offset}"`;
    const common = {
        etag,
        "cache-control": "private, no-cache",
        "accept-ranges": "bytes",
        "content-disposition": dispositionOf(download ? "attachment" : "inline", asset.name),
    };
    if (ctx.request.headers.get("if-none-match") === etag) return new Response(null, { status: 304, headers: byteHeaders(ctx, common) });
    const range = download ? null : parseRange(ctx.request.headers.get("range"), asset.length);
    if (range === "bad")
        return new Response(null, { status: 416, headers: byteHeaders(ctx, { ...common, "content-range": `bytes */${asset.length}` }) });
    const [start, end] = range ?? [0, asset.length - 1];
    const length = asset.length === 0 ? 0 : end - start + 1;
    const headers = byteHeaders(ctx, { ...common, "content-type": contentTypeOf(asset.path), "content-length": String(length) });
    if (range) headers.set("content-range", `bytes ${start}-${end}/${asset.length}`);
    if (length === 0 || ctx.request.method === "HEAD") return new Response(null, { status: range ? 206 : 200, headers });
    const obj = await readRange(ctx, pack, asset.offset + start, length);
    return new Response(obj.body, { status: range ? 206 : 200, headers });
}

/** The image format of a thumbnail, by its first bytes. */
function imageTypeOf(b: Uint8Array): string {
    if (b[0] === 0x89 && b[1] === 0x50 && b[2] === 0x4e && b[3] === 0x47) return "image/png";
    if (b[0] === 0xff && b[1] === 0xd8 && b[2] === 0xff) return "image/jpeg";
    if (b[0] === 0x47 && b[1] === 0x49 && b[2] === 0x46) return "image/gif";
    if (b[0] === 0x52 && b[1] === 0x49 && b[2] === 0x46 && b[3] === 0x46 && b[8] === 0x57 && b[9] === 0x45 && b[10] === 0x42 && b[11] === 0x50) return "image/webp";
    return "application/octet-stream";
}

/** GET …/assets/thumb: the asset's thumbnail (404 when it has none). */
export async function serveThumb(ctx: Ctx, pack: LoadedPack, asset: PackAsset): Promise<Response> {
    const t = asset.thumb;
    if (!t) throw new ApiError(404, "THUMB_NOT_FOUND", "Cet asset n'a pas de vignette.");
    const etag = `"t-${pack.row.sha256}-${t.offset}"`;
    // The site asks with ?v=<pack hash>: that URL never changes content, the browser may keep it.
    const immutable = ctx.url.searchParams.get("v") === pack.row.sha256;
    const common = { etag, "cache-control": immutable ? "private, max-age=31536000, immutable" : "private, no-cache" };
    if (ctx.request.headers.get("if-none-match") === etag) return new Response(null, { status: 304, headers: byteHeaders(ctx, common) });
    const obj = await readRange(ctx, pack, t.offset, t.length);
    const bytes = new Uint8Array(await obj.arrayBuffer());
    return new Response(ctx.request.method === "HEAD" ? null : bytes, {
        headers: byteHeaders(ctx, { ...common, "content-type": imageTypeOf(bytes), "content-length": String(bytes.byteLength) }),
    });
}

// ------------------------------------------------------------------ ZIP of a folder

/** The folder `id` and every folder under it. */
export function folderAndBelow(pack: LoadedPack, id: string): Set<string> {
    const children = new Map<string, string[]>();
    for (const f of pack.folders) {
        const list = children.get(f.parent) ?? [];
        list.push(f.id);
        children.set(f.parent, list);
    }
    const out = new Set<string>([id]);
    const queue = [id];
    while (queue.length) {
        for (const c of children.get(queue.shift()!) ?? [])
            if (!out.has(c)) {
                out.add(c);
                queue.push(c);
            }
    }
    return out;
}

/** The assets of a folder and its sub-folders, in the order of the pack. */
export function assetsOfFolder(pack: LoadedPack, id: string): PackAsset[] {
    const set = folderAndBelow(pack, id);
    return pack.assets.filter((a) => set.has(a.folder)).sort((a, b) => a.offset - b.offset || (a.path < b.path ? -1 : 1));
}

const encoder = new TextEncoder();

/** MS-DOS time and date of an ISO instant (UTC), as ZIP headers keep them. */
function dosStamp(iso: string): { time: number; date: number } {
    const d = new Date(iso);
    const ok = !Number.isNaN(d.getTime()) && d.getUTCFullYear() >= 1980 && d.getUTCFullYear() <= 2107;
    const t = ok ? d : new Date(Date.UTC(1980, 0, 1));
    return {
        time: (t.getUTCHours() << 11) | (t.getUTCMinutes() << 5) | Math.floor(t.getUTCSeconds() / 2),
        date: ((t.getUTCFullYear() - 1980) << 9) | ((t.getUTCMonth() + 1) << 5) | t.getUTCDate(),
    };
}

/** 2.149: a texture replaced online (assetOverrides.ts): its published file in R2, its size and CRC-32. */
export interface ZipOverride {
    key: string;
    bytes: number;
    crc32: number;
}

interface ZipPlan {
    /** `source`: the R2 key of a texture replaced online (its published version), null for a file of pack.bin. */
    entries: { asset: PackAsset; name: Uint8Array; headerOffset: number; source: string | null }[];
    /** Byte ranges of pack.bin read one after the other (neighbouring files together). */
    reads: { offset: number; end: number; entries: number[] }[];
    total: number;
    filesBytes: number;
}

/**
 * Where each entry goes in the ZIP and which ranges of the pack hold them. A path of `overrides` goes in with its
 * published file (read from R2 after the pack's files), under the same name.
 */
export function planZip(assets: PackAsset[], overrides: ReadonlyMap<string, ZipOverride> = new Map()): ZipPlan {
    const entries: ZipPlan["entries"] = [];
    let at = 0;
    let filesBytes = 0;
    let central = 0;
    const replaced = assets.filter((a) => overrides.has(a.path));
    for (const original of [...assets.filter((a) => !overrides.has(a.path)), ...replaced]) {
        const o = overrides.get(original.path);
        const asset = o ? { ...original, bytes: o.bytes, length: o.bytes, crc32: o.crc32 } : original;
        const name = encoder.encode(asset.path);
        entries.push({ asset, name, headerOffset: at, source: o ? o.key : null });
        at += 30 + name.byteLength + asset.length;
        central += 46 + name.byteLength;
        filesBytes += asset.length;
    }
    const group = (gap: number) => {
        const reads: ZipPlan["reads"] = [];
        entries.forEach((e, i) => {
            if (e.source) return;
            const last = reads[reads.length - 1];
            if (last && e.asset.offset >= last.end && e.asset.offset - last.end <= gap) {
                last.entries.push(i);
                last.end = e.asset.offset + e.asset.length;
            } else reads.push({ offset: e.asset.offset, end: e.asset.offset + e.asset.length, entries: [i] });
        });
        return reads;
    };
    let gap = 64 * 1024;
    let reads = group(gap);
    while (reads.length > ZIP_MAX_READS && gap < 1 << 30) reads = group((gap *= 4));
    return { entries, reads, total: at + central + 22, filesBytes };
}

function localHeader(e: ZipPlan["entries"][number], stamp: { time: number; date: number }): Uint8Array {
    const out = new Uint8Array(30 + e.name.byteLength);
    const v = new DataView(out.buffer);
    v.setUint32(0, 0x04034b50, true);
    v.setUint16(4, 20, true);
    v.setUint16(6, 0x0800, true); // UTF-8 names
    v.setUint16(8, 0, true); // stored
    v.setUint16(10, stamp.time, true);
    v.setUint16(12, stamp.date, true);
    v.setUint32(14, e.asset.crc32, true);
    v.setUint32(18, e.asset.length, true);
    v.setUint32(22, e.asset.length, true);
    v.setUint16(26, e.name.byteLength, true);
    v.setUint16(28, 0, true);
    out.set(e.name, 30);
    return out;
}

function centralDirectory(plan: ZipPlan, stamp: { time: number; date: number }): Uint8Array {
    const size = plan.entries.reduce((n, e) => n + 46 + e.name.byteLength, 0);
    const cdOffset = plan.total - 22 - size;
    const out = new Uint8Array(size + 22);
    const v = new DataView(out.buffer);
    let at = 0;
    for (const e of plan.entries) {
        v.setUint32(at, 0x02014b50, true);
        v.setUint16(at + 4, 20, true);
        v.setUint16(at + 6, 20, true);
        v.setUint16(at + 8, 0x0800, true);
        v.setUint16(at + 10, 0, true);
        v.setUint16(at + 12, stamp.time, true);
        v.setUint16(at + 14, stamp.date, true);
        v.setUint32(at + 16, e.asset.crc32, true);
        v.setUint32(at + 20, e.asset.length, true);
        v.setUint32(at + 24, e.asset.length, true);
        v.setUint16(at + 28, e.name.byteLength, true);
        // extra, comment, disk, internal attributes, external attributes: 0
        v.setUint32(at + 42, e.headerOffset, true);
        out.set(e.name, at + 46);
        at += 46 + e.name.byteLength;
    }
    v.setUint32(at, 0x06054b50, true);
    v.setUint16(at + 8, plan.entries.length, true);
    v.setUint16(at + 10, plan.entries.length, true);
    v.setUint32(at + 12, size, true);
    v.setUint32(at + 16, cdOffset, true);
    return out;
}

/** Reads exactly what it is asked from a stream: skip `n` bytes, pass `n` bytes on. */
class ExactReader {
    private rest: Uint8Array | null = null;
    constructor(private readonly reader: ReadableStreamDefaultReader<Uint8Array>) {}

    private async chunk(): Promise<Uint8Array> {
        if (this.rest && this.rest.byteLength) {
            const c = this.rest;
            this.rest = null;
            return c;
        }
        const { done, value } = await this.reader.read();
        if (done || !value) throw new Error("pack.bin plus court que son manifeste");
        return value;
    }

    async take(n: number, sink: ((b: Uint8Array) => Promise<void>) | null): Promise<void> {
        while (n > 0) {
            const c = await this.chunk();
            const used = Math.min(n, c.byteLength);
            if (sink) await sink(c.subarray(0, used));
            if (used < c.byteLength) this.rest = c.subarray(used);
            n -= used;
        }
    }
}

/** Streams the ZIP of `plan` into `writable` (files stored, sizes and CRC-32 from the manifest). */
async function writeZip(ctx: Ctx, pack: LoadedPack, plan: ZipPlan, writable: WritableStream<Uint8Array>): Promise<void> {
    const writer = writable.getWriter();
    const stamp = dosStamp(pack.row.published_at);
    const write = (b: Uint8Array) => writer.write(b);
    try {
        for (const r of plan.reads) {
            // Only empty files in this range: nothing to read.
            const reader =
                r.end > r.offset ? new ExactReader((await readRange(ctx, pack, r.offset, r.end - r.offset)).body.getReader() as ReadableStreamDefaultReader<Uint8Array>) : null;
            let pos = r.offset;
            for (const i of r.entries) {
                const e = plan.entries[i]!;
                await write(localHeader(e, stamp));
                if (reader) {
                    await reader.take(e.asset.offset - pos, null);
                    await reader.take(e.asset.length, write);
                }
                pos = e.asset.offset + e.asset.length;
            }
        }
        // 2.149: the textures replaced online, last (their published file, read whole from R2).
        for (const e of plan.entries) {
            if (!e.source) continue;
            await write(localHeader(e, stamp));
            const obj = await ctx.env.STORAGE.get(e.source);
            if (!obj || obj.size !== e.asset.length) throw new Error("replaced file missing or of another size: " + e.source);
            await new ExactReader(obj.body.getReader() as ReadableStreamDefaultReader<Uint8Array>).take(e.asset.length, write);
        }
        await write(centralDirectory(plan, stamp));
        await writer.close();
    } catch (e) {
        log("error", "asset_zip_failed", { sha256: pack.row.sha256, error: e instanceof Error ? e.message : String(e) });
        await writer.abort(e).catch(() => {});
    }
}

/** GET …/assets/zip: a STORED ZIP of the folder's files, streamed with its exact length. */
export function serveZip(ctx: Ctx, pack: LoadedPack, folder: PackFolder, overrides: ReadonlyMap<string, ZipOverride> = new Map()): Response {
    const assets = assetsOfFolder(pack, folder.id);
    if (assets.length === 0) throw new ApiError(404, "FOLDER_EMPTY", "Ce dossier ne contient aucun asset.");
    const plan = planZip(assets, overrides);
    if (plan.filesBytes > ZIP_MAX_BYTES || assets.length > ZIP_MAX_FILES) {
        const mb = Math.ceil(plan.filesBytes / (1024 * 1024));
        throw new ApiError(
            413,
            "ZIP_TOO_LARGE",
            `Ce dossier pèse ${mb} Mo pour ${assets.length} fichiers : un ZIP est limité à ${ZIP_MAX_BYTES / (1024 * 1024)} Mo et ${ZIP_MAX_FILES} fichiers. Téléchargez un sous-dossier ou les fichiers un par un.`,
            { bytes: plan.filesBytes, files: assets.length, max_bytes: ZIP_MAX_BYTES, max_files: ZIP_MAX_FILES },
        );
    }
    const name = "cosmic-assets-" + (folder.id.replace(/[^A-Za-z0-9_-]+/g, "-").replace(/^-+|-+$/g, "") || "dossier") + ".zip";
    const headers = byteHeaders(ctx, {
        "content-type": "application/zip",
        "content-disposition": dispositionOf("attachment", name),
        "content-length": String(plan.total),
        "cache-control": "private, no-store",
    });
    if (ctx.request.method === "HEAD") return new Response(null, { headers });
    const { readable, writable } = new FixedLengthStream(plan.total);
    ctx.exec.waitUntil(writeZip(ctx, pack, plan, writable));
    return new Response(readable, { headers });
}
