"""Outremonde, les Conduits (2.248, a lord of the place): La Broyeuse (124x84, box 60x44), a grinding machine on tracks that ate its
mechanic: an iron track on six wheels, a riveted copper body with a chimney, a hopper on its back, two toothed millstones at its
front that turn (its mouth), a gauge eye, its heart a pilot light behind a porthole. It grinds, draws Nova toward its stones,
spits grapeshot and throws a round of shavings. Drawn by the kit om_kit_conduits: its stones and wheels turn at each frame."""
from om_kit_conduits import *  # noqa: F401,F403

STONES = ((94, 52), (94, 68))


def meule(c, r, turn_, label):
    out = dome(c[0] - r, c[1] - r, c[0] + r, c[1] + r, FER, label, eclat=False)
    for k in range(8):
        a = turn_ + 2 * math.pi * k / 8
        out.append(Tm(2, FER[0] if k % 2 else FER[3], [(c[0] + (r - 2) * math.cos(a), c[1] + (r - 2) * math.sin(a)), (c[0] + (r + 2) * math.cos(a), c[1] + (r + 2) * math.sin(a))], label + " : dent"))
    out += [Em(FER[3], c[0] - 2, c[1] - 2, c[0] + 2, c[1] + 2, label + " : axe")]
    return out


def corps(turn_=0.0, gap=0.0, glow=False, tread=0.0):
    out = []
    out += plaque([(26, 70), (32, 64), (84, 64), (90, 70), (90, 80), (84, 84), (32, 84), (26, 80)], FER, "chenille")
    for k in range(6):
        x = 34 + 10 * k
        out += [Em(FER[3], x - 4, 70, x + 4, 78, "roue"), Em(FER[1], x - 2, 71, x + 1, 74, "roue : reflet")]
        a = turn_ * 2 + k
        out.append(Px(FER[0], (round(x + 3 * math.cos(a)), round(74 + 3 * math.sin(a))), "roue : rivet"))
    out += [Tm(1, FER[4], [(28 + (i * 6 + tread) % 60, 83), (31 + (i * 6 + tread) % 60, 83)], "chenille : patin") for i in range(10)]
    out += tuyau([(40, 42), (40, 24)], 6, FER, "cheminée")
    out += [Em(FER[3], 35, 22, 45, 26, "cheminée : bord")]
    out += plaque([(52, 36), (76, 36), (70, 46), (58, 46)], LAITON, "trémie")
    out += plaque([(30, 44), (84, 42), (88, 66), (28, 66)], CUIVRE, "caisse")
    out += rivets([(32 + 8 * k, 46) for k in range(7)] + [(32 + 8 * k, 63) for k in range(7)], CUIVRE[0], "caisse")
    out += [Tm(1, ROUILLE[2], [(30, 58), (36, 62), (44, 64)], "caisse : rouille"), Tm(2, CUIVRE[3], [(58, 44), (58, 65)], "caisse : joint")]
    out += [Em(FER[3], 41, 48, 55, 62, "hublot"), Em(FER[1], 41, 48, 54, 55, "hublot : reflet")]
    out += coeur_veilleuse((48, 55), 4)
    out += jauge((74, 50), 4, "oeil", aiguille=60 if glow else 20)
    (ax, ay), (bx, by) = STONES
    out += [Pm(NUIT[2], [(86, ay + 2), (104, ay + 2), (104, by - 2), (86, by - 2)], "gueule")] if gap > 0 else []
    out += meule((ax, ay - gap), 8, turn_, "meule haute") + meule((bx, by + gap * 0.5), 8, -turn_, "meule basse")
    return out


class Broyeuse(Conduite):
    ID = "broyeuse"
    W, H = 124, 92
    SHIFT = (0, 4)
    BOX = (30, 44, 90, 88)
    MARKS = corps()

    def rangees(self):
        F = self.f
        fr = lambda t=0.0, gap=0.0, glow=False, tread=0.0, **kw: F(marks=corps(t, gap, glow, tread), **kw)  # noqa: E731
        fume = lambda k: bouffee((40 - k, 18 - 3 * k), 2 + k)  # noqa: E731
        idle = [fr(0.3 * i, add=fume(i % 3) if i % 2 == 0 else []) for i in range(6)]
        walk = [fr(0.6 * i, tread=2 * i, dy=(1 if i % 2 else 0), add=fume(i % 3) if i % 2 == 0 else []) for i in range(6)]
        tele = [fr(0.5, gap=1), fr(1.0, gap=2, coeur=1, glow=True), fr(1.5, gap=3, coeur=2, glow=True), fr(2.0, gap=3, coeur=2, glow=True, dx=-1)]
        attack = [fr(2.8, gap=0, dx=3, coeur=2, glow=True, add=etincelle((106, 60)) + etincelle((100, 52))), fr(3.6, dx=2, coeur=1, add=etincelle((104, 66))), fr(4.2, dx=1), fr(4.6), fr(5.0)]
        streaks = lambda i: [Tm(1, VAPEUR[1], [(120 - 3 * ((i + j) % 4), 50 + 6 * j), (110 - 3 * ((i + j) % 4), 56 + 2 * j)], "aspiration") for j in range(4)]  # noqa: E731
        tav = [fr(0.5, gap=2), fr(1.2, gap=4, coeur=1, glow=True), fr(2.0, gap=6, coeur=2, glow=True), fr(2.8, gap=6, coeur=2, glow=True, dx=-1)]
        avale = [fr(3.0 + 0.9 * i, gap=6, coeur=2 if i % 2 == 0 else 1, glow=True, add=streaks(i)) for i in range(4)]
        shot = lambda i: [Em(FER[1], 108 + 5 * j + 2 * i, 56 + 4 * j - 6, 110 + 5 * j + 2 * i, 58 + 4 * j - 6, "mitraille") for j in range(3)]  # noqa: E731
        tcr = [fr(0.4, gap=2), fr(0.8, gap=3, coeur=1), fr(1.2, gap=4, coeur=2, glow=True), fr(1.6, gap=4, coeur=2, glow=True, dx=-1, add=fume(0))]
        crache = [fr(2.0, gap=4, dx=-2, coeur=2, glow=True, add=shot(0) + fume(1)), fr(2.4, gap=3, dx=-1, coeur=1, add=shot(1)), fr(2.8, gap=1), fr(3.0)]
        chips = lambda i: [Pm(FER[1], [(62 + 30 * math.cos(i * 0.7 + k * 1.26), 56 + 24 * math.sin(i * 0.7 + k * 1.26)), (65 + 30 * math.cos(i * 0.7 + k * 1.26), 55 + 24 * math.sin(i * 0.7 + k * 1.26)),  # noqa: E731
                                     (63 + 30 * math.cos(i * 0.7 + k * 1.26), 58 + 24 * math.sin(i * 0.7 + k * 1.26))], "copeau") for k in range(5)]
        tto = [fr(0.8), fr(1.8, coeur=1, glow=True, add=fume(0)), fr(2.8, coeur=2, glow=True, add=fume(1)), fr(3.8, coeur=2, glow=True, dx=-1, add=fume(2))]
        tourne = [fr(4.8 + 1.0 * i, coeur=2 if i % 2 == 0 else 1, glow=True, add=chips(i)) for i in range(4)]
        recover = [fr(0.0, dy=1, coeur=1, add=fume(0)), fr(0.2, dy=1, add=fume(1)), fr(0.4, add=fume(2))]
        roar = [fr(0), fr(1.0, gap=3, glow=True), fr(2.0, gap=6, coeur=2, glow=True, add=panache((40, 18), (34, 4), 4, 2, 4)), fr(3.0, gap=6, coeur=2, glow=True, add=panache((40, 18), (32, 4), 4, 2, 5)),
                fr(4.0, gap=2, coeur=1), fr(5.0)]
        hurt = [fr(0, dx=-2, coeur="h", add=miettes(CUIVRE[0], [(34, 38), (86, 40)])), fr(0.2, dx=-1)]
        black = {("caisse : corps", "caisse : reflet", "trémie : corps"): CUIVRE[3]}
        death = [fr(0, dx=-2, coeur="h", add=panache((48, 52), (44, 30), 3, 2, 4)), fr(0.4, gap=4, coeur=-1, cols=black, add=panache((40, 18), (34, 4), 3, 2, 4)),
                 fr(0.6, gap=6, coeur=-1, cols=black, dy=1, add=bouffee((36, 14), 6)), fr(0.6, gap=7, coeur=-2, cols=black, dy=2, add=bouffee((32, 12), 7)),
                 fr(0.6, gap=7, coeur=-2, cols=black, dy=2), fr(0.6, gap=7, coeur=-2, cols=black, dy=2, keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=8),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_avale", tav, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("avale", avale, fps=12, loop=True),
            clip("telegraph_crache", tcr, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("crache", crache, durations=[0.06, 0.08, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_tourne", tto, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("tourne", tourne, fps=12, loop=True),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(Broyeuse, __name__)
