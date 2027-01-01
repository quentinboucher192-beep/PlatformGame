"""Outremonde, les Conduits (2.248, a champion): L'Étouffoir (120x92, box 56x36), a moth of soot hatched in a cold chimney. A
furry body of soot under a brass cowl (its heart glows in the cowl), two great wings of soot with ember eye-spots, feathery
antennae. It dives, strikes with a wing, throws clouds and rains of soot (poison) and blows. Drawn by the kit om_kit_conduits:
its wings are drawn again at each beat."""
from om_kit_conduits import *  # noqa: F401,F403

ROOT = (60, 38)
SUIE = ["#a7b4dc", "#7d86c0", "#4a5378", "#2a2f4a", "#161a30"]


def aile(k, far=False, tilt=0.0):
    """One wing beaten to `k` (1 up, 0 level, -1 down): a fore and a hind part, ember eye-spots."""
    ramp = [SUIE[1], SUIE[2], SUIE[3], SUIE[4]] if far else [SUIE[0], SUIE[1], SUIE[2], SUIE[3]]
    lab = "aile loin" if far else "aile"
    sx = -1 if far else 1
    f = lambda x, y: (ROOT[0] + sx * (x - ROOT[0]) * (0.75 if far else 1.0), ROOT[1] + (y - ROOT[1]) * k + tilt)  # noqa: E731
    fore = [ROOT, f(40, 14), f(22, 10), f(16, 20), f(34, 34)]
    hind = [(ROOT[0], ROOT[1] + 2), f(42, 44) if k >= 0 else f(42, 40), f(32, 56), f(48, 50)]
    out = plaque(fore, ramp, lab + " avant") + plaque(hind, ramp, lab + " arrière")
    cx, cy = f(28, 20)
    out += [Em(BRAISE[3], cx - 4, cy - 3, cx + 4, cy + 3, lab + " : ocelle"), Em(BRAISE[1], cx - 2, cy - 2, cx + 2, cy + 1, lab + " : ocelle")]
    return out


def corps(k=0.6, glow=False):
    out = aile(k, far=True)
    out += dome(44, 30, 64, 48, SUIE, "abdomen", eclat=False)
    out += [Tm(1, SUIE[3], [(48, 34), (48, 45)], "abdomen : anneau"), Tm(1, SUIE[3], [(54, 32), (54, 47)], "abdomen : anneau")]
    out += plaque([(60, 28), (74, 28), (76, 42), (58, 42)], LAITON, "capot")
    out += rivets([(62, 30), (72, 30), (62, 40), (74, 40)], LAITON[0], "capot")
    out += coeur_veilleuse((67, 35), 3)
    out += dome(74, 30, 86, 42, SUIE, "tête", eclat=False)
    out += [Em(BRAISE[2] if glow else BRAISE[3], 80, 32, 84, 36, "oeil"), Px(BRAISE[0], (82, 33), "oeil")]
    for s in (-1, 1):
        out += [Tm(1, LAITON[2], [(80, 30), (86 + 2 * s, 20), (94 + s, 14)], "antenne")]
        out += [Tm(1, LAITON[1], [(86 + 2 * s + j, 20 - 2 * j), (88 + 2 * s + j, 21 - 2 * j)], "antenne : plume") for j in range(3)]
    out += [Tm(1, SUIE[2], [(76, 42), (78, 48)], "patte"), Tm(1, SUIE[2], [(70, 42), (70, 49)], "patte"), Tm(1, SUIE[2], [(62, 42), (60, 48)], "patte")]
    out += aile(k)
    return out


def flocons(i, n=5):
    return [Em(SUIE[3], 40 + 11 * j - i % 3, 56 + (7 * j + 5 * i) % 20, 42 + 11 * j - i % 3, 58 + (7 * j + 5 * i) % 20, "suie") for j in range(n)]


class Etouffoir(Conduite):
    ID = "etouffoir"
    W, H = 120, 92
    SHIFT = (0, 8)
    BOX = (32, 30, 88, 66)
    MARKS = corps()

    def rangees(self):
        F = self.f
        beat = (1.0, 0.6, 0.1, -0.5, 0.1, 0.6)
        fr = lambda k, **kw: F(marks=corps(k, kw.pop("glow", False)), **kw)  # noqa: E731
        idle = [fr(k, dy=(-1 if k > 0.5 else 0)) for k in beat]
        move_ = [fr(k, dy=(-2 if k > 0.5 else 1 if k < 0 else 0), add=flocons(i, 2)) for i, k in enumerate(beat)]
        tele = [fr(1.0, dx=-1, glow=True), fr(1.1, dx=-2, coeur=1, glow=True), fr(1.2, dx=-3, coeur=2, glow=True), fr(1.2, dx=-3, coeur=2, glow=True, dy=-1)]
        attack = [fr(-0.8, dx=3, coeur=2, add=[Tm(1, VAPEUR[0], [(100, 20), (108, 38), (100, 56)], "traînée")]), fr(-0.6, dx=2, coeur=1), fr(0.0, dx=1), fr(0.6), fr(1.0)]
        tp = [fr(1.0, tilt=-10, glow=True), fr(1.1, tilt=-16, coeur=1, glow=True), fr(1.2, tilt=-20, coeur=2, glow=True), fr(1.2, tilt=-22, coeur=2, glow=True, dx=-1)]
        pique = [fr(0.2, tilt=24, coeur=2 if i < 2 else 1, glow=True, add=[Tm(1, SUIE[1], [(24 - 2 * j, 14 + 5 * j), (36 - 2 * j, 14 + 5 * j)], "vitesse") for j in range(3)]) for i in range(4)]
        tn = [fr(1.0, add=flocons(0, 2)), fr(1.2, coeur=1, add=flocons(1, 3)), fr(1.3, coeur=2, glow=True, add=flocons(2, 4)), fr(1.3, coeur=2, glow=True, dy=-1, add=flocons(3, 5))]
        nuee = [fr((-0.8, -0.2, 0.6, 1.0)[i], coeur=2 if i < 2 else 0, add=flocons(i, 6) + bouffee((96 + 4 * i, 40), 4 + i, "suie", SUIE)) for i in range(4)]
        recover = [fr(0.2, dy=2, coeur=1), fr(0.0, dy=3), fr(0.3, dy=2)]
        roar = [fr(0.6), fr(1.0, glow=True), fr(1.3, coeur=2, glow=True, add=flocons(0, 6)), fr(-0.6, coeur=2, glow=True, add=flocons(2, 6)), fr(0.6, coeur=1), fr(0.6)]
        hurt = [fr(0.2, dx=-2, coeur="h", add=miettes(SUIE[0], [(44, 24), (80, 26)])), fr(0.4, dx=-1)]
        black = {("aile avant : corps", "aile arrière : corps", "capot : corps", "capot : reflet"): SUIE[3], "aile : ocelle": SUIE[3]}
        death = [fr(0.2, dx=-2, coeur="h", add=flocons(0, 4)),
                 F(marks=corps(-0.3), coeur=-1, cols=black, tilt=20, dy=6, add=flocons(1, 5)),
                 F(marks=corps(-0.6), coeur=-1, cols=black, tilt=40, dy=12, add=flocons(2, 6)),
                 F(marks=corps(-0.8), coeur=-2, cols=black, tilt=60, dy=18, add=bouffee((60, 50), 6, "suie", SUIE)),
                 F(marks=corps(-0.8), coeur=-2, cols=black, tilt=70, dy=22),
                 F(marks=corps(-0.8), coeur=-2, cols=black, tilt=70, dy=22, keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=10),
            clip("move", move_, fps=12),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_pique", tp, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("pique", pique, fps=14, loop=True),
            clip("telegraph_nuee", tn, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("nuee", nuee, fps=12, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(Etouffoir, __name__)
