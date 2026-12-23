"""Outremonde bestiary: the shared drawing kit and the sheet builder, one creature per script.

Run from the repository root:

    python3 tools/assetgen/characters/outremonde_<id>.py              x1: assets/sprites/enemies/<id>.png
                                                                      and assets/animations/<id>.json
        --assets DIR          the same two files under DIR instead of assets/ (a trial run)
        --scale 4 --out DIR   ONLY DIR/sprites/enemies/<id>.png, 4 times finer (or 2): the same drawing rendered
                              finer, checked against the x1; no JSON, never under assets/
        --contact FILE.png    also an enlarged contact sheet on the world's background: each clip's name and
                              frame count, the collision box and its ground line under the drawing (several creatures
                              at once: a folder instead, <id>.png each)
    python3 tools/assetgen/characters/outremonde_sheets.py [the same options] [id ...]
                              every creature (all the outremonde_*.py of this folder), or the ids given

A creature script, complete (copy it, change the drawing):

    \"\"\"Outremonde, les Racines suspendues: the Pousse (24x24, box 12x12), a sprout of bark that bites.\"\"\"
    from outremonde_common import *  # noqa: F401,F403

    P = PAL["racines"]


    class PPose(Pose):
        DEFAULTS = dict(dx=0.0, dy=0.0, tilt=0.0, b=0.0, step=None, glow=0.0, eye=1.0)


    class Pousse:
        ID = "pousse"            # sprites/enemies/pousse.png, animations/pousse.json
        W, H = 24, 24            # the frame
        BOX = (6, 12, 18, 24)    # the collision box in the frame (x0, y0, x1, y1): pivot = [(x0 + x1) // 2, y1]

        def draw(self, p):       # one frame, facing right, everything on the canvas
            cv = TCanvas(self.W, self.H, rot=p.tilt, center=(12, 22), offset=(p.dx, p.dy))
            for k, x in enumerate((9.5, 14.5)):
                gx, gy = gait(p.step, k * PI, 1.5, 1.5)
                leg(cv, (x, 19.5), (x + gx, 23.2 + gy), P.far(P.bark), r=0.8)
            body = blob(cv, [((12, 16 - p.b), 5.2, 4.6 + 0.4 * p.b, 0.0)], P.bark)
            moss(cv, body, P.moss, depth=2.0)
            leaf(cv, (11, 12.5 - p.b), -1.9 + 0.25 * p.b, 6.0, 1.7, P.leaf)
            heart(cv, (10.5, 18 - p.b), 1.5, P.sap, pulse=p.glow)
            eye(cv, (15, 15 - p.b), 1.0, P.eye, open=p.eye, lid=P.bark)
            return finish(cv)

        def clips(self):         # the rows of the sheet, in order
            F = lambda **kw: self.draw(PPose(**kw))  # noqa: E731
            fall = [F(tilt=0.6 * k, dy=1.5 * k, eye=0.0, glow=1 - k) for k in (0.5, 1.0)]
            return [
                clip("idle", [F(b=breath(i, 6), glow=breath(i, 6), eye=blink(i, 6)) for i in range(6)], fps=6),
                clip("walk", [F(step=TAU * i / 6, b=breath(i, 3), glow=0.4) for i in range(6)], fps=10,
                     events=[(0, "footstep"), (3, "footstep")]),
                clip("telegraph", [F(dx=-1.5 * windup(i, 4), tilt=-0.2 * windup(i, 4), glow=windup(i, 4), eye=0.5)
                                   for i in range(4)], durations=holds(4)),
                clip("attack", [F(dx=2.5 * strike(i, 4), tilt=0.15 * strike(i, 4), glow=1.0, eye=0.5)
                                for i in range(4)], durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "hit")]),
                clip("hurt", [flash(F(dx=-1.5, tilt=-0.2, eye=0.0)), F(dx=-0.5, tilt=-0.1, eye=0.5)],
                     durations=[0.08, 0.14]),
                clip("death", [flash(F(tilt=-0.2, eye=0.0))] + fall + spore_death(fall[-1], 4, P.sap),
                     durations=holds(7, 0.08, 0.14)),
            ]


    emit(Pousse, __name__)

A creature of the Conduits, complete (its own palette, pieces and death; copy it, change the drawing):

    \"\"\"Outremonde, les Conduits: the Coudard (32x24, box 18x14), a soft thing grown into a sleeve of copper.\"\"\"
    from outremonde_common import *  # noqa: F401,F403

    P = PAL["conduits"]


    class CPose(Pose):
        DEFAULTS = dict(dx=0.0, dy=0.0, tilt=0.0, b=0.0, step=None, glow=0.0, up=0.0, out=0.0, eye=1.0,
                        hiss=None, crack=False)


    class Coudard:
        ID = "coudard"
        REGION = "conduits"      # the background of its contact sheet
        W, H = 32, 24
        BOX = (7, 10, 25, 24)

        def draw(self, p):       # b: the breath, up: the crest, out: the head, glow: the heart
            cv = TCanvas(self.W, self.H, rot=p.tilt, center=(15, 21), offset=(p.dx, p.dy))
            y = 14.0 - 0.5 * p.b
            cilia(cv, (7.5, 20.5), (20.5, 20.5), 5, 3.5, P.flesh, step=p.step, foot=P.steel)
            belly(cv, (14, 18.5), 8.5, 3.0, P.flesh, folds=3, swell=p.b)
            crest(cv, [(8.5, y - 4.5), (12, y - 5), (15.5, y - 5)], p.up, 6.0, P.verdigris, tip=P.lichen, w=2.4,
                  stand=-PI / 2 - 0.25, sway=0.12 * p.b)
            pipe(cv, [(3, y + 1.5), (6, y + 0.5)], (2.0, 3.2), P.rust, gloss=0)       # the tail's plug
            back = pipe(cv, [(5.5, y), (18, y)], 4.5, P.copper)
            stain(cv, back, (7, y + 4), 2.0, P.rust, seed=4)
            flange(cv, (7.5, y), 0.0, 5.5, P.iron, patina=P.verdigris)
            lichen(cv, back, (16.5, y + 3), 1.4, P.lichen)
            head = (22.5 + p.out, y + 1.5 + 0.4 * p.b)
            _, mouth = bell(cv, (17, y), (20.5, y), 4.0, 6.0, P.copper, P.hole)
            blob(cv, [((20.5, y + 1), 2.6, 3.0, 0.0), (head, 3.4, 3.2, 0.0)], P.flesh)  # the head, out of the horn
            eye(cv, (head[0] + 0.4, head[1] - 0.4), 2.0, P.eye, open=p.eye, look=(0.6, 0.0), lid=P.flesh)
            gauge(cv, (13, y + 0.5), 3.0, P.pilot, pulse=p.glow, crack=p.crack)
            if p.hiss is not None:
                steam_jet(cv, (7.5, y - 5.5), -2.1, 5.0, p.hiss, P.steam, w=1.2, n=4)
            return finish(cv)

        def clips(self):
            F = lambda **kw: self.draw(CPose(**kw))  # noqa: E731
            tele = [dict(up=windup(i, 5), glow=windup(i, 5), out=-2.5 * windup(i, 5), dx=tremble(i, 5) - 1, eye=0.75,
                         hiss=i / 5 if i > 1 else None) for i in range(5)]
            dead = F(glow=-1.0, eye=0.0, out=-1.0, dy=1.0, up=-0.2)
            return [
                clip("idle", [F(b=breath(i, 6), glow=0.5 * breath(i, 6), out=0.6 * breath(i, 6), eye=blink(i, 6))
                              for i in range(6)], fps=6),
                clip("walk", [F(step=TAU * i / 6, b=ripple(i, 6, 1, 3), out=ripple(i, 6, 3, 3)) for i in range(6)], fps=10,
                     events=[(0, "footstep"), (3, "footstep")]),
                clip("telegraph", [F(**kw) for kw in tele], durations=holds(5, 0.12, 0.18)),
                clip("attack", [F(dx=2.5 * strike(i, 4), out=2.0 * strike(i, 4), up=1 - i / 3, glow=1 - i / 3, eye=1.0)
                                for i in range(4)], durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "hit")]),
                clip("hurt", [flash(F(dx=-1.0, eye=0.0, glow=-0.5)), F(dx=1.0, eye=0.5, glow=-0.5)], fps=12, loop=False),
                clip("death", [flash(F(eye=0.0)), F(crack=True, eye=0.0)] + [dead] + steam_death(dead, 4, P.steam),
                     fps=10, loop=False),  # the heart is out from frame 2
            ]


    emit(Coudard, __name__)

A creature of the Sables Creux, complete (its own palette, beds, crest, heart and death; copy it, change the drawing):

    \"\"\"Outremonde, les Sables creux: the Dunard (32x24, box 20x14), a digger under a shell of sandstone.\"\"\"
    from outremonde_common import *  # noqa: F401,F403

    P = PAL["sables"]


    class DPose(Pose):
        DEFAULTS = dict(dx=0.0, dy=0.0, b=0, step=None, glow=0.0, up=0.0, dig=0.0, eye=1.0, run=None, crack=False,
                        blow=None)


    class Dunard:
        ID = "dunard"
        REGION = "sables"        # the background of its contact sheet
        W, H = 32, 24
        BOX = (6, 10, 26, 24)

        def draw(self, p):       # b: the breath (0 or 1), up: the crest, dig: the shovel raised (-) or down (+), run: the sand
            cv = TCanvas(self.W, self.H, offset=(round(p.dx), round(p.dy)))
            b = round(p.b)
            for k, x in enumerate((12.0, 20.0, 9.0, 17.5)):  # the far paws, then the near ones
                gx, gy = gait(p.step, k % 3 * PI, 1.5, 1.5)
                leg(cv, (x, 17.5), (x + gx, 23 + gy), P.chitin if k > 1 else P.far(P.chitin), r=1.2, toe=1.2)
            blob(cv, [((13, 17.5 - 0.5 * b), 7.5, 3.6, 0.0), ((20, 15 - b), 4.0, 3.6, 0.0)], P.chitin)    # the soft beast under it
            rose(cv, [(7.5, 13 - b, 0.8), (10.5, 10.5 - b), (14.5, 9 - b)], p.up, 8.0, P.salt, w=3.0, lie=-PI + 0.5, stand=-1.9)
            shell = strata(cv, [((12, 13.5 - b), 8.0, 5.0, -0.12)], P.sandstone, seed=0)
            shovel(cv, (20, 15.5 - b), 0.15 + 0.6 * p.dig, 8.5, 8.0, P.sandstone, heel_w=0.6, seed=4, beds=0.0)      # the head
            bead(cv, (22, 13.5 - b + 0.5 * p.dig), P.eye, 1, 2, open=p.eye, socket=P.hole)
            cleft(cv, shell, (12, 14 - b), 4.5, 3.8, P.hole, seed=3, rays=2)
            fulgurite(cv, (12, 14 - b), 3.0, P.fulgur, pulse=p.glow, crack=p.crack, halo=False)
            if p.run is not None:
                trickle(cv, (4.5, 16 - b), 7 + b, p.run, P.dust, n=2)
            if p.blow is not None:
                spray(cv, (26, 23.5), 9.0, 9.0, p.blow, P.flare if p.blow == 0 else P.dust)
            return finish(cv)

        def clips(self):
            F = lambda **kw: self.draw(DPose(**kw))  # noqa: E731
            tele = [dict(up=windup(i, 4), glow=(0.3, 0.5, 0.75, 1.0)[i], dig=-windup(i, 4), dx=-1 + tremble(i, 4))
                    for i in range(4)]
            dead = F(glow=-1.0, eye=0.0, dy=1, up=0.2)
            return [
                clip("idle", [F(b=breath(i, 6), glow=0.5 * breath(i, 6), dig=0.25 * breath(i, 6), run=i / 6,
                                eye=blink(i, 6)) for i in range(6)], fps=6),
                clip("walk", [F(step=TAU * i / 6, b=i % 3 == 1, run=i / 6) for i in range(6)], fps=10,
                     events=[(0, "footstep"), (3, "footstep")]),
                clip("telegraph", [F(**kw) for kw in tele], durations=holds(4)),
                clip("attack", [F(dx=2 - i // 2, dig=1.0 - 0.3 * i, up=1 - i / 3, glow=1 - i / 3, blow=0.25 * i)
                                for i in range(4)], durations=[0.05, 0.08, 0.1, 0.12], events=[(0, "hit")]),
                clip("teleport_out", [burrow(F(dig=0.8), k, P.sandstone, spark=P.fulgur) for k in (0.25, 0.6, 0.9, 1.0)],
                     fps=12.5, loop=False),
                clip("hurt", [flash(F(dx=-1, eye=0.0)), F(dx=1, up=0.5, eye=0.5, glow=-0.5, run=0.3)], fps=12, loop=False),
                clip("death", [flash(F(eye=0.0)), F(crack=True, eye=0.0), dead] + sand_death(dead, 4, P.sandstone),
                     fps=10, loop=False),  # the heart is out from frame 2
            ]


    emit(Dunard, __name__)

A creature of the Forge noyée, complete (its own palette, castings, crest, core and quench; copy it, change the drawing):

    \"\"\"Outremonde, la Forge noyée: the Louchet (40x26, box 20x16), a small ladle that trots with its handle in the air.\"\"\"
    from outremonde_common import *  # noqa: F401,F403

    P = PAL["forge"]


    class LPose(Pose):
        DEFAULTS = dict(dx=0, dy=0, tilt=0.0, b=0.0, step=None, glow=0.0, up=0.0, heat=0.0, lean=0.0, eye=1.0, hit=None, crack=False,
                        chips=None, cold=False)


    class Louchet:
        ID = "louchet"
        REGION = "forge"         # the background of its contact sheet
        W, H = 40, 26          # 4 pixels of room on each side: its halves part there
        BOX = (10, 10, 30, 26)
        CREST = [([(9, 12), (1, 9), (6, 15)], [(9, 12), (6, 2), (5, 13)]),          # its two blades, lying then erect: on the
                 ([(6, 13), (1, 14), (6, 18)], [(6, 13), (1, 5), (5, 17)])]          # rump, both on the same side

        def draw(self, p):       # b: the breath, up: the crest, heat: the light from below, lean: the handle, glow: the heart
            cv = TCanvas(self.W, self.H, rot=p.tilt, center=(9, 25), offset=(p.dx + 4, p.dy))
            b = round(p.b)
            for k, x in enumerate((13.0, 23.5, 10.0, 21.0)):                         # the far legs, then the near ones
                gx, gy = gait(p.step, k % 3 * PI, 2.0, 1.5)
                bar(cv, [(x, 19), (x + 0.6 + gx, 25.5 + gy)], 2.0, P.iron, heat=p.heat if k > 1 else None, shade=k < 2)
            bail(cv, (9.5, 13 - b), (22.5, 13 - b), 9.5, P.iron, lean=p.lean)       # THE VOID: a wide arch
            body = casting(cv, [(5, 12 - b), (27, 12 - b), (24.5, 19 - b), (22, 21 - b), (10, 21 - b), (7.5, 19 - b)], P.iron,
                           heat=p.heat, belly=2.0)
            casting(cv, [(23, 12 - b), (31, 11 - b), (29, 14 - b), (24, 16 - b)], P.iron, pits=0, crown=0, side=0)   # the beak
            stain(cv, body, (8.5, 14 - b), 1.8, P.scale, seed=4)
            runnel(cv, (18.5, 13 - b), 4.0, P.slag, w=1.0, clip=body)
            comb(cv, [[[(x, y - b) for x, y in tri] for tri in blade] for blade in self.CREST], p.up, P.blue)
            core(cv, (13.5, 16.5 - b), 3.5, P.acid, pulse=p.glow, crack=p.crack)
            for x in (21, 25):
                bead(cv, (x, 15 - b), P.eye, 2, 2, open=p.eye)
            if p.hit is not None:                                                   # the frame of the blow, its sparks after
                burst(cv, (29.5, 21.5), 4, P.flare) if p.hit == 0 else sparks(cv, (29, 22), -0.8, p.hit, P.flare, n=4, r=7.0)
            if p.chips is not None:                                                 # the hurt: three flakes of mill scale
                trickle(cv, (8, 13), 11, p.chips, P.bare(P.scale), n=3, thread=0, drift=-4, tone0=1)
            return finish(chill(cv) if p.cold else cv)

        def clips(self):
            F = lambda **kw: self.draw(LPose(**kw))  # noqa: E731
            tele = [dict(up=(0.5, 0.8, 1, 1)[i], glow=(0.25, 0.5, 0.75, 1)[i], heat=windup(i, 4), tilt=-0.2 * windup(i, 4), dx=tremble(i, 4, 1),
                         lean=-3 * windup(i, 4), eye=0.5) for i in range(4)]
            dead = F(cold=True, glow=-1.0, eye=0.0, up=0.2)
            return [
                clip("idle", [F(b=breath(i, 4), glow=0.5 * breath(i, 4), lean=1.5 * sway(i, 4), up=0.12 * breath(i, 4), eye=blink(i, 4, 3))
                              for i in range(4)], fps=6),
                clip("walk", [F(step=TAU * i / 6, b=i % 3 == 1, lean=2 * sway(i, 6), up=0.1 * (i % 2)) for i in range(6)], fps=10,
                     events=[(0, "footstep"), (3, "footstep")]),
                clip("telegraph", [F(**kw) for kw in tele], durations=holds(4)),
                clip("attack", [F(dx=(0, -1, -1, 0)[i], tilt=(0.1, 0.05, 0, 0)[i], lean=(4, 3, -2, 1)[i], hit=i / 4, up=1 - i / 4,
                                  heat=1 - i / 3, glow=(1, 0.75, 0.5, 0)[i]) for i in range(4)], durations=[0.05, 0.05, 0.06, 0.08],
                     events=[(0, "hit")]),
                clip("hurt", [flash(F(dx=-1, eye=0.0)), F(dx=1, up=0.5, glow=-0.5, eye=0.5, chips=0.4)], fps=12, loop=False),
                clip("death", [flash(F(eye=0.0)), F(crack=True, eye=0.0), dead] + quench_death(dead, 4, P.steam), fps=10,
                     loop=False),  # cold from frame 2, then broken clean in two
            ]


    emit(Louchet, __name__)

A death of the Forge laid piece by piece (`shatter`), for every beast but the massive ones: `body` draws the beast on the canvas it is given (no TCanvas, no
`chill`, no `finish` in it), `draw(p)` calls it too, `lay` is one frame of the end (here of a pair of tongs; two frames: other places, then these):

    def body(self, cv, p):
        for shade, pts in ((1, [(14, 38), (20, 29), (32, 16), (27, 8)]), (0, [(26, 38), (20, 29), (8, 15), (13, 5)])):
            bar(cv, pts, 3, P.iron, heat=p.heat, shade=shade)

    def rivet(self, cv, p):
        roller(cv, (20, 29), 5, P.scale, hub=0)
        core(cv, (20, 29), 4, P.acid, pulse=p.glow)

    def lay(self, p, steam=None):
        D = lambda cv: (self.body(cv, p), chill(cv))                # what `shatter` draws once per piece: the whole beast, cold
        rear = [(0, 0), (20, 0), (20, 40), (0, 40)]                 # what a piece keeps: a polygon in the coordinates of `body`
        front = [(20, 0), (40, 0), (40, 40), (20, 40)]
        img = shatter(40, 40, D, [(rear, (12, 22), (21, 34), -1.5),  # turned by -1.5 round (12, 22), and that point carried to (21, 34)
                                  (front, (27, 22), (19, 33), 1.5)])
        alone = TCanvas(40, 40, offset=(12, 5))                     # a piece no cut must go through (a heart cut in two makes two holes): its own canvas
        self.rivet(alone, p)
        img = over(img, finish(chill(alone)))                       # so do pieces of different drawings: one `shatter` each, laid with `over`
        return img if steam is None else vapour(img, (20, 26), steam, P.steam)

A creature of the Lacs du dessous, complete (gills, two pockets, tuf and ebb; copy it, change the drawing):

    \"\"\"Outremonde, les Lacs du dessous: the Caillot (52x32, box 22x14), a slack drop of flesh under a hood of tuf. Its marks (P, T, E, px) are those of the style sheets.\"\"\"
    from outremonde_common import *  # noqa: F401,F403

    P = PAL["lacs"]


    class CPose(Pose):
        DEFAULTS = dict(dx=0, dy=0, b=0.0, flat=0.0, reach=0.0, nose=0.0, lift=0.0, glow=0.0, up=0.0, sway=0.0, drop=0.0, hit=None, crack=False, dead=False)


    class Caillot:
        ID = "caillot"
        REGION = "lacs"          # the background of its contact sheet
        W, H = 52, 32            # wide enough for the pose that reaches the farthest: 1 pixel stays empty at the left, the right and the top, outline included
        BOX = (13, 18, 35, 32)
        BODY = [(9, 31), (7, 25), (9, 17), (14, 12), (21, 10), (28, 13), (32, 19), (38, 20), (42, 25), (42, 31)]   # the P of its flesh, as the sheet gives it
        HOOD = [(18, 13), (21, 8), (28, 8), (34, 13), (36, 20), (33, 21), (28, 17), (22, 17)]                      # the P of its tuf
        HALVES = [([(18, 14), (21, 9), (27, 9), (26, 18), (22, 18)], (25, 28), -1.4),                              # the same, broken: each half, where its middle lies in the end
                  ([(28, 9), (34, 14), (36, 21), (33, 22), (28, 18)], (38, 28), -0.95)]                              # and how far it has turned
        CREST = [([(13, 15), (9, 20), (8, 27)], [(12, 16), (7, 11), (8, 4)]),                                      # its two gills, lying on the rump then erect:
                 ([(14, 19), (12, 25)], [(11, 19), (6, 19), (4, 14)])]                                             # always both, on the same side
        HEART = 18, 19                                                                                             # the top left pixel of its big pocket

        def flesh(self, cv, p):  # b: the breath, flat: how far it sinks, reach and nose: its front stretched, raised, up: the gills, glow: the heart
            y = round(0.6 * p.flat - p.b)
            front = lambda pts: [(a + p.reach * max(0, a - 28) / 14, c - p.nose * max(0, a - 28) / 14 * (c < 30)) for a, c in pts]  # noqa: E731
            flesh(cv, front(sag(self.BODY, p.flat - p.b)), P.flesh)
            gills(cv, [[[(a, c + y) for a, c in line] for line in plume] for plume in self.CREST], p.up, P.gill, sway=p.sway)
            thread(cv, [(18, 21 + y), (15, 22 + y), (12, 17 + y)], P.vein)                                          # THE VEIN, heart to crest, before the heart
            pouches(cv, (self.HEART[0], self.HEART[1] + y), 6, P.coral, pulse=p.glow, crack=p.crack)
            pores(cv, front([(36, 22), (39, 24), (37, 26)]), P.flesh)

        def hood(self, cv, p):  # the limestone, ON the flesh; lift: it rises like a brim
            y, at = round(0.8 * p.flat - p.b), (20, 14)
            tuf(cv, turned(self.HOOD, at, -p.lift, 0, y), P.tuf, folds=[turned([(26, 10), (30, 13), (33, 19)], at, -p.lift, 0, y)])
            if p.drop:                                                                                             # a drop forms at its point, and falls
                tear(cv, turned([(35, 21)], at, -p.lift, 0, y)[0], p.drop, P.water, fall=7)

        def rubble(self, t):     # its tuf stands a moment on the flesh that empties, then lies down in two whole pieces: DRAWN again at each frame, turned
            cv, u = TCanvas(self.W, self.H), smooth((t - 0.25) / 0.6)
            for pts, to, ang in self.HALVES:
                c = [sum(q[k] for q in pts) / len(pts) for k in (0, 1)]
                tuf(cv, turned(pts, c, ang * u, (to[0] - c[0]) * u, (to[1] - c[1]) * u * u), P.tuf)
            return finish(drain(cv))

        def draw(self, p, bare=False):
            cv = TCanvas(self.W, self.H, offset=(p.dx, p.dy))
            self.flesh(cv, p)
            if not bare:
                self.hood(cv, p)
            if p.hit is not None:                                                                                  # the frame of the blow, then what splashes
                burst(cv, (40, 27), 3, P.flare, tone=1) if p.hit == 0 else spray(cv, (37, 31), 9, 7, p.hit, P.bare(P.tuf), n=4)
            return finish(drain(cv) if p.dead else cv)

        def clips(self):
            F = lambda bare=False, **kw: self.draw(CPose(**kw), bare)  # noqa: E731
            tele = [dict(up=(0.5, 0.8, 1, 1)[i], glow=(0.5, 0.5, 0.75, 1)[i], b=2 * windup(i, 4), lift=0.4 * windup(i, 4), nose=5 * windup(i, 4), reach=-2 * windup(i, 4),
                         dx=tremble(i, 4, 1)) for i in range(4)]
            dead = dict(dead=True, glow=-1.0, flat=1.0)
            return [
                clip("idle", [F(b=(0, 1, 1, 0)[i], nose=(0, 0, 2, 1)[i], glow=(0, 0.5, 0, 0)[i], sway=(0, -1, 0, 1)[i], up=(0, 0.05, 0.12, 0.05)[i],
                                drop=(0.3, 0.5, 0.75, 1)[i]) for i in range(4)], fps=6),
                clip("walk", [F(reach=(3, 1, -2, 3, 1, -2)[i], nose=(0, 1, 2, 0, 1, 2)[i], b=(-1, 0, 1, -1, 0, 1)[i], sway=sway(i, 6, -0.2), up=0.08) for i in range(6)],
                     fps=10, events=[(0, "footstep"), (3, "footstep")]),
                clip("telegraph", [F(**kw) for kw in tele], durations=holds(4)),
                clip("attack", [F(flat=(4, 5, 3, 1)[i], reach=(3, 2, 1, 0)[i], lift=(-0.2, -0.1, 0.1, 0)[i], up=(0.9, 0.7, 0.5, 0.3)[i], hit=i / 4, glow=(1, 0.5, 0, 0)[i])
                                for i in range(4)], durations=[0.05, 0.05, 0.06, 0.08], events=[(0, "hit")]),
                clip("hurt", [flash(F(dx=-1)), weep(F(dx=1, up=0.5, glow=-0.5), (32, 14), 0.5, P.water)], fps=12, loop=False),
                clip("death", [flash(F()), weep(F(crack=True), (20, 24), 0.4, P.water, run=4), F(**dead)] +         # blanched, cracked, the heart out ...
                     [over(f, self.rubble((i + 1) / 4)) for i, f in enumerate(ebb_death(F(True, **dead), 4, P.tuf))], fps=10, loop=False),   # ... then it empties
            ]


    emit(Caillot, __name__)

A guardian of the Lacs (in its class; every point is one of its sheet's): ONE function moves the lip and all the lip carries, and its death stands its ribs up over the skin that empties:

        def lip(self, pts, p):     # down: how far the lip comes down (34 in its blow, below 0 it rises), back: how far the wave leans back; its foot never moves
            at = [(min(1, max(0, (x - 88) / 60)), min(1, max(0, (76 - y) / 40))) for x, y in pts]                  # how much of the lip, how high
            return [(x - p.back * b, y + p.down * a ** 1.5 * b) for (x, y), (a, b) in zip(pts, at)]

        def draw(self, p, skin=False):  # skin: its flesh alone, dead, 4 pixels lower: `ebb` takes its lowest row for the ground
            cv, w = TCanvas(self.W, self.H, offset=(p.dx, 4 if skin else 0)), lambda pts: self.lip(pts, p)
            flesh(cv, w(self.REAR), P.flesh, shade=1, seed=1)
            flesh(cv, w(self.MID), P.flesh, seed=2)
            for pts in self.DRAPES:                                                                                # BEHIND the lip and in its shade: folds. Lit, in front, they are the teeth of a jaw
                flesh(cv, w(swung(pts, p.lag)), P.flesh, shade=1, soft=0.5, lit=0, glint=0)
            flesh(cv, w(self.FRONT), P.flesh, seed=3, soft=0.7, dark=w(self.HOLLOW))                               # soft=0.7: the lip is cut clean; round, it is a snout
            tuf(cv, [(x, y + 1) for x, y in w(self.BAND)], P.tuf, lit=0.45, pits=0)                                # the calcite, last, over their roots: it must show
            for pts in self.RIBS if not skin else ():
                thread(cv, w(pts), P.tuf, 2, w=2)
            thread(cv, w(self.VEIN), P.vein, w=2)
            gills(cv, [(w(a), w(b)) for a, b in self.CREST], p.up, P.gill, w=((2, 4),), tones=(2, 1), teeth=0)
            almond(cv, *oval(93, 75, 109, 104)[:1], oval(93, 75, 109, 104)[1:3], P.coral, self.BARS, P.flesh, pulse=p.glow)
            pores(cv, [(x, round(y)) for x, y in w(self.PORES)], P.flesh)
            if not skin:
                gours(cv, (64.5, self.H), 114, 14, P.tuf, water=P.water, fill=p.fill)                              # fill: 0 but in the telegraph of the spray
            return finish(drain(cv) if skin else cv, 2)

        def bones(self, fell):     # its ribs, standing, then down one after the other, the front one first: `fell` 0 .. 5
            cv = TCanvas(self.W, self.H)
            for i, pts in enumerate(self.RIBS):
                foot, k = (pts[0][0], self.H - 2), smooth(fell - (4 - i))
                rib = [(foot[0] + 0.55 * (x - foot[0]), foot[1] + 0.55 * (y - pts[0][1])) for x, y in pts]
                tuf(cv, turned(ribbon(rib, 3), foot, k * (PI / 2 - 0.25 - 0.02 * i)), P.tuf, bite=0, pits=0, glint=0)
            return finish(drain(cv))

        def end(self, p):          # the five last frames of its death
            skin = ebb_death(self.draw(p, True), 5, P.tuf, pearls=5)
            return [skin[0]] + [over(f, self.bones(k)) for f, k in zip(skin[1:], (0, 0, 2.6, 5))]

The kit (coordinates are frame pixels, x right, y down, light from the top left; draw back to front):

* Palettes: `P = PAL["racines"]`, five tones each, nothing but the colours of the region's style sheet: `P.bark`
  (c49a6c .. 2b1d1a), `P.bark_dark` (96704c .., the seeds' kernels), `P.root` (pale wood e9e2c4 over the bark),
  `P.seed` (pale wood and lichen), `P.moss` (lichen cfe8c0 over the light leaf), `P.leaf` (b9f5a8 .. 143d2c),
  `P.shroom` (the pink as a solid matter), `P.thorn` (deep pink), `P.fang` (teeth); the lights (emissive, no outline;
  tones 0 to 3 are the sheet's four): `P.sap` (amber, light ffc24a), `P.sap_green` (mint), `P.spore` (pink, light
  ff7cc0), `P.eye` (fff2b0, outlined; pupils and dark strokes: `DARK`).  `P.far(m)`: one tone darker (far limbs,
  back layers); `P.solid(m)`: a light with an outline (a bulb, a fruit); `P.bare(m)`: without outline (filaments,
  a samara's membrane, a bubble).  `T[k]` is the `flat=` value of tone k (0 lightest .. 4 darkest).  A new region
  adds its entry to `REGIONS`, with its own names, its background to `BACKDROPS`; its creatures say `REGION = "..."`.
* The palette of the Conduits, `P = PAL["conduits"]` (tone 0 the edge, 1 the light, 2 the base, 3 the shade): the metals,
  `P.copper` (ffc08a d9824a a4552f 6b3524), `P.iron` (blued: b4bce6 7d86c0 4a5378 2a2f4a), `P.steel` (one tone lighter:
  a screw, claws, a ball), `P.verdigris` (patina, fins), `P.rust`; `P.lichen` (the pipes' own), `P.flesh` (soft, cold,
  moist), `P.hide` (soft, warm leather), `P.glass` (edge a9e4ff = tone 1, back 16283e = tone 3), `P.hole` (the inside of a
  mouth); the lights `P.pilot` (the heart: ffffff dff2ff 6fc4ff 2f6dff, then 16283e out), `P.steam` (dfe8ff = tone 1,
  a7b4dc = tone 2; tone 0, white, is for the heart: leave it), `P.eye` (a9e4ff). `P.far`, `P.bare`, `P.solid` as above.
* The palette of the Lacs du dessous, `P = PAL["lacs"]` (tone 0 lightest: for reflections of 1 pixel ALONE, 1 the light, 2 the base, 3 the shade; the sheets write them the other way round). Matters:
  `P.flesh` (soft flesh: a89ca0 9a8d96 857984 574c5b 2f2836), `P.tuf` (limestone: a49d8f 969085 77726a 4b4742 292826), `P.nacre` (cave pearls: a39fab 9690a2 837f95 5b586f 38364a), `P.gill` (b04a5c 8a3247
  5e1f33 3a1422: the crest and NOTHING else is dark red), `P.vein` (7d3145). Without outline: `P.water` (87a0a9 627f8c 3b5766 203543 101d28: lines, drops, rings, never a surface). Lights: `P.coral` (THE HEART and nothing
  else: ffffff ffe6df ff9a8c 6b1f2a 2c1f26), `P.flare` (shots, stars of a blow: tone 0 ffffff, 1 ffe6df). Outline 080a10. Nothing bright blue, nothing crystal, no eye; no surface above L* 60: the heart stays the lightest point.
* Canvas: `TCanvas(W, H, rot=, center=, offset=, scale=)` and its `tellipse/tdisc/tcapsule/tchain/tpoly/tline`
  (raster.py, signatures below); `cv.part()` before each piece of your own (the inner contour between pieces); `finish(cv)` renders.
* Pieces: `blob` (one volume), `layers` (plates of bark, each over the last), `root_pts` + `root` (a tapered root that
  curls and waves), `leaf`, `thorn`, `cap` (mushroom), `samara` (winged seed), `eye` (open 1 / half-closed 0.5 /
  closed 0), `heart` (THE light of the creature: `pulse` 0 at rest .. 1 flaring, -0.5 dull, -1 out), `vein` (a line
  of sap), `moss` (laid on what a piece returned), `leg`, `leaf_wing`, `membrane_wing`, `spores` (drifting motes, fixed pattern).
* Pieces of the Conduits (materials are arguments, so any region may use them; `c`, `a`, `b`: points; `m`: a material;
  angles in radians, 0 to the right, PI / 2 down; the def of each says more):
    arc(c, r, a0, a1, n=12, ry=None): the points of an arc, for `pipe`, `rivets`, `crest`
    pipe(cv, pts, r, m, shine=0.0, gloss=1): a sleeve, a cone (r=(first, last)), an elbow (more points) -> its mask
    flange(cv, c, ang, r, m, w=1.0, bolts=0, patina=None, turn=0.0): a ring, its bolts, its patina -> its mask
    drip(cv, c, ln, m, n=3, w=1.0, seed=1, tone=2): patina running down from a point
    rivets(cv, pts, n, m, r=0.5, tone=0): `n` heads along a line or an `arc`
    bell(cv, a, b, r0, r1, m, hole=None, lip=None, open=1.0, depth=0.3, ribs=0, turn=None, rim=1.0, flare=2.0): a horn -> (its mask, its mouth's)
    flap(cv, hinge, ang, ln, w, m, taper=0.8): a plate on a hinge: shutter, mandible -> its tip
    crest(cv, bases, up, ln, m, tip=None, w=1.0, lie=-PI + 0.25, stand=-PI / 2, sway=0.0, flat=0.6, taper=0.5): THE CREST, `up` 0 lying at rest .. 1 erect in every telegraph -> its tips
    scute(cv, c, w, h, m, ang=0.0, lift=0.0): one plate of a scaled back -> its mask
    wheel(cv, c, r, w, m, squash=1.0, a0=None, a1=None, tone=None): a rim, or an arc of it; `tone`: flat, one colour (a halo) -> its mask
    cymbal(cv, c, rx, ry, m, ang=0.0, dome=0.0, grooves=2, flip=False, patina=None): a disc nearly edge on -> its mask
    spring(cv, a, b, m, w=0.0, coils=4, r=0.5): a thin leg (w=0) or open coils
    valve(cv, c, w, h, m, cap_m=None, lift=0.0): a safety valve -> (its top, the gap the steam leaves by)
    auger(cv, base, ang, ln, hw, m, turn=0.0, threads=3, tip=2.0, back=None): a boring screw -> its point
    gauge(cv, c, r, m, pulse=0.0, rim=None, glass=None, box=False, level=None, needle=None, crack=False, halo=True): THE HEART behind its glass: the contract of `heart`, its own colours (never `heart` here) -> its mask
    drum(cv, a, b, r, m, pulse=0.0, w=None, h=None, lean=0.0, rim=None, glass=None, bars=2, crack=False, halo=True): THE HEART of a guardian: a flame in a sleeve of glass that turns with the body -> its mask
    flame(cv, c, w, h, m, pulse=0.0, lean=0.0, clip=None): the pilot flame alone, standing on `c`
    belly(cv, c, rx, ry, m, folds=3, ang=0.0, swell=0.0): a soft belly that breathes -> its mask
    cilia(cv, a, b, n, ln, m, step=None, stride=1.0, lift=1.0, waves=2.0, foot=None, splay=1.0): short legs in a wave
    stain(cv, mask, c, r, m, seed=1, bias=0.05): rust low down, a burn, on a mask -> its mask
    lichen(cv, mask, c, r, m, cups=None, seed=1): 2 to 6 pixels of it per creature -> its mask
    puff(cv, c, r, m, age=0.0, seed=1): a puff of steam (move `c` up yourself), or the dust of a blow on the ground
    steam_jet(cv, c, ang, ln, t, m, w=2.0, n=6, seed=1, core=True): a jet, a loop of period 1 in `t`
    sparks(cv, c, ang, t, m, n=3, r=5.0, spread=1.2, seed=1): chips of metal on a blow, P.bare(P.copper)
    spores(cv, c, t, m, n=5, r=7.0, rise=7.0, seed=1, size=0.5, tone0=0): with P.steam, tone0=1: lone motes without the heart's white
    heavy(img, w=1, m=None): `heavy(finish(cv, 2))`, a guardian's outline 2 pixels thick; `m`: a halo of light, `w` pixels, instead
    fade(img, k): the finished frame at `k` of its opacity
    over(img, *tops): finished frames laid over one another
* The palette of the Sables Creux, `P = PAL["sables"]` (five tones, light to dark; no matter of a body above L* 80, so that the heart is
  the lightest point even at rest): `P.sandstone` (eaa85e d98f4c c9783c 8a4a28 4a2418), `P.salt` (gypsum: d3c2c0 .. 5d4a5e, violet
  shades), `P.chitin` (b57a78 .. 1f1220: legs, busts, never a big bare volume), `P.amber` (f7b548 .. 5a2208), `P.clay` (f2b594 ..
  4d1f1c: jars), `P.glass` (7fcdb9 .. 123f3d: only around a heart), `P.hole` (the inside of a crack, a mouth, an eye's slit); the lights
  `P.fulgur` (the heart: ffffff d6fffa 08f0e2 0a9c96, then 123634 out), `P.dust` (sand that runs or flies), `P.brine` (powder of salt; tone
  0, f3e7da, for the shots only), `P.flare` (fffaf0 ffe9a8 ffd69a, then dust: ONLY the shots and the one frame of a blow), `P.eye`
  (amber). The outline is 1a0d16; `P.lined(m, "#4a2418")`: a softer one, for the shots of sand and powder.
* Pieces of the Sables Creux (the pieces above serve too: `blob` in P.chitin, `leg`, `eye` from 4 pixels, `puff(..., P.dust, age=)` the dust of
  a blow, `stain`, `vein`, `fall_apart(img, t, P.dust)` a jar that breaks; the hurt is `flash` then a `trickle`):
    strata(cv, shape, m, band=2.0, seed=1, step=0.6, notch=1.0, soft=None, ang=0.0, bias=0, grain=0): THE SIGN: a body, a slab, a tier of a gown in lying beds, a polygon or ellipses; under 10 pixels high 3 or 4 beds, no more -> its mask
    shard(cv, base, ang, ln, w, m, root=0.45, belly=0.35, beds=0.0, shade=0): one blade of gypsum in two facets; w=1 a needle; root=0.95, belly=0.75, beds=4: the Queen's blades -> its tip
    rose(cv, bases, up, ln, m, w=2.0, lie=-PI + 0.25, stand=-PI / 2, sway=0.0, flat=0.7, root=0.45, belly=0.35): THE CREST, the contract of `crest`: `up` 0 lying at rest .. 1 erect in every telegraph; at rest it must SHOW: w=3, and bases near the edge so that the points pass the silhouette by 2 pixels; `stand` a list: a star round a neck, jaws -> its tips
    corolla(cv, c, ln, m, n=7, up=0.0, a0=-PI + 0.15, a1=-0.55, w=None, r=2.0, sizes=None, back=None, wide=0.22): a fan of petals: the Queen's crown, a flower; `sizes`: petals that go and grow back -> the tips
    cleft(cv, mask, c, rx, ry, hole, seed=1, rays=3, k=1.0, light=None): a crack in a shell (`mask`), the bed of the heart; under 16 pixels `rays`=1; `light`=P.fulgur at the end of a telegraph -> the hole's mask
    bulb(cv, pts, m, light=None, k=0.0, crack=False): a bulb of fulgurite glass, only around a heart; `k` lights it -> its mask
    hinge(cv, c, w, h, m, open=0.0): the cup of a shell's hinge, the heart sits on it -> the middle of its foot
    fulgurite(cv, c, r, m, pulse=0.0, crack=False, halo=True): THE HEART: the contract of `heart` and `gauge` (never those two here); under 40 pixels halo=False: the sizes of the sheets (r=3: 6, 6, 7, 7), else 1 to 2 pixels more all around -> its mask
    bead(cv, c, m, w=1, h=2, open=1.0, socket=None, look=0.0): an eye of amber, 1 or 2 pixels wide, without a pupil; `socket`=P.hole: the slit of a mask, w + 2 by h + 4 in all, 2 pixels away from an edge or a `cleft`; none on a small beast
    urn(cv, c, ang, ln, r, m, neck=0.42, frieze=1, hole=None, foot=0.5): a jar of terracotta, standing (ang=-PI / 2) or lying -> (its mask, its mouth)
    shovel(cv, heel, ang, ln, w, m, point=0.35, heel_w=0.62, band=2.0, seed=2, beds=None): a wedge that digs: a Bechon's head, a ploughshare (`point`=0.9); held level: `beds`=0 -> (its mask, the middle of its edge)
    harp(cv, pts, strings, m, r=1.5, pluck=None, wire=None, snapped=()): a frame of salt and its strings; `pluck` bends them, `wire`=P.flare whitens them, `snapped` breaks them -> its mask
    pool(cv, c, w, h, m, ripples=2, t=0.0, eye=0.0, heave=(), seed=1, taper=0.0): a flat patch of quicksand, its ripples round the heart; `heave`: waves; `taper`=0.4: pointed shores -> its mask
    dune(cv, c, w, h, m, lean=0.3, seed=1, soft=0): a heap of sand on the ground: a mound, a fold before a gown, what is left -> its mask
    stilt(cv, hip, foot, m, r=1.0, knee=4.0, at=0.42, cap_m=None): a long two-shafted leg with a knob at the knee -> the knee, where a crest stands
    ammonite(cv, c, r, m, turns=1.5, tone=4, lit=0.0, light=None, turn=0.0, clip=None): a fossil in a spiral over what is drawn; `lit` lights it from the outside in; r >= 5, else turns=1
    amber_drop(cv, c, ln, r, m, ang=0.0, curl=0.25, bubbles=2, glow=0.0, light=None, crack=False): a drop of amber, round in front, pointed behind; `crack`: starred -> its mask
    lens(cv, c, rx, ry, m, pulse=0.0, light=None): the clear eye a ray leaves from; `pulse` whitens it -> its mask
    shell_fan(cv, c, ang, ln, m, spread=2.6, n=6, open=1.0, lens=None, sway=0.0, rib=3, scallop=0.12, back=0, torn=()): a fan of shell or salt, a veil, a razor-shell wing; `open` 1 .. 0 folds it (0: a blade), `torn`: panels gone; under 8 pixels long n=3 -> the ribs' tips
    maw(cv, c, w, h, hole, m=None, open=1.0, narrow=0.55, puffs=None, powder=None): a mouth that smokes between petals -> its mask
    trickle(cv, a, ln, t, m, n=3, seed=1, w=1.0, thread=0.35, drift=0.0, tone0=0): sand that runs, on every creature, even at rest; a loop in `t`
    spray(cv, c, w, h, t, m, n=5, seed=1, lean=0.0): a sheaf of sand thrown up, `t` 0 the blow, already a crown .. 1 the last grain
    geyser(cv, c, h, w, t, m, core=None, falls=2, foot=None): a column of sand, a loop in `t` -> its mask
    crumble(img, t, m, seed=1, heap=None, slip=3.0, drop=0.0, fade=0.4, blade=None, lean=0.35): one frame of the death: it splits along its beds, pours into a dune where one blade stands
    sand_death(img, n, m, seed=1, **kw): THE DEATH, `n` frames, the contract of `spore_death`; `heap`=(w, h) the dune at its fullest (it ends at half that height: keep h >= 5), a flyer: `drop`=6
    burrow(img, k, m, w=None, h=None, ground=None, spark=None, seed=1, kick=1.0): a dive: the frame sunk by `k` behind a mound (teleport_out 0.25, 0.6, 0.9, 1; teleport_in the way back)
    mirage(img, dx, k=0.4, tops=True): two pale copies on both sides of the frame
  `rose` before the body, `cleft` on the mask the body returned, then `fulgurite`; sand always runs somewhere (`trickle`, run = i / n).
  A guardian: `finish(cv, 2)`: the outline stays 1 pixel, as the style sheet of the Sables asks everywhere, only the contours between
  its pieces are deeper (a double outline would be `heavy(...)`, last of all: `heavy(crumble(finish(cv, 2), ...))`); a tier of the
  gown is a `strata` of its own (`band` 3 to 5, another `seed`, `bias`=1 for the lowest).
  Without a piece of their own: a sherd of a jar in the air or on the ground: `flap(cv, hinge, ang, 5, 3.5, P.clay, taper=0.5)`; a petal
  on the ground: `shard` at an angle near 0; a trail of salt: `steam_jet(cv, c, PI, 9, t, P.brine)`; a ribbon of sand that waves:
  `root(cv, root_pts(c, ang, 9, sway=1.5, phase=TAU * i / n), 1.0, P.dust, 0.5)`; a ring of dust on the ground: `pool(cv, c, 100, 3, P.dust,
  ripples=0, taper=0.5)` and a row of `puff` over it, the biggest at both ends; a sheet that closes like a purse: `pool` with `heave`=[(-0.8, 6, 0.2), (0.8, 6, 0.2)]; a lip that
  gapes on the ground: `tpoly` in P.hole, a `flap` in P.chitin above it and one below, on the same hinge; a fossil alone: an `ammonite` over a
  `dune`; a lump that climbs a stem: `blob` in the stem's matter; the light of a shot around a beast: `heavy(img, 2, P.flare)`; a mask that lies on
  the last dune: `over(crumble(body, t, ...), mask)`.
* The palette of the Forge noyée, `P = PAL["forge"]` (five tones, light to dark, the style sheet's; no matter of a body above L* 80, the self-check
  measures it: the heart, at rest, is the lightest point): `P.iron` (black pitted cast iron: 87939d 5b656e 3b4249 23282e 121417, nearly every body: cold, never
  brown), `P.scale` (mill scale: bb8272 .. 24131a: feet, chains, fins, a coat), `P.slag` (bottle glass: b7ca86 .. 1c2310: frozen runs, a cage; never a big
  volume: green is the heart's), `P.blue` (blued steel: a9c2ea .. 141b33: the crest, rings, a ram, NOTHING
  else of a body is blue; the lines of speed of a sheet, 1 pixel, one frame, are tone 0), `P.foam` (frothy slag: cfc6b0 ..
  3a352e, one small plate, dust), `P.hole` (the inside of a mouth, a slit); the lights: `P.ember` (from below: ff7a3a = tone 0, c2481c = tone 2, 5a1a0c = tone 3: a rim or a foot, never
  veins, eyes or a body), `P.acid` (the heart: ffffff f2ffd0 a6ff1f 2f5a10, then 232b17 out), `P.eye` (d8b45c), `P.steam` (cfc6b0 ..), `P.flare` (fff2d0 ff9a3a, then
  the embers: ONLY the shots and the one frame of a blow). The outline is 0e0b0d. No other bright green, no orange body. `P.cold(m)`: what `chill` makes of it.
* Pieces of the Forge noyée (`frame` coordinates of the style sheets go in as they are; the pieces above serve too: `wheel` a lifting ring, `leg`, `bead` 2x2
  the eyes, `stain` in P.scale, `puff(..., P.steam)` dust, `sparks(..., P.flare)`, `trickle(..., P.bare(P.scale), thread=0)` the three flakes of the hurt):
    frame(origin, ang=0.0, sx=1.0, sy=None): THE WAY TO TILT several pieces together: at = frame(c, ang), then at(x, y) is the point x pixels along `ang` and y across it (down when ang = 0) from `c`
    polar(c, ang, r): the point `r` pixels from `c` towards `ang`
    lerp2(a, b, t): the point between `a` (t = 0) and `b` (1)
    ik2(root, target, l1, l2, bend=1.0): the elbow of a limb of two bones, `l1` then `l2` long, from `root` to `target`; `bend` 1 or -1: its side
    bezier(p0, p1, p2, p3, n): `n` points of a curve from `p0` to `p3`, for `bar`, `cv.tchain`
    wave(pts, amp, phase, k=2.4, grow=1.0): a line of points that waves aside by `amp` pixels, more towards its end
    underglow(cv, mask, heat=0.0, belly=0.0, m=None): THE LIGHT FROM BELOW on any mask: a red rim of 1 pixel under every edge that faces the ground, `belly` pixels reddened; `heat` 0 rest .. 1 lit in a telegraph, None: none -> the rim's mask
    casting(cv, shape, m, heat=None, belly=0.0, crown=0.2, side=0.2, pits=1.0, seed=1, shade=0, edge=None): THE SIGN: a volume cast in one block (a polygon or ellipses), pitted, its CLEAR EDGE on top and, with `heat`, its red rim: every big or low piece; a dark one (shade=1) keeps that edge with edge=0 -> its mask
    ribbon(pts, w): the polygon of a bar along `pts`, for `casting` or `tpoly`
    bar(cv, pts, w, m, heat=None, shade=0, edge=None): a bar of iron, bent along `pts`: a limb, a rod, a clamp -> its mask
    branch(cv, pts, k, m, jaw=0.0, leg=0.0, w=3.0, heat=None, shade=0): half a pair of tongs round its rivet `pts[k]`, its jaw and its leg moved by so many pixels -> (its foot, its jaw's point)
    comb(cv, blades, up, m, sway=0.0): THE CREST: [(lying, erect), ...], triangles or lines, always together on ONE side; `up` 0 at rest, 0.5, 1 erect in EVERY telegraph -> the points
    core(cv, c, r, m, pulse=0.0, crack=False, halo=False): THE HEART, the contract of `heart` (never `heart`, `gauge`, `fulgurite` here): 0 rest, 0.5 swollen, 0.75 hot, 1 the blow, -0.5 dull, -1 out, `crack` a cross -> its mask
    cage(cv, c, r, m, open=0.0, lit=0.0): a guardian's ring of slag glass, the `core` on it; `open`: its shards part -> its mask
    roller(cv, c, r, m, hub=0.62, turn=0.0, notches=0, nm=None, heat=None, hub_m=None): a pulley, a roller, the head of a rivet (hub=0: plain), the bed of a `core` -> its mask
    bail(cv, a, b, h, m, w=2.0, lean=0.0): a handle in an arch, THE VOID under it -> its points (the middle one is its top)
    crucible(cv, c, w, h, m, ang=0.0, foot=0.42, spout=0.0, fill=None, heat=0.0, belly=None, pits=1.0, shade=0, seed=1, edge=None): hung from the middle of its mouth `c`, its lip, its beak, full or not, its foot red -> (its mask, its beak, its foot)
    funnel(cv, a, ang, ln, r, m, neck=1.5, shade=0): a pouring head on its neck -> (its mask, the middle of its lip)
    chain(cv, pts, m, w=4.0, link=6.0, shade=0): links along `pts` (two points, `hang_pts`, a folded Z) -> (its end, the tilt of what hangs there)
    hang_pts(a, ln, ang=0.0, bend=0.0, n=4): the points of a chain that swings from `a`
    hook(cv, a, r, m, ang=0.0, w=4.0, flip=1, heat=None): a lifting hook, open behind (1) or in front (-1) -> (its mask, its point)
    belt(cv, a, ra, b, rb, m, w=2.0, t=0.0, cleats=5.0, heat=None): a conveyor's belt round two rollers, a void between its strands, its cleats run with `t` -> the two ends of its top
    mould(cv, foot, w, h, m, side=1, lean=0.0, hollow=0.3, flanges=2, fm=None, heat=None, seed=1, shade=0): half of a mould, its hollow to the right (1) or the left (-1) -> (its mask, its top)
    foam(cv, shape, m, seed=1, lumps=1.0, shade=0): frothy slag, bumps and burst bubbles: a plate on a shoulder (lumps=0) or a mass, never a round back with a crest (a hedgehog) -> its mask
    runnel(cv, a, ln, m, w=2.0, clip=None, tone=2): a frozen run of slag glass, on a mask or (clip=False) hanging free -> its end
    fins(cv, base, ang, ln, m, w=None, split=0.75, shade=0): a fin of mill scale in two feathers, open outwards -> their tips
    yoke(cv, pts, m, w=9.0, bands=(0.24, 0.78), band_m=None, heat=None, shade=1, edge=0): a guardian's beam, dark under its clear edge, and its blue rings -> (its mask, the undersides of its ends)
    visor(cv, c, w, h, m, ang=0.0, glass=None, eyes=1.0, look=0.0, crack=False): a guardian's mask, a drop point down, its ridge of glass, its slit -> its mask
    mantle(cv, a, b, h, m, flare=1.5, rows=3, teeth=5, sway=0.0, seed=1): a guardian's coat of plates in torn tiers -> its mask
    pour(cv, a, b, w, t, m, edge=None, hot=None, splash=0.0): what a beak pours, a loop in `t`: melt (P.flare) or slag (P.slag, edge=P.slag, hot=P.acid), only in a blow
    droplet(cv, c, r, m, ang=0.0, stretch=1.0, tail=1.0, low=None): a drop of melt, a tear of slag, in flight -> its mask
    filings(cv, c, r, m, turn=0.0, link=None): three flakes in a triangle that turns
    burst(cv, c, r, m, turn=0.0, hollow=0.0, n=4, tone=0): the star of a clash, ONE frame, hollow on the next -> its mask
    chill(cv): the canvas gone cold, LAST, just before `finish` (what is drawn after it stays hot): the lights a tone down, no red, heart and eyes out: every frame of a death from the 2nd
    vapour(img, c, t, m, h=8.0, w=1.2, k=0.5): a finished frame with a thread of vapour over it, `t` 0..1
    shatter(w, h, draw, parts): a frame in which the beast lies in pieces, each cut, turned and laid on its own canvas: [(cut, centre, to, angle), ...]; `draw(cv)` ends with chill(cv); its example is above
    quench(img, t, m, seed=1, cuts=None, drop=0.0, spread=3.0, tilt=0.3, steam=True): one frame of the death of a massive beast: broken CLEAN, each loose piece falls on its own, on the ground or on the one below, and stays
    quench_death(img, n, m, seed=1, **kw): THE DEATH of a block wider than high (Lingotin), `n` frames, the contract of `spore_death`; `img`: the beast dead cold; a flyer: `drop`, as many empty rows under it; the others: `shatter`
  A telegraph: glow (0.25, 0.5, 0.75, 1), `up` (0.5, then 1 before the last frame), `heat`=windup(i, n), dx=tremble(i, n, 1); the melt of a crust: `fill` 0 then 0.5.
  A death: `flash(F())`, F(crack=True), F(cold: `finish(chill(cv))`), then `quench_death` ONLY for a massive beast wider than high (Lingotin); for the Tenaillon, the Creusard, the
  Gueusard, the Roulebande, the Coulaile, the Croquepalan, the Lingotière and Le Fondeur, whose sheets say where each piece lies, your own frames with `shatter` (`body` and `lay`
  above). `quench` turns a frame already painted: a thin or tall beast comes out ragged, its x1 and x4 less alike ("something ignores the scale" on such a frame means that: take
  `shatter`); it only stacks a tall one, cracked, on its foot.
  Tilting: whatever a tilted piece carries (crest, heart, eyes, handle, runs) goes through the same `at`. A chain that swings: `end, tilt = chain(cv, hang_pts(a, ln, 0.12 * sway(i, n),
  0.12 * sway(i, n, -0.15)), P.iron)`, at = frame(end, tilt), `crucible(cv, at(0, 5), ..., ang=tilt)`, `core(cv, at(0, 14), ...)`. A crucible tilts round its MOUTH `c`; round its foot (the
  Creusard: foot (56, 43), 29 high): at = frame(foot, ang), `crucible(cv, at(0, -29), 20, 29, P.iron, ang=ang, ...)`, a point (x, y) of the sheet at(x - 56, y - 43).
  A void is never painted: leave it empty between the pieces, 4 pixels at least (the outline takes one on each side), or
  `cv.erase(cv.poly_mask([cv.T(q) for q in pts]))` before what must show inside.
  Without a piece of their own: a ram: `casting(..., P.blue, pits=0)`; an ingot: `casting`; the Z of the Gueusard, folded under 12 pixels: solid, `bar(cv, pts, 4, P.scale)`, `tline` in P.scale
  tone 0 on its long stroke (folded so short, links make crumbs in x1: `chain` is for straight runs); the hand on a lip: `cv.part()`, `cv.tcapsule((128, 49), (134, 49), 1.5, 1.5, P.iron, flat=T[0])`;
  the heat in front of a blow: `tline` in P.flare, tone 1; lines of speed: 2 or 3 `tline` in P.bare(P.blue), tone 0, 4 to 6 pixels, behind, their y in .5 (the middle of a row); the arc of a sweep, the frame of the blow in
  tone 0, the next in 1: `cv.part(line=False)`, `cv.tchain(bezier((108, 120), (130, 126), (158, 125), (174, 114), 12), [1.5] * 12, P.flare, flat=T[0])`; a halo of light round a cage, D pixels across:
  `wheel(cv, c, D / 2, 2, P.flare, tone=0)` (fff2d0), then tone=1 (ff9a3a), with `core(..., halo=False)` on those frames: the green ring lies there.
* Pieces of the Lacs du dessous. The marks of the style sheets go in AS THEY ARE: their points are PIXELS, `P 9,31 7,25 ...` is flesh(cv, [(9, 31), (7, 25), ...], P.flesh), an E is [oval(x0, y0, x1, y1)]; do not
  copy their lit and shaded polygons (the pieces shade themselves; `light=`, `dark=` when a sheet needs one of its own: the hollow of a brow), nor their reflections:
    oval(x0, y0, x1, y1): an E of a style sheet (its first and last PIXELS) as `flesh`, `tuf` and `blob` want it: [oval(...), ...]; its first two numbers are the centre and the radii of a `pearl`, an `almond`
    turned(pts, c, ang, dx=0.0, dy=0.0): a piece turned round its hinge: a valve that opens, a curtain that swings up, a blade that falls (its folds and its holes with it)
    swung(pts, dx, dy=0.0): a piece that hangs, its low end moved, the rest in proportion: a drapery that lags, a drop that stretches
    sag(pts, d, foot=None, wide=0.5): a soft volume settled by `d` pixels, its foot still, its flanks out (below 0: it swells: the breath)
    glints(cv, mask, m, tone=0): THE LIGHT FROM ABOVE on what a piece returned: 1 pixel, two or three uneven pieces, always at the same places (`flesh` and `tuf` lay it themselves)
    thread(cv, pts, m, tone=2, w=1.0, clip=None, decal=True): the T1, T2 of a style sheet: THE VEIN (P.vein, before the heart), a lit ridge, a fold, a rib seen through the skin; decal=False: it hangs in the void (a filament, a thread of water)
    flesh(cv, shape, m, shade=0, seed=1, soft=2.0, lit=0.28, under=0.26, glint=1, light=None, dark=None, holes=()): SOFT FLESH: a P of the sheet or `oval`s; its clear band, its shade, the light that comes out under it -> its mask
    tuf(cv, shape, m, shade=0, seed=1, bite=1.0, lit=0.2, under=0.2, pits=1.0, glint=1, light=None, dark=None, holes=(), folds=(), soft=0.7): GNAWED LIMESTONE: a shell, a crust, a hat, a curtain (`holes`, `folds`), a blade (bite=0); laid ON the flesh; turned, its notches and its cups turn with it, its light stays above -> its mask
    growth(cv, mask, c, m, radii, tone=3): its growth lines, arcs round its hinge `c`, on what `tuf` returned
    pores(cv, pts, m, tone=4): INSTEAD OF EYES: three px in a broken line (four for the guardian); it stops the build when two neighbours fall on the same row of pixels: add to them the same ROUNDED y as to the body
    gills(cv, plumes, up, m, w=(2, 1), tones=(1, 2), out=None, sway=0.0, teeth=3.0): THE CREST: a (lying, erect) pair of T per plume; `up` 0 at rest, 0.5, 1 in every telegraph; a guardian's eight: w=((2, 4),), tones=(2, 1), teeth=0 -> their tips
    pouches(cv, at, r, m, side=1, pulse=0.0, crack=False): THE HEART, a bean of two pockets; `at`: the top left pixel of the big one, `r`: its width; pulse 0, 0.5 swollen, 0.75 hot, 1 the blow, -0.5 dull, -1 out -> its mask
    almond(cv, c, r, m, ribs, rib_m, pulse=0.0, crack=False, w=2.0): the guardian's heart, a standing almond behind three ribs of flesh (never without them), the same pulse -> its mask
    pearl(cv, c, r, m, dull=False, split=False, turn=0.0): a cave pearl: a gleam, growth lines that roll with `turn`; `r`=1: those a death leaves -> its mask
    strand(cv, a, ln, m, bead_m, r=2.0, sway=0.0, shade=0): a stiff thread from the pixel `a` and its pearl (`r`=0: none) -> the middle of the pearl
    airhole(cv, pts, m, fill=0.0, line=True): a window of VOID through the flesh and the water that holds it; `fill`: it fills with pale water; right after the flesh -> its mask
    basin(cv, pts, m, water, level=1.0, ang=0.0, shade=0, seed=1, bite=1.0): a bowl and its water: level 0 empty, 1 full, 1 + k: swollen by k pixels over its brim; `ang`: it tips, its water at the low end alone (level 1 to 2, a `trickle` from there) -> (its mask, the two ends of its brim)
    gours(cv, c, w, h, m, steps=3, water=None, fill=0.0, seed=1, shade=0): the little steps of a foot that grew on the ground (`c`: the middle of its bottom line), water in them only where a telegraph asks for it (`fill` 0 at rest) -> their mask
    tear(cv, a, t, m, r=1.0, fall=8.0): a drop that forms, hangs, lets go and falls: `t` = i / n; of flesh (P.flesh, `r` 2 to 5): the milk that swells
    bubble(cv, c, r, m, pop=0.0, tone=0, gleam=None): a ring of 1 pixel, void inside, `pop` 0..1: it bursts; a shot: P.solid(P.water), gleam=P.flare -> the mask of its inside
    tidemark(cv, c, w, m, h=4.0, seed=1): the ring of limestone on the ground (`ebb` lays it by itself)
    drain(cv): the canvas once the water has gone, LAST, just before `finish`: every frame of a death from the 2nd: light tones one down, vein and gills grey, heart out
    weep(img, c, t, m, n=3, fall=10.0, wide=6.0, run=0.0, seed=1): a finished frame and its falling drops: the 2nd frame of a hurt; `run`: water that runs from the cracked heart
    pale(img, k, m=None, ghost=0.4): a finished frame gone to water by `k`: its colours, then its body (an Affleurine that sinks away)
    ebb(img, t, m, seed=1, shell=None, pearls=3, thick=2.0, wide=0.2, drop=0.0, ring=None, lie=None): one frame of the death: the flesh empties into a wet skin, then a ring and pearls; `shell`: the tuf alone, which breaks and lies down, turned by `lie` (None: 1.3 if it is higher than wide, else 0.2: a hat lies as it is); a flyer: `drop`
    ebb_death(img, n, m, seed=1, **kw): THE DEATH, `n` frames, the contract of `spore_death`; `img`: the flesh drained
  The order: back pieces (shade=1), gills that hang behind, `flesh`, `airhole`, gills laid on it, `tuf`, `thread` (the vein), `pouches`, `pores`, then what falls. All of it on ONE beat: y = round(...) of the breath added to every piece.
  A telegraph: glow (0.5, 0.5, 0.75, 1), `up` (0.5, 0.8, 1, 1), dx=tremble(i, n, 1); the engine lays a red-pink glow over it: what must be read is the silhouette, so move something big.
  A hurt: [flash(F(dx=-1)), weep(F(dx=1, up=0.5, glow=-0.5), c, 0.5, P.water)].  A death: flash(F()), weep(F(crack=True), c, 0.4, P.water, run=4), F(dead: `finish(drain(cv))`), then `ebb_death` of the flesh alone, `shell=` the
  tuf alone, for a trial; better, and always when a sheet says where each piece lies (blades, halves of a curtain): your own tuf over the emptied flesh, drawn again at each frame through `turned` (`rubble` above): a finished frame that is
  turned (`shell=`) makes an x1 and an x4 less alike (70 to 85 %; `shatter`: 90 and more). Never an explosion, a shard, an empty frame.
  Without a piece of their own: the shell of a Perlaguet: tuf(cv, turned(V, hinge, -PI * 15 / 180), P.tuf), growth(...), pearl between the two valves; the curtain of a Tufarque: `tuf` with holes= and folds=, all through the same `turned`; the blades
  of a Tirecoque: tuf(..., bite=0), shade=1 one out of two; the two rings of a Larmière's neck: `thread(cv, ring, P.tuf, 1)`, then the same line 1 pixel lower `thread(cv, below, P.flesh, 3)`: without this shade they do not show; the wave of an Affleurine: flesh(..., soft=0.7) for its rags, `sag`, then `pale`; the fan of a Bercelame: flesh(..., soft=0.7), `thread` in P.flesh tone 3; the hat of a Larmière: `tuf`, its neck drawn
  before; the shaft of a Buvonde: `tuf`, its holes `pores` in P.tuf, two by two; an overflow: basin(level=2), `trickle(cv, (x + 0.5, y), ln, i / n, P.water)` from the end of its brim, `spray` in P.bare(P.tuf); a sheaf edged with ffe6df: spray(cv, c, w, h, 0, P.lined(P.flesh, "#ffe6df")) (P.water for a Buvonde), then t = 0.3, 0.6 in P.bare(P.flesh);
  a hollow star of nacre, 9 pixels: burst(cv, c, 4.5, P.bare(P.nacre), hollow=0.6); a false orb of 9x9 without outline: cv.part(), cv.tellipse((27.5, 22.5), 4.5, 4.5, P.flare, flat=T[1]), then P.bare(P.nacre), flat=T[0];
  the px of a sheet: cv.tpx((x, y), P.flare, T[1]); a jet of milk: thread(cv, [(x, 0), (x, y)], P.bare(P.flesh), 0, w=4, decal=False), then w=2; needles: thread(cv, [(x, y), (x + 1, y - 3)], P.flesh, 0, decal=False);
  a guardian: its lip, its draperies, its band, its ribs, its death: the example above. Set it in x1, run its x4 last and in the background: 1.5 to 3 seconds a frame.
  The frame: 1 empty pixel at the left, the right and the top, outline included, in every pose: the build says which frame touches an edge (only an effect that crosses the frame on purpose may).
  A mask serves `stain`, `lichen`, `clip=`.  Drawn by hand, when no piece fits: `cv.tellipse(c, rx, ry, m, ang=)`,
  `cv.tcapsule(p0, p1, r0, r1, m)`, `cv.tchain(points, radii, m)` (a LIST of radii, one per point), `cv.tpoly(points, m)`
  (`bevel=`, `base=`), `cv.tline(p0, p1, m, inten)` (1 pixel: a stitch, a crack, a line of air), all but the last taking
  `flat=T[k]`, `decal=True` (only over what is drawn), `clip=mask`.
* On the pixel: `eye`, `heart`, `gauge`, `fulgurite`, `core`, `pouches`, `almond`, `pearl`, `pores`, `bubble`, `bead`, `lens` and a small `bell` place themselves on whole pixels at every scale, the other
  pieces do not: on the small frames round `dx` and `dy` (`round(...)`) or they slide by a pixel against each other.
* Animation: `breath(i, n)` 0..1..0, `sway(i, n)` -1..1, `windup(i, n)` 0 -> 1 (telegraph), `strike(i, n, hit)`
  -1 -> +1 at the hit -> 0 (attack), `blink(i, n)`, `gait(step, phase)` (a foot), `holds(n)` (durations), `flash`
  (hurt), `spore_death(last_frame, n, P.sap)` (the death), `shift` (whole frame pixels). The Conduits: `tremble(i, n)`
  (`dx` at the end of a telegraph), `ripple(i, n, k, count)` (a wave from segment to segment), a whistle (`steam_jet`, ln 5,
  w 1, t = i / n), `steam_death(last_frame, n, P.steam)` (it comes apart and sinks; a flyer: `drop=8`, with 1.3 times as
  many empty rows under it): frame 0 flashed, frame 1 `crack=True`, the heart out (`pulse=-1`) from frame 2.  A death drawn
  piece by piece instead (a plate lying down, a cap that rolls): your own frames, the last ones through `fade(frame, k)`
  down to 0.4; a group that turns and falls alone is drawn on its own `TCanvas(W, H, rot=, center=, offset=)` and laid
  with `over(body, group)`.  Steam seen through: `over(body, fade(finish(steam_canvas), 0.65))`.
* Sheet: `clip(name, frames, fps= | durations=, events=[(frame, name)])`; `idle`, `hurt` and `death` are required,
  the usual set is idle 4-6, walk (ground) or move (flying) 6, telegraph 3-6, attack 4-5, hurt 2, death 6-8.
  Loops: idle, walk, move, run, fly, swim, climb and special do, the other names do not, unless told: `special` that plays once (Coulaile): loop=False; `rage` that
  goes round (Lingotin), `attack` and `recover` of a Tirecoque, `dizzy` of a Tufarque: loop=True.
  Events: `footstep` (played by the game), `hit` or `fire` on the frame of the blow, `impact`, `sfx:<sound>`.
* Hit parts (a guardian): `cv.tag = "tête"` before the pieces of each part, `cv.tag = None` before what is an effect (steam,
  dust, sparks); see outremonde_aieule_racine.py.  Its entry in RIGS of tools/assetgen/hitparts.py lists the same names, the
  first one taking what no tag reaches.  `flash`, `fade`, `over`, `heavy`, `steam_death` are safe there.
* Shots: ONE SCRIPT AND ONE SHEET PER REGION, in tools/assetgen (not in this folder): a function per shot that returns its 4 frames of
  16x16, drawn towards the right with this kit. outremonde_projectiles.py (Racines) and outremonde_projectiles_conduits.py are delivered:
  never touch them; for the Sables copy the second one to outremonde_projectiles_sables.py (`P = PAL["sables"]`, NAME, CLIPS, its
  `region`, and "outremonde_projectiles_conduits" added to the sheets it checks for a clip named twice). Pale edges: P.solid(P.brine), P.solid(P.flare); a ring of salt: `wheel` in
  P.salt; a jet of sand: `geyser(cv, c, 13, 6, i / 4, P.lined(P.dust, "#4a2418"), core=P.flare)`; a petal: `shard`; a jar: `urn`.
  For the Forge copy outremonde_projectiles_sables.py to outremonde_projectiles_forge.py (P = PAL["forge"], NAME, CLIPS, `region`, and "outremonde_projectiles_sables" added to the
  sheets it checks): 5 rows of 4 frames, 64x80, in the order of the sheets: goutte_fonte: `droplet(cv, (10, 8), 4, P.solid(P.flare), stretch=, low=P.ember)`; etincelle_fer: `burst(cv, (8, 8), 6, P.solid(P.flare), turn=, n=2)`
  or the `tpoly` of its sheet; larme_scorie: `droplet(cv, (11, 8), 3.4, P.slag, tail=1.8)`, LYING, its belly to the right; creuset_plein: `crucible(cv, (8, 4), 11, 9, P.iron, fill=1, heat=0, pits=0)` on a
  TCanvas(W, H, rot=TAU * i / 4, center=(8, 8)); limaille: `filings(cv, (8, 8), 4, P.solid(P.flare), turn=i / 12, link=P.ember)`.
  For the Lacs copy outremonde_projectiles_forge.py to outremonde_projectiles_lacs.py (P = PAL["lacs"], NAME, CLIPS, `region`, and "outremonde_projectiles_forge" added to the sheets it checks): 6 rows, 64x96, in the order
  of the sheets. A shot keeps its clear edge or its white gleam, and an outline: `bubble(cv, (8, 8), 5, P.solid(P.water), gleam=P.flare)`, its inside seen through: `over(fade(inside, 0.6), ring)`, two canvases; `tear` or `droplet` in
  P.flesh; `pearl(cv, (8, 8), 4, P.nacre, turn=i / 4)`; `spray` in P.bare(P.tuf); a star: `burst(cv, c, r, P.flare, tone=1)`, hollow=0.6 on the next frame.

For the x4 to be the same drawing: draw on the canvas only.  Never effects.py, boss_a_common.shake / motes / ring,
drakonys_common.motes, raster.put / shift / paste with pixel numbers, `img[y, x]`, nor a random draw per pixel.
Deterministic: no random without a fixed seed.

    python3 tools/assetgen/characters/outremonde_common.py     the self-check (builds the five examples in memory)
"""
import argparse
import copy
import math
import os
import re
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
for _d in (HERE, os.path.dirname(HERE)):  # this folder, and tools/assetgen for `common`
    if _d not in sys.path:
        sys.path.insert(0, _d)

import numpy as np  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402

import raster  # noqa: E402
import sheet as sheet_mod  # noqa: E402
from boss_a_common import bezier, mat  # noqa: E402,F401  (bezier: re-exported)
from boss_c_common import Pose  # noqa: E402,F401
from common.palette import OUTLINE, hex_rgba  # noqa: E402
from drakonys_common import fin, frame, lerp2, polar, spike, wave  # noqa: E402,F401
from raster import LABELS, Canvas, TCanvas, downsample, flip_h, ik2, paste, smooth  # noqa: E402,F401
from sheet import Sheet  # noqa: E402

PI = math.pi
TAU = 2 * PI
BG = hex_rgba("#07110f")  # the background of the Outremonde: what every creature is read against

# ------------------------------------------------------------------ palettes (light -> dark, five tones)
TH = [0.84, 0.64, 0.44, 0.24]         # the thresholds of every material here: a lit ball shows mostly tones 0 to 2
TH_METAL = [0.91, 0.73, 0.5, 0.28]    # the metals: a short bright glint, a wide middle, an early shade
T = (0.92, 0.74, 0.54, 0.34, 0.12)    # `flat=T[k]`: exactly tone k of any material here
LIGHTS = ("sap", "sap_green", "spore", "eye", "pilot", "steam", "fulgur", "dust", "brine", "flare", "acid", "ember", "coral", "water")  # emissive: never darkened by an inner contour
RIMMED = ("eye", "acid", "ember", "coral")  # the lights that keep the outline: they lie on the silhouette's edge
METALS = ("copper", "iron", "steel", "verdigris", "rust")

REGIONS = {
    # Les Racines suspendues, « la forêt lente »: a forest hanging from a cave's ceiling. Nothing but the colours of the
    # region's style sheet (its ramps, completed to five tones with its own colours; the lights' tones 0 to 3 are its four).
    "racines": dict(
        bark=["#c49a6c", "#96704c", "#6e4b36", "#4a3228", "#2b1d1a"],
        bark_dark=["#96704c", "#6e4b36", "#4a3228", "#2b1d1a", "#0b0f1e"],
        root=["#e9e2c4", "#c49a6c", "#96704c", "#6e4b36", "#4a3228"],
        seed=["#e9e2c4", "#cfe8c0", "#c49a6c", "#96704c", "#6e4b36"],
        moss=["#cfe8c0", "#b9f5a8", "#6fd58a", "#2f9a5c", "#1f6b45"],
        leaf=["#b9f5a8", "#6fd58a", "#2f9a5c", "#1f6b45", "#143d2c"],
        shroom=["#ffe0f2", "#ff7cc0", "#c2408c", "#6e1f52", "#2b1d1a"],
        thorn=["#ff7cc0", "#c2408c", "#6e1f52", "#2b1d1a", "#0b0f1e"],
        fang=["#eafff4", "#e9e2c4", "#c49a6c", "#96704c", "#6e4b36"],
        sap=["#fff2b0", "#ffc24a", "#e08a2c", "#8a4a1c", "#4a3228"],
        sap_green=["#eafff4", "#7cf0a8", "#2fb98a", "#1f6b45", "#143d2c"],
        spore=["#ffe0f2", "#ff7cc0", "#c2408c", "#6e1f52", "#2b1d1a"],
        eye=["#eafff4", "#fff2b0", "#ffc24a", "#e08a2c", "#8a4a1c"]),
    # Les Conduits, « sous pression »: living things grown inside pipes, wearing the metal they swallowed. Tone 2 is
    # each metal's base colour in the style sheet, tone 1 its light, tone 0 its edge, tone 3 its shade.
    "conduits": dict(
        copper=["#ffc08a", "#d9824a", "#a4552f", "#6b3524", "#2a2f4a"],
        iron=["#b4bce6", "#7d86c0", "#4a5378", "#2a2f4a", "#0d0f22"],
        steel=["#ffffff", "#b4bce6", "#7d86c0", "#4a5378", "#2a2f4a"],
        verdigris=["#9be8b0", "#7fd0bd", "#3f8f86", "#23514f", "#0d0f22"],
        rust=["#d9824a", "#c25a2a", "#8a3b22", "#6b3524", "#2a2f4a"],
        lichen=["#9be8b0", "#5fae8a", "#3f8f86", "#23514f", "#0d0f22"],
        flesh=["#a7b4dc", "#7d86c0", "#4a5378", "#2a2f4a", "#0d0f22"],
        hide=["#d9824a", "#a4552f", "#8a3b22", "#6b3524", "#2a2f4a"],
        glass=["#ffffff", "#a9e4ff", "#4a5378", "#16283e", "#0d0f22"],
        hole=["#2a2f6e", "#1d2350", "#16283e", "#0d0f22", "#0d0f22"],
        pilot=["#ffffff", "#dff2ff", "#6fc4ff", "#2f6dff", "#16283e"],
        steam=["#ffffff", "#dfe8ff", "#a7b4dc", "#7d86c0", "#4a5378"],
        eye=["#ffffff", "#a9e4ff", "#6fc4ff", "#4a5378", "#2a2f4a"]),
    # Les Sables creux: beasts of packed sand, salt and glass, in lying beds. The style sheet's ramps, light to dark. The
    # ceiling: no matter of a body above L* 80 (the self-check measures it), so that the heart, at rest, is the lightest
    # point; what is lighter (`brine` 0, `flare` 0 to 2) is for the shots and the one frame of a blow.
    "sables": dict(
        sandstone=["#eaa85e", "#d98f4c", "#c9783c", "#8a4a28", "#4a2418"],
        salt=["#d3c2c0", "#b8a5a8", "#9a8796", "#7d6a7c", "#5d4a5e"],
        chitin=["#b57a78", "#86505c", "#5e3347", "#3b2033", "#1f1220"],
        amber=["#f7b548", "#efa436", "#e08a1e", "#a34a0e", "#5a2208"],
        clay=["#f2b594", "#d98062", "#b3543a", "#7f3527", "#4d1f1c"],
        glass=["#7fcdb9", "#5fbaa8", "#3fa596", "#1f6d66", "#123f3d"],
        hole=["#5e3347", "#3b2033", "#1f1220", "#1a0d16", "#1a0d16"],
        fulgur=["#ffffff", "#d6fffa", "#08f0e2", "#0a9c96", "#123634"],
        dust=["#eaa85e", "#d98f4c", "#c9783c", "#8a4a28", "#4a2418"],
        brine=["#f3e7da", "#d3c2c0", "#b8a5a8", "#9a8796", "#5d4a5e"],
        flare=["#fffaf0", "#ffe9a8", "#ffd69a", "#eaa85e", "#c9783c"],
        eye=["#f7b548", "#efa436", "#e08a1e", "#a34a0e", "#5a2208"]),
    # La Forge noyée: foundry tools come alive in the lava, cast in one block, lit from below. The style sheet's ramps, light to dark, the
    # same ceiling as the Sables (L* 80, measured): the heart, at rest, is at 92. The embers are its three tones, twice where a step has none.
    "forge": dict(
        iron=["#87939d", "#5b656e", "#3b4249", "#23282e", "#121417"],
        scale=["#bb8272", "#955851", "#6e3a3d", "#45222a", "#24131a"],
        slag=["#b7ca86", "#87a04a", "#5a6e2c", "#36431d", "#1c2310"],
        blue=["#a9c2ea", "#6d8fd0", "#3f5da3", "#26386b", "#141b33"],
        foam=["#cfc6b0", "#aca18c", "#857b6a", "#5e564a", "#3a352e"],
        hole=["#3b4249", "#23282e", "#121417", "#0e0b0d", "#0e0b0d"],
        ember=["#ff7a3a", "#ff7a3a", "#c2481c", "#5a1a0c", "#5a1a0c"],
        acid=["#ffffff", "#f2ffd0", "#a6ff1f", "#2f5a10", "#232b17"],
        steam=["#cfc6b0", "#cfc6b0", "#aca18c", "#857b6a", "#5e564a"],
        flare=["#fff2d0", "#ff9a3a", "#ff7a3a", "#c2481c", "#5a1a0c"],
        eye=["#d8b45c", "#d8b45c", "#955851", "#45222a", "#0e0b0d"]),
    # Les Lacs du dessous: blind, discoloured beasts of a water without light, soft flesh and the limestone the drops laid on it. The style sheet's ramps,
    # light to dark, under the lowest ceiling of the bestiary: no surface above L* 60 (61 for the nacre), tone 0 for reflections of 1 pixel alone (the
    # self-check measures it). `gill` is the crest and nothing else, `water` lines and drops, `coral` the heart alone, `flare` the shots and the one frame of a flash.
    "lacs": dict(
        flesh=["#a89ca0", "#9a8d96", "#857984", "#574c5b", "#2f2836"],
        tuf=["#a49d8f", "#969085", "#77726a", "#4b4742", "#292826"],
        nacre=["#a39fab", "#9690a2", "#837f95", "#5b586f", "#38364a"],
        water=["#87a0a9", "#627f8c", "#3b5766", "#203543", "#101d28"],
        gill=["#b04a5c", "#8a3247", "#5e1f33", "#3a1422", "#3a1422"],
        vein=["#7d3145", "#7d3145", "#7d3145", "#7d3145", "#7d3145"],
        coral=["#ffffff", "#ffe6df", "#ff9a8c", "#6b1f2a", "#2c1f26"],
        rim=["#2a2430", "#2a2430", "#2a2430", "#2a2430", "#2a2430"],
        flare=["#ffffff", "#ffe6df", "#ff9a8c", "#6b1f2a", "#2c1f26"]),
}
LINES = {"conduits": hex_rgba("#0d0f22"), "sables": hex_rgba("#1a0d16"), "forge": hex_rgba("#0e0b0d"),
         "lacs": hex_rgba("#080a10")}  # a region's outline, when it is not the game's
BACKDROPS = {  # the contact sheets, by region (a class's REGION): the two backgrounds, the marks, the text
    "racines": (BG, (11, 26, 23, 255), (38, 74, 62, 255), (200, 226, 212, 255)),
    "conduits": (hex_rgba("#14162e"), hex_rgba("#22264a"), hex_rgba("#4a5378"), hex_rgba("#b4bce6")),
    "sables": (hex_rgba("#3a2230"), hex_rgba("#6b3a22"), hex_rgba("#9a6a48"), hex_rgba("#eaa85e")),
    "forge": (hex_rgba("#120c0d"), hex_rgba("#3a1612"), hex_rgba("#6e3a3d"), hex_rgba("#cfc6b0")),
    "lacs": (hex_rgba("#0c1424"), hex_rgba("#13263a"), hex_rgba("#3b5766"), hex_rgba("#969085"))}

DARK = mat("om_dark", ["#2b1d1a", "#0b0f1e"], th=[0.5])  # pupils, closed eyes, a mouth: flat=T[0] / T[4] picks one


class Pal:
    """The materials of a region, by name (`P.bark` ...); `hex` keeps the colours."""

    def __init__(self, key):
        self.key, self.hex, self.line = key, REGIONS[key], LINES.get(key, OUTLINE)
        self._twins = {}
        for k, hs in self.hex.items():
            assert len(hs) == 5, (key, k)
            setattr(self, k, mat("om_%s_%s" % (key, k), hs, emissive=k in LIGHTS,
                                 outline=None if k in LIGHTS and k not in RIMMED else self.line,
                                 th=TH_METAL if k in METALS else TH))

    def _twin(self, m, kind, make):
        if (id(m), kind) not in self._twins:
            self._twins[(id(m), kind)] = make()
        return self._twins[(id(m), kind)]

    def far(self, m):
        """`m` one tone darker (its deepest tone becomes the outline's colour): the far limbs, the layers at the back."""
        return self._twin(m, "far", lambda: raster.Mat(m.ramp[1:] + [self.line], outline=m.outline, emissive=m.emissive,
                                                        thresholds=m.thresholds, name=m.name + "_far"))

    def bare(self, m):
        """`m` without the outline: the style sheet's three exceptions (the filaments of a pappus, the membrane of a
        samara's blade, a bubble of sap), and anything laid on the silhouette's edge that must not thicken it."""
        return self._twin(m, "bare", lambda: raster.Mat(m.ramp, outline=None, emissive=m.emissive,
                                                        thresholds=m.thresholds, name=m.name + "_bare"))

    def solid(self, m):
        """The light `m` with the game's outline: a bulb, a fruit, a lantern on the silhouette."""
        return self._twin(m, "solid", lambda: raster.Mat(m.ramp, outline=self.line, emissive=m.emissive,
                                                          thresholds=m.thresholds, name=m.name + "_solid"))

    def lined(self, m, line):
        """`m` with a softer outline, `line` one of the region's colours ("#4a2418"): a shot of sand or of powder."""
        return self._twin(m, "lined" + line, lambda: raster.Mat(m.ramp, outline=hex_rgba(line), emissive=m.emissive,
                                                                thresholds=m.thresholds, name=m.name + "_lined"))

    def cold(self, m):
        """`m` once the iron is quenched (`chill`): its light tones one step down; an ember or a flare black iron, the heart and the eyes out;
        the vapour as it was."""
        kind = next((k for k in ("ember", "flare", "acid", "eye", "steam") if m.name.startswith("om_%s_%s" % (self.key, k))), None)
        if kind == "steam":
            return m
        r = m.ramp
        ramp = [r[1], r[2], r[2], r[3], r[4]] if kind is None else [hex_rgba({"acid": "#232b17", "eye": "#121417"}.get(kind, "#23282e"))] * 5
        return self._twin(m, "cold", lambda: raster.Mat(ramp, outline=m.outline, emissive=kind == "acid", thresholds=m.thresholds, name=m.name + "_cold"))

    def drained(self, m):
        """`m` once the water has gone (`drain`): its light tones one step down; the vein and the gills grey, the heart out; the water as it was."""
        kind = next((k for k in ("gill", "vein", "coral", "rim", "water") if m.name.startswith("om_%s_%s" % (self.key, k))), None)
        if kind == "water":
            return m
        r = m.ramp
        ramp = [r[1], r[2], r[2], r[3], r[4]] if kind is None else [hex_rgba("#574c5b" if kind in ("gill", "vein") else "#2c1f26")] * 5
        return self._twin(m, "drained", lambda: raster.Mat(ramp, outline=m.outline, emissive=kind in ("coral", "rim"), thresholds=m.thresholds, name=m.name + "_drained"))


PAL = {k: Pal(k) for k in REGIONS}


# ------------------------------------------------------------------ pieces
def finish(cv, line=1):
    """Renders the canvas. The inner contours between pieces darken by `line` tones: 1 for the small frames (two
    blur them), 2 from about 64 pixels up."""
    for pid in cv.part_line:
        cv.part_line[pid] = min(cv.part_line[pid], line)
    return cv.render()


def _px(v):
    return int(math.floor(v + 0.5))  # round() is banker's: a centre on .5 would jump between frames


def _snap(q, d):
    """The centre of a disc `d` pixels across nearest to `q`: a pixel's centre if `d` is odd, a corner if even."""
    return (math.floor(q[0]) + 0.5, math.floor(q[1]) + 0.5) if d % 2 else (float(_px(q[0])), float(_px(q[1])))


def _dot(cv, q, r, m, tone, **kw):
    """A pixel-true disc at the frame point `q` (already through `cv.T`): `round(2r)` pixels across, its centre
    snapped so that it stays symmetrical and never falls between pixels; the same disc, smooth, at xK."""
    d = max(1, _px(2 * r))
    return cv.disc(_snap(q, d), 0.56 if d == 1 else d / 2.0, m, flat=T[tone], **kw)


def blob(cv, ells, m):
    """One volume (a torso, a head): the union of ellipses (centre, rx, ry, angle), a single piece. Returns its
    mask (for `moss`)."""
    cv.part()
    for (c, rx, ry, a) in ells:
        cv.tellipse(c, rx, ry, m, ang=a)
    return cv.pid == cv.cur


def layers(cv, ells, m):
    """Plates of bark in layers: each ellipse (centre, rx, ry, angle) its own piece, over the previous one (an
    inner contour between them). Returns the mask of the last one."""
    mask = None
    for (c, rx, ry, a) in ells:
        cv.part()
        mask = cv.tellipse(c, rx, ry, m, ang=a)
    return mask


def root_pts(base, ang, ln, n=6, curl=0.0, sway=0.0, phase=0.0):
    """The points of a root or a tentacle: from `base` towards `ang`, `ln` long, turning by `curl` radians in all
    (more near the tip), waved by `sway` pixels at the tip (a wave running to the tip: phase = TAU * i / n)."""
    pts, (x, y) = [base], base
    for i in range(n):
        a = ang + curl * ((i + 1) / n) ** 1.5
        x, y = x + math.cos(a) * ln / n, y + math.sin(a) * ln / n
        pts.append((x, y))
    return wave(pts, sway, phase) if sway else pts


def root(cv, pts, r0, m, r1=0.6):
    """A tapered root along `pts` (root_pts, bezier, your own), `r0` thick at the base, `r1` at the tip. Returns
    its mask."""
    n = len(pts) - 1
    cv.part()
    return cv.tchain(pts, [r1 + (r0 - r1) * (1 - i / n) ** 0.8 for i in range(n + 1)], m)


def leaf(cv, base, ang, ln, wd, m, vein=True, curl=0.0):
    """A pointed leaf from `base` towards `ang` (`wd` = half width, 1 at least), its midrib one dark line.
    Returns the tip."""
    c, s = math.cos(ang), math.sin(ang)

    def at(u, v):
        v += curl * (u / ln) ** 2 * ln * 0.3
        return (base[0] + c * u - s * v, base[1] + s * u + c * v)
    top, bot = [], []
    for i in range(1, 6):
        t = i / 6
        w = wd * math.sin(PI * t ** 0.8) * (1.0 - 0.15 * t)
        top.append(at(ln * t, -w))
        bot.append(at(ln * t, w))
    cv.part()
    cv.tpoly([at(0, 0)] + top + [at(ln, 0)] + bot[::-1], m, bevel=1.2, base=0.6)
    if vein and ln >= 5:
        cv.tline(at(0.5, 0), at(ln * 0.8, 0), m, inten=T[3], decal=True)
    return at(ln, 0)


def thorn(cv, base, ang, ln, hw, m, curve=0.35):
    """A curved thorn, fang or claw (`hw` = half width at the base). Returns the tip."""
    cv.part()
    return spike(cv, base, ang, ln, hw, m, curve=curve)


def cap(cv, c, rx, ry, m, ang=0.0, spots=(), spot_m=None, gills=None):
    """A mushroom cap: a dome on its base line through `c`, `rx` wide each side, `ry` high, tilted by `ang`.
    `spots`: [(u, v, r)] in the dome (u -1..1 along the base, v 0..1 upwards) of `spot_m`; `gills`: the material
    of the underside showing below the base. Returns the dome's mask."""
    q, a = cv.T(c), ang + cv.t_rot
    ca, sa = math.cos(a), math.sin(a)
    rx, ry = rx * abs(cv.t_s[0]), ry * abs(cv.t_s[1])
    if gills is not None:
        cv.part()
        cv.ellipse(q, rx * 0.88, max(0.8, ry * 0.3), gills, ang=a, flat=T[2])
    cv.part()
    mask = cv.ellipse(q, rx, ry, m, ang=a, within=lambda px, py: (py - q[1]) * ca - (px - q[0]) * sa <= 0.0)
    for (u, v, r) in spots:
        _dot(cv, (q[0] + u * rx * ca + v * ry * sa, q[1] + u * rx * sa - v * ry * ca), r, spot_m or m, 0,
             decal=True, clip=mask)
    return mask


def samara(cv, c, ang, ln, m, wing=None, turn=1.0):
    """A winged seed: the seed at `c`, its blade `ln` long towards `ang`; `turn` (-1..1, the cosine of its spin)
    narrows the blade as a falling seed twirls; `wing`: the blade's material (the seed's by default)."""
    at = frame(c, ang)
    w = ln * 0.32 * max(0.3, abs(turn))
    cv.part()
    cv.tpoly([at(0, -0.6), at(ln * 0.45, -w), at(ln * 0.9, -w * 0.8), at(ln, 0), at(ln * 0.7, w * 0.4), at(0, 0.6)],
             wing or m, bevel=1.0, base=0.72)
    cv.tline(at(0.5, 0.1), at(ln * 0.85, w * 0.15), m, inten=T[3], decal=True)
    cv.part()
    cv.tellipse(c, max(1.0, ln * 0.22), max(0.9, ln * 0.17), m, ang=ang)


def eye(cv, c, r, m, open=1.0, look=(1.0, 0.0), lid=None, frown=0.0):
    """A frank eye, pixel-true: `round(2r)` pixels across (r = 1: 2x2, 1.5: 3x3, 2 and more: round), never tilted
    nor squashed. The iris is the light `m`, the dark pupil goes towards `look` (-1..1 each way), a glint from 3
    pixels. `open`: 1 open, 0.5 half-closed (the lid, a body material, comes down), 0 closed (a dark line);
    `frown` > 0 slants the lid down towards the front: an angry eye."""
    d = max(2, _px(2 * r))
    R = d / 2.0
    cx, cy = _snap(cv.T(c), d)
    cv.part(line=False)
    if lid is not None and (open < 1.0 or frown):
        cv.disc((cx, cy), R, lid, flat=T[3])
    if open < 0.25:
        y = cy if d % 2 else cy + 0.5
        cv.capsule((cx - R + 0.5, y), (cx + R - 0.5, y), 0.5, 0.5, DARK, flat=0.3)
        return

    def shown(px, py):  # below the lid
        return py - (cy - R) >= (1.0 - open) * d + frown * (px - cx)
    cv.disc((cx, cy), R, m, flat=T[1] if d < 4 else T[2], within=shown)
    if d >= 4:  # a darker rim at the bottom right
        cv.disc((cx - 0.5, cy - 0.5), R - 0.5, m, flat=T[1], within=shown)
    pd = max(1, _px(d * 0.4))
    k = (d - pd) / 2.0
    _dot(cv, (cx + look[0] * k, cy + look[1] * k), pd / 2.0, DARK, 4, within=shown)
    if d >= 3 and open >= 0.75:
        _dot(cv, (cx - R * 0.45, cy - R * 0.45), 0.5, m, 0, within=shown)


def heart(cv, c, r, m, pulse=0.0, decal=True, halo=True):
    """THE light of the creature, always its brightest pixels: a core of sap about `r` in radius, in frank bands.
    `pulse`: 0 at rest (the colour, tone 1, with a bright middle); up to 1 it brightens (0.5: all bright, the lighter
    frame of an idle: `breath(i, n)`) then flares (1: one pixel bigger all round, white inside, a wider halo: a
    telegraph, `windup(i, n)`); below 0 it goes out (-0.5 dull, tone 2: a hurt; -1 out, tone 3: from the 2nd or 3rd
    frame of a death). `halo`: a ring one or two tones deeper around the core (False: the bare pearl). decal=True: a
    glow under the bark, only over what is already drawn; False: a bulb of its own (`P.solid(m)` for an outline)."""
    d = max(1, _px(2 * cv._r(r)))
    q = _snap(cv.T(c), d)
    lv = _px(2 * max(-1.0, min(1.0, pulse)))  # -2 out, -1 dull, 0 at rest, 1 bright, 2 flaring
    hw = max(1, _px(d * 0.2))  # the halo's width
    R = d / 2.0 + (lv == 2)
    cv.part(line=False)

    def ring(rad, tone, at=q):
        if rad >= 0.5:
            cv.disc(at, 0.56 if rad == 0.5 else rad, m, flat=T[tone], decal=decal)
    if halo and lv == 2:
        ring(R + 2 * hw, 3)
    if halo and lv > -2:
        ring(R + hw, 2 if lv > 0 else 3)
    ring(R, {-2: 3, -1: 2, 0: 1, 1: 0, 2: 1}[lv])
    if lv == 2 or (lv == 0 and d >= 3):
        ring(R - 1, 0)
    elif lv == 0 and d == 2:  # a pearl of 2x2: its top left pixel
        ring(0.5, 0, (q[0] - 0.5, q[1] - 0.5))


def vein(cv, pts, m, tone=2):
    """A line of sap along `pts`, over what is already drawn (from the heart out to the limbs, the leaves)."""
    for a, b in zip(pts[:-1], pts[1:]):
        cv.tline(a, b, m, inten=T[tone], decal=True)


def moss(cv, mask, m, depth=2.0, cover=0.5, phase=0.0, bias=0.06):
    """Moss laid on a volume: the top `depth` pixels of `mask` (what the piece just drawn returned), over the upper
    `cover` of its height, the lower edge scalloped, shaded by the volume under it. Call it right after its volume."""
    if mask is None or not mask.any():
        return mask
    rows = np.arange(mask.shape[0])[:, None]
    top = np.where(mask.any(0), mask.argmax(0), mask.shape[0])[None, :]
    y0, y1 = top.min(), np.nonzero(mask.any(1))[0].max() + 1
    x = (np.arange(mask.shape[1])[None, :] + 0.5) / cv.R
    edge = depth * (0.74 + 0.26 * np.sin(x * 2.3 + phase) * np.cos(x * 0.9 + 2.0 * phase))
    sel = mask & ((rows - top) / cv.R < edge) & (top - y0 < cover * (y1 - y0))
    return cv.put(sel, cv.inten, m, bias, decal=True)


def leg(cv, hip, foot, m, r=0.9, bend=1.0, toe=1.2, l1=None, l2=None):
    """A small two-jointed leg from `hip` down to `foot` (`bend` +1: the knee forward, -1: backward), a toe
    `toe` long pointing forward (0: none). Returns the knee."""
    d = math.hypot(foot[0] - hip[0], foot[1] - hip[1])
    knee = ik2(hip, foot, l1 or d * 0.62, l2 or d * 0.62, bend)
    cv.part()
    cv.tcapsule(hip, knee, r, r * 0.9, m)
    cv.tcapsule(knee, foot, r * 0.9, r * 0.8, m)
    if toe:
        cv.tcapsule(foot, (foot[0] + toe, foot[1]), r * 0.8, r * 0.7, m)
    return knee


def leaf_wing(cv, sh, ang, ln, m, n=3, spread=0.9, rows=2, m2=None, wd=None):
    """A wing of leaves in layers, fanned from the shoulder `sh`: the leading leaf (`ln` long) towards `ang`, `n`
    leaves in all, shorter and shorter over `spread` radians behind it (negative: the other way), then `rows` - 1
    shorter rows on top (of `m2`). Flap by moving `ang` and `spread`. Returns the tips of the long row."""
    wd = wd or ln * 0.2
    tips = []
    for row in range(rows):
        for k in reversed(range(max(1, n - row))):  # the trailing leaf first, the leading one on top
            f = (k + 0.5 * row) / max(1, n - 1)
            tip = leaf(cv, sh, ang - spread * f, ln * (1.0 - 0.42 * row) * (1.0 - 0.16 * k), wd * (1.0 - 0.1 * k),
                       m if row == 0 else (m2 or m), vein=row == 0)
            if row == 0:
                tips.insert(0, tip)
    return tips


def membrane_wing(cv, sh, ang, ln, m, rib=None, n=3, spread=1.0, scallop=0.3):
    """A membrane wing (a bat's, a dry leaf's): `n` ribs fanned from `sh`, the first (`ln` long) towards `ang`, the
    others over `spread` radians behind it, a scalloped membrane of `m` between them. Returns the rib tips."""
    tips = [polar(sh, ang - spread * k / max(1, n - 1), ln * (1.0 - 0.14 * k)) for k in range(n)]
    fin(cv, sh, polar(sh, ang - spread - 0.5, ln * 0.25), tips, m, rib or m, scallop=scallop)
    cv.part()
    cv.tcapsule(sh, tips[0], 0.9, 0.6, rib or m)
    return tips


def spores(cv, c, t, m, n=5, r=7.0, rise=7.0, seed=1, size=0.5, tone0=0):
    """Spores drifting up around `c`: `n` motes on a fixed pattern (`seed`), spread `r` pixels each side, each
    rising `rise` pixels while it sways and fades; a loop of period 1 in `t` (t = i / frames). Drawn first they
    stay behind the body, last they float in front. `tone0`: the tone they are born with (1 for motes of P.steam:
    its white is the heart's)."""
    rng = np.random.default_rng(seed)
    cv.part(line=False)
    for x0, ph, sw in rng.random((n, 3)):
        u = (t + ph) % 1.0
        _dot(cv, cv.T((c[0] + (2 * x0 - 1) * r + (0.5 + sw) * math.sin(TAU * (u + ph)), c[1] - rise * u)), size, m,
             min(3, tone0 + int(u * (4 - tone0))))


# ------------------------------------------------------------------ pieces of the Conduits (metal, glass, steam)
_LIT = raster.LIGHT2 / math.hypot(*raster.LIGHT2)


def arc(c, r, a0, a1, n=12, ry=None):
    """`n` + 1 points along an arc of ellipse, from the angle `a0` to `a1` (for `pipe`, `rivets`, `crest`)."""
    return [(c[0] + r * math.cos(a0 + (a1 - a0) * i / n), c[1] + (ry or r) * math.sin(a0 + (a1 - a0) * i / n))
            for i in range(n + 1)]


def _metal(v, s, r, shine=0.0, bounce=True):
    """The light on turned metal, in hard bands. `v`: -1..1 across it, `s`: how much the side v = 1 faces the light
    (-1..1), `r`: its half width in pixels. One clean line of tone 0, `shine` pixels in from the lit edge, a short
    tone 1, the body, a dark half; from 4 pixels of half width the shaded edge catches a reflection."""
    lit = s * v + 0.25 * np.sqrt(np.clip(1 - v * v, 0, 1))
    big = r >= 8  # a drum: its light and its shade take a third each
    tone = np.where(lit > np.where(big, 0.49, 0.42), 1, np.where(lit > np.where(big, -0.02, 0.16), 2, 3))
    edge = r * (1 - np.abs(v))
    line = (s * v > 0.0) & (np.abs(s) > 0.3) & (edge >= shine) & (edge < shine + 1)
    tone = np.where(line, 0, tone)
    if bounce:
        tone = np.where((s * v < 0) & (np.abs(s) > 0.3) & (r >= 3.9) & (edge < 1), 2, tone)
    return tone


def _pipe(cv, pts, r, m, shine, gloss):
    """`pipe`, returning (mask, v): v = -1..1 across it (1 on the left of the way from the first point)."""
    q = [cv.T(p) for p in pts]
    n = len(q) - 1
    rs = list(r) if hasattr(r, "__len__") else [r, r]
    if len(rs) != n + 1:
        rs = [rs[0] + (rs[1] - rs[0]) * i / n for i in range(n + 1)]
    rs = [max(0.5, cv._r(x)) for x in rs]
    H, W = cv.mat.shape  # only the box around it is computed: a guardian's x4 frame has a million samples
    (x0, x1), (y0, y1) = [(min(max(int((min(p[j] for p in q) - max(rs) - 1) * cv.R), 0), lim),
                           min(max(int((max(p[j] for p in q) + max(rs) + 2) * cv.R), 0), lim)) for j, lim in ((0, W), (1, H))]
    box = (slice(y0, y1), slice(x0, x1))
    px, py = cv.px[box], cv.py[box]
    best = np.full(px.shape, 1e9)
    v, s, rad, along = (np.zeros(px.shape) for _ in range(4))
    ends = np.ones(px.shape, bool)
    total = 0.0
    for i, (a, b) in enumerate(zip(q[:-1], q[1:])):
        ln = max(1e-6, math.hypot(b[0] - a[0], b[1] - a[1]))
        tx, ty = (b[0] - a[0]) / ln, (b[1] - a[1]) / ln
        x, y = px - a[0], py - a[1]
        u, w = x * tx + y * ty, x * ty - y * tx
        uc = np.clip(u, 0, ln)
        rr = rs[i] + (rs[i + 1] - rs[i]) * uc / ln
        d = np.hypot(u - uc, w) / rr
        new = d < best
        best = np.where(new, d, best)
        v = np.where(new, np.where(w >= 0, d, -d), v)
        s = np.where(new, ty * _LIT[0] - tx * _LIT[1], s)
        rad, along = np.where(new, rr, rad), np.where(new, total + uc, along)
        ends = np.where(new, ((i > 0) | (u >= -1e-6)) & ((i < n - 1) | (u <= ln + 1e-6)), ends)  # cut flat
        total += ln
    v = np.clip(v, -1, 1)
    tone = _metal(v, s, rad, shine)
    k = along / total  # polished here, worn there: the bright line stops short of the ends, and breaks once if long
    worn = (gloss < 1) | ((total > 4) & ((along < 1) | (along > total - 1))) | ((total > 11) & (np.abs(k - 0.68) < 0.07))
    tone = np.where((tone == 0) & worn, 1, tone)
    if gloss and total > 5:  # on a drum, a second glint, short, further in
        tone = np.where((rad >= 8) & (np.abs((np.sign(s) * v - 0.62) * rad) < 0.09 * rad) & (np.abs(k - 0.36) < 0.18) & (np.abs(s) > 0.3), 0, tone)
    mask, inten, across = np.zeros((H, W), bool), np.zeros((H, W), np.float32), np.zeros((H, W))
    mask[box], inten[box], across[box] = (best <= 1) & ends, np.array(T, np.float32)[tone], v
    cv.part()
    return cv.put(mask, inten, m), across


def pipe(cv, pts, r, m, shine=0.0, gloss=1):
    """A sleeve of pipe along `pts` (two points: a cylinder, lying or upright; more: an elbow, a snout), cut flat at
    both ends. `r`: its half width, or (first, last) for a cone, or one per point. The light line runs on the lit edge,
    or `shine` pixels in from it (1 or 2 for an upright body); `gloss`=0: worn, no bright line. Returns its mask."""
    return _pipe(cv, pts, r, m, shine, gloss)[0]


def drip(cv, c, ln, m, n=3, w=1.0, seed=1, tone=2):
    """Runs of patina down from `c` (under a flange, a ring, a rivet): `n` streaks side by side, `w` wide each, the
    longest `ln`; only over what is already drawn, of tone `tone`, lighter where it is lit."""
    q, rng = cv.T(c), np.random.default_rng(seed)
    for k, x in enumerate(rng.random(n)):
        cx = math.floor(q[0]) + 0.5 + (k - (n - 1) // 2) * w
        end = q[1] + ln * (1.0 if k == (n - 1) // 2 else 0.35 + 0.4 * x)
        half = w / 2 * np.clip((end - cv.py) / 1.5 + 0.35, 0.3, 1) if cv.R != 1 else w / 2
        sel = (np.abs(cv.px - cx) <= half) & (cv.py >= q[1]) & (cv.py <= end)
        cv.put(sel, np.maximum(cv.inten, T[tone]), m, decal=True)


def _seep(cv, c, d, w, r, m, clip):
    """The patina of a great ring (from 8 pixels of radius): three uneven runs, 3 to 2 pixels wide, that seep from its
    two joints (`d`: the pipe's way) and thin out as they fall, a light left edge; only on `clip`."""
    for side, v, ln, wide in ((-1, -0.1, 0.45, 3.0), (1, -0.3, 0.3, 2.0), (1, 0.25, 0.42, 3.0)):
        x, y = cv.T((c[0] + side * (w / 2 + wide / 2) * d[0] - v * r * d[1], c[1] + side * (w / 2 + wide / 2) * d[1] + v * r * d[0]))
        x, ln = _snap((x, y), int(wide))[0], cv._r(r) * ln
        t = (cv.py - y) / ln
        half = wide / 2 * np.clip(1.5 - 1.1 * t, 0.34, 1)
        sel = (np.abs(cv.px - x) <= half) & (t >= 0) & (t <= 1)
        cv.put(sel, T[2], m, decal=True, clip=clip)
        cv.put(sel & (cv.px < x - half + 1) & (t < 0.75), T[1], m, decal=True, clip=clip)


def flange(cv, c, ang, r, m, w=1.0, bolts=0, patina=None, turn=0.0):
    """The ring that joins two sleeves: across the pipe at `c` (the pipe runs towards `ang`), `r` its half height (1
    more than the pipe's), `w` its thickness. `bolts`: heads across a ring at least 3 thick, sliding as it spins by
    `turn` (turns). `patina`: the material that has run below it. Returns its mask."""
    d = (math.cos(ang), math.sin(ang))
    under = cv.occupied()
    mask, _ = _pipe(cv, [(c[0] - d[0] * w / 2, c[1] - d[1] * w / 2), (c[0] + d[0] * w / 2, c[1] + d[1] * w / 2)], r, m, 0, 1)
    a = ang + cv.t_rot
    for k in range(bolts):
        p = (k + 0.5 + turn * bolts) / bolts % 1.0
        v = -math.cos(PI * p)
        q = cv.T((c[0] - d[1] * v * (r - 0.9), c[1] + d[0] * v * (r - 0.9)))
        _dot(cv, q, 0.5 + (w >= 5) * 0.5, m, 0, decal=True)
    if patina is not None:
        if abs(math.cos(a)) > 0.7 and r >= 8:
            _seep(cv, c, d, w, r, patina, under & ~mask)
        elif abs(math.cos(a)) > 0.7:  # a lying pipe: it runs down both of its sides
            for side, ln in ((-1, 0.75), (1, 1.05)):
                p = (c[0] + side * (w / 2 + 0.5) * d[0], c[1] + side * (w / 2 + 0.5) * d[1])
                drip(cv, p, ln * r - 0.6, patina, n=1, tone=1)  # the ring's contour darkens it by one
        else:
            drip(cv, (c[0], c[1] + w / 2), max(2.0, r * 0.9), patina, n=max(1, _px(r * 1.2) | 1), seed=3)
    return mask


def rivets(cv, pts, n, m, r=0.5, tone=0):
    """`n` rivets (odd) evenly along `pts` (a line, `arc`, a polyline), the ends included, over what is drawn; each
    one a bright head and, when there is room, its shade below. `tone`=0: `m`'s edge colour."""
    q = [cv.T(p) for p in pts]
    ls = [0.0]
    for a, b in zip(q[:-1], q[1:]):
        ls.append(ls[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    for k in range(n):
        at = ls[-1] * (k / (n - 1) if n > 1 else 0.5)
        x, y = (float(np.interp(at, ls, [p[j] for p in q])) for j in (0, 1))
        d = max(1, _px(2 * r))
        x, y = _snap((x, y), d)
        if d > 1 or cv.R != 1:
            cv.disc((x + 0.35, y + 0.35), max(0.56, d / 2.0), m, flat=T[3], decal=True)
        _dot(cv, (x, y), r, m, tone, decal=True)


def bell(cv, a, b, r0, r1, m, hole=None, lip=None, open=1.0, depth=0.3, ribs=0, turn=None, rim=1.0, flare=2.0):
    """A horn: from its throat `a` (half width `r0`) it flares to its mouth `b` (`r1`; `flare` 1: a plain cone). The
    mouth, seen a little from the front, is an ellipse `depth` * r1 deep: a rolled lip `rim` pixels thick (`lip`, the
    horn's material by default) around rings of `hole` darker and darker; `open` 0..1 shuts it, `turn` (turns) makes
    the rings run inwards (an intake), `ribs` stripes the horn lengthwise. Under 6 pixels of radius the whole horn sits on
    whole pixels (like `gauge`): its mouth keeps its shape, a hole between two lips, wherever `dx` and `dy` put it. Returns
    (the horn's mask, the mouth's): draw a tongue, a shutter, a ball in the mouth with `clip=`."""
    n = 10
    q, ang, R = cv.T(b), math.atan2(b[1] - a[1], b[0] - a[0]) + cv.t_rot, cv._r(r1)
    dep, off = max(1.5 if R < 4 else 2.0, R * depth), cv.t_off
    if R < 6:
        across, along = max(2, _px(2 * R)), _px(2 * dep)
        lying = abs(math.cos(ang)) > abs(math.sin(ang))
        to = _snap(q, along if lying else across)[0], _snap(q, across if lying else along)[1]
        cv.t_off = off[0] + to[0] - q[0], off[1] + to[1] - q[1]
    prof = [r0 + (r1 - r0) * (i / n) ** flare for i in range(n + 1)]
    body, v = _pipe(cv, [lerp2(a, b, i / n) for i in range(n + 1)], prof, m, 0, 1)
    if ribs:
        k = np.floor((np.arcsin(v) / PI + 0.5) * ribs)
        cv.put(body & (k % 2 == 1) & (v < 0.8), cv.inten - 0.2, m, decal=True)
    if R < 6:
        q, cv.t_off = to, off
    ca, sa = math.cos(ang), math.sin(ang)
    x, y = cv.px - q[0], cv.py - q[1]
    u, w = x * ca + y * sa, -x * sa + y * ca
    cv.part()
    lip_mask = (u / dep) ** 2 + (w / R) ** 2 <= 1
    ny = np.clip((x * _LIT[0] + y * _LIT[1]) / np.maximum(np.hypot(x, y), 1e-3), -1, 1)
    cv.put(lip_mask, np.array(T, np.float32)[np.where(ny > 0.15, 0, np.where(ny > -0.5, 1, 2))], lip or m)
    iu, iw = max(0.5, dep - rim * (0.6 if dep < 2.5 else 1.0)), max(0.3, (R - rim) * max(0.0, open))
    rho = np.hypot(u / iu, w / iw)
    inside = lip_mask & (rho <= 1)
    if hole is not None and open > 0.02:
        k = np.floor((1 - np.clip(rho, 1e-3, 0.999)) * 4)
        if turn is None:
            tone = np.array([2, 1, 0, 3])[k.astype(int)] if R >= 6 else np.where(k < 1, 2, 3)
        else:
            tone = np.array([2, 1, 0, 3])[((k - math.floor(turn * 4 + 1e-6)) % 4).astype(int)]
        cv.put(inside, np.array(T, np.float32)[tone], hole)
    return body | lip_mask, inside


def flap(cv, hinge, ang, ln, w, m, taper=0.8):
    """A plate of metal on its hinge, `ln` long towards `ang`, `w` wide: a shutter, a louvre, a mandible, a fin.
    `taper`: the free end's width over the hinge's (0: a point). One bright edge on the side of the light. Returns
    its tip."""
    at = frame(hinge, ang)
    if w <= 1.0:
        cv.part()
        cv.tline(at(0.2, 0), at(ln - 0.5, 0), m, inten=T[1])
        return at(ln, 0)
    h = w / 2
    a, b, c, d = at(0, -h), at(ln, -h * taper), at(ln, h * taper), at(0, h)
    cv.part()
    mask = cv.tpoly([a, b, c, d], m, flat=T[2])
    (qa, qb), (qd, qc) = [cv.T(p) for p in (a, b)], [cv.T(p) for p in (d, c)]
    up = math.sin(ang + cv.t_rot) * _LIT[0] - math.cos(ang + cv.t_rot) * _LIT[1] > 0  # the side a-b faces the light
    for (p0, p1), tone in (((qa, qb), 0 if up else 3), ((qd, qc), 3 if up else 0)):
        dx, dy = p1[0] - p0[0], p1[1] - p0[1]
        e = np.abs((cv.px - p0[0]) * dy - (cv.py - p0[1]) * dx) / max(1e-6, math.hypot(dx, dy))
        if tone == 0 or w >= 3:
            cv.put(mask & (e < 1.0), T[tone], m, decal=True)
    return at(ln, 0)


def crest(cv, bases, up, ln, m, tip=None, w=1.0, lie=-PI + 0.25, stand=-PI / 2, sway=0.0, flat=0.6, taper=0.5):
    """THE CREST of this region: a row of fins, vents or louvres, one per base (x, y) or (x, y, length factor), given
    from the back to the front of the drawing. `up`: 0 lying (towards `lie`, `flat` of its length), 1 erect (towards
    `stand`, `ln` long): 0 at rest, `windup(i, n)` in EVERY telegraph; `lie` and `stand` may be lists, one angle per
    base (a wheel). `w`: 1 a line, more a plate (`flap`); `tip`: the material of its lighter point. Returns the tips."""
    tips = []
    for k, b in enumerate(bases):
        l0, s0 = (x[k] if hasattr(x, "__len__") else x for x in (lie, stand))
        a = l0 + (s0 - l0) * up + sway * (0.6 + 0.4 * (k % 2))
        size = (b[2] if len(b) > 2 else 1.0) * ln * (flat + (1 - flat) * up)
        end = flap(cv, b[:2], a, size, w, m, taper)
        if tip is not None:
            at = frame(b[:2], a)
            _dot(cv, cv.T(at(size - max(0.5, w * 0.4), 0)), max(0.5, w * 0.3), tip, 1)
        tips.append(end)
    return tips


def scute(cv, c, w, h, m, ang=0.0, lift=0.0):
    """One plate of an armour of scales, `w` x `h` around `c`: its raised back corner a tooth on the silhouette, a
    bright line down its back edge, a dark foot. Draw a row from the tail to the head, each over the last (step about
    0.8 w). `lift`: pixels it rises. Returns its mask."""
    at = frame((c[0], c[1] - lift), ang)
    x, y = w / 2, h / 2
    cv.part()
    mask = cv.tpoly([at(-x, y * 0.8), at(-x, -y), at(-x * 0.4, -y), at(x * 0.6, -y * 0.5), at(x, 0), at(x, y), at(-x * 0.7, y)],
                    m, flat=T[2])
    q, a = cv.T((c[0], c[1] - lift)), ang + cv.t_rot
    u = (cv.px - q[0]) * math.cos(a) + (cv.py - q[1]) * math.sin(a)
    v = -(cv.px - q[0]) * math.sin(a) + (cv.py - q[1]) * math.cos(a)
    top = v < -y + 1.6 + np.maximum(0, u + x * 0.4) * 0.5 * h / w
    for sel, tone in ((v > y * 0.35, 3), (top, 1), ((u < -x + 1.0) & (v < y * 0.35), 1), ((u < -x + 1.0) & (v < -y * 0.2), 0)):
        cv.put(mask & sel, T[tone], m, decal=True)
    return mask


def wheel(cv, c, r, w, m, squash=1.0, a0=None, a1=None, tone=None):
    """A ring of pipe seen from the front (a valve's rim), `r` its outer radius, `w` its thickness, the middle left
    empty; `squash` < 1 leans it. `a0`, `a1`: only the arc between these angles (a broken rim). `tone`: the whole ring in that
    tone, without light or shade (a halo). Returns its mask."""
    q, R, W_ = cv.T(c), cv._r(r), cv._r(w)
    x, y = (cv.px - q[0]) / squash, cv.py - q[1]
    d = np.hypot(x, y)
    v = (d - (R - W_ / 2)) / (W_ / 2)
    s = (x * _LIT[0] + y * _LIT[1]) / np.maximum(d, 1e-3)
    mask = np.abs(v) <= 1
    if a0 is not None:
        mask &= (np.arctan2(y, x) - a0 - cv.t_rot) % TAU <= a1 - a0
    cv.part(line=tone is None)
    if tone is not None:
        return cv.put(mask, T[tone], m)
    return cv.put(mask, np.array(T, np.float32)[_metal(np.clip(v, -1, 1), s, W_ / 2)], m)


def cymbal(cv, c, rx, ry, m, ang=0.0, dome=0.0, grooves=2, flip=False, patina=None):
    """A disc of beaten metal seen nearly from its edge, a thin lens `rx` x `ry` (half sizes) around `c`: a bright band,
    `grooves` rings round its front, a dark lower edge, a boss `dome` pixels high. `flip`: seen from below (dark, a
    lit lower rim); `patina`: a stain on its rim. Returns its mask."""
    q, a, k = cv.T(c), ang + cv.t_rot, cv._r(1.0)
    x, y = (cv.px - q[0]) / k, (cv.py - q[1]) / k
    u, v = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
    half = ry * np.clip(1 - (u / rx) ** 2, 0, 1) ** 0.7
    mask = (np.abs(v) <= half) & (np.abs(u) <= rx)
    tone = np.where(v > half * 0.45, 2, 1)
    front = v > 0.2 * ry
    for i in range(1, grooves + 1):
        g = i / (grooves + 0.7)
        d = np.hypot(u / rx, v / ry)
        grad = np.hypot(u / rx ** 2, v / ry ** 2) / np.maximum(d, 1e-3)
        tone = np.where((np.abs(d - g) < 0.5 * grad) & front, 2, tone)
    band = (np.abs(v + half - 1.5) < 0.5) & (np.abs(u / rx + 0.12) < 0.55)
    tone = np.where(band, 0, tone)
    tone = np.where(v > half - 1.0, 3, tone)
    if flip:
        tone = np.where(v > half - 1.0, 2, np.where(tone < 2, 3, 4))
    cv.part()
    cv.put(mask, np.array(T, np.float32)[tone], m)
    if patina is not None:
        cv.put(mask & (v > half - 1.6) & (u > -0.6 * rx) & (u < -0.1 * rx), T[1], patina, decal=True)
    if dome:
        cap(cv, (c[0] + math.sin(ang) * ry * 0.7, c[1] - math.cos(ang) * ry * 0.7), rx * 0.24, dome, m, ang=ang)
    return mask


def spring(cv, a, b, m, w=0.0, coils=4, r=0.5):
    """A coiled spring from `a` to `b`: `w` = 0 a line one pixel thick whose turns catch the light one after the other
    (a flea's leg); from 1.5, half its width: open coils in front of darker ones, squeezed as the ends come closer."""
    at = frame(a, math.atan2(b[1] - a[1], b[0] - a[0]))
    ln = math.hypot(b[0] - a[0], b[1] - a[1])
    cv.part()
    if not w:
        cv.tline(a, b, m, T[2])
        n = max(2, _px(ln / 2))
        for k in range(n):
            cv.tline(at((k + 0.05) * ln / n, 0.15), at((k + 0.05) * ln / n + 0.3, -0.15), m, T[0], decal=True)
        return
    for front in (0, 1):
        for k in range(coils):
            u0, u1 = ln * (k + 0.5 * (1 - front)) / coils, ln * (k + 0.5 * (2 - front)) / coils
            y = w if front else -w
            cv.tcapsule(at(u0, y), at(u1, -y), r, r, m, flat=T[1 if front else 2])
            if front:
                _dot(cv, cv.T(at(u1, -y)), 0.5, m, 0, decal=True)


def valve(cv, c, w, h, m, cap_m=None, lift=0.0):
    """A safety valve standing on `c` (the middle of its foot), `w` wide, `h` high: a collar, a short neck, a cap
    held by its stem; `lift`: the pixels the cap has jumped (steam leaves between the two). Returns (the top of the
    cap, the gap where `steam_jet` leaves)."""
    x, y = c
    top = y - h * 0.62
    if lift > 0:
        cv.part()
        cv.tcapsule((x, top), (x, top - lift), 0.5, 0.5, m, flat=T[1])
    pipe(cv, [(x, y), (x, top)], w * 0.32, m)
    flange(cv, (x, y - 0.5), -PI / 2, w * 0.42, m)
    cap(cv, (x, top - lift), w / 2, h * 0.38, cap_m or m)
    return (x, top - lift - h * 0.38), (x, top - lift * 0.5)


def auger(cv, base, ang, ln, hw, m, turn=0.0, threads=3, tip=2.0, back=None):
    """A screw that bores, `ln` long towards `ang`, `hw` its half width at the base: bright blades winding round a
    dark core (`back`, `m` by default), `turn` (turns) winds them towards the point, `tip` pixels of white point. A
    toothed silhouette. Returns the point."""
    at = frame(base, ang)
    q, a, k = cv.T(base), ang + cv.t_rot, cv._r(1.0)
    x, y = (cv.px - q[0]) / k, (cv.py - q[1]) / k
    u, w = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
    half = 0.5 + (hw - 0.5) * np.clip(1 - u / ln, 0, 1) ** 0.85
    v = np.clip(w / half, -1.3, 1.3)
    s = -math.sin(a) * _LIT[0] + math.cos(a) * _LIT[1]  # how much the side w > 0 faces the light
    f = (u / ln * threads + 0.32 * v - turn) % 1.0
    blade = f < 0.5
    cv.part()
    core = (u >= 0) & (u <= ln) & (np.abs(w) <= half - 0.5)
    cv.put(core, np.array(T, np.float32)[np.where(s * v > 0.1, 2, 3)], back or m)
    teeth = (u >= 0) & (u <= ln) & (np.abs(w) <= half + 0.3) & blade
    tone = np.where(s * v > 0.15, np.where(f < 0.22, 0, 1), np.where(s * v > -0.4, 2, 3))
    cv.put(teeth, np.array(T, np.float32)[tone], m)
    if tip:
        cv.put((u > ln - tip - 0.5) & (u <= ln) & (np.abs(w) <= half + 0.1), T[0], m)
    return at(ln, 0)


def _charge(pulse):
    """The step of the pilot's light: -2 out, -1 dull, 0 at rest, 1 and 2 bright, 3 pale, 4 white."""
    return int(4 * min(1.0, pulse) + 0.3) if pulse > 0 else (-2 if pulse <= -0.75 else -1 if pulse <= -0.25 else 0)


def _star(cv, q, small, glass):
    """The star of a broken glass `small` pixels across: uneven rays."""
    h, k = small / 2.0 - 0.5, (q[0] + 0.1 * small, q[1] - 0.1 * small)
    rays = ((-2.5, 1.2), (0.6, 0.9), (2.0, 1.1), (-0.8, 0.7), (2.9, 0.8))
    for a, d in rays[:3 if cv.R == 1 and small < 9 else 5]:
        if cv.R == 1:
            cv.line(k, polar(q, a, h * min(1.0, d)), glass, T[0], decal=True)
        else:
            cv.capsule(k, polar(q, a, h * d), 0.4, 0.2, glass, flat=T[0], decal=True)


def gauge(cv, c, r, m, pulse=0.0, rim=None, glass=None, box=False, level=None, needle=None, crack=False, halo=True):
    """THE HEART of a creature of the Conduits: a pilot flame `m` (P.pilot) behind a gauge glass. `r`: half its size in
    all, frame included, one number or (rx, ry); pixel-true and never tilted, like `heart`, whose contract it keeps.
    `pulse`: 0 at rest (deep blue, a light middle), 0.5 bright (the lighter frame of an idle: 0.5 * breath(i, n)),
    0.75 pale and as wide as the glass, 1 white, one pixel over its frame, the metal around lit blue (`windup(i, n)`,
    every telegraph); -0.5 dull (a hurt), -1 out (dark glass: from frame 2 of the death). Under 4 pixels there is no
    frame. `box`: a rounded window or a tube instead of a disc; `level` 0..1: a liquid that fills it to there;
    `needle`: the angle of a hand; `crack`: the glass starred. `rim`, `glass`: P.iron and P.glass. The flare only lights
    what is already drawn: in the middle of an open body (a wheel) give it a hub 3 pixels wider, or `halo`=False (a clean
    disc, nothing around). To centre it on a whole coordinate give a whole `r`, on a .5 one an `r` in .5. Returns its mask."""
    rim, glass = rim or PAL["conduits"].iron, glass or PAL["conduits"].glass
    rx, ry = r if hasattr(r, "__len__") else (r, r)
    dx, dy = (max(1, _px(2 * cv._r(z))) for z in (rx, ry))
    q = cv.T(c)
    qx, qy = _snap(q, dx)[0], _snap(q, dy)[1]
    small = min(dx, dy)
    lv = _charge(pulse)

    def win(g):  # the window grown by g pixels all round
        hx, hy = dx / 2.0 + g, dy / 2.0 + g
        x, y = np.abs(cv.px - qx), np.abs(cv.py - qy)
        if min(hx, hy) <= 0:
            return np.zeros(cv.mat.shape, bool)
        if min(hx, hy) <= 0.5:
            return (x <= max(hx, 0.56) - 0.0) & (y <= max(hy, 0.56))
        if box:
            return (x <= hx) & (y <= hy) & ((hx - x) + (hy - y) > (1.01 if min(hx, hy) >= 2 else 0.0))
        return (x / hx) ** 2 + (y / hy) ** 2 <= 1.0

    def lay(g, tone, mat_=m, **kw):
        return cv.put(win(g), T[tone], mat_, **kw)
    cv.part()
    full = lay(0, 3, glass)
    k = 0
    if small >= 4:
        k = -1  # the frame, one pixel
        ring = full & ~win(-1)
        lit = (cv.px - qx) * _LIT[0] + (cv.py - qy) * _LIT[1] > -0.3 * small
        cv.put(ring, np.where(lit, T[0], T[1]).astype(np.float32), rim)
        if lv == -2:
            cv.put(ring, np.where(lit, T[1], T[2]).astype(np.float32), rim)
    inner = win(k)
    cv.part(line=False)
    if lv > -2:
        core = k - 1 if small >= 7 and level is None else k
        wet = inner
        if level is not None:
            wet = inner & (cv.py >= qy + dy / 2.0 + k - max(0.0, min(1.0, level)) * (dy + 2 * k))
        shape = {-1: core, 0: core, 1: core, 2: core, 3: k, 4: k}[lv]
        cv.put(win(shape) & wet, T[{-1: 3, 0: 3, 1: 3, 2: 2, 3: 1, 4: 0}[lv]], m, decal=True)
        inset = max(1, _px((0.2 if lv == 1 else 0.24) * (small + 2 * shape)))
        mid = shape - inset
        if lv >= 0 and lv < 4:
            tone = {0: 2, 1: 2, 2: 1, 3: 0}[lv]
            if min(dx, dy) / 2.0 + mid >= 0.5:
                cv.put(win(mid) & wet, T[tone], m, decal=True)
            else:  # too small for a middle: its top left pixel
                _dot(cv, (qx - 0.5 * (dx % 2 == 0), qy - 0.5 * (dy % 2 == 0)), 0.5, m, tone, decal=True, clip=wet)
        if lv == 4:  # over the frame, and the light on the metal around
            seen = cv.pid < cv.cur
            for g, tone in () if not halo else ((2, 3),) if small < 7 else ((3, 3), (2, 2)):
                cv.put(win(g) & ~full & seen, T[tone], m, decal=True)
            cv.put(win(1), T[1], m, decal=halo)
            cv.put(win(0) & (wet if level is not None else full), T[0], m, decal=True)
        elif lv == 3 and halo:
            cv.put(win(1) & ~full, T[3], m, decal=True)
    if needle is not None:
        n = small / 2.0 - 1.5
        cv.line((qx, qy), (qx + math.cos(needle) * n, qy + math.sin(needle) * n), DARK if lv >= 3 else glass,
                T[4] if lv >= 3 else T[0] if lv > -2 else T[2], decal=True)
    elif small >= 6 and 0 <= lv < 3:  # the glass itself: a glint
        _dot(cv, (qx - 0.7 * (dx / 2.0 - 1.6), qy - 0.7 * (dy / 2.0 - 1.6)), 0.5 if small < 12 else 1.0, glass, 0, decal=True, clip=inner)
    if crack:
        _star(cv, (qx, qy), small, glass)
    return full


def flame(cv, c, w, h, m, pulse=0.0, lean=0.0, clip=None):
    """The pilot flame itself, standing on `c` (its foot), `w` wide, `h` high: a drop in three bands, always upright
    whatever the body does, its point `lean` pixels aside (a draught, a run). `pulse` as in `gauge`: deep blue, pale,
    then white at 1; nothing at -1. `clip`: the mask of the glass it burns in."""
    lv = _charge(pulse)
    if lv == -2:
        return
    q, w, h = cv.T(c), cv._r(w), cv._r(h)
    x, y = _snap(q, _px(w))[0], _px(q[1])
    cv.part(line=False)
    for size, tone in zip((1.0, 0.66, 0.34), {-1: (3, 3, 2), 0: (3, 2, 1), 1: (3, 2, 1), 2: (2, 1, 1), 3: (1, 1, 0), 4: (0, 0, 0)}[lv]):
        t = (y - 0.16 * h * (1 - size) - cv.py) / (h * size)
        half = np.where(t < 0.32, np.sqrt(np.clip(1 - ((0.32 - t) / 0.32) ** 2, 0, 1)), 1 - np.clip((t - 0.32) / 0.68, 0, 1) ** 1.4)
        side = np.abs(cv.px - x - lean * np.clip((y - cv.py) / h, 0, 1) ** 2)
        cv.put((t >= 0) & (t <= 1) & (side <= np.maximum(w / 2 * size * half, 0.5)), T[tone], m, clip=clip)


def drum(cv, a, b, r, m, pulse=0.0, w=None, h=None, lean=0.0, rim=None, glass=None, bars=2, crack=False, halo=True):
    """THE HEART of a guardian: a sleeve of glass between two flanges, from `a` to `b`, `r` its half width, turned as the body
    turns (no `patina` on those two); a `flame` of `m` (P.pilot) `w` x `h` burns upright in it (by default sized by `pulse`), behind a slanting
    reflection and a cage of `bars`. The contract of `gauge` (`pulse`, `crack`, `halo`, its mask returned), for `r` from 7."""
    rim, glass = rim or PAL["conduits"].iron, glass or PAL["conduits"].glass
    p, e, R = cv.T(a), cv.T(b), cv._r(r)
    ln = max(1e-6, math.hypot(e[0] - p[0], e[1] - p[1]))
    tx, ty = (e[0] - p[0]) / ln, (e[1] - p[1]) / ln
    side = 1 if ty * _LIT[0] - tx * _LIT[1] > 0 else -1
    x, y = cv.px - p[0], cv.py - p[1]
    u, v = x * tx + y * ty, side * (x * ty - y * tx)  # along it; across it, + towards the light
    gap = np.hypot(np.maximum(np.maximum(-u, u - ln), 0), np.maximum(np.abs(v) - R, 0))
    mask, edge = gap <= 0, R - np.abs(v) < 1
    lv, seen = _charge(pulse), cv.occupied()
    cv.part()
    cv.put(mask, np.array(T, np.float32)[np.where(v < -0.6 * R, 4, 3)], glass)
    mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
    q = cv.T(mid)
    if lv == 4:
        cv.put(mask, T[1], m)
        cv.put(mask & ~edge, T[0], m)
    else:
        k = max(0.0, pulse)
        flame(cv, (mid[0], mid[1] + 0.74 * r), w or r * (0.92 + 0.6 * k), h or r * (1.08 + 0.46 * k), m, pulse, lean, clip=mask)
        cv.put(mask & edge, T[2 if lv == -2 else 1], glass, decal=True)
        slant = np.abs(u - 0.36 * ln + 0.45 * (v - 0.55 * R)) < 1.5
        cv.put(mask & slant & (np.abs(v - 0.55 * R) < 0.27 * R), T[2 if lv == -2 else 0], glass, decal=True)
    if halo and lv >= 3:
        for g, tone in ((3, 3), (2, 2)) if lv == 4 else ((1, 3),):
            cv.put((gap > 0) & (gap <= g) & seen, T[tone], m, decal=True)
    cv.part(line=False)
    for k in range(bars):
        at = ln * (0.16 + 0.68 * (k / (bars - 1) if bars > 1 else 0.5))
        cv.put(mask & (np.abs(u - at) <= 1), np.array(T, np.float32)[np.where(v > -0.1 * R, 0, np.where(v > -0.6 * R, 1, 2))], rim)
    if crack:
        _star(cv, q, 1.7 * R, glass)
    return mask


def belly(cv, c, rx, ry, m, folds=3, ang=0.0, swell=0.0):
    """A soft belly between the plates: an ellipse of `m` (P.flesh, P.hide), `folds` creases curling up from below, a wet light on
    its upper side; `swell` pixels fatter as it breathes. Returns its mask."""
    rx, ry = rx + swell * 0.5, ry + swell
    cv.part()
    mask = cv.tellipse(c, rx, ry, m, ang=ang, bias=-0.1)
    at = frame(c, ang)
    for k in range(folds):
        x = rx * (2 * (k + 1) / (folds + 1.0) - 1)
        h = ry * math.sqrt(max(0.0, 1 - (x / rx) ** 2))
        crease = [cv.T(at(x + 0.16 * rx * (1 - t * t), h * t)) for t in (0.1, 0.45, 0.75, 1.0)]
        fold = np.zeros(mask.shape, bool)
        for a, b in zip(crease[:-1], crease[1:]):
            dx, dy = b[0] - a[0], b[1] - a[1]
            t = np.clip(((cv.px - a[0]) * dx + (cv.py - a[1]) * dy) / max(1e-6, dx * dx + dy * dy), 0, 1)
            fold |= np.hypot(cv.px - a[0] - t * dx, cv.py - a[1] - t * dy) < 0.5
        cv.put(fold & mask, cv.inten - 0.2, m, decal=True)
    _dot(cv, cv.T(at(-rx * 0.45, -ry * 0.45)), max(0.5, ry * 0.12), m, 0, decal=True, clip=mask)
    return mask


def cilia(cv, a, b, n, ln, m, step=None, stride=1.0, lift=1.0, waves=2.0, foot=None, splay=1.0):
    """`n` short legs (odd) along the line `a`-`b` under a body, `ln` long, one pixel thick; `step` = TAU * i / n_frames
    makes them walk in a wave from the back to the front (`waves` along the body). `foot`: the material of the tips; `splay`: how far the outer ones lean out."""
    cv.part()
    for k in range(n):
        x, y = lerp2(a, b, k / (n - 1) if n > 1 else 0.5)
        dx, dy = gait(step, -TAU * waves * k / n, stride, lift)
        end = (x + dx + splay * (2 * k / max(1, n - 1) - 1), y + ln - 0.5 + dy)
        cv.tline((x, y), end, m, T[1 + k % 2])
        if foot is not None:
            cv.tline(end, end, foot, T[2])


def stain(cv, mask, c, r, m, seed=1, bias=0.05):
    """A ragged stain (rust low down, patina, a burn) about `r` pixels around `c`, laid on `mask` (what a piece
    returned) or on all that is drawn (None), keeping the light and shade under it. Returns its mask."""
    q, r = cv.T(c), cv._r(r)
    ph = np.random.default_rng(seed).random(3) * TAU
    x, y = cv.px - q[0], cv.py - q[1]
    a = np.arctan2(y, x)
    edge = r * (0.78 + 0.18 * np.sin(3 * a + ph[0]) + 0.14 * np.sin(5 * a + ph[1]) + 0.1 * np.sin(8 * a + ph[2]))
    return cv.put((np.hypot(x, y) <= edge) & (cv.occupied() if mask is None else mask), cv.inten, m, bias, decal=True)


def lichen(cv, mask, c, r, m, cups=None, seed=1):
    """The lichen of the pipes, two to six pixels per creature: a patch about `r` around `c` on `mask` (what a piece
    returned; None: all that is drawn), its upper side pale; `cups`: the material (P.copper) of one small cup on it."""
    sel = stain(cv, mask, c, r, m, seed, 0.0)
    q = cv.T(c)
    lit = (cv.px - q[0]) + (cv.py - q[1]) < 0.0
    cv.put(sel & lit, T[0], m, decal=True)
    cv.put(sel & ~lit, T[1], m, decal=True)
    if cups is not None:
        _dot(cv, (q[0] + 0.5, q[1] + 0.5), max(0.5, r * 0.3), cups, 0, decal=True, clip=sel)
    return sel


def puff(cv, c, r, m, age=0.0, seed=1):
    """A puff of steam `r` pixels around `c`: five billows on a fixed pattern (`seed`). `age` 0..1: it spreads, thins
    and darkens, gone at 1; move `c` yourself (up)."""
    if age >= 1.0:
        return
    rng = np.random.default_rng(seed)
    cv.part(line=False)
    lobes = [(0.0, 0.0, 0.62)] + [(TAU * (k + 0.6 * a) / 4, 0.45 + 0.25 * b, 0.34 + 0.16 * a) for k, (a, b) in enumerate(rng.random((4, 2)))]
    k = 1.0 - 0.75 * age ** 1.3
    d = int(age * 2.4)
    for tone, off, size in ((2, 0.0, 1.0), (1, 0.28, 0.72)):
        for a, dist, rad in lobes:
            q = cv.T((c[0] + math.cos(a) * dist * r * (1 + 0.5 * age), c[1] + math.sin(a) * dist * r * 0.8 * (1 + 0.3 * age)))
            rr = cv._r(r * rad * k * size)
            if rr >= 0.35:
                cv.disc((q[0] - off * rr, q[1] - off * rr), max(rr, 0.56), m, flat=T[min(3, tone + d)])


def steam_jet(cv, c, ang, ln, t, m, w=2.0, n=6, seed=1, core=True):
    """A jet of steam from `c` towards `ang`, `ln` long, `w` its half width at the far end: puffs that run out of the
    nozzle, spread and fade, a loop of period 1 in `t` (t = i / frames), and a hard white line where it leaves
    (`core`). The whistle of a flange under pressure: ln 4 to 6, w 1."""
    at, rng = frame(c, ang), np.random.default_rng(seed)
    cv.part(line=False)
    order = sorted(((t + k / n) % 1.0, x) for k, x in enumerate(rng.random(n)))
    for u, x in reversed(order):  # the far ones first
        y = (2 * x - 1) * w * 0.75 * u
        q, r = cv.T(at(ln * u, y)), cv._r(max(0.5, w * (0.25 + 0.75 * u) * (1.0 if u < 0.75 else 2.2 - 1.6 * u)))
        cv.disc(q, max(r, 0.56), m, flat=T[2 if u < 0.6 else 3])
        if r >= 1:
            cv.disc((q[0] - r * 0.25, q[1] - r * 0.25), r * 0.65, m, flat=T[1 if u < 0.7 else 2])
    if core:
        cv.tcapsule(at(0, 0), at(ln * (0.3 + 0.08 * math.sin(TAU * t)), 0), 0.56, 0.4, m, flat=T[1])


def sparks(cv, c, ang, t, m, n=3, r=5.0, spread=1.2, seed=1):
    """Chips of hot metal thrown from `c` around `ang` (a blow, a boring point): `n` of them, `t` 0..1 their flight, `r`
    pixels far, falling a little. `m`: P.bare(P.copper)."""
    rng = np.random.default_rng(seed)
    cv.part(line=False)
    for k, x in enumerate(rng.random(n)):
        a = ang + spread * ((k + 0.5) / n - 0.5) * 2
        d = r * t * (0.6 + 0.5 * x)
        _dot(cv, cv.T((c[0] + math.cos(a) * d, c[1] + math.sin(a) * d + 2.0 * t * t)), 0.5, m, min(3, int(t * 3)))


# ------------------------------------------------------------------ pieces of the Sables Creux (packed sand, salt, amber)
def _lay(cv, mask, tone, m, **kw):
    """`mask` in `m`, `tone` (0..4) a number or an array."""
    return cv.put(mask, np.array(T, np.float32)[np.broadcast_to(tone, mask.shape)], m, **kw)


def _moved(mask, dx, dy, cv):
    """`mask` moved by frame pixels."""
    return raster._shifted(mask, _px(dy * cv.R), _px(dx * cv.R))


def _own(cv, q, a):
    """(u, v): every sample in the axes of a shape at the frame point `q`, turned by `a`, in frame pixels."""
    x, y = cv.px - q[0], cv.py - q[1]
    return x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)


def _beds(height, band, seed):
    """The beds of a rock `height` pixels high, from its top: their lower edges and which are soft. Uneven on purpose
    (beds all alike read as stripes): hard ones of 1 to 1.6 `band`, a thin soft one under each."""
    edges, soft, y, k = [], [], 0, seed
    while y < height:
        hard = max(1, _px(band * (1.0, 1.5, 1.0, 1.25, 1.6)[k % 5]))
        thin = max(1, _px(band * 0.4))
        edges += [y + hard, y + hard + thin]
        soft += [False, True]
        y, k = y + hard + thin, k + 1
    return np.array(edges, float), np.array(soft)


def strata(cv, shape, m, band=2.0, seed=1, step=0.6, notch=1.0, soft=None, ang=0.0, bias=0, grain=0):
    """THE SIGN of this region: a volume of beds of rock, lying, stepped on the silhouette: hard beds with a lit upper edge,
    thin soft ones a tone deeper, set back by `notch` pixels. `shape`: a polygon [(x, y), ...] (a slab, a tier of a gown)
    or ellipses [(centre, rx, ry, angle), ...] (a body: like `blob`). `band`: how thick the hard beds are (2: a small beast;
    3 to 5: a slab of the Queen); `seed` shuffles them: two slabs side by side differ; `step` 0 a smooth outline .. 1
    terraces; `soft`: the material of the soft beds (P.salt in the sandstone); `ang` tilts the beds; `bias` tones darker (1: a
    slab in the shade); `grain`: pits of sand. The beds turn with the body. Returns its mask."""
    a = ang + cv.t_rot
    q0 = cv.T(shape[0] if len(shape[0]) == 2 else shape[0][0])
    u, v = _own(cv, q0, a)
    if len(shape[0]) == 2:
        pts = [cv.T(p) for p in shape]
        box = [((p[0] - q0[0]) * math.cos(a) + (p[1] - q0[1]) * math.sin(a), -(p[0] - q0[0]) * math.sin(a) + (p[1] - q0[1]) * math.cos(a), 0.0, 0.0) for p in pts]
    else:
        ells = [(cv.T(c), rx * abs(cv.t_s[0]), ry * abs(cv.t_s[1]), b + cv.t_rot) for (c, rx, ry, b) in shape]
        box = [((c[0] - q0[0]) * math.cos(a) + (c[1] - q0[1]) * math.sin(a), -(c[0] - q0[0]) * math.sin(a) + (c[1] - q0[1]) * math.cos(a),
                math.hypot(rx * math.cos(b - a), ry * math.sin(b - a)), math.hypot(rx * math.sin(b - a), ry * math.cos(b - a)))
               for c, rx, ry, b in ells]
    u0, u1 = min(b[0] - b[2] for b in box), max(b[0] + b[2] for b in box)
    v0, v1 = min(b[1] - b[3] for b in box), max(b[1] + b[3] for b in box)
    if abs(math.sin(a)) < 1e-6:  # level: the beds on whole rows, so that a breath does not make them flicker
        v0, v1 = _px(q0[1] + v0) - q0[1], _px(q0[1] + v1) - q0[1]
    edges, softs = _beds(max(1.0, v1 - v0), band, seed)
    k = np.clip(np.searchsorted(edges, v - v0, side="right"), 0, len(edges) - 1)
    tops = np.concatenate([[0.0], edges[:-1]])
    mid = v0 + np.minimum((tops + edges) / 2, v1 - v0 - 0.25)[k]
    dv = (mid - v) * step  # each bed takes the width of the shape at its middle: a terrace
    keep = cv.px, cv.py
    cv.px, cv.py = (keep[0] - dv * math.sin(a)).astype(np.float32), (keep[1] + dv * math.cos(a)).astype(np.float32)
    try:
        if len(shape[0]) == 2:
            mask = cv.poly_mask(pts)
        else:
            mask = np.zeros(cv.mat.shape, bool)
            for c, rx, ry, b in ells:
                x, y = _own(cv, c, b)
                mask |= (x / rx) ** 2 + (y / ry) ** 2 <= 1
    finally:
        cv.px, cv.py = keep
    mask &= (v >= v0) & (v <= v1)
    is_soft = softs[k]
    if notch and u1 - u0 >= 8:
        dx, dy = notch * math.cos(a), notch * math.sin(a)
        mask &= ~is_soft | (_moved(mask, dx, dy, cv) & _moved(mask, -dx, -dy, cv))
    un = (u - (u0 + u1) / 2) / max(1.0, (u1 - u0) / 2)
    vn = (mid - (v0 + v1) / 2) / max(1.0, (v1 - v0) / 2)
    shy = np.random.default_rng(seed).random(len(edges))[k] - 0.5  # where the shade starts differs from bed to bed
    lit = -0.75 * un - 0.5 * vn + 0.22 * shy
    tone = np.where(lit > 0.3, 1, np.where(lit > -0.42, 2, 3))
    tone = np.where(~is_soft & (v - v0 - tops[k] < 1) & (lit > -0.3), tone - 1, tone)  # the lit upper edge of a hard bed
    if soft is None:
        tone = np.where(is_soft, np.where(tone + bias < 3, 3, 4) - bias, np.minimum(tone, 3 - bias))  # clean dark lines
    cv.part()
    _lay(cv, mask, np.clip(tone + bias, 0, 4), m)
    if soft is not None:
        _lay(cv, mask & is_soft, np.clip(tone + bias, 0, 4), soft, decal=True)
    for x, y in np.random.default_rng(seed + 50).random((grain, 2)):
        x, y = u0 + (u1 - u0) * (0.06 + 0.88 * x), v0 + (v1 - v0) * (0.1 + 0.85 * y)
        _dot(cv, (q0[0] + x * math.cos(a) - y * math.sin(a), q0[1] + x * math.sin(a) + y * math.cos(a)), 0.5, m, 4 if m.ramp[3] != m.ramp[4] else 3, decal=True, clip=mask)
    return mask


def shard(cv, base, ang, ln, w, m, root=0.45, belly=0.35, beds=0.0, shade=0):
    """One blade of gypsum, flat and pointed, `ln` long towards `ang`, `w` wide: two facets along a ridge, the one that faces
    the light a tone brighter. `w` <= 1: a needle one pixel thick, its point pale. `root`: its width at the base over `w`
    (1: sawn square, the Queen's blades); `belly`: where it is widest (0.35 a blade, 0.65 a petal); `beds`: a fine line across
    every so many pixels; `shade`: tones darker (the blades behind). Returns its tip."""
    at = frame(base, ang)
    if w <= 1.0:
        cv.part()
        cv.tline(at(0.2, 0), at(ln - 0.5, 0), m, inten=T[min(4, 1 + shade)])
        cv.tline(at(max(0.2, ln - 1.6), 0), at(ln - 0.5, 0), m, inten=T[min(4, shade)])
        return at(ln, 0)
    h, r = w / 2, w / 2 * root
    cv.part()
    mask = cv.tpoly([at(0, -r), at(ln * belly, -h), at(ln, 0), at(ln * belly, h), at(0, r)], m, flat=T[min(4, 2 + shade)])
    a, q, k = ang + cv.t_rot, cv.T(base), cv._r(1.0)
    u, v = _own(cv, q, a)
    side = 1 if math.sin(a) * _LIT[0] - math.cos(a) * _LIT[1] > 0 else -1  # the facet v < 0 faces the light (1) or not
    lit = side * v < (0.0 if w >= 2.5 else 0.25) * k
    _lay(cv, mask & lit, min(4, 1 + shade), m, decal=True)
    if w >= 3:  # the sharp edge on the side of the light, from the belly to the point
        edge = mask & ~_moved(mask, side * -math.sin(a), side * math.cos(a), cv)
        _lay(cv, edge & (u > 0.12 * ln * k), min(4, shade), m, decal=True)
    if beds:
        for x in np.arange(beds, ln - 1.5, beds):
            _lay(cv, mask & (np.abs(u - x * k - 0.35 * v) < 0.5), min(4, 3 + shade), m, decal=True)
    return at(ln, 0)


def rose(cv, bases, up, ln, m, w=2.0, lie=-PI + 0.25, stand=-PI / 2, sway=0.0, flat=0.7, root=0.45, belly=0.35):
    """THE CREST of this region: blades of a desert rose, one `shard` per base (x, y) or (x, y, length factor), given from the
    back to the front of the drawing: a nape, a back, a neck, the edge of a pool, a knee, over a mouth. The contract of `crest`:
    `up` 0 lying (towards `lie`, `flat` of its length), 1 erect (towards `stand`, `ln` long): 0 at rest, `windup(i, n)` in EVERY
    telegraph; `lie`, `stand`: an angle, or a list, one per base (a star round a neck, jaws closing on a heart). Every other
    blade is a tone darker, so that they part. `w` 1: needles (P.amber for a Voilesel). Returns the tips."""
    tips = []
    for k, b in enumerate(bases):
        l0, s0 = (x[k] if hasattr(x, "__len__") else x for x in (lie, stand))
        size = (b[2] if len(b) > 2 else 1.0) * ln * (flat + (1 - flat) * up)
        tips.append(shard(cv, b[:2], l0 + (s0 - l0) * up + sway * (0.6 + 0.4 * (k % 2)), size, w, m, root, belly, shade=(len(bases) - 1 - k) % 2))
    return tips


def corolla(cv, c, ln, m, n=7, up=0.0, a0=-PI + 0.15, a1=-0.55, w=None, r=2.0, sizes=None, back=None, wide=0.22):
    """A fan of petals of gypsum around `c`: the Queen's crown (7), the flower of a Fumerose. They leave a circle of `r` pixels
    and point from `a0` to `a1`, the middle ones longest; `up`: 0 at rest .. 1 erect: the fan opens `wide` radians more on each
    side and the petals stretch. `sizes`: one length factor per petal (0: it has gone, 0.15: a bud, 1.1: about to leave);
    `back`: the material of every other petal, behind (`m` a tone darker by default). Returns the tips (None: gone)."""
    w = w or ln * 0.34
    tips = [None] * n
    for k in [k for k in range(n) if k % 2] + [k for k in range(n) if not k % 2]:
        f = k / (n - 1) if n > 1 else 0.5
        a = (a0 - wide * up) + (a1 - a0 + 2 * wide * up) * f
        size = (sizes[k] if sizes else 1.0) * ln * (0.86 + 0.14 * math.sin(PI * f)) * (0.94 + 0.06 * up)
        if size > 1:
            tips[k] = shard(cv, polar(c, a, r), a, size, w * min(1.0, 0.4 + 0.6 * size / ln), (back or m) if k % 2 else m,
                            root=0.35, belly=0.62, shade=1 if k % 2 and back is None else 0)
    return tips


def cleft(cv, mask, c, rx, ry, hole, seed=1, rays=3, k=1.0, light=None):
    """A crack open in a shell of clay, stone or glass (`mask`, what the piece returned): a jagged hole `rx` x `ry` of `hole`
    (P.hole), the thickness of the shell lit along its lower edge, `rays` fine cracks running from it, never up to its edge (a shell of less than 16 pixels: `rays`=1). `k` 0..1 opens it;
    `light` (P.fulgur): the whole crack alight (the end of a telegraph). Set a `fulgurite` in it. Returns the hole's mask."""
    q, rx, ry = cv.T(c), cv._r(rx) * k, cv._r(ry) * k
    ph = np.random.default_rng(seed).random(16)
    n = 9
    pts = []
    for i in range(n):
        a, d = TAU * (i + 0.5 * ph[i]) / n + cv.t_rot, 1.0 if i % 2 else 0.74 + 0.2 * ph[i]
        pts.append((q[0] + rx * d * math.cos(a), q[1] + ry * d * math.sin(a)))
    hol = cv.poly_mask(pts) & mask
    if not hol.any():
        return hol
    whole = mask & _moved(mask, 1, 0, cv) & _moved(mask, -1, 0, cv) & _moved(mask, 0, 1, cv) & _moved(mask, 0, -1, cv)  # a crack that reached the outline would cut the shell in pieces
    under = _moved(hol, 0.6, 1.0, cv) & ~hol & mask
    cv.part(line=False)
    cv.put(under, np.minimum(cv.inten + 0.3, T[0]), cv.mats[int(np.bincount(cv.mat[mask]).argmax())], decal=True)
    _lay(cv, hol, 2 if light is not None else np.where(_moved(hol, 0, 1.0, cv), 1, 3), light or hole, decal=True)
    for i in range(rays):
        a = TAU * (i + ph[10 + i % 6]) / rays + 0.5 + cv.t_rot
        p = polar(q, a, 0.8 * math.hypot(rx * math.cos(a), ry * math.sin(a)))
        for j, bend in enumerate((0.45, -0.5)):
            to = polar(p, a + bend, (0.55 - 0.15 * j) * (rx + ry) / 2 + 1)
            line = np.zeros(cv.mat.shape, bool)
            dx, dy = to[0] - p[0], to[1] - p[1]
            t = np.clip(((cv.px - p[0]) * dx + (cv.py - p[1]) * dy) / max(1e-6, dx * dx + dy * dy), 0, 1)
            line = np.hypot(cv.px - p[0] - t * dx, cv.py - p[1] - t * dy) < 0.5
            _lay(cv, line & whole, 2 if light is not None else 3, light or hole, decal=True)
            p = to
    return hol


def bulb(cv, pts, m, light=None, k=0.0, crack=False):
    """A bulb of fulgurite glass, seen through: `pts` its outline (a belly, a waist): the deep glass, one bright line inside its
    lit edge, a reflection on the other side. Only around a heart. `k` 0..1: the heart lights it up from inside (`light`, P.fulgur;
    at 1 the whole glass is bright); `crack`: starred. Returns its mask."""
    q = [cv.T(p) for p in pts]
    cv.part()
    mask = cv.put(cv.poly_mask(q), T[3], m)
    inner = mask & _moved(mask, 1, 0, cv) & _moved(mask, -1, 0, cv) & _moved(mask, 0, 1, cv) & _moved(mask, 0, -1, cv)
    _lay(cv, mask & ~inner, 3 if k < 0.5 else 1, m, decal=True)
    if k >= 0.9:
        _lay(cv, inner, 0, m, decal=True)
    elif k >= 0.5:
        _lay(cv, inner, 2, m, decal=True)
    else:
        _lay(cv, inner & (cv.py > min(p[1] for p in q) + 0.72 * (max(p[1] for p in q) - min(p[1] for p in q))), 4, m, decal=True)
    x0, x1 = min(p[0] for p in q), max(p[0] for p in q)
    left = inner & ~_moved(inner, 1.0, 0, cv)
    _lay(cv, left & (cv.px < x0 + 0.42 * (x1 - x0)), 0, m, decal=True)
    right = inner & ~_moved(inner, -1.0, 0, cv)
    _lay(cv, right & (cv.px > x0 + 0.62 * (x1 - x0)), 2 if k < 0.5 else 0, m, decal=True)
    if crack:
        _star(cv, ((x0 + x1) / 2, sum(p[1] for p in q) / len(q)), 0.9 * min(x1 - x0, max(p[1] for p in q) - min(p[1] for p in q)), m)
    return mask


def hinge(cv, c, w, h, m, open=0.0):
    """The hinge of a shell: a cup of stone under `c`, `w` wide, `h` high, a pin at each end; `open` pixels between its two lips (a
    dark line). A `fulgurite` sits on it. Returns the middle of its foot (a ribbon of sand leaves there)."""
    x, y = c
    mask = strata(cv, [(x - w / 2, y), (x + w / 2, y), (x + w * 0.26, y + h), (x - w * 0.26, y + h)], m, band=1.5, notch=0)
    for s in (-1, 1):
        _dot(cv, cv.T((x + s * (w / 2 - 1), y + 0.8)), max(0.5, h * 0.14), m, 0, decal=True, clip=mask)
    if open:
        cv.tcapsule((x - w * 0.28, y + h * 0.5), (x + w * 0.28, y + h * 0.5), open / 2, open / 2, m, flat=T[4], decal=True)
    return (x, y + h)


def fulgurite(cv, c, r, m, pulse=0.0, crack=False, halo=True):
    """THE HEART of a creature of the Sables: a drop of fulgurite glass, turquoise, always its brightest pixels, set in a `cleft`, a
    `bulb` or a `hinge`. The contract of `heart` and `gauge`: `m` is P.fulgur; `r`: half its size in all, its dark rim
    included, one number or (rx, ry) (3: 4 pixels of light in a rim of 1), pixel-true and never tilted. `pulse`: 0 at rest
    (turquoise, a clear point of 3 pixels at its top left), up to 0.5 it fills its rim (the lighter frame of an idle: 0.5 *
    breath(i, n)), 0.75 one pixel bigger and pale, 1 white in a ring of light (`windup(i, n)`, every telegraph); -0.5 dull (a hurt),
    -1 out (from frame 2 of the death). `crack`: a white cross (frame 1 of the death). `halo`: False: no light on what is
    around, no ring: the sizes of the style sheet (r=3: 6, 6, 7, 7 pixels at pulse 0, 0.5, 0.75, 1), for a beast of less than about 40
    pixels; True adds 1 to 2 pixels all around (a guardian). A whole `r` centres it on a whole coordinate, an `r` in .5 on a .5 one. Returns its mask."""
    rx, ry = r if hasattr(r, "__len__") else (r, r)
    dx, dy = (max(2, _px(2 * cv._r(z))) for z in (rx, ry))
    lv = _charge(pulse)
    q = cv.T(c)
    q = _snap(q, dx)[0], _snap(q, dy)[1]
    if lv >= 3:  # it grows by one pixel, towards the light
        q = q[0] - 0.5, q[1] - 0.5
        dx, dy = dx + 1, dy + 1
    small = min(dx, dy)

    def win(g):
        hx, hy = dx / 2.0 + g, dy / 2.0 + g
        x, y = np.abs(cv.px - q[0]), np.abs(cv.py - q[1])
        if min(hx, hy) <= 0.5:
            return (x <= max(hx, 0.56)) & (y <= max(hy, 0.56)) if min(hx, hy) > 0 else np.zeros(cv.mat.shape, bool)
        return (x / hx) ** 2 + (y / hy) ** 2 <= 1.0
    seen = cv.occupied()
    cv.part(line=False)
    full = win(0)
    cv.put(full, T[4 if lv == -2 else 3], m)
    if halo and lv > 0:  # the rim pushed out, over what is drawn
        if lv >= 3:
            _lay(cv, win(2) & ~full & seen, 3, m, decal=True)
            _lay(cv, win(1) & ~full, 2, m)  # charged, its ring is whole, even past the silhouette
        else:
            _lay(cv, win(1) & ~full & seen, 3, m, decal=True)
    core = win(-1 if small >= 4 and lv <= 0 else 0)
    if lv > -2:
        _lay(cv, core, {-1: 3, 0: 2, 1: 2, 2: 2, 3: 1, 4: 0}[lv], m, decal=True)
    if lv == -1:
        _lay(cv, win(-1.5) if small >= 6 else core & (cv.px < q[0]) & (cv.py < q[1]), 2, m, decal=True)
    if 0 <= lv < 3:
        if small >= 8:  # a big drop is a volume: its lower right in its own shade
            _lay(cv, core & ~_moved(core, -0.12 * small, -0.12 * small, cv), 3, m, decal=True)
        if lv == 2:
            _lay(cv, win(-small * 0.28), 1, m, decal=True)
        g = 1.0 if small < 10 else small / 9.0  # the clear point: a corner of three pixels
        x, y = q[0] - dx / 2.0 + (2.0 if lv <= 0 and small >= 4 else 1.0) + 0.17 * (dx - 4), q[1] - dy / 2.0 + (1.5 if small >= 4 else 0.5) + 0.12 * (dy - 4) * (small >= 6)
        x, y = math.floor(x) + 0.5, math.floor(y) + 0.5
        if small < 6:
            _dot(cv, (x, y), 0.5, m, 1, decal=True, clip=core)
        elif cv.R == 1 and g == 1.0:
            for a, b in ((0, 0), (1, 0), (0, 1)):
                _dot(cv, (x - 1 + a, y + b), 0.5, m, 1, decal=True, clip=core)
        else:
            for to in ((x - 1 + g, y), (x - 1, y + g)):
                cv.capsule((x - 1, y), to, 0.5 * g, 0.5 * g, m, flat=T[1], decal=True, clip=core)
    if crack:
        for s in (-1, 1):
            cv.capsule((q[0] - 0.3 * dx, q[1] - s * 0.3 * dy), (q[0] + 0.3 * dx, q[1] + s * 0.3 * dy), 0.5, 0.5, m, flat=T[0], decal=True, clip=full)
    return full


def bead(cv, c, m, w=1, h=2, open=1.0, socket=None, look=0.0):
    """An amber eye: `w` x `h` whole pixels of light at `c` (its middle), no pupil (`m`: P.eye; the `eye` with a pupil serves from
    4 pixels). `open`: 0 shut (one dark line, the slit closed), 0.5 half; `socket`: the material (P.hole) of a slit around it, w + 2 by
    h + 4 pixels in all: the eyes of a mask, `look` pixels up or down in it; keep it 2 pixels away from the edge and from a
    `cleft`, or they melt into one black mass (a small beast: no socket). Pixel-true at every scale."""
    q = cv.T(c)
    x, y = _snap(q, w)[0], _snap(q, h)[1]

    def box(hw, hh, cy=y):
        return (np.abs(cv.px - x) <= hw) & (np.abs(cv.py - cy) <= hh)
    cv.part(line=False)
    hh = h * max(0.0, open)
    if hh < 0.5:
        return _lay(cv, box(w / 2.0 + (socket is not None), 0.5, y + (0.5 if h % 2 == 0 else 0)), 4, socket or m, decal=True)
    if socket is not None:
        _lay(cv, box(w / 2.0 + 0.5 * (w > 1), h / 2.0 + 2) | box(w / 2.0 + 1, h / 2.0 + 1), 4, socket, decal=True)
    hh = max(1, _px(hh))
    y += (h - hh) / 2.0 + look
    _lay(cv, box(w / 2.0, hh / 2.0, y), 1, m)
    _lay(cv, box(w / 2.0, hh / 2.0, y) & (cv.py < y - hh / 2.0 + 1), 0, m)


def urn(cv, c, ang, ln, r, m, neck=0.42, frieze=1, hole=None, foot=0.5):
    """A jar of terracotta thrown on a wheel: its belly around `c`, `ln` long in all, `r` its half width, its mouth towards `ang` (-PI
    / 2: standing; PI: lying, its mouth behind): foot, belly, shoulder, neck (`neck` * r), a flared lip, `hole` (P.hole) in it,
    `frieze` engraved rings on the belly. Lit from the top left whichever way it lies. Returns (its mask, the middle of its
    mouth): `cleft` on the mask, a `trickle` from the mouth."""
    at = frame(c, ang)
    prof = [(-0.5, foot), (-0.42, 0.78), (-0.28, 0.97), (-0.1, 1.0), (0.06, 0.9), (0.18, 0.66), (0.26, neck), (0.38, neck), (0.44, neck * 1.35), (0.5, neck * 1.6)]
    q, a, s = cv.T(c), ang + cv.t_rot, cv._r(1.0)
    u, v = _own(cv, q, a)
    half = np.interp(u / (ln * s), [p[0] for p in prof], [max(1.0 / r, p[1]) for p in prof]) * r * s
    mask = (np.abs(u) <= 0.5 * ln * s) & (np.abs(v) <= half)
    face = (math.sin(a) * _LIT[0] - math.cos(a) * _LIT[1]) or 1e-3  # how the side v < 0 faces the light
    n = np.clip(v / np.maximum(half, 0.5), -1, 1)
    lit = -face * n + 0.18 - 0.5 * (u / (ln * s)) * (math.cos(a) + math.sin(a))
    tone = np.where(lit > 0.42, 1, np.where(lit > -0.3, 2, 3))
    glint = (np.abs(-face * n - 0.62) < 0.75 / np.maximum(half, 1)) & (u < 0.12 * ln * s) & (u > -0.36 * ln * s) if r >= 3 else np.zeros(mask.shape, bool)
    cv.part()
    _lay(cv, mask, np.where(glint, 0, tone), m)
    for k in range(frieze):  # two fine rings and the marks between them
        x = (-0.06 - 0.2 * k) * ln * s
        _lay(cv, mask & (np.abs(u - x + 0.05 * half * (1 - n * n)) < 0.5), 3, m, decal=True)
        if r >= 5:
            _lay(cv, mask & (np.abs(u - x - 2 * s + 0.05 * half * (1 - n * n)) < 0.5) & (np.floor(v / s + 100) % 3 < 2), 3, m, decal=True)
    lip = mask & (u > 0.5 * ln * s - 1)
    _lay(cv, lip, np.where(lit > -0.35, 0, 1), m, decal=True)
    if hole is not None and neck * r >= 1:
        _lay(cv, mask & (u > 0.5 * ln * s - 2) & (u <= 0.5 * ln * s - 1) & (np.abs(v) < neck * r * s * 0.9), 3, hole, decal=True)
    return mask, at(ln / 2, 0)


def shovel(cv, heel, ang, ln, w, m, point=0.35, heel_w=0.62, band=2.0, seed=2, beds=None):
    """A blade that digs: a wedge of sandstone from `heel` towards `ang`, `ln` long, `w` wide at its cutting edge, beds across it,
    the edge one bright line: a Bechon's head, a ploughshare. `point`: how far the middle of the edge leads (0 square, 1 a
    point). `beds`: the angle of its beds, across it by default; 0: lying, as on the body: ALWAYS for a head held nearly level (beds
    across it would stand like the hoops of a barrel). Returns (its mask, the middle of the edge)."""
    at = frame(heel, ang)
    h, b = w / 2, w / 2 * heel_w
    mask = strata(cv, [at(0, -b), at(ln * 0.45, -h), at(ln - point * h, -h * 0.94), at(ln, 0), at(ln - point * h, h * 0.94), at(ln * 0.45, h), at(0, b)], m,
                  band=band, seed=seed, step=0.0, notch=0, ang=ang + PI / 2 if beds is None else beds)
    u, v = _own(cv, cv.T(heel), ang + cv.t_rot)
    k = cv._r(1.0)
    front = (ln - point * h * np.clip(np.abs(v) / (h * k), 0, 1)) * k
    _lay(cv, mask & (u > front - 2.25), 3, m, decal=True)  # ground thin: a dark line, then the bright edge
    _lay(cv, mask & (u > front - 1.25), 0, m, decal=True)
    return mask, at(ln, 0)


def harp(cv, pts, strings, m, r=1.5, pluck=None, wire=None, snapped=()):
    """A frame of salt along `pts` (three points and more: a crescent, a bow), `r` half its thickness, notched like a rib of rock,
    and its `strings` [(top, bottom), ...]. `pluck`: one bow in pixels per string (sway(i, n) after a note, -2 drawn back);
    `wire`: the strings' material (P.flare: white hot); `snapped`: the strings that hang from the top. Returns its mask."""
    for k, (a, b) in enumerate(strings):
        d = pluck[k] if pluck else 0.0
        mid = ((a[0] + b[0]) / 2 + d, (a[1] + b[1]) / 2)
        if k in snapped:
            mid, b = (a[0] + 1 + d, a[1] + 0.3 * (b[1] - a[1])), (a[0] + 2.5 + 2 * d, a[1] + 0.55 * (b[1] - a[1]))
        cv.part(line=False)
        to = 2 * mid[0] - (a[0] + b[0]) / 2, 2 * mid[1] - (a[1] + b[1]) / 2
        path = [lerp2(lerp2(a, to, j / 6), lerp2(to, b, j / 6), j / 6) for j in range(7)] if d or k in snapped else [a, b]
        for p0, p1 in zip(path[:-1], path[1:]):
            cv.tline(p0, p1, wire or m, inten=T[k % 2])
    cv.part()
    mask = cv.tchain(pts, [r * (0.8 + 0.3 * math.sin(PI * i / (len(pts) - 1))) for i in range(len(pts))], m)
    ls = [0.0]
    for a, b in zip(pts[:-1], pts[1:]):
        ls.append(ls[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    for x in np.arange(2.5, ls[-1] - 1, 3.0 if r < 2 else 2.0 * r):  # the beds of the salt
        k = min(len(pts) - 2, int(np.searchsorted(ls, x, side="right")) - 1)
        a, b = pts[k], pts[k + 1]
        d = max(1e-6, ls[k + 1] - ls[k])
        t, nx, ny = (x - ls[k]) / d, (b[1] - a[1]) / d, -(b[0] - a[0]) / d
        p = lerp2(a, b, t)
        e = cv.T((p[0] + nx * r * 0.2, p[1] + ny * r * 0.2)), cv.T((p[0] - nx * r * 1.4, p[1] - ny * r * 1.4))
        cv.capsule(e[0], e[1], 0.5, 0.5, m, flat=T[3], decal=True, clip=mask)
    return mask


def _heap(cv, c, w, top, m, seed, tone):
    """Sand lying on the ground line through `c`: every sample below `top` (heights, in frame pixels, over x) and above the ground."""
    q = cv.T(c)
    x, y = (cv.px - q[0]) / (cv._r(w) / 2), q[1] - cv.py
    h = top(x) * cv._r(1.0)
    mask = (np.abs(x) <= 1) & (y >= 0) & (y <= h) & (h >= 0.5)  # no sliver at its feet that the x1 cannot show
    cv.part()
    return _lay(cv, mask, tone(x, y, h), m)


def pool(cv, c, w, h, m, ripples=2, t=0.0, eye=0.0, heave=(), seed=1, taper=0.0):
    """A patch of quicksand lying on the ground: `c` the middle of its foot, `w` x `h`, flat, its rim lit, its front in beds.
    `ripples` rings around the point `eye` (-1..1 across it, where its heart sits: about 0.45 h under the rim), widening with
    `t`, a loop of period 1; `heave`: [(place -1..1, pixels, width 0..1)]: the surface swells (a wave that carries a slab, the
    heave of a throw) or, below 0, hollows out; `taper` 0..1: its shores run out into points (0: rounded, 0.4: a sheet on the ground). Returns its mask."""
    def top(x):
        y = h * np.clip(1 - np.abs(x) ** 7, 0, 1) ** 0.6
        if taper:
            y = np.minimum(y, h * np.clip((1 - np.abs(x)) / taper, 0, 1) ** 0.8)
        for at, up, wide in heave:
            y = y + up * np.exp(-((x - at) / wide) ** 2)
        return np.maximum(y, 0.0)

    def tone(x, y, d):
        rim = d - y < 1
        front = y < 0.3 * h
        base = np.where(rim, np.where(x < 0.55, 0, 1), np.where(front, 3, np.where(x < -0.35, 1, 2)))
        fx = (x - eye) * w / 2
        for k in range(ripples):
            s = (k + 0.55 + t) / ripples  # 0 the heart .. 1 the shore
            rad = np.hypot(fx / (0.18 + 0.7 * s), (y - 0.52 * h) / (0.30 + 0.62 * s) * w / 2 / h)
            grad = np.hypot(fx / (0.18 + 0.7 * s) ** 2, (y - 0.52 * h) / ((0.30 + 0.62 * s) ** 2) * (w / 2 / h) ** 2) / np.maximum(rad, 1e-3)
            line = (np.abs(rad - w / 2 * 0.98) < 0.5 * grad) & ~rim & (s < 1.02)
            base = np.where(line, np.where(y < 0.52 * h, 4 if k == 0 else 3, 3), base)
        return base
    return _heap(cv, c, w, top, m, seed, tone)


def dune(cv, c, w, h, m, lean=0.3, seed=1, soft=0):
    """A heap of sand on the ground, `c` the middle of its foot: its crest `lean` (-1..1) to one side, the wind's side lit, the other
    in shade, a few beds showing: the mound of a beast that dives, what is left of a dead one, a fold of sand before a
    gown. `soft`: how many tones paler. Returns its mask: plant a `shard` in it."""
    def top(x):
        s = np.where(x < lean, (x + 1) / (1 + lean + 1e-6), (1 - x) / (1 - lean + 1e-6))
        s = np.clip(s, 0, 1)
        return h * s * s * (3 - 2 * s) * (1 + 0.06 * np.sin(9 * x + seed))

    def tone(x, y, d):
        slip = x > lean + 0.12 * np.sin(y * 1.9 + seed)
        bed = (np.floor(y + 0.35 * np.sin(5 * x + seed)) % 3 == 1) & (d - y > 1.2)
        base = np.where(d - y < 1, np.where(slip, 1, 0), np.where(slip, 3, np.where(bed, 2, 1)))
        return np.clip(base - soft, 0, 4)
    return _heap(cv, c, w, top, m, seed, tone)


def stilt(cv, hip, foot, m, r=1.0, knee=4.0, at=0.42, cap_m=None):
    """A long thin leg of two straight shafts, from `hip` to `foot`, its knee pushed out by `knee` pixels (> 0 forward, < 0
    backward), `at` along it, a knob on it, the foot a point: a harp's, a plough's. `cap_m`: the knob's material. Returns the knee: the
    crest of a Sillonnier stands there."""
    dx, dy = foot[0] - hip[0], foot[1] - hip[1]
    d = max(1e-6, math.hypot(dx, dy))
    k = (hip[0] + dx * at + dy / d * knee, hip[1] + dy * at - dx / d * knee)
    cv.part()
    for a, b, ra, rb in ((hip, k, r, r * 0.9), (k, foot, r * 0.95, max(0.5, r * 0.6))):
        cv.tcapsule(a, b, ra, rb, m, flat=T[2])
        lit = [cv.T(p) for p in (a, b)]
        n = 1 if (lit[1][1] - lit[0][1]) * _LIT[0] - (lit[1][0] - lit[0][0]) * _LIT[1] > 0 else -1  # its lit side, in one clean line
        ln = max(1e-6, math.hypot(lit[1][0] - lit[0][0], lit[1][1] - lit[0][1]))
        off = n * cv._r(r) * 0.5
        o = (lit[1][1] - lit[0][1]) / ln * off, -(lit[1][0] - lit[0][0]) / ln * off
        cv.capsule((lit[0][0] + o[0], lit[0][1] + o[1]), (lit[1][0] + o[0], lit[1][1] + o[1]), 0.5 * r, 0.4 * r, m, flat=T[1], decal=True)
    if knee:
        cv.tdisc(k, r + 0.35, cap_m or m, flat=T[1])
        cv.tdisc((k[0] - 0.3 * r, k[1] - 0.3 * r), 0.56, cap_m or m, flat=T[0], decal=True)
    return k


def ammonite(cv, c, r, m, turns=1.5, tone=4, lit=0.0, light=None, turn=0.0, clip=None):
    """A fossil in a spiral, `r` its radius, one line of `m` (of `tone`) over what is drawn: in amber, in a slab of the Queen's
    gown. `lit` 0..1: it lights up from the outside to the centre in `light` (P.flare). `turn` (turns) rolls it."""
    n = max(8, int(9 * turns * (1 if r < 6 else 1.6)))
    q = _snap(cv.T(c), 1)
    pts = [polar(q, TAU * (turn - turns * i / n) + cv.t_rot, cv._r(r) * (1 - 0.86 * i / n)) for i in range(n + 1)]
    cv.part(line=False)
    for i, (a, b) in enumerate(zip(pts[:-1], pts[1:])):
        on = light is not None and i < lit * n
        if cv.R == 1:
            cv.line(a, b, light if on else m, T[2 if on else tone], decal=True)
        else:
            cv.capsule(a, b, 0.5, 0.5, light if on else m, flat=T[2 if on else tone], decal=True, clip=clip)


def amber_drop(cv, c, ln, r, m, ang=0.0, curl=0.25, bubbles=2, glow=0.0, light=None, crack=False):
    """A drop of fossil amber: round in front (towards `ang`), drawn out behind into a point that curls down by `curl`, `ln` long,
    `r` half its height, `c` the middle of its round part. Seen through: lit on its upper side, dark below, and the light it
    let in gathered low in front; `bubbles` of air. `glow` 0..1: lit from inside (`light`, P.flare: at 1 a rim of light);
    `crack`: starred (the death; draw the heart after it). Returns its mask: lay an `ammonite`, a `fulgurite` on it, a `lens` in front."""
    q, a, s = cv.T(c), ang + cv.t_rot, cv._r(1.0)
    u, v = _own(cv, q, a)
    u, v = u / s, v / s
    back = ln - r
    t = np.clip(-u / back, 0, 1)
    v = v - curl * r * t * t * 1.6
    half = np.where(u > 0, r * np.sqrt(np.clip(1 - (u / r) ** 2, 0, 1)), r * (1 - t) ** 0.75 * (1 + 0.55 * t) * (t < 1))
    mask = (np.abs(v) <= np.maximum(half, 0)) & (u <= r) & (u >= -back)
    n = v / np.maximum(half, 0.5)
    edge = half - np.abs(v)
    tone = np.where(n < -0.35, 1, np.where(n < 0.42, 2, 3))
    tone = np.where((n < 0) & (edge < 1) & (u > -0.75 * back), 0, tone)
    tone = np.where(np.hypot((u - 0.42 * r) / 0.42, (v - 0.44 * r) / 0.26) < r, 1, tone)  # the light gathered
    tone = np.where((n > 0.3) & (edge < 1), 3 if r < 9 else 4, tone)
    cv.part()
    _lay(cv, mask, tone, m)
    for x, y in ((-0.62, -0.15), (-0.98, 0.12), (0.1, 0.62))[:bubbles]:
        _dot(cv, cv.T(frame(c, ang)(x * r, y * r)), max(0.5, r * 0.09), m, 0, decal=True, clip=mask)
    if glow > 0.3 and light is not None:
        ring = mask & ~(_moved(mask, 1, 0, cv) & _moved(mask, -1, 0, cv) & _moved(mask, 0, 1, cv) & _moved(mask, 0, -1, cv))
        _lay(cv, ring, 2 if glow < 0.8 else 1, light, decal=True)
    if crack:
        for k in range(5):
            a = TAU * (k + 0.3) / 5 + ang
            p = polar(c, a + 0.35, 0.62 * r)
            for p0, p1 in ((c, p), (p, polar(c, a, 1.15 * r))):
                cv.tcapsule(p0, p1, 0.5, 0.5, m, flat=T[4], decal=True, clip=mask)
    return mask


def lens(cv, c, rx, ry, m, pulse=0.0, light=None):
    """The clear eye of an amber beast, from which its ray leaves: an ellipse on whole pixels in a dark setting, a glint at its
    top left. `pulse`: 0 at rest, 0.5 bright, 1 white (`light`, P.flare) in a bright setting, -1 dull. Returns its mask."""
    q = cv.T(c)
    x, y = _snap(q, _px(2 * rx))[0], _snap(q, _px(2 * ry))[1]
    cv.part()
    hot = pulse >= 0.7 and light is not None
    mask = cv.ellipse((x, y), rx, ry, m, flat=T[0 if hot else 3])  # the setting stays amber: a light has no outline
    cv.ellipse((x, y), rx - 1, ry - 1, light if hot else m, flat=T[(0 if pulse >= 0.95 else 1) if hot else 0 if pulse >= 0.4 else 3 if pulse < -0.5 else 1], decal=True)
    if -0.5 <= pulse < 0.7:
        _dot(cv, (x - rx * 0.35, y - ry * 0.4), max(0.5, rx * 0.16), m, 0, decal=True, clip=mask)
    return mask


def shell_fan(cv, c, ang, ln, m, spread=2.6, n=6, open=1.0, lens=None, sway=0.0, rib=3, scallop=0.12, back=0, torn=()):
    """A fan of shell or of salt, its ribs running to the hinge `c`: a Voilesel's veil, a razor-shell wing. `n` ribs over `spread`
    radians around `ang`, `ln` long; `open`: 1 .. 0 folds it into a blade 2 to 3 pixels thick (never empty); `lens`: one length factor per rib (the middle one longer: a
    point); `sway` pixels moves the tips (sway(i, n)); `scallop`: how far the rim swells between two ribs (< 0: hollow); `rib`: the
    ribs' tone; `back`: tones darker (a wing behind); `torn`: the panels that are gone, 0 .. n - 2; a rib between two of
    them stays, bare; a short one in `lens` has snapped: a veil in tatters. Returns the ribs' tips."""
    open = max(0.12, open)
    lens = lens or [0.86 + 0.14 * math.sin(PI * k / (n - 1)) for k in range(n)]
    tips = []
    for k in range(n):
        a = ang + spread * open * (k / (n - 1) - 0.5)
        tips.append(polar(polar(c, a, ln * lens[k]), a + PI / 2, sway * lens[k] * (0.6 + 0.4 * (k % 2))))
    cv.part()
    whole = np.zeros(cv.mat.shape, bool)
    if open < 0.4:  # folded: a core under the panels, which would be thinner than a pixel at the hinge
        mid = lerp2(tips[(n - 1) // 2], tips[n // 2], 0.5)
        whole |= cv.tcapsule(lerp2(c, mid, 0.1), lerp2(c, mid, 0.9), 1.0, 1.0, m, flat=T[min(4, 2 + back)])
    for k in range(n - 1):
        if k in torn:
            continue
        a, b = tips[k], tips[k + 1]
        mid = lerp2(a, b, 0.5)
        d = math.hypot(mid[0] - c[0], mid[1] - c[1]) or 1.0
        out = (mid[0] + (mid[0] - c[0]) / d * scallop * ln, mid[1] + (mid[1] - c[1]) / d * scallop * ln)
        lit = -(out[0] - c[0]) * 0.8 - (out[1] - c[1]) * 0.35 > -0.12 * ln  # the panels towards the light
        whole |= cv.tpoly([c, a, lerp2(lerp2(a, out, 0.55), out, 0.25), out, lerp2(lerp2(b, out, 0.55), out, 0.25), b], m,
                          flat=T[min(4, (1 if lit else 2) + back)])
    q = cv.T(c)
    x, y = cv.px - q[0], cv.py - q[1]
    far = np.hypot(x, y) / cv._r(ln)
    rim = whole & ~(_moved(whole, 1, 0, cv) & _moved(whole, 0, 1, cv)) & (far > 0.4)
    _lay(cv, rim, back, m, decal=True)
    if open > 0.4:  # growth lines: the beds of the shell, a tone deeper
        for f in (0.42, 0.68):
            _lay(cv, whole & ~rim & (np.abs(far - f * (1 + 0.05 * np.sin(6 * np.arctan2(y, x)))) < 0.5 / ln), min(4, 2 + back), m, decal=True)
    for k, tip in enumerate(tips):
        if open < 0.25 and k != n // 2:  # one rib on a blade: all of them would only be a mess of tones
            continue
        cv.tline(lerp2(c, tip, 0.12), lerp2(c, tip, 0.93), m, inten=T[min(4, rib + (k % 2 == 0) * (rib < 4))],
                 decal=not (k in torn or k - 1 in torn))
    return tips


def maw(cv, c, w, h, hole, m=None, open=1.0, narrow=0.55, puffs=None, powder=None):
    """A mouth that smokes, open upwards between petals or slabs: `c` the middle of its rim, `w` wide, `h` deep, `narrow` its bottom
    over its top; `m`: the material of a lit lip; `open` 0..1. `puffs`: the age (0..1, a loop) of the breath of `powder`
    (P.brine, P.dust) that rises from it. Set the `fulgurite` in it. Returns its mask."""
    x, y = c
    k = w / 2 * max(0.08, open)
    if puffs is not None and powder is not None:
        for j in range(2):
            age = (puffs + 0.5 * j) % 1.0
            if 0.08 < age < 0.9:
                puff(cv, (x + (1.5 if j else -1.0) * age * w * 0.2, y - 1 - age * h * 1.3), 0.18 * w + 1.0, powder, age=age, seed=3 + j)
    if m is not None:
        cv.part()
        cv.tellipse((x, y), k + 1, max(1.2, h * 0.24) + 0.6, m, flat=T[1])
    cv.part(line=False)
    q = [cv.T(p) for p in ((x - k, y), (x + k, y), (x + k * narrow, y + h), (x - k * narrow, y + h))]
    mask = cv.poly_mask(q)
    return _lay(cv, mask, np.where(_moved(mask, 0, 1, cv) & _moved(mask, 1, 0, cv), 4, 2), hole)


def trickle(cv, a, ln, t, m, n=3, seed=1, w=1.0, thread=0.35, drift=0.0, tone0=0):
    """Sand that runs, somewhere on every creature, even at rest: a thread from `a` that breaks into grains as it falls `ln` pixels, a
    loop of period 1 in `t` (t = i / frames; 1 - t: it climbs back). `thread`: the part of it that holds together (0: only grains),
    `w` its width, `drift` pixels aside at the bottom. `m`: P.dust; `tone0`: the tone it starts with (P.fulgur, 1: the light that runs from the Queen's heart)."""
    rng = np.random.default_rng(seed)
    cv.part(line=False)
    if thread:
        b = (a[0] + drift * thread ** 2, a[1] + ln * thread)
        cv.tcapsule(a, b, w / 2, max(0.35, w / 2 * 0.8), m, flat=T[tone0 + 1]) if cv.R != 1 or w > 1 else cv.tline(a, b, m, inten=T[tone0 + 1])
    for k, x in enumerate(rng.random(n)):
        u = (t + (k + 0.4 * x) / n) % 1.0
        d = thread + (1 - thread) * u
        _dot(cv, cv.T((a[0] + drift * d * d + (x - 0.5) * 1.6 * u * (thread < 1), a[1] + ln * d)), max(0.5, w / 2), m, min(3, tone0 + int(u * 2.6)))


def spray(cv, c, w, h, t, m, n=5, seed=1, lean=0.0):
    """A sheaf of sand thrown up from `c` (a shovel that bites, a beast that surfaces): `n` pointed tongues fanned `w` pixels wide
    in all and `h` high, uneven; `t` 0..1 from the blow to the last grain: a crown rooted in the ground, then tongues that leave
    it, then drops that fall back. `lean` pixels: the way the blow went. `m`: P.flare for the frame of the blow, P.dust after."""
    rng = np.random.default_rng(seed)
    t = 0.15 + 0.85 * t  # the frame of the blow is already a crown
    cv.part(line=False)
    for k, (x, y) in sorted(enumerate(rng.random((n, 2))), key=lambda e: -abs(2 * e[0] - n + 1)):  # the outer ones behind
        f = 2 * k / max(1, n - 1) - 1 if n > 1 else 0.0
        high, apex = h * (1 - 0.35 * abs(f)) * (0.62 + 0.38 * (y if k % 2 else 1)), 0.44 + 0.08 * x
        tone = min(3, (1 if k % 2 else 0) + int(1.6 * t))

        def at(s):
            return c[0] + (0.14 * w * f + (0.36 * w * f + lean) * s ** 0.8), c[1] - high * (1 - ((s - apex) / apex) ** 2)
        tail = max(0.0, 1.3 * t - 0.42)
        pts = [at(tail + (t - tail) * j / 6) for j in range(7)]
        pts = [(px, min(py, c[1])) for px, py in pts]
        if t < 0.42:  # rising: a tongue, wide at its foot
            radii = [max(0.3, 0.14 * w * (1 - j / 6.0) ** 0.8 + 0.2) for j in range(7)]
        elif pts[-1][1] >= c[1]:
            continue
        else:  # in the air: a drop, its head towards its way
            radii = [max(0.3, (0.4 + 0.07 * h * (j / 6.0)) * (1.4 - t)) for j in range(7)]
        cv.tchain(pts, radii, m, flat=T[tone], within=lambda px, py: py <= cv.T(c)[1])
        _dot(cv, cv.T((pts[-1][0] + 0.8 * f, pts[-1][1] - (1.6 if t < 0.42 else 0.0))), 0.5, m, tone)


def geyser(cv, c, h, w, t, m, core=None, falls=2, foot=None):
    """A geyser of sand standing on `c`, `h` high, `w` wide, a loop of period 1 in `t`: a column that boils, its core brighter (`core`:
    P.flare), its foot spread, `falls` plumes coming down each side. A shot, the burst under a ploughshare. `foot`: the foot's
    width (1.6 w)."""
    q, k = cv.T(c), cv._r(1.0)
    y = (q[1] - cv.py) / k / h
    lobes = 0.16 * np.sin(TAU * (1.6 * y - t)) + 0.08 * np.sin(TAU * (3.1 * y - 2 * t) + 1)
    base = foot or 1.6 * w
    head = 1.0 + 0.06 * math.sin(TAU * t)
    s = np.clip(y / head, 0, 1)
    half = np.where(s > 0.82, np.sqrt(np.clip(1 - ((s - 0.82) / 0.18) ** 2, 0, 1)), 1.0) * (w / 2) * (0.92 + 0.35 * np.clip(s - 0.5, 0, 1) + lobes) + (base - w) / 2 * np.clip(1 - s * 4.5, 0, 1) ** 2
    x = (cv.px - q[0]) / k + 0.6 * np.sin(TAU * (y - t)) * s
    for j in range(2 * falls):  # behind it: what it throws falls back
        side, u = (1 if j % 2 else -1), (t + (j // 2) / max(1, falls)) % 1.0
        p = (c[0] + side * (w * 0.45 + (0.35 + 0.2 * (j // 2)) * w * u * 1.6), c[1] - h * (0.98 - 0.85 * u * u))
        cv.part(line=False)
        _dot(cv, cv.T(p), max(0.5, 0.11 * w), m, 1 + int(u * 2))
    cv.part()
    mask = (y >= 0) & (y <= head) & (np.abs(x) <= half)
    _lay(cv, mask, np.where(s < 0.16, 2, np.where(x < 0.42 * half, 0, 1)), m)
    if core is not None:
        _lay(cv, mask & (np.abs(x + 0.12 * w) <= half * 0.36) & (s > 0.1), np.where(s > 0.55, 1, 2), core, decal=True)
    return mask


# ------------------------------------------------------------------ pieces of the Forge noyée (iron cast in one block, lit from below)
def _face(cv, mask):
    """(nx, ny): which way the edge of `mask` nearest to each sample faces, -1..1 (outwards, y down), read in the shape itself, so the
    same for a polygon, a ring or a union. Only computed around it: a guardian's x4 frame has a million samples."""
    out = np.zeros(mask.shape, np.float32), np.zeros(mask.shape, np.float32)
    ys, xs = np.nonzero(mask.any(1))[0], np.nonzero(mask.any(0))[0]
    if not len(ys):
        return out
    R, h = cv.R, max(1, int(1.5 * cv.R - 0.5))
    p = R + h + 1
    box = slice(ys[0], ys[-1] + 1), slice(xs[0], xs[-1] + 1)
    c = np.pad(mask[box], ((p, p), (p, p))).astype(np.float64)
    for ax in (0, 1):  # a box blur about 3 pixels wide
        s = np.cumsum(np.concatenate([np.zeros_like(c.take([0], ax)), c], ax), ax)
        n = c.shape[ax]
        c = s.take(np.minimum(np.arange(n) + h + 1, n), ax) - s.take(np.maximum(np.arange(n) - h, 0), ax)
    gy = c[p - R:-p - R, p:-p] - c[p + R:c.shape[0] - p + R, p:-p]
    gx = c[p:-p, p - R:-p - R] - c[p:-p, p + R:c.shape[1] - p + R]
    d = np.maximum(np.hypot(gx, gy), 1e-6)
    out[0][box], out[1][box] = gx / d, gy / d
    return out


def _shape(cv, shape):
    """The mask of a polygon [(x, y), ...] or of ellipses [(centre, rx, ry, angle), ...], and its box in the piece's own axes."""
    if len(shape[0]) == 2:
        mask = cv.poly_mask([cv.T(p) for p in shape])
        xs, ys = [p[0] for p in shape], [p[1] for p in shape]
        return mask, (min(xs), max(xs), min(ys), max(ys))
    mask = np.zeros(cv.mat.shape, bool)
    box = []
    for c, rx, ry, a in shape:
        x, y = _own(cv, cv.T(c), a + cv.t_rot)
        mask |= (x / (rx * abs(cv.t_s[0]))) ** 2 + (y / (ry * abs(cv.t_s[1]))) ** 2 <= 1
        ex, ey = math.hypot(rx * math.cos(a), ry * math.sin(a)), math.hypot(rx * math.sin(a), ry * math.cos(a))
        box.append((c[0] - ex, c[0] + ex, c[1] - ey, c[1] + ey))
    return mask, (min(b[0] for b in box), max(b[1] for b in box), min(b[2] for b in box), max(b[3] for b in box))


def underglow(cv, mask, heat=0.0, belly=0.0, m=None):
    """THE LIGHT FROM BELOW, laid on `mask` (what any piece returned): a red rim, 1 pixel, under every edge that faces the ground, and
    `belly` pixels of dark red above its lowest row. `heat`: 0 at rest (c2481c), 1 lit (ff7a3a, the belly half c2481c: `windup(i, n)` in a
    telegraph, 1 in a rage); None or below 0: none (a dead beast, a piece that is not low). Returns the rim's mask."""
    m = m or PAL["forge"].ember
    if heat is None or heat < 0 or not mask.any():
        return np.zeros(mask.shape, bool)
    cv.part(line=False)
    if belly:
        foot = (np.nonzero(mask.any(1))[0][-1] + 1) / cv.R
        _lay(cv, mask & (cv.py > foot - belly), 3, m, decal=True)
        if heat >= 0.6:
            _lay(cv, mask & (cv.py > foot - max(2.0, 0.6 * belly)), 2, m, decal=True)
    rim = mask & ~_moved(mask, 0, -1, cv) & (_face(cv, mask)[1] > 0.55)
    return _lay(cv, rim, 0 if heat >= 0.4 else 2, m, decal=True)


def _pit(cv, q, r, m, tone, clip):
    """A dot of tone `tone` on `clip` (canvas coordinates), computed only around itself: a guardian has a hundred of them."""
    y0, x0 = max(0, int((q[1] - r) * cv.R)), max(0, int((q[0] - r) * cv.R))
    box = slice(y0, int((q[1] + r) * cv.R) + 2), slice(x0, int((q[0] + r) * cv.R) + 2)
    dot = (np.hypot(cv.px[box] - q[0], cv.py[box] - q[1]) <= r) & clip[box] & (cv.mat[box] >= 0)
    cv.mat[box][dot], cv.inten[box][dot] = cv._mid(m), T[tone]


def casting(cv, shape, m, heat=None, belly=0.0, crown=0.2, side=0.2, pits=1.0, seed=1, shade=0, edge=None):
    """THE SIGN of this region: a volume cast in one block (`shape`: a polygon [(x, y), ...], the coordinates of the style sheets as they
    are, or ellipses [(centre, rx, ry, angle), ...]): flat faces, an upper face `crown` of its height a tone lighter, a flank `side` of
    its width in the shade on the right (0: none, for a thin piece), a CLEAR EDGE of 1 pixel wherever it faces up and, with
    `heat` (0 rest .. 1 lit, None: no light), the red rim and `belly` of `underglow`. `pits`: how pitted (1: about one pit for 30
    pixels, always at the same places of the piece; 0 smooth: the lips, the blades); `seed` moves them; `shade`: tones
    darker (a piece behind), its clear edge too unless `edge` gives that one its own tone (0: 87939d on a dark beam). Draft it: narrower at one end. The edges follow the light, not the piece, when it turns. Returns its mask."""
    mask, (x0, x1, y0, y1) = _shape(cv, shape)
    if cv.R == 1:  # no lone pixel standing on an edge, at the top of an arch or of an elbow
        mask = mask & (_moved(mask, 0, 1, cv) | _moved(mask, 1, 0, cv) | _moved(mask, -1, 0, cv))
    if not mask.any():
        return mask
    w, h, a = x1 - x0, y1 - y0, cv.t_rot
    tone = np.full(mask.shape, 2)
    k = _px(crown * h) if h >= 7 else 0
    if k:
        tone[mask & ~_moved(mask, -k * math.sin(a), k * math.cos(a), cv)] = 1
    k = _px(side * w) if w >= 6 else 0
    if k:
        tone[mask & ~_moved(mask, -k * math.cos(a), -k * math.sin(a), cv)] = 3
    nx, ny = _face(cv, mask)
    tone[mask & ~_moved(mask, 1, 0, cv) & (nx < -0.55) & (ny < 0.55)] = 1
    if w >= 3:
        tone[mask & ~_moved(mask, -1, 0, cv) & (nx > 0.55)] = 3
    tone[mask & ~_moved(mask, 0, 1, cv) & (ny < -0.55)] = 0
    cv.part()
    _lay(cv, mask, np.where((tone == 0) & (edge is not None), edge or 0, np.clip(tone + shade, 0, 4)), m)
    if pits and w >= 7 and h >= 5:
        inner = mask & _moved(mask, 2, 0, cv) & _moved(mask, -2, 0, cv) & _moved(mask, 0, 2, cv) & _moved(mask, 0, -2, cv)
        for i in range(max(1, int(pits * w * h / 30))):  # an even scatter, never two side by side
            u, v = (0.5 + 0.7549 * (i + 3 * seed)) % 1.0, (0.5 + 0.5698 * (i + 3 * seed)) % 1.0
            q = _snap(cv.T((x0 + w * u, y0 + h * v)), 1)
            at = min(max(int(q[1] * cv.R), 0), mask.shape[0] - 1), min(max(int(q[0] * cv.R), 0), mask.shape[1] - 1)
            if not inner[at]:
                continue
            if i % 3 == 0 and w * h > 90:  # a wide one, its lower lip lit
                _pit(cv, (q[0] + 0.5, q[1] + 1), 0.56, m, min(4, max(0, tone[at] - 1 + shade)), mask)
                _pit(cv, (q[0] + 1, q[1]), 0.56, m, 4, mask)
            _pit(cv, q, 0.56, m, 4 if i % 3 == 0 else min(4, tone[at] + 1 + shade), mask)
    underglow(cv, mask, heat, belly)
    return mask


def ribbon(pts, w):
    """The polygon of a bar along `pts`, `w` wide (one number, or one per point), its corners mitred, its ends sawn square: for
    `casting`, `tpoly`."""
    n = len(pts)
    ws = list(w) if hasattr(w, "__len__") else [w] * n
    way = [((b[0] - a[0]), (b[1] - a[1])) for a, b in zip(pts[:-1], pts[1:])]
    way = [(x / (math.hypot(x, y) or 1.0), y / (math.hypot(x, y) or 1.0)) for x, y in way]
    left, right = [], []
    for i, (x, y) in enumerate(pts):
        a, b = way[max(0, i - 1)], way[min(n - 2, i)]
        tx, ty = a[0] + b[0], a[1] + b[1]
        d = math.hypot(tx, ty) or 1.0
        tx, ty = tx / d, ty / d
        k = ws[i] / 2 / max(0.6, tx * b[0] + ty * b[1])
        left.append((x + ty * k, y - tx * k))
        right.append((x - ty * k, y + tx * k))
    return left + right[::-1]


def bar(cv, pts, w, m, heat=None, shade=0, edge=None):
    """A bar of iron along `pts`, `w` wide (or one width per point), square at both ends, its lit side clear: a limb, an arm of a pair of
    tongs, a ram's rod, a clamp. `shade`, `edge`: `casting`'s. Returns its mask."""
    return casting(cv, ribbon(pts, w), m, heat, crown=0, side=0, pits=0, shade=shade, edge=edge)


def branch(cv, pts, k, m, jaw=0.0, leg=0.0, w=3.0, heat=None, shade=0):
    """One half of a pair of tongs, bent round its rivet `pts[k]`: `pts` from its foot, through the rivet, to the point of its jaw. `jaw`:
    pixels the point moves to the RIGHT (+) or the left, `leg`: pixels the foot does: the two parts turn round the rivet on their own. The far half
    first (`shade`=1), then the near one, then a `roller` for the rivet and the `core`. Returns (the foot, the jaw's point)."""
    c = pts[k]

    def turned(part, by):
        a = by / max(1.0, abs(part[1] - c[1])) * (-1 if part[1] > c[1] else 1)
        s, t = math.sin(a), math.cos(a)
        return lambda p: (c[0] + (p[0] - c[0]) * t - (p[1] - c[1]) * s, c[1] + (p[0] - c[0]) * s + (p[1] - c[1]) * t)
    low, high = turned(pts[0], leg), turned(pts[-1], jaw)
    path = [low(p) for p in pts[:k]] + [c] + [high(p) for p in pts[k + 1:]]
    bar(cv, path, w, m, heat, shade)
    return path[0], path[-1]


def comb(cv, blades, up, m, sway=0.0):
    """THE CREST of this region: its blades of blued steel, always together and on ONE side of the beast. `blades`: one (lying, erect) per
    blade, each a triangle [foot, point, foot], the coordinates of the style sheets as they are, or a line [foot, point]
    (the jaw of a Tenaillon); from the first drawn to the last. `up`: 0 lying at rest, 0.5 half way, 1 erect (`windup(i, n)` in EVERY telegraph),
    point by point; `sway`: pixels the points move aside. Two facets, one tone darker every other blade. Returns the points."""
    tips = []
    turn = lambda p: (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[1][1] - p[0][1]) * (p[2][0] - p[0][0])  # noqa: E731
    for i, (lie, stand) in enumerate(blades):
        if len(lie) == 3 and turn(lie) * turn(stand) < 0:  # its two drawings go round opposite ways: half way it would be flat
            stand = stand[::-1]
        pts = [lerp2(a, b, up) for a, b in zip(lie, stand)]
        pts[1] = (pts[1][0] + sway, pts[1][1])
        cv.part()
        s = i % 2
        if len(pts) == 2:
            cv.tcapsule(pts[0], pts[1], 0.8 + 0.4 * up, 0.5, m, flat=T[1 + s])
        else:
            q = [cv.T(p) for p in pts]
            mask = cv.put(cv.poly_mask(q), T[2 + s], m)
            foot = lerp2(q[0], q[2], 0.5)
            side = (q[1][0] - foot[0]) * (cv.py - foot[1]) - (q[1][1] - foot[1]) * (cv.px - foot[0])  # which side of its ridge
            lit = 1 if (q[1][1] - foot[1]) * _LIT[0] - (q[1][0] - foot[0]) * _LIT[1] < 0 else -1
            _lay(cv, mask & (side * lit > 0), 1 + s, m, decal=True)
            edge = mask & ~_moved(mask, -0.7 * _LIT[0], -0.7 * _LIT[1], cv) if cv.R > 1 else mask & ~_moved(mask, 1, 0, cv)
            _lay(cv, edge & (side * lit > 0), s, m, decal=True)
        tips.append(pts[1])
    return tips


def core(cv, c, r, m, pulse=0.0, crack=False, halo=False):
    """THE HEART of a creature of the Forge: acid green, what no heat ever gives, always its brightest pixels: in a rivet, a hub, a belly, a
    `cage`, or hanging in a void (it has its outline). The contract of `heart`, `gauge` and `fulgurite` (never those here): `m` is
    P.acid, `r` half its size in all at rest, its dark rim of 1 pixel included, one number or (rx, ry), pixel-true and never tilted.
    `pulse`: 0 at rest (a6ff1f, a clear point of 3 pixels at its top left), 0.25 its point wider, 0.5 SWOLLEN (1 pixel more on every
    side, the rim too), 0.75 HOT (as big, f2ffd0), 1 the BLOW (as big, white); -0.5 dull (a hurt), -1 out (232b17, from frame 2 of the death);
    `crack`: a white cross (frame 1 of the death). `halo`: a ring of light around it at 1 (a guardian). A whole `r` centres it on a whole coordinate, an
    `r` in .5 on a .5 one. Returns its mask."""
    rx, ry = r if hasattr(r, "__len__") else (r, r)
    dx, dy = (max(1, _px(2 * cv._r(z))) for z in (rx, ry))
    lv, small = _charge(pulse), min(dx, dy)
    q = cv.T(c)
    q = _snap(q, dx)[0], _snap(q, dy)[1]
    grow = 1 if lv >= 2 else 0

    def win(g):
        hx, hy = dx / 2.0 + g, dy / 2.0 + g
        x, y = np.abs(cv.px - q[0]), np.abs(cv.py - q[1])
        if min(hx, hy) <= 0:
            return np.zeros(cv.mat.shape, bool)
        return (x <= max(hx, 0.56)) & (y <= max(hy, 0.56)) if min(hx, hy) <= 1 else (x / hx) ** 2 + (y / hy) ** 2 <= 1.0
    seen = cv.occupied()
    cv.part(line=False)
    full = win(grow)
    if halo and lv == 4:
        _lay(cv, win(grow + 1 + (small >= 12)) & ~full & seen, 2, m, decal=True)
    _lay(cv, full, 4 if lv == -2 else 3, m)
    if lv == -2:
        return full
    inner = win(grow - 1) if small >= 4 else full
    _lay(cv, inner, {-1: 3, 0: 2, 1: 2, 2: 2, 3: 1, 4: 0}[lv], m)
    if lv == -1:
        _lay(cv, win(-max(1.5, 0.3 * small)), 2, m)
    if 0 <= lv < 3:  # the clear point: a corner of three pixels
        off = max(1, _px(0.3 * small))
        x, y = q[0] - dx / 2.0 - grow + off + 0.5, q[1] - dy / 2.0 - grow + off + 0.5
        g = max(1.0, small / 9.0) if cv.R > 1 or small >= 14 else 1.0
        for to in () if small < 5 else ((x + g * (1 + (lv == 1)), y), (x, y + g)):
            if cv.R == 1:
                cv.line((x, y), to, m, T[1], decal=True)
            else:
                cv.capsule((x, y), to, 0.5 * g, 0.5 * g, m, flat=T[1], decal=True, clip=inner)
        if small < 5:
            _dot(cv, (x, y), 0.5, m, 1, decal=True, clip=inner)
    if crack:
        for s in (-1, 1):
            cv.capsule((q[0] - 0.3 * dx, q[1] - s * 0.3 * dy), (q[0] + 0.3 * dx, q[1] + s * 0.3 * dy), 0.5, 0.5, m, flat=T[0], decal=True, clip=full)
    return full


def cage(cv, c, r, m, open=0.0, lit=0.0):
    """The cage of slag glass around a guardian's `core`: a thick ring of bottle glass `r` (one number or (rx, ry)) around `c`, its deep rim, a long
    glint at its top left. `open`: pixels its four shards part (the iris of a ray); `lit` 0..1: the heart lights it from inside. Its middle is dark:
    draw the `core` on it. Returns its mask."""
    rx, ry = r if hasattr(r, "__len__") else (r, r)
    q, a, k = cv.T(c), cv.t_rot, cv._r(1.0)
    whole = np.zeros(cv.mat.shape, bool)
    for i in range(4 if open else 1):
        t = (i + 0.5) * PI / 2
        x, y = _own(cv, (q[0] + open * math.cos(t + a), q[1] + open * math.sin(t + a)) if open else q, a)
        x, y = x / k, y / k
        part = (x / rx) ** 2 + (y / ry) ** 2 <= 1
        if open:
            part &= (np.floor(np.arctan2(y, x) / (PI / 2)) % 4) == i
        d = np.hypot(x / rx, y / ry)
        cv.part()
        tone = np.where(d > 1 - 1.6 / min(rx, ry), 3, 2 - (lit >= 0.6))
        tone = np.where((d < 1 - 2.0 / min(rx, ry)) & (d > 1 - 3.4 / min(rx, ry)) & (np.abs(np.arctan2(y, x) + 2.3) < 0.75), 0, tone)
        whole |= _lay(cv, part, tone, m)
    return whole


def roller(cv, c, r, m, hub=0.62, turn=0.0, notches=0, nm=None, heat=None, hub_m=None):
    """A wheel seen from its side: a pulley, a conveyor's roller, the head of a rivet: a cast rim, its face hollowed to `hub` of its radius (`hub_m`,
    `m` in the shade by default; 0: a plain head), `notches` marks of `nm` (P.scale) that go round with `turn` (turns); its light does not turn.
    `r`: one number or (rx, ry); `heat`: `underglow`. The `core` sits in its middle. Returns its mask."""
    rx, ry = r if hasattr(r, "__len__") else (r, r)
    mask = casting(cv, [(c, rx, ry, 0.0)], m, heat, crown=0.0, side=0.0, pits=0)
    if hub:
        q, k = cv.T(c), cv._r(1.0)
        x, y = (cv.px - q[0]) / (rx * hub * k), (cv.py - q[1]) / (ry * hub * k)
        face = x * x + y * y <= 1
        cv.part(line=False)
        lip = ~_moved(face, -0.7, -0.7, cv) & (x + y > 0.3) if min(rx, ry) * hub >= 4 else np.zeros(face.shape, bool)
        _lay(cv, face & mask, np.where(lip, 1, 3), hub_m or m, decal=True)  # its lower lip catches the light
    for i in range(notches):
        a, f = TAU * (turn + i / notches), (1 + hub) / 2 if hub else 0.7
        cv.part(line=False)
        for d in (-0.5, 0.5) if min(rx, ry) >= 6 else (0.0,):
            _dot(cv, cv.T((c[0] + math.cos(a) * (rx * f + d), c[1] + math.sin(a) * (ry * f + d))), 0.5, nm or PAL["forge"].scale, 0, decal=True, clip=mask)
    return mask


def bail(cv, a, b, h, m, w=2.0, lean=0.0):
    """A handle in an arch from `a` to `b`, `h` pixels high, `w` thick, `lean` pixels aside: the void under it is the silhouette (at least 4 pixels, or its
    outline fills it). Returns its points, from `a` to `b`: the middle one is its top, where a crest stands or a chain hooks."""
    mid, d = lerp2(a, b, 0.5), math.hypot(b[0] - a[0], b[1] - a[1]) or 1.0
    ux, uy = (b[0] - a[0]) / d, (b[1] - a[1]) / d
    pts = []
    for i in range(13):
        t = PI * i / 12
        u, v = -math.cos(t) * d / 2 + lean * math.sin(t), h * math.sin(t) ** 0.8
        pts.append((mid[0] + ux * u + uy * v, mid[1] + uy * u - ux * v))
    bar(cv, pts, w, m)
    return pts


def crucible(cv, c, w, h, m, ang=0.0, foot=0.42, spout=0.0, fill=None, heat=0.0, belly=None, pits=1.0, shade=0, seed=1, edge=None):
    """A crucible hanging from the middle of its mouth `c`, `w` wide there, `h` high, its foot `foot` times as wide, tilted by `ang` (+: it pours to the right; a
    chain's tilt). A lip that juts out, `spout` pixels of beak on the right. `fill`: None empty (a dark mouth), 0 a cold crust (P.scale), 0.5 the crust
    splits in a bright line, 1 molten; `heat` (None: none): its foot reddens over `belly` pixels (a sixth of `h`), rim and all, `underglow`'s values. `edge`: the tone of its lip
    when `shade` darkens the rest. To tilt it round its FOOT instead: at = frame(foot, ang), then c = at(0, -h).
    Returns (its mask, the point of its beak, the middle of its foot)."""
    F, at = PAL["forge"], frame(c, ang)
    x, f = w / 2, w * foot / 2
    n = x - 1
    k = n - 0.42 * (n - f)
    mask = casting(cv, [at(-n, 0), at(n, 0), at(k, 0.82 * h), at(f, h), at(-f, h), at(-k, 0.82 * h)], m, None, 0, crown=0, side=0.3, pits=pits, seed=seed, shade=shade, edge=edge)
    q, a, z = cv.T(c), ang + cv.t_rot, cv._r(1.0)
    if heat is not None and heat >= 0:
        v = _own(cv, q, a)[1] / z
        red = max(1.5, h / 6.0) if belly is None else belly
        cv.part(line=False)
        _lay(cv, mask & (v > h - red), np.where((heat >= 0.6) & (v > h - max(2.0, 0.6 * red)), 2, 3), F.ember, decal=True)
        underglow(cv, mask, heat)
    r, clear = max(1.5, 0.1 * w), min(4, shade) if edge is None else edge
    cv.part()
    lip = cv.tellipse(c, x, r, m, ang=ang, flat=T[clear])
    if spout:
        lip = lip | cv.tpoly([at(x - 3, -r * 0.8), at(x + spout, -r - 0.5), at(x + spout * 0.4, r * 0.9), at(x - 3, r)], m, flat=T[clear])
    _lay(cv, lip & ~_moved(lip, 0, -1, cv), min(4, 1 + shade), m, decal=True)
    lay = lambda rx, ry, mt, tone, **kw: cv.tellipse(c, rx, ry, mt, ang=ang, flat=T[tone], decal=True, clip=lip, **kw)  # noqa: E731
    cv.part(line=False)
    if fill is None:
        lay(x - 1.5, r - 0.75, F.hole, 3)
    elif fill < 0.9:
        lay(x - 1.5, r - 0.75, F.scale, 2)
        if fill >= 0.4:
            cv.tcapsule(at(-0.5 * x, 0), at(0.6 * x, 0), 0.5, 0.5, F.flare, flat=T[1], decal=True, clip=lip)
    else:
        lay(x - 1.5, r - 0.75, F.flare, 1)
        lay(x - 3, max(0.55, r - 1.4), F.flare, 0)
    return mask | lip, at(x + spout, -r * 0.6), at(0, h)


def funnel(cv, a, ang, ln, r, m, neck=1.5, shade=0):
    """A pouring head: a neck `neck` pixels of half width from `a` towards `ang`, flared to a cup of half width `r` at `ln`, sawn flat, its lip clear: what is
    left on the rump of a Lingotin (lean it back: upright, it makes a locomotive), the mouth of a mould. Returns (its mask, the middle of its lip)."""
    at = frame(a, ang)
    mask = casting(cv, [at(0, -neck), at(ln * 0.42, -neck), at(ln, -r), at(ln, r), at(ln * 0.42, neck), at(0, neck)], m, pits=0, crown=0, side=0.3, shade=shade)
    cv.tcapsule(at(ln - 0.5, -r + 0.5), at(ln - 0.5, r - 0.5), 0.5, 0.5, m, flat=T[min(4, shade)], decal=True, clip=mask)
    return mask, at(ln, 0)


def chain(cv, pts, m, w=4.0, link=6.0, shade=0):
    """A chain along `pts` (two points, `hang_pts`, a folded Z), its links one from the front (a ring `w` wide: from 6 its hole shows through), one from the
    side, `link` pixels apart. Returns (its end, the tilt `ang` of what hangs there: a `crucible`, a `hook`)."""
    ls = [0.0]
    for a, b in zip(pts[:-1], pts[1:]):
        ls.append(ls[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    n = max(1, _px(ls[-1] / link))

    def at(s):
        i = min(len(pts) - 2, max(0, int(np.searchsorted(ls, s, side="right")) - 1))
        return lerp2(pts[i], pts[i + 1], (s - ls[i]) / max(1e-6, ls[i + 1] - ls[i]))
    step = ls[-1] / n
    for k in [k for k in range(n) if k % 2] + [k for k in range(n) if not k % 2]:  # the ones seen from the side, behind
        a, b = at(k * step), at((k + 1) * step)
        if k % 2:
            bar(cv, [at(k * step - 0.8), at((k + 1) * step + 0.8)], max(1.6, 0.45 * w), m, shade=shade + 1)
            continue
        p, q, z = cv.T(a), cv.T(b), cv._r(1.0)
        dx, dy = q[0] - p[0], q[1] - p[1]
        ln = math.hypot(dx, dy) or 1.0
        x, y = cv.px - p[0], cv.py - p[1]
        u, half = (x * dx + y * dy) / ln, max(0.0, (w / 2 - 0.4) * z)
        uc = np.clip(u, half, max(half, ln - half))
        ex, ey = x - uc * dx / ln, y - uc * dy / ln
        d = np.hypot(ex, ey) / z
        lit = (ex * _LIT[0] + ey * _LIT[1]) / np.maximum(d * z, 1e-3)
        cv.part()
        _lay(cv, (d <= w / 2) & (d >= w / 2 - (1.25 if w < 6 else 1.6)), np.clip(np.where(lit > 0.3, 0, np.where(lit > -0.5, 1, 2)) + shade, 0, 4), m)
    a, b = pts[-2], pts[-1]
    return b, math.atan2(a[0] - b[0], b[1] - a[1])


def hang_pts(a, ln, ang=0.0, bend=0.0, n=4):
    """The points of a chain `ln` long hanging from `a`, swung by `ang` (0 plumb, + to the LEFT, as a tilt), its lower end `bend` more (it lags): for `chain`.
    A piece that swings: ang = 0.12 * sway(i, n), bend = 0.12 * sway(i, n, -0.15)."""
    pts = [a]
    for i in range(n):
        pts.append(polar(pts[-1], PI / 2 + ang + bend * (i + 1) / n, ln / n))
    return pts


def hook(cv, a, r, m, ang=0.0, w=4.0, flip=1, heat=None):
    """A lifting hook hanging from `a`: a short shank, a great curve of radius `r`, a point: open BEHIND (`flip`=1) or in front (-1), turned by `ang`. Its
    hollow is the silhouette: r >= 7 for a w of 4. Returns (its mask, its point)."""
    at = frame(a, ang)
    mid = (0.0, r + 1.5)
    pts = [(0.0, 0.0), (0.35 * r, 0.32 * r)] + arc(mid, r, -0.55, 0.88 * PI, 14)
    tip = (-1.42 * r, mid[1] - 0.75 * r)
    pts = [at(flip * x, y) for x, y in pts + [tip]]
    mask = bar(cv, pts, [w] * (len(pts) - 3) + [w * 0.95, w * 0.8, 0.6], m, heat)
    return mask, at(flip * tip[0], tip[1])


def belt(cv, a, ra, b, rb, m, w=2.0, t=0.0, cleats=5.0, heat=None):
    """A conveyor's belt round two rollers at `a` (radius `ra`) and `b` (`rb`), `w` thick, the two strands apart: the void between them shows through. A cleat
    every `cleats` pixels of the upper strand, moved by `t` (a loop of period 1, towards `b`; 0 pixels: none). Draw the `roller`s on it. Returns the two
    ends of the top of its upper strand: a load rides at `lerp2` between them."""
    p, q, z = cv.T(a), cv.T(b), cv._r(1.0)
    dx, dy = q[0] - p[0], q[1] - p[1]
    ln = math.hypot(dx, dy)
    x, y = cv.px - p[0], cv.py - p[1]
    s = (ra - rb) * z / ln  # the hull of two discs: its sides lean by this much
    u, v = (x * dx + y * dy) / ln, (-x * dy + y * dx) / ln

    def hull(g):
        c = math.sqrt(1 - s * s)
        side = np.abs(v) * c + u * s
        along = u * c - np.abs(v) * s
        d = np.where(along < 0, np.hypot(u, v) - ra * z, np.where(along > ln * c, np.hypot(u - ln, v) - rb * z, side - ra * z))
        return d <= -g * z
    mask = hull(0) & ~hull(w)
    top = v < 0
    ny = _face(cv, mask)[1]
    edge = mask & ~_moved(mask, 0, 1, cv) & (ny < -0.4)
    cv.part()
    _lay(cv, mask, np.where(edge & top, 0, np.where(top, 1, 2)), m)
    underglow(cv, mask & ~top, heat)
    n = math.asin(max(-1.0, min(1.0, (ra - rb) / math.hypot(b[0] - a[0], b[1] - a[1])))) + math.atan2(b[1] - a[1], b[0] - a[0]) - PI / 2
    ends = polar(a, n, ra), polar(b, n, rb)
    span = math.hypot(ends[1][0] - ends[0][0], ends[1][1] - ends[0][1])
    cv.part(line=False)
    for k in np.arange((t % 1.0) * cleats, span, cleats) if cleats else ():
        _dot(cv, cv.T(polar(lerp2(ends[0], ends[1], k / span), n, 0.4)), 0.5, m, 0)
    return ends


def mould(cv, foot, w, h, m, side=1, lean=0.0, hollow=0.3, flanges=2, fm=None, heat=None, seed=1, shade=0):
    """Half of a mould standing on the middle of its foot `foot`, `w` wide, `h` high, narrower at its top, its hollow turned to the right (`side`=1: the rear half)
    or to the left (-1), `hollow` of its width deep, its wall in the dark; `lean`: its tilt (+: to the right); `flanges` clamps of `fm` (P.scale) on its
    back. Two of them 8 to 12 pixels apart, one higher than the other, leave the void a heart hangs in. Returns (its mask, the middle of its top)."""
    at0 = frame(foot, lean)

    def at(x, y):
        return at0(side * x * w, -y * h)
    for k in range(flanges):
        y = 0.2 + 0.28 * k + 0.1
        bar(cv, [at(-0.2, y), at(-0.5 - 3.0 / w, y)], 2.0, fm or PAL["forge"].scale)
    inner = [at(0.5, 0.94), at(0.5, 0.74), at(0.5 - hollow, 0.62), at(0.5 - hollow, 0.2), at(0.5, 0.08)]
    mask = casting(cv, [at(-0.5, 0), at(-0.42, 0.9), at(-0.28, 1), at(0.34, 1)] + inner + [at(0.5, 0)], m, heat, crown=0.12, side=0.28 if side < 0 else 0, seed=seed, shade=shade)
    for p, q in zip(inner[1:-1], inner[2:]):  # the wall of the hollow
        cv.tcapsule(p, q, 0.9, 0.9, m, flat=T[min(4, 3 + shade)], decal=True, clip=mask)
    return mask, at(0, 1)


def foam(cv, shape, m, seed=1, lumps=1.0, shade=0):
    """Slag blown into a froth, full of bubbles: a plate on a shoulder (6 x 4 pixels, `lumps`=0) or a round mass: `shape` a polygon or ellipses (as in `casting`), `lumps` the height in pixels of the bumps of its
    upper outline (0: smooth); burst bubbles on a fixed pattern, each a dark hollow with a lit lower lip. Never pitted iron: warm, light, matt. Returns its mask."""
    mask, (x0, x1, y0, y1) = _shape(cv, shape)
    w, h = x1 - x0, y1 - y0
    whole = mask.copy()
    ny = _face(cv, mask)[1]
    if lumps:
        top = mask & ~_moved(mask, 0, 1, cv) & (ny < -0.2)
        cols = np.nonzero(top.any(0))[0]
        n = max(3, _px(w / 5.5))
        for i in range(n):  # round bumps five pixels wide along its upper outline, one high, one low
            col = cols[min(len(cols) - 1, int(len(cols) * (i + 0.5) / n))]
            x, y = _snap((cv.px[0, col], 0), 1)[0], _px(cv.py[np.nonzero(top[:, col])[0][0], 0] - 0.5 / cv.R)
            whole |= np.hypot(cv.px - x, cv.py - y - 2.5 + max(1, _px(lumps * (2 if (i + seed) % 2 else 1)))) <= 2.6
    q = cv.T(((x0 + x1) / 2, (y0 + y1) / 2))
    u, v = _own(cv, q, 0.0)
    lit = -0.5 * u / (w / 2) - 0.75 * v / (h / 2)
    tone = np.where(lit > 0.45, 1, np.where(lit > -0.35, 2, 3))
    tone[whole & ~_moved(whole, 0, 1, cv) & (lit > -0.1)] = 0
    cv.part()
    _lay(cv, whole, np.clip(tone + shade, 0, 4), m)
    k = 2 if min(w, h) >= 8 else 1
    inner = whole & _moved(whole, k, 0, cv) & _moved(whole, -k, 0, cv) & _moved(whole, 0, k, cv) & _moved(whole, 0, -k, cv)
    for i in range(int(w * h / 26) if k == 2 else 3):
        x, y = (0.5 + 0.7549 * (i + 3 * seed)) % 1.0, (0.5 + 0.5698 * (i + 3 * seed)) % 1.0
        p = cv.T((x0 + w * x, y0 + h * y))
        big = i % 3 == 0 and w * h > 120
        p = _snap(p, 2 if big else 1)
        at = min(max(int(p[1] * cv.R), 0), mask.shape[0] - 1), min(max(int(p[0] * cv.R), 0), mask.shape[1] - 1)
        if inner[at]:
            r = 1.05 if big else 0.56
            here = min(4, max(0, tone[at] - 1 + shade))
            _pit(cv, (p[0] + 0.55, p[1] + 0.9), r, m, here, whole)
            _pit(cv, p, r, m, 4, whole)
    return whole


def runnel(cv, a, ln, m, w=2.0, clip=None, tone=2):
    """A run of slag glass frozen as it fell from `a`: `ln` long, `w` wide, thinner in its middle, a round drop at its end, its left edge lit. Over what is drawn, or only on
    `clip` (what a piece returned); clip=False: hanging free, in the void (the drop that carries a Lingotière's heart). Returns its end."""
    b = (a[0], a[1] + ln)
    kw = {} if clip is False else dict(decal=True, clip=clip)
    cv.part(line=clip is False)
    r = max(0.5, w / 2)
    if cv.R == 1 and w <= 1.2:
        cv.tline(a, b, m, T[tone], decal=clip is not False)
        cv.tline((a[0], b[1] - 0.6), b, m, T[max(0, tone - 1)], decal=True)
        return b
    cv.tchain([a, lerp2(a, b, 0.45), lerp2(a, b, 0.8), b], [r, r * 0.8, r * 0.85, r * 1.15], m, flat=T[tone], **kw)
    cv.tcapsule((a[0] - r * 0.45, a[1]), (b[0] - r * 0.45, b[1]), max(0.35, r * 0.35), None, m, flat=T[max(0, tone - 1)], decal=True, clip=None if clip is False else clip)
    _dot(cv, cv.T((b[0] - r * 0.3, b[1] - r * 0.3)), 0.5, m, 0, decal=True, clip=None if clip is False else clip)
    return b


def fins(cv, base, ang, ln, m, w=None, split=0.75, shade=0):
    """A fin of mill scale split in two stiff feathers from `base`: the long one towards `ang`, the short one `split` radians nearer to the horizontal (on the same
    side), each in two facets with a clear rib. OPEN and leaning outwards (45 degrees), never upright: they would make horns. Flap: move `ang`. Returns the two tips."""
    w = w or 0.4 * ln
    side = 1 if math.cos(ang) >= 0 else -1
    low = shard(cv, base, ang + side * split, ln * 0.72, w * 0.85, m, root=0.6, belly=0.5, shade=1 + shade)
    top = shard(cv, base, ang, ln, w, m, root=0.6, belly=0.5, shade=shade)
    for tip, k in ((low, 1), (top, 0)):
        cv.tcapsule(lerp2(base, tip, 0.25), lerp2(base, tip, 0.8), 0.5, 0.35, m, flat=T[min(4, k + shade)], decal=True)
    return top, low


def yoke(cv, pts, m, w=9.0, bands=(0.24, 0.78), band_m=None, heat=None, shade=1, edge=0):
    """A guardian's yoke: a beam of cast iron along `pts`, `w` thick (or one width per point), rings of blued steel at the `bands` (0..1 along it). A dark beam (`shade`) under a
    clear edge (`edge`: its tone): on the soot, that line IS the yoke. Its two ends carry the chains (from their underside). For its death cut it between the two rings (`shatter`). Returns (its mask, the undersides of its two ends)."""
    mask = casting(cv, ribbon(pts, w), m, heat, crown=0, side=0, pits=0.7, shade=shade, edge=edge)
    ls = [0.0]
    for a, b in zip(pts[:-1], pts[1:]):
        ls.append(ls[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    ws = list(w) if hasattr(w, "__len__") else [w] * len(pts)
    for f in bands:
        i = min(len(pts) - 2, int(np.searchsorted(ls, f * ls[-1], side="right")) - 1)
        a, b = pts[i], pts[i + 1]
        c, t = lerp2(a, b, (f * ls[-1] - ls[i]) / (ls[i + 1] - ls[i])), math.atan2(b[1] - a[1], b[0] - a[0])
        at, h = frame(c, t), ws[i] / 2 + 0.6
        casting(cv, [at(-1.6, -h), at(1.6, -h), at(1.6, h), at(-1.6, h)], band_m or PAL["forge"].blue, None, crown=0, side=0, pits=0)
    return mask, ((pts[0][0], pts[0][1] + ws[0] / 2), (pts[-1][0], pts[-1][1] + ws[-1] / 2))


def visor(cv, c, w, h, m, ang=0.0, glass=None, eyes=1.0, look=0.0, crack=False):
    """A guardian's mask of mill scale, a drop with its point DOWN around `c`, no mouth: its rear half in the shade, one ridge of slag glass (`glass`: P.slag) down its
    front edge, a slit where two glints burn (`eyes`: 1 .. 0 out, `look` pixels aside). `crack`: split (the death). Returns its mask."""
    F, at = PAL["forge"], frame(c, ang)
    front = [(0.05, -0.5), (0.45, -0.32), (0.5, 0.0), (0.24, 0.28), (0.0, 0.5)]
    mask = casting(cv, [at(x * w, y * h) for x, y in front + [(-0.28, 0.26), (-0.5, 0.0), (-0.5, -0.3)]], m, None, crown=0, side=0, pits=0.6)
    cv.part(line=False)
    face = cv.tpoly([at(x * w, y * h) for x, y in front], m, flat=T[1], decal=True, clip=mask)
    _lay(cv, face & ~_moved(face, 1, 0, cv), 0, m, decal=True)  # the ridge between its two halves
    for a, b in ((front[0], front[1]), (front[1], front[2])):
        cv.tcapsule(at(a[0] * w, a[1] * h + 0.4), at(b[0] * w - 0.4, b[1] * h + 0.4), 0.6, 0.6, glass or F.slag, flat=T[0], decal=True, clip=mask)
    k = max(1.0, 0.055 * h)
    cv.tcapsule(at(-0.02 * w, -0.1 * h), at(0.42 * w, -0.07 * h), k, k, F.hole, flat=T[4], decal=True, clip=mask)
    if eyes > 0.25:
        for x in (0.13, 0.32):
            q = cv.T(at(x * w + look, -0.08 * h))
            cv.ellipse((_snap(q, 2 if w >= 16 else 1)[0], _snap(q, 1)[1]), 1.0 if w >= 16 else 0.56, 0.56, F.eye, flat=T[1], decal=True, clip=mask)
    if crack:
        for a, b in (((0.1, -0.5), (-0.06, -0.2)), ((-0.06, -0.2), (0.1, 0.1)), ((0.1, 0.1), (-0.03, 0.45))):
            cv.tcapsule(at(a[0] * w, a[1] * h), at(b[0] * w, b[1] * h), 0.5, 0.5, F.hole, flat=T[4], decal=True, clip=mask)
    return mask


def mantle(cv, a, b, h, m, flare=1.5, rows=3, teeth=5, sway=0.0, seed=1):
    """A guardian's coat of plates of mill scale, hung from the line `a`-`b`, `h` high, `flare` times as wide at its foot: `rows` tiers, each over the next, the
    lowest the darkest, their edges torn in `teeth` uneven plates. `sway`: pixels its hem goes aside (behind a step); fallen on its knees: a smaller `h`, a
    wider `flare`. Returns the mask of all of it."""
    rng = np.random.default_rng(seed)
    jag = rng.random((rows, teeth + 1))
    mid, half = lerp2(a, b, 0.5), math.hypot(b[0] - a[0], b[1] - a[1]) / 2
    whole = np.zeros(cv.mat.shape, bool)

    def at(x, y):  # x -1..1 across it, y 0..1 down
        k = half * (1 + (flare - 1) * y ** 1.3)
        return mid[0] + x * k + sway * y * y, mid[1] + (b[1] - a[1]) / 2 * x * (1 - y) + h * y
    tier = 1.0 / rows
    for r in reversed(range(rows)):
        y0, y1, hang = max(0.0, (r - 0.45) * tier), (r + 1) * tier, 0.3 * tier
        hem, seams = [], []
        for k in range(teeth):
            x0, x1 = 1 - 2 * k / teeth, 1 - 2 * (k + 1) / teeth
            up = y1 - hang * (0.8 + 0.4 * jag[r][k])
            hem += [at(x0, up), at(x0 + (x1 - x0) * (0.35 + 0.3 * jag[r][k]), y1 - 0.25 * hang * jag[r][k + 1])]
            seams.append((at(x0, up), at(x0, up - 0.45 * tier)))
        hem.append(at(-1, y1 - hang))
        mask, tone = cv.poly_mask([cv.T(p) for p in [at(-1, y0), at(1, y0)] + hem]), min(3, 1 + r * 2 // max(1, rows - 1))
        cv.part()
        _lay(cv, mask, tone, m)
        nx, ny = _face(cv, mask)
        _lay(cv, mask & ~_moved(mask, 1, 0, cv) & (nx < -0.55), tone - 1, m, decal=True)
        low = mask & ~_moved(mask, 0, -1, cv) & (ny > 0.3)
        _lay(cv, low, max(0, tone - 1), m, decal=True)  # the torn edges catch the light from below
        cv.part(line=False)
        for p, q in seams[1:]:
            cv.tcapsule(p, q, 0.5, 0.4, m, flat=T[min(4, tone + 1)], decal=True, clip=mask)
        whole |= mask
    return whole


def pour(cv, a, b, w, t, m, edge=None, hot=None, splash=0.0):
    """What pours from a beak `a` down to `b`, `w` wide, a loop of period 1 in `t`: a dark edge, a body, a white-hot thread. A blow of melt: m=P.flare (the default edge P.ember);
    a run of slag: m=P.slag, edge=P.slag, hot=P.acid. `splash`: how wide the sheet spreads where it lands. An effect: with it the beast pours, at rest nothing does."""
    F = PAL["forge"]
    n = 8
    pts = []
    for i in range(n + 1):
        u = i / n
        k = 1 - (1 - u) ** 2
        pts.append((a[0] + (b[0] - a[0]) * k + (0.6 * math.sin(TAU * (1.5 * u - t)) * u if w > 2 else 0.0), a[1] + (b[1] - a[1]) * u ** 1.4))
    rad = [w / 2 * (0.75 + 0.25 * math.cos(TAU * (1.2 * i / n - t))) for i in range(n + 1)]
    cv.part(line=False)
    if splash:
        cv.tellipse((b[0], b[1] - 1.2), splash / 2, 1.9, edge or F.ember, flat=T[3], within=lambda px, py: py <= cv.T(b)[1])
        cv.tellipse((b[0], b[1] - 1.0), splash / 2 - 1.5, 1.2, m, flat=T[1], within=lambda px, py: py <= cv.T(b)[1])
    cv.tchain(pts, [max(0.56, r) for r in rad], edge or F.ember, flat=T[3])
    if w >= 2:
        cv.tchain(pts, [max(0.5, r - 0.8) for r in rad], m, flat=T[1])
    if w >= 3:
        cv.tchain(pts, [max(0.4, r - 1.6) for r in rad], hot or F.flare, flat=T[1 if hot is not None else 0])


def droplet(cv, c, r, m, ang=0.0, stretch=1.0, tail=1.0, low=None):
    """A drop in flight towards `ang`: round in front, its tail behind (`tail` times `r`), a hot heart, its underside deeper (`low`: a material, its tone 2). `stretch`: 1.2 longer, 0.85
    flattened. Melt: m=P.solid(P.flare), low=P.ember; a tear of slag: m=P.slag, tail=2. Returns its mask."""
    q, a, k = cv.T(c), ang + cv.t_rot, cv._r(1.0)
    u, v = _own(cv, q, a)
    u, v = u / k / stretch, v / k * stretch
    s = np.clip(-u / (r * (1 + tail)), 0, 1)
    half = np.where(u > 0, r * np.sqrt(np.clip(1 - (u / r) ** 2, 0, 1)), r * (1 - s) ** 0.8 * (1 + 0.5 * s))
    mask = (np.abs(v) <= half) & (u <= r) & (u >= -r * (1 + tail))
    cv.part()
    _lay(cv, mask, 1, m)
    under = mask & ~_moved(mask, 0, -max(1.0, 0.35 * r), cv)
    _lay(cv, under, 2, low or m, decal=True)
    x, y = _own(cv, (q[0] + 0.15 * r * k, q[1] - 0.15 * r * k), a)
    _lay(cv, mask & ~under & ((x / (0.55 * r * k)) ** 2 + (y / (0.4 * r * k)) ** 2 <= 1), 0, m, decal=True)
    return mask


def filings(cv, c, r, m, turn=0.0, link=None):
    """A pinch of filings: three flakes in a triangle `r` pixels around `c`, the biggest ahead, that turns by `turn` (turns), held by a thread of `link` (P.ember). `m`:
    P.solid(P.flare)."""
    pts = [polar(c, TAU * (turn + k / 3), r * (1.0 if k == 0 else 0.85)) for k in range(3)]
    if link is not None:
        cv.part()
        for a, b in zip(pts, pts[1:] + pts[:1]):
            cv.tcapsule(a, b, 0.5, 0.5, link, flat=T[2])
    for k, p in enumerate(pts):
        s = (0.36 if k == 0 else 0.27) * r + 0.6
        cv.part()
        cv.tpoly([polar(p, TAU * (turn + k / 3 + j / 4), s * (1.35 if j % 2 == 0 else 0.8)) for j in range(4)], m, flat=T[1])
        _dot(cv, cv.T(p), max(0.5, 0.45 * s), m, 0, decal=True)


def burst(cv, c, r, m, turn=0.0, hollow=0.0, n=4, tone=0):
    """The star of a clash of iron, ONE frame: `n` long points and as many short ones, `r` pixels, turned by `turn` (turns). `hollow` 0..1: its middle opens (the next frame:
    r bigger, tone=1). `m`: P.flare, reserved for the blows and the shots. Returns its mask."""
    def star(k):
        return cv.poly_mask([cv.T(polar(c, TAU * (turn + j / (4 * n)), r * k * (1.0 if j % 4 == 0 else 0.55 if j % 4 == 2 else 0.3))) for j in range(4 * n)])
    mask, q = star(1.0), cv.T(c)
    for j in range(n):  # its long points, at least a pixel wide
        t = polar((0.0, 0.0), TAU * (turn + j / n) + cv.t_rot, cv._r(r))
        d2 = t[0] ** 2 + t[1] ** 2
        s = np.clip(((cv.px - q[0]) * t[0] + (cv.py - q[1]) * t[1]) / d2, 0, 1)
        mask |= np.hypot(cv.px - q[0] - s * t[0], cv.py - q[1] - s * t[1]) <= 0.56 * (1 if cv.R == 1 else 1.4 - s)
    if hollow:
        mask &= np.hypot(cv.px - q[0], cv.py - q[1]) > hollow * r * 0.62
    cv.part(line=False)
    _lay(cv, mask, tone, m)
    if not hollow and r >= 4 and tone == 0:
        _lay(cv, mask & ~star(0.68), 1, m, decal=True)
    return mask


# ------------------------------------------------------------------ pieces of the Lacs du dessous (blind flesh, tuf the water laid on it, lit from above)
def oval(x0, y0, x1, y1):
    """The E of the style sheets, the ellipse that fills the pixels `x0`..`x1` by `y0`..`y1`, as the kit wants it: (centre, rx, ry, 0.0), for `flesh`, `tuf`, `blob`;
    its first two members are the `c` and the `r` of `pearl`."""
    return ((x0 + x1 + 1) / 2.0, (y0 + y1 + 1) / 2.0), (x1 - x0 + 1) / 2.0, (y1 - y0 + 1) / 2.0, 0.0


def turned(pts, c, ang, dx=0.0, dy=0.0):
    """The points of a piece turned by `ang` round `c` (the hinge, the foot, the thread that carries it), then moved: a valve that opens, a curtain that
    swings up, a blade that falls. Turn with it all it carries (its folds, its holes)."""
    at = frame((c[0] + dx, c[1] + dy), ang)
    return [at(x - c[0], y - c[1]) for x, y in pts]


def swung(pts, dx, dy=0.0):
    """The points of a piece that hangs from its highest one, its low end moved by `dx`, `dy` pixels, the rest in proportion: a drapery that lags, a drop of flesh that
    stretches, a hem that reaches out."""
    top, low = min(p[1] for p in pts), max(p[1] for p in pts)
    k = [((y - top) / max(1e-6, low - top)) ** 1.3 for _, y in pts]
    return [(x + dx * t, y + dy * t) for (x, y), t in zip(pts, k)]


def sag(pts, d, foot=None, wide=0.5):
    """The points of a soft volume whose top has come down by `d` pixels (it settles, it empties; below 0 it swells: -1 on the breath of an idle), its foot (`foot`, its lowest
    point by default) still, its flanks pushed out by `wide` * d low down. Never flatter than 2 pixels."""
    top, foot = min(p[1] for p in pts), max(p[1] for p in pts) if foot is None else foot
    cx, half = (min(p[0] for p in pts) + max(p[0] for p in pts)) / 2.0, max(1.0, (max(p[0] for p in pts) - min(p[0] for p in pts)) / 2.0)
    d = min(d, foot - top - 2)
    out = []
    for x, y in pts:
        k = max(0.0, (foot - y) / max(1e-6, foot - top))
        out.append((x + wide * d * (x - cx) / half * (1 - 0.7 * k), y + d * (0.3 * k + 0.7 * k * k)))
    return out


def _rounded(pts, r):
    """A polygon whose corners are cut in a curve, `r` pixels each side at most: a volume without an edge."""
    if r <= 0:
        return list(pts)
    out = []
    for i, p in enumerate(pts):
        ends = []
        for q in (pts[i - 1], pts[(i + 1) % len(pts)]):
            d = math.hypot(q[0] - p[0], q[1] - p[1]) or 1.0
            ends.append(lerp2(p, q, min(r, 0.4 * d) / d))
        out += [ends[0], lerp2(lerp2(*ends, 0.5), p, 0.5), ends[1]]
    return out


def _window(cv, q, g):
    """The slices of the canvas that hold the canvas points `q`, `g` pixels around them."""
    H, W = cv.mat.shape
    x0, x1 = (min(max(int((f(p[0] for p in q) + d) * cv.R), 0), W) for f, d in ((min, -g), (max, g + 1)))
    y0, y1 = (min(max(int((f(p[1] for p in q) + d) * cv.R), 0), H) for f, d in ((min, -g), (max, g + 1)))
    return slice(y0, y1), slice(x0, x1)


def _near(cv, pts, g):
    """The canvas `cv` seen through the window of the sheet points `pts`, `g` pixels around them, and that window: what is drawn on it is drawn on `cv`, computed there alone (a guardian's x4 frame has a million samples)."""
    box, eye_ = _window(cv, [cv.T(p) for p in pts], cv._r(g)), copy.copy(cv)
    for k in ("mat", "inten", "pid", "px", "py") + (("tagmap",) if cv.tagmap is not None else ()):
        setattr(eye_, k, getattr(cv, k)[box])
    return eye_, box


def _by(cv, box, a, b):
    """How far each sample of `box` is from the segment `a`-`b` (canvas points)."""
    x, y, dx, dy = cv.px[box] - a[0], cv.py[box] - a[1], b[0] - a[0], b[1] - a[1]
    t = np.clip((x * dx + y * dy) / max(1e-6, dx * dx + dy * dy), 0, 1)
    return np.hypot(x - t * dx, y - t * dy)


def _cells(cv, pts, grow=0.5):
    """The mask of a polygon of the style sheets, whose points are PIXELS: it goes through their middles and takes them whole (`grow`), so nothing of it is thinner than a pixel."""
    q, g = [cv.T((x + 0.5, y + 0.5)) for x, y in pts], cv._r(grow)
    out, box = np.zeros(cv.mat.shape, bool), _window(cv, q, g + 1)
    px, py = cv.px[box], cv.py[box]
    inside = np.zeros(px.shape, bool)
    for a, b in zip(q, q[1:] + q[:1]):
        if a[1] != b[1]:
            inside ^= ((a[1] > py) != (b[1] > py)) & (px < a[0] + (py - a[1]) * (b[0] - a[0]) / (b[1] - a[1]))
        edge = _window(cv, (a, b), g + 1)
        if grow > 0:
            out[edge] |= _by(cv, edge, a, b) <= g + 1e-3
    out[box] |= inside
    return out


def _wet(cv, shape, soft, holes):
    """The outline (sheet points) of each volume of `shape`, a polygon or `oval`s, and the mask of them all without `holes`."""
    rims = [_rounded(shape, soft)] if len(shape[0]) == 2 else \
        [[(x - 0.5, y - 0.5) for x, y in arc(c, max(0.1, rx - 0.5), 0.0, TAU, 24, max(0.1, ry - 0.5))[:-1]] if not a else
         [(x - 0.5, y - 0.5) for x, y in (frame(c, a)(math.cos(TAU * i / 24) * (rx - 0.5), math.sin(TAU * i / 24) * (ry - 0.5)) for i in range(24))] for c, rx, ry, a in shape]
    mask = np.zeros(cv.mat.shape, bool)
    for r in rims:
        mask |= _cells(cv, r)
    for h in holes:
        mask &= ~_cells(cv, h)
    return rims, mask


def _crop(mask):
    ys, xs = np.nonzero(mask.any(1))[0], np.nonzero(mask.any(0))[0]
    return slice(ys[0], ys[-1] + 1), slice(xs[0], xs[-1] + 1)


def _runs(mask, R):
    """How many frame pixels of `mask` lie above each sample in its column, up to the first void, and below it."""
    rows, h = np.arange(mask.shape[0])[:, None], mask.shape[0]
    up = rows - np.maximum.accumulate(np.where(mask, -1, rows), 0)
    down = np.minimum.accumulate(np.where(mask, h, rows)[::-1], 0)[::-1] - rows
    return (up - 0.5) / R, (down - 0.5) / R


def glints(cv, mask, m, tone=0):
    """THE LIGHT FROM ABOVE, broken by the surface of the water, laid on `mask` (what any piece returned): 1 pixel of the matter's lightest tone along the top of its upper half,
    in two uneven pieces, three from 24 pixels of width, always at the same places of the piece: they move with it and never flicker. `flesh` and `tuf` call it."""
    if not mask.any():
        return mask
    box = _crop(mask)
    x0, y0, w = _px(box[1].start / cv.R), box[0].start / cv.R, _px((box[1].stop - box[1].start) / cv.R)
    h = (box[0].stop - box[0].start) / cv.R
    ny = _face(cv, mask)[1]
    first = np.cumsum(mask, 0) <= cv.R  # the first pixel of each column
    on, off = np.zeros(mask.shape, bool), np.zeros(mask.shape, bool)
    for a, b in ((0.2, 0.47), (0.58, 0.68), (0.8, 0.84))[:3 if w >= 24 else 2]:
        a = x0 + _px(a * w)
        b = max(a + 1, x0 + _px(b * w))
        on |= (cv.px >= a) & (cv.px < b)
        off |= (cv.px >= a - 1) & (cv.px < b + 1)
    top = mask & first & (ny < -0.35) & (cv.py < y0 + max(2.0, 0.5 * h))
    if w >= 7:  # what breaks it: a dip on each side of a piece, the two clearest tones alone would melt together
        _lay(cv, top & off & ~on, tone + 2, m, decal=True)
        if h >= 7:
            _lay(cv, mask & _moved(top & on, 0, 1, cv) & ~first, tone + 2, m, decal=True)  # and a line of shade under it: it floats on the skin
    return _lay(cv, top & on, tone, m, decal=True)


def thread(cv, pts, m, tone=2, w=1.0, clip=None, decal=True):
    """The T of the style sheets: a line `w` pixels thick through the PIXELS `pts`, in `tone`: a lit ridge, a fold, a growth line, a rib seen through the skin, a trail of water; THE VEIN: `thread(cv, [heart, ..., crest], P.vein)`,
    before the heart. `decal`=False: a piece of its own, with its outline (a filament that hangs); `clip`: what a piece returned."""
    o = 0.5 if _px(w) % 2 else 0.0
    q = [(x + o, y + o) for x, y in pts]
    cv.part(line=not decal)
    for a, b in zip(q[:-1], q[1:]) if len(q) > 1 else ((q[0], q[0]),):
        if cv.R == 1 and w <= 1 and clip is None:
            cv.tline(a, b, m, inten=T[tone], decal=decal)
        elif cv.R == 1 and w <= 1:
            raster.Canvas.line(_Clipped(cv, clip), cv.T(a), cv.T(b), m, T[tone], decal)
        else:
            near, box = _near(cv, (a, b), w)
            near.tcapsule(a, b, w / 2 if w < 2 or cv.R > 1 else w / 2 - 0.05, None, m, flat=T[tone], decal=decal, clip=None if clip is None else clip[box])


class _Clipped:
    """The one-pixel line of a canvas (x1), kept on a mask."""

    def __init__(self, cv, clip):
        self.cv, self.clip, self.R = cv, clip, cv.R

    def px_set(self, x, y, *a):
        if 0 <= x < self.cv.w and 0 <= y < self.cv.h and self.clip[y, x]:
            self.cv.px_set(x, y, *a)


def flesh(cv, shape, m, shade=0, seed=1, soft=2.0, lit=0.28, under=0.26, glint=1, light=None, dark=None, holes=()):
    """THE SIGN, its soft half: a slack volume without an edge that light goes through: a clear band `lit` of its height under everything that faces up, its lower `under` in the
    shade, and under that shade one row clearer again, where the light comes out. `shape`: the P of a style sheet as it is (its points are PIXELS, taken whole), or `oval`s;
    `soft`: how many pixels its corners are rounded by (0.5: rags, points). `light`, `dark`: polygons of the sheet for these two zones instead (() : none). `shade`: tones darker, but
    for its clear band (a fold behind: 1); `glint`: its reflections, 1 at the kit's places, 0 none, or the T of the sheet [[(x, y), ...], ...]; `holes`: polygons left empty.
    Swell or empty it with `sag`. Returns its mask."""
    _, mask = _wet(cv, shape, soft, holes)
    if cv.R == 1 and soft >= 1.5:  # x1: a pixel alone that sticks out of a blunt corner comes and goes as the piece swings
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):  # full there, five in a row (blunt: a true point is kept), empty on its three other sides
            flat = np.logical_and.reduce([_moved(mask, dx + k * dy, dy + k * dx, cv) for k in (-2, -1, 0, 1, 2)])
            mask = mask & ~(flat & ~_moved(mask, -dx, -dy, cv) & ~_moved(mask, dy, dx, cv) & ~_moved(mask, -dy, -dx, cv))
    return _tint(cv, mask, m, shade, seed, lit, under, glint, light, dark, 0)


def _tint(cv, mask, m, shade, seed, lit, under, glint, light, dark, crust):
    """The bands of `flesh` (crust 0: waves) and of `tuf` (1: small scallops, as it dripped)."""
    if not mask.any():
        return mask
    box = _crop(mask)
    up, down = _runs(mask[box], cv.R)
    h, run = up.shape[0] / cv.R, up + down
    u = cv.px[box] - _px(box[1].start / cv.R)
    wave = np.abs(np.sin(PI * u / 4.6 + seed)) * 1.7 - 1.0 if crust else 0.9 * np.sin(0.27 * u + 1.7 * seed) + 0.15 * np.sin(0.8 * u + seed)
    wave = wave * min(1.0, h / 14.0)
    tone = np.full(up.shape, 2)
    if dark is None and under:
        side = 0.55 + 0.9 * u / max(1.0, up.shape[1] / cv.R)  # deeper away from the light: the volume turns
        low = down < np.minimum(max(1.0, min(under * h, 9.0)), 0.4 * run) * side + 0.8 * wave
        tone[low] = 3
        if not crust and h >= 9:
            tone[low & (down < 1) & (run >= 7)] = 2  # the light that went through it
    tone = np.clip(tone + shade, 0, 4)
    if light is None and lit:
        tone[up < np.maximum(1.0, np.minimum(max(1.0, min(lit * h, 9.0)), 0.42 * run) + wave)] = 1 + (shade > 1)
    cv.part()
    whole = np.zeros(mask.shape, np.float32)
    whole[box] = np.array(T, np.float32)[tone]
    cv.put(mask, whole, m)
    for zone, k in ((dark, 3), (light, 1)):
        for pts in [zone] if zone and len(zone[0]) == 2 and not hasattr(zone[0][0], "__len__") else zone or ():
            _lay(cv, _cells(cv, _rounded(pts, 1.0)) & mask, k, m, decal=True)
    if hasattr(glint, "__len__"):
        for pts in glint:
            thread(cv, pts, m, 0, clip=mask)
    elif glint:
        glints(cv, mask, m)
    return mask


def tuf(cv, shape, m, shade=0, seed=1, bite=1.0, lit=0.2, under=0.2, pits=1.0, glint=1, light=None, dark=None, holes=(), folds=(), soft=0.7):
    """THE SIGN, its hard half: limestone the water laid down drop by drop and gnawed since: a shell, a crust, a vault's hat, a curtain, a blade, a bowl. Never a straight edge of more than 9 pixels without a
    notch (`bite`: their size, 1 pixel; 0: none, the blades of a Tirecoque alone), always at the same places of the piece, `seed` moves them; small burst cups (`pits`), a clear band that
    dripped in scallops. `shape`, `light`, `dark`, `shade`, `glint`, `holes` (the gaps of a curtain: the void shows): as `flesh`; `folds`: lines [(x, y), ...] that run down it, each a dark groove and
    its clear lip. Lay it ON the flesh: the notches show the flesh, the frontier is sharp. Returns its mask."""
    rims, mask = _wet(cv, shape, soft, holes)
    if not mask.any():
        return mask
    size, r = mask.shape, cv._r(0.95 * bite)

    def on(q):
        i, j = int(q[1] * cv.R), int(q[0] * cv.R)
        return 0 <= i < size[0] and 0 <= j < size[1] and mask[i, j]
    cups = []
    areas = [sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(rim, rim[1:] + rim[:1])) / 2.0 for rim in rims]
    for rim, flat in zip(rims, areas) if bite else ():
        go = 2.5 + seed % 3
        for i, (a, b) in enumerate(zip(rim, rim[1:] + rim[:1])):
            ln = math.hypot(b[0] - a[0], b[1] - a[1])
            while go < ln:
                x, y = lerp2(a, b, go / ln)
                k = (0.5 if flat > 0 else -0.5) / ln
                nx, ny = (b[1] - a[1]) * k, -(b[0] - a[0]) * k  # half a pixel out: the true edge
                q = cv.T((x + 0.5 + nx, y + 0.5 + ny))
                if not on(cv.T((x + 0.5 + 3 * nx, y + 0.5 + 3 * ny))) and on(cv.T((x + 0.5 - 5 * nx, y + 0.5 - 5 * ny))):  # on the outside, and not through a thin piece
                    cups.append((q, r * (1.0, 0.75, 1.25)[len(cups) % 3]))
                go += (5, 8, 6, 9, 7)[(len(cups) + seed) % 5]
            go -= ln
    for q, k in cups:
        box = _window(cv, [q], k + 1)
        mask[box] &= np.hypot(cv.px[box] - q[0], cv.py[box] - q[1]) > k
    _tint(cv, mask, m, shade, seed, lit, under, 0, light, dark, 1)
    pts, area = [p for rim in rims for p in rim], sum(abs(a) for a in areas)
    inner = mask & _moved(mask, 2, 0, cv) & _moved(mask, -2, 0, cv) & _moved(mask, 0, 2, cv) & _moved(mask, 0, -2, cv)
    rng, at_ = np.random.default_rng(seed), []
    for i, (u, v, *way) in enumerate(rng.random((int(pits * area / 35) if area >= 20 else 0, 5))):  # placed from its own corners: they turn with it
        u, v = (u, v) if u + v <= 1 else (1 - u, 1 - v)
        a, b, c = (pts[int(k * len(pts))] for k in way)
        q = tuple(a[k] + u * (b[k] - a[k]) + v * (c[k] - a[k]) + 0.5 for k in (0, 1))
        if any(math.hypot(q[0] - p[0], q[1] - p[1]) < 4.5 for p in at_):
            continue
        at_.append(q)
        q = _snap(cv.T(q), 1)
        at = min(max(int(q[1] * cv.R), 0), size[0] - 1), min(max(int(q[0] * cv.R), 0), size[1] - 1)
        if inner[at]:
            here = int(m.quantise(cv.inten[at]))
            if i % 2 == 0:  # its lower lip in the light
                _pit(cv, (q[0], q[1] + 1), 0.56, m, max(1, here - 1), mask)
            _pit(cv, q, 0.56, m, min(4, here + 1 + (i % 2 == 0 and here < 3)), mask)
    for pts in folds:
        thread(cv, [(x + 1, y) for x, y in pts], m, 1 + shade, clip=mask)
        thread(cv, pts, m, 3 + (shade > 0), clip=mask)
    if hasattr(glint, "__len__"):
        for pts in glint:
            thread(cv, pts, m, 0, clip=mask)
    elif glint:
        glints(cv, mask, m)
    return mask


def growth(cv, mask, c, m, radii, tone=3):
    """Growth lines: arcs of 1 pixel around `c` (the hinge of a valve, the root of a blade), `radii` pixels away, on `mask` alone (what the piece returned)."""
    q = cv.T(c)
    cv.part(line=False)
    d = np.hypot(cv.px - q[0], cv.py - q[1])
    for r in radii:
        _lay(cv, mask & (np.abs(d - cv._r(r)) < 0.5), tone, m, decal=True)


def pores(cv, pts, m, tone=4):
    """INSTEAD OF EYES: three dots of 1 pixel in a broken line (four for the guardian), the px of the style sheet, never two neighbours on the same row (once moved, turned and rounded: it stops the build), no white, no gleam, and never close to the
    heart. This region has NO eye: neither `eye` nor `bead` here. `m`: P.flesh (P.tuf on a bowl)."""
    rows = [math.floor(cv.T((x + 0.5, y + 0.5))[1]) for x, y in pts]
    if len(pts) < 5 and any(a == b for a, b in zip(rows, rows[1:])):
        fail("pores %s: two neighbours fall on the same row of pixels %s and look like eyes: move them with the same ROUNDED y as the body" % (pts, rows))
    cv.part(line=False)
    for x, y in pts:
        _dot(cv, cv.T((x + 0.5, y + 0.5)), 0.5, m, tone, decal=True)


def _even(pts, n=8):
    """`n` + 1 points evenly along a line of points."""
    ls = np.cumsum([0.0] + [math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(pts[:-1], pts[1:])])
    return [(float(np.interp(s, ls, [p[0] for p in pts])), float(np.interp(s, ls, [p[1] for p in pts]))) for s in np.linspace(0, ls[-1], n + 1)]


def gills(cv, plumes, up, m, w=(2, 1), tones=(1, 2), out=None, sway=0.0, teeth=3.0):
    """THE CREST of this region: its gills, two soft plumes always together, on ONE side of the beast, of unequal lengths. `plumes`: one (lying, erect) per plume, the T of the style sheet as they
    are (two or three points each, not always as many); `up`: 0 lying and slack along the body (never hanging in the void behind it), 0.5 half way, 1 erect and full of blood, thicker, a tone clearer:
    in EVERY telegraph, reached before its last frame. `w`, `tones`: one per plume, taken in turn (a pair (lying, erect) for one that thickens; the guardian's eight, flat along its edge: w=((2, 4),), tones=(2, 1), teeth=0); a tooth of 1 pixel every `teeth` on the outer side,
    found from the drawing (behind, then above; `out` 1 or -1: the right or the left of the way to the tip); `sway`: pixels the tips drift. `m`: P.gill. Before or after the body, as the sheet says. Returns the tips."""
    tips = []
    full = max(0.0, min(1.0, 2 * up - 1))
    for i, (lie, stand) in enumerate(plumes):
        pts = [lerp2(a, b, up) for a, b in zip(_even(lie), _even(stand))]
        for _ in range(2):  # no angle in a soft stem
            pts = [pts[0]] + [lerp2(b, lerp2(a, c, 0.5), 0.5) for a, b, c in zip(pts, pts[1:], pts[2:])] + [pts[-1]]
        n = len(pts) - 1
        thick = w[i % len(w)]
        thick = _px(thick[0] + (thick[1] - thick[0]) * up) if hasattr(thick, "__len__") else thick
        tone = max(0, tones[i % len(tones)] - (up >= 0.75))
        o = 0.5 if _px(thick) % 2 else 0.0
        pts = [(x + o + sway * (j / n) ** 2, y + o) for j, (x, y) in enumerate(pts)]
        ln = sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(pts[:-1], pts[1:]))
        dx, dy = pts[-1][0] - pts[0][0], pts[-1][1] - pts[0][1]
        side = out or (1 if dy + 0.3 * dx > 0 else -1)  # its normal (-dy, dx) or (dy, -dx) that looks behind, then up
        cv.part()
        if cv.R == 1 and thick <= 1:
            for a, b in zip(pts[:-1], pts[1:]):
                cv.tline(a, b, m, inten=T[tone])
        else:
            r = thick / 2.0 - (0.05 if cv.R == 1 else 0.0)
            _near(cv, pts, thick + 1)[0].tchain(pts, [r * (1 + 0.15 * full * (cv.R > 1)) * (1 - 0.35 * (j / n) ** 2) if thick > 1 else 0.5 for j in range(n + 1)], m, flat=T[tone])
        for s in np.arange(2.0, ln - 0.4, teeth) if teeth else ():  # the teeth, longer once full
            k = min(n - 1, int(s / ln * n))
            a, b = pts[k], pts[k + 1]
            d = math.hypot(b[0] - a[0], b[1] - a[1]) or 1.0
            p = lerp2(a, b, s / ln * n - k)
            nx, ny = -side * (b[1] - a[1]) / d, side * (b[0] - a[0]) / d
            tip = thick / 2.0 + 0.5 + 0.6 * full * (cv.R > 1)
            if cv.R == 1:
                _dot(cv, cv.T((p[0] + nx * tip, p[1] + ny * tip)), 0.5, m, tone)
            else:
                _near(cv, (p,), tip + 2)[0].tcapsule(p, (p[0] + nx * tip + 0.5 * (b[0] - a[0]) / d, p[1] + ny * tip + 0.5 * (b[1] - a[1]) / d), 0.55, 0.32, m, flat=T[tone])
        tips.append(pts[-1])
    return tips


def _cross(cv, q, hx, hy, m, clip):
    for s in (-1, 1):
        cv.capsule((q[0] - hx, q[1] - s * hy), (q[0] + hx, q[1] + s * hy), 0.5, 0.5, m, flat=T[0], decal=True, clip=clip)


def pouches(cv, at, r, m, side=1, pulse=0.0, crack=False):
    """THE HEART of a creature of the Lacs, always its lightest pixels: a BEAN of coral, a big pocket and, low on one side, a small one that sticks out of it, as a true heart seen through the skin; never a disc, and its dark rim does NOT go round it
    (a clear disc ringed with dark is an eye): it is the same shape 1 pixel behind and below. The contract of `heart`, `gauge`, `fulgurite`, `core` (never those here): `m` is P.coral; `at`: the top left PIXEL of the big pocket (the E "cœur, grande poche" of the
    style sheet), `r` its size: its width in whole pixels, 5 to 8 (it is one pixel less high), or (width, height); the small one in front of it (`side`=1) or behind (-1). Pixel-true and never tilted. `pulse`: 0 at rest (ff9a8c, its wide clear middle), 0.5 SWOLLEN (1 pixel more on every
    side, the colours of rest), 0.75 HOT (as big, all ffe6df), 1 the BLOW (as big, all white): there, and only there, a rim 2a2430 all around; -0.5 dull (no clear middle), -1 out (2c1f26, from frame 2 of the death). `crack`: a white cross (frame 1 of the death).
    Draw the vein first: it ends under it. Returns its mask, its rim included."""
    lv, (w, h) = _charge(pulse), r if hasattr(r, "__len__") else (r, r - 1)
    s = 4 if w > 7 else 3  # the small pocket
    q = cv.T((at[0] + w / 2.0, at[1] + h / 2.0))
    x, y = _snap(q, w)[0] - w / 2.0, _snap(q, h)[1] - h / 2.0  # the corner of the big pocket on the canvas, then of the small one
    a, b = (x + w - s + 1 if side > 0 else x - 1), y + h - s + 1

    def oval_(x0, y0, wd, ht, g, dx=0, dy=0):
        rx, ry = wd / 2.0 + g, ht / 2.0 + g
        return ((cv.px - x0 - wd / 2.0 - dx) / rx) ** 2 + ((cv.py - y0 - ht / 2.0 - dy) / ry) ** 2 <= (1.06 if cv.R == 1 else 1.0)

    def bean(g, dx=0, dy=0):
        return oval_(x, y, w, h, g, dx, dy) | oval_(a, b, s, s, g, dx, dy)
    grow = 1 if lv >= 2 else 0
    body = bean(grow)
    full = body | (bean(grow + 1) if lv >= 3 else bean(grow, -1, 1))
    cv.part(line=False)
    if lv == -2:
        return _lay(cv, full, 4, m)
    _lay(cv, full, 0 if lv >= 3 else 3, PAL["lacs"].rim if lv >= 3 else m)
    _lay(cv, body, {-1: 2, 0: 2, 1: 2, 2: 2, 3: 1, 4: 0}[lv], m)
    if 0 <= lv < 3 and not crack:  # its clear middle, against its top edge
        top = 1 if w == 7 else 0
        _lay(cv, oval_(x + 1, y + top, w - 2, h - 1 - top, grow) & body, 1, m)
    if crack:
        _cross(cv, (x + 0.5 * w + 0.15 * w * side, y + 0.5 * h + 0.15 * w), 0.4 * w + 0.5, 0.4 * w + 0.5, m, body)
    return full


def almond(cv, c, r, m, ribs, rib_m, pulse=0.0, crack=False, w=2.0):
    """THE HEART of the guardian: a standing almond of coral behind bars of flesh, the contract of `pouches`. `c`, `r`: its middle and (rx, ry), its dark rim included: the first two members of `oval` of the sheet's rim; `ribs`:
    the T of its three ribs, laid over it at every pulse (they are what keeps it from being an eye: never without them), `w` pixels thick, in `rib_m` (P.flesh) tone 3. Pixel-true. Returns its mask."""
    lv, (rx, ry) = _charge(pulse), r
    q = cv.T(c)
    q = _snap(q, _px(2 * rx))[0], _snap(q, _px(2 * ry))[1]
    if lv >= 2:
        rx, ry = rx + 1, ry + 1

    def win(g):
        v = np.abs(cv.py - q[1]) / (ry + g)
        return (np.abs(cv.px - q[0]) <= (rx + g) * np.sqrt(np.clip(1 - v ** 1.8, 0, 1))) & (v < 1)
    cv.part(line=False)
    full = win(0)
    _lay(cv, full, 4 if lv == -2 else 0 if lv >= 3 else 3, PAL["lacs"].rim if lv >= 3 else m)
    if lv > -2:
        _lay(cv, win(-1), {-1: 2, 0: 2, 1: 2, 2: 2, 3: 1, 4: 0}[lv], m)
        if 0 <= lv < 3 and not crack:
            v = (cv.py - q[1]) / ry
            _lay(cv, win(-0.45 * rx) & (cv.px < q[0] + (0.3 - 0.12 * np.cos(5 * v)) * rx), 1, m)
        if crack:
            _cross(cv, q, 0.45 * rx, 0.5 * ry, m, full)
    for pts in ribs:
        cv.part(line=False)
        o = 0.5 if _px(w) % 2 else 0.0
        cv.tchain([(x + o, y + o) for x, y in pts], [w / 2 - 0.05 * (cv.R == 1)] * len(pts), rib_m, flat=T[3])
    return full


def pearl(cv, c, r, m, dull=False, split=False, turn=0.0):
    """A cave pearl (`m`: P.nacre): `r` one number or (rx, ry), its upper half clearer, a broken gleam on top, two growth lines, off centre, against its rear edge, that roll with `turn` (turns). `r`=1: the 2x2 pearls
    of a death. `dull`: the light has left it; `split`: cracked. Never a pupil, never the heart ON it: beside it. Returns its mask."""
    rx, ry = r if hasattr(r, "__len__") else (r, r)
    dx, dy = max(1, _px(2 * cv._r(rx))), max(1, _px(2 * cv._r(ry)))
    q = cv.T(c)
    q = _snap(q, dx)[0], _snap(q, dy)[1]
    cv.part()
    mask = cv.ellipse(q, dx / 2.0, dy / 2.0, m, flat=T[3 if dull else 2])
    if min(dx, dy) < 5:
        if not dull:
            _lay(cv, mask & (cv.py < q[1]), 1, m, decal=True)
        return mask
    x, y = (cv.px - q[0]) / (dx / 2.0), (cv.py - q[1]) / (dy / 2.0)
    if not dull:
        _lay(cv, mask & (y < 0.12 + 0.12 * np.sin(3 * x)) & (np.hypot(x, y) < 0.86), 1, m, decal=True)
        for a, b in ((-0.42, 0.12), (0.34, 0.5)):
            _lay(cv, mask & (np.abs(cv.py - math.floor(q[1] - 0.29 * dy) - 0.5) < 0.5) & (cv.px >= _px(q[0] + a * dx / 2)) & (cv.px < max(_px(q[0] + b * dx / 2), _px(q[0] + a * dx / 2) + 1)), 0, m, decal=True)
    s, t = math.sin(TAU * turn), math.cos(TAU * turn)
    u, v = x * t + y * s, -x * s + y * t
    for off in (0.0, 0.55)[:1 if min(dx, dy) < 9 else 2]:  # its growth lines, off centre, against its rear edge: a ring in the middle is a pupil, a line under the gleam a smile
        d = np.hypot(u - off, v)
        for lit in (True, False):
            _lay(cv, mask & (np.abs(d - 0.7) * min(dx, dy) / 2 < 0.5) & (u < off) & (v < 0.12) & (u < off - 0.12) & ((y < 0.12 + 0.12 * np.sin(3 * x)) == lit), 4 if dull else 2 if lit else 3, m, decal=True)
    if split:
        cv.part(line=False)
        for a, b in (((0.05, -1.0), (-0.18, -0.35)), ((-0.18, -0.35), (0.16, 0.2)), ((0.16, 0.2), (-0.05, 1.0))):
            cv.capsule((q[0] + a[0] * dx / 2, q[1] + a[1] * dy / 2), (q[0] + b[0] * dx / 2, q[1] + b[1] * dy / 2), 0.5, 0.5, m, flat=T[4], decal=True, clip=mask)
    return mask


def strand(cv, a, ln, m, bead_m, r=2.0, sway=0.0, shade=0):
    """A stiff thread that hangs from the PIXEL `a`, `ln` pixels long, a `pearl` of `bead_m` (P.nacre) at its end (`r`=0: none, a filament), swung by `sway` pixels (its pearl lags: sway(i, n, -0.15)).
    Threads of one beast: never two of the same length. Returns the middle of the pearl."""
    pts = [(a[0] + sway * (k / 4.0) ** 1.5, a[1] + ln * k / 4.0) for k in range(5)]
    thread(cv, pts, m, 2 + shade, decal=False)
    end = pts[-1][0] + 0.5, pts[-1][1] + r
    if r:
        pearl(cv, end, r, bead_m)
    return end


def airhole(cv, pts, m, fill=0.0, line=True):
    """The air a beast carries: a window of VOID through what is drawn (`pts`: the EFFACE of the style sheet, a long curved slit: round, it would be an eye; under 4 pixels high the outline fills it), and the water that holds it (`m`: P.water): a gleam under its upper edge, a dark wall at its lower one (`line`). `fill` 0..1: it fills with pale water from below (a telegraph). Draw it right after the flesh."""
    hole = _cells(cv, _rounded(pts, 1.0))
    if not hole.any():
        return hole
    cv.erase(hole)
    wall = PAL["lacs"].solid(m)
    y0, y1 = ((f(np.nonzero(hole.any(1))[0]) + d) / cv.R for f, d in ((min, 0), (max, 1)))
    x0, x1 = ((f(np.nonzero(hole.any(0))[0]) + d) / cv.R for f, d in ((min, 0), (max, 1)))
    cv.part(line=False)
    if fill > 0:
        top = _px(y1 - fill * (y1 - y0))
        _lay(cv, hole & (cv.py > top), np.where(cv.py < y0 + 0.75 * (y1 - y0), 0, 1), wall)
    elif line:
        ny = _face(cv, hole)[1]
        ring = hole & ~(_moved(hole, 0, 1, cv) & _moved(hole, 0, -1, cv) & _moved(hole, 1, 0, cv) & _moved(hole, -1, 0, cv))
        _lay(cv, ring & (ny < -0.3) & (cv.px < x0 + 0.72 * (x1 - x0)), 0, wall)
        _lay(cv, ring & (ny > 0.3) & (cv.px > x0 + 0.3 * (x1 - x0)), 1, wall)
    return hole


def basin(cv, pts, m, water, level=1.0, ang=0.0, shade=0, seed=1, bite=1.0):
    """A bowl of tuf (`pts`: the polygon of the style sheet, its brim level) and what it holds: `level` 0 empty (its dark bottom shows), 1 a line of water below its lip (in between: it spreads), more: it swells over the brim by `level` - 1 pixels, pale, and
    about to spill. `ang`: it tips over round the middle of its brim (> 0: forward), its water gathers at the low end of its brim, never a slanting slab: `level` 1 to 2, and a `trickle` from that end. Empty the lower one, fill the next: `level` = windup(i, n). Returns (its mask, the two ends of its brim: where a `trickle` or a `tear` of P.water leaves)."""
    y = min(p[1] for p in pts)
    xs = [p[0] for p in pts if p[1] <= y + 1]
    a, b, c = min(xs), max(xs), ((min(xs) + max(xs)) / 2.0, y)
    W, tipped = PAL["lacs"].solid(water), abs(ang) > 0.08
    mask = tuf(cv, turned(pts, c, ang), m, shade=shade, seed=seed, bite=bite, glint=0, pits=0.7)
    if level > 1 and not tipped:
        k = level - 1
        cv.part(line=False)
        _lay(cv, _cells(cv, turned([(a + 2, y), (a + 3 + k, y - k), (b - 3 - k, y - k), (b - 2, y)], c, ang)), 0, W)
    o = 1 if level <= 1 else 0
    cut = 0.5 * (b - a - 4) * (1 - level) if 0 < level < 1 else 0  # it spreads as it fills
    low = 0.6 * (b - a) if tipped else 0.0  # what it leaves dry, up there
    line = turned([(a + 2 + max(cut, low * (ang > 0)), y + o), (b - 2 - max(cut, low * (ang < 0)), y + o)], c, ang)
    if level < 1:  # its bottom shows
        thread(cv, turned([(a + 2, y + o), (b - 2, y + o)], c, ang), m, 3, clip=mask)
    if level > 0:
        thread(cv, line, W, 1 if level <= 1 else 0, clip=mask)
    if level <= 1:  # its lip, in the light, broken
        for u, v in ((0.0, 0.22), (0.3, 0.62), (0.72, 1.0)):
            thread(cv, turned([(_px(a + (b - a) * u), y), (_px(a + (b - a) * v), y)], c, ang), m, 1 if shade < 2 else 2, clip=mask)
    ends = turned([(a, y), (b, y)], c, ang)
    return mask, (ends[0], ends[1])


def gours(cv, c, w, h, m, steps=3, water=None, fill=0.0, seed=1, shade=0):
    """The little steps water builds: `steps` rims of tuf one before the other on the ground, `c` the middle of their foot (a line of the frame: its bottom), `w` wide, `h` high, each in long uneven scallops, lit on its edge, one line of shade under it: the foot of the guardian, a crust
    that grew where a beast stands. `fill` 0 at rest, up to 1: water (`water`: P.water) rises in them, in the telegraph that asks for it and nowhere else. Returns the mask of all of it."""
    whole, foot = np.zeros(cv.mat.shape, bool), cv.T(c)
    rng = np.random.default_rng(seed)
    for k in reversed(range(steps)):  # the highest one first, behind
        top, low, half = (foot[1] - _px(h * (k + 1.0) / steps), foot[1] - _px(h * k / float(steps)), w / 2.0 * (1 - 0.13 * k))
        u = cv.px - _px(foot[0] + (0.03 * w if k % 2 else 0.0))
        cups = np.cumsum(rng.integers(11, 18, max(1, int(2 * half / 11)))) - half - 5  # long uneven scallops: even and short, the steps are a striped carpet
        near = np.min([np.abs(u - _px(p)) for p in cups], 0)  # how far from the notch between two of them
        end = np.clip((half - np.abs(u)) / max(1.5, 0.9 * (low - top)), 0, 1)  # its shores come down
        d = cv.py - (top + 1.2 * np.clip(1.6 - near, 0, 1) + (1 - end ** 0.6) * (low - top) * (k + 0.9))
        mask = (np.abs(u) <= half) & (d >= 0) & (cv.py <= foot[1])
        cv.part(line=k == steps - 1)
        _lay(cv, mask, np.where(cv.py > low - 1, np.where(d < 1, 2, 4), np.minimum(4, np.where(d < 0.45 * (low - top), 1, 2) + shade * (d >= 1))), m)  # one line of shade, whole, under each
        if water is not None and fill > 0:
            _lay(cv, mask & (d >= 1) & (d < 1 + max(1.0, fill * 1.5)) & (cv.py <= low - 1) & (np.abs(u) < half - 3) & (near > 2.5), 0 if fill >= 0.6 else 1, water, decal=True)
        elif k == steps - 1:
            glints(cv, mask, m)
        whole |= mask
    return whole


def tear(cv, a, t, m, r=1.0, fall=8.0):
    """A drop that forms under the PIXEL `a`, swells, hangs by a neck, lets go and falls `fall` pixels: `t` 0..1 (it hangs until 0.55, gone after 1), a loop of an idle (t = i / n) or the milk that swells under a belly (0.5 held, `r` growing). `m`: P.water,
    P.solid(P.water) or P.flesh for a heavy one with its outline."""
    if t <= 0.05 or t > 1:
        return
    x, y = a[0] + 0.5, a[1] + 1.0
    k = min(1.0, t / 0.45)
    drop = 0.0 if t < 0.55 else fall * ((t - 0.55) / 0.45) ** 1.6
    rr = max(0.5, r * (0.4 + 0.6 * k))
    c = (x, y + rr * (0.4 + 0.8 * k) + drop)
    cv.part(line=m.outline is not None)
    if t < 0.55:
        cv.tcapsule((x, y - 0.5), c, 0.5, rr * 0.6 if rr > 1 else 0.5, m, flat=T[1])
    elif rr > 1:
        cv.tcapsule((x, c[1] - 1.8 * rr), c, 0.4, rr * 0.7, m, flat=T[1])
    if r >= 2:
        q = _snap(cv.T(c), _px(2 * rr))
        mask = cv.disc(q, _px(2 * rr) / 2.0, m, flat=T[1])
        _lay(cv, mask & (cv.py < q[1] - 0.45 * rr) & (cv.px < q[0]), 0, m, decal=True)
    else:
        _dot(cv, cv.T(c), rr, m, 0)


def bubble(cv, c, r, m, pop=0.0, tone=0, gleam=None):
    """A bubble of air: a ring of 1 pixel, `r` one number or (rx, ry), empty inside, its gleam at the top left (`gleam`: a material, P.flare for a shot). `pop` 0..1: it opens and flies to pieces. `m`: P.water, P.solid(P.water) on a shot. Returns the mask of its inside."""
    rx, ry = r if hasattr(r, "__len__") else (r, r)
    q = cv.T(c)
    q = _snap(q, _px(2 * rx))[0], _snap(q, _px(2 * ry))[1]
    rx, ry = rx + 1.5 * pop, ry + 1.5 * pop
    x, y = cv.px - q[0], cv.py - q[1]
    out = (x / rx) ** 2 + (y / ry) ** 2 <= 1
    inn = (x / max(0.1, rx - 1)) ** 2 + (y / max(0.1, ry - 1)) ** 2 <= 1
    ring = out & ~inn
    if pop > 0:
        ring &= np.sin(5 * np.arctan2(y, x) + 1.0) > 2 * pop - 1
    cv.part(line=False)
    _lay(cv, ring, np.where(y > 0.45 * ry, min(4, tone + 1), tone), m)
    if not pop and min(rx, ry) >= 3:
        for d in ((-0.42, -0.36), (-0.12, -0.5)):
            _dot(cv, (q[0] + d[0] * rx, q[1] + d[1] * ry), 0.5, gleam or m, 0)
    return inn


def tidemark(cv, c, w, m, h=4.0, seed=1):
    """What the water leaves on the ground once it has gone: a ring of tuf 1 pixel thick, a flat ellipse `w` wide, `h` high standing on `c` (the middle of its foot), gnawed in two or three places, its near edge clearer.
    Under every death (`ebb` lays it). `m`: P.tuf, P.bare(P.tuf)."""
    q, a, b = cv.T(c), cv._r(_px(w)) / 2.0 + 0.4 * (cv.R > 1), cv._r(h) / 2.0  # finer, its ends are points: a little longer
    x, y = cv.px - _snap(q, _px(w))[0], cv.py - (_px(q[1]) - b)
    whole = (x / a) ** 2 + np.abs(y / b) ** 3 <= 1
    ring = whole & ~(_moved(whole, 1, 0, cv) & _moved(whole, -1, 0, cv) & _moved(whole, 0, 1, cv) & _moved(whole, 0, -1, cv))
    u = ((np.floor(x) + 0.5) / a * 5.0 + 0.37 * seed + 0.9 * (y > 0)) % 3.0  # its gaps, on whole pixels
    cv.part(line=False)
    return _lay(cv, ring & ~((u > 1.2) & (u < 1.2 + 9.0 / a) & (np.abs(x) < 0.8 * a)), np.where(y > 0, 1, 2), m)


def _ink(img):
    """Where the finished frame `img` shows its outline, and that colour (in label mode: the outline's label)."""
    best = None
    for col in [(0, raster.LABEL_G, raster.LABEL_B)] if LABELS.on else [LINES["conduits"][:3], OUTLINE[:3], LINES["sables"][:3], LINES["forge"][:3], LINES["lacs"][:3]]:
        sel = (img[..., :3] == np.array(col, np.uint8)).all(-1) & (img[..., 3] > 0)
        if best is None or sel.sum() > best[0].sum():
            best = (sel, col)
    return best


def _under(img, alpha, col):
    """`img` over a flat layer of `col` as opaque as `alpha`."""
    out = np.zeros_like(img)
    out[..., :3], out[..., 3] = col, alpha
    return paste(out, img, 0, 0)


def heavy(img, w=1, m=None):
    """The finished frame with an outline `w` pixels thicker (a guardian of the Conduits, a great mouth); what has no outline (steam,
    a light) gets none. Leave as many empty pixels around the drawing. `m`: a halo of its tone 2 around the outline instead
    (w=2, P.flare: the amber beast that fires)."""
    sel, col = _ink(img)
    if m is not None and not LABELS.on:
        col = m.ramp[2][:3]
    return _under(img, raster._disc_max(np.where(sel, img[..., 3], 0), w * Canvas.SCALE), col)


# ------------------------------------------------------------------ animation
def breath(i, n):
    """0 -> 1 -> 0 over a loop of `n` frames (a breath, a pulse, a bob)."""
    return 0.5 - 0.5 * math.cos(TAU * i / n)


def sway(i, n, phase=0.0):
    """-1..1 over a loop of `n` frames (a sway, a wave: `phase` in turns shifts it)."""
    return math.sin(TAU * (i / n + phase))


def windup(i, n):
    """The anticipation of a telegraph of `n` frames: 0 -> 1, eased (frame 0 has already moved)."""
    return smooth((i + 1) / n)


def strike(i, n, hit=1):
    """The blow of an attack of `n` frames: from -1 (wound up, where `windup` ended) through +1 at frame `hit`
    (put the `hit` / `fire` event there), then back towards 0."""
    if i < hit:
        return -1.0 + 2.0 * (i + 1) / (hit + 1)
    return 1.0 - smooth((i - hit) / (n - hit))


def blink(i, n, at=-2):
    """The eye's `open` over an idle of `n` frames: closed on one frame (`at`), open on the others."""
    return 0.0 if i == at % n else 1.0


def gait(step, phase=0.0, stride=2.0, lift=1.5):
    """Where a walking foot is, (dx, dy) from its rest: `step` = TAU * i / n (None: standing), `phase` shifts the
    leg (PI for the opposite one). It touches the ground in front when step + phase = PI: `footstep` there."""
    if step is None:
        return 0.0, 0.0
    return -stride * math.cos(step + phase), -lift * max(0.0, math.sin(step + phase))


def holds(n, first=0.1, last=0.2):
    """The durations of `n` frames that slow down, from `first` to `last` seconds (a telegraph, a death)."""
    return [round(first + (last - first) * (i / max(1, n - 1)) ** 2, 3) for i in range(n)]


def flash(img, amount=0.6, color=(255, 255, 255)):
    """The frame lit towards `color` (a hurt flash), the outline kept dark. At any scale."""
    if LABELS.on:  # hitparts.py reads the parts in the colours: only the shape may change
        return img.copy()
    rgb = img[..., :3].astype(np.float32)
    line = next((LINES[k][:3] for k in ("sables", "forge", "lacs") if LINES[k][:3] == _ink(img)[1]), OUTLINE[:3])
    k = amount * np.clip(np.abs(rgb - np.array(line, np.float32)).max(-1) / 48.0, 0, 1) * (img[..., 3] > 0)
    k = k[..., None]
    out = img.copy()
    out[..., :3] = np.clip(rgb * (1 - k) + np.array(color[:3], np.float32) * k + 0.5, 0, 255)
    return out


def shift(img, dx, dy):
    """The frame moved by whole frame pixels (prefer the canvas's `offset`: it also takes fractions)."""
    return raster.shift(img, int(round(dx * Canvas.SCALE)), int(round(dy * Canvas.SCALE)))


def fade(img, k):
    """The frame at `k` of its opacity (0.3 .. 1): the end of a death drawn piece by piece, steam seen through (0.65, with
    `over`)."""
    out = img.copy()
    if not LABELS.on:  # hitparts.py wants the shape only
        out[..., 3] = np.round(out[..., 3] * k).astype(np.uint8)
    return out


def over(img, *tops):
    """Finished frames laid one over the other, `img` at the back: `over(body, fade(steam, 0.65))`; or a group that turns
    and falls on its own, drawn on its own `TCanvas(W, H, rot=, center=, offset=)`."""
    out = img.copy()
    for top in tops:
        paste(out, top, 0, 0)
    return out


def dissolve(img, t, m, seed=1, rise=8.0, count=28, life=0.45):
    """The death in spores, one frame: at `t` (0..1) the frame crumbles from the top, the same draw at every `t`
    and every scale, while spores of the light `m` rise from where it crumbled. Never empty: spores linger."""
    s = Canvas.SCALE
    H, W = img.shape[0] // s, img.shape[1] // s
    solid = img[..., 3] >= 128
    ys = np.nonzero(solid.any(1))[0]
    if not len(ys):
        return img.copy()
    rng = np.random.default_rng(seed)
    y0, y1 = _px(ys.min() / s), _px((ys.max() + 1) / s)  # whole pixels: the same bounds as the x1
    order = np.clip((np.arange(H)[:, None] + 0.5 - y0) / max(1.0, y1 - y0), 0, 1)
    thr = (0.08 + 0.72 * (0.45 * rng.random((H, W)) + 0.55 * order)).astype(np.float32)  # when each pixel goes
    out = flash(img, 0.45 * t, m.ramp[2])
    if s == 1:
        out[thr <= t] = 0
    else:  # finer: the same draw read between the pixel centres, the holes' edges soft
        fine = np.asarray(Image.fromarray(thr).resize((W * s, H * s), Image.BILINEAR))
        out[..., 3] = np.round(out[..., 3] * np.clip((fine - t) * 24.0 + 0.5, 0, 1)).astype(np.uint8)
    cv = Canvas(W, H)
    cv.part(line=False)
    born = 0
    for u, v, w in rng.random((count * 16, 3)):  # the first `count` draws well inside the drawing (so at every scale)
        x, y = 1 + int(u * (W - 2)), 1 + int(v * (H - 2))
        if born == count or not all(solid[int((y + 0.5 + b) * s), int((x + 0.5 + a) * s)]
                                    for a, b in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1))):
            continue
        born += 1
        age = (t - float(thr[y, x])) / life
        if 0.0 <= age < 1.0:
            _dot(cv, (x + 0.5 + (2 * w - 1) * 3.0 * age, y + 0.5 - rise * age * (0.6 + 0.8 * w)), 0.5, m,
                 min(3, int(age * 4)))
    out = paste(out, cv.render(outline=False), 0, 0)
    if not out[..., 3].any():  # a boss's hit parts need a drawing on every frame
        _dot(cv, (W / 2.0, (y0 + y1) / 2.0), 0.5, m, 3)
        out = cv.render(outline=False)
    return out


def spore_death(img, n, m, seed=1, **kw):
    """The end of a death clip: `n` frames in which the frame `img` (the creature collapsed) crumbles into
    spores of the light `m`."""
    return [dissolve(img, (k + 1) / n, m, seed, **kw) for k in range(n)]


def tremble(i, n, last=2, amp=1.0):
    """The shiver under pressure at the end of a telegraph of `n` frames: 0, then -amp / +amp on its `last` frames
    (add it to `dx`)."""
    return 0.0 if i < n - last else amp * (1 if (n - i) % 2 else -1)


def ripple(i, n, k, count):
    """A wave through the `count` segments of a body (sleeves, plates, legs), from k = 0 (the tail) to the head: how
    much segment `k` rises or swells, 0..1, on frame `i` of a loop of `n`."""
    return max(0.0, math.cos(TAU * (i / n - k / count))) ** 2


def fall_apart(img, t, m, seed=1, pieces=4, spread=4.0, drop=0.0, fade=0.4, puffs=3):
    """The death of a beast of metal, one frame: at `t` (0..1) the frame has come apart into `pieces` that slide away
    by `spread` pixels at most (never out of the frame: keep as many empty columns on each side, or they only sink) and sink
    into the ground (its lowest row). A flyer: `drop`, about how many pixels they fall; it needs 1.3 times as many empty rows
    under it, or its foot is cut by the frame. Puffs of `m` (P.steam) leave the joints; it fades to `fade` of its opacity at
    t = 1. The same cuts at every `t` and scale."""
    s = Canvas.SCALE
    H, W = img.shape[0] // s, img.shape[1] // s
    solid = downsample(img, s)[..., 3] >= 128  # measured on the x1 at every scale: the same bounds, the same cuts
    ys, xs = np.nonzero(solid.any(1))[0], np.nonzero(solid.any(0))[0]
    if not len(ys):
        return img.copy()
    rng = np.random.default_rng(seed)
    x0, x1, y0, y1 = int(xs.min()), int(xs.max()) + 1, int(ys.min()), int(ys.max()) + 1
    draw = rng.random((pieces, 3))
    seeds = [(x0 + (x1 - x0) * (k + 0.25 + 0.5 * a) / pieces, y0 + (y1 - y0) * b) for k, (a, b, _) in enumerate(draw)]
    gy, gx = np.mgrid[0:H * s, 0:W * s]
    gx, gy = (gx + 0.5) / s, (gy + 0.5) / s
    wob = 0.5 * np.sin(gx * 1.3 + gy * 0.9) + 0.5 * np.sin(gy * 1.6 - gx * 0.7)  # torn, not cut with a ruler
    near = np.argmin([np.hypot(gx - a, 0.6 * (gy - b)) + (k % 2) * wob for k, (a, b) in enumerate(seeds)], axis=0)
    col = _ink(img)[1]
    out = np.zeros_like(img)
    left, right = (min(spread * smooth(t), max(0, room - 1)) for room in (x0, W - x1))
    for k, (a, _) in enumerate(seeds):
        low = np.nonzero((solid & (near[s // 2::s, s // 2::s] == k)).any(1))[0]
        if not len(low):
            continue
        part = img.copy()
        part[near != k] = 0
        # its own outline on the fresh cuts, told by the shape alone (never by a colour): the same in label mode
        part = _under(part, np.where(near != k, np.minimum(raster._disc_max(part[..., 3], s), img[..., 3]), 0), col)
        dx = _px(-left + (left + right) * (a - x0) / max(1, x1 - x0))
        fall = drop * (0.7 + 0.6 * draw[k][2]) if drop else max(y1 - 1 - int(low.max()), (y1 - y0) * (0.25 + 0.45 * draw[k][2]))
        part = shift(part, dx, _px(fall * t * t))
        if not drop:
            part[y1 * s:] = 0  # it goes down behind the ground's line
        out = paste(out, part, 0, 0)
    out[..., 3] = np.round(out[..., 3] * (1 - (1 - fade) * smooth((t - 0.45) / 0.55))).astype(np.uint8)
    cv = TCanvas(W, H)
    size = max(1.5, min(7.0, 0.085 * (x1 - x0 + y1 - y0)))
    for k, (a, b) in enumerate(rng.random((puffs, 2))):
        age = t * 1.2 - 0.35 * k / puffs - 0.08
        if age > 0:
            puff(cv, (x0 + (x1 - x0) * (k + 0.2 + 0.6 * a) / puffs, y0 + (y1 - y0) * (0.1 + 0.35 * b) - 8.0 * age), size, m, min(0.95, age), seed + k)
    return paste(out, cv.render(outline=False), 0, 0)


def steam_death(img, n, m, seed=1, **kw):
    """The end of a death clip in the Conduits: `n` frames in which the frame `img` (the creature collapsed, its gauge
    out: pulse = -1) comes apart in pieces of metal and steam. The contract of `spore_death`."""
    return [fall_apart(img, (k + 1) / n, m, seed, **kw) for k in range(n)]


def _bounds(img):
    """(x0, x1, y0, y1) of a finished frame in frame pixels, measured on the x1 at every scale; None if it is empty."""
    solid = downsample(img, Canvas.SCALE)[..., 3] >= 128
    ys, xs = np.nonzero(solid.any(1))[0], np.nonzero(solid.any(0))[0]
    return (int(xs.min()), int(xs.max()) + 1, int(ys.min()), int(ys.max()) + 1) if len(ys) else None


def crumble(img, t, m, seed=1, heap=None, slip=3.0, drop=0.0, fade=0.4, blade=None, lean=0.35):
    """The death of a beast of sand, one frame: at `t` (0..1) the frame has split along its beds, which slide one over the other
    by `slip` pixels at most (never out of the frame), and pours, from the top, into a dune of `m` (P.sandstone) on its lowest row,
    `heap` = (width, height), its size at its fullest (by default from the drawing's). At t = 1 only the flattened dune is left, at `fade`
    of its opacity, one blade of the crest (`blade`: P.salt by default, P.amber) planted in it: never an empty frame. A flyer:
    `drop`, how many pixels the beds fall; no dune then, a rain of grains, the core of one bed and the blade. The same cuts at every `t` and scale."""
    s = Canvas.SCALE
    H, W = img.shape[0] // s, img.shape[1] // s
    box = _bounds(img)
    if box is None:
        return img.copy()
    x0, x1, y0, y1 = box
    rng = np.random.default_rng(seed)
    hb, cx, small = y1 - y0, (x0 + x1) / 2.0, y1 - y0 < 20
    count = 3 if small else min(7, _px(hb / 4.0))
    cuts = np.cumsum(0.7 + 0.6 * rng.random(count))
    cuts = y0 + hb * cuts / cuts[-1]
    go = rng.random(count)
    dry, col = flash(img, 0.4 * smooth(t * 1.5), m.ramp[2]), _ink(img)[1]
    if small and not LABELS.on:  # black cuts would fill so few rows
        col = m.ramp[4][:3]
    gx, gy = np.meshgrid((np.arange(W * s) + 0.5) / s, (np.arange(H * s) + 0.5) / s)
    band = np.clip(np.searchsorted(cuts, gy + 0.4 * np.sin(gx * 0.9 + seed), side="right"), 0, count - 1)
    out = np.zeros_like(img)
    wide = int(np.bincount(band[img[..., 3] >= 128], minlength=count).argmax())
    for k in reversed(range(count)):  # the lowest bed first: the others slide over it
        side = 1 if k % 2 else -1
        gone = np.clip((t - 0.12 - 0.34 * k / count) / 0.5, 0, 1) ** 1.3  # a bed pours by its two ends, the upper ones first
        if drop and k == wide:  # in the air no dune is left: the core of its widest bed is, to the last frame
            gone = min(gone, 0.55)
        half = (x1 - x0) / 2.0 * (1 - gone) + 0.7 * np.sin(gy * 2.1 + k) * (gone > 0)
        away = (band != k) | (np.abs(gx - cx - side * gone * 2) > half)
        if gone >= 1 or away.all():
            continue
        part = dry.copy()
        part[away] = 0
        part = _under(part, np.where(away, np.minimum(raster._disc_max(part[..., 3], s), img[..., 3]), 0), col)  # an outline on the cuts
        room = max(0, (W - x1 if side > 0 else x0) - 1)
        dx = side * min(slip * smooth(t * 1.6) * (0.5 + 0.5 * go[k]), room + 0.5 * (x1 - x0) * gone)
        fall = drop * t * t * (0.7 + 0.6 * go[k]) if drop else (y1 - cuts[k] + hb / count) * 0.7 * smooth(t) * (0.8 + 0.4 * go[k])
        part = shift(part, _px(dx), _px(fall))
        part[(H if drop else y1) * s:] = 0
        out = paste(out, part, 0, 0)
    cv = TCanvas(W, H)
    if not drop:
        w, h = heap or (min(W - 2, max(10, 0.9 * (x1 - x0))), max(min(6.0, 0.6 * hb), min(0.3 * hb, 0.18 * (x1 - x0))))
        grow = smooth((t - 0.15) / 0.6)
        flat = 1.0 - 0.5 * smooth((t - 0.7) / 0.3)
        dw, dh = w * (0.55 + 0.45 * grow), _px(h * grow * flat)  # whole rows: the same dune at every scale
        if t > 0.45:  # behind the crest of the dune: planted in it
            ln = max(4.0, min(0.5 * hb, 1.6 * h + 2.0))
            shard(cv, (cx + 0.1 * w, y1 - 0.45 * dh), -PI / 2 + 0.3, ln, max(1.6, ln * 0.3), blade or PAL["sables"].salt)
        if dh >= 1.2:
            dune(cv, (cx, y1), dw, dh, m, lean=lean, seed=seed)
    elif t > 0.45:
        shard(cv, (cx, min(H - 2, y1 - 2 + drop * t * t)), -PI / 2 + 0.9 * t, max(6.0, min(0.4 * hb, 9.0)), 2.6, blade or PAL["sables"].salt)
    cv.part(line=False)
    ground = H - 1.0 if drop else y1 - 1.0
    for k, (x, y, z) in enumerate(rng.random((max(8, (x1 - x0) // 2), 3))):  # the grains that run down its sides
        age = (t - 0.75 * y) / 0.4
        at = y0 + hb * (0.15 + 0.7 * y) + (ground - y0 - hb * 0.15 * (drop > 0)) * max(0.0, age) ** 2 * (0.6 + 0.4 * z)
        if 0 < age < 1 and at < ground:
            _dot(cv, (x0 + 1 + (x1 - x0 - 2) * x, at), 0.5, PAL["sables"].dust if k % 3 else PAL["sables"].brine, 1 if z > 0.4 else 2)
        elif drop and age >= 1 and k % 2 == 0:  # the last ones, still falling
            _dot(cv, (x0 + 1 + (x1 - x0 - 2) * x, y1 - 1 + (ground - y1) * z), 0.5, PAL["sables"].dust, 1)
    out = paste(out, finish(cv), 0, 0)
    if not LABELS.on:
        out[..., 3] = np.round(out[..., 3] * (1 - (1 - fade) * smooth((t - 0.6) / 0.4))).astype(np.uint8)
    return out


def sand_death(img, n, m, seed=1, **kw):
    """The end of a death clip in the Sables: `n` frames in which the frame `img` (the creature collapsed, its heart out: pulse =
    -1) splits along its beds and pours into a small dune where one blade stands. The contract of `spore_death`."""
    return [crumble(img, (k + 1) / n, m, seed, **kw) for k in range(n)]


def burrow(img, k, m, w=None, h=None, ground=None, spark=None, seed=1, kick=1.0):
    """A dive in the sand, one frame: the finished frame `img` sunk by `k` (0 standing .. 1 gone) behind the ground's line
    `ground` (the frame's foot by default), a mound of `m` (P.sandstone) `w` x `h` where it goes through, a collar of sand thrown
    up (`kick` 0..1.5: its height), and at 1 `spark` (P.fulgur), one point of its heart under the sand. `teleport_out`:
    k 0.25, 0.6, 0.9, 1; `teleport_in`: the way back; a plate of the Queen's gown: on its own frame."""
    s = Canvas.SCALE
    H, W = img.shape[0] // s, img.shape[1] // s
    x0, x1, y0, y1 = _bounds(img) or (W // 4, W - W // 4, H // 2, H)
    ground = H if ground is None else ground
    out = shift(img, 0, _px(k * (ground - y0)))
    out[ground * s:] = 0
    if k >= 1:
        out[:] = 0
    cx = min(max((x0 + x1) / 2.0, 7.0), W - 7.0)
    w = min(w or 0.8 * (x1 - x0), 2 * min(cx, W - cx) - 2)
    h = h or max(2.0, 0.2 * w)
    cv = TCanvas(W, H)
    up = math.sin(PI * min(1.0, 0.15 + 0.85 * k))
    if kick and up > 0.2:
        for side in (-1, 1):  # on both sides of the mound: the beast stays in sight between them
            spray(cv, (cx + side * 0.4 * w, ground - 0.5), 0.4 * w, kick * (3 + 0.2 * w) * up, 0.08 + 0.65 * k, PAL["sables"].dust, n=3, seed=seed, lean=side * 0.08 * w)
    dune(cv, (cx, ground), w * (0.7 + 0.3 * min(1.0, 2 * k)), h * (0.45 + 0.55 * up), m, lean=0.1, seed=seed)
    if spark is not None and k > 0.95:
        fulgurite(cv, (cx, ground - 1.0), 1.0, spark, halo=False)
    return over(out, finish(cv))


def mirage(img, dx, k=0.4, tops=True):
    """The double contour of a mirage: the finished frame with two copies of itself at `k` of its opacity, `dx` pixels to each
    side, behind it (telegraph: dx 3, then 5; the copies that leave: dx 7, k 0.2). `tops`=False: the two copies alone. Keep `dx`
    empty columns on each side."""
    ghosts = [fade(shift(img, d, 0), k) for d in (-dx, dx)]
    return over(*ghosts, img) if tops else over(*ghosts)


def chill(cv):
    """The quench, on the canvas: `finish(chill(cv))` draws the frame dead cold: every light tone one step down, no red left, the heart and the eyes out.
    For every frame from the 2nd of a death: draw it with heat, core and all, this puts it out. Call it LAST, just before `finish`: what is drawn
    after it stays hot. Returns `cv`."""
    cv.mats = [PAL["forge"].cold(m) for m in cv.mats]
    return cv


def vapour(img, c, t, m, h=8.0, w=1.2, k=0.5):
    """The finished frame `img` with a thread of vapour (`m`: P.steam) rising `h` pixels from `c`, `w` wide, seen through (`k`): `t` 0..1, it rises, waves and thins; a loop too."""
    s = Canvas.SCALE
    cv = TCanvas(img.shape[1] // s, img.shape[0] // s)
    cv.part(line=False)
    n = 6
    pts = [(c[0] + 0.8 * math.sin(TAU * (0.7 * j / n - t)) * min(1, 2 * j / n), c[1] - h * (0.55 + 0.45 * t) * j / n) for j in range(n + 1)]
    cv.tchain(pts, [max(0.56, w / 2 * (1 - 0.5 * j / n) * (1 - 0.35 * t)) for j in range(n + 1)], m, flat=T[1])
    return over(img, fade(finish(cv), k))


def shatter(w, h, draw, parts):
    """A cast piece broken clean, one frame of `w` x `h`: `draw(cv)` draws the whole beast (end it with `chill(cv)`); `parts`: one (cut, centre, to, angle) per piece, from the back to the front:
    `cut` the polygon of the drawing it keeps (None: all of it), `centre` the point it turns round, `to` where that point goes, `angle`. Each piece is drawn, cut and turned on its
    own canvas: a clean outline on its break and the same at every scale. THE way to lay two halves flat, to drop a handle or a hook. Returns the finished frame."""
    out = None
    for cut, centre, to, ang in parts:
        cv = TCanvas(w, h, rot=ang, center=centre, offset=(to[0] - centre[0], to[1] - centre[1]))
        draw(cv)
        if cut is not None:
            cv.erase(~cv.poly_mask([cv.T(p) for p in cut]))
        img = finish(cv)
        out = img if out is None else paste(out, img, 0, 0)
    return out


def _turned(img, c, ang):
    """The finished frame turned by `ang` round `c` (frame pixels); at a finer scale from 2 x 2 samples per pixel. Only computed where the drawing lands."""
    s, sub = Canvas.SCALE, 1 if Canvas.SCALE == 1 else 2
    H, W = img.shape[:2]
    out = np.zeros_like(img)
    ys, xs = np.nonzero(img[..., 3].any(1))[0], np.nonzero(img[..., 3].any(0))[0]
    if not len(ys):
        return out
    ca, sa = math.cos(ang), math.sin(ang)
    ends = [(c[0] + (x / s - c[0]) * ca - (y / s - c[1]) * sa, c[1] + (x / s - c[0]) * sa + (y / s - c[1]) * ca) for x in (xs[0], xs[-1] + 1) for y in (ys[0], ys[-1] + 1)]
    x0, x1 = (int(min(max(f(p[0] for p in ends) + d, 0), W // s)) for f, d in ((min, -1), (max, 2)))
    y0, y1 = (int(min(max(f(p[1] for p in ends) + d, 0), H // s)) for f, d in ((min, -1), (max, 2)))
    ys, xs = np.mgrid[y0 * s * sub:y1 * s * sub, x0 * s * sub:x1 * s * sub]
    x, y = (xs + 0.5) / (s * sub) - c[0], (ys + 0.5) / (s * sub) - c[1]
    u, v = np.floor((c[0] + x * ca + y * sa) * s).astype(int), np.floor((c[1] - x * sa + y * ca) * s).astype(int)
    here = np.where(((u >= 0) & (u < W) & (v >= 0) & (v < H))[..., None], img[np.clip(v, 0, H - 1), np.clip(u, 0, W - 1)], 0).astype(np.uint8)
    out[y0 * s:y1 * s, x0 * s:x1 * s] = downsample(here, sub)
    return out


def _joined(mask):
    """The number (1 ..) of the connected piece each cell of the small grid `mask` belongs to, corners included; 0 outside."""
    out, n = np.zeros(mask.shape, int), 0
    for y, x in zip(*np.nonzero(mask)):
        if out[y, x]:
            continue
        n += 1
        out[y, x], todo = n, [(y, x)]
        while todo:
            j, i = todo.pop()
            near = slice(max(0, j - 1), j + 2), slice(max(0, i - 1), i + 2)
            for a, b in zip(*np.nonzero(mask[near] & (out[near] == 0))):
                q = near[0].start + a, near[1].start + b
                out[q] = n
                todo.append(q)
    return out


def _rest(mask, pile, ground):
    """How many rows the piece `mask` falls before the `pile` holds it (their outlines shared) under its middle or on both sides of it, a corner that catches
    is not enough, or before it meets the row `ground`."""
    ys, xs = np.nonzero(mask)
    cols, mid = np.unique(xs), xs.mean()
    low = mask.shape[0] - 1 - np.argmax(mask[::-1, cols], 0)
    down = ground - 1 - int(low.max())
    free = np.full(len(cols), 10 ** 6)
    for i, (x, y) in enumerate(zip(cols, low)):
        under = np.nonzero(pile[y:, x])[0]
        if len(under):
            free[i] = under[0] + 1 if under[0] else 0
    return min(down, int(max(free[cols <= mid + 1].min(), free[cols >= mid - 1].min())))


def quench(img, t, m, seed=1, cuts=None, drop=0.0, spread=3.0, tilt=0.3, steam=True):
    """The death of a beast of iron, one frame: `t` (0..1) after it went cold, the finished frame `img` has broken CLEAN along one or two lines; every piece that nothing holds any
    more (a half, a handle cut from its ladle, a heart in its void) parts by `spread` pixels at most, tips over by `tilt` radians and falls, each on its own, onto the ground (its lowest
    row; `drop` pixels lower for a flyer) or onto the piece below it, where it stays, with a thread of vapour of `m` (P.steam): never a blast, never an empty frame; crumbs of
    less than 6 pixels vanish. `cuts`: the lines of the breaks, [((x, y), (x, y)), ...] in frame pixels, one or two (by default upright through the
    middle of a long beast, slanting across a tall one, two for a beast of more than 40 pixels). The same breaks at every `t` and scale. For a massive beast, wider than high;
    the others: `shatter`."""
    s = Canvas.SCALE
    box = _bounds(img)
    if box is None:
        return img.copy()
    H, W = img.shape[0] // s, img.shape[1] // s
    x0, x1, y0, y1 = box
    w, h, cx, cy = x1 - x0, y1 - y0, (x0 + x1) / 2.0, (y0 + y1) / 2.0
    a, b = np.random.default_rng(seed).random(2) - 0.5
    if cuts is None:
        at = (cx + 0.12 * a * w,) if max(w, h) <= 40 else (x0 + 0.34 * w, x0 + 0.68 * w)
        cuts = [((x - 0.1 * h, y0 - 1), (x + 0.1 * h, y1 + 1)) for x in at] if w >= h else \
            [((x0 - 1, cy + (0.1 * a - k) * h), (x1 + 1, cy + (0.1 * a + 0.12 - k) * h)) for k in ((0.0,) if h <= 40 else (0.18, -0.18))]
    gx, gy = np.meshgrid((np.arange(W * s) + 0.5) / s, (np.arange(H * s) + 0.5) / s)
    side_of, go, fall = np.zeros(img.shape[:2], int), smooth(t * 1.5), min(1.0, t / 0.75) ** 2
    away = np.full(img.shape[:2], np.inf)  # how far each sample is from a break
    for i, (p, q) in enumerate(cuts):
        ln = math.hypot(q[0] - p[0], q[1] - p[1]) or 1.0
        u, v = ((gx - p[0]) * (q[0] - p[0]) + (gy - p[1]) * (q[1] - p[1])) / ln, ((gx - p[0]) * (q[1] - p[1]) - (gy - p[1]) * (q[0] - p[0])) / ln
        v = v - 1.1 * (2 * np.abs((u / 7.0 + b) % 1.0 - 0.5) - 0.5)  # a break, in long flat teeth
        side_of += (v > 0) * 2 ** i
        away = np.minimum(away, np.abs(v))
    whole, col = img[..., 3], _ink(img)[1]
    solid = downsample(img, s)[..., 3] >= 128
    skin = solid & (raster._disc_max((~solid).astype(np.uint8), 1) > 0)  # its outline, one pixel all around it
    mid = slice(s // 2, None, s)
    pieces = []  # found on the x1 grid with the breaks wide open: the same ones at every `t` and scale
    for k in np.unique(side_of[mid, mid][solid]):
        cells = _joined(solid & (side_of[mid, mid] == k) & (away[mid, mid] >= 1.2))
        size = np.bincount(cells[~skin], minlength=cells.max() + 1)
        grown = cells
        for _ in range(3):  # up to the break itself
            grown = np.where(grown > 0, grown, raster._disc_max(grown, 1))
        for n in range(1, len(size)):
            ys, xs = np.nonzero(cells == n)
            pieces.append((size[n], xs.mean() + 0.5, ys.mean() + 0.5, k, grown == n))
    if not pieces:
        return img.copy()
    pieces = [p for p in pieces if p[0] >= 6] or [max(pieces, key=lambda p: p[0])]
    pieces.sort(key=lambda p: -p[2])  # the lowest first: the others land on it, in front
    img = np.where((away < 1.2 * go)[..., None], 0, img).astype(np.uint8)  # it opens even when the frame leaves no room beside
    ground = int(min(H, y1 + _px(drop)))
    out, pile = np.zeros_like(img), np.zeros((H, W), bool)
    for _, px, py, k, cells in pieces:
        part = img.copy()
        part[(side_of != k) | ~cells.repeat(s, 0).repeat(s, 1)] = 0
        side = (px - cx) / max(1.0, 0.25 * w)
        side = max(-1.0, min(1.0, side if abs(side) > 0.3 else 0.8 * (-1 if bin(k).count("1") % 2 else 1) * (len(pieces) > 1)))  # one above the other: they alternate
        if s == 1:  # the pixels of the outline are dropped, a new one is drawn once it has turned
            part[skin] = 0
        else:
            part = _under(part, np.where(part[..., 3] == 0, np.minimum(raster._disc_max(part[..., 3], s), whole), 0), col)
        for shy in (1.0, 0.5, 0.0):  # never cut by the frame's edge
            turned = _turned(part, (px, py), tilt * side * go * shy)
            if s == 1:
                turned = _under(turned, raster._disc_max(turned[..., 3], 1), col)
            own = _bounds(turned)
            if own is None:
                break
            dx = side * spread * go
            dx = _px(min(max(dx, 1 - own[0]), W - 1 - own[1])) if own[1] - own[0] < W - 2 else 0
            if 0 <= own[0] + dx and own[1] + dx <= W:
                break
        if own is None:
            continue
        turned = shift(turned, dx, 0)
        mask = downsample(turned, s)[..., 3] >= 128
        down = _rest(mask, pile, ground)
        pile |= raster._shifted(mask, down, 0)
        out = paste(out, shift(turned, 0, _px(down * fall if down > 0 else down)), 0, 0)
    if steam and t > 0.45:
        top = _bounds(out) or box
        out = vapour(out, (cx, max(9.0, min(top[3] - 3.0, top[2] + 3.0))), (t - 0.45) / 0.55, m)
    return out


def quench_death(img, n, m, seed=1, **kw):
    """The end of a death clip in the Forge: `n` frames in which the frame `img` (the creature dead cold: `finish(chill(cv))`) breaks clean and falls in whole pieces. The contract of
    `spore_death`."""
    return [quench(img, (k + 1) / n, m, seed, **kw) for k in range(n)]


def drain(cv):
    """The water has gone, on the canvas: `finish(drain(cv))` draws the frame dead: every light tone one step down, the vein and the gills grey (574c5b), the heart out (2c1f26). For every frame from the 2nd of a death, `shatter`
    included: call it LAST, just before `finish`. Returns `cv`."""
    cv.mats = [PAL["lacs"].drained(m) for m in cv.mats]
    return cv


def weep(img, c, t, m, n=3, fall=10.0, wide=6.0, run=0.0, seed=1):
    """The finished frame `img` with `n` drops of water (`m`: P.water) of 1 pixel that fall from around `c`, over `wide` pixels, by `fall` pixels: `t` 0..1. The hurt of the region: [flash(F(dx=-1)), weep(F(dx=1, up=0.5), c, 0.4, P.water)];
    a guardian that shakes itself (n=5); `run`: a thread that many pixels long that runs down from `c` (the heart that cracks, a hinge)."""
    s = Canvas.SCALE
    cv = TCanvas(img.shape[1] // s, img.shape[0] // s)
    cv.part(line=False)
    if run:
        cv.tcapsule(c, (c[0], c[1] + run), 0.5, 0.5, m, flat=T[0]) if s > 1 else cv.tline(c, (c[0], c[1] + run), m, T[0])
    for k, x in enumerate(np.random.default_rng(seed).random(n)):
        u = min(1.0, t * (0.75 + 0.5 * x))
        _dot(cv, (c[0] + wide * ((k + 0.5) / n - 0.5) * (1 + 0.4 * t), min(cv.h - 1.0, c[1] + run + fall * u * u + 2.0 * (k % 2))), 0.5, m, 0)
    return over(img, finish(cv))


def pale(img, k, m=None, ghost=0.4):
    """The finished frame `img` gone to water by `k` (0 itself .. 1): its colours slide to those of the water (`m`: P.water), light for light, and it lets the background through down to `ghost` of its opacity, its clear edges last: a beast that is almost no
    longer there. (In the game the phase of an Affleurine or of the guardian already draws them at 30 %: this is for the frames of a sheet.)"""
    if LABELS.on or k <= 0:
        return img.copy()
    ramp = np.array([c[:3] for c in (m or PAL["lacs"].water).ramp], np.float32)
    rgb = img[..., :3].astype(np.float32)
    lum = rgb @ np.array([0.299, 0.587, 0.114], np.float32) / 255.0
    at = np.clip((0.68 - lum) / 0.62, 0, 1) * 4
    low = np.minimum(at.astype(int), 3)
    wet = ramp[low] + (ramp[low + 1] - ramp[low]) * (at - low)[..., None]
    out = img.copy()
    out[..., :3] = np.clip(rgb + (wet - rgb) * k + 0.5, 0, 255)
    keep = 1 - k * (1 - np.clip(ghost + 0.8 * np.clip(lum - 0.55, 0, 1), 0, 1))
    out[..., 3] = np.round(img[..., 3] * keep)
    return out


def ebb(img, t, m, seed=1, shell=None, pearls=3, thick=2.0, wide=0.2, drop=0.0, ring=None, lie=None):
    """The death of the region, « the water goes », one frame: at `t` (0..1) the finished frame `img` (the beast drained: `finish(drain(cv))`) has EMPTIED: its flesh comes down like a wet sheet, the highest parts first, spreads by `wide` of its width and ends as a skin
    `thick` pixels thick on the ground (its lowest row); under it a ring of limestone (`m`: P.tuf; `ring`: its width, 0 none), before it one to five `pearls` of 2 pixels. `shell`: the finished frame of the tuf alone (same canvas, same place), which stays up a moment then breaks
    clean and lies down in whole pieces (`quench`, turned by `lie` radians: by default 1.3 for a shell higher than wide, 0.2 for a wide one, a hat, that lies down as it is); where a sheet says where each piece lies, your own `shatter` over an `ebb` of the flesh alone. A flyer: `drop`, how far below its foot the
    ground is: it falls while it empties, and leaves no ring. Never a blast, never a shard of ice, never an empty frame."""
    s, sub = Canvas.SCALE, 1 if Canvas.SCALE == 1 else 2
    H, W = img.shape[0] // s, img.shape[1] // s
    box = _bounds(img)
    if box is None:
        return img.copy()
    x0, x1, y0, y1 = box
    ink, cx, room = _ink(img)[1], (x0 + x1) / 2.0, min(x0, W - x1) - 1
    solid = downsample(img, s)[..., 3] >= 128  # measured on the x1 at every scale
    cols = np.where(solid.any(0), y1 - np.argmax(solid, 0), 0).astype(float)  # how high each column stands
    cols = np.convolve(np.pad(cols, 1, mode="edge"), (0.25, 0.5, 0.25), "valid") * (cols > 0)
    h, half = float(y1 - y0), (x1 - x0) / 2.0
    k = smooth(t * 1.15)
    stretch = 1 + max(0.0, min(wide, room / half if room > 0 else 0.0)) * k
    gy, gx = np.mgrid[0:H * s * sub, 0:W * s * sub]
    gx, gy = (gx + 0.5) / (s * sub), (gy + 0.5) / (s * sub)
    ground = min(float(H), y1 + drop * min(1.0, t * 1.2) ** 2)
    ground = float(_px(ground))
    sx = cx + (gx - cx) / stretch
    tall = np.interp(sx, np.arange(W) + 0.5, cols, 0, 0)
    fast = np.clip(t * (0.75 + 0.75 * tall / h) * 1.15, 0, 1)
    fast = fast * fast * (3 - 2 * fast)
    lump = 0.9 * np.sin(0.45 * (gx - cx) + seed) + 0.6 * np.sin(1.1 * (gx - cx) + 2 * seed)
    skin = (thick + 2 + np.maximum(0, lump)) * np.clip((half * stretch - np.abs(gx - cx)) / 2.5, 0, 1) ** 0.5  # its outline included
    if drop:  # what hung in the air lands as a fold, its middle up
        skin = skin + 1.5 * np.clip(1 - np.abs(gx - cx) / half, 0, 1)
    now = np.where(tall > 0, tall * (1 - fast) + np.minimum(tall, skin) * fast, 0)
    v = (ground - gy) / np.maximum(now, 1e-3) * tall  # the height in the drawing of what is seen here
    u, w = np.floor(sx * s).astype(int), np.floor((y1 - v) * s).astype(int)
    dark = np.abs(img[..., :3].astype(int) - np.array(ink)).max(-1) < 14
    src, empty = img.copy(), (img[..., 3] < 128) | (dark & (not LABELS.on))
    for _ in range(2 * s):  # the outline and the voids take the colour of what is beside them: a new outline comes at the end
        for dy, dx in ((-1, 0), (1, 0), (0, 1), (0, -1)):
            near = raster._shifted((~empty).astype(np.uint8), dy, dx) > 0
            take = empty & near
            src[take] = raster._shifted(src, dy, dx)[take]
            empty = empty & ~take
    here = (gy < ground) & (v <= tall) & (now > 0) & (u >= 0) & (u < W * s) & (w >= 0) & (w < H * s)
    full = _under(img, np.where(img[..., 3] > 0, 255, 0).astype(np.uint8), ink)[..., 3] > 0
    here &= full[np.clip(w, 0, H * s - 1), np.clip(u, 0, W * s - 1)] | (fast > 0.55) & (now < 14)  # a void stays open while the beast is tall
    out = np.zeros(gx.shape + (4,), np.uint8)
    out[here] = src[np.clip(w, 0, H * s - 1), np.clip(u, 0, W * s - 1)][here]
    F = PAL["lacs"].flesh
    out[here & (out[..., 3] == 0)] = (0, raster.LABEL_G, raster.LABEL_B, 255) if LABELS.on else F.ramp[3]  # the void under an overhang: the skin that comes down hides it
    if not LABELS.on:
        flat, up, down = here & ((fast > 0.8) | (now < 7) & (fast > 0.3)), (now - (ground - gy)), ground - gy  # the last pixels: a clean wet skin, no crumbs of the drawing
        tone = np.where(up < 2, 2, np.where((down < 1) & (now > 3.5), 2, 3))
        out[flat] = np.array([c for c in F.ramp], np.uint8)[tone][flat]
    out[..., 3] = np.where(here, 255, 0)
    r = s * sub
    lone = ~here
    rim = here & ((raster._disc_max(lone.astype(np.uint8), r) > 0) if r > 1 else (_beside(lone)))
    out[rim, :3] = ink
    out = downsample(out, sub)
    cv = TCanvas(W, H)
    size = ring if ring is not None else 0 if drop else min(W - 2, 2 * half + 2)
    if size and t >= 0.45:
        tidemark(cv, (min(max(cx, size / 2 + 1), W - size / 2 - 1), ground), max(8.0, size), PAL["lacs"].bare(m), seed=seed)
    out = finish(cv) if size and t >= 1 else over(finish(cv), out)  # at the very end the ring alone, its pearls, the tuf that lies there
    if shell is not None:
        sx0, sx1, sy0, sy1 = _bounds(shell)
        high = ground - sy1  # it held on the flesh: it falls to the ground
        lie = lie if lie is not None else 1.3 if sy1 - sy0 > sx1 - sx0 else 0.2
        out = over(out, shell if t <= 0.25 else quench(shell, min(1.0, (t - 0.25) / 0.6), m, seed=seed, drop=high, tilt=lie, steam=False, spread=min(3.0, max(0.0, room))))
    cv = TCanvas(W, H)
    for a in (0.2, 0.36, 0.76, 0.52, 0.9)[:_px(pearls * smooth((t - 0.5) / 0.5))]:  # one after the other; two together, then the others: never a pair face to face, it would make two eyes
        pearl(cv, (min(max(_px(cx + (a - 0.5) * 1.6 * half), 3), W - 3), ground - 2), 1.0, PAL["lacs"].nacre)
    return over(out, finish(cv))


def _beside(lone):
    """The samples that touch `lone` by a side, the frame's edges not counted."""
    near = np.zeros(lone.shape, bool)
    for dy, dx in ((-1, 0), (1, 0), (0, 1), (0, -1)):
        near |= raster._shifted(lone.astype(np.uint8), dy, dx) > 0
    return near


def ebb_death(img, n, m, seed=1, **kw):
    """The end of a death clip in the Lacs: `n` frames in which the frame `img` (the creature drained: `finish(drain(cv))`) empties like a wet sheet and leaves a ring of limestone and a few pearls. The contract of `spore_death`; `shell=`: its
    tuf alone."""
    return [ebb(img, (k + 1) / n, m, seed, **kw) for k in range(n)]


# ------------------------------------------------------------------ the sheet of a creature
LOOPS = {"idle", "walk", "move", "run", "fly", "swim", "climb", "special"}  # the clips that loop unless told
EVENTS = ("footstep", "hit", "fire", "impact")  # and "sfx:<sound>" (docs/ASSET_SPEC.md section 2)
MAX_SIDE, MAX_PIXELS, MAX_BYTES = 16384, 67108864, 16 * 1024 * 1024  # an xK texture (docs/ASSET_SPEC.md section 22)
LIKENESS = 0.8  # below, an xK frame is reported as another drawing than its x1
REGISTRY = {}  # id -> creature class (emit)


def fail(msg):
    raise SystemExit("outremonde: " + msg)


def clip(name, frames, fps=None, durations=None, loop=None, next=None, events=None):
    """One row of the sheet. Give `fps` (a loop) or `durations` (seconds per frame); `loop` defaults to the
    clip's kind (idle, walk, move ... loop; telegraph, attack, hurt, death do not)."""
    return name, list(frames), dict(fps=fps, durations=durations, loop=name in LOOPS if loop is None else loop,
                                    next=next, events=events)


def make(cls):
    """The Sheet of a creature class at the current Canvas.SCALE, its contract checked."""
    c, eid = cls(), cls.ID
    fw, fh, (x0, y0, x1, y1) = c.W, c.H, c.BOX
    if not (0 <= x0 < x1 <= fw and 0 <= y0 < y1 <= fh):
        fail("%s: BOX %s must lie inside the %dx%d frame" % (eid, tuple(c.BOX), fw, fh))
    sh = Sheet("sprites/enemies/%s.png" % eid, fw, fh, [(x0 + x1) // 2, y1])
    sh.region = getattr(cls, "REGION", "racines")  # the contact sheet's background
    k = Sheet.SCALE
    for name, frames, kw in c.clips():
        if not frames:
            fail("%s: the clip %s has no frame" % (eid, name))
        for i, f in enumerate(frames):
            if f.shape != (fh * k, fw * k, 4):
                fail("%s: %s frame %d is %dx%d, expected %dx%d (the %dx%d frame x%d): a frame made outside "
                     "the canvas ignores the scale" % (eid, name, i, f.shape[1], f.shape[0], fw * k, fh * k, fw, fh, k))
        if kw["durations"] is not None and len(kw["durations"]) != len(frames):
            fail("%s: %s has %d frames but %d durations" % (eid, name, len(frames), len(kw["durations"])))
        for f, ev in kw["events"] or ():
            if not 0 <= f < len(frames) or not (ev in EVENTS or ev.startswith("sfx:")):
                fail("%s: %s: event %r on frame %s (allowed: %s, sfx:<sound>, on a frame of the clip)"
                     % (eid, name, ev, f, ", ".join(EVENTS)))
        sh.add(name, frames, **kw)
    names = [r[0] for r in sh.rows]
    lacking = [n for n in ("idle", "hurt", "death") if n not in names]
    if lacking or len(set(names)) != len(names):
        fail("%s: clips %s: %s" % (eid, names, "missing " + ", ".join(lacking) if lacking else "a name twice"))
    return sh


def contact(img, sh, box, k, path):
    """The contact sheet of a built sheet (`img`, the image of the sheet `sh`, `k` times finer than its frame
    size): every clip enlarged on the world's background, its name and frame count, the collision box's corners and
    ground line under the drawing."""
    fw, fh = sh.fw, sh.fh
    bg, bg2, mark, ink = BACKDROPS[getattr(sh, "region", "racines")]
    z = max(2, min(8, 192 // max(fw, fh)))
    z = max(k, z - z % k)  # whole texels of the fine image
    labels = ["%s (%d)" % (name, len(frames)) for name, frames, _ in sh.rows]
    probe = ImageDraw.Draw(Image.new("RGBA", (1, 1)))
    lab_w = int(max(probe.textlength(s) for s in labels)) + 12
    cols = max(len(frames) for _, frames, _ in sh.rows)
    tw, th = fw * z, fh * z
    out = Image.new("RGBA", (lab_w + cols * (tw + 2), len(labels) * (th + 2)), bg)
    d = ImageDraw.Draw(out)
    x0, y0, x1, y1 = [v * z for v in box]
    t = max(2, z // 2)
    for r, (name, frames, _) in enumerate(sh.rows):
        oy = r * (th + 2)
        for c in range(len(frames)):
            ox = lab_w + c * (tw + 2)
            d.rectangle([ox, oy, ox + tw - 1, oy + th - 1], fill=bg2 if (r + c) % 2 else bg)
            d.line([ox, oy + y1, ox + tw - 1, oy + y1], fill=mark)  # the ground
            for cx, sx in ((x0, 1), (x1 - 1, -1)):  # the box's corners
                for cy, sy in ((y0, 1), (y1 - 1, -1)):
                    d.line([ox + cx, oy + cy, ox + cx + sx * t, oy + cy], fill=mark)
                    d.line([ox + cx, oy + cy, ox + cx, oy + cy + sy * t], fill=mark)
            tile = Image.fromarray(np.ascontiguousarray(img[r * fh * k:(r + 1) * fh * k, c * fw * k:(c + 1) * fw * k]))
            tile = tile.resize((tw, th), Image.NEAREST)
            out.alpha_composite(tile, (ox, oy))
        d.text((6, oy + 4), labels[r], fill=ink)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    out.save(path)
    return path


def _touched(img):
    """The edges of the frame that a finished frame touches, its foot apart."""
    return [side for side, line in (("left", img[:, 0, 3]), ("right", img[:, -1, 3]), ("top", img[0, :, 3])) if line.any()]


def _likeness(a, b, k):
    """How much the xK frame `b`, brought back to x1, covers the same pixels as the x1 frame `a` (0..1)."""
    a, b = a[..., 3], downsample(b, k)[..., 3]
    lim = 50 if ((a > 0) & (a < 128)).any() else 127  # 50: a frame that fades (`steam_death`)
    a, b = a > lim, b > lim
    return float((a & b).sum()) / max(1, int((a | b).sum()))


def build(ids=None, scale=1, out=None, assets=None, contact_to=None):
    """Builds the registered creatures (all, or `ids`) and returns the paths written. scale 1: the sheet and its
    JSON under `assets` (the game's assets/ by default). scale 2 or 4: only `out`/sprites/enemies/<id>.png."""
    for eid in ids or ():
        if eid not in REGISTRY:
            fail("unknown creature %r (registered: %s)" % (eid, ", ".join(sorted(REGISTRY)) or "none"))
    if scale != 1:
        if not out:
            fail("--scale %d needs --out DIR (an xK version is proposed, never installed)" % scale)
        if os.path.abspath(out).startswith(sheet_mod.ASSETS):
            fail("--out must not be under assets/: no xK image in the repository")
    done = []
    for eid in ids or sorted(REGISTRY):
        cls = REGISTRY[eid]
        sh = make(cls)
        if sh.region == "lacs":  # the regions already delivered did not ask for it
            for name, frames, _ in sh.rows:
                for i, f in enumerate(frames):
                    for side in _touched(f):
                        print("outremonde: WARNING %s: %s frame %d touches the %s edge: 1 empty pixel is asked (but for an effect that goes to the edge on purpose)" % (eid, name, i, side))
        if scale == 1:
            root_dir, sheet_mod.ASSETS = sheet_mod.ASSETS, os.path.abspath(assets) if assets else sheet_mod.ASSETS
            try:  # Sheet.save: what hitparts.py captures in label mode
                sh.save("animations/%s.json" % eid)
                done += [sheet_mod.asset_path(sh.texture), sheet_mod.asset_path("animations/%s.json" % eid)]
            finally:
                sheet_mod.ASSETS = root_dir
            img = sh.image()
        else:
            x1 = sh.image()
            if x1.shape[1] * scale > MAX_SIDE or x1.shape[0] * scale > MAX_SIDE or x1.size // 4 * scale ** 2 > MAX_PIXELS:
                fail("%s: x%d of a %dx%d sheet passes the limits (sides %d, %d pixels): use --scale 2"
                     % (eid, scale, x1.shape[1], x1.shape[0], MAX_SIDE, MAX_PIXELS))
            Canvas.SCALE, Canvas.SS, Sheet.SCALE = scale, 2, scale
            try:
                fine = make(cls)
                img = fine.image()
            finally:
                Canvas.SCALE, Canvas.SS, Sheet.SCALE = 1, 1, 1
            if img.shape[:2] != (x1.shape[0] * scale, x1.shape[1] * scale):
                fail("%s: the x%d sheet is %dx%d, not %d times the x1 (%dx%d): the clips change with the scale"
                     % (eid, scale, img.shape[1], img.shape[0], scale, x1.shape[1], x1.shape[0]))
            for (name, fa, _), (_, fb, _) in zip(sh.rows, fine.rows):
                for i, (a, b) in enumerate(zip(fa, fb)):
                    if _likeness(a, b, scale) < LIKENESS:
                        print("outremonde: WARNING %s: %s frame %d is not the x1 drawing made finer (%d %% in "
                              "common): something ignores the scale, or `quench` turned a thin beast (take `shatter`)" % (eid, name, i, 100 * _likeness(a, b, scale)))
            ref = os.path.join(os.path.abspath(assets) if assets else sheet_mod.ASSETS, sh.texture)
            if os.path.exists(ref) and Image.open(ref).size != (x1.shape[1], x1.shape[0]):
                fail("%s: the installed x1 is %dx%d but the script now gives %dx%d: rebuild the x1 first"
                     % ((eid,) + Image.open(ref).size + (x1.shape[1], x1.shape[0])))
            path = os.path.join(out, sh.texture)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            Image.fromarray(img).save(path, optimize=True)
            if os.path.getsize(path) > MAX_BYTES:
                os.remove(path)
                fail("%s: the x%d PNG weighs more than 16 MB: use --scale 2" % (eid, scale))
            done.append(path)
        if contact_to:
            done.append(contact(img, sh, cls.BOX, scale,
                                contact_to if contact_to.endswith(".png") else os.path.join(contact_to, eid + ".png")))
    return done


def cli(ids=None, argv=None):
    """The command line of a creature script (`ids` = its own) and of outremonde_sheets.py (ids on the line)."""
    ap = argparse.ArgumentParser(description="Outremonde: the sheets of the bestiary.")
    if ids is None:
        ap.add_argument("ids", nargs="*", help="creatures to build (default: all)")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/sprites/enemies/<id>.png")
    ap.add_argument("--assets", help="write the x1 sheet and JSON under this folder instead of assets/")
    ap.add_argument("--contact", help="also a contact sheet: FILE.png (one creature) or a folder (<id>.png each)")
    a = ap.parse_args(argv)
    ids = ids if ids is not None else a.ids
    if not REGISTRY:
        print("outremonde: no creature registered (no outremonde_<id>.py calls emit): nothing to do")
        return []
    if a.contact and a.contact.endswith(".png") and len(ids or REGISTRY) != 1:
        fail("--contact FILE.png is for one creature: give a folder for several")
    if a.scale == 1 and a.out:
        fail("--out goes with --scale 2 or 4 (the x1 goes to assets/, or to --assets DIR)")
    done = build(ids or None, a.scale, a.out, a.assets, a.contact)
    for path in done:
        print(os.path.relpath(path))
    return done


def emit(cls, name=None):
    """The last line of a creature script, `emit(Creature, __name__)`: registers the class under its ID (for
    outremonde_sheets.py) and, when the script is the program, builds it from the command line."""
    if not re.fullmatch(r"[a-z0-9_]{3,40}", getattr(cls, "ID", "")):
        fail("%s: ID must be 3 to 40 characters a-z 0-9 _" % cls.__name__)
    if REGISTRY.get(cls.ID, cls).__module__ != cls.__module__:
        fail("the id %r is taken by %s.py" % (cls.ID, REGISTRY[cls.ID].__module__))
    REGISTRY[cls.ID] = cls
    if name == "__main__":
        cli([cls.ID])
    return cls


__all__ = [
    "math", "np", "PI", "TAU", "BG", "OUTLINE", "T", "TH", "REGIONS", "PAL", "Pal", "DARK", "Pose", "Canvas", "TCanvas",
    "bezier", "frame", "lerp2", "polar", "wave", "ik2", "smooth", "flip_h",
    "finish", "blob", "layers", "root_pts", "root", "leaf", "thorn", "cap", "samara", "eye", "heart", "vein", "moss",
    "leg", "leaf_wing", "membrane_wing", "spores",
    "arc", "pipe", "drip", "flange", "rivets", "bell", "flap", "crest", "scute", "wheel", "cymbal", "spring", "valve", "auger",
    "gauge", "flame", "drum", "belly", "cilia", "stain", "lichen", "puff", "steam_jet", "sparks", "heavy",
    "strata", "shard", "rose", "corolla", "cleft", "bulb", "hinge", "fulgurite", "bead", "urn", "shovel", "harp", "pool", "dune",
    "stilt", "ammonite", "amber_drop", "lens", "shell_fan", "maw", "trickle", "spray", "geyser",
    "underglow", "casting", "ribbon", "bar", "branch", "comb", "core", "cage", "roller", "bail", "crucible", "funnel", "chain", "hang_pts", "hook", "belt",
    "mould", "foam", "runnel", "fins", "yoke", "visor", "mantle", "pour", "droplet", "filings", "burst",
    "oval", "turned", "swung", "sag", "glints", "thread", "flesh", "tuf", "growth", "pores", "gills", "pouches", "almond", "pearl", "strand", "airhole",
    "basin", "gours", "tear", "bubble", "tidemark",
    "breath", "sway", "windup", "strike", "blink", "gait", "holds", "flash", "fade", "over", "shift", "dissolve", "spore_death",
    "tremble", "ripple", "fall_apart", "steam_death", "crumble", "sand_death", "burrow", "mirage", "chill", "vapour", "shatter", "quench", "quench_death",
    "drain", "weep", "pale", "ebb", "ebb_death",
    "clip", "emit", "make", "build", "cli", "contact", "fail", "REGISTRY", "LIKENESS",
]


if __name__ == "__main__":  # the self-check: the five examples of the docstring, built in memory at x1 and x2
    import outremonde_common as om  # the module the examples import (not this __main__ copy)
    worst = 1.0
    for mark, end, eid, cols, rows, fw, fh, pivot in (
            ("complete (copy it, change the drawing):\n", "\nA creature of the Conduits, complete", "pousse", 7, 6, 24, 24, [12, 24]),
            ("death; copy it, change the drawing):\n", "\nA creature of the Sables Creux, complete", "coudard", 7, 6, 32, 24, [16, 24]),
            ("crest, heart and death; copy it, change the drawing):\n", "\nA creature of the Forge noyée, complete", "dunard", 7, 7, 32, 24, [16, 24]),
            ("crest, core and quench; copy it, change the drawing):\n", "\nA death of the Forge laid", "louchet", 7, 6, 40, 26, [20, 26]),
            ("two pockets, tuf and ebb; copy it, change the drawing):\n", "\nA guardian of the Lacs (", "caillot", 7, 6, 52, 32, [24, 32])):
        src = __doc__.split(mark)[1].split(end)[0]
        exec(compile("\n".join(ln[4:] for ln in src.split("\n")), "<the docstring's example>", "exec"), {"__name__": "example"})
        one = om.make(om.REGISTRY[eid])
        names = ["idle", "walk", "telegraph", "attack"] + ["teleport_out"] * (eid == "dunard") + ["hurt", "death"]
        assert [r[0] for r in one.rows] == names, one.rows
        assert one.meta()["pivot"] == pivot and one.image().shape == (rows * fh, cols * fw, 4), one.image().shape
        assert all(f[..., 3].any() for _, frames, _ in one.rows for f in frames), "an empty frame"
        assert np.array_equal(one.image(), om.make(om.REGISTRY[eid]).image()), "not deterministic"
        Canvas.SCALE, Canvas.SS, Sheet.SCALE = 2, 2, 2
        two = om.make(om.REGISTRY[eid])
        assert two.image().shape == (2 * rows * fh, 2 * cols * fw, 4)
        Canvas.SCALE, Canvas.SS, Sheet.SCALE = 1, 1, 1
        for (name, fa, _), (_, fb, _) in zip(one.rows, two.rows):
            for i, (a, b) in enumerate(zip(fa, fb)):
                like = om._likeness(a, b, 2)
                assert like >= om.LIKENESS, (eid, name, i, like)
                worst = min(worst, like)

    P = PAL["conduits"]

    def frame_of(w, h, off, f):
        cv = TCanvas(w, h, offset=off)
        f(cv)
        return finish(cv)
    for ang in (0.0, PI):  # the light comes from above, whichever way a plate points
        rows_ = [r[r[:, 3] > 0][:, :3].astype(int).sum(1).max() for r in frame_of(24, 24, (0, 0), lambda cv: flap(cv, (12, 12), ang, 9, 5, P.iron)) if r[:, 3].any()]
        assert rows_[1] > rows_[-2], ("flap", ang, rows_)
    for r1 in (2.0, 2.8, 3.0, 4.5, 5.0, 5.9):  # a small horn: one mouth, wherever it is moved to
        for k in range(8):
            a, b = polar((12, 12), k * PI / 4, -4), polar((12, 12), k * PI / 4, 1)
            seen = set()
            for off in ((0, 0), (0.25, 0), (0.5, 0.25), (0.75, 0.5), (0, 0.75)):
                hole = []
                img = frame_of(24, 24, off, lambda cv: hole.append(bell(cv, a, b, r1 * 0.6, r1, P.copper, P.hole)[1]))
                ys, xs = np.nonzero(img[..., 3])
                seen.add(img[ys.min():ys.max() + 1, xs.min():xs.max() + 1].tobytes())
                assert hole[0].any(), ("bell", r1, k, off, "no mouth")
            assert len(seen) == 1, ("bell", r1, k, len(seen))

    def small(up):  # a 24x16 beast on thin legs: the end of its death at two scales, and inside its frame
        cv = TCanvas(24, 16)
        cilia(cv, (6, 13), (17, 13), 5, 2.5, P.flesh, foot=P.steel)
        pipe(cv, [(3, 10), (19, 10)], 3.5, P.copper)
        gauge(cv, (11, 10), 2.0, P.pilot, pulse=-1)
        return steam_death(finish(cv), 4, P.steam, drop=up)
    ones = small(0)
    Canvas.SCALE, Canvas.SS = 4, 2
    fours = small(0)
    Canvas.SCALE, Canvas.SS = 1, 1
    worst = min([worst] + [om._likeness(a, b, 4) for a, b in zip(ones, fours)])
    assert worst >= om.LIKENESS, ("fall_apart", worst)
    assert not any(f[:, [0, -1], 3].any() for f in ones), "a piece is cut by the edge of the frame"
    assert fade(ones[0], 0.4)[..., 3].max() == 102 and np.array_equal(over(ones[0], np.zeros_like(ones[0])), ones[0])

    def lightness(c):  # CIE L* of a colour
        lin = [v / 255 / 12.92 if v <= 10 else ((v / 255 + 0.055) / 1.055) ** 2.4 for v in c[:3]]
        y = 0.2126 * lin[0] + 0.7152 * lin[1] + 0.0722 * lin[2]
        return 116 * y ** (1 / 3) - 16 if y > 0.008856 else 903.3 * y
    S = PAL["sables"]
    body = max((lightness(c), k) for k in ("sandstone", "salt", "chitin", "amber", "clay", "glass", "hole", "eye", "dust") for c in getattr(S, k).ramp)
    assert body[0] < 80.05 and lightness(S.fulgur.ramp[2]) > body[0] + 5, body  # the ceiling: the heart at rest is the lightest
    for r in (2.5, 3.0, (4, 3), (7, 5.5)):  # the heart of the Sables: one drop, wherever it is moved to
        for pulse in (-1, -0.5, 0, 0.5, 0.75, 1):
            seen = set()
            for off in ((0, 0), (0.25, 0), (0.75, 0.5), (0, 0.75)):
                img = frame_of(32, 32, off, lambda cv: fulgurite(cv, (16, 16), r, S.fulgur, pulse=pulse))
                ys, xs = np.nonzero(img[..., 3])
                seen.add(img[ys.min():ys.max() + 1, xs.min():xs.max() + 1].tobytes())
            assert len(seen) == 1, ("fulgurite", r, pulse, len(seen))

    def beads(img):  # how many pixels of a drawing touch the void without the outline's colour
        ink, solid = (img[..., :3] == np.array(S.line[:3])).all(-1), np.pad(img[..., 3] > 127, 1)
        return int((solid[1:-1, 1:-1] & ~ink & ~(solid[:-2, 1:-1] & solid[2:, 1:-1] & solid[1:-1, :-2] & solid[1:-1, 2:])).sum())
    for n in (3, 6):  # a fan that closes stays a blade, at every scale
        for op in (0.0, 0.1, 0.3, 1.0):
            fan = frame_of(24, 24, (0, 0), lambda cv: shell_fan(cv, (12, 20), -1.9, 12, S.salt, spread=0.9, n=n, open=op))
            assert (fan[..., 3] > 0).sum() > 36, ("shell_fan", n, op)
    for k in (0, 0.5, 0.75, 1):  # a lens keeps its outline when it whitens
        assert beads(frame_of(16, 16, (0, 0), lambda cv: lens(cv, (8, 8), 2.5, 2.5, S.amber, pulse=k, light=S.flare))) == 0, ("lens", k)
    shut, wide = (frame_of(24, 24, (0, 0), lambda cv: (strata(cv, [((12, 12), 9, 8, 0.0)], S.sandstone), bead(cv, (12, 12), S.eye, open=o, socket=S.hole))) for o in (0, 1))
    none = frame_of(24, 24, (0, 0), lambda cv: strata(cv, [((12, 12), 9, 8, 0.0)], S.sandstone))
    assert (shut != none).any(-1).sum() == 3 < (wide != none).any(-1).sum(), "a shut eye is one line, not a hole"
    crown = frame_of(24, 24, (0, 0), lambda cv: spray(cv, (12, 23), 9, 9, 0, S.flare))
    assert len(np.nonzero(crown[..., 3].any(1))[0]) >= 5, "the first frame of a spray is flat"

    def narrow(seed):  # a beast 14 pixels wide: its death is the same drawing at every scale
        img = frame_of(24, 24, (0, 0), lambda cv: strata(cv, [((12, 17.5), 7, 5.5, 0.0)], S.sandstone, seed=2))
        return sand_death(img, 4, S.sandstone, seed=seed)
    for seed in (1, 2, 3):
        ones = narrow(seed)
        Canvas.SCALE, Canvas.SS = 4, 2
        fours = narrow(seed)
        Canvas.SCALE, Canvas.SS = 1, 1
        worst = min([worst] + [om._likeness(a, b, 4) for a, b in zip(ones, fours)])
        assert worst >= om.LIKENESS, ("sand_death on a narrow beast", seed, worst)

    def dying(drop):  # the death and the dive at two scales, never an empty frame
        cv = TCanvas(28, 24)
        rose(cv, [(8, 11 - drop)], 0.2, 7, S.salt, w=3)
        fulgurite(cv, (13, 16 - drop), 3, S.fulgur, pulse=-1) if strata(cv, [((14, 17 - drop), 9, 7, 0.0)], S.sandstone).any() else None
        img = finish(cv)
        return sand_death(img, 4, S.sandstone, drop=drop) + [burrow(img, k, S.sandstone, spark=S.fulgur) for k in (0.25, 0.6, 1.0)]
    for drop in (0, 6):
        ones = dying(drop)
        Canvas.SCALE, Canvas.SS = 4, 2
        fours = dying(drop)
        Canvas.SCALE, Canvas.SS = 1, 1
        assert all(f[..., 3].any() for f in ones), "an empty frame"
        assert not any(f[:, [0, -1], 3].any() or f[0, :, 3].any() for f in ones), "cut by the edge of the frame"
        for k, (a, b) in enumerate(zip(ones, fours)):
            like = om._likeness(a, b, 4)
            assert like >= (0.4 if drop and k in (2, 3) else 0.7), ("sand", drop, k, like)  # a rain of single grains is all edges
    G = PAL["forge"]
    body = max((lightness(c), k) for k in ("iron", "scale", "slag", "blue", "foam", "hole", "eye", "steam") for c in getattr(G, k).ramp)
    assert body[0] < 80.1 and lightness(G.acid.ramp[2]) > body[0] + 10, body  # the same ceiling in the Forge (cfc6b0: 80.06)
    for r, sizes in ((2.5, (5, 5, 7, 7, 7)), (3.5, (7, 7, 9, 9, 9)), ((5, 6), (10, 10, 12, 12, 12))):  # its heart: the sizes of the sheet, wherever it is moved to
        for pulse, size in zip((-1, 0, 0.5, 0.75, 1), sizes):
            seen = set()
            for off in ((0, 0), (0.25, 0), (0.75, 0.5), (0, 0.75)):
                img = frame_of(32, 32, off, lambda cv: core(cv, (16, 16), r, G.acid, pulse=pulse))
                ys, xs = np.nonzero(img[..., 3])
                assert xs.max() - xs.min() - 1 == size, ("core", r, pulse, xs.max() - xs.min() - 1)  # and its outline
                seen.add(img[ys.min():ys.max() + 1, xs.min():xs.max() + 1].tobytes())
            assert len(seen) == 1, ("core", r, pulse, len(seen))
    has = lambda img, *hexes: [bool((img[..., :3] == np.array(hex_rgba(x)[:3])).all(-1).any()) for x in hexes]  # noqa: E731
    slab = [(6, 6), (26, 6), (23, 20), (9, 20)]
    for heat, reds in ((None, [False, False]), (0.0, [True, False]), (1.0, [False, True])):  # its rim: none, at rest, lit; its clear edge always
        block = frame_of(32, 26, (0, 0), lambda cv: casting(cv, slab, G.iron, heat))
        assert has(block, "#c2481c", "#ff7a3a") == reds and has(block, "#87939d") == [True], ("casting", heat)
        assert (heat is None or (block[19, 11:21, :3] == block[19, 12, :3]).all()) and (block[6, 9:23, :3] == np.array(G.iron.ramp[0][:3])).all(), "an edge is broken"

    def tool(cold=False, dy=0):  # every kind of matter and void, hot or quenched
        cv = TCanvas(40, 40, offset=(0, dy))
        ladle = crucible(cv, (18, 14), 18, 14, G.iron, spout=3, fill=0.5, heat=1.0)[0]
        bail(cv, (11, 14), (25, 14), 9, G.iron)
        comb(cv, [([(8, 16), (3, 12), (8, 20)], [(8, 16), (4, 6), (8, 20)])], 1.0, G.blue)
        core(cv, (18, 21), 3, G.acid, pulse=-1 if cold else 1)
        bead(cv, (24, 19), G.eye, 2, 2)
        runnel(cv, (13.5, 17), 4, G.slag, clip=ladle)
        return finish(chill(cv) if cold else cv)
    warm = "#ff7a3a", "#c2481c", "#5a1a0c", "#ff9a3a", "#a6ff1f", "#d8b45c", "#a9c2ea"
    assert has(tool(), "#ff7a3a", "#d8b45c", "#a9c2ea") == [True] * 3 and not any(has(tool(True), *warm)), "a quenched beast still glows"
    assert (tool()[8:11, 14:22, 3] == 0).all() and (tool()[4:8, 17:19, 3] > 0).any(), "a handle without its void"
    for drop in (0, 6):
        ones = quench_death(tool(True), 4, G.steam, drop=drop)
        Canvas.SCALE, Canvas.SS = 4, 2
        fours = quench_death(tool(True), 4, G.steam, drop=drop)
        Canvas.SCALE, Canvas.SS = 1, 1
        assert np.nonzero(ones[-1][..., 3].any(1))[0].max() == np.nonzero(tool(True)[..., 3].any(1))[0].max() + drop, "the pieces do not lie on the ground"
        for k, (a, b) in enumerate(zip(ones, fours)):
            assert a[..., 3].max() == 255 and not any(e.any() for e in (a[:, 0, 3], a[:, -1, 3], a[0, :, 3])), ("quench", drop, k)
            worst = min(worst, om._likeness(a, b, 4))
            assert worst >= om.LIKENESS, ("quench", drop, k, worst)

    def loose(img):  # the drawings of a frame that neither lie on the ground (its lowest row) nor on another one
        solid = img[..., 3] >= 128
        cells = om._joined(solid)
        return [n for n in range(1, cells.max() + 1) if not (cells[np.nonzero(solid.any(1))[0][-1]] == n).any()]

    def poche(cv):  # a wide handle, cut by the breaks
        bail(cv, (14, 28), (42, 28), 20, G.iron)
        casting(cv, [(12, 28), (44, 28), (40, 40), (16, 40)], G.iron)

    def halves(cv):  # two halves, a void and a heart that hangs in it
        casting(cv, [(10, 44), (46, 44), (48, 48), (8, 48)], G.scale)
        casting(cv, [(10, 14), (18, 14), (20, 44), (8, 44)], G.iron)
        casting(cv, [(38, 20), (46, 20), (48, 44), (36, 44)], G.iron)
        core(cv, (28, 26), 4, G.acid, pulse=-1)

    def tower(cv):  # higher than wide: a block on a thin leg
        casting(cv, [(16, 8), (40, 8), (37, 26), (19, 26)], G.iron)
        bar(cv, [(28, 26), (28, 44)], 4, G.scale)
        casting(cv, [(18, 44), (38, 44), (40, 48), (16, 48)], G.iron)
    for f in (poche, halves, tower):
        dead = frame_of(56, 52, (0, 0), f)
        for seed in (1, 2, 3):
            end = quench(dead, 1.0, G.steam, seed=seed, steam=False)
            assert not loose(end), ("quench: a piece hangs in the air", f.__name__, seed)
            assert (end[..., 3] > 0).sum() > 0.7 * (dead[..., 3] > 0).sum(), ("quench: pieces lost", f.__name__, seed)
    beam = frame_of(64, 30, (0, 0), lambda cv: yoke(cv, [(4, 16), (30, 10), (60, 16)], G.iron))
    assert (beam[..., :3] == np.array(G.iron.ramp[0][:3])).all(-1).sum() > 40, "a yoke without its clear edge"
    ring = frame_of(32, 32, (0, 0), lambda cv: wheel(cv, (16, 16), 11, 2, G.flare, tone=0))
    assert len(np.unique(ring[ring[..., 3] > 0][:, :3], axis=0)) == 1, "a halo in two colours"
    src = __doc__.split("two frames: other places, then these):\n")[1].split("\nA creature of the Lacs")[0]  # the example of `shatter`
    ns = dict(vars(om), P=G)
    exec("class Tongs:\n" + src, ns)
    pose = om.REGISTRY["louchet"].draw.__globals__["LPose"](glow=-1.0, heat=1.0)
    ones = [ns["Tongs"]().lay(pose), ns["Tongs"]().lay(pose, 0.5)]
    Canvas.SCALE, Canvas.SS = 4, 2
    fours = [ns["Tongs"]().lay(pose), ns["Tongs"]().lay(pose, 0.5)]
    Canvas.SCALE, Canvas.SS = 1, 1
    assert not loose(ones[0]) and not any(has(ones[0], *warm)), "the example of `shatter` hangs in the air, or glows"
    assert not any(ones[0][k][..., 3].any() for k in ((slice(None), 0), (slice(None), -1), 0)), "the example of `shatter` is cut by its frame"
    worst = min([worst] + [om._likeness(a, b, 4) for a, b in zip(ones, fours)])
    assert worst >= om.LIKENESS, ("shatter", worst)
    L = PAL["lacs"]
    for k, top in (("flesh", 60.05), ("tuf", 60.05), ("nacre", 61.05), ("water", 60.05)):  # the ceiling of the Lacs: tone 1 is the clearest SURFACE
        assert lightness(getattr(L, k).ramp[1]) < top and lightness(L.coral.ramp[2]) > lightness(getattr(L, k).ramp[0]) + 5, ("the ceiling of the Lacs", k)
    for w in (5, 6, 7, 8):  # its heart: the sizes of the sheets, a bean, one drawing wherever it is moved to, ringed only when it blows
        for side in (1, -1):
            for pulse, more, body in ((-1, 0, None), (-0.5, 0, 2), (0, 0, 2), (0.5, 1, 2), (0.75, 1, 1), (1, 1, 0)):
                seen = set()
                for off in ((0, 0), (0.25, 0), (0.75, 0.5), (0, 0.75)):
                    cv = TCanvas(32, 32, offset=off)
                    mask = pouches(cv, (12, 12), w, L.coral, side=side, pulse=pulse)
                    ys, xs = np.nonzero(mask)
                    hot = pulse >= 0.75
                    wide = w + 1 + 2 * more + (2 if hot else 1)
                    assert (xs.max() - xs.min() + 1, ys.max() - ys.min() + 1) == (wide, w + 2 * more + (2 if hot else 1)), ("pouches", w, side, pulse, xs.max() - xs.min() + 1, ys.max() - ys.min() + 1)
                    img = finish(cv)
                    assert body is None or (img[..., :3] == np.array(L.coral.ramp[body][:3])).all(-1).any(), ("pouches", pulse)
                    if pulse == 0:
                        light = (img[..., :3] == np.array(L.coral.ramp[1][:3])).all(-1).sum() / float((mask & ~(img[..., :3] == np.array(L.coral.ramp[3][:3])).all(-1)).sum())
                        assert 0.25 <= light <= 0.65 and not has(img[:ys.min() + 1], "#6b1f2a")[0], ("the clear middle, the rim", w, light)
                    seen.add(img[ys.min():ys.max() + 1, xs.min():xs.max() + 1].tobytes())
                assert len(seen) == 1, ("pouches", w, side, pulse, len(seen))
    for shape in ([(4, 28), (4, 12), (12, 5), (34, 5), (44, 14), (44, 28)], [oval(6, 6, 41, 27)]):  # flesh and tuf: tone 0 in reflections alone; two or three of them, the same wherever the beast is
        for piece, m in ((flesh, L.flesh), (tuf, L.tuf)):
            seen = set()
            for dy in (0, 1):
                img = frame_of(50, 34, (0, dy), lambda cv: piece(cv, shape, m))
                clear = (img[..., :3] == np.array(m.ramp[0][:3])).all(-1) & (img[..., 3] > 0)
                runs = np.diff(np.pad(clear.any(0).astype(int), 1))
                assert clear.any() and clear.sum(0).max() == 1 and 2 <= (runs == 1).sum() <= 5 and clear.sum() < 0.03 * (img[..., 3] > 0).sum(), (piece.__name__, clear.sum())
                seen.add(np.roll(clear, -dy, 0).tobytes())
            assert len(seen) == 1, (piece.__name__, "its reflections flicker")
    wall = frame_of(60, 20, (0, 0), lambda cv: tuf(cv, [(4, 15), (4, 5), (55, 5), (55, 15)], L.tuf, soft=0))
    edge = np.nonzero((wall[4, 5:55, :3] != np.array(L.line[:3])).any(-1) | (wall[4, 5:55, 3] == 0) | (wall[5, 5:55, :3] == np.array(L.line[:3])).all(-1))[0]
    assert len(edge) and max(np.diff(np.concatenate([[0], edge, [50]]))) <= 12, ("a straight edge of tuf over 12 pixels", edge)
    plumes = [([(18, 20), (12, 26), (10, 33)], [(18, 19), (12, 12), (14, 4)]), ([(20, 24), (15, 30)], [(18, 23), (9, 20), (6, 12)])]
    tall = [frame_of(30, 40, (0, 0), lambda cv: gills(cv, plumes, u, L.gill)) for u in (0, 0.5, 1)]
    assert [np.nonzero(f[..., 3].any(1))[0][0] for f in tall] == sorted((np.nonzero(f[..., 3].any(1))[0][0] for f in tall), reverse=True), "gills that do not stand up"
    assert has(tall[0], "#b04a5c", "#8a3247", "#5e1f33") == [False, True, True] and has(tall[2], "#b04a5c", "#8a3247") == [True, True], "the tones of the gills"

    def bladder(drop):  # flesh, a window of void, a shell: the death at two scales, on the ground or falling, never an empty frame, never cut
        def part(only):
            cv = TCanvas(48, 44, offset=(0, 0 if drop else 14))
            if only != "tuf":
                flesh(cv, [(12, 29), (10, 20), (16, 11), (28, 9), (36, 16), (37, 29)], L.flesh)
                airhole(cv, [(16, 20), (17, 16), (21, 15), (24, 18), (22, 22), (18, 23)], L.water)
                pouches(cv, (26, 19), 5, L.coral, pulse=-1)
            if only != "flesh":
                tuf(cv, [(17, 11), (21, 5), (32, 6), (38, 14), (28, 13)], L.tuf)
            return finish(drain(cv))
        whole = part(None)
        return [whole, weep(whole, (22, 12), 0.5, L.water), pale(whole, 0.6)] + ebb_death(part("flesh"), 4, L.tuf, shell=part("tuf"), drop=drop) + ebb_death(part("flesh"), 3, L.tuf, drop=drop)
    for drop in (0, 8):
        ones = bladder(drop)
        Canvas.SCALE, Canvas.SS = 4, 2
        fours = bladder(drop)
        Canvas.SCALE, Canvas.SS = 1, 1
        assert not has(ones[0], "#ff9a8c", "#7d3145", "#8a3247", "#a89ca0", "#a49d8f")[0], "a drained beast still glows"
        assert (ones[0][33 if not drop else 19, 18:21, 3] == 0).any(), "a bubble without its void"
        for k, (a, b) in enumerate(zip(ones, fours)):
            assert a[..., 3].any() and not any(e.any() for e in (a[:, 0, 3], a[:, -1, 3], a[0, :, 3])), ("ebb", drop, k)
            like = om._likeness(a, b, 4)
            assert like >= (om.LIKENESS if k not in (4, 5, 6) else 0.7), ("ebb", drop, k, like)  # a finished shell turned by `shell=`: ragged
        for end in (ones[6], ones[9]):  # what is left: the ring, the pearls, on the ground
            assert np.nonzero(end[..., 3].any(1))[0].max() == np.nonzero(ones[0][..., 3].any(1))[0].max() + drop, ("ebb", drop, "not on the ground")

    def arch(cv):  # an overhang and what hangs from it: its void never comes out black
        flesh(cv, [(6, 43), (8, 14), (20, 5), (42, 6), (42, 14), (26, 16), (20, 43)], L.flesh)
        thread(cv, [(38, 15), (38, 24)], L.flesh, 1, decal=False)
        drain(cv)
    for k in (1, 2):
        Canvas.SCALE, Canvas.SS = k, k
        bent = frame_of(48, 44, (0, 0), arch)
        for i, f in enumerate(ebb_death(bent, 8, L.tuf)):
            assert not ((f[..., 3] > 0) & (f[..., :3] == 0).all(-1)).any(), ("ebb: a void painted black", k, i)
    Canvas.SCALE, Canvas.SS = 1, 1
    assert not any(om._touched(f) for _, frames, _ in om.make(om.REGISTRY["caillot"]).rows for f in frames) and om._touched(shift(bladder(0)[0], 20, 0)) == ["right"], "the margins"
    for pts, good in (([(10, 12.0), (13, 12.3), (16, 14)], False), ([(10, 12.0), (13, 13.3), (16, 11)], True)):
        try:
            pores(TCanvas(30, 30), pts, L.flesh)
            assert good, "pores on one row of pixels"
        except SystemExit:
            assert not good, pts
    drop_ = flesh(TCanvas(32, 24), [(13, 7), (21, 7), (21, 9), (24, 14), (22, 18), (18, 20), (13, 18), (11, 14), (14, 10)], L.flesh)
    assert 1 not in drop_.sum(0) and 1 not in drop_.sum(1), "a spur on soft flesh"
    src = __doc__.split("over the skin that empties:\n")[1].split("\nThe kit (")[0]  # the example of the guardian
    ns = dict(vars(om), P=L)
    exec("class Wave:\n" + src, ns)
    wave_ = ns["Wave"]()
    vars(wave_).update(
        W=160, H=128, REAR=[(11, 122), (12, 84), (17, 50), (23, 41), (47, 38), (48, 122)], MID=[(30, 122), (37, 72), (50, 32), (57, 23), (86, 19), (86, 122)],
        FRONT=[(62, 122), (70, 64), (87, 20), (105, 8), (148, 9), (147, 19), (129, 21), (114, 35), (108, 76), (120, 121)], HOLLOW=[(98, 121), (95, 76), (111, 27), (146, 18), (129, 21), (114, 35), (108, 76), (120, 121)],
        DRAPES=[[(112, 34), (121, 27), (121, 38), (117, 46), (112, 40)], [(139, 22), (147, 21), (145, 35), (141, 35)]], BAND=[(113, 32), (129, 20), (147, 19), (146, 23), (130, 24), (112, 38)],
        RIBS=[[(22 + 14 * i, 116), (26 + 14 * i, 60), (32 + 14 * i, 44)] for i in range(5)], VEIN=[(94, 88), (64, 80), (24, 46)], CREST=[([(29, 41), (20, 46)], [(28, 39), (18, 46)])],
        BARS=[[(91, 83), (101, 81), (110, 84)], [(91, 91), (101, 89), (110, 92)], [(92, 99), (101, 97), (110, 100)]], PORES=[(66, 36), (72, 33), (79, 38), (84, 42)])
    rest, blow = (Pose(dx=0, down=d, back=0, lag=0, up=g, glow=g, fill=g) for d, g in ((0, 0.0), (34, 1.0)))
    ends = np.nonzero(wave_.draw(rest)[:, 140, 3])[0][0], np.nonzero(wave_.draw(blow)[:, 140, 3])[0][0]
    assert 20 <= ends[1] - ends[0] <= 34, ("the lip of the guardian", ends)
    assert all(f[-1, :, 3].any() for f in wave_.end(rest)), "the death of the guardian hangs in the air"
    import inspect
    told = re.findall(r"^    ([a-z_0-9]+)(\(.*?\)): ", __doc__.split("* Pieces of the Conduits")[1], re.M)
    assert len(told) == 28 + 27 + 38 + 26, len(told)
    for name, sig in told:  # the table of signatures says what the kit does
        exec("def _f%s: pass" % sig)
        assert inspect.signature(_f) == inspect.signature(globals()[name]), (name, sig)  # noqa: F821
    print("outremonde_common: ok (the five examples build, x2 is the x1 made finer: %d %% at worst)" % (100 * worst))
