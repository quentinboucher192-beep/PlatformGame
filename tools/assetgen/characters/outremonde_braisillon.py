"""Outremonde, La Forge noyée : le Braisillon (64x48, box 20x18), un papillon de nuit de la forge. Le thorax de fer noir où
luit le cœur de braise, l'abdomen annelé de braise, la tête aux antennes de fil de fer ; deux paires d'ailes de cendre fine
nervurées de feu, une tache de lueur sur l'aile avant. Il lâche ses braises en éventail, puis pique. Il vole au ras de la
lave, et dedans. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
P #857b6a 28,24 13,11 8,20 16,29 [arrière : aile]
T1 #c2481c 27,24 12,15 [arrière : nervure]
P #3b4249 23,29 15,33 12,37 21,33 [abdomen]
T1 #c2481c 16,33 21,31 [abdomen : anneau]
T1 #23282e 26,31 24,36 [pattes : 1]
T1 #23282e 30,31 31,36 [pattes : 2]
E #23282e 22,24 34,32 [thorax]
E #5a1a0c 25,25 31,31 [logement du coeur]
E #ff9a3a 26,26 30,30 [coeur]
E #fff2d0 27,27 27,27 [point blanc]
E #3b4249 33,22 39,28 [tête]
T1 #5b656e 36,22 40,14 43,13 [antenne : 1]
T1 #5b656e 38,23 44,17 46,17 [antenne : 2]
E #fff2d0 37,24 38,25 [oeil]
P #cfc6b0 29,23 40,6 48,12 38,24 [avant : aile]
T1 #ff7a3a 30,23 42,10 [avant : nervure]
T1 #857b6a 36,23 46,13 [avant : bord]
E #ff9a3a 41,11 43,13 [avant : tache]
"""

RACINE = (29, 24)
AVANT = ("avant",)
ARRIERE = ("arrière",)


def ailes(a, b=None):
    b = a if b is None else b
    return [(AVANT, turn(RACINE, a)), (ARRIERE, turn(RACINE, -b))]


class Braisillon(Forgee):
    ID = "braisillon"
    W, H = 64, 48
    BOX = (18, 18, 38, 36)          # pivot [28, 36]
    MARKS = lis(DESSIN)
    VOL = True
    SOL = 36
    CORPS = ("antenne",)

    def rangees(self):
        def marche(k):
            a = (-10, 8, 26, 34, 18, -2)[k]
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], moves=ailes(a, a * 0.6))

        def armer(t):
            return dict(moves=ailes(-24 * t, -14 * t), cols={"avant : tache": LUEUR[1]} if t >= 0.5 else {})

        def frapper(t):
            a = {0.0: 30, 0.25: 36, 0.5: 20, 0.75: 6, 1.0: 0}[t]
            e = gouttes([(44 + 7 * t, 22 - 4 * t), (45 + 8 * t, 26), (44 + 7 * t, 30 + 4 * t)], BRAISE[0]) if t < 0.75 else []
            return dict(moves=ailes(a, a * 0.6), add=e)

        def armer_pique(t):
            return dict(tilt=-6 * t, moves=ailes(-22 * t, -16 * t))

        def pique(t):
            trail = [Tm(1, LUEUR[0], [(16, 18), (8, 12)], "traînée"), Tm(1, BRAISE[0], [(18, 26), (9, 22)], "traînée")] if t < 0.75 else []
            return dict(tilt={0.0: 30, 0.25: 32, 0.5: 24, 0.75: 10, 1.0: 0}[t], moves=ailes(36, 20), add=trail)

        return self.rangs(marche, [("", armer, frapper, "fire"), ("pique", armer_pique, pique, "hit")],
                          repos=lambda k: dict(moves=ailes((0, 6, 12, 6, 0, -6)[k], (0, 4, 8, 4, 0, -4)[k])),
                          cri=lambda k: dict(moves=ailes(-28, -18) if 1 <= k <= 4 else []))


emit(Braisillon, __name__)
