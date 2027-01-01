"""Outremonde, les Galeries de poussière (champion 2) : La Grande Phalène (112x88, box 64x40), la mère des phalènes, vue de
profil en vol : deux grandes ailes antérieures fauves relevées au-dessus du dos (bande pâle, nervures, un ocelle cerclé de
cendre, une frange sombre), les ailes postérieures plus claires dessous, un corselet laineux où luit le cœur de lueur, un
abdomen dodu et annelé couché en arrière, une tête ronde aux gros yeux d'encre, deux antennes plumeuses, six pattes fines
pendantes. Elle frappe de l'aile (attack), pique deux fois en plongeant abdomen en avant (pique), fait briller ses ocelles
et lâche sa poudre, ses écailles et sa couronne d'écailles (poudre). Elle vole. Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
P #86664e 56,49 42,48 30,54 30,62 40,64 52,58 [aile loin : arrière]
P #86664e 60,44 52,26 44,14 36,14 30,22 34,34 46,44 [aile loin : avant]
T1 #5c4434 56,44 40,20 [aile loin : nervure]
T1 #433e4c 56,54 52,60 50,65 [patte : loin]
T1 #433e4c 60,54 62,60 60,65 [patte : loin]
P #c4b49a 57,50 44,50 32,56 22,62 20,70 26,75 38,74 48,68 [aile arrière]
P #e6dccb 50,56 40,58 32,62 28,67 34,70 44,65 [aile arrière : reflet]
T1 #9c8c78 52,56 26,70 [aile arrière : nervure]
T1 #9c8c78 50,58 36,73 [aile arrière : nervure]
P #7a6c5c 21,68 20,70 26,75 38,74 34,72 26,72 [aile arrière : frange]
E #625c6a 30,62 37,68 [aile arrière : ocelle]
E #e6dccb 32,64 35,66 [aile arrière : pupille]
P #b08e6e 56,46 48,44 38,45 30,48 25,52 26,56 31,58 40,58 50,56 57,53 [abdomen]
P #86664e 26,56 31,58 40,58 50,56 57,53 56,51 48,54 38,55 30,55 [abdomen : ombre]
T1 #d8c0a0 32,48 40,46 48,46 [abdomen : reflet]
T1 #86664e 34,47 33,56 [abdomen : anneau]
T1 #86664e 40,46 40,57 [abdomen : anneau]
T1 #86664e 46,45 47,56 [abdomen : anneau]
P #5c4434 26,51 22,52 20,55 23,56 26,56 [abdomen : touffe]
P #b08e6e 62,44 58,36 50,22 42,10 34,8 26,12 22,20 24,30 32,40 44,46 54,50 [aile avant]
P #86664e 24,30 32,40 44,46 54,50 56,48 46,42 36,36 30,28 28,20 [aile avant : ombre]
P #d8c0a0 54,38 46,24 40,16 36,18 42,28 50,40 [aile avant : bande]
P #5c4434 42,10 34,8 26,12 22,20 24,26 27,18 34,13 [aile avant : frange]
T1 #86664e 58,44 44,18 [aile avant : nervure]
T1 #86664e 56,46 34,18 [aile avant : nervure]
T1 #86664e 54,48 28,28 [aile avant : nervure]
E #433e4c 34,22 42,30 [aile avant : ocelle]
E #c4b49a 36,24 40,28 [aile avant : pupille]
E #e6dccb 37,25 38,25 [aile avant : lustre]
E #86664e 54,40 68,56 [corselet]
E #b08e6e 55,40 67,51 [corselet : laine]
E #d8c0a0 57,41 64,45 [corselet : reflet]
T1 #d8c0a0 58,40 57,37 [corselet : poil]
T1 #d8c0a0 62,40 63,37 [corselet : poil]
E #34345a 57,45 63,51 [logement du coeur]
E #c8d0ff 58,46 62,50 [coeur]
E #eef0ff 59,47 59,47 [point blanc]
E #86664e 65,43 75,53 [tête]
T2 #d8c0a0 66,43 66,52 [tête : collier]
E #1a1820 68,43 75,50 [tête : oeil]
E #8e96d8 72,44 73,45 [tête : reflet]
E #eef0ff 73,44 73,44 [tête : lustre]
P #b08e6e 73,50 78,51 77,54 72,53 [tête : palpe]
T1 #5c4434 70,43 74,35 80,29 86,26 [antenne]
T1 #86664e 72,39 70,36 [antenne : barbe]
T1 #86664e 74,36 73,32 [antenne : barbe]
T1 #86664e 77,32 76,28 [antenne : barbe]
T1 #86664e 80,29 80,25 [antenne : barbe]
T1 #86664e 74,38 77,39 [antenne : barbe]
T1 #86664e 77,34 80,35 [antenne : barbe]
T1 #86664e 80,31 83,32 [antenne : barbe]
T1 #5c4434 58,55 56,60 54,65 [patte : près]
T1 #5c4434 62,55 64,60 66,65 [patte : près]
T1 #5c4434 66,53 71,58 74,61 [patte : près]
"""

AILE = (58, 46)      # la racine des ailes antérieures
ARRIERE = (56, 50)   # celle des postérieures


def ailes(sy, sy2=None, deg=0):
    """Les ailes ouvertes de `sy` (1 : relevées comme au repos, négatif : rabattues sous le corps)."""
    sy2 = sy if sy2 is None else sy2
    return [(("aile avant", "aile loin"), chain(scale(AILE, 1, sy), turn(AILE, deg))),
            ("aile arrière", scale(ARRIERE, 1, max(-0.6, min(1.0, sy2))))]


def abdomen(deg):
    return [("abdomen", turn((56, 50), deg))]


def bas(ms):
    """Des effets placés dans le dessin d'origine, descendus comme lui de 4 pixels."""
    return [m.copy(pts=[(x, y + 4) for x, y in m.pts]) for m in ms]


def ecailles(c, r, n=8, rot=0.0, col=MOTH[0]):
    """Une couronne d'écailles de poudre autour de `c`."""
    out = []
    for k in range(n):
        a = TAU * (k + rot) / n
        x, y = c[0] + r * math.cos(a), c[1] + r * 0.7 * math.sin(a)
        out.append(Em(col if k % 2 else DUST[0], round(x) - 1, round(y) - 1, round(x) + 1, round(y), "écaille"))
    return out


class GrandePhalene(Galerienne):
    ID = "grande_phalene"
    W, H = 112, 88
    BOX = (24, 26, 88, 66)          # x 24..88, y 26..66 : pivot [56, 66]
    MARKS = lis(DESSIN)
    VOL = True
    SOL = 66

    def rangees(self):
        def marche(k):
            sy = (1.0, 0.55, 0.0, -0.5, 0.0, 0.55)[k]
            add = poussiere(MOTH[0], [(26, 40 + 4 * k), (34, 46 + 3 * k)]) if k in (3, 4) else []
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], moves=ailes(sy, (1.0, 0.8, 0.3, -0.3, 0.2, 0.7)[k]), add=bas(add))

        def armer(t):
            return dict(tilt=-6 * t, dx=round(-2 * t), moves=ailes(1 + 0.15 * t, 1, -6 * t))

        def frapper(t):
            sy = {0.0: -0.5, 0.25: -0.6, 0.5: -0.3, 0.75: 0.3, 1.0: 0.8}[t]
            add = []
            if t <= 0.5:
                add = [Tm(1, SILK[1], [(84, 30), (94, 40), (96, 54)], "rafale", bare=True),
                       Tm(1, SILK[2], [(90, 26), (102, 38), (104, 52)], "rafale", bare=True)] + nuage(DUST[1], (98, 60), 5 + 2 * t)
            return dict(tilt=4 if t <= 0.5 else 0, dx=2 if t <= 0.25 else 0, moves=ailes(sy, sy), add=bas(add))

        def armer_pique(t):
            return dict(tilt=-12 * t, dy=round(-3 * t), moves=ailes(1 + 0.1 * t, 1) + abdomen(-40 * t),
                        cols={"tête : reflet": GLOW[0]} if t >= 0.75 else {})

        def pique(t):
            coup = t in (0.0, 0.5)
            trail = [Tm(1, SILK[2], [(30, 30), (14, 24)], "traînée", bare=True), Tm(1, MOTH[0], [(28, 40), (10, 36)], "traînée", bare=True),
                     Tm(1, SILK[2], [(34, 20), (20, 12)], "traînée", bare=True)] if t < 0.75 else []
            return dict(tilt={0.0: 26, 0.25: 18, 0.5: 26, 0.75: 12, 1.0: 0}[t], dx=3 if coup else 1, moves=ailes(0.35 if coup else 0.6, 0.2) + abdomen(-70 if coup else -40),
                        add=bas(trail))

        def armer_poudre(t):
            lueur = {"aile avant : pupille": GLOW[1], "aile avant : lustre": GLOW[0], "aile arrière : pupille": GLOW[1]} if t >= 0.5 else {}
            add = poussiere(MOTH[0], [(30, 14 - round(4 * t)), (44, 10 - round(4 * t)), (26, 30), (36, 62 + round(2 * t))]) if t >= 0.5 else []
            return dict(tilt=-3 * t, moves=ailes(1 + 0.12 * t, 1), cols=lueur, add=bas(add))

        def poudre(t):
            sy = {0.0: -0.5, 0.25: 0.4, 0.5: -0.5, 0.75: 0.4, 1.0: 1.0}[t]
            lueur = {"aile avant : pupille": GLOW[1], "aile arrière : pupille": GLOW[1]} if t < 0.75 else {}
            add = []
            if t < 1:
                add = (nuage(MOTH[0], (40 - 6 * t, 30), 6 + 4 * t) + nuage(DUST[0], (44, 60 + 2 * t), 4 + 3 * t)
                       + ecailles((56, 42), 30 + 10 * t, 10, t))
            return dict(moves=ailes(sy, sy), cols=lueur, add=bas(add))

        return self.rangs(marche, [("", armer, frapper, "hit"), ("pique", armer_pique, pique, "fire"),
                                   ("poudre", armer_poudre, poudre, "fire")],
                          repos=lambda k: dict(moves=ailes((1.0, 0.94, 0.88, 0.94, 1.0, 1.0)[k])),
                          cri=lambda k: dict(moves=ailes(1.12 if 1 <= k <= 4 else 1.0, 1) + ([("antenne", turn((70, 43), -8))] if 1 <= k <= 4 else [])))


emit(GrandePhalene, __name__)
