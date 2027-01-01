"""Outremonde, le Cœur de l'Outremonde: la Bouclette (28x28, box 14x14), a loop of gold thread flying as it twists (its loop
narrows and widens), its two ends knotted at the bottom on a bead of the stone of flesh where the orchid heart shines like a pearl, the
ends frayed below. Its beads follow Nova (« Perles qui suivent ») and it throws itself round her (it slows, « Enroulement »). Drawn by
the kit om_kit_coeur_petites (the class Petite, VOL)."""
from om_kit_coeur_petites import *  # noqa: F401,F403

GOLD = ("#ffd86a", "#e08a2c", "#8a4a1c")


class Bouclette(Petite):
    ID = "bouclette"
    W, H = 28, 28
    BOX = (7, 7, 21, 21)                    # x 7..21, y 7..21: pivot [14, 21]
    VOL = True
    DEUX = "boucle"
    FILS = ("or", "blanc")
    SOMBRE = {("boucle",): GOLD[2]}
    LACHE = ("crête",)

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        t = chaud / 2.0
        tw = math.cos(ph)                           # the twist: the loop seen wide, then edge on
        rx = 5.5 * (0.55 + 0.45 * abs(tw)) * (1 - 0.35 * ouvre)
        ry = 5.5 * (1 - 0.2 * ouvre)
        cx, cy = 14, 12
        back, front = [], []
        for i in range(17):
            a = PI / 2 + TAU * i / 16
            q = (round(cx + rx * math.cos(a) * (1 if tw >= 0 else -1)), round(cy + ry * math.sin(a)))
            (back if i <= 8 else front).append(q)
        out = [Tm(2, GOLD[1], back, "boucle : dos"), Tm(2, GOLD[0], front, "boucle"),
               Tm(1, THREADS["soleil"], front[2:-2], "boucle : reflet")]
        out += [meche((14, 19), [(12, 22), (11, 24)], [(11, 21), (9, 22)], t, "or"),
                meche((15, 19), [(17, 22), (18, 24)], [(18, 21), (20, 22)], t, "soleil")]
        out += [Em(STONE[3], 11, 16, 17, 22, "noeud : ombre"), Em(STONE[2], 11, 15, 17, 21, "noeud"),
                Px(STONE[1], (12, 16), "noeud : reflet")]
        out += chambre((14, 18), 1, STONE[4])
        return out

    def trait(self):  # the beads it sends after Nova
        return perle((21, 8), "blanc") + perle((23, 13), "violet") + perle((21, 18), "turquoise")

    def trait2(self):  # thrown round Nova: a wide loop of gold
        pts = [(round(14 + 9 * math.cos(a)), round(13 + 9 * math.sin(a))) for a in [math.radians(d) for d in range(-120, 121, 20)]]
        return [Tm(1, GOLD[0], pts, "enroulement", bare=True)]


emit(Bouclette, __name__)
