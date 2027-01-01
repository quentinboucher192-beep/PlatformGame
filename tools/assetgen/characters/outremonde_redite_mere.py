"""Outremonde, le Cœur de l'Outremonde (a champion): La Redite-Mère (88x100, box 36x54), all the Heart remembers of those who
passed, knotted into one tall figure of pale threads (white, violet, pink). A knot of threads for a head, a pale mask with two
hollow eyes, three frayed ends rising from it (they bristle in every announce); a long robe of dark weave that the room shows
through (it is wound of threads, open between them), its hem frayed into loose ends that drift; two arms of twisted thread
ending in knotted hands; the orchid heart hung in the middle of its breast. It glides on the ground (walk), strikes again with
the steps it remembers, comes undone into threads and knots itself again elsewhere (fondu, also its twins), and pale souls
come out of its hands (souvenir: the souls that follow, the ring, the thread of memory). Drawn by the kit om_kit_coeur (pieces
of om_kit_coeur_vol)."""
from om_kit_coeur_vol import *  # noqa: F401,F403

ROBE_THREADS = (("blanc", 36, 30), ("violet", 40, 36), ("blanc", 44, 44), ("violet", 48, 52), ("blanc", 52, 58))
HEM = [(30, "violet"), (35, "blanc"), (40, "violet"), (45, "blanc"), (50, "violet"), (55, "blanc"), (59, "violet")]


def corps(ph=0.0, crete=0.0, arms=0.0, raise_=0.0, dull=False, lean=0.0):
    """Its marks: `ph` the phase of the drift of its hem; `crete` 0 lying .. 1 bristling; `arms` 0 hanging .. 1 held forward (to
    the right); `raise_` 0..1 the arms lifted; `lean` pixels its top leans forward."""
    pale = PALE if not dull else [STONE[1], STONE[1], STONE[2], STONE[2], STONE[3]]
    white = THREADS["blanc"] if not dull else STONE[1]
    violet = THREADS["violet"] if not dull else STONE[2]
    col = {"blanc": white, "violet": violet}
    out = []
    rose = FLESH[1] if not dull else STONE[2]
    col["rose"] = rose
    L = lean
    # the veil falling from its head to the ground behind it, open between its threads
    out += [Pm(STONE[2], [(41 + L, 38), (47 + L, 38), (58 + L * 0.6, 56), (66, 92), (62, 95), (26, 95), (22, 92), (30 + L * 0.6, 56)], "voile"),
            XEm(26, 80, 28, 90, "jour"), XEm(60, 78, 62, 90, "jour"), XEm(30, 66, 31, 74, "jour"), XEm(57, 64, 58, 72, "jour")]
    for k, (x1, name) in enumerate(((23, "violet"), (29, "rose"), (59, "rose"), (65, "violet"))):
        x0 = 41 + L + (k // 2) * 6
        pts = [(round(x0 + (x1 - x0) * t + 1.2 * math.sin(ph * 0.5 + 5 * t + k)), round(40 + 54 * t)) for t in (0, 0.2, 0.4, 0.6, 0.8, 1.0)]
        out.append(Tm(1, col[name] if name != "violet" else pale[3], pts, "voile : fil"))
    # the frayed ends of the hem, drifting
    for k in range(11):
        x = 24 + 4 * k
        name = ("violet", "blanc", "rose")[k % 3]
        sw = 2.0 * math.sin(ph + 0.9 * k)
        out.append(Tm(1, col[name], [(x, 93), (round(x + sw * 0.5), 96), (round(x + sw), 99)], "ourlet"))
    # the robe: a dark weave open between its threads
    out += [Pm(STONE[3], [(38 + L, 55), (50 + L, 55), (55 + L * 0.5, 70), (60, 94), (28, 94), (33 + L * 0.5, 70)], "robe"),
            Pm(STONE[2], [(41 + L, 57), (46 + L, 57), (48 + L * 0.5, 70), (50, 92), (37, 92), (39 + L * 0.5, 70)], "robe : pli"),
            XEm(34, 77, 36, 89, "jour"), XEm(42, 81, 43, 91, "jour"), XEm(51, 78, 53, 89, "jour"), XEm(56, 87, 57, 92, "jour")]
    for name, x0, x1 in ROBE_THREADS:  # the threads that wind down it, waving
        pts = []
        for j in range(8):
            t = j / 7
            y = 56 + 38 * t
            x = x0 + L * (1 - t) + (x1 - x0) * t * 1.0 + 1.2 * math.sin(ph * 0.5 + 6 * t + x0)
            pts.append((round(x), round(y)))
        out.append(Tm(1, col[name], pts, "robe : fil"))
    out += [Tm(1, pale[1] if not dull else STONE[1], [(32 + L * 0.5, 70), (56 + L * 0.5, 70)], "ceinture")]
    if not dull:
        out += fils((33 + L * 0.5, 71), (55 + L * 0.5, 71), ("violet", "blanc"), w=1, label="ceinture", waves=3, amp=1.0)
    # the breast, the heart hung in it
    out += [Em(STONE[3], 37 + L, 54, 51 + L, 66, "buste"), Em(pale[3], 38 + L, 55, 50 + L, 60, "buste : épaules")]
    # the arms and the hands
    for s in (-1, 1):
        sh = (44 + L + 6 * s, 57)
        if s > 0:
            hand = (50 + L + 4 * (1 - arms) + 14 * arms, 76 - 12 * arms - 14 * raise_)
        else:
            hand = (38 + L - 4 * (1 - arms) + 18 * arms, 76 - 8 * arms - 14 * raise_)
        elbow = ((sh[0] + hand[0]) / 2 + 3 * s * (1 - arms), (sh[1] + hand[1]) / 2 + 2)
        pts = [sh, (round(elbow[0]), round(elbow[1])), (round(hand[0]), round(hand[1]))]
        out += [Tm(3, pale[4], pts, "bras"), Tm(1, pale[2] if s > 0 else pale[3], pts, "bras : fil"),
                Tm(1, white, [(round(elbow[0]), round(elbow[1])), (round(hand[0]), round(hand[1]))], "bras : fil")]
        hx, hy = round(hand[0]), round(hand[1])
        out += [Em(pale[2], hx - 2, hy - 2, hx + 2, hy + 2, "main"), Em(pale[0], hx - 1, hy - 2, hx, hy - 1, "main : éclat")]
    out += coeur_en((round(44 + L * 0.8), 62), 3)
    # the head: a hood of threads, a pale mask, two hollow eyes
    hx = 44 + L * 1.2
    out += [Pm(STONE[2], [(hx - 7, 53), (hx - 7, 43), (hx - 3, 38), (hx + 3, 38), (hx + 7, 43), (hx + 7, 53)], "capuche"),
            Tm(1, violet, [(hx - 7, 52), (hx - 7, 43), (hx - 3, 38), (hx + 3, 38), (hx + 7, 43), (hx + 7, 52)], "capuche : fil"),
            Em(STONE[3], hx - 5, 41, hx + 5, 53, "tête"), Em(pale[3], hx - 4, 42, hx + 4, 52, "masque"),
            Em(pale[0] if not dull else STONE[1], hx - 3, 42, hx + 3, 48, "masque : clair"),
            Em(CHAMBRE, hx - 2, 45, hx - 1, 47, "oeil"), Em(CHAMBRE, hx + 1, 45, hx + 2, 47, "oeil"),
            Tm(1, rose, [(hx - 4, 50), (hx, 52), (hx + 4, 50)], "tête : fil")]
    for k, name in enumerate(("violet", "blanc", "violet")):  # the frayed ends of its head
        base = (round(hx - 3 + 3 * k), 38)
        lie = (base[0] - 7 + k, base[1] + 3 + k)
        up = (base[0] - 3 + 3 * k, base[1] - 7 - (k == 1) * 2)
        tip = mix([lie], [up], crete)[0]
        mid = ((base[0] + tip[0]) / 2 - 1, (base[1] + tip[1]) / 2 - 1)
        out.append(Tm(1, col[name], [base, (round(mid[0]), round(mid[1])), (round(tip[0]), round(tip[1]))], "crête"))
    return out


def fils_libres(k, seed=0, y0=40, n=7):
    """Loose threads drifting up from where it comes undone (k 0 .. 1: how far they have gone)."""
    out = []
    for i in range(n):
        x = 30 + 5 * i + (seed * 3 + i * 7) % 5
        y = round(y0 + 44 * ((i * 37 + seed * 11) % 10) / 10 - 18 * k)
        a = 3 * math.sin(i + seed + 2 * k)
        out.append(Tm(1, THREADS[("blanc", "violet")[i % 2]] if i % 3 else HEART[1], [(x, y), (round(x + a), y - 4), (round(x + a * 0.3), y - 8)], "fil libre"))
    return out


def ames(i, n=2):
    """The pale souls that come out of its hands, flying to the right."""
    out = []
    for k in range(n):
        x = min(80, 64 + 7 * i + 4 * k)
        y = 58 - 9 * k + round(2 * math.sin(i + k))
        out += ame((x, y), i + 2 * k, s=1.0 if k else 1.2)
    return out


class RediteMere(Volant):
    ID = "redite_mere"
    W, H = 88, 100
    BOX = (26, 46, 62, 100)                 # x 26..62, y 46..100: pivot [44, 100]
    MARKS = corps()

    def rangees(self):
        F = self.f

        def fr(ph=0.0, crete=0.0, arms=0.0, raise_=0.0, dull=False, lean=0.0, **kw):
            return F(marks=corps(ph, crete, arms, raise_, dull, lean), **kw)
        melt = lambda k: {"*": k}  # noqa: E731
        idle = [fr(TAU * i / 6, coeur=1 if i == 1 else 0, dy=(0, 0, -1, -1, 0, 0)[i], lean=(0, 0, 0.5, 1, 0.5, 0)[i]) for i in range(6)]
        walk = [fr(TAU * i / 6, lean=1.5, dy=(0, -1, -1, 0, -1, -1)[i], arms=0.1 * (i % 3)) for i in range(6)]
        tele = [fr(0.0, crete=0.5, arms=0.2, raise_=0.2, lean=-1), fr(0.5, crete=1, coeur=1, arms=0.3, raise_=0.5, lean=-2),
                fr(1.0, crete=1, coeur=2, arms=0.3, raise_=0.8, lean=-2), fr(1.0, crete=1, coeur=2, arms=0.3, raise_=0.8, lean=-2, dx=tremble(3, 4))]
        attack = [fr(1.5, crete=1, coeur=2, arms=1.0, lean=4, dx=3, add=[Tm(1, PALE[2], [(70, 48), (76, 60), (72, 72)], "traînée")]),
                  fr(2.0, crete=1, coeur=1, arms=0.8, lean=3, dx=2), fr(2.5, arms=0.4, lean=1, dx=1), fr(3.0), fr(3.5)]
        tfo = [fr(0.0, crete=0.5, raise_=0.3, add=fils_libres(0.0, 0, 60, 3)), fr(0.5, crete=1, coeur=1, raise_=0.5, keep=melt(0.8), add=fils_libres(0.2, 1, 56, 4)),
               fr(1.0, crete=1, coeur=2, raise_=0.6, keep=melt(0.6), add=fils_libres(0.4, 2, 52, 6)),
               fr(1.5, crete=1, coeur=2, raise_=0.6, keep=melt(0.4), dx=tremble(3, 4), add=fils_libres(0.6, 3, 50, 7))]
        fondu = [fr(2.0, coeur=2, keep=melt(0.15), add=fils_libres(0.8, 4, 48, 8)), fr(2.5, coeur=2, keep=melt(0.1), add=fils_libres(1.0, 5, 46, 8)),
                 fr(3.0, coeur=1, keep=melt(0.45), add=fils_libres(0.6, 6, 50, 6)), fr(3.5, coeur=1, keep=melt(0.8), add=fils_libres(0.3, 7, 56, 3)), fr(4.0)]
        tso = [fr(0.0, crete=0.5, arms=0.4, raise_=0.2), fr(0.5, crete=1, coeur=1, arms=0.7, raise_=0.3),
               fr(1.0, crete=1, coeur=2, arms=1.0, raise_=0.3, add=ames(0, 1)), fr(1.0, crete=1, coeur=2, arms=1.0, raise_=0.3, dx=tremble(3, 4), add=ames(0, 1))]
        souvenir = [fr(1.0 + 0.5 * i, crete=1, coeur=2 if i % 2 == 0 else 1, arms=1.0, raise_=0.3 + 0.1 * (i % 2), add=ames(i + 1, 2)) for i in range(4)]
        recover = [fr(0.0, coeur=1, lean=-2, dy=1), fr(0.5, lean=-1, dy=1), fr(1.0)]
        roar = [fr(0.0), fr(0.5, crete=1, coeur=1, raise_=0.6, lean=-1), fr(1.0, crete=1, coeur=2, raise_=1.0, lean=-2, add=fils_libres(0.3, 1, 56, 5)),
                fr(1.5, crete=1, coeur=2, raise_=1.0, lean=-2, add=fils_libres(0.6, 2, 52, 6)), fr(2.0, crete=0.5, coeur=1, raise_=0.4), fr(2.5)]
        hurt = [fr(0.0, dx=-2, coeur="h", lean=-3, add=miettes(PALE[0], [(30, 40), (58, 42)])), fr(0.5, dx=-1, lean=-1)]
        sink = lambda k: [("*", chain(scale((44, 100), 1.0 + 0.06 * k, 1.0 - 0.12 * k)))]  # noqa: E731
        death = [fr(0.0, dx=-2, coeur="h", crete=1, raise_=0.6, add=[fente([(44, 56), (44, 90)], CHAMBRE)]),
                 fr(0.5, dull=True, coeur=-1, moves=sink(1), add=fils_libres(0.2, 1, 56, 5)),
                 fr(1.0, dull=True, coeur=-1, moves=sink(2), keep=melt(0.8), add=fils_libres(0.4, 2, 54, 6)),
                 fr(1.5, dull=True, coeur=-2, moves=sink(3), keep=melt(0.6), add=fils_libres(0.6, 3, 52, 7)),
                 fr(1.5, dull=True, coeur=-2, moves=sink(4), keep=melt(0.35), add=fils_libres(0.8, 4, 50, 5)),
                 self.vide(poussiere(STONE[2], [(34, 99), (48, 99)])
                           + [Tm(1, THREADS[n], [(28 + 9 * i, 98), (34 + 9 * i, 97)], "fil") for i, n in enumerate(("blanc", "violet", "blanc", "violet"))])]
        return [
            clip("idle", idle, durations=[0.25, 0.12, 0.18, 0.25, 0.18, 0.3]),
            clip("walk", walk, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_fondu", tfo, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("fondu", fondu, durations=[0.1, 0.12, 0.1, 0.1, 0.1]),
            clip("telegraph_souvenir", tso, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("souvenir", souvenir, fps=10, loop=True, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.12, 0.14, 0.16, 0.2, 0.24, 0.4], loop=False),
        ]


emit(RediteMere, __name__)
