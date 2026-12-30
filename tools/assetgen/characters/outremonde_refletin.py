"""Outremonde, les Cavernes de cristal: Le Reflétin (28x32, box 14x22), a shard of mirror that kept Nova's reflection: a tall
faceted shard of quartz on two pointed legs, a diamond head with one slit of an eye, a blade of white glass for an arm, a heart of
plasma in its chest. It walks Nova's own path, a second behind her (the engine's « shadow »). Drawn by the kit om_kit_cristal."""
from om_kit_cristal import *  # noqa: F401,F403

DESSIN = """
T2 #2a8aa6 12,21 11,28 [jambe : arrière]
P #4fc8d8 14,7 19,11 19,21 14,24 9,21 9,11 [corps]
P #9ef0f6 14,8 14,23 10,20 10,12 [corps : facette]
T1 #e6fcff 13,9 10,12 [corps : arête]
P #9ef0f6 14,1 18,5 14,8 10,5 [tête]
P #4fc8d8 14,2 18,5 14,8 [tête : ombre]
T1 #e6fcff 13,2 11,4 [tête : arête]
T1 #101428 14,5 16,5 [oeil]
T2 #4fc8d8 16,21 17,28 [jambe : avant]
E #1b4f6e 12,13 16,17 [logement du coeur]
E #f24fc8 13,14 15,16 [coeur]
E #fff0fb 13,14 13,14 [point blanc]
P #e6fcff 18,12 24,17 18,15 [lame]
T1 #9ef0f6 19,14 23,17 [lame : fil]
"""

HIP = (14, 21)
BODY = ("corps", "tête", "oeil", "logement du coeur", "coeur", "point blanc", "lame")
FAR, NEAR = ("jambe : arrière",), ("jambe : avant",)
WHITE, PALE, DEEP = "#e6fcff", "#9ef0f6", "#2a8aa6"


class Refletin(Cristal):
    ID = "refletin"
    W, H = 28, 32
    BOX = (7, 9, 21, 31)                   # x 7..21, y 9..31: pivot [14, 31]
    SHIFT = (0, 2)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        legs = lambda a: [(FAR, turn(HIP, a)), (NEAR, turn(HIP, -a))]  # noqa: E731
        arm = lambda a: [(("lame",), turn((18, 13), a))]  # noqa: E731
        bob = lambda d: [(BODY, move(0, d))]  # noqa: E731
        idle = [F(), F(moves=bob(-1)), F(moves=bob(-1), coeur=1), F()]
        stride = (0, 18, 28, 18, 0, -18, -28, -18)
        walk = [F(moves=legs(a) + bob(-1 if abs(a) == 18 else 0)) for a in stride]
        tele = [F(moves=arm(-30), coeur=1), F(moves=arm(-60) + bob(-1), coeur=1, cols={"oeil": "#f24fc8"}),
                F(moves=arm(-80) + bob(-1), coeur=2, cols={"oeil": "#f24fc8"}),
                F(dx=tremble(3, 4), moves=arm(-80) + bob(-1), coeur=2, cols={"oeil": "#f24fc8"})]
        attack = [F(dx=2, moves=arm(40) + legs(18), coeur=2), F(dx=3, moves=arm(60) + legs(24), coeur=1), F(dx=1, moves=arm(20))]
        hurt = [F(dx=-2, coeur="h", add=eclats([WHITE, PALE], [(5, 12), (22, 9)])), F(dx=-1)]
        halves = lambda d, dy: [Moitie((14, 0), (14, 30), -d, -1, about=(14, 29), dy=dy), Moitie((14, 0), (14, 30), d, about=(14, 29), dy=dy)]  # noqa: E731
        dull = {"corps": DEEP, "tête": DEEP, "lame": PALE}
        death = [F(dx=-2, coeur="h", add=[fente([(14, 3), (14, 23)], col="#1b4f6e")]),
                 F(coeur=-1, cols=dull, cut=halves(5, 0)),
                 F(coeur=-2, cols=dull, cut=halves(10, 2)),
                 F(coeur=-2, cols=dull, cut=halves(14, 4), keep={"*": 0.5}),
                 self.vide([facette(PALE, 9, 29), facette(WHITE, 19, 29), facette(DEEP, 14, 29, 0)])]
        return [
            clip("idle", idle, fps=6),
            clip("move", walk, fps=14, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.12, 0.14, 0.12]),
            clip("attack", attack, durations=[0.05, 0.08, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.14, 0.3], loop=False),
        ]


emit(Refletin, __name__)
