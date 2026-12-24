"""Outremonde, les Racines suspendues (second wave « à rôle »): L'Épervière (132x136, box 44x44), the flying room boss: a propeller of
green wood with two narrow blades tipped pale, a MINT heart at its hub, a bristling golden flower hanging under it. When the flower
almost touches the ground, it strikes now. Its marks are those of its fiche (atelier_outremonde/racines_roles/fiches/eperviere.md),
drawn as they are by the kit om_kit_racines2."""
import math

from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #1f6b45 62,46 50,48 36,55 24,63 14,66 17,58 28,49 42,42 56,39 [pale arrière, tombante, effilée]
P #2f9a5c 58,41 43,44 30,51 20,60 33,53 47,46 [pale arrière, plan clair]
P #2f9a5c 66,42 76,33 88,21 100,10 113,4 110,14 100,26 86,37 74,46 [pale avant, levée, effilée]
P #6fd58a 73,39 88,25 100,14 108,9 98,21 85,33 [pale avant, plan clair]
P #b9f5a8 14,66 17,58 23,57 22,63 [bout pâle arrière]
P #b9f5a8 113,4 110,14 104,16 104,9 [bout pâle avant]
T1 #143d2c 56,43 38,48 24,58 [nervure arrière]
T1 #1f6b45 72,41 90,26 105,12 [nervure avant]
T4 #6e4b36 64,58 64,66 [pédoncule]
P #4a3228 54,42 60,36 68,36 75,42 78,52 72,62 56,62 50,52 [double graine (corps)]
T2 #2b1d1a 64,37 64,61 [suture]
P #e08a2c 64,60 70,63 76,62 75,68 81,72 75,76 77,82 70,82 67,88 63,83 58,87 56,81 50,82 52,75 46,71 53,68 52,62 58,63 [tête d'épervière : pompon de ligules]
P #ffc24a 64,64 69,67 74,66 73,71 75,75 70,77 68,82 63,78 58,81 58,76 52,75 56,71 54,66 60,67 [ligules claires]
E #8a4a1c 60,69 68,77 [oeillet sombre de la fleur]
E #143d2c 54,42 74,61 [logement du coeur]
E #2fb98a 55,43 73,60 [coeur]
E #7cf0a8 57,45 71,58 [coeur clair]
E #eafff4 60,47 66,52 [point blanc]
P #b9f5a8 58,42 36,34 50,33 42,22 58,30 56,20 68,38 [crête : trois arêtes couchées vers l'arrière]
"""

BACK = ("pale arrière", "bout pâle arrière", "nervure arrière")
FRONT = ("pale avant", "bout pâle avant", "nervure avant")
BLADES = BACK + FRONT
TIPS = ("bout pâle arrière", "bout pâle avant")
FLOWER = ("pédoncule", "tête d'épervière", "ligules claires", "oeillet sombre de la fleur")
HEAD = ("tête d'épervière", "ligules claires", "oeillet sombre de la fleur")
HUB, BLOOM, STEM = (64.0, 44.0), (64.0, 73.0), (64.0, 58.0)
TIP_F, TIP_B = (113.0, 4.0), (14.0, 66.0)
GOLD, PALE, LIGHT, OUT = "#ffc24a", "#fff2b0", "#b9f5a8", "#2fb98a"


def beat(k):
    """The blades' tips: the front one `k` pixels higher, the back one `k` lower (negative k: the other way)."""
    return [(FRONT, along(HUB, TIP_F, 0, -k)), (BACK, along(HUB, TIP_B, 0, k))]


def _angle(tip):
    return math.degrees(math.atan2(tip[1] - HUB[1], tip[0] - HUB[0]))


def _norm(a):
    return (a + 180) % 360 - 180


def lift(deg_f, deg_b=None):
    """Both blades raised TO these angles above the horizontal (at rest: the front one 39, the back one -24), round the hub."""
    deg_b = deg_f if deg_b is None else deg_b
    return [(FRONT, turn(HUB, _norm(-deg_f - _angle(TIP_F)))), (BACK, turn(HUB, _norm(deg_b + 180 - _angle(TIP_B))))]


def droop(y):
    """The two blades fallen limp until their tips reach the height y (the ground is y 88)."""
    out = []
    for grp, tip in ((FRONT, TIP_F), (BACK, TIP_B)):
        r = math.hypot(tip[0] - HUB[0], tip[1] - HUB[1])
        want = math.degrees(math.asin(max(-1.0, min(1.0, (y - HUB[1]) / r))))
        if tip[0] < HUB[0]:
            want = 180 - want
        out.append((grp, turn(HUB, want - _angle(tip))))
    return out


def ligule(c, ang=0.0, col=GOLD):
    """One loose ligule: a little lozenge 5 pixels long at `c`, along `ang` degrees."""
    a = math.radians(ang)
    ux, uy = math.cos(a), math.sin(a)
    x, y = c
    return Pm(col, [(x - 2.5 * ux, y - 2.5 * uy), (x - uy, y + ux), (x + 2.5 * ux, y + 2.5 * uy), (x + uy, y - ux)], "ligule")


def arc(r, a0, a1, w=3, col=LIGHT):
    """A trail round the hub, radius `r`, from the angle a0 to a1 (degrees, screen)."""
    n = 8
    pts = [(HUB[0] + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), HUB[1] + r * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
           for i in range(n + 1)]
    return Tm(w, col, pts, "traînée")


class Eperviere(Bete):
    ID = "eperviere"
    W, H = 132, 136                    # the fiche's 128x112 widened: its front blade strikes to x 125, and it lifts its blades 22 px higher
    BOX = (44, 66, 88, 110)            # the fiche's box (x 42..86, y 44..88) moved with the drawing: pivot [66, 110]
    SHIFT = (2, 22)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur clair", "point blanc")   # its dark ring (« coeur », #2fb98a) stays: n2 covers it
    CRETE = {"crête": [(56, 40), (44, 24), (55, 30), (56, 12), (63, 28), (70, 14), (69, 38)]}

    def rangees(self):
        F = self.f
        idle = [F(), F(moves=beat(2)), F(moves=beat(4)), F(moves=beat(2), coeur=1), F(), F(moves=beat(-2)), F(moves=beat(-4)), F(moves=beat(-2))]
        back6 = dict(tilt=-10, center=HUB)                                     # it backs away: leaning back
        trail = lambda px: [(FLOWER, where(lambda x, y: y > 62, move(px, -1)))]  # noqa: E731
        move_ = [F(**back6), F(moves=beat(4), **back6), F(moves=beat(8) + trail(4), **back6), F(moves=beat(4), **back6), F(**back6),
                 F(moves=beat(-4), **back6), F(moves=beat(-8) + trail(6), **back6), F(moves=beat(-4), **back6)]
        tucked = [(HEAD, chain(scale(STEM, 0.85), move(0, -4)))]
        spread = {"ligules claires": None}
        del spread
        tf = [F(dy=-3, coeur=1), F(dy=-3, moves=lift(30), coeur=1), F(dy=-3, moves=lift(50), coeur=1, crete=0.5),
              F(dy=-3, moves=lift(75, 65), coeur=2, crete=0.5), F(dy=-3, moves=lift(75, 65) + tucked, coeur=2, crete=1),
              F(dy=-3, dx=1, moves=lift(75, 65) + tucked, coeur=2, crete=1)]
        pressed = lift(165, 15)                                                  # both blades swept back, flat along the body
        rostrum = lambda spin: [(FLOWER, chain(turn(BLOOM, spin), turn(HUB, -100)))]  # noqa: E731
        streaks = [Tm(1, LIGHT, [(20, 40), (36, 40)], "trait"), Tm(1, LIGHT, [(24, 48), (40, 48)], "trait")]
        fauche = [F(tilt=35, center=HUB, moves=pressed + rostrum(0), coeur=2, crete=1),
                  F(tilt=35, center=HUB, moves=pressed + rostrum(15), coeur=2, crete=1),
                  F(tilt=35, center=HUB, moves=pressed + rostrum(30), coeur=2, crete=1, add=streaks),
                  F(tilt=35, center=HUB, moves=pressed + rostrum(45), coeur=2, crete=1),
                  F(tilt=35, center=HUB, moves=pressed + rostrum(60), coeur=2, crete=1, add=streaks),
                  F(tilt=35, center=HUB, moves=pressed + rostrum(75), coeur=2, crete=1)]
        flat = [(FRONT, chain(scale(HUB, 0.8), turn(HUB, 39))), (BACK, chain(scale(HUB, 0.92), turn(HUB, 24)))]   # level, 50 px each side
        dot = lambda x, r: Em(GOLD, x, 48, x + r - 1, 48 + r - 1, "graine d'or")  # noqa: E731
        dots = lambda r: [dot(x, r) for x in (24, 36, 84, 98, 110)]  # noqa: E731
        up3 = [(FLOWER, move(0, -3))]
        te = [F(moves=flat), F(moves=flat + up3, coeur=1), F(moves=flat + up3, coeur=1, add=dots(2)),
              F(moves=flat + up3, coeur=2, crete=0.5, add=dots(3)), F(moves=flat + up3, coeur=2, crete=1, add=dots(3)),
              F(dx=1, moves=flat + up3, coeur=2, crete=1, add=dots(3))]
        snapped = flat + [(FRONT, along(HUB, (115, 44), 0, 12)), (BACK, along(HUB, (13, 44), 0, 12))]
        flown = [Em(GOLD, x, 38, x + 2, 40, "graine d'or") for x in (24, 36, 84, 98, 110)]
        bare = [("tête d'épervière", scale(BLOOM, 0.8)), ("oeillet sombre de la fleur", scale(BLOOM, 1.1))]   # stripped: its light ligules gone
        effeuillage = [F(moves=snapped, coeur=2, crete=1, add=flown), F(moves=snapped + bare, hide="ligules claires", coeur=1),
                       F(moves=flat + [(FRONT, along(HUB, (115, 44), 0, 5)), (BACK, along(HUB, (13, 44), 0, 5))] + bare, hide="ligules claires"), F()]
        swell = [(HEAD, scale(BLOOM, 1.15))]
        aim = lambda deg: [(FLOWER, turn(STEM, -deg))]  # noqa: E731
        lined = lambda n: [ligule((90 + 7 * i, 64 + i), 8) for i in range(n)]  # noqa: E731
        tr = [F(moves=swell), F(moves=swell + aim(40), coeur=1), F(moves=swell + aim(80), coeur=2, add=lined(3)),
              F(moves=swell + aim(80), coeur=2, crete=1, add=lined(3)), F(dx=1, moves=swell + aim(80), coeur=2, crete=1, add=lined(3))]
        rafale = [F(dx=-3, moves=aim(80), coeur=2, crete=1, add=lined(3)[1:]), F(moves=aim(80), coeur=2, crete=1, add=lined(3)[1:]),
                  F(dx=-3, moves=aim(80), coeur=2, crete=1, add=lined(3)[2:]), F(moves=aim(80), coeur=1, crete=1, add=lined(3)[2:]),
                  F(dx=-3, moves=aim(80), coeur=1, crete=1), F(moves=aim(40), crete=0.5)]
        tm = [F(moves=[(FRONT, turn(HUB, 55))]), F(moves=[(FRONT, turn(HUB, -60))], coeur=1),
              F(tilt=-15, center=HUB, moves=[(FRONT, turn(HUB, -60))], coeur=1, crete=0.5),
              F(tilt=-15, center=HUB, moves=[(FRONT, turn(HUB, -60))], coeur=2, crete=1, cols={TIPS: PALE}),
              F(tilt=-15, center=HUB, dx=1, moves=[(FRONT, turn(HUB, -60))], coeur=2, crete=1, cols={TIPS: PALE})]
        r_f = 61
        # the blade that goes down is drawn shorter (seen slanting): its tip never passes the ground (y 88)
        slam = lambda deg, r=r_f: [(FRONT, chain(scale(HUB, r / math.hypot(TIP_F[0] - HUB[0], TIP_F[1] - HUB[1])), turn(HUB, 39 + deg))),  # noqa: E731
                                   (BACK, chain(scale(HUB, min(1.0, 40 / 55)) if deg == 180 else (lambda q: q), turn(HUB, deg)))]
        moulinet = [F(moves=slam(0), coeur=2, crete=1, add=[arc(r_f - 2, -60, 0)]),
                    F(moves=slam(90, 40), coeur=2, crete=1, add=[arc(r_f - 2, -60, 40), arc(38, 40, 90)]),
                    F(moves=slam(180), coeur=1, crete=0.5, add=[arc(38, 90, 140, 1), arc(r_f - 2, 140, 180, 1)]),
                    F()]
        recover = [F(moves=droop(86), coeur=2), F(moves=droop(86), coeur=1), F(moves=droop(80), coeur=2), F(moves=droop(72), coeur=2),
                   F(moves=droop(64), coeur=1), F()]
        endon = [(BLADES, scale(HUB, 0.14, 1))]
        flip = [(BLADES, scale(HUB, -1, 1))]
        orbit = [ligule((HUB[0] + 34 * math.cos(math.radians(a)), HUB[1] + 34 * math.sin(math.radians(a))), a + 90) for a in (20, 110, 200, 290)]
        roar = [F(moves=[("*", scale(HUB, 0.95))]), F(moves=lift(60), coeur=1), F(moves=lift(60) + endon, coeur=1),
                F(moves=flip, coeur=1), F(moves=endon, coeur=1), F(moves=flip, coeur=2, crete=1),
                F(moves=flip, coeur=2, crete=1, add=orbit), F()]
        hurt = [F(dx=-3, moves=[(FRONT, turn(HUB, -12)), (BACK, turn(HUB, -15))]), F()]
        # death: the back blade breaks and comes off, the body falls, the front blade comes off, the flower sheds, the body splits
        out1, out2 = {"coeur": "#1f6b45"}, {("coeur", "logement du coeur"): "#143d2c"}
        broke = [(BACK, where(lambda x, y: x < 37, turn((37, 51), -22)))]
        crack = fente([(36, 47), (39, 54)], w=2)
        blade_b = Pm("#1f6b45", [(12, 88), (16, 84), (40, 83), (52, 86), (50, 88)], "pale tombée")
        blade_f = Pm("#2f9a5c", [(78, 88), (84, 84), (112, 83), (122, 85), (118, 88)], "pale tombée")
        fall = [("*", move(0, 6))]
        lay_flower = [(FLOWER, chain(turn(STEM, -70), move(0, 2)))]
        shed = [ligule((44, 86), 10), ligule((52, 87), -20), ligule((60, 86), 30)]
        seeds = [Em("#4a3228", 46, 80, 62, 88, "graine"), Em("#4a3228", 66, 80, 82, 88, "graine")]
        mid = ((64, 0), (64, 114))
        halves = [Moitie(*mid, -12, -1, about=(60, 70), dx=-4), Moitie(*mid, 12, 1, about=(68, 70), dx=4)]
        death = [F(coeur=2, moves=broke, add=[crack]),
                 F(coeur=-1, cols=out1, hide=BACK, add=[blade_b], moves=[(FLOWER, turn(STEM, -35))]),
                 over(self.vide([blade_b]), F(coeur=-1, cols=out1, hide=BACK, moves=fall + lay_flower)),
                 over(self.vide([blade_b, blade_f]), F(coeur=-2, cols=out2, hide=BLADES, moves=fall + lay_flower)),
                 over(self.vide([blade_b, blade_f] + shed), F(coeur=-2, cols=out2, hide=BLADES + ("ligules claires",), moves=fall + lay_flower)),
                 over(self.vide([blade_b, blade_f] + shed), F(coeur=-2, cols=out2, hide=BLADES + FLOWER, moves=fall, cut=halves)),
                 self.vide(seeds + [blade_f]),
                 self.vide(seeds + shed)]
        return [
            clip("idle", idle, fps=10),
            clip("move", move_, fps=14),
            clip("telegraph_fauche", tf, durations=[0.12, 0.13, 0.13, 0.14, 0.14, 0.14]),
            clip("fauche", fauche, fps=14, loop=True),
            clip("telegraph_effeuillage", te, durations=[0.13, 0.14, 0.14, 0.14, 0.15, 0.15]),
            clip("effeuillage", effeuillage, durations=[0.06, 0.08, 0.08, 0.08], events=[(0, "hit")]),
            clip("telegraph_rafale", tr, durations=[0.14, 0.15, 0.15, 0.15, 0.16]),
            clip("rafale", rafale, durations=[0.1, 0.2, 0.1, 0.2, 0.05, 0.05], events=[(0, "hit"), (2, "hit"), (4, "hit")]),
            clip("telegraph_moulinet", tm, durations=[0.13, 0.14, 0.14, 0.14, 0.15]),
            clip("moulinet", moulinet, durations=[0.05, 0.07, 0.07, 0.06], events=[(0, "hit")]),
            clip("recover", recover, durations=[0.2, 0.25, 0.25, 0.25, 0.25, 0.3]),
            clip("roar", roar, durations=[0.16, 0.18, 0.2, 0.2, 0.22, 0.22, 0.22, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.11, 0.11, 0.12, 0.12, 0.12, 0.12]),
        ]


emit(Eperviere, __name__)
