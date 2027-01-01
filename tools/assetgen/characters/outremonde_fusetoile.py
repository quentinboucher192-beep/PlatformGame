"""Outremonde, l'Archipel des lunes (seconde vague) : Fusétoile (52x40, box 20x14), une étoile filante tombée trop bas.
Une étoile d'or à cinq branches bordée de rouille, un reflet clair sur le haut, deux yeux noirs ; derrière elle une traîne de
feu et deux étincelles d'opale. Le cœur de comète luit au creux de l'étoile. Elle s'élève en tournant puis pique en brûlant ;
elle s'embrase et lâche trois éclats en éventail. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

S = (30, 21)                      # the middle of the star


def etoile(c, r, ri, rot=0.0):
    pts = []
    for i in range(10):
        a = math.radians(-90 + rot + 36 * i)
        rr = r if i % 2 == 0 else ri
        pts.append("%g,%g" % (round(c[0] + rr * math.cos(a), 1), round(c[1] + rr * math.sin(a), 1)))
    return " ".join(pts)


DESSIN = """
E #e4fbf6 10,13 11,14 [étincelle : 1]
E #b8eee6 13,27 14,28 [étincelle : 2]
P #b8642a 27,17 10,15 15,20 8,23 15,25 27,25 [queue : braise]
P #f0a04a 27,19 13,17 17,21 12,23 27,23 [queue : feu]
T1 #ffd27a 26,21 16,21 [queue : trait]
P #6e3a1c %s [étoile : ombre]
P #f0a04a %s [étoile : bord]
P #ffd27a %s [étoile]
P #fff4d6 %s [étoile : reflet]
E #1f3140 28,21 32,25 [logement du coeur]
E #7fe8ff 29,22 31,24 [coeur]
E #e8fdff 29,22 29,22 [point blanc]
E #0c1218 29,17 29,18 [oeil : 1]
E #0c1218 32,17 32,18 [oeil : 2]
""" % (etoile((S[0], S[1] + 1), 8.5, 4.2), etoile(S, 8.5, 4.2), etoile(S, 7.5, 3.6), etoile((S[0], S[1] - 1.5), 4.5, 2.2))

RACINE = (27, 21)
QUEUE = ("queue", "étincelle")
ETOILE = ("étoile",)
VIF = {"queue : braise": COMETE[2], "queue : feu": COMETE[1], "étoile": COMETE[0], "étoile : bord": COMETE[1]}


def eclat_etoile(x, y, col=COMETE[1], label="éclat"):
    """One spark of the star: a little cross of gold round a white point."""
    return [Pm(col, [(x, y - 2), (x + 1, y - 0.5), (x + 2.5, y), (x + 1, y + 0.5), (x, y + 2), (x - 1, y + 0.5), (x - 2.5, y), (x - 1, y - 0.5)], label),
            Em(COMETE[0], x, y, x, y, label + " : coeur")]


class Fusetoile(Lunaire):
    ID = "fusetoile"
    W, H = 52, 40
    BOX = (16, 14, 36, 28)          # pivot [26, 28]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = ("étoile", "oeil", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -1, 0, 1, 1)[k], tilt=(0, 2, 3, 2, 0, -2)[k], center=S,
                        moves=[(QUEUE, scale(RACINE, (1.0, 1.1, 1.2, 1.1, 1.0, 0.9)[k], 1.0)), (ETOILE, turn(S, (0, 4, 8, 4, 0, -4)[k]))])

        def armer(t):   # it climbs, spinning, the trail catches
            return dict(dy=-3 * t, dx=-t, tilt=-15 * t, center=S, cols=VIF if t >= 0.5 else {},
                        moves=[(ETOILE, turn(S, -36 * t)), (QUEUE, scale(RACINE, 1 + 0.2 * t, 1 + 0.2 * t))])

        def frapper(t):  # the burning dive
            u = 1 - t
            add = gouttes([(14 - 2 * u, 14), (10 - 2 * u, 18)], COMETE[1], "étincelle") if t < 0.5 else []
            return dict(dx=5 * u, dy=4 * u, tilt=30 * u, center=S, cols=VIF if t < 0.75 else {}, add=add,
                        moves=[(ETOILE, turn(S, 36 * u)), (QUEUE, scale(RACINE, 1 + 0.5 * u, 1 - 0.2 * u))])

        def armer_tir(t):  # it flares, its points grow
            return dict(dx=-t, cols=VIF if t >= 0.5 else {}, moves=[(ETOILE, scale(S, 1 + 0.15 * t, 1 + 0.15 * t))],
                        under=[anneau(S, 11, COMETE[1], 16, "éclat")] if t >= 0.75 else [])

        def tir(t):        # three sparks in a fan
            d = 12 + 8 * t
            add = []
            if t < 0.75:
                for dx, dy in ((0.9, -0.45), (1.0, 0.0), (0.9, 0.45)):
                    add += eclat_etoile(round(S[0] + d * dx), round(S[1] + d * dy))
            return dict(dx=-1 if t < 0.5 else 0, moves=[(ETOILE, scale(S, 0.92 + 0.08 * t, 0.92 + 0.08 * t))], add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=[(QUEUE, scale(RACINE, (1.0, 1.08, 1.0, 0.94, 1.0, 1.08)[k], 1.0)), (ETOILE, turn(S, (0, 3, 6, 3, 0, -3)[k]))]),
                          cri=lambda k: dict(cols=VIF if 1 <= k <= 4 else {}))


emit(Fusetoile, __name__)
