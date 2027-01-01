"""Outremonde, les Galeries de poussière (seconde vague) : le Cuirassin (48x32, box 22x16), un coléoptère de suie : de hauts
élytres bombés, noirs de suie, striés, au lustre froid, un corselet épais, et devant, la plaque de sa tête, large et dressée comme
un bouclier, bordée de cendre claire et rayée de coups ; un petit œil de lueur froide sous son rebord, des mandibules courtes, six
pattes trapues aux tibias épineux ; le cœur de lueur sous l'élytre. De face, sa plaque arrête les coups
(« frontShield ») ; il fonce et écrase (attaques CLASSIC « charge » et « melee ») : l'annonce baisse la plaque et lui fait gratter
le sol, la poussière volant derrière ; le coup le jette en avant, plaque devant. Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
T1 #2c2834 27,25 30,27 31,29 [patte B : loin]
T1 #2c2834 21,26 21,28 19,29 [patte A : loin]
T1 #2c2834 15,25 12,27 9,29 [patte B : loin, arrière]
E #433e4c 9,12 28,27 [élytre]
E #625c6a 10,12 26,21 [élytre : dos]
P #2c2834 9,22 12,26 20,27 27,25 28,21 25,24 18,25 12,24 [élytre : ombre]
T1 #2c2834 11,23 14,18 20,15 26,15 [élytre : strie]
T1 #2c2834 13,25 17,21 23,19 27,19 [élytre : strie]
T1 #8a8490 12,17 15,14 20,13 [élytre : reflet]
T1 #8a8490 16,20 19,18 [élytre : reflet]
T1 #ddd6ca 15,14 16,14 [élytre : lustre]
T1 #2c2834 10,25 27,26 [élytre : bord]
E #34345a 14,20 17,23 [logement du coeur]
E #c8d0ff 15,21 16,22 [coeur]
E #eef0ff 15,21 15,21 [point blanc]
E #433e4c 25,14 32,26 [corselet]
E #625c6a 26,14 31,20 [corselet : dos]
T1 #8a8490 27,15 29,14 [corselet : reflet]
T1 #2c2834 25,17 25,23 [corselet : joint]
P #2c2834 25,22 27,26 31,26 32,23 29,25 [corselet : ombre]
E #c8d0ff 31,20 32,21 [oeil]
E #eef0ff 31,20 31,20 [oeil : lueur]
P #625c6a 32,11 35,9 38,11 39,17 38,25 35,28 32,27 32,18 [plaque]
P #433e4c 32,22 35,24 38,22 38,25 35,28 32,27 [plaque : ombre]
T1 #c4b49a 34,9 36,9 38,11 39,17 38,23 [plaque : rebord]
T1 #e6dccb 37,10 37,10 [plaque : lustre]
T1 #8a8490 34,12 34,20 [plaque : reflet]
T1 #8a8490 35,11 36,11 [plaque : reflet]
T1 #2c2834 35,15 37,17 [plaque : rayure]
T1 #2c2834 35,20 37,21 [plaque : rayure]
T1 #9c8c78 36,13 36,13 [plaque : bosse]
T1 #9c8c78 36,24 36,24 [plaque : bosse]
T1 #2c2834 36,28 39,29 [mandibule]
T1 #433e4c 29,25 32,27 34,29 [patte A : près]
T1 #9c8c78 32,27 33,27 [patte A : près, épine]
T1 #2c2834 34,29 35,29 [patte A : près, tarse]
T1 #433e4c 23,26 24,28 22,29 [patte B : près]
T1 #9c8c78 24,28 24,28 [patte B : près, épine]
T1 #433e4c 17,26 14,28 11,29 [patte A : près, arrière]
T1 #9c8c78 14,28 13,28 [patte A : près, épine arrière]
T1 #2c2834 10,29 11,29 [patte A : près, tarse arrière]
"""

TETE = (32, 22)                                    # la charnière du corselet : la plaque s'y baisse
PLAQUE = ("plaque", "oeil", "mandibule")
CORPS = ("élytre", "logement du coeur", "coeur", "point blanc", "corselet") + PLAQUE


def pieds(groupe, dx, dy):
    return [("patte " + groupe, where(lambda x, y: y > 26, move(dx, dy)))]


class Cuirassin(Galerienne):
    ID = "cuirassin"
    W, H = 48, 32
    BOX = (11, 14, 33, 30)                         # x 11..33, y 14..30 : pivot [22, 30]
    SOL = 30
    MARKS = lis(DESSIN)
    CORPS = CORPS

    def rangees(self):
        def marche(k):
            a, b = ("A", "B") if k < 3 else ("B", "A")
            lift, stride = (-1, -1, 0)[k % 3], (1, 2, 0)[k % 3]
            return dict(moves=pieds(a, stride, lift) + pieds(b, -1 if k % 3 == 1 else 0, 0) + [(CORPS, move(0, -1 if k % 3 == 1 else 0))],
                        tilt=(0, -1, 0, 0, 1, 0)[k])

        def armer(t):
            gratte = pieds("A", -round(2 * t) if t in (0.25, 0.75) else 0, 0)
            specks = poussiere(DUST[2], [(6, 28 - round(3 * t)), (3, 27 - round(4 * t))]) + poussiere(DUST[3], [(8, 29)]) if t >= 0.5 else []
            return dict(tilt=4 * t, dx=-round(t), moves=[(PLAQUE, turn(TETE, 12 * t))] + gratte, add=specks)

        def frapper(t):
            dx = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 1, 1.0: 0}[t]
            tilt = {0.0: 3, 0.25: 3, 0.5: 2, 0.75: 1, 1.0: 0}[t]
            trail = (poussiere(DUST[2], [(5, 29), (2, 28), (8, 29)]) + poussiere(DUST[3], [(4, 26), (1, 25)])) if t <= 0.5 else []
            return dict(tilt=tilt, dx=dx, moves=[(PLAQUE, turn(TETE, 8 if t <= 0.5 else 4 * (1 - t)))] + pieds("A", 2, 0) + pieds("B", -2, 0), add=trail)

        return self.petite(marche, armer, frapper, repos=lambda k: dict(moves=[(PLAQUE, turn(TETE, (0, 0, -3, -3, 0, 0)[k]))]))


emit(Cuirassin, __name__)
