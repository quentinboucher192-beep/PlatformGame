"""Outremonde, les Racines suspendues (2.232, the lords of the place): Le Pleure-Sève (120x80, box 50x56), an old split trunk that weeps
acid sap: a stout trunk on three roots, a crack down its front running with amber sap, two branches bowed like a weeping tree with
long strands of leaves and drops at their ends, a pool at its foot, an amber heart in the crack. No face. When it sobs the whole room
fills with sap. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T4 #4a3228 46,69 36,71 [racine : gauche]
T4 #4a3228 74,69 86,71 [racine : droite]
T3 #4a3228 60,69 61,71 [racine : milieu]
E #e08a2c 48,68 74,71 [flaque : sève]
E #ffc24a 52,69 58,70 [flaque : reflet]
P #6e4b36 42,72 44,50 42,32 46,20 54,16 66,16 74,20 78,32 76,50 78,72 [tronc : bois]
P #4a3228 78,72 76,50 78,32 74,20 70,30 72,50 70,72 [tronc : ombre]
T1 #4a3228 48,68 48,40 50,24 [tronc : écorce 1]
T1 #4a3228 70,66 71,44 [tronc : écorce 2]
T1 #96704c 45,60 45,36 47,24 [tronc : reflet]
E #2f9a5c 44,50 48,56 [tronc : mousse]
E #2f9a5c 67,26 72,30 [tronc : mousse]
P #2b1d1a 58,24 62,24 64,40 63,62 57,62 56,40 [fente : creux]
P #e08a2c 59,28 61,28 62,40 61,60 59,60 58,40 [sève : coulée]
T1 #ffc24a 60,30 60,38 [sève : reflet]
T3 #6e4b36 48,20 40,13 30,14 24,22 [branche : gauche]
T3 #6e4b36 72,20 80,13 90,14 96,22 [branche : droite]
T2 #6e4b36 58,16 56,8 52,4 [branche : haute]
T1 #96704c 47,19 40,12 31,13 [branche : reflet]
E #1f6b45 26,10 42,18 [feuillage : touffe gauche]
E #1f6b45 78,10 94,18 [feuillage : touffe droite]
E #1f6b45 48,2 58,9 [feuillage : touffe haute]
T1 #2f9a5c 26,16 23,28 24,40 [feuillage : brin]
T1 #2f9a5c 31,17 30,32 31,46 [feuillage : brin]
T1 #2f9a5c 37,17 37,30 38,38 [feuillage : brin]
T1 #2f9a5c 94,16 97,28 96,40 [feuillage : brin]
T1 #2f9a5c 89,17 90,32 89,46 [feuillage : brin]
T1 #2f9a5c 83,17 83,30 82,38 [feuillage : brin]
E #6fd58a 30,11 34,13 [feuillage : reflet]
E #6fd58a 84,11 88,13 [feuillage : reflet]
E #ffc24a 23,40 25,43 [larme : 1]
E #ffc24a 30,46 32,49 [larme : 2]
E #ffc24a 37,38 39,41 [larme : 3]
E #ffc24a 95,40 97,43 [larme : 4]
E #ffc24a 88,46 90,49 [larme : 5]
E #ffc24a 81,38 83,41 [larme : 6]
E #e08a2c 61,62 63,66 [larme : du pied]
E #8a4a1c 55,40 65,50 [logement du coeur]
E #ffc24a 57,42 63,48 [coeur]
E #fff2b0 58,43 59,44 [point blanc]
"""

PIVOT = (60, 72)
MID = (60, 45)            # the heart
HEART = ("logement du coeur", "coeur", "point blanc")
CROWN = ("branche", "feuillage", "larme")
BODY = ("tronc", "fente", "sève") + CROWN + HEART
SAP, GOLD, CLEAR, DUST = "#e08a2c", "#ffc24a", "#fff2b0", "#c49a6c"
LEFT, RIGHT = (46, 20), (74, 20)   # where the bowed branches leave the trunk


def flaque(w, h=3):
    return [Em(SAP, 60 - w, 71 - h, 60 + w, 71, "crue"), Tm(1, GOLD, [(60 - w + 4, 71 - h + 1), (60 - w // 2, 71 - h + 1)], "crue")]


def ring(r, col=GOLD, c=(60, 68)):
    return Tm(1, col, [(c[0] + r * math.cos(math.pi + math.pi * i / 12), c[1] + 0.35 * r * math.sin(math.pi + math.pi * i / 12)) for i in range(13)], "onde")


class PleureSeve(Bete):
    ID = "pleure_seve"
    W, H = 120, 80
    SHIFT = (0, 8)                         # the drawing 8 px lower: room above for the flying tears
    BOX = (35, 24, 85, 80)                 # x 35..85, y 24..80: pivot [60, 80]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        sway = lambda k: [(("feuillage", "larme"), where(lambda x, y: y > 20, move(k, 0)))]  # noqa: E731
        drip = lambda k: [("larme", move(0, k))]  # noqa: E731
        lift = lambda deg: [(("branche : gauche", "branche : reflet", "feuillage", "larme"), where(lambda x, y: x < 50, turn(LEFT, deg))),  # noqa: E731
                            (("branche : droite", "feuillage", "larme"), where(lambda x, y: x > 70, turn(RIGHT, -deg)))]
        lean = lambda deg: [(BODY, turn(PIVOT, deg))]  # noqa: E731
        idle = [F(), F(moves=sway(1)), F(moves=sway(1) + drip(1), coeur=1), F(moves=drip(2)), F(moves=sway(-1) + drip(1)), F(moves=sway(-1))]
        walk = [F(tilt=2, moves=[("racine : droite", move(0, -2))] + sway(-1)), F(tilt=1, moves=sway(-2)), F(dy=1),
                F(tilt=-2, moves=[("racine : gauche", move(0, -2))] + sway(1)), F(tilt=-1, moves=sway(2)), F(dy=1)]
        tele = [F(moves=lean(-4) + lift(-8)), F(moves=lean(-8) + lift(-16), coeur=1), F(moves=lean(-12) + lift(-22), coeur=2),
                F(dx=-1, moves=lean(-12) + lift(-22), coeur=2)]
        cracks = [fente([(82, 71), (90, 64)]), fente([(88, 71), (94, 67)])]
        attack = [F(moves=lean(6) + lift(10)), F(moves=lean(12) + lift(16), coeur=1, add=cracks + [Em(DUST, 86, 66, 98, 71, "poussière")]),
                  F(moves=lean(10) + lift(12), add=cracks), F(moves=lean(4)), F()]
        fat = [("larme", lambda q: q)]
        tl = [F(moves=sway(2)), F(moves=sway(-2) + drip(1), coeur=1), F(moves=sway(2) + drip(2), coeur=2), F(moves=sway(-2) + drip(2), coeur=2)]
        up = [Em(GOLD, x - 1, y - 2, x + 1, y + 1, "larme en vol") for x, y in ((30, 4), (44, 0), (76, 0), (90, 4), (60, 2))]
        larmes = [F(moves=lift(12), coeur=1, add=up), F(moves=lift(8), add=up[1:4]), F(moves=lift(4)), F()]
        flow = lambda k: [(("sève", "flaque"), scale((60, 71), 1 + 0.25 * k, 1))]  # noqa: E731
        tc = [F(moves=lift(10) + fat, coeur=1, add=flaque(16)), F(moves=lift(20) + flow(1), coeur=1, add=flaque(22)),
              F(moves=lift(30) + flow(2), coeur=2, add=flaque(28, 4)), F(dy=-1, moves=lift(32) + flow(2), coeur=2, add=flaque(32, 4))]
        crue = [F(moves=lift(32) + flow(2), coeur=2, add=flaque(44, 5)), F(moves=lift(24) + flow(1), coeur=1, add=flaque(50, 5)),
                F(moves=lift(12), add=flaque(54, 4)), F(add=flaque(56, 3))]
        squat = [(BODY, scale(PIVOT, 1.03, 0.93))]
        to = [F(moves=squat), F(moves=squat + lift(-10), coeur=1), F(moves=squat + lift(-16), coeur=2), F(dx=1, moves=squat + lift(-16), coeur=2)]
        onde = [F(dy=-2, moves=lift(14), coeur=1, add=[ring(20)]), F(dy=-1, moves=lift(10), add=[ring(32)]), F(moves=lift(4), add=[ring(44, CLEAR)]), F()]
        limp = lift(-12) + [(("feuillage", "larme"), move(0, 2))]
        recover = [F(moves=lean(4) + limp, coeur=1), F(moves=lean(5) + limp), F(moves=lean(3) + limp)]
        halo = lambda r, col=GOLD: Tm(1, col, [(MID[0] + r * math.cos(TAU * i / 16), MID[1] + r * math.sin(TAU * i / 16)) for i in range(17)], "anneau")  # noqa: E731
        roar = [F(dy=1), F(moves=lift(14)), F(moves=lift(26), coeur=2, add=[halo(10)]), F(moves=lift(30) + sway(1), coeur=2, add=[halo(16)]),
                F(moves=lift(20), coeur=1, add=[halo(18, CLEAR)]), F()]
        dull = {"coeur": SAP}
        hurt = [F(dx=-2, coeur="h", cols=dull, add=miettes(DUST, [(42, 40), (78, 34)])), F(dx=-1)]
        dry = {"sève": "#8a4a1c", "flaque": "#8a4a1c", "larme": "#8a4a1c", "feuillage": "#4a3228"}
        split = ((60, 0), (60, 72))
        halves = [Moitie(*split, -12, -1, about=(52, 71)), Moitie(*split, 14, 1, about=(68, 71), dx=3, dy=1)]
        stump = [Pm("#4a3228", [(42, 72), (44, 60), (52, 56), (58, 60), (64, 55), (72, 58), (78, 72)], "souche"),
                 Pm("#6e4b36", [(44, 60), (52, 56), (58, 60), (64, 55), (72, 58), (64, 60), (52, 60)], "souche"),
                 Em("#8a4a1c", 50, 69, 70, 72, "flaque séchée")]
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dry, moves=limp),
                 F(coeur=-1, cols=dry, moves=limp, add=[fente([(60, 18), (60, 40), (60, 70)], w=2)]),
                 F(coeur=-2, cols=dry, moves=limp + lean(3), add=[fente([(60, 18), (60, 40), (60, 70)], w=2)]),
                 F(coeur=-2, cols=dry, moves=limp, cut=halves), self.vide(stump), self.vide(stump)]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=6, events=[(2, "sfx:land"), (5, "sfx:land")]),
            clip("telegraph", tele, durations=[0.16, 0.18, 0.18, 0.18]),
            clip("attack", attack, durations=[0.05, 0.07, 0.1, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_larmes", tl, durations=[0.16, 0.16, 0.18, 0.18]),
            clip("larmes", larmes, durations=[0.06, 0.08, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_crue", tc, durations=[0.24, 0.26, 0.28, 0.3]),
            clip("crue", crue, durations=[0.12, 0.12, 0.14, 0.16], events=[(0, "fire")]),
            clip("telegraph_onde", to, durations=[0.2, 0.22, 0.24, 0.24]),
            clip("onde", onde, durations=[0.08, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=7),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(PleureSeve, __name__)
