"""Outremonde, les Jardins à l'envers: La Limaçonne (44x32, box 26x20), a garden snail of the upside-down beds: a pale sea-green
foot, a spiral shell of violet soil with a rose whorl, two eye stalks, a sprig growing from the top of its shell (it grew from
above), an orchid heart at the centre of the whorl. It curls into its shell and rolls, bouncing off the walls (the engine's
« shell »), then sits stunned. Drawn by the kit om_kit_jardins."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
P #9fe0b8 4,25 10,22 30,22 36,25 34,27 6,27 [pied]
T1 #d8fbe6 8,24 30,24 [pied : reflet]
T1 #9fe0b8 30,22 32,14 [antenne : arrière]
T1 #9fe0b8 33,22 36,13 [antenne : avant]
E #140e1c 31,12 33,14 [oeil : arrière]
E #140e1c 35,11 37,13 [oeil : avant]
E #6c4c3c 8,6 30,25 [coquille]
E #9a7458 11,8 27,22 [coquille : clair]
T2 #d8608e 19,9 25,13 23,20 15,20 13,14 18,12 21,15 [volute]
T1 #357060 19,6 19,2 [brin]
P #5aa886 19,3 23,1 25,3 21,4 [brin : feuille]
E #5e2678 16,13 21,18 [logement du coeur]
E #e07cff 17,14 20,17 [coeur]
E #fbe4ff 17,14 17,14 [point blanc]
"""

SHELL = ("coquille", "volute", "brin", "logement du coeur", "coeur", "point blanc")
BODY = ("pied", "antenne", "oeil")
MID = (19, 16)


class Limaconne(Bete):
    ID = "limaconne"
    REGION = "jardins"
    W, H = 44, 32
    SHIFT = (1, 4)                         # room for its sprig and its stalks
    BOX = (8, 11, 34, 31)                  # pivot [21, 31]
    MARKS = lis(DESSIN)
    COEUR = COEUR
    CENTER = MID

    def rangees(self):
        F = self.f
        stretch = lambda k: [(("pied", "antenne", "oeil"), where(lambda x, y: x > 20, move(k, 0)))]  # noqa: E731
        idle = [F(add=goutte(30, 6)), F(moves=stretch(1), add=goutte(30, 4)), F(moves=stretch(1), coeur=1, add=goutte(30, 2)), F()]
        crawl = [F(moves=stretch(0)), F(moves=stretch(1)), F(moves=stretch(2)), F(moves=stretch(1))]
        tuck = lambda k: [(BODY, toward(MID, 0.3 * k))]  # noqa: E731
        tele = [F(moves=tuck(1), coeur=1), F(moves=tuck(2), coeur=1), F(moves=tuck(3), coeur=2, hide=("antenne", "oeil")),
                F(dx=tremble(3, 4), moves=tuck(3), coeur=2, hide=("antenne", "oeil"))]
        roll = [F(tilt=a, hide=BODY, coeur=2) for a in (0, 90, 180, 270)]
        hurt = [F(dx=-2, coeur="h", moves=tuck(1), add=miettes("#9a7458", [(4, 10), (36, 8)])), F(dx=-1)]
        dull = {"coquille": "#44302c", "coquille : clair": "#6c4c3c", "volute": "#8e3460", "pied": "#5aa886"}
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=tuck(2), hide=("antenne", "oeil")),
                 F(coeur=-2, cols=dull, moves=tuck(3), hide=("antenne", "oeil"), add=[fente([(14, 9), (20, 16), (26, 12)])]),
                 F(coeur=-2, cols=dull, moves=tuck(3), hide=("antenne", "oeil"), keep={"*": 0.5}),
                 self.vide([eclat("#6c4c3c", (14, 26)), eclat("#9a7458", (24, 26), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("move", crawl, fps=6),
            clip("telegraph", tele, durations=[0.18, 0.2, 0.2, 0.22]),
            clip("attack", roll, fps=16, loop=True),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Limaconne, __name__)
