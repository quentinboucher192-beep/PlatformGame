"""Outremonde, les Conduits (2.249): le Jointier (44x28, box 22x18), a heavy crab whose shell is a rubber gasket clamped between
two flanges: it pinches, and slams its flanges on the floor (the shock stuns). Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Jointier(Petite):
    ID = "jointier"
    W, H = 52, 28
    SHIFT = (4, 0)
    BOX = (15, 10, 37, 28)
    DEUX = "serrage"
    SOMBRE = {("joint : corps", "joint : reflet"): NUIT[1]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        out = []
        for i, x in enumerate((13, 18, 26, 31)):
            k = round(math.sin(ph + i * 1.6) * 1.5)
            out += [Tm(2, FER[3], [(x, 22), (x + (x - 22) // 3 + k, 25), (x + (x - 22) // 3 + k, 28)], "patte")]
        out += dome(12, 12, 32, 25, [FER[2], NUIT[0], NUIT[1], NUIT[2], FER[4]], "joint")
        out += bride((17, 18), 5, FER, "flasque gauche", boulons=5)
        out += bride((27, 18), 5, FER, "flasque droite", boulons=5)
        out += coeur_veilleuse((22, 16), 2)
        o = round(ouvre * 3)
        for s in (-1, 1):  # the claws
            x = 22 + 14 * s
            out += tuyau([(22 + 8 * s, 18), (x, 14)], 3, CUIVRE, "bras")
            out += [Pm(CUIVRE[2], [(x, 14), (x + 5 * s, 10 - o), (x + 3 * s, 14)], "pince haute : corps"),
                    Pm(CUIVRE[3], [(x, 15), (x + 5 * s, 17 + o), (x + 2 * s, 16)], "pince basse : corps")]
        out += [Px(VEILLE[2] if chaud else FER[0], (20, 11), "oeil"), Px(VEILLE[2] if chaud else FER[0], (24, 11), "oeil")]
        return out

    def trait(self):
        return [Tm(1, VAPEUR[1], [(41, 12), (43, 9)], "claque"), Tm(1, VAPEUR[1], [(41, 17), (43, 20)], "claque")]

    def trait2(self):
        return bouffee((6, 26), 3) + bouffee((38, 26), 3)


emit(Jointier, __name__)
