"""Outremonde, les Racines suspendues (the elder wave's boss): Haute-Voile (96x72, box 40x34), an immense seed that sails and never
lands: a pot-bellied seed below, ONE immense sail raised on it from a single edge, hung on a stalk, a pink heart in the seed. No head,
no beak, no legs. Its marks are those of its fiche (atelier_outremonde/racines_ainees/fiches/haute_voile.md), drawn by the kit
om_kit_racines2."""
import math

from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #ff7cc0 66,51 66,40 60,25 50,14 41,9 28,14 16,23 8,34 6,45 16,44 28,47 42,50 54,53 [voile : toile]
P #ffe0f2 41,10 28,15 17,23 9,34 22,31 34,22 [voile : haut]
P #c2408c 66,51 66,40 61,31 52,44 42,50 54,53 [voile : bas]
T1 #c2408c 47,40 41,11 [voile : nervure]
T1 #c2408c 47,40 30,15 [voile : nervure]
T1 #c2408c 47,40 18,24 [voile : nervure]
T1 #c2408c 47,40 10,34 [voile : nervure]
T1 #c2408c 47,40 8,44 [voile : nervure]
T1 #c2408c 47,40 22,45 [voile : nervure]
T1 #c2408c 47,40 56,22 [voile : nervure]
T1 #c2408c 47,40 63,33 [voile : nervure]
T2 #6e1f52 66,51 66,40 60,25 50,14 41,9 [voile : bord d'attaque]
T1 #6e1f52 6,37 11,39 7,42 [voile : accroc bas]
T1 #6e1f52 12,24 17,27 13,29 [voile : accroc haut]
T3 #96704c 50,57 47,38 42,14 41,9 [mât : pétiole]
T1 #c49a6c 49,56 46,38 41,15 [mât : bord]
Px #4a3228 47,38 [mât : noeud]
Px #4a3228 43,21 [mât : noeud]
P #2f9a5c 41,9 46,4 51,4 46,9 [crête : feuille avant]
P #2f9a5c 41,9 40,3 43,2 43,8 [crête : feuille haute]
P #2f9a5c 41,9 35,5 33,7 38,10 [crête : feuille arrière]
Px #b9f5a8 51,4 [crête : pointe]
Px #b9f5a8 43,2 [crête : pointe]
Px #b9f5a8 33,7 [crête : pointe]
E #1f6b45 24,58 33,62 [graine : foliole]
P #6e4b36 31,58 38,53 50,51 62,53 71,56 80,61 70,64 60,67 48,68 38,66 32,63 [graine : écorce]
P #96704c 31,58 38,53 50,51 62,53 50,55 38,57 [graine : haut]
P #c49a6c 40,54 48,53 44,55 [graine : reflet]
P #4a3228 80,61 70,64 60,67 48,68 58,64 70,61 [graine : bas]
T1 #2b1d1a 37,60 54,60 70,59 [graine : strie]
T1 #2b1d1a 41,63 58,64 [graine : strie]
T1 #2b1d1a 44,57 58,56 [graine : strie]
T2 #4a3228 47,67 42,69 38,71 [radicelle]
Px #96704c 38,71 [radicelle : bout]
E #6e1f52 59,55 67,63 [logement du coeur]
E #ff7cc0 60,56 66,62 [coeur]
E #ffe0f2 62,58 65,61 [point blanc]
"""

SAIL = ("voile",)
RIG = ("voile", "mât", "crête")
SEED = ("graine", "radicelle", "logement du coeur", "coeur", "point blanc")
BASE = (50.0, 57.0)    # the foot of the stalk: the sail turns round it
MID = (63.0, 59.0)     # the heart
WHITE, PALE, LIGHT = "#eafff4", "#ffe0f2", "#ff7cc0"


def ring(r, col=LIGHT, c=MID):
    pts = [(c[0] + r * math.cos(2 * math.pi * i / 16), c[1] + r * math.sin(2 * math.pi * i / 16)) for i in range(17)]
    return Tm(1, col, pts, "anneau")


def streaks(n, x0=14, k=0):
    """`n` pale strokes behind it (it sails right), `k` pixels longer."""
    return [Tm(1, PALE, [(x0 - k, 50 + 5 * i), (x0 + 12, 50 + 5 * i)], "trait") for i in range(n)]


def blade(x, y, ang):
    a = math.radians(ang)
    return Pm(PALE, [(x - 3 * math.cos(a), y - 3 * math.sin(a)), (x + math.sin(a), y - math.cos(a)), (x + 3 * math.cos(a), y + 3 * math.sin(a)),
                     (x - math.sin(a), y + math.cos(a))], "lame")


class HauteVoile(Bete):
    ID = "haute_voile"
    W, H = 96, 72
    BOX = (35, 38, 75, 72)             # x 35..75, y 38..72: pivot [55, 72]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : feuille haute": [(41, 9), (40, 1), (43, 0), (43, 8)]}

    def rangees(self):
        F = self.f
        fill = lambda k: [(SAIL, where(lambda x, y: x > 20, move(k, 0)))]  # noqa: E731
        seed = lambda k: [(SEED, move(0, k))]  # noqa: E731
        ripple = lambda k: [(SAIL, where(lambda x, y: x < 18, move(0, k)))]  # noqa: E731
        idle = [F(), F(moves=fill(1)), F(moves=fill(1) + seed(-1)), F(moves=fill(2), coeur=1), F(moves=fill(1)),
                F(moves=seed(1) + [("radicelle", move(1, 0))]), F(moves=fill(-1) + ripple(1)), F(moves=[("crête", move(-1, 0))])]
        mast = lambda deg: [(RIG, turn(BASE, deg))]  # noqa: E731
        wave = lambda x0, x1: [(SAIL, where(lambda x, y: x0 <= x < x1, move(0, -1)))]  # noqa: E731
        move_ = [F(moves=mast(4)), F(moves=mast(4) + wave(50, 70)), F(moves=mast(4) + wave(25, 50)), F(moves=mast(4) + wave(0, 25) + ripple(1)),
                 F(moves=mast(4) + seed(1)), F(moves=mast(2)), F(moves=mast(2) + [("radicelle", move(-1, 0))]), F()]
        full = lambda k: [(SAIL, scale(BASE, 1 + k, 1 + k * 0.6))]  # noqa: E731
        lean = [(SEED, turn(MID, 8))]
        tele = [F(moves=mast(8)), F(moves=mast(8) + full(0.04)), F(moves=mast(8) + full(0.04) + lean), F(moves=mast(8) + full(0.08) + lean),
                F(moves=mast(8) + full(0.08) + lean, coeur=2, crete=1), F(dx=1, moves=mast(8) + full(0.08) + lean, coeur=2, crete=1, add=streaks(2))]
        dust = [Em(LIGHT, 30, 66, 34, 69, "poussière")]
        attack = [F(moves=mast(8) + full(0.08) + lean, add=streaks(3)), F(moves=mast(8) + full(0.08) + lean + ripple(-1), add=streaks(3, k=6)),
                  F(moves=mast(8) + full(0.08) + lean + seed(-1), add=streaks(3, k=6) + dust), F(moves=mast(8) + full(0.08) + lean + seed(1), add=streaks(3)),
                  F(moves=mast(8) + full(0.08) + lean, add=streaks(2, x0=10)), F(moves=mast(8) + full(0.08) + lean)]
        back = [(SEED, turn(MID, -6))]
        slit = [Em("#2b1d1a", 46, 65, 66, 67, "fente")]
        pips = [Em("#c49a6c", 47 + 4 * i, 64, 49 + 4 * i, 67, "pépin") for i in range(5)]
        tp = [F(moves=back), F(moves=back, add=slit), F(moves=back, add=slit + pips), F(moves=back + seed(3), add=slit + pips),
              F(moves=back + seed(3), add=slit + pips, coeur=2, crete=1), F(dx=1, moves=back + seed(3), add=slit + pips, coeur=2, crete=1)]
        pepins = [F(moves=lean, add=slit), F(moves=seed(-4) + ripple(1), add=slit), F(moves=seed(-4)), F(moves=seed(2)), F(moves=full(-0.03)), F()]
        rake = [(SAIL, turn(BASE, -10))]
        fringe = [("voile : accroc bas", move(-2, 1)), ("voile : accroc haut", move(-2, 1))]
        fan = [blade(84, 54 + 5 * i, -10 + 10 * i) for i in range(3)]
        loose = [blade(30 - 2 * i, 40 + 4 * i, 20) for i in range(3)]
        tl = [F(moves=rake), F(moves=rake + fringe), F(moves=rake + fringe, add=loose), F(moves=rake, add=fan), F(moves=rake, add=fan, coeur=2),
              F(dx=1, moves=rake, add=fan, coeur=2)]
        lames = [F(moves=mast(-10), coeur=2), F(moves=mast(-10), add=fan, coeur=2), F(moves=mast(-4), add=fan), F(moves=fringe, add=fan),
                 F(moves=mast(-10)), F()]
        fwd = lambda deg: [(RIG, turn(BASE, deg))]  # noqa: E731
        pocket = [(SAIL, chain(turn(BASE, 25), scale(BASE, 0.9, 0.8), move(4, 4)))]
        white = {"voile : nervure": WHITE}
        tc = [F(moves=fwd(10)), F(moves=fwd(20)), F(moves=pocket), F(moves=pocket + full(0.06)), F(moves=pocket + full(0.06), cols=white, coeur=2),
              F(dx=1, moves=pocket + full(0.06), cols=white, coeur=2)]
        under = [(RIG, scale(BASE, 1, -0.3))]
        arc = [Tm(2, WHITE, [(20, 66), (40, 70), (56, 71), (72, 70), (90, 66)], "arc")]
        clouds = [Em(LIGHT, 18, 64, 23, 69, "nuage"), Em(LIGHT, 86, 64, 91, 69, "nuage")]
        claquement = [F(moves=under, add=arc, coeur=2), F(moves=under, add=arc + clouds, coeur=2),
                      F(moves=[(RIG, chain(scale(BASE, 1, 0.3), turn(BASE, 60)))]), F(moves=[(RIG, chain(scale(BASE, 1, 0.6), turn(BASE, 20)))]),
                      F(moves=full(0.04)), F()]
        limp = [(SAIL, chain(scale(BASE, 0.85, 0.8), move(-2, 6)))]
        recover = [F(moves=limp + seed(2), coeur=1), F(dx=2, moves=limp + seed(2), coeur=1), F(moves=full(-0.04))]
        folded = [(SAIL, scale(BASE, 0.35, 1))]
        roar = [F(moves=[(SAIL, scale(BASE, 0.6, 1))]), F(moves=folded), F(moves=full(0.12)), F(moves=full(0.1), coeur=2, add=[ring(12)]),
                F(moves=full(0.1), coeur=2, crete=1, add=[ring(18)]), F(moves=full(0.06) + ripple(1), coeur=1), F(add=[ring(18, PALE)]), F()]
        dull = {"coeur": "#c2408c"}
        hurt = [F(dx=-2, moves=mast(-10), coeur="h", cols=dull), F(dx=-1, moves=mast(-5))]
        torn = [fente([(46, 14), (36, 30), (28, 46)], col="#6e1f52", w=2)]
        half_off = [(SAIL, where(lambda x, y: x < 36, move(-5, 8)))]
        snapped = [(("voile", "crête"), chain(turn((46, 34), -40), move(0, 10))), ("mât", where(lambda x, y: y < 34, turn((46, 34), -40)))]
        shroud = [(RIG, chain(scale(BASE, 1.1, 0.25), move(0, 4)))]
        pale = {"voile": "#e9e2c4", ("voile : nervure", "voile : bord d'attaque", "voile : accroc bas", "voile : accroc haut"): "#cfe8c0"}
        fallen = lambda k, deg=0: [("*", chain(turn(MID, deg), move(0, k)))]  # noqa: E731
        death = [F(dx=-2, moves=mast(-10), coeur="h", cols=dull),
                 F(moves=mast(-10), coeur=-1),
                 F(moves=mast(-10), coeur=-1, add=torn),
                 F(moves=mast(-10) + half_off, coeur=-1, add=torn),
                 F(moves=snapped, coeur=-2),
                 F(moves=shroud + fallen(3), coeur=-2),
                 F(moves=shroud + fallen(4, 20), coeur=-2),
                 F(moves=shroud + fallen(4, 20), coeur=-2, cols=pale)]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.13, 0.13, 0.13, 0.14, 0.13, 0.14]),
            clip("attack", attack, fps=12, loop=True),
            clip("telegraph_pepins", tp, durations=[0.12, 0.12, 0.13, 0.13, 0.12, 0.13]),
            clip("pepins", pepins, durations=[0.05, 0.08, 0.1, 0.12, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_lames", tl, durations=[0.12, 0.12, 0.13, 0.13, 0.12, 0.13]),
            clip("lames", lames, durations=[0.06, 0.12, 0.12, 0.12, 0.06, 0.12], events=[(0, "fire"), (4, "fire")]),
            clip("telegraph_claquement", tc, durations=[0.12, 0.12, 0.13, 0.13, 0.12, 0.13]),
            clip("claquement", claquement, durations=[0.04, 0.06, 0.08, 0.09, 0.09, 0.09], events=[(0, "hit")]),
            clip("recover", recover, durations=[0.12, 0.15, 0.18]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.1, 0.12, 0.12, 0.12, 0.12, 0.12]),
        ]


emit(HauteVoile, __name__)
