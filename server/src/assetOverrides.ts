// Site de gestion, étape 2 (2.149, docs/online/SITE.md « Textures remplacées »): a texture of the asset pack
// (a PNG of type "image") replaced online, without a new installer. Display only: the deterministic simulation
// never reads a replaced file (a path the manifest marks `locked` is refused), so no run, replay or record changes.
//
// On the site (cookie session + CSRF, site.ts): a PNG is imported for one path (POST /site/assets/upload) and
// checked by the server before anything is stored (pngCheck.ts: a real PNG the game's decoder reads, the size of
// the original, the pixels inflated completely); it becomes revision n of that path, « proposed ». An
// administrator may then try it in their own game only (a row of asset_override_trials), publish it for every
// player (the revision published before becomes « retired »), reject it, or put the original back for everyone.
// Every decision is written to the Journal (kind « asset », « Textures »).
//
// For the game (public routes, optional game session): GET /assets/overrides lists the published revisions, and
// for an administrator's session their own trials too (a trial replaces the published revision of its path in
// that list); GET /assets/overrides/file?sha= serves the PNG of a published revision, or of a trial of the
// calling administrator, and nothing else (a rejected or retired file: 404). GET /social/unread carries the
// global counter `assetsGeneration`, raised by every change of a live set: a game that sees it change reads the
// list again. The game applies a revision only over the original it was made on (`baseSha256`).
//
// Never trust the client: the administrator comes from the session only; a revision is named by its id, a file by
// its hash, looked up in D1, and the R2 key always comes from the row (`assetoverrides/<sha256>.png`).
//
// 2.151 (« Haute résolution », docs/ASSET_OVERRIDES.md): a revision may be 2 or 4 times the original's size (its
// `scale`, found by the import: the same grid in logical pixels, multiplied), within the GPU's limits
// (pngCheck.ts allowedScales). The games before 2.151 never receive one whose scale is not 1: they keep the original of
// that path. A game that draws them asks GET /assets/overrides?scales=1,2,4.

import { actorDetails } from "./apiKeys";
import { audit, type AuthInfo } from "./auth";
import { byteHeaders, dispositionOf, loadCurrentPack, readRange, type LoadedPack, type PackAsset } from "./assetPack";
import { sha256Hex } from "./crypto";
import { ApiError, Errors, json, log, nowIso, readJsonObject, readLimited, type Ctx } from "./http";
import { PNG_MAX_BYTES, allowedScales, check, checkPixels, checkPngStructure, crc32, dimensionsCheck, isScale, pngHeader, type Check, type PngHeader, type Scale } from "./pngCheck";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";
import { Validator } from "./validate";

export type StoredStatus = "proposed" | "published" | "retired" | "rejected";
/** What the API says of a revision: its stored status, or « trial » while an administrator tries it. */
export type RevisionStatus = StoredStatus | "trial";

const PATH_MAX = 300;
const HEX64 = /^[0-9a-f]{64}$/;
const R2_PREFIX = "assetoverrides/";

interface RevisionRow {
    id: number;
    path: string;
    revision: number;
    status: StoredStatus;
    sha256: string;
    r2_key: string;
    bytes: number;
    crc32: number;
    width: number;
    height: number;
    /** 2.151: 1, 2 or 4 (the PNG is width × height, the original width / scale × height / scale). */
    scale: number;
    base_sha256: string;
    pack_sha256: string;
    game_version: string;
    checks: string;
    created_at: string;
    created_by: string | null;
    created_name: string;
    published_at: string | null;
    published_by: string | null;
    published_name: string | null;
    decided_at: string | null;
    decided_by: string | null;
    decided_name: string | null;
}

interface TrialRow {
    player_id: string;
    username: string;
    path: string;
    revision_id: number;
    created_at: string;
}

/** A revision with the names of its accounts (their current username, or the one written at the time). */
const REVISION_SQL = `SELECT r.*, COALESCE(c.username, r.created_by_username) AS created_name,
       COALESCE(p.username, r.published_by_username) AS published_name, COALESCE(d.username, r.decided_by_username) AS decided_name
  FROM asset_overrides r
  LEFT JOIN players c ON c.id = r.created_by
  LEFT JOIN players p ON p.id = r.published_by
  LEFT JOIN players d ON d.id = r.decided_by`;

/** The trials that count: those of accounts still active administrators. */
const TRIAL_SQL = `SELECT t.player_id, pl.username, t.path, t.revision_id, t.created_at
  FROM asset_override_trials t JOIN players pl ON pl.id = t.player_id
  WHERE pl.role = 'admin' AND pl.account_status = 'active'`;

const isActiveAdmin = (p: { role?: string | null; account_status: string }) => p.role === "admin" && p.account_status === "active";

// ------------------------------------------------------------------ the counter

/** The global counter « generation » (GET /social/unread: assetsGeneration). */
export async function generation(db: D1Database): Promise<number> {
    return (await db.prepare("SELECT generation FROM asset_override_state WHERE id = 1").first<number>("generation")) ?? 0;
}

/** Raises the counter when `condition` (SQL, its own binds after ?1 = now) holds. */
function bump(db: D1Database, now: string, condition = "1", ...binds: unknown[]): D1PreparedStatement {
    return db.prepare(`UPDATE asset_override_state SET generation = generation + 1, updated_at = ?1 WHERE id = 1 AND (${condition})`).bind(now, ...binds);
}

/** Backups (backups.ts): an import replaced the rows; every game reads the list again. */
export function bumpAfterImport(db: D1Database, now: string): D1PreparedStatement {
    return bump(db, now);
}

// ------------------------------------------------------------------ helpers

const revisionNotFound = () => Errors.notFound("REVISION_NOT_FOUND", "Révision introuvable.");

function queryPath(ctx: Ctx): string {
    const path = ctx.url.searchParams.get("path") ?? "";
    if (!path || path.length > PATH_MAX) throw Errors.validation([{ field: "path", message: "chemin d'asset attendu" }]);
    return path;
}

async function bodyId(ctx: Ctx): Promise<number> {
    const v = new Validator(await readJsonObject(ctx, 1024), ["id"]);
    const id = v.int("id", { min: 1, max: Number.MAX_SAFE_INTEGER });
    v.done();
    return id!;
}

async function revisionById(db: D1Database, id: number): Promise<RevisionRow | null> {
    return db.prepare(`${REVISION_SQL} WHERE r.id = ?1`).bind(id).first<RevisionRow>();
}

/** The original of `asset` in the pack: its header (null when it is not a PNG) and its SHA-256. */
async function originalOf(ctx: Ctx, pack: LoadedPack, asset: PackAsset): Promise<{ header: PngHeader | null; sha256: string }> {
    if (asset.length < 33) return { header: null, sha256: asset.sha256 };
    if (asset.sha256) {
        const obj = await readRange(ctx, pack, asset.offset, 33);
        return { header: pngHeader(new Uint8Array(await obj.arrayBuffer())), sha256: asset.sha256 };
    }
    // A manifest without the file's hash: read whole (once per upload or decision).
    const obj = await readRange(ctx, pack, asset.offset, asset.length);
    const bytes = new Uint8Array(await obj.arrayBuffer());
    return { header: pngHeader(bytes), sha256: await sha256Hex(bytes) };
}

const person = (id: string | null, username: string | null) => (username || id ? { id, username } : null);

function parseChecks(text: string): Check[] {
    try {
        const v = JSON.parse(text);
        return Array.isArray(v) ? (v as Check[]) : [];
    } catch {
        return [];
    }
}

/** A revision as the site shows it. `asset` is the path's entry of the current pack (null when it left the pack). */
function revisionJson(r: RevisionRow, trials: TrialRow[], me: string, baseSha: string | null) {
    const mine = trials.filter((t) => t.revision_id === r.id);
    const status: RevisionStatus = mine.length && (r.status === "proposed" || r.status === "retired") ? "trial" : r.status;
    return {
        id: r.id,
        path: r.path,
        revision: r.revision,
        status,
        stored_status: r.status,
        sha256: r.sha256,
        bytes: r.bytes,
        width: r.width,
        height: r.height,
        scale: r.scale,
        base_sha256: r.base_sha256,
        // Whether it still applies over the original of the current pack (null: the path left the pack).
        base_matches: baseSha === null ? null : r.base_sha256 === baseSha,
        game_version: r.game_version,
        created_at: r.created_at,
        by: person(r.created_by, r.created_name),
        published_at: r.published_at,
        published_by: person(r.published_by, r.published_name),
        decided_at: r.decided_at,
        decided_by: person(r.decided_by, r.decided_name),
        trials: mine.map((t) => ({ player: { id: t.player_id, username: t.username }, since: t.created_at, mine: t.player_id === me })),
        mine_trial: mine.some((t) => t.player_id === me),
        checks: parseChecks(r.checks),
    };
}

/** The history of a path: the original first, then every revision (1, 2, 3…). */
async function history(ctx: Ctx, path: string, me: string) {
    const db = ctx.env.DB;
    const [rows, trials, pack, gen] = await Promise.all([
        db.prepare(`${REVISION_SQL} WHERE r.path = ?1 ORDER BY r.revision`).bind(path).all<RevisionRow>(),
        db.prepare(`${TRIAL_SQL} AND t.path = ?1`).bind(path).all<TrialRow>(),
        loadCurrentPack(ctx.env),
        generation(db),
    ]);
    const asset = pack?.byPath.get(path) ?? null;
    if (!asset && !rows.results.length) throw Errors.notFound("ASSET_NOT_FOUND", "Cet asset n'est pas dans le paquet d'assets actuel.");
    const baseSha = asset && pack ? (asset.sha256 || (await originalOf(ctx, pack, asset)).sha256) : null;
    const published = rows.results.find((r) => r.status === "published") ?? null;
    const myTrial = trials.results.find((t) => t.player_id === me) ?? null;
    const original = {
        id: null,
        path,
        revision: 0,
        status: "original" as const,
        live: !published,
        in_pack: !!asset,
        sha256: baseSha,
        bytes: asset?.bytes ?? null,
        width: asset?.width ?? null,
        height: asset?.height ?? null,
        scale: 1,
        game_version: pack?.gameVersion ?? null,
    };
    return {
        path,
        asset: asset
            ? {
                  name: asset.name,
                  type: asset.type,
                  locked: asset.locked,
                  width: asset.width,
                  height: asset.height,
                  bytes: asset.bytes,
                  sha256: baseSha,
                  // 2.151: the sizes an import may have (none for a file that may not be replaced).
                  accepted_sizes: acceptedSizes(asset),
              }
            : null,
        live_revision: published?.revision ?? 0,
        my_trial_revision: myTrial ? (rows.results.find((r) => r.id === myTrial.revision_id)?.revision ?? null) : null,
        revisions: [original, ...rows.results.map((r) => revisionJson(r, trials.results, me, baseSha))],
        generation: gen,
        max_bytes: PNG_MAX_BYTES,
    };
}

/** The sizes a replacement of `asset` may have: [{scale, width, height}], ×1 first; none when it may not be replaced. */
function acceptedSizes(asset: PackAsset): { scale: Scale; width: number; height: number }[] {
    if (asset.locked || asset.type !== "image" || !/\.png$/i.test(asset.path) || !(asset.width > 0 && asset.height > 0)) return [];
    return allowedScales(asset.width, asset.height).map((s) => ({ scale: s, width: asset.width * s, height: asset.height * s }));
}

/** What the Journal keeps of an action on a texture (revision 0: the original; 2.151: its scale, 1 for the original). */
function journalAsset(
    r: { path: string; revision: number; sha256: string | null; width: number | null; height: number | null; bytes: number | null; scale?: number },
    previous: number,
) {
    return { path: r.path, revision: r.revision, previous_revision: previous, sha256: r.sha256, width: r.width, height: r.height, scale: r.scale ?? 1, bytes: r.bytes };
}

async function liveRevision(db: D1Database, path: string): Promise<number> {
    return (await db.prepare("SELECT revision FROM asset_overrides WHERE path = ?1 AND status = 'published'").bind(path).first<number>("revision")) ?? 0;
}

/** A revision may be tried or published only over the original of the current pack, on a path that may be replaced. */
async function assertApplicable(ctx: Ctx, r: RevisionRow): Promise<void> {
    const pack = await loadCurrentPack(ctx.env);
    const asset = pack?.byPath.get(r.path);
    if (!pack || !asset) throw Errors.conflict("ASSET_NOT_IN_PACK", "Cet asset n'est plus dans le paquet d'assets actuel : sa révision ne peut plus être essayée ni publiée.");
    if (asset.locked) throw Errors.conflict("ASSET_LOCKED", "Fichier verrouillé : le jeu s'en sert comme donnée (simulation, replays ou table), il ne peut pas être remplacé.");
    if (asset.type !== "image") throw Errors.conflict("ASSET_NOT_IMAGE", "Seules les images PNG peuvent être remplacées.");
    const base = asset.sha256 || (await originalOf(ctx, pack, asset)).sha256;
    if (r.base_sha256 !== base)
        throw Errors.conflict(
            "ORIGINAL_CHANGED",
            "L'original a changé dans le paquet actuel (nouvelle version du jeu) : importe une nouvelle version faite sur l'original actuel.",
        );
}

// ------------------------------------------------------------------ site: import

/**
 * POST /site/assets/upload?path=… (body: the PNG, image/png). Every check is made and answered as a list; one
 * failed: 422 ASSET_CHECKS_FAILED with the list (details.checks), and nothing is stored. Else the PNG goes to R2
 * (assetoverrides/<sha256>.png), then its row (revision n+1 of the path, « proposed »). Journal: admin_asset_uploaded.
 */
export async function upload(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteUpload, "player:" + auth.player.id);
    const path = queryPath(ctx);
    const type = (ctx.request.headers.get("content-type") ?? "").toLowerCase();
    if (!type.startsWith("image/png") && !type.startsWith("application/octet-stream"))
        throw new ApiError(415, "UNSUPPORTED_MEDIA_TYPE", "Le corps doit être l'image PNG (image/png).");
    let bytes: Uint8Array | null;
    try {
        bytes = await readLimited(ctx.request, PNG_MAX_BYTES);
    } catch (e) {
        if (!(e instanceof ApiError) || e.status !== 413) throw e;
        bytes = null;
    }
    const checks: Check[] = [];
    const pack = await loadCurrentPack(ctx.env);
    const asset = pack?.byPath.get(path) ?? null;
    let original: { header: PngHeader | null; sha256: string } | null = null;
    if (!pack) checks.push(check("asset", false, "assetNoPack"));
    else if (!asset) checks.push(check("asset", false, "assetMissing"));
    else if (asset.type !== "image") checks.push(check("asset", false, "assetType", asset.type));
    else {
        original = await originalOf(ctx, pack, asset);
        if (!original.header || !asset.path.toLowerCase().endsWith(".png")) checks.push(check("asset", false, "assetNotPng"));
        else checks.push(check("asset", true, "assetOk", original.header.width, original.header.height));
    }
    if (asset) checks.push(asset.locked ? check("unlocked", false, "locked", asset.locked) : check("unlocked", true, "unlockedOk"));
    if (bytes === null) checks.push(check("weight", false, "weightTooBig"));
    else if (bytes.length === 0) checks.push(check("weight", false, "weightEmpty"));
    else checks.push(check("weight", true, "weightOk", Math.max(0.1, Math.round(bytes.length / 102.4) / 10)));

    let header: PngHeader | null = null;
    let scale: Scale | null = null;
    if (bytes && bytes.length) {
        const report = checkPngStructure(bytes);
        checks.push(...report.checks);
        header = report.header;
        const want = original?.header;
        if (header && want) {
            // 2.151: ×1, or ×2 / ×4 of the original within the GPU's limits (the same grid at that scale).
            const dims = dimensionsCheck(header, want);
            checks.push(dims.check);
            scale = dims.scale;
            // The pixels are inflated only for an accepted size: never more than it calls for.
            if (scale !== null && report.idat) checks.push(await checkPixels(header, report.idat));
        }
    }
    let sha = "";
    if (bytes && header && original && scale !== null && checks.every((c) => c.ok)) {
        sha = await sha256Hex(bytes);
        const same = sha === original.sha256 ? 0 : await ctx.env.DB.prepare(
            "SELECT revision FROM asset_overrides WHERE path = ?1 AND sha256 = ?2 AND status <> 'rejected' ORDER BY revision LIMIT 1",
        )
            .bind(path, sha)
            .first<number>("revision");
        if (sha === original.sha256) checks.push(check("new", false, "sameAsOriginal"));
        else if (same) checks.push(check("new", false, "sameAsRevision", same));
        else checks.push(check("new", true, "newOk"));
    }
    if (!sha || checks.some((c) => !c.ok))
        throw new ApiError(422, "ASSET_CHECKS_FAILED", "Le fichier n'a pas passé les vérifications du serveur : rien n'a été enregistré.", { checks });

    // Stored: the file first (under its own hash: the same bytes are kept once), then its row.
    const png = bytes!;
    const key = `${R2_PREFIX}${sha}.png`;
    const head = await ctx.env.STORAGE.head(key);
    if (!head || head.size !== png.length) await ctx.env.STORAGE.put(key, png, { httpMetadata: { contentType: "image/png" }, sha256: sha });
    const now = nowIso();
    const row = await ctx.env.DB.prepare(
        `INSERT INTO asset_overrides (path, revision, status, sha256, r2_key, bytes, crc32, width, height, scale, base_sha256, pack_sha256, game_version, checks,
           created_at, created_by, created_by_username)
         SELECT ?1, COALESCE(MAX(revision), 0) + 1, 'proposed', ?2, ?3, ?4, ?5, ?6, ?7, ?15, ?8, ?9, ?10, ?11, ?12, ?13, ?14 FROM asset_overrides WHERE path = ?1
         RETURNING id, revision`,
    )
        .bind(path, sha, key, png.length, crc32(png), header!.width, header!.height, original!.sha256, pack!.row.sha256, pack!.gameVersion, JSON.stringify(checks), now, auth.player.id, auth.player.username, scale)
        .first<{ id: number; revision: number }>();
    if (!row) throw new ApiError(500, "INTERNAL_ERROR", "La révision n'a pas pu être enregistrée.");
    const revision = { id: row.id, path, revision: row.revision, status: "proposed" as const, sha256: sha, bytes: png.length, width: header!.width, height: header!.height, scale: scale! };
    await audit(ctx, auth.player.id, "admin_asset_uploaded", {
        ...actorDetails(auth),
        asset: journalAsset(revision, await liveRevision(ctx.env.DB, path)),
    });
    return json(ctx, { revision, checks }, { status: 201 });
}

// ------------------------------------------------------------------ site: reading

/** GET /site/assets/revisions?path=… — the history of a path: the original first, then each revision. */
export async function revisions(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    return json(ctx, await history(ctx, queryPath(ctx), auth.player.id));
}

/** GET /site/assets/revision/file?id=…[&download=1] — the PNG of one revision (any status: the site shows them all). */
export async function revisionFile(ctx: Ctx, _auth: SiteAuth): Promise<Response> {
    const raw = ctx.url.searchParams.get("id") ?? "";
    if (!/^[1-9]\d{0,15}$/.test(raw)) throw revisionNotFound();
    const r = await ctx.env.DB.prepare("SELECT id, path, revision, sha256, r2_key, bytes FROM asset_overrides WHERE id = ?1")
        .bind(Number(raw))
        .first<{ id: number; path: string; revision: number; sha256: string; r2_key: string; bytes: number }>();
    if (!r) throw revisionNotFound();
    const base = r.path.slice(r.path.lastIndexOf("/") + 1).replace(/\.png$/i, "");
    const download = ctx.url.searchParams.get("download") === "1";
    return servePng(ctx, r, "private, max-age=31536000, immutable", dispositionOf(download ? "attachment" : "inline", `${base}-r${r.revision}.png`));
}

async function servePng(ctx: Ctx, r: { sha256: string; r2_key: string; bytes: number }, cache: string, disposition: string): Promise<Response> {
    const etag = `"${r.sha256}"`;
    const common = { etag, "cache-control": cache, "content-disposition": disposition };
    if (ctx.request.headers.get("if-none-match") === etag) return new Response(null, { status: 304, headers: byteHeaders(ctx, common) });
    const headers = byteHeaders(ctx, { ...common, "content-type": "image/png", "content-length": String(r.bytes) });
    if (ctx.request.method === "HEAD") return new Response(null, { headers });
    const obj = await ctx.env.STORAGE.get(r.r2_key).catch(() => null);
    if (!obj) {
        log("error", "asset_override_missing", { key: r.r2_key });
        throw new ApiError(503, "OVERRIDE_UNAVAILABLE", "Ce fichier est introuvable sur le serveur.", undefined, { "retry-after": "60" });
    }
    return new Response(obj.body, { headers });
}

/**
 * GET /site/assets/changes — « Modifiés »: every path with at least one revision besides the original (whatever its
 * state: published, proposed, tried, rejected or retired), with its published revision, its proposals waiting and its
 * trials, most recent first.
 */
export async function changes(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    // 2.150: `since` (an ISO instant): only the proposals imported at or after it, and only the paths that have one
    // (a scheduled task reads what is new since its last run).
    const sinceRaw = ctx.url.searchParams.get("since");
    let since: string | null = null;
    if (sinceRaw !== null) {
        const t = Date.parse(sinceRaw);
        if (sinceRaw.length > 40 || !/^\d{4}-\d{2}-\d{2}T/.test(sinceRaw) || Number.isNaN(t))
            throw Errors.validation([{ field: "since", message: "instant ISO 8601 attendu (ex. 2026-12-13T07:00:00Z)" }]);
        since = new Date(t).toISOString();
    }
    const db = ctx.env.DB;
    const [rows, trials, pack, gen, counts] = await Promise.all([
        db.prepare(`${REVISION_SQL} WHERE r.status IN ('published', 'proposed') OR r.id IN (SELECT revision_id FROM asset_override_trials)`).all<RevisionRow>(),
        db.prepare(TRIAL_SQL).all<TrialRow>(),
        loadCurrentPack(ctx.env),
        generation(db),
        // Every path with at least one revision (« Modifiés »: two versions or more, the original counted), whatever
        // their state: a texture whose revisions were all rejected or retired is listed too.
        db
            .prepare("SELECT path, COUNT(*) AS n, MAX(MAX(created_at), MAX(COALESCE(decided_at, '')), MAX(COALESCE(published_at, ''))) AS last FROM asset_overrides GROUP BY path")
            .all<{ path: string; n: number; last: string }>(),
    ]);
    const byId = new Map(rows.results.map((r) => [r.id, r]));
    const paths = new Map<string, { published: RevisionRow | null; proposals: RevisionRow[]; trials: TrialRow[]; updated: string; revisions: number }>();
    const entry = (path: string) => {
        let e = paths.get(path);
        if (!e) paths.set(path, (e = { published: null, proposals: [], trials: [], updated: "", revisions: 0 }));
        return e;
    };
    for (const c of counts.results) {
        const e = entry(c.path);
        e.revisions = c.n;
        if (c.last > e.updated) e.updated = c.last;
    }
    for (const r of rows.results) {
        if (r.status === "published") entry(r.path).published = r;
        else if (r.status === "proposed") entry(r.path).proposals.push(r);
        else continue;
        const e = entry(r.path);
        for (const t of [r.created_at, r.published_at ?? ""]) if (t > e.updated) e.updated = t;
    }
    for (const t of trials.results) {
        if (!byId.has(t.revision_id)) continue;
        const e = entry(t.path);
        e.trials.push(t);
        if (t.created_at > e.updated) e.updated = t.created_at;
    }
    const out = [...paths].map(([path, e]) => {
        const asset = pack?.byPath.get(path) ?? null;
        return {
            path,
            in_pack: !!asset,
            locked: asset?.locked ?? "",
            published: e.published
                ? {
                      id: e.published.id,
                      revision: e.published.revision,
                      sha256: e.published.sha256,
                      scale: e.published.scale,
                      published_at: e.published.published_at,
                      by: person(e.published.published_by, e.published.published_name),
                      base_matches: asset ? !asset.sha256 || e.published.base_sha256 === asset.sha256 : null,
                  }
                : null,
            proposals: e.proposals.map((r) => ({ id: r.id, revision: r.revision, scale: r.scale, created_at: r.created_at, by: person(r.created_by, r.created_name) })),
            trials: e.trials.map((t) => ({
                id: t.revision_id,
                revision: byId.get(t.revision_id)!.revision,
                scale: byId.get(t.revision_id)!.scale,
                player: { id: t.player_id, username: t.username },
                since: t.created_at,
                mine: t.player_id === auth.player.id,
            })),
            // 2.151: the number of revisions besides the original (1 or more: « N versions » = revisions + 1).
            revisions: e.revisions,
            updated_at: e.updated,
        };
    });
    out.sort((a, b) => (a.updated_at < b.updated_at ? 1 : a.updated_at > b.updated_at ? -1 : a.path < b.path ? -1 : 1));
    if (since !== null) {
        const fresh = out
            .map((c) => ({ ...c, proposals: c.proposals.filter((p) => p.created_at >= since!) }))
            .filter((c) => c.proposals.length > 0);
        return json(ctx, { generation: gen, since, changes: fresh });
    }
    return json(ctx, { generation: gen, changes: out });
}

// ------------------------------------------------------------------ site: decisions

/** The answer of a decision: the path's history as it is now. */
async function decided(ctx: Ctx, auth: SiteAuth, path: string): Promise<Response> {
    return json(ctx, await history(ctx, path, auth.player.id));
}

/** POST /site/assets/revision/try {id} — the revision in my own game only (one trial per administrator and per path). */
export async function tryRevision(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const id = await bodyId(ctx);
    const db = ctx.env.DB;
    const r = await revisionById(db, id);
    if (!r) throw revisionNotFound();
    if (r.status === "published") throw Errors.conflict("REVISION_LIVE", "Cette révision est déjà en ligne pour tous les joueurs.");
    if (r.status === "rejected") throw Errors.conflict("REVISION_REJECTED", "Une révision refusée n'est jamais servie au jeu.");
    await assertApplicable(ctx, r);
    const now = nowIso();
    const res = await db.batch([
        db
            .prepare(
                `INSERT INTO asset_override_trials (player_id, path, revision_id, created_at)
                 SELECT ?1, path, id, ?3 FROM asset_overrides WHERE id = ?2 AND status IN ('proposed', 'retired')
                 ON CONFLICT (player_id, path) DO UPDATE SET revision_id = excluded.revision_id, created_at = excluded.created_at`,
            )
            .bind(auth.player.id, id, now),
        bump(db, now, "EXISTS (SELECT 1 FROM asset_override_trials WHERE player_id = ?2 AND revision_id = ?3 AND created_at = ?1)", auth.player.id, id),
    ]);
    if (!res[0]!.meta.changes) throw Errors.conflict("REVISION_CHANGED", "Cette révision vient de changer : recharge la fiche.");
    await audit(ctx, auth.player.id, "admin_asset_trial", { ...actorDetails(auth), asset: journalAsset(r, await liveRevision(db, r.path)) });
    return decided(ctx, auth, r.path);
}

/** POST /site/assets/revision/end-trial {id} — my game shows again what the players see (the revision stays as it was). */
export async function endTrial(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const id = await bodyId(ctx);
    const db = ctx.env.DB;
    const r = await revisionById(db, id);
    if (!r) throw revisionNotFound();
    const now = nowIso();
    const res = await db.batch([
        bump(db, now, "EXISTS (SELECT 1 FROM asset_override_trials WHERE player_id = ?2 AND revision_id = ?3)", auth.player.id, id),
        db.prepare("DELETE FROM asset_override_trials WHERE player_id = ?1 AND revision_id = ?2").bind(auth.player.id, id),
    ]);
    if (!res[1]!.meta.changes) throw Errors.conflict("NO_TRIAL", "Tu n'essaies pas cette révision.");
    await audit(ctx, auth.player.id, "admin_asset_trial_ended", { ...actorDetails(auth), asset: journalAsset(r, await liveRevision(db, r.path)) });
    return decided(ctx, auth, r.path);
}

/**
 * POST /site/assets/revision/publish {id} — for every player: the revision published before becomes « retired »,
 * the trials of this one end (everyone sees it now). A retired revision published again is « rétablie ».
 */
export async function publish(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const id = await bodyId(ctx);
    const db = ctx.env.DB;
    const r = await revisionById(db, id);
    if (!r) throw revisionNotFound();
    if (r.status === "published") throw Errors.conflict("REVISION_LIVE", "Cette révision est déjà en ligne pour tous les joueurs.");
    if (r.status === "rejected") throw Errors.conflict("REVISION_REJECTED", "Une révision refusée n'est jamais servie au jeu.");
    await assertApplicable(ctx, r);
    const previous = await liveRevision(db, r.path);
    const now = nowIso();
    const me = auth.player;
    const isLive = "EXISTS (SELECT 1 FROM asset_overrides WHERE id = ?2 AND status = 'published' AND published_at = ?1)";
    const res = await db.batch([
        db
            .prepare(
                `UPDATE asset_overrides SET status = 'retired', decided_at = ?3, decided_by = ?4, decided_by_username = ?5
                 WHERE path = ?1 AND status = 'published' AND id <> ?2
                   AND EXISTS (SELECT 1 FROM asset_overrides WHERE id = ?2 AND status IN ('proposed', 'retired'))`,
            )
            .bind(r.path, id, now, me.id, me.username),
        db
            .prepare(
                `UPDATE asset_overrides SET status = 'published', published_at = ?2, published_by = ?3, published_by_username = ?4,
                   decided_at = NULL, decided_by = NULL, decided_by_username = NULL
                 WHERE id = ?1 AND status IN ('proposed', 'retired')`,
            )
            .bind(id, now, me.id, me.username),
        bump(db, now, isLive, id),
        db.prepare(`DELETE FROM asset_override_trials WHERE revision_id = ?2 AND ${isLive}`).bind(now, id),
    ]);
    if (!res[1]!.meta.changes) throw Errors.conflict("REVISION_CHANGED", "Cette révision vient de changer : recharge la fiche.");
    await audit(ctx, me.id, "admin_asset_published", { ...actorDetails(auth), asset: journalAsset(r, previous) });
    return decided(ctx, auth, r.path);
}

/** POST /site/assets/revision/reject {id} — a proposal (tried or not) refused: never served to the game; its trials end. */
export async function reject(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const id = await bodyId(ctx);
    const db = ctx.env.DB;
    const r = await revisionById(db, id);
    if (!r) throw revisionNotFound();
    if (r.status !== "proposed") throw Errors.conflict("REVISION_NOT_PENDING", "Seule une proposition en attente peut être refusée.");
    const now = nowIso();
    const me = auth.player;
    const res = await db.batch([
        db
            .prepare("UPDATE asset_overrides SET status = 'rejected', decided_at = ?2, decided_by = ?3, decided_by_username = ?4 WHERE id = ?1 AND status = 'proposed'")
            .bind(id, now, me.id, me.username),
        bump(
            db,
            now,
            "EXISTS (SELECT 1 FROM asset_override_trials WHERE revision_id = ?2) AND EXISTS (SELECT 1 FROM asset_overrides WHERE id = ?2 AND status = 'rejected' AND decided_at = ?1)",
            id,
        ),
        db.prepare("DELETE FROM asset_override_trials WHERE revision_id = ?1 AND EXISTS (SELECT 1 FROM asset_overrides WHERE id = ?1 AND status = 'rejected')").bind(id),
    ]);
    if (!res[0]!.meta.changes) throw Errors.conflict("REVISION_CHANGED", "Cette révision vient de changer : recharge la fiche.");
    await audit(ctx, me.id, "admin_asset_rejected", { ...actorDetails(auth), asset: journalAsset(r, await liveRevision(db, r.path)) });
    return decided(ctx, auth, r.path);
}

/**
 * POST /site/assets/restore-original {path} — no replacement any more for anyone: the published revision becomes
 * « retired » (it stays in the history, it may be published again) and every trial of the path ends.
 */
export async function restoreOriginal(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const v = new Validator(await readJsonObject(ctx, 2048), ["path"]);
    const path = v.str("path", { min: 1, max: PATH_MAX })!;
    v.done();
    const db = ctx.env.DB;
    const known = await db.prepare("SELECT COUNT(*) AS n FROM asset_overrides WHERE path = ?1").bind(path).first<number>("n");
    if (!known) throw Errors.notFound("ASSET_NOT_FOUND", "Cet asset n'a jamais été remplacé.");
    const previous = await liveRevision(db, path);
    const now = nowIso();
    const me = auth.player;
    const res = await db.batch([
        bump(
            db,
            now,
            "EXISTS (SELECT 1 FROM asset_overrides WHERE path = ?2 AND status = 'published') OR EXISTS (SELECT 1 FROM asset_override_trials WHERE path = ?2)",
            path,
        ),
        db
            .prepare("UPDATE asset_overrides SET status = 'retired', decided_at = ?2, decided_by = ?3, decided_by_username = ?4 WHERE path = ?1 AND status = 'published'")
            .bind(path, now, me.id, me.username),
        db.prepare("DELETE FROM asset_override_trials WHERE path = ?1").bind(path),
    ]);
    const trialsEnded = res[2]!.meta.changes;
    if (!res[1]!.meta.changes && !trialsEnded) throw Errors.conflict("ALREADY_ORIGINAL", "Cet asset montre déjà l'original dans tous les jeux.");
    const pack = await loadCurrentPack(ctx.env);
    const asset = pack?.byPath.get(path);
    await audit(ctx, me.id, "admin_asset_restored", {
        ...actorDetails(auth),
        asset: { ...journalAsset({ path, revision: 0, sha256: asset?.sha256 || null, width: asset?.width ?? null, height: asset?.height ?? null, bytes: asset?.bytes ?? null }, previous), trials_ended: trialsEnded },
    });
    return decided(ctx, auth, path);
}

// ------------------------------------------------------------------ the game

interface LiveRow {
    path: string;
    revision: number;
    sha256: string;
    bytes: number;
    width: number;
    height: number;
    scale: number;
    base_sha256: string;
    at: string | null;
    by: string | null;
}

/** Whether a game session may see its own trials: an active administrator. */
const triesOf = (viewer: AuthInfo | null) => (viewer && isActiveAdmin(viewer.player) ? viewer.player.id : null);

/**
 * 2.151: the scales a game draws, from `?scales=1,2,4`. ×1 is always in; a value that is not 1, 2 or 4 is ignored
 * (never an error: a newer game may know more). A game before 2.151 sends no `scales`: ×1 only, and its answer stays
 * exactly that of 2.149/2.150 (no `scale` field, the same ETag), so that the deployment makes no game read it again.
 * `key` names the variant in the ETag ("" without `scales`).
 */
export function scalesOf(raw: string | null): { scales: Set<number>; asked: boolean; key: string } {
    const scales = new Set<number>([1]);
    for (const part of (raw ?? "").slice(0, 64).split(",")) {
        const v = /^\s*\d{1,2}\s*$/.test(part) ? Number(part) : NaN;
        if (isScale(v)) scales.add(v);
    }
    const asked = raw !== null;
    const sorted = [...scales].sort((a, b) => a - b);
    return { scales, asked, key: asked ? `scales=${sorted.join(",")}\n` : "" };
}

/**
 * GET /assets/overrides[?scales=1,2,4] — {generation, overrides: [{path, revision, sha256, bytes, width, height, scale,
 * baseSha256, trial, publishedAt, by}]}: the published revisions; with the session of an administrator, their own
 * trials too (a trial replaces the published revision of its path). 2.151: only the revisions whose scale the game
 * draws (`scales`; ×1 alone without it): a game before 2.151 keeps the original of a path published at ×2 or ×4, and
 * the published ×1 revision of a path where its administrator tries one at ×2. ETag of the answer and of the variant
 * (If-None-Match → 304).
 */
export async function gameOverrides(ctx: Ctx, viewer: AuthInfo | null): Promise<Response> {
    const db = ctx.env.DB;
    const admin = triesOf(viewer);
    const variant = scalesOf(ctx.url.searchParams.get("scales"));
    const [published, trials, gen] = await Promise.all([
        db
            .prepare(
                `SELECT r.path, r.revision, r.sha256, r.bytes, r.width, r.height, r.scale, r.base_sha256, r.published_at AS at,
                        COALESCE(p.username, r.published_by_username) AS by
                 FROM asset_overrides r LEFT JOIN players p ON p.id = r.published_by WHERE r.status = 'published'`,
            )
            .all<LiveRow>(),
        admin
            ? db
                  .prepare(
                      `SELECT r.path, r.revision, r.sha256, r.bytes, r.width, r.height, r.scale, r.base_sha256, t.created_at AS at, pl.username AS by
                       FROM asset_override_trials t JOIN asset_overrides r ON r.id = t.revision_id JOIN players pl ON pl.id = t.player_id
                       WHERE t.player_id = ?1 AND r.status IN ('proposed', 'retired')`,
                  )
                  .bind(admin)
                  .all<LiveRow>()
            : Promise.resolve({ results: [] as LiveRow[] }),
        generation(db),
    ]);
    const byPath = new Map<string, LiveRow & { trial: boolean }>();
    const drawn = (r: LiveRow) => variant.scales.has(r.scale);
    for (const r of published.results) if (drawn(r)) byPath.set(r.path, { ...r, trial: false });
    for (const r of trials.results) if (drawn(r)) byPath.set(r.path, { ...r, trial: true });
    const overrides = [...byPath.values()]
        .sort((a, b) => (a.path < b.path ? -1 : a.path > b.path ? 1 : 0))
        .map((r) => ({
            path: r.path,
            revision: r.revision,
            sha256: r.sha256,
            bytes: r.bytes,
            width: r.width,
            height: r.height,
            // Only for a game that asked `scales` (an old game's answer stays as it was).
            ...(variant.asked ? { scale: r.scale } : {}),
            baseSha256: r.base_sha256,
            trial: r.trial,
            publishedAt: r.at,
            by: r.by,
        }));
    const data = JSON.stringify({ generation: gen, overrides });
    // The variant in the ETag: the two answers never share one, even when they hold the same revisions.
    const etag = `"ao-${(await sha256Hex(variant.key + data)).slice(0, 40)}"`;
    const headers: Record<string, string> = {
        "content-type": "application/json; charset=utf-8",
        "x-content-type-options": "nosniff",
        "referrer-policy": "no-referrer",
        // The list of an administrator holds their trials: never kept by a shared cache.
        "cache-control": "private, no-cache",
        vary: "Authorization",
        etag,
    };
    if (ctx.request.headers.get("if-none-match") === etag) {
        const { "content-type": _type, ...rest } = headers;
        return new Response(null, { status: 304, headers: rest });
    }
    return new Response(`{"ok":true,"data":${data},"request_id":${JSON.stringify(ctx.requestId)}}`, { headers });
}

/**
 * GET /assets/overrides/file?sha=<sha256> — the PNG of a published revision, or of a trial of the calling
 * administrator; anything else (rejected, retired, proposed, someone else's trial, unknown) is 404.
 */
export async function gameOverrideFile(ctx: Ctx, viewer: AuthInfo | null): Promise<Response> {
    const sha = ctx.url.searchParams.get("sha") ?? "";
    const notFound = () => Errors.notFound("OVERRIDE_NOT_FOUND", "Fichier introuvable.");
    if (!HEX64.test(sha)) throw notFound();
    const db = ctx.env.DB;
    type FileRow = { sha256: string; r2_key: string; bytes: number };
    let row = await db.prepare("SELECT sha256, r2_key, bytes FROM asset_overrides WHERE sha256 = ?1 AND status = 'published' LIMIT 1").bind(sha).first<FileRow>();
    let shared = true;
    const admin = triesOf(viewer);
    if (!row && admin) {
        row = await db
            .prepare(
                `SELECT r.sha256, r.r2_key, r.bytes FROM asset_override_trials t JOIN asset_overrides r ON r.id = t.revision_id
                 WHERE t.player_id = ?1 AND r.sha256 = ?2 AND r.status IN ('proposed', 'retired') LIMIT 1`,
            )
            .bind(admin, sha)
            .first<FileRow>();
        shared = false;
    }
    if (!row || !row.r2_key.startsWith(R2_PREFIX)) throw notFound();
    // A published file is public; a trial is the administrator's alone (never kept by a shared cache).
    return servePng(ctx, row, `${shared ? "public" : "private"}, max-age=31536000, immutable`, dispositionOf("inline", `${sha}.png`));
}

// ------------------------------------------------------------------ the folder's ZIP

/** The published revisions of these paths: their file in R2, its size and CRC-32 (a folder's ZIP holds them). */
export async function publishedFiles(db: D1Database): Promise<Map<string, { key: string; bytes: number; crc32: number }>> {
    const rows = await db.prepare("SELECT path, r2_key, bytes, crc32 FROM asset_overrides WHERE status = 'published'").all<{
        path: string;
        r2_key: string;
        bytes: number;
        crc32: number;
    }>();
    return new Map(rows.results.map((r) => [r.path, { key: r.r2_key, bytes: r.bytes, crc32: r.crc32 >>> 0 }]));
}
