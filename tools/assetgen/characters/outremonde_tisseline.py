"""Outremonde, le Cœur de l'Outremonde: La Tisseline (36x28, box 18x14), a spindle of the stone of flesh hanging in the air from
nothing, a braid wound round its waist, four long threads for arms that comb the air like the warp of a loom; the orchid heart in
its belly. It flies, and throws a fan of sticky threads that slow Nova down (« Fils collants »). Drawn by the kit om_kit_coeur."""
from om_kit_coeur import *  # noqa: F401,F403

DESSIN = """
T1 #3fe0d0 13,12 6,8 3,12 [bras : haut arrière]
T1 #9cf04a 13,16 5,18 2,22 [bras : bas arrière]
P #4a3058 16,5 21,11 20,20 16,24 12,20 11,11 [fuseau]
P #6e4e80 15,7 18,11 15,14 13,11 [fuseau : reflet]
P #74365e 13,19 19,19 16,23 [fuseau : couture]
T1 #3fe0d0 19,12 26,8 29,12 [bras : haut avant]
T1 #9cf04a 19,16 27,18 30,22 [bras : bas avant]
E #1a1024 13,15 19,20 [logement du coeur]
E #e070ff 14,16 18,19 [coeur]
E #fbe8ff 15,16 15,16 [point blanc]
T1 #ff8a7a 15,5 13,2 [crête : corail]
T1 #f4ee78 17,5 19,2 [crête : soleil]
"""

MID = (16, 15)
BODY = ("fuseau", "tresse", "logement du coeur", "coeur", "point blanc", "crête")
ARMS = ("bras",)


class Tisseline(Bete):
    ID = "tisseline"
    REGION = "coeur"
    W, H = 36, 28
    SHIFT = (2, 1)
    BOX = (9, 9, 27, 23)                    # x 9..27, y 9..23 (drawn 2 right, 1 down): pivot [18, 23]
    MARKS = lis(DESSIN)[:4] + fils((11, 13), (21, 13), ("corail", "soleil", "turquoise"), waves=2) + lis(DESSIN)[4:]
    COEUR = HEART_LABELS
    CENTER = MID
    CRETE = {"crête : corail": [(15, 5), (12, 1)], "crête : soleil": [(17, 5), (20, 1)]}

    def rangees(self):
        F = self.f
        comb = lambda a: [(("bras : haut arrière", "bras : bas arrière"), turn((13, 14), a)),  # noqa: E731
                          (("bras : haut avant", "bras : bas avant"), turn((19, 14), -a))]
        beat = lambda s: [(BODY, scale(MID, s, s))]  # noqa: E731
        idle = [F(dy=(0, -1, -1, 0, 1, 1)[k], moves=comb((0, 6, 10, 6, 0, -6)[k]) + beat(battement(k)), coeur=1 if k == 1 else 0)
                for k in range(6)]
        fly = [F(dy=(0, -1, 0, 1)[k], tilt=6, moves=comb((10, 0, -10, 0)[k])) for k in range(4)]
        tele = [F(crete=0.5, coeur=1, moves=comb(-15)), F(crete=1, coeur=1, moves=comb(-25)), F(crete=1, coeur=2, moves=comb(-30)),
                F(crete=1, coeur=2, dx=tremble(3, 4), moves=comb(-30))]
        threads = [Tm(1, "#3fe0d0", [(26, 9), (31, 7)], "jet"), Tm(1, "#9cf04a", [(27, 17), (31, 17)], "jet")]
        attack = [F(coeur=2, crete=1, moves=comb(20), add=threads), F(coeur=1, crete=1, moves=comb(15), add=threads[:1]), F(moves=comb(5))]
        hurt = [F(dx=-2, coeur="h", moves=comb(-10)), F(dx=-1)]
        drop = lambda k: [(ARMS, move(0, 2 * k)), (("tresse",), move(0, k))]  # noqa: E731
        death = [F(coeur="h", moves=comb(-20)), F(coeur=-1, dy=1, moves=drop(1)), F(coeur=-2, dy=2, tilt=-15, moves=drop(2)),
                 F(coeur=-2, dy=3, tilt=-30, moves=drop(3), keep={"*": 0.6}),
                 self.vide(poussiere("#4a3058", [(12, 23), (19, 24)]) + [Tm(1, "#3fe0d0", [(9, 24), (15, 25)], "fil"),
                                                                         Tm(1, "#9cf04a", [(18, 25), (24, 24)], "fil")])]
        return [
            clip("idle", idle, durations=[0.2, 0.1, 0.12, 0.1, 0.2, 0.25]),
            clip("move", fly, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.08, 0.12, 0.15]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Tisseline, __name__)
