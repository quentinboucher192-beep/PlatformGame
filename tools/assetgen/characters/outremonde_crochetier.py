"""Outremonde, La Forge noyée : le Crochetier (56x72, box 20x30), un crochet de levage pendu à un bout de chaîne, qui vole
sans poulie. Trois maillons noirs au-dessus, la chape de fer où luit le cœur de braise, un œil blanc dans la chape, le
grand crochet rougi à la pointe. Il tire Nova vers lui, puis plonge crochet en avant. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
E #23282e 26,6 31,14 [chaîne : 1]
E #0e0b0d 27,8 30,12 [chaîne : 1 creux]
E #3b4249 26,13 31,21 [chaîne : 2]
E #0e0b0d 27,15 30,19 [chaîne : 2 creux]
E #23282e 26,20 31,28 [chaîne : 3]
E #0e0b0d 27,22 30,26 [chaîne : 3 creux]
P #3b4249 22,28 35,28 36,40 21,40 [chape]
T1 #5b656e 23,29 23,39 [chape : reflet]
E #5a1a0c 24,31 32,38 [logement du coeur]
E #ff9a3a 25,32 31,37 [coeur]
E #fff2d0 27,33 27,33 [point blanc]
E #fff2d0 33,31 34,32 [oeil]
T4 #3b4249 28,40 28,50 24,56 26,62 32,64 38,60 40,54 [crochet]
T1 #5b656e 27,42 27,50 [crochet : reflet]
T2 #c2481c 38,60 40,54 [crochet : pointe]
E #ff7a3a 39,53 41,55 [crochet : bout]
"""

HAUT = (28, 6)
CROCHET = ("crochet",)


class Crochetier(Forgee):
    ID = "crochetier"
    W, H = 56, 72
    BOX = (18, 36, 38, 66)          # pivot [28, 66]
    MARKS = lis(DESSIN)
    VOL = True
    SOL = 66
    CORPS = ("chaîne",)

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], moves=[("*", turn(HAUT, (0, 3, 5, 3, 0, -3)[k]))])

        def armer(t):
            return dict(dx=-2 * t, moves=[("*", turn(HAUT, 12 * t)), (CROCHET, turn((28, 40), 10 * t))])

        def frapper(t):
            return dict(dx={0.0: 2, 0.25: 3, 0.5: 2, 0.75: 1, 1.0: 0}[t], moves=[("*", turn(HAUT, {0.0: -8, 0.25: -10, 0.5: -6, 0.75: -3, 1.0: 0}[t]))],
                        add=[Tm(1, LUEUR[0], [(18, 56), (10, 52)], "traînée")] if t < 0.5 else [])

        def armer_treuil(t):
            return dict(moves=[(CROCHET, turn((28, 40), -30 * t))], cols={"crochet : bout": LUEUR[1]} if t >= 0.5 else {})

        def treuil(t):
            c = [Tm(1, FER[1], [(40, 54), (52, 50)], "câble"), Px(LUEUR[1], (52, 50), "câble : bout")] if t < 1 else []
            return dict(moves=[(CROCHET, turn((28, 40), -30 + 20 * t))], add=c, dx=-1 if 0 < t < 1 else 0)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("treuil", armer_treuil, treuil, "fire")],
                          repos=lambda k: dict(moves=[("*", turn(HAUT, (0, 2, 3, 2, 0, -2)[k]))]),
                          cri=lambda k: dict(moves=[(CROCHET, turn((28, 40), -20))] if 1 <= k <= 4 else []))


emit(Crochetier, __name__)
