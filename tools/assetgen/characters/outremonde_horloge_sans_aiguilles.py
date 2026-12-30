"""Outremonde, la Cité des engrenages: L'Horloge sans aiguilles (160x128, box 80x76), the guardian of the region, the one you count.

Its fiche: tools/assetgen/characters/atelier_outremonde/cite/fiches/horloge_sans_aiguilles.md (the drawing below is its « DESSIN »
as it is). A tall glass globe leaning forwards, its double heart inside, under a steel arch that carries five bells from the biggest
to the smallest; a long hammer, bent at 100°, RAISED in front like a fist; a short hammer behind; a brass base of two steps on three
claws, with a count wheel whose notches grow apart; two unequal weights hung in its back. No dial, no figure, no face, no hand.

The long hammer is a jointed piece (`marteau_long`): its first segment from the shoulder (the front end of the arch) to the elbow,
the elbow, then the forearm and the head, which turn together; a pose gives the elbow and the centre of the head. The short hammer
turns round its foot on the arch (`marteau_court`). The body crouches (`corps`) under the front end of the arch, which stays where
it is: the long hammer hangs from it.

THE RULE OF THE HAMMER (fiche, « RÈGLE FERME DE DESSIN »): no pixel of the arch, an arm, the elbow or a hammer below the row 41 for
x >= 114, in every frame of every clip but pile 0 to 2 and the death; the script CHECKS it (the build stops).

Hit parts (`cv.tag`, tools/assetgen/hitparts.py, profile « rig »): verre, cœur, arche, marteaux, socle, poids; every mark of a frame
is drawn with the part its label belongs to (`partie`), the effects (flashes, dust, waves) with none.
"""
import cmath

import om_kit_cite as kit
from om_kit_cite import *  # noqa: F401,F403

DESSIN = """
corde du grand poids : T1 #8c7561 24,46 24,66
grand poids, un fuseau d'acier : P #384353 20,66 28,66 30,72 29,92 24,97 19,92 18,72
bord clair du grand poids : T1 #8393a8 21,68 20,90
corde du petit poids : T1 #6e5a4a 14,44 14,58
petit poids : P #5d6b80 11,58 17,58 19,63 17,78 14,81 10,77 9,63
lueur du réverbère sur le petit poids : T1 #e8b878 9,63 10,77
griffe arrière du socle : P #384353 36,112 48,112 46,124 34,124
griffe du milieu : P #384353 68,113 78,113 76,124 64,124
griffe avant : P #384353 96,112 106,112 110,124 98,124
dos des griffes : T1 #8393a8 37,113 35,122
socle, marche du bas : P #4f3c22 32,114 34,106 110,106 112,114
socle, marche du haut : P #7d6236 37,106 39,99 105,99 107,106
trappe des petites heures, une porte basse dans le socle, devant : P #22303a 88,113 88,104 97,104 97,113
bord clair de la trappe : T1 #c4a868 88,104 97,104
nez de la marche du haut : T1 #c4a868 39,99 105,99
nez de la marche du bas : T1 #a3854b 34,106 110,106
lueur du réverbère sur le socle : T1 #e8b878 37,105 39,99
verre du globe, une cloche haute qui penche vers l'avant : P #3b4f5c 43,99 41,76 44,58 53,46 67,40 83,42 95,52 101,68 102,99
fond du globe, dans l'ombre : P #22303a 49,99 48,78 51,62 59,52 70,47 81,49 90,57 95,70 96,99
colonne d'acier dans le globe : T3 #5d6b80 56,99 56,64
traverse d'acier : T2 #5d6b80 56,64 89,62
jour dans le globe, entre la colonne et le ressort : EFFACE P 59,88 59,75 62,69 68,66 68,88
ressort spiral, ouvert, un tour et demi : T1 #c4a868 75,90 70,85 71,77 78,74 83,79 81,85 76,84
liseré du cœur, losange du haut : P #4a1060 94,58 100,67 94,76 88,67
cœur, losange du haut : P #ea5cff 95,57 101,66 95,75 89,66
centre du losange du haut : P #fbe6ff 95,62 98,66 95,70 92,66
liseré du cœur, losange du bas : P #4a1060 94,78 100,87 94,96 88,87
cœur, losange du bas : P #ea5cff 95,77 101,86 95,95 89,86
centre du losange du bas : P #fbe6ff 95,82 98,86 95,90 92,86
reflet du verre, long, à l'arrière : T2 #8aa3ab 46,90 45,76 48,62 55,52
reflet du verre, court, à l'avant : T1 #b4c6c8 97,68 99,80
fêlure du verre : T1 #b4c6c8 90,99 93,93 91,88 95,83
cerclage du globe : T2 #a3854b 42,98 103,98
roue de compte, sa jante, devant le socle : E #4f3c22 52,94 78,120
roue de compte, son voile : E #a3854b 55,97 75,117
entaille 1 de la roue : EFFACE P 64,92 67,92 67,98 64,98
entaille 2, plus loin : EFFACE P 75,99 79,101 77,104 73,102
entaille 3, plus loin encore : EFFACE P 73,113 76,116 73,119 70,115
entaille 4, la plus éloignée : EFFACE P 51,108 55,107 56,111 52,112
moyeu de la roue : px #a9b6c6 64,106 65,106 64,107 65,107
arche : une poutre courbe, plus haute à l'arrière : T5 #384353 37,101 31,78 29,54 36,36 54,27 82,25 106,31 116,37
arête de l'arche : T1 #8393a8 34,38 54,25 82,23 107,29
lueur du réverbère sur l'arche : T1 #e8b878 34,99 28,78 26,54 32,38
console des poids : T3 #5d6b80 29,46 12,44
crête couchée, lame 1 : T2 #74459a 38,34 24,30
crête couchée, lame 2 : T2 #4c2a66 35,38 21,35
crête couchée, lame 3 : T2 #74459a 32,44 20,40
crête couchée, lame 4 : T2 #4c2a66 30,50 20,50
crête couchée, lame 5 : T2 #74459a 30,56 22,60
timbre 1, le plus gros, la coupe : P #7d6236 40,25 41,16 43,9 49,8 52,8 58,10 59,16 61,25
timbre 1, le plus gros, bord éclairé : T1 #c4a868 41,23 43,10 49,8
timbre 1, le plus gros, lèvre d'émail : T1 #b9b3a6 40,25 61,25
timbre 2, la coupe : P #4f3c22 64,24 65,18 67,13 70,12 73,12 76,14 77,18 79,24
timbre 2, bord éclairé : T1 #a3854b 65,22 67,14 70,12
timbre 2, lèvre d'émail : T1 #b9b3a6 64,24 79,24
timbre 3, la coupe : P #7d6236 83,24 84,19 86,15 87,14 90,14 91,16 92,19 94,24
timbre 3, bord éclairé : T1 #c4a868 84,22 86,16 87,14
timbre 3, lèvre d'émail : T1 #b9b3a6 83,24 94,24
timbre 4, la coupe : P #4f3c22 97,27 98,23 100,20 100,19 103,19 103,21 104,23 106,27
timbre 4, bord éclairé : T1 #a3854b 98,25 100,21 100,19
timbre 4, lèvre d'émail : T1 #b9b3a6 97,27 106,27
timbre 5, le plus petit, la coupe : P #7d6236 110,33 111,30 113,28 112,27 115,27 114,29 115,30 117,33
timbre 5, le plus petit, bord éclairé : T1 #c4a868 111,31 113,29 112,27
timbre 5, le plus petit, lèvre d'émail : T1 #b9b3a6 110,33 117,33
bras du marteau long, premier segment, presque à plat : T4 #5d6b80 115,37 135,36
bras du marteau long, second segment, debout : T4 #5d6b80 135,36 138,25
arête du bras : T1 #a9b6c6 116,36 133,35
coude, un angle de 100 degrés : E #a3854b 132,33 139,40
tête du marteau long, un bloc d'acier levé, face d'émail devant : P #384353 129,11 146,8 149,24 132,27
face d'émail du marteau : P #b9b3a6 146,8 150,7 153,23 149,24
fêlure de la face : T1 #4a443f 148,11 150,15 149,20
arête de la tête : T1 #8393a8 129,11 146,8
bras du marteau court, il monte derrière : T3 #5d6b80 34,40 27,28 28,17
tête du marteau court : P #384353 20,12 31,9 33,16 22,19
arête du marteau court : T1 #8393a8 20,12 31,9
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T2 #a071c4 38,33 34,14 ; lame 2 T2 #74459a 34,36 24,18 ; lame 3 T2 #a071c4 31,41 15,27 ; lame 4 T2 #74459a 29,48 10,38 ; lame 5 T2 #a071c4 28,56 9,52.
"""

# ------------------------------------------------------------------ the pieces, by their labels
POIDS_G = ("corde du grand poids", "grand poids", "bord clair du grand poids")
POIDS_P = ("corde du petit poids", "petit poids", "lueur du réverbère sur le petit poids")
CONSOLE = "console des poids"
GRIFFES = {"arrière": ("griffe arrière", "dos des griffes"), "milieu": ("griffe du milieu",), "avant": ("griffe avant",)}
GRIFFE_ALL = GRIFFES["arrière"] + GRIFFES["milieu"] + GRIFFES["avant"]
SOCLE = ("socle, marche", "trappe des petites heures", "bord clair de la trappe", "nez de la marche", "lueur du réverbère sur le socle")
ROUE = ("roue de compte", "entaille", "moyeu")
VERRE_G = ("verre du globe", "fond du globe", "colonne d'acier", "traverse", "jour dans le globe", "ressort spiral, ouvert",
           "reflet du verre", "fêlure du verre", "cerclage")
HEART = ("liseré du cœur", "cœur", "centre du losange")
ARCHE = ("arche", "arête de l'arche", "lueur du réverbère sur l'arche")
CRETE = "crête"
LONG_SEG1 = ("bras du marteau long, premier", "arête du bras")
LONG_SEG2 = "bras du marteau long, second"
COUDE = "coude"
LONG_HEAD = ("tête du marteau long", "face d'émail du marteau", "fêlure de la face", "arête de la tête")
LONG = LONG_SEG1 + (LONG_SEG2, COUDE) + LONG_HEAD
COURT = ("bras du marteau court", "tête du marteau court", "arête du marteau court")
TIMBRE_X = {1: 50.5, 2: 71.5, 3: 88.5, 4: 101.5, 5: 113.5}     # the middle of each bell's enamel lip
TIMBRE_Y = {1: 25, 2: 24, 3: 24, 4: 27, 5: 33}


def timbre(k):
    return "timbre %d" % k


# the rest geometry of the long hammer: shoulder, elbow (the centre of the « coude »), head centre, where the forearm meets the head
S0, E0, H0, A0 = (115.0, 37.0), (135.5, 36.5), (139.0, 17.5), (138.0, 25.0)
ROUE_C = (65, 107)            # the centre of the count wheel
GLOBE_C = (72, 70)            # the middle of the globe, for the arcs that follow its edge
NO_LOWER = (41, 114)          # the rule of the hammer: nothing of these parts below y 41 for x >= 114

PARTS = (  # label prefix -> hit part (the first that matches); None: an effect, drawn without a part
    (("liseré du cœur", "cœur", "centre du losange"), "cœur"),
    (("verre", "fond du globe", "colonne d'acier", "traverse", "jour dans le globe", "ressort spiral", "reflet du verre", "fêlure du verre",
      "cerclage", "brin mou", "trou du globe"), "verre"),
    (("griffe", "dos des griffes", "socle", "trappe", "bord clair de la trappe", "nez de la marche", "lueur du réverbère sur le socle",
      "roue de compte", "entaille", "moyeu"), "socle"),
    (("arche", "arête de l'arche", "lueur du réverbère sur l'arche", "crête", "timbre"), "arche"),
    (("bras du marteau", "arête du bras", "coude", "tête du marteau", "face d'émail du marteau", "fêlure de la face", "arête de la tête",
      "arête du marteau court"), "marteaux"),
    (("corde du", "grand poids", "petit poids", "bord clair du grand poids", "lueur du réverbère sur le petit poids", "console", "poids couché"), "poids"),
    (("effet", "écaille"), None),
)


def partie(label):
    for prefixes, name in PARTS:
        if label.startswith(prefixes):
            return name
    fail("horloge_sans_aiguilles: the mark %r belongs to no hit part" % label)


def _c(q):
    return complex(q[0], q[1])


def similitude(p0, p1, q0, q1):
    """The similarity (turn + scale + move) that takes p0 to q0 and p1 to q1."""
    a, b, c, d = _c(p0), _c(p1), _c(q0), _c(q1)
    k = (d - c) / (b - a)

    def f(q):
        z = c + (_c(q) - a) * k
        return (z.real, z.imag)
    return f


def rigide(c0, c1, th):
    """Turned by `th` radians round c0 (clockwise on the screen), then c0 carried to c1."""
    r = cmath.exp(1j * th)

    def f(q):
        z = _c(c1) + (_c(q) - _c(c0)) * r
        return (z.real, z.imag)
    return f


def marteau_long(S=S0, E=E0, H=H0, th=None):
    """The moves of the long hammer: shoulder S, elbow E, head centre H; th the turn of the head (radians, clockwise; by default the
    turn of the line elbow-head from its rest)."""
    if th is None:
        th = cmath.phase(_c(H) - _c(E)) - cmath.phase(_c(H0) - _c(E0))
    head = rigide(H0, H, th)
    attach = head(A0)
    return [(LONG_SEG1, similitude(S0, E0, S, E)), (COUDE, decale(E[0] - E0[0], E[1] - E0[1])),
            (LONG_SEG2, similitude((135, 36), (138, 25), E, attach)), (LONG_HEAD, head)]


def marteau_court(deg=0.0, ext=0.0):
    """The moves of the short hammer: turned by `deg` round its foot (34, 40) (below 0: back), lengthened by `ext` px along itself."""
    b = (34.0, 40.0)
    ux, uy = (28 - 34) / 23.77, (17 - 40) / 23.77

    def longer(q):
        t = min(1.0, max(0.0, math.hypot(q[0] - b[0], q[1] - b[1]) / 23.77))
        return (q[0] + ext * ux * t, q[1] + ext * uy * t)
    return [(COURT, enchaine(longer, tourne(b, deg)))]


def dans_la_jante(q, r=13.0):
    """A point of a notch turned with the wheel, brought back inside its rim (the fiche's notches bite 1 or 2 px past it at rest:
    turned, they would cut the base)."""
    dx, dy = q[0] - ROUE_C[0], q[1] - ROUE_C[1]
    d = math.hypot(dx, dy)
    k = min(1.0, r / d) if d else 1.0
    return (ROUE_C[0] + dx * k, ROUE_C[1] + dy * k)


def arcs_globe(a0, a1, r=34, label="effet, arc autour du globe"):
    """A 1-px arc #ea5cff that follows the edge of the globe, outside it, from the angle a0 to a1 (degrees, 0 ahead, 90 below)."""
    pts = []
    n = max(2, int(abs(a1 - a0) / 6))
    for k in range(n + 1):
        a = math.radians(a0 + (a1 - a0) * k / n)
        x, y = GLOBE_C[0] + r * math.cos(a), GLOBE_C[1] + (r + 2) * math.sin(a)
        pts.append((entier(x), min(entier(y), 101)))
    return [Tm(1, COEUR, pts, label, nu=True)]


def cercle(c, r, a0, a1, col=COEUR, coupe=0, label="effet, onde"):
    """A 1-px arc of a circle (degrees, 0 ahead, 90 below); coupe: cut in that many strokes."""
    out = []
    n = max(6, int(abs(a1 - a0) / 8))
    pts = [(entier(c[0] + r * math.cos(math.radians(a0 + (a1 - a0) * k / n))), entier(c[1] + r * math.sin(math.radians(a0 + (a1 - a0) * k / n))))
           for k in range(n + 1)]
    if not coupe:
        return [Tm(1, col, pts, label, nu=True)]
    step = len(pts) / float(coupe)
    for k in range(coupe):
        part = pts[int(k * step): int(k * step + step * 0.6) + 1]
        if len(part) >= 2:
            out.append(Tm(1, col, part, label, nu=True))
    return out


def eclat(c, n, col=CENTRE, label="effet, éclat"):
    """A flash of n px at the point c: a small star of 1-px strokes (n: its span)."""
    x, y = c
    h = max(1, n // 2)
    if n <= 3:
        return [Px(col, [(x, y), (x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)][:max(1, n + 2)], label)]
    d = max(1, entier(h * 0.6))
    return [Tm(1, col, [(x - h, y), (x + h, y)], label, nu=True), Tm(1, col, [(x, y - h), (x, y + h)], label, nu=True),
            Tm(1, col, [(x - d, y - d), (x + d, y + d)], label, nu=True), Tm(1, col, [(x - d, y + d), (x + d, y - d)], label, nu=True)]


def eclat_sol(x0, x1, y=123, col=CENTRE, troue=False, label="effet, éclat au sol"):
    """The flash of a blow on the ground: a flat wedge from x0 to x1, its middle 3 px high; troue: torn in the middle."""
    m = (x0 + x1) // 2
    if troue:
        return [Pm(col, [(x0, y), (m - 4, y - 1), (m - 4, y)], label), Pm(col, [(m + 4, y), (m + 4, y - 1), (x1, y)], label)]
    return [Pm(col, [(x0, y), (m - 4, y - 3), (m + 4, y - 3), (x1, y)], label)]


class Horloge(Bete):
    ID = "horloge_sans_aiguilles"
    REGION = "cite"
    W, H = 160, 128
    BOX = (32, 48, 112, 124)            # pivot [72, 124]
    DESSIN = DESSIN

    # ------------------------------------------------------------------ one frame
    def f(self, dx=0, dy=0, tilt=0.0, center=None, coeur="repos", crete=0.0, moves=(), cols=None, hide=(), add=(), under=(),
          marques=None, terne=None, coeur_kw=None, ymin=2, entier=True, libre=False):
        """Bete.f, each mark drawn with its hit part (cv.tag), and the rule of the hammer checked unless `libre` (pile 0-2, death)."""
        c = center or ((self.BOX[0] + self.BOX[2]) // 2, self.BOX[3])
        cv = cadre(self.W, self.H, dx, dy, tilt, c)
        kw = dict(gonfle=2)
        kw.update(coeur_kw or {})
        marks = kit._flat(under) + self.marques(coeur, crete, terne, kw, ymin, marques) + kit._flat(add)
        hide = (hide,) if isinstance(hide, (str, int)) else tuple(hide)
        if coeur in ("chaud", "frappe"):  # the bar reads alone: the crack and the short glint of the glass go under it
            hide += ("reflet du verre, court", "fêlure du verre")
        kit._check_sels(marks, (("moves", [s for s, _ in moves]), ("cols", list(cols or ())), ("hide", list(hide))))
        bad = []
        for i, m in enumerate(marks):
            if any(picks(s, i, m) for s in hide):
                continue
            fs = [g for s, g in moves if picks(s, i, m)]
            for s, col in (cols or {}).items():
                if picks(s, i, m):
                    m = m.copy(col=col)
            part = partie(m.label)
            cv.tag = part
            mask = kit._raster(cv, m, enchaine(*fs) if fs else None, entier)
            if part in ("arche", "marteaux") and m.kind not in ("XP", "XE") and not libre and Canvas.SCALE == 1:
                if mask[NO_LOWER[0] + 1:, NO_LOWER[1]:].any():
                    bad.append(m.label)
        cv.tag = None
        if bad:
            fail("horloge_sans_aiguilles: the rule of the hammer: %s below y %d for x >= %d" % (", ".join(sorted(set(bad))), NO_LOWER[0], NO_LOWER[1]))
        return finish(cv)

    def clips(self):
        """Bete.clips, but in label mode (hitparts.py --rig-labels) the frames are in label colours: the colour check is for the sprites."""
        return self.rangees() if om.LABELS.on else super().clips()

    # ------------------------------------------------------------------ the poses
    def p(self, corps=0, ecrase=0, bx=0, griffes=None, lh=None, sh=(0.0, 0.0), roue=0.0, timbres=None, ploie=0, poids=None,
          globe=0, socle=0, moves=(), **kw):
        """One frame. corps: the body lower by that many px (below 0: higher), the claws bent or stretched, the front of the arch (and
        the long hammer on it) where it is; ecrase: the base squashed; bx: all but the claws moved forwards; griffes: {name: (dx, lift)};
        lh: the long hammer's pose (marteau_long's arguments); sh: (turn, lengthening) of the short hammer; roue: the wheel turned
        (degrees, forwards); timbres: {k: (rise, tilt degrees[, dx])}; ploie: the arch bends down in its middle; poids: the weights
        {dy, rg, rp (their swing, degrees, + = back), plat, haut}; globe / socle: those lower by that many px (below 0: higher)."""
        mv = list(moves)
        if roue:
            mv.append((("entaille", "moyeu"), enchaine(tourne(ROUE_C, roue), dans_la_jante)))
        if lh is not None:
            mv += marteau_long(**lh)
        if sh != (0.0, 0.0) and sh != (0, 0):
            mv += marteau_court(*sh)
        for k, v in (timbres or {}).items():
            rise, deg = v[0], v[1]
            ddx = v[2] if len(v) > 2 else 0
            mv.append((timbre(k), enchaine(tourne((TIMBRE_X[k], TIMBRE_Y[k]), deg), decale(ddx, -rise))))
        if ploie:
            mv.append((ARCHE, bombe(30, 118, -ploie)))
            for k in range(1, 6):
                mv.append((timbre(k), decale(0, entier(ploie * math.sin(math.pi * (TIMBRE_X[k] - 30) / 88.0)))))
        mv += self.poids(**(poids or {}))
        if globe:
            mv.append((VERRE_G + HEART, decale(0, globe)))
        if socle:
            mv.append((SOCLE + ROUE, decale(0, socle)))
        for name, (gdx, lift) in (griffes or {}).items():
            mv.append((GRIFFES[name], decale(gdx, -lift)))
        if ecrase:
            mv.append((SOCLE + ROUE, etire_haut(124, -ecrase, 99)))
            mv += self.descend(ecrase, claws=False)
        if corps:
            mv += self.descend(corps)
        if bx:
            mv.append((lambda lab: not lab.startswith(("griffe", "dos des griffes")), decale(bx, 0)))
        return self.f(moves=mv, **kw)

    pose = p

    @staticmethod
    def descend(n, claws=True):
        """The body n px lower (higher below 0), the front end of the arch kept in place (the long hammer hangs from it)."""
        down = decale(0, n)
        mv = [(POIDS_G + POIDS_P + (CONSOLE,) + VERRE_G + HEART + (CRETE,) + COURT, down), (ARCHE, selon_x(90, 114, 0, 0, n, 0))]
        if claws:
            mv += [(SOCLE + ROUE, down), (GRIFFE_ALL, etire_haut(124, -n, 112))]
        for k in range(1, 6):
            t = min(1.0, max(0.0, (114 - TIMBRE_X[k]) / 24.0))
            if entier(n * t):
                mv.append((timbre(k), decale(0, entier(n * t))))
        return mv

    @staticmethod
    def poids(dy=0, rg=0.0, rp=0.0, plat=False, haut=False):
        """The weights: dy lower (below 0: higher); rg / rp the big / small one swung back by that many degrees round its hook;
        plat: both lying level under the console (the top of the leap); haut: both standing above the console (the fall)."""
        mv = []
        if plat:
            mv += [(("grand poids", "bord clair du grand poids"), enchaine(tourne((24, 66), 90), decale(9, -8))),
                   ("corde du grand poids", lambda q: (q[0], 46 if q[1] < 50 else 57)),
                   (("petit poids", "lueur du réverbère sur le petit poids"), enchaine(tourne((14, 58), 90), decale(12, -9))),
                   ("corde du petit poids", lambda q: (q[0], 44 if q[1] < 50 else 48))]
        elif haut:
            mv += [(("grand poids", "bord clair du grand poids"), enchaine(tourne((24, 66), 180), decale(0, -24))),
                   ("corde du grand poids", lambda q: (q[0], 46 if q[1] < 50 else 43)),
                   (("petit poids", "lueur du réverbère sur le petit poids"), enchaine(tourne((14, 58), 180), decale(0, -16))),
                   ("corde du petit poids", lambda q: (q[0], 44 if q[1] < 50 else 42))]
        else:
            if rg:
                mv.append((POIDS_G, tourne((24, 46), rg)))
            if rp:
                mv.append((POIDS_P, tourne((14, 44), rp)))
        if dy:
            mv.append(((POIDS_G[1], POIDS_G[2], POIDS_P[1], POIDS_P[2]), decale(0, dy)))
            mv.append(((POIDS_G[0], POIDS_P[0]), lambda q, d=dy: (q[0], q[1] + d) if q[1] > 50 else q))
        return mv

    # ------------------------------------------------------------------ the clips
    def rangees(self):
        F = self.p
        T6 = [0.06, 0.17, 0.17, 0.06, 0.17, 0.17]
        TICKS = [(0, "sfx:story_tick"), (3, "sfx:story_tick")]
        LEVER = [(0, "sfx:lever"), (3, "sfx:lever")]

        def annonce(first, second, ev=TICKS, held=None):
            """The six frames of a telegraph of two beats: a notch, held (heart swollen), held (the upper diamond white); the second
            notch, held (comb erect, heart hot), the same pose shivering 1 px (heart strikes)."""
            a, b = dict(first), dict(second)
            return [F(crete="mi", **a), F(crete="mi", coeur="gonfle", **dict(a, **(held or {}))),
                    F(crete="mi", coeur="gonfle", coeur_kw=dict(haut="blanc"), **dict(a, **(held or {}))),
                    F(crete="mi", **b), F(crete=1, coeur="chaud", **b), F(crete=1, coeur="frappe", dx=1, **b)], T6, ev

        # L'heure pile: the long hammer arms in two notches, then falls on the ground in one
        pile_a = dict(lh=dict(E=(131, 31), H=(133, 14)))
        pile_b = dict(lh=dict(E=(122, 23), H=(124, 13)))       # the fiche's head at y 11 would leave the frame: brought back 2 px
        down = dict(lh=dict(E=(116, 72), H=(116, 113.5), th=math.pi), ecrase=2)
        dust = [Pm(EMAIL[3], [(96, 123), (100, 121), (104, 123)], "effet, poussière"), Pm(EMAIL[3], [(128, 123), (132, 121), (136, 123)], "effet, poussière")]
        chips = [Px(EMAIL[4], [(101, 116), (131, 114), (124, 110)], "écailles qui sautent")]
        up = dict(lh=dict(E=(131, 33), H=(126, 17)))
        vib = {k: (1, 0) for k in range(1, 6)}

        # La volée fêlée: the short hammer strikes bell 1, then bell 2
        hit1 = dict(sh=(18, 0))
        hit2 = dict(sh=(48, 8))
        back = dict(sh=(-25, 0))
        jump = {k: (3, 0) for k in range(2, 6)}
        jump1 = {k: (3, 0) for k in (1, 3, 4, 5)}

        # La roue de compte: notches of the wheel
        def roue_eclats(deg):
            out = []
            for (x, y) in ((65, 95), (77, 101), (73, 116), (53, 110)):
                q = tourne(ROUE_C, deg)((x, y))
                out += eclat((entier(q[0]), entier(q[1])), 3)
            return out

        # Les petites heures: the hatch opens on a violet light
        def trappe(h, col):
            return [Pm(col, [(88, 113), (88, 113 - h + 1), (97, 113 - h + 1), (97, 113)], "trappe des petites heures, ouverte")] if h else []
        appel_a = dict(lh=dict(E=(130, 32), H=(126, 17)))
        appel_b = dict(lh=dict(E=(126, 29), H=(115, 18)))
        touche = dict(lh=dict(E=(126, 29), H=(114, 17)))       # the head on the smallest bell (and in the 13th stroke)

        # Le saut de l'heure
        claws_in = {"arrière": (0, 3), "milieu": (0, 3), "avant": (0, 3)}
        claws_out = {"arrière": (0, -3), "milieu": (0, -3), "avant": (0, -3)}

        # La minute volée
        tight = [("ressort spiral, ouvert", echelle((77, 82), 0.7))]
        dark = {"verre du globe": VERRE[0], "fond du globe": ACIER[0]}
        arc_at = (-90, -30, 30, 90, 150, 210)

        # Le treizième coup
        treize_a = dict(lh=dict(E=(131, 32), H=(131, 14)), sh=(-25, 0))
        treize_b = dict(lh=dict(E=(127, 29), H=(123, 16)), sh=(-50, 0),
                        timbres={1: (0, 8), 2: (0, 8), 3: (0, -8), 4: (0, -8), 5: (0, -8)})
        strike2 = dict(touche, sh=(18, 0), ploie=2)

        def onde(t0, t1):
            """A 1-px wave #ea5cff along the top of the arch, from t0 to t1 of its length (0: the back foot, 1: the front end)."""
            pts = [(37, 101), (31, 78), (29, 54), (36, 36), (54, 27), (82, 25), (106, 31), (116, 37)]
            seg = [math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(pts, pts[1:])]
            tot = sum(seg)

            def at(t):
                d = t * tot
                for (a, b), s in zip(zip(pts, pts[1:]), seg):
                    if d <= s:
                        u = d / s
                        x, y = a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u
                        nx, ny = -(b[1] - a[1]) / s, (b[0] - a[0]) / s       # the normal, outwards (up and back)
                        return (entier(x - 4 * nx * (1 if ny < 0 else -1)), entier(y - 4 * abs(ny) - (0 if ny < 0 else 0)))
                    d -= s
                return pts[-1]
            n = 8
            return [Tm(1, COEUR, [at(t0 + (t1 - t0) * k / n) for k in range(n + 1)], "effet, onde sur l'arche", nu=True)]

        # the death
        glass = [Pm(VERRE[2], [(x, 123), (x + 2, 122), (x + 3, 123)], "verre brisé") for x in (40, 118, 150)]

        def tombe(k, deg, to):
            ms = [m for m in self.MARKS if m.label.startswith(timbre(k))]
            return piece_a_plat(ms, (TIMBRE_X[k], TIMBRE_Y[k]), deg, to, label="timbre tombé")
        fall4 = tombe(4, 40, (112, 64)) + tombe(5, 70, (124, 76))
        on_ground = tombe(4, 95, (133, 119)) + tombe(5, 100, (143, 121))
        on_ground23 = tombe(2, -12, (56, 124)) + tombe(3, 10, (120, 124))
        heavy = [m for m in self.MARKS if m.label.startswith(("grand poids", "bord clair du grand poids"))]
        light = [m for m in self.MARKS if m.label.startswith(("petit poids", "lueur du réverbère sur le petit poids"))]
        lying = piece_a_plat(heavy, (24, 97), -90, (36, 118), "poids couché") + piece_a_plat(light, (14, 81), -90, (30, 107), "poids couché")
        touch = [((POIDS_G[1], POIDS_G[2]), decale(0, 27)), ((POIDS_P[1], POIDS_P[2]), decale(0, 43)),
                 (POIDS_G[0], lambda q: (q[0], q[1] + 27) if q[1] > 50 else q), (POIDS_P[0], lambda q: (q[0], q[1] + 43) if q[1] > 50 else q)]
        sag = tourne((37, 101), 8.5)
        upper = VERRE_G + HEART + ARCHE + (CRETE, timbre(1), CONSOLE) + COURT + ("trou du globe", "verre fendu", "brin mou")
        burst = [Xm([(73, 39), (80, 39), (78, 45), (75, 45)], "trou du globe")]
        crack = [Tm(1, VERRE[0], [(90, 99), (93, 93), (91, 88), (95, 83), (92, 70), (94, 58), (88, 46)], "verre fendu"),
                 Tm(1, VERRE[4], [(91, 98), (94, 92), (92, 87), (96, 82), (93, 69), (95, 57), (89, 45)], "verre fendu, bord", nu=True)]
        hang = dict(S=(125, 49), E=(129, 70), H=(130, 96), th=math.pi)
        rest_h = dict(S=(129, 53), E=(131, 79), H=(132, 113.5), th=math.pi)   # from the front end of the sagged, askew arch
        dead = dict(coeur="eteint", libre=True)

        tp = annonce(pile_a, pile_b)
        tv = annonce(back, dict(sh=(-50, 0), timbres={1: (0, -10)}))
        tr = annonce(dict(roue=-30), dict(roue=-60, poids=dict(dy=-6)), LEVER)
        ta = annonce(dict(appel_a, add=trappe(3, VIOLET[2])), dict(appel_b, add=trappe(6, VIOLET[3])))
        ts = annonce(dict(corps=4), dict(corps=8, poids=dict(dy=-8)), LEVER)
        apart = dict(ecart=3)
        tm = ([F(crete="mi", coeur_kw=apart), F(crete="mi", coeur_kw=apart, moves=tight),
               F(crete="mi", coeur="gonfle", coeur_kw=dict(apart, haut="blanc"), moves=tight),
               F(crete="mi", coeur="chaud", cols=dark, moves=tight), F(crete=1, coeur="chaud", cols=dark, moves=tight),
               F(crete=1, coeur="frappe", dx=1, cols=dark, moves=tight)], T6, TICKS)
        return [
            clip("idle", [F(), F(coeur="tic", poids=dict(dy=1)), F(), F(coeur="tac"), F(timbres={1: (1, 0)}), F(coeur="tic", roue=45),
                          F(), F(coeur="tac")], fps=5),
            clip("walk", [F(griffes={"arrière": (-2, 4)}, bx=-2), F(griffes={"arrière": (3, 0)}, bx=-2, socle=1),
                          F(griffes={"arrière": (3, 0), "milieu": (-2, 4)}, bx=-2),
                          F(griffes={"arrière": (3, 0), "milieu": (3, 0)}, bx=-2, globe=-1),
                          F(griffes={"arrière": (3, 0), "milieu": (3, 0), "avant": (-2, 4)}, bx=-2),
                          F(griffes={"arrière": (3, 0), "milieu": (3, 0), "avant": (3, 0)}, bx=-2, poids=dict(rg=-3, rp=-4)),
                          F(griffes={"arrière": (3, 0), "milieu": (3, 0), "avant": (3, 0)}, bx=3, timbres=vib),
                          F(griffes={"arrière": (3, 0), "milieu": (3, 0), "avant": (3, 0)}, bx=3, timbres=vib)],
                 fps=10, events=[(1, "footstep"), (3, "footstep"), (5, "footstep")]),
            clip("telegraph_pile", tp[0], durations=tp[1], events=tp[2], loop=False),
            clip("pile", [F(crete=1, coeur="frappe", libre=True, add=eclat_sol(101, 131), **down),
                          F(crete=1, coeur="chaud", libre=True, timbres=vib, add=eclat_sol(101, 131, troue=True) + chips, **down),
                          F(crete="mi", coeur="chaud", libre=True, add=dust, **down),
                          F(crete="mi", coeur="gonfle", **up), F(crete="mi", timbres=vib), F()],
                 durations=[0.05, 0.07, 0.07, 0.07, 0.07, 0.07], events=[(0, "fire")], loop=False),
            clip("telegraph_volee", tv[0], durations=tv[1], events=tv[2], loop=False),
            clip("volee", [F(crete=1, coeur="frappe", timbres=jump, add=eclat((39, 15), 9), **hit1), F(crete=1, coeur="chaud", **back),
                           F(crete=1, coeur="gonfle", **back),
                           F(crete=1, coeur="frappe", timbres=jump1, add=eclat((63, 12), 9), **hit2), F(crete=1, coeur="chaud", **back),
                           F(crete=1, coeur="chaud", timbres={1: (1, 0)}, **back)],
                 durations=[0.06, 0.14, 0.20, 0.06, 0.14, 0.20], events=[(0, "fire")], loop=True),
            clip("telegraph_roue", tr[0], durations=tr[1], events=tr[2], loop=False),
            clip("roue", [F(crete=1, coeur="frappe", roue=45, add=roue_eclats(45)), F(crete=1, coeur="chaud", roue=45, poids=dict(dy=2)),
                          F(crete=1, coeur="chaud", roue=45, poids=dict(dy=2)),
                          F(crete=1, coeur="frappe", roue=90, add=roue_eclats(90)), F(crete=1, coeur="chaud", roue=90, poids=dict(dy=4)),
                          F(crete=1, coeur="chaud", roue=90)],
                 durations=T6, events=TICKS, loop=True),
            clip("telegraph_appel", ta[0], durations=ta[1], events=ta[2], loop=False),
            clip("summon", [F(crete=1, coeur="frappe", add=trappe(6, VIOLET[3]) + eclat((113, 25), 5), **touche),
                            F(crete=1, coeur="chaud", add=trappe(10, VERRE[0]) + cercle((113, 30), 7, 180, 360) + cercle((113, 30), 12, 170, 370)),
                            F(crete=1, coeur="chaud", add=trappe(10, VERRE[0]) + cercle((113, 30), 10, 170, 370, coupe=3) + cercle((113, 30), 15, 165, 375, coupe=3)),
                            F(crete="mi", coeur="gonfle", timbres={5: (0, 20)}, add=trappe(10, VERRE[0])),
                            F(crete="mi", timbres={5: (0, -10)}), F()],
                 durations=[0.05, 0.07, 0.07, 0.07, 0.07, 0.07], events=[(0, "fire")], loop=False),
            clip("telegraph_saut", ts[0], durations=ts[1], events=ts[2], loop=False),
            clip("saut", [F(crete=1, coeur="frappe", corps=-4, poids=dict(dy=6)),
                          F(crete=1, coeur="chaud", griffes=claws_in, poids=dict(rg=20, rp=14)),
                          F(crete=1, coeur="chaud", griffes=claws_in, poids=dict(plat=True)),
                          F(crete=1, coeur="chaud", griffes=claws_out, poids=dict(haut=True)),
                          F(crete=1, coeur="frappe", corps=5, add=eclat_sol(42, 102)),
                          F(crete="mi", corps=2)],
                 durations=[0.08, 0.30, 0.34, 0.28, 0.08, 0.12], events=[(0, "fire")], loop=False),
            clip("telegraph_minute", tm[0], durations=tm[1], events=tm[2], loop=False),
            clip("minute", [F(crete=1, coeur="chaud", cols=dark, add=arcs_globe(a - 25, a + 25)) for a in arc_at],
                 durations=[0.07] * 6, loop=True),
            clip("telegraph_treize", [F(crete="mi", **treize_a), F(crete="mi", coeur="gonfle", **treize_a),
                                      F(crete="mi", coeur="gonfle", **treize_b), F(crete=1, coeur="chaud", **treize_b),
                                      F(crete=1, coeur="chaud", cols={"cœur, barre": COEUR}, **treize_b),
                                      F(crete=1, coeur="frappe", dx=1, **treize_b)],
                 durations=[0.06, 0.34, 0.06, 0.34, 0.40, 0.40], events=[(0, "sfx:story_tick"), (2, "sfx:story_tick")], loop=False),
            clip("treize", [F(crete=1, coeur="frappe", add=eclat((39, 15), 9) + eclat((113, 25), 5), **strike2),
                            F(crete=1, coeur="chaud", add=onde(0.35, 0.48) + onde(0.56, 0.7)),
                            F(crete=1, coeur="chaud", add=onde(0.0, 0.12) + onde(0.88, 0.99)),
                            F(crete="mi", coeur="gonfle", timbres=vib), F(crete="mi"), F()],
                 durations=[0.05, 0.07, 0.07, 0.07, 0.07, 0.07], events=[(0, "fire")], loop=False),
            clip("roar", [F(crete="mi", lh=dict(E=(134, 33), H=(139, 14)), sh=(-25, 0)),
                          F(crete="mi", lh=dict(E=(134, 33), H=(139, 14)), sh=(-25, 0), timbres={1: (4, 0), 2: (4, 0)}),
                          F(crete=1, coeur="frappe", lh=dict(E=(134, 33), H=(139, 14)), sh=(-25, 0), timbres={k: (4, 0) for k in range(1, 6)}),
                          F(crete=1, coeur="frappe", roue=180), F(crete=1, coeur="frappe", roue=180,
                                                                  add=[e for k in range(1, 6) for e in eclat((entier(TIMBRE_X[k]), TIMBRE_Y[k] - 13 + (k > 3) * 4), 5)]),
                          F(crete=1, coeur="chaud", roue=180, poids=dict(dy=10)), F(crete=1, coeur="chaud", roue=180, dx=1),
                          F(coeur="gonfle")],
                 durations=[0.10, 0.10, 0.20, 0.10, 0.10, 0.10, 0.10, 0.20], loop=False),
            clip("hurt", self.hurt_type(ecaille=(52, 27)), durations=[0.08, 0.14]),
            clip("death", [blanchi(F(libre=True)), F(dx=1, roue=45, libre=True), F(roue=45, **dead),
                           F(roue=45, hide="ressort spiral, ouvert", add=burst + ressort_spiral((77, 84), 68, larg=5, spires=4), **dead),
                           F(roue=45, hide=("ressort spiral, ouvert", "fêlure du verre", timbre(4), timbre(5)),
                             add=burst + crack + ressort_spiral((77, 84), 60, larg=5, spires=4) + fall4, **dead),
                           F(roue=104, hide=("ressort spiral, ouvert", "fêlure du verre", timbre(4), timbre(5)), lh=hang,
                             moves=[(ARCHE + (CRETE, timbre(1), timbre(2), timbre(3), CONSOLE) + COURT, sag)] + touch,
                             add=burst + crack + ressort_spiral((77, 84), 30, larg=5, spires=3) + on_ground, **dead),
                           F(roue=104, hide=("ressort spiral, ouvert", "fêlure du verre") + POIDS_G + POIDS_P + tuple(timbre(k) for k in range(2, 6)), lh=rest_h,
                             moves=[(ARCHE + (CRETE, timbre(1), CONSOLE) + COURT, sag), (upper, tourne((72, 100), 5))],
                             add=burst + crack + brin_mou((77, 50), 8, 0) + lying + on_ground + on_ground23 + glass, **dead),
                           F(roue=104, hide=("ressort spiral, ouvert", "fêlure du verre") + POIDS_G + POIDS_P + tuple(timbre(k) for k in range(2, 6)), lh=rest_h,
                             moves=[(ARCHE + (CRETE, timbre(1), CONSOLE) + COURT, sag), (upper, tourne((72, 100), 5))],
                             add=burst + crack + brin_mou((77, 50), 8, 1) + lying + on_ground + on_ground23 + glass +
                             ecailles([(60, 124), (104, 124), (140, 124)]), **dead)],
                 durations=[0.08, 0.08, 0.22, 0.08, 0.09, 0.09, 0.13, 0.13], loop=False),
        ]


emit(Horloge, __name__)
