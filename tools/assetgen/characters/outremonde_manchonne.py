"""Outremonde, les Conduits (2.249): la Manchonne (40x20, box 20x10), a flying worm of pipe sleeves fitted end to end: it undulates
through the air, dives on you (its coils slow) and spits a rivet. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Manchonne(Petite):
    ID = "manchonne"
    W, H = 44, 20
    BOX = (10, 5, 30, 15)
    VOL = True
    DEUX = "enroulement"
    CHUTE = 30
    SOMBRE = {("manchon : corps",): CUIVRE[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        pts = [(8 + 4 * i, 10 + 3 * math.sin(ph + i * 0.9)) for i in range(7)]
        out = tuyau(pts, 5, CUIVRE, "manchon")
        for q in pts[1:-1:2]:
            out += [Tm(1, LAITON[3], [(q[0], q[1] - 3), (q[0], q[1] + 3)], "bague")]
        hx, hy = pts[-1]
        o = round(ouvre * 2)
        out += [Em(LAITON[2], hx - 2, hy - 4, hx + 5, hy + 4, "tête : corps"), Em(NUIT[2], hx + 2, hy - 1 - o, hx + 6, hy + 1 + o, "gueule"),
                Px(BRAISE[2] if chaud else VEILLE[2], (round(hx), round(hy) - 2), "oeil")]
        out += coeur_veilleuse((round(pts[3][0]), round(pts[3][1])), 1)
        return out

    def trait(self):
        return [Em(FER[2], 37, 9, 40, 12, "rivet"), Tm(1, VAPEUR[2], [(33, 10), (36, 10)], "traînée")]

    def trait2(self):
        return [Tm(1, VAPEUR[2], [(2, 4), (8, 4)], "traînée"), Tm(1, VAPEUR[2], [(2, 16), (8, 16)], "traînée")]


emit(Manchonne, __name__)
