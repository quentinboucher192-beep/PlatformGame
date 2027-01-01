"""Outremonde, l'Archipel des lunes (seconde vague) : Bolidon (56x50, box 18x18), un bolide grand comme un poing.
Une boule de régolithe noircie, piquée de deux cratères et fendue de fêlures encore rouges, avec derrière elle la traîne de
feu de sa chute et deux bouffées de fumée ; un œil noir sous un sourcil froncé, une bouche de braise. Le cœur de comète luit
au milieu de la pierre. Il se cabre, attise sa traîne et pique droit devant ; il ouvre la bouche et crache une comète.
Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
E #958e7a 8,9 12,12 [fumée : 1]
E #bdb6a0 13,7 16,10 [fumée : 2]
P #b8642a 22,16 10,10 14,16 8,19 15,22 11,27 22,30 [queue : braise]
P #f0a04a 22,18 13,13 16,18 11,21 16,23 14,26 22,28 [queue : feu]
P #ffd27a 22,20 17,17 18,21 16,24 22,26 [queue : flamme]
E #3f3a33 20,16 36,32 [corps : ombre]
E #6a6456 20,15 36,31 [corps]
E #958e7a 21,15 34,27 [corps : pierre]
E #bdb6a0 23,16 30,20 [corps : reflet]
E #ddd8c4 24,16 27,17 [corps : éclat]
E #3f3a33 22,25 25,28 [corps : cratère]
E #6a6456 28,27 30,29 [corps : cratère petit]
T1 #f0a04a 21,22 23,23 24,25 [corps : fêlure]
T1 #f0a04a 31,29 33,27 [corps : fêlure basse]
E #1f3140 24,20 29,25 [logement du coeur]
E #7fe8ff 25,21 28,24 [coeur]
E #e8fdff 26,22 26,22 [point blanc]
E #ddd8c4 30,17 34,21 [oeil : blanc]
E #0c1218 32,18 34,20 [oeil]
E #f6f3e6 33,18 33,18 [oeil : reflet]
T1 #3f3a33 29,16 35,18 [sourcil]
T1 #6e3a1c 32,23 35,22 [bouche]
"""

MID = (28, 23)
RACINE = (22, 23)
QUEUE = ("queue",)
VIF = {"queue : braise": COMETE[2], "queue : feu": COMETE[1], "queue : flamme": COMETE[0]}


def comete(x, y, n=1.0):
    """The comet it spits: a gold head, a white core, a trail of fire behind."""
    return [Tm(3, COMETE[3], [(x - 7 * n, y), (x, y)], "comète : traîne"), Tm(1, COMETE[2], [(x - 6 * n, y), (x, y)], "comète : feu"),
            Em(COMETE[2], x - 2, y - 2, x + 2, y + 2, "comète"), Em(COMETE[1], x - 1, y - 1, x + 2, y + 1, "comète : tête"),
            Em(COMETE[0], x, y - 1, x + 1, y, "comète : coeur")]


class Bolidon(Lunaire):
    ID = "bolidon"
    W, H = 56, 50
    BOX = (19, 15, 37, 33)          # pivot [28, 33]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = ("corps", "oeil", "sourcil", "bouche", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def marche(k):
            s = (1.0, 1.1, 1.2, 1.1, 1.0, 0.9)[k]
            return dict(dy=(0, -1, -1, 0, 1, 1)[k], tilt=(0, 2, 4, 2, 0, -2)[k], center=MID,
                        moves=[(QUEUE, scale(RACINE, s, 1.0)), ("fumée", move(-(k % 3), -(k % 3)))])

        def armer(t):   # it rears up, the trail flares
            return dict(dy=-2 * t, dx=-t, tilt=-12 * t, center=MID, cols=VIF if t >= 0.5 else {},
                        moves=[(QUEUE, scale(RACINE, 1 + 0.3 * t, 1 + 0.15 * t)), ("fumée", move(-t, -t))])

        def frapper(t):  # the dive, straight down on you
            u = 1 - t
            add = [nuage(18, 32, 3, REGOLITHE[3]), nuage(13, 27, 2, REGOLITHE[2])] if t < 0.75 else []
            return dict(dx=5 * u, dy=4 * u, tilt=28 * u, center=MID, cols=VIF if t < 0.5 else {}, add=add,
                        moves=[(QUEUE, scale(RACINE, 1 + 0.5 * u, 1 - 0.2 * u)), ("fumée", move(-2 * u, -2 * u))])

        def armer_tir(t):  # the mouth opens on an ember
            r = 1 + 2 * t
            return dict(dx=-t, tilt=-5 * t, center=MID, hide=("bouche",),
                        add=[Em(OEIL, 32, 21, 35, 24, "gueule"), Em(COMETE[1], 34 - r / 2, 22.5 - r / 2, 34 + r / 2, 22.5 + r / 2, "braise")])

        def tir(t):
            add = comete(39 + 8 * t, 23, 1 + t) if t < 0.75 else []
            if t < 0.5:
                add = [Em(OEIL, 32, 21, 35, 24, "gueule")] + add
            return dict(dx=-1 if t < 0.5 else 0, hide=("bouche",) if t < 0.5 else (), add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=[(QUEUE, scale(RACINE, (1.0, 1.08, 1.0, 0.94, 1.0, 1.08)[k], 1.0)),
                                                      ("fumée", move(-(k % 2), -(k // 2) % 2))]),
                          cri=lambda k: dict(cols=VIF if 1 <= k <= 4 else {}))


emit(Bolidon, __name__)
