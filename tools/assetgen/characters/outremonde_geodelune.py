"""Outremonde, l'Archipel des lunes: la Géodelune (46x40, box 28x26), a geode adrift between the moons: a heavy ball of regolith in
three plates, split down its back where its crystals of opal show, two small wings of dust that keep it up. Its plates break one
after the other (the engine's « armorPlates »); its back, where the crystals are, is its weak side. Broken, two Lunules fly out
of it (« deathSpawn »). It flies. Drawn by the kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #6a6456 14,14 8,6 4,8 7,15 [aile : arrière]
E #6a6456 9,10 37,38 [corps : ombre]
E #958e7a 9,9 37,35 [corps]
P #86d8d2 9,18 14,13 13,20 16,26 11,31 9,26 [cristaux]
P #e4fbf6 10,19 13,16 12,22 11,27 [cristaux : clair]
P #bdb6a0 15,10 26,9 33,13 22,16 [plaque : haut]
P #bdb6a0 23,17 34,15 37,22 33,28 24,24 [plaque : avant]
P #bdb6a0 15,28 23,26 32,30 25,35 16,33 [plaque : bas]
T1 #ddd8c4 17,11 24,10 [plaque : reflet]
E #30495a 16,18 21,23 [logement du coeur]
E #7fe8ff 17,19 20,22 [coeur]
E #e8fdff 17,19 17,19 [point blanc]
E #0c1218 30,19 31,21 [oeil]
P #958e7a 16,14 11,5 6,6 10,14 [aile : avant]
"""

SHOULDER = (14, 14)
NEAR, FAR = ("aile : avant",), ("aile : arrière",)
PLATES = ("plaque",)
GREY, OPAL = "#958e7a", "#86d8d2"


class Geodelune(Bete):
    ID = "geodelune"
    REGION = "archipel"
    W, H = 46, 40
    SHIFT = (3, 1)
    BOX = (12, 11, 40, 37)                 # x 12..40, y 11..37: pivot [26, 37]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (25, 24)

    def rangees(self):
        F = self.f
        flap = lambda a: [(NEAR, turn(SHOULDER, -a)), (FAR, turn(SHOULDER, -0.7 * a))]  # noqa: E731
        idle = [F(moves=flap(a), dy=d) for a, d in ((0, 0), (20, 0), (40, 1), (20, 1), (0, 0), (-10, -1))]
        fly = [F(moves=flap(a), dy=d, tilt=5) for a, d in ((0, 0), (30, 0), (50, 1), (30, 1), (0, 0), (-15, -1))]
        tele = [F(moves=flap(30), coeur=1, tilt=-6), F(moves=flap(45), coeur=1, tilt=-10, dx=-1), F(moves=flap(50), coeur=2, tilt=-12, dx=-1),
                F(dx=tremble(3, 4) - 1, moves=flap(50), coeur=2, tilt=-12)]
        attack = [F(dx=2, tilt=8, coeur=2, moves=flap(-10)), F(dx=2, tilt=4, coeur=1, moves=flap(10)), F(moves=flap(20))]
        hurt = [F(dx=-1, coeur="h", moves=flap(40), add=miettes("#bdb6a0", [(8, 8), (38, 30)])), F(moves=flap(10))]
        dull = {"corps": "#6a6456", "plaque": "#958e7a", "cristaux": "#57aeb4", "cristaux : clair": "#86d8d2"}
        split = [Moitie((24, 0), (24, 40), -8, 1, about=(24, 36)), Moitie((24, 0), (24, 40), 8, -1, about=(24, 36))]
        death = [F(dx=-1, coeur="h", cols=dull, add=[fente([(24, 10), (22, 22), (25, 35)])]),
                 F(coeur=-1, cols=dull, cut=split, hide=("aile",)),
                 F(coeur=-2, cols=dull, hide=("aile",), dy=2, cut=[Moitie((24, 0), (24, 40), -20, 1, about=(24, 36), dy=2),
                                                                  Moitie((24, 0), (24, 40), 20, -1, about=(24, 36), dy=2)], keep={"*": 0.6}),
                 self.vide(poussiere(GREY, [(14, 36), (22, 37), (30, 36)]) + poussiere(OPAL, [(18, 34), (27, 35)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", fly, fps=10),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.18], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.12, 0.14, 0.18, 0.3]),
        ]


emit(Geodelune, __name__)
