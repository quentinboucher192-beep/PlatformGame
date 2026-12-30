"""Outremonde, l'Archipel des lunes: l'Éclipsine (40x40, box 18x18), a little moon in eclipse: a black disc rimmed by a corona of
gold, two pale eyes, four short rays that turn round it. Every few seconds the eclipse is whole and it goes through everything
(the engine's « phase »: see-through, it neither hurts nor is hurt); then it lunges. It flies. Drawn by the kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #b8642a 18,3 20,9 16,9 [rayon : haut]
P #b8642a 33,18 27,20 27,16 [rayon : droite]
P #b8642a 18,33 16,27 20,27 [rayon : bas]
P #b8642a 3,18 9,16 9,20 [rayon : gauche]
E #ffd27a 7,7 29,29 [couronne]
E #f0a04a 8,8 28,28 [couronne : basse]
E #1f3140 9,9 27,27 [disque]
E #121d28 13,12 27,27 [disque : nuit]
E #30495a 11,20 15,24 [logement du coeur]
E #7fe8ff 12,21 14,23 [coeur]
E #e8fdff 12,21 12,21 [point blanc]
E #e4fbf6 18,14 20,17 [oeil]
E #e4fbf6 23,14 25,17 [oeil : loin]
T1 #57aeb4 19,21 23,21 [bouche]
"""

RAYS = ("rayon",)
MID = (18, 18)
GOLD, NIGHT = "#ffd27a", "#30495a"


class Eclipsine(Bete):
    ID = "eclipsine"
    REGION = "archipel"
    W, H = 40, 40
    SHIFT = (2, 2)
    BOX = (11, 11, 29, 29)                 # x 11..29, y 11..29: pivot [20, 29]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = MID

    def rangees(self):
        F = self.f
        spin = lambda deg: [(RAYS, turn(MID, deg))]  # noqa: E731
        idle = [F(moves=spin(15 * i), dy=(0, 0, 1, 1, 0, 0)[i]) for i in range(6)]
        fly = [F(moves=spin(22 * i), tilt=8) for i in range(6)]
        dim = {"couronne": "#f0a04a", "couronne : basse": "#b8642a"}
        tele = [F(moves=spin(10) + [(RAYS, scale(MID, 1.1))], coeur=1), F(moves=spin(25) + [(RAYS, scale(MID, 1.2))], coeur=1),
                F(moves=spin(45) + [(RAYS, scale(MID, 1.3))], coeur=2, cols=dim), F(dx=tremble(3, 4), moves=spin(60), coeur=2, cols=dim)]
        attack = [F(dx=3, moves=spin(80) + [(RAYS, scale(MID, 0.8))], coeur=2), F(dx=2, moves=spin(100), coeur=1), F(dx=1, moves=spin(110))]
        hurt = [F(dx=-1, coeur="h", moves=spin(5), add=miettes(GOLD, [(5, 10), (31, 26)])), F(moves=spin(10))]
        dull = {"couronne": "#b8642a", "couronne : basse": "#6e3a1c", "rayon": "#6e3a1c", "oeil": "#57aeb4"}
        death = [F(dx=-1, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=[(RAYS, scale(MID, 0.7))]),
                 F(coeur=-2, cols=dull, hide=RAYS, dy=2, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, hide=RAYS, dy=4, keep={"*": 0.3}),
                 self.vide(poussiere(NIGHT, [(12, 30), (18, 31), (24, 29)]) + poussiere(GOLD, [(16, 28)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", fly, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.08, 0.12, 0.16], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Eclipsine, __name__)
