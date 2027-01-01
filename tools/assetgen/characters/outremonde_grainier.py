"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): le Grainier (36x26, box 12x12), a sand flea as big
as a fist: a round humped body of sandstone banded with clay, a small bowed head with a dark eye and a short beak, two big hind legs
folded high like springs, four short front legs, a fulgur heart set in its hump. It never stops hopping (its walk is small jumps); its
« Ruade de sable » kicks the sand at Nova with its hind legs (a shot, « fire »), its « Morsure de puce » uses the same clip. Drawn by
the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
E #8a4a28 9,12 21,22 [corps : ombre]
E #c9783c 9,10 20,20 [corps]
E #d98f4c 11,10 18,15 [corps : reflet]
T1 #eaa85e 12,11 15,10 [corps : lumière]
T1 #b3543a 10,17 14,19 18,19 [corps : anneau]
T1 #b3543a 17,11 19,15 [corps : anneau haut]
P #7f3527 19,14 22,13 25,15 26,18 24,20 20,20 [tête]
T1 #b3543a 20,15 23,14 [tête : reflet]
T1 #4d1f1c 25,19 27,21 [tête : rostre]
E #1a0d16 22,16 23,17 [oeil]
E #f3e7da 23,16 23,16 [oeil : reflet]
T1 #4d1f1c 21,20 23,23 [patte : avant]
T1 #4d1f1c 17,21 17,23 [patte : milieu]
P #7f3527 14,19 11,20 6,13 5,9 7,8 12,14 [patte : cuisse]
T1 #b3543a 11,16 7,10 [patte : cuisse reflet]
T1 #4d1f1c 5,9 3,15 6,22 [patte : tibia]
T1 #4d1f1c 6,22 9,22 [patte : pied]
E #4a2418 12,12 15,15 [logement du coeur]
E #08f0e2 13,13 14,14 [coeur]
E #ffffff 13,13 13,13 [point blanc]
"""

PIVOT = (16, 24)
BODY = ("corps", "tête", "oeil") + HEART
HIND = ("patte : cuisse", "patte : cuisse reflet", "patte : tibia", "patte : pied")
FRONT = ("patte : avant", "patte : milieu")
HIP = (13, 18)
PALE = "#f3e7da"


class Grainier(Bete):
    ID = "grainier"
    REGION = "sables"
    W, H = 36, 26
    SHIFT = (2, 2)
    BOX = (12, 14, 24, 26)                 # x 12..24, y 14..26: pivot [18, 26] (the drawing moved by SHIFT)
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        up = lambda k: [(BODY + ("patte : cuisse", "patte : cuisse reflet"), move(0, -k))]  # noqa: E731
        # the hind leg unfolds: its foot stays on the ground (or trails behind, in the air), the knee comes down and back
        kick = lambda k: [(("patte : tibia", "patte : pied"), where(lambda x, y: y > 20, move(-k, 0))),  # noqa: E731
                          (("patte : cuisse", "patte : cuisse reflet", "patte : tibia"), where(lambda x, y: y < 13, move(-k // 2, k // 2)))]
        tuck = [(FRONT, where(lambda x, y: y > 21, move(1, -1)))]
        idle = [F(), F(moves=[(BODY, move(0, 1))]), F(coeur=1), F(moves=[(("tête", "oeil"), move(0, 1))]), F()]
        # the walk: small hops (crouch, the spring, in the air, the landing)
        crouch = [(BODY + ("patte : cuisse", "patte : cuisse reflet"), move(0, 1)), (HIND, where(lambda x, y: y < 13, move(-1, 1)))]
        walk = [F(moves=crouch),
                F(dy=-2, moves=kick(2) + tuck, add=[nuage(8, 23, 2)]),
                F(dy=-4, tilt=-8, moves=kick(3) + tuck),
                F(dy=-3, tilt=4, moves=tuck),
                F(dy=-1, tilt=6),
                F(moves=crouch, add=[nuage(18, 23, 2)])]
        # the ruade: it bows its head to the ground and raises its rump, then its hind legs spring up and over its back, throwing a
        # spray of sand forward at Nova (the engine fires from origin [4, -6], above its head)
        bow = lambda deg: [(BODY + HIND + FRONT, turn((22, 23), deg))]  # noqa: E731
        swing = lambda deg: [(HIND, turn(HIP, deg))]  # noqa: E731
        tele = [F(moves=bow(6) + swing(-8), coeur=1), F(moves=crouch + bow(10) + swing(-14), coeur=1),
                F(moves=crouch + bow(14) + swing(-18), coeur=2, add=sable([(5, 23)])), F(dx=-1, moves=crouch + bow(14) + swing(-18), coeur=2, add=sable([(4, 23)]))]
        spray = lambda pts: sable(pts, "#d98f4c") + sable([(x + 1, y + 2) for x, y in pts[:2]])  # noqa: E731
        attack = [F(dx=1, moves=bow(8) + swing(60), coeur=2, add=spray([(10, 6), (14, 5), (8, 9)]) + [nuage(6, 23, 3)]),
                  F(dx=1, moves=bow(4) + swing(35), coeur=1, add=spray([(19, 4), (23, 6), (16, 7)])),
                  F(moves=swing(10), add=spray([(27, 7), (29, 10)])), F()]
        hurt = [F(dx=-2, dy=-1, tilt=-10, coeur="h", add=sable([(8, 9), (22, 10)], PALE)), F(dx=-1)]
        dull = {"corps": "#8a4a28", "corps : reflet": "#c9783c", "corps : lumière": "#d98f4c", "tête": "#7f3527", "tête : reflet": "#b3543a"}
        flip = lambda deg, dy=0: [(BODY + HIND + FRONT + ("patte : cuisse reflet", "corps : anneau"), chain(turn((15, 17), deg), move(0, dy)))]  # noqa: E731
        twitch = lambda k: [(HIND + FRONT, where(lambda x, y: y < 14, move(k, 0)))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull),
                 F(coeur=-1, cols=dull, moves=flip(-90, 1)),
                 F(coeur=-2, cols=dull, moves=flip(-180, 3) + twitch(1)),
                 F(coeur=-2, cols=dull, moves=flip(-180, 3) + twitch(-1), keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, moves=flip(-180, 3), keep={"*": 0.3}, add=sable([(10, 23), (20, 23)])),
                 self.vide(sable([(12, 23), (18, 23)], "#8a4a28"))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=12, events=[(0, "footstep"), (5, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Grainier, __name__)
