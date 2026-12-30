"""Outremonde, le Cœur de l'Outremonde: La Redite (20x28, box 10x22), what the Heart remembers of Nova: a slender figure wound of
violet and white threads round nothing, a knot for a head, two strands for legs, the orchid heart hung in the hollow of its chest.
It walks Nova's own path a moment behind her (the engine's « shadow »): its body is only the outline of the threads, the room
shows through. Drawn by the kit om_kit_coeur."""
from om_kit_coeur import *  # noqa: F401,F403

DESSIN = """
T1 #b48aff 8,17 7,25 [jambe : arrière]
T1 #f6f0ff 12,17 13,25 [jambe : avant]
P #2e1c3a 6,9 14,9 13,18 7,18 [buste]
EFFACE (transparent) P 8,11 12,11 11,16 9,16 [creux]
T1 #b48aff 6,9 9,18 [fil : violet]
T1 #f6f0ff 14,9 11,18 [fil : blanc]
E #4a3058 7,2 13,8 [tête]
E #6e4e80 8,3 10,5 [tête : reflet]
E #1a1024 8,11 12,15 [logement du coeur]
E #e070ff 9,12 11,14 [coeur]
E #fbe8ff 9,12 9,12 [point blanc]
T1 #b48aff 12,3 15,1 [crête : violet]
T1 #f6f0ff 8,3 6,1 [crête : blanc]
"""

BODY = ("buste", "fil", "tête", "logement du coeur", "coeur", "point blanc", "crête")


class Redite(Bete):
    ID = "redite"
    REGION = "coeur"
    W, H = 20, 28
    SHIFT = (0, 2)                          # the drawing moved down: its frayed ends keep their outline
    BOX = (5, 5, 15, 27)                    # x 5..15, y 5..27: pivot [10, 27]
    MARKS = lis(DESSIN)
    COEUR = HEART_LABELS
    CRETE = {"crête : violet": [(12, 3), (16, 1)], "crête : blanc": [(8, 3), (4, 1)]}

    def rangees(self):
        F = self.f
        stride = lambda a: [(("jambe : arrière",), turn((8, 17), a)), (("jambe : avant",), turn((12, 17), -a))]  # noqa: E731
        sway = lambda k: [(BODY, move(0, k))]  # noqa: E731
        idle = [F(moves=sway(0), coeur=1 if k == 1 else 0) if k % 3 else F(moves=sway(1 if k == 3 else 0)) for k in range(6)]
        move_ = [F(dy=d, tilt=6, moves=stride(a)) for d, a in ((0, 25), (-1, 12), (0, -25), (-1, -12))]
        tele = [F(crete=0.5, coeur=1), F(crete=1, coeur=1), F(crete=1, coeur=2), F(crete=1, coeur=2, dx=tremble(3, 4))]
        attack = [F(dx=2, tilt=10, coeur=2, crete=1, moves=stride(25)), F(dx=1, tilt=6, coeur=1, moves=stride(12)), F()]
        hurt = [F(dx=-2, coeur="h"), F(dx=-1)]
        unwind = lambda k: [(("fil",), turn((10, 18), 15 * k)), (("jambe",), move(0, k)), (("tête",), move(0, 2 * k))]  # noqa: E731
        death = [F(coeur="h"), F(coeur=-1, moves=unwind(1)), F(coeur=-2, moves=unwind(2), keep={"*": 0.7}),
                 F(coeur=-2, moves=unwind(3), keep={"*": 0.4}),
                 self.vide([Tm(1, "#b48aff", [(5, 25), (10, 24)], "fil"), Tm(1, "#f6f0ff", [(11, 25), (15, 24)], "fil")])]
        return [
            clip("idle", idle, durations=[0.25, 0.1, 0.15, 0.25, 0.15, 0.3]),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.1, 0.1, 0.12, 0.12]),
            clip("attack", attack, durations=[0.08, 0.12, 0.12]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Redite, __name__)
