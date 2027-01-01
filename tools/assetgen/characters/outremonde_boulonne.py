"""Outremonde, les Conduits (2.249): la Boulonne (32x22, box 14x14), a hexagon bolt head grown legs: it rolls up into its nut and
charges down the pipe, or bites with its thread. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Boulonne(Petite):
    ID = "boulonne"
    W, H = 32, 22
    BOX = (9, 8, 23, 22)
    DEUX = "morsure_filetee"
    SOMBRE = {("écrou : corps", "écrou : reflet"): FER[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        out = []
        for s in (-1, 1):
            k = round(math.sin(ph) * 1.5) * s
            out += [Tm(2, FER[3], [(16 + 4 * s, 18), (16 + 6 * s + k, 22)], "patte")]
        r = 7 - ouvre
        a0 = ph * 0.3 + ouvre * 1.5
        hexa = [(16 + r * math.cos(a0 + math.pi * i / 3), 14 + r * math.sin(a0 + math.pi * i / 3)) for i in range(6)]
        out += plaque(hexa, FER, "écrou")
        out += [Em(FER[4], 13, 11, 19, 17, "écrou : trou")]
        out += coeur_veilleuse((16, 14), 1)
        out += tuyau([(22, 14), (26, 14)], 3, LAITON, "filetage")
        out += [Px(LAITON[4], (24, 13), "filetage : pas"), Px(LAITON[4], (25, 15), "filetage : pas")]
        return out

    def trait(self):
        return [Tm(1, VAPEUR[2], [(2, 15), (7, 15)], "traînée"), Tm(1, VAPEUR[2], [(3, 19), (8, 19)], "traînée")]

    def trait2(self):
        return etincelle((28, 13))


emit(Boulonne, __name__)
