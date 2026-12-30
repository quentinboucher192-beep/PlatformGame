"""Outremonde, la Cité des engrenages: the drawing kit of the region « cite » (its eight beasts, its guardian, its shots).

Not a creature (its name does not start with outremonde_: outremonde_sheets.py imports every outremonde_*.py as one). It imports
outremonde_common and adds to it, at import, what the region needs: REGIONS["cite"], LINES["cite"] (#0d0b12), BACKDROPS["cite"]
(the grey steel of its rooms), PAL["cite"]; outremonde_common.py itself is NOT touched. The design is in
tools/assetgen/characters/atelier_outremonde/cite/ (fiches/_style.md first, then the fiche of the beast).

THE MARKS OF THE FICHES GO IN AS THEY ARE. A fiche gives its rest drawing (« DESSIN (idle, image 0) ») as lines « label : mark »,
back to front; paste the block in a string, `lis(text)` reads it (lines that are not marks are skipped):

    bosse arrière, ... : P #7d6236 10,35 9,26 12,18 17,16      a filled polygon through those PIXELS (taken whole, never thinner than 1 px)
    spire de ressort ... : E #8393a8 2,24 9,31                  the ellipse that fills the pixels 2..9 by 24..31
    ressort, ... : T2 #8393a8 22,20 30,20 36,21 41,24           a stroke 2 px thick: rows 20 AND 21 (an even width covers the pixel and
                                                                the one below / right of it; an odd width is centred on the pixel)
    fêlure : px #4a443f 43,24 43,25 44,26                       single pixels
    trou de la spire : EFFACE E 4,26 7,29                       a hole (EFFACE P ... too): erased from what is drawn before it

Every colour must be one of _style.md (`encre` refuses any other): the x1 is flat (one colour per mark, no shading, no dither, alpha 0 or
255), `finish(cv)` lays the single outer outline of 1 px #0d0b12 (round the holes too: a hole of 4 px keeps 2 px of true void). There
is no inner contour between the marks: the fiche paints every edge it wants. The same marks give the x1 and the x4 (drawn on the
canvas in frame pixels, never on the pixels of a finished frame), so the x4 is the same drawing rendered finer, never an enlargement.

A creature, complete (copy it, change the marks and the clips; its file: tools/assetgen/characters/outremonde_<id>.py):

    \"\"\"Outremonde, la Cité des engrenages: the Clenche (34x24, box 14x12), a latch that taps the pavement.\"\"\"
    from om_kit_cite import *  # noqa: F401,F403

    DESSIN = \"\"\"
    socle de laiton : P #7d6236 8,23 8,15 12,12 17,12 19,15 19,23
    face éclairée : P #a3854b 10,23 9,15 12,13 14,13 14,23
    lueur du réverbère sur le bord arrière : T1 #e8b878 8,22 8,15
    loquet d'acier : T2 #5d6b80 18,14 27,14
    bord clair du loquet : T1 #a9b6c6 18,13 27,13
    butée d'émail : P #9d978c 25,17 25,12 29,12 29,17
    fêlure : px #4a443f 27,13 27,14 28,15
    crête couchée, lame 1 : T1 #74459a 12,12 6,14
    crête couchée, lame 2 : T1 #4c2a66 10,13 5,17
    liseré du cœur, losange du haut : P #4a1060 12,14 14,16 12,18 10,16
    cœur, losange du haut : P #ea5cff 13,13 15,15 13,17 11,15
    centre du losange du haut : P #fbe6ff 13,14 14,15 13,16 12,15
    liseré du cœur, losange du bas : P #4a1060 12,19 14,21 12,23 10,21
    cœur, losange du bas : P #ea5cff 13,18 15,20 13,22 11,20
    centre du losange du bas : P #fbe6ff 13,19 14,20 13,21 12,20
    CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 13,12 11,4 ; lame 2 T1 #74459a 11,13 6,6.
    \"\"\"


    class Clenche(Bete):
        ID = "clenche"
        W, H = 34, 24
        BOX = (8, 12, 22, 24)                 # x 8..22, y 12..24: pivot [(8 + 22) // 2, 24]
        DESSIN = DESSIN                       # read once: the body, the double heart and the comb are found by their labels

        def rangees(self):                    # the rows; self.f(...) is one finished frame
            F = self.f
            arm = lambda k: [("loquet", monte(k)), ("bord clair du loquet", monte(k)), ("butée", monte(k)), ("fêlure", monte(k))]  # noqa: E731
            return [
                clip("idle", [F(), F(coeur="tic"), F(), F(coeur="tac")], fps=5),
                clip("walk", [F(dx=1), F(dx=1), F(moves=arm(1)), F(), F(), F(dx=-1)], fps=10, events=[(0, "footstep"), (3, "footstep")]),
                clip("telegraph", [F(moves=arm(2)), F(moves=arm(2), crete="quart", coeur="gonfle"),        # a notch, then HELD
                                   F(moves=arm(4), crete="mi", coeur="gonfle"), F(moves=arm(4), crete=1, coeur="chaud"),
                                   F(moves=arm(4), crete=1, coeur="frappe", dx=1)],
                     durations=crans(2, 0.08, 0.32) + [0.16], events=[(0, "sfx:story_tick"), (2, "sfx:story_tick")]),
                clip("attack", [F(moves=arm(-2), crete=1, coeur="frappe"), F(crete="mi"), F(), F()],
                     durations=[0.05, 0.1, 0.12, 0.13], events=[(0, "fire")]),
                clip("hurt", self.hurt_type(ecaille=(26, 19)), durations=[0.08, 0.14]),
                clip("death", self.mort_debut() + [                                                         # blanched, shiver, OUT
                    F(dx=1, coeur="eteint", add=ressort_spiral((13, 11), 8)),                                # the spring uncoils up
                    F(dx=1, coeur="eteint", hide=("loquet", "bord clair du loquet", "butée", "fêlure"),
                      add=brin_mou((13, 11), 4) + ecailles([(23, 23), (26, 23), (29, 23)]))],
                     durations=[0.1, 0.1, 0.18, 0.1, 0.12]),
            ]


    emit(Clenche, __name__)

The kit (coordinates: frame pixels, x right, y DOWN, so « +1 px » for a body of a fiche (higher) is monte(1) or decale(0, -1)):
* Colours: `LAITON`, `ACIER`, `EMAIL`, `VERRE`, `BOIS`, `VIOLET` (the fiche's order: ombre, sombre, milieu, clair, lumière), `FELURE`
  #4a443f, `LUEUR` #e8b878, `CONTOUR` #0d0b12, the heart `COEUR` #ea5cff, `CENTRE` #fbe6ff, `LISERE` #4a1060, `CERNE` #1a0a24, `FRAPPE`
  #ffffff, `ETEINT` #2c1840; `STYLE`: all of them (+ the guardian's glass). `encre(col, nu=False)`: the flat material of one colour,
  outlined in #0d0b12 unless `nu` (no outline of its own: 1-px strokes in the air, lines of speed, a spring that uncoils).
  `P = PAL["cite"]`: the same colours as five-tone materials (laiton, acier, email, verre, bois, violet, coeur, ...) for the
  pieces of outremonde_common, if one is ever needed (none is: the fiches give every pixel).
* Marks: `lis(text)` -> [Marque]; made in code: `Pm(col, pts, label)`, `Em(col, x0, y0, x1, y1, label)`, `Tm(w, col, pts, label)`,
  `Px(col, pts, label)` (pixels), `Xm(pts)` / `XEm(x0, y0, x1, y1)` (holes). Keywords: `nu=True` (no outline), `decal=True` (only over
  what is drawn: a crack, a glint). `densifie(marks, sel, pas=2)`: a T or P cut in more points, so that a bend can curve it (its points
  are then left unrounded, `lisse`: rounded one by one they would make a zigzag at x4).
* Selectors (moves=, cols=, hide=): a label, or its beginning (« bosse » picks « bosse arrière, un bloc ... »), an index, "*", a tuple of
  them, or a function (label -> bool). A selector that picks nothing stops the build (a misspelt label would otherwise do nothing); a
  tuple is a group, checked as a whole (one of its members may be absent from a frame: the liseré of a heart drawn as its bar).
* Point functions (they move the points of the marks; ellipses: their centre): `decale(dx, dy)`, `monte(n)`, `tourne(c, deg)` (clockwise on
  screen), `echelle(c, sx, sy)`, `etire_haut(sol, k, haut=None)` (a body stretched upwards from its ground row `sol`: its top `k` px
  higher, what is low moves less), `selon_x(x0, x1, dx0, dx1, dy0=0, dy1=0)` (each point moved in proportion to its x between x0 and x1:
  a tongue that grows at the front), `bombe(a, b, h)` (a bulge of `h` px up, round, between x a and b), `ou(cond, f)`, `enchaine(*fs)`.
  Every point drawn is rounded to the whole pixel (`entier=True`): this region moves by NOTCHES, never by half pixels.
* `dessine(cv, marks, moves=(), cols=None, hide=(), entier=True)`: the marks on a TCanvas (`cadre(W, H, dx, dy, tilt, center)`), then
  `finish(cv)`. `Bete.f(...)` does all of it (below).
* THE DOUBLE HEART: `coeur_double(cx, top, hw=2, hh=3, gap=1, etat="repos", gonfle=1, ecart=0, haut=None, bas=None)` -> marks: two standing
  diamonds, the upper one's top pixel at (cx, top), hw / hh their half width / height, `gap` the rows between them minus one (Rigodon 1,
  Ostinet 2, Pavane 3, the guardian 2: lower top = top + 2 hh + gap), each with its liseré #4a1060 (the same diamond 1 px back and down)
  and its centre #fbe6ff (half its size). `etat`: "repos"; "tic" (the upper one `gonfle` px wider each side), "tac" (the lower one);
  "gonfle" (both); "chaud" (ONE bar #fbe6ff ringed #1a0a24, over the box of both: 2 hw - 1 px wide inside its ring: 3 for the small
  beasts, 11 for the guardian, hw=6); "frappe" (the same bar #ffffff); "eteint" (#2c1840). `haut` / `bas`: one diamond on its own
  ("repos", "gonfle", "blanc" = all #fbe6ff, "eteint"): the guardian's « losange du haut seul à #fbe6ff » is haut="blanc". `ecart`:
  the lower one `ecart` px further down (« les losanges s'écartent de 3 px »). The guardian: gonfle=2. `coeur_de(marks)` reads
  (cx, top, hw, hh, gap) back from the six heart marks of a fiche; `Bete` does it by itself.
* THE COMB: `crete_de(text)` -> Crete (the lines « crête couchée, lame N : T.. » and « CRÊTE DRESSÉE (pose d'annonce) : lame 1 T.. ; lame 2 .. »);
  `Crete(lames)`, lames = [(w, lying points, erect points, lying colour, erect colour), ...]; `crete.marques(up, terne=False, clair=0.5,
  ymin=None)`: `up` 0 / "couchee", 0.25 / "quart", 0.5 / "mi", 1 / "dressee" (any value between: point by point), the erect colours
  (one tone lighter) from `up` >= `clair`; terne: every blade #4c2a66 (the death from its 3rd frame); `ymin`: a blade whose tip would go
  above that row is SHORTENED along itself (a fiche gives the erect comb on the rest body: on a body that has risen 8 px it would leave
  the frame; « une pose qui dépasserait est ramenée d'autant »). Bete passes ymin=2 (1 empty row, then the outline).
* LIGHT OF THE STREET LAMP: `lueur(pts)` (a T1 #e8b878 mark, as the fiches give it) or `lueur_bord(mark, y0, y1)` (the leftmost pixel of
  each row y0..y1 of a P mark, as px marks: the rear edge of a piece the fiche gave no stroke to). Only on the REAR (left) edge of upright pieces.
* CRACKS OF THE ENAMEL: `felure(pts)` (T1 #4a443f laid only over what is drawn) and `felure_coudee(a, b, cote=1)` (from a to b, bent twice:
  one crack per piece of enamel, 1 px, two elbows at least).
* NOTCHES: `TEMPS` = 0.4 s (the beat of the region), `crans(n, saut=0.08, tenue=0.32)` the durations of n notches (a short frame where
  the pose JUMPS, then the frame where it is HELD: give the held frame the same pose, with only the comb, the heart or a tremble
  changed), `tremble1(i)` +1 / -1 / +1 ... (a shiver of 1 px), `entier(v)` (round half up). No easing anywhere: `windup`, `strike`,
  `breath` of the common kit are for the other regions.
* THE HURT OF THE REGION: `Bete.hurt_type(ecaille=(x, y), crete="mi", **pose)` -> 2 frames: the silhouette lightened 60 % towards
  #ffffff 1 px to the left (`blanchi(img)`), then the drawing 1 px to the right, comb at mid-height, one chip of enamel #cbc6ba
  falling from (x, y) (`ecaille_qui_tombe(c, t)`). durations [0.08, 0.14].
* THE DEATH OF THE REGION, « l'arrêt, puis la détente » (0.9 s at most): `Bete.mort_debut(**pose)` -> its first three frames: 0 blanched,
  1 a shiver of 1 px (dx=1), 2 the heart OUT and the comb #4c2a66, NOTHING moves (the longest frame: 0.18 s and more); then your own
  frames (the fiche says which piece falls where) with: `ressort_spiral(base, haut, larg=3, spires=3)` (the spring #c4a868 of 1 px that
  uncoils upwards from `base`; haut=0: still wound, a small flat spiral), `brin_mou(base, haut=4, phase=0)` (the slack strand at the end:
  phase 0 / 1 moves its bends by 1 px: it trembles), `ecailles(pts, col=EMAIL[4])` (two to four chips of enamel lying on the ground,
  2 x 1 px each, their left pixel at each point), `piece_a_plat(...)`: see its def. Never an explosion, bolts that fly, or an empty
  frame (`Bete.clips` refuses an empty frame).
* `Bete`: the base of the beasts: ID, W, H, BOX, REGION "cite", DESSIN (the fiche's block, read once: `self.MARKS`, `self.COEUR`
  (cx, top, hw, hh, gap), `self.CRETE`), `f(dx=0, dy=0, tilt=0.0, center=None, coeur="repos", crete=0.0, moves=(), cols=None, hide=(),
  add=(), under=(), marques=None, coeur_kw=None, ymin=2)` one finished frame: the marks (`marques` instead of the fiche's, if given),
  the heart and the comb drawn at the place of their marks in the fiche's order, moved by the `moves` whose selector picks « cœur » /
  « crête » (so a heart that rises with its body: moves=[("cœur", monte(2))]); `rangees()` the clips; `pose(**kw)` is `f` unless the
  beast computes its poses itself (outremonde_rigodon.py: `p(h=, bx=, L=, ...)`, then `pose = p`): `hurt_type`, `mort_debut` call it. `clips()` checks the x1:
  every colour of _style.md, alpha 0 / 255, no empty frame, and notes a frame that reaches the left, right or top edge (1 empty pixel is
  asked everywhere but at the ground).
* Checking: `ombre(img)` (the shadow the bestiary shows of a beast not met), `annonce(img, a=180)` (the frame under the engine's
  telegraph glow, additive 255, 60, 90: the bar of the heart must still read).
* Events: clip(..., events=[(i, "sfx:story_tick")]) is accepted by outremonde_common (any "sfx:<sound>", assets/sounds/<sound>.wav:
  story_tick, story_tock, lever exist), as are "footstep", "fire", "hit", "impact".
* Shots (tools/assetgen/outremonde_projectiles_cite.py): 16x16 frames drawn the same way: `cadre(16, 16)`, `dessine`, `finish`.

    python3 tools/assetgen/characters/om_kit_cite.py                the self-check (the example above at x1 and x2, the hearts of two fiches)
    python3 tools/assetgen/characters/om_kit_cite.py --demo F.png   the kit's demonstration sheet (x1 enlarged, then x4), out of the repository
"""
import math
import os
import re
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import numpy as np  # noqa: E402

import outremonde_common as om  # noqa: E402
import raster  # noqa: E402
from outremonde_common import *  # noqa: E402,F401,F403
from outremonde_common import _cells  # noqa: E402

# ------------------------------------------------------------------ the colours of _style.md (ombre, sombre, milieu, clair, lumière)
LAITON = ("#2a2015", "#4f3c22", "#7d6236", "#a3854b", "#c4a868")
ACIER = ("#1c222c", "#384353", "#5d6b80", "#8393a8", "#a9b6c6")
EMAIL = ("#3d3a38", "#726d66", "#9d978c", "#b9b3a6", "#cbc6ba")
VERRE = ("#22303a", "#3b4f5c", "#5f7883", "#8aa3ab", "#b4c6c8")
BOIS = ("#2b2320", "#4a3c34", "#6e5a4a", "#8c7561")
VIOLET = ("#2c1840", "#4c2a66", "#74459a", "#a071c4")
FELURE, LUEUR, CONTOUR = "#4a443f", "#e8b878", "#0d0b12"
COEUR, CENTRE, LISERE, CERNE, FRAPPE, ETEINT = "#ea5cff", "#fbe6ff", "#4a1060", "#1a0a24", "#ffffff", "#2c1840"
STYLE = tuple(dict.fromkeys(LAITON + ACIER + EMAIL + VERRE + BOIS + VIOLET + (FELURE, LUEUR, CONTOUR, COEUR, CENTRE, LISERE, CERNE, FRAPPE, ETEINT)))
TEMPS = 0.4  # one beat of the region: 48 frames at 120 Hz
_LIGHT = {COEUR, CENTRE, FRAPPE}

# ------------------------------------------------------------------ added to outremonde_common at import (the file is not touched)
om.REGIONS["cite"] = dict(
    laiton=list(LAITON[::-1]), acier=list(ACIER[::-1]), email=list(EMAIL[::-1]), verre=list(VERRE[::-1]),
    bois=list(BOIS[::-1]) + [BOIS[0]], violet=list(VIOLET[::-1]) + [VIOLET[0]],
    coeur=[FRAPPE, CENTRE, COEUR, LISERE, ETEINT], cerne=[CERNE] * 5, lueur=[LUEUR] * 5, felure=[FELURE] * 5)
om.LINES["cite"] = om.hex_rgba(CONTOUR)
om.BACKDROPS["cite"] = (om.hex_rgba("#1d2128"), om.hex_rgba("#2c323c"), om.hex_rgba("#5d6b80"), om.hex_rgba("#c4a868"))
om.PAL["cite"] = om.Pal("cite")
om.PAL["cite"].coeur = om.mat("om_cite_coeur", om.REGIONS["cite"]["coeur"], emissive=True, outline=om.LINES["cite"], th=om.TH)
PAL = om.PAL
P = PAL["cite"]
_INKS = {}


def encre(col, nu=False):
    """The flat material of one colour of _style.md: the same colour at every scale; outlined #0d0b12 unless `nu`."""
    col = col.lower()
    if col not in STYLE:
        fail("cite: %s is not a colour of _style.md" % col)
    key = (col, bool(nu))
    if key not in _INKS:
        _INKS[key] = raster.Mat([om.hex_rgba(col)] * 5, outline=None if nu else om.hex_rgba(CONTOUR), emissive=col in _LIGHT,
                                thresholds=om.TH, name="cite_" + col[1:] + ("_nu" if nu else ""))
    return _INKS[key]


# ------------------------------------------------------------------ marks
class Marque:
    """One mark: kind "P", "E" (pts = its two corner pixels), "T" (`w` thick), "px", "XP" / "XE" (holes); `nu`: no outline of its own;
    `decal`: only over what is drawn; `ymin`: a blade of the comb (shortened above that row); `lisse`: its points are NOT rounded to
    the pixel (a stroke cut in many points by `densifie`: rounded, it would zigzag at x4)."""
    __slots__ = ("kind", "col", "pts", "w", "label", "nu", "decal", "ymin", "lisse")

    def __init__(self, kind, col, pts, w=1, label="", nu=False, decal=False, ymin=None, lisse=False):
        self.kind, self.col, self.w, self.label, self.nu, self.decal, self.ymin = kind, col and col.lower(), w, label, nu, decal, ymin
        self.lisse = lisse
        self.pts = [(float(a), float(b)) for a, b in pts]

    def __repr__(self):
        return "Marque(%s%s %s %s [%s])" % (self.kind, self.w if self.kind == "T" else "", self.col, self.pts, self.label)

    def copy(self, **kw):
        m = Marque(self.kind, self.col, self.pts, self.w, self.label, self.nu, self.decal, self.ymin, self.lisse)
        for k, v in kw.items():
            setattr(m, k, v)
        return m


def Pm(col, pts, label="", nu=False):
    return Marque("P", col, pts, 1, label, nu)


def Em(col, x0, y0, x1, y1, label="", nu=False):
    return Marque("E", col, [(x0, y0), (x1, y1)], 1, label, nu)


def Tm(w, col, pts, label="", nu=False, decal=False):
    return Marque("T", col, pts, w, label, nu, decal)


def Px(col, pts, label="", nu=False, decal=False):
    return Marque("px", col, [pts] if isinstance(pts[0], (int, float)) else pts, 1, label, nu, decal)


def Xm(pts, label="trou"):
    return Marque("XP", None, pts, 1, label)


def XEm(x0, y0, x1, y1, label="trou"):
    return Marque("XE", None, [(x0, y0), (x1, y1)], 1, label)


_NUM = r"-?\d+(?:\.\d+)?"
_PT = re.compile(r"\(?(%s),\s*(%s)\)?" % (_NUM, _NUM))
_MARK = re.compile(r"^(?:(.*?)\s:\s)?\s*(EFFACE\s+P|EFFACE\s+E|P|E|T([1-9])|px)\s+(#[0-9a-fA-F]{6}\s+)?((?:\(?%s,\s*%s\)?\s*)+)\.?\s*$" % (_NUM, _NUM))


def lis(text):
    """The marks of a fiche's drawing, in order (« label : P #hex x,y ... »; the lines that are not marks are skipped, the line
    « CRÊTE DRESSÉE ... » too: `crete_de` reads it)."""
    out = []
    for line in text.splitlines():
        line = line.strip()
        if not line or line.upper().startswith("CRÊTE DRESSÉE") or line.upper().startswith("CRETE DRESSEE"):
            continue
        m = _MARK.match(line)
        if not m:
            continue
        label, head, w, col, pts = m.groups()
        pts = [(float(a), float(b)) for a, b in _PT.findall(pts)]
        label = (label or "").strip()
        if head.startswith("EFFACE"):
            out.append(Marque("XE" if head.endswith("E") else "XP", None, pts, 1, label))
        elif not col:
            fail("cite: a mark without a colour: %r" % line)
        else:
            out.append(Marque("T" if w else head, col.strip(), pts, int(w) if w else 1, label))
    return out


def densifie(marks, sel, pas=2.0):
    """The marks picked by `sel` (T and P) with points every `pas` px along their edges: a bend (`bombe`) can then curve them."""
    out = []
    for i, m in enumerate(marks):
        if not picks(sel, i, m) or m.kind not in ("T", "P", "XP"):
            out.append(m)
            continue
        ring = m.pts + ([m.pts[0]] if m.kind != "T" else [])
        pts = [ring[0]]
        for a, b in zip(ring[:-1], ring[1:]):
            n = max(1, int(math.ceil(math.hypot(b[0] - a[0], b[1] - a[1]) / pas)))
            pts += [(a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n) for k in range(1, n + 1)]
        out.append(m.copy(pts=pts if m.kind == "T" else pts[:-1], lisse=True))
    return out


def _key(label):
    return re.split(r"\s*[:,(]\s*", label, maxsplit=1)[0].strip()


def picks(sel, i, mark):
    """Whether the selector `sel` picks the mark `mark`, the `i`-th of its list."""
    if isinstance(sel, (tuple, list, set, frozenset)):
        return any(picks(s, i, mark) for s in sel)
    if callable(sel):
        return bool(sel(mark.label))
    if sel == "*":
        return True
    if isinstance(sel, int):
        return sel == i
    return mark.label == sel or mark.label.startswith(sel) or _key(mark.label) == sel


# ------------------------------------------------------------------ point functions (frame pixels, y down)
def entier(v):
    """Round half up (round() is banker's)."""
    return int(math.floor(v + 0.5))


def decale(dx, dy):
    return lambda q: (q[0] + dx, q[1] + dy)


def monte(n):
    """« +n px » of a fiche: n pixels HIGHER."""
    return decale(0, -n)


def tourne(c, deg):
    """Turned by `deg` degrees round `c`, clockwise on the screen (x right, y down)."""
    a = math.radians(deg)
    ca, sa = math.cos(a), math.sin(a)
    return lambda q: (c[0] + (q[0] - c[0]) * ca - (q[1] - c[1]) * sa, c[1] + (q[0] - c[0]) * sa + (q[1] - c[1]) * ca)


def echelle(c, sx, sy=None):
    sy = sx if sy is None else sy
    return lambda q: (c[0] + (q[0] - c[0]) * sx, c[1] + (q[1] - c[1]) * sy)


def etire_haut(sol, k, haut=None):
    """A body stretched upwards from its ground row `sol`: a point at its top row `haut` rises by `k` px, the others in proportion
    of their height (the ground row stays). Without `haut`: k px for every point 20 px above the ground."""
    h = 20.0 if haut is None else float(sol - haut)
    return lambda q: (q[0], q[1] - k * max(0.0, sol - q[1]) / max(1e-6, h))


def selon_x(x0, x1, dx0, dx1, dy0=0.0, dy1=0.0):
    """Each point moved by (dx, dy), from (dx0, dy0) left of x0 to (dx1, dy1) right of x1, in proportion between them."""
    def f(q):
        t = min(1.0, max(0.0, (q[0] - x0) / max(1e-6, x1 - x0)))
        return (q[0] + dx0 + (dx1 - dx0) * t, q[1] + dy0 + (dy1 - dy0) * t)
    return f


def bombe(a, b, h):
    """A round bulge of `h` px UP between the columns a and b (0 at both ends, h in the middle; below 0 it sags)."""
    def f(q):
        t = (q[0] - a) / max(1e-6, b - a)
        return (q[0], q[1] - h * math.sin(math.pi * t)) if 0.0 < t < 1.0 else q
    return f


def ou(cond, f):
    """`f` only for the points where cond(x, y) holds."""
    return lambda q: f(q) if cond(q[0], q[1]) else q


def enchaine(*fs):
    def f(q):
        for g in fs:
            q = g(q)
        return q
    return f


# ------------------------------------------------------------------ drawing
def cadre(w, h, dx=0, dy=0, tilt=0.0, center=None):
    """The canvas of one frame, the whole moved by (dx, dy) and turned by `tilt` degrees round `center`."""
    return TCanvas(w, h, rot=math.radians(tilt), center=center or (w / 2.0, h), offset=(dx, dy))


def _stretch(f, c):
    e = 0.5
    ax, ay = f((c[0] + e, c[1])), f((c[0] - e, c[1]))
    bx, by = f((c[0], c[1] + e)), f((c[0], c[1] - e))
    jx, jy = ((ax[0] - ay[0]) / (2 * e), (ax[1] - ay[1]) / (2 * e)), ((bx[0] - by[0]) / (2 * e), (bx[1] - by[1]) / (2 * e))
    return math.hypot(*jx), math.hypot(*jy), math.atan2(jx[1], jx[0])


def _clamp_blade(pts, ymin):
    """A blade (base first) whose tip goes above the row `ymin`, shortened along itself."""
    (bx, by), (tx, ty) = pts[0], pts[-1]
    if ty >= ymin or by <= ymin:
        return pts
    k = (by - ymin) / (by - ty)
    return [pts[0], (bx + (tx - bx) * k, ymin)]


def _raster(cv, m, f, rnd):
    """Draws the mark `m` through the point function `f` on `cv`; returns its mask."""
    f = f or (lambda q: q)
    r = (lambda q: (entier(q[0]), entier(q[1]))) if rnd and not m.lisse else (lambda q: q)
    if m.kind in ("E", "XE"):
        (x0, y0), (x1, y1) = m.pts
        c = ((x0 + x1) / 2.0, (y0 + y1) / 2.0)
        sx, sy, ang = _stretch(f, c)
        q = f(c)
        d = (q[0] - c[0], q[1] - c[1])
        if rnd:
            d = (entier(d[0]), entier(d[1]))
        q = cv.T((c[0] + d[0] + 0.5, c[1] + d[1] + 0.5))
        rx, ry = (x1 - x0 + 1) / 2.0 * sx, (y1 - y0 + 1) / 2.0 * sy
        dx, dy = cv.px - q[0], cv.py - q[1]
        a = ang + cv.t_rot
        ca, sa = math.cos(a), math.sin(a)
        u, v = (dx * ca + dy * sa) / max(rx, 1e-3), (-dx * sa + dy * ca) / max(ry, 1e-3)
        mask = u * u + v * v <= 1.0 + 1e-6
    elif m.kind in ("P", "XP"):
        mask = _cells(cv, [r(f(q)) for q in m.pts])
    elif m.kind == "px":
        mask = np.zeros(cv.mat.shape, bool)
        for q in m.pts:
            x, y = r(f(q))
            mask |= cv.poly_mask([cv.T(p) for p in ((x, y), (x + 1, y), (x + 1, y + 1), (x, y + 1))])
    else:  # T: through the pixels' middles; an even width through their lower right corners (the pixel and the next one)
        pts = [r(f(q)) for q in m.pts]
        if m.ymin is not None:
            pts = [r(q) for q in _clamp_blade(pts, m.ymin)]
        o = 0.5 if m.w % 2 else 1.0
        pts = [cv.T((x + o, y + o)) for x, y in pts]
        segs = list(zip(pts[:-1], pts[1:])) if len(pts) > 1 else [(pts[0], pts[0])]
        if cv.R == 1 and m.w == 1:
            probe = raster.Canvas(cv.w, cv.h)
            for a, b in segs:
                probe.line(a, b, encre(m.col), 0.9)
            mask = probe.mat >= 0
        else:
            rad = m.w / 2.0 if (m.w < 2 or cv.R > 1) else m.w / 2.0 - 0.05
            mask = np.zeros(cv.mat.shape, bool)
            for a, b in segs:
                ex, ey = b[0] - a[0], b[1] - a[1]
                ll = ex * ex + ey * ey
                qx, qy = cv.px - a[0], cv.py - a[1]
                t = np.clip((qx * ex + qy * ey) / ll, 0, 1) if ll > 1e-9 else 0.0
                mask |= np.hypot(qx - t * ex, qy - t * ey) <= rad
    if m.kind in ("XP", "XE"):
        cv.erase(mask)
        return mask
    cv.part(line=False)
    return cv.put(mask, T[0], encre(m.col, m.nu), decal=m.decal)


def _check_sels(marks, named):
    for name, sels in named:
        for sel in sels:  # a tuple is a group: it must pick something as a whole (a heart in its bar has no liseré)
            if sel == "*" or not isinstance(sel, (str, tuple, list, set, frozenset)):
                continue
            if not any(picks(sel, i, m) for i, m in enumerate(marks)):
                fail("cite: the selector %r of %s picks no mark (labels: %s)" % (sel, name, " | ".join(sorted({_key(m.label) for m in marks}))))


def _flat(xs):
    return [m for x in xs for m in (x if isinstance(x, (list, tuple)) else [x])]


def dessine(cv, marks, moves=(), cols=None, hide=(), entier=True):
    """Draws `marks` on `cv`, back to front: each through the `moves` [(selector, point function)] that pick it (in that order), in
    the colour of `cols` {selector: "#hex"} that picks it, unless `hide` picks it. Returns the masks by index."""
    marks = _flat(marks)
    hide = (hide,) if isinstance(hide, (str, int)) else hide
    _check_sels(marks, (("moves", [s for s, _ in moves]), ("cols", list(cols or ())), ("hide", list(hide))))
    out = {}
    for i, m in enumerate(marks):
        if any(picks(s, i, m) for s in hide):
            continue
        fs = [f for s, f in moves if picks(s, i, m)]
        for s, c in (cols or {}).items():
            if picks(s, i, m):
                m = m.copy(col=c)
        out[i] = _raster(cv, m, enchaine(*fs) if fs else None, entier)
    return out


# ------------------------------------------------------------------ the double heart
def losange(cx, top, hw, hh):
    """The four points of a standing diamond (top, right, bottom, left), its top pixel at (cx, top)."""
    return [(cx, top), (cx + hw, top + hh), (cx, top + 2 * hh), (cx - hw, top + hh)]


def coeur_double(cx, top, hw=2, hh=3, gap=1, etat="repos", gonfle=1, ecart=0, haut=None, bas=None, label="cœur"):
    """THE HEART of every beast of the Cité (see the docstring): marks, to draw after the body (never on enamel)."""
    states = {"repos": ("repos", "repos"), "tic": ("gonfle", "repos"), "tac": ("repos", "gonfle"), "gonfle": ("gonfle", "gonfle"),
              "eteint": ("eteint", "eteint"), "blanc": ("blanc", "blanc"), "chaud": None, "frappe": None}
    if etat not in states:
        fail("cite: heart state %r (%s)" % (etat, ", ".join(states)))
    tops = (top, top + 2 * hh + gap + ecart)
    if states[etat] is None:  # ONE bar over the box of both diamonds, ringed
        x0, x1, y0, y1 = cx - hw, cx + hw, tops[0], tops[1] + 2 * hh
        body = CENTRE if etat == "chaud" else FRAPPE
        return [Pm(CERNE, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], label + ", cerne de la barre"),
                Pm(body, [(x0 + 1, y0 + 1), (x1 - 1, y0 + 1), (x1 - 1, y1 - 1), (x0 + 1, y1 - 1)], label + ", barre")]
    out = []
    for name, t, st in (("haut", tops[0], haut or states[etat][0]), ("bas", tops[1], bas or states[etat][1])):
        if st not in ("repos", "gonfle", "blanc", "eteint"):
            fail("cite: one diamond's state %r (repos, gonfle, blanc, eteint)" % st)
        w = hw + (gonfle if st == "gonfle" else 0)
        lis_col, body, centre = {"repos": (LISERE, COEUR, CENTRE), "gonfle": (LISERE, COEUR, CENTRE), "blanc": (LISERE, CENTRE, None),
                                 "eteint": (ETEINT, ETEINT, None)}[st]
        out.append(Pm(lis_col, [(x - 1, y + 1) for x, y in losange(cx, t, w, hh)], "liseré du %s, losange du %s" % (label, name)))
        out.append(Pm(body, losange(cx, t, w, hh), "%s, losange du %s" % (label, name)))
        if centre:
            out.append(Pm(centre, losange(cx, t + hh - hh // 2, max(1, hw // 2), max(1, hh // 2)), "centre du losange du %s" % name))
    return out


def _is_heart(m):
    return m.label.startswith("liseré du cœur") or m.label.startswith("cœur, losange") or m.label.startswith("centre du losange")


def coeur_de(marks):
    """(cx, top, hw, hh, gap) of the double heart of a fiche, read on its marks « cœur, losange du haut / du bas »; None without them."""
    up = next((m for m in marks if m.label.startswith("cœur, losange du haut")), None)
    low = next((m for m in marks if m.label.startswith("cœur, losange du bas")), None)
    if up is None or low is None:
        return None
    xs, ys = [q[0] for q in up.pts], [q[1] for q in up.pts]
    cx, top, hw, hh = int(up.pts[0][0]), int(min(ys)), int(max(xs) - up.pts[0][0]), int((max(ys) - min(ys)) / 2)
    gap = int(min(q[1] for q in low.pts) - max(ys))
    got = coeur_double(cx, top, hw, hh, gap)
    want = [m for m in marks if _is_heart(m)]
    if [(m.col, m.pts) for m in got] != [(m.col, m.pts) for m in want]:
        fail("cite: the heart of the fiche is not a double heart of the kit:\n  fiche %s\n  kit   %s" % (want, got))
    return cx, top, hw, hh, gap


# ------------------------------------------------------------------ the comb
_UP = {"couchee": 0.0, "couchée": 0.0, "quart": 0.25, "mi": 0.5, "dressee": 1.0, "dressée": 1.0}


class Crete:
    """THE COMB: blades [(w, lying points, erect points, lying colour, erect colour), ...] (base first), all on one side."""

    def __init__(self, lames):
        self.lames = [(int(w), [tuple(map(float, q)) for q in a], [tuple(map(float, q)) for q in b], ca.lower(), cb.lower())
                      for w, a, b, ca, cb in lames]
        for w, a, b, _, _ in self.lames:
            if len(a) != len(b):
                fail("cite: a blade lying with %d points, erect with %d" % (len(a), len(b)))

    def marques(self, up=0.0, terne=False, clair=0.5, ymin=None, label="crête"):
        if isinstance(up, str):
            if up not in _UP:
                fail("cite: the comb's height %r (0..1, or %s)" % (up, ", ".join(_UP)))
            up = _UP[up]
        up = float(up)
        out = []
        for k, (w, a, b, ca, cb) in enumerate(self.lames):
            pts = [(p[0] + (q[0] - p[0]) * up, p[1] + (q[1] - p[1]) * up) for p, q in zip(a, b)]
            pts = [(entier(x), entier(y)) for x, y in pts]
            col = VIOLET[1] if terne else (cb if up >= clair else ca)
            out.append(Marque("T", col, pts, w, "%s, lame %d" % (label, k + 1), ymin=ymin))
        return out


def crete_de(text):
    """The comb of a fiche: its lines « crête couchée, lame N : T1 #hex x,y x,y » and « CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #hex
    x,y x,y ; lame 2 ... ». None without them."""
    lying = [m for m in lis(text) if m.label.startswith("crête couchée")]
    line = next((ln for ln in text.splitlines() if ln.strip().upper().startswith(("CRÊTE DRESSÉE", "CRETE DRESSEE"))), None)
    if not lying:
        return None
    if line is None:
        fail("cite: the fiche gives its comb lying but not « CRÊTE DRESSÉE »")
    erect = []
    for part in line.split(":", 1)[1].split(";"):
        mm = re.search(r"lame\s*\d+\s+T([1-9])\s+(#[0-9a-fA-F]{6})\s+((?:%s,%s\s*)+)" % (_NUM, _NUM), part)
        if mm:
            erect.append((int(mm.group(1)), mm.group(2), [(float(a), float(b)) for a, b in _PT.findall(mm.group(3))]))
    if len(erect) != len(lying):
        fail("cite: %d blades lying, %d erect" % (len(lying), len(erect)))
    return Crete([(m.w, m.pts, pts, m.col, col) for m, (_, col, pts) in zip(lying, erect)])


# ------------------------------------------------------------------ the light of the street lamp, the cracks
def lueur(pts, label="lueur du réverbère"):
    """The light of the street lamp, as the fiches give it: a T1 #e8b878 on the REAR (left) edge of an upright piece."""
    return Tm(1, LUEUR, pts, label)


def _x1_mask(m):
    """Which pixels the mark `m` takes at x1 (pure geometry, whatever the current scale)."""
    old = Canvas.SCALE, Canvas.SS
    Canvas.SCALE, Canvas.SS = 1, 1
    try:
        xs, ys = [q[0] for q in m.pts], [q[1] for q in m.pts]
        cv = TCanvas(int(max(xs)) + 3, int(max(ys)) + 3)
        return _cells(cv, m.pts) if m.kind == "P" else _raster(cv, m, None, True)
    finally:
        Canvas.SCALE, Canvas.SS = old


def lueur_bord(m, y0=None, y1=None, label="lueur du réverbère"):
    """The light of the street lamp on the rear edge of the P mark `m`: the leftmost pixel of each of its rows y0..y1, as px marks."""
    mask = _x1_mask(m)
    rows = [y for y in range(mask.shape[0]) if mask[y].any() and (y0 is None or y >= y0) and (y1 is None or y <= y1)]
    return Px(LUEUR, [(int(np.nonzero(mask[y])[0][0]), y) for y in rows], label)


def felure(pts, label="fêlure"):
    """A crack of the enamel, 1 px #4a443f, laid only over what is drawn (one per piece of enamel, bent twice at least)."""
    return Tm(1, FELURE, pts, label, decal=True)


def felure_coudee(a, b, cote=1, label="fêlure"):
    """A crack from the pixel `a` to `b`, bent twice: at a third of the way 1 px to one side (`cote`), at two thirds 1 px to the other."""
    (ax, ay), (bx, by) = a, b
    ln = max(1e-6, math.hypot(bx - ax, by - ay))
    nx, ny = -(by - ay) / ln * cote, (bx - ax) / ln * cote
    p1 = (entier(ax + (bx - ax) / 3 + nx), entier(ay + (by - ay) / 3 + ny))
    p2 = (entier(ax + 2 * (bx - ax) / 3 - nx), entier(ay + 2 * (by - ay) / 3 - ny))
    return felure([a, p1, p2, b], label)


# ------------------------------------------------------------------ notches
def crans(n, saut=0.08, tenue=0.32):
    """The durations of `n` notches: a short frame where the pose jumps, then the frame where it is held."""
    return [saut, tenue] * n


def tremble1(i):
    """+1, -1, +1 ...: a shiver of 1 px on frame i."""
    return 1 if i % 2 == 0 else -1


# ------------------------------------------------------------------ frames: hurt, death, checking
def blanchi(img, k=0.6, col=(255, 255, 255)):
    """The frame lightened by `k` towards white, its outline #0d0b12 kept (a hurt, the first frame of a death). At any scale."""
    if om.LABELS.on:
        return img.copy()
    rgb = img[..., :3].astype(np.float32)
    line = np.array(om.hex_rgba(CONTOUR)[:3], np.float32)
    w = k * np.clip(np.abs(rgb - line).max(-1) / 48.0, 0, 1) * (img[..., 3] > 0)
    out = img.copy()
    out[..., :3] = np.clip(rgb * (1 - w[..., None]) + np.array(col, np.float32) * w[..., None] + 0.5, 0, 255)
    return out


def ecaille_qui_tombe(c, t, chute=6, col=None, label="écaille qui tombe"):
    """One chip of enamel #cbc6ba of 1 px, fallen from the pixel `c` by `t` * `chute` px (the hurt)."""
    return Px(col or EMAIL[4], (c[0], c[1] + entier(t * chute)), label)


def ecailles(pts, col=None, label="écailles d'émail"):
    """Two to four chips of enamel on the ground, 2 x 1 px each, their left pixel at each point; the colours alternate light / clear."""
    cs = [col] * len(pts) if col else [EMAIL[4], EMAIL[3]] * len(pts)
    return [Pm(c, [(x, y), (x + 1, y)], label) for (x, y), c in zip(pts, cs)]


def ressort_spiral(base, haut, larg=3, spires=3, col=None, nu=True, label="ressort spiral"):
    """The spring #c4a868 of 1 px that uncoils UPWARDS from the pixel `base` (the death): `haut` px high, `larg` wide, `spires` turns;
    haut <= 2: still wound, a small flat spiral sitting on `base`. No outline of its own (`nu`): a 1-px coil outlined is a smudge."""
    col = col or LAITON[4]
    bx, by = base
    if haut <= 2:
        pts = [(bx, by), (bx + 1, by), (bx + 1, by - 1), (bx - 1, by - 1), (bx - 1, by), (bx - 1, by + 1) if larg > 2 else (bx, by)]
        pts = [(bx + 2, by)] + pts if larg > 3 else pts
        return [Tm(1, col, pts, label, nu=nu)]
    n = max(2, int(spires * 2))
    pts = [(bx, by)]
    for k in range(1, n + 1):
        t = k / n
        amp = (larg / 2.0) * (1.0 - 0.35 * t)
        pts.append((entier(bx + amp * (1 if k % 2 else -1)), entier(by - haut * t)))
    pts[-1] = (bx, by - haut)
    return [Tm(1, col, pts, label, nu=nu)]


def brin_mou(base, haut=4, phase=0, col=None, nu=True, label="brin mou"):
    """The slack strand left at the end of a death, 1 px #c4a868 rising `haut` px from `base`, bent twice; phase 0 / 1: its bends 1 px
    to one side or the other (it trembles)."""
    col = col or LAITON[4]
    bx, by = base
    s = 1 if phase % 2 == 0 else -1
    pts = [(bx, by), (bx - s, by - max(1, haut // 3)), (bx + s, by - max(2, 2 * haut // 3)), (bx + 2 * s, by - haut)]
    return [Tm(1, col, pts, label, nu=nu)]


def piece_a_plat(marks, foot, deg, to, label=None):
    """The marks of a piece that falls over: turned by `deg` degrees round its foot `foot` (clockwise: it falls forwards), the foot
    then carried to `to` (where it lies). Returns new marks (labels kept, or `label`)."""
    f = enchaine(tourne(foot, deg), decale(to[0] - foot[0], to[1] - foot[1]))
    out = []
    for m in _flat(marks):
        if m.kind in ("E", "XE"):
            (x0, y0), (x1, y1) = m.pts
            c = f(((x0 + x1) / 2.0, (y0 + y1) / 2.0))
            hw, hh = (x1 - x0) / 2.0, (y1 - y0) / 2.0
            if 45 < abs(deg) % 180 < 135:
                hw, hh = hh, hw
            pts = [(c[0] - hw, c[1] - hh), (c[0] + hw, c[1] + hh)]
        else:
            pts = [f(q) for q in m.pts]
        out.append(m.copy(pts=[(entier(x), entier(y)) for x, y in pts], label=label or m.label))
    return out


def ombre(img, col=(84, 94, 110, 255)):
    """The silhouette of a frame: what the bestiary shows of a beast not met."""
    out = np.zeros_like(img)
    out[img[..., 3] > 0] = col
    out[..., 3] = img[..., 3]
    return out


def annonce(img, a=180):
    """The frame under the engine's telegraph glow: additive (255, 60, 90) at alpha `a` (60 .. 180)."""
    out = img.astype(np.float32)
    out[..., :3] += out[..., :3] * np.array([255, 60, 90], np.float32) / 255.0 * (a / 255.0)
    out[..., :3] = np.clip(out[..., :3], 0, 255)
    return out.astype(np.uint8)


# ------------------------------------------------------------------ the beasts
class Bete:
    """The base of a beast of the Cité (see the docstring)."""
    REGION = "cite"
    DESSIN = ""
    W = H = 0
    BOX = (0, 0, 0, 0)

    def __init__(self):
        cls = type(self)
        if "_read" not in cls.__dict__:  # the fiche's block, read once per class
            marks = lis(cls.DESSIN)
            cls._read = True
            cls.MARKS = marks
            cls.COEUR = coeur_de(marks)
            cls.CRETE = crete_de(cls.DESSIN)

    def marques(self, coeur="repos", crete=0.0, terne=None, coeur_kw=None, ymin=2, marques=None):
        """The marks of a frame before any move: the fiche's (or `marques`), the heart and the comb in place of theirs."""
        marks = self.MARKS if marques is None else _flat(marques)
        out, done_h, done_c = [], False, False
        terne = (coeur == "eteint") if terne is None else terne
        for m in marks:
            if _is_heart(m):
                if not done_h and self.COEUR:
                    cx, top, hw, hh, gap = self.COEUR
                    out += coeur_double(cx, top, hw, hh, gap, coeur, **(coeur_kw or {}))
                done_h = True
            elif m.label.startswith("crête couchée") and self.CRETE is not None:
                if not done_c:
                    out += self.CRETE.marques(crete, terne=terne, ymin=ymin)
                done_c = True
            else:
                out.append(m)
        return out

    def f(self, dx=0, dy=0, tilt=0.0, center=None, coeur="repos", crete=0.0, moves=(), cols=None, hide=(), add=(), under=(),
          marques=None, terne=None, coeur_kw=None, ymin=2, entier=True):
        """One finished frame (see the docstring)."""
        c = center or ((self.BOX[0] + self.BOX[2]) // 2, self.BOX[3])
        cv = cadre(self.W, self.H, dx, dy, tilt, c)
        marks = _flat(under) + self.marques(coeur, crete, terne, coeur_kw, ymin, marques) + _flat(add)
        dessine(cv, marks, moves, cols, hide, entier)
        return finish(cv)

    def pose(self, **kw):
        """One frame from the beast's own pose parameters: `f` by default; a beast whose poses are computed (Rigodon: `p`) says
        `pose = p`, and `hurt_type` and `mort_debut` go through it."""
        return self.f(**kw)

    def hurt_type(self, ecaille, crete="mi", chute=0.5, **pose):
        """The hurt of the region: the frame lightened 60 % 1 px to the left, then 1 px to the right, comb at mid-height, a chip falling."""
        add = _flat(pose.pop("add", ()))
        dx = pose.pop("dx", 0)
        return [blanchi(self.pose(dx=dx - 1, add=add, **pose)),
                self.pose(dx=dx + 1, crete=crete, add=add + [ecaille_qui_tombe(ecaille, chute)], **pose)]

    def mort_debut(self, **pose):
        """The three first frames of the death of the region: blanched, a shiver of 1 px, the heart OUT and nothing moves."""
        return [blanchi(self.pose(**pose)), self.pose(**dict(pose, dx=pose.get("dx", 0) + 1)),
                self.pose(**dict(pose, dx=pose.get("dx", 0) + 1, coeur="eteint"))]

    def clips(self):
        rows = self.rangees()
        if Canvas.SCALE == 1:
            allowed = {tuple(om.hex_rgba(c)[:3]) for c in STYLE}
            touch = {}
            for name, frames, _ in rows:
                for i, img in enumerate(frames):
                    if not img[..., 3].any():
                        fail("cite: %s: %s frame %d is empty (never an empty frame)" % (self.ID, name, i))
                    if not set(np.unique(img[..., 3])) <= {0, 255}:
                        fail("cite: %s: %s frame %d has partial alpha at x1" % (self.ID, name, i))
                    cols = {tuple(int(v) for v in px[:3]) for px in img[img[..., 3] > 0]}
                    # a blanched frame (hurt, death) is the one exception: its colours are the style's lightened
                    if not cols <= allowed and not (i == 0 and name in ("hurt", "death")):
                        fail("cite: %s: %s frame %d has colours outside _style.md: %s" % (self.ID, name, i, sorted(cols - allowed)[:6]))
                    for side, line in (("left", img[:, 0, 3]), ("right", img[:, -1, 3]), ("top", img[0, :, 3])):
                        if line.any():
                            touch.setdefault(side, []).append("%s %d" % (name, i))
            for side, where_ in touch.items():
                print("cite: WARNING %s: the %s edge is reached in %s (1 empty pixel is asked)" % (self.ID, side, ", ".join(where_)))
        return rows

    def rangees(self):
        raise NotImplementedError


__all__ = [n for n in om.__all__ if n not in ("PAL",)] + [
    "om", "raster", "PAL", "P", "LAITON", "ACIER", "EMAIL", "VERRE", "BOIS", "VIOLET", "FELURE", "LUEUR", "CONTOUR", "COEUR", "CENTRE",
    "LISERE", "CERNE", "FRAPPE", "ETEINT", "STYLE", "TEMPS", "encre", "Marque", "Pm", "Em", "Tm", "Px", "Xm", "XEm", "lis", "densifie",
    "picks", "entier", "decale", "monte", "tourne", "echelle", "etire_haut", "selon_x", "bombe", "ou", "enchaine", "cadre", "dessine",
    "losange", "coeur_double", "coeur_de", "Crete", "crete_de", "lueur", "lueur_bord", "felure", "felure_coudee", "crans", "tremble1",
    "blanchi", "ecaille_qui_tombe", "ecailles", "ressort_spiral", "brin_mou", "piece_a_plat", "ombre", "annonce", "Bete"]


# ------------------------------------------------------------------ the self-check and the demonstration
def _example():
    """The docstring's example, executed: its class."""
    src = __doc__.split("change the marks and the clips; its file: tools/assetgen/characters/outremonde_<id>.py):\n")[1].split("\nThe kit (")[0]
    ns = {"__name__": "example"}
    exec(compile("\n".join(ln[4:] for ln in src.split("\n")).replace('\\"', '"'), "<the docstring's example>", "exec"), ns)
    return ns["Clenche"]


def _at(scale, fn):
    """`fn()` with the canvas `scale` times finer (as outremonde_common.build does)."""
    if scale == 1:
        return fn()
    Canvas.SCALE, Canvas.SS, om.Sheet.SCALE = scale, 2, scale
    try:
        return fn()
    finally:
        Canvas.SCALE, Canvas.SS, om.Sheet.SCALE = 1, 1, 1


def _selfcheck():
    cls = _example()
    a = _at(1, lambda: om.make(cls))
    b = _at(2, lambda: om.make(cls))
    worst = 1.0
    for (name, fa, _), (_, fb, _) in zip(a.rows, b.rows):
        for i, (x, y) in enumerate(zip(fa, fb)):
            if y.shape != (x.shape[0] * 2, x.shape[1] * 2, 4):
                fail("self-check: %s %d: the x2 frame is not twice the x1" % (name, i))
            worst = min(worst, om._likeness(x, y, 2))
    if worst < om.LIKENESS:
        fail("self-check: x2 likeness %d %%" % (100 * worst))
    if not np.array_equal(a.image(), _at(1, lambda: om.make(cls)).image()):
        fail("self-check: not deterministic")
    tele = [r for r in a.rows if r[0] == "telegraph"][0]
    if [e["name"] for e in tele[2]["events"]] != ["sfx:story_tick"] * 2:
        fail("self-check: the sfx events are not kept")
    # the hearts of two fiches, read back exactly (a small beast, the guardian)
    fiches = os.path.join(HERE, "atelier_outremonde", "cite", "fiches")
    for fiche, want in (("rigodon.md", (18, 19, 2, 3, 1)), ("horloge_sans_aiguilles.md", (95, 57, 6, 9, 2)), ("quadrille.md", (26, 29, 2, 2, 2)),
                        ("pavane.md", (28, 43, 2, 3, 3))):
        path = os.path.join(fiches, fiche)
        if os.path.exists(path):  # the atelier folder goes away when the region is integrated
            text = open(path, encoding="utf-8").read()
            got = coeur_de(lis(text))
            if got != want:
                fail("self-check: the heart of %s reads %s, not %s" % (fiche, got, want))
            if crete_de(text) is None:
                fail("self-check: no comb read in %s" % fiche)
    for t, kind in (("bosse : P #7d6236 1,1 4,1 4,4", "P"), ("spire : E #8393a8 2,24 9,31", "E"), ("ressort : T2 #8393a8 22,20 30,20", "T"),
                    ("trou : EFFACE E 4,26 7,29", "XE"), ("fêlure : px #4a443f 43,24 43,25 44,26", "px"), ("coin : EFFACE P 5,17 8,17 8,19", "XP")):
        got = lis(t)
        if len(got) != 1 or got[0].kind != kind:
            fail("self-check: %r is not read (%s)" % (t, got))
    print("om_kit_cite: self-check passed (x2 likeness %d %%, %d marks in the example, hearts of 4 fiches read back)" % (100 * worst, len(cls.MARKS)))


def _demo(path):
    """The demonstration sheet: palette, the marks, the double heart in all its states (small, then the guardian's size), the comb lying
    / quarter / half / erect / dull, the light of the lamp, a crack, the spring that uncoils, the chips, the little test beast (every
    clip), its shadow and its telegraph under the engine's glow; x1 enlarged x6, then the same drawings at x4 shown at the same size."""
    from PIL import Image, ImageDraw, ImageFont
    Z = 6
    try:
        font = ImageFont.truetype(os.path.join(HERE, "..", "..", "..", "assets", "fonts", "ChakraPetch-SemiBold.ttf"), 13)
    except OSError:
        font = None
    bg, bg2, _, inkc = om.BACKDROPS["cite"]
    cls = _example()

    def tiles(scale):
        out = []

        def one(w, h, marks, **kw):
            c = cadre(w, h)
            dessine(c, marks, **kw)
            return finish(c)

        sw = [one(17, 8, [Pm(col, [(1 + 3 * k, 1), (2 + 3 * k, 1), (2 + 3 * k, 6), (1 + 3 * k, 6)]) for k, col in enumerate(fam)])
              for fam in (LAITON, ACIER, EMAIL, VERRE, BOIS, VIOLET)]
        out.append(("palette: laiton, acier, émail, verre, bois, violet", sw))
        out.append(("P, E + EFFACE, T1..T4, px", [one(16, 16, lis("a : P #7d6236 2,13 7,2 13,13")),
                                                   one(16, 16, lis("a : E #8393a8 2,2 13,13\nb : EFFACE E 5,5 10,10")),
                                                   one(16, 16, [Tm(w, ACIER[3], [(2, 2 + 3 * (w - 1)), (13, 1 + 3 * (w - 1))]) for w in range(1, 5)]),
                                                   one(16, 16, [Px(EMAIL[4], [(3, 3), (5, 5), (7, 7), (9, 9)])])]))
        for title, kw in (("cœur double (petit): repos, tic, tac, gonflé, chaud, frappe, éteint, haut blanc", dict(hw=2, hh=3, gap=1)),
                          ("cœur double (gardien, hw 6, barre de 11 px)", dict(hw=6, hh=9, gap=2, gonfle=2))):
            big = kw["hw"] > 3
            w, h = (22, 46) if big else (12, 20)
            base = [Pm(LAITON[2], [(0, 0), (w - 1, 0), (w - 1, h - 1), (0, h - 1)])]
            frames = []
            for st, extra in (("repos", {}), ("tic", {}), ("tac", {}), ("gonfle", {}), ("chaud", {}), ("frappe", {}), ("eteint", {}), ("repos", {"haut": "blanc"})):
                frames.append(one(w + 2, h + 2, base + coeur_double(w // 2, 2, etat=st, **dict(kw, **extra)), moves=[("*", decale(1, 1))]))
            out.append((title, frames))
        cr = Crete([(1, [(9, 12), (2, 14)], [(10, 12), (8, 3)], VIOLET[2], VIOLET[3]), (1, [(7, 13), (1, 18)], [(8, 13), (3, 5)], VIOLET[1], VIOLET[2])])
        out.append(("crête: couchée, quart, mi, dressée, terne, dressée raccourcie (ymin 6)",
                    [one(16, 20, [Pm(LAITON[2], [(6, 12), (13, 12), (13, 19), (6, 19)])] + cr.marques(u, terne=t, ymin=y))
                     for u, t, y in ((0, False, None), ("quart", False, None), ("mi", False, None), (1, False, None), (1, True, None), (1, False, 6))]))
        block = Pm(LAITON[2], [(3, 14), (2, 5), (6, 2), (11, 3), (12, 14)], "bloc")
        enamel = Pm(EMAIL[2], [(2, 2), (13, 2), (13, 13), (2, 13)], "émail")
        out.append(("lueur (T1, puis lueur_bord), fêlure coudée, blanchi", [one(16, 16, [block, lueur([(3, 13), (2, 5), (5, 3)])]),
                                                                           one(16, 16, [block, lueur_bord(block, 4, 13)]),
                                                                           one(16, 16, [enamel, felure_coudee((4, 4), (11, 11))]),
                                                                           blanchi(one(16, 16, [block, lueur_bord(block, 4, 13)]))]))
        out.append(("ressort spiral (0, 4, 8, 12 px), brin mou (2 phases), écailles",
                    [one(14, 18, ressort_spiral((6, 16), hh)) for hh in (0, 4, 8, 12)] +
                    [one(14, 18, brin_mou((6, 16), 5, ph)) for ph in (0, 1)] + [one(14, 18, ecailles([(1, 16), (5, 16), (9, 16)]))]))
        beast = om.make(cls)
        for name, frames, _ in beast.rows:
            out.append(("bête d'essai: " + name, list(frames)))
        tele = beast.rows[2][1]
        out.append(("ombre (bestiaire), annonce sous la lueur du moteur (60, 180)", [ombre(beast.rows[0][1][0]), annonce(tele[3], 60), annonce(tele[3], 180)]))
        return out

    rows1, rows4 = _at(1, lambda: tiles(1)), _at(4, lambda: tiles(4))
    probe = ImageDraw.Draw(Image.new("RGBA", (1, 1)))
    lab = int(max(probe.textlength(t, font=font) for t, _ in rows1)) + 16
    colw = max(sum(f.shape[1] * Z + 6 for f in fs) for _, fs in rows1)
    heights = [max(f.shape[0] for f in fs) * Z + 20 for _, fs in rows1]
    img = Image.new("RGBA", (lab + 2 * colw + 30, sum(heights) + 30), bg)
    d = ImageDraw.Draw(img)
    d.text((lab, 6), "x1 (agrandi x%d)" % Z, fill=inkc, font=font)
    d.text((lab + colw + 20, 6), "x4 (ramené à la même taille)", fill=inkc, font=font)
    y = 24
    for (title, fs1), (_, fs4), h in zip(rows1, rows4, heights):
        d.text((6, y + 4), title, fill=inkc, font=font)
        for col, (fs, k) in enumerate(((fs1, 1), (fs4, 4))):
            x = lab + col * (colw + 20)
            for f in fs:
                w_, h_ = f.shape[1] // k * Z, f.shape[0] // k * Z
                d.rectangle([x, y, x + w_ - 1, y + h_ - 1], fill=bg2)
                tile = Image.fromarray(np.ascontiguousarray(f)).resize((w_, h_), Image.NEAREST if k == 1 else Image.LANCZOS)
                img.alpha_composite(tile, (x, y))
                x += w_ + 6
        y += h
    os.makedirs(os.path.dirname(os.path.abspath(path)) or ".", exist_ok=True)
    img.save(path)
    print(path)


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--demo":
        _demo(sys.argv[2])
    elif len(sys.argv) == 1:
        _selfcheck()
    else:
        fail("usage: om_kit_cite.py [--demo FILE.png]")
