"""Outremonde, le Cœur de l'Outremonde (a lord of the place): Le Caillot (112x104, box 50x46), a clot of blood as big as a barrel
that floats in the Heart and stops everything up. A mass of dark clotted blood, lumpy, glossy where the light catches it,
bound by two braids of the threads crossing over it and hung by three threads whose frayed ends rise above it (they bristle in
every announce); through a split of its front the orchid heart beats in its chamber; a slit on its side opens to spit. It
strikes, throws lumps, draws in what passes, spits a black cloud (poison) and crashes down. Drawn by the kit om_kit_coeur
(pieces of om_kit_coeur_vol)."""
from om_kit_coeur_vol import *  # noqa: F401,F403

C = (56, 52)
CAILLE = ["#b04a5c", "#74365e", "#5e1f33", "#2c1f26", "#1a1024"]       # clotted blood: glint, cap, body, shadow
CAILLE2 = ["#74365e", "#5e1f33", "#441e3a", "#2c1f26", "#1a1024"]      # the darker lumps
LUMPS = [(38, 37, 8), (50, 32, 7), (62, 31, 9), (74, 39, 8), (33, 51, 7), (79, 53, 7), (36, 65, 8), (48, 71, 8), (63, 71, 9),
         (76, 65, 7), (44, 45, 5), (71, 49, 5), (57, 40, 5), (46, 58, 5), (68, 60, 5)]
HANGS = [((45, 32), (40, 22), (36, 14), "or"), ((57, 26), (58, 17), (56, 11), "blanc"), ((69, 32), (74, 22), (78, 15), "violet")]


def grumeau(x, y, r, ramp, glint):
    """One lump: its shadow under, its body, a small cap up and left, a glint on some."""
    out = [Em(ramp[3], x - r, y - r + 1, x + r, y + r + 1, "grumeau : ombre"), Em(ramp[2], x - r, y - r, x + r, y + r - 1, "grumeau : corps"),
           Em(ramp[1], x - r * 0.7, y - r * 0.8, x + r * 0.1, y - r * 0.1, "grumeau : reflet")]
    if glint:
        out.append(Em(ramp[0], x - r * 0.5, y - r * 0.6, x - r * 0.5 + 1, y - r * 0.6 + 1, "grumeau : éclat"))
    return out


def ceinture(c, rx, ry, deg, colours, sag=0.0, label="tresse", amp=1.2, waves=6):
    """A braid belted round its front: the front half of a tilted ring (centre c, radii rx, ry, turned by deg), one line per
    colour crossing the others as `fils` does."""
    a = math.radians(deg)
    ring = []
    for k in range(25):
        t = math.pi * k / 24
        x, y = rx * math.cos(t), ry * math.sin(t) + sag * math.sin(t)
        ring.append((c[0] + x * math.cos(a) - y * math.sin(a), c[1] + x * math.sin(a) + y * math.cos(a)))
    out = []
    for r, name in enumerate(colours):
        pts = []
        for k, (x, y) in enumerate(ring):
            t = k / 24
            (px, py), (qx, qy) = ring[max(0, k - 1)], ring[min(24, k + 1)]
            ln = math.hypot(qx - px, qy - py) or 1.0
            nx, ny = -(qy - py) / ln, (qx - px) / ln
            off = amp * math.sin(TAU * waves * t + TAU * r / len(colours))
            q = (round(x + nx * off), round(y + ny * off))
            if not pts or pts[-1] != q:
                pts.append(q)
        out.append(Tm(1, THREADS[name], pts, "%s : %s" % (label, name)))
    return out


def corps(ph=0.0, crete=0.0, maw=0.0, dull=False, swell=0.0, loose=0.0):
    """Its marks: `ph` the phase of its lumps' slow heave; `crete` 0 lying .. 1 bristling; `maw` 0..6 the side slit open; `swell`
    pixels its lumps push out; `loose` 0..1 its threads slackened (its death)."""
    ramp = CAILLE if not dull else PIERRE[1:] + [PIERRE[4]]
    out = []
    for k, (a, b, c, name) in enumerate(HANGS):  # the threads it hangs by, their frayed ends above
        lie = (b[0] + (b[0] - a[0]) * 0.8 + (5 if k == 1 else 0), b[1] + 3)
        tip = mix([lie], [c], crete)[0]
        mid = (b[0], b[1] + 6 * loose)
        tip = (tip[0], tip[1] + 14 * loose)
        pts = [a, (round(mid[0]), round(mid[1])), (round(tip[0]), round(tip[1]))]
        out += [Tm(2, KNOT, pts, "fil"), Tm(1, THREADS[name], pts, "fil : " + name)]
    out += masse(33, 30, 80, 76, ramp, "masse", eclat=False)
    dark = CAILLE2 if not dull else PIERRE[2:] + [PIERRE[4]] * 2
    for i, (x, y, r) in enumerate(LUMPS):  # the lumps, each heaving in its turn
        d = swell + 1.2 * math.sin(ph + 1.7 * i)
        dx, dy = x - C[0], y - C[1]
        n = math.hypot(dx, dy) or 1.0
        x, y = x + dx / n * d, y + dy / n * d
        out += grumeau(round(x), round(y), r, dark if i % 3 == 1 else ramp, i % 2 == 0)
    out += [Tm(1, ramp[3], [(40, 44), (46, 47), (50, 44)], "grumeau : pli"), Tm(1, ramp[3], [(62, 62), (68, 64), (72, 61)], "grumeau : pli"),
            Tm(1, ramp[3], [(42, 60), (38, 66)], "grumeau : pli"), Tm(1, FLESH[3], [(36, 44), (44, 40), (52, 42)], "fibrine"),
            Tm(1, FLESH[3], [(66, 76), (74, 72), (80, 66)], "fibrine")]
    # the split of its front, the heart in it
    out += [Pm(ramp[3], [(51, 44), (63, 43), (65, 52), (62, 61), (52, 61), (49, 53)], "fente : bord"),
            Pm(FLESH[3] if not dull else STONE[3], [(52, 46), (62, 45), (63, 52), (61, 59), (53, 59), (51, 53)], "fente"),
            Tm(1, FLESH[2] if not dull else STONE[2], [(53, 46), (61, 45)], "fente : chair")]
    out += coeur_en((57, 52), 4)
    # the two braids belted round it (slack at its death)
    sag = 6 * loose
    out += ceinture((56, 40), 23, 5, -8, ("or", "corail", "bleu"), sag)
    out += ceinture((56, 64), 24, 6, 6, ("turquoise", "vert", "soleil"), sag)
    # the slit of its side
    o = maw
    out += [Em(ramp[3], 74, 48 - o * 0.6, 82 + o * 0.3, 56 + o * 0.6, "bouche : lèvre")]
    if o > 0.5:
        out += [Em(CHAMBRE, 76, 50 - o * 0.6, 82 + o * 0.3, 54 + o * 0.6, "bouche"),
                Tm(1, FLESH[1], [(77, 51 - o * 0.5), (81 + o * 0.3, 52 - o * 0.2)], "bouche : chair")]
    else:
        out += [Tm(1, CHAMBRE, [(75, 52), (81, 52)], "bouche")]
    out += [Em(ramp[2], 53, 75, 57, 80, "goutte"), Em(ramp[1], 54, 76, 55, 77, "goutte : éclat")]
    return out


def nuage(i):
    """The black cloud spat from its slit, rolling out to the right."""
    out = []
    for k in range(min(i + 1, 3)):
        x = 88 + 6 * k + 2 * i
        r = 4 + 2 * k + (i > 1)
        out += bouffee((min(x, 108 - r), 52 + (-4, 4, -1)[k]), r, NOIR, "nuage")
    return out


def aspire(i):
    """What it draws in: short streaks of dust running toward its slit."""
    return [Tm(1, PALE[3], [(104 - 3 * i - 4 * k, 40 + 8 * k), (98 - 3 * i - 4 * k, 44 + 5 * k)], "aspiration") for k in range(3)]


def chute(i):
    """The speed lines of its crash, above it."""
    return [Tm(1, FLESH[2], [(42 + 10 * j + 2 * (i % 2), 4 + 3 * (j % 2)), (42 + 10 * j + 2 * (i % 2), 12 + 3 * (j % 2))], "vitesse") for j in range(4)]


def grumeaux(i):
    return [Em(CAILLE[2], 86 + 6 * k + 3 * i, 40 + 7 * k, 89 + 6 * k + 3 * i, 43 + 7 * k, "grumeau lancé") for k in range(3)]


class Caillot(Volant):
    ID = "caillot"
    W, H = 112, 104
    BOX = (31, 29, 81, 75)                  # x 31..81, y 29..75: pivot [56, 75]
    MARKS = corps()
    CENTER = C

    def rangees(self):
        F = self.f

        def fr(ph=0.0, crete=0.0, maw=0.0, dull=False, swell=0.0, loose=0.0, **kw):
            return F(marks=corps(ph, crete, maw, dull, swell, loose), **kw)
        sq = lambda sx, sy: [("*", scale(C, sx, sy))]  # noqa: E731
        idle = [fr(TAU * i / 6, coeur=1 if i == 1 else 0, swell=(0, 1, 0, 0.5, 0, 0)[i], dy=(0, -1, -1, 0, 1, 1)[i]) for i in range(6)]
        move_ = [fr(TAU * i / 6, dy=(0, -1, -2, -1, 0, 1)[i], tilt=4) for i in range(6)]
        tele = [fr(0.0, crete=0.5, swell=1, dx=-1), fr(0.5, crete=1, coeur=1, swell=2, dx=-2), fr(1.0, crete=1, coeur=2, swell=3, dx=-3),
                fr(1.0, crete=1, coeur=2, swell=3, dx=-3 + tremble(3, 4))]
        attack = [fr(1.5, crete=1, coeur=2, maw=4, dx=4, moves=sq(1.08, 0.94), add=grumeaux(0)), fr(2.0, crete=1, coeur=1, maw=3, dx=3, add=grumeaux(1)),
                  fr(2.5, dx=1, moves=sq(0.97, 1.03)), fr(3.0), fr(3.5)]
        tpl = [fr(0.0, crete=0.5, swell=1, dy=-1), fr(0.5, crete=1, coeur=1, swell=2, dy=-2, moves=sq(0.96, 1.04)),
               fr(1.0, crete=1, coeur=2, swell=3, dy=-3, moves=sq(0.94, 1.06)), fr(1.0, crete=1, coeur=2, swell=3, dy=-3, dx=tremble(3, 4), moves=sq(0.94, 1.06))]
        plonge = [fr(TAU * i / 4, crete=1, coeur=2 if i < 2 else 1, moves=sq(0.9, 1.1), dy=4, add=chute(i)) for i in range(4)]
        tn = [fr(0.0, crete=0.5, maw=2, swell=1), fr(0.5, crete=1, maw=4, coeur=1, swell=2, add=aspire(0)),
              fr(1.0, crete=1, maw=6, coeur=2, swell=3, add=aspire(1)), fr(1.0, crete=1, maw=6, coeur=2, swell=3, dx=tremble(3, 4), add=aspire(2))]
        nuage_ = [fr(0.5 * i, crete=1, maw=6, coeur=2 if i % 2 == 0 else 1, swell=2 - 0.5 * i, moves=sq(1.0 - 0.02 * (i % 2), 1.0), add=nuage(i)) for i in range(4)]
        recover = [fr(0.0, coeur=1, moves=sq(1.06, 0.94), dy=2), fr(0.5, moves=sq(1.03, 0.97), dy=2), fr(1.0, dy=1)]
        roar = [fr(0.0), fr(0.5, crete=1, maw=4, coeur=1, swell=2), fr(1.0, crete=1, maw=7, coeur=2, swell=3, add=nuage(0)),
                fr(1.5, crete=1, maw=7, coeur=2, swell=3, add=nuage(1)), fr(2.0, crete=0.5, maw=3, coeur=1, swell=1), fr(2.5)]
        hurt = [fr(0.0, dx=-2, coeur="h", maw=3, add=miettes(CAILLE[1], [(30, 26), (82, 28)])), fr(0.4, dx=-1)]
        drip = lambda k: [Em(CAILLE[2], 40 + 14 * j, 80 + 4 * k + 3 * (j % 2), 42 + 14 * j, 83 + 4 * k + 3 * (j % 2), "goutte") for j in range(4)]  # noqa: E731
        death = [fr(0.0, dx=-2, coeur="h", crete=1, maw=4, add=[fente([(44, 36), (56, 52), (70, 70)], CHAMBRE)]),
                 fr(0.5, dull=True, coeur=-1, loose=0.3, maw=2, dy=3, moves=sq(1.02, 0.98), add=drip(0)),
                 fr(1.0, dull=True, coeur=-1, loose=0.6, dy=6, moves=sq(1.06, 0.92), add=drip(1)),
                 fr(1.5, dull=True, coeur=-2, loose=1.0, dy=10, moves=sq(1.1, 0.86), add=drip(2)),
                 fr(1.5, dull=True, coeur=-2, loose=1.0, dy=14, moves=sq(1.14, 0.8), keep={"*": 0.6}),
                 fr(1.5, dull=True, coeur=-2, loose=1.0, dy=16, moves=sq(1.16, 0.76), keep={"*": 0.3}),
                 self.vide(poussiere(STONE[2], [(40, 100), (54, 100), (68, 100)])
                           + [Tm(1, THREADS[n], [(36 + 12 * i, 99), (43 + 12 * i, 99)], "fil") for i, n in enumerate(("or", "blanc", "violet", "corail"))])]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit"), (1, "fire")]),
            clip("telegraph_plonge", tpl, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("plonge", plonge, fps=14, loop=True, events=[(0, "hit")]),
            clip("telegraph_nuage", tn, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("nuage", nuage_, fps=10, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.24, 0.4], loop=False),
        ]


emit(Caillot, __name__)
