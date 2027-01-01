"""Outremonde, les Conduits (2.249): le Tartrier (40x20, box 20x10), a slug of limescale and sludge that fouls the pipes: it spits
globs of acid that poison and leaves a green trail. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Tartrier(Petite):
    ID = "tartrier"
    W, H = 40, 20
    BOX = (10, 10, 30, 20)
    DEUX = "bave"
    SOMBRE = {("corps : corps", "corps : reflet"): BOUE[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        k = math.sin(ph) * 1.5
        out = [Em(BOUE[3], 8, 17, 32, 20, "bave")]
        out += dome(9 + k, 11, 29, 20, BOUE, "corps")
        for x in (13, 18, 23):  # the scale plates
            out += [Em(VAPEUR[2], x + k, 10, x + 4 + k, 14, "tartre"), Px(VAPEUR[0], (x + 1 + round(k), 11), "tartre")]
        out += coeur_veilleuse((20 + round(k), 16), 1)
        o = round(ouvre * 2)
        out += [Tm(1, BOUE[1], [(27, 12), (30, 7 - o)], "corne"), Tm(1, BOUE[1], [(29, 13), (33, 9 - o)], "corne"),
                Px(NUIT[2], (30, 7 - o), "oeil"), Px(NUIT[2], (33, 9 - o), "oeil"), Em(NUIT[2], 28, 15, 31, 18 + o, "bouche")]
        if chaud:
            out += goutte((30, 18))
        return out

    def trait(self):
        return goutte((34, 15)) + goutte((37, 13), VERT)

    def trait2(self):
        return [Em(VERT[2], 30, 17, 38, 20, "flaque")]


emit(Tartrier, __name__)
