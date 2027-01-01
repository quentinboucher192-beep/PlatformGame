"""Outremonde, l'Archipel des lunes (seconde vague, boss) : la Mante d'éclipse (108x100, box 36x48), l'ombre d'une lune
sur une autre. Un corps de nuit dressé, l'abdomen long recourbé vers l'arrière, quatre ailes d'ombre veinées d'opale ; la
tête est une éclipse, un disque noir cerclé de la couronne d'or du soleil, deux grands yeux d'opale ; ses deux faux ont le
tranchant bordé d'or. Le cœur de comète luit à la base de l'abdomen. Elle fauche, s'efface et reparaît en piqué, fait
tourner ses éclats brûlants. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #1f3140 56,54 30,34 25,35 30,43 52,59 [aile loin : haut]
P #1f3140 54,58 30,53 27,57 50,63 [aile loin : bas]
P #30495a 58,52 35,28 28,27 29,33 52,58 [aile : haut]
T1 #57aeb4 56,52 33,30 [aile : nervure]
T1 #367a88 54,55 36,36 [aile : nervure]
T1 #b8642a 35,28 28,27 29,33 [aile : liseré]
P #30495a 55,58 31,59 28,63 52,64 [aile : bas]
T1 #367a88 53,60 33,61 [aile : nervure bas]
T1 #121d28 55,62 48,72 48,84 [patte : arrière loin]
T1 #121d28 59,60 64,70 65,84 [patte : milieu loin]
P #30495a 56,56 50,59 42,66 35,75 37,82 44,80 52,73 58,65 61,58 [abdomen]
T1 #5e7f8f 54,59 43,68 [abdomen : reflet]
T1 #1f3140 44,70 49,76 [abdomen : anneau]
T1 #1f3140 39,74 43,79 [abdomen : anneau]
E #121d28 47,61 55,69 [logement du coeur]
E #7fe8ff 48,62 54,68 [coeur]
E #e8fdff 50,63 50,63 [point blanc]
T1 #30495a 56,60 50,70 52,84 [patte : arrière]
T1 #30495a 60,60 68,70 70,84 [patte : milieu]
T1 #5e7f8f 51,72 52,82 [patte : reflet]
P #456575 55,59 57,49 60,41 65,40 64,49 61,60 [thorax]
T1 #5e7f8f 61,42 58,52 [thorax : reflet]
T1 #1f3140 56,57 61,57 [thorax : ombre]
P #1f3140 60,44 72,40 74,44 62,50 [bras loin : cuisse]
P #1f3140 72,41 77,44 75,58 71,62 71,50 [bras loin : faux]
T1 #b8642a 76,45 74,57 71,61 [bras loin : tranchant]
T1 #ffd27a 60,31 58,27 [tête : rayon]
T1 #ffd27a 73,31 76,27 [tête : rayon]
T1 #ffd27a 67,27 67,24 [tête : rayon]
T1 #ffd27a 74,38 78,38 [tête : rayon]
T1 #5e7f8f 63,30 58,18 54,16 [tête : antenne]
T1 #5e7f8f 68,29 72,18 76,15 [tête : antenne]
E #ffd27a 59,28 75,42 [tête : couronne]
E #121d28 60,29 74,41 [tête]
T1 #30495a 62,32 66,30 [tête : reflet]
E #e4fbf6 66,32 71,37 [tête : oeil]
E #86d8d2 68,34 70,36 [tête : pupille]
P #30495a 66,39 72,41 69,46 65,42 [tête : mandibule]
P #456575 61,45 75,39 78,42 64,51 [bras : cuisse]
T1 #5e7f8f 63,46 74,41 [bras : reflet]
P #456575 75,40 80,43 78,59 73,64 74,50 [bras : faux]
T1 #ffd27a 79,44 77,58 73,63 [bras : tranchant]
T1 #fff4d6 79,46 78,51 [bras : éclat]
E #121d28 76,47 76,47 [bras : épine]
E #121d28 75,53 75,53 [bras : épine]
"""

EPAULE = (62, 47)
AILE = (55, 50)
TETE = (66, 44)
MID = (58, 58)
OR = {"bras : tranchant": COMETE[0], "bras loin : tranchant": COMETE[1], "tête : couronne": COMETE[0], "tête : rayon": COMETE[0]}


OMBRE = {s: NUIT[4] for s in ("aile", "aile loin", "abdomen", "thorax", "patte", "bras", "bras loin", "tête")}


def bras(deg, faux=0):
    """The raptorial legs turned by `deg` round the shoulder, the blade folded by `faux` round the elbow."""
    coude = turn(EPAULE, deg)((76, 41))
    return [(("bras", "bras loin"), turn(EPAULE, deg)), (("bras : faux", "bras : tranchant", "bras : éclat", "bras : épine", "bras loin : faux", "bras loin : tranchant"), turn(coude, faux))]


def ailes(deg):
    return [(("aile : haut", "aile : nervure", "aile : liseré", "aile loin : haut"), turn(AILE, deg)), (("aile : bas", "aile : nervure bas", "aile loin : bas"), turn(AILE, -deg * 0.6))]


def eclats(r, ang, n=6, col=COMETE[1]):
    """Burning shards round the body: `n` of them on a spiral of radius `r`, turned by `ang` degrees."""
    out = []
    for i in range(n):
        a = math.radians(ang + 360.0 * i / n)
        rr = r + 2 * (i % 2)
        x, y = MID[0] + rr * math.cos(a), MID[1] + rr * math.sin(a) * 0.9
        tx, ty = x - 6 * math.cos(a + 1.3), y - 6 * math.sin(a + 1.3) * 0.9
        out += [Tm(2, COMETE[3], [(tx, ty), (x, y)], "éclat : traînée"), Em(COMETE[2], x - 2, y - 2, x + 1, y + 1, "éclat"),
                Em(col if i % 2 else COMETE[0], x - 1, y - 1, x, y, "éclat : feu")]
    return out


class ManteEclipse(Lunaire):
    ID = "mante_eclipse"
    W, H = 108, 100
    BOX = (40, 36, 76, 84)          # x 40..76, y 36..84 : pivot [58, 84]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = ("thorax", "tête", "bras", "bras loin", "abdomen", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], moves=ailes((-24, -10, 10, 20, 6, -12)[k]) + bras((0, 2, 4, 2, 0, -2)[k]))

        def armer(t):                                   # the scythes raised high, their edges lit
            return dict(dx=-round(2 * t), tilt=-4 * t, moves=bras(-22 * t, -95 * t) + ailes(-16 * t), cols=OR if t >= 0.5 else {})

        def frapper(t):                                 # swept down through an arc of gold
            deg = {0.0: 30, 0.25: 44, 0.5: 40, 0.75: 20, 1.0: 6}[t]
            add = []
            if t <= 0.5:
                arc = [(EPAULE[0] + 30 * math.cos(math.radians(a)), EPAULE[1] + 30 * math.sin(math.radians(a))) for a in range(-50, 70, 15)]
                add = [Tm(2, COMETE[1], arc, "fauche"), Tm(1, COMETE[0], [(x - 2, y) for x, y in arc[1:-1]], "fauche : clair")]
            return dict(dx=3 if t <= 0.5 else 1, tilt=4 if t <= 0.25 else 0, moves=bras(deg, 10) + ailes(14), add=add, cols=OR if t <= 0.25 else {})

        def armer_eclipse(t):                           # the corona swells, the body goes dark like a moon eclipsed
            ring = [anneau((67, 35), 9 + 3 * t, COMETE[1], 20, "couronne")] if t >= 0.5 else []
            cols = dict(OMBRE if t >= 0.5 else {}, **OR)
            return dict(moves=ailes(-20 * t) + bras(-20 * t, -50 * t) + [("*", scale(MID, 1 - 0.2 * t))], cols=cols, add=ring)

        def eclipse(t):                                 # gone into the shadow, then out again behind you, in a dive
            if t == 0:
                return dict(moves=[("*", scale(MID, 0.45))], cols=dict(OMBRE, **OR), add=[anneau((58, 52), 12, COMETE[0], 22, "couronne"),
                            anneau((58, 52), 16, COMETE[2], 24, "couronne")])
            trail = [Tm(1, NUIT[0], [(40, 30), (26, 18)], "sillage"), Tm(1, COMETE[2], [(48, 26), (36, 14)], "sillage"),
                     Tm(1, NUIT[1], [(36, 40), (24, 30)], "sillage")] if t <= 0.5 else []
            return dict(tilt={0.25: 34, 0.5: 30, 0.75: 14, 1.0: 0}[t], center=MID, dx=3 if t <= 0.5 else 0, moves=ailes(22) + bras(-30, -40),
                        add=trail, cols=dict(OMBRE, **OR) if t == 0.25 else OR if t <= 0.5 else {})

        def armer_spirale(t):                           # the scythes crossed before her, the shards gathering
            return dict(moves=bras(-30 * t, -60 * t) + ailes(-12 * t), add=eclats(28 - 8 * t, 90 * t) if t >= 0.5 else [], cols=OR if t >= 0.75 else {})

        def spirale(t):                                 # flung out, turning and burning
            add = eclats(24 + 16 * t, 60 + 100 * t, 8) if t < 1 else []
            return dict(moves=bras(20 - 20 * t, 10) + ailes(18 if t <= 0.5 else 0), add=add, cols=OR if t <= 0.25 else {})

        return self.rangs(marche, [("", armer, frapper, "hit"), ("eclipse", armer_eclipse, eclipse, "fire"), ("spirale", armer_spirale, spirale, "fire")],
                          repos=lambda k: dict(moves=ailes((0, -8, -14, -8, 0, 6)[k])),
                          cri=lambda k: dict(moves=bras(-50 if 1 <= k <= 4 else 0, -30 if 1 <= k <= 4 else 0) + ailes(-20 if 1 <= k <= 4 else 0),
                                             cols=OR if 1 <= k <= 4 else {}))


emit(ManteEclipse, __name__)
