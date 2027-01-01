"""Outremonde, les Jardins à l'envers (1er janvier, a champion): La Mante-Orchidée (96x76, box 44x56), a praying mantis that
passes for an orchid: a rose thorax upright, petal-shaped lobes on its legs and on its back, a triangular head with two great
green eyes, two raptorial forelegs folded like scythes. It blinks behind Nova, mows with its scythes and throws a sheaf of
petals. Drawn by the kit om_kit_jardins (BossJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T1 #8e3460 30,60 24,68 22,75 [patte : arrière gauche]
T1 #8e3460 40,62 38,75 [patte : arrière droite]
T1 #8e3460 50,62 54,75 [patte : avant gauche]
T1 #8e3460 56,60 64,68 66,75 [patte : avant droite]
P #ff9cc4 22,64 18,70 23,72 27,66 [lobe : arrière]
P #ffe4ee 21,67 20,70 23,70 [lobe : arrière, clair]
P #ff9cc4 60,64 66,62 68,68 62,69 [lobe : avant]
P #ffe4ee 62,65 66,64 66,67 [lobe : avant, clair]
P #d8608e 12,44 18,36 30,36 40,44 44,56 36,62 22,60 14,54 [abdomen]
P #ff9cc4 16,44 20,38 30,38 38,45 40,52 32,56 22,54 16,50 [abdomen : clair]
P #ffe4ee 20,42 26,39 32,41 24,44 [abdomen : reflet]
T1 #8e3460 18,40 24,60 [abdomen : anneau]
T1 #8e3460 26,37 30,61 [abdomen : anneau]
T1 #8e3460 34,39 36,61 [abdomen : anneau]
T1 #c2408c 14,52 40,58 [abdomen : ventre]
P #ff9cc4 10,40 4,30 14,34 [lobe : queue]
P #d8608e 40,46 50,44 58,52 54,60 44,60 [thorax : bas]
P #d8608e 48,46 52,22 58,22 58,48 [thorax]
T1 #ffe4ee 52,26 51,44 [thorax : reflet]
T1 #8e3460 57,24 57,46 [thorax : ombre]
P #ff9cc4 50,20 56,14 64,10 70,14 66,22 58,24 [tête]
P #ffe4ee 54,17 60,13 64,13 58,18 [tête : clair]
E #2f9a5c 51,11 57,18 [oeil : gauche]
E #2f9a5c 63,8 69,15 [oeil : droit]
E #b9f5a8 52,12 54,14 [oeil : gauche, reflet]
E #b9f5a8 64,9 66,11 [oeil : droit, reflet]
T1 #8e3460 64,22 68,26 [mandibule]
T1 #c2408c 56,11 52,2 48,0 [antenne]
T1 #c2408c 66,9 72,2 76,0 [antenne]
T3 #d8608e 58,28 72,38 [faux : bras]
T1 #8e3460 60,31 71,39 [faux : bras, ombre]
T2 #ff9cc4 72,38 74,22 70,14 [faux : lame]
T1 #ffe4ee 73,34 73,22 [faux : fil]
T1 #8e3460 74,36 76,30 76,26 [faux : dents]
P #ff9cc4 62,30 70,26 72,32 66,34 [faux : lobe]
E #5e2678 47,48 55,56 [logement du coeur]
E #e07cff 48,49 54,55 [coeur]
E #fbe4ff 48,49 49,50 [point blanc]
"""


def gerbe(k):
    """The sheaf of petals it throws: three petals leaving the scythe, further each frame."""
    out = []
    for i in range(3):
        x, y = 78 + 5 * k + 2 * i, 20 + 8 * i - 2 * k
        if x < 86:
            out.append(Pm("#ff9cc4", [(x, y), (x + 3, y - 2), (x + 5, y), (x + 2, y + 2)], "gerbe"))
    return out


class ManteOrchidee(BossJardin):
    ID = "mante_orchidee"
    W, H = 104, 84
    SHIFT = (4, 8)                         # room above for the antennae
    BOX = (26, 28, 70, 84)                 # pivot [48, 84]: its feet (the drawing moved 4 right, 8 down)
    MARKS = lis(DESSIN)
    ARME = (("faux",), (58, 28))
    TETE = (("tête", "oeil", "mandibule", "antenne"), (55, 22))
    PATTES = (("patte", "lobe : arrière", "lobe : avant"), (44, 60))
    PIED = (44, 74)
    A, B = "gerbe", "eclosion"
    SWING = (-40, 50)
    TERNE = {"abdomen": "#8e3460", "thorax": "#8e3460", "tête": "#d8608e", "faux": "#8e3460", "lobe": "#8e3460",
             "oeil": "#357060"}
    POUSSIERE = poussiere("#d8608e", [(36, 74), (52, 74)]) + poussiere("#ff9cc4", [(44, 73)])

    def fx_a(self, k):
        return gerbe(k)

    def fx_b(self, k):
        return etincelles("#e07cff", (48, 44), 10 + 6 * k, 6, 0.3 * k)


emit(ManteOrchidee, __name__)
