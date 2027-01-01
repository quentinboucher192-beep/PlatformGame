"""Outremonde, l'Archipel des lunes (seconde vague) : Sélénelle (56x50, box 16x24), une fée taillée dans la pierre de lune.
Une tête ronde d'os clair coiffée d'une couronne d'éclats d'opale, un œil noir, un buste de cristal en losange, une jupe
qui finit en pointe de pierre ; deux paires d'ailes d'opale veinées derrière elle, un bras tendu devant. Le cœur de comète
luit dans le buste. Elle lève la main où la lumière s'amasse et lâche un trait court ; elle fait monter trois éclats au-dessus
de sa tête et les lance droit devant. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #57aeb4 27,22 17,11 14,15 16,21 26,25 [aile : haute]
P #86d8d2 27,22 19,13 17,16 19,20 26,24 [aile : haute, clair]
T1 #e4fbf6 26,22 18,14 [aile : haute, nervure]
P #57aeb4 27,25 17,27 18,32 27,27 [aile : basse]
P #86d8d2 27,25 19,28 20,30 26,26 [aile : basse, clair]
T1 #e4fbf6 26,25 19,29 [aile : basse, nervure]
P #958e7a 25,28 33,28 29,40 [jupe]
P #bdb6a0 26,28 30,28 29,36 [jupe : clair]
P #bdb6a0 29,20 34,24 30,31 24,24 [buste]
P #ddd8c4 29,20 32,22 29,24 26,23 [buste : clair]
T1 #bdb6a0 32,23 35,23 37,22 [bras]
E #ddd8c4 37,21 38,22 [bras : main]
E #958e7a 24,13 34,21 [tête : ombre]
E #ddd8c4 24,12 34,20 [tête]
E #f6f3e6 26,13 30,16 [tête : reflet]
P #86d8d2 25,14 24,8 27,12 29,6 31,12 34,9 33,14 [couronne]
P #e4fbf6 27,12 29,7 30,12 [couronne : reflet]
E #0c1218 31,15 32,17 [oeil]
E #1f3140 27,22 31,26 [logement du coeur]
E #7fe8ff 28,23 30,25 [coeur]
E #e8fdff 28,23 28,23 [point blanc]
"""

MID = (29, 24)
EPAULE = (32, 23)
MAIN = (38, 21)
AILES = ("aile",)


def eclat_lune(x, y, r=2, col=OPALE[0], label="éclat"):
    """A little diamond of moonstone."""
    return Pm(col, [(x, y - r), (x + r, y), (x, y + r), (x - r, y)], label)


class Selenelle(Lunaire):
    ID = "selenelle"
    W, H = 56, 50
    BOX = (21, 16, 37, 40)          # pivot [29, 40]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = ("tête", "couronne", "oeil", "buste", "bras", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def battre(a):
            return [(("aile : haute",), turn((27, 22), a)), (("aile : basse",), turn((27, 25), -a * 0.7))]

        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], tilt=(2, 2, 3, 3, 2, 2)[k], center=MID,
                        moves=battre((0, 18, 30, 18, 0, -12)[k]))

        def armer(t):   # the hand comes up, the light gathers in it
            r = 1 + 2 * t
            return dict(dx=-t, moves=[(("bras",), turn(EPAULE, -25 * t))] + battre(20 * t),
                        add=[Em(OPALE[1], MAIN[0] - r, MAIN[1] - 2 * t - r, MAIN[0] + r, MAIN[1] - 2 * t + r, "lumière"),
                             Em(OPALE[0], MAIN[0] - r / 2, MAIN[1] - 2 * t - r / 2, MAIN[0] + r / 2, MAIN[1] - 2 * t + r / 2, "lumière : vive")])

        def frapper(t):  # the short bright line
            y = MAIN[1] - 2
            add = [jet((MAIN[0] + 1, y), (MAIN[0] + 14 - 4 * t, y), OPALE[1], 3, "trait"), jet((MAIN[0] + 1, y), (MAIN[0] + 14 - 4 * t, y), OPALE[0], 1, "trait : vif"),
                   Em(OPALE[0], MAIN[0] - 1, y - 2, MAIN[0] + 2, y + 2, "lumière")] if t < 0.75 else []
            return dict(dx=-1 if t < 0.5 else 0, moves=[(("bras",), turn(EPAULE, -25 * (1 - t)))] + battre(-10 * (1 - t)), add=add)

        def armer_tir(t):  # three shards rise over her head
            hy = 8 - 4 * t
            add = [eclat_lune(22 + 2 * t, hy + 3, 2, OPALE[1]), eclat_lune(29, hy, 2, OPALE[0]), eclat_lune(36 - 2 * t, hy + 3, 2, OPALE[1])] if t >= 0.5 else \
                  [eclat_lune(29, hy + 2, 1 + t, OPALE[1])]
            return dict(dy=t, moves=[(("bras",), turn(EPAULE, -70 * t))] + battre(25 * t), add=add)

        def tir(t):        # flung where you go
            d = 6 + 10 * t
            add = [eclat_lune(36 + d, 8 + 0.5 * d, 2, OPALE[1]), eclat_lune(38 + d, 14 + 0.4 * d, 2, OPALE[0]), eclat_lune(36 + d, 20 + 0.3 * d, 2, OPALE[1])] \
                if t < 0.75 else []
            return dict(moves=[(("bras",), turn(EPAULE, -70 * (1 - t) + 10 * (1 - t)))] + battre(-10 * (1 - t)), add=add)

        return self.rangs(marche, [("", armer, frapper, "fire"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=battre((0, 10, 20, 10, 0, -6)[k])),
                          cri=lambda k: dict(moves=battre(30) if 1 <= k <= 4 else []))


emit(Selenelle, __name__)
