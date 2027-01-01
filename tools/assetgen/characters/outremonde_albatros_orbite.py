"""Outremonde, l'Archipel des lunes (seconde vague, boss) : l'Albatros d'orbite (128x104, box 56x36), un albatros d'opale
qui fait le tour des lunes sans jamais se poser. Un corps fuselé d'opale claire, une tête ronde au sourcil sombre, un long
bec crochu couleur de comète ; deux ailes immenses et étroites d'opale profonde aux rémiges de nuit ; deux petites lunes
cratérisées lui tournent autour sur une orbite couchée. Le cœur de comète luit sur son poitrail. Il pique du bec, pique
droit sur toi en lâchant une volée de plumes d'opale, et d'un coup d'ailes lance ses lunes et te rejette. Kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #367a88 60,60 52,46 44,34 38,30 36,32 42,42 50,56 54,62 [aile loin]
P #1f3140 44,34 38,30 36,32 40,38 [aile loin : rémiges]
T1 #57aeb4 58,58 46,38 [aile loin : bord]
P #86d8d2 44,64 32,61 28,64 31,68 44,69 [queue]
T1 #57aeb4 32,64 42,65 [queue : plume]
T1 #57aeb4 34,67 42,68 [queue : plume]
T2 #f0a04a 50,70 44,73 [patte]
P #b8eee6 42,64 50,59 62,57 74,57 82,59 86,63 82,67 70,70 54,70 44,69 [corps]
T1 #e4fbf6 52,59 76,58 [corps : reflet]
P #86d8d2 48,69 62,70 72,69 80,67 70,67 56,68 [corps : ventre]
T1 #86d8d2 56,64 64,65 [corps : plume]
T1 #86d8d2 66,62 72,63 [corps : plume]
E #1f3140 70,60 78,68 [logement du coeur]
E #7fe8ff 71,61 77,67 [coeur]
E #e8fdff 73,62 73,62 [point blanc]
E #e4fbf6 76,52 89,64 [tête]
T1 #b8eee6 78,62 86,63 [tête : joue]
T1 #57aeb4 81,55 86,55 [tête : sourcil]
E #0c1218 82,56 84,58 [tête : oeil]
E #e8fdff 83,56 83,56 [tête : lueur]
P #f0a04a 87,62 96,62 95,65 88,65 [tête : bec bas]
P #ffd27a 86,57 97,59 100,61 97,62 86,63 [tête : bec]
E #b8642a 97,59 101,63 [tête : crochet]
T1 #b8642a 88,62 96,62 [tête : fente]
T1 #fff4d6 88,58 95,59 [tête : bec reflet]
T1 #b8642a 89,58 92,58 [tête : narine]
P #57aeb4 58,60 66,58 61,48 52,36 40,24 32,19 29,21 36,31 46,46 [aile]
P #121d28 40,24 32,19 29,21 33,27 38,30 [aile : rémiges]
T1 #86d8d2 65,58 52,38 41,26 [aile : bord]
T1 #367a88 57,56 45,41 [aile : plume]
T1 #367a88 53,58 41,44 [aile : plume]
T1 #367a88 60,52 50,40 [aile : plume]
T1 #367a88 48,36 40,26 [aile : plume]
E #ddd8c4 16,64 26,74 [lune : une]
E #958e7a 19,67 21,69 [lune : une, cratère]
T1 #f6f3e6 19,66 22,66 [lune : une, reflet]
E #bdb6a0 100,56 106,62 [lune : deux]
E #6a6456 103,58 104,59 [lune : deux, cratère]
"""

EPAULE = (62, 59)
OC = (62, 64)                    # the centre of the orbit: rx 44, ry 14
REST = {"une": 160, "deux": 340}
TETE = ("tête",)
LUMIERE = {"aile : bord": OPALE[0], "aile : plume": OPALE[2], "lune : une": REGOLITHE[0], "lune : deux": REGOLITHE[1]}


def _orb(a, k=1.0):
    r = math.radians(a)
    return OC[0] + 44 * k * math.cos(r), OC[1] + 14 * k * math.sin(r)


def lunes(ang, k=1.0):
    """The two moons carried `ang` degrees further along their orbit, its size times `k`."""
    out = []
    for n, a0 in REST.items():
        x0, y0 = _orb(a0)
        x1, y1 = _orb(a0 + ang, k)
        out.append((("lune : " + n, "lune : %s, cratère" % n) + (("lune : une, reflet",) if n == "une" else ()), move(x1 - x0, y1 - y0)))
    return out


def ailes(deg, loin=None):
    """The wings turned by `deg` round the shoulder (negative: the downstroke)."""
    return [("aile", turn(EPAULE, deg)), ("aile loin", turn((60, 60), 0.7 * deg if loin is None else loin))]


def plumes(t, n=5):
    """The opal volley: feathers flung out in a fan ahead and below."""
    out = []
    for i in range(n):
        a = math.radians(-34 + 17 * i)
        d = 14 + 18 * t
        x, y = 92 + d * math.cos(a), 62 + d * math.sin(a) * 0.8
        ex, ey = x - 6 * math.cos(a), y - 6 * math.sin(a)
        out += [Tm(2, OPALE[2], [(ex, ey), (x, y)], "plume"), Tm(1, OPALE[0], [((ex + x) / 2, (ey + y) / 2), (x, y)], "plume : clair")]
    return out


class AlbatrosOrbite(Lunaire):
    ID = "albatros_orbite"
    W, H = 128, 104
    BOX = (36, 44, 92, 80)          # x 36..92, y 44..80 : pivot [64, 80]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = ("corps", "tête", "queue", "logement du coeur", "coeur", "point blanc")

    def rangees(self):
        def marche(k):
            return dict(dy=(0, 1, 2, 1, 0, -1)[k], moves=ailes((0, -24, -54, -70, -40, -12)[k]) + lunes(20 * k))

        def armer(t):                                   # the head drawn back, the beak agape, the wings up
            return dict(dx=-round(2 * t), tilt=-4 * t, moves=[(TETE, move(-4 * t, -1 * t)), ("tête : bec bas", turn((88, 63), 22 * t))] + ailes(14 * t) + lunes(30 * t))

        def frapper(t):                                 # thrown forwards, the beak snapping
            reach = {0.0: 6, 0.25: 7, 0.5: 5, 0.75: 2, 1.0: 0}[t]
            add = etincelles(OPALE[0], (106, 62), 3 + 2 * t, 6) + [Tm(1, OPALE[1], [(104, 56), (110, 52)], "choc"), Tm(1, OPALE[1], [(104, 68), (110, 72)], "choc")] if t <= 0.5 else []
            return dict(dx=3 if t <= 0.5 else 1, tilt=3 if t <= 0.25 else 0, moves=[(TETE, move(reach, 1))] + ailes(-30 if t <= 0.5 else -10) + lunes(40 + 20 * t), add=add)

        def armer_pique(t):                             # up and nose high, the wings half folded, the feathers bristling
            return dict(dy=-round(3 * t), tilt=-10 * t, moves=ailes(20 * t) + [("aile", toward(EPAULE, 0.2 * t))] + lunes(40 * t),
                        cols=LUMIERE if t >= 0.5 else {}, add=plumes(0.0, 5)[::2] if t == 1 else [])

        def pique(t):                                   # straight down on you, the volley ahead of him
            deg = {0.0: 30, 0.25: 34, 0.5: 28, 0.75: 12, 1.0: 0}[t]
            trail = [Tm(1, OPALE[1], [(30, 42), (16, 32)], "sillage"), Tm(1, OPALE[2], [(36, 36), (24, 24)], "sillage"),
                     Tm(1, OPALE[1], [(28, 54), (14, 46)], "sillage")] if t <= 0.5 else []
            return dict(tilt=deg, center=(62, 64), dx=4 if t <= 0.5 else 1, moves=ailes(30 if t <= 0.5 else 0) + [("aile", toward(EPAULE, 0.3 if t <= 0.5 else 0))] + lunes(60 + 30 * t),
                        add=trail + (plumes(t) if t < 1 else []), cols=LUMIERE if t <= 0.25 else {})

        def armer_ailes(t):                             # the wings raised high, the moons drawn close and bright
            return dict(dx=-round(t), moves=ailes(22 * t, 16 * t) + lunes(90 * t, 1 - 0.3 * t), cols=LUMIERE if t >= 0.5 else {})

        def battre(t):                                  # one great stroke: the wind thrown out, the moons flung wide
            deg = {0.0: -70, 0.25: -80, 0.5: -60, 0.75: -30, 1.0: 0}[t]
            add = []
            if t <= 0.5:
                for j, (y, l) in enumerate(((52, 14), (60, 20), (68, 22), (76, 16), (84, 12))):
                    x = 94 + 6 * t + 3 * (j % 2)
                    add += [Tm(2 if j in (1, 2) else 1, OPALE[0] if j == 2 else OPALE[1], [(x, y), (x + l * 0.5, y - 2), (x + l, y)], "vent")]
                add += [Tm(1, OPALE[2], [(40, 84), (52, 90), (66, 90)], "souffle"), Tm(1, OPALE[2], [(30, 80), (40, 88)], "souffle")]
            return dict(dy=-2 if t <= 0.25 else 0, moves=ailes(deg) + lunes(150 + 60 * t, 1.25 - 0.25 * t), add=add, cols=LUMIERE if t <= 0.25 else {})

        return self.rangs(marche, [("", armer, frapper, "hit"), ("pique", armer_pique, pique, "fire"), ("ailes", armer_ailes, battre, "fire")],
                          repos=lambda k: dict(moves=ailes((0, -6, -12, -6, 0, 4)[k]) + lunes(12 * k)),
                          cri=lambda k: dict(moves=ailes(18 if 1 <= k <= 4 else 0) + [("tête : bec bas", turn((88, 63), 26 if 1 <= k <= 4 else 0))]))


emit(AlbatrosOrbite, __name__)
