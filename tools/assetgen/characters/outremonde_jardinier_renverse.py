"""Outremonde, les Jardins à l'envers: Le Jardinier renversé (108x100, box 48x72), the guardian of the region. An old gardener who
has walked on the ceiling for so long that he hangs from it by roots grown out of his boots: upside down, boots up, a green coat
and an apron of sacking, a white beard that rises over his chin, a straw hat whose brim hangs at the bottom. In one hand a watering
can whose spout points up (it pours upward: the rain that rises), in the other a pair of shears. An orchid heart on his chest. He
flies (he glides along his roots); his arena turns over at his second phase. Drawn by the kit om_kit_jardins (no hit parts)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #6c4c3c 40,0 41,10 43,22 [racine]
T2 #6c4c3c 56,0 54,12 53,22 [racine]
T1 #9a7458 30,0 36,8 42,20 [racine : fine]
T1 #9a7458 66,0 60,10 55,20 [racine : fine]
P #44302c 37,20 47,20 47,36 37,36 [botte : gauche]
P #44302c 49,20 59,20 59,36 49,36 [botte : droite]
T1 #6c4c3c 38,22 46,22 [botte : revers]
T1 #6c4c3c 50,22 58,22 [botte : revers]
P #357060 33,34 63,34 66,64 30,64 [manteau]
T1 #5aa886 36,36 34,62 [manteau : reflet]
P #c8a888 39,38 57,38 58,62 38,62 [tablier]
T1 #9a7458 42,44 54,44 [tablier : poche]
P #357060 33,38 24,50 22,62 28,62 33,50 [bras : gauche]
P #357060 63,38 72,50 74,62 68,62 63,50 [bras : droit]
E #c8a888 22,60 29,66 [main : gauche]
E #c8a888 67,60 74,66 [main : droite]
P #2e7898 10,58 26,58 28,74 12,74 [arrosoir]
T1 #5cc0e0 13,60 13,72 [arrosoir : reflet]
T2 #2e7898 12,60 4,46 [arrosoir : bec]
E #5cc0e0 1,42 6,47 [arrosoir : pomme]
T1 #2e7898 26,60 30,54 [arrosoir : anse]
T2 #9fe0b8 70,64 82,80 [cisaille]
T2 #9fe0b8 76,64 74,82 [cisaille]
E #44302c 71,61 76,67 [cisaille : pivot]
P #e8fdff 34,62 62,62 58,74 38,74 [barbe]
T1 #d8fbe6 40,64 56,64 [barbe : mèche]
E #c8a888 38,70 58,84 [visage]
T1 #8e3460 44,74 52,74 [bouche]
E #d8608e 46,76 50,80 [nez]
E #140e1c 41,79 43,81 [oeil : gauche]
E #140e1c 53,79 55,81 [oeil : droit]
T1 #e8fdff 39,77 44,78 [sourcil]
T1 #e8fdff 52,78 57,77 [sourcil]
P #c8a888 36,84 60,84 62,90 34,90 [chapeau]
P #9a7458 26,90 70,90 66,94 30,94 [chapeau : bord]
T1 #d8608e 37,86 59,86 [chapeau : ruban]
E #5e2678 44,48 52,56 [logement du coeur]
E #e07cff 45,49 51,55 [coeur]
E #fbe4ff 45,49 46,50 [point blanc]
"""

HANG = (48, 0)
CAN = ("arrosoir", "bras : gauche", "main : gauche")
SHEARS = ("cisaille", "bras : droit", "main : droite")
SHOULDER_L, SHOULDER_R = (33, 40), (63, 40)
ALL = "*"


def pluie(k):
    """The drops he pours, rising from the spout of his watering can."""
    out = []
    for i in range(3):
        y = 38 - 6 * k - 5 * i
        if y > 2:
            out += goutte(3 + 3 * i, y, "pluie")
    return out


class JardinierRenverse(Bete):
    ID = "jardinier_renverse"
    REGION = "jardins"
    W, H = 108, 100
    SHIFT = (8, 0)                         # room for the watering can and its rising drops
    BOX = (32, 22, 80, 94)                 # pivot [56, 94]: the brim of his hat; his roots run above, to the ceiling
    MARKS = lis(DESSIN)
    COEUR = COEUR
    CENTER = (48, 50)

    def rangees(self):
        F = self.f
        sway = lambda d: [(ALL, turn(HANG, d))]  # noqa: E731
        can = lambda d: [(CAN, turn(SHOULDER_L, d))]  # noqa: E731
        snip = lambda d: [(("cisaille",), turn((73, 64), d))]  # noqa: E731
        idle = [F(moves=sway(d) + snip(s), add=goutte(84, 40 - 3 * i) if i < 4 else []) for i, (d, s) in
                enumerate(((0, 0), (1, 4), (2, 8), (1, 4), (0, 0), (-1, 0), (-2, 0), (-1, 0)))]
        move_ = [F(moves=sway(d) + can(c)) for d, c in ((-3, 0), (-2, -4), (0, -6), (2, -4), (3, 0), (2, 4), (0, 6), (-2, 4))]
        tele = [F(moves=can(10) + snip(10), coeur=1), F(moves=can(20) + snip(20), coeur=1), F(moves=can(28) + snip(25), coeur=2),
                F(dx=tremble(3, 4), moves=can(28) + snip(25), coeur=2)]
        attack = [F(moves=can(-20) + snip(-15), coeur=2, add=pluie(0)), F(moves=can(-30) + snip(5), coeur=1, add=pluie(1)),
                  F(moves=can(-15) + snip(0), add=pluie(2)), F(moves=can(0))]
        roar = [F(moves=sway(-4) + can(25) + snip(25), coeur=2), F(dx=1, moves=sway(4) + can(30) + snip(30), coeur=2),
                F(dx=-1, moves=sway(-4) + can(25) + snip(25), coeur=2), F(moves=sway(0), coeur=1)]
        hurt = [F(dx=-3, coeur="h", moves=sway(5), add=miettes("#e8fdff", [(20, 40), (80, 50)])), F(dx=-1, moves=sway(2))]
        dull = {"manteau": "#1e3f3c", "tablier": "#9a7458", "barbe": "#9fe0b8", "chapeau": "#9a7458", "arrosoir": "#183c58", "bras": "#1e3f3c"}
        death = [F(dx=-3, coeur="h", cols=dull, moves=sway(6)), F(coeur=-1, cols=dull, moves=sway(10) + can(-40)),
                 F(coeur=-2, cols=dull, moves=sway(14) + can(-60) + snip(40), add=[fente([(40, 36), (48, 52), (56, 64)])]),
                 F(coeur=-2, cols=dull, moves=sway(16) + can(-70), keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, moves=sway(18) + can(-70), keep={"*": 0.3}),
                 self.vide([Tm(2, "#6c4c3c", [(40, 0), (41, 10)], "racine"), Tm(2, "#6c4c3c", [(56, 0), (54, 12)], "racine")]
                           + poussiere("#c8a888", [(38, 94), (56, 94)]) + poussiere("#e8fdff", [(47, 93)]))]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.16, 0.2, 0.22, 0.24]),
            clip("attack", attack, durations=[0.1, 0.12, 0.14, 0.2]),
            clip("roar", roar, durations=[0.2, 0.2, 0.2, 0.3]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.12, 0.14, 0.16, 0.2, 0.24, 0.4]),
        ]


emit(JardinierRenverse, __name__)
