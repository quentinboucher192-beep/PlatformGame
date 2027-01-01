"""Outremonde, les Galeries de poussière (champion 1) : La Mante de cendre (104x88, box 40x56), une mante religieuse de cendre
tassée, dressée, vue de profil : un abdomen large couché en arrière, fait de six anneaux gris qui se chevauchent (chacun son
reflet, son pli sombre, sa poussière), un corselet épais qui se dresse, une tête triangulaire et ses deux grands yeux de lueur
froide, deux faux repliées devant elle (la hanche, la cuisse épineuse, la lame dentée et son crochet pâle), quatre pattes à
cuisses ; le cœur de lueur dans le corselet, des traînées de poussière sur l'abdomen et le dos. Elle fauche de près (attack :
la lame se déplie), se rue faux levées (faux), lance ses volées et sa pluie de cendre (cendre), se défait dans le noir et se
refait derrière Nova (ombre). Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

GROUND = 86
FAUX = (59, 45)      # l'épaule : toute la faux tourne autour
GENOU = (87, 38)     # le bout de la cuisse : la lame s'y déplie


def _abdomen():
    """L'abdomen : une masse, son ventre sombre, six anneaux (pli, reflet, poussière)."""
    ms = [Pm(ASH[1], [(54, 58), (46, 54), (36, 53), (26, 55), (18, 59), (12, 64), (11, 67), (15, 69), (24, 72), (34, 73), (44, 71),
                      (52, 67), (55, 63)], "abdomen"),
          Pm(ASH[2], [(11, 67), (15, 69), (24, 72), (34, 73), (44, 71), (52, 67), (55, 63), (50, 64), (42, 67), (32, 68), (22, 67), (14, 66)],
             "abdomen : ventre")]
    # les plis entre les anneaux, du dos au ventre, un peu penchés
    plis = [(46, 54, 44, 70), (40, 53, 37, 72), (34, 53, 30, 73), (28, 54, 24, 72), (22, 57, 18, 70)]
    for k, (xa, ya, xb, yb) in enumerate(plis):
        ms.append(Tm(1, ASH[3], [(xa, ya + 1), ((xa + xb) / 2 - 1, (ya + yb) / 2), (xb, yb - 1)], "abdomen : pli"))
    # le reflet de chaque anneau, sur le dos
    for xa, xb in ((47, 52), (41, 45), (35, 39), (29, 33), (23, 27), (16, 21)):
        ms.append(Em(ASH[0], xa, 55 if xa > 20 else 60, xb, 57 if xa > 20 else 61, "abdomen : reflet"))
    ms += [Tm(1, DUST[1], [(44, 58), (36, 57), (30, 58)], "abdomen : poussière"),
           Tm(1, DUST[2], [(38, 61), (28, 61), (20, 63)], "abdomen : poussière"),
           Tm(1, DUST[3], [(42, 65), (34, 66)], "abdomen : poussière"),
           Tm(1, DUST[2], [(26, 66), (18, 65)], "abdomen : poussière"),
           Em(DUST[0], 45, 56, 46, 56, "abdomen : poussière"),
           Pm(ASH[3], [(11, 67), (8, 69), (13, 69)], "abdomen : pointe")]
    return ms


def _patte(tag, hanche, genou, pied, col, reflet, loin=False):
    """Une patte de marche : la cuisse épaisse, le genou, la jambe, le tarse et son pied."""
    hx, hy = hanche
    gx, gy = genou
    px, py = pied
    ms = [Pm(col, [(hx - 3, hy - 2), (hx + 3, hy - 2), (hx + 2, hy + 1), (gx + 2, gy), (gx, gy + 2), (gx - 2, gy + 1)], tag + " : cuisse"),
          Tm(2, col, [genou, ((gx + px) / 2, (gy + py) / 2 - 1)], tag + " : jambe"),
          Tm(1, ASH[3] if not loin else col, [((gx + px) / 2, (gy + py) / 2 - 1), (px, py - 1)], tag + " : tarse"),
          Em(reflet, gx - 1, gy - 1, gx, gy, tag + " : genou"),
          Pm(ASH[3], [(px - 1, py - 1), (px + 2, py - 1), (px + 2, py), (px - 1, py)], tag + " : pied")]
    if not loin:
        ms.insert(1, Tm(1, reflet, [(hx + (gx - hx) * 0.2, hy + (gy - hy) * 0.2 - 1), (hx + (gx - hx) * 0.75, hy + (gy - hy) * 0.75 - 1)],
                        tag + " : reflet"))
    return ms


def _faux(loin):
    """Une faux : la hanche, la cuisse (ses épines pâles devant), la lame repliée dentée et son crochet."""
    tag = "faux : loin" if loin else "faux"
    lame = "lame : loin" if loin else "lame"
    d = (-3, -3) if loin else (0, 0)
    c1, c2, c3 = (ASH[2], ASH[3], ASH[1]) if loin else (ASH[1], ASH[2], ASH[0])
    sp = SILK[2] if loin else DUST[0]
    o = lambda pts: [(x + d[0], y + d[1]) for x, y in pts]  # noqa: E731
    ms = [Pm(c1, o([(56, 43), (61, 42), (70, 53), (68, 58), (64, 56)]), tag + ", hanche"),
          Pm(c2, o([(56, 44), (64, 56), (68, 58), (62, 50)]), tag + ", ombre"),
          Tm(1, c3, o([(60, 43), (68, 53)]), tag + ", reflet"),
          Pm(c1, o([(64, 55), (68, 59), (72, 56), (88, 40), (87, 35), (83, 36)]), tag + ", cuisse"),
          Pm(c2, o([(64, 55), (68, 59), (72, 56), (88, 40), (76, 50)]), tag + ", ombre"),
          Tm(1, c3, o([(67, 54), (84, 37)]), tag + ", reflet")]
    # les épines de la cuisse, sur son bord avant, pointées vers la lame
    for k, (x, y) in enumerate([(74, 54), (77, 51), (80, 48), (83, 45)]):
        ms.append(Pm(sp if k % 2 == 0 else c3, o([(x - 1, y), (x + 1, y - 2), (x + 2, y + 2)]), tag + ", épine"))
    ms += [Pm(c2, o([(85, 35), (89, 36), (90, 40), (80, 53), (76, 56), (78, 50)]), lame),
           Tm(1, c1, o([(88, 38), (81, 48)]), lame + ", reflet")]
    for x, y in [(85, 44), (83, 46), (81, 49), (79, 51)]:
        ms.append(Pm(sp, o([(x, y), (x + 1, y + 1), (x - 2, y)]), lame + ", dent"))
    ms.append(Pm(SILK[1] if not loin else SILK[2], o([(76, 54), (79, 54), (74, 60), (73, 58)]), lame + ", crochet"))
    ms.append(Em(c3, *o([(86, 36)])[0], *o([(88, 38)])[0], tag + ", coude"))
    return ms


CORPS_DESSIN = """
P #625c6a 48,66 46,58 48,50 51,43 54,37 57,32 63,33 62,39 60,46 59,54 58,62 56,67 [corselet]
P #433e4c 48,66 46,58 48,50 51,43 54,37 57,32 55,40 52,48 51,58 53,66 [corselet : ombre]
T1 #8a8490 61,36 59,44 58,52 [corselet : reflet]
T1 #2c2834 49,62 48,56 [corselet : pli]
T1 #c4b49a 56,36 54,42 [corselet : poussière]
T1 #9c8c78 50,60 51,54 [corselet : poussière]
E #34345a 49,48 57,56 [logement du coeur]
E #c8d0ff 50,49 56,55 [coeur]
E #eef0ff 52,50 52,50 [point blanc]
"""

TETE_DESSIN = """
E #5a5c8c 56,23 61,29 [tête : oeil loin]
P #625c6a 55,30 58,26 64,23 71,24 73,28 69,34 66,40 62,41 58,36 [tête]
P #433e4c 58,36 62,41 66,40 69,34 64,35 60,33 [tête : ombre]
T1 #8a8490 59,27 64,25 [tête : reflet]
E #8e96d8 64,22 72,30 [tête : oeil]
E #c8d0ff 65,23 71,29 [tête : oeil, lueur]
E #eef0ff 66,24 67,25 [tête : oeil, reflet]
P #2c2834 61,39 66,39 64,43 [tête : mandibule]
T1 #8a8490 62,24 56,14 50,8 [antenne : gauche]
T1 #8a8490 66,23 68,12 74,6 [antenne : droite]
"""

PATTES_LOIN = (_patte("patte ar loin", (52, 66), (44, 73), (38, GROUND), ASH[2], ASH[1], loin=True)
               + _patte("patte av loin", (55, 65), (63, 64), (67, GROUND), ASH[2], ASH[1], loin=True))
PATTES_PRES = (_patte("patte ar près", (50, 66), (39, 74), (31, GROUND), ASH[1], ASH[0])
               + _patte("patte av près", (56, 65), (68, 66), (74, GROUND), ASH[1], ASH[0]))

MARKS_ALL = _faux(True) + PATTES_LOIN + _abdomen() + lis(CORPS_DESSIN) + lis(TETE_DESSIN) + PATTES_PRES + _faux(False)


def faux(deg, lame=0):
    """Les deux faux tournées de `deg` autour de l'épaule (négatif : levées) ; `lame` : la lame dépliée de tant de degrés."""
    out = []
    if lame:
        out.append(("lame", turn(GENOU, lame)))
    out.append((("faux", "lame"), turn(FAUX, deg)))
    return out


class Mante(Galerienne):
    ID = "mante_cendre"
    W, H = 104, 88
    BOX = (32, 30, 72, 86)          # x 32..72, y 30..86 : pivot [52, 86]
    MARKS = MARKS_ALL
    CORPS = ("abdomen", "corselet", "logement du coeur", "coeur", "point blanc", "tête", "antenne", "faux", "lame")

    def rangees(self):
        def marche(k):
            lift = ("patte av près", "patte ar loin") if k < 3 else ("patte av loin", "patte ar près")
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=[(lift, move(1, -2 if k % 3 == 1 else 0))] + faux((-4, 0, 4, 4, 0, -4)[k]),
                        add=[poussiere(DUST[2], [(70 if k < 3 else 34, GROUND - 1)])] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-3 * t, moves=faux(-25 * t, -20 * t))

        def frapper(t):
            deg, lame = {0.0: (-2, -58), 0.25: (0, -60), 0.5: (0, -58), 0.75: (3, -40), 1.0: (3, -10)}[t]
            add = [Tm(1, SILK[1], [(88, 30), (96, 44), (94, 62)], "fauchée", bare=True),
                   Tm(1, SILK[2], [(91, 28), (99, 44), (97, 64)], "fauchée", bare=True)] if t in (0.25, 0.5) else []
            return dict(tilt=1 if t <= 0.5 else 0, moves=faux(deg, lame), add=add)

        def armer_faux(t):
            return dict(tilt=-5 * t, dx=-2 * t, moves=faux(-45 * t, -30 * t) + [("*", scale((52, GROUND), 1, 1 - 0.05 * t))])

        def faux_(t):
            add = [poussiere(DUST[2], [(24, GROUND - 1), (32, GROUND - 2), (18, GROUND - 1)])] + nuage(DUST[3], (26, 82), 3) if t < 0.5 else []
            return dict(tilt=3 - 3 * t, dx=1 - t, moves=faux(-3 * t, -55 * (1 - t)), add=add)

        def armer_cendre(t):
            return dict(moves=faux(-30 * t) + [(("abdomen",), turn((52, 63), -8 * t))],
                        cols={"tête : oeil, lueur": GLOW[0]} if t >= 0.75 else {})

        def cendre(t):
            flocons = poussiere(DUST[0], [(round(78 + 12 * t), 24), (round(82 + 14 * t), 30), (round(80 + 10 * t), 18)]) if t < 1 else []
            return dict(moves=faux(20 - 20 * t), add=flocons + nuage(DUST[1], (76, 26), 4 + 3 * t)[:1] if t < 0.75 else flocons)

        def armer_ombre(t):
            return dict(moves=faux(-20 * t), keep={"*": 1 - 0.5 * t}, add=poussiere(ASH[1], [(40, 50), (62, 40), (30, 66)]))

        def ombre(t):
            if t < 0.5:
                return dict(keep={"*": 0.3 + t}, add=poussiere(ASH[1], [(36, 48), (66, 44), (24, 70), (58, 60)]))
            return dict(moves=faux(40 * (1 - t)), add=poussiere(DUST[2], [(40, GROUND - 1), (64, GROUND - 1)]))

        return self.rangs(marche, [("", armer, frapper, "hit"), ("faux", armer_faux, faux_, "fire"),
                                   ("cendre", armer_cendre, cendre, "fire"), ("ombre", armer_ombre, ombre, "fire")],
                          cri=lambda k: dict(moves=faux(-40 if 1 <= k <= 4 else 0, -30 if 1 <= k <= 4 else 0)))


emit(Mante, __name__)
