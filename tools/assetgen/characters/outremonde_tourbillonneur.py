"""Outremonde, les Lacs du dessous (2.248, the lords of the place): Le Tourbillonneur (112x88, box 48x48), a school of small silver cave
fish (nacre backs, water-grey bellies, pale glints on their heads) swirling on three tilted rings round a glowing core of nacre, an
abyss-blue heart in it. The fish behind the core are darker, those in front lighter; from frame to frame they run round the rings.
Its blows: the school tightens then lashes forward (« remous »); it spins faster and forms a funnel (« aspiration »); its rings open
into spiral arms and fling scales (« spirale »); it stretches into one long current (« courant »). Dying, the school scatters: a few
fish and scales are left on the ground. Drawn by om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
E #38364a 49,37 63,51 [noyau]
E #5b586f 50,38 62,50 [noyau : nacre sombre]
E #837f95 50,38 60,47 [noyau : nacre]
E #9690a2 51,39 56,43 [noyau : lumière]
T1 #a39fab 52,40 54,39 [noyau : reflet]
E #1c5a7e 53,42 59,48 [logement du coeur]
E #7fe8ff 54,43 58,47 [coeur]
E #e6fbff 55,44 55,44 [point blanc]
"""

C = (56.5, 44.5)
CORE = ("noyau",)
HEART = ("logement du coeur", "coeur", "point blanc")
RINGS = ((26, 22), (22, 19), (18, 16), (14, 13), (10, 9))   # (radius, number of fish)
TONES = {"back": ("#38364a", "#5b586f"), "mid": ("#5b586f", "#9690a2"), "front": ("#9690a2", "#e6fbff"), "near": ("#a39fab", "#e6fbff"),
         "water": ("#627f8c", "#87a0a9")}


def _noise(i, j):
    h = (i * 92821 + j * 68917 + 7) % 1000
    return h / 1000.0


def banc(phase=0.0, k=1.0, tilt=-12.0, lash=0.0, funnel=0.0, spiral=0.0, band=0.0, scatter=0.0, keep=1.0, streak=0.0, drop=0.0, c=C):
    """The school as (behind, in front) lists of marks. `phase` how far round the rings they have swum (0..1 is one fish's spacing);
    `k` the rings' size, `tilt` their lean (degrees); `lash` stretches the school toward Nova (pixels); `funnel` 0..1 stacks the rings
    into a cone below the core; `spiral` 0..1 opens them into arms; `band` 0..1 draws them out into a long current; `scatter` flings
    them apart, `keep` the share of fish still there, `streak` lengthens them (speed), `drop` lets the scattered ones sink."""
    back, front = [], []
    ca, sa = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))

    def pos(r, i, n, th):
        R = RINGS[r][0] * k * (1 - 0.12 * funnel * r) * (1 + scatter * (0.6 + _noise(r, i)))
        R *= 1 - spiral + spiral * (0.45 + ((th / TAU + r * 0.33) % 1.0) * 1.1)
        x, y = R * math.cos(th), 0.6 * R * math.sin(th)
        y += funnel * (r * 6 + 4) + drop * scatter * _noise(i, r) * 20
        x += lash * (1 + math.cos(th)) / 2 * (1 - 0.12 * r)
        if band:
            u = ((th / TAU + r * 0.37 + i * 0.013) % 1.0) - 0.5
            bx, by = u * 86, math.sin(u * 9 + phase * TAU * 0.25) * 5 + (r - 2) * 2.5 + 0.6 * R * math.sin(th) * 0.25
            x, y = x + (bx - x) * band, y + (by - y) * band
        return (c[0] + x * ca - y * sa, c[1] + x * sa + y * ca)

    for r, (rad, n) in enumerate(RINGS):
        for i in range(n):
            if _noise(i + 3, r + 5) > keep:
                continue
            th = TAU * (i + phase * (1 + 0.3 * r)) / n
            p, q = pos(r, i, n, th), pos(r, i, n, th + 0.05)
            dx, dy = q[0] - p[0], q[1] - p[1]
            ll = math.hypot(dx, dy) or 1.0
            ux, uy = dx / ll, dy / ll
            ln = 1.0 + streak
            jx, jy = (_noise(i, r + 11) - 0.5) * 3, (_noise(r + 13, i) - 0.5) * 3
            p = (p[0] + jx, p[1] + jy)
            nx, ny = -uy, ux
            at = lambda a, b: (p[0] + ux * a + nx * b, p[1] + uy * a + ny * b)  # noqa: E731
            fish = [at(1.8 + ln, 0), at(0.3, 1.3), at(-1.5 - ln * 0.6, 0.4), at(-3 - ln, 1.5), at(-2.4 - ln, 0), at(-3 - ln, -1.5),
                    at(-1.5 - ln * 0.6, -0.4), at(0.3, -1.3)]
            depth = math.sin(th) if not band else (0.5 if (i + r) % 2 else -0.5)
            kind = "water" if _noise(i + 17, r * 3 + 1) < 0.14 else "near" if depth > 0.7 else "front" if depth > 0.25 else "mid" if depth > -0.4 else "back"
            body, glint = TONES[kind]
            hx, hy = at(0.8 + ln, 0)
            marks = [Pm(body, fish, "poisson"), Px(glint, (math.floor(hx), math.floor(hy)), "poisson : reflet")]
            (front if depth > 0 else back).append(marks)
    return [m for ms in back for m in ms], [m for ms in front for m in ms]


def ecailles(r, n=10, turn_=0.0, c=C):
    """Scales flung out along two spiral arms, `r` how far."""
    out = []
    for j in range(n):
        a = TAU * (j / n) + turn_ + r / 30.0
        rr = r + (j % 3) * 4
        x, y = c[0] + rr * math.cos(a) * 1.3, c[1] + rr * 0.8 * math.sin(a)
        out += [Em("#a39fab", round(x), round(y), round(x) + 1, round(y), "écaille"), Px("#e6fbff", (round(x), round(y)), "écaille : reflet")]
    return out


class Tourbillonneur(Bete):
    ID = "tourbillonneur"
    REGION = "lacs"
    W, H = 112, 88
    BOX = (32, 20, 80, 68)  # x 32..80, y 20..68: pivot [56, 68]
    CENTER = (56, 44)
    MARKS = lis(DESSIN)
    COEUR = HEART

    def F(self, school=None, coeur=0, add=(), **kw):
        b, f = school if school is not None else banc()
        return self.f(under=b, add=list(f) + list(add), coeur=coeur, **kw)

    def rangees(self):
        F = self.F
        idle = [F(banc(i / 6.0, k=1 + 0.04 * math.sin(i)), dy=(0, -1, -1, 0, 1, 1)[i], coeur=1 if i == 3 else 0) for i in range(6)]
        move_ = [F(banc(i / 6.0 * 1.4, tilt=-24, lash=-8, streak=0.5), dy=(0, -1, 0, 1)[i % 4]) for i in range(6)]
        tele = [F(banc(0.2, k=0.9), coeur=1), F(banc(0.45, k=0.8), coeur=1), F(banc(0.75, k=0.7, streak=0.5), coeur=2),
                F(banc(1.0, k=0.68, streak=0.5), coeur=2, dx=-1)]
        attack = [F(banc(0.3, k=0.75, lash=26, streak=1.5), coeur=2, dx=2), F(banc(0.6, k=0.85, lash=16, streak=1), coeur=1, dx=1),
                  F(banc(0.9, k=0.95, lash=6)), F(banc(1.2))]
        ta = [F(banc(0.5, funnel=0.3, streak=1), coeur=1), F(banc(1.2, funnel=0.6, streak=2), coeur=1), F(banc(2.0, funnel=0.9, streak=3), coeur=2),
              F(banc(2.9, funnel=1.0, streak=3), coeur=2, dx=1)]
        asp = [F(banc(3.8, funnel=1.1, k=1.1, streak=3.5), coeur=2), F(banc(4.6, funnel=0.8, streak=2), coeur=1), F(banc(5.2, funnel=0.3, streak=1))]
        ts = [F(banc(0.3, spiral=0.3), coeur=1), F(banc(0.7, spiral=0.6, streak=0.5), coeur=1), F(banc(1.1, spiral=0.9, streak=1), coeur=2),
              F(banc(1.5, spiral=1.0, streak=1), coeur=2, dx=-1)]
        spirale = [F(banc(2.0, spiral=1.0, streak=1.5), coeur=2, add=ecailles(30)), F(banc(2.5, spiral=0.6, streak=1), coeur=1, add=ecailles(40, 8, 0.4)),
                   F(banc(3.0, spiral=0.2))]
        tc = [F(banc(0.3, band=0.25), coeur=1), F(banc(0.6, band=0.5, streak=0.5), coeur=1), F(banc(0.9, band=0.8, streak=1), coeur=2),
              F(banc(1.2, band=0.9, streak=1), coeur=2, dx=-1)]
        courant = [F(banc(1.5 + i * 0.25, band=1.0, streak=1.5), coeur=2 if i == 0 else 1) for i in range(4)]
        recover = [F(banc(0.2, k=1.15, scatter=0.15, tilt=0), dy=2, coeur=1), F(banc(0.4, k=1.1, scatter=0.1, tilt=-4), dy=3), F(banc(0.6, k=1.05, tilt=-8), dy=1)]
        roar = [F(banc(0.0, k=0.8)), F(banc(0.3, k=0.7, streak=1), coeur=1), F(banc(0.6, k=1.2, streak=1.5), coeur=2, add=ecailles(28, 12)),
                F(banc(0.9, k=1.3, streak=1.5), coeur=2, add=ecailles(36, 12, 0.3)), F(banc(1.2, k=1.1), coeur=1), F(banc(1.5))]
        hurt = [F(banc(0.2, scatter=0.25, tilt=4), dx=-3, coeur="h"), F(banc(0.4, scatter=0.1), dx=-1)]
        floor = 84
        left = lambda: [Tm(1, "#837f95", [(x, floor), (x + 3, floor - 1)], "poisson mort") for x in (34, 52, 71)] + \
            [Px("#e6fbff", (x + 3, floor - 1), "poisson mort") for x in (34, 52, 71)]  # noqa: E731
        death = [F(banc(0.3, scatter=0.2), coeur="h", dx=-2),
                 F(banc(0.5, scatter=0.5, keep=0.8, drop=0.5), coeur=-1),
                 F(banc(0.7, scatter=0.9, keep=0.55, drop=1.0), coeur=-1, dy=4, add=ecailles(34, 8)),
                 F(banc(0.9, scatter=0.95, keep=0.3, drop=1.5), coeur=-2, dy=10, keep={CORE: 0.7}),
                 F(banc(1.1, scatter=1.05, keep=0.12, drop=2.0), coeur=-2, dy=18, keep={CORE: 0.5}),
                 self.vide(left() + miettes("#a39fab", [(40, floor), (46, floor - 1), (61, floor), (66, floor - 1)])
                           + [eclat("#5b586f", (57, floor + 1), 0, 3), eclat("#1c5a7e", (62, floor + 1), 0.3)]),
                 self.vide(left() + [eclat("#5b586f", (57, floor + 1), 0, 3)])]
        return [
            clip("idle", idle, fps=10),
            clip("move", move_, fps=12),
            clip("telegraph", tele, durations=[0.12, 0.13, 0.15, 0.15]),
            clip("attack", attack, durations=[0.06, 0.07, 0.08, 0.09], events=[(0, "hit")]),
            clip("telegraph_aspiration", ta, durations=[0.16, 0.18, 0.19, 0.19]),
            clip("aspiration", asp, durations=[0.06, 0.07, 0.07], events=[(0, "fire")]),
            clip("telegraph_spirale", ts, durations=[0.14, 0.15, 0.17, 0.17]),
            clip("spirale", spirale, durations=[0.06, 0.07, 0.07], events=[(0, "fire")]),
            clip("telegraph_courant", tc, durations=[0.17, 0.19, 0.2, 0.21]),
            clip("courant", courant, durations=[0.5, 0.5, 0.5, 0.5], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.16, 0.2, 0.3]),
        ]


emit(Tourbillonneur, __name__)
