"""Outremonde, La Forge noyée : la Rivelame (60x52, box 24x24), une roue de fer hérissée de rivets rougis qui roule toute
seule. La jante noire, huit rivets au bord, quatre rayons, le moyeu fendu où luit le cœur de braise, une fente d'œil blanc
dans le moyeu. Elle fonce en roulant, puis se cabre et projette ses rivets. Kit om_kit_forge2."""
import math

from om_kit_forge2 import *  # noqa: F401,F403

C = (30, 39)
R = 11


def _roue():
    lignes = ["E #23282e %d,%d %d,%d [jante : ombre]" % (C[0] - R - 1, C[1] - R - 1, C[0] + R + 1, C[1] + R + 1),
              "E #3b4249 %d,%d %d,%d [jante]" % (C[0] - R, C[1] - R, C[0] + R, C[1] + R),
              "E #121417 %d,%d %d,%d [jante : creux]" % (C[0] - R + 3, C[1] - R + 3, C[0] + R - 3, C[1] + R - 3)]
    for i in range(4):
        a = TAU * i / 4 + 0.4
        lignes.append("T2 #5b656e %d,%d %d,%d [rayon]" % (C[0], C[1], round(C[0] + (R - 2) * math.cos(a)), round(C[1] + (R - 2) * math.sin(a))))
    for i in range(8):
        a = TAU * i / 8
        x, y = round(C[0] + (R + 1) * math.cos(a)), round(C[1] + (R + 1) * math.sin(a))
        lignes.append("E #c2481c %d,%d %d,%d [rivet]" % (x - 1, y - 1, x + 1, y + 1))
        lignes.append("E #ff7a3a %d,%d %d,%d [rivet : lueur]" % (x, y, x, y))
    lignes += ["E #5a1a0c %d,%d %d,%d [logement du coeur]" % (C[0] - 4, C[1] - 4, C[0] + 4, C[1] + 4),
               "E #ff9a3a %d,%d %d,%d [coeur]" % (C[0] - 3, C[1] - 3, C[0] + 3, C[1] + 3),
               "E #fff2d0 %d,%d %d,%d [point blanc]" % (C[0] - 1, C[1] - 1, C[0] - 1, C[1] - 1),
               "T1 #87939d %d,%d %d,%d [jante : reflet]" % (C[0] - 7, C[1] - 9, C[0] + 2, C[1] - 11),
               "T1 #fff2d0 %d,%d %d,%d [oeil]" % (C[0] + 5, C[1] - 6, C[0] + 7, C[1] - 6)]
    return "\n".join(lignes)


DESSIN = _roue()
ROULE = ("rayon", "rivet", "jante : creux")


def roule(deg):
    return [(ROULE, turn(C, deg))]


class Rivelame(Forgee):
    ID = "rivelame"
    W, H = 60, 52
    BOX = (18, 28, 42, 52)          # pivot [30, 52]
    MARKS = lis(DESSIN)
    CORPS = ("oeil",)

    def rangees(self):
        def marche(k):
            return dict(moves=roule(15 * k), dy=-(k % 3 == 1))

        def armer(t):
            return dict(dx=-3 * t, moves=roule(-20 * t), add=[poussiere(16, 51, 2)] if t >= 0.5 else [])

        def frapper(t):
            return dict(dx={0.0: 6, 0.25: 7, 0.5: 5, 0.75: 2, 1.0: 0}[t], moves=roule(60 + 90 * t),
                        add=[Tm(1, LUEUR[0], [(12, 44), (4, 44)], "traînée"), Tm(1, BRAISE[0], [(12, 48), (6, 48)], "traînée")] if t < 0.75 else [])

        def armer_rivets(t):
            return dict(tilt=-14 * t, dy=-2 * t, moves=roule(-30 * t), cols={"rivet : lueur": LUEUR[1]} if t >= 0.5 else {})

        def rivets(t):
            r = 14 + 10 * t
            e = [Px(LUEUR[1], (round(C[0] + r * math.cos(a)), round(C[1] - 6 + r * math.sin(a))), "rivet volant")
                 for a in (-1.1, -0.6, -0.1, 0.4)] if t < 0.75 else []
            return dict(tilt={0.0: -8, 0.25: -4, 0.5: -2, 0.75: 0, 1.0: 0}[t], add=e)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("rivets", armer_rivets, rivets, "fire")],
                          repos=lambda k: dict(moves=roule((0, 2, 4, 2, 0, -2)[k])),
                          cri=lambda k: dict(moves=roule(20 * k)))


emit(Rivelame, __name__)
