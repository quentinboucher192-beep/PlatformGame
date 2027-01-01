"""Outremonde, l'Archipel des lunes (seconde vague, boss) : le Bouc-Météore (120x84, box 52x44), un bouc de régolithe.
Un corps trapu de régolithe pâle, la toison en franges sous le ventre, quatre pattes sèches aux sabots sombres, une barbe ;
sur la tête, deux cornes de météorite, pierre noire bosselée rejetée en arrière, encore fendue de feu.
Le cœur de comète luit au flanc. Il frappe des cornes, fonce tête baissée sous une pluie de pierres, se cabre et ouvre un
cratère en retombant. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #6a6456 44,60 49,60 48,73 45,73 [arrière loin : jambe]
P #3f3a33 44,72 49,72 50,76 43,76 [arrière loin : sabot]
P #6a6456 67,60 72,60 71,73 68,73 [avant loin : jambe]
P #3f3a33 67,72 72,72 73,76 66,76 [avant loin : sabot]
P #958e7a 34,46 27,40 26,44 30,50 [queue]
P #ddd8c4 31,43 28,40 29,46 [queue : pointe]
P #bdb6a0 34,44 44,40 60,40 70,42 75,48 74,58 68,64 40,64 33,58 31,50 [corps]
P #958e7a 35,59 38,68 42,62 46,69 50,63 54,70 58,63 62,69 66,62 70,66 73,57 68,62 40,62 [corps : toison]
P #ddd8c4 37,45 45,41 60,41 68,44 62,47 46,47 38,49 [corps : clair]
T1 #f6f3e6 44,42 58,42 [corps : reflet]
T1 #958e7a 40,52 44,55 [corps : mèche]
T1 #958e7a 58,50 62,54 [corps : mèche]
E #958e7a 57,43 61,46 [corps : cratère]
E #6a6456 58,44 60,45 [corps : fond]
E #3f3a33 40,47 42,49 [corps : caillou]
E #f0a04a 41,48 41,48 [corps : braise]
P #bdb6a0 36,54 46,54 47,64 44,74 40,74 40,64 [arrière : jambe]
T1 #ddd8c4 39,56 45,56 [arrière : reflet]
P #3f3a33 39,72 45,72 46,76 38,76 [arrière : sabot]
T1 #958e7a 39,72 45,72 [arrière : fanon]
P #bdb6a0 62,56 70,56 69,74 65,74 [avant : jambe]
T1 #ddd8c4 63,57 69,57 [avant : reflet]
P #3f3a33 64,72 70,72 71,76 63,76 [avant : sabot]
T1 #958e7a 64,72 70,72 [avant : fanon]
E #1f3140 46,49 54,57 [logement du coeur]
E #7fe8ff 47,50 53,56 [coeur]
E #e8fdff 49,51 49,51 [point blanc]
P #bdb6a0 66,46 72,38 78,39 80,48 76,54 68,56 [tête : cou]
T1 #ddd8c4 70,41 76,40 [tête : cou reflet]
P #958e7a 72,39 64,36 66,40 71,42 [tête : oreille]
P #ddd8c4 73,37 80,35 85,41 89,48 88,52 83,54 78,52 75,45 [tête]
P #bdb6a0 82,46 89,48 88,52 83,54 79,52 [tête : museau]
T1 #f6f3e6 76,37 81,37 [tête : reflet]
E #0c1218 87,50 87,50 [tête : narine]
T1 #6a6456 84,53 88,52 [tête : bouche]
E #0c1218 78,41 81,43 [tête : oeil]
E #ffd27a 80,41 80,41 [tête : lueur]
P #958e7a 78,52 84,53 82,62 80,58 [tête : barbe]
T1 #6a6456 81,54 81,59 [tête : barbe ombre]
P #3f3a33 72,39 76,37 75,30 71,25 65,22 59,23 56,26 61,25 66,27 70,31 [tête : corne loin]
T1 #b8642a 64,24 68,27 [tête : feu]
P #3f3a33 75,39 81,37 81,30 78,24 72,19 65,17 60,19 57,22 63,21 69,23 73,28 75,33 [tête : corne]
P #6a6456 76,37 79,36 79,30 76,25 71,21 65,19 61,20 66,20 71,23 75,28 76,32 [tête : corne clair]
T1 #958e7a 72,21 66,19 [tête : corne reflet]
E #6a6456 78,27 81,30 [tête : bosse]
E #6a6456 72,19 75,22 [tête : bosse]
E #3f3a33 56,20 60,24 [tête : bosse pointe]
T1 #f0a04a 77,34 78,31 76,28 [tête : feu]
T1 #f0a04a 70,23 67,22 64,23 [tête : feu]
E #ffd27a 76,29 76,29 [tête : étincelle]
E #ffd27a 67,22 67,22 [tête : étincelle]
"""

NECK = (71, 48)
GROUND = 76
HANCHES = {"avant": (66, 58), "avant loin": (69, 60), "arrière": (42, 56), "arrière loin": (46, 60)}


def tete(deg):
    return [("tête", turn(NECK, deg))]


def pattes(av, ar):
    """Front legs swung by `av` degrees, hind legs by `ar` (negative: the hoof forwards); the far ones opposite."""
    return [("avant", turn(HANCHES["avant"], av)), ("avant loin", turn(HANCHES["avant loin"], -av)),
            ("arrière", turn(HANCHES["arrière"], ar)), ("arrière loin", turn(HANCHES["arrière loin"], -ar))]


def braises(pts, col=COMETE[1]):
    return [Em(col, x, y, x + 1, y + 1, "braise") for x, y in pts]


def meteore(x, y, r=2, queue=8):
    """A stone falling from the sky, its fire trail behind it (up and to the left)."""
    return [Tm(2, COMETE[3], [(x - queue, y - queue), (x - 1, y - 1)], "traînée"), Tm(1, COMETE[1], [(x - queue // 2, y - queue // 2), (x - 1, y - 1)], "traînée"),
            Em(SOMBRE, x - r, y - r, x + r, y + r, "pierre"), Px(COMETE[2], (x, y), "pierre : feu")]


FEU = {"tête : feu": COMETE[0], "tête : corne clair": COMETE[3], "tête : bosse": COMETE[2], "tête : étincelle": COMETE[0]}


class BoucMeteore(Lunaire):
    ID = "bouc_meteore"
    W, H = 120, 84
    BOX = (30, 32, 82, 76)          # x 30..82, y 32..76 : pivot [56, 76]
    MARKS = lis(DESSIN)
    CORPS = ("corps", "tête", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def marche(k):
            a = (14, 7, -4, -14, -7, 4)[k]
            return dict(dy=(0, -1, 0, 0, -1, 0)[k], moves=pattes(-a, a) + tete((0, 2, 3, 0, 2, 3)[k]),
                        add=[nuage(40 if k < 3 else 66, GROUND, 2)] if k in (2, 5) else [])

        def armer(t):                                   # the head thrown back, the horns ablaze
            return dict(tilt=-3 * t, dx=-round(2 * t), moves=tete(-24 * t) + pattes(8 * t, -6 * t), cols=FEU if t >= 0.5 else {})

        def frapper(t):                                 # the horns swung down and forwards
            deg = {0.0: 26, 0.25: 30, 0.5: 22, 0.75: 10, 1.0: 2}[t]
            add = []
            if t <= 0.5:
                add = etincelles(COMETE[1], (91, 42), 3 + 4 * t, 7) + braises([(98, 36), (97, 48), (100, 42)]) + [nuage(92, GROUND, 3)]
            return dict(dx=3 if t <= 0.5 else 1, tilt=2 if t <= 0.25 else 0, moves=tete(deg) + pattes(-14, 10), add=add, cols=FEU if t <= 0.25 else {})

        def armer_ruee(t):                              # head down, a hoof pawing, the meteors kindled
            paw = -28 if t in (0.25, 0.75) else 6
            add = [nuage(62, GROUND, 3), nuage(56, GROUND - 1, 2)] if t in (0.5, 1.0) else []
            return dict(tilt=3 * t, moves=tete(16 * t) + [("avant", turn(HANCHES["avant"], paw))], cols=FEU if t >= 0.5 else {}, add=add)

        def ruee(t):                                    # the charge, and the stones the sky sends back
            fast = t <= 0.5
            trail = [Tm(1, REGOLITHE[1], [(26, 48), (12, 48)], "vitesse"), Tm(1, REGOLITHE[2], [(24, 56), (8, 56)], "vitesse"),
                     Tm(1, REGOLITHE[1], [(28, 64), (16, 64)], "vitesse")] if fast else []
            sky = meteore(round(34 + 20 * t), round(15 + 12 * t)) + meteore(round(84 + 12 * t), round(10 + 14 * t), 2, 6) if t < 1 else []
            sky += [nuage(36, GROUND, 4), nuage(48, GROUND - 1, 3)] if t <= 0.25 else []
            a = (-24, 20, -24, 14, 0)[int(t * 4)]
            return dict(dx=5 if fast else 2 if t < 1 else 0, tilt=4 if fast else 2, moves=tete(18 if fast else 10) + pattes(a, -a),
                        add=trail + sky, cols=FEU if t < 1 else {})

        def armer_cratere(t):                           # reared on the hind legs, the forelegs folded
            add = [nuage(38, GROUND, 3), nuage(50, GROUND, 2)] if t >= 0.75 else []
            return dict(tilt=-20 * t, center=(44, GROUND), moves=tete(-10 * t) + [("avant", turn(HANCHES["avant"], 60 * t)),
                        ("avant loin", turn(HANCHES["avant loin"], 50 * t))], cols=FEU if t >= 0.5 else {}, add=add)

        def cratere(t):                                 # down on the forelegs: the ground opens
            add = []
            if t < 1:
                w = 10 + 8 * t
                add += [Pm(SOMBRE, [(68 - w, GROUND), (66 - w // 2, GROUND - 3), (70 + w // 2, GROUND - 3), (72 + w, GROUND)], "cratère"),
                        Tm(1, COMETE[2], [(66 - w // 2, GROUND - 3), (70 + w // 2, GROUND - 3)], "cratère : feu")]
            if t <= 0.5:
                h = 8 + 14 * t
                add += [eclat(REGOLITHE[3], (round(54 - 8 * t), round(GROUND - h)), 0, 3), eclat(SOMBRE, (round(84 + 8 * t), round(GROUND - h - 2)), 0.5, 3),
                        eclat(REGOLITHE[2], (round(62 - 4 * t), round(GROUND - h - 8)), -0.4), eclat(REGOLITHE[3], (round(78 + 4 * t), round(GROUND - h - 10)), 0.3),
                        nuage(50, GROUND, 4), nuage(88, GROUND, 4)] + braises([(70, GROUND - 6), (64, GROUND - 9), (76, GROUND - 10)])
            if 0.25 <= t <= 0.75:
                add += meteore(round(30 + 12 * t), round(10 + 8 * t), 2, 6)
            return dict(dy=1 if t <= 0.25 else 0, tilt=3 if t == 0 else 0, moves=tete(14 if t <= 0.5 else 6), add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("ruee", armer_ruee, ruee, "fire"), ("cratere", armer_cratere, cratere, "fire")],
                          repos=lambda k: dict(moves=tete((0, 0, -2, -2, 0, 0)[k])),
                          cri=lambda k: dict(moves=tete(-22 if 1 <= k <= 4 else 0), cols=FEU if 1 <= k <= 4 else {}))


emit(BoucMeteore, __name__)
