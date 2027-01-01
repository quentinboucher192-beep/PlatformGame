"""Outremonde, les Galeries de poussière: La Mitelle (38x34, box 16x12), a moth of old cloth, all of grey powder, seen from the side
as it flutters: a furry grey thorax with the lavender heart in it, a ringed abdomen, a small pale head with its tuft, a great black
eye and a long antenna; its long narrow wings of dusty grey, darker-spotted, with a fringe of silk at their trailing edge, the
hind wings paler beneath them. It drops on Nova a cloud of powder that sticks to the legs and gnaws (« nuage de mite ») and beats
into Nova (« battement »). Drawn by the kit om_kit_galeries."""
import math

from om_kit_galeries import *  # noqa: F401,F403

BODY = """
T1 #433e4c 17,21 16,24 [patte]
T1 #433e4c 21,20 23,23 [patte]
P #433e4c 7,19 11,17 18,17 19,21 11,22 [abdomen]
P #625c6a 8,18 11,17 18,17 18,19 11,19 [abdomen : haut]
T1 #2c2834 11,18 11,21 [abdomen : anneau]
T1 #2c2834 14,18 14,21 [abdomen : anneau]
E #625c6a 15,14 22,21 [thorax]
E #8a8490 15,14 21,18 [thorax : fourrure]
E #b8b0a4 16,14 18,15 [thorax : reflet]
E #34345a 16,16 19,19 [logement du coeur]
E #c8d0ff 17,17 18,18 [coeur]
E #eef0ff 17,17 17,17 [point blanc]
E #9c8c78 21,14 25,19 [tête]
E #c4b49a 21,14 24,16 [tête : reflet]
T1 #e6dccb 21,13 23,12 [tête : touffe]
E #1a1820 23,16 24,17 [oeil]
E #eef0ff 24,16 24,16 [oeil : reflet]
T1 #9c8c78 24,14 28,11 32,10 [antenne]
T1 #4e4540 25,18 26,19 [trompe]
"""

SHOULDER = (18, 14)
FORE = [(0, 0), (-3, -5), (-11, -8), (-16, -7), (-15, -4), (-7, 0)]         # the forewing lying back, from the shoulder
HIND = [(0, 1), (-5, -2), (-12, -2), (-13, 1), (-6, 3)]


def aile(deg, near, sx=1.0):
    """One pair of wings turned by `deg` round the shoulder (negative: raised), `near` the pair in front of the body."""
    a = math.radians(-deg)
    ox, oy = SHOULDER[0] + (0 if near else 1), SHOULDER[1] + (0 if near else -1)

    def pt(q):
        x, y = q[0] * sx, q[1]
        return (ox + x * math.cos(a) - y * math.sin(a), oy + x * math.sin(a) + y * math.cos(a))
    if not near:
        return [Pm("#625c6a", [pt(q) for q in FORE], "aile loin"), Tm(1, "#8a8490", [pt(FORE[3]), pt(FORE[4]), pt(FORE[5])], "aile loin : frange", bare=True)]
    return [Pm("#b8b0a4", [pt(q) for q in HIND], "aile : arrière"), Tm(1, "#ddd6ca", [pt(HIND[2]), pt(HIND[3]), pt(HIND[4])], "aile : frange", bare=True),
            Pm("#9c8c78", [pt(q) for q in FORE], "aile"), Pm("#c4b49a", [pt(FORE[0]), pt(FORE[1]), pt(FORE[2]), pt((-9, -5))], "aile : bord"),
            Em("#7a6c5c", *pt((-8, -3)), *pt((-7, -3)), "aile : tache"), Em("#7a6c5c", *pt((-12, -5)), *pt((-11, -5)), "aile : tache"),
            Tm(1, "#ddd6ca", [pt(FORE[3]), pt(FORE[4]), pt(FORE[5])], "aile : frange", bare=True)]


def dessin(deg=0.0, sx=1.0, lag=10.0):
    return aile(deg - lag, False, sx) + lis(BODY) + aile(deg, True, sx)


BEAT = [(0, 1.0), (-25, 0.9), (-45, 0.8), (-25, 0.9), (10, 0.95), (20, 0.9)]


class Mitelle(Bete):
    ID = "mitelle"
    REGION = "galeries"
    W, H = 38, 34
    SHIFT = (2, 5)                         # room for the raised wings
    BOX = (12, 17, 28, 29)                 # x 12..28, y 17..29: pivot [20, 29]
    MARKS = dessin()
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def p(self, deg=0.0, sx=1.0, lag=10.0, **kw):
        return self.f(marks=dessin(deg, sx, lag), **kw)

    def rangees(self):
        P = self.p
        bob = (0, -1, -1, 0, 1, 1)
        idle = [P(d, s, dy=bob[k], coeur=1 if k == 2 else 0) for k, (d, s) in enumerate(BEAT)]
        fly = [P(d, s, dy=bob[k] // 2, tilt=-5) for k, (d, s) in enumerate(BEAT)]
        poudre = lambda pts: poussiere("#c4b49a", pts)  # noqa: E731
        tele = [P(-40, 0.9, dy=-1, coeur=1), P(-55, 0.85, dy=-1, coeur=1, add=poudre([(10, 12), (24, 10)])),
                P(-65, 0.8, dy=-2, coeur=2, add=poudre([(9, 11), (14, 7), (25, 9)])),
                P(-65, 0.8, dy=-2, dx=tremble(3, 4), coeur=2, add=poudre([(8, 10), (13, 6), (26, 8)]))]
        attack = [P(30, 0.9, dy=1, coeur=2, add=nuage("#c4b49a", (18, 24), 3) + poudre([(13, 23), (24, 24)])),
                  P(20, 0.95, coeur=1, add=nuage("#9c8c78", (18, 25), 4) + nuage("#c4b49a", (18, 24), 2)),
                  P(0, 1.0, add=nuage("#9c8c78", (18, 25), 3)), P(-20, 0.9)]
        hurt = [P(-50, 0.8, dx=-2, tilt=-10, coeur="h", add=poudre([(10, 10), (24, 8)])), P(-20, 0.9, dx=-1)]
        dull = {"thorax": "#433e4c", "thorax : fourrure": "#625c6a", "thorax : reflet": "#8a8490", "tête": "#7a6c5c", "tête : reflet": "#9c8c78",
                "aile": "#7a6c5c", "aile : bord": "#9c8c78", "aile : arrière": "#9c8c78", "aile loin": "#433e4c", "oeil": "#5a5c8c"}
        flip = [("*", scale((17, 18), 1, -1))]
        death = [P(-50, 0.8, dx=-1, tilt=-10, coeur="h", add=poudre([(10, 10), (24, 8)])),
                 P(-70, 0.7, coeur=-1, cols=dull, tilt=-20, dy=1, add=poudre([(9, 9), (14, 5), (26, 7)])),
                 P(-10, 0.6, lag=4, coeur=-2, cols=dull, dy=0, hide=("aile", "aile loin"), moves=flip), P(-10, 0.6, lag=4, coeur=-2, cols=dull, dy=0, hide=("aile", "aile loin"), moves=flip, keep={"*": 0.45}),
                 self.vide(poussiere("#9c8c78", [(11, 24), (17, 24), (23, 24)]) + poussiere("#e6dccb", [(14, 23), (20, 24)]))]
        return [
            clip("idle", idle, fps=12),
            clip("walk", fly, fps=12),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.16, 0.16]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.14], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Mitelle, __name__)
