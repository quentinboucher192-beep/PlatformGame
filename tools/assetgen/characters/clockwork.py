"""Horlogerie (simulation 23): the sprite sheets of the eighteen mechanisms of the Échappement (raid 2, docs/RAIDS.md §34),
drawn as brass clockwork pixel art. Each sheet has one row per world of the watch, coloured from the BIOMES of
tools/assetgen/environment/story_horloger_art.py (Serre d'Avant, Glacier de Demain, Forge en Boucle, Ruines d'Aethra,
Archives Figées, Cadran Central); the game picks the row of the object's `world` (game/gameplay/entities/
ClockworkEntities.h) and its parts by their place in the row (ClockworkMachines/Time/Nature.cpp). Each object also gets
a 24 x 24 icon for the level editor's library (its default world).

    python3 tools/assetgen/characters/generate.py clockwork

Deterministic: no randomness but a fixed seed, no clock."""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from sheet import save_png  # noqa: E402

TAU = 2 * math.pi
OUT = "sprites/objects/clockwork/"
INK = "#140c06"
BRASS = ["#3e240e", "#6a4218", "#966424", "#c08a32", "#e2b24a", "#fbe08a"]
STEEL = ["#1e2430", "#3a4458", "#64708a", "#9aa6bc", "#d4dcea"]
# The six worlds, in the order of the game (Clockwork.cpp): dark, base, light, its lights.
BIOMES = [
    ("serre", "#1a5a30", "#3fa85a", "#8fe8a0", "#c8ffb0"),
    ("glacier", "#2f6aa8", "#80c8f2", "#e0f6ff", "#e6fffb"),
    ("forge", "#6a2208", "#e0701e", "#ffd070", "#ffe6a0"),
    ("ruines", "#3a2062", "#8a52c8", "#d6a8ff", "#f0c8ff"),
    ("archives", "#4a4e5c", "#9aa0ae", "#e6eaf2", "#ffffff"),
    ("cadran", "#9a8048", "#e8d49a", "#fff8dc", "#fff2c0"),
]
WORLD_INDEX = {b[0]: i for i, b in enumerate(BIOMES)}


# ------------------------------------------------------------------ tools
def C(h, a=255):
    h = h.lstrip("#")
    return np.array([int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a], np.float32)


def darker(h, k=0.55):
    c = C(h)
    return "#%02x%02x%02x" % tuple(int(v * k) for v in c[:3])


def world_ramp(w):
    _, dk, base, light, lamp = BIOMES[w]
    return [darker(dk, 0.6), dk, base, light, lamp]


def blank(w, h):
    return np.zeros((h, w, 4), np.float32)


def grid(w, h):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    return xx + 0.5, yy + 0.5


def poly(w, h, pts):
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).polygon([(float(x), float(y)) for x, y in pts], fill=255)
    return np.array(im) > 127


def ellipse(w, h, cx, cy, rx, ry):
    X, Y = grid(w, h)
    return ((X - cx) / max(rx, 0.01)) ** 2 + ((Y - cy) / max(ry, 0.01)) ** 2 <= 1.0


def disc(w, h, cx, cy, r):
    return ellipse(w, h, cx, cy, r, r)


def rect(w, h, x0, y0, x1, y1):
    X, Y = grid(w, h)
    return (X >= x0) & (X < x1) & (Y >= y0) & (Y < y1)


def line(w, h, x0, y0, x1, y1, th=1.0):
    X, Y = grid(w, h)
    dx, dy = x1 - x0, y1 - y0
    L2 = dx * dx + dy * dy or 1.0
    t = np.clip(((X - x0) * dx + (Y - y0) * dy) / L2, 0, 1)
    px, py = x0 + t * dx, y0 + t * dy
    return (X - px) ** 2 + (Y - py) ** 2 <= (th * 0.5) ** 2 + 0.15


def dilate(m):
    return m | np.roll(m, 1, 0) | np.roll(m, -1, 0) | np.roll(m, 1, 1) | np.roll(m, -1, 1)


def paint(img, m, col, a=255):
    img[m] = C(col, a)


def shade(img, m, cols, bias=0.0):
    """Fills `m` with the ramp `cols` (dark → light), lit from the upper left: pixel-art shading by bands."""
    if not m.any():
        return
    h, w = m.shape
    X, Y = grid(w, h)
    ys, xs = np.nonzero(m)
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    u = 1.0 - ((X - x0) / max(1, x1 - x0) * 0.45 + (Y - y0) / max(1, y1 - y0) * 0.55) + bias
    idx = np.clip((u * (len(cols) - 1) + 0.5).astype(int), 0, len(cols) - 1)
    for i, c in enumerate(cols):
        img[m & (idx == i)] = C(c)
    # lit and shadowed rims
    lit = m & ~np.roll(np.roll(m, 1, 0), 1, 1)
    dark = m & ~np.roll(np.roll(m, -1, 0), -1, 1)
    img[lit] = C(cols[-1])
    img[dark & ~lit] = C(cols[0])


def outline(img, m, col=INK):
    o = dilate(m) & ~m
    img[o & (img[..., 3] < 1)] = C(col)


def to8(img):
    return np.clip(img, 0, 255).astype(np.uint8)


def sheet(parts_for_world, width, row):
    """Stacks one row per world: parts_for_world(w) → float image (row × width)."""
    out = np.zeros((row * len(BIOMES), width, 4), np.float32)
    for w in range(len(BIOMES)):
        part = parts_for_world(w)
        assert part.shape[:2] == (row, width), (part.shape, row, width)
        out[w * row:(w + 1) * row] = part
    return to8(out)


def place(dst, src, x, y=0):
    h, w = src.shape[:2]
    a = src[..., 3:4] / 255.0
    dst[y:y + h, x:x + w] = src * a + dst[y:y + h, x:x + w] * (1 - a)


def icon(img, row_index, row, src_rect, size=24):
    """A 24 x 24 icon: the part `src_rect` (x, y, w, h) of the row of a world, fitted (nearest) and centred."""
    x, y, w, h = src_rect
    part = Image.fromarray(img[row_index * row + y:row_index * row + y + h, x:x + w], "RGBA")
    k = min((size - 2) / w, (size - 2) / h)
    part = part.resize((max(1, round(w * k)), max(1, round(h * k))), Image.NEAREST)
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    out.paste(part, ((size - part.width) // 2, (size - part.height) // 2), part)
    return np.array(out)


# ------------------------------------------------------------------ H1 Engrenage
def gear_parts(w):
    ramp = world_ramp(w)
    img = blank(112, 64)
    d = blank(64, 64)
    body = disc(64, 64, 32, 32, 30.5)
    shade(d, body, BRASS[1:])
    band = body & ~disc(64, 64, 32, 32, 25)
    shade(d, band & ~disc(64, 64, 32, 32, 27), ramp[1:4])
    hole = disc(64, 64, 32, 32, 21)
    d[hole] = 0
    for k in range(6):  # spokes
        a = TAU * k / 6
        sp = line(64, 64, 32, 32, 32 + math.cos(a) * 23, 32 + math.sin(a) * 23, 4.0)
        shade(d, sp & disc(64, 64, 32, 32, 23), BRASS[1:5])
    rim = disc(64, 64, 32, 32, 11)
    shade(d, rim, BRASS[2:])
    for k in range(12):  # little marks on its band (they turn with it: one can see it turn)
        a = TAU * k / 12
        paint(d, disc(64, 64, 32 + math.cos(a) * 26, 32 + math.sin(a) * 26, 0.9), ramp[4] if k % 3 == 0 else ramp[1])
    outline(d, d[..., 3] > 0)
    place(img, d, 0)
    hub = blank(32, 32)
    m = disc(32, 32, 16, 16, 13)
    shade(hub, m, [ramp[0], ramp[1], ramp[2], ramp[3]])
    shade(hub, disc(32, 32, 16, 16, 7.5), BRASS[2:])
    paint(hub, disc(32, 32, 16, 16, 2.2), ramp[4])
    outline(hub, m)
    place(img, hub, 64)
    tooth = blank(16, 16)
    m = poly(16, 16, [(1, 16), (15, 16), (12.5, 2), (3.5, 2)])
    shade(tooth, m, BRASS[1:])
    paint(tooth, rect(16, 16, 5, 2, 11, 3), ramp[3])
    outline(tooth, m)
    place(img, tooth, 96)
    return img


# ------------------------------------------------------------------ H2 Balancier
def pendulum_parts(w):
    ramp = world_ramp(w)
    img = blank(56, 16)
    bob = blank(32, 16)
    plate = rect(32, 16, 0, 0, 32, 4)
    shade(bob, plate, BRASS[1:])
    weight = ellipse(32, 16, 16, 9.5, 11.5, 6.5) & ~plate
    shade(bob, weight, ramp[:4])
    paint(bob, disc(32, 16, 16, 10, 2.2), ramp[4])
    for x in (4, 28):
        paint(bob, rect(32, 16, x - 1, 1, x + 1, 3), BRASS[5])
    outline(bob, bob[..., 3] > 0)
    place(img, bob, 0)
    pv = blank(16, 16)
    m = disc(16, 16, 8, 8, 6.5)
    shade(pv, m, BRASS[1:])
    paint(pv, disc(16, 16, 8, 8, 2.5), ramp[3])
    outline(pv, m)
    place(img, pv, 32)
    rod = blank(8, 16)
    m = rect(8, 16, 2, 0, 6, 16)
    shade(rod, m, BRASS[1:5])
    paint(rod, rect(8, 16, 3, 0, 4, 16), ramp[2])
    paint(rod, rect(8, 16, 2, 7, 6, 9), ramp[1])
    place(img, rod, 48)
    return img


# ------------------------------------------------------------------ H3 Échappement
def escapement_parts(w):
    ramp = world_ramp(w)
    img = blank(80, 16)
    for k in range(3):
        c = blank(16, 16)
        body = rect(16, 16, 1 if k == 0 else 0, 1, 15 if k == 2 else 16, 16)
        shade(c, body, BRASS[:5])
        # a toothed top edge (the escapement's notches), the world's colour inlaid
        for x in range(0, 16, 4):
            paint(c, poly(16, 16, [(x, 3.5), (x + 3, 3.5), (x + 3, 0)]), BRASS[5])
        paint(c, rect(16, 16, 0 if k else 3, 7, 16 if k < 2 else 13, 9), ramp[2])
        paint(c, rect(16, 16, 0 if k else 3, 9, 16 if k < 2 else 13, 10), ramp[0])
        for x in (4, 12):
            paint(c, disc(16, 16, x, 13, 0.9), BRASS[1])
        outline(c, c[..., 3] > 0)
        place(img, c, k * 16)
    for k, lit in enumerate((False, True)):
        a = blank(16, 16)
        anchor = poly(16, 16, [(8, 3), (13, 9), (11, 10), (8, 6.5), (5, 10), (3, 9)])
        shade(a, anchor, (ramp[2:] if lit else BRASS[:4]))
        paint(a, disc(16, 16, 8, 4, 1.6), ramp[4] if lit else BRASS[1])
        outline(a, a[..., 3] > 0)
        place(img, a, 48 + 16 * k)
    return img


# ------------------------------------------------------------------ H4 Remontoir
def winding_key_parts(w):
    ramp = world_ramp(w)
    img = blank(64, 24)
    for f in range(4):
        k = blank(16, 24)
        sq = abs(math.cos(f * TAU / 8))  # the bow seen turning
        rx = 2.5 + 4.5 * sq
        bow = ellipse(16, 24, 8, 7, rx, 5.5) & ~ellipse(16, 24, 8, 7, max(0.5, rx - 2.5), 3)
        shade(k, bow, BRASS[1:])
        shaft = rect(16, 24, 6.5, 11, 9.5, 21)
        shade(k, shaft, BRASS[1:5])
        sock = rect(16, 24, 3, 20, 13, 24)
        shade(k, sock, ramp[:4])
        paint(k, rect(16, 24, 7, 21, 9, 23), ramp[4])
        outline(k, k[..., 3] > 0)
        place(img, k, f * 16)
    return img


# ------------------------------------------------------------------ H5 Champ temporel
def time_field_parts(w):
    ramp = world_ramp(w)
    img = blank(64, 32)
    for k, fast in enumerate((False, True)):
        e = blank(32, 32)
        face = disc(32, 32, 16, 16, 11)
        shade(e, face, ramp[1:5])
        ring = disc(32, 32, 16, 16, 12.5) & ~face
        shade(e, ring, BRASS[2:])
        for i in range(12):
            a = TAU * i / 12
            paint(e, disc(32, 32, 16 + math.sin(a) * 9, 16 - math.cos(a) * 9, 0.8), ramp[0])
        paint(e, line(32, 32, 16, 16, 16, 8, 1.6), INK)
        paint(e, line(32, 32, 16, 16, 21 if fast else 12, 18, 1.4), INK)
        if fast:  # speed strokes out of it
            for y in (8, 14, 20):
                paint(e, line(32, 32, 27, y, 31, y - 2, 1.2), ramp[4])
        else:  # trailing echoes of the hand (time drags)
            for i, a in enumerate((200, 220, 240)):
                r = math.radians(a)
                paint(e, disc(32, 32, 16 + math.sin(r) * 6, 16 - math.cos(r) * 6, 1.0), ramp[3 - i % 2])
        outline(e, e[..., 3] > 0)
        place(img, e, k * 32)
    return img


# ------------------------------------------------------------------ H6 Liane éclair
def flash_vine_parts(w):
    ramp = world_ramp(w)
    leaf = ["#123a1c", "#2a7a3a", "#5cc46a", "#a8f0a0"]
    if BIOMES[w][0] != "serre":
        leaf = ramp[:4]
    dry = ["#2a1c10", "#5a4024", "#8a6a3e", "#b89a6a"]
    img = blank(96, 16)

    def stem_v(c, cols, tip=False):
        s = blank(16, 16)
        X, Y = grid(16, 16)
        m = np.abs(X - (8 + np.sin(Y * 0.8) * 1.5)) < 2.0
        if tip:
            m &= Y > 6
            m |= disc(16, 16, 8, 5, 3) & ~disc(16, 16, 9, 4, 1.4)
        shade(s, m, cols)
        for y, side in ((4, -1), (12, 1)):
            if not tip or y > 6:
                shade(s, ellipse(16, 16, 8 + side * 4.5, y, 2.8, 1.5), cols)
        paint(s, rect(16, 16, 3, 9, 13, 10), cols[1])  # a rung of twisted stems
        outline(s, s[..., 3] > 0)
        return s

    def stem_h(c, cols, tip=False):
        s = blank(16, 16)
        X, Y = grid(16, 16)
        m = (Y > 1) & (Y < 5 + np.sin(X * 0.9)) & (X < (12 if tip else 16))
        m |= (np.abs(Y - (3.5 + np.sin(X * 0.7 + 1.5) * 1.2)) < 1.2) & (X < (14 if tip else 16))
        if tip:
            m |= disc(16, 16, 13, 3, 2.4)
        shade(s, m, cols)
        shade(s, ellipse(16, 16, 6, 7, 2.6, 1.4), cols)
        outline(s, s[..., 3] > 0)
        return s

    place(img, stem_v(0, leaf), 0)
    place(img, stem_v(0, leaf, True), 16)
    place(img, stem_v(0, dry), 32)
    place(img, stem_h(0, leaf), 48)
    place(img, stem_h(0, leaf, True), 64)
    place(img, stem_h(0, dry), 80)
    return img


# ------------------------------------------------------------------ H7 Bourgeon
def bud_parts(w):
    ramp = world_ramp(w)
    stem = ["#123a1c", "#2a7a3a", "#5cc46a"]
    dry = ["#2a1c10", "#5a4024", "#8a6a3e", "#b89a6a"]
    img = blank(240, 24)
    for f in range(5):
        b = blank(48, 24)
        if f == 4:  # a sprout regrowing
            shade(b, rect(48, 24, 23, 16, 25, 24), stem)
            shade(b, ellipse(48, 24, 21, 16, 3, 1.5) | ellipse(48, 24, 27, 15, 3, 1.5), stem)
        else:
            shade(b, rect(48, 24, 22.5, 8, 25.5, 24), stem)
            if f == 0:
                shade(b, ellipse(48, 24, 24, 9, 5, 7), ramp[:4])
                paint(b, line(48, 24, 24, 3, 24, 14, 1.0), ramp[0])
            else:
                spread = {1: 0.55, 2: 1.0, 3: 0.9}[f]
                cols = dry if f == 3 else ramp[:5]
                droop = 4 if f == 3 else 0
                for side in (-1, 1):
                    for j in range(3):
                        x = 24 + side * (4 + j * 7) * spread
                        y = 4 + j * (1.5 if f == 3 else 0.4) + droop * (j / 2)
                        shade(b, ellipse(48, 24, x, y, 5.5 * spread + 1, 2.6), cols)
                shade(b, disc(48, 24, 24, 4.5, 3.2), ramp[2:] if f != 3 else dry[1:])
                if f == 2:
                    paint(b, rect(48, 24, 2, 1, 46, 2), ramp[4])  # the petals' top: where she stands
        outline(b, b[..., 3] > 0)
        place(img, b, f * 48)
    return img


# ------------------------------------------------------------------ H8 Ronces envahissantes
def thorn_wall_parts(w):
    ramp = world_ramp(w)
    vine = ["#0e2614", "#1e4a24", "#3a7a34", "#6aa848"] if BIOMES[w][0] == "serre" else ramp[:4]
    rng = np.random.default_rng(7 + w)
    img = blank(48, 32)
    t = blank(32, 32)
    for k in range(9):
        x0, y0 = rng.uniform(0, 32), rng.uniform(0, 32)
        a = rng.uniform(0, TAU)
        x1, y1 = x0 + math.cos(a) * 22, y0 + math.sin(a) * 22
        for dx in (-32, 0, 32):  # wrap so that the tile repeats
            for dy in (-32, 0, 32):
                shade(t, line(32, 32, x0 + dx, y0 + dy, x1 + dx, y1 + dy, 3.0), vine)
    for k in range(14):
        x, y = rng.uniform(1, 31), rng.uniform(1, 31)
        if t[int(y), int(x), 3] > 0:
            paint(t, poly(32, 32, [(x - 1.2, y), (x + 1.2, y), (x + rng.uniform(-3, 3), y - 3.2)]), ramp[3])
    place(img, t, 0)
    f = blank(16, 32)
    for y in range(2, 32, 6):
        shade(f, poly(16, 32, [(0, y - 2), (0, y + 2), (13, y)]), vine)
        paint(f, poly(16, 32, [(9, y - 0.8), (9, y + 0.8), (15, y)]), ramp[3])
    outline(f, f[..., 3] > 0)
    place(img, f, 32)
    return img


# ------------------------------------------------------------------ H9 Flocon porteur
def snowflake_parts(w):
    ramp = world_ramp(w)
    ice = ["#2f6aa8", "#80c8f2", "#c8ecff", "#ffffff"] if BIOMES[w][0] == "glacier" else [ramp[0], ramp[2], ramp[3], "#ffffff"]
    img = blank(128, 16)
    for f in range(4):
        s = blank(32, 16)
        body = ellipse(32, 16, 16, 5, 15, 4.5)
        if f == 3:
            body &= ~ellipse(32, 16, 16, 9, 16, 4.0)
        shade(s, body, ice)
        for k in range(6):  # its arms, flattened (seen from the side)
            a = TAU * k / 6 + f * 0.3
            paint(s, line(32, 16, 16, 5, 16 + math.cos(a) * 13, 5 + math.sin(a) * 3.2, 1.0), ice[3] if k % 2 else ice[2])
        if f < 3:
            for k in range(2):
                a = TAU * (k * 0.37 + f * 0.21)
                paint(s, disc(32, 16, 16 + math.cos(a) * 11, 3 + math.sin(a) * 2, 0.8), "#ffffff")
        else:  # it melts: drops under it
            for x in (9, 16, 23):
                paint(s, ellipse(32, 16, x, 12, 0.9, 1.6), ice[1])
        outline(s, s[..., 3] > 0, ice[0])
        place(img, s, f * 32)
    return img


# ------------------------------------------------------------------ H10 Sablier gelé
def frozen_hourglass_parts(w):
    ramp = world_ramp(w)
    glass = ["#203a5a", "#5a8ab8", "#a8d8f8", "#e8f8ff"]
    img = blank(96, 32)
    for f in range(4):
        h = blank(24, 32)
        bulbs = poly(24, 32, [(4, 4), (20, 4), (13.5, 16), (20, 28), (4, 28), (10.5, 16)])
        shade(h, bulbs, glass, 0.15)
        h[bulbs, 3] = 170
        sand = ramp[4]
        if f == 0:  # frozen: the sand stopped mid-fall, frost on the glass
            paint(h, poly(24, 32, [(6, 6), (18, 6), (13, 13), (11, 13)]), sand)
            paint(h, line(24, 32, 12, 13, 12, 24, 1.0), sand)
            paint(h, poly(24, 32, [(7, 27), (17, 27), (12, 22)]), sand)
            for (x, y) in ((6, 9), (18, 20), (8, 23), (16, 8)):
                paint(h, line(24, 32, x - 1.5, y, x + 1.5, y, 0.8) | line(24, 32, x, y - 1.5, x, y + 1.5, 0.8), "#ffffff")
        elif f in (1, 2):  # flowing
            top = 9 if f == 1 else 11
            paint(h, poly(24, 32, [(6 + (top - 6) * 0.5, top), (18 - (top - 6) * 0.5, top), (12.5, 15), (11.5, 15)]), sand)
            paint(h, line(24, 32, 12, 15, 12, 26, 1.0 if f == 1 else 0.8), sand)
            paint(h, poly(24, 32, [(6, 27), (18, 27), (12, 24 - f)]), sand)
        else:  # spent, recharging
            paint(h, poly(24, 32, [(9, 27), (15, 27), (12, 25)]), darker(sand, 0.6))
        frame = rect(24, 32, 2, 0, 22, 4) | rect(24, 32, 2, 28, 22, 32)
        shade(h, frame, BRASS[1:])
        posts = rect(24, 32, 2, 3, 4, 29) | rect(24, 32, 20, 3, 22, 29)
        shade(h, posts, ramp[:4])
        outline(h, h[..., 3] > 0)
        place(img, h, f * 24)
    return img


# ------------------------------------------------------------------ H11 Boucle
def time_loop_parts(w):
    ramp = world_ramp(w)
    img = blank(72, 32)
    for k, warn in enumerate((False, True)):
        d = blank(32, 32)
        m = disc(32, 32, 16, 16, 14.5)
        shade(d, m, BRASS[1:])
        face = disc(32, 32, 16, 16, 12)
        shade(d, face, ["#1a1008", "#2c1c10", "#3c2818"] if not warn else ["#3a0808", "#6a1410", "#8a2418"])
        for i in range(12):
            a = TAU * i / 12
            paint(d, disc(32, 32, 16 + math.sin(a) * 10, 16 - math.cos(a) * 10, 1.0 if i % 3 else 1.4),
                  ramp[4] if not warn else "#ffb070")
        # the loop: an arrow turning back on itself
        ring = disc(32, 32, 16, 16, 6.5) & ~disc(32, 32, 16, 16, 5)
        X, Y = grid(32, 32)
        ring &= ~((X > 16) & (Y < 16) & (X - 16 < 16 - Y))
        paint(d, ring, ramp[3] if not warn else "#ffd0a0")
        paint(d, poly(32, 32, [(16, 7.5), (20.5, 9.5), (16, 12)]), ramp[3] if not warn else "#ffd0a0")
        outline(d, m)
        place(img, d, k * 32)
    hand = blank(8, 16)
    m = poly(8, 16, [(4, 1), (6, 6), (5, 14), (3, 14), (2, 6)])
    shade(hand, m, BRASS[2:])
    outline(hand, m)
    place(img, hand, 64)
    return img


# ------------------------------------------------------------------ H12 Écho de Nova
def nova_echo_parts(w):
    ramp = world_ramp(w)
    img = blank(24, 24)
    ghost = ["#0e3a44", "#1fa8a8", "#39f0d8", "#c8fff8"]
    body = disc(24, 24, 12, 8, 4) | poly(24, 24, [(8, 11), (16, 11), (17, 21), (14, 19), (12, 21), (10, 19), (7, 21)])
    shade(img, body, ghost)
    img[body, 3] = 200
    ring = disc(24, 24, 12, 12, 11) & ~disc(24, 24, 12, 12, 9.8)
    X, Y = grid(24, 24)
    ring &= ~((X < 12) & (Y < 9))
    paint(img, ring, ramp[3])
    paint(img, poly(24, 24, [(3, 9), (7, 6), (7, 11)]), ramp[3])
    paint(img, disc(24, 24, 10.5, 7.5, 0.8) | disc(24, 24, 13.5, 7.5, 0.8), "#0a1418")
    return img


# ------------------------------------------------------------------ H13 Plaque de pression
def pressure_plate_parts(w):
    ramp = world_ramp(w)
    img = blank(64, 8)
    for k, down in enumerate((False, True)):
        p = blank(32, 8)
        top = 3 if down else 0
        plate = rect(32, 8, 1, top, 31, top + 4)
        shade(p, plate, BRASS[1:])
        paint(p, rect(32, 8, 6, top + 1, 26, top + 2), ramp[4] if down else ramp[1])
        base = rect(32, 8, 0, 5, 32, 8)
        shade(p, base, ramp[:3])
        outline(p, p[..., 3] > 0)
        place(img, p, k * 32)
    return img


# ------------------------------------------------------------------ H14 Pierre à rebours
def rewind_stone_parts(w):
    ramp = world_ramp(w)
    stone = ["#24182e", "#3e2c4a", "#5e4870", "#86709a"] if BIOMES[w][0] == "ruines" else [ramp[0], ramp[1], ramp[2], ramp[3]]
    img = blank(64, 16)
    b = blank(32, 16)
    m = rect(32, 16, 0, 0, 32, 16)
    shade(b, m, stone)
    paint(b, rect(32, 16, 0, 0, 32, 1), stone[3])
    paint(b, line(32, 16, 16, 1, 16, 15, 1.0), stone[0])
    for x in (6, 22):  # a rune, lit
        paint(b, line(32, 16, x, 5, x + 3, 10, 1.0) | line(32, 16, x + 3, 5, x, 10, 1.0), ramp[4])
    place(img, b, 0)
    r = blank(32, 16)
    for (x0, y0, x1, y1) in ((0, 5, 12, 16), (13, 3, 22, 16), (23, 7, 32, 16)):
        piece = poly(32, 16, [(x0 + 1, y0), (x1 - 1, y0 + 1), (x1, y1), (x0, y1)])
        shade(r, piece, stone)
    paint(r, line(32, 16, 6, 9, 9, 13, 1.0), ramp[3])
    outline(r, r[..., 3] > 0)
    place(img, r, 32)
    return img


# ------------------------------------------------------------------ H15 Gravats montants
def rising_rubble_parts(w):
    ramp = world_ramp(w)
    stone = ["#24182e", "#3e2c4a", "#5e4870", "#86709a"] if BIOMES[w][0] == "ruines" else [ramp[0], ramp[1], ramp[2], ramp[3]]
    img = blank(96, 24)
    shapes = [
        [(2, 3), (20, 1), (23, 12), (19, 23), (4, 22), (1, 12)],
        [(4, 1), (22, 4), (22, 18), (14, 23), (2, 19), (1, 8)],
        [(1, 4), (12, 1), (23, 5), (21, 21), (8, 23), (2, 17)],
    ]
    for k in range(4):
        s = blank(24, 24)
        m = poly(24, 24, shapes[k % 3])
        if k == 3:  # crumbling at the top
            X, Y = grid(24, 24)
            m &= ((X.astype(int) + Y.astype(int) * 3) % 5 != 0) & (Y > 4)
        shade(s, m, stone)
        # its jagged underside, glowing (it hurts from below)
        X, Y = grid(24, 24)
        teeth = m & (Y > 17) & ((X.astype(int) % 4) < 2)
        paint(s, teeth, ramp[3])
        paint(s, line(24, 24, 6, 8, 12, 12, 1.0), ramp[4])
        outline(s, s[..., 3] > 0)
        place(img, s, k * 24)
    return img


# ------------------------------------------------------------------ H16 Seconde suspendue
def suspended_second_parts(w):
    ramp = world_ramp(w)
    img = blank(56, 32)
    m = blank(24, 32)
    body = poly(24, 32, [(7, 2), (17, 2), (22, 31), (2, 31)])
    shade(m, body, BRASS[:5])
    window = poly(24, 32, [(9, 6), (15, 6), (17, 26), (7, 26)])
    shade(m, window, ramp[:3])
    for y in (10, 14, 18, 22):
        paint(m, rect(24, 32, 9, y, 15, y + 1), ramp[3])
    outline(m, body)
    place(img, m, 0)
    arm = blank(8, 32)
    shade(arm, rect(8, 32, 3, 2, 5, 29), BRASS[2:])
    shade(arm, rect(8, 32, 1, 9, 7, 13), ramp[2:])
    paint(arm, disc(8, 32, 4, 29, 1.5), BRASS[5])
    place(img, arm, 24)
    fz = blank(24, 32)
    for (x, y) in ((5, 6), (19, 9), (4, 20), (20, 24), (12, 3)):
        paint(fz, line(24, 32, x - 2, y, x + 2, y, 0.9) | line(24, 32, x, y - 2, x, y + 2, 0.9), "#ffffff")
    paint(fz, rect(24, 32, 8, 12, 10, 20) | rect(24, 32, 14, 12, 16, 20), ramp[4])  # the pause of the second
    place(img, fz, 32)
    return img


def suspended_page_parts(w):
    ramp = world_ramp(w)
    img = blank(64, 8)
    paper = ["#8a8270", "#c8c0a8", "#ece6d2", "#fffaf0"]
    p = blank(32, 8)
    m = rect(32, 8, 0, 0, 32, 5)
    shade(p, m, paper)
    for x in range(3, 30, 3):
        paint(p, rect(32, 8, x, 2, x + 2, 3), "#8a8270")
    paint(p, rect(32, 8, 0, 0, 32, 1), ramp[3])
    outline(p, m, ramp[0])
    place(img, p, 0)
    q = blank(32, 8)
    X, Y = grid(32, 8)
    m = (Y > 1 + np.sin(X * 0.3) * 1.5) & (Y < 5.5 + np.sin(X * 0.3) * 1.5)
    shade(q, m, paper)
    outline(q, m, ramp[0])
    place(img, q, 32)
    return img


# ------------------------------------------------------------------ H17 Aiguille
def clock_hand_parts(w):
    ramp = world_ramp(w)
    img = blank(64, 16)
    bar = blank(16, 16)
    m = rect(16, 16, 0, 4, 16, 12)
    shade(bar, m, BRASS[1:])
    paint(bar, rect(16, 16, 0, 7, 16, 9), ramp[2])
    paint(bar, disc(16, 16, 8, 8, 1.1), ramp[4])
    paint(bar, rect(16, 16, 0, 4, 16, 5), BRASS[5])
    place(img, bar, 0)
    tip = blank(16, 16)
    m = poly(16, 16, [(0, 4), (8, 4), (16, 8), (8, 12), (0, 12)])
    shade(tip, m, BRASS[1:])
    paint(tip, poly(16, 16, [(2, 7), (9, 7), (12, 8), (9, 9), (2, 9)]), ramp[3])
    outline(tip, m)
    place(img, tip, 16)
    tail = blank(16, 16)
    m = rect(16, 16, 6, 4, 16, 12) | disc(16, 16, 6, 8, 5.5)
    shade(tail, m, BRASS[1:])
    paint(tail, disc(16, 16, 6, 8, 2.5), ramp[2])
    outline(tail, m)
    place(img, tail, 32)
    hub = blank(16, 16)
    m = disc(16, 16, 8, 8, 6.5)
    shade(hub, m, BRASS[2:])
    paint(hub, disc(16, 16, 8, 8, 2.4), ramp[4])
    outline(hub, m)
    place(img, hub, 48)
    return img


# ------------------------------------------------------------------ H18 Heures
def hour_clock_parts(w):
    ramp = world_ramp(w)
    img = blank(56, 48)
    f = blank(48, 48)
    bezel = disc(48, 48, 24, 24, 23.5)
    shade(f, bezel, BRASS[1:])
    face = disc(48, 48, 24, 24, 19.5)
    shade(f, face, [ramp[2], ramp[3], ramp[4], "#ffffff"], 0.2)
    for i in range(12):
        a = TAU * i / 12
        major = i % 3 == 0
        r0, r1 = (13, 18.5) if major else (15.5, 18.5)
        paint(f, line(48, 48, 24 + math.sin(a) * r0, 24 - math.cos(a) * r0, 24 + math.sin(a) * r1, 24 - math.cos(a) * r1,
                      1.8 if major else 1.0), ramp[0] if major else ramp[1])
    paint(f, disc(48, 48, 24, 24, 2.5), BRASS[2])
    outline(f, bezel)
    place(img, f, 0)
    hand = blank(8, 24)
    m = poly(8, 24, [(4, 2), (6.5, 9), (5, 23), (3, 23), (1.5, 9)])
    shade(hand, m, ["#140c06", "#2c1c10", "#4a3420"])
    paint(hand, line(8, 24, 4, 5, 4, 12, 1.0), ramp[1])
    place(img, hand, 48)
    return img


SHEETS = [
    # type, builder, width, row, icon part (x, y, w, h) — in the default world's row
    ("gear", gear_parts, 112, 64, (0, 0, 64, 64)),
    ("pendulum", pendulum_parts, 56, 16, (0, 0, 32, 16)),
    ("escapement", escapement_parts, 80, 16, (0, 0, 48, 16)),
    ("winding_key", winding_key_parts, 64, 24, (0, 0, 16, 24)),
    ("time_field", time_field_parts, 64, 32, (0, 0, 32, 32)),
    ("flash_vine", flash_vine_parts, 96, 16, (0, 0, 16, 16)),
    ("bud", bud_parts, 240, 24, (96, 0, 48, 24)),
    ("thorn_wall", thorn_wall_parts, 48, 32, (0, 0, 48, 32)),
    ("snowflake", snowflake_parts, 128, 16, (0, 0, 32, 16)),
    ("frozen_hourglass", frozen_hourglass_parts, 96, 32, (0, 0, 24, 32)),
    ("time_loop", time_loop_parts, 72, 32, (0, 0, 32, 32)),
    ("nova_echo", nova_echo_parts, 24, 24, (0, 0, 24, 24)),
    ("pressure_plate", pressure_plate_parts, 64, 8, (0, 0, 32, 8)),
    ("rewind_stone", rewind_stone_parts, 64, 16, (0, 0, 32, 16)),
    ("rising_rubble", rising_rubble_parts, 96, 24, (0, 0, 24, 24)),
    ("suspended_second", suspended_second_parts, 56, 32, (0, 0, 24, 32)),
    ("suspended_page", suspended_page_parts, 64, 8, (0, 0, 32, 8)),
    ("clock_hand", clock_hand_parts, 64, 16, (0, 0, 64, 16)),
    ("hour_clock", hour_clock_parts, 56, 48, (0, 0, 48, 48)),
]
# The default world of each object (game/levels/ObjectTypes.cpp): its icon's row.
DEFAULT_WORLD = {"flash_vine": "serre", "bud": "serre", "thorn_wall": "serre", "snowflake": "glacier", "frozen_hourglass": "glacier",
                 "time_loop": "forge", "nova_echo": "forge", "pressure_plate": "forge", "rewind_stone": "ruines",
                 "rising_rubble": "ruines", "suspended_second": "archives", "suspended_page": "archives"}


def static_sizes():
    """The files written and their sizes (characters/validate.py checks them)."""
    out = {}
    for name, _, width, row, _ in SHEETS:
        out[OUT + name + ".png"] = (width, row * len(BIOMES))
        out[OUT + name + "_icon.png"] = (24, 24)
    return out


def build():
    for name, fn, width, row, part in SHEETS:
        img = sheet(fn, width, row)
        save_png(img, OUT + name + ".png")
        w = WORLD_INDEX[DEFAULT_WORLD.get(name, "cadran")]
        if name == "gear":  # the gear's icon: its disc with its teeth around it
            disc_img = Image.fromarray(img[w * row:w * row + 64, 0:64], "RGBA")
            tooth = Image.fromarray(img[w * row:w * row + 16, 96:112], "RGBA")
            full = Image.new("RGBA", (80, 80), (0, 0, 0, 0))
            for k in range(10):
                canvas = Image.new("RGBA", (80, 80), (0, 0, 0, 0))
                canvas.paste(tooth, (32, 2), tooth)
                full.alpha_composite(canvas.rotate(-36 * k, resample=Image.NEAREST, center=(40, 40)))
            full.alpha_composite(disc_img, (8, 8))
            ic = np.array(full.resize((24, 24), Image.NEAREST))
        else:
            ic = icon(img, w, row, part)
        save_png(ic, OUT + name + "_icon.png")


if __name__ == "__main__":
    build()
    print("clockwork sheets:", len(SHEETS))
