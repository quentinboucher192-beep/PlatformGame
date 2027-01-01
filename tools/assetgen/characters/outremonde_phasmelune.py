"""Outremonde, l'Archipel des lunes (seconde vague) : la Phasmelune (56x58, box 18x34), un phasme d'opale long comme une branche,
dressé sur les rochers. Un abdomen fin d'opale qui porte le cœur de comète, un thorax en baguette, une petite tête aux yeux
noirs et deux antennes ; quatre longues pattes de nuit coudées ; deux bras fauchants repliés devant, comme en prière ; trois
éclats d'opale piqués le long du dos. Il lève ses faux et fauche de haut en bas, ou secoue son dos et lance ses éclats en
éventail. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
T1 #456575 25,46 19,50 17,56 [pattes : arrière 1]
T1 #456575 26,45 31,50 33,56 [pattes : arrière 2]
T1 #5e7f8f 26,38 21,44 20,56 [pattes : milieu 1]
T1 #5e7f8f 27,37 32,43 30,56 [pattes : milieu 2]
E #367a88 22,34 29,51 [corps : ombre]
E #57aeb4 22,33 28,50 [corps]
E #86d8d2 23,34 26,42 [corps : clair]
T1 #367a88 23,47 28,47 [corps : anneau 1]
T1 #367a88 22,44 28,44 [corps : anneau 2]
T2 #57aeb4 26,35 30,23 [thorax]
T1 #86d8d2 27,33 30,24 [thorax : clair]
P #e4fbf6 21,38 18,35 22,37 [epine : 1]
P #e4fbf6 23,33 21,29 25,32 [epine : 2]
P #b8eee6 27,28 25,24 29,27 [epine : 3]
E #1f3140 22,38 27,43 [logement du coeur]
E #7fe8ff 23,39 26,42 [coeur]
E #e8fdff 24,40 24,40 [point blanc]
T1 #367a88 32,19 35,12 39,10 [tete : antenne 1]
T1 #57aeb4 31,19 32,12 35,9 [tete : antenne 2]
E #367a88 29,18 36,24 [tete : ombre]
E #57aeb4 29,17 36,23 [tete]
E #b8eee6 30,17 33,19 [tete : clair]
E #0c1218 32,19 35,21 [tete : oeil]
Px #f6f3e6 33,19 [tete : lueur]
T1 #86d8d2 30,26 36,31 [faux : bras]
T1 #e4fbf6 36,31 35,22 [faux : lame]
"""

SOL = 56
EPAULE = (30, 26)
HAUT = ("corps", "thorax", "epine", "tete", "faux", "logement du coeur", "coeur", "point blanc")


def faux(bras, lame=0):
    """Le bras tourne à l'épaule, la lame au coude."""
    coude = turn(EPAULE, bras)((36, 31))
    return [("faux : bras", turn(EPAULE, bras)), ("faux : lame", chain(turn(EPAULE, bras), turn(coude, lame)))]


def eclat_vol(x, y, a, col=OPALE[0]):
    """Un éclat d'opale lancé, pointé dans sa direction."""
    pts = [(x + 3, y), (x - 1, y - 1), (x - 2, y + 1)]
    return Pm(col, [turn((x, y), a)(q) for q in pts], "éclat lancé")


class Phasmelune(Lunaire):
    ID = "phasmelune"
    W, H = 56, 58
    BOX = (19, 22, 37, 56)          # pivot [28, 56]
    SOL = SOL
    MARKS = lis(DESSIN)
    CORPS = HAUT

    def rangees(self):
        def marche(k):
            # il se balance sur place comme une branche au vent, un pas lent
            a = ("pattes : arrière 1", "pattes : milieu 2") if k < 3 else ("pattes : arrière 2", "pattes : milieu 1")
            return dict(dx=(0, 1, 1, 0, -1, -1)[k], moves=[(a, move(1, -2 if k % 3 == 1 else 0)), (HAUT, turn((26, 48), (0, 3, 5, 3, 0, -3)[k]))])

        def armer(t):
            # il se dresse, les deux faux levées haut derrière la tête
            return dict(dx=-round(t), moves=[(HAUT, turn((26, 48), -10 * t))] + faux(-110 * t, 60 * t))

        def frapper(t):
            b = {0.0: 10, 0.25: 20, 0.5: 14, 0.75: 6, 1.0: 0}[t]
            add = []
            if t <= 0.25:
                add = [Tm(1, OPALE[1], [(38, 14), (44, 20), (46, 28), (44, 36)], "fauche"), Tm(1, OPALE[0], [(41, 18), (45, 26)], "fauche")]
            elif t == 0.5:
                add = [Tm(1, OPALE[2], [(44, 24), (45, 32), (42, 38)], "fauche")]
            return dict(dx=2 if t < 0.75 else 0, moves=[(HAUT, turn((26, 48), b * 0.6))] + faux(-10 + b, -30 + b), add=add)

        def armer_tir(t):
            # il secoue le dos : ses éclats s'allument
            sh = (0, 1, -1, 1)[int(t * 4) - 1]
            return dict(dx=sh, moves=[(HAUT, turn((26, 48), -14 * t))] + faux(-30 * t, 20 * t),
                        cols={"epine": OPALE[0], "corps : clair": OPALE[0]} if t >= 0.5 else {},
                        add=etincelles(OPALE[1], (22, 32), 7, 5, 0.3 * t) if t >= 0.75 else [])

        def tir(t):
            add = []
            if t < 1:
                d = 6 + 10 * t
                add = [eclat_vol(34 + d, 24 - d * 0.7, -35), eclat_vol(36 + d, 30, 0, OPALE[1]), eclat_vol(34 + d, 36 + d * 0.5, 25)]
            return dict(dx=1 if t < 0.5 else 0, hide=("epine",) if t < 1 else (), moves=[(HAUT, turn((26, 48), 8 if t < 0.5 else 2))] + faux(10, -10), add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=[(HAUT, turn((26, 48), (0, 1, 2, 2, 1, 0)[k])), (("tete : antenne 1", "tete : antenne 2"), turn((32, 19), (0, -4, -6, -4, 0, 2)[k]))]),
                          cri=lambda k: dict(moves=faux(-100, 50) if 1 <= k <= 4 else []))


emit(Phasmelune, __name__)
