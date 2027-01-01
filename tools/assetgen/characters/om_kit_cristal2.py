"""Outremonde, les Cavernes de cristal, seconde vague : le kit de dessin de ses champions, de ses seigneurs des lieux et de
ses douze nouvelles créatures.

Pas une créature (son nom ne commence pas par outremonde_). Il reprend les couleurs des Cavernes (om_kit_cristal : le
quartz, l'améthyste, la roche des cavernes, le plasma, déjà dans la feuille de style) et les rangées d'une bête d'un seul
coup de la Forge (om_kit_forge2.Forgee.rangs : idle, walk, chaque telegraph_x / x, recover, roar, hurt, death), avec la mort
des Cavernes : la bête s'éteint (ses teintes claires passent à la plus sombre de leur famille), se fend le long de ses
facettes et laisse des éclats au sol.

    class Facetteur(Cristalline):
        ID = "facetteur"
        W, H = 120, 96
        BOX = (36, 40, 84, 92)
        MARKS = lis(DESSIN)
        CORPS = ("corps", "bras")

        def rangees(self):
            return self.rangs(marche=..., coups=[("", armer, frapper, "hit"), ("gerbe", armer2, tir2, "fire")])

Les quatre signes de la région, sur chaque bête : des facettes (des polygones plats, jamais ronds, sauf le plasma), une
arête de lumière blanche en haut à gauche de chaque cristal, un cœur de plasma ou de quartz qui gonfle puis blanchit, et
un corps qui se fend le long de ses facettes à la mort.

Couleurs : QUARTZ (#e6fcff .. #1b4f6e), AMETHYSTE (#f0dcff .. #3c2470), ROCHE (#8a86a8 .. #1c1a2c), PLASMA_C
(#fff0fb .. #5c1450), LUEUR #7ff8ff, OEIL #101428."""
import math
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_cristal as _cristal  # noqa: E402  (adds the colours of the caves to the style sheet)
from om_kit_cristal import *  # noqa: E402,F401,F403
from om_kit_forge2 import Forgee, anneau, jet, poussiere  # noqa: E402,F401
from om_kit_racines2 import clip, Tm, Pm, Em, Px, Moitie, fente, eclat, miettes, etincelles, move, scale, turn, chain  # noqa: E402,F401

QUARTZ_C = tuple(_cristal.QUARTZ)      # #e6fcff #9ef0f6 #4fc8d8 #2a8aa6 #1b4f6e
AMETHYSTE_C = tuple(_cristal.AMETHYST)  # #f0dcff #c9a2f2 #9468d6 #6440a6 #3c2470
ROCHE = tuple(_cristal.ROCK)            # #8a86a8 #625e84 #45405f #2e2a44 #1c1a2c
PLASMA_C = tuple(_cristal.PLASMA)       # #fff0fb #ff9be6 #f24fc8 #a8288c #5c1450
LUEUR = _cristal.GLOW                   # #7ff8ff
OEIL = _cristal.EYE                     # #101428
COEUR3 = ("logement du coeur", "coeur", "point blanc")
# a beast gone out: each light tone passes to the darkest of its family
ETEINT = {}
for _fam in (QUARTZ_C, AMETHYSTE_C, PLASMA_C):
    for _c in _fam[:3]:
        ETEINT[_c] = _fam[4]
ETEINT[LUEUR] = QUARTZ_C[4]
ETEINT[ROCHE[0]] = ROCHE[2]


def facettes(pts, cols, label):
    """A crystal of facets: the polygon `pts` cut from its first point into triangles, each facet one of `cols` in turn (the
    first the lightest: it faces the light, top left)."""
    out = []
    for i in range(1, len(pts) - 1):
        out.append(Pm(cols[(i - 1) % len(cols)], [pts[0], pts[i], pts[i + 1]], label))
    return out


def pointe(x, y, h, w, cols, label, pen=0):
    """A crystal point standing on (x, y): a tall diamond `h` high, `w` wide, leaning by `pen` pixels; its two faces
    (light left, dark right) and its white edge."""
    top = (x + pen, y - h)
    left, right, mid = (x - w, y - h // 3), (x + w, y - h // 3), (x, y)
    return [Pm(cols[1], [top, left, mid], label), Pm(cols[2], [top, mid, right], label),
            Tm(1, cols[0], [(top[0], top[1] + 1), (left[0] + 1, left[1])], label)]


def eclats_au_sol(cols, xs, y):
    """What a beast of crystal leaves: a chip of each colour at each x."""
    return [eclat(cols[i % len(cols)], (x, y), 0.3 * ((i % 3) - 1), 2 + (i % 2)) for i, x in enumerate(xs)]


class Cristalline(Forgee):
    """Une bête des Cavernes de cristal (voir l'en-tête) : REGION cristal, ses rangées d'un seul appel (Forgee.rangs), sa mort
    qui s'éteint et se fend, des éclats de quartz et d'améthyste au sol."""
    REGION = "cristal"
    COEUR = COEUR3
    RESTES = (QUARTZ_C[2], AMETHYSTE_C[2], QUARTZ_C[1], ROCHE[2])

    def _eteint(self):
        cols = {}
        for i, m in enumerate(self.MARKS):
            if m.col in ETEINT:
                cols[i] = ETEINT[m.col]
        return cols

    # (the rows of om_kit_forge2.Forgee.rangs, in the colours of the caves: the ring of its cry, the chips of its wound)
    def rangs(self, marche, coups, repos=None, cri=None, mort=None):
        F = self.f
        x0, y0, x1, y1 = self.BOX
        mid = ((x0 + x1) / 2.0, (y0 + y1) / 2.0)
        sol = self.SOL or y1
        up = (0, 1, 1, 1, 0, 0) if not self.VOL else (0, 1, 2, 2, 1, 0)
        idle = []
        for k in range(6):
            kw = dict((repos or (lambda k: {}))(k))
            kw["moves"] = self._respire(up[k]) + list(kw.get("moves", []))
            kw.setdefault("coeur", 1 if k == 2 else 0)
            idle.append(F(**kw))
        walk = [F(**marche(k)) for k in range(6)]
        rows = [clip("idle", idle, fps=6), clip("walk", walk, fps=8 if not self.VOL else 9, events=[] if self.VOL else [(1, "footstep"), (4, "footstep")])]
        for suffixe, armer, frapper, evenement in coups:
            tele, att = [], []
            for i, t in enumerate((0.25, 0.5, 0.75, 1.0)):
                kw = dict(armer(t))
                kw.setdefault("coeur", (1, 1, 2, 2)[i])
                if i == 3:
                    kw["dx"] = kw.get("dx", 0) + (1 if kw.get("dx", 0) >= 0 else -1)
                tele.append(F(**kw))
            for i, t in enumerate((0.0, 0.25, 0.5, 0.75, 1.0)):
                kw = dict(frapper(t))
                kw.setdefault("coeur", (2, 1, 1, 0, 0)[i])
                att.append(F(**kw))
            rows.append(clip("telegraph_" + suffixe if suffixe else "telegraph", tele, durations=[0.14, 0.16, 0.16, 0.16]))
            rows.append(clip(suffixe or "attack", att, durations=[0.05, 0.07, 0.09, 0.1, 0.12], events=[(0, evenement)]))
        lourd = self._respire(-1)
        rows.append(clip("recover", [F(dy=1, moves=lourd, coeur=1), F(dy=1, moves=lourd), F()], durations=[0.18, 0.22, 0.24]))
        c = cri or (lambda k: {})
        roar = []
        for k in range(6):
            kw = dict(c(k))
            kw.setdefault("moves", [("*", scale((mid[0], sol), 1 + 0.02 * min(k, 3), 1 + 0.02 * min(k, 3)))] if 1 <= k <= 4 else [])
            kw.setdefault("coeur", 2 if 2 <= k <= 4 else 1 if k == 1 else 0)
            if 2 <= k <= 4:
                r = min(0.35 * (x1 - x0) + 6 * (k - 1), mid[0] - 2, self.W - mid[0] - 3, mid[1] - 2, self.H - mid[1] - 3)
                kw["add"] = list(kw.get("add", [])) + [anneau(mid, r, LUEUR if k < 4 else QUARTZ_C[0])]
            roar.append(F(**kw))
        rows.append(clip("roar", roar, fps=8, loop=False))
        rows.append(clip("hurt", [F(dx=-2, coeur="h", add=miettes(QUARTZ_C[1], [(x0 + 2, mid[1] - 4), (x1 - 2, mid[1] - 8)])), F(dx=-1)], fps=12, loop=False))
        rows.append(clip("death", self._mort(mid, sol, mort), durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3], loop=False))
        return rows

    def _mort(self, mid, sol, mort):
        if self.TAS is None:
            x0, _, x1, _ = self.BOX
            cx = round(mid[0])
            w = max(6, (x1 - x0) // 2 - 2)
            self.TAS = eclats_au_sol(self.RESTES, [cx - w, cx - w // 2, cx, cx + w // 2, cx + w], sol - 1)
        return super()._mort(mid, sol, mort)


__all__ = [n for n in dir() if not n.startswith("_")]
