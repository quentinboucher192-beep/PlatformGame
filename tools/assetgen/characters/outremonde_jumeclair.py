"""Outremonde, la Mer de nuages: Le Jumeclair (30x30, box 14x14), a small round ball of storm cloud with one big round eye, two
puffs on top, a spark of lightning for a tuft and a lightning heart under the eye. They go two by two, a thread of lightning
running between them (the engine's « link », its beam drawn by the game): the one left standing raises the other. It flies.
Drawn by the kit om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
T1 #ffe066 14,8 15,5 13,4 15,1 [aigrette]
E #5c6898 6,8 22,23 [corps]
E #8e9cc8 6,8 14,15 [bouffée : gauche]
E #8e9cc8 13,7 21,14 [bouffée : droite]
E #c6cfe8 9,9 12,11 [bouffée : reflet]
E #f4f2ff 12,12 19,18 [oeil]
E #1a1630 15,13 18,17 [oeil : pupille]
E #fffbe0 16,14 16,14 [oeil : éclat]
E #384068 12,18 16,22 [logement du coeur]
E #ffe066 13,19 15,21 [coeur]
E #fffbe0 13,19 13,19 [point blanc]
T1 #ffe066 4,18 2,16 3,15 1,13 [étincelle : gauche]
T1 #ffe066 24,18 26,16 25,15 27,13 [étincelle : droite]
"""

BODY = ("corps", "bouffée", "oeil", "logement du coeur", "coeur", "point blanc", "aigrette")
SPARKS = ("étincelle",)
MID = (14, 15)
PALE, GOLD, CLEAR = "#c6cfe8", "#ffe066", "#fffbe0"


class Jumeclair(Bete):
    ID = "jumeclair"
    REGION = "nuages"
    W, H = 30, 30
    SHIFT = (1, 3)                         # the drawing moved in its frame: its tuft and its sparks keep their outline
    BOX = (8, 12, 22, 26)                  # x 8..22, y 12..26: pivot [15, 26]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = MID

    def rangees(self):
        F = self.f
        puff = lambda s: [(BODY, scale(MID, s, 2.0 - s))]  # noqa: E731
        look = lambda dx: [(("oeil : pupille", "oeil : éclat"), move(dx, 0))]  # noqa: E731
        off = ("étincelle",)
        idle = [F(hide=off), F(dy=-1, hide=off, moves=puff(1.03)), F(dy=-1, hide=off, coeur=1), F(hide=off, moves=puff(0.97)),
                F(dy=1, hide=off), F(dy=1, hide=off, moves=look(-1))]
        fly = [F(hide=off, tilt=8), F(dy=-1, hide=off, tilt=10, moves=puff(1.04)), F(dy=-1, tilt=8, hide=("étincelle : gauche",)),
               F(hide=off, tilt=6, moves=puff(0.97))]
        glow = {"aigrette": CLEAR}
        tele = [F(coeur=1, moves=puff(1.06), cols=glow), F(coeur=1, moves=puff(1.1) + look(1), cols=glow),
                F(coeur=2, moves=puff(1.12) + look(1), cols={"aigrette": CLEAR, "étincelle": CLEAR}),
                F(dx=tremble(3, 4), coeur=2, moves=puff(1.12) + look(1), cols={"aigrette": CLEAR, "étincelle": CLEAR})]
        streak = [Tm(1, PALE, [(1, 12), (4, 12)], "trait", bare=True), Tm(1, PALE, [(0, 17), (3, 17)], "trait", bare=True)]
        attack = [F(tilt=20, coeur=2, moves=puff(0.9) + look(2), cols=glow, hide=off, add=streak),
                  F(tilt=18, coeur=1, moves=puff(0.92) + look(2), hide=off, add=streak[:1]), F(tilt=10, coeur=1, hide=off)]
        recover = [F(tilt=-6, moves=puff(1.05), hide=off), F(tilt=-3, hide=off), F(hide=off)]
        hurt = [F(dx=-2, coeur="h", moves=puff(0.9), hide=off, add=miettes(PALE, [(4, 6), (24, 20)])), F(dx=-1, hide=off)]
        dull = {"corps": "#384068", "bouffée": "#5c6898", "aigrette": "#a8742a", "oeil": "#8e9cc8"}
        shrink = lambda k: [(BODY, scale((14, 23), 1.0 - 0.12 * k, 1.0 - 0.18 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull, hide=off), F(coeur=-1, cols=dull, moves=shrink(1), hide=off),
                 F(coeur=-2, cols=dull, moves=shrink(2), hide=off), F(coeur=-2, cols=dull, moves=shrink(3), hide=off, keep={"*": 0.5}),
                 self.vide(poussiere(PALE, [(9, 21), (15, 22), (19, 20)]) + poussiere(GOLD, [(13, 19)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", fly, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, fps=12, loop=True),
            clip("recover", recover, durations=[0.12, 0.14, 0.16]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Jumeclair, __name__)
