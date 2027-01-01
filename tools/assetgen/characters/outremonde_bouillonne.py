"""Outremonde, les Lacs du dessous (2.248, toutes les entités définitives): the Bouillonne (40x36, box 20x14), a small hot spring
boiling on the shore: a low cone of grey tuf crusted in pale rims, its vent mouth dark with orange boiling water glowing inside,
bubbles bursting at its lip, a wisp of steam, a coral heart sunk in a crack of its flank. It never moves: it swells, glows and
throws boiling jets. Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
E #292826 7,33 33,35 [ombre]
P #77726a 9,35 11,30 14,26 16,23 24,23 26,26 29,30 31,35 [tuf]
P #4b4742 24,23 26,26 29,30 31,35 26,35 25,30 23,26 [tuf : ombre]
T1 #969085 15,25 12,29 10,34 [tuf : lumière]
P #a49d8f 10,31 30,31 31,33 27,32 22,34 17,32 12,33 9,33 [rebord : bas]
T1 #969085 12,33 17,32 22,34 [rebord : pli]
P #a49d8f 13,27 27,27 28,28 24,28 20,29 16,28 12,28 [rebord : haut]
E #4b4742 18,30 18,30 [pore]
E #4b4742 25,33 25,33 [pore]
E #4b4742 14,21 26,26 [bouche : bord sombre]
E #a49d8f 14,20 26,24 [bouche : lèvre]
E #e6fbff 16,20 18,20 [bouche : reflet]
E #5a220c 16,21 24,24 [bouche : gueule]
E #e8782a 17,22 23,23 [bouche : eau]
E #ffb45a 19,22 21,22 [bouche : bouillon]
T1 #a84a1a 13,29 12,31 [fente]
E #5a220c 19,29 23,33 [plaie]
E #6b1f2a 19,29 23,33 [logement du coeur]
E #ff9a8c 21,31 21,31 [coeur]
"""

HOT, GLOW, WATER_, PALE, STEAM = "#ffb45a", "#fff0d8", "#87a0a9", "#e6fbff", "#a39fab"
BODY = ("tuf", "rebord", "pore", "bouche", "fente", "plaie", "logement du coeur", "coeur")


def vapeur(x, y, r):
    return [Em("#837f95", x - r, y - 1, x + r, y + r - 1, "vapeur : dessous"), Em(STEAM, x - r + 1, y - r, x + r - 1, y + r - 2, "vapeur"),
            Em(PALE, x - r + 2, y - r + 1, x, y - 1, "vapeur : clair")]


def jet(x, top, w=1, lean=0):
    return [Pm(WATER_, [(x - w, 21), (x + w + 1, 21), (x + lean + 1, top), (x + lean, top)], "jet"),
            Em(WATER_, x + lean - 2, top - 2, x + lean + 2, top + 1, "jet : gerbe"), Tm(1, PALE, [(x, 20), (x + lean, top + 1)], "jet : coeur")] + \
        gouttes(WATER_, [(x + lean - 4, top + 3), (x + lean + 3, top + 4)])


class Bouillonne(Bete):
    ID = "bouillonne"
    REGION = "lacs"
    W, H = 40, 36
    BOX = (10, 22, 30, 36)                 # x 10..30, y 22..36: pivot [20, 36]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", None)

    def rangees(self):
        F = self.f
        hot = {"bouche : eau": HOT, "bouche : bouillon": GLOW, "fente": HOT}
        swell = lambda k: [(BODY, scale((20, 35), 1 + 0.04 * k, 1 + 0.08 * k))]  # noqa: E731
        idle = [F(add=bulles([(17, 19)], WATER_)), F(add=bulles([(20, 18)], WATER_) + vapeur(22, 12, 3)), F(coeur=1, add=vapeur(23, 9, 3)),
                F(add=bulles([(21, 19)], WATER_)), F(add=vapeur(18, 12, 2))]
        tele = [F(cols=hot, add=bulles([(17, 19)], WATER_)), F(cols=hot, coeur=1, moves=swell(0.5), add=bulles([(16, 18), (21, 18)], WATER_)),
                F(cols=dict(hot, **{"bouche : gueule": "#e8782a"}), coeur=2, moves=swell(1), add=bulles([(15, 17), (19, 16), (22, 18)], WATER_)),
                F(dx=1, cols=dict(hot, **{"bouche : gueule": "#e8782a"}), coeur=2, moves=swell(1.2), add=vapeur(20, 14, 3))]
        attack = [F(cols=hot, coeur=1, add=jet(20, 4, 2) + jet(16, 10, 1, -4) + jet(24, 9, 1, 4)),
                  F(cols=hot, add=jet(20, 7, 1) + jet(16, 14, 1, -5) + jet(24, 13, 1, 5) + vapeur(20, 6, 3)), F(add=vapeur(20, 8, 4))]
        hurt = [F(dx=-1, coeur="h", add=gouttes(WATER_, [(12, 16), (27, 15)])), F(dx=-1)]
        cold = {"bouche : eau": "#4b4742", "bouche : bouillon": "#4b4742", "bouche : gueule": "#292826", "fente": "#292826", "bouche : reflet": "#969085"}
        cracks = [fente([(20, 23), (18, 28), (21, 34)]), fente([(26, 26), (28, 33)])]
        split = ((20, 14), (20, 36))
        halves = lambda k: [Moitie(*split, -5 * k, -1, about=(12, 35)), Moitie(*split, 6 * k, 1, about=(28, 35), dx=k)]  # noqa: E731
        rubble = [Em("#77726a", 9, 31, 19, 35, "éboulis"), Em("#4b4742", 19, 32, 27, 35, "éboulis"), Tm(1, "#a49d8f", [(11, 32), (16, 31)], "éboulis : lèvre"),
                  eclat("#a49d8f", (30, 35)), eclat("#77726a", (6, 35), 0.3)]
        death = [F(dx=-1, coeur="h", add=vapeur(20, 14, 3)), F(coeur=-1, cols=cold, add=cracks + vapeur(20, 12, 2)),
                 F(coeur=-2, cols=cold, add=cracks, cut=halves(1)), F(coeur=-2, cols=cold, cut=halves(2), under=rubble[:2]),
                 self.vide(rubble), self.vide(rubble)]
        return [
            clip("idle", idle, fps=6),
            clip("telegraph", tele, durations=[0.14, 0.14, 0.15, 0.17]),
            clip("attack", attack, durations=[0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.14, 0.2, 0.3], loop=False),
        ]


emit(Bouillonne, __name__)
