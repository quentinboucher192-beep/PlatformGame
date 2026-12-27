"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Rossolis (40x36, box 16x24), a sundew standing on its rosette:
two spoon leaves fringed with pink hairs, each hair tipped with a bead of glue, a mint heart in the throat. It never moves; it breathes
in and draws Nova toward it (« Glu du rossolis »), then snaps its leaves shut on whoever comes close (« Feuilles collantes ») —
further from the Seuil, it draws harder. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #1f6b45 10,35 14,31 26,31 30,35 [rosette]
T2 #2f9a5c 20,33 20,22 [hampe]
P #2f9a5c 20,30 12,22 8,14 11,12 15,18 21,27 [feuille gauche]
P #2f9a5c 20,30 28,22 32,14 29,12 25,18 19,27 [feuille droite]
T1 #c2408c 9,14 6,12 [poil 1]
T1 #c2408c 11,18 8,18 [poil 2]
T1 #c2408c 10,11 9,8 [poil 3]
T1 #c2408c 31,14 34,12 [poil 4]
T1 #c2408c 29,18 32,18 [poil 5]
T1 #c2408c 30,11 31,8 [poil 6]
E #eafff4 5,11 6,12 [perle 1]
E #eafff4 7,17 8,18 [perle 2]
E #eafff4 8,7 9,8 [perle 3]
E #eafff4 34,11 35,12 [perle 4]
E #eafff4 32,17 33,18 [perle 5]
E #eafff4 31,7 32,8 [perle 6]
P #ff7cc0 18,22 17,15 20,12 23,15 22,22 [crête : bouton]
E #1f6b45 16,22 24,30 [logement du coeur]
E #7cf0a8 17,23 23,29 [coeur]
E #eafff4 18,24 19,25 [point blanc]
"""

LEFT = ("feuille gauche", "poil 1", "poil 2", "poil 3", "perle 1", "perle 2", "perle 3")
RIGHT = ("feuille droite", "poil 4", "poil 5", "poil 6", "perle 4", "perle 5", "perle 6")
BEADS = tuple("perle %d" % i for i in range(1, 7))
THROAT = (20.0, 30.0)


class Rossolis(Bete):
    ID = "rossolis"
    W, H = 44, 36
    BOX = (14, 12, 30, 36)             # x 14..30, y 12..36: pivot [22, 36]
    SHIFT = (2, 0)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : bouton": [(18, 22), (17, 13), (20, 9), (23, 13), (22, 22)]}

    def rangees(self):
        F = self.f
        spread = lambda d: [(LEFT, turn(THROAT, -d)), (RIGHT, turn(THROAT, d))]  # noqa: E731
        idle = [F(), F(moves=spread(3)), F(coeur=1, moves=spread(4)), F(moves=spread(1))]
        # Its leaves thrown wide open (it breathes in), the glue shining, then snapped shut.
        tele = [F(moves=spread(8)), F(moves=spread(14), coeur=1, crete=0.5), F(moves=spread(18), coeur=2, crete=1),
                F(dx=1, moves=spread(18), coeur=2, crete=1, cols={BEADS: "#7cf0a8"})]
        attack = [F(moves=spread(-30), coeur=2, crete=1), F(moves=spread(-36), coeur=1, crete=1), F(moves=spread(-14), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, coeur="h", moves=spread(-12)), F(dx=-1, moves=spread(-4)), F()]
        dead = {("feuille gauche", "feuille droite", "hampe"): "#143d2c", "crête : bouton": "#6e1f52"}
        death = [F(coeur=1, moves=spread(-10)),
                 F(coeur=-1, moves=spread(-30) + [(("hampe", "crête : bouton") + LEFT + RIGHT, tombe((20, 33), -12))]),
                 F(coeur=-2, cols=dead, hide=BEADS, moves=spread(-40) + [(("hampe", "crête : bouton") + LEFT + RIGHT, tombe((20, 33), -40, 2))]),
                 F(coeur=-2, cols=dead, hide=BEADS + ("crête : bouton",), keep={LEFT + RIGHT: 0.5},
                   moves=spread(-40) + [(("hampe",) + LEFT + RIGHT, tombe((20, 33), -70, 3))]),
                 self.vide([Pm("#1f6b45", [(10, 35), (14, 32), (26, 32), (30, 35)], "rosette"), eclat("#143d2c", (12, 35)), eclat("#6e1f52", (24, 35), 0.4)]),
                 self.vide([Pm("#1f6b45", [(11, 35), (15, 33), (25, 33), (29, 35)], "rosette")])]
        return [
            clip("idle", idle, fps=4),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Rossolis, __name__)
