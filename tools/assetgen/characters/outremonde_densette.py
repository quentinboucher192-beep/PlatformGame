"""Outremonde, l'Archipel des lunes: la Densette (48x36, box 20x20), a moon so small and so heavy that it pulls: a ball of dark
regolith pitted with craters, a ring of dust round it that leans and turns, two sleepy eyes. Near it, Nova slides towards it and its
core burns (the engine's « pullAura » with a core); now and then it sends a wave of tide round itself. It flies, slowly. Drawn by
the kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #958e7a 3,22 12,16 28,12 37,12 28,15 12,20 [anneau : arrière]
E #3f3a33 10,9 30,30 [corps : ombre]
E #6a6456 10,8 30,28 [corps]
E #958e7a 12,9 22,17 [corps : clair]
E #3f3a33 23,12 27,15 [cratère]
E #3f3a33 14,21 17,23 [cratère : bas]
E #30495a 17,18 22,23 [logement du coeur]
E #7fe8ff 18,19 21,22 [coeur]
E #e8fdff 18,19 18,19 [point blanc]
T1 #0c1218 22,16 24,16 [oeil]
T1 #0c1218 26,17 27,17 [oeil : loin]
P #bdb6a0 2,24 12,22 28,18 38,14 30,20 13,26 [anneau]
T1 #ddd8c4 8,24 20,21 [anneau : reflet]
"""

MID = (20, 18)
RING = ("anneau",)
GREY, PALE = "#958e7a", "#bdb6a0"


def onde(r):
    """The wave of tide it sends round itself: a ring of opal specks."""
    return etincelles("#86d8d2", MID, r, n=8)


class Densette(Bete):
    ID = "densette"
    REGION = "archipel"
    W, H = 48, 36
    SHIFT = (4, 2)
    BOX = (14, 12, 34, 32)                 # x 14..34, y 12..32: pivot [24, 32]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = MID

    def rangees(self):
        F = self.f
        tilt = lambda deg: [(RING, turn(MID, deg))]  # noqa: E731
        idle = [F(moves=tilt(a), dy=d) for a, d in ((0, 0), (-3, 0), (-6, 1), (-3, 1), (0, 0), (3, -1), (6, -1), (3, 0))]
        fly = [F(moves=tilt(a), tilt=4) for a in (0, -4, -8, -4, 0, 4, 8, 4)]
        tele = [F(moves=tilt(-8), coeur=1), F(moves=tilt(-14) + [(RING, scale(MID, 0.92))], coeur=1),
                F(moves=tilt(-18) + [(RING, scale(MID, 0.85))], coeur=2), F(dx=tremble(3, 4), moves=tilt(-20) + [(RING, scale(MID, 0.8))], coeur=2)]
        attack = [F(moves=tilt(0) + [(RING, scale(MID, 1.1))], coeur=2, add=onde(14)), F(moves=tilt(5), coeur=1, add=onde(17)), F(moves=tilt(3))]
        hurt = [F(dx=-1, coeur="h", moves=tilt(10), add=miettes(PALE, [(6, 8), (34, 30)])), F(moves=tilt(4))]
        dull = {"corps": "#3f3a33", "corps : clair": "#6a6456", "anneau": "#958e7a"}
        death = [F(dx=-1, coeur="h", cols=dull, moves=tilt(15)), F(coeur=-1, cols=dull, moves=tilt(30) + [(RING, scale(MID, 1.2))]),
                 F(coeur=-2, cols=dull, moves=tilt(45) + [(RING, scale(MID, 1.3))], dy=2, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, hide=RING, dy=4, keep={"*": 0.3}),
                 self.vide(poussiere(GREY, [(13, 31), (20, 32), (27, 30)]) + poussiere(PALE, [(17, 29)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", fly, fps=8),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.18], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Densette, __name__)
