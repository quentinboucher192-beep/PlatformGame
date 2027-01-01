"""Outremonde, les Galeries de poussière (champion 4) : La Veuve de suie (104x96, box 52x44), une araignée noire comme la suie,
pendue à la voûte par un seul fil de soie, vue de face, tête en bas : le gros abdomen rond et luisant en haut (les bandes de
suie, les soies, le sablier sombre où luit le cœur de lueur), le céphalothorax dessous, ses huit yeux froids, ses deux
chélicères aux crochets pâles, ses pédipalpes, et huit longues pattes articulées ouvertes en couronne (les dernières tiennent
le fil). Elle plante ses crochets (attack), remonte puis se laisse tomber d'un coup sur Nova (descente), tend et lance ses
fils croisés, sa pluie de suie et sa cage de toile (toile). Elle vole (pendue). Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

CX = 52

# les pattes du côté droit (0 : l'avant .. 3 : l'arrière) : hanche, genou, tarse, pointe ; le côté gauche en miroir
JAMBES = [
    [(57, 63), (74, 52), (86, 64), (90, 78)],
    [(58, 61), (78, 42), (92, 50), (98, 60)],
    [(58, 58), (76, 34), (90, 30), (97, 36)],
    [(56, 56), (66, 30), (70, 16), (62, 10)],
]


def _miroir(p):
    return (2 * CX - p[0], p[1])


def _pattes():
    loin, pres = [], []
    for i, j in enumerate(JAMBES):
        for cote, pts in (("g", [_miroir(p) for p in j]), ("d", j)):
            tag = "patte %s%d" % (cote, i)
            h, k, t, b = pts
            ms = [Tm(3, ASH[3], [h, k], tag + " : cuisse"), Tm(1, ASH[1], [(h[0] + (k[0] - h[0]) * 0.2, h[1] + (k[1] - h[1]) * 0.2 - 1),
                                                                          (h[0] + (k[0] - h[0]) * 0.8, h[1] + (k[1] - h[1]) * 0.8 - 1)], tag + " : reflet"),
                  Tm(2, ASH[2], [k, t], tag + " : jambe"), Tm(1, ASH[3], [t, b], tag + " : tarse"),
                  Em(ASH[1], k[0] - 1, k[1] - 1, k[0] + 1, k[1] + 1, tag + " : genou"), Em(ASH[0], t[0], t[1], t[0], t[1], tag + " : articulation")]
            (loin if i >= 2 else pres).extend(ms)
    return loin, pres


LOIN, PRES = _pattes()

CORPS = """
T1 #ddd6ca 52,-40 52,27 [fil]
E #433e4c 34,24 70,58 [abdomen]
E #2c2834 36,40 70,58 [abdomen : ombre]
E #625c6a 38,27 62,46 [abdomen : reflet]
E #8a8490 42,29 50,35 [abdomen : lustre]
E #eef0ff 44,30 45,31 [abdomen : point de lumière]
T1 #2c2834 37,38 44,34 52,33 60,34 67,38 [abdomen : bande de suie]
T1 #2c2834 36,46 44,43 52,42 60,43 68,46 [abdomen : bande de suie]
T1 #7a6c5c 40,36 42,35 [abdomen : poussière]
T1 #7a6c5c 61,41 63,42 [abdomen : poussière]
T1 #2c2834 34,34 31,32 [abdomen : soie]
T1 #2c2834 70,34 73,32 [abdomen : soie]
T1 #2c2834 33,44 30,44 [abdomen : soie]
T1 #2c2834 71,44 74,44 [abdomen : soie]
P #34345a 45,44 59,44 52,50 59,56 45,56 52,50 [sablier]
E #433e4c 41,53 63,71 [céphalothorax]
E #625c6a 44,54 58,63 [céphalothorax : reflet]
E #2c2834 42,64 62,71 [céphalothorax : ombre]
E #34345a 47,47 57,53 [logement du coeur]
E #c8d0ff 48,48 56,52 [coeur]
E #eef0ff 50,49 50,49 [point blanc]
E #1a1820 46,61 58,67 [yeux]
E #8e96d8 48,62 49,63 [yeux : oeil]
E #8e96d8 55,62 56,63 [yeux : oeil]
E #8e96d8 51,61 52,62 [yeux : oeil]
E #5a5c8c 46,64 46,64 [yeux : oeil]
E #5a5c8c 58,64 58,64 [yeux : oeil]
E #eef0ff 48,62 48,62 [yeux : lustre]
E #eef0ff 55,62 55,62 [yeux : lustre]
T2 #433e4c 46,68 41,72 40,76 [palpe : gauche]
T2 #433e4c 58,68 63,72 64,76 [palpe : droite]
P #2c2834 46,68 51,68 51,74 48,77 [chélicère : gauche]
P #2c2834 53,68 58,68 56,77 53,74 [chélicère : droite]
T1 #ddd6ca 48,76 49,79 [chélicère : gauche, crochet]
T1 #ddd6ca 56,76 55,79 [chélicère : droite, crochet]
"""

DEVANT = ("patte g0", "patte d0", "patte g1", "patte d1")
ARRIERE = ("patte g2", "patte d2", "patte g3", "patte d3")
CORPS_SEL = ("abdomen", "sablier", "céphalothorax", "logement du coeur", "coeur", "point blanc", "yeux", "palpe", "chélicère")


def _cote(sel):
    return [s for s in sel if s.startswith("patte g")], [s for s in sel if s.startswith("patte d")]


def ouvrir(sel, deg):
    """Les pattes `sel` tournées de `deg` vers le haut (négatif : vers le bas), chaque côté en miroir autour de sa hanche."""
    g, d = _cote(sel)
    out = []
    if d:
        out.append((tuple(d), turn((58, 60), -deg)))
    if g:
        out.append((tuple(g), turn((46, 60), deg)))
    return out


def crochets(o):
    """Les chélicères écartées de `o` degrés."""
    return [("chélicère : gauche", turn((48, 68), o)), ("chélicère : droite", turn((56, 68), -o)),
            ("chélicère : gauche, crochet", turn((48, 68), o)), ("chélicère : droite, crochet", turn((56, 68), -o))]


def replier(k):
    """Toutes les pattes ramenées vers le corps d'une part `k`."""
    return [(tuple("patte %s%d" % (c, i) for c in "gd" for i in range(4)), toward((CX, 58), k))]


def toile(c, r, n=8, rot=0.0, col=SILK[1]):
    """Une toile : `n` rayons et deux cercles."""
    out = []
    for i in range(n):
        a = TAU * (i + rot) / n
        out.append(Tm(1, col, [c, (c[0] + r * math.cos(a), c[1] + r * math.sin(a))], "toile", bare=True))
    out.append(anneau(c, r * 0.5, SILK[2], 16, "toile"))
    out.append(anneau(c, r * 0.85, SILK[2], 20, "toile"))
    return out


class VeuveSuie(Galerienne):
    ID = "veuve_suie"
    W, H = 104, 96
    BOX = (26, 32, 78, 76)          # x 26..78, y 32..76 : pivot [52, 76]
    MARKS = LOIN + lis(CORPS) + PRES
    VOL = True
    SOL = 76

    def f(self, dx=0, dy=0, tilt=0.0, center=None, cut=None, **kw):
        """Une image ; quand elle se fend (la mort), son fil casse."""
        if cut is not None:
            kw.setdefault("hide", ("fil",))
        return Galerienne.f(self, dx, dy, tilt, center, cut, **kw)

    def rangees(self):
        def marche(k):
            sway = (-2, -1, 0, 2, 1, 0)[k]
            return dict(tilt=sway, center=(CX, 0), moves=ouvrir(("patte g0", "patte d1"), (4, 0, -4, 4, 0, -4)[k])
                        + ouvrir(("patte d0", "patte g1"), (-4, 0, 4, -4, 0, 4)[k]))

        def armer(t):
            return dict(dy=round(-2 * t), moves=ouvrir(DEVANT, 28 * t) + crochets(18 * t))

        def frapper(t):
            dip = {0.0: 6, 0.25: 7, 0.5: 5, 0.75: 2, 1.0: 0}[t]
            add = [Tm(1, SILK[0], [(40, 82), (52, 86), (64, 82)], "morsure", bare=True),
                   Tm(1, SILK[2], [(36, 78), (52, 84), (68, 78)], "morsure", bare=True)] if t in (0.0, 0.25) else []
            return dict(dy=dip, moves=ouvrir(DEVANT, -14 if t <= 0.5 else -4) + crochets(-6 if t <= 0.5 else 0), add=add)

        def armer_descente(t):
            glint = [Tm(1, SILK[0], [(CX, 4), (CX, 14)], "fil : tension", bare=True)] if t >= 0.5 else []
            return dict(dy=round(-6 * t), moves=replier(0.25 * t) + crochets(10 * t), add=glint,
                        cols={"yeux : oeil": GLOW[1]} if t >= 0.75 else {})

        def descente(t):
            dy = {0.0: 8, 0.25: 10, 0.5: 8, 0.75: 4, 1.0: 0}[t]
            lines = [Tm(1, SILK[2], [(30, 6), (30, 22)], "vitesse", bare=True), Tm(1, SILK[2], [(74, 4), (74, 20)], "vitesse", bare=True),
                     Tm(1, ASH[0], [(20, 14), (20, 26)], "vitesse", bare=True), Tm(1, ASH[0], [(84, 12), (84, 24)], "vitesse", bare=True)] if t <= 0.25 else []
            impact = nuage(ASH[1], (30, 80), 4) + nuage(ASH[1], (74, 80), 4) if t in (0.25, 0.5) else []
            return dict(dy=dy, moves=ouvrir(DEVANT, -20 if t <= 0.5 else -6) + crochets(-6 if t <= 0.25 else 0), add=lines + impact)

        def armer_toile(t):
            fils = [Tm(1, SILK[1], [(14, 20), (90, 20)], "fil tendu", bare=True), Tm(1, SILK[1], [(8, 40), (96, 40)], "fil tendu", bare=True)] if t >= 0.5 else []
            fils += [Tm(1, SILK[0], [(62, 10), (70, 16)], "soie", bare=True), Tm(1, SILK[0], [(42, 10), (34, 16)], "soie", bare=True)] if t >= 0.25 else []
            return dict(moves=ouvrir(ARRIERE, 10 * t) + ouvrir(DEVANT, 14 * t), add=fils,
                        cols={"yeux : oeil": GLOW[1]} if t >= 0.75 else {})

        def jeter(t):
            add = []
            if t < 1:
                add += toile((CX, 60), 14 + 22 * t, 8, 0.5 * t)
                add += [Tm(1, SILK[0], [(14, 14), (90, 86)], "fils croisés", bare=True), Tm(1, SILK[0], [(90, 14), (14, 86)], "fils croisés", bare=True)] if t < 0.5 else []
                add += poussiere(ASH[0], [(20, 30 + round(20 * t)), (34, 18 + round(24 * t)), (70, 22 + round(22 * t)), (86, 34 + round(20 * t))])
                add += poussiere(DUST[3], [(26, 44 + round(20 * t)), (78, 40 + round(22 * t))])
            return dict(moves=ouvrir(DEVANT, {0.0: -16, 0.25: -8, 0.5: -16, 0.75: -8, 1.0: 0}[t]), add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("descente", armer_descente, descente, "fire"),
                                   ("toile", armer_toile, jeter, "fire")],
                          repos=lambda k: dict(tilt=(0, 1, 2, 1, 0, -1)[k], center=(CX, 0),
                                               moves=ouvrir(DEVANT, (0, 2, 4, 2, 0, -2)[k])),
                          cri=lambda k: dict(moves=ouvrir(DEVANT, 30 if 1 <= k <= 4 else 0) + crochets(20 if 1 <= k <= 4 else 0)))


emit(VeuveSuie, __name__)
