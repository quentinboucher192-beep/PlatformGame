"""Outremonde, les Cavernes de cristal: Le Clignotin (32x29, box 16x20), a small watchman of crystal: a cloak of cave rock, a pointed
hood of amethyst, a lantern of quartz for a face, a short blade of glass, a heart of plasma. It hardly walks: it goes out here and
lights up again beside Nova (the engine's « blink »), then cuts. Drawn by the kit om_kit_cristal."""
from om_kit_cristal import *  # noqa: F401,F403

DESSIN = """
P #2e2a44 8,27 9,15 14,11 19,15 21,27 [manteau]
P #45405f 10,26 10,16 14,12 14,26 [manteau : clair]
T1 #625e84 10,17 13,13 [manteau : arête]
P #6440a6 8,13 14,2 21,13 [capuche]
P #9468d6 9,12 14,3 14,12 [capuche : clair]
T1 #c9a2f2 13,4 10,10 [capuche : arête]
E #1b4f6e 12,8 18,14 [lanterne : monture]
E #7ff8ff 13,9 17,13 [lanterne]
E #e6fcff 14,10 14,10 [lanterne : reflet]
E #5c1450 12,18 16,22 [logement du coeur]
E #f24fc8 13,19 15,21 [coeur]
E #fff0fb 13,19 13,19 [point blanc]
P #e6fcff 19,17 25,15 20,19 [lame]
T1 #9ef0f6 20,18 24,16 [lame : fil]
"""

BODY = ("manteau", "capuche", "lanterne", "logement du coeur", "coeur", "point blanc", "lame")
WHITE, PALE, GLOWC = "#e6fcff", "#9ef0f6", "#7ff8ff"


class Clignotin(Cristal):
    ID = "clignotin"
    W, H = 32, 29
    SHIFT = (1, 1)
    BOX = (7, 9, 23, 29)                   # x 7..23, y 9..29: pivot [15, 29]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        sway = lambda a: [(BODY, turn((14, 27), a))]  # noqa: E731
        arm = lambda a: [(("lame",), turn((19, 17), a))]  # noqa: E731
        dim = {"lanterne": "#2a8aa6", "lanterne : reflet": "#4fc8d8"}
        idle = [F(), F(moves=sway(2)), F(coeur=1), F(moves=sway(-2)), F(cols=dim), F()]
        walk = [F(moves=sway(a), dy=-1 if a else 0) for a in (0, 4, 0, -4)]
        tele = [F(moves=arm(-30), coeur=1), F(moves=arm(-60), coeur=1, cols={"lanterne": WHITE}),
                F(moves=arm(-80), coeur=2, cols={"lanterne": WHITE}), F(dx=tremble(3, 4), moves=arm(-80), coeur=2, cols={"lanterne": WHITE})]
        attack = [F(dx=2, moves=arm(30), coeur=2), F(dx=3, moves=arm(50), coeur=1), F(dx=1, moves=arm(15))]
        out = [F(cols={"lanterne": WHITE}, coeur=2), F(keep={"*": 0.6}, cols=dim), F(keep={"*": 0.25}, cols=dim),
               self.vide(etincelles(GLOWC, (14, 18), 6, n=6))]
        come = [self.vide(etincelles(GLOWC, (14, 18), 6, n=6)), F(keep={"*": 0.3}), F(keep={"*": 0.65}), F(cols={"lanterne": WHITE})]
        hurt = [F(dx=-2, coeur="h", cols=dim, add=eclats([WHITE, PALE], [(4, 10), (24, 8)])), F(dx=-1)]
        halves = lambda d, dy: [Moitie((14, 0), (14, 28), -d, -1, about=(14, 27), dy=dy), Moitie((14, 0), (14, 28), d, about=(14, 27), dy=dy)]  # noqa: E731
        dull = {"lanterne": "#1b4f6e", "capuche": "#3c2470", "manteau": "#1c1a2c"}
        death = [F(dx=-2, coeur="h", cols=dim, add=[fente([(14, 4), (14, 25)], col="#1c1a2c")]),
                 F(coeur=-1, cols=dull, cut=halves(5, 0)), F(coeur=-2, cols=dull, cut=halves(10, 2)),
                 F(coeur=-2, cols=dull, cut=halves(14, 3), keep={"*": 0.5}),
                 self.vide([facette("#9468d6", 9, 27), facette(PALE, 19, 27), facette(WHITE, 14, 27, 0)])]
        return [
            clip("idle", idle, fps=6),
            clip("move", walk, fps=8),
            clip("telegraph", tele, durations=[0.18, 0.2, 0.22, 0.2]),
            clip("attack", attack, durations=[0.05, 0.08, 0.12], events=[(0, "hit")]),
            clip("teleport_out", out, durations=[0.08, 0.1, 0.1, 0.12], loop=False),
            clip("teleport_in", come, durations=[0.08, 0.1, 0.1, 0.12], loop=False),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.14, 0.3], loop=False),
        ]


emit(Clignotin, __name__)
