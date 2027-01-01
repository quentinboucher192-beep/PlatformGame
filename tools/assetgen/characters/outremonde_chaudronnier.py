"""Outremonde, les Conduits (2.248, a champion): Le Chaudronnier (128x108, box 46x58), an upright copper boiler on two iron stumps
that took up a forge hammer. A furnace door in its belly (its mouth: it spits burning cinders), a chimney on its cap, a gauge for
an eye, its heart a pilot light above the door. It strikes the floor, spits cinders, jumps and falls with all its weight, and its
valve purges a burning jet. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403

SHOULDER = (80, 56)
HAMMER = ("bras", "manche", "masse")
DOOR = ("porte", "charnière")


def corps():
    out = []
    for x, s in ((52, -1), (70, 1)):  # the two stumps
        out += tuyau([(x, 78), (x + 2 * s, 87), (x + s, 91)], 7, FER, "jambe%d" % (1 if s < 0 else 2))
        out += dome(x - 6 + 2 * s, 88, x + 6 + 2 * s, 96, FER, "pied%d" % (1 if s < 0 else 2), eclat=False)
    out += tuyau([(50, 36), (50, 20)], 6, FER, "cheminée")
    out += [Em(FER[3], 45, 18, 55, 22, "cheminée : bord"), Em(NUIT[1], 47, 18, 53, 20, "cheminée : creux")]
    out += plaque([(41, 46), (81, 46), (83, 80), (39, 80)], CUIVRE, "ventre")
    out += dome(41, 32, 81, 56, CUIVRE, "chapeau")
    for y in (56, 76):
        out += tuyau([(40, y), (82, y)], 3, FER, "cerclage")
    out += rivets([(44, 52), (78, 52), (44, 66), (78, 66), (50, 80), (72, 80)], CUIVRE[0], "ventre")
    out += [Tm(1, VERT[2], [(42, 70), (46, 74), (46, 79)], "ventre : vert-de-gris"), Tm(1, VERT[1], [(80, 60), (79, 66)], "ventre : vert-de-gris")]
    out += plaque([(53, 60), (71, 60), (71, 75), (53, 75)], FER, "porte")
    out += [Em(BRAISE[3], 56, 63, 68, 72, "foyer"), Em(BRAISE[2], 58, 65, 66, 71, "foyer : braise"), Em(BRAISE[1], 60, 67, 63, 69, "foyer : flamme")]
    out += [Tm(1, FER[3], [(x, 62), (x, 73)], "grille") for x in (58, 62, 66)]
    out += [Tm(2, FER[1], [(52, 61), (52, 74)], "charnière")]
    out += jauge((72, 46), 4, "oeil", aiguille=20)
    out += coeur_veilleuse((61, 51), 3)
    out += tuyau([SHOULDER, (88, 62), (93, 54)], 6, FER, "bras")
    out += [Tm(3, LAITON[3], [(93, 56), (93, 24)], "manche"), Tm(1, LAITON[1], [(92, 54), (92, 26)], "manche")]
    out += plaque([(84, 14), (102, 14), (102, 26), (84, 26)], FER, "masse")
    out += rivets([(86, 16), (100, 16), (86, 24), (100, 24)], FER[0], "masse")
    return out


BODY = corps()


class Chaudronnier(Conduite):
    ID = "chaudronnier"
    W, H = 128, 108
    SHIFT = (0, 12)
    BOX = (38, 50, 84, 108)
    MARKS = BODY

    def rangees(self):
        F = self.f
        up = lambda k: [("*", move(0, -k))]  # noqa: E731
        swing = lambda deg: [(HAMMER, turn(SHOULDER, deg))]  # noqa: E731
        fume = lambda k: bouffee((50 - k, 14 - 3 * k), 2 + k)  # noqa: E731
        hot = lambda n: {"foyer : braise": BRAISE[1], "foyer : flamme": BRAISE[0]} if n else None  # noqa: E731
        step = lambda a: [("jambe1", where(lambda x, y: y > 82, move(a, 0))), ("pied1", move(a, 0)),  # noqa: E731
                          ("jambe2", where(lambda x, y: y > 82, move(-a, 0))), ("pied2", move(-a, 0))]
        idle = [F(), F(add=fume(0)), F(moves=up(1), add=fume(1), coeur=1), F(add=fume(2)), F(moves=up(1)), F()]
        walk = [F(moves=step(s) + (up(1) if i % 2 else []) + swing(3 * (i % 2)), add=fume(i % 3) if i % 2 == 0 else []) for i, s in enumerate((-3, -1, 2, 3, 1, -2))]
        tele = [F(moves=swing(-30)), F(moves=swing(-70) + up(1), coeur=1), F(moves=swing(-100) + up(2), coeur=2), F(dx=-1, moves=swing(-105) + up(2), coeur=2)]
        choc = [Em(VAPEUR[2], 86, 90, 112, 96, "onde"), Em(VAPEUR[1], 90, 91, 102, 95, "onde")]
        attack = [F(dx=2, moves=swing(30), add=choc + etincelle((96, 88)), coeur=2), F(dx=2, moves=swing(32), add=choc, coeur=1), F(dx=1, moves=swing(30)), F(moves=swing(10)), F()]
        opened = [(DOOR, where(lambda x, y: x > 53, scale((53, 67), 0.25, 1.0)))]
        crache = lambda i: [Em(BRAISE[2], 74 + 6 * i, 64 - 2 * i, 78 + 6 * i, 68 - 2 * i, "escarbille"), Px(BRAISE[0], (76 + 6 * i, 65 - 2 * i), "escarbille")]  # noqa: E731
        tg = [F(moves=up(1), cols=hot(1)), F(moves=up(2) + opened, coeur=1, cols=hot(1)), F(moves=up(2) + opened, coeur=2, cols=hot(1), add=etincelle((62, 66))),
              F(dx=-1, moves=up(2) + opened, coeur=2, cols=hot(1), add=etincelle((62, 64)))]
        gueule = [F(dx=1, moves=opened, coeur=2, cols=hot(1), add=crache(0) + crache(2)), F(dx=1, moves=opened, coeur=1, cols=hot(1), add=crache(1) + crache(3)),
                  F(moves=opened, cols=hot(1), add=fume(1)), F()]
        squat = [(("jambe1", "jambe2"), scale((61, 96), 1.0, 0.6)), (("*",), move(0, 4))]
        ts = [F(moves=squat + swing(-20)), F(moves=squat + swing(-40), coeur=1), F(moves=squat + swing(-50), coeur=2, add=fume(0)), F(dy=1, moves=squat + swing(-50), coeur=2)]
        saut = [F(dy=-6, moves=swing(-60), coeur=1, add=panache((50, 14), (46, 2), 3, 2, 3)), F(dy=-8, moves=swing(-70)), F(dy=-6, moves=swing(-30)),
                F(moves=squat, coeur=2, add=choc + [Em(VAPEUR[2], 14, 90, 40, 96, "onde")]), F(moves=up(1)), F()]
        valve = lambda k: panache((50, 14), (50 + 14 * k, 4), 4, 2, 4 + k, "purge", [BRAISE[0], BRAISE[1], BRAISE[2], BRAISE[3]])  # noqa: E731
        tp = [F(cols=hot(1)), F(coeur=1, cols=hot(1), add=fume(0)), F(coeur=2, cols=hot(1), add=etincelle((50, 16))), F(dx=-1, coeur=2, cols=hot(1), add=etincelle((50, 14)))]
        purge = [F(coeur=2, cols=hot(1), add=valve(1)), F(coeur=1, cols=hot(1), add=valve(2)), F(cols=hot(1), add=valve(3)), F(add=fume(2))]
        limp = swing(20) + [("*", move(0, 1))]
        recover = [F(moves=limp, coeur=1, add=fume(0)), F(moves=limp, add=fume(1)), F(moves=swing(10), add=fume(2))]
        roar = [F(), F(moves=swing(-40) + opened, cols=hot(1)), F(moves=swing(-90) + opened, coeur=2, cols=hot(1), add=panache((50, 16), (44, 4), 3, 2, 4)),
                F(moves=swing(-100) + opened, coeur=2, cols=hot(1), add=panache((50, 16), (40, 4), 4, 2, 5)), F(moves=swing(-50), coeur=1, add=fume(2)), F()]
        dull = {"coeur": "#2f6dff", "foyer : braise": BRAISE[3], "foyer : flamme": BRAISE[3]}
        hurt = [F(dx=-2, coeur="h", add=miettes(CUIVRE[0], [(40, 40), (82, 44)])), F(dx=-1)]
        black = {("ventre : corps", "chapeau : corps", "chapeau : reflet", "ventre : reflet"): CUIVRE[3], "foyer : braise": FER[3], "foyer : flamme": FER[3]}
        tip = lambda deg, dy: [("*", chain(turn((61, 96), deg), move(0, dy)))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull, add=panache((61, 50), (56, 30), 3, 2, 4)),
                 F(coeur=-1, cols=black, moves=swing(30) + tip(-6, 0), add=panache((50, 14), (44, 2), 3, 2, 4)),
                 F(coeur=-1, cols=black, moves=swing(60) + tip(-12, 2), add=bouffee((44, 20), 6)),
                 F(coeur=-2, cols=black, moves=swing(80) + tip(-18, 4), add=bouffee((40, 18), 7)),
                 F(coeur=-2, cols=black, moves=swing(80) + tip(-18, 4), add=bouffee((36, 14), 6)),
                 F(coeur=-2, cols=black, moves=swing(80) + tip(-18, 4), keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_gueule", tg, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("gueule", gueule, durations=[0.06, 0.08, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_saut", ts, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("saut", saut, durations=[0.12, 0.14, 0.14, 0.1, 0.1, 0.1]),
            clip("telegraph_purge", tp, durations=[0.16, 0.18, 0.2, 0.2]),
            clip("purge", purge, fps=12, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(Chaudronnier, __name__)
