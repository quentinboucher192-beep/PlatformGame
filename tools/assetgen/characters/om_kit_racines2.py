"""Outremonde, les Racines suspendues, second wave « à rôle »: the drawing kit of its ten creatures and of its shots.

Not a creature (its name does not start with outremonde_: outremonde_sheets.py imports every outremonde_*.py as one). It imports
outremonde_common and adds its palette to it at import (REGIONS["racines2"], PAL["racines2"]); outremonde_common.py itself is not
touched. The design is in tools/assetgen/characters/atelier_outremonde/racines_roles/ (fiches/_style.md first).

THE MARKS OF THE FICHES GO IN AS THEY ARE. Each fiche gives its rest drawing (« DESSIN (image 0 de idle) ») as lines of marks, back to front:

    P #1f6b45 28,9 18,8 10,12 1,10 [fanion du haut]       a filled polygon through those PIXELS (taken whole)
    E #e08a2c 38,37 45,44 [drupe]                          the ellipse that fills the pixels 38..45 by 37..44
    T3 #6e4b36 27,48 29,28 29,6 [mât]                      a line 3 pixels thick through those pixels (T1 .. T6)
    EFFACE (transparent) ellipse 6,22 9,25 [alvéole 1]     a hole (also: EFFACE (transparent) P x,y x,y ...)

Paste them in a string, `lis(text)` reads them (lines that are not marks are skipped), and `dessine(cv, marks, ...)` draws them with flat
colours (no shading, no dither, no partial transparency at x1), then `finish(cv)` lays the single outline of 1 pixel #0b0f1e round the whole,
holes included. Every colour must be one of the style sheet (`ink` refuses any other). The same marks give the x1 and the x4: they are drawn
on the canvas (`Toile`, a TCanvas), never on the pixels of a finished frame.

A creature, complete (copy it, change the marks and the clips; its id and file: outremonde_<id>.py):

    \"\"\"Outremonde, les Racines suspendues (second wave): the Pieu (28x32, box 10x20), a stake with a tuft.\"\"\"
    from om_kit_racines2 import *  # noqa: F401,F403

    DESSIN = \"\"\"
    P #4a3228 11,30 12,11 16,11 17,30 [pieu]
    T1 #96704c 13,12 13,29 [arête]
    P #6fd58a 14,11 10,5 14,8 18,4 16,11 [crête : touffe]
    E #8a4a1c 12,17 16,21 [logement du coeur]
    E #ffc24a 13,18 15,20 [coeur]
    E #fff2b0 13,18 13,18 [point blanc]
    \"\"\"


    class Pieu(Bete):
        ID = "pieu"
        W, H = 28, 32
        BOX = (9, 12, 19, 32)                # x 9..19, y 12..32 of the frame: pivot [(9 + 19) // 2, 32]
        MARKS = lis(DESSIN)
        COEUR = ("logement du coeur", "coeur", "point blanc")   # the three marks of the heart, by their label
        CRETE = {"crête": [(14, 11), (12, 2), (14, 5), (16, 2), (16, 11)]}   # each crest mark erect: as many points as lying

        def rangees(self):                   # the rows; self.f(...) is one frame (dessine's arguments, and dx, dy, tilt)
            F = self.f
            tele = [F(crete=k, coeur=n, dx=d) for k, n, d in ((0.5, 1, 0), (1, 1, 0), (1, 2, 0), (1, 2, 1))]
            return [
                clip("idle", [F(), F(moves=[("crête", move(0, 1))]), F(coeur=1), F()], fps=6),
                clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.16]),
                clip("attack", [F(dx=2, coeur=1), F(dx=1), F()], durations=[0.06, 0.08, 0.1], events=[(0, "hit")]),
                clip("hurt", [F(dx=-2), F(dx=-1, coeur="h")], fps=12, loop=False),
                clip("death", [F(coeur=1, add=[fente([(14, 12), (14, 29)])]),          # cracked, the heart still n1, then out:
                               F(coeur=-1, cut=[Moitie((14, 0), (14, 32), -6, -1, about=(14, 31)), Moitie((14, 0), (14, 32), 6, about=(14, 31))])]
                     + [F(coeur=-2, cut=[Moitie((14, 0), (14, 32), -10 - 6 * k, -1, about=(14, 31), dy=k),    # its two halves part
                                         Moitie((14, 0), (14, 32), 10 + 6 * k, about=(14, 31), dy=k)]) for k in range(2)]
                     + [self.vide([eclat("#6e4b36", (10, 31)), eclat("#4a3228", (17, 31), -0.3)])], fps=10, loop=False),
            ]


    emit(Pieu, __name__)

The kit:
* Palette: `P = PAL["racines2"]` (five tones, light to dark, the style sheet's colours and nothing else): `P.bark` (c49a6c .. 2b1d1a), `P.leaf`
  (b9f5a8 .. 143d2c), `P.pale` (e9e2c4 cfe8c0 ...: the band of wax, pale wood), the lights `P.sap` (amber fff2b0 ffc24a e08a2c 8a4a1c 4a3228),
  `P.sap_green` (mint eafff4 7cf0a8 2fb98a ...), `P.spore` (pink ffe0f2 ff7cc0 c2408c 6e1f52 ...). The common pieces take them as they are
  (`spores`, `vein`, `heart`...). `ink("#rrggbb")`: the flat material of one colour of the style sheet (an exact colour at every scale).
  `STYLE`: those colours; `WAX` = "#e9e2c4", the band of wax (Cupule, Aubier, L'Écorcé, ONE band each, nothing else wears it).
* Marks: `lis(text)` -> [Mark]; `Mark` (kind "P", "E", "T", "X" a hole polygon, "XE" a hole ellipse; col; pts; w; label); made in code:
  `Pm(col, pts, label)`, `Em(col, x0, y0, x1, y1, label)`, `Tm(w, col, pts, label)`, `Xm(pts)`, `XEm(x0, y0, x1, y1)`, `Px(col, (x, y))` one pixel.
  A selector picks marks: a label (exact, or its start before « : » or « , »: "crête" picks « crête : deux pousses »), its index in the list,
  "*" all, or a tuple of selectors.
* `dessine(cv, marks, moves=(), cols=None, hide=(), coeur=0, kind=None, crete=0.0, erect=None, under=(), add=(), keep=None, heart=None)`: moves =
  [(selector, f)], each f a point function (below) applied in order to the points of the marks it picks (an ellipse: its centre, its radii
  through the local stretch); cols = {selector: "#hex"}; hide = selectors not drawn; coeur = the heart's level (below), heart = its three
  labels; crete 0 lying .. 1 erect, erect = {label: points erect} (the mark goes from its points to these, through `mix`); under / add = marks
  drawn first / last; keep = {selector: k}: only k of its pixels are kept (a fixed pattern of frame pixels: « la moitié des pixels de feuilles
  effacés »: keep={("fanion du haut", "fanion du milieu"): 0.5}); it comes off in patches of 3x3 frame pixels.
* Point functions (compose with `chain(f, g)`, in that order): `move(dx, dy)`, `turn(c, deg)` (positive: clockwise on the screen, x right y
  down), `scale(c, sx, sy)`, `along(a, b, dx, dy, p=1.0)` (moves a point by its share t^p of the way from a to b: the tips of a pennant that
  bend, a root that stretches), `toward(c, k)` (closer to c by the share k: what closes), `where(cond, f)` (f only for the points where cond(x, y)), `mix(a, b, t)`
  (two lists of points). A point function is also tried on whole sample grids (numpy arrays, for `Moitie`): write it with arithmetic.
* THE HEART, `coeur=`: 0 the rest drawing (n0); 1 (n1) one pixel bigger each side, still bright, its centre one pixel bigger in the clear tone (read apart from n2); 2 (n2) two pixels bigger, the
  clear tone inside a ring of 1 pixel of the bright tone; "h" (a hurt) the rest size in the clear tone; -1 out (#8a4a1c, #6e1f52, #1f6b45),
  -2 out at last (#4a3228, #4a3228, #143d2c). Its socket (logement) grows with it (n1: 1, n2: 2), so it stays set in the wood. Its colour is read on its mark (ambre ffc24a, rose ff7cc0, menthe 7cf0a8): `COEURS`. The heart
  sunk in a back (Aubier, L'Écorcé): its wound #2b1d1a is an ordinary mark drawn just before, `plaie=` the margin it keeps round n2 (it grows
  with the heart, so that the heart stays sunk in it, never laid on).
* `Toile(W, H, rot=, center=, offset=, cut=)`: the canvas; `cut` a `Moitie` or a list of them: only what lies on one side of a line is drawn
  (the plant that splits). `Moitie(a, b, deg=0.0, side=1, about=None, dx=0, dy=0, drop=0, also=())`: what lies on your left hand as you walk
  from a to b (a line drawn downwards: its right part; rightwards: its upper part; side=-1 the other), and on the sides of the lines of `also`
  [(a, b, side)]; turned by `deg` round `about` (a by default), moved by dx, dy + drop (pixels). Two halves of one frame: two `Toile`, `over(...)` of both.
* The death of the region (the heart out from frame 1 or 2, the plant splits, a few chips are left; each fiche says what goes where):
  `fente(pts, col="#2b1d1a", w=1)` the dark crack (a T mark, laid only over what is drawn), `eclat(col, c, ang=0.0, size=2)` a chip of 3 to 5 pixels lying on the ground,
  `miettes(col, pts)` loose pixels, `etincelles(col, c, r, n=6, turn_=0.0)` points in a ring (« s'ouvre en étincelles »). `Bete.vide(marks)` a
  frame with nothing but those marks (the last frames). `tombe(c, deg, dy)`: what falls over round its foot c and comes down dy.
* `Bete`: the base of the creatures: W, H, BOX, MARKS, COEUR (three labels), CRETE ({label: erect points}), `f(**kw)` one frame (dessine's
  arguments, and dx, dy, tilt (degrees, round `center`, the pivot by default), cut), `vide(marks)`, `rangees()` the clips, `REGION` "racines"
  by default; SHIFT = (sx, sy): the fiche's drawing moved in its frame when its rest drawing touches an edge (a frame pixel there would lose
  its outline as soon as the beast leans): give BOX already moved (the pivot moves with it: say it in the notes of integration).
  `clips()` notes the frames that reach the left, the right or the top edge. Clips: `idle`, `hurt` and `death` are REQUIRED (the build
  refuses a sheet without them), then those of the fiche in its order (walk or move, telegraph, attack, summon, run...). A tremble of 1
  pixel: `dx=1` (or -1) on the frame. A rim round a piece (« drupe bordée #fff2b0 »): the same E one pixel bigger in that colour, in `add`
  just before the piece drawn again.
* `under` and `add` take marks or lists of marks (`miettes`, `etincelles`, `eclat` all fit). A selector that picks no mark stops the build
  (a misspelt label would otherwise do nothing).
* The x4: the same marks on a canvas 4 times finer, sampled 2x2 (as every x4 of the bestiary): its colours are flat but at the edges
  between two colours and at the outline, where they blend; the x1 is flat everywhere (the self-check measures it).
* Animation helpers: `tremble(i, n, last=2, amp=1.0)` (common), `ombre(img)` the silhouette of a frame (what the bestiary shows of a creature
  not met), `annonce(img, a=180)` the frame under the engine's telegraph glow (additive 255, 60, 90, alpha 60 to 180: EnemyAttacks.cpp).
* Shots (tools/assetgen/outremonde_projectiles_racines_roles.py): 16x16 frames drawn the same way, `Toile(16, 16)`, `dessine`, `finish`.

    python3 tools/assetgen/characters/om_kit_racines2.py                the self-check (the example above, x1 and x2, in memory)
    python3 tools/assetgen/characters/om_kit_racines2.py --demo F.png   the kit's demonstration sheet (x1 enlarged, then x4), out of the repository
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

# ------------------------------------------------------------------ palette (_style.md, « CE QUI RESTE des Racines »)
om.REGIONS["racines2"] = dict(
    bark=["#c49a6c", "#96704c", "#6e4b36", "#4a3228", "#2b1d1a"],
    leaf=["#b9f5a8", "#6fd58a", "#2f9a5c", "#1f6b45", "#143d2c"],
    pale=["#e9e2c4", "#cfe8c0", "#c49a6c", "#96704c", "#6e4b36"],
    sap=["#fff2b0", "#ffc24a", "#e08a2c", "#8a4a1c", "#4a3228"],
    sap_green=["#eafff4", "#7cf0a8", "#2fb98a", "#1f6b45", "#143d2c"],
    spore=["#ffe0f2", "#ff7cc0", "#c2408c", "#6e1f52", "#4a3228"])
om.PAL["racines2"] = om.Pal("racines2")
PAL = om.PAL
P = PAL["racines2"]
LINE = "#0b0f1e"
STYLE = ("#2b1d1a", "#4a3228", "#6e4b36", "#96704c", "#c49a6c", "#143d2c", "#1f6b45", "#2f9a5c", "#6fd58a", "#b9f5a8", "#cfe8c0", "#e9e2c4",
         "#8a4a1c", "#e08a2c", "#ffc24a", "#fff2b0", "#2fb98a", "#7cf0a8", "#eafff4", "#6e1f52", "#c2408c", "#ff7cc0", "#ffe0f2", LINE)
WAX = "#e9e2c4"
# 2.236, the mounts of L'Outremonde: a creature of the Lacs du dessous drawn with this kit (the Ondoyelle) takes the colours of
# its region (PAL["lacs"] of outremonde_common: the pale flesh, the water, the gills, the coral heart), and only it: `STYLE_LACS`
# is added to what `ink` accepts, the Racines' own sheet is unchanged.
STYLE_LACS = ("#a89ca0", "#857984", "#574c5b", "#2f2836", "#87a0a9", "#627f8c", "#3b5766", "#203543", "#b04a5c", "#5e1f33",
              "#ffe6df", "#ff9a8c", "#6b1f2a", "#2c1f26")
# 2.242, the lava mount of La Forge noyée (the Scorielle): the colours of its region (PAL["forge"] of outremonde_common: its iron,
# its scale, its embers, its eye), added as the Lacs' were; the other sheets are unchanged.
STYLE_FORGE = ("#87939d", "#5b656e", "#3b4249", "#23282e", "#121417", "#bb8272", "#955851", "#6e3a3d", "#45222a", "#24131a",
               "#ff7a3a", "#c2481c", "#5a1a0c", "#fff2d0", "#ff9a3a", "#d8b45c", "#0e0b0d", "#cfc6b0", "#857b6a")
# 2.241, the diving mount of Les Lacs du dessous (the Plombeline): the limestone and the cave pearls of the Lacs (PAL["lacs"].tuf,
# .nacre of outremonde_common), added as the Forge's were; the other sheets are unchanged.
STYLE_LACS2 = ("#a49d8f", "#969085", "#77726a", "#4b4742", "#292826", "#a39fab", "#9690a2", "#837f95", "#5b586f", "#38364a")
COEURS = {  # bright, clear, out, out at last
    "ambre": ("#ffc24a", "#fff2b0", "#8a4a1c", "#4a3228"),
    "rose": ("#ff7cc0", "#ffe0f2", "#6e1f52", "#4a3228"),
    "menthe": ("#7cf0a8", "#eafff4", "#1f6b45", "#143d2c"),
    "corail": ("#ff9a8c", "#ffe6df", "#6b1f2a", "#2c1f26"),  # 2.236: the Lacs' heart (outremonde_common, PAL["lacs"].coral)
    "braise": ("#ff9a3a", "#fff2d0", "#c2481c", "#5a1a0c")}  # 2.242: the Forge's heart (PAL["forge"].flare)


class _Coeurs(dict):
    """2.248: the Sables and the Lacs both named their heart `venin`, and the kit imported last won without a word (the other's
    creatures then failed to build): a heart's name is taken once."""

    def __setitem__(self, name, value):
        if name in self and tuple(self[name]) != tuple(value):
            fail("racines2: the heart %r is already %s: give this one another name" % (name, self[name][0]))
        dict.__setitem__(self, name, value)


COEURS = _Coeurs(COEURS)

_LIGHT = {"#ffc24a", "#fff2b0", "#ff7cc0", "#ffe0f2", "#7cf0a8", "#eafff4", "#e08a2c", "#ff9a8c", "#ffe6df", "#ff9a3a", "#fff2d0",
          "#ff7a3a"}
_INKS = {}


def ink(col, bare=False):
    """The flat material of one colour of the style sheet: the same colour at every scale and under any inner line (there is none here);
    `bare`: without the outline (a mote that must not thicken)."""
    col = col.lower()
    if col not in STYLE and col not in STYLE_LACS and col not in STYLE_FORGE and col not in STYLE_LACS2:
        fail("racines2: %s is not a colour of the style sheet (_style.md)" % col)
    key = (col, bare)
    if key not in _INKS:
        _INKS[key] = raster.Mat([om.hex_rgba(col)] * 5, outline=None if bare else om.hex_rgba(LINE), emissive=col in _LIGHT,
                                thresholds=om.TH, name="r2_" + col[1:])
    return _INKS[key]


# ------------------------------------------------------------------ marks
class Mark:
    """One mark of a fiche: kind "P" (polygon), "E" (ellipse, pts = its two corners), "T" (a line `w` thick), "X" / "XE" (holes); `bare`:
    no outline of its own (pixels laid on the silhouette)."""
    __slots__ = ("kind", "col", "pts", "w", "label", "bare", "decal")

    def __init__(self, kind, col, pts, w=1, label="", bare=False, decal=False):
        self.kind, self.col, self.pts, self.w, self.label, self.bare = kind, col and col.lower(), [tuple(map(float, q)) for q in pts], w, label, bare
        self.decal = decal

    def __repr__(self):
        return "Mark(%s%s %s %s [%s])" % (self.kind, self.w if self.kind == "T" else "", self.col, self.pts, self.label)

    def copy(self, **kw):
        m = Mark(self.kind, self.col, self.pts, self.w, self.label, self.bare, self.decal)
        for k, v in kw.items():
            setattr(m, k, v)
        return m


def Pm(col, pts, label="", bare=False):
    return Mark("P", col, pts, 1, label, bare)


def Em(col, x0, y0, x1, y1, label="", bare=False):
    return Mark("E", col, [(x0, y0), (x1, y1)], 1, label, bare)


def Tm(w, col, pts, label="", bare=False):
    return Mark("T", col, pts, w, label, bare)


def Px(col, q, label="", bare=False):
    return Mark("E", col, [q, q], 1, label, bare)


def Xm(pts, label=""):
    return Mark("X", None, pts, 1, label)


def XEm(x0, y0, x1, y1, label=""):
    return Mark("XE", None, [(x0, y0), (x1, y1)], 1, label)


_NUM = r"-?\d+(?:\.\d+)?"
_PT = re.compile(r"(%s),(%s)" % (_NUM, _NUM))
_MARK = re.compile(r"^\s*(P|E|T([1-6])|EFFACE\s*\(transparent\)\s*(ellipse|P|polygone))\s+(#[0-9a-fA-F]{6}\s+)?((?:%s,%s\s*)+)(?:\[(.*?)\])?\s*$" % (_NUM, _NUM))


def lis(text):
    """The marks of a fiche's drawing, in order (the lines that are not marks are skipped)."""
    out = []
    for line in text.splitlines():
        m = _MARK.match(line)
        if not m:
            continue
        head, w, hole, col, pts, label = m.groups()
        pts = [(float(a), float(b)) for a, b in _PT.findall(pts)]
        label = (label or "").strip()
        if hole:
            out.append(Mark("XE" if hole == "ellipse" else "X", None, pts, 1, label))
        elif not col:
            fail("racines2: a mark without a colour: %r" % line.strip())
        else:
            out.append(Mark("E" if head == "E" else "P" if head == "P" else "T", col.strip(), pts, int(w) if w else 1, label))
    return out


def _key(label):
    return re.split(r"\s*[:,(]\s*", label, maxsplit=1)[0].strip()


def picks(sel, i, mark):
    """Whether the selector `sel` picks the mark `mark`, the `i`-th of its list."""
    if isinstance(sel, (tuple, list, set, frozenset)):
        return any(picks(s, i, mark) for s in sel)
    if sel == "*":
        return True
    if isinstance(sel, int):
        return sel == i
    return sel == mark.label or sel == _key(mark.label)


# ------------------------------------------------------------------ point functions
def move(dx, dy):
    return lambda q: (q[0] + dx, q[1] + dy)


def turn(c, deg):
    a = math.radians(deg)
    ca, sa = math.cos(a), math.sin(a)
    return lambda q: (c[0] + (q[0] - c[0]) * ca - (q[1] - c[1]) * sa, c[1] + (q[0] - c[0]) * sa + (q[1] - c[1]) * ca)


def scale(c, sx, sy=None):
    sy = sx if sy is None else sy
    return lambda q: (c[0] + (q[0] - c[0]) * sx, c[1] + (q[1] - c[1]) * sy)


def along(a, b, dx, dy, p=1.0):
    """Moves each point by its share t ** p of (dx, dy), t its place between a (0) and b (1), clamped."""
    ex, ey = b[0] - a[0], b[1] - a[1]
    ll = max(1e-6, ex * ex + ey * ey)

    def f(q):
        t = min(1.0, max(0.0, ((q[0] - a[0]) * ex + (q[1] - a[1]) * ey) / ll)) ** p
        return (q[0] + dx * t, q[1] + dy * t)
    return f


def toward(c, k):
    return lambda q: (q[0] + (c[0] - q[0]) * k, q[1] + (c[1] - q[1]) * k)


def where(cond, f):
    """`f` only for the points for which cond(x, y) holds (a root, the tip of a polygon): where(lambda x, y: x > 33 and y > 58, move(3, 0))."""
    return lambda q: f(q) if cond(q[0], q[1]) else q


def chain(*fs):
    def f(q):
        for g in fs:
            q = g(q)
        return q
    return f


def mix(a, b, t):
    if len(a) != len(b):
        fail("racines2: mix of %d and %d points" % (len(a), len(b)))
    return [(p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t) for p, q in zip(a, b)]


def tombe(c, deg, dy=0.0, dx=0.0):
    """What falls over round its foot `c` by `deg` degrees and comes down `dy` pixels."""
    return chain(turn(c, deg), move(dx, dy))


# ------------------------------------------------------------------ the canvas
class Moitie:
    """A piece of a frame: what lies on one side of the line a->b (side=1: on your left hand as you walk from a to b on the screen, so the
    right part for a line drawn downwards, the upper part for a line drawn rightwards; -1 the other side), and on the given sides of the
    lines of `also` [(a, b, side), ...] (a piece cut by two lines); turned by `deg` round `about` (a) and moved by (dx, dy + drop)."""

    def __init__(self, a, b, deg=0.0, side=1, about=None, dx=0.0, dy=0.0, drop=0.0, also=()):
        self.a, self.b, self.deg, self.side, self.about, self.dx, self.dy = a, b, deg, side, about or a, dx, dy + drop
        self.also = list(also)

    def f(self):
        return chain(turn(self.about, self.deg), move(self.dx, self.dy))

    def inside(self, x, y):
        ok = True
        for (ax, ay), (bx, by), side in [(self.a, self.b, self.side)] + self.also:
            ok = ok & (((by - ay) * (x - ax) - (bx - ax) * (y - ay)) * side >= 0)
        return ok


class Toile(TCanvas):
    """A TCanvas that can keep only one side of a line (`cut`, a Moitie: tested on the drawing's own coordinates, before the move of the half)."""

    def __init__(self, w, h, rot=0.0, center=(0.0, 0.0), offset=(0.0, 0.0), scale=(1.0, 1.0), cut=None):
        super().__init__(w, h, rot=rot, center=center, offset=offset, scale=scale)
        self.cut = cut
        self._local = None

    def local(self):
        """Where each sample comes from in the drawing (the inverse of the transform)."""
        if self._local is None:
            x, y = self.px - self.t_off[0] - self.t_c[0], self.py - self.t_off[1] - self.t_c[1]
            if self.t_rot:
                c, s = math.cos(-self.t_rot), math.sin(-self.t_rot)
                x, y = x * c - y * s, x * s + y * c
            self._local = (self.t_c[0] + x / self.t_s[0], self.t_c[1] + y / self.t_s[1])
        return self._local

    def put(self, mask, inten, mat, bias=0.0, decal=False, clip=None, within=None):
        if self.cut is not None and getattr(self, "_cutmask", None) is not None:
            mask = mask & self._cutmask
        return super().put(mask, inten, mat, bias, decal, clip, within)


def _motif(cv, k, seed=1, cell=3):
    """A fixed pattern of patches of `cell` x `cell` FRAME pixels, the share `k` of them True: the same pixels at every scale; patches,
    not lone pixels, so that what crumbles comes off in pieces (lone pixels would each get their outline: noise)."""
    ix, iy = np.floor(cv.px / cell).astype(np.int64), np.floor(cv.py / cell).astype(np.int64)
    h = (ix * 73856093) ^ (iy * 19349663) ^ (seed * 83492791)
    h = (h ^ (h >> 13)) * 1274126177
    return ((h >> 7) & 1023) < int(1024 * k)


def _stretch(f, c):
    e = 0.5
    ax, ay = f((c[0] + e, c[1])), f((c[0] - e, c[1]))
    bx, by = f((c[0], c[1] + e)), f((c[0], c[1] - e))
    jx, jy = ((ax[0] - ay[0]) / (2 * e), (ax[1] - ay[1]) / (2 * e)), ((bx[0] - by[0]) / (2 * e), (bx[1] - by[1]) / (2 * e))
    return math.hypot(*jx), math.hypot(*jy), math.atan2(jx[1], jx[0])


def _grow(m, k):
    (x0, y0), (x1, y1) = m.pts
    return m.copy(pts=[(x0 - k, y0 - k), (x1 + k, y1 + k)])


def _raster(cv, m, f, clip=None):
    """Draws the mark `m` through the point function `f` (None: as it is) on `cv`; returns its mask."""
    f = f or (lambda q: q)
    if m.kind in ("E", "XE"):
        (x0, y0), (x1, y1) = m.pts
        c = ((x0 + x1 + 1) / 2.0, (y0 + y1 + 1) / 2.0)
        sx, sy, ang = _stretch(f, c)
        rx, ry = (x1 - x0 + 1) / 2.0 * sx, (y1 - y0 + 1) / 2.0 * sy
        q = cv.T(f(c))
        dx, dy = cv.px - q[0], cv.py - q[1]
        a = ang + cv.t_rot
        ca, sa = math.cos(a), math.sin(a)
        u, v = (dx * ca + dy * sa) / max(rx, 1e-3), (-dx * sa + dy * ca) / max(ry, 1e-3)
        mask = u * u + v * v <= 1.0 + 1e-6
    elif m.kind in ("P", "X"):
        mask = _cells(cv, [f(q) for q in m.pts])
    else:  # T: through the pixels' middles (an even width: on their corners)
        o = 0.5 if m.w % 2 else 0.0
        pts = [cv.T(f((x + o, y + o))) for x, y in m.pts]
        if cv.R == 1 and m.w == 1:
            probe = raster.Canvas(cv.w, cv.h)
            for a, b in zip(pts[:-1], pts[1:]) if len(pts) > 1 else ((pts[0], pts[0]),):
                probe.line(a, b, ink(m.col), 0.9)
            mask = probe.mat >= 0
        else:
            r = m.w / 2.0 if (m.w < 2 or cv.R > 1) else m.w / 2.0 - 0.05
            mask = np.zeros(cv.mat.shape, bool)
            for a, b in zip(pts[:-1], pts[1:]) if len(pts) > 1 else ((pts[0], pts[0]),):
                ex, ey = b[0] - a[0], b[1] - a[1]
                ll = ex * ex + ey * ey
                qx, qy = cv.px - a[0], cv.py - a[1]
                t = np.clip((qx * ex + qy * ey) / ll, 0, 1) if ll > 1e-9 else 0.0
                mask |= np.hypot(qx - t * ex, qy - t * ey) <= r
    if m.kind in ("X", "XE"):
        cv.erase(mask)
        return mask
    if clip is not None:
        mask = mask & clip
    cv.part(line=False)
    return cv.put(mask, T[0], ink(m.col, m.bare), decal=m.decal)


def _heart_marks(marks, heart, level, plaie=1):
    """The marks of the heart at `level` (see the docstring), in place of its rest marks: {index: [marks]}."""
    lab = dict(zip(("logement", "coeur", "centre"), heart))
    at = {}
    for i, m in enumerate(marks):
        for k, v in lab.items():
            if v is not None and m.label == v:
                at[k] = i
    if "coeur" not in at:
        fail("racines2: no heart mark labelled %r" % lab["coeur"])
    core = marks[at["coeur"]]
    kind = next((k for k, v in COEURS.items() if v[0] == core.col or v[1] == core.col), None)
    if kind is None:
        fail("racines2: the heart's colour %s is none of %s" % (core.col, ", ".join(v[0] for v in COEURS.values())))
    vif, clair, out1, out2 = COEURS[kind]
    rep = {}
    if level in (0, None):
        return rep, kind
    if level == "h":
        rep[at["coeur"]] = [core.copy(col=clair)]
        if "centre" in at:
            rep[at["centre"]] = [marks[at["centre"]].copy(col=clair)]
        return rep, kind
    if level in (-1, -2):
        col = out1 if level == -1 else out2
        rep[at["coeur"]] = [core.copy(col=col)]
        if "centre" in at:
            rep[at["centre"]] = [marks[at["centre"]].copy(col=col)]
        return rep, kind
    if "logement" in at:  # its socket grows with it: the heart stays set in it, never laid on
        rep[at["logement"]] = [_grow(marks[at["logement"]], level)]
    if level == 1:  # n1: one pixel bigger, still its bright tone, its centre one pixel bigger in the clear tone (a heart without centre:
        rep[at["coeur"]] = [_grow(core, 1).copy(col=vif)]  # its clear core is the rest heart less 1 px): it must not read as n2
        if "centre" in at:
            rep[at["centre"]] = [_grow(marks[at["centre"]], 1).copy(col=clair)]
        else:
            rep[at["coeur"]].append(_grow(core, -1).copy(col=clair))
    elif level == 2:
        rep[at["coeur"]] = [_grow(core, 2).copy(col=vif), _grow(core, 1).copy(col=clair)]
        if "centre" in at:
            rep[at["centre"]] = []
    else:
        fail("racines2: heart level %r (0, 1, 2, 'h', -1, -2)" % (level,))
    for i, m in enumerate(marks):  # a wound round a sunk heart keeps its margin round the grown heart
        if m.label.startswith("plaie") and m.kind == "E":
            rep.setdefault(i, [_grow(m, level if plaie else 0)])
    return rep, kind


def dessine(cv, marks, moves=(), cols=None, hide=(), coeur=0, heart=None, crete=0.0, erect=None, under=(), add=(), keep=None, plaie=True):
    """Draws `marks` on `cv` (see the docstring). Returns the masks drawn, by index."""
    flat = lambda xs: [m for x in xs for m in (x if isinstance(x, (list, tuple)) else [x])]  # noqa: E731
    under, add = flat(under), flat(add)
    hide = (hide,) if isinstance(hide, (str, int)) else hide
    for name, sels in (("moves", [s for s, _ in moves]), ("cols", list(cols or ())), ("hide", list(hide)), ("keep", list(keep or ())),
                       ("crete", list(erect or ()) if crete else [])):
        for sel in sels:
            for one in sel if isinstance(sel, (tuple, list, set, frozenset)) else [sel]:
                if isinstance(one, str) and one != "*" and not any(picks(one, i, m) for i, m in enumerate(marks)):
                    fail("racines2: the selector %r of %s picks no mark (labels: %s)" % (one, name, ", ".join(sorted({_key(m.label) for m in marks}))))
    rep = {}
    if heart and coeur not in (0, None):
        rep, _ = _heart_marks(marks, heart, coeur, plaie)
    cut = cv.cut if isinstance(cv, Toile) and cv.cut is not None else None
    halves = cut if isinstance(cut, (list, tuple)) else [cut] if cut is not None else [None]
    out = {}
    for h in halves:
        if h is not None:
            lx, ly = cv.local()
            cv._cutmask = None
            fh = h.f()
            # the half's samples: those whose point, moved back from the half's place, lies on its side of the line
            back = chain(move(-h.dx, -h.dy), turn(h.about, -h.deg))
            bx, by = back((lx, ly))
            cv._cutmask = h.inside(bx, by)
        else:
            fh = None
        seq = [(None, m) for m in under] + [(i, m) for i, m in enumerate(marks)] + [(None, m) for m in add]
        for i, m in seq:
            if i is not None and any(picks(s, i, m) for s in hide):
                continue
            for mk in rep.get(i, [m]) if i is not None else [m]:
                pts_f = []
                for s, f in moves:
                    if i is not None and picks(s, i, m):
                        pts_f.append(f)
                if erect and crete and i is not None:
                    for s, pts in erect.items():
                        if picks(s, i, m):
                            if mk.kind == "E":
                                fail("racines2: an erect crest is a P or a T, not %r" % m.label)
                            mk = mk.copy(pts=mix(mk.pts, pts, crete))
                if cols and i is not None:
                    for s, c in cols.items():
                        if picks(s, i, m):
                            mk = mk.copy(col=c)
                if fh is not None:
                    pts_f.append(fh)
                f = chain(*pts_f) if pts_f else None
                clip = None
                if keep and i is not None:
                    for s, k in keep.items():
                        if picks(s, i, m):
                            clip = _motif(cv, k, seed=i + 1)
                out[i] = _raster(cv, mk, f, clip)
        if cut is not None:
            cv._cutmask = None
    return out


# ------------------------------------------------------------------ the death of the region
def fente(pts, col="#2b1d1a", w=1):
    """The dark crack that opens the plant (a T mark)."""
    m = Tm(w, col, pts, "fente")
    m.decal = True  # only over what is drawn: it never passes the silhouette
    return m


def eclat(col, c, ang=0.0, size=2):
    """A chip lying on the ground, its foot at `c` (pixels): 3 to 5 pixels, never round."""
    x, y = c
    s = size
    pts = [(x - s, y), (x - s + 1, y - 1), (x + s, y - 1 - (s > 2)), (x + s, y)]
    if ang:
        pts = [turn(c, math.degrees(ang))(q) for q in pts]
    return Pm(col, pts, "éclat")


def miettes(col, pts, bare=False):
    return [Px(col, q, "miette", bare) for q in pts]


def etincelles(col, c, r, n=6, turn_=0.0, bare=False):
    """`n` points in a ring of radius `r` round `c`: what bursts into sparks."""
    return [Px(col, (round(c[0] + r * math.cos(TAU * (k + turn_) / n)), round(c[1] + r * math.sin(TAU * (k + turn_) / n))), "étincelle", bare)
            for k in range(n)]


# ------------------------------------------------------------------ frames
def ombre(img, col=(44, 62, 56, 255)):
    """The silhouette of a frame: what the bestiary shows of a creature not met."""
    out = np.zeros_like(img)
    sel = img[..., 3] > 0
    out[sel] = col
    out[..., 3] = img[..., 3]
    return out


def annonce(img, a=180):
    """The frame under the engine's telegraph glow: additive (255, 60, 90) at alpha `a` (60 .. 180, EnemyAttacks.cpp)."""
    out = img.astype(np.float32)
    k = a / 255.0
    out[..., :3] += out[..., :3] * np.array([255, 60, 90], np.float32) / 255.0 * k
    out[..., :3] = np.clip(out[..., :3], 0, 255)
    return out.astype(np.uint8)


class Bete:
    """The base of a creature of this wave (see the docstring)."""
    REGION = "racines"
    MARKS = []
    COEUR = None
    CRETE = None
    CENTER = None
    SHIFT = (0, 0)   # the whole drawing moved in its frame (a fiche whose rest drawing touches an edge: BOX moves with it)

    def f(self, dx=0, dy=0, tilt=0.0, center=None, cut=None, **kw):
        """One frame: the marks drawn by `dessine(**kw)`, the whole moved by (dx, dy) and turned by `tilt` degrees round `center`
        (the pivot by default). `cut`: a Moitie, or a list of them (each half drawn on its own canvas, then laid together)."""
        c = center or self.CENTER or ((self.BOX[0] + self.BOX[2]) // 2, self.BOX[3])
        kw.setdefault("heart", self.COEUR)
        if self.CRETE:
            kw.setdefault("erect", self.CRETE)
        if isinstance(cut, (list, tuple)):
            return over(*[self.f(dx, dy, tilt, center, h, **kw) for h in cut])
        c = (c[0] - self.SHIFT[0], c[1] - self.SHIFT[1]) if center is None and self.CENTER is None else c
        cv = Toile(self.W, self.H, rot=math.radians(tilt), center=c, offset=(dx + self.SHIFT[0], dy + self.SHIFT[1]), cut=cut)
        dessine(cv, kw.pop("marks", self.MARKS), **kw)
        return finish(cv)

    def vide(self, marks):
        """A frame with nothing but `marks` (the last frames of a death)."""
        cv = Toile(self.W, self.H, offset=self.SHIFT)
        dessine(cv, [], add=marks)
        return finish(cv)

    def clips(self):
        rows = self.rangees()
        touch = {}
        for name, frames, _ in rows:
            for i, img in enumerate(frames):
                for side, line in (("left", img[:, 0, 3]), ("right", img[:, -1, 3]), ("top", img[0, :, 3])):
                    if line.any():
                        touch.setdefault(side, []).append("%s %d" % (name, i))
        for side, where_ in touch.items():  # the fiches fix the frames: a rest drawing that reaches an edge is theirs
            print("racines2: note %s: the %s edge is reached in %s" % (self.ID, side, ", ".join(where_)))
        return rows

    def rangees(self):
        raise NotImplementedError


__all__ = [n for n in om.__all__ if n not in ("PAL",)] + [
    "om", "raster", "PAL", "P", "LINE", "STYLE", "STYLE_LACS", "STYLE_FORGE", "STYLE_LACS2", "WAX", "COEURS", "ink", "Mark", "Pm", "Em", "Tm", "Px", "Xm", "XEm", "lis", "picks",
    "move", "turn", "scale", "along", "where", "toward", "chain", "mix", "tombe", "Moitie", "Toile", "dessine", "fente", "eclat", "miettes",
    "etincelles", "ombre", "annonce", "Bete"]


# ------------------------------------------------------------------ the self-check and the demonstration
_EXAMPLE = '''
P #4a3228 11,30 12,11 16,11 17,30 [pieu]
T1 #96704c 13,12 13,29 [arête]
P #6fd58a 14,11 10,5 14,8 18,4 16,11 [crête : touffe]
E #8a4a1c 12,17 16,21 [logement du coeur]
E #ffc24a 13,18 15,20 [coeur]
E #fff2b0 13,18 13,18 [point blanc]
'''


class _Pieu(Bete):
    ID = "r2_pieu"
    W, H = 28, 32
    BOX = (9, 12, 19, 32)
    MARKS = lis(_EXAMPLE)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête": [(14, 11), (12, 2), (14, 5), (16, 2), (16, 11)]}

    def rangees(self):
        F = self.f
        tele = [F(crete=k, coeur=n, dx=d) for k, n, d in ((0.5, 1, 0), (1, 1, 0), (1, 2, 0), (1, 2, 1))]
        return [
            clip("idle", [F(), F(moves=[("crête", move(0, 1))]), F(coeur=1), F()], fps=6),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.16]),
            clip("attack", [F(dx=2, coeur=1), F(dx=1), F()], durations=[0.06, 0.08, 0.1], events=[(0, "hit")]),
            clip("hurt", [F(dx=-2), F(dx=-1, coeur="h")], fps=12, loop=False),
            clip("death", [F(coeur=1, add=[fente([(14, 12), (14, 29)])]), F(coeur=-1, cut=[Moitie((14, 0), (14, 32), -6, -1, about=(14, 31)),
                                                                                           Moitie((14, 0), (14, 32), 6, about=(14, 31))])]
                 + [F(coeur=-2, cut=[Moitie((14, 0), (14, 32), -10 - 6 * k, -1, about=(14, 31), dy=k),
                                     Moitie((14, 0), (14, 32), 10 + 6 * k, about=(14, 31), dy=k)]) for k in range(2)]
                 + [self.vide([eclat("#6e4b36", (10, 31)), eclat("#4a3228", (17, 31), -0.3)])], fps=10, loop=False),
        ]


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
    worst = 1.0
    a = _at(1, lambda: om.make(_Pieu))
    b = _at(2, lambda: om.make(_Pieu))
    for (name, fa, _), (_, fb, _) in zip(a.rows, b.rows):
        for i, (x, y) in enumerate(zip(fa, fb)):
            if y.shape != (x.shape[0] * 2, x.shape[1] * 2, 4):
                fail("self-check: %s %d: the x2 frame is not twice the x1" % (name, i))
            worst = min(worst, om._likeness(x, y, 2))
    for img in (f for _, fs, _ in a.rows for f in fs):  # every colour of the x1 is of the style sheet, every alpha 0 or 255
        cols = {"#%02x%02x%02x" % tuple(int(v) for v in px[:3]) for px in img[img[..., 3] > 0]}
        if not cols <= set(STYLE) or not set(np.unique(img[..., 3])) <= {0, 255}:
            fail("self-check: colours or alpha outside the style sheet: %s" % sorted(cols - set(STYLE)))
    for t in ("P #2f9a5c 1,1 4,1 4,4 [a]", "E #ffc24a 2,2 5,5 [b]", "T2 #6e4b36 1,1 9,9 [c]", "EFFACE (transparent) ellipse 3,3 4,4 [d]"):
        if len(lis(t)) != 1:
            fail("self-check: %r is not read" % t)
    print("om_kit_racines2: self-check passed (x2 likeness %d %%, %d marks in the example)" % (100 * worst, len(_Pieu.MARKS)))


def _demo(path):
    """The demonstration sheet: palette, the marks, the heart at its six levels in its three colours, a crest lying / half / erect, the band of
    wax, a heart sunk in a back, the little test beast (every clip), its shadow and its telegraph under the engine's glow; x1 enlarged x6,
    then the same drawings at x4 shown at the same size."""
    from PIL import Image, ImageDraw, ImageFont
    Z = 6
    try:  # a font with the accents (the default one has none)
        font = ImageFont.truetype(os.path.join(HERE, "..", "..", "..", "assets", "fonts", "ChakraPetch-SemiBold.ttf"), 13)
    except OSError:
        font = None
    bg, bg2, _, inkc = om.BACKDROPS["racines"]

    def tiles(scale):
        out = []  # (title, [frames]) at this scale
        cv = None

        def one(w, h, marks, **kw):
            c = Toile(w, h)
            dessine(c, marks, **kw)
            return finish(c)

        sw = []
        for fam in ("bark", "leaf", "pale", "sap", "sap_green", "spore"):
            marks = [Pm(col, [(1 + 3 * k, 1), (3 + 3 * k, 1), (3 + 3 * k, 6), (1 + 3 * k, 6)]) for k, col in enumerate(om.REGIONS["racines2"][fam])]
            sw.append(one(17, 8, marks))
        out.append(("palette: écorce, feuille, bois pâle, ambre, menthe, rose", sw))
        marks = lis("""P #2f9a5c 2,13 8,2 14,13 [P]
T1 #143d2c 8,4 8,12 [T1]""")
        out.append(("P, E, T1..T6, EFFACE", [one(17, 16, marks), one(17, 16, lis("E #e08a2c 2,2 14,13 [E]\nE #ffc24a 4,4 8,8 [r]")),
                                              one(17, 16, [Tm(w, "#6e4b36", [(2, 2 + 2 * w), (14, 1 + 2 * w)]) for w in range(1, 7)][::-1]),
                                              one(17, 16, lis("P #4a3228 1,1 15,1 15,14 1,14 [bloc]\nEFFACE (transparent) ellipse 4,4 11,10 [trou]"))]))
        heart = ("logement du coeur", "coeur", "point blanc")
        for kind, (vif, clair, o1, o2) in COEURS.items():
            hm = lis("""P #6e4b36 1,1 16,1 16,16 1,16 [bois]
E #8a4a1c 4,4 12,12 [logement du coeur]
E %s 5,5 11,11 [coeur]
E %s 6,6 8,8 [point blanc]""" % (vif, clair))
            out.append(("coeur %s: n0, n1, n2, coup, éteint, éteint" % kind, [one(18, 18, hm, coeur=n, heart=heart) for n in (0, 1, 2, "h", -1, -2)]))
        back = lis("""P #4a3228 1,3 20,1 22,20 2,20 [dos]
T2 #e9e2c4 2,8 21,6 [bande de cire]
E #2b1d1a 6,9 15,18 [plaie sombre autour du coeur]
E #8a4a1c 7,10 14,17 [logement du coeur]
E #ffc24a 8,11 13,16 [coeur]
E #fff2b0 9,12 10,13 [point blanc]""")
        out.append(("coeur enfoncé dans le dos (plaie), bande de cire: n0, n1, n2", [one(24, 22, back, coeur=n, heart=heart) for n in (0, 1, 2)]))
        cr = lis("""P #6e4b36 8,15 8,9 12,9 12,15 [souche]
P #b9f5a8 10,9 3,8 6,7 2,6 9,7 [crête : couchée]""")
        erect = {"crête": [(10, 9), (7, 1), (9, 4), (12, 0), (11, 9)]}
        out.append(("crête couchée, à mi-hauteur, dressée", [one(16, 16, cr, crete=k, erect=erect) for k in (0, 0.5, 1)]))
        out.append(("mort type: fente, moitiés, éclats, miettes, étincelles", [
            one(16, 16, lis("P #2f9a5c 3,14 8,2 13,14 [feuille]"), add=[fente([(8, 4), (8, 13)])]),
            _Pieu().f(coeur=-1, cut=[Moitie((14, 0), (14, 32), -20, -1, about=(14, 31)), Moitie((14, 0), (14, 32), 20, about=(14, 31))])[10 * scale:30 * scale, 4 * scale:24 * scale],
            one(16, 16, lis("P #2f9a5c 3,14 8,2 13,14 [feuille]"), keep={"feuille": 0.5}),
            one(16, 16, [eclat("#6e4b36", (5, 14)), eclat("#4a3228", (11, 14), -0.4, 3)] + miettes("#6fd58a", [(3, 9), (8, 7), (12, 10)])),
            one(16, 16, etincelles("#fff2b0", (8, 8), 5))]))
        pie = om.make(_Pieu)
        for name, frames, _ in pie.rows:
            out.append(("bête d'essai: " + name, list(frames)))
        out.append(("ombre (bestiaire) et annonce sous la lueur du moteur", [ombre(pie.rows[0][1][0]), annonce(pie.rows[1][1][2], 60), annonce(pie.rows[1][1][2], 180)]))
        return out

    rows1, rows4 = _at(1, lambda: tiles(1)), _at(4, lambda: tiles(4))
    probe = ImageDraw.Draw(Image.new("RGBA", (1, 1)))
    lab = int(max(probe.textlength(t, font=font) for t, _ in rows1)) + 16
    colw = max(sum(f.shape[1] * Z + 6 for f in fs) for _, fs in rows1)
    heights = [max(f.shape[0] for f in fs) * Z + 20 for _, fs in rows1]
    W = lab + 2 * colw + 30
    img = Image.new("RGBA", (W, sum(heights) + 30), bg)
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
        fail("usage: om_kit_racines2.py [--demo FILE.png]")
