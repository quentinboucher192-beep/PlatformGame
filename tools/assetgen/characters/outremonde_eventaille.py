"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Éventaille (36x24, box 18x12), a golden fan leaf adrift under the
vault: its blade notched in two lobes, ribbed from a short stalk, a mint heart where the ribs meet. It drifts, then beats hard and blows
Nova away (« Coup d'éventail ») — further from the Seuil, harder. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #8a4a1c 18,17 18,22 [pétiole]
P #ffc24a 18,17 8,11 6,6 11,3 17,6 18,8 19,6 25,3 30,6 28,11 [limbe]
P #fff2b0 8,7 11,4 16,6 12,8 [lumière]
T1 #e08a2c 18,16 10,6 [nervure 1]
T1 #e08a2c 18,16 15,4 [nervure 2]
T1 #e08a2c 18,16 22,4 [nervure 3]
T1 #e08a2c 18,16 27,6 [nervure 4]
P #e08a2c 17,7 18,10 19,7 [crête : échancrure]
E #2fb98a 15,11 21,17 [logement du coeur]
E #7cf0a8 16,12 20,16 [coeur]
E #eafff4 17,13 17,13 [point blanc]
"""

BLADE = ("limbe", "lumière", "nervure 1", "nervure 2", "nervure 3", "nervure 4", "crête : échancrure")
STALK = (18.0, 17.0)


class Eventaille(Bete):
    ID = "eventaille"
    W, H = 36, 28
    BOX = (9, 9, 27, 21)               # x 9..27, y 9..21: pivot [18, 21]
    SHIFT = (0, 4)
    CENTER = (18, 15)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : échancrure": [(17, 7), (18, 12), (19, 7)]}

    def rangees(self):
        F = self.f
        fold = lambda k: [(BLADE, scale(STALK, 1 - k, 1 + k / 2))]  # noqa: E731
        idle = [F(), F(dy=-1, tilt=4), F(dy=-1, tilt=6, coeur=1), F(tilt=2, moves=fold(0.05))]
        move_ = [F(tilt=10), F(tilt=14, dy=-1, moves=fold(0.05)), F(tilt=10, dy=-1), F(tilt=6, moves=fold(-0.05))]
        tele = [F(tilt=-10, moves=fold(0.15)), F(tilt=-18, moves=fold(0.25), coeur=1, crete=0.5), F(tilt=-24, moves=fold(0.3), coeur=2, crete=1),
                F(tilt=-26, dx=-1, moves=fold(0.3), coeur=2, crete=1, cols={"lumière": "#eafff4"})]
        gust = [Tm(1, "#eafff4", [(30, 10), (34, 10)], "souffle"), Tm(1, "#eafff4", [(29, 14), (35, 14)], "souffle")]
        attack = [F(tilt=26, moves=fold(-0.15), coeur=2, crete=1, add=gust), F(tilt=18, coeur=1, crete=1, add=gust[1:]),
                  F(tilt=8, coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-20, coeur="h", moves=fold(0.2)), F(dx=-1, tilt=-8), F()]
        dead = {("limbe",): "#e08a2c", ("lumière",): "#ffc24a", ("nervure 1", "nervure 2", "nervure 3", "nervure 4"): "#8a4a1c"}
        death = [F(coeur=1, tilt=-20, moves=fold(0.2), add=[fente([(18, 15), (17, 10), (18, 6)])]),
                 F(coeur=-1, dy=3, tilt=-50, cut=[Moitie((18, 0), (18, 24), -10, -1, about=(18, 17)), Moitie((18, 0), (18, 24), 10, about=(18, 17))]),
                 F(coeur=-2, dy=6, tilt=-80, cols=dead, keep={BLADE: 0.6}),
                 self.vide([Pm("#e08a2c", [(12, 23), (16, 20), (19, 23)], "limbe"), eclat("#8a4a1c", (22, 23))]),
                 self.vide([eclat("#e08a2c", (15, 23), 0.3)])]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Eventaille, __name__)
