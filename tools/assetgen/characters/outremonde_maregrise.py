"""Outremonde, l'Archipel des lunes (seconde vague) : Marégrise (52x56, box 22x26), une méduse grise des marées.
Une cloche de régolithe gris au bord festonné, un voile d'opale sous l'ourlet, deux petits yeux noirs ; quatre filaments gris
qui ondulent et deux bras d'opale au milieu. Le cœur de comète luit dans la cloche. Elle se serre puis lance ses filaments
chargés de lumière devant elle ; elle se gonfle et lâche une onde grise qui s'élargit. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
T1 #bdb6a0 19,25 18,30 20,34 18,38 [filament : 1]
T1 #958e7a 23,26 24,31 22,35 24,39 [filament : 2]
T1 #bdb6a0 29,26 28,31 30,35 28,39 [filament : 3]
T1 #958e7a 33,25 34,30 32,34 34,38 [filament : 4]
T2 #86d8d2 25,26 26,31 25,35 [bras : 1]
T1 #b8eee6 27,26 28,30 27,33 [bras : 2]
E #57aeb4 19,23 33,28 [voile]
P #6a6456 16,26 16,21 18,17 21,15 26,14 31,15 34,17 36,21 36,26 33,25 30,27 26,26 22,27 19,25 [cloche : ombre]
P #958e7a 16,25 16,20 18,16 21,14 26,13 31,14 34,16 36,20 36,24 33,23 30,25 26,24 22,25 19,23 [cloche]
E #bdb6a0 18,14 32,21 [cloche : clair]
E #ddd8c4 20,14 26,17 [cloche : reflet]
E #f6f3e6 21,15 23,15 [cloche : éclat]
T1 #6a6456 17,23 19,24 22,25 26,24 30,25 33,23 35,23 [cloche : ourlet]
E #1f3140 21,16 27,22 [logement du coeur]
E #7fe8ff 22,17 26,21 [coeur]
E #e8fdff 23,18 23,18 [point blanc]
E #f6f3e6 28,17 30,20 [oeil : blanc 1]
E #0c1218 29,18 30,20 [oeil : 1]
E #f6f3e6 32,17 34,20 [oeil : blanc 2]
E #0c1218 33,18 34,20 [oeil : 2]
"""

MID = (26, 22)
BORD = (26, 24)
FILS = ("filament", "bras")
CLOCHE = ("cloche", "voile", "oeil", "logement du coeur", "coeur", "point blanc")
CHARGE = {"filament : 1": OPALE[1], "filament : 2": OPALE[0], "filament : 3": OPALE[1], "filament : 4": OPALE[0]}


class Maregrise(Lunaire):
    ID = "maregrise"
    W, H = 52, 56
    BOX = (15, 14, 37, 40)          # pivot [26, 40]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = ("cloche", "voile", "oeil", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def houle(k, amp=6):
            a = amp * math.sin(TAU * k / 6)
            return [(("filament : 1", "filament : 3", "bras : 1"), turn(BORD, a)), (("filament : 2", "filament : 4", "bras : 2"), turn(BORD, -a))]

        def marche(k):   # it swims by pulses: the bell tightens, the threads trail
            sy = (1.0, 0.92, 0.86, 0.92, 1.0, 1.04)[k]
            return dict(dy=(1, 0, -1, -2, -1, 0)[k], moves=[(CLOCHE, scale(BORD, 1 + (1 - sy) * 0.6, sy)),
                                                            (FILS, scale(BORD, 1.0, 1 + (1 - sy)))] + houle(k))

        def armer(t):   # it tightens, the threads draw in and load with light
            return dict(dx=-t, moves=[(CLOCHE, scale(BORD, 1 + 0.08 * t, 1 - 0.14 * t)), (FILS, scale(BORD, 1 - 0.15 * t, 1 - 0.3 * t))],
                        cols=CHARGE if t >= 0.5 else {})

        def frapper(t):  # the threads lash forward, frozen light at their tips
            u = 1 - t
            tips = gouttes([(38 + 2 * u, 36), (41 + 2 * u, 33)], OPALE[0], "étincelle") if t < 0.5 else []
            return dict(dx=3 * u, moves=[(CLOCHE, scale(BORD, 1 - 0.06 * u, 1 + 0.06 * u)),
                                         (FILS, chain(scale(BORD, 1.0, 1 + 0.2 * u), turn(BORD, -55 * u)))],
                        cols=CHARGE if t < 0.75 else {}, add=tips)

        def armer_tir(t):  # it swells, grey and heavy
            return dict(dy=-t, moves=[(CLOCHE, scale(BORD, 1 + 0.12 * t, 1 + 0.1 * t)), (FILS, scale(BORD, 1.1, 1 - 0.1 * t))] + houle(int(4 * t), 3),
                        cols={"cloche": REGOLITHE[2]} if t >= 0.75 else {})

        def tir(t):        # the grey wave goes out
            add = [anneau(MID, 12 + 8 * t, REGOLITHE[2], 24, "onde"), anneau(MID, 7 + 6 * t, REGOLITHE[3], 20, "onde")] if t < 0.75 else []
            return dict(dy=1 if t < 0.5 else 0, moves=[(CLOCHE, scale(BORD, 1.08 - 0.08 * t, 0.86 + 0.14 * t))], under=add,
                        cols={"cloche": REGOLITHE[2]} if t < 0.25 else {})

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=houle(k, 4)),
                          cri=lambda k: dict(cols=CHARGE if 2 <= k <= 4 else {}))


emit(Maregrise, __name__)
