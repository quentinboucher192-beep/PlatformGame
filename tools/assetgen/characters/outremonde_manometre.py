"""Outremonde, les Conduits (2.248, a lord of the place): Le Manomètre (100x104, box 38x54), a great gauge on pipe legs: a brass
rim round a glass face and its red needle, a short pipe body (its heart a pilot light in a union), two pipe arms ending in valve
wheels. It stabs with its needle, melts into a duct to come out elsewhere, makes doubles of itself, lets out a ring of pressure,
throws nuts that follow Nova and sweeps a burning jet. Drawn by the kit om_kit_conduits."""
from om_kit_conduits import *  # noqa: F401,F403

FACE = (44, 38)


def corps(needle=-40.0, arm=0.0, step=0, red=False, squash=0.0):
    x, y = FACE
    out = []
    for s in (-1, 1):  # the legs
        k = step * s
        out += tuyau([(x + 6 * s, 66), (x + 8 * s + k, 84), (x + 7 * s + k, 98)], 4, CUIVRE, "jambe")
        out += dome(x + 7 * s + k - 5, 96, x + 7 * s + k + 5, 104, FER, "pied", eclat=False)
    out += tuyau([(x, 52), (x, 70)], 9, FER, "tronc")
    out += bride((x, 62), 5, LAITON, "raccord", boulons=4)
    out += coeur_veilleuse((x, 62), 2)
    for s in (-1, 1):  # the arms and their wheels
        a = arm if s > 0 else -arm * 0.5
        hand = (x + 22 * s, 64 - a)
        out += tuyau([(x + 4 * s, 56), (x + 16 * s, 58 - a / 2), hand], 4, CUIVRE, "bras")
        out += bride(hand, 4, ROUILLE, "volant", boulons=4)
    r = 20 - squash
    out += [Em(LAITON[4], x - r - 2, y - r - 1, x + r + 2, y + r + 3, "cadran : ombre"), Em(LAITON[2], x - r - 2, y - r - 2, x + r + 2, y + r + 2, "cadran : laiton"),
            Em(LAITON[0], x - r, y - r - 2, x + r - 6, y - r + 4, "cadran : reflet")]
    out += [Em(VERRE[3], x - r + 2, y - r + 2, x + r - 2, y + r - 2, "cadran : fond"), Em("#dfe8ff", x - r + 3, y - r + 3, x + r - 3, y + r - 3, "cadran : verre")]
    for k in range(9):  # the scale, from -135 to +135 degrees
        a = math.radians(-135 + 270 * k / 8 - 90)
        q0 = (x + (r - 4) * math.cos(a), y + (r - 4) * math.sin(a))
        q1 = (x + (r - 7) * math.cos(a), y + (r - 7) * math.sin(a))
        out.append(Tm(1, BRAISE[3] if k >= 7 else FER[3], [q0, q1], "cadran : graduation"))
    out += [Tm(2, BRAISE[3], [(x + (r - 10) * math.cos(math.radians(a - 90)), y + (r - 10) * math.sin(math.radians(a - 90))) for a in (100, 112, 125, 135)], "cadran : rouge")]
    a = math.radians(needle - 90)
    out += [Tm(2, BRAISE[2] if red else BRAISE[3], [(x, y), (x + (r - 5) * math.cos(a), y + (r - 5) * math.sin(a))], "aiguille"),
            Em(FER[3], x - 2, y - 2, x + 2, y + 2, "aiguille : axe"), Px(VERRE[0], (x - r + 6, y - r + 6), "cadran : éclat")]
    return out


class Manometre(Conduite):
    ID = "manometre"
    W, H = 100, 104
    BOX = (25, 50, 63, 104)
    MARKS = corps()

    def rangees(self):
        F = self.f
        fr = lambda needle=-40.0, arm=0.0, step=0, red=False, squash=0.0, **kw: F(marks=corps(needle, arm, step, red, squash), **kw)  # noqa: E731
        fume = lambda k: bouffee((66 + 2 * k, 50 - 4 * k), 2 + k)  # noqa: E731
        idle = [fr(n) for n in (-40, -36, -30, -34, -42, -40)]
        walk = [fr(-40 + 4 * (i % 2), step=s, dy=(1 if i % 3 == 1 else 0)) for i, s in enumerate((-3, -1, 2, 3, 1, -2))]
        tele = [fr(0, arm=6), fr(40, arm=10, coeur=1), fr(80, arm=14, coeur=2), fr(90, arm=14, coeur=2, dx=-1)]
        attack = [fr(110, arm=-6, dx=3, coeur=2, add=[Tm(1, VAPEUR[0], [(80, 44), (84, 58), (80, 70)], "traînée")]), fr(100, arm=-4, dx=2, coeur=1), fr(60, dx=1), fr(0), fr(-40)]
        melt = lambda k: {"*": k}  # noqa: E731
        tfo = [fr(-40, squash=2), fr(0, squash=4, coeur=1, keep=melt(0.8)), fr(60, squash=6, coeur=2, keep=melt(0.6), add=fume(0)), fr(120, squash=6, coeur=2, keep=melt(0.4), add=fume(1))]
        fondu = [fr(135, squash=8, coeur=2, keep=melt(0.25), add=fume(2)), fr(135, squash=4, coeur=1, keep=melt(0.5), add=fume(1)), fr(60, squash=2, keep=melt(0.8)), fr(-40)]
        tai = [fr(40, arm=4, red=True), fr(90, arm=8, red=True, coeur=1), fr(125, arm=12, red=True, coeur=2), fr(135, arm=12, red=True, coeur=2, dx=-1, add=fume(0))]
        ring = lambda r: [Tm(1, VAPEUR[1], [(FACE[0] + r * math.cos(t), FACE[1] + r * math.sin(t)) for t in [2 * math.pi * j / 24 for j in range(25)]], "pression")]  # noqa: E731
        aiguille = [fr(135 + 20 * (i % 2), red=True, arm=12, coeur=2 if i < 2 else 1, add=ring(24 + 2 * i) + fume(i % 3)) for i in range(4)]
        recover = [fr(-90, dy=1, coeur=1), fr(-100, dy=2), fr(-60, dy=1)]
        roar = [fr(-40), fr(60, arm=10, red=True), fr(135, arm=16, red=True, coeur=2, add=panache((64, 48), (76, 20), 4, 2, 4)), fr(160, arm=16, red=True, coeur=2, add=panache((64, 48), (78, 18), 4, 2, 5)),
                fr(60, arm=6, coeur=1), fr(-40)]
        hurt = [fr(120, dx=-2, coeur="h", add=miettes(LAITON[0], [(22, 20), (66, 22)])), fr(-40, dx=-1)]
        black = {("cadran : laiton", "cadran : reflet"): LAITON[3], "cadran : verre": VERRE[2]}
        tip = lambda deg, dy: [("*", chain(turn((44, 104), deg), move(0, dy)))]  # noqa: E731
        death = [fr(160, dx=-2, coeur="h", add=panache((44, 38), (40, 12), 3, 2, 4)), fr(-135, coeur=-1, cols=black, moves=tip(10, 0), add=miettes(VERRE[0], [(34, 30), (52, 44), (46, 28)])),
                 fr(-135, coeur=-1, cols=black, moves=tip(18, 2), add=bouffee((50, 30), 6)), fr(-135, coeur=-2, cols=black, moves=tip(28, 6), add=bouffee((56, 40), 6)),
                 fr(-135, coeur=-2, cols=black, moves=tip(28, 6)), fr(-135, coeur=-2, cols=black, moves=tip(28, 6), keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_fondu", tfo, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("fondu", fondu, durations=[0.1, 0.1, 0.1, 0.1]),
            clip("telegraph_aiguille", tai, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("aiguille", aiguille, fps=12, loop=True, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(Manometre, __name__)
