"""Outremonde, les Conduits: the Lichévent (32x32, box 18x20), a lichen rooted in a safety valve: the crust holds the
ground, the valve grown into it aims low, fills its gauge, then lifts its jet of steam like a curtain."""
from outremonde_common import *  # noqa: F401,F403
from boss_a_common import mat

P = PAL["conduits"]
TUBE = 7.0                                   # the rows of liquid inside the gauge
CUPS = [(5.5, 30.0), (9.5, 28.0), (22.5, 28.0), (16.5, 30.0), (26.5, 30.0)]
BLADES = [(12.0, 11.0, 0.8), (13.5, 10.0, 0.95), (15.5, 9.5, 1.0), (17.5, 10.0, 0.95), (19.0, 11.0, 0.8)]
FAN = [-PI / 2 + a for a in (-0.8, -0.42, 0.0, 0.42, 0.8)]
EYE = mat("eye_soft", ["#dff2ff", "#a9e4ff", "#6fc4ff", "#4a5378", "#2a2f4a"], emissive=True, outline=P.eye.outline, th=TH)
DEAD_GLASS = P.far(P.glass)                  # the broken glass once the light is out


class LPose(Pose):
    DEFAULTS = dict(
        b=0.0, dx=0.0, dy=0.0, tilt=0.0,     # the crust's breath; the valve on its root: moved, tilted
        level=4, wide=0, glow=0.0, crack=False,  # the gauge: rows of liquid, one pixel wider each side, its light
        up=0.0, sway=0.0, blown=0.0,         # the crest: raised, waving, blown back by the jet
        beak=0.0, eye=1.0, frown=0.0,        # the nozzle's mouth, in rows below its rest
        cup=0, lit=0,                        # the cup that opens, the cups' light (1 pale, 2 white)
        breath=0, drops=0, jet=None, leak=0,  # steam: a breath, drops at the nozzle, its collar; the glass running
        lying=False, grey=False, less=0.0,   # death: the valve on its side, the crust dead and shrunk
        knock=False)                         # and the spout breaking off as it lands


def aim(cv, rot=0.0, center=(0.0, 0.0), offset=(0.0, 0.0)):
    """The transform of the pieces drawn next: the valve moves, the crust it stands on does not."""
    cv.t_rot, cv.t_c, cv.t_off = rot, center, offset


def dot(cv, c, m, tone):
    """One pixel, on the pixel (the same small disc at xK)."""
    x, y = cv.T(c)
    cv.disc((math.floor(x) + 0.5, math.floor(y) + 0.5), 0.56, m, flat=T[tone])


def plate(cv, c, rx, ry, m, tone=1, seed=0):
    """A ragged plate of crust: a pale notched rim along its upper edge, a growth ring inside, its lower right side in
    the shade."""
    q = cv.T(c)

    def grown(k, dx=0.0, dy=0.0):
        x, y = (cv.px - q[0] - dx) / rx, (cv.py - q[1] - dy) / ry
        a = np.arctan2(y, x)
        return np.hypot(x, y) <= k * (1.0 + 0.09 * np.sin(7 * a + seed) + 0.06 * np.sin(4 * a + 2.3 * seed))
    cv.part()
    mask = cv.put(grown(1.0), T[tone], m)
    right = cv.px > q[0]
    cv.put(mask & ~grown(1.0, -1.6, -1.3) & right, T[tone + 1], m, decal=True)
    cv.put(mask & grown(0.62) & ~grown(0.62, 0.0, 1.0), T[tone + 1], m, decal=True)
    cv.put(mask & ~grown(1.0, 0.0, 1.0) & (cv.px < q[0] + 0.7 * rx) & (cv.py < q[1] + 0.3 * ry), T[tone - 1], m, decal=True)


class Lichevent:
    ID = "lichevent"
    REGION = "conduits"
    W, H = 32, 32
    BOX = (7, 12, 25, 32)

    # ------------------------------------------------------------------ the pieces
    def back(self, cv, p):
        for c, rx, ry in (((8.5, 30.0), 5.0, 4.2), ((23.5, 30.0), 5.0, 4.4), ((16.0, 29.0), 8.0, 4.0)):
            plate(cv, c, rx - p.less * 0.3, ry, P.flesh if p.grey else P.lichen, 2, c[0])

    def front(self, cv, p):
        """The plates over the foot of the valve: it is the lichen that holds it."""
        m, g = P.flesh if p.grey else P.lichen, 0.6 * p.b
        for x, y, rx, ry in ((6.0, 31.6, 3.7, 3.2), (26.0, 31.8, 3.7, 2.8), (10.4, 30.6, 5.4, 4.0 + g),
                             (22.4, 30.8, 5.0, 3.7 + g), (15.8, 32.4, 5.2, 3.8 + g)):
            plate(cv, (x + (16 - x) * p.less / 14, y), rx, ry, m, seed=x)
        for k, (x, y) in enumerate(CUPS):
            self.cup(cv, (x + (16 - x) * p.less / 14, y - (g > 0.5)), p.cup == k + 1, p)

    def cup(self, cv, c, wide, p):
        """A cup of the crust: a lit lip over an open mouth, 3 pixels wide (4 when it opens)."""
        m, k = (P.iron, 1) if p.grey else (P.pilot, 1 - (p.lit == 2)) if p.lit else (P.copper, 0)
        cv.part()
        cv.tellipse(c, 1.6 + 0.5 * wide, 1.1 + 0.5 * wide, m, flat=T[k if p.lit else k + 1])
        cv.part(line=False)
        if not p.lit:
            cv.tellipse((c[0], c[1] - 0.6 - 0.5 * wide), 1.5 + 0.5 * wide, 0.55, m, flat=T[k])
            cv.tellipse((c[0], c[1] + 0.5), 0.7 + 0.7 * wide, 0.55, m, flat=T[k + 2 + wide])

    def valve(self, cv, p):
        for k, (x, y, size) in enumerate(BLADES):
            lie = -PI + 0.1 + (0.3 - 0.13 * p.blown) * k
            a = lie + (FAN[k] - lie) * p.up + p.sway * (0.7 + 0.3 * (k % 2))
            ln = 8.0 * size * (0.6 + 0.4 * max(p.up, 0.75 * p.blown))
            leaf(cv, (x, y), a, ln, 1.25, P.verdigris, vein=False)
            cv.part(line=False)
            cv.tcapsule(polar((x, y), a, ln * 0.62), polar((x, y), a, ln - 0.6), 0.6, 0.4, P.lichen, flat=T[0], decal=True)
        flange(cv, (16, 24), -PI / 2, 7.0, P.iron, w=4, bolts=3)
        body = pipe(cv, [(16, 22), (16, 11)], 5.0, P.copper, shine=1)
        stain(cv, body, (20, 21), 2.4, P.rust, seed=2)
        drip(cv, (18.5, 16), 5.0, P.verdigris, n=2)
        dome = cap(cv, (16, 12), 6.0, 2.8, P.iron)
        lichen(cv, dome, (12.0, 11.0), 1.4, P.lichen)
        if not p.lying:                      # it goes with the valve as it tips but stays level: its mouth keeps its shape
            held, root = (cv.t_rot, cv.t_c, cv.t_off), cv.T((21.0, 13.5))
            aim(cv, offset=(round(root[0] - 21.0), round(root[1] - 13.5)))
            self.nozzle(cv, (21.0, 13.5), 13.0 + p.beak)
            aim(cv, *held)
        r = (4.5, 2.5) if p.lying else (2.5 + p.wide, 4.5)
        c = (15.5, 18.5)
        gauge(cv, c, r, P.pilot, pulse=min(p.glow, 0.8), box=True, level=p.level / TUBE, crack=p.crack, halo=False,
              glass=DEAD_GLASS if p.glow <= -1 else None)
        if p.glow >= 1:
            self.flare(cv, c)
        elif 0 <= p.glow < 0.5:              # the surface of the liquid shines: the brightest pixel at rest
            dot(cv, (15.5, 22.5 - p.level), P.pilot, 1)
        eye(cv, (19.5, 13.5), 1.5, EYE, open=p.eye, look=(1, 0), lid=P.lichen, frown=p.frown)

    def flare(self, cv, c):
        """The gauge at full pressure: a white bulging window as large as its frame, a blue ring on the metal around, open
        beside the eye."""
        q = cv.T(c)
        dx, dy = cv.px - math.floor(q[0]) - 0.5, cv.py - math.floor(q[1]) - 0.5
        x, y = np.abs(dx), np.abs(dy)

        def win(hx, hy, cut):
            return (x <= hx) & (y <= hy) & (hx - x + hy - y > cut)
        cv.part(line=False)
        cv.put(win(4.5, 5.5, 2.01) & ~((dx > 1.5) & (dy < -2.5)), T[3], P.pilot, decal=True)
        white = win(3.5, 4.5, 2.01)
        cv.put(white, T[1], P.pilot, decal=True)
        cv.put(white & ((dx + 1) ** 2 / 3.6 ** 2 + (dy + 1) ** 2 / 4.6 ** 2 <= 1), T[0], P.pilot, decal=True)

    def nozzle(self, cv, a, y):
        """The spout: an elbow of copper that dips and lifts, its mouth always upright (the same pixels at any height)."""
        pipe(cv, [(a[0] - 1, a[1]), (a[0] + 1.0, a[1] + (y - a[1]) * 0.35), (25.0, y)], (2.6, 2.2), P.copper)
        flange(cv, (a[0] + 0.5, a[1]), 0.0, 3.5, P.iron)
        bell(cv, (24.0, y), (26.0, y), 2.2, 3.0, P.copper, P.hole)

    def steam(self, cv, p):
        x, y = 27.5, 13.0 + p.beak
        if p.breath:
            puff(cv, (x + 0.8 + 0.4 * p.breath, y - 1.0 * p.breath), 1.5, P.steam, 0.22 * p.breath, seed=3)
        for k in range(p.drops):
            dot(cv, (x + 1.5 + k, y - 2 + 3 * k), P.steam, 1)
        if p.jet is not None:
            steam_jet(cv, (x + 1, y), 0.12 * p.beak, 3.0, p.jet / 3.0, P.steam, w=1.6, n=4)

    def collar(self, cv, p):
        """The steam that rolls back around the mouth, behind it: one unbroken ring of billows, which swells and turns."""
        c, r = (24.8, 13.4 + p.beak), 1.6 + 0.25 * (p.jet % 2)
        cv.part(line=False)
        for tone, off, size in ((2, 0.0, 1.0), (1, 0.45, 0.8)):
            cv.tellipse((c[0] - off, c[1] - off), 2.2, 4.0, P.steam, flat=T[tone])
            for k in range(8):
                a = TAU * (k + 0.5 + 0.12 * (p.jet % 3 - 1)) / 8
                cv.tellipse((c[0] - off + 1.4 * math.cos(a), c[1] - off + 3.6 * math.sin(a)), r * size, r * size, P.steam, flat=T[tone])

    def draw(self, p):
        cv = TCanvas(self.W, self.H)
        self.back(cv, p)
        if p.jet is not None:
            aim(cv, offset=(p.dx, p.dy))
            self.collar(cv, p)
        aim(cv, p.tilt, (18, 26), (p.dx, p.dy))
        self.valve(cv, p)
        aim(cv, 0.0, (0, 0), (p.dx, p.dy))
        self.steam(cv, p)
        aim(cv)
        self.front(cv, p)
        if p.lying:                          # the spout, broken off, on the plates in front
            self.nozzle(cv, (22.0, 28.0), 28.0)
        if p.knock:
            puff(cv, (25.5, 23.0), 2.4, P.steam, 0.1, seed=5)
            dot(cv, (28.5, 21.5), P.copper, 0)
            dot(cv, (29.5, 24.5), P.copper, 1)
        for k in range(p.leak):
            cv.part(line=False)
            dot(cv, (15.5 + k, 23.5 + 2 * k), P.pilot, 3)
        return finish(cv)

    # ------------------------------------------------------------------ the clips
    def clips(self):
        F = lambda **kw: self.draw(LPose(**kw))  # noqa: E731
        out = dict(level=0, glow=-1.0, crack=True, eye=0.0, up=-0.5)
        down = dict(out, lying=True, tilt=PI / 2, dx=-8, dy=-1)
        return [
            clip("idle", [F(b=breath(i, 6), dy=-(i in (2, 3, 4)), level=(4, 4, 5, 5, 4, 4)[i], sway=0.2 * sway(i, 6),
                            eye=blink(i, 6), cup=3 * (i == 3), glow=0.25 * (i in (2, 3)), breath=(0, 0, 0, 1, 2, 3)[i])
                          for i in range(6)], fps=6),
            clip("telegraph", [
                F(up=0.5, level=5, glow=0.25, frown=0.3),
                F(up=1.0, level=6, glow=0.5, frown=0.3, b=0.5),
                F(up=1.0, level=7, glow=0.5, frown=0.3, b=1.0, beak=2),
                F(up=1.05, level=7, glow=0.75, wide=1, frown=0.3, b=1.0, beak=2, lit=1, dx=-1),
                F(up=1.1, level=7, glow=1.0, wide=1, frown=0.3, b=1.0, beak=2, lit=2, drops=2)],
                durations=[0.16, 0.17, 0.18, 0.19, 0.20]),
            clip("attack", [F(beak=1 - i, level=(7, 7, 6, 5, 4, 3)[i], glow=(1.0, 0.75, 0.75, 0.5, 0.5, 0.25)[i],
                              wide=int(i < 2), blown=1.0 - 0.3 * (i % 2), up=0.0, sway=0.1 * (-1) ** i, frown=0.3, jet=i,
                              lit=max(0, 2 - i), b=1 - i / 5, dx=-1)
                            for i in range(6)], durations=[0.05, 0.17, 0.17, 0.17, 0.17, 0.17], events=[(0, "fire")]),
            clip("hurt", [flash(shift(F(eye=0.0, up=0.3), -1, 0)), shift(F(eye=0.5, glow=-0.5), 1, 0)], fps=12, loop=False),
            clip("death", [
                flash(F(eye=0.0, up=0.4)),
                F(eye=0.0, up=0.3, crack=True, level=3, glow=-0.5, leak=2),
                F(**out),
                F(**dict(out, tilt=math.radians(32), dy=1, dx=-4, beak=1)),
                F(**down, less=1, knock=True)]
                + steam_death(F(**down, grey=True, less=4), 2, P.steam), fps=9, loop=False),
        ]


emit(Lichevent, __name__)
