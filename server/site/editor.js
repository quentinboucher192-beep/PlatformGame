// Éditeur (docs/online/SITE.md « Éditeur », server/src/siteEditor.ts): a campaign level or an entity opened from the
// server (its revision published online) or from a file of the game (data/levels, data/enemies), changed by hand (the
// level on a canvas: select, move, resize, add, delete, the properties of each type as the game defines them; the
// entity as a form on its JSON) or with Claude, live: Claude answers by small operations, each checked by the server
// then applied to the view at once (the object outlined, the view centred on it, a line in the journal). Claude's
// changes stay a draft: undone step by step, all at once, or accepted. Then « Publier sur le jeu », with the required
// choice about the records: the administrator's game publishes it (it alone prints the ranked fingerprint).

import { ApiError, api, errorText } from "./api.js";
import { fill, h } from "./dom.js";
import { num, t, tn, when } from "./i18n.js";

const TURN_URL = "/api/v1/site/editor/ai/turn";
const UNDO_MAX = 40;
const POLL_MS = 10_000;
const ZOOM_MIN = 0.02;
const ZOOM_MAX = 8;

/** The editor's state, kept while the page lives (going to another section and back keeps the work). */
let E = null;
let catalog = null;
let root = null;
let pollTimer = 0;

/** A change would be lost by a reload: app.js waits (a new version of the site). */
export const editorBusy = () => !!E && (E.chat.busy || !!E.draft || E.saved !== JSON.stringify(E.doc));

window.addEventListener("beforeunload", (ev) => {
    if (editorBusy()) ev.preventDefault();
});

const typeOf = (id) => catalog?.types.find((x) => x.id === id) ?? null;
const typeName = (id) => tn(typeOf(id)?.name ?? id);
const short = (v) => {
    const s = typeof v === "string" ? v : JSON.stringify(v);
    return s === undefined ? "—" : s.length > 40 ? s.slice(0, 39) + "…" : s;
};
const n2 = (v) => num(Math.round(Number(v) * 100) / 100, 2);

// ------------------------------------------------------------------ the document

function objectsOf(doc) {
    return Array.isArray(doc?.objects) ? doc.objects : [];
}

function find(id) {
    return objectsOf(E.doc).find((o) => o.id === id) ?? null;
}

function remember() {
    E.undo.push(JSON.stringify(E.doc));
    if (E.undo.length > UNDO_MAX) E.undo.shift();
}

function undo() {
    if (!E.undo.length) return;
    E.doc = JSON.parse(E.undo.pop());
    if (E.selected && !find(E.selected)) E.selected = null;
    refresh();
}

function freshId() {
    const used = new Set(objectsOf(E.doc).map((o) => o.id));
    let k = used.size + 1;
    while (used.has("site_" + k)) k++;
    return "site_" + k;
}

/** Applies one operation (add, set, del, doc) to the document; "" or what prevents it. */
function applyOp(op) {
    if (op.t === "doc") {
        E.doc[op.k] = structuredClone(op.v);
        return "";
    }
    const list = objectsOf(E.doc);
    if (op.t === "add") {
        const o = structuredClone(op.o);
        o.id ??= freshId();
        if (list.some((x) => x.id === o.id)) return t("identifiant déjà pris : {0}", o.id);
        o.layer ??= typeOf(o.type)?.layer ?? "gameplay";
        o.props ??= {};
        list.push(o);
        return "";
    }
    const i = list.findIndex((x) => x.id === op.id);
    if (i < 0) return t("objet introuvable : {0}", op.id);
    if (op.t === "del") {
        list.splice(i, 1);
        if (E.selected === op.id) E.selected = null;
        return "";
    }
    const o = list[i];
    for (const [k, v] of Object.entries(op.f)) {
        if (k !== "props") o[k] = structuredClone(v);
        else {
            o.props ??= {};
            for (const [pk, pv] of Object.entries(v)) {
                if (pv === null) delete o.props[pk];
                else o.props[pk] = structuredClone(pv);
            }
        }
    }
    return "";
}

/** What an operation does, in words, from the document before it (the journal of Claude's changes). */
function describe(op) {
    if (op.t === "doc") return E.kind === "level" ? t("Change le réglage « {0} » du niveau", op.k) : t("Change « {0} » : {1}", op.k, short(op.v));
    if (op.t === "add") {
        const r = op.o.rect ?? [0, 0, 0, 0];
        return t("Ajoute {0} « {1} » en ({2}, {3}), {4} × {5}", typeName(op.o.type), op.o.id ?? "?", n2(r[0]), n2(r[1]), n2(r[2]), n2(r[3]));
    }
    const o = find(op.id);
    const name = o ? typeName(o.type) : "?";
    if (op.t === "del") return t("Supprime {0} « {1} »", name, op.id);
    const parts = [];
    for (const [k, v] of Object.entries(op.f)) {
        if (k === "rect" && o && Array.isArray(o.rect)) {
            const [x, y, w, hh] = o.rect;
            if (x !== v[0] || y !== v[1]) parts.push(t("déplace de ({0}, {1}) à ({2}, {3})", n2(x), n2(y), n2(v[0]), n2(v[1])));
            if (w !== v[2] || hh !== v[3]) parts.push(t("redimensionne de {0} × {1} à {2} × {3}", n2(w), n2(hh), n2(v[2]), n2(v[3])));
        } else if (k === "props" && v && typeof v === "object") {
            const type = typeOf(o?.type);
            for (const [pk, pv] of Object.entries(v)) {
                const label = tn(type?.props.find((p) => p.key === pk)?.label ?? pk);
                const before = o?.props?.[pk] ?? type?.props.find((p) => p.key === pk)?.default;
                parts.push(pv === null ? t("retire « {0} »", label) : t("« {0} » : {1} → {2}", label, short(before), short(pv)));
            }
        } else parts.push(t("« {0} » : {1}", k, short(v)));
    }
    return t("{0} « {1} » : {2}", name, op.id, parts.join(" ; ") || "—");
}

/** The object an operation touches (to outline and centre on), when there is one. */
const targetOf = (op) => (op.t === "add" ? op.o.id : op.t === "set" ? op.id : null);

// ------------------------------------------------------------------ the view of a level

function layerOrder() {
    const order = new Map();
    for (const l of Array.isArray(E.doc.layers) ? E.doc.layers : []) order.set(l.id, Number(l.order) || 0);
    return order;
}

function drawOrder() {
    const order = layerOrder();
    return objectsOf(E.doc)
        .map((o, i) => ({ o, i, k: order.get(o.layer) ?? 20 }))
        .filter(({ o }) => Array.isArray(o.rect))
        .sort((a, b) => a.k - b.k || a.i - b.i)
        .map((x) => x.o);
}

function boundsOf(doc) {
    const b = Array.isArray(doc.bounds) ? doc.bounds : [0, 0, 1920, 1080];
    return { x: b[0], y: b[1], w: b[2], h: b[3] };
}

function fit() {
    const c = E.canvas;
    if (!c) return;
    const b = boundsOf(E.doc);
    const cw = c.clientWidth || 800;
    const ch = c.clientHeight || 450;
    E.view.z = Math.max(ZOOM_MIN, Math.min(ZOOM_MAX, Math.min(cw / b.w, ch / b.h) * 0.95));
    E.view.x = b.x - (cw / E.view.z - b.w) / 2;
    E.view.y = b.y - (ch / E.view.z - b.h) / 2;
    draw();
}

function centreOn(o) {
    const c = E.canvas;
    if (!c || !o?.rect) return;
    const [x, y, w, hh] = o.rect;
    E.view.x = x + w / 2 - c.clientWidth / E.view.z / 2;
    E.view.y = y + hh / 2 - c.clientHeight / E.view.z / 2;
}

function zoomAt(factor, sx, sy) {
    const z = Math.max(ZOOM_MIN, Math.min(ZOOM_MAX, E.view.z * factor));
    const wx = E.view.x + sx / E.view.z;
    const wy = E.view.y + sy / E.view.z;
    E.view.z = z;
    E.view.x = wx - sx / z;
    E.view.y = wy - sy / z;
    draw();
}

const rgba = (c, a) => `rgba(${c[0]},${c[1]},${c[2]},${a})`;

function draw() {
    const c = E?.canvas;
    if (!c?.isConnected || E.kind !== "level") return;
    const dpr = window.devicePixelRatio || 1;
    const w = c.clientWidth;
    const hh = c.clientHeight;
    if (c.width !== Math.round(w * dpr) || c.height !== Math.round(hh * dpr)) {
        c.width = Math.round(w * dpr);
        c.height = Math.round(hh * dpr);
    }
    const g = c.getContext("2d");
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.fillStyle = "#05070f";
    g.fillRect(0, 0, w, hh);
    const { x: vx, y: vy, z } = E.view;
    const S = (x, y) => [(x - vx) * z, (y - vy) * z];
    const b = boundsOf(E.doc);
    const [bx, by] = S(b.x, b.y);
    g.fillStyle = "#0e1428";
    g.fillRect(bx, by, b.w * z, b.h * z);
    g.strokeStyle = "#22314f";
    g.lineWidth = 1;
    g.strokeRect(bx, by, b.w * z, b.h * z);
    for (const o of drawOrder()) {
        const [x, y] = S(o.rect[0], o.rect[1]);
        const ow = o.rect[2] * z;
        const oh = o.rect[3] * z;
        if (x > w || y > hh || x + ow < 0 || y + oh < 0) continue;
        const col = typeOf(o.type)?.color ?? [140, 160, 185, 255];
        g.fillStyle = rgba(col, o.layer === "terrain" ? 0.75 : 0.45);
        g.fillRect(x, y, ow, oh);
        g.strokeStyle = rgba(col, 1);
        g.strokeRect(x + 0.5, y + 0.5, Math.max(1, ow - 1), Math.max(1, oh - 1));
        liquidJets(g, o, S, z);
        crusherWay(g, o, S, z);
        currentFlow(g, o, S, z);
    }
    const mark = (id, color, dash) => {
        const o = id ? find(id) : null;
        if (!o?.rect) return null;
        const [x, y] = S(o.rect[0], o.rect[1]);
        g.save();
        g.strokeStyle = color;
        g.lineWidth = 2;
        g.setLineDash(dash);
        g.strokeRect(x - 2, y - 2, o.rect[2] * z + 4, o.rect[3] * z + 4);
        g.restore();
        return [x, y, o.rect[2] * z, o.rect[3] * z];
    };
    mark(E.flash, "#b48cff", [6, 4]);
    const sel = mark(E.selected, "#ffd98a", []);
    if (sel && typeOf(find(E.selected).type)?.resizable !== false) {
        g.fillStyle = "#ffd98a";
        g.fillRect(sel[0] + sel[2] - 4, sel[1] + sel[3] - 4, 8, 8);
    }
    // 2.187: the selected moving platform's route (its stops, and back home for a closed circuit).
    const so = sel ? find(E.selected) : null;
    if (so?.type === "moving_platform" && !so.props?.orbit) {
        const cx = so.rect[0] + so.rect[2] / 2;
        const cy = so.rect[1] + so.rect[3] / 2;
        const pts = routePoints(so).map(([dx, dy]) => S(cx + dx, cy + dy));
        if (so.props?.loop) pts.push(pts[0]);
        g.save();
        g.strokeStyle = "#ffb347";
        g.lineWidth = 2;
        g.beginPath();
        pts.forEach(([x, y], i) => (i ? g.lineTo(x, y) : g.moveTo(x, y)));
        g.stroke();
        g.fillStyle = "#ffb347";
        for (const [x, y] of pts.slice(1)) g.fillRect(x - 4, y - 4, 8, 8);
        g.restore();
    }
    // 2.188: its reach around its centre (bomb, light, bud, frozen hourglass, mini planet), as in the game's editor.
    const rkey = so ? ({ bomb: "radius", light: "radius", bud: "radius", frozen_hourglass: "radius", mini_planet: "core" })[so.type] : null;
    if (rkey) {
        const v = so.props?.[rkey] ?? typeOf(so.type)?.props?.find((p) => p.key === rkey)?.default;
        if (typeof v === "number" && v > 0) {
            const [x, y] = S(so.rect[0] + so.rect[2] / 2, so.rect[1] + so.rect[3] / 2);
            g.save();
            g.strokeStyle = "#ffb347";
            g.lineWidth = 1.5;
            g.beginPath();
            g.arc(x, y, v * z, 0, 2 * Math.PI);
            g.stroke();
            g.restore();
        }
    }
}

/// Simulation 54 (game/gameplay/entities/Mechanics3.h, CurrentEntity): which way a current carries, as the game draws
/// it — a straight one by arrows along « dir », a whirlpool (« dir » cw / ccw) by spirals that turn round the middle
/// of its ellipse and close in on it as much as « pull » says (0: round, 1: straight in), a jet (« on » and « off »
/// above 0) in dashes: it blows by bursts. Switched off (« active » false), it is drawn faint.
function currentFlow(g, o, S, z) {
    if (o.type !== "current") return;
    const p = o.props ?? {};
    const num = (v, d, lo, hi) => Math.max(lo, Math.min(hi, typeof v === "number" && Number.isFinite(v) ? v : d));
    const [rx, ry, rw, rh] = o.rect;
    if (rw * z < 6 || rh * z < 6) return;
    const dir = String(p.dir ?? "right");
    const spin = dir === "cw" ? 1 : dir === "ccw" ? -1 : 0;
    const jet = num(p.on, 0, 0, 60) > 0 && num(p.off, 0, 0, 60) > 0;
    const head = (x, y, ux, uy, n) => {
        g.beginPath();
        g.moveTo(x, y);
        g.lineTo(x - ux * n - uy * n * 0.6, y - uy * n + ux * n * 0.6);
        g.moveTo(x, y);
        g.lineTo(x - ux * n + uy * n * 0.6, y - uy * n - ux * n * 0.6);
        g.stroke();
    };
    g.save();
    g.strokeStyle = "#9fe8ff";
    g.lineWidth = 1.5;
    g.globalAlpha = p.active === false ? 0.35 : 0.9;
    if (jet) g.setLineDash([4, 3]);
    const n = Math.max(4, Math.min(10, Math.min(rw, rh) * z * 0.18));
    if (spin) {
        const cx = rx + rw / 2, cy = ry + rh / 2, ax = rw / 2, ay = rh / 2;
        const pull = num(p.pull, 0.35, 0, 1);
        const [ex, ey] = S(cx, cy);
        g.beginPath();
        g.ellipse(ex, ey, ax * z, ay * z, 0, 0, 2 * Math.PI);
        g.globalAlpha *= 0.5;
        g.stroke();
        g.globalAlpha /= 0.5;
        // Three spirals, followed in the ellipse's own units (a circle of radius 1): the tangent (y down: (−y, x)
        // turns clockwise) blended with the way in, as the game pushes.
        for (let k = 0; k < 3; k++) {
            let a = (2 * Math.PI * k) / 3, r = 0.92;
            let ux = 0, uy = 0, px = 0, py = 0;
            g.beginPath();
            for (let step = 0; step <= 24 && r > 0.18; step++) {
                const [x, y] = S(cx + Math.cos(a) * r * ax, cy + Math.sin(a) * r * ay);
                if (step) {
                    const d = Math.hypot(x - px, y - py) || 1;
                    ux = (x - px) / d;
                    uy = (y - py) / d;
                    g.lineTo(x, y);
                } else g.moveTo(x, y);
                px = x;
                py = y;
                a += spin * 0.09 * (1 - pull) / Math.max(r, 0.3);
                r -= 0.035 * pull + 0.004;
            }
            g.stroke();
            g.setLineDash([]);
            head(px, py, ux, uy, n * 0.7);
            if (jet) g.setLineDash([4, 3]);
        }
    } else {
        const v = { right: [1, 0], left: [-1, 0], up: [0, -1], down: [0, 1] }[dir] ?? [1, 0];
        const along = v[0] ? rw : rh;
        const across = v[0] ? rh : rw;
        const rows = Math.max(1, Math.min(3, Math.floor((across * z) / 28)));
        const len = Math.min(along * 0.7, 96 / z + along * 0.2);
        for (let i = 0; i < rows; i++) {
            const t = (i + 1) / (rows + 1);
            const mx = rx + (v[0] ? rw / 2 : rw * t), my = ry + (v[0] ? rh * t : rh / 2);
            const [x0, y0] = S(mx - (v[0] * len) / 2, my - (v[1] * len) / 2);
            const [x1, y1] = S(mx + (v[0] * len) / 2, my + (v[1] * len) / 2);
            g.beginPath();
            g.moveTo(x0, y0);
            g.lineTo(x1, y1);
            g.stroke();
            g.setLineDash([]);
            head(x1, y1, v[0], v[1], n);
            if (jet) g.setLineDash([4, 3]);
        }
    }
    g.restore();
}

/// Simulation 49 (game/gameplay/entities/CrusherEntity.h): a crusher's far end (dx, dy from its frame), as the game's
/// editor outlines it, and the line of its way.
function crusherWay(g, o, S, z) {
    if (o.type !== "crusher") return;
    const p = o.props ?? {};
    const num = (v, d) => (typeof v === "number" && Number.isFinite(v) ? Math.max(-4000, Math.min(4000, v)) : d);
    const [rx, ry, rw, rh] = o.rect;
    const dx = num(p.dx, 0), dy = num(p.dy, 128);
    const [ax, ay] = S(rx + rw / 2, ry + rh / 2);
    const [bx, by] = S(rx + dx + rw / 2, ry + dy + rh / 2);
    const [ex, ey] = S(rx + dx, ry + dy);
    g.save();
    g.strokeStyle = "#ffaa5a";
    g.setLineDash([5, 4]);
    g.beginPath();
    g.moveTo(ax, ay);
    g.lineTo(bx, by);
    g.stroke();
    g.strokeRect(ex + 0.5, ey + 0.5, rw * z, rh * z);
    g.restore();
}

/// Simulation 48 (game/gameplay/LiquidJets.h): what the game's editor outlines too — a geyser's column at its full
/// height over its mouth (the middle of the bottom of its frame), a pool's waves (their surface at rest in time, the
/// line of its highest crest: its banks must rise above it).
const LIQUID_COLOURS = { water: "#6ebeff", icewater: "#a8d8ff", lava: "#ff8c3c", acid: "#9dff3a", sand: "#dcaa60" };
/// A geyser comes out of a flat surface (the game outlines it in red otherwise, as here): its mouth in a pool without
/// waves, or on ground whose top is at the mouth from side to side.
function geyserOnFlat(o, cx, base, w) {
    const objects = E.doc?.objects ?? [];
    const pool = objects.find(
        (q) => q.type === "liquid" && (q.props?.forme ?? "bassin") === "bassin" && q.rect[0] <= cx && cx <= q.rect[0] + q.rect[2] && q.rect[1] < base - 1 && base <= q.rect[1] + q.rect[3] + 1,
    );
    if (pool) return !(typeof pool.props?.swell === "number" && pool.props.swell > 0);
    const spans = objects
        .filter((q) => (q.type === "solid" || q.type === "breakable" || q.type === "crumble_wall") && Math.abs(q.rect[1] - base) <= 1)
        .map((q) => [q.rect[0], q.rect[0] + q.rect[2]])
        .sort((a, b) => a[0] - b[0]);
    let at = cx - w / 2;
    for (const [l, r] of spans) if (l <= at + 1 && r > at) at = r;
    return at >= cx + w / 2 - 1;
}
function liquidJets(g, o, S, z) {
    const p = o.props ?? {};
    const num = (v, d, lo, hi) => Math.max(lo, Math.min(hi, typeof v === "number" && Number.isFinite(v) ? v : d));
    const [rx, ry, rw, rh] = o.rect;
    if (o.type === "geyser") {
        const w = num(p.columnWidth, 2, 1, 16) * 16;
        const h = num(p.columnHeight, 8, 1, 60) * 16;
        const cx = rx + rw / 2;
        const [x, y] = S(cx - w / 2, ry + rh - h);
        g.save();
        g.strokeStyle = geyserOnFlat(o, cx, ry + rh, w) ? (LIQUID_COLOURS[p.kind] ?? LIQUID_COLOURS.water) : "#ff3246";
        g.fillStyle = g.strokeStyle;
        g.globalAlpha = 0.18;
        g.fillRect(x, y, w * z, h * z);
        g.globalAlpha = 1;
        g.setLineDash([5, 4]);
        g.strokeRect(x + 0.5, y + 0.5, w * z, h * z);
        g.restore();
        return;
    }
    if (o.type !== "liquid" || (p.forme ?? "bassin") !== "bassin") return;
    const amp = Math.min(num(p.swell, 0, 0, 8) * 16, Math.max(0, rh - 8));
    if (amp <= 0) return;
    const len = num(p.swellLength, 12, 2, 200) * 16;
    const standing = p.swellMotion === "standing";
    g.save();
    g.strokeStyle = LIQUID_COLOURS[p.kind] ?? LIQUID_COLOURS.acid;
    g.lineWidth = 2;
    g.beginPath();
    for (let dx = 0; dx <= rw; dx += 4) {
        const lift = standing ? amp * Math.cos((2 * Math.PI * dx) / len) : amp * Math.sin((2 * Math.PI * dx) / len);
        const [x, y] = S(rx + dx, ry - lift);
        dx ? g.lineTo(x, y) : g.moveTo(x, y);
    }
    g.stroke();
    g.strokeStyle = "#ffdc78";
    g.lineWidth = 1;
    g.setLineDash([5, 4]);
    const [ax, ay] = S(rx, ry - amp);
    g.beginPath();
    g.moveTo(ax, ay);
    g.lineTo(ax + rw * z, ay);
    g.stroke();
    g.restore();
}

/// The stops of a moving platform's route from its place, as the game reads them (LevelZones::routePoints):
/// (0, 0), (dx, dy), then the points of `path` (« x,y; x,y »), 16 at most, an unreadable one skipped.
function routePoints(o) {
    const p = o.props ?? {};
    const num = (v, d) => (typeof v === "number" && Number.isFinite(v) ? v : d);
    const clamp = (v) => Math.max(-4000, Math.min(4000, v));
    const pts = [[0, 0], [num(p.dx, 128), num(p.dy, 0)]];
    for (const part of String(p.path ?? "").split(";")) {
        if (pts.length >= 18) break;
        const [a, b] = part.split(",").map((t) => Number.parseFloat(t));
        if (Number.isFinite(a) && Number.isFinite(b)) pts.push([clamp(a), clamp(b)]);
    }
    return pts;
}

function hit(sx, sy) {
    const wx = E.view.x + sx / E.view.z;
    const wy = E.view.y + sy / E.view.z;
    const list = drawOrder();
    for (let i = list.length - 1; i >= 0; i--) {
        const [x, y, w, hh] = list[i].rect;
        if (wx >= x && wy >= y && wx <= x + w && wy <= y + hh) return list[i];
    }
    return null;
}

const snapOf = (o, free) => (free ? 1 : Math.max(1, typeOf(o.type)?.snap ?? 16));
const snapTo = (v, s) => Math.round(v / s) * s;

function canvasEvents(c) {
    let drag = null;
    c.addEventListener("pointerdown", (ev) => {
        c.focus();
        const r = c.getBoundingClientRect();
        const sx = ev.clientX - r.left;
        const sy = ev.clientY - r.top;
        const sel = E.selected ? find(E.selected) : null;
        if (sel?.rect && typeOf(sel.type)?.resizable !== false) {
            const hx = (sel.rect[0] + sel.rect[2] - E.view.x) * E.view.z;
            const hy = (sel.rect[1] + sel.rect[3] - E.view.y) * E.view.z;
            if (Math.abs(sx - hx) <= 7 && Math.abs(sy - hy) <= 7) drag = { mode: "resize", o: sel, from: [...sel.rect], sx, sy };
        }
        if (!drag) {
            const o = hit(sx, sy);
            if (o) {
                E.selected = o.id;
                drag = { mode: "move", o, from: [...o.rect], sx, sy };
                showProps();
            } else drag = { mode: "pan", vx: E.view.x, vy: E.view.y, sx, sy };
        }
        drag.snap = JSON.stringify(E.doc);
        drag.moved = false;
        c.setPointerCapture(ev.pointerId);
        draw();
    });
    c.addEventListener("pointermove", (ev) => {
        if (!drag) return;
        const r = c.getBoundingClientRect();
        const dx = (ev.clientX - r.left - drag.sx) / E.view.z;
        const dy = (ev.clientY - r.top - drag.sy) / E.view.z;
        if (Math.abs(dx) + Math.abs(dy) > 0) drag.moved = true;
        if (drag.mode === "pan") {
            E.view.x = drag.vx - dx;
            E.view.y = drag.vy - dy;
        } else {
            const s = snapOf(drag.o, ev.altKey);
            const [x, y, w, hh] = drag.from;
            drag.o.rect = drag.mode === "move" ? [snapTo(x + dx, s), snapTo(y + dy, s), w, hh] : [x, y, Math.max(s, snapTo(w + dx, s)), Math.max(s, snapTo(hh + dy, s))];
        }
        draw();
    });
    const end = () => {
        if (!drag) return;
        if (drag.mode !== "pan" && drag.moved) {
            E.undo.push(drag.snap);
            showProps();
            showSide();
        }
        drag = null;
    };
    c.addEventListener("pointerup", end);
    c.addEventListener("pointercancel", end);
    c.addEventListener(
        "wheel",
        (ev) => {
            ev.preventDefault();
            const r = c.getBoundingClientRect();
            zoomAt(ev.deltaY < 0 ? 1.15 : 1 / 1.15, ev.clientX - r.left, ev.clientY - r.top);
        },
        { passive: false },
    );
    c.addEventListener("keydown", (ev) => {
        const o = E.selected ? find(E.selected) : null;
        const step = (o ? snapOf(o, ev.altKey) : 32 / E.view.z) * (ev.shiftKey ? 4 : 1);
        const move = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] }[ev.key];
        if (move) {
            ev.preventDefault();
            if (o?.rect) {
                remember();
                o.rect = [o.rect[0] + move[0] * step, o.rect[1] + move[1] * step, o.rect[2], o.rect[3]];
                showProps();
                showSide();
            } else {
                E.view.x += move[0] * step;
                E.view.y += move[1] * step;
            }
            draw();
        } else if ((ev.key === "Delete" || ev.key === "Backspace") && o) {
            ev.preventDefault();
            remove(o.id);
        } else if (ev.key === "+" || ev.key === "=") zoomAt(1.25, c.clientWidth / 2, c.clientHeight / 2);
        else if (ev.key === "-") zoomAt(1 / 1.25, c.clientWidth / 2, c.clientHeight / 2);
        else if (ev.key === "Escape") {
            E.selected = null;
            showProps();
            draw();
        } else if ((ev.ctrlKey || ev.metaKey) && ev.key.toLowerCase() === "z") {
            ev.preventDefault();
            undo();
        }
    });
    new ResizeObserver(draw).observe(c);
}

function remove(id) {
    remember();
    applyOp({ t: "del", id });
    refresh();
}

function addObject(typeId) {
    const type = typeOf(typeId);
    if (!type || !E.canvas) return;
    const c = E.canvas;
    const cx = E.view.x + c.clientWidth / E.view.z / 2;
    const cy = E.view.y + c.clientHeight / E.view.z / 2;
    const s = Math.max(1, type.snap);
    const o = { id: freshId(), type: type.id, layer: type.layer, rect: [snapTo(cx - type.size[0] / 2, s), snapTo(cy - type.size[1] / 2, s), type.size[0], type.size[1]], props: {} };
    for (const p of type.props) o.props[p.key] = structuredClone(p.default);
    remember();
    applyOp({ t: "add", o });
    E.selected = o.id;
    refresh();
}

// ------------------------------------------------------------------ the panels

/** An input for a value: the property's own kind (bool, number in its range, list, text), its change applied. */
function propInput(id, p, value, apply) {
    const common = { id, onchange: (ev) => apply(ev.target) };
    if (p.type === "bool") return h("input", { ...common, type: "checkbox", checked: value === true, onchange: (ev) => apply(ev.target.checked) });
    if (p.type === "int" || p.type === "float") {
        const ranged = p.max > p.min;
        return h("input", {
            ...common,
            class: "num",
            type: "number",
            value: value ?? "",
            min: ranged ? p.min : null,
            max: ranged ? p.max : null,
            step: p.type === "int" ? 1 : p.step || "any",
            onchange: (ev) => {
                const v = Number(ev.target.value);
                if (ev.target.value !== "" && Number.isFinite(v)) apply(p.type === "int" ? Math.round(v) : v);
            },
        });
    }
    if (p.type === "enum")
        return h(
            "select",
            { ...common, onchange: (ev) => apply(ev.target.value) },
            (p.options ?? []).map((v, i) => h("option", { value: v, selected: v === value }, tn(p.optionLabels?.[i] ?? v))),
            // A value the file holds that the palette does not offer (written by the campaign's tools): kept as it is.
            typeof value === "string" && !(p.options ?? []).includes(value) ? h("option", { value, selected: true }, value) : null,
        );
    if (p.type === "text") return h("textarea", { ...common, rows: 2, onchange: (ev) => apply(ev.target.value) }, typeof value === "string" ? value : "");
    if (p.type === "color" && typeof value !== "string") return h("input", { ...common, type: "text", value: JSON.stringify(value ?? null), onchange: (ev) => parsed(ev.target, apply) });
    return h("input", { ...common, type: "text", value: typeof value === "string" ? value : "", onchange: (ev) => apply(ev.target.value) });
}

function parsed(input, apply) {
    try {
        apply(JSON.parse(input.value));
        input.setCustomValidity("");
    } catch {
        input.setCustomValidity(t("JSON invalide"));
        input.reportValidity();
    }
}

const row = (label, forId, input, help) =>
    input.type === "checkbox"
        ? h("div", { class: "field" }, h("label", { class: "setting-check", for: forId }, input, h("span", {}, label)), help ? h("p", { class: "dim small" }, help) : null)
        : h("div", { class: "field" }, h("label", { for: forId }, label), input, help ? h("p", { class: "dim small" }, help) : null);

function showProps() {
    const box = E?.propsBox;
    if (!box?.isConnected) return;
    const o = E.selected ? find(E.selected) : null;
    if (!o) {
        fill(box, h("h2", {}, t("Propriétés")), h("p", { class: "dim small" }, t("Clique un objet (ou choisis-le dans la liste) pour voir et changer ses propriétés.")));
        return;
    }
    const type = typeOf(o.type);
    const set = (f) => {
        remember();
        applyOp({ t: "set", id: o.id, f });
        draw();
        showSide();
    };
    const rect = ["x", "y", t("largeur"), t("hauteur")].map((label, i) =>
        row(label, `ed-rect-${i}`, propInput(`ed-rect-${i}`, { type: "float", min: 0, max: 0 }, o.rect?.[i], (v) => {
            const r = [...(o.rect ?? [0, 0, 16, 16])];
            r[i] = v;
            set({ rect: r });
        })),
    );
    const layers = Array.isArray(E.doc.layers) ? E.doc.layers : [];
    fill(
        box,
        h("h2", {}, t("{0} « {1} »", typeName(o.type), o.id)),
        type?.help ? h("p", { class: "dim small" }, tn(type.help)) : null,
        h("div", { class: "editor-fields" }, rect),
        row(
            t("Calque"),
            "ed-layer",
            h("select", { id: "ed-layer", onchange: (ev) => set({ layer: ev.target.value }) }, layers.map((l) => h("option", { value: l.id, selected: l.id === o.layer }, tn(l.name ?? l.id)))),
        ),
        (type?.props ?? []).map((p) => row(tn(p.label), `ed-p-${p.key}`, propInput(`ed-p-${p.key}`, p, o.props?.[p.key] ?? p.default, (v) => set({ props: { [p.key]: v } })), p.help ? tn(p.help) : "")),
        h("div", { class: "toolbar" }, h("button", { type: "button", class: "button small danger-outline", onclick: () => remove(o.id) }, t("Supprimer l'objet"))),
    );
}

/** The entity: a form on its JSON (numbers, texts, yes/no; lists and objects as JSON). */
function entityForm() {
    const fields = [];
    for (const [k, v] of Object.entries(E.doc)) {
        const id = `ed-e-${k}`;
        const fixed = k === "id" || k === "format";
        const apply = (nv) => {
            remember();
            applyOp({ t: "doc", k, v: nv });
            showSide();
        };
        let input;
        if (typeof v === "boolean") input = h("input", { id, type: "checkbox", checked: v, disabled: fixed, onchange: (ev) => apply(ev.target.checked) });
        else if (typeof v === "number")
            input = h("input", {
                id,
                class: "num",
                type: "number",
                step: "any",
                value: v,
                disabled: fixed,
                onchange: (ev) => Number.isFinite(Number(ev.target.value)) && ev.target.value !== "" && apply(Number(ev.target.value)),
            });
        else if (typeof v === "string") input = h("input", { id, type: "text", value: v, readonly: fixed, onchange: (ev) => apply(ev.target.value) });
        else input = h("textarea", { id, rows: Math.min(12, JSON.stringify(v, null, 1).split("\n").length), class: "mono", onchange: (ev) => parsed(ev.target, apply) }, JSON.stringify(v, null, 1));
        fields.push(row(k, id, input));
    }
    return h("div", { class: "editor-form" }, fields);
}

// ------------------------------------------------------------------ Claude

function typesSummary() {
    return catalog.types
        .map((x) => {
            const props = x.props.map((p) => `${p.key}:${p.type}${p.options ? `(${p.options.join("|")})` : p.max > p.min ? `[${p.min}..${p.max}]` : ""}`).join(", ");
            return `${x.id} — ${x.name} (${x.category}, ${x.size[0]}x${x.size[1]}${x.unique ? ", unique" : ""}): ${props}`;
        })
        .join("\n");
}

/** The administrator's message, with what Claude must know: the types (first turn), the document when it changed. */
function userMessage(text) {
    const doc = JSON.stringify(E.doc);
    const parts = [];
    if (!E.chat.messages.length && E.kind === "level") parts.push("OBJECT TYPES (id — name (category, default size): properties):\n" + typesSummary());
    if (E.chat.refused.length) parts.push("The site refused these operations of your last answer (not applied):\n" + E.chat.refused.join("\n"));
    if (doc !== E.chat.sentDoc) parts.push(`CURRENT ${E.kind === "level" ? "LEVEL" : "ENTITY"} DOCUMENT (JSON):\n` + doc);
    parts.push("REQUEST:\n" + text);
    E.chat.sentDoc = doc;
    E.chat.refused = [];
    return parts.join("\n\n");
}

function journal(entry) {
    E.chat.log.push(entry);
    showChat();
}

/** One operation of Claude: read, checked by the server, applied to the draft (or shown as refused). */
async function takeOp(line) {
    let op;
    try {
        op = JSON.parse(line);
    } catch {
        return journal({ who: "bad", text: t("Opération illisible : {0}", short(line)) });
    }
    const target = op && (op.t === "set" || op.t === "del") ? find(op.id) : null;
    let problems = [];
    try {
        const r = await api("POST", "/editor/check", { kind: E.kind, op, type: target?.type, bounds: E.kind === "level" ? [boundsOf(E.doc).w, boundsOf(E.doc).h] : undefined });
        problems = r.problems;
    } catch (e) {
        problems = [errorText(e)];
    }
    const text = problems.length ? "" : describe(op);
    const before = JSON.stringify(E.doc);
    const local = problems.length ? "" : applyOp(op);
    if (problems.length || local) {
        const why = problems.length ? problems.join(" · ") : local;
        E.chat.refused.push(`${line} -> ${why}`);
        return journal({ who: "bad", text: t("Refusée : {0}", why) });
    }
    E.draft ??= { before, steps: [] };
    E.draft.steps.push({ text, snap: before });
    const id = targetOf(op);
    E.flash = id;
    if (id && E.kind === "level") centreOn(find(id));
    journal({ who: "step", text });
    refresh(false);
}

/** Claude's answer as it comes: its words live, each complete line of its ```ops block taken at once (in order). */
function opsReader() {
    let seen = 0;
    let inBlock = false;
    let chain = Promise.resolve();
    return {
        feed(text, final = false) {
            for (;;) {
                const nl = text.indexOf("\n", seen);
                if (nl < 0) break;
                const line = text.slice(seen, nl).trim();
                seen = nl + 1;
                if (!inBlock && /^```ops\b/.test(line)) inBlock = true;
                else if (inBlock && line.startsWith("```")) inBlock = false;
                else if (inBlock && line) chain = chain.then(() => takeOp(line));
            }
            if (final && inBlock) {
                const line = text.slice(seen).trim();
                if (line && !line.startsWith("```")) chain = chain.then(() => takeOp(line));
            }
            return chain;
        },
    };
}

/** Claude's words without the operations (they are in the journal). */
const wordsOf = (text) => text.replace(/```ops[\s\S]*?(```|$)/g, "").trim();

function echoable(blocks) {
    const list = blocks.filter((b) => b && ["text", "thinking", "redacted_thinking", "fallback"].includes(b.type));
    const last = list.findLastIndex((b) => b.type === "fallback");
    return list.filter((b, i) => !(i < last && (b.type === "thinking" || b.type === "redacted_thinking")));
}

async function talk(text) {
    if (E.chat.busy || !text.trim()) return;
    const chat = E.chat;
    chat.busy = true;
    chat.messages.push({ role: "user", content: userMessage(text) });
    journal({ who: "me", text });
    chat.live = "";
    showChat();
    const reader = opsReader();
    try {
        const res = await fetch(TURN_URL, {
            method: "POST",
            headers: { accept: "text/event-stream", "content-type": "application/json", "x-cosmic-site": "1" },
            body: JSON.stringify({ kind: E.kind, id: E.id, messages: chat.messages }),
            credentials: "same-origin",
            cache: "no-store",
        }).catch(() => {
            throw new ApiError(0, "NETWORK", "");
        });
        if (!res.ok || !res.body) {
            let err = {};
            try {
                err = (await res.json()).error ?? {};
            } catch {
                // Said by the status.
            }
            throw new ApiError(res.status, err.code || `HTTP_${res.status}`, err.message || "", err.details);
        }
        const blocks = [];
        const stream = res.body.pipeThrough(new TextDecoderStream()).getReader();
        let buf = "";
        let answer = "";
        let ended = null;
        while (!ended) {
            const { done, value } = await stream.read().catch(() => {
                throw new ApiError(0, "NETWORK", "");
            });
            if (done) break;
            buf += value;
            let cut;
            while ((cut = buf.indexOf("\n\n")) >= 0) {
                const chunk = buf.slice(0, cut);
                buf = buf.slice(cut + 2);
                const name = /^event: (.*)$/m.exec(chunk)?.[1];
                const raw = /^data: (.*)$/m.exec(chunk)?.[1];
                if (!name || raw === undefined) continue;
                let data;
                try {
                    data = JSON.parse(raw);
                } catch {
                    continue;
                }
                if (name === "content_block_start" && data.content_block) blocks[data.index] = { ...data.content_block };
                else if (name === "content_block_delta" && blocks[data.index] && data.delta) {
                    const b = blocks[data.index];
                    const d = data.delta;
                    if (d.type === "text_delta") {
                        b.text = (b.text ?? "") + d.text;
                        answer += d.text;
                        chat.live = wordsOf(answer);
                        reader.feed(answer);
                        showLive();
                    } else if (d.type === "thinking_delta") b.thinking = (b.thinking ?? "") + d.thinking;
                    else if (d.type === "signature_delta") b.signature = (b.signature ?? "") + d.signature;
                } else if (name === "done" || name === "failed") ended = { name, data };
            }
        }
        await reader.feed(answer, true);
        if (!ended) throw new ApiError(0, "AI_STREAM_FAILED", "");
        if (ended.name === "failed") throw new ApiError(0, ended.data.code || "AI_STREAM_FAILED", ended.data.message || "");
        chat.messages.push({ role: "assistant", content: echoable(blocks) });
        chat.cost += Number(ended.data.cost_usd) || 0;
        journal({ who: "claude", text: wordsOf(answer) || t("(sans commentaire)") });
    } catch (e) {
        // The turn is dropped from the conversation (it must end with the administrator's message to be sent again).
        if (chat.messages.at(-1)?.role === "user") chat.messages.pop();
        chat.sentDoc = "";
        journal({ who: "bad", text: aiErrorText(e) });
    } finally {
        chat.busy = false;
        chat.live = "";
        showChat();
        showSide();
    }
}

function aiErrorText(e) {
    if (!(e instanceof ApiError)) return errorText(e);
    const texts = {
        AI_NOT_CONFIGURED: t("La clé Claude n'est pas installée sur le serveur."),
        AI_BUDGET_REACHED: t("Plafond du jour atteint : Claude repart à minuit (UTC)."),
        AI_KEY_REFUSED: t("Clé Claude refusée par Anthropic : vérifie le secret ANTHROPIC_API_KEY du serveur."),
        AI_RATE_LIMITED: t("Trop de demandes à Claude pour l'instant : réessaie dans une minute."),
        AI_REQUEST_REFUSED: t("Claude a refusé la demande (conversation trop longue ?) : recommence la discussion."),
        AI_UNAVAILABLE: t("Claude ne répond pas pour l'instant : réessaie dans un moment."),
        AI_UNREACHABLE: t("Claude ne répond pas pour l'instant : réessaie dans un moment."),
        AI_STREAM_FAILED: t("Claude s'est interrompu au milieu de sa réponse."),
    };
    return texts[e.code] ?? errorText(e);
}

function undoStep() {
    const d = E.draft;
    const step = d?.steps.pop();
    if (!step) return;
    E.doc = JSON.parse(step.snap);
    journal({ who: "note", text: t("Étape annulée : {0}", step.text) });
    if (!d.steps.length) E.draft = null;
    E.chat.refused.push(`(the administrator undid: ${step.text})`);
    refresh();
}

function dropDraft() {
    if (!E.draft) return;
    E.doc = JSON.parse(E.draft.before);
    E.draft = null;
    E.flash = null;
    if (E.selected && !find(E.selected)) E.selected = null;
    journal({ who: "note", text: t("Changements de Claude annulés : le document est revenu à l'état d'avant.") });
    E.chat.refused.push("(the administrator undid all your changes)");
    refresh();
}

function acceptDraft() {
    if (!E.draft) return;
    E.undo.push(E.draft.before);
    journal({ who: "note", text: t("Changements de Claude acceptés ({0}).", E.draft.steps.length) });
    E.draft = null;
    E.flash = null;
    refresh();
}

const WHO = () => ({ me: t("Toi"), claude: "Claude", step: t("Étape"), bad: t("Refus"), note: t("L'éditeur") });

function showLive() {
    if (!E?.liveBox?.isConnected) return;
    fill(E.liveBox, E.chat.busy ? h("p", { class: "msg-text" }, E.chat.live || t("Claude réfléchit…")) : null);
}

function showChat() {
    const box = E?.chatBox;
    if (!box?.isConnected) return;
    const chat = E.chat;
    const typing = document.activeElement?.id === "ed-say";
    const input = h("textarea", {
        id: "ed-say",
        rows: 3,
        maxlength: 4000,
        placeholder: E.kind === "level" ? t("Ex. : ajoute trois plateformes mobiles au-dessus du premier gouffre") : t("Ex. : rends-le plus rapide mais avec moins de vie"),
    });
    input.value = chat.typed;
    input.addEventListener("input", () => (chat.typed = input.value));
    const send = () => {
        const text = input.value.trim();
        if (!text || chat.busy || !catalog.ai.configured) return;
        chat.typed = "";
        talk(text);
    };
    input.addEventListener("keydown", (ev) => {
        if (ev.key === "Enter" && !ev.shiftKey && !ev.isComposing) {
            ev.preventDefault();
            send();
        }
    });
    const log = h(
        "ol",
        { class: "chat-log", "aria-live": "polite" },
        chat.log.map((m) =>
            h(
                "li",
                { class: `msg msg-${{ me: "me", claude: "claude", step: "note", bad: "bad", note: "auto" }[m.who]}` },
                h("p", { class: "msg-who small" }, WHO()[m.who]),
                h("p", { class: "msg-text" }, m.text),
            ),
        ),
    );
    E.liveBox = h("div", { class: "chat-live" });
    const d = E.draft;
    fill(
        box,
        h("h2", {}, t("Claude")),
        catalog.ai.configured ? null : h("p", { class: "warn small" }, t("La clé Claude n'est pas installée sur le serveur.")),
        h("p", { class: "dim small" }, t("Décris le changement : Claude le fait par petites étapes, vérifiées par le serveur et montrées en direct. Rien n'est gardé sans « Accepter »." )),
        chat.log.length ? log : null,
        E.liveBox,
        d
            ? h(
                  "div",
                  { class: "card warn-card" },
                  h("p", {}, t("Brouillon de Claude : {0} {0|changement|changements} appliqués à l'aperçu.", d.steps.length)),
                  h("ol", { class: "small editor-diff" }, d.steps.map((s) => h("li", {}, s.text))),
                  h(
                      "div",
                      { class: "toolbar" },
                      h("button", { type: "button", class: "button small primary", disabled: chat.busy, onclick: acceptDraft }, t("Accepter")),
                      h("button", { type: "button", class: "button small", disabled: chat.busy, onclick: undoStep }, t("Annuler la dernière étape")),
                      h("button", { type: "button", class: "button small danger-outline", disabled: chat.busy, onclick: dropDraft }, t("Tout annuler")),
                  ),
              )
            : null,
        h("label", { class: "sr-only", for: "ed-say" }, t("Message à Claude")),
        input,
        h(
            "div",
            { class: "chat-send" },
            h("span", { class: "dim small" }, chat.cost ? t("coût de la discussion : {0} $", num(chat.cost, 3)) : t("Entrée : envoyer · Maj+Entrée : nouvelle ligne")),
            h("button", { type: "button", class: "button primary small", disabled: chat.busy || !catalog.ai.configured, onclick: send }, t("Envoyer")),
        ),
    );
    showLive();
    log.scrollTop = log.scrollHeight;
    if (typing) input.focus();
}

// ------------------------------------------------------------------ publication

function showPublish() {
    const box = E?.publishBox;
    if (!box?.isConnected) return;
    const changed = E.saved !== JSON.stringify(E.doc);
    const what = E.kind === "level" ? t("En ligne : révision {0} du niveau.", E.base) : E.base ? t("En ligne : révision {0} de l'entité.", E.base) : t("En ligne : la définition du jeu.");
    const choice = (value, label, help) =>
        h(
            "label",
            { class: "setting-check" },
            h("input", { type: "radio", name: "ed-records", value, checked: E.records === value, onchange: () => ((E.records = value), showPublish()) }),
            h("span", {}, h("strong", {}, label), h("br"), h("span", { class: "dim small" }, help)),
        );
    fill(
        box,
        h("h2", {}, t("Publier sur le jeu")),
        h("p", { class: "dim small" }, what),
        h("fieldset", { class: "field" }, h("legend", {}, t("Les records (choix obligatoire)")),
            choice("keep", t("Garder les records"), t("Changement mineur (décor, textes, réglages sans effet sur le parcours) : les meilleurs temps sont reportés sur la nouvelle révision.")),
            choice("reset", t("Réinitialiser les records"), t("Changement qui touche le parcours : les classements repartent de zéro ; les anciens records restent archivés avec la révision précédente.")),
        ),
        E.records === "keep" ? h("p", { class: "warn small", role: "note" }, t("Attention : garder les records d'un parcours modifié rend les classements injustes.")) : null,
        h("p", { class: "dim small" }, t("Ton jeu, connecté avec ce compte, fait la publication : il prépare le fichier comme ses éditeurs (sceaux, stations, note, empreinte), puis chaque jeu reçoit la nouvelle version, en direct ou à sa reconnexion, jamais au milieu d'une partie.")),
        E.draft ? h("p", { class: "warn small" }, t("Accepte ou annule d'abord les changements de Claude.")) : null,
        h(
            "div",
            { class: "toolbar" },
            h("button", { type: "button", class: "button primary", disabled: !changed || !E.records || !!E.draft || E.sending, onclick: publish }, t("Publier sur le jeu")),
            changed ? null : h("span", { class: "dim small" }, t("Aucun changement à publier.")),
        ),
        E.publishError ? h("p", { class: "error", role: "alert" }, E.publishError) : null,
    );
}

async function publish() {
    if (!E.records || E.draft || E.sending) return;
    E.sending = true;
    E.publishError = "";
    showPublish();
    const file = JSON.stringify(E.doc, null, 1) + "\n";
    try {
        await api("POST", "/editor/publications", { kind: E.kind, target_id: E.id, base_version: E.base, records: E.records, file });
        E.saved = JSON.stringify(E.doc);
        E.records = null;
        await loadPublications();
    } catch (e) {
        E.publishError = errorText(e) + (Array.isArray(e.details) ? " · " + e.details.map((d) => (typeof d === "string" ? d : `${d.field} : ${d.message}`)).join(" · ") : "");
    } finally {
        E.sending = false;
        showPublish();
    }
}

const STATUS = () => ({
    pending: t("En attente de ton jeu (connecté avec ce compte)"),
    working: t("Ton jeu la publie…"),
    done: t("Publiée"),
    failed: t("Échec"),
    cancelled: t("Annulée"),
});

let publications = [];

async function loadPublications() {
    try {
        publications = (await api("GET", "/editor/publications")).publications;
    } catch (e) {
        if (e instanceof ApiError && e.sessionLost) throw e;
    }
    showPublications();
    clearTimeout(pollTimer);
    // Followed while one of mine is not finished, only while this section is shown.
    if (root?.isConnected && publications.some((p) => p.mine && (p.status === "pending" || p.status === "working")))
        pollTimer = setTimeout(() => loadPublications().catch(() => {}), POLL_MS);
}

function showPublications() {
    const box = root?.querySelector("#ed-publications");
    if (!box) return;
    const name = (p) => (p.kind === "level" ? catalog.levels.find((l) => l.id === p.target_id)?.name : catalog.enemies.find((x) => x.id === p.target_id)?.name) ?? p.target_id;
    fill(
        box,
        h("h2", {}, t("Publications demandées")),
        publications.length
            ? h(
                  "ul",
                  { class: "editor-pubs" },
                  publications.map((p) =>
                      h(
                          "li",
                          {},
                          h("strong", {}, tn(name(p))),
                          h("span", { class: "dim" }, ` · ${p.kind === "level" ? t("niveau") : t("entité")} · ${p.records === "keep" ? t("records gardés") : t("records réinitialisés")} · ${p.by} · ${when(p.created_at)}`),
                          h("br"),
                          h(
                              "span",
                              { class: p.status === "done" ? "ok" : p.status === "failed" ? "error" : p.status === "cancelled" ? "dim" : "warn" },
                              STATUS()[p.status] + (p.status === "done" && p.result_version ? " · " + t("révision {0}", p.result_version) : "") + (p.error ? " : " + p.error : ""),
                          ),
                          p.mine && p.status === "pending"
                              ? h(
                                    "button",
                                    {
                                        type: "button",
                                        class: "button small ghost",
                                        onclick: async () => {
                                            try {
                                                await api("POST", `/editor/publications/${p.id}/cancel`);
                                            } catch (e) {
                                                alert(errorText(e));
                                            }
                                            loadPublications();
                                        },
                                    },
                                    t("Annuler la demande"),
                                )
                              : null,
                      ),
                  ),
              )
            : h("p", { class: "dim small" }, t("Aucune publication demandée depuis le site.")),
    );
}

// ------------------------------------------------------------------ opening

function open(kind, id, base, text, from) {
    let doc;
    try {
        doc = JSON.parse(text);
    } catch {
        throw new Error(t("Ce fichier n'est pas du JSON."));
    }
    if (kind === "level" && (doc?.format !== "cosmic.level" || !Array.isArray(doc.objects))) throw new Error(t("Ce fichier n'est pas un niveau du jeu."));
    if (kind === "enemy" && doc?.format !== "cosmic.enemy") throw new Error(t("Ce fichier n'est pas une entité du jeu."));
    E = {
        kind,
        id,
        base,
        from,
        doc,
        saved: JSON.stringify(doc),
        undo: [],
        selected: null,
        flash: null,
        view: { x: 0, y: 0, z: 0.2 },
        records: null,
        draft: null,
        chat: { messages: [], log: [], live: "", busy: false, typed: "", cost: 0, sentDoc: "", refused: [] },
    };
}

async function openFromServer(kind, id) {
    const r = kind === "level" ? await api("GET", `/editor/level?id=${encodeURIComponent(id)}`) : await api("GET", `/editor/enemy?id=${encodeURIComponent(id)}`);
    open(kind, id, kind === "level" ? r.version : r.revision, r.text, t("révision en ligne"));
}

async function openFile(file) {
    const text = await file.text();
    let doc = null;
    try {
        doc = JSON.parse(text);
    } catch {
        throw new Error(t("Ce fichier n'est pas du JSON."));
    }
    if (doc?.format === "cosmic.level") {
        const l = catalog.levels.find((x) => x.id === doc.id);
        if (!l) throw new Error(t("« {0} » n'est pas un niveau de la campagne connu du serveur.", doc.id ?? "?"));
        open("level", l.id, l.version, text, file.name);
        const rev = Number(doc.metadata?.revision ?? 1);
        if (rev !== l.version || l.has_file) E.notice = t("Ce fichier est la révision {0} ; la révision en ligne est la {1} : ses changements la remplaceront.", rev, l.version);
    } else if (doc?.format === "cosmic.enemy") {
        const x = catalog.enemies.find((e) => e.id === doc.id);
        if (!x) throw new Error(t("« {0} » n'est pas une entité connue du serveur.", doc.id ?? "?"));
        open("enemy", x.id, x.revision, text, file.name);
        if (x.revision) E.notice = t("Cette entité a une révision en ligne ({0}) : ouvre-la plutôt depuis le serveur.", x.revision);
    } else throw new Error(t("Ce fichier n'est ni un niveau ni une entité du jeu."));
}

// ------------------------------------------------------------------ the page

function refresh(full = true) {
    draw();
    if (full) showProps();
    showSide();
    if (E.kind === "enemy" && E.formBox?.isConnected) fill(E.formBox, entityForm());
    if (E.kind === "level" && E.objectPick?.isConnected) fillObjectPick();
}

function showSide() {
    showChat();
    showPublish();
    const u = root?.querySelector("#ed-undo");
    if (u) u.disabled = !E.undo.length;
}

function fillObjectPick() {
    fill(
        E.objectPick,
        h("option", { value: "" }, t("Aller à l'objet…")),
        objectsOf(E.doc).map((o) => h("option", { value: o.id, selected: o.id === E.selected }, `${o.id} — ${typeName(o.type)}`)),
    );
}

function openBar(problem) {
    const kind = h("select", { id: "ed-kind", "aria-label": t("Type de document") }, h("option", { value: "level" }, t("Niveau de la campagne")), h("option", { value: "enemy" }, t("Entité")));
    const target = h("select", { id: "ed-target", "aria-label": t("Document à ouvrir") });
    const fillTargets = () => {
        const list = kind.value === "level" ? catalog.levels.map((l) => [l.id, `${tn(l.planet_name)} · ${tn(l.name)} (${l.id})`]) : catalog.enemies.map((x) => [x.id, `${tn(x.name)} (${x.id})`]);
        fill(target, list.map(([v, label]) => h("option", { value: v }, label)));
    };
    kind.addEventListener("change", fillTargets);
    fillTargets();
    const message = h("p", { class: "error", role: "alert" }, problem ?? "");
    const guard = () => !editorBusy() || confirm(t("Le document ouvert a des changements non publiés : les abandonner ?"));
    const go = async (job) => {
        if (!guard()) return;
        message.textContent = "";
        try {
            await job();
            render();
        } catch (e) {
            message.textContent =
                e instanceof ApiError && (e.code === "LEVEL_FILE_NOT_ON_SERVER" || e.code === "ENEMY_FILE_NOT_ON_SERVER")
                    ? t("Le serveur n'a pas ce fichier (sa version en ligne est celle du jeu) : ouvre « {0} » depuis le dossier du jeu avec « Ouvrir un fichier… ».", `data/${kind.value === "level" ? "levels" : "enemies"}/${target.value}.json`)
                    : e instanceof ApiError
                      ? errorText(e)
                      : e.message;
        }
    };
    const fileInput = h("input", { type: "file", accept: ".json,application/json", id: "ed-file", class: "sr-only" });
    fileInput.addEventListener("change", () => {
        const f = fileInput.files?.[0];
        fileInput.value = "";
        if (f) go(() => openFile(f));
    });
    return h(
        "section",
        { class: "card" },
        h("h1", {}, t("Éditeur")),
        h("p", { class: "dim" }, t("Ouvre un niveau de la campagne ou une entité, change-le à la main ou avec Claude, puis publie-le sur le jeu.")),
        h(
            "div",
            { class: "toolbar" },
            kind,
            target,
            h("button", { type: "button", class: "button", onclick: () => go(() => openFromServer(kind.value, target.value)) }, t("Ouvrir la version en ligne")),
            fileInput,
            h("label", { for: "ed-file", class: "button", tabindex: 0, onkeydown: (ev) => (ev.key === "Enter" || ev.key === " ") && (ev.preventDefault(), fileInput.click()) }, t("Ouvrir un fichier…")),
        ),
        message,
    );
}

function levelView() {
    const c = h("canvas", { class: "editor-canvas", tabindex: 0, "aria-label": t("Vue du niveau : flèches pour déplacer, Suppr pour supprimer, + et - pour zoomer") });
    E.canvas = c;
    canvasEvents(c);
    E.objectPick = h("select", { id: "ed-pick", "aria-label": t("Aller à l'objet…") });
    E.objectPick.addEventListener("change", () => {
        const o = find(E.objectPick.value);
        if (!o) return;
        E.selected = o.id;
        centreOn(o);
        refresh();
        c.focus();
    });
    fillObjectPick();
    const groups = new Map();
    for (const x of catalog.types) (groups.get(x.category) ?? groups.set(x.category, []).get(x.category)).push(x);
    const addPick = h(
        "select",
        { id: "ed-add", "aria-label": t("Objet à ajouter") },
        [...groups].map(([cat, list]) => h("optgroup", { label: tn(cat) }, list.map((x) => h("option", { value: x.id, disabled: x.unique }, tn(x.name))))),
    );
    const tools = h(
        "div",
        { class: "toolbar" },
        h("button", { type: "button", class: "button small", onclick: () => zoomAt(1.25, c.clientWidth / 2, c.clientHeight / 2), "aria-label": t("Zoomer") }, "+"),
        h("button", { type: "button", class: "button small", onclick: () => zoomAt(1 / 1.25, c.clientWidth / 2, c.clientHeight / 2), "aria-label": t("Dézoomer") }, "−"),
        h("button", { type: "button", class: "button small", onclick: fit }, t("Tout voir")),
        h("button", { type: "button", class: "button small", id: "ed-undo", disabled: !E.undo.length, onclick: undo }, t("Annuler (Ctrl+Z)")),
        E.objectPick,
        addPick,
        h("button", { type: "button", class: "button small", onclick: () => addObject(addPick.value) }, t("Ajouter au centre de la vue")),
    );
    return [tools, c, h("p", { class: "dim small" }, t("Glisser un objet : le déplacer (Alt : sans grille) · sa poignée : le redimensionner · glisser le fond : défiler · molette : zoomer."))];
}

function render() {
    if (!root?.isConnected) return;
    clearTimeout(pollTimer);
    const parts = [openBar()];
    if (E) {
        E.chatBox = h("section", { class: "card chat editor-chat" });
        E.publishBox = h("section", { class: "card" });
        E.propsBox = E.kind === "level" ? h("section", { class: "card" }) : null;
        E.formBox = E.kind === "enemy" ? h("div", {}, entityForm()) : null;
        const title = tn(E.doc.name ?? E.id);
        parts.push(
            h(
                "div",
                { class: "editor-body" },
                h(
                    "div",
                    { class: "editor-main" },
                    h(
                        "section",
                        { class: "card" },
                        h("h2", {}, `${title} · ${E.id}`),
                        h("p", { class: "dim small" }, t("Ouvert depuis : {0}", E.from)),
                        E.notice ? h("p", { class: "warn small" }, E.notice) : null,
                        E.kind === "level" ? levelView() : E.formBox,
                    ),
                    E.propsBox,
                ),
                h("div", { class: "editor-side" }, E.chatBox, E.publishBox),
            ),
        );
    }
    parts.push(h("section", { class: "card", id: "ed-publications" }));
    fill(root, parts);
    if (E) {
        if (E.kind === "level") requestAnimationFrame(() => (E.fitted ? draw() : ((E.fitted = true), fit())));
        showProps();
        showSide();
    }
    showPublications();
    loadPublications().catch(() => {});
}

/** The section « Éditeur » (#/editor). */
export async function renderEditor(main) {
    catalog ??= await api("GET", "/editor/catalog");
    root = h("div", { class: "editor" });
    fill(main, root);
    render();
}
