"""Outremonde, l'Archipel des lunes (seconde vague) : le Régolard (64x52, box 28x26), un tas de régolithe qui s'est mis à
marcher. Un monticule de poussière tassée, pâle en haut, brun-gris en bas, piqué de cailloux ; deux gros bras de roche aux
poings ronds ; deux petits yeux noirs sous un sourcil de pierre ; deux pieds trapus. Le cœur de comète luit dans son ventre. Il
lève les deux poings et frappe le sol à le fendre, ou puise une motte dans son propre flanc et la lance en cloche. Kit
om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #6a6456 23,44 29,44 29,50 21,50 [pied : arrière]
P #6a6456 35,44 41,44 43,50 35,50 [pied : avant]
T4 #6a6456 22,35 17,42 [bras : arrière]
E #958e7a 13,40 20,47 [bras : arrière poing]
P #958e7a 19,47 19,37 23,30 29,26 36,26 42,30 45,37 45,47 [corps]
P #bdb6a0 20,41 21,36 24,31 29,27 36,27 41,31 44,37 44,41 [corps : dos]
P #ddd8c4 24,32 29,28 36,28 40,31 34,30 27,31 [corps : clair]
E #6a6456 23,38 25,40 [corps : caillou 1]
E #ddd8c4 26,35 28,36 [corps : caillou 2]
E #6a6456 40,44 42,46 [corps : caillou 3]
T1 #6a6456 20,46 44,46 [corps : ombre]
E #1f3140 29,38 36,45 [logement du coeur]
E #7fe8ff 30,39 35,44 [coeur]
E #e8fdff 31,40 31,40 [point blanc]
T1 #6a6456 34,31 42,32 [tete : sourcil]
E #0c1218 35,33 37,35 [tete : oeil 1]
E #0c1218 39,33 41,35 [tete : oeil 2]
Px #f6f3e6 36,33 [tete : lueur 1]
Px #f6f3e6 40,33 [tete : lueur 2]
T4 #958e7a 42,35 47,42 [avant : bras]
E #bdb6a0 44,40 51,47 [avant : poing]
E #ddd8c4 46,41 48,42 [avant : reflet]
"""

SOL = 50
EPAULE_AV, EPAULE_AR = (42, 35), (22, 35)
AVANT, ARRIERE = ("avant",), ("bras",)
CORPS_ = ("corps", "tete", "logement du coeur", "coeur", "point blanc")


def bras(av, ar=None):
    return [(AVANT, turn(EPAULE_AV, av)), (ARRIERE, turn(EPAULE_AR, -av if ar is None else ar))]


def motte(x, y, r=2):
    return [Em(REGOLITHE[3], x - r, y - r, x + r, y + r, "motte"), Em(REGOLITHE[1], x - r + 1, y - r, x, y - r + 1, "motte : clair")]


class Regolard(Lunaire):
    ID = "regolard"
    W, H = 64, 52
    BOX = (18, 24, 46, 50)          # pivot [32, 50]
    SOL = SOL
    MARKS = lis(DESSIN)
    CORPS = CORPS_ + ("avant", "bras")

    def rangees(self):
        def marche(k):
            pied = "pied : arrière" if k < 3 else "pied : avant"
            lev = k % 3 == 1
            return dict(dx=(0, 1, 1, 0, -1, -1)[k] // 1, tilt=(0, 2, 0, 0, -2, 0)[k],
                        moves=[(pied, move(1, -2 if lev else 0)), (CORPS_ + ("avant", "bras"), move(0, -1 if lev else 0))] + bras((0, -10, -14, -8, 6, 10)[k]))

        def armer(t):
            # les deux poings montent au-dessus de la tête, le tas se dresse
            return dict(dy=-round(2 * t), moves=bras(-150 * t, 150 * t) + [(CORPS_, scale((32, SOL), 1 - 0.05 * t, 1 + 0.08 * t))],
                        add=[Em(REGOLITHE[2], 40, 20 - 2 * t, 41, 21 - 2 * t, "miette")] if t >= 0.5 else [])

        def frapper(t):
            sq = {0.0: 0.9, 0.25: 0.86, 0.5: 0.9, 0.75: 0.96, 1.0: 1.0}[t]
            add = []
            if t < 1:
                r = round(2 + 6 * t)
                add = [nuage(12 - r // 2, SOL, 3), nuage(54 + r // 2, SOL, 3), nuage(48 + r // 2, SOL - 4, 2, REGOLITHE[1])]
                if t <= 0.5:
                    add += [fente([(24, SOL - 1), (32, SOL - 1), (40, SOL - 1)], w=1)] + miettes(REGOLITHE[1], [(50, SOL - 8 - 4 * t), (54, SOL - 6 - 4 * t), (14, SOL - 7)])
            # les poings écrasés au sol de part et d'autre, bras tendus
            dyb = {0.0: 3, 0.25: 3, 0.5: 3, 0.75: 2, 1.0: 0}[t]
            ba = {0.0: -35, 0.25: -30, 0.5: -30, 0.75: -20, 1.0: 0}[t]
            return dict(dx=2 if t < 0.5 else 0, moves=[(AVANT, chain(turn(EPAULE_AV, ba), move(1, dyb))), (ARRIERE, chain(turn(EPAULE_AR, -ba), move(-1, dyb))),
                                                          (CORPS_, scale((32, SOL), 1 + (1 - sq) * 0.6, sq))], add=add)

        def armer_tir(t):
            # il arrache une motte à son flanc et la tient en arrière, prêt à la lancer
            add = motte(round(48 - 20 * t), round(46 - 18 * t), 2 if t < 0.5 else 3) if t >= 0.25 else []
            return dict(dx=-t, tilt=-6 * t, moves=bras(-160 * t, 20 * t), add=add)

        def tir(t):
            pos = {0.0: (50, 18), 0.25: (54, 12), 0.5: (57, 13), 0.75: (58, 19), 1.0: None}[t]
            add = motte(*pos, 3 if t < 0.25 else 2) if pos else []
            if t in (0.25, 0.5):
                add += [Em(REGOLITHE[2], pos[0] - 7, pos[1] + 1, pos[0] - 5, pos[1] + 2, "poussière"), Em(REGOLITHE[1], pos[0] - 11, pos[1] + 3, pos[0] - 9, pos[1] + 4, "poussière")]
            return dict(dx=2 if t < 0.5 else 0, tilt={0.0: 6, 0.25: 4, 0.5: 2, 0.75: 0, 1.0: 0}[t], moves=bras({0.0: -90, 0.25: -50, 0.5: -30, 0.75: -10, 1.0: 0}[t], 0), add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=bras((0, -2, -4, -4, -2, 0)[k])),
                          cri=lambda k: dict(moves=bras(-120, 120) if 1 <= k <= 4 else []))


emit(Regolard, __name__)
