"""Outremonde, les Galeries de poussière (seigneur 5) : Le Mangelampe (120x80, box 56x44), ce qui a mangé les lampes des
galeries. Une masse voûtée de suie hirsute sur quatre pattes longues et noueuses, des fumerolles qui montent de son dos,
une tête basse toute en gueule : le crâne plat et ses deux petits yeux de lueur, la mâchoire lourde, les crocs pâles,
l'intérieur d'encre et, tout au fond, la lueur des lampes avalées ; le cœur de lueur se voit entre les côtes de suie du
flanc, comme une lampe prise dans une cage. Il happe (attack), ouvre la gueule en grand et aspire Nova vers lui, puis pousse
son cri de nuit (gueule), se cabre et crache ses ombres qui rongent (ombre). Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
T2 #2c2834 42,62 37,69 40,76 [patte : arrière loin]
T2 #2c2834 70,60 75,68 73,76 [patte : avant loin]
P #433e4c 36,48 28,42 22,42 20,46 26,48 32,54 [queue]
T1 #625c6a 24,44 30,45 [queue : reflet]
P #433e4c 34,64 33,54 36,45 42,39 50,35 58,33 66,35 72,39 76,45 76,56 70,63 56,66 44,66 [corps]
P #2c2834 34,64 44,66 56,66 70,63 75,57 64,60 50,61 38,59 [corps : ventre]
P #2c2834 38,42 36,36 41,40 44,34 47,38 51,31 54,36 58,30 60,35 65,31 66,36 71,34 70,39 [corps : crinière]
P #625c6a 42,44 48,39 56,37 64,38 70,42 62,41 54,41 46,45 [corps : dos]
T1 #8a8490 48,40 56,38 63,39 [corps : reflet]
T1 #625c6a 38,52 41,49 [corps : poil]
T1 #625c6a 64,48 68,46 [corps : poil]
T1 #2c2834 40,56 44,54 [corps : poil]
E #1a1820 46,47 58,58 [flanc : cage]
E #34345a 48,49 56,56 [logement du coeur]
E #c8d0ff 49,50 55,55 [coeur]
E #eef0ff 51,51 51,51 [point blanc]
T1 #433e4c 46,52 58,50 [flanc : côte]
T1 #433e4c 46,56 58,54 [flanc : côte]
T1 #5a5c8c 47,48 49,47 [flanc : reflet]
T2 #433e4c 50,34 48,30 50,26 [fumée]
T1 #625c6a 50,26 52,23 51,20 49,18 [fumée]
T2 #433e4c 62,33 64,29 62,26 [fumée]
T1 #625c6a 62,26 61,23 63,21 [fumée]
T1 #8a8490 49,30 49,28 [fumée : reflet]
T3 #433e4c 46,62 42,69 45,76 [patte : arrière]
T1 #625c6a 45,63 42,68 [patte : arrière, reflet]
P #2c2834 42,74 48,74 49,77 41,77 [patte : arrière, pied]
T1 #b8b0a4 48,76 50,77 [patte : arrière, griffe]
P #1a1820 74,47 92,48 94,58 78,60 [gueule]
E #5a5c8c 75,50 81,57 [gueule : fond]
E #8e96d8 76,52 79,55 [gueule : lampe]
P #433e4c 74,56 90,56 96,58 94,62 86,65 76,63 71,59 [mâchoire]
T1 #2c2834 76,62 90,63 [mâchoire : ombre]
T1 #625c6a 78,57 90,57 [mâchoire : reflet]
T1 #ddd6ca 80,56 81,54 82,56 84,54 85,56 87,54 88,56 90,54 91,56 [mâchoire : crocs]
T3 #433e4c 70,59 74,67 72,76 [patte : avant]
T1 #625c6a 71,60 74,66 [patte : avant, reflet]
P #2c2834 69,74 76,74 77,77 68,77 [patte : avant, pied]
T1 #b8b0a4 76,76 78,77 [patte : avant, griffe]
P #433e4c 68,40 78,36 88,38 96,44 97,48 88,50 76,50 70,48 [tête]
P #625c6a 72,40 80,37 88,39 94,44 86,42 78,42 [tête : crâne]
T1 #8a8490 78,38 86,39 [tête : reflet]
T1 #2c2834 74,49 90,50 [tête : ombre]
T1 #ddd6ca 80,50 81,52 82,50 84,53 85,50 87,52 88,50 90,53 92,50 93,52 [tête : crocs]
E #1a1820 81,41 85,45 [tête : orbite]
E #c8d0ff 82,42 84,44 [tête : oeil]
E #1a1820 88,42 91,45 [tête : orbite]
E #c8d0ff 89,43 90,44 [tête : oeil]
"""

GOND = (74, 53)          # la charnière de la mâchoire
COU = (70, 50)
TETE = ("tête", "gueule", "mâchoire")


def ouvre(deg):
    """La gueule ouverte de `deg` degrés : le crâne monte, la mâchoire descend, l'intérieur suit."""
    k = deg / 30.0
    return [("tête", turn(GOND, -deg * 0.45)), ("mâchoire", turn(GOND, deg * 0.55)),
            ("gueule", scale((74, 53), 1 + 0.1 * k, 1 + 0.9 * k))]


def leve(deg):
    return [(TETE, turn(COU, deg))]


def ombres(c, r, n, a0, a1):
    out = []
    for i in range(n):
        a = math.radians(a0 + (a1 - a0) * i / max(1, n - 1))
        x, y = c[0] + r * math.cos(a), c[1] + r * math.sin(a)
        tx, ty = c[0] + (r - 7) * math.cos(a), c[1] + (r - 7) * math.sin(a)
        out += [Tm(1, ASH[2], [(tx, ty), (x, y)], "ombre : traînée", bare=True),
                Em(ASH[2], x - 3, y - 2, x + 3, y + 2, "ombre"), Em(EYE, x - 2, y - 1, x + 1, y + 1, "ombre : coeur"),
                Em(GLOW[3], x + 1, y - 2, x + 2, y - 2, "ombre : reflet")]
    return out


def aspiration(t):
    """Les traînées qui filent vers la gueule, et les poussières qu'elles emportent."""
    out = []
    for i, (y0, col) in enumerate(((34, DUST[1]), (46, GLOW[2]), (58, DUST[2]), (70, GLOW[3]))):
        x0 = 118 - 14 * t - 3 * (i % 2)
        out.append(Tm(1, col, [(x0, y0), (x0 - 10, y0 + (54 - y0) * 0.4), (100, 54 + (y0 - 54) * 0.2)], "aspiration", bare=True))
    out += poussiere(DUST[0], [(round(112 - 20 * t), 40), (round(108 - 16 * t), 64), (round(116 - 18 * t), 52)])
    return out


class Mangelampe(Galerienne):
    ID = "mangelampe"
    W, H = 120, 80
    BOX = (32, 32, 88, 76)          # x 32..88, y 32..76 : pivot [60, 76]
    MARKS = lis(DESSIN)
    CORPS = ("corps", "flanc", "logement du coeur", "coeur", "point blanc", "tête", "gueule", "mâchoire", "fumée")

    def rangees(self):
        def repos(k):
            return dict(moves=ouvre((0, 2, 4, 4, 2, 0)[k]) + [("fumée", move(0, -(0, 1, 2, 2, 1, 0)[k]))])

        def marche(k):
            a, b = ("patte : avant", "patte : arrière loin"), ("patte : arrière", "patte : avant loin")
            lift = (a, b)[k // 3]
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=[(lift, move(1, -2 if k % 3 == 1 else 0))] + leve((-2, 0, 2, 2, 0, -2)[k]),
                        add=[poussiere(DUST[2], [(44 if k < 3 else 72, 75)])] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-3 * t, dx=-2 * t, moves=ouvre(36 * t) + leve(-6 * t))

        def frapper(t):
            o = {0.0: 30, 0.25: 0, 0.5: 0, 0.75: 4, 1.0: 2}[t]
            add = [Tm(1, SILK[1], [(98, 44), (104, 54), (100, 64)], "happe", bare=True),
                   Tm(1, SILK[2], [(102, 46), (108, 54), (104, 62)], "happe", bare=True)] if t in (0.25, 0.5) else []
            return dict(tilt=3 if t <= 0.5 else 0, dx=round(5 * (1 - t)), moves=ouvre(o) + leve(6 if t <= 0.5 else 0), add=add)

        def armer_gueule(t):
            return dict(dx=-2 * t, moves=ouvre(44 * t) + leve(6 * t) + [("patte : avant", move(2 * t, 0))],
                        cols={"gueule : fond": GLOW[2], "gueule : lampe": GLOW[0]} if t >= 0.75 else {})

        def gueule(t):
            add = aspiration(t) if t < 0.75 else []
            if t in (0.5, 0.75):   # puis le cri de nuit : un anneau d'ombre
                add.append(anneau((90, 54), 8 + 10 * t, GLOW[3], 20, "cri"))
            return dict(dx=-2 * (1 - t), moves=ouvre(48 * (1 - t) if t > 0 else 48) + leve(6 * (1 - t)),
                        cols={"gueule : fond": GLOW[2], "gueule : lampe": GLOW[0]} if t < 0.75 else {}, add=add)

        def armer_ombre(t):
            return dict(tilt=-5 * t, moves=leve(-22 * t) + ouvre(20 * t),
                        cols={"gueule : fond": GLOW[2]} if t >= 0.5 else {},
                        add=[Em(GLOW[3], 83, 38 - 4 * t, 87, 42 - 4 * t, "ombre")] if t >= 0.75 else [])

        def ombre(t):
            shots = ombres((92, 50), 10 + 14 * t, 5, -50, 40) if t < 1 else []
            return dict(tilt=-5 * (1 - t), moves=leve(-22 + 30 * (1 - abs(t - 0.25) * 2) if t <= 0.75 else 0) + ouvre(30 * (1 - t)), add=shots)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("gueule", armer_gueule, gueule, "fire"),
                                   ("ombre", armer_ombre, ombre, "fire")],
                          repos=repos, cri=lambda k: dict(moves=ouvre(40 if 1 <= k <= 4 else 0) + leve(-10 if 1 <= k <= 4 else 0)))


emit(Mangelampe, __name__)
