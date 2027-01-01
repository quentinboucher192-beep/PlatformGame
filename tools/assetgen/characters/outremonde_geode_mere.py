"""Outremonde, les Cavernes de cristal (champion 3) : La Géode-Mère (128x88, box 56x44), la plus vieille géode des cavernes. Une
coque de roche des cavernes, bosselée, fendue sur le devant sur un ventre d'améthyste hérissé de pointes, le cœur de plasma au
fond de la fente, quatre pattes de pierre courtes ; deux yeux sombres sur la coque. Elle écrase, se roule en boule de pierre et
fait jaillir ses pointes du sol. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #2e2a44 44,76 42,84 50,84 50,76 [patte : arrière]
P #2e2a44 80,76 80,84 88,84 86,76 [patte : arrière droite]
P #45405f 38,70 42,54 54,44 74,42 88,50 94,64 90,78 40,78 [coque]
P #625e84 42,56 54,46 66,44 56,52 46,62 [coque : clair]
T1 #8a86a8 44,55 54,47 [coque : arête]
P #2e2a44 60,54 86,52 90,66 84,76 58,74 [fente]
P #6440a6 62,56 84,55 87,66 82,74 60,72 [ventre]
E #a8288c 68,59 78,69 [logement du coeur]
E #f24fc8 69,60 77,68 [coeur]
E #fff0fb 71,61 72,62 [point blanc]
P #c9a2f2 62,72 65,62 68,72 [pointes : une]
P #9468d6 66,72 70,60 74,72 [pointes : deux]
P #f0dcff 76,72 80,61 83,72 [pointes : trois]
P #c9a2f2 82,70 86,60 88,68 [pointes : quatre]
E #101428 50,55 51,57 [oeil]
E #101428 56,52 57,54 [oeil droit]
P #45405f 52,76 50,86 60,86 60,76 [patte : avant]
P #45405f 72,76 72,86 82,86 80,76 [patte : avant droite]
"""

GROUND = 86
MID = (64, 62)


class GeodeMere(Cristalline):
    ID = "geode_mere"
    W, H = 128, 88
    BOX = (36, 42, 92, 86)          # x 36..92, y 42..86 : pivot [64, 86]
    MARKS = lis(DESSIN)
    CORPS = ("coque", "fente", "ventre", "logement du coeur", "coeur", "point blanc", "pointes", "oeil", "oeil droit")

    def rangees(self):
        def marche(k):
            a = ("patte : arrière", "patte : avant droite") if k < 3 else ("patte : avant", "patte : arrière droite")
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=[(a, move(0, -2 if k % 3 == 1 else -1))],
                        add=[poussiere(48 if k < 3 else 80, GROUND - 1, 3, ROCHE[1])] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-4 * t, dx=-round(2 * t))

        def frapper(t):
            return dict(dx=round(5 * (1 - t)), tilt=3 if t <= 0.5 else 0,
                        add=[poussiere(94, GROUND - 1, 5, ROCHE[1])] if t in (0.25, 0.5) else [])

        def armer_jaillir(t):
            return dict(moves=[("*", scale((64, GROUND), 1 + 0.04 * t, 1 - 0.06 * t))], cols={"ventre": AMETHYSTE_C[2]} if t >= 0.5 else {})

        def jaillir(t):
            add = [pointe(44 + 12 * i, GROUND, 6 + round(10 * (1 - abs(t - 0.5) * 2)), 2, AMETHYSTE_C, "jet") for i in range(4)] if t < 1 else []
            return dict(moves=[("*", scale((64, GROUND), 1.04, 0.96))], add=add)

        def armer_roulade(t):
            return dict(tilt=-30 * t, moves=[("patte", move(0, -3 * t))])

        def roulade(t):
            return dict(tilt=90 * (1 + 4 * t), center=(64, 64), moves=[("patte", toward(MID, 0.6)), ("*", scale(MID, 0.82, 0.82))],
                        add=[poussiere(40, GROUND - 1, 4, ROCHE[1])] if t in (0.0, 0.5) else [])

        def armer_onde(t):
            return dict(dy=-round(3 * t), cols={"pointes": AMETHYSTE_C[0]} if t >= 0.75 else {})

        def onde(t):
            return dict(dy=1 if t in (0.0, 0.25) else 0,
                        add=[anneau((64, GROUND - 4), 14 + 18 * t, AMETHYSTE_C[1])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("jaillir", armer_jaillir, jaillir, "fire"),
                                   ("roulade", armer_roulade, roulade, "fire"), ("onde", armer_onde, onde, "fire")],
                          cri=lambda k: dict(cols={"ventre": AMETHYSTE_C[2]} if 1 <= k <= 4 else {}))


emit(GeodeMere, __name__)
