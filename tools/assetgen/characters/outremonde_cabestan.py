"""Outremonde, le Ciel des épaves (champion 3) : Le Cabestan (112x76, box 48x40), le grand treuil du pont de l'amiral qui a
appris à marcher sur ses barres. Un tambour de bois cerclé de laiton, sa tête ronde à mortaises, quatre barres qui en sortent
(les deux du bas lui servent de jambes, celles du haut de bras), la chaîne enroulée autour du tambour et son bout qui pend
avec un croc. Le cœur, un feu follet, derrière une mortaise de laiton au milieu du tambour. Il frappe de sa barre, roule sur
le pont, vire sa chaîne et balaie le pont. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
T4 #5a4434 48,60 40,72 [barre : gauche]
T4 #5a4434 64,60 72,72 [barre : droite]
E #b88a3a 37,70 42,74 [barre : gauche sabot]
E #b88a3a 70,70 75,74 [barre : droite sabot]
P #86694c 42,40 70,40 72,62 40,62 [tambour]
P #5a4434 64,40 70,40 72,62 66,62 [tambour : ombre]
T1 #b89a72 45,41 45,60 [tambour : reflet]
T2 #b88a3a 41,45 71,45 [cercle : haut]
T2 #b88a3a 41,57 71,57 [cercle : bas]
T2 #525a6a 41,50 71,52 [chaîne]
T2 #525a6a 43,53 69,55 [chaîne : tour]
E #7a5626 50,46 62,56 [logement du coeur]
E #5ff0d8 52,47 60,55 [coeur]
E #e4fff8 54,48 54,48 [point blanc]
E #b89a72 38,30 74,42 [tête]
E #86694c 42,32 70,40 [tête : dessus]
E #33261e 46,34 50,37 [mortaise]
E #33261e 62,34 66,37 [mortaise : droite]
E #5ff0d8 54,33 58,36 [oeil]
T4 #5a4434 46,36 28,26 [bras : gauche]
T4 #5a4434 66,36 90,28 [bras : droit]
E #b88a3a 88,26 93,31 [bras : droit poing]
T1 #525a6a 72,54 80,64 [bout de chaîne]
P #7e8898 78,62 84,64 82,68 78,66 [croc]
"""

BRAS = ("bras : droit", "bras : droit poing")
EPAULE = (66, 36)
SOL = 74


def bras(deg):
    return [(BRAS, turn(EPAULE, deg))]


class Cabestan(Epave):
    ID = "cabestan"
    W, H = 112, 76
    BOX = (32, 34, 80, 74)          # x 32..80, y 34..74 : pivot [56, 74]
    MARKS = lis(DESSIN)
    CORPS = ("tambour", "cercle", "chaîne", "logement du coeur", "coeur", "point blanc", "tête", "mortaise", "oeil", "bras",
             "bout de chaîne", "croc")

    def rangees(self):
        def marche(k):
            a, b = ("barre : gauche", "barre : gauche sabot"), ("barre : droite", "barre : droite sabot")
            pas = [(a, turn((48, 60), (8, 4, 0, -4, 0, 4)[k])), (b, turn((64, 60), (-4, 0, 4, 8, 4, 0)[k]))]
            return dict(dy=(0, -1, 0, 0, -1, 0)[k], moves=pas + bras((-4, 0, 4, 4, 0, -4)[k]),
                        add=[poussiere(40 if k < 3 else 72, SOL - 1)] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-4 * t, moves=bras(-50 * t))

        def frapper(t):
            deg = {0.0: 20, 0.25: 30, 0.5: 30, 0.75: 16, 1.0: 4}[t]
            return dict(dx=4 if t <= 0.5 else 1, tilt=3, moves=bras(deg),
                        add=[poussiere(92, SOL - 1, 4)] if t in (0.25, 0.5) else [])

        def armer_chaine(t):
            return dict(moves=[(("bout de chaîne", "croc"), turn((72, 54), -60 * t))] + bras(-20 * t))

        def chaine(t):
            return dict(moves=[(("bout de chaîne", "croc"), turn((72, 54), -60 + 140 * min(t * 2, 1)))] + bras(20 - 20 * t),
                        add=[souffle((80, 50), (98, 50))] if t < 0.5 else [])

        def armer_tour(t):
            return dict(moves=[("*", scale((56, SOL), 1 + 0.04 * t, 1 - 0.08 * t))] + bras(-30 * t))

        def tour(t):
            return dict(tilt=(0, 90, 180, 270, 360)[int(t * 4)], center=(56, 52), moves=bras(-30),
                        add=[poussiere(40, SOL - 1, 4), poussiere(72, SOL - 1, 4)] if t < 0.75 else [])

        def armer_virer(t):
            return dict(moves=[(("tête", "mortaise", "oeil"), turn((56, 36), 20 * t))] + bras(-40 * t))

        def virer(t):
            return dict(moves=[(("tête", "mortaise", "oeil"), turn((56, 36), 20 - 40 * t))] + bras(-40 + 40 * t),
                        add=[anneau((56, 52), 14 + 10 * t, GHOST[1])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("chaine", armer_chaine, chaine, "fire"),
                                   ("tour", armer_tour, tour, "fire"), ("virer", armer_virer, virer, "fire")],
                          repos=lambda k: dict(moves=[(("bout de chaîne", "croc"), turn((72, 54), (0, 3, 5, 3, 0, -3)[k]))]),
                          cri=lambda k: dict(moves=bras(-40 if 1 <= k <= 4 else 0)))


emit(Cabestan, __name__)
