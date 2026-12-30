"""Outremonde, la Mer de nuages (2.240): the drawing of the Mère-Brume and of her brood, one jellyfish of mist at three sizes
(outremonde_mere_brume.py, outremonde_brumeline.py, outremonde_brumette.py). Not a creature (its name does not start with
outremonde_). The marks are those of a 96x100 frame, scaled by `k` and moved by (ox, oy): the same beast, smaller each time
she divides; the smallest keeps two eyes and her heart, fewer threads.
"""
from om_kit_nuages import *  # noqa: F401,F403

PALE, WHITE, LILAC, DEEP = "#dcd8f8", "#f4f2ff", "#b4b0ec", "#8a84d0"


def dessin(k, ox, oy, threads=5):
    """The marks: threads and drops behind, the bell, its dome and glint, the rim, the eyes, the heart of dawn."""
    def p(x, y):
        return "%d,%d" % (round(ox + k * x), round(oy + k * y))

    def e(x0, y0, x1, y1):
        return "%s %s" % (p(x0, y0), p(x1, y1))
    lines = []
    xs = [30, 40, 48, 56, 66][:threads] if threads == 5 else [34, 48, 62][:threads]
    for j, x in enumerate(xs):
        sway = 3 if j % 2 else -3
        col = DEEP if j in (0, len(xs) - 1) else LILAC
        lines.append("T%d %s %s %s %s %s [fil : %d]" % (2 if k > 0.5 else 1, col, p(x, 58), p(x + sway, 70), p(x - sway, 82), p(x, 94), j + 1))
    for j, x in enumerate(xs):
        lines.append("E %s %s [goutte : %d]" % (WHITE, e(x - 2, 92, x + 2, 96), j + 1))
    lines += [
        "E %s %s [cloche]" % (PALE, e(16, 12, 80, 64)),
        "E %s %s [cloche : dôme]" % (WHITE, e(24, 14, 72, 40)),
        "E %s %s [cloche : reflet]" % ("#fffbe0", e(32, 18, 44, 25)),
        "P %s %s %s %s %s %s %s %s %s %s %s [frange]" % (LILAC, p(16, 52), p(24, 62), p(32, 55), p(40, 64), p(48, 56), p(56, 64), p(64, 55),
                                                      p(72, 62), p(80, 52), p(48, 60)),
        "E %s %s [oeil : gauche]" % (EYE, e(35, 44, 39, 49)),
        "E %s %s [oeil : droit]" % (EYE, e(57, 44, 61, 49)),
        "E %s %s [logement du coeur]" % ("#6e2e56", e(42, 28, 54, 40)),
        "E %s %s [coeur]" % ("#f0a0c0", e(44, 30, 52, 38)),
        "E %s %s [point blanc]" % ("#ffe0ec", e(46, 32, 47, 33)),
    ]
    return "\n".join(lines)


BELL = ("cloche", "frange", "oeil", "logement du coeur", "coeur", "point blanc")
THREADS = ("fil", "goutte")


class Brume(Bete):
    """One size of the jellyfish: K (scale of the 96x100 drawing), its frame (W, H), BOX, the offset (OX, OY)."""
    REGION = "nuages"
    K, OX, OY, THREADS_N = 1.0, 0, 0, 5
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def __init__(self):
        self.MARKS = lis(dessin(self.K, self.OX, self.OY, self.THREADS_N))

    def pt(self, x, y):
        return (self.OX + self.K * x, self.OY + self.K * y)

    def rangees(self):
        F = self.f
        rim, top, bottom = self.pt(48, 58), self.pt(48, 12), self.pt(48, 96)
        u = max(1, round(3 * self.K))
        pulse = lambda sx, sy: [(BELL, scale(rim, sx, sy))]  # noqa: E731
        sway = lambda d: [(THREADS, along(rim, bottom, d * u * 0.6, 0, 1.5))]  # noqa: E731
        lift = lambda kk: [(THREADS, scale(rim, 1.0 + 0.1 * kk, 1.0 - 0.1 * kk))]  # noqa: E731
        idle = [F(moves=pulse(1, 1) + sway(0)), F(moves=pulse(1.03, 0.97) + sway(1), dy=1), F(moves=pulse(1.06, 0.94) + sway(2), dy=1),
                F(moves=pulse(1.03, 0.97) + sway(1)), F(moves=pulse(0.97, 1.04) + sway(-1), dy=-1), F(moves=pulse(0.94, 1.06) + sway(-2), dy=-1)]
        glide = [F(moves=pulse(1.08, 0.9) + sway(-1) + lift(1), dy=1), F(moves=pulse(0.94, 1.08) + sway(-2), dy=-1),
                 F(moves=pulse(0.9, 1.1) + sway(-3) + lift(-1), dy=-2), F(moves=pulse(1.0, 1.0) + sway(-2), dy=-1)]
        tele = [F(moves=pulse(1.06, 0.92) + lift(1), coeur=1), F(moves=pulse(1.1, 0.88) + lift(2), coeur=1),
                F(moves=pulse(1.14, 0.84) + lift(3), coeur=2), F(dx=tremble(3, 4), moves=pulse(1.14, 0.84) + lift(3), coeur=2)]
        drops = lambda pts: [Em(WHITE, round(x), round(y), round(x) + 1, round(y) + 1, "pluie") for x, y in pts]  # noqa: E731
        squeeze = pulse(0.88, 1.12) + lift(-2)
        attack = [F(moves=squeeze, coeur=2, add=drops([self.pt(30, 90), self.pt(50, 94), self.pt(68, 90)])),
                  F(moves=squeeze, coeur=1, dy=-1, add=drops([self.pt(34, 86), self.pt(46, 92), self.pt(60, 88)])),
                  F(moves=pulse(0.96, 1.04), coeur=1, dy=-1)]
        recover = [F(moves=pulse(1.04, 0.96) + sway(1)), F(moves=pulse(1.0, 1.0) + sway(0))]
        hurt = [F(dx=-2, coeur="h", moves=pulse(1.1, 0.88), add=miettes(PALE, [tuple(map(round, self.pt(10, 20))), tuple(map(round, self.pt(86, 30)))])),
                F(dx=-1, moves=pulse(1.03, 0.97))]
        dull = {"cloche": DEEP, "cloche : dôme": LILAC, "cloche : reflet": PALE, "frange": "#5e58a8", "fil": "#5e58a8", "goutte": LILAC}
        sag = lambda kk: [(BELL, scale(rim, 1.0 + 0.06 * kk, 1.0 - 0.1 * kk)), (THREADS, scale(rim, 1.0, 1.0 - 0.16 * kk))]  # noqa: E731
        dust = [tuple(map(round, self.pt(x, y))) for x, y in ((34, 80), (48, 84), (62, 80))]
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=sag(1), dy=2), F(coeur=-2, cols=dull, moves=sag(2), dy=4),
                 F(coeur=-2, cols=dull, moves=sag(3), dy=6, keep={THREADS: 0.4}),
                 F(coeur=-2, cols=dull, moves=sag(4), dy=8, keep={"*": 0.35}),
                 self.vide(poussiere(PALE, dust))]
        del top
        return [
            clip("idle", idle, fps=6),
            clip("move", glide, fps=6),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.2, 0.2]),
            clip("attack", attack, durations=[0.12, 0.16, 0.2], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.25, 0.35]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.18]),
        ]
