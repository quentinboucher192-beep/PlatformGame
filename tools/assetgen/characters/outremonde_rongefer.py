"""Outremonde, les Conduits (2.248, a lord of the place): Le Rongefer (140x60, box 64x28), a centipede as long as a pipe that gnaws
iron and spits it out as rust: nine rusted plates, a pair of thin legs under each, a head with two rasping mandibles and a gauge
eye, its heart a pilot light under the plate of its middle. It bites (the rust poisons), spits flakes, digs under the floor,
rolls into a ball of plates and rushes on its hundred legs. Drawn by the kit om_kit_conduits: its body is drawn again at each
step of its wave."""
from om_kit_conduits import *  # noqa: F401,F403

N = 9


def anneaux(ph=0.0, amp=1.5, x0=30, x1=102, y=44):
    return [(x0 + (x1 - x0) * i / (N - 1), y - amp * math.sin(ph + i * 0.9)) for i in range(N)]


def corps(ph=0.0, amp=1.5, jaw=0.0, rear=0.0, legs=0.0):
    pts = anneaux(ph, amp)
    out = []
    for i, (x, y) in enumerate(pts):  # the legs first, behind the plates
        k = 2.0 * math.sin(ph * 2 + i * 1.3) * (1 + legs)
        for s in (-1, 1):
            out.append(Tm(1, ROUILLE[3] if s < 0 else ROUILLE[2], [(x + 2 * s, y + 4), (x + 4 * s + k, y + 9), (x + 3 * s + k, y + 14)], "patte"))
    for i, (x, y) in enumerate(pts[:-1]):
        lift = rear * max(0, i - 5) * 1.5
        w = 6 + min(i, N - 2 - i)
        out += dome(x - w, y - 8 - lift, x + w, y + 6 - lift, ROUILLE if i % 2 else [ROUILLE[0], ROUILLE[1], ROUILLE[2], ROUILLE[3]], "plaque%d" % i, eclat=i % 3 == 0)
        out += [Tm(1, ROUILLE[4], [(x - w + 2, y + 3 - lift), (x + w - 2, y + 3 - lift)], "plaque%d : bord" % i)]
        if i % 2 == 0:
            out += [Tm(1, BOUE[1], [(x - 2, y - 6 - lift), (x + 2, y - 4 - lift)], "plaque%d : rouille" % i)]
    mx, my = pts[4]
    out += coeur_veilleuse((mx, my - 2), 2)
    hx, hy = pts[-1]
    hy -= rear * 6
    out += dome(hx - 8, hy - 8, hx + 8, hy + 6, ROUILLE, "tête")
    for s in (-1, 1):
        a = jaw * s
        out += [Tm(2, FER[2], [(hx + 6, hy + s * 2), (hx + 14, hy + s * (3 + a)), (hx + 18, hy + s * (1 + a * 0.5))], "mandibule"),
                Tm(1, FER[0], [(hx + 8, hy + s * 2 - 1), (hx + 14, hy + s * (3 + a) - 1)], "mandibule : reflet")]
    out += jauge((hx + 1, hy - 3), 2, "oeil", aiguille=30)
    out += [Tm(1, ROUILLE[1], [(hx - 2, hy - 8), (hx + 2, hy - 16), (hx + 8, hy - 18)], "antenne"), Tm(1, ROUILLE[1], [(hx - 4, hy - 7), (hx - 4, hy - 15), (hx, hy - 20)], "antenne")]
    tx, ty = pts[0]
    out += [Tm(2, ROUILLE[3], [(tx - 4, ty - 2), (tx - 14, ty - 6)], "cerque"), Tm(2, ROUILLE[3], [(tx - 4, ty + 2), (tx - 14, ty + 4)], "cerque")]
    return out


def boule(turn_=0.0):
    """Rolled up: a ball of plates round the heart."""
    c = (66, 40)
    out = dome(c[0] - 16, c[1] - 16, c[0] + 16, c[1] + 16, ROUILLE, "boule")
    for k in range(5):
        a = turn_ + 2 * math.pi * k / 5
        out += [Tm(1, ROUILLE[4], [(c[0] + 6 * math.cos(a), c[1] + 6 * math.sin(a)), (c[0] + 15 * math.cos(a), c[1] + 15 * math.sin(a))], "boule : bord")]
    out += coeur_veilleuse(c, 2)
    return out


class Rongefer(Conduite):
    ID = "rongefer"
    W, H = 140, 60
    BOX = (38, 32, 102, 60)
    MARKS = corps()

    def rangees(self):
        F = self.f
        fr = lambda ph=0.0, amp=1.5, jaw=0.0, rear=0.0, legs=0.0, **kw: F(marks=corps(ph, amp, jaw, rear, legs), **kw)  # noqa: E731
        idle = [fr(TAU * i / 6, 1.0, jaw=(i % 3) * 0.5) for i in range(6)]
        walk = [fr(TAU * i / 6, 2.0, legs=0.5) for i in range(6)]
        tele = [fr(0, rear=0.5, jaw=1), fr(0.3, rear=1.0, jaw=2, coeur=1), fr(0.6, rear=1.5, jaw=3, coeur=2), fr(0.6, rear=1.5, jaw=3, coeur=2, dx=-1)]
        flakes = lambda i: [Em(ROUILLE[1], 122 + 4 * j + 2 * i, 30 - 3 * j + 6 * (j % 2), 124 + 4 * j + 2 * i, 32 - 3 * j + 6 * (j % 2), "écaille") for j in range(3)]  # noqa: E731
        attack = [fr(1.0, rear=0.5, jaw=-1, dx=3, coeur=2, add=flakes(0)), fr(1.4, jaw=-1, dx=2, coeur=1, add=flakes(1)), fr(1.8, jaw=1, dx=1), fr(2.2), fr(2.6)]
        dirt = lambda i: [Em(ROUILLE[3], 40 + 20 * j - 2 * i, 54 - (i + j) % 3, 46 + 20 * j - 2 * i, 58, "terre") for j in range(4)]  # noqa: E731
        tt = [fr(0, amp=3.0, rear=-0.5, add=dirt(0)), fr(0.5, amp=3.0, rear=-0.8, coeur=1, dy=2, add=dirt(1)), fr(1.0, amp=3.0, rear=-1.0, coeur=2, dy=4, add=dirt(2)),
              fr(1.5, amp=3.0, rear=-1.0, coeur=2, dy=5, add=dirt(3))]
        terre = [fr(2.0 + 0.5 * i, amp=3.0, coeur=2 if i < 2 else 1, dy=6 - 2 * i, add=dirt(i)) for i in range(4)]
        tr = [fr(0, amp=4.0), F(marks=corps(0.5, 6.0, rear=1.0), coeur=1), F(marks=boule(0.0), coeur=2), F(marks=boule(0.3), coeur=2, dx=-1)]
        roule = [F(marks=boule(0.6 * i), coeur=1 if i % 2 else 2, add=[Em(ROUILLE[3], 40 - 2 * i, 56, 48 - 2 * i, 59, "poussière")]) for i in range(4)]
        recover = [fr(0, 1.0, dy=1, coeur=1), fr(0.5, 1.0, dy=1), fr(1.0, 1.0)]
        roar = [fr(0), fr(0.5, rear=1.0, jaw=2), fr(1.0, rear=2.0, jaw=4, coeur=2, add=flakes(0)), fr(1.5, rear=2.0, jaw=4, coeur=2, add=flakes(1)), fr(2.0, rear=1.0, jaw=2, coeur=1), fr(2.5)]
        hurt = [fr(0, dx=-2, coeur="h", add=miettes(ROUILLE[0], [(50, 30), (90, 30)])), fr(0.3, dx=-1)]
        black = {tuple("plaque%d : corps" % i for i in range(N - 1)): ROUILLE[4], "tête : corps": ROUILLE[4]}
        death = [fr(0, dx=-2, coeur="h", jaw=4), fr(0, amp=4.0, jaw=4, coeur=-1, cols=black, dy=2, add=bouffee((70, 24), 4)),
                 fr(0.8, amp=6.0, jaw=5, coeur=-1, cols=black, dy=4, add=bouffee((66, 22), 5)), fr(1.6, amp=6.0, jaw=5, coeur=-2, cols=black, dy=6),
                 fr(1.6, amp=6.0, jaw=5, coeur=-2, cols=black, dy=6), fr(1.6, amp=6.0, jaw=5, coeur=-2, cols=black, dy=6, keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=12, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_terre", tt, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("terre", terre, durations=[0.08, 0.1, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_roule", tr, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("roule", roule, fps=16, loop=True),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(Rongefer, __name__)
