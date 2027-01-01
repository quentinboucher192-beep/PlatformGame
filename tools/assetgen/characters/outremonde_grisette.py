"""Outremonde, les Galeries de poussière (seconde vague) : la Grisette (30x24, box 14x12), une boule de poussière tassée : des
mottes de poussière beige et brune serrées en pelote, des touffes qui hérissent son pourtour, des brins de soie pris dedans, deux
yeux de lueur froide au fond d'un creux d'ombre, le cœur de lueur qui perce la bourre. Elle roule vers Nova (attaque CLASSIC
« charge ») : l'annonce la tasse et la fait reculer d'un quart de tour, la poussière se soulève ; le coup la fait rouler vite, une
traînée derrière elle. Frappée, elle éclate (« fuse ») : sa mort enfle puis part en nuage. Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
E #7a6c5c 8,10 21,21 [boule]
E #9c8c78 8,9 20,19 [boule : flanc]
E #c4b49a 9,9 16,15 [boule : lumière]
P #7a6c5c 9,17 12,20 17,21 20,19 21,15 19,18 15,19 11,18 [boule : ombre]
T1 #4e4540 11,20 17,21 [boule : dessous]
E #9c8c78 6,13 9,16 [touffe : arrière]
E #7a6c5c 6,15 8,17 [touffe : arrière, ombre]
E #c4b49a 10,7 13,10 [touffe : dessus]
E #e6dccb 11,7 12,8 [touffe : dessus, reflet]
E #9c8c78 15,7 18,9 [touffe : dessus]
E #c4b49a 19,10 22,13 [touffe : avant]
E #7a6c5c 20,16 22,18 [touffe : avant, ombre]
E #c4b49a 7,10 9,12 [touffe : arrière]
T1 #ddd6ca 10,12 13,11 16,12 [soie]
T1 #b8b0a4 12,17 15,16 18,17 [soie]
T1 #f6f2ea 11,12 12,11 [soie : reflet]
T1 #e6dccb 10,10 11,10 [boule : reflet]
T1 #4e4540 13,14 14,15 [motte : creux]
T1 #625c6a 18,19 19,19 [motte : cendre]
T1 #625c6a 9,16 9,16 [motte : cendre]
E #5c4434 10,13 13,16 [logement du coeur]
E #c8d0ff 11,14 12,15 [coeur]
E #eef0ff 11,14 11,14 [point blanc]
E #1a1820 15,11 20,14 [yeux : creux]
E #c8d0ff 16,12 17,13 [yeux : oeil]
E #c8d0ff 19,12 19,13 [yeux : oeil]
E #eef0ff 16,12 16,12 [yeux : lueur]
"""

C = (14.5, 15.0)                                   # le centre de la pelote : elle roule autour
BOURRE = ("touffe", "soie", "motte")           # la lumière reste en haut à gauche : seules ses touffes et ses brins tournent


def roule(deg):
    """La pelote qui roule : ses touffes, ses brins et ses mottes tournent autour du centre, ses yeux restent devant (elle regarde où elle va)."""
    return [(BOURRE, chain(turn(C, deg), lambda q: (q[0], min(q[1], 19.0))))]   # ce qui passe dessous s'écrase sur le sol


class Grisette(Galerienne):
    ID = "grisette"
    W, H = 30, 24
    BOX = (8, 10, 22, 22)                          # x 8..22, y 10..22 : pivot [15, 22]
    MARKS = lis(DESSIN)
    CORPS = ("touffe", "soie", "yeux")
    SOL = 22

    def rangees(self):
        def marche(k):
            return dict(moves=roule(60 * k) + [("yeux", move((0, 0, 1, 1, 0, 0)[k], 0))], dy=(0, -1, 0, 0, -1, 0)[k])

        def armer(t):
            tasse = [("*", scale((15, 21), 1 + 0.08 * t, 1 - 0.12 * t))]
            specks = poussiere(DUST[1], [(5, 19 - round(3 * t)), (23, 18 - round(4 * t))]) if t >= 0.5 else []
            return dict(dx=-round(2 * t), moves=roule(-30 * t) + tasse, add=specks)

        def frapper(t):
            trail = []
            if t <= 0.5:
                trail = poussiere(DUST[2], [(3, 20), (1, 17)]) + poussiere(DUST[3], [(5, 21)]) + [nuage(DUST[1], (4, 18), 3)[1]]
            step = {0.0: 90, 0.25: 180, 0.5: 270, 0.75: 330, 1.0: 360}[t]
            return dict(dx={0.0: 2, 0.25: 3, 0.5: 3, 0.75: 1, 1.0: 0}[t], moves=roule(step) + [("yeux", move(1, 0))] if t < 0.75 else roule(step), add=trail)

        return self.petite(marche, armer, frapper)

    def _mort(self, mid, sol, mort):
        """Frappée, elle enfle et éclate en nuage ; il ne reste d'elle qu'une traînée de poussière."""
        F = self.f
        noir = self._eteint()
        gonfle = lambda k: [("*", scale(C, 1 + k, 1 + k))]  # noqa: E731
        nuee = (nuage(DUST[1], (9, 14), 5) + nuage(DUST[0], (19, 13), 4) + nuage(DUST[2], (14, 18), 5))
        reste = poussiere(DUST[2], [(6, sol - 1), (11, sol - 2), (17, sol - 1), (22, sol - 2)]) + poussiere(DUST[3], [(9, sol - 1), (20, sol - 1)])
        return [F(dx=-2, coeur="h"), F(coeur=2, moves=gonfle(0.1)), F(coeur="h", cols=noir, moves=gonfle(0.18), keep={"*": 0.7}),
                self.vide(nuee + poussiere(DUST[0], [(3, 9), (25, 8), (14, 5)])),
                self.vide([nuage(DUST[2], (10, 17), 4)[0], nuage(DUST[2], (19, 17), 4)[2]] + poussiere(DUST[1], [(4, 14), (24, 12), (14, 9)])),
                self.vide(reste + poussiere(DUST[1], [(8, 17), (20, 16)])), self.vide(reste)]


emit(Grisette, __name__)
