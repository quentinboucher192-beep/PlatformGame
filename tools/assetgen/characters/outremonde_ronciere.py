"""Outremonde, les Racines suspendues (2.232, the lords of the place): La Roncière (112x64, box 48x40), a bramble that took root in a
whole room: a mound of thorny arcs on two clutching roots, two stems raised on top with a flower each, one long thorny whip lying
forward, a pink heart in the tangle. No face, no eyes. It shuts Nova between two walls of thorns, then whips what it holds.
Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T3 #4a3228 31,62 24,63 [appui : gauche]
T3 #4a3228 72,62 80,63 [appui : droit]
P #4a3228 27,64 26,56 29,47 35,39 43,33 52,30 61,31 69,36 75,44 77,53 76,64 [motte : masse]
P #2b1d1a 76,64 77,53 75,44 71,52 69,64 [motte : ombre]
P #1f6b45 30,50 36,41 44,35 52,33 48,38 40,44 34,52 [motte : mousse]
T2 #6e4b36 29,62 32,50 40,41 52,36 62,37 [ronce : arc haut]
T2 #6e4b36 36,64 40,53 50,46 62,46 72,53 [ronce : arc milieu]
T2 #6e4b36 28,56 36,52 46,57 56,61 [ronce : arc bas]
T2 #6e4b36 74,61 71,49 64,40 56,34 [ronce : arc droit]
T1 #96704c 33,49 40,42 50,38 [ronce : reflet haut]
T1 #96704c 42,52 50,48 60,48 [ronce : reflet milieu]
P #c49a6c 33,50 29,48 33,48 [épine : 1]
P #c49a6c 41,41 39,37 43,40 [épine : 2]
P #c49a6c 55,36 56,32 57,36 [épine : 3]
P #c49a6c 66,41 69,38 67,42 [épine : 4]
P #c49a6c 72,52 76,50 73,54 [épine : 5]
P #c49a6c 40,53 36,52 40,51 [épine : 6]
P #c49a6c 46,57 45,61 47,58 [épine : 7]
P #c49a6c 62,46 63,43 64,46 [épine : 8]
E #2f9a5c 36,43 40,46 [feuille : 1]
E #2f9a5c 64,35 68,38 [feuille : 2]
E #2f9a5c 30,56 34,59 [feuille : 3]
E #6fd58a 37,43 38,44 [feuille : reflet]
E #6e1f52 66,55 68,57 [mûre : 1]
E #6e1f52 34,46 36,48 [mûre : 2]
E #6e1f52 70,46 72,48 [mûre : 3]
T2 #6e4b36 49,32 46,23 49,15 [crête : tige gauche]
T2 #6e4b36 58,32 62,23 60,17 [crête : tige droite]
P #c49a6c 47,24 43,22 47,22 [crête : épine gauche]
P #c49a6c 61,24 65,22 61,22 [crête : épine droite]
E #ff7cc0 46,11 52,16 [crête : fleur gauche]
E #ff7cc0 57,13 63,18 [crête : fleur droite]
Px #ffe0f2 49,13 [crête : coeur de fleur]
Px #ffe0f2 60,15 [crête : coeur de fleur]
T2 #6e4b36 75,50 82,46 88,46 93,50 95,55 [fouet : tige]
T1 #96704c 76,49 82,45 88,45 [fouet : reflet]
P #c49a6c 82,46 83,42 84,46 [fouet : épine]
P #c49a6c 89,46 91,43 90,47 [fouet : épine]
P #c49a6c 93,51 97,50 94,52 [fouet : épine]
E #ff7cc0 94,54 98,58 [fouet : bourgeon]
T1 #c2408c 50,45 46,42 [veine : 1]
T1 #c2408c 58,45 62,42 [veine : 2]
E #6e1f52 47,44 59,56 [logement du coeur]
E #ff7cc0 49,46 57,54 [coeur]
E #ffe0f2 51,48 53,50 [point blanc]
"""

PIVOT = (52, 64)
MID = (53, 50)            # the heart
BASE = (75, 50)           # where the whip leaves the mound
HEART = ("logement du coeur", "coeur", "point blanc", "veine")
BODY = ("motte", "ronce", "épine", "feuille", "mûre", "crête", "fouet") + HEART
CREST = ("crête",)
WHIP = ("fouet",)
ROOTS = ("appui",)
DUST, PINK, CLEAR, DARK = "#c49a6c", "#ff7cc0", "#ffe0f2", "#2b1d1a"


def mur(x, h, col="#6e4b36"):
    """A wall of thorns coming out of the ground at x, `h` pixels high (the cage)."""
    top = 64 - h
    return [Tm(2, col, [(x, 64), (x - 1, top + h // 2), (x + 1, top)], "mur"),
            Pm(DUST, [(x, top + 2), (x - 4, top), (x, top - 1)], "mur"), Pm(DUST, [(x, top + h // 2), (x + 4, top + h // 2 - 2), (x + 1, top + h // 2 - 2)], "mur")]


def poussiere(x, y=63, r=3):
    return Em(DUST, x - r, y - r // 2 - 1, x + r, y, "poussière")


class Ronciere(Bete):
    ID = "ronciere"
    W, H = 112, 64
    BOX = (28, 24, 76, 64)                 # x 28..76, y 24..64: pivot [52, 64]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        up = lambda k: [(BODY, where(lambda x, y: y < 60, move(0, -k)))]  # noqa: E731
        sway = lambda k: [(CREST, where(lambda x, y: y < 28, move(k, 0)))]  # noqa: E731
        whip = lambda deg: [(WHIP, turn(BASE, deg))]  # noqa: E731
        swell = lambda k: [(BODY, scale(PIVOT, k, k))]  # noqa: E731
        idle = [F(), F(moves=up(1)), F(moves=up(1) + sway(1), coeur=1), F(moves=up(1) + whip(-4)), F(moves=sway(-1)), F(coeur=1)]
        lift = lambda name, k: [(name, move(0, -k))]  # noqa: E731
        walk = [F(tilt=2, moves=lift("appui : droit", 2)), F(tilt=1, moves=sway(-1) + whip(-6), add=[poussiere(82)]),
                F(moves=up(1)), F(tilt=-2, moves=lift("appui : gauche", 2) + sway(1)), F(tilt=-1, moves=whip(4), add=[poussiere(24)]),
                F(moves=up(1))]
        tele = [F(moves=whip(-30)), F(moves=whip(-60) + up(1), coeur=1), F(moves=whip(-95) + up(1) + sway(-1), coeur=2),
                F(dx=-1, moves=whip(-110) + up(1) + sway(-2), coeur=2)]
        trail = [Tm(1, CLEAR, [(80, 30), (94, 38), (100, 50)], "traînée")]
        attack = [F(moves=whip(-40), add=trail), F(dx=2, moves=whip(18), coeur=1, add=[poussiere(98, r=4)]),
                  F(dx=1, moves=whip(12)), F(moves=whip(4)), F()]
        bristle = [("épine", toward(MID, -0.25)), ("crête : épine gauche", move(-2, -1)), ("crête : épine droite", move(2, -1))]
        tv = [F(moves=swell(1.03), coeur=1), F(moves=swell(1.06) + bristle, coeur=2), F(moves=swell(1.08) + bristle, coeur=2),
              F(dx=-1, moves=swell(1.08) + bristle, coeur=2)]
        spray = [Pm(DUST, [(x, y), (x + 3, y - 2), (x + 1, y + 1)], "éclat d'épine") for x, y in ((80, 30), (88, 38), (84, 22))]
        volee = [F(moves=swell(0.96), coeur=1, add=spray), F(moves=swell(0.98), add=spray[:2]), F(), F()]
        dig = [(ROOTS, scale(PIVOT, 1.15, 0.5))]
        tc = [F(moves=dig), F(moves=dig + up(1), coeur=1, add=mur(18, 4) + mur(88, 4)),
              F(moves=dig + up(2) + sway(-1), coeur=2, add=mur(18, 8) + mur(88, 8)),
              F(dx=-1, moves=dig + up(2) + sway(1), coeur=2, add=mur(18, 10) + mur(88, 10))]
        cage = [F(dy=1, moves=dig, coeur=1, add=mur(18, 28) + mur(88, 28) + [poussiere(18, r=5), poussiere(88, r=5)]),
                F(dy=1, moves=dig, add=mur(18, 22) + mur(88, 22)), F(moves=dig, add=mur(18, 14) + mur(88, 14)), F()]
        plunge = lambda deg: whip(deg) + [("fouet : bourgeon", move(0, 2))]  # noqa: E731
        tt = [F(moves=whip(-20)), F(moves=whip(-50) + up(1), coeur=1), F(moves=plunge(30) + up(1), coeur=2, add=[poussiere(94, r=4)]),
              F(moves=plunge(36), coeur=2, add=[poussiere(94, r=5)])]
        bump = lambda x: [Em("#6e4b36", x - 4, 60, x + 4, 64, "motte soulevée"), Px(DUST, (x - 2, 59)), Px(DUST, (x + 3, 60))]  # noqa: E731
        tracante = [F(moves=plunge(36), coeur=1, add=bump(96)), F(moves=plunge(36), add=bump(100)), F(moves=whip(10)), F()]
        limp = [(CREST, where(lambda x, y: y < 30, move(0, 3))), (WHIP, turn(BASE, 25))]
        recover = [F(dy=1, moves=limp, coeur=1), F(dy=1, moves=limp), F(moves=limp)]
        erect = [(CREST, where(lambda x, y: y < 28, move(0, -3)))]
        ring = lambda r, col=PINK: Tm(1, col, [(MID[0] + r * math.cos(TAU * i / 16), MID[1] + r * math.sin(TAU * i / 16)) for i in range(17)], "anneau")  # noqa: E731
        roar = [F(dy=1), F(moves=erect + bristle), F(moves=erect + bristle + swell(1.04), coeur=2, add=[ring(12)]),
                F(moves=erect + bristle + swell(1.06), coeur=2, add=[ring(18)]), F(moves=erect, coeur=1, add=[ring(20, CLEAR)]), F()]
        dull = {"coeur": "#c2408c"}
        hurt = [F(dx=-2, coeur="h", cols=dull, add=miettes(DUST, [(30, 44), (74, 40)])), F(dx=-1)]
        black = {"veine": DARK, "crête : fleur gauche": "#6e1f52", "crête : fleur droite": "#6e1f52"}
        split = ((53, 0), (53, 64))
        halves = [Moitie(*split, -14, -1, about=(44, 63)), Moitie(*split, 16, 1, about=(62, 63), dx=3, dy=1)]
        pile = [Pm("#4a3228", [(30, 64), (36, 58), (48, 55), (62, 56), (74, 60), (78, 64)], "tas"),
                Tm(1, "#6e4b36", [(34, 62), (46, 58), (60, 59), (72, 62)], "tas"), Pm(DUST, [(44, 58), (42, 55), (45, 57)], "tas"),
                Pm(DUST, [(62, 57), (64, 54), (64, 57)], "tas")]
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=black, moves=limp),
                 F(coeur=-1, cols=black, moves=limp, add=[fente([(53, 32), (53, 48), (52, 62)], w=2)]),
                 F(coeur=-2, cols=black, moves=limp + swell(0.94), add=[fente([(53, 32), (53, 48), (52, 62)], w=2)]),
                 F(coeur=-2, cols=black, moves=limp, cut=halves), self.vide(pile), self.vide(pile)]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=7, events=[(1, "sfx:land"), (4, "sfx:land")]),
            clip("telegraph", tele, durations=[0.14, 0.15, 0.16, 0.15]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_volee", tv, durations=[0.16, 0.18, 0.18, 0.18]),
            clip("volee", volee, durations=[0.06, 0.08, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_cage", tc, durations=[0.2, 0.22, 0.24, 0.24]),
            clip("cage", cage, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("telegraph_tracante", tt, durations=[0.18, 0.2, 0.2, 0.22]),
            clip("tracante", tracante, durations=[0.08, 0.1, 0.1, 0.12], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(Ronciere, __name__)
