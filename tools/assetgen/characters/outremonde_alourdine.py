"""Outremonde, la Mer de nuages: L'Alourdine (36x40, box 20x20), a jellyfish of grey mist: a domed bell, paler on top, a frilled
rim, two sleepy eyes under heavy lids, a dawn heart in the bell, and below it four trailing threads of drizzle with drops on their
ends. It flies slowly; it closes a ring of violet signs round Nova and, if she is still inside when it closes, her jumps grow heavy
(the engine's « hex »). Drawn by the kit om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
T1 #5c6898 12,22 11,27 13,31 11,35 [fil : 1]
T1 #8e9cc8 16,23 17,28 15,32 16,36 [fil : 2]
T1 #8e9cc8 20,23 19,28 21,32 20,36 [fil : 3]
T1 #5c6898 24,22 25,27 23,31 25,35 [fil : 4]
E #dcd8f8 10,35 12,37 [goutte : 1]
E #f4f2ff 15,36 17,38 [goutte : 2]
E #f4f2ff 19,36 21,38 [goutte : 3]
E #dcd8f8 24,35 26,37 [goutte : 4]
E #8e9cc8 8,7 28,25 [cloche]
E #c6cfe8 11,8 25,17 [cloche : dôme]
E #f4f2ff 14,9 18,11 [cloche : reflet]
P #5c6898 8,20 11,24 14,21 18,25 22,21 25,24 28,20 28,23 8,23 [frange]
E #1a1630 13,16 15,19 [oeil : gauche]
E #1a1630 21,16 23,19 [oeil : droit]
T1 #5c6898 12,15 16,15 [paupière : gauche]
T1 #5c6898 20,15 24,15 [paupière : droite]
E #6e2e56 16,10 20,14 [logement du coeur]
E #f0a0c0 17,11 19,13 [coeur]
E #ffe0ec 17,11 17,11 [point blanc]
"""

BELL = ("cloche", "frange", "oeil", "paupière", "logement du coeur", "coeur", "point blanc")
THREADS = ("fil",)
DROPS = ("goutte",)
TOP = (18, 7)          # the top of its bell
RIM = (18, 22)         # the middle of its rim
PALE, WHITE = "#dcd8f8", "#f4f2ff"


def pluie(pts):
    """Drops shaken from its threads as it casts (the engine draws the ring itself)."""
    return [Em(PALE, x, y, x, y + 1, "pluie") for x, y in pts]


class Alourdine(Bete):
    ID = "alourdine"
    REGION = "nuages"
    W, H = 36, 40
    BOX = (8, 8, 28, 28)                   # the bell: x 8..28, y 8..28, pivot [18, 28]; its threads hang below it
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (18, 16)

    def rangees(self):
        F = self.f
        pulse = lambda sx, sy: [(BELL, scale(RIM, sx, sy))]  # noqa: E731
        sway = lambda d: [(THREADS + DROPS, along((18, 22), (18, 38), d, 0, 1.5))]  # noqa: E731
        lift = lambda k: [(THREADS + DROPS, scale((18, 22), 1.0 + 0.12 * k, 1.0 - 0.08 * k))]  # noqa: E731
        idle = [F(moves=pulse(1, 1) + sway(0)), F(moves=pulse(1.03, 0.97) + sway(1), dy=1), F(moves=pulse(1.06, 0.94) + sway(2), dy=1),
                F(moves=pulse(1.03, 0.97) + sway(1)), F(moves=pulse(0.97, 1.04) + sway(-1), dy=-1), F(moves=pulse(0.95, 1.06) + sway(-2), dy=-1)]
        glide = [F(moves=pulse(1.08, 0.9) + sway(-1) + lift(1), dy=1), F(moves=pulse(0.94, 1.08) + sway(-2), dy=-1),
                 F(moves=pulse(0.92, 1.1) + sway(-3) + lift(-1), dy=-2), F(moves=pulse(1.0, 1.0) + sway(-2), dy=-1)]
        open_ = {"paupière": "#c6cfe8"}
        tele = [F(moves=pulse(1.06, 0.92) + lift(1), coeur=1), F(moves=pulse(1.12, 0.86) + lift(2), coeur=1, cols=open_),
                F(moves=pulse(1.16, 0.82) + lift(3), coeur=2, cols=open_),
                F(dx=tremble(3, 4), moves=pulse(1.16, 0.82) + lift(3), coeur=2, cols=open_)]
        squeeze = pulse(0.9, 1.1) + lift(-1)
        attack = [F(moves=squeeze, coeur=2, cols=open_, add=pluie([(10, 38), (18, 39), (26, 38)])),
                  F(moves=squeeze, coeur=1, dy=-1, add=pluie([(12, 37), (16, 39), (22, 38), (27, 37)])),
                  F(moves=pulse(0.96, 1.04), coeur=1, dy=-1, add=pluie([(14, 38), (24, 39)]))]
        recover = [F(moves=pulse(1.04, 0.96) + sway(1)), F(moves=pulse(1.0, 1.0) + sway(0))]
        hurt = [F(dx=-2, coeur="h", moves=pulse(1.1, 0.88), add=miettes(PALE, [(6, 12), (30, 18)])), F(dx=-1, moves=pulse(1.03, 0.97))]
        dull = {"cloche": "#5c6898", "cloche : dôme": "#8e9cc8", "cloche : reflet": "#c6cfe8", "frange": "#384068", "fil": "#384068",
                "goutte": "#8e9cc8"}
        sag = lambda k: [(BELL, scale(RIM, 1.0 + 0.06 * k, 1.0 - 0.12 * k)), (THREADS + DROPS, scale((18, 22), 1.0, 1.0 - 0.18 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=sag(1), dy=2), F(coeur=-2, cols=dull, moves=sag(2), dy=4),
                 F(coeur=-2, cols=dull, moves=sag(3), dy=6, keep={THREADS + DROPS: 0.4}),
                 F(coeur=-2, cols=dull, moves=sag(4), dy=8, keep={"*": 0.35}),
                 self.vide(poussiere(PALE, [(12, 36), (18, 37), (24, 36)]) + poussiere(WHITE, [(16, 34)]))]
        return [
            clip("idle", idle, fps=6),
            clip("move", glide, fps=6),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.2, 0.2]),
            clip("attack", attack, durations=[0.3, 0.4, 0.5]),
            clip("recover", recover, durations=[0.25, 0.35]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.3]),
        ]


emit(Alourdine, __name__)
