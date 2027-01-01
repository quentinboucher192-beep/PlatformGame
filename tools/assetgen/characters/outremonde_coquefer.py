"""Outremonde, La Forge noyée : le Coquefer (80x48, box 32x20), un crabe sous une carapace de fonte rivetée. Le dôme de fer
noir cerclé de rivets, la fente de braise au bord où luit le cœur, deux yeux blancs sur tiges, une grosse pince rougie
devant, la petite derrière, six pattes de fer. Il pince, puis se ferme et roule sur Nova. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
T2 #23282e 24,40 18,47 [pattes : 1]
T2 #23282e 30,41 27,47 [pattes : 2]
T2 #23282e 42,41 45,47 [pattes : 3]
T2 #23282e 48,40 54,47 [pattes : 4]
T2 #3b4249 22,38 14,36 12,40 [petite : bras]
P #5b656e 9,38 14,37 13,42 [petite : pince]
P #45222a 20,41 52,41 50,44 22,44 [ventre]
E #5a1a0c 32,38 40,44 [logement du coeur]
E #ff9a3a 33,39 39,43 [coeur]
E #fff2d0 35,40 35,40 [point blanc]
P #3b4249 18,40 20,33 28,28 44,28 52,33 54,40 [carapace]
T1 #5b656e 24,31 30,29 42,29 [carapace : reflet]
T1 #c2481c 19,40 53,40 [carapace : bord]
E #87939d 25,33 26,34 [carapace : rivet 1]
E #87939d 36,30 37,31 [carapace : rivet 2]
E #87939d 47,33 48,34 [carapace : rivet 3]
T1 #23282e 44,30 46,24 [yeux : tige 1]
E #fff2d0 45,22 47,24 [yeux : 1]
T1 #23282e 48,31 51,25 [yeux : tige 2]
E #fff2d0 50,23 52,25 [yeux : 2]
T3 #3b4249 52,37 58,34 [grande : bras]
P #5b656e 57,30 66,30 68,34 58,38 [grande : pince]
P #c2481c 60,33 67,32 66,35 60,36 [grande : lueur]
P #5b656e 58,36 66,38 63,40 [grande : doigt]
"""

CENTRE = (36, 36)
GRANDE = ("grande",)
CARAPACE_ = ("carapace", "ventre", "logement du coeur", "coeur", "point blanc")


def pince(a):
    return [(GRANDE, turn((52, 37), a))]


class Coquefer(Forgee):
    ID = "coquefer"
    W, H = 80, 48
    BOX = (20, 28, 52, 48)          # pivot [36, 48]
    SOL = 47
    MARKS = lis(DESSIN)
    CORPS = ("carapace", "yeux", "grande", "petite", "ventre")

    def rangees(self):
        def marche(k):
            a = ("pattes : 1", "pattes : 3") if k < 3 else ("pattes : 2", "pattes : 4")
            return dict(dx=(0, 1, 1, 0, -1, -1)[k], moves=[(a, move(1, -2 if k % 3 == 1 else 0))] + pince((0, -3, -5, -3, 0, 2)[k]))

        def armer(t):
            return dict(dx=-t, moves=pince(-28 * t))

        def frapper(t):
            a = {0.0: 14, 0.25: 18, 0.5: 10, 0.75: 4, 1.0: 0}[t]
            return dict(dx=3 if t < 0.5 else 0, moves=pince(a), add=etincelles(LUEUR[1], (68, 38), 3, 4) if t == 0.25 else [])

        def armer_carapace(t):
            hide = ("yeux", "grande", "petite", "pattes") if t >= 0.75 else ()
            return dict(moves=[(("yeux", "grande", "petite"), scale(CENTRE, 1 - 0.4 * t)), ("pattes", move(0, -3 * t)),
                               (CARAPACE_, scale((36, 46), 1 - 0.3 * t, 1 + 0.3 * t))], hide=hide)

        def carapace(t):
            if t >= 1:
                return dict()
            # fermée : une boule de fonte qui roule sur elle-même (ses rivets tournent)
            boule = [(CARAPACE_, chain(scale((36, 46), 0.56, 1.45), turn((36, 34), (0, 60, 120, 180)[int(t * 4)])))]
            return dict(hide=("yeux", "grande", "petite", "pattes"), moves=boule, add=[Tm(1, LUEUR[0], [(20, 44), (10, 44)], "traînée")] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("carapace", armer_carapace, carapace, "hit")],
                          repos=lambda k: dict(moves=[("yeux", move(0, -(k % 3 == 1)))] + pince((0, -2, -3, -2, 0, 0)[k])),
                          cri=lambda k: dict(moves=pince(-30) if 1 <= k <= 4 else []))


emit(Coquefer, __name__)
