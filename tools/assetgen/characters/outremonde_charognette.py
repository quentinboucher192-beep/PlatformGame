"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): the Charognette (52x40, box 18x14, its drawing moved 3 pixels right and 7 down), a young vulture of
the dunes still in its dusty down: a round body of sandstone feathers, a puff of salt-white down on its breast, a ruff round a bare
clay-pink neck, a small pink head with a pale hooked beak, a short fan tail, two legs hanging, an amber heart on its breast and two
wings that beat (the far one behind, darker). It dives on Nova (« hit ») or throws its first blade feathers (« fire »), both in the
clip `attack`. Drawn by the kit om_kit_sables (its two wings are made in code, alike)."""
from om_kit_sables import *  # noqa: F401,F403

NEAR_S = (20, 16)          # the near wing's shoulder
FAR_S = (23, 15)           # the far wing's shoulder
NEAR_T = (5, 5)            # their tips at rest (raised back; the far one up and forward, behind the head)
FAR_T = (31, 1)


def aile(S, T, tones, lab, width=5.0):
    """One wing from the shoulder S to the tip T: `tones` (leading edge, coverts, secondaries, primaries)."""
    bone, cov, sec, prim = tones
    L = math.hypot(T[0] - S[0], T[1] - S[1])
    ux, uy = (T[0] - S[0]) / L, (T[1] - S[1]) / L
    nx, ny = -uy, ux
    if nx > 0:                                # the trailing side: away from the head
        nx, ny = -nx, -ny
    at = lambda t, w=0.0: (S[0] + ux * L * t + nx * w, S[1] + uy * L * t + ny * w)  # noqa: E731
    m = [Pm(sec, [at(0, 0), at(0.62, 0), at(0.62, width * 0.9), at(0.45, width * 1.1), at(0.25, width * 0.95), at(0.05, width * 1.0)], lab + " : rémiges")]
    for j in range(3):
        a = j / 2.0
        base = at(0.55, width * 0.35 * a)
        end = at(1.0 - 0.12 * a, width * (0.15 + 0.75 * a))
        m.append(Tm(2 if j == 0 else 1, prim, [base, end], lab + " : primaire"))
    m.append(Pm(cov, [at(0, 0), at(0.6, 0), at(0.55, width * 0.35), at(0.2, width * 0.4), at(0.02, width * 0.35)], lab + " : couvertures"))
    m.append(Tm(1, bone, [at(0, 0), at(0.6, 0)], lab + " : bord"))
    return m


FAR = aile(FAR_S, FAR_T, ("#c9783c", "#8a4a28", "#4a2418", "#3b2033"), "aile loin", 4.5)
NEAR = aile(NEAR_S, NEAR_T, ("#f3e7da", "#d98f4c", "#c9783c", "#4a2418"), "aile proche", 6.0)

CORPS = """
T1 #5d4a5e 21,22 21,26 [patte]
T1 #5d4a5e 24,22 24,26 [patte]
T1 #1f1220 20,26 22,26 [serre]
T1 #1f1220 23,26 25,26 [serre]
P #8a4a28 16,18 10,18 9,20 11,22 16,22 [queue]
T1 #4a2418 15,20 11,20 [queue : plume]
E #8a4a28 14,15 27,23 [corps : ombre]
E #c9783c 14,14 27,22 [corps]
E #d98f4c 16,14 24,17 [corps : dos]
E #d3c2c0 20,18 27,23 [duvet]
E #f3e7da 22,18 25,20 [duvet : lumière]
E #b8a5a8 20,22 22,22 [duvet : ombre]
E #f3e7da 24,12 29,16 [collerette]
E #d3c2c0 24,15 26,16 [collerette : ombre]
T2 #d98062 27,13 28,10 [cou]
E #d98062 27,7 31,11 [tête]
E #f2b594 28,7 29,8 [tête : reflet]
E #1a0d16 29,9 29,9 [oeil]
P #d3c2c0 31,8 34,9 35,11 33,11 31,11 [bec]
T1 #5d4a5e 35,11 34,12 [bec : crochet]
E #5a2208 22,17 25,20 [logement du coeur]
E #f7b548 23,18 24,19 [coeur]
E #fff0c0 23,18 23,18 [point blanc]
"""

BODY = lis(CORPS)
HEAD = ("tête", "oeil", "bec", "cou")
NECK = (27, 14)


def beat(d):
    """The wings raised (d > 0) or beaten down (d < 0) by d degrees."""
    return [("aile proche", turn(NEAR_S, d)), ("aile loin", turn(FAR_S, -0.7 * d))]


def fold(k):
    """The wings folded back along the body (the dive), k 0..1."""
    return [("aile proche", chain(turn(NEAR_S, -40 * k), scale(NEAR_S, 1 - 0.3 * k, 1 - 0.3 * k))),
            ("aile loin", chain(turn(FAR_S, -70 * k), scale(FAR_S, 1 - 0.4 * k, 1 - 0.4 * k)))]


def plume(x, y, dx=2, dy=0):
    """A blade feather flying."""
    return [Tm(1, "#d3c2c0", [(x, y), (x + dx, y + dy)], "plume"), Em("#5d4a5e", x + dx, y + dy, x + dx, y + dy, "plume")]


class Charognette(Bete):
    ID = "charognette"
    REGION = "sables"
    W, H = 52, 40
    SHIFT = (3, 7)                         # the drawing moved 3 pixels right and 7 down (its wings reach the edges as they beat)
    BOX = (17, 19, 35, 33)                 # x 17..35, y 19..33: pivot [26, 33]
    CENTER = (22, 18)                      # it turns round its body (in the drawing, before SHIFT)
    MARKS = FAR + BODY[:5] + BODY[5:] + NEAR
    COEUR = HEART

    def rangees(self):
        F = self.f
        nod = lambda d: [(HEAD + ("tête : reflet", "bec : crochet"), turn(NECK, d))]  # noqa: E731
        legs = lambda k: [(("patte", "serre"), where(lambda x, y: y > 23, move(-k, -k // 2)))]  # noqa: E731
        strokes = (30, 8, -35, -70, -35, 10)
        idle = [F(dy=(0, 0, 1, 1, 0, -1)[i], moves=beat(strokes[i]), coeur=1 if i == 3 else 0) for i in range(6)]
        move_ = [F(tilt=8, dy=(0, 0, 1, 1, 0, -1)[i], moves=beat(strokes[i]) + legs(1)) for i in range(6)]
        tele = [F(dy=-1, moves=beat(30) + nod(-8), coeur=1), F(dy=-2, moves=beat(40) + nod(-14) + legs(1), coeur=1),
                F(dy=-2, moves=beat(40) + nod(-18) + legs(2), coeur=2), F(dy=-2, dx=tremble(3, 4), moves=beat(40) + nod(-18) + legs(2), coeur=2)]
        attack = [F(tilt=35, dx=2, moves=fold(1.0) + nod(10) + legs(-1), coeur=1),                                   # the dive (hit)
                  F(tilt=15, dx=1, moves=fold(0.4) + nod(4), coeur=1),
                  F(tilt=-5, moves=beat(-40) + nod(-6), coeur=1, add=plume(34, 12) + plume(35, 17, 2, 1) + plume(33, 21, 2, 2)),  # the feathers (fire)
                  F(moves=beat(0), add=plume(39, 11) + plume(40, 18, 2, 1)), F(moves=beat(20))]
        dull = {"coeur": "#e08a1e"}
        hurt = [F(dx=-2, tilt=-16, coeur="h", cols=dull, moves=beat(45) + nod(-16), add=plume(12, 10, -2, -1) + plume(28, 4, 2, -1)),
                F(dx=-1, tilt=-6, moves=beat(10)), F(moves=beat(-10))]
        grey = {"coeur": "#a34a0e", "corps : dos": "#c9783c", "duvet : lumière": "#d3c2c0", "tête : reflet": "#d98062"}
        death = [F(dx=-2, tilt=-20, coeur="h", cols=dull, moves=beat(50) + nod(-20)),
                 F(dy=1, tilt=-40, coeur=-1, cols=grey, moves=beat(60) + nod(30), add=plume(10, 8, -2, -1)),
                 F(dy=3, tilt=-80, coeur=-2, cols=grey, moves=beat(-20) + nod(40), keep={("aile proche", "aile loin"): 0.7}),
                 F(dy=5, tilt=-100, coeur=-2, cols=grey, moves=beat(-50) + nod(40), keep={"*": 0.6}),
                 self.vide([eclat("#c9783c", (19, 30)), eclat("#d3c2c0", (26, 30), 0.4), eclat("#8a4a28", (22, 30), -0.3)]
                           + plume(14, 30) + plume(29, 30))]
        return [
            clip("idle", idle, fps=12),
            clip("move", move_, fps=14),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.14]),
            clip("attack", attack, durations=[0.06, 0.08, 0.08, 0.1, 0.12], events=[(0, "hit"), (2, "fire")]),
            clip("hurt", hurt, durations=[0.08, 0.1, 0.1]),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.14, 0.3]),
        ]


emit(Charognette, __name__)
