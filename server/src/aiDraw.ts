// Atelier Claude (site de gestion, docs/online/SITE.md « Atelier Claude »): the site's administrators have Claude
// redraw textures of the asset pack as SVG, live, from the site. The Claude key is a secret of this Worker
// (ANTHROPIC_API_KEY), never sent to a browser nor written anywhere; the system prompt, the model, the length of an
// answer and the checks of a conversation are this file's. Each call is counted (table ai_usage: tokens and estimated
// cost, never the conversation) and a daily ceiling (AI_DAILY_BUDGET_USD, 10 $ by default, a UTC day) is checked
// before every call. The browser renders the SVG as an image (never as a page), shows it, and proposes the finished
// sheet through the import (POST /site/assets/upload): every check of an import applies, nothing is published here.
//
//   GET  /site/ai/status          is a key configured, the model, the day's spending and its ceiling
//   GET  /site/ai/plan?path=…     the cells of a texture (the grid of its animations), its accepted scales
//   POST /site/ai/turn            {path, effort, messages} → text/event-stream: start, thinking, text, fallback, done | error
//   GET  /site/ai/locks           the textures being drawn, and by whom (a session of the site: one computer)
//   POST /site/ai/locks {paths}   this session holds `paths` (renewed), and releases its other textures

import { loadCurrentPack, type PackAsset } from "./assetPack";
import { animationsOf, planSheet } from "./assetTemplate";
import { ApiError, Errors, json, log, nowIso, readJsonObject, readLimited, type Ctx } from "./http";
import { allowedScales } from "./pngCheck";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";

export const AI_MODEL = "claude-opus-5-5";
const API_URL = "https://api.anthropic.com/v1/messages";
const API_VERSION = "2023-06-01";
// Server-side fallback when the model declines (refusal), and thinking blocks that no longer match the conversation
// dropped rather than refused (a conversation replayed by the browser).
const BETAS = "server-side-fallback-2026-07-01,thinking-binding-controls-2026-08-01";
/** The longest answer: an SVG of a frame and a sentence (at most 0,32 $ of output with Opus 5.5). */
const MAX_TOKENS = 16000;
export const EFFORTS = ["low", "medium", "high"] as const;
export type Effort = (typeof EFFORTS)[number];
const DEFAULT_BUDGET_USD = 10;
/** A texture stays held this long after its last renewal (an answer of Claude, or the atelier's renewal each minute). */
const LOCK_SECONDS = 180;
const LOCKS_MAX = 200;

// What a browser may send: a conversation about one frame (its pictures, the SVGs already drawn as models).
const BODY_MAX = 12 * 1024 * 1024;
const MESSAGES_MAX = 60;
const BLOCKS_MAX = 24;
const IMAGES_MAX = 16;
const IMAGE_B64_MAX = 2 * 1024 * 1024;
const TEXT_MAX = 300_000;
const SMALL_MAX = 200;
const B64_RE = /^[A-Za-z0-9+/]+={0,2}$/;

/** Dollars per million tokens (input, output, cache read, cache write): an estimate; the bill is the Console's. */
const PRICES: Record<string, [number, number, number, number]> = {
    "claude-opus-5-5": [4, 20, 0.2, 5],
    "claude-opus-5": [5, 25, 0.5, 6.25],
    "claude-opus-4-8": [5, 25, 0.5, 6.25],
    "claude-sonnet-5-5": [2, 10, 0.1, 2.5],
    "claude-sonnet-5": [2, 10, 0.2, 2.5],
};

const SYSTEM = `You redraw textures of "Cosmic Platformer", a 2D side-scrolling platformer, as SVG, one frame at a time, for the game's administrators on its management site. They see your answers live and may write to you, usually in French.

STYLE — "Cosmic Platformer HD" (keep exactly this style for every frame of a sheet):
- Clean, smooth 2D game art, crisp vector-like shapes with sharp anti-aliased edges. NOT pixel art: no square pixels, no dithering.
- Flat colour areas with 2-3 tone cel shading and soft glows; gradients only for light and glow.
- Clean dark outline (#0b0f1e or a darker shade of the local colour), the same weight on every frame of a sheet. Glowing parts have no outline on their lit side.
- Light comes from the top-left; shadows toward the bottom-right.
- Mood: alien worlds at dusk, ancient technological ruins, bioluminescent glows (cyan, violet, amber).
- Keep the original's composition, silhouette, colours and meaning: same subject, same place in the frame, same anchor (feet on the same row for characters), readable when shrunk to the original size.

SVG RULES (the file is checked and rejected otherwise):
- One <svg> element with xmlns="http://www.w3.org/2000/svg" and viewBox="0 0 W H", W x H being the frame size in ORIGINAL pixels given in the request; nothing drawn outside the viewBox.
- Only shapes, paths, gradients, filters (feGaussianBlur for glows), <g>, <use>, <defs>, <clipPath>, <mask>.
- No <image>, no <text>, no <script>, no <foreignObject>, no animation, no event attributes, no external or data: references.
- Transparent background: no full-frame background rectangle unless the original has one.

ANSWER FORMAT:
- When you draw or correct a frame: one short sentence in French saying what you drew or changed, then the complete SVG in a single \`\`\`svg code block. Never a partial SVG.
- When you are shown your render next to the original and it is good: reply exactly OK.
- When the administrator only asks a question: answer briefly in French, without SVG.`;

type Block = Record<string, unknown>;
export interface Message {
    role: "user" | "assistant";
    content: string | Block[];
}

const env = (ctx: Ctx) => ctx.env;

function budgetLimit(ctx: Ctx): number {
    const raw = env(ctx).AI_DAILY_BUDGET_USD;
    const v = raw === undefined || raw === "" ? NaN : Number(raw);
    return Number.isFinite(v) && v >= 0 ? v : DEFAULT_BUDGET_USD;
}

const today = () => new Date().toISOString().slice(0, 10);

async function spentToday(ctx: Ctx): Promise<number> {
    const row = await ctx.env.DB.prepare("SELECT COALESCE(SUM(cost_usd), 0) AS s FROM ai_usage WHERE day = ?1").bind(today()).first<{ s: number }>();
    return Math.round((row?.s ?? 0) * 10000) / 10000;
}

async function budget(ctx: Ctx) {
    return { day: today(), limit_usd: budgetLimit(ctx), spent_usd: await spentToday(ctx) };
}

/** GET /site/ai/status */
export async function status(ctx: Ctx, _auth: SiteAuth): Promise<Response> {
    return json(ctx, { configured: !!env(ctx).ANTHROPIC_API_KEY, model: AI_MODEL, efforts: EFFORTS, max_tokens: MAX_TOKENS, budget: await budget(ctx) });
}

/** The texture a conversation is about: a PNG of the current pack that may be replaced. */
async function replaceable(ctx: Ctx, path: string): Promise<PackAsset> {
    if (!path || path.length > 512) throw Errors.validation([{ field: "path", message: "chemin d'asset attendu" }]);
    const pack = await loadCurrentPack(ctx.env);
    if (!pack) throw Errors.conflict("NO_ASSET_PACK", "Aucun paquet d'assets n'est encore publié.");
    const asset = pack.byPath.get(path);
    if (!asset) throw Errors.notFound("ASSET_NOT_FOUND", "Cet asset n'est pas dans le paquet d'assets actuel.");
    if (asset.type !== "image" || !/\.png$/i.test(path)) throw Errors.conflict("ASSET_NOT_IMAGE", "Seules les images PNG peuvent être redessinées.");
    if (asset.locked)
        throw Errors.conflict("ASSET_LOCKED", "Fichier verrouillé : le jeu s'en sert comme donnée (simulation, replays ou table), il ne peut pas être remplacé.");
    if (!(asset.width > 0 && asset.height > 0)) throw Errors.conflict("ASSET_NOT_IMAGE", "Les dimensions de cette image sont inconnues.");
    return asset;
}

/**
 * GET /site/ai/plan?path=… — the frames of a texture: the grid of the animations that cut it (assetTemplate.ts
 * planSheet) and the cells their clips use; a plain image is one cell (the site lets the administrator cut it).
 */
export async function plan(ctx: Ctx, _auth: SiteAuth): Promise<Response> {
    const asset = await replaceable(ctx, ctx.url.searchParams.get("path") ?? "");
    const pack = (await loadCurrentPack(ctx.env))!;
    const sheet = planSheet(asset.path, asset.width, asset.height, await animationsOf(ctx, pack, asset.path));
    const grid = sheet.grid;
    let cells: number[] = [];
    if (grid) {
        for (let k = 0; k < sheet.used.length; k++) if (sheet.used[k]) cells.push(k);
        if (!cells.length) cells = Array.from({ length: grid.cols * grid.rows }, (_, k) => k);
    }
    return json(ctx, {
        path: asset.path,
        width: asset.width,
        height: asset.height,
        scales: allowedScales(asset.width, asset.height),
        grid: grid ? { frame_width: grid.frameWidth, frame_height: grid.frameHeight, cols: grid.cols, rows: grid.rows } : null,
        cells,
        animations: sheet.drawn.map((a) => a.path),
        configured: !!env(ctx).ANTHROPIC_API_KEY,
        model: AI_MODEL,
        budget: await budget(ctx),
    });
}

// ------------------------------------------------------------------ who is drawing what (table ai_locks)

/** Claims `paths` for this session: free ones, lapsed ones and its own (renewed); another session's stay its. */
function claimStatement(ctx: Ctx, auth: SiteAuth, paths: string[]): D1PreparedStatement {
    const now = new Date();
    return ctx.env.DB.prepare(
        `INSERT INTO ai_locks (path, session, player_id, since, expires_at)
         SELECT value, ?1, ?2, ?3, ?4 FROM json_each(?5) WHERE true
         ON CONFLICT (path) DO UPDATE SET session = excluded.session, player_id = excluded.player_id, expires_at = excluded.expires_at,
             since = CASE WHEN ai_locks.session = excluded.session THEN ai_locks.since ELSE excluded.since END,
             progress = CASE WHEN ai_locks.session = excluded.session THEN ai_locks.progress ELSE NULL END
         WHERE ai_locks.session = excluded.session OR ai_locks.expires_at <= excluded.since`,
    ).bind(auth.sessionHash, auth.player.id, now.toISOString(), new Date(now.getTime() + LOCK_SECONDS * 1000).toISOString(), JSON.stringify(paths));
}

const LOCK_LIST = `SELECT l.path, l.session, l.since, l.progress, p.username, k.name AS key_name FROM ai_locks l
    LEFT JOIN players p ON p.id = l.player_id LEFT JOIN api_keys k ON l.session = 'key:' || k.id WHERE l.expires_at > ?1 ORDER BY l.path`;
type LockRow = { path: string; session: string; since: string; progress: number | null; username: string | null; key_name: string | null };

function lockList(rows: LockRow[], auth: SiteAuth) {
    return rows.map((r) => ({
        path: r.path,
        by: r.username ?? "",
        since: r.since,
        mine: r.session === auth.sessionHash,
        key: r.session.startsWith("key:"),
        key_name: r.key_name,
        progress: r.progress,
    }));
}

/**
 * GET /site/ai/locks — {locks: [{path, by, since, mine, key, key_name, progress}]}: `mine`, held by this session; `key`,
 * by an API key (`key_name`, its name); `progress`, 0 to 100 as said by the holder, or null.
 */
export async function locks(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    const { results } = await ctx.env.DB.prepare(LOCK_LIST).bind(nowIso()).all<LockRow>();
    return json(ctx, { locks: lockList(results, auth) });
}

/**
 * POST /site/ai/locks {paths, release?, progress?} — this session holds `paths` (those of the pack; another session's
 * stay its) and lets `release` go (only those: two tabs of one session each hold their own textures); `progress`
 * {path: 0 to 100} says how far the drawing of its own textures is.
 */
export async function holdLocks(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, 256 * 1024);
    const list = (field: string, raw: unknown): string[] => {
        if (!Array.isArray(raw) || raw.length > LOCKS_MAX || !raw.every((p) => str(p, 512)))
            throw Errors.validation([{ field, message: `liste de ${LOCKS_MAX} chemins au plus attendue` }]);
        return [...new Set(raw as string[])];
    };
    const pack = await loadCurrentPack(ctx.env);
    const paths = list("paths", body.paths).filter((p) => pack?.byPath.has(p));
    const release = list("release", body.release ?? []).filter((p) => !paths.includes(p));
    const progress = body.progress ?? {};
    const pct = (v: unknown) => Number.isInteger(v) && (v as number) >= 0 && (v as number) <= 100;
    if (!isObj(progress) || Object.keys(progress).length > LOCKS_MAX || !Object.entries(progress).every(([p, v]) => p.length <= 512 && pct(v)))
        throw Errors.validation([{ field: "progress", message: `{chemin: 0 à 100} attendu, ${LOCKS_MAX} chemins au plus` }]);
    const now = nowIso();
    const db = ctx.env.DB;
    const out = await db.batch([
        db.prepare("DELETE FROM ai_locks WHERE expires_at <= ?1 OR (session = ?2 AND path IN (SELECT value FROM json_each(?3)))").bind(now, auth.sessionHash, JSON.stringify(release)),
        claimStatement(ctx, auth, paths),
        db
            .prepare("UPDATE ai_locks SET progress = (SELECT value FROM json_each(?2) WHERE key = ai_locks.path) WHERE session = ?1 AND path IN (SELECT key FROM json_each(?2))")
            .bind(auth.sessionHash, JSON.stringify(progress)),
        db.prepare(LOCK_LIST).bind(now),
    ]);
    return json(ctx, { locks: lockList(out[3]!.results as LockRow[], auth) });
}

// ------------------------------------------------------------------ the conversation sent by the browser

const isObj = (v: unknown): v is Record<string, unknown> => !!v && typeof v === "object" && !Array.isArray(v);
const str = (v: unknown, max: number): v is string => typeof v === "string" && v.length <= max;

/** A conversation rebuilt field by field: only text and PNG images from the administrator, only Claude's own blocks back. */
export function cleanMessages(raw: unknown): Message[] {
    const bad = (message: string) => Errors.validation([{ field: "messages", message }]);
    if (!Array.isArray(raw) || raw.length < 1 || raw.length > MESSAGES_MAX) throw bad(`1 à ${MESSAGES_MAX} messages attendus`);
    let images = 0;
    const out: Message[] = raw.map((m, i) => {
        if (!isObj(m)) throw bad(`message ${i} invalide`);
        const role: Message["role"] = i % 2 === 0 ? "user" : "assistant";
        if (m.role !== role) throw bad("les messages alternent, de l'administrateur d'abord");
        if (typeof m.content === "string") {
            if (role !== "user" || !m.content.trim() || m.content.length > TEXT_MAX) throw bad(`message ${i} : texte invalide`);
            return { role, content: m.content };
        }
        if (!Array.isArray(m.content) || m.content.length < 1 || m.content.length > BLOCKS_MAX) throw bad(`message ${i} : contenu invalide`);
        const content = m.content.map((b): Block => {
            if (!isObj(b)) throw bad(`message ${i} : bloc invalide`);
            if (b.type === "text" && str(b.text, TEXT_MAX)) return { type: "text", text: b.text };
            if (role === "user" && b.type === "image" && isObj(b.source)) {
                const s = b.source;
                if (s.type !== "base64" || s.media_type !== "image/png" || !str(s.data, IMAGE_B64_MAX) || !B64_RE.test(s.data)) throw bad(`message ${i} : image PNG en base64 attendue (2 Mo au plus)`);
                if (++images > IMAGES_MAX) throw bad(`${IMAGES_MAX} images au plus`);
                return { type: "image", source: { type: "base64", media_type: "image/png", data: s.data } };
            }
            if (role === "assistant" && b.type === "thinking" && str(b.thinking, TEXT_MAX) && str(b.signature, TEXT_MAX))
                return { type: "thinking", thinking: b.thinking, signature: b.signature };
            if (role === "assistant" && b.type === "redacted_thinking" && str(b.data, TEXT_MAX)) return { type: "redacted_thinking", data: b.data };
            if (role === "assistant" && b.type === "fallback" && isObj(b.from) && isObj(b.to)) {
                const side = (o: Record<string, unknown>) => Object.fromEntries(Object.entries(o).filter(([, v]) => str(v, SMALL_MAX)));
                return { type: "fallback", from: side(b.from), to: side(b.to) };
            }
            throw bad(`message ${i} : bloc « ${String(b.type).slice(0, 40)} » refusé`);
        });
        return { role, content };
    });
    if (out[out.length - 1]!.role !== "user") throw bad("le dernier message est celui de l'administrateur");
    return out;
}

interface Usage {
    input_tokens?: number;
    output_tokens?: number;
    cache_read_input_tokens?: number;
    cache_creation_input_tokens?: number;
    iterations?: (Usage & { model?: string })[];
}

const n = (v: unknown) => (typeof v === "number" && Number.isFinite(v) && v > 0 ? v : 0);

function costOf(model: string, usage: Usage): number {
    const one = (m: string, u: Usage) => {
        const [i, o, cr, cw] = PRICES[m] ?? PRICES[AI_MODEL]!;
        return (n(u.input_tokens) * i + n(u.output_tokens) * o + n(u.cache_read_input_tokens) * cr + n(u.cache_creation_input_tokens) * cw) / 1e6;
    };
    // Every attempt is billed (a declined one included), each at its own model's price.
    const parts = Array.isArray(usage.iterations) && usage.iterations.length ? usage.iterations.map((u) => one(u.model ?? model, u)) : [one(model, usage)];
    return Math.round(parts.reduce((a, b) => a + b, 0) * 1e6) / 1e6;
}

function totals(usage: Usage) {
    const list = Array.isArray(usage.iterations) && usage.iterations.length ? usage.iterations : [usage];
    const sum = (k: keyof Usage) => list.reduce((a, u) => a + n(u[k]), 0);
    return { input: sum("input_tokens"), output: sum("output_tokens"), cacheRead: sum("cache_read_input_tokens"), cacheWrite: sum("cache_creation_input_tokens") };
}

async function upstreamError(res: Response): Promise<ApiError> {
    let message = "";
    try {
        const body = (await res.json()) as { error?: { message?: string } };
        message = String(body?.error?.message ?? "").slice(0, 300);
    } catch {
        // Not JSON: said by the status alone.
    }
    if (res.status === 401 || res.status === 403)
        return new ApiError(502, "AI_KEY_REFUSED", "Clé Claude refusée : vérifie le secret ANTHROPIC_API_KEY du Worker (une clé de la Claude Console, « sk-ant-api… »).");
    if (res.status === 429) return new ApiError(429, "AI_RATE_LIMITED", "Trop de demandes à Claude pour l'instant : réessaie dans une minute.", undefined, { "retry-after": res.headers.get("retry-after") ?? "60" });
    if (res.status === 400 || res.status === 413) return new ApiError(400, "AI_REQUEST_REFUSED", `Claude a refusé la demande : ${message || "requête invalide"}`);
    return new ApiError(503, "AI_UNAVAILABLE", `Claude ne répond pas pour l'instant (${res.status}) : réessaie dans un moment.`, undefined, { "retry-after": "30" });
}

/** A turn's request (Atelier, editor): the key configured, the rate limit, the body read as a JSON object. */
export async function turnRequest(ctx: Ctx, auth: SiteAuth): Promise<{ key: string; body: Record<string, unknown> }> {
    const key = env(ctx).ANTHROPIC_API_KEY;
    if (!key)
        throw new ApiError(
            503,
            "AI_NOT_CONFIGURED",
            "Clé Claude absente : ajoute le secret ANTHROPIC_API_KEY au Worker (Cloudflare › Workers › ce serveur › Paramètres › Variables et secrets).",
        );
    await rateLimit(ctx, RULES.siteAi, "player:" + auth.player.id);
    const type = ctx.request.headers.get("content-type") ?? "";
    if (!type.toLowerCase().startsWith("application/json")) throw new ApiError(415, "UNSUPPORTED_MEDIA_TYPE", "Le corps doit être du JSON (application/json).");
    let body: unknown;
    try {
        body = JSON.parse(new TextDecoder().decode(await readLimited(ctx.request, BODY_MAX)));
    } catch (e) {
        if (e instanceof ApiError) throw e;
        throw Errors.validation([{ field: "body", message: "JSON invalide" }]);
    }
    if (!isObj(body)) throw Errors.validation([{ field: "body", message: "objet JSON attendu" }]);
    return { key, body };
}

/** The effort asked (medium by default). */
export function effortOf(raw: unknown): Effort {
    if (raw === undefined) return "medium";
    if ((EFFORTS as readonly unknown[]).includes(raw)) return raw as Effort;
    throw Errors.validation([{ field: "effort", message: "low, medium ou high" }]);
}

/**
 * POST /site/ai/turn {path, effort?, messages} — one answer of Claude, streamed (text/event-stream): the Messages
 * API's own events, as they come (the page puts the answer together and replays its blocks unchanged), then `done`
 * {stop_reason, model, usage, cost_usd, spent_usd, limit_usd} or `failed` {code, message, cost_usd, spent_usd, limit_usd}.
 */
export async function turn(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    const { key, body } = await turnRequest(ctx, auth);
    const asset = await replaceable(ctx, typeof body.path === "string" ? body.path : "");
    const effort = effortOf(body.effort);
    const messages = cleanMessages(body.messages);
    // Another computer drawing this texture keeps it; each answer renews this session's hold.
    const db = ctx.env.DB;
    const held = await db.batch([
        claimStatement(ctx, auth, [asset.path]),
        db.prepare("SELECT l.session, l.since, p.username FROM ai_locks l LEFT JOIN players p ON p.id = l.player_id WHERE l.path = ?1").bind(asset.path),
    ]);
    const holder = held[1]!.results[0] as { session: string; since: string; username: string | null } | undefined;
    if (holder && holder.session !== auth.sessionHash)
        throw new ApiError(409, "AI_TEXTURE_BUSY", "Cette texture est en cours de dessin sur un autre poste.", { by: holder.username ?? "", since: holder.since, key: holder.session.startsWith("key:") });
    return streamMessages(ctx, auth, { key, system: SYSTEM, messages, effort, label: asset.path });
}

/**
 * One answer of Claude streamed to the page (shared with the site's editor, siteEditor.ts): the daily ceiling checked
 * first, the Messages API's events passed on unread, then `done` or `failed`; the call counted in ai_usage under `label`.
 */
export async function streamMessages(
    ctx: Ctx,
    auth: SiteAuth,
    o: { key: string; system: string; messages: Message[]; effort: Effort; label: string },
): Promise<Response> {
    const { key, messages, effort } = o;
    const limit = budgetLimit(ctx);
    const spent = await spentToday(ctx);
    if (spent >= limit)
        throw new ApiError(409, "AI_BUDGET_REACHED", `Plafond du jour atteint : ${spent.toFixed(2)} $ dépensés sur ${limit.toFixed(2)} $. Il repart à minuit (UTC).`, {
            spent_usd: spent,
            limit_usd: limit,
        });

    let upstream: Response;
    try {
        upstream = await fetch(API_URL, {
            method: "POST",
            headers: { "content-type": "application/json", "x-api-key": key, "anthropic-version": API_VERSION, "anthropic-beta": BETAS },
            body: JSON.stringify({
                model: AI_MODEL,
                max_tokens: MAX_TOKENS,
                system: o.system,
                messages,
                stream: true,
                thinking: { type: "adaptive", block_binding: { prefix_mismatch_behavior: "drop_block" } },
                output_config: { effort },
                cache_control: { type: "ephemeral" },
                fallbacks: "default",
            }),
        });
    } catch {
        throw new ApiError(503, "AI_UNREACHABLE", "Claude est injoignable depuis le serveur : réessaie dans un moment.", undefined, { "retry-after": "30" });
    }
    if (!upstream.ok || !upstream.body) throw await upstreamError(upstream);

    const { readable, writable } = new TransformStream<Uint8Array, Uint8Array>();
    const writer = writable.getWriter();
    const enc = new TextEncoder();
    let open = true;
    const write = async (bytes: Uint8Array) => {
        if (!open) return;
        try {
            await writer.write(bytes);
        } catch {
            open = false; // The page was closed: the answer is still read to its end and counted.
        }
    };
    const send = (event: string, data: unknown) => write(enc.encode(`event: ${event}\ndata: ${JSON.stringify(data)}\n\n`));
    // Claude's events go to the page as they come, unread: the page puts the answer together. Reading each of them
    // here cost more than the 10 ms of CPU of a request on Cloudflare's free plan (« Worker exceeded CPU time limit »).
    const pump = (async () => {
        const reader = upstream.body!.getReader();
        const dec = new TextDecoder();
        let raw = "";
        let failed: string | null = null;
        try {
            for (;;) {
                const { done, value } = await reader.read();
                if (done) break;
                raw += dec.decode(value, { stream: true });
                await write(value);
            }
            raw += dec.decode();
        } catch {
            failed = "le flux s'est interrompu";
        }
        // Then only the few events that say the model, the cost and the end.
        let model = AI_MODEL;
        let usage: Usage = {};
        let stop: string | null = null;
        for (const [, name, data] of raw.matchAll(/^event: (message_start|message_delta|error)\r?\ndata: (.*)$/gm)) {
            let ev: Record<string, any>;
            try {
                ev = JSON.parse(data!);
            } catch {
                continue;
            }
            if (name === "message_start") {
                model = typeof ev.message?.model === "string" ? ev.message.model : model;
                usage = { ...(ev.message?.usage ?? {}) };
            } else if (name === "message_delta") {
                if (typeof ev.delta?.stop_reason === "string") stop = ev.delta.stop_reason;
                if (isObj(ev.usage)) usage = { ...usage, ...(ev.usage as Usage) };
            } else failed = String(ev.error?.message ?? ev.error?.type ?? "erreur").slice(0, 300);
        }
        const cost = costOf(model, usage);
        const t = totals(usage);
        try {
            await ctx.env.DB.prepare(
                `INSERT INTO ai_usage (day, created_at, player_id, path, model, input_tokens, output_tokens, cache_read_tokens, cache_write_tokens, cost_usd, stop_reason)
                 VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11)`,
            )
                .bind(today(), nowIso(), auth.player.id, o.label, model, t.input, t.output, t.cacheRead, t.cacheWrite, cost, failed ? "error" : stop)
                .run();
        } catch (e) {
            log("error", "ai_usage_not_recorded", { error: String(e), cost });
        }
        const spentNow = Math.round((spent + cost) * 10000) / 10000;
        if (failed) await send("failed", { code: "AI_STREAM_FAILED", message: `Claude s'est interrompu : ${failed}`, cost_usd: cost, spent_usd: spentNow, limit_usd: limit });
        else
            await send("done", {
                stop_reason: stop,
                model,
                usage: { input_tokens: t.input, output_tokens: t.output, cache_read_input_tokens: t.cacheRead, cache_creation_input_tokens: t.cacheWrite },
                cost_usd: cost,
                spent_usd: spentNow,
                limit_usd: limit,
            });
        if (open)
            try {
                await writer.close();
            } catch {
                // Already closed by the page.
            }
    })();
    ctx.exec.waitUntil(pump);
    return new Response(readable, {
        headers: {
            "content-type": "text/event-stream; charset=utf-8",
            "cache-control": "no-store",
            "x-content-type-options": "nosniff",
            "x-request-id": ctx.requestId,
        },
    });
}
