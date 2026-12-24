"""Outremonde, les Racines suspendues (second wave « à rôle »): the Couvain (64x50, box 30x30), an unfolded comb of five scalloped cells on
three root claws: it hatches two winged nymphs out of its cells. Its sheet also serves the Couvain d'ombre. Its marks are those of its fiche
(atelier_outremonde/racines_roles/fiches/couvain.md), drawn as they are by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #4a3228 23,33 9,27 14,16 28,10 42,16 47,27 33,33 [éventail, corps]
P #6e4b36 24,32 11,26 16,17 27,12 26,32 [flanc éclairé]
E #4a3228 2,18 14,30 [feston 1]
E #4a3228 8,6 22,20 [feston 2]
E #4a3228 20,1 36,17 [feston 3, le plus grand]
E #4a3228 34,6 48,20 [feston 4]
E #4a3228 42,18 54,30 [feston 5]
E #96704c 4,20 12,28 [lèvre 1]
E #96704c 10,8 20,18 [lèvre 2]
E #96704c 22,3 34,15 [lèvre 3]
E #96704c 36,8 46,18 [lèvre 4]
E #96704c 44,20 52,28 [lèvre 5]
EFFACE (transparent) polygone 13,20 7,19 9,15 [entaille 1]
EFFACE (transparent) polygone 22,11 17,7 22,5 [entaille 2]
EFFACE (transparent) polygone 35,11 35,5 40,7 [entaille 3]
EFFACE (transparent) polygone 44,20 48,15 50,19 [entaille 4]
EFFACE (transparent) ellipse 6,22 9,25 [alvéole 1, à jour (4 px)]
EFFACE (transparent) ellipse 12,10 17,15 [alvéole 2, à jour (6 px)]
EFFACE (transparent) ellipse 25,6 31,12 [alvéole 3, à jour (7 px)]
EFFACE (transparent) ellipse 38,10 43,15 [alvéole 4, à jour (6 px)]
EFFACE (transparent) ellipse 47,22 50,25 [alvéole 5, à jour (4 px)]
T1 #2b1d1a 28,18 28,26 [pli central]
T1 #2b1d1a 18,20 23,28 [pli]
T1 #2b1d1a 38,20 33,28 [pli]
P #6e4b36 18,31 38,31 33,39 33,43 23,43 23,39 [manche, qui se serre de 20 à 10 px]
P #2b1d1a 14,46 22,42 25,43 19,46 [griffes de racine]
P #2b1d1a 26,46 28,43 30,46 [griffes de racine]
P #2b1d1a 42,46 34,42 31,43 37,46 [griffes de racine]
E #8a4a1c 23,26 33,36 [logement du coeur]
E #ffc24a 25,28 31,34 [coeur]
E #fff2b0 26,29 28,31 [point blanc]
P #2f9a5c 23,41 17,36 18,40 [crête repliée, gauche]
P #2f9a5c 33,41 39,36 38,40 [crête repliée, droite]
"""


def F_(i):
    """The i-th scallop: its round, its lip, its open cell."""
    return ("feston %d" % i, "lèvre %d" % i, "alvéole %d" % i)


LIPS = tuple("lèvre %d" % i for i in range(1, 6))
FAN = ("éventail", "flanc éclairé", "pli central", "pli") + tuple("entaille %d" % i for i in range(1, 5)) + sum((F_(i) for i in range(1, 6)), ())
CLAWS = "griffes de racine"
CELL2, CELL4 = (14.5, 12.5), (40.5, 12.5)       # the middles of the cells that hatch
PINK, PALE = "#ff7cc0", "#ffe0f2"


def drop(c):
    """A pink drop of 3 pixels that climbs the handle (`c` its top left pixel)."""
    x, y = c
    return [Pm(PINK, [(x + 1, y), (x + 2, y + 1), (x + 1, y + 2), (x, y + 1)], "goutte")]


def nymph(c, r, wings=0, out=0):
    """A nymph of `2r` pixels in a cell at `c`; `wings` 4: its two pink wings, `out` how far it has left the cell (pixels, its side)."""
    x, y = c[0] + out, c[1] - (2 if out else 0)
    marks = []
    if wings:
        s = 1 if out >= 0 else -1
        marks += [Pm(PINK, [(x, y - 1), (x - s * 2, y - r - 3), (x - s * 4, y - r - 1)], "aile"),
                  Pm(PINK, [(x, y - 1), (x + s * 1, y - r - 4), (x + s * 3, y - r - 2)], "aile")]
    marks += [Em(PINK, x - r, y - r, x + r - 1, y + r - 1, "nymphe"), Px(PALE, (x - 1 if r > 2 else x - 1, y - 1), "nymphe")]
    return marks


class Couvain(Bete):
    ID = "couvain"
    W, H = 64, 50                      # the fiche's 56x48 widened: its rest drawing reaches x 2, x 54 and y 1, its halves fall apart
    BOX = (17, 18, 47, 48)             # the fiche's box (x 13..43, y 16..46) moved with the drawing: pivot [32, 48]
    SHIFT = (4, 2)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête repliée, gauche": [(23, 41), (16, 28), (19, 40)],     # the two leaves stand up along the handle
             "crête repliée, droite": [(33, 41), (40, 28), (37, 40)]}

    def rangees(self):
        F = self.f
        down = lambda *ii: [(F_(i), move(0, 1)) for i in ii]  # noqa: E731
        idle = [F(), F(coeur=1, moves=down(1, 5)), F(coeur=1, moves=down(2, 4)), F(moves=[(F_(3), move(0, -1))]),
                F(add=[Em(PINK, 14, 12, 15, 13, "étincelle", bare=True)]), F()]
        lit = {LIPS: "#c49a6c"}
        hot = {LIPS: "#c49a6c", ("lèvre 2", "lèvre 4"): "#fff2b0"}
        lean = (FAN, turn((28, 44), 3))
        tele = [F(coeur=1, crete=0.5),
                F(coeur=1, crete=0.75, cols=lit, add=drop((24, 34)) + drop((30, 34))),
                F(coeur=2, crete=1, cols=lit, add=drop((19, 24)) + drop((35, 24))),
                F(coeur=2, crete=1, cols=lit, add=nymph(CELL2, 2) + nymph(CELL4, 2)),
                F(coeur=2, crete=1, cols=hot, add=nymph(CELL2, 3) + nymph(CELL4, 3)),
                F(dx=1, coeur=2, crete=1, cols=hot, moves=[lean], add=[(m.copy(pts=[turn((28, 44), 3)(q) for q in m.pts]))
                                                                        for m in nymph(CELL2, 3) + nymph(CELL4, 3)])]
        petals = [Pm(PALE, [(x, 4), (x + 2, 3), (x + 3, 5), (x + 1, 6)], "pétale") for x in (13, 39)]
        summon = [F(coeur=2, crete=1, cols=lit, moves=[lean], add=nymph(CELL2, 3, 4, -4) + nymph(CELL4, 3, 4, 4)),
                  F(coeur=1, crete=1, cols=lit, add=petals),
                  F(coeur=1, crete=1),
                  F(crete=0.4)]
        squash = (FAN + ("manche, qui se serre de 20 à 10 px", "logement du coeur", "coeur", "point blanc"), scale((28, 44), 1, 0.95))
        hurt = [F(moves=[squash], add=[Pm("#fff2b0", [(53, 21), (55, 23), (53, 26)], "éclat")]), F(coeur=1)]
        mid = ((35, 0), (28, 48))                       # slanting: between the cells 3 and 4, never through a lip
        halves = lambda deg, dx=0, dy=0: [Moitie(*mid, -deg, -1, about=(24, 45), dx=-dx, dy=dy, also=[((0, 44), (56, 44), 1)]),  # noqa: E731
                                          Moitie(*mid, deg, 1, about=(32, 45), dx=dx, dy=dy, also=[((0, 44), (56, 44), 1)])]
        claws = self.vide([m for m in self.MARKS if m.label == CLAWS])
        lying = lambda k: [Moitie(*mid, 0, -1, dx=-6 - 4 * k, dy=0, also=[((0, 44), (56, 44), 1)]),  # noqa: E731
                           Moitie(*mid, 0, 1, dx=6 + 4 * k, dy=0, also=[((0, 44), (56, 44), 1)])]
        flat = lambda img_k: None  # noqa: E731,F841
        death = [F(coeur=1, add=[fente([(28, 43), (30, 31), (32, 18), (34, 4)])]),
                 over(claws, F(coeur=-1, cut=halves(2, 1), hide=CLAWS)),
                 over(claws, F(coeur=-1, cut=halves(4, 2), hide=CLAWS)),
                 over(claws, F(coeur=-2, cut=halves(4, 1, 1), hide=CLAWS)),
                 over(claws, self._lying()),
                 self.vide([m for m in self.MARKS if m.label == CLAWS] + [eclat("#4a3228", (8, 46)), eclat("#6e4b36", (19, 46), 0.3),
                                                                           eclat("#96704c", (37, 46), -0.2), eclat("#4a3228", (49, 46))]),
                 self.vide([eclat("#6e4b36", (12, 46)), eclat("#6e4b36", (27, 46), 0.2, 3), eclat("#6e4b36", (44, 46), -0.3)]),
                 self.vide([eclat("#4a3228", (20, 46)), eclat("#4a3228", (35, 46), 0.2)])]
        del lying
        return [
            clip("idle", idle, fps=5),
            clip("telegraph", tele, durations=[0.16, 0.16, 0.16, 0.16, 0.18, 0.18]),
            clip("summon", summon, durations=[0.06, 0.1, 0.12, 0.12], events=[(1, "hit")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, fps=10, loop=False),
        ]

    def _lying(self):
        """Its two halves on the ground: each laid flat (a third of its height), the left one behind, the right one in front."""
        flat = lambda side, dx: [Moitie((35, 0), (28, 48), 0, side, dx=dx, also=[((0, 44), (56, 44), 1)])]  # noqa: E731
        out = []
        for side, dx in ((-1, -2), (1, 2)):
            out.append(self.f(coeur=-2, hide=(CLAWS,), cut=flat(side, dx)[0],
                              moves=[("*", scale((28, 46), 1, 0.34))]))
        return over(*out)


emit(Couvain, __name__)
