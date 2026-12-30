"""Outremonde, l'Archipel des lunes: la Cratérelle (36x28, box 24x16), a crater that walks no more: a bowl of regolith set on a rock,
its rim of bone white, an eye on a stalk that rises from the hollow, and in the hollow its comet heart. It lobs balls of moon dust
that settle and wait as mines (the engine's « mine »): never stand where it has thrown. It does not move. Drawn by the kit
om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
E #6a6456 4,14 32,27 [bol : ombre]
E #958e7a 4,13 32,25 [bol]
E #bdb6a0 6,13 30,18 [rebord]
E #3f3a33 9,14 27,18 [creux]
E #30495a 15,15 20,18 [logement du coeur]
E #7fe8ff 16,16 19,18 [coeur]
E #e8fdff 16,16 16,16 [point blanc]
T1 #6a6456 23,16 24,8 [tige]
E #ddd8c4 21,4 27,9 [oeil]
E #0c1218 25,6 26,7 [oeil : pupille]
E #6a6456 9,21 12,23 [cratère]
E #6a6456 24,20 27,22 [cratère : avant]
T1 #f6f3e6 9,13 16,12 [rebord : reflet]
"""

STALK = ("tige", "oeil")
GREY, PALE = "#958e7a", "#ddd8c4"


def motte(x, y):
    return [Em("#bdb6a0", x - 2, y - 2, x + 1, y + 1, "motte"), Px("#ffd27a", (x, y - 1), "motte : mèche")]


class Craterelle(Bete):
    ID = "craterelle"
    REGION = "archipel"
    W, H = 36, 28
    BOX = (6, 12, 30, 28)                  # x 6..30, y 12..28: pivot [18, 28]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        look = lambda dx, dy: [(STALK, where(lambda x, y: y < 16, move(dx, dy)))]  # noqa: E731
        sink = lambda k: [(STALK, where(lambda x, y: y < 16, move(0, k)))]  # noqa: E731
        idle = [F(moves=look(0, 0)), F(moves=look(1, 0)), F(moves=look(1, 1)), F(moves=look(0, 1)), F(moves=look(-1, 0)), F()]
        tele = [F(moves=sink(2), coeur=1), F(moves=sink(4), coeur=1), F(moves=sink(5), coeur=2), F(dx=tremble(3, 4), moves=sink(5), coeur=2)]
        attack = [F(moves=sink(-1), coeur=2, add=motte(18, 10)), F(moves=look(1, -1), coeur=1, add=motte(19, 4)), F()]
        hurt = [F(dx=-1, coeur="h", moves=sink(3), add=miettes(PALE, [(3, 10), (33, 14)])), F(moves=sink(1))]
        dull = {"bol": "#6a6456", "rebord": "#958e7a", "oeil": "#958e7a"}
        death = [F(dx=-1, coeur="h", cols=dull, moves=sink(4)), F(coeur=-1, cols=dull, moves=sink(8), add=[fente([(10, 19), (18, 22), (26, 19)])]),
                 F(coeur=-2, cols=dull, hide=STALK, keep={"*": 0.6}, add=[fente([(10, 19), (18, 22), (26, 19)])]),
                 F(coeur=-2, cols=dull, hide=STALK, keep={"*": 0.3}),
                 self.vide(poussiere(GREY, [(9, 26), (17, 27), (25, 26)]) + poussiere(PALE, [(13, 25)]))]
        return [
            clip("idle", idle, fps=6),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.18], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Craterelle, __name__)
