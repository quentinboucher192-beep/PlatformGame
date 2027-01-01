"""Outremonde, le Cœur de l'Outremonde (a champion): La Chambre close (112x108, box 50x56), a chamber of the heart standing on
four pillars of the stone of flesh: a vaulted body, two cut vessels on its shoulders (their frayed threads for a crest), the
orchid heart in a round window of flesh under the vault, a braid of four threads for a belt, and in its front two valves of flesh
that slam shut like a door. It snaps its valves, crouches and leaps, and weaves a cage of threads out of its vessels.
Drawn by the kits om_kit_coeur and om_kit_coeur_sol."""
from om_kit_coeur_sol import *  # noqa: F401,F403

GROUND = 107
BACK = [STONE[1], STONE[2], STONE[3], STONE[4], STONE[4]]       # the far pillars, a tone darker
HINGES = ((39, 83), (74, 83))
VESSELS = (((40, 56), (35, 47)), ((73, 56), (78, 47)))


def piliers(back=True, lift=(0, 0, 0, 0)):
    """The pillars: the far pair (back) or the near pair; `lift` raises each foot (far left, far right, near left, near right)."""
    out = []
    if back:
        for i, x in enumerate((44, 69)):
            y = GROUND - 3 - lift[i]
            out += membre([(x, 88), (x + (-1 if i == 0 else 1), y - 2)], 6, BACK, "pilier arrière%d" % (i + 1))
            out += plaque([(x - 4, y), (x - 3, y - 3), (x + 3, y - 3), (x + 4, y)], BACK, "pilier arrière%d : pied" % (i + 1))
    else:
        for i, x in enumerate((38, 75)):
            y = GROUND - lift[2 + i]
            out += membre([(x, 88), (x + (-2 if i == 0 else 2), y - 3)], 8, STONE, "pilier avant%d" % (i + 1))
            fx = x + (-2 if i == 0 else 2)
            out += plaque([(fx - 6, y), (fx - 4, y - 4), (fx + 4, y - 4), (fx + 6, y)], STONE, "pilier avant%d : pied" % (i + 1))
            out += couture([(x - 1, 92), (fx - 1, y - 6)], FLESH[3], label="pilier avant%d : couture" % (i + 1))
    return out


def vaisseaux(k=0.0):
    """The two cut vessels on its shoulders, their dark openings and their frayed ends (k 0 lying, 1 bristling)."""
    out = []
    for i, (a, b) in enumerate(VESSELS):
        out += membre([a, b], 9, STONE, "vaisseau%d" % (i + 1))
        out += [Em(FLESH[2], b[0] - 5, b[1] - 2, b[0] + 4, b[1] + 3, "vaisseau%d : lèvre" % (i + 1)),
                Em(CREUX, b[0] - 3, b[1] - 1, b[0] + 2, b[1] + 2, "vaisseau%d : ouverture" % (i + 1))]
        side = -1 if i == 0 else 1
        cols = ORDER[4 * i:4 * i + 4]
        out += effilochures([(b[0] - 2, b[1] - 1), (b[0], b[1] - 2), (b[0] + 2, b[1] - 1)], k, lie=90 - side * 80 if False else (200 if side < 0 else -20),
                            up=270 + side * 20, ln=8, colours=cols, label="effilochure%d" % (i + 1))
    return out


def valves(k=0.0):
    """The two valves of flesh in its front, closed (k 0) or swung open round their hinges (k 1): the mouth behind them first."""
    out = [Em(CREUX, 40, 74, 73, 93, "bouche"), Em(FLESH[4], 43, 77, 70, 90, "bouche : gorge")]
    for j, name in enumerate(("or", "bleu", "vert", "corail", "violet", "blanc")):  # the cords that hold the valves, seen when they open
        x = 45 + 4.5 * j
        out.append(Tm(1, THREADS[name], [(round(x), 91), (round(56.5 + (x - 56.5) * 0.4), 80)], "bouche : cordage"))
    for i, pts in enumerate(([(40, 76), (55, 75), (55, 91), (50, 93), (44, 92), (40, 88)], [(73, 76), (58, 75), (58, 91), (63, 93), (69, 92), (73, 88)])):
        out += plaque(pts, FLESH, "valve%d" % (i + 1), k=0.55)
        edge = [(55, 76), (55, 89)] if i == 0 else [(58, 76), (58, 89)]
        out += [Tm(1, FLESH[0], edge, "valve%d : lèvre" % (i + 1))]
    return out


def corps(k_valves=0.0, crete=0.0, lift=(0, 0, 0, 0)):
    out = piliers(True, lift)
    out += vaisseaux(crete)
    out += plaque([(30, 90), (28, 72), (33, 60), (45, 54), (56, 53), (67, 54), (79, 60), (84, 72), (82, 90), (70, 95), (43, 95)], STONE, "chambre")
    out += masse(34, 45, 79, 68, STONE, "voûte")
    out += couture([(56, 47), (56, 56)]) + couture([(33, 74), (31, 86)], FLESH[3]) + couture([(80, 74), (82, 86)], FLESH[3])
    out += couture([(44, 57), (40, 64), (41, 70)], FLESH[3]) + couture([(69, 57), (73, 64), (72, 70)], FLESH[3])
    out += corde([(34, 64), (32, 76), (31, 88)], 4, ("bleu", "vert"), "tresse gauche", period=3.5)
    out += corde([(79, 64), (81, 76), (82, 88)], 4, ("soleil", "blanc"), "tresse droite", period=3.5)
    out += chambre((56, 63), 5, "oculus")
    out += valves(k_valves)
    out += corde([(29, 91), (42, 95), (56, 96), (70, 95), (83, 91)], 5, ("or", "turquoise", "corail", "violet"), "ceinture", period=4.0)
    out += piliers(False, lift)
    return out


PILLARS = ("pilier arrière1", "pilier arrière2", "pilier avant1", "pilier avant2")
BODY = ("tresse gauche", "tresse droite", "vaisseau1", "vaisseau2", "effilochure1", "effilochure2", "chambre", "voûte", "couture", "oculus", "logement du coeur",
        "coeur", "point blanc", "bouche", "valve1", "valve2", "ceinture")


class ChambreClose(Bete):
    ID = "chambre_close"
    REGION = "coeur"
    W, H = 112, 108
    BOX = (31, 52, 81, 108)                # x 31..81, y 52..108: pivot [56, 108]
    MARKS = corps()
    COEUR = HEART_LABELS

    def rangees(self):
        F = self.f

        def fr(kv=0.0, crete=0.0, lift=(0, 0, 0, 0), legs=1.0, body=0.0, s=1.0, add=(), **kw):
            """legs: the pillars' height (1 rest, < 1 crouched, > 1 stretched); body: the body moved up (-) or down (+)."""
            moves = [(("valve1",), scale(HINGES[0], 1.0 - 0.72 * kv, 1.0 + 0.05 * kv)), (("valve2",), scale(HINGES[1], 1.0 - 0.72 * kv, 1.0 + 0.05 * kv))]
            if legs != 1.0:
                moves.append((PILLARS, scale((56, GROUND), 1.0, legs)))
            dyb = body + (1.0 - legs) * 18
            if dyb or s != 1.0:
                moves.append((BODY, chain(scale((56, 95), s, 2.0 - s), move(0, dyb))))
            return F(marks=corps(kv, crete, lift), moves=moves, add=list(add), **kw)

        idle = [fr(s=battement(i), coeur=1 if i == 1 else 0, kv=0.08 if i == 1 else 0.0, crete=0.1 * (i % 2)) for i in range(6)]
        steps = ((2, 0, 0, 2), (1, 0, 0, 1), (0, 0, 0, 0), (0, 2, 2, 0), (0, 1, 1, 0), (0, 0, 0, 0))
        walk = [fr(lift=l, body=-1 if i % 3 == 1 else 0) for i, l in enumerate(steps)]
        # the snap of the valves
        tele = [fr(kv=0.3, crete=0.4, coeur=1), fr(kv=0.6, crete=0.8, coeur=1, body=-1), fr(kv=0.9, crete=1, coeur=2, body=-2),
                fr(kv=1.0, crete=1, coeur=2, body=-2, dx=tremble(3, 4))]
        snap = [trainee([(88, 74), (98, 72)]), trainee([(88, 82), (100, 82)]), trainee([(88, 90), (98, 92)])]
        attack = [fr(kv=0.0, crete=1, coeur=2, dx=3, add=[m for t in snap for m in t]), fr(kv=0.0, crete=0.8, coeur=1, dx=2),
                  fr(kv=0.15, crete=0.5, dx=1), fr(kv=0.05)]
        # the leap: it crouches, springs, tucks, lands on the floor and the floor shakes
        tsaut = [fr(legs=0.85, crete=0.4, coeur=1), fr(legs=0.7, crete=0.8, coeur=1, s=1.02), fr(legs=0.6, crete=1, coeur=2, s=1.04),
                 fr(legs=0.6, crete=1, coeur=2, s=1.04, dx=tremble(3, 4))]
        waves = lambda k: onde_sol(26, GROUND, -1, k) + onde_sol(86, GROUND, 1, k)  # noqa: E731
        saut = [fr(legs=1.2, body=-2, crete=1, coeur=2, kv=0.2, add=trainee([(34, 100), (34, 106)]) + trainee([(78, 100), (78, 106)])),
                fr(legs=0.8, body=-10, crete=1, coeur=2, s=0.98, dy=-2),
                fr(legs=0.55, crete=1, coeur=1, s=1.06, add=waves(0) + eclats(STONE[2], [(24, GROUND), (88, GROUND)])),
                fr(legs=0.8, crete=0.6, coeur=1, add=waves(8)), fr(legs=1.0, crete=0.3)]
        # the cage: threads shoot out of its vessels and arch down round it
        def cage(k, spin=0):
            out = []
            for j, name in enumerate(ORDER):
                side = -1 if j < 4 else 1
                (a, b) = VESSELS[0 if side < 0 else 1]
                r = (j % 4)
                reach = (8 + 7 * r) * k
                top = (b[0] + side * reach * 0.5, b[1] - 10 * k - 2 * r * k)
                end = (b[0] + side * reach, b[1] + (GROUND - b[1]) * min(1.0, k * (0.6 + 0.1 * r)))
                ctrl = (top[0] + side * reach * 0.3, top[1] - 6 * k)
                pts = []
                for t in (0.0, 0.2, 0.4, 0.6, 0.8, 1.0):
                    x = (1 - t) ** 2 * b[0] + 2 * t * (1 - t) * ctrl[0] + t * t * end[0]
                    y = (1 - t) ** 2 * b[1] + 2 * t * (1 - t) * ctrl[1] + t * t * end[1]
                    q = (round(x), round(y))
                    if not pts or q != pts[-1]:
                        pts.append(q)
                out.append(Tm(1, THREADS[name], pts, "fil"))
            return out
        tcage = [fr(crete=0.5, coeur=1, add=cage(0.15)), fr(crete=1, coeur=1, body=-1, add=cage(0.3)), fr(crete=1, coeur=2, body=-2, add=cage(0.45)),
                 fr(crete=1, coeur=2, body=-2, dx=tremble(3, 4), add=cage(0.45))]
        cage_ = [fr(crete=1, coeur=2, kv=0.3, add=cage(0.8)), fr(crete=1, coeur=2, kv=0.4, add=cage(1.0)), fr(crete=1, coeur=1, kv=0.2, add=cage(1.0)),
                 fr(crete=0.6, coeur=1, add=cage(1.0))]
        recover = [fr(legs=0.9, coeur=1, crete=0.2), fr(legs=0.95), fr()]
        roar = [fr(), fr(kv=0.5, crete=0.6, body=-2), fr(kv=1.0, crete=1, coeur=2, body=-4, add=anneau((56, 64), 30, 24, a0=190, a1=350)),
                fr(kv=1.0, crete=1, coeur=2, body=-4, dx=1, add=anneau((56, 64), 36, 29, a0=190, a1=350)), fr(kv=0.4, crete=0.5, coeur=1, body=-1), fr()]
        hurt = [fr(dx=-2, coeur="h", kv=0.3, s=0.97, add=eclats(STONE[1], [(32, 58), (80, 60)])), fr(dx=-1)]
        dull = {("chambre", "voûte"): STONE[3], ("valve1", "valve2"): FLESH[3]}
        half = lambda k: [Moitie((56, 40), (56, 108), -8 * k, -1, about=(48, GROUND), dy=k),  # noqa: E731
                          Moitie((56, 40), (56, 108), 8 * k, about=(64, GROUND), dy=k)]
        crack = fente([(56, 46), (57, 60), (56, 94)], CREUX)
        death = [fr(dx=-2, coeur="h", kv=0.5, add=[crack]), fr(coeur=-1, cols=dull, kv=0.8, legs=0.9, add=[crack]),
                 fr(coeur=-2, cols=dull, kv=1.0, legs=0.75, cut=half(1)), fr(coeur=-2, cols=dull, kv=1.0, legs=0.6, cut=half(2)),
                 fr(coeur=-2, cols=dull, kv=1.0, legs=0.5, cut=half(3), keep={"*": 0.5}),
                 self.vide(poussiere(STONE[2], [(34, GROUND), (48, GROUND), (62, GROUND), (76, GROUND)])
                           + [Tm(1, THREADS[n], [(24 + 9 * i, GROUND - 1 + (i % 2)), (30 + 9 * i, GROUND - (i % 2))], "fil") for i, n in enumerate(ORDER)])]
        return [
            clip("idle", idle, durations=[0.3, 0.1, 0.14, 0.1, 0.3, 0.35]),
            clip("walk", walk, fps=7, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(0, "hit")]),
            clip("telegraph_saut", tsaut, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("saut", saut, durations=[0.08, 0.2, 0.1, 0.12, 0.14], events=[(0, "hit"), (2, "impact")]),
            clip("telegraph_cage", tcage, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("cage", cage_, durations=[0.08, 0.12, 0.16, 0.2], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.2, 0.24, 0.26]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(ChambreClose, __name__)
