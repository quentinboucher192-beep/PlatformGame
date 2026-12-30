"""Outremonde, le Cœur de l'Outremonde: Le Cœur lui-même (112x108, box 72x84), the guardian of the last region and the end of the
hidden world. A great heart of the stone of flesh, two lobes on top and a point below, standing on eight braided roots — one of
each thread Nova found (gold, blue, turquoise, green, coral, sun, violet, white) — spread on the ground like the legs of a table;
two braids ring it; four frayed aortas rise from its top and bristle up at every announce; in its middle, in a deep chamber, the
orchid heart that beats twice.
Hit parts (`cv.tag` from each mark's label, tools/assetgen/hitparts.py, profile « rig »): corps, cœur, lobes, aortes, racines;
what is drawn as an effect (the waves of a beat, the ring of the pulse, the beads, the threads thrown) is no part.

    python3 tools/assetgen/characters/outremonde_coeur_lui_meme.py              x1: assets/sprites/enemies/coeur_lui_meme.png
                                                                                and assets/animations/coeur_lui_meme.json
    python3 tools/assetgen/characters/outremonde_coeur_lui_meme.py --scale 4 --out DIR    the x4, never under assets/
"""
import math

from om_kit_coeur import *  # noqa: F401,F403

DESSIN = """
P #4a3058 26,40 86,40 74,76 56,96 38,76 [corps]
E #6e4e80 24,16 60,54 [lobe : gauche]
E #6e4e80 52,14 88,52 [lobe : droit]
E #9a7aa8 30,20 42,30 [lobe : reflet gauche]
E #9a7aa8 60,18 70,26 [lobe : reflet droit]
T3 #ac5c88 56,26 56,92 [corps : couture]
P #74365e 40,78 72,78 56,94 [corps : pointe]
E #1a1024 42,44 70,72 [logement du coeur]
E #e070ff 46,48 66,68 [coeur]
E #fbe8ff 50,51 53,54 [point blanc]
"""

PIVOT = (56, 107)
BEAT_AT = (56, 92)
ROOT_TOP = (56, 84)
ROOT_FEET = [16, 28, 40, 50, 62, 72, 84, 96]
AORTAS = [("aorte : or", (40, 22), (34, 11), (30, 7)), ("aorte : bleu", (50, 17), (48, 9), (50, 6)),
          ("aorte : vert", (63, 16), (66, 9), (64, 6)), ("aorte : corail", (74, 21), (80, 12), (84, 8))]


def racines(spread=0.0, lift=()):
    """The eight braided roots, each from under the heart to its foot on the ground; `spread` pushes the feet out (pixels),
    `lift` the indices of the feet raised (a step)."""
    out = []
    for k, (name, x) in enumerate(zip(ORDER, ROOT_FEET)):
        fx = x + spread * (x - 56) / 40.0
        fy = 107 - (4 if k in lift else 0)
        mid = ((ROOT_TOP[0] + fx) / 2.0, 96 - abs(fx - 56) * 0.1)
        out.append(Tm(3, "#2e1c3a", [ROOT_TOP, (round(mid[0]), round(mid[1])), (round(fx), fy)], "racine : " + name))
        out.append(Tm(1, THREADS[name], [ROOT_TOP, (round(mid[0]), round(mid[1])), (round(fx), fy)], "racine : fil " + name))
    return out


def aortes(k=0.0):
    """The four frayed aortas, lying (k 0) to erect (k 1)."""
    out = []
    for label, a, b, c in AORTAS:
        lie = (a[0] + (b[0] - a[0]) * 0.6, a[1] + 6)
        tip = mix([lie], [c], k)[0]
        mid = mix([((a[0] + lie[0]) / 2, a[1] + 2)], [b], k)[0]
        pts = [a, (round(mid[0]), round(mid[1])), (round(tip[0]), round(tip[1]))]
        out.append(Tm(3, "#2e1c3a", pts, label))
        out.append(Tm(1, THREADS[label.split(" : ")[1]], pts, label + " fil"))
    return out


def ondes(k):
    """The waves of a beat, running out along the ground on both sides."""
    out = []
    for side in (1, -1):
        x = 56 + side * (34 + 9 * k)
        out.append(Tm(2, "#dc94b4", [(x, 107), (x + 2 * side, 102), (x + 4 * side, 107)], "onde", bare=True))
    return out


def anneau(r):
    pts = [(round(56 + r * math.cos(math.radians(a))), round(58 + r * 0.85 * math.sin(math.radians(a)))) for a in range(-60, 241, 15)]
    return [Tm(2, "#f4d0de", pts, "onde", bare=True)]


def perles(r, a0):
    out = []
    for k, name in enumerate(ORDER):
        a = math.radians(a0 + 45 * k)
        x, y = 56 + r * math.cos(a), 54 + r * 0.6 * math.sin(a)
        out.append(Em(THREADS[name], round(x) - 2, round(y) - 2, round(x) + 2, round(y) + 2, "perle : " + name))
    return out


def jets(n):
    return [Tm(1, THREADS[ORDER[(2 * i) % 8]], [(76, 44 + 6 * i), (84 + 4 * n, 40 + 8 * i)], "jet", bare=True) for i in range(3)]


class CoeurLuiMeme(Gardien):
    ID = "coeur_lui_meme"
    REGION = "coeur"
    W, H = 112, 108
    BOX = (20, 23, 92, 107)                  # x 20..92, y 23..107: pivot [56, 107]
    MARKS = lis(DESSIN)
    COEUR = HEART_LABELS
    PARTS = {"onde": None, "perle": None, "jet": None, "poussière": None, "fil": None, "goutte": None,
             "logement du coeur": "cœur", "coeur": "cœur", "point blanc": "cœur",
             "lobe": "lobes", "aorte": "aortes", "racine": "racines", "tresse": "corps", "corps": "corps"}
    CENTER = (56, 80)

    def frame(self, k=0.0, s=1.0, spread=0.0, lift=(), coeur=0, add=(), dx=0, dy=0, tilt=0.0, cols=None, keep=None, body_dy=0):
        moves = [(("corps", "lobe", "logement du coeur", "coeur", "point blanc", "tresse", "aorte"),
                  chain(scale(BEAT_AT, s, 2.0 - s), move(0, body_dy)))]
        marks = (racines(spread, lift) + self.MARKS + fils((28, 42), (84, 42), ORDER[:4], w=2, waves=4, amp=2)
                 + fils((38, 76), (74, 76), ORDER[4:], w=2, waves=3, amp=2) + aortes(k))
        return self.f(marks=marks, moves=moves, coeur=coeur, add=list(add), dx=dx, dy=dy, tilt=tilt, cols=cols, keep=keep)

    def rangees(self):
        F = self.frame
        idle = [F(s=battement(i), coeur=1 if i == 1 else 0) for i in range(6)]
        walk = [F(lift=lift, dy=d) for lift, d in (((0, 2, 4, 6), 0), ((0, 2, 4, 6), -1), ((), 0), ((1, 3, 5, 7), 0), ((1, 3, 5, 7), -1), ((), 0))]

        def tele(n=4, body=0):
            return [F(k=min(1.0, 0.35 * (i + 1)), coeur=1 if i < 2 else 2, s=1.0 + 0.02 * i, body_dy=-body * i,
                      dx=tremble(i, n) if i == n - 1 else 0) for i in range(n)]
        battement_ = [F(k=1, coeur=2, s=0.9, body_dy=3, add=ondes(0)), F(k=1, coeur=1, s=1.06, add=ondes(1)),
                      F(k=1, coeur=2, s=0.9, body_dy=3, add=ondes(0) + ondes(2)), F(k=0.6, coeur=1, s=1.0, add=ondes(3))]
        pouls = [F(k=1, coeur=2, s=1.08, add=anneau(30)), F(k=1, coeur=2, s=0.96, add=anneau(40)), F(k=0.6, coeur=1, add=anneau(48))]
        fils_ = [F(k=1, coeur=2, add=jets(0)), F(k=1, coeur=1, add=jets(1)), F(k=0.5, coeur=1, add=jets(2))]
        gouttes = [F(k=1, coeur=2, s=1.04, body_dy=-2, add=[Em(THREADS[ORDER[i]], 30 + 8 * i, 2, 31 + 8 * i, 4, "goutte") for i in range(7)]),
                   F(k=1, coeur=2, s=1.08, body_dy=-3), F(k=0.6, coeur=1, s=1.0)]
        appel = [F(k=1, coeur=2, spread=4), F(k=1, coeur=1, spread=8), F(k=0.5, coeur=1, spread=2)]
        ronde = [F(k=1, coeur=2 if i % 2 == 0 else 1, add=perles(36 + 3 * i, 20 * i)) for i in range(4)]
        echo = [F(k=1, coeur=2, keep={("corps", "lobe"): 0.8}), F(k=1, coeur=2, keep={("corps", "lobe"): 0.6}), F(k=0.5, coeur=1)]
        recover = [F(s=0.98), F(s=1.0)]
        hurt = [F(coeur="h", dx=-2, s=0.96), F(dx=-1)]
        dull = {"lobe": "#4a3058", "corps": "#2e1c3a"}
        death = [F(coeur="h", k=1, add=[fente([(56, 20), (56, 90)], "#1a1024")]), F(coeur=-1, k=0.6, cols=dull, s=0.96),
                 F(coeur=-2, k=0.2, cols=dull, s=0.9, spread=6, body_dy=3), F(coeur=-2, cols=dull, s=0.86, spread=12, body_dy=6),
                 F(coeur=-2, cols=dull, s=0.82, spread=18, body_dy=9, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, s=0.8, spread=22, body_dy=12, keep={"*": 0.3}),
                 self.vide(poussiere("#4a3058", [(30, 107), (48, 107), (64, 107), (80, 107)])
                           + [Tm(1, THREADS[n], [(14 + 11 * i, 106), (21 + 11 * i, 106)], "fil") for i, n in enumerate(ORDER)])]
        return [
            clip("idle", idle, durations=[0.3, 0.1, 0.14, 0.1, 0.3, 0.35]),
            clip("walk", walk, fps=7),
            clip("telegraph", tele()),
            clip("telegraph_battement", tele(4, 1), durations=[0.18, 0.2, 0.22, 0.2]),
            clip("battement", battement_, durations=[0.1, 0.2, 0.1, 0.3]),
            clip("telegraph_pouls", tele(), durations=[0.18, 0.2, 0.22, 0.25]),
            clip("pouls", pouls, durations=[0.15, 0.25, 0.3]),
            clip("telegraph_fils", tele(), durations=[0.15, 0.18, 0.2, 0.2]),
            clip("fils", fils_, durations=[0.1, 0.15, 0.25]),
            clip("telegraph_gouttes", tele(4, 1), durations=[0.2, 0.2, 0.22, 0.25]),
            clip("gouttes", gouttes, durations=[0.15, 0.25, 0.3]),
            clip("appel", appel, durations=[0.2, 0.25, 0.3]),
            clip("telegraph_ronde", tele(), durations=[0.18, 0.2, 0.2, 0.22]),
            clip("ronde", ronde, fps=10, loop=True),
            clip("echo", echo, durations=[0.2, 0.25, 0.3]),
            clip("recover", recover, durations=[0.3, 0.35]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.12, 0.14, 0.16, 0.18, 0.2, 0.24, 0.4]),
        ]


emit(CoeurLuiMeme, __name__)
