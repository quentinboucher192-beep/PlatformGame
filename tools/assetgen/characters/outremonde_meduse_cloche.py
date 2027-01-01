"""Outremonde, les Lacs du dessous (2.248, the lords of the place): La Méduse-Cloche (112x96, box 44x48), a pale jellyfish as big as a
church bell: a tall translucent dome (violet layers over pale flesh, four pale horseshoe gonads seen through it, seven radial canals, a
dark band under the margin and a frilled rim), a coral heart glowing in the middle of the bell; four long frilly oral arms and ten fine
stinging threads with venom-green tips trail below. It floats by slow pulses. Its blows: the threads coil up then lash forward; the
bell clenches and rains needles; the arms spread wide then close on Nova; the bell swells, its rim glows, then one great pulse ring.
Drawn by om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
P #6a4c9e 20,45 20,37 22,29 26,22 32,17 38,15 46,15 52,17 58,22 62,29 64,37 64,45 [cloche]
P #9a78cc 22,43 22,37 24,30 28,23 33,19 38,17 46,17 51,19 56,23 60,30 62,37 62,43 [cloche : chair]
P #c9a8e8 25,31 28,24 33,20 38,18 46,18 51,20 47,21 39,21 33,24 29,30 [cloche : lumière]
T1 #f0e2ff 28,27 31,22 35,19 39,18 [cloche : reflet]
T1 #c9a8e8 60,32 61,38 [cloche : lisière]
T1 #6a4c9e 42,19 42,42 [canal : 1]
T1 #6a4c9e 39,19 33,31 28,42 [canal : 2]
T1 #6a4c9e 45,19 51,31 56,42 [canal : 3]
T1 #6a4c9e 37,20 29,29 24,41 [canal : 4]
T1 #6a4c9e 47,20 55,29 60,41 [canal : 5]
T1 #6a4c9e 40,19 37,31 35,42 [canal : 6]
T1 #6a4c9e 44,19 47,31 49,42 [canal : 7]
E #a89ca0 28,33 33,38 [gonade : 1]
E #9a78cc 29,34 32,36 [gonade : 1 creux]
E #a89ca0 51,33 56,38 [gonade : 2]
E #9a78cc 52,34 55,36 [gonade : 2 creux]
E #a89ca0 34,37 39,41 [gonade : 3]
E #9a78cc 35,38 38,39 [gonade : 3 creux]
E #a89ca0 45,37 50,41 [gonade : 4]
E #9a78cc 46,38 49,39 [gonade : 4 creux]
P #3a2a60 21,41 63,41 64,45 20,45 [sous-ombrelle]
E #c9a8e8 19,43 22,47 [frange : 1]
E #c9a8e8 24,44 27,47 [frange : 2]
E #c9a8e8 29,44 32,47 [frange : 3]
E #c9a8e8 34,44 37,47 [frange : 4]
E #c9a8e8 39,44 42,47 [frange : 5]
E #c9a8e8 43,44 46,47 [frange : 6]
E #c9a8e8 48,44 51,47 [frange : 7]
E #c9a8e8 53,44 56,47 [frange : 8]
E #c9a8e8 58,44 61,47 [frange : 9]
E #c9a8e8 62,43 65,47 [frange : 10]
E #6b1f2a 37,26 47,35 [logement du coeur]
E #ff9a8c 38,27 46,34 [coeur]
E #ffe6df 40,28 41,29 [point blanc]
"""

TOP = (42, 15)
BELL = ("cloche", "canal", "gonade", "sous-ombrelle", "frange")
HEART = ("logement du coeur", "coeur", "point blanc")
RIM = ("frange",)
MID = (42, 31)
THREADS = (21, 25, 29, 33, 38, 46, 51, 55, 59, 63)
ARMS = (36, 40, 44, 48)
GREEN, PALE = "#b8e05a", "#eef8c8"


def brin(x, y, ln, ang, curl, phase, amp, n=7):
    """The points of a strand from (x, y): `ln` long, leaving at `ang` degrees (90 down, 0 toward Nova), bending by `curl` degrees over
    its length (a coil: a lot), waving by `amp` degrees."""
    pts, a = [(x, y)], math.radians(ang)
    step = ln / n
    for j in range(1, n + 1):
        t = j / n
        a2 = a + math.radians(curl * t + amp * math.sin(phase * TAU + t * 4.0))
        x, y = x + step * math.cos(a2), y + step * math.sin(a2)
        pts.append((x, y))
    return pts


def traine(phase=0.0, ln=40, spread=0.0, lash=0.0, coil=0.0, lean=0.0, arms=None, tip=GREEN, rim=46):
    """Everything under the bell: the ten stinging threads, then the four oral arms. `spread` splays them (degrees at the edges),
    `lash` swings the threads toward Nova (degrees), `coil` coils them up (0 .. 1), `lean` trails them (degrees, a swim); `arms`:
    (spread, length) of the oral arms, or None to follow the threads."""
    out = []
    for k, x in enumerate(THREADS):
        side = (x - 42) / 21.0
        ang = 90 + side * spread - lash + lean
        L = ln * (1 - 0.6 * coil) * (0.85 + 0.15 * ((k * 7) % 3) / 2)
        pts = brin(x, rim - 1, L, ang, (-300 * coil if side >= 0 else 300 * coil) if coil else lash * 0.3, phase + k * 0.13, 10 + 8 * (1 - coil))
        out += [Tm(1, "#9a78cc", pts, "fil"), Tm(1, tip, pts[-2:], "fil : pointe")]
    asp, aln = arms if arms else (spread * 0.6, ln * 0.8)
    for k, x in enumerate(ARMS):
        side = (x - 42) / 6.0
        pts = brin(x, rim - 2, aln * (1 - 0.35 * coil), 90 + side * asp + lean - lash * 0.4, -side * 8, phase + k * 0.29 + 0.5, 9)
        out += [Tm(3, "#9a78cc", pts, "bras"), Tm(1, "#c9a8e8", pts[:-1], "bras : lumière")]
        out += [Px("#f0e2ff", (round(px + (1 if j % 2 else -1)), round(py)), "bras : frange") for j, (px, py) in enumerate(pts[1:-1:2])]
    return out


def anneau(rx, ry, col="#f0e2ff", w=2, c=MID):
    return Tm(w, col, [(c[0] + rx * math.cos(TAU * i / 32), c[1] + ry * math.sin(TAU * i / 32)) for i in range(33)], "anneau")


def aiguilles(d, n=9):
    """The stinging needles flying out of the bell in a fan, `d` pixels further each frame."""
    out = []
    for k in range(n):
        a = math.radians(15 + 150 * k / (n - 1))
        r = 30 + d + (k % 2) * 4
        x, y = MID[0] + r * math.cos(a) * 1.2, MID[1] + 12 + r * math.sin(a)
        ex, ey = x + 4 * math.cos(a), y + 4 * math.sin(a)
        out += [Tm(1, GREEN, [(x, y), (ex, ey)], "aiguille"), Px(PALE, (round(ex), round(ey)), "aiguille")]
    return out


class MeduseCloche(Bete):
    ID = "meduse_cloche"
    REGION = "lacs"
    W, H = 112, 96
    SHIFT = (14, 2)
    BOX = (34, 16, 78, 64)  # x 34..78, y 16..64: pivot [56, 64]
    CENTER = (42, 34)
    MARKS = lis(DESSIN)
    COEUR = HEART

    def pulse(self, k):
        """The bell: k > 0 clenched (narrow, tall), k < 0 open (wide, flat); the heart follows its middle."""
        return [(BELL, scale(TOP, 1 - 0.1 * k, 1 + 0.07 * k)), (HEART, move(0, 1.1 * k))]

    def rim(self, k):
        return 46 + 2.1 * k

    def rangees(self):
        F = self.f
        cyc = [(0.0, 0), (0.5, 0), (0.9, -1), (0.4, -2), (-0.5, -1), (-0.3, 0)]
        idle = [F(dy=d, moves=self.pulse(k), under=traine(i / 6.0, 40 - 3 * k, spread=-4 * k, rim=self.rim(k)), coeur=1 if i == 2 else 0)
                for i, (k, d) in enumerate(cyc)]
        move_ = [F(dy=d, tilt=8, moves=self.pulse(k), under=traine(i / 6.0, 40, spread=-3 * k, lean=18, rim=self.rim(k))) for i, (k, d) in enumerate(cyc)]
        tele = [F(moves=self.pulse(0.3), coeur=1, under=traine(0.1, 40, coil=0.3)), F(moves=self.pulse(0.5), coeur=1, under=traine(0.2, 40, coil=0.6)),
                F(moves=self.pulse(0.6), coeur=2, under=traine(0.3, 40, coil=0.9, tip=PALE)),
                F(dx=-1, moves=self.pulse(0.6), coeur=2, under=traine(0.35, 40, coil=1.0, tip=PALE))]
        trail = [Tm(1, "#f0e2ff", [(60, 56), (72, 64), (80, 74)], "traînée"), Tm(1, "#f0e2ff", [(52, 60), (60, 72), (64, 82)], "traînée")]
        attack = [F(dx=2, moves=self.pulse(-0.4), coeur=2, under=traine(0.5, 32, lash=75, arms=(0, 30)), add=trail),
                  F(dx=1, moves=self.pulse(-0.2), coeur=1, under=traine(0.6, 36, lash=50, arms=(0, 30))),
                  F(moves=self.pulse(0), under=traine(0.7, 40, lash=20)), F(under=traine(0.8, 40))]
        tp = [F(moves=self.pulse(0.6), coeur=1, under=traine(0.1, 38, spread=-6)), F(moves=self.pulse(1.0), coeur=1, under=traine(0.2, 36, spread=-8)),
              F(moves=self.pulse(1.4), coeur=2, under=traine(0.3, 34, spread=-10, rim=self.rim(1.4))),
              F(dx=1, moves=self.pulse(1.5), coeur=2, under=traine(0.35, 34, spread=-10, rim=self.rim(1.5)))]
        pluie = [F(dy=-2, moves=self.pulse(-1), coeur=2, under=traine(0.5, 40, spread=14, rim=self.rim(-1)), add=aiguilles(0)),
                 F(dy=-1, moves=self.pulse(-0.6), coeur=1, under=traine(0.6, 40, spread=8), add=aiguilles(8)),
                 F(moves=self.pulse(-0.2), under=traine(0.7, 40, spread=2))]
        te = [F(moves=self.pulse(-0.3), coeur=1, under=traine(0.1, 40, spread=20, arms=(25, 34))),
              F(moves=self.pulse(-0.6), coeur=1, under=traine(0.2, 40, spread=35, arms=(50, 34))),
              F(moves=self.pulse(-0.8), coeur=2, under=traine(0.3, 38, spread=45, arms=(70, 32))),
              F(dy=-1, moves=self.pulse(-0.8), coeur=2, under=traine(0.35, 38, spread=48, arms=(75, 32)))]
        etreinte = [F(moves=self.pulse(0.8), coeur=2, under=traine(0.5, 40, spread=-14, arms=(-14, 34))),
                    F(moves=self.pulse(0.5), coeur=1, under=traine(0.6, 40, spread=-6, arms=(-6, 32))), F(under=traine(0.7, 40))]
        glow = lambda c: {RIM: c, "sous-ombrelle": "#6a4c9e"}  # noqa: E731
        tc = [F(moves=self.pulse(-0.4), coeur=1, under=traine(0.1, 40, spread=6, rim=self.rim(-0.4))),
              F(moves=self.pulse(-0.8), coeur=1, cols=glow("#f0e2ff"), under=traine(0.2, 40, spread=10, rim=self.rim(-0.8))),
              F(moves=self.pulse(-1.2), coeur=2, cols=glow("#ffe6df"), under=traine(0.3, 38, spread=14, rim=self.rim(-1.2))),
              F(dy=-1, moves=self.pulse(-1.3), coeur=2, cols=glow("#ffe6df"), under=traine(0.35, 38, spread=16, rim=self.rim(-1.3)))]
        cloche = [F(moves=self.pulse(1.2), coeur=2, cols=glow("#f0e2ff"), under=traine(0.5, 36, spread=-8, rim=self.rim(1.2)), add=[anneau(27, 20)]),
                  F(moves=self.pulse(0.6), coeur=1, under=traine(0.6, 38, spread=-4), add=[anneau(33, 25, "#c9a8e8")]),
                  F(moves=self.pulse(0.2), under=traine(0.7, 40), add=[anneau(38, 29, "#9a78cc", 1)]), F(under=traine(0.8, 40))]
        droop = dict(arms=(-4, 40), spread=-6, ln=44)
        recover = [F(dy=2, moves=self.pulse(0.3), coeur=1, under=traine(0.2, **droop)), F(dy=3, under=traine(0.3, **droop)),
                   F(dy=1, under=traine(0.4, 42, spread=-3))]
        roar = [F(moves=self.pulse(0.8), under=traine(0.1, 38, spread=-6)), F(moves=self.pulse(-0.8), coeur=1, under=traine(0.2, 40, spread=30, arms=(50, 34))),
                F(moves=self.pulse(-1.2), coeur=2, cols=glow("#ffe6df"), under=traine(0.3, 40, spread=40, arms=(65, 34)), add=[anneau(27, 20, "#ffe6df", 1)]),
                F(dx=1, moves=self.pulse(-1.2), coeur=2, cols=glow("#ffe6df"), under=traine(0.4, 40, spread=40, arms=(65, 34)), add=[anneau(33, 24, "#f0e2ff", 1)]),
                F(moves=self.pulse(-0.4), coeur=1, under=traine(0.5, 40, spread=12)), F(under=traine(0.6, 40))]
        hurt = [F(dx=-3, tilt=-6, coeur="h", moves=self.pulse(0.8), under=traine(0.3, 38, spread=10, lean=-20)), F(dx=-1, under=traine(0.5, 40, lean=-8))]
        sag = lambda k: [(BELL, scale((42, 45), 1 + 0.15 * k, 1 - 0.45 * k)), (HEART, move(0, 7 * k))]  # noqa: E731
        torn = {("frange", "canal", "gonade"): 0.5}
        death = [F(dx=-2, coeur="h", moves=self.pulse(1.0), under=traine(0.2, 40, coil=0.5)),
                 F(coeur=-1, dy=3, moves=sag(0.15), under=traine(0.4, 36, spread=20), keep=torn),
                 F(coeur=-1, dy=8, moves=sag(0.3), under=traine(0.6, 30, spread=30), keep={"*": 0.8}),
                 F(coeur=-2, dy=14, moves=sag(0.5), under=traine(0.8, 20, spread=40, rim=46 - 6), keep={"*": 0.6}),
                 F(coeur=-2, dy=22, moves=sag(0.7), keep={"*": 0.4}),
                 self.vide(gouttes("#9a78cc", [(24, 86), (34, 88), (46, 87), (58, 86)]) + gouttes("#c9a8e8", [(30, 88), (52, 88)])
                           + [eclat("#6a4c9e", (40, 90), 0, 3), eclat("#6b1f2a", (48, 90), 0.2), eclat("#a89ca0", (28, 90), -0.2)]),
                 self.vide(gouttes("#6a4c9e", [(30, 88), (50, 88)]) + [eclat("#6a4c9e", (40, 90), 0, 3), eclat("#2c1f26", (47, 90))])]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=7),
            clip("telegraph", tele, durations=[0.12, 0.13, 0.15, 0.15]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.11], events=[(0, "hit")]),
            clip("telegraph_pluie", tp, durations=[0.14, 0.15, 0.17, 0.17]),
            clip("pluie", pluie, durations=[0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("telegraph_etreinte", te, durations=[0.16, 0.18, 0.19, 0.19]),
            clip("etreinte", etreinte, durations=[0.05, 0.07, 0.08], events=[(0, "fire")]),
            clip("telegraph_cloche", tc, durations=[0.17, 0.19, 0.2, 0.21]),
            clip("cloche", cloche, durations=[0.15, 0.25, 0.3, 0.3], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.16, 0.2, 0.3]),
        ]


emit(MeduseCloche, __name__)
