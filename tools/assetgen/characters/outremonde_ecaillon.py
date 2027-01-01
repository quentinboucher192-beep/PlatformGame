"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): l'Écaillon (64x36, box 26x16), a low armoured beast
of clay skin under three plates of sandstone with dark rims (the engine's « armorPlates », broken one after the other), a pointed
snout under a small cap, short clawed legs, a stub of a tail. Its back end (left, behind) wears no plate: bare wrinkled skin where
its glass-of-lightning heart shows (« weakBack »). It strikes with its front plate (« Coup de plaque ») or curls up into a ball of
plates that rolls at Nova (« Boule d'écailles »: telegraph_roulade, roulade). Drawn by the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T2 #7f3527 27,29 26,34 [patte : loin arrière]
T2 #7f3527 40,29 41,34 [patte : loin avant]
T2 #b3543a 20,28 16,30 13,30 [queue]
E #b3543a 17,19 47,32 [corps]
E #d98062 17,20 29,31 [peau]
E #f2b594 18,21 25,25 [peau : clair]
T1 #7f3527 22,21 21,29 [peau : pli]
T1 #7f3527 26,21 25,30 [peau : pli 2]
P #b3543a 44,18 45,15 47,18 [tête : oreille]
E #d98062 42,19 52,29 [tête]
P #d98062 48,21 58,25 57,27 50,29 [tête : museau]
T1 #f2b594 50,27 56,26 [tête : lèvre]
E #4d1f1c 57,25 58,26 [tête : nez]
P #8a4a28 43,18 49,18 52,21 45,21 [tête : casque]
T1 #eaa85e 45,19 49,19 [tête : casque clair]
E #1a0d16 49,22 50,23 [tête : oeil]
E #ffffff 49,22 49,22 [tête : reflet]
E #4a2418 24,15 35,30 [plaque 1 : bord]
E #c9783c 25,15 34,29 [plaque 1]
E #eaa85e 26,16 31,20 [plaque 1 : clair]
E #4a2418 30,14 41,30 [plaque 2 : bord]
E #d98f4c 31,14 40,29 [plaque 2]
E #eaa85e 32,15 37,19 [plaque 2 : clair]
E #4a2418 36,15 46,30 [plaque 3 : bord]
E #d98f4c 37,15 45,29 [plaque 3]
E #eaa85e 38,16 42,20 [plaque 3 : clair]
T2 #b3543a 22,30 44,30 [ventre]
T3 #b3543a 29,29 28,34 [patte : arrière]
T1 #f3e7da 27,34 29,34 [patte : griffes arrière]
T3 #b3543a 43,29 44,34 [patte : avant]
T1 #f3e7da 44,34 46,34 [patte : griffes avant]
E #123634 20,24 24,28 [logement du coeur]
E #08f0e2 21,25 23,27 [coeur]
E #ffffff 21,25 21,25 [point blanc]
"""

BOULE = """
E #4a2418 23,16 41,34 [boule : bord]
E #c9783c 24,16 40,33 [boule]
E #d98f4c 25,17 38,30 [boule : haut]
E #eaa85e 27,18 33,23 [boule : reflet]
T1 #4a2418 32,16 35,20 36,25 35,30 32,34 [boule : joint 1]
T1 #4a2418 24,22 28,24 31,27 33,33 [boule : joint 2]
T1 #4a2418 40,21 37,23 35,25 [boule : joint 3]
T1 #4a2418 26,29 29,31 [boule : joint 4]
E #123634 29,24 29,24 [logement du coeur]
E #08f0e2 29,24 29,24 [coeur]
E #ffffff 29,24 29,24 [point blanc]
"""

PLATES = ("plaque 1", "plaque 2", "plaque 3")
HEAD = ("tête",)
NECK = (45, 26)
LEGS = ("patte",)
BALL = (32, 25)
SEAMS = ("boule : joint 1", "boule : joint 2", "boule : joint 3", "boule : joint 4")
RIM, STONE, DUST = "#4a2418", "#d98f4c", "#d98f4c"


class Ecaillon(Bete):
    ID = "ecaillon"
    REGION = "sables"
    W, H = 64, 36
    BOX = (19, 20, 45, 36)                 # x 19..45, y 20..36: pivot [32, 36]
    SHIFT = (0, 1)                         # the drawing moved down by 1: its feet (row 34) on the frame's bottom row
    MARKS = lis(DESSIN)
    BALLM = lis(BOULE)
    COEUR = HEART

    def rangees(self):
        F = self.f
        nod = lambda d: [(HEAD, turn(NECK, d))]  # noqa: E731
        breathe = lambda k: [(PLATES + ("corps", "peau", "ventre") + HEART, where(lambda x, y: y < 30, move(0, -k)))]  # noqa: E731
        step = lambda a, b: [(("patte : arrière", "patte : griffes arrière", "patte : loin avant"), where(lambda x, y: y > 31, move(a, 0))),  # noqa: E731
                             (("patte : avant", "patte : griffes avant", "patte : loin arrière"), where(lambda x, y: y > 31, move(b, 0)))]
        plate3 = lambda d: [("plaque 3", turn((38, 30), d))]  # noqa: E731
        idle = [F(), F(moves=breathe(1)), F(moves=breathe(1) + nod(4), coeur=1), F(moves=nod(6)), F(moves=nod(2))]
        walk = [F(moves=step(-1, 1) + nod(2)), F(dy=-1, moves=step(0, 0) + nod(0)), F(moves=step(1, -1) + nod(-2)), F(dy=-1, moves=step(0, 0))]
        # The blow of the plate: it raises its front plate and its head, then throws its weight forward.
        tele = [F(tilt=-3, moves=plate3(-10) + nod(-6), coeur=1), F(tilt=-5, moves=plate3(-20) + nod(-10), coeur=1),
                F(tilt=-6, moves=plate3(-28) + nod(-12), coeur=2), F(tilt=-6, dx=-1, moves=plate3(-30) + nod(-12), coeur=2)]
        attack = [F(dx=3, tilt=5, moves=plate3(18) + nod(10), coeur=2, add=[nuage(50, 34, 3)] + sable([(56, 31), (60, 33)])),
                  F(dx=2, tilt=3, moves=plate3(10) + nod(6), coeur=1, add=[nuage(52, 34, 4)]), F(dx=1, moves=plate3(4)), F()]
        # The ball: head tucked, back arched, the ball closes; then it rolls (the seams turn), a loop.
        curl = lambda k: [(HEAD, chain(turn(NECK, 40 * k), toward(BALL, 0.3 * k))), (("queue",), toward(BALL, 0.5 * k)),  # noqa: E731
                          (PLATES + ("corps", "peau", "ventre", "tête") + HEART, scale((32, 32), 1.0 - 0.15 * k, 1.0 + 0.15 * k)),
                          (LEGS, toward((32, 30), 0.4 * k))]
        tr = [F(moves=curl(0.35), coeur=1), F(moves=curl(0.7), coeur=1, add=[nuage(20, 34, 3)]),
              F(marks=self.BALLM, hide=HEART), F(marks=self.BALLM, hide=HEART, dx=-1, moves=[(SEAMS, turn(BALL, -15))])]
        roll = [F(marks=self.BALLM, hide=HEART, dy=(0, -1, 0, -1)[i], moves=[(SEAMS, turn(BALL, 90 * i))],
                  add=[nuage(18 - 2 * (i % 2), 34, 3)] + sable([(12, 31 - i % 2), (16 + i, 29)])) for i in range(4)]
        hurt = [F(dx=-2, coeur="h", moves=nod(-8), add=sable([(30, 12), (40, 13)])), F(dx=-1, moves=nod(-4)), F()]
        dull = {("plaque 1", "plaque 2", "plaque 3"): "#8a4a28", "peau": "#b3543a", "tête": "#b3543a", "peau : clair": "#d98062"}
        shut = {"tête : oeil": "#7f3527"}
        crack = lambda: [fente([(28, 18), (30, 23), (29, 28)], RIM), fente([(39, 18), (38, 24)], RIM)]  # noqa: E731
        gone = dict(cols=dict(dull, **shut), hide=("tête : reflet",))
        chips = [eclat(STONE, (26, 34)), eclat("#c9783c", (36, 34), 0.5), eclat(STONE, (48, 34), -0.4)]
        death = [F(dx=-2, coeur="h", moves=nod(-8), add=crack()),
                 F(coeur=-1, moves=nod(12) + [(PLATES, move(0, 1))], add=crack(), **gone),
                 F(coeur=-2, dy=1, moves=nod(18) + [("plaque 3", turn((42, 30), 25)), ("plaque 1", turn((26, 30), -20))], add=crack(),
                   keep={PLATES: 0.7}, **gone),
                 F(coeur=-2, dy=1, moves=nod(18) + [("plaque 3", turn((42, 30), 35)), ("plaque 1", turn((26, 30), -30))], keep={"*": 0.5},
                   add=chips, **gone),
                 self.vide(chips + [nuage(34, 34, 4)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=7, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.11, 0.12, 0.12]),
            clip("attack", attack, durations=[0.05, 0.1, 0.1, 0.13], events=[(0, "hit")]),
            clip("telegraph_roulade", tr, durations=[0.14, 0.14, 0.16, 0.16]),
            clip("roulade", roll, fps=16, loop=True),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, durations=[0.1, 0.14, 0.16, 0.2, 0.3]),
        ]


emit(Ecaillon, __name__)
