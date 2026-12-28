"""Outremonde, les Racines suspendues (2.232, the lords of the place): Le Coprin (96x72, box 36x48), a tall ink cap: a shaggy pale bell
of a cap whose lower edge melts into black ink, drips hanging from it, a thick pale stem with a ring, a bulb in the ground and threads
of mycelium, a pink heart in the stem. No face. It melts away to come back elsewhere and leaves twins that look like it. Drawn by
the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #e9e2c4 38,71 30,71 25,72 [mycélium : gauche]
T1 #e9e2c4 58,71 66,71 71,72 [mycélium : droit]
E #cfe8c0 38,62 58,72 [pied : bulbe]
P #cfe8c0 42,64 43,44 53,44 54,64 [pied : tige]
P #c49a6c 51,64 51,44 53,44 54,64 [pied : ombre]
E #c49a6c 40,68 46,71 [pied : terre]
E #e9e2c4 40,46 56,50 [pied : anneau]
P #e9e2c4 34,48 34,36 37,28 42,24 48,22 54,24 59,28 62,36 62,48 [chapeau : blanc]
P #cfe8c0 56,26 59,28 62,36 62,46 58,46 58,34 [chapeau : ombre]
E #c49a6c 44,21 52,25 [chapeau : sommet]
P #c49a6c 39,32 41,29 42,33 [chapeau : écaille]
P #c49a6c 46,30 48,27 49,31 [chapeau : écaille]
P #c49a6c 53,31 55,28 56,32 [chapeau : écaille]
P #c49a6c 38,39 40,36 41,40 [chapeau : écaille]
P #c49a6c 50,37 52,34 53,38 [chapeau : écaille]
P #c49a6c 57,40 59,37 60,41 [chapeau : écaille]
P #c49a6c 44,41 46,38 47,42 [chapeau : écaille]
P #2b1d1a 34,44 62,44 62,50 58,52 56,49 52,53 48,50 44,54 40,50 36,52 34,48 [encre : bord]
T1 #6e1f52 36,46 60,46 [encre : reflet]
T1 #2b1d1a 38,52 38,57 [encre : coulure]
T1 #2b1d1a 52,53 52,58 [encre : coulure]
T1 #2b1d1a 59,51 60,55 [encre : coulure]
E #2b1d1a 37,57 39,59 [encre : goutte]
E #2b1d1a 51,58 53,60 [encre : goutte]
E #2b1d1a 59,55 61,57 [encre : goutte]
E #6e1f52 44,54 52,62 [logement du coeur]
E #ff7cc0 45,55 51,61 [coeur]
E #ffe0f2 47,57 48,58 [point blanc]
"""

PIVOT = (48, 72)
MID = (48, 58)            # the heart
NECK = (48, 46)           # where the cap sits on the stem
HEART = ("logement du coeur", "coeur", "point blanc")
CAP = ("chapeau", "encre")
BODY = ("pied",) + CAP + HEART
INK, PLUM, PINK, CLEAR, PALE = "#2b1d1a", "#6e1f52", "#ff7cc0", "#ffe0f2", "#e9e2c4"


def flaque(w, h=3, y=72):
    return [Em(INK, 48 - w, y - h, 48 + w, y, "flaque d'encre"), Tm(1, PLUM, [(48 - w + 3, y - h + 1), (48 - w // 3, y - h + 1)], "flaque d'encre")]


def spores(c, r, n=6, turn_=0.0, col=PINK):
    return etincelles(col, c, r, n, turn_)


class Coprin(Bete):
    ID = "coprin"
    W, H = 96, 72
    BOX = (30, 24, 66, 72)                 # x 30..66, y 24..72: pivot [48, 72]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        breathe = lambda k: [(CAP, scale((48, 50), 1, k))]  # noqa: E731
        drip = lambda k: [(("encre : coulure", "encre : goutte"), where(lambda x, y: y > 54, move(0, k)))]  # noqa: E731
        nod = lambda deg: [(CAP, turn(NECK, deg))]  # noqa: E731
        melt = lambda k: [(BODY, scale(PIVOT, 1 + 0.4 * k, 1 - 0.8 * k))]  # noqa: E731
        idle = [F(), F(moves=breathe(1.02)), F(moves=breathe(1.03) + drip(1), coeur=1), F(moves=breathe(1.02) + drip(2)), F(moves=drip(1)), F()]
        walk = [F(tilt=3), F(dy=-1, tilt=2, moves=drip(1)), F(dy=-2), F(dy=-1, tilt=-2, moves=drip(1)), F(tilt=-3), F(dy=-1)]
        tele = [F(moves=nod(-8)), F(moves=nod(-16), coeur=1), F(moves=nod(-22), coeur=2), F(dx=-1, moves=nod(-22), coeur=2)]
        ball = [Em(INK, 70, 30, 78, 38, "boule d'encre"), Px(PLUM, (72, 32))]
        attack = [F(moves=nod(14), coeur=1, add=ball), F(moves=nod(8)), F(moves=nod(3)), F()]
        ts = [F(tilt=-4, add=spores((48, 34), 20, 6, 0.0)), F(tilt=4, coeur=1, add=spores((48, 34), 22, 6, 0.2)),
              F(tilt=-4, coeur=2, add=spores((48, 34), 24, 8, 0.4)), F(tilt=4, coeur=2, add=spores((48, 34), 26, 8, 0.6))]
        spirale = [F(moves=breathe(1.06), coeur=1, add=spores((48, 34), 28 + 4 * k, 9, 0.3 * k)) for k in range(3)] + [F()]
        tf = [F(moves=melt(0.1) + drip(2), coeur=1, add=flaque(14)), F(moves=melt(0.25) + drip(3), coeur=2, add=flaque(18)),
              F(moves=melt(0.45), coeur=2, keep={"*": 0.6}, add=flaque(22, 4)), F(moves=melt(0.6), keep={"*": 0.3}, add=flaque(24, 4))]
        fonte = [F(moves=melt(0.5), keep={"*": 0.5}, add=flaque(20, 4)), F(moves=melt(0.25), coeur=1, add=flaque(16)),
                 F(moves=melt(0.08), add=flaque(10)), F(), F()]
        tj = [F(dx=-1, coeur=1), F(dx=1, coeur=1, add=spores((48, 40), 16)), F(dx=-2, coeur=2, add=spores((48, 40), 20, 8, 0.3)),
              F(dx=2, coeur=2, add=spores((48, 40), 24, 8, 0.6))]
        jumeaux = [F(coeur=1, add=spores((48, 40), 30, 10) + spores((48, 40), 20, 6, 0.5, CLEAR)), F(add=spores((48, 40), 34, 10, 0.2)), F(), F()]
        droop = nod(10) + drip(3)
        recover = [F(moves=droop + breathe(0.96), coeur=1), F(moves=droop + breathe(0.95)), F(moves=nod(6) + drip(2))]
        ring = lambda r, col=PINK: Tm(1, col, [(MID[0] + r * math.cos(TAU * i / 16), MID[1] - 18 + r * math.sin(TAU * i / 16)) for i in range(17)], "anneau")  # noqa: E731
        roar = [F(moves=breathe(0.97)), F(moves=breathe(1.04)), F(moves=breathe(1.08), coeur=2, add=[ring(18)]),
                F(moves=breathe(1.08), coeur=2, add=[ring(24)] + spores((48, 40), 26, 8)), F(moves=breathe(1.04), coeur=1, add=[ring(28, CLEAR)]), F()]
        dull = {"coeur": "#c2408c"}
        hurt = [F(dx=-2, coeur="h", cols=dull, add=miettes(PALE, [(30, 36), (66, 30)])), F(dx=-1)]
        black = {"chapeau : blanc": "#4a3228", "chapeau : ombre": INK, "pied : tige": "#c49a6c", "pied : bulbe": "#c49a6c"}
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, moves=nod(12) + drip(3), add=flaque(10)),
                 F(coeur=-1, cols=black, moves=nod(16) + melt(0.15), add=flaque(14)),
                 F(coeur=-2, cols=black, moves=melt(0.35), add=flaque(18, 4)),
                 F(coeur=-2, cols=black, moves=melt(0.6), keep={"*": 0.5}, add=flaque(22, 4)),
                 self.vide(flaque(24, 4)), self.vide(flaque(24, 3))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.16, 0.16]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_spirale", ts, durations=[0.18, 0.2, 0.2, 0.2]),
            clip("spirale", spirale, durations=[0.1, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("telegraph_fonte", tf, durations=[0.2, 0.22, 0.22, 0.2]),
            clip("fonte", fonte, durations=[0.06, 0.08, 0.1, 0.12, 0.14], events=[(0, "impact")]),
            clip("telegraph_jumeaux", tj, durations=[0.16, 0.18, 0.2, 0.2]),
            clip("jumeaux", jumeaux, durations=[0.08, 0.1, 0.12, 0.14], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.24, 0.3]),
        ]


emit(Coprin, __name__)
