"""Outremonde, les Galeries de poussière (seigneur 2) : La Lampyre-Mère (112x80, box 48x40), la reine des vers luisants,
qui vole. Un corps de coléoptère couché : les élytres de suie liserées de poussière, entrouvertes, deux ailes de soie
levées derrière, le bouclier fauve du corselet et sa tache noire au-dessus d'une petite tête aux grands yeux d'encre, deux
antennes à articles, six pattes pendantes ; au bout de l'abdomen, la lanterne de lueur froide, segment par segment, où bat
le cœur. Elle frôle Nova d'un piqué glacé (attack), plie sa lanterne sous elle et balaie la salle de son rayon (rayon),
lâche ses grains de lueur en gerbe (lueur), ouvre grand ses ailes et appelle ses filles, qui s'allument autour d'elle
(appel). Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
P #b8b0a4 54,34 44,24 34,17 27,17 26,21 33,28 46,35 [aile : loin]
T1 #8a8490 50,32 40,23 [aile : loin, nervure]
T1 #433e4c 56,50 54,56 51,61 [patte : loin]
T1 #433e4c 62,50 63,56 61,62 [patte : loin]
T1 #433e4c 68,48 72,53 73,59 [patte : loin]
P #433e4c 56,43 46,41 38,42 33,45 31,49 33,54 39,58 48,58 56,54 60,48 [abdomen]
P #8e96d8 47,46 38,45 34,48 33,52 36,56 41,58 48,57 [abdomen : lanterne]
E #c8d0ff 35,47 45,56 [abdomen : lueur]
T1 #5a5c8c 40,45 39,57 [abdomen : segment]
T1 #5a5c8c 46,46 46,57 [abdomen : segment]
T1 #2c2834 50,56 57,53 [abdomen : ombre]
T1 #625c6a 48,43 56,44 [abdomen : reflet]
E #34345a 36,48 42,54 [logement du coeur]
E #c8d0ff 37,49 41,53 [coeur]
E #eef0ff 38,50 38,50 [point blanc]
P #625c6a 44,43 48,37 55,33 62,31 68,32 71,38 69,45 60,48 50,48 [élytre]
P #433e4c 45,45 50,48 60,48 69,45 70,41 58,44 48,44 [élytre : ombre]
T1 #2c2834 49,45 68,41 [élytre : suture]
T1 #c4b49a 49,39 56,35 63,33 68,34 [élytre : liseré]
T1 #8a8490 52,41 60,37 66,37 [élytre : reflet]
T1 #9c8c78 55,43 58,42 [élytre : poussière]
T1 #9c8c78 61,44 63,43 [élytre : poussière]
P #ddd6ca 58,33 50,22 42,13 36,12 36,17 42,25 51,33 [aile : près]
T1 #b8b0a4 56,32 46,20 39,14 [aile : près, nervure]
T1 #b8b0a4 53,33 44,26 38,19 [aile : près, nervure]
T1 #f6f2ea 50,23 44,16 [aile : près, reflet]
T2 #625c6a 60,48 58,55 54,62 [patte : près]
T2 #625c6a 66,47 68,54 66,62 [patte : près]
T1 #433e4c 54,62 52,63 [patte : près, griffe]
T1 #433e4c 66,62 64,63 [patte : près, griffe]
E #433e4c 73,40 86,51 [tête]
T1 #625c6a 76,49 82,50 [tête : reflet bas]
E #1a1820 77,41 84,48 [tête : oeil]
E #eef0ff 80,42 81,43 [tête : reflet]
T1 #2c2834 83,50 87,52 [tête : mandibule]
T2 #625c6a 72,46 76,52 80,58 [patte : avant]
P #b08e6e 66,31 72,29 78,31 81,36 80,41 74,43 67,42 [bouclier]
P #86664e 67,42 74,43 80,41 80,38 73,40 67,39 [bouclier : ombre]
P #2c2834 69,33 73,32 74,36 71,38 [bouclier : tache]
T1 #d8c0a0 69,31 76,31 79,34 [bouclier : reflet]
T1 #8a8490 77,35 83,28 86,24 90,21 [antenne : loin]
T1 #8a8490 79,37 86,32 92,29 96,28 [antenne : près]
T1 #c4b49a 86,24 86,24 [antenne : article]
T1 #c4b49a 92,29 92,29 [antenne : article]
"""

ABDO = ("abdomen", "logement du coeur", "coeur", "point blanc")
JOINT = (52, 46)
AILES = (56, 34)
LANT = (38, 52)                      # la lanterne au repos


def ailes(deg, loin=None):
    return [("aile : près", turn(AILES, deg)), ("aile : loin", turn(AILES, deg if loin is None else loin))]


def lanterne(deg):
    return [(ABDO, turn(JOINT, deg))]


def ou(deg):
    """Où est la lanterne quand l'abdomen a tourné de `deg`."""
    return turn(JOINT, deg)(LANT)


def grains(c, r, n, col=GLOW[0], a0=-40.0, a1=40.0):
    out = []
    for i in range(n):
        a = math.radians(a0 + (a1 - a0) * i / max(1, n - 1))
        x, y = c[0] + r * math.cos(a), c[1] + r * math.sin(a)
        out.append(Em(col, x - 1, y - 1, x + 1, y + 1, "grain"))
    return out


class LampyreMere(Galerienne):
    ID = "lampyre_mere"
    W, H = 112, 80
    BOX = (32, 24, 80, 64)          # x 32..80, y 24..64 : pivot [56, 64]
    MARKS = lis(DESSIN)
    VOL = True
    SOL = 64
    CORPS = "*"

    def rangees(self):
        def repos(k):
            return dict(moves=ailes((0, -8, -14, -8, 0, 6)[k]), cols={"abdomen : lueur": GLOW[0]} if k in (2, 3) else {})

        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], tilt=2, moves=ailes((-24, -8, 10, 22, 8, -12)[k], (-16, -2, 12, 18, 4, -10)[k]))

        def armer(t):
            return dict(tilt=-8 * t, dx=-3 * t, moves=ailes(-26 * t) + lanterne(6 * t))

        def frapper(t):
            tr = [Tm(1, GLOW[1], [(30, 44), (14, 40)], "traînée", bare=True), Tm(1, GLOW[2], [(32, 54), (18, 52)], "traînée", bare=True),
                  Tm(1, SILK[1], [(38, 28), (24, 24)], "traînée", bare=True)] if t < 0.75 else []
            return dict(tilt={0.0: 16, 0.25: 18, 0.5: 14, 0.75: 6, 1.0: 0}[t], dx=round(4 * (1 - t)), moves=ailes(26), add=tr)

        def armer_rayon(t):
            lx, ly = ou(-70 * t)
            glow = [Em(GLOW[2], lx - 4 * t - 2, ly - 4 * t - 2, lx + 4 * t + 2, ly + 4 * t + 2, "éclat", bare=True)] if t >= 0.5 else []
            return dict(tilt=-4 * t, moves=ailes(-18 * t) + lanterne(-70 * t), under=glow,
                        cols={"abdomen : lueur": GLOW[0], "abdomen : lanterne": GLOW[1]} if t >= 0.75 else {})

        def rayon(t):
            deg = -70
            lx, ly = ou(deg)
            a = math.radians({0.0: -14, 0.25: -4, 0.5: 6, 0.75: 14, 1.0: 14}[t])
            end = (lx + 80 * math.cos(a), ly + 80 * math.sin(a))
            mid = (lx + 20 * math.cos(a), ly + 20 * math.sin(a))
            beam = [Em(GLOW[2], lx - 5, ly - 5, lx + 5, ly + 5, "éclat", bare=True), Tm(5, GLOW[2], [(lx, ly), end], "rayon", bare=True),
                    Tm(3, GLOW[1], [(lx, ly), end], "rayon", bare=True), Tm(1, GLOW[0], [(lx, ly), end], "rayon : coeur", bare=True),
                    Em(GLOW[0], lx - 3, ly - 3, lx + 3, ly + 3, "éclat", bare=True)] + grains(mid, 6, 3, GLOW[0], -120, 120)
            return dict(tilt=-4, moves=ailes(-18 if t < 1 else -8) + lanterne(deg if t < 1 else -40),
                        cols={"abdomen : lueur": GLOW[0], "abdomen : lanterne": GLOW[1]}, add=beam if t < 1 else [])

        def armer_lueur(t):
            return dict(tilt=4 * t, moves=ailes(-10 * t) + lanterne(10 * t) + [(ABDO, scale(JOINT, 1 + 0.08 * t))],
                        cols={"abdomen : lueur": GLOW[0]} if t >= 0.5 else {},
                        add=grains((40, 52), 9 + 2 * t, 5, GLOW[1], 100, 260) if t >= 0.75 else [])

        def lueur(t):
            c = (40, 52)
            r = 10 + 30 * t
            gs = grains(c, r, 5, GLOW[0], 150, 250) + grains(c, r - 6, 5, GLOW[1], 150, 250) if t < 1 else []
            return dict(tilt=-4 * (1 - t), moves=ailes(12 * (1 - t)) + lanterne(-6 * (1 - t)), add=gs)

        def armer_appel(t):
            return dict(dy=-2 * t, moves=ailes(-40 * t, -30 * t), cols={"abdomen : lueur": GLOW[0]} if t >= 0.5 else {},
                        add=[anneau((40, 52), 6 + 6 * t, GLOW[2], 14, "appel")] if t >= 0.5 else [])

        def appel(t):
            c = (56, 44)
            filles = []
            if t < 1:
                for (x, y), k in zip(((30, 30), (86, 34), (24, 60), (88, 62), (56, 18)), range(5)):
                    if k <= 1 + 4 * t:
                        filles += [Em(GLOW[2], x - 3, y - 3, x + 3, y + 3, "fille", bare=True), Em(GLOW[0], x - 1, y - 1, x + 1, y + 1, "fille")]
            ring = [anneau(c, min(30, 14 + 18 * t), GLOW[1], 22, "appel")] if t < 0.75 else []
            return dict(dy=-2 * (1 - t), moves=ailes(-40 * (1 - t), -30 * (1 - t)), add=ring + filles,
                        cols={"abdomen : lueur": GLOW[0], "abdomen : lanterne": GLOW[1]} if t < 0.75 else {})

        return self.rangs(marche, [("", armer, frapper, "hit"), ("rayon", armer_rayon, rayon, "fire"),
                                   ("lueur", armer_lueur, lueur, "fire"), ("appel", armer_appel, appel, "fire")],
                          repos=repos, cri=lambda k: dict(moves=ailes(-30 if 1 <= k <= 4 else 0)))


emit(LampyreMere, __name__)
