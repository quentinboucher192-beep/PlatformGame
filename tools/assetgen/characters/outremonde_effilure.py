"""Outremonde, l'Effilure (32x36, box 16x18), of le Cœur de l'Outremonde: a tuft of frayed threads floating like a jellyfish, a small
cap of the stone of flesh knotted on top with the orchid heart in it, the eight threads hanging loose under it and swaying. Its threads
turn in a spiral (they slow, « Fils en spirale ») and it lashes with them (« Fouet »). Drawn by the kit om_kit_coeur_petites (the
class Petite, VOL)."""
from om_kit_coeur_petites import *  # noqa: F401,F403


class Effilure(Petite):
    ID = "effilure"
    W, H = 32, 36
    BOX = (8, 9, 24, 27)                    # x 8..24, y 9..27: pivot [16, 27]
    VOL = True
    DEUX = "fouet"
    FILS = ("turquoise", "violet")
    SOMBRE = {("coiffe",): STONE[3]}
    LACHE = ("fil", "crête")

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        t = chaud / 2.0
        out = []
        for i, col in enumerate(ORDER):                 # the hanging threads, swaying in a wave, swept forward by the lash
            x = 10 + i * 12 / 7.0
            ln = 14 - abs(i - 3.5) * 1.2
            pts = []
            for j in range(4):
                s = j / 3.0
                sway = 1.6 * math.sin(ph - j * 1.2 + i * 0.4) * s + ouvre * 6 * s * s
                pts.append((round(x + sway), round(14 + ln * s - ouvre * 3 * s * s)))
            out.append(Tm(1, THREADS[col], pts, "fil : %s" % col))
        out += pierre(9, 8, 23, 17, "coiffe")
        out += [Tm(1, FLESH[2], [(10, 15), (16, 17), (22, 15)], "coiffe : bord")]
        out += chambre((16, 12), 1, STONE[4])
        out += [meche((14, 8), [(12, 7), (10, 6)], [(13, 5), (12, 3)], t, "or"),
                meche((18, 8), [(20, 7), (22, 6)], [(19, 5), (20, 3)], t, "bleu")]
        return out

    def trait(self):  # its threads out in a spiral
        pts = [(round(16 + r * math.cos(a)), round(18 + r * 0.9 * math.sin(a))) for r, a in [(8.5 + k * 0.4, k * 0.45) for k in range(8)]]
        return [Tm(1, THREADS["violet"], pts, "spirale"), Tm(1, THREADS["turquoise"], [(32 - x, 36 - y) for x, y in pts], "spirale")]

    def trait2(self):  # the lash
        return [Tm(1, FLESH[1], [(26, 17), (28, 21), (27, 25)], "trait", bare=True)]


emit(Effilure, __name__)
