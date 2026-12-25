"""Outremonde, les Racines suspendues (the elder wave's boss): Le Déraciné (144x80, box 46x40), a fallen tree that would not die: a
clod of torn roots standing on the right, a short trunk lying behind it, an amber heart in the clod. No face, no arms, no maw. Its
marks are those of its fiche (atelier_outremonde/racines_ainees/fiches/deracine.md), drawn by the kit om_kit_racines2."""
import math

from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #6e4b36 58,45 42,48 26,51 15,54 11,52 12,56 5,57 10,60 6,63 12,65 11,69 19,67 42,69 58,71 [tronc : bois]
P #96704c 58,45 42,48 26,51 15,54 15,57 26,54 42,51 58,48 [tronc : dessus]
P #2f9a5c 52,46 40,48 28,51 28,53 40,50 52,48 [tronc : mousse]
T1 #1f6b45 50,49 40,50 30,52 [tronc : mousse sombre]
P #2b1d1a 58,71 42,69 19,67 19,65 42,67 58,68 [tronc : dessous]
T1 #4a3228 52,57 38,57 24,58 [tronc : sillon haut]
T1 #4a3228 50,62 36,63 22,62 [tronc : sillon bas]
P #c49a6c 12,56 5,57 10,60 6,63 12,65 15,61 [tronc : échardes]
P #e9e2c4 10,58 6,60 10,61 [tronc : écharde claire]
T2 #4a3228 33,50 33,38 34,27 [crête : tige]
E #2f9a5c 26,23 34,27 [crête : feuille gauche]
E #2f9a5c 34,20 42,24 [crête : feuille droite]
E #2f9a5c 30,17 35,25 [crête : feuille haute]
E #1f6b45 34,36 42,40 [crête : feuille du milieu]
Px #b9f5a8 26,25 [crête : pointe]
Px #b9f5a8 42,22 [crête : pointe]
T1 #4a3228 21,53 21,45 [crête : petit rejet arrière]
E #2f9a5c 16,43 21,45 [crête : feuille arrière]
E #2f9a5c 21,41 26,43 [crête : feuille arrière 2]
T1 #4a3228 43,49 43,41 [crête : petit rejet avant]
E #2f9a5c 38,39 43,41 [crête : feuille avant]
E #2f9a5c 43,37 48,39 [crête : feuille avant 2]
T3 #6e4b36 59,40 56,33 57,28 [moignon : 1]
T3 #6e4b36 66,38 67,30 71,25 [moignon : 2]
T2 #6e4b36 67,30 63,27 [moignon : fourche]
T3 #6e4b36 73,42 78,37 79,32 [moignon : 3]
T1 #96704c 58,39 55,33 [moignon : dessus 1]
T1 #96704c 65,37 66,30 [moignon : dessus 2]
T1 #96704c 74,40 78,36 [moignon : dessus 3]
Px #c49a6c 57,28 [moignon : bout 1]
Px #c49a6c 71,25 [moignon : bout 2]
Px #c49a6c 79,32 [moignon : bout 3]
T3 #6e4b36 77,52 83,51 [racine : avant haute]
T3 #6e4b36 78,61 84,63 [racine : avant basse]
Px #c49a6c 83,51 [racine : bout haut]
Px #c49a6c 84,63 [racine : bout bas]
T4 #6e4b36 58,72 51,76 45,79 [appui : arrière]
T4 #6e4b36 65,75 65,79 [appui : milieu]
T4 #6e4b36 73,71 80,75 83,79 [appui : avant]
T1 #96704c 57,71 50,75 [appui : dessus arrière]
T1 #96704c 74,70 80,74 [appui : dessus avant]
P #4a3228 58,37 66,36 74,40 77,48 78,58 76,68 71,75 62,77 55,72 53,60 53,47 [motte : terre]
P #2b1d1a 77,58 76,68 71,75 62,77 66,71 72,64 [motte : ombre]
T2 #6e4b36 56,71 54,60 54,48 58,39 [motte : arc gauche]
T2 #6e4b36 57,48 61,44 70,43 75,49 [motte : racine concentrique haute]
T2 #96704c 56,66 60,71 70,72 75,65 [motte : racine concentrique basse]
P #96704c 57,45 59,45 59,46 57,46 [motte : motte 1]
P #96704c 72,47 74,47 74,48 72,48 [motte : motte 2]
P #96704c 70,69 72,69 72,70 70,70 [motte : motte 3]
P #cfe8c0 64,46 65,46 65,47 64,47 [motte : caillou 1]
P #cfe8c0 75,56 76,56 76,57 75,57 [motte : caillou 2]
P #cfe8c0 56,62 57,62 57,63 56,63 [motte : caillou 3]
P #cfe8c0 66,73 67,73 67,74 66,74 [motte : caillou 4]
E #4a3228 49,39 55,45 [paquet : 1]
E #6e4b36 49,39 55,41 [paquet : dessus 1]
E #4a3228 77,66 83,72 [paquet : 2]
E #6e4b36 77,66 83,68 [paquet : dessus 2]
T1 #e08a2c 66,50 66,44 [veine : haute]
T1 #e08a2c 60,60 54,62 [veine : gauche]
T1 #e08a2c 72,61 77,64 [veine : droite]
E #8a4a1c 60,50 72,64 [logement du coeur]
E #e08a2c 61,51 71,63 [anneau du coeur]
E #ffc24a 62,52 70,62 [coeur]
E #fff2b0 64,54 68,59 [point blanc]
"""

TRONC = ("tronc", "crête")
CRETE_G = ("crête",)
STUMPS = ("moignon",)
FRONT_ROOTS = ("racine",)
FEET = ("appui",)
HEART = ("logement du coeur", "anneau du coeur", "coeur", "point blanc", "veine")
BODY = ("motte", "paquet", "moignon", "racine") + HEART
ROOTS = STUMPS + FRONT_ROOTS + FEET
PIVOT = (57, 80)
JOINT = (58, 58)       # where the trunk leaves the clod: it turns round this point
MID = (66, 57)         # the heart: the roots turn round it when it rolls
DUST, PALE, GOLD, CLEAR = "#c49a6c", "#cfe8c0", "#ffc24a", "#fff2b0"


def ring(r, col=GOLD, c=MID, w=1):
    """A ring of radius `r` round the heart (the roar)."""
    pts = [(c[0] + r * math.cos(2 * math.pi * i / 16), c[1] + r * math.sin(2 * math.pi * i / 16)) for i in range(17)]
    return Tm(w, col, pts, "anneau")


def poussiere(x, y=79, r=3):
    return Em(DUST, x - r, y - r // 2 - 1, x + r, y, "poussière")


class Deracine(Bete):
    ID = "deracine"
    W, H = 144, 80
    BOX = (34, 40, 80, 80)             # x 34..80, y 40..80: pivot [57, 80]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : tige": [(33, 50), (33, 36), (34, 23)]}

    def rangees(self):
        F = self.f
        up = lambda k: [(BODY, move(0, -k))]  # noqa: E731
        lean = lambda k: [(CRETE_G, where(lambda x, y: y < 46, move(k, 0)))]  # noqa: E731
        idle = [F(), F(moves=up(1)), F(moves=up(1) + lean(1)), F(moves=up(1), coeur=1), F(moves=up(2)),
                F(moves=up(1) + [(STUMPS, toward(MID, -0.05))]), F(moves=lean(-1)), F(add=[Px("#96704c", (54, 78))])]
        lift = lambda name, k: [(name, move(0, -k))]  # noqa: E731
        walk = [F(moves=lift("appui : avant", 3) + lift("appui : dessus avant", 3)),
                F(tilt=1, moves=[(TRONC, where(lambda x, y: x > 40, move(0, -1)))]),
                F(moves=up(1), add=[poussiere(82)]),
                F(moves=[(TRONC, move(-2, 0))], add=[Px(DUST, (8, 78)), Px(DUST, (12, 79))]),
                F(moves=lift("appui : milieu", 3)),
                F(tilt=-1),
                F(moves=up(1), add=[poussiere(46)]),
                F(moves=[(TRONC, move(-2, 0)), (CRETE_G, where(lambda x, y: y < 46, move(-2, 0)))])]
        crouch = [(FEET, scale(PIVOT, 1, 0.6))]
        rock = lambda deg: [(BODY, turn((64, 76), -deg))]  # noqa: E731  -- the clod leans back on its feet, the trunk stays down
        tele = [F(moves=crouch), F(moves=crouch + rock(5)), F(moves=crouch + rock(15) + lift("appui : avant", 5)),
                F(moves=crouch + rock(25), crete=1), F(moves=crouch + rock(25) + [(STUMPS, toward(MID, -0.15))], coeur=2, crete=1),
                F(dx=1, moves=crouch + rock(25) + [(STUMPS, toward(MID, -0.15))], coeur=2, crete=1)]
        flat = [(BODY, scale(PIVOT, 1, 0.93))]
        cracks = [fente([(60, 79), (56, 70)]), fente([(70, 79), (74, 70)])]
        clouds = [poussiere(46, r=6), poussiere(88, r=6)]
        attack = [F(tilt=5, add=[Tm(2, "#96704c", [(70, 30), (72, 40)], "traînée")]),
                  F(tilt=10, moves=flat, add=cracks + clouds),
                  F(tilt=6, moves=flat + [(TRONC, move(0, -4))], add=cracks),
                  F(tilt=4, add=miettes("#96704c", [(50, 74), (86, 73), (90, 76)])),
                  F(tilt=2), F()]
        tuck = lambda k: [(ROOTS, toward(MID, k))]  # noqa: E731
        raised = [(TRONC, turn(JOINT, 10))]
        tr = [F(moves=tuck(0.33)), F(dy=4, moves=tuck(0.66)), F(dy=4, moves=tuck(0.66) + raised),
              F(dy=4, moves=tuck(0.66) + raised + [(ROOTS, turn(MID, 30))]),
              F(dy=4, dx=-4, moves=tuck(0.66) + raised + [(ROOTS, turn(MID, 30))], coeur=2),
              F(dy=4, dx=-3, moves=tuck(0.66) + raised + [(ROOTS, turn(MID, 30))], coeur=2,
                add=[eclat(DUST, (20, 79)), eclat(DUST, (28, 79), 0.4)])]
        spray = [Px("#6e4b36", (40, 66)), Px("#6e4b36", (36, 70)), Px("#4a3228", (42, 72))]
        roule = [F(dy=3, moves=tuck(0.5) + [(BODY + FEET, turn(MID, 45 * i))] + raised, add=spray if i == 4 else ()) for i in range(8)]
        clod = [Em("#6e4b36", 64, 22, 76, 34, "paquet arraché"), Em("#96704c", 66, 23, 74, 27, "paquet arraché")]
        dive = [(STUMPS, toward((64, 48), 0.6))]
        tm = [F(tilt=-10), F(tilt=-10, moves=dive), F(tilt=-10, moves=dive, add=[Em("#6e4b36", 62, 38, 74, 46, "paquet arraché")]),
              F(tilt=-10, add=clod), F(tilt=-10, add=clod, coeur=2), F(tilt=-10, dx=1, moves=[(STUMPS, turn((64, 45), -20))], add=clod, coeur=2)]
        hole = [Em("#2b1d1a", 62, 40, 70, 46, "trou")]
        motte = [F(moves=[(STUMPS, turn((64, 45), 60))], coeur=1), F(moves=[(STUMPS, turn((64, 45), 80))]),
                 F(add=hole), F(moves=[(STUMPS, turn((64, 45), 30))], add=hole), F(add=[Em("#4a3228", 63, 41, 69, 45, "trou")]), F()]
        dangle = [(FEET, scale(PIVOT, 1, 1.15))]
        arced = [(TRONC, turn(JOINT, -12))]
        splinters = [Px(DUST, (8, 79)), Px("#e9e2c4", (11, 79)), Px(DUST, (15, 78))]
        tc = [F(moves=[(TRONC, move(4, 0))]), F(moves=[(TRONC, move(4, 1))], add=splinters),
              F(dy=-6, moves=[(TRONC, move(10, 7))] + dangle, add=splinters), F(dy=-12, moves=[(TRONC, move(16, 13))] + arced + dangle),
              F(dy=-12, moves=[(TRONC, move(16, 13))] + arced + dangle + [(STUMPS, toward(MID, -0.15))], coeur=2),
              F(dy=-8, dx=1, moves=[(TRONC, move(12, 9))] + arced, coeur=2)]
        streaks = [Tm(1, PALE, [(x, 44), (x, 56)], "trait") for x in (40, 58, 76)]
        chute = [F(dy=-10, moves=[(TRONC, turn(JOINT, -30))], coeur=1), F(dy=-12, moves=[(TRONC, turn(JOINT, -20))]),
                 F(dy=-12), F(dy=-10, tilt=10), F(dy=-8, tilt=10, moves=dangle), F(dy=-5, tilt=6, moves=dangle, add=streaks)]
        back = lambda deg: [(TRONC, turn(JOINT, deg))]  # noqa: E731
        trv = [F(dy=3), F(dy=3, moves=back(30)), F(dy=3, moves=back(60), add=splinters), F(dy=3, moves=back(90)),
               F(dy=3, moves=back(90), coeur=2), F(dy=3, dx=1, moves=back(85), coeur=2)]
        trail = [Tm(2, "#e9e2c4", [(96, 20), (112, 34), (120, 50)], "traînée")]
        revers = [F(moves=back(135), coeur=2, add=trail), F(moves=back(180), coeur=2, add=[poussiere(108, r=6)]),
                  F(moves=back(176) + [(TRONC, move(0, -3))]), F(moves=back(170) + [(TRONC, move(-4, 0))]), F(moves=back(90)), F()]
        limp = [(ROOTS, move(0, 2))]
        recover = [F(tilt=8, moves=limp, coeur=1), F(tilt=8, moves=limp + [(CRETE_G, where(lambda x, y: y < 46, move(0, 2)))], coeur=1),
                   F(tilt=7, moves=limp)]
        spread = [(ROOTS, toward(MID, -0.12))]
        roar = [F(dy=2), F(), F(moves=raised), F(moves=raised + spread), F(moves=raised + spread, coeur=2, add=[ring(12)]),
                F(moves=raised + spread, coeur=2, add=[ring(17)], hide=("crête : feuille arrière", "crête : feuille avant")),
                F(moves=spread, coeur=1, add=[ring(17, CLEAR)]), F()]
        dull = {"coeur": "#e08a2c"}
        hurt = [F(dx=-2, coeur="h", cols=dull, add=miettes("#96704c", [(52, 70), (80, 66)])), F(dx=-1)]
        split = ((64, 0), (64, 80))
        halves = [Moitie(*split, -4, -1, about=(60, 78)), Moitie(*split, 22, 1, about=(70, 79), dx=6, dy=2)]
        black = {"veine": "#2b1d1a"}
        knees = [(FEET, scale(PIVOT, 1, 0.6))]
        stump = Pm("#4a3228", [(50, 80), (52, 70), (60, 68), (74, 69), (84, 72), (84, 80)], "souche")
        stump_top = Pm("#6e4b36", [(52, 70), (60, 68), (74, 69), (84, 72), (74, 72), (60, 71)], "souche")
        down = [(TRONC, chain(move(0, 6), turn((58, 74), 0)))]
        lying = [m for m in self.MARKS if m.label.startswith("tronc")] + [m for m in self.MARKS if m.label in ("crête : petit rejet avant",
                                                                                                                 "crête : feuille avant")]
        death = [F(dx=-2, coeur="h", cols=dull),
                 F(coeur=-1, cols=black),
                 F(coeur=-1, cols=black, moves=knees),
                 F(coeur=-1, cols=black, moves=knees, add=[fente([(66, 36), (65, 56), (64, 77)], w=2)]),
                 F(coeur=-2, cols=black, moves=knees, add=[fente([(66, 36), (65, 56), (64, 77)], w=2)] + miettes("#4a3228", [(56, 79), (70, 79), (76, 78)])),
                 F(coeur=-2, cols=black, moves=knees, cut=halves),
                 F(marks=lying + [stump, stump_top], moves=down, cols={"crête : feuille avant": "#1f6b45"}),
                 F(marks=lying + [stump, stump_top], moves=down)]
        return [
            clip("idle", idle, fps=7),
            clip("walk", walk, fps=7, events=[(2, "sfx:land"), (6, "sfx:land")]),
            clip("telegraph", tele, durations=[0.12, 0.12, 0.13, 0.13, 0.12, 0.13]),
            clip("attack", attack, durations=[0.05, 0.06, 0.08, 0.1, 0.08, 0.08], events=[(1, "hit")]),
            clip("telegraph_roule", tr, durations=[0.12, 0.14, 0.14, 0.14, 0.13, 0.13]),
            clip("roule", roule, fps=16, loop=True),
            clip("telegraph_motte", tm, durations=[0.12, 0.12, 0.13, 0.13, 0.12, 0.13]),
            clip("motte", motte, durations=[0.05, 0.07, 0.1, 0.12, 0.1, 0.11], events=[(0, "fire")]),
            clip("telegraph_chute", tc, durations=[0.1, 0.12, 0.13, 0.14, 0.13, 0.13]),
            clip("chute", chute, durations=[0.1, 0.14, 0.2, 0.25, 0.3, 0.6], events=[(0, "sfx:land")]),
            clip("telegraph_revers", trv, durations=[0.12, 0.14, 0.15, 0.15, 0.14, 0.15]),
            clip("revers", revers, durations=[0.03, 0.04, 0.05, 0.05, 0.06, 0.07], events=[(1, "hit")]),
            clip("recover", recover, durations=[0.12, 0.15, 0.18]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.1, 0.12, 0.12, 0.12, 0.12, 0.12]),
        ]


emit(Deracine, __name__)
