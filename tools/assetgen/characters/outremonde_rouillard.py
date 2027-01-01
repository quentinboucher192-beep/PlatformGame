"""Outremonde, les Conduits (2.249): le Rouillard (36x20, box 18x11), a rat of scrap and rust: quick, it darts at you and bites (its
bite poisons), and throws rust flakes. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403


class Rouillard(Petite):
    ID = "rouillard"
    W, H = 40, 20
    SHIFT = (2, 0)
    BOX = (11, 9, 29, 20)
    DEUX = "ruee_rouillee"
    SOMBRE = {("dos : corps", "dos : reflet"): ROUILLE[3]}

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        out = [Tm(1, ROUILLE[3], [(10, 15), (5, 13), (2, 15)], "queue")]
        for i, x in enumerate((12, 22)):
            k = round(math.sin(ph + i * math.pi) * 2)
            out += [Tm(2, ROUILLE[3], [(x, 17), (x + k, 20)], "patte")]
        out += dome(9, 9, 26, 18, ROUILLE, "dos")
        out += [Tm(1, FER[2], [(12, 10), (14, 8)], "épine"), Tm(1, FER[2], [(16, 9), (18, 7)], "épine"), Tm(1, FER[2], [(20, 9), (22, 7)], "épine")]
        out += coeur_veilleuse((17, 13), 1)
        o = round(ouvre * 2)
        out += [Pm(ROUILLE[2], [(24, 11), (31, 13), (24, 15)], "museau : corps"), Pm(FER[0], [(27, 14), (31, 14), (28, 15 + o)], "dents"),
                Px(BRAISE[2] if chaud else BRAISE[3], (25, 12), "oeil"), Em(ROUILLE[1], 22, 8, 25, 11, "oreille")]
        return out

    def trait(self):
        return [Px(ROUILLE[1], (33, 12), "écaille"), Px(ROUILLE[0], (35, 14), "écaille"), Px(ROUILLE[2], (34, 10), "écaille")]

    def trait2(self):
        return [Tm(1, ROUILLE[1], [(1, 12), (6, 12)], "traînée"), Tm(1, ROUILLE[1], [(2, 17), (7, 17)], "traînée")]


emit(Rouillard, __name__)
