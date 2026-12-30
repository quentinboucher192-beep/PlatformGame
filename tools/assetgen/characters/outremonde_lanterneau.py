"""Outremonde, le Ciel des épaves: Le Lanterneau (24x34, box 12x16), a ship's lantern that floats off its hook: a brass cage with a
pointed cap and a ring, four panes of sea-green glass, a little flame inside with two dark eyes (its heart, the wisp), and a
trailing wisp under its base. By turns it is no longer quite there (« phase »: blows go through it); it spits a will-o'-the-wisp
that follows Nova slowly. Drawn by the kit om_kit_ciel."""
from om_kit_ciel import *  # noqa: F401,F403

DESSIN = """
P #2a8a88 10,24 12,30 14,24 [flammèche]
T1 #9ff2e0 12,25 12,28 [flammèche : reflet]
E #b88a3a 10,1 14,5 [anneau]
E #1e2230 11,2 13,4 [anneau : jour]
P #b88a3a 6,9 12,5 18,9 [chapeau]
T1 #fff0b8 9,8 12,6 [chapeau : reflet]
P #7a5626 6,9 18,9 18,22 6,22 [cage]
P #9ff2e0 7,10 17,10 17,21 7,21 [verre]
T1 #e4fff8 8,11 8,15 [verre : reflet]
E #174a56 9,12 15,20 [logement du coeur]
E #5ff0d8 10,13 14,19 [coeur]
E #e4fff8 10,13 11,14 [point blanc]
E #10141c 11,16 11,17 [oeil : gauche]
E #10141c 13,16 13,17 [oeil : droit]
T1 #b88a3a 6,10 6,21 [barreau : gauche]
T1 #b88a3a 18,10 18,21 [barreau : droit]
P #b88a3a 5,22 19,22 17,25 7,25 [socle]
T1 #7a5626 7,24 17,24 [socle : ombre]
"""

CAGE = ("anneau", "chapeau", "cage", "verre", "logement du coeur", "coeur", "point blanc", "oeil", "barreau", "socle")


def follet(k):
    """The wisp it spits: a small flame leaving its glass, upward and forward."""
    return [Em("#5ff0d8", 18 + 2 * k, 12 - k, 20 + 2 * k, 14 - k, "follet"), Em("#e4fff8", 19 + 2 * k, 12 - k, 19 + 2 * k, 12 - k, "follet")]


class Lanterneau(Bete):
    ID = "lanterneau"
    REGION = "ciel"
    W, H = 24, 34
    SHIFT = (0, 2)                         # the drawing moved in its frame: its ring keeps its outline
    BOX = (6, 12, 18, 28)                  # x 6..18, y 12..28: pivot [12, 28]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (12, 3)

    def rangees(self):
        F = self.f
        flick = lambda d: [(("flammèche",), turn((12, 24), d))]  # noqa: E731
        idle = [F(tilt=t, moves=flick(-t * 2)) for t in (0, 4, 7, 4, 0, -4, -7, -4)]
        move_ = [F(tilt=t, dy=dy, moves=flick(-t * 2)) for t, dy in ((8, 0), (10, -1), (8, -1), (6, 0), (8, 1), (10, 0))]
        tele = [F(coeur=1), F(coeur=1, cols={"verre": "#e4fff8"}), F(coeur=2, cols={"verre": "#e4fff8"}),
                F(dx=tremble(3, 4), coeur=2, cols={"verre": "#e4fff8"})]
        attack = [F(tilt=-6, coeur=2, add=follet(0)), F(tilt=-4, coeur=1, add=follet(1)), F(tilt=-2)]
        recover = [F(tilt=2), F()]
        hurt = [F(dx=-2, coeur="h", tilt=-10, add=miettes("#9ff2e0", [(3, 10), (21, 14)])), F(dx=-1, tilt=-4)]
        dull = {"verre": "#2a8a88", "cage": "#45301a", "chapeau": "#7a5626", "socle": "#7a5626", "barreau": "#7a5626",
                "flammèche": "#174a56"}
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, tilt=20), F(coeur=-2, cols=dull, tilt=40, dy=2),
                 F(coeur=-2, cols=dull, tilt=60, dy=4, keep={"*": 0.6}), F(coeur=-2, cols=dull, tilt=80, dy=6, keep={"*": 0.3}),
                 self.vide([eclat("#b88a3a", (9, 30)), eclat("#9ff2e0", (15, 30), -0.3)])]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.2]),
            clip("attack", attack, durations=[0.1, 0.12, 0.16]),
            clip("recover", recover, durations=[0.16, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.3]),
        ]


emit(Lanterneau, __name__)
