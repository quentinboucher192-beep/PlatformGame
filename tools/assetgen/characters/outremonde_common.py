"""Outremonde bestiary: the shared drawing kit and the sheet builder, one creature per script.

Run from the repository root:

    python3 tools/assetgen/characters/outremonde_<id>.py              x1: assets/sprites/enemies/<id>.png
                                                                      and assets/animations/<id>.json
        --assets DIR          the same two files under DIR instead of assets/ (a trial run)
        --scale 4 --out DIR   ONLY DIR/sprites/enemies/<id>.png, 4 times finer (or 2): the same drawing rendered
                              finer, checked against the x1; no JSON, never under assets/
        --contact FILE.png    also an enlarged contact sheet on the world's background: each clip's name and
                              frame count, the collision box and its ground line under the drawing (several creatures
                              at once: a folder instead, <id>.png each)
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

A creature of the Conduits, complete (its own palette, pieces and death; copy it, change the drawing):

    \"\"\"Outremonde, les Conduits: the Coudard (32x24, box 18x14), a soft thing grown into a sleeve of copper.\"\"\"
    from outremonde_common import *  # noqa: F401,F403

    P = PAL["conduits"]


    class CPose(Pose):
        DEFAULTS = dict(dx=0.0, dy=0.0, tilt=0.0, b=0.0, step=None, glow=0.0, up=0.0, out=0.0, eye=1.0,
                        hiss=None, crack=False)


    class Coudard:
        ID = "coudard"
        REGION = "conduits"      # the background of its contact sheet
        W, H = 32, 24
        BOX = (7, 10, 25, 24)

        def draw(self, p):       # b: the breath, up: the crest, out: the head, glow: the heart
            cv = TCanvas(self.W, self.H, rot=p.tilt, center=(15, 21), offset=(p.dx, p.dy))
            y = 14.0 - 0.5 * p.b
            cilia(cv, (7.5, 20.5), (20.5, 20.5), 5, 3.5, P.flesh, step=p.step, foot=P.steel)
            belly(cv, (14, 18.5), 8.5, 3.0, P.flesh, folds=3, swell=p.b)
            crest(cv, [(8.5, y - 4.5), (12, y - 5), (15.5, y - 5)], p.up, 6.0, P.verdigris, tip=P.lichen, w=2.4,
                  stand=-PI / 2 - 0.25, sway=0.12 * p.b)
            pipe(cv, [(3, y + 1.5), (6, y + 0.5)], (2.0, 3.2), P.rust, gloss=0)       # the tail's plug
            back = pipe(cv, [(5.5, y), (18, y)], 4.5, P.copper)
            stain(cv, back, (7, y + 4), 2.0, P.rust, seed=4)
            flange(cv, (7.5, y), 0.0, 5.5, P.iron, patina=P.verdigris)
            lichen(cv, back, (16.5, y + 3), 1.4, P.lichen)
            head = (22.5 + p.out, y + 1.5 + 0.4 * p.b)
            _, mouth = bell(cv, (17, y), (20.5, y), 4.0, 6.0, P.copper, P.hole)
            blob(cv, [((20.5, y + 1), 2.6, 3.0, 0.0), (head, 3.4, 3.2, 0.0)], P.flesh)  # the head, out of the horn
            eye(cv, (head[0] + 0.4, head[1] - 0.4), 2.0, P.eye, open=p.eye, look=(0.6, 0.0), lid=P.flesh)
            gauge(cv, (13, y + 0.5), 3.0, P.pilot, pulse=p.glow, crack=p.crack)
            if p.hiss is not None:
                steam_jet(cv, (7.5, y - 5.5), -2.1, 5.0, p.hiss, P.steam, w=1.2, n=4)
            return finish(cv)

        def clips(self):
            F = lambda **kw: self.draw(CPose(**kw))  # noqa: E731
            tele = [dict(up=windup(i, 5), glow=windup(i, 5), out=-2.5 * windup(i, 5), dx=tremble(i, 5) - 1, eye=0.75,
                         hiss=i / 5 if i > 1 else None) for i in range(5)]
            dead = F(glow=-1.0, eye=0.0, out=-1.0, dy=1.0, up=-0.2)
            return [
                clip("idle", [F(b=breath(i, 6), glow=0.5 * breath(i, 6), out=0.6 * breath(i, 6), eye=blink(i, 6))
                              for i in range(6)], fps=6),
                clip("walk", [F(step=TAU * i / 6, b=ripple(i, 6, 1, 3), out=ripple(i, 6, 3, 3)) for i in range(6)], fps=10,
                     events=[(0, "footstep"), (3, "footstep")]),
                clip("telegraph", [F(**kw) for kw in tele], durations=holds(5, 0.12, 0.18)),
                clip("attack", [F(dx=2.5 * strike(i, 4), out=2.0 * strike(i, 4), up=1 - i / 3, glow=1 - i / 3, eye=1.0)
                                for i in range(4)], durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "hit")]),
                clip("hurt", [flash(F(dx=-1.0, eye=0.0, glow=-0.5)), F(dx=1.0, eye=0.5, glow=-0.5)], fps=12, loop=False),
                clip("death", [flash(F(eye=0.0)), F(crack=True, eye=0.0)] + [dead] + steam_death(dead, 4, P.steam),
                     fps=10, loop=False),  # the heart is out from frame 2
            ]


    emit(Coudard, __name__)

The kit (coordinates are frame pixels, x right, y down, light from the top left; draw back to front):

* Palettes: `P = PAL["racines"]`, five tones each, nothing but the colours of the region's style sheet: `P.bark`
  (c49a6c .. 2b1d1a), `P.bark_dark` (96704c .., the seeds' kernels), `P.root` (pale wood e9e2c4 over the bark),
  `P.seed` (pale wood and lichen), `P.moss` (lichen cfe8c0 over the light leaf), `P.leaf` (b9f5a8 .. 143d2c),
  `P.shroom` (the pink as a solid matter), `P.thorn` (deep pink), `P.fang` (teeth); the lights (emissive, no outline;
  tones 0 to 3 are the sheet's four): `P.sap` (amber, light ffc24a), `P.sap_green` (mint), `P.spore` (pink, light
  ff7cc0), `P.eye` (fff2b0, outlined; pupils and dark strokes: `DARK`).  `P.far(m)`: one tone darker (far limbs,
  back layers); `P.solid(m)`: a light with an outline (a bulb, a fruit); `P.bare(m)`: without outline (filaments,
  a samara's membrane, a bubble).  `T[k]` is the `flat=` value of tone k (0 lightest .. 4 darkest).  A new region
  adds its entry to `REGIONS`, with its own names, its background to `BACKDROPS`; its creatures say `REGION = "..."`.
* The palette of the Conduits, `P = PAL["conduits"]` (tone 0 the edge, 1 the light, 2 the base, 3 the shade): the metals,
  `P.copper` (ffc08a d9824a a4552f 6b3524), `P.iron` (blued: b4bce6 7d86c0 4a5378 2a2f4a), `P.steel` (one tone lighter:
  a screw, claws, a ball), `P.verdigris` (patina, fins), `P.rust`; `P.lichen` (the pipes' own), `P.flesh` (soft, cold,
  moist), `P.hide` (soft, warm leather), `P.glass` (edge a9e4ff = tone 1, back 16283e = tone 3), `P.hole` (the inside of a
  mouth); the lights `P.pilot` (the heart: ffffff dff2ff 6fc4ff 2f6dff, then 16283e out), `P.steam` (dfe8ff = tone 1,
  a7b4dc = tone 2; tone 0, white, is for the heart: leave it), `P.eye` (a9e4ff). `P.far`, `P.bare`, `P.solid` as above.
* Canvas: `TCanvas(W, H, rot=, center=, offset=, scale=)` and its `tellipse/tdisc/tcapsule/tchain/tpoly/tline`
  (raster.py, signatures below); `cv.part()` before each piece of your own (the inner contour between pieces); `finish(cv)` renders.
* Pieces: `blob` (one volume), `layers` (plates of bark, each over the last), `root_pts` + `root` (a tapered root that
  curls and waves), `leaf`, `thorn`, `cap` (mushroom), `samara` (winged seed), `eye` (open 1 / half-closed 0.5 /
  closed 0), `heart` (THE light of the creature: `pulse` 0 at rest .. 1 flaring, -0.5 dull, -1 out), `vein` (a line
  of sap), `moss` (laid on what a piece returned), `leg`, `leaf_wing`, `membrane_wing`, `spores` (drifting motes, fixed pattern).
* Pieces of the Conduits (materials are arguments, so any region may use them; `c`, `a`, `b`: points; `m`: a material;
  angles in radians, 0 to the right, PI / 2 down; the def of each says more):
    arc(c, r, a0, a1, n=12, ry=None): the points of an arc, for `pipe`, `rivets`, `crest`
    pipe(cv, pts, r, m, shine=0.0, gloss=1): a sleeve, a cone (r=(first, last)), an elbow (more points) -> its mask
    flange(cv, c, ang, r, m, w=1.0, bolts=0, patina=None, turn=0.0): a ring, its bolts, its patina -> its mask
    drip(cv, c, ln, m, n=3, w=1.0, seed=1, tone=2): patina running down from a point
    rivets(cv, pts, n, m, r=0.5, tone=0): `n` heads along a line or an `arc`
    bell(cv, a, b, r0, r1, m, hole=None, lip=None, open=1.0, depth=0.3, ribs=0, turn=None, rim=1.0, flare=2.0): a horn -> (its mask, its mouth's)
    flap(cv, hinge, ang, ln, w, m, taper=0.8): a plate on a hinge: shutter, mandible -> its tip
    crest(cv, bases, up, ln, m, tip=None, w=1.0, lie=-PI + 0.25, stand=-PI / 2, sway=0.0, flat=0.6, taper=0.5): THE CREST, `up` 0 lying at rest .. 1 erect in every telegraph -> its tips
    scute(cv, c, w, h, m, ang=0.0, lift=0.0): one plate of a scaled back -> its mask
    wheel(cv, c, r, w, m, squash=1.0, a0=None, a1=None): a rim, or an arc of it -> its mask
    cymbal(cv, c, rx, ry, m, ang=0.0, dome=0.0, grooves=2, flip=False, patina=None): a disc nearly edge on -> its mask
    spring(cv, a, b, m, w=0.0, coils=4, r=0.5): a thin leg (w=0) or open coils
    valve(cv, c, w, h, m, cap_m=None, lift=0.0): a safety valve -> (its top, the gap the steam leaves by)
    auger(cv, base, ang, ln, hw, m, turn=0.0, threads=3, tip=2.0, back=None): a boring screw -> its point
    gauge(cv, c, r, m, pulse=0.0, rim=None, glass=None, box=False, level=None, needle=None, crack=False, halo=True): THE HEART behind its glass: the contract of `heart`, its own colours (never `heart` here) -> its mask
    drum(cv, a, b, r, m, pulse=0.0, w=None, h=None, lean=0.0, rim=None, glass=None, bars=2, crack=False, halo=True): THE HEART of a guardian: a flame in a sleeve of glass that turns with the body -> its mask
    flame(cv, c, w, h, m, pulse=0.0, lean=0.0, clip=None): the pilot flame alone, standing on `c`
    belly(cv, c, rx, ry, m, folds=3, ang=0.0, swell=0.0): a soft belly that breathes -> its mask
    cilia(cv, a, b, n, ln, m, step=None, stride=1.0, lift=1.0, waves=2.0, foot=None, splay=1.0): short legs in a wave
    stain(cv, mask, c, r, m, seed=1, bias=0.05): rust low down, a burn, on a mask -> its mask
    lichen(cv, mask, c, r, m, cups=None, seed=1): 2 to 6 pixels of it per creature -> its mask
    puff(cv, c, r, m, age=0.0, seed=1): a puff of steam (move `c` up yourself), or the dust of a blow on the ground
    steam_jet(cv, c, ang, ln, t, m, w=2.0, n=6, seed=1, core=True): a jet, a loop of period 1 in `t`
    sparks(cv, c, ang, t, m, n=3, r=5.0, spread=1.2, seed=1): chips of metal on a blow, P.bare(P.copper)
    spores(cv, c, t, m, n=5, r=7.0, rise=7.0, seed=1, size=0.5, tone0=0): with P.steam, tone0=1: lone motes without the heart's white
    heavy(img): `heavy(finish(cv, 2))`, a guardian's outline 2 pixels thick
    fade(img, k): the finished frame at `k` of its opacity
    over(img, *tops): finished frames laid over one another
  A mask serves `stain`, `lichen`, `clip=`.  Drawn by hand, when no piece fits: `cv.tellipse(c, rx, ry, m, ang=)`,
  `cv.tcapsule(p0, p1, r0, r1, m)`, `cv.tchain(points, radii, m)` (a LIST of radii, one per point), `cv.tpoly(points, m)`
  (`bevel=`, `base=`), `cv.tline(p0, p1, m, inten)` (1 pixel: a stitch, a crack, a line of air), all but the last taking
  `flat=T[k]`, `decal=True` (only over what is drawn), `clip=mask`.
* On the pixel: `eye`, `heart`, `gauge` and a small `bell` place themselves on whole pixels at every scale, the other
  pieces do not: on the small frames round `dx` and `dy` (`round(...)`) or they slide by a pixel against each other.
* Animation: `breath(i, n)` 0..1..0, `sway(i, n)` -1..1, `windup(i, n)` 0 -> 1 (telegraph), `strike(i, n, hit)`
  -1 -> +1 at the hit -> 0 (attack), `blink(i, n)`, `gait(step, phase)` (a foot), `holds(n)` (durations), `flash`
  (hurt), `spore_death(last_frame, n, P.sap)` (the death), `shift` (whole frame pixels). The Conduits: `tremble(i, n)`
  (`dx` at the end of a telegraph), `ripple(i, n, k, count)` (a wave from segment to segment), a whistle (`steam_jet`, ln 5,
  w 1, t = i / n), `steam_death(last_frame, n, P.steam)` (it comes apart and sinks; a flyer: `drop=8`, with 1.3 times as
  many empty rows under it): frame 0 flashed, frame 1 `crack=True`, the heart out (`pulse=-1`) from frame 2.  A death drawn
  piece by piece instead (a plate lying down, a cap that rolls): your own frames, the last ones through `fade(frame, k)`
  down to 0.4; a group that turns and falls alone is drawn on its own `TCanvas(W, H, rot=, center=, offset=)` and laid
  with `over(body, group)`.  Steam seen through: `over(body, fade(finish(steam_canvas), 0.65))`.
* Sheet: `clip(name, frames, fps= | durations=, events=[(frame, name)])`; `idle`, `hurt` and `death` are required,
  the usual set is idle 4-6, walk (ground) or move (flying) 6, telegraph 3-6, attack 4-5, hurt 2, death 6-8.
  Events: `footstep` (played by the game), `hit` or `fire` on the frame of the blow, `impact`, `sfx:<sound>`.
* Hit parts (a guardian): `cv.tag = "tête"` before the pieces of each part, `cv.tag = None` before what is an effect (steam,
  dust, sparks); see outremonde_aieule_racine.py.  Its entry in RIGS of tools/assetgen/hitparts.py lists the same names, the
  first one taking what no tag reaches.  `flash`, `fade`, `over`, `heavy`, `steam_death` are safe there.
* Shots: tools/assetgen/outremonde_projectiles.py (not in this folder), one sheet for every region: a function per shot that
  returns its 4 frames of 16x16, drawn towards the right with this kit (`C = PAL["conduits"]`), added at the END of CLIPS.

For the x4 to be the same drawing: draw on the canvas only.  Never effects.py, boss_a_common.shake / motes / ring,
drakonys_common.motes, raster.put / shift / paste with pixel numbers, `img[y, x]`, nor a random draw per pixel.
Deterministic: no random without a fixed seed.

    python3 tools/assetgen/characters/outremonde_common.py     the self-check (builds the two examples in memory)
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
TH_METAL = [0.91, 0.73, 0.5, 0.28]    # the metals: a short bright glint, a wide middle, an early shade
T = (0.92, 0.74, 0.54, 0.34, 0.12)    # `flat=T[k]`: exactly tone k of any material here
LIGHTS = ("sap", "sap_green", "spore", "eye", "pilot", "steam")  # emissive: never darkened by an inner contour
METALS = ("copper", "iron", "steel", "verdigris", "rust")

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
    # Les Conduits, « sous pression »: living things grown inside pipes, wearing the metal they swallowed. Tone 2 is
    # each metal's base colour in the style sheet, tone 1 its light, tone 0 its edge, tone 3 its shade.
    "conduits": dict(
        copper=["#ffc08a", "#d9824a", "#a4552f", "#6b3524", "#2a2f4a"],
        iron=["#b4bce6", "#7d86c0", "#4a5378", "#2a2f4a", "#0d0f22"],
        steel=["#ffffff", "#b4bce6", "#7d86c0", "#4a5378", "#2a2f4a"],
        verdigris=["#9be8b0", "#7fd0bd", "#3f8f86", "#23514f", "#0d0f22"],
        rust=["#d9824a", "#c25a2a", "#8a3b22", "#6b3524", "#2a2f4a"],
        lichen=["#9be8b0", "#5fae8a", "#3f8f86", "#23514f", "#0d0f22"],
        flesh=["#a7b4dc", "#7d86c0", "#4a5378", "#2a2f4a", "#0d0f22"],
        hide=["#d9824a", "#a4552f", "#8a3b22", "#6b3524", "#2a2f4a"],
        glass=["#ffffff", "#a9e4ff", "#4a5378", "#16283e", "#0d0f22"],
        hole=["#2a2f6e", "#1d2350", "#16283e", "#0d0f22", "#0d0f22"],
        pilot=["#ffffff", "#dff2ff", "#6fc4ff", "#2f6dff", "#16283e"],
        steam=["#ffffff", "#dfe8ff", "#a7b4dc", "#7d86c0", "#4a5378"],
        eye=["#ffffff", "#a9e4ff", "#6fc4ff", "#4a5378", "#2a2f4a"]),
}
LINES = {"conduits": hex_rgba("#0d0f22")}  # a region's outline, when it is not the game's
BACKDROPS = {  # the contact sheets, by region (a class's REGION): the two backgrounds, the marks, the text
    "racines": (BG, (11, 26, 23, 255), (38, 74, 62, 255), (200, 226, 212, 255)),
    "conduits": (hex_rgba("#14162e"), hex_rgba("#22264a"), hex_rgba("#4a5378"), hex_rgba("#b4bce6"))}

DARK = mat("om_dark", ["#2b1d1a", "#0b0f1e"], th=[0.5])  # pupils, closed eyes, a mouth: flat=T[0] / T[4] picks one


class Pal:
    """The materials of a region, by name (`P.bark` ...); `hex` keeps the colours."""

    def __init__(self, key):
        self.key, self.hex, self.line = key, REGIONS[key], LINES.get(key, OUTLINE)
        self._twins = {}
        for k, hs in self.hex.items():
            assert len(hs) == 5, (key, k)
            setattr(self, k, mat("om_%s_%s" % (key, k), hs, emissive=k in LIGHTS,
                                 outline=None if k in LIGHTS and k != "eye" else self.line,
                                 th=TH_METAL if k in METALS else TH))

    def _twin(self, m, kind, make):
        if (id(m), kind) not in self._twins:
            self._twins[(id(m), kind)] = make()
        return self._twins[(id(m), kind)]

    def far(self, m):
        """`m` one tone darker (its deepest tone becomes the outline's colour): the far limbs, the layers at the back."""
        return self._twin(m, "far", lambda: raster.Mat(m.ramp[1:] + [self.line], outline=m.outline, emissive=m.emissive,
                                                        thresholds=m.thresholds, name=m.name + "_far"))

    def bare(self, m):
        """`m` without the outline: the style sheet's three exceptions (the filaments of a pappus, the membrane of a
        samara's blade, a bubble of sap), and anything laid on the silhouette's edge that must not thicken it."""
        return self._twin(m, "bare", lambda: raster.Mat(m.ramp, outline=None, emissive=m.emissive,
                                                        thresholds=m.thresholds, name=m.name + "_bare"))

    def solid(self, m):
        """The light `m` with the game's outline: a bulb, a fruit, a lantern on the silhouette."""
        return self._twin(m, "solid", lambda: raster.Mat(m.ramp, outline=self.line, emissive=m.emissive,
                                                          thresholds=m.thresholds, name=m.name + "_solid"))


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


def spores(cv, c, t, m, n=5, r=7.0, rise=7.0, seed=1, size=0.5, tone0=0):
    """Spores drifting up around `c`: `n` motes on a fixed pattern (`seed`), spread `r` pixels each side, each
    rising `rise` pixels while it sways and fades; a loop of period 1 in `t` (t = i / frames). Drawn first they
    stay behind the body, last they float in front. `tone0`: the tone they are born with (1 for motes of P.steam:
    its white is the heart's)."""
    rng = np.random.default_rng(seed)
    cv.part(line=False)
    for x0, ph, sw in rng.random((n, 3)):
        u = (t + ph) % 1.0
        _dot(cv, cv.T((c[0] + (2 * x0 - 1) * r + (0.5 + sw) * math.sin(TAU * (u + ph)), c[1] - rise * u)), size, m,
             min(3, tone0 + int(u * (4 - tone0))))


# ------------------------------------------------------------------ pieces of the Conduits (metal, glass, steam)
_LIT = raster.LIGHT2 / math.hypot(*raster.LIGHT2)


def arc(c, r, a0, a1, n=12, ry=None):
    """`n` + 1 points along an arc of ellipse, from the angle `a0` to `a1` (for `pipe`, `rivets`, `crest`)."""
    return [(c[0] + r * math.cos(a0 + (a1 - a0) * i / n), c[1] + (ry or r) * math.sin(a0 + (a1 - a0) * i / n))
            for i in range(n + 1)]


def _metal(v, s, r, shine=0.0, bounce=True):
    """The light on turned metal, in hard bands. `v`: -1..1 across it, `s`: how much the side v = 1 faces the light
    (-1..1), `r`: its half width in pixels. One clean line of tone 0, `shine` pixels in from the lit edge, a short
    tone 1, the body, a dark half; from 4 pixels of half width the shaded edge catches a reflection."""
    lit = s * v + 0.25 * np.sqrt(np.clip(1 - v * v, 0, 1))
    big = r >= 8  # a drum: its light and its shade take a third each
    tone = np.where(lit > np.where(big, 0.49, 0.42), 1, np.where(lit > np.where(big, -0.02, 0.16), 2, 3))
    edge = r * (1 - np.abs(v))
    line = (s * v > 0.0) & (np.abs(s) > 0.3) & (edge >= shine) & (edge < shine + 1)
    tone = np.where(line, 0, tone)
    if bounce:
        tone = np.where((s * v < 0) & (np.abs(s) > 0.3) & (r >= 3.9) & (edge < 1), 2, tone)
    return tone


def _pipe(cv, pts, r, m, shine, gloss):
    """`pipe`, returning (mask, v): v = -1..1 across it (1 on the left of the way from the first point)."""
    q = [cv.T(p) for p in pts]
    n = len(q) - 1
    rs = list(r) if hasattr(r, "__len__") else [r, r]
    if len(rs) != n + 1:
        rs = [rs[0] + (rs[1] - rs[0]) * i / n for i in range(n + 1)]
    rs = [max(0.5, cv._r(x)) for x in rs]
    H, W = cv.mat.shape  # only the box around it is computed: a guardian's x4 frame has a million samples
    (x0, x1), (y0, y1) = [(min(max(int((min(p[j] for p in q) - max(rs) - 1) * cv.R), 0), lim),
                           min(max(int((max(p[j] for p in q) + max(rs) + 2) * cv.R), 0), lim)) for j, lim in ((0, W), (1, H))]
    box = (slice(y0, y1), slice(x0, x1))
    px, py = cv.px[box], cv.py[box]
    best = np.full(px.shape, 1e9)
    v, s, rad, along = (np.zeros(px.shape) for _ in range(4))
    ends = np.ones(px.shape, bool)
    total = 0.0
    for i, (a, b) in enumerate(zip(q[:-1], q[1:])):
        ln = max(1e-6, math.hypot(b[0] - a[0], b[1] - a[1]))
        tx, ty = (b[0] - a[0]) / ln, (b[1] - a[1]) / ln
        x, y = px - a[0], py - a[1]
        u, w = x * tx + y * ty, x * ty - y * tx
        uc = np.clip(u, 0, ln)
        rr = rs[i] + (rs[i + 1] - rs[i]) * uc / ln
        d = np.hypot(u - uc, w) / rr
        new = d < best
        best = np.where(new, d, best)
        v = np.where(new, np.where(w >= 0, d, -d), v)
        s = np.where(new, ty * _LIT[0] - tx * _LIT[1], s)
        rad, along = np.where(new, rr, rad), np.where(new, total + uc, along)
        ends = np.where(new, ((i > 0) | (u >= -1e-6)) & ((i < n - 1) | (u <= ln + 1e-6)), ends)  # cut flat
        total += ln
    v = np.clip(v, -1, 1)
    tone = _metal(v, s, rad, shine)
    k = along / total  # polished here, worn there: the bright line stops short of the ends, and breaks once if long
    worn = (gloss < 1) | ((total > 4) & ((along < 1) | (along > total - 1))) | ((total > 11) & (np.abs(k - 0.68) < 0.07))
    tone = np.where((tone == 0) & worn, 1, tone)
    if gloss and total > 5:  # on a drum, a second glint, short, further in
        tone = np.where((rad >= 8) & (np.abs((np.sign(s) * v - 0.62) * rad) < 0.09 * rad) & (np.abs(k - 0.36) < 0.18) & (np.abs(s) > 0.3), 0, tone)
    mask, inten, across = np.zeros((H, W), bool), np.zeros((H, W), np.float32), np.zeros((H, W))
    mask[box], inten[box], across[box] = (best <= 1) & ends, np.array(T, np.float32)[tone], v
    cv.part()
    return cv.put(mask, inten, m), across


def pipe(cv, pts, r, m, shine=0.0, gloss=1):
    """A sleeve of pipe along `pts` (two points: a cylinder, lying or upright; more: an elbow, a snout), cut flat at
    both ends. `r`: its half width, or (first, last) for a cone, or one per point. The light line runs on the lit edge,
    or `shine` pixels in from it (1 or 2 for an upright body); `gloss`=0: worn, no bright line. Returns its mask."""
    return _pipe(cv, pts, r, m, shine, gloss)[0]


def drip(cv, c, ln, m, n=3, w=1.0, seed=1, tone=2):
    """Runs of patina down from `c` (under a flange, a ring, a rivet): `n` streaks side by side, `w` wide each, the
    longest `ln`; only over what is already drawn, of tone `tone`, lighter where it is lit."""
    q, rng = cv.T(c), np.random.default_rng(seed)
    for k, x in enumerate(rng.random(n)):
        cx = math.floor(q[0]) + 0.5 + (k - (n - 1) // 2) * w
        end = q[1] + ln * (1.0 if k == (n - 1) // 2 else 0.35 + 0.4 * x)
        half = w / 2 * np.clip((end - cv.py) / 1.5 + 0.35, 0.3, 1) if cv.R != 1 else w / 2
        sel = (np.abs(cv.px - cx) <= half) & (cv.py >= q[1]) & (cv.py <= end)
        cv.put(sel, np.maximum(cv.inten, T[tone]), m, decal=True)


def _seep(cv, c, d, w, r, m, clip):
    """The patina of a great ring (from 8 pixels of radius): three uneven runs, 3 to 2 pixels wide, that seep from its
    two joints (`d`: the pipe's way) and thin out as they fall, a light left edge; only on `clip`."""
    for side, v, ln, wide in ((-1, -0.1, 0.45, 3.0), (1, -0.3, 0.3, 2.0), (1, 0.25, 0.42, 3.0)):
        x, y = cv.T((c[0] + side * (w / 2 + wide / 2) * d[0] - v * r * d[1], c[1] + side * (w / 2 + wide / 2) * d[1] + v * r * d[0]))
        x, ln = _snap((x, y), int(wide))[0], cv._r(r) * ln
        t = (cv.py - y) / ln
        half = wide / 2 * np.clip(1.5 - 1.1 * t, 0.34, 1)
        sel = (np.abs(cv.px - x) <= half) & (t >= 0) & (t <= 1)
        cv.put(sel, T[2], m, decal=True, clip=clip)
        cv.put(sel & (cv.px < x - half + 1) & (t < 0.75), T[1], m, decal=True, clip=clip)


def flange(cv, c, ang, r, m, w=1.0, bolts=0, patina=None, turn=0.0):
    """The ring that joins two sleeves: across the pipe at `c` (the pipe runs towards `ang`), `r` its half height (1
    more than the pipe's), `w` its thickness. `bolts`: heads across a ring at least 3 thick, sliding as it spins by
    `turn` (turns). `patina`: the material that has run below it. Returns its mask."""
    d = (math.cos(ang), math.sin(ang))
    under = cv.occupied()
    mask, _ = _pipe(cv, [(c[0] - d[0] * w / 2, c[1] - d[1] * w / 2), (c[0] + d[0] * w / 2, c[1] + d[1] * w / 2)], r, m, 0, 1)
    a = ang + cv.t_rot
    for k in range(bolts):
        p = (k + 0.5 + turn * bolts) / bolts % 1.0
        v = -math.cos(PI * p)
        q = cv.T((c[0] - d[1] * v * (r - 0.9), c[1] + d[0] * v * (r - 0.9)))
        _dot(cv, q, 0.5 + (w >= 5) * 0.5, m, 0, decal=True)
    if patina is not None:
        if abs(math.cos(a)) > 0.7 and r >= 8:
            _seep(cv, c, d, w, r, patina, under & ~mask)
        elif abs(math.cos(a)) > 0.7:  # a lying pipe: it runs down both of its sides
            for side, ln in ((-1, 0.75), (1, 1.05)):
                p = (c[0] + side * (w / 2 + 0.5) * d[0], c[1] + side * (w / 2 + 0.5) * d[1])
                drip(cv, p, ln * r - 0.6, patina, n=1, tone=1)  # the ring's contour darkens it by one
        else:
            drip(cv, (c[0], c[1] + w / 2), max(2.0, r * 0.9), patina, n=max(1, _px(r * 1.2) | 1), seed=3)
    return mask


def rivets(cv, pts, n, m, r=0.5, tone=0):
    """`n` rivets (odd) evenly along `pts` (a line, `arc`, a polyline), the ends included, over what is drawn; each
    one a bright head and, when there is room, its shade below. `tone`=0: `m`'s edge colour."""
    q = [cv.T(p) for p in pts]
    ls = [0.0]
    for a, b in zip(q[:-1], q[1:]):
        ls.append(ls[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    for k in range(n):
        at = ls[-1] * (k / (n - 1) if n > 1 else 0.5)
        x, y = (float(np.interp(at, ls, [p[j] for p in q])) for j in (0, 1))
        d = max(1, _px(2 * r))
        x, y = _snap((x, y), d)
        if d > 1 or cv.R != 1:
            cv.disc((x + 0.35, y + 0.35), max(0.56, d / 2.0), m, flat=T[3], decal=True)
        _dot(cv, (x, y), r, m, tone, decal=True)


def bell(cv, a, b, r0, r1, m, hole=None, lip=None, open=1.0, depth=0.3, ribs=0, turn=None, rim=1.0, flare=2.0):
    """A horn: from its throat `a` (half width `r0`) it flares to its mouth `b` (`r1`; `flare` 1: a plain cone). The
    mouth, seen a little from the front, is an ellipse `depth` * r1 deep: a rolled lip `rim` pixels thick (`lip`, the
    horn's material by default) around rings of `hole` darker and darker; `open` 0..1 shuts it, `turn` (turns) makes
    the rings run inwards (an intake), `ribs` stripes the horn lengthwise. Under 6 pixels of radius the whole horn sits on
    whole pixels (like `gauge`): its mouth keeps its shape, a hole between two lips, wherever `dx` and `dy` put it. Returns
    (the horn's mask, the mouth's): draw a tongue, a shutter, a ball in the mouth with `clip=`."""
    n = 10
    q, ang, R = cv.T(b), math.atan2(b[1] - a[1], b[0] - a[0]) + cv.t_rot, cv._r(r1)
    dep, off = max(1.5 if R < 4 else 2.0, R * depth), cv.t_off
    if R < 6:
        across, along = max(2, _px(2 * R)), _px(2 * dep)
        lying = abs(math.cos(ang)) > abs(math.sin(ang))
        to = _snap(q, along if lying else across)[0], _snap(q, across if lying else along)[1]
        cv.t_off = off[0] + to[0] - q[0], off[1] + to[1] - q[1]
    prof = [r0 + (r1 - r0) * (i / n) ** flare for i in range(n + 1)]
    body, v = _pipe(cv, [lerp2(a, b, i / n) for i in range(n + 1)], prof, m, 0, 1)
    if ribs:
        k = np.floor((np.arcsin(v) / PI + 0.5) * ribs)
        cv.put(body & (k % 2 == 1) & (v < 0.8), cv.inten - 0.2, m, decal=True)
    if R < 6:
        q, cv.t_off = to, off
    ca, sa = math.cos(ang), math.sin(ang)
    x, y = cv.px - q[0], cv.py - q[1]
    u, w = x * ca + y * sa, -x * sa + y * ca
    cv.part()
    lip_mask = (u / dep) ** 2 + (w / R) ** 2 <= 1
    ny = np.clip((x * _LIT[0] + y * _LIT[1]) / np.maximum(np.hypot(x, y), 1e-3), -1, 1)
    cv.put(lip_mask, np.array(T, np.float32)[np.where(ny > 0.15, 0, np.where(ny > -0.5, 1, 2))], lip or m)
    iu, iw = max(0.5, dep - rim * (0.6 if dep < 2.5 else 1.0)), max(0.3, (R - rim) * max(0.0, open))
    rho = np.hypot(u / iu, w / iw)
    inside = lip_mask & (rho <= 1)
    if hole is not None and open > 0.02:
        k = np.floor((1 - np.clip(rho, 1e-3, 0.999)) * 4)
        if turn is None:
            tone = np.array([2, 1, 0, 3])[k.astype(int)] if R >= 6 else np.where(k < 1, 2, 3)
        else:
            tone = np.array([2, 1, 0, 3])[((k - math.floor(turn * 4 + 1e-6)) % 4).astype(int)]
        cv.put(inside, np.array(T, np.float32)[tone], hole)
    return body | lip_mask, inside


def flap(cv, hinge, ang, ln, w, m, taper=0.8):
    """A plate of metal on its hinge, `ln` long towards `ang`, `w` wide: a shutter, a louvre, a mandible, a fin.
    `taper`: the free end's width over the hinge's (0: a point). One bright edge on the side of the light. Returns
    its tip."""
    at = frame(hinge, ang)
    if w <= 1.0:
        cv.part()
        cv.tline(at(0.2, 0), at(ln - 0.5, 0), m, inten=T[1])
        return at(ln, 0)
    h = w / 2
    a, b, c, d = at(0, -h), at(ln, -h * taper), at(ln, h * taper), at(0, h)
    cv.part()
    mask = cv.tpoly([a, b, c, d], m, flat=T[2])
    (qa, qb), (qd, qc) = [cv.T(p) for p in (a, b)], [cv.T(p) for p in (d, c)]
    up = math.sin(ang + cv.t_rot) * _LIT[0] - math.cos(ang + cv.t_rot) * _LIT[1] > 0  # the side a-b faces the light
    for (p0, p1), tone in (((qa, qb), 0 if up else 3), ((qd, qc), 3 if up else 0)):
        dx, dy = p1[0] - p0[0], p1[1] - p0[1]
        e = np.abs((cv.px - p0[0]) * dy - (cv.py - p0[1]) * dx) / max(1e-6, math.hypot(dx, dy))
        if tone == 0 or w >= 3:
            cv.put(mask & (e < 1.0), T[tone], m, decal=True)
    return at(ln, 0)


def crest(cv, bases, up, ln, m, tip=None, w=1.0, lie=-PI + 0.25, stand=-PI / 2, sway=0.0, flat=0.6, taper=0.5):
    """THE CREST of this region: a row of fins, vents or louvres, one per base (x, y) or (x, y, length factor), given
    from the back to the front of the drawing. `up`: 0 lying (towards `lie`, `flat` of its length), 1 erect (towards
    `stand`, `ln` long): 0 at rest, `windup(i, n)` in EVERY telegraph; `lie` and `stand` may be lists, one angle per
    base (a wheel). `w`: 1 a line, more a plate (`flap`); `tip`: the material of its lighter point. Returns the tips."""
    tips = []
    for k, b in enumerate(bases):
        l0, s0 = (x[k] if hasattr(x, "__len__") else x for x in (lie, stand))
        a = l0 + (s0 - l0) * up + sway * (0.6 + 0.4 * (k % 2))
        size = (b[2] if len(b) > 2 else 1.0) * ln * (flat + (1 - flat) * up)
        end = flap(cv, b[:2], a, size, w, m, taper)
        if tip is not None:
            at = frame(b[:2], a)
            _dot(cv, cv.T(at(size - max(0.5, w * 0.4), 0)), max(0.5, w * 0.3), tip, 1)
        tips.append(end)
    return tips


def scute(cv, c, w, h, m, ang=0.0, lift=0.0):
    """One plate of an armour of scales, `w` x `h` around `c`: its raised back corner a tooth on the silhouette, a
    bright line down its back edge, a dark foot. Draw a row from the tail to the head, each over the last (step about
    0.8 w). `lift`: pixels it rises. Returns its mask."""
    at = frame((c[0], c[1] - lift), ang)
    x, y = w / 2, h / 2
    cv.part()
    mask = cv.tpoly([at(-x, y * 0.8), at(-x, -y), at(-x * 0.4, -y), at(x * 0.6, -y * 0.5), at(x, 0), at(x, y), at(-x * 0.7, y)],
                    m, flat=T[2])
    q, a = cv.T((c[0], c[1] - lift)), ang + cv.t_rot
    u = (cv.px - q[0]) * math.cos(a) + (cv.py - q[1]) * math.sin(a)
    v = -(cv.px - q[0]) * math.sin(a) + (cv.py - q[1]) * math.cos(a)
    top = v < -y + 1.6 + np.maximum(0, u + x * 0.4) * 0.5 * h / w
    for sel, tone in ((v > y * 0.35, 3), (top, 1), ((u < -x + 1.0) & (v < y * 0.35), 1), ((u < -x + 1.0) & (v < -y * 0.2), 0)):
        cv.put(mask & sel, T[tone], m, decal=True)
    return mask


def wheel(cv, c, r, w, m, squash=1.0, a0=None, a1=None):
    """A ring of pipe seen from the front (a valve's rim), `r` its outer radius, `w` its thickness, the middle left
    empty; `squash` < 1 leans it. `a0`, `a1`: only the arc between these angles (a broken rim). Returns its mask."""
    q, R, W_ = cv.T(c), cv._r(r), cv._r(w)
    x, y = (cv.px - q[0]) / squash, cv.py - q[1]
    d = np.hypot(x, y)
    v = (d - (R - W_ / 2)) / (W_ / 2)
    s = (x * _LIT[0] + y * _LIT[1]) / np.maximum(d, 1e-3)
    mask = np.abs(v) <= 1
    if a0 is not None:
        mask &= (np.arctan2(y, x) - a0 - cv.t_rot) % TAU <= a1 - a0
    cv.part()
    return cv.put(mask, np.array(T, np.float32)[_metal(np.clip(v, -1, 1), s, W_ / 2)], m)


def cymbal(cv, c, rx, ry, m, ang=0.0, dome=0.0, grooves=2, flip=False, patina=None):
    """A disc of beaten metal seen nearly from its edge, a thin lens `rx` x `ry` (half sizes) around `c`: a bright band,
    `grooves` rings round its front, a dark lower edge, a boss `dome` pixels high. `flip`: seen from below (dark, a
    lit lower rim); `patina`: a stain on its rim. Returns its mask."""
    q, a, k = cv.T(c), ang + cv.t_rot, cv._r(1.0)
    x, y = (cv.px - q[0]) / k, (cv.py - q[1]) / k
    u, v = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
    half = ry * np.clip(1 - (u / rx) ** 2, 0, 1) ** 0.7
    mask = (np.abs(v) <= half) & (np.abs(u) <= rx)
    tone = np.where(v > half * 0.45, 2, 1)
    front = v > 0.2 * ry
    for i in range(1, grooves + 1):
        g = i / (grooves + 0.7)
        d = np.hypot(u / rx, v / ry)
        grad = np.hypot(u / rx ** 2, v / ry ** 2) / np.maximum(d, 1e-3)
        tone = np.where((np.abs(d - g) < 0.5 * grad) & front, 2, tone)
    band = (np.abs(v + half - 1.5) < 0.5) & (np.abs(u / rx + 0.12) < 0.55)
    tone = np.where(band, 0, tone)
    tone = np.where(v > half - 1.0, 3, tone)
    if flip:
        tone = np.where(v > half - 1.0, 2, np.where(tone < 2, 3, 4))
    cv.part()
    cv.put(mask, np.array(T, np.float32)[tone], m)
    if patina is not None:
        cv.put(mask & (v > half - 1.6) & (u > -0.6 * rx) & (u < -0.1 * rx), T[1], patina, decal=True)
    if dome:
        cap(cv, (c[0] + math.sin(ang) * ry * 0.7, c[1] - math.cos(ang) * ry * 0.7), rx * 0.24, dome, m, ang=ang)
    return mask


def spring(cv, a, b, m, w=0.0, coils=4, r=0.5):
    """A coiled spring from `a` to `b`: `w` = 0 a line one pixel thick whose turns catch the light one after the other
    (a flea's leg); from 1.5, half its width: open coils in front of darker ones, squeezed as the ends come closer."""
    at = frame(a, math.atan2(b[1] - a[1], b[0] - a[0]))
    ln = math.hypot(b[0] - a[0], b[1] - a[1])
    cv.part()
    if not w:
        cv.tline(a, b, m, T[2])
        n = max(2, _px(ln / 2))
        for k in range(n):
            cv.tline(at((k + 0.05) * ln / n, 0.15), at((k + 0.05) * ln / n + 0.3, -0.15), m, T[0], decal=True)
        return
    for front in (0, 1):
        for k in range(coils):
            u0, u1 = ln * (k + 0.5 * (1 - front)) / coils, ln * (k + 0.5 * (2 - front)) / coils
            y = w if front else -w
            cv.tcapsule(at(u0, y), at(u1, -y), r, r, m, flat=T[1 if front else 2])
            if front:
                _dot(cv, cv.T(at(u1, -y)), 0.5, m, 0, decal=True)


def valve(cv, c, w, h, m, cap_m=None, lift=0.0):
    """A safety valve standing on `c` (the middle of its foot), `w` wide, `h` high: a collar, a short neck, a cap
    held by its stem; `lift`: the pixels the cap has jumped (steam leaves between the two). Returns (the top of the
    cap, the gap where `steam_jet` leaves)."""
    x, y = c
    top = y - h * 0.62
    if lift > 0:
        cv.part()
        cv.tcapsule((x, top), (x, top - lift), 0.5, 0.5, m, flat=T[1])
    pipe(cv, [(x, y), (x, top)], w * 0.32, m)
    flange(cv, (x, y - 0.5), -PI / 2, w * 0.42, m)
    cap(cv, (x, top - lift), w / 2, h * 0.38, cap_m or m)
    return (x, top - lift - h * 0.38), (x, top - lift * 0.5)


def auger(cv, base, ang, ln, hw, m, turn=0.0, threads=3, tip=2.0, back=None):
    """A screw that bores, `ln` long towards `ang`, `hw` its half width at the base: bright blades winding round a
    dark core (`back`, `m` by default), `turn` (turns) winds them towards the point, `tip` pixels of white point. A
    toothed silhouette. Returns the point."""
    at = frame(base, ang)
    q, a, k = cv.T(base), ang + cv.t_rot, cv._r(1.0)
    x, y = (cv.px - q[0]) / k, (cv.py - q[1]) / k
    u, w = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
    half = 0.5 + (hw - 0.5) * np.clip(1 - u / ln, 0, 1) ** 0.85
    v = np.clip(w / half, -1.3, 1.3)
    s = -math.sin(a) * _LIT[0] + math.cos(a) * _LIT[1]  # how much the side w > 0 faces the light
    f = (u / ln * threads + 0.32 * v - turn) % 1.0
    blade = f < 0.5
    cv.part()
    core = (u >= 0) & (u <= ln) & (np.abs(w) <= half - 0.5)
    cv.put(core, np.array(T, np.float32)[np.where(s * v > 0.1, 2, 3)], back or m)
    teeth = (u >= 0) & (u <= ln) & (np.abs(w) <= half + 0.3) & blade
    tone = np.where(s * v > 0.15, np.where(f < 0.22, 0, 1), np.where(s * v > -0.4, 2, 3))
    cv.put(teeth, np.array(T, np.float32)[tone], m)
    if tip:
        cv.put((u > ln - tip - 0.5) & (u <= ln) & (np.abs(w) <= half + 0.1), T[0], m)
    return at(ln, 0)


def _charge(pulse):
    """The step of the pilot's light: -2 out, -1 dull, 0 at rest, 1 and 2 bright, 3 pale, 4 white."""
    return int(4 * min(1.0, pulse) + 0.3) if pulse > 0 else (-2 if pulse <= -0.75 else -1 if pulse <= -0.25 else 0)


def _star(cv, q, small, glass):
    """The star of a broken glass `small` pixels across: uneven rays."""
    h, k = small / 2.0 - 0.5, (q[0] + 0.1 * small, q[1] - 0.1 * small)
    rays = ((-2.5, 1.2), (0.6, 0.9), (2.0, 1.1), (-0.8, 0.7), (2.9, 0.8))
    for a, d in rays[:3 if cv.R == 1 and small < 9 else 5]:
        if cv.R == 1:
            cv.line(k, polar(q, a, h * min(1.0, d)), glass, T[0], decal=True)
        else:
            cv.capsule(k, polar(q, a, h * d), 0.4, 0.2, glass, flat=T[0], decal=True)


def gauge(cv, c, r, m, pulse=0.0, rim=None, glass=None, box=False, level=None, needle=None, crack=False, halo=True):
    """THE HEART of a creature of the Conduits: a pilot flame `m` (P.pilot) behind a gauge glass. `r`: half its size in
    all, frame included, one number or (rx, ry); pixel-true and never tilted, like `heart`, whose contract it keeps.
    `pulse`: 0 at rest (deep blue, a light middle), 0.5 bright (the lighter frame of an idle: 0.5 * breath(i, n)),
    0.75 pale and as wide as the glass, 1 white, one pixel over its frame, the metal around lit blue (`windup(i, n)`,
    every telegraph); -0.5 dull (a hurt), -1 out (dark glass: from frame 2 of the death). Under 4 pixels there is no
    frame. `box`: a rounded window or a tube instead of a disc; `level` 0..1: a liquid that fills it to there;
    `needle`: the angle of a hand; `crack`: the glass starred. `rim`, `glass`: P.iron and P.glass. The flare only lights
    what is already drawn: in the middle of an open body (a wheel) give it a hub 3 pixels wider, or `halo`=False (a clean
    disc, nothing around). To centre it on a whole coordinate give a whole `r`, on a .5 one an `r` in .5. Returns its mask."""
    rim, glass = rim or PAL["conduits"].iron, glass or PAL["conduits"].glass
    rx, ry = r if hasattr(r, "__len__") else (r, r)
    dx, dy = (max(1, _px(2 * cv._r(z))) for z in (rx, ry))
    q = cv.T(c)
    qx, qy = _snap(q, dx)[0], _snap(q, dy)[1]
    small = min(dx, dy)
    lv = _charge(pulse)

    def win(g):  # the window grown by g pixels all round
        hx, hy = dx / 2.0 + g, dy / 2.0 + g
        x, y = np.abs(cv.px - qx), np.abs(cv.py - qy)
        if min(hx, hy) <= 0:
            return np.zeros(cv.mat.shape, bool)
        if min(hx, hy) <= 0.5:
            return (x <= max(hx, 0.56) - 0.0) & (y <= max(hy, 0.56))
        if box:
            return (x <= hx) & (y <= hy) & ((hx - x) + (hy - y) > (1.01 if min(hx, hy) >= 2 else 0.0))
        return (x / hx) ** 2 + (y / hy) ** 2 <= 1.0

    def lay(g, tone, mat_=m, **kw):
        return cv.put(win(g), T[tone], mat_, **kw)
    cv.part()
    full = lay(0, 3, glass)
    k = 0
    if small >= 4:
        k = -1  # the frame, one pixel
        ring = full & ~win(-1)
        lit = (cv.px - qx) * _LIT[0] + (cv.py - qy) * _LIT[1] > -0.3 * small
        cv.put(ring, np.where(lit, T[0], T[1]).astype(np.float32), rim)
        if lv == -2:
            cv.put(ring, np.where(lit, T[1], T[2]).astype(np.float32), rim)
    inner = win(k)
    cv.part(line=False)
    if lv > -2:
        core = k - 1 if small >= 7 and level is None else k
        wet = inner
        if level is not None:
            wet = inner & (cv.py >= qy + dy / 2.0 + k - max(0.0, min(1.0, level)) * (dy + 2 * k))
        shape = {-1: core, 0: core, 1: core, 2: core, 3: k, 4: k}[lv]
        cv.put(win(shape) & wet, T[{-1: 3, 0: 3, 1: 3, 2: 2, 3: 1, 4: 0}[lv]], m, decal=True)
        inset = max(1, _px((0.2 if lv == 1 else 0.24) * (small + 2 * shape)))
        mid = shape - inset
        if lv >= 0 and lv < 4:
            tone = {0: 2, 1: 2, 2: 1, 3: 0}[lv]
            if min(dx, dy) / 2.0 + mid >= 0.5:
                cv.put(win(mid) & wet, T[tone], m, decal=True)
            else:  # too small for a middle: its top left pixel
                _dot(cv, (qx - 0.5 * (dx % 2 == 0), qy - 0.5 * (dy % 2 == 0)), 0.5, m, tone, decal=True, clip=wet)
        if lv == 4:  # over the frame, and the light on the metal around
            seen = cv.pid < cv.cur
            for g, tone in () if not halo else ((2, 3),) if small < 7 else ((3, 3), (2, 2)):
                cv.put(win(g) & ~full & seen, T[tone], m, decal=True)
            cv.put(win(1), T[1], m, decal=halo)
            cv.put(win(0) & (wet if level is not None else full), T[0], m, decal=True)
        elif lv == 3 and halo:
            cv.put(win(1) & ~full, T[3], m, decal=True)
    if needle is not None:
        n = small / 2.0 - 1.5
        cv.line((qx, qy), (qx + math.cos(needle) * n, qy + math.sin(needle) * n), DARK if lv >= 3 else glass,
                T[4] if lv >= 3 else T[0] if lv > -2 else T[2], decal=True)
    elif small >= 6 and 0 <= lv < 3:  # the glass itself: a glint
        _dot(cv, (qx - 0.7 * (dx / 2.0 - 1.6), qy - 0.7 * (dy / 2.0 - 1.6)), 0.5 if small < 12 else 1.0, glass, 0, decal=True, clip=inner)
    if crack:
        _star(cv, (qx, qy), small, glass)
    return full


def flame(cv, c, w, h, m, pulse=0.0, lean=0.0, clip=None):
    """The pilot flame itself, standing on `c` (its foot), `w` wide, `h` high: a drop in three bands, always upright
    whatever the body does, its point `lean` pixels aside (a draught, a run). `pulse` as in `gauge`: deep blue, pale,
    then white at 1; nothing at -1. `clip`: the mask of the glass it burns in."""
    lv = _charge(pulse)
    if lv == -2:
        return
    q, w, h = cv.T(c), cv._r(w), cv._r(h)
    x, y = _snap(q, _px(w))[0], _px(q[1])
    cv.part(line=False)
    for size, tone in zip((1.0, 0.66, 0.34), {-1: (3, 3, 2), 0: (3, 2, 1), 1: (3, 2, 1), 2: (2, 1, 1), 3: (1, 1, 0), 4: (0, 0, 0)}[lv]):
        t = (y - 0.16 * h * (1 - size) - cv.py) / (h * size)
        half = np.where(t < 0.32, np.sqrt(np.clip(1 - ((0.32 - t) / 0.32) ** 2, 0, 1)), 1 - np.clip((t - 0.32) / 0.68, 0, 1) ** 1.4)
        side = np.abs(cv.px - x - lean * np.clip((y - cv.py) / h, 0, 1) ** 2)
        cv.put((t >= 0) & (t <= 1) & (side <= np.maximum(w / 2 * size * half, 0.5)), T[tone], m, clip=clip)


def drum(cv, a, b, r, m, pulse=0.0, w=None, h=None, lean=0.0, rim=None, glass=None, bars=2, crack=False, halo=True):
    """THE HEART of a guardian: a sleeve of glass between two flanges, from `a` to `b`, `r` its half width, turned as the body
    turns (no `patina` on those two); a `flame` of `m` (P.pilot) `w` x `h` burns upright in it (by default sized by `pulse`), behind a slanting
    reflection and a cage of `bars`. The contract of `gauge` (`pulse`, `crack`, `halo`, its mask returned), for `r` from 7."""
    rim, glass = rim or PAL["conduits"].iron, glass or PAL["conduits"].glass
    p, e, R = cv.T(a), cv.T(b), cv._r(r)
    ln = max(1e-6, math.hypot(e[0] - p[0], e[1] - p[1]))
    tx, ty = (e[0] - p[0]) / ln, (e[1] - p[1]) / ln
    side = 1 if ty * _LIT[0] - tx * _LIT[1] > 0 else -1
    x, y = cv.px - p[0], cv.py - p[1]
    u, v = x * tx + y * ty, side * (x * ty - y * tx)  # along it; across it, + towards the light
    gap = np.hypot(np.maximum(np.maximum(-u, u - ln), 0), np.maximum(np.abs(v) - R, 0))
    mask, edge = gap <= 0, R - np.abs(v) < 1
    lv, seen = _charge(pulse), cv.occupied()
    cv.part()
    cv.put(mask, np.array(T, np.float32)[np.where(v < -0.6 * R, 4, 3)], glass)
    mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
    q = cv.T(mid)
    if lv == 4:
        cv.put(mask, T[1], m)
        cv.put(mask & ~edge, T[0], m)
    else:
        k = max(0.0, pulse)
        flame(cv, (mid[0], mid[1] + 0.74 * r), w or r * (0.92 + 0.6 * k), h or r * (1.08 + 0.46 * k), m, pulse, lean, clip=mask)
        cv.put(mask & edge, T[2 if lv == -2 else 1], glass, decal=True)
        slant = np.abs(u - 0.36 * ln + 0.45 * (v - 0.55 * R)) < 1.5
        cv.put(mask & slant & (np.abs(v - 0.55 * R) < 0.27 * R), T[2 if lv == -2 else 0], glass, decal=True)
    if halo and lv >= 3:
        for g, tone in ((3, 3), (2, 2)) if lv == 4 else ((1, 3),):
            cv.put((gap > 0) & (gap <= g) & seen, T[tone], m, decal=True)
    cv.part(line=False)
    for k in range(bars):
        at = ln * (0.16 + 0.68 * (k / (bars - 1) if bars > 1 else 0.5))
        cv.put(mask & (np.abs(u - at) <= 1), np.array(T, np.float32)[np.where(v > -0.1 * R, 0, np.where(v > -0.6 * R, 1, 2))], rim)
    if crack:
        _star(cv, q, 1.7 * R, glass)
    return mask


def belly(cv, c, rx, ry, m, folds=3, ang=0.0, swell=0.0):
    """A soft belly between the plates: an ellipse of `m` (P.flesh, P.hide), `folds` creases curling up from below, a wet light on
    its upper side; `swell` pixels fatter as it breathes. Returns its mask."""
    rx, ry = rx + swell * 0.5, ry + swell
    cv.part()
    mask = cv.tellipse(c, rx, ry, m, ang=ang, bias=-0.1)
    at = frame(c, ang)
    for k in range(folds):
        x = rx * (2 * (k + 1) / (folds + 1.0) - 1)
        h = ry * math.sqrt(max(0.0, 1 - (x / rx) ** 2))
        crease = [cv.T(at(x + 0.16 * rx * (1 - t * t), h * t)) for t in (0.1, 0.45, 0.75, 1.0)]
        fold = np.zeros(mask.shape, bool)
        for a, b in zip(crease[:-1], crease[1:]):
            dx, dy = b[0] - a[0], b[1] - a[1]
            t = np.clip(((cv.px - a[0]) * dx + (cv.py - a[1]) * dy) / max(1e-6, dx * dx + dy * dy), 0, 1)
            fold |= np.hypot(cv.px - a[0] - t * dx, cv.py - a[1] - t * dy) < 0.5
        cv.put(fold & mask, cv.inten - 0.2, m, decal=True)
    _dot(cv, cv.T(at(-rx * 0.45, -ry * 0.45)), max(0.5, ry * 0.12), m, 0, decal=True, clip=mask)
    return mask


def cilia(cv, a, b, n, ln, m, step=None, stride=1.0, lift=1.0, waves=2.0, foot=None, splay=1.0):
    """`n` short legs (odd) along the line `a`-`b` under a body, `ln` long, one pixel thick; `step` = TAU * i / n_frames
    makes them walk in a wave from the back to the front (`waves` along the body). `foot`: the material of the tips; `splay`: how far the outer ones lean out."""
    cv.part()
    for k in range(n):
        x, y = lerp2(a, b, k / (n - 1) if n > 1 else 0.5)
        dx, dy = gait(step, -TAU * waves * k / n, stride, lift)
        end = (x + dx + splay * (2 * k / max(1, n - 1) - 1), y + ln - 0.5 + dy)
        cv.tline((x, y), end, m, T[1 + k % 2])
        if foot is not None:
            cv.tline(end, end, foot, T[2])


def stain(cv, mask, c, r, m, seed=1, bias=0.05):
    """A ragged stain (rust low down, patina, a burn) about `r` pixels around `c`, laid on `mask` (what a piece
    returned) or on all that is drawn (None), keeping the light and shade under it. Returns its mask."""
    q, r = cv.T(c), cv._r(r)
    ph = np.random.default_rng(seed).random(3) * TAU
    x, y = cv.px - q[0], cv.py - q[1]
    a = np.arctan2(y, x)
    edge = r * (0.78 + 0.18 * np.sin(3 * a + ph[0]) + 0.14 * np.sin(5 * a + ph[1]) + 0.1 * np.sin(8 * a + ph[2]))
    return cv.put((np.hypot(x, y) <= edge) & (cv.occupied() if mask is None else mask), cv.inten, m, bias, decal=True)


def lichen(cv, mask, c, r, m, cups=None, seed=1):
    """The lichen of the pipes, two to six pixels per creature: a patch about `r` around `c` on `mask` (what a piece
    returned; None: all that is drawn), its upper side pale; `cups`: the material (P.copper) of one small cup on it."""
    sel = stain(cv, mask, c, r, m, seed, 0.0)
    q = cv.T(c)
    lit = (cv.px - q[0]) + (cv.py - q[1]) < 0.0
    cv.put(sel & lit, T[0], m, decal=True)
    cv.put(sel & ~lit, T[1], m, decal=True)
    if cups is not None:
        _dot(cv, (q[0] + 0.5, q[1] + 0.5), max(0.5, r * 0.3), cups, 0, decal=True, clip=sel)
    return sel


def puff(cv, c, r, m, age=0.0, seed=1):
    """A puff of steam `r` pixels around `c`: five billows on a fixed pattern (`seed`). `age` 0..1: it spreads, thins
    and darkens, gone at 1; move `c` yourself (up)."""
    if age >= 1.0:
        return
    rng = np.random.default_rng(seed)
    cv.part(line=False)
    lobes = [(0.0, 0.0, 0.62)] + [(TAU * (k + 0.6 * a) / 4, 0.45 + 0.25 * b, 0.34 + 0.16 * a) for k, (a, b) in enumerate(rng.random((4, 2)))]
    k = 1.0 - 0.75 * age ** 1.3
    d = int(age * 2.4)
    for tone, off, size in ((2, 0.0, 1.0), (1, 0.28, 0.72)):
        for a, dist, rad in lobes:
            q = cv.T((c[0] + math.cos(a) * dist * r * (1 + 0.5 * age), c[1] + math.sin(a) * dist * r * 0.8 * (1 + 0.3 * age)))
            rr = cv._r(r * rad * k * size)
            if rr >= 0.35:
                cv.disc((q[0] - off * rr, q[1] - off * rr), max(rr, 0.56), m, flat=T[min(3, tone + d)])


def steam_jet(cv, c, ang, ln, t, m, w=2.0, n=6, seed=1, core=True):
    """A jet of steam from `c` towards `ang`, `ln` long, `w` its half width at the far end: puffs that run out of the
    nozzle, spread and fade, a loop of period 1 in `t` (t = i / frames), and a hard white line where it leaves
    (`core`). The whistle of a flange under pressure: ln 4 to 6, w 1."""
    at, rng = frame(c, ang), np.random.default_rng(seed)
    cv.part(line=False)
    order = sorted(((t + k / n) % 1.0, x) for k, x in enumerate(rng.random(n)))
    for u, x in reversed(order):  # the far ones first
        y = (2 * x - 1) * w * 0.75 * u
        q, r = cv.T(at(ln * u, y)), cv._r(max(0.5, w * (0.25 + 0.75 * u) * (1.0 if u < 0.75 else 2.2 - 1.6 * u)))
        cv.disc(q, max(r, 0.56), m, flat=T[2 if u < 0.6 else 3])
        if r >= 1:
            cv.disc((q[0] - r * 0.25, q[1] - r * 0.25), r * 0.65, m, flat=T[1 if u < 0.7 else 2])
    if core:
        cv.tcapsule(at(0, 0), at(ln * (0.3 + 0.08 * math.sin(TAU * t)), 0), 0.56, 0.4, m, flat=T[1])


def sparks(cv, c, ang, t, m, n=3, r=5.0, spread=1.2, seed=1):
    """Chips of hot metal thrown from `c` around `ang` (a blow, a boring point): `n` of them, `t` 0..1 their flight, `r`
    pixels far, falling a little. `m`: P.bare(P.copper)."""
    rng = np.random.default_rng(seed)
    cv.part(line=False)
    for k, x in enumerate(rng.random(n)):
        a = ang + spread * ((k + 0.5) / n - 0.5) * 2
        d = r * t * (0.6 + 0.5 * x)
        _dot(cv, cv.T((c[0] + math.cos(a) * d, c[1] + math.sin(a) * d + 2.0 * t * t)), 0.5, m, min(3, int(t * 3)))


def _ink(img):
    """Where the finished frame `img` shows its outline, and that colour (in label mode: the outline's label)."""
    best = None
    for col in [(0, raster.LABEL_G, raster.LABEL_B)] if LABELS.on else [LINES["conduits"][:3], OUTLINE[:3]]:
        sel = (img[..., :3] == np.array(col, np.uint8)).all(-1) & (img[..., 3] > 0)
        if best is None or sel.sum() > best[0].sum():
            best = (sel, col)
    return best


def _under(img, alpha, col):
    """`img` over a flat layer of `col` as opaque as `alpha`."""
    out = np.zeros_like(img)
    out[..., :3], out[..., 3] = col, alpha
    return paste(out, img, 0, 0)


def heavy(img):
    """The finished frame with an outline 2 pixels thick (a guardian, a great mouth); what has no outline (steam, a
    light) gets none. Leave 2 empty pixels around the drawing."""
    sel, col = _ink(img)
    return _under(img, raster._disc_max(np.where(sel, img[..., 3], 0), Canvas.SCALE), col)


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


def fade(img, k):
    """The frame at `k` of its opacity (0.3 .. 1): the end of a death drawn piece by piece, steam seen through (0.65, with
    `over`)."""
    out = img.copy()
    if not LABELS.on:  # hitparts.py wants the shape only
        out[..., 3] = np.round(out[..., 3] * k).astype(np.uint8)
    return out


def over(img, *tops):
    """Finished frames laid one over the other, `img` at the back: `over(body, fade(steam, 0.65))`; or a group that turns
    and falls on its own, drawn on its own `TCanvas(W, H, rot=, center=, offset=)`."""
    out = img.copy()
    for top in tops:
        paste(out, top, 0, 0)
    return out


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


def tremble(i, n, last=2, amp=1.0):
    """The shiver under pressure at the end of a telegraph of `n` frames: 0, then -amp / +amp on its `last` frames
    (add it to `dx`)."""
    return 0.0 if i < n - last else amp * (1 if (n - i) % 2 else -1)


def ripple(i, n, k, count):
    """A wave through the `count` segments of a body (sleeves, plates, legs), from k = 0 (the tail) to the head: how
    much segment `k` rises or swells, 0..1, on frame `i` of a loop of `n`."""
    return max(0.0, math.cos(TAU * (i / n - k / count))) ** 2


def fall_apart(img, t, m, seed=1, pieces=4, spread=4.0, drop=0.0, fade=0.4, puffs=3):
    """The death of a beast of metal, one frame: at `t` (0..1) the frame has come apart into `pieces` that slide away
    by `spread` pixels at most (never out of the frame: keep as many empty columns on each side, or they only sink) and sink
    into the ground (its lowest row). A flyer: `drop`, about how many pixels they fall; it needs 1.3 times as many empty rows
    under it, or its foot is cut by the frame. Puffs of `m` (P.steam) leave the joints; it fades to `fade` of its opacity at
    t = 1. The same cuts at every `t` and scale."""
    s = Canvas.SCALE
    H, W = img.shape[0] // s, img.shape[1] // s
    solid = downsample(img, s)[..., 3] >= 128  # measured on the x1 at every scale: the same bounds, the same cuts
    ys, xs = np.nonzero(solid.any(1))[0], np.nonzero(solid.any(0))[0]
    if not len(ys):
        return img.copy()
    rng = np.random.default_rng(seed)
    x0, x1, y0, y1 = int(xs.min()), int(xs.max()) + 1, int(ys.min()), int(ys.max()) + 1
    draw = rng.random((pieces, 3))
    seeds = [(x0 + (x1 - x0) * (k + 0.25 + 0.5 * a) / pieces, y0 + (y1 - y0) * b) for k, (a, b, _) in enumerate(draw)]
    gy, gx = np.mgrid[0:H * s, 0:W * s]
    gx, gy = (gx + 0.5) / s, (gy + 0.5) / s
    wob = 0.5 * np.sin(gx * 1.3 + gy * 0.9) + 0.5 * np.sin(gy * 1.6 - gx * 0.7)  # torn, not cut with a ruler
    near = np.argmin([np.hypot(gx - a, 0.6 * (gy - b)) + (k % 2) * wob for k, (a, b) in enumerate(seeds)], axis=0)
    col = _ink(img)[1]
    out = np.zeros_like(img)
    left, right = (min(spread * smooth(t), max(0, room - 1)) for room in (x0, W - x1))
    for k, (a, _) in enumerate(seeds):
        low = np.nonzero((solid & (near[s // 2::s, s // 2::s] == k)).any(1))[0]
        if not len(low):
            continue
        part = img.copy()
        part[near != k] = 0
        # its own outline on the fresh cuts, told by the shape alone (never by a colour): the same in label mode
        part = _under(part, np.where(near != k, np.minimum(raster._disc_max(part[..., 3], s), img[..., 3]), 0), col)
        dx = _px(-left + (left + right) * (a - x0) / max(1, x1 - x0))
        fall = drop * (0.7 + 0.6 * draw[k][2]) if drop else max(y1 - 1 - int(low.max()), (y1 - y0) * (0.25 + 0.45 * draw[k][2]))
        part = shift(part, dx, _px(fall * t * t))
        if not drop:
            part[y1 * s:] = 0  # it goes down behind the ground's line
        out = paste(out, part, 0, 0)
    out[..., 3] = np.round(out[..., 3] * (1 - (1 - fade) * smooth((t - 0.45) / 0.55))).astype(np.uint8)
    cv = TCanvas(W, H)
    size = max(1.5, min(7.0, 0.085 * (x1 - x0 + y1 - y0)))
    for k, (a, b) in enumerate(rng.random((puffs, 2))):
        age = t * 1.2 - 0.35 * k / puffs - 0.08
        if age > 0:
            puff(cv, (x0 + (x1 - x0) * (k + 0.2 + 0.6 * a) / puffs, y0 + (y1 - y0) * (0.1 + 0.35 * b) - 8.0 * age), size, m, min(0.95, age), seed + k)
    return paste(out, cv.render(outline=False), 0, 0)


def steam_death(img, n, m, seed=1, **kw):
    """The end of a death clip in the Conduits: `n` frames in which the frame `img` (the creature collapsed, its gauge
    out: pulse = -1) comes apart in pieces of metal and steam. The contract of `spore_death`."""
    return [fall_apart(img, (k + 1) / n, m, seed, **kw) for k in range(n)]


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
    sh.region = getattr(cls, "REGION", "racines")  # the contact sheet's background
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
    bg, bg2, mark, ink = BACKDROPS[getattr(sh, "region", "racines")]
    z = max(2, min(8, 192 // max(fw, fh)))
    z = max(k, z - z % k)  # whole texels of the fine image
    labels = ["%s (%d)" % (name, len(frames)) for name, frames, _ in sh.rows]
    probe = ImageDraw.Draw(Image.new("RGBA", (1, 1)))
    lab_w = int(max(probe.textlength(s) for s in labels)) + 12
    cols = max(len(frames) for _, frames, _ in sh.rows)
    tw, th = fw * z, fh * z
    out = Image.new("RGBA", (lab_w + cols * (tw + 2), len(labels) * (th + 2)), bg)
    d = ImageDraw.Draw(out)
    x0, y0, x1, y1 = [v * z for v in box]
    t = max(2, z // 2)
    for r, (name, frames, _) in enumerate(sh.rows):
        oy = r * (th + 2)
        for c in range(len(frames)):
            ox = lab_w + c * (tw + 2)
            d.rectangle([ox, oy, ox + tw - 1, oy + th - 1], fill=bg2 if (r + c) % 2 else bg)
            d.line([ox, oy + y1, ox + tw - 1, oy + y1], fill=mark)  # the ground
            for cx, sx in ((x0, 1), (x1 - 1, -1)):  # the box's corners
                for cy, sy in ((y0, 1), (y1 - 1, -1)):
                    d.line([ox + cx, oy + cy, ox + cx + sx * t, oy + cy], fill=mark)
                    d.line([ox + cx, oy + cy, ox + cx, oy + cy + sy * t], fill=mark)
            tile = Image.fromarray(np.ascontiguousarray(img[r * fh * k:(r + 1) * fh * k, c * fw * k:(c + 1) * fw * k]))
            tile = tile.resize((tw, th), Image.NEAREST)
            out.alpha_composite(tile, (ox, oy))
        d.text((6, oy + 4), labels[r], fill=ink)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    out.save(path)
    return path


def _likeness(a, b, k):
    """How much the xK frame `b`, brought back to x1, covers the same pixels as the x1 frame `a` (0..1)."""
    a, b = a[..., 3], downsample(b, k)[..., 3]
    lim = 50 if ((a > 0) & (a < 128)).any() else 127  # 50: a frame that fades (`steam_death`)
    a, b = a > lim, b > lim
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
    "arc", "pipe", "drip", "flange", "rivets", "bell", "flap", "crest", "scute", "wheel", "cymbal", "spring", "valve", "auger",
    "gauge", "flame", "drum", "belly", "cilia", "stain", "lichen", "puff", "steam_jet", "sparks", "heavy",
    "breath", "sway", "windup", "strike", "blink", "gait", "holds", "flash", "fade", "over", "shift", "dissolve", "spore_death",
    "tremble", "ripple", "fall_apart", "steam_death",
    "clip", "emit", "make", "build", "cli", "contact", "fail", "REGISTRY", "LIKENESS",
]


if __name__ == "__main__":  # the self-check: the two examples of the docstring, built in memory at x1 and x2
    import outremonde_common as om  # the module the examples import (not this __main__ copy)
    worst = 1.0
    for mark, end, eid, cols, rows, fw, fh, pivot in (
            ("complete (copy it, change the drawing):\n", "\nA creature of the Conduits, complete", "pousse", 7, 6, 24, 24, [12, 24]),
            ("death; copy it, change the drawing):\n", "\nThe kit (", "coudard", 7, 6, 32, 24, [16, 24])):
        src = __doc__.split(mark)[1].split(end)[0]
        exec(compile("\n".join(ln[4:] for ln in src.split("\n")), "<the docstring's example>", "exec"), {"__name__": "example"})
        one = om.make(om.REGISTRY[eid])
        assert [r[0] for r in one.rows] == ["idle", "walk", "telegraph", "attack", "hurt", "death"], one.rows
        assert one.meta()["pivot"] == pivot and one.image().shape == (rows * fh, cols * fw, 4), one.image().shape
        assert all(f[..., 3].any() for _, frames, _ in one.rows for f in frames), "an empty frame"
        assert np.array_equal(one.image(), om.make(om.REGISTRY[eid]).image()), "not deterministic"
        Canvas.SCALE, Canvas.SS, Sheet.SCALE = 2, 2, 2
        two = om.make(om.REGISTRY[eid])
        assert two.image().shape == (2 * rows * fh, 2 * cols * fw, 4)
        Canvas.SCALE, Canvas.SS, Sheet.SCALE = 1, 1, 1
        for (name, fa, _), (_, fb, _) in zip(one.rows, two.rows):
            for i, (a, b) in enumerate(zip(fa, fb)):
                like = om._likeness(a, b, 2)
                assert like >= om.LIKENESS, (eid, name, i, like)
                worst = min(worst, like)

    P = PAL["conduits"]

    def frame_of(w, h, off, f):
        cv = TCanvas(w, h, offset=off)
        f(cv)
        return finish(cv)
    for ang in (0.0, PI):  # the light comes from above, whichever way a plate points
        rows_ = [r[r[:, 3] > 0][:, :3].astype(int).sum(1).max() for r in frame_of(24, 24, (0, 0), lambda cv: flap(cv, (12, 12), ang, 9, 5, P.iron)) if r[:, 3].any()]
        assert rows_[1] > rows_[-2], ("flap", ang, rows_)
    for r1 in (2.0, 2.8, 3.0, 4.5, 5.0, 5.9):  # a small horn: one mouth, wherever it is moved to
        for k in range(8):
            a, b = polar((12, 12), k * PI / 4, -4), polar((12, 12), k * PI / 4, 1)
            seen = set()
            for off in ((0, 0), (0.25, 0), (0.5, 0.25), (0.75, 0.5), (0, 0.75)):
                hole = []
                img = frame_of(24, 24, off, lambda cv: hole.append(bell(cv, a, b, r1 * 0.6, r1, P.copper, P.hole)[1]))
                ys, xs = np.nonzero(img[..., 3])
                seen.add(img[ys.min():ys.max() + 1, xs.min():xs.max() + 1].tobytes())
                assert hole[0].any(), ("bell", r1, k, off, "no mouth")
            assert len(seen) == 1, ("bell", r1, k, len(seen))

    def small(up):  # a 24x16 beast on thin legs: the end of its death at two scales, and inside its frame
        cv = TCanvas(24, 16)
        cilia(cv, (6, 13), (17, 13), 5, 2.5, P.flesh, foot=P.steel)
        pipe(cv, [(3, 10), (19, 10)], 3.5, P.copper)
        gauge(cv, (11, 10), 2.0, P.pilot, pulse=-1)
        return steam_death(finish(cv), 4, P.steam, drop=up)
    ones = small(0)
    Canvas.SCALE, Canvas.SS = 4, 2
    fours = small(0)
    Canvas.SCALE, Canvas.SS = 1, 1
    worst = min([worst] + [om._likeness(a, b, 4) for a, b in zip(ones, fours)])
    assert worst >= om.LIKENESS, ("fall_apart", worst)
    assert not any(f[:, [0, -1], 3].any() for f in ones), "a piece is cut by the edge of the frame"
    assert fade(ones[0], 0.4)[..., 3].max() == 102 and np.array_equal(over(ones[0], np.zeros_like(ones[0])), ones[0])
    import inspect
    told = re.findall(r"^    ([a-z_]+)(\(.*?\)): ", __doc__.split("* Pieces of the Conduits")[1], re.M)
    assert len(told) == 28, len(told)
    for name, sig in told:  # the table of signatures says what the kit does
        exec("def _f%s: pass" % sig)
        assert inspect.signature(_f) == inspect.signature(globals()[name]), (name, sig)  # noqa: F821
    print("outremonde_common: ok (the two examples build, x2 is the x1 made finer: %d %% at worst)" % (100 * worst))
