"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Grillonne (32x22, box 16x10), a cricket of the
roots, a dark body under brown wing cases, one big hind leg folded, a dark head with two long pale antennae, a mint
heart under its wing cases. As soon as it sees Nova it chirps, its wing cases rubbing (the telegraph), and every
creature around comes running (« powers.reinforcements »); it kicks (« Coup de patte »). Drawn by the kit
om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #4a3228 11,21 9,19 [patte avant]
T1 #4a3228 18,21 19,19 [patte milieu]
E #4a3228 9,13 22,19 [corps]
P #6e4b36 8,13 20,12 22,15 10,17 [élytre]
T1 #96704c 10,14 19,13 [nervure]
P #96704c 14,16 8,10 6,20 9,20 [patte arrière]
E #2b1d1a 20,12 25,17 [tête]
E #eafff4 23,13 24,14 [oeil]
T1 #c49a6c 24,12 27,8 28,7 [crête : antenne]
E #1f6b45 13,15 17,19 [logement du coeur]
E #7cf0a8 14,16 16,18 [coeur]
E #eafff4 15,17 15,17 [point blanc]
"""

HIND = (14.0, 16.0)


class Grillonne(Bete):
    ID = "grillonne"
    W, H = 32, 22
    BOX = (8, 12, 24, 22)  # x 8..24, y 12..22: pivot [16, 22]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : antenne": [(24, 12), (26, 5), (27, 2)]}

    def rangees(self):
        F = self.f
        rub = lambda k: [(("élytre", "nervure"), move(0, -k))]  # noqa: E731
        kick = lambda d: [("patte arrière", turn(HIND, d))]  # noqa: E731
        idle = [F(), F(moves=rub(1)), F(coeur=1), F()]
        walk = [F(moves=kick(-10)), F(dy=-1), F(moves=kick(10)), F(dy=-1)]
        tele = [F(coeur=1, moves=rub(1)), F(coeur=1, crete=0.5), F(coeur=2, crete=1, moves=rub(1)), F(dx=1, coeur=2, crete=1)]
        attack = [F(coeur=2, crete=1, moves=kick(60) + rub(1)), F(coeur=1, crete=1, moves=kick(40)), F(coeur=1, moves=kick(15)), F()]
        hurt = [F(dx=-2, coeur="h", moves=kick(-20)), F(dx=-1), F()]
        death = [F(coeur=1, add=[fente([(11, 14), (15, 16), (19, 18)])]),
                 F(coeur=-1, moves=kick(-30) + rub(-1), keep={"crête : antenne": 0.6}),
                 F(coeur=-2, dy=1, moves=kick(-50), hide=("crête : antenne",), cols={"élytre": "#4a3228"}),
                 self.vide([eclat("#4a3228", (12, 21)), eclat("#6e4b36", (19, 21), 0.4), Px("#c49a6c", (16, 21), "antenne")]),
                 self.vide([eclat("#2b1d1a", (16, 21), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.08, 0.08, 0.08, 0.1]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Grillonne, __name__)
