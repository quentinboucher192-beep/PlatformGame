// Atelier Claude (2.152, docs/online/SITE.md « Atelier Claude »): the textures chosen in Assets (Ctrl+clic,
// « Redessiner avec Claude ») redrawn by Claude as SVG, frame by frame, live. The server holds the key, the model and
// the system prompt (POST /ai/turn streams each answer); this page cuts the sheet into its frames (GET /ai/plan: the
// grid of its animations, else squares for a strip of icons), shows each frame to Claude enlarged with its palette and
// the first frames already drawn as models, checks each SVG it sends back, renders it as an image (never as a page),
// has Claude review its render next to the original, and lets the administrator talk to it about any frame. « Proposer
// la planche » assembles the sheet (the frames not drawn keep the original, enlarged with sharp pixels) and sends it
// through the import (POST /assets/upload): a proposal, with every check of an import; nothing is published here.
// The drawings live in this page only: they are lost when it is left before being proposed (the page warns).
// Three frames are drawn at once (the first of a sheet alone: it becomes the model of the others). A texture of the
// queue (being drawn or waiting) is held by this session of the site (GET/POST /ai/locks): another computer sees it, and cannot draw it.
// Each drawing is also kept in this browser (localStorage) as it comes: a crash, a closed tab or a reboot loses
// nothing; the drawings come back when the texture is opened again, and Assets offers to resume (savedWork).

import { loadImage } from "./anim.js";
import { ApiError, api, errorText, fileUrl, uploadPng } from "./api.js";
import { fill, h, load, save } from "./dom.js";
import { checkText } from "./fiche.js";
import { N_, num, t, when } from "./i18n.js";

const TURN_URL = "/api/v1/site/ai/turn";
const SVGNS = "http://www.w3.org/2000/svg";
/** The frame shown to Claude: enlarged with sharp pixels up to about this side, on this background. */
const LOOK = 384;
const DARK = "#282c3c";
const B64_MAX = 1_900_000;
const SVG_MAX = 200_000;
/** The first frames drawn of a sheet, given as models to the next ones (in characters, at most). */
const REFS_MAX = 40_000;
const PARALLEL = 3;
/** The textures held are renewed this often (the server lets a hold lapse after 3 minutes). */
const HOLD_MS = 60_000;
const HOLD_PROGRESS_MS = 30_000;
const EFFORTS = [
    ["low", N_("Rapide")],
    ["medium", N_("Normal")],
    ["high", N_("Soigné")],
];
const ALLOWED = new Set(
    "svg g defs path rect circle ellipse line polyline polygon linearGradient radialGradient stop filter feGaussianBlur feOffset feMerge feMergeNode feColorMatrix feBlend feComposite feFlood feMorphology clipPath mask use title desc symbol".split(
        " ",
    ),
);
const STATE = { wait: N_("À dessiner"), work: N_("En cours…"), done: N_("Dessinée"), error: N_("Non dessinée"), keep: N_("Original gardé"), empty: N_("Vide") };
// Claude's instructions written by this page (the system prompt is the server's): English, as the server's.
const REVIEW = (w, h) =>
    `Above: left, the ORIGINAL frame (enlarged); right, YOUR SVG rendered at the final size (${w} x ${h} px), on a dark grey background (${DARK}, not part of the texture) so transparency shows. Compare them: same subject, composition and anchor, colours from the palette, clean outline, readable, nothing cut at the edges. If it is good, reply exactly OK. Otherwise say in one short French sentence what you fix, then give the corrected complete SVG in a single \`\`\`svg code block.`;

let A = null;

// ------------------------------------------------------------------ small helpers

const usd = (v) => t("{0} $", num(v, v > 0 && v < 0.1 ? 3 : 2));

function canvas(w, h) {
    const c = document.createElement("canvas");
    c.width = Math.max(1, Math.round(w));
    c.height = Math.max(1, Math.round(h));
    return c;
}

/** The part (sx, sy, sw, sh) of `src`, enlarged k times with sharp pixels, on `bg` (transparent when null). */
function enlarged(src, sx, sy, sw, sh, k, bg = null) {
    const c = canvas(sw * k, sh * k);
    const g = c.getContext("2d");
    if (bg) {
        g.fillStyle = bg;
        g.fillRect(0, 0, c.width, c.height);
    }
    g.imageSmoothingEnabled = false;
    g.drawImage(src, sx, sy, sw, sh, 0, 0, sw * k, sh * k);
    return c;
}

const b64 = (c) => c.toDataURL("image/png").slice("data:image/png;base64,".length);

/** A PNG block for Claude: the canvas halved until its base64 fits. */
function imageBlock(c) {
    let data = b64(c);
    while (data.length > B64_MAX && c.width > 64) {
        const half = canvas(c.width / 2, c.height / 2);
        half.getContext("2d").drawImage(c, 0, 0, half.width, half.height);
        c = half;
        data = b64(c);
    }
    return { type: "image", source: { type: "base64", media_type: "image/png", data } };
}

function extractSvg(text) {
    const m = /```(?:svg|xml)?\s*(<svg[\s\S]*?<\/svg>)\s*```/.exec(text) ?? /(<svg[\s\S]*?<\/svg>)/.exec(text);
    return m ? m[1].trim() : null;
}

/** Why an SVG of Claude's is refused (the frame is fw × fh original pixels), or null. */
function checkSvg(svg, fw, fh) {
    if (svg.length > SVG_MAX) return t("SVG trop long");
    const doc = new DOMParser().parseFromString(svg, "image/svg+xml");
    if (doc.getElementsByTagName("parsererror").length) return t("SVG mal formé");
    const root = doc.documentElement;
    if (root.localName !== "svg" || root.namespaceURI !== SVGNS) return t("la racine n'est pas un élément <svg> de l'espace SVG");
    const vb = (root.getAttribute("viewBox") ?? "").trim().split(/[\s,]+/).map(Number);
    if (vb.length !== 4 || vb[0] !== 0 || vb[1] !== 0 || vb[2] !== fw || vb[3] !== fh) return t("viewBox différent de « 0 0 {0} {1} »", fw, fh);
    for (const el of doc.getElementsByTagName("*")) {
        if (el.namespaceURI !== SVGNS || !ALLOWED.has(el.localName)) return t("élément <{0}> interdit", el.localName);
        for (const a of el.attributes) {
            const name = a.name.toLowerCase();
            if (name.startsWith("on")) return t("attribut {0} interdit", a.name);
            if ((name === "href" || name === "xlink:href") && !a.value.trim().startsWith("#")) return t("référence externe interdite");
            if (/url\(\s*['"]?(?!#)/i.test(a.value) || /(?:javascript|data):/i.test(a.value)) return t("référence externe interdite");
        }
    }
    return null;
}

/** The SVG drawn on a canvas of w × h pixels (an image: nothing of it runs). */
async function rasterize(svg, w, hgt) {
    const doc = new DOMParser().parseFromString(svg, "image/svg+xml");
    const root = doc.documentElement;
    root.setAttribute("width", String(w));
    root.setAttribute("height", String(hgt));
    const url = URL.createObjectURL(new Blob([new XMLSerializer().serializeToString(root)], { type: "image/svg+xml" }));
    try {
        const img = await loadImage(url);
        const c = canvas(w, hgt);
        c.getContext("2d").drawImage(img, 0, 0, w, hgt);
        return c;
    } finally {
        URL.revokeObjectURL(url);
    }
}

/** The colours of the original (most used first), grouped by close shades: a line for Claude. */
function paletteOf(img) {
    const c = canvas(img.naturalWidth, img.naturalHeight);
    const g = c.getContext("2d");
    g.drawImage(img, 0, 0);
    const d = g.getImageData(0, 0, c.width, c.height).data;
    const groups = new Map();
    for (let i = 0; i < d.length; i += 4) {
        if (d[i + 3] < 128) continue;
        const key = ((d[i] >> 4) << 8) | ((d[i + 1] >> 4) << 4) | (d[i + 2] >> 4);
        const s = groups.get(key) ?? [0, 0, 0, 0];
        s[0] += d[i];
        s[1] += d[i + 1];
        s[2] += d[i + 2];
        s[3]++;
        groups.set(key, s);
    }
    const hex = (v) => Math.round(v).toString(16).padStart(2, "0");
    return [...groups.values()]
        .sort((a, b) => b[3] - a[3])
        .slice(0, 16)
        .map((s) => `#${hex(s[0] / s[3])}${hex(s[1] / s[3])}${hex(s[2] / s[3])}`)
        .join(" ");
}

// ------------------------------------------------------------------ the work kept in this browser

const WORK = "cosmic-site:atelier";
const AUTO = "cosmic-site:atelier-auto";

/** The work kept here: {v, at, running (a run was going), stopped, queue [{path, name}], current, items {path: …}}. */
export function savedWork() {
    const w = load(WORK);
    return w && w.v === 1 && w.items && typeof w.items === "object" && Array.isArray(w.queue) ? w : null;
}

/** The textures of `w` with drawings not proposed yet: [{path, name, drawn}]. */
export function pendingOf(w) {
    return Object.entries(w?.items ?? {})
        .filter(([, x]) => x && x.proposed === null && x.svgs && Object.keys(x.svgs).length)
        .map(([path, x]) => ({ path, name: String(x.name ?? path), drawn: Object.keys(x.svgs).length }));
}

export function forgetWork() {
    try {
        localStorage.removeItem(WORK);
    } catch {
        // Nothing kept.
    }
}

export const autoResume = () => load(AUTO) === true;
export const setAutoResume = (on) => save(AUTO, !!on);

/** Keeps the drawings of the page (merged with the textures kept before and not opened now). */
function keepWork() {
    if (!A) return;
    const items = { ...(savedWork()?.items ?? {}) };
    for (const it of A.items) {
        if (!it.plan) continue; // Not read yet: what was kept of it stays.
        const svgs = {};
        for (const c of it.cells) if (c.svg && c.png) svgs[c.k] = c.svg;
        const keep = it.cells.filter((c) => c.state === "keep").map((c) => c.k);
        if (!Object.keys(svgs).length && !keep.length) delete items[it.path];
        else items[it.path] = { name: it.name, fw: it.fw, fh: it.fh, scale: it.scale, effort: it.effort, review: it.review, notes: it.notes, proposed: it.proposed, svgs, keep };
    }
    const work = {
        v: 1,
        at: new Date().toISOString(),
        running: !!(A.running && A.inRun && !A.abort?.signal.aborted),
        stopped: A.stopped ?? null,
        queue: A.items.map((it) => ({ path: it.path, name: it.name })),
        current: item()?.path ?? null,
        items,
    };
    try {
        if (!work.running && !pendingOf(work).length) localStorage.removeItem(WORK);
        else localStorage.setItem(WORK, JSON.stringify(work));
    } catch {
        say(t("Ce navigateur n'a plus de place pour garder les dessins : propose la planche pour ne pas les perdre."), true);
    }
}

/** The drawings of `item` kept here, back in their frames (its conversation is not kept: Claude starts from the drawing). */
async function restore(item) {
    const s = A.saved?.items?.[item.path];
    if (!s) return;
    if (EFFORTS.some(([v]) => v === s.effort)) item.effort = s.effort;
    item.review = s.review !== false;
    item.notes = typeof s.notes === "string" ? s.notes : "";
    if (item.plan.scales.includes(s.scale)) item.scale = s.scale;
    const { width: w, height: hh } = item.plan;
    if (!item.plan.grid && (s.fw !== item.fw || s.fh !== item.fh) && Number.isInteger(s.fw) && Number.isInteger(s.fh) && s.fw > 0 && s.fh > 0 && !(w % s.fw) && !(hh % s.fh))
        cut(item, s.fw, s.fh, null);
    item.proposed = Number.isInteger(s.proposed) ? s.proposed : null;
    for (const cell of item.cells) {
        const svg = s.svgs?.[cell.k];
        if (cell.state === "empty") continue;
        if (typeof svg === "string" && !checkSvg(svg, item.fw, item.fh))
            try {
                cell.png = await rasterize(svg, item.fw * item.scale, item.fh * item.scale);
                cell.svg = svg;
                cell.view = cell.png.toDataURL("image/png");
                cell.state = "done";
                cell.messages = [
                    { role: "user", content: firstPrompt(item, cell) },
                    { role: "assistant", content: [{ type: "text", text: "```svg\n" + svg + "\n```" }] },
                ];
                cell.log = [{ who: "auto", text: t("Dessin retrouvé sur ce poste. La discussion d'avant n'est pas gardée : un message repart de ce dessin."), view: cell.view }];
            } catch {
                // Not drawable any more: to draw again.
            }
        if (s.keep?.includes(cell.k)) cell.state = "keep";
    }
}

// ------------------------------------------------------------------ the textures and their frames

function newItem(asset) {
    return { path: asset.path, name: asset.name, ready: null, error: null, plan: null, img: null, cells: [], scale: 1, effort: "medium", review: true, notes: "", proposed: null, cost: 0 };
}

/** Reads the plan and the original of `item` (once). */
function prepare(item) {
    item.ready ??= (async () => {
        try {
            const [plan, img] = await Promise.all([api("GET", `/ai/plan?path=${encodeURIComponent(item.path)}`), loadImage(fileUrl(item.path))]);
            item.plan = plan;
            item.img = img;
            item.scale = [4, 2, 1].find((k) => plan.scales.includes(k)) ?? 1;
            item.palette = paletteOf(img);
            if (plan.grid) cut(item, plan.grid.frame_width, plan.grid.frame_height, plan.cells);
            else {
                const { width: w, height: hh } = plan;
                // A strip of icons: squares of its height (or of its width when it stands); else the whole image.
                const side = w > hh && w % hh === 0 ? hh : hh > w && hh % w === 0 ? w : 0;
                cut(item, side || w, side || hh, null);
            }
            await restore(item);
        } catch (e) {
            item.error = e;
        }
    })();
    return item.ready;
}

/** Cuts `item` into frames of fw × fh (`used`: the cells to draw, all when null). */
function cut(item, fw, fh, used) {
    const cols = Math.floor(item.plan.width / fw);
    const rows = Math.floor(item.plan.height / fh);
    item.fw = fw;
    item.fh = fh;
    item.cols = cols;
    item.rows = rows;
    const g = canvas(item.plan.width, item.plan.height).getContext("2d", { willReadFrequently: true });
    g.drawImage(item.img, 0, 0);
    const wanted = used ? new Set(used) : null;
    item.cells = [];
    for (let k = 0; k < cols * rows; k++) {
        if (wanted && !wanted.has(k)) continue;
        const col = k % cols;
        const row = Math.floor(k / cols);
        const px = g.getImageData(col * fw, row * fh, fw, fh).data;
        let empty = true;
        for (let i = 3; i < px.length; i += 4)
            if (px[i]) {
                empty = false;
                break;
            }
        item.cells.push({ k, col, row, state: empty ? "empty" : "wait", svg: null, png: null, view: null, messages: [], log: [], cost: 0, el: null });
    }
}

const drawable = (item) => item.cells.filter((c) => c.state === "wait" || c.state === "error");
const drawn = (item) => item.cells.filter((c) => c.png && c.state === "done");

// ------------------------------------------------------------------ talking to Claude

/** The first message about a frame: its picture, the palette, the models, the administrator's notes. */
function firstPrompt(item, cell, extra) {
    const { fw, fh, cols, rows } = item;
    const S = item.scale;
    const k = Math.max(1, Math.floor(LOOK / Math.max(fw, fh)));
    const where = cols * rows > 1 ? `frame ${cell.k} of ${cols * rows} (${cols} x ${rows} grid, column ${cell.col}, row ${cell.row})` : "a single frame";
    const content = [
        {
            type: "text",
            text: `Texture ${item.path}, ${where}. Frame size: ${fw} x ${fh} original pixels; it will be rendered at ${fw * S} x ${fh * S}. Use viewBox="0 0 ${fw} ${fh}".\nThe original frame, enlarged with sharp pixels on a dark grey background (${DARK}, not part of the texture):`,
        },
        imageBlock(enlarged(item.img, cell.col * fw, cell.row * fh, fw, fh, k, DARK)),
        { type: "text", text: `Colours of the whole original image (most used first): ${item.palette}` },
    ];
    const refs = [];
    let size = 0;
    for (const c of item.cells)
        if (c !== cell && c.svg && c.state === "done" && refs.length < 2 && size + c.svg.length <= REFS_MAX) {
            refs.push(c.svg);
            size += c.svg.length;
        }
    if (refs.length)
        content.push({
            type: "text",
            text: "Frames already drawn for this sheet (match their outline weight, lighting and style exactly):\n" + refs.map((s) => "```svg\n" + s + "\n```").join("\n\n"),
        });
    if (item.notes.trim()) content.push({ type: "text", text: `The administrator's instructions for the whole sheet: ${item.notes.trim()}` });
    if (extra) content.push({ type: "text", text: `The administrator's request for this frame: ${extra}` });
    content.push({ type: "text", text: "Draw this frame as SVG." });
    return content;
}

/** Waits `ms`, or less when « Arrêter » is pressed. */
function pause(ms) {
    return new Promise((resolve, reject) => {
        const signal = A.abort.signal;
        const stop = () => {
            clearTimeout(id);
            reject(new DOMException("", "AbortError"));
        };
        const id = setTimeout(() => {
            signal.removeEventListener("abort", stop);
            resolve();
        }, ms);
        signal.addEventListener("abort", stop, { once: true });
    });
}

/** Refusals that pass (the network, the server or Claude busy, a cut answer): asked again after these waits (seconds). */
const RETRY_WAITS = [10, 20, 40, 60, 60];
const PASSING = new Set(["NETWORK", "RATE_LIMITED", "AI_RATE_LIMITED", "AI_UNAVAILABLE", "AI_UNREACHABLE", "AI_STREAM_FAILED"]);
const passing = (e) => e instanceof ApiError && (PASSING.has(e.code) || (/^HTTP_/.test(e.code) && (e.status === 0 || e.status >= 500)));

/** One answer of Claude about `cell`, asked again (with a notification) after a refusal that passes. */
async function ask(item, cell) {
    for (let attempt = 0; ; attempt++) {
        try {
            return await askOnce(item, cell);
        } catch (e) {
            if (!passing(e) || attempt >= RETRY_WAITS.length) throw e;
            const wait = Math.min(120, Number(e.retryAfter) > 0 ? Number(e.retryAfter) : RETRY_WAITS[attempt]);
            const text = t("{0} Nouvel essai automatique dans {1} s ({2}/{3}).", aiErrorText(e), wait, attempt + 1, RETRY_WAITS.length);
            note(cell, text, "bad");
            notify(t("Atelier Claude : refusé, je relance"), text, "atelier-retry");
            await pause(wait * 1000);
        }
    }
}

/** One answer of Claude about `cell`, read as it comes (the chat shows it live). */
/**
 * The blocks to replay on the next turn, unchanged: after a fallback in the middle of an answer, the thinking before
 * the last `fallback` block is left out (the block itself stays where it was: the API checks the thinking around it).
 */
function echoable(blocks) {
    const list = blocks.filter((b) => b && ["text", "thinking", "redacted_thinking", "fallback"].includes(b.type));
    const last = list.findLastIndex((b) => b.type === "fallback");
    return list.filter((b, i) => !(i < last && (b.type === "thinking" || b.type === "redacted_thinking")));
}

async function askOnce(item, cell) {
    A.touched.add(item.path); // Held by the server from this answer on.
    let res;
    try {
        res = await fetch(TURN_URL, {
            method: "POST",
            headers: { accept: "text/event-stream", "content-type": "application/json", "x-cosmic-site": "1" },
            body: JSON.stringify({ path: item.path, effort: item.effort, messages: cell.messages }),
            credentials: "same-origin",
            cache: "no-store",
            signal: A.abort.signal,
        });
    } catch (e) {
        if (e?.name === "AbortError") throw e;
        throw new ApiError(0, "NETWORK", "");
    }
    if (!res.ok || !res.body) {
        let err = {};
        try {
            err = (await res.json()).error ?? {};
        } catch {
            // Not JSON: said by the status.
        }
        const e = new ApiError(res.status, err.code || `HTTP_${res.status}`, err.message || "", err.details);
        e.retryAfter = res.headers.get("retry-after");
        throw e;
    }
    const live = { text: "", phase: "start", model: "" };
    cell.live = live;
    liveOf(cell);
    const blocks = []; // The answer, put together from the Messages API's own events (the server passes them on).
    const reader = res.body.pipeThrough(new TextDecoderStream()).getReader();
    let buf = "";
    try {
        for (;;) {
            const { done, value } = await reader.read().catch((e) => {
                throw e?.name === "AbortError" ? e : new ApiError(0, "NETWORK", "");
            });
            if (done) break;
            buf += value;
            let cutAt;
            while ((cutAt = buf.indexOf("\n\n")) >= 0) {
                const chunk = buf.slice(0, cutAt);
                buf = buf.slice(cutAt + 2);
                const name = /^event: (.*)$/m.exec(chunk)?.[1];
                const raw = /^data: (.*)$/m.exec(chunk)?.[1];
                if (!name || raw === undefined) continue;
                let data;
                try {
                    data = JSON.parse(raw);
                } catch {
                    continue;
                }
                if (name === "content_block_start" && data.content_block && typeof data.index === "number") {
                    const b = { ...data.content_block };
                    blocks[data.index] = b;
                    if (b.type === "thinking") live.phase = "thinking";
                    else if (b.type === "fallback") live.model = String(b.to?.model ?? "");
                } else if (name === "content_block_delta" && blocks[data.index] && data.delta) {
                    const b = blocks[data.index];
                    const d = data.delta;
                    if (d.type === "text_delta") {
                        b.text = (b.text ?? "") + d.text;
                        live.phase = "writing";
                        live.text += d.text;
                    } else if (d.type === "thinking_delta") b.thinking = (b.thinking ?? "") + d.thinking;
                    else if (d.type === "signature_delta") b.signature = (b.signature ?? "") + d.signature;
                    else continue;
                } else if (name === "done" || name === "failed") {
                    A.budget = { spent_usd: data.spent_usd, limit_usd: data.limit_usd };
                    const cost = Number(data.cost_usd) || 0;
                    cell.cost += cost;
                    item.cost += cost;
                    A.cost += cost;
                    showBudget();
                    if (name === "failed") throw new ApiError(0, data.code || "AI_STREAM_FAILED", data.message || "");
                    const content = echoable(blocks);
                    cell.messages.push({ role: "assistant", content });
                    const text = content
                        .filter((b) => b.type === "text")
                        .map((b) => b.text)
                        .join("");
                    return { text, stop: data.stop_reason, cost, fallback: live.model };
                } else continue;
                liveOf(cell);
            }
        }
    } finally {
        cell.live = null;
        liveOf(cell);
    }
    throw new ApiError(0, "AI_STREAM_FAILED", "");
}

/** The chat follows `cell` only when it shows it (several frames are drawn at once). */
const chatOf = (cell) => A.chat?.cell === cell && showChat();
const liveOf = (cell) => A.chat?.cell === cell && showLive();

function log(cell, entry) {
    cell.log.push(entry);
    chatOf(cell);
}

const note = (cell, text, cls = "note") => log(cell, { who: cls, text });

/**
 * Claude's turns on `cell` until a frame is drawn (and reviewed when `review`): an SVG refused is sent back once with
 * the reason; « OK » after the review keeps the frame. The conversation must end with the administrator's message.
 */
async function turns(item, cell, review) {
    let fixes = 0;
    let reviewed = !review;
    cell.state = "work";
    showCell(cell);
    for (let round = 0; round < 4; round++) {
        const r = await ask(item, cell);
        const svg = extractSvg(r.text);
        log(cell, { who: "claude", text: r.text, svg: !!svg, cost: r.cost, fallback: r.fallback });
        if (r.stop === "refusal") {
            note(cell, t("Claude a refusé de dessiner cette case."), "bad");
            break;
        }
        if (!svg) {
            if (/^\s*ok\b/i.test(r.text) && cell.png) break;
            if (round > 0 && cell.png) break; // An answer to a question: the drawing stays.
            if (cell.messages.length > 2 || fixes) break;
        }
        const why = svg ? checkSvg(svg, item.fw, item.fh) : t("pas de SVG dans la réponse");
        let png = null;
        let failed = why;
        if (!why)
            try {
                png = await rasterize(svg, item.fw * item.scale, item.fh * item.scale);
            } catch {
                failed = t("le navigateur ne sait pas dessiner ce SVG");
            }
        if (failed) {
            note(cell, t("SVG refusé : {0}.", failed), "bad");
            if (fixes++ >= 1) break;
            cell.messages.push({ role: "user", content: `Refused: ${failed}. Reply with the corrected complete SVG only, in a single \`\`\`svg code block.` });
            note(cell, t("Je redemande un SVG corrigé."), "auto");
            continue;
        }
        cell.svg = svg;
        cell.png = png;
        cell.view = png.toDataURL("image/png");
        cell.log.at(-1).view = cell.view;
        cell.state = "done";
        item.proposed = null; // A new drawing: not proposed yet.
        A.drawnNow++;
        keepWork();
        if (Date.now() - (A.lastHold ?? 0) > HOLD_PROGRESS_MS) hold(); // the % of the ✎, without spending the write limit
        showCell(cell);
        chatOf(cell);
        if (reviewed) break;
        reviewed = true;
        const fw = item.fw * item.scale;
        const fh = item.fh * item.scale;
        const k = Math.max(1, Math.floor(LOOK / Math.max(fw, fh)));
        const side = canvas(fw * 2 * k + 16, fh * k);
        const g = side.getContext("2d");
        g.fillStyle = DARK;
        g.fillRect(0, 0, side.width, side.height);
        g.imageSmoothingEnabled = false;
        g.drawImage(item.img, cell.col * item.fw, cell.row * item.fh, item.fw, item.fh, 0, 0, fw * k, fh * k);
        g.drawImage(png, fw * k + 16, 0, fw * k, fh * k);
        cell.messages.push({ role: "user", content: [imageBlock(side), { type: "text", text: REVIEW(fw, fh) }] });
        log(cell, { who: "auto", text: t("Relecture : Claude compare son dessin à l'original."), view: side.toDataURL("image/png") });
    }
    if (cell.state === "work") cell.state = cell.png ? "done" : "error";
    showCell(cell);
}

/** Draws `cell` from the start (a new conversation). */
async function drawCell(item, cell, extra = "") {
    cell.messages = [{ role: "user", content: firstPrompt(item, cell, extra) }];
    cell.log = [
        {
            who: "me",
            text: extra ? t("Dessine la case {0} : {1}", cell.k + 1, extra) : t("Dessine la case {0}.", cell.k + 1),
            view: enlarged(item.img, cell.col * item.fw, cell.row * item.fh, item.fw, item.fh, Math.max(1, Math.floor(96 / Math.max(item.fw, item.fh)))).toDataURL("image/png"),
        },
    ];
    cell.svg = null;
    cell.png = null;
    cell.view = null;
    follow(item, cell);
    await turns(item, cell, item.review);
}

/** A message of the administrator about `cell`: a new conversation when it has none, else the next turn. */
async function talk(item, cell, text) {
    if (!cell.messages.length || cell.messages.at(-1).role !== "assistant") return drawCell(item, cell, text);
    cell.messages.push({ role: "user", content: text });
    follow(item, cell);
    log(cell, { who: "me", text });
    await turns(item, cell, false);
}

/** Errors that stop everything (the key, the budget, the session, the network); the others fail one frame. */
const fatal = (e) => !(e instanceof ApiError) || !["AI_REQUEST_REFUSED", "AI_STREAM_FAILED", "VALIDATION_ERROR"].includes(e.code);

/** Runs `job` on `cell`: "ok" (drawn or failed alone), "skip" (the texture is drawn on another computer), "stop". */
async function guarded(item, cell, job) {
    try {
        await job();
        return "ok";
    } catch (e) {
        if (cell.state === "work") cell.state = cell.png ? "done" : "error";
        showCell(cell);
        if (e?.name === "AbortError") {
            note(cell, t("Arrêté."), "bad");
            return "stop";
        }
        note(cell, e instanceof ApiError ? aiErrorText(e) : t("Erreur inattendue du site."), "bad");
        if (e instanceof ApiError && e.sessionLost) {
            A.env.failed(e);
            return "stop";
        }
        if (e instanceof ApiError && e.code === "AI_TEXTURE_BUSY") {
            item.busy = { by: byOf(e.details ?? {}), since: e.details?.since ?? "" };
            showQueue();
            if (item === A.items[A.current]) showItem();
            return "skip";
        }
        if (fatal(e)) {
            A.stopCode = e instanceof ApiError ? e.code : "PAGE";
            A.stopped = aiErrorText(e);
            say(A.stopped, true);
            return "stop";
        }
        return "ok";
    }
}

function aiErrorText(e) {
    if (!(e instanceof ApiError)) return errorText(e);
    switch (e.code) {
        case "AI_NOT_CONFIGURED":
            return t("La clé Claude n'est pas installée sur le serveur.");
        case "AI_BUDGET_REACHED":
            return t("Plafond du jour atteint : {0} dépensés sur {1}. Il repart à minuit (UTC).", usd(e.details?.spent_usd ?? 0), usd(e.details?.limit_usd ?? 0));
        case "AI_KEY_REFUSED":
            return t("Clé Claude refusée par Anthropic : vérifie le secret ANTHROPIC_API_KEY du serveur.");
        case "AI_RATE_LIMITED":
            return t("Trop de demandes à Claude pour l'instant : réessaie dans une minute.");
        case "AI_REQUEST_REFUSED":
            return t("Claude a refusé la demande (conversation trop longue ou image refusée) : redessine la case.");
        case "AI_UNAVAILABLE":
        case "AI_UNREACHABLE":
            return t("Claude ne répond pas pour l'instant : réessaie dans un moment.");
        case "AI_STREAM_FAILED":
            return t("Claude s'est interrompu au milieu de sa réponse.");
        case "AI_TEXTURE_BUSY":
            return busyText(e.details ?? {});
        default:
            return errorText(e);
    }
}

/** Who holds a texture: an account, or an API key of that account (a drawing made outside the site). */
const byOf = (l) => (l.key ? t("{0} (clé API)", l.by || "?") : l.by || "?");

const busyText = ({ by, since }) =>
    t("Texture en cours de dessin sur un autre poste ({0}, depuis {1}) : attends qu'il ait fini, ou choisis une autre texture.", by || "?", since ? when(since) : "…");

// ------------------------------------------------------------------ two computers

/** The textures this page holds: a frame being drawn, or drawn and not proposed yet. */
// Every texture of the queue not yet proposed is held, waiting ones too: another computer, or a key, never redraws one
// this computer is to draw. shortcut: the first 200 only (the server's LOCKS_MAX), raise it with the server if queues grow.
const held = () => A.items.filter((it) => !it.error && (it.proposed === null || it.cells?.some((c) => c.state === "work"))).map((it) => it.path).slice(0, 200);

/** The textures another computer draws: marked, and not drawn here. */
function setLocks(list) {
    const other = new Map(list.filter((l) => !l.mine).map((l) => [l.path, l]));
    let current = false;
    let changed = false;
    for (const it of A.items) {
        const l = other.get(it.path);
        if ((l?.since ?? null) === (it.busy?.since ?? null)) continue;
        it.busy = l ? { by: byOf(l), since: l.since } : null;
        changed = true;
        current ||= it === item();
    }
    if (!changed) return;
    showQueue();
    if (current && (item().plan || item().error)) showItem();
}

/** Renews this page's holds (and drops the others of this session), then marks the textures held elsewhere. */
/** How far a texture is (0 to 100), shown next to its ✎ in Assets. */
function percentOf(item) {
    const todo = item.cells?.filter((c) => c.state !== "empty") ?? [];
    return todo.length ? Math.round((100 * todo.filter((c) => c.state === "done" || c.state === "keep").length) / todo.length) : 0;
}

async function hold() {
    if (!A) return;
    const box = A.box;
    const paths = held();
    const release = [...A.touched].filter((p) => !paths.includes(p));
    const progress = Object.fromEntries(A.items.filter((it) => paths.includes(it.path)).map((it) => [it.path, percentOf(it)]));
    A.touched = new Set(paths);
    A.lastHold = Date.now();
    try {
        const r = await api("POST", "/ai/locks", { paths, release, progress });
        if (A?.box === box) setLocks(r.locks);
    } catch (e) {
        if (e instanceof ApiError && e.sessionLost && A?.box === box) A.env.failed(e);
        // Otherwise the next one, in a minute, tries again.
    }
}

/** Windows (the browser's) notifications: asked for once, in the click that starts drawing. */
function askNotifications() {
    try {
        if ("Notification" in window && Notification.permission === "default") Notification.requestPermission();
    } catch {
        // No notifications in this browser: the page says everything anyway.
    }
}

function notify(title, body, tag) {
    try {
        if ("Notification" in window && Notification.permission === "granted") new Notification(title, { body, tag, lang: document.documentElement.lang });
    } catch {
        // Not shown: the page says it.
    }
}

/** Runs `job` alone (Claude's answers of one run at a time), then shows the page again (and notifies the end of a run). */
async function exclusive(job, notifyEnd = false) {
    if (A.running) return;
    if (notifyEnd) askNotifications();
    A.running = true;
    A.inRun = notifyEnd;
    A.abort = new AbortController();
    A.drawnNow = 0;
    A.stopped = null;
    A.stopCode = null;
    showActions();
    showBanner();
    keepWork();
    try {
        await job();
    } finally {
        // A is null once the atelier is left (closeAtelier) in the middle of the job.
        if (A) A.running = false;
        if (A?.box.isConnected) {
            keepWork();
            // A run stopped after a refusal that is not the same as the last one: said once, not every relaunch.
            const said = A.stopped && A.stopCode === A.lastStopCode;
            if (A.stopped) A.lastStopCode = A.stopCode;
            if (notifyEnd && !A.abort.signal.aborted && !said)
                notify(
                    A.stopped ? t("Atelier Claude arrêté") : t("Atelier Claude : dessins terminés"),
                    A.stopped ??
                        (A.drawnNow ? t("{0} {0|case dessinée|cases dessinées} : vérifie, puis « Proposer la planche ».", A.drawnNow) : t("Aucune case n'a été dessinée.")),
                    "atelier-end",
                );
            hold();
            showActions();
            showQueue();
            showChat();
            if (notifyEnd) showBanner();
        }
    }
}

// ------------------------------------------------------------------ a run stopped: resume

/** Seconds before an automatic resume after `code` (0: it will not pass by itself). */
const resumeWait = (code) => (["AI_NOT_CONFIGURED", "AI_KEY_REFUSED"].includes(code) ? 0 : code === "AI_BUDGET_REACHED" ? 900 : 60);

/** The band at the top after a run stopped: « Reprendre où ça en était », and the automatic resume (a countdown). */
function showBanner() {
    if (!A?.banner) return;
    clearInterval(A.countdown);
    if (A.running || !A.stopped) return fill(A.banner);
    const auto = autoResume();
    const wait = resumeWait(A.stopCode);
    const line = h("span", { class: "small", role: "status" });
    fill(
        A.banner,
        h(
            "div",
            { class: "card warn-card resume-bar", role: "alert" },
            h("p", {}, t("Le dessin s'est arrêté : {0}", A.stopped)),
            h(
                "div",
                { class: "resume-actions" },
                h("button", { type: "button", class: "button primary", disabled: !A.configured, onclick: () => runAll() }, t("Reprendre où ça en était")),
                h(
                    "label",
                    { class: "setting-check" },
                    h("input", {
                        type: "checkbox",
                        checked: auto,
                        onchange: (ev) => {
                            setAutoResume(ev.currentTarget.checked);
                            showBanner();
                        },
                    }),
                    " ",
                    t("Relancer automatiquement"),
                ),
                line,
            ),
        ),
    );
    if (!auto) return;
    if (!wait) {
        line.textContent = t("Pas de reprise automatique : cette erreur ne passera pas toute seule.");
        return;
    }
    let left = wait;
    const tick = () => {
        if (!A?.banner?.isConnected) return clearInterval(A?.countdown);
        if (left <= 0) {
            clearInterval(A.countdown);
            runAll();
            return;
        }
        line.textContent = t("Reprise automatique dans {0} s.", left--);
    };
    A.countdown = setInterval(tick, 1000);
    tick();
}

/** « Dessiner » : the frames left of the texture shown, then (when chosen) of the next ones. */
function runAll() {
    return exclusive(async () => {
        say(t("Claude dessine… Tu peux suivre chaque case dans la discussion."));
        for (let i = A.current; i < A.items.length; i++) {
            const item = A.items[i];
            if (i !== A.current) {
                if (!A.chain) break;
                await prepare(item);
                if (item.error || item.busy || !drawable(item).length) continue;
                await select(i);
            }
            if (item.busy) continue;
            if ((await drawAll(item)) === "stop") return;
        }
        say(t("Terminé : vérifie les cases, parle à Claude d'une case si besoin, puis « Proposer la planche »."));
    }, true);
}

/** The frames left of `item`, PARALLEL at once; the first alone while none is drawn (it is the model of the others). */
async function drawAll(item) {
    const list = drawable(item);
    let next = 0;
    let end = null;
    const going = () => !end && A.box.isConnected && !A.abort.signal.aborted;
    const worker = async () => {
        while (going() && next < list.length) {
            const cell = list[next++];
            const r = await guarded(item, cell, () => drawCell(item, cell));
            if (r !== "ok") end = r;
        }
    };
    if (!drawn(item).length && list.length) {
        const first = list[next++];
        const r = await guarded(item, first, () => drawCell(item, first));
        if (r !== "ok") end = r;
    }
    await Promise.all(Array.from({ length: PARALLEL }, worker));
    return end ?? (going() ? "ok" : "stop");
}

function runOne(item, cell, job) {
    return exclusive(async () => {
        say("");
        await guarded(item, cell, job);
    });
}

// ------------------------------------------------------------------ the sheet

/** The sheet at the chosen scale: the original enlarged with sharp pixels, each drawn frame in its place. */
function assemble(item) {
    const S = item.scale;
    const c = enlarged(item.img, 0, 0, item.plan.width, item.plan.height, S);
    const g = c.getContext("2d");
    for (const cell of drawn(item)) {
        const x = cell.col * item.fw * S;
        const y = cell.row * item.fh * S;
        g.clearRect(x, y, item.fw * S, item.fh * S);
        g.drawImage(cell.png, x, y);
    }
    return c;
}

const blobOf = (c) => new Promise((resolve) => c.toBlob(resolve, "image/png"));

async function propose(item) {
    if (A.running) return;
    A.running = true;
    showActions();
    say(t("Envoi de la planche…"));
    try {
        const blob = await blobOf(assemble(item));
        if (!blob) throw new Error("png");
        const r = await uploadPng(item.path, blob);
        item.proposed = r.revision.revision;
        keepWork();
        say(t("Planche proposée : révision {0} de {1}. Ouvre sa fiche pour l'essayer dans ton jeu, puis la publier.", r.revision.revision, item.name));
        A.env.changed();
    } catch (e) {
        if (e instanceof ApiError && e.sessionLost) A.env.failed(e);
        else if (e instanceof ApiError && e.code === "ASSET_CHECKS_FAILED" && Array.isArray(e.details?.checks))
            say(`${errorText(e)} ${e.details.checks.filter((c) => !c.ok).map(checkText).join(" ")}`, true);
        else say(e instanceof ApiError ? errorText(e) : t("Erreur inattendue du site."), true);
    } finally {
        A.running = false;
        showActions();
        showQueue();
        hold();
    }
}

async function downloadPng(item) {
    const blob = await blobOf(assemble(item));
    if (!blob) return;
    const href = URL.createObjectURL(blob);
    const a = h("a", { href, download: item.name.replace(/\.png$/i, "") + (item.scale > 1 ? `_x${item.scale}` : "") + ".png" });
    document.body.append(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(href), 60000);
}

/** Another scale: the frames already drawn are rendered again from their SVG. */
async function rescale(item, k) {
    if (A.running || item.scale === k) return;
    item.scale = k;
    A.running = true;
    showActions();
    try {
        for (const cell of item.cells)
            if (cell.svg) {
                cell.png = await rasterize(cell.svg, item.fw * k, item.fh * k);
                cell.view = cell.png.toDataURL("image/png");
                showCell(cell);
            }
    } finally {
        A.running = false;
        keepWork();
        showItem();
    }
}

// ------------------------------------------------------------------ the page

function say(text, bad = false) {
    if (!A?.status) return;
    A.status.textContent = text;
    A.status.classList.toggle("error", bad);
}

function showBudget() {
    if (!A.budgetLine) return;
    const b = A.budget;
    fill(
        A.budgetLine,
        b ? t("Aujourd'hui : {0} sur {1} autorisés", usd(b.spent_usd ?? 0), usd(b.limit_usd ?? 0)) : "",
        A.cost > 0 ? " · " + t("cette page : {0}", usd(A.cost)) : "",
        " · ",
        h("span", { class: "dim" }, t("estimation ; la facture réelle est dans la Claude Console")),
    );
}

function progressOf(item) {
    if (item.error) return t("indisponible");
    if (item.busy) return "✎ " + t("sur un autre poste ({0})", item.busy.by || "?"); // ✎ outside the text: the game's fonts lack it (the catalogue is checked)
    if (!item.plan) return "…";
    const todo = item.cells.filter((c) => c.state !== "empty");
    const done = todo.filter((c) => c.state === "done" || c.state === "keep");
    return item.proposed !== null ? t("proposée (révision {0})", item.proposed) : `${done.length}/${todo.length}`;
}

function showQueue() {
    if (!A.queue) return;
    fill(
        A.queue,
        A.items.map((item, i) =>
            h(
                "button",
                { type: "button", class: "queue-item" + (i === A.current ? " current" : ""), "aria-pressed": i === A.current ? "true" : "false", disabled: A.running && i !== A.current, onclick: () => select(i) },
                h("span", { class: "queue-name", translate: "no" }, item.name),
                h("span", { class: "dim small" }, progressOf(item)),
            ),
        ),
    );
}

async function select(i) {
    A.current = i;
    A.chat = null;
    showQueue();
    fill(A.main, h("p", { class: "dim" }, t("Lecture de la texture…")));
    fill(A.chatBox);
    await prepare(A.items[i]);
    if (A.current === i) showItem();
}

function item() {
    return A.items[A.current];
}

function showItem() {
    const it = item();
    showQueue();
    if (it.error) {
        fill(A.main, h("p", { class: "error", role: "alert" }, it.error instanceof ApiError ? aiErrorText(it.error) : t("L'image originale n'a pas pu être lue.")));
        fill(A.chatBox);
        showActions();
        return;
    }
    const plan = it.plan;
    const locked = it.cells.some((c) => c.svg || c.state === "work");
    const chip = (k) =>
        h(
            "button",
            { type: "button", class: "chip", "aria-pressed": it.scale === k ? "true" : "false", disabled: A.running, onclick: () => rescale(it, k) },
            k === 1 ? t("×1 (taille d'origine)") : t("×{0} ({1} × {2})", k, plan.width * k, plan.height * k),
        );
    const effort = h(
        "select",
        { id: "atelier-effort", onchange: (ev) => ((it.effort = ev.currentTarget.value), keepWork()) },
        EFFORTS.map(([v, label]) => h("option", { value: v, selected: it.effort === v }, t(label))),
    );
    const fw = h("input", { type: "number", min: 1, max: plan.width, value: it.fw, disabled: locked, class: "num", "aria-label": t("Largeur d'une case") });
    const fh = h("input", { type: "number", min: 1, max: plan.height, value: it.fh, disabled: locked, class: "num", "aria-label": t("Hauteur d'une case") });
    const cutNote = h("span", { class: "small", role: "status" });
    const notes = h("textarea", { id: "atelier-notes", rows: 2, maxlength: 2000, placeholder: t("Ex. : plus de lueur cyan, contour plus fin…") });
    notes.value = it.notes;
    notes.addEventListener("input", () => (it.notes = notes.value));
    notes.addEventListener("change", keepWork);
    const settings = h(
        "div",
        { class: "atelier-settings card" },
        h("h2", { translate: "no", class: "atelier-path" }, it.path),
        h(
            "p",
            { class: "dim small" },
            plan.grid
                ? t("{0} × {1} pixels · grille des animations : cases de {2} × {3}, {4} à dessiner.", plan.width, plan.height, it.fw, it.fh, it.cells.filter((c) => c.state !== "empty").length)
                : t("{0} × {1} pixels · {2} {2|case|cases} de {3} × {4} à dessiner.", plan.width, plan.height, it.cells.filter((c) => c.state !== "empty").length, it.fw, it.fh),
        ),
        h("div", { class: "setting-row" }, h("span", { class: "setting-label" }, t("Taille du dessin")), h("div", { class: "chips", role: "group", "aria-label": t("Taille du dessin") }, plan.scales.map(chip))),
        h("div", { class: "setting-row" }, h("label", { class: "setting-label", for: "atelier-effort" }, t("Soin de Claude")), effort),
        plan.grid
            ? null
            : h(
                  "div",
                  { class: "setting-row" },
                  h("span", { class: "setting-label" }, t("Découpage en cases")),
                  fw,
                  h("span", { "aria-hidden": "true" }, "×"),
                  fh,
                  h(
                      "button",
                      {
                          type: "button",
                          class: "button small",
                          disabled: locked,
                          onclick: () => {
                              const w = Number(fw.value);
                              const hh = Number(fh.value);
                              if (!Number.isInteger(w) || !Number.isInteger(hh) || w < 1 || hh < 1 || plan.width % w || plan.height % hh) {
                                  cutNote.textContent = t("La case doit diviser l'image ({0} × {1}).", plan.width, plan.height);
                                  cutNote.className = "small error";
                                  return;
                              }
                              cut(it, w, hh, null);
                              showItem();
                          },
                      },
                      t("Découper"),
                  ),
                  cutNote,
              ),
        h(
            "label",
            { class: "setting-check" },
            h("input", { type: "checkbox", checked: it.review, onchange: (ev) => ((it.review = ev.currentTarget.checked), keepWork()) }),
            " ",
            t("Relecture : Claude compare chaque dessin à l'original et le corrige (un appel de plus par case)"),
        ),
        h("label", { class: "setting-label block", for: "atelier-notes" }, t("Consignes pour toute la planche (facultatif)")),
        notes,
    );
    A.cellList = h(
        "ul",
        { class: "cells", "aria-label": t("Cases de la planche") },
        it.cells.map((cell) => h("li", {}, (cell.el = cellCard(it, cell)))),
    );
    A.actions = h("div", { class: "atelier-actions" });
    const busy = it.busy ? h("div", { class: "card warn-card", role: "status" }, h("p", {}, busyText(it.busy))) : null;
    fill(A.main, busy, settings, A.actions, A.cellList);
    showActions();
    if (!A.chat || A.chat.item !== it) {
        const first = it.cells.find((c) => c.state !== "empty");
        A.chat = first ? { item: it, cell: first } : null;
    }
    showChat();
}

function cellCard(it, cell) {
    const k = Math.max(1, Math.floor(64 / Math.max(it.fw, it.fh)));
    const orig = enlarged(it.img, cell.col * it.fw, cell.row * it.fh, it.fw, it.fh, k);
    orig.className = "cell-pic checker pixelated";
    orig.setAttribute("aria-hidden", "true");
    const pic = cell.view ? h("img", { class: "cell-pic checker", src: cell.view, alt: "" }) : h("span", { class: "cell-pic cell-none", "aria-hidden": "true" }, cell.state === "work" ? "…" : "");
    const chosen = A.chat?.cell === cell;
    return h(
        "button",
        {
            type: "button",
            class: `cell state-${cell.state}` + (chosen ? " chosen" : ""),
            "aria-pressed": chosen ? "true" : "false",
            disabled: cell.state === "empty",
            onclick: () => {
                A.chat = { item: it, cell };
                for (const c of it.cells) if (c.el) c.el.replaceWith((c.el = cellCard(it, c)));
                showChat();
                A.chatInput?.focus();
            },
        },
        h("span", { class: "cell-pics" }, orig, pic),
        h("span", { class: "cell-label" }, t("Case {0}", cell.k + 1)),
        h("span", { class: "cell-state small" }, t(STATE[cell.state])),
    );
}

function showCell(cell) {
    if (!cell.el?.isConnected) return;
    const it = item();
    if (!it.cells.includes(cell)) return;
    cell.el.replaceWith((cell.el = cellCard(it, cell)));
    showActions();
    showQueue();
}

function showActions() {
    if (!A.actions?.isConnected) return;
    const it = item();
    const left = drawable(it).length;
    const ready = drawn(it).length;
    fill(
        A.actions,
        A.running && A.abort && !A.abort.signal.aborted
            ? h("button", { type: "button", class: "button", onclick: () => A.abort.abort() }, t("Arrêter"))
            : h(
                  "button",
                  { type: "button", class: "button primary", disabled: A.running || !A.configured || !left || !!it.busy, onclick: runAll },
                  left > 1 ? t("Dessiner les {0} cases", left) : left === 1 ? t("Dessiner la case restante") : t("Toutes les cases sont dessinées"),
              ),
        A.items.length > 1
            ? h(
                  "label",
                  { class: "setting-check" },
                  h("input", { type: "checkbox", checked: A.chain, onchange: (ev) => (A.chain = ev.currentTarget.checked) }),
                  " ",
                  t("Enchaîner avec les textures suivantes"),
              )
            : null,
        h(
            "button",
            { type: "button", class: "button", disabled: A.running || !ready, onclick: () => propose(it) },
            ready ? t("Proposer la planche ({0} {0|case|cases} {0|dessinée|dessinées})", ready) : t("Proposer la planche"),
        ),
        h("button", { type: "button", class: "button ghost", disabled: !ready, onclick: () => downloadPng(it) }, t("Télécharger le PNG")),
        it.proposed !== null ? h("button", { type: "button", class: "button ghost", onclick: () => A.env.openFiche(it.path) }, t("Ouvrir la fiche")) : null,
    );
}

/** The chat shows `cell`, unless it shows a frame still being drawn (several at once: it stays on that one). */
function follow(it, cell) {
    const shown = A.chat?.cell;
    if (item() !== it || shown === cell) return chatOf(cell);
    if (shown && shown.state === "work" && it.cells.includes(shown)) return;
    A.chat = { item: it, cell };
    if (shown) showCell(shown);
    showCell(cell);
    showChat();
}

/** The SVG of an answer is not shown as code: its size, and the drawing itself under it. */
function answerText(text) {
    const at = text.search(/```(?:svg|xml)?\s*<svg|<svg/);
    if (at < 0) return [text.trim(), 0];
    const end = text.indexOf("</svg>", at);
    const rest = end >= 0 ? text.slice(text.indexOf("```", end) >= 0 ? text.indexOf("```", end) + 3 : end + 6) : "";
    return [(text.slice(0, at) + rest).trim(), (end >= 0 ? end + 6 : text.length) - at];
}

function bubble(entry) {
    const who = { me: t("Toi"), auto: t("L'atelier"), claude: "Claude", note: t("L'atelier"), bad: t("L'atelier") }[entry.who];
    let body = [];
    if (entry.who === "claude") {
        const [words, svgLength] = answerText(entry.text);
        body = [
            words ? h("p", { class: "msg-text" }, words) : null,
            svgLength ? h("p", { class: "dim small" }, t("Dessin SVG : {0} caractères", svgLength)) : null,
        ];
    } else body = [h("p", { class: "msg-text" }, entry.text)];
    return h(
        "li",
        { class: `msg msg-${entry.who}` },
        h(
            "p",
            { class: "msg-who small" },
            h("span", {}, who),
            entry.cost ? h("span", { class: "dim" }, " · " + usd(entry.cost)) : null,
            entry.fallback ? h("span", { class: "dim" }, " · " + t("répondu par {0}", entry.fallback)) : null,
        ),
        body,
        entry.view ? h("img", { class: "msg-pic checker", src: entry.view, alt: entry.who === "claude" ? t("Le dessin de Claude") : t("Image envoyée à Claude") }) : null,
    );
}

function showChat() {
    if (!A.chatBox?.isConnected) return;
    const chat = A.chat;
    if (!chat || chat.item !== item()) {
        fill(A.chatBox, h("h2", {}, t("Discussion")), h("p", { class: "dim small" }, t("Choisis une case pour parler à Claude de son dessin.")));
        A.chatInput = null;
        return;
    }
    const { item: it, cell } = chat;
    const typing = A.chatInput && document.activeElement === A.chatInput;
    A.chatLog = h("ol", { class: "chat-log", "aria-live": "polite" }, cell.log.map(bubble));
    A.liveBox = h("div", { class: "chat-live" });
    const input = h("textarea", { id: "atelier-say", rows: 3, maxlength: 4000, placeholder: t("Ex. : rends le cristal plus lumineux") });
    if (A.draft?.cell === cell) input.value = A.draft.text;
    input.addEventListener("input", () => (A.draft = { cell, text: input.value }));
    const send = () => {
        const text = input.value.trim();
        if (!text || A.running || !A.configured) return;
        A.draft = null;
        runOne(it, cell, () => talk(it, cell, text));
    };
    input.addEventListener("keydown", (ev) => {
        if (ev.key === "Enter" && !ev.shiftKey && !ev.isComposing) {
            ev.preventDefault();
            send();
        }
    });
    A.chatInput = input;
    fill(
        A.chatBox,
        h("h2", {}, t("Discussion · case {0}", cell.k + 1)),
        h(
            "div",
            { class: "chat-tools" },
            h(
                "button",
                { type: "button", class: "button small", disabled: A.running || !A.configured || cell.state === "empty", onclick: () => runOne(it, cell, () => drawCell(it, cell)) },
                cell.svg ? t("Redessiner cette case") : t("Dessiner cette case"),
            ),
            h(
                "button",
                {
                    type: "button",
                    class: "button small ghost",
                    disabled: A.running,
                    onclick: () => {
                        cell.state = cell.state === "keep" ? (cell.png ? "done" : "wait") : "keep";
                        keepWork();
                        showCell(cell);
                        showChat();
                    },
                },
                cell.state === "keep" ? t("Utiliser le dessin de Claude") : t("Garder l'original pour cette case"),
            ),
            cell.cost ? h("span", { class: "dim small" }, t("coût de cette case : {0}", usd(cell.cost))) : null,
        ),
        cell.log.length ? A.chatLog : h("p", { class: "dim small" }, t("Pas encore de discussion : « Dessiner cette case », ou écris à Claude ce que tu veux.")),
        A.liveBox,
        h("label", { class: "sr-only", for: "atelier-say" }, t("Message à Claude")),
        input,
        h(
            "div",
            { class: "chat-send" },
            h("span", { class: "dim small" }, t("Entrée : envoyer · Maj+Entrée : nouvelle ligne")),
            h("button", { type: "button", class: "button primary small", disabled: A.running || !A.configured, onclick: send }, t("Envoyer")),
        ),
    );
    showLive();
    A.chatLog.scrollTop = A.chatLog.scrollHeight;
    if (typing) input.focus();
}

function showLive() {
    if (!A.liveBox?.isConnected) return;
    const live = A.chat?.cell?.live;
    if (!live) {
        fill(A.liveBox);
        return;
    }
    const [words, svgLength] = answerText(live.text);
    fill(
        A.liveBox,
        h(
            "p",
            { class: "msg-who small" },
            "Claude",
            " · ",
            h("span", { class: "dim" }, live.phase === "writing" ? t("écrit…") : t("réfléchit…")),
            live.model ? h("span", { class: "dim" }, " · " + t("répondu par {0}", live.model)) : null,
        ),
        words ? h("p", { class: "msg-text" }, words) : null,
        svgLength ? h("p", { class: "dim small" }, t("Dessin SVG : {0} caractères", svgLength)) : null,
    );
}

function unloadGuard(ev) {
    if (A && A.box.isConnected && A.running) {
        ev.preventDefault();
        ev.returnValue = "";
    }
}

/** The atelier is open, shown or drawing behind Assets (app.js does not reload the page then). */
export const atelierOpen = () => A !== null;
/** Claude draws: « Retour aux assets » leaves the atelier going on behind (assets.js), not closed. */
export const atelierRunning = () => !!A?.running;

/** Where each texture of the atelier is, for the band of Assets while it draws behind. */
export function atelierState() {
    return A && { running: A.running, text: A.items.map((it) => `${it.name} : ${it.plan ? progressOf(it) : t("en attente")}`).join(" · ") };
}

/** Textures added from Assets while the atelier is open: at the end of its queue, drawn in turn when it chains. */
export function addToAtelier(assets) {
    if (!A) return;
    const known = new Set(A.items.map((it) => it.path));
    A.items.push(...assets.filter((a) => !known.has(a.path)).map(newItem));
    showQueue();
    keepWork();
}

/** Stops what runs (a page that changes section, or the atelier left) and frees its textures (a promise). */

export function closeAtelier() {
    if (!A) return;
    A.abort?.abort();
    keepWork(); // Aborted: kept as a work to resume, no more as a run going on.
    clearInterval(A.holdTimer);
    clearInterval(A.countdown);
    window.removeEventListener("beforeunload", unloadGuard);
    const release = [...A.touched];
    A = null;
    return api("POST", "/ai/locks", { paths: [], release }).catch(() => {}); // Freed now rather than in 3 minutes.
}

/**
 * The atelier for `assets` (images of the pack that may be replaced) in `box`. env: {failed(e), changed(), back(),
 * openFiche(path)}; resume: {current} to draw on from that texture (the work kept here, savedWork).
 */
export async function renderAtelier(box, assets, env, resume = null) {
    closeAtelier();
    A = {
        box,
        env,
        items: assets.map(newItem),
        current: 0,
        running: false,
        abort: null,
        chain: true,
        cost: 0,
        budget: null,
        configured: false,
        chat: null,
        touched: new Set(),
        saved: savedWork(),
        holdTimer: setInterval(hold, HOLD_MS),
    };
    A.banner = h("div", {});
    window.addEventListener("beforeunload", unloadGuard);
    A.status = h("p", { class: "status-line dim", role: "status" });
    A.budgetLine = h("p", { class: "dim small" });
    A.queue = h("div", { class: "atelier-queue", role: "group", "aria-label": t("Textures à redessiner") });
    A.main = h("div", { class: "atelier-main" });
    A.chatBox = h("aside", { class: "chat card", "aria-label": t("Discussion avec Claude") });
    const missing = h("div", {});
    fill(
        box,
        h(
            "div",
            { class: "atelier-head" },
            h("button", { type: "button", class: "button ghost small", onclick: () => env.back() }, "← " + t("Retour aux assets")),
            h("h1", {}, t("Atelier Claude")),
            h(
                "p",
                { class: "dim" },
                t("Claude redessine chaque case en dessin vectoriel (SVG) dans le style HD du jeu ; tu suis en direct et tu peux lui parler de chaque case. Rien n'est publié : « Proposer la planche » l'envoie comme une proposition, à essayer puis publier depuis sa fiche."),
            ),
            A.budgetLine,
        ),
        A.banner,
        missing,
        A.queue,
        A.status,
        h("div", { class: "atelier-body" }, A.main, A.chatBox),
    );
    showQueue();
    try {
        const st = await api("GET", "/ai/status");
        if (A?.box !== box) return;
        A.configured = st.configured;
        A.budget = st.budget;
        showBudget();
        hold();
        if (!st.configured)
            fill(
                missing,
                h(
                    "div",
                    { class: "card warn-card", role: "alert" },
                    h("p", {}, t("La clé Claude n'est pas installée sur le serveur : l'atelier ne peut pas encore dessiner.")),
                    h(
                        "p",
                        { class: "dim small" },
                        t("Dans Cloudflare : Workers & Pages › le Worker de ce serveur › Settings › Variables and Secrets › Add : type « Secret », nom ANTHROPIC_API_KEY, valeur : une clé de la Claude Console (« sk-ant-api… »). Ne la colle jamais dans une discussion."),
                    ),
                ),
            );
    } catch (e) {
        if (e instanceof ApiError && e.sessionLost) return env.failed(e);
        say(errorText(e), true);
    }
    // « Reprendre » (Assets): the texture where it was, its drawings back (restore), then the frames left.
    await select(Math.max(0, A.items.findIndex((it) => it.path === resume?.current)));
    if (A?.box !== box) return;
    hold();
    if (resume && A.configured) runAll();
}
