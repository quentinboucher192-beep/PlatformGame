"""Outremonde, les Conduits (2.248, a lord of the place): Le Grand Piston (116x124, box 48x60), a hydraulic press that started
to walk: two iron columns for legs under a riveted crossbeam, a steel rod and a great ram in the middle, a gauge for an eye on
the beam, its heart a pilot light in its cylinder. It crushes, sends a wave along the floor, jumps and falls, and charges on its
connecting rods. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403

RAM = ("tige", "bélier")


def corps(ram=0.0, spread=0.0, lean=0.0):
    out = []
    for x, s in ((36, -1), (68, 1)):  # the columns and their feet
        x2 = x + s * spread
        out += tuyau([(x, 58), (x2, 96)], 9, FER, "colonne%d" % (1 if s < 0 else 2))
        out += plaque([(x2 - 8, 100), (x2 - 6, 96), (x2 + 6, 96), (x2 + 8, 100), (x2 + 8, 108), (x2 - 8, 108)], FER, "pied%d" % (1 if s < 0 else 2))
        out += [Tm(1, CUIVRE[2], [(x + s, 66), (x2 + s, 90)], "colonne%d : tuyau" % (1 if s < 0 else 2))]
    out += tuyau([(52, 60), (52, 74 + ram)], 5, ["#ffffff"] + FER[:3] + [FER[3]], "tige")
    out += plaque([(38, 74 + ram), (66, 74 + ram), (68, 86 + ram), (36, 86 + ram)], FER, "bélier")
    out += rivets([(40, 78 + ram), (64, 78 + ram), (52, 84 + ram)], FER[0], "bélier")
    out += plaque([(38, 34), (66, 34), (66, 60), (38, 60)], CUIVRE, "cylindre")
    out += coeur_veilleuse((52, 48), 4)
    out += plaque([(24, 26), (80, 26), (82, 36), (22, 36)], FER, "traverse")
    out += rivets([(26 + 7 * k, 30) for k in range(8)], FER[0], "traverse")
    out += jauge((72, 20), 5, "oeil", aiguille=20 + lean * 4)
    out += tuyau([(30, 26), (30, 12)], 4, CUIVRE, "soupape")
    out += [Em(LAITON[2], 26, 8, 34, 13, "soupape : chapeau")]
    return out


class GrandPiston(Conduite):
    ID = "grand_piston"
    W, H = 116, 124
    SHIFT = (6, 12)
    BOX = (34, 64, 82, 124)
    MARKS = corps()

    def rangees(self):
        F = self.f
        fr = lambda ram=0.0, spread=0.0, **kw: F(marks=corps(ram, spread), **kw)  # noqa: E731
        up = lambda k: [("*", move(0, -k))]  # noqa: E731
        fume = lambda k: bouffee((30 - k, 4 - 2 * k + 4), 2 + k)  # noqa: E731
        step = lambda a: [("pied1", move(a, -abs(a) // 2)), ("colonne1", where(lambda x, y: y > 80, move(a, 0))),  # noqa: E731
                          ("pied2", move(-a, -abs(a) // 2)), ("colonne2", where(lambda x, y: y > 80, move(-a, 0)))]
        idle = [fr(0), fr(1, add=fume(0)), fr(2, moves=up(1), coeur=1, add=fume(1)), fr(1, add=fume(2)), fr(0, moves=up(1)), fr(0)]
        walk = [fr(i % 3, moves=step(s) + (up(1) if i % 2 else []), add=fume(i % 3) if i % 2 == 0 else []) for i, s in enumerate((-4, -2, 2, 4, 2, -2))]
        tele = [fr(-6, moves=up(1)), fr(-12, moves=up(2), coeur=1), fr(-16, moves=up(3), coeur=2), fr(-16, moves=up(3), coeur=2, dx=-1, add=fume(1))]
        choc = [Em(VAPEUR[2], 30, 106, 74, 112, "onde"), Em(VAPEUR[1], 40, 107, 64, 111, "onde")]
        attack = [fr(18, coeur=2, add=choc + etincelle((44, 104)) + etincelle((60, 104))), fr(18, coeur=1, add=choc), fr(10), fr(4), fr(0)]
        tf = [fr(-4, spread=2), fr(-8, spread=4, coeur=1, moves=up(2)), fr(-12, spread=6, coeur=2, moves=up(4)), fr(-12, spread=6, coeur=2, moves=up(4), dx=1)]
        onde = lambda i: [Em(VAPEUR[2], 4 - 2 * i, 104, 26, 112, "onde"), Em(VAPEUR[2], 78, 104, 100 + 2 * i, 112, "onde")]  # noqa: E731
        frappe = [fr(16, spread=6, coeur=2, add=onde(0) + choc), fr(16, spread=6, coeur=1, add=onde(1)), fr(8, spread=3), fr(0)]
        squat = [(("colonne1", "colonne2"), scale((52, 108), 1.0, 0.75)), ("*", move(0, 6))]
        ts = [fr(0, moves=squat), fr(-4, moves=squat, coeur=1), fr(-8, moves=squat, coeur=2, add=fume(0)), fr(-8, moves=squat, coeur=2, dy=1)]
        saut = [fr(-10, dy=-8, coeur=1, add=panache((30, 8), (24, 2), 3, 2, 3)), fr(-10, dy=-10), fr(4, dy=-6), fr(18, moves=squat, coeur=2, add=choc + onde(0)), fr(6), fr(0)]
        tch = [fr(0, moves=[("*", turn((52, 108), 6))]), fr(0, moves=[("*", turn((52, 108), 10))] + step(-3), coeur=1), fr(0, moves=[("*", turn((52, 108), 12))] + step(-4), coeur=2),
               fr(0, moves=[("*", turn((52, 108), 12))] + step(-4), coeur=2, dx=-1)]
        charge = [fr(i % 2 * 2, moves=[("*", turn((52, 108), 12))] + step(s), coeur=1 if i % 2 else 2, add=[Em(FER[3], 8 - 2 * i, 106, 18 - 2 * i, 110, "poussière")])
                  for i, s in enumerate((-4, 0, 4, 0))]
        recover = [fr(6, moves=[("*", move(0, 1))], coeur=1, add=fume(0)), fr(8, moves=[("*", move(0, 2))], add=fume(1)), fr(4, add=fume(2))]
        roar = [fr(0), fr(-8, moves=up(2)), fr(-16, moves=up(4), coeur=2, add=panache((30, 8), (22, 0), 4, 2, 4)), fr(-16, moves=up(4), coeur=2, add=panache((30, 8), (20, 0), 4, 2, 5)),
                fr(-8, coeur=1), fr(0)]
        hurt = [fr(0, dx=-2, coeur="h", add=miettes(FER[0], [(30, 30), (76, 32)])), fr(0, dx=-1)]
        black = {("traverse : corps", "cylindre : corps", "cylindre : reflet", "bélier : corps"): FER[3]}
        tip = lambda deg, dy: [("*", chain(turn((52, 108), deg), move(0, dy)))]  # noqa: E731
        death = [fr(0, dx=-2, coeur="h", add=panache((52, 48), (46, 28), 3, 2, 4)), fr(10, coeur=-1, cols=black, moves=tip(-6, 0), add=panache((30, 8), (24, 0), 3, 2, 4)),
                 fr(18, coeur=-1, cols=black, moves=tip(-12, 2), add=bouffee((30, 10), 6)), fr(20, coeur=-2, cols=black, moves=tip(-18, 4), add=bouffee((26, 10), 7)),
                 fr(20, coeur=-2, cols=black, moves=tip(-18, 4)), fr(20, coeur=-2, cols=black, moves=tip(-18, 4), keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=7, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_frappe", tf, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("frappe", frappe, durations=[0.06, 0.08, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_saut", ts, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("saut", saut, durations=[0.12, 0.14, 0.14, 0.1, 0.1, 0.1]),
            clip("telegraph_charge", tch, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("charge", charge, fps=14, loop=True),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(GrandPiston, __name__)
