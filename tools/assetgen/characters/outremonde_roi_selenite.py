"""Outremonde, l'Archipel des lunes (boss) : le Roi-Sélénite (120x100, box 48x60), un colosse de pierre de lune assis sur
le plus vieux rocher de l'Archipel. Le rocher de régolithe et ses cristaux, le manteau de nuit jeté sur ses épaules, un torse
d'opale taillé en facettes, la barbe de pierre, les deux yeux de glace, une couronne de cinq prismes de sélénite ; le bras
proche, bracelet d'or, pose son poing énorme sur le genou, l'autre s'appuie au rocher ; le cœur de glace luit au milieu du
torse. Il abat son poing, fait tomber ses presses du ciel et ouvre le sol en cratères de feu, et tire de sa couronne un rayon
qui rebondit. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #30495a 42,56 54,48 62,50 58,88 38,90 34,74 [manteau]
T1 #456575 44,58 40,84 [manteau : pli]
T1 #456575 50,54 48,86 [manteau : pli 2]
P #6a6456 30,96 32,86 40,81 62,80 72,84 76,96 [rocher]
P #958e7a 33,88 40,82 62,81 70,85 60,86 44,86 [rocher : dessus]
T1 #bdb6a0 41,82 61,82 [rocher : reflet]
E #3f3a33 44,90 50,94 [rocher : trou]
P #86d8d2 34,86 35,79 37,77 38,86 [cristal : 1]
P #b8eee6 38,84 40,76 42,83 [cristal : 2]
P #86d8d2 66,86 68,80 70,86 [cristal : 3]
P #367a88 45,55 51,57 47,72 40,70 [loin : bras]
E #367a88 37,67 49,79 [loin : poing]
T1 #57aeb4 40,70 45,70 [loin : jointure]
P #367a88 52,80 68,78 72,83 54,86 [loin : cuisse]
P #367a88 68,80 74,81 74,94 68,94 [loin : tibia]
P #1f3140 66,92 78,92 78,96 66,96 [loin : pied]
P #57aeb4 46,56 56,49 66,50 71,60 67,76 53,80 46,72 [torse]
P #86d8d2 50,56 57,51 65,52 62,62 53,63 [torse : facette]
P #b8eee6 54,53 58,51 62,53 58,56 [torse : clair]
P #367a88 50,74 66,70 64,77 54,80 [torse : ombre]
T2 #1f3140 48,72 67,68 [ceinture]
E #ffd27a 56,69 59,72 [ceinture : boucle]
E #1f3140 55,60 63,68 [logement du coeur]
E #7fe8ff 56,61 62,67 [coeur]
E #e8fdff 57,62 57,62 [point blanc]
P #57aeb4 56,80 74,78 80,83 60,88 [jambe : cuisse]
T1 #86d8d2 58,81 73,79 [jambe : reflet]
P #57aeb4 74,80 82,82 82,94 74,94 [jambe : tibia]
T1 #86d8d2 75,82 75,92 [jambe : reflet tibia]
P #367a88 72,92 86,92 86,96 72,96 [jambe : pied]
P #57aeb4 56,42 64,39 69,43 69,51 63,53 57,51 [tête]
P #86d8d2 58,42 64,40 67,43 61,45 [tête : clair]
T1 #7fe8ff 64,45 68,45 [tête : yeux]
P #ddd8c4 59,49 69,49 67,57 61,58 [barbe]
T1 #bdb6a0 62,51 63,56 [barbe : pli]
T1 #bdb6a0 66,51 65,56 [barbe : pli 2]
P #86d8d2 56,42 56,35 58,33 59,41 [couronne : 1]
P #e4fbf6 59,40 60,31 62,29 63,40 [couronne : 2]
P #b8eee6 62,39 63,30 65,32 66,40 [couronne : 3]
P #e4fbf6 65,40 67,32 69,34 68,42 [couronne : 4]
P #86d8d2 68,42 71,37 72,39 69,44 [couronne : 5]
E #86d8d2 61,47 74,58 [bras : épaule]
T1 #b8eee6 63,49 70,49 [bras : épaule, reflet]
P #367a88 64,52 72,51 80,66 80,73 73,72 [bras : dessous]
P #86d8d2 64,52 72,51 79,65 72,68 [bras : haut]
P #86d8d2 71,65 79,62 82,69 75,71 [bras : avant-bras]
T2 #ffd27a 71,64 77,70 [bras : bracelet]
E #57aeb4 75,63 89,78 [bras : poing, ombre]
E #86d8d2 75,62 89,76 [bras : poing]
T1 #b8eee6 79,65 86,65 [bras : jointure]
T1 #e4fbf6 69,55 72,62 [bras : reflet]
T1 #367a88 78,75 86,75 [bras : ombre]
"""

EPAULE = (68, 54)
EPAULE_L = (48, 58)
SOL = 96
BRAS = ("bras",)
LOIN = ("loin : bras", "loin : poing", "loin : jointure")
HAUT = ("tête", "barbe", "couronne")
COURONNE = tuple("couronne : %d" % i for i in range(1, 6))


def bras(deg, loin=0.0):
    return [(BRAS, turn(EPAULE, deg)), (LOIN, turn(EPAULE_L, loin))]


def tete(deg):
    return [(HAUT, turn((63, 53), deg))]


def presse(x, y, w=12, h=8):
    """A press of moon stone falling from the sky."""
    return [Pm(REGOLITHE[4], [(x, y), (x + w, y), (x + w, y + h), (x, y + h)], "presse : ombre"),
            Pm(REGOLITHE[3], [(x, y), (x + w, y), (x + w, y + h - 2), (x, y + h - 2)], "presse"),
            Tm(1, REGOLITHE[1], [(x + 1, y + 1), (x + w - 1, y + 1)], "presse : reflet")]


def feu(x, h):
    return [Pm(COMETE[2], [(x - 4, SOL - 1), (x - 1, SOL - 1 - h), (x + 1, SOL - 3 - h * 0.6), (x + 4, SOL - 1)], "feu"),
            Pm(COMETE[1], [(x - 2, SOL - 1), (x, SOL - 1 - h * 0.6), (x + 2, SOL - 1)], "feu : coeur")]


class RoiSelenite(Lunaire):
    ID = "roi_selenite"
    W, H = 120, 100
    BOX = (36, 36, 84, 96)          # pivot [60, 96]
    MARKS = lis(DESSIN)
    CORPS = ("torse", "tête", "barbe", "couronne", "bras", "loin : bras", "loin : poing", "loin : jointure", "ceinture", "manteau",
             "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        # Il ne quitte pas son rocher : il s'y déplace d'un bloc, en s'appuyant des poings.
        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 0)[k], moves=bras((0, -4, -8, -4, 0, 2)[k], (0, 4, 8, 4, 0, -2)[k]) + tete((0, -1, -2, -1, 0, 0)[k]),
                        add=[nuage(32, SOL - 1, 3, REGOLITHE[2]), nuage(80, SOL - 1, 3, REGOLITHE[2])] if k == 4 else [])

        # Poing de sélénite : il lève le bras au-dessus de sa tête, le poing s'allume, puis l'abat devant lui.
        def armer(t):
            return dict(moves=bras(-115 * t, 10 * t) + tete(-4 * t), cols={"bras : poing": OPALE[0]} if t >= 0.5 else {})

        def frapper(t):
            deg = {0.0: 10, 0.25: 22, 0.5: 22, 0.75: 12, 1.0: 4}[t]
            add = [nuage(96, SOL - 1, 5, REGOLITHE[1]), nuage(104, SOL - 1, 3, REGOLITHE[2])] + etincelles(OPALE[0], (96, SOL - 4), 7 + 5 * t, 7) if t in (0.25, 0.5) else []
            return dict(tilt=2 if t <= 0.5 else 0, moves=bras(deg) + tete(3 if t <= 0.5 else 0), add=add)

        # Presses lunaires / cratères en feu : les deux bras montent au ciel, la couronne luit ; les presses tombent, le sol s'embrase.
        def armer_presses(t):
            return dict(moves=bras(-130 * t, 150 * t) + tete(-6 * t), cols={COURONNE: GLACE[0]} if t >= 0.5 else {},
                        add=presse(88, 4 + 4 * t, 14, 10) + presse(104, 2 + 4 * t, 12, 9) if t >= 0.75 else [])

        def presses(t):
            if t >= 1:
                return dict(moves=bras(4, -4))
            y = 8 + 74 * min(1.0, t * 2.2)
            add = presse(88, min(y, 80), 14, 10) + presse(104, max(4, min(y - 10, 81)), 12, 9)
            if t >= 0.5:
                add += feu(88, 10 * (1.2 - t)) + feu(100, 14 * (1.2 - t)) + feu(112, 8 * (1.2 - t))
            return dict(dy=1 if t in (0.25, 0.5) else 0, moves=bras(16, -20) + tete(4), add=add)

        # Rayon de sélénite / éclats de pierre : il lève la tête, les prismes s'allument ; le rayon part et rebondit, les éclats volent.
        def armer_rayon(t):
            add = [anneau((63, 32), 3 + 3 * t, GLACE[1], n=12)] if t >= 0.5 else []
            return dict(moves=tete(-10 * t) + bras(-30 * t, 0), cols={COURONNE: GLACE[1] if t >= 0.75 else GLACE[0]}, add=add)

        def rayon(t):
            if t >= 1:
                return dict(moves=tete(-2))
            path = [(64, 30), (100, 8), (116, 30), (100, 50)]
            n = 2 + int(2 * min(1.0, t * 2))
            add = [Tm(4, GLACE[0], path[:n], "rayon"), Tm(2, GLACE[1], path[:n], "rayon : coeur"), Em(GLACE[1], 60, 26, 68, 34, "rayon : source")]
            add += [eclat(OPALE[1], (63 + (14 + 14 * t) * dx, 60 + (14 + 14 * t) * dy), 0.5 * i, 3)
                    for i, (dx, dy) in enumerate(((-1, 0), (-0.7, -0.7), (0.7, 0.7), (1, 0), (-0.7, 0.7)))]
            return dict(moves=tete(-10) + bras(-30), cols={COURONNE: GLACE[1]} if t < 0.75 else {}, add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("presses", armer_presses, presses, "fire"), ("rayon", armer_rayon, rayon, "fire")],
                          repos=lambda k: dict(moves=tete((0, 0, -1, -1, 0, 0)[k])),
                          cri=lambda k: dict(moves=bras(-120 if 1 <= k <= 4 else 0, 60 if 1 <= k <= 4 else 0) + tete(-8 if 1 <= k <= 4 else 0)))


emit(RoiSelenite, __name__)
