"""Outremonde, le Ciel des épaves (seigneur 4) : La Lanterne-Mère (104x88, box 40x56), le grand fanal de poupe du vaisseau
amiral, qui brûle encore d'un feu follet. Une cage de laiton à six montants, un chapeau à lanternon et son anneau, un socle
de laiton sur trois pieds courts ; derrière les verres, fêlés par endroits, la flamme verte qui est son cœur ; une chaîne
pendue à son anneau lui sert de bras. Elle frappe de son socle, son trait de lumière balaie la salle, ses follets la
suivent, son verre éclate en tous sens. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
T2 #7a5626 42,76 38,84 [pied : gauche]
T2 #7a5626 52,76 52,84 [pied : milieu]
T2 #7a5626 62,76 66,84 [pied : droit]
P #b88a3a 38,70 66,70 64,78 40,78 [socle]
T1 #e8c060 40,72 64,72 [socle : reflet]
P #9ff2e0 40,44 64,44 64,70 40,70 [verre]
P #e4fff8 42,46 46,46 46,68 42,68 [verre : reflet]
E #174a56 44,48 60,66 [logement du coeur]
E #5ff0d8 46,50 58,64 [coeur]
E #e4fff8 50,52 50,52 [point blanc]
T2 #b88a3a 40,44 40,70 [montant : gauche]
T2 #b88a3a 52,44 52,48 [montant : haut]
T2 #b88a3a 64,44 64,70 [montant : droit]
T1 #2a8a88 58,50 62,56 [fêlure]
P #b88a3a 36,44 42,34 62,34 68,44 [chapeau]
P #7a5626 60,34 62,34 68,44 62,44 [chapeau : ombre]
P #e8c060 46,34 48,28 56,28 58,34 [lanternon]
E #b88a3a 48,20 56,28 [anneau]
EFFACE (transparent) ellipse 50,22 54,26 [anneau : trou]
T1 #525a6a 66,40 76,48 [bras]
T1 #525a6a 76,48 84,52 [bras : bas]
E #7e8898 82,50 88,56 [bras : poids]
"""

BRAS = ("bras",)
ATTACHE = (66, 40)
SOL = 84


def bras(deg):
    return [(BRAS, turn(ATTACHE, deg))]


class LanterneMere(Epave):
    ID = "lanterne_mere"
    W, H = 104, 88
    BOX = (32, 28, 72, 84)          # x 32..72, y 28..84 : pivot [52, 84]
    MARKS = lis(DESSIN)
    CORPS = ("socle", "verre", "logement du coeur", "coeur", "point blanc", "montant", "fêlure", "chapeau", "lanternon", "anneau",
             "bras")

    def rangees(self):
        def marche(k):
            return dict(tilt=(-3, 0, 3, 3, 0, -3)[k], dy=(0, -1, 0, 0, -1, 0)[k], moves=bras((-6, 0, 6, 6, 0, -6)[k]),
                        add=[poussiere(44 if k < 3 else 62, SOL - 1)] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-5 * t, moves=bras(-50 * t))

        def frapper(t):
            d = {0.0: 5, 0.25: 7, 0.5: 6, 0.75: 3, 1.0: 1}[t]
            return dict(dx=d, tilt=6 if t <= 0.5 else 2, moves=bras(30 * (1 - t)))

        def armer_essaim(t):
            return dict(dy=-2 * t, add=lueurs([(40, 38), (66, 38)], GHOST[2]) if t >= 0.5 else [])

        def essaim(t):
            return dict(add=lueurs([(40 - int(8 * t), 38 - int(8 * t)), (66 + int(8 * t), 36 - int(8 * t)), (52, 18 - int(6 * t))], GHOST[1]) if t < 0.75 else [])

        def armer_trait(t):
            return dict(cols={"verre": GHOST[0]} if t >= 0.5 else {}, moves=bras(-20 * t))

        def trait(t):
            return dict(cols={"verre": GHOST[0]} if t < 0.75 else {}, add=[Tm(2, GHOST[1], [(66, 56), (100, 56 - int(10 * t))], "rayon", bare=True)] if t < 0.75 else [])

        def armer_eclats(t):
            return dict(moves=[("*", scale((52, SOL), 1 + 0.03 * t, 1 + 0.03 * t))])

        def eclats(t):
            e = [Em(GHOST[0], 52 + int(24 * t * dx), 56 + int(20 * t * dy), 53 + int(24 * t * dx), 57 + int(20 * t * dy), "éclat")
                 for dx, dy in ((1, 0), (-1, 0), (0.7, -0.7), (-0.7, -0.7), (0, -1))] if t < 0.75 else []
            return dict(add=e)

        def armer_couronne(t):
            return dict(dy=-3 * t, moves=bras(-40 * t))

        def couronne(t):
            return dict(moves=bras(-40 + 40 * t), add=[anneau((52, 56), 18 + 4 * t, GHOST[2])] + lueurs([(52 + 20, 56), (52 - 20, 56), (52, 36)], GHOST[1]) if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("essaim", armer_essaim, essaim, "fire"),
                                   ("trait", armer_trait, trait, "fire"), ("eclats", armer_eclats, eclats, "fire"),
                                   ("couronne", armer_couronne, couronne, "fire")],
                          repos=lambda k: dict(moves=bras((0, 3, 5, 3, 0, -3)[k])),
                          cri=lambda k: dict(cols={"verre": GHOST[0]} if 1 <= k <= 4 else {}))


emit(LanterneMere, __name__)
