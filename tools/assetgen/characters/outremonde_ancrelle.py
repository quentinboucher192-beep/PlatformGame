"""Outremonde, le Ciel des épaves: L'Ancrelle (44x43, box 26x30), a living anchor that waddles on its crown: an iron shank under a
stock of bleached wood, a ring at the top and the end of its broken chain hanging behind, its two arms raised like fists with their
flukes. One dark eye on the shank; its heart, a wisp, in the crown. Around it the deck itself slides towards it (an aura that pulls,
« pullAura » > 0): near an edge, walk away from it. It hops and drops its crown on the deck (a slam: a wave along the ground).
Drawn by the kit om_kit_ciel."""
from om_kit_ciel import *  # noqa: F401,F403

DESSIN = """
T2 #343a48 18,5 12,7 8,11 6,17 6,23 [chaîne]
E #525a6a 11,6 13,8 [chaîne : maillon]
E #525a6a 6,14 8,16 [chaîne : maillon]
E #7e8898 16,1 24,8 [anneau]
E #1e2230 18,3 22,6 [anneau : jour]
P #525a6a 18,8 22,8 22,33 18,33 [verge]
T1 #b4bcc8 19,9 19,32 [verge : reflet]
P #86694c 9,10 31,10 31,13 9,13 [jas]
T1 #b89a72 10,11 30,11 [jas : reflet]
E #b88a3a 7,9 10,14 [jas : embout gauche]
E #b88a3a 30,9 33,14 [jas : embout droit]
P #525a6a 20,39 13,37 8,33 5,27 4,22 7,22 9,28 13,32 18,34 22,34 27,32 31,28 33,22 36,22 35,27 32,33 27,37 [bras]
T1 #7e8898 9,31 13,34 [bras : reflet]
P #7e8898 1,22 4,16 7,20 8,24 4,25 [patte : gauche]
P #7e8898 39,22 36,16 33,20 32,24 36,25 [patte : droite]
E #e6d6b8 30,30 31,31 [bernacle]
E #e6d6b8 7,26 8,27 [bernacle]
E #10141c 19,17 21,20 [oeil]
E #9ff2e0 20,17 20,17 [oeil : lueur]
E #174a56 16,32 24,39 [logement du coeur]
E #5ff0d8 17,33 23,38 [coeur]
E #e4fff8 18,34 19,34 [point blanc]
"""

ARMS = ("bras", "patte", "bernacle")
LEFT, RIGHT = ("patte : gauche",), ("patte : droite",)


class Ancrelle(Bete):
    ID = "ancrelle"
    REGION = "ciel"
    W, H = 44, 43
    SHIFT = (2, 3)                         # the drawing moved in its frame: its flukes and ring keep their outline
    BOX = (9, 13, 35, 43)                  # x 9..35, y 13..43: pivot [22, 43]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        lift = lambda k: [(LEFT, move(0, -k)), (RIGHT, move(0, -k))]  # noqa: E731
        swing = lambda d: [(("chaîne",), turn((18, 5), d))]  # noqa: E731
        idle = [F(), F(moves=swing(4)), F(moves=swing(6) + lift(1)), F(moves=swing(4) + lift(1)), F(moves=swing(0))]
        move_ = [F(tilt=-6, moves=swing(-6)), F(tilt=-3, dy=-1, moves=swing(-2)), F(tilt=0, dy=-2, moves=swing(4)),
                 F(tilt=6, moves=swing(8)), F(tilt=3, dy=-1, moves=swing(2)), F(tilt=0, dy=-2, moves=swing(-4))]
        tele = [F(dy=-1, moves=lift(2), coeur=1), F(dy=-2, moves=lift(3), coeur=1), F(dy=-3, moves=lift(4) + swing(-10), coeur=2),
                F(dy=-3, dx=tremble(3, 4), moves=lift(4) + swing(-12), coeur=2)]
        dust = lambda k: [Em("#c4b49a", 6 - 3 * k, 38 - k, 8 - 3 * k, 39 - k, "poussière"),  # noqa: E731
                          Em("#c4b49a", 32 + 3 * k, 38 - k, 34 + 3 * k, 39 - k, "poussière")]
        attack = [F(moves=lift(-1), coeur=2, add=dust(0)), F(dy=1, moves=lift(-2), coeur=1, add=dust(1)), F(moves=lift(-1), add=dust(2))]
        recover = [F(moves=lift(-1)), F()]
        hurt = [F(dx=-2, coeur="h", add=miettes("#7e8898", [(4, 8), (35, 10)])), F(dx=-1)]
        dull = {"verge": "#343a48", "bras": "#343a48", "patte": "#525a6a", "jas": "#5a4434", "anneau": "#525a6a"}
        fall = lambda k: [(tuple(m.label for m in self.MARKS), turn((20, 39), -12 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=fall(1)), F(coeur=-2, cols=dull, moves=fall(2)),
                 F(coeur=-2, cols=dull, moves=fall(3), dy=1), F(coeur=-2, cols=dull, moves=fall(4), dy=1, keep={"*": 0.5}),
                 self.vide([eclat("#525a6a", (9, 39)), eclat("#86694c", (20, 39), 0.3), eclat("#343a48", (29, 39), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.2, 0.24]),
            clip("attack", attack, durations=[0.08, 0.12, 0.16]),
            clip("recover", recover, durations=[0.2, 0.24]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.18, 0.3]),
        ]


emit(Ancrelle, __name__)
