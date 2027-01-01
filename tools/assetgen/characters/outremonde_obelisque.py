"""Outremonde, les Sables creux (champion): L'Obélisque (168x112, box 40x84), a standing stone of sandstone that walks: a tall
shaft under a pyramidal tip, its front lit and its right side in shadow, weathered strata and cracks, a column of carved runes
that glow with the sun (dim embers at rest, white gold when it calls the sun), two rune slits for eyes under the tip (toward
Nova), an amber heart set in the middle of the shaft. Two blocks of its plinth are its feet: they step in turn. It kicks with
its front block, rocks back and topples forward full length on Nova (the frame is wide for it: the fallen stone lies on the
ground before it), raises a ray of sun from its tip, and dies split down its length, falling into blocks. Drawn by the kit
om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
P #8a4a28 38,97 55,97 55,108 38,108 [socle arrière : bloc]
T1 #c9783c 39,97 54,97 [socle arrière : dessus]
T1 #4a2418 39,107 54,107 [socle arrière : ombre]
P #c9783c 56,97 74,97 74,108 56,108 [socle avant : bloc]
P #8a4a28 70,97 74,97 74,108 70,108 [socle avant : flanc]
T1 #eaa85e 57,97 69,97 [socle avant : dessus]
T1 #d98f4c 57,98 57,106 [socle avant : arête]
T1 #4a2418 61,100 62,104 [socle avant : fissure]
P #c9783c 41,96 44,40 63,40 66,96 [fût : face]
P #8a4a28 66,96 63,40 67,42 71,96 [fût : flanc]
P #d98f4c 41,96 44,40 48,40 46,96 [fût : lumière]
T1 #eaa85e 44,42 42,94 [fût : arête]
T1 #4a2418 70,44 71,95 [fût : ombre]
T1 #8a4a28 46,52 52,53 58,52 62,53 [strate : haute]
T1 #8a4a28 43,82 50,81 56,82 65,81 [strate : basse]
T1 #a34a0e 68,56 69,62 [strate : flanc]
P #8a4a28 40,92 72,92 72,97 40,97 [fût : socle]
T1 #d98f4c 41,92 66,92 [fût : moulure]
T1 #4a2418 41,96 71,96 [fût : joint]
P #d98f4c 44,40 63,40 56,24 [pyramide : face]
P #8a4a28 63,40 67,42 56,24 [pyramide : flanc]
T1 #eaa85e 45,39 55,25 [pyramide : arête]
T1 #8a4a28 44,40 66,41 [pyramide : joint]
T1 #4a2418 45,72 47,75 46,79 48,84 [fissure : gauche]
T1 #4a2418 62,44 60,47 61,50 [fissure : haute]
P #4a2418 41,60 43,59 43,63 41,64 [fissure : écorne]
P #4a2418 51,44 56,43 56,46 52,47 [creux : oeil proche]
P #4a2418 58,43 63,43 62,46 58,46 [creux : oeil loin]
T1 #ff8a3a 53,45 55,44 [rune : oeil proche]
T1 #ff8a3a 59,44 61,44 [rune : oeil loin]
T3 #4a2418 55,48 59,52 55,56 51,52 55,48 [creux : losange]
T1 #ff8a3a 55,48 59,52 55,56 51,52 55,48 [rune : losange]
T3 #4a2418 50,59 60,59 [creux : barre]
T1 #ff8a3a 50,59 60,59 [rune : barre]
T3 #4a2418 51,77 54,80 56,77 58,80 60,77 [creux : zigzag]
T1 #ff8a3a 51,77 54,80 56,77 58,80 60,77 [rune : zigzag]
T3 #4a2418 55,90 55,87 52,84 [creux : fourche]
T3 #4a2418 55,87 58,84 [creux : fourche droite]
T1 #ff8a3a 55,90 55,87 52,84 [rune : fourche]
T1 #ff8a3a 55,87 58,84 [rune : fourche droite]
E #5a2208 51,63 61,73 [logement du coeur]
E #f7b548 53,65 59,71 [coeur]
E #fff0c0 54,66 55,67 [point blanc]
"""

PIVOT = (56, 108)
TIP = (56, 24)
HEARTC = (56.5, 68.5)
BACK_FOOT = ("socle arrière",)
FRONT_FOOT = ("socle avant",)
FEET = BACK_FOOT + FRONT_FOOT
BODY = ("fût", "strate", "pyramide", "fissure", "creux", "rune") + HEART
RUNES = ("rune : oeil proche", "rune : oeil loin", "rune : losange", "rune : barre", "rune : zigzag", "rune : fourche", "rune : fourche droite")
DIM, WARM, GOLD, WHITE = "#ff8a3a", "#ffb347", "#ffe08a", "#fff8e0"
DUST = "#d98f4c"


def runes(col, upto=None):
    """The colours of the runes: all of them `col`, or (upto=k) only the k lowest, the others left dim."""
    order = ["rune : fourche", "rune : fourche droite", "rune : zigzag", "rune : barre", "rune : losange", "rune : oeil proche", "rune : oeil loin"]
    lit = order if upto is None else order[:upto]
    return {r: col for r in lit}


def rayon(k, top=3):
    """The ray of sun rising from the tip, `k` of its width (0..1)."""
    w = 2 + 5 * k
    return [Pm(GOLD, [(TIP[0] - 2, TIP[1] + 1), (TIP[0] + 3, TIP[1] + 1), (TIP[0] + 1 + w, top), (TIP[0] - w, top)], "rayon"),
            Pm(WHITE, [(TIP[0] - 0.5, TIP[1]), (TIP[0] + 1.5, TIP[1]), (TIP[0] + 0.5 + w * 0.4, top), (TIP[0] + 0.5 - w * 0.4, top)], "rayon : coeur")]


def halo(r, col=GOLD):
    return Tm(1, col, [(TIP[0] + 0.5 + r * math.cos(TAU * i / 14), TIP[1] + 2 + r * math.sin(TAU * i / 14)) for i in range(15)], "halo")


def bloc(x, y, w, h, col="#c9783c", rune=False, label="bloc"):
    """A block of the broken stone lying on the ground, its foot at y: a lit top, a shadowed side, maybe a dead rune on it."""
    dark = {"#c9783c": "#8a4a28", "#d98f4c": "#8a4a28", "#8a4a28": "#4a2418"}[col]
    top = {"#c9783c": "#eaa85e", "#d98f4c": "#eaa85e", "#8a4a28": "#c9783c"}[col]
    out = [Pm(col, [(x, y), (x, y - h), (x + w, y - h), (x + w, y)], label),
           Pm(dark, [(x + w - 2, y - h), (x + w, y - h), (x + w, y), (x + w - 2, y)], label + " : flanc"),
           Tm(1, top, [(x + 1, y - h), (x + w - 3, y - h)], label + " : dessus")]
    if rune:
        out.append(Tm(1, "#a34a0e", [(x + 2, y - h + 3), (x + 4, y - 2), (x + 6, y - h + 3)], label + " : rune"))
    return out


def poussiere(x, y=107, r=4):
    return Em(DUST, x - r, y - r // 2 - 1, x + r, y, "poussière")


class Obelisque(Bete):
    ID = "obelisque"
    REGION = "sables"
    W, H = 168, 112
    BOX = (36, 24, 76, 108)                # x 36..76, y 24..108: pivot [56, 108]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        foot = lambda sel, dx, dy: [(sel, move(dx, dy))]  # noqa: E731
        lean = lambda deg, c=(56, 97): [(BODY, turn(c, deg))]  # noqa: E731
        pulse = [DIM, WARM, GOLD, GOLD, WARM, DIM]
        idle = [F(cols=runes(c), coeur=1 if i == 3 else 0, dy=1 if i in (2, 3) else 0) for i, c in enumerate(pulse)]
        # the walk: the front block steps (lifted), the back block follows; the shaft rocks on them
        walk = []
        for i in range(6):
            fx, bx = -3 * math.cos(TAU * i / 6), 3 * math.cos(TAU * i / 6)
            fy, by = (-3 if i == 1 else -2 if i == 2 else 0), (-3 if i == 4 else -2 if i == 5 else 0)
            walk.append(F(moves=foot(FRONT_FOOT, round(fx), fy) + foot(BACK_FOOT, round(bx), by) + lean(-1 if i in (1, 2) else 1 if i in (4, 5) else 0),
                          cols=runes(WARM if i in (0, 3) else DIM), dy=-1 if i in (1, 4) else 0))
        # the kick of the plinth: the front block drawn back and up, then driven forward
        tele = [F(moves=foot(FRONT_FOOT, -3, -2) + lean(-2), cols=runes(WARM)),
                F(moves=foot(FRONT_FOOT, -5, -5) + lean(-3), coeur=1, cols=runes(GOLD)),
                F(moves=foot(FRONT_FOOT, -6, -6) + lean(-4), coeur=2, cols=runes(GOLD)),
                F(dx=-1, moves=foot(FRONT_FOOT, -6, -6) + lean(-4), coeur=2, cols=runes(WHITE))]
        attack = [F(moves=foot(FRONT_FOOT, 6, -1) + lean(2), coeur=1, cols=runes(WHITE), add=[Tm(1, WHITE, [(80, 98), (84, 102), (81, 106)], "traînée")]),
                  F(dx=1, moves=foot(FRONT_FOOT, 9, 0) + lean(3), coeur=1, cols=runes(GOLD), add=[poussiere(86), poussiere(78, r=3)]),
                  F(moves=foot(FRONT_FOOT, 6, 0) + lean(1), cols=runes(WARM), add=[poussiere(90, r=5)]),
                  F(moves=foot(FRONT_FOOT, 2, 0), cols=runes(DIM)), F()]
        # the topple: it rocks back on its back block, then falls forward round its front corner, full length on the ground
        back = (38, 108)
        front = (74, 108)
        tb = [F(tilt=-4, center=back, cols=runes(WARM)), F(tilt=-8, center=back, coeur=1, cols=runes(GOLD)),
              F(tilt=-11, center=back, coeur=2, cols=runes(GOLD), add=[poussiere(76, r=3)]),
              F(tilt=-12, center=back, dx=-1, coeur=2, cols=runes(WHITE), add=[poussiere(78, r=3)])]
        dust = lambda k: [poussiere(84 + 20 * i, 107, 3 + k) for i in range(4)] + sable([(90, 96 - 2 * k), (112, 94 - 3 * k), (136, 95 - 2 * k), (150, 98 - k)])  # noqa: E731
        bascule = [F(tilt=25, center=front, coeur=2, cols=runes(WHITE)),
                   F(tilt=60, center=front, coeur=1, cols=runes(GOLD), add=[Tm(1, WHITE, [(132, 40), (150, 62), (158, 84)], "traînée")]),
                   F(tilt=90, center=front, coeur=1, cols=runes(GOLD), add=dust(1)),
                   F(tilt=90, center=front, dy=1, cols=runes(WARM), add=dust(3)),
                   F(tilt=88, center=front, cols=runes(DIM), add=dust(2)),
                   F(tilt=55, center=front, cols=runes(DIM)), F(tilt=20, center=front, cols=runes(DIM)), F(tilt=4, center=front)]
        # the sun: the runes light from the bottom up, the tip kindles, a ray rises
        ts = [F(cols=runes(GOLD, 2), coeur=1), F(cols=runes(GOLD, 4), coeur=1, add=[halo(3, WARM)]),
              F(cols=runes(WHITE, 5), coeur=2, add=[halo(4)]), F(dy=-1, cols=runes(WHITE), coeur=2, add=[halo(5, WHITE)])]
        soleil = [F(dy=-1, cols=runes(WHITE), coeur=2, add=rayon(0.4) + [halo(6, WHITE)]),
                  F(dy=-1, cols=runes(WHITE), coeur=2, add=rayon(1.0) + [halo(7)]),
                  F(cols=runes(GOLD), coeur=1, add=rayon(0.7) + [halo(8, WARM)]),
                  F(cols=runes(WARM), coeur=1, add=rayon(0.25, top=14))]
        recover = [F(dy=1, moves=lean(2), cols=runes(WARM), coeur=1), F(dy=2, moves=lean(3) + foot(FRONT_FOOT, 0, -1)), F(dy=1, moves=lean(1))]
        ring = lambda r, col=GOLD: Tm(1, col, [(HEARTC[0] + r * math.cos(TAU * i / 18), HEARTC[1] + r * math.sin(TAU * i / 18)) for i in range(19)], "anneau")  # noqa: E731
        roar = [F(cols=runes(WARM)), F(moves=lean(-3), cols=runes(GOLD), coeur=1), F(dx=1, moves=lean(-4), cols=runes(WHITE), coeur=2, add=[ring(12)]),
                F(dx=-1, moves=lean(-4), cols=runes(WHITE), coeur=2, add=[ring(18, WARM)]),
                F(dx=1, moves=lean(-2), cols=runes(GOLD), coeur=1, add=[ring(22, WHITE)]), F(cols=runes(WARM))]
        dull = {"coeur": "#e08a1e"}
        hurt = [F(dx=-2, coeur="h", cols=dict(dull, **runes(WHITE)), add=sable([(36, 40), (78, 52), (34, 70), (80, 30)], "#c9783c")),
                F(dx=-1, cols=runes(WARM))]
        # the death: a crack runs down its length, the runes go out, the two halves part and fall, then the blocks lie
        dead = {"rune": "#a34a0e"}
        crack = fente([(56, 25), (54, 40), (57, 52), (55, 64), (57, 80), (55, 96), (56, 108)], "#1f1220")
        half = lambda deg_l, deg_r, drop=0: [Moitie((56, 0), (56, 112), -deg_l, -1, about=(40, 108), dy=drop),  # noqa: E731
                                             Moitie((56, 0), (56, 112), deg_r, 1, about=(72, 108), dy=drop)]
        rubble = (bloc(24, 108, 14, 9, "#8a4a28") + bloc(38, 108, 18, 11, "#c9783c", True, "bloc b") + bloc(57, 108, 17, 12, "#d98f4c", False, "bloc c")
                  + bloc(76, 108, 15, 8, "#c9783c", True, "bloc d") + bloc(92, 108, 10, 6, "#8a4a28", False, "bloc e")
                  + bloc(46, 97, 12, 8, "#d98f4c", False, "bloc f") + bloc(64, 96, 9, 7, "#c9783c", True, "bloc g"))
        death = [F(dx=-2, coeur="h", cols=dict(dull, **runes(WHITE))),
                 F(coeur=-1, cols=dead, add=[crack]),
                 F(coeur=-1, cols=dead, add=[crack], cut=half(4, 4)),
                 F(coeur=-2, cols=dead, cut=half(18, 16, 2), add=[poussiere(40), poussiere(74)]),
                 F(coeur=-2, cols=dead, cut=half(32, 34, 5), add=[poussiere(30, r=5), poussiere(86, r=5)]),
                 self.vide(rubble + [poussiere(20, r=5), poussiere(100, r=5)] + sable([(34, 84), (70, 80), (88, 88)])),
                 self.vide(rubble),
                 self.f(marks=rubble, keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=7, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.13, 0.15]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_bascule", tb, durations=[0.14, 0.16, 0.16, 0.17]),
            clip("bascule", bascule, durations=[0.06, 0.06, 0.08, 0.14, 0.16, 0.14, 0.12, 0.1], events=[(2, "hit")]),
            clip("telegraph_soleil", ts, durations=[0.14, 0.16, 0.16, 0.17]),
            clip("soleil", soleil, durations=[0.06, 0.12, 0.14, 0.16], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.16, 0.18, 0.2]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.12, 0.14, 0.2, 0.3, 0.3]),
        ]


emit(Obelisque, __name__)
