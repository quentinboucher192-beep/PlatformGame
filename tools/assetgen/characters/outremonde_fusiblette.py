"""Outremonde, les Conduits (2.249): la Fusiblette (32x24, box 14x12), a moth with a glass fuse for a body: its sparks chase you and
paralyse, and it throws itself at you crackling. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Fusiblette(Petite):
    ID = "fusiblette"
    W, H = 38, 28
    SHIFT = (3, 4)
    BOX = (12, 10, 26, 22)
    VOL = True
    DEUX = "court_circuit"
    CHUTE = 40
    SOMBRE = {("fusible : verre", "fusible : reflet"): VERRE[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        b = round(math.sin(ph * 2) * 4)
        out = []
        for s in (-1, 1):  # the wings of copper mesh
            out += [Pm(CUIVRE[3], [(16, 11), (16 + 11 * s, 3 + b), (16 + 13 * s, 10 + b // 2), (16 + 6 * s, 15)], "aile : corps"),
                    Tm(1, CUIVRE[1], [(16, 11), (16 + 11 * s, 3 + b)], "aile : reflet"),
                    Tm(1, CUIVRE[2], [(16 + 3 * s, 13), (16 + 10 * s, 7 + b // 2)], "aile : nervure")]
        out += [Em(LAITON[2], 13, 6, 19, 9, "culot : haut"), Em(LAITON[2], 13, 15, 19, 18, "culot : bas"),
                Em(VERRE[2], 13, 8, 19, 16, "fusible : verre"), Tm(1, VERRE[0], [(14, 9), (14, 14)], "fusible : reflet")]
        out += coeur_veilleuse((16, 12), 1)
        out += [Tm(1, LAITON[1], [(15, 6), (12, 2)], "antenne"), Tm(1, LAITON[1], [(17, 6), (20, 2)], "antenne")]
        if chaud:
            out += arc_elec([(12, 2), (16, 0), (20, 2)])
        return out

    def trait(self):
        return arc_elec([(22, 12), (26, 9), (28, 13), (31, 11)])

    def trait2(self):
        return arc_elec([(8, 20), (12, 23), (16, 20), (20, 23), (24, 20)])


emit(Fusiblette, __name__)
