"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Cuscute (32x22, box 16x10), a low tangle of
orange vine without roots, small pale flowers along it, a knot in the middle with an amber heart, one tendril raised.
It lashes with that tendril (« Fouet de cuscute ») and each blow takes one of Nova's powers for a few seconds
(« stealPower »). Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T2 #e08a2c 9,21 12,17 16,20 20,16 24,21 [liane]
T1 #8a4a1c 10,19 13,16 17,19 21,15 23,19 [liane sombre]
E #e08a2c 12,13 20,20 [noeud]
E #fff2b0 9,18 10,19 [fleur 1]
E #fff2b0 23,17 24,18 [fleur 2]
E #fff2b0 17,13 18,14 [fleur 3]
T1 #e08a2c 19,14 23,11 25,8 [crête : vrille]
E #8a4a1c 14,15 18,19 [logement du coeur]
E #ffc24a 15,16 17,18 [coeur]
E #fff2b0 16,17 16,17 [point blanc]
"""

FLOWERS = ("fleur 1", "fleur 2", "fleur 3")
VINE = ("liane", "liane sombre")


class Cuscute(Bete):
    ID = "cuscute"
    W, H = 32, 22
    BOX = (8, 12, 24, 22)  # x 8..24, y 12..22: pivot [16, 22]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : vrille": [(19, 14), (21, 7), (19, 3)]}

    def rangees(self):
        F = self.f
        whip = lambda d: [("crête : vrille", turn((19, 14), d))]  # noqa: E731
        crawl = lambda k: [(VINE, along((9, 21), (24, 21), 0, -k))]  # noqa: E731
        idle = [F(), F(moves=whip(-8)), F(coeur=1), F(moves=whip(8))]
        walk = [F(moves=crawl(1)), F(dx=1), F(moves=crawl(-1)), F(dx=1)]
        tele = [F(coeur=1, crete=0.5), F(coeur=1, crete=1), F(coeur=2, crete=1, moves=whip(-20)), F(dx=-1, coeur=2, crete=1, moves=whip(-30))]
        attack = [F(coeur=2, moves=whip(70)), F(coeur=1, moves=whip(45)), F(coeur=1, moves=whip(20)), F()]
        hurt = [F(dx=-2, coeur="h", moves=whip(-20)), F(dx=-1), F()]
        death = [F(coeur=1, add=[fente([(13, 15), (16, 18), (19, 19)])]),
                 F(coeur=-1, hide=FLOWERS, moves=whip(60)),
                 F(coeur=-2, hide=FLOWERS + ("crête : vrille",), keep={VINE + ("noeud",): 0.4}, cols={"noeud": "#8a4a1c"}),
                 self.vide([eclat("#e08a2c", (12, 21)), eclat("#8a4a1c", (20, 21), 0.4), Px("#fff2b0", (16, 21), "fleur")]),
                 self.vide([eclat("#8a4a1c", (16, 21), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Cuscute, __name__)
