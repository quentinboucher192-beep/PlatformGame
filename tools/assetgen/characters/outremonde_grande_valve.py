"""Outremonde, le Cœur de l'Outremonde (a lord of the place): La Grande Valve (124x96, box 56x46), the valve that closes the
Heart: a ring of the stone of flesh standing on a broad foot, and over its dark gulf three lips of stone, their edges of flesh,
that meet in a Y; where they meet, the orchid heart beats in the deep. A braid of the eight threads rings its lower rim, the frayed
ends of its threads stand on its upper rim. Its lips bite, open to send a ring of pulse, and open wide to let the black blood of
the Heart flood over. Drawn by the kits om_kit_coeur and om_kit_coeur_sol."""
from om_kit_coeur_sol import *  # noqa: F401,F403

GROUND = 95
C = (62, 60)
RX, RY = 27, 22          # the rim
GX, GY = 20, 16          # the gulf


def _at(a, rx, ry, c=C):
    return (c[0] + rx * math.cos(math.radians(a)), c[1] + ry * math.sin(math.radians(a)))


def pied(lean=0):
    """The broad foot and its spread toes."""
    out = plaque([(36, GROUND), (44, 78), (80, 78), (88, GROUND)], STONE, "pied", k=0.55)
    for i, (x, dx) in enumerate(((40, -8), (52, -4), (72, 4), (84, 8))):
        out += membre([(x, GROUND - 4), (x + dx, GROUND - 1)], 5, STONE, "pied : orteil%d" % (i + 1), reflet=False)
    out += couture([(50, 82), (47, 92)], FLESH[3], label="pied : couture") + couture([(74, 82), (77, 92)], FLESH[3], label="pied : couture")
    out += couture([(62, 80), (62, 94)], FLESH[2], label="pied : couture")
    return out


def anneau_pierre():
    """The rim of stone round the gulf, the gulf, the blood in its deep."""
    out = masse(C[0] - RX, C[1] - RY, C[0] + RX, C[1] + RY, STONE, "bord")
    out += [Em(FLESH[3], C[0] - GX - 2, C[1] - GY - 1, C[0] + GX + 2, C[1] + GY + 2, "bord : chair"),
            Em(CREUX, C[0] - GX, C[1] - GY, C[0] + GX, C[1] + GY, "gouffre"),
            Em(SANG, C[0] - GX + 5, C[1] - 2, C[0] + GX - 5, C[1] + GY - 3, "gouffre : sang")]
    return out


def levre(a, k, i):
    """The lip centred on the angle `a` (degrees), closed (k 0: its tip at the centre) to open (k 1: drawn back to the rim)."""
    rim = [_at(a + d, GX + 1.5, GY + 1.5) for d in range(-55, 56, 11)]
    tip = _at(a, 1.5 + k * 0.78 * GX, 1.5 + k * 0.78 * GY)
    pts = [(round(x), round(y)) for x, y in rim] + [(round(tip[0]), round(tip[1]))]
    name = "lèvre%d" % (i + 1)
    out = plaque(pts, STONE, name, k=0.5)
    out += [Tm(1, FLESH[1], [pts[0], pts[-1]], name + " : chair"), Tm(1, FLESH[1], [pts[-2], pts[-1]], name + " : chair")]
    return out


def corps(k=0.0, crete=0.0):
    out = pied() + anneau_pierre()
    out += [Em(FLESH[2], C[0] - 7, C[1] - 7, C[0] + 7, C[1] + 7, "fond : chair")]
    for i, a in enumerate((-90, 30, 150)):
        out += levre(a, k, i)
    out += [Em(CREUX, C[0] - 5.5, C[1] - 5.5, C[0] + 5.5, C[1] + 5.5, "logement du coeur"),
            Em(HEART[0], C[0] - 4, C[1] - 4, C[0] + 4, C[1] + 4, "coeur"),
            Em(HEART[1], C[0] - 3, C[1] - 3, C[0] - 1, C[1] - 1, "point blanc")]
    arc = [(round(x), round(y)) for x, y in (_at(a, RX - 1, RY - 1) for a in range(15, 166, 10))]
    out += corde(arc, 5, ORDER, "tresse", period=4.0)
    out += effilochures([tuple(map(round, _at(a, RX - 2, RY - 2))) for a in range(-150, -29, 15)], crete, lie=200, up=270, ln=8,
                        label="effilochure", sway=0)
    return out


BODY = ("bord", "gouffre", "fond", "lèvre1", "lèvre2", "lèvre3", "logement du coeur", "coeur", "point blanc", "tresse", "effilochure")


class GrandeValve(Bete):
    ID = "grande_valve"
    REGION = "coeur"
    W, H = 124, 96
    BOX = (34, 50, 90, 96)                 # x 34..90, y 50..96: pivot [62, 96]
    COEUR = HEART_LABELS

    def rangees(self):
        F = self.f

        def fr(k=0.0, crete=0.0, s=1.0, lean=0.0, body=0.0, add=(), **kw):
            f = chain(scale((62, 80), s, s), turn((62, 80), lean), move(0, body))
            return F(marks=corps(k, crete), moves=[(BODY, f)], add=list(add), **kw)

        idle = [fr(s=battement(i), k=0.08 if i == 1 else 0.0, coeur=1 if i == 1 else 0, crete=0.1 * (i % 2)) for i in range(6)]
        walk = [fr(lean=4 * math.sin(TAU * i / 6), body=-1 if i % 3 == 1 else 0, dx=0) for i in range(6)]
        # Morsure: the lips open, then snap shut forward
        tele = [fr(k=0.3, crete=0.4, coeur=1, lean=-3), fr(k=0.6, crete=0.8, coeur=1, lean=-5), fr(k=0.85, crete=1, coeur=2, lean=-6),
                fr(k=0.9, crete=1, coeur=2, lean=-6, dx=tremble(3, 4))]
        snap = trainee([(94, 50), (102, 58), (103, 68)]) + trainee([(96, 72), (104, 74)])
        attack = [fr(k=0.0, crete=1, coeur=2, lean=8, dx=3, add=snap), fr(k=0.0, crete=0.8, coeur=1, lean=5, dx=2),
                  fr(k=0.15, crete=0.5, lean=2, dx=1), fr(k=0.05)]
        # Pouls: the lips open halfway and a ring of pulse leaves the gulf
        tpouls = [fr(k=0.2, crete=0.5, coeur=1, s=1.02), fr(k=0.4, crete=0.9, coeur=1, s=1.04), fr(k=0.55, crete=1, coeur=2, s=1.06),
                  fr(k=0.55, crete=1, coeur=2, s=1.06, dx=tremble(3, 4))]
        pouls = [fr(k=0.7, crete=1, coeur=2, s=0.96, add=anneau(C, 30, 25)), fr(k=0.6, crete=1, coeur=1, s=1.02, add=anneau(C, 40, 33, col=FLESH[1])),
                 fr(k=0.4, crete=0.7, coeur=1, add=anneau(C, 50, 34, col=FLESH[2], a0=180, a1=360)), fr(k=0.1, crete=0.3)]
        # Crue: the lips open wide and the black blood floods over the lower rim, down the foot, over the floor
        def blood(level):
            out = [Em(SANG, C[0] - GX + 2, C[1] + GY - 6 - 10 * level, C[0] + GX - 2, C[1] + GY - 1, "sang")]
            out += [Tm(1, FLESH[2], [(C[0] - 8, round(C[1] + GY - 6 - 10 * level) + 1), (C[0] + 4, round(C[1] + GY - 6 - 10 * level) + 1)], "sang")]
            return out
        tcrue = [fr(k=0.3, crete=0.5, coeur=1, add=blood(0.1)), fr(k=0.55, crete=0.9, coeur=1, add=blood(0.3)), fr(k=0.8, crete=1, coeur=2, add=blood(0.5)),
                 fr(k=0.85, crete=1, coeur=2, dx=tremble(3, 4), add=blood(0.55))]
        spill = lambda i: ([Tm(3, SANG, [(48, 80), (45, 88), (42, GROUND - 1)], "sang"), Tm(3, SANG, [(76, 80), (79, 88), (82, GROUND - 1)], "sang"),  # noqa: E731
                            Tm(4, SANG, [(56, 78), (54, 86), (55, GROUND - 1)], "sang"),
                            Tm(1, FLESH[2], [(48, 81), (45, 88)], "sang"), Tm(1, FLESH[2], [(76, 81), (79, 88)], "sang"),
                            Tm(1, FLESH[2], [(56, 79), (55, 86 + i)], "sang")]
                           + flot(40 - 6 * i, 84 + 6 * i, GROUND - 1, 2) + gouttes_sang([(44 + 9 * i, 76), (80 - 7 * i, 76)]))
        crue = [fr(k=1.0, crete=1, coeur=2 if i % 2 == 0 else 1, s=1.0 + 0.02 * (i % 2), add=blood(0.6) + spill(i)) for i in range(4)]
        recover = [fr(k=0.3, coeur=1, s=0.98), fr(k=0.1, s=0.99), fr()]
        roar = [fr(), fr(k=0.5, crete=0.6, lean=-3), fr(k=1.0, crete=1, coeur=2, lean=-5, add=anneau(C, 34, 28, a0=190, a1=350)),
                fr(k=1.0, crete=1, coeur=2, lean=-5, dx=1, add=anneau(C, 40, 33, a0=190, a1=350)), fr(k=0.5, crete=0.5, coeur=1), fr()]
        hurt = [fr(dx=-2, coeur="h", k=0.3, s=0.97, add=eclats(STONE[1], [(36, 46), (88, 48)])), fr(dx=-1)]
        dull = {("bord",): STONE[3], ("lèvre1", "lèvre2", "lèvre3"): STONE[3]}
        half = lambda k: [Moitie((62, 30), (62, 96), -6 * k, -1, about=(54, GROUND), dy=k),  # noqa: E731
                          Moitie((62, 30), (62, 96), 6 * k, about=(70, GROUND), dy=k)]
        crack = fente([(62, 38), (63, 60), (61, 94)], CREUX)
        death = [fr(dx=-2, coeur="h", k=0.5, add=[crack]), fr(coeur=-1, cols=dull, k=0.8, add=[crack] + flot(44, 80, GROUND - 1, 2)),
                 fr(coeur=-2, cols=dull, k=1.0, cut=half(1), add=flot(40, 84, GROUND - 1, 2)), fr(coeur=-2, cols=dull, k=1.0, cut=half(2), add=flot(38, 86, GROUND - 1, 2)),
                 fr(coeur=-2, cols=dull, k=1.0, cut=half(3), keep={"*": 0.5}),
                 self.vide(poussiere(STONE[2], [(40, GROUND), (54, GROUND), (68, GROUND), (82, GROUND)])
                           + [Tm(1, THREADS[n], [(30 + 9 * i, GROUND - 1 + (i % 2)), (36 + 9 * i, GROUND - (i % 2))], "fil") for i, n in enumerate(ORDER)])]
        return [
            clip("idle", idle, durations=[0.3, 0.1, 0.14, 0.1, 0.3, 0.35]),
            clip("walk", walk, fps=7),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(0, "hit")]),
            clip("telegraph_pouls", tpouls, durations=[0.14, 0.16, 0.16, 0.17]),
            clip("pouls", pouls, durations=[0.08, 0.12, 0.16, 0.2], events=[(0, "fire")]),
            clip("telegraph_crue", tcrue, durations=[0.2, 0.22, 0.24, 0.24]),
            clip("crue", crue, fps=10, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.2, 0.24, 0.26]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


GrandeValve.MARKS = corps()
emit(GrandeValve, __name__)
