"""Outremonde, les Racines suspendues (2.232, the lords of the place): Le Grand Gui (112x96, box 44x40), a ball of mistletoe as big as a
hut, hung from nothing: a round tangle of forked green twigs, paired yellow-green leaves at the forks, clusters of pale sticky
berries, a broken stub of branch on top, threads of glue hanging below, a mint heart in the tangle. No face. Its berries stick to
the feet and its heart draws in whatever passes. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T2 #4a3228 56,40 55,30 58,22 [attache : branche]
T1 #96704c 55,38 54,30 [attache : reflet]
Px #c49a6c 58,22 [attache : cassure]
E #1f6b45 34,38 78,82 [boule : masse]
P #143d2c 78,60 76,70 70,78 60,82 52,82 62,78 70,70 74,60 [boule : ombre]
T1 #2f9a5c 56,60 46,50 40,44 [rameau : 1]
T1 #2f9a5c 46,50 44,42 [rameau : 1b]
T1 #2f9a5c 56,60 66,48 72,44 [rameau : 2]
T1 #2f9a5c 66,48 68,41 [rameau : 2b]
T1 #2f9a5c 56,60 42,64 36,62 [rameau : 3]
T1 #2f9a5c 42,64 38,70 [rameau : 3b]
T1 #2f9a5c 56,60 70,66 76,62 [rameau : 4]
T1 #2f9a5c 70,66 72,74 [rameau : 4b]
T1 #2f9a5c 56,60 52,74 48,80 [rameau : 5]
T1 #2f9a5c 56,60 60,74 64,80 [rameau : 5b]
T1 #2f9a5c 56,60 56,46 54,40 [rameau : 6]
E #6fd58a 37,41 42,45 [feuille : 1]
E #6fd58a 42,38 46,43 [feuille : 2]
E #6fd58a 70,40 75,45 [feuille : 3]
E #6fd58a 66,37 70,42 [feuille : 4]
E #6fd58a 33,60 38,64 [feuille : 5]
E #6fd58a 74,59 79,63 [feuille : 6]
E #6fd58a 36,69 40,73 [feuille : 7]
E #6fd58a 70,73 74,77 [feuille : 8]
E #6fd58a 45,78 50,82 [feuille : 9]
E #6fd58a 62,78 67,82 [feuille : 10]
E #b9f5a8 38,42 39,43 [feuille : reflet]
E #b9f5a8 71,41 72,42 [feuille : reflet]
E #e9e2c4 44,46 47,49 [baie : 1]
E #e9e2c4 48,44 51,47 [baie : 2]
E #e9e2c4 64,52 67,55 [baie : 3]
E #e9e2c4 40,56 43,59 [baie : 4]
E #e9e2c4 68,68 71,71 [baie : 5]
E #e9e2c4 46,70 49,73 [baie : 6]
E #e9e2c4 58,74 61,77 [baie : 7]
E #e9e2c4 72,54 75,57 [baie : 8]
Px #eafff4 45,47 [baie : reflet]
Px #eafff4 65,53 [baie : reflet]
Px #eafff4 69,69 [baie : reflet]
Px #eafff4 59,75 [baie : reflet]
T1 #cfe8c0 50,82 50,88 [fil : 1]
T1 #cfe8c0 60,82 61,91 [fil : 2]
T1 #cfe8c0 68,78 70,85 [fil : 3]
E #e9e2c4 49,88 51,90 [fil : goutte 1]
E #e9e2c4 60,91 62,93 [fil : goutte 2]
E #e9e2c4 69,85 71,87 [fil : goutte 3]
E #143d2c 50,54 62,66 [logement du coeur]
E #7cf0a8 52,56 60,64 [coeur]
E #eafff4 54,58 55,59 [point blanc]
"""

PIVOT = (56, 80)
MID = (56, 60)            # the heart
HEART = ("logement du coeur", "coeur", "point blanc")
TWIGS = ("rameau", "feuille", "baie")
BALL = ("boule",) + TWIGS + HEART
THREADS = ("fil",)
PALE, CLEAR, MINT = "#e9e2c4", "#eafff4", "#7cf0a8"


def baies_en_vol(pts, col=PALE):
    return [Em(col, x - 1, y - 1, x + 1, y + 1, "baie en vol") for x, y in pts]


def couronne(r, a0=0.0, n=4):
    """`n` berries in a ring of radius `r` round the heart (the crown)."""
    return baies_en_vol([(MID[0] + r * math.cos(TAU * (k / n) + a0), MID[1] + r * math.sin(TAU * (k / n) + a0)) for k in range(n)])


class GrandGui(Bete):
    ID = "grand_gui"
    W, H = 112, 96
    BOX = (34, 40, 78, 80)                 # x 34..78, y 40..80: pivot [56, 80], the threads hanging below
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = MID

    def rangees(self):
        F = self.f
        swing = lambda k: [(THREADS, where(lambda x, y: y > 84, move(k, 0)))]  # noqa: E731
        swell = lambda k: [(BALL, scale(MID, k, k))]  # noqa: E731
        spread = lambda k: [(TWIGS, toward(MID, -k))]  # noqa: E731
        lit = {"baie": CLEAR}
        idle = [F(), F(dy=-1, moves=swing(-1)), F(dy=-2, moves=swing(-1), coeur=1), F(dy=-1), F(moves=swing(1)), F(dy=1, moves=swing(1))]
        move_ = [F(tilt=4, moves=swing(-2)), F(dy=-1, tilt=6, moves=swing(-3)), F(dy=-2, tilt=4, moves=swing(-2)), F(dy=-1, tilt=2),
                 F(tilt=4, moves=swing(-1)), F(dy=1, tilt=5, moves=swing(-2))]
        tele = [F(dy=-1, moves=swell(1.03)), F(dy=-2, moves=swell(1.05), cols=lit, coeur=1), F(dy=-3, moves=swell(1.07), cols=lit, coeur=2),
                F(dy=-3, dx=1, moves=swell(1.07), cols=lit, coeur=2)]
        up = baies_en_vol([(44, 30), (56, 24), (68, 30), (50, 18), (62, 18)])
        attack = [F(dy=1, moves=swell(0.95), add=up), F(dy=1, add=up[:3]), F(), F()]
        tc = [F(tilt=12 * k, coeur=1 if k < 2 else 2, add=couronne(30, 0.4 * k)) for k in range(4)]
        couron = [F(tilt=50 + 10 * k, coeur=1 if k == 0 else 0, add=couronne(34 + 2 * k, 1.6 + 0.4 * k)) for k in range(4)]
        tg = [F(moves=swell(0.97) + swing(-1)), F(moves=swell(0.94) + [(THREADS, scale((60, 82), 1, 0.5))], coeur=1),
              F(moves=swell(0.92) + [(THREADS, scale((60, 82), 1, 0.3))], coeur=2), F(dx=-1, moves=swell(0.92) + [(THREADS, scale((60, 82), 1, 0.3))], coeur=2)]
        seed = [Em(PALE, 84, 56, 90, 62, "graine"), Px(CLEAR, (86, 58))]
        graine = [F(dx=2, moves=swell(1.06), coeur=1, add=seed), F(dx=1, moves=swell(1.02)), F(), F()]
        tb = [F(moves=spread(0.05)), F(moves=spread(0.1), coeur=1), F(moves=spread(0.15), coeur=2, cols=lit), F(dy=-1, moves=spread(0.15), coeur=2, cols=lit)]
        pull = lambda r: [Tm(1, "#cfe8c0", [(MID[0] + r * math.cos(a), MID[1] + r * math.sin(a)), (MID[0] + (r - 6) * math.cos(a), MID[1] + (r - 6) * math.sin(a))], "trait")  # noqa: E731
                          for a in (0.3, 1.9, 3.4, 4.9)]
        baies = [F(moves=spread(0.12), coeur=2, add=pull(40)), F(moves=spread(0.08), coeur=1, add=pull(34)), F(moves=spread(0.04), add=pull(30)), F()]
        droop = [(THREADS, move(0, 2))]
        recover = [F(dy=2, tilt=-6, moves=droop, coeur=1), F(dy=3, tilt=-8, moves=droop), F(dy=2, tilt=-4, moves=droop)]
        ring = lambda r, col=MINT: Tm(1, col, [(MID[0] + r * math.cos(TAU * i / 20), MID[1] + r * math.sin(TAU * i / 20)) for i in range(21)], "anneau")  # noqa: E731
        roar = [F(dy=1), F(dy=-1, moves=spread(0.08)), F(dy=-2, moves=spread(0.12), coeur=2, cols=lit, add=[ring(28)]),
                F(dy=-2, moves=spread(0.12), coeur=2, cols=lit, add=[ring(34)]), F(dy=-1, moves=spread(0.05), coeur=1, add=[ring(36, CLEAR)]), F()]
        dull = {"coeur": "#2fb98a"}
        hurt = [F(dx=-2, coeur="h", cols=dull, add=baies_en_vol([(32, 70), (80, 50)])), F(dx=-1)]
        dead = {"rameau": "#6e4b36", "feuille": "#96704c", "baie": "#c49a6c", "boule : masse": "#4a3228", "boule : ombre": "#2b1d1a"}
        split = ((56, 0), (56, 96))
        halves = lambda k: [Moitie(*split, -10 - 6 * k, -1, about=(50, 80), dy=3 * k), Moitie(*split, 10 + 6 * k, 1, about=(62, 80), dy=3 * k)]  # noqa: E731
        fall = baies_en_vol([(40, 88), (72, 90), (56, 93)], "#c49a6c")
        death = [F(dx=-2, coeur="h", cols=dull), F(dy=2, coeur=-1, cols=dead),
                 F(dy=4, coeur=-1, cols=dead, add=[fente([(56, 42), (56, 60), (56, 80)], w=2)] + fall),
                 F(dy=6, coeur=-2, cols=dead, cut=halves(0)), F(dy=6, coeur=-2, cols=dead, cut=halves(1)),
                 F(dy=8, coeur=-2, cols=dead, keep={"*": 0.4}, cut=halves(2)), self.vide(fall)]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.16, 0.18, 0.18, 0.18]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_couronne", tc, durations=[0.16, 0.16, 0.18, 0.18]),
            clip("couronne", couron, fps=10, events=[(0, "fire")]),
            clip("telegraph_graine", tg, durations=[0.16, 0.18, 0.2, 0.2]),
            clip("graine", graine, durations=[0.06, 0.08, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_baies", tb, durations=[0.18, 0.2, 0.22, 0.22]),
            clip("baies", baies, durations=[0.1, 0.12, 0.12, 0.14], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(GrandGui, __name__)
