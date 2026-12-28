"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Virevolte (28x28, box 14x14), a ball of dry
grass rolled by the draughts of the roots, an amber heart caught in its tangle, a dry twig sticking out. It bounces off
floors, walls and ceilings, faster at each bounce (« movement bounce »); Nova who lands on it springs up; its thorns
hurt up close (« Épines tournoyantes »). Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
E #6e4b36 7,14 21,28 [boule]
E #96704c 9,16 19,26 [fond]
T1 #c49a6c 9,18 19,25 [brin 1]
T1 #c49a6c 10,25 18,16 [brin 2]
T1 #4a3228 8,21 20,21 [brin 3]
T1 #c49a6c 14,15 13,27 [brin 4]
T1 #96704c 18,15 21,12 [crête : brindille]
E #8a4a1c 12,19 16,23 [logement du coeur]
E #ffc24a 13,20 15,22 [coeur]
E #fff2b0 14,21 14,21 [point blanc]
"""

C = (14.0, 21.0)


class Virevolte(Bete):
    ID = "virevolte"
    W, H = 28, 28
    BOX = (7, 14, 21, 28)  # x 7..21, y 14..28: pivot [14, 28]
    CENTER = (14, 21)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : brindille": [(18, 15), (20, 11)]}

    def rangees(self):
        F = self.f
        squash = lambda sx, sy: [("*", scale((14.0, 28.0), sx, sy))]  # noqa: E731
        idle = [F(), F(tilt=8), F(coeur=1), F(tilt=-8)]
        walk = [F(tilt=a) for a in (0, 45, 90, 135, 180, 225, 270, 315)]
        tele = [F(moves=squash(1.08, 0.92), coeur=1), F(moves=squash(1.12, 0.88), coeur=1, crete=0.5),
                F(moves=squash(1.14, 0.86), coeur=2, crete=1), F(dx=1, moves=squash(1.14, 0.86), coeur=2, crete=1)]
        attack = [F(tilt=60, coeur=2, crete=1), F(tilt=120, coeur=1, crete=1), F(tilt=180, coeur=1), F(tilt=240)]
        hurt = [F(dx=-2, coeur="h", tilt=-20), F(dx=-1, tilt=-8), F()]
        death = [F(coeur=1, add=[fente([(10, 17), (14, 21), (18, 26)])]),
                 F(coeur=-1, keep={("boule", "fond"): 0.6}),
                 F(coeur=-2, dy=2, moves=squash(1.2, 0.6), keep={("boule", "fond", "brin 1", "brin 2", "brin 3", "brin 4"): 0.35}),
                 self.vide([eclat("#6e4b36", (10, 27)), eclat("#c49a6c", (18, 27), 0.4), Px("#96704c", (14, 27), "brin")]),
                 self.vide([Px("#c49a6c", (13, 27), "brin")])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=16),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.16]),
            clip("attack", attack, durations=[0.05, 0.06, 0.06, 0.08], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=10, loop=False),
        ]


emit(Virevolte, __name__)
