"""Outremonde, les Lacs du dessous (2.248): the Médusette (28x34, box 14x16), a small pale jellyfish of the dark lakes: a translucent
violet bell (layered pale tones, four radial canals, a frilled rim), two short frilly oral arms and six fine stinging threads below, a
venom-green heart in the bell. It floats by pulses; before it shoots its two needles the bell clenches and the thread tips glow green.
It becomes mere water now and then (the engine's « phase », from these frames). Drawn by om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
P #6a4c9e 6,18 6,14 7,11 9,9 12,7 16,7 19,9 21,11 22,14 22,18 [cloche]
P #9a78cc 7,17 7,14 8,11 10,9 12,8 16,8 18,9 20,11 21,14 21,17 [cloche : chair]
P #c9a8e8 9,12 10,10 12,9 16,9 18,10 19,12 16,11 12,11 [cloche : lumière]
T1 #f0e2ff 11,9 14,8 [cloche : reflet]
T1 #6a4c9e 14,10 14,17 [canal : milieu]
T1 #6a4c9e 11,11 9,17 [canal : gauche]
T1 #6a4c9e 17,11 19,17 [canal : droit]
T1 #3a2a60 7,17 21,17 [sous-ombrelle]
E #c9a8e8 6,17 7,18 [frange : 1]
E #c9a8e8 9,18 10,19 [frange : 2]
E #c9a8e8 12,18 13,19 [frange : 3]
E #c9a8e8 15,18 16,19 [frange : 4]
E #c9a8e8 18,18 19,19 [frange : 5]
E #c9a8e8 21,17 22,18 [frange : 6]
E #4e6a24 12,12 16,16 [logement du coeur]
E #b8e05a 13,13 15,15 [coeur]
E #eef8c8 13,13 13,13 [point blanc]
"""

TOP = (14, 8)
BELL = ("cloche", "canal", "sous-ombrelle", "frange")
HEART = ("logement du coeur", "coeur", "point blanc")
XS = (8, 10, 12, 16, 18, 20)   # where the threads leave the rim


def fils(phase=0.0, length=9, spread=0.0, lean=0.0, tip="#9a78cc", up=0.0):
    """The six stinging threads and the two oral arms (drawn under the bell): `phase` their wave, `spread` how far they splay,
    `lean` how far they trail sideways (swimming), `up` how far they coil up (0 .. 1), `tip` the colour of their last pixels."""
    out = []
    for k, x in enumerate(XS):
        side = (x - 14) / 6.0
        ln = length * (1 - 0.55 * up)
        pts = []
        for j in range(4):
            t = j / 3.0
            w = math.sin(phase * TAU + k * 1.3 + t * 3.0) * 1.2 * t
            pts.append((x + side * spread * t + lean * t + w + up * side * 2 * t, 19 + ln * t - up * 2 * t * t))
        out.append(Tm(1, "#9a78cc", pts, "fil"))
        out.append(Tm(1, tip, [pts[-2], pts[-1]] if up < 0.5 else pts[-1:], "fil : pointe"))
    for k, x in enumerate((13, 15)):
        sw = math.sin(phase * TAU + k * 2) * 1.0
        ln = (length - 3) * (1 - 0.4 * up)
        out.append(Tm(2, "#c9a8e8", [(x, 19), (x + sw + lean * 0.5, 19 + ln * 0.5), (x - sw + lean * 0.8, 19 + ln)], "bras"))
        out.append(Tm(1, "#f0e2ff", [(x, 20), (x + sw + lean * 0.5, 19 + ln * 0.5)], "bras : reflet"))
    return out


class Medusette(Bete):
    ID = "medusette"
    REGION = "lacs"
    W, H = 28, 34
    BOX = (7, 10, 21, 26)  # x 7..21, y 10..26: pivot [14, 26]
    CENTER = (14, 14)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def pulse(self, k):
        """The bell: k > 0 clenched (narrow and tall), k < 0 open (wide and flat)."""
        return [(BELL, scale(TOP, 1 - 0.14 * k, 1 + 0.1 * k)), (HEART, move(0, 0.6 * k))]

    def rangees(self):
        F = self.f
        cyc = [(0.0, 0, 0), (0.6, 1, -1), (1.0, 0, -1), (0.2, -1, 0), (-0.6, 0, 1), (-0.3, 0, 0)]
        idle = [F(moves=self.pulse(k), dy=d, under=fils(i / 6.0, 9 - k, spread=-k), coeur=c if i == 2 else 0) for i, (k, c, d) in enumerate(cyc)]
        move_ = [F(tilt=12, moves=self.pulse(k), dy=d, under=fils(i / 6.0, 9, spread=-k, lean=-3)) for i, (k, c, d) in enumerate(cyc)]
        green = "#b8e05a"
        tele = [F(moves=self.pulse(0.5), coeur=1, under=fils(0.1, 9, up=0.3, tip=green)),
                F(moves=self.pulse(0.9), coeur=1, under=fils(0.2, 9, up=0.6, tip=green)),
                F(moves=self.pulse(1.2), coeur=2, under=fils(0.3, 9, up=0.9, tip="#eef8c8")),
                F(dx=1, moves=self.pulse(1.2), coeur=2, under=fils(0.35, 9, up=0.9, tip="#eef8c8"))]
        needles = lambda d: [Tm(1, green, [(8 - d, 24 + d), (6 - d, 27 + d)], "aiguille"), Tm(1, green, [(20 + d, 24 + d), (22 + d, 27 + d)], "aiguille"),  # noqa: E731
                             Px("#eef8c8", (6 - d, 27 + d), "aiguille"), Px("#eef8c8", (22 + d, 27 + d), "aiguille")]
        attack = [F(dy=-1, moves=self.pulse(-1), coeur=2, under=fils(0.5, 10, spread=3, tip=green), add=needles(0)),
                  F(dy=-1, moves=self.pulse(-0.6), coeur=1, under=fils(0.6, 10, spread=2), add=needles(2)),
                  F(moves=self.pulse(0), under=fils(0.7, 9))]
        hurt = [F(dx=-2, tilt=-10, coeur="h", moves=self.pulse(0.6), under=fils(0.3, 8, spread=2)), F(dx=-1, under=fils(0.5, 9))]
        sag = lambda k: [(BELL, scale((14, 19), 1 + 0.2 * k, 1 - 0.5 * k)), (HEART, move(0, 2.5 * k))]  # noqa: E731
        death = [F(coeur="h", moves=self.pulse(0.8), under=fils(0.2, 9, up=0.5)),
                 F(coeur=-1, dy=2, moves=sag(0.2), under=fils(0.4, 7, spread=3), keep={("frange", "canal"): 0.6}),
                 F(coeur=-1, dy=5, moves=sag(0.45), under=fils(0.6, 5, spread=4), keep={"*": 0.75}),
                 F(coeur=-2, dy=8, moves=sag(0.7), keep={"*": 0.5}),
                 self.vide(gouttes("#9a78cc", [(8, 30), (14, 31), (19, 30)]) + gouttes("#c9a8e8", [(11, 31)]) + [eclat("#4e6a24", (17, 32))]),
                 self.vide(gouttes("#6a4c9e", [(10, 31), (17, 31)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.14, 0.14, 0.16, 0.16]),
            clip("attack", attack, durations=[0.06, 0.07, 0.07], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.12, 0.14, 0.2, 0.3]),
        ]


emit(Medusette, __name__)
