"""Outremonde, les Cavernes de cristal (seigneur 5) : Le Kaléidoscope (112x100, box 48x48), une rosace de verres colorés qui tourne
sur elle-même. Huit pétales de verre en losange autour d'un moyeu, alternés quartz, améthyste et plasma, sertis dans un cercle
de roche sombre ; au centre, le cœur de quartz dans son œil de roche. Il croise ses rayons, lâche ses éclats en spirale et fond
sur toi par son centre. Kit om_kit_cristal2."""
import math

from om_kit_cristal2 import *  # noqa: F401,F403

C = (56, 50)
COLS = ["#9ef0f6", "#c9a2f2", "#ff9be6", "#4fc8d8", "#9468d6", "#f24fc8", "#e6fcff", "#6440a6"]


def _petales():
    lines = ["E #2e2a44 30,24 82,76 [cercle]"]
    for i in range(8):
        a = math.tau * i / 8
        ca, sa = math.cos(a), math.sin(a)
        tip = (C[0] + 24 * ca, C[1] + 24 * sa)
        l = (C[0] + 12 * ca - 6 * sa, C[1] + 12 * sa + 6 * ca)
        r = (C[0] + 12 * ca + 6 * sa, C[1] + 12 * sa - 6 * ca)
        pts = " ".join("%d,%d" % (round(x), round(y)) for x, y in (C, l, tip, r))
        lines.append("P %s %s [pétale : %d]" % (COLS[i], pts, i + 1))
    lines += ["T1 #e6fcff 40,36 48,30 [pétale : arête]",
              "E #45405f 48,42 64,58 [moyeu]",
              "E #1b4f6e 50,44 62,56 [logement du coeur]",
              "E #7ff8ff 51,45 61,55 [coeur]",
              "E #e6fcff 53,46 54,47 [point blanc]"]
    return "\n".join(lines)


DESSIN = _petales()
ROSE = ("cercle", "pétale")


def tourne(deg):
    return [(ROSE, turn(C, deg))]


class Kaleidoscope(Cristalline):
    ID = "kaleidoscope"
    W, H = 112, 100
    BOX = (32, 26, 80, 74)          # x 32..80, y 26..74 : pivot [56, 74]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = "*"
    RESTES = (QUARTZ_C[2], AMETHYSTE_C[2], PLASMA_C[2], ROCHE[2])

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -2, -1, 0)[k], moves=tourne(7.5 * k))

        def armer(t):
            return dict(dy=-round(5 * t), moves=tourne(-20 * t))

        def frapper(t):
            return dict(dx=round(4 * (1 - t)), dy=round(5 * (1 - t)), moves=tourne(45 * t),
                        add=etincelles(QUARTZ_C[0], (82, 50), 5 + 5 * t, 6) if t in (0.25, 0.5) else [])

        def armer_rosace(t):
            return dict(moves=tourne(22.5 * t), cols={"coeur": QUARTZ_C[0]} if t >= 0.5 else {})

        def rosace(t):
            add = [jet(C, (108, 14), AMETHYSTE_C[1], 2), jet(C, (108, 86), AMETHYSTE_C[1], 2)] if t < 0.75 else []
            return dict(moves=tourne(22.5), add=add)

        def armer_spirale(t):
            return dict(moves=tourne(-30 * t))

        def spirale(t):
            return dict(moves=tourne(90 * t), add=etincelles(QUARTZ_C[0], C, 28 + 8 * t, 5, t) if t < 1 else [])

        def armer_reflets(t):
            return dict(moves=tourne(45 * t), keep={"pétale": 1 - 0.4 * t})

        def reflets(t):
            return dict(moves=tourne(45 + 45 * t), add=[anneau(C, 28 + 10 * t, AMETHYSTE_C[1])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("rosace", armer_rosace, rosace, "fire"),
                                   ("spirale", armer_spirale, spirale, "fire"), ("reflets", armer_reflets, reflets, "fire")],
                          cri=lambda k: dict(moves=tourne(15 * k)))


emit(Kaleidoscope, __name__)
