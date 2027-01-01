"""Outremonde, l'Archipel des lunes (seconde vague) : la Volcanule (64x48, box 26x16), un petit cratère qui respire encore. Un
cône trapu de régolithe, pâle en haut, brun-gris à la base, calé entre deux cailloux ; au sommet, une bouche ourlée de clair où
bouillonne une lave de comète ; deux yeux noirs sur le flanc, une fissure rougeoyante. Le cœur de comète luit au pied du cône.
Il ne bouge pas : il souffle une fumerolle, gonfle et fait trembler le sol, ou se bombe et crache une gerbe de comètes. Kit
om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
E #6a6456 15,44 21,48 [caillou : 1]
E #6a6456 43,45 48,48 [caillou : 2]
P #6a6456 17,48 21,41 27,35 37,35 43,41 47,48 [cone : ombre]
P #958e7a 18,47 22,40 27,34 37,34 42,40 46,47 [cone]
P #bdb6a0 22,41 27,35 37,35 41,40 36,38 28,38 [cone : clair]
T1 #b8642a 22,45 24,42 23,40 [cone : fissure]
T1 #6a6456 18,47 46,47 [cone : base]
E #ddd8c4 25,31 39,36 [bouche : rebord]
E #6e3a1c 27,32 37,35 [bouche : fond]
E #f0a04a 29,32 35,34 [bouche : lave]
Px #ffd27a 31,32 [bouche : eclat]
E #0c1218 26,38 28,40 [tete : oeil 1]
E #0c1218 36,38 38,40 [tete : oeil 2]
Px #f6f3e6 27,38 [tete : lueur 1]
Px #f6f3e6 37,38 [tete : lueur 2]
E #1f3140 29,40 35,46 [logement du coeur]
E #7fe8ff 30,41 34,45 [coeur]
E #e8fdff 31,42 31,42 [point blanc]
"""

SOL = 48
BOUCHE = (32, 33)
CONE = ("cone", "bouche", "tete", "logement du coeur", "coeur", "point blanc")


def fumee(x, y, r=2, col=REGOLITHE[1]):
    return Em(col, x - r, y - r, x + r, y + r - 1, "fumée")


def comete(x, y, dx, dy):
    """Une petite comète qui file (dx, dy) : la tête dorée, la traîne derrière elle."""
    n = max(1e-6, (dx * dx + dy * dy) ** 0.5)
    ux, uy = dx / n, dy / n
    return [Tm(2, COMETE[2], [(x - 5 * ux, y - 5 * uy), (x, y)], "traîne"), Tm(1, COMETE[3], [(x - 8 * ux, y - 8 * uy), (x - 5 * ux, y - 5 * uy)], "traîne"),
            Em(COMETE[1], x - 1.5, y - 1.5, x + 1.5, y + 1.5, "comète"), Px(COMETE[0], (round(x), round(y)), "comète : coeur")]


class Volcanule(Lunaire):
    ID = "volcanule"
    W, H = 64, 48
    BOX = (19, 32, 45, 48)          # pivot [32, 48]
    SOL = SOL
    MARKS = lis(DESSIN)
    CORPS = ("bouche", "tete", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def marche(k):
            # immobile : il respire, une fumerolle monte de sa bouche
            add = [fumee(32 + (0, 2, 3, 2, 0, -2)[(k + 2 * j) % 6], 28 - 6 * j - k % 3, (1, 2, 2)[j], (REGOLITHE[0], REGOLITHE[1], REGOLITHE[2])[j]) for j in range(3)]
            return dict(moves=[(CONE, scale((32, SOL), (1, 1.02, 1.04, 1.04, 1.02, 1)[k], (1, 1.03, 1.06, 1.06, 1.03, 1)[k]))],
                        cols={"bouche : lave": COMETE[1]} if k in (2, 3) else {}, add=add)

        def armer(t):
            # il se gonfle et tremble, la lave monte, les cailloux sautillent
            sh = (1, -1, 1, -1)[int(t * 4) - 1]
            return dict(dx=sh if t >= 0.5 else 0, moves=[(CONE, scale((32, SOL), 1 + 0.06 * t, 1 + 0.12 * t)), ("caillou", move(0, -round(t * 2) if int(t * 4) % 2 else 0))],
                        cols={"bouche : lave": COMETE[1], "cone : fissure": COMETE[2]} if t >= 0.5 else {},
                        add=[fumee(32, 27 - round(3 * t), 2)] if t >= 0.5 else [])

        def frapper(t):
            # le sol tremble : il s'écrase, la poussière roule de part et d'autre, le rocher se fend
            add = []
            if t < 1:
                r = round(4 + 8 * t)
                add = [nuage(16 - r // 2, SOL, 3), nuage(48 + r // 2, SOL, 3), nuage(10 - r // 3, SOL - 1, 2, REGOLITHE[1]), nuage(54 + r // 3, SOL - 1, 2, REGOLITHE[1])]
                if t <= 0.25:
                    add += miettes(REGOLITHE[1], [(14, SOL - 7), (50, SOL - 8), (22, SOL - 10), (42, SOL - 11)]) + [fumee(32, 26, 3)]
                if t <= 0.5:
                    add += [fente([(20, SOL - 1), (24, SOL - 3)], w=1), fente([(44, SOL - 1), (40, SOL - 3)], w=1)]
            sq = {0.0: 0.82, 0.25: 0.88, 0.5: 0.94, 0.75: 0.98, 1.0: 1.0}[t]
            return dict(moves=[(CONE, scale((32, SOL), 2 - sq, sq)), ("caillou", move(0, -2 if t == 0.25 else 0))], add=add)

        def armer_tir(t):
            # il se bombe ; la lave déborde de la bouche et rougeoie
            add = [Em(COMETE[1], 29, 31 - round(3 * t), 35, 34, "lave montante")] if t >= 0.5 else []
            if t >= 0.75:
                add += gouttes([(28, 27), (36, 26)], COMETE[2])
            return dict(moves=[(CONE, scale((32, SOL), 1 - 0.05 * t, 1 + 0.15 * t))], cols={"bouche : lave": COMETE[1], "cone : fissure": COMETE[2], "bouche : fond": COMETE[3]}, add=add)

        def tir(t):
            add = []
            if t < 1:
                d = 6 + 14 * t
                add = comete(32 - 0.7 * d, 28 - d * 0.9, -0.7, -1) + comete(32, 26 - d, 0, -1) + comete(32 + 0.7 * d, 28 - d * 0.9, 0.7, -1)
                if t <= 0.25:
                    add += [Em(COMETE[0], 28, 28, 36, 33, "jaillissement")] + gouttes([(25, 28), (39, 28)], COMETE[2])
                add += [fumee(30, 29, 2, REGOLITHE[2]), fumee(35, 28, 2, REGOLITHE[2])] if t >= 0.5 else []
            return dict(moves=[(CONE, scale((32, SOL), {0.0: 1.06, 0.25: 1.03, 0.5: 1.0, 0.75: 1.0, 1.0: 1.0}[t], {0.0: 0.9, 0.25: 0.95, 0.5: 1.0, 0.75: 1.0, 1.0: 1.0}[t]))],
                        cols={"bouche : lave": COMETE[1]} if t < 0.75 else {}, add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(add=[fumee(32 + (k % 2), 28 - k, 2, REGOLITHE[1])] if k >= 2 else []),
                          cri=lambda k: dict(cols={"bouche : lave": COMETE[1]} if 1 <= k <= 4 else {}, add=[fumee(32, 26, 3)] if 1 <= k <= 4 else []))


emit(Volcanule, __name__)
