"""Outremonde, les Conduits (2.248, a champion): La Murène de cuivre (136x64, box 60x26), an eel made of copper pipes joined by
iron flanges that swims in the air of the ducts. A head like a nozzle with a lower jaw, a gauge for an eye, a fin of pale blue
sparks along its back, its heart a pilot light in its middle pipe. It bites (the discharge paralyses), whips its tail, sweeps an
electric arc and throws sparks in a spiral. Drawn by the kit om_kit_conduits: its body is drawn again at each phase of its wave."""
from om_kit_conduits import *  # noqa: F401,F403

HEAD = (100, 32)


def vague(ph, amp=4.0, n=7, x0=24, x1=96, y=34):
    """The points of its spine: a wave of phase `ph` (radians) that grows toward the tail."""
    pts = []
    for i in range(n):
        t = i / (n - 1)
        pts.append((x0 + (x1 - x0) * t, y + amp * (1.0 - 0.7 * t) * math.sin(ph + 5.0 * t)))
    return pts


def corps(ph=0.0, amp=4.0, jaw=0.0, glow=0, arcs=True, head_dy=0.0):
    pts = vague(ph, amp)
    hx, hy = pts[-1][0] + 4, pts[-1][1] - 2 + head_dy
    out = []
    tail = pts[0]
    out += plaque([(tail[0] + 2, tail[1] - 2), (tail[0] - 12, tail[1] - 10), (tail[0] - 8, tail[1]), (tail[0] - 12, tail[1] + 9), (tail[0] + 2, tail[1] + 3)], CUIVRE, "nageoire")
    for i in range(len(pts) - 1):  # the pipes, thinner toward the tail, flanges at the joints
        w = 7 + i
        out += tuyau([pts[i], pts[i + 1]], w, CUIVRE, "tuyau%d" % i)
    for i in range(1, len(pts) - 1):
        x, y = pts[i]
        r = 4 + i // 2
        out += [Em(FER[3], x - 2, y - r - 1, x + 2, y + r + 1, "bride"), Em(FER[1], x - 1, y - r, x + 1, y, "bride : reflet")]
    if arcs:
        for i in range(1, len(pts) - 2):
            x, y = pts[i]
            r = 4 + i // 2
            out += arc_elec([(x + 2, y - r - 1), (x + 4, y - r - 5 - (i + glow) % 2), (x + 7, y - r - 2)], "crête")
    mx, my = pts[3]
    out += coeur_veilleuse((mx + 4, my), 3)
    out += plaque([(hx - 10, hy - 7), (hx + 8, hy - 5), (hx + 14, hy - 1), (hx + 14, hy + 2), (hx - 10, hy + 3)], CUIVRE, "tête")
    out += plaque([(hx - 6, hy + 3), (hx + 12, hy + 3 + jaw * 0.3), (hx + 10, hy + 7 + jaw), (hx - 6, hy + 8)], CUIVRE, "mâchoire")
    if jaw > 1:
        out += [Pm(NUIT[2], [(hx, hy + 2), (hx + 13, hy + 1), (hx + 11, hy + 3 + jaw)], "gueule"), Tm(1, FER[0], [(hx + 2, hy + 3), (hx + 11, hy + 3)], "dents")]
    out += jauge((hx, hy - 3), 2, "oeil", aiguille=60)
    out += [Em(VEILLE[2], hx + 13, hy - 1, hx + 15, hy + 1, "buse")]
    return out


class MureneCuivre(Conduite):
    ID = "murene_cuivre"
    W, H = 136, 64
    BOX = (34, 20, 94, 46)
    MARKS = corps()

    def rangees(self):
        F = self.f

        def fr(ph=0.0, amp=4.0, jaw=0.0, glow=0, head_dy=0.0, **kw):
            return F(marks=corps(ph, amp, jaw, glow, head_dy=head_dy), **kw)
        spark = lambda i: etincelle((60 + 9 * i, 14 + 3 * (i % 2)), VEILLE[1])  # noqa: E731
        idle = [fr(TAU * i / 6, glow=i) for i in range(6)]
        move_ = [fr(TAU * i / 6, amp=6.0, glow=i, dy=(1 if i % 3 == 0 else 0)) for i in range(6)]
        tele = [fr(0.0, 2.0, dx=-1), fr(0.5, 2.0, dx=-2, coeur=1), fr(1.0, 2.0, dx=-3, coeur=2), fr(1.0, 2.0, dx=-3, coeur=2, add=spark(0))]
        lash = lambda k: [(("tuyau0", "tuyau1", "nageoire"), turn((46, 34), k))]  # noqa: E731
        attack = [fr(2.0, 8.0, moves=lash(-30), coeur=2, add=[Tm(1, VAPEUR[0], [(8, 14), (4, 30), (10, 46)], "traînée")]), fr(2.6, 8.0, moves=lash(-20), coeur=1),
                  fr(3.2, 6.0, moves=lash(10)), fr(3.8, 4.0), fr(4.4, 4.0)]
        tpl = [fr(0.0, 2.0, jaw=2, head_dy=-1), fr(0.3, 2.0, jaw=4, head_dy=-2, coeur=1, dx=-2), fr(0.6, 2.0, jaw=6, head_dy=-2, coeur=2, dx=-3),
               fr(0.6, 2.0, jaw=6, head_dy=-2, coeur=2, dx=-4, add=spark(2))]
        plonge = [fr(TAU * i / 4, 2.0, jaw=6 - 2 * i, coeur=2 if i < 2 else 1, add=[Tm(1, VEILLE[1], [(14 - 2 * j, 24 + 6 * j), (26 - 2 * j, 24 + 6 * j)], "vitesse") for j in range(3)])
                  for i in range(4)]
        arcs = lambda i: arc_elec([(108, 30), (114, 24 + 3 * (i % 2)), (120, 30 - 2 * (i % 2)), (126, 26)], "décharge")  # noqa: E731
        ta = [fr(0.0, glow=1, add=spark(0)), fr(0.3, glow=2, coeur=1, add=spark(1) + spark(3)), fr(0.6, glow=3, coeur=2, add=spark(0) + spark(2) + spark(4)),
              fr(0.6, glow=4, coeur=2, dx=-1, add=spark(1) + spark(3) + spark(5))]
        arc = [fr(0.3 * i, jaw=3, glow=i, coeur=2 if i % 2 == 0 else 1, add=arcs(i) + spark(i)) for i in range(4)]
        recover = [fr(0.0, 2.0, dy=1, coeur=1), fr(0.4, 2.0, dy=2), fr(0.8, 2.0, dy=1)]
        roar = [fr(0.0), fr(0.5, 6.0, jaw=4, coeur=1), fr(1.0, 8.0, jaw=7, coeur=2, add=arcs(0) + spark(1) + spark(3)), fr(1.5, 8.0, jaw=7, coeur=2, add=arcs(1) + spark(2) + spark(4)),
                fr(2.0, 6.0, jaw=3, coeur=1), fr(2.5)]
        hurt = [fr(0.0, 2.0, dx=-2, coeur="h", add=miettes(CUIVRE[0], [(50, 20), (84, 24)])), fr(0.2, 2.0, dx=-1)]
        black = {("tuyau0", "tuyau1", "tuyau2", "tuyau3", "tuyau4", "tuyau5", "tête", "mâchoire"): CUIVRE[3]}
        death = [fr(0.0, 2.0, dx=-2, coeur="h", add=spark(1) + spark(3)),
                 F(marks=corps(0.0, 6.0, 4, arcs=False), coeur=-1, cols=black, tilt=10, dy=4),
                 F(marks=corps(0.4, 8.0, 5, arcs=False), coeur=-1, cols=black, tilt=20, dy=8, add=bouffee((64, 20), 5)),
                 F(marks=corps(0.8, 8.0, 6, arcs=False), coeur=-2, cols=black, tilt=30, dy=12, add=bouffee((60, 16), 6)),
                 F(marks=corps(0.8, 8.0, 6, arcs=False), coeur=-2, cols=black, tilt=34, dy=14),
                 F(marks=corps(0.8, 8.0, 6, arcs=False), coeur=-2, cols=black, tilt=34, dy=14, keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_plonge", tpl, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("plonge", plonge, fps=14, loop=True),
            clip("telegraph_arc", ta, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("arc", arc, fps=12, loop=True, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(MureneCuivre, __name__)
