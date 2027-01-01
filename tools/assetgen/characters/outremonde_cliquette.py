"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): la Cliquette (44x30, box 14x12), a cricket of white
salt: a pale bony body banded with grey, wing cases on its back grown with little crystals of salt, a round head with a dark eye, two
long antennae, two big hind legs of a jumper folded high, four short legs, a fulgur heart
on its flank. One clip `attack` for its two blows: it lifts its wing cases and rasps them (« Crissement »: three notes of salt, « fire »),
and springs on its hind legs (« Saut de sel », « hit »). Struck, it bursts into a spray of salt crystals. Drawn by the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T1 #5d4a5e 17,24 15,27 [patte : loin]
T1 #9a8796 28,18 29,12 27,7 23,4 [antenne : arrière]
P #9a8796 11,22 14,19 21,19 26,20 27,23 24,26 15,26 [corps]
P #d3c2c0 12,22 15,20 21,20 25,21 25,23 23,24 15,24 [corps : clair]
T1 #b8a5a8 14,25 23,25 [corps : anneau]
T1 #9a8796 18,21 18,24 [corps : segment]
T1 #9a8796 21,21 21,24 [corps : segment]
E #b8a5a8 24,17 30,23 [tête]
E #d3c2c0 25,17 28,19 [tête : reflet]
E #1a0d16 27,19 28,20 [oeil]
E #f3e7da 28,19 28,19 [oeil : reflet]
T1 #5d4a5e 29,22 31,24 [bouche]
T1 #9a8796 29,19 33,15 38,13 [antenne : avant]
T1 #5d4a5e 26,24 27,27 [patte : avant]
T1 #5d4a5e 23,25 22,27 [patte : milieu]
P #b8a5a8 11,21 14,18 21,17 25,17 26,19 20,20 14,21 [aile]
T1 #d3c2c0 14,19 22,18 [aile : reflet]
P #f3e7da 14,18 15,13 17,18 [aile : cristal]
T1 #9a8796 16,14 16,17 [aile : facette]
P #f3e7da 17,18 19,11 21,18 [aile : cristal]
T1 #9a8796 20,13 20,17 [aile : facette]
P #f3e7da 21,17 22,14 24,17 [aile : cristal]
T1 #b8a5a8 23,15 23,16 [aile : facette]
P #9a8796 19,24 15,25 10,18 9,13 11,12 16,19 [patte : cuisse]
T1 #d3c2c0 15,21 11,15 [patte : cuisse reflet]
T1 #5d4a5e 9,13 7,20 10,27 [patte : tibia]
T1 #5d4a5e 10,27 13,27 [patte : pied]
E #123634 15,21 18,24 [logement du coeur]
E #08f0e2 16,22 17,23 [coeur]
E #ffffff 16,22 16,22 [point blanc]
"""

HEAD = ("tête", "oeil", "bouche", "antenne : avant", "antenne : arrière")
WING = ("aile",)
HIND = ("patte : cuisse", "patte : cuisse reflet", "patte : tibia", "patte : pied")
FRONT = ("patte : avant", "patte : milieu", "patte : loin")
BODY = ("corps",) + HEAD + WING + HEART
WHOLE = BODY + HIND + FRONT
HINGE = (25, 18)
HIP = (17, 22)
NECK = (26, 22)
SALT, GREY = "#f3e7da", "#b8a5a8"


def note(x, y):
    """A note of salt that flies off (the « Crissement »): a speck and its glint."""
    return [Em(GREY, x, y, x + 1, y + 1, "note"), Px(SALT, (x, y), "note")]


class Cliquette(Bete):
    ID = "cliquette"
    REGION = "sables"
    W, H = 44, 30
    SHIFT = (2, 2)
    BOX = (15, 18, 29, 30)                 # x 15..29, y 18..30: pivot [22, 30] (the drawing moved by SHIFT)
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        up = lambda k: [(BODY + ("patte : cuisse", "patte : cuisse reflet"), move(0, -k))]  # noqa: E731
        lift = lambda deg: [(WING, turn(HINGE, deg))]  # noqa: E731
        feel = lambda a, b: [(("antenne : avant",), turn((29, 19), a)), (("antenne : arrière",), turn((28, 18), b))]  # noqa: E731
        crouch = [(BODY, move(0, 1)), (HIND, where(lambda x, y: y < 14, move(-1, 1)))]
        stretch = lambda k: [(("patte : tibia", "patte : pied"), where(lambda x, y: y > 20, move(-k, 0))),  # noqa: E731
                             (HIND, where(lambda x, y: y < 14, move(-k, k)))]
        step = lambda a: [(("patte : avant", "patte : loin"), where(lambda x, y: y > 25, move(a, 0))),  # noqa: E731
                          (("patte : milieu",), where(lambda x, y: y > 25, move(-a, 0)))]
        idle = [F(), F(moves=feel(-6, 3)), F(moves=up(1) + feel(-10, 5), coeur=1), F(moves=feel(-4, 2)), F(moves=lift(3))]
        walk = [F(moves=step(1) + feel(-4, 0)), F(moves=up(1) + step(0)), F(moves=step(-1) + feel(4, 2)), F(moves=up(1) + step(0))]
        # both blows: it crouches on its hind legs and lifts its crystal wing cases (the rasp), then springs
        tele = [F(moves=crouch + lift(8) + feel(-10, 0), coeur=1), F(moves=crouch + lift(16) + feel(-16, 4), coeur=1),
                F(moves=crouch + lift(22) + feel(-20, 6), coeur=2), F(dx=-1, moves=crouch + lift(26) + feel(-20, 6), coeur=2)]
        notes = lambda k: note(32 + 3 * k, 12 - k) + note(34 + 3 * k, 17) + note(32 + 3 * k, 22 + k)  # noqa: E731
        attack = [F(dx=1, moves=lift(30) + stretch(3) + feel(-24, 8), coeur=2, add=notes(0) + [nuage(10, 27, 2)]),
                  F(dx=2, dy=-3, tilt=-10, moves=lift(12) + stretch(4) + feel(-10, 10), coeur=1, add=notes(1)),
                  F(dx=1, dy=-2, tilt=-4, moves=stretch(2)), F(moves=crouch), F()]
        hurt = [F(dx=-2, coeur="h", moves=lift(10) + feel(10, -6), add=miettes(SALT, [(16, 11), (27, 12)])), F(dx=-1)]
        # struck, it bursts: a flash of salt, the body breaks up, crystals fly off in a ring and fall
        grey = {"corps : clair": GREY, "tête": GREY, "aile : cristal": "#d3c2c0"}
        shards = lambda k: [eclat(SALT, (20 + d * (3 + 3 * k), 21 - 2 * k + abs(d) * k), 0.5 * d, 2) for d in (-2, -1, 1, 2)]  # noqa: E731
        death = [F(dx=-1, coeur="h", moves=lift(12)),
                 F(coeur=-1, cols=grey, keep={"*": 0.7}, add=etincelles(SALT, (20, 21), 7, 8)),
                 F(coeur=-2, cols=grey, keep={"*": 0.35}, moves=lift(40), add=etincelles(SALT, (20, 20), 10, 8, 0.5) + shards(0)),
                 self.vide(shards(1) + etincelles(GREY, (20, 20), 12, 6)),
                 self.vide([eclat(SALT, (14, 27)), eclat(GREY, (20, 27), 0.4), eclat(SALT, (26, 27), -0.3), Px(SALT, (31, 27), "sel")]),
                 self.vide([eclat(GREY, (17, 27)), Px(SALT, (24, 27), "sel")])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.13, 0.14, 0.14]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.1, 0.1], events=[(0, "fire"), (1, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.06, 0.08, 0.1, 0.14, 0.2, 0.3]),
        ]


emit(Cliquette, __name__)
