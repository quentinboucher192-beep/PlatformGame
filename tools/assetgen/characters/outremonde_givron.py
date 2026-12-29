"""Outremonde, la Mer de nuages: Le Givron (36x30, box 22x18), a ball of hoarfrost sitting on its cloud: a white round body with
a crown of ice needles, two round cheeks, two small dark eyes, a mint heart in its middle, two stubby feet. It never leaves its
cloud; it puffs its cheeks and breathes, and every cloud around and above it freezes (the engine's « frost_floor »). Drawn by the
kit om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
P #c6cfe8 10,14 9,7 13,12 15,4 18,11 21,3 23,11 27,6 26,14 [aiguilles]
T1 #f4f2ff 15,6 16,10 [aiguilles : reflet]
E #8a84d0 9,26 14,29 [pied : arrière]
E #dcd8f8 7,10 29,29 [corps]
E #f4f2ff 10,11 22,20 [corps : reflet]
E #b4b0ec 7,20 12,25 [joue : gauche]
E #b4b0ec 24,20 29,25 [joue : droite]
E #1a1630 14,16 15,18 [oeil : gauche]
E #1a1630 21,16 22,18 [oeil : droit]
T1 #5e58a8 17,20 19,20 [bouche]
E #5e58a8 16,24 20,28 [logement du coeur]
E #7cf0a8 17,25 19,27 [coeur]
E #eafff4 17,25 17,25 [point blanc]
E #b4b0ec 21,26 26,29 [pied : avant]
"""

FEET = (18, 29)
BODY = ("aiguilles", "corps", "joue", "oeil", "bouche", "logement du coeur", "coeur", "point blanc")
CHEEKS = ("joue",)
WHITE, PALE, FROST = "#f4f2ff", "#dcd8f8", "#c6cfe8"


def souffle(k):
    """Its breath: frost streaming out on both sides along its cloud (the engine lays the frost on the clouds themselves)."""
    out = []
    for i in range(k):
        out += [Tm(1, WHITE, [(5 - 3 * i, 22 - i % 2), (3 - 3 * i, 22 - i % 2)], "souffle", bare=True),
                Tm(1, WHITE, [(31 + 3 * i, 22 - i % 2), (33 + 3 * i, 22 - i % 2)], "souffle", bare=True)]
    return out


class Givron(Bete):
    ID = "givron"
    REGION = "nuages"
    W, H = 36, 30
    BOX = (7, 11, 29, 29)                  # x 7..29, y 11..29: pivot [18, 29]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        breathe = lambda sx, sy: [(BODY, scale(FEET, sx, sy))]  # noqa: E731
        cheeks = lambda k: [(("joue : gauche",), scale((9, 22), 1.0 + 0.2 * k, 1.0 + 0.2 * k)),  # noqa: E731
                            (("joue : droite",), scale((27, 22), 1.0 + 0.2 * k, 1.0 + 0.2 * k))]
        blink = [(("oeil",), scale((18, 17), 1.0, 0.3))]
        idle = [F(), F(moves=breathe(1.02, 0.98)), F(moves=breathe(1.04, 0.96), coeur=1), F(moves=breathe(1.02, 0.98)), F(moves=blink), F()]
        mouth = {"bouche": "#1a1630"}
        tele = [F(moves=breathe(1.04, 0.98) + cheeks(1), coeur=1), F(moves=breathe(1.08, 0.98) + cheeks(2), coeur=1),
                F(moves=breathe(1.12, 0.96) + cheeks(3), coeur=2), F(dx=tremble(3, 4), moves=breathe(1.12, 0.96) + cheeks(3), coeur=2)]
        o = [(("bouche",), scale((18, 20), 0.7, 2.5))]
        attack = [F(moves=breathe(0.96, 1.04) + o, coeur=2, cols=mouth, add=souffle(1)),
                  F(moves=breathe(0.94, 1.05) + o, coeur=2, cols=mouth, add=souffle(2)),
                  F(moves=breathe(0.96, 1.03) + o, coeur=1, cols=mouth, add=souffle(1))]
        recover = [F(moves=breathe(0.98, 1.01)), F(moves=breathe(1.01, 0.99))]
        hurt = [F(dx=-2, coeur="h", moves=breathe(1.05, 0.94), add=miettes(PALE, [(5, 10), (31, 14)])), F(dx=-1, moves=breathe(1.02, 0.98))]
        dull = {"corps": "#b4b0ec", "aiguilles": "#8e9cc8", "joue": "#8a84d0", "pied": "#5e58a8"}
        melt = lambda k: [(BODY + ("pied",), scale(FEET, 1.0 + 0.08 * k, 1.0 - 0.18 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=melt(1)), F(coeur=-2, cols=dull, moves=melt(2)),
                 F(coeur=-2, cols=dull, moves=melt(3), keep={"aiguilles": 0.4}), F(coeur=-2, cols=dull, moves=melt(4), keep={"*": 0.4}),
                 self.vide(poussiere(PALE, [(10, 28), (18, 27), (26, 28)]) + poussiere(WHITE, [(14, 26), (22, 27)]))]
        return [
            clip("idle", idle, fps=5),
            clip("telegraph", tele, durations=[0.18, 0.22, 0.24, 0.26]),
            clip("attack", attack, durations=[0.15, 0.2, 0.15], loop=True),
            clip("recover", recover, durations=[0.3, 0.4]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.3]),
        ]


emit(Givron, __name__)
