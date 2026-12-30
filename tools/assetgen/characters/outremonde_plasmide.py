"""Outremonde, les Cavernes de cristal: La Plasmide (34x34, box 20x20), a bubble of plasma floating among the crystals: a pink skin,
a deeper pink inside, a burning white core (its heart), three small quartz shards caught in it that turn round the core. Round, the
one creature of the caves without facets: it is plasma. It draws Nova slowly to its burning core (the engine's « pullAura ») and
pushes a ring of plasma out. Drawn by the kit om_kit_cristal."""
from om_kit_cristal import *  # noqa: F401,F403

DESSIN = """
E #a8288c 6,6 26,26 [peau]
E #ff9be6 8,8 24,24 [peau : chair]
E #fff0fb 9,10 13,13 [peau : reflet]
P #9ef0f6 8,17 10,15 11,18 [éclat : un]
P #9ef0f6 20,9 22,8 22,11 [éclat : deux]
P #e6fcff 21,21 23,20 23,23 [éclat : trois]
E #101428 17,13 18,14 [oeil : gauche]
E #101428 21,13 22,14 [oeil : droit]
E #a8288c 13,15 19,21 [logement du coeur]
E #f24fc8 14,16 18,20 [coeur]
E #fff0fb 14,16 14,16 [point blanc]
"""

MID = (16, 16)
SHARDS = ("éclat",)
PINK, WHITE, PALE = "#ff9be6", "#fff0fb", "#9ef0f6"


def anneau(r):
    """Its ring of plasma, going out (the engine draws the wave itself; this is the push of it on the skin)."""
    return etincelles(WHITE, MID, r, n=8, bare=True)


class Plasmide(Cristal):
    ID = "plasmide"
    W, H = 34, 34
    SHIFT = (1, 1)
    BOX = (7, 7, 27, 27)                   # x 7..27, y 7..27: pivot [17, 27]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = MID

    def rangees(self):
        F = self.f
        spin = lambda a: [(SHARDS, turn(MID, a))]  # noqa: E731
        swell = lambda k: [(("peau",), scale(MID, k, k))]  # noqa: E731
        idle = [F(moves=spin(30 * i) + swell(1.0 + 0.03 * (i % 2)), coeur=1 if i == 3 else 0) for i in range(6)]
        move_ = [F(dy=(0, -1, -1, 0, 1, 1)[i], moves=spin(45 * i)) for i in range(6)]
        tele = [F(moves=spin(20) + swell(0.94), coeur=1), F(moves=spin(60) + swell(0.9), coeur=1),
                F(moves=spin(120) + swell(0.86), coeur=2), F(dx=tremble(3, 4), moves=spin(180) + swell(0.86), coeur=2)]
        attack = [F(moves=spin(200) + swell(1.1), coeur=2, add=anneau(13)), F(moves=spin(240) + swell(1.06), coeur=1, add=anneau(15)),
                  F(moves=spin(270))]
        hurt = [F(dx=-2, coeur="h", moves=swell(0.92), add=eclats([PINK, WHITE], [(4, 10), (28, 8)])), F(dx=-1)]
        dull = {"peau : chair": "#a8288c", "peau : reflet": "#ff9be6"}
        death = [F(dx=-1, coeur="h", moves=swell(1.1)), F(coeur=-1, cols=dull, moves=swell(1.14), add=anneau(14)),
                 F(coeur=-2, cols=dull, moves=swell(1.18), keep={"*": 0.5}, add=anneau(15)),
                 self.vide([facette(PALE, 10, 31), facette(PALE, 22, 31, 0)] + eclats([PINK], [(15, 30)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.2, 0.22, 0.24, 0.24]),
            clip("attack", attack, durations=[0.3, 0.4, 0.4], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.08, 0.12, 0.14, 0.3], loop=False),
        ]


emit(Plasmide, __name__)
