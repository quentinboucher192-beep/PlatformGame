"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): la Chapardune (44x36, box 14x14), a thieving
jerboa of pale clay: a round body with a salt-white belly, two immense ears, a long tail ending in a dark tuft, long hind legs
on long feet, two small quick hands, an amber heart on its chest. It snatches one of Nova's powers with a swipe of its paw
(« Larcin », « stealPower ») and bounds away (« Bond de gerboise »: the second beat of its attack clip); it digs into the
sand in a puff and comes out elsewhere (teleport_out, teleport_in). Drawn by the kit
om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T1 #b3543a 13,23 9,24 6,23 4,20 3,16 [queue]
E #7f3527 0,11 4,16 [queue : pompon]
E #d98062 1,12 3,14 [queue : pompon clair]
P #b3543a 22,13 23,4 26,1 28,3 27,8 25,14 [oreille : loin]
T2 #b3543a 21,22 23,26 21,27 [main : loin]
E #d98062 11,16 22,26 [corps]
E #f2b594 12,16 20,21 [corps : clair]
E #f3e7da 16,21 22,26 [ventre]
E #d98062 9,19 17,26 [cuisse]
E #f2b594 10,19 15,23 [cuisse : clair]
P #b3543a 8,26 20,26 20,27 8,27 [pied]
T1 #f3e7da 17,27 20,27 [pied : orteils]
E #d98062 18,10 27,19 [tête]
E #f2b594 19,11 25,15 [tête : clair]
E #f3e7da 23,16 27,19 [museau]
E #4d1f1c 27,16 27,16 [museau : nez]
P #d98062 19,13 15,6 15,2 18,0 21,3 22,12 [oreille : près]
P #f2b594 19,11 16,6 16,3 18,2 20,4 21,10 [oreille : creux]
E #1a0d16 22,12 24,15 [oeil]
E #ffffff 22,12 22,12 [oeil : reflet]
T1 #b3543a 23,21 25,22 [main : près]
E #a34a0e 16,20 19,23 [logement du coeur]
E #f7b548 17,21 18,22 [coeur]
E #fff0c0 17,21 17,21 [point blanc]
"""

EARS = ("oreille",)
EAR_ROOT = (21, 13)
TAIL = ("queue",)
TAIL_ROOT = (13, 23)
HANDS = ("main",)
HIND = ("cuisse", "pied")
UPPER = ("corps", "ventre", "tête", "museau", "oreille", "oeil", "main") + HEART
CLAY, DARK, SALT = "#d98062", "#b3543a", "#f3e7da"


class Chapardune(Bete):
    ID = "chapardune"
    REGION = "sables"
    W, H = 44, 36
    SHIFT = (6, 8)
    BOX = (17, 22, 31, 36)                 # x 17..31, y 22..36 (the drawing moved by SHIFT): pivot [24, 36]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        ears = lambda d: [(EARS, turn(EAR_ROOT, d))]  # noqa: E731
        tail = lambda d: [(TAIL, turn(TAIL_ROOT, d))]  # noqa: E731
        paw = lambda dx, dy: [(HANDS, move(dx, dy))]  # noqa: E731
        crouch = lambda k: [(UPPER + TAIL, move(0, k)), ("cuisse", scale((13, 26), 1.0 + 0.05 * k, 1.0 - 0.08 * k))]  # noqa: E731
        stretch = lambda k: [(("pied",), where(lambda x, y: x < 16, move(-k, 0))), ("cuisse", scale((13, 26), 1.0, 1.0 + 0.06 * k))]  # noqa: E731
        idle = [F(), F(moves=ears(-6) + tail(-6)), F(moves=ears(-6) + tail(-10) + crouch(1), coeur=1), F(moves=ears(4) + tail(-4)),
                F(moves=ears(0) + tail(4) + paw(0, -1)), F(moves=tail(2))]
        # The hops: it crouches, springs (hind legs long, tail straight back), flies, lands.
        walk = [F(moves=crouch(2) + ears(8) + tail(10)), F(dy=-3, tilt=-10, moves=stretch(2) + ears(14) + tail(-6)),
                F(dy=-5, tilt=-4, moves=ears(16) + tail(-14) + paw(1, 0)), F(dy=-3, tilt=8, moves=ears(10) + tail(-10) + paw(1, 1)),
                F(moves=crouch(1) + ears(4) + tail(6))]
        # The swipe: it crouches, ears laid back, its near hand drawn back; then the paw shoots out and snatches.
        tele = [F(moves=crouch(1) + ears(10) + paw(-1, 0), coeur=1), F(moves=crouch(2) + ears(18) + paw(-2, -1) + tail(10), coeur=1),
                F(moves=crouch(2) + ears(24) + paw(-2, -2) + tail(14), coeur=2), F(dx=-1, moves=crouch(2) + ears(24) + paw(-2, -2) + tail(14), coeur=2)]
        grab = [Tm(1, SALT, [(26, 17), (29, 19), (29, 22)], "griffure")]
        attack = [F(dx=2, tilt=3, moves=paw(4, -1) + ears(20) + tail(-10), coeur=2, add=grab),
                  F(dx=2, tilt=4, moves=paw(3, 0) + ears(12), coeur=1),
                  # the second beat: the bound away
                  F(moves=crouch(2) + ears(8) + tail(10)), F(dy=-4, tilt=-10, moves=stretch(2) + ears(16) + tail(-8)),
                  F(dy=-3, tilt=6, moves=ears(10) + tail(-8)), F(moves=crouch(1))]
        hurt = [F(dx=-2, tilt=-10, coeur="h", moves=ears(26) + tail(14)), F(dx=-1, moves=ears(10)), F()]
        dull = {"corps": DARK, "cuisse": DARK, "tête": DARK, "oreille : près": DARK, "corps : clair": CLAY, "cuisse : clair": CLAY,
                "tête : clair": CLAY, "oreille : creux": CLAY}
        shut = {"oeil": "#7f3527"}
        flat = lambda k: [(UPPER, scale((16, 27), 1.0 + 0.1 * k, 1.0 - 0.15 * k))]  # noqa: E731
        gone = dict(cols=dict(dull, **shut), hide=("oeil : reflet",))
        death = [F(dx=-2, tilt=-6, coeur="h", moves=ears(24)),
                 F(coeur=-1, cols=shut, moves=crouch(2) + ears(-30) + tail(-20)),
                 F(coeur=-1, moves=crouch(2) + flat(1) + ears(-60) + tail(-30), **gone),
                 F(coeur=-2, moves=crouch(2) + flat(2) + ears(-75) + tail(-34), keep={"*": 0.6}, **gone),
                 F(coeur=-2, moves=crouch(2) + flat(2) + ears(-80) + tail(-34), keep={"*": 0.3}, **gone),
                 self.vide([nuage(18, 27, 4)] + sable([(12, 26), (24, 27)]))]
        # Its « teleport » power (data/enemies/chapardune.json): it digs into the sand in a puff and comes out beside Nova.
        puff = lambda: self.vide([nuage(18, 27, 4), nuage(12, 25, 2)] + sable([(10, 27), (16, 26), (25, 27)]))  # noqa: E731
        out = [F(moves=crouch(2) + ears(18) + tail(10)), F(moves=crouch(2) + flat(1) + ears(24), keep={"*": 0.6}),
               F(moves=crouch(2) + flat(2) + ears(28), keep={"*": 0.25}, add=sable([(12, 27), (24, 27)])), puff()]
        come = [puff(), F(moves=crouch(2) + flat(2) + ears(28), keep={"*": 0.3}, add=sable([(12, 27), (24, 27)])),
                F(moves=crouch(1) + ears(16), keep={"*": 0.65}), F(moves=ears(4) + tail(-4))]
        return [
            clip("idle", idle, fps=7),
            clip("walk", walk, fps=10, events=[(1, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.08, 0.1, 0.1, 0.12]),
            clip("attack", attack, durations=[0.06, 0.08, 0.08, 0.12, 0.12, 0.1], events=[(0, "hit")]),
            clip("teleport_out", out, durations=[0.08, 0.1, 0.1, 0.12], loop=False),
            clip("teleport_in", come, durations=[0.08, 0.1, 0.1, 0.12], loop=False),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.14, 0.16, 0.3]),
        ]


emit(Chapardune, __name__)
