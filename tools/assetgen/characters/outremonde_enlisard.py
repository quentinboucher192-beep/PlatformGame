"""Outremonde, les Sables creux: the Enlisard (48x24, box 36x14), a patch of quicksand that hunts. Its terraces turn round a
heart of fulgurite, five slabs of gypsum stand in a ring on its far shore, and its front hem is a lip that bites."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["sables"]
SAND, SALT, LIP = P.sandstone, P.salt, P.chitin

GROUND = 24.0
X0, X1 = 3.0, 44.0                         # the shores at rest
CORE = (24.0, 20.0)                        # the heart at rest
PLACE = (-0.68, -0.44, -0.2, 0.31, 0.6)  # the five slabs along the sheet (-1 its rear shore .. 1 its front one)
LIE = (-2.5, -2.36, -2.3, -0.9, -0.72)    # lying: they fall outwards, away from the heart
STAND = (-1.8, -1.68, -1.6, -1.52, -1.4)   # erect: a ring of standing stones
JAWS = (-1.22, -1.3, -1.33, -1.76, -1.9)    # erect too, but bent over the heart like the teeth of a jaw
SHUT = (-0.74, -0.47, -0.2, 0.3, 0.6)     # their feet then, wide apart
AWAY = (-0.74, -0.53, -0.32, 0.33, 0.6)    # their feet when the clod hangs among them
SIZE = (0.84, 1.0, 0.92, 1.04, 0.86)
FALL = (-PI + 0.3, -PI + 0.62, -PI + 0.12, -0.36, -0.1)  # dead: one flat, one leaning on its neighbour, one still up


class EPose(Pose):
    DEFAULTS = dict(
        dx=0.0, x0=X0, x1=X1, h=8.0,        # the sheet: its shores, how thick
        lift=0.0, curl=0.0, heave=(),       # off the ground; its two ends drawn up; [(x, pixels, width)] a swell
        up=0.0, jaw=0.0, slab=(0, 0, 0, 0, 0), slabs=(0, 4, 2, 1, 3), place=None,  # the crest; bent inwards; each slab raised; those left; their feet
        gape=0.0, eye=1.0, lip=True, nose=0.0,  # the lip: its opening (pixels at its tip); the whole of it tilted
        turn=0.0, wide=0.0, swirl=1.0,      # the ripples: turned (turns), wider (pixels), how much of them holds
        glow=0.0, heart=(0.0, 0.0), hr=(4, 3), crack=False,  # the heart: pulse, moved, its radii (None: sunk away)
        ball=None,                          # the clod held up: its centre
        run=None, fray=0.0, split=0.0, tongue=None,  # the sand that runs (a loop); death: ragged shores, beds that slide apart,
                                            # one row of sand that spreads on the ground (from, to)
        blow=(), burst=None, drip=(),       # fans of sand (x, y, side) behind it; the flash of a blow; grains
        fall=0.0)                           # death: the slabs lie down


def grain(cv, x, y, tone=0, m=None):
    """One grain of sand, on its pixel."""
    cv.tdisc((math.floor(x) + 0.5, math.floor(y) + 0.5), 0.56, m or P.dust, flat=T[tone])


class Enlisard:
    ID = "enlisard"
    REGION = "sables"
    W, H = 48, 24
    BOX = (6, 10, 42, 24)

    # ------------------------------------------------------------------ the sheet's shape
    def foot(self, p, x):
        """The row under the sheet at `x`: the ground, or higher where it is off it."""
        u = (x - (p.x0 + p.x1) / 2) / ((p.x1 - p.x0) / 2)
        return GROUND - p.lift - p.curl * np.abs(u) ** 2.2

    def top(self, p, x):
        d0, d1 = x - p.x0, p.x1 - x
        h = np.minimum(np.interp(d0, (0, 3, 7, 11), (1.2, 5, 7, 8)), np.interp(d1, (0, 3, 6, 9), (2, 5, 7, 8))) * p.h / 8
        for at, up, wide in p.heave:
            h = h + up * np.exp(-((x - at) / wide) ** 2)
        return self.foot(p, x) - h

    # ------------------------------------------------------------------ the pieces
    def blade(self, cv, base, a, ln, w, flat, shade):
        """One slab: a plain triangle whose point is one whole pixel. It is sawn level with the ground, or across once it lies `flat`."""
        tx, ty = base[0] + ln * math.cos(a), base[1] + ln * math.sin(a)
        t = (math.floor(tx) + 0.5, math.floor(ty) + 0.5)
        b = (math.floor(base[0] + 0.5), base[1])
        dx, dy = t[0] - b[0], t[1] - b[1]
        n = max(1e-3, math.hypot(dx, dy))
        e = (-dy / n, dx / n) if flat else (1.0, 0.0)
        if e[0] < 0 or (flat and e[1] > 0):
            e = (-e[0], -e[1])
        ends = [(b[0] + k * w / 2 * e[0], b[1] + k * w / 2 * e[1]) for k in (-1, 1)]
        tips = [(t[0] + k * 0.42 * e[0], t[1] + k * 0.42 * e[1]) for k in (-1, 1)]
        cv.part()
        m = cv.tpoly([ends[0], tips[0], (t[0] + 0.55 * dx / n, t[1] + 0.55 * dy / n), tips[1], ends[1]], SALT, flat=T[2])
        far, lit = [], []
        for k in (0, 1):  # how far each sample is from its two long edges, and which one faces the light
            (x0, y0), (x1, y1) = cv.T(ends[k]), cv.T(tips[k])
            q = math.hypot(x1 - x0, y1 - y0)
            nx, ny = (y1 - y0) / q, -(x1 - x0) / q
            s = 1 if nx * (cv.T(b)[0] - x0) + ny * (cv.T(b)[1] - y0) + nx * dx * 0.3 + ny * dy * 0.3 > 0 else -1
            far.append(s * ((cv.px - x0) * nx + (cv.py - y0) * ny))
            lit.append(s * (0.5 * nx + 0.86 * ny))
        up, low = (far[0], far[1]) if lit[0] >= lit[1] else (far[1], far[0])
        tone = np.where(up < 0.8, shade, np.where(up <= low, 1 + shade, 3))
        tone = np.where((low < 0.7) & (up > 1.5), 4, tone)
        cv.put(m, np.array(T, np.float32)[tone], SALT, decal=True)

    def slabs(self, cv, p):
        c, half = (p.x0 + p.x1) / 2, (p.x1 - p.x0) / 2
        for k in p.slabs:
            x = c + (p.place[k] if p.place else PLACE[k] + (SHUT[k] - PLACE[k]) * p.jaw) * half
            stand = STAND[k] + (JAWS[k] - STAND[k]) * p.jaw
            a = LIE[k] + (stand - LIE[k]) * p.up
            a += (-PI / 2 - a) * 0.24 * (0 < k < 4 and p.slab[k] > 0)  # carried by a wave, it comes up on its edge
            a += (FALL[k] - a) * p.fall
            if p.slab[k] > 0:  # the outer ones slide outwards instead, clear of their neighbour
                x += {0: -1, 4: 1}.get(k, 0)
            y = float(self.top(p, x)) + 2.0 - 2.4 * p.fall - p.slab[k]
            self.blade(cv, (x, y), a, SIZE[k] * (7.8 + 6.0 * p.up - 0.6 * p.jaw), 6.8 - 2.5 * p.up - 0.5 * p.jaw - 3.4 * p.fall,
                       p.fall > 0.5, k % 2)

    def sheet(self, cv, p):
        """The sheet: a lit rim, terraces that turn round the heart, beds along its front."""
        x, y = cv.px - p.dx, cv.py  # drawn from its samples: moved like the rest
        foot, top = self.foot(p, x), self.top(p, x)
        s = np.where(foot - y > 4, p.split, -p.split)
        mask = (x - s > p.x0) & (x - s < p.x1) & (y > self.top(p, x - s)) & (y < foot)
        if p.fray:  # the shores come apart in tongues
            bite = p.fray * (1.0 + np.cos(PI * np.floor(y)))
            mask &= (x > p.x0 + bite) & (x < p.x1 - bite)
        u = (x - (p.x0 + p.x1) / 2) / ((p.x1 - p.x0) / 2)
        yy = y - foot + GROUND  # on the flat sheet, whatever its curl
        hx, hy = CORE[0] + p.heart[0], CORE[1] + 0.3
        slip = 3.2 * math.sin(TAU * p.turn)  # the ripples climb on one side and sink on the other: they turn
        a, b = x - hx, yy - hy
        d = foot - y
        ring = np.abs(a) < (12.6 + p.wide) - 0.4 * np.abs(b - slip * np.sign(a) * 0.5)
        lie = d + np.where(ring & (p.swirl > 0), 1, 0)  # the outer ripple: its beds are one step lower
        tone = np.where(u < -0.35, 1, 2)
        tone = np.where((lie >= 5) & (lie < 6) & (u < 0.5), tone + 1, tone)  # its beds, lying from one shore to the other
        tone = np.where((lie < 1) | ((lie >= 2) & (lie < 3)), 3, tone)
        if p.swirl:  # the inner ripple: the step down to the heart
            edge = (np.where(a < 0, 8.4, 5.8) + 0.6 * p.wide) * np.sqrt(np.clip(1 - (b / 3.6) ** 2, 0, 1)) - np.abs(a)
            tone = np.where((edge > 0) & (np.abs(b) < 3), 3, tone)
            tone = np.where((edge >= 0) & (edge < 1) & (a < 0) & (np.abs(b + slip) < 3.0 * p.swirl), 4, tone)
        if p.split:
            tone = np.where((d > 3) & (d < 4), 4, tone)
        tone = np.where((y - top < 1), np.where(u < 0.45, 0, 1), tone)
        cv.part()
        cv.put(mask, np.array(T, np.float32)[tone], SAND)
        return mask

    def core(self, cv, p, mask):
        c = (CORE[0] + p.heart[0], CORE[1] + p.heart[1] + float(self.foot(p, CORE[0])) - GROUND)
        rx, ry = p.hr
        cv.tellipse(c, rx + 1.4, ry + 0.7, P.hole, flat=T[1], decal=True, clip=mask)  # the funnel it sits in
        fulgurite(cv, c, p.hr, P.fulgur, pulse=p.glow, crack=p.crack, halo=False)

    def mouth(self, cv, p):
        if p.curl:
            return self.purse(cv, p)
        x1 = p.x1
        oy = float(self.foot(p, x1 - 9)) - GROUND  # it lies along the sheet, up its curled end too
        hinge = (x1 - 9.0, 21.6 + oy)
        a = -math.atan2(p.gape, 8.0) - p.nose - math.atan2(GROUND + oy - float(self.foot(p, x1)), 9.0)
        at = frame(hinge, a)
        if p.gape > 0.5:
            cv.part()
            cv.tpoly([hinge, at(8.4, 0.4), (x1 - 0.4, 22.6 + oy), (x1 - 8, 23.4 + oy)], P.hole, flat=T[3])
            cv.part()
            cv.tpoly([(x1 - 9.4, 21.8 + oy), (x1 - 3.0, 22.6 + oy), (x1, 21.8 + oy), (x1 - 0.8, 24 + oy), (x1 - 10, 24 + oy)],
                     LIP, flat=T[2])
            cv.tline((x1 - 5.0, 22.5 + oy), (x1 - 1, 22.4 + oy), LIP, inten=T[0], decal=True)
        low = 0.7 if p.gape > 0.5 else 2.4
        cv.part()
        m = cv.tpoly([at(-0.6, -1.6), at(2.2, -3.8), at(6.4, -3.0), at(8.8, 0.0), at(9.0, low), at(0.4, low)], LIP, flat=T[2])
        if p.gape <= 0.5:  # shut: the slit of the mouth, the chin under it
            cv.tpoly([at(0.4, 0.4), at(9.2, 0.4), at(9.2, 3), at(0.4, 3)], LIP, flat=T[3], decal=True, clip=m)
            cv.tline(at(3.4, 0.6), at(8.6, 0.6), P.hole, inten=T[4], decal=True)
        else:  # open: two fangs of gypsum
            for q in (4.6, 7.4):
                cv.tpoly([at(q - 0.9, 0.3), at(q + 0.9, 0.3), at(q + 0.1, 2.4)], P.bare(SALT), flat=T[1])
        for q, r in ((at(2.4, -3.2), at(6.2, -2.4)), (at(6.2, -2.4), at(8.4, -0.4))):
            cv.tline(q, r, LIP, inten=T[0], decal=True)
        for q in (at(4.6, -1.2), at(6.9, -0.7)):
            if p.eye:
                grain(cv, q[0], q[1], 0, P.eye)
            else:
                grain(cv, q[0], q[1], 4, P.bare(LIP))

    def purse(self, cv, p):
        """The lip of the sheet drawn up like a purse: it lines the inside of the front flank and its fang points at the heart."""
        x = np.linspace(p.x1 - 8.5, p.x1, 8)
        foot, top = self.foot(p, x), self.top(p, x)
        rim = [(a - 0.9, b - 1.0) for a, b in zip(x, top)]
        self.blade(cv, (rim[-2][0] + 0.6, rim[-2][1] + 0.9), -PI + 0.62, 4.6, 3.0, True, 0)
        cv.part()
        cv.tpoly(rim + [(a, b + 0.42 * (c - b)) for a, b, c in zip(x, top, foot)][::-1], LIP, flat=T[2])
        for q, r in zip(rim, rim[1:]):
            cv.tline(q, r, LIP, inten=T[0], decal=True)
        for k in (2, 4):
            grain(cv, x[k] + 0.6, (top[k] + 1.2), 0, P.eye)

    # ------------------------------------------------------------------ one frame
    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0.0))
        cv.part(line=False)
        for x, y, side in p.blow:  # a low fan of sand squeezed out from under the sheet, its foot on the ground
            cv.tpoly([(x - side, y), (x + 4 * side, y), (x + 4.6 * side, y - 3.2), (x + 2.6 * side, y - 1.8), (x + 1.4 * side, y - 4.2), (x - side, y - 2)], P.dust, flat=T[0])
            cv.tpoly([(x - side, y), (x + 3 * side, y), (x + 1.4 * side, y - 1.6), (x - side, y - 1.6)], P.dust, flat=T[2])
            for gx, gy, tone in ((1.6, 5.5, 0), (3.6, 4.5, 2), (4.6, 6.5, 0), (5.5, 2.5, 0)):
                grain(cv, x + gx * side, y - gy, tone)
        if p.tongue:
            cv.tpoly([(p.tongue[0], GROUND - 1), (p.tongue[1], GROUND - 1), (p.tongue[1], GROUND), (p.tongue[0], GROUND)], P.dust, flat=T[1])
        self.slabs(cv, p)
        mask = self.sheet(cv, p)
        if p.hr:
            self.core(cv, p, mask)
        if p.run is not None:  # grains carried round the heart, under the lip
            cv.part(line=False)
            for k in range(4):
                a = TAU * (p.run + k) / 4.0
                gx, gy = CORE[0] + p.heart[0] + 10.0 * math.cos(a), CORE[1] + 0.3 + 2.4 * math.sin(a)
                if math.cos(a) > -0.68:  # never over the heart, nor by the eyes: it slips under
                    continue
                grain(cv, gx, gy + float(self.foot(p, gx)) - GROUND, 0)
        if p.lip:
            self.mouth(cv, p)
        if p.ball:
            bx, by = p.ball
            trickle(cv, (bx, by + 3), 14.5 - by - 3, 0.3, P.dust, n=2, w=2.0)
            cv.part()
            m = cv.tdisc(p.ball, 3.55, SAND)
            for dy, x0, x1 in ((0.0, -4, 1), (2.0, -1, 4)):
                cv.tline((bx + x0, by + dy), (bx + x1, by + dy), SAND, inten=T[3], decal=True)
        if p.burst:
            x, y, w, h, t, lean = p.burst
            spray(cv, (x, y), w, h, t, P.dust if t else P.flare, lean=lean)
        cv.part(line=False)
        for x, y in p.drip:
            grain(cv, x, y)
        img = finish(cv)
        if Canvas.SCALE == 1:  # one lone pixel of void between two slabs: the outline closes it (x4 shows a real gap)
            full = np.pad(img[..., 3] > 0, 1)
            pin = ~full[1:-1, 1:-1] & full[:-2, 1:-1] & full[2:, 1:-1] & full[1:-1, :-2] & full[1:-1, 2:]
            img[pin] = P.line
        return img

    # ------------------------------------------------------------------ the sheet of clips
    def clips(self):
        F = lambda **kw: self.draw(EPose(**kw))  # noqa: E731
        idle = [F(run=0.0), F(run=1 / 6, wide=0.5, turn=-0.12, heave=[(8, -1.2, 4)], heart=(-0.1, 0), hr=(4.5, 3)),
                F(run=2 / 6, wide=1, turn=-0.24, heave=[(15, -1.2, 4)], heart=(-0.1, -0.1), hr=(4.5, 3.5)),
                F(run=3 / 6, wide=1, turn=-0.3, heave=[(29, -1.2, 4)], slab=(0, 0, -1, 0, 0), heart=(-0.1, -0.1), hr=(4.5, 3.5)),
                F(run=4 / 6, wide=-0.5, turn=-0.1, heave=[(36, -1.2, 4)], heart=(-0.1, 0), hr=(4.5, 3)), F(run=5 / 6, eye=0.0)]

        walk = []
        for i in range(8):
            c = 4.0 + 6.0 * i
            walk.append(F(h=7.0, heave=[(c, 1.0, 5.0)], slab=[1.5 * (k == i - 1) - (k == i) for k in range(5)],
                          heart=(0, -1 if i == 3 else 0), x1=X1 + (0, 0, 0, 0, 0, 1, 2, 1)[i],
                          x0=X0 + (1, 0, 0, 0, 0, 0, 1, 2)[i], run=i / 4, turn=i / 8,
                          hr=(4.5, 3) if i in (3, 4) else (4, 3)))

        tele_m = [F(turn=0.125, up=0.2, glow=0.3, run=0.2),
                  F(turn=0.25, up=0.5, glow=0.3, heave=[(24, -2.0, 6.0)], heart=(0, 0.5), hr=(4, 2.5), run=0.45),
                  F(turn=0.375, up=1.0, glow=0.75, heave=[(24, 1.0, 5.0)], ball=(24.0, 12.5), place=AWAY, run=0.7),
                  F(turn=0.5, up=1.0, glow=1.0, heave=[(24, 1.5, 4.5)], ball=(24.0, 9.0), place=AWAY, run=0.95)]
        motte = [F(up=0.75, glow=1.0, heave=[(26, 4.0, 5.0)], wide=1, burst=(27.0, 13.0, 9.0, 11.0, 0.0, 5.0)),
                 F(up=0.4, glow=0.5, h=7.0, wide=2, turn=-0.3, burst=(28.0, 15.0, 13.0, 11.0, 0.55, 3.0)),
                 F(up=0.15, glow=0.3, wide=3, turn=-0.5, run=0.6), F(run=0.8)]

        crouch = dict(x0=7, x1=41)
        tele_b = [F(up=0.15, glow=0.3, run=0.1, **crouch), F(up=0.5, jaw=0.5, glow=0.5, run=0.3, **crouch),
                  F(up=0.75, jaw=0.8, gape=4, glow=0.5, run=0.5, **crouch),
                  F(up=1.0, jaw=1.0, gape=7, glow=0.75, run=0.7, **crouch),
                  F(x0=5, x1=39, up=1.0, jaw=1.0, gape=7, glow=1.0, heart=(-2, 0), dx=-1, run=0.9)]
        bond = [F(x0=2.5, x1=45.5, h=7.0, lift=4, up=0.6, gape=9, glow=1.0, burst=(8, 24, 10, 5, 0.0, -2),
                  drip=[(17, 21), (24, 22), (31, 21)]),
                F(x0=10, x1=38, h=6.5, lift=1, curl=9, swirl=0, up=0.8, jaw=1.0, place=(-0.74, -0.47, -0.2, 0.2, 0.46), glow=0.75, drip=[(12, 22), (36, 22)]),
                F(x0=7, x1=41, h=6.0, up=0.3, glow=0.5, wide=1, turn=-0.3, blow=[(7, 24, -1), (41, 24, 1)]),
                F(run=0.0)]

        hurt = [flash(F(dx=-1, eye=0.0, glow=-0.5)),
                F(dx=1, up=0.5, eye=0.0, glow=-0.5, drip=[(12, 9), (25, 12), (37, 10)])]

        dead = dict(glow=-1, eye=0.0)

        def dry(k, gypsum=True, **kw):  # its colours dry out, its dead heart stays dark
            img = F(**dead, **kw)
            out = flash(img, k, (0xb8, 0xa5, 0xa8))
            for c in [(0x12, 0x36, 0x34)] + [tuple(c[:3]) for c in SALT.ramp] * (not gypsum):
                same = (img[..., :3] == c).all(-1)
                out[same] = img[same]
            return out
        death = [flash(F(eye=0.0)), F(crack=True, eye=0.0, swirl=0.75),
                 dry(0.15, swirl=0.75, slab=(0, -1, 0, 0, 0)),
                 dry(0.25, x0=4, x1=43.5, fall=0.2, slab=(-1, 0, 0, -1, 0), fray=1.0, split=1.5, swirl=0.6,
                     drip=[(6, 15), (44, 18)]),
                 dry(0.3, x0=4, x1=43, h=6, fall=0.6, slab=(-1, 0, 0, 0, -1), fray=0.5, split=1.5, swirl=0.6, hr=(4, 2),
                     nose=-0.25, drip=[(4, 18), (45, 21), (44, 17)], tongue=(2, 45)),
                 dry(0.35, x0=5, x1=43, h=5, fall=0.9, slabs=(0, 2, 1, 3), split=1.0, lip=False, hr=(3, 1.5), swirl=0,
                     drip=[(4, 21), (24, 17), (44, 21), (42, 18)], tongue=(2, 46)),
                 dry(0.4, x0=7, x1=41, h=3, fall=1.0, slabs=(2, 1, 3), place=(0, 0.18, -0.44, 0.41, 0), lip=False, hr=None,
                     swirl=0, drip=[(20, 20), (43, 22)], tongue=(5, 43)),
                 fade(dry(0.3, False, x0=11, x1=37, h=2.4, heave=[(25, 2.0, 5.0)], slabs=(2,), place=(0, 0, 0.12, 0, 0), up=0.5, lip=False,
                          hr=None, swirl=0), 0.55)]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph_motte", tele_m, durations=[0.15, 0.16, 0.17, 0.17], loop=False),
            clip("motte", motte, durations=[0.05, 0.06, 0.07, 0.07], loop=False, events=[(0, "fire")]),
            clip("telegraph_bond", tele_b, durations=[0.13, 0.14, 0.14, 0.14, 0.15], loop=False),
            clip("bond", bond, durations=[0.10, 0.12, 0.12, 0.11], loop=False, events=[(0, "fire")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, fps=10, loop=False),
        ]


emit(Enlisard, __name__)
