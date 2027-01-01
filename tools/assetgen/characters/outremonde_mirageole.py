"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): la Mirageole (40x30, box 14x14), a mirage that took
the shape of a flame of heat: tongues of orange and gold that waver over the sand, a white-hot core, two dark eyes, an amber heart at
its foot. From afar it passes for an energy orb lying on the ground (the engine's « disguise »: its clip `reveal` starts from that orb,
which quivers and tears into the flame). « Brûlure du mirage »: it gathers itself, then throws itself at Nova (« hit »). Brought down,
it thins out and rises away in shimmering wisps. Drawn by the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
P #ff8a3a 11,29 10,25 11,21 12,16 14,19 15,14 17,10 19,15 21,12 23,17 25,21 26,25 25,29 [flamme]
P #ffb347 13,28 12,25 13,21 15,21 16,17 18,20 20,17 22,21 24,25 23,28 [flamme : milieu]
P #ffe08a 14,28 14,25 15,23 17,23 18,21 20,23 22,25 21,28 [flamme : lueur]
E #fff8e0 15,25 21,28 [flamme : blanc]
E #1a0d16 15,20 16,22 [oeil : gauche]
E #1a0d16 19,20 20,22 [oeil : droit]
E #e08a1e 16,24 19,27 [logement du coeur]
E #f7b548 17,25 18,26 [coeur]
E #fff0c0 17,25 17,25 [point blanc]
"""

ORBE = """
E #24521a 13,21 23,30 [orbe : ombre]
E #4fa82a 13,20 22,29 [orbe]
E #9cff5a 14,20 21,27 [orbe : lueur]
E #e8ffd0 15,21 18,24 [orbe : blanc]
E #ffffff 16,22 16,22 [orbe : éclat]
"""

FLAME = ("flamme",)
FOOT = (18, 29)
ORB = (17.5, 24.5)
HOT = "#fff8e0"


def wave(ph, amp=1.0):
    """The heat's shimmer: each point moved sideways by a sine of its height (stronger toward the tip, none at the foot)."""
    return lambda q: (q[0] + amp * max(0.0, (29 - q[1]) / 12.0) * math.sin(q[1] * 0.9 + ph), q[1])


def lick(k):
    """The tips rise (k > 0) or sink."""
    return where(lambda x, y: y < 18, move(0, -k))


class Mirageole(Bete):
    ID = "mirageole"
    REGION = "sables"
    W, H = 40, 30
    SHIFT = (2, 0)
    BOX = (13, 16, 27, 30)                 # x 13..27, y 16..30: pivot [20, 30] (the drawing moved by SHIFT)
    MARKS = lis(DESSIN)
    ORB_MARKS = lis(ORBE)
    COEUR = HEART

    def flame(self, ph, k=0, sx=1.0, sy=1.0, eyes=(0, 0), **kw):
        moves = [(FLAME, chain(wave(ph), lick(k))), (("flamme",) + HEART, scale(FOOT, sx, sy))]
        for label, (ex, ey) in (("oeil : gauche", (15.5, 21)), ("oeil : droit", (19.5, 21))):   # the eyes keep their shape
            moves.append((label, move(round((ex - FOOT[0]) * (sx - 1)) + eyes[0], round((ey - FOOT[1]) * (sy - 1)) + eyes[1])))
        moves += kw.pop("moves", [])
        return self.f(moves=moves, **kw)

    def orb(self, sx=1.0, sy=1.0, dy=0, keep=None):
        return self.f(marks=self.ORB_MARKS, heart=None, moves=[("*", chain(scale(ORB, sx, sy), move(0, dy)))], keep=keep)

    def rangees(self):
        T = TAU / 6
        idle = [self.flame(T * i, k=(0, 1, 1, 0, -1, 0)[i], coeur=1 if i == 2 else 0) for i in range(6)]
        walk = [self.flame(T * i * 1.5, k=(1, 0, 1, 0)[i], tilt=8, eyes=(1, 0), dy=-(i % 2)) for i in range(4)]
        # the orb quivers, swells and tears: the flame comes out of it
        reveal = [self.orb(),
                  self.orb(1.1, 0.9),
                  self.orb(0.9, 1.15, dy=-1),
                  over(self.orb(1.2, 1.05, keep={"*": 0.6}), self.flame(0, sx=0.6, sy=0.55, coeur=1)),
                  self.flame(T, sx=0.85, sy=0.8, coeur=2, add=miettes("#9cff5a", [(10, 24), (26, 22)])),
                  self.flame(2 * T, k=1, coeur=1),
                  self.flame(3 * T)]
        # the blow: it crouches into a low blaze, then throws itself, stretched, at Nova
        tele = [self.flame(0, sx=1.08, sy=0.92, coeur=1, tilt=-4), self.flame(T, sx=1.14, sy=0.86, coeur=1, tilt=-6, k=-1),
                self.flame(2 * T, sx=1.18, sy=0.84, coeur=2, tilt=-8, k=-1),
                self.flame(3 * T, sx=1.18, sy=0.84, coeur=2, tilt=-8, k=-1, dx=-1)]
        sparks = lambda x: miettes("#ffb347", [(x, 22), (x - 3, 26), (x - 1, 18)])  # noqa: E731
        attack = [self.flame(0, sx=1.3, sy=0.85, tilt=22, dx=4, coeur=2, eyes=(1, 0), add=sparks(8)),
                  self.flame(T, sx=1.2, sy=0.9, tilt=14, dx=3, coeur=1, eyes=(1, 0), add=sparks(6)),
                  self.flame(2 * T, tilt=12, dx=1), self.flame(3 * T)]
        hurt = [self.flame(0, dx=-2, coeur="h", sx=0.9, sy=1.1, cols={"flamme : milieu": HOT, "flamme : lueur": HOT}),
                self.flame(T, dx=-1, k=-1)]
        pale = {"flamme": "#ffb347", "flamme : milieu": "#ffe08a", "flamme : lueur": "#fff8e0"}
        wisps = lambda k: [Tm(1, "#ffe08a", [(13, 14 - k), (14, 11 - k)], "volute"), Tm(1, "#fff8e0", [(21, 12 - k), (22, 9 - k)], "volute")]  # noqa: E731
        death = [self.flame(0, dx=-2, coeur="h"),
                 self.flame(T, coeur=-1, cols=pale, sx=0.9, sy=1.15, keep={FLAME: 0.8}),
                 self.flame(2 * T, coeur=-1, cols=pale, sx=0.8, sy=1.25, dy=-1, keep={"*": 0.55}, add=wisps(0)),
                 self.flame(3 * T, coeur=-2, cols=pale, sx=0.7, sy=1.3, dy=-2, keep={"*": 0.3}, add=wisps(2)),
                 self.vide(wisps(5) + sable([(17, 12), (15, 20)], "#ffe08a")),
                 self.vide(sable([(14, 8), (22, 6)], "#fff8e0"))]
        return [
            clip("idle", idle, fps=8),
            clip("walk", walk, fps=10),
            clip("reveal", reveal, durations=[0.1, 0.08, 0.08, 0.08, 0.08, 0.1, 0.1]),
            clip("telegraph", tele, durations=[0.1, 0.11, 0.12, 0.12]),
            clip("attack", attack, durations=[0.08, 0.1, 0.1, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.2]),
        ]


emit(Mirageole, __name__)
