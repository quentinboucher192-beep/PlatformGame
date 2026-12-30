"""Outremonde, le Ciel des épaves: La Voilure (40x36, box 22x22), a torn sail that flies on its own yard: a square of canvas sewn
in three cloths, its bottom in rags, two dark eyes and a patch in its middle where its heart, a wisp, shows through; two loose ropes
trail from its corners. It breathes in (the sail hollows), then billows and throws a gust that pushes Nova back (« gust »): on the
decks of the wrecks, that is towards the void. Drawn by the kit om_kit_ciel."""
from om_kit_ciel import *  # noqa: F401,F403

DESSIN = """
T1 #b89a72 10,24 7,31 8,34 [cordage : gauche]
T1 #b89a72 31,22 34,29 33,33 [cordage : droit]
P #e8dcc4 9,8 31,8 33,19 31,27 27,24 23,29 19,25 14,28 10,23 7,16 [voile]
P #c4b49a 9,8 13,8 11,17 10,23 7,16 [voile : ombre]
T1 #c4b49a 16,9 15,26 [voile : couture gauche]
T1 #c4b49a 24,9 25,25 [voile : couture droite]
T1 #fbf6ea 26,10 29,18 [voile : reflet]
E #10141c 14,12 16,15 [oeil : gauche]
E #10141c 23,12 25,15 [oeil : droit]
E #5ff0d8 15,13 15,13 [oeil : lueur gauche]
E #5ff0d8 24,13 24,13 [oeil : lueur droite]
P #94846e 16,17 23,17 23,23 16,23 [rapiéçage]
E #174a56 17,18 22,23 [logement du coeur]
E #5ff0d8 18,19 21,22 [coeur]
E #e4fff8 18,19 18,19 [point blanc]
T2 #86694c 5,7 35,6 [vergue]
E #b88a3a 4,5 6,8 [vergue : embout gauche]
E #b88a3a 34,4 36,7 [vergue : embout droit]
"""

SAILS = ("voile", "oeil", "rapiéçage", "logement du coeur", "coeur", "point blanc")
ROPES = ("cordage",)
TOP = (20, 7)


def wind(k):
    """The gust: three strokes of air in front of it, farther each frame."""
    return [Tm(1, "#fbf6ea", [(34 + k, 12), (37 + k, 12)], "vent", bare=True),
            Tm(1, "#e8dcc4", [(33 + k, 17), (37 + k, 17)], "vent", bare=True),
            Tm(1, "#fbf6ea", [(34 + k, 22), (37 + k, 22)], "vent", bare=True)]


class Voilure(Bete):
    ID = "voilure"
    REGION = "ciel"
    W, H = 40, 36
    BOX = (9, 7, 31, 29)                   # x 9..31, y 7..29: pivot [20, 29]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (20, 18)

    def rangees(self):
        F = self.f
        belly = lambda sx, sy=1.0: [(SAILS, scale(TOP, sx, sy))]  # noqa: E731
        ropes = lambda d: [(("cordage : gauche",), turn((10, 24), d)), (("cordage : droit",), turn((31, 22), d))]  # noqa: E731
        ripple = ((0, 0, 1.0), (-1, 8, 1.02), (-1, 12, 1.04), (0, 8, 1.02), (1, 0, 1.0), (1, -8, 0.98), (0, -12, 0.97), (0, -8, 0.98))
        idle = [F(dy=dy, moves=belly(s) + ropes(r)) for dy, r, s in ripple]
        move_ = [F(dy=dy, tilt=6, moves=belly(s, 0.98) + ropes(r - 10)) for dy, r, s in ripple[::2]]
        tele = [F(moves=belly(0.94, 0.98) + ropes(10), coeur=1), F(moves=belly(0.86, 0.96) + ropes(16), coeur=1),
                F(moves=belly(0.8, 0.95) + ropes(20), coeur=2), F(dx=tremble(3, 4), moves=belly(0.78, 0.95) + ropes(22), coeur=2)]
        attack = [F(moves=belly(1.12, 1.03) + ropes(-20), coeur=2, add=wind(0)),
                  F(moves=belly(1.16, 1.04) + ropes(-26), coeur=2, add=wind(1)),
                  F(moves=belly(1.12, 1.03) + ropes(-22), coeur=1, add=wind(2))]
        recover = [F(moves=belly(1.04) + ropes(-8)), F(moves=belly(1.0))]
        hurt = [F(dx=-2, coeur="h", moves=belly(0.94), add=miettes("#e8dcc4", [(5, 14), (35, 20)])), F(dx=-1, moves=belly(0.98))]
        dull = {"voile": "#c4b49a", "voile : ombre": "#94846e", "vergue": "#5a4434"}
        slump = lambda k: [(SAILS, scale(TOP, 1.0 - 0.1 * k, 1.0 + 0.1 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, tilt=-10, moves=slump(1)),
                 F(coeur=-2, cols=dull, tilt=-25, dy=2, moves=slump(2)), F(coeur=-2, cols=dull, tilt=-40, dy=4, moves=slump(3), keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, tilt=-55, dy=6, moves=slump(3), keep={"*": 0.3}),
                 self.vide(brume("#e8dcc4", [(12, 30), (20, 32), (27, 30)]) + brume("#9ff2e0", [(19, 27)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.14, 0.18, 0.2, 0.24]),
            clip("attack", attack, durations=[0.14, 0.18, 0.2], loop=True),
            clip("recover", recover, durations=[0.18, 0.22]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.3]),
        ]


emit(Voilure, __name__)
