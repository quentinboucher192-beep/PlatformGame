"""Lot D of the textures, the sheets after the revivals (world_fx.py builds and checks them all):

* object_fx (sprites/objects/object_fx.png, 64x64, WHITE, linear filtering): the soft shapes of the objects and the
  powers — bubble (its shell), bubble_shine, pop 4 (its burst), nova (the frost nova's ice), frost_ring (its edge of
  shards), orb (a bead of light: the hook, a charge, a pip), blade (a blade of the triblade: from the centre toward +x),
  rope 4 (the grapple's cord, seamless along x), shackle (the Maléfice's fetter), bar (a capsule: gauges), star (a
  star of five points).
* level_parts (sprites/objects/level_parts.png, 16x16 pixel art, coloured): the Phénix's perch of embers (ember_l,
  ember_m 2, ember_r; ember_seam 4 its fiery seams, white, tinted; ember_flame 4 tongues of flame, white), the Titan's
  foundry (belt (tiled along x), roller, lamp 2, housing_l, housing_m, housing_r (16 x 32: two frames high), cylinder,
  press_lamp 2, needle (white, tinted)), the frozen enemy's block of ice (ice: nine-slice, border 6, translucent).
* crypt_altar (sprites/objects/crypt_altar.png, 48x40 pixel art, pivot [24, 40]): the Liche's altar (altar), its runes
  (runes 3: white, tinted with the light of the Liche's phase), its eyes (eyes: white, tinted), a candle of soul fire
  (candle, wax only: its flame is a light), the pipe of a valve of the foundry (valve: 32x32 inside the frame) and its
  gauge's face.
* bip (ui/bip.png, 96x96, smooth: linear filtering, pivot [48, 48]): Bip, the helper of the tutorial (bip: eyes open, bip_blink),
  drawn in the world and on the tutorial's cards.
"""
import math

import numpy as np

import world_fx as W  # noqa: E402  (the helpers of the soft frames)

TAU = 2 * math.pi
S = W.S
C0 = W.C0


# ============================================================================ object_fx: soft shapes (white)
def bubble():
    x, y = W.grid()
    rr = np.hypot(x - C0, y - C0)
    rim = W.gauss(rr - 27.0, 1.1) * 0.9 + W.gauss(rr - 27.0, 3.0) * 0.25
    body = W.sstep(27.5, 25.0, rr) * (0.16 + 0.22 * (rr / 27.0) ** 3)
    # Swirls of colour on its film (the game tints them): faint bands.
    film = W.sstep(27.5, 24.0, rr) * (0.06 + 0.06 * np.sin((x * 0.21 + y * 0.13) + 2.0 * W.fbm(S, S, 1201)))
    a = np.clip(rim + body + film, 0.0, 1.0) * W.window(x, y, 2.0)
    return [W.white(a, 0.85 + 0.15 * np.clip(rim, 0, 1))]


def bubble_shine():
    x, y = W.grid()
    # A crescent of light at the top left and a glint, as the old highlight.
    d1 = np.hypot(x - (C0 - 9.0), y - (C0 - 10.0))
    crescent = W.sstep(9.5, 7.5, d1) * W.sstep(4.0, 7.0, np.hypot(x - (C0 - 6.0), y - (C0 - 7.0)))
    glint = W.gauss(np.hypot(x - (C0 - 11.0), y - (C0 - 12.0)), 2.2)
    dot = W.gauss(np.hypot(x - (C0 + 13.0), y - (C0 + 11.0)), 1.3) * 0.7
    return [W.white(np.clip(crescent * 0.75 + glint + dot, 0.0, 1.0) * W.window(x, y, 2.0))]


def pops():
    """Its burst: the film tearing into a ring of droplets flying out, fading."""
    out = []
    x, y = W.grid()
    rr = np.hypot(x - C0, y - C0)
    ang = np.arctan2(y - C0, x - C0)
    for f in range(4):
        k = (f + 1) / 4.0
        r = 20.0 + 9.0 * k
        torn = 0.5 + 0.5 * np.cos(ang * 9.0 + f * 0.7)
        ring = W.gauss(rr - r, 1.0 + 0.6 * k) * (1.0 - 0.75 * k) * (0.35 + 0.65 * torn)
        drops = np.zeros_like(x)
        for q in range(12):
            t = TAU * q / 12.0 + 0.26
            dr = r + 3.0 + 3.0 * k * (1 + (q % 3))
            px, py = C0 + math.cos(t) * dr, C0 + math.sin(t) * dr
            drops = np.maximum(drops, W.gauss(np.hypot(x - px, y - py), 1.2 - 0.25 * k) * (1.0 - 0.6 * k))
        a = np.clip(np.maximum(ring, drops), 0.0, 1.0) * W.window(x, y, 2.0)
        out.append(W.white(a))
    return out


def nova():
    """The frost nova's ice: a disc of frost (crystals, brighter toward its edge), nothing hard."""
    x, y = W.grid()
    rr = np.hypot(x - C0, y - C0)
    ang = np.arctan2(y - C0, x - C0)
    n = W.fbm(S, S, 1301, base=5, octaves=3)
    crystals = 0.5 + 0.5 * np.cos(ang * 18.0 + n * 5.0)
    inside = W.sstep(29.5, 26.5, rr)
    a = inside * (0.10 + 0.22 * (rr / 29.0) ** 2 + 0.10 * crystals * (rr / 29.0)) + W.gauss(rr - 28.5, 1.6) * 0.6
    return [W.white(np.clip(a, 0.0, 1.0) * W.window(x, y, 1.5))]


def frost_ring():
    """Its edge: a bright ring, twelve shards of ice pointing out, a fainter ring inside it."""
    x, y = W.grid()
    rr = np.hypot(x - C0, y - C0)
    ang = np.arctan2(y - C0, x - C0)
    a = W.gauss(rr - 25.0, 1.0) * 0.95 + W.gauss(rr - 25.0, 2.8) * 0.3 + W.gauss(rr - 20.5, 0.8) * 0.45
    for q in range(12):
        t = TAU * q / 12.0
        da = np.abs((ang - t + math.pi) % TAU - math.pi)
        length = 5.5 if q % 2 == 0 else 3.5
        shard = W.sstep(25.0 + length, 24.0, rr) * W.sstep(0.0, 1.0, rr - 24.5) * W.sstep(0.11 * (1.0 - (rr - 25.0) / length), 0.0, da)
        a = np.maximum(a, shard * 0.95)
    return [W.white(np.clip(a, 0.0, 1.0) * W.window(x, y, 1.5))]


def orb():
    x, y = W.grid()
    rr = np.hypot(x - C0, y - C0)
    a = np.clip(W.sstep(24.0, 18.0, rr) * 0.85 + W.gauss(rr, 10.0) * 0.35, 0.0, 1.0) * W.window(x, y, 2.0)
    return [W.white(a, 0.8 + 0.2 * W.sstep(18.0, 4.0, rr))]


def blade():
    """A blade of light swept back, from the centre toward +x (the game turns it three times round the core)."""
    x, y = W.grid()
    # Its edge an arc from the core to its tip, its back a tighter arc: a crescent.
    tip = (C0 + 29.0, C0 + 8.0)
    front = W.seg_dist(x, y, (C0 + 2.0, C0 - 6.0), (C0 + 16.0, C0 - 5.0))
    front = np.minimum(front, W.seg_dist(x, y, (C0 + 16.0, C0 - 5.0), tip))
    back = np.minimum(W.seg_dist(x, y, (C0 + 2.0, C0 + 3.0), (C0 + 15.0, C0 + 3.5)), W.seg_dist(x, y, (C0 + 15.0, C0 + 3.5), tip))
    # Inside the crescent: between the two lines.
    u = np.clip((x - C0) / 29.0, 0.0, 1.0)
    top = C0 - 6.0 + u * 2.0 + 12.0 * u ** 3
    bot = C0 + 3.0 + u * 0.5 + 4.5 * u ** 3
    inside = W.sstep(top - 0.8, top + 0.8, y) * W.sstep(bot + 0.8, bot - 0.8, y) * W.sstep(C0 + 1.0, C0 + 3.0, x)
    a = inside * (0.55 + 0.45 * u) + W.gauss(front, 0.8) * 1.0 + W.gauss(back, 0.7) * 0.5 + W.gauss(front, 2.6) * 0.3
    return [W.white(np.clip(a, 0.0, 1.0) * W.window(x, y, 2.0), 0.85 + 0.15 * W.gauss(front, 1.0))]


def ropes():
    """The grapple's cord, seamless along x (period 64): two strands twisted, a glow round them."""
    out = []
    x, y = W.grid()
    for f in range(4):
        ph = TAU * f / 4.0
        a = W.gauss(y - C0, 3.2) * 0.3
        for side in (0.0, math.pi):
            # Each strand a row of beads twisting round the axis (8 twists a period).
            cy = C0 + 1.6 * np.sin(TAU * x * 8.0 / S + ph + side)
            near = 0.5 + 0.5 * np.cos(TAU * x * 8.0 / S + ph + side)
            a = np.maximum(a, W.gauss(y - cy, 0.9) * (0.55 + 0.45 * near))
        a = np.clip(a, 0.0, 1.0) * W.sstep(20.0, 25.0, y) * W.sstep(20.0, 25.0, S - y)
        out.append(W.white(a, 0.8 + 0.2 * np.clip(a, 0, 1)))
    return out


def shackle():
    """The Maléfice's fetter (seen from the front): a chain of soul fire between two rings, across the frame."""
    x, y = W.grid()
    a = np.zeros_like(x)
    for cx in (C0 - 22.0, C0 + 22.0):
        rr = np.hypot((x - cx) * 1.0, (y - (C0 - 2.0)) * 1.0)
        a = np.maximum(a, W.gauss(rr - 5.5, 0.9))
    for q in range(5):
        cx = C0 - 13.0 + q * 6.5
        rr = np.hypot((x - cx) / 1.6, (y - C0) / (1.0 if q % 2 == 0 else 0.55))
        a = np.maximum(a, W.gauss(rr - 2.0, 0.6) * 0.9)
    a = np.maximum(a, W.gauss(y - C0, 3.0) * W.sstep(30.0, 24.0, np.abs(x - C0)) * 0.25)
    return [W.white(np.clip(a, 0.0, 1.0) * W.window(x, y, 2.0))]


def bar():
    """A capsule along x (rows 26-38), its ends round: a gauge's track or fill."""
    x, y = W.grid()
    d = np.maximum(np.abs(x - C0) - 26.0, 0.0)
    rr = np.hypot(d, y - C0)
    a = W.sstep(6.5, 5.0, rr)
    lum = 0.85 + 0.15 * W.sstep(C0 + 2.0, C0 - 4.0, y)
    return [W.white(a * W.window(x, y, 1.5), lum)]


def star():
    x, y = W.grid()
    ang = np.arctan2(y - C0, x - C0) + math.pi / 2
    rr = np.hypot(x - C0, y - C0)
    # A five-pointed star: its radius between 0.42 and 1 of 26 with the angle.
    k = np.abs(((ang / (TAU / 5.0)) % 1.0) - 0.5) * 2.0  # 1 at a point, 0 between two
    edge = 26.0 * (0.42 + 0.58 * k ** 1.6)
    a = W.sstep(edge + 1.0, edge - 1.0, rr) + W.gauss(rr, 12.0) * 0.15
    return [W.white(np.clip(a, 0.0, 1.0) * W.window(x, y, 2.0))]


def zone():
    """A soft zone (nine-slice, corners 16 px): a rounded rectangle 3 px inside the frame, its body faint, its rim bright
    and soft (a field of time, a frozen second, a flash over an area)."""
    x, y = W.grid()
    half, rad = S / 2.0 - 3.0, 9.0
    qx = np.abs(x - C0) - (half - rad)
    qy = np.abs(y - C0) - (half - rad)
    sd = np.hypot(np.maximum(qx, 0.0), np.maximum(qy, 0.0)) + np.minimum(np.maximum(qx, qy), 0.0) - rad  # < 0 inside
    body = W.sstep(0.8, -0.8, sd) * 0.28
    rim = W.gauss(sd + 2.0, 0.9) * 0.95 + W.gauss(sd + 2.0, 2.4) * 0.25
    return [W.white(np.clip(body + rim, 0.0, 1.0), 0.85 + 0.15 * np.clip(rim, 0.0, 1.0))]


def sleep_z():
    """The « z » of a sleeping creature: a soft white z 40 px wide (x and y 12-52), its strokes 7 px (0.18 of it)."""
    x, y = W.grid()
    lo, hi, half = 12.0, 52.0, 3.6
    top = W.seg_dist(x, y, (lo + half, lo + half), (hi - half, lo + half))
    diag = W.seg_dist(x, y, (hi - half, lo + half), (lo + half, hi - half))
    bottom = W.seg_dist(x, y, (lo + half, hi - half), (hi - half, hi - half))
    d = np.minimum(np.minimum(top, diag), bottom)
    a = W.sstep(half + 0.9, half - 0.9, d) + W.gauss(d, 5.0) * 0.12
    return [W.white(np.clip(a, 0.0, 1.0) * W.window(x, y, 2.0))]


RING_FRAME = 128   # the rings of the cosmetics: their frame,
RING_R = 58.0      # their radius,
RING_RATIOS = (0.0125, 0.025, 0.05, 0.1, 0.2, 0.4)  # and their bands' thicknesses, of the radius (the game picks the nearest)


def cosmetic_ring(ratio):
    """A ring of radius 58 in a 128-px frame, its band `ratio` of the radius thick (solid, antialiased), a faint glow:
    drawn at any size, a ring keeps its thickness through the frame of the nearest ratio."""
    x, y = W.grid(RING_FRAME, RING_FRAME)
    c = RING_FRAME / 2.0
    d = np.abs(np.hypot(x - c, y - c) - RING_R)
    half = RING_R * ratio / 2.0
    a = W.sstep(half + 0.7, half - 0.7, d) + W.gauss(d, max(1.2, half * 1.6)) * 0.16
    return W.white(np.clip(a, 0.0, 1.0) * W.window(x, y, 2.0, RING_FRAME, RING_FRAME))


def cosmetic_ring_clips():
    """One row, frame k at x = 128 k: ring_0 (the thinnest) to ring_5."""
    return [("ring_%d" % k, [cosmetic_ring(r)], {"fps": 1}) for k, r in enumerate(RING_RATIOS)]


def cosmetic_line():
    """A soft line along x (its core σ 2 px: about 4.7 px at half height), its two ends fading over 6 px."""
    x, y = W.grid()
    a = (W.gauss(y - C0, 2.0) + W.gauss(y - C0, 5.0) * 0.15) * W.sstep(0.0, 6.0, x) * W.sstep(S, S - 6.0, x)
    return W.white(np.clip(a, 0.0, 1.0))


def cosmetic_star():
    """A filled five-pointed star (its points at 26 px, between them 0.45 of it, the first one up), edges soft."""
    x, y = W.grid()
    ang = np.arctan2(y - C0, x - C0) + math.pi / 2
    rr = np.hypot(x - C0, y - C0)
    k = np.abs(((ang / (TAU / 5.0)) % 1.0) - 0.5) * 2.0  # 1 at a point, 0 between two
    # The edge between a point (26) and the hollow (11.7) is a straight line: its radius along the angle.
    t = (1.0 - k) * (TAU / 10.0)  # the angle from the nearest point
    inner, outer, half = 26.0 * 0.45, 26.0, TAU / 10.0
    # The polar line through (outer, 0) and (inner, half): r(t) = outer·inner·sin(half) / (outer·sin(t) + inner·sin(half - t)).
    edge = outer * inner * math.sin(half) / (outer * np.sin(t) + inner * np.sin(half - t))
    a = W.sstep(edge + 0.8, edge - 0.8, rr)
    return W.white(np.clip(a, 0.0, 1.0) * W.window(x, y, 1.5))


def cosmetic_clips():
    """The soft shapes of the cosmetics (trails, victories) in ONE row, in this order (the game reads frame k at
    x = 64 k): 0 dot, 1 line, 2 star. Their rings: cosmetic_ring_clips."""
    return [("dot", orb(), {"fps": 1}), ("line", [cosmetic_line()], {"fps": 1}), ("star", [cosmetic_star()], {"fps": 1})]


def object_fx_clips():
    return [("bubble", bubble(), {"fps": 1}), ("bubble_shine", bubble_shine(), {"fps": 1}), ("pop", pops(), {"fps": 12, "loop": False}),
            ("nova", nova(), {"fps": 1}), ("frost_ring", frost_ring(), {"fps": 1}), ("orb", orb(), {"fps": 1}), ("blade", blade(), {"fps": 1}),
            ("rope", ropes(), {"fps": 12}), ("shackle", shackle(), {"fps": 1}), ("bar", bar(), {"fps": 1}), ("star", star(), {"fps": 1}),
            ("zone", zone(), {"fps": 1}), ("sleep_z", sleep_z(), {"fps": 1})]


# ============================================================================ pixel art helpers
def hexc(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)


def blank(w, h):
    return np.zeros((h, w, 4), np.uint8)


def fill(img, x0, y0, x1, y1, c):
    """Rows y0..y1-1, columns x0..x1-1 (clipped)."""
    h, w = img.shape[:2]
    x0, x1 = max(0, int(x0)), min(w, int(x1))
    y0, y1 = max(0, int(y0)), min(h, int(y1))
    if x1 > x0 and y1 > y0:
        img[y0:y1, x0:x1] = c


def put(img, x, y, c):
    h, w = img.shape[:2]
    if 0 <= x < w and 0 <= y < h:
        img[int(y), int(x)] = c


def disc(img, cx, cy, r, c):
    h, w = img.shape[:2]
    ys, xs = np.mgrid[0:h, 0:w]
    m = (xs + 0.5 - cx) ** 2 + (ys + 0.5 - cy) ** 2 <= r * r
    img[m] = c


def outline(img, c=(18, 16, 24, 255)):
    """A 1 px outline round what is drawn (inside the frame)."""
    a = img[..., 3] > 0
    n = np.zeros_like(a)
    n[1:, :] |= a[:-1, :]
    n[:-1, :] |= a[1:, :]
    n[:, 1:] |= a[:, :-1]
    n[:, :-1] |= a[:, 1:]
    img[n & ~a] = c
    return img


def noise_px(w, h, seed):
    return np.random.default_rng(seed).random((h, w))


# ============================================================================ level_parts (16x16)
CHAR = [hexc('#5c463e'), hexc('#3e2e2e'), hexc('#2c2024'), hexc('#1a1214')]


def ember_tile(kind, seed):
    """A tile of the perch of embers: charcoal, a crusty lighter top, a dark bottom (kind: l, m, r)."""
    img = blank(16, 16)
    rng = noise_px(16, 16, seed)
    for yy in range(16):
        for xx in range(16):
            if yy < 3:
                c = CHAR[0] if rng[yy, xx] > 0.25 else CHAR[1]
            elif yy >= 14:
                c = CHAR[3]
            else:
                c = CHAR[1] if rng[yy, xx] > 0.3 else CHAR[2]
            img[yy, xx] = c
    # Its top crust: lumps (a lighter pixel here and there).
    for xx in range(16):
        if rng[0, xx] > 0.7:
            img[0, xx] = hexc('#7a5e50')
    if kind == "l":
        img[:, 0] = CHAR[3]
        img[0, 0] = (0, 0, 0, 0)
        img[15, 0] = (0, 0, 0, 0)
        img[1:14, 1] = CHAR[2]
    if kind == "r":
        img[:, 15] = CHAR[3]
        img[0, 15] = (0, 0, 0, 0)
        img[15, 15] = (0, 0, 0, 0)
        img[1:14, 14] = CHAR[2]
    return img


def ember_seams(seed):
    """Its fiery seams (white: the game tints them with the fire and pulses them), a crack across each tile."""
    out = []
    for v in range(4):
        img = blank(16, 16)
        rng = np.random.default_rng(seed + v)
        xx = int(rng.integers(2, 6))
        yy = 4 + int(rng.integers(0, 3))
        while xx < 15 and yy < 13:
            put(img, xx, yy, (255, 255, 255, 255))
            if rng.random() < 0.6:
                xx += 1
            else:
                yy += 1
        # A second short vein.
        xx, yy = 9 + int(rng.integers(0, 4)), 8 + int(rng.integers(0, 3))
        for _ in range(4):
            put(img, xx, yy, (255, 255, 255, 200))
            xx -= 1
            yy += 1 if rng.random() < 0.5 else 0
        out.append(img)
    return out


def ember_flames():
    """Tongues of flame rising from the bottom of the tile (white, the game tints and adds them), 4 frames."""
    out = []
    for f in range(4):
        img = blank(16, 16)
        for t in range(3):
            cx = 2.5 + t * 5.0 + math.sin(f * 1.6 + t) * 0.8
            hgt = 9 + 4 * math.sin(f * TAU / 4 + t * 2.1) + (t == 1) * 2
            for yy in range(16):
                rise = 15 - yy
                if rise > hgt:
                    continue
                half = 2.0 * (1.0 - rise / (hgt + 1.0)) ** 0.7
                sway = math.sin(f * 1.3 + rise * 0.5 + t) * 0.7 * rise / max(hgt, 1)
                for xx in range(16):
                    d = abs(xx + 0.5 - (cx + sway))
                    if d <= half + 0.25:
                        a = 255 if d <= half * 0.5 else 170
                        if img[yy, xx, 3] < a:
                            img[yy, xx] = (255, 255, 255, a)
        out.append(img)
    return out


STEEL = [hexc('#c8d0dc'), hexc('#8a94a6'), hexc('#5a6274'), hexc('#3c4250'), hexc('#22262e')]
BRASS = [hexc('#f0d890'), hexc('#c8aa5a'), hexc('#96783c'), hexc('#5a4626')]
RUBBER = [hexc('#3a3a42'), hexc('#26262c'), hexc('#18181c')]


def belt():
    """The belt (tiled along x, the game slides it): dark rubber, a steel slat 9 px wide every 16."""
    img = blank(16, 8)
    fill(img, 0, 0, 16, 8, RUBBER[1])
    fill(img, 0, 7, 16, 8, RUBBER[2])
    fill(img, 0, 4, 16, 5, hexc('#3a3c44'))
    fill(img, 0, 1, 9, 4, STEEL[2])
    fill(img, 0, 1, 9, 2, STEEL[1])
    fill(img, 8, 1, 9, 4, STEEL[3])
    return img


def roller():
    img = blank(8, 8)
    disc(img, 4.0, 4.0, 3.9, STEEL[3])
    disc(img, 4.0, 4.0, 3.2, STEEL[1])
    disc(img, 3.6, 3.6, 2.0, STEEL[0])
    disc(img, 4.0, 4.0, 1.4, BRASS[1])
    put(img, 3, 3, BRASS[0])
    return img


def lamps():
    """A lamp along the belt's edge (8 x 4): its housing and dark lens; frame 1 its lens lit alone (white, tinted with the
    light of the Titan's phase and drawn over frame 0)."""
    off = blank(8, 4)
    fill(off, 1, 0, 7, 4, STEEL[3])
    fill(off, 2, 1, 6, 3, hexc('#463c28'))
    lit = blank(8, 4)
    fill(lit, 2, 1, 6, 3, (236, 236, 236, 255))
    put(lit, 2, 1, (255, 255, 255, 255))
    return [off, lit]


def housing(kind):
    """The press's housing in the roof (16 x 32, tiled along x): riveted steel, a band of hazard stripes near its
    bottom, its edge darker at the two ends (kind: l, m, r)."""
    img = blank(16, 32)
    fill(img, 0, 0, 16, 32, STEEL[4])
    fill(img, 0, 0, 16, 29, STEEL[2])
    fill(img, 0, 0, 16, 2, STEEL[1])
    fill(img, 0, 28, 16, 29, STEEL[3])
    # Plates: a seam every 16 px (at the tile's left), rivets near the top.
    fill(img, 0, 2, 1, 26, STEEL[3])
    put(img, 4, 4, BRASS[1])
    put(img, 12, 4, BRASS[1])
    put(img, 4, 3, BRASS[0])
    put(img, 12, 3, BRASS[0])
    # The band of stripes (rows 26-28): yellow and black slanting.
    for xx in range(16):
        for yy in range(25, 28):
            img[yy, xx] = hexc('#f0be28') if ((xx + yy) // 3) % 2 == 0 else hexc('#1e1e22')
    if kind == "l":
        fill(img, 0, 0, 2, 32, STEEL[4])
        fill(img, 2, 2, 3, 28, STEEL[1])
    if kind == "r":
        fill(img, 14, 0, 16, 32, STEEL[4])
        fill(img, 13, 2, 14, 28, STEEL[3])
    return img


def cylinder():
    """A hydraulic cylinder of the housing (10 x 22 in a 16 x 32 frame, at its top): a polished rod in a sleeve."""
    img = blank(16, 32)
    fill(img, 3, 0, 13, 22, STEEL[3])
    fill(img, 4, 0, 12, 22, STEEL[1])
    fill(img, 6, 0, 9, 22, STEEL[0])
    fill(img, 4, 0, 5, 22, STEEL[2])
    fill(img, 11, 0, 12, 22, STEEL[2])
    fill(img, 2, 0, 14, 2, BRASS[2])
    fill(img, 2, 20, 14, 22, BRASS[2])
    fill(img, 3, 20, 13, 21, BRASS[1])
    return img


def press_lamps():
    out = []
    for on in (False, True):
        img = blank(8, 8)
        disc(img, 4.0, 4.0, 3.6, STEEL[4])
        disc(img, 4.0, 4.0, 2.8, hexc('#ff5032') if on else hexc('#5a3228'))
        if on:
            disc(img, 3.4, 3.4, 1.1, hexc('#ffd0c0'))
        out.append(img)
    return out


def needle():
    """A gauge's needle from the centre toward +x (white: the game tints it red and turns it)."""
    img = blank(8, 8)
    for xx in range(4, 8):
        put(img, xx, 3, (255, 255, 255, 255))
    put(img, 4, 4, (255, 255, 255, 255))
    put(img, 3, 3, (255, 255, 255, 255))
    return img


def ice():
    """The frozen enemy's block (nine-slice, border 6): translucent ice, a bright top, a light edge, two glints."""
    img = blank(16, 16)
    rng = noise_px(16, 16, 77)
    for yy in range(16):
        for xx in range(16):
            v = 0.5 + 0.5 * math.sin((xx - yy) * 0.9) * 0.4 + rng[yy, xx] * 0.2
            c = (int(120 + 40 * v), int(200 + 25 * v), 255, int(110 + 40 * v))
            img[yy, xx] = c
    fill(img, 0, 0, 16, 2, (235, 250, 255, 235))
    img[:, 0] = (205, 242, 255, 235)
    img[:, 15] = (150, 215, 245, 235)
    img[15, :] = (120, 190, 235, 235)
    img[0, :] = (240, 252, 255, 240)
    # Glints in the left column's band (they repeat with its middle).
    for k in range(4):
        put(img, 2 + k // 2, 10 - k * 2, (255, 255, 255, 190))
    put(img, 5, 12, (255, 255, 255, 150))
    return img


def level_parts_clips():
    tiles = [("ember_l", [ember_tile("l", 11)], {"fps": 1}), ("ember_m", [ember_tile("m", 12), ember_tile("m", 13)], {"fps": 1}),
             ("ember_r", [ember_tile("r", 14)], {"fps": 1}), ("ember_seam", ember_seams(21), {"fps": 1}),
             ("ember_flame", ember_flames(), {"fps": 12})]

    def pad16(img):
        """A smaller piece at the top left of a 16 x 16 frame."""
        out = blank(16, 16)
        out[:img.shape[0], :img.shape[1]] = img
        return out

    foundry = [("belt", [pad16(belt())], {"fps": 1}), ("roller", [pad16(roller())], {"fps": 1}), ("lamp", [pad16(f) for f in lamps()], {"fps": 1}),
               ("press_lamp", [pad16(f) for f in press_lamps()], {"fps": 1}), ("needle", [pad16(needle())], {"fps": 1}),
               ("ice", [ice()], {"fps": 1})]
    return tiles + foundry


def tall_clips():
    """The pieces two tiles high (16 x 32)."""
    return [("housing_l", [housing("l")], {"fps": 1}), ("housing_m", [housing("m")], {"fps": 1}), ("housing_r", [housing("r")], {"fps": 1}),
            ("cylinder", [cylinder()], {"fps": 1})]


# ============================================================================ crypt_altar (48 x 40)
STONE = [hexc('#68607a'), hexc('#46405a'), hexc('#38324a'), hexc('#28243a'), hexc('#1a1626')]


def altar():
    img = blank(48, 40)
    rng = noise_px(48, 40, 501)
    # The block, its left lit, its right in shade; joints of stones.
    fill(img, 3, 5, 45, 35, STONE[2])
    for yy in range(5, 35):
        for xx in range(3, 45):
            if rng[yy, xx] > 0.82:
                img[yy, xx] = STONE[1]
            elif rng[yy, xx] < 0.1:
                img[yy, xx] = STONE[3]
    fill(img, 3, 5, 6, 35, STONE[1])
    fill(img, 42, 5, 45, 35, STONE[3])
    for yy in (14, 24):
        fill(img, 6, yy, 42, yy + 1, STONE[3])
    for xx, y0, y1 in ((14, 5, 14), (32, 5, 14), (22, 15, 24), (10, 25, 35), (38, 25, 35)):
        fill(img, xx, y0, xx + 1, y1, STONE[3])
    # The slab on its top, the plinth at its foot.
    fill(img, 0, 0, 48, 6, STONE[1])
    fill(img, 0, 0, 48, 2, STONE[0])
    fill(img, 0, 5, 48, 6, STONE[3])
    fill(img, 0, 35, 48, 40, STONE[2])
    fill(img, 0, 35, 48, 36, STONE[1])
    fill(img, 0, 39, 48, 40, STONE[4])
    # The skull carved in its front (its eyes: sockets here, their light a frame of its own).
    bone = hexc('#8a8298')
    disc(img, 24.0, 19.5, 6.6, bone)
    fill(img, 20, 22, 28, 28, bone)
    disc(img, 23.0, 17.8, 3.0, hexc('#a49cb2'))
    for ex in (21.4, 26.6):
        disc(img, ex, 19.5, 1.9, STONE[4])
    put(img, 24, 22, STONE[4])
    for xx in (21, 23, 25, 27):
        fill(img, xx, 25, xx + 1, 28, STONE[3])
    # The two columns of runes: cut in the stone (their light: the frames `runes`).
    for cx in (9, 39):
        fill(img, cx - 3, 9, cx + 3, 31, STONE[3])
        fill(img, cx - 2, 10, cx + 2, 30, STONE[4])
    # The edge of the whole.
    img[0, :] = STONE[0]
    img[:, 0] = np.where(img[:, 0, 3:4] > 0, np.array(STONE[4]), img[:, 0])
    img[:, 47] = np.where(img[:, 47, 3:4] > 0, np.array(STONE[4]), img[:, 47])
    return img


def rune_glyph(img, kind, cx, cy):
    w = (255, 255, 255, 255)
    if kind == 0:  # a slash
        for k in range(5):
            put(img, cx - 2 + k, cy + k - 1, w)
    elif kind == 1:  # a ring
        for dx, dy in ((0, -2), (1, -2), (2, -1), (2, 0), (2, 1), (1, 2), (0, 2), (-1, 2), (-2, 1), (-2, 0), (-2, -1), (-1, -2)):
            put(img, cx + dx, cy + dy + 1, w)
    else:  # a bar and its foot
        for k in range(5):
            put(img, cx, cy - 1 + k, w)
        put(img, cx - 1, cy + 3, w)
        put(img, cx + 1, cy + 3, w)


def altar_runes():
    """The runes' light (white, tinted with the Liche's phase): three columns of three, their kinds shifted (a frame for
    each altar's place: the game picks it from where it stands)."""
    out = []
    for shift in range(3):
        img = blank(48, 40)
        for side, cx in ((0, 9), (1, 39)):
            for k in range(3):
                kind = (shift + k + side) % 3
                rune_glyph(img, kind, cx, 12 + k * 7)
        out.append(img)
    return out


def altar_eyes():
    img = blank(48, 40)
    for ex in (21.4, 26.6):
        disc(img, ex, 19.5, 1.5, (255, 255, 255, 255))
    return [img]


def candle():
    """A candle on the slab (wax only, at x 24 of the frame, its foot on row 39: the game places it)."""
    img = blank(48, 40)
    fill(img, 23, 32, 26, 40, hexc('#d6cebc'))
    fill(img, 23, 32, 24, 40, hexc('#f0ead8'))
    fill(img, 25, 33, 26, 40, hexc('#a89e88'))
    put(img, 24, 31, hexc('#3a3030'))
    put(img, 23, 33, hexc('#f0ead8'))
    put(img, 25, 34, hexc('#d6cebc'))
    return [img]


def valve():
    """A steam pipe of the foundry out of its ledge (the valve spot, 32 x 32 at the frame's bottom middle): flanges of
    brass at its two ends, a gauge on its side (its needle: `needle`, turned by the game)."""
    img = blank(48, 40)
    ox, oy = 8, 8  # the spot's 32 x 32 in the frame
    cx = ox + 16
    fill(img, cx - 5, oy + 4, cx + 5, oy + 32, STEEL[3])
    fill(img, cx - 4, oy + 4, cx + 4, oy + 32, STEEL[2])
    fill(img, cx - 3, oy + 4, cx, oy + 32, STEEL[1])
    fill(img, cx - 2, oy + 4, cx - 1, oy + 32, STEEL[0])
    for fy in (oy + 28, oy + 2):
        fill(img, cx - 9, fy, cx + 9, fy + 4, BRASS[2])
        fill(img, cx - 9, fy, cx + 9, fy + 1, BRASS[1])
        put(img, cx - 7, fy + 2, BRASS[0])
        put(img, cx + 6, fy + 2, BRASS[0])
    g = (cx + 9.0, oy + 32 * 0.55)
    disc(img, g[0], g[1], 4.4, BRASS[3])
    disc(img, g[0], g[1], 3.6, BRASS[1])
    disc(img, g[0], g[1], 2.8, hexc('#ebe6d7'))
    put(img, int(g[0]) - 2, int(g[1]), hexc('#8a8270'))
    put(img, int(g[0]) + 2, int(g[1]), hexc('#8a8270'))
    put(img, int(g[0]), int(g[1]) - 2, hexc('#8a8270'))
    return [outline(img)]


def altar_clips():
    return [("altar", [outline(altar())], {"fps": 1}), ("runes", altar_runes(), {"fps": 1}), ("eyes", altar_eyes(), {"fps": 1}),
            ("candle", candle(), {"fps": 1}), ("valve", valve(), {"fps": 1})]


# ============================================================================ Bip (96 x 96, smooth)
MINT = (143, 243, 234)
INK = (42, 33, 80)
PINK = (255, 179, 217)
GOLD = (255, 210, 122)
BIP = 96          # its frame
BIP_HALF = 27.0   # half the width of its body (the game: ui/screens/TutorialScenes.cpp, kBipHalf)


def box_sd(x, y, cx, cy, hw, hh, r):
    """Signed distance to a rounded rectangle (negative inside)."""
    qx = np.abs(x - cx) - (hw - r)
    qy = np.abs(y - cy) - (hh - r)
    return np.hypot(np.maximum(qx, 0.0), np.maximum(qy, 0.0)) + np.minimum(np.maximum(qx, qy), 0.0) - r


def cover(sd):
    """Antialiased coverage of a shape from its signed distance (one pixel of edge)."""
    return np.clip(0.5 - sd, 0.0, 1.0)


def bip(blink):
    """Bip as the tutorial drew it with shapes, smooth (drawn with linear filtering): its antenna and its light, its
    rounded body edged with ink, its screen of a face, two eyes (a line when it blinks), pink cheeks. Its body's centre is
    the frame's centre; its body is 2 x 27 px wide."""
    y, x = np.mgrid[0:BIP, 0:BIP].astype(np.float64) + 0.5
    s, c = BIP_HALF, BIP / 2.0
    rgb = np.zeros((BIP, BIP, 3))
    alpha = np.zeros((BIP, BIP))

    def over(cov, col, a=1.0):
        k = np.clip(cov, 0.0, 1.0) * a
        rgb[...] = rgb * (1.0 - k[..., None]) + np.array(col, np.float64)[None, None, :] * k[..., None]
        alpha[...] = alpha + k * (1.0 - alpha)

    top = c - s * 0.85
    # Antenna: its stalk, its light (a gold bulb with a pale glint).
    over(cover(box_sd(x, y, c, top - s * 0.25, max(1.0, s * 0.06), s * 0.25, 0.0)), INK)
    bulb = np.hypot(x - c, y - (c - s * 1.4))
    over(cover(bulb - s * 0.18 - 1.0), INK)
    over(cover(bulb - s * 0.18), GOLD)
    over(cover(np.hypot(x - (c - 1.4), y - (c - s * 1.4 - 1.4)) - 1.3), (255, 246, 220), 0.9)
    # Body: an ink edge, mint, a soft light on its top left.
    edge = s * 0.12
    over(cover(box_sd(x, y, c, c, s + edge, s * 0.85 + edge, s * 0.55)), INK)
    over(cover(box_sd(x, y, c, c, s, s * 0.85, s * 0.48)), MINT)
    over(cover(box_sd(x, y, c - s * 0.55, top + s * 0.22, s * 0.22, s * 0.07, s * 0.07)), (225, 255, 250), 0.8)
    # Face screen.
    over(cover(box_sd(x, y, c, c - s * 0.045, s * 0.72, s * 0.475, s * 0.3)), INK)
    for side in (-1.0, 1.0):
        ex, ey = c + side * s * 0.32, c - s * 0.05
        if blink:
            over(cover(box_sd(x, y, ex, ey, s * 0.13, max(0.75, s * 0.04), max(0.75, s * 0.04))), MINT)
        else:
            over(cover(box_sd(x, y, ex, ey, s * 0.1, s * 0.17, s * 0.1)), MINT)
    # Cheeks.
    for side in (-1.0, 1.0):
        over(cover(np.hypot(x - (c + side * s * 0.78), y - (c + s * 0.35)) - s * 0.12), PINK, 0.9)
    out = np.zeros((BIP, BIP, 4), np.uint8)
    out[..., :3] = np.round(np.clip(rgb, 0.0, 255.0)).astype(np.uint8)
    out[..., 3] = np.round(np.clip(alpha, 0.0, 1.0) * 255.0).astype(np.uint8)
    out[out[..., 3] == 0] = 0
    return out


def bip_clips():
    return [("bip", [bip(False)], {"fps": 1}), ("bip_blink", [bip(True)], {"fps": 1})]
