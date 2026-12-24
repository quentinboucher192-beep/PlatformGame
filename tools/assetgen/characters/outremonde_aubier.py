"""Outremonde, les Racines suspendues (second wave « à rôle »): the Aubier (57x50, box 20x30), a flat, pale, naked back with three domed
shingles of bark in front, its heart SUNK in the back at the bottom of a dark wound; it lifts its shingles, then sweeps them forward.
The band of wax says « bullets, Waves and blasts slide on it; only the charged Shot pierces it ». Its marks are those of its fiche
(atelier_outremonde/racines_roles/fiches/aubier.md), drawn as they are by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #2b1d1a 6,42 9,37 21,36 27,39 33,42 [semelle de racine, d'un seul tenant]
P #e9e2c4 10,6 19,6 20,38 10,38 [aubier : le dos nu, tout droit]
T1 #cfe8c0 12,8 12,36 [fibre]
T1 #c49a6c 16,9 16,36 [fibre]
P #4a3228 17,28 26,28 32,30 35,34 35,38 33,39 28,36 17,35 [bardeau 3 (bas, 16 px)]
P #6e4b36 17,17 28,17 35,20 39,25 39,30 37,31 32,27 25,25 17,25 [bardeau 2 (milieu, 20 px)]
P #4a3228 17,6 23,6 28,8 31,12 31,16 29,17 25,14 17,14 [bardeau 1 (haut, 12 px)]
T1 #96704c 18,7 23,7 28,10 [arête du bardeau 1]
T1 #96704c 18,29 26,29 32,32 [arête du bardeau 3]
T2 #e9e2c4 18,20 28,20 35,24 [bande de cire]
E #2b1d1a 5,17 18,31 [plaie sombre autour du coeur]
E #8a4a1c 7,19 16,29 [logement du coeur]
E #ffc24a 8,20 15,28 [coeur, enfoncé dans le dos]
E #fff2b0 9,21 12,24 [point blanc]
P #c49a6c 10,7 5,1 11,4 12,1 16,4 20,7 [crête : deux échardes couchées vers l'arrière]
"""

B1 = ("bardeau 1", "arête du bardeau 1")
B2 = ("bardeau 2", "bande de cire")
B3 = ("bardeau 3", "arête du bardeau 3")
ROOTS = {B1: (17.0, 10.0), B2: (17.0, 21.0), B3: (17.0, 31.0)}      # where each shingle is hinged on the back
SOLE = "semelle de racine"
BODY = ("aubier", "fibre", "plaie sombre autour du coeur", "logement du coeur", "coeur", "point blanc", "crête") + B1 + B2 + B3
GOLD, PALE = "#ffc24a", "#fff2b0"


def flap(deg, which=(B1, B2, B3), k=1.0):
    """The shingles turned round their hinges by `deg` degrees (negative: their front edge lifts), scaled along by `k`."""
    return [(b, chain(scale(ROOTS[b], k, 1), turn(ROOTS[b], deg))) for b in which]


def rims(col=GOLD):
    """The rim seen under lifted shingles: each shingle's rest shape in `col`, drawn under everything."""
    lab = {"bardeau 1 (haut, 12 px)", "bardeau 2 (milieu, 20 px)", "bardeau 3 (bas, 16 px)"}
    return [m.copy(col=col, label="liseré") for m in lis(DESSIN) if m.label in lab]


def up(px=1):
    """The body higher by `px`, the sole on the ground."""
    return (BODY, move(0, -px))


def foot(front, dx=0.0, dy=0.0):
    side = (lambda x, y: x >= 27 and y >= 38) if front else (lambda x, y: x <= 10 and y >= 38)
    return (SOLE, where(side, move(dx, dy)))


def lying(col, x0, w, h=3, label="bardeau tombé"):
    """A shingle lying on the ground (y 41), `w` wide, its dome `h` high."""
    return [Pm(col, [(x0, 41), (x0 + 1, 39), (x0 + 3, 41 - h), (x0 + w - 4, 41 - h), (x0 + w - 1, 39), (x0 + w, 41)], label),   # domed, round edges
            Tm(1, "#96704c", [(x0 + 3, 42 - h), (x0 + w - 4, 42 - h)], label)]


class Aubier(Bete):
    ID = "aubier"
    W, H = 57, 50                      # the fiche's 44x44 widened: its crest stands 5 higher, its shingles sweep to x 45 and fall in front
    BOX = (14, 18, 34, 48)             # the fiche's box (x 10..30, y 12..42) moved with the drawing: pivot [24, 48]
    SHIFT = (4, 6)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur, enfoncé dans le dos", "point blanc")
    CRETE = {"crête": [(10, 7), (3, -4), (10, 1), (13, -4), (17, 1), (20, 7)]}   # the two splinters stand, 11 high, and spread

    def rangees(self):
        F = self.f
        dark = rims("#2b1d1a")                                     # at rest a lifted shingle shows only shade: the gold rim is the warning
        idle = [F(), F(moves=[up()], coeur=1), F(moves=flap(-8, (B1,)), under=dark[2:]), F(moves=flap(-6, (B2,)), under=dark[1:2]),
                F(moves=flap(-7, (B3,)), under=dark[:1]), F()]
        squash3 = (B3, scale((17, 38), 1, 0.92))
        walk = [F(moves=[foot(True, 4, -1)]), F(moves=[up(), squash3]), F(moves=[foot(False, 0, -3)]), F(moves=[foot(False, 4, -1)]),
                F(moves=[up()]), F(moves=[foot(True, 0, -3)])]
        tele = [F(dx=-2),
                F(dx=-2, moves=flap(-24, (B1, B2)), coeur=1, under=rims()[1:]),
                F(dx=-2, moves=flap(-20), coeur=1, crete=0.5, under=rims()),
                F(dx=-2, moves=flap(-20), coeur=2, crete=1, under=rims()),
                F(dx=-1, moves=flap(-20), coeur=2, crete=1, under=rims(PALE))]
        streaks = [Tm(1, "#cfe8c0", [(31, 14), (40, 14)], "trait"), Tm(1, "#cfe8c0", [(34, 11), (43, 11)], "trait")]
        attack = [F(moves=flap(-14, (B2,), 1.14) + flap(-20, (B1,)) + flap(-12, (B3,)), coeur=2, crete=1),
                  F(moves=flap(-14, (B2,), 1.28) + flap(-20, (B1,), 1.2) + flap(-12, (B3,), 1.1), coeur=2, crete=1, add=streaks),
                  F(moves=flap(10), coeur=1, crete=0.5),
                  F(tilt=6, center=(20, 42), moves=flap(28))]
        drops = [Em(GOLD, 5, 30, 6, 31, "goutte d'ambre"), Em(GOLD, 3, 34, 4, 35, "goutte d'ambre")]
        down = [(B1, chain(turn(ROOTS[B1], 8), move(6, 25))), (B2, chain(turn(ROOTS[B2], 6), move(3, 13))), (B3, scale((17, 38), 1.05, 0.8))]
        recover = [F(tilt=6, center=(20, 42), moves=down, coeur=1), F(tilt=6, center=(20, 42), moves=down, add=drops),   # shingles laid in front
                   F(tilt=3, center=(20, 42), moves=flap(20)), F()]
        hurt = [F(dx=-2, add=[Pm(PALE, [(40, 22), (42, 25), (40, 28)], "éclat")]), F()]
        # death: the shingles jump off one by one, the back leans, splits from top to bottom, its halves part, all lies on the ground
        jump1 = (B1, chain(turn(ROOTS[B1], 30), move(8, -4)))
        fallen1 = lying("#4a3228", 37, 12)
        fallen2 = lying("#6e4b36", 26, 18, 4)
        fallen3 = lying("#4a3228", 0, 15)
        lean = (BODY, turn((15, 38), -6))
        crack = fente([(15, 5), (15, 20), (14, 37)], w=2)
        mid = ((15, 0), (15, 44))
        halves = [Moitie(*mid, -8, -1, about=(11, 40), dx=-2), Moitie(*mid, 6, 1, about=(19, 40), dx=2)]
        splinter = Pm("#c49a6c", [(18, 41), (22, 39), (27, 41)], "écharde")
        death = [F(moves=[jump1], crete=0.4),
                 F(coeur=-1, hide=B1 + B2, add=fallen1 + fallen2),
                 F(coeur=-1, hide=B1 + B2 + B3, moves=[lean], add=fallen1 + fallen2 + fallen3),
                 F(coeur=-2, hide=B1 + B2 + B3, moves=[lean], add=fallen1 + fallen2 + fallen3 + [crack]),
                 over(F(coeur=-2, hide=B1 + B2 + B3, cut=halves), self.vide(fallen1 + fallen2 + fallen3)),
                 self.vide([self.MARKS[0]] + fallen1 + fallen2 + fallen3 + [splinter, Pm("#e9e2c4", [(8, 41), (10, 38), (20, 38), (22, 41)], "aubier couché")]),
                 self.vide(fallen1 + fallen3 + [splinter]),
                 self.vide(lying("#4a3228", 20, 12))]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=7, events=[(1, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.16, 0.16, 0.18]),
            clip("attack", attack, durations=[0.05, 0.08, 0.08, 0.1], events=[(1, "hit")]),
            clip("recover", recover, durations=[0.25, 0.3, 0.3, 0.25]),
            clip("hurt", hurt, fps=12),
            clip("death", death, fps=10),
        ]


emit(Aubier, __name__)
