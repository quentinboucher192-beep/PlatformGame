"""Outremonde, la Mer de nuages (2.240): Le Fileciel (72x112, box 44x52), a great black kite, one of the three bosses of the
region. A diamond of sooty cloth stretched on two spars, a red eye painted in its middle (its heart), tassels at its side corners,
a long tail of knotted rags below. Its line sweeps the room (the engine's « sweep »: the shots `fil_noir` stacked over a lane);
afterwards the line is caught in the clouds and it hangs, drooping, tail tangled (« recover », where it is exposed); it lands
on a cloud (« pose », then « roar » and its breath of soot, « special »). Drawn by the kit om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
T1 #5c6898 36,68 31,77 38,86 32,95 37,104 [queue]
P #c2408c 31,75 27,72 28,79 [noeud : 1]
P #c2408c 37,84 41,80 41,88 [noeud : 2]
P #c2408c 33,93 29,90 30,97 [noeud : 3]
T1 #8a84d0 12,34 6,42 [frange : gauche]
T1 #8a84d0 60,34 66,42 [frange : droite]
P #232846 36,8 60,34 36,68 12,34 [toile]
P #384068 36,11 57,34 36,34 [toile : pan]
P #384068 36,34 36,65 15,34 [toile : pan]
T1 #96704c 36,9 36,67 [baguette : longue]
T1 #96704c 13,34 59,34 [baguette : travers]
E #f4f2ff 27,27 45,41 [oeil : blanc]
E #6e1f52 31,29 41,39 [logement du coeur]
E #ff7cc0 32,30 40,38 [coeur]
E #ffe0f2 34,32 35,33 [point blanc]
"""

KITE = ("toile", "baguette", "oeil", "logement du coeur", "coeur", "point blanc", "frange")
TAIL = ("queue", "noeud")
TOP, MID, FOOT = (36, 8), (36, 34), (36, 68)


class Fileciel(Bete):
    ID = "fileciel"
    REGION = "nuages"
    W, H = 72, 112
    BOX = (14, 20, 58, 72)                 # x 14..58, y 20..72: pivot [36, 72]; its tail hangs below
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = MID

    def rangees(self):
        F = self.f
        wave = lambda d: [(TAIL, along(FOOT, (36, 106), d, 0, 1.3))]  # noqa: E731
        lean = lambda d: [(TAIL, along(FOOT, (36, 106), d, -abs(d) * 0.4, 1.0))]  # noqa: E731
        idle = [F(moves=wave(w), tilt=t, dy=dy) for w, t, dy in ((0, 0, 0), (3, 2, 1), (5, 4, 1), (3, 2, 0), (-3, -2, -1), (-5, -4, -1))]
        glide = [F(moves=lean(-6 + w), tilt=10, dy=dy) for w, dy in ((0, 0), (3, 1), (5, 1), (2, 0))]
        tele = [F(moves=wave(-2), tilt=-6, coeur=1), F(moves=wave(-4), tilt=-10, coeur=1), F(moves=wave(-6), tilt=-12, coeur=2),
                F(moves=wave(-6), tilt=-12, coeur=2, dx=tremble(3, 4))]
        attack = [F(moves=lean(-8), tilt=14, coeur=2), F(moves=lean(-6), tilt=10, coeur=1), F(moves=wave(0), tilt=4)]
        line = lambda y: [Tm(1, "#232846", [(36, 68), (36 + 14, y)], "fil")]  # noqa: E731
        tele_fil = [F(moves=wave(-3), tilt=-8, coeur=1, add=line(80)), F(moves=wave(-5), tilt=-14, coeur=1, add=line(84)),
                    F(moves=wave(-6), tilt=-18, coeur=2, add=line(88)), F(moves=wave(-6), tilt=-18, coeur=2, add=line(88), dx=tremble(3, 4))]
        fil = [F(moves=lean(-10), tilt=18, coeur=2, add=line(96)), F(moves=lean(-8), tilt=22, coeur=1, add=line(100)),
               F(moves=lean(-4), tilt=12, coeur=1, add=line(92))]
        # caught: the line snagged, it droops on one side, its tail tangled up under it
        tangle = lambda k: [(TAIL, chain(toward(FOOT, 0.35 * k), move(4 * k, 0)))]  # noqa: E731
        recover = [F(moves=tangle(1.0), tilt=26, dy=3, add=line(90)), F(moves=tangle(1.0), tilt=30, dy=4, add=line(92)),
                   F(moves=tangle(0.8), tilt=28, dy=3, add=line(91))]
        pose = [F(moves=wave(-2), tilt=4, dy=1), F(moves=wave(2), tilt=0, dy=2), F(moves=wave(0), tilt=0, dy=2)]
        roar = [F(moves=tangle(0.4), tilt=0, dy=3, coeur=1), F(moves=tangle(0.4), tilt=0, dy=2, coeur=2)]
        soot = lambda r: etincelles("#5c6898", (52, 66), r, 6)  # noqa: E731
        special = [F(moves=tangle(0.4), tilt=-6, dy=2, coeur=2, add=soot(6)), F(moves=tangle(0.4), tilt=-4, dy=2, coeur=1, add=soot(10)),
                   F(moves=tangle(0.4), tilt=-2, dy=2, coeur=1, add=soot(13))]
        pique = [F(moves=lean(-12), tilt=40, coeur=2), F(moves=lean(-12), tilt=44, coeur=2)]
        hurt = [F(dx=-2, coeur="h", tilt=-8, moves=wave(4)), F(dx=-1, tilt=-3, moves=wave(2))]
        dull = {"toile": "#1a1630", "toile : pan": "#232846", "baguette": "#4a3228", "noeud": "#6e1f52", "frange": "#5e58a8"}
        death = [F(dx=-2, coeur="h", tilt=-10), F(coeur=-1, cols=dull, tilt=20, dy=3, moves=tangle(0.6)),
                 F(coeur=-2, cols=dull, tilt=45, dy=8, moves=tangle(1.0)), F(coeur=-2, cols=dull, tilt=70, dy=14, moves=tangle(1.0), keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, tilt=85, dy=20, moves=tangle(1.0), keep={"*": 0.3}),
                 self.vide(poussiere("#384068", [(28, 96), (36, 100), (44, 96)]) + poussiere("#c2408c", [(36, 94)]))]
        return [
            clip("idle", idle, fps=6),
            clip("move", glide, fps=7),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.2, 0.2]),
            clip("attack", attack, durations=[0.1, 0.14, 0.18]),
            clip("telegraph_fil", tele_fil, durations=[0.14, 0.16, 0.2, 0.2]),
            clip("fil", fil, durations=[0.08, 0.12, 0.2], events=[(0, "fire")]),
            clip("recover", recover, fps=4, loop=True),
            clip("pose", pose, durations=[0.1, 0.12, 0.2]),
            clip("roar", roar, durations=[0.12, 0.2]),
            clip("special", special, durations=[0.12, 0.14, 0.3]),
            clip("pique", pique, fps=10, loop=True),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.18]),
        ]


emit(Fileciel, __name__)
