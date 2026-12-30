"""Outremonde, les Jardins à l'envers: La Fauchette (40x40, box 20x30), a bindweed hanging from the ceiling by its stem: a twisted
green stem from the top of the frame, two leaves, a white-rose trumpet flower hanging mouth down, its petals sharp as blades, one
eye in the throat, an orchid heart in the calyx. It hangs still (a flying, stationary creature); it swings and throws a blade of
petals across the room (the engine's « sweep »). Drawn by the kit om_kit_jardins."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #357060 16,0 15,4 17,8 15,12 16,16 [tige]
P #5aa886 15,6 9,4 6,7 11,9 [feuille : gauche]
P #5aa886 17,11 23,9 26,12 21,14 [feuille : droite]
T1 #9fe0b8 9,5 12,7 [feuille : reflet]
E #357060 12,15 20,21 [calice]
P #ff9cc4 11,19 21,19 25,32 20,29 16,34 12,29 7,32 [corolle]
P #ffe4ee 13,21 19,21 21,29 16,31 11,29 [corolle : clair]
T1 #d8608e 16,21 16,31 [corolle : nervure]
E #8e3460 13,27 19,31 [gorge]
E #140e1c 15,28 17,30 [oeil]
E #5e2678 13,15 18,20 [logement du coeur]
E #e07cff 14,16 17,19 [coeur]
E #fbe4ff 14,16 14,16 [point blanc]
"""

TOP = (16, 0)
SWING = ("feuille", "calice", "corolle", "gorge", "oeil", "logement du coeur", "coeur", "point blanc")


class Fauchette(Bete):
    ID = "fauchette"
    REGION = "jardins"
    W, H = 40, 40
    SHIFT = (4, 0)                         # room for its swing
    BOX = (10, 4, 30, 34)                  # pivot [20, 34]: the flower's lip; the stem runs above, to the ceiling
    MARKS = lis(DESSIN)
    COEUR = COEUR

    def rangees(self):
        F = self.f
        sway = lambda d: [(SWING + ("tige",), turn(TOP, d))]  # noqa: E731
        flare = lambda k: [(("corolle",), scale((16, 19), 1.0 + 0.07 * k, 1.0 + 0.04 * k))]  # noqa: E731
        idle = [F(moves=sway(d), add=goutte(24, 30 - 2 * i)) if i < 4 else F(moves=sway(d)) for i, d in enumerate((0, 2, 3, 2, 0, -2, -3, -2))]
        tele = [F(moves=sway(-6) + flare(1), coeur=1), F(moves=sway(-10) + flare(2), coeur=1), F(moves=sway(-9) + flare(3), coeur=2),
                F(dx=-1, moves=sway(-9) + flare(3), coeur=2)]
        blade = lambda x: [Tm(1, "#ffe4ee", [(x, 33), (x + 3, 35)], "lame", bare=True), Tm(1, "#ff9cc4", [(x + 2, 32), (x + 5, 34)], "lame", bare=True)]  # noqa: E731
        attack = [F(moves=sway(9) + flare(2), coeur=2, add=blade(22)), F(moves=sway(8) + flare(1), coeur=1, add=blade(25)), F(moves=sway(2))]
        hurt = [F(coeur="h", moves=sway(8), add=miettes("#ffe4ee", [(6, 26), (26, 24)])), F(moves=sway(3))]
        dull = {"corolle": "#8e3460", "corolle : clair": "#d8608e", "feuille": "#357060", "calice": "#1e3f3c"}
        droop = lambda k: sway(4 * k) + [(("corolle", "gorge", "oeil"), scale((16, 19), 1.0 - 0.15 * k, 1.0 + 0.1 * k))]  # noqa: E731
        death = [F(coeur="h", cols=dull, moves=sway(6)), F(coeur=-1, cols=dull, moves=droop(1)), F(coeur=-2, cols=dull, moves=droop(2)),
                 F(coeur=-2, cols=dull, moves=droop(3), keep={"*": 0.5}, hide=("corolle : nervure",)),
                 self.vide([Tm(2, "#357060", [(16, 0), (15, 4), (17, 8)], "tige")] + poussiere("#ff9cc4", [(14, 33), (19, 35)]))]
        return [
            clip("idle", idle, fps=6),
            clip("telegraph", tele, durations=[0.2, 0.22, 0.24, 0.24]),
            clip("attack", attack, durations=[0.12, 0.14, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Fauchette, __name__)
