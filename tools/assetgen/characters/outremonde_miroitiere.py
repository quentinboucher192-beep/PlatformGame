"""Outremonde, les Cavernes de cristal (champion 2) : La Miroitière (112x88, box 44x40), un grand miroir de quartz poli qui vole
tout seul. Un losange de miroir clair serti de roche sombre, deux ailes de lames de quartz de chaque côté, le cœur de plasma au
milieu du miroir, deux reflets blancs en travers. Elle renvoie son rayon contre les murs, fond sur toi par la tranche et se
dédouble en reflets. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #2a8aa6 38,46 22,36 18,44 30,52 [aile : arrière]
P #4fc8d8 38,52 20,56 24,62 38,58 [aile : arrière basse]
P #45405f 56,26 76,50 56,74 36,50 [cadre]
P #9ef0f6 56,30 72,50 56,70 40,50 [miroir]
P #e6fcff 56,30 64,40 48,40 [miroir : haut]
P #4fc8d8 56,70 64,60 48,60 [miroir : bas]
T1 #e6fcff 46,54 58,36 [reflet]
T1 #e6fcff 52,62 64,44 [reflet second]
E #a8288c 51,45 61,55 [logement du coeur]
E #f24fc8 52,46 60,54 [coeur]
E #fff0fb 54,47 55,48 [point blanc]
P #9ef0f6 74,46 92,34 96,42 82,52 [aile : avant]
P #4fc8d8 74,52 92,56 88,62 74,58 [aile : avant basse]
T1 #e6fcff 76,46 91,36 [aile : arête]
"""

MID = (56, 50)


def ailes(deg):
    return [(("aile : avant", "aile : avant basse", "aile : arête"), turn((74, 50), deg)),
            (("aile : arrière", "aile : arrière basse"), turn((38, 50), -deg))]


class Miroitiere(Cristalline):
    ID = "miroitiere"
    W, H = 112, 88
    BOX = (34, 30, 78, 70)          # x 34..78, y 30..70 : pivot [56, 70]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = "*"

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -2, -1, 0)[k], moves=ailes((-12, -4, 8, 12, 4, -8)[k]))

        def armer(t):
            return dict(dy=-round(4 * t), tilt=-20 * t, moves=ailes(-16 * t))

        def frapper(t):
            return dict(dx=round(4 * (1 - t)), dy=round(4 * (1 - t)), tilt=30 * (1 - t), moves=ailes(14),
                        add=etincelles(QUARTZ_C[0], (76, 50), 6 + 6 * t, 6) if t in (0.25, 0.5) else [])

        def armer_rayon(t):
            return dict(moves=ailes(-10 * t), cols={"miroir": QUARTZ_C[0]} if t >= 0.5 else {})

        def rayon(t):
            add = [jet((72, 50), (106, 50), LUEUR, 2), jet((72, 48), (100, 44), QUARTZ_C[0], 1)] if t < 0.75 else []
            return dict(moves=ailes(6), cols={"miroir": QUARTZ_C[0]}, add=add)

        def armer_traque(t):
            return dict(moves=ailes(8 * t), cols={"coeur": PLASMA_C[1]} if t >= 0.5 else {})

        def traque(t):
            return dict(moves=ailes(-6), add=etincelles(PLASMA_C[1], MID, 6 + 10 * t, 8, t) if t < 1 else [])

        def armer_doubles(t):
            return dict(tilt=40 * t, moves=ailes(-10 * t))

        def doubles(t):
            return dict(tilt=40 * (1 - t), moves=ailes(12), add=[anneau(MID, 10 + 14 * t, QUARTZ_C[1])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("rayon", armer_rayon, rayon, "fire"),
                                   ("traque", armer_traque, traque, "fire"), ("doubles", armer_doubles, doubles, "fire")],
                          cri=lambda k: dict(moves=ailes(-14 if 1 <= k <= 4 else 0)))


emit(Miroitiere, __name__)
