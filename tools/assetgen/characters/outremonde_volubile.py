"""Outremonde, les Racines suspendues (second wave « à rôle »): the Volubile (65x41, box 18x18), a vine knotted upon itself with a day
through the knot, a pink horn forward and a horn standing on top: a small brass band. Nothing hurts it while its Tuteur holds it by a
green thread (drawn by the engine). Its marks are those of its fiche (atelier_outremonde/racines_roles/fiches/volubile.md), drawn as they
are by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T4 #1f6b45 8,30 4,24 8,18 18,16 28,20 32,27 27,32 18,33 8,30 [grande boucle du noeud]
T4 #2f9a5c 12,34 15,25 22,18 30,16 [brin qui croise]
T1 #6fd58a 7,28 5,24 9,19 17,17 [arête claire]
P #c2408c 27,18 33,14 40,7 43,14 42,22 34,20 [cornet avant]
P #ffe0f2 39,8 43,14 42,21 39,15 [gorge du cornet]
P #ff7cc0 16,17 15,11 9,4 17,6 21,1 23,7 28,6 22,12 20,17 [crête : cornet dressé]
P #ffe0f2 18,5 21,5 23,7 22,9 19,10 17,8 [gorge de la crête]
T2 #2f9a5c 7,29 2,31 1,27 3,25 [vrille de queue]
E #8a4a1c 14,21 23,30 [logement du coeur]
E #ff7cc0 15,22 22,29 [coeur]
E #ffe0f2 17,23 20,26 [point blanc]
"""

KNOT = ("grande boucle du noeud", "brin qui croise", "arête claire")
HORN = ("cornet avant", "gorge du cornet")
TOP = ("crête : cornet dressé", "gorge de la crête")
TAIL = "vrille de queue"
HEART = ("logement du coeur", "coeur", "point blanc")
BODY = KNOT + HEART + (TAIL,)
NECK, TOP_FOOT, MID = (30.0, 18.0), (18.0, 17.0), (18.0, 25.0)
PALE, DARK, WILT = "#fff2b0", "#1f6b45", "#6e1f52"


def squash(px, h=33.0):
    """The whole beast lower by `px` pixels, its foot on the ground (y 33)."""
    return ("*", scale((18, 33), 1, (h - px) / h))


def liane(segs, col=DARK, w=4):
    """The vine lying flat on the ground (y 33), in pieces: [(x0, x1), ...]."""
    return [Tm(w, col, [(a, 32), (b, 32)], "liane à plat") for a, b in segs]


class Volubile(Bete):
    ID = "volubile"
    W, H = 65, 41                      # the fiche's 46x36 widened: its tail falls left when it dies, its horn reaches x 50 when it blows
    BOX = (18, 21, 36, 39)             # the fiche's box (x 11..29, y 16..34) moved with the drawing: pivot [27, 39]
    SHIFT = (7, 5)
    MARKS = lis(DESSIN)
    COEUR = HEART
    CRETE = {"crête : cornet dressé": [(16, 17), (14, 10), (6, 0), (16, 2), (21, -3), (24, 3), (31, 2), (23, 11), (20, 17)],   # 18 wide, 4 higher
             "gorge de la crête": [(17, 0), (22, 0), (25, 3), (23, 6), (19, 7), (16, 4)]}                                                   # its throat 2 px bigger

    def rangees(self):
        F = self.f
        wide = (KNOT, scale(MID, 1.06, 1))
        tail_up = (TAIL, where(lambda x, y: x < 5, move(0, -2)))
        idle = [F(), F(moves=[wide], coeur=1), F(moves=[(HORN, move(-1, 0)), (TOP, move(0, -1))]),
                F(moves=[(HORN, move(-1, 0)), (TOP, move(0, -1))]), F(), F(moves=[tail_up])]
        walk = [F(moves=[squash(2)]),
                F(tilt=10, center=(18, 33), moves=[(TAIL, where(lambda x, y: x < 5, move(-1, 1)))]),
                F(moves=[(KNOT, where(lambda x, y: x > 20, move(3, 0))), (HORN, move(3, 0)), (TOP, move(1, 0)), (HEART, move(1, 0))]),
                F(dy=-1, moves=[(KNOT, where(lambda x, y: x < 16, move(2, 0))), (HORN, move(2, 0)), (TOP, move(1, 0)), (HEART, move(1, 0))]),
                F(moves=[(TAIL, where(lambda x, y: x < 5, move(2, 0)))]),
                F(moves=[squash(1)])]
        back = (HORN, move(-2, 0))
        blown = (HORN, scale(NECK, 1.25))
        ball = lambda x, y: Em("#ff7cc0", x, y, x + 3, y + 3, "boule rose")  # noqa: E731
        tele = [F(moves=[back], coeur=1),
                F(moves=[back], coeur=1, add=[ball(21, 17)]),
                F(moves=[back], coeur=2, crete=0.5, add=[ball(27, 15)]),
                F(moves=[blown], coeur=2, crete=1),
                F(dx=1, moves=[blown], coeur=2, crete=1, cols={"gorge du cornet": PALE})]
        puff = [Em("#ff7cc0", 48, 10, 52, 14, "volute"), Em("#ffe0f2", 49, 11, 50, 12, "volute")]
        attack = [F(moves=[(HORN, chain(scale(NECK, 1.25), move(3, 0)))], coeur=2, crete=1, add=puff),
                  F(moves=[(HORN, chain(scale(NECK, 1.35), move(1, 0))), (BODY, move(-2, 0)), (TOP, move(-2, 0))], coeur=1, crete=0.5),
                  F(moves=[(HORN, scale(NECK, 0.9))]),
                  F()]
        droop = [(KNOT, scale(MID, 1.1, 1.05)), (HORN, turn(NECK, 55)), (TOP, turn(TOP_FOOT, -55))]
        sway = lambda d: [(HORN + TOP, move(d, 0))]  # noqa: E731
        dizzy = [F(moves=droop), F(moves=droop + sway(-2)), F(moves=droop, cols={"coeur": "#c2408c"}), F(moves=droop + sway(2))]
        hurt = [F(dx=-3, moves=[(HORN, scale(NECK, 0.7, 0.75)), (TOP, scale(TOP_FOOT, 0.75, 1))]),
                F(moves=[(TOP, turn(TOP_FOOT, -22))])]
        # death: the knot loosens, opens into one length, lies flat over 30 pixels, its horns lying, then the vine breaks in three
        horn_down = (HORN, chain(turn(NECK, 10), move(1, 10)))   # still on the vine's end
        top_down = (TOP, chain(turn(TOP_FOOT, -90), move(0, 9), scale((10, 33), 1, 0.55)))   # lying flat on the ground
        heart_down = (HEART, chain(scale((18.5, 25.5), 0.7), move(0, 4)))
        lying = dict(hide=KNOT + (TAIL,), moves=[horn_down, top_down, heart_down])
        death = [F(moves=[(KNOT, scale(MID, 1.12, 1.05))]),
                 F(coeur=-1, moves=[(KNOT + (TAIL,), scale((18, 33), 1.3, 0.6)), (HORN, chain(turn(NECK, 20), move(2, 5))),
                                    (TOP, chain(turn(TOP_FOOT, -40), move(-1, 6))), (HEART, move(0, 3))]),
                 F(coeur=-2, under=liane([(4, 34)]) + liane([(12, 28)], "#2f9a5c", 2), **lying),
                 F(coeur=-2, under=liane([(4, 34)]) + liane([(12, 28)], "#2f9a5c", 2),
                   **dict(lying, moves=[(HORN, chain(turn(NECK, 10), move(7, 10))), top_down, heart_down])),
                 F(coeur=-2, under=liane([(4, 34)]) + liane([(12, 28)], "#2f9a5c", 2), cols={TOP: WILT},
                   **dict(lying, moves=[(HORN, chain(turn(NECK, 10), move(7, 10))), top_down, heart_down])),
                 F(coeur=-2, under=liane([(3, 10), (16, 22), (28, 35)]), cols={TOP + HORN: WILT},
                   **dict(lying, moves=[(HORN, chain(turn(NECK, 10), move(7, 10))), top_down, heart_down])),
                 self.vide(liane([(6, 14), (24, 31)]) + [Pm(WILT, [(36, 33), (39, 29), (42, 33), (39, 34)], "cornet fané")]),
                 self.vide(liane([(14, 21)]) + [Pm("#ff7cc0", [(30, 33), (32, 30), (34, 33), (32, 34)], "pétale")])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(2, "footstep")]),
            clip("telegraph", tele, durations=[0.14, 0.15, 0.15, 0.15, 0.16]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("dizzy", dizzy, fps=6, loop=True),
            clip("hurt", hurt, fps=12),
            clip("death", death, fps=10),
        ]


emit(Volubile, __name__)
