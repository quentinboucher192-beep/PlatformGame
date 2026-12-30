"""Outremonde, la Mer de nuages (2.240): L'Éclairaie (112x68, box 72x28), a great storm ray, one of the three bosses of the
region. Seen from the side and a little above, heading right: a body of storm grey, its far wing raised behind, its near wing
below, two horns of cloud at the head, a long whip of a tail ending in a spark, a zigzag of lightning down its back and a heart of
lightning in its body. It flaps slowly; to dive, it folds its wings and tips its nose down, the zigzag white hot; behind its dive
the engine leaves trails of lightning (« trail »: « shock »). Drawn by the kit om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
T1 #384068 36,37 24,39 12,38 5,40 [queue]
E #ffe066 2,38 6,42 [queue : pointe]
P #5c6898 44,31 36,6 52,10 74,28 [aile : haute]
P #8e9cc8 46,30 39,11 51,13 66,27 [aile : haute]
E #8e9cc8 32,26 88,44 [corps]
E #c6cfe8 40,36 84,45 [corps : ventre]
P #8e9cc8 46,39 30,60 54,54 80,41 [aile : basse]
P #c6cfe8 50,41 36,56 54,51 74,42 [aile : basse]
P #5c6898 84,30 98,25 90,33 [corne : haute]
P #5c6898 84,40 99,44 90,38 [corne : basse]
T1 #ffe066 42,31 50,28 55,33 62,29 70,33 [zébrure]
E #1a1630 79,32 82,35 [oeil]
E #a8742a 56,33 64,41 [logement du coeur]
E #ffe066 57,34 63,40 [coeur]
E #fffbe0 58,35 58,35 [point blanc]
"""

HIGH = ("aile : haute",)
LOW = ("aile : basse",)
TAIL = ("queue",)
ROOT = (58, 34)          # where its wings meet its body
NOSE = (88, 36)


class Eclairaie(Bete):
    ID = "eclairaie"
    REGION = "nuages"
    W, H = 112, 68
    SHIFT = (4, 4)
    BOX = (24, 26, 96, 54)                 # x 24..96, y 26..54: pivot [60, 54] (the drawing moved by SHIFT)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (58, 36)

    def rangees(self):
        F = self.f
        flap = lambda k: [(HIGH, scale(ROOT, 1.0, k)), (LOW, scale(ROOT, 1.0, k))]  # noqa: E731
        whip = lambda d: [(TAIL, along((36, 37), (2, 40), 0, d, 1.4))]  # noqa: E731
        idle = [F(moves=flap(k) + whip(w), dy=dy) for k, w, dy in
                ((1.0, 0, 0), (0.85, 2, 1), (0.65, 3, 2), (0.85, 1, 1), (1.05, -1, 0), (1.15, -2, -1))]
        move = [F(moves=flap(k) + whip(w), dy=dy, tilt=4) for k, w, dy in ((1.0, -1, 0), (0.7, 2, 2), (0.55, 4, 2), (0.9, 0, 0), (1.15, -3, -1))]
        hot = {"zébrure": "#fffbe0"}
        fold = lambda k: flap(1.0 - 0.55 * k)  # noqa: E731
        tele_p = [F(moves=fold(k) + whip(-2 * k), tilt=10 * k, coeur=n, cols=hot if n == 2 else None)
                  for k, n in ((0.3, 1), (0.6, 1), (0.9, 2), (1.0, 2))]
        tele_p[-1] = F(moves=fold(1.0) + whip(-2), tilt=12, coeur=2, cols=hot, dx=1)
        pique = [F(moves=fold(1.0) + whip(-4), tilt=t, coeur=2, cols=hot) for t in (22, 28, 30)]
        sparks = lambda r: etincelles("#ffe066", NOSE, r, 5)  # noqa: E731
        tele = [F(moves=flap(1.1), coeur=1), F(moves=flap(1.2), coeur=1, cols=hot), F(moves=flap(1.25), coeur=2, cols=hot),
                F(moves=flap(1.25), coeur=2, cols=hot, dx=tremble(3, 4))]
        attack = [F(moves=flap(0.8), coeur=2, cols=hot, add=sparks(6)), F(moves=flap(0.7), coeur=1, add=sparks(10)), F(moves=flap(0.9))]
        recover = [F(moves=flap(1.0) + whip(1)), F(moves=flap(0.9) + whip(0))]
        hurt = [F(dx=-2, coeur="h", moves=flap(1.2), tilt=-6), F(dx=-1, moves=flap(1.0))]
        dull = {"corps": "#5c6898", "corps : ventre": "#8e9cc8", "aile": "#384068", "corne": "#384068", "zébrure": "#a8742a",
                "queue": "#232846"}
        death = [F(dx=-2, coeur="h", tilt=-8, cols=hot), F(coeur=-1, cols=dull, moves=flap(0.6), tilt=10, dy=2),
                 F(coeur=-2, cols=dull, moves=flap(0.4), tilt=22, dy=6), F(coeur=-2, cols=dull, moves=flap(0.3), tilt=34, dy=10, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, moves=flap(0.3), tilt=40, dy=13, keep={"*": 0.3}),
                 self.vide(poussiere("#8e9cc8", [(46, 56), (58, 58), (70, 56)]) + poussiere("#ffe066", [(56, 54)]))]
        return [
            clip("idle", idle, fps=7),
            clip("move", move, fps=8),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.2, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.16], events=[(0, "fire")]),
            clip("telegraph_pique", tele_p, durations=[0.1, 0.12, 0.14, 0.16]),
            clip("pique", pique, fps=12, loop=True),
            clip("recover", recover, durations=[0.25, 0.35]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.18]),
        ]


emit(Eclairaie, __name__)
