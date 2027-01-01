"""Outremonde, les Lacs du dessous (2.248, the lords of the place): Le Silure aveugle (150x80, box 76x30), a gigantic eyeless
catfish of the mud lying on the lake floor, heading right: a long heavy body tapering to a rounded tail fin, a broad flat head with
a huge wide mouth and no eyes, two long whip-like barbels on its upper jaw and four shorter ones under its chin, slimy skin mottled
grey, brown and olive with a wet sheen along the back, a pale belly, a small dorsal fin, a long low anal fin and a pectoral fin
pressed in the mud, a coral heart glowing in its flank. It bites, whips with its barbels, leaps out of the water to crash down and
slams its tail in a wave of mud. Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
E #2b1d1a 24,69 122,71 [flaque]
P #574c5b 33,60 22,52 17,55 20,61 16,68 23,70 33,64 [queue]
T1 #2f2836 30,61 21,56 [queue : rayon]
T1 #2f2836 30,62 19,65 [queue : rayon]
T1 #857984 24,54 18,57 [queue : reflet]
P #574c5b 76,47 80,40 83,41 88,46 [dorsale]
T1 #857984 80,41 82,46 [dorsale : rayon]
P #4a3228 30,60 44,55 60,51 76,48 90,47 102,48 112,50 118,53 121,57 121,60 100,61 99,67 80,70 60,69 44,66 30,64 [corps]
P #6e4b36 42,57 60,52 76,49 90,48 102,49 112,51 117,54 106,54 94,54 80,55 60,57 46,60 [corps : dos]
T1 #96704c 104,50 114,52 [corps : front]
E #4e6a24 50,57 50,57 [corps : marbrure olive]
T1 #4e6a24 56,55 58,55 [corps : marbrure olive]
T1 #4e6a24 66,52 68,53 [corps : marbrure olive]
T1 #4e6a24 74,51 77,51 [corps : marbrure olive]
T1 #4e6a24 88,50 90,51 [corps : marbrure olive]
T1 #4e6a24 98,52 100,52 [corps : marbrure olive]
T1 #4e6a24 62,59 64,60 [corps : marbrure olive]
T1 #4e6a24 92,57 94,57 [corps : marbrure olive]
T1 #627f8c 70,55 72,55 [corps : marbrure grise]
T1 #627f8c 82,52 84,52 [corps : marbrure grise]
T1 #627f8c 108,54 110,55 [corps : marbrure grise]
E #2b1d1a 46,61 46,61 [corps : tache]
E #2b1d1a 54,59 54,59 [corps : tache]
E #2b1d1a 70,60 70,60 [corps : tache]
E #2b1d1a 60,63 60,63 [corps : tache]
E #2b1d1a 78,58 78,58 [corps : tache]
E #2b1d1a 96,59 96,59 [corps : tache]
E #2b1d1a 72,53 72,53 [corps : tache]
E #2b1d1a 104,56 104,56 [corps : tache]
T1 #87a0a9 58,52 74,49 88,48 [corps : reflet mouillé]
E #e6fbff 72,49 72,49 [corps : éclat]
T1 #87a0a9 106,50 115,52 [corps : reflet de tête]
T1 #3b5766 44,63 60,65 80,65 96,64 [corps : ligne latérale]
P #857984 44,66 60,66 80,67 98,66 102,66 102,67 80,70 60,69 [ventre]
T1 #a89ca0 52,67 78,68 94,67 [ventre : reflet]
P #574c5b 38,64 66,68 62,70 40,68 [anale]
T1 #2f2836 46,66 45,68 [anale : rayon]
T1 #2f2836 54,67 53,69 [anale : rayon]
T1 #2b1d1a 97,51 95,56 96,62 [ouïe]
T1 #5e1f33 96,55 96,58 [ouïe : rouge]
E #574c5b 110,54 110,54 [oeil : vestige]
E #2b1d1a 118,56 118,56 [narine]
P #2f2836 100,60 121,59 121,64 102,64 [gosier]
T1 #b04a5c 104,62 118,62 [gosier : langue]
P #857984 100,61 121,60 119,64 110,67 99,67 [machoire]
T1 #a89ca0 103,62 119,61 [machoire : lèvre]
T1 #2f2836 100,61 121,60 [bouche]
T1 #857984 112,65 114,69 118,71 123,71 [barbillon : menton 1]
T1 #857984 117,64 122,67 127,68 131,71 [barbillon : menton 2]
T1 #857984 107,66 106,70 103,71 [barbillon : menton 3]
T1 #574c5b 105,66 100,70 96,71 [barbillon : menton 4]
P #574c5b 100,62 92,70 98,70 104,66 [pectorale]
T1 #857984 100,63 95,69 [pectorale : rayon]
T2 #857984 119,58 124,56 [barbillon : haut 1 racine]
T1 #857984 124,56 130,55 135,57 139,62 140,68 143,71 [barbillon : haut 1]
T2 #574c5b 116,59 120,59 [barbillon : haut 2 racine]
T1 #574c5b 120,59 126,61 130,65 131,71 [barbillon : haut 2]
E #2c1f26 79,55 89,63 [plaie]
E #6b1f2a 80,56 88,62 [logement du coeur]
E #ff9a8c 83,58 85,60 [coeur]
E #ffe6df 83,58 83,58 [point blanc]
"""

MARKS = lis(DESSIN)
BODY = tuple(sorted({m.label for m in MARKS if m.label != "flaque"}))
JAW = ("machoire", "barbillon : menton 1", "barbillon : menton 2", "barbillon : menton 3", "barbillon : menton 4")
UPPER = ("barbillon : haut 1", "barbillon : haut 2", "barbillon : haut 1 racine", "barbillon : haut 2 racine")
TAIL = ("queue", "anale")
HINGE, ROOT1, ROOT2, MID = (100, 61), (119, 58), (116, 59), (84, 59)
MUD, DARK, SHEEN, PALE = "#6e4b36", "#4a3228", "#87a0a9", "#e6fbff"


def vague_boue(k, x=28):
    """The mud wave thrown back by the tail, `k` 0..1 of its growth."""
    h = 4 + 10 * k
    return [Pm(DARK, [(x + 8, 71), (x, 71 - h), (x - 6 - 8 * k, 70 - h - 2), (x - 10 - 12 * k, 71 - h * 0.4), (x - 12 - 14 * k, 71)], "vague"),
            Tm(1, MUD, [(x, 71 - h), (x - 6 - 8 * k, 70 - h - 2), (x - 10 - 12 * k, 71 - h * 0.4)], "vague : crête"),
            Tm(1, SHEEN, [(x - 2, 71 - h), (x - 6 - 8 * k, 70 - h - 1)], "vague : reflet")] + \
        gouttes(MUD, [(x - 4, 66 - h), (x - 12 - 10 * k, 64 - h)])


def gerbe(k, x=70):
    out = []
    for side in (-1, 1):
        for i, (dx, up) in enumerate(((36, 8), (46, 12), (54, 5))):
            xx, hh = x + side * (dx + 6 * k), up * (1 - (2 * k - 1) ** 2) + 2
            out.append(Em(DARK if i % 2 else MUD, xx - 2, 69 - hh, xx + 1, 71 - hh, "éclaboussure"))
    return out + [Em(DARK, x - 54, 68, x + 52, 71, "éclaboussure")]


class SilureAveugle(Bete):
    ID = "silure_aveugle"
    REGION = "lacs"
    W, H = 150, 80
    SHIFT = (0, 8)                          # the drawing 8 px lower: room above for the leap
    BOX = (36, 50, 112, 80)                 # x 36..112, y 50..80: pivot [74, 80]
    MARKS = MARKS
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        first = lambda ms: sorted(ms, key=lambda m: m[0] not in (JAW, "gosier", UPPER))  # noqa: E731
        F = lambda moves=(), **kw: self.f(moves=first(list(moves)), **kw)  # noqa: E731
        sway = lambda d: [(("barbillon : haut 1", "barbillon : haut 1 racine"), turn(ROOT1, d)),  # noqa: E731
                          (("barbillon : haut 2", "barbillon : haut 2 racine"), turn(ROOT2, -d * 0.7))]
        gape = lambda deg: [(JAW, turn(HINGE, deg)), ("gosier", turn(HINGE, deg * 0.5))]  # noqa: E731
        lift = lambda k: [(BODY, along((60, 62), (117, 56), 0, -k, 1.5))]  # noqa: E731
        def bend(deg, c=(58.0, 62.0)):
            def f(q):
                k = min(1.0, max(0.0, (c[0] - q[0]) / 40.0))
                return turn(c, deg * k)(q) if k > 0 else q
            return f
        tail = lambda deg: [(BODY, bend(-deg))]  # noqa: E731
        wave = lambda a, ph: [(BODY, lambda q: (q[0], q[1] + a * math.sin(q[0] / 14.0 + ph) * max(0.0, (90 - q[0]) / 60.0)))]  # noqa: E731
        arch = lambda k: [(BODY, lambda q: (q[0], q[1] - k * math.sin(math.pi * min(1.0, max(0.0, (q[0] - 16) / 124.0)))))]  # noqa: E731
        idle = [F(), F(moves=sway(3)), F(moves=sway(5) + gape(3), coeur=1), F(moves=sway(3)), F(moves=sway(-2)), F(moves=sway(-3) + tail(-3))]
        walk = [F(moves=wave(1.5, p * math.pi / 3) + sway(3 * math.sin(p))) for p in range(6)]
        tele = [F(moves=gape(8) + lift(1)), F(moves=gape(16) + lift(2) + sway(-4), coeur=1), F(moves=gape(24) + lift(3) + sway(-6), coeur=2),
                F(dx=-1, moves=gape(26) + lift(3) + sway(-6), coeur=2)]
        trail = [Tm(1, PALE, [(124, 56), (130, 62), (126, 68)], "traînée")]
        attack = [F(dx=4, moves=gape(20) + lift(2), coeur=2), F(dx=8, moves=gape(0) + sway(8), coeur=1, add=trail), F(dx=5, moves=sway(4)), F(dx=2)]
        back = lambda d: [(("barbillon : haut 1", "barbillon : haut 1 racine"), turn(ROOT1, -d)),  # noqa: E731
                          (("barbillon : haut 2", "barbillon : haut 2 racine"), turn(ROOT2, -d))] + \
            [(m, turn(r, d * 0.6)) for m, r in (("barbillon : menton 1", (112, 65)), ("barbillon : menton 2", (117, 64)))]  # noqa: E731
        tb = [F(moves=back(20)), F(dx=-1, moves=back(40), coeur=1), F(dx=-2, moves=back(55), coeur=2), F(dx=-3, moves=back(60) + lift(2), coeur=2)]
        whip = [Tm(1, PALE, [(122, 46), (134, 50), (138, 58)], "fouet"), Tm(1, PALE, [(124, 70), (136, 68)], "fouet")]
        barbillons = [F(dx=4, moves=back(-30) + gape(10), coeur=2), F(dx=8, moves=back(-50) + gape(14), coeur=1, add=whip),
                      F(dx=6, moves=back(-40) + gape(6)), F(dx=2, moves=back(-10))]
        ts = [F(moves=tail(-15)), F(moves=tail(-30), coeur=1), F(moves=tail(-45) + lift(2), coeur=2), F(dx=-1, moves=tail(-50) + lift(3), coeur=2)]
        air = "flaque"
        saut = [F(dy=-6, hide=air, tilt=-14, moves=tail(-20) + gape(6), coeur=1), F(dy=-16, hide=air, tilt=-6, moves=arch(6) + sway(-10)),
                F(dy=-18, hide=air, tilt=4, moves=arch(8) + sway(-14)), F(dy=-8, hide=air, tilt=12, moves=arch(3) + tail(-16)),
                F(moves=[(BODY, scale((70, 71), 1.04, 0.86))] + sway(12), coeur=1, add=gerbe(0.3)), F(moves=sway(6), add=gerbe(0.9))]
        coil = lambda k: tail(-25 * k) + lift(3 * k) + [(BODY, where(lambda x, y: x < 70, move(4 * k, 0)))]  # noqa: E731
        tv = [F(moves=coil(0.5)), F(moves=coil(1), coeur=1), F(moves=coil(1.5), coeur=2), F(dx=1, moves=coil(1.7), coeur=2)]
        vague = [F(moves=tail(-4), coeur=1, add=vague_boue(0.3)), F(add=vague_boue(0.8)), F(add=vague_boue(1.0)),
                 F(add=vague_boue(0.6)[3:])]
        limp = gape(6) + [(UPPER, lambda q: (q[0], q[1] + max(0.0, q[0] - 118) * 0.35))]
        recover = [F(dy=1, moves=limp, coeur=1), F(dy=1, moves=limp + tail(-3)), F(moves=limp)]
        roar = [F(), F(moves=gape(14) + lift(3) + back(-10)), F(moves=gape(30) + lift(5) + back(-20), coeur=2, add=gouttes(MUD, [(124, 48)])),
                F(dx=1, moves=gape(32) + lift(5) + back(-24) + tail(-10), coeur=2), F(moves=gape(18) + lift(3), coeur=1), F()]
        hurt = [F(dx=-2, coeur="h", moves=sway(-8) + tail(-8), add=gouttes(MUD, [(60, 40), (96, 38)])), F(dx=-1, moves=sway(-3))]
        grey = {"corps : dos": "#574c5b", "corps : marbrure olive": "#574c5b", "corps : reflet mouillé": "#574c5b", "ouïe : rouge": "#5e1f33"}
        ground = Moitie((0, 71), (150, 71))
        sunk = lambda k, **kw: F(cut=ground, moves=[(BODY, move(0, k))] + kw.pop("moves", []), **kw)  # noqa: E731
        puddle = [Em(DARK, 20, 68, 128, 71, "flaque"), Tm(1, SHEEN, [(34, 69), (56, 69)], "flaque : reflet")]
        remains = puddle + bulles([(60, 64), (84, 62)]) + gouttes(MUD, [(44, 66), (102, 65)]) + [Tm(1, "#857984", [(110, 69), (118, 67), (124, 69)], "barbillon")]
        death = [F(dx=-2, coeur="h", moves=gape(20) + tail(-10)), F(coeur=-1, moves=limp + gape(14) + tail(-4)),
                 F(coeur=-1, cols=grey, moves=limp + gape(10) + [(BODY, scale((70, 71), 1.02, 0.92))]),
                 over(self.vide(puddle), sunk(6, coeur=-2, cols=grey, moves=limp)), over(self.vide(puddle), sunk(14, coeur=-2, cols=grey, moves=limp)),
                 over(self.vide(puddle), sunk(20, coeur=-2, cols=grey, moves=limp)), self.vide(remains), self.vide(puddle + bulles([(72, 64)]))]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("attack", attack, durations=[0.05, 0.08, 0.08, 0.09], events=[(1, "hit")]),
            clip("telegraph_barbillons", tb, durations=[0.11, 0.12, 0.13, 0.14]),
            clip("barbillons", barbillons, durations=[0.06, 0.09, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_saut", ts, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("saut", saut, durations=[0.2, 0.3, 0.3, 0.2, 0.2, 0.2], events=[(4, "hit")]),
            clip("telegraph_vague", tv, durations=[0.15, 0.16, 0.17, 0.2]),
            clip("vague", vague, durations=[0.06, 0.07, 0.08, 0.09], events=[(0, "hit")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=7),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.16, 0.24, 0.4]),
        ]


emit(SilureAveugle, __name__)
