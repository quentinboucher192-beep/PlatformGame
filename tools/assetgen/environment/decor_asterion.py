"""Decor atlas of Asterion's arenas and vestiaires (2.140): sprites/decor/asterion_decor.png + .json.

The props the validated mockup « Arènes d'Asterion » draws in the eight arenas of the titan and in their lair's
vestiaires (docs/RAIDS.md §13 ter), which had no sprite in the game (placed by tools/levelgen/raid_*.py and
raid_vestiaires.py, display only):
  · Crâne (Skullmaw): asterion_croc (the dome's fangs), asterion_crocs (a pair at the foot of a vault's arch),
    asterion_orbite (an eye socket, its light wandering), asterion_fosse_nasale, asterion_colonne (a spine);
  · Bras gauche (Dreadfang): asterion_aurore (three ribbons of aurora, laid side by side);
  · Bras droit (Pyroclast): asterion_volcan (a smoking cone in the back), asterion_coulee (a vein of lava on a wall);
  · Torse (Heartbreaker): asterion_vertebre (the spine along the ceiling), asterion_cote_1 … _4 (its four ribs, the
    left ones; the level flips them for the right), asterion_cote_debout (a rib standing), asterion_coeur (the
    titan's heart beating), asterion_veine (a vein that pulses, laid end to end);
  · Abdomen (Voidworm): asterion_villosite (a tendril hanging from the ceiling), asterion_arche_chair (an arch of
    flesh), asterion_goutte (a drop of acid that falls);
  · Jambe gauche (Graviton): asterion_planetarium (the orrery in the back), asterion_casier (a panel of the capsule,
    its light);
  · Jambe droite (Titanus): asterion_cables (the bridge's cable and its hangers between the pylons), asterion_hauban
    (a backstay), asterion_treillis (the truss under the deck), asterion_banniere (a banner of the bridgehead);
  · Cœur: asterion_traine (a star drawn toward the back), asterion_coeur again (the backdrop of the chamber).
The themed doors (the iris of the Heart, the skull's jaw…) are not here: they come with the doors' work.
Large pieces (ribs, cables, volcano, orrery) are drawn at a reduced size and stretched by the level (decor rect),
as decor_confins.py does. Animated sprites lay their frames horizontally (format of decor.py). Deterministic.
Run: python3 tools/assetgen/environment/generate.py decor_asterion
"""
import math

import numpy as np

from decor import build_atlas
from helpers import (bezier, col, dither_alpha, ellipse_mask, new, outline, paste, poly_mask, put, save_json, save_png,
                     shade_mask)

ATLAS_W = 1024
TEXTURE = "sprites/decor/asterion_decor.png"
TAU = 2 * math.pi

# Bone of the skull (violet shadows, the dome's light), bone of the thorax (warm), flesh, gut, lava.
BONE_P = ["#3a2c46", "#685a7c", "#9a8ea6", "#c8bcae", "#e8dcc8", "#fbf4e4"]
BONE_W = ["#3a2620", "#6a5040", "#9a806a", "#c6ae96", "#e4d2bc", "#f8ecdc"]
FLESH = ["#22040e", "#4e0a20", "#801432", "#b42242", "#e2445e", "#ff94a8"]
GUT = ["#1c0a0e", "#3c161e", "#60262e", "#884048", "#ae646c", "#d4949a"]
MAUVE = ["#24101e", "#4a2440", "#74405e", "#a06a86", "#c896ae"]
FIRE = ["#7a1a08", "#c8401a", "#ff7a2a", "#ffb14a", "#ffe08a", "#fff6d0"]
INK_P = "#1a0c22"
INK_W = "#1c0c0a"


# ------------------------------------------------------------------ helpers
def layer(alpha, c):
    """An RGBA image of colour c with a float alpha field (dithered to a few levels)."""
    h, w = alpha.shape
    img = new(w, h)
    img[..., :3] = col(c)[:3]
    img[..., 3] = dither_alpha(alpha)
    return img


def soft(alpha, c):
    """An RGBA image of colour c with a smooth alpha field (for light: auroras, glows)."""
    h, w = alpha.shape
    img = new(w, h)
    img[..., :3] = col(c)[:3]
    img[..., 3] = (np.clip(alpha, 0, 1) * 255).astype(np.uint8)
    return img


def radial(w, h, cx, cy, rx, ry=None):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    ry = rx if ry is None else ry
    return np.sqrt(((xx + 0.5 - cx) / rx) ** 2 + ((yy + 0.5 - cy) / ry) ** 2)


def strip(frames):
    """Frames side by side (one animated sprite)."""
    return np.concatenate(frames, axis=1)


def path_field(w, h, pts):
    """Distance (px) of every pixel centre to the polyline through pts, and where along it (0..1) the nearest point is."""
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    xx += 0.5
    yy += 0.5
    d = np.full((h, w), 1e9, np.float32)
    s = np.zeros((h, w), np.float32)
    lens = [math.hypot(x1 - x0, y1 - y0) for (x0, y0), (x1, y1) in zip(pts[:-1], pts[1:])]
    total = max(1e-6, sum(lens))
    acc = 0.0
    for ((x0, y0), (x1, y1)), ln in zip(zip(pts[:-1], pts[1:]), lens):
        vx, vy = x1 - x0, y1 - y0
        l2 = max(1e-9, vx * vx + vy * vy)
        t = np.clip(((xx - x0) * vx + (yy - y0) * vy) / l2, 0, 1)
        dd = np.hypot(xx - (x0 + t * vx), yy - (y0 + t * vy))
        better = dd < d
        d = np.where(better, dd, d)
        s = np.where(better, (acc + t * ln) / total, s)
        acc += ln
    return d, s


def tube(w, h, pts, r0, r1=None):
    """Mask of a stroke through pts whose radius goes from r0 to r1."""
    d, s = path_field(w, h, pts)
    r1 = r0 if r1 is None else r1
    return d <= r0 + (r1 - r0) * s


def shaded(m, ramp, ink, sigma=2.0, ambient=0.5, contrast=0.8):
    img = shade_mask(m, ramp, sigma=sigma, ambient=ambient, contrast=contrast)
    return outline(img, ink)


def tint_where(img, m, c, a):
    """Mixes colour c into the opaque pixels of `img` under the float field a (0..1)."""
    cc = np.array(col(c)[:3], np.float32)
    f = img[..., :3].astype(np.float32)
    k = (np.clip(a, 0, 1) * m)[..., None]
    img[..., :3] = np.clip(f * (1 - k) + cc * k, 0, 255).astype(np.uint8)
    return img


# ------------------------------------------------------------------ Crâne (Skullmaw)
def croc():
    """A fang of the skull's dome, its root at the top (in the wall), its tip down (the level turns it inward)."""
    w, h = 30, 52
    left = bezier((2, 0), (3, 26), (14.5, 51), 24)
    right = bezier((28, 0), (27.5, 28), (16.5, 51), 24)
    m = poly_mask(w, h, left + right[::-1])
    img = shade_mask(m, BONE_P, sigma=2.2, ambient=0.62, contrast=0.9)
    yy, xx = np.mgrid[0:h, 0:w]
    tint_where(img, m, BONE_P[1], np.clip(1 - yy / 7.0, 0, 1) * 0.7)  # its root, in the shadow of the wall
    sheen = tube(w, h, bezier((8, 4), (8.5, 24), (14, 44), 24), 1.6, 0.6) & m  # a sheen down its front
    tint_where(img, sheen, BONE_P[5], 0.6)
    put(img, 20, 16, BONE_P[2])  # a crack
    put(img, 21, 17, BONE_P[2])
    put(img, 21, 18, BONE_P[2])
    return outline(img, "#2a1834")


def crocs():
    """Two small fangs at the foot of a vault's arch (hanging from their roots)."""
    w, h = 40, 20
    m = np.zeros((h, w), bool)
    for x0, x1, tip in ((1, 19, (10.5, 18)), (21, 39, (29.5, 19))):
        a = bezier((x0, 0), (x0 + 2, 10), tip, 10)
        b = bezier((x1, 0), (x1 - 1, 11), (tip[0] + 1, tip[1]), 10)
        m |= poly_mask(w, h, a + b[::-1])
    img = shade_mask(m, BONE_P, sigma=1.4, ambient=0.6, contrast=0.9)
    yy = np.mgrid[0:h, 0:w][0]
    tint_where(img, m, BONE_P[1], np.clip(1 - yy / 4.0, 0, 1) * 0.6)
    return outline(img, "#2a1834")


def orbite():
    """An eye socket of the skull in its back wall: a rim of bone lit rose from inside, the dark hollow, and the
    titan's eye-light wandering in it (6 frames)."""
    w, h, n = 168, 128, 6
    cx, cy = 84, 64
    rim_out = ellipse_mask(w, h, cx, cy, 81, 62)
    hollow = ellipse_mask(w, h, cx, cy, 70, 51)
    rim = rim_out & ~hollow
    base = new(w, h)
    paste(base, shade_mask(rim, BONE_P[:5], sigma=3.5, ambient=0.45, contrast=1.0), 0, 0)
    inner_rim = rim & ~ellipse_mask(w, h, cx, cy, 75, 56)
    tint_where(base, inner_rim, "#ff78c8", 0.55)
    depth = np.clip(radial(w, h, cx, cy, 70, 51), 0, 1)
    hol = new(w, h)
    hol[..., :3] = np.stack([18 + 22 * depth, 8 + 6 * depth, 26 + 26 * depth], -1).astype(np.uint8)
    hol[..., 3] = np.where(hollow, 236, 0).astype(np.uint8)
    paste(base, hol, 0, 0)
    for (x, y), (dx, dy), k in (((26, 24), (1, 1), 8), ((136, 106), (-1, -1), 6), ((126, 15), (1, 1), 5)):  # cracks
        for i in range(k):
            put(base, x + dx * i + (i % 2), y + dy * i, BONE_P[1])
    base = outline(base, INK_P)
    frames = []
    for f in range(n):
        img = base.copy()
        a = f / n * TAU
        ex, ey = cx + 20 * math.sin(a), cy + 8 * math.sin(2 * a + 0.6)
        g = np.clip(1 - radial(w, h, ex, ey, 40, 34), 0, 1) ** 1.6
        paste(img, soft(g * 0.8 * hollow, "#ff4fa0"), 0, 0)
        core = np.clip(1 - radial(w, h, ex, ey, 12, 10), 0, 1) ** 1.2
        paste(img, soft(core * hollow, "#ffd0ee"), 0, 0)
        img[ellipse_mask(w, h, ex, ey, 3.4, 3.4) & hollow] = col("#ffffff")
        frames.append(img)
    return strip(frames)


def fosse_nasale():
    """The nasal cavity of the skull under its orbits: a dark hollow ringed with bone, a rose glow at its bottom."""
    w, h = 48, 52
    outer = poly_mask(w, h, [(24, 0), (31, 14), (46, 50), (27, 51), (24, 45), (21, 51), (2, 50), (17, 14)])
    inner = poly_mask(w, h, [(24, 8), (29, 18), (40, 46), (27.5, 46.5), (24, 39), (20.5, 46.5), (8, 46), (19, 18)])
    rim = outer & ~inner
    img = shade_mask(rim, BONE_P[:5], sigma=1.6, ambient=0.5, contrast=1.0)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    hol = new(w, h)
    t = np.clip(yy / h, 0, 1)
    hol[..., :3] = np.stack([16 + 30 * t, 7 + 8 * t, 24 + 24 * t], -1).astype(np.uint8)
    hol[..., 3] = np.where(inner, 236, 0).astype(np.uint8)
    paste(img, hol, 0, 0)
    g = np.clip(1 - radial(w, h, 24, 50, 18, 16), 0, 1) * 0.6
    paste(img, soft(g * inner, "#ff4fa0"), 0, 0)
    tint_where(img, rim & (yy > 30), "#ff78c8", 0.25)
    return outline(img, INK_P)


def colonne():
    """A spine standing in the vestiaire of the skull, from the floor to its vault: vertebrae on a cord."""
    w, h = 28, 272
    img = new(w, h)
    cord = np.zeros((h, w), bool)
    cord[:, 9:19] = True
    paste(img, shade_mask(cord, BONE_P[:4], sigma=1.2, ambient=0.45, contrast=0.8), 0, 0)
    m = np.zeros((h, w), bool)
    for k in range(13):
        y = 8 + k * 21
        m |= ellipse_mask(w, h, 14, y, 12.5, 5.2)                         # its wings
        m |= ellipse_mask(w, h, 14, y + 4, 7.5, 6.5)                      # its body
    m |= poly_mask(w, h, [(5, h), (23, h), (19, h - 9), (9, h - 9)])      # its foot
    m |= ellipse_mask(w, h, 14, 3, 9, 4)                                  # under the vault
    paste(img, shade_mask(m, BONE_P, sigma=1.6, ambient=0.62, contrast=0.9), 0, 0)
    for k in range(13):  # the discs between the vertebrae
        y = 8 + k * 21 + 12
        if y < h - 10:
            img[y:y + 2, 10:18] = col("#8a4a6a")
    return outline(img, "#2a1834")


# ------------------------------------------------------------------ Bras gauche (Dreadfang)
def aurore():
    """A curtain of aurora: three ribbons (green, blue, violet) waving (6 frames), fading out at both ends so that the
    level overlaps several (each one waves at its own pace)."""
    w, h, n = 160, 96, 6
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    ends = np.clip(np.sin(np.pi * (xx + 0.5) / w) * 1.6, 0, 1) ** 1.3
    frames = []
    for f in range(n):
        img = new(w, h)
        ph = f / n * TAU
        for k, (c, m_, base, amp, sp) in enumerate((("#5fffc4", 1, 30, 9, 1), ("#6ad0ff", 2, 48, 7, -1), ("#b48cff", 1, 66, 8, 1))):
            yc = base + amp * np.sin(xx / w * TAU * m_ + k * 1.7 + sp * ph)
            below = np.clip(1 - (yy - yc) / 3.0, 0, 1) * (yy >= yc)      # a bright lower edge
            above = np.clip(1 - (yc - yy) / 16.0, 0, 1) ** 1.4 * (yy < yc)  # the curtain fading upward
            rays = 0.7 + 0.3 * np.sin(xx / w * TAU * 9 + k + ph * (2 if k % 2 else -2))
            a = (below * 0.55 + above * 0.38 * rays) * (0.85 + 0.15 * np.sin(ph + k)) * ends
            paste(img, soft(a, c), 0, 0)
        frames.append(img)
    return strip(frames)


# ------------------------------------------------------------------ Bras droit (Pyroclast)
def volcan():
    """A volcano in the back of the caldera: a dark cone, its crater glowing, lava running down its flanks."""
    w, h = 512, 140
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    left = [(0, h)] + [(x, h - (h - 6) * ((x / 234.0) ** 1.35)) for x in np.linspace(0, 234, 40)]
    right = [(x, 12 + (h - 12) * (((x - 296) / (w - 296)) ** 0.75)) for x in np.linspace(296, w, 40)] + [(w, h)]
    rim = [(234, 6), (244, 2), (262, 4), (280, 1), (296, 12)]
    m = poly_mask(w, h, left + rim + right)
    noise = np.sin(xx * 0.21) * np.sin(yy * 0.17 + xx * 0.05) * 0.06
    img = shade_mask(m, ["#120404", "#200806", "#2e0e0a", "#401610", "#5a2214"], sigma=6, ambient=0.42, contrast=0.7,
                     extra=noise)
    img[..., 3] = np.where(m, 232, 0).astype(np.uint8)
    # the crater's lip and the glow of its throat
    crater = poly_mask(w, h, [(238, 7), (262, 9), (292, 13), (262, 16), (240, 12)])
    img[crater] = col("#ff9a3c", 240)
    g = np.clip(1 - radial(w, h, 264, 12, 60, 34), 0, 1) ** 1.8 * 0.55
    paste(img, soft(g * m, "#ff6a2a"), 0, 0)
    # lava running down its flanks
    for x0, x1, k in ((246, 182, 0), (258, 236, 1), (284, 340, 2), (270, 300, 3)):
        pts = bezier((x0, 12), ((x0 + x1) / 2 + (6 if k % 2 else -6), 60), (x1, 118 - 18 * (k % 2)), 30)
        d, s = path_field(w, h, pts)
        core = (d <= 1.4 - 0.6 * s) & m
        img[core] = col("#ffb14a")
        paste(img, soft(np.clip(1 - d / 6.0, 0, 1) * (1 - s) * 0.5 * m, "#ff5a1a"), 0, 0)
    img[crater & (yy < 10)] = col("#ffe08a")
    foot = np.clip((h - 1 - yy) / 34.0, 0, 1)  # its foot fading into the caldera's haze (no edge in mid-air)
    img[..., 3] = (img[..., 3] * foot).astype(np.uint8)
    return img


def coulee():
    """A vein of lava running down a wall of basalt, glowing in pulses (4 frames, hanging from its top)."""
    w, h, n = 48, 288, 4
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    pts = [(24 + 13 * math.sin(y * 0.9 / 16.0) * (0.4 + 0.6 * abs(math.sin(y * 0.013))), y) for y in np.linspace(0, h, 160)]
    d, s = path_field(w, h, pts)
    frames = []
    for f in range(n):
        img = new(w, h)
        wave = 0.6 + 0.4 * np.cos((s * 3 - f / n) * TAU)
        paste(img, soft(np.clip(1 - d / 9.0, 0, 1) ** 1.5 * 0.45 * wave, "#ff5a1a"), 0, 0)
        outer = d <= 2.6
        img[outer] = col("#c8401a")
        core = d <= 1.3
        hot = core & (wave > 0.75)
        img[core] = col("#ff7a2a")
        img[hot] = col("#ffd27a")
        frames.append(img)
    return strip(frames)


# ------------------------------------------------------------------ Torse (Heartbreaker)
def vertebre():
    """A vertebra of the thorax's spine seen from inside: its body, its wings, its spine up into the ceiling."""
    w, h = 36, 30
    m = ellipse_mask(w, h, 18, 19, 9.5, 8.5)
    m |= poly_mask(w, h, [(2, 14), (12, 12), (24, 12), (34, 14), (33, 19), (24, 17), (12, 17), (3, 19)])
    m |= poly_mask(w, h, [(15, 11), (16, 0), (20, 0), (21, 11)])
    m |= ellipse_mask(w, h, 18, 10, 6, 4)
    img = shade_mask(m, BONE_W, sigma=1.6, ambient=0.6, contrast=0.9)
    img[ellipse_mask(w, h, 18, 10, 2.6, 2)] = col("#2a1010")  # the canal
    yy = np.mgrid[0:h, 0:w][0]
    img[(yy == 27) & ellipse_mask(w, h, 18, 19, 9.5, 8.5)] = col(BONE_W[1])
    return outline(img, INK_W)


# The thorax's four ribs (the mockup's, left side): from the spine (sx, 1.5) to the wall (3, 9 + 6.5 k), board tiles.
RIB_SCALE = 16  # pixels per board tile (half the game's 32: the level stretches them twice)


def rib_curve(k):
    sx = 42 - (4 + 8 * k)
    return (sx, 1.5), (6 + 0.5 * k, 2 + 5 * k), (3, 9 + 6.5 * k)


def rib_box(k):
    """The sprite's box in board tiles: (x0, y0, x1, y1)."""
    p0, c, p2 = rib_curve(k)
    pad = 0.8
    return 3 - pad, 1.5 - pad, p0[0] + pad, p2[1] + pad


def _cote(k):
    def paint():
        x0, y0, x1, y1 = rib_box(k)
        w, h = int(round((x1 - x0) * RIB_SCALE)), int(round((y1 - y0) * RIB_SCALE))
        p0, c, p2 = rib_curve(k)
        to = lambda p: ((p[0] - x0) * RIB_SCALE, (p[1] - y0) * RIB_SCALE)
        pts = bezier(to(p0), to(c), to(p2), 90)
        d, s = path_field(w, h, pts)
        r = 0.45 * RIB_SCALE * (1.05 - 0.2 * s)
        bone = d <= r
        img = shade_mask(bone, BONE_W, sigma=2.4, ambient=0.6, contrast=0.9)
        # its sheen along the top of the bone, its knob at the wall
        sheen = (d <= r * 0.35) & bone
        tint_where(img, sheen, BONE_W[5], 0.35)
        re = 0.45 * RIB_SCALE * 0.85
        knob = ellipse_mask(w, h, *to(p2), re * 1.35, re * 1.2)
        kn = shade_mask(knob, BONE_W, sigma=1.6, ambient=0.6, contrast=0.9)
        paste(img, kn, 0, 0)
        img = outline(img, INK_W)
        dark = (d <= r + 3.2) & (img[..., 3] == 0)  # the mockup's dark edge around the bone
        img[dark] = col("#46201e", 200)
        return img
    return paint


def cote_debout():
    """A rib standing in the vestiaire of the thorax, from the floor up to its vault (an S of bone)."""
    w, h = 112, 288
    ox = 56  # the foot at the middle (the pivot)
    to = lambda p: (ox + p[0] * 16, h - 4 + (p[1] - 24) * 16)
    pts = bezier(to((0, 24)), to((-1.2, 18)), to((0.2, 11)), 60, to((3, 6.5)))
    d, s = path_field(w, h, pts)
    r = 6.0 * (1.05 - 0.25 * s)
    bone = d <= r
    img = shade_mask(bone, BONE_W, sigma=2.0, ambient=0.6, contrast=0.9)
    groove = (np.abs(d - 1.5) < 0.7) & bone & (s > 0.08)
    tint_where(img, groove, "#78584a", 0.55)
    foot = ellipse_mask(w, h, ox, h - 4, 8, 4)
    paste(img, shade_mask(foot, BONE_W, sigma=1.2, ambient=0.5, contrast=0.9), 0, 0)
    return outline(img, INK_W)


def _heart_mask(w, h, cx, cy, s):
    """The titan's heart: a body tilted to the left, its apex low, its great vessels on top."""
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    a = math.radians(-16)
    u = ((xx + 0.5 - cx) * math.cos(a) + (yy + 0.5 - cy) * math.sin(a)) / (30 * s)
    v = (-(xx + 0.5 - cx) * math.sin(a) + (yy + 0.5 - cy) * math.cos(a)) / (30 * s)
    v = -v + 0.15
    body = (u * u + v * v - 1) ** 3 - u * u * v ** 3 <= 0
    vessels = np.zeros((h, w), bool)
    for pts, r0, r1 in ((bezier((cx - 2 * s, cy - 18 * s), (cx + 4 * s, cy - 44 * s), (cx + 22 * s, cy - 30 * s), 24), 6.5 * s, 5 * s),
                        (bezier((cx - 12 * s, cy - 16 * s), (cx - 18 * s, cy - 34 * s), (cx - 28 * s, cy - 36 * s), 20), 5 * s, 3.5 * s),
                        ([(cx + 4 * s, cy - 36 * s), (cx + 6 * s, cy - 42 * s)], 2.4 * s, 2 * s),
                        ([(cx + 12 * s, cy - 36 * s), (cx + 16 * s, cy - 41 * s)], 2.2 * s, 1.8 * s)):
        vessels |= tube(w, h, pts, r0, r1)
    return body, vessels


def coeur():
    """The titan's heart beating (6 frames: a strong beat and a weaker one), its vessels lighting at each beat."""
    w, h, n, K = 168, 154, 6, 1.75
    beat = [0.0, 1.0, 0.4, 0.75, 0.25, 0.0]
    frames = []
    for f in range(n):
        b = beat[f]
        s = K * (1.0 + 0.07 * b)
        cx, cy = 46 * K, 50 * K
        body, vessels = _heart_mask(w, h, cx, cy, s)
        img = new(w, h)
        paste(img, shade_mask(vessels & ~body, ["#3a0816", "#6a1028", "#9a1c3a", "#c83a58", "#f07890"], sigma=2.0,
                              ambient=0.55, contrast=0.9), 0, 0)
        paste(img, shade_mask(body, FLESH, sigma=4.5, ambient=0.52 + 0.08 * b, contrast=0.95), 0, 0)
        # its coronary vessels, glowing with the beat
        vein = np.zeros((h, w), bool)
        for pts in (bezier((cx - 4 * s, cy - 20 * s), (cx - 10 * s, cy), (cx - 6 * s, cy + 22 * s), 24),
                    bezier((cx + 6 * s, cy - 18 * s), (cx + 18 * s, cy - 4 * s), (cx + 10 * s, cy + 14 * s), 24),
                    bezier((cx - 9 * s, cy - 4 * s), (cx - 20 * s, cy + 2 * s), (cx - 22 * s, cy + 8 * s), 16)):
            vein |= tube(w, h, pts, 1.6, 1.0)
        vein &= body
        img[vein] = col("#ff9ab0" if b > 0.5 else "#5a0a1e")
        img = outline(img, "#12020a")
        halo = new(w, h)  # its light, under it (not outlined)
        g = np.clip(1 - radial(w, h, cx, cy - 4 * K, 47 * K, 43 * K), 0, 1) ** 1.5 * (0.2 + 0.35 * b)
        paste(halo, soft(g, "#ff2a55"), 0, 0)
        frames.append(paste(halo, img, 0, 0))
    return strip(frames)


def veine():
    """A vein along a wall, pulsing (4 frames, hanging from its top); its ends meet so that the level stacks them."""
    w, h, n = 16, 128, 4
    pts = [(8 + 3.2 * math.sin(y / h * TAU * 2), y) for y in np.linspace(-2, h + 2, 80)]
    d, s = path_field(w, h, pts)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    branch, bs = path_field(w, h, bezier((8 + 3.2 * math.sin(40 / h * TAU * 2), 40), (13, 52), (15, 66), 12))
    frames = []
    for f in range(n):
        img = new(w, h)
        pulse = np.clip(1 - np.abs(((yy / h) - f / n + 0.5) % 1.0 - 0.5) / 0.18, 0, 1)
        paste(img, soft(np.clip(1 - d / 5.0, 0, 1) * (0.15 + 0.45 * pulse), "#ff2a55"), 0, 0)
        img[d <= 1.7] = col("#7a1230")
        img[branch <= 1.0] = col("#7a1230")
        core = d <= 0.8
        img[core] = col("#b42242")
        img[core & (pulse > 0.4)] = col("#ff6a8a")
        frames.append(img)
    return strip(frames)


# ------------------------------------------------------------------ Abdomen (Voidworm)
def villosite():
    """A tendril of flesh hanging from the bowels' ceiling (the level sways it)."""
    w, h = 24, 112
    pts = bezier((12, 0), (19, 42), (9, 104), 40)
    m = tube(w, h, pts, 5.0, 1.8)
    m |= ellipse_mask(w, h, 9, 104, 3.6, 4.2)
    img = shade_mask(m, MAUVE, sigma=1.4, ambient=0.55, contrast=0.9)
    yy = np.mgrid[0:h, 0:w][0]
    for y in range(10, 96, 13):  # its folds
        row = m & (yy == y)
        img[row] = col(MAUVE[1])
    img[ellipse_mask(w, h, 8, 103, 1.4, 1.4)] = col("#c8ff8a")  # a drop of its acid
    return outline(img, "#120610")


def arche_chair():
    """An arch of flesh of the bowels (a ring of the gut seen from inside), standing on the floor."""
    w, h = 80, 128
    outer = ellipse_mask(w, h, 40, h, 39.5, 127)
    inner = ellipse_mask(w, h, 40, h, 30, 117)
    m = outer & ~inner
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    folds = 0.08 * np.sin(np.arctan2(h - yy, xx + 0.5 - 40) * 22)
    img = shade_mask(m, GUT, sigma=2.4, ambient=0.5, contrast=0.9, extra=folds)
    slime = m & (np.abs(radial(w, h, 40, h, 34.5, 122) - 1) < 0.012)
    img[slime] = col("#c8ff8a", 200)
    return outline(img, "#12060a")


def goutte():
    """A drop of acid gathering under the ceiling, falling, gone (12 frames, hanging from its top)."""
    w, h, n = 12, 128, 12
    frames = []
    for f in range(n):
        img = new(w, h)
        film = ellipse_mask(w, h, 6, 0, 5, 2.5)
        img[film] = col("#5aa83a")
        if f <= 4:
            r = 1.6 + 0.5 * f
            y = 3 + 0.9 * f
            m = ellipse_mask(w, h, 6, y, r * 0.9, r) | (ellipse_mask(w, h, 6, y * 0.5, 1.2, y * 0.5) if f >= 3 else False)
        elif f < n - 1:
            t = (f - 4) / float(n - 6)
            y = 8 + 112 * t * t
            m = ellipse_mask(w, h, 6, y, 2.3, 3.2)
        else:
            m = np.zeros((h, w), bool)
        img[m] = col("#9dff6a")
        hl = m & (np.mgrid[0:h, 0:w][1] == 5)
        img[hl & (np.roll(m, 2, axis=0))] = col("#e8ffc8")
        img = outline(img, "#1e4a10")
        frames.append(img)
    return strip(frames)


# ------------------------------------------------------------------ Jambe gauche (Graviton)
def planetarium():
    """The orrery in the back of the capsule: three tilted orbits, their planets on brass arms ticking round (6
    frames, a clockwork)."""
    w, h, n = 168, 64, 6
    cx, cy, tilt = 84, 32, -0.2

    def onto(rx, ry, a):
        x, y = math.cos(a) * rx, math.sin(a) * ry
        return cx + x * math.cos(tilt) - y * math.sin(tilt), cy + x * math.sin(tilt) + y * math.cos(tilt)

    orbits = ((80, 26, "#ffd27a", 4.0, 1), (56, 19, "#5fd3c6", 3.4, -1), (32, 12, "#ff7a9c", 3.0, 2))
    base = new(w, h)
    paste(base, soft(np.clip(1 - radial(w, h, cx, cy, 40, 28), 0, 1) ** 2 * 0.45, "#9ab8ff"), 0, 0)
    for rx, ry, _, _, _ in orbits:
        d, _ = path_field(w, h, [onto(rx, ry, a) for a in np.linspace(0, TAU, 160)])
        base[d <= 0.55] = col("#a0beff", 150)
    frames = []
    for f in range(n):
        img = base.copy()
        for k, (rx, ry, c, r, laps) in enumerate(orbits):
            px, py = onto(rx, ry, laps * f / n * TAU + k * 2.0)
            arm, _ = path_field(w, h, [(cx, cy), (px, py)])
            img[arm <= 0.5] = col("#c8a46a", 170)
            img[ellipse_mask(w, h, px, py, r + 1, r + 1)] = col("#0c1430")
            img[ellipse_mask(w, h, px, py, r, r)] = col(c)
            put(img, int(px - r / 2), int(py - r / 2), "#ffffff")
        img[ellipse_mask(w, h, cx, cy, 6, 6)] = col("#cfe0ff")
        img[ellipse_mask(w, h, cx - 1.5, cy - 1.5, 2.4, 2.4)] = col("#ffffff")
        frames.append(img)
    return strip(frames)


def casier():
    """A panel of the capsule's wall (a locker), its light blinking blue, then red (4 frames)."""
    w, h, n = 42, 104, 4
    base = new(w, h)
    base[2:h - 2, 2:w - 2] = col("#1e2c46", 226)
    base[2:h - 2, 2] = col("#7aa0dc", 150)
    base[2, 2:w - 2] = col("#7aa0dc", 150)
    base[2:h - 2, w - 3] = col("#0e1626", 230)
    base[h - 3, 2:w - 2] = col("#0e1626", 230)
    for y in (8, h - 10):
        base[y:y + 2, 5:w - 5] = col("#506ea0", 200)
    base[14:h - 14, w // 2] = col("#141e32", 220)
    for y in range(52, 70, 3):  # its grille
        base[y, 8:w // 2 - 3] = col("#2c3e60", 230)
    base = outline(base, "#060a14")
    frames = []
    for f in range(n):
        img = base.copy()
        on = ["#6ab0ff", "#bfe0ff", "#ff4a4a", "#2a3a5a"][f]
        img[30:33, w - 12:w - 8] = col(on)
        if f < 3:
            g = np.clip(1 - radial(w, h, w - 10, 31.5, 6, 6), 0, 1) * 0.5
            paste(img, soft(g, on), 0, 0)
        frames.append(img)
    return strip(frames)


# ------------------------------------------------------------------ Jambe droite (Titanus)
# The bridge's cables (the mockup's, board tiles): the main cable from pylon to pylon, sagging, and its hangers to the
# deck; a backstay from a pylon's top to the wall. Drawn at a third of the game's size (12 px a board tile across,
# 32/3 up), stretched by the level.
CABLE_X, CABLE_Y = 12.0, 32.0 / 3.0
PYLON_W, PYLON_E, CABLE_TOP, CABLE_SAG, DECK = 21.5, 66.5, 4.6, 26.0, 28.0


def _rope(img, pts, r, c, hi=None):
    h, w = img.shape[:2]
    d, _ = path_field(w, h, pts)
    img[d <= r + 1.0] = col("#2a1a10")
    img[d <= r] = col(c)
    if hi:
        up, _ = path_field(w, h, [(x, y - r * 0.6) for x, y in pts])
        img[(up <= 0.5) & (d <= r)] = col(hi)


def cables():
    w = int(round((PYLON_E - PYLON_W) * CABLE_X))
    h = int(round((DECK - CABLE_TOP) * CABLE_Y))
    img = new(w, h)
    to = lambda bx, by: ((bx - PYLON_W) * CABLE_X, (by - CABLE_TOP) * CABLE_Y)
    p0, c, p2 = to(PYLON_W, CABLE_TOP), to(44, CABLE_SAG), to(PYLON_E, CABLE_TOP)
    curve = bezier(p0, c, p2, 120)
    for bx in np.arange(24.0, 65.0, 2.5):
        u = (bx - PYLON_W) / (PYLON_E - PYLON_W)
        y = (1 - u) ** 2 * p0[1] + 2 * u * (1 - u) * c[1] + u * u * p2[1]
        x = to(bx, 0)[0]
        img[int(y):h, int(x)] = col("#a08264", 200)
        img[h - 3:h, int(x) - 1:int(x) + 2] = col("#5a4634")
    _rope(img, curve, 1.4, "#8a6a4a", "#c8a274")
    return img


def hauban():
    """The backstay from a pylon's top down to the wall of the gate (the left one; the level flips it)."""
    x0 = -1.0
    w = int(round((PYLON_W - x0) * CABLE_X))
    h = int(round((14 - CABLE_TOP) * CABLE_Y)) + 3
    img = new(w, h)
    to = lambda bx, by: ((bx - x0) * CABLE_X, (by - CABLE_TOP) * CABLE_Y + 1.5)
    pts = [p for p in bezier(to(-8, 14), to(8, 10), to(PYLON_W, CABLE_TOP), 120) if p[0] >= -2]
    _rope(img, pts, 1.4, "#8a6a4a", "#c8a274")
    return img


def treillis():
    """The truss under the bridge's deck (two of its spans; its ends meet so that the level lays them end to end)."""
    w, h = 144, 52
    img = new(w, h)
    for x0, y0, x1, y1 in ((0, 3, 36, 48), (36, 48, 72, 3), (72, 3, 108, 48), (108, 48, 144, 3)):
        d, _ = path_field(w, h, [(x0, y0), (x1, y1)])
        img[d <= 2.2] = col("#2a1814")
        img[d <= 1.2] = col("#c87850")
    for x in (36, 108):
        img[4:h - 4, x - 1:x + 1] = col("#5a3020")
    img[0:4, :] = col("#3a2a26")
    img[1, :] = col("#6a564c")
    img[h - 4:h, :] = col("#3a2a26")
    img[h - 4, :] = col("#e08a50")  # lit from the lava under it
    for x in range(4, w, 12):
        put(img, x, 2, "#8a7468")
        put(img, x, h - 2, "#8a7468")
    return img


def banniere():
    """A banner of the bridgehead: dark red cloth, notched, the titan's gold disc (hanging from its rod)."""
    w, h = 24, 56
    img = new(w, h)
    cloth = poly_mask(w, h, [(2, 3), (22, 3), (22, 54), (12, 45), (2, 54)])
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    folds = 0.1 * np.sin(xx * 1.1)
    paste(img, shade_mask(cloth, ["#1e0604", "#3a0e0a", "#5a1a14", "#7a2a1e", "#9a3e2a"], sigma=1.4, ambient=0.5, contrast=0.8,
                          extra=folds), 0, 0)
    trim = cloth & ~poly_mask(w, h, [(4, 5), (20, 5), (20, 50), (12, 42), (4, 50)])
    img[trim] = col("#c08a3a")
    disc = ellipse_mask(w, h, 12, 19, 6, 6)
    img[disc] = col("#ffb14a")
    img[disc & ~ellipse_mask(w, h, 12, 19, 4.6, 4.6)] = col("#a8641e")
    img[ellipse_mask(w, h, 12, 19, 2, 2)] = col("#5a1a14")
    put(img, 10, 16, "#ffe08a")
    img[0:3, 0:w] = col("#a8641e")
    img[0, 0:w] = col("#ffd27a")
    return outline(img, "#120404")


# ------------------------------------------------------------------ Cœur
def traine():
    """A star drawn toward the back of the vestiaire: a faint trail, a spark running along it (8 frames)."""
    w, h, n = 128, 12, 8
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    frames = []
    for f in range(n):
        img = new(w, h)
        paste(img, soft(np.clip(1 - np.abs(yy + 0.5 - 6) / 2.0, 0, 1) * 0.35 * (0.4 + 0.6 * xx / w), "#ff7ad2"), 0, 0)
        sx = 6 + (w - 14) * f / (n - 1)
        tail = np.clip(1 - (sx - xx) / 26.0, 0, 1) * (xx <= sx) * np.clip(1 - np.abs(yy + 0.5 - 6) / 1.6, 0, 1)
        paste(img, soft(tail * 0.8 * (1 - 0.6 * f / n), "#ffb0e8"), 0, 0)
        img[ellipse_mask(w, h, sx, 6, 1.6, 1.6)] = col("#ffe8f6", int(255 * (1 - 0.5 * f / n)))
        frames.append(img)
    return strip(frames)


# name: (painter, frames, fps, pivot, glow or None)  glow = (colour, radius, (ox, oy))
SPRITES = {
    "asterion_croc": (croc, 1, 0, "top", None),
    "asterion_crocs": (crocs, 1, 0, "top", None),
    "asterion_orbite": (orbite, 6, 2, "center", ("#ff4fa0", 52, (0, 0))),
    "asterion_fosse_nasale": (fosse_nasale, 1, 0, "center", None),
    "asterion_colonne": (colonne, 1, 0, "bottom", None),
    "asterion_aurore": (aurore, 6, 2, "center", None),
    "asterion_volcan": (volcan, 1, 0, "bottom", ("#ff6a2a", 36, (8, -128))),
    "asterion_coulee": (coulee, 4, 5, "top", ("#ff5a1a", 24, (0, 144))),
    "asterion_vertebre": (vertebre, 1, 0, "center", None),
    "asterion_cote_1": (_cote(0), 1, 0, "center", None),
    "asterion_cote_2": (_cote(1), 1, 0, "center", None),
    "asterion_cote_3": (_cote(2), 1, 0, "center", None),
    "asterion_cote_4": (_cote(3), 1, 0, "center", None),
    "asterion_cote_debout": (cote_debout, 1, 0, "bottom", None),
    "asterion_coeur": (coeur, 6, 5, "center", ("#ff2a55", 90, (0, 0))),
    "asterion_veine": (veine, 4, 4, "top", None),
    "asterion_villosite": (villosite, 1, 0, "top", None),
    "asterion_arche_chair": (arche_chair, 1, 0, "bottom", None),
    "asterion_goutte": (goutte, 12, 8, "top", None),
    "asterion_planetarium": (planetarium, 6, 1, "center", ("#9ab8ff", 48, (0, 0))),
    "asterion_casier": (casier, 4, 1.5, "bottom", None),
    "asterion_cables": (cables, 1, 0, "top", None),
    "asterion_hauban": (hauban, 1, 0, "top", None),
    "asterion_treillis": (treillis, 1, 0, "top", None),
    "asterion_banniere": (banniere, 1, 0, "top", None),
    "asterion_traine": (traine, 8, 6, "center", None),
}
# Sprites hanging from their top, and the animated ones (validate.py).
TOP_PIVOT = [n for n, s in SPRITES.items() if s[3] == "top"]
FRAMES = {n: s[1] for n, s in SPRITES.items() if s[1] > 1}


def build():
    return build_atlas(SPRITES, TEXTURE, atlas_w=ATLAS_W)


def generate():
    atlas, meta = build()
    return [save_png(atlas, TEXTURE), save_json(meta, "sprites/decor/asterion_decor.json")]


if __name__ == "__main__":
    import os
    import sys
    sys.dont_write_bytecode = True
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    print("\n".join(generate()))
