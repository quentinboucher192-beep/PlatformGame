"""Outremonde, le Cœur de l'Outremonde: la Plaquette (32x22, box 16x10), a disc of blood, flat, domed on top and hollowed in its
middle where the orchid heart sits, a rim of lighter blood, frayed threads trailing behind it. It glides, dives straight at Nova (the
shock stuns, « Pique ») and throws its splinters in a fan. Drawn by the kit om_kit_coeur_petites (the class Petite, VOL)."""
from om_kit_coeur_petites import *  # noqa: F401,F403


class Plaquette(Petite):
    ID = "plaquette"
    W, H = 32, 22
    BOX = (8, 6, 24, 16)                    # x 8..24, y 6..16: pivot [16, 16]
    VOL = True
    DEUX = "pique"
    FILS = ("corail", "blanc")
    SOMBRE = {("disque",): BLOOD[3]}
    ANG = -3

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        t = chaud / 2.0
        k = round(math.sin(ph) * 1.2)              # the trailing threads wave
        out = [meche((9, 12), [(6, 12 + k), (4, 13 - k)], [(8, 9), (7, 6)], t, "corail"),
               meche((9, 13), [(6, 14 - k), (5, 15 + k)], [(7, 12), (5, 9)], t, "blanc")]
        out += [Em(BLOOD[4], 8, 8, 24, 16, "disque : ombre"), Em(BLOOD[2], 8, 7, 24, 15, "disque"),
                Em(BLOOD[1], 9, 7, 23, 12, "disque : dôme"), Em(BLOOD[2], 12, 9, 20, 13, "disque : creux"),
                Tm(1, BLOOD[0], [(11, 8), (17, 7)], "disque : reflet"), Px("#ffe6df", (12, 8), "disque : éclat")]
        out += chambre((16, 11), 1, BLOOD[4])
        return out

    def bouge(self, ph=0.0, ouvre=0.0, chaud=0):
        return [("*", turn((16, 11), math.sin(ph) * 4 + ouvre * 12))]

    def trait(self):  # its splinters, in a fan
        return [Pm(BLOOD[1], [(25, 7), (28, 5), (26, 8)], "éclat"), Pm(BLOOD[1], [(26, 10), (28, 10), (26, 11)], "éclat"),
                Pm(BLOOD[1], [(25, 14), (28, 16), (26, 14)], "éclat")]

    def trait2(self):  # diving: the streaks behind
        return [Tm(1, FLESH[1], [(6, 3), (9, 6)], "trait", bare=True), Tm(1, FLESH[1], [(4, 7), (7, 10)], "trait", bare=True)]


emit(Plaquette, __name__)
