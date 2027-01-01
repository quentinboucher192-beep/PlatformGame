"""Outremonde, le Cœur de l'Outremonde: la Globuline (28x28, box 14x14), a bubble of black blood that trembles as it floats, a
bright crescent of reflection on it, the orchid heart drowned in its middle, two frayed threads caught at its top. Its cloud poisons
(« Nuage ») and it bumps into Nova (« Coup de bulle »). Drawn by the kit om_kit_coeur_petites (the class Petite, VOL)."""
from om_kit_coeur_petites import *  # noqa: F401,F403


class Globuline(Petite):
    ID = "globuline"
    W, H = 28, 28
    BOX = (7, 7, 21, 21)                    # x 7..21, y 7..21: pivot [14, 21]
    VOL = True
    DEUX = "cogne"
    FILS = ("violet", "turquoise")
    SOMBRE = {("bulle : reflet", "bulle : éclat"): BLOOD[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        t = chaud / 2.0
        a = round(math.sin(ph * 2) * 0.8)          # the tremble: wider, then taller
        out = [meche((13, 8 + a), [(11, 6 + a), (10, 4 + a)], [(12, 5), (11, 4)], t, "violet"),
               meche((15, 8 + a), [(17, 6 + a), (18, 5 + a)], [(16, 5), (17, 4)], t, "turquoise")]
        out += [Em(BLOOD[3], 7 - a, 8 + a, 20 + a, 21 - a, "bulle : ombre"), Em(BLOOD[4], 7 - a, 7 + a, 20 + a, 20 - a, "bulle"),
                Em(BLOOD[3], 9 - a, 14, 19 + a, 20 - a, "bulle : fond"),
                Tm(1, BLOOD[0], [(9 - a, 13), (9 - a, 11), (10 - a, 10 + a), (12, 9 + a)], "bulle : reflet"),
                Tm(1, "#ffe6df", [(10 - a, 11), (11 - a, 10 + a)], "bulle : éclat"), Px(BLOOD[0], (18 + a, 17 - a), "bulle : reflet"),
                Px(BLOOD[1], (17 + a, 18 - a), "bulle : reflet")]
        out += chambre((14, 14), 1, BLOOD[4])
        return out

    def trait(self):  # its cloud of black blood
        return [Em(BLOOD[3], 20, 9, 24, 13, "nuage"), Em(BLOOD[3], 2, 14, 6, 18, "nuage"), Em(BLOOD[3], 18, 19, 23, 23, "nuage"),
                Px(BLOOD[1], (21, 10), "nuage"), Px(BLOOD[1], (3, 15), "nuage")]

    def trait2(self):  # the bump: streaks behind it
        return [Tm(1, FLESH[1], [(1, 11), (4, 11)], "trait", bare=True), Tm(1, FLESH[1], [(1, 16), (4, 16)], "trait", bare=True)]


emit(Globuline, __name__)
