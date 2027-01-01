"""Outremonde, le Cœur de l'Outremonde: la Grumelle (28x24, box 14x12), a clot of dark curdled blood, lumpy, two small pale eyes,
the orchid heart showing through it and two frayed threads caught in its top. It hops from slab to slab and drops with all its
weight (the shock stuns, « Chute de grumeau ») and spits a sticky glue. Drawn by the kit om_kit_coeur_petites (the class Petite)."""
from om_kit_coeur_petites import *  # noqa: F401,F403


class Grumelle(Petite):
    ID = "grumelle"
    W, H = 28, 24
    BOX = (7, 11, 21, 23)                   # x 7..21, y 11..23: pivot [14, 23]
    DEUX = "saut"
    FILS = ("corail", "violet")
    SOMBRE = {("grumeau", "bosse"): BLOOD[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        sq = math.sin(ph)                   # its hop: squashed, then stretched
        w = round(sq * 1)
        h = -round(sq * 1.5)
        t = chaud / 2.0
        y1 = 22
        out = [Em(BLOOD[4], 7 - w, 13 - h + 1, 20 + w, y1, "grumeau : ombre"), Em(BLOOD[3], 7 - w, 13 - h, 20 + w, y1 - 1, "grumeau"),
               Em(BLOOD[2], 8 - w, 13 - h, 19 + w, y1 - 3, "grumeau : chair")]
        for (a, b, c, d) in ((8, 15, 11, 18), (11, 12, 15, 15), (15, 13, 19, 16), (16, 17, 19, 20), (9, 18, 12, 21)):  # the lumps
            out += [Em(BLOOD[4], a - w, b - h + 1, c + w, d - h // 2, "bosse : ombre"), Em(BLOOD[2], a - w, b - h, c + w, d - h // 2 - 1, "bosse"),
                    Px(BLOOD[1], (a + 1 - w, b + 1 - h), "bosse : reflet")]
        out += [Px(BLOOD[0], (12 - w, 13 - h), "bosse : éclat")]
        out += chambre((13, 18 - h // 2), 0.5, BLOOD[4])
        o = round(ouvre * 2)
        out += [Pm(BLOOD[4], [(17 + w, 19), (20 + w, 18 - o), (20 + w, 20)], "bouche")]
        for x in (12, 16):
            out += [Em("#ffe6df", x, 15 - h, x + 1, 16 - h, "oeil"), Px(BLOOD[4], (x + 1, 16 - h), "oeil : pupille")]
        out += [meche((12, 13 - h), [(10, 12 - h), (8, 12 - h)], [(11, 10 - h), (10, 8 - h)], t, "corail"),
                meche((15, 12 - h), [(17, 11 - h), (19, 11 - h)], [(16, 9 - h), (17, 7 - h)], t, "violet")]
        return out

    def bouge(self, ph=0.0, ouvre=0.0, chaud=0):
        return []

    def trait(self):  # the glue it spits
        return [Em(BLOOD[1], 21, 12, 23, 14, "glu"), Px(BLOOD[0], (21, 12), "glu"), Px(BLOOD[1], (24, 11), "glu")]

    def trait2(self):  # its fall: dust thrown on both sides
        return [Tm(1, FLESH[1], [(3, 22), (5, 20)], "choc", bare=True), Tm(1, FLESH[1], [(24, 22), (22, 20)], "choc", bare=True),
                Tm(1, FLESH[1], [(4, 18), (5, 17)], "choc", bare=True), Tm(1, FLESH[1], [(23, 18), (22, 17)], "choc", bare=True)]


emit(Grumelle, __name__)
