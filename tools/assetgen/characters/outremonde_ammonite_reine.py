"""Outremonde, les Lacs du dessous (2.248, « toutes les entités définitives »): L'Ammonite reine (96x64, box 52x48), a giant ammonite
out of its stone: a coiled shell of nacre (three whorls round a dark navel, sigmoid ribs lit from above, a few iridescent glints), its
living chamber open forward under a leathery hood, a crown of pale tentacles spilling onto the ground, a siphon under them, a coral heart
glowing deep in the shell's mouth. Blind. It creeps on its arms, lashes, withdraws and rolls its shell, throws nacre shards in a spiral
and jets ink. Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

SC = (40.0, 37.0)          # the shell's centre (its navel)
R0, Q, A0 = 25.0, 1.8, 40.0  # the radius at the mouth, the growth of a whorl per turn, the mouth's angle (degrees, screen)
N0, N1, N2, N3, N4 = NACRE
F0, F1, F2, F3 = FLESH
GLINT = (ABYSS[0], JELLY[1], CORAL[0])


def rayon(phi):
    """The radius of the shell's rim at the angle phi (degrees) back from the mouth (phi <= 0): a logarithmic spiral."""
    return R0 * Q ** (phi / 360.0)


def pt(phi, r=None, k=1.0):
    a = math.radians(A0 + phi)
    rr = rayon(phi) * k if r is None else r
    return (SC[0] + rr * math.cos(a), SC[1] + rr * math.sin(a))


def tour(t, lab):
    """The whorl t (0 the outer one): its disc (the spiral's rim over one turn), its lit top, its shaded underside, its ribs, and the
    dark suture where it wraps the next whorl in."""
    p0 = -360.0 * t
    out = [Pm(N2, [pt(p0 - 360 + 360 * i / 36) for i in range(37)], lab)]
    for band, angs in ((N1, range(-168, -8, 8)), (N3, range(24, 160, 8))):
        phis = sorted(f for f in (((a - A0) % 360) - 360 + p0 for a in angs) if f > p0 - 350)
        outer = [pt(f, k=0.96) for f in phis]
        inner = [pt(f, r=rayon(f - 360) + (rayon(f) - rayon(f - 360)) * (0.45 if band == N1 else 0.55)) for f in phis[::-1]]
        out.append(Pm(band, outer + inner, lab))
        if band == N1:
            out.append(Tm(1, N0, [pt(f, k=0.9) for f in phis[2:-2]], lab + " bord"))
    n = 18 - 4 * t
    for i in range(n):
        f = p0 - 360 + 360 * (i + 0.5) / n
        if f > p0 - 14:
            continue
        r_in, r_out = rayon(f - 360) + 1.0, rayon(f) - 1.0
        up = math.sin(math.radians(A0 + f)) < 0
        out.append(Tm(1, N3 if up else N4, [pt(f - 3, r_in), pt(f + 3, (r_in + r_out) / 2), pt(f, r_out)], lab + " côte"))
    out.append(Tm(1, N4, [pt(p0 - 360 - 360 * i / 30) for i in range(31)], lab + " suture"))
    return out


def coquille():
    out = tour(0, "coquille : tour 1") + tour(1, "coquille : tour 2")
    out += [Pm(N3, [pt(-720 - 360 * i / 24) for i in range(25)], "coquille : tour 3"), Em(N4, SC[0] - 2, SC[1] - 2, SC[0] + 1, SC[1] + 1, "coquille : ombilic")]
    out += [Px(GLINT[0], pt(-150, k=0.82), "coquille : irisation"), Px(GLINT[1], pt(-175, k=0.78), "coquille : irisation"),
            Px(GLINT[2], pt(-210, k=0.82), "coquille : irisation"), Px(GLINT[0], pt(-500, k=0.8), "coquille : irisation"),
            Px(GLINT[1], pt(-110, k=0.8), "coquille : irisation"), Tm(1, GLINT[0], [pt(-142, k=0.86), pt(-124, k=0.86)], "coquille : irisation")]
    return out


def bras(pts, col, under, lab):
    """A tentacle: thick at its root, thin at its curled tip, a darker line on its underside."""
    n = len(pts)
    return [Tm(3, col, pts[:3], lab), Tm(2, col, pts[2:n - 1], lab), Tm(1, col, pts[n - 2:], lab), Tm(1, under, [(x, y + 1) for x, y in pts[1:n - 1]], lab)]


ROOT = (57.0, 51.0)        # where the arms leave the mouth
ARMS = [(o, c) for o, c in (  # back to front: (offsets from ROOT, colour)
    ([(0, -2), (7, -7), (14, -9), (19, -6), (17, -3)], F2),
    ([(1, -1), (9, -2), (18, 0), (24, 4), (22, 7)], F2),
    ([(1, 1), (7, 5), (12, 10), (19, 12), (23, 10)], F1),
    ([(2, -1), (10, 0), (19, 3), (27, 8), (29, 5)], F0),
    ([(0, 2), (4, 7), (8, 11), (14, 12), (16, 10)], F0),
    ([(-1, 2), (-2, 7), (0, 11), (5, 12)], F1))]
ARMS = [([(ROOT[0] + x, ROOT[1] + y) for x, y in o], c) for o, c in ARMS]
MOUTH = """
E #38364a 49,44 61,55 [bouche]
P #574c5b 48,45 52,41 60,41 66,44 66,48 60,48 53,48 [capuchon]
T1 #857984 52,43 59,42 64,44 [capuchon : reflet]
P #2f2836 53,48 60,48 66,48 63,50 55,50 [capuchon : ombre]
E #2c1f26 50,47 58,55 [plaie sombre autour du coeur]
E #6b1f2a 51,48 57,54 [logement du coeur]
E #ff9a8c 52,49 56,53 [coeur]
E #ffe6df 53,50 54,51 [point blanc]
"""
SIPHON = [Tm(3, F2, [(58, 54), (62, 58)], "siphon"), Px(F3, (62, 59), "siphon : orifice")]
SOFT = ("bras", "capuchon", "siphon")
SHELL = ("coquille", "bouche", "plaie sombre autour du coeur", "logement du coeur", "coeur", "point blanc")


class AmmoniteReine(Bete):
    ID = "ammonite_reine"
    REGION = "lacs"
    W, H = 96, 64
    BOX = (22, 16, 74, 64)                 # x 22..74, y 16..64: pivot [48, 64]
    MARKS = coquille() + lis(MOUTH)[:1] + [m for i, (p, c) in enumerate(ARMS[:2]) for m in bras(p, c, F3, "bras : %d" % i)] \
        + lis(MOUTH)[1:] + SIPHON + [m for i, (p, c) in enumerate(ARMS[2:]) for m in bras(p, c, F2 if c == F0 else F3, "bras : %d" % (i + 2))]
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        arms = lambda f: [(("bras",), f)]  # noqa: E731
        sway = lambda k: arms(where(lambda x, y: x > 72, move(k, -abs(k) // 2)))  # noqa: E731
        rear = lambda deg: arms(chain(turn(ROOT, deg), where(lambda x, y: x > 70, move(0, -deg / 12.0))))  # noqa: E731
        shell = lambda dx, dy=0: [(SHELL + ("capuchon",), move(dx, dy))]  # noqa: E731
        idle = [F(), F(moves=sway(1)), F(moves=sway(2) + shell(0, -1), coeur=1), F(moves=sway(1)), F(moves=sway(-1)), F()]
        creep = lambda k: arms(where(lambda x, y: y > 54, move(k, 0)))  # noqa: E731
        walk = [F(moves=creep(2)), F(moves=creep(1) + shell(1, -1)), F(moves=creep(-1) + shell(1)), F(moves=creep(-2)), F(moves=creep(0) + shell(0, -1))]
        tele = [F(moves=rear(-20)), F(moves=rear(-40) + shell(-1), coeur=1), F(moves=rear(-60) + shell(-2), coeur=2), F(dx=-1, moves=rear(-66) + shell(-2), coeur=2)]
        trail = [Tm(1, F0, [(84, 20), (92, 34), (92, 50)], "traînée")]
        attack = [F(moves=rear(-20), coeur=1, add=trail), F(dx=2, moves=rear(18) + sway(3), add=[Em(TUF[1], 83, 60, 91, 63, "poussière")]),
                  F(dx=1, moves=rear(10) + sway(2)), F(moves=rear(4))]
        pull = lambda k: arms(toward(ROOT, k)) + [(("siphon",), toward(ROOT, k * 0.6)), (("capuchon",), move(-2 * k, 3 * k))]  # noqa: E731
        troul = [F(moves=pull(0.3)), F(moves=pull(0.55), coeur=1), F(moves=pull(0.8), coeur=2), F(dy=1, moves=pull(0.85), coeur=2)]
        roll = [F(tilt=90 * i, center=SC, dy=3, dx=4, hide=SOFT, coeur=1 if i % 2 else 0) for i in range(4)]
        glow = {"coquille : tour 1": N1, "coquille : tour 2": N0, "coquille : irisation": ABYSS[0]}
        sparks = lambda r, n=8, t=0.0: etincelles(ABYSS[0], (41, 36), r, n, t)  # noqa: E731
        tsp = [F(coeur=1), F(coeur=1, cols=glow, add=sparks(23, 6)), F(coeur=2, cols=glow, add=sparks(24, 8, 0.3)),
               F(dx=-1, coeur=2, cols=glow, moves=rear(-10), add=sparks(25, 10, 0.6))]

        def shards(r0, t0):
            out = []
            for k in range(7):
                a = math.radians(t0 + k * 52)
                r = r0 + 3 * k
                x, y = SC[0] + r * math.cos(a), SC[1] + r * 0.8 * math.sin(a)
                out.append(Pm(GLINT[k % 3] if k % 2 else N0, [(x, y), (x + 4 * math.cos(a + 1.6), y + 4 * math.sin(a + 1.6)), (x + 2 * math.cos(a), y + 2 * math.sin(a))], "éclat de nacre"))
            return out
        spir = [F(coeur=2, cols=glow, add=shards(22, 0)), F(coeur=1, add=shards(26, 30)), F(add=shards(30, 60)[3:])]
        swell = lambda k: [(("siphon",), scale((58, 54), 1 + 0.35 * k, 1 + 0.35 * k))]  # noqa: E731
        tenc = [F(moves=swell(0.4)), F(moves=swell(0.8) + rear(-8), coeur=1), F(moves=swell(1.2) + rear(-12), coeur=2),
                F(dx=-1, moves=swell(1.3) + rear(-12), coeur=2)]
        ink_ = lambda k: [Pm(F2, [(62, 57), (70 + 6 * k, 52 - 3 * k), (82 + 8 * k, 49 - 4 * k), (90 + 4 * k, 54), (84 + 8 * k, 61), (70 + 4 * k, 62)], "encre"),  # noqa: E731
                          Em(F3, 68 + 6 * k, 53 - k, 84 + 6 * k, 60, "encre"), Em(EYE, 72 + 6 * k, 55, 80 + 6 * k, 59, "encre")]
        encre = [F(dx=-1, moves=swell(0.6), coeur=1, add=ink_(0)), F(dx=-1, add=ink_(0.5)), F(add=ink_(0.5)[1:] + gouttes(F2, [(88, 52), (91, 58)]))]
        limp = arms(chain(where(lambda x, y: y < 56, move(0, 4)), where(lambda x, y: x > 80, move(0, 2)))) + shell(0, 2)
        recover = [F(moves=limp, coeur=1), F(moves=limp, dy=1), F(moves=arms(move(0, 2)) + shell(0, 1))]
        ring = lambda r, col=CORAL[1]: Tm(1, col, [(54 + r * math.cos(TAU * i / 16), 50 + r * math.sin(TAU * i / 16)) for i in range(17)], "anneau")  # noqa: E731
        spread = arms(chain(turn(ROOT, -40), scale(ROOT, 1.1, 1.2)))
        roar = [F(), F(moves=rear(-25)), F(moves=spread + shell(-2), coeur=2, add=[ring(12)]), F(moves=spread + shell(-2), coeur=2, add=[ring(18)]),
                F(moves=rear(-25), coeur=1, add=[ring(22, CORAL[0])]), F()]
        dull = {"coeur": CORAL[2]}
        hurt = [F(dx=-2, coeur="h", moves=pull(0.3), add=miettes(N0, [(26, 14), (52, 12)])), F(dx=-1)]
        grey = {"coquille : tour 1": N3, "coquille : tour 2": N3, "coquille : irisation": N2, "bras": F3}
        dead = arms(chain(where(lambda x, y: y < 58, move(0, 5)), where(lambda x, y: x > 74, move(2, 3))))
        split = ((44, 10), (40, 60))
        halves = [Moitie(*split, -10, -1, about=(30, 54), dy=2), Moitie(*split, 10, 1, about=(54, 54), dx=2, dy=2)]
        crack = [fente([(44, 14), (42, 30), (40, 54)])]
        pieces = [eclat(N1, (30, 63), 0, 3), eclat(N3, (40, 63), -0.3, 3), eclat(N2, (50, 63), 0.2), eclat(F2, (66, 63), 0, 3), eclat(N0, (74, 63), 0.3)]
        death = [F(dx=-2, coeur="h", cols=dull, add=crack), F(coeur=-1, moves=dead, add=crack), F(coeur=-1, cols=grey, moves=dead, add=crack),
                 F(coeur=-2, cols=grey, moves=dead, cut=halves), F(coeur=-2, cols=grey, moves=dead, cut=halves, keep={"*": 0.5}),
                 self.vide(pieces + miettes(GLINT[0], [(36, 61), (56, 62)]) + gouttes(CORAL[2], [(60, 61)])), self.vide(pieces)]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=7),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.06, 0.07, 0.08, 0.09], events=[(1, "hit")]),
            clip("telegraph_roulade", troul, durations=[0.16, 0.18, 0.19, 0.19]),
            clip("roulade", roll, fps=14, loop=True, events=[(0, "hit")]),
            clip("telegraph_spirale", tsp, durations=[0.14, 0.16, 0.16, 0.17]),
            clip("spirale", spir, durations=[0.06, 0.07, 0.07], events=[(0, "fire")]),
            clip("telegraph_encre", tenc, durations=[0.13, 0.15, 0.15, 0.15]),
            clip("encre", encre, durations=[0.07, 0.08, 0.1], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.2, 0.24, 0.26]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.16, 0.2, 0.3]),
        ]


emit(AmmoniteReine, __name__)
