"""Outremonde, le Cœur de l'Outremonde: la Batteline (40x26, box 20x12), a bat whose body is a small heart of the stone of flesh,
two lobes for a head and its point for a tail, two wings of pink membrane on fingers of stone, two pale eyes, the orchid heart beating
in its chest and frayed threads for ears. It dives (poison, « Pique ») and makes drops rain. Drawn by the kit om_kit_coeur_petites
(the class Petite, VOL)."""
from om_kit_coeur_petites import *  # noqa: F401,F403


class Batteline(Petite):
    ID = "batteline"
    W, H = 40, 26
    BOX = (10, 7, 30, 19)                   # x 10..30, y 7..19: pivot [20, 19]
    VOL = True
    DEUX = "pique"
    FILS = ("corail", "or")
    SOMBRE = {("aile",): FLESH[3], ("lobe", "pointe"): STONE[3]}
    LACHE = ("aile", "crête")

    def aile(self, s, lift, fold):
        """One wing (s = -1 left, 1 right): its root at the body, its tip up (lift > 0) or down, drawn in (fold 0..1)."""
        span = 12 * (1 - 0.5 * fold)
        rx, ry = 20 + 4 * s, 12
        X = lambda k: round(20 + s * (4 + span * k))  # noqa: E731
        elbow = (X(0.45), round(9 - lift * 0.55))
        tip = (X(1.0), round(10 - lift))
        f2 = (X(0.8), round(15 - lift * 0.55))
        f3 = (X(0.45), round(16 - lift * 0.25))
        n1 = (X(0.88), round(12.5 - lift * 0.75))
        n2 = (X(0.62), round(14 - lift * 0.4))
        lab = "aile : %s" % ("gauche" if s < 0 else "droite")
        return [Pm(FLESH[2], [(rx, ry - 2), elbow, tip, n1, f2, n2, f3, (rx, ry + 3)], lab),
                Pm(FLESH[1], [(rx, ry - 2), elbow, tip, n1, (X(0.35), round(12 - lift * 0.3))], lab),
                Tm(1, STONE[2], [(rx, ry - 2), elbow, tip], lab), Tm(1, STONE[2], [elbow, f2], lab), Tm(1, STONE[2], [elbow, f3], lab)]

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        t = chaud / 2.0
        lift = 5 * math.sin(ph)
        fold = min(1.0, ouvre * 1.2)
        out = self.aile(-1, lift, fold) + self.aile(1, lift, fold)
        out += [Pm(STONE[3], [(15, 12), (25, 12), (21, 19), (19, 19)], "pointe : ombre"),
                Pm(STONE[2], [(15, 11), (25, 11), (21, 18), (19, 18)], "pointe"),
                Em(STONE[2], 15, 7, 21, 13, "lobe : gauche"), Em(STONE[2], 19, 7, 25, 13, "lobe : droit"),
                Em(STONE[1], 16, 8, 18, 10, "lobe : reflet"), Px(FLESH[2], (20, 8), "lobe : chair"),
                Tm(1, FLESH[2], [(18, 16), (20, 17), (22, 16)], "pointe : couture")]
        out += chambre((20, 13), 1, STONE[4])
        out += [Px(HEART[1], (18, 10), "oeil"), Px(HEART[1], (22, 10), "oeil")]
        out += [meche((17, 7), [(16, 6), (15, 6)], [(16, 5), (15, 3)], t, "corail"),
                meche((23, 7), [(24, 6), (25, 6)], [(24, 5), (25, 3)], t, "or")]
        return out

    def trait(self):  # the drops it makes rain
        return goutte((14, 23)) + goutte((20, 24)) + goutte((26, 23))

    def trait2(self):  # diving: streaks behind
        return [Tm(1, FLESH[1], [(7, 3), (10, 6)], "trait", bare=True), Tm(1, FLESH[1], [(30, 3), (33, 6)], "trait", bare=True)]


emit(Batteline, __name__)
