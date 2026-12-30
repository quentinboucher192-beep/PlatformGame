"""Outremonde, les Jardins à l'envers: La Treillade (46x48, box 28x34), a living trellis rooted in a hanging bed: a lattice of
soil-brown laths, climbing leaves, two rose flowers for eyes, a tuft on top (it grew from above), an orchid heart in the middle of
the lattice. It does not move; it raises two walls of trellis on either side of Nova and drops petals between them (the engine's
« cage »). Drawn by the kit om_kit_jardins."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
P #44302c 6,42 34,42 32,38 8,38 [bac]
T2 #9a7458 9,38 31,8 [latte]
T2 #9a7458 31,38 9,8 [latte]
T2 #9a7458 9,23 20,8 [latte]
T2 #9a7458 31,23 20,8 [latte]
T2 #9a7458 9,23 20,38 [latte]
T2 #9a7458 31,23 20,38 [latte]
T2 #6c4c3c 8,8 8,38 [montant]
T2 #6c4c3c 32,8 32,38 [montant]
T1 #357060 20,8 20,3 23,1 [touffe]
P #5aa886 7,30 3,27 6,24 10,27 [feuille]
P #5aa886 33,16 37,13 37,18 34,19 [feuille]
P #5aa886 12,36 9,33 13,32 [feuille]
E #ff9cc4 11,12 17,18 [fleur : gauche]
E #ff9cc4 23,12 29,18 [fleur : droite]
E #140e1c 13,14 15,16 [oeil : gauche]
E #140e1c 25,14 27,16 [oeil : droit]
E #5e2678 17,21 23,27 [logement du coeur]
E #e07cff 18,22 22,26 [coeur]
E #fbe4ff 18,22 18,22 [point blanc]
"""

LATTICE = ("latte", "montant")
UP = ("latte", "montant", "touffe", "feuille", "fleur", "oeil", "logement du coeur", "coeur", "point blanc")
FOOT = (20, 42)


class Treillade(Bete):
    ID = "treillade"
    REGION = "jardins"
    W, H = 46, 48
    SHIFT = (3, 4)                         # room for its tuft, its leaves and its shoots
    BOX = (9, 12, 37, 46)                  # pivot [23, 46]
    MARKS = lis(DESSIN)
    COEUR = COEUR

    def rangees(self):
        F = self.f
        grow = lambda k: [(UP, scale(FOOT, 1.0 + 0.02 * k, 1.0 + 0.04 * k))]  # noqa: E731
        idle = [F(add=goutte(36, 8)), F(moves=grow(0.5), add=goutte(36, 6)), F(moves=grow(1), coeur=1, add=goutte(36, 4)), F(moves=grow(0.5), add=goutte(36, 2))]
        bloom = lambda k: [(("fleur",), scale((20, 15), 1.0 + 0.1 * k, 1.0 + 0.1 * k))]  # noqa: E731
        tele = [F(moves=grow(1) + bloom(1), coeur=1), F(moves=grow(2) + bloom(2), coeur=1), F(moves=grow(3) + bloom(3), coeur=2),
                F(dx=tremble(3, 4), moves=grow(3) + bloom(3), coeur=2)]
        shoots = lambda k: [Tm(2, "#9a7458", [(2, 42), (2, 42 - 6 * k)], "pousse", bare=True), Tm(2, "#9a7458", [(38, 42), (38, 42 - 6 * k)], "pousse", bare=True)]  # noqa: E731
        attack = [F(moves=grow(-1), coeur=2, add=shoots(2)), F(moves=grow(-1), coeur=1, add=shoots(4)), F(moves=grow(0), add=shoots(1))]
        hurt = [F(dx=-2, coeur="h", add=miettes("#9a7458", [(4, 10), (36, 30)])), F(dx=-1)]
        dull = {"latte": "#6c4c3c", "montant": "#44302c", "fleur": "#8e3460", "feuille": "#357060"}
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, add=[fente([(20, 10), (20, 36)])]),
                 F(coeur=-2, cols=dull, moves=[(UP, tombe(FOOT, -15, 2))]), F(coeur=-2, cols=dull, moves=[(UP, tombe(FOOT, -35, 4))], keep={"*": 0.5}),
                 self.vide([eclat("#9a7458", (12, 41)), eclat("#6c4c3c", (26, 41), -0.3), Pm("#44302c", [(6, 42), (34, 42), (32, 38), (8, 38)], "bac")])]
        return [
            clip("idle", idle, fps=4),
            clip("telegraph", tele, durations=[0.24, 0.26, 0.26, 0.24]),
            clip("attack", attack, durations=[0.1, 0.12, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Treillade, __name__)
