"""Outremonde, les Galeries de poussière (champion 3) : La Scutigère (136x76, box 64x28), un mille-pattes de cendre aux pattes
immenses, vu de profil : un corps bas et long de plaques grises (une raie de poussière sur le dos, les segments marqués, le
ventre sombre), le cœur de lueur au flanc, une tête ronde aux gros yeux d'encre, deux crochets à venin sous la bouche, deux
antennes plus longues que le corps vers l'avant, deux pattes-fouets vers l'arrière, et sept paires de pattes en arceaux hauts,
annelées de poussière, plus longues vers la queue. Elle mord (attack), se ramasse et court sur Nova (ruee), crache son venin
pâle en gerbe (venin) et balaie la salle de ses pattes (fouet). Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

GROUND = 76
ANCRES = [40, 48, 56, 64, 72, 80, 88]


def _patte(i, loin):
    """Une patte en arceau : sa hanche sur le flanc, son genou haut, son pied au sol (vers l'arrière pour les premières)."""
    ax = ANCRES[i] + (4 if loin else 0)
    ay = 57 if loin else 61
    if i < 3:
        knee, foot = (ax - 5, 40 if loin else 42), (ax - 16 - 3 * (3 - i), GROUND - (3 if loin else 1))
    else:
        knee, foot = (ax + 4, 40 if loin else 42), (ax + 10 + 2 * i, GROUND - (3 if loin else 1))
    band = (knee[0] + (foot[0] - knee[0]) * 0.55, knee[1] + (foot[1] - knee[1]) * 0.55)
    tag = "patte %d : %s" % (i, "loin" if loin else "près")
    if loin:
        return [Tm(1, ASH[3], [(ax, ay), knee], tag), Tm(1, ASH[2], [knee, foot], tag)], (ax, ay), foot
    return [Tm(2, ASH[1], [(ax, ay), knee], tag), Tm(1, DUST[1], [knee, foot], tag),
            Tm(1, DUST[3], [band, (band[0] + (foot[0] - knee[0]) * 0.12, band[1] + (foot[1] - knee[1]) * 0.12)], tag),
            Em(DUST[0], knee[0], knee[1], knee[0], knee[1], tag)], (ax, ay), foot


LOIN, PRES = [], []
BOUTS = {}
for _i in range(7):
    _m, _a, _f = _patte(_i, True)
    LOIN += _m
    BOUTS[(_i, "loin")] = (_a, _f)
    _m, _a, _f = _patte(_i, False)
    PRES += _m
    BOUTS[(_i, "près")] = (_a, _f)

COEUR_DESSIN = """
E #34345a 61,54 68,60 [logement du coeur]
E #c8d0ff 62,55 67,59 [coeur]
E #eef0ff 63,56 63,56 [point blanc]
"""

CORPS_DESSIN = """
T1 #433e4c 37,60 22,56 8,62 4,68 [fouet : loin]
P #625c6a 34,60 40,54 52,50 66,49 80,50 90,52 90,62 70,65 50,65 38,63 [corps]
P #433e4c 36,62 50,61 70,61 90,59 90,62 70,65 50,65 38,63 [corps : ventre]
T1 #2c2834 44,54 44,61 [corps : segment]
T1 #2c2834 52,51 52,61 [corps : segment]
T1 #2c2834 59,50 59,61 [corps : segment]
T1 #2c2834 71,50 71,61 [corps : segment]
T1 #2c2834 79,51 79,61 [corps : segment]
T1 #9c8c78 38,56 46,52 58,50 72,50 86,52 [corps : raie]
T1 #8a8490 40,57 43,56 [corps : reflet]
T1 #8a8490 46,55 50,54 [corps : reflet]
T1 #8a8490 54,54 58,54 [corps : reflet]
T1 #8a8490 72,54 76,54 [corps : reflet]
T1 #8a8490 80,55 84,55 [corps : reflet]
T1 #7a6c5c 36,59 24,50 10,52 4,58 [fouet : près]
T1 #433e4c 94,52 102,40 109,34 114,33 [antenne : loin]
E #625c6a 85,49 99,63 [tête]
E #433e4c 86,57 98,62 [tête : joue]
E #8a8490 88,51 93,54 [tête : reflet]
E #1a1820 92,52 98,57 [tête : oeil]
E #8e96d8 96,53 96,53 [tête : lustre]
E #eef0ff 97,53 97,53 [tête : point]
P #2c2834 93,61 100,62 103,66 99,65 94,63 [crochet]
T1 #e6dccb 102,65 103,66 [crochet : pointe]
T1 #8a8490 96,52 106,42 113,37 118,39 [antenne : près]
"""

TETE = (88, 58)
TETE_SEL = ("tête", "crochet", "antenne")


def lever(deg):
    """La tête et ses antennes relevées de `deg` (négatif : vers le haut)."""
    return [(TETE_SEL, turn(TETE, deg))]


def pattes(lift):
    """Chaque patte i (des deux côtés) : son pied déplacé de lift(i) = (dx, dy)."""
    out = []
    for i in range(7):
        dx, dy = lift(i)
        if dx or dy:
            a, f = BOUTS[(i, "près")]
            out.append(("patte %d" % i, along(a, f, dx, dy)))
    return out


class Scutigere(Galerienne):
    ID = "scutigere"
    W, H = 136, 76
    SHIFT = (4, 0)                  # le dessin poussé de 4 vers la droite : place pour les antennes et la gerbe
    BOX = (36, 48, 100, 76)         # x 36..100, y 48..76 (déjà poussée) : pivot [68, 76]
    MARKS = LOIN + lis(CORPS_DESSIN) + PRES + lis(COEUR_DESSIN)
    CORPS = ("corps", "logement du coeur", "coeur", "point blanc", "tête", "crochet", "antenne", "fouet")

    def rangees(self):
        def marche(k):
            lift = pattes(lambda i: (2, -3) if (i + k) % 3 == 0 else (-1, 0) if (i + k) % 3 == 1 else (0, 0))
            dust = [poussiere(DUST[2], [(20 + 6 * (k % 3), GROUND - 1)])] if k % 2 else []
            return dict(dy=(0, -1, 0, 0, -1, 0)[k], moves=lift + lever((-2, 0, 2, -2, 0, 2)[k]), add=dust)

        def armer(t):
            return dict(dx=round(-2 * t), moves=lever(-18 * t) + [("crochet", turn((94, 62), -20 * t))] + pattes(lambda i: (0, -2 * t) if i >= 5 else (0, 0)))

        def frapper(t):
            deg = {0.0: 10, 0.25: 14, 0.5: 12, 0.75: 6, 1.0: 0}[t]
            add = [Tm(1, SILK[1], [(104, 56), (110, 62), (108, 70)], "morsure", bare=True),
                   Tm(1, SILK[2], [(108, 54), (115, 61), (113, 70)], "morsure", bare=True)] if t in (0.25, 0.5) else []
            return dict(dx=4 if t <= 0.5 else 2 if t == 0.75 else 0, moves=lever(deg) + [("crochet", turn((94, 62), 12 if t <= 0.5 else 0))], add=add)

        def armer_ruee(t):
            return dict(dx=round(-3 * t), moves=[("*", scale((64, GROUND), 1 - 0.06 * t, 1 - 0.12 * t))] + lever(-6 * t)
                        + pattes(lambda i: (-3 * t, 0) if i >= 3 else (3 * t, 0)),
                        add=[poussiere(DUST[2], [(22, GROUND - 1), (30, GROUND - 2)])] if t >= 0.75 else [])

        def ruee(t):
            tr = 1 - t
            lift = pattes(lambda i: (4 * tr if i % 2 else -3 * tr, -3 * tr if i % 2 else 0))
            add = []
            if t < 0.75:
                add = (nuage(DUST[1], (18, 70), 5 + 3 * t) + nuage(DUST[2], (30, 72), 3 + 2 * t)
                       + [Tm(1, SILK[2], [(8, 50), (24, 50)], "vitesse", bare=True), Tm(1, SILK[2], [(4, 58), (22, 58)], "vitesse", bare=True),
                          Tm(1, DUST[1], [(10, 44), (26, 44)], "vitesse", bare=True)])
            return dict(dx=round(4 * tr), dy=-round(3 * tr) if t <= 0.25 else 0, tilt=2 * tr,
                        moves=[("*", scale((64, GROUND), 1 + 0.06 * tr, 1 - 0.04 * tr))] + lever(4 * tr) + lift, add=add)

        def armer_venin(t):
            cols = {"crochet": GLOW[3], "crochet : pointe": GLOW[1]} if t >= 0.5 else {}
            add = [Em(GLOW[2], 101, 66, 102, 67, "goutte")] if t >= 0.75 else []
            return dict(dx=round(-2 * t), moves=lever(-24 * t) + [("crochet", turn((94, 62), -24 * t))], cols=cols, add=add)

        def venin(t):
            add = []
            if t < 1:
                o = (102, 56)
                for k, ang in enumerate((-50, -30, -10, 10, 30)):
                    a = math.radians(ang)
                    r = 5 + 18 * t + 3 * (k % 2)
                    x, y = o[0] + r * math.cos(a), o[1] + r * math.sin(a)
                    add.append(Em(GLOW[2] if k % 2 else SILK[0], round(x) - 1, round(y) - 1, round(x) + 1, round(y) + 1, "venin"))
                    if t < 0.75:
                        add.append(Tm(1, GLOW[3], [(round(x) - 4 * math.cos(a), round(y) - 4 * math.sin(a)), (round(x), round(y))], "venin : traînée", bare=True))
            return dict(moves=lever({0.0: -16, 0.25: -12, 0.5: -8, 0.75: -4, 1.0: 0}[t]) + [("crochet", turn((94, 62), 14 * (1 - t)))],
                        cols={"crochet : pointe": GLOW[1]} if t < 0.5 else {}, add=add)

        def armer_fouet(t):
            return dict(dx=round(-2 * t), tilt=-3 * t, moves=lever(-10 * t) + pattes(lambda i: (-6 * t, -14 * t) if i >= 4 else (0, 0)))

        def fouet(t):
            sw = {0.0: 1.0, 0.25: 0.7, 0.5: 0.3, 0.75: 0.0, 1.0: 0.0}[t]
            lift = pattes(lambda i: (14 * sw, -6 * sw) if i >= 4 else (4 * sw, -2 * sw) if i >= 2 else (0, 0))
            add = []
            if t <= 0.5:
                add = [Tm(1, SILK[1], [(100, 40), (114, 50), (120, 66), (118, 74)], "balayage", bare=True),
                       Tm(1, SILK[2], [(94, 36), (110, 44), (122, 58)], "balayage", bare=True)] + nuage(DUST[1], (112, 72), 4 + 3 * t)
            return dict(tilt=2 * sw, dx=round(1 * sw), moves=lever(6 * sw) + lift, add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("ruee", armer_ruee, ruee, "fire"),
                                   ("venin", armer_venin, venin, "fire"), ("fouet", armer_fouet, fouet, "fire")],
                          repos=lambda k: dict(moves=[("antenne", turn((96, 52), (0, -2, -4, -2, 0, 2)[k]))]),
                          cri=lambda k: dict(moves=lever(-20 if 1 <= k <= 4 else 0) + [("crochet", turn((94, 62), -20 if 1 <= k <= 4 else 0))]))


emit(Scutigere, __name__)
