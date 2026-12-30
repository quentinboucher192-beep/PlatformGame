"""Outremonde, l'Archipel des lunes: l'Hameçonne (44x36, box 18x18), a fish of the night between the moons: a round body of slate
teal, a wide mouth, short fins that row in the void, and on its brow a long rod of bone that holds a glowing hook. It casts
hooks of light that follow Nova; a blow or a shot breaks them (an enemy shot « homing » with « shotHp »). It flies. Drawn by the
kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #30495a 9,15 3,10 2,16 3,22 9,18 [queue]
E #30495a 8,10 26,28 [corps : ombre]
E #456575 8,9 26,26 [corps]
E #5e7f8f 11,10 20,16 [corps : clair]
P #1f3140 19,22 27,19 27,24 [bouche]
T1 #e4fbf6 22,20 26,20 [dents]
E #30495a 12,17 16,21 [logement du coeur]
E #7fe8ff 13,18 15,20 [coeur]
E #e8fdff 13,18 13,18 [point blanc]
E #e4fbf6 20,12 23,15 [oeil]
E #0c1218 22,13 22,14 [oeil : pupille]
T1 #bdb6a0 18,9 21,4 27,2 32,4 [canne]
E #ffd27a 32,5 35,8 [leurre]
E #fff4d6 33,6 33,6 [leurre : reflet]
P #57aeb4 14,22 10,28 16,26 18,23 [nageoire]
P #57aeb4 13,10 12,5 17,8 [crête]
"""

FIN = ("nageoire",)
ROD = ("canne", "leurre")
TAIL = ("queue",)
PALE, TEAL = "#86d8d2", "#5e7f8f"


def hamecon(x, y):
    """The hook it casts, as it leaves the lure."""
    return [Tm(1, "#ffd27a", [(x, y), (x, y + 3), (x - 2, y + 3)], "hameçon"), Px("#fff4d6", (x, y - 1), "hameçon : lueur")]


class Hameconne(Bete):
    ID = "hameconne"
    REGION = "archipel"
    W, H = 44, 36
    SHIFT = (2, 5)
    BOX = (10, 14, 28, 32)                 # x 10..28, y 14..32: pivot [19, 32]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (17, 18)

    def rangees(self):
        F = self.f
        row = lambda k: [(FIN, turn((16, 23), 25 * k)), (TAIL, turn((9, 16), -12 * k))]  # noqa: E731
        rod = lambda deg: [(ROD, turn((19, 9), deg))]  # noqa: E731
        idle = [F(moves=row(k), dy=d) for k, d in ((0, 0), (0.5, 0), (1, 1), (0.5, 1), (0, 0), (-0.5, -1))]
        swim = [F(moves=row(k) + rod(-4 * k), tilt=6) for k in (0, 1, 1.5, 1, 0, -0.8)]
        tele = [F(moves=rod(-15), coeur=1), F(moves=rod(-22) + row(1), coeur=1), F(moves=rod(-28) + row(1), coeur=2),
                F(dx=tremble(3, 4), moves=rod(-30), coeur=2)]
        attack = [F(moves=rod(20), coeur=2, hide=("leurre",), add=hamecon(36, 12)), F(moves=rod(10), coeur=1), F(moves=rod(0))]
        hurt = [F(dx=-1, coeur="h", moves=rod(-20), add=miettes(PALE, [(6, 8), (32, 26)])), F(dx=-1, moves=row(1))]
        dull = {"corps": "#30495a", "corps : clair": "#456575", "leurre": "#b8642a", "oeil": "#86d8d2"}
        death = [F(dx=-1, coeur="h", cols=dull, moves=rod(-30)), F(coeur=-1, cols=dull, tilt=-20, moves=rod(30)),
                 F(coeur=-2, cols=dull, tilt=-80, dy=2, moves=rod(40), keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, tilt=-120, dy=4, moves=rod(40), keep={"*": 0.3}),
                 self.vide(poussiere(TEAL, [(12, 27), (19, 28), (25, 26)]) + poussiere(PALE, [(17, 25)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", swim, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.08, 0.12, 0.16], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Hameconne, __name__)
