"""Outremonde, les Galeries de poussière (seigneur 3) : Le Bombyx (120x76, box 60x36), le ver à soie des galeries, gros
comme un tonneau. Un long corps de chenille pâle, anneau après anneau, l'avant un peu dressé, le ventre gris de poussière,
les fausses pattes courtes sous l'arrière et les trois paires de vraies pattes sous l'avant ; la corne courbe sur le dernier
anneau, les croissants fauves et les taches en étoile du dos, la petite tête aux ocelles noirs et sa filière de soie ; le
cœur de lueur se voit par transparence sous la peau, au milieu du dos. Il se dresse et mord (attack), crache ses fils en
spirale et balaie la salle d'un fil tendu (soie), se file un cocon puis en sort, et sa mue part en anneau (cocon).
Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

def _anneaux():
    """Le corps, anneau par anneau (de la queue à la tête) : chaque anneau un bourrelet, son ombre, son reflet, son pli, son
    stigmate ; les fausses pattes sous l'abdomen, les vraies sous le thorax."""
    L = []
    segs = [(34, 52, "arrière"), (41, 46, "arrière"), (48, 42, "arrière"), (55, 40, "arrière"), (62, 39, "arrière"),
            (69, 37, "avant"), (76, 35, "avant"), (82, 37, "avant")]
    for i, (cx, top, part) in enumerate(segs):
        if part == "arrière" and i >= 1:
            L.append("E #7a6c5c %d,64 %d,70 [fausse patte]" % (cx - 3, cx + 2))
            L.append("T1 #c4b49a %d,69 %d,69 [fausse patte, crochets]" % (cx - 2, cx + 1))
    L.append("T1 #4e4540 71,64 70,70 [avant : patte]")
    L.append("T1 #4e4540 77,64 77,70 [avant : patte]")
    L.append("T1 #4e4540 83,62 84,68 [avant : patte]")
    for i, (cx, top, part) in enumerate(segs):
        w = 6 if i < 7 else 5
        L.append("E #ddd6ca %d,%d %d,68 [%s]" % (cx - w, top, cx + w, part))
        L.append("P #b8b0a4 %d,62 %d,62 %d,68 %d,68 [%s : ventre]" % (cx - w + 1, cx + w, cx + w - 1, cx - w + 2, part))
        L.append("T1 #f6f2ea %d,%d %d,%d [%s : reflet]" % (cx - 2, top + 2, cx + 2, top + 2, part))
        if i > 0:
            L.append("T1 #b8b0a4 %d,%d %d,%d %d,66 [%s : pli]" % (cx - w + 1, top + 4, cx - w, top + 12, cx - w + 1, part))
        if 1 <= i <= 6:
            L.append("E #7a6c5c %d,57 %d,58 [%s : stigmate]" % (cx - 1, cx, part))
    return "\n".join(L)


DESSIN = _anneaux() + """
T1 #c4b49a 33,60 36,61 [arrière : poussière]
T1 #c4b49a 46,62 49,62 [arrière : poussière]
T1 #9c8c78 58,61 60,61 [arrière : poussière]
T2 #86664e 35,53 33,47 35,43 [arrière : corne]
T1 #b08e6e 34,48 34,45 [arrière : corne, reflet]
P #9c8c78 39,49 43,47 44,50 41,51 [arrière : étoile]
P #9c8c78 46,45 50,44 51,47 47,48 [arrière : étoile]
E #34345a 56,45 64,52 [logement du coeur]
E #c8d0ff 57,46 63,51 [coeur]
E #eef0ff 59,47 60,48 [point blanc]
P #86664e 67,40 71,38 73,41 70,43 [avant : croissant]
P #5c4434 68,42 70,43 72,41 73,42 70,44 [avant : croissant, ombre]
P #86664e 74,38 78,36 80,39 77,41 [avant : croissant]
P #5c4434 75,40 77,41 79,39 80,40 77,42 [avant : croissant, ombre]
T1 #d8c0a0 69,39 70,39 [avant : croissant, reflet]
T1 #d8c0a0 76,37 77,37 [avant : croissant, reflet]
E #625c6a 83,48 93,60 [avant : tête]
P #433e4c 84,55 93,54 92,59 86,60 [avant : tête, ombre]
T1 #8a8490 85,50 89,49 [avant : tête, reflet]
T1 #2c2834 88,48 88,56 [avant : tête, suture]
E #1a1820 90,52 91,53 [avant : ocelle]
E #1a1820 91,55 92,55 [avant : ocelle]
T1 #2c2834 92,58 94,60 [avant : mandibule]
E #f6f2ea 92,60 93,61 [avant : filière]
"""

PIVOT = (64, 66)                 # où l'avant se dresse


def dresse(deg):
    return [("avant", turn(PIVOT, deg))]


def filiere(deg):
    return turn(PIVOT, deg)((93, 61))


def fils(a, pts, col=SILK[0], w=1, label="fil"):
    return Tm(w, col, [a] + list(pts), label, bare=True)


class Bombyx(Galerienne):
    ID = "bombyx"
    W, H = 120, 76
    BOX = (30, 34, 90, 70)          # x 30..90, y 34..70 : pivot [60, 70]
    MARKS = lis(DESSIN)
    CORPS = ("avant",)

    def rangees(self):
        def marche(k):
            # la vague de la chenille : l'arrière se bombe, l'avant s'allonge, puis l'inverse
            bosse = (0, 2, 3, 2, 0, 0)[k]
            return dict(moves=[("arrière", where(lambda x, y: y < 60, move(0, -bosse))), ("fausse patte", move(0, -1 if k in (1, 2) else 0)),
                               ("avant", move((0, -1, -1, 0, 1, 1)[k], 0))] + dresse((0, 0, -2, -4, -2, 0)[k]),
                        add=[poussiere(DUST[2], [(44, 69), (54, 70)])] if k == 2 else [])

        def armer(t):
            return dict(dx=-2 * t, moves=dresse(-28 * t))

        def frapper(t):
            deg = {0.0: 10, 0.25: 14, 0.5: 12, 0.75: 4, 1.0: 0}[t]
            add = [poussiere(DUST[2], [(94, 69), (100, 70), (88, 70)]), nuage(DUST[1], (96, 66), 4)[2]] if t in (0.25, 0.5) else []
            add += [Tm(1, SILK[1], [(98, 46), (104, 56), (100, 64)], "morsure", bare=True)] if t == 0.0 else []
            return dict(dx=round(3 * (1 - t)), moves=dresse(deg), add=add)

        def armer_soie(t):
            f = filiere(-34 * t)
            gl = [Em(SILK[0], f[0] - 1, f[1] - 1, f[0] + 2, f[1] + 1, "goutte")] if t >= 0.5 else []
            return dict(dx=-1 * t, moves=dresse(-34 * t) + [("arrière", scale((30, 68), 1 - 0.05 * t, 1 + 0.04 * t))], add=gl)

        def soie(t):
            deg = -34 + 10 * t
            fx, fy = filiere(deg)
            out = []
            if t < 1:
                for i in range(3):   # trois bras de la spirale, qui tournent
                    pts = []
                    for j in range(1, 9):
                        a = math.radians(120 * i + 60 * t * 4 + 26 * j)
                        r = 2.4 * j
                        pts.append((fx + 3 + 2.6 * j + r * math.cos(a), fy + r * math.sin(a) * 0.8))
                    out.append(fils((fx, fy), pts, SILK[0] if i != 1 else SILK[1]))
                out.append(fils((fx, fy), [(min(117, fx + 18 + 20 * t), fy + 1)], SILK[1], 1, "fil tendu"))
                out.append(Em(SILK[0], fx - 1, fy - 1, fx + 2, fy + 1, "goutte"))
            return dict(moves=dresse(deg), add=out)

        def armer_cocon(t):
            tours = []
            fx, fy = filiere(-20 * t)
            for i in range(int(1 + 5 * t)):
                x = 32 + 10 * i
                tours.append(Tm(1, SILK[0] if i % 2 else SILK[1], [(x, 68), (x + 7, 38 + (i % 2) * 3), (x + 14, 68)], "soie", bare=True))
            tours.append(Tm(1, SILK[0], [(fx, fy), (fx - 6, fy - 14), (62, 36)], "soie : fil", bare=True))
            return dict(moves=dresse(-20 * t) + [("*", scale((60, 68), 1, 1 - 0.05 * t))], add=tours)

        def cocon(t):
            if t == 0.0:   # le cocon fermé : le ver dedans, la soie partout
                tours = [Em(SILK[2], 28, 34, 94, 70, "cocon"), Em(SILK[1], 30, 35, 92, 66, "cocon : flanc"),
                         Em(SILK[0], 36, 37, 80, 56, "cocon : reflet"),
                         Tm(1, SILK[2], [(34, 48), (48, 66), (62, 38), (76, 66), (88, 46)], "cocon : fil", bare=True),
                         Tm(1, SILK[2], [(32, 60), (46, 38), (60, 66), (74, 38), (90, 58)], "cocon : fil", bare=True),
                         Tm(1, SILK[0], [(94, 60), (104, 56), (112, 58)], "cocon : fil", bare=True)]
                return dict(under=tours, hide=("arrière", "avant", "fausse patte"), coeur=2)
            r = 14 + 40 * t
            flocons = [Em(SILK[1] if i % 2 else DUST[0], 60 + r * math.cos(TAU * i / 10) - 1, 54 + 0.55 * r * math.sin(TAU * i / 10) - 1,
                          60 + r * math.cos(TAU * i / 10) + 1, 54 + 0.55 * r * math.sin(TAU * i / 10), "mue") for i in range(10)] if t < 1 else []
            ring = [anneau((60, 54), min(r, 28), SILK[0], 20, "mue")] if t < 0.75 else []
            return dict(moves=dresse(-10 * (1 - t)), add=ring + flocons)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("soie", armer_soie, soie, "fire"),
                                   ("cocon", armer_cocon, cocon, "fire")],
                          repos=lambda k: dict(moves=dresse((0, -1, -2, -2, -1, 0)[k])),
                          cri=lambda k: dict(moves=dresse(-30 if 1 <= k <= 4 else 0)))


emit(Bombyx, __name__)
