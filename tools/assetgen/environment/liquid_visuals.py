#!/usr/bin/env python3
"""2.128: the textures of the bodies of liquid that rise and lie in wait (game/gameplay/LiquidBody.h).

One sheet per liquid, all deterministic (fixed seeds, numpy only for the pixels, the bones of the
ossuary drawn four times larger with Pillow and averaged down), each with the same rows of 64 × 64
frames (12 frames that loop; the looks below tile wherever they are said to), each frame in a cell of
68 × 68: a gutter of 2 pixels around it repeats it (the texture filter never reads the next frame):

    body     its depth, a pattern that moves in place (tiles in x and y): the lava's convection,
             the plasma's pulse, the currents of the dark water, the acid's volutes, the embers
             breathing under the ash, the bones of the ossuary
    surface  its surface strip (tiles in x), the crest on row 16, the liquid under it fading out
             by row 60: the lava's dark crust that splits, the acid's foam, the water's sheen...
    crest    the bright line of the crest and its glints (white, drawn additive and tinted)
    glow     the light just under its surface, fading down (white, additive, tinted; tiles in x)
    fall     a curtain or a cascade of it (tiles in x and y, the game scrolls it)
    edge     its soft edge against a wall (the left edge, in columns 0..23; flipped for the right)
    bubble   a bubble rising (frames 0..4), then surfacing on row 40 and popping (5..11)
    mote     what flies over it, centred: an ember, a spark, a drop, a wisp of vapour, a soul
    seep     the warning before it rises, on a floor whose line is row 44 (tiles in x): the
             floor cracking and glowing, puddles bubbling up, the water seeping in...
    trace    what it leaves on the walls when it drains (tiles in x and y): wet streaks, cinders
    mist     a haze (tiles in x), thickest on its bottom row, gone at its top
    depth    one frame: a vertical ramp (white), the body darker deeper (tinted)

    sprites/objects/flood_<look>.png + animations/flood_<look>.json, <look>: lava, plasma, tide
    (the dark water of the abyss), acid, embers (the Phénix's nest), souls (the Liche's ossuary)

    python3 tools/assetgen/environment/liquid_visuals.py            # writes the twelve files
    python3 tools/assetgen/environment/liquid_visuals.py --check    # 0: the files are the generator's
    python3 tools/assetgen/environment/liquid_visuals.py --review out.png   # a contact sheet in French

`--check` renders everything twice (the same bytes) and compares the JSON bytes and the PNG pixels
with the files on disk (tests/test_liquid_body.cpp runs it)."""
import io
import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
from raid_visuals import ASSETS, bayer4, fbm, noise, rgba  # noqa: E402  (the noise of the raids' magma)
from png_close import same_pixels  # noqa: E402  (2.131: a check that holds on every processor)

F = 64          # a frame (its picture: the sheet's cells are F + 2 * GUT)
GUT = 2         # the gutter around each frame (LiquidBody.cpp: kGutter)
N = 12          # frames of a loop
CREST = 16      # the crest's row in the surface and crest strips (LiquidBody.cpp: kCrestRow)
POP_Y = 40      # the surface's row in the bubble frames (LiquidBody.cpp: kBubbleSurface)
FLOOR = 44      # the floor's row in the seep frames (LiquidBody.cpp: kSeepFloor)
LOOKS = ["lava", "plasma", "tide", "acid", "embers", "souls"]
ROWS = [("body", N, 8), ("surface", N, 10), ("crest", N, 10), ("glow", N, 8), ("fall", N, 12), ("edge", N, 10),
        ("bubble", N, 14), ("mote", N, 12), ("seep", N, 10), ("trace", N, 6), ("mist", N, 6), ("depth", 1, 1)]
TAU = 2 * math.pi
YY, XX = np.mgrid[0:F, 0:F].astype(np.float32)


# ------------------------------------------------------------------------------------- tools
def png_of(look):
    return f"sprites/objects/flood_{look}.png"


def json_of(look):
    return f"animations/flood_{look}.json"


def ramp_of(stops, t):
    """Colours along `stops` (RGB tuples) for t in [0, 1]."""
    s = np.array(stops, np.float32)
    t = np.clip(t, 0.0, 1.0) * (len(s) - 1)
    i = np.clip(np.floor(t).astype(int), 0, len(s) - 2)
    f = (t - i)[..., None]
    return s[i] * (1 - f) + s[i + 1] * f


def dith(t, steps):
    """Quantised in `steps` levels with an ordered dither (the game's pixel-art shading)."""
    h, w = t.shape
    b = np.tile(bayer4(), (h // 4 + 1, w // 4 + 1))[:h, :w]
    return np.clip(np.round(t * (steps - 1) + b * 0.85) / (steps - 1), 0, 1)


def noise2(cx, cy, seed):
    """Smooth value noise in [0, 1] tiling on the frame, its cells cx wide and cy tall."""
    r = np.random.default_rng(seed)
    gx, gy = F // cx, F // cy
    grid = r.random((gy, gx)).astype(np.float32)

    def axis(cell, g):
        v = np.arange(F, dtype=np.float32) / cell
        i0 = np.floor(v).astype(int)
        f = v - i0
        return i0 % g, (i0 + 1) % g, f * f * (3 - 2 * f)
    x0, x1, fx = axis(cx, gx)
    y0, y1, fy = axis(cy, gy)
    a = grid[y0][:, x0] * (1 - fx[None, :]) + grid[y0][:, x1] * fx[None, :]
    b = grid[y1][:, x0] * (1 - fx[None, :]) + grid[y1][:, x1] * fx[None, :]
    return a * (1 - fy[:, None]) + b * fy[:, None]


def sample(f, x, y):
    """`f` read at (x, y), bilinear, wrapping around (it tiles)."""
    h, w = f.shape
    x0 = np.floor(x).astype(int)
    y0 = np.floor(y).astype(int)
    fx, fy = x - x0, y - y0
    x0, y0 = x0 % w, y0 % h
    x1, y1 = (x0 + 1) % w, (y0 + 1) % h
    return (f[y0, x0] * (1 - fx) + f[y0, x1] * fx) * (1 - fy) + (f[y1, x0] * (1 - fx) + f[y1, x1] * fx) * fy


def swirl(f, k, amp, phase, turns=1):
    """`f` stirred in place: each point read along a small circle, its phase from `phase` (a loop)."""
    a = TAU * (turns * k / N + phase)
    return sample(f, XX + amp * np.cos(a), YY + amp * np.sin(a))


def worley(g, seed, k=0, wobble=0.0, turns=1, sx=1.0):
    """Cells tiling on the frame (g × g points, each circling by `wobble`): F1, F2, the nearest's id;
    `sx` < 1 stretches them along x."""
    r = np.random.default_rng(seed)
    cell = F / g
    jit = r.random((g, g, 2))
    ph = r.random((g, g))
    f1 = np.full((F, F), 1e9, np.float32)
    f2 = np.full((F, F), 1e9, np.float32)
    ids = np.zeros((F, F), np.int32)
    for j in range(g):
        for i in range(g):
            a = TAU * (turns * k / N + ph[j, i])
            px = (i + jit[j, i, 0]) * cell + wobble * math.cos(a)
            py = (j + jit[j, i, 1]) * cell + wobble * math.sin(a)
            dx = (XX - px + F / 2) % F - F / 2
            dy = (YY - py + F / 2) % F - F / 2
            d = np.sqrt(dx * dx * sx * sx + dy * dy)
            closer = d < f1
            f2 = np.where(closer, f1, np.minimum(f2, d))
            ids = np.where(closer, j * g + i, ids)
            f1 = np.where(closer, d, f1)
    return f1, f2, ids


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blob(cx, cy, r, soft=1.0):
    d = np.sqrt((XX + 0.5 - cx) ** 2 + (YY + 0.5 - cy) ** 2)
    return np.clip((r - d) / soft + 0.5, 0, 1)


def wrapped_blob(cx, cy, r, soft=1.0):
    """A disc that wraps around the frame's edges (for what tiles)."""
    dx = (XX + 0.5 - cx + F / 2) % F - F / 2
    dy = (YY + 0.5 - cy + F / 2) % F - F / 2
    return np.clip((r - np.sqrt(dx * dx + dy * dy)) / soft + 0.5, 0, 1)


def over(rgb, a, top_rgb, top_a):
    """`top` composited over (rgb, a), straight alpha."""
    top_a = np.clip(top_a, 0, 1)
    out_a = top_a + a * (1 - top_a)
    w = np.where(out_a > 1e-6, top_a / np.maximum(out_a, 1e-6), 0)[..., None]
    out = rgb * (1 - w) + np.asarray(top_rgb, np.float32) * w
    return out, out_a


def ripple_line(k, base=CREST, amps=(0.8, 0.5), seed=0):
    """The crest of a strip: small ripples running along it (whole periods: it tiles; a loop)."""
    xs = np.arange(F, dtype=np.float32)
    s = seed * 0.37
    return (base + amps[0] * np.sin(TAU * (2 * xs / F - k / N) + s) + amps[1] * np.sin(TAU * (3 * xs / F + 2 * k / N) + 1.0 + s))


def strip_alpha(d, solid=30.0, gone=44.0):
    """The surface strip's opacity: from the crest down, then fading into the body under it."""
    return np.where(d < 0, 0.0, np.where(d < solid, 1.0, np.clip(1 - (d - solid) / (gone - solid), 0, 1)))


def empty():
    return np.zeros((F, F, 4), np.uint8)


# ------------------------------------------------------------------------------------ palettes
PAL = {
    "lava": dict(body=[(52, 8, 4), (104, 18, 6), (160, 34, 8), (214, 70, 12), (246, 120, 24), (255, 170, 48), (255, 214, 104), (255, 244, 196)],
                 rim=(255, 240, 186), lip=(255, 186, 76), dark=(52, 28, 24), light=(255, 150, 60), mist=(150, 90, 70)),
    "plasma": dict(body=[(34, 4, 34), (78, 10, 62), (130, 24, 110), (196, 56, 170), (240, 110, 214), (255, 170, 236), (255, 228, 250)],
                   rim=(255, 236, 252), lip=(255, 150, 230), dark=(60, 8, 50), light=(255, 120, 220), mist=(220, 110, 200)),
    "tide": dict(body=[(3, 8, 22), (6, 16, 40), (12, 30, 64), (22, 52, 96), (40, 84, 132), (70, 130, 176), (150, 210, 240)],
                 rim=(220, 246, 255), lip=(96, 170, 220), dark=(4, 10, 28), light=(110, 210, 255), mist=(150, 190, 220)),
    "acid": dict(body=[(8, 36, 12), (18, 60, 22), (34, 100, 28), (74, 160, 40), (130, 210, 52), (190, 240, 90), (232, 255, 196)],
                 rim=(236, 255, 206), lip=(170, 240, 80), dark=(14, 44, 18), light=(150, 255, 70), mist=(170, 230, 120)),
    "embers": dict(body=[(24, 12, 10), (60, 18, 10), (120, 32, 10), (200, 70, 16), (255, 120, 32), (255, 186, 80), (255, 236, 170)],
                   rim=(176, 166, 156), lip=(120, 108, 100), dark=(46, 38, 36), light=(255, 120, 50), mist=(110, 100, 96)),
    "souls": dict(body=[(8, 10, 16), (16, 22, 32), (30, 40, 54), (60, 76, 90), (120, 140, 140), (196, 188, 166), (226, 220, 200)],
                  rim=(200, 255, 240), lip=(110, 200, 190), dark=(12, 16, 24), light=(150, 240, 220), mist=(150, 240, 220)),
}


def look_rgb(look, t):
    return ramp_of(PAL[look]["body"], t)


# --------------------------------------------------------------------------------------- body
def heat_lava(k):
    """Molten rock turning over: two layers stirred against each other, bright veins between."""
    base = fbm(F, [32, 16, 8], 9101)
    ph = fbm(F, [32, 16], 9111) * 2.0
    h = swirl(base, k, 4.0, ph)
    vein = 1.0 - np.abs(2 * swirl(fbm(F, [16, 8], 9121), k, 3.0, fbm(F, [32], 9131) * 2.0, turns=-1) - 1)
    veins = np.clip((vein - 0.76) / 0.22, 0, 1)
    pulse = 0.05 * np.sin(TAU * (k / N + ph * 0.5))
    return np.clip(0.22 + 0.46 * h + 0.42 * veins + pulse, 0, 1)


def heat_plasma(k):
    """Star plasma pulsing: cells swelling around bright cores, filaments flickering between."""
    f1, f2, _ = worley(4, 9201, k, wobble=3.0)
    cores = np.clip(1 - f1 / 12.0, 0, 1) ** 1.6
    fil = 1.0 - np.abs(2 * swirl(fbm(F, [16, 8], 9211), k, 3.5, fbm(F, [32], 9221) * 2.0) - 1)
    fil = np.clip((fil - 0.7) / 0.3, 0, 1)
    pulse = 0.5 + 0.5 * math.sin(TAU * k / N)
    base = swirl(fbm(F, [32, 16], 9231), k, 2.5, fbm(F, [32, 16], 9241) * 2.0, turns=-1)
    return np.clip(0.18 + 0.32 * base + (0.3 + 0.12 * pulse) * cores + 0.38 * fil, 0, 1)


def heat_tide(k):
    """Dark water: slow currents drifting in long streaks, a little silt in the gloom."""
    cur = swirl(noise2(32, 8, 9301), k, 3.0, noise2(32, 16, 9311) * 2.0) * 0.6 + swirl(noise2(16, 4, 9321), k, 2.0,
                                                                                    noise2(16, 16, 9331) * 2.0, turns=-1) * 0.4
    streak = np.clip((cur - 0.55) / 0.35, 0, 1)
    silt = np.zeros((F, F), np.float32)
    r = np.random.default_rng(9341)
    for _ in range(10):
        x, y, ph = r.random() * F, r.random() * F, r.random()
        tw = 0.5 + 0.5 * math.sin(TAU * (k / N + ph))
        silt = np.maximum(silt, wrapped_blob(x + 2 * math.sin(TAU * (k / N + ph)), y, 0.8) * tw)
    return np.clip(0.2 + 0.32 * cur + 0.22 * streak + 0.25 * silt, 0, 1)


def heat_acid(k):
    """Acid curling in volutes: stirred twice (a swirl of a swirl), its bands bright and dark."""
    warp = fbm(F, [32, 16], 9401)
    a = TAU * (k / N + warp * 1.5)
    x1 = XX + 5.0 * np.cos(a)
    y1 = YY + 5.0 * np.sin(a)
    base = fbm(F, [32, 16, 8], 9411)
    v = sample(base, x1 + 3.0 * np.cos(TAU * (-k / N) + sample(warp, x1, y1) * 6.0), y1 + 3.0 * np.sin(TAU * (-k / N) + sample(warp, x1, y1) * 6.0))
    bands = 0.5 + 0.5 * np.sin(v * 14.0)
    return np.clip(0.18 + 0.38 * v + 0.36 * bands ** 3, 0, 1)


def heat_embers(k):
    """A bed of embers under the ash: dark lumps of ash, the fire glowing in the seams between
    them, a few coals breathing one by one."""
    f1, f2, ids = worley(5, 9501, k, wobble=0.6)
    rng = np.random.default_rng(9511)
    ph = rng.random(25)[ids]
    hot = (rng.random(25) > 0.72)[ids]
    breath = 0.5 + 0.5 * np.sin(TAU * (k / N + ph))
    seam = np.clip(1 - (f2 - f1) / 1.6, 0, 1) ** 1.5
    coal = np.clip((f2 - f1) / 5.0, 0, 1) * hot
    grain = fbm(F, [16, 8, 4], 9521)
    t = 0.05 + seam * (0.3 + 0.35 * breath) + coal * (0.2 + 0.45 * breath) * (0.7 + 0.5 * grain) + 0.06 * grain
    return np.clip(t, 0, 1)


BONES = None


def bone_layer():
    """The ossuary's heap: bones and skulls (drawn ×4, averaged down; wrapping: it tiles)."""
    global BONES
    if BONES is not None:
        return BONES
    S = 4
    img = Image.new("L", (F * S, F * S), 0)
    eyes = Image.new("L", (F * S, F * S), 0)
    d, de = ImageDraw.Draw(img), ImageDraw.Draw(eyes)
    r = np.random.default_rng(9601)
    shapes = []
    for _ in range(14):
        shapes.append(("bone", r.random() * F, r.random() * F, r.uniform(-1.4, 1.4), r.uniform(7, 12), r.uniform(150, 255)))
    for _ in range(4):
        shapes.append(("skull", r.random() * F, r.random() * F, 0, r.uniform(4.0, 5.5), r.uniform(190, 255)))
    for kind, x, y, ang, size, shade in shapes:
        for ox in (-F, 0, F):
            for oy in (-F, 0, F):
                cx, cy = (x + ox) * S, (y + oy) * S
                if kind == "bone":
                    dx, dy = math.cos(ang) * size * S / 2, math.sin(ang) * size * S / 2
                    d.line([(cx - dx, cy - dy), (cx + dx, cy + dy)], fill=int(shade), width=int(2.2 * S))
                    for sx, sy in ((cx - dx, cy - dy), (cx + dx, cy + dy)):
                        for side in (-1, 1):
                            px, py = sx + side * math.sin(ang) * 1.3 * S, sy - side * math.cos(ang) * 1.3 * S
                            d.ellipse([px - 1.5 * S, py - 1.5 * S, px + 1.5 * S, py + 1.5 * S], fill=int(shade))
                else:
                    rr = size * S
                    d.ellipse([cx - rr, cy - rr, cx + rr, cy + rr * 0.9], fill=int(shade))
                    d.rectangle([cx - rr * 0.55, cy + rr * 0.5, cx + rr * 0.55, cy + rr * 1.25], fill=int(shade))
                    for side in (-1, 1):
                        ex = cx + side * rr * 0.4
                        de.ellipse([ex - rr * 0.28, cy - rr * 0.05, ex + rr * 0.28, cy + rr * 0.45], fill=255)
                    de.polygon([(cx, cy + rr * 0.45), (cx - rr * 0.14, cy + rr * 0.75), (cx + rr * 0.14, cy + rr * 0.75)], fill=255)
    a = np.asarray(img, np.float32).reshape(F, S, F, S).mean(axis=(1, 3)) / 255.0
    e = np.asarray(eyes, np.float32).reshape(F, S, F, S).mean(axis=(1, 3)) / 255.0
    BONES = (a, e)
    return BONES


def heat_souls(k):
    """The heap of bones and skulls, soul fire flickering in its gaps (a body that does not flow)."""
    bones, eyes = bone_layer()
    gaps = fbm(F, [16, 8], 9611)
    flick = 0.5 + 0.5 * np.sin(TAU * (k / N + fbm(F, [32], 9621) * 2.0))
    t = 0.12 + 0.18 * gaps * flick + bones * 0.72 - eyes * bones * 0.6
    return np.clip(t, 0, 1)


HEAT = {"lava": heat_lava, "plasma": heat_plasma, "tide": heat_tide, "acid": heat_acid, "embers": heat_embers, "souls": heat_souls}


def body(look, k):
    t = HEAT[look](k)
    rgb = look_rgb(look, dith(t, 12))
    if look == "embers":
        # Grey ash dusting the dark gaps between the coals.
        ash = np.clip(fbm(F, [8, 4], 9531) - 0.55, 0, 1) * (t < 0.25)
        rgb = rgb * (1 - ash[..., None] * 1.6) + np.array([110, 100, 96], np.float32) * ash[..., None] * 1.6
    if look == "souls":
        gaps = (bone_layer()[0] < 0.2) * np.clip(fbm(F, [16, 8], 9611) - 0.45, 0, 1) * (0.5 + 0.5 * np.sin(TAU * k / N + fbm(F, [32], 9631) * 6))
        rgb = rgb + np.array([60, 130, 120], np.float32) * gaps[..., None]
    return rgba(rgb, np.ones((F, F), np.float32))


# ------------------------------------------------------------------------------------ surface
def surface(look, k):
    """The strip under the crest: the liquid lighter there, its own skin (crust, foam, sheen...)."""
    p = PAL[look]
    c = ripple_line(k, seed=LOOKS.index(look))[None, :]
    d = YY - c
    heat = HEAT[look](k)
    if look == "souls":
        heat = np.roll(heat, 8, axis=0)
    elif look == "embers":
        heat = np.roll(heat, 8, axis=0) * 0.9  # the ash bed goes on under its crest, as dark
    else:
        # Calmer than its body (which is drawn in two layers under it): the light near its surface.
        calm = swirl(fbm(F, [32, 16], 9001 + LOOKS.index(look)), k, 2.0, fbm(F, [32], 9003) * 2.0)
        heat = 0.45 * heat + 0.55 * (0.3 + 0.4 * calm)
    t = np.clip(heat + (0.06 if look == "embers" else 0.22) * np.clip(1 - d / 22.0, 0, 1), 0, 1)
    rgb = look_rgb(look, dith(t, 12))
    a = strip_alpha(d)
    lipw = np.clip(1 - np.abs(d - 2.4) / 1.6, 0, 1)
    rimw = np.clip(1 - np.abs(d - 0.5) / 1.0, 0, 1)
    if look == "lava":
        # A dark skin of crust on its lip, in plates splitting open and closing again (their cracks
        # glowing), thicker here and there; a few plates drifting just under it.
        f1, f2, ids = worley(8, 9701, k, wobble=1.0, sx=0.5)
        rng = np.random.default_rng(9711)
        has = rng.random(64)[ids] < 0.82
        ph = rng.random(64)[ids]
        width = 0.5 + 1.5 * (0.5 + 0.5 * np.sin(TAU * (k / N + ph)))
        edge = f2 - f1
        thick = 2.5 + 5.5 * noise2(16, 64, 9741)[0:1, :] ** 1.5
        skin = (d > -1.2) & (d < thick)
        drifting = (rng.random(64)[ids] < 0.22) & (d > 7.0) & (d < 12.0)
        plate = (edge > width) & ((has & skin) | drifting)
        crack = np.clip(1 - np.abs(edge - width) / 0.9, 0, 1) * (skin | drifting)
        shade = dith(np.clip(fbm(F, [8, 4], 9721) * 0.6 + (edge - width) / 7.0 - np.clip(d, 0, None) / 14.0, 0, 1), 4)
        crust = np.array(p["dark"], np.float32) + shade[..., None] * np.array([80, 52, 38], np.float32)
        w = plate[..., None].astype(np.float32)
        rgb = rgb * (1 - w) + crust * w
        glow = (crack * (1 - plate))[..., None]
        rgb = rgb * (1 - glow * 0.85) + np.array([255, 210, 110], np.float32) * glow * 0.85
        a = np.maximum(a, plate * 1.0)
    elif look == "acid":
        # Froth along the crest: packed little bubbles, their rims pale, thinning out below.
        # Froth heaped on its crest: packed little bubbles (pale rims, paler hearts), in clumps.
        f1, f2, _ = worley(12, 9801, k, wobble=0.7)
        patch = fbm(F, [16, 8], 9811)
        reach = 3.0 + 9.0 * patch[0:1, :]
        clump = (d > -2.5 + 2.0 * (1 - patch[0:1, :])) & (d < reach)
        bub = (f1 < 2.3) & clump
        rim = (np.abs(f1 - 1.7) < 0.65) & bub
        heart = bub & ~rim
        rgb = np.where(heart[..., None], np.array([196, 244, 150], np.float32), rgb)
        rgb = np.where(rim[..., None], np.array([246, 255, 232], np.float32), rgb)
        a = np.where(bub, 1.0, a)
    elif look == "tide":
        # The sheen of the sky on its slopes; foam in patches on its crest.
        sheen = np.clip(1 - d / 12.0, 0, 1) * (d > 0) * (0.5 + 0.5 * np.sin(TAU * (XX / 32 - k / N)))
        rgb = rgb + np.array([30, 60, 80], np.float32) * sheen[..., None] * 0.6
        f1, f2, _ = worley(6, 9901, k, wobble=1.5)
        foam = np.clip(1 - f1 / 4.0, 0, 1) * np.clip(1 - d / 4.0, 0, 1) * (d > -0.5) * (fbm(F, [32, 16], 9911) > 0.5)
        rgb = rgb * (1 - foam[..., None]) + np.array([200, 230, 245], np.float32) * foam[..., None]
    elif look == "plasma":
        # Little arcs leaping off its crest, flickering from frame to frame.
        r = np.random.default_rng(9951 + k)
        for _ in range(3):
            x0 = r.random() * F
            hgt = r.uniform(3, 7)
            for s in range(8):
                f = s / 7.0
                x = x0 + (f - 0.5) * 6 + r.uniform(-1, 1)
                y = c[0, int(x) % F] - hgt * math.sin(math.pi * f)
                arc = wrapped_blob(x, y, 0.9)
                a = np.maximum(a, arc)
                rgb = rgb * (1 - arc[..., None]) + np.array([255, 230, 255], np.float32) * arc[..., None]
    elif look == "embers":
        # Grey ash lying on the embers, lumpy, the glow showing through its cracks.
        lump = fbm(F, [16, 8, 4], 9971)
        top = c + (lump[0:1, :] - 0.5) * 3.0
        dd = YY - top
        ash = (dd > -1.0) & (dd < 7.0 + lump * 6.0)
        crack = np.clip(1 - np.abs(fbm(F, [16, 8], 9981) - 0.5) / 0.05, 0, 1)
        breath = 0.5 + 0.5 * np.sin(TAU * (k / N + fbm(F, [32], 9991) * 2.0))
        grey = np.array(p["dark"], np.float32) + dith(lump, 5)[..., None] * np.array([110, 104, 98], np.float32)
        w = ash[..., None].astype(np.float32)
        rgb = rgb * (1 - w) + grey * w
        hot = (crack * ash * breath)[..., None]
        rgb = rgb * (1 - hot) + np.array([255, 130, 40], np.float32) * hot
        a = np.where(dd < -1.0, 0.0, a)
    elif look == "souls":
        # The top of the heap: the bones' own outline, soul mist clinging to it.
        bones, _ = bone_layer()
        top = c + (np.roll(bones, 8, axis=0)[0:1, :] - 0.5) * 2.0
        dd = YY - top
        a = strip_alpha(dd)
        mist = np.clip(1 - np.abs(dd + 2) / 5.0, 0, 1) * (0.5 + 0.5 * np.sin(TAU * (XX / 32 + k / N)))
        rgb = rgb * (1 - mist[..., None] * 0.5) + np.array(p["light"], np.float32) * mist[..., None] * 0.5
        a = np.maximum(a, mist * 0.6)
        d = dd
    if look not in ("embers", "souls"):
        rgb = rgb * (1 - lipw[..., None] * 0.6) + np.array(p["lip"], np.float32) * lipw[..., None] * 0.6
        rgb = rgb * (1 - rimw[..., None]) + np.array(p["rim"], np.float32) * rimw[..., None]
    a = np.clip(a, 0, 1) * (d > -1.6)
    return rgba(rgb, a)


def crest(look, k):
    """The bright line of the crest, its soft glow above, glints running along it (white)."""
    c = ripple_line(k, seed=LOOKS.index(look))[None, :]
    d = YY - c
    a = np.where(d < 0, 0.32 * np.clip(1 + d / 3.0, 0, 1), np.where(d < 1.2, 1.0, 0.45 * np.clip(1 - (d - 1.2) / 2.5, 0, 1)))
    r = np.random.default_rng(10001 + LOOKS.index(look))
    for _ in range(5):
        x, ph = r.random() * F, r.random()
        tw = max(0.0, math.sin(TAU * (k / N + ph))) ** 2
        y = float(c[0, int(x) % F])
        g = wrapped_blob(x, y + 0.5, 1.8, soft=2.0) * tw * 0.8
        a = np.maximum(a, g)
    if look in ("acid", "tide"):
        f1, f2, _ = worley(8, 10011, k, wobble=1.0)
        fleck = np.clip(1 - f1 / 1.6, 0, 1) * np.clip(1 - np.abs(d - 2.0) / 3.0, 0, 1) * (fbm(F, [16], 10021) > 0.45)
        a = np.maximum(a, fleck * 0.8)
    if look == "embers":
        a = a * 0.35
    rgb = np.full((F, F, 3), 255.0, np.float32)
    return rgba(rgb, np.clip(a, 0, 1))


def glow(look, k):
    """The light under the surface (white, additive): caustics, filaments, heat, fading down."""
    fade = np.clip(1 - YY / 60.0, 0, 1) ** 1.4
    if look == "tide":
        f1, f2, _ = worley(4, 10101, k, wobble=3.0)
        g1, g2, _ = worley(8, 10103, k, wobble=1.5, turns=-1)
        net = np.clip(1 - (f2 - f1) / 1.8, 0, 1) ** 2 * 0.55 + np.clip(1 - (g2 - g1) / 1.4, 0, 1) ** 2 * 0.35
        pat = net * (0.55 + 0.45 * swirl(fbm(F, [32, 16], 10105), k, 3.0, fbm(F, [32], 10107) * 2)) + 0.06
    elif look == "plasma":
        fil = 1.0 - np.abs(2 * swirl(fbm(F, [16, 8], 10111), k, 3.0, fbm(F, [32], 10121) * 2.0) - 1)
        pat = np.clip((fil - 0.6) / 0.4, 0, 1) * 0.8 + 0.2 * (0.5 + 0.5 * math.sin(TAU * k / N))
    elif look == "acid":
        f1, f2, _ = worley(4, 10131, k, wobble=3.0)
        pat = np.clip(1 - (f2 - f1) / 4.0, 0, 1) ** 2 * 0.6 + 0.25 * swirl(fbm(F, [32, 16], 10141), k, 3.0, fbm(F, [32], 10151) * 2)
    elif look == "souls":
        pat = swirl(fbm(F, [32, 16, 8], 10161), k, 4.0, fbm(F, [32], 10171) * 2.0) ** 2
    else:  # lava, embers: heat rising in plumes
        pat = 0.35 + 0.65 * swirl(fbm(F, [32, 16], 10181), k, 3.0, fbm(F, [32], 10191) * 2.0) ** 1.5
    a = np.clip(pat * fade, 0, 1) * 0.85
    return rgba(np.full((F, F, 3), 255.0, np.float32), a)


def fall(look, k):
    """A curtain or a cascade: streaks along its fall (the game scrolls it), shimmering."""
    streak = noise2(4, 32, 10201 + LOOKS.index(look)) * 0.6 + noise2(8, 16, 10211 + LOOKS.index(look)) * 0.4
    a = TAU * (k / N + noise2(16, 32, 10221) * 2.0)
    s = sample(streak, XX + 1.2 * np.cos(a), YY + 2.0 * np.sin(a))
    if look == "embers":
        # A wall of fire: tongues of flame licking up through it.
        tongue = np.clip((s - 0.35) / 0.5, 0, 1)
        t = 0.15 + 0.75 * tongue + 0.1 * np.sin(TAU * (k / N + XX / 32))
    elif look == "souls":
        # A wall of souls: pale mist, darker in its folds.
        t = 0.35 + 0.35 * s + 0.15 * swirl(fbm(F, [32, 16], 10231), k, 3.0, fbm(F, [32], 10241) * 2)
    else:
        bright = np.clip((s - 0.55) / 0.3, 0, 1)
        t = 0.25 + 0.4 * s + 0.35 * bright
    rgb = look_rgb(look, dith(np.clip(t, 0, 1), 10))
    alpha = np.ones((F, F), np.float32)
    # The curtains are veils one sees the arena through; only the lava of the cascades is solid.
    if look == "souls":
        rgb = rgb * 0.5 + np.array([120, 200, 190], np.float32) * 0.5
        alpha = np.clip(0.4 + 0.4 * s, 0, 1)
    if look == "plasma":
        alpha = np.clip(0.45 + 0.45 * s, 0, 1)
    if look in ("tide", "acid"):
        alpha = np.clip(0.5 + 0.4 * s, 0, 1)
    if look == "embers":
        alpha = np.clip(0.15 + 0.85 * tongue, 0, 1)
    return rgba(rgb, alpha)


def edge(look, k):
    """Its edge against a wall (columns 0..23): a soft fringe outside, a wavering bright rim, the
    liquid behind it (tiles in y)."""
    p = PAL[look]
    wav = 1.3 * np.sin(TAU * (2 * YY / F - k / N)) + 0.6 * np.sin(TAU * (3 * YY / F + 2 * k / N) + 1.0)
    rim = 6.0 + wav
    dx = XX - rim
    a = np.where(dx < 0, 0.55 * np.clip(1 + dx / 6.0, 0, 1) ** 2, np.where(dx < 14, 1.0, np.clip(1 - (dx - 14) / 4.0, 0, 1)))
    a = np.where(XX >= 24, 0.0, a)
    t = np.clip(0.55 - dx / 30.0, 0, 1)
    rgb = look_rgb(look, dith(t, 8))
    near = np.clip(1 - np.abs(dx - 0.8) / 1.4, 0, 1)
    rgb = rgb * (1 - near[..., None]) + np.array(p["rim"], np.float32) * near[..., None]
    if look in ("acid", "tide"):
        f1, f2, _ = worley(6, 10301, k, wobble=1.0)
        foam = np.clip(1 - f1 / 2.0, 0, 1) * np.clip(1 - np.abs(dx - 2) / 3.0, 0, 1)
        rgb = rgb * (1 - foam[..., None]) + np.array(p["rim"], np.float32) * foam[..., None]
    if look == "souls":
        a = a * (0.6 + 0.4 * swirl(fbm(F, [16, 8], 10311), k, 2.0, fbm(F, [32], 10321)))
    return rgba(rgb, np.clip(a, 0, 1))


def bubble(look, k):
    """A bubble rising (frames 0..4, centred), then surfacing on row POP_Y and popping (5..11)."""
    p = PAL[look]
    rgb = np.zeros((F, F, 3), np.float32)
    a = np.zeros((F, F), np.float32)
    fill = ramp_of(p["body"], np.array(0.7))
    if k <= 4:
        cx, cy, rr = 32 + 0.8 * math.sin(k * 1.6), 32 - k * 0.5, 2.2 + 0.25 * k
        shell = blob(cx, cy, rr)
        inner = blob(cx, cy, rr - 0.9)
        shine = blob(cx - rr * 0.35, cy - rr * 0.4, max(0.6, rr * 0.3))
        a = np.clip(shell - inner * 0.7 + shine, 0, 1) * 0.9
        rgb[...] = np.array(p["rim"], np.float32)
    elif k <= 8:
        s = k - 5
        rr = 3.0 + 1.6 * s
        cy = POP_Y + 1.0 - rr * 0.55
        dome = blob(32, cy, rr) * (YY < POP_Y + 1)
        rim = np.clip(dome - blob(32, cy, rr - 1.2), 0, 1)
        shine = blob(32 - rr * 0.35, cy - rr * 0.45, max(0.8, rr * 0.28))
        rgb[...] = fill
        rgb = rgb * (1 - rim[..., None]) + np.array(p["lip"], np.float32) * rim[..., None]
        rgb = rgb * (1 - shine[..., None]) + np.array(p["rim"], np.float32) * shine[..., None]
        a = np.clip(dome, 0, 1)
        if look in ("tide", "acid", "plasma", "souls"):
            a = np.clip(rim + shine + dome * 0.35, 0, 1)
    else:
        s = k - 9
        for i in range(7):
            ang = math.pi * (0.1 + 0.8 * i / 6)
            dist = 5 + 6 * s
            x = 32 + math.cos(ang) * dist
            y = POP_Y - math.sin(ang) * dist * 0.9 + 2.5 * s * s
            a = np.maximum(a, blob(x, y, max(0.6, 1.8 - 0.4 * s)))
        ring = np.clip(1 - np.abs(np.sqrt((XX + 0.5 - 32) ** 2 + ((YY + 0.5 - POP_Y) * 3.0) ** 2) - (6 + 5 * s)) / 1.2, 0, 1)
        a = np.maximum(a, ring * (0.8 - 0.25 * s))
        rgb[...] = np.array(p["lip"], np.float32)
    return rgba(rgb, np.clip(a, 0, 1))


def mote(look, k):
    """What flies over it, centred: an ember, a spark, a drop, vapour, ash, a soul (its own loop)."""
    p = PAL[look]
    rgb = np.zeros((F, F, 3), np.float32) + np.array(p["light"], np.float32)
    flick = [1.0, 0.8, 0.95, 0.65, 0.9, 0.75, 1.0, 0.7, 0.92, 0.6, 0.85, 0.78][k]
    if look in ("lava", "embers"):
        g = blob(32, 32, 7.0 * flick, soft=5.0) * 0.5
        core = blob(32, 32, 1.6 * flick + 0.6)
        rgb = rgb * (1 - core[..., None]) + np.array([255, 236, 190], np.float32) * core[..., None]
        a = np.maximum(g, core)
    elif look == "plasma":
        ang = TAU * k / N / 4
        arm = np.zeros((F, F), np.float32)
        for i in range(4):
            dx, dy = math.cos(ang + i * math.pi / 2), math.sin(ang + i * math.pi / 2)
            along = (XX + 0.5 - 32) * dx + (YY + 0.5 - 32) * dy
            across = np.abs(-(XX + 0.5 - 32) * dy + (YY + 0.5 - 32) * dx)
            arm = np.maximum(arm, np.clip(1 - across / 0.8, 0, 1) * np.clip(1 - np.abs(along) / (5.0 * flick), 0, 1) * (along > 0))
        core = blob(32, 32, 1.5)
        a = np.maximum(np.maximum(arm, core), blob(32, 32, 5.0, soft=4.0) * 0.4)
        rgb = rgb * (1 - core[..., None]) + np.array([255, 240, 255], np.float32) * core[..., None]
    elif look == "tide":
        # A drop of spray, stretched by its fall, a glint on it.
        drop = np.clip(1 - np.sqrt(((XX + 0.5 - 32) / 1.5) ** 2 + ((YY + 0.5 - 32) / (2.4 + 0.4 * flick)) ** 2), 0, 1)
        drop = np.clip(drop * 3, 0, 1)
        shine = blob(31.4, 30.8, 0.7)
        rgb[...] = np.array([150, 210, 240], np.float32)
        rgb = rgb * (1 - shine[..., None]) + 255 * shine[..., None]
        a = np.maximum(drop * 0.85, shine)
    elif look == "acid":
        # A wisp of vapour curling up and thinning.
        a = np.zeros((F, F), np.float32)
        for i in range(6):
            f = i / 5.0
            x = 32 + 3.0 * math.sin(TAU * (k / N) + f * 4.0)
            y = 40 - f * 16
            a = np.maximum(a, blob(x, y, 3.2 - 1.6 * f, soft=2.5) * (0.7 - 0.4 * f))
        rgb[...] = np.array(p["mist"], np.float32)
    else:  # souls: a pale wisp with a face (two dark eyes, an open mouth)
        wisp = np.zeros((F, F), np.float32)
        for i in range(5):
            f = i / 4.0
            x = 32 + 2.0 * math.sin(TAU * (k / N) + f * 3.0)
            wisp = np.maximum(wisp, blob(x, 30 + f * 9, 4.2 - 2.6 * f, soft=2.0) * (1 - 0.6 * f))
        face = blob(32, 30, 4.2)
        holes = blob(30.3, 29.0, 0.9) + blob(33.7, 29.0, 0.9) + np.clip(1 - np.sqrt(((XX + 0.5 - 32) / 0.9) ** 2 + ((YY + 0.5 - 32.2) / (1.3 * flick)) ** 2), 0, 1) * 2
        holes = np.clip(holes, 0, 1) * face
        rgb[...] = np.array([210, 255, 245], np.float32)
        rgb = rgb * (1 - holes[..., None]) + np.array([10, 16, 24], np.float32) * holes[..., None]
        a = np.clip(np.maximum(wisp, face) * (0.85 + 0.15 * flick), 0, 1)
    return rgba(rgb, np.clip(a, 0, 1))


def seep(look, k):
    """The warning before it rises, on a floor (row FLOOR, tiles in x): what it breaks through."""
    p = PAL[look]
    pulse = 0.6 + 0.4 * math.sin(TAU * k / N)
    rgb = np.zeros((F, F, 3), np.float32) + np.array(p["light"], np.float32)
    a = np.zeros((F, F), np.float32)
    if look in ("lava", "embers", "plasma", "souls"):
        # Cracks in the floor (they tile), their glow rising out of them.
        S = 4
        img = Image.new("L", (F * S, F * S), 0)
        d = ImageDraw.Draw(img)
        r = np.random.default_rng(10401 + LOOKS.index(look))
        x, y = 0.0, (FLOOR + 2) * S
        pts = [(x, y)]
        while x < F * S:
            x += r.uniform(8, 18) * S / 4 * 2
            y = min((FLOOR + 6) * S, max((FLOOR - 1) * S, y + r.uniform(-3, 3) * S))
            pts.append((min(x, F * S), y))
        pts[-1] = (F * S, pts[0][1])
        d.line(pts, fill=255, width=int(1.6 * S))
        for i in range(1, len(pts) - 1, 2):
            px, py = pts[i]
            d.line([(px, py), (px + r.uniform(-6, 6) * S, py + r.uniform(2, 6) * S)], fill=200, width=int(1.0 * S))
        crack = np.asarray(img, np.float32).reshape(F, S, F, S).mean(axis=(1, 3)) / 255.0
        halo = np.zeros_like(crack)
        for dy in range(1, 10):
            halo = np.maximum(halo, np.roll(crack, -dy, axis=0) * (1 - dy / 10.0) * 0.5)
        if look == "plasma":
            flick = (noise2(4, 4, 10411 + k) > 0.45).astype(np.float32)
            crack = crack * (0.5 + 0.5 * flick)
        rise = np.clip(swirl(noise2(8, 16, 10421), k, 2.0, noise2(16, 16, 10431) * 2) - 0.5, 0, 1) * 1.4 * np.clip(1 - np.abs(YY - (FLOOR - 10)) / 12, 0, 1)
        a = np.clip(crack * pulse + halo * pulse + rise * 0.5, 0, 1)
        hot = np.clip(crack * pulse, 0, 1)[..., None]
        rgb = rgb * (1 - hot) + np.array(p["rim"] if look != "embers" else (255, 220, 150), np.float32) * hot
    else:
        # Puddles welling up out of the floor, ripples running across them, a few bubbles.
        r = np.random.default_rng(10441 + LOOKS.index(look))
        for _ in range(3):
            x = r.random() * F
            w = r.uniform(9, 15)
            pud = np.clip(1 - np.sqrt(((XX + 0.5 - x + F / 2) % F - F / 2) ** 2 / (w * w) + ((YY + 0.5 - FLOOR) / 2.2) ** 2), 0, 1)
            a = np.maximum(a, np.clip(pud * 3, 0, 1) * 0.75)
            for j in range(2):
                ph = (k / N + j * 0.5 + x / F) % 1.0
                rr = ph * w
                ring = np.clip(1 - np.abs(np.sqrt((((XX + 0.5 - x + F / 2) % F - F / 2) / 1.0) ** 2 + ((YY + 0.5 - FLOOR) * 4.0) ** 2) - rr) / 0.9, 0, 1)
                a = np.maximum(a, ring * (1 - ph) * 0.9)
        b = (k * 5) % N
        x = r.random() * F
        a = np.maximum(a, wrapped_blob(x, FLOOR - 1 - b * 0.3, 1.2 + 0.1 * b) * (1 - b / N))
        rgb = rgb * 0.5 + np.array(p["rim"], np.float32) * 0.5
        a = a * (0.75 + 0.25 * pulse)
    return rgba(rgb, np.clip(a, 0, 1))


def trace(look, k):
    """What it leaves on the walls as it drains (tiles in x and y): streaks running down, spots."""
    p = PAL[look]
    r = np.random.default_rng(10501 + LOOKS.index(look))
    a = np.zeros((F, F), np.float32)
    hot = np.zeros((F, F), np.float32)
    for _ in range(7):
        x = r.random() * F
        y0 = r.random() * F
        ln = r.uniform(10, 30)
        w = r.uniform(0.7, 1.4)
        dx = (XX + 0.5 - x + F / 2) % F - F / 2
        dy = (YY + 0.5 - y0 + F / 2) % F - F / 2
        streak = np.clip(1 - np.abs(dx) / w, 0, 1) * (dy > 0) * np.clip(1 - dy / ln, 0, 1)
        drip = (k / N + r.random()) % 1.0
        head = np.clip(1 - np.sqrt(dx * dx + (dy - drip * ln) ** 2) / (w + 0.8), 0, 1)
        a = np.maximum(a, np.maximum(streak * 0.55, head * 0.9))
        hot = np.maximum(hot, head)
    film = np.clip(fbm(F, [16, 8], 10511 + LOOKS.index(look)) - 0.45, 0, 1) * 0.6
    a = np.maximum(a, film)
    if look in ("lava", "embers"):
        # Cinders: dark crusted spatter, their hearts still glowing, dimming in a loop.
        f1, f2, ids = worley(4, 10521, 0)
        rng = np.random.default_rng(10531)
        spot = np.clip(1 - f1 / rng.uniform(2.0, 4.0, 16)[ids], 0, 1) * (rng.random(16)[ids] < 0.6)
        ph = rng.random(16)[ids]
        ember = np.clip(1 - f1 / 1.2, 0, 1) * (0.4 + 0.6 * (0.5 + 0.5 * np.sin(TAU * (k / N + ph))))
        rgb = np.zeros((F, F, 3), np.float32) + np.array(p["dark"], np.float32)
        rgb = rgb * (1 - (ember * spot)[..., None]) + np.array([255, 120, 40], np.float32) * (ember * spot)[..., None]
        a = np.maximum(a * 0.6, spot * 0.95)
    else:
        rgb = np.zeros((F, F, 3), np.float32) + ramp_of(p["body"], np.array(0.55))
        rgb = rgb * (1 - hot[..., None] * 0.6) + np.array(p["rim"], np.float32) * hot[..., None] * 0.6
    return rgba(rgb, np.clip(a, 0, 1))


def mist(look, k):
    """A haze (tiles in x): thick on its bottom row, gone at its top, drifting and curling."""
    p = PAL[look]
    n = swirl(fbm(F, [32, 16, 8], 10601 + LOOKS.index(look)), k, 4.0, fbm(F, [32], 10611) * 2.0)
    up = (YY / (F - 1)) ** 1.3
    a = np.clip((n - 0.25) * 1.3, 0, 1) * up * 0.85
    rgb = np.zeros((F, F, 3), np.float32) + np.array(p["mist"], np.float32)
    rgb = rgb * (0.8 + 0.4 * n[..., None])
    return rgba(rgb, np.clip(a, 0, 1))


def depth(look, k):
    t = (YY + 0.5) / F
    return rgba(np.full((F, F, 3), 255.0, np.float32), np.clip(t, 0, 1))


MAKERS = {"body": body, "surface": surface, "crest": crest, "glow": glow, "fall": fall, "edge": edge, "bubble": bubble,
          "mote": mote, "seep": seep, "trace": trace, "mist": mist, "depth": depth}


# How each row repeats (its gutter copies the opposite side there, or its own edge).
WRAPS = {"body": (True, True), "surface": (True, False), "crest": (True, False), "glow": (True, False), "fall": (True, True),
         "edge": (False, True), "bubble": (False, False), "mote": (False, False), "seep": (True, False), "trace": (True, True),
         "mist": (True, False), "depth": (False, False)}


def gutter(img, name):
    """A frame with its gutter: GUT pixels around it, wrapping where it tiles (the texture filter,
    reading a little past a frame, finds the next tile there, never the next frame of the sheet)."""
    wx, wy = WRAPS[name]
    out = np.pad(img, ((GUT, GUT), (0, 0), (0, 0)), mode="wrap" if wy else "edge")
    return np.pad(out, ((0, 0), (GUT, GUT), (0, 0)), mode="wrap" if wx else "edge")


def build(look):
    C = F + 2 * GUT
    sheet = np.zeros((C * len(ROWS), C * N, 4), np.uint8)
    clips = {}
    for row, (name, count, fps) in enumerate(ROWS):
        for k in range(count):
            sheet[row * C:(row + 1) * C, k * C:(k + 1) * C] = gutter(MAKERS[name](look, k), name)
        clips[name] = {"row": row, "count": count, "fps": fps, "loop": True}
    man = {"texture": png_of(look), "frameWidth": C, "frameHeight": C, "pivot": [0, 0], "gutter": GUT, "clips": clips}
    return sheet, man


# ------------------------------------------------------------------------------------- output
def encode(sheet, man):
    buf = io.BytesIO()
    Image.fromarray(sheet, "RGBA").save(buf, format="PNG", optimize=True)
    js = (json.dumps(man, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
    return buf.getvalue(), js


def outputs():
    return [(png_of(look), json_of(look)) + build(look) for look in LOOKS]


def generate():
    written = []
    for png, js, sheet, man in outputs():
        p, j = encode(sheet, man)
        for rel, data in ((png, p), (js, j)):
            path = os.path.join(ASSETS, rel)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "wb") as f:
                f.write(data)
            written.append(rel)
    return written


def check():
    errs = []
    global BONES
    first = outputs()
    BONES = None
    second = outputs()
    for (png, js, sheet, man), (_, _, sheet2, man2) in zip(first, second):
        a, b = encode(sheet, man), encode(sheet2, man2)
        if a != b:
            errs.append(f"{png}: two renders differ (not deterministic)")
        jp, pp = os.path.join(ASSETS, js), os.path.join(ASSETS, png)
        if not (os.path.exists(jp) and os.path.exists(pp)):
            errs.append(f"{png} / {js} missing (python3 tools/assetgen/environment/liquid_visuals.py)")
            continue
        with open(jp, "rb") as f:
            if f.read() != a[1]:
                errs.append(f"{js}: not the generator's output (regenerate)")
        # 2.131: up to the last bit of a few pixels (numpy's vector code changes with the processor).
        if not same_pixels(pp, sheet):
            errs.append(f"{png}: not the generator's output (regenerate)")
    return errs


# ------------------------------------------------------------------------------------- review
NAMES_FR = {"lava": "Lave", "plasma": "Plasma d'étoile", "tide": "Eau sombre des abysses", "acid": "Acide", "embers": "Braises sous la cendre",
            "souls": "Ossuaire et âmes"}
ROWS_FR = {"body": "Corps", "surface": "Surface", "crest": "Crête", "glow": "Lueur", "fall": "Rideau", "edge": "Bord", "bubble": "Bulle",
           "mote": "Particule", "seep": "Alerte", "trace": "Traces", "mist": "Brume", "depth": "Profondeur"}


def review(path):
    """A contact sheet, labelled in French: for each liquid, four frames of each row (×2) on a dark
    checker, and a pool composed of them."""
    font = ImageFont.truetype(os.path.join(ASSETS, "fonts", "ChakraPetch-SemiBold.ttf"), 18)
    small = ImageFont.truetype(os.path.join(ASSETS, "fonts", "ChakraPetch-SemiBold.ttf"), 13)
    cell = F * 2
    cols = 1 + len(ROWS)
    W = 20 + cols * (cell + 8)
    out = Image.new("RGBA", (W, 60 + len(LOOKS) * (cell * 2 + 70)), (14, 10, 22, 255))
    d = ImageDraw.Draw(out)
    y = 16
    for png, js, sheet, man in outputs():
        look = png.split("flood_")[1][:-4]
        d.text((20, y), NAMES_FR[look], font=font, fill=(255, 210, 122, 255))
        y += 28
        for i, (name, count, fps) in enumerate(ROWS):
            x = 20 + i * (cell + 8)
            label = ROWS_FR[name]
            while d.textlength(label, font=small) > cell and len(label) > 3:
                label = label[:-2] + "…"
            d.text((x, y), label, font=small, fill=(238, 240, 255, 255))
            for j, k in enumerate((0, count // 2) if count > 1 else (0,)):
                bg = Image.new("RGBA", (F, F), (40, 36, 52, 255))
                r = i
                C = F + 2 * GUT
                bg.alpha_composite(Image.fromarray(sheet[r * C + GUT:r * C + GUT + F, k * C + GUT:k * C + GUT + F], "RGBA"))
                out.paste(bg.resize((cell, cell), Image.NEAREST), (x, y + 18 + j * (cell + 4)))
        y += cell * 2 + 30
    out = out.crop((0, 0, W, y))
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    out.convert("RGB").save(path)
    return path


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        problems = check()
        for p in problems:
            print(p)
        sys.exit(1 if problems else 0)
    elif len(sys.argv) > 2 and sys.argv[1] == "--review":
        print(review(sys.argv[2]))
    else:
        for rel in generate():
            print("wrote assets/" + rel)
