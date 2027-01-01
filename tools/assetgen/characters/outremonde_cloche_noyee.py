"""Outremonde, La Forge noyée (seigneur 3) : La Cloche noyée (112x104, box 48x52), la grande cloche fondue pour la forge et
tombée dans la lave avant d'être pendue : un bronze sombre cerclé de deux bandes, sa lèvre évasée, son anneau de suspension
et un bout de chaîne rompue, une fêlure où luit la lave ; le cœur de braise entre ses bandes, le battant qui pend sous la
lèvre. Elle sonne un glas qui roule au sol, saute et retombe de tout son poids. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
T1 #5b656e 60,41 60,34 [chaîne]
E #5b656e 58,29 62,34 [chaîne : maillon]
E #3b4249 54,96 64,104 [battant]
E #4a3228 55,40 65,48 [anneau]
EFFACE (transparent) ellipse 58,42 62,46 [anneau : jour]
P #6e4b36 56,52 56,46 64,46 64,52 [couronne]
P #96704c 38,96 40,88 44,72 46,60 52,54 60,52 68,54 72,60 74,72 78,88 80,96 [cloche]
P #6e4b36 74,72 78,88 80,94 74,94 72,80 [cloche : ombre]
T2 #d8b45c 48,62 46,72 44,86 [cloche : reflet]
T1 #6e4b36 46,66 72,66 [bande : haut]
T1 #6e4b36 42,84 77,84 [bande : bas]
T2 #c2481c 67,57 63,64 67,72 64,80 [fêlure]
T1 #ff7a3a 66,59 64,64 [fêlure : lueur]
E #5a1a0c 50,70 60,80 [logement du coeur]
E #ff9a3a 51,71 59,79 [coeur]
E #fff2d0 53,72 54,73 [point blanc]
P #6e4b36 34,100 36,94 82,94 84,100 [lèvre]
T1 #d8b45c 37,95 81,95 [lèvre : reflet]
"""

GROUND = 104
CROWN = (60, 44)
BODY = ("cloche", "bande", "fêlure", "logement du coeur", "coeur", "point blanc", "lèvre", "couronne", "anneau", "chaîne", "battant")


def battant(deg):
    return [("battant", turn((59, 94), deg))]


class ClocheNoyee(Forgee):
    ID = "cloche_noyee"
    W, H = 112, 104
    BOX = (34, 52, 84, 104)         # x 34..84, y 52..104 : pivot [59, 104]
    MARKS = lis(DESSIN)
    CORPS = BODY

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -3, -5, -3, 0, 0)[k], tilt=(0, -3, 0, 3, 0, 0)[k], moves=battant((0, 10, 0, -10, 0, 0)[k]),
                        add=[poussiere(40, GROUND - 1), poussiere(78, GROUND - 1)] if k == 4 else [])

        def armer(t):
            return dict(tilt=-12 * t, center=CROWN, moves=battant(20 * t))

        def frapper(t):
            tl = {0.0: 10, 0.25: 16, 0.5: 14, 0.75: 6, 1.0: 0}[t]
            return dict(tilt=tl, center=CROWN, moves=battant(-20 * (1 - t)), add=[poussiere(90, GROUND - 1, 4)] if t in (0.25, 0.5) else [])

        def armer_glas(t):
            return dict(tilt=-8 * t, center=CROWN, moves=battant(25 * t))

        def glas(t):
            tl = {0.0: 8, 0.25: -6, 0.5: 5, 0.75: -3, 1.0: 0}[t]
            ring = [anneau((59, 80), 30 + 6 * (t * 4 % 2), LUEUR[0]), anneau((59, 80), 24, OR)] if t < 0.75 else []
            return dict(tilt=tl, center=CROWN, moves=battant(-tl * 3), add=ring)

        def armer_chute(t):
            return dict(moves=[("*", scale((59, GROUND), 1 + 0.05 * t, 1 - 0.08 * t))], dy=0)

        def chute(t):
            if t < 0.75:
                return dict(dy=-14 + 8 * t, moves=battant(0))
            return dict(moves=[("*", scale((59, GROUND), 1.06, 0.92))], add=[poussiere(34, GROUND - 1, 5), poussiere(84, GROUND - 1, 5), anneau((59, GROUND - 2), 24, OR)])

        def armer_cage(t):
            return dict(moves=[("chaîne", move(0, -2 * t))], cols={"fêlure : lueur": LUEUR[1]} if t >= 0.5 else {})

        def cage(t):
            h = {0.0: 40, 0.25: 80, 0.5: 96, 0.75: 96, 1.0: 0}[t]
            chains = [Tm(1, FER[1], [(x, 0), (x, h)], "chaîne tombée") for x in (10, 102)] + [Em(FER[0], x - 1, h - 2, x + 1, h, "maillon") for x in (10, 102)] if h else []
            return dict(add=chains, tilt=(2, -2, 1, 0, 0)[int(t * 4)], center=CROWN)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("glas", armer_glas, glas, "fire"),
                                   ("chute", armer_chute, chute, "fire"), ("cage", armer_cage, cage, "fire")],
                          repos=lambda k: dict(moves=battant((0, 3, 5, 3, 0, -3)[k])),
                          cri=lambda k: dict(tilt=(0, -6, 6, -6, 6, 0)[k], center=CROWN, moves=battant((0, 18, -18, 18, -18, 0)[k])))


emit(ClocheNoyee, __name__)
