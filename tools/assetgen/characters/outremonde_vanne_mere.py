"""Outremonde, les Conduits (2.248, the champion): La Vanne-Mère (120x80, box 52x48), an old boiler on four pipe legs that carries
on its back the great red hand wheel of the collector. Its claw is a pipe wrench; its eye a gauge, its heart a pilot light in its
drum. It grips with the wrench, lets its wheel go to roll at Nova, strikes the floor like a water hammer, and breathes the air in.
Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403

HUB = (54, 24)
JAW = (92, 50)
PINCE = ("pince haute", "pince basse", "pince haute dent", "pince basse dent")
LEGS = ((38, 60), (47, 62), (66, 62), (75, 60))


def volant(deg=0.0, col=ROUILLE):
    """The hand wheel: its rim (a ring of points), four spokes turned by `deg`, its hub."""
    x, y = HUB
    rim = [(x + 14 * math.cos(2 * math.pi * i / 20), y + 12 * math.sin(2 * math.pi * i / 20)) for i in range(21)]
    out = [Tm(4, col[3], [(q[0], q[1] + 1) for q in rim], "volant : ombre"), Tm(3, col[2], rim, "volant : jante"),
           Tm(1, col[0], rim[11:18], "volant : reflet")]
    for k in range(4):
        a = math.radians(deg + 45 * k * 2 + 20)
        out.append(Tm(2, col[2], [(x, y), (x + 13 * math.cos(a), y + 11 * math.sin(a))], "volant : rayon"))
    out += dome(x - 4, y - 4, x + 4, y + 4, FER, "volant : moyeu")
    return out


def corps():
    out = []
    for i, (x, y) in enumerate(LEGS):  # the legs: far pair first, darker
        ramp = CUIVRE if i in (1, 2) else [CUIVRE[1], CUIVRE[2], CUIVRE[3], CUIVRE[4]]
        out += tuyau([(x, y - 6), (x - 3 if i < 2 else x + 3, y + 5), (x - 1 if i < 2 else x + 1, y + 14)], 4, ramp, "patte%d" % (i + 1))
        out += dome(x - 5 if i < 2 else x - 3, y + 12, x + 3 if i < 2 else x + 5, y + 18, FER, "patte%d : pied" % (i + 1), eclat=False)
    out += tuyau([(40, 42), (38, 30)], 4, CUIVRE, "cheminée")
    out += [Em(FER[3], 35, 28, 42, 31, "cheminée : bord")]
    out += tuyau([(54, 42), (54, 26)], 5, FER, "tige")
    out += dome(30, 38, 86, 68, FER, "corps")
    for x in (44, 70):
        out += [Tm(3, CUIVRE[3], [(x, 40), (x + 1, 66)], "corps : cerclage"), Tm(1, CUIVRE[1], [(x - 1, 41), (x, 65)], "corps : cerclage")]
    out += rivets([(36, 50), (36, 58), (84, 50), (84, 58), (50, 40), (62, 40), (58, 66)], FER[0], "corps")
    out += [Tm(1, ROUILLE[2], [(34, 60), (40, 64), (46, 66)], "corps : rouille"), Tm(1, ROUILLE[1], [(74, 63), (80, 60)], "corps : rouille")]
    out += jauge((77, 47), 4, "oeil", aiguille=30)
    out += coeur_veilleuse((57, 53), 3)
    out += tuyau([(82, 54), (88, 50), (92, 50)], 5, FER, "bras")
    out += plaque([(90, 44), (104, 41), (106, 45), (94, 49)], FER, "pince haute")
    out += plaque([(92, 52), (106, 53), (104, 58), (92, 56)], FER, "pince basse")
    out += [Tm(1, FER[0], [(96, 44), (103, 42)], "pince haute dent"), Tm(1, FER[4], [(95, 55), (103, 56)], "pince basse dent")]
    return out


BODY = corps()


class VanneMere(Conduite):
    ID = "vanne_mere"
    W, H = 120, 80
    BOX = (30, 32, 82, 80)
    MARKS = volant() + BODY

    def rangees(self):
        F = self.f

        def fr(deg=0.0, add=(), moves=(), **kw):
            return F(marks=volant(deg, kw.pop("col", ROUILLE)) + BODY, moves=list(moves), add=list(add), **kw)
        up = lambda k: [("*", move(0, -k))]  # noqa: E731
        jaws = lambda deg: [("pince haute", turn(JAW, -deg)), ("pince basse", turn(JAW, deg)),  # noqa: E731
                            ("pince haute dent", turn(JAW, -deg)), ("pince basse dent", turn(JAW, deg))]
        arm = lambda k: [((("bras",) + PINCE), move(k, 0))]  # noqa: E731
        step = lambda a, b: [("patte1", where(lambda x, y: y > 62, move(a, 0))), ("patte4", where(lambda x, y: y > 62, move(a, 0))),  # noqa: E731
                             ("patte2", where(lambda x, y: y > 64, move(b, 0))), ("patte3", where(lambda x, y: y > 64, move(b, 0)))]
        lift = lambda n, k: [("patte%d" % n, where(lambda x, y: y > 66, move(0, -k)))]  # noqa: E731
        fume = lambda k: bouffee((37 - k, 24 - 3 * k), 2 + k)  # noqa: E731
        idle = [fr(0), fr(4, add=fume(0)), fr(8, moves=up(1), add=fume(1), coeur=1), fr(12, add=fume(2)), fr(8, moves=up(1)), fr(4)]
        walk = [fr(10 * i, moves=step(*s) + lift(1 + i % 4, 2) + (up(1) if i % 2 else []), add=fume(i % 3) if i % 3 == 0 else [])
                for i, s in enumerate(((-2, 2), (-1, 1), (2, -2), (1, -1), (-2, 2), (0, 0)))]
        tele = [fr(0, moves=jaws(8) + arm(-2)), fr(0, moves=jaws(18) + arm(-3), coeur=1), fr(0, moves=jaws(26) + arm(-4), coeur=2),
                fr(0, dx=-1, moves=jaws(28) + arm(-4), coeur=2)]
        snap = [Tm(1, VAPEUR[0], [(108, 40), (110, 48), (108, 58)], "traînée")]
        attack = [fr(0, dx=2, moves=jaws(-4) + arm(6), add=snap), fr(0, dx=3, moves=jaws(-6) + arm(8), coeur=1), fr(0, dx=2, moves=arm(4)), fr(0, dx=1), fr(0)]
        low = [("*", turn((84, 78), 5))]
        spin = lambda i: [Tm(1, VAPEUR[1], [(HUB[0] - 16, HUB[1] - 6 + 4 * i), (HUB[0] - 22, HUB[1] - 4 + 4 * i)], "vent") for i in range(3)]  # noqa: E731
        tr = [fr(30 * i, moves=low + step(-2 * (i > 0), 0), coeur=min(2, i), col=ROUILLE if i < 2 else BRAISE[1:] + [BRAISE[4]])
              for i in range(4)]
        roue_ = [fr(45 * i, moves=low + step(*s), coeur=1 if i % 2 else 0, col=BRAISE[1:] + [BRAISE[4]], add=spin(i) + [Em(ROUILLE[3], 26 - 2 * i, 76, 34 - 2 * i, 79, "poussière")])
                 for i, s in enumerate(((-3, 3), (0, 0), (3, -3), (0, 0)))]
        crouch = [(("patte1", "patte2", "patte3", "patte4"), scale((56, 80), 1.0, 0.8))]
        tb = [fr(0, moves=up(2)), fr(0, moves=up(5), coeur=1), fr(0, moves=up(8), coeur=2), fr(0, dx=1, moves=up(8), coeur=2)]
        choc = [Em(VAPEUR[2], 18, 74, 40, 79, "onde"), Em(VAPEUR[2], 72, 74, 96, 79, "onde"), Em(VAPEUR[1], 24, 75, 34, 78, "onde")]
        belier = [fr(0, moves=crouch + [("*", move(0, 2))], coeur=2, add=choc + etincelle((30, 72)) + etincelle((86, 72))), fr(0, moves=crouch, coeur=1, add=choc),
                  fr(0, moves=up(1)), fr(0)]
        mouth = lambda k: jaws(30 + 4 * k) + arm(-2)  # noqa: E731
        streaks = lambda i: [Tm(1, VAPEUR[1], [(108 - 3 * ((i + j) % 4), 38 + 7 * j), (100 - 3 * ((i + j) % 4), 44 + 3 * j)], "aspiration") for j in range(4)]  # noqa: E731
        ta = [fr(0, moves=jaws(14)), fr(0, moves=jaws(24), coeur=1), fr(0, moves=mouth(0), coeur=2), fr(0, dx=-1, moves=mouth(1), coeur=2)]
        appel = [fr(20 * i, moves=mouth(i % 2), coeur=1 if i % 2 else 2, add=streaks(i)) for i in range(4)]
        limp = [((("bras",) + PINCE), turn((82, 54), 10))] + crouch
        recover = [fr(0, dy=1, moves=limp, coeur=1, add=fume(0)), fr(0, dy=2, moves=limp, add=fume(1)), fr(0, dy=1, moves=limp, add=fume(2))]
        rear = [("*", turn((36, 78), -8))]
        roar = [fr(0), fr(10, moves=rear + jaws(16)), fr(20, moves=rear + jaws(30), coeur=2, add=panache((38, 26), (30, 8), 3, 2, 4)),
                fr(30, moves=rear + jaws(30), coeur=2, add=panache((38, 26), (27, 9), 4, 2, 5)), fr(40, moves=rear + jaws(20), coeur=1, add=fume(2)), fr(0)]
        dull = {"coeur": "#2f6dff"}
        hurt = [fr(0, dx=-2, coeur="h", add=miettes(FER[0], [(40, 36), (84, 40)])), fr(0, dx=-1)]
        black = {("corps : corps", "corps : reflet"): FER[3], ("volant : jante",): ROUILLE[3]}
        sink = lambda deg, dy: [("*", chain(turn((56, 78), deg), move(0, dy)))]  # noqa: E731
        death = [fr(0, dx=-2, coeur="h", cols=dull, add=panache((57, 46), (50, 30), 3, 2, 4)),
                 fr(20, coeur=-1, cols=black, moves=sink(6, 2), add=panache((57, 46), (46, 24), 4, 2, 5)),
                 fr(50, coeur=-1, cols=black, moves=sink(10, 4) + jaws(-10), add=bouffee((44, 30), 6)),
                 fr(80, coeur=-2, cols=black, moves=sink(14, 6) + jaws(-10), add=bouffee((40, 26), 7)),
                 fr(80, coeur=-2, cols=black, moves=sink(14, 6) + jaws(-10), add=bouffee((36, 22), 6)),
                 fr(80, coeur=-2, cols=black, moves=sink(14, 6) + jaws(-10), keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_roue", tr, durations=[0.16, 0.18, 0.2, 0.2]),
            clip("roue", roue_, fps=16, loop=True),
            clip("telegraph_belier", tb, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("belier", belier, durations=[0.08, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("telegraph_appel", ta, durations=[0.16, 0.18, 0.2, 0.2]),
            clip("appel", appel, fps=12, loop=True),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(VanneMere, __name__)
