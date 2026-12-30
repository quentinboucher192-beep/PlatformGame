"""Outremonde, le Ciel des épaves: Le Canonnet (36x28, box 22x16), a little deck cannon that came back to life: an iron barrel bound
with a brass hoop on a carriage of bleached wood, two wheels, a fuse on its back and a sea-green glow in its muzzle. Its heart, a
wisp, sits in the breech. It never moves; it lights its fuse, recoils and lobs a cannonball that bounces along the deck (an arc
shot with « bounces »). Drawn by the kit om_kit_ciel."""
from om_kit_ciel import *  # noqa: F401,F403

DESSIN = """
E #5a4434 7,18 15,27 [roue : arrière]
E #33261e 10,21 12,24 [roue : moyeu arrière]
P #86694c 6,22 8,16 26,16 29,22 [affût]
T1 #b89a72 9,17 25,17 [affût : reflet]
P #525a6a 9,10 28,8 31,9 31,16 28,17 9,16 [fût]
T1 #7e8898 11,11 27,9 [fût : reflet]
T1 #b88a3a 16,9 16,16 [fût : cerclage]
T1 #343a48 29,8 29,17 [fût : bouche]
E #9ff2e0 30,11 31,14 [lueur]
E #174a56 5,10 10,15 [logement du coeur]
E #5ff0d8 6,11 9,14 [coeur]
E #e4fff8 6,11 6,11 [point blanc]
T1 #e8c060 13,9 12,6 13,4 [mèche]
E #86694c 18,18 26,27 [roue : avant]
E #b88a3a 21,21 23,24 [roue : moyeu]
"""

BARREL = ("fût", "lueur", "logement du coeur", "coeur", "point blanc", "mèche")
SMOKE = ["#fbf6ea", "#e8dcc4", "#c4b49a"]


def spark(k):
    """The lit fuse: a spark that grows at its tip."""
    r = 1 if k < 2 else 2
    return [Em("#fff0b8", 13 - r, 3 - r, 13 + r - 1, 3 + r - 1, "étincelle")]


def smoke(k):
    """The shot: puffs of smoke out of the muzzle, farther and paler each frame."""
    out = []
    for i in range(3):
        x = 32 + 2 * k + 2 * i
        out.append(Em(SMOKE[min(2, i + k // 2)], x, 9 + i - k, x + 2, 11 + i - k, "fumée"))
    return out


class Canonnet(Bete):
    ID = "canonnet"
    REGION = "ciel"
    W, H = 38, 28
    BOX = (7, 12, 29, 28)                  # x 7..29, y 12..28: pivot [18, 28]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        aim = lambda d: [(BARREL, turn((14, 14), d))]  # noqa: E731
        idle = [F(), F(coeur=1), F(moves=aim(-2)), F(moves=aim(-2), coeur=1), F()]
        tele = [F(moves=aim(-4), coeur=1, add=spark(0)), F(moves=aim(-8), coeur=1, add=spark(1)),
                F(moves=aim(-10), coeur=2, add=spark(2), cols={"lueur": "#e4fff8"}),
                F(dx=tremble(3, 4), moves=aim(-10), coeur=2, add=spark(3), cols={"lueur": "#e4fff8"})]
        attack = [F(dx=-3, moves=aim(-14), coeur=2, add=smoke(0)), F(dx=-2, moves=aim(-10), coeur=1, add=smoke(1)),
                  F(dx=-1, moves=aim(-6), add=smoke(2))]
        recover = [F(moves=aim(-4)), F(moves=aim(-2))]
        hurt = [F(dx=-2, coeur="h", add=miettes("#b89a72", [(4, 14), (30, 20)])), F(dx=-1)]
        dull = {"fût": "#343a48", "affût": "#5a4434", "lueur": "#2a8a88", "mèche": "#5a4434"}
        sag = lambda k: [(BARREL, turn((14, 16), 8 * k)), (("affût",), turn((18, 22), 3 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=sag(1)),
                 F(coeur=-2, cols=dull, moves=sag(2), dy=1), F(coeur=-2, cols=dull, moves=sag(3), dy=1, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, moves=sag(3), dy=2, keep={"*": 0.3}),
                 self.vide([eclat("#86694c", (12, 27)), eclat("#525a6a", (22, 27), -0.3), eclat("#5a4434", (17, 27))])]
        return [
            clip("idle", idle, fps=5),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.16]),
            clip("recover", recover, durations=[0.18, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.3]),
        ]


emit(Canonnet, __name__)
