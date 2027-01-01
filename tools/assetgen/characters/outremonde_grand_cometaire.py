"""Outremonde, l'Archipel des lunes (boss) : le Grand Cométaire (128x92, box 56x48), une comète qui a pris pied sur une
lune. Un grand cheval d'opale bleutée, la longue queue de comète qui s'effiloche derrière lui, la crinière d'éclats de glace
dressée le long du cou, l'œil d'encre, les quatre sabots de feu et leurs flammèches ; le cœur de glace luit au poitrail, un
givre piqué sur le flanc. Il se cabre et frappe du sabot, appelle les comètes de sa crinière et charge en semant le givre.
Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #57aeb4 44,53 32,45 16,40 24,48 14,50 30,55 40,61 [queue : 1]
P #86d8d2 44,55 32,49 20,45 28,51 22,53 32,56 42,59 [queue : 2]
T1 #e8fdff 42,55 24,46 [queue : 3]
T1 #b8eee6 40,58 22,52 [queue : 4]
P #30495a 47,64 52,64 52,82 47,82 [loin : arrière]
P #6e3a1c 46,81 53,81 53,84 46,84 [loin : arrière, sabot]
P #30495a 75,64 80,64 80,82 75,82 [loin : avant]
P #6e3a1c 74,81 81,81 81,84 74,84 [loin : avant, sabot]
P #b8642a 74,81 75,77 77,80 79,77 80,81 [loin : avant, feu]
E #367a88 42,52 88,71 [corps : ombre]
E #57aeb4 42,50 88,68 [corps]
E #86d8d2 48,51 80,59 [corps : clair]
T1 #b8eee6 52,52 74,52 [corps : reflet]
E #e4fbf6 56,60 57,61 [givre : 1]
E #e4fbf6 62,62 63,63 [givre : 2]
E #e4fbf6 50,59 51,60 [givre : 3]
P #57aeb4 74,58 80,40 89,36 90,50 86,60 [cou]
T1 #86d8d2 79,52 83,41 [cou : clair]
P #57aeb4 83,34 84,29 88,33 [tête : oreille]
P #57aeb4 81,40 85,34 92,33 101,41 101,46 96,48 88,46 [tête]
P #86d8d2 85,36 91,34.5 98,41 90,40 [tête : clair]
T1 #367a88 90,46 100,46 [tête : mâchoire]
E #1f3140 97,42 98,43 [tête : naseau]
E #0c1218 88,37 90,39 [tête : oeil]
E #e8fdff 88,37 88,37 [tête : lueur]
P #ffd27a 92,35 93,33 94,35 96,36 94,37 93,39 92,37 90,36 [tête : étoile]
E #e8fdff 30,47 31,48 [queue : étincelle 1]
E #e8fdff 22,50 23,51 [queue : étincelle 2]
E #fff4d6 36,57 37,58 [queue : étincelle 3]
P #b8eee6 87,31 78,27 83,34 [crinière : 1]
P #7fe8ff 84,35 73,32 80,39 [crinière : 2]
P #b8eee6 82,40 70,38 79,44 [crinière : 3]
P #7fe8ff 80,45 68,44 77,49 [crinière : 4]
P #b8eee6 78,50 67,50 76,54 [crinière : 5]
T1 #e8fdff 86,32 80,29 [crinière : reflet 1]
T1 #e8fdff 82,40 73,38 [crinière : reflet 3]
E #1f3140 78,56 84,62 [logement du coeur]
E #7fe8ff 79,57 83,61 [coeur]
E #e8fdff 80,58 80,58 [point blanc]
P #57aeb4 49,60 58,60 57,71 55,82 50,82 52,71 [arrière : patte]
T1 #86d8d2 51,62 56,62 [arrière : reflet]
T1 #367a88 52,71 56,71 [arrière : jarret]
P #f0a04a 49,81 56,81 56,84 49,84 [arrière : sabot]
P #ffd27a 48,81 48,76 51,79 53,75 54,81 [arrière : feu]
P #57aeb4 80,62 86,62 86,82 81,82 [avant : patte]
T1 #86d8d2 81,63 85,63 [avant : reflet]
T1 #367a88 81,72 86,72 [avant : genou]
P #f0a04a 80,81 87,81 87,84 80,84 [avant : sabot]
P #ffd27a 79,81 79,76 82,79 84,75 85,81 [avant : feu]
"""

HANCHE, EPAULE = (53, 62), (83, 62)
HANCHE_L, EPAULE_L = (50, 64), (78, 64)
SOL = 84
CRIN = ("crinière",)
TETE = ("tête", "cou", "crinière")
NUQUE = (80, 56)


def pattes(av=0, ar=0, avl=0, arl=0):
    return [("avant", turn(EPAULE, av)), ("arrière", turn(HANCHE, ar)), (("loin : avant", "loin : avant, sabot", "loin : avant, feu"), turn(EPAULE_L, avl)),
            (("loin : arrière", "loin : arrière, sabot"), turn(HANCHE_L, arl))]


def tete(deg):
    return [(TETE, turn(NUQUE, deg))]


def queue(deg):
    return [("queue", turn((44, 56), deg))]


def comete(x, y, dx=-6, dy=-3, r=2):
    """A little comet, its head at (x, y), its tail towards (x+dx, y+dy)."""
    return [Tm(2, OPALE[2], [(x, y), (x + dx, y + dy)], "comète : queue"), Tm(1, GLACE[1], [(x, y), (x + dx * 0.6, y + dy * 0.6)], "comète : trait"),
            Em(COMETE[1], x - r, y - r, x + r, y + r, "comète"), Em(COMETE[0], x - r + 1, y - r + 1, x, y, "comète : clair")]


def flammes(x, n=3, h=5):
    return [Pm(COMETE[2] if i % 2 else COMETE[1], [(x + 4 * i - 2, SOL - 1), (x + 4 * i, SOL - 1 - h - (i % 2) * 2), (x + 4 * i + 2, SOL - 1)], "flamme") for i in range(n)]


class Cometaire(Lunaire):
    ID = "grand_cometaire"
    W, H = 128, 92
    BOX = (36, 36, 92, 84)          # pivot [64, 84]
    MARKS = lis(DESSIN)
    CORPS = ("corps", "cou", "tête", "crinière", "queue", "givre", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def marche(k):
            av = (-22, -8, 10, 22, 8, -10)[k]
            ar = (20, 6, -12, -22, -6, 12)[k]
            return dict(dy=(0, -1, -2, -1, 0, 0)[k], moves=pattes(av, ar, -av * 0.7, -ar * 0.7) + tete((-2, 0, 2, 2, 0, -2)[k]) + queue((-6, -3, 0, 3, 0, -3)[k]),
                        add=[nuage(48, SOL - 1, 3, OPALE[0])] if k in (2, 5) else [])

        # Sabot de feu : il se cabre, les sabots avant levés et embrasés, puis il les abat dans une gerbe de feu.
        def armer(t):
            return dict(tilt=-18 * t, center=(52, SOL), moves=pattes(-60 * t, 0, -50 * t, 0) + tete(-8 * t) + queue(10 * t),
                        cols={("avant : feu", "arrière : feu"): COMETE[0]} if t >= 0.5 else {})

        def frapper(t):
            tilt = {0.0: 4, 0.25: 3, 0.5: 2, 0.75: 1, 1.0: 0}[t]
            add = flammes(86, 4, 6 if t < 0.5 else 3) + etincelles(COMETE[1], (94, SOL - 3), 6 + 6 * t, 6) + [nuage(100, SOL - 1, 4, REGOLITHE[1])] if t <= 0.5 else []
            return dict(tilt=tilt, center=(52, SOL), moves=pattes(10, 0, 6, 0) + tete(6 if t < 0.75 else 0), add=add,
                        cols={("avant : feu", "avant : sabot"): COMETE[0]} if t <= 0.5 else {})

        # Comètes verrouillées / chute de comète : il lève la tête, la crinière s'allume, les comètes naissent au-dessus de lui...
        def armer_cometes(t):
            add = comete(86, 24 - 2 * t, r=1 + int(2 * t)) + (comete(72, 20, r=2) if t >= 0.75 else [])
            return dict(moves=tete(-14 * t) + queue(8 * t) + [(CRIN, scale(NUQUE, 1 + 0.15 * t, 1 + 0.15 * t))], add=add if t >= 0.5 else [],
                        cols={CRIN: GLACE[0]} if t >= 0.75 else {})

        def cometes(t):
            if t >= 1:
                return dict(moves=tete(-2))
            add = comete(96 + 18 * t, 20 - 8 * t, -9, 5, r=3) + comete(82 + 14 * t, 12 - 4 * t, -8, 4) + comete(104 + 12 * t, 32 - 6 * t, -8, 4, r=2) \
                + comete(116, 44 + 24 * t, -6, -8, r=2)
            return dict(moves=tete(-14 + 6 * t) + [(CRIN, scale(NUQUE, 1.1, 1.1))], add=add, cols={CRIN: GLACE[0]} if t < 0.5 else {})

        # Galop de glace / crins de glace : il se ramasse, gratte le sol, puis charge en semant le givre et ses crins.
        def armer_galop(t):
            return dict(dx=-3 * t, moves=[("*", scale((64, SOL), 1.02 * (1 + 0.02 * t), 1 - 0.06 * t))] + tete(12 * t) + pattes(-30 if t in (0.5, 1.0) else 0, 8 * t, 0, 6 * t),
                        add=[nuage(92, SOL - 1, 3, OPALE[0])] if t in (0.5, 1.0) else [])

        def galop(t):
            dx = {0.0: 6, 0.25: 10, 0.5: 10, 0.75: 6, 1.0: 2}[t]
            crins = [Tm(1, GLACE[0] if i % 2 else OPALE[0], [(66 - 6 * i - 8 * t, 30 + 4 * i), (60 - 6 * i - 8 * t, 28 + 4 * i)], "crin") for i in range(4)]
            givre = [nuage(40 - 6 * i, SOL - 1, 3, OPALE[0] if i % 2 else OPALE[1]) for i in range(3)]
            return dict(dx=dx, moves=pattes(-34, 30, -24, 24) + tete(14) + queue(-12), add=(crins + givre) if t < 0.75 else givre[:1])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("cometes", armer_cometes, cometes, "fire"), ("galop", armer_galop, galop, "fire")],
                          repos=lambda k: dict(moves=queue((0, 2, 4, 4, 2, 0)[k]) + tete((0, 0, -1, -1, 0, 0)[k])),
                          cri=lambda k: dict(tilt=-8 if 1 <= k <= 4 else 0, center=(52, SOL), moves=tete(-12 if 1 <= k <= 4 else 0) + pattes(-30 if 1 <= k <= 4 else 0, 0, -24 if 1 <= k <= 4 else 0, 0)))


emit(Cometaire, __name__)
