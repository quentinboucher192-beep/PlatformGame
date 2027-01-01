"""Outremonde, l'Archipel des lunes (boss) : le Veilleur d'éclipse (128x96, box 48x48), un œil immense pris dans un anneau
de nuit, là où une lune passe devant l'autre. Un disque de nuit ourlé d'un liseré d'opale (la lune de devant), huit flammes
de couronne autour, deux petites lunes-reflets qui lui tournent autour ; au milieu l'œil en amande, ses deux paupières de
nuit et leurs cils, l'iris de glace (le cœur de comète) fendu d'une pupille d'encre. Il bat de l'anneau, balaie la salle
d'un regard de glace et dresse autour de toi une cage de lumière. Kit om_kit_archipel."""
import math

from om_kit_archipel import *  # noqa: F401,F403

C = (60, 48)


def _couronne():
    out = []
    for k in range(8):
        a = math.radians(22.5 + 45 * k)
        pt = lambda r, d: "%d,%d" % (round(C[0] + r * math.cos(a + math.radians(d))), round(C[1] + r * math.sin(a + math.radians(d))))  # noqa: E731
        out.append("P #f0a04a %s %s %s [couronne : %d]" % (pt(21, -11), pt(31 if k % 2 else 29, 0), pt(21, 11), k + 1))
        out.append("P #ffd27a %s %s %s [couronne : coeur %d]" % (pt(21, -5), pt(27 if k % 2 else 25, 0), pt(21, 5), k + 1))
    return "\n".join(out)


DESSIN = _couronne() + """
E #367a88 20,32 31,43 [lune : gauche, ombre]
E #bdb6a0 20,31 30,41 [lune : gauche]
E #f6f3e6 22,32 27,36 [lune : gauche, clair]
E #958e7a 25,37 27,39 [lune : gauche, cratère]
E #367a88 91,54 102,65 [lune : droite, ombre]
E #bdb6a0 91,53 101,63 [lune : droite]
E #f6f3e6 93,54 98,58 [lune : droite, clair]
E #958e7a 96,59 98,61 [lune : droite, cratère]
E #121d28 36,25 83,72 [anneau : ombre]
E #30495a 36,24 83,70 [anneau]
T1 #5e7f8f 44,29 52,25 60,24 68,25 76,29 [anneau : reflet]
T1 #456575 40,36 44,29 [anneau : reflet bas gauche]
T1 #456575 76,29 80,36 [anneau : reflet bas droit]
E #121d28 41,29 78,67 [nuit]
T1 #b8eee6 44,36 49,31 56,29 64,29 [liseré]
T1 #86d8d2 42,44 44,36 [liseré : bas]
P #86d8d2 41,48 48,40 56,37 64,37 72,40 79,48 72,56 64,59 56,59 48,56 [oeil : blanc, ombre]
P #e4fbf6 41,48 48,40 56,37 64,37 72,40 79,48 72,53 64,55 56,55 48,53 [oeil : blanc]
E #1f3140 51,39 69,57 [logement du coeur]
E #7fe8ff 52,40 68,56 [coeur]
E #2b6476 55,52 65,56 [iris : ombre]
E #0c1218 58,41 62,55 [pupille]
E #e8fdff 54,42 55,43 [point blanc]
P #456575 40,48 47,38 56,34 64,34 73,38 80,48 74,42 64,38 56,38 46,42 [paupière : haut]
T1 #5e7f8f 46,39 56,35 64,35 74,39 [paupière : haut, reflet]
P #30495a 40,48 46,55 56,59 64,59 74,55 80,48 73,57 64,61 56,61 47,57 [paupière : bas]
T1 #5e7f8f 47,38 44,33 [cil : 1]
T1 #5e7f8f 53,35 52,30 [cil : 2]
T1 #5e7f8f 60,34 60,29 [cil : 3]
T1 #5e7f8f 67,35 68,30 [cil : 4]
T1 #5e7f8f 73,38 76,33 [cil : 5]
"""

PAUP = ("paupière", "cil")
LUNES = ("lune",)
HAUT = ("paupière : haut", "paupière : haut, reflet", "cil")


def ouvre(o):
    """The lids: o = 1 open at rest, 0 shut to a slit, >1 wide."""
    return [(HAUT, scale((60, 48), 1.0, o)), ("paupière : bas", scale((60, 48), 1.0, 0.5 + 0.5 * o))]


def couronne(k, deg=0.0):
    return [(("couronne",), chain(turn(C, deg), scale(C, k, k)))]


def lunes(deg, k=0.0):
    return [(LUNES, chain(turn(C, deg), toward(C, k)))]


class Veilleur(Lunaire):
    ID = "veilleur_eclipse"
    W, H = 128, 96
    SHIFT = (4, 0)
    BOX = (36, 24, 84, 72)          # pivot [60, 72]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = "*"

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], moves=lunes(8 * k) + couronne(1.0, 4 * k) + ouvre((1, 1, 1, 0.9, 1, 1)[k]))

        # Battement d'anneau : il recule, la couronne se hérisse, puis il fonce et l'anneau claque en avant.
        def armer(t):
            return dict(dx=-3 * t, tilt=-4 * t, moves=couronne(1 + 0.12 * t, 10 * t) + ouvre(1 - 0.3 * t) + lunes(-20 * t, 0.2 * t),
                        cols={tuple("couronne : coeur %d" % i for i in range(1, 9)): COMETE[0]} if t >= 0.5 else {})

        def frapper(t):
            dx = {0.0: 8, 0.25: 10, 0.5: 8, 0.75: 4, 1.0: 1}[t]
            add = [anneau((60 + dx + 26, 48), 6 + 8 * t, COMETE[1], n=24), anneau((60 + dx + 26, 48), 3 + 6 * t, COMETE[0], n=16)] if t <= 0.5 else []
            return dict(dx=dx, tilt=3 if t < 0.75 else 0, add=add, moves=couronne(1.15 - 0.15 * t, 20 - 10 * t) + ouvre(1.2 if t < 0.5 else 1))

        # Regard noir : les paupières se serrent sur une fente, l'iris s'allume, puis le rayon balaie la salle.
        def armer_regard(t):
            add = [jet((72, 48), (72 + 30 * t, 48), NUIT[0], w=1, label="visée")] if t >= 0.5 else []
            return dict(dx=-1 * t, moves=ouvre(1 - 0.55 * t) + couronne(1 - 0.08 * t) + lunes(0, 0.15 * t), add=add)

        def regard(t):
            sweep = {0.0: 0, 0.25: 6, 0.5: 12, 0.75: 18, 1.0: 0}[t]
            end = (116, 48 + sweep)
            add = [jet((70, 48), end, GLACE[0], w=5, label="rayon"), jet((70, 48), end, GLACE[1], w=2, label="rayon : coeur"),
                   Em(GLACE[1], 66, 44, 74, 52, "rayon : source")] if t < 1 else []
            return dict(moves=ouvre(1.25 if t < 1 else 1) + couronne(1.05), add=add, coeur=2 if t < 0.75 else 1)

        # Cage de lumière : les petites lunes s'écartent, la couronne tourne ; puis des barreaux tombent autour de toi.
        def armer_cage(t):
            return dict(dy=-2 * t, moves=lunes(25 * t, 0.1 * t) + couronne(1 + 0.1 * t, -25 * t) + ouvre(1 + 0.15 * t),
                        cols={"lune : gauche": OPALE[1], "lune : droite": OPALE[1]} if t >= 0.75 else {})

        def cage(t):
            if t >= 1:
                return dict(moves=lunes(25, 0.05) + couronne(1.0, -30))
            h = 8 + 28 * min(1.0, t * 2)
            bars = [jet((x, 50 - h / 2), (x, 50 + h / 2), OPALE[1], w=1, label="barreau") for x in (88, 94, 100, 106, 112)]
            top = [jet((88, 50 - h / 2), (112, 50 - h / 2), OPALE[0], w=2, label="barreau : haut"),
                   jet((88, 50 + h / 2), (112, 50 + h / 2), OPALE[0], w=2, label="barreau : bas")]
            return dict(moves=lunes(25 + 15 * t, 0.1) + couronne(1.1, -30 - 20 * t) + ouvre(1.15),
                        cols={"lune : gauche": OPALE[0], "lune : droite": OPALE[0]}, add=bars + top)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("regard", armer_regard, regard, "fire"), ("cage", armer_cage, cage, "fire")],
                          repos=lambda k: dict(moves=lunes(6 * k) + couronne(1.0, 3 * k) + ouvre(0.85 if k == 4 else 1)),
                          cri=lambda k: dict(moves=couronne(1.15 if 1 <= k <= 4 else 1.0, 8 * k) + ouvre(1.3 if 1 <= k <= 4 else 1)))


emit(Veilleur, __name__)
