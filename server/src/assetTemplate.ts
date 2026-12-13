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

import { dispositionOf, loadCurrentPack, readRange, type LoadedPack, type PackAsset } from "./assetPack";
import { ApiError, Errors, log, type Ctx } from "./http";
import { colorsOf, encodePng, paletteOf, PngError, type ColorScan, type PaletteColor } from "./pngCodec";
import { pngHeader, type PngHeader } from "./pngCheck";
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

/** gabarit.png: the plan drawn on a transparent image of the sheet's size. */
export function drawGabarit(plan: SheetPlan): Promise<Uint8Array> {
    const { width, height, grid } = plan;
    if (!grid) {
        return encodePng(width, height, (y, px) => {
            if (y === 0 || y === height - 1) for (let x = 0; x < width; x++) put(px, x, OUTLINE);
            else {
                put(px, 0, OUTLINE);
                put(px, width - 1, OUTLINE);
            }
        });
    }
    const { frameWidth: fw, frameHeight: fh, cols, rows } = grid;
    return encodePng(width, height, (y, px) => {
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
    });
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
    header: PngHeader;
    plan: SheetPlan;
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
    const W = f.header.width;
    const H = f.header.height;
    const g = f.plan.grid;
    const out: string[] = [];
    out.push(L("# Fiche de « {0} » pour une IA d'images", "# Sheet of “{0}” for an image AI", name), "");
    out.push(L("- Chemin : `{0}`", "- Path: `{0}`", f.path));
    out.push(
        f.revision > 0
            ? L("- original.png : la révision {0}, publiée pour tous les joueurs", "- original.png: revision {0}, published for every player", f.revision)
            : L("- original.png : l'original du jeu {0}", "- original.png: the original of game {0}", f.gameVersion),
    );
    out.push(L("- Taille : {0} × {1} pixels", "- Size: {0} × {1} pixels", W, H));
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
                        n(a.pivot.x),
                        n(a.pivot.y),
                    ),
                );
                if (p.x !== a.pivot.x || p.y !== a.pivot.y)
                    out.push(L("Sur le gabarit, il est dessiné en ({0}, {1}), dans la case.", "On the gabarit it is drawn at ({0}, {1}), inside the frame.", p.x, p.y));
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
            out.push(L("- `{0}` : cases de {1} × {2} pixels, {3} animations", "- `{0}`: frames of {1} × {2} pixels, {3} animations", a.path, a.frameWidth, a.frameHeight, a.clips.length));
        out.push("");
    }

    out.push(L("## Règles", "## Rules"), "");
    out.push(L("1. Exactement la même taille : {0} × {1} pixels, en PNG.", "1. Exactly the same size: {0} × {1} pixels, as a PNG.", W, H));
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
    out.push("");
    out.push(
        L(
            "Le changement est seulement visuel : les collisions, les déplacements et la simulation ne changent pas, les replays et les records restent valides.",
            "The change is display only: collisions, movement and the simulation do not change; replays and records stay valid.",
        ),
        "",
    );

    out.push(L("## Fichiers de la fiche", "## Files of the sheet"), "");
    out.push(L("- `original.png` : l'image actuelle, à redessiner.", "- `original.png`: the current image, to redraw."));
    out.push(
        g
            ? L(
                  "- `gabarit.png` : même taille, transparent : la grille des cases (cyan, plus pâle pour une case qu'aucune animation n'utilise), le point d'ancrage de chaque image (croix rouge) et la ligne du sol (orange). À superposer, jamais à recopier.",
                  "- `gabarit.png`: same size, transparent: the frame grid (cyan, paler for a cell no animation uses), each frame's anchor point (red cross) and the ground line (orange). To lay over, never to copy.",
              )
            : L("- `gabarit.png` : même taille, transparent : le contour de l'image.", "- `gabarit.png`: same size, transparent: the outline of the image."),
    );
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

/** What the players see of a path: the published revision made on the current original, else the original. */
async function referenceOf(ctx: Ctx, pack: LoadedPack, asset: PackAsset): Promise<{ bytes: Uint8Array; revision: number }> {
    if (asset.length > ORIGINAL_MAX_BYTES) throw Errors.conflict("ASSET_TOO_LARGE", "Cette image est trop lourde pour une fiche.");
    const original = new Uint8Array(await (await readRange(ctx, pack, asset.offset, asset.length)).arrayBuffer());
    const live = await ctx.env.DB.prepare("SELECT revision, r2_key, base_sha256 FROM asset_overrides WHERE path = ?1 AND status = 'published'")
        .bind(asset.path)
        .first<{ revision: number; r2_key: string; base_sha256: string }>();
    if (!live) return { bytes: original, revision: 0 };
    const base = asset.sha256 || (await sha256Hex(original));
    // A revision made on an older original is not applied by the game (assetOverrides.ts): the original is shown.
    if (live.base_sha256 !== base) return { bytes: original, revision: 0 };
    const obj = await ctx.env.STORAGE.get(live.r2_key).catch(() => null);
    if (!obj) {
        log("error", "asset_override_missing", { key: live.r2_key });
        throw new ApiError(503, "OVERRIDE_UNAVAILABLE", "Ce fichier est introuvable sur le serveur.", undefined, { "retry-after": "60" });
    }
    return { bytes: new Uint8Array(await obj.arrayBuffer()), revision: live.revision };
}

/** The animation JSONs of the pack that cut this image into frames (their `sheet`), parsed. */
async function animationsOf(ctx: Ctx, pack: LoadedPack, path: string): Promise<TemplateAnim[]> {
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

/** GET /site/assets/template?path=… — the sheet (.zip) of a PNG of the current pack (« read »). */
export async function template(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteTemplate, "player:" + auth.player.id);
    const pack = await loadCurrentPack(ctx.env);
    if (!pack) throw Errors.conflict("NO_ASSET_PACK", "Aucun paquet d'assets n'est encore publié.");
    const path = ctx.url.searchParams.get("path") ?? "";
    if (!path || path.length > PATH_MAX) throw Errors.validation([{ field: "path", message: "chemin d'asset attendu" }]);
    const asset = pack.byPath.get(path);
    if (!asset) throw Errors.notFound("ASSET_NOT_FOUND", "Cet asset n'est pas dans le paquet d'assets actuel.");
    const notImage = () => Errors.conflict("ASSET_NOT_IMAGE", "La fiche pour une IA d'images existe pour les images PNG seulement.");
    if (asset.type !== "image" || !/\.png$/i.test(path)) throw notImage();

    const ref = await referenceOf(ctx, pack, asset);
    const header = pngHeader(ref.bytes);
    if (!header) throw notImage();
    if (header.width * header.height > MAX_PIXELS) throw Errors.conflict("ASSET_TOO_LARGE", "Cette image est trop grande pour une fiche.");
    let scan: ColorScan;
    try {
        scan = await colorsOf(ref.bytes, MAX_PIXELS);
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
        header,
        plan,
        transparent: scan.transparent > 0,
        colors: colors.length,
        locked: asset.locked,
    };
    const enc = new TextEncoder();
    const files = [
        { name: "fiche.md", data: enc.encode(ficheText(input, "fr")) },
        { name: "fiche.en.md", data: enc.encode(ficheText(input, "en")) },
        { name: "original.png", data: ref.bytes },
        { name: "gabarit.png", data: await drawGabarit(plan) },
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
            "content-disposition": dispositionOf("attachment", stem + "-fiche.zip"),
            "cache-control": "private, no-store",
            "x-content-type-options": "nosniff",
            "referrer-policy": "no-referrer",
            "x-request-id": ctx.requestId,
        },
    });
}
