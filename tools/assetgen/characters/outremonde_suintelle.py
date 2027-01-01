"""Outremonde, les Conduits (2.249): la Suintelle (32x28, box 14x14), a bat of wet leather and gutter zinc that hangs from the pipes:
it lets a rain of sewer drops fall (they poison) and swoops down on you. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Suintelle(Petite):
    ID = "suintelle"
    W, H = 40, 28
    SHIFT = (4, 0)
    BOX = (13, 6, 27, 20)
    VOL = True
    DEUX = "rase_motte"
    CHUTE = 40
    SOMBRE = {("corps : corps", "corps : reflet"): BOUE[4]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        b = round(math.sin(ph * 2) * 3)
        out = []
        for s in (-1, 1):
            out += [Pm(BOUE[3], [(16 + 3 * s, 9), (16 + 14 * s, 5 + b), (16 + 12 * s, 14 + b), (16 + 8 * s, 12 + b), (16 + 5 * s, 16)], "aile : corps"),
                    Tm(1, FER[2], [(16 + 3 * s, 9), (16 + 14 * s, 5 + b), (16 + 12 * s, 14 + b)], "aile : gouttière")]
        out += dome(11, 6, 21, 19, BOUE, "corps")
        out += coeur_veilleuse((16, 14), 1)
        out += [Px(BRAISE[2] if chaud else VERT[0], (14, 9), "oeil"), Px(BRAISE[2] if chaud else VERT[0], (18, 9), "oeil"),
                Tm(1, BOUE[1], [(13, 6), (12, 3)], "oreille"), Tm(1, BOUE[1], [(19, 6), (20, 3)], "oreille")]
        if ouvre > 0.5:
            out += goutte((16, 22))
        return out

    def trait(self):
        return goutte((12, 24)) + goutte((16, 26)) + goutte((20, 24))

    def trait2(self):
        return [Tm(1, VAPEUR[2], [(1, 10), (6, 10)], "traînée"), Tm(1, VAPEUR[2], [(1, 15), (6, 15)], "traînée")]


emit(Suintelle, __name__)
