"""Outremonde bestiary: the shared drawing kit and the sheet builder, one creature per script.

Run from the repository root:

    python3 tools/assetgen/characters/outremonde_<id>.py              x1: assets/sprites/enemies/<id>.png
                                                                      and assets/animations/<id>.json
        --assets DIR          the same two files under DIR instead of assets/ (a trial run)
        --scale 4 --out DIR   ONLY DIR/sprites/enemies/<id>.png, 4 times finer (or 2): the same drawing rendered
                              finer, checked against the x1; no JSON, never under assets/
        --contact FILE.png    also an enlarged contact sheet on the world's background: each clip's name and
                              frame count, the collision box and its ground line under the drawing
    python3 tools/assetgen/characters/outremonde_sheets.py [the same options] [id ...]
                              every creature (all the outremonde_*.py of this folder), or the ids given

A creature script, complete (copy it, change the drawing):

    \"\"\"Outremonde, les Racines suspendues: the Pousse (24x24, box 12x12), a sprout of bark that bites.\"\"\"
    from outremonde_common import *  # noqa: F401,F403

    P = PAL["racines"]


    class PPose(Pose):
        DEFAULTS = dict(dx=0.0, dy=0.0, tilt=0.0, b=0.0, step=None, glow=0.0, eye=1.0)


    class Pousse:
        ID = "pousse"            # sprites/enemies/pousse.png, animations/pousse.json
        W, H = 24, 24            # the frame
        BOX = (6, 12, 18, 24)    # the collision box in the frame (x0, y0, x1, y1): pivot = [(x0 + x1) // 2, y1]

        def draw(self, p):       # one frame, facing right, everything on the canvas
            cv = TCanvas(self.W, self.H, rot=p.tilt, center=(12, 22), offset=(p.dx, p.dy))
            for k, x in enumerate((9.5, 14.5)):
                gx, gy = gait(p.step, k * PI, 1.5, 1.5)
                leg(cv, (x, 19.5), (x + gx, 23.2 + gy), P.far(P.bark), r=0.8)
            body = blob(cv, [((12, 16 - p.b), 5.2, 4.6 + 0.4 * p.b, 0.0)], P.bark)
            moss(cv, body, P.moss, depth=2.0)
            leaf(cv, (11, 12.5 - p.b), -1.9 + 0.25 * p.b, 6.0, 1.7, P.leaf)
            heart(cv, (10.5, 18 - p.b), 1.5, P.sap, pulse=p.glow)
            eye(cv, (15, 15 - p.b), 1.0, P.eye, open=p.eye, lid=P.bark)
            return finish(cv)

        def clips(self):         # the rows of the sheet, in order
            F = lambda **kw: self.draw(PPose(**kw))  # noqa: E731
            fall = [F(tilt=0.6 * k, dy=1.5 * k, eye=0.0, glow=1 - k) for k in (0.5, 1.0)]
            return [
                clip("idle", [F(b=breath(i, 6), glow=breath(i, 6), eye=blink(i, 6)) for i in range(6)], fps=6),
                clip("walk", [F(step=TAU * i / 6, b=breath(i, 3), glow=0.4) for i in range(6)], fps=10,
                     events=[(0, "footstep"), (3, "footstep")]),
                clip("telegraph", [F(dx=-1.5 * windup(i, 4), tilt=-0.2 * windup(i, 4), glow=windup(i, 4), eye=0.5)
                                   for i in range(4)], durations=holds(4)),
                clip("attack", [F(dx=2.5 * strike(i, 4), tilt=0.15 * strike(i, 4), glow=1.0, eye=0.5)
                                for i in range(4)], durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "hit")]),
                clip("hurt", [flash(F(dx=-1.5, tilt=-0.2, eye=0.0)), F(dx=-0.5, tilt=-0.1, eye=0.5)],
                     durations=[0.08, 0.14]),
                clip("death", [flash(F(tilt=-0.2, eye=0.0))] + fall + spore_death(fall[-1], 4, P.sap),
                     durations=holds(7, 0.08, 0.14)),
            ]


    emit(Pousse, __name__)

The kit (coordinates are frame pixels, x right, y down, light from the top left; draw back to front):

* Palettes: `P = PAL["racines"]`, five tones each, nothing but the colours of the region's style sheet: `P.bark`
  (c49a6c .. 2b1d1a), `P.bark_dark` (96704c .., the seeds' kernels), `P.root` (pale wood e9e2c4 over the bark),
  `P.seed` (pale wood and lichen), `P.moss` (lichen cfe8c0 over the light leaf), `P.leaf` (b9f5a8 .. 143d2c),
  `P.shroom` (the pink as a solid matter), `P.thorn` (deep pink), `P.fang` (teeth); the lights (emissive, no outline;
  tones 0 to 3 are the sheet's four): `P.sap` (amber, light ffc24a), `P.sap_green` (mint), `P.spore` (pink, light
  ff7cc0), `P.eye` (fff2b0, outlined; pupils and dark strokes: `DARK`).  `P.far(m)`: one tone darker (far limbs,
  back layers); `P.solid(m)`: a light with an outline (a bulb, a fruit); `P.bare(m)`: without outline (filaments,
  a samara's membrane, a bubble).  `T[k]` is the `flat=` value of tone k (0 lightest .. 4 darkest).  A new region
  adds its entry to `REGIONS`, same keys.
* Canvas: `TCanvas(W, H, rot=, center=, offset=, scale=)` and its `tellipse/tdisc/tcapsule/tchain/tpoly/tline`
  (raster.py); `cv.part()` before each piece of your own (the inner contour between pieces); `finish(cv)` renders.
* Pieces: `blob` (one volume), `layers` (plates of bark, each over the last), `root_pts` + `root` (a tapered root that
  curls and waves), `leaf`, `thorn`, `cap` (mushroom), `samara` (winged seed), `eye` (open 1 / half-closed 0.5 /
  closed 0), `heart` (THE light of the creature: `pulse` 0 at rest .. 1 flaring, -0.5 dull, -1 out), `vein` (a line
  of sap), `moss` (laid on what a piece returned), `leg`, `leaf_wing`, `membrane_wing`, `spores` (drifting motes, fixed pattern).
* Animation: `breath(i, n)` 0..1..0, `sway(i, n)` -1..1, `windup(i, n)` 0 -> 1 (telegraph), `strike(i, n, hit)`
  -1 -> +1 at the hit -> 0 (attack), `blink(i, n)`, `gait(step, phase)` (a foot), `holds(n)` (durations), `flash`
  (hurt), `spore_death(last_frame, n, P.sap)` (the death), `shift` (whole frame pixels).
* Sheet: `clip(name, frames, fps= | durations=, events=[(frame, name)])`; `idle`, `hurt` and `death` are required,
  the usual set is idle 4-6, walk (ground) or move (flying) 6, telegraph 3-6, attack 4-5, hurt 2, death 6-8.
  Events: `footstep` (played by the game), `hit` or `fire` on the frame of the blow, `impact`, `sfx:<sound>`.

For the x4 to be the same drawing: draw on the canvas only.  Never effects.py, boss_a_common.shake / motes / ring,
drakonys_common.motes, raster.put / shift / paste with pixel numbers, `img[y, x]`, nor a random draw per pixel.
Deterministic: no random without a fixed seed.

    python3 tools/assetgen/characters/outremonde_common.py     the self-check (builds the example above in memory)
"""
import argparse
import math
import os
import re
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
for _d in (HERE, os.path.dirname(HERE)):  # this folder, and tools/assetgen for `common`
    if _d not in sys.path:
        sys.path.insert(0, _d)

import numpy as np  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402

import raster  # noqa: E402
import sheet as sheet_mod  # noqa: E402
from boss_a_common import bezier, mat  # noqa: E402,F401  (bezier: re-exported)
from boss_c_common import Pose  # noqa: E402,F401
from common.palette import OUTLINE, hex_rgba  # noqa: E402
from drakonys_common import fin, frame, lerp2, polar, spike, wave  # noqa: E402,F401
from raster import LABELS, Canvas, TCanvas, downsample, flip_h, ik2, paste, smooth  # noqa: E402,F401
from sheet import Sheet  # noqa: E402

PI = math.pi
TAU = 2 * PI
BG = hex_rgba("#07110f")  # the background of the Outremonde: what every creature is read against

# ------------------------------------------------------------------ palettes (light -> dark, five tones)
TH = [0.84, 0.64, 0.44, 0.24]         # the thresholds of every material here: a lit ball shows mostly tones 0 to 2
T = (0.92, 0.74, 0.54, 0.34, 0.12)    # `flat=T[k]`: exactly tone k of any material here
LIGHTS = ("sap", "sap_green", "spore", "eye")  # emissive: never darkened by an inner contour

REGIONS = {
    # Les Racines suspendues, « la forêt lente »: a forest hanging from a cave's ceiling. Nothing but the colours of the
    # region's style sheet (its ramps, completed to five tones with its own colours; the lights' tones 0 to 3 are its four).
    "racines": dict(
        bark=["#c49a6c", "#96704c", "#6e4b36", "#4a3228", "#2b1d1a"],
        bark_dark=["#96704c", "#6e4b36", "#4a3228", "#2b1d1a", "#0b0f1e"],
        root=["#e9e2c4", "#c49a6c", "#96704c", "#6e4b36", "#4a3228"],
        seed=["#e9e2c4", "#cfe8c0", "#c49a6c", "#96704c", "#6e4b36"],
        moss=["#cfe8c0", "#b9f5a8", "#6fd58a", "#2f9a5c", "#1f6b45"],
        leaf=["#b9f5a8", "#6fd58a", "#2f9a5c", "#1f6b45", "#143d2c"],
        shroom=["#ffe0f2", "#ff7cc0", "#c2408c", "#6e1f52", "#2b1d1a"],
        thorn=["#ff7cc0", "#c2408c", "#6e1f52", "#2b1d1a", "#0b0f1e"],
        fang=["#eafff4", "#e9e2c4", "#c49a6c", "#96704c", "#6e4b36"],
        sap=["#fff2b0", "#ffc24a", "#e08a2c", "#8a4a1c", "#4a3228"],
        sap_green=["#eafff4", "#7cf0a8", "#2fb98a", "#1f6b45", "#143d2c"],
        spore=["#ffe0f2", "#ff7cc0", "#c2408c", "#6e1f52", "#2b1d1a"],
        eye=["#eafff4", "#fff2b0", "#ffc24a", "#e08a2c", "#8a4a1c"]),
}

DARK = mat("om_dark", ["#2b1d1a", "#0b0f1e"], th=[0.5])  # pupils, closed eyes, a mouth: flat=T[0] / T[4] picks one


class Pal:
    """The materials of a region, by name (`P.bark` ...); `hex` keeps the colours."""

    def __init__(self, key):
        self.key, self.hex = key, REGIONS[key]
        self._twins = {}
        for k, hs in self.hex.items():
            assert len(hs) == 5, (key, k)
            setattr(self, k, mat("om_%s_%s" % (key, k), hs, emissive=k in LIGHTS,
                                 outline=None if k in LIGHTS and k != "eye" else OUTLINE, th=TH))

    def _twin(self, m, kind, make):
        if (id(m), kind) not in self._twins:
            self._twins[(id(m), kind)] = make()
        return self._twins[(id(m), kind)]

    def far(self, m):
        """`m` one tone darker (its deepest tone becomes the outline's colour): the far limbs, the layers at the back."""
        return self._twin(m, "far", lambda: raster.Mat(m.ramp[1:] + [OUTLINE], outline=m.outline, emissive=m.emissive,
                                                        thresholds=TH, name=m.name + "_far"))

    def bare(self, m):
        """`m` without the outline: the style sheet's three exceptions (the filaments of a pappus, the membrane of a
        samara's blade, a bubble of sap), and anything laid on the silhouette's edge that must not thicken it."""
        return self._twin(m, "bare", lambda: raster.Mat(m.ramp, outline=None, emissive=m.emissive,
                                                        thresholds=TH, name=m.name + "_bare"))

    def solid(self, m):
        """The light `m` with the game's outline: a bulb, a fruit, a lantern on the silhouette."""
        return self._twin(m, "solid", lambda: raster.Mat(m.ramp, outline=OUTLINE, emissive=m.emissive,
                                                          thresholds=TH, name=m.name + "_solid"))


PAL = {k: Pal(k) for k in REGIONS}


# ------------------------------------------------------------------ pieces
def finish(cv, line=1):
    """Renders the canvas. The inner contours between pieces darken by `line` tones: 1 for the small frames (two
    blur them), 2 from about 64 pixels up."""
    for pid in cv.part_line:
        cv.part_line[pid] = min(cv.part_line[pid], line)
    return cv.render()


def _px(v):
    return int(math.floor(v + 0.5))  # round() is banker's: a centre on .5 would jump between frames


def _snap(q, d):
    """The centre of a disc `d` pixels across nearest to `q`: a pixel's centre if `d` is odd, a corner if even."""
    return (math.floor(q[0]) + 0.5, math.floor(q[1]) + 0.5) if d % 2 else (float(_px(q[0])), float(_px(q[1])))


def _dot(cv, q, r, m, tone, **kw):
    """A pixel-true disc at the frame point `q` (already through `cv.T`): `round(2r)` pixels across, its centre
    snapped so that it stays symmetrical and never falls between pixels; the same disc, smooth, at xK."""
    d = max(1, _px(2 * r))
    return cv.disc(_snap(q, d), 0.56 if d == 1 else d / 2.0, m, flat=T[tone], **kw)


def blob(cv, ells, m):
    """One volume (a torso, a head): the union of ellipses (centre, rx, ry, angle), a single piece. Returns its
    mask (for `moss`)."""
    cv.part()
    for (c, rx, ry, a) in ells:
        cv.tellipse(c, rx, ry, m, ang=a)
    return cv.pid == cv.cur


def layers(cv, ells, m):
    """Plates of bark in layers: each ellipse (centre, rx, ry, angle) its own piece, over the previous one (an
    inner contour between them). Returns the mask of the last one."""
    mask = None
    for (c, rx, ry, a) in ells:
        cv.part()
        mask = cv.tellipse(c, rx, ry, m, ang=a)
    return mask


def root_pts(base, ang, ln, n=6, curl=0.0, sway=0.0, phase=0.0):
    """The points of a root or a tentacle: from `base` towards `ang`, `ln` long, turning by `curl` radians in all
    (more near the tip), waved by `sway` pixels at the tip (a wave running to the tip: phase = TAU * i / n)."""
    pts, (x, y) = [base], base
    for i in range(n):
        a = ang + curl * ((i + 1) / n) ** 1.5
        x, y = x + math.cos(a) * ln / n, y + math.sin(a) * ln / n
        pts.append((x, y))
    return wave(pts, sway, phase) if sway else pts


def root(cv, pts, r0, m, r1=0.6):
    """A tapered root along `pts` (root_pts, bezier, your own), `r0` thick at the base, `r1` at the tip. Returns
    its mask."""
    n = len(pts) - 1
    cv.part()
    return cv.tchain(pts, [r1 + (r0 - r1) * (1 - i / n) ** 0.8 for i in range(n + 1)], m)


def leaf(cv, base, ang, ln, wd, m, vein=True, curl=0.0):
    """A pointed leaf from `base` towards `ang` (`wd` = half width, 1 at least), its midrib one dark line.
    Returns the tip."""
    c, s = math.cos(ang), math.sin(ang)

    def at(u, v):
        v += curl * (u / ln) ** 2 * ln * 0.3
        return (base[0] + c * u - s * v, base[1] + s * u + c * v)
    top, bot = [], []
    for i in range(1, 6):
        t = i / 6
        w = wd * math.sin(PI * t ** 0.8) * (1.0 - 0.15 * t)
        top.append(at(ln * t, -w))
        bot.append(at(ln * t, w))
    cv.part()
    cv.tpoly([at(0, 0)] + top + [at(ln, 0)] + bot[::-1], m, bevel=1.2, base=0.6)
    if vein and ln >= 5:
        cv.tline(at(0.5, 0), at(ln * 0.8, 0), m, inten=T[3], decal=True)
    return at(ln, 0)


def thorn(cv, base, ang, ln, hw, m, curve=0.35):
    """A curved thorn, fang or claw (`hw` = half width at the base). Returns the tip."""
    cv.part()
    return spike(cv, base, ang, ln, hw, m, curve=curve)


def cap(cv, c, rx, ry, m, ang=0.0, spots=(), spot_m=None, gills=None):
    """A mushroom cap: a dome on its base line through `c`, `rx` wide each side, `ry` high, tilted by `ang`.
    `spots`: [(u, v, r)] in the dome (u -1..1 along the base, v 0..1 upwards) of `spot_m`; `gills`: the material
    of the underside showing below the base. Returns the dome's mask."""
    q, a = cv.T(c), ang + cv.t_rot
    ca, sa = math.cos(a), math.sin(a)
    rx, ry = rx * abs(cv.t_s[0]), ry * abs(cv.t_s[1])
    if gills is not None:
        cv.part()
        cv.ellipse(q, rx * 0.88, max(0.8, ry * 0.3), gills, ang=a, flat=T[2])
    cv.part()
    mask = cv.ellipse(q, rx, ry, m, ang=a, within=lambda px, py: (py - q[1]) * ca - (px - q[0]) * sa <= 0.0)
    for (u, v, r) in spots:
        _dot(cv, (q[0] + u * rx * ca + v * ry * sa, q[1] + u * rx * sa - v * ry * ca), r, spot_m or m, 0,
             decal=True, clip=mask)
    return mask


def samara(cv, c, ang, ln, m, wing=None, turn=1.0):
    """A winged seed: the seed at `c`, its blade `ln` long towards `ang`; `turn` (-1..1, the cosine of its spin)
    narrows the blade as a falling seed twirls; `wing`: the blade's material (the seed's by default)."""
    at = frame(c, ang)
    w = ln * 0.32 * max(0.3, abs(turn))
    cv.part()
    cv.tpoly([at(0, -0.6), at(ln * 0.45, -w), at(ln * 0.9, -w * 0.8), at(ln, 0), at(ln * 0.7, w * 0.4), at(0, 0.6)],
             wing or m, bevel=1.0, base=0.72)
    cv.tline(at(0.5, 0.1), at(ln * 0.85, w * 0.15), m, inten=T[3], decal=True)
    cv.part()
    cv.tellipse(c, max(1.0, ln * 0.22), max(0.9, ln * 0.17), m, ang=ang)


def eye(cv, c, r, m, open=1.0, look=(1.0, 0.0), lid=None, frown=0.0):
    """A frank eye, pixel-true: `round(2r)` pixels across (r = 1: 2x2, 1.5: 3x3, 2 and more: round), never tilted
    nor squashed. The iris is the light `m`, the dark pupil goes towards `look` (-1..1 each way), a glint from 3
    pixels. `open`: 1 open, 0.5 half-closed (the lid, a body material, comes down), 0 closed (a dark line);
    `frown` > 0 slants the lid down towards the front: an angry eye."""
    d = max(2, _px(2 * r))
    R = d / 2.0
    cx, cy = _snap(cv.T(c), d)
    cv.part(line=False)
    if lid is not None and (open < 1.0 or frown):
        cv.disc((cx, cy), R, lid, flat=T[3])
    if open < 0.25:
        y = cy if d % 2 else cy + 0.5
        cv.capsule((cx - R + 0.5, y), (cx + R - 0.5, y), 0.5, 0.5, DARK, flat=0.3)
        return

    def shown(px, py):  # below the lid
        return py - (cy - R) >= (1.0 - open) * d + frown * (px - cx)
    cv.disc((cx, cy), R, m, flat=T[1] if d < 4 else T[2], within=shown)
    if d >= 4:  # a darker rim at the bottom right
        cv.disc((cx - 0.5, cy - 0.5), R - 0.5, m, flat=T[1], within=shown)
    pd = max(1, _px(d * 0.4))
    k = (d - pd) / 2.0
    _dot(cv, (cx + look[0] * k, cy + look[1] * k), pd / 2.0, DARK, 4, within=shown)
    if d >= 3 and open >= 0.75:
        _dot(cv, (cx - R * 0.45, cy - R * 0.45), 0.5, m, 0, within=shown)


def heart(cv, c, r, m, pulse=0.0, decal=True, halo=True):
    """THE light of the creature, always its brightest pixels: a core of sap about `r` in radius, in frank bands.
    `pulse`: 0 at rest (the colour, tone 1, with a bright middle); up to 1 it brightens (0.5: all bright, the lighter
    frame of an idle: `breath(i, n)`) then flares (1: one pixel bigger all round, white inside, a wider halo: a
    telegraph, `windup(i, n)`); below 0 it goes out (-0.5 dull, tone 2: a hurt; -1 out, tone 3: from the 2nd or 3rd
    frame of a death). `halo`: a ring one or two tones deeper around the core (False: the bare pearl). decal=True: a
    glow under the bark, only over what is already drawn; False: a bulb of its own (`P.solid(m)` for an outline)."""
    d = max(1, _px(2 * cv._r(r)))
    q = _snap(cv.T(c), d)
    lv = _px(2 * max(-1.0, min(1.0, pulse)))  # -2 out, -1 dull, 0 at rest, 1 bright, 2 flaring
    hw = max(1, _px(d * 0.2))  # the halo's width
    R = d / 2.0 + (lv == 2)
    cv.part(line=False)

    def ring(rad, tone, at=q):
        if rad >= 0.5:
            cv.disc(at, 0.56 if rad == 0.5 else rad, m, flat=T[tone], decal=decal)
    if halo and lv == 2:
        ring(R + 2 * hw, 3)
    if halo and lv > -2:
        ring(R + hw, 2 if lv > 0 else 3)
    ring(R, {-2: 3, -1: 2, 0: 1, 1: 0, 2: 1}[lv])
    if lv == 2 or (lv == 0 and d >= 3):
        ring(R - 1, 0)
    elif lv == 0 and d == 2:  # a pearl of 2x2: its top left pixel
        ring(0.5, 0, (q[0] - 0.5, q[1] - 0.5))


def vein(cv, pts, m, tone=2):
    """A line of sap along `pts`, over what is already drawn (from the heart out to the limbs, the leaves)."""
    for a, b in zip(pts[:-1], pts[1:]):
        cv.tline(a, b, m, inten=T[tone], decal=True)


def moss(cv, mask, m, depth=2.0, cover=0.5, phase=0.0, bias=0.06):
    """Moss laid on a volume: the top `depth` pixels of `mask` (what the piece just drawn returned), over the upper
    `cover` of its height, the lower edge scalloped, shaded by the volume under it. Call it right after its volume."""
    if mask is None or not mask.any():
        return mask
    rows = np.arange(mask.shape[0])[:, None]
    top = np.where(mask.any(0), mask.argmax(0), mask.shape[0])[None, :]
    y0, y1 = top.min(), np.nonzero(mask.any(1))[0].max() + 1
    x = (np.arange(mask.shape[1])[None, :] + 0.5) / cv.R
    edge = depth * (0.74 + 0.26 * np.sin(x * 2.3 + phase) * np.cos(x * 0.9 + 2.0 * phase))
    sel = mask & ((rows - top) / cv.R < edge) & (top - y0 < cover * (y1 - y0))
    return cv.put(sel, cv.inten, m, bias, decal=True)


def leg(cv, hip, foot, m, r=0.9, bend=1.0, toe=1.2, l1=None, l2=None):
    """A small two-jointed leg from `hip` down to `foot` (`bend` +1: the knee forward, -1: backward), a toe
    `toe` long pointing forward (0: none). Returns the knee."""
    d = math.hypot(foot[0] - hip[0], foot[1] - hip[1])
    knee = ik2(hip, foot, l1 or d * 0.62, l2 or d * 0.62, bend)
    cv.part()
    cv.tcapsule(hip, knee, r, r * 0.9, m)
    cv.tcapsule(knee, foot, r * 0.9, r * 0.8, m)
    if toe:
        cv.tcapsule(foot, (foot[0] + toe, foot[1]), r * 0.8, r * 0.7, m)
    return knee


def leaf_wing(cv, sh, ang, ln, m, n=3, spread=0.9, rows=2, m2=None, wd=None):
    """A wing of leaves in layers, fanned from the shoulder `sh`: the leading leaf (`ln` long) towards `ang`, `n`
    leaves in all, shorter and shorter over `spread` radians behind it (negative: the other way), then `rows` - 1
    shorter rows on top (of `m2`). Flap by moving `ang` and `spread`. Returns the tips of the long row."""
    wd = wd or ln * 0.2
    tips = []
    for row in range(rows):
        for k in reversed(range(max(1, n - row))):  # the trailing leaf first, the leading one on top
            f = (k + 0.5 * row) / max(1, n - 1)
            tip = leaf(cv, sh, ang - spread * f, ln * (1.0 - 0.42 * row) * (1.0 - 0.16 * k), wd * (1.0 - 0.1 * k),
                       m if row == 0 else (m2 or m), vein=row == 0)
            if row == 0:
                tips.insert(0, tip)
    return tips


def membrane_wing(cv, sh, ang, ln, m, rib=None, n=3, spread=1.0, scallop=0.3):
    """A membrane wing (a bat's, a dry leaf's): `n` ribs fanned from `sh`, the first (`ln` long) towards `ang`, the
    others over `spread` radians behind it, a scalloped membrane of `m` between them. Returns the rib tips."""
    tips = [polar(sh, ang - spread * k / max(1, n - 1), ln * (1.0 - 0.14 * k)) for k in range(n)]
    fin(cv, sh, polar(sh, ang - spread - 0.5, ln * 0.25), tips, m, rib or m, scallop=scallop)
    cv.part()
    cv.tcapsule(sh, tips[0], 0.9, 0.6, rib or m)
    return tips


def spores(cv, c, t, m, n=5, r=7.0, rise=7.0, seed=1, size=0.5):
    """Spores drifting up around `c`: `n` motes on a fixed pattern (`seed`), spread `r` pixels each side, each
    rising `rise` pixels while it sways and fades; a loop of period 1 in `t` (t = i / frames). Drawn first they
    stay behind the body, last they float in front."""
    rng = np.random.default_rng(seed)
    cv.part(line=False)
    for x0, ph, sw in rng.random((n, 3)):
        u = (t + ph) % 1.0
        _dot(cv, cv.T((c[0] + (2 * x0 - 1) * r + (0.5 + sw) * math.sin(TAU * (u + ph)), c[1] - rise * u)), size, m,
             min(3, int(u * 4)))


# ------------------------------------------------------------------ animation
def breath(i, n):
    """0 -> 1 -> 0 over a loop of `n` frames (a breath, a pulse, a bob)."""
    return 0.5 - 0.5 * math.cos(TAU * i / n)


def sway(i, n, phase=0.0):
    """-1..1 over a loop of `n` frames (a sway, a wave: `phase` in turns shifts it)."""
    return math.sin(TAU * (i / n + phase))


def windup(i, n):
    """The anticipation of a telegraph of `n` frames: 0 -> 1, eased (frame 0 has already moved)."""
    return smooth((i + 1) / n)


def strike(i, n, hit=1):
    """The blow of an attack of `n` frames: from -1 (wound up, where `windup` ended) through +1 at frame `hit`
    (put the `hit` / `fire` event there), then back towards 0."""
    if i < hit:
        return -1.0 + 2.0 * (i + 1) / (hit + 1)
    return 1.0 - smooth((i - hit) / (n - hit))


def blink(i, n, at=-2):
    """The eye's `open` over an idle of `n` frames: closed on one frame (`at`), open on the others."""
    return 0.0 if i == at % n else 1.0


def gait(step, phase=0.0, stride=2.0, lift=1.5):
    """Where a walking foot is, (dx, dy) from its rest: `step` = TAU * i / n (None: standing), `phase` shifts the
    leg (PI for the opposite one). It touches the ground in front when step + phase = PI: `footstep` there."""
    if step is None:
        return 0.0, 0.0
    return -stride * math.cos(step + phase), -lift * max(0.0, math.sin(step + phase))


def holds(n, first=0.1, last=0.2):
    """The durations of `n` frames that slow down, from `first` to `last` seconds (a telegraph, a death)."""
    return [round(first + (last - first) * (i / max(1, n - 1)) ** 2, 3) for i in range(n)]


def flash(img, amount=0.6, color=(255, 255, 255)):
    """The frame lit towards `color` (a hurt flash), the outline kept dark. At any scale."""
    if LABELS.on:  # hitparts.py reads the parts in the colours: only the shape may change
        return img.copy()
    rgb = img[..., :3].astype(np.float32)
    k = amount * np.clip(np.abs(rgb - np.array(OUTLINE[:3], np.float32)).max(-1) / 48.0, 0, 1) * (img[..., 3] > 0)
    k = k[..., None]
    out = img.copy()
    out[..., :3] = np.clip(rgb * (1 - k) + np.array(color[:3], np.float32) * k + 0.5, 0, 255)
    return out


def shift(img, dx, dy):
    """The frame moved by whole frame pixels (prefer the canvas's `offset`: it also takes fractions)."""
    return raster.shift(img, int(round(dx * Canvas.SCALE)), int(round(dy * Canvas.SCALE)))


def dissolve(img, t, m, seed=1, rise=8.0, count=28, life=0.45):
    """The death in spores, one frame: at `t` (0..1) the frame crumbles from the top, the same draw at every `t`
    and every scale, while spores of the light `m` rise from where it crumbled. Never empty: spores linger."""
    s = Canvas.SCALE
    H, W = img.shape[0] // s, img.shape[1] // s
    solid = img[..., 3] >= 128
    ys = np.nonzero(solid.any(1))[0]
    if not len(ys):
        return img.copy()
    rng = np.random.default_rng(seed)
    y0, y1 = _px(ys.min() / s), _px((ys.max() + 1) / s)  # whole pixels: the same bounds as the x1
    order = np.clip((np.arange(H)[:, None] + 0.5 - y0) / max(1.0, y1 - y0), 0, 1)
    thr = (0.08 + 0.72 * (0.45 * rng.random((H, W)) + 0.55 * order)).astype(np.float32)  # when each pixel goes
    out = flash(img, 0.45 * t, m.ramp[2])
    if s == 1:
        out[thr <= t] = 0
    else:  # finer: the same draw read between the pixel centres, the holes' edges soft
        fine = np.asarray(Image.fromarray(thr).resize((W * s, H * s), Image.BILINEAR))
        out[..., 3] = np.round(out[..., 3] * np.clip((fine - t) * 24.0 + 0.5, 0, 1)).astype(np.uint8)
    cv = Canvas(W, H)
    cv.part(line=False)
    born = 0
    for u, v, w in rng.random((count * 16, 3)):  # the first `count` draws well inside the drawing (so at every scale)
        x, y = 1 + int(u * (W - 2)), 1 + int(v * (H - 2))
        if born == count or not all(solid[int((y + 0.5 + b) * s), int((x + 0.5 + a) * s)]
                                    for a, b in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1))):
            continue
        born += 1
        age = (t - float(thr[y, x])) / life
        if 0.0 <= age < 1.0:
            _dot(cv, (x + 0.5 + (2 * w - 1) * 3.0 * age, y + 0.5 - rise * age * (0.6 + 0.8 * w)), 0.5, m,
                 min(3, int(age * 4)))
    out = paste(out, cv.render(outline=False), 0, 0)
    if not out[..., 3].any():  # a boss's hit parts need a drawing on every frame
        _dot(cv, (W / 2.0, (y0 + y1) / 2.0), 0.5, m, 3)
        out = cv.render(outline=False)
    return out


def spore_death(img, n, m, seed=1, **kw):
    """The end of a death clip: `n` frames in which the frame `img` (the creature collapsed) crumbles into
    spores of the light `m`."""
    return [dissolve(img, (k + 1) / n, m, seed, **kw) for k in range(n)]


# ------------------------------------------------------------------ the sheet of a creature
LOOPS = {"idle", "walk", "move", "run", "fly", "swim", "climb", "special"}  # the clips that loop unless told
EVENTS = ("footstep", "hit", "fire", "impact")  # and "sfx:<sound>" (docs/ASSET_SPEC.md section 2)
MAX_SIDE, MAX_PIXELS, MAX_BYTES = 16384, 67108864, 16 * 1024 * 1024  # an xK texture (docs/ASSET_SPEC.md section 22)
LIKENESS = 0.8  # below, an xK frame is reported as another drawing than its x1
REGISTRY = {}  # id -> creature class (emit)


def fail(msg):
    raise SystemExit("outremonde: " + msg)


def clip(name, frames, fps=None, durations=None, loop=None, next=None, events=None):
    """One row of the sheet. Give `fps` (a loop) or `durations` (seconds per frame); `loop` defaults to the
    clip's kind (idle, walk, move ... loop; telegraph, attack, hurt, death do not)."""
    return name, list(frames), dict(fps=fps, durations=durations, loop=name in LOOPS if loop is None else loop,
                                    next=next, events=events)


def make(cls):
    """The Sheet of a creature class at the current Canvas.SCALE, its contract checked."""
    c, eid = cls(), cls.ID
    fw, fh, (x0, y0, x1, y1) = c.W, c.H, c.BOX
    if not (0 <= x0 < x1 <= fw and 0 <= y0 < y1 <= fh):
        fail("%s: BOX %s must lie inside the %dx%d frame" % (eid, tuple(c.BOX), fw, fh))
    sh = Sheet("sprites/enemies/%s.png" % eid, fw, fh, [(x0 + x1) // 2, y1])
    k = Sheet.SCALE
    for name, frames, kw in c.clips():
        if not frames:
            fail("%s: the clip %s has no frame" % (eid, name))
        for i, f in enumerate(frames):
            if f.shape != (fh * k, fw * k, 4):
                fail("%s: %s frame %d is %dx%d, expected %dx%d (the %dx%d frame x%d): a frame made outside "
                     "the canvas ignores the scale" % (eid, name, i, f.shape[1], f.shape[0], fw * k, fh * k, fw, fh, k))
        if kw["durations"] is not None and len(kw["durations"]) != len(frames):
            fail("%s: %s has %d frames but %d durations" % (eid, name, len(frames), len(kw["durations"])))
        for f, ev in kw["events"] or ():
            if not 0 <= f < len(frames) or not (ev in EVENTS or ev.startswith("sfx:")):
                fail("%s: %s: event %r on frame %s (allowed: %s, sfx:<sound>, on a frame of the clip)"
                     % (eid, name, ev, f, ", ".join(EVENTS)))
        sh.add(name, frames, **kw)
    names = [r[0] for r in sh.rows]
    lacking = [n for n in ("idle", "hurt", "death") if n not in names]
    if lacking or len(set(names)) != len(names):
        fail("%s: clips %s: %s" % (eid, names, "missing " + ", ".join(lacking) if lacking else "a name twice"))
    return sh


def contact(img, sh, box, k, path):
    """The contact sheet of a built sheet (`img`, the image of the sheet `sh`, `k` times finer than its frame
    size): every clip enlarged on the world's background, its name and frame count, the collision box's corners and
    ground line under the drawing."""
    fw, fh = sh.fw, sh.fh
    z = max(2, min(8, 192 // max(fw, fh)))
    z = max(k, z - z % k)  # whole texels of the fine image
    labels = ["%s (%d)" % (name, len(frames)) for name, frames, _ in sh.rows]
    probe = ImageDraw.Draw(Image.new("RGBA", (1, 1)))
    lab_w = int(max(probe.textlength(s) for s in labels)) + 12
    cols = max(len(frames) for _, frames, _ in sh.rows)
    tw, th = fw * z, fh * z
    out = Image.new("RGBA", (lab_w + cols * (tw + 2), len(labels) * (th + 2)), BG)
    d = ImageDraw.Draw(out)
    x0, y0, x1, y1 = [v * z for v in box]
    mark, t = (38, 74, 62, 255), max(2, z // 2)
    for r, (name, frames, _) in enumerate(sh.rows):
        oy = r * (th + 2)
        for c in range(len(frames)):
            ox = lab_w + c * (tw + 2)
            d.rectangle([ox, oy, ox + tw - 1, oy + th - 1], fill=(11, 26, 23, 255) if (r + c) % 2 else BG)
            d.line([ox, oy + y1, ox + tw - 1, oy + y1], fill=mark)  # the ground
            for cx, sx in ((x0, 1), (x1 - 1, -1)):  # the box's corners
                for cy, sy in ((y0, 1), (y1 - 1, -1)):
                    d.line([ox + cx, oy + cy, ox + cx + sx * t, oy + cy], fill=mark)
                    d.line([ox + cx, oy + cy, ox + cx, oy + cy + sy * t], fill=mark)
            tile = Image.fromarray(np.ascontiguousarray(img[r * fh * k:(r + 1) * fh * k, c * fw * k:(c + 1) * fw * k]))
            tile = tile.resize((tw, th), Image.NEAREST)
            out.alpha_composite(tile, (ox, oy))
        d.text((6, oy + 4), labels[r], fill=(200, 226, 212, 255))
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    out.save(path)
    return path


def _likeness(a, b, k):
    """How much the xK frame `b`, brought back to x1, covers the same pixels as the x1 frame `a` (0..1)."""
    a, b = a[..., 3] > 127, downsample(b, k)[..., 3] > 127
    return float((a & b).sum()) / max(1, int((a | b).sum()))


def build(ids=None, scale=1, out=None, assets=None, contact_to=None):
    """Builds the registered creatures (all, or `ids`) and returns the paths written. scale 1: the sheet and its
    JSON under `assets` (the game's assets/ by default). scale 2 or 4: only `out`/sprites/enemies/<id>.png."""
    for eid in ids or ():
        if eid not in REGISTRY:
            fail("unknown creature %r (registered: %s)" % (eid, ", ".join(sorted(REGISTRY)) or "none"))
    if scale != 1:
        if not out:
            fail("--scale %d needs --out DIR (an xK version is proposed, never installed)" % scale)
        if os.path.abspath(out).startswith(sheet_mod.ASSETS):
            fail("--out must not be under assets/: no xK image in the repository")
    done = []
    for eid in ids or sorted(REGISTRY):
        cls = REGISTRY[eid]
        sh = make(cls)
        if scale == 1:
            root_dir, sheet_mod.ASSETS = sheet_mod.ASSETS, os.path.abspath(assets) if assets else sheet_mod.ASSETS
            try:  # Sheet.save: what hitparts.py captures in label mode
                sh.save("animations/%s.json" % eid)
                done += [sheet_mod.asset_path(sh.texture), sheet_mod.asset_path("animations/%s.json" % eid)]
            finally:
                sheet_mod.ASSETS = root_dir
            img = sh.image()
        else:
            x1 = sh.image()
            if x1.shape[1] * scale > MAX_SIDE or x1.shape[0] * scale > MAX_SIDE or x1.size // 4 * scale ** 2 > MAX_PIXELS:
                fail("%s: x%d of a %dx%d sheet passes the limits (sides %d, %d pixels): use --scale 2"
                     % (eid, scale, x1.shape[1], x1.shape[0], MAX_SIDE, MAX_PIXELS))
            Canvas.SCALE, Canvas.SS, Sheet.SCALE = scale, 2, scale
            try:
                fine = make(cls)
                img = fine.image()
            finally:
                Canvas.SCALE, Canvas.SS, Sheet.SCALE = 1, 1, 1
            if img.shape[:2] != (x1.shape[0] * scale, x1.shape[1] * scale):
                fail("%s: the x%d sheet is %dx%d, not %d times the x1 (%dx%d): the clips change with the scale"
                     % (eid, scale, img.shape[1], img.shape[0], scale, x1.shape[1], x1.shape[0]))
            for (name, fa, _), (_, fb, _) in zip(sh.rows, fine.rows):
                for i, (a, b) in enumerate(zip(fa, fb)):
                    if _likeness(a, b, scale) < LIKENESS:
                        print("outremonde: WARNING %s: %s frame %d is not the x1 drawing made finer (%d %% in "
                              "common): something ignores the scale" % (eid, name, i, 100 * _likeness(a, b, scale)))
            ref = os.path.join(os.path.abspath(assets) if assets else sheet_mod.ASSETS, sh.texture)
            if os.path.exists(ref) and Image.open(ref).size != (x1.shape[1], x1.shape[0]):
                fail("%s: the installed x1 is %dx%d but the script now gives %dx%d: rebuild the x1 first"
                     % ((eid,) + Image.open(ref).size + (x1.shape[1], x1.shape[0])))
            path = os.path.join(out, sh.texture)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            Image.fromarray(img).save(path, optimize=True)
            if os.path.getsize(path) > MAX_BYTES:
                os.remove(path)
                fail("%s: the x%d PNG weighs more than 16 MB: use --scale 2" % (eid, scale))
            done.append(path)
        if contact_to:
            done.append(contact(img, sh, cls.BOX, scale,
                                contact_to if contact_to.endswith(".png") else os.path.join(contact_to, eid + ".png")))
    return done


def cli(ids=None, argv=None):
    """The command line of a creature script (`ids` = its own) and of outremonde_sheets.py (ids on the line)."""
    ap = argparse.ArgumentParser(description="Outremonde: the sheets of the bestiary.")
    if ids is None:
        ap.add_argument("ids", nargs="*", help="creatures to build (default: all)")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/sprites/enemies/<id>.png")
    ap.add_argument("--assets", help="write the x1 sheet and JSON under this folder instead of assets/")
    ap.add_argument("--contact", help="also a contact sheet: FILE.png (one creature) or a folder (<id>.png each)")
    a = ap.parse_args(argv)
    ids = ids if ids is not None else a.ids
    if not REGISTRY:
        print("outremonde: no creature registered (no outremonde_<id>.py calls emit): nothing to do")
        return []
    if a.contact and a.contact.endswith(".png") and len(ids or REGISTRY) != 1:
        fail("--contact FILE.png is for one creature: give a folder for several")
    if a.scale == 1 and a.out:
        fail("--out goes with --scale 2 or 4 (the x1 goes to assets/, or to --assets DIR)")
    done = build(ids or None, a.scale, a.out, a.assets, a.contact)
    for path in done:
        print(os.path.relpath(path))
    return done


def emit(cls, name=None):
    """The last line of a creature script, `emit(Creature, __name__)`: registers the class under its ID (for
    outremonde_sheets.py) and, when the script is the program, builds it from the command line."""
    if not re.fullmatch(r"[a-z0-9_]{3,40}", getattr(cls, "ID", "")):
        fail("%s: ID must be 3 to 40 characters a-z 0-9 _" % cls.__name__)
    if REGISTRY.get(cls.ID, cls).__module__ != cls.__module__:
        fail("the id %r is taken by %s.py" % (cls.ID, REGISTRY[cls.ID].__module__))
    REGISTRY[cls.ID] = cls
    if name == "__main__":
        cli([cls.ID])
    return cls


__all__ = [
    "math", "np", "PI", "TAU", "BG", "OUTLINE", "T", "TH", "REGIONS", "PAL", "Pal", "DARK", "Pose", "Canvas", "TCanvas",
    "bezier", "frame", "lerp2", "polar", "wave", "ik2", "smooth", "flip_h",
    "finish", "blob", "layers", "root_pts", "root", "leaf", "thorn", "cap", "samara", "eye", "heart", "vein", "moss",
    "leg", "leaf_wing", "membrane_wing", "spores",
    "breath", "sway", "windup", "strike", "blink", "gait", "holds", "flash", "shift", "dissolve", "spore_death",
    "clip", "emit", "make", "build", "cli", "contact", "fail", "REGISTRY", "LIKENESS",
]


if __name__ == "__main__":  # the self-check: the example of the docstring, built in memory at x1 and x2
    import outremonde_common as om  # the module the example imports (not this __main__ copy)
    src = __doc__.split("complete (copy it, change the drawing):\n")[1].split("\nThe kit (")[0]
    exec(compile("\n".join(ln[4:] for ln in src.split("\n")), "<the docstring's example>", "exec"), {"__name__": "example"})
    one = om.make(om.REGISTRY["pousse"])
    assert [r[0] for r in one.rows] == ["idle", "walk", "telegraph", "attack", "hurt", "death"], one.rows
    assert one.meta()["pivot"] == [12, 24] and one.image().shape == (6 * 24, 7 * 24, 4)
    assert all(f[..., 3].any() for _, frames, _ in one.rows for f in frames), "an empty frame"
    assert np.array_equal(one.image(), om.make(om.REGISTRY["pousse"]).image()), "not deterministic"
    Canvas.SCALE, Canvas.SS, Sheet.SCALE = 2, 2, 2
    two = om.make(om.REGISTRY["pousse"])
    assert two.image().shape == (2 * 6 * 24, 2 * 7 * 24, 4)
    Canvas.SCALE, Canvas.SS, Sheet.SCALE = 1, 1, 1
    worst = min(om._likeness(a, b, 2) for (_, fa, _), (_, fb, _) in zip(one.rows, two.rows) for a, b in zip(fa, fb))
    assert worst >= om.LIKENESS, worst
    print("outremonde_common: ok (the example builds, x2 is the x1 made finer: %d %% at worst)" % (100 * worst))
