"""Outremonde, le Cœur de l'Outremonde: La Bobinelle (30x26, box 18x18), a spool of the stone of flesh wound thick with the braid,
on two flat cheeks that serve as wheels; the orchid heart beats in its axle. It throws itself rolling straight ahead (« Bobine
folle ») and, undone at death, its braid falls into two Nouettes (the engine's « deathSpawn »). Drawn by the kit om_kit_coeur."""
from om_kit_coeur import *  # noqa: F401,F403

DESSIN = """
E #2e1c3a 6,7 24,25 [joue : arrière]
E #4a3058 8,9 22,23 [bobine]
E #6e4e80 9,10 14,14 [bobine : reflet]
E #9a7aa8 4,8 9,25 [joue : avant]
E #6e4e80 5,10 7,22 [joue : bord]
E #1a1024 12,13 18,19 [logement du coeur]
E #e070ff 13,14 17,18 [coeur]
E #fbe8ff 14,15 14,15 [point blanc]
T1 #6fb4ff 20,9 23,5 [crête : bleu]
T1 #ffd86a 22,11 26,8 [crête : or]
"""

AXLE = (15, 16)
BODY = ("bobine", "tresse", "logement du coeur", "coeur", "point blanc")


class Bobinelle(Bete):
    ID = "bobinelle"
    REGION = "coeur"
    W, H = 30, 26
    BOX = (6, 7, 24, 25)                    # x 6..24, y 7..25: pivot [15, 25]
    MARKS = (lis(DESSIN)[:3] + fils((10, 11), (20, 11), ("bleu", "or", "corail"), waves=2)
             + fils((9, 21), (21, 21), ("corail", "bleu", "or"), waves=2) + lis(DESSIN)[3:])
    COEUR = HEART_LABELS
    CRETE = {"crête : bleu": [(20, 9), (24, 2)], "crête : or": [(22, 11), (28, 6)]}

    def rangees(self):
        F = self.f
        beat = lambda s: [(BODY, scale(AXLE, s, s))]  # noqa: E731
        spin = lambda a: [(("tresse",), turn(AXLE, a))]  # noqa: E731
        idle = [F(moves=beat(battement(k)), coeur=1 if k == 1 else 0) for k in range(6)]
        walk = [F(moves=spin(30 * k), dy=-(k % 2)) for k in range(6)]
        tele = [F(crete=0.5, coeur=1, dx=-1), F(crete=1, coeur=1, dx=-2, moves=spin(-20)), F(crete=1, coeur=2, dx=-2, moves=spin(-40)),
                F(crete=1, coeur=2, dx=tremble(3, 4) - 2, moves=spin(-60))]
        streak = [Tm(1, "#dc94b4", [(1, 12), (4, 12)], "trait", bare=True), Tm(1, "#dc94b4", [(0, 19), (3, 19)], "trait", bare=True)]
        attack = [F(coeur=2, crete=1, moves=spin(45 * k), dy=-(k % 2), add=streak) for k in range(4)]
        recover = [F(dx=-1, tilt=-8), F(tilt=-4), F()]
        hurt = [F(dx=-2, coeur="h"), F(dx=-1)]
        loose = lambda k: [(("tresse",), move(0, 2 * k)), (("crête",), turn((21, 10), 25 * k))]  # noqa: E731
        death = [F(coeur="h", moves=spin(20)), F(coeur=-1, moves=loose(1)), F(coeur=-2, moves=loose(2), tilt=-10),
                 F(coeur=-2, moves=loose(3), tilt=-20, keep={"*": 0.6}),
                 self.vide(poussiere("#4a3058", [(9, 25), (19, 25)]) + [Tm(1, "#6fb4ff", [(8, 24), (14, 24)], "fil"),
                                                                        Tm(1, "#ffd86a", [(16, 24), (22, 23)], "fil")])]
        return [
            clip("idle", idle, durations=[0.25, 0.1, 0.12, 0.1, 0.25, 0.3]),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.15, 0.15, 0.15]),
            clip("attack", attack, fps=14, loop=True),
            clip("recover", recover, durations=[0.2, 0.25, 0.3]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Bobinelle, __name__)
