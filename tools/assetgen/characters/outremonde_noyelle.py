"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Noyelle (28x26, box 12x12), a round amber fruit
fallen from the vault, its stalk and one leaf on top, an amber heart in its flesh. It rolls into Nova (« Coup de
noyau »). Struck down, it leaves its stone (« egg », the clip « egg »: the stone, then its cracks, then a green tip
coming out); not broken in time, the stone sprouts into a furious Noyelle (the clip « rage », darker and redder).
Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
E #e08a2c 8,13 20,25 [fruit]
E #ffc24a 10,15 12,17 [reflet]
T1 #8a4a1c 14,19 14,24 [sillon]
T1 #4a3228 14,13 15,10 [queue]
P #2f9a5c 15,11 18,8 21,9 17,12 [crête : feuille]
E #8a4a1c 12,17 16,21 [logement du coeur]
E #ffc24a 13,18 15,20 [coeur]
E #fff2b0 14,19 14,19 [point blanc]
"""

NOYAU = lis("""
E #96704c 10,18 18,25 [noyau]
T1 #6e4b36 14,19 14,24 [arête]
""")

C = (14.0, 19.0)


class Noyelle(Bete):
    ID = "noyelle"
    W, H = 30, 26
    BOX = (9, 14, 21, 26)  # x 9..21, y 14..26: pivot [15, 26] (the drawing moved 1 px right: SHIFT)
    SHIFT = (1, 0)
    CENTER = (14, 19)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : feuille": [(15, 11), (17, 5), (20, 4), (17, 11)]}

    def rangees(self):
        F = self.f
        angry = {"fruit": "#8a4a1c", "reflet": "#e08a2c", "sillon": "#4a3228"}
        idle = [F(), F(dy=-1), F(coeur=1), F()]
        walk = [F(tilt=a) for a in (0, 30, 60, 90)]
        rage = [F(coeur=2, crete=1, cols=angry), F(dy=-1, coeur=2, crete=1, cols=angry), F(dx=1, coeur=1, crete=1, cols=angry),
                F(coeur=2, crete=1, cols=angry, tilt=-8)]
        egg = [F(marks=NOYAU),
               F(marks=NOYAU, add=[fente([(13, 20), (15, 22)])]),
               F(marks=NOYAU, add=[fente([(12, 19), (14, 22), (16, 24)]), fente([(16, 19), (17, 21)])]),
               F(marks=NOYAU, dx=1, add=[fente([(12, 19), (14, 22), (16, 24)]), fente([(16, 19), (17, 21)]),
                                        Tm(1, "#6fd58a", [(14, 18), (14, 15)], "germe")])]
        tele = [F(coeur=1, tilt=-10), F(coeur=1, crete=0.5, tilt=-20), F(coeur=2, crete=1, tilt=-30), F(dx=-1, coeur=2, crete=1, tilt=-30)]
        attack = [F(tilt=60, coeur=2), F(tilt=120, coeur=1), F(tilt=180, coeur=1), F(tilt=270)]
        hurt = [F(dx=-2, coeur="h", tilt=-16), F(dx=-1, tilt=-6), F()]
        death = [F(coeur=1, add=[fente([(10, 16), (14, 20), (18, 24)])]),
                 F(coeur=-1, keep={("fruit", "reflet"): 0.6}),
                 F(coeur=-2, keep={("fruit", "reflet", "crête : feuille"): 0.3}, under=NOYAU),
                 F(marks=NOYAU),
                 F(marks=NOYAU)]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=10),
            clip("rage", rage, fps=10, loop=True),
            clip("egg", egg, durations=[0.4, 0.4, 0.4, 0.4], loop=False),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.05, 0.06, 0.06, 0.1], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Noyelle, __name__)
