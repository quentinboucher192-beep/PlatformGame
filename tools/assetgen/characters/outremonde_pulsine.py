"""Outremonde, le Cœur de l'Outremonde: La Pulsine (36x32, box 24x22), a heart-chamber of the stone of flesh walking on two short
pillars: two round lobes on top (the flesh shows between them), a braid of four threads for a belt, the orchid heart in a deep
chamber in front, and the frayed ends of its threads on its back. It beats twice and the ground beats with it (« Double
battement »: two waves along the ground, one after the other). Drawn by the kit om_kit_coeur."""
from om_kit_coeur import *  # noqa: F401,F403

DESSIN = """
P #2e1c3a 10,27 9,31 15,31 15,27 [pilier : arrière]
P #4a3058 21,27 21,31 27,31 26,27 [pilier : avant]
E #4a3058 6,11 30,29 [corps]
E #74365e 9,22 27,29 [corps : couture]
E #6e4e80 9,6 19,16 [lobe : gauche]
E #6e4e80 17,5 28,15 [lobe : droit]
E #9a7aa8 11,7 15,10 [lobe : reflet]
E #ac5c88 16,11 20,15 [chair]
E #1a1024 14,17 23,26 [logement du coeur]
E #e070ff 16,19 21,24 [coeur]
E #fbe8ff 17,20 17,20 [point blanc]
T1 #9cf04a 8,13 5,10 4,6 [crête : vert]
T1 #ff8a7a 9,11 7,7 7,4 [crête : corail]
"""

FEET = (18, 31)
BODY = ("corps", "lobe", "chair", "logement du coeur", "coeur", "point blanc", "tresse", "crête")
PILLARS = ("pilier",)


def onde(k, side):
    """The wave a beat sends along the ground: two arcs of dust running out from its feet."""
    x = 18 + side * (12 + 3 * k)
    return [Tm(1, "#dc94b4", [(x, 31), (x + side, 29), (x + 2 * side, 31)], "onde", bare=True)]


class Pulsine(Bete):
    ID = "pulsine"
    REGION = "coeur"
    W, H = 36, 32
    BOX = (6, 9, 30, 31)                    # x 6..30, y 9..31: pivot [18, 31]
    MARKS = lis(DESSIN) + fils((7, 20), (29, 20), ("vert", "corail", "soleil", "violet"), waves=3)
    COEUR = HEART_LABELS
    CRETE = {"crête : vert": [(8, 13), (4, 8), (2, 3)], "crête : corail": [(9, 11), (8, 6), (9, 2)]}

    def rangees(self):
        F = self.f
        beat = lambda s: [(BODY, scale((18, 29), s, 2.0 - s))]  # noqa: E731
        idle = [F(moves=beat(battement(k)), coeur=1 if k in (1, 3) else 0) for k in range(6)]
        step = lambda a, b: [(("pilier : arrière",), move(a, -abs(a))), (("pilier : avant",), move(b, -abs(b)))]  # noqa: E731
        walk = [F(dy=d, moves=step(a, b)) for d, a, b in ((0, 1, -1), (-1, 1, 0), (0, 0, 1), (0, -1, 1), (-1, 0, 1), (0, 0, 0))]
        tele = [F(crete=0.5, coeur=1, moves=beat(1.04)), F(crete=1, coeur=1, dy=-1, moves=beat(1.08)),
                F(crete=1, coeur=2, dy=-2, moves=beat(1.1)), F(crete=1, coeur=2, dy=-2, dx=tremble(3, 4), moves=beat(1.1))]
        squash = beat(0.9)
        attack = [F(coeur=2, crete=1, moves=squash, add=onde(0, 1) + onde(0, -1)),
                  F(coeur=1, crete=1, moves=beat(1.06), add=onde(1, 1) + onde(1, -1)),
                  F(coeur=2, crete=1, moves=squash, add=onde(0, 1) + onde(0, -1) + onde(2, 1) + onde(2, -1)),
                  F(coeur=1, moves=beat(1.02), add=onde(3, 1) + onde(3, -1))]
        recover = [F(moves=beat(0.97)), F(moves=beat(1.0))]
        hurt = [F(dx=-2, coeur="h", moves=beat(0.95)), F(dx=-1)]
        dull = {"lobe": "#4a3058", "corps": "#2e1c3a", "chair": "#74365e"}
        loose = lambda k: [(("tresse",), move(0, 2 * k)), (("crête",), turn((9, 12), -25 * k))]  # noqa: E731
        half = lambda k: [Moitie((18, 0), (18, 32), -7 * k, -1, about=(18, 31), dy=k), Moitie((18, 0), (18, 32), 7 * k, about=(18, 31), dy=k)]  # noqa: E731
        death = [F(dx=-2, coeur="h", add=[fente([(18, 6), (18, 27)], "#1a1024")]), F(coeur=-1, cols=dull, moves=loose(1)),
                 F(coeur=-2, cols=dull, moves=loose(2), cut=half(1)), F(coeur=-2, cols=dull, moves=loose(3), cut=half(2)),
                 F(coeur=-2, cols=dull, moves=loose(4), cut=half(3), keep={"*": 0.5}),
                 self.vide(poussiere("#4a3058", [(9, 31), (16, 31), (23, 31)]) + [Tm(1, "#9cf04a", [(11, 30), (16, 30)], "fil"),
                                                                                    Tm(1, "#ff8a7a", [(20, 30), (25, 29)], "fil")])]
        return [
            clip("idle", idle, durations=[0.25, 0.1, 0.12, 0.1, 0.25, 0.3]),
            clip("walk", walk, fps=7),
            clip("telegraph", tele, durations=[0.15, 0.2, 0.2, 0.2]),
            clip("attack", attack, durations=[0.1, 0.2, 0.1, 0.3]),
            clip("recover", recover, durations=[0.25, 0.3]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Pulsine, __name__)
