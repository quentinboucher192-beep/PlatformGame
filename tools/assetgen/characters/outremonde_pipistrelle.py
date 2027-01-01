"""Outremonde, les Galeries de poussière: La Pipistrelle (44x32, box 18x12), a small bat of the galleries seen as it hovers: a round
body of fawn fur (pale on the belly), a head turned toward Nova with two great ears and a black eye, its two wings spread on either
side, grey membranes stretched between the pale bones of its arm and three fingers, scalloped at their trailing edge; the lavender
heart glows in its chest. It sees with its ears: it dives on Nova (« piqué ») and its cry goes out in a ring that nails you to the
spot (« cri aigu »). Drawn by the kit om_kit_galeries."""
import math

from om_kit_galeries import *  # noqa: F401,F403

BODY = """
T1 #5c4434 17,19 16,21 [pied]
T1 #5c4434 21,19 22,21 [pied]
E #86664e 14,10 24,20 [corps]
E #b08e6e 16,14 22,20 [corps : ventre]
E #d8c0a0 16,11 18,12 [corps : reflet]
T1 #86664e 17,17 19,18 21,17 [corps : fourrure]
E #5c4434 16,13 20,17 [logement du coeur]
E #c8d0ff 17,14 19,16 [coeur]
E #eef0ff 17,14 17,14 [point blanc]
P #5c4434 19,8 19,2 22,6 [oreille]
P #b08e6e 20,7 20,4 21,6 [oreille : dedans]
P #5c4434 23,7 26,2 26,8 [oreille]
P #b08e6e 24,7 25,4 25,7 [oreille : dedans]
E #86664e 18,5 26,11 [tête]
E #b08e6e 19,6 22,7 [tête : reflet]
E #b08e6e 24,9 27,11 [museau]
T1 #5c4434 27,10 27,11 [museau : narine]
E #1a1820 23,7 24,8 [oeil]
E #eef0ff 24,7 24,7 [oeil : reflet]
"""

# the right wing spread flat, from its shoulder: arm to the wrist, then the tips of three fingers and the scallops between them
WRIST = (7, -4)
TIPS = [(16, -2), (14, 5), (8, 9)]
EDGE = [(0, 0), WRIST, TIPS[0], (12, 2), TIPS[1], (9, 5), TIPS[2], (4, 6), (1, 5)]
PANEL = [(0, 0), WRIST, TIPS[0], (12, 2), TIPS[1], (3, 3)]
SHOULDERS = {1: (23, 13), -1: (15, 13)}


def aile(side, deg, sx=1.0, fold=0.0):
    """One wing (side 1 right, -1 left): turned by `deg` (positive: up), its span shrunk by `sx` (seen edge on) and folded by `fold`
    (the fingers drawn in toward the wrist, the dive)."""
    ox, oy = SHOULDERS[side]
    a = math.radians(deg)

    def pt(q):
        x, y = q
        if fold and (x, y) != (0, 0) and (x, y) != WRIST:
            x, y = x + (WRIST[0] - x) * fold * 0.7, y + (WRIST[1] + 4 - y) * fold * 0.5
        x *= sx
        xr, yr = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
        return (ox + side * xr, oy + yr)
    col = "#433e4c"
    return [Pm(col, [pt(q) for q in EDGE], "aile"), Pm("#625c6a", [pt(q) for q in PANEL], "aile : haut"),
            Tm(1, "#8a8490", [pt((0, 0)), pt(WRIST)], "aile : bras")]\
        + [Tm(1, "#8a8490", [pt(WRIST), pt(t)], "aile : doigt", bare=True) for t in TIPS]


def dessin(deg=0.0, sx=1.0, fold=0.0, mouth=False):
    marks = aile(-1, deg, sx, fold) + aile(1, deg, sx, fold) + lis(BODY)
    if mouth:
        marks += [Pm("#5c4434", [(25, 11), (28, 11), (26, 13)], "gueule")]
    return marks


FLAP = [(30, 0.85), (10, 1.0), (-15, 0.9), (-30, 0.7), (-10, 0.9), (20, 0.95)]   # one beat: (angle, span)


class Pipistrelle(Bete):
    ID = "pipistrelle"
    REGION = "galeries"
    W, H = 44, 32
    SHIFT = (2, 3)                         # room for the raised wings and the fall
    BOX = (12, 12, 30, 24)                 # x 12..30, y 12..24: pivot [21, 24]
    MARKS = dessin()
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def p(self, deg=0.0, sx=1.0, fold=0.0, mouth=False, **kw):
        return self.f(marks=dessin(deg, sx, fold, mouth), **kw)

    def rangees(self):
        P = self.p
        bob = (0, -1, -1, 0, 1, 1)
        idle = [P(d, s, dy=bob[k], coeur=1 if k == 2 else 0) for k, (d, s) in enumerate(FLAP)]
        fly = [P(d, s, dy=bob[k] // 2, tilt=6) for k, (d, s) in enumerate(FLAP)]
        cri = lambda k: [Tm(1, "#c8d0ff" if i else "#eef0ff", [(30 + 3 * i, 7 - 2 * i), (32 + 3 * i, 11), (30 + 3 * i, 15 + 2 * i)], "cri", bare=True)  # noqa: E731
                         for i in range(k)]
        tele = [P(40, 0.85, dy=-1, coeur=1), P(55, 0.8, dy=-2, mouth=True, coeur=1), P(65, 0.75, dy=-3, mouth=True, coeur=2, add=cri(1)),
                P(65, 0.75, dy=-3, dx=tremble(3, 4), mouth=True, coeur=2, add=cri(1))]
        attack = [P(55, 0.7, fold=0.5, tilt=18, dx=2, dy=2, mouth=True, coeur=2, add=cri(3)), P(40, 0.8, fold=0.3, tilt=14, dx=2, dy=2, mouth=True, coeur=1, add=cri(2)),
                  P(10, 0.95, fold=0.2, tilt=8, dx=1, dy=1), P(20, 0.95)]
        hurt = [P(50, 0.7, dx=-2, tilt=-10, coeur="h", add=miettes("#d8c0a0", [(12, 6), (28, 5)])), P(25, 0.9, dx=-1)]
        dull = {"corps": "#5c4434", "corps : ventre": "#86664e", "corps : reflet": "#86664e", "tête": "#5c4434", "tête : reflet": "#86664e",
                "museau": "#86664e", "aile": "#2c2834", "aile : haut": "#433e4c", "oeil": "#5a5c8c"}
        death = [P(50, 0.7, dx=-1, tilt=-10, coeur="h"), P(70, 0.6, fold=0.5, coeur=-1, cols=dull, tilt=-30, dy=2),
                 P(-20, 0.55, fold=0.4, coeur=-2, cols=dull, tilt=-80, dy=3), P(-20, 0.55, fold=0.4, coeur=-2, cols=dull, tilt=-90, dy=4, keep={"*": 0.45}),
                 self.vide(poussiere("#86664e", [(12, 28), (19, 28), (26, 28)]) + poussiere("#d8c0a0", [(16, 27), (23, 28)]))]
        return [
            clip("idle", idle, fps=10),
            clip("walk", fly, fps=12),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.12, 0.14]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Pipistrelle, __name__)
