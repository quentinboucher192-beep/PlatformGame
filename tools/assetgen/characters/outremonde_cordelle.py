"""Outremonde, le Cœur de l'Outremonde: la Cordelle (40x20, box 20x10), a snake of rope laid of four coloured strands (coral, sun,
green, blue), its flat head a wedge of the stone of flesh with two pale eyes, the orchid heart beating at its nape, its tail frayed.
It coils up then springs at Nova (poison, « Détente ») and throws a drop that arcs. Drawn by the kit om_kit_coeur_petites (the class
Petite)."""
from om_kit_coeur_petites import *  # noqa: F401,F403

BRINS = ("corail", "soleil", "vert", "bleu")


class Cordelle(Petite):
    ID = "cordelle"
    W, H = 40, 20
    BOX = (10, 9, 30, 19)                   # x 10..30, y 9..19: pivot [20, 19]
    DEUX = "love"
    FILS = ("corail", "bleu")
    SOMBRE = {"tête : masse": STONE[3], "tête : reflet": STONE[2]}
    ANG = -3

    def chemin(self, ph, ouvre):
        """The body's line, tail to nape: a slither (ouvre 0), drawn back into a coil (0.5 .. 0.9), straight out (1)."""
        slither = [(11 + i * 2.6, 16 - 1.5 * math.sin(ph - i * 0.9)) for i in range(7)]
        coil_t = max(0.0, min(1.0, (ouvre - 0.2) / 0.6)) if ouvre < 0.95 else 0.0
        coil = [(18 + 5.5 * math.cos(a), 16 - 1.8 * math.sin(a)) for a in [PI * 1.0 - i * 1.05 for i in range(6)]] + [(19, 11)]
        out = [(x + (cx - x) * coil_t, y + (cy - y) * coil_t) for (x, y), (cx, cy) in zip(slither, coil)]
        if ouvre >= 0.95:                          # sprung: straight and stretched
            out = [(10 + i * 2.6, 16 - i * 0.3) for i in range(7)]
        return [(round(x), round(y)) for x, y in out]

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        t = chaud / 2.0
        pts = self.chemin(ph, ouvre)
        hx, hy = pts[-1][0] + 3, pts[-1][1] - 1
        if ouvre >= 0.95:
            hx += 1
        tx, ty = pts[0]
        out = [meche((tx, ty), [(tx - 3, ty + 1), (tx - 5, ty + 1)], [(tx - 2, ty - 3), (tx - 3, ty - 5)], t, "corail"),
               meche((tx, ty), [(tx - 3, ty - 1), (tx - 5, ty - 2)], [(tx - 4, ty - 2), (tx - 6, ty - 4)], t, "bleu")]
        out += [Tm(4, KNOT, pts, "tresse : âme")]
        out += tresse(pts, BRINS, w=2, amp=1.3, waves=3.5, phase=-ph)
        out += [Pm(STONE[3], [(hx - 4, hy - 2), (hx + 1, hy - 2), (hx + 4, hy + 1), (hx + 1, hy + 3), (hx - 4, hy + 3)], "tête : ombre"),
                Pm(STONE[2], [(hx - 4, hy - 3), (hx + 1, hy - 3), (hx + 4, hy), (hx + 1, hy + 2), (hx - 4, hy + 2)], "tête : masse"),
                Tm(1, STONE[1], [(hx - 3, hy - 2), (hx + 1, hy - 2)], "tête : reflet"),
                Tm(1, STONE[4], [(hx, hy + 1), (hx + 3, hy + 1)], "tête : bouche"),
                Px(HEART[1], (hx + 1, hy - 1), "oeil")]
        out += chambre((hx - 3, hy - 1), 0.5, STONE[4])
        return out

    def trait(self):  # the drop it throws
        return goutte((34, 7)) + [Px(FLESH[1], (33, 10), "goutte")]

    def trait2(self):  # sprung: the rush behind it
        return [Tm(1, FLESH[1], [(4, 13), (8, 13)], "trait", bare=True), Tm(1, FLESH[1], [(5, 17), (9, 17)], "trait", bare=True)]


emit(Cordelle, __name__)
