#!/usr/bin/env python3
"""Lot D of the textures (docs/ASSET_SPEC.md § 18): what the game world drew with plain shapes besides the bosses'
attacks (attack_fx.py) and the raids' marks (raid_marks.py) — lines, circles, rectangles, triangles — is drawn with
these sheets (game/gameplay/WorldFx.h). Display only: nothing here reaches the simulation.

* animations/revive_fx.json (sprites/fx/revive_fx.png, 64x64, pivot [32, 32]): the revivals of the cooperation and of
  the raids. WHITE (tinted by the game with the colour of the player's seat) and drawn with linear filtering:
    soul 8        the soul of a player down: a flame of light pointing up, flickering (loop)
    soul_core 1   its bright heart (drawn white over it)
    strand 4      the strand of soul between the ally who revives and the soul: two threads twisting round each other,
                  beads of light on them; seamless along x (period 64: the game repeats it along the segment and
                  scrolls it toward the soul), rows 18-46 (loop: the twist turning)
    ring 1        the seal of the revival: a ring of runes (its ring at radius 26 of 32)
    fill 24       its fill from the top, clockwise, in 24 steps (frame k: (k + 1) / 24), a bead at its head
    anchor 4      the mark on the ground where the soul waits (drawn squashed): a circle of runes and four brackets,
                  its runes turning (frames 0-3: an eighth of a turn)
    mote 4        motes of soul (four-pointed glints) rising from the soul and along the strand
    aside 1       the halo of a player choosing a power (set aside): a ring of light and eight beads (the game turns it)
    glide 1       the wake of a soul gliding to where it waits: bright at its head (+x), fading to its tail

Deterministic (fixed seeds, no clock). Run from the repository root:
    python3 tools/assetgen/characters/world_fx.py            # writes the sheets
    python3 tools/assetgen/characters/world_fx.py --check    # two renders alike, and alike the files on disk
    python3 tools/assetgen/characters/world_fx.py --review out.png   # a labelled contact sheet
"""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
for _d in (HERE, os.path.dirname(HERE)):
    if _d not in sys.path:
        sys.path.insert(0, _d)

import gigaboss_kit as kit  # noqa: E402

TAU = 2 * math.pi
S = 64          # the soft frames
C0 = S / 2.0    # their centre


# ============================================================================ helpers (8-bit soft frames)
def grid(w=S, h=S):
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float64)
    return xs + 0.5, ys + 0.5


def gauss(d, s):
    return np.exp(-(d * d) / (2.0 * s * s))


def sstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def white(alpha, lum=None):
    """A white (tintable) frame: luminance in the colour, coverage in the alpha (8 bits: smooth under the filtering)."""
    a = np.clip(alpha, 0.0, 1.0)
    lv = np.ones_like(a) if lum is None else np.clip(lum, 0.0, 1.0)
    out = np.zeros(a.shape + (4,), np.uint8)
    v = np.round(lv * 255.0).astype(np.uint8)
    out[..., 0] = v
    out[..., 1] = v
    out[..., 2] = v
    out[..., 3] = np.round(a * 255.0).astype(np.uint8)
    out[out[..., 3] == 0] = 0
    return out


def window(x, y, margin=3.0, w=S, h=S):
    """1 inside, 0 at the frame's border: nothing cut by the frame, nothing bleeding into its neighbours."""
    return sstep(0.0, margin, x) * sstep(0.0, margin, w - x) * sstep(0.0, margin, y) * sstep(0.0, margin, h - y)


def noise(w, h, cx, cy, seed):
    """Smooth value noise, cx x cy cells over the frame, periodic on both axes."""
    rng = np.random.default_rng(seed)
    g = rng.random((cy, cx))
    xs = (np.arange(w) + 0.5) * cx / w
    ys = (np.arange(h) + 0.5) * cy / h
    x0 = np.floor(xs).astype(int)
    y0 = np.floor(ys).astype(int)
    fx = xs - x0
    fy = ys - y0
    sx = fx * fx * (3 - 2 * fx)
    sy = fy * fy * (3 - 2 * fy)
    x0 %= cx
    y0 %= cy
    x1 = (x0 + 1) % cx
    y1 = (y0 + 1) % cy
    a = g[np.ix_(y0, x0)]
    b = g[np.ix_(y0, x1)]
    c = g[np.ix_(y1, x0)]
    d = g[np.ix_(y1, x1)]
    top = a + (b - a) * sx[None, :]
    bot = c + (d - c) * sx[None, :]
    return top + (bot - top) * sy[:, None]


def fbm(w, h, seed, base=3, octaves=3):
    out = np.zeros((h, w))
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        c = base * (2 ** o)
        out += amp * noise(w, h, c, c, seed + o * 31)
        tot += amp
        amp *= 0.5
    return out / tot


def seg_dist(x, y, a, b):
    ax, ay = a
    bx, by = b
    dx, dy = bx - ax, by - ay
    ll = dx * dx + dy * dy
    t = np.clip(((x - ax) * dx + (y - ay) * dy) / max(ll, 1e-9), 0.0, 1.0)
    return np.hypot(x - (ax + t * dx), y - (ay + t * dy))


def glint(x, y, cx, cy, size, thin=0.55):
    """A four-pointed glint at (cx, cy): its two rays `size` long, a soft heart."""
    dx, dy = np.abs(x - cx), np.abs(y - cy)
    ray = np.exp(-dx / max(size * 0.32, 0.1)) * gauss(dy, thin) + np.exp(-dy / max(size * 0.32, 0.1)) * gauss(dx, thin)
    return np.clip(ray + gauss(np.hypot(x - cx, y - cy), size * 0.18) * 0.9, 0.0, 1.0)


# ============================================================================ revive_fx: the souls and their revival
def soul_shape(x, y, ph, k=1.0):
    """The signed distance (px, < 0 inside) to a flame of soul: a round body at (32, 40) of radius 9 * k, a tongue rising
    to its tip, swaying with the phase `ph`."""
    by = 40.0
    r = 9.0 * k
    tip = by - (27.0 + 2.5 * math.sin(ph)) * k
    body = np.hypot(x - C0, y - by) - r
    u = np.clip((by - y) / max(by - tip, 1e-6), 0.0, 1.0)  # 0 at the body's middle, 1 at the tip
    sway = (2.6 * np.sin(ph + u * 3.4) * u + 1.2 * np.sin(2.0 * ph + u * 6.0) * u * u) * k
    half = r * (1.0 - u) ** 0.85
    tongue = np.where(y < by, np.abs(x - (C0 + sway)) - half, 1e3)
    tongue = np.where(y < tip, 1e3, tongue)
    return np.minimum(body, tongue)


def soul_frames():
    out = []
    x, y = grid()
    for f in range(8):
        ph = TAU * f / 8.0
        d = soul_shape(x, y, ph)
        n = fbm(S, S, 700 + f, base=4, octaves=3)
        # Its body soft at the edge, a glow round it; its fire streaked by the noise rising (brighter rows going up).
        body = sstep(2.2, -2.8, d)
        halo = np.exp(-np.maximum(d, 0.0) / 4.0) * 0.45
        streak = 0.75 + 0.35 * np.sin((y * 0.45 + f * 1.6) + 6.0 * n)
        a = np.clip(np.maximum(body * (0.82 + 0.18 * streak), halo), 0.0, 1.0) * window(x, y, 4.0)
        inner = sstep(0.0, -7.0, d)
        lum = 0.72 + 0.28 * inner
        out.append(white(a, lum))
    return out


def soul_core():
    x, y = grid()
    # Smaller, a little lower: the heart where the flame is brightest.
    d = soul_shape(x, y + 2.0, 0.0, k=0.48)
    a = np.clip(sstep(1.5, -2.5, d) + np.exp(-np.maximum(d, 0.0) / 2.5) * 0.5, 0.0, 1.0) * window(x, y, 4.0)
    return [white(a)]


def strand_frames():
    """Seamless along x (period 64): two threads crossing round each other, a mist between them, beads on them."""
    out = []
    x, y = grid()
    for f in range(4):
        ph = TAU * f / 4.0
        mist = gauss(y - C0, 4.2) * 0.28
        a = mist
        for side in (1.0, -1.0):
            cy = C0 + side * 6.0 * np.sin(TAU * x / S + ph)
            # The thread nearer the eye (cos > 0) brighter and thicker.
            near = 0.5 + 0.5 * side * np.cos(TAU * x / S + ph)
            core = gauss(y - cy, 0.75 + 0.35 * near)
            glow = gauss(y - cy, 2.6)
            a = np.maximum(a, core * (0.55 + 0.45 * near) + glow * 0.35)
        # Beads of light riding the threads (four a period, at the crossings and between).
        for b in range(4):
            bx = (b + 0.5) * S / 4.0
            side = 1.0 if b % 2 == 0 else -1.0
            by = C0 + side * 6.0 * math.sin(TAU * bx / S + ph)
            for dx in (-S, 0.0, S):  # seamless: its neighbours' beads too
                a = np.maximum(a, gauss(np.hypot(x - bx - dx, y - by), 1.3) * 0.95)
        a = np.clip(a, 0.0, 1.0) * sstep(14.0, 20.0, y) * sstep(14.0, 20.0, S - y)
        out.append(white(a, 0.85 + 0.15 * np.clip(a, 0, 1)))
    return out


R_RING = 26.0


def ring_frame():
    x, y = grid()
    rr = np.hypot(x - C0, y - C0)
    ang = np.arctan2(y - C0, x - C0)
    a = gauss(rr - R_RING, 0.8) * 0.95 + gauss(rr - R_RING, 2.4) * 0.25 + gauss(rr - 20.5, 0.6) * 0.55
    # Twelve runes between the two circles: a tick, a dot, a little cross, in turn.
    for q in range(12):
        t = TAU * q / 12.0 - math.pi / 2
        ca, sa = math.cos(t), math.sin(t)
        px, py = C0 + ca * 23.3, C0 + sa * 23.3
        kind = q % 3
        if kind == 0:
            m = seg_dist(x, y, (px - ca * 1.7, py - sa * 1.7), (px + ca * 1.7, py + sa * 1.7))
            a = np.maximum(a, gauss(m, 0.55))
        elif kind == 1:
            a = np.maximum(a, gauss(np.hypot(x - px, y - py), 0.8))
        else:
            m = np.minimum(seg_dist(x, y, (px - ca * 1.3, py - sa * 1.3), (px + ca * 1.3, py + sa * 1.3)),
                           seg_dist(x, y, (px - sa * 1.3, py + ca * 1.3), (px + sa * 1.3, py - ca * 1.3)))
            a = np.maximum(a, gauss(m, 0.5))
    del ang
    return [white(np.clip(a, 0.0, 1.0) * window(x, y, 2.0))]


def fill_frames():
    frames = []
    n = 24
    x, y = grid()
    ang = (np.arctan2(y - C0, x - C0) + math.pi / 2) % TAU  # 0 at the top, clockwise
    rr = np.hypot(x - C0, y - C0)
    band = gauss(rr - R_RING, 1.25)
    glow = gauss(rr - R_RING, 3.2) * 0.4
    for f in range(n):
        end = TAU * (f + 1) / n
        on = sstep(end + 0.02, end - 0.06, ang)
        # Brighter toward its head; the head a bead of light.
        lit = (band * (0.65 + 0.35 * np.clip(ang / end, 0.0, 1.0)) + glow) * on
        hx, hy = C0 + math.sin(end) * R_RING, C0 - math.cos(end) * R_RING
        lit = np.maximum(lit, gauss(np.hypot(x - hx, y - hy), 2.2))
        frames.append(white(np.clip(lit, 0.0, 1.0) * window(x, y, 2.0), 0.9 + 0.1 * np.clip(lit, 0, 1)))
    return frames


def anchor_frames():
    """Seen from above (the game squashes it on the ground): a circle of runes turning, four brackets, a heart."""
    out = []
    x, y = grid()
    rr = np.hypot(x - C0, y - C0)
    ang = np.arctan2(y - C0, x - C0)
    base = gauss(rr - 27.0, 0.9) * 0.9 + gauss(rr - 27.0, 3.0) * 0.25 + gauss(rr - 17.0, 0.7) * 0.5
    # Four brackets (an arc of 40° each, its ends turned in) on the outer circle.
    brk = np.zeros_like(x)
    for q in range(4):
        c = q * math.pi / 2
        da = np.abs((ang - c + math.pi) % TAU - math.pi)
        arc = gauss(rr - 29.5, 0.9) * sstep(0.40, 0.34, da)
        brk = np.maximum(brk, arc)
        for s in (-1.0, 1.0):
            e = c + s * 0.37
            p0 = (C0 + math.cos(e) * 29.5, C0 + math.sin(e) * 29.5)
            p1 = (C0 + math.cos(e) * 25.5, C0 + math.sin(e) * 25.5)
            brk = np.maximum(brk, gauss(seg_dist(x, y, p0, p1), 0.75))
    heart = gauss(rr, 3.0) * 0.8 + gauss(rr, 7.0) * 0.18
    for f in range(4):
        a = np.maximum(base, brk)
        a = np.maximum(a, heart)
        turn = f * (TAU / 8.0) / 4.0
        for q in range(8):
            t = turn + TAU * q / 8.0
            ca, sa = math.cos(t), math.sin(t)
            px, py = C0 + ca * 22.0, C0 + sa * 22.0
            if q % 2 == 0:  # a diamond
                m = np.abs(x - px) * 0.9 + np.abs(y - py) * 0.9
                a = np.maximum(a, sstep(2.6, 1.2, m))
            else:  # a bar across the circle
                m = seg_dist(x, y, (px - ca * 1.8, py - sa * 1.8), (px + ca * 1.8, py + sa * 1.8))
                a = np.maximum(a, gauss(m, 0.6))
        out.append(white(np.clip(a, 0.0, 1.0) * window(x, y, 2.0)))
    return out


def mote_frames():
    out = []
    x, y = grid()
    for f, (size, thin) in enumerate(((9.0, 0.6), (6.0, 0.5), (12.0, 0.7), (4.5, 0.5))):
        a = glint(x, y, C0, C0, size, thin) + gauss(np.hypot(x - C0, y - C0), size * 0.6) * 0.25
        out.append(white(np.clip(a, 0.0, 1.0) * window(x, y, 6.0)))
        del f
    return out


def aside_frame():
    x, y = grid()
    rr = np.hypot(x - C0, y - C0)
    a = gauss(rr - 25.0, 1.0) * 0.75 + gauss(rr - 25.0, 3.6) * 0.3
    for q in range(8):
        t = TAU * q / 8.0
        px, py = C0 + math.cos(t) * 25.0, C0 + math.sin(t) * 25.0
        k = 1.6 if q % 2 == 0 else 1.1
        a = np.maximum(a, gauss(np.hypot(x - px, y - py), k))
    return [white(np.clip(a, 0.0, 1.0) * window(x, y, 2.0))]


def glide_frame():
    """A wake along x: its head (bright, round) at x 56, its tail (thin, fading) at x 4, wisps of light along it."""
    x, y = grid()
    u = np.clip((x - 4.0) / 52.0, 0.0, 1.0)  # 0 at its tail, 1 at its head
    width = 0.8 + 3.4 * u ** 1.5
    n = fbm(S, S, 909, base=4, octaves=3)
    core = gauss(y - C0 - (n - 0.5) * 3.0 * (1.0 - u), width) * u ** 1.2
    head = gauss(np.hypot(x - 56.0, y - C0), 3.2)
    a = np.clip(np.maximum(core * (0.7 + 0.5 * n), head), 0.0, 1.0) * sstep(60.0, 58.0, x) * window(x, y, 3.0)
    return [white(a)]


def revive_clips():
    return [("soul", soul_frames(), {"fps": 10}), ("soul_core", soul_core(), {"fps": 1}), ("strand", strand_frames(), {"fps": 8}),
            ("ring", ring_frame(), {"fps": 1}), ("anchor", anchor_frames(), {"fps": 6}), ("mote", mote_frames(), {"fps": 1, "loop": False}),
            ("aside", aside_frame(), {"fps": 1}), ("glide", glide_frame(), {"fps": 1}),
            ("fill", fill_frames(), {"fps": 1, "loop": False})]


# ============================================================================ the sheets
def sheets():
    """[(name, frame w, frame h, pivot, folder, clips, columns)]."""
    import companion_art as CA
    import world_fx_parts as P
    return [("revive_fx", S, S, [32, 32], "sprites/fx", revive_clips(), 24),
            ("object_fx", S, S, [32, 32], "sprites/objects", P.object_fx_clips(), 8),
            ("level_parts", 16, 16, [8, 8], "sprites/objects", P.level_parts_clips(), 8),
            ("level_parts_tall", 16, 32, [8, 32], "sprites/objects", P.tall_clips(), 4),
            ("crypt_altar", 48, 40, [24, 40], "sprites/objects", P.altar_clips(), 4),
            ("bip", 96, 96, [48, 48], "ui", P.bip_clips(), 2),
            ("cosmetic_soft", S, S, [32, 32], "sprites/fx", P.cosmetic_clips(), 3),
            ("cosmetic_rings_soft", P.RING_FRAME, P.RING_FRAME, [64, 64], "sprites/fx", P.cosmetic_ring_clips(), 6)] + CA.sheets()


_CACHE = {}


def packed():
    if "s" not in _CACHE:
        _CACHE["s"] = [(name, fw, fh, pivot, folder, kit.pack(clips, fw, fh, columns)) for name, fw, fh, pivot, folder, clips, columns in sheets()]
    return _CACHE["s"]


def outputs():
    out = []
    for name, fw, fh, pivot, folder, (img, meta) in packed():
        out += kit.sheet_entry(name, img, meta, fw, fh, pivot, folder=folder)
    return out


def fresh_outputs():
    _CACHE.clear()
    return outputs()


TITLES = {"revive_fx": "Réanimations : âme, cœur, fil d'âme, sceau, ancre au sol, motes, halo, sillage ; remplissage (64x64, blanc teinté)",
          "object_fx": "Objets et pouvoirs : bulle, reflet, éclatement, nova, bord de givre, perle, lame, corde, entrave, jauge, étoile, zone, « z » du sommeil (64x64)",
          "level_parts": "Perchoir de braise, tapis, rouleau, lampes, aiguille, glace (16x16)",
          "level_parts_tall": "Bâti de la presse et vérin (16x32)",
          "crypt_altar": "Autel de la Liche, runes, yeux, bougie ; vanne de la fonderie (48x40)",
          "bip": "Bip (96x96, lisse)",
          "cosmetic_soft": "Cosmétiques : point, trait, étoile (64x64, une rangée)",
          "cosmetic_rings_soft": "Cosmétiques : anneaux, du plus fin au plus épais (128x128, une rangée)",
          "companion_parts": "Compagnons : yeux, bouches, crêtes, rayons, anneau, perle, éclats, feuille, œuf (160x160, blanc teinté)"}


def review(path):
    """Every sheet on a dark background, labelled (French), x2 (the soft sheets: grey checks behind their white)."""
    from PIL import Image, ImageDraw, ImageFont
    font = ImageFont.truetype(os.path.join(kit.ASSETS, "fonts", "ChakraPetch-Regular.ttf"), 14)
    parts = []
    for name, fw, fh, pivot, folder, (img, meta) in packed():
        z = 1 if img.shape[1] > 1000 else 2 if fw >= 48 else 4
        im = Image.fromarray(img, "RGBA")
        bg = Image.new("RGBA", im.size, (24, 20, 44, 255))
        tinted = np.array(im).astype(np.float64)
        tinted[..., 0] *= 0.75
        tinted[..., 1] *= 0.95
        bg.alpha_composite(Image.fromarray(tinted.astype(np.uint8), "RGBA"))
        bg = bg.resize((im.width * z, im.height * z), Image.NEAREST)
        parts.append((TITLES.get(name, name), bg))
    w = max(im.width for _, im in parts) + 16
    h = sum(im.height + 30 for _, im in parts) + 8
    sheet = Image.new("RGBA", (w, h), (12, 10, 22, 255))
    d = ImageDraw.Draw(sheet)
    yy = 6
    for title, im in parts:
        d.text((8, yy), title, fill=(235, 240, 220, 255), font=font)
        sheet.alpha_composite(im, (8, yy + 22))
        yy += im.height + 30
    sheet.save(path)
    return path


def build():
    """Writes every sheet (generate.py world_fx)."""
    kit.build(outputs)


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        errs = kit.check(fresh_outputs, "world_fx", "world_fx.py")
        for m in errs:
            print("ERROR:", m)
        print("world_fx: %s" % ("OK" if not errs else "%d problem(s)" % len(errs)))
        sys.exit(1 if errs else 0)
    if len(sys.argv) > 2 and sys.argv[1] == "--review":
        print(review(sys.argv[2]))
    else:
        kit.build(outputs)
        for rel, data in outputs():
            print(rel, len(data))
