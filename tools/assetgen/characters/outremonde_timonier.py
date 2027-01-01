"""Outremonde, le Ciel des épaves (seigneur 1) : Le Timonier (104x88, box 32x56), le fantôme de l'homme de barre du vaisseau
amiral, qui n'a jamais lâché sa roue. Un grand corps de lueur verte sans jambes (il finit en traîne), une vareuse de toile
usée aux boutons de laiton, un tricorne de bois noirci, deux yeux sombres, et devant lui la roue du gouvernail, ses rayons
et ses poignées de bois. Le cœur, un feu follet, au moyeu de laiton de la roue. Il frappe de la barre, perd le cap et
reparaît plus loin, sa roue tourne en spirale de boulets. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #2a8a88 42,70 46,80 50,86 54,80 56,70 [traîne]
T1 #9ff2e0 48,74 50,82 [traîne : reflet]
P #9ff2e0 40,72 38,52 42,40 56,40 60,52 58,72 [corps]
P #94846e 40,68 39,52 42,42 56,42 59,52 58,68 [vareuse]
P #5e5446 52,42 56,42 59,52 58,68 54,68 [vareuse : ombre]
E #e8c060 46,48 47,49 [bouton]
E #e8c060 46,56 47,57 [bouton : bas]
E #9ff2e0 42,24 56,40 [tête]
T1 #e4fff8 44,28 46,27 [tête : reflet]
E #10141c 50,30 51,32 [oeil]
E #10141c 54,30 55,32 [oeil : second]
T1 #2a8a88 50,36 54,36 [bouche]
P #33261e 36,26 42,18 56,18 62,26 56,24 42,24 [tricorne]
T1 #5a4434 42,20 56,20 [tricorne : bord]
T2 #9ff2e0 54,50 64,54 [bras]
E #5a4434 58,42 82,66 [roue]
EFFACE (transparent) ellipse 62,46 78,62 [roue : vide]
T2 #86694c 70,44 70,64 [rayon : 1]
T2 #86694c 60,54 80,54 [rayon : 2]
T2 #86694c 63,47 77,61 [rayon : 3]
T2 #86694c 77,47 63,61 [rayon : 4]
T2 #5a4434 70,40 70,43 [poignée]
T2 #5a4434 84,54 81,54 [poignée : droite]
T2 #5a4434 70,68 70,65 [poignée : bas]
E #7a5626 66,50 74,58 [logement du coeur]
E #5ff0d8 67,51 73,57 [coeur]
E #e4fff8 69,52 69,52 [point blanc]
"""

ROUE = ("roue", "rayon", "poignée", "logement du coeur", "coeur", "point blanc")
MOYEU = (70, 54)
CORPS_ = ("corps", "vareuse", "bouton", "tête", "oeil", "bouche", "tricorne", "bras")


def tourne(deg):
    return [(("rayon", "poignée"), turn(MOYEU, deg))]


class Timonier(Epave):
    ID = "timonier"
    W, H = 104, 88
    BOX = (32, 30, 64, 86)          # x 32..64, y 30..86 : pivot [48, 86]
    MARKS = lis(DESSIN)
    CORPS = CORPS_ + ROUE
    CENTER = (48, 86)

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], tilt=4, moves=tourne(10 * k) + [("traîne", turn((50, 70), (-6, -10, -6, 0, 6, 0)[k]))])

        def armer(t):
            return dict(tilt=-6 * t, dx=-2 * t, moves=tourne(-30 * t))

        def frapper(t):
            d = {0.0: 6, 0.25: 8, 0.5: 7, 0.75: 4, 1.0: 1}[t]
            return dict(dx=d, tilt=8 if t <= 0.5 else 2, moves=tourne(40 * t), add=vent(20, 52, int(6 * t), SAIL[1]) if t <= 0.5 else [])

        def armer_cap(t):
            return dict(keep={"*": 1.0 - 0.5 * t} if t < 1 else {"*": 0.4}, moves=tourne(60 * t))

        def cap(t):
            return dict(keep={"*": 0.4 + 0.6 * t}, moves=tourne(60 + 30 * t), add=lueurs([(40, 60), (60, 44)], GHOST[1]) if t < 0.5 else [])

        def armer_roue(t):
            return dict(moves=tourne(45 * t * 2), cols={"oeil": GHOST[0], "oeil : second": GHOST[0]} if t >= 0.75 else {})

        def roue(t):
            return dict(moves=tourne(90 + 90 * t), add=[Em(IRON[3], 84 + int(6 * t), 52 - int(8 * t), 87 + int(6 * t), 55 - int(8 * t), "boulet")] if t < 0.75 else [])

        def armer_rayons(t):
            return dict(dy=-2 * t, moves=tourne(-45 * t))

        def rayons(t):
            return dict(moves=tourne(-45 + 180 * t), add=[anneau(MOYEU, 14 + 6 * t, GHOST[1])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("cap", armer_cap, cap, "fire"),
                                   ("roue", armer_roue, roue, "fire"), ("rayons", armer_rayons, rayons, "fire")],
                          repos=lambda k: dict(moves=[("traîne", turn((50, 70), (0, -4, -8, -4, 0, 4)[k]))]),
                          cri=lambda k: dict(moves=tourne(30 * k) if 1 <= k <= 4 else []))


emit(Timonier, __name__)
