"""Outremonde, La Forge noyée : le Mâchelot (64x52, box 26x22), une mâchoire de mâchefer sur deux pattes courtes. Le crâne de
scorie grise criblé de bulles, la mâchoire basse plus sombre, deux rangées de dents d'os brûlé, la gorge qui luit de braise
entre elles ; le cœur de braise au fond de la gorge. Il bondit mâchoire ouverte et recrache ses scories. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
T3 #23282e 26,44 23,51 [patte : arrière]
T2 #3b4249 20,51 27,51 [patte : arrière pied]
T3 #23282e 37,44 39,51 [patte : avant]
T2 #3b4249 37,51 44,51 [patte : avant pied]
P #3b4249 18,42 20,36 30,35 46,37 47,41 40,46 24,46 [bas : mâchoire]
T1 #23282e 22,45 40,45 [bas : ombre]
P #cfc6b0 36,37 38,34 40,37 [bas : dent 1]
P #cfc6b0 42,38 44,35 46,38 [bas : dent 2]
E #5a1a0c 24,34 34,40 [logement du coeur]
E #ff9a3a 25,35 33,39 [coeur]
E #fff2d0 28,36 28,36 [point blanc]
T1 #ff7a3a 33,36 45,36 [gorge]
P #5b656e 16,36 20,26 30,22 42,24 49,30 47,35 30,34 [haut : crâne]
T1 #87939d 22,27 30,24 40,25 [haut : reflet]
E #23282e 23,27 26,30 [haut : bulle 1]
E #23282e 32,26 34,28 [haut : bulle 2]
E #23282e 19,31 21,33 [haut : bulle 3]
P #cfc6b0 38,34 40,38 42,34 [haut : dent 1]
P #cfc6b0 43,34 45,37 47,34 [haut : dent 2]
E #fff2d0 41,27 43,29 [haut : oeil]
"""

GOND = (20, 35)
HAUT = ("haut",)
BAS = ("bas",)
CORPS_ = ("haut", "bas", "logement du coeur", "coeur", "point blanc", "gorge")


def ouvre(a):
    return [(HAUT, turn(GOND, -a)), (BAS, turn(GOND, a * 0.5))]


class Machelot(Forgee):
    ID = "machelot"
    W, H = 64, 52
    BOX = (19, 30, 45, 52)          # pivot [32, 52]
    MARKS = lis(DESSIN)
    CORPS = CORPS_

    def rangees(self):
        def marche(k):
            j = ("patte : arrière", "patte : arrière pied") if k < 3 else ("patte : avant", "patte : avant pied")
            return dict(moves=[(CORPS_, move(0, (0, -1, -2, 0, -1, -2)[k])), (j, move((0, 2, 1, 0, 2, 1)[k] - 1, -(k % 3 == 1) * 2))] +
                        ouvre((0, 2, 4, 0, 2, 4)[k]))

        def armer(t):
            return dict(dx=-2 * t, dy=1 if t > 0.5 else 0, moves=ouvre(22 * t) + [(CORPS_, move(0, 2 * t))])

        def frapper(t):
            a = {0.0: 26, 0.25: 4, 0.5: 0, 0.75: 0, 1.0: 0}[t]
            return dict(dx={0.0: 5, 0.25: 6, 0.5: 4, 0.75: 2, 1.0: 0}[t], dy={0.0: -6, 0.25: -3, 0.5: 0, 0.75: 0, 1.0: 0}[t], moves=ouvre(a),
                        add=etincelles(LUEUR[1], (52, 34), 3, 4) if t == 0.25 else [])

        def armer_crachat(t):
            return dict(moves=ouvre(14 * t), cols={"gorge": LUEUR[1]} if t >= 0.5 else {})

        def crachat(t):
            s = [Em(FER[2], 52 + 8 * t, 30 - 2 * t, 55 + 8 * t, 33 - 2 * t, "scorie"), Em(FER[1], 53 + 6 * t, 36, 56 + 6 * t, 39, "scorie"),
                 Em(FER[2], 52 + 8 * t, 41 + 2 * t, 55 + 8 * t, 44 + 2 * t, "scorie")] if t < 0.75 else []
            return dict(moves=ouvre(18 * (1 - t)), add=s)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("crachat", armer_crachat, crachat, "fire")],
                          repos=lambda k: dict(moves=ouvre((0, 1, 3, 1, 0, 0)[k])),
                          cri=lambda k: dict(moves=ouvre(24) if 1 <= k <= 4 else []))


emit(Machelot, __name__)
