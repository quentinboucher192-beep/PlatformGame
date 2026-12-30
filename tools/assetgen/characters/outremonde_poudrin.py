"""Outremonde, le Ciel des épaves: Le Poudrin (34x24, box 14x14), a rat of the hold that crawled into a keg of powder and never came
out: a little barrel on four short legs, a grey snout with a round ear and whiskers out of the front, and for a tail a fuse that
always smoulders. Its heart, a wisp, glows through the bunghole. It trots along the decks and lobs a little keg of its own that
lands, counts and blows up (an arc shot with « fuse »). Drawn by the kit om_kit_ciel."""
from om_kit_ciel import *  # noqa: F401,F403

DESSIN = """
T1 #e8c060 7,13 4,10 3,7 [mèche]
E #fff0b8 2,5 3,6 [mèche : braise]
T1 #33261e 9,20 8,23 [patte : arrière loin]
T1 #33261e 17,20 17,23 [patte : avant loin]
E #86694c 6,9 22,21 [tonneau]
T1 #b89a72 9,11 19,10 [tonneau : reflet]
T1 #5a4434 11,10 11,20 [tonneau : douelle]
T1 #5a4434 17,10 17,20 [tonneau : douelle]
T1 #525a6a 8,11 8,19 [tonneau : cercle]
T1 #525a6a 20,11 20,19 [tonneau : cercle]
E #174a56 12,12 16,16 [logement du coeur]
E #5ff0d8 13,13 15,15 [coeur]
E #e4fff8 13,13 13,13 [point blanc]
P #94846e 20,12 24,13 27,16 24,18 20,18 [tête]
E #c4b49a 19,8 22,12 [oreille]
E #10141c 23,14 23,14 [oeil]
E #e8dcc4 27,15 27,16 [museau]
T1 #c4b49a 25,17 27,19 [moustache]
T1 #5a4434 12,20 11,23 [patte : arrière]
T1 #5a4434 20,20 21,23 [patte : avant]
"""

KEG = ("tonneau", "logement du coeur", "coeur", "point blanc", "mèche", "tête", "oreille", "oeil", "museau", "moustache")
FAR, NEAR = ("patte : arrière loin", "patte : avant"), ("patte : avant loin", "patte : arrière")


def petit_tonnelet(k):
    """The keg it throws, leaving its back over its head."""
    x, y = 12 + 3 * k, 4 - k
    return [Em("#86694c", x, y, x + 3, y + 2, "tonnelet"), Tm(1, "#525a6a", [(x + 1, y), (x + 1, y + 2)], "tonnelet")]


class Poudrin(Bete):
    ID = "poudrin"
    REGION = "ciel"
    W, H = 34, 24
    SHIFT = (2, 0)                         # the drawing moved in its frame: its fuse keeps its outline
    BOX = (9, 10, 23, 24)                  # x 9..23, y 10..24: pivot [16, 24]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        step = lambda a: [(FAR, turn((13, 20), a)), (NEAR, turn((15, 20), -a))]  # noqa: E731
        fuse = lambda d: [(("mèche",), turn((7, 13), d))]  # noqa: E731
        ember = lambda k: {"mèche : braise": "#fff0b8" if k % 2 == 0 else "#e8c060"}  # noqa: E731
        idle = [F(moves=fuse(d), cols=ember(i)) for i, d in enumerate((0, 6, 10, 6, 0, -6))]
        move_ = [F(dy=dy, moves=step(a) + fuse(-a), cols=ember(i)) for i, (a, dy) in enumerate(((20, 0), (10, -1), (-10, -1), (-20, 0), (-10, -1), (10, -1)))]
        tele = [F(tilt=-6, coeur=1, moves=fuse(10)), F(tilt=-12, coeur=1, moves=fuse(16)), F(tilt=-16, coeur=2, moves=fuse(20)),
                F(dx=tremble(3, 4), tilt=-16, coeur=2, moves=fuse(20))]
        attack = [F(tilt=6, coeur=2, add=petit_tonnelet(0)), F(tilt=4, coeur=1, add=petit_tonnelet(1)), F(tilt=2)]
        recover = [F(tilt=-2), F()]
        hurt = [F(dx=-2, coeur="h", add=miettes("#b89a72", [(4, 14), (26, 8)])), F(dx=-1)]
        dull = {"tonneau": "#5a4434", "tête": "#5e5446", "mèche": "#5a4434", "mèche : braise": "#5a4434"}
        flash = [Em("#fff0b8", 9, 9, 19, 19, "éclair", bare=True), Em("#e8c060", 11, 11, 17, 17, "éclair", bare=True)]
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, tilt=10), F(coeur=-2, cols=dull, tilt=20, keep={"*": 0.6}, add=flash),
                 self.vide([eclat("#86694c", (9, 23)), eclat("#525a6a", (16, 23), -0.3), eclat("#5a4434", (21, 23), 0.3)])]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=12),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.16]),
            clip("recover", recover, durations=[0.16, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.16, 0.3]),
        ]


emit(Poudrin, __name__)
