"""Outremonde, les Galeries de poussière (seconde vague) : la Spectrelle (44x34, box 16x20), une silhouette de poussière qui
flotte : un capuchon de poussière pâle comme un vieux linge, sa pointe rejetée en arrière, le creux noir de son visage et ses deux
yeux de lueur froide, un linceul aux plis gris qui s'effiloche en lambeaux vers le bas (pas de jambes : elle flotte), un bras mince aux doigts de soie tendu devant, l'autre derrière ;
le cœur de lueur dans sa poitrine. Par moments tout passe au travers d'elle (« phase ») ; son souffle froid glace les jambes, ou
elle fond sur Nova (attaques CLASSIC « projectile » et « lunge ») : l'annonce la recule, capuchon levé, bras ouverts, la lueur au
fond du visage ; le coup la jette en avant, bras tendus, un souffle de givre devant elle. Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
T1 #7a6c5c 12,17 9,19 7,18 [bras : loin]
P #9c8c78 11,19 21,19 22,23 21,28 19,25 17,30 15,26 13,29 12,25 10,22 [lambeaux]
T1 #7a6c5c 13,25 13,29 [lambeaux : ombre]
T1 #7a6c5c 17,26 17,30 [lambeaux : ombre]
T1 #c4b49a 19,20 20,24 [lambeaux : reflet]
P #ddd6ca 10,14 13,11 19,11 22,14 23,20 21,23 18,22 15,24 12,22 10,19 [linceul]
P #b8b0a4 10,14 11,13 12,17 13,22 12,22 10,19 [linceul : ombre]
T1 #b8b0a4 14,15 14,22 [linceul : pli]
T1 #b8b0a4 19,16 20,21 [linceul : pli]
T1 #9c8c78 11,20 12,22 [linceul : ombre]
T1 #f6f2ea 17,14 18,19 [linceul : reflet]
P #ddd6ca 13,7 9,4 6,5 9,7 11,10 [capuchon : pointe]
T1 #b8b0a4 8,5 11,8 [capuchon : pointe, ombre]
E #ddd6ca 11,5 22,15 [capuchon]
P #b8b0a4 11,9 12,13 14,15 11,14 [capuchon : ombre]
T1 #f6f2ea 13,7 16,5 19,6 [capuchon : reflet]
T1 #f6f2ea 21,9 22,11 [capuchon : reflet]
E #1a1820 16,8 21,14 [visage]
E #c8d0ff 17,10 18,11 [visage : oeil]
E #8e96d8 20,10 20,11 [visage : oeil]
E #eef0ff 17,10 17,10 [visage : lueur]
E #34345a 13,16 16,19 [logement du coeur]
E #c8d0ff 14,17 15,18 [coeur]
E #eef0ff 14,17 14,17 [point blanc]
T1 #b8b0a4 20,17 23,18 25,17 [main]
T1 #ddd6ca 21,17 22,17 [main : reflet]
T1 #f6f2ea 25,17 27,16 [main : doigt]
T1 #ddd6ca 25,17 27,19 [main : doigt]
"""

COU = (16, 15)
HAUT = ("capuchon", "visage")
CORPS = ("capuchon", "visage", "linceul", "logement du coeur", "coeur", "point blanc", "main")


def flotte(k):
    """Ses lambeaux qui ondulent (les pointes, pas le haut)."""
    return [("lambeaux", where(lambda x, y: y > 23, move(k, 0)))]


def givre(t):
    """Son souffle froid : des filets de givre devant le visage, qui s'allongent puis se défont."""
    if t > 0.5:
        return []
    n = 1 + round(4 * t)
    return [Tm(1, GLOW[1], [(23, 11), (26 + n, 10), (29 + n, 11)], "givre", bare=True), Tm(1, SILK[0], [(23, 13), (27 + n, 14)], "givre", bare=True),
            Em(GLOW[0], 28 + n, 11, 29 + n, 12, "givre")]


class Spectrelle(Galerienne):
    ID = "spectrelle"
    W, H = 44, 34
    SHIFT = (4, 0)                                 # de la place derrière pour le recul
    BOX = (12, 10, 28, 30)                         # x 12..28, y 10..30 (le dessin poussé de 4) : pivot [20, 30] ; elle flotte
    SOL = 30
    VOL = True
    MARKS = lis(DESSIN)
    CORPS = CORPS

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -2, -1, 0)[k], moves=flotte((0, 1, 1, 0, -1, -1)[k]) + [("main", turn((20, 17), (0, -5, -8, -5, 0, 3)[k]))])

        def armer(t):
            ouvre = [("main", turn((20, 17), -40 * t)), ("bras : loin", turn((12, 17), 30 * t))]
            return dict(tilt=-6 * t, dx=-round(2 * t), dy=-round(t), moves=ouvre + [(HAUT, turn(COU, -8 * t))] + flotte(-round(2 * t)),
                        cols={"visage : oeil": GLOW[0]} if t >= 0.75 else {})

        def frapper(t):
            dx = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 1, 1.0: 0}[t]
            tilt = {0.0: 8, 0.25: 8, 0.5: 5, 0.75: 2, 1.0: 0}[t]
            tend = [("main", turn((20, 17), 10 if t <= 0.5 else 0))]
            return dict(tilt=tilt, dx=dx, moves=tend + flotte(-2 if t <= 0.5 else -1), add=givre(t))

        return self.petite(marche, armer, frapper, repos=lambda k: dict(moves=flotte((0, 1, 1, 0, -1, -1)[k])))


emit(Spectrelle, __name__)
