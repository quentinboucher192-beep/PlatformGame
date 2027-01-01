"""Outremonde, La Forge noyée (champion 3) : Le Laminoir (124x80, box 56x36), deux cylindres rougis qui roulent encore
l'un contre l'autre dans leur bâti de fonte, sur quatre pieds trapus ; la roue dentée de l'entraînement à l'arrière, la
cheminée d'échappement sur le dos, une langue de tôle rouge qui sort entre les cylindres à l'avant ; le cœur de braise luit
dans la fente entre eux. Il écrase, fonce, se roule en boule brûlante, et fait défiler le sol. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
P #23282e 40,70 46,70 46,80 39,80 [pied : arrière gauche]
P #23282e 53,70 59,70 59,80 52,80 [pied : arrière droit]
P #23282e 67,70 73,70 73,80 66,80 [pied : avant gauche]
P #23282e 80,70 86,70 87,80 80,80 [pied : avant droit]
P #23282e 57,36 62,36 62,46 57,46 [cheminée]
T1 #3b4249 58,37 58,45 [cheminée : reflet]
E #3b4249 28,50 42,64 [roue]
E #5b656e 32,54 38,60 [roue : moyeu]
E #121417 29,57 29,57 [roue : dent]
E #121417 35,51 35,51 [roue : dent]
E #121417 41,57 41,57 [roue : dent]
E #121417 35,63 35,63 [roue : dent]
T3 #23282e 43,44 43,72 [bâti : arrière]
T3 #23282e 84,44 84,72 [bâti : avant]
T2 #3b4249 42,71 86,71 [bâti : semelle]
P #3b4249 44,46 82,46 82,56 44,56 [rouleau : haut]
E #3b4249 39,46 49,56 [rouleau : haut, bout]
E #5b656e 77,46 87,56 [rouleau : haut, face]
E #23282e 81,50 83,52 [rouleau : haut, axe]
T1 #87939d 46,48 78,48 [reflet : haut]
T1 #c2481c 46,55 80,55 [rouleau : haut, braise]
P #3b4249 44,59 82,59 82,69 44,69 [rouleau : bas]
E #3b4249 39,59 49,69 [rouleau : bas, bout]
E #5b656e 77,59 87,69 [rouleau : bas, face]
E #23282e 81,63 83,65 [rouleau : bas, axe]
T1 #87939d 46,61 78,61 [reflet : bas]
T1 #c2481c 46,60 80,60 [rouleau : bas, braise]
E #5a1a0c 58,53 68,62 [logement du coeur]
E #ff9a3a 59,54 67,61 [coeur]
E #fff2d0 61,55 62,56 [point blanc]
P #c2481c 86,56 100,57 106,61 101,61 86,59 [tôle]
T1 #ff7a3a 88,57 100,58 [tôle : reflet]
"""

MID = (63, 58)
GROUND = 80


def roule(k):
    """Les reflets des cylindres glissent (ils tournent) : k de 0 à 5."""
    d = (0, 3, 6, 9, 6, 3)[k % 6]
    return [("reflet : haut", move(d - 4, 0)), ("reflet : bas", move(4 - d, 0))]


class Laminoir(Forgee):
    ID = "laminoir"
    W, H = 124, 80
    BOX = (35, 44, 91, 80)          # x 35..91, y 44..80 : pivot [63, 80]
    MARKS = lis(DESSIN)
    CORPS = ("cheminée", "roue", "bâti", "rouleau", "reflet", "logement du coeur", "coeur", "point blanc", "tôle")

    def rangees(self):
        def marche(k):
            a = ("pied : arrière gauche", "pied : avant droit") if k < 3 else ("pied : arrière droit", "pied : avant gauche")
            return dict(moves=[(a, move(0, -2 if k % 3 == 1 else -1))] + roule(k) + [("roue", turn((35, 57), 30 * k))],
                        dy=-1 if k % 3 == 1 else 0)

        def armer(t):
            return dict(tilt=-8 * t, center=(40, GROUND), moves=roule(int(4 * t)))

        def frapper(t):
            tl = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 1, 1.0: 0}[t]
            return dict(tilt=tl, center=(86, GROUND), add=[poussiere(92, GROUND - 1, 5), poussiere(104, GROUND - 1, 3)] if t <= 0.5 else [])

        def armer_ruee(t):
            return dict(dx=-2 * t, moves=roule(int(5 * t)), cols={"rouleau : haut, braise": LUEUR[0], "rouleau : bas, braise": LUEUR[0]} if t >= 0.5 else {})

        def ruee(t):
            lines = [Tm(1, CENDRE[1], [(26, 50 + 6 * i), (16 + 2 * i, 50 + 6 * i)], "vitesse") for i in range(4)] if t < 0.75 else []
            return dict(dx=3 if t < 0.75 else 1, tilt=2 if t < 0.5 else 0, moves=roule(int(5 * t) + 1), add=lines + [poussiere(36, GROUND - 1, 4)])

        def armer_roulade(t):
            return dict(moves=[("*", scale(MID, 1 - 0.08 * t, 1 - 0.08 * t))] + roule(int(5 * t)),
                        cols={"tôle": BRAISE[2]} if t > 0.5 else {})

        def roulade(t):
            return dict(tilt=360 * t, center=MID, moves=[("*", scale(MID, 0.92, 0.92))],
                        add=[Tm(1, LUEUR[0], [(40, 76), (30, 74)], "traînée"), poussiere(44, GROUND - 1, 4)] if t < 1 else [])

        def armer_tapis(t):
            return dict(moves=roule(int(5 * t)) + [("roue", turn((35, 57), 120 * t))], dy=-1 if t >= 0.75 else 0)

        def tapis(t):
            arrows = [Pm(LUEUR[0], [(x + 8 * t, GROUND - 2), (x + 4 + 8 * t, GROUND - 4), (x + 4 + 8 * t, GROUND - 1)], "défilement") for x in (8, 100, 112)] if t < 1 else []
            return dict(moves=roule(int(5 * t) + 2) + [("roue", turn((35, 57), 180 + 90 * t))], add=arrows, dy=1 if t == 0 else 0)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("ruee", armer_ruee, ruee, "fire"),
                                   ("roulade", armer_roulade, roulade, "fire"), ("tapis", armer_tapis, tapis, "fire")],
                          repos=lambda k: dict(moves=roule(k)),
                          cri=lambda k: dict(moves=roule(k) + [("tôle", turn((86, 58), -20 if 1 <= k <= 4 else 0))]))


emit(Laminoir, __name__)
