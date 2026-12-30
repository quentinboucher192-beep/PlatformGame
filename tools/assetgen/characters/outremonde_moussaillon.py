"""Outremonde, le Ciel des épaves: Le Moussaillon (30x34, box 12x20), the ghost of a cabin boy who never left his wreck: a sea-green
wisp in a striped shirt, no legs (his body thins into a trail), a knitted cap with a brass bobble, two dark eyes, and his swab, a
long handle with a head of rope, held in his front hand. His heart, a little wisp, glows in his chest. He floats low over the
decks, vanishes and comes back right beside Nova (the engine's teleport: clips teleport_out, teleport_in), then swings his swab.
Drawn by the kit om_kit_ciel."""
from om_kit_ciel import *  # noqa: F401,F403

DESSIN = """
P #2a8a88 11,27 13,31 15,33 16,30 18,27 [traîne]
T1 #9ff2e0 14,28 15,31 [traîne : reflet]
P #9ff2e0 10,27 9,22 10,17 18,17 19,22 18,27 [corps]
P #fbf6ea 10,24 10,17 18,17 19,24 [maillot]
T1 #525a6a 10,19 18,19 [maillot : rayure haute]
T1 #525a6a 10,22 18,22 [maillot : rayure basse]
E #9ff2e0 9,8 18,16 [tête]
T1 #e4fff8 11,10 12,9 [tête : reflet]
E #10141c 14,11 14,12 [oeil : gauche]
E #10141c 16,11 16,12 [oeil : droit]
T1 #2a8a88 14,14 16,14 [bouche]
P #5a4434 8,10 9,6 13,4 17,5 19,9 [bonnet]
T1 #86694c 10,8 17,7 [bonnet : maille]
E #e8c060 6,6 8,8 [bonnet : pompon]
E #174a56 11,19 15,23 [logement du coeur]
E #5ff0d8 12,20 14,22 [coeur]
E #e4fff8 12,20 12,20 [point blanc]
T2 #86694c 22,8 23,30 [faubert : manche]
P #c4b49a 20,29 25,29 27,32 19,32 [faubert : tête]
T1 #94846e 21,30 21,32 [faubert : brin]
T1 #94846e 24,30 25,32 [faubert : brin]
T1 #9ff2e0 18,20 21,21 [bras]
"""

HAND = (22, 21)
SWAB = ("faubert", "bras")
TRAIL = ("traîne",)
BODY = ("corps", "maillot", "tête", "oeil", "bouche", "bonnet", "logement du coeur", "coeur", "point blanc")
PALE, MIST = "#9ff2e0", "#e4fff8"


def splash(k):
    """What the swab throws when it hits the deck: three drops of ghost water, farther each frame."""
    return [Em(MIST, 25 + k, 30 - 2 * k, 26 + k, 30 - 2 * k, "gouttes"), Em(PALE, 27 + k, 31 - k, 28 + k, 31 - k, "gouttes"),
            Em(PALE, 21 - k, 30 - k, 22 - k, 30 - k, "gouttes")]


class Moussaillon(Bete):
    ID = "moussaillon"
    REGION = "ciel"
    W, H = 30, 34
    BOX = (8, 14, 20, 34)                  # x 8..20, y 14..34: pivot [14, 34]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (14, 22)

    def rangees(self):
        F = self.f
        sway = lambda d: [(TRAIL, turn((14, 27), d))]  # noqa: E731
        swab = lambda d: [(SWAB, turn(HAND, d))]  # noqa: E731
        idle = [F(dy=dy, moves=sway(t)) for dy, t in ((0, 0), (-1, 6), (-1, 10), (0, 6), (1, 0), (1, -6), (0, -10), (0, -6))]
        move = [F(dy=dy, tilt=8, moves=sway(t) + swab(-6)) for dy, t in ((0, -10), (-1, -16), (-1, -20), (0, -14), (1, -10), (0, -6))]
        tele = [F(tilt=-4, moves=swab(-30), coeur=1), F(tilt=-8, moves=swab(-70), coeur=1), F(tilt=-10, moves=swab(-100), coeur=2),
                F(dx=tremble(3, 4), tilt=-10, moves=swab(-105), coeur=2)]
        attack = [F(tilt=6, moves=swab(-20), coeur=2), F(tilt=10, moves=swab(10), coeur=1, add=splash(0)),
                  F(tilt=8, moves=swab(12), coeur=1, add=splash(2))]
        recover = [F(tilt=4, moves=swab(6)), F(moves=swab(0))]
        # Teleport: he thins into his trail and goes out (out), then comes back the other way (in).
        thin = lambda k: [(BODY + SWAB, scale((14, 33), 1.0 - 0.22 * k, 1.0 + 0.08 * k))]  # noqa: E731
        fade = {"*": 1.0}
        out = [F(moves=thin(1), coeur=1), F(moves=thin(2), coeur=1, keep={"*": 0.6}), F(moves=thin(3), keep={"*": 0.3})]
        back = [F(moves=thin(3), keep={"*": 0.3}), F(moves=thin(2), coeur=1, keep={"*": 0.6}), F(moves=thin(1), coeur=1, keep=fade)]
        hurt = [F(dx=-2, coeur="h", moves=swab(20), add=miettes(PALE, [(5, 12), (24, 6)])), F(dx=-1, moves=swab(8))]
        dull = {"corps": "#2a8a88", "tête": "#2a8a88", "traîne": "#174a56", "maillot": "#c4b49a", "bonnet": "#33261e"}
        drop = [(SWAB, turn(HAND, 70))]
        death = [F(dx=-2, coeur="h", cols=dull, moves=drop), F(coeur=-1, cols=dull, tilt=-15, moves=drop + thin(1)),
                 F(coeur=-2, cols=dull, tilt=-25, dy=1, moves=drop + thin(2), keep={"*": 0.7}),
                 F(coeur=-2, cols=dull, tilt=-30, dy=2, moves=drop + thin(3), keep={"*": 0.4}),
                 self.vide(brume(PALE, [(10, 26), (15, 22), (19, 28)]) + brume(MIST, [(13, 18)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", move, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.16]),
            clip("recover", recover, durations=[0.16, 0.2]),
            clip("teleport_out", out, durations=[0.1, 0.1, 0.12], loop=False),
            clip("teleport_in", back, durations=[0.08, 0.1, 0.12], loop=False),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Moussaillon, __name__)
