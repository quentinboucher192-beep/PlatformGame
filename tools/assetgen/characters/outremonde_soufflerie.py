"""Outremonde, La Forge noyée (champion 2) : La Soufflerie (104x76, box 44x36), un soufflet de forge qui respire tout seul
et vole. Deux planches de bois cerclées de fer, le cuir plissé entre elles, la tuyère de fer vers l'avant et sa bouche de
braise, les deux poignées à l'arrière comme une queue, deux volets de cuir qui battent sur le dos ; le cœur de braise luit
par une déchirure du cuir. Elle crache des braises, pique par sa tuyère, souffle Nova vers la lave. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
T2 #4a3228 33,41 23,33 [poignée : haut]
T2 #4a3228 33,46 23,54 [poignée : bas]
E #6e4b36 20,30 24,34 [poignée : boule haut]
E #6e4b36 20,52 24,56 [poignée : boule bas]
P #45222a 60,30 48,16 58,18 66,30 [aile : arrière]
P #6e3a3d 34,43 70,31 75,37 76,43 75,49 70,55 [cuir]
T1 #45222a 44,41 44,46 [cuir : pli]
T1 #45222a 52,38 52,49 [cuir : pli]
T1 #45222a 60,36 60,51 [cuir : pli]
T1 #45222a 68,34 68,53 [cuir : pli]
T1 #955851 46,40 66,34 [cuir : reflet]
E #24131a 47,42 55,48 [déchirure]
E #5a1a0c 48,43 54,47 [logement du coeur]
E #ff9a3a 49,43 53,47 [coeur]
E #fff2d0 50,44 50,44 [point blanc]
P #96704c 32,40 70,29 73,32 35,43 [haut : planche]
T1 #c49a6c 36,40 68,31 [haut : reflet]
T1 #5b656e 46,37 47,40 [haut : cerclage]
T1 #5b656e 60,33 61,36 [haut : cerclage]
P #6e4b36 32,46 70,56 72,53 35,44 [bas : planche]
T1 #4a3228 36,47 68,55 [bas : ombre]
T1 #5b656e 46,49 47,52 [bas : cerclage]
T1 #5b656e 60,52 61,55 [bas : cerclage]
E #3b4249 30,41 35,46 [charnière]
P #5b656e 73,39 88,42 88,45 73,48 [tuyère]
T1 #87939d 74,40 87,42 [tuyère : reflet]
T1 #23282e 74,47 87,45 [tuyère : ombre]
E #5a1a0c 86,41 90,46 [tuyère : bouche]
E #ff7a3a 87,42 89,45 [tuyère : braise]
P #6e3a3d 56,30 44,12 56,14 64,29 [aile : avant]
T1 #955851 55,28 48,15 [aile : nervure]
"""

HINGE = (33, 43)
WING = (58, 30)


def souffle(o):
    """Ouvert de `o` degrés (le haut monte, le bas descend, le cuir gonfle)."""
    return [(("haut", "aile"), turn(HINGE, -o)), ("bas", turn(HINGE, o)),
            (("cuir", "déchirure", "logement du coeur", "coeur", "point blanc"), scale((HINGE[0], 43), 1.0, 1 + o / 25.0))]


def ailes(deg):
    return [("aile", turn(WING, deg))]


def braises(n, spread=1.0):
    return [Em(BRAISE[0] if i % 2 else LUEUR[0], min(99, 91 + n * (1 + i)), 43 + spread * (i - 2) * n // 2, min(100, 92 + n * (1 + i)), 44 + spread * (i - 2) * n // 2, "braise")
            for i in range(5)]


class Soufflerie(Forgee):
    ID = "soufflerie"
    W, H = 104, 76
    BOX = (30, 24, 74, 60)          # x 30..74, y 24..60 : pivot [52, 60]
    MARKS = lis(DESSIN)
    VOL = True
    SOL = 60

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], moves=ailes((-20, -8, 10, 22, 8, -10)[k]) + souffle((0, 2, 4, 4, 2, 0)[k]))

        def armer(t):
            return dict(moves=souffle(8 * t) + ailes(-10 * t))

        def frapper(t):
            return dict(moves=souffle({0.0: 0, 0.25: -2, 0.5: 0, 0.75: 2, 1.0: 2}[t]), add=braises(1 + int(3 * t)) if t < 1 else [],
                        cols={"tuyère : braise": LUEUR[1]} if t < 0.5 else {})

        def armer_pique(t):
            return dict(tilt=-14 * t, moves=ailes(-30 * t) + souffle(3 * t))

        def pique(t):
            trail = [Tm(1, LUEUR[0], [(28, 30), (14, 24)], "traînée"), Tm(1, BRAISE[0], [(30, 38), (16, 34)], "traînée")] if t < 0.75 else []
            return dict(tilt={0.0: 24, 0.25: 26, 0.5: 20, 0.75: 8, 1.0: 0}[t], moves=ailes(24), add=trail)

        def armer_souffle(t):
            return dict(moves=souffle(12 * t) + ailes(-16 * t), dx=-1 if t > 0.5 else 0)

        def souffler(t):
            o = {0.0: -2, 0.25: 6, 0.5: -2, 0.75: 6, 1.0: 0}[t]
            jets = [jet((90, 43), (100, 43), LUEUR[1], 2), jet((90, 41), (99, 37), LUEUR[0], 1), jet((90, 46), (99, 50), LUEUR[0], 1)]
            return dict(moves=souffle(o), add=jets if o < 0 else [], dx=1 if o < 0 else 0)

        def armer_cendre(t):
            return dict(moves=souffle(6 * t), cols={"tuyère : braise": LUEUR[1], "tuyère : bouche": BRAISE[1]} if t >= 0.5 else {})

        def cendre(t):
            glob = [Em(BRAISE[1], 91 + 4 * t * 2, 40, 97 + 4 * t * 2, 47, "boule"), Em(LUEUR[0], 93 + 8 * t, 42, 95 + 8 * t, 45, "boule : coeur")] if t < 0.75 else []
            return dict(moves=souffle(-2 if t < 0.5 else 0), add=glob + ([poussiere(86, 36, 3, CENDRE[0])] if t < 0.5 else []))

        return self.rangs(marche, [("", armer, frapper, "fire"), ("pique", armer_pique, pique, "fire"),
                                   ("souffle", armer_souffle, souffler, "fire"), ("cendre", armer_cendre, cendre, "fire")],
                          repos=lambda k: dict(moves=ailes((0, -6, -10, -6, 0, 4)[k]) + souffle((0, 1, 2, 2, 1, 0)[k])),
                          cri=lambda k: dict(moves=souffle(10 if 1 <= k <= 4 else 0) + ailes(-24 if 1 <= k <= 4 else 0)))


emit(Soufflerie, __name__)
