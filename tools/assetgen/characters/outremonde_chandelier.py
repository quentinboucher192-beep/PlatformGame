"""Outremonde, les Cavernes de cristal (champion 4) : Le Chandelier de quartz (112x96, box 48x44), un lustre de pendeloques
pendu à rien. Une couronne de roche sombre à trois branches, sous elle une grappe de pendeloques de quartz en losanges, la plus
longue au milieu, le cœur de quartz au centre de la couronne, une chaîne brisée au-dessus. Il tourne au-dessus de toi, lâche
ses pendeloques, balaie la caverne d'un faisceau et tombe d'un coup. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
T1 #45405f 56,20 56,32 [chaîne]
T2 #2e2a44 54,22 58,22 [chaîne : maillon]
P #45405f 34,40 44,32 68,32 78,40 72,46 40,46 [couronne]
P #625e84 38,40 44,34 56,34 50,40 [couronne : clair]
T1 #8a86a8 40,39 45,34 [couronne : arête]
T2 #2e2a44 34,40 28,36 [couronne : branche gauche]
T2 #2e2a44 78,40 84,36 [couronne : branche droite]
E #1b4f6e 51,35 61,45 [logement du coeur]
E #7ff8ff 52,36 60,44 [coeur]
E #e6fcff 54,37 55,38 [point blanc]
P #9ef0f6 40,46 44,52 40,60 36,52 [pendeloques : une]
P #4fc8d8 48,46 52,54 48,64 44,54 [pendeloques : deux]
P #e6fcff 56,46 61,56 56,72 51,56 [pendeloques : milieu]
P #4fc8d8 64,46 68,54 64,64 60,54 [pendeloques : quatre]
P #2a8aa6 72,46 76,52 72,60 68,52 [pendeloques : cinq]
P #9ef0f6 28,36 31,41 28,47 25,41 [pendeloques : bout gauche]
P #2a8aa6 84,36 87,41 84,47 81,41 [pendeloques : bout droit]
T1 #2a8aa6 56,48 56,70 [pendeloques : fil]
"""

MID = (56, 46)
PEND = "pendeloques"


class Chandelier(Cristalline):
    ID = "chandelier"
    W, H = 112, 96
    BOX = (32, 32, 80, 76)          # x 32..80, y 32..76 : pivot [56, 76]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = "*"

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -2, -1, 0)[k], tilt=(-3, -1, 1, 3, 1, -1)[k],
                        moves=[(PEND, turn((56, 46), (4, 2, -2, -4, -2, 2)[k]))])

        def armer(t):
            return dict(dy=-round(6 * t), moves=[(PEND, scale(MID, 1, 1 - 0.15 * t))])

        def frapper(t):
            return dict(dy=round(6 * (1 - t)), moves=[(PEND, scale(MID, 1, 1 + 0.1 * (1 - t)))],
                        add=etincelles(QUARTZ_C[0], (56, 74), 6 + 8 * t, 8) if t in (0.25, 0.5) else [])

        def armer_pluie(t):
            return dict(tilt=-8 * t, cols={PEND: QUARTZ_C[0]} if t >= 0.75 else {})

        def pluie(t):
            gouttes = [pointe(40 + 8 * i, 78 + round(14 * t), 6, 1, QUARTZ_C, "chute") for i in range(5)] if t < 1 else []
            return dict(tilt=8 * (1 - t), add=gouttes, hide=(("pendeloques : une", "pendeloques : cinq") if t < 0.75 else ()))

        def armer_faisceau(t):
            return dict(cols={"pendeloques : milieu": LUEUR} if t >= 0.5 else {})

        def faisceau(t):
            a = -40 + 80 * t
            import math
            fin = (56 + 40 * math.sin(math.radians(a)), 72 + 14 * math.cos(math.radians(a)))
            return dict(cols={"pendeloques : milieu": LUEUR}, add=[jet((56, 72), fin, LUEUR, 2)] if t < 1 else [])

        def armer_couronne(t):
            return dict(tilt=-20 * t, center=MID)

        def couronne(t):
            return dict(tilt=360 * t - 20 * (1 - t), center=MID, add=etincelles(QUARTZ_C[1], MID, 24, 6, t * 2) if t < 1 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("pluie", armer_pluie, pluie, "fire"),
                                   ("faisceau", armer_faisceau, faisceau, "fire"), ("couronne", armer_couronne, couronne, "fire")],
                          cri=lambda k: dict(tilt=(0, -4, 4, -4, 4, 0)[k]))


emit(Chandelier, __name__)
