"""Outremonde, le Cœur de l'Outremonde: La Valvule (40x34, box 24x26), a valve of the Heart grown out of the floor: three thick
lips of the stone of flesh closed over the orchid heart, a braid round its foot. It opens with the beat and its pulse goes out in
a ring with one gap (« Onde du pouls », the engine's « ring »): find the gap. Drawn by the kit om_kit_coeur."""
from om_kit_coeur import *  # noqa: F401,F403

DESSIN = """
P #2e1c3a 7,33 10,25 26,25 29,33 [pied]
E #1a1024 13,14 23,26 [logement du coeur]
E #e070ff 15,16 21,24 [coeur]
E #fbe8ff 16,17 16,17 [point blanc]
P #4a3058 8,26 9,15 17,9 18,20 14,26 [lèvre : gauche]
P #6e4e80 28,26 27,15 19,9 18,20 22,26 [lèvre : droite]
P #74365e 13,27 18,21 23,27 [lèvre : basse]
P #9a7aa8 10,16 15,11 14,15 [lèvre : reflet]
T1 #6fb4ff 12,11 10,7 [crête : bleu]
T1 #f4ee78 24,11 26,7 [crête : soleil]
"""

PIVOT = (18, 26)
LEFT, RIGHT = ("lèvre : gauche", "lèvre : reflet", "crête : bleu"), ("lèvre : droite", "crête : soleil")


def anneau(r):
    """The pulse going out: a ring of flesh pink, a gap at its top."""
    import math
    pts = [(round(18 + r * math.cos(math.radians(a))), round(20 + r * 0.8 * math.sin(math.radians(a)))) for a in range(-50, 231, 20)]
    return [Tm(1, "#dc94b4", pts, "onde", bare=True)]


class Valvule(Bete):
    ID = "valvule"
    REGION = "coeur"
    W, H = 40, 34
    SHIFT = (2, 0)
    BOX = (8, 7, 32, 33)                    # x 8..32, y 7..33 (drawn 2 right): pivot [20, 33]
    MARKS = lis(DESSIN)[:1] + fils((8, 29), (28, 29), ("bleu", "soleil", "or"), waves=3) + lis(DESSIN)[1:]
    COEUR = HEART_LABELS
    CRETE = {"crête : bleu": [(12, 11), (9, 4)], "crête : soleil": [(24, 11), (27, 4)]}

    def rangees(self):
        F = self.f
        opening = lambda a: [(LEFT, turn(PIVOT, -a)), (RIGHT, turn(PIVOT, a))]  # noqa: E731
        idle = [F(moves=opening((0, 6, 0, 3, 0, 0)[k]), coeur=1 if k == 1 else 0) for k in range(6)]
        tele = [F(crete=0.5, coeur=1, moves=opening(8)), F(crete=1, coeur=1, moves=opening(14)), F(crete=1, coeur=2, moves=opening(18)),
                F(crete=1, coeur=2, dx=tremble(3, 4), moves=opening(18))]
        attack = [F(crete=1, coeur=2, moves=opening(22), add=anneau(9)), F(crete=1, coeur=1, moves=opening(16), add=anneau(13)),
                  F(crete=1, coeur=2, moves=opening(22), add=anneau(9)), F(coeur=1, moves=opening(8), add=anneau(15))]
        recover = [F(moves=opening(4)), F()]
        hurt = [F(dx=-1, coeur="h", moves=opening(-4)), F()]
        dull = {"lèvre": "#2e1c3a"}
        death = [F(coeur="h", moves=opening(10)), F(coeur=-1, cols=dull, moves=opening(30)), F(coeur=-2, cols=dull, moves=opening(50)),
                 F(coeur=-2, cols=dull, moves=opening(65), keep={"*": 0.5}),
                 self.vide(poussiere("#4a3058", [(10, 33), (18, 33), (25, 33)]) + [Tm(1, "#6fb4ff", [(9, 32), (15, 32)], "fil"),
                                                                                    Tm(1, "#f4ee78", [(21, 32), (27, 31)], "fil")])]
        return [
            clip("idle", idle, durations=[0.25, 0.1, 0.12, 0.1, 0.25, 0.3]),
            clip("telegraph", tele, durations=[0.2, 0.2, 0.25, 0.3]),
            clip("attack", attack, durations=[0.15, 0.25, 0.15, 0.35]),
            clip("recover", recover, durations=[0.25, 0.3]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Valvule, __name__)
