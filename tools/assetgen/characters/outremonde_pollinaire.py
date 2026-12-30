"""Outremonde, les Jardins à l'envers: La Pollinaire (40x36, box 20x18), a bee that forages upside down: a round rose-and-soil
striped body, a little stem on its head (it grew from above), two clear wings, legs full of golden pollen held up, an orchid
heart in its side. It flies; it lays circles of pollen on Nova that follow her, then lock, and a seed falls on each (the engine's
« missile »). Drawn by the kit om_kit_jardins."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
P #e8fdff 17,13 12,5 7,4 9,10 [aile : arrière]
E #44302c 8,12 26,26 [corps]
T2 #ff9cc4 13,13 12,25 [rayure]
T2 #ff9cc4 19,12 19,26 [rayure]
P #44302c 7,18 4,19 7,21 [dard]
E #6c4c3c 22,10 31,19 [tête]
T1 #357060 26,10 25,6 27,4 [tige]
E #140e1c 27,13 29,15 [oeil]
T1 #6c4c3c 14,26 13,30 [patte]
T1 #6c4c3c 20,26 21,30 [patte]
E #d8fbe6 12,29 15,31 [pollen]
E #d8fbe6 20,29 23,31 [pollen]
E #5e2678 14,16 19,21 [logement du coeur]
E #e07cff 15,17 18,20 [coeur]
E #fbe4ff 15,17 15,17 [point blanc]
P #d8fbe6 18,13 16,3 22,1 23,9 [aile : avant]
T1 #9ff0ff 18,10 20,3 [aile : reflet]
"""

SHOULDER = (18, 13)
NEAR = ("aile : avant", "aile : reflet")
FAR = ("aile : arrière",)


class Pollinaire(Bete):
    ID = "pollinaire"
    REGION = "jardins"
    W, H = 40, 36
    SHIFT = (1, 4)                         # room for its wings and its stem
    BOX = (9, 14, 29, 32)                  # pivot [19, 32]
    MARKS = lis(DESSIN)
    COEUR = COEUR
    CENTER = (18, 19)

    def rangees(self):
        F = self.f
        flap = lambda n, f: [(NEAR, turn(SHOULDER, n)), (FAR, turn(SHOULDER, f))]  # noqa: E731
        beats = ((0, 0, 0), (-30, 25, -1), (-55, 45, -1), (-30, 25, 0))
        fly = [F(dy=dy, moves=flap(n, f)) for n, f, dy in beats]
        idle = [F(dy=dy, moves=flap(n, f), add=goutte(31, 8 - 2 * i)) for i, (n, f, dy) in enumerate(beats)]
        lift = [(("patte", "pollen"), move(0, -2))]
        ring = lambda r: etincelles("#d8fbe6", (18, 30), r, n=6)  # noqa: E731
        tele = [F(moves=flap(-40, 35) + lift, coeur=1), F(moves=flap(-55, 45) + lift, coeur=1),
                F(moves=flap(-30, 25) + lift, coeur=2), F(dx=tremble(3, 4), moves=flap(-55, 45) + lift, coeur=2)]
        attack = [F(moves=flap(-20, 15), coeur=2, add=ring(3), hide=("pollen",)), F(moves=flap(-50, 40), coeur=1, add=ring(5), hide=("pollen",)),
                  F(moves=flap(0, 0), hide=("pollen",))]
        hurt = [F(dx=-2, coeur="h", moves=flap(-60, 50), add=miettes("#d8fbe6", [(5, 8), (32, 22)])), F(dx=-1)]
        dull = {"corps": "#281c1e", "rayure": "#8e3460", "tête": "#44302c", "aile": "#5cc0e0"}
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, tilt=60, dy=1), F(coeur=-2, cols=dull, tilt=120, dy=2),
                 F(coeur=-2, cols=dull, tilt=160, dy=3, keep={"*": 0.5}),
                 self.vide(poussiere("#ff9cc4", [(14, 30), (22, 30)]) + poussiere("#d8fbe6", [(18, 29)]))]
        return [
            clip("idle", idle, fps=12),
            clip("move", fly, fps=14),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.2]),
            clip("attack", attack, durations=[0.12, 0.14, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Pollinaire, __name__)
