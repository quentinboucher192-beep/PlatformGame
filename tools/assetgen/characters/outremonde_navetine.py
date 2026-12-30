"""Outremonde, le Cœur de l'Outremonde: La Navetine (38x20, box 22x10), a weaving shuttle of the stone of flesh, pointed at both
ends, a spool of braid lying in its open hollow and the orchid heart at its stern; a thread of gold always trails behind it. It
flies, slips through the weft of the world and comes out right behind Nova to strike (« Coup de navette », the engine's
« blink »). Drawn by the kit om_kit_coeur."""
from om_kit_coeur import *  # noqa: F401,F403

DESSIN = """
T1 #ffd86a 7,10 3,9 1,11 [traîne]
P #4a3058 7,10 14,6 26,6 33,10 26,15 14,15 [navette]
P #2e1c3a 13,9 26,9 25,12 14,12 [creux]
P #6e4e80 15,7 24,7 22,8 16,8 [navette : reflet]
E #1a1024 8,8 13,13 [logement du coeur]
E #e070ff 9,9 12,12 [coeur]
E #fbe8ff 10,9 10,9 [point blanc]
T1 #b48aff 20,6 19,3 [crête : violet]
T1 #6fb4ff 23,6 25,3 [crête : bleu]
"""

MID = (20, 10)
BODY = ("navette", "creux", "tresse", "logement du coeur", "coeur", "point blanc", "crête")


class Navetine(Bete):
    ID = "navetine"
    REGION = "coeur"
    W, H = 38, 20
    SHIFT = (2, 1)
    BOX = (11, 7, 33, 17)                   # x 11..33, y 7..17 (drawn 2 right, 1 down): pivot [22, 17]
    MARKS = lis(DESSIN)[:3] + fils((14, 10), (25, 10), ("violet", "bleu", "or"), waves=3) + lis(DESSIN)[3:]
    COEUR = HEART_LABELS
    CENTER = MID
    CRETE = {"crête : violet": [(20, 6), (18, 1)], "crête : bleu": [(23, 6), (26, 1)]}

    def rangees(self):
        F = self.f
        trail = lambda a: [(("traîne",), turn((7, 10), a))]  # noqa: E731
        idle = [F(dy=(0, -1, -1, 0, 1, 1)[k], moves=trail((0, 10, 15, 10, 0, -10)[k]), coeur=1 if k == 1 else 0) for k in range(6)]
        fly = [F(dy=(0, -1, 0, 1)[k], tilt=4, moves=trail((20, 5, -20, -5)[k])) for k in range(4)]
        tele = [F(crete=0.5, coeur=1), F(crete=1, coeur=1, keep={"*": 0.8}), F(crete=1, coeur=2, keep={"*": 0.5}),
                F(crete=1, coeur=2, keep={"*": 0.25})]
        streak = [Tm(1, "#ffd86a", [(2, 7), (6, 7)], "trait", bare=True), Tm(1, "#ffd86a", [(1, 14), (5, 14)], "trait", bare=True)]
        attack = [F(coeur=2, crete=1, dx=2, keep={"*": 0.5}, add=streak), F(coeur=2, crete=1, dx=1, add=streak), F(coeur=1)]
        recover = [F(tilt=-6), F(tilt=-3), F()]
        hurt = [F(dx=-2, coeur="h"), F(dx=-1)]
        drop = lambda k: [(("tresse", "traîne"), move(0, k))]  # noqa: E731
        death = [F(coeur="h"), F(coeur=-1, dy=1, tilt=10, moves=drop(1)), F(coeur=-2, dy=2, tilt=20, moves=drop(2)),
                 F(coeur=-2, dy=3, tilt=30, moves=drop(3), keep={"*": 0.5}),
                 self.vide(poussiere("#4a3058", [(14, 17), (24, 17)]) + [Tm(1, "#ffd86a", [(11, 18), (19, 18)], "fil"),
                                                                         Tm(1, "#b48aff", [(21, 18), (27, 17)], "fil")])]
        return [
            clip("idle", idle, durations=[0.2, 0.1, 0.12, 0.1, 0.2, 0.25]),
            clip("move", fly, fps=12),
            clip("telegraph", tele, durations=[0.15, 0.2, 0.25, 0.25]),
            clip("attack", attack, durations=[0.08, 0.12, 0.2]),
            clip("recover", recover, durations=[0.2, 0.3, 0.4]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Navetine, __name__)
