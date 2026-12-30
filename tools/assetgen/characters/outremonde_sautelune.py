"""Outremonde, l'Archipel des lunes: le Sautelune (40x37, box 16x16), a hare of moon dust: a round body of bone white, two long
ears tipped with opal, big dark eyes, strong hind legs. Come too near and it vanishes, to reappear farther off on another rock
(the engine's « teleport »); then it comes back to bite. On the ground. Drawn by the kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #bdb6a0 15,14 12,3 10,2 11,8 13,15 [oreille : arrière]
E #bdb6a0 8,22 18,31 [patte : arrière]
E #bdb6a0 9,15 25,30 [corps : ombre]
E #ddd8c4 9,14 25,28 [corps]
E #f6f3e6 11,15 18,20 [corps : clair]
E #30495a 11,21 15,25 [logement du coeur]
E #7fe8ff 12,22 14,24 [coeur]
E #e8fdff 12,22 12,22 [point blanc]
E #ddd8c4 17,11 27,20 [tête]
E #0c1218 22,13 24,16 [oeil]
Px #e4fbf6 23,13 [oeil : reflet]
E #86d8d2 26,16 27,17 [nez]
P #ddd8c4 19,12 18,1 21,1 22,11 [oreille : avant]
P #86d8d2 18,4 18,1 21,1 21,4 [oreille : pointe]
E #ddd8c4 19,27 25,31 [patte : avant]
"""

EARS = ("oreille",)
HIND = ("patte : arrière",)
PALE, WHITE = "#bdb6a0", "#f6f3e6"


class Sautelune(Bete):
    ID = "sautelune"
    REGION = "archipel"
    W, H = 40, 37
    SHIFT = (5, 5)
    BOX = (14, 20, 30, 36)                 # x 14..30, y 20..36: pivot [22, 36]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        ears = lambda deg: [(EARS, turn((20, 12), deg))]  # noqa: E731
        idle = [F(moves=ears(0)), F(moves=ears(-5)), F(moves=ears(-8), dy=1), F(moves=ears(-5), dy=1), F(moves=ears(0)), F(moves=ears(4))]
        hop = [F(moves=ears(-20) + [(HIND, move(-2, 0))], dy=0), F(moves=ears(-30), dy=-3, tilt=-8), F(moves=ears(-15), dy=-3, tilt=-4),
               F(moves=ears(-5), dy=-2, tilt=4), F(moves=ears(5) + [(HIND, move(1, 0))], dy=0)]
        tele = [F(moves=ears(-25), coeur=1, dy=1), F(moves=ears(-40), coeur=1, dy=2), F(moves=ears(-45), coeur=2, dy=2),
                F(dx=tremble(3, 4), moves=ears(-45), coeur=2, dy=2)]
        attack = [F(dx=1, moves=ears(-60), tilt=10, coeur=2), F(dx=1, moves=ears(-30), coeur=1), F(moves=ears(-10))]
        hurt = [F(dx=-1, coeur="h", moves=ears(-50), add=miettes(PALE, [(5, 14), (28, 20)])), F(moves=ears(-15))]
        dull = {"corps": "#bdb6a0", "tête": "#bdb6a0", "corps : clair": "#ddd8c4", "oreille : pointe": "#57aeb4"}
        death = [F(dx=-1, coeur="h", cols=dull, moves=ears(-60)), F(coeur=-1, cols=dull, moves=ears(-90), tilt=-30),
                 F(coeur=-2, cols=dull, moves=ears(-100), tilt=-80, dy=2, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, moves=ears(-100), tilt=-90, dy=3, keep={"*": 0.3}),
                 self.vide(poussiere(PALE, [(10, 30), (17, 31), (23, 30)]) + poussiere(WHITE, [(14, 29)]))]
        # The vanishing (the engine's « teleport »): it fades into a puff of moon dust, and comes out of another one.
        puff = lambda a: poussiere(PALE, [(12, 30), (18, 31), (25, 30)]) + poussiere(WHITE, [(16, 28), (21, 29)])  # noqa: E731
        out = [F(moves=ears(-30), coeur=1, dy=1), F(moves=ears(-50), keep={"*": 0.6}, add=puff(0)),
               F(moves=ears(-60), keep={"*": 0.25}, dy=1, add=puff(0)), self.vide(puff(0))]
        back = [self.vide(puff(0)), F(moves=ears(-60), keep={"*": 0.25}, dy=1, add=puff(0)),
                F(moves=ears(-40), keep={"*": 0.6}, add=puff(0)), F(moves=ears(-10))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", hop, fps=12, events=[(0, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.1, 0.14], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
            clip("teleport_out", out, durations=[0.06, 0.08, 0.08, 0.1]),
            clip("teleport_in", back, durations=[0.06, 0.08, 0.08, 0.1]),
        ]


emit(Sautelune, __name__)
