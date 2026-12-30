"""Outremonde, l'Archipel des lunes: la Lunule (36x32, box 16x14), a moth of moon dust: a round grey body under a crescent of
bone white (its crest), two wings of opal that beat fast, a comet heart in its side. It sows little moons: they leave its crest,
slow down, hang in the void and burst (an enemy shot that brakes, « accel » < 0). It flies. Drawn by the kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #367a88 15,13 10,4 5,3 6,9 12,15 [aile : arrière]
E #958e7a 10,11 23,21 [corps : ombre]
E #bdb6a0 10,10 23,19 [corps]
E #ddd8c4 12,10 18,14 [corps : clair]
P #f6f3e6 11,10 13,6 17,4 22,5 25,8 21,7 17,7 14,9 [croissant]
E #30495a 16,14 20,18 [logement du coeur]
E #7fe8ff 17,15 19,17 [coeur]
E #e8fdff 17,15 17,15 [point blanc]
E #0c1218 21,11 22,13 [oeil]
T1 #6a6456 18,19 17,23 [patte : arrière]
T1 #6a6456 21,19 22,23 [patte : avant]
P #86d8d2 14,12 10,3 5,1 5,8 11,14 [aile : avant]
T1 #e4fbf6 12,10 8,4 [aile : reflet]
"""

SHOULDER = (13, 13)
NEAR = ("aile : avant", "aile : reflet")
FAR = ("aile : arrière",)
CREST = ("croissant",)
PALE, WHITE = "#ddd8c4", "#f6f3e6"


def petite_lune(x, y):
    """The little moon it sows, at its birth on the crest."""
    return [Em("#f6f3e6", x - 2, y - 2, x + 1, y + 1, "lunette"), Px("#bdb6a0", (x, y), "lunette : cratère")]


class Lunule(Bete):
    ID = "lunule"
    REGION = "archipel"
    W, H = 36, 32
    SHIFT = (4, 4)                         # the drawing moved in its frame: the wings keep their outline when they beat
    BOX = (12, 12, 28, 26)                 # x 12..28, y 12..26: pivot [20, 26]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (16, 15)

    def rangees(self):
        F = self.f
        flap = lambda near, far: [(NEAR, turn(SHOULDER, near)), (FAR, turn(SHOULDER, far))]  # noqa: E731
        beats = ((0, 0, 0), (-30, -20, 1), (-60, -45, 1), (-30, -20, 0), (10, 5, -1))
        idle = [F(dy=dy, moves=flap(n * 0.6, f * 0.6)) for n, f, dy in beats]
        fly = [F(dy=dy, moves=flap(n, f), tilt=8) for n, f, dy in beats]
        lift = lambda k: [(CREST, move(0, -k))]  # noqa: E731
        tele = [F(moves=flap(-20, -15) + lift(1), coeur=1), F(moves=flap(-40, -30) + lift(1), coeur=1, dy=-1),
                F(moves=flap(-55, -40) + lift(2), coeur=2, dy=-1), F(dx=tremble(3, 4), moves=flap(-60, -45) + lift(2), coeur=2, dy=-1)]
        attack = [F(moves=flap(10, 5), coeur=2, add=petite_lune(19, 2)), F(moves=flap(-20, -15), coeur=1, add=petite_lune(21, 1)),
                  F(moves=flap(-40, -30))]
        hurt = [F(dx=-1, coeur="h", moves=flap(-60, -45), add=miettes(PALE, [(6, 12), (27, 18)])), F(dx=-1, moves=flap(-20, -10))]
        dull = {"corps": "#958e7a", "corps : clair": "#bdb6a0", "croissant": "#ddd8c4", "aile : avant": "#57aeb4"}
        limp = flap(-75, -55)
        death = [F(dx=-2, coeur="h", cols=dull, moves=limp), F(coeur=-1, cols=dull, tilt=30, dy=1, moves=limp),
                 F(coeur=-2, cols=dull, tilt=70, dy=3, moves=limp, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, tilt=100, dy=4, moves=limp, keep={"*": 0.3}),
                 self.vide(poussiere(PALE, [(11, 22), (17, 23), (22, 21)]) + poussiere(WHITE, [(15, 20)]))]
        return [
            clip("idle", idle, fps=12),
            clip("move", fly, fps=14),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.1, 0.14], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Lunule, __name__)
