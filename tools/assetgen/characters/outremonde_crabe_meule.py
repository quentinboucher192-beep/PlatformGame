"""Outremonde, les Lacs du dessous (2.248, « toutes les entités définitives »): Le Crabe-Meule (120x64, box 56x34), a crab as big as a
millstone, seen from the front as it walks sideways (to the right): a wide carapace crusted with the grey-beige tuf of the hot springs
(layers, pits, a serrated rim), four jointed legs a side, one huge crushing claw on the right (its leading side), a smaller one folded in
front, two milky vestigial eye nubs (it is blind), a coral heart glowing through a crack of its shell. Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

T0, T1_, T2_, T3_, T4_ = TUF  # light .. darkest
DESSIN = """
P #77726a 30,47 31,40 35,34 42,30 54,28 66,30 73,34 77,40 78,47 72,51 36,51 [carapace : masse]
P #969085 33,40 37,34 44,31 54,29.5 64,31 71,34 75,40 68,36 60,34 54,34 46,34 39,37 [carapace : dessus]
T1 #a49d8f 40,33 47,30.5 54,30 61,30.5 67,33 [carapace : reflet]
P #4b4742 31,45 36,50 72,50 77,45 71,48 38,48 [carapace : dessous]
T1 #969085 35,43 41,41 46,42 [carapace : strate 1]
T1 #969085 62,42 68,41 74,43 [carapace : strate 2]
T1 #77726a 42,37 48,36 [carapace : strate 3]
T1 #4b4742 60,36 66,37 70,40 [carapace : fissure]
E #4b4742 38,39 38,39 [carapace : pore]
E #4b4742 45,45 45,45 [carapace : pore]
E #4b4742 64,45 64,45 [carapace : pore]
E #4b4742 71,38 71,38 [carapace : pore]
E #a49d8f 57,32 57,32 [carapace : grain]
E #a49d8f 36,41 36,41 [carapace : grain]
E #a49d8f 69,42 69,42 [carapace : grain]
P #77726a 31,41 27,40 31,44 [carapace : dent]
P #77726a 30,46 26,46 31,48 [carapace : dent]
P #77726a 77,41 81,40 77,44 [carapace : dent]
E #292826 51,47 57,50 [bouche]
T1 #969085 51,30 50,26 [oeil : gauche]
T1 #969085 57,30 58,26 [oeil : droit]
E #cfc6b0 50,26 50,26 [oeil : gauche laiteux]
E #cfc6b0 58,26 58,26 [oeil : droit laiteux]
T1 #b04a5c 61,46 57,43 54,44 [veine : 1]
T1 #b04a5c 69,46 72,43 [veine : 2]
E #292826 59,44 71,49 [plaie sombre autour du coeur]
E #6b1f2a 60,45 70,48 [logement du coeur]
E #ff9a8c 61,45 69,47 [coeur]
E #ffe6df 63,46 64,46 [point blanc]
T3 #77726a 44,49 41,52 [petite pince : bras]
P #969085 34,51 42,50 46,52 45,56 35,57 [petite pince : paume]
T1 #a49d8f 36,52 42,51 [petite pince : reflet]
P #77726a 44,54 51,55 50,57 44,57 [petite pince : pouce]
P #77726a 45,51 50,52 52,54 46,53 [petite pince : doigt]
E #292826 52,54 52,54 [petite pince : pointe]
E #292826 51,56 51,56 [petite pince : pointe]
T4 #77726a 70,44 79,42 [grande pince : bras]
E #77726a 77,37 87,47 [grande pince : carpe]
T1 #969085 79,39 84,38 [grande pince : carpe reflet]
E #969085 82,31 100,47 [grande pince : paume]
P #a49d8f 85,34 90,32 97,33 90,35 [grande pince : reflet]
P #4b4742 84,43 91,47 99,45 94,44 88,44 [grande pince : ombre]
E #4b4742 90,38 90,38 [grande pince : pore]
E #4b4742 94,42 94,42 [grande pince : pore]
E #a49d8f 88,40 88,40 [grande pince : grain]
P #77726a 96,41 104,41 110,43 111,45 106,46 97,46 [grande pince : pouce]
T1 #969085 99,42 106,42 [grande pince : pouce reflet]
P #292826 108,43 111,44 111,45 108,46 [grande pince : pointe basse]
P #77726a 95,32 102,32 108,35 111,39 109,41 103,38 96,39 [doigt : mobile]
T1 #a49d8f 97,33 103,33 107,36 [doigt : reflet]
E #4b4742 104,39 104,39 [doigt : molaire]
P #292826 109,37 111,39 110,41 108,40 [doigt : pointe]
"""

PIVOT = (54, 64)
MID = (65, 46)
SHOULDER = (70, 44)       # where the big claw leaves the body
HINGE = (98, 34)          # where its movable finger is hinged
SMALL = (44, 49)          # where the small claw leaves the body
HEART = ("plaie sombre autour du coeur", "logement du coeur", "coeur", "point blanc", "veine")
BIG = ("grande pince", "doigt")
FINGER = ("doigt",)
SMALLC = ("petite pince",)
SHELL = ("carapace", "bouche", "oeil") + HEART
LEG_L, LEG_R = ("patte g",), ("patte d",)
DUST, GRAVEL = TUF[0], TUF[2]


def pattes():
    """Four jointed legs a side: the rear ones (drawn first, darker) fan out highest; merus thick, then the dactyl down to its tip."""
    out = []
    for side, root_x, sgn in (("g", 38, -1), ("d", 70, 1)):
        for k in range(4):  # 0 the rear pair (behind), 3 the front one
            col, hi = (T3_, T2_) if k < 2 else (T2_, T1_)
            root = (54 + sgn * (14 - k), 45 - k)
            knee = (54 + sgn * (22 + 2 * k), 38 + 2 * k)
            tip = (54 + sgn * (19 + 5 * k), 62)
            lab = "patte %s : %d" % (side, k)
            out += [Tm(3, col, [root, knee], lab), Tm(2, col, [knee, tip], lab), Tm(1, hi, [root, knee], lab),
                    Px(T4_, tip, lab)]
    return out


def poussiere(x, y=63, r=3, col=DUST):
    return Em(col, x - r, y - r // 2 - 1, x + r, y, "poussière")


def gravats(pts):
    return [Pm(col, [(x, y), (x + 2, y - 1), (x + 3, y + 1), (x + 1, y + 2)], "gravat") for (x, y), col in zip(pts, [GRAVEL, T3_, T1_, GRAVEL, T3_])]


class CrabeMeule(Bete):
    ID = "crabe_meule"
    REGION = "lacs"
    W, H = 120, 64
    BOX = (26, 30, 82, 64)                 # x 26..82, y 30..64: pivot [54, 64]
    MARKS = pattes() + lis(DESSIN)
    COEUR = HEART[1:4]

    def rangees(self):
        F = self.f
        body = lambda dy: [(SHELL + BIG + SMALLC, move(0, dy)), (LEG_L + LEG_R, where(lambda x, y: y < 60, move(0, dy)))]  # noqa: E731
        big = lambda deg, fin=0: [(BIG, turn(SHOULDER, deg)), (FINGER, turn(turn(SHOULDER, deg)(HINGE), -fin))]  # noqa: E731
        small = lambda deg: [(SMALLC, turn(SMALL, deg))]  # noqa: E731
        step = lambda a, b: [(LEG_L, where(lambda x, y: y > 58, move(a, -1 if a else 0))), (LEG_R, where(lambda x, y: y > 58, move(b, -1 if b else 0)))]  # noqa: E731
        brace = [(LEG_L, where(lambda x, y: y > 56, move(-3, 0))), (LEG_R, where(lambda x, y: y > 56, move(3, 0)))]
        idle = [F(), F(moves=body(1) + big(2)), F(moves=body(1) + big(3, 6), coeur=1), F(moves=big(1, 3)), F(moves=small(-6)), F()]
        walk = [F(moves=step(2, 0)), F(moves=body(-1) + step(0, 2) + big(-2)), F(moves=step(-1, 0) + small(-4)),
                F(moves=body(-1) + step(0, -1) + big(2)), F(moves=step(2, 2)), F(moves=body(-1))]
        tele = [F(moves=big(-12, 10)), F(moves=big(-24, 22) + body(-1), coeur=1), F(moves=big(-34, 32) + body(-1), coeur=2),
                F(dx=-1, moves=big(-36, 36) + body(-1), coeur=2)]
        crack = [poussiere(106, r=4), Px(DUST, (100, 56)), Px(DUST, (110, 55))]
        attack = [F(dx=2, moves=big(14, -4), coeur=1, add=[Tm(1, CORAL[0], [(104, 24), (110, 36), (108, 50)], "traînée")]),
                  F(dx=3, moves=big(18, -6), add=crack), F(dx=2, moves=big(10), add=[poussiere(104, r=3)]), F(dx=1, moves=big(4))]
        tr = [F(moves=body(1) + brace), F(moves=body(2) + brace + big(8), coeur=1, add=[poussiere(28)]),
              F(moves=body(3) + brace + big(10) + small(8), coeur=2, add=[poussiere(26, r=4)]),
              F(dx=-1, moves=body(3) + brace + big(10) + small(8), coeur=2, add=[poussiere(24, r=5)])]
        streak = lambda x: [Tm(1, DUST, [(x, 40 + 6 * i), (x + 8, 40 + 6 * i)], "vent") for i in range(3)]  # noqa: E731
        ruee = [F(dx=2, tilt=4, moves=body(2) + big(6) + step(*s), coeur=1 if i % 2 == 0 else 0,
                  add=[poussiere(22 - (i % 2) * 2, r=4)] + streak(8 + 2 * (i % 2))) for i, s in enumerate(((3, -2), (-2, 3), (3, -2), (-2, 3)))]
        dig = lambda a: [(("patte g : 0", "patte g : 1"), where(lambda x, y: y > 54, move(a, -2 if a < 0 else 0)))]  # noqa: E731
        tg = [F(moves=body(1) + dig(-3), add=gravats([(22, 60)])), F(moves=body(2) + dig(2), coeur=1, add=gravats([(20, 58), (26, 61)])),
              F(moves=body(2) + dig(-4), coeur=2, add=gravats([(18, 56), (24, 60), (28, 57)]) + [poussiere(22, r=4)]),
              F(dx=-1, moves=body(2) + dig(1), coeur=2, add=gravats([(16, 54), (22, 58)]) + [poussiere(20, r=5)])]
        throw = lambda k: gravats([(40 + 14 * k, 30 - 4 * k), (46 + 14 * k, 24 - 3 * k), (36 + 16 * k, 36 - 2 * k), (52 + 12 * k, 34 - 5 * k)])  # noqa: E731
        grav = [F(moves=body(-1) + dig(-5), coeur=1, add=throw(0) + [poussiere(24, r=5)]), F(moves=dig(-3), add=throw(1)),
                F(moves=dig(0), add=throw(2)[:2]), F()]
        up = lambda k: big(-46 * k, 30 * k) + [(SMALLC, chain(turn(SMALL, 110 * k), move(-12 * k, -12 * k)))]  # noqa: E731
        tm = [F(moves=up(0.4) + body(-1)), F(moves=up(0.8) + body(-2), coeur=1), F(moves=up(1) + body(-3) + brace, coeur=2),
              F(dx=-1, moves=up(1) + body(-3) + brace, coeur=2)]
        slam = [poussiere(98, r=7), poussiere(34, r=5), poussiere(110, r=4)] + gravats([(88, 50), (106, 48), (30, 52)])
        meule = [F(dy=1, moves=big(21, -4) + small(-30) + body(2) + brace, coeur=1, add=slam),
                 F(dy=1, moves=big(20) + small(-24) + body(2) + brace, add=slam[:3]), F(moves=big(10) + body(1), add=[poussiere(96, r=4)]), F()]
        limp = big(14, -4) + small(-12) + body(3) + brace
        recover = [F(moves=limp, coeur=1), F(moves=limp, dy=-1), F(moves=big(6) + body(1))]
        ring = lambda r, col=CORAL[1]: Tm(1, col, [(MID[0] + r * math.cos(TAU * i / 16), MID[1] + r * math.sin(TAU * i / 16) * 0.8) for i in range(17)], "anneau")  # noqa: E731
        spread = big(-40, 34) + [(SMALLC, chain(turn(SMALL, 60), move(-6, -10)))]
        roar = [F(), F(moves=big(-20, 16) + body(-1)), F(moves=spread + body(-2), coeur=2, add=[ring(18)]),
                F(moves=spread + body(-2) + brace, coeur=2, add=[ring(24)]), F(moves=big(-20, 20) + body(-1), coeur=1, add=[ring(26, CORAL[0])]), F()]
        dull = {"coeur": CORAL[2]}
        hurt = [F(dx=-2, coeur="h", moves=big(8, -4), add=miettes(DUST, [(40, 28), (70, 27), (92, 26)])), F(dx=-1)]
        dark = {"carapace : masse": T3_, "carapace : dessus": T2_, "grande pince : paume": T2_, "petite pince : paume": T2_}
        fold = [(LEG_L + LEG_R, scale(PIVOT, 1.15, 0.5))] + body(8) + big(18) + small(-10)
        split = ((54, 20), (54, 64))
        halves = [Moitie(*split, -12, -1, about=(44, 62), dy=1), Moitie(*split, 12, 1, about=(64, 62), dx=2, dy=1)]
        crack = [fente([(54, 30), (54, 38), (52, 46)], w=1)]
        rubble = [eclat(T2_, (36, 63)), eclat(T3_, (48, 63), -0.2, 3), eclat(T1_, (62, 63), 0.3), eclat(T2_, (76, 63), 0, 3), eclat(T3_, (94, 63), 0.2)]
        death = [F(dx=-2, coeur="h", cols=dull, add=crack), F(coeur=-1, moves=fold, add=crack),
                 F(coeur=-1, cols=dark, moves=fold, add=[fente([(54, 36), (54, 46), (52, 54)], w=2)]),
                 F(coeur=-2, cols=dark, moves=fold, cut=halves), F(coeur=-2, cols=dark, moves=fold, cut=halves, keep={"*": 0.55}),
                 self.vide(rubble + miettes(T0, [(42, 62), (58, 61), (70, 62)]) + gouttes(CORAL[2], [(53, 61)])),
                 self.vide(rubble)]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.05, 0.06, 0.07, 0.07], events=[(1, "hit")]),
            clip("telegraph_ruee", tr, durations=[0.14, 0.16, 0.16, 0.17]),
            clip("ruee", ruee, fps=10, loop=True, events=[(0, "hit")]),
            clip("telegraph_gravats", tg, durations=[0.13, 0.15, 0.15, 0.15]),
            clip("gravats", grav, durations=[0.06, 0.07, 0.08, 0.09], events=[(0, "fire")]),
            clip("telegraph_meule", tm, durations=[0.15, 0.17, 0.18, 0.18]),
            clip("meule", meule, durations=[0.06, 0.07, 0.08, 0.09], events=[(0, "hit")]),
            clip("recover", recover, durations=[0.2, 0.24, 0.26]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.16, 0.2, 0.3]),
        ]


emit(CrabeMeule, __name__)
