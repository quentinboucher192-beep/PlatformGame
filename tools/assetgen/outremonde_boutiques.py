"""The images of the two other shops of the Seuil (L'Outremonde, docs/OUTREMONDE.md « Vies et objets »), drawn here,
animated, deterministic (no randomness):

* assets/sprites/objects/outremonde_cartographe.png + assets/animations/outremonde_cartographe.json: the Cartographe —
  an owl with round glasses — at a stall of maps, 8 frames of 96 x 72 a row (waiting, greeting).
* assets/sprites/objects/outremonde_ardoise.png + assets/animations/outremonde_ardoise.json: the keeper of the Forge
  d'Ardoise — a golem of slate — at an anvil, beside the forge, same frames.

Same canvas and same helpers as the Brocante's stall (outremonde_base.py).

    python3 tools/assetgen/outremonde_boutiques.py
        --scale 4 --out DIR   ONLY the sheets, 4 times finer (or 2), under DIR (same tree as assets/)
"""
import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import outremonde_base as ob  # noqa: E402  (the canvas, the colours)
import outremonde_objets as oo  # noqa: E402  (the sheets, the animation files)

FRAMES = oo.FRAMES
SW, SH = ob.SW, ob.SH
TAU = 2 * math.pi
Toile, mix = ob.Toile, ob.mix
WOOD, WOOD_D, WOOD_L = ob.WOOD, ob.WOOD_D, ob.WOOD_L
GOLD, GOLD_D, GOLD_L, INK = ob.GOLD, ob.GOLD_D, ob.GOLD_L, ob.INK
PARCH, PARCH_D = (240, 226, 190), (196, 170, 120)
SLATE, SLATE_D, SLATE_L = (88, 98, 128), (52, 58, 84), (140, 152, 186)
EMBER, EMBER_L = (255, 138, 60), (255, 224, 138)


def cartographe_frame(t, wave):
    """The Cartographe: an owl with glasses behind a table of maps, a great map pinned behind. `wave` 0..1: a wing raised
    in greeting, holding a rolled map."""
    c = Toile(SW, SH)
    bob = math.sin(TAU * t)
    blue, blue_d = (74, 110, 190), (44, 66, 128)
    yb = 71
    # The posts, the awning (a blue cloth with a gold hem).
    for px in (8, 85):
        c.rect(px, 12, px + 3, yb, WOOD_D)
    c.poly([(3, 15), (93, 15), (89, 4), (7, 4)], blue)
    c.rect(3, 14, 93, 16.2, GOLD)
    for i in range(9):
        x0 = 3 + i * 10
        c.poly([(x0, 16), (x0 + 10, 16), (x0 + 5, 20.5 + 0.6 * math.sin(TAU * (t + i / 9.0)))], blue_d if i % 2 else blue)
    # The great map pinned behind: a parchment, a dotted road, a cross that blinks.
    c.rect(52, 22, 82, 46, PARCH_D, r=1.0)
    c.rect(53, 23, 81, 45, PARCH, r=0.8)
    road = [(56, 41), (60, 36), (65, 38), (69, 31), (75, 29)]
    for (x0, y0), (x1, y1) in zip(road, road[1:]):
        c.line([(x0, y0), ((x0 + x1) / 2, (y0 + y1) / 2)], (150, 96, 60), 0.7)
    on = 0.5 + 0.5 * math.sin(TAU * 2 * t)
    c.line([(75.5, 25.5), (79.5, 29.5)], mix((176, 60, 60), (255, 120, 100), on), 0.9)
    c.line([(79.5, 25.5), (75.5, 29.5)], mix((176, 60, 60), (255, 120, 100), on), 0.9)
    c.poly([(57, 27), (60, 24.5), (63, 27), (60, 26)], (120, 150, 110))   # a hill
    c.ell(54.2, 23.4, 56, 25.2, (176, 60, 60))                            # its pins
    c.ell(78, 43, 79.8, 44.8, (176, 60, 60))
    # The owl: the body, the tufts, the face, the round glasses, the beak; one wing holds a rolled map when it greets.
    feather, feather_d, belly = (150, 116, 84), (104, 76, 54), (232, 214, 180)
    ox, oy = 36, 36 + 0.7 * bob
    c.ell(ox - 11, oy - 2, ox + 11, oy + 22, feather)
    c.ell(ox - 7, oy + 5, ox + 7, oy + 21, belly)
    for k in range(3):
        c.line([(ox - 4 + k * 4 - 1.5, oy + 10 + k % 2 * 3), (ox - 4 + k * 4, oy + 11.5 + k % 2 * 3), (ox - 4 + k * 4 + 1.5, oy + 10 + k % 2 * 3)], feather_d, 0.6)
    c.ell(ox - 10, oy - 11, ox + 10, oy + 7, feather)
    c.poly([(ox - 9.5, oy - 6), (ox - 8, oy - 15), (ox - 3.5, oy - 9.5)], feather_d)
    c.poly([(ox + 9.5, oy - 6), (ox + 8, oy - 15), (ox + 3.5, oy - 9.5)], feather_d)
    blink = 0.12 if abs(t - 0.62) < 0.07 else 1.0
    for ex in (-4.4, 4.4):
        c.ell(ox + ex - 4, oy - 6.2, ox + ex + 4, oy + 1.8, belly)
        c.ell(ox + ex - 1.9, oy - 2.2 - 1.9 * blink, ox + ex + 1.9, oy - 2.2 + 1.9 * blink, INK)
        c.ell(ox + ex - 4.2, oy - 6.4, ox + ex + 4.2, oy + 2, None, outline=GOLD, width=0.7)
    c.line([(ox - 0.6, oy - 2.2), (ox + 0.6, oy - 2.2)], GOLD, 0.7)
    c.poly([(ox - 1.6, oy + 0.6), (ox + 1.6, oy + 0.6), (ox, oy + 4)], GOLD_D)
    c.ell(ox - 14, oy + 3, ox - 7, oy + 18, feather_d)                    # the wing at rest
    lift = 9.0 * wave + (1.0 * math.sin(TAU * 2 * t) if wave > 0.05 else 0.0)
    wx, wy = ox + 11, oy + 9 - lift
    c.poly([(ox + 7, oy + 4), (ox + 12, oy + 16 - lift * 0.4), (wx + 3, wy), (wx - 1, wy - 3)], feather_d)
    if wave > 0.05:  # the rolled map in its wing
        c.line([(wx - 1, wy - 1), (wx + 6, wy - 8)], PARCH, 2.4)
        c.line([(wx + 1.2, wy - 3.2), (wx + 2.8, wy - 4.8)], (176, 60, 60), 2.6)
    # The table, over the keeper: rolled maps, an open one, a compass whose needle swings, an inkwell and its quill.
    c.rect(12, 54, 84, 58, WOOD_L, r=1.0)
    c.rect(14, 58, 82, yb, WOOD)
    for px in range(22, 82, 8):
        c.line([(px, 58), (px, yb)], WOOD_D, 0.5)
    c.rect(14, yb - 2, 82, yb, WOOD_D)
    for k, x0 in enumerate((16, 19.4, 17.6)):
        y0 = 51.4 - (2.8 if k == 2 else 0)
        c.rect(x0, y0, x0 + 9, y0 + 2.8, PARCH if k != 1 else PARCH_D, r=1.3)
        c.rect(x0 + 3.6, y0, x0 + 5, y0 + 2.8, (176, 60, 60))
    c.poly([(46, 54), (64, 54), (62, 49.5), (48, 49.5)], PARCH)
    c.line([(50, 52.6), (54, 51), (58, 52.4), (60.5, 50.6)], (150, 96, 60), 0.5)
    cx, cy = 71.5, 49.5
    c.ell(cx - 4.4, cy - 4.4, cx + 4.4, cy + 4.4, GOLD_D)
    c.ell(cx - 3.4, cy - 3.4, cx + 3.4, cy + 3.4, (236, 242, 250))
    ang = -math.pi / 2 + 0.5 * math.sin(TAU * t) + 0.2 * math.sin(TAU * 3 * t)
    c.line([(cx, cy), (cx + 2.8 * math.cos(ang), cy + 2.8 * math.sin(ang))], (200, 60, 60), 0.8)
    c.line([(cx, cy), (cx - 2.8 * math.cos(ang), cy - 2.8 * math.sin(ang))], blue_d, 0.8)
    c.rect(78.4, 50, 82.6, 54, INK, r=0.8)
    c.line([(80.5, 50.5), (84.5 + 0.5 * bob, 41)], (236, 242, 250), 0.9)
    # The sign: a hanging board with a compass rose, swinging.
    swx = 19 + math.sin(TAU * t) * 0.8
    c.line([(15, 16), (swx - 5, 23)], GOLD_D, 0.5)
    c.line([(23, 16), (swx + 5, 23)], GOLD_D, 0.5)
    c.rect(swx - 6.5, 23, swx + 6.5, 35, PARCH, r=1.2)
    c.poly([(swx, 24.5), (swx + 1.4, 29), (swx, 33.5), (swx - 1.4, 29)], blue_d)
    c.poly([(swx - 4.5, 29), (swx, 27.6), (swx + 4.5, 29), (swx, 30.4)], (176, 60, 60))
    c.rim()
    c.glow(71.5, 49.5, 8, 8, GOLD_L, 50 + 40 * on)
    return c


def forge_frame(t, wave):
    """The keeper of the Forge d'Ardoise: a golem of slate at its anvil, the forge glowing behind. `wave` 0..1: the
    hammer raised in greeting (it falls on the anvil while it waits: sparks)."""
    c = Toile(SW, SH)
    bob = math.sin(TAU * t)
    yb = 71
    fl = 0.5 + 0.5 * math.sin(TAU * (2 * t + 0.3))
    # The roof: slabs of slate on two posts of iron.
    for px in (8, 85):
        c.rect(px, 12, px + 3, yb, SLATE_D)
    c.poly([(2, 16), (94, 16), (88, 4), (8, 4)], SLATE)
    for i in range(8):
        x0 = 8 + i * 10.2
        c.line([(x0, 4), (x0 - 3.4, 16)], SLATE_D, 0.6)
    c.rect(2, 15, 94, 17.4, SLATE_D)
    # The forge behind: a hearth of stone, its mouth, the fire, the chimney.
    c.rect(56, 28, 84, 56, SLATE_D, r=2.0)
    c.rect(64, 17, 72, 30, SLATE_D)
    c.ell(60, 36, 80, 58, INK)
    for k in range(4):
        fx = 63.5 + k * 4.4
        h = 7 + 4 * math.sin(TAU * (2 * t + k * 0.27)) + (2 if k in (1, 2) else 0)
        c.poly([(fx - 2.6, 55), (fx + 2.6, 55), (fx + 0.6 * math.sin(TAU * (t + k * 0.2)), 55 - h)], mix(EMBER, EMBER_L, 0.5 + 0.5 * math.sin(TAU * (t * 3 + k * 0.4))))
    for k in range(3):   # smoke
        p = (t + k / 3.0) % 1.0
        c.ell(66 + 2 * math.sin(TAU * p) - 1.6, 16 - 9 * p - 1.6, 66 + 2 * math.sin(TAU * p) + 2 + p * 2, 16 - 9 * p + 2 + p * 2, (140, 146, 170), a=int(150 * (1 - p)))
    # The golem: stacked slabs, a head with two ember eyes, a moss on the shoulder.
    gx, gy = 34, 30 + 0.5 * bob
    c.rect(gx - 11, gy + 4, gx + 11, gy + 24, SLATE, r=2.5)
    c.rect(gx + 5, gy + 4, gx + 11, gy + 24, SLATE_D, r=2.5)
    c.line([(gx - 10, gy + 11), (gx + 10, gy + 12)], SLATE_D, 0.6)
    c.line([(gx - 10, gy + 18), (gx + 10, gy + 17)], SLATE_D, 0.6)
    c.rect(gx - 8, gy - 8, gx + 8, gy + 5, SLATE_L, r=2.0)
    c.rect(gx + 3, gy - 8, gx + 8, gy + 5, SLATE, r=2.0)
    blink = 0.2 if abs(t - 0.55) < 0.06 else 1.0
    for ex in (-3.6, 2.6):
        c.rect(gx + ex - 1.5, gy - 2.6 - 1.3 * blink, gx + ex + 1.5, gy - 2.6 + 1.3 * blink, mix(EMBER, EMBER_L, fl), r=0.4)
    c.line([(gx - 3.4, gy + 2), (gx + 2.6, gy + 2 - 0.9 * wave)], SLATE_D, 0.8)
    c.ell(gx - 12, gy + 2, gx - 6, gy + 6, (111, 190, 120))
    c.rect(gx - 15, gy + 6, gx - 10, gy + 20, SLATE, r=2.0)   # the arm at rest
    # The arm with the hammer: it strikes the anvil while it waits, and stays up to greet.
    strike = max(0.0, math.sin(TAU * t)) ** 3 if wave < 0.05 else 0.0
    ang = math.radians(-70 - 22 * wave + 78 * strike - (6 * math.sin(TAU * 2 * t) if wave > 0.05 else 0))
    sx, sy = gx + 10, gy + 8
    ex, ey = sx + 12 * math.cos(ang), sy + 12 * math.sin(ang)
    c.line([(sx, sy), (ex, ey)], SLATE, 4.2)
    hx, hy = ex + 5 * math.cos(ang), ey + 5 * math.sin(ang)
    c.line([(ex, ey), (hx, hy)], WOOD, 1.4)
    nx, ny = -math.sin(ang), math.cos(ang)
    c.poly([(hx - 3.2 * nx - 1.6 * math.cos(ang), hy - 3.2 * ny - 1.6 * math.sin(ang)), (hx + 3.2 * nx - 1.6 * math.cos(ang), hy + 3.2 * ny - 1.6 * math.sin(ang)),
            (hx + 3.2 * nx + 1.8 * math.cos(ang), hy + 3.2 * ny + 1.8 * math.sin(ang)), (hx - 3.2 * nx + 1.8 * math.cos(ang), hy - 3.2 * ny + 1.8 * math.sin(ang))], (184, 195, 214))
    # The anvil on its block, over the keeper, a blade glowing on it; what is sold on the counter: a balise, a charm.
    c.rect(12, 56, 84, 59, SLATE_L, r=1.0)
    c.rect(14, 59, 82, yb, SLATE)
    for px in range(24, 82, 10):
        c.line([(px, 59), (px + 1.5, yb)], SLATE_D, 0.5)
    c.rect(14, yb - 2, 82, yb, SLATE_D)
    c.rect(43, 50, 55, 56, WOOD_D, r=0.8)
    c.poly([(39, 45), (59, 45), (57, 48), (52, 48), (52, 50), (46, 50), (46, 48), (42, 48)], (74, 84, 104))
    c.poly([(59, 45), (64, 46.2), (59, 47.4)], (74, 84, 104))
    c.rect(39, 44, 59, 45.6, (184, 195, 214))
    c.rect(44, 42.6, 57, 44, mix(EMBER, EMBER_L, 0.4 + 0.6 * strike), r=0.6)
    if strike > 0.55:   # sparks
        for k in range(5):
            a = math.radians(-150 + k * 30)
            r0 = 3 + 9 * (strike - 0.55) / 0.45
            c.ell(51 + r0 * math.cos(a) - 0.7, 43 + r0 * math.sin(a) - 0.7, 51 + r0 * math.cos(a) + 0.7, 43 + r0 * math.sin(a) + 0.7, EMBER_L)
    c.rect(18, 49, 21, 56, SLATE_D)                                       # a small balise
    c.ell(17, 45, 22, 50, mix((57, 240, 216), (224, 250, 255), fl))
    c.ell(25, 50.5, 31, 56, None, outline=GOLD, width=0.9)                # a charm: a ring and its stone
    c.ell(26.8, 48.6, 29.2, 51, (167, 139, 250))
    # The sign: a slab of slate with a hammer chalked on it, swinging.
    swx = 19 + math.sin(TAU * t) * 0.8
    c.line([(15, 17), (swx - 5, 23)], SLATE_D, 0.5)
    c.line([(23, 17), (swx + 5, 23)], SLATE_D, 0.5)
    c.rect(swx - 6.5, 23, swx + 6.5, 34, SLATE_D, r=1.2)
    c.line([(swx - 2.6, 32), (swx + 1.6, 27)], (236, 242, 250), 0.8)
    c.rect(swx - 0.6, 24.6, swx + 4, 27.6, (236, 242, 250), r=0.4)
    c.rim()
    c.glow(70, 48, 14, 12, EMBER, 70 + 60 * fl)
    return c


def boutique(name, frame):
    idle = [frame(f / FRAMES, 0.0).frame(SW, SH) for f in range(FRAMES)]
    greet = [frame(f / FRAMES, min(1.0, (f + 1) / 2.0)).frame(SW, SH) for f in range(FRAMES)]
    oo.save(oo.sheet([idle, greet], SW, SH), "sprites", "objects", "outremonde_%s.png" % name)
    oo.save_anim("outremonde_%s.json" % name, "sprites/objects/outremonde_%s.png" % name, SW, SH, (48, 72),
                 [("idle", 0, FRAMES, 8, True), ("salut", 1, FRAMES, 10, True)])


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the Cartographe and the Forge d'Ardoise.")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/sprites/objects/outremonde_cartographe.png ...")
    a = ap.parse_args()
    if (a.scale != 1) != bool(a.out):
        sys.exit("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out:
        out = os.path.realpath(a.out)
        if (out + os.sep).startswith(os.path.realpath(oo.ASSETS) + os.sep):
            sys.exit("--out must not be under assets/: no xK image in the repository")
        oo.K, oo.ASSETS = a.scale, out
    boutique("cartographe", cartographe_frame)
    boutique("ardoise", forge_frame)


if __name__ == "__main__":
    main()
