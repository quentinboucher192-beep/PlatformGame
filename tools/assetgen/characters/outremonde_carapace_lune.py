"""Outremonde, l'Archipel des lunes (seconde vague, boss) : la Carapace-Lune (128x84, box 56x40), une tortue si vieille que
sa carapace est devenue une petite lune. Un grand dôme de régolithe, éclairé d'en haut et sombre sur son bord, piqué de
cratères, et deux graviers qui lui tournent autour ; dessous, quatre pattes massives griffues, une courte queue, un long cou
ridé et une vieille tête au bec de pierre. Le cœur de comète luit au sommet du dôme comme un cratère frais. Elle mord,
rentre tout dans sa lune et roule, tire le vide vers elle et crache une poussière qui empoisonne. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

CX, CY, RX, RY = 60, 64, 26, 31          # the dome: the upper half of this ellipse


def _dome(rx, ry, cx=CX, cy=CY, a0=0, a1=180, n=16):
    pts = [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy - ry * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]
    return " ".join("%d,%d" % (round(x), round(y)) for x, y in pts)


DESSIN = """
P #6a6456 70,62 80,62 80,75 70,75 [patte : avant loin]
P #6a6456 42,62 51,62 51,75 42,75 [patte : arrière loin]
P #958e7a 36,64 27,70 30,71 38,69 [queue]
P #958e7a 80,62 88,54 94,52 98,56 96,63 86,68 [cou]
T1 #6a6456 86,58 88,64 [cou : ride]
T1 #6a6456 90,56 92,62 [cou : ride]
T1 #bdb6a0 86,55 92,53 [cou : reflet]
P #bdb6a0 92,48 100,46 106,49 109,54 106,58 98,60 92,57 [tête]
T1 #ddd8c4 95,47 102,47 [tête : reflet]
P #3f3a33 104,54 111,55 108,58 103,58 [tête : bec bas]
P #6a6456 103,50 108,51 112,55 104,55 [tête : bec]
T1 #958e7a 105,51 109,53 [tête : bec reflet]
E #0c1218 98,49 100,51 [tête : oeil]
E #e8fdff 99,49 99,49 [tête : lueur]
T1 #958e7a 96,48 101,48 [tête : paupière]
P #958e7a 36,62 48,62 48,76 36,76 [patte : arrière]
T1 #bdb6a0 37,66 47,66 [patte : arrière reflet]
T2 #3f3a33 37,76 47,76 [patte : arrière griffes]
P #958e7a 66,62 78,62 78,76 66,76 [patte : avant]
T1 #bdb6a0 67,66 77,66 [patte : avant reflet]
T2 #3f3a33 67,76 77,76 [patte : avant griffes]
P #6a6456 %(bord)s [carapace : bord]
P #958e7a %(dome)s [carapace]
P #bdb6a0 %(clair)s [carapace : clair]
P #ddd8c4 %(lumiere)s [carapace : lumière]
T1 #f6f3e6 50,37 60,34 [carapace : reflet]
E #958e7a 39,46 47,53 [carapace : cratère]
E #6a6456 39,46 47,50 [carapace : cratère ombre]
E #958e7a 66,40 74,45 [carapace : cratère]
E #6a6456 66,40 74,42 [carapace : cratère ombre]
E #6a6456 70,52 80,59 [carapace : cratère]
E #3f3a33 70,52 80,55 [carapace : cratère ombre]
E #bdb6a0 47,57 52,60 [carapace : cratère petit]
E #6a6456 47,57 52,58 [carapace : cratère ombre]
T1 #ddd8c4 41,52 46,52 [carapace : cratère bord]
T1 #ddd8c4 68,45 73,45 [carapace : cratère bord]
T1 #3f3a33 34,64 86,64 [carapace : joint]
E #1f3140 55,43 65,53 [logement du coeur]
E #7fe8ff 56,44 64,52 [coeur]
E #e8fdff 58,45 59,46 [point blanc]
E #bdb6a0 27,39 32,44 [gravier : un]
E #958e7a 29,41 32,44 [gravier : un ombre]
E #958e7a 89,33 93,37 [gravier : deux]
E #6a6456 91,35 93,37 [gravier : deux ombre]
""" % dict(bord="33,60 87,60 86,68 34,68",
           dome=_dome(RX, RY),
           clair=_dome(RX - 5, RY - 4, CX - 3, CY - 2, 20, 180, 12),
           lumiere=_dome(RX - 14, RY - 16, CX - 7, CY - 12, 40, 160, 8))

MID = (CX, 50)
GROUND = 76
COQUE = ("carapace", "logement du coeur", "coeur", "point blanc")
GRAVIER = ("gravier",)
ALLUME = {"carapace : cratère ombre": OPALE[3], "carapace : cratère petit": OPALE[2], "carapace : cratère": OPALE[4]}


def tete(dx, dy=0):
    """The head moved by (dx, dy), the neck stretched after it from its root in the shell."""
    return [("tête", move(dx, dy)), ("cou", along((80, 62), (96, 56), dx, dy))]


def graviers(deg):
    return [(GRAVIER, turn(MID, deg))]


def vide(r, ang, n=8):
    """What the moon pulls in: specks of dust on a shrinking spiral, each with its streak towards her."""
    out = []
    for i in range(n):
        a = math.radians(ang + 360.0 * i / n)
        x, y = MID[0] + r * math.cos(a) * 1.3, MID[1] + r * math.sin(a) * 0.8
        k = 5 / max(1.0, math.hypot(x - MID[0], y - MID[1]))
        out += [Tm(1, OPALE[3], [(x, y), (x + (x - MID[0]) * k, y + (y - MID[1]) * k)], "vide : traînée"), Em(REGOLITHE[1] if i % 2 else OPALE[1], x - 1, y - 1, x, y, "vide")]
    return out


class CarapaceLune(Lunaire):
    ID = "carapace_lune"
    W, H = 128, 84
    BOX = (32, 36, 88, 76)          # x 32..88, y 36..76 : pivot [60, 76]
    MARKS = lis(DESSIN)
    CORPS = ("carapace", "tête", "cou", "logement du coeur", "coeur", "point blanc", "gravier")

    def rangees(self):
        def marche(k):
            a, b = (0, -2, -3, 0, 0, 0)[k], (0, 0, 0, 0, -2, -3)[k]
            return dict(dy=(0, 0, -1, 0, 0, -1)[k], moves=[(("patte : avant", "patte : arrière loin"), move(1 if a else 0, a)),
                                                            (("patte : arrière", "patte : avant loin"), move(1 if b else 0, b)),
                                                            *tete(0, (0, 1, 1, 0, 1, 1)[k])] + graviers(12 * k),
                        add=[nuage(72, GROUND, 2)] if k == 3 else [nuage(42, GROUND, 2)] if k == 0 else [])

        def armer(t):                                   # the head drawn back, the beak parted
            return dict(dx=-round(t), moves=tete(-6 * t, 2 * t) + [("tête : bec bas", turn((104, 55), 20 * t))] + graviers(30 * t))

        def frapper(t):                                 # the neck shot out, the beak snapping shut
            reach = {0.0: 9, 0.25: 10, 0.5: 9, 0.75: 5, 1.0: 1}[t]
            add = etincelles(REGOLITHE[0], (114, 55), 3 + 2 * t, 6) + [nuage(112, 61, 2)] if t <= 0.5 else []
            return dict(dx=2 if t <= 0.5 else 0, moves=tete(reach, -1) + [("tête : bec bas", turn((104, 55), 0 if t <= 0.5 else 8))], add=add)

        def armer_roulade(t):                           # all of her drawn into the moon
            inn = min(1.0, t * 1.5)
            return dict(moves=[(("tête", "cou"), chain(move(-16 * inn, 4 * inn), scale((CX + 20, 60), 1 - 0.3 * inn))), ("patte", move(0, -9 * inn)), ("queue", move(6 * inn, -3 * inn))]
                        + graviers(60 * t), hide=("tête", "cou", "queue") if t >= 0.75 else (), add=[nuage(40, GROUND, 3), nuage(80, GROUND, 3)] if t == 1 else [])

        def roulade(t):                                 # a little moon rolling on its side, dust behind it
            if t == 1:
                return dict(moves=[("patte", move(0, -3)), (("tête", "cou"), move(-4, 2))])
            ang = 90 + 90 * int(t * 4)
            ball = [Em(REGOLITHE[3], CX - RX, MID[1] - RX + 2, CX + RX, MID[1] + RX + 2, "ventre"), Em(REGOLITHE[2], CX - RX + 3, MID[1] - RX + 4, CX + RX - 6, MID[1] + 6, "ventre : clair")]
            trail = [nuage(30, GROUND - 1, 4), nuage(22, GROUND - 2, 3), Tm(1, REGOLITHE[1], [(30, 44), (16, 44)], "vitesse"),
                     Tm(1, REGOLITHE[2], [(28, 54), (12, 54)], "vitesse"), Tm(1, REGOLITHE[1], [(30, 64), (18, 64)], "vitesse")]
            return dict(dx=5 if t <= 0.5 else 3, dy=-2, under=ball, hide=("tête", "cou", "queue", "patte", "carapace : bord", "carapace : joint"),
                        moves=[(COQUE, turn((CX, MID[1] + 2), ang))] + graviers(ang), add=trail)

        def armer_gravite(t):                           # the craters light up, the void coils in towards her
            add = [anneau(MID, 46 - 14 * t, OPALE[2], 28, "gravité"), anneau(MID, 38 - 14 * t, OPALE[3], 24, "gravité")] + vide(36 - 10 * t, 80 * t)
            return dict(moves=tete(-3 * t, -3 * t) + [("tête : bec bas", turn((104, 55), 28 * t))] + graviers(90 * t),
                        cols=ALLUME if t >= 0.5 else {}, add=add)

        def gravite(t):                                 # the void pulled in, and the poisoned dust spat out in an arc
            add = []
            if t < 1:
                add += [anneau(MID, 22 - 8 * t, OPALE[1], 20, "gravité")] + vide(18 - 8 * t, 100 + 60 * t, 6)
                for i in range(3):
                    s = t + 0.2 * i
                    x, y = 110 + 8 * s, 52 - 14 * s + 18 * s * s
                    add += [nuage(round(x), round(y), 4 - (i == 2), SOMBRE if i == 1 else REGOLITHE[3]), Em(OPALE[3], round(x), round(y) - 2, round(x) + 1, round(y) - 1, "poison")]
            return dict(moves=tete(2 if t <= 0.5 else 0, -2) + [("tête : bec bas", turn((104, 55), 28 if t <= 0.5 else 10))] + graviers(150 + 60 * t),
                        cols=ALLUME if t <= 0.5 else {}, add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("roulade", armer_roulade, roulade, "fire"), ("gravite", armer_gravite, gravite, "fire")],
                          repos=lambda k: dict(moves=graviers(8 * k) + tete(0, (0, 0, 1, 1, 0, 0)[k])),
                          cri=lambda k: dict(moves=[("tête : bec bas", turn((104, 55), 26 if 1 <= k <= 4 else 0)), ] + tete(2 if 1 <= k <= 4 else 0, -2 if 1 <= k <= 4 else 0)))


emit(CarapaceLune, __name__)
