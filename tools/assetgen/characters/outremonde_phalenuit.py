"""Outremonde, les Galeries de poussière: La Phalénuit (38x32, box 20x14), a great powdered moth drawn to Nova's light: broad fawn wings
with a dark eye-spot whose pupil glows, a fuzzy grey-beige body, a pale thorax, feathered antennae, a lavender heart on its thorax.
Its scales go round it in a crown (the engine's « orbit »), then it dives at Nova. It flies. Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
P #86664e 15,11 10,3 4,2 2,7 7,12 [aile : loin]
E #9c8c78 8,10 21,15 [corps]
E #c4b49a 18,9 24,14 [corps : thorax]
E #7a6c5c 23,9 27,13 [tête]
E #eef0ff 25,10 26,11 [oeil]
P #b08e6e 25,9 27,3 29,2 28,6 26,9 [antenne]
P #d8c0a0 15,13 12,19 7,20 4,16 8,12 [aile : basse]
T1 #86664e 7,19 5,16 [aile : basse, bord]
P #b08e6e 18,11 14,3 6,0 2,3 5,8 13,13 [aile : près]
T1 #86664e 6,1 3,3 5,7 [aile : bord]
E #5c4434 8,3 12,7 [aile : ocelle]
E #8e96d8 9,4 10,5 [aile : pupille]
T1 #d8c0a0 14,3 17,10 [aile : nervure]
E #7a6c5c 18,11 21,14 [logement du coeur]
E #c8d0ff 19,12 20,13 [coeur]
E #eef0ff 19,12 19,12 [point blanc]
T1 #4e4540 20,15 21,18 [patte]
T1 #4e4540 23,14 25,17 [patte]
"""

ROOT = (17, 11)
WINGS = ("aile",)
DUSTY, PALE, FAWN = "#9c8c78", "#e6dccb", "#d8c0a0"


def ecailles(k, n=3):
    """Its scales going round it: `n` specks at the angle `k` (a quarter turn each step)."""
    import math
    out = []
    for i in range(n):
        a = math.radians(90 * k + 360 * i / n)
        x, y = 16 + 12 * math.cos(a), 12 + 9 * math.sin(a)
        out.append(Em(FAWN, round(x), round(y), round(x) + 1, round(y) + 1, "écaille", bare=True))
    return out


class Phalenuit(Bete):
    ID = "phalenuit"
    REGION = "galeries"
    W, H = 38, 32
    SHIFT = (4, 6)
    BOX = (10, 12, 30, 26)                 # x 10..30, y 12..26: pivot [20, 26]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        flap = lambda deg: [(WINGS, turn(ROOT, deg))]  # noqa: E731
        beat = [0, -25, -45, -25, 0, 20]
        idle = [F(dy=(0, -1, -1, 0, 1, 1)[i], moves=flap(beat[i]), coeur=1 if i == 2 else 0) for i in range(6)]
        move_ = [F(dy=(0, -1, -2, -1, 0, 1)[i], moves=flap(beat[i] * 1.2)) for i in range(6)]
        tele = [F(moves=flap(-50), coeur=1, add=ecailles(0)), F(moves=flap(-50), coeur=1, add=ecailles(1)), F(moves=flap(20), coeur=2, add=ecailles(2)),
                F(moves=flap(-50), coeur=2, add=ecailles(3))]
        dive = [(("*",), turn((18, 14), 12))]
        attack = [F(dx=1, moves=dive + flap(30), coeur=2), F(dx=1, moves=dive + flap(30), coeur=2),
                  F(dx=1, moves=flap(-20), coeur=1), F()]
        hurt = [F(dx=-2, coeur="h", moves=flap(25), add=miettes(FAWN, [(4, 14), (6, 20)])), F(dx=-1)]
        dull = {"aile : près": "#86664e", "aile : loin": "#5c4434", "aile : basse": "#b08e6e", "corps": "#7a6c5c", "oeil": "#5a5c8c", "aile : pupille": "#5a5c8c"}
        fall = lambda k: [("*", chain(turn((16, 12), -30 * k), move(0, 3 * k)))]  # noqa: E731
        death = [F(dx=-1, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=fall(1) + flap(20)), F(coeur=-2, cols=dull, moves=fall(2) + flap(30), keep={"aile": 0.6}),
                 F(coeur=-2, cols=dull, moves=fall(2.5) + flap(30), keep={"*": 0.35}),
                 self.vide(poussiere(DUSTY, [(10, 24), (16, 23), (22, 24)]) + poussiere(FAWN, [(13, 22), (19, 24)]))]
        return [
            clip("idle", idle, fps=10),
            clip("move", move_, fps=12),
            clip("telegraph", tele, durations=[0.16, 0.2, 0.2, 0.24]),
            clip("attack", attack, durations=[0.08, 0.12, 0.12, 0.14], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Phalenuit, __name__)
