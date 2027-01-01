"""Outremonde, l'Archipel des lunes (seconde vague) : Nébulin (56x44, box 24x18), un petit nuage de poussière de lune.
Des bouffées de régolithe empilées, claires en haut, plus sombres dessous, deux grands yeux ronds tournés vers l'avant et une
petite bouche ; trois grains de poussière qui tournent autour. Le cœur de comète luit au creux du nuage. Il se gonfle et fond
sur toi en s'étirant ; il aspire, puis souffle une nuée sombre qui empoisonne. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
E #bdb6a0 12,22 13,23 [grain : 1]
E #ddd8c4 43,14 44,15 [grain : 2]
E #958e7a 15,30 16,30 [grain : 3]
E #6a6456 17,24 39,32 [nuage : dessous]
E #958e7a 16,20 28,31 [nuage : gauche]
E #958e7a 28,20 40,31 [nuage : droite]
E #bdb6a0 19,14 31,27 [nuage : haut]
E #bdb6a0 28,16 38,27 [nuage : haut droit]
E #bdb6a0 15,20 22,27 [nuage : côté]
E #ddd8c4 21,15 27,19 [nuage : reflet]
E #ddd8c4 30,17 34,19 [nuage : reflet 2]
E #f6f3e6 23,15 25,16 [nuage : éclat]
E #1f3140 20,22 25,27 [logement du coeur]
E #7fe8ff 21,23 24,26 [coeur]
E #e8fdff 22,24 22,24 [point blanc]
E #f6f3e6 28,19 31,23 [oeil : blanc 1]
E #0c1218 29,20 31,23 [oeil : 1]
E #f6f3e6 33,19 36,23 [oeil : blanc 2]
E #0c1218 34,20 36,23 [oeil : 2]
T1 #3f3a33 31,26 32,27 34,26 [bouche]
"""

MID = (28, 24)
SOL = (28, 32)
GRAINS = ("grain",)
POISON = (SOMBRE, REGOLITHE[4])


def nuee(x, y, r):
    """The poisoned cloud it breathes: three grey puffs round a dark heart, specks round it."""
    return [Em(REGOLITHE[3], x - r, y - r + 1, x + r, y + r - 1, "nuée"), Em(REGOLITHE[3], x - r - 2, y - 1, x, y + r - 1, "nuée"),
            Em(REGOLITHE[2], x - r + 2, y - r, x + r - 1, y, "nuée : haut"), Em(POISON[0], x - r + 2, y - 1, x + r - 2, y + r - 2, "nuée : poison"),
            Em(REGOLITHE[2], x + 1, y - r - 2, x + 2, y - r - 2, "grain lancé"), Em(REGOLITHE[3], x - r - 1, y + r, x - r, y + r, "grain lancé")]


class Nebulin(Lunaire):
    ID = "nebulin"
    W, H = 56, 44
    BOX = (16, 14, 40, 32)          # pivot [28, 32]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = ("nuage", "oeil", "bouche", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def derive(k):
            return [(("nuage : haut", "nuage : reflet", "nuage : éclat"), move((0, 1, 1, 0, -1, -1)[k] * 0.6, 0)),
                    (("nuage : côté",), move(0, (0, -1, -1, 0, 0, 0)[k])), (GRAINS, turn(MID, 30 * k))]

        def marche(k):
            return dict(dy=(0, -1, -1, 0, 1, 1)[k], tilt=(0, 2, 3, 2, 0, -1)[k], center=MID, moves=derive(k))

        def armer(t):   # it swells, the specks draw in
            return dict(dx=-t, moves=[(("nuage", "oeil", "bouche", "logement du coeur", "coeur", "point blanc"), scale(SOL, 1 + 0.12 * t, 1 + 0.14 * t)),
                                      (GRAINS, toward(MID, 0.4 * t))],
                        cols={"nuage : dessous": SOMBRE} if t >= 0.5 else {})

        def frapper(t):  # it melts onto you, stretched, a trail of dust behind
            u = 1 - t
            add = [nuage(14 - 2 * u, 28, 3, REGOLITHE[3]), nuage(10 - 2 * u, 24, 2, REGOLITHE[2])] if t < 0.75 else []
            return dict(dx=5 * u, moves=[("*", scale(SOL, 1 + 0.25 * u, 1 - 0.15 * u)), (GRAINS, move(-4 * u, 0))],
                        cols={"nuage : dessous": SOMBRE} if t < 0.5 else {}, add=add)

        def armer_tir(t):  # it breathes in, the mouth opens
            r = 1 + 1.5 * t
            return dict(dx=-t, moves=[(("nuage", "oeil", "logement du coeur", "coeur", "point blanc"), scale(MID, 1 + 0.1 * t, 1 - 0.05 * t)),
                                      (GRAINS, toward(MID, -0.2 * t))],
                        hide=("bouche",), add=[Em(OEIL, 32 - r / 2, 26.5 - r / 2, 32 + r / 2, 26.5 + r / 2, "gueule")])

        def tir(t):        # the dark cloud goes out
            add = nuee(round(46 + 4 * t), 26, round(3 + 2 * t)) if t < 0.75 else []
            if t < 0.5:
                add = [Em(OEIL, 31, 25, 34, 28, "gueule")] + add
            return dict(dx=1 if t < 0.5 else 0, moves=[(("nuage",), scale(MID, 0.94 + 0.06 * t, 1.0))],
                        hide=("bouche",) if t < 0.5 else (), add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=derive(k)),
                          cri=lambda k: dict(moves=[(GRAINS, toward(MID, -0.3))] if 1 <= k <= 4 else []))


emit(Nebulin, __name__)
