"""Outremonde, les Lacs du dessous (2.248): the Leurrine (48x36, box 20x16), an abyssal anglerfish: a dark, bulky, soft body (deep blue
blacks and dim flesh, a cold sheen along the back), a huge underslung mouth bristling with glassy needle teeth, a milky pin of an eye,
ragged fins and, on a stalk over its head, a pale glowing lure cut like a crystal shard; an abyss-blue heart shows in its belly.
Disguised (« idle ») only the lure glows, the body a shadow; when Nova comes near it emerges (« reveal ») and gapes. Drawn by om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
P #1c5a7e 11,16 7,12 5,14 7,19 5,25 7,27 11,22 [queue]
T1 #3f9fc4 7,13 8,16 [queue : rayon]
T1 #3f9fc4 6,25 8,23 [queue : rayon bas]
P #1c5a7e 17,13 20,9 24,10 22,13 [dorsale]
P #2f2836 10,19 13,15 18,12 25,11 30,13 34,17 22,19 22,24 15,25 11,22 [corps : masse]
P #574c5b 12,17 15,14 20,12 25,12 29,14 31,16 26,16 20,16 15,18 [corps : dos]
T1 #3f9fc4 15,14 20,12 25,12 28,13 [corps : reflet]
E #1c5a7e 18,15 18,15 [pore : 1]
E #1c5a7e 22,14 22,14 [pore : 2]
E #1c5a7e 19,18 19,18 [pore : 3]
P #0a0e18 21,19 34,17 35,26 23,26 [bouche : gosier]
P #2f2836 21,19 35,18 35,21 32,25 26,27 17,26 14,24 [mâchoire]
P #0c2a40 16,25 26,26 31,24 26,25 [mâchoire : dessous]
T1 #574c5b 24,21 33,19 [mâchoire : lèvre]
T1 #a39fab 26,20 26,19 [mâchoire : dent 1]
T1 #e6fbff 33,19 34,16 [mâchoire : dent 2]
T1 #e6fbff 29,17 30,20 [dents : haut 2]
T1 #a39fab 24,19 24,20 [dents : haut 1]
E #837f95 27,14 27,14 [oeil laiteux]
P #1c5a7e 17,21 13,23 14,25 19,23 [nageoire]
T1 #574c5b 26,11 26,7 28,4 31,3 [tige]
P #3f9fc4 31,-1 33,1 34,4 32,7 30,4 [leurre]
P #7fe8ff 31,0 33,2 33,4 32,6 31,3 [leurre : éclat]
E #e6fbff 32,2 32,3 [leurre : feu]
E #1c5a7e 17,19 20,22 [logement du coeur]
E #7fe8ff 18,20 19,21 [coeur]
E #e6fbff 18,20 18,20 [point blanc]
"""

JAW = ("mâchoire",)
HINGE = (21, 20)
LURE = ("tige", "leurre")
HEART = ("logement du coeur", "coeur", "point blanc")
BODY = ("queue", "dorsale", "corps", "pore", "bouche", "mâchoire", "dents", "oeil laiteux", "nageoire")
GHOST = ("queue", "dorsale", "nageoire", "corps : masse", "corps : dos", "pore", "bouche", "mâchoire", "oeil laiteux", "dents : haut 1")
DIM = {"corps : reflet": "#1c5a7e", "dents : haut 2": "#5b586f", "tige": "#2f2836"}
HALF = {("queue", "dorsale", "nageoire", "mâchoire : dessous"): "#0c2a40", ("corps", "mâchoire"): "#203543",
        ("corps : dos", "mâchoire : lèvre"): "#0c2a40", ("corps : reflet",): "#1c5a7e", ("dents", "mâchoire : dent 1", "mâchoire : dent 2"): "#5b586f"}


def gape(deg):
    return [(JAW, turn(HINGE, deg))]


def halo(on):
    return [Em("#1c5a7e", 28, -2, 36, 7, "halo")] if on else []


class Leurrine(Bete):
    ID = "leurrine"
    REGION = "lacs"
    W, H = 48, 36
    SHIFT = (4, 6)
    BOX = (14, 18, 34, 34)  # x 14..34, y 18..34: pivot [24, 34]
    CENTER = (20, 19)
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        tail = lambda d: [("queue", turn((11, 20), d)), ("nageoire", turn((19, 21), -d))]  # noqa: E731
        lure = lambda d: [(LURE, where(lambda x, y: y < 9, move(d, 0)))]  # noqa: E731
        idle = [F(cols=DIM, hide=HEART + GHOST, under=halo(k % 2 == 1), moves=lure(d), dy=b) for k, (d, b) in enumerate(((0, 0), (1, 0), (1, -1), (0, -1)))]
        reveal = [F(cols=DIM, hide=HEART + GHOST, under=halo(True)), F(cols=HALF, hide=HEART + ("corps : dos",), keep={"*": 0.6}), F(cols=HALF, hide=HEART, moves=gape(8)), F(moves=gape(16), coeur=1),
                  F(moves=gape(30) + tail(8), coeur=2), F(moves=gape(10), coeur=1)]
        move_ = [F(moves=tail(d) + lure(-abs(d) // 6) + gape(4), dy=b) for d, b in ((10, 0), (0, -1), (-10, -1), (0, 0))]
        tele = [F(moves=gape(14), coeur=1), F(moves=gape(24) + tail(-6), coeur=1, dx=-1),
                F(moves=gape(34) + tail(-10), coeur=2, dx=-2), F(moves=gape(38) + tail(-12), coeur=2, dx=-1)]
        attack = [F(dx=3, tilt=8, moves=gape(40) + tail(14), coeur=2, under=halo(True)), F(dx=2, tilt=4, moves=gape(6) + tail(6), coeur=1),
                  F(dx=1, moves=gape(0) + tail(-4)), F(moves=gape(4))]
        hurt = [F(dx=-2, tilt=-10, coeur="h", moves=gape(20) + tail(-10)), F(dx=-1, moves=gape(6))]
        out = {"leurre": "#1c5a7e", "leurre : éclat": "#3f9fc4"}
        death = [F(coeur="h", moves=gape(30) + tail(-10), tilt=-10), F(coeur=-1, moves=gape(24), tilt=-25, dy=2),
                 F(coeur=-1, moves=gape(18), tilt=-40, dy=4, cols=out),
                 F(coeur=-2, moves=gape(12) + [("*", scale((22, 27), 1.0, 0.8))], tilt=-50, dy=6, keep={"*": 0.6}, cols=out),
                 self.vide([eclat("#2f2836", (14, 27)), eclat("#1c5a7e", (20, 27), 0.3), eclat("#a39fab", (26, 27), -0.2, 1)] + gouttes("#3b5766", [(30, 26)])),
                 self.vide([eclat("#1c5a7e", (20, 27), 0.3), eclat("#38364a", (25, 27))])]
        return [
            clip("idle", idle, fps=4),
            clip("reveal", reveal, durations=[0.08, 0.08, 0.08, 0.1, 0.12, 0.1]),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.1, 0.11, 0.12, 0.12]),
            clip("attack", attack, durations=[0.06, 0.08, 0.08, 0.08], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.12, 0.14, 0.2, 0.3]),
        ]


emit(Leurrine, __name__)
