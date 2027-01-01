"""Outremonde, l'Archipel des lunes (seconde vague, boss) : la Mère des marées (124x108, box 52x56), une méduse grande comme
une lune. Une ombrelle d'opale bombée, claire au sommet et frangée de festons plus sombres, où quatre croissants de pierre
de lune dessinent les phases d'une lune autour du cœur de comète ; des yeux d'ambre sur le bord ; dessous, trois bras
frangés d'opale profonde et une chevelure de filaments qui touchent le sol, trois perles au bout. Elle fouette de ses
filaments, se gonfle et remplit la salle d'une marée d'opale, lance ses perles en orbite, et retombe en onde.
Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

CX, CY, RX, RY = 62, 76, 29, 28          # the bell: the upper half of this ellipse
GROUND = 104


def _arc(rx, ry, cx=CX, cy=CY, a0=0, a1=180, n=16):
    pts = [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy - ry * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]
    return " ".join("%d,%d" % (round(x), round(y)) for x, y in pts)


def _filaments():
    lines = []
    for i, (x, sway, col) in enumerate(((38, -3, "#57aeb4"), (44, 2, "#86d8d2"), (52, -2, "#57aeb4"), (72, 2, "#57aeb4"), (80, -2, "#86d8d2"), (86, 3, "#57aeb4"))):
        pts = [(x, CY), (x + sway, CY + 8), (x - sway, CY + 16), (x + sway, CY + 24), (x, GROUND - 2)]
        lines.append("T1 %s %s [filament : %d]" % (col, " ".join("%d,%d" % p for p in pts), i + 1))
    return "\n".join(lines)


def _frange():
    out = []
    for i in range(8):
        x = CX - RX + 2 + i * (2 * RX - 4) / 7.0
        out.append("E #57aeb4 %d,%d %d,%d [ombrelle : feston]" % (round(x) - 3, CY - 2, round(x) + 3, CY + 3))
    return "\n".join(out)


DESSIN = """
%(filaments)s
P #367a88 54,76 50,84 54,90 49,96 53,103 57,96 55,90 59,84 60,76 [bras : gauche]
P #367a88 70,76 74,84 70,90 75,96 71,103 67,96 69,90 65,84 64,76 [bras : droit]
P #57aeb4 58,76 56,86 60,92 57,100 62,104 66,100 63,92 67,86 66,76 [bras : milieu]
T1 #86d8d2 61,78 60,88 62,96 [bras : reflet]
E #e4fbf6 36,99 40,103 [perle]
E #e4fbf6 84,99 88,103 [perle]
E #b8eee6 60,101 64,105 [perle]
%(frange)s
P #86d8d2 %(dome)s [ombrelle]
P #b8eee6 %(clair)s [ombrelle : clair]
P #e4fbf6 %(reflet)s [ombrelle : reflet]
T1 #57aeb4 36,74 88,74 [ombrelle : bord]
P #f6f3e6 44,64 48,58 50,64 47,69 [phase : 1]
P #f6f3e6 75,58 80,64 76,69 74,64 [phase : 2]
E #ddd8c4 52,56 57,61 [phase : 3]
E #86d8d2 53,56 57,60 [phase : 3, ombre]
E #ddd8c4 67,56 72,61 [phase : 4]
E #86d8d2 67,56 71,60 [phase : 4, ombre]
E #57aeb4 53,61 71,73 [logement : halo]
E #1f3140 57,63 67,72 [logement du coeur]
E #7fe8ff 58,64 66,71 [coeur]
E #e8fdff 60,65 61,66 [point blanc]
E #ffd27a 40,70 42,72 [oeil]
E #ffd27a 82,70 84,72 [oeil]
E #0c1218 41,71 41,71 [oeil : pupille]
E #0c1218 83,71 83,71 [oeil : pupille]
""" % dict(filaments=_filaments(), frange=_frange(), dome=_arc(RX, RY), clair=_arc(RX - 5, RY - 5, CX - 2, CY - 2, 15, 175, 14),
           reflet=_arc(RX - 15, RY - 17, CX - 8, CY - 14, 40, 160, 8))

BASE = (CX, CY)
CLOCHE = ("ombrelle", "phase", "logement", "logement du coeur", "coeur", "point blanc", "oeil")
DESSOUS = ("filament", "bras", "perle")
ALLUME = {"ombrelle": OPALE[1], "ombrelle : clair": OPALE[0], "phase": COMETE[0], "oeil": COMETE[0]}


def cloche(sx, sy, dy=0):
    """The bell swollen (sx, sy > 1) or squeezed round the middle of its rim, lifted by dy."""
    return [(CLOCHE, chain(scale(BASE, sx, sy), move(0, dy)))]


def ondule(dx, lift=0):
    """What hangs below swayed by dx at its tips (nothing at the rim), drawn up by `lift` at its tips."""
    return [(DESSOUS, along((CX, CY), (CX, GROUND), dx, -lift, 1.5))]


def maree(h, x0=4, x1=120, phase=0.0):
    """The opal tide risen `h` pixels over the floor, its crest rolling."""
    top = [(x, GROUND - h - 1.5 * math.sin((x + phase) / 6.0)) for x in range(x0, x1 + 1, 6)]
    return [Pm(OPALE[3], [(x0, GROUND + 2)] + top + [(x1, GROUND + 2)], "marée"), Tm(1, OPALE[1], top, "marée : crête")]


def perles(ang, r):
    out = []
    for i in range(3):
        a = math.radians(ang + 120 * i)
        x, y = CX + r * math.cos(a), 62 + r * 0.55 * math.sin(a)
        out += [Em(OPALE[2], x - 3, y - 3, x + 3, y + 3, "perle lancée"), Em(OPALE[0], x - 2, y - 2, x, y, "perle lancée : reflet"),
                Tm(1, OPALE[3], [(x - 6 * math.cos(a + 1.4), y - 3 * math.sin(a + 1.4)), (x, y)], "perle lancée : sillage")]
    return out


class MereMarees(Lunaire):
    ID = "mere_marees"
    W, H = 124, 108
    BOX = (36, 48, 88, 104)         # x 36..88, y 48..104 : pivot [62, 104]
    MARKS = lis(DESSIN)
    CORPS = CLOCHE

    def rangees(self):
        def marche(k):
            p = (0, 1, 2, 1, 0, -1)[k]
            return dict(dx=(0, 0, 1, 1, 1, 0)[k], moves=cloche(1 - 0.02 * p, 1 + 0.04 * p, -p) + ondule((-3, -1, 2, 3, 1, -2)[k], p))

        def armer(t):                                   # the filaments drawn back and up, the bell lifted
            return dict(dx=-round(2 * t), moves=cloche(1, 1 + 0.06 * t, -2 * t) + ondule(-10 * t, 8 * t), cols=ALLUME if t >= 0.75 else {})

        def frapper(t):                                 # lashed forwards, stinging
            dx = {0.0: 18, 0.25: 22, 0.5: 16, 0.75: 6, 1.0: 0}[t]
            add = etincelles(OPALE[0], (100, 88), 4 + 3 * t, 7) + etincelles(GLACE[0], (96, 96), 3 + 2 * t, 5, 0.5) if t <= 0.5 else []
            return dict(dx=2 if t <= 0.5 else 0, moves=cloche(1.02, 0.96) + ondule(dx, 10 if t <= 0.5 else 4), add=add, cols=ALLUME if t == 0 else {})

        def armer_maree(t):                             # swollen with the tide, the opal already rising about her
            return dict(moves=cloche(1 + 0.1 * t, 1 + 0.12 * t, -3 * t) + ondule(0, 4 * t), cols=ALLUME if t >= 0.5 else {},
                        add=maree(round(2 + 5 * t), 20, 104, 10 * t) + (perles(40 * t, 26 - 6 * t) if t >= 0.5 else []))

        def marea(t):                                   # she falls back, the room fills, the pearls thrown into orbit
            h = {0.0: 10, 0.25: 16, 0.5: 20, 0.75: 16, 1.0: 6}[t]
            return dict(moves=cloche(0.94 if t <= 0.5 else 1, 0.9 if t <= 0.5 else 1, 2 if t <= 0.5 else 0) + ondule(2, 0),
                        add=maree(h, 4, 120, 12 * t) + (perles(90 + 90 * t, 30 + 10 * t) if t < 1 else []), cols=ALLUME if t <= 0.25 else {})

        def armer_onde(t):                              # squeezed down on her filaments, gathering the wave
            return dict(moves=cloche(1 + 0.08 * t, 1 - 0.14 * t, 4 * t) + ondule(0, -2 * t), cols=ALLUME if t >= 0.5 else {},
                        add=[Tm(1, OPALE[2], [(CX - 44 + 14 * t, GROUND - 1), (CX - 38 + 14 * t, GROUND - 4), (CX - 32 + 14 * t, GROUND - 1)], "onde"),
                             Tm(1, OPALE[2], [(CX + 32 - 14 * t, GROUND - 1), (CX + 38 - 14 * t, GROUND - 4), (CX + 44 - 14 * t, GROUND - 1)], "onde")] if t >= 0.5 else [])

        def onde(t):                                    # up in one stroke, the rings of the tide thrown out, lunging
            add = []
            if t < 1:
                add = [anneau((CX, 72), 32 + 12 * t, OPALE[1], 32, "onde")]
                add += [Tm(1, OPALE[1], [(CX - 30 - 20 * t, GROUND - 1), (CX - 20 - 14 * t, GROUND - 3), (CX - 10, GROUND - 1)], "vague"),
                        Tm(1, OPALE[1], [(CX + 10, GROUND - 1), (CX + 20 + 14 * t, GROUND - 3), (CX + 30 + 20 * t, GROUND - 1)], "vague")]
            return dict(dx=3 if t <= 0.5 else 1, moves=cloche(0.94, 1.1, -4 if t <= 0.5 else -1) + ondule(-4, 6 if t <= 0.5 else 2), add=add,
                        cols=ALLUME if t <= 0.25 else {})

        return self.rangs(marche, [("", armer, frapper, "hit"), ("maree", armer_maree, marea, "fire"), ("onde", armer_onde, onde, "fire")],
                          repos=lambda k: dict(moves=ondule((0, 1, 2, 1, 0, -1)[k])),
                          cri=lambda k: dict(moves=cloche(1.08, 1.08) if 1 <= k <= 4 else [], cols=ALLUME if 1 <= k <= 4 else {}))


emit(MereMarees, __name__)
