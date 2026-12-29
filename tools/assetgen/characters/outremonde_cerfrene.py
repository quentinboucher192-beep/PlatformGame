"""Outremonde, les Racines suspendues (2.236, les montures): the Cerfrêne (52x46, box 24x30), a young stag of ash wood: a body of
bark under a saddle of moss, four thin legs, a long neck, a pale muzzle, two antlers of root that lie back at rest and rise when it
charges, an amber heart on its chest. Wild, it trots and charges antlers first; tamed (« mount », runner), Nova rides it: it walks,
trots, gallops, jumps and lands. Its clips are those of a mount of the campaign (drake_coureur): idle, walk, run, jump, fall,
telegraph, attack, hurt, death. Drawn by the kit om_kit_racines2; x4: --scale 4 --out DIR."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T2 #4a3228 16,28 15,38 [patte arrière loin]
T2 #4a3228 29,28 30,38 [patte avant loin]
P #cfe8c0 13,19 9,16 8,19 12,22 [queue]
E #6e4b36 11,18 33,30 [corps]
E #96704c 15,24 30,30 [ventre]
P #2f9a5c 14,19 18,16 25,16 29,18 25,20 18,20 [mousse : selle]
T1 #6fd58a 17,17 25,17 [mousse : reflet]
P #6e4b36 27,22 30,10 35,9 34,22 [cou]
T2 #c49a6c 33,6 29,3 25,3 [crête : bois arrière]
T2 #c49a6c 35,6 33,2 30,1 [crête : bois avant]
E #96704c 31,6 39,12 [tête]
P #c49a6c 37,8 42,10 41,12 37,12 [museau]
E #2b1d1a 36,8 36,8 [oeil]
T2 #6e4b36 18,28 17,38 [patte arrière]
T2 #6e4b36 31,28 32,38 [patte avant]
E #8a4a1c 29,19 33,23 [logement du coeur]
E #ffc24a 30,20 32,22 [coeur]
E #fff2b0 30,20 30,20 [point blanc]
"""

HEAD = ("crête : bois arrière", "crête : bois avant", "tête", "museau", "oeil")
NECK = (27.0, 22.0)  # where the neck leaves the body: what the head bows round
LEGS = {"patte arrière": (18, 28), "patte arrière loin": (16, 28), "patte avant": (31, 28), "patte avant loin": (29, 28)}


def legs(back, front):
    """The legs swung (degrees, positive clockwise: a foot goes backward): the near ones by `back`/`front`, the far ones the other way."""
    return [("patte arrière", turn(LEGS["patte arrière"], back)), ("patte arrière loin", turn(LEGS["patte arrière loin"], -back)),
            ("patte avant", turn(LEGS["patte avant"], front)), ("patte avant loin", turn(LEGS["patte avant loin"], -front))]


def tuck(k):
    """The legs folded under the body (k 0 .. 1): in the air."""
    return [(name, toward(hip, 0.45 * k)) for name, hip in LEGS.items()]


def bow(deg):
    """Head and neck bowed forward (positive: the antlers come down in front)."""
    return [(HEAD + ("cou",), turn(NECK, deg))]


class Cerfrene(Bete):
    ID = "cerfrene"
    W, H = 52, 46
    BOX = (10, 14, 34, 44)               # x 10..34, y 14..44: pivot [22, 44] (the drawing moved 4 px down: its antlers; room in front: its muzzle)
    SHIFT = (0, 4)
    CENTER = (22, 30)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : bois arrière": [(33, 6), (36, 2), (39, 1)], "crête : bois avant": [(35, 6), (39, 4), (42, 4)]}  # forward: it charges

    def rangees(self):
        F = self.f
        idle = [F(), F(moves=bow(3)), F(moves=bow(5), coeur=1), F(moves=bow(3)), F(), F(moves=[("queue", move(0, -1))])]
        walk = [F(moves=legs(a, -a) + bow(b), dy=d) for a, b, d in ((14, 0, 0), (7, 2, -1), (0, 3, 0), (-14, 0, 0), (-7, 2, -1), (0, 3, 0))]
        run = [F(moves=legs(a, f) + bow(6), dy=d, tilt=t) for a, f, d, t in
               ((30, -24, 0, 0), (12, 18, -2, -4), (-24, 30, -2, -6), (-30, 24, 0, 0), (-12, -18, -1, 4), (24, -30, 0, 2))]
        jump = [F(moves=tuck(0.6) + legs(-20, 25) + bow(-6), tilt=-10), F(moves=tuck(1.0) + legs(-30, 30) + bow(-8), tilt=-8)]
        fall = [F(moves=legs(18, -30) + bow(4), tilt=8), F(moves=legs(22, -34) + bow(6), tilt=10, dy=1)]
        tele = [F(moves=bow(10) + legs(10, -6), dx=-1, crete=0.5, coeur=1), F(moves=bow(18) + legs(14, -8), dx=-2, crete=1, coeur=1),
                F(moves=bow(24) + legs(16, -10), dx=-2, crete=1, coeur=2), F(moves=bow(26) + legs(16, -10), dx=-3, crete=1, coeur=2)]
        attack = [F(moves=bow(26) + legs(-20, 26), dx=2, crete=1, coeur=2), F(moves=bow(20) + legs(-10, 14), dx=1, crete=1, coeur=1),
                  F(moves=bow(8), dx=1, crete=0.5, coeur=1), F()]
        hurt = [F(moves=bow(-12) + legs(-10, 10), dx=-2, tilt=-6, coeur="h"), F(moves=bow(-6), dx=-1)]
        dead = {("corps", "cou", "tête"): "#4a3228", "mousse : selle": "#1f6b45"}
        death = [F(coeur=1, moves=bow(-14), tilt=-6, add=[fente([(20, 20), (23, 24), (21, 28)])]),
                 F(coeur=-1, moves=tuck(0.5) + bow(10), dy=3),
                 F(coeur=-1, moves=tuck(1.0) + bow(24), dy=6, tilt=-6, cols=dead),
                 F(coeur=-2, moves=tuck(1.0) + bow(34), dy=8, tilt=-12, cols=dead, keep={("mousse : selle", "mousse : reflet"): 0.5}),
                 self.vide([eclat("#6e4b36", (14, 39)), eclat("#c49a6c", (24, 39), 0.4), eclat("#2f9a5c", (31, 39), -0.2)]),
                 self.vide([eclat("#6e4b36", (18, 39), -0.3), eclat("#c49a6c", (27, 39))])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10, events=[(0, "footstep"), (3, "footstep")]),
            clip("run", run, fps=14, events=[(0, "footstep"), (3, "footstep")]),
            clip("jump", jump, fps=8, loop=False),
            clip("fall", fall, fps=6, loop=True),
            clip("telegraph", tele, durations=[0.08, 0.1, 0.12, 0.16]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.08, 0.14]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Cerfrene, __name__)
