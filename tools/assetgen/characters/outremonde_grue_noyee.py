"""Outremonde, La Forge noyée (seigneur 5) : La Grue noyée (132x116, box 40x60), la vieille grue de coulée restée debout quand
la forge s'est noyée : un socle sur deux roues de fonte, le mât en treillis, la cabine rouillée où bat le cœur de braise, la
flèche vers l'avant et sa chaîne, le crochet ; à l'arrière la contre-flèche et son lest rougi. Son crochet ramène Nova, sa
chaîne balaie la salle, son lest tombe plein de fonte. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
T3 #3b4249 38,44 24,48 [contre-flèche]
P #23282e 16,44 26,44 26,56 16,56 [lest]
T1 #c2481c 17,54 25,54 [lest : lueur]
T2 #3b4249 41,106 43,56 [mât : gauche]
T2 #3b4249 57,106 55,56 [mât : droit]
T1 #5b656e 42,100 56,90 [mât : croisillon]
T1 #5b656e 56,90 42,80 [mât : croisillon]
T1 #5b656e 42,80 56,70 [mât : croisillon]
T1 #5b656e 56,70 43,60 [mât : croisillon]
P #23282e 30,106 68,106 70,114 28,114 [socle]
E #3b4249 30,108 38,116 [roue : arrière]
E #3b4249 60,108 68,116 [roue : avant]
E #5b656e 33,111 35,113 [roue : moyeu]
E #5b656e 63,111 65,113 [roue : moyeu]
P #6e3a3d 38,57 60,57 60,41 38,41 [cabine]
T1 #955851 39,42 59,42 [cabine : reflet]
P #45222a 36,41 62,41 58,36 40,36 [cabine : toit]
E #5a1a0c 44,45 54,55 [logement du coeur]
E #ff9a3a 45,46 53,54 [coeur]
E #fff2d0 47,47 48,48 [point blanc]
T3 #3b4249 58,44 94,36 [flèche]
T1 #5b656e 58,42 92,35 [flèche : reflet]
E #23282e 92,35 96,39 [flèche : poulie]
T1 #5b656e 94,38 94,66 [chaîne]
T2 #87939d 94,66 94,71 90,75 86,71 [crochet]
"""

GROUND = 116
JIB = (58, 43)
TIP = (94, 37)
BRAS = ("flèche", "chaîne", "crochet")


def fleche(deg):
    return [(BRAS, turn(JIB, deg))]


def chaine(deg, k=1.0):
    """La chaîne et le crochet qui balancent autour de la poulie (deg), la chaîne longue de k."""
    return [("chaîne", chain(scale(TIP, 1.0, k), turn(TIP, deg))), ("crochet", chain(move(0, -(1 - k) * 29), turn(TIP, deg)))]


class GrueNoyee(Forgee):
    ID = "grue_noyee"
    W, H = 132, 116
    BOX = (29, 56, 69, 116)         # x 29..69, y 56..116 : pivot [49, 116]
    MARKS = lis(DESSIN)
    CORPS = ("cabine", "logement du coeur", "coeur", "point blanc", "flèche", "chaîne", "crochet", "contre-flèche", "lest")

    def rangees(self):
        def marche(k):
            return dict(moves=chaine((-8, -4, 4, 8, 4, -4)[k]) + [("roue", turn((49, 112), 0)), ("roue : moyeu", move((0, 1, 1, 0, -1, -1)[k], (1, 0, -1, -1, 0, 1)[k]))],
                        dy=(0, -1, 0, 0, -1, 0)[k])

        def armer(t):
            return dict(moves=fleche(-10 * t) + chaine(-40 * t))

        def frapper(t):
            deg = {0.0: 30, 0.25: 50, 0.5: 45, 0.75: 20, 1.0: 0}[t]
            return dict(moves=fleche(6 if t <= 0.5 else 0) + chaine(-deg * 0.5 + (0 if t < 0.25 else deg)), add=etincelles(LUEUR[1], (84, 74), 4, 5) if t in (0.25, 0.5) else [])

        def armer_chaine(t):
            return dict(moves=chaine(50 * t), cols={"crochet": LUEUR[0]} if t >= 0.75 else {})

        def chaine_tendue(t):
            deg = {0.0: 20, 0.25: -30, 0.5: -70, 0.75: -40, 1.0: 0}[t]
            trail = [Tm(1, CENDRE[1], [(94 + 30 * math.sin(math.radians(-deg - 20)), 66), (94 + 30 * math.sin(math.radians(-deg)), 68)], "traînée")] if 0 < t < 1 else []
            return dict(moves=chaine(deg), add=trail)

        def armer_treuil(t):
            return dict(moves=chaine(0, 1 + 0.3 * t), cols={"lest : lueur": LUEUR[0]} if t >= 0.5 else {})

        def treuil(t):
            k = {0.0: 1.2, 0.25: 0.9, 0.5: 0.6, 0.75: 0.7, 1.0: 1.0}[t]
            pull = [Tm(1, CENDRE[0], [(104, 60 + 6 * i), (98, 60 + 6 * i)], "traction") for i in range(3)] if t < 0.75 else []
            return dict(moves=chaine(0, k), add=pull, tilt=-2 if t < 0.75 else 0, center=(49, GROUND))

        def armer_lest(t):
            return dict(moves=fleche(-8 * t), cols={"lest : lueur": LUEUR[1], "lest": BRAISE[2]} if t >= 0.5 else {})

        def lest(t):
            pot = [Pm(FER[2], [(88, 74 + 20 * t), (100, 74 + 20 * t), (98, 84 + 20 * t), (90, 84 + 20 * t)], "seau"), Em(LUEUR[0], 89, 72 + 20 * t, 99, 76 + 20 * t, "seau : fonte")] if t < 1 else []
            return dict(moves=fleche(6 * (1 - t)), add=pot)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("chaine", armer_chaine, chaine_tendue, "fire"),
                                   ("treuil", armer_treuil, treuil, "fire"), ("lest", armer_lest, lest, "fire")],
                          repos=lambda k: dict(moves=chaine((0, 3, 5, 3, 0, -3)[k])),
                          cri=lambda k: dict(moves=fleche(-12) + chaine(20) if 1 <= k <= 4 else []))


emit(GrueNoyee, __name__)
