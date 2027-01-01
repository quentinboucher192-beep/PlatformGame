"""Outremonde, le Cœur de l'Outremonde: le Tressin (32x20, box 16x10), a bit of braid fallen from the Heart (three threads: gold,
turquoise, coral) that crawls like a worm, its head a knot of the stone of flesh with the orchid heart in it, its tail frayed. It
lashes with its knotted head (its threads stick, « Coup de tresse ») and spits a thread from afar. Drawn by the kit
om_kit_coeur_petites (the class Petite)."""
from om_kit_coeur_petites import *  # noqa: F401,F403

BRINS = ("or", "turquoise", "corail")


class Tressin(Petite):
    ID = "tressin"
    W, H = 32, 20
    BOX = (8, 9, 24, 19)                    # x 8..24, y 9..19: pivot [16, 19]
    DEUX = "fouet"
    FILS = ("or", "corail")
    SOMBRE = {"tête : masse": STONE[3], "tête : reflet": STONE[2]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        # the body: a wave running along it from the tail (the worm's crawl); the head reared by the blow
        lift = round(ouvre * 3)
        pts = []
        for i in range(6):
            x = 9 + i * 2.3
            y = 16 - 1.2 * math.sin(ph - i * 1.1) * (1 if i < 5 else 0.5) - (lift * i / 5.0)
            pts.append((round(x), round(y)))
        hx, hy = 21 + round(ouvre * 2), 13 - lift
        pts.append((hx - 2, hy + 1))
        t = chaud / 2.0
        out = [Tm(4, KNOT, pts, "tresse : âme")]
        out += tresse(pts, BRINS, w=2, amp=1.3, waves=2.0, phase=-ph)
        out += [meche((9, 16), [(6, 17), (4, 16)], [(7, 13), (6, 11)], t, "or"),
                meche((9, 17), [(6, 18), (4, 18)], [(6, 15), (5, 13)], t, "corail")]
        out += pierre(hx - 5, hy - 4, hx + 4, hy + 4, "tête", couture=False)
        out += [Tm(1, FLESH[2], [(hx - 4, hy + 2), (hx - 1, hy + 4), (hx + 2, hy + 3)], "tête : couture"),
                Tm(1, STONE[4], [(hx + 1, hy + 2), (hx + 4, hy + 1)], "tête : bouche")]
        out += chambre((hx - 3, hy - 1), 0.5)
        out += [oeil((hx + 2, hy - 1), FLESH[0])]
        out += [meche((hx - 2, hy - 4), [(hx - 4, hy - 5), (hx - 6, hy - 5)], [(hx - 3, hy - 6), (hx - 3, hy - 7)], t, "turquoise")]
        return out

    def trait(self):  # the thread it spits
        return [Tm(1, THREADS["or"], [(26, 12), (27, 11), (28, 12)], "fil craché"), Px(THREADS["blanc"], (28, 12), "fil craché")]

    def trait2(self):  # the lash of its head
        return [Tm(1, FLESH[1], [(25, 6), (27, 8), (27, 12)], "trait", bare=True), Tm(1, FLESH[1], [(25, 16), (27, 15)], "trait", bare=True)]


emit(Tressin, __name__)
