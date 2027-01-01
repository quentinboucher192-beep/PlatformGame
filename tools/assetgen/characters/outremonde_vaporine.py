"""Outremonde, les Conduits (2.249): la Vaporine (32x32, box 16x16), a jellyfish of steam in a copper bell: it floats, drops on you
(its touch slows) and lets out a cloud of scalding vapour. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Vaporine(Petite):
    ID = "vaporine"
    W, H = 32, 32
    BOX = (8, 6, 24, 22)
    VOL = True
    DEUX = "plongeon"
    CHUTE = 30
    SOMBRE = {("cloche : corps", "cloche : reflet"): CUIVRE[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        out = []
        for i, x in enumerate((11, 14, 18, 21)):  # the tentacles of steam
            k = round(math.sin(ph + i) * 2)
            out += [Tm(2, VAPEUR[2], [(x, 17), (x + k, 23), (x - k, 29 - round(ouvre * 3))], "filament"), Px(VAPEUR[0], (x - k, 29 - round(ouvre * 3)), "filament")]
        out += bouffee((16, 17), 7)
        out += dome(8, 6, 24, 18, CUIVRE, "cloche")
        out += rivets([(10, 15), (13, 16), (16, 16), (19, 16), (22, 15)], CUIVRE[4], "cloche")
        out += coeur_veilleuse((16, 11), 2 if chaud else 1)
        return out

    def trait(self):
        return bouffee((7, 24), 3) + bouffee((25, 24), 3) + bouffee((16, 28), 3)

    def trait2(self):
        return [Tm(1, VAPEUR[1], [(10, 0), (10, 5)], "traînée"), Tm(1, VAPEUR[1], [(22, 0), (22, 5)], "traînée")]


emit(Vaporine, __name__)
