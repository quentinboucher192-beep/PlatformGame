"""Outremonde, le Cœur de l'Outremonde: le Ganglion (32x24, box 16x12), a nodule of the stone of flesh on six thin legs, its seams
of flesh swollen, two hooked mandibles in front, the orchid heart on its back and two frayed threads behind. It bites (poison,
« Morsure ») and spits spores. Drawn by the kit om_kit_coeur_petites (the class Petite)."""
from om_kit_coeur_petites import *  # noqa: F401,F403


class Ganglion(Petite):
    ID = "ganglion"
    W, H = 32, 24
    BOX = (8, 11, 24, 23)                   # x 8..24, y 11..23: pivot [16, 23]
    DEUX = "morsure"
    FILS = ("vert", "corail")
    SOMBRE = {("nodule",): STONE[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        t = chaud / 2.0
        out = []
        for i, x in enumerate((10, 14, 18)):            # the far legs, then the near ones
            k = round(math.sin(ph + i * 2.1 + PI) * 1.2)
            out += [Tm(1, STONE[3], [(x + 1, 18), (x - 1 + k, 17), (x - 2 + k, 22)], "patte : loin")]
        for i, x in enumerate((12, 16, 20)):
            k = round(math.sin(ph + i * 2.1) * 1.2)
            out += [Tm(1, FLESH[3], [(x, 18), (x + 2 + k, 17), (x + 3 + k, 22)], "patte : près")]
        out += pierre(8, 11, 24, 20, "nodule")
        out += [Em(FLESH[2], 10, 16, 14, 19, "nodule : boule"), Em(FLESH[2], 17, 16, 21, 19, "nodule : boule"),
                Px(FLESH[1], (11, 17), "nodule : boule"), Px(FLESH[1], (18, 17), "nodule : boule")]
        out += chambre((15, 14), 1, STONE[4])
        o = round(ouvre * 2)
        out += [Tm(1, FLESH[1], [(23, 15), (25, 14 - o), (26, 15 - o)], "mandibule : haut"), Px(FLESH[0], (26, 16 - o), "mandibule : haut"),
                Tm(1, FLESH[1], [(23, 18), (25, 19 + o), (26, 18 + o)], "mandibule : bas"), Px(FLESH[0], (26, 17 + o), "mandibule : bas"),
                Px(HEART[1], (21, 14), "oeil"), Px(HEART[1], (22, 15), "oeil")]
        out += [meche((9, 14), [(7, 13), (5, 13)], [(8, 11), (7, 9)], t, "vert"),
                meche((10, 12), [(8, 11), (6, 10)], [(10, 10), (10, 8)], t, "corail")]
        return out

    def trait(self):  # the spores it spits
        return [Em(FLESH[1], 27, 11, 28, 12, "spore"), Px(HEART[1], (27, 11), "spore"), Em(FLESH[1], 26, 8, 27, 9, "spore")]

    def trait2(self):  # the snap of its mandibles
        return [Tm(1, FLESH[0], [(27, 12), (28, 16), (27, 20)], "trait", bare=True)]


emit(Ganglion, __name__)
