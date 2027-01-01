"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): la Miroitine (44x44, box 16x18), the heat that dances
over the sand become a beast: a tall wavering flame of pale air, sun-gold at its rim, nearly white at its core, licks of heat
on its crown, wisps of salt-pale air trailing under it, two dark eyes, an amber heart. It flies; for a while everything passes
through it (the engine's « phase »), then its burning wave leaves it in a ring (« Onde de chaleur », « fire ») or it brushes
past Nova (« Effleurement »: the same attack clip). It evaporates when it dies. Drawn by the kit om_kit_sables."""
import math

from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
P #d3c2c0 17,27 19,31 17,35 16,31 [volute : gauche]
P #f3e7da 21,28 24,32 23,37 21,33 [volute : droite]
P #ffb347 14,13 15,7 17,10 19,3 21,9 24,5 24,12 [flamme]
P #ffb347 20,8 25,12 27,17 27,22 25,27 22,30 20,33 18,30 15,27 13,22 13,17 15,12 [corps]
P #ffe08a 20,11 23,14 25,18 25,22 23,26 20,29 17,26 15,22 15,18 17,14 [corps : clair]
P #ffe08a 16,12 17,9 19,11 20,7 22,11 [flamme : clair]
E #fff8e0 17,15 22,23 [corps : coeur de chaleur]
T1 #fff8e0 14,19 14,22 [corps : reflet]
E #1a0d16 19,16 20,18 [oeil : près]
E #1a0d16 23,16 24,18 [oeil : loin]
E #fff8e0 19,16 19,16 [oeil : éclat]
E #a34a0e 18,23 21,26 [logement du coeur]
E #f7b548 19,24 20,25 [coeur]
E #fff0c0 19,24 19,24 [point blanc]
"""

BODY = ("corps", "flamme")
EYES = ("oeil",)
WISPS = ("volute",)
MID = (20, 20)
SUN, GOLD, PALE, SALT = "#ffb347", "#ffe08a", "#fff8e0", "#f3e7da"


def sway(phase, amp=1.0):
    """The same shimmer, written with plain arithmetic for points (the sample grids are left as they are)."""
    def f(q):
        x, y = q
        if hasattr(y, "shape"):
            return q
        t = max(0.0, min(1.0, (32 - y) / 24.0))
        return (x + amp * (0.4 + 0.6 * t) * math.sin(0.55 * y + phase), y)
    return f


def ring(r, col=GOLD, c=MID, w=1):
    """The wave of heat leaving it, a ring of radius r (pixels)."""
    return Tm(w, col, [(c[0] + r * math.cos(TAU * i / 24), c[1] + r * math.sin(TAU * i / 24)) for i in range(25)], "onde")


class Miroitine(Bete):
    ID = "miroitine"
    REGION = "sables"
    W, H = 44, 44
    SHIFT = (2, 3)
    BOX = (14, 15, 30, 33)                 # x 14..30, y 15..33 (the drawing moved by SHIFT): pivot [22, 33]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = MID

    def rangees(self):
        F = self.f
        sh = lambda p, a=1.0: [(BODY + WISPS, sway(p, a))]  # noqa: E731
        drift = lambda k: [(("volute",), move(0, k))]  # noqa: E731
        idle = [F(moves=sh(TAU * i / 6) + drift((0, 1, 1, 0, -1, -1)[i]), dy=(0, 0, -1, -1, 0, 0)[i], coeur=1 if i == 2 else 0) for i in range(6)]
        fly = [F(tilt=10, moves=sh(TAU * i / 6, 1.3) + [(("volute",), move(-1, 0))]) for i in range(6)]
        # The wave: it draws itself in, pale and bright, the rim gold; then the ring leaves it (or it brushes past).
        tight = lambda k: [(BODY + WISPS, scale((20, 30), 1.0 - 0.08 * k, 1.0 + 0.04 * k))]  # noqa: E731
        hot = {"corps": GOLD, "corps : clair": PALE, "flamme": GOLD}
        tele = [F(moves=tight(1) + sh(0.5), coeur=1), F(moves=tight(2) + sh(1.5, 0.6), coeur=1, cols={"corps": GOLD}),
                F(moves=tight(3) + sh(2.5, 0.4), coeur=2, cols=hot), F(dx=tremble(3, 4), moves=tight(3) + sh(3.5, 0.4), coeur=2, cols=hot)]
        burst = lambda k: [(BODY + WISPS, scale(MID, 1.0 + 0.1 * k))]  # noqa: E731
        attack = [F(dx=2, moves=burst(1) + sh(0.0, 1.5), coeur=2, cols=hot, add=[ring(12, SUN)]),
                  F(dx=1, moves=burst(0.5) + sh(1.0, 1.2), coeur=1, add=[ring(16, GOLD)]),
                  F(moves=sh(2.0), add=[ring(19, PALE)]), F(moves=sh(3.0))]
        hurt = [F(dx=-2, coeur="h", moves=sh(1.0, 2.0), cols={"corps : clair": SUN}), F(dx=-1, moves=sh(2.0, 1.5)), F(moves=sh(3.0))]
        dull = {"corps": "#d3c2c0", "corps : clair": SALT, "flamme": "#d3c2c0", "flamme : clair": SALT, "corps : coeur de chaleur": SALT,
                "oeil": "#9a8796"}
        rise = lambda k: [(BODY + WISPS, chain(scale((20, 30), 1.0 - 0.1 * k, 1.0), move(0, -0.6 * k)))]  # noqa: E731
        death = [F(dx=-2, coeur="h", moves=sh(1.0, 2.0)),
                 F(coeur=-1, moves=rise(1) + sh(2.0, 1.5), cols={"corps": GOLD, "corps : clair": PALE}, hide=("oeil : éclat",)),
                 F(coeur=-1, moves=rise(2) + sh(3.0, 2.0), cols=dull, hide=("oeil : éclat",), keep={"*": 0.7}),
                 F(coeur=-2, moves=rise(3) + sh(4.0, 2.5), cols=dull, hide=("oeil : éclat",) + WISPS, keep={"*": 0.4}),
                 F(coeur=-2, moves=rise(4) + sh(5.0, 3.0), cols=dull, hide=("oeil : éclat",) + WISPS + EYES, keep={"*": 0.4}),
                 self.vide([Tm(2, SALT, [(17, 14), (16, 10), (18, 6)], "volute"), Tm(2, "#d3c2c0", [(23, 12), (24, 8)], "volute")])]
        return [
            clip("idle", idle, fps=8),
            clip("move", fly, fps=10),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.17, 0.18]),
            clip("attack", attack, durations=[0.08, 0.12, 0.14, 0.14], events=[(0, "fire"), (0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.3]),
        ]


emit(Miroitine, __name__)
