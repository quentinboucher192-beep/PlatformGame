"""Outremonde, les Lacs du dessous (2.248): Le Brochet-Lame (124x44, box 70x22), a giant blind pike of the dead waters.
Heading right: a long torpedo body of pale greenish grey, a dark back, dark olive bars down its flanks, a pale belly, the lateral
line; its dorsal and anal fins set far back by a forked tail (the fins water-tinted, ribbed); a long flat duckbill jaw, the lower
one jutting, lined with glassy translucent teeth; a milky vestigial eye, a red gill slit, a coral heart behind the gills.
It coils back and lunges (« Morsure »), spits its glass teeth (« Dents »), rushes like a blade (« Ruée »).
Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
P #3b5766 23,21 11,11 7,12 13,21 7,30 11,31 [queue : caudale]
T1 #627f8c 20,20 11,13 [queue : rayon]
T1 #627f8c 20,22 11,29 [queue : rayon]
P #3b5766 30,16 35,8 42,8 46,15 [dorsale]
T1 #627f8c 36,9 38,15 [dorsale : rayon]
T1 #627f8c 41,9 42,15 [dorsale : rayon]
P #3b5766 32,25 37,32 44,31 46,25 [anale]
T1 #627f8c 38,31 40,26 [anale : rayon]
P #3b5766 64,26 58,32 68,27 [pelvienne]
P #77726a 18,19 32,16 48,14 66,13 82,13 92,15 92,25 80,27 60,27 44,26 30,24 18,22 [corps]
E #a49d8f 40,21 90,27 [corps : ventre]
P #4b4742 22,18 40,15 60,13 80,13 92,15 80,16 60,16 40,17 [corps : dos]
T1 #969085 28,20 52,19 76,19 90,19 [corps : ligne]
P #2a3a16 38,16 40,16 39,22 37,22 [barre]
P #2a3a16 48,15 50,15 49,22 47,22 [barre]
P #2a3a16 58,14 60,14 59,22 57,22 [barre]
P #2a3a16 67,14 69,14 68,21 66,21 [barre]
P #2a3a16 78,14 80,14 79,20 77,20 [barre]
P #2c1f26 90,19 111,19 112,22 90,23 [gueule]
T1 #b04a5c 92,21 108,21 [gueule : langue]
P #a49d8f 90,22 112,21 113,23 104,25 90,26 [mâchoire]
T1 #77726a 94,23 110,22 [mâchoire : lèvre]
P #77726a 90,15 96,15 104,17 111,19 111,21 96,21 90,22 [museau]
P #4b4742 90,15 96,15 104,17 110,19 100,18 92,17 [museau : dos]
E #a39fab 96,16 97,17 [museau : oeil]
T1 #5e1f33 88,15 86,19 88,24 [ouïe]
T1 #b04a5c 89,16 88,19 89,23 [ouïe : rouge]
P #574c5b 86,22 78,27 84,23 [pectorale]
E #5e1f33 70,16 77,22 [logement du coeur]
E #ff9a8c 71,17 76,21 [coeur]
E #ffe6df 72,18 73,19 [point blanc]
"""


def _dents():
    """The glassy teeth, laid on the jaws without an outline of their own (else they clot into one white block)."""
    up = [Pm("#e6fbff", [(x, 20), (x + 1, 22.5), (x + 2, 20)], "museau : dent", bare=True) for x in (95, 100, 105)]
    lo = [Pm("#e6fbff", [(x, 23), (x + 1, 20.5), (x + 2, 23)], "mâchoire : dent", bare=True) for x in (98, 103, 108)]
    return up + lo


HINGE = (90, 22)
TAILS = ("queue", "dorsale", "anale")
GLASS = {"mâchoire : dent": "#7fe8ff", "museau : dent": "#7fe8ff"}
DULL = {"corps : dos": "#77726a", "barre": "#77726a", "coeur": "#6b1f2a"}


def eclats_verre(x, y, n=3, k=0):
    """Glass teeth flying forward: small sharp shards, white with a cyan edge."""
    out = []
    for i in range(n):
        cx, cy = x + 5 * i + (i % 2) * 2, y - 5 + 5 * i + k * (i - 1)
        out += [Pm("#7fe8ff", [(cx - 3, cy - 1), (cx + 3, cy), (cx - 3, cy + 2)], "dent crachée"),
                Pm("#e6fbff", [(cx - 2, cy), (cx + 1, cy), (cx - 2, cy + 1)], "dent crachée")]
    return out


def sillage(x):
    return [Tm(1, "#3b5766", [(x, 15), (x - 14, 15)], "sillage"), Tm(1, "#87a0a9", [(x + 3, 20), (x - 12, 20)], "sillage"),
            Tm(1, "#3b5766", [(x, 25), (x - 10, 25)], "sillage")]


class BrochetLame(Bete):
    ID = "brochet_lame"
    REGION = "lacs"
    W, H = 124, 44
    SHIFT = (0, 2)
    BOX = (30, 14, 100, 36)                # x 30..100, y 14..36: pivot [65, 36] (the drawing moved by SHIFT)
    MARKS = lis(DESSIN)[:-3] + _dents() + lis(DESSIN)[-3:]
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (62, 22)

    def rangees(self):
        F = self.f
        sway = lambda k: [("*", where(lambda x, y: x < 50, lambda q: (q[0], q[1] + k * (50 - q[0]) / 30)))]  # noqa: E731
        jaw = lambda d: [("mâchoire", turn(HINGE, d)), ("museau", turn(HINGE, -d * 0.45)),  # noqa: E731
                         ("gueule", where(lambda x, y: y < 20.5, turn(HINGE, -d * 0.45))), ("gueule", where(lambda x, y: y > 20.5, turn(HINGE, d * 0.9)))]
        coil = lambda k: [("*", where(lambda x, y: x < 60, lambda q: (q[0] + k, q[1] - k * 1.4 * ((60 - q[0]) / 40) ** 2)))]  # noqa: E731
        flat = lambda: [(("dorsale", "anale", "pelvienne", "pectorale"), scale((40, 20), 1.0, 0.55))]  # noqa: E731
        idle = [F(moves=sway(k), dy=dy) for k, dy in ((0, 0), (2, 0), (3, 1), (1, 1), (-2, 0), (-3, 0))]
        mv = [F(moves=sway(k), dy=dy, tilt=1) for k, dy in ((-2, 0), (2, 0), (5, 1), (2, 1), (-3, 0), (-5, 0))]
        tele = [F(moves=coil(1) + jaw(8), coeur=1, dx=-1), F(moves=coil(2) + jaw(14), coeur=1, dx=-2, tilt=-3),
                F(moves=coil(3) + jaw(20), coeur=2, dx=-3, tilt=-4), F(moves=coil(3) + jaw(22), coeur=2, dx=-4, tilt=-4)]
        attack = [F(moves=jaw(24) + sway(-2) + flat(), dx=4, coeur=2, add=sillage(18)), F(moves=jaw(0) + flat(), dx=7, coeur=1, add=sillage(22)[:2]),
                  F(moves=jaw(4) + sway(3), dx=4), F(moves=sway(1), dx=1)]
        td = [F(moves=jaw(10), coeur=1, tilt=-3, cols=GLASS), F(moves=jaw(18), coeur=1, tilt=-5, dx=-1, cols=GLASS),
              F(moves=jaw(24) + coil(1), coeur=2, tilt=-6, dx=-2, cols=GLASS),
              F(moves=jaw(26) + coil(1), coeur=2, tilt=-6, dx=-1, cols=GLASS, add=bulles([(114, 14)]))]
        dents = [F(moves=jaw(20), coeur=2, tilt=-3, dx=-2, add=eclats_verre(104, 19, 3, 0)),
                 F(moves=jaw(10), coeur=1, tilt=-1, dx=-1, add=eclats_verre(110, 19, 2, 2)), F(moves=jaw(2))]
        tr = [F(moves=coil(1) + flat(), coeur=1, dx=-2), F(moves=coil(2) + flat() + sway(2), coeur=1, dx=-3),
              F(moves=coil(3) + flat() + sway(-2), coeur=2, dx=-4), F(moves=coil(3) + flat(), coeur=2, dx=-5)]
        ruee = [F(moves=flat() + jaw(12), dx=6, coeur=2, add=sillage(22)), F(moves=flat() + jaw(12) + sway(-1), dx=8, coeur=2, add=sillage(24)),
                F(moves=flat() + jaw(6) + sway(2), dx=6, coeur=1, add=sillage(22)[:1])]
        recover = [F(moves=jaw(6) + sway(2), dy=1, cols=DULL), F(moves=jaw(4) + sway(-1), dy=2, cols=DULL), F(moves=jaw(2), dy=1)]
        flare = [(("dorsale", "anale"), scale((40, 20), 1.0, 1.25))]
        roar = [F(moves=jaw(10), coeur=1), F(moves=jaw(24) + flare, coeur=2, tilt=-5, add=bulles([(114, 12)])),
                F(moves=jaw(28) + flare + sway(3), coeur=2, tilt=-6, dx=1, add=bulles([(114, 8), (110, 14)])),
                F(moves=jaw(28) + flare + sway(-3), coeur=2, tilt=-6, add=bulles([(116, 6), (112, 12)])),
                F(moves=jaw(12), coeur=1, tilt=-2), F()]
        hurt = [F(dx=-3, coeur="h", tilt=4, moves=jaw(10) + sway(3)), F(dx=-1, moves=sway(-1))]
        up = [("*", scale((62, 21), 1.0, -1.0))]   # belly up
        remains = (gouttes("#77726a", [(40, 39), (58, 40), (78, 39)]) + gouttes("#a49d8f", [(66, 38)])
                   + [eclat("#e6fbff", (50, 41)), eclat("#7fe8ff", (70, 41), 0.3), eclat("#e6fbff", (88, 41), -0.2), eclat("#4b4742", (60, 41), 0, 3)])
        death = [F(dx=-2, coeur="h", moves=jaw(18), tilt=6),
                 F(coeur=-1, cols=DULL, moves=jaw(10), tilt=14, dy=3),
                 F(coeur=-1, cols=DULL, moves=up + jaw(8), dy=2),
                 F(coeur=-2, cols=DULL, moves=up + jaw(8), dy=5, keep={"*": 0.6}),
                 F(coeur=-2, cols=DULL, moves=up + jaw(8), dy=8, keep={"*": 0.3}, add=remains[:3]),
                 self.vide(remains), self.vide(remains[4:])]
        return [
            clip("idle", idle, fps=6),
            clip("move", mv, fps=9),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.13, 0.15]),
            clip("attack", attack, durations=[0.07, 0.08, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_dents", td, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("dents", dents, durations=[0.06, 0.07, 0.07], events=[(0, "fire")]),
            clip("telegraph_ruee", tr, durations=[0.13, 0.14, 0.16, 0.17]),
            clip("ruee", ruee, durations=[0.1, 0.12, 0.13], events=[(0, "hit")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(BrochetLame, __name__)
