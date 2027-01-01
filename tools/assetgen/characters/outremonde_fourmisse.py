"""Outremonde, les Galeries de poussière (seconde vague) : la Fourmisse (46x30, box 20x12), une fourmi soldat de cendre : un gastre
gris-violet annelé couché en arrière, un pétiole, un corselet étroit, et une tête plus grosse que tout le reste, carrée, aux deux
grandes mandibules en crochets de poussière ; deux antennes coudées, six pattes fines ; le cœur de lueur froide dans le gastre.
Elle charge tête baissée (attaque CLASSIC « charge ») et mord de ses mandibules qui empoisonnent : l'annonce la cabre, tête haute,
mandibules grandes ouvertes ; le coup la jette en avant, mandibules refermées. Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
T1 #2c2834 24,17 27,20 28,25 [patte A : loin]
T1 #2c2834 22,17 21,21 19,25 [patte B : loin]
T1 #2c2834 20,17 18,21 16,25 [patte A : loin, arrière]
T1 #2c2834 29,10 31,6 35,5 [antenne : loin]
E #625c6a 8,12 17,20 [gastre]
P #433e4c 8,17 10,19 13,20 16,19 17,17 15,18 11,18 [gastre : ombre]
T1 #433e4c 11,13 10,16 11,19 [gastre : anneau]
T1 #433e4c 14,12 13,16 14,19 [gastre : anneau]
T1 #8a8490 9,15 10,13 12,12 [gastre : reflet]
T1 #8a8490 15,13 16,14 [gastre : reflet]
E #34345a 11,15 14,18 [logement du coeur]
E #c8d0ff 12,16 13,17 [coeur]
E #eef0ff 12,16 12,16 [point blanc]
E #433e4c 17,15 19,17 [pétiole]
P #625c6a 19,17 20,14 22,13 24,13 26,15 26,16 24,17 [corselet]
T1 #433e4c 20,17 24,17 [corselet : ombre]
T1 #8a8490 21,14 23,14 [corselet : reflet]
E #625c6a 26,9 34,17 [tête]
P #433e4c 26,14 28,17 32,17 34,15 34,14 31,16 28,16 [tête : ombre]
T1 #8a8490 27,13 27,11 29,10 31,10 [tête : reflet]
T1 #ddd6ca 28,11 28,11 [tête : reflet, lustre]
T1 #433e4c 29,12 30,14 [tête : sillon]
E #5a5c8c 31,11 32,12 [tête : oeil]
E #eef0ff 31,11 31,11 [tête : lueur]
P #9c8c78 33,13 36,13 38,14 39,16 38,17 37,16 35,15 33,15 [mandibule : haut]
T1 #e6dccb 34,13 36,13 [mandibule : haut, reflet]
T1 #4e4540 39,16 39,17 [mandibule : haut, pointe]
P #7a6c5c 33,17 36,18 38,18 38,19 36,20 33,19 [mandibule : bas]
T1 #c4b49a 34,17 36,18 [mandibule : bas, reflet]
T1 #433e4c 29,9 30,5 [antenne]
T1 #625c6a 30,5 34,4 37,6 [antenne : fouet]
T1 #8a8490 30,5 30,5 [antenne : coude]
T1 #433e4c 25,17 28,19 30,25 [patte A : près]
T1 #2c2834 30,25 31,25 [patte A : près, tarse]
T1 #8a8490 28,19 28,19 [patte A : près, genou]
T1 #433e4c 23,17 24,21 22,25 [patte B : près]
T1 #8a8490 24,21 24,21 [patte B : près, genou]
T1 #433e4c 21,17 17,20 13,25 [patte A : près, arrière]
T1 #8a8490 17,20 17,20 [patte A : près, genou arrière]
T1 #2c2834 12,25 13,25 [patte A : près, arrière tarse]
"""

TETE = (26, 14)                                    # le cou : la tête et les mandibules tournent autour
HAUT, BAS = (33, 14), (33, 18)                     # les charnières des mandibules
TOUT = ("gastre", "logement du coeur", "coeur", "point blanc", "pétiole", "corselet", "tête", "mandibule", "antenne")


def bouche(k):
    """Les mandibules : k > 0 ouvertes (en degrés), k < 0 serrées."""
    return [("mandibule : haut", turn(HAUT, -k)), ("mandibule : haut, reflet", turn(HAUT, -k)), ("mandibule : haut, pointe", turn(HAUT, -k)),
            ("mandibule : bas", turn(BAS, k)), ("mandibule : bas, reflet", turn(BAS, k))]


def pieds(groupe, dx, dy):
    """Les bouts des pattes d'un groupe (A ou B, le trépied), levés ou portés : leur hanche ne bouge pas."""
    return [("patte " + groupe, where(lambda x, y: y > 20, move(dx, dy)))]


class Fourmisse(Galerienne):
    ID = "fourmisse"
    W, H = 46, 30
    SHIFT = (0, 2)                                 # de la place au-dessus pour la tête cabrée
    BOX = (11, 16, 31, 28)                         # x 11..31, y 16..28 (le dessin descendu de 2) : pivot [21, 28]
    MARKS = lis(DESSIN)
    CORPS = TOUT
    SOL = 26                                       # le sol du dessin (avant SHIFT) : ce qui reste d'elle y tombe

    def rangees(self):
        def marche(k):
            a, b = ("A", "B") if k < 3 else ("B", "A")
            lift = (-1, -2, 0)[k % 3]
            stride = (1, 2, 0)[k % 3]
            moves = pieds(a, stride, lift) + pieds(b, -stride // 2, 0) + [(TOUT, move(0, -1 if k % 3 == 1 else 0))]
            moves += [("antenne", turn((29, 9), (-6, 0, 6, 6, 0, -6)[k]))] + bouche((0, 6, 0, 0, 6, 0)[k])
            return dict(moves=moves)

        def armer(t):
            tete = [(("tête", "mandibule", "antenne"), turn(TETE, -14 * t))]
            return dict(tilt=-6 * t, dx=-round(2 * t), moves=tete + bouche(30 * t) + pieds("A", -1, 0) + pieds("B", -1, 0))

        def frapper(t):
            snap = {0.0: -10, 0.25: -10, 0.5: -6, 0.75: 0, 1.0: 0}[t]
            tilt = {0.0: 8, 0.25: 8, 0.5: 5, 0.75: 2, 1.0: 0}[t]
            dx = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 1, 1.0: 0}[t]
            tete = [(("tête", "mandibule", "antenne"), turn(TETE, tilt))]
            add = poussiere(DUST[2], [(6, 25), (3, 24), (9, 25)]) + poussiere(DUST[3], [(1, 25)]) if t <= 0.5 else []
            return dict(tilt=tilt // 2, dx=dx, moves=tete + bouche(snap) + pieds("A", 2, 0) + pieds("B", -2, 0), add=add)

        return self.petite(marche, armer, frapper, repos=lambda k: dict(moves=[("antenne", turn((29, 9), (0, -4, -6, -4, 0, 2)[k]))]))


emit(Fourmisse, __name__)
