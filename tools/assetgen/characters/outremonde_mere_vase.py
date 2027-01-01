"""Outremonde, les Lacs du dessous (2.248, the lords of the place): La Mère-Vase (112x64, box 60x40), the brooding beast of the
lake floor: a heavy mound of glistening grey-brown mud, half toad half slug, a broad haunch behind and two stubby forearms under
its chin, a wide lipless maw across its blunt head, two milky bumps where eyes once were, a clutch of pale eggs set in the pits
of its back, mud dripping down its flanks, a venom-green heart glowing through the mud. It rears and slams, spits mud, leaps
heavily and pours a tide of mud out of itself. Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
E #2b1d1a 20,61 98,63 [flaque]
E #4a3228 27,44 49,62 [cuisse : masse]
P #4a3228 26,62 24,55 27,46 34,36 44,29 54,27 64,28 73,32 80,36 88,39 94,42 97,46 97,49 88,50 78,51 76,62 [corps : base]
P #6e4b36 29,50 33,40 42,32 54,29 64,30 73,34 80,38 88,41 94,44 95,47 86,46 76,43 64,40 52,40 42,43 34,50 [corps : dos]
E #627f8c 56,31 63,34 [corps : tache grise]
E #627f8c 37,40 41,43 [corps : tache grise]
E #627f8c 74,36 78,38 [corps : tache grise]
E #3b5766 45,45 50,48 [corps : tache sombre]
E #3b5766 66,48 70,50 [corps : tache sombre]
P #96704c 42,34 52,30 62,30 70,33 62,33 52,33 [corps : lumière]
T1 #87a0a9 45,32 53,29 59,29 [corps : reflet mouillé]
E #e6fbff 52,29 52,29 [corps : éclat]
T1 #87a0a9 79,36 87,39 [corps : reflet de tête]
E #e6fbff 86,39 86,39 [corps : éclat]
E #6e4b36 30,47 44,58 [cuisse : haut]
T1 #96704c 32,49 38,47 [cuisse : reflet]
T1 #2b1d1a 38,55 44,59 [cuisse : pli]
T2 #2b1d1a 30,61 76,61 [corps : dessous]
T1 #2b1d1a 47,53 60,56 74,55 [corps : pli du flanc]
T1 #6e4b36 52,39 52,43 [coulure]
E #6e4b36 51,43 53,46 [coulure : goutte]
T1 #627f8c 33,46 33,50 [coulure]
E #627f8c 32,50 34,52 [coulure : goutte]
T1 #6e4b36 40,43 40,47 [coulure]
T1 #6e4b36 84,46 84,49 [coulure]
E #7fa83a 47,50 47,50 [venin : reflet]
E #7fa83a 74,52 74,52 [venin : reflet]
E #7fa83a 36,53 36,53 [venin : reflet]
T1 #4e6a24 62,45 67,47 [veine]
T1 #4e6a24 54,46 48,51 [veine]
E #574c5b 84,41 87,43 [oeil : bosse]
E #a89ca0 85,42 85,42 [oeil : laiteux]
E #2b1d1a 94,45 94,45 [narine]
P #2f2836 77,51 97,49 95,56 80,57 [gosier]
T1 #574c5b 80,53 93,51 [gosier : gencive]
P #4a3228 76,51 88,50 97,49 95,53 89,57 78,59 [machoire : base]
E #857984 78,52 93,59 [machoire : gorge]
T1 #574c5b 80,57 91,56 [machoire : pli]
T1 #574c5b 82,59 89,58 [machoire : pli]
T1 #a89ca0 82,53 91,53 [machoire : reflet]
T1 #4a3228 90,57 90,59 [machoire : bave]
E #4a3228 89,59 91,61 [machoire : bave goutte]
T1 #2b1d1a 76,51 88,50 97,49 [lèvre]
T1 #96704c 80,49 95,47 [lèvre : haut]
T3 #4a3228 80,57 83,60 86,62 [bras]
T1 #6e4b36 80,57 82,59 [bras : reflet]
T1 #2b1d1a 86,62 90,63 [bras : doigts]
T1 #2b1d1a 83,63 85,63 [bras : doigts]
T2 #2b1d1a 37,62 46,63 [pied]
E #2b1d1a 54,41 62,48 [plaie]
E #4e6a24 55,42 61,47 [logement du coeur]
E #b8e05a 57,43 59,45 [coeur]
E #eef8c8 57,43 57,43 [point blanc]
"""

EGGS = [(40, 34), (46, 31), (53, 29), (60, 29), (67, 32), (49, 35), (57, 34), (73, 35)]
PIVOT, BACK, HINGE, MID = (56, 64), (30, 62), (77, 52), (58, 45)
MUD, DARK, LIGHT, SHEEN = "#6e4b36", "#4a3228", "#96704c", "#87a0a9"


def oeufs(n=len(EGGS), col="#837f95"):
    out = []
    for x, y in EGGS[:n]:
        out += [Em("#38364a", x, y, x + 4, y + 3, "oeuf : alvéole"), Em(col, x + 1, y, x + 3, y + 2, "oeuf"),
                Px("#a39fab", (x + 2, y), "oeuf : nacre"), Px("#e6fbff", (x + 1, y), "oeuf : reflet")]
    return out


MARKS = lis(DESSIN)
MARKS = MARKS[:14] + oeufs() + MARKS[14:]
BODY = tuple(sorted({m.label for m in MARKS if m.label != "flaque"}))
JAW = ("machoire",)
ARMLESS = tuple(b for b in BODY if not b.startswith("bras"))


def eclabousse(k, y=62):
    """Mud thrown up on both sides by a blow, `k` 0..1 of its flight."""
    out = []
    for side in (-1, 1):
        for i, (dx, up) in enumerate(((10, 8), (16, 14), (22, 6))):
            x, h = 56 + side * (30 + dx * k), up * (1 - (2 * k - 1) ** 2) + 2
            out.append(Em(DARK if i % 2 else MUD, x - 2, y - h - 2, x + 1, y - h, "éclaboussure"))
        out.append(Em(DARK, 56 + side * 34 - 6, y - 2, 56 + side * 34 + 6, y + 1, "éclaboussure"))
    return out


def vague(h, w=14):
    """A tide of mud risen `h` pixels on each side: a swell that curls over away from the beast."""
    out = []
    for side in (-1, 1):
        x0 = 56 + side * 37
        top = [(x0 + side * w * t, 63 - h * math.sin(math.pi * (0.15 + 0.85 * t)) ** 0.7 - 2 * t * (1 - t) * h / 4) for t in [i / 8 for i in range(9)]]
        crest = (x0 + side * w * 0.62, 63 - h - 1)
        out += [Pm(DARK, [(x0, 63)] + top + [(x0 + side * w, 63)], "marée"),
                Pm(MUD, [top[1], top[2], top[3], crest, (crest[0] + side * 3, crest[1] + 2), top[5], (top[4][0], top[4][1] + 2)], "marée : crête"),
                Tm(1, SHEEN, [top[2], top[3], crest], "marée : reflet"),
                Em(DARK, crest[0] + side * 2 - 1, crest[1] - 3, crest[0] + side * 2 + 1, crest[1] - 1, "marée : goutte")]
    return out


class MereVase(Bete):
    ID = "mere_vase"
    REGION = "lacs"
    W, H = 112, 64
    BOX = (26, 24, 86, 64)                 # x 26..86, y 24..64: pivot [56, 64]
    MARKS = MARKS
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        first = lambda ms: sorted(ms, key=lambda m: m[0] not in (JAW, "gosier"))  # noqa: E731  the jaw opens before the body moves
        F = lambda moves=(), **kw: self.f(moves=first(list(moves)), **kw)  # noqa: E731
        swell = lambda sx, sy: [(BODY, scale(PIVOT, sx, sy))]  # noqa: E731
        rise = lambda deg: along(BACK, (97, 40), 0, -deg * 0.9, 1.3)  # noqa: E731
        rear = lambda deg: [(ARMLESS, rise(deg)), ("bras", where(lambda x, y: y < 59, rise(deg)))]  # noqa: E731
        gape = lambda deg: [(JAW, turn(HINGE, deg)), ("gosier", turn(HINGE, deg * 0.5))]  # noqa: E731
        throat = lambda k: [("machoire : gorge", scale((84, 55), 1 + 0.1 * k, 1 + 0.35 * k))]  # noqa: E731
        drip = lambda k: [("coulure", move(0, k))]  # noqa: E731
        lean = lambda dx: [(BODY, where(lambda x, y: y < 56, move(dx, 0)))]  # noqa: E731
        idle = [F(), F(moves=swell(1.01, 1.03) + drip(1)), F(moves=swell(1.02, 1.05) + throat(0.6) + drip(1), coeur=1),
                F(moves=swell(1.01, 1.03) + drip(2)), F(moves=throat(0.3) + drip(2)), F(moves=drip(1))]
        walk = [F(moves=lean(2) + [("bras", where(lambda x, y: y > 59, move(3, -1)))]), F(moves=lean(3) + swell(1.04, 0.97)),
                F(moves=lean(2) + swell(1.06, 0.95) + drip(1)), F(moves=[("cuisse", move(3, 0))] + swell(1.02, 1.0)),
                F(moves=[("cuisse", move(2, -1))] + drip(2)), F()]
        tele = [F(moves=rear(6) + swell(1.03, 1.05)), F(moves=rear(12) + swell(1.05, 1.08) + gape(6), coeur=1),
                F(moves=rear(18) + swell(1.07, 1.1) + gape(10) + drip(1), coeur=2), F(dx=-1, moves=rear(20) + swell(1.08, 1.12) + gape(10), coeur=2)]
        flat = swell(1.12, 0.84)
        attack = [F(moves=rear(6), coeur=2), F(moves=flat, coeur=1, add=eclabousse(0.3)), F(moves=swell(1.08, 0.9), add=eclabousse(0.7)),
                  F(moves=swell(1.02, 0.97), add=eclabousse(1.0)[::2])]
        ball = lambda x, y: [Em(DARK, x - 3, y - 3, x + 3, y + 3, "boule"), Em(MUD, x - 2, y - 3, x + 1, y, "boule : haut"),  # noqa: E731
                             Px(SHEEN, (x - 1, y - 2), "boule : reflet")]
        tc = [F(moves=throat(0.5)), F(moves=throat(1) + rear(3), coeur=1), F(moves=throat(1.5) + rear(5) + gape(6), coeur=2, add=ball(89, 53)),
              F(dx=-1, moves=throat(1.6) + rear(6) + gape(8), coeur=2, add=ball(89, 53))]
        crachat = [F(dx=2, moves=gape(22) + lean(2), coeur=1, add=ball(102, 48)), F(dx=1, moves=gape(14) + lean(1), add=[Px(MUD, (108, 50), "bave")]),
                   F(moves=gape(4))]
        crouch = lambda k: swell(1 + 0.06 * k, 1 - 0.12 * k)  # noqa: E731
        tb = [F(moves=crouch(0.5)), F(moves=crouch(1), coeur=1), F(moves=crouch(1.5), coeur=2), F(dx=-1, moves=crouch(1.6), coeur=2)]
        dangle = [("bras", where(lambda x, y: y > 58, move(2, 3))), ("cuisse", move(-1, 2)), ("pied", move(-2, 2))]
        bond = [F(dy=-3, moves=swell(0.92, 1.14) + rear(8), coeur=1, add=eclabousse(0.4)[-1:]),
                F(dy=-9, hide="flaque", moves=swell(0.95, 1.08) + rear(4) + dangle), F(dy=-10, hide="flaque", moves=swell(0.98, 1.04) + rear(-4) + dangle + drip(3)),
                F(dy=-5, hide="flaque", moves=rear(-8) + dangle + drip(3)), F(moves=swell(1.14, 0.82), coeur=1, add=eclabousse(0.4)),
                F(moves=swell(1.05, 0.93), add=eclabousse(0.9))]
        sink = lambda k: swell(1 + 0.08 * k, 1 - 0.1 * k)  # noqa: E731
        puddle = lambda w: [Em(DARK, 56 - w, 60, 56 + w, 63, "marée"), Tm(1, SHEEN, [(56 - w + 6, 61), (56 - w // 2, 61)], "marée : reflet")]  # noqa: E731
        tm = [F(moves=sink(0.4), under=puddle(40)), F(moves=sink(0.8), coeur=1, under=puddle(44)), F(moves=sink(1.2) + drip(2), coeur=1, under=puddle(48)),
              F(moves=sink(1.6) + drip(3), coeur=2, under=puddle(48)), F(dx=1, moves=sink(1.8) + drip(3), coeur=2, under=puddle(50))]
        maree = [F(moves=sink(1.8), coeur=2, under=puddle(50), add=vague(8)), F(moves=sink(1.4), coeur=1, under=puddle(50), add=vague(16)),
                 F(moves=sink(0.8), under=puddle(50), add=vague(12)), F(moves=sink(0.3), add=vague(5))]
        slump = swell(1.04, 0.92) + gape(8) + drip(3)
        recover = [F(moves=slump, coeur=1), F(dy=1, moves=slump), F(moves=swell(1.02, 0.96) + gape(4) + drip(2))]
        roar = [F(moves=crouch(0.5)), F(moves=rear(10) + gape(14)), F(moves=rear(16) + gape(26) + throat(1), coeur=2, add=[Px(MUD, (100, 40), "bave")]),
                F(dx=1, moves=rear(16) + gape(28) + throat(1.3), coeur=2, add=eclabousse(0.2)), F(moves=rear(10) + gape(18), coeur=1), F()]
        hurt = [F(dx=-2, coeur="h", moves=swell(1.03, 0.95), add=gouttes(MUD, [(40, 24), (70, 22)])), F(dx=-1)]
        grey = {"corps : lumière": MUD, "corps : reflet mouillé": MUD, "corps : reflet de tête": MUD, "oeuf": "#574c5b", "machoire : gorge": "#574c5b"}
        melt = lambda k: swell(1 + 0.07 * k, 1 - 0.22 * k)  # noqa: E731
        remains = [Em(DARK, 18, 59, 98, 63, "flaque"), Em(MUD, 30, 59, 60, 61, "flaque : dos"), Tm(1, SHEEN, [(36, 60), (48, 60)], "flaque : reflet")]
        eggs_left = [Em("#574c5b", x - 1, 58, x + 2, 60, "oeuf") for x in (44, 58, 70)] + [Em("#4e6a24", 62, 59, 65, 61, "coeur éteint")]
        death = [F(dx=-2, coeur="h", moves=rear(6) + gape(14)), F(coeur=-1, moves=gape(20) + melt(0.3) + drip(3)),
                 F(coeur=-1, cols=grey, moves=melt(0.8) + drip(4) + gape(10), under=puddle(48)),
                 F(coeur=-2, cols=grey, moves=melt(1.5) + drip(4), under=puddle(48)),
                 F(coeur=-2, cols=grey, moves=melt(3.2), under=puddle(48)),
                 self.vide(remains + eggs_left + gouttes(MUD, [(24, 56), (88, 55)])), self.vide(remains + eggs_left)]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=7, events=[(2, "footstep"), (5, "footstep")]),
            clip("telegraph", tele, durations=[0.14, 0.15, 0.16, 0.18]),
            clip("attack", attack, durations=[0.05, 0.08, 0.09, 0.08], events=[(1, "hit")]),
            clip("telegraph_crachat", tc, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("crachat", crachat, durations=[0.07, 0.08, 0.1], events=[(0, "fire")]),
            clip("telegraph_bond", tb, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("bond", bond, durations=[0.18, 0.3, 0.3, 0.2, 0.2, 0.22], events=[(4, "hit")]),
            clip("telegraph_maree", tm, durations=[0.16, 0.17, 0.18, 0.19, 0.2]),
            clip("maree", maree, durations=[0.1, 0.12, 0.13, 0.15], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=7),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.14, 0.16, 0.24, 0.4]),
        ]


emit(MereVase, __name__)
