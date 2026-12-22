"""Outremonde, les Conduits: the Fuitard (32x16, box 16x11), a length of pipe with a loose joint that crawls through the
one-tile ducts, three copper sleeves on a soft belly, and hisses a jet of steam. Nothing above row 1, crest erect included."""
from outremonde_common import *  # noqa: F401,F403
from raster import Mat

P = PAL["conduits"]
AXIS = 11.0                               # the pipe's axis: rows 7 to 14, a ring one more each side, the feet on row 15
FOOT = 15.0                               # the sleeves' lower edge
SLEEVES = ((5.0, 9.0, 4.0), (10.0, 18.0, 4.0), (19.0, 23.0, 3.0))  # from, to, half height: tail, heart, neck
RINGS = (9.5, 18.5)
FINS = ((7.0, 7.4, 0.8), (12.0, 7.4), (16.0, 7.4))
EYE = (20.5, 10.5)
HEART = (14.0, AXIS)
FOOT_M = Mat(P.steel.ramp, outline=P.line, emissive=True)  # emissive: never darkened by the sleeves above


class FPose(Pose):
    DEFAULTS = dict(
        dx=0,                             # the whole beast (whole pixels: the glass and the horn sit on them)
        sl=(0, 0, 0), up=(0, 0, 0), fat=(0, 0, 0),  # each sleeve, tail to head: slid, raised (and longer), swollen
        head=0, muzzle=0,                 # the horn pushed out, raised
        mouth=5.0, open=1.0,              # its radius, its opening
        step=None, crest=0.0, sway=0.0, soft=True,  # the belly and its feet
        glow=0.0, crack=False,
        eye=1.0, look=(1.0, 0.0), hot=False,
        loose=0.0, collar=None, motes=(), puffs=())  # rings undone; the steam round the horn (0, 1); (x, y, tone); (x, y, r, age)


def soften(cv, back=0):
    """The piece just drawn darkens what it touches by one tone, not two: at this size two are a black bar."""
    cv.part_line[cv.cur - back] = 1


def steam(cv, p):
    for k, (x, y, r, age) in enumerate(p.puffs):
        puff(cv, (x, y), r, P.steam, age, seed=k + 2)
    cv.part(line=False)
    for x, y, tone in p.motes:
        cv.tline((x, y), (x, y), P.steam, T[tone])


class Fuitard:
    ID = "fuitard"
    REGION = "conduits"
    W, H = 32, 16
    BOX = (8, 5, 24, 16)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        a, b = 22.0 + p.sl[2], 26.0 + p.sl[2] + p.head + p.up[2]
        if p.collar is not None:  # the steam that rolls back round the horn, behind it
            t = p.collar
            puff(cv, (b - 2.4 - 1.0 * t, 4.7), 2.6 + 0.3 * t, P.steam, 0.2 * t, seed=4)
            puff(cv, (b - 2.8 - 1.0 * t, 13.4), 1.9, P.steam, 0.1 * t, seed=4)
        if p.soft:  # the soft belly the sleeves are worn on, its feet
            cilia(cv, (5.5 + p.sl[0], 14.0), (21.5 + p.sl[2], 14.0), 6, 1.9, P.flesh, step=p.step, stride=2.0, lift=0.8,
                  waves=1.0, splay=0.5, foot=FOOT_M)
            cv.part()
            cv.tcapsule((6.5 + p.sl[0], 12.0), (21.0 + p.sl[2], 12.0), 3.0, 2.8, P.flesh)
        pipe(cv, [(2.0 + p.sl[0], 12.0), (5.0 + p.sl[0], 12.0 - p.up[0])], (2.0, 2.6), P.rust)  # the tail's plug
        soften(cv)
        tips = crest(cv, [(f[0] + p.sl[min(k, 1)], f[1] - p.up[min(k, 1)]) + f[2:] for k, f in enumerate(FINS)],
                     p.crest, 5.2, P.copper, w=2.1, lie=-PI + 0.42, stand=-PI / 2 - 0.04, sway=p.sway, flat=0.72, taper=0.75)
        for tx, ty in tips:  # their points, gone green
            cv.tellipse((tx, ty + 0.4), 1.25, 1.0, P.verdigris, flat=T[1], decal=True)
        masks, stretch = [], p.soft * max(0, p.sl[2])  # the heart's sleeve follows a neck that darts
        for k, (x0, x1, r) in enumerate(SLEEVES):
            r += 0.5 * p.fat[k]
            y = FOOT - (k == 2) - r - p.up[k]
            masks.append(pipe(cv, [(x0 + p.sl[k], y), (x1 + p.sl[k] + p.up[k] + stretch * (k == 1), y)], r, P.copper))
            soften(cv)
        cv.part(line=False)  # the shadow between the plug and the sleeve
        cv.tcapsule((4.5 + p.sl[0], 10.5 - p.up[0]), (4.5 + p.sl[0], 14.0 - p.up[0]), 0.5, 0.5, P.iron, flat=T[2], decal=True)
        stain(cv, masks[0], (6.3 + p.sl[0], 15.0 - p.up[0]), 1.6, P.rust, seed=2, bias=0.2)
        if p.glow >= 0.75:  # its blaze on its own sleeve only: not on the rings, the crest nor the feet
            cv.tellipse((HEART[0] + p.sl[1], HEART[1] - p.up[1]), 4.0 + 4 * (p.glow - 0.75), 4.0 + 2 * (p.glow - 0.75),
                        P.pilot, flat=T[3], decal=True, clip=masks[1])
        _, throat = bell(cv, (a - p.muzzle, 10.0 - p.muzzle), (b, 10.0 - p.muzzle), 2.3 - 1.3 * p.muzzle, p.mouth,
                         P.copper, P.hole, open=p.open)
        cv.put(throat, T[3], P.glass, decal=True)  # its inside, lighter than the outline: a mouth, not a hole
        cv.tellipse((b + 0.6, 11.6 - p.muzzle), 1.0, 0.6 * p.mouth, P.verdigris, flat=T[3], decal=True, clip=throat)
        soften(cv)
        soften(cv, 1)
        for k, x in enumerate(RINGS):
            x += (p.sl[2] if k else p.sl[0]) + p.up[k] + 0.6 * p.loose * (2 * k - 1)
            drip(cv, (x + 1, 11.5), 2.9, P.verdigris, n=1, tone=1)
            flange(cv, (x, AXIS), 0.35 * p.loose * (1 - 2 * k), 5.0 - 0.5 * p.loose, P.iron)
            soften(cv)
        rivet = (7.5 + p.sl[0], 11.5 - p.up[0])
        if p.hot:
            cv.tellipse(rivet, 1.0, 1.0, P.copper, flat=T[0], decal=True)
        rivets(cv, [rivet] * 2, 1, P.steel if p.hot else P.copper)
        lichen(cv, masks[0], (5.8 + p.sl[0], 8.8 - p.up[0]), 1.1, P.lichen)
        ex, ey = EYE[0] + p.sl[2], EYE[1] - p.up[2]
        if not p.eye:  # shut: a lid of copper, one line under it
            cv.part(line=False)
            cv.tellipse((ex, ey), 1.5, 1.5, P.copper, flat=T[1])
            cv.tline((ex - 0.5, ey - 1), (ex + 0.5, ey - 1), P.copper, T[0], decal=True)
            cv.tcapsule((ex - 1, ey + 1), (ex + 1, ey + 1), 0.5, 0.5, P.copper, flat=T[3], decal=True)
        else:
            eye(cv, (ex, ey), 1.5, P.eye, open=p.eye, look=p.look, lid=P.copper)
            cv.tline((ex - 0.5, ey + 1), (ex + 0.5, ey + 1), P.eye, T[2], decal=True)  # its moist lower rim
        g = (HEART[0] + p.sl[1], HEART[1] - p.up[1])
        if p.glow >= 1:  # white behind its glass, as wide as the two rings let it swell; the frame stays
            gauge(cv, g, 4.0, P.pilot, pulse=0.0)
            cv.tellipse(g, 3.0, 3.0, P.pilot, flat=T[0], decal=True)
            if p.sl[2] < 0:  # the neck drawn in: its ring grips the glass
                flange(cv, (RINGS[1] + p.sl[2], AXIS), 0.0, 5.0, P.iron)
                cv.part_line[cv.cur] = 0
        else:
            gauge(cv, g, 3.0, P.pilot, pulse=p.glow, crack=p.crack, halo=False)
        steam(cv, p)
        return finish(cv)

    def scrap(self, down=0, **kw):
        """What is left on the ground, apart: the tail on its side, open, the heart's sleeve and its dead glass, the horn
        on end. `down` 1: the tail has rolled, the sleeve sunk, the horn tipped over."""
        p, cv = FPose(**kw), TCanvas(self.W, self.H)
        x = 2.0 - down
        pipe(cv, [(x, 13.0), (x + 5, 13.0)], 2.0, P.copper)
        lichen(cv, None, (x + 2, 12.0 + 2 * down), 1.0, P.lichen)
        cv.part()
        cv.tellipse((x + 5, 13.0), 1.4, 2.0, P.copper, flat=T[0])
        cv.tellipse((x + 5.1, 13.0), 0.7, 1.2, P.glass, flat=T[3])
        y = 12.5 + 0.5 * down
        pipe(cv, [(11.0, y), (19.0, y)], 15.0 - y, P.copper)
        cv.part(line=False)
        cv.tellipse((15.0, 12.5 + down), 2.0, 1.5, P.iron, flat=T[0])
        cv.tellipse((15.0, 12.5 + down), 1.0, 0.8, P.glass, flat=T[3])
        horn = ((23.0, 13.8), (27.0, 13.0)) if down else ((25.0, 15.0), (25.0, 11.0))
        _, throat = bell(cv, *horn, 1.4, 2.8, P.copper, P.hole)
        cv.put(throat, T[3], P.glass, decal=True)
        steam(cv, p)
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(FPose(**kw))  # noqa: E731
        wave = lambda k: tuple(int(j == k) for j in range(3))  # noqa: E731
        walk = [F(step=TAU * i / 6, up=wave(i % 3), sl=(int(i in (1, 2)), 0, 0), crest=0.4 * ripple(i, 6, 2, 6),
                  sway=0.12 * sway(i, 6)) for i in range(6)]  # two waves, the tail drawn in on the first only
        back = dict(sl=(0, 0, -1), eye=0.5)
        blown = dict(mouth=6.0, muzzle=1)
        return [
            clip("idle", [
                F(),
                F(fat=(0, 1, 0), glow=0.5, crest=0.12),
                F(fat=(1, 0, 0), glow=0.25, crest=0.3, head=1, motes=[(30.5, 9.5, 1)]),
                F(crest=0.12, sway=0.1, eye=0.5, motes=[(30.5, 7.5, 2)])], fps=6),
            clip("walk", walk, fps=10, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [
                F(dx=-1, crest=0.5, glow=0.25, **back),
                F(dx=-1, fat=(1, 0, 0), crest=1.0, glow=0.5, mouth=4.0, **back),
                F(dx=-1, fat=(1, 1, 0), crest=1.0, glow=0.75, mouth=3.0, open=0.5, hot=True, **back),
                F(dx=0, fat=(1, 1, 1), crest=1.0, glow=1.0, mouth=3.0, open=0.5, hot=True,
                  motes=[(28.5, 9.5, 1), (30.5, 8.5, 1), (29.5, 11.5, 1)], **back)], durations=[0.14, 0.16, 0.17, 0.18]),
            clip("attack", [
                F(dx=1, sl=(0, 0, 1), crest=0.5, glow=1.0, **blown),
                F(dx=0, sl=(0, 0, 1), crest=-0.1, glow=1.0, collar=0.0, **blown),
                F(dx=1, sl=(0, 0, 0), crest=0.0, glow=0.75, collar=1.0, **blown),
                F(mouth=4.0, glow=0.0, eye=0.5, puffs=[(28.0, 7.5, 1.6, 0.4)])],
                durations=[0.08, 0.15, 0.16, 0.16], events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1, eye=0.0, glow=-0.5)), F(dx=1, eye=0.5, glow=-0.5)], fps=12, loop=False),
            clip("death", [
                flash(F(eye=0.0)),
                F(crack=True, eye=0.0, crest=0.4),
                F(glow=-1.0, eye=0.0, loose=1.0, crest=-0.1, open=0.6, mouth=4.0, puffs=[(9.0, 5.0, 1.8, 0.1)]),
                F(glow=-1.0, eye=0.0, loose=1.6, crest=-0.25, open=0.6, mouth=4.0, sl=(-1, 0, 2), soft=False,
                  puffs=[(8.5, 5.5, 2.6, 0.2), (19.5, 6.0, 2.6, 0.1)]),
                self.scrap(puffs=[(9.0, 7.0, 3.0, 0.4), (18.5, 6.5, 3.2, 0.3)]),
                fade(self.scrap(down=1, puffs=[(9.0, 5.0, 3.0, 0.7), (18.5, 4.5, 3.2, 0.7)]), 0.4)], fps=10, loop=False),
        ]


emit(Fuitard, __name__)
