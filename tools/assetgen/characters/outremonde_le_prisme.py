"""Outremonde, les Cavernes de cristal: Le Prisme (120x116, box 56x84), the guardian of the region. The first light that fell to the
bottom of the world was caught in a crystal, and the crystal began to think. A tall hexagonal prism of quartz floating over the
ground, a crown of three amethyst points on its top, a slit of a visor, two floating blades of crystal for arms, a skirt of amethyst
points under it, and in its middle a heart of captive light (#7ff8ff). Shards float round it.
Hit parts (`cv.tag`, tools/assetgen/hitparts.py, profile « rig »): corps, cœur, couronne, facettes; the floating shards and what an
attack adds are effects, never a part. Drawn by the kit om_kit_cristal.

    python3 tools/assetgen/characters/outremonde_le_prisme.py              x1: assets/sprites/enemies/le_prisme.png
                                                                           and assets/animations/le_prisme.json
    python3 tools/assetgen/characters/outremonde_le_prisme.py --scale 4 --out DIR    the x4, never under assets/
"""
from om_kit_cristal import *  # noqa: F401,F403

DESSIN = """
P #6440a6 22,40 26,36 28,42 24,46 [flottant : un]
P #4fc8d8 94,30 98,26 101,32 97,36 [flottant : deux]
P #9468d6 98,70 102,66 104,72 100,76 [flottant : trois]
P #3c2470 36,78 42,98 50,80 [facettes : gauche]
P #3c2470 70,80 78,98 84,78 [facettes : droite]
P #2a8aa6 44,40 60,30 76,40 78,82 60,92 42,82 [corps]
P #4fc8d8 45,41 60,31 60,91 43,82 [corps : face claire]
P #9ef0f6 47,44 56,38 56,84 47,80 [corps : reflet]
T1 #e6fcff 47,43 57,37 [corps : arête]
T1 #1b4f6e 60,31 60,91 [corps : arête du milieu]
P #6440a6 40,80 60,108 60,82 [facettes : avant]
P #9468d6 60,82 60,108 80,80 [facettes : avant claire]
T1 #f0dcff 58,86 58,100 [facettes : reflet]
P #9468d6 47,41 50,22 55,36 [couronne : gauche]
P #c9a2f2 54,34 60,8 66,34 [couronne : milieu]
P #9468d6 65,36 70,22 73,41 [couronne : droite]
T1 #f0dcff 59,13 57,28 [couronne : reflet]
T2 #101428 51,50 69,50 [visière]
E #1b4f6e 51,58 69,76 [logement du coeur]
E #7ff8ff 53,60 67,74 [coeur]
E #e6fcff 55,62 57,64 [point blanc]
P #2a8aa6 28,50 37,43 40,70 31,78 [bras : gauche]
P #4fc8d8 29,51 36,45 38,69 32,75 [bras : gauche clair]
P #4fc8d8 83,43 93,51 90,77 80,70 [bras : droit]
P #9ef0f6 84,45 91,52 89,74 82,69 [bras : droit clair]
T1 #e6fcff 85,46 90,51 [bras : arête]
"""

PARTS = {"corps": "corps", "visière": "corps", "bras": "corps", "couronne": "couronne", "facettes": "facettes",
         "logement du coeur": "cœur", "coeur": "cœur", "point blanc": "cœur"}
MID = (60, 62)
FLOAT = ("flottant",)
CROWN = ("couronne",)
RIGHT = ("bras : droit", "bras : droit clair", "bras : arête")
LEFT = ("bras : gauche", "bras : gauche clair")
WHITE, PALE, GLOWC, PINK, LILAC = "#e6fcff", "#9ef0f6", "#7ff8ff", "#ff9be6", "#c9a2f2"


def rayons(k, col=GLOWC):
    """The light gathered at its visor before a beam: short strokes converging on it, closer and closer."""
    out = []
    for dx, dy in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
        a = (60 + dx * (16 - 4 * k), 50 + dy * (12 - 3 * k))
        b = (60 + dx * (12 - 4 * k), 50 + dy * (9 - 3 * k))
        out.append(Tm(1, col, [a, b], "rayon", bare=True))
    return out


class LePrisme(Cristal):
    ID = "le_prisme"
    W, H = 120, 116
    SHIFT = (0, 4)
    BOX = (32, 28, 88, 112)                # x 32..88, y 28..112: pivot [60, 112]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    PARTS = PARTS
    CENTER = MID

    def rangees(self):
        F = self.f
        spin = lambda a: [(FLOAT, turn(MID, a))]  # noqa: E731
        hover = lambda d: [(tuple(k for k in PARTS), move(0, d))]  # noqa: E731
        right = lambda a: [(RIGHT, turn((84, 46), a))]  # noqa: E731
        left = lambda a: [(LEFT, turn((36, 46), -a))]  # noqa: E731
        crown = lambda d: [(CROWN, move(0, d))]  # noqa: E731
        bob = (0, -1, -2, -2, -1, 0)
        idle = [F(moves=spin(8 * i) + hover(bob[i]), coeur=1 if i == 3 else 0) for i in range(6)]
        walk = [F(tilt=4, moves=spin(12 * i) + hover(bob[i])) for i in range(6)]
        hot = {"coeur": WHITE}
        tele_f = [F(moves=right(-30) + spin(4), coeur=1), F(moves=right(-60) + spin(8) + hover(-1), coeur=1),
                  F(moves=right(-90) + spin(12) + hover(-2), coeur=2), F(dx=tremble(3, 4), moves=right(-95) + spin(12) + hover(-2), coeur=2),
                  F(dx=tremble(2, 4), moves=right(-95) + spin(12) + hover(-2), coeur=2, cols=hot), F(moves=right(-95) + spin(16) + hover(-2), coeur=2)]
        swing = [F(dx=3, moves=right(40) + spin(20), coeur=2, add=[Tm(1, WHITE, [(96, 60), (100, 76), (96, 92)], "trait", bare=True)]),
                 F(dx=3, moves=right(70) + spin(24), coeur=1), F(dx=2, moves=right(50) + spin(28), coeur=1), F(dx=1, moves=right(20)),
                 F(moves=right(5)), F()]
        tele_r = [F(moves=crown(-1) + spin(4), coeur=1, add=rayons(0)), F(moves=crown(-2) + spin(8), coeur=1, add=rayons(1)),
                  F(moves=crown(-3) + spin(12), coeur=2, add=rayons(2)), F(dx=tremble(3, 4), moves=crown(-3) + spin(12), coeur=2, cols=hot, add=rayons(3)),
                  F(dx=tremble(2, 4), moves=crown(-3) + spin(16), coeur=2, cols=hot, add=rayons(3)), F(moves=crown(-3) + spin(16), coeur=2, cols=hot)]
        beam = [F(moves=crown(-3) + spin(20), coeur=2, cols={"visière": WHITE, "coeur": WHITE}),
                F(moves=crown(-2) + spin(24), coeur=2, cols={"visière": GLOWC}), F(moves=crown(-1) + spin(28), coeur=1, cols={"visière": GLOWC}),
                F(moves=spin(32), coeur=1), F(moves=spin(36)), F()]
        tele_e = [F(moves=right(-20) + left(-20), coeur=1), F(moves=right(-45) + left(-45) + hover(-1), coeur=1),
                  F(moves=right(-70) + left(-70) + hover(-2), coeur=2), F(dx=tremble(3, 4), moves=right(-75) + left(-75) + hover(-2), coeur=2),
                  F(dx=tremble(2, 4), moves=right(-75) + left(-75) + hover(-2), coeur=2, cols=hot), F(moves=right(-75) + left(-75) + hover(-2), coeur=2)]
        shards = [F(moves=right(-10) + left(-10), coeur=2, add=etincelles(PALE, (74, 44), 8, n=5)),
                  F(moves=right(10) + left(10), coeur=1, add=etincelles(WHITE, (74, 44), 11, n=5, turn_=0.5)),
                  F(moves=right(5) + left(5), coeur=1), F(), F(), F()]
        tele_p = [F(moves=crown(-1) + spin(10), coeur=1), F(moves=crown(-2) + spin(20) + hover(-2), coeur=1),
                  F(moves=crown(-4) + spin(30) + hover(-3), coeur=2), F(dx=tremble(3, 4), moves=crown(-4) + spin(40) + hover(-3), coeur=2),
                  F(dx=tremble(2, 4), moves=crown(-4) + spin(50) + hover(-3), coeur=2, cols=hot), F(moves=crown(-4) + spin(60) + hover(-3), coeur=2)]
        pluie = [F(moves=crown(-4) + spin(70) + hover(-3), coeur=2, cols={"couronne": PINK}), F(moves=crown(-2) + spin(80) + hover(-2), coeur=1),
                 F(moves=crown(-1) + spin(90) + hover(-1), coeur=1), F(moves=spin(100)), F(moves=spin(110)), F()]
        tele_s = [F(coeur=1, cols=hot), F(coeur=2, cols={"corps": PALE}), F(coeur=2, cols={"corps": WHITE, "corps : face claire": WHITE}),
                  F(dx=tremble(3, 4), coeur=2, keep={"*": 0.75}, cols={"corps": WHITE}),
                  F(dx=tremble(2, 4), coeur=2, keep={"*": 0.5}, cols={"corps": WHITE}), F(coeur=2, keep={"*": 0.3})]
        pas = [self.vide(etincelles(GLOWC, MID, 20, n=8)), F(coeur=1, keep={"*": 0.35}), F(coeur=1, keep={"*": 0.7}),
               F(coeur=2, cols=hot), F(coeur=1), F()]
        ring = lambda r, t=0.0: etincelles(PALE, MID, r, n=10, turn_=t, bare=True)  # noqa: E731
        tele_c = [F(moves=spin(30), coeur=1, add=ring(40)), F(moves=spin(60) + hover(-1), coeur=1, add=ring(36, 0.3)),
                  F(moves=spin(90) + hover(-2), coeur=2, add=ring(32, 0.6)), F(dx=tremble(3, 4), moves=spin(120) + hover(-2), coeur=2, add=ring(30)),
                  F(dx=tremble(2, 4), moves=spin(150) + hover(-2), coeur=2, cols=hot, add=ring(30, 0.5)), F(moves=spin(180) + hover(-2), coeur=2, cols=hot)]
        couronne = [F(moves=spin(200), coeur=2, cols=hot, add=ring(34)), F(moves=spin(220), coeur=2, add=ring(42, 0.5)),
                    F(moves=spin(240), coeur=1, add=ring(50)), F(moves=spin(260), coeur=1, add=ring(56, 0.5)), F(moves=spin(280)), F()]
        roar = [F(moves=crown(-2) + right(-40) + left(-40), coeur=2), F(dx=tremble(1, 4), moves=crown(-4) + right(-70) + left(-70), coeur=2, cols=hot),
                F(dx=tremble(2, 4), moves=crown(-4) + right(-80) + left(-80), coeur=2, cols=hot), F(dx=tremble(3, 4), moves=crown(-3) + right(-60) + left(-60), coeur=2),
                F(moves=crown(-1) + right(-20) + left(-20), coeur=1), F()]
        hurt = [F(dx=-3, coeur="h", add=eclats([WHITE, PALE], [(26, 30), (92, 22), (98, 50)])), F(dx=-1, coeur="h"), F()]
        halves = lambda d, dy: [Moitie((60, 0), (60, 112), -d, -1, about=(60, 106), dy=dy), Moitie((60, 0), (60, 112), d, about=(60, 106), dy=dy)]  # noqa: E731
        dull = {"corps": "#1b4f6e", "corps : face claire": "#2a8aa6", "corps : reflet": "#4fc8d8", "couronne": "#3c2470", "bras": "#2a8aa6"}
        death = [F(dx=-2, coeur="h", add=[fente([(60, 12), (60, 100)], col="#1b4f6e")]),
                 F(dx=2, coeur="h", add=[fente([(60, 12), (60, 100)], col="#1b4f6e")] + etincelles(WHITE, MID, 30, n=10)),
                 F(coeur=-1, cols=dull, cut=halves(3, 0), hide=FLOAT),
                 F(coeur=-2, cols=dull, cut=halves(6, 2), hide=FLOAT),
                 F(coeur=-2, cols=dull, cut=halves(9, 4), hide=FLOAT),
                 F(coeur=-2, cols=dull, cut=halves(12, 6), hide=FLOAT, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, cut=halves(14, 8), hide=FLOAT, keep={"*": 0.3}),
                 self.vide([facette(LILAC, 44, 109, 2), facette(PALE, 76, 109, 2), facette(WHITE, 60, 109, 1),
                            facette("#9468d6", 34, 109), facette(GLOWC, 88, 109)])]
        return [
            clip("idle", idle, fps=7),
            clip("walk", walk, fps=8),
            clip("telegraph_facette", tele_f, durations=[0.14] * 5 + [0.15]),
            clip("facette", swing, durations=[0.04] * 5 + [0.05], events=[(0, "fire")]),
            clip("telegraph_rayon", tele_r, durations=[0.16] * 5 + [0.2]),
            clip("rayon", beam, durations=[0.1] * 6, events=[(0, "fire")]),
            clip("telegraph_eclats", tele_e, durations=[0.12] * 5 + [0.15]),
            clip("eclats", shards, durations=[0.06] * 6, events=[(0, "fire")]),
            clip("telegraph_pluie", tele_p, durations=[0.14] * 5 + [0.15]),
            clip("pluie", pluie, durations=[0.06] * 6, events=[(0, "fire")]),
            clip("telegraph_pas", tele_s, durations=[0.14] * 5 + [0.15]),
            clip("pas", pas, durations=[0.06] * 6, events=[(0, "fire")]),
            clip("telegraph_couronne", tele_c, durations=[0.16] * 5 + [0.2]),
            clip("couronne", couronne, durations=[0.08] * 6, events=[(0, "fire")]),
            clip("roar", roar, durations=[0.14] * 6, loop=False),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.12, 0.12, 0.12, 0.14, 0.14, 0.16, 0.18, 0.4], loop=False),
        ]


emit(LePrisme, __name__)
