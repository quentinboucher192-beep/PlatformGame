"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): the Scorpillon (46x24, box 18x12), a small scorpion of
amber just out of its egg of resin: a low ringed body of honey-coloured chitin, six thin legs, two open pincers held forward, its
tail of five beads raised over its back to a dark sting, a poison-green heart on its back. It stabs its tail forward and the sting
flies off (« fire »), or nips with its pincers (« hit », the same clip `attack`). It comes out of an egg of amber resin (the
engine's « egg », its clip `egg`: whole, trembling, cracked, lit from inside, splitting). Drawn by the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T1 #5a2208 19,21 18,23 [patte : loin]
T1 #5a2208 22,21 23,23 [patte : loin]
T1 #5a2208 25,21 27,23 [patte : loin]
T2 #e08a1e 16,18 14,16 13,13 14,10 16,8 19,7 [queue]
T1 #f7b548 14,14 14,11 16,9 18,8 [queue : reflet]
E #a34a0e 13,14 13,14 [queue : anneau]
E #a34a0e 14,10 14,10 [queue : anneau]
E #a34a0e 17,7 17,7 [queue : anneau]
P #5a2208 21,9 24,10 25,13 23,11 21,11 [queue : dard]
E #e08a1e 19,7 22,10 [queue : vésicule]
E #f7b548 20,7 21,8 [queue : vésicule reflet]
E #a34a0e 15,17 27,22 [corps : ventre]
E #e08a1e 15,16 27,21 [corps]
E #f7b548 17,16 25,18 [corps : dos]
T1 #a34a0e 18,17 18,21 [corps : anneau]
T1 #a34a0e 24,17 24,21 [corps : anneau]
E #e08a1e 25,16 29,21 [tête]
E #f7b548 26,16 27,17 [tête : reflet]
E #1a0d16 28,17 28,17 [oeil]
T2 #e08a1e 27,20 29,19 30,18 [pince : bras]
E #e08a1e 30,15 34,19 [pince : main]
E #fff0c0 31,15 32,15 [pince : reflet]
E #a34a0e 31,19 33,19 [pince : ombre]
T1 #a34a0e 34,15 36,15 37,16 [pince : doigt haut]
T1 #a34a0e 34,19 36,19 37,18 [pince : doigt bas]
T1 #a34a0e 17,21 15,23 [patte]
T1 #a34a0e 20,21 20,23 [patte]
T1 #a34a0e 23,21 25,23 [patte]
E #24521a 19,16 22,19 [logement du coeur]
E #9cff5a 20,17 21,18 [coeur]
E #e8ffd0 20,17 20,17 [point blanc]
"""

OEUF = """
E #a34a0e 16,13 29,23 [oeuf : ombre]
E #e08a1e 16,12 29,22 [oeuf]
E #f7b548 18,13 27,20 [oeuf : coeur de résine]
T1 #a34a0e 20,19 19,17 20,15 23,15 [oeuf : petit]
E #a34a0e 22,17 26,19 [oeuf : petit corps]
E #fff0c0 19,14 21,14 [oeuf : reflet]
E #fff0c0 18,15 18,15 [oeuf : reflet]
"""

ROOT = (16, 18)                        # where the tail meets the body
CLAW = ("pince",)
TAIL = ("queue",)


def sting(deg):
    """The tail turned round its root (positive: the sting comes forward and down)."""
    return [(TAIL, turn(ROOT, deg))]


def pince(d):
    """The two fingers opened (d > 0) or closed (d < 0) by d degrees."""
    return [("pince : doigt haut", turn((34, 16), -d)), ("pince : doigt bas", turn((34, 18), d))]


class Scorpillon(Bete):
    ID = "scorpillon"
    REGION = "sables"
    W, H = 46, 24
    BOX = (14, 12, 32, 24)                 # x 14..32, y 12..24: pivot [23, 24]
    MARKS = lis(DESSIN)
    EGG = lis(OEUF)
    COEUR = HEART

    def oeuf(self, k):
        """The egg of resin, `k` 0 .. 4: whole, trembling, cracked, lit from inside by the heart, splitting open."""
        cracks = [[(21, 12), (22, 15), (20, 17)], [(26, 14), (25, 17), (27, 19)], [(17, 17), (19, 19)], [(23, 21), (24, 19)]]
        add = [fente(c, "#5a2208") for c in cracks[:(0, 0, 2, 3, 4)[k]]]
        cols = None
        if k >= 3:
            cols = {"oeuf : coeur de résine": "#fff0c0"}
            add += [Em("#9cff5a", 22, 16, 23, 17, "lueur"), Em("#e8ffd0", 22, 16, 22, 16, "lueur")]
        dx = (0, 1, -1, 1, 0)[k]
        return self.f(dx=dx, marks=self.EGG, heart=None, cols=cols, add=add, keep={"oeuf": 0.75} if k >= 4 else None)

    def rangees(self):
        F = self.f
        up = lambda k: [(("corps", "tête", "oeil", "pince") + HEART + TAIL, move(0, -k))]  # noqa: E731
        step = lambda a: [("patte", where(lambda x, y: y > 22, move(a, 0))), ("patte : loin", where(lambda x, y: y > 22, move(-a, 0)))]  # noqa: E731
        idle = [F(), F(moves=sting(-3)), F(moves=sting(-5) + pince(8), coeur=1), F(moves=sting(-3)), F(moves=pince(-6)), F()]
        walk = [F(moves=step((1, 0, -1, 0)[i]) + sting((2, 0, -2, 0)[i]) + (up(1) if i % 2 else [])) for i in range(4)]
        tele = [F(moves=sting(-8) + pince(10), coeur=1), F(moves=sting(-16) + pince(16), coeur=1),
                F(moves=sting(-24) + pince(22), coeur=1), F(dx=tremble(3, 4), moves=sting(-26) + pince(24), coeur=2)]
        drop = [Em("#9cff5a", 32, 12, 33, 13, "venin"), Em("#e8ffd0", 32, 12, 32, 12, "venin")]
        attack = [F(dx=1, moves=sting(40) + pince(-20), coeur=1, add=drop),          # the stab, the sting flies (fire); the nip (hit)
                  F(dx=1, moves=sting(30) + pince(-10), coeur=1),
                  F(moves=sting(12), coeur=1), F()]
        hurt = [F(dx=-2, coeur="h", cols={"coeur": "#4fa82a"}, moves=sting(-14) + pince(14)), F(dx=-1, moves=sting(-6)), F()]
        dull = {"coeur": "#4fa82a", "corps : dos": "#e08a1e", "queue : reflet": "#e08a1e"}
        curl = lambda k: sting(18 * k) + [(("patte", "patte : loin"), where(lambda x, y: y > 21, toward((21, 21), 0.5 * k)))]  # noqa: E731
        flat = lambda k: [("*", scale((23, 23), 1.0 + 0.05 * k, 1.0 - 0.25 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols={"coeur": "#4fa82a"}, moves=sting(-14) + pince(14)),
                 F(coeur=-1, cols=dull, moves=curl(1) + up(-1)),
                 F(coeur=-2, cols=dull, moves=curl(1.4) + flat(1)),
                 F(coeur=-2, cols=dull, moves=curl(1.6) + flat(2), keep={"*": 0.6}),
                 self.vide([eclat("#e08a1e", (19, 23)), eclat("#a34a0e", (26, 23), 0.4), eclat("#3b2033", (23, 23), -0.3)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=12, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.14]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(0, "hit"), (0, "fire")]),
            clip("hurt", hurt, durations=[0.08, 0.1, 0.1]),
            clip("death", death, durations=[0.08, 0.12, 0.14, 0.16, 0.3]),
            clip("egg", [self.oeuf(k) for k in range(5)], fps=1, loop=False),
        ]


emit(Scorpillon, __name__)
