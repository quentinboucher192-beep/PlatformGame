"""Outremonde, les Galeries de poussière (seconde vague) : la Mygale (52x34, box 24x16), l'araignée du terrier, velue et lourde :
un gros abdomen de cendre sombre hérissé de soies fauves, marqué de chevrons, un céphalothorax plus petit strié depuis sa fossette,
un bouquet d'yeux de lueur froide, deux chélicères noires aux crochets pâles, deux pédipalpes, et huit pattes épaisses, coudées
haut au-dessus du dos, baguées de poudre de phalène aux genoux ; le cœur de lueur dans l'abdomen. Elle crache une boule de soie et
bondit crochets devant (attaques CLASSIC « arc » et « leap ») : l'annonce la cabre, les deux paires de devant levées, crochets
écartés ; le coup la jette en avant, pattes tendues, un fil de soie à la bouche. Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
T1 #2c2834 25,25 29,19 34,25 36,32 [patte B : loin]
T1 #2c2834 21,25 12,18 6,26 4,32 [patte A : loin, arrière]
T2 #433e4c 22,23 17,12 [patte A : près, arrière]
T1 #433e4c 17,12 13,20 11,32 [patte A : près, arrière tibia]
T1 #625c6a 19,15 17,12 15,14 [patte A : près, arrière reflet]
T1 #d8c0a0 17,12 16,13 [patte A : près, bague arrière]
T1 #b08e6e 12,26 12,27 [patte A : près, bague arrière]
T2 #433e4c 20,23 9,13 [patte B : près, arrière]
T1 #433e4c 9,13 4,21 2,32 [patte B : près, arrière tibia]
T1 #625c6a 12,15 9,13 7,15 [patte B : près, arrière reflet]
T1 #d8c0a0 9,13 8,14 [patte B : près, bague arrière]
T1 #b08e6e 3,27 3,28 [patte B : près, bague arrière]
T2 #433e4c 26,23 31,13 [patte A : près]
T1 #433e4c 31,13 36,21 39,32 [patte A : près, tibia]
T1 #625c6a 29,16 31,13 33,15 [patte A : près, reflet]
T1 #d8c0a0 31,13 32,14 [patte A : près, bague]
T1 #b08e6e 37,25 37,26 [patte A : près, bague]
T2 #433e4c 24,23 27,12 [patte B : près]
T1 #433e4c 27,12 31,19 33,32 [patte B : près, tibia]
T1 #625c6a 26,15 27,12 29,14 [patte B : près, reflet]
T1 #d8c0a0 27,12 28,13 [patte B : près, bague]
T1 #b08e6e 32,24 32,25 [patte B : près, bague]
E #86664e 6,16 20,28 [abdomen]
E #b08e6e 7,16 19,23 [abdomen : dos]
P #5c4434 6,23 9,27 14,28 19,27 20,22 17,25 11,25 [abdomen : ombre]
T1 #d8c0a0 9,17 13,16 16,17 [abdomen : reflet]
T1 #e6dccb 10,17 10,17 [abdomen : lustre]
T1 #5c4434 11,19 13,20 15,19 [abdomen : chevron]
T1 #5c4434 10,22 13,23 16,22 [abdomen : chevron]
T1 #86664e 12,25 14,25 [abdomen : chevron]
T1 #d8c0a0 6,19 5,18 [abdomen : soie]
T1 #b08e6e 8,16 7,14 [abdomen : soie]
T1 #b08e6e 12,16 12,14 [abdomen : soie]
T1 #b08e6e 16,16 17,14 [abdomen : soie]
T1 #86664e 5,23 4,24 [abdomen : soie]
T1 #86664e 8,27 7,28 [abdomen : soie]
T1 #4e4540 7,26 6,28 [abdomen : filière]
E #34345a 8,19 11,22 [logement du coeur]
E #c8d0ff 9,20 10,21 [coeur]
E #eef0ff 9,20 9,20 [point blanc]
E #86664e 19,18 29,26 [thorax]
E #b08e6e 20,18 27,22 [thorax : dos]
P #5c4434 19,23 22,26 27,26 29,23 26,25 22,25 [thorax : ombre]
T1 #5c4434 23,19 23,21 [thorax : fossette]
T1 #86664e 21,21 22,20 [thorax : strie]
T1 #86664e 25,21 24,20 [thorax : strie]
T1 #d8c0a0 21,18 24,18 [thorax : reflet]
T1 #1a1820 25,17 27,18 [yeux : tertre]
E #c8d0ff 26,17 26,17 [yeux : oeil]
E #8e96d8 28,18 28,18 [yeux : oeil]
E #eef0ff 25,17 25,17 [yeux : lueur]
E #5c4434 27,21 32,27 [chélicère]
T1 #86664e 29,22 31,22 [chélicère : reflet]
T1 #ddd6ca 31,27 30,29 [crochet]
T1 #433e4c 31,23 35,25 36,29 [pédipalpe]
T1 #d8c0a0 35,25 35,25 [pédipalpe : bague]
"""

AVANT = ("patte A : près", "patte A : près, tibia", "patte A : près, reflet", "patte A : près, bague",
         "patte B : près", "patte B : près, tibia", "patte B : près, reflet", "patte B : près, bague", "patte B : loin")
CORPS = ("abdomen", "logement du coeur", "coeur", "point blanc", "thorax", "yeux", "chélicère", "crochet", "pédipalpe")


def pieds(groupe, dx, dy):
    """Le bout des pattes d'un groupe (A ou B) : levé ou porté, la hanche et le genou presque immobiles."""
    return [("patte " + groupe, where(lambda x, y: y > 25, move(dx, dy)))]


def levees(deg):
    """Les deux paires de devant levées autour de leurs hanches (la menace)."""
    return [(AVANT, turn((25, 24), -deg))]


class Mygale(Galerienne):
    ID = "mygale"
    W, H = 52, 34
    SHIFT = (3, 0)                                 # de la place derrière pour les pattes arrière
    BOX = (11, 17, 35, 33)                         # x 11..35, y 17..33 (le dessin poussé de 3) : pivot [23, 33]
    MARKS = lis(DESSIN)
    CORPS = CORPS

    def rangees(self):
        def marche(k):
            a, b = ("A", "B") if k < 3 else ("B", "A")
            lift, stride = (-1, -2, 0)[k % 3], (1, 2, 0)[k % 3]
            return dict(moves=pieds(a, stride, lift) + pieds(b, -1 if k % 3 == 1 else 0, 0) + [(CORPS, move(0, -1 if k % 3 == 1 else 0))])

        def armer(t):
            crochets = [("crochet", turn((31, 27), -25 * t)), ("pédipalpe", turn((31, 23), -30 * t))]
            return dict(tilt=-7 * t, dx=-round(2 * t), moves=levees(35 * t) + crochets + [(CORPS, move(0, -round(t)))])

        def frapper(t):
            tilt = {0.0: 8, 0.25: 8, 0.5: 5, 0.75: 2, 1.0: 0}[t]
            dx = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 1, 1.0: 0}[t]
            tendues = [(AVANT, turn((25, 24), -12 if t <= 0.5 else -4 if t < 1 else 0))]
            add = [Tm(1, SILK[0], [(33, 28), (38, 26), (42, 27)], "fil", bare=True), Em(SILK[1], 41, 25, 43, 27, "fil : boule")] if t == 0.0 else []
            if t <= 0.5:
                add = add + poussiere(DUST[3], [(2, 32), (6, 32)]) + poussiere(DUST[2], [(4, 31)])
            return dict(tilt=tilt // 2, dx=dx, moves=tendues + [("crochet", turn((31, 27), 15 if t <= 0.5 else 0))], add=add)

        return self.petite(marche, armer, frapper, repos=lambda k: dict(moves=[("pédipalpe", turn((31, 23), (0, -6, -10, -6, 0, 0)[k]))]))


emit(Mygale, __name__)
