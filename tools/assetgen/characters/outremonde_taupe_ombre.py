"""Outremonde, les Galeries de poussière (seigneur 4) : La Taupe d'ombre (112x72, box 52x36), la taupe géante qui a creusé
la moitié des galeries. Un corps en poire de velours gris de suie, le dos plus clair, les poils couchés, un court moignon de
queue ; le museau nu et fauve, son bout rond et ses narines, de longues moustaches de soie, un œil minuscule qui luit froid ;
ses deux mains-pelles tournées vers l'extérieur, larges comme des bêches, et leurs cinq griffes pâles ; le cœur de lueur
sous le poil du flanc. Elle fauche de ses griffes (attack), plonge sous la poussière et ressort sous Nova, le sol jaillissant
autour d'elle (terre), bondit griffes devant et lance le gravier de ses galeries (bond). Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
P #2c2834 56,60 62,58 68,62 71,67 64,69 57,68 [main : loin]
T1 #c4b49a 69,63 76,65 [main : loin, griffe]
T1 #c4b49a 68,66 75,68 [main : loin, griffe]
T2 #433e4c 32,56 27,53 25,51 [queue]
P #625c6a 32,66 30,58 32,48 38,41 47,36 57,34 66,35 73,39 79,43 83,47 82,53 76,60 66,65 50,67 [corps]
P #433e4c 32,66 38,68 64,68 72,64 78,58 70,61 56,63 42,63 34,61 [corps : ombre]
T1 #2c2834 38,67 62,67 [corps : ventre]
P #8a8490 38,44 46,38 56,36 64,36 71,40 60,39 50,40 42,44 [corps : dos]
T1 #8a8490 36,50 40,46 [corps : poil]
T1 #8a8490 48,44 53,42 [corps : poil]
T1 #8a8490 60,43 65,42 [corps : poil]
T1 #433e4c 56,52 61,51 [corps : poil]
T1 #433e4c 62,47 67,47 [corps : poil]
T1 #433e4c 36,58 41,57 [corps : poil]
T1 #9c8c78 44,48 47,47 [corps : poussière]
T1 #9c8c78 68,44 70,44 [corps : poussière]
E #34345a 45,50 52,57 [logement du coeur]
E #c8d0ff 46,51 51,56 [coeur]
E #eef0ff 47,52 47,52 [point blanc]
P #433e4c 36,60 45,59 48,66 44,69 36,69 [patte : arrière]
P #86664e 42,66 49,66 50,69 41,69 [patte : arrière, pied]
T1 #c4b49a 48,68 51,69 [patte : arrière, griffe]
P #b08e6e 79,44 86,45 92,48 94,52 90,54 82,53 78,50 [tête : museau]
T1 #86664e 81,52 89,54 [tête : museau, ombre]
T1 #d8c0a0 82,46 88,47 [tête : museau, reflet]
E #d8c0a0 90,48 95,53 [tête : nez]
T1 #5c4434 93,51 93,52 [tête : narine]
T1 #2c2834 81,55 87,55 [tête : bouche]
E #1a1820 74,42 77,45 [tête : orbite]
E #c8d0ff 75,43 76,44 [tête : oeil]
T1 #b8b0a4 89,50 98,46 [tête : moustache]
T1 #b8b0a4 90,52 100,52 [tête : moustache]
T1 #b8b0a4 89,53 97,57 [tête : moustache]
P #433e4c 60,54 68,52 73,59 69,65 62,63 [bras]
T1 #625c6a 62,55 68,54 [bras : reflet]
P #b08e6e 68,58 78,57 83,61 82,67 72,69 66,65 [bras : main]
P #86664e 68,65 72,69 82,67 82,64 74,65 [bras : main, ombre]
T1 #d8c0a0 70,59 77,59 [bras : main, reflet]
T2 #e6dccb 79,58 88,59 [bras : griffe]
T2 #e6dccb 82,61 91,63 [bras : griffe]
T2 #e6dccb 82,64 90,67 [bras : griffe]
T2 #e6dccb 77,67 85,68 [bras : griffe]
T1 #9c8c78 86,59 88,59 [bras : griffe, ombre]
T1 #9c8c78 88,63 90,63 [bras : griffe, ombre]
"""

EPAULE = (64, 56)
GROUND = 68
CORPS_TETE = ("corps", "tête", "logement du coeur", "coeur", "point blanc")


def bras(deg, loin=None):
    return [("bras", turn(EPAULE, deg)), ("main : loin", turn((62, 58), deg if loin is None else loin))]


def butte(h, dy=0, x0=30, x1=86):
    """Le tas de poussière d'où elle sort (ou où elle rentre), `h` sa hauteur au-dessus du sol ; `dy` : ce dont l'image est
    descendue (la butte, elle, reste au sol)."""
    y = GROUND - h - dy
    return [Em(DUST[3], x0, y, x1, y + 2 * h + 8, "butte"), Em(DUST[2], x0 + 6, y + 1, x1 - 8, y + 2 * h + 2, "butte : flanc"),
            Tm(1, DUST[1], [(x0 + 12, y + 2), ((x0 + x1) / 2, y + 1), (x1 - 14, y + 2)], "butte : reflet"),
            Em(ASH[2], x0 + 10, y + 4, x0 + 13, y + 6, "butte : caillou"), Em(ASH[2], x1 - 16, y + 5, x1 - 13, y + 7, "butte : caillou")]


def graviers(c, r, n, a0, a1):
    out = []
    for i in range(n):
        a = math.radians(a0 + (a1 - a0) * i / max(1, n - 1))
        x, y = c[0] + r * math.cos(a), c[1] + r * math.sin(a)
        out.append(Em(DUST[3] if i % 2 else ASH[1], x - 1, y - 1, x + 1, y + 1, "gravier"))
    return out


class TaupeOmbre(Galerienne):
    ID = "taupe_ombre"
    W, H = 112, 72
    BOX = (30, 32, 82, 68)          # x 30..82, y 32..68 : pivot [56, 68]
    MARKS = lis(DESSIN)
    CORPS = ("corps", "tête", "logement du coeur", "coeur", "point blanc", "bras")

    def rangees(self):
        def marche(k):
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=bras((-14, -4, 8, 14, 4, -8)[k], (10, 2, -8, -12, -2, 6)[k])
                        + [("patte", move((-2, -1, 0, 2, 1, 0)[k], -1 if k in (1, 4) else 0))],
                        add=[poussiere(DUST[2], [(84, GROUND - 1), (88, GROUND - 2)])] if k in (2, 5) else [])

        def armer(t):
            return dict(tilt=-3 * t, dx=-2 * t, moves=bras(-70 * t))

        def frapper(t):
            deg = {0.0: 20, 0.25: 34, 0.5: 30, 0.75: 14, 1.0: 4}[t]
            add = [Tm(1, SILK[1], [(86, 38), (96, 50), (94, 64)], "griffure", bare=True),
                   Tm(1, SILK[2], [(82, 40), (91, 52), (89, 64)], "griffure", bare=True)] if t in (0.25, 0.5) else []
            add += [poussiere(DUST[2], [(92, GROUND - 1), (98, GROUND - 2)])] if t == 0.5 else []
            return dict(tilt=3 if t <= 0.5 else 0, dx=round(3 * (1 - t)), moves=bras(deg), add=add)

        def armer_terre(t):
            # le nez au sol, les mains creusent, la poussière vole derrière elle, puis elle s'enfonce
            dy = (0, 3, 9, 16)[int(round(t * 4)) - 1]
            jets = poussiere(DUST[1], [(26, 56), (22, 52), (28, 48), (20, 58)]) + [nuage(DUST[2], (26, 60), 4 + 2 * t)[0]]
            return dict(tilt=10 * min(1, 2 * t), dy=dy, moves=bras(30 * (1 if int(t * 4) % 2 else -0.3)),
                        add=jets + (butte(3 + 4 * t, dy) if t >= 0.5 else []))

        def terre(t):
            if t < 0.5:   # le sol jaillit, elle remonte dedans
                dy = round(14 - 12 * t)
                jet = (nuage(DUST[2], (30, 58 - 4 * t - dy), 6 + 4 * t) + nuage(DUST[1], (84, 56 - 4 * t - dy), 6 + 4 * t)
                       + graviers((56, 50 - dy), 18 + 10 * t, 7, 200, 340))
                return dict(dy=dy, moves=bras(-50), add=butte(8 if t == 0 else 6, dy) + jet)
            return dict(dy=round(3 * (1 - t)), tilt=-6 * (1 - t), moves=bras(-40 * (1 - t)),
                        add=poussiere(DUST[2], [(34, GROUND - 1), (44, GROUND - 2), (70, GROUND - 1), (80, GROUND - 2)]) if t < 1 else [])

        def armer_bond(t):
            return dict(tilt=-4 * t, dx=-3 * t, moves=bras(-80 * t, -40 * t) + [("*", scale((56, GROUND), 1 + 0.04 * t, 1 - 0.1 * t))],
                        add=[poussiere(DUST[2], [(36, GROUND - 1), (30, GROUND - 2)])] if t >= 0.75 else [])

        def bond(t):
            if t < 0.75:
                cail = graviers((92, 50), 6 + 14 * t, 5, -40, 40) if t < 0.5 else []
                return dict(dy=-10 + 6 * t, tilt=-12 + 8 * t, dx=4, moves=bras(-30, -20) + [("patte", turn((44, 60), 30))],
                            add=cail + ([poussiere(DUST[2], [(36, GROUND - 1), (44, GROUND - 1), (30, GROUND - 2)])] if t == 0 else []))
            return dict(moves=[("*", scale((56, GROUND), 1.04, 0.92))] + bras(20),
                        add=[poussiere(DUST[2], [(84, GROUND - 1), (92, GROUND - 2), (28, GROUND - 1)]), nuage(DUST[2], (88, 64), 4)[2]])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("terre", armer_terre, terre, "fire"),
                                   ("bond", armer_bond, bond, "fire")],
                          repos=lambda k: dict(moves=[("tête : moustache", move(0, (0, 0, 1, 1, 0, 0)[k]))]),
                          cri=lambda k: dict(tilt=-6 if 1 <= k <= 4 else 0, moves=bras(-60 if 1 <= k <= 4 else 0, -40 if 1 <= k <= 4 else 0)))


emit(TaupeOmbre, __name__)
