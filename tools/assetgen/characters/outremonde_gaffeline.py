"""Outremonde, le Ciel des épaves: La Gaffeline (30x36, box 14x20), a boathook that came back to life: a short shaft of bleached wood
with a brass ferrule, an iron head with a spike and a hook, and wound round its shaft a scarf of sea-green mist with two dark eyes;
its heart, a wisp, glows in the mist. It flies; it casts its hook and pulls Nova towards it (« vortex »), then jabs (« lunge »).
Drawn by the kit om_kit_ciel."""
from om_kit_ciel import *  # noqa: F401,F403

DESSIN = """
T2 #86694c 15,12 15,32 [hampe]
E #b88a3a 14,31 17,34 [hampe : virole]
P #7e8898 14,9 15,2 16,9 [pointe]
P #525a6a 13,9 17,9 17,14 13,14 [douille]
T2 #7e8898 17,10 21,10 23,13 22,17 19,18 [crochet]
P #b4bcc8 17,17 20,17 18,20 [crochet : pointe]
P #2a8a88 11,23 7,30 13,26 [brume : traîne]
P #9ff2e0 11,16 19,16 21,21 17,26 11,24 9,20 [brume]
T1 #e4fff8 11,17 12,17 [brume : reflet]
E #10141c 13,18 13,19 [oeil : gauche]
E #10141c 16,18 16,19 [oeil : droit]
E #174a56 12,20 16,24 [logement du coeur]
E #5ff0d8 13,21 15,23 [coeur]
E #e4fff8 13,21 13,21 [point blanc]
"""

HOOK = ("pointe", "douille", "crochet")
MIST = ("brume",)
ALL = ("hampe", "pointe", "douille", "crochet", "brume", "oeil", "logement du coeur", "coeur", "point blanc")


class Gaffeline(Bete):
    ID = "gaffeline"
    REGION = "ciel"
    W, H = 30, 36
    BOX = (8, 8, 22, 28)                   # x 8..22, y 8..28: pivot [15, 28]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (15, 20)

    def rangees(self):
        F = self.f
        trail = lambda d: [(("brume : traîne",), turn((11, 23), d))]  # noqa: E731
        idle = [F(dy=dy, tilt=t, moves=trail(-2 * t)) for dy, t in ((0, 0), (-1, 3), (-1, 5), (0, 3), (1, 0), (1, -3), (0, -5), (0, -3))]
        move_ = [F(dy=dy, tilt=20 + t, moves=trail(-12 - t)) for dy, t in ((0, 0), (-1, 3), (-1, 5), (0, 3), (1, 0), (0, -3))]
        tele = [F(tilt=-10, coeur=1), F(tilt=-20, coeur=1), F(tilt=-28, coeur=2), F(dx=tremble(3, 4), tilt=-30, coeur=2)]
        rope = lambda k: [Tm(1, "#b89a72", [(22, 16), (24 + 2 * k, 18), (26 + 3 * k, 19)], "corde", bare=True)]  # noqa: E731
        attack = [F(tilt=60, coeur=2, add=rope(0)), F(tilt=70, coeur=2, add=rope(1)), F(tilt=55, coeur=1)]
        recover = [F(tilt=30), F(tilt=10)]
        hurt = [F(dx=-2, coeur="h", tilt=-12, add=miettes("#9ff2e0", [(5, 12), (25, 26)])), F(dx=-1, tilt=-5)]
        dull = {"brume": "#2a8a88", "brume : traîne": "#174a56", "hampe": "#5a4434", "crochet": "#525a6a", "pointe": "#525a6a"}
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, tilt=30, dy=1), F(coeur=-2, cols=dull, tilt=60, dy=3, keep={"brume": 0.5}),
                 F(coeur=-2, cols=dull, tilt=85, dy=5, keep={"*": 0.6}), F(coeur=-2, cols=dull, tilt=95, dy=6, keep={"*": 0.3}),
                 self.vide([eclat("#86694c", (11, 35)), eclat("#7e8898", (19, 35), -0.3)] + brume("#9ff2e0", [(14, 30)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.18, 0.22]),
            clip("attack", attack, durations=[0.12, 0.16, 0.18]),
            clip("recover", recover, durations=[0.16, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.3]),
        ]


emit(Gaffeline, __name__)
