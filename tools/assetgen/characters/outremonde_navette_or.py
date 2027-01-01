"""Outremonde, le Cœur de l'Outremonde (a champion): La Navette d'or (128x56, box 56x24), the shuttle of the Heart's great loom,
long as a boat and golden. A hull of gold pointed at both ends, shod with the stone of flesh at its two tips, an engraved line
along its flank; in its open hollow a spool wound with a braid of the eight threads and the orchid heart set at its end; three
frayed ends rise from the spool (they bristle in every announce); a thread of gold always floats behind it. It stabs with its
point, dives point first (its threads stick), slips into the weft of the world (it fades into a grid of threads) and comes out
elsewhere, and rains pearls. Drawn by the kit om_kit_coeur (pieces of om_kit_coeur_vol)."""
from om_kit_coeur_vol import *  # noqa: F401,F403

HULL = [(32, 28), (40, 23), (50, 20), (80, 20), (90, 23), (98, 28), (90, 33), (80, 36), (50, 36), (40, 33)]


def traine(ph, n=6):
    """The thread of gold floating behind it (from its rear tip), waving with phase `ph`."""
    pts = [(33 - 4.4 * i, 28 + (1.0 + 0.6 * i) * math.sin(ph + 0.9 * i)) for i in range(n)]
    return [Tm(1, THREADS["or"], [(round(x), round(y)) for x, y in pts], "traîne")]


def corps(ph=0.0, crete=0.0, dull=False):
    gold = DORE if not dull else PIERRE
    out = traine(ph)
    out += plaque(HULL, gold, "coque", biseau=1.0, inset=0.7)
    out += [Tm(1, gold[0], [(46, 22), (58, 21), (80, 21)], "coque : lustre"), Tm(1, gold[3], [(40, 31), (52, 34), (80, 34), (90, 31)], "flanc")]
    for sx, tip in ((1, 32), (-1, 98)):  # the two tips shod with stone
        out += [Pm(STONE[3], [(tip, 28), (tip + 8 * sx, 23), (tip + 8 * sx, 33)], "pointe"),
                Pm(STONE[1], [(tip + 1 * sx, 28), (tip + 7 * sx, 24), (tip + 7 * sx, 27)], "pointe : reflet"),
                Tm(1, gold[4], [(tip + 8 * sx, 23), (tip + 8 * sx, 33)], "pointe : bague")]
    out += [Px(gold[0], (44 + 8 * k, 33 - (k in (0, 5))), "rivet") for k in range(6)]
    out += [Pm(STONE[1], [(51, 23), (79, 23), (77, 33), (53, 33)], "creux : bord"), Pm(STONE[3], [(53, 24), (77, 24), (75, 32), (55, 32)], "creux")]
    out += tube([(56, 28), (69, 28)], 6, FLESH, "bobine")
    out += [Tm(1, STONE[2], [(56, 25), (56, 31)], "bobine : joue"), Tm(1, STONE[2], [(69, 25), (69, 31)], "bobine : joue")]
    out += fils((57, 27), (68, 27), ("violet", "bleu", "or"), w=1, waves=3, amp=1.0)
    out += fils((57, 29), (68, 29), ("turquoise", "corail", "vert"), w=1, waves=2, amp=1.0)
    out += coeur_en((73, 28), 2)
    for k, name in enumerate(("blanc", "turquoise", "violet")):  # the frayed ends from the spool, lying back or bristling
        x = 59 + 4 * k
        lie = (x - 6, 19)
        up = (x - 1 + k, 13 - (k == 1))
        tip = mix([lie], [up], crete)[0]
        out.append(Tm(1, THREADS[name], [(x, 25), (round((x + tip[0]) / 2), round((24 + tip[1]) / 2) - 1), (round(tip[0]), round(tip[1]))], "crête : " + name))
    return out


def trame(k):
    """The weft of the world showing round it (k 0 .. 1): threads across its place, more and longer as it sinks in."""
    out = []
    n = max(1, round(5 * k))
    for i in range(n):
        x = 42 + 11 * i
        col = THREADS[ORDER[(3 * i) % 8]]
        h = round(6 + 10 * k)
        out.append(Tm(1, col, [(x, 28 - h), (x, 28 + h)], "trame"))
    for j in range(max(1, round(3 * k))):
        y = 18 + 10 * j
        col = THREADS[ORDER[(3 * j + 1) % 8]]
        w = round(12 + 24 * k)
        out.append(Tm(1, col, [(65 - w, y), (65 + w, y)], "trame"))
    return out


def perles(i):
    out = []
    for j in range(4):
        x, y = 44 + 12 * j + 3 * (i % 2), 6 + 4 * ((i + j) % 2)
        out += [Em(PALE[2], x, y, x + 3, y + 3, "perle"), Em(PALE[0], x, y, x + 1, y + 1, "perle : éclat")]
    return out


class NavetteOr(Volant):
    ID = "navette_or"
    W, H = 128, 56
    BOX = (36, 16, 92, 40)                  # x 36..92, y 16..40: pivot [64, 40]
    MARKS = corps()
    CENTER = (65, 28)

    def rangees(self):
        F = self.f

        def fr(ph=0.0, crete=0.0, dull=False, **kw):
            return F(marks=corps(ph, crete, dull), **kw)
        idle = [fr(TAU * i / 6, coeur=1 if i == 1 else 0, dy=(0, -1, -1, 0, 1, 1)[i], tilt=(0, -1, -1, 0, 1, 1)[i]) for i in range(6)]
        move_ = [fr(TAU * i / 6 + 1, dy=(0, -1, 0, 1, 0, -1)[i], tilt=3) for i in range(6)]
        tele = [fr(0.0, crete=0.5, dx=-1), fr(0.4, crete=1, coeur=1, dx=-2), fr(0.8, crete=1, coeur=2, dx=-3), fr(0.8, crete=1, coeur=2, dx=-3 + tremble(3, 4))]
        attack = [fr(1.0, crete=1, coeur=2, dx=4, add=[Tm(1, DORE[1], [(14, 24), (26, 24)], "traînée"), Tm(1, DORE[1], [(10, 32), (24, 32)], "traînée")]),
                  fr(1.4, crete=1, coeur=1, dx=3), fr(1.8, dx=1), fr(2.2), fr(2.6)]
        tpi = [fr(0.0, crete=0.5, tilt=-6, dx=-1), fr(0.4, crete=1, coeur=1, tilt=-10, dx=-2), fr(0.8, crete=1, coeur=2, tilt=-14, dx=-3),
               fr(0.8, crete=1, coeur=2, tilt=-14, dx=-3 + tremble(3, 4))]
        pique = [fr(TAU * i / 4, crete=1, coeur=2 if i < 2 else 1, tilt=16, add=vitesse(22, 22 + 2 * (i % 2), 3, DORE[1])) for i in range(4)]
        melt = lambda k: {"*": k}  # noqa: E731
        ttr = [fr(0.0, crete=0.5, add=trame(0.2)), fr(0.4, crete=1, coeur=1, keep=melt(0.8), add=trame(0.4)),
               fr(0.8, crete=1, coeur=2, keep=melt(0.6), add=trame(0.6)), fr(1.2, crete=1, coeur=2, keep=melt(0.4), add=trame(0.8))]
        tr = [fr(1.6, coeur=2, keep=melt(0.2), add=trame(1.0) + perles(0)), fr(2.0, coeur=2, keep=melt(0.1), add=trame(1.0) + perles(1)),
              fr(2.4, coeur=1, keep=melt(0.5), add=trame(0.6)), fr(2.8, coeur=1, keep=melt(0.8), add=trame(0.3)), fr(3.2)]
        recover = [fr(0.0, dy=2, coeur=1, tilt=4), fr(0.4, dy=3, tilt=6), fr(0.8, dy=1, tilt=2)]
        roar = [fr(0.0), fr(0.5, crete=1, coeur=1, tilt=-4), fr(1.0, crete=1, coeur=2, tilt=-8, add=perles(0)), fr(1.5, crete=1, coeur=2, tilt=-8, add=perles(1)),
                fr(2.0, crete=0.5, coeur=1, tilt=-3), fr(2.5)]
        hurt = [fr(0.0, dx=-2, coeur="h", tilt=-4, add=miettes(DORE[1], [(50, 12), (82, 14)])), fr(0.3, dx=-1)]
        death = [fr(0.0, dx=-2, coeur="h", crete=1, add=[fente([(50, 30), (84, 26)], CHAMBRE)]),
                 fr(0.4, dull=True, coeur=-1, tilt=10, dy=3),
                 fr(0.8, dull=True, coeur=-1, tilt=18, dy=6, add=perles(0)),
                 fr(1.2, dull=True, coeur=-2, tilt=24, dy=9),
                 fr(1.2, dull=True, coeur=-2, tilt=26, dy=10, keep={"*": 0.6}),
                 fr(1.2, dull=True, coeur=-2, tilt=26, dy=10, keep={"*": 0.3}),
                 self.vide(poussiere(DORE[3], [(52, 53), (66, 53), (80, 53)])
                           + [Tm(1, THREADS[n], [(44 + 11 * i, 52), (51 + 11 * i, 52)], "fil") for i, n in enumerate(("or", "violet", "turquoise", "blanc"))])]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_pique", tpi, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("pique", pique, fps=14, loop=True, events=[(0, "hit")]),
            clip("telegraph_trame", ttr, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("trame", tr, durations=[0.1, 0.12, 0.1, 0.1, 0.1], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.24, 0.4], loop=False),
        ]


emit(NavetteOr, __name__)
