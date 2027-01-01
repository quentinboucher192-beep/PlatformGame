"""Outremonde, l'Archipel des lunes (seconde vague) : la Gravilune (56x44, box 22x16), une grenouille de lune si lourde qu'elle
fait trembler le rocher. Un corps trapu de régolithe pâle, le dos piqué de cratères, le ventre clair ; deux yeux noirs
sur deux bosses rondes ; une grosse cuisse repliée et un petit bras devant. Le cœur de comète luit sur son flanc. Elle
s'écrase au sol avant de bondir et retombe dans un nuage de poussière, ou gonfle sa gorge et crache trois petites lunes en
éventail. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
E #958e7a 15,33 26,41 [patte : cuisse]
P #6a6456 13,40 24,39 26,42 12,42 [patte : pied]
E #958e7a 18,29 38,42 [corps : ombre]
E #bdb6a0 18,28 38,40 [corps]
E #ddd8c4 21,29 31,33 [corps : clair]
E #ddd8c4 28,36 37,41 [gorge]
E #6a6456 20,33 21,34 [corps : cratère 1]
E #958e7a 30,32 32,33 [corps : cratère 2]
E #958e7a 17,34 25,39 [patte : genou]
E #bdb6a0 18,34 23,37 [patte : genou clair]
E #958e7a 29,29 41,36 [tete : museau ombre]
E #bdb6a0 29,28 41,35 [tete : museau]
E #bdb6a0 29,24 34,30 [tete : bosse 1]
E #bdb6a0 34,24 39,30 [tete : bosse 2]
E #0c1218 30,25 33,28 [tete : oeil 1]
E #0c1218 35,25 38,28 [tete : oeil 2]
Px #f6f3e6 31,25 [tete : lueur 1]
Px #f6f3e6 36,25 [tete : lueur 2]
T1 #6a6456 33,34 40,33 [tete : bouche]
E #1f3140 23,34 29,40 [logement du coeur]
E #7fe8ff 24,35 28,39 [coeur]
E #e8fdff 25,36 25,36 [point blanc]
T2 #958e7a 35,38 38,42 [bras]
T1 #6a6456 36,42 40,42 [bras : main]
"""

SOL = 42
HANCHE = (22, 37)
TOUT = ("corps", "gorge", "tete", "patte", "bras", "logement du coeur", "coeur", "point blanc")
CORPS_ = ("corps", "gorge", "tete", "logement du coeur", "coeur", "point blanc")


def lunette(x, y):
    return [Em(REGOLITHE[1], x - 2, y - 2, x + 1, y + 1, "lunette"), Px(REGOLITHE[3], (x, y), "lunette : cratère")]


class Gravilune(Lunaire):
    ID = "gravilune"
    W, H = 56, 44
    BOX = (17, 26, 39, 42)          # pivot [28, 42]
    SOL = SOL
    MARKS = lis(DESSIN)
    CORPS = CORPS_

    def rangees(self):
        def marche(k):
            # des sauts courts : tassée, envolée, retombée
            dy = (0, -3, -5, -3, 0, 0)[k]
            sq = {0: 0.9, 4: 0.92}.get(k, 1.0)
            ext = [(("patte",), turn(HANCHE, -25)), ("bras", move(1, -1))] if 1 <= k <= 3 else []
            return dict(dy=dy, tilt=(0, -8, -4, 4, 0, 0)[k], moves=ext + [("*", scale((28, SOL), 2 - sq, sq))])

        def armer(t):
            # elle s'écrase sur ses cuisses, la gorge gonflée
            return dict(dx=-round(t), tilt=-6 * t, moves=[("*", scale((28, SOL), 1 + 0.15 * t, 1 - 0.2 * t)), ("gorge", scale((32, 38), 1 + 0.2 * t))])

        def frapper(t):
            if t < 0.5:
                # en l'air, tendue de tout son long
                dy = {0.0: -12, 0.25: -8}[t]
                return dict(dx=3, dy=dy, tilt={0.0: -10, 0.25: 8}[t],
                            moves=[(("patte",), chain(turn(HANCHE, -20), move(-3, 2))), ("bras", turn((35, 38), -50)), ("*", scale((28, SOL), 1.05, 1.0))])
            # retombée : le rocher tremble
            add = [nuage(14, SOL, 3), nuage(44, SOL, 3), nuage(10, SOL - 1, 2, REGOLITHE[1]), nuage(48, SOL - 1, 2, REGOLITHE[1])] + \
                miettes(REGOLITHE[1], [(12, SOL - 6), (46, SOL - 7)]) if t == 0.5 else ([nuage(12, SOL, 2), nuage(46, SOL, 2)] if t == 0.75 else [])
            return dict(dx=2 if t < 1 else 0, moves=[("*", scale((28, SOL), {0.5: 1.25, 0.75: 1.08, 1.0: 1.0}[t], {0.5: 0.72, 0.75: 0.92, 1.0: 1.0}[t]))], add=add)

        def armer_tir(t):
            # la gorge se gonfle comme une petite lune, la tête se relève
            return dict(dx=-round(t), tilt=-8 * t, moves=[("gorge", scale((33, 38), 1 + 0.5 * t)), ("tete : bouche", move(0, round(2 * t)))],
                        cols={"gorge": REGOLITHE[0]} if t >= 0.75 else {})

        def tir(t):
            add = []
            if t < 1:
                d = 4 + 8 * t
                add = lunette(40 + d, 31 - 1.1 * d) + lunette(42 + d, 33 - 0.3 * d) + lunette(40 + d, 35 + 0.4 * d)
                if t == 0.0:
                    add += miettes(REGOLITHE[0], [(42, 30), (43, 38)])
            return dict(dx=1 if t < 0.5 else 0, tilt=4 if t < 0.5 else 0, moves=[("gorge", scale((33, 38), 1 - 0.1 * (t < 0.5)))], add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=[("gorge", scale((33, 38), (1, 1.06, 1.12, 1.06, 1, 1)[k]))]),
                          cri=lambda k: dict(moves=[("gorge", scale((33, 38), 1.4))] if 1 <= k <= 4 else []))


emit(Gravilune, __name__)
