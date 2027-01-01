"""Outremonde, l'Archipel des lunes (boss) : l'Avaleur d'astres (128x88, box 56x44), un ver des cratères. Son long corps
annelé de régolithe sort en S d'un cratère (le trou sombre, la lèvre de pierre et ses cailloux), une rangée d'épines d'opale
sur le dos ; la tête ronde tournée vers toi n'est qu'une gueule bordée de huit dents de régolithe, la gorge de nuit au fond,
trois petits yeux d'encre au-dessus ; le cœur de glace luit entre deux anneaux. Il mord, avale le vide et tout ce qui y
flotte, et recrache une nuée de poussière de lune et des astres en éventail. Kit om_kit_archipel."""
import math

from om_kit_archipel import *  # noqa: F401,F403

SEGS = [(50, 76, 9), (48, 67, 9), (52, 58, 9), (60, 50, 8)]
BOUCHE = (82, 50)


def _corps():
    out = []
    for i, (x, y, r) in enumerate(SEGS):
        n = "seg%d" % (i + 1)
        out.append("E #6a6456 %d,%d %d,%d [%s : ombre]" % (x - r, y - r + 1, x + r, y + r, n))
        out.append("E #bdb6a0 %d,%d %d,%d [%s]" % (x - r, y - r, x + r, y + r - 2, n))
        out.append("E #ddd8c4 %d,%d %d,%d [%s : clair]" % (x - r + 3, y - r + 1, x + r - 4, y - 2, n))
        out.append("T1 #958e7a %d,%d %d,%d [%s : pli]" % (x - r + 2, y + r - 3, x + r - 2, y + r - 3, n))
        out.append("P #57aeb4 %d,%d %d,%d %d,%d [%s : épine]" % (x - r + 1, y - 3, x - r - 5, y - 6, x - r + 2, y - 7, n))
    return "\n".join(out)


def _dents():
    out = []
    for k in range(8):
        a = math.radians(45 * k + 22.5)
        p = lambda r, d: "%d,%d" % (round(BOUCHE[0] + r * 0.85 * math.cos(a + math.radians(d))), round(BOUCHE[1] + r * math.sin(a + math.radians(d))))  # noqa: E731
        out.append("P #f6f3e6 %s %s %s [dent : %d]" % (p(9, -14), p(4.5, 0), p(9, 14), k + 1))
    return "\n".join(out)


DESSIN = """
E #3f3a33 34,77 92,87 [cratère : trou]
E #121d28 40,79 86,86 [cratère : fond]
""" + _corps() + """
E #1f3140 50,54 56,60 [logement du coeur]
E #7fe8ff 51,55 55,59 [coeur]
E #e8fdff 52,56 52,56 [point blanc]
E #6a6456 64,36 93,65 [tête : ombre]
E #bdb6a0 64,35 92,62 [tête]
E #ddd8c4 67,36 82,44 [tête : clair]
P #57aeb4 66,42 60,37 67,37 [tête : épine]
P #57aeb4 70,37 66,30 73,34 [tête : épine haute]
E #958e7a 72,40 92,60 [gueule : lèvre]
E #0c1218 74,41 90,59 [gueule]
E #1f3140 79,46 86,55 [gueule : gorge]
""" + _dents() + """
E #0c1218 69,40 71,42 [oeil : 1]
E #0c1218 73,37 75,39 [oeil : 2]
E #0c1218 67,45 68,46 [oeil : 3]
E #7fe8ff 69,40 69,40 [oeil : lueur 1]
E #7fe8ff 73,37 73,37 [oeil : lueur 2]
P #958e7a 28,87 33,80 44,78 38,84 60,83 84,84 88,78 98,81 100,87 [cratère : lèvre]
T1 #ddd8c4 33,80 44,78 [cratère : reflet gauche]
T1 #ddd8c4 88,78 98,81 [cratère : reflet droit]
E #bdb6a0 24,83 30,87 [caillou : 1]
E #bdb6a0 98,83 103,87 [caillou : 2]
E #ddd8c4 25,83 27,84 [caillou : reflet]
"""

BASE = (50, 86)
TETE = ("tête", "gueule", "dent", "oeil")
MAW = ("gueule", "dent")
ORDRE = ["seg1", "seg2", ("seg3", "logement du coeur", "coeur", "point blanc"), "seg4", TETE]


def penche(deg, dx=0.0, dy=0.0):
    """The body leans round its root in the crater (the head most), and reaches by (dx, dy) at the head."""
    out = []
    for i, sel in enumerate(ORDRE):
        k = (i + 1) / len(ORDRE)
        out.append((sel, chain(turn(BASE, deg * k), move(dx * k, dy * k))))
    return out


def gueule(o):
    """The maw: 1 at rest, >1 wide open, <1 shut."""
    return [(MAW, scale(BOUCHE, 0.7 + 0.3 * o, o))]


def astres(t, n=5):
    out = []
    for i in range(n):
        a = math.radians(-40 + 20 * i)
        r = 14 + 22 * t
        x, y = BOUCHE[0] + 8 + r * math.cos(a), BOUCHE[1] + r * math.sin(a)
        out += [Em(COMETE[1], x - 2, y - 2, x + 2, y + 2, "astre"), Em(COMETE[0], x - 1, y - 1, x, y, "astre : clair")]
    return out


class Avaleur(Lunaire):
    ID = "avaleur_astres"
    W, H = 128, 88
    BOX = (36, 40, 92, 84)          # pivot [64, 84]
    SOL = 84
    MARKS = lis(DESSIN)
    CORPS = ("seg2", "seg3", "seg4", "tête", "gueule", "dent", "oeil", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def marche(k):
            return dict(moves=penche((-3, -1, 2, 3, 1, -2)[k], 0, (0, -1, -2, -1, 0, 0)[k]) + gueule((1, 0.9, 0.8, 0.9, 1, 1)[k]),
                        add=[nuage(34 if k < 3 else 94, 85, 3, REGOLITHE[2])] if k in (1, 4) else [])

        # Morsure ronde : il se rejette en arrière, gueule grande ouverte, puis fond en avant et claque.
        def armer(t):
            return dict(moves=penche(-10 * t, -4 * t, -2 * t) + gueule(1 + 0.4 * t), cols={"gueule : gorge": NUIT[2]} if t >= 0.5 else {})

        def frapper(t):
            reach = {0.0: 10, 0.25: 12, 0.5: 11, 0.75: 6, 1.0: 2}[t]
            o = {0.0: 1.4, 0.25: 0.6, 0.5: 0.55, 0.75: 0.8, 1.0: 1.0}[t]
            add = etincelles(REGOLITHE[0], (100 + reach // 2, 50), 6, 6) if t in (0.25, 0.5) else []
            return dict(moves=penche(8 if t < 0.75 else 2, reach, 4 if t < 0.75 else 0) + gueule(o), add=add)

        # Avaler le vide / surgir : la gueule s'ouvre en grand, l'air, la poussière et les éclats sont tirés dedans.
        def armer_avaler(t):
            return dict(dy=-2 * t, moves=penche(4 * t, 3 * t, -6 * t) + gueule(1 + 0.5 * t),
                        add=[anneau((BOUCHE[0] + 4, BOUCHE[1] - 6 * t), 16 - 6 * t, OPALE[2], n=20)] if t >= 0.5 else [])

        def avaler(t):
            if t >= 1:
                return dict(moves=gueule(0.9))
            o = 1.5 if t < 0.75 else 0.6
            r = 20 - 12 * t
            c = (BOUCHE[0] + 6, BOUCHE[1] - 6)
            bits = [nuage(round(c[0] + r * math.cos(a + t * 2)), round(c[1] + r * 0.8 * math.sin(a + t * 2)), 2, OPALE[1]) for a in (0.0, 1.6, 3.2, 4.7)]
            bits += [Em(REGOLITHE[1], c[0] + 24 - 18 * t, c[1] - 12 + 8 * t, c[0] + 27 - 18 * t, c[1] - 9 + 8 * t, "éclat avalé"),
                     Em(OPALE[0], c[0] + 26 - 20 * t, c[1] + 10 - 6 * t, c[0] + 28 - 20 * t, c[1] + 12 - 6 * t, "éclat avalé")]
            return dict(dy=-2, moves=penche(4, 3, -6) + gueule(o), add=bits + [anneau(c, r * 0.8 + 4, OPALE[2], n=20)])

        # Nuée de poussière / crachat d'astres : il rentre la tête et se gonfle, puis recrache la poussière et les astres.
        def armer_nuee(t):
            return dict(moves=penche(-6 * t, -3 * t, 2 * t) + gueule(0.6) + [(TETE, scale((78, 50), 1 + 0.12 * t, 1 + 0.12 * t))],
                        cols={"gueule : gorge": OPALE[3]} if t >= 0.5 else {})

        def nuee(t):
            if t >= 1:
                return dict(moves=gueule(1.0))
            g = 3 + 4 * t
            puffs = [Em(OPALE[3], 94 + 10 * t + 6 * i - g, 48 - 5 * i + 4 * t * i - g, 94 + 10 * t + 6 * i + g, 48 - 5 * i + 4 * t * i + g, "nuée") for i in range(3)]
            puffs += [Em(OPALE[2], 93 + 10 * t + 6 * i - g / 2, 47 - 5 * i + 4 * t * i - g / 2, 94 + 10 * t + 6 * i + g / 3, 48 - 5 * i + 4 * t * i, "nuée : clair") for i in range(3)]
            return dict(moves=penche(6, 4, 0) + gueule(1.5 if t < 0.5 else 1.2), add=puffs + astres(t))

        return self.rangs(marche, [("", armer, frapper, "hit"), ("avaler", armer_avaler, avaler, "fire"), ("nuee", armer_nuee, nuee, "fire")],
                          repos=lambda k: dict(moves=gueule((1, 1, 1.1, 1.1, 1, 1)[k]) + penche((0, 0, 1, 1, 0, 0)[k])),
                          cri=lambda k: dict(moves=penche(4 if 1 <= k <= 4 else 0, 0, -4 if 1 <= k <= 4 else 0) + gueule(1.6 if 1 <= k <= 4 else 1)))


emit(Avaleur, __name__)
