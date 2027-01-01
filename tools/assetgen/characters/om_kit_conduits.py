"""Outremonde, les Conduits (2.248): the drawing kit of the region's new beasts (its champions, its lords of the place and its
new creatures), the kit of the Racines' second wave (om_kit_racines2.py) with the Conduits' colours added to its style sheet.
Not a creature (its name does not start with outremonde_: outremonde_sheets.py imports every outremonde_*.py as one).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules). Added here:

* the colours of the Conduits (PAL["conduits"] of outremonde_common, the first creatures' own): `CUIVRE` (copper, light to dark),
  `FER` (iron), `VERT` (verdigris), `ROUILLE` (rust), `LAITON` (brass), `BOUE` (the sewer's sludge), `BRAISE` (the hot steam),
  `VAPEUR` (steam), `VERRE` (glass), `NUIT` (the inside of a pipe), `VEILLE` (the pilot blue) ; a heart `veilleuse` (#6fc4ff) ;
* pieces made of marks, each shaded from above (a light edge on top, a dark one below), all labelled `label : ...` so that one
  selector (`label`) moves the whole piece: `tuyau` (a pipe along points), `plaque` (a polygon with its bevel), `dome` (an
  ellipse with its light), `bride` (a flange: a ring of bolts), `rivets`, `jauge` (a gauge: rim, glass, needle), `coeur_veilleuse`
  (the three marks of the heart, labelled as `Bete.COEUR` wants them), `bouffee` (steam), `etincelle`, `goutte` ;
* `Conduite`, the base of a beast of the Conduits (REGION "conduits", COEUR the three labels of `coeur_veilleuse`).

    python3 tools/assetgen/characters/om_kit_conduits.py      the self-check: the colours draw, the pieces stay in the sheet
"""
import math
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

CUIVRE = ["#ffc08a", "#d9824a", "#a4552f", "#6b3524", "#3a1f1c"]   # light to dark
FER = ["#b4bce6", "#7d86c0", "#4a5378", "#2a2f4a", "#161a30"]
VERT = ["#9be8b0", "#7fd0bd", "#3f8f86", "#23514f", "#15302f"]
ROUILLE = ["#e39a5c", "#c25a2a", "#8a3b22", "#5a2416", "#2e140e"]
LAITON = ["#fbe6a2", "#e2bf62", "#b08a34", "#73561e", "#3e2d12"]
BOUE = ["#c8d88a", "#93ad52", "#5f7a34", "#3a4c24", "#212b16"]
BRAISE = ["#fff2d0", "#ffb35a", "#ff7a3a", "#c2481c", "#5a1a0c"]
VAPEUR = ["#ffffff", "#dfe8ff", "#a7b4dc", "#7d86c0"]
VERRE = ["#ffffff", "#a9e4ff", "#5c8fc0", "#16283e"]
NUIT = ["#2a2f6e", "#1d2350", "#121634"]
VEILLE = ["#ffffff", "#dff2ff", "#6fc4ff", "#2f6dff", "#16283e"]
ADDED = tuple(dict.fromkeys(CUIVRE + FER + VERT + ROUILLE + LAITON + BOUE + BRAISE + VAPEUR + VERRE + NUIT + VEILLE))

kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["veilleuse"] = ("#6fc4ff", "#dff2ff", "#2f6dff", "#16283e")   # bright, clear, out, out at last
kit._LIGHT.update({"#6fc4ff", "#dff2ff", "#ffffff", "#fff2d0", "#ffb35a", "#ff7a3a", "#fbe6a2", "#c8d88a", "#a9e4ff"})
COEURS = kit.COEURS
HEART = ("logement du coeur", "coeur", "point blanc")


# ------------------------------------------------------------------ pieces (lists of marks)
def _normal(a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    n = math.hypot(dx, dy) or 1.0
    nx, ny = -dy / n, dx / n
    return (nx, ny) if ny < 0 or (ny == 0 and nx < 0) else (-nx, -ny)   # the one that points up (the light)


def tuyau(pts, w, ramp, label, reflet=True):
    """A pipe `w` pixels thick along `pts`: its body (ramp[2]), a light line on its upper side (ramp[0] or [1]) and a dark one on its
    lower side (ramp[3]); w >= 3 for the two lines."""
    out = [Tm(w, ramp[2], pts, label + " : corps")]
    if w >= 3 and reflet:
        k = (w - 1) / 2.0
        up, down = [], []
        for i, q in enumerate(pts):
            a, b = (pts[i - 1], q) if i else (q, pts[i + 1])
            nx, ny = _normal(a, b)
            up.append((round(q[0] + nx * (k - 0.5)), round(q[1] + ny * (k - 0.5))))
            down.append((round(q[0] - nx * (k - 0.5)), round(q[1] - ny * (k - 0.5))))
        out += [Tm(1, ramp[3], down, label + " : ombre"), Tm(1, ramp[1] if w < 5 else ramp[0], up, label + " : reflet")]
    return out


def plaque(pts, ramp, label, biseau=1.0):
    """A plate: the polygon (ramp[2]), its dark lower rim (ramp[3]) and a lighter inset toward its top (ramp[1])."""
    cx = sum(p[0] for p in pts) / len(pts)
    cy = sum(p[1] for p in pts) / len(pts)
    low = [(p[0], p[1] + biseau) for p in pts]
    inset = [(round(cx + (p[0] - cx) * 0.62), round(cy + (p[1] - cy) * 0.62 - biseau)) for p in pts]
    return [Pm(ramp[3], low, label + " : ombre"), Pm(ramp[2], pts, label + " : corps"), Pm(ramp[1], inset, label + " : reflet")]


def dome(x0, y0, x1, y1, ramp, label, eclat=True):
    """A rounded mass: dark under, mid, a lighter cap and (eclat) one bright spot up and left."""
    w, h = x1 - x0, y1 - y0
    out = [Em(ramp[3], x0, y0 + 1, x1, y1, label + " : ombre"), Em(ramp[2], x0, y0, x1, y1 - max(1, h // 6), label + " : corps"),
           Em(ramp[1], x0 + w * 0.18, y0 + h * 0.1, x1 - w * 0.3, y0 + h * 0.5, label + " : reflet")]
    if eclat and w >= 6 and h >= 6:
        out.append(Em(ramp[0], x0 + w * 0.26, y0 + h * 0.16, x0 + w * 0.26 + max(1, w // 7), y0 + h * 0.16 + max(1, h // 8), label + " : éclat"))
    return out


def bride(c, r, ramp, label, boulons=6, a0=0.0):
    """A flange seen face on: its ring, its hole, its bolts."""
    x, y = c
    out = [Em(ramp[3], x - r, y - r + 1, x + r, y + r + 1, label + " : ombre"), Em(ramp[2], x - r, y - r, x + r, y + r, label + " : corps"),
           Em(ramp[1], x - r + 1, y - r, x + r - 2, y, label + " : reflet"), Em(ramp[3], x - r * 0.45, y - r * 0.45, x + r * 0.45, y + r * 0.45, label + " : creux")]
    for i in range(boulons):
        a = a0 + 2 * math.pi * i / boulons
        q = (round(x + math.cos(a) * r * 0.72), round(y + math.sin(a) * r * 0.72))
        out.append(Px(ramp[0], q, label + " : boulon"))
    return out


def rivets(pts, col, label):
    return [Px(col, q, label + " : rivet") for q in pts]


def jauge(c, r, label, aiguille=-40.0, verre=VERRE, cadre=FER):
    """A gauge: its iron rim, its glass, its needle (degrees from noon, clockwise)."""
    x, y = c
    a = math.radians(aiguille - 90)
    tip = (round(x + math.cos(a) * (r - 1)), round(y + math.sin(a) * (r - 1)))
    return [Em(cadre[3], x - r - 1, y - r - 1, x + r + 1, y + r + 1, label + " : cadre"),
            Em(cadre[1], x - r - 1, y - r - 1, x + r, y, label + " : cadre reflet"),
            Em(verre[3], x - r, y - r, x + r, y + r, label + " : verre"), Em(verre[2], x - r + 1, y - r + 1, x + r - 1, y, label + " : verre clair"),
            Tm(1, BRAISE[3], [(x, y), tip], label + " : aiguille"), Px(verre[0], (x - r + 1, y - r + 1), label + " : reflet")]


def coeur_veilleuse(c, r):
    """The heart of a beast of the Conduits: a pilot light behind glass (the three marks that `Bete.COEUR` names)."""
    x, y = c
    return [Em(FER[3], x - r - 1, y - r - 1, x + r + 1, y + r + 1, "logement du coeur"), Em(VEILLE[2], x - r, y - r, x + r, y + r, "coeur"),
            Em(VEILLE[1], x - r + 1, y - r + 1, x - r + 1 + max(0, r // 2), y - r + 1 + max(0, r // 2), "point blanc")]


def bouffee(c, r, label="vapeur", ramp=VAPEUR):
    x, y = c
    return [Em(ramp[2], x - r, y - r * 0.8, x + r, y + r * 0.8, label), Em(ramp[1], x - r * 0.6, y - r * 0.7, x + r * 0.4, y + r * 0.2, label),
            Em(ramp[0], x - r * 0.4, y - r * 0.6, x - r * 0.4 + max(1, r // 3), y - r * 0.6 + max(1, r // 3), label)]


def jet(a, b, w=3, label="jet", ramp=VAPEUR):
    """A jet of steam from a to b: a pale core in a cloudy sheath, a puff at its end."""
    return [Tm(w + 2, ramp[2], [a, b], label), Tm(w, ramp[1], [a, b], label), Tm(1, ramp[0], [a, b], label)] + bouffee(b, w + 1, label, ramp)


def panache(a, b, n=4, r0=2, r1=5, label="vapeur", ramp=VAPEUR):
    """A plume of steam from a to b: `n` puffs growing from r0 to r1."""
    out = []
    for i in range(n):
        t = i / max(1, n - 1)
        out += bouffee((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t), round(r0 + (r1 - r0) * t), label, ramp)
    return out


def etincelle(c, col=BRAISE[1], label="étincelle"):
    x, y = c
    return [Tm(1, col, [(x - 2, y), (x + 2, y)], label), Tm(1, col, [(x, y - 2), (x, y + 2)], label), Px(BRAISE[0], (x, y), label)]


def goutte(c, ramp=BOUE, label="goutte"):
    x, y = c
    return [Pm(ramp[2], [(x, y - 2), (x + 1, y), (x + 1, y + 1), (x - 1, y + 1), (x - 1, y)], label), Px(ramp[0], (x, y), label)]


def arc_elec(pts, label="arc", col=VEILLE):
    """An electric arc: a thick pale blue zigzag with a white core."""
    return [Tm(2, col[2], pts, label), Tm(1, col[0], pts, label)]


class Conduite(Bete):
    """A beast of the Conduits drawn with this kit."""
    REGION = "conduits"
    COEUR = HEART


class Petite(Conduite):
    """A small creature of the Conduits: `corps(ph, ouvre, chaud)` gives its marks (ph: the phase of its step or beat, radians;
    ouvre 0..1: its attack opened; chaud 0..2: its telegraph's heat), `trait()` the marks of its blow (a trail, a jet...), SOMBRE
    the colours of its death ({selector: colour}). The clips are built here: idle, walk (or move when VOL), telegraph, attack,
    hurt, death."""
    VOL = False
    SOMBRE = {}
    CHUTE = 20   # degrees it tips over when it dies

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        raise NotImplementedError

    DEUX = None  # the name of a second attack (its clips telegraph_<DEUX> and <DEUX>, its blow `trait2()`)

    def trait(self):
        return []

    def trait2(self):
        return self.trait()

    def rangees(self):
        F = self.f
        fr = lambda ph=0.0, ouvre=0.0, chaud=0, **kw: F(marks=self.corps(ph, ouvre, chaud), **kw)  # noqa: E731
        vol = self.VOL
        idle = [fr(TAU * i / 4, dy=-(i % 2) if vol else 0) for i in range(4)]
        walk = [fr(TAU * i / 6, dy=(-1 if i % 3 == 0 else 0)) for i in range(6)]
        tele = [fr(0.0, 0.3, 1, dx=-1), fr(0.0, 0.6, 1, dx=-1, coeur=1), fr(0.0, 0.8, 2, dx=-1, coeur=2)]
        attack = [fr(0.0, 1.0, 2, dx=2, coeur=2, add=self.trait()), fr(0.0, 1.0, 1, dx=1, coeur=1), fr(0.0, 0.3, 0)]
        hurt = [fr(0.0, dx=-1, coeur="h"), fr(0.0, dx=1)]
        cx, cy = (self.BOX[0] + self.BOX[2]) / 2, (self.BOX[1] + self.BOX[3]) / 2
        r = max(2, (self.BOX[2] - self.BOX[0]) // 6)
        death = [fr(0.0, dx=-1, coeur="h"), fr(0.0, 0.5, coeur=-1, cols=self.SOMBRE, tilt=self.CHUTE * 0.5, dy=2 if vol else 0),
                 fr(0.0, 0.5, coeur=-2, cols=self.SOMBRE, tilt=self.CHUTE, dy=4 if vol else 0, add=bouffee((cx, cy - r), r)),
                 fr(0.0, 0.5, coeur=-2, cols=self.SOMBRE, tilt=self.CHUTE, dy=4 if vol else 0, keep={"*": 0.5})]
        deux = []
        if self.DEUX:
            deux = [clip("telegraph_" + self.DEUX, [fr(0.0, 0.5, 1, dx=-2), fr(0.0, 0.9, 2, dx=-2, coeur=2)], durations=[0.12, 0.14]),
                    clip(self.DEUX, [fr(0.0, 1.0, 2, dx=3, coeur=2, add=self.trait2()), fr(0.0, 0.6, 1, dx=1), fr(0.0)],
                         durations=[0.06, 0.1, 0.12], events=[(0, "hit")])]
        return [
            clip("idle", idle, fps=6),
            clip("move" if vol else "walk", walk, fps=10, events=[] if vol else [(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12], events=[(0, "fire")]),
        ] + deux + [
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.16, 0.24], loop=False),
        ]


__all__ = kit.__all__ + ["CUIVRE", "FER", "VERT", "ROUILLE", "LAITON", "BOUE", "BRAISE", "VAPEUR", "VERRE", "NUIT", "VEILLE", "HEART",
                         "tuyau", "plaque", "dome", "bride", "rivets", "jauge", "coeur_veilleuse", "bouffee", "jet", "etincelle",
                         "goutte", "arc_elec", "panache", "Conduite", "Petite"]


def _selfcheck():
    import numpy as np
    marks = plaque([(2, 20), (4, 6), (28, 6), (30, 20)], FER, "caisse") + tuyau([(4, 24), (28, 24)], 5, CUIVRE, "tuyau") + \
        dome(8, 2, 24, 14, LAITON, "dôme") + bride((16, 14), 4, ROUILLE, "bride") + jauge((24, 10), 3, "jauge") + \
        coeur_veilleuse((10, 14), 2) + jet((2, 4), (10, 2)) + etincelle((28, 4)) + goutte((6, 28)) + arc_elec([(2, 28), (6, 26), (10, 29)])
    for n in (0, 1, 2, "h", -1, -2):
        c = Toile(34, 32)
        dessine(c, marks, coeur=n, heart=HEART)
        img = finish(c)
        cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
        assert cols <= set(STYLE) | {kit.LINE}, (n, sorted(cols - set(STYLE)))
        assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_conduits: ok (%d colours added, heart veilleuse)" % len(ADDED))


if __name__ == "__main__":
    _selfcheck()
