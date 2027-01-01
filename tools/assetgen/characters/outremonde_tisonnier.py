"""Outremonde, La Forge noyée (seigneur 2) : Le Tisonnier (96x104, box 28x56), un tisonnier chauffé à blanc qui tient debout
tout seul : trois pieds de fer écartés, la longue tige noire qui rougit en montant, le crochet blanc de chaleur penché vers
l'avant comme une tête, deux bras minces en pinces ; le cœur de braise serré dans un nœud de fer au milieu de la tige.
Il passe d'une braise à l'autre sans traverser la salle. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
T2 #23282e 36,80 28,104 [pied : gauche]
T2 #23282e 36,80 44,104 [pied : droit]
T2 #3b4249 36,80 36,104 [pied : milieu]
T3 #3b4249 36,82 36,52 [tige]
T1 #5b656e 35,80 35,72 [tige : reflet]
T2 #3b4249 36,74 28,68 23,72 [bras : gauche]
E #5b656e 22,73 22,73 [bras : gauche, pince]
E #23282e 31,59 41,69 [noeud]
E #5a1a0c 32,60 40,68 [logement du coeur]
E #ff9a3a 33,61 39,67 [coeur]
E #fff2d0 35,62 35,62 [point blanc]
T3 #c2481c 36,52 36,44 [tige : rouge]
T3 #ff7a3a 36,45 38,37 [tête : col]
T3 #ff9a3a 38,37 43,34 47,36 49,41 49,46 [tête : crochet]
T2 #fff2d0 49,44 47,48 [tête : pointe]
E #fff2d0 44,35 44,35 [tête : éclat]
T2 #3b4249 36,74 44,68 50,72 [bras : droit]
E #5b656e 51,73 51,73 [bras : droit, pince]
E #ff7a3a 24,50 24,50 [braise : 1]
E #ff7a3a 52,58 52,58 [braise : 2]
"""

GROUND = 104
HEAD = ("tête", "tige : rouge")


class Tisonnier(Forgee):
    ID = "tisonnier"
    W, H = 96, 104
    BOX = (22, 48, 50, 104)         # x 22..50, y 48..104 : pivot [36, 104]
    MARKS = lis(DESSIN)
    CORPS = ("tige", "bras", "noeud", "logement du coeur", "coeur", "point blanc", "tête", "braise")

    def rangees(self):
        def marche(k):
            a = ("pied : gauche", "pied : droit")[k // 3]
            return dict(tilt=(-3, -1, 2, 3, 1, -2)[k], moves=[(a, move(0, -2 if k % 3 == 1 else 0))] + [("braise", move(0, -(k % 3)))])

        def armer(t):
            return dict(tilt=-10 * t, moves=[("bras", turn((36, 74), -20 * t))])

        def frapper(t):
            tl = {0.0: 14, 0.25: 20, 0.5: 18, 0.75: 8, 1.0: 0}[t]
            return dict(tilt=tl, add=etincelles(LUEUR[1], (62, 60), 4, 5) if t in (0.25, 0.5) else [])

        def armer_pas(t):
            return dict(keep={("tige", "pied", "bras", "noeud"): 1 - 0.3 * t}, moves=[(HEAD, move(0, -t))])

        def pas(t):
            k = {0.0: 0.2, 0.25: 0.1, 0.5: 0.4, 0.75: 0.8, 1.0: 1.0}[t]
            ember = etincelles(BRAISE[0], (36, 74), 10 + 6 * (1 - k), 8, t)
            return dict(keep={("tige", "pied", "bras", "noeud", "tête"): k}, add=ember if t < 1 else [])

        def armer_traque(t):
            return dict(tilt=-6 * t, cols={"tête : crochet": LUEUR[1], "tête : col": LUEUR[0]} if t >= 0.5 else {})

        def traque(t):
            bump = [Em(CHAIR[3], 54 + 6 * t - 4, GROUND - 3, 54 + 6 * t + 4, GROUND, "motte"), Px(BRAISE[0], (54 + 6 * t, GROUND - 4))] if t < 1 else []
            return dict(tilt={0.0: 24, 0.25: 26, 0.5: 26, 0.75: 14, 1.0: 0}[t], add=bump)

        def armer_spirale(t):
            return dict(moves=[("bras : gauche", turn((36, 74), 60 * t)), ("bras : droit", turn((36, 74), -60 * t))])

        def spirale(t):
            sp = etincelles(LUEUR[0], (42, 42), 8 + 8 * t, 6, t * 2) + etincelles(LUEUR[1], (42, 42), 4 + 6 * t, 4, t) if t < 1 else []
            return dict(tilt=(0, -4, 4, -2, 0)[int(t * 4)], moves=[("bras : gauche", turn((36, 74), 60)), ("bras : droit", turn((36, 74), -60))] if t < 1 else [], add=sp)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("pas", armer_pas, pas, "fire"),
                                   ("traque", armer_traque, traque, "fire"), ("spirale", armer_spirale, spirale, "fire")],
                          repos=lambda k: dict(moves=[("braise : 1", move(0, -(k % 3))), ("braise : 2", move(0, -((k + 1) % 3)))]),
                          cri=lambda k: dict(cols={"tête : crochet": LUEUR[1]} if 1 <= k <= 4 else {}, moves=[("bras", turn((36, 74), -30))] if 1 <= k <= 4 else []))


emit(Tisonnier, __name__)
