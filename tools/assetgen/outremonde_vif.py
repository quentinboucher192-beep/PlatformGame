#!/usr/bin/env python3
"""L'Outremonde, « Le vif et deux armures » : assets/ui/outremonde_vif.png, 8 frames of 32 x 32 a row, all drawn here,
animated (loops), with no randomness. The game reads it by its rows (ArmureInfo::icone for the last two):

* 0 grains: a grain of vif, twinkling, two sparks turning around it (they fly to Nova after a victory);
* 1 goutte: a drop of the living metal, breathing (the bar, the prices);
* 2 anneau: the ring turning around the drop when a vif is won: drawn over the drop, at the same place and size
  (what passes behind the drop is already cut out);
* 3 ramure, 4 rancune: the icons of the two armours, their plates in large;
* 5..16 (2.244): the icons of the armours of the regions, in the order of game/outremonde/Vif.h (their plates are drawn
  by outremonde_armures_regions.py).

The manner, the reduction to true pixels and the command line are those of outremonde_armures.py.

    python3 tools/assetgen/outremonde_vif.py [--check | --scale 4 --out DIR]
"""
import math
import sys

from PIL import Image, ImageChops

import outremonde_armures_regions  # registers the plates of the regions' armours (2.244)
from outremonde_armures import TAU, WHITE, Art, curve, deliver, options, plate, reduced

CELL, FRAMES = 32, 8
# The rose silver, and the cold blue the metal reflects.
VIF = ((86, 44, 82), (150, 86, 128), (204, 138, 172), (236, 184, 208), (252, 222, 234))
SKY = ((92, 92, 150), (150, 160, 210), (206, 216, 244))

DROP = [(0.0, -13.4), (1.5, -9.8), (4.6, -5.0), (8.4, 0.2), (9.6, 4.6), (7.4, 9.6), (0.0, 12.0)]


def swollen(t):
    """The drop's breath: wider and lower, then taller and thinner."""
    b = math.sin(TAU * t)
    return 1 + 0.055 * b, 1 - 0.055 * b


def drop_shape(t, z=1.0, dx=0.0, dy=0.0):
    """Its outline, `z` times its size around its belly, its tip leaning as it breathes."""
    sx, sy = swollen(t)
    side = curve(DROP)
    lean = lambda y: 0.9 * math.sin(TAU * t + 0.9) * max(0.0, (-2 - y) / 11) ** 1.5
    pts = [(x, y) for x, y in side] + [(-x, y) for x, y in side[::-1]]
    # It stands on its foot: the breath moves its top.
    return [((x * z) * sx + lean(y) + dx, 12 + ((y - 3.5) * z + 3.5 - 12) * sy + dy) for x, y in pts]


def goutte(t, scale):
    art = Art(CELL)
    art.poly(drop_shape(t), VIF[1])
    body = art.mask()
    art.poly(drop_shape(t, 0.93, -0.5, -0.5), VIF[2], body)
    art.poly(drop_shape(t, 0.78, -1.3, -0.9), VIF[3], body)
    # Mercury mirrors a horizon: a dark band with a cold light under it, rolling as the drop breathes.
    roll = 0.8 * math.sin(TAU * t)
    band = lambda y0, y1, bow: curve([(-11, y0), (-4, y0 + bow), (3, y0 + bow * 0.7), (11, y0 - 1)]) + curve([(11, y1 - 1), (3, y1 + bow * 0.7), (-4, y1 + bow), (-11, y1)])
    inner = Art(CELL)
    inner.poly(drop_shape(t, 0.86, -0.3, 0.0), WHITE)
    art.poly(band(3.0 + roll, 5.4 + roll, 1.6), VIF[1], inner.mask())
    art.poly(band(3.0 + roll, 4.1 + roll, 1.6), VIF[0], inner.mask())
    art.poly(band(6.0 + roll, 7.6 + roll, 1.7), SKY[1], inner.mask())
    art.poly(band(6.0 + roll, 6.7 + roll, 1.7), SKY[2], inner.mask())
    art.poly(drop_shape(t, 0.62, -2.1, -2.0), VIF[4], ImageChops.multiply(inner.mask(), _above(3.0 + roll)))
    # The window of light on its left shoulder, and a glint that slides down from the tip and dies on the belly.
    art.limb([(-1.0, -7.2), (-3.8, -2.9), (-5.2, 0.4)], 1.1, 2.6, WHITE, body)
    art.disc(-5.2, 0.4, 1.3, WHITE, inside=body)
    u = (t * 1.0 + 0.12) % 1.0
    size = math.sin(math.pi * u) * 2.7
    x, y = 1.2 + 5.4 * u ** 0.8, -8.0 + 13.0 * u
    star(art, x, y, size, WHITE, body)
    if scale > 1:  # small bubbles of light, a thin rim on the shaded side
        art.disc(-3.4, 8.4 + 0.3 * roll, 0.8, VIF[4], inside=body)
        art.disc(-1.2, 9.6, 0.5, SKY[2], inside=body)
        rim = [p for p in drop_shape(t, 0.9, 0.1, -0.1) if p[0] > 1.5 and p[1] > 1.5]
        art.limb(rim[::3], 0.3, 0.5, VIF[4], body)
    return reduced(art, (VIF, SKY), scale)


def _above(y):
    m = Art(CELL)
    m.poly([(-16, -16), (16, -16), (16, y), (-16, y + 1.2)], WHITE)
    return m.mask()


def star(art, x, y, size, col, inside=None, thin=0.28):
    """A four-pointed glint."""
    pts = []
    for k in range(8):
        q = size if k % 2 == 0 else size * thin
        pts.append((x + q * math.cos(TAU * k / 8), y + q * math.sin(TAU * k / 8)))
    art.poly(pts, col, inside)


def grains(t, scale):
    """One grain, a bead of metal in the middle of the cell: its star opens and closes, two sparks go round it."""
    art = Art(CELL)
    tw = (1 - math.cos(TAU * t)) / 2
    halo = Art(CELL)
    halo.disc(0, 0, 6.6 + 2.2 * tw, VIF[2] + (90,))
    halo.disc(0, 0, 5.0 + 1.6 * tw, VIF[3] + (120,))
    out = reduced(halo, (VIF,), scale, rim=None, levels=4)
    star(art, 0, 0, 7.4 + 5.6 * tw, VIF[3], thin=0.3)
    star(art, 0, 0, 5.6 + 5.0 * tw, WHITE, thin=0.2)
    art.disc(0, 0, 4.3, VIF[1])
    art.disc(-0.3, -0.3, 3.8, VIF[2])
    art.disc(-0.7, -0.7, 2.9, VIF[3])
    a = TAU * t
    art.disc(-1.0 + 0.7 * math.cos(a), -1.1 + 0.5 * math.sin(a), 1.3 + 0.5 * tw, WHITE)
    art.disc(1.7, 1.9, 0.8, SKY[2])
    for k in range(2):
        b = a + math.pi * k
        q = 1.5 + 0.7 * math.sin(a * 2 + k * 2.0)
        x, y = 10.4 * math.cos(b), 7.4 * math.sin(b) + 1.5 * math.cos(b)
        star(art, x, y, q + 1.0, VIF[4], thin=0.5)
        art.disc(x, y, q * 0.45, WHITE)
        b -= 0.42
        art.disc(10.4 * math.cos(b), 7.4 * math.sin(b) + 1.5 * math.cos(b), 0.75, VIF[2])
    out.alpha_composite(reduced(art, (VIF, SKY), scale))
    return out


def anneau(t, scale):
    """A leaning hoop with a comet running on it; one turn a loop."""
    tilt = -0.32
    c, s = math.cos(tilt), math.sin(tilt)
    on = lambda a, k=1.0: ((12.6 * k * math.cos(a)) * c - (6.0 * k * math.sin(a)) * s, (12.6 * k * math.cos(a)) * s + (6.0 * k * math.sin(a)) * c + 1.5)
    head = TAU * t
    art = Art(CELL)
    steps = 96
    for layer in (0, 1):  # the hoop: thin behind, thick before, light where the comet has just been
        for k in range(steps):
            a, b = TAU * k / steps, TAU * (k + 1.35) / steps
            depth = (1 + math.sin(a)) / 2
            lag = ((head - a) % TAU) / TAU  # 0 at the comet, 1 a whole turn behind it
            heat = max(0.0, 1 - lag * 1.7)
            w = 0.05 + 0.055 * depth + 0.05 * heat
            if layer == 0:
                art.poly([on(a, 1 + w), on(b, 1 + w), on(b, 1 - w), on(a, 1 - w)], VIF[1 if depth > 0.35 else 0])
            else:
                col = WHITE if heat > 0.72 else VIF[4] if heat > 0.45 else VIF[3] if heat > 0.15 else VIF[2]
                w *= 0.35 + 0.5 * heat
                art.poly([on(a, 1 + w), on(b, 1 + w), on(b, 1 - w * 0.6), on(a, 1 - w * 0.6)], col)
    x, y = on(head)
    big = 0.8 + 0.35 * math.sin(head)
    star(art, x, y, 4.2 * big, VIF[4], thin=0.42)
    star(art, x, y, 3.2 * big, WHITE, thin=0.45)
    for k in range(3):  # what the comet drops
        lag = 0.5 + 0.42 * k
        px, py = on(head - lag, 1.12 if k % 2 else 0.84)
        art.disc(px, py, 0.95 - 0.2 * k, VIF[4])
    img = reduced(art, (VIF, SKY), scale)
    # Cut what passes behind the drop: the half of the hoop farther than its middle.
    mask = Art(CELL)
    mask.poly(drop_shape(0.0, 1.04), WHITE)
    cut = mask.mask().resize(img.size, Image.BOX).point(lambda v: 255 if v >= 128 else 0)
    behind = Art(CELL)
    behind.poly([(-40 * c, -40 * s + 1.5), (40 * c, 40 * s + 1.5), (40 * c + 40 * s, 40 * s - 40 * c), (-40 * c + 40 * s, -40 * s - 40 * c)], WHITE)
    cut = ImageChops.multiply(cut, behind.mask().resize(img.size, Image.BOX).point(lambda v: 255 if v >= 128 else 0))
    img.paste((0, 0, 0, 0), (0, 0), cut)
    return img


def icon(kind):
    return lambda t, scale: plate(kind, CELL, 12.4, t, scale, fine=True, yaw_max=0.55, bob=1.2)


ROWS = (grains, goutte, anneau, icon("ramure"), icon("rancune")) + tuple(icon(k) for k in outremonde_armures_regions.KINDS)


def build(scale=1):
    side = CELL * scale
    out = Image.new("RGBA", (side * FRAMES, side * len(ROWS)), (0, 0, 0, 0))
    for r, row in enumerate(ROWS):
        for f in range(FRAMES):
            out.paste(row(f / FRAMES, scale), (f * side, r * side))
    return out


def main():
    a = options("Outremonde: the images of the vif and the icons of its armours.")
    return 0 if deliver(build(a.scale), "ui/outremonde_vif.png", a) else 1


if __name__ == "__main__":
    sys.exit(main())
