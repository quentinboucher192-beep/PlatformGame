"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Brumille (30x31, box 14x14), a ball of pink spore
mist, three pale puffs wound round a deeper core, wisps on top, a pink heart in the core. Now and then it turns intangible
(phase: the engine draws it see-through), and throws its spores in a spiral round itself (« Spirale de spores »); further
from the Seuil, on five arms. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
E #ffe0f2 6,10 16,20 [volute 1]
E #ffe0f2 14,9 24,19 [volute 2]
E #ffe0f2 8,15 22,25 [volute 3]
E #c2408c 10,12 20,22 [brume]
P #ffe0f2 13,9 12,4 15,7 18,3 17,9 [crête : volutes]
E #6e1f52 12,14 18,20 [logement du coeur]
E #ff7cc0 13,15 17,19 [coeur]
E #ffe0f2 14,16 14,16 [point blanc]
"""

PUFFS = ("volute 1", "volute 2", "volute 3")
C = (15.0, 17.0)


def sw(d):
    """The three puffs wound round the core by d degrees."""
    return [(PUFFS, turn(C, d))]


class Brumille(Bete):
    ID = "brumille"
    W, H = 30, 31
    BOX = (8, 13, 22, 27) # x 8..22, y 13..27: pivot [15, 27]
    SHIFT = (0, 3)
    CENTER = (15, 20)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : volutes": [(13, 9), (11, 1), (15, 4), (19, 1), (17, 9)]}

    def rangees(self):
        F = self.f
        idle = [F(), F(dy=-1, moves=sw(20)), F(dy=-1, coeur=1, moves=sw(40)), F(moves=sw(60))]
        move_ = [F(moves=sw(15)), F(dy=-1, moves=sw(35)), F(dy=-1, moves=sw(55)), F(moves=sw(75))]
        tight = lambda d, k: [(PUFFS, chain(turn(C, d), toward(C, k)))]  # noqa: E731
        tele = [F(moves=tight(10, 0.1), coeur=1), F(moves=tight(25, 0.18), coeur=1, crete=0.5),
                F(moves=tight(40, 0.25), coeur=2, crete=1), F(dx=-1, moves=tight(50, 0.25), coeur=2, crete=1)]
        attack = [F(moves=tight(70, -0.2), coeur=2, crete=1), F(moves=tight(95, -0.12), coeur=1, crete=1),
                  F(moves=sw(115), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, coeur="h", moves=tight(-15, -0.1)), F(dx=-1, moves=sw(-5)), F()]
        death = [F(coeur=1, moves=tight(20, -0.1)),
                 F(coeur=-1, moves=tight(40, -0.25), keep={PUFFS: 0.6}),
                 F(coeur=-2, dy=1, moves=tight(60, -0.4), keep={PUFFS + ("brume",): 0.35}, cols={"brume": "#6e1f52"}),
                 self.vide(etincelles("#ffe0f2", (15, 18), 9, n=6)),
                 self.vide(etincelles("#ff7cc0", (15, 19), 12, n=6, turn_=0.5))]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.2, 0.24]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Brumille, __name__)
