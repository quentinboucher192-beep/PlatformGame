// Comments under an asset (2.150, docs/online/SITE.md « Avis »): what an administrator — or one of their API keys,
// shown « Automatique » with the key's name — thinks of an asset or of one of its revisions, with up to 4
// screenshots. A comment is an opinion and nothing else: it never publishes, refuses or changes a revision.
//
// Plain text (1 to 4000 characters; the site writes it as text, never as HTML). Replies one level deep: `parent`
// names a comment of the same path that has no parent itself. The screenshots are uploaded first, raw (POST
// …/comment-images, image/png), checked by pngCheck.ts (a real PNG the game's decoder would read, 2 MB and
// 3840 × 2160 at most, its pixels inflated completely), kept in R2 under their hash (`assetcomments/<sha256>.png`)
// and attached to the comment their uploader posts next; they are served only to a site session or a key with
// « read » (never by a public route). Journal: admin_asset_commented (kind « Textures »).

import { actorDetails } from "./apiKeys";
import { byteHeaders, dispositionOf, loadCurrentPack } from "./assetPack";
import { audit } from "./auth";
import { sha256Hex } from "./crypto";
import { ApiError, Errors, json, log, nowIso, readJsonObject, readLimited, type Ctx } from "./http";
import { checkPixels, checkPngStructure, check, type Check } from "./pngCheck";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";
import { Validator } from "./validate";

export const TEXT_MAX = 4000;
export const IMAGES_MAX = 4;
export const IMAGE_MAX_BYTES = 2 * 1024 * 1024;
export const IMAGE_MAX_WIDTH = 3840;
export const IMAGE_MAX_HEIGHT = 2160;
/** Top-level comments returned at most (with all their replies), newest first. */
const LIST_MAX = 200;
const PATH_MAX = 300;
const R2_PREFIX = "assetcomments/";
/** An uploaded screenshot not attached to a comment within this long is deleted (daily maintenance). */
const ORPHAN_MS = 24 * 3600 * 1000;

interface CommentRow {
    id: number;
    path: string;
    parent_id: number | null;
    revision_id: number | null;
    revision: number | null;
    text: string;
    author_id: string | null;
    author_name: string;
    key_id: string | null;
    key_name: string | null;
    created_at: string;
}

interface ImageRow {
    id: number;
    comment_id: number | null;
    position: number;
    sha256: string;
    r2_key: string;
    bytes: number;
    width: number;
    height: number;
    uploaded_by: string | null;
}

function queryPath(ctx: Ctx): string {
    const path = ctx.url.searchParams.get("path") ?? "";
    if (!path || path.length > PATH_MAX) throw Errors.validation([{ field: "path", message: "chemin d'asset attendu" }]);
    return path;
}

/** A path may be commented when it is in the current pack or has revisions (it left the pack since). */
async function assertKnownPath(ctx: Ctx, path: string): Promise<void> {
    const pack = await loadCurrentPack(ctx.env);
    if (pack?.byPath.has(path)) return;
    const known = await ctx.env.DB.prepare("SELECT 1 AS one FROM asset_overrides WHERE path = ?1 LIMIT 1").bind(path).first<number>("one");
    if (!known) throw Errors.notFound("ASSET_NOT_FOUND", "Cet asset n'est pas dans le paquet d'assets actuel.");
}

const COMMENT_SQL = `SELECT c.id, c.path, c.parent_id, c.revision_id, r.revision, c.text, c.author_id,
       COALESCE(p.username, c.author_username) AS author_name, c.key_id, c.key_name, c.created_at
  FROM asset_comments c LEFT JOIN players p ON p.id = c.author_id LEFT JOIN asset_overrides r ON r.id = c.revision_id`;

function imageJson(i: ImageRow) {
    return { id: i.id, width: i.width, height: i.height, bytes: i.bytes, sha256: i.sha256 };
}

function commentJson(c: CommentRow, images: ImageRow[]) {
    return {
        id: c.id,
        path: c.path,
        parent_id: c.parent_id,
        revision: c.revision_id !== null && c.revision !== null ? { id: c.revision_id, revision: c.revision } : null,
        text: c.text,
        created_at: c.created_at,
        author: c.author_id || c.author_name ? { id: c.author_id, username: c.author_name } : null,
        // Posted through an API key (a script, a scheduled task): « Automatique », « via la clé « <nom> » ».
        automatic: c.key_id !== null,
        key: c.key_id !== null ? { name: c.key_name ?? "" } : null,
        images: images.filter((i) => i.comment_id === c.id).sort((a, b) => a.position - b.position).map(imageJson),
    };
}

/** GET /site/assets/comments?path=… — the comments of a path, newest first, each with its replies (oldest first). */
export async function list(ctx: Ctx, _auth: SiteAuth): Promise<Response> {
    const path = queryPath(ctx);
    const db = ctx.env.DB;
    const [tops, count] = await Promise.all([
        db.prepare(`${COMMENT_SQL} WHERE c.path = ?1 AND c.parent_id IS NULL ORDER BY c.created_at DESC, c.id DESC LIMIT ?2`).bind(path, LIST_MAX).all<CommentRow>(),
        db.prepare("SELECT COUNT(*) AS n FROM asset_comments WHERE path = ?1 AND parent_id IS NULL").bind(path).first<number>("n"),
    ]);
    const ids = tops.results.map((c) => c.id);
    const replies = ids.length
        ? (await db.prepare(`${COMMENT_SQL} WHERE c.parent_id IN (SELECT value FROM json_each(?1)) ORDER BY c.created_at, c.id`).bind(JSON.stringify(ids)).all<CommentRow>())
              .results
        : [];
    const all = [...ids, ...replies.map((r) => r.id)];
    const images = all.length
        ? (await db.prepare("SELECT * FROM asset_comment_images WHERE comment_id IN (SELECT value FROM json_each(?1))").bind(JSON.stringify(all)).all<ImageRow>()).results
        : [];
    return json(ctx, {
        path,
        comments: tops.results.map((c) => ({ ...commentJson(c, images), replies: replies.filter((r) => r.parent_id === c.id).map((r) => commentJson(r, images)) })),
        total: count ?? 0,
        max_text: TEXT_MAX,
        max_images: IMAGES_MAX,
        max_image_bytes: IMAGE_MAX_BYTES,
        max_image_width: IMAGE_MAX_WIDTH,
        max_image_height: IMAGE_MAX_HEIGHT,
    });
}

/**
 * POST /site/assets/comments {path, text, parent?, revision_id?, images?} — a comment (or a reply) under an asset.
 * `images`: ids of screenshots this account uploaded and has not attached yet (4 at most). Nothing else changes: no
 * revision's status, no trial. Journal: admin_asset_commented.
 */
export async function post(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteComment, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 32 * 1024);
    const v = new Validator(body, ["path", "text", "parent", "revision_id", "images"]);
    const path = v.str("path", { min: 1, max: PATH_MAX });
    const raw = v.str("text", { min: 1, max: TEXT_MAX * 2, multiline: true });
    const parent = v.int("parent", { min: 1, max: Number.MAX_SAFE_INTEGER, optional: true });
    const revisionId = v.int("revision_id", { min: 1, max: Number.MAX_SAFE_INTEGER, optional: true });
    let imageIds: number[] = [];
    if (body.images !== undefined && body.images !== null) {
        const list = body.images;
        if (!Array.isArray(list) || list.length > IMAGES_MAX || list.some((x) => typeof x !== "number" || !Number.isSafeInteger(x) || x < 1))
            v.fail("images", `liste d'au plus ${IMAGES_MAX} identifiants de captures`);
        else if (new Set(list).size !== list.length) v.fail("images", "capture en double");
        else imageIds = list as number[];
    }
    // Plain text: line breaks kept (\r\n → \n), the ends trimmed; 1 to 4000 characters once trimmed.
    const text = raw?.replace(/\r\n?/g, "\n").trim();
    if (raw !== undefined && (!text || text.length > TEXT_MAX)) v.fail("text", `entre 1 et ${TEXT_MAX} caractères attendus`);
    v.done();
    await assertKnownPath(ctx, path!);
    const db = ctx.env.DB;
    if (parent !== undefined) {
        const p = await db.prepare("SELECT path, parent_id FROM asset_comments WHERE id = ?1").bind(parent).first<{ path: string; parent_id: number | null }>();
        if (!p || p.path !== path) throw Errors.notFound("COMMENT_NOT_FOUND", "L'avis auquel tu réponds n'existe plus.");
        if (p.parent_id !== null) throw Errors.conflict("COMMENT_REPLY_DEPTH", "On répond à un avis, pas à une réponse : réponds à l'avis d'origine.");
    }
    let revision: number | null = null;
    if (revisionId !== undefined) {
        const r = await db.prepare("SELECT path, revision FROM asset_overrides WHERE id = ?1").bind(revisionId).first<{ path: string; revision: number }>();
        if (!r || r.path !== path) throw Errors.notFound("REVISION_NOT_FOUND", "Révision introuvable pour cet asset.");
        revision = r.revision;
    }
    if (imageIds.length) {
        const found = await db
            .prepare("SELECT id FROM asset_comment_images WHERE id IN (SELECT value FROM json_each(?1)) AND uploaded_by = ?2 AND comment_id IS NULL")
            .bind(JSON.stringify(imageIds), auth.player.id)
            .all<{ id: number }>();
        if (found.results.length !== imageIds.length)
            throw Errors.conflict("COMMENT_IMAGE_UNKNOWN", "Une capture n'est plus disponible (déjà jointe, ou envoyée depuis un autre compte) : renvoie-la.");
    }
    const now = nowIso();
    const row = await db
        .prepare(
            `INSERT INTO asset_comments (path, parent_id, revision_id, text, author_id, author_username, key_id, key_name, created_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9) RETURNING id`,
        )
        .bind(path, parent ?? null, revisionId ?? null, text, auth.player.id, auth.player.username, auth.key?.id ?? null, auth.key?.name ?? null, now)
        .first<{ id: number }>();
    if (!row) throw new ApiError(500, "INTERNAL_ERROR", "L'avis n'a pas pu être enregistré.");
    if (imageIds.length) {
        const res = await db.batch(
            imageIds.map((id, i) =>
                db.prepare("UPDATE asset_comment_images SET comment_id = ?1, position = ?2 WHERE id = ?3 AND uploaded_by = ?4 AND comment_id IS NULL").bind(row.id, i, id, auth.player.id),
            ),
        );
        if (res.some((r) => !r.meta.changes)) {
            // Another comment took one of them meanwhile: this one is not kept.
            await db.batch([
                db.prepare("UPDATE asset_comment_images SET comment_id = NULL, position = 0 WHERE comment_id = ?1").bind(row.id),
                db.prepare("DELETE FROM asset_comments WHERE id = ?1").bind(row.id),
            ]);
            throw Errors.conflict("COMMENT_IMAGE_UNKNOWN", "Une capture n'est plus disponible (déjà jointe, ou envoyée depuis un autre compte) : renvoie-la.");
        }
    }
    await audit(ctx, auth.player.id, "admin_asset_commented", {
        ...actorDetails(auth),
        asset: { path, revision },
        asset_comment: { id: row.id, parent: parent ?? null, images: imageIds.length, excerpt: text!.slice(0, 140) },
    });
    const saved = await db.prepare(`${COMMENT_SQL} WHERE c.id = ?1`).bind(row.id).first<CommentRow>();
    const images = (await db.prepare("SELECT * FROM asset_comment_images WHERE comment_id = ?1").bind(row.id).all<ImageRow>()).results;
    return json(ctx, { comment: { ...commentJson(saved!, images), replies: [] } }, { status: 201 });
}

// ------------------------------------------------------------------ screenshots

/**
 * POST /site/assets/comment-images (body: the PNG, image/png) — a screenshot for a comment to come: checked (a PNG
 * the game's decoder reads, 2 MB and 3840 × 2160 at most, its pixels inflated completely), kept in R2
 * (assetcomments/<sha256>.png); answers its id. Refused: 422 COMMENT_IMAGE_REFUSED with the checks.
 */
export async function uploadImage(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteCommentImage, "player:" + auth.player.id);
    const type = (ctx.request.headers.get("content-type") ?? "").toLowerCase();
    if (!type.startsWith("image/png") && !type.startsWith("application/octet-stream"))
        throw new ApiError(415, "UNSUPPORTED_MEDIA_TYPE", "Le corps doit être l'image PNG (image/png).");
    let bytes: Uint8Array | null;
    try {
        bytes = await readLimited(ctx.request, IMAGE_MAX_BYTES);
    } catch (e) {
        if (!(e instanceof ApiError) || e.status !== 413) throw e;
        bytes = null;
    }
    const refused = (checks: Check[]) =>
        new ApiError(422, "COMMENT_IMAGE_REFUSED", "Capture refusée : il faut une image PNG de 2 Mo et 3840 × 2160 pixels au plus.", { checks });
    if (bytes === null) throw refused([check("weight", false, "captureTooBig")]);
    if (bytes.length === 0) throw refused([check("weight", false, "weightEmpty")]);
    const report = checkPngStructure(bytes);
    const checks = [...report.checks];
    const h = report.header;
    if (!h || !report.idat || checks.some((c) => !c.ok)) throw refused(checks);
    if (h.width > IMAGE_MAX_WIDTH || h.height > IMAGE_MAX_HEIGHT)
        throw refused([...checks, check("dimensions", false, "captureDimensions", h.width, h.height, IMAGE_MAX_WIDTH, IMAGE_MAX_HEIGHT)]);
    const pixels = await checkPixels(h, report.idat);
    if (!pixels.ok) throw refused([...checks, pixels]);
    const sha = await sha256Hex(bytes);
    const key = `${R2_PREFIX}${sha}.png`;
    const head = await ctx.env.STORAGE.head(key);
    if (!head || head.size !== bytes.length) await ctx.env.STORAGE.put(key, bytes, { httpMetadata: { contentType: "image/png" }, sha256: sha });
    const row = await ctx.env.DB.prepare(
        `INSERT INTO asset_comment_images (sha256, r2_key, bytes, width, height, uploaded_by, key_id, created_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8) RETURNING *`,
    )
        .bind(sha, key, bytes.length, h.width, h.height, auth.player.id, auth.key?.id ?? null, nowIso())
        .first<ImageRow>();
    if (!row) throw new ApiError(500, "INTERNAL_ERROR", "La capture n'a pas pu être enregistrée.");
    return json(ctx, { image: imageJson(row) }, { status: 201 });
}

/**
 * GET /site/assets/comment-images/file?id=… — a screenshot: one attached to a comment, or one the caller uploaded and
 * has not attached yet. Private (never kept by a shared cache).
 */
export async function imageFile(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    const raw = ctx.url.searchParams.get("id") ?? "";
    const notFound = () => Errors.notFound("COMMENT_IMAGE_NOT_FOUND", "Capture introuvable.");
    if (!/^[1-9]\d{0,15}$/.test(raw)) throw notFound();
    const i = await ctx.env.DB.prepare("SELECT * FROM asset_comment_images WHERE id = ?1").bind(Number(raw)).first<ImageRow>();
    if (!i || (i.comment_id === null && i.uploaded_by !== auth.player.id) || !i.r2_key.startsWith(R2_PREFIX)) throw notFound();
    const etag = `"${i.sha256}"`;
    const common = { etag, "cache-control": "private, max-age=31536000, immutable", "content-disposition": dispositionOf("inline", `capture-${i.id}.png`) };
    if (ctx.request.headers.get("if-none-match") === etag) return new Response(null, { status: 304, headers: byteHeaders(ctx, common) });
    const headers = byteHeaders(ctx, { ...common, "content-type": "image/png", "content-length": String(i.bytes) });
    if (ctx.request.method === "HEAD") return new Response(null, { headers });
    const obj = await ctx.env.STORAGE.get(i.r2_key).catch(() => null);
    if (!obj) {
        log("error", "comment_image_missing", { key: i.r2_key });
        throw new ApiError(503, "COMMENT_IMAGE_UNAVAILABLE", "Cette capture est introuvable sur le serveur.", undefined, { "retry-after": "60" });
    }
    return new Response(obj.body, { headers });
}

/**
 * The daily maintenance: screenshots uploaded a day ago and never attached are deleted, with their R2 file when no
 * other row holds the same bytes. Returns how many rows went.
 */
export async function pruneOrphanImages(env: Pick<Env, "DB" | "STORAGE">, now = Date.now()): Promise<number> {
    const before = new Date(now - ORPHAN_MS).toISOString();
    const rows = await env.DB.prepare("SELECT id, sha256, r2_key FROM asset_comment_images WHERE comment_id IS NULL AND created_at < ?1 LIMIT 500")
        .bind(before)
        .all<{ id: number; sha256: string; r2_key: string }>();
    if (!rows.results.length) return 0;
    await env.DB.prepare("DELETE FROM asset_comment_images WHERE id IN (SELECT value FROM json_each(?1)) AND comment_id IS NULL")
        .bind(JSON.stringify(rows.results.map((r) => r.id)))
        .run();
    for (const r of rows.results) {
        const still = await env.DB.prepare("SELECT 1 AS one FROM asset_comment_images WHERE sha256 = ?1 LIMIT 1").bind(r.sha256).first<number>("one");
        if (!still && r.r2_key.startsWith(R2_PREFIX)) await env.STORAGE.delete(r.r2_key).catch(() => {});
    }
    return rows.results.length;
}
