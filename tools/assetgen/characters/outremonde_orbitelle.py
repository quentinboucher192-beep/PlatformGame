"""Outremonde, l'Archipel des lunes (seconde vague) : l'Orbitelle (48x40, box 20x20), un petit satellite vivant.
Un noyau de régolithe rond, piqué de deux cratères, ceint d'un anneau d'opale ; deux petites antennes de nuit comme des
mâts de satellite ; trois éclats de lune qui lui tournent autour au bout de fils de lumière. Le cœur de comète luit au
milieu du noyau. Elle fait tourner ses éclats, puis les lâche en éventail. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
T1 #367a88 24,20 12,12 [fil : 1]
T1 #367a88 24,20 38,14 [fil : 2]
T1 #367a88 24,20 22,34 [fil : 3]
E #e4fbf6 10,10 14,14 [éclat : 1]
E #b8eee6 36,12 40,16 [éclat : 2]
E #e4fbf6 20,32 24,36 [éclat : 3]
T1 #30495a 20,14 16,8 [antenne : gauche]
T1 #30495a 28,14 32,8 [antenne : droite]
E #f0a04a 15,7 17,9 [antenne : feu gauche]
E #f0a04a 31,7 33,9 [antenne : feu droit]
E #6a6456 15,14 33,30 [noyau : ombre]
E #bdb6a0 15,13 33,28 [noyau]
E #ddd8c4 17,14 27,22 [noyau : clair]
E #958e7a 27,22 30,25 [noyau : cratère]
E #958e7a 17,23 19,25 [noyau : cratère bas]
T1 #86d8d2 14,22 34,20 [anneau]
E #1f3140 21,17 27,23 [logement du coeur]
E #7fe8ff 22,18 26,22 [coeur]
E #e8fdff 23,19 23,19 [point blanc]
"""

MID = (24, 21)
ECLATS = ("éclat", "fil")


class Orbitelle(Lunaire):
    ID = "orbitelle"
    W, H = 48, 40
    BOX = (14, 10, 34, 30)          # pivot [24, 30]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = ("noyau", "anneau", "antenne", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -1, 0, 1, 1)[k], tilt=(0, 3, 5, 3, 0, -3)[k], moves=[(ECLATS, turn(MID, 20 * k))])

        def armer(t):
            return dict(moves=[(ECLATS, chain(turn(MID, 90 * t), toward(MID, 0.3 * t)))], cols={"anneau": OPALE[0]} if t >= 0.5 else {})

        def frapper(t):
            return dict(moves=[(ECLATS, chain(turn(MID, 120 + 120 * t), toward(MID, -0.25 * (1 - t))))],
                        add=[anneau(MID, 12 + 4 * t, OPALE[1])] if t < 0.75 else [])

        def armer_tir(t):
            return dict(dx=-t, moves=[(ECLATS, chain(turn(MID, -30 * t), toward(MID, 0.4 * t)))])

        def tir(t):
            add = [Em(OPALE[0], 38 + 6 * t, 18, 41 + 6 * t, 21, "éclat lancé"), Em(OPALE[1], 37 + 5 * t, 24, 40 + 5 * t, 27, "éclat lancé")] if t < 0.75 else []
            return dict(dx=1 if t < 0.5 else 0, hide=("éclat",) if t < 0.75 else (), add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=[(ECLATS, turn(MID, 10 * k))]),
                          cri=lambda k: dict(moves=[(ECLATS, toward(MID, -0.2))] if 1 <= k <= 4 else []))


emit(Orbitelle, __name__)
