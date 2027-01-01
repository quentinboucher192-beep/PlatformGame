"""Outremonde, les Conduits (2.249): le Purgeoir (28x28, box 14x22), a purge valve rooted in the floor: it opens its three nozzles
and fans out scalding drops that burn, or lets out a jet straight up. It never moves. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Purgeoir(Petite):
    ID = "purgeoir"
    W, H = 28, 28
    BOX = (7, 6, 21, 28)
    DEUX = "purge"
    CHUTE = 10
    SOMBRE = {("fût : corps", "fût : reflet"): FER[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        out = [Em(FER[3], 6, 25, 22, 28, "socle")]
        out += tuyau([(14, 27), (14, 12)], 8, FER, "fût")
        out += bride((14, 20), 5, LAITON, "bride", boulons=4)
        out += coeur_veilleuse((14, 20), 1)
        o = round(ouvre * 2)
        for s in (-1, 0, 1):
            out += tuyau([(14, 11), (14 + 5 * s, 7 - o + abs(s))], 3, CUIVRE, "buse")
        out += dome(10, 8, 18, 13, LAITON, "chapeau", eclat=False)
        if chaud:
            out += bouffee((14, 4), 1 + chaud)
        return out

    def trait(self):
        return goutte((7, 3), BRAISE) + goutte((14, 2), BRAISE) + goutte((21, 3), BRAISE)

    def trait2(self):
        return jet((14, 7), (14, 1), 2)


emit(Purgeoir, __name__)
