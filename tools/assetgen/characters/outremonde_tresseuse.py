"""Outremonde, le Cœur de l'Outremonde (a lord of the place): La Tresseuse (136x80, box 62x36), the spider that ties the eight
threads: a body of the stone of flesh, a great abdomen banded with braids that carries the orchid heart in a chamber of flesh, its
spinnerets at its back, a head with pale eyes and two fangs of flesh, and eight jointed legs, each of one of the eight threads
(gold, blue, turquoise, green on the near side; coral, sun, violet, white on the far side), their knees of stone. Its beads turn
round it, it draws a thread of gold from its spinnerets and sweeps with it, and it bites. Drawn by the kits om_kit_coeur and
om_kit_coeur_sol."""
from om_kit_coeur_sol import *  # noqa: F401,F403

GROUND = 79
PEDICEL = (63, 56)      # where the abdomen joins the body
HEAD = (88, 57)
# the legs, front to back: (hip, knee, foot) on the near side; the far side a little inside and higher
NEAR = [((80, 61), (98, 34), (112, GROUND)), ((76, 62), (86, 30), (98, GROUND)), ((70, 62), (56, 22), (48, GROUND)),
        ((66, 61), (42, 24), (32, GROUND))]
FAR = [((82, 58), (95, 33), (106, GROUND - 2)), ((78, 58), (83, 29), (92, GROUND - 2)), ((72, 58), (62, 25), (56, GROUND - 2)),
       ((68, 57), (50, 27), (41, GROUND - 2))]
NEAR_COLS = ORDER[:4]
FAR_COLS = ORDER[4:]


def patte(hip, knee, foot, col, w, name):
    """A leg: thigh and shin of its thread's colour edged by the dark between the threads, a knee of stone, a dark tip."""
    pts = [hip, knee, foot]
    out = [Tm(w + 2, KNOT, pts, name + " : bord"), Tm(w, THREADS[col], pts, name + " : fil")]
    out += [Tm(1, THREADS["blanc"] if col != "blanc" else THREADS["soleil"], [(hip[0], hip[1] - 1), (knee[0], knee[1] - 1)], name + " : reflet")]
    out += [Em(STONE[2], knee[0] - 2, knee[1] - 2, knee[0] + 2, knee[1] + 2, name + " : genou"),
            Px(STONE[0], (knee[0] - 1, knee[1] - 1), name + " : genou")]
    d = (foot[0] - knee[0], foot[1] - knee[1])
    n = math.hypot(*d) or 1.0
    tip0 = (round(foot[0] - d[0] / n * 4), round(foot[1] - d[1] / n * 4))
    out += [Tm(w, STONE[3], [tip0, foot], name + " : griffe")]
    return out


def pattes(side, lifts=(0, 0, 0, 0), dxs=(0, 0, 0, 0), raise_front=0.0, only=(0, 1, 2, 3)):
    """The four legs of a side ("près" or "loin"): `lifts` raise each foot, `dxs` move it, `raise_front` lifts the first pair
    off the ground (0..1: it holds the thread)."""
    legs, cols, w = (NEAR, NEAR_COLS, 3) if side == "près" else (FAR, FAR_COLS, 2)
    out = []
    for i, ((hip, knee, foot), col) in enumerate(zip(legs, cols)):
        if i not in only:
            continue
        fx, fy = foot[0] + dxs[i], foot[1] - lifts[i]
        kx, ky = knee[0] + dxs[i] * 0.5, knee[1] - lifts[i] * 0.5
        if i == 0 and raise_front:
            kx, ky = kx + 2 * raise_front, ky - 8 * raise_front
            fx, fy = fx - 2 * raise_front, fy - 22 * raise_front
        out += patte(hip, (round(kx), round(ky)), (round(fx), round(fy)), col, w, "patte %s%d" % (side, i + 1))
    return out


def abdomen(crete=0.0):
    out = masse(26, 32, 66, 66, STONE, "abdomen")
    out += [Pm(FLESH[2], [(27, 50), (22, 48), (22, 56), (27, 56)], "filière"), Pm(FLESH[3], [(23, 51), (20, 52), (21, 55), (23, 55)], "filière"),
            Px(THREADS["or"], (20, 53), "filière : fil")]
    out += corde([(34, 38), (31, 48), (32, 58), (37, 64)], 5, ("violet", "violet", "blanc"), "bande1", period=4.0)
    out += corde([(57, 35), (60, 46), (60, 56), (57, 63)], 5, ("turquoise", "turquoise", "vert"), "bande2", period=4.0)
    out += couture([(40, 60), (50, 63)], FLESH[3], label="abdomen : couture")
    out += chambre((46, 47), 5, "chair")
    out += effilochures([(36, 35), (40, 33), (44, 32), (48, 32), (52, 33), (56, 34)], crete, lie=190, up=262, ln=8, label="effilochure")
    return out


def thorax():
    return masse(60, 46, 86, 66, STONE, "thorax") + couture([(66, 50), (74, 48), (80, 51)], FLESH[3], label="thorax : couture")


def tete(fangs=0.0):
    """The body and the head: eyes, and two fangs of flesh (fangs 0 closed, 1 spread)."""
    out = masse(80, 48, 96, 64, STONE, "tête", eclat=False)
    for x, y, r in ((88, 51, 1.5), (92, 52, 1), (86, 54, 1), (91, 55, 1)):
        out += [Em(CREUX, x - r - 0.5, y - r - 0.5, x + r + 0.5, y + r + 0.5, "oeil"), Em(HEART[1], x - r + 0.5, y - r + 0.5, x + r - 0.5, y + r - 0.5, "oeil")]
    for k, (a, tip) in enumerate((((90, 61), (95, 70)), ((94, 60), (100, 68)))):
        t = turn(a, (-25 if k == 0 else -35) * fangs)(tip)
        out += [Pm(FLESH[2], [(a[0] - 2, a[1]), (a[0] + 2, a[1] - 1), (round(t[0]), round(t[1]))], "croc%d" % (k + 1)),
                Tm(1, FLESH[0], [(a[0], a[1]), (round((a[0] + t[0]) / 2), round((a[1] + t[1]) / 2))], "croc%d" % (k + 1))]
    return out


ABDO = ("abdomen", "filière", "bande1", "bande2", "chair", "logement du coeur", "coeur", "point blanc", "effilochure")
HEADS = ("thorax", "tête", "oeil", "croc1", "croc2")


def corps(crete=0.0, fangs=0.0, near=None, far=None, raise_front=0.0):
    near = near or {}
    far = far or {}
    return (pattes("loin", raise_front=raise_front, **far) + pattes("près", raise_front=raise_front, only=(2, 3), **near)
            + abdomen(crete) + thorax() + pattes("près", raise_front=raise_front, only=(0, 1), **near) + tete(fangs))


class Tresseuse(Bete):
    ID = "tresseuse"
    REGION = "coeur"
    W, H = 136, 80
    BOX = (37, 44, 99, 80)                 # x 37..99, y 44..80: pivot [68, 80]
    MARKS = corps()
    COEUR = HEART_LABELS

    def rangees(self):
        F = self.f

        def fr(crete=0.0, fangs=0.0, near=None, far=None, raise_front=0.0, abdo=0.0, s=1.0, body=0.0, add=(), **kw):
            """abdo: degrees the abdomen rises round its pedicel (negative: up); s: the abdomen's swell; body: all but the feet."""
            moves = [(ABDO, chain(scale(PEDICEL, s, s), turn(PEDICEL, abdo)))]
            if body:
                moves.append((ABDO + HEADS, move(0, body)))
            return F(marks=corps(crete, fangs, near, far, raise_front), moves=moves, add=list(add), **kw)

        idle = [fr(s=battement(i), coeur=1 if i == 1 else 0, crete=0.1 * (i % 2), fangs=0.2 * (i in (2, 3))) for i in range(6)]
        A = lambda l, d: {"lifts": (l, 0, l, 0), "dxs": (d, 0, d, 0)}  # noqa: E731
        B = lambda l, d: {"lifts": (0, l, 0, l), "dxs": (0, d, 0, d)}  # noqa: E731
        gait = [(3, 2), (1, 4), (0, 0), (3, 2), (1, 4), (0, 0)]
        walk = []
        for i, (l, d) in enumerate(gait):
            if i < 3:
                near, far = A(l, d), B(l, d)
            else:
                near, far = B(l, d), A(l, d)
            walk.append(fr(near=near, far=far, body=-1 if l == 3 else 0))
        # Morsure: it rears, fangs spread, then lunges
        tele = [fr(crete=0.4, coeur=1, fangs=0.4, abdo=-3), fr(crete=0.8, coeur=1, fangs=0.8, abdo=-6, body=-1),
                fr(crete=1, coeur=2, fangs=1.0, abdo=-8, body=-2), fr(crete=1, coeur=2, fangs=1.0, abdo=-8, body=-2, dx=tremble(3, 4))]
        attack = [fr(crete=1, coeur=2, fangs=0.0, dx=4, add=trainee([(104, 58), (112, 62)]) + trainee([(102, 66), (110, 68)])),
                  fr(crete=0.8, coeur=1, fangs=0.2, dx=3), fr(crete=0.5, fangs=0.4, dx=1), fr(crete=0.2)]
        # Fil: its abdomen rises, the front legs take the gold thread from its spinnerets and it sweeps the room
        def thread(reach, glow=True):
            spin = (20, 53)
            hold = (110, 54)
            out = [Tm(1, THREADS["or"], [spin, (30, 30), (70, 26), hold], "fil d'or")]
            if reach:
                out += [Tm(3, THREADS["or"], [hold, (hold[0] + reach, hold[1] + 2)], "fil d'or"),
                        Tm(1, THREADS["blanc"], [hold, (hold[0] + reach, hold[1] + 2)], "fil d'or")]
            return out
        tfil = [fr(crete=0.5, coeur=1, abdo=-6, raise_front=0.4), fr(crete=0.9, coeur=1, abdo=-10, raise_front=0.8, add=thread(0)),
                fr(crete=1, coeur=2, abdo=-12, raise_front=1.0, add=thread(0)), fr(crete=1, coeur=2, abdo=-12, raise_front=1.0, dx=tremble(3, 4), add=thread(0))]
        fil = [fr(crete=1, coeur=2, abdo=-12, raise_front=1.0, add=thread(22)), fr(crete=1, coeur=2, abdo=-12, raise_front=1.0, add=thread(22)),
               fr(crete=1, coeur=1, abdo=-8, raise_front=0.7, add=thread(12)), fr(crete=0.5, abdo=-3, raise_front=0.2)]
        # Ronde: the beads of the eight threads come out and turn round it
        C = (66, 52)
        tronde = [fr(crete=0.5, coeur=1, s=1.03, add=perles(C, 20, 0, 12, size=1)), fr(crete=0.9, coeur=1, s=1.05, add=perles(C, 28, 15, 16, size=1)),
                  fr(crete=1, coeur=2, s=1.07, add=perles(C, 34, 30, 20, size=2)), fr(crete=1, coeur=2, s=1.07, dx=tremble(3, 4), add=perles(C, 34, 30, 20, size=2))]
        ronde = [fr(crete=1, coeur=2 if i % 2 == 0 else 1, s=1.05, add=perles(C, 40, 45 + 22.5 * i, 24, size=2)) for i in range(4)]
        recover = [fr(coeur=1, body=1, s=0.98), fr(body=1), fr()]
        roar = [fr(), fr(crete=0.6, abdo=-5, fangs=0.5, raise_front=0.4), fr(crete=1, coeur=2, abdo=-10, fangs=1.0, raise_front=0.8, add=anneau((66, 52), 40, 24, a0=190, a1=350)),
                fr(crete=1, coeur=2, abdo=-10, fangs=1.0, raise_front=0.8, dx=1, add=anneau((66, 52), 48, 29, a0=190, a1=350)),
                fr(crete=0.6, coeur=1, abdo=-4, fangs=0.4, raise_front=0.3), fr()]
        hurt = [fr(dx=-2, coeur="h", s=0.96, fangs=0.6, add=eclats(STONE[1], [(30, 30), (70, 42)])), fr(dx=-1)]
        dull = {("abdomen", "thorax", "tête"): STONE[3], "chair": FLESH[3]}
        fold = lambda k: {"lifts": (-0, 0, 0, 0)}  # noqa: E731
        curl = lambda k: [(tuple("patte %s%d" % (sd, i + 1) for sd in ("près", "loin") for i in range(4)),  # noqa: E731
                           lambda q, k=k: (q[0] + (66 - q[0]) * 0.35 * k, q[1] + (GROUND - 4 - q[1]) * 0.5 * k if q[1] < GROUND - 2 else q[1]))]
        half = lambda k: [Moitie((64, 20), (64, 80), -5 * k, -1, about=(56, GROUND), dy=k),  # noqa: E731
                          Moitie((64, 20), (64, 80), 5 * k, about=(72, GROUND), dy=k)]
        crack = fente([(46, 34), (48, 50), (44, 64)], CREUX)
        death = [fr(dx=-2, coeur="h", fangs=1.0, add=[crack]), F(marks=corps(), moves=curl(0.5), coeur=-1, cols=dull, add=[crack]),
                 F(marks=corps(), moves=curl(1.0) + [(ABDO + HEADS, move(0, 5))], coeur=-2, cols=dull, cut=half(1)),
                 F(marks=corps(), moves=curl(1.0) + [(ABDO + HEADS, move(0, 8))], coeur=-2, cols=dull, cut=half(2)),
                 F(marks=corps(), moves=curl(1.0) + [(ABDO + HEADS, move(0, 9))], coeur=-2, cols=dull, cut=half(3), keep={"*": 0.5}),
                 self.vide(poussiere(STONE[2], [(44, GROUND), (58, GROUND), (72, GROUND), (86, GROUND)])
                           + [Tm(1, THREADS[n], [(32 + 9 * i, GROUND - 1 + (i % 2)), (38 + 9 * i, GROUND - (i % 2))], "fil") for i, n in enumerate(ORDER)])]
        del fold
        return [
            clip("idle", idle, durations=[0.3, 0.1, 0.14, 0.1, 0.3, 0.35]),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(0, "hit")]),
            clip("telegraph_fil", tfil, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("fil", fil, durations=[0.2, 0.3, 0.2, 0.2], events=[(0, "fire")]),
            clip("telegraph_ronde", tronde, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("ronde", ronde, fps=10, loop=True, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.2, 0.24, 0.26]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(Tresseuse, __name__)
