"""Outremonde, les Racines suspendues (second wave « à rôle »): the Greffon (58x48, box 14x26), a grafted Y: a branch sawn clean on the
left, the graft and its green bud on the right, three turns of pale binding; it hops, and a thread of amber links it to its twin. Its marks
are those of its fiche (atelier_outremonde/racines_roles/fiches/greffon.md), drawn as they are by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #4a3228 14,24 9,17 3,9 8,4 14,12 18,20 [branche coupée (arrière)]
P #e9e2c4 3,9 8,4 10,6 5,11 [coupe nette, bois clair]
P #6e4b36 17,22 20,14 26,8 30,11 25,17 22,24 [branche greffée (avant)]
P #6fd58a 25,9 26,2 30,5 34,2 33,9 29,12 [crête : bourgeon à deux feuilles]
P #b9f5a8 27,8 28,5 31,7 29,10 [bourgeon clair]
P #4a3228 13,23 23,23 23,34 28,38 20,38 18,36 15,38 8,38 13,34 [tronc et pied d'un seul bloc]
P #6e4b36 13,24 16,24 16,34 12,36 14,33 [joue claire]
T1 #e9e2c4 12,22 23,20 [ligature 1]
T1 #cfe8c0 12,24 23,22 [ligature 2]
T1 #e9e2c4 13,20 22,18 [ligature 3]
E #8a4a1c 14,25 22,33 [logement du coeur]
E #ffc24a 15,26 21,32 [coeur]
E #fff2b0 16,27 18,29 [point blanc]
"""

BACK = ("branche coupée (arrière)", "coupe nette, bois clair")
BUD = ("crête : bourgeon à deux feuilles", "bourgeon clair")
FRONT = ("branche greffée (avant)",) + BUD
TIES = ("ligature 1", "ligature 2", "ligature 3")
TRUNK = ("tronc et pied d'un seul bloc", "joue claire") + TIES + ("logement du coeur", "coeur", "point blanc")
FOOT = (18.0, 38.0)
PALE = "#fff2b0"


def squash(px, h=36.0):
    """The whole body lower by `px` pixels (negative: stretched), its foot on the ground."""
    return ("*", scale(FOOT, 1, (h - px) / h))


class Greffon(Bete):
    ID = "greffon"
    W, H = 58, 48                      # the fiche's 36x40, wider and higher: it leaps 5 pixels high, leaning by 20 degrees, and falls
    BOX = (17, 20, 31, 46)             # the fiche's box (x 11..25, y 12..38) moved with the drawing: pivot [24, 46]
    SHIFT = (6, 8)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : bourgeon à deux feuilles": [(25, 9), (24, 0), (29, 5), (35, 0), (33, 9), (29, 12)]}   # 6 to 10 high, spread

    def rangees(self):
        F = self.f
        spread = [(BACK, move(-1, 0)), (FRONT, move(1, 0))]
        idle = [F(), F(moves=[(BUD, move(0, 1))]), F(moves=spread, coeur=1), F(moves=spread), F(moves=[(BUD, move(0, -1))]), F()]
        foot = lambda d: ("tronc et pied d'un seul bloc", where(lambda x, y: x >= 24 and y >= 37, move(d, 0)))  # noqa: E731
        walk = [F(moves=[foot(2)]), F(dy=-2, moves=[foot(-1)]), F(dy=-3, moves=[(BUD, chain(turn((27, 10), -45), move(-2, 1)))]),
                F(dy=-2), F(moves=[squash(1)]), F()]
        close = [(BACK, move(3, 1)), (FRONT, move(-3, 1))]
        lit = {TIES: PALE}
        glow = [Tm(2, PALE, [(12, 22), (23, 20)], "ligature claire"), Tm(2, PALE, [(12, 25), (23, 23)], "ligature claire")]
        tele = [F(dx=-1), F(dx=-1, moves=[squash(3)], coeur=1, crete=0.5), F(dx=-1, moves=close + [squash(3)], coeur=1, crete=0.5),
                F(dx=-1, moves=close + [squash(3)], coeur=2, crete=1, cols=lit, add=glow),
                F(dx=0, moves=close + [squash(3)], coeur=2, crete=1, cols=lit, add=glow)]
        aim = [(FRONT, turn((21, 23), 16)), (BACK, turn((14, 24), -24))]   # leaning forward: the bud thrust level, the sawn branch kept back
        attack = [F(tilt=14, dy=-1, center=(18, 30), moves=[squash(-4)] + aim, coeur=2, crete=1, cols=lit),
                  F(tilt=20, dy=-5, dx=2, center=(18, 24), moves=[squash(-2)] + aim, coeur=2, crete=1),
                  F(tilt=14, dy=-5, dx=3, center=(18, 24), moves=[squash(-2)] + aim, coeur=1, crete=0.5),
                  F(moves=[squash(2)])]
        # LYING (the 5 s it stays down): the Y splayed flat, its two branches on the ground over 26 pixels, the cut and the binding the only light spots
        lying = dict(moves=[squash(14), (BACK, chain(turn((14, 24), -62), move(-1, 2))), (FRONT, chain(turn((21, 23), 66), move(1, 2)))], coeur=-1,
                     cols={TIES + ("coupe nette, bois clair",): PALE, BUD: "#2f9a5c", "bourgeon clair": "#2f9a5c"})
        hurt = [F(tilt=-8, moves=[(BACK + FRONT, turn((18, 23), -14))], coeur=-1),
                F(tilt=-5, moves=[(BUD, turn((26, 11), 50))]),
                F(**lying)]
        broken = [Tm(1, "#e9e2c4", [(12, 22), (15, 21)], "ligature rompue"), Tm(1, "#e9e2c4", [(20, 20), (23, 19)], "ligature rompue"),
                  Tm(1, "#cfe8c0", [(12, 25), (14, 25)], "ligature rompue")]
        dead = {BUD: "#143d2c"}
        fell_back = (BACK, chain(turn((14, 24), -38), move(4, 12)))         # lying whole on the left, its cut showing
        fell_front = (FRONT, chain(turn((21, 23), 82), move(-3, 8)))
        mid = ((18, 0), (18, 41))
        split = [Moitie(*mid, -6, -1, about=(16, 38), dx=-1), Moitie(*mid, 6, 1, about=(20, 38), dx=1)]
        death = [F(hide=TIES, add=broken),
                 F(hide=TIES, coeur=-1, moves=[(BACK, turn((14, 24), -20)), (FRONT, turn((21, 23), 20))]),
                 F(hide=TIES, coeur=-1, moves=[(BACK, chain(turn((14, 24), -45), move(1, 5))), (FRONT, turn((21, 23), 24))]),
                 F(hide=TIES, coeur=-2, cols=dead, moves=[fell_back, (FRONT, chain(turn((21, 23), 50), move(-1, 4)))]),
                 F(hide=TIES, coeur=-2, cols=dead, moves=[fell_back, fell_front], cut=split),
                 self.vide([eclat("#e9e2c4", (8, 38)), eclat("#e9e2c4", (27, 38), 0.3),
                            Pm("#143d2c", [(12, 38), (15, 35), (17, 38)], "feuille"), Pm("#143d2c", [(20, 38), (23, 36), (25, 38)], "feuille")]),
                 self.vide([eclat("#6e4b36", (13, 38)), eclat("#4a3228", (23, 38), -0.2)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.11, 0.11, 0.11, 0.12]),
            clip("attack", attack, durations=[0.06, 0.12, 0.12, 0.1], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.12, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Greffon, __name__)
