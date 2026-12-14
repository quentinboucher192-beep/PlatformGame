// « Pour une IA d'images » (2.150, docs/online/SITE.md): GET /site/assets/template?path=… — the sheet of a PNG of
// the asset pack, a ZIP to give an image AI (or a person) with a prompt, so that what comes back fits the game:
//   original.png   the version the players see: the published revision when there is one (made on the current
//                  original), otherwise the pack's original;
//   gabarit.png    same size, transparent: the frame grid of the sheet, each used frame's anchor (the point the
//                  game puts on the entity's feet) and its ground line — only what the animation JSON of that sheet
//                  in the pack defines (frameWidth, frameHeight, pivot, the clips' row/start/count); a plain image
//                  (no animation) gets its outline only;
//   palette.png, palette.txt   « Couleurs de l'original »: the colours original.png really shows, quantised (32 at
//                  most), each with its share of the visible image (the game has no palette per planet);
//   fiche.md, fiche.en.md      the same sheet in French and in English: path, size, grid, animations, the rules,
//                  how to send the result back (the site or `cosmic-assets propose`) and a prompt ready to paste.
// A locked file (the simulation or the replays read it) has its sheet too; the fiche says it cannot be replaced.
// Nothing is stored: the ZIP is built for each request (rate-limited, RULES.siteTemplate).
//
// 2.151 (« Haute résolution »): `&scale=2|4` makes the sheet for a PNG 2 or 4 times the original's size, when this
// asset accepts that scale (pngCheck.ts allowedScales): original.png at that scale (a crisp enlargement of what the
// players see, or that image itself when it already has that scale, or the mean of each square when it is larger),
// gabarit.png drawn at that scale (each line, anchor and ground line as thick as one pixel of the original), and the
// fiche giving the target size, the cells, the anchor and the sizes accepted, all in pixels of that scale.

import { dispositionOf, loadCurrentPack, readRange, type LoadedPack, type PackAsset } from "./assetPack";
import { ApiError, Errors, log, type Ctx } from "./http";
import { colorsOf, encodePng, paletteOf, PngError, rescalePng, type ColorScan, type PaletteColor } from "./pngCodec";
import { SCALE_MAX_PIXELS, SCALE_MAX_SIDE, allowedScales, frNumber, isScale, pngHeader, type PngHeader } from "./pngCheck";
import { sha256Hex } from "./crypto";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";
import { writeStoredZip } from "./zip";

const PATH_MAX = 300;
/** An original larger than this is not read (the pack's largest sheets weigh a few MB). */
const ORIGINAL_MAX_BYTES = 32 * 1024 * 1024;
/** Pixels decoded at most for the palette (the pack's largest sheet: 3840 × 2560). */
const MAX_PIXELS = 16 * 1024 * 1024;
/** Animation JSON files read per sheet, and their size. */
const ANIMS_MAX = 16;
const ANIM_JSON_MAX = 1024 * 1024;
const CLIPS_MAX = 200;
const PALETTE_MAX = 32;

type Rgba = readonly [number, number, number, number];
const GRID: Rgba = [57, 240, 216, 190];
const GRID_UNUSED: Rgba = [57, 240, 216, 70];
const GROUND: Rgba = [255, 179, 71, 235];
const ANCHOR: Rgba = [255, 77, 109, 255];
const OUTLINE: Rgba = [57, 240, 216, 220];
const ANCHOR_ARM = 3;

// ------------------------------------------------------------------ the sheet's animation data

export interface TemplateClip {
    name: string;
    row: number;
    start: number;
    count: number;
    /** Frames per second, or null when the clip gives one duration per frame. */
    fps: number | null;
    /** Total length in seconds. */
    seconds: number;
    loop: boolean;
}

export interface TemplateAnim {
    path: string;
    frameWidth: number;
    frameHeight: number;
    /** The pivot the JSON defines; null when it defines none (the fiche says so, the gabarit draws none). */
    pivot: { x: number; y: number } | null;
    clips: TemplateClip[];
}

const isObj = (v: unknown): v is Record<string, unknown> => typeof v === "object" && v !== null && !Array.isArray(v);
const intIn = (v: unknown, min: number, max: number): number | null => (typeof v === "number" && Number.isInteger(v) && v >= min && v <= max ? v : null);
const finite = (v: unknown): v is number => typeof v === "number" && Number.isFinite(v);

/**
 * An animation JSON as the game reads it (engine/animation/Animation.cpp): frameWidth, frameHeight, pivot ([x, y]
 * or {x, y}), clips {name: {row, start, count, fps | durations, loop}} with the engine's defaults for a clip
 * (row 0, start 0, count 1, 10 fps, loop). null when the file is not such a JSON or does not give its frame size
 * (no grid is guessed).
 */
export function parseAnimation(path: string, text: string): TemplateAnim | null {
    let raw: unknown;
    try {
        raw = JSON.parse(text);
    } catch {
        return null;
    }
    if (!isObj(raw)) return null;
    const frameWidth = intIn(raw.frameWidth, 1, 4096);
    const frameHeight = intIn(raw.frameHeight, 1, 4096);
    if (frameWidth === null || frameHeight === null) return null;
    let pivot: TemplateAnim["pivot"] = null;
    const p = raw.pivot;
    if (Array.isArray(p) && p.length >= 2 && finite(p[0]) && finite(p[1])) pivot = { x: p[0], y: p[1] };
    else if (isObj(p) && finite(p.x) && finite(p.y)) pivot = { x: p.x, y: p.y };
    const clips: TemplateClip[] = [];
    if (isObj(raw.clips)) {
        for (const [name, c] of Object.entries(raw.clips).slice(0, CLIPS_MAX)) {
            if (!isObj(c) || name.length > 64) continue;
            const count = Math.max(1, intIn(c.count, 1, 10000) ?? 1);
            const fps = finite(c.fps) ? Math.max(0.1, c.fps) : 10;
            let seconds = count / fps;
            let perFrame = false;
            if (Array.isArray(c.durations)) {
                perFrame = true;
                seconds = 0;
                for (let i = 0; i < count; i++) {
                    const d = c.durations[i];
                    seconds += finite(d) ? Math.max(0.001, d) : 1 / fps;
                }
            }
            clips.push({
                name,
                row: intIn(c.row, 0, 100000) ?? 0,
                start: intIn(c.start, 0, 100000) ?? 0,
                count,
                fps: perFrame ? null : fps,
                seconds,
                loop: c.loop !== false,
            });
        }
    }
    return { path, frameWidth, frameHeight, pivot, clips };
}

/** The grid of the sheet: the animations drawn (those of the main one's frame size) and the others. */
export interface SheetPlan {
    width: number;
    height: number;
    /** null for a plain image (or when no animation's frame fits in the image). */
    grid: { frameWidth: number; frameHeight: number; cols: number; rows: number } | null;
    drawn: TemplateAnim[];
    others: TemplateAnim[];
    /** Per cell (row × cols + col): used by a clip of a drawn animation, and the distinct pivots of those. */
    used: Uint8Array;
    pivots: Map<number, { x: number; y: number }[]>;
}

/**
 * The plan of the gabarit. The main animation is the one named like the image (nova.png → …/nova.json), else the
 * first by path; the animations of its frame size are drawn on one grid, the others are listed only.
 */
export function planSheet(path: string, width: number, height: number, anims: TemplateAnim[]): SheetPlan {
    const stem = (p: string) => p.slice(p.lastIndexOf("/") + 1).replace(/\.[^.]*$/, "").toLowerCase();
    const sorted = [...anims].sort((a, b) => (a.path < b.path ? -1 : a.path > b.path ? 1 : 0));
    const main = sorted.find((a) => stem(a.path) === stem(path)) ?? sorted[0];
    const empty = { width, height, grid: null, drawn: [], others: sorted, used: new Uint8Array(0), pivots: new Map() };
    if (!main) return empty;
    const cols = Math.floor(width / main.frameWidth);
    const rows = Math.floor(height / main.frameHeight);
    if (cols < 1 || rows < 1) return empty;
    const drawn = sorted.filter((a) => a.frameWidth === main.frameWidth && a.frameHeight === main.frameHeight);
    const others = sorted.filter((a) => !drawn.includes(a));
    const used = new Uint8Array(cols * rows);
    const pivots = new Map<number, { x: number; y: number }[]>();
    for (const a of drawn) {
        for (const c of a.clips) {
            if (c.row >= rows) continue;
            for (let i = 0; i < c.count && c.start + i < cols; i++) {
                const k = c.row * cols + c.start + i;
                used[k] = 1;
                if (!a.pivot) continue;
                const list = pivots.get(k) ?? [];
                if (!list.some((p) => p.x === a.pivot!.x && p.y === a.pivot!.y)) list.push(a.pivot);
                pivots.set(k, list);
            }
        }
    }
    return { width, height, grid: { frameWidth: main.frameWidth, frameHeight: main.frameHeight, cols, rows }, drawn, others, used, pivots };
}

// ------------------------------------------------------------------ the images

function put(px: Uint8Array, x: number, c: Rgba): void {
    const i = x * 4;
    px[i] = c[0];
    px[i + 1] = c[1];
    px[i + 2] = c[2];
    px[i + 3] = c[3];
}

/** The anchor's place in a cell (rounded, kept inside the cell). */
const anchorIn = (p: { x: number; y: number }, fw: number, fh: number) => ({
    x: Math.min(fw - 1, Math.max(0, Math.round(p.x))),
    y: Math.min(fh - 1, Math.max(0, Math.round(p.y))),
});

/**
 * gabarit.png: the plan drawn on a transparent image of the sheet's size; 2.151: at `scale` (1, 2 or 4), each pixel of
 * the drawing a square of scale × scale pixels (the same lines, anchors and ground lines, as thick as one pixel of the
 * original), so that it lays exactly over an image of that scale.
 */
export function drawGabarit(plan: SheetPlan, scale = 1): Promise<Uint8Array> {
    const { width } = plan;
    if (scale === 1) return encodePng(width, plan.height, (y, px) => gabaritRow(plan, y, px));
    // Each row of the original's size drawn once, widened once, then copied to its `scale` rows.
    const row = new Uint8Array(width * 4);
    const wide = new Uint8Array(width * scale * 4);
    const row32 = new Uint32Array(row.buffer);
    const wide32 = new Uint32Array(wide.buffer);
    let drawn = -1;
    return encodePng(width * scale, plan.height * scale, (y, px) => {
        const ly = Math.floor(y / scale);
        if (ly !== drawn) {
            row.fill(0);
            gabaritRow(plan, ly, row);
            for (let x = 0; x < width; x++) wide32.fill(row32[x]!, x * scale, (x + 1) * scale);
            drawn = ly;
        }
        px.set(wide);
    });
}

/** Row y of the gabarit at the original's size, drawn into `px` (width × 4 bytes, transparent). */
function gabaritRow(plan: SheetPlan, y: number, px: Uint8Array): void {
    const { width, height, grid } = plan;
    if (!grid) {
        if (y === 0 || y === height - 1) for (let x = 0; x < width; x++) put(px, x, OUTLINE);
        else {
            put(px, 0, OUTLINE);
            put(px, width - 1, OUTLINE);
        }
        return;
    }
    const { frameWidth: fw, frameHeight: fh, cols, rows } = grid;
    const r = Math.floor(y / fh);
    if (r >= rows) return;
    const yy = y - r * fh;
    for (let c = 0; c < cols; c++) {
        const k = r * cols + c;
        const x0 = c * fw;
        const color = plan.used[k] ? GRID : GRID_UNUSED;
        if (yy === 0 || yy === fh - 1) for (let x = 0; x < fw; x++) put(px, x0 + x, color);
        else {
            put(px, x0, color);
            put(px, x0 + fw - 1, color);
        }
        for (const p of plan.pivots.get(k) ?? []) {
            const a = anchorIn(p, fw, fh);
            if (yy === a.y) {
                for (let x = 1; x < fw - 1; x++) put(px, x0 + x, GROUND);
                for (let x = Math.max(0, a.x - ANCHOR_ARM); x <= Math.min(fw - 1, a.x + ANCHOR_ARM); x++) put(px, x0 + x, ANCHOR);
            } else if (Math.abs(yy - a.y) <= ANCHOR_ARM) put(px, x0 + a.x, ANCHOR);
        }
    }
}

const SWATCH = 40;
const GAP = 4;
const PER_ROW = 8;

/** palette.png: one square of 40 × 40 per colour, 8 per row, largest share first; null when no colour is visible. */
export function drawPalette(colors: PaletteColor[]): Promise<Uint8Array> | null {
    if (!colors.length) return null;
    const cols = Math.min(PER_ROW, colors.length);
    const rows = Math.ceil(colors.length / PER_ROW);
    const width = GAP + cols * (SWATCH + GAP);
    const height = GAP + rows * (SWATCH + GAP);
    return encodePng(width, height, (y, px) => {
        const r = Math.floor((y - GAP) / (SWATCH + GAP));
        if (y < GAP || (y - GAP) % (SWATCH + GAP) >= SWATCH) return;
        for (let c = 0; c < cols; c++) {
            const color = colors[r * PER_ROW + c];
            if (!color) break;
            const x0 = GAP + c * (SWATCH + GAP);
            for (let x = 0; x < SWATCH; x++) put(px, x0 + x, [color.r, color.g, color.b, 255]);
        }
    });
}

const hex = (c: PaletteColor) => "#" + [c.r, c.g, c.b].map((v) => v.toString(16).padStart(2, "0")).join("");

/** A share as a percentage with one decimal (« 12,5 % » in French, « 12.5% » in English). */
function percent(share: number, lang: Lang): string {
    const v = (Math.round(share * 1000) / 10).toFixed(1);
    return lang === "fr" ? v.replace(".", ",") + " %" : v + "%";
}

// ------------------------------------------------------------------ the fiche (French and English)

export type Lang = "fr" | "en";

/** A number as a person reads it: at most 2 decimals, a comma in French. */
function numberOf(n: number, lang: Lang): string {
    const s = String(Math.round(n * 100) / 100);
    return lang === "fr" ? s.replace(".", ",") : s;
}

function fmt(text: string, args: (string | number)[]): string {
    return text.replace(/\{(\d+)\}/g, (m, i: string) => (Number(i) < args.length ? String(args[Number(i)]) : m));
}

export interface FicheInput {
    path: string;
    gameVersion: string;
    /** 0: the pack's original; n: the published revision n. */
    revision: number;
    /** 2.151: that revision's scale (1 for the original). */
    revisionScale: number;
    /** The original's header: its size is the grid's, in pixels of the original. */
    header: PngHeader;
    plan: SheetPlan;
    /** 2.151: the sheet's scale (1, 2 or 4): original.png, gabarit.png and every size of the fiche are at it. */
    scale: number;
    /** How original.png was made from that revision: itself, enlarged (crisp) or reduced (a mean per square). */
    source: "same" | "enlarged" | "reduced";
    /** The sizes an import of this path accepts, ×1 first (none for a locked file). */
    accepted: { scale: number; width: number; height: number }[];
    /** Pixels fully transparent in original.png (a sprite keeps its transparent background). */
    transparent: boolean;
    colors: number;
    locked: string;
}

/** palette.txt: one line per colour, « #rrggbb  share ». */
export function paletteText(path: string, colors: PaletteColor[]): string {
    const lines = [
        "# Couleurs de l'original — " + path,
        "# Colours of the original — " + path,
        "# " + PALETTE_MAX + " couleurs au plus, part de l'image visible / " + PALETTE_MAX + " colours at most, share of the visible image",
        "",
    ];
    if (!colors.length) lines.push("# (aucune couleur visible / no visible colour)");
    for (const c of colors) lines.push(`${hex(c)}  ${percent(c.share, "en")}`);
    return lines.join("\n") + "\n";
}

/** fiche.md (lang "fr") or fiche.en.md ("en"). Every French text has its English in data/i18n/en.json too. */
export function ficheText(f: FicheInput, lang: Lang): string {
    const L = (fr: string, en: string, ...args: (string | number)[]) => fmt(lang === "fr" ? fr : en, args);
    const n = (v: number) => numberOf(v, lang);
    const name = f.path.slice(f.path.lastIndexOf("/") + 1);
    const stem = name.replace(/\.png$/i, "");
    // 2.151: every size in pixels of the sheet's scale S (the original's grid, multiplied).
    const S = f.scale;
    const W = f.header.width * S;
    const H = f.header.height * S;
    const g0 = f.plan.grid;
    const g = g0 ? { ...g0, frameWidth: g0.frameWidth * S, frameHeight: g0.frameHeight * S } : null;
    const out: string[] = [];
    out.push(L("# Fiche de « {0} » pour une IA d'images", "# Sheet of “{0}” for an image AI", name), "");
    out.push(L("- Chemin : `{0}`", "- Path: `{0}`", f.path));
    if (f.revision > 0)
        out.push(
            f.revisionScale > 1
                ? L("- original.png : la révision {0}, publiée pour tous les joueurs (×{1} de l'original)", "- original.png: revision {0}, published for every player (×{1} the original)", f.revision, f.revisionScale)
                : L("- original.png : la révision {0}, publiée pour tous les joueurs", "- original.png: revision {0}, published for every player", f.revision),
        );
    else out.push(L("- original.png : l'original du jeu {0}", "- original.png: the original of game {0}", f.gameVersion));
    out.push(
        S > 1
            ? L("- Taille : {0} × {1} pixels, ×{2} de l'original ({3} × {4} pixels)", "- Size: {0} × {1} pixels, ×{2} the original ({3} × {4} pixels)", W, H, S, f.header.width, f.header.height)
            : L("- Taille : {0} × {1} pixels", "- Size: {0} × {1} pixels", W, H),
    );
    if (g) {
        out.push(L("- Cases : {0} × {1} pixels", "- Frames: {0} × {1} pixels", g.frameWidth, g.frameHeight));
        out.push(L("- Grille : {0} colonnes × {1} lignes", "- Grid: {0} columns × {1} rows", g.cols, g.rows));
        const restX = W - g.cols * g.frameWidth;
        const restY = H - g.rows * g.frameHeight;
        if (restX > 0 || restY > 0)
            out.push(L("- Hors de la grille : {0} pixels à droite, {1} en bas (le jeu ne les affiche pas)", "- Outside the grid: {0} pixels on the right, {1} at the bottom (the game never shows them)", restX, restY));
    } else {
        out.push(L("- Image simple : aucune animation du jeu ne la découpe en cases", "- Plain image: no animation of the game cuts it into frames"));
    }
    out.push(L("- Couleurs de l'original : {0} (palette.png, palette.txt)", "- Colours of the original: {0} (palette.png, palette.txt)", f.colors));
    if (!f.locked && f.accepted.length)
        out.push(L("- Tailles acceptées à l'import : {0}", "- Sizes accepted on import: {0}", f.accepted.map((a) => `${a.width} × ${a.height} (×${a.scale})`).join(", ")));
    out.push("");

    if (f.locked) {
        out.push(L("## Fichier verrouillé", "## Locked file"), "");
        out.push(
            L(
                "Ce fichier ne peut pas être remplacé ({0}) : le jeu s'en sert comme donnée (simulation, replays ou table). La fiche sert seulement de référence.",
                "This file cannot be replaced ({0}): the game uses it as data (simulation, replays or table). The sheet is for reference only.",
                f.locked,
            ),
            "",
        );
    }

    if (g) {
        out.push(L("## Animations", "## Animations"), "");
        for (const a of f.plan.drawn) {
            out.push(`### ${a.path}`, "");
            if (a.pivot) {
                const p = anchorIn(a.pivot, a.frameWidth, a.frameHeight);
                out.push(
                    L(
                        "Point d'ancrage : ({0}, {1}) dans chaque case, à partir du coin en haut à gauche. Le jeu pose ce point sur les pieds : la ligne du sol passe à y = {1}.",
                        "Anchor point: ({0}, {1}) in each frame, from its top-left corner. The game puts this point on the feet: the ground line is at y = {1}.",
                        n(a.pivot.x * S),
                        n(a.pivot.y * S),
                    ),
                );
                if (p.x !== a.pivot.x || p.y !== a.pivot.y)
                    out.push(L("Sur le gabarit, il est dessiné en ({0}, {1}), dans la case.", "On the gabarit it is drawn at ({0}, {1}), inside the frame.", p.x * S, p.y * S));
            } else {
                out.push(
                    L(
                        "Point d'ancrage : non défini dans les données de cette animation (le jeu pose alors le milieu du bas de la case sur les pieds) ; le gabarit n'en dessine pas.",
                        "Anchor point: not defined in this animation's data (the game then puts the middle of the frame's bottom edge on the feet); the gabarit draws none.",
                    ),
                );
            }
            out.push("");
            out.push(
                L("| Animation | Ligne | Images | Colonnes | Vitesse | Boucle |", "| Animation | Row | Frames | Columns | Speed | Loop |"),
                "|---|---|---|---|---|---|",
            );
            for (const c of a.clips) {
                const speed = c.fps !== null ? L("{0} images/s", "{0} frames/s", n(c.fps)) : L("{0} s au total (durée par image)", "{0} s in all (one duration per frame)", n(c.seconds));
                const outside = c.row >= g.rows || c.start + c.count > g.cols ? L(" (hors de l'image)", " (outside the image)") : "";
                out.push(`| ${c.name} | ${c.row + 1} | ${c.count} | ${c.start + 1}–${c.start + c.count}${outside} | ${speed} | ${c.loop ? L("oui", "yes") : L("non", "no")} |`);
            }
            if (!a.clips.length) out.push(L("| (aucune) | | | | | |", "| (none) | | | | | |"));
            out.push("");
        }
        out.push(L("Lignes et colonnes comptées à partir de 1, depuis le coin en haut à gauche.", "Rows and columns counted from 1, from the top-left corner."), "");
    }
    if (f.plan.others.length) {
        out.push(L("## Autres données de cette image", "## Other data of this image"), "");
        out.push(L("Ces animations lisent aussi cette image avec une autre taille de case : le gabarit ne les dessine pas.", "These animations also read this image with another frame size: the gabarit does not draw them."), "");
        for (const a of f.plan.others)
            out.push(L("- `{0}` : cases de {1} × {2} pixels, {3} animations", "- `{0}`: frames of {1} × {2} pixels, {3} animations", a.path, a.frameWidth * S, a.frameHeight * S, a.clips.length));
        out.push("");
    }

    out.push(L("## Règles", "## Rules"), "");
    out.push(
        S > 1
            ? L("1. Exactement {0} × {1} pixels, en PNG : ×{2} de l'original, la même grille à cette échelle.", "1. Exactly {0} × {1} pixels, as a PNG: ×{2} the original, the same grid at that scale.", W, H, S)
            : L("1. Exactement la même taille : {0} × {1} pixels, en PNG.", "1. Exactly the same size: {0} × {1} pixels, as a PNG.", W, H),
    );
    if (g) {
        out.push(L("2. La même grille : chaque image reste dans sa case de {0} × {1}, à la même place, sans déborder.", "2. The same grid: each frame stays in its {0} × {1} cell, at the same place, without spilling over.", g.frameWidth, g.frameHeight));
        out.push(L("3. Point d'ancrage et ligne du sol inchangés : les pieds restent au même point de chaque case.", "3. Anchor point and ground line unchanged: the feet stay at the same point of each frame."));
    } else {
        out.push(L("2. Le même cadrage : le sujet garde sa place et ses proportions dans l'image.", "2. The same framing: the subject keeps its place and proportions in the image."));
    }
    out.push(
        f.transparent
            ? L("{0}. Fond transparent : ce qui est transparent dans l'original le reste (pas de fond, pas de damier).", "{0}. Transparent background: what is transparent in the original stays so (no background, no checkerboard).", g ? 4 : 3)
            : L("{0}. L'original est opaque (aucun pixel transparent) : le résultat l'est aussi.", "{0}. The original is opaque (no transparent pixel): so is the result.", g ? 4 : 3),
    );
    out.push(L("{0}. Pas de texte, de signature, de cadre ni de grille dans l'image rendue.", "{0}. No text, signature, frame or grid in the image sent back.", g ? 5 : 4));
    if (S > 1)
        out.push(
            L(
                "{0}. Haute résolution : le jeu dessine cette image à la taille de l'original (un pixel de l'original = {1} × {1} pixels ici) ; un dessin lisse et détaillé convient, sans gros pixels carrés.",
                "{0}. High resolution: the game draws this image at the original's size (one pixel of the original = {1} × {1} pixels here); smooth, detailed art fits, without big square pixels.",
                g ? 6 : 5,
                S,
            ),
        );
    out.push("");
    out.push(
        L(
            "Le changement est seulement visuel : les collisions, les déplacements et la simulation ne changent pas, les replays et les records restent valides.",
            "The change is display only: collisions, movement and the simulation do not change; replays and records stay valid.",
        ),
        "",
    );

    out.push(L("## Fichiers de la fiche", "## Files of the sheet"), "");
    if (f.source === "enlarged") {
        const u = S / f.revisionScale;
        out.push(
            L(
                "- `original.png` : l'image actuelle agrandie ×{0} sans lissage (chaque pixel devient un carré de {0} × {0}), à redessiner.",
                "- `original.png`: the current image enlarged ×{0} without smoothing (each pixel becomes a {0} × {0} square), to redraw.",
                u,
            ),
        );
    } else if (f.source === "reduced") {
        out.push(
            L(
                "- `original.png` : l'image actuelle (×{0} de l'original) réduite à ×{1}, chaque carré de {2} × {2} pixels ramené à sa moyenne, à redessiner.",
                "- `original.png`: the current image (×{0} the original) reduced to ×{1}, each square of {2} × {2} pixels brought to its mean, to redraw.",
                f.revisionScale,
                S,
                f.revisionScale / S,
            ),
        );
    } else out.push(L("- `original.png` : l'image actuelle, à redessiner.", "- `original.png`: the current image, to redraw."));
    out.push(
        g
            ? L(
                  "- `gabarit.png` : même taille, transparent : la grille des cases (cyan, plus pâle pour une case qu'aucune animation n'utilise), le point d'ancrage de chaque image (croix rouge) et la ligne du sol (orange). À superposer, jamais à recopier.",
                  "- `gabarit.png`: same size, transparent: the frame grid (cyan, paler for a cell no animation uses), each frame's anchor point (red cross) and the ground line (orange). To lay over, never to copy.",
              )
            : L("- `gabarit.png` : même taille, transparent : le contour de l'image.", "- `gabarit.png`: same size, transparent: the outline of the image."),
    );
    if (S > 1)
        out.push(L("- À ×{0}, chaque trait de `gabarit.png` a l'épaisseur d'un pixel de l'original ({0} pixels).", "- At ×{0}, each line of `gabarit.png` is as thick as one pixel of the original ({0} pixels).", S));
    out.push(L("- `palette.png`, `palette.txt` : les couleurs de l'original (32 au plus), avec la part de chacune.", "- `palette.png`, `palette.txt`: the colours of the original (32 at most), with the share of each."));
    out.push("");

    if (!f.locked) {
        out.push(L("## Renvoyer le résultat", "## Sending the result back"), "");
        out.push(L("- Sur le site de gestion : ouvrir l'asset, puis glisser le PNG dans le cadre d'import.", "- On the management site: open the asset, then drop the PNG in the import box."));
        out.push(L("- Ou avec l'outil en ligne de commande :", "- Or with the command-line tool:"), "");
        out.push("```", `cosmic-assets propose ${f.path} --file ${stem}_v2.png`, "```", "");
        out.push(
            L(
                "Le serveur vérifie le fichier (format, taille, pixels) ; la nouvelle version reste « proposée » jusqu'à ce qu'un administrateur l'essaie puis la publie.",
                "The server checks the file (format, size, pixels); the new revision stays “proposed” until an administrator tries it and publishes it.",
            ),
            "",
        );
    }

    out.push(L("## Prompt prêt à coller", "## Prompt ready to paste"), "");
    out.push(L("Joins `original.png`, `gabarit.png` et `palette.png`, puis :", "Attach `original.png`, `gabarit.png` and `palette.png`, then:"), "");
    const prompt: string[] = [];
    if (g) {
        prompt.push(
            L(
                "Redessine cette planche de sprites (original.png) dans le style décrit plus bas, en gardant exactement son format : un PNG de {0} × {1} pixels découpé en cases de {2} × {3} pixels ({4} colonnes × {5} lignes).",
                "Redraw this sprite sheet (original.png) in the style described below, keeping exactly its format: a PNG of {0} × {1} pixels cut into cells of {2} × {3} pixels ({4} columns × {5} rows).",
                W,
                H,
                g.frameWidth,
                g.frameHeight,
                g.cols,
                g.rows,
            ),
        );
        prompt.push(
            L(
                "Chaque image reste dans sa case, à la même place, avec la même pose et le même cadrage ; gabarit.png montre la grille, le point d'ancrage (croix rouge) et la ligne du sol (orange) : les pieds restent sur cette ligne, au même point.",
                "Each frame stays in its cell, at the same place, with the same pose and framing; gabarit.png shows the grid, the anchor point (red cross) and the ground line (orange): the feet stay on that line, at the same point.",
            ),
        );
    } else {
        prompt.push(
            L(
                "Redessine cette image (original.png) dans le style décrit plus bas, en gardant exactement sa taille ({0} × {1} pixels) et son cadrage.",
                "Redraw this image (original.png) in the style described below, keeping exactly its size ({0} × {1} pixels) and framing.",
                W,
                H,
            ),
        );
    }
    if (S > 1)
        prompt.push(
            L(
                "Haute résolution : un pixel de l'original vaut {0} × {0} pixels ici ; dessine les détails à cette résolution, sans gros pixels carrés.",
                "High resolution: one pixel of the original is {0} × {0} pixels here; draw the details at this resolution, without big square pixels.",
                S,
            ),
        );
    prompt.push(
        f.transparent
            ? L("Fond transparent, sans damier.", "Transparent background, no checkerboard.")
            : L("Image opaque, sans transparence.", "Opaque image, no transparency."),
    );
    prompt.push(L("Garde des couleurs proches de palette.png.", "Keep colours close to palette.png."));
    prompt.push(L("N'ajoute ni texte, ni signature, ni cadre, ni grille.", "Add no text, signature, frame or grid."));
    prompt.push(L("Style voulu : <décris-le ici>.", "Wanted style: <describe it here>."));
    out.push("```", prompt.join("\n"), "```", "");
    return out.join("\n");
}

// ------------------------------------------------------------------ the route

/**
 * What the players see of a path: the published revision made on the current original, else the original; with that
 * revision's scale (2.151) and the original's header (its size is the grid's).
 */
async function referenceOf(ctx: Ctx, pack: LoadedPack, asset: PackAsset): Promise<{ bytes: Uint8Array; revision: number; scale: number; original: PngHeader | null }> {
    if (asset.length > ORIGINAL_MAX_BYTES) throw Errors.conflict("ASSET_TOO_LARGE", "Cette image est trop lourde pour une fiche.");
    const original = new Uint8Array(await (await readRange(ctx, pack, asset.offset, asset.length)).arrayBuffer());
    const head = pngHeader(original);
    const itself = { bytes: original, revision: 0, scale: 1, original: head };
    const live = await ctx.env.DB.prepare("SELECT revision, r2_key, base_sha256, scale, width, height FROM asset_overrides WHERE path = ?1 AND status = 'published'")
        .bind(asset.path)
        .first<{ revision: number; r2_key: string; base_sha256: string; scale: number; width: number; height: number }>();
    if (!live) return itself;
    const base = asset.sha256 || (await sha256Hex(original));
    // A revision made on an older original is not applied by the game (assetOverrides.ts): the original is shown.
    if (live.base_sha256 !== base) return itself;
    // Never written otherwise by the import; read defensively: a size that is not its scale of the original.
    if (!head || !isScale(live.scale) || live.width !== head.width * live.scale || live.height !== head.height * live.scale) return itself;
    // 2.154: a revision too large to be read in a Worker (a giant boss's sheet at ×2): the sheet is made from the original.
    if (live.width * live.height > MAX_PIXELS) return itself;
    const obj = await ctx.env.STORAGE.get(live.r2_key).catch(() => null);
    if (!obj) {
        log("error", "asset_override_missing", { key: live.r2_key });
        throw new ApiError(503, "OVERRIDE_UNAVAILABLE", "Ce fichier est introuvable sur le serveur.", undefined, { "retry-after": "60" });
    }
    return { bytes: new Uint8Array(await obj.arrayBuffer()), revision: live.revision, scale: live.scale, original: head };
}

/** The animation JSONs of the pack that cut this image into frames (their `sheet`), parsed. */
export async function animationsOf(ctx: Ctx, pack: LoadedPack, path: string): Promise<TemplateAnim[]> {
    const files = pack.assets
        .filter((a) => a.type === "animation" && a.sheet === path && a.length > 0 && a.length <= ANIM_JSON_MAX)
        .sort((a, b) => (a.path < b.path ? -1 : a.path > b.path ? 1 : 0))
        .slice(0, ANIMS_MAX);
    const out: TemplateAnim[] = [];
    for (const a of files) {
        const text = await (await readRange(ctx, pack, a.offset, a.length)).text();
        const anim = parseAnimation(a.path, text);
        if (anim) out.push(anim);
    }
    return out;
}

/**
 * GET /site/assets/template?path=…[&scale=2|4] — the sheet (.zip) of a PNG of the current pack (« read »); 2.151: at
 * ×2 or ×4 when this asset accepts that scale (never for a locked file: it may not be replaced at all).
 */
export async function template(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteTemplate, "player:" + auth.player.id);
    const rawScale = ctx.url.searchParams.get("scale") ?? "1";
    const scale = /^[124]$/.test(rawScale) ? Number(rawScale) : NaN;
    if (!isScale(scale)) throw Errors.validation([{ field: "scale", message: "1, 2 ou 4 attendu" }]);
    const pack = await loadCurrentPack(ctx.env);
    if (!pack) throw Errors.conflict("NO_ASSET_PACK", "Aucun paquet d'assets n'est encore publié.");
    const path = ctx.url.searchParams.get("path") ?? "";
    if (!path || path.length > PATH_MAX) throw Errors.validation([{ field: "path", message: "chemin d'asset attendu" }]);
    const asset = pack.byPath.get(path);
    if (!asset) throw Errors.notFound("ASSET_NOT_FOUND", "Cet asset n'est pas dans le paquet d'assets actuel.");
    const notImage = () => Errors.conflict("ASSET_NOT_IMAGE", "La fiche pour une IA d'images existe pour les images PNG seulement.");
    if (asset.type !== "image" || !/\.png$/i.test(path)) throw notImage();

    const ref = await referenceOf(ctx, pack, asset);
    const header = ref.original;
    if (!header) throw notImage();
    if (header.width * header.height > MAX_PIXELS) throw Errors.conflict("ASSET_TOO_LARGE", "Cette image est trop grande pour une fiche.");
    const allowed = allowedScales(header.width, header.height);
    if (scale > 1 && asset.locked)
        throw Errors.conflict("ASSET_LOCKED", "Fichier verrouillé : il ne peut pas être remplacé, sa fiche existe seulement à la taille de l'original (×1).");
    if (!allowed.includes(scale)) {
        const sizes = allowed.map((s) => `${header.width * s} × ${header.height * s} (×${s})`).join(", ");
        throw new ApiError(
            409,
            "SCALE_NOT_ALLOWED",
            `Résolution ×${scale} trop grande pour cet asset (limites du jeu : ${frNumber(SCALE_MAX_SIDE)} pixels de côté, ${frNumber(SCALE_MAX_PIXELS)} pixels en tout). Tailles acceptées : ${sizes}.`,
            { scales: allowed },
        );
    }
    let scan: ColorScan;
    let picture: Uint8Array;
    try {
        // The colours of what the players see, at its own scale (an enlargement shows the same ones).
        scan = await colorsOf(ref.bytes, MAX_PIXELS);
        picture = await rescalePng(ref.bytes, ref.scale, scale, MAX_PIXELS);
    } catch (e) {
        if (e instanceof PngError) throw notImage();
        throw e;
    }
    const colors = paletteOf(scan, PALETTE_MAX);
    const plan = planSheet(path, header.width, header.height, await animationsOf(ctx, pack, path));
    const input: FicheInput = {
        path,
        gameVersion: pack.gameVersion,
        revision: ref.revision,
        revisionScale: ref.scale,
        header,
        plan,
        scale,
        source: ref.scale === scale ? "same" : ref.scale < scale ? "enlarged" : "reduced",
        accepted: asset.locked ? [] : allowed.map((s) => ({ scale: s, width: header.width * s, height: header.height * s })),
        transparent: scan.transparent > 0,
        colors: colors.length,
        locked: asset.locked,
    };
    const enc = new TextEncoder();
    const files = [
        { name: "fiche.md", data: enc.encode(ficheText(input, "fr")) },
        { name: "fiche.en.md", data: enc.encode(ficheText(input, "en")) },
        { name: "original.png", data: picture },
        { name: "gabarit.png", data: await drawGabarit(plan, scale) },
    ];
    const palette = drawPalette(colors);
    if (palette) files.push({ name: "palette.png", data: await palette });
    files.push({ name: "palette.txt", data: enc.encode(paletteText(path, colors)) });
    const zip = writeStoredZip(files);
    const stem = asset.name.replace(/\.png$/i, "") || "asset";
    return new Response(zip, {
        headers: {
            "content-type": "application/zip",
            "content-length": String(zip.length),
            "content-disposition": dispositionOf("attachment", stem + (scale > 1 ? `-fiche-x${scale}.zip` : "-fiche.zip")),
            "cache-control": "private, no-store",
            "x-content-type-options": "nosniff",
            "referrer-policy": "no-referrer",
            "x-request-id": ctx.requestId,
        },
    });
}
