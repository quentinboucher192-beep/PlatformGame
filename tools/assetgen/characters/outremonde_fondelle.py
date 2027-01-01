"""Outremonde, La Forge noyée : la Fondelle (80x40, box 30x14), une limace de fonte encore molle. Une croûte de fer noir sur
un dessous qui coule en braise, des fentes de lueur dans la croûte, deux cornes de fer aux bouts rougis, la bouche basse
qui luit ; derrière elle, la flaque de fonte qu'elle laisse. Le cœur de braise bat sous la croûte. Elle mord brûlant et
crache ses gouttes. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
E #5a1a0c 8,37 28,40 [flaque]
E #c2481c 11,38 25,39 [flaque : lueur]
P #c2481c 16,40 22,32 32,28 44,27 52,30 56,35 56,40 [dessous]
T1 #ff7a3a 18,39 55,39 [dessous : lueur]
P #3b4249 18,37 24,30 34,26 46,25 53,29 54,34 44,33 30,35 [croûte]
T1 #5b656e 26,29 34,27 44,26 [croûte : reflet]
E #5a1a0c 34,29 42,35 [logement du coeur]
E #ff9a3a 35,30 41,34 [coeur]
E #fff2d0 37,31 37,31 [point blanc]
T1 #ff7a3a 26,32 30,30 [fente : 1]
T1 #ff7a3a 45,28 49,31 [fente : 2]
T1 #3b4249 50,28 54,20 [corne : 1]
E #ff9a3a 53,18 56,21 [corne : 1 bout]
T1 #3b4249 52,29 59,22 [corne : 2]
E #ff9a3a 58,20 61,23 [corne : 2 bout]
T1 #ff9a3a 53,36 57,36 [bouche]
"""

ARRIERE = (16, 40)
AVANT = ("croûte", "dessous", "corne", "bouche", "logement du coeur", "coeur", "point blanc", "fente")
TETE = ("corne", "bouche")


class Fondelle(Forgee):
    ID = "fondelle"
    W, H = 80, 40
    BOX = (21, 26, 51, 40)          # pivot [36, 40]
    MARKS = lis(DESSIN)
    CORPS = ("corne",)

    def rangees(self):
        def marche(k):
            s = (0, 2, 4, 2, 0, -2)[k]
            return dict(moves=[(AVANT, scale(ARRIERE, 1 + 0.02 * s, 1 - 0.015 * s)), (TETE, move(s * 0.4, 0)),
                               ("flaque", move(-s * 0.3, 0))], dx=(0, 0, 1, 1, 2, 2)[k] - 1)

        def armer(t):
            return dict(moves=[(AVANT, turn((28, 40), -10 * t)), ("corne", turn((52, 29), -14 * t))])

        def frapper(t):
            d = {0.0: 5, 0.25: 4, 0.5: 3, 0.75: 1, 1.0: 0}[t]
            return dict(dx=d, moves=[(AVANT, scale(ARRIERE, 1 + 0.02 * d, 1))], cols={"bouche": LUEUR[1]} if t < 0.5 else {})

        def armer_crachat(t):
            return dict(moves=[(AVANT, turn((28, 40), -16 * t))], cols={"bouche": LUEUR[1]} if t >= 0.5 else {})

        def crachat(t):
            g = gouttes([(58 + 6 * t, 30 - 10 * t), (61 + 6 * t, 32 - 8 * t)], BRAISE[0]) if t < 0.75 else []
            return dict(moves=[(AVANT, turn((28, 40), -16 * (1 - t)))], add=g)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("crachat", armer_crachat, crachat, "fire")],
                          repos=lambda k: dict(moves=[("corne", turn((52, 29), (0, -3, -5, -3, 0, 2)[k]))]),
                          cri=lambda k: dict(moves=[(AVANT, turn((28, 40), -12))] if 1 <= k <= 4 else []))


emit(Fondelle, __name__)
