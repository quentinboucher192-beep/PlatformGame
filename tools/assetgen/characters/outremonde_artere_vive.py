"""Outremonde, le Cœur de l'Outremonde (a champion): L'Artère vive (136x64, box 60x26), an artery torn from the Heart that swims
in its air like a serpent. A long tube of dark red and pink, ringed at each joint by a braid of two threads, thicker toward its
head; its head is a valve of three fleshy cusps that open on a dark throat; a row of frayed thread ends along its back (they
bristle in every announce); its tail frays into three loose threads; the orchid heart beats in a chamber of its middle. It bites
in a dive (poison), whips its tail, and spits a jet of blood across the room. Drawn by the kit om_kit_coeur (pieces of
om_kit_coeur_vol): its body is drawn again at each phase of its wave."""
from om_kit_coeur_vol import *  # noqa: F401,F403
from om_kit_coeur_vol import _normal

N = 8                                    # points of the spine
RINGS = (("or", "corail"), ("bleu", "blanc"), ("turquoise", "soleil"), ("vert", "violet"), ("corail", "or"), ("blanc", "bleu"))


def corps(ph=0.0, amp=4.0, jaw=0.0, crete=0.0, y=33, lash=0.0, straight=0.0, dull=False):
    """Its marks: `ph`, `amp` its wave; `jaw` 0..6 the valve open; `crete` 0 lying .. 1 bristling; `lash` the tail thrown
    (pixels up); `straight` 0..1 the wave flattened (a dive)."""
    pts = vague(ph, amp * (1 - straight), N, 30, 100, y, grow=0.75)
    if lash:
        pts = [(x, yy - lash * max(0.0, 1 - i / 3.0)) for i, (x, yy) in enumerate(pts)]
    body = ROSE if not dull else PIERRE
    wall = SANG if not dull else PIERRE
    out = []
    tx, ty = pts[0]
    for k, name in enumerate(("or", "corail", "violet")):  # the tail frays into three threads
        a = (k - 1) * 4 + 3 * math.sin(ph + k)
        out.append(Tm(1, THREADS[name], [(tx + 1, ty), (tx - 6, ty + a * 0.5), (tx - 12, ty + a)], "queue : fil " + name))
    out.append(Tm(3, wall[3], [(tx + 2, ty), (tx - 4, ty)], "queue"))
    for i in range(N - 1):  # the tube, thicker toward the head
        w = 8 + i
        out += tube([pts[i], pts[i + 1]], w, wall if i % 2 else body, "tube%d" % i)
    for i in range(1, N - 1):  # at each joint a ring: a dark seam and a braid of two threads across the tube
        x, yy = pts[i]
        r = (8 + i) // 2 + 1
        (ax, ay), (bx, by) = pts[i - 1], pts[i + 1]
        nx, ny = _normal((ax, ay), (bx, by))
        a, b = (x + nx * r, yy + ny * r), (x - nx * r, yy - ny * r)
        out.append(Tm(2, body[4], [(round(a[0]), round(a[1])), (round(b[0]), round(b[1]))], "anneau"))
        out += fils((round(a[0]) + 1, round(a[1])), (round(b[0]) + 1, round(b[1])), RINGS[i - 1], w=1, label="anneau", waves=1, amp=1.0)
    for i in range(1, N - 1):  # the frayed ends of its back, lying back (crete 0) or bristling (1)
        x, yy = pts[i]
        r = (8 + i) // 2
        base = (round(x - 1), round(yy - r - 1))
        lie = (base[0] - 5, base[1] - 1)
        up = (base[0] - 1, base[1] - 5 - (i % 2))
        tip = mix([lie], [up], crete)[0]
        col = THREADS[ORDER[(2 * i + 1) % 8]]
        out.append(Tm(1, col, [base, (round(tip[0]), round(tip[1]))], "crête"))
    mx, my = pts[4]
    out += [Em(body[4], mx - 6, my - 6, mx + 6, my + 6, "chambre")] + coeur_en((mx, my), 4)
    hx, hy = pts[-1]
    hx += 3
    out += masse(hx - 9, hy - 10, hx + 6, hy + 10, body, "tête")
    # the valve: three cusps round the throat, seen from its side (a rim turned to the right)
    o = jaw
    out += [Em(wall[3], hx + 2, hy - 9 - o * 0.4, hx + 10 + o * 0.3, hy + 9 + o * 0.4, "valve : lèvre"),
            Em(body[1], hx + 3, hy - 8 - o * 0.4, hx + 9 + o * 0.3, hy + 8 + o * 0.4, "valve : bord"),
            Em(body[2], hx + 5, hy - 6 - o * 0.4, hx + 9 + o * 0.3, hy + 6 + o * 0.4, "valve : cuspide")]
    if o > 0.5:
        out += [Em(CHAMBRE, hx + 5, hy - 1 - o * 0.7, hx + 10 + o * 0.3, hy + 1 + o * 0.7, "gueule"),
                Tm(1, FLESH[0], [(hx + 7, hy - 1 - o * 0.6), (hx + 9 + o * 0.3, hy - o * 0.3)], "valve : dent"),
                Tm(1, FLESH[0], [(hx + 7, hy + 1 + o * 0.6), (hx + 9 + o * 0.3, hy + o * 0.3)], "valve : dent")]
    cusp = [((hx + 7, hy), (hx + 5 - o * 0.2, hy - 7 - o * 0.5)), ((hx + 7, hy), (hx + 5 - o * 0.2, hy + 7 + o * 0.5)),
            ((hx + 7, hy), (hx + 10 + o * 0.6, hy))]
    for k, (a, b) in enumerate(cusp):
        if o > 0.5 and k == 2:
            continue
        out.append(Tm(1, wall[3], [(round(a[0]), round(a[1])), (round(b[0]), round(b[1]))], "valve : couture"))
    out += [Tm(1, body[4], [(hx - 6, hy + 5), (hx - 2, hy + 7), (hx + 2, hy + 6)], "tête : pli"),
            Tm(1, body[4], [(hx - 7, hy - 4), (hx - 4, hy - 7)], "tête : pli")]
    return out


def jet(n, y=33, x0=112):
    """The jet of blood from the valve: a coral core in a sheath of blood, drops breaking off its end."""
    x1 = min(128, x0 + 8 + 6 * n)
    out = [Tm(7, SANG[3], [(x0, y), (x1, y)], "jet"), Tm(5, SANG[1], [(x0, y), (x1, y)], "jet"), Tm(2, SANG[0], [(x0 + 1, y - 1), (x1 - 2, y - 1)], "jet")]
    out += [Em(SANG[1], x1 - 2 - 4 * k, y + 3 + 2 * k, x1 - 4 * k, y + 5 + 2 * k, "goutte") for k in range(min(n, 2))]
    return out


def gouttes(i):
    return [Em(SANG[1], 60 + 11 * j + 2 * (i % 2), 8 + 3 * ((i + j) % 2), 61 + 11 * j + 2 * (i % 2), 10 + 3 * ((i + j) % 2), "goutte") for j in range(4)]


class ArtereVive(Volant):
    ID = "artere_vive"
    W, H = 136, 64
    BOX = (38, 19, 98, 45)                  # x 38..98, y 19..45: pivot [68, 45]
    MARKS = corps()
    CENTER = (68, 33)

    def rangees(self):
        F = self.f

        def fr(ph=0.0, amp=4.0, jaw=0.0, crete=0.0, lash=0.0, straight=0.0, dull=False, **kw):
            return F(marks=corps(ph, amp, jaw, crete, lash=lash, straight=straight, dull=dull), **kw)
        idle = [fr(TAU * i / 6, jaw=(0, 1, 0, 0, 1, 0)[i], coeur=1 if i == 1 else 0, dy=(0, -1, -1, 0, 1, 1)[i]) for i in range(6)]
        move_ = [fr(TAU * i / 6, amp=6.0, dy=(1 if i % 3 == 0 else 0)) for i in range(6)]
        tele = [fr(0.0, 3.0, crete=0.5, dx=-1), fr(0.4, 3.0, crete=1, dx=-2, coeur=1, lash=2), fr(0.8, 3.0, crete=1, dx=-3, coeur=2, lash=4),
                fr(0.8, 3.0, crete=1, dx=-3 + tremble(3, 4), coeur=2, lash=5)]
        attack = [fr(2.0, 6.0, crete=1, coeur=2, lash=-8, add=[Tm(1, ROSE[1], [(14, 18), (10, 34), (16, 50)], "traînée")]),
                  fr(2.6, 6.0, crete=1, coeur=1, lash=-4), fr(3.2, 5.0, lash=2), fr(3.8, 4.0), fr(4.4, 4.0)]
        tpl = [fr(0.0, 3.0, jaw=2, crete=0.5, tilt=-6), fr(0.3, 3.0, jaw=4, crete=1, coeur=1, tilt=-10, dx=-2),
               fr(0.6, 3.0, jaw=6, crete=1, coeur=2, tilt=-12, dx=-3), fr(0.6, 3.0, jaw=6, crete=1, coeur=2, tilt=-12, dx=-3 + tremble(3, 4))]
        plonge = [fr(TAU * i / 4, 4.0, jaw=6 - i, straight=0.6, crete=1, coeur=2 if i < 2 else 1, tilt=18,
                     add=vitesse(30, 14 + 2 * (i % 2), 3, ROSE[1])) for i in range(4)]
        tj = [fr(0.0, 3.0, jaw=1, crete=0.5, dx=-1), fr(0.3, 3.0, jaw=3, crete=1, coeur=1, dx=-2),
              fr(0.6, 3.0, jaw=5, crete=1, coeur=2, dx=-3, add=gouttes(0)), fr(0.6, 3.0, jaw=6, crete=1, coeur=2, dx=-3 + tremble(3, 4), add=gouttes(1))]
        jet_ = [fr(0.3 * i, 2.0, jaw=6, crete=1, coeur=2 if i % 2 == 0 else 1, dx=-2, add=jet(i + 1, 33 + (0, -1, 0, 1)[i] - 1)) for i in range(4)]
        recover = [fr(0.0, 2.0, dy=2, coeur=1, jaw=2), fr(0.4, 2.0, dy=3, jaw=1), fr(0.8, 3.0, dy=1)]
        roar = [fr(0.0), fr(0.5, 5.0, jaw=4, crete=1, coeur=1), fr(1.0, 6.0, jaw=7, crete=1, coeur=2, add=gouttes(0)),
                fr(1.5, 6.0, jaw=7, crete=1, coeur=2, add=gouttes(1)), fr(2.0, 5.0, jaw=3, crete=0.5, coeur=1), fr(2.5)]
        hurt = [fr(0.0, 2.0, jaw=3, dx=-2, coeur="h", add=miettes(SANG[1], [(56, 14), (84, 16)])), fr(0.2, 3.0, dx=-1)]
        death = [fr(0.0, 2.0, jaw=4, dx=-2, coeur="h", crete=1, add=[fente([(52, 30), (86, 34)], CHAMBRE)]),
                 fr(0.4, 6.0, jaw=5, dull=True, coeur=-1, tilt=10, dy=4),
                 fr(0.8, 8.0, jaw=6, dull=True, coeur=-1, tilt=14, dy=6, add=gouttes(0)),
                 fr(1.2, 8.0, jaw=6, dull=True, coeur=-2, tilt=20, dy=8),
                 fr(1.2, 8.0, jaw=6, dull=True, coeur=-2, tilt=22, dy=9, keep={"*": 0.6}),
                 fr(1.2, 8.0, jaw=6, dull=True, coeur=-2, tilt=22, dy=9, keep={"*": 0.3}),
                 self.vide(poussiere(STONE[2], [(50, 60), (62, 60), (78, 60)])
                           + [Tm(1, THREADS[n], [(44 + 12 * i, 61), (51 + 12 * i, 61)], "fil") for i, n in enumerate(("or", "corail", "violet", "blanc"))])]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_plonge", tpl, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("plonge", plonge, fps=14, loop=True, events=[(0, "hit")]),
            clip("telegraph_jet", tj, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("jet", jet_, fps=12, loop=True, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.24, 0.4], loop=False),
        ]


emit(ArtereVive, __name__)
