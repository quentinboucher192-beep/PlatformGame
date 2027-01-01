"""Outremonde, le Cœur de l'Outremonde: le Battoir (36x32, box 18x18), a small heart of the stone of flesh on two short legs: two
lobes on top (the flesh shows between them), a point below, the orchid heart in a deep chamber in front, a braid of three threads
for a belt, its frayed ends on its back. It strikes the ground at every beat (the shock stuns, « Coup de battoir ») and its pulse goes
out in a ring. Drawn by the kit om_kit_coeur_petites (the class Petite)."""
from om_kit_coeur_petites import *  # noqa: F401,F403


class Battoir(Petite):
    ID = "battoir"
    W, H = 36, 32
    BOX = (9, 13, 27, 31)                   # x 9..27, y 13..31: pivot [18, 31]
    DEUX = "frappe"
    FILS = ("soleil", "bleu")
    SOMBRE = {("lobe", "pointe"): STONE[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        lift = round(ouvre * 2)
        ua, ub = max(0, round(math.sin(ph) * 2)), max(0, round(-math.sin(ph) * 2))   # the feet lifted in turn
        t = chaud / 2.0
        y = -lift
        out = []
        for x, u, lab, col in ((13, ua, "patte : arrière", STONE[3]), (21, ub, "patte : avant", STONE[2])):
            out += [Tm(2, col, [(x + 1, 23 + y), (x + 1, 28 - u)], lab), Pm(col, [(x - 1, 30 - u), (x, 28 - u), (x + 3, 28 - u), (x + 3, 30 - u)], lab),
                    Tm(1, FLESH[3], [(x, 26 - u), (x + 2, 26 - u)], lab)]
        out += [Pm(STONE[3], [(10, 18 + y), (26, 18 + y), (19, 27 + y), (17, 27 + y)], "pointe : ombre"),
                Pm(STONE[2], [(10, 17 + y), (26, 17 + y), (19, 26 + y), (17, 26 + y)], "pointe")]
        out += [Em(STONE[2], 9, 10 + y, 19, 20 + y, "lobe : gauche"), Em(STONE[2], 17, 10 + y, 27, 20 + y, "lobe : droit"),
                Em(STONE[1], 11, 11 + y, 15, 15 + y, "lobe : reflet"), Em(STONE[1], 19, 11 + y, 23, 14 + y, "lobe : reflet"),
                Px(STONE[0], (12, 12 + y), "lobe : éclat"), Em(FLESH[2], 17, 11 + y, 19, 14 + y, "chair"),
                Px(FLESH[1], (18, 12 + y), "chair")]
        out += tresse([(11, 20 + y), (18, 22 + y), (25, 20 + y)], ("soleil", "bleu", "vert"), w=1, amp=1.0, waves=3)
        out += chambre((18, 16 + y), 1, STONE[4])
        out += [Tm(1, FLESH[2], [(15, 23 + y), (18, 25 + y), (21, 23 + y)], "pointe : couture")]
        out += [meche((11, 12 + y), [(9, 10 + y), (8, 8 + y)], [(10, 9 + y), (9, 7 + y)], t, "soleil"),
                meche((13, 10 + y), [(12, 8 + y), (12, 6 + y)], [(13, 8 + y), (14, 6 + y)], t, "bleu")]
        return out

    def trait(self):  # the pulse: a ring of flesh pink
        pts = [(round(18 + 14 * math.cos(math.radians(a))), round(20 + 9 * math.sin(math.radians(a)))) for a in range(-160, 181, 20)]
        return [Tm(1, FLESH[1], pts, "onde", bare=True)]

    def trait2(self):  # the blow on the ground
        return [Tm(1, FLESH[1], [(5, 30), (7, 28), (8, 30)], "choc", bare=True), Tm(1, FLESH[1], [(28, 30), (29, 28), (31, 30)], "choc", bare=True),
                Tm(1, FLESH[0], [(8, 25), (6, 24)], "choc", bare=True), Tm(1, FLESH[0], [(28, 25), (30, 24)], "choc", bare=True)]


emit(Battoir, __name__)
