"""Decor atlas of the giga arenas of the campaign (2.135): sprites/decor/confins_decor.png + .json.

The scenery of the seven arenas of the giga bosses and of their rooms of tablets (docs/CAMPAIGN_ARENAS.md):
  · Pyrrhax (la gueule du dragon): black_sun, obsidian_needle;
  · Monolithe (le cœur de pierre): geode_bands, rune_menhir, rune_glyph, geode_crystal;
  · Kraken (la coque retournée): porthole, light_shaft, kelp, jellyfish, wreck_mast, wreck_rib, plank_band;
  · Phénix (le nid de cendres): dawn_sun, nest_weave, eggshell_half, nest_twig;
  · Liche (la crypte des noms): crypt_niche;
  · Titan (la halle aux dents de scie): skylight, light_ray, foundry_furnace, foundry_gear, foundry_ladle,
    molten_pour, lattice_tower, catwalk_rail, hazard_band, catwalk_deck;
  · Singularis (le cœur d'une étoile mourante): collapsed_heart, star_prominence, shell_seam.
Large pieces (suns, bands, masts) are drawn at a reduced size and stretched by the level (decor rect):
the giga arenas are seen from afar (the camera at its widest). Animated sprites lay their frames
horizontally (format of decor.py); the atlas is wider than the planets' (1024 px) for their frames.
"""
import math

import numpy as np

from decor import build_atlas
from helpers import (add_glow, bezier, col, dither_alpha, disc_mask, ellipse_mask, fbm, new, outline,
                     paste, poly_mask, put, save_json, save_png, shade_mask, thick_path_mask)

ATLAS_W = 1024
TEXTURE = "sprites/decor/confins_decor.png"

OBS = ["#05020a", "#0e0614", "#1a0b22", "#2a1434", "#43204e", "#6a3478"]
STONE_B = ["#0a1020", "#121c34", "#1c2a48", "#28405e", "#3a5a80", "#5a82a8"]
WOOD = ["#160c08", "#24140c", "#3a2214", "#54321c", "#704626", "#8e6034"]
WOOD_D = ["#0c1418", "#12202a", "#182a34", "#203642"]
IRON = ["#0c0a0c", "#181417", "#262024", "#383034", "#51464a", "#726468", "#9a8a8c"]
STEEL = ["#1a1614", "#2a2420", "#3e3630", "#564c44", "#706458", "#8e8070"]
TWIG = ["#1e0e0a", "#341a12", "#4a261a", "#643422", "#7e4a30"]
BONE = ["#5a4e40", "#8a7a64", "#b8a888", "#e2d6bc", "#f6eedc"]
FIRE = ["#7a1a08", "#c8401a", "#ff7a2a", "#ffb14a", "#ffe08a", "#fff6d0"]
CYAN = ["#0a3a50", "#1a6a8a", "#3aa8c8", "#7ae6ff", "#c8f6ff"]


def layer(alpha, c):
    """An RGBA image of colour c with a float alpha field (dithered to a few levels)."""
    h, w = alpha.shape
    img = new(w, h)
    img[..., :3] = col(c)[:3]
    img[..., 3] = dither_alpha(alpha)
    return img


def radial(w, h, cx, cy, rx, ry=None):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    ry = rx if ry is None else ry
    return np.sqrt(((xx + 0.5 - cx) / rx) ** 2 + ((yy + 0.5 - cy) / ry) ** 2)


def strip(frames):
    """Frames side by side (one animated sprite)."""
    h = frames[0].shape[0]
    out = new(sum(f.shape[1] for f in frames), h)
    x = 0
    for f in frames:
        out[:, x:x + f.shape[1]] = f
        x += f.shape[1]
    return out


def dense(pts, r):
    """The path through `pts` with a point every half pixel (radii interpolated)."""
    rs = [r] * len(pts) if np.isscalar(r) else list(r)
    out, rad = [pts[0]], [rs[0]]
    for (p0, r0), (p1, r1) in zip(zip(pts[:-1], rs[:-1]), zip(pts[1:], rs[1:])):
        n = max(1, int(math.hypot(p1[0] - p0[0], p1[1] - p0[1]) * 2))
        for k in range(1, n + 1):
            t = k / n
            out.append((p0[0] + (p1[0] - p0[0]) * t, p0[1] + (p1[1] - p0[1]) * t))
            rad.append(r0 + (r1 - r0) * t)
    return out, rad


def tmask(w, h, pts, r):
    """thick_path_mask through a dense path."""
    pts, rad = dense(pts, r)
    return thick_path_mask(w, h, pts, rad)


def stroke(img, pts, r, c):
    """A line of radius r (or one radius per point) through pts."""
    pts, rad = dense(pts, r)
    m = thick_path_mask(img.shape[1], img.shape[0], pts, rad)
    img[m] = col(c)
    return m


# ------------------------------------------------------------------ Pyrrhax
def black_sun():
    """A dead sun, black, in a corona of rose and gold that beats (4 frames)."""
    s, n = 96, 4
    frames = []
    for f in range(n):
        p = 0.5 + 0.5 * math.sin(f / n * 2 * math.pi)
        img = new(s, s)
        d = radial(s, s, 48, 48, 1.0)
        corona = np.clip(1 - (d - 20) / (26 + 4 * p), 0, 1) ** 1.6 * 0.85
        paste(img, layer(corona, "#ff5ad2"), 0, 0)
        gold = np.clip(1 - (d - 19) / (9 + 3 * p), 0, 1) ** 1.3 * 0.9
        paste(img, layer(gold, "#ffd27a"), 0, 0)
        ring = (d >= 19.5) & (d < 21.5)
        img[ring] = col("#ffe0f4")
        img[d < 19.5] = col("#05010a")
        # flares licking out of the rim
        for k in range(6):
            a = k / 6 * 2 * math.pi + f * 0.26
            pts = [(48 + math.cos(a + t * 0.25) * (21 + t * (8 + 4 * p)), 48 + math.sin(a + t * 0.25) * (21 + t * (8 + 4 * p)))
                   for t in np.linspace(0, 1, 8)]
            stroke(img, pts, [1.4 - 1.1 * t for t in np.linspace(0, 1, 8)], "#ffb0e8")
        img[d < 19.0] = col("#05010a")
        frames.append(img)
    return strip(frames)


def obsidian_needle():
    """A needle of black glass, a vein of rose light inside (silhouette behind the fight)."""
    w, h = 48, 112
    pts = [(1, h), (w * 0.3, 6), (w * 0.5, 0), (w * 0.65, h * 0.18), (w - 1, h)]
    m = poly_mask(w, h, pts)
    img = shade_mask(m, OBS[:5], sigma=2.4, ambient=0.35, contrast=0.9, dither_strength=0.3)
    vein, vr = dense([(w * 0.38 + 3 * math.sin(t * 5), 8 + t * (h - 20)) for t in np.linspace(0, 1, 24)], 0.9)
    vm = thick_path_mask(w, h, vein, vr) & m
    img[vm] = col("#ff5ad2")
    glow = np.clip(1 - radial(w, h, w * 0.4, h * 0.5, 9, 60), 0, 1) * 0.35
    paste(img, layer(glow * m, "#ff7ad0"), 0, 0)
    return outline(img, "#030106")


# ------------------------------------------------------------------ Monolithe
def geode_bands():
    """The agate bands of the geode, half-ellipses one inside the other (behind everything)."""
    w, h = 480, 224
    img = new(w, h)
    bands = ["#1a2246", "#232c5a", "#1c3456", "#2a2456", "#18304a", "#20285a"]
    noise = fbm(w, h, 32, 3, seed=211, wrap_x=False)
    for i, b in enumerate(bands):
        rx, ry = (56 - i * 7) / 112 * w, (52 - i * 6.5) / 52 * h
        m = ellipse_mask(w, h, w / 2, h, rx, ry)
        a = np.where(m, 0.55 + 0.25 * (noise - 0.5), 0)
        paste(img, layer(a, b), 0, 0)
        edge = m & ~ellipse_mask(w, h, w / 2, h, rx - 2, ry - 2)
        img[edge] = col("#3a4a8a", 170)
    return img


def rune_menhir():
    """A standing stone, three runes carved in it beat like a heart (6 frames)."""
    w, h, n = 32, 96, 6
    pts = [(1, h), (4, 8), (14, 0), (30, 11), (31, h)]
    m = poly_mask(w, h, pts)
    base = shade_mask(m, STONE_B[:5], sigma=2.0, ambient=0.4, contrast=0.8, dither_strength=0.35)
    outline(base, "#060a14")
    frames = []
    for f in range(n):
        p = 0.5 + 0.5 * math.sin(f / n * 2 * math.pi)
        img = base.copy()
        for k, y in enumerate((h * 0.66, h * 0.44, h * 0.22)):
            g = np.clip(1 - radial(w, h, 16, y, 7), 0, 1) * (0.25 + 0.5 * p)
            paste(img, layer(g * m, "#5ac8ff"), 0, 0)
            c = "#bfeaff" if p > 0.4 else "#7ab8e0"
            for (x0, y0, x1, y1) in ((13, -4, 19, 0), (19, 0, 13, 4), (16, -5, 16, 5)):
                stroke(img, [(x0, y + y0), (x1, y + y1)], 0.8, c)
        frames.append(img)
    return strip(frames)


def rune_glyph():
    """A rune of light floating in the ring of the geode: lit, then fading (6 frames)."""
    s, n = 16, 6
    frames = []
    for f in range(n):
        on = [1.0, 0.8, 0.45, 0.25, 0.25, 0.6][f]
        img = new(s, s)
        g = np.clip(1 - radial(s, s, 8, 8, 7), 0, 1) * on * 0.8
        paste(img, layer(g, "#5ac8ff"), 0, 0)
        c = col("#e0f6ff") if on > 0.7 else col("#7ab8e0", int(120 + 135 * on))
        for (x0, y0, x1, y1) in ((5, 3, 10, 8), (10, 8, 5, 13), (8, 2, 8, 14)):
            stroke(img, [(x0, y0), (x1, y1)], 0.75, c)
        frames.append(img)
    return strip(frames)


def geode_crystal():
    """A crystal of the geode hanging from the vault, its tip glowing."""
    w, h = 16, 32
    m = poly_mask(w, h, [(1, 0), (15, 0), (9, 31), (7, 31)])
    img = shade_mask(m, ["#2a1a5a", "#4a2a8a", "#7a52c8", "#a890f0", "#d8ccff"], sigma=1.4, ambient=0.5,
                     contrast=1.0, dither_strength=0.3)
    for y in range(2, 28):
        put(img, 7 + y // 10, y, "#e8e0ff")
    paste(img, layer(np.clip(1 - radial(w, h, 8, 27, 6), 0, 1) * 0.7 * m, "#9ae0ff"), 0, 0)
    return outline(img, "#0a0620")


# ------------------------------------------------------------------ Kraken
def porthole():
    """A porthole of the wreck, brass ring and water lit from outside."""
    s = 24
    img = new(s, s)
    ring = disc_mask(s, s, 12, 12, 11)
    img[ring] = col("#2a1a10")
    brass = shade_mask(ring & ~disc_mask(s, s, 12, 12, 8.5), ["#3a2410", "#6a4a20", "#9a7a3a", "#c8a860"],
                       sigma=1.2, ambient=0.5, contrast=1.0)
    paste(img, brass, 0, 0)
    glass = disc_mask(s, s, 12, 12, 8)
    g = 1 - radial(s, s, 10, 9, 9)
    tone = np.clip(0.35 + 0.65 * g, 0, 1)
    pal = np.array([col(c) for c in ["#0a2a40", "#124a68", "#2a7a9a", "#7ae6ff"]], np.uint8)
    idx = np.clip((tone * 3.99).astype(int), 0, 3)
    img[glass] = pal[idx][glass]
    for k in range(4):
        a = k * math.pi / 2 + 0.4
        put(img, 12 + math.cos(a) * 10, 12 + math.sin(a) * 10, "#e8d090")
    put(img, 9, 8, "#e8fbff")
    put(img, 10, 8, "#c8f6ff")
    return outline(img, "#0a0604")


def light_shaft():
    """A shaft of pale light falling from an opening, widening and fading (tinted by the level)."""
    w, h = 48, 160
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    t = yy / h
    half = 6 + t * (w / 2 - 6)
    d = np.abs(xx + 0.5 - w / 2) / half
    a = np.clip(1 - d, 0, 1) ** 0.7 * (1 - t) ** 1.2 * 0.55
    return layer(a, "#ffffff")


def kelp():
    """A ribbon of kelp, rooted at its foot (the level sways it)."""
    w, h = 16, 64
    img = new(w, h)
    pts = [(8 + 3 * math.sin(t * 6.5), h - t * (h - 2)) for t in np.linspace(0, 1, 40)]
    m = tmask(w, h, pts, [2.2 - 1.2 * t for t in np.linspace(0, 1, 40)])
    sh = shade_mask(m, ["#0a2a22", "#14503e", "#28785a", "#4aa080"], sigma=1.0, ambient=0.5, contrast=1.0)
    paste(img, sh, 0, 0)
    for k in range(5):
        y = int(h - 10 - k * 11)
        x = int(8 + 3 * math.sin((h - y) / (h - 2) * 6.5))
        side = 1 if k % 2 else -1
        for j in range(4):
            put(img, x + side * (j + 1), y - j // 2, "#3a9070")
    return outline(img, "#04100c")


def jellyfish():
    """A jellyfish drifting in the dark water, its bell beating (6 frames)."""
    w, h, n = 32, 48, 6
    frames = []
    for f in range(n):
        p = 0.5 + 0.5 * math.sin(f / n * 2 * math.pi)
        img = new(w, h)
        g = np.clip(1 - radial(w, h, 16, 16, 15), 0, 1) * 0.5
        paste(img, layer(g, "#b49aff"), 0, 0)
        rx, ry = 9 + 2 * p, 7 - 1.5 * p
        bell = ellipse_mask(w, h, 16, 16, rx, ry) & (np.mgrid[0:h, 0:w][0] < 16)
        img[bell] = col("#c8b4ff", 210)
        inner = ellipse_mask(w, h, 16, 15, rx - 3, ry - 2.5) & bell
        img[inner] = col("#ece4ff", 230)
        for k in (-1, 0, 1):
            pts = [(16 + k * 4 + math.sin(t * 5 + f + k) * 1.6, 16 + t * (24 - 4 * p)) for t in np.linspace(0, 1, 16)]
            m = tmask(w, h, pts, 0.6)
            img[m & (img[..., 3] < 200)] = col("#c8b4ff", 170)
        frames.append(img)
    return strip(frames)


def wreck_mast():
    """The broken mast of the sunken galleon and its yards (a dark silhouette behind the fight)."""
    w, h = 128, 192
    img = new(w, h)
    c = "#16242e"
    stroke(img, [(4 + t * 108, h - 2 - t * (h - 12)) for t in np.linspace(0, 1, 60)],
           [4.5 - 1.5 * t for t in np.linspace(0, 1, 60)], c)
    for (t0, l) in ((0.5, 30), (0.78, 24)):
        x, y = 4 + t0 * 108, h - 2 - t0 * (h - 12)
        stroke(img, [(x - l * 0.55, y + l * 0.12), (x + l * 0.55, y - l * 0.12)], 1.8, c)
        stroke(img, [(x - l * 0.55, y + l * 0.12), (x - l * 0.3, y + l * 0.9)], 0.6, "#1c2c36")
    for k in range(5):
        y = h - 30 - k * 26
        stroke(img, [(10 + k * 18, y), (40 + k * 16, y + 22)], 0.5, "#1c2c36")
    return img


def wreck_rib():
    """A rib of the hull seen from below, hanging from the planks and curving away."""
    w, h = 40, 112
    pts = bezier((6, 0), (22, 30), (30, h - 4), 40)
    m = tmask(w, h, pts, [5 - 3 * t for t in np.linspace(0, 1, 40)])
    img = shade_mask(m, WOOD_D, sigma=1.6, ambient=0.45, contrast=0.8)
    return outline(img, "#060a0c")


def plank_band():
    """The planks of a hull (a ceiling of wood: dark seams, nails)."""
    w, h = 64, 16
    img = new(w, h)
    noise = fbm(w, h, 8, 3, seed=97)
    tone = np.clip(0.35 + 0.5 * noise, 0, 1)
    pal = np.array([col(c) for c in WOOD[1:5]], np.uint8)
    img[:] = pal[np.clip((tone * 3.99).astype(int), 0, 3)]
    for x in range(0, w, 13):
        img[:, x] = col("#140a06")
    img[5, :] = col("#1a0e08")
    img[11, :] = col("#1a0e08")
    for x in range(4, w, 13):
        put(img, x, 2, "#8a7a5a")
        put(img, x, 13, "#8a7a5a")
    return img


# ------------------------------------------------------------------ Phénix
def dawn_sun():
    """A pale sun of dawn, its rays turning slowly (4 frames)."""
    s, n = 128, 4
    frames = []
    for f in range(n):
        img = new(s, s)
        d = radial(s, s, 64, 64, 1.0)
        halo = np.clip(1 - (d - 16) / 46, 0, 1) ** 1.8 * 0.7
        paste(img, layer(halo, "#ffd27a"), 0, 0)
        for i in range(12):
            a = i / 12 * 2 * math.pi + f / n * (2 * math.pi / 12)
            pts = [(64 + math.cos(a) * r, 64 + math.sin(a) * r) for r in np.linspace(22, 60, 16)]
            m = tmask(s, s, pts, [1.6 - 1.2 * t for t in np.linspace(0, 1, 16)])
            img[m & (d > 18)] = col("#fff0c8", 120)
        core = np.clip(1 - (d - 14) / 6, 0, 1)
        paste(img, layer(core, "#fff6d8"), 0, 0)
        img[d < 15] = col("#fff1c0")
        frames.append(img)
    return strip(frames)


def nest_weave():
    """A wall of the nest woven branch over branch (the left one; the level flips it for the right)."""
    w, h = 96, 192
    img = new(w, h)
    for i in range(16):
        y = 6 + i * 11.6
        reach = 64 + (i % 3) * 12
        pts = bezier((0, y), (reach * 0.5, y - 8), (reach, y + 14 - (i % 2) * 10), 24)
        stroke(img, pts, [3.4 - 2.2 * t for t in np.linspace(0, 1, 24)], TWIG[1 + i % 3])
        pts2 = bezier((0, y + 5), (reach * 0.4, y + 10), (reach * 0.8, y + 2), 20)
        stroke(img, pts2, [2.0 - 1.4 * t for t in np.linspace(0, 1, 20)], TWIG[2 + i % 2])
    m = img[..., 3] > 0
    sh = shade_mask(m, TWIG, sigma=1.2, ambient=0.45, contrast=0.9, dither_strength=0.4)
    img[m] = np.where((np.arange(w)[None, :] % 3 == 0)[..., None], img, sh)[m]
    return outline(img, "#120806")


def eggshell_half():
    """Half an eggshell as tall as Nova, its jagged rim, an ember glowing inside."""
    w, h = 64, 48
    img = new(w, h)
    shell = ellipse_mask(w, h, 32, h, 31, 42)
    rim = poly_mask(w, h, [(0, 0), (64, 0)] + [(64 - k * 64 / 6, 16 if k % 2 else 4) for k in range(7)])
    m = shell & ~rim
    paste(img, shade_mask(m, ["#8a7a64", "#b8a888", "#d8ccb0", "#f2e4cc", "#fffaf0"], sigma=3, ambient=0.55,
                          contrast=0.8), 0, 0)
    inner = ellipse_mask(w, h, 32, h + 2, 25, 34) & m
    paste(img, layer(np.where(inner, 0.45, 0) * np.clip(1 - radial(w, h, 32, 40, 22), 0, 1) * 2, "#ffb14a"), 0, 0)
    return outline(img, "#4a3a2a")


def nest_twig():
    """A branch stuck out of the rim of the nest (hanging from its top)."""
    w, h = 40, 36
    img = new(w, h)
    stroke(img, bezier((3, 1), (16, 6), (37, 33), 20), [2.4 - 1.6 * t for t in np.linspace(0, 1, 20)], TWIG[3])
    stroke(img, bezier((18, 11), (24, 10), (30, 6), 10), [1.2 - 0.6 * t for t in np.linspace(0, 1, 10)], TWIG[4])
    m = img[..., 3] > 0
    paste(img, shade_mask(m, TWIG[1:], sigma=1.0, ambient=0.5, contrast=1.0), 0, 0)
    return outline(img, "#120806")


# ------------------------------------------------------------------ Liche
def crypt_niche():
    """A niche of the crypt, a candle of soul burning in it (4 frames)."""
    w, h, n = 32, 40, 4
    base = new(w, h)
    yy, xx = np.mgrid[0:h, 0:w]
    arch = (((xx + 0.5 - 16) / 12) ** 2 + ((yy + 0.5 - 14) / 12) ** 2 <= 1) | ((np.abs(xx + 0.5 - 16) <= 12) & (yy >= 14))
    arch &= yy < h - 2
    frame = (((xx + 0.5 - 16) / 15) ** 2 + ((yy + 0.5 - 14) / 15) ** 2 <= 1) | ((np.abs(xx + 0.5 - 16) <= 15) & (yy >= 14))
    paste(base, shade_mask(frame, ["#2a2636", "#3e3a52", "#5a5674", "#8c86a8"], sigma=1.2, ambient=0.45, contrast=0.9),
          0, 0)
    base[arch] = col("#06040c")
    base[h - 3:h, 1:w - 1] = col("#5a5674")
    base[h - 4, 3:w - 3] = col("#8c86a8")
    frames = []
    for f in range(n):
        img = base.copy()
        fl = [1.0, 0.85, 0.95, 0.75][f]
        g = np.clip(1 - radial(w, h, 16, 26, 11 * fl), 0, 1) * 0.55
        paste(img, layer(g * arch, "#ffd27a"), 0, 0)
        img[30:36, 15:17] = col("#ffe9b0")
        img[29, 15:17] = col("#3a2a1a")
        tip = [(16, 28 - 5 * fl), (14.5, 28), (17.5, 28)]
        img[poly_mask(w, h, tip)] = col("#ffd27a")
        put(img, 16 if f % 2 else 15, 26, "#fff6d0")
        frames.append(img)
    return strip(frames)


# ------------------------------------------------------------------ Titan
def skylight():
    """The glazing of a tooth of the roof (hanging from its top), mullions and amber light."""
    w, h = 12, 64
    img = new(w, h)
    img[:, :] = col("#2a3a44")
    for y in range(0, h, 8):
        img[y:y + 1, :] = col("#14181c")
    img[:, 0] = col("#14181c")
    img[:, w - 1] = col("#14181c")
    g = np.clip(1 - np.mgrid[0:h, 0:w][0] / h, 0, 1) * 0.55
    paste(img, layer(g, "#ffd28c"), 0, 0)
    for y in range(3, h, 8):
        put(img, 3, y, "#fff0c8")
    return img


def light_ray():
    """A ray of amber light falling slantwise from a skylight (tinted by the level)."""
    w, h = 96, 192
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    t = yy / h
    left = 2 + t * (w * 0.55)
    right = 8 + t * (w - 10)
    mid, half = (left + right) / 2, (right - left) / 2
    d = np.abs(xx + 0.5 - mid) / np.maximum(half, 1)
    a = np.clip(1 - d, 0, 1) ** 0.8 * (1 - t) ** 1.1 * 0.5
    return layer(a, "#ffffff")


def foundry_furnace():
    """The mouth of a furnace in the back wall, its fire breathing (6 frames)."""
    w, h, n = 56, 64, 6
    yy, xx = np.mgrid[0:h, 0:w]
    outer = (((xx + 0.5 - 28) / 27) ** 2 + ((yy + 0.5 - 27) / 27) ** 2 <= 1) | ((np.abs(xx + 0.5 - 28) <= 27) & (yy >= 27))
    mouth = (((xx + 0.5 - 28) / 20) ** 2 + ((yy + 0.5 - 30) / 20) ** 2 <= 1) | ((np.abs(xx + 0.5 - 28) <= 20) & (yy >= 30))
    base = shade_mask(outer, ["#1a0e0a", "#2e1a12", "#4a2a1a", "#6a3e24"], sigma=2.0, ambient=0.45, contrast=0.8)
    for k in range(-3, 4):
        a = math.pi / 2 + k * 0.38
        stroke(base, [(28 - math.cos(a) * 20, 30 - math.sin(a) * 20), (28 - math.cos(a) * 27, 27 - math.sin(a) * 27)],
               0.6, "#140a06")
    outline(base, "#0a0503")
    frames = []
    for f in range(n):
        img = base.copy()
        fl = 0.75 + 0.25 * math.sin(f / n * 2 * math.pi)
        img[mouth] = col("#1a0a04")
        g = np.clip(1 - radial(w, h, 28, 52, 22 * fl, 26 * fl), 0, 1)
        tone = np.clip(g * 1.3, 0, 1)
        pal = np.array([col(c) for c in FIRE], np.uint8)
        idx = np.clip((tone * 5.99).astype(int), 0, 5)
        fire = mouth & (g > 0.05)
        img[fire] = pal[idx][fire]
        # tongues of flame licking up from the coals
        for k in range(5):
            x = 13 + k * 7.5 + ((f * 3 + k * 5) % 4) * 0.5
            top = 40 - 12 * fl - ((k * 7 + f * 3) % 7)
            sway = 2.0 * math.sin(f + k)
            tongue = poly_mask(w, h, [(x - 3.2, 60), (x + 3.2, 60), (x + 1.2 + sway, top + 6), (x + sway, top)])
            img[tongue & mouth] = col(FIRE[3])
            core = poly_mask(w, h, [(x - 1.6, 60), (x + 1.6, 60), (x + sway * 0.6, top + 8)])
            img[core & mouth] = col(FIRE[4])
        img[58:62][mouth[58:62]] = col(FIRE[5])
        frames.append(img)
    return strip(frames)


def foundry_gear():
    """A great gear of the hall turning (8 frames: one eighth of a tooth each; flipped, it turns back)."""
    s, n, teeth = 96, 8, 12
    yy, xx = np.mgrid[0:s, 0:s].astype(np.float32)
    dx, dy = xx + 0.5 - 48, yy + 0.5 - 48
    r = np.sqrt(dx * dx + dy * dy)
    frames = []
    for f in range(n):
        a = np.arctan2(dy, dx) - f / n * (2 * math.pi / teeth)
        tooth = (np.cos(a * teeth) > 0.1) & (r < 47) & (r >= 38)
        body = (r < 39) & (r >= 9)
        spokes = np.zeros_like(body)
        for k in range(5):
            b = k / 5 * 2 * math.pi + f / n * (2 * math.pi / teeth)
            spokes |= (np.abs(dx * math.sin(b) - dy * math.cos(b)) < 3.2) & ((dx * math.cos(b) + dy * math.sin(b)) > 0)
        m = tooth | (body & ((r >= 31) | spokes)) | ((r < 12) & (r >= 5))
        img = shade_mask(m, STEEL, sigma=1.6, ambient=0.45, contrast=0.9, dither_strength=0.3)
        for k in range(5):
            b = k / 5 * 2 * math.pi + 0.6 + f / n * (2 * math.pi / teeth)
            put(img, 48 + math.cos(b) * 35, 48 + math.sin(b) * 35, "#a89a88")
        frames.append(outline(img, "#0c0806"))
    return strip(frames)


def foundry_ladle():
    """The ladle of the hall hanging from its chains (pivot at the top)."""
    w, h = 64, 40
    img = new(w, h)
    stroke(img, [(14, 0), (10, 18)], 0.9, IRON[4])
    stroke(img, [(50, 0), (54, 18)], 0.9, IRON[4])
    body = poly_mask(w, h, [(6, 18), (58, 18), (52, 38), (12, 38)])
    paste(img, shade_mask(body, ["#2a1e1a", "#4a3a34", "#6a5650", "#8a7468"], sigma=2, ambient=0.45, contrast=0.9), 0, 0)
    img[18:20, 4:60] = col("#8a7468")
    img[17, 8:56] = col("#ffd27a")
    paste(img, layer(np.clip(1 - radial(w, h, 32, 17, 22, 5), 0, 1) * 0.8, "#ffb14a"), 0, 0)
    return outline(img, "#0c0806")


def molten_pour():
    """A thread of molten metal pouring down (4 frames, hanging from its top)."""
    w, h, n = 16, 128, 4
    frames = []
    for f in range(n):
        img = new(w, h)
        yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
        wob = 0.6 * np.sin(yy * 0.35 - f * 1.6)
        half = 2.6 - 1.2 * (yy / h)
        core = np.abs(xx + 0.5 - 8 - wob) <= half
        fade = np.clip(1.15 - yy / h, 0, 1)
        img[core] = col("#ffb14a")
        hot = np.abs(xx + 0.5 - 8 - wob) <= half * 0.45
        img[hot] = col("#fff0b0")
        img[..., 3] = (img[..., 3] * fade).astype(np.uint8)
        for k in range(4):
            y = (f * 32 + k * 31) % h
            put(img, 8 + (k % 2) * 2 - 1, y, "#fff6d0")
        frames.append(img)
    return strip(frames)


def lattice_tower():
    """A tower of steel lattice holding the catwalks (behind the ledges)."""
    w, h = 64, 160
    img = new(w, h)
    c = "#4a3a34"
    stroke(img, [(3, 0), (3, h)], 1.6, c)
    stroke(img, [(w - 4, 0), (w - 4, h)], 1.6, c)
    for y in range(0, h, 16):
        stroke(img, [(3, y), (w - 4, y + 16)], 0.8, "#3a2e2a")
        stroke(img, [(w - 4, y), (3, y + 16)], 0.8, "#3a2e2a")
        stroke(img, [(3, y), (w - 4, y)], 1.0, c)
    for y in range(4, h, 16):
        put(img, 3, y, "#8a7468")
        put(img, w - 4, y, "#8a7468")
    return img


def catwalk_rail():
    """A railing of a catwalk (2 tiles long, standing on the ledge)."""
    w, h = 32, 16
    img = new(w, h)
    img[1:3, :] = col(STEEL[3])
    img[1, :] = col(STEEL[4])
    for x in (2, 17):
        img[1:h, x:x + 2] = col(STEEL[2])
        img[1:h, x] = col(STEEL[4])
    img[8, :] = col(STEEL[2])
    return img


def hazard_band():
    """Hazard stripes (yellow and black) under a girder or along a catwalk."""
    w, h = 32, 8
    img = new(w, h)
    yy, xx = np.mgrid[0:h, 0:w]
    stripe = ((xx + yy) // 4) % 2 == 0
    img[stripe] = col("#e0b030")
    img[~stripe] = col("#2a2a30")
    img[0, :] = col("#14141a")
    img[h - 1, :] = col("#14141a")
    return img


def catwalk_deck():
    """The deck of a hanging catwalk: a grating over a hazard stripe (hanging from its top)."""
    w, h = 32, 12
    img = new(w, h)
    img[0:4] = hazard_band()[2:6]
    img[4:10, :] = col(STEEL[2])
    for x in range(0, w, 3):
        img[5:9, x] = col(STEEL[0])
    img[4, :] = col(STEEL[4])
    img[10:12, :] = col(STEEL[1])
    return img


# ------------------------------------------------------------------ Singularis
def collapsed_heart():
    """The collapsed heart of the star: a black disk in its disk of light, turning (4 frames)."""
    w, h, n = 192, 80, 4
    frames = []
    for f in range(n):
        img = new(w, h)
        d = radial(w, h, 96, 40, 1.0)
        paste(img, layer(np.clip(1 - d / 60, 0, 1) ** 2 * 0.6, "#ff7a3a"), 0, 0)
        paste(img, layer(np.clip(1 - d / 28, 0, 1) ** 1.5 * 0.7, "#ffe0a0"), 0, 0)
        yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
        ang = -0.18
        rx_ = (xx + 0.5 - 96) * math.cos(ang) + (yy + 0.5 - 40) * math.sin(ang)
        ry_ = -(xx + 0.5 - 96) * math.sin(ang) + (yy + 0.5 - 40) * math.cos(ang)
        theta = np.arctan2(ry_, rx_)
        for k, (rx, ry, c) in enumerate(((52, 13, "#ffc878"), (72, 18, "#ff9a50"), (92, 23, "#e8603a"))):
            e = np.sqrt((rx_ / rx) ** 2 + (ry_ / ry) ** 2)
            band = np.abs(e - 1) < (0.07 - k * 0.012)
            shimmer = 0.6 + 0.4 * np.cos(theta * 3 + f / n * 2 * math.pi + k)
            img[band] = np.concatenate([np.array(col(c)[:3], np.uint8)[None, :].repeat(band.sum(), 0),
                                        (255 * (0.55 + 0.45 * shimmer[band]) * (1 - k * 0.15))[:, None].astype(np.uint8)],
                                       axis=1)
        img[d < 21.5] = col("#ffe8c0")
        img[d < 20] = col("#000000")
        frames.append(img)
    return strip(frames)


def star_prominence():
    """A loop of plasma rising out of the star's wall and falling back (4 frames)."""
    w, h, n = 64, 96, 4
    frames = []
    for f in range(n):
        img = new(w, h)
        hh = (h - 6) * (0.8 + 0.2 * math.sin(f / n * 2 * math.pi))
        pts = bezier((8, h), (0, h - hh * 1.3), (64, h - hh * 1.3), 48, (56, h))
        m_out = tmask(w, h, pts, 5.0)
        m_in = tmask(w, h, pts, 2.0)
        paste(img, layer(np.where(m_out, 0.55, 0), "#ff8c3c"), 0, 0)
        img[m_in] = col("#ffdc96", 200)
        frames.append(img)
    return strip(frames)


def shell_seam():
    """A seam of the star's shell glowing and pulsing, rising from its edge (4 frames)."""
    w, h, n = 16, 48, 4
    frames = []
    for f in range(n):
        a = 0.5 + 0.5 * math.sin(f / n * 2 * math.pi)
        img = new(w, h)
        pts = [(8, h - 1), (12, h - 17), (6, h - 33), (9, h - 47)]
        path = []
        for p0, p1 in zip(pts[:-1], pts[1:]):
            path += [(p0[0] + (p1[0] - p0[0]) * t, p0[1] + (p1[1] - p0[1]) * t) for t in np.linspace(0, 1, 10)]
        glow = tmask(w, h, path, 3.0)
        paste(img, layer(np.where(glow, 0.25 + 0.3 * a, 0), "#ffb04a"), 0, 0)
        core = tmask(w, h, path, 1.0)
        img[core] = col("#ffd28c", int(150 + 105 * a))
        frames.append(img)
    return strip(frames)


# name: (painter, frames, fps, pivot, glow or None)  glow = (colour, radius, (ox, oy))
SPRITES = {
    "black_sun": (black_sun, 4, 3, "center", ("#ff5ad2", 70, (0, 0))),
    "obsidian_needle": (obsidian_needle, 1, 0, "bottom", None),
    "geode_bands": (geode_bands, 1, 0, "bottom", None),
    "rune_menhir": (rune_menhir, 6, 4, "bottom", ("#5ac8ff", 20, (0, -48))),
    "rune_glyph": (rune_glyph, 6, 3, "center", ("#5ac8ff", 12, (0, 0))),
    "geode_crystal": (geode_crystal, 1, 0, "top", ("#9ae0ff", 14, (0, 26))),
    "porthole": (porthole, 1, 0, "center", ("#9ae8ff", 22, (0, 0))),
    "light_shaft": (light_shaft, 1, 0, "top", None),
    "kelp": (kelp, 1, 0, "bottom", None),
    "jellyfish": (jellyfish, 6, 5, "center", ("#b49aff", 26, (0, -6))),
    "wreck_mast": (wreck_mast, 1, 0, "bottom", None),
    "wreck_rib": (wreck_rib, 1, 0, "top", None),
    "plank_band": (plank_band, 1, 0, "top", None),
    "dawn_sun": (dawn_sun, 4, 2, "center", ("#ffd27a", 70, (0, 0))),
    "nest_weave": (nest_weave, 1, 0, "bottom", None),
    "eggshell_half": (eggshell_half, 1, 0, "bottom", ("#ffb14a", 22, (0, -14))),
    "nest_twig": (nest_twig, 1, 0, "top", None),
    "crypt_niche": (crypt_niche, 4, 6, "bottom", ("#ffd27a", 14, (0, -14))),
    "skylight": (skylight, 1, 0, "top", None),
    "light_ray": (light_ray, 1, 0, "top", None),
    "foundry_furnace": (foundry_furnace, 6, 8, "bottom", ("#ff7a2a", 34, (0, -18))),
    "foundry_gear": (foundry_gear, 8, 6, "center", None),
    "foundry_ladle": (foundry_ladle, 1, 0, "top", ("#ffb14a", 18, (0, 17))),
    "molten_pour": (molten_pour, 4, 8, "top", ("#ffb14a", 16, (0, 60))),
    "lattice_tower": (lattice_tower, 1, 0, "bottom", None),
    "catwalk_rail": (catwalk_rail, 1, 0, "bottom", None),
    "hazard_band": (hazard_band, 1, 0, "top", None),
    "catwalk_deck": (catwalk_deck, 1, 0, "top", None),
    "collapsed_heart": (collapsed_heart, 4, 3, "center", ("#ff7a3a", 60, (0, 0))),
    "star_prominence": (star_prominence, 4, 3, "bottom", ("#ff8c3c", 26, (0, -40))),
    "shell_seam": (shell_seam, 4, 4, "bottom", ("#ffb04a", 10, (0, -24))),
}
# Sprites hanging from their top (validate.py).
TOP_PIVOT = [n for n, s in SPRITES.items() if s[3] == "top"]
FRAMES = {n: s[1] for n, s in SPRITES.items() if s[1] > 1}


def build():
    return build_atlas(SPRITES, TEXTURE, atlas_w=ATLAS_W)


def generate():
    atlas, meta = build()
    return [save_png(atlas, TEXTURE), save_json(meta, "sprites/decor/confins_decor.json")]
