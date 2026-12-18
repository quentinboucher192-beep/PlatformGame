"""The companions (2.164): the species of docs/COMPANION.md drawn as textures, in place of the shapes
ui/widgets/CompanionView.cpp drew till 2.163 (world_fx.py builds and checks these sheets with lot D); 2.168: the
mirage, won at an « Œuf mystère » event.

Every frame is 160 x 160, drawn with linear filtering, pivot [80, 80]: the body is a disc of radius R = 32 px centred
in it (the game draws a frame over 5 R of the screen), the other parts placed around it as the game places them.

* companion_<species> (sprites/companions/companion_<species>.png): the body, its wings, tail, tentacles, horns… in
  three layers the game draws in turn over the same place:
    glow   WHITE, tinted with the colour's glow (its rim, its wings…); its outline is in it, dark
    core   WHITE, tinted with the colour's core (its body)
    ink    coloured, not tinted: lights, horns, beak, flame, the owl's eye rings
  each a loop of N frames (1 for a still body); the star (noyau), the shadow (confins) and the mirage add
    spin   WHITE, tinted with the glow: the star's points, the shadow's wisps, the mirage's prism shards, the game
           turns it behind the body
  and the mirage (2.168) its egg's mark, drawn over the shell of its egg:
    egg_glyph  WHITE: a swirl and three specks (the game makes them shimmer through the rainbow)
  The salamander (pyralis) is drawn its tail on the left, looking right: the game mirrors it when it looks left.
* companion_parts (sprites/companions/companion_parts.png), WHITE unless said, tinted by the game:
    eyes_open / eyes_shut / eyes_happy / eyes_sad (+ _big: the owl's)   its eyes (the game moves them where it looks)
    glint / glint_big   the light in its open eyes          cheeks   pink, coloured
    mouth_idle / mouth_smile / mouth_sad
    crest2 / crest3 / crest5 (6)    its crest of flames (Lueur, Feu follet, Astre and Supernova), flickering
    leaves2 / leaves3 / leaves5 (6) the leaf spirit's crest of leaves
    rays8 / rays10   the rays behind Astre and Supernova (the game turns them)
    ring    a ring of radius 72 px          orb   a bead of light of radius 32 (a glow round it)
    sparkle a four-pointed glint, arms 64   star4 a fat four-pointed star, arms 64
    leaf    a leaf 128 px long along +x, centred
    egg (its shell: shaded, outlined), egg_spots, egg_shine, egg_crack 5 (1 to 5 cracks)

Deterministic (no noise, no clock).
"""
import math

import numpy as np

import world_fx as W

TAU = 2 * math.pi
F = 160            # the frame
C = F / 2.0        # its centre
R = 32.0           # the body's radius (ui/widgets/CompanionView.cpp kBodyPx)
X, Y = W.grid(F, F)
OUTLINE = 0.16     # the outline's luminance in the glow layer (dark once tinted)
OW = 1.8           # the outline's width (px)
GL, CO, INK = 0, 1, 2

# Companion::allSpecies() order: (id, frames of the body's loop, its period in seconds, frames of its turning layer).
SPECIES = [("lumi", 1, 1.0, 0), ("sylvanox", 12, math.pi, 0), ("pyralis", 12, TAU / 3.0, 0), ("glacior", 12, TAU / 4.0, 0),
           ("aethra", 12, TAU / 2.5, 0), ("noyau", 1, 1.0, 1), ("drakonys", 12, TAU / 5.0, 0), ("confins", 1, 1.0, 12),
           ("mirage", 12, TAU / 1.5, 1)]
SPIN_PERIOD = TAU / 4.0
CREST_FRAMES, CREST_PERIOD = 6, TAU / 6.0


# ============================================================================ distances (negative inside)
def cover(sd, soft=1.0):
    return np.clip(0.5 - sd / soft, 0.0, 1.0)


def circ(cx, cy, r):
    return np.hypot(X - cx, Y - cy) - r


def ell(cx, cy, rx, ry):
    return (np.hypot((X - cx) / rx, (Y - cy) / ry) - 1.0) * min(rx, ry)


def taper(a, b, ra, rb):
    """A segment from a (radius ra) to b (radius rb)."""
    ex, ey = b[0] - a[0], b[1] - a[1]
    t = np.clip(((X - a[0]) * ex + (Y - a[1]) * ey) / (ex * ex + ey * ey + 1e-9), 0.0, 1.0)
    return np.hypot(X - a[0] - ex * t, Y - a[1] - ey * t) - (ra + (rb - ra) * t)


def chain(pts, radii):
    return np.minimum.reduce([taper(pts[i], pts[i + 1], radii[i], radii[i + 1]) for i in range(len(pts) - 1)])


def poly(pts):
    """A polygon (any)."""
    p = np.asarray(pts, np.float64)
    d = (X - p[0, 0]) ** 2 + (Y - p[0, 1]) ** 2
    s = np.ones_like(X)
    j = len(p) - 1
    for i in range(len(p)):
        ex, ey = p[j] - p[i]
        wx, wy = X - p[i, 0], Y - p[i, 1]
        t = np.clip((wx * ex + wy * ey) / (ex * ex + ey * ey), 0.0, 1.0)
        d = np.minimum(d, (wx - ex * t) ** 2 + (wy - ey * t) ** 2)
        c1, c2, c3 = Y >= p[i, 1], Y < p[j, 1], ex * wy > ey * wx
        s = np.where((c1 & c2 & c3) | (~c1 & ~c2 & ~c3), -s, s)
        j = i
    return s * np.sqrt(d)


def arc(cx, cy, r, a0, a1, half):
    """A stroke along the circle (cx, cy, r) from angle a0 to a1 (screen: y down), half its width."""
    ang = np.mod(np.arctan2(Y - cy, X - cx) - a0, TAU)
    on = ang <= (a1 - a0)
    ring = np.abs(np.hypot(X - cx, Y - cy) - r)
    ends = np.minimum(np.hypot(X - cx - r * math.cos(a0), Y - cy - r * math.sin(a0)),
                      np.hypot(X - cx - r * math.cos(a1), Y - cy - r * math.sin(a1)))
    return np.where(on, ring, ends) - half


def leaf_sd(base, d, length, width):
    """An almond from `base` toward the unit `d`: two arcs meeting at its ends, `width` its half width."""
    rho = (length * length / 4.0 + width * width) / (2.0 * width)
    q = (-d[1], d[0])
    mx, my = base[0] + d[0] * length / 2.0, base[1] + d[1] * length / 2.0
    off = rho - width
    return np.maximum(circ(mx + q[0] * off, my + q[1] * off, rho), circ(mx - q[0] * off, my - q[1] * off, rho))


def ball(cx, cy, r, lo):
    """A sphere's light (from the top left): lo in its shade, 1 where the light falls."""
    nx, ny = (X - cx) / r, (Y - cy) / r
    nz = np.sqrt(np.clip(1.0 - nx * nx - ny * ny, 0.0, 1.0))
    diff = np.clip(nx * -0.42 + ny * -0.58 + nz * 0.70, 0.0, 1.0)
    return lo + (1.0 - lo) * diff


def unit(x, y):
    n = math.hypot(x, y)
    return (x / n, y / n)


# ============================================================================ the layers
class Layers:
    """Paints in turn shapes tinted with the glow (GL), the core (CO), or coloured (INK), then splits them into three
    images that, drawn one over the other (glow, core, ink), give back the painting whatever the two tints."""

    def __init__(self):
        self.w = np.zeros((F, F, 3))   # each pixel's share of glow, core, ink
        self.lum = np.zeros((F, F, 2))  # glow and core: luminance × share
        self.rgb = np.zeros((F, F, 3))  # ink: colour × share

    def paint(self, cov, kind, lum=1.0, rgb=(255, 255, 255), a=1.0):
        k = np.clip(cov * a, 0.0, 1.0)
        keep = (1.0 - k)[..., None]
        self.w *= keep
        self.lum *= keep
        self.rgb *= keep
        self.w[..., kind] += k
        if kind == INK:
            col = np.asarray(rgb, np.float64) / 255.0
            self.rgb += k[..., None] * (col if col.ndim == 3 else col[None, None, :])
        else:
            self.lum[..., kind] += k * lum

    def shape(self, sd, kind, lum=1.0, rgb=(255, 255, 255), a=1.0, line=OW):
        """A shape edged with a dark outline (in the glow: dark once tinted)."""
        if line > 0.0:
            self.paint(cover(sd - line), GL, OUTLINE, a=a)
        self.paint(cover(sd), kind, lum, rgb, a)

    def images(self):
        eps = 1e-6
        wg, wc, wf = self.w[..., 0], self.w[..., 1], self.w[..., 2]
        af = np.clip(wf, 0.0, 1.0)
        ac = np.where(1.0 - af > 1e-4, np.clip(wc / np.maximum(1.0 - af, eps), 0.0, 1.0), 0.0)
        under = (1.0 - ac) * (1.0 - af)
        ag = np.where(under > 1e-4, np.clip(wg / np.maximum(under, eps), 0.0, 1.0), 0.0)
        win = W.window(X, Y, 2.0, F, F)
        glow = W.white(ag * win, self.lum[..., 0] / np.maximum(wg, eps))
        core = W.white(ac * win, self.lum[..., 1] / np.maximum(wc, eps))
        ink = np.zeros((F, F, 4), np.uint8)
        ink[..., :3] = np.round(np.clip(self.rgb / np.maximum(wf, eps)[..., None], 0.0, 1.0) * 255.0).astype(np.uint8)
        ink[..., 3] = np.round(np.clip(af * win, 0.0, 1.0) * 255.0).astype(np.uint8)
        ink[ink[..., 3] == 0] = 0
        return glow, core, ink

    def white(self):
        """The glow layer alone (a part tinted with one colour, its outline dark in it)."""
        return self.images()[0]


# ============================================================================ the bodies
def body(L, void=False):
    """Its rim (glow), its core, the light on it (top left)."""
    L.shape(circ(C, C, R), GL, 0.85 * ball(C, C, R, 0.72))
    cx, cy = C - 0.06 * R, C - 0.08 * R
    L.paint(cover(circ(cx, cy, 0.86 * R)), CO, ball(cx, cy, 0.86 * R, 0.64))
    inside = cover(circ(C, C, R - 1.0))
    spot = W.gauss(np.hypot(X - (C - 0.36 * R), Y - (C - 0.42 * R)), 0.11 * R)
    L.paint(spot * inside, INK, rgb=(255, 255, 255), a=0.25 if void else 0.85)
    rim = W.gauss(np.hypot(X - (C + 0.2 * R), Y - (C + 0.25 * R)) - 0.72 * R, 0.07 * R) * inside
    L.paint(rim, INK, rgb=(255, 255, 255), a=0.06 if void else 0.18)


def lumi(ph):
    L = Layers()
    body(L)
    return L


def sylvanox(ph):
    """The leaf spirit: a sprout on its head, two leaves, swaying."""
    L = Layers()
    body(L)
    # Two pale veins on its body, as on a leaf.
    inside = cover(circ(C, C, R - 2.0))
    veins = np.minimum(taper((C - 0.55 * R, C + 0.55 * R), (C - 0.15 * R, C + 0.2 * R), 0.02 * R, 0.01 * R),
                       taper((C + 0.55 * R, C + 0.55 * R), (C + 0.15 * R, C + 0.2 * R), 0.02 * R, 0.01 * R))
    L.paint(cover(veins) * inside, INK, rgb=(255, 255, 255), a=0.22)
    sway = math.sin(ph) * 0.25
    top, tip = (C, C - 0.88 * R), (C + sway * 0.3 * R, C - 1.25 * R)
    L.shape(taper(top, tip, 0.07 * R, 0.05 * R), INK, rgb=(70, 150, 80), line=1.3)
    for dx, lum in ((-0.8, 0.8), (0.8, 1.0)):
        d = unit(dx + sway, -0.6)
        L.shape(leaf_sd(tip, d, 0.52 * R, 0.17 * R), GL, lum)
        L.paint(cover(taper(tip, (tip[0] + d[0] * 0.42 * R, tip[1] + d[1] * 0.42 * R), 0.025 * R, 0.01 * R)), INK,
                rgb=(40, 110, 50), a=0.45)
    return L


def pyralis(ph):
    """The salamander: its curled tail (on the left), a flame at its tip, four little feet, spots."""
    L = Layers()
    side = -1.0
    pts = [(C + side * 0.7 * R, C + 0.45 * R)]
    for k in range(1, 7):
        f = k / 6.0
        a = f * 2.4 + math.sin(ph) * 0.2
        pts.append((C + side * R * (0.8 + 0.55 * math.sin(a)), C + R * (0.55 - 0.7 * f + 0.15 * math.cos(a))))
    L.shape(chain(pts, [R * (0.14 - 0.016 * k) for k in range(7)]), GL, 0.92)
    for i in range(4):
        step = math.sin(2.0 * ph + i * 1.6) * 0.05 * R
        L.shape(ell(C + (-0.6 + 0.4 * i) * R, C + 0.92 * R + step, 0.17 * R, 0.13 * R), GL, 0.72)
    body(L)
    inside = cover(circ(C, C, R - 2.0))
    for sx, sy, sr in ((0.12, -0.66, 0.09), (0.42, -0.5, 0.07), (-0.24, -0.72, 0.06), (0.62, -0.18, 0.06)):
        L.paint(cover(circ(C + sx * R, C + sy * R, sr * R)) * inside, GL, 0.62, a=0.8)
    # The flame at its tail's tip, its light.
    tx, ty = pts[-1]
    tall = (0.38 + 0.08 * math.sin(4.0 * ph)) * R
    L.paint(W.gauss(np.hypot(X - tx, Y - ty), 0.28 * R), INK, rgb=(255, 140, 40), a=0.4)
    L.shape(taper((tx, ty + 0.03 * R), (tx + 0.05 * R * math.sin(4.0 * ph + 1.0), ty - tall), 0.13 * R, 0.012 * R), INK,
            rgb=(255, 150, 50), line=1.2)
    L.paint(cover(taper((tx, ty + 0.02 * R), (tx, ty - tall * 0.6), 0.07 * R, 0.005 * R)), INK, rgb=(255, 230, 140))
    return L


def glacior(ph):
    """The frost owl: its wings beating slowly, ear tufts, white rings round its eyes, a beak, a pale belly."""
    L = Layers()
    beat = 0.35 + math.sin(ph) * 0.35
    for side in (-1.0, 1.0):
        root = (C + side * 0.75 * R, C - 0.05 * R)
        ln = 1.14 * R
        tip = (root[0] + side * math.cos(beat) * ln, root[1] + math.sin(beat) * ln)
        mid = ((root[0] + tip[0]) / 2.0, (root[1] + tip[1]) / 2.0)
        feathers = chain([(root[0], root[1] + 0.3 * R), (mid[0], mid[1] + 0.27 * R), (tip[0], tip[1] + 0.2 * R)],
                         [0.17 * R, 0.12 * R, 0.05 * R])
        for j in range(1, 4):  # scallops along its trailing edge
            u = j / 4.0
            px, py = root[0] + (tip[0] - root[0]) * u, root[1] + (tip[1] - root[1]) * u + (0.3 - 0.1 * u) * R
            feathers = np.minimum(feathers, circ(px, py, (0.15 - 0.03 * j) * R))
        L.shape(feathers, GL, 0.74)
        L.shape(poly([(root[0], root[1] - 0.35 * R), tip, (root[0], root[1] + 0.4 * R)]) - 0.04 * R, GL, 1.0)
    body(L)
    inside = cover(circ(C, C, R - 2.0))
    L.paint(cover(ell(C, C + 0.52 * R, 0.5 * R, 0.36 * R)) * inside, INK, rgb=(255, 255, 255), a=0.2)
    for i in range(3):  # three little chevrons of feathers on its belly
        cx = C + (i - 1) * 0.22 * R
        L.paint(cover(arc(cx, C + 0.5 * R, 0.07 * R, math.pi * 0.15, math.pi * 0.85, 0.02 * R)), GL, 0.55, a=0.6)
    for side in (-1.0, 1.0):
        b = (C + side * 0.55 * R, C - 0.7 * R)
        L.shape(poly([(b[0] - 0.2 * R, b[1] + 0.05 * R), (b[0] + 0.2 * R, b[1] + 0.05 * R),
                      (b[0] + side * 0.25 * R, b[1] - 0.45 * R)]) - 0.03 * R, GL, 0.95)
    for side in (-1.0, 1.0):
        L.shape(circ(C + side * 0.34 * R, C + 0.04 * R, 0.3 * R), INK, rgb=(250, 252, 255), line=1.0, a=0.95)
    L.shape(poly([(C - 0.1 * R, C + 0.22 * R), (C + 0.1 * R, C + 0.22 * R), (C, C + 0.4 * R)]) - 0.02 * R, INK,
            rgb=(255, 190, 90), line=1.1)
    return L


def aethra(ph):
    """The celestial jellyfish: its tentacles waving under it, a frill along the rim of its dome."""
    L = Layers()
    n = 7
    fall = np.clip((Y - (C + 0.35 * R)) / (0.24 * R * 7.0), 0.0, 1.0)
    for i in range(n):
        x0 = C + R * (-0.7 + 1.4 * i / (n - 1))
        pts = [(x0, C + 0.3 * R)] + [(x0 + math.sin(ph - k * 0.7 + i) * 0.18 * R * (k / 7.0), C + R * (0.35 + 0.24 * k))
                                      for k in range(1, 8)]
        cov = cover(chain(pts, [0.12 * R] + [R * (0.12 - 0.012 * k) for k in range(1, 8)]))
        L.paint(cov, GL, 1.0, a=0.9 - 0.6 * fall)
        L.paint(cov, CO, 1.0, a=(0.9 - 0.6 * fall) * (1.0 - fall))
    body(L)
    frill = np.minimum.reduce([circ(C + R * (-0.85 + i * 0.283), C + 0.62 * R, 0.17 * R) for i in range(7)])
    L.shape(frill, GL, 0.95, a=0.92)
    L.paint(cover(frill), CO, 1.0, a=0.36)
    # The sheen of its dome: a pale arc.
    L.paint(cover(arc(C, C, 0.72 * R, math.pi * 1.1, math.pi * 1.45, 0.05 * R)), INK, rgb=(255, 255, 255), a=0.35)
    return L


def noyau(ph):
    """The little star: its body (its points turn behind it: spin)."""
    L = Layers()
    body(L)
    return L


def noyau_spin(ph):
    pts = []
    for i in range(10):
        a = -math.pi / 2.0 + i * math.pi / 5.0
        rr = 1.52 * R if i % 2 == 0 else 0.62 * R
        pts.append((C + math.cos(a) * rr, C + math.sin(a) * rr))
    L = Layers()
    d = np.hypot(X - C, Y - C)
    # Bevelled: each point lighter on the side of the light.
    facet = np.cos(5.0 * (np.arctan2(Y - C, X - C) + math.pi / 2.0) / 2.0) ** 2
    L.shape(poly(pts) - 0.07 * R, GL, 0.72 + 0.18 * facet + 0.1 * np.clip(1.0 - d / (1.6 * R), 0.0, 1.0))
    return L


def drakonys(ph):
    """The baby dragon: bat wings beating, a membrane between their fingers, two cream horns, a cream belly."""
    L = Layers()
    beat = math.sin(ph) * 0.25
    for side in (-1.0, 1.0):
        root = (C + side * 0.55 * R, C - 0.35 * R)
        s = 1.25 * R
        top = (root[0] + side * 0.75 * s, root[1] - s * (0.75 + beat))
        mid = (root[0] + side * 1.05 * s, root[1] - s * (0.1 + 0.5 * beat))
        low = (root[0] + side * 0.65 * s, root[1] + 0.35 * s)

        def notch(p, q):
            mx, my = (p[0] + q[0]) / 2.0, (p[1] + q[1]) / 2.0
            return (mx + (root[0] - mx) * 0.24, my + (root[1] - my) * 0.24)

        lum = 0.66 + 0.24 * np.clip((root[1] - Y) / s + 0.4, 0.0, 1.0)
        L.shape(poly([root, top, notch(top, mid), mid, notch(mid, low), low]), GL, lum)
        L.paint(cover(np.minimum(taper(root, top, 0.075 * R, 0.03 * R), taper(root, mid, 0.065 * R, 0.025 * R))), CO, 0.95)
        L.paint(cover(circ(top[0], top[1], 0.06 * R)), INK, rgb=(255, 236, 196))
    body(L)
    inside = cover(circ(C, C, R - 2.0))
    L.paint(cover(ell(C, C + 0.55 * R, 0.46 * R, 0.36 * R)) * inside, INK, rgb=(255, 236, 196), a=0.35)
    for side in (-1.0, 1.0):
        b = (C + side * 0.45 * R, C - 0.75 * R)
        horn = poly([(b[0] - 0.14 * R, b[1] + 0.08 * R), (b[0] + 0.14 * R, b[1] + 0.08 * R),
                     (b[0] + side * 0.3 * R, b[1] - 0.57 * R)]) - 0.02 * R
        shade = np.clip((Y - (b[1] - 0.57 * R)) / (0.65 * R), 0.0, 1.0)[..., None]
        L.shape(horn, INK, rgb=np.array([255, 240, 205]) * (1.0 - 0.22 * shade), line=1.4)
    return L


def confins(ph):
    """The shadow of the void: its body, dark (its wisps turn round it: spin)."""
    L = Layers()
    body(L, void=True)
    return L


def confins_spin(ph):
    n = 9
    cov = np.zeros_like(X)
    for i in range(n):
        a = i * TAU / n
        ln = R * (1.45 + 0.28 * math.sin(ph + i * 2.1))
        bend = 0.25 * R * math.sin(ph + i)
        d, q = (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))
        tip = (C + d[0] * ln + q[0] * bend, C + d[1] * ln + q[1] * bend)
        mid = (C + d[0] * ln * 0.55 + q[0] * bend * 0.4, C + d[1] * ln * 0.55 + q[1] * bend * 0.4)
        cov = np.maximum(cov, cover(chain([(C, C), mid, tip], [0.34 * R, 0.2 * R, 0.015 * R]), 2.5))
    L = Layers()
    L.paint(cov, GL, 0.55 + 0.25 * np.clip(np.hypot(X - C, Y - C) / (1.5 * R), 0.0, 1.0), a=0.8)
    return L


def prism(h, s=0.55):
    """The colours of the rainbow, as light through a prism: pale, hue `h` in turns (any shape), 0..255."""
    k = (np.array([5.0, 3.0, 1.0]) + 6.0 * np.asarray(h, np.float64)[..., None]) % 6.0
    return (1.0 - s * np.clip(np.minimum(k, 4.0 - k), 0.0, 1.0)) * 255.0


def mirage(ph):
    """The mirage (2.168): two crystal ears, a gem on its brow, a prismatic sheen over its body; the rainbow of its
    facets turns with the loop (its colours shimmer)."""
    L = Layers()
    turn = ph / TAU
    for side in (-1.0, 1.0):
        a0, a1 = -math.pi / 2.0 + side * 0.2, -math.pi / 2.0 + side * 0.8
        p0 = (C + math.cos(a0) * 0.9 * R, C + math.sin(a0) * 0.9 * R)
        p1 = (C + math.cos(a1) * 0.9 * R, C + math.sin(a1) * 0.9 * R)
        tip = (C + side * (0.8 + 0.05 * math.sin(ph)) * R, C - 1.62 * R)
        L.shape(poly([p0, tip, p1]) - 0.03 * R, GL, 0.9)
        # Its inner facet: the rainbow along the ear, turning with the loop.
        g = ((p0[0] + tip[0] + p1[0]) / 3.0, (p0[1] + tip[1] + p1[1]) / 3.0)
        inner = [(g[0] + 0.55 * (p[0] - g[0]), g[1] + 0.55 * (p[1] - g[1]) + 0.08 * R) for p in (p0, tip, p1)]
        along = np.clip((C - 0.9 * R - Y) / (0.72 * R), 0.0, 1.0)
        L.paint(cover(poly(inner) + 0.01 * R), INK, rgb=prism(turn + 0.5 * along + (0.25 if side > 0 else 0.0)), a=0.85)
    body(L)
    # Its sheen: a rainbow across its body, turning with the loop, brighter where the light falls.
    inside = cover(circ(C, C, R - 1.5))
    u = ((X - C) + (Y - C)) / (2.0 * R)
    L.paint(inside * (0.14 + 0.2 * ball(C, C, R, 0.0)), INK, rgb=prism(turn + 0.35 * u))
    # The gem on its brow, a glint on it.
    gy = C - 0.52 * R
    gem = poly([(C, gy - 0.2 * R), (C + 0.14 * R, gy), (C, gy + 0.2 * R), (C - 0.14 * R, gy)])
    L.shape(gem, INK, rgb=prism(turn + 0.6, 0.7), line=1.1)
    L.paint(cover(circ(C - 0.04 * R, gy - 0.07 * R, 0.045 * R)), INK, rgb=(255, 255, 255), a=0.9)
    return L


def mirage_spin(ph):
    """Six prism shards around it (the game turns them behind its body)."""
    L = Layers()
    for i in range(6):
        a = -math.pi / 2.0 + i * TAU / 6.0
        d, q = (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))
        rr, ln, w = ((1.45, 0.3, 0.09) if i % 2 == 0 else (1.32, 0.22, 0.075))
        cx, cy = C + d[0] * rr * R, C + d[1] * rr * R
        pts = [(cx + d[0] * ln * R, cy + d[1] * ln * R), (cx + q[0] * w * R, cy + q[1] * w * R),
               (cx - d[0] * ln * R, cy - d[1] * ln * R), (cx - q[0] * w * R, cy - q[1] * w * R)]
        facet = 0.78 + 0.22 * np.clip(((X - cx) * q[0] + (Y - cy) * q[1]) / (w * R), -1.0, 1.0)
        L.shape(poly(pts), GL, facet, line=1.0)
    return L


BODIES = {"lumi": lumi, "sylvanox": sylvanox, "pyralis": pyralis, "glacior": glacior, "aethra": aethra, "noyau": noyau,
          "drakonys": drakonys, "confins": confins, "mirage": mirage}
SPINS = {"noyau": noyau_spin, "confins": confins_spin, "mirage": mirage_spin}


def species_clips(sid, frames, period, spin):
    layers = [BODIES[sid](TAU * f / frames).images() for f in range(frames)]
    fps = frames / period
    clips = [(name, [lay[k] for lay in layers], {"fps": fps}) for k, name in enumerate(("glow", "core", "ink"))]
    if spin:
        clips.append(("spin", [SPINS[sid](TAU * f / spin).white() for f in range(spin)], {"fps": spin / SPIN_PERIOD}))
    clips += [(name, draw(), {"fps": 1}) for name, _n, draw in EXTRAS.get(sid, [])]
    return clips


# ============================================================================ the parts
def eyes(mood, big):
    er = (0.18 if big else 0.15) * R
    sd = []
    for side in (-1.0, 1.0):
        ex, ey = C + side * 0.34 * R, C + 0.04 * R
        if mood == "open":
            sd.append(circ(ex, ey, er))
        elif mood == "shut":
            sd.append(taper((ex - er, ey), (ex + er, ey), 0.05 * R, 0.05 * R))
        elif mood == "happy":
            sd.append(arc(ex, ey + 0.5 * er, er, math.pi * 1.1, math.pi * 1.9, 0.05 * R))
        else:  # sad: a drooping eye, a brow raised at its inner end
            sd.append(circ(ex, ey + 0.3 * er, 0.8 * er))
            sd.append(taper((ex - er * side, ey - 1.6 * er), (ex + er * side, ey - 1.1 * er), 0.04 * R, 0.04 * R))
    return W.white(cover(np.minimum.reduce(sd)))


def glint(big):
    er = (0.18 if big else 0.15) * R
    return W.white(np.maximum.reduce([cover(circ(C + side * 0.34 * R - 0.35 * er, C + 0.04 * R - 0.4 * er, 0.35 * er))
                                      for side in (-1.0, 1.0)]))


def cheeks():
    a = np.maximum.reduce([cover(circ(C + side * 0.34 * 1.45 * R, C + 0.32 * R, 0.1 * R), 2.0) for side in (-1.0, 1.0)])
    out = np.zeros((F, F, 4), np.uint8)
    out[..., 0], out[..., 1], out[..., 2] = 255, 120, 170
    out[..., 3] = np.round(a * 0.45 * 255.0).astype(np.uint8)
    out[out[..., 3] == 0] = 0
    return out


def mouth(kind):
    if kind == "sad":
        return W.white(cover(arc(C, C + 0.42 * R, 0.12 * R, math.pi * 1.2, math.pi * 1.8, 0.05 * R)))
    r = 0.1 * R if kind == "idle" else 0.16 * R
    return W.white(cover(arc(C, C + 0.24 * R, r, math.pi * 0.2, math.pi * 0.8, 0.05 * R)))


def crest(n, leafy, ph):
    """Its crest over its head (behind its body): n flames (or leaves) from the rim of its head, flickering."""
    L = Layers()
    for i in range(n):
        spread = 0.5 if n == 2 else 0.38
        a = -math.pi / 2.0 + (i - (n - 1) * 0.5) * spread
        ln = R * (0.62 if n == 5 else 0.55) * (1.0 + 0.12 * math.sin(ph + i * 1.3))
        if n % 2 and i == (n - 1) // 2:
            ln *= 1.25
        d, q = (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))
        base = (C + d[0] * 0.8 * R, C + d[1] * 0.8 * R)
        if leafy:
            ln *= 1.1
            L.shape(leaf_sd(base, d, ln, 0.17 * R), GL, 0.9)
            L.paint(cover(taper(base, (base[0] + d[0] * ln * 0.85, base[1] + d[1] * ln * 0.85), 0.025 * R, 0.008 * R)), GL, 0.6,
                    a=0.6)
        else:
            sway = 0.07 * R * math.sin(2.0 * ph + i * 2.0)
            tip = (base[0] + d[0] * ln + q[0] * sway, base[1] + d[1] * ln + q[1] * sway)
            midp = (base[0] + d[0] * ln * 0.45, base[1] + d[1] * ln * 0.45)
            fl = chain([base, midp, tip], [0.2 * R, 0.14 * R, 0.012 * R])
            along = np.clip(np.hypot(X - base[0], Y - base[1]) / ln, 0.0, 1.0)
            L.shape(fl, GL, 1.0 - 0.25 * along)
    return L.white()


def rays(n):
    cov = np.zeros_like(X)
    for i in range(n):
        a = i * TAU / n
        d, q = (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))
        tri = poly([(C + q[0] * 0.2 * R, C + q[1] * 0.2 * R), (C + d[0] * 1.65 * R, C + d[1] * 1.65 * R),
                    (C - q[0] * 0.2 * R, C - q[1] * 0.2 * R)])
        cov = np.maximum(cov, cover(tri, 2.0))
    fade = np.clip(1.0 - np.hypot(X - C, Y - C) / (1.7 * R), 0.0, 1.0) ** 0.6
    return W.white(cov * (0.35 + 0.65 * fade))


def ring():
    return W.white(W.gauss(np.hypot(X - C, Y - C) - 72.0, 1.5) * W.window(X, Y, 2.0, F, F))


def orb():
    d = np.hypot(X - C, Y - C)
    solid = cover(d - 32.0, 1.5)
    halo = W.gauss(d - 32.0, 12.0) * 0.45
    return W.white(np.maximum(solid, halo) * W.window(X, Y, 2.0, F, F), 1.0 - 0.15 * np.clip(d / 32.0, 0.0, 1.0) ** 2)


def four_star(half):
    """Four points of 64 px, `half` their half width at the centre."""
    tris = []
    for d in ((0, -1), (0, 1), (-1, 0), (1, 0)):
        q = (-d[1], d[0])
        tris.append(poly([(C + q[0] * half, C + q[1] * half), (C + d[0] * 64.0, C + d[1] * 64.0), (C - q[0] * half, C - q[1] * half)]))
    sd = np.minimum.reduce(tris)
    glowc = W.gauss(np.hypot(X - C, Y - C), 10.0) * 0.6
    return W.white(np.maximum(cover(sd, 1.3), glowc))


def falling_leaf():
    L = Layers()
    L.shape(leaf_sd((C - 64.0, C), (1.0, 0.0), 128.0, 21.0), GL, 0.95, line=2.5)
    L.paint(cover(taper((C - 60.0, C), (C + 50.0, C), 2.2, 0.8)), GL, 0.6, a=0.7)
    return L.white()


EGG_TOP, EGG_BOTTOM, EGG_W = 1.18, 0.92, 0.8


def egg_sd():
    ry = np.where(Y < C, EGG_TOP * R, EGG_BOTTOM * R)
    return (np.hypot((X - C) / (EGG_W * R), (Y - C) / ry) - 1.0) * EGG_W * R


def egg_inside():
    return cover(egg_sd() + 1.5)


def egg():
    L = Layers()
    L.shape(egg_sd(), GL, 0.68 + 0.32 * ball(C, C - 0.1 * R, 1.1 * R, 0.0), line=2.0)
    return L.white()


def egg_spots():
    spots = [(-0.35, -0.45), (0.3, -0.1), (-0.2, 0.35), (0.4, 0.45), (0.05, -0.8)]
    cov = np.maximum.reduce([cover(ell(C + sx * R, C + sy * R, 0.13 * R, 0.11 * R)) for sx, sy in spots])
    return W.white(cov * egg_inside())


def egg_shine():
    return W.white(W.gauss(np.hypot((X - (C - 0.3 * R)) / 0.7, Y - (C - 0.55 * R)), 0.11 * R) * egg_inside())


def egg_cracks():
    out = []
    for n in range(1, 6):
        sd = []
        for k in range(n):
            y = C + R * (-0.15 + 0.12 * (k % 3))
            x0 = C - R * 0.7 + R * 0.28 * k
            pts = [(x0, y)] + [(x0 + R * 0.09 * z, y + (-R * 0.09 if z % 2 else R * 0.05)) for z in range(1, 5)]
            sd.append(chain(pts, [0.045 * R] * 5))
        out.append(W.white(cover(np.minimum.reduce(sd)) * egg_inside()))
    return out


def mirage_egg_glyph():
    """The mark of the mirage's egg (2.168): a swirl of a turn and a half, three specks around it, white."""
    cx, cy = C, C + 0.02 * R
    r = np.hypot(X - cx, Y - cy)
    ang = np.mod(np.arctan2(Y - cy, X - cx), TAU)
    b, t0, t1 = 0.06 * R, 0.9, 1.55 * TAU  # r = b t from t0 to t1 (radians)
    sd = np.full_like(X, 1e9)
    for n in range(3):
        t = ang + TAU * n
        on = (t >= t0) & (t <= t1)
        sd = np.where(on, np.minimum(sd, np.abs(r - b * t) - (0.05 + 0.045 * (t - t0) / (t1 - t0)) * R), sd)
    for sx, sy in ((-0.44, -0.66), (0.5, -0.36), (0.36, 0.6)):
        sd = np.minimum(sd, circ(C + sx * R, C + sy * R, 0.07 * R))
    return W.white(cover(sd) * egg_inside())


# 2.168: what a species adds to its sheet: (clip, frames, its frames).
EXTRAS = {"mirage": [("egg_glyph", 1, lambda: [mirage_egg_glyph()])]}


def parts_clips():
    one = {"fps": 1}
    clips = []
    for big in (False, True):
        for m in ("open", "shut", "happy", "sad"):
            clips.append(("eyes_%s%s" % (m, "_big" if big else ""), [eyes(m, big)], one))
    clips += [("glint", [glint(False)], one), ("glint_big", [glint(True)], one), ("cheeks", [cheeks()], one)]
    clips += [("mouth_%s" % k, [mouth(k)], one) for k in ("idle", "smile", "sad")]
    for leafy in (False, True):
        for n in (2, 3, 5):
            frames = [crest(n, leafy, TAU * f / CREST_FRAMES) for f in range(CREST_FRAMES)]
            clips.append(("%s%d" % ("leaves" if leafy else "crest", n), frames, {"fps": CREST_FRAMES / CREST_PERIOD}))
    clips += [("rays8", [rays(8)], one), ("rays10", [rays(10)], one), ("ring", [ring()], one), ("orb", [orb()], one),
              ("sparkle", [four_star(0.22 * 64.0)], one), ("star4", [four_star(40.0)], one), ("leaf", [falling_leaf()], one),
              ("egg", [egg()], one), ("egg_spots", [egg_spots()], one), ("egg_shine", [egg_shine()], one),
              ("egg_crack", egg_cracks(), one)]  # fps 1: the game asks for frame k at time k + 0.5
    return clips


# ============================================================================ the sheets
def sheets():
    """[(name, frame w, frame h, pivot, folder, clips, columns)] (world_fx.sheets)."""
    out = []
    for sid, frames, period, spin in SPECIES:
        out.append(("companion_" + sid, F, F, [80, 80], "sprites/companions", species_clips(sid, frames, period, spin),
                    max(3, frames, spin)))
    out.append(("companion_parts", F, F, [80, 80], "sprites/companions", parts_clips(), 12))
    return out


def manifest():
    """{sheet: (folder, w, h, pivot, [(clip, frames)], looping clips)} for validate.py, without drawing."""
    out = {}
    for sid, frames, period, spin in SPECIES:
        clips = [("glow", frames), ("core", frames), ("ink", frames)] + ([("spin", spin)] if spin else [])
        clips += [(name, n) for name, n, _draw in EXTRAS.get(sid, [])]
        out["companion_" + sid] = ("sprites/companions", F, F, [80, 80], clips, {c for c, _ in clips})
    parts = [("eyes_%s%s" % (m, b), 1) for b in ("", "_big") for m in ("open", "shut", "happy", "sad")]
    parts += [("glint", 1), ("glint_big", 1), ("cheeks", 1), ("mouth_idle", 1), ("mouth_smile", 1), ("mouth_sad", 1)]
    parts += [("%s%d" % (k, n), CREST_FRAMES) for k in ("crest", "leaves") for n in (2, 3, 5)]
    parts += [("rays8", 1), ("rays10", 1), ("ring", 1), ("orb", 1), ("sparkle", 1), ("star4", 1), ("leaf", 1), ("egg", 1),
              ("egg_spots", 1), ("egg_shine", 1), ("egg_crack", 5)]
    out["companion_parts"] = ("sprites/companions", F, F, [80, 80], parts, {c for c, _ in parts})
    return out
