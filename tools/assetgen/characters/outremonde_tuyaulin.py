"""Outremonde, La Forge noyée : le Tuyaulin (64x64, box 24x34), un tuyau de soufflerie qui a pris racine dans la scorie. Le
pied planté dans une motte de mâchefer, le fût de fer cerclé qui se coude vers l'avant, la bouche de braise, deux yeux
blancs sous le coude, la fente de braise où luit le cœur. Il crache des braises en rafales et fait jaillir la fonte sous
les pieds de Nova. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
P #4a3228 12,64 18,56 28,54 40,56 46,64 [motte]
E #2b1d1a 18,58 22,61 [motte : trou]
P #3b4249 22,58 22,34 34,34 34,58 [fût]
T1 #5b656e 24,56 24,36 [fût : reflet]
T2 #23282e 21,50 35,50 [fût : cercle 1]
T2 #23282e 21,40 35,40 [fût : cercle 2]
E #5a1a0c 24,42 32,49 [logement du coeur]
E #ff9a3a 25,43 31,48 [coeur]
E #fff2d0 27,44 27,44 [point blanc]
P #3b4249 22,36 24,28 32,24 42,26 44,32 38,36 [coude]
T1 #5b656e 26,28 32,25 40,27 [coude : reflet]
E #23282e 40,25 48,35 [bouche : bord]
E #5a1a0c 42,27 47,33 [bouche]
E #ff7a3a 43,28 46,32 [bouche : braise]
E #fff2d0 31,32 32,33 [oeil : 1]
E #fff2d0 35,31 36,32 [oeil : 2]
"""

PLI = (28, 40)
HAUT = ("coude", "bouche", "oeil")


class Tuyaulin(Forgee):
    ID = "tuyaulin"
    W, H = 64, 64
    BOX = (16, 30, 40, 64)          # pivot [28, 64]
    MARKS = lis(DESSIN)
    CORPS = HAUT

    def rangees(self):
        def marche(k):
            return dict(moves=[(HAUT, turn(PLI, (0, -3, -5, -3, 0, 3)[k]))])

        def armer(t):
            return dict(moves=[(HAUT, turn(PLI, -10 * t))], cols={"bouche : braise": LUEUR[1]} if t >= 0.5 else {})

        def frapper(t):
            f = [jet((48, 30), (54, 29), LUEUR[1], 2), Em(BRAISE[0], 50, 26, 52, 28, "braise"), Em(BRAISE[0], 51, 32, 53, 34, "braise")] if t < 0.75 else []
            return dict(moves=[(HAUT, turn(PLI, {0.0: 6, 0.25: 2, 0.5: 6, 0.75: 2, 1.0: 0}[t]))], add=f)

        def armer_jaillissement(t):
            return dict(moves=[(HAUT, turn(PLI, 12 * t)), (("fût",), scale((28, 58), 1, 1 - 0.06 * t))],
                        add=[poussiere(12, 63, 2), poussiere(46, 63, 2)] if t >= 0.5 else [])

        def jaillissement(t):
            return dict(moves=[(HAUT, turn(PLI, 12 * (1 - t)))], dy=1 if t < 0.5 else 0,
                        add=gouttes([(14, 60 - 6 * t), (44, 60 - 8 * t)], BRAISE[0]) if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "fire"), ("jaillissement", armer_jaillissement, jaillissement, "fire")],
                          cri=lambda k: dict(moves=[(HAUT, turn(PLI, -14))] if 1 <= k <= 4 else []))


emit(Tuyaulin, __name__)
