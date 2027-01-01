"""Outremonde, les Conduits (2.249): la Clapette (32x20, box 14x12), a check valve turned frog: a brass dome body, its flap for a
mouth, two bent pipe legs. It hops from flange to flange and slams down (the clap of its flap stuns), or spits a drop of sludge.
Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Clapette(Petite):
    ID = "clapette"
    W, H = 32, 20
    BOX = (9, 8, 23, 20)
    DEUX = "clapet"
    SOMBRE = {("dos : corps", "dos : reflet"): LAITON[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        k = round(math.sin(ph) * 1.5)
        out = []
        for s in (-1, 1):  # the bent legs
            out += tuyau([(16 + 4 * s, 15), (16 + 8 * s, 12 + k * s), (16 + 7 * s, 19)], 2, CUIVRE, "patte")
        out += dome(9, 7, 23, 18, LAITON, "dos")
        out += rivets([(12, 13), (16, 14), (20, 13)], LAITON[4], "dos")
        out += coeur_veilleuse((14, 11), 1)
        o = round(ouvre * 3)
        out += [Pm(ROUILLE[2], [(21, 9 - o), (26, 10 - o), (26, 12 - o), (21, 12)], "clapet : corps"),
                Tm(1, ROUILLE[0], [(21, 9 - o), (26, 10 - o)], "clapet : reflet"),
                Pm(NUIT[2], [(21, 12), (25, 12), (21, 14)], "gueule")]
        if chaud:
            out += [Px(BRAISE[1], (24, 12), "gueule : lueur")]
        return out

    def trait(self):
        return goutte((27, 12)) + goutte((29, 11))

    def trait2(self):
        return bouffee((27, 17), 2) + bouffee((7, 17), 2)


emit(Clapette, __name__)
