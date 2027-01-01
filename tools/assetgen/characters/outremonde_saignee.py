"""Outremonde, le Cœur de l'Outremonde: la Saignée (40x32, box 20x16), a wound of the stone of flesh open in the floor: a low mound,
two swollen lips of flesh round a dark slit where blood beads, the orchid heart deep in it, frayed threads like stitches torn at its
ends. It does not move: it makes the blood spurt (it burns, « Sang jailli ») and snaps its lips on whoever comes close, thorns of
stone out of them (« Lèvres de la plaie »). Drawn by the kit om_kit_coeur_petites (the class Petite, FIXE)."""
from om_kit_coeur_petites import *  # noqa: F401,F403


class Saignee(Petite):
    ID = "saignee"
    W, H = 40, 32
    BOX = (10, 15, 30, 31)                  # x 10..30, y 15..31: pivot [20, 31]
    FIXE = True
    DEUX = "pique"
    FILS = ("blanc", "corail")
    SOMBRE = {("lèvre",): FLESH[3], ("butte",): STONE[3]}
    FENTE = ((20, 17), (20, 29))
    ANG = -3

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        t = chaud / 2.0
        o = round(ouvre * 2 + (chaud > 0))          # how far the lips part
        drip = round((math.sin(ph) + 1) * 0.8)
        out = [Em(STONE[3], 8, 18, 32, 30, "butte : ombre"), Em(STONE[2], 8, 17, 32, 29, "butte"),
               Em(STONE[1], 11, 18, 18, 21, "butte : reflet"), Px(STONE[0], (12, 19), "butte : éclat"),
               Tm(1, FLESH[2], [(10, 27), (20, 29), (30, 27)], "butte : couture")]
        out += [Pm(FLESH[3], [(11, 23), (15, 19 - o), (20, 18 - o), (25, 19 - o), (29, 23), (25, 28 + o // 2), (20, 29 + o // 2), (15, 28 + o // 2)], "lèvre : ombre"),
                Pm(FLESH[2], [(11, 23), (15, 19 - o), (20, 18 - o), (25, 19 - o), (29, 23), (25, 27 + o // 2), (20, 28 + o // 2), (15, 27 + o // 2)], "lèvre"),
                Tm(1, FLESH[1], [(13, 21 - o), (16, 19 - o), (20, 19 - o), (24, 20 - o)], "lèvre : reflet"), Px(FLESH[0], (16, 20 - o), "lèvre : éclat")]
        out += [Pm(BLOOD[4], [(13, 23), (15, 22 - o), (17, 23 - o), (19, 21 - o), (22, 22 - o), (24, 21 - o), (27, 23), (24, 25 + o), (21, 24 + o),
                              (18, 26 + o), (15, 24 + o)], "plaie"),
                Pm(BLOOD[2], [(14, 24), (18, 25 + o), (21, 24 + o), (26, 24), (24, 25 + o), (18, 26 + o)], "plaie : sang")]
        out += chambre((20, 23), 1, BLOOD[4])
        out += [Tm(1, BLOOD[2], [(17, 26 + o), (17, 27 + o + drip)], "goutte"), Px(BLOOD[1], (17, 28 + o + drip), "goutte"),
                Tm(1, BLOOD[2], [(23, 25 + o), (23, 26 + o)], "goutte"), Px(BLOOD[1], (23, 27 + o), "goutte"),
                Px(BLOOD[0], (18, 25 + o), "goutte")]
        out += [meche((11, 22), [(9, 20), (7, 20)], [(10, 18), (9, 15)], t, "blanc"),
                meche((29, 22), [(31, 20), (33, 20)], [(30, 18), (31, 15)], t, "corail"),
                meche((15, 19), [(13, 17), (12, 16)], [(14, 16), (14, 13)], t, "violet")]
        return out

    def trait(self):  # the blood spurts up out of it
        return goutte((20, 8)) + goutte((16, 12)) + goutte((24, 11)) + [Tm(2, BLOOD[1], [(20, 20), (20, 12)], "jet"), Px(BLOOD[0], (20, 13), "jet")]

    def trait2(self):  # thorns of stone out of its lips
        return [Pm(STONE[1], [(11, 22), (5, 21), (11, 24)], "épine"), Pm(STONE[1], [(29, 22), (35, 21), (29, 24)], "épine"),
                Pm(STONE[1], [(18, 19), (20, 12), (22, 19)], "épine")]


emit(Saignee, __name__)
