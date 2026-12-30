"""Outremonde, les Galeries de poussière: Le Roulecendre (38x26, box 24x16), a woodlouse of packed ash: a long domed shell of grey-violet
plates, dust caught on its back, a small dark head with one pale eye and two antennae, a fringe of short legs, a lavender heart under
the rim of its shell, by the head. It curls into a ball and rolls straight on (the engine's « charge »); its shell shrugs off blades
and waves, never what falls on it from above. Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
T1 #2c2834 9,19 8,21 [patte]
T1 #2c2834 12,19 11,21 [patte]
T1 #2c2834 15,19 14,21 [patte]
T1 #2c2834 18,19 17,21 [patte]
T1 #2c2834 21,19 20,21 [patte]
T1 #2c2834 24,18 24,21 [patte]
E #433e4c 2,12 6,19 [queue]
E #625c6a 4,7 27,20 [carapace]
E #8a8490 8,8 22,12 [carapace : clair]
T1 #433e4c 9,9 8,19 [carapace : pli]
T1 #433e4c 13,8 12,19 [carapace : pli]
T1 #433e4c 17,8 17,19 [carapace : pli]
T1 #433e4c 21,9 22,19 [carapace : pli]
T1 #9c8c78 10,8 14,7 [carapace : poussière]
T1 #9c8c78 18,8 20,8 [carapace : poussière]
E #433e4c 25,11 30,19 [tête]
E #eef0ff 27,13 27,14 [oeil]
T1 #2c2834 28,11 31,7 [antenne]
T1 #2c2834 26,11 27,7 [antenne]
E #2c2834 21,14 24,17 [logement du coeur]
E #c8d0ff 22,15 23,16 [coeur]
E #eef0ff 22,15 22,15 [point blanc]
"""

BOULE = """
E #625c6a 9,5 25,21 [boule]
E #8a8490 12,6 21,11 [boule : clair]
T1 #433e4c 11,9 23,9 [boule : pli]
T1 #433e4c 10,13 24,13 [boule : pli]
T1 #433e4c 11,17 23,17 [boule : pli]
T1 #9c8c78 14,7 17,7 [boule : poussière]
"""

FEET = (16, 21)
MID = (17.5, 13.5)
DUSTY, PALE, ASH = "#9c8c78", "#e6dccb", "#625c6a"


class Roulecendre(Bete):
    ID = "roulecendre"
    REGION = "galeries"
    W, H = 38, 26
    SHIFT = (3, 3)
    BOX = (7, 10, 31, 26)                  # x 7..31, y 10..26: pivot [19, 26]
    MARKS = lis(DESSIN)
    BALL = lis(BOULE)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def boule(self, deg, dx=0, dy=0, add=()):
        """Rolled into a ball, turned `deg` degrees (its plates go round)."""
        return self.f(dx=dx, dy=dy, marks=self.BALL, moves=[(("boule : pli", "boule : poussière"), turn(MID, deg))], heart=None, add=add)

    def rangees(self):
        F = self.f
        breathe = lambda k: [(("carapace", "tête", "oeil", "logement du coeur", "coeur", "point blanc"), scale(FEET, 1.0, 1.0 + 0.04 * k))]  # noqa: E731
        ant = lambda deg: [(("antenne",), turn((27, 11), deg))]  # noqa: E731
        legs = lambda k: [(("patte",), move(k, 0))]  # noqa: E731
        idle = [F(), F(moves=breathe(1) + ant(6)), F(moves=breathe(1) + ant(10), coeur=1), F(moves=ant(4)), F()]
        walk = [F(moves=legs((1, 0, -1, 0)[i % 4]) + ant(4 * (i % 2))) for i in range(4)]
        curl = lambda k: [("*", chain(toward(MID, 0.25 * k), turn(MID, 20 * k)))]  # noqa: E731
        tele = [F(moves=curl(0.4), coeur=1), F(moves=curl(0.9), coeur=2), self.boule(0), self.boule(0, dx=-1)]
        dust = lambda k: poussiere(DUSTY, [(6 - k, 20), (4 - k, 18)])  # noqa: E731
        attack = [self.boule(45 * i, add=dust(i % 2)) for i in range(4)]
        hurt = [F(dx=-2, coeur="h", moves=ant(16), add=miettes(PALE, [(4, 6), (8, 4)])), F(dx=-1)]
        dull = {"carapace": "#433e4c", "carapace : clair": "#625c6a", "tête": "#2c2834", "oeil": "#5a5c8c", "queue": "#2c2834"}
        flat = lambda k: [("*", scale(FEET, 1.0 + 0.06 * k, 1.0 - 0.2 * k))]  # noqa: E731
        death = [F(dx=-1, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=flat(1)), F(coeur=-2, cols=dull, moves=flat(2), keep={"carapace : pli": 0.5}),
                 F(coeur=-2, cols=dull, moves=flat(3), keep={"*": 0.4}),
                 self.vide(poussiere(DUSTY, [(8, 21), (15, 20), (22, 21)]) + poussiere(ASH, [(11, 19), (19, 21)]))]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.18, 0.2, 0.2, 0.17]),
            clip("attack", attack, fps=16, loop=True),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Roulecendre, __name__)
