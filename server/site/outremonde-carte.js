// The giant map of L'Outremonde (docs/online/WIKI_OUTREMONDE.md, « La carte »): the world under its real shape — its
// grounds drawn with the game's own tiles and the game's own rules (omTiles), its branches, its decor, its lights, and
// every thing a player meets at its real place, each one clickable. One canvas, redrawn only when something moved,
// with only what the view shows; the ground is baked by squares of 512 px, a few per frame, kept while they are near.
// A region's map is loaded when the view reaches it. Mouse (drag, wheel, click), touch (drag, pinch, tap) and keyboard
// (arrows: walk, + − 0: zoom, Enter: what lies under the cross).

import { h } from "./dom.js";
import { t } from "./i18n.js";
import { MAP_MARKS, omClampView, omFitView, omRoomAt, omThingAt, omTiles, omZoomAt } from "./outremonde-data.js";

const TILE = 16, CHUNK = 512, MARGIN = 16; // a baked square of ground, and the room its top decoration needs above it
const DETAIL = 0.3; // from this scale on, the world is drawn with its pictures; under it, as a plan
const MAX_SCALE = 3;
const FONT = "600 12px system-ui, sans-serif";
/** The plan's colour of what matters most, and the ring of « Mettre en évidence ». */
// The dots of the plan (the far view): one colour per sort, no two alike — the legend shows them (PLAN_DOTS).
const SECRET = "#c8ff5a"; // the frame of a secret wall
const PLAN = { om_coffre: "#ffd36b", checkpoint: "#39f0d8", om_marchand: "#ff7a1a", power_unlock: "#ffffff", heart_container: "#ff8fb8", om_objet: "#9be7ff", power_gate: "#6d7dff", passage: "#c9a2ff" };
const PLAN_BOSS = "#e01e37";
export const PLAN_DOTS = { ...PLAN, boss: PLAN_BOSS };
const ACCENT = "#39f0d8";
export const DONE = "#8be36f", NOVA = "#ff9f43"; // « Ma progression »: a room done, Nova's dot (the legend shows both)
const FRAMES = { passage: PLAN.passage, power_gate: PLAN.power_gate, faux_mur: SECRET, door: "#9fb0cc", om_terrain: "#ffd36b" };

/**
 * The map. `index`: the catalogue's own; `load(id)`: a promise of { map, rooms } for a region; `label(thing)`: its
 * short name (the tip under the pointer); `loc(o)`: a name in the page's language; `onPick(thing|null, room|null)`.
 */
export function createMap({ index, art, load, label, loc, onPick, onError = () => {} }) {
    const canvas = h("canvas", { class: "om-map", tabindex: "0", role: "application", "aria-label": t("Carte de l'Outremonde. Flèches : se déplacer ; + et − : zoomer ; 0 : tout voir ; Entrée : choisir ce qui est sous la croix. Le contenu de la salle choisie est écrit sous la carte.") });
    const g = canvas.getContext("2d");
    const atlas = new Image();
    atlas.onload = () => invalidate();
    atlas.src = art.ATLAS;
    const open = index.regions.filter((r) => r.open && r.rooms > 0);
    const worldRect = index.world.bounds[2] > 0 ? index.world.bounds : [0, 0, 1, 1];
    const colorOf = new Map(index.regions.map((r) => [r.id, r.color || "#8fa3c4"]));
    const loaded = new Map(); // region id → { map, rooms, grid }
    const asked = new Set();
    const failed = new Set(); // regions whose map could not be loaded: said by onError, asked again by retry() only
    const chunks = new Map(); // "cx,cy" → { canvas, used }
    let view = { scale: 0.05, x: 0, y: 0 }, size = [0, 0], minScale = 0.01;
    let selected = null, selectedRoom = null, hover = null, mark = "", dirty = false, fitted = false, frame = 0, keyboard = false;
    let start = null; // a room to open on, once its region is there
    let progress = null; // the player's own, from the game (setProgress): { visited: Set, done: Set, room, at }
    const show = { creatures: true, tresors: true, eclats: true, decor: true, noms: true };

    const toScreen = (x, y) => [(x - view.x) * view.scale, (y - view.y) * view.scale];
    const toWorld = (px, py) => [view.x + px / view.scale, view.y + py / view.scale];
    const viewRect = () => [view.x, view.y, size[0] / view.scale, size[1] / view.scale];
    const touches = (r, v) => r[0] < v[0] + v[2] && v[0] < r[0] + r[2] && r[1] < v[1] + v[3] && v[1] < r[1] + r[3];
    const allRooms = () => [...loaded.values()].flatMap((d) => d.rooms);
    function invalidate() {
        if (dirty) return;
        dirty = true;
        requestAnimationFrame(draw);
    }

    // ---- regions: asked when the view reaches them
    function need(id) {
        if (asked.has(id)) return;
        asked.add(id);
        load(id).then(({ map, rooms }) => {
            // Its ground on a grid of tiles: the material of each cell, and whether its top is dressed.
            let x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity;
            for (const s of map.solids) [x0, y0, x1, y1] = [Math.min(x0, Math.floor(s[0] / TILE)), Math.min(y0, Math.floor(s[1] / TILE)), Math.max(x1, Math.ceil((s[0] + s[2]) / TILE)), Math.max(y1, Math.ceil((s[1] + s[3]) / TILE))];
            const grid = map.solids.length ? { x0, y0, w: x1 - x0, h: y1 - y0, mat: new Uint8Array((x1 - x0) * (y1 - y0)), deco: new Uint8Array((x1 - x0) * (y1 - y0)) } : null;
            for (const s of map.solids) {
                const m = materials.includes(map.materials[s[4]]) ? materials.indexOf(map.materials[s[4]]) + 1 : materials.push(map.materials[s[4]]);
                for (let ty = Math.floor(s[1] / TILE); ty < Math.ceil((s[1] + s[3]) / TILE); ty++)
                    for (let tx = Math.floor(s[0] / TILE); tx < Math.ceil((s[0] + s[2]) / TILE); tx++) {
                        grid.mat[(ty - y0) * grid.w + tx - x0] = m;
                        grid.deco[(ty - y0) * grid.w + tx - x0] = s[5];
                    }
            }
            loaded.set(id, { map, rooms, grid });
            chunks.clear(); // the ground of a neighbour changes the edges of the squares already baked
            if (start) open_(start);
            invalidate();
        }, (e) => {
            // A failure is SAID (the page offers « Réessayer »); nothing is asked again behind the reader's back.
            failed.add(id);
            onError(id, e);
            invalidate();
        });
    }
    const materials = []; // the materials met, by their number on the grids (1…)
    const cell = (key) => (tx, ty) => {
        for (const d of loaded.values()) {
            const q = d.grid;
            if (q && tx >= q.x0 && ty >= q.y0 && tx < q.x0 + q.w && ty < q.y0 + q.h) {
                const v = q[key][(ty - q.y0) * q.w + tx - q.x0];
                if (v) return v;
            }
        }
        return 0;
    };
    const matAt = cell("mat"), decoAt = cell("deco");

    // ---- the ground: baked by squares, as the game does
    function bake(cx, cy, res) {
        const c = document.createElement("canvas");
        c.width = CHUNK * res;
        c.height = (CHUNK + MARGIN) * res;
        const k = c.getContext("2d");
        k.scale(res, res);
        const tx0 = (cx * CHUNK) / TILE, ty0 = (cy * CHUNK) / TILE, n = CHUNK / TILE;
        let any = false;
        const later = [];
        // The row under the square too: its top decoration reaches up into this one.
        for (let ty = ty0; ty <= ty0 + n; ty++)
            for (let tx = tx0; tx < tx0 + n; tx++) {
                const m = matAt(tx, ty);
                const a = m && art.ART["tiles/" + materials[m - 1]], ts = m && art.TILES[materials[m - 1]];
                if (!a || !ts) continue;
                for (const [col, row, dy] of omTiles(matAt, decoAt, ts, tx, ty)) {
                    if (ty === ty0 + n && !dy) continue;
                    const args = [atlas, a[0] + col * ts.tileSize, a[1] + row * ts.tileSize, ts.tileSize, ts.tileSize, (tx - tx0) * TILE, (ty - ty0) * TILE + MARGIN + dy, TILE, TILE];
                    if (dy) later.push(args);
                    else k.drawImage(...args);
                    any = true;
                }
            }
        for (const args of later) k.drawImage(...args);
        return any ? c : null;
    }

    /** One of the atlas' pictures drawn in a rectangle of the world (already in screen units by the transform). */
    function picture(key, x, y, w, hh, flip = false) {
        const a = art.ART[key];
        if (!a) return false;
        if (flip) {
            g.save();
            g.translate(x + w, y);
            g.scale(-1, 1);
            g.drawImage(atlas, a[0], a[1], a[2], a[3], 0, 0, w, hh);
            g.restore();
        } else g.drawImage(atlas, a[0], a[1], a[2], a[3], x, y, w, hh);
        return true;
    }
    /** A picture with a pivot, standing on (or centred in) the thing's own rectangle, at its own size. */
    function standing(key, r, onFeet = null, flip = false) {
        const a = art.ART[key];
        if (!a) return false;
        const feet = onFeet ?? a[5] >= a[3] - 1;
        const x = r[0] + r[2] / 2, y = feet ? r[1] + r[3] - a[5] : r[1] + r[3] / 2 - a[5];
        if (flip) {
            g.save();
            g.translate(x, y);
            g.scale(-1, 1);
            g.drawImage(atlas, a[0], a[1], a[2], a[3], -a[4], 0, a[2], a[3]);
            g.restore();
        } else g.drawImage(atlas, a[0], a[1], a[2], a[3], x - a[4], y, a[2], a[3]);
        return true;
    }
    /** Crystal spikes, as the game lays them (HazardEntities.cpp): one of two tiles every 16 px, on the rectangle's floor. */
    function spikes(r) {
        const a = art.ART.pics;
        if (!a) return false;
        const n = Math.max(1, Math.round(r[2] / 16));
        for (let i = 0; i < n; i++) g.drawImage(atlas, a[0] + ((i * 7 + Math.trunc(r[0])) % 2) * 16, a[1], 16, 16, r[0] + i * 16, r[1] + r[3] - 16, 16, 16);
        return true;
    }
    /** A wall a power opens, as the game paves it (PowerGateEntity::render): from the top, the last tile cut. No picture of it on the sheet: false. */
    function wall(r, id) {
        const a = art.ART["mur/" + id];
        if (!a) return false;
        for (let y = r[1]; y < r[1] + r[3] - 1; y += a[3]) {
            const hh = Math.min(a[3], r[1] + r[3] - y);
            for (let x = r[0]; x < r[0] + r[2] - 1; x += a[2]) {
                const w = Math.min(a[2], r[0] + r[2] - x);
                g.drawImage(atlas, a[0], a[1] + a[3] - hh, w, hh, x, y, w, hh);
            }
        }
        return true;
    }
    /** A 16-px picture repeated along a rectangle (pics, a wall of crystal, a platform in three slices). */
    function tiled(key, r, step, slices = false) {
        const a = art.ART[key];
        if (!a) return false;
        const nx = Math.max(1, Math.round(r[2] / step)), ny = slices ? 1 : Math.max(1, Math.round(r[3] / Math.min(step, a[3])));
        for (let j = 0; j < ny; j++)
            for (let i = 0; i < nx; i++) {
                const col = slices ? (nx === 1 ? 1 : i === 0 ? 0 : i === nx - 1 ? 2 : 1) : 0;
                g.drawImage(atlas, a[0] + col * step, a[1], step, Math.min(a[3], step), r[0] + i * step, slices ? r[1] : r[1] + r[3] - (ny - j) * Math.min(a[3], step), step, Math.min(a[3], step));
            }
        return true;
    }

    // Les passages cachés: a hidden room (« cachee ») is the player's to find — drawn only on « Ma progression », once
    // entered; before, neither it nor anything in it (a secret wall into it included) is on the map.
    let unseenKey = null, unseenIds = new Set();
    const unseen = () => {
        const key = loaded.size + ":" + (progress ? progress.visited.size : -1);
        if (key !== unseenKey) {
            unseenKey = key;
            unseenIds = new Set(allRooms().filter((r) => r.kind === "cachee" && !progress?.visited.has(r.id)).map((r) => r.id));
        }
        return unseenIds;
    };
    const secretOf = (o) => (o.room && unseen().has(o.room)) || (o.rooms ?? []).some((id) => unseen().has(id));
    const shownRooms = () => allRooms().filter((r) => !unseen().has(r.id));
    const shownThing = (o) =>
        secretOf(o) ? false
        : o.t === "enemy" ? show.creatures
        : o.t === "shard" || o.t === "health_orb" ? show.eclats
        : o.t === "om_coffre" || o.t === "om_objet" || o.t === "heart_container" ? show.tresors
        : true;

    function drawThing(o) {
        const r = o.r;
        if (o.t === "enemy") return standing("creature/" + o.id, r, true, !!o.left) || dot(r, "#ff6b6b"); // its pivot on the floor of its box, as the game
        if (o.t === "om_coffre") return standing("coffre/" + o.kind, r) || dot(r, PLAN.om_coffre);
        if (o.t === "om_marchand") return standing("boutique/" + o.id, r) || dot(r, PLAN.om_marchand);
        if (o.t === "checkpoint") return standing("balise", r);
        if (o.t === "power_unlock") return standing("tablette/" + o.id, r) || dot(r, PLAN.power_unlock);
        if (o.t === "shard") return standing("eclat", r);
        if (o.t === "health_orb") return standing("orbe", r);
        if (o.t === "heart_container") return standing("coeur", r);
        if (o.t === "bounce_pad") return standing("rebond", r);
        if (o.t === "player_start") return standing("depart", r);
        if (o.t === "spikes") return spikes(r);
        if (o.t === "power_gate" && wall(r, o.id)) return true;
        if (o.t === "sign") return standing("panneau", r, true);
        if (o.t === "moving_platform") {
            // Where it goes: a dotted line to its other end.
            g.strokeStyle = "rgba(230,238,251,.45)";
            g.lineWidth = 1;
            g.setLineDash([3, 4]);
            g.strokeRect(r[0] + o.dx + 0.5, r[1] + o.dy + 0.5, r[2] - 1, r[3] - 1);
            g.beginPath();
            g.moveTo(r[0] + r[2] / 2, r[1] + r[3] / 2);
            g.lineTo(r[0] + r[2] / 2 + o.dx, r[1] + r[3] / 2 + o.dy);
            g.stroke();
            g.setLineDash([]);
            return tiled("plateforme", r, 16, true);
        }
        if (o.t === "om_objet") {
            if (standing("objet/" + o.id, r)) return true; // the object's own picture
            g.fillStyle = PLAN.om_objet;
            g.strokeStyle = "#0b1022";
            g.lineWidth = 1;
            g.beginPath();
            g.moveTo(r[0] + r[2] / 2, r[1]);
            g.lineTo(r[0] + r[2], r[1] + r[3] / 2);
            g.lineTo(r[0] + r[2] / 2, r[1] + r[3]);
            g.lineTo(r[0], r[1] + r[3] / 2);
            g.closePath();
            g.fill();
            g.stroke();
            return true;
        }
        if (FRAMES[o.t]) {
            // A dashed frame: over the rock of a secret wall, for a wall of power without a picture, for a door (open,
            // the game draws nothing of it).
            g.strokeStyle = FRAMES[o.t];
            g.lineWidth = 1.5;
            g.setLineDash([5, 4]);
            g.strokeRect(r[0] + 0.75, r[1] + 0.75, r[2] - 1.5, r[3] - 1.5);
            g.setLineDash([]);
            if (o.mouth) {
                g.fillStyle = PLAN.passage;
                g.beginPath();
                g.arc(o.mouth[0], o.mouth[1] - 6, 3.5, 0, Math.PI * 2);
                g.fill();
            }
            return true;
        }
        return false;
    }
    function dot(r, color) {
        g.fillStyle = color;
        g.beginPath();
        g.arc(r[0] + r[2] / 2, r[1] + r[3] / 2, Math.max(4, Math.min(r[2], r[3]) / 2), 0, Math.PI * 2);
        g.fill();
        return true;
    }

    /** The text cut to fit `width` (with « … »), or "" when not even two letters fit. */
    function fit(text, width) {
        if (g.measureText(text).width <= width) return text;
        let n = text.length;
        while (n > 2 && g.measureText(text.slice(0, n) + "…").width > width) n--;
        return n > 2 ? text.slice(0, n) + "…" : "";
    }
    /** A text on its dark plate, in screen units, kept inside the canvas. */
    function plate(text, x, y, color = "#e6eefb", measure = false) {
        g.font = FONT;
        const label_ = fit(text, size[0] - 24);
        if (!label_) return null;
        const w = g.measureText(label_).width + 12;
        const px = Math.max(4, Math.min(size[0] - w - 4, x)), py = Math.max(4, Math.min(size[1] - 24, y));
        if (measure) return [px, py, w, 20];
        g.fillStyle = "rgba(7,10,22,.94)";
        g.fillRect(px, py, w, 20);
        g.fillStyle = color;
        g.textBaseline = "middle";
        g.fillText(label_, px + 6, py + 10.5);
    }

    /** The decor of one layer (0: behind the ground, 1: in front of everything). */
    function decor(here, vr, front) {
        for (const d of here)
            for (const o of d.map.decor) {
                if ((o[7] ?? 0) !== front || !touches(o, vr)) continue;
                g.globalAlpha = o[5] / 100;
                picture("decor/" + d.map.sprites[o[4]], o[0], o[1], o[2], o[3], !!o[6]);
            }
        g.globalAlpha = 1;
    }
    /** What the plan (seen from afar) draws of the things: only those answer the pointer there. */
    const planColor = (o) => (o.t === "enemy" ? (o.boss ? PLAN_BOSS : null) : PLAN[o.t]);
    const reachable = () => [...loaded.values()].flatMap((d) => d.map.things).filter((o) => shownThing(o) && (view.scale >= DETAIL || planColor(o)));

    function draw() {
        dirty = false;
        if (!size[0] || !canvas.isConnected) return; // the page was left: nothing more is drawn or asked
        frame++;
        const ratio = canvas.width / size[0];
        const s = view.scale, vr = viewRect(), detail = s >= DETAIL && atlas.complete && atlas.naturalWidth > 0;
        g.setTransform(ratio, 0, 0, ratio, 0, 0);
        g.fillStyle = index.world.background || "#07110f";
        g.fillRect(0, 0, size[0], size[1]);
        for (const region of open) if (touches(region.bounds, vr)) need(region.id);
        const here = [...loaded.values()];
        // World units from here on: one transform, whole pixels of the game when the scale is a whole number.
        g.setTransform(ratio * s, 0, 0, ratio * s, -view.x * s * ratio, -view.y * s * ratio);
        g.imageSmoothingEnabled = s < 1;

        // The rooms' own air, a shade lighter than the rock's night: the plan reads at any zoom.
        for (const d of here)
            for (const room of d.rooms) {
                if (!touches(room.rect, vr) || unseen().has(room.id)) continue;
                g.globalAlpha = detail ? 0.1 : 0.2;
                g.fillStyle = colorOf.get(room.region);
                g.fillRect(...room.rect);
            }
        g.globalAlpha = 1;
        if (detail) {
            if (show.decor) {
                g.globalCompositeOperation = "lighter";
                for (const d of here)
                    for (const l of d.map.lights) {
                        if (!touches([l[0] - l[2], l[1] - l[2], 2 * l[2], 2 * l[2]], vr)) continue;
                        const glow = g.createRadialGradient(l[0], l[1], 0, l[0], l[1], l[2]);
                        glow.addColorStop(0, l[3] + "38");
                        glow.addColorStop(1, l[3] + "00");
                        g.fillStyle = glow;
                        g.fillRect(l[0] - l[2], l[1] - l[2], 2 * l[2], 2 * l[2]);
                    }
                g.globalCompositeOperation = "source-over";
                decor(here, vr, 0);
            }
            // The ground: the squares the view shows, a few baked per frame (the others at the next ones).
            // Seen from afar, a square is baked at half its size: four times less memory, no visible loss.
            const res = s >= 0.5 ? 1 : 0.5;
            let baked = 0, waiting = false;
            const cx0 = Math.floor(vr[0] / CHUNK), cy0 = Math.floor(vr[1] / CHUNK), cx1 = Math.floor((vr[0] + vr[2]) / CHUNK), cy1 = Math.floor((vr[1] + vr[3]) / CHUNK);
            for (let cy = cy0; cy <= cy1; cy++)
                for (let cx = cx0; cx <= cx1; cx++) {
                    const key = cx + "," + cy + "," + res;
                    let c = chunks.get(key);
                    if (!c) {
                        if (baked >= 6) {
                            waiting = true;
                            continue;
                        }
                        baked++;
                        chunks.set(key, (c = { canvas: bake(cx, cy, res), used: frame }));
                    }
                    c.used = frame;
                    if (c.canvas) g.drawImage(c.canvas, cx * CHUNK, cy * CHUNK - MARGIN, CHUNK, CHUNK + MARGIN);
                }
            if (waiting) invalidate();
            // Far squares are let go: the memory of the page stays that of a screen, whatever the world's size.
            const keep = (cx1 - cx0 + 1) * (cy1 - cy0 + 1) * 2 + 12;
            if (chunks.size > keep) for (const [key, c] of [...chunks].sort((a, b) => a[1].used - b[1].used).slice(0, chunks.size - keep)) if (c.used !== frame) chunks.delete(key);
            for (const d of here)
                for (const p of d.map.plats) {
                    if (!touches(p, vr)) continue;
                    tiled("plat/" + d.map.styles[p[4]], p, 16, true);
                }
            for (const d of here)
                for (const o of d.map.things) {
                    if (!shownThing(o) || !touches([o.r[0] - 48, o.r[1] - 72, o.r[2] + 96, o.r[3] + 96], vr)) continue;
                    g.globalAlpha = o.hidden ? 0.5 : 1; // not there when one arrives
                    drawThing(o);
                }
            g.globalAlpha = 1;
            if (show.decor) decor(here, vr, 1); // the front decor: over the ground and the things, as in the game
        } else {
            // The plan: the rock in its material's colour, the branches as lines, what matters most as dots.
            for (const d of here) {
                g.globalAlpha = 0.6;
                for (const q of d.map.solids) {
                    if (!touches(q, vr)) continue;
                    g.fillStyle = art.TILES[d.map.materials[q[4]]]?.mapColor ?? "#55607a";
                    g.fillRect(q[0], q[1], q[2], q[3]);
                }
                g.globalAlpha = 1;
                g.fillStyle = "#8a7a5c";
                if (s > 0.12) for (const p of d.map.plats) if (touches(p, vr)) g.fillRect(p[0], p[1], p[2], Math.max(4, 1.5 / s));
                for (const o of d.map.things) {
                    const color = planColor(o);
                    if (!color || !shownThing(o) || !touches(o.r, vr)) continue;
                    if (o.t === "passage" || o.t === "power_gate") {
                        g.fillStyle = color;
                        g.globalAlpha = 0.7;
                        g.fillRect(...o.r);
                        g.globalAlpha = 1;
                        continue;
                    }
                    g.fillStyle = color;
                    g.beginPath();
                    g.arc(o.r[0] + o.r[2] / 2, o.r[1] + o.r[3] / 2, Math.max(o.boss ? 5 : 3.5, 3) / s, 0, Math.PI * 2);
                    g.fill();
                }
            }
        }

        // Screen units again: outlines, rings and names keep their size at any zoom.
        g.setTransform(ratio, 0, 0, ratio, 0, 0);
        g.imageSmoothingEnabled = true;
        const box = (r, pad = 0) => {
            const [x, y] = toScreen(r[0], r[1]);
            return [x - pad, y - pad, r[2] * s + 2 * pad, r[3] * s + 2 * pad];
        };
        // The plates that come last (the pointer's tip, « loading ») keep their place: a room's name they would
        // cover is not written.
        const loading = open.some((r) => touches(r.bounds, vr) && !loaded.has(r.id) && !failed.has(r.id));
        const hb = hover && box(hover.r, 4);
        const taken = [hover && plate(label(hover), hb[0], hb[1] - 26 < 4 ? hb[1] + hb[3] + 6 : hb[1] - 26, "", true), loading && plate(t("Chargement de la carte…"), 8, size[1] - 28, "", true)].filter(Boolean);
        for (const d of here)
            for (const room of d.rooms) {
                if (!touches(room.rect, vr) || unseen().has(room.id)) continue;
                const b = box(room.rect);
                const done = progress?.done.has(room.id);
                if (progress && !progress.visited.has(room.id)) {
                    // « Ma progression »: a room never entered stays in the dark.
                    g.fillStyle = "rgba(2, 5, 4, 0.62)";
                    g.fillRect(...b);
                }
                g.strokeStyle = done ? DONE : colorOf.get(room.region);
                g.globalAlpha = done ? 0.9 : room.kind === "cachee" ? 0.75 : 0.35;
                g.lineWidth = done ? 2 : 1;
                g.setLineDash(room.kind === "cachee" ? [6, 5] : []);
                g.strokeRect(b[0] + 0.5, b[1] + 0.5, b[2] - 1, b[3] - 1);
                g.setLineDash([]);
                g.globalAlpha = 1;
                if (show.noms && b[2] > 96 && b[3] > 44) {
                    g.font = FONT;
                    const name = fit(loc(room), b[2] - 20);
                    if (name) {
                        const w = g.measureText(name).width + 12;
                        const x = Math.max(b[0] + 4, Math.min(b[0] + b[2] - w - 4, 4)), y = Math.max(b[1] + 4, Math.min(b[1] + b[3] - 24, 4));
                        if (taken.some((q) => touches([x - 2, y - 2, w + 4, 24], q))) continue;
                        g.fillStyle = "rgba(7,10,22,.78)";
                        g.fillRect(x, y, w, 20);
                        g.fillStyle = "#e6eefb";
                        g.textBaseline = "middle";
                        g.fillText(name, x + 6, y + 10.5);
                    }
                }
            }
        if (mark && MAP_MARKS[mark]) {
            g.strokeStyle = "#ffd36b";
            g.lineWidth = 2.5;
            for (const d of here)
                for (const o of d.map.things) {
                    if (!MAP_MARKS[mark](o) || !shownThing(o) || !touches(o.r, vr)) continue;
                    const b = box(o.r);
                    g.beginPath();
                    g.arc(b[0] + b[2] / 2, b[1] + b[3] / 2, Math.max(11, Math.hypot(b[2], b[3]) / 2 + 5), 0, Math.PI * 2);
                    g.stroke();
                }
        }
        const nova = progress?.room && progress.at && allRooms().find((r) => r.id === progress.room);
        if (nova) {
            // Where Nova was when the game last said: a dot in the room, ringed so it reads on any ground.
            const [x, y] = toScreen(nova.rect[0] + progress.at[0] * nova.rect[2], nova.rect[1] + progress.at[1] * nova.rect[3]);
            g.beginPath();
            g.arc(x, y, 7, 0, Math.PI * 2);
            g.fillStyle = NOVA;
            g.fill();
            g.lineWidth = 2.5;
            g.strokeStyle = "#ffffff";
            g.stroke();
        }
        if (selectedRoom) {
            g.strokeStyle = ACCENT;
            g.lineWidth = 2;
            const b = box(selectedRoom.rect);
            g.strokeRect(b[0] + 1, b[1] + 1, b[2] - 2, b[3] - 2);
        }
        for (const [o, color] of [[hover, "#ffffff"], [selected, ACCENT]]) {
            if (!o) continue;
            g.strokeStyle = color;
            g.lineWidth = 2;
            g.strokeRect(...box(o.r, 4));
        }
        if (hover) plate(label(hover), hb[0], hb[1] - 26 < 4 ? hb[1] + hb[3] + 6 : hb[1] - 26);
        if (keyboard) {
            // The cross of the keyboard: Enter chooses what lies under it.
            const [cx, cy] = [Math.round(size[0] / 2) + 0.5, Math.round(size[1] / 2) + 0.5];
            g.strokeStyle = "#ffffff";
            g.lineWidth = 1.5;
            g.beginPath();
            g.moveTo(cx - 10, cy);
            g.lineTo(cx - 3, cy);
            g.moveTo(cx + 3, cy);
            g.lineTo(cx + 10, cy);
            g.moveTo(cx, cy - 10);
            g.lineTo(cx, cy - 3);
            g.moveTo(cx, cy + 3);
            g.lineTo(cx, cy + 10);
            g.stroke();
        }
        if (loading) plate(t("Chargement de la carte…"), 8, size[1] - 28, "#9fb0cc");
    }

    // ---- the view
    function resize() {
        const w = canvas.clientWidth, hh = canvas.clientHeight;
        if (!w || !hh) return;
        const ratio = window.devicePixelRatio || 1;
        canvas.width = Math.round(w * ratio);
        canvas.height = Math.round(hh * ratio);
        size = [w, hh];
        minScale = omFitView(worldRect, size, 16).scale * 0.8;
        if (!fitted) {
            fitted = true;
            view = omFitView(worldRect, size, 16);
            if (start) open_(start);
        }
        dirty = false;
        invalidate();
    }
    function set(v) {
        view = omClampView(v, worldRect, size);
        invalidate();
    }
    // A visitor's own gesture: the room the address asked for no longer takes the view when its region arrives.
    const zoom = (factor, px = size[0] / 2, py = size[1] / 2) => ((start = null), set(omZoomAt(view, factor, px, py, minScale, MAX_SCALE)));
    const fitAll = () => ((start = null), set(omFitView(worldRect, size, 16)));
    /** The view on a rectangle of the world: all of it, with air around, never closer than the game shows it. */
    function goTo(rect, most = 1.5) {
        if (!size[0]) return;
        const v = omFitView(rect, size, 28);
        const scale = Math.max(minScale, DETAIL * 1.1, Math.min(most, v.scale)); // close enough to see the world itself
        set({ scale, x: rect[0] + rect[2] / 2 - size[0] / scale / 2, y: rect[1] + rect[3] / 2 - size[1] / scale / 2 });
    }
    /** Opens on a room (the address' own): asks for its region, then shows it. */
    function open_(want) {
        const d = loaded.get(want.region);
        if (!d) return need(want.region);
        const room = d.rooms.find((r) => r.id === want.id);
        start = null;
        if (!room || !size[0]) return void (start = room && !size[0] ? want : null);
        selectedRoom = room;
        selected = null;
        goTo(room.rect);
        onPick(null, room, false);
    }
    function pick(px, py) {
        const [x, y] = toWorld(px, py);
        start = null;
        const thing = omThingAt(reachable(), x, y, 7 / view.scale);
        const room = (thing?.room && allRooms().find((r) => r.id === thing.room)) || omRoomAt(shownRooms(), x, y);
        selected = thing;
        selectedRoom = room;
        invalidate();
        onPick(thing, room, true);
    }

    // ---- pointers: one drags, two pinch; a press that did not move is a click
    const pointers = new Map();
    let moved = 0, pinch = 0;
    const local = (e) => {
        const r = canvas.getBoundingClientRect();
        return [e.clientX - r.left, e.clientY - r.top];
    };
    canvas.addEventListener("pointerdown", (e) => {
        if (e.pointerType === "mouse" && e.button !== 0) return; // the left button only: the others keep their own use
        canvas.setPointerCapture(e.pointerId);
        pointers.set(e.pointerId, local(e));
        moved = pointers.size > 1 ? 100 : 0; // two fingers are never a click
        keyboard = false;
        if (pointers.size === 2) {
            const [a, b] = [...pointers.values()];
            pinch = Math.hypot(a[0] - b[0], a[1] - b[1]);
        }
    });
    canvas.addEventListener("pointermove", (e) => {
        const now = local(e);
        const before = pointers.get(e.pointerId);
        if (!before) {
            // Nothing pressed: what lies under the pointer answers (a frame, its name, a hand).
            const [x, y] = toWorld(now[0], now[1]);
            const o = omThingAt(reachable(), x, y, 5 / view.scale);
            if (o !== hover) {
                hover = o;
                canvas.classList.toggle("om-hand", !!o);
                invalidate();
            }
            return;
        }
        pointers.set(e.pointerId, now);
        if (pointers.size === 1) {
            moved += Math.abs(now[0] - before[0]) + Math.abs(now[1] - before[1]);
            if (moved >= 6) start = null;
            set({ ...view, x: view.x - (now[0] - before[0]) / view.scale, y: view.y - (now[1] - before[1]) / view.scale });
        } else if (pointers.size === 2) {
            const [a, b] = [...pointers.values()];
            const d = Math.hypot(a[0] - b[0], a[1] - b[1]);
            if (pinch > 0 && d > 0) zoom(d / pinch, (a[0] + b[0]) / 2, (a[1] + b[1]) / 2);
            pinch = d;
            moved += 10;
        }
    });
    const release = (e) => {
        const at = pointers.get(e.pointerId);
        pointers.delete(e.pointerId);
        if (e.type === "pointerup" && at && moved < 6 && pointers.size === 0) pick(at[0], at[1]);
    };
    canvas.addEventListener("pointerup", release);
    canvas.addEventListener("pointercancel", release);
    canvas.addEventListener("pointerleave", () => {
        if (hover) {
            hover = null;
            invalidate();
        }
    });
    canvas.addEventListener("wheel", (e) => {
        e.preventDefault();
        const [px, py] = local(e);
        zoom(Math.exp(-e.deltaY * (e.deltaMode === 1 ? 0.05 : 0.0015)), px, py);
    }, { passive: false });
    canvas.addEventListener("keydown", (e) => {
        if (e.ctrlKey || e.metaKey || e.altKey) return; // the browser's own keys (Ctrl+F…) are never taken
        const dir = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] }[e.key];
        const step = (e.shiftKey ? 320 : 96) / view.scale;
        if (dir) ((start = null), set({ ...view, x: view.x + dir[0] * step, y: view.y + dir[1] * step }));
        else if (e.key === "+" || e.key === "=") zoom(1.3);
        else if (e.key === "-") zoom(1 / 1.3);
        else if (e.key === "0") fitAll();
        else if (e.key === "Enter" || e.key === " ") pick(size[0] / 2, size[1] / 2);
        else return;
        keyboard = true;
        e.preventDefault();
        invalidate();
    });
    canvas.addEventListener("blur", () => {
        keyboard = false;
        invalidate();
    });
    new ResizeObserver(resize).observe(canvas);

    return {
        el: canvas,
        zoom,
        fitAll,
        /** Shows a room, or a thing of the map, and marks it. */
        show(thing, room) {
            selected = thing;
            selectedRoom = room;
            if (thing) goTo([thing.r[0] - 160, thing.r[1] - 120, thing.r[2] + 320, thing.r[3] + 240], 2);
            else if (room) goTo(room.rect);
            invalidate();
        },
        open: (want) => ((start = want), open_(want)),
        /** Asks again for the regions that failed. */
        retry() {
            for (const id of failed) asked.delete(id);
            failed.clear();
            invalidate();
        },
        setMark(key) {
            mark = key;
            invalidate();
        },
        setShown(key, on) {
            show[key] = on;
            if (hover && !shownThing(hover)) hover = null;
            invalidate();
        },
        shown: (key) => show[key],
        /** « Ma progression »: the rooms entered and done, and where Nova is (null: the plain map). */
        setProgress(p) {
            progress = p && { visited: new Set(p.visited), done: new Set(p.done), room: p.room, at: p.at };
            unseenKey = null; // the hidden rooms entered: shown from now on
            invalidate();
        },
        /** The things of a room, once its region is loaded: a wall or a passage between two rooms is in both. */
        thingsOf: (room) => [...loaded.values()].flatMap((d) => d.map.things.filter((o) => (o.rooms ? o.rooms.includes(room.id) : o.room === room.id))),
    };
}
