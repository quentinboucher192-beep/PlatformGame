"""Outremonde, les Galeries de poussière: La Pholque (48x28, box 18x14), a daddy-long-legs spider of the galleries: a small pale
head with its dark saddle and its cluster of black eyes, a long soft abdomen of dust-grey silk with darker chevrons, the lavender
heart shining through it, and eight immense legs as fine as hairs (drawn bare, one pixel), their knees high above the body. It
throws a sticky thread from afar (« fil ») and leaps on Nova front legs first (« jetée »). Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

BODY = """
E #9c8c78 9,11 22,19 [abdomen]
E #c4b49a 9,11 21,17 [abdomen : dos]
E #e6dccb 11,12 15,13 [abdomen : reflet]
T1 #7a6c5c 11,16 12,15 13,16 [abdomen : chevron]
T1 #7a6c5c 18,16 19,15 20,16 [abdomen : chevron]
T1 #ddd6ca 9,16 8,17 [filière]
E #34345a 14,13 17,16 [logement du coeur]
E #c8d0ff 15,14 16,15 [coeur]
E #eef0ff 15,14 15,14 [point blanc]
E #9c8c78 22,15 28,19 [tête]
E #c4b49a 22,15 27,17 [tête : dos]
E #e6dccb 23,15 24,15 [tête : reflet]
T1 #7a6c5c 24,17 25,16 [tête : selle]
E #1a1820 26,15 27,16 [oeil]
E #eef0ff 27,15 27,15 [oeil : reflet]
T1 #9c8c78 28,18 30,19 [palpe]
"""

HIP = (24, 18)
# each leg: (knee, foot), the hip at HIP (+ a small offset so the eight do not start from one pixel)
NEAR = [((32, 5), (41, 27)), ((28, 7), (34, 27)), ((18, 7), (15, 27)), ((11, 6), (5, 27))]
FAR = [((35, 8), (42, 26)), ((30, 9), (38, 26)), ((16, 9), (11, 26)), ((8, 8), (2, 26))]
OFFS = [(2, -1), (1, 0), (-1, 0), (-2, -1)]


def jambes(near, far, body=(0, 0), tip=(0, 0)):
    """The eight legs, bare lines of one pixel: far ones darker. `body` moves the hips (the body's bob), `tip` the foot of each
    front leg (the raised legs of the threat)."""
    back, front = [], []
    for k, ((kn, ft), (kf, ff), (ox, oy)) in enumerate(zip(near, far, OFFS)):
        hx, hy = HIP[0] + ox + body[0], HIP[1] + oy + body[1]
        tag = "avant" if k < 2 else "arrière"
        back.append(Tm(1, "#7a6c5c", [(hx, hy), kf, ff], "patte loin : " + tag, bare=True))
        front.append(Tm(1, "#c4b49a", [(hx, hy), kn, ft], "patte : " + tag, bare=True))
        front.append(Px("#e6dccb", kn, "genou", bare=True))
    return back, front


def dessin(near=NEAR, far=FAR, body=(0, 0)):
    back, front = jambes(near, far, body)
    core = [m.copy(pts=[(x + body[0], y + body[1]) for x, y in m.pts]) for m in lis(BODY)]
    return back + [m for m in front if m.label != "genou"] + core + [m for m in front if m.label == "genou"]


def pose(lift=0.0, reach=0.0, spread=0.0, curl=0.0, drop=0.0):
    """Leg positions: `lift` raises the two front pairs (knees and feet up and forward), `reach` throws them forward, `spread` moves
    all the feet (the walk: + near / - far), `curl` folds every leg toward the body (death), `drop` lowers the knees."""
    def one(legs, sgn):
        out = []
        for k, (kn, ft) in enumerate(legs):
            kn, ft = list(kn), list(ft)
            if k < 2:
                ft[0] += 3 * reach
                ft[1] -= (14 - 3 * k) * lift
                kn[0] += 2 * reach
                kn[1] -= 2 * lift
            s = sgn * spread * (1 if k % 2 == 0 else -1)
            ft[0] += 2 * s
            kn[0] += s
            if drop:
                kn[1] += drop
            if curl:
                cx, cy = HIP[0], HIP[1] - 2
                kn = [kn[0] + (cx - kn[0]) * 0.6 * curl, kn[1] + (cy - kn[1]) * 0.3 * curl]
                ft = [ft[0] + (cx - ft[0]) * 0.8 * curl, ft[1] + (cy - 6 - ft[1]) * 0.85 * curl]
            out.append((tuple(kn), tuple(ft)))
        return out
    return one(NEAR, 1), one(FAR, -1)


class Pholque(Bete):
    ID = "pholque"
    REGION = "galeries"
    W, H = 48, 28
    SHIFT = (2, 0)                         # room for the front legs thrown forward
    BOX = (15, 14, 33, 28)                 # x 15..33, y 14..28: pivot [24, 28]
    MARKS = dessin()
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def p(self, body=(0, 0), **kw):
        near, far = pose(**{k: kw.pop(k) for k in ("lift", "reach", "spread", "curl", "drop") if k in kw})
        return self.f(marks=dessin(near, far, body), **kw)

    def rangees(self):
        P = self.p
        idle = [P(), P(body=(0, 1)), P(body=(0, 2), coeur=1), P(body=(0, 1)), P(), P(body=(0, -1))]
        walk = [P(spread=s, body=(0, b)) for s, b in ((1, 0), (0.5, 1), (0, 0), (-0.5, 0), (-1, 1), (0, 0))]
        tele = [P(body=(-1, 1), lift=0.3, coeur=1), P(body=(-2, 2), lift=0.6, coeur=1), P(body=(-3, 3), lift=1.0, coeur=2),
                P(dx=tremble(3, 4), body=(-3, 3), lift=1.0, coeur=2)]
        fil = lambda n: [Tm(1, "#f6f2ea", [(30, 16), (30 + 4 * n, 16 - n)], "fil", bare=True)]  # noqa: E731
        attack = [P(body=(2, -1), lift=0.5, reach=1.0, coeur=2, add=fil(3)), P(body=(2, 0), lift=0.2, reach=1.0, coeur=1, add=fil(2)),
                  P(body=(1, 0), reach=0.5), P()]
        hurt = [P(dx=-2, body=(0, 2), coeur="h", lift=0.3, add=miettes("#e6dccb", [(12, 9), (16, 7)])), P(dx=-1, body=(0, 1))]
        dull = {"abdomen": "#7a6c5c", "abdomen : dos": "#9c8c78", "abdomen : reflet": "#c4b49a", "tête": "#7a6c5c", "tête : dos": "#9c8c78", "tête : reflet": "#c4b49a",
                "patte": "#9c8c78", "oeil": "#5a5c8c"}
        death = [P(dx=-1, coeur="h", body=(0, 2), curl=0.2), P(coeur=-1, cols=dull, body=(0, 4), curl=0.5),
                 P(coeur=-2, cols=dull, body=(0, 7), curl=0.9, drop=2), P(coeur=-2, cols=dull, body=(0, 7), curl=1.0, drop=2, keep={"*": 0.45}),
                 self.vide(poussiere("#9c8c78", [(14, 27), (21, 27), (28, 27)]) + poussiere("#e6dccb", [(18, 26), (25, 27)]))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.12, 0.16]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Pholque, __name__)
