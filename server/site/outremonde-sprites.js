// The animated sprites of the wiki of L'Outremonde (docs/online/WIKI_OUTREMONDE.md, « Sprites animés »): where movement
// explains something — a creature that walks, flies or strikes, a guardian's attacks, a form of Nova at work, a mount
// ridden, a power, a mechanic of a room — the page plays the game's own clips, cut from its sheets by
// tools/site/outremonde_art.py (outremonde-anims*.js). Pixels stay sharp (whole pixels, never smoothed).
//
// Comfort: with « prefers-reduced-motion » a sprite shows one still frame; a sprite off the screen does not play
// (IntersectionObserver); ONE requestAnimationFrame loop plays every sprite of the page, and only while one is seen.

import { h } from "./dom.js";

let index = null; // {CLIPS, SPRITES, SHEETS} once loaded
const loaded = new Map(); // a part ("", "creatures", "gardiens") → the promise of its sheets
const images = new Map(); // a sheet → its Image (decoded once, when a sprite needs it)
const all = new Set(); // every sprite made, until it leaves the page
const byCanvas = new WeakMap(); // its canvas → a sprite
const seen = new Set(); // the sprites on the screen
const reduced = typeof matchMedia === "function" ? matchMedia("(prefers-reduced-motion: reduce)") : null;
let observer = null;
let raf = 0;

/**
 * Loads the clips, and the sheets of `parts` ("creatures": the creatures but the guardians, "gardiens": the guardians);
 * resolves once they are there. A failure leaves the page with its still pictures (omSprite answers null).
 */
export async function omSprites(...parts) {
    const want = ["", ...parts];
    await Promise.all(
        want.map((p) => {
            if (!loaded.has(p)) {
                const load = p === "" ? import("./outremonde-anims.js") : p === "creatures" ? import("./outremonde-anims-creatures.js") : import("./outremonde-anims-gardiens.js");
                loaded.set(
                    p,
                    load.then(
                        (m) => {
                            if (p === "") index = { CLIPS: m.CLIPS, SPRITES: m.SPRITES, SHEETS: { ...m.SHEETS, ...(index?.SHEETS ?? {}) } };
                            else if (index) Object.assign(index.SHEETS, m.SHEETS);
                            else index = { CLIPS: {}, SPRITES: {}, SHEETS: { ...m.SHEETS } };
                            return m;
                        },
                        () => loaded.delete(p),
                    ),
                );
            }
            return loaded.get(p);
        }),
    );
}

/** What the sprites know of a thing: SPRITES["creature/<id>"] ({move, atk, ride, rideKind}), "forme/<id>", "pouvoir/<id>", "meca/<type>". */
export const omSpriteOf = (key) => index?.SPRITES[key] ?? null;

/** The part of the sheets a creature's sprites are in. */
export const omSpritePart = (creature) => (creature?.guardian ? "gardiens" : "creatures");

/**
 * A canvas playing clip `key`, at most `max` CSS pixels on its longer side (enlarged by whole pixels when it is
 * smaller, reduced without smoothing when it is larger), or null when the clip (or its sheet) is not there.
 * `label`: what a screen reader says of it (else it is hidden from them: the text beside it says it).
 */
export function omSprite(key, { max = 48, label = "", scale = 0 } = {}) {
    const clip = index?.CLIPS[key];
    const src = clip && index.SHEETS[clip[0]];
    if (!src) return null;
    const [, w, hh, frames] = clip;
    const big = Math.max(w, hh);
    const k = scale || (big <= max ? Math.max(1, Math.floor(max / big)) : max / big);
    const canvas = h("canvas", { width: w, height: hh, class: "om-ico om-sprite", ...(label ? { role: "img", "aria-label": label } : { "aria-hidden": "true" }) });
    canvas.style.width = `${Math.max(1, Math.round(w * k))}px`;
    canvas.style.height = `${Math.max(1, Math.round(hh * k))}px`;
    const total = frames.reduce((s, f) => s + f[4], 0);
    // Still: the first frame of a move, the blow of an attack (after its one frame of warning).
    const still = key.includes("+") && frames.length > 1 ? 1 : 0;
    const s = { canvas, clip, src, total, still, shown: -1, start: performance.now() };
    sweep();
    all.add(s);
    byCanvas.set(canvas, s);
    observe(s);
    draw(s, reduced?.matches ? still : 0);
    return canvas;
}

/** The scale (whole pixels) that fits clip `key` in `max` px: sprites shown together at one scale keep their sizes. */
export function omScale(key, max) {
    const clip = index?.CLIPS[key];
    return clip ? Math.max(1, Math.floor(max / Math.max(clip[1], clip[2]))) : 1;
}

/** A sprite and its caption under it (a figure of fixed width, its text wrapped inside it). */
export function omFigure(key, caption, { max = 64, scale = 0 } = {}) {
    const c = omSprite(key, { max, scale, label: typeof caption === "string" ? caption : "" });
    if (!c) return null;
    return h("figure", { class: "om-fig" }, h("div", { class: "om-fig-pic", style: `min-height:${max}px` }, c), h("figcaption", {}, caption));
}

function image(src) {
    let img = images.get(src);
    if (!img) {
        img = new Image();
        img.onload = () => {
            for (const s of all) if (s.src === src) draw(s, s.shown < 0 ? 0 : s.shown, true);
        };
        img.src = src;
        images.set(src, img);
    }
    return img;
}

function draw(s, i, again = false) {
    if (s.shown === i && !again) return;
    const img = image(s.src);
    if (!img.complete || !img.naturalWidth) return;
    s.shown = i;
    const g = s.canvas.getContext("2d");
    g.imageSmoothingEnabled = false;
    g.clearRect(0, 0, s.canvas.width, s.canvas.height);
    const [x, y, w, hh, , left = 0, top = 0] = s.clip[3][i];
    if (x >= 0) g.drawImage(img, x, y, w, hh, left, top, w, hh);
}

function frameAt(s, now) {
    let t = (now - s.start) % s.total;
    const frames = s.clip[3];
    for (let i = 0; i < frames.length; i++) {
        t -= frames[i][4];
        if (t < 0) return i;
    }
    return frames.length - 1;
}

function tick(now) {
    raf = 0;
    if (reduced?.matches) return;
    for (const s of seen) {
        if (!s.canvas.isConnected) {
            forget(s);
            continue;
        }
        draw(s, frameAt(s, now));
    }
    if (seen.size) raf = requestAnimationFrame(tick);
}

function kick() {
    if (!raf && seen.size && !reduced?.matches) raf = requestAnimationFrame(tick);
}

function observe(s) {
    if (typeof IntersectionObserver !== "function") {
        seen.add(s);
        kick();
        return;
    }
    observer ??= new IntersectionObserver(
        (entries) => {
            for (const e of entries) {
                const s = byCanvas.get(e.target);
                if (!s || !all.has(s)) continue;
                if (e.isIntersecting) seen.add(s);
                else seen.delete(s);
            }
            kick();
        },
        { rootMargin: "80px" },
    );
    observer.observe(s.canvas);
}

function forget(s) {
    all.delete(s);
    seen.delete(s);
    observer?.unobserve(s.canvas);
}

/** The sprites of a page left behind (the site rewrites its page): no longer watched. */
function sweep() {
    for (const s of all) if (!s.canvas.isConnected && performance.now() - s.start > 1000) forget(s);
}

// Reduced motion asked (or no longer): every sprite shows its still frame, or plays again.
reduced?.addEventListener?.("change", () => {
    for (const s of all) draw(s, reduced.matches ? s.still : frameAt(s, performance.now()));
    kick();
});
