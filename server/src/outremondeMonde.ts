// 2.216: L'Outremonde updated without a new installer (docs/online/OUTREMONDE_EN_LIGNE.md). The release tool
// (tools/release/publish_outremonde.sh) writes a revision of the world's files to R2, `outremonde/r<n>/<file>`, then its
// manifest `outremonde/actuel.json`, last. The game reads the manifest, downloads the files of a revision made for its own
// version and its own rules (`jeu`, `simulation`), checks each one against the manifest's SHA-256 and size, and plays them
// from its next « moment sûr » (no game of the Outremonde under way; worldStamp tells it at once that one was published);
// offline, or for any other game, it plays the world it was installed with.
//
// The manifest is our own release's, read defensively all the same (cleanManifest). A client never names an R2 key: it
// names a file of the current manifest under its revision, and nothing else is served.

import { byteHeaders } from "./assetPack";
import { ApiError, Errors, json, log, type Ctx } from "./http";
import { memoryLimit, RULES } from "./ratelimit";

const MANIFEST_KEY = "outremonde/actuel.json";
const NAME_RE = /^[a-z0-9_]{1,40}\.json$/;
const SHA_RE = /^[0-9a-f]{64}$/;
const SEMVER = /^\d{1,4}\.\d{1,4}\.\d{1,4}$/;
const MAX_FILES = 16;
const MAX_FILE_BYTES = 64 * 1024 * 1024;

export interface WorldFile {
    name: string;
    sha256: string;
    bytes: number;
}

export interface WorldManifest {
    revision: number;
    jeu: string; // the game version it was made for (the game takes it only if it is its own)
    simulation: number; // kSimulationVersion of that game (the same check, for its rules)
    published_at: string;
    files: WorldFile[];
}

/** The manifest if it holds (null: not one): a revision, a game, its rules, and at most 16 plain file names, each once. */
export function cleanManifest(o: unknown): WorldManifest | null {
    if (!o || typeof o !== "object") return null;
    const m = o as Record<string, unknown>;
    const { revision, jeu, simulation, published_at, files } = m;
    if (!Number.isInteger(revision) || (revision as number) < 1 || (revision as number) > 1_000_000) return null;
    if (typeof jeu !== "string" || !SEMVER.test(jeu)) return null;
    if (!Number.isInteger(simulation) || (simulation as number) < 1 || (simulation as number) > 100_000) return null;
    if (typeof published_at !== "string" || published_at.length > 40) return null;
    if (!Array.isArray(files) || files.length < 1 || files.length > MAX_FILES) return null;
    const seen = new Set<string>();
    const clean: WorldFile[] = [];
    for (const f of files) {
        if (!f || typeof f !== "object") return null;
        const { name, sha256, bytes } = f as Record<string, unknown>;
        if (typeof name !== "string" || !NAME_RE.test(name) || seen.has(name)) return null;
        if (typeof sha256 !== "string" || !SHA_RE.test(sha256)) return null;
        if (!Number.isInteger(bytes) || (bytes as number) < 2 || (bytes as number) > MAX_FILE_BYTES) return null;
        seen.add(name);
        clean.push({ name, sha256, bytes: bytes as number });
    }
    if (!seen.has("monde.json")) return null; // the world's index: without it, no world
    return { revision: revision as number, jeu, simulation: simulation as number, published_at, files: clean };
}

let stampCache: { at: number; value: string } | null = null;

/**
 * The world's part of the content stamp (siteEditor.contentStamp, sent by GET /social/unread and /events/live): the
 * manifest's etag, so that a game sees a publication within a minute and downloads it (no restart). Read from R2 at most
 * every 30 s per isolate: the games poll often, a publication is rare.
 */
export async function worldStamp(ctx: Pick<Ctx, "env">): Promise<string> {
    const now = Date.now();
    if (stampCache && now - stampCache.at < 30_000) return stampCache.value;
    const head = await ctx.env.STORAGE.head(MANIFEST_KEY).catch(() => null);
    stampCache = { at: now, value: head ? `w${head.etag}` : "" };
    return stampCache.value;
}

async function current(ctx: Ctx): Promise<WorldManifest | null> {
    const obj = await ctx.env.STORAGE.get(MANIFEST_KEY).catch(() => null);
    if (!obj) return null;
    let parsed: unknown = null;
    try {
        parsed = JSON.parse(await obj.text());
    } catch {
        // a damaged manifest serves nothing: the games keep what they have
    }
    const m = cleanManifest(parsed);
    if (!m) log("error", "outremonde_manifest_invalid", { key: MANIFEST_KEY });
    return m;
}

/** GET /outremonde/monde — the current revision of the world ({monde: null}: none published, the games keep theirs). */
export async function worldManifest(ctx: Ctx): Promise<Response> {
    memoryLimit(ctx, RULES.outremondeMonde, "ip:" + ctx.ip);
    return json(ctx, { monde: await current(ctx) }, { headers: { "cache-control": "public, max-age=60" } });
}

/** GET /outremonde/monde/{revision}/{name} — one file of the current revision, as published (never another revision's). */
export async function worldFile(ctx: Ctx, revision: string, name: string): Promise<Response> {
    memoryLimit(ctx, RULES.outremondeMonde, "ip:" + ctx.ip);
    const notFound = () => Errors.notFound("WORLD_FILE_NOT_FOUND", "Fichier du monde introuvable.");
    if (!/^\d{1,7}$/.test(revision) || !NAME_RE.test(name)) throw notFound();
    const m = await current(ctx);
    const f = m && m.revision === Number(revision) ? m.files.find((x) => x.name === name) : undefined;
    if (!m || !f) throw notFound();
    const etag = `"${f.sha256}"`;
    const common = { etag, "cache-control": "public, max-age=31536000, immutable" };
    if (ctx.request.headers.get("if-none-match") === etag) return new Response(null, { status: 304, headers: byteHeaders(ctx, common) });
    const obj = await ctx.env.STORAGE.get(`outremonde/r${m.revision}/${f.name}`).catch(() => null);
    if (!obj) {
        log("error", "outremonde_file_missing", { revision: m.revision, name: f.name });
        throw new ApiError(503, "WORLD_FILE_UNAVAILABLE", "Ce fichier du monde est introuvable sur le serveur.", undefined, { "retry-after": "60" });
    }
    return new Response(obj.body, { headers: byteHeaders(ctx, { ...common, "content-type": "application/json; charset=utf-8" }) });
}
