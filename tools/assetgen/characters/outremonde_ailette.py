"""Outremonde, les Conduits (2.249): l'Ailette (32x24, box 14x12), a ventilation fan that learned to fly: its blades blow a gust that
pushes you back and sprays nuts, and it cuts with its blades. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Ailette(Petite):
    ID = "ailette"
    W, H = 38, 24
    SHIFT = (3, 0)
    BOX = (12, 6, 26, 18)
    VOL = True
    DEUX = "coup_de_pale"
    CHUTE = 50
    SOMBRE = {"grille : corps": FER[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        out = [Em(FER[3], 8, 5, 24, 19, "grille : ombre"), Em(FER[2], 9, 5, 23, 18, "grille : corps")]
        a0 = ph * 0.5 + ouvre * 2
        for i in range(4):  # the blades
            a = a0 + math.pi * i / 2
            out += [Tm(3, LAITON[2], [(16, 12), (16 + 6 * math.cos(a), 12 + 6 * math.sin(a))], "pale : corps"),
                    Px(LAITON[0], (round(16 + 5 * math.cos(a)), round(12 + 5 * math.sin(a)) - 1), "pale : reflet")]
        out += [Tm(1, FER[1], [(9, 8), (23, 8)], "grille : barreau"), Tm(1, FER[1], [(9, 15), (23, 15)], "grille : barreau")]
        out += coeur_veilleuse((16, 12), 1)
        for s in (-1, 1):  # two little wings of sheet metal
            out += [Pm(FER[1], [(16 + 7 * s, 9), (16 + 14 * s, 5 + round(math.sin(ph * 2) * 2)), (16 + 12 * s, 11)], "aileron")]
        return out

    def trait(self):
        return [Tm(1, VAPEUR[1], [(25, 8), (31, 6)], "souffle"), Tm(1, VAPEUR[1], [(25, 12), (31, 12)], "souffle"), Tm(1, VAPEUR[1], [(25, 16), (31, 18)], "souffle")]

    def trait2(self):
        return etincelle((27, 12))


emit(Ailette, __name__)
