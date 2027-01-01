"""Outremonde, le Cœur de l'Outremonde: la Fuselle (36x24, box 18x12), a weaver's spindle of rose wood lying on its side, a thick
cop of gold thread wound on its middle, a whorl of the stone of flesh at its foot with the orchid heart set in it, the end of its
thread frayed. It rolls along, throws itself rolling at Nova (« Fuseau fou ») and flings beads. Drawn by the kit
om_kit_coeur_petites (the class Petite)."""
from om_kit_coeur_petites import *  # noqa: F401,F403

GOLD = ("#ffd86a", "#e08a2c", "#8a4a1c")        # the gold thread: light, wound, deep


class Fuselle(Petite):
    ID = "fuselle"
    W, H = 36, 24
    BOX = (9, 11, 27, 23)                   # x 9..27, y 11..23: pivot [18, 23]
    DEUX = "roule"
    FILS = ("or", "soleil")
    SOMBRE = {("fuseau",): FLESH[3], ("bobine",): GOLD[2]}
    ANG = -3

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        t = chaud / 2.0
        r = ph / TAU                                  # the roll: the wound thread runs round it
        out = [Pm(FLESH[3], [(6, 17), (9, 15), (29, 16), (31, 17), (29, 19), (9, 20)], "fuseau : ombre"),
               Pm(FLESH[1], [(6, 17), (9, 15), (29, 16), (31, 17), (9, 18)], "fuseau"),
               Tm(1, FLESH[0], [(8, 16), (29, 16)], "fuseau : reflet")]
        out += [Em(GOLD[2], 16, 13, 25, 22, "bobine : ombre"), Em(GOLD[1], 16, 13, 25, 21, "bobine")]
        for i in range(4):                            # the turns of the thread, sliding as it rolls
            x = 16 + ((i * 2.5 + r * 2.5) % 10)
            out.append(Tm(1, GOLD[0], [(round(x), 14), (round(x) + 1, 20)], "bobine : fil"))
        out += [Em(GOLD[0], 18, 14, 20, 14, "bobine : reflet")]
        out += pierre(10, 12, 15, 22, "verticille", couture=False)
        out += chambre((12, 17), 0.5, STONE[4])
        out += [meche((24, 14), [(27, 13), (29, 12)], [(26, 11), (27, 8)], t, "or"),
                meche((23, 13), [(24, 11), (26, 10)], [(23, 10), (23, 8)], t, "soleil")]
        return out

    def bouge(self, ph=0.0, ouvre=0.0, chaud=0):
        return [(("bobine",), move(0, -round(abs(math.sin(ph)) * 0.6)))]

    def trait(self):  # the beads it flings
        return perle((30, 12), "blanc") + perle((31, 8), "violet")

    def trait2(self):  # rolling flat out: streaks behind
        return [Tm(1, FLESH[1], [(1, 14), (4, 14)], "trait", bare=True), Tm(1, FLESH[1], [(2, 19), (5, 19)], "trait", bare=True),
                Tm(1, GOLD[0], [(2, 17), (4, 17)], "trait", bare=True)]


emit(Fuselle, __name__)
