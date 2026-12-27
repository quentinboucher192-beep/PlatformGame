"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Cétoine (32x24, box 16x12), a rose chafer of the vault: a green
shell with a shining streak, two pale wings that come out from under it when it flies, six dark legs tucked in, an amber heart under its
head. It hovers, then rams Nova head first (« Coup de cétoine ») — further from the Seuil, twice in a row. Drawn by the kit
om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #2b1d1a 12,17 10,20 [patte 1]
T1 #2b1d1a 16,18 15,21 [patte 2]
T1 #2b1d1a 20,17 22,20 [patte 3]
P #cfe8c0 14,10 7,4 4,6 9,11 [aile gauche]
P #cfe8c0 18,10 22,3 25,5 21,11 [aile droite]
E #1f6b45 8,9 24,19 [carapace]
E #2f9a5c 9,9 21,17 [élytre]
T1 #b9f5a8 11,11 18,11 [reflet]
T1 #143d2c 15,9 15,18 [suture]
E #143d2c 21,11 27,17 [tête]
P #1f6b45 26,12 29,10 28,13 [crête : corne]
E #8a4a1c 21,12 25,16 [logement du coeur]
E #ffc24a 22,13 24,15 [coeur]
E #fff2b0 22,13 22,13 [point blanc]
"""

WINGS = ("aile gauche", "aile droite")
LEGS = ("patte 1", "patte 2", "patte 3")
ROOT = (16.0, 10.0)


class Cetoine(Bete):
    ID = "cetoine"
    W, H = 32, 26
    BOX = (8, 9, 24, 21)               # x 8..24, y 9..21: pivot [16, 21]
    SHIFT = (0, 2)
    CENTER = (16, 15)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : corne": [(26, 12), (30, 8), (28, 13)]}

    def rangees(self):
        F = self.f
        beat = lambda d: [("aile gauche", turn(ROOT, -d)), ("aile droite", turn(ROOT, d))]  # noqa: E731
        tuck = [(LEGS, toward((16, 14), 0.4))]
        idle = [F(moves=beat(0) + tuck), F(dy=-1, moves=beat(22) + tuck), F(dy=-1, coeur=1, moves=beat(30) + tuck), F(moves=beat(8) + tuck)]
        move_ = [F(tilt=6, moves=beat(-8) + tuck), F(tilt=6, dy=-1, moves=beat(24) + tuck), F(tilt=4, dy=-1, moves=beat(34) + tuck), F(tilt=6, moves=beat(6) + tuck)]
        tele = [F(dx=-1, tilt=-6, moves=beat(10) + tuck), F(dx=-2, tilt=-8, moves=beat(26) + tuck, coeur=1, crete=0.5),
                F(dx=-2, tilt=-10, moves=beat(34) + tuck, coeur=2, crete=1), F(dx=-3, tilt=-10, moves=beat(16) + tuck, coeur=2, crete=1, cols={"reflet": "#eafff4"})]
        attack = [F(dx=2, tilt=4, moves=beat(-20) + tuck, coeur=2, crete=1), F(dx=1, moves=beat(-10) + tuck, coeur=1, crete=1),
                  F(moves=beat(20) + tuck, coeur=1, crete=0.5), F(moves=tuck)]
        hurt = [F(dx=-2, tilt=-20, coeur="h", moves=beat(-10)), F(dx=-1, tilt=-8, moves=tuck), F(moves=tuck)]
        dead = {("carapace", "élytre"): "#143d2c"}
        death = [F(coeur=1, tilt=-20, moves=beat(-20), add=[fente([(12, 11), (15, 14), (13, 17)])]),
                 F(coeur=-1, dy=3, tilt=-90, moves=beat(-30), keep={WINGS: 0.5}),
                 F(coeur=-2, dy=4, tilt=-180, cols=dead, hide=WINGS),
                 self.vide([eclat("#1f6b45", (12, 23)), eclat("#2f9a5c", (19, 23), 0.4), eclat("#143d2c", (15, 23), -0.2)]),
                 self.vide([eclat("#1f6b45", (14, 23), -0.3)])]
        return [
            clip("idle", idle, fps=12),
            clip("move", move_, fps=14),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Cetoine, __name__)
