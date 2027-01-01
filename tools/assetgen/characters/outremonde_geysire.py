"""Outremonde, les Lacs du dessous (2.248, the lords of the place): La Geysire (96x100, box 44x52), a hot spring that took a body
in its own limestone: a tall mound of grey tuf built in terraces like rimstone, each lip pale and overhanging with a little pool
of warm water on it and mineral drips under it, two stony lobes for feet, a crater on top where the water boils orange, steaming
cracks that glow through the crust, a coral heart set in the widest crack. It slides, scalds what comes close, makes the ground
spout, blows steam and at last erupts in columns. Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
E #292826 16,97 80,99 [ombre]
E #77726a 19,91 33,99 [pied : gauche]
E #77726a 63,91 77,99 [pied : droit]
P #77726a 24,99 22,90 26,80 30,70 34,60 38,52 58,52 62,60 66,70 70,80 74,90 72,99 [corps : tuf]
P #4b4742 58,52 62,60 66,70 70,80 74,90 72,99 64,99 64,88 61,76 58,64 55,53 [corps : ombre]
T1 #969085 37,54 33,62 29,72 25,82 23,92 [corps : lumière]
T1 #4b4742 20,98 32,98 [pied : dessous]
T1 #4b4742 64,98 76,98 [pied : dessous]
E #4b4742 35,47 61,56 [cratère : bord sombre]
E #a49d8f 35,46 61,53 [cratère : lèvre]
T1 #e6fbff 39,47 46,46 [cratère : reflet]
E #5a220c 38,48 58,53 [cratère : gueule]
E #e8782a 40,49 56,52 [cratère : eau]
E #ffb45a 44,49 52,51 [cratère : bouillon]
"""

TERRACES = [(61, 63, 32, 64, (1, 2, 0, 3, 1, 2, 1)), (75, 72, 27, 69, (2, 0, 3, 1, 1, 3, 0)), (85, 88, 23, 73, (0, 2, 1, 3, 0, 2, 2))]
PORES = [(36, 66), (44, 70), (52, 64), (40, 80), (56, 82), (30, 90), (48, 92), (62, 90), (46, 58)]
CRACKS = [[(42, 55), (44, 60), (41, 66), (43, 72)], [(60, 64), (57, 70), (59, 78), (57, 84)], [(31, 80), (34, 86), (32, 94)],
          [(48, 76), (46, 84), (49, 92), (47, 98)]]


def terrasses():
    out = []
    for yl, yr, xl, xr, deep in TERRACES:
        yy = lambda x: yl + (yr - yl) * (x - xl) / (xr - xl)  # noqa: E731
        xs = [xl - 2 + (xr - xl + 4) * k / 6 for k in range(7)]
        lobes = [(x, yy(x) + 2 + d) for x, d in zip(xs, deep)]
        out += [Pm("#4b4742", [(xl - 1, yl + 1), (xr + 1, yr + 1)] + [(x, y + 2) for x, y in lobes[::-1]], "terrasse : ombre"),
                Pm("#a49d8f", [(xl - 2, yl - 1), (xr + 2, yr - 1)] + lobes[::-1], "terrasse : lèvre"),
                Tm(1, "#969085", [(x, y) for x, y in lobes], "terrasse : pli"),
                Tm(1, "#627f8c", [(xl + 2, yy(xl + 2) - 2), (xr - 3, yy(xr - 3) - 2)], "terrasse : vasque"),
                Px("#e6fbff", (xl + 4, round(yy(xl + 4)) - 2), "terrasse : reflet")]
        out += [Tm(1, "#969085", [(x, y + 1), (x, y + 2 + d)], "terrasse : concrétion") for (x, y), d in list(zip(lobes, deep))[1:-1:2]]
    out += [Px("#4b4742", q, "pore") for q in PORES]
    for pts in CRACKS:
        out += [Tm(1, "#a84a1a", pts, "fente"), Px("#ffb45a", pts[1], "fente : braise")]
    return out


MARKS = lis(DESSIN)
MARKS = MARKS[:8] + terrasses() + MARKS[8:] + lis("""
E #5a220c 43,76 53,85 [plaie]
E #6b1f2a 44,77 52,84 [logement du coeur]
E #ff9a8c 46,79 50,82 [coeur]
E #ffe6df 47,80 47,80 [point blanc]
""")
BODY = tuple(sorted({m.label for m in MARKS if m.label != "ombre"}))
PIVOT, VENT = (48, 100), (48, 49)
STEAM, PALE, WATER_, HOT, GLOW = "#a39fab", "#e6fbff", "#87a0a9", "#ffb45a", "#fff0d8"


def vapeur(pts):
    """Puffs of steam: (x, y, r) each, a billow of three round lobes, grey under, bright on top."""
    out = []
    for x, y, r in pts:
        q = max(1, (2 * r) // 3)
        out += [Em("#837f95", x - r - 1, y - 1, x + r + 1, y + q, "vapeur : dessous"),
                Em(STEAM, x - r - 1, y - q, x - r - 1 + 2 * q, y + q - 1, "vapeur"), Em(STEAM, x + r + 1 - 2 * q, y - q + 1, x + r + 1, y + q, "vapeur"),
                Em(STEAM, x - r + 1, y - r - 1, x + r - 1, y + r - 2, "vapeur"), Em(PALE, x - r + 2, y - r, x, y - r + q, "vapeur : clair")]
    return out


def jet(x, y0, y1, w=2, col=WATER_):
    """A column of boiling water from y0 up to y1, opening in a spray of drops at its top."""
    return [Pm(col, [(x - w, y0), (x + w, y0), (x + max(1, w - 1), y1), (x - max(1, w - 1), y1)], "jet"), Tm(1, PALE, [(x, y0 - 1), (x, y1 + 2)], "jet : coeur"),
            Em(col, x - w, y1 - 3, x + w, y1 + 1, "jet : gerbe"), Px(PALE, (x, y1 - 2), "jet : clair"),
            Tm(1, col, [(x - w, y1 - 1), (x - w - 2, y1 - 1), (x - w - 3, y1 + 3)], "jet : retombée"),
            Tm(1, col, [(x + w, y1 - 1), (x + w + 2, y1 - 1), (x + w + 3, y1 + 4)], "jet : retombée")] + \
        gouttes(col, [(x - w - 4, y1 + 5), (x + w + 3, y1 + 7)]) + gouttes(PALE, [(x - 1, y1 - 6)])


class Geysire(Bete):
    ID = "geysire"
    REGION = "lacs"
    W, H = 96, 100
    BOX = (26, 48, 70, 100)                # x 26..70, y 48..100: pivot [48, 100]
    MARKS = MARKS
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        hot = {"fente": HOT, "fente : braise": GLOW, "cratère : eau": HOT, "cratère : bouillon": GLOW}
        white = dict(hot, fente=GLOW, **{"cratère : gueule": "#e8782a", "corps : ombre": "#77726a"})
        swell = lambda k: [(BODY, scale(PIVOT, 1 + 0.03 * k, 1 + 0.04 * k))]  # noqa: E731
        lean = lambda deg: [(BODY, turn(PIVOT, deg))]  # noqa: E731
        puff = lambda t: vapeur([(48 + 2 * t, 40 - 4 * t, 4 + t // 2), (44 - t, 28 - 5 * t, 3 + t // 2)])  # noqa: E731
        idle = [F(add=puff(0)), F(add=puff(1)), F(coeur=1, add=puff(2) + vapeur([(60, 60, 2)])), F(add=puff(3) + vapeur([(61, 56, 2)])),
                F(add=puff(1)), F(add=puff(2))]
        walk = [F(moves=lean(2), add=puff(0)), F(moves=lean(1), add=puff(1)), F(dy=1, add=puff(2)), F(moves=lean(-2), add=puff(3)),
                F(moves=lean(-1), add=puff(1)), F(dy=1, add=puff(2))]
        tele = [F(cols=hot, add=puff(1)), F(cols=hot, coeur=1, moves=swell(0.5), add=puff(2) + vapeur([(60, 60, 2), (31, 78, 2)])),
                F(cols=white, coeur=2, moves=swell(1) + lean(-2), add=puff(3) + vapeur([(62, 56, 3), (29, 74, 3)])),
                F(dx=-1, cols=white, coeur=2, moves=swell(1) + lean(-3), add=vapeur([(62, 54, 3), (29, 72, 3)]))]
        arc = lambda k, a, r: [(64 + r * (1 - math.cos(t)) * (0.5 + 0.4 * k), 66 - a * math.sin(t) * (0.6 + 0.4 * k)) for t in (0, 0.8, 1.6, 2.4, 3.0)]  # noqa: E731
        splash = lambda k: [Tm(3, WATER_, arc(k, 10, 10), "gerbe"), Tm(2, WATER_, arc(k, 16, 8), "gerbe"), Tm(2, WATER_, arc(k, 5, 13), "gerbe"),  # noqa: E731
                            Tm(1, PALE, arc(k, 16, 8)[:3], "gerbe : clair"), Tm(1, HOT, arc(k, 10, 10)[:2], "gerbe : brûlure")] + \
            gouttes(WATER_, [(arc(k, 16, 8)[-1][0] + 3, 60 + 4 * k), (arc(k, 5, 13)[-1][0] + 2, 70), (arc(k, 10, 10)[-1][0] + 4, 64)])
        attack = [F(cols=hot, coeur=1, moves=lean(8), add=splash(0)), F(cols=hot, moves=lean(10), add=splash(1) + vapeur([(76, 56, 3)])),
                  F(moves=lean(5), add=vapeur([(80, 54, 3), (70, 52, 2)])), F(add=puff(1))]
        bub = lambda k: bulles([(44, 45 - k), (50, 44 - 2 * k)][:1 + k % 2] + [(47, 41 - 2 * k)] * (k > 1), PALE)  # noqa: E731
        tj = [F(cols=hot, add=bub(0)), F(cols=hot, coeur=1, add=bub(1) + puff(1)), F(cols=white, coeur=2, moves=swell(0.5), add=bub(2) + puff(2)),
              F(dy=-1, cols=white, coeur=2, moves=swell(0.8), add=bub(3) + puff(3))]
        jets = [F(cols=white, coeur=1, add=jet(48, 48, 20, 3) + jet(42, 50, 32, 2) + jet(55, 50, 28, 2) + jet(60, 64, 52, 2)),
                F(cols=hot, add=jet(48, 48, 12, 3) + jet(41, 50, 26, 2) + jet(56, 50, 22, 2) + vapeur([(60, 58, 3)])),
                F(cols=hot, add=jet(48, 48, 26) + vapeur([(44, 30, 4), (54, 24, 3)])), F(add=vapeur([(46, 30, 4), (54, 20, 3)]))]
        cloud = lambda k: vapeur([(58 + 7 * k, 44 - k, 4 + k), (52 + 5 * k, 38 - 2 * k, 3 + k)])  # noqa: E731
        tv = [F(cols=hot, add=cloud(0)), F(cols=hot, coeur=1, moves=swell(0.6), add=cloud(0) + puff(2)),
              F(cols=white, coeur=2, moves=swell(1.2), add=cloud(0) + vapeur([(48, 40, 5)])),
              F(dx=-1, cols=white, coeur=2, moves=swell(1.4), add=vapeur([(48, 40, 6)]))]
        vap = [F(cols=hot, coeur=1, moves=lean(4), add=cloud(2) + vapeur([(82, 42, 6)])), F(moves=lean(2), add=cloud(3)), F(add=puff(0))]
        fire = {"corps : tuf": "#969085", "corps : lumière": "#a49d8f"}
        glow = [Tm(1, HOT, pts, "lueur") for pts in ([(36, 66), (38, 72), (36, 78)], [(64, 76), (66, 82)], [(54, 88), (56, 94), (54, 98)], [(28, 90), (30, 96)])]
        tcol = [F(cols=hot, coeur=1, add=bub(1) + puff(1)), F(dx=1, cols=white, coeur=1, moves=swell(0.6), add=bub(2) + puff(2)),
                F(dx=-1, cols=dict(white, **fire), coeur=2, moves=swell(1.2), add=glow + bub(3) + vapeur([(48, 38, 5), (30, 70, 3), (64, 62, 3)])),
                F(dx=1, cols=dict(white, **fire), coeur=2, moves=swell(1.5), add=glow + vapeur([(48, 36, 6), (28, 66, 3), (66, 58, 3)]))]
        column = lambda top, w: [Pm(WATER_, [(44, 50), (52, 50), (48 + w, top), (48 - w, top)], "colonne"),  # noqa: E731
                                 Tm(2, PALE, [(48, 50), (48, top + 2)], "colonne : coeur"), Em(PALE, 48 - w - 2, top - 4, 48 + w + 2, top + 2, "colonne : gerbe"),
                                 Tm(2, WATER_, [(48 - w - 2, top), (48 - w - 6, top + 2), (48 - w - 7, top + 9)], "colonne : retombée"),
                                 Tm(2, WATER_, [(48 + w + 2, top), (48 + w + 6, top + 2), (48 + w + 7, top + 10)], "colonne : retombée"),
                                 Em(STEAM, 48 - w - 5, top + 2, 48 - w, top + 6, "colonne : vapeur"), Em(STEAM, 48 + w, top + 4, 48 + w + 5, top + 8, "colonne : vapeur")]
        colonnes = [F(cols=dict(white, **fire), coeur=2, add=glow + column(10, 4) + jet(60, 64, 44, 2) + jet(33, 76, 58, 2)),
                    F(cols=white, coeur=1, add=column(6, 5) + jet(61, 62, 38, 2) + jet(32, 74, 50, 2)),
                    F(cols=hot, add=column(16, 3) + vapeur([(36, 40, 4), (62, 36, 4)])), F(add=vapeur([(42, 30, 5), (56, 22, 4), (48, 40, 4)]))]
        tired = {"cratère : eau": "#a84a1a", "cratère : bouillon": "#e8782a"}
        recover = [F(dy=1, cols=tired, coeur=1, add=vapeur([(48, 40, 3)])), F(dy=1, cols=tired), F(cols=tired, add=puff(0))]
        roar = [F(add=puff(0)), F(cols=hot, moves=swell(0.6), add=puff(2)), F(cols=white, coeur=2, moves=swell(1.2), add=jet(48, 48, 24) + vapeur([(36, 60, 3), (62, 58, 3)])),
                F(dx=1, cols=white, coeur=2, moves=swell(1.3), add=jet(48, 48, 16) + vapeur([(34, 56, 4), (64, 54, 4)])),
                F(cols=hot, coeur=1, add=vapeur([(44, 30, 5), (54, 24, 4)])), F(add=puff(1))]
        hurt = [F(dx=-2, coeur="h", add=gouttes(WATER_, [(36, 44), (62, 46)])), F(dx=-1, add=puff(0))]
        cold = {"fente": "#292826", "fente : braise": "#4b4742", "cratère : eau": "#4b4742", "cratère : bouillon": "#4b4742",
                "cratère : gueule": "#292826", "terrasse : vasque": "#4b4742", "terrasse : reflet": "#77726a", "cratère : reflet": "#969085"}
        split = ((48, 40), (48, 100))
        halves = lambda k: [Moitie(*split, -6 * k, -1, about=(34, 99), dy=k), Moitie(*split, 8 * k, 1, about=(62, 99), dy=k)]  # noqa: E731
        rubble = [Em("#77726a", 26, 92, 44, 99, "éboulis"), Em("#4b4742", 44, 94, 62, 99, "éboulis"), Em("#969085", 52, 90, 68, 99, "éboulis"),
                  Tm(1, "#a49d8f", [(29, 93), (38, 92)], "éboulis : lèvre"), Tm(1, "#a49d8f", [(55, 91), (64, 91)], "éboulis : lèvre"),
                  eclat("#a49d8f", (22, 99)), eclat("#77726a", (72, 99), -0.3), eclat("#4b4742", (48, 93), 0.2)]
        death = [F(dx=-2, coeur="h", cols=hot, add=vapeur([(48, 40, 4)])), F(coeur=-1, cols=cold, add=vapeur([(48, 42, 3)]) + [fente([(48, 50), (46, 70), (49, 98)], w=2)]),
                 F(coeur=-1, cols=cold, cut=halves(1)), F(coeur=-2, cols=cold, cut=halves(2), add=miettes("#969085", [(44, 96), (54, 95)])),
                 F(coeur=-2, cols=cold, cut=halves(4), under=rubble[:3]), self.vide(rubble), self.vide(rubble)]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=6),
            clip("telegraph", tele, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.08, 0.08, 0.08], events=[(0, "hit")]),
            clip("telegraph_jets", tj, durations=[0.14, 0.15, 0.16, 0.18]),
            clip("jets", jets, durations=[0.08, 0.1, 0.1, 0.12], events=[(0, "fire")]),
            clip("telegraph_vapeur", tv, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("vapeur", vap, durations=[0.07, 0.08, 0.1], events=[(0, "fire")]),
            clip("telegraph_colonnes", tcol, durations=[0.17, 0.18, 0.2, 0.22]),
            clip("colonnes", colonnes, durations=[0.1, 0.12, 0.13, 0.15], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=7),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.14, 0.16, 0.24, 0.4]),
        ]


emit(Geysire, __name__)
