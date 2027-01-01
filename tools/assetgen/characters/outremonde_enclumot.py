"""Outremonde, La Forge noyée : l'Enclumot (80x52, box 30x24), une petite enclume de fer noir sur quatre pattes trapues. La
table polie, la bigorne pointée en avant comme un museau, la taille fendue où luit le cœur de braise, deux yeux blancs sous
la table ; des paillettes de calamine tombent quand il frappe. Il frappe du museau et fait trembler le sol. Kit
om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
T4 #23282e 24,42 22,51 [patte : arrière 1]
T4 #23282e 30,42 30,51 [patte : arrière 2]
T4 #23282e 42,42 42,51 [patte : avant 1]
T4 #23282e 48,42 50,51 [patte : avant 2]
P #3b4249 24,36 48,36 46,44 26,44 [taille]
E #5a1a0c 32,37 40,43 [logement du coeur]
E #ff9a3a 33,38 39,42 [coeur]
E #fff2d0 35,39 35,39 [point blanc]
P #5b656e 14,30 20,28 52,28 62,31 52,34 52,37 20,37 18,33 [table]
T1 #87939d 20,29 52,29 [table : poli]
T1 #23282e 20,36 52,36 [table : ombre]
P #5b656e 52,31 64,31 58,34 [bigorne]
E #fff2d0 44,34 45,35 [oeil : 1]
E #fff2d0 48,34 49,35 [oeil : 2]
E #23282e 22,31 24,33 [table : trou]
"""

CORPS_ = ("taille", "table", "bigorne", "oeil", "logement du coeur", "coeur", "point blanc")
SOL = 51


class Enclumot(Forgee):
    ID = "enclumot"
    W, H = 80, 52
    BOX = (21, 28, 51, 52)          # pivot [36, 52]
    MARKS = lis(DESSIN)
    CORPS = CORPS_

    def rangees(self):
        def marche(k):
            a = ("patte : arrière 1", "patte : avant 1") if k < 3 else ("patte : arrière 2", "patte : avant 2")
            return dict(moves=[(a, move(1 if k % 3 == 1 else 0, -2 if k % 3 == 1 else 0)), (CORPS_, move(0, -1 if k % 3 == 1 else 0))],
                        tilt=(0, 1, 0, 0, -1, 0)[k])

        def armer(t):
            return dict(tilt=-12 * t, dx=-t)

        def frapper(t):
            return dict(tilt={0.0: 10, 0.25: 12, 0.5: 6, 0.75: 2, 1.0: 0}[t], dx=2 if t < 0.5 else 0,
                        add=etincelles(LUEUR[1], (64, 36), 3, 5) if t in (0.0, 0.25) else [])

        def armer_onde(t):
            return dict(dy=-6 * t, moves=[(("patte",), move(0, 3 * t))])

        def onde(t):
            r = 4 + 14 * t
            d = [poussiere(36 - r, SOL, 3), poussiere(36 + r, SOL, 3), Em(CENDRE[0], 36 - r - 6, SOL - 1, 36 - r - 3, SOL, "onde"),
                 Em(CENDRE[0], 36 + r + 3, SOL - 1, 36 + r + 6, SOL, "onde")] if t < 1 else []
            return dict(dy={0.0: 1, 0.25: 0, 0.5: 0, 0.75: 0, 1.0: 0}[t], add=d + (miettes(FER[1], [(18, 44), (56, 42)]) if t < 0.5 else []))

        return self.rangs(marche, [("", armer, frapper, "hit"), ("onde", armer_onde, onde, "fire")],
                          cri=lambda k: dict(tilt=-8 if 1 <= k <= 4 else 0))


emit(Enclumot, __name__)
