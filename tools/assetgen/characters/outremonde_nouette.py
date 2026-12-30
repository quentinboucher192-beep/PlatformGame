"""Outremonde, le Cœur de l'Outremonde: La Nouette (24x20, box 12x13), a small knot of three threads (gold, blue, turquoise) tied
round a pebble of the stone of flesh, trotting on three loose ends; its orchid heart shows through the knot. Le Cœur lui-même
ties them out of his own threads. Drawn by the kit om_kit_coeur."""
from om_kit_coeur import *  # noqa: F401,F403

DESSIN = """
T1 #b48aff 9,14 7,19 [patte : arrière]
T1 #ffd86a 12,15 12,19 [patte : milieu]
T1 #3fe0d0 15,14 17,19 [patte : avant]
E #4a3058 6,6 18,16 [corps]
E #74365e 7,12 17,16 [corps : couture]
E #6e4e80 8,7 12,10 [corps : reflet]
E #2e1c3a 10,10 14,14 [logement du coeur]
E #e070ff 11,11 13,13 [coeur]
E #fbe8ff 11,11 11,11 [point blanc]
T1 #ffd86a 10,6 9,3 [crête : or]
T1 #6fb4ff 13,6 15,3 [crête : bleu]
"""

FEET = (12, 19)
BODY = ("corps", "logement du coeur", "coeur", "point blanc", "tresse", "crête")
LEGS = ("patte",)


class Nouette(Bete):
    ID = "nouette"
    REGION = "coeur"
    W, H = 24, 20
    BOX = (6, 6, 18, 19)                    # x 6..18, y 6..19: pivot [12, 19]
    MARKS = lis(DESSIN) + fils((6, 9), (18, 9), ("or", "bleu", "turquoise"), waves=2)
    COEUR = HEART_LABELS
    CRETE = {"crête : or": [(10, 6), (8, 2)], "crête : bleu": [(13, 6), (16, 2)]}

    def rangees(self):
        F = self.f
        beat = lambda k: [(BODY, scale((12, 16), battement(k), 2.0 - battement(k)))]  # noqa: E731
        idle = [F(moves=beat(k), coeur=1 if k == 1 else 0) for k in range(6)]
        step = lambda a: [(("patte : arrière",), turn((9, 14), a)), (("patte : avant",), turn((15, 14), -a)),  # noqa: E731
                          (("patte : milieu",), turn((12, 15), a / 2))]
        walk = [F(dy=d, moves=step(a)) for d, a in ((0, 20), (-1, 10), (0, -20), (0, -10), (-1, 15), (0, 0))]
        tele = [F(crete=0.5, coeur=1, moves=beat(1)), F(crete=1, coeur=1, dx=-1), F(crete=1, coeur=2, dx=-1),
                F(crete=1, coeur=2, dx=tremble(3, 4) - 1)]
        loop = [Tm(1, "#ffd86a", [(18, 10), (21, 9), (23, 11), (21, 13), (19, 11)], "boucle")]
        attack = [F(dx=1, coeur=2, crete=1, add=loop), F(dx=2, coeur=1, crete=0.5, add=loop), F(dx=1)]
        hurt = [F(dx=-2, coeur="h", moves=beat(1)), F(dx=-1)]
        loose = lambda k: [(("tresse",), move(0, k)), (LEGS, move(0, k // 2)), (("crête",), turn((12, 6), 30 * k))]  # noqa: E731
        half = lambda k: [Moitie((12, 0), (12, 20), -8 * k, -1, about=(12, 19), dy=k), Moitie((12, 0), (12, 20), 8 * k, about=(12, 19), dy=k)]  # noqa: E731
        death = [F(dx=-2, coeur="h"), F(coeur=-1, moves=loose(1)), F(coeur=-2, moves=loose(2), cut=half(1)),
                 F(coeur=-2, moves=loose(3), cut=half(2), keep={"*": 0.6}),
                 self.vide(poussiere("#4a3058", [(8, 19), (14, 19)]) + [Tm(1, "#ffd86a", [(9, 18), (13, 18)], "fil"),
                                                                        Tm(1, "#6fb4ff", [(15, 18), (18, 17)], "fil")])]
        return [
            clip("idle", idle, durations=[0.2, 0.1, 0.12, 0.1, 0.2, 0.3]),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.12, 0.12]),
            clip("attack", attack, durations=[0.06, 0.12, 0.12]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.3]),
        ]


emit(Nouette, __name__)
