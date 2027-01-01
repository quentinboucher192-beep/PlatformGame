"""Outremonde, l'Archipel des lunes (seconde vague) : Crochelune (52x44, box 22x18), un poisson-lune à la lèvre percée.
Un corps rond de régolithe tacheté comme une petite lune, clair en haut et sombre au ventre, deux hautes nageoires de nuit
(dessus et dessous) et une queue courte en gouvernail, une nageoire de côté, un gros œil rond, des lèvres épaisses où pend un
hameçon d'or. Le cœur de comète luit au milieu du corps. Il recule, ouvre la gueule et mord lourdement ; il rejette la tête
en arrière et lance son hameçon au bout d'un fil. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #30495a 16,19 11,16 12,22 11,29 16,27 [queue]
T1 #456575 12,18 13,22 12,27 [queue : reflet]
P #30495a 22,17 24,7 29,9 28,17 [nageoire : dorsale]
T1 #5e7f8f 24,9 24,16 [nageoire : dorsale, reflet]
P #30495a 22,28 23,37 28,35 27,28 [nageoire : ventrale]
E #6a6456 14,15 34,31 [corps : ombre]
E #958e7a 14,14 34,29 [corps]
E #bdb6a0 16,14 31,23 [corps : clair]
E #ddd8c4 19,15 25,17 [corps : reflet]
E #958e7a 17,23 19,25 [corps : tache]
E #958e7a 25,26 27,28 [corps : tache 2]
E #bdb6a0 29,25 30,26 [corps : tache 3]
E #6a6456 32,19 36,24 [lèvre]
E #958e7a 33,19 36,21 [lèvre : haute]
T1 #3f3a33 34,22 36,22 [bouche]
T1 #ffd27a 35,23 35,26 34,27 32,27 32,25 [hameçon]
E #fff4d6 35,23 35,23 [hameçon : reflet]
P #456575 24,24 19,27 24,28 [nageoire : côté]
E #f6f3e6 27,15 31,19 [oeil : blanc]
E #0c1218 29,16 31,18 [oeil]
E #1f3140 18,17 23,22 [logement du coeur]
E #7fe8ff 19,18 22,21 [coeur]
E #e8fdff 20,19 20,19 [point blanc]
"""

MID = (24, 22)
ARRIERE = (16, 23)
NAGEOIRES = ("nageoire",)
HAMECON = ("hameçon",)


def hamecon(x, y, col=COMETE[1], label="hameçon lancé"):
    """The golden hook in flight (its shank at x, y), a white glint."""
    return [Tm(1, col, [(x, y), (x, y + 3), (x - 1, y + 4), (x - 3, y + 4), (x - 3, y + 2)], label), Em(COMETE[0], x, y, x, y, label + " : reflet")]


class Crochelune(Lunaire):
    ID = "crochelune"
    W, H = 52, 44
    BOX = (15, 14, 37, 32)          # pivot [26, 32]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = ("corps", "lèvre", "bouche", "hameçon", "oeil", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def godille(a):
            return [(("queue",), turn(ARRIERE, a)), (("nageoire : côté",), turn((24, 25), -a))]

        def marche(k):   # a slow sculling, the fins swinging
            a = (0, 10, 16, 10, 0, -10)[k]
            return dict(dy=(0, -1, -1, 0, 1, 1)[k], tilt=(0, 1, 2, 1, 0, -1)[k], center=MID,
                        moves=godille(a) + [(("nageoire : dorsale",), turn((25, 17), -a * 0.4)), (("nageoire : ventrale",), turn((25, 28), a * 0.4))])

        def armer(t):   # it backs off, the jaw drops open, the fins flare
            r = 1 + 1.5 * t
            return dict(dx=-2 * t, tilt=-6 * t, center=MID, hide=("bouche",),
                        moves=godille(14 * t) + [(("nageoire : dorsale",), turn((25, 17), -10 * t)), (("nageoire : ventrale",), turn((25, 28), 10 * t))],
                        add=[Em(OEIL, 34 - r / 2, 21.5 - r, 35 + r / 2, 22.5 + r, "gueule"), Px(REGOLITHE[0], (34, 21 - round(r)), "dent"),
                             Px(REGOLITHE[0], (34, 22 + round(r)), "dent")])

        def frapper(t):  # the heavy bite: the jaw slams shut in front
            u = 1 - t
            add = [anneau((38, 22), 3, REGOLITHE[1], 10, "choc")] if t < 0.5 else []
            return dict(dx=5 * u, tilt=6 * u, center=MID, add=add, moves=godille(-12 * u))

        def armer_tir(t):  # the head thrown back, the hook shines
            return dict(dx=-t, tilt=-12 * t, center=MID, cols={"hameçon": COMETE[0]} if t >= 0.5 else {}, moves=godille(10 * t))

        def tir(t):        # the hook flies on its line, then comes back to the lip
            if t >= 0.75:
                return dict(moves=godille(-4))
            hx, hy = 38 + 9 * (1 - abs(1 - 2 * t) * 0.3), 18 + 2 * t
            return dict(tilt=6 * (1 - t), center=MID, hide=HAMECON,
                        add=[Tm(1, OPALE[2], [(35, 23), (hx, hy)], "fil")] + hamecon(round(hx), round(hy)))

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=godille((0, 6, 10, 6, 0, -6)[k])),
                          cri=lambda k: dict(moves=[(("nageoire : dorsale",), turn((25, 17), -10)), (("nageoire : ventrale",), turn((25, 28), 10))] if 1 <= k <= 4 else []))


emit(Crochelune, __name__)
