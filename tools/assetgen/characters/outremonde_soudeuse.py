"""Outremonde, les Conduits (2.249): la Soudeuse (40x20, box 18x11), an iron beetle whose snout is a welding torch: it crawls along
the pipes and blows a short blue flame that burns, or rams with its torch. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Soudeuse(Petite):
    ID = "soudeuse"
    W, H = 40, 20
    BOX = (11, 9, 29, 20)
    DEUX = "coup_de_chalumeau"
    SOMBRE = {("carapace : corps", "carapace : reflet"): FER[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        out = []
        for i, x in enumerate((13, 18, 23)):  # six legs, three seen
            k = round(math.sin(ph + i * 2.1) * 1.5)
            out += [Tm(1, FER[3], [(x, 16), (x - 2 + k, 18), (x - 2 + k, 20)], "patte")]
        out += dome(10, 8, 28, 18, FER, "carapace")
        out += [Tm(1, FER[4], [(19, 8), (19, 17)], "carapace : fente")]
        out += coeur_veilleuse((16, 12), 1)
        out += tuyau([(26, 13), (31, 12), (33, 12)], 3, LAITON, "chalumeau")
        out += [Em(CUIVRE[2], 24, 10, 29, 16, "tête : corps"), Px(CUIVRE[0], (25, 11), "tête : reflet")]
        if chaud:
            out += [Px(VEILLE[2] if chaud == 1 else VEILLE[0], (34, 12), "flamme")]
        return out

    def trait(self):
        return [Tm(3, VEILLE[3], [(34, 12), (39, 11)], "flamme"), Tm(1, VEILLE[0], [(34, 12), (38, 11)], "flamme")]

    def trait2(self):
        return etincelle((36, 12), VEILLE[1])


emit(Soudeuse, __name__)
