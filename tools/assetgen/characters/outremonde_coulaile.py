"""Outremonde, la Forge noyée: the Coulaile (60x50, box 24x22), a flying ladle: a round foot, a wide handle, a beak in front, two fins of mill scale."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["forge"]
MID = (30, 33)  # what the ladle tilts round, unless the pose says otherwise
POUCH = [(16, 30), (46, 30), (43.5, 34), (42.5, 38.5), (40, 42), (35.5, 45), (24.5, 45), (20, 42), (17.5, 38)]
ARCH = [(18, 31), (17, 25), (17.3, 19.5), (19.6, 15.2), (24, 11.8), (30, 10.5), (36, 11.8), (40.4, 15.2), (42.7, 19.5), (43, 25), (42, 31)]
# the crest, near blade then far one: where it stands on the arch, lying, erect
CREST = [((27, 11), [(28, 11), (20, 8), (23, 13)], [(27, 11), (24, 4), (32, 10)]),
         ((21, 14), [(22, 14), (13, 12), (18, 19)], [(21, 15), (14, 5), (26, 12)])]
# the fins: a dark feather behind, a light one before, a scale on their root; from their pin, x outwards, y down. Each: open, folded (rear), folded (front)
PINS = [(18.5, 30.5), (42.5, 30.5)]
FINS = [([(0, 2), (7, 1.5), (13, -2.5), (16, -10.5), (9, -7), (1, -2)], [(-2, 6), (0, 10), (4, 13.5), (8.5, 14.5), (6, 8), (1, 1)],
         [(-5, 5), (-5, 12), (-3, 14.5), (1, 15.2), (1.5, 11), (-2, 3)]),
        ([(0.5, 1), (8, -4.5), (12, -11), (13, -19.5), (6, -13.5), (1, -4)], [(-1, 4), (3, 7.5), (6.5, 9.5), (11, 9), (6.5, 3), (1, -1)],
         [(-4, 5), (-3, 11), (0, 12.8), (4, 13.5), (2.6, 9.5), (-1, 4)]),
        ([(0, 1.5), (4.5, -0.5), (6.5, -5.5), (2.5, -6.5), (0.5, -3)], [(-1, 3), (2, 5), (5, 5), (4, 1), (1, -1)], [(-3, 3), (-2, 6), (-1, 7), (-1, 4), (-2, 1)])]


class CPose(Pose):
    # tilt: the whole ladle, round `mid` (+: it pours); arch, tall: the handle's own tilt and height; lean: its top aside; sweep: the crest turned on its feet
    # beat: the fins' angle, 0 open at 45 degrees, + down; trail: the low feather's own; fold: 1 against the ladle; far: the second blade's length
    # squash: its foot crushed; lip: the slag that lights the rim; bare: the handle gone; nib: the beak's end moved; low: where the fins touch the ground; apart: the blades' feet so far from each other; run: (thread's width, puddle's, phase); drop: a lone drop
    DEFAULTS = dict(dx=0, dy=0, tilt=0.0, mid=MID, arch=0.0, tall=1.0, lean=0.0, sweep=0.0, far=1.0, apart=0.0, low=46, bare=False, beat=0.0, trail=0.0, fold=0.0, up=0.0, glow=0.0,
                    heat=0.0, eye=1.0, squash=0, lip=False, nib=(0, 0), crack=False, cold=False, chips=False, dust=None, run=None, drop=None)


class Coulaile:
    ID = "coulaile"
    REGION = "forge"
    W, H = 60, 50
    BOX = (18, 25, 42, 47)

    def fin(self, cv, p, k, base=None):
        """One fin, two feathers and the scale on their root. It beats round its pin but never turns with the ladle; near the side of the frame it shortens."""
        x0, y0 = base or PINS[k]
        side = 2 * k - 1
        layers = []
        for j, (open_, *shut) in enumerate(FINS):
            beat = p.beat + p.trail * (j == 0)
            at = frame((0, 0), min(beat, (0.3, 0.6)[j > 0] + min(0.2, p.tilt)) if k else beat)  # the front one stays above the beak
            layers.append([lerp2(at(*q), w, p.fold) for q, w in zip(open_, shut[k])])
        reach = max(x for pts in layers for x, _ in pts)
        thin = min(1.0, (56.6 - x0 if k else x0 - 3.4) / reach)
        flat = min(1.0, (p.low - y0) / max(1.0, max(y for pts in layers for _, y in pts)))
        layers = [[(x0 + side * x * thin, y0 + y * (flat if y > 0 else 1)) for x, y in pts] for pts in layers]
        cv.part()
        under = None
        for pts, tone, rib in zip(layers, (3 - k, 2 - k, 1), (2 - k, 0, None)):
            if under is not None:  # the shadow it throws on the one below
                cv.tpoly([(x + 0.4 * side, y + 1.2) for x, y in pts], P.scale, flat=T[4], decal=True, clip=under)
            mask = cv.tpoly(pts, P.scale, flat=T[tone])
            under = mask if under is None else under | mask
            if rib is not None:
                root = lerp2(pts[0], pts[-1], 0.5)
                cv.tline(lerp2(root, pts[3], 0.35), lerp2(root, pts[3], 0.9), P.scale, T[rib], decal=True)

    def handle(self, cv, p, tilt=0.0):
        """THE VOID: the arch, and the crest on it. `tilt`: the ladle's, that carries its two feet; its height leans by p.arch."""
        c, s, a = math.cos(tilt), math.sin(tilt), p.arch

        def at(x, y):
            u, v = x - 30, (31 - y) * p.tall
            return 30 + u * c + v * math.sin(a) + p.lean * v / 21, 31 + u * s - v * math.cos(a)
        bar(cv, [at(*q) for q in ARCH], 2.4, P.iron)
        blades = []
        for (foot, lie, stand), k in zip(CREST, (1.0, p.far)):
            f = frame(at(foot[0] - p.apart * (foot[0] < 25) / 2, foot[1] + p.apart * (foot[0] < 25)), a + p.sweep, k)
            blades.append([[f(x - foot[0], y - foot[1]) for x, y in tri] for tri in (lie, stand)])
        comb(cv, blades, p.up, P.blue)

    def pouch(self, cv, p):
        z, (nx, ny) = p.squash, p.nib
        shape = [(x + (z if x > 30 else -z) * (y > 37), y + z * (y < 34)) for x, y in POUCH]
        beak = casting(cv, [(40, 30 + z), (55 + nx, 29 + ny + z), (53 + nx, 33 + ny + z), (42, 38)], P.iron, pits=0, crown=0, side=0, shade=-1)
        cv.tpoly([(43, 33.6 + z), (54 + nx, 31.4 + ny + z), (53 + nx, 33.5 + ny + z), (42, 38)], P.iron, flat=T[2], decal=True)
        underglow(cv, beak, p.heat)
        casting(cv, shape, P.iron, heat=None, crown=0, pits=0)
        smooth = cv.inten.copy()
        body = casting(cv, shape, P.iron, heat=None, crown=0, seed=2)
        face = cv.poly_mask([cv.T(q) for q in ((30, 31.5), (43, 31.5), (43, 38), (30, 38))]) & body
        cv.inten[face] = smooth[face]  # no pit near the eyes: it would be one more
        cv.tpoly([(16, 31 + z), (22, 31 + z), (22.5, 38), (24.5, 42), (21, 42), (18, 38)], P.iron, flat=T[1], decal=True, clip=body)  # its lit flank
        underglow(cv, body, p.heat, 3.0)
        stain(cv, body, (39, 40), 2.0, P.scale, seed=4)
        for a, b, tone in (((16, 31.5), (45, 31.5), 3), ((16, 30.5), (46, 30.5), 0)):  # the lip, and its shadow
            cv.part(line=False)
            cv.tcapsule((a[0] + 0.5, a[1] + z), (b[0] - 0.5, b[1] + z), 0.5 + 0.4 * (tone == 0), None, P.iron, flat=T[tone])
        runnel(cv, (47.5, 30 + z), 4.5, P.slag, w=2.0, clip=beak)
        if p.lip:
            cv.tchain([(18, 29.5 + z), (44, 29.5 + z), (53.5 + nx, 29.4 + ny + z)], [0.55] * 3, P.acid, flat=T[2])
        for x, y in PINS:  # what the handle and the fins turn on
            cv.part()
            cv.tellipse((x, y + z), 1.7, 1.7, P.scale, flat=T[1])
        core(cv, (28, 36), 4, P.acid, pulse=p.glow, crack=p.crack)
        for x, w in ((35, 1), (40, 2)):  # the eyes, their lids low towards the beak
            bead(cv, (x, 34 + z), P.eye, w, 2, open=p.eye)
            if p.eye == 1 and w == 2:
                cv.tline((x - 0.5, 32.4 + z), (x + 1.4, 33.4 + z), P.iron, T[4], decal=True)

    def slag(self, cv, a, w, wide, t):
        """What it pours, from its beak `a` to the ground: a dark edge, a green body, a white-green thread that never breaks, a puddle `wide` across."""
        x, y = a[0] + 1.5, 45.9
        pts = [(a[0] + 1.5 * u * (2 - u) + 0.9 * u * math.sin(TAU * (0.9 * u - t)), a[1] + (y - 1 - a[1]) * u) for u in (i / 8 for i in range(9))]
        cv.part(line=False)
        for grow, m, tone in ((0.0, P.slag, 3), (-0.8, P.slag, 1), (None, P.acid, 1)):
            cap = lambda px, py: py <= y  # noqa: E731
            if grow is not None:
                cv.tellipse((x, y - 0.4), wide / 2 + grow * 1.5, 1.9 + grow, m, flat=T[tone], within=cap)
            cv.tchain(pts, [0.55 if grow is None else w / 2 + grow + 0.35 * math.cos(TAU * (i / 8 - t)) for i in range(9)], m, flat=T[tone], within=cap)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, rot=p.tilt, center=p.mid, offset=(p.dx, p.dy))
        way = cv.t_rot, cv.t_c, cv.t_off
        bases, foot, beak = [cv.T((x, y + p.squash)) for x, y in PINS], cv.T((30, 31 + p.squash)), cv.T((53.5 + p.nib[0], 30.5 + p.nib[1]))
        cv.t_rot, cv.t_c, cv.t_off = 0.0, (0, 0), (0, 0)
        for k in (0, 1):
            self.fin(cv, p, k, bases[k])
        cv.t_off = foot[0] - 30, foot[1] - 31
        if not p.bare:
            self.handle(cv, p, p.tilt)
        cv.t_off = 0, 0
        if p.run is not None:
            self.slag(cv, beak, *p.run)
        cv.t_rot, cv.t_c, cv.t_off = way
        self.pouch(cv, p)
        cv.t_rot, cv.t_c, cv.t_off = 0.0, (0, 0), (0, 0)
        if p.drop is not None:
            droplet(cv, p.drop, 1.2, P.slag, ang=PI / 2, tail=1.2)
        if p.dust is not None:
            for x, s in ((21, -1), (39, 1)):  # a low sheet that leaves its foot
                for i, r in enumerate((2.6, 2.0, 1.6)):
                    puff(cv, (x + s * (2.6 * i + 14 * p.dust), 44.9 - 0.8 * (i == 0)), r, P.steam, age=0.6 * p.dust, seed=3 + s + i)
        if p.chips:
            for x, y in ((13, 35), (10, 41), (16, 43)):
                cv.tcapsule((x, y), (x + 1, y - 0.6), 0.7, None, P.bare(P.scale), flat=T[1])
        return finish(chill(cv) if p.cold else cv)

    def lay(self, p, *parts, steam=None):
        """One frame of the end: `parts` name what lies there: 0 the rear half and its fin, 1 the front half and its fin, 2 the handle, 3 its top with the crest, 4 its front end."""
        rift = [(33.5, 20), (33.5, 33), (32.6, 36), (34.6, 39), (33, 42), (34, 50)]
        cuts = [[(-20, 20)] + rift + [(-20, 50)], [(80, 20)] + rift + [(80, 50)], None,
                [(0, 0), (34, 0), (33, 18), (26, 21), (0, 21)], [(36, 19), (50, 18), (50, 40), (36, 40)]]

        def half(k):
            def one(cv):
                self.fin(cv, p, k)
                self.pouch(cv, p)
                chill(cv)
            return one
        loose = lambda **kw: lambda cv: (self.handle(cv, CPose(far=0.7, **kw)), chill(cv))  # noqa: E731
        draws = [half(0), half(1), loose(tall=0.85, sweep=-0.35), loose(sweep=-0.75), loose()]
        img = over(*[shatter(self.W, self.H, draws[k], [(cuts[k], c, to, a)]) for k, c, to, a in parts])
        return img if steam is None else vapour(img, (32, 38), steam, P.steam, h=14, w=2.0)

    def clips(self):
        F = lambda **kw: self.draw(CPose(**kw))  # noqa: E731
        deg = PI / 180
        idle = [F(), F(beat=-0.06, lean=-0.5, up=0.06), F(beat=-0.12, trail=-0.05, glow=0.5, up=0.1, lean=-1), F(beat=0.25, trail=-0.1, up=0.06),
                F(dy=-1, beat=0.55, lean=1), F(beat=0.25, trail=0.12, lean=0.5, eye=0.0)]
        beats = (-0.12, 0.2, 0.62, 1.15, 0.75, 0.25)
        move = [F(tilt=8 * deg, arch=3 * deg, dx=0.2, beat=b, trail=0.5 * (beats[i - 1] - b), dy=(0.6, 0.6, -0.4, -1.4, -2.4, -0.4)[i], lean=(0.5, -1, -1.5, -0.5, 1, 1.5)[i],
                  drop=(30, 47.3) if i == 3 else None) for i, b in enumerate(beats)]
        tele = [F(lean=-1, up=0.5, glow=0.25, heat=0.2, beat=-0.1), F(fold=1, lean=-1, up=0.75, glow=0.5, heat=0.45), F(fold=1, up=1, glow=0.5, heat=0.7, lip=True),
                F(fold=1, dy=-2, up=1, glow=0.75, heat=1, lip=True, eye=0.5), F(fold=1, dx=1, dy=-2, up=1, glow=1, heat=1, lip=True, eye=0.5)]
        roar = [F(squash=2, tall=0.92, beat=0.95, up=0.7, glow=0.5, heat=1, dust=0.0, lean=1),
                F(tilt=-15 * deg, arch=-15 * deg, mid=(30, 45), dx=3, beat=0.5, up=0.8, glow=0.5, heat=1, dust=0.3),
                F(tilt=-20 * deg, arch=-20 * deg, mid=(30, 45), dx=4, dy=-1, beat=0.25, up=1, glow=0.75, heat=1, dust=0.6)]
        # it tilts, kicks back as the slag leaves it, sinks under its weight, comes back; its handle always a frame late
        special = [F(tilt=a * deg, arch=b * deg, lean=ln, dx=dx, dy=dy, tall=0.82, sweep=-16 * deg, far=0.65, apart=4, nib=(-2, -3), beat=bt, up=up, glow=g, heat=h, eye=e, run=run, lip=True)
                   for a, b, ln, dx, dy, bt, up, g, h, e, run in (
                       (22, 2, -1.5, 0, -4, 0.2, 0.9, 1, 1, 0.5, (2.4, 5, 0.0)), (32, 8, -1, -3, -5, 0.6, 1, 1, 1, 0.5, (4, 8, 0.2)),
                       (36, 16, 0.5, -2, -5, 0.95, 0.9, 0.75, 1, 0.5, (4.8, 12, 0.5)), (33, 15, 1.5, -2, -5, 0.7, 0.75, 0.75, 1, 0.5, (4, 12, 0.8)),
                       (25, 12, 1.5, -1, -4, 0.4, 0.6, 0.5, 0.6, 1.0, (2.4, 9, 0.1)))]
        special.append(F(tilt=20 * deg, arch=8 * deg, tall=0.95, dy=-1, up=0.5, glow=0.25, heat=0.3, beat=0.1, drop=(54.5, 44.5)))
        limp = dict(cold=True, glow=-1, eye=0.0, fold=1)
        halves = (0, (26, 38), (22, 39), -0.15), (1, (38, 38), (39, 39), 0.2)
        dead, down = CPose(low=42, **limp), CPose(low=36, **limp)
        return [
            clip("idle", idle, fps=8),
            clip("move", move, fps=12),
            clip("telegraph", tele, durations=[0.16] * 5),
            clip("roar", roar, durations=[0.1] * 3),
            clip("special", special, durations=[0.11] * 5 + [0.1], loop=False, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1, eye=0.0)), F(dx=1, up=0.5, glow=-0.5, eye=0.5, chips=True)], fps=12, loop=False),
            clip("death", [
                flash(F(eye=0.0)), F(crack=True, eye=0.0), F(far=0.7, **limp),
                over(F(tilt=40 * deg, dy=-4, dx=-2, bare=True, **limp), self.lay(dead, (2, (30, 20), (42, 14), 0.3))),
                self.lay(dead, (0, (26, 38), (24, 38.5), -0.05), (1, (38, 38), (38.5, 38), 0.08), (2, (30, 20), (32, 13), -0.15)),
                self.lay(down, *halves, (3, (24, 12), (13, 38), 0.3), (4, (43, 25), (51, 43), 1.3)), self.lay(down, *halves, (3, (24, 12), (13, 39.6), 0.5), (4, (43, 25), (51, 44), 1.55), steam=0.5)], fps=10, loop=False),
        ]


emit(Coulaile, __name__)
