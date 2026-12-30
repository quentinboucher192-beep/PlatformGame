"""Outremonde, le Ciel des épaves: L'Amiral fantôme (136x118, box 56x80), the guardian of the region.

The ghost of the admiral who sank the whole fleet in the sky and still reviews it: a tall sea-green ghost in a long navy coat with
brass epaulettes and a white shirt front, a black bicorne trimmed with brass, two hollow eyes with a wisp in each, a beard of mist,
no legs (his coat thins into a trail). He holds a sabre in his front hand. His heart is a little lantern of a wisp in the middle of
his chest: his weak point. Drawn by the kit om_kit_ciel.

Clips: idle, move; for his attacks telegraph_sabre / sabre (he raises his sabre, then strikes), telegraph_bordee / bordee (he points
it: « Feu ! », the broadsides, the anchor, the grapeshot), telegraph_vent / vent (he breathes in, then blows the stern wind),
telegraph_appel / appel (he raises his sabre to the sky and calls his crew); hurt, death. His parts are regions of his rest drawing
(data/enemies/amiral_fantome.json, profile « regions »: tools/assetgen/hitparts.py)."""
from om_kit_ciel import *  # noqa: F401,F403

DESSIN = """
P #2a8a88 46,90 52,104 57,114 61,104 68,92 [traîne]
P #9ff2e0 51,92 56,107 60,96 [traîne : clair]
P #343a48 40,42 33,52 34,62 40,56 [bras arrière]
E #9ff2e0 30,58 37,65 [main arrière]
P #343a48 39,62 73,62 78,92 69,87 63,94 56,88 50,95 44,87 35,92 [basque]
T1 #525a6a 42,66 39,88 [basque : pli]
T1 #525a6a 70,66 74,88 [basque : pli]
P #343a48 42,40 70,40 74,64 38,64 [habit]
T1 #525a6a 44,42 41,62 [habit : reflet]
P #fbf6ea 50,40 56,60 62,40 [plastron]
T1 #b88a3a 49,41 54,62 [revers : gauche]
T1 #b88a3a 63,41 58,62 [revers : droit]
E #e8c060 45,46 46,47 [bouton]
E #e8c060 45,52 46,53 [bouton]
E #e8c060 66,46 67,47 [bouton]
E #e8c060 66,52 67,53 [bouton]
T2 #5a4434 39,62 73,62 [ceinture]
E #e8c060 54,60 58,64 [ceinture : boucle]
E #174a56 50,45 62,57 [logement du coeur]
E #5ff0d8 52,47 60,55 [coeur]
E #e4fff8 52,47 54,49 [point blanc]
E #9ff2e0 47,20 65,40 [tête]
P #e4fff8 48,32 64,32 63,42 56,47 49,42 [barbe]
T1 #9ff2e0 52,38 56,44 [barbe : mèche]
T1 #9ff2e0 60,38 57,44 [barbe : mèche]
E #10141c 50,25 54,30 [orbite : gauche]
E #10141c 58,25 62,30 [orbite : droite]
E #5ff0d8 51,26 52,27 [oeil : gauche]
E #5ff0d8 59,26 60,27 [oeil : droit]
E #e8c060 34,37 46,44 [épaulette : arrière]
T1 #b88a3a 36,44 35,48 [épaulette : frange]
T1 #b88a3a 40,44 40,49 [épaulette : frange]
T1 #b88a3a 44,44 45,48 [épaulette : frange]
P #1e2230 36,22 43,13 56,9 69,13 76,22 65,19 56,21 47,19 [bicorne]
T1 #b88a3a 37,22 47,18 56,20 65,18 75,22 [bicorne : galon]
E #e8c060 54,11 58,15 [bicorne : cocarde]
P #343a48 70,42 79,44 85,56 80,60 74,50 [bras]
E #e8c060 66,37 78,44 [épaulette : avant]
T1 #b88a3a 68,44 67,48 [épaulette : frange]
T1 #b88a3a 72,44 72,49 [épaulette : frange]
T1 #b88a3a 76,44 77,48 [épaulette : frange]
T1 #e8c060 79,58 85,55 [bras : parement]
P #b4bcc8 86,57 104,29 107,30 90,60 [sabre : lame]
T1 #e4fff8 90,54 104,31 [sabre : fil]
T2 #e8c060 82,57 90,64 [sabre : garde]
E #9ff2e0 82,55 88,61 [main]
"""

HAND = (85, 59)
SABRE = ("sabre", "main", "bras")
FRONT_ARM = ("bras", "main", "sabre")
BACK = ("bras arrière", "main arrière")
TRAIL = ("traîne",)
HEAD = ("tête", "barbe", "orbite", "oeil", "bicorne")
CHEST = (40, 52)
PALE, MIST, GLOW = "#9ff2e0", "#e4fff8", "#5ff0d8"


def souffle(k):
    """The stern wind he blows: strokes of mist out of his beard, farther each frame (the engine pushes Nova)."""
    out = []
    for i in range(3):
        x = 68 + 6 * k + 3 * i
        out += [Tm(1, MIST, [(x, 30 + 4 * i), (x + 5, 30 + 4 * i)], "vent", bare=True)]
    return out


def anneaux(k):
    """His call: rings of mist rising from the tip of his raised sabre."""
    r = 3 + 2 * k
    return [Em(PALE, 92 - r, 2, 92 + r, 4, "appel", bare=True)]


def feu(k):
    """« Feu ! »: a flash of ghost-light at the tip of his pointed sabre."""
    r = 2 + k
    return [Em(MIST, 122 - r, 52 - r, 122 + r, 52 + r, "feu", bare=True), Em(GLOW, 122 - 1, 52 - 1, 122 + 1, 52 + 1, "feu", bare=True)]


class AmiralFantome(Bete):
    ID = "amiral_fantome"
    REGION = "ciel"
    W, H = 136, 118
    SHIFT = (6, 0)                         # the drawing moved in its frame: room behind for his coat, in front for his sabre
    BOX = (38, 34, 94, 114)                # x 38..94, y 34..114: pivot [66, 114]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (56, 64)

    def rangees(self):
        F = self.f
        sway = lambda d: [(TRAIL, turn((57, 92), d))]  # noqa: E731
        arm = lambda d: [(FRONT_ARM, turn((74, 44), d))]  # noqa: E731
        sabre = lambda d: [(("sabre",), turn(HAND, d))]  # noqa: E731  (first: about the hand at rest, then `arm` turns all)
        back = lambda d: [(BACK, turn((40, 44), d))]  # noqa: E731
        bob = ((0, 0), (-1, 4), (-2, 6), (-2, 4), (-1, 0), (0, -4), (1, -6), (1, -4))
        idle = [F(dy=dy, moves=sway(t) + sabre(t * 0.3)) for dy, t in bob]
        move_ = [F(dy=dy, tilt=6, moves=sway(t - 10) + sabre(10)) for dy, t in bob[::2]]
        # The sabre: raised behind him, then down in front.
        t_sabre = [F(tilt=-3, moves=sabre(10) + arm(-30), coeur=1), F(tilt=-5, moves=sabre(20) + arm(-50), coeur=1),
                   F(tilt=-7, moves=sabre(25) + arm(-60), coeur=2), F(dx=tremble(3, 4), tilt=-7, moves=sabre(26) + arm(-62), coeur=2)]
        a_sabre = [F(tilt=6, moves=sabre(40) + arm(20), coeur=2), F(tilt=8, moves=sabre(70) + arm(30), coeur=1),
                   F(tilt=4, moves=sabre(50) + arm(20))]
        # « Feu ! »: the sabre pointed forward, level.
        t_bordee = [F(moves=sabre(25) + arm(-4), coeur=1), F(moves=sabre(45) + arm(-7), coeur=1),
                    F(moves=sabre(55) + arm(-8), coeur=2, add=feu(0)), F(dx=tremble(3, 4), moves=sabre(55) + arm(-8), coeur=2, add=feu(0))]
        a_bordee = [F(dx=-2, moves=sabre(55) + arm(-8), coeur=2, add=feu(2)), F(dx=-1, moves=sabre(52) + arm(-7), coeur=1, add=feu(1)),
                    F(moves=sabre(40) + arm(-5))]
        # The stern wind: he breathes in (leans back, his beard swells), then blows.
        swell = lambda k: [(("barbe",), scale((56, 34), 1.0 + 0.08 * k, 1.0 + 0.06 * k))]  # noqa: E731
        t_vent = [F(tilt=-4, moves=swell(1) + back(-10), coeur=1), F(tilt=-8, moves=swell(2) + back(-20), coeur=1),
                  F(tilt=-10, moves=swell(3) + back(-30), coeur=2), F(dx=tremble(3, 4), tilt=-10, moves=swell(3) + back(-30), coeur=2)]
        a_vent = [F(tilt=6, moves=swell(-1) + back(10), coeur=2, add=souffle(0)), F(tilt=8, moves=swell(-1) + back(14), coeur=2, add=souffle(1)),
                  F(tilt=5, moves=back(6), coeur=1, add=souffle(2))]
        # The call: the sabre raised to the sky.
        t_appel = [F(moves=sabre(5) + arm(-25), coeur=1), F(moves=sabre(15) + arm(-45), coeur=1), F(moves=sabre(25) + arm(-60), coeur=2),
                   F(dx=tremble(3, 4), moves=sabre(25) + arm(-60), coeur=2)]
        a_appel = [F(moves=sabre(25) + arm(-60), coeur=2, add=anneaux(0)), F(moves=sabre(25) + arm(-60), coeur=2, add=anneaux(1)),
                   F(moves=sabre(20) + arm(-52), coeur=1, add=anneaux(2))]
        hurt = [F(dx=-3, coeur="h", tilt=-6, moves=arm(10), add=miettes(PALE, [(26, 30), (96, 70)])), F(dx=-1, tilt=-2)]
        dull = {"tête": "#2a8a88", "barbe": "#9ff2e0", "habit": "#1e2230", "basque": "#1e2230", "traîne": "#174a56",
                "épaulette": "#7a5626", "oeil": "#174a56"}
        hat = [(("bicorne",), chain(turn((56, 16), -25), move(-6, 30)))]
        fade = lambda k: [(tuple(m.label for m in self.MARKS if not m.label.startswith("bicorne")), scale((57, 110), 1.0 - 0.1 * k, 1.0 - 0.06 * k))]  # noqa: E731
        death = [F(dx=-3, coeur="h", cols=dull), F(coeur=-1, cols=dull, tilt=-6, moves=fade(1)),
                 F(coeur=-2, cols=dull, tilt=-10, moves=fade(2), keep={"*": 0.8}),
                 F(coeur=-2, cols=dull, tilt=-12, moves=fade(3) + hat, keep={"*": 0.55}),
                 F(coeur=-2, cols=dull, tilt=-14, moves=fade(4) + hat, keep={"*": 0.3}),
                 self.vide(brume(PALE, [(44, 98), (56, 92), (68, 100), (52, 80)]) + brume(MIST, [(60, 70)])
                           + [Pm("#1e2230", [(40, 112), (48, 104), (58, 102), (68, 106), (72, 112)], "bicorne")])]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=8),
            clip("telegraph_sabre", t_sabre, durations=[0.14, 0.18, 0.2, 0.24]),
            clip("sabre", a_sabre, durations=[0.08, 0.14, 0.2]),
            clip("telegraph_bordee", t_bordee, durations=[0.14, 0.18, 0.2, 0.24]),
            clip("bordee", a_bordee, durations=[0.1, 0.14, 0.2]),
            clip("telegraph_vent", t_vent, durations=[0.16, 0.2, 0.22, 0.26]),
            clip("vent", a_vent, durations=[0.16, 0.2, 0.2], loop=True),
            clip("telegraph_appel", t_appel, durations=[0.14, 0.18, 0.2, 0.26]),
            clip("appel", a_appel, durations=[0.16, 0.2, 0.24]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.12, 0.14, 0.16, 0.2, 0.24, 0.4]),
        ]


emit(AmiralFantome, __name__)
