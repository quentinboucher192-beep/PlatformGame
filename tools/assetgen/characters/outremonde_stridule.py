"""Outremonde, les Galeries de poussière: La Stridule (38x32, box 18x14), a cricket of the galleries: a fawn body under two wing cases
of old moth powder, a round head with one pale eye, two long antennae swept back, a great hind leg folded like a spring, a lavender
heart on its flank. Its song goes out in a ring (the engine's « ring »): it lifts its wing cases and rubs them; it also leaps. Drawn
by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
T1 #5c4434 25,12 27,6 24,1 [antenne : loin]
T1 #5c4434 20,19 22,22 21,25 [patte : loin]
T1 #5c4434 13,18 10,11 8,25 [patte : loin]
P #86664e 9,17 12,14 18,13 24,14 26,16 25,20 18,21 11,21 [corps]
P #b08e6e 10,16 13,13 22,13 20,17 12,18 [aile]
T1 #d8c0a0 13,14 19,14 [aile : reflet]
E #86664e 23,12 29,19 [tête]
E #eef0ff 26,14 27,15 [oeil]
E #1a1820 27,15 27,15 [oeil : pupille]
T1 #5c4434 29,18 30,19 [mâchoire]
T1 #5c4434 26,12 30,6 32,2 [antenne]
E #5c4434 15,16 18,19 [logement du coeur]
E #c8d0ff 16,17 17,18 [coeur]
E #eef0ff 16,17 16,17 [point blanc]
P #b08e6e 11,18 15,9 17,10 14,19 [cuisse]
T1 #5c4434 16,10 9,24 [jambe]
T1 #5c4434 9,24 7,25 [jambe]
T1 #86664e 22,20 24,25 [patte]
T1 #86664e 19,20 18,25 [patte]
"""

FEET = (17, 25)
UPPER = ("corps", "aile", "tête", "oeil", "mâchoire", "antenne", "logement du coeur", "coeur", "point blanc", "cuisse")
PALE, DUSTY, FAWN = "#eef0ff", "#9c8c78", "#d8c0a0"


def chant(k):
    """Its song: `k` arcs of sound off its wing cases (drawn bare: an effect)."""
    out = []
    for i in range(k):
        r = 3 + 3 * i
        out.append(Tm(1, "#c8d0ff", [(14 - r // 2, 10 - r), (16, 9 - r), (18 + r // 2, 10 - r)], "chant", bare=True))
    return out


class Stridule(Bete):
    ID = "stridule"
    REGION = "galeries"
    W, H = 38, 32
    SHIFT = (2, 6)                         # room for the antennae and the leap
    BOX = (10, 18, 28, 32)                 # x 10..28, y 18..32: pivot [19, 32]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        crouch = lambda k: [(UPPER, move(0, k))]  # noqa: E731
        ant = lambda deg: [(("antenne",), turn((26, 12), deg))]  # noqa: E731
        wings = lambda deg: [(("aile",), turn((12, 17), -deg))]  # noqa: E731
        kick = lambda k: [(("jambe",), turn((16, 10), 25 * k)), (("cuisse",), turn((12, 18), 12 * k))]  # noqa: E731
        idle = [F(), F(moves=ant(4)), F(moves=ant(8), coeur=1), F(moves=ant(4) + crouch(0.5)), F()]
        hop = [F(moves=crouch(1)), F(dy=-3, moves=kick(1) + ant(-8)), F(dy=-5, moves=kick(1) + ant(-10)), F(dy=-3, moves=kick(0.5)), F(moves=crouch(1))]
        tele = [F(moves=crouch(1) + wings(10), coeur=1), F(moves=crouch(1) + wings(20) + ant(-6), coeur=1),
                F(moves=crouch(1) + wings(25) + ant(-10), coeur=2), F(dx=tremble(3, 4), moves=crouch(1) + wings(25) + ant(-10), coeur=2)]
        attack = [F(moves=wings(30), coeur=2, add=chant(1)), F(moves=wings(18), coeur=2, add=chant(2)),
                  F(moves=wings(30), coeur=1, add=chant(3)), F(moves=wings(8))]
        hurt = [F(dx=-2, coeur="h", moves=ant(12), add=miettes(FAWN, [(6, 8), (10, 5)])), F(dx=-1)]
        dull = {"corps": "#5c4434", "aile": "#86664e", "tête": "#5c4434", "cuisse": "#86664e", "oeil": "#5a5c8c"}
        flip = lambda k: [("*", chain(turn(FEET, -25 * k), move(0, 2 * k)))]  # noqa: E731
        death = [F(dx=-1, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=flip(0.5)), F(coeur=-2, cols=dull, moves=flip(1.0), keep={"antenne": 0.5}),
                 F(coeur=-2, cols=dull, moves=flip(1.0), keep={"*": 0.4}),
                 self.vide(poussiere(DUSTY, [(10, 25), (17, 24), (24, 25)]) + poussiere(FAWN, [(14, 23), (20, 25)]))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", hop, fps=10, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.2, 0.22, 0.24, 0.24]),
            clip("attack", attack, durations=[0.2, 0.25, 0.3, 0.35], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Stridule, __name__)
