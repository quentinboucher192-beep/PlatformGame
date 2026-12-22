"""Outremonde, les Racines suspendues: the Samarelle (32x32, box 14x12), a living winged seed that hovers on its
one long blade, a rotor seen at an angle, and sows a slow curtain of small samaras.

    python3 tools/assetgen/characters/outremonde_samarelle.py [--assets DIR] [--scale 4 --out DIR] [--contact F.png]

Three layers: the seed of bark, a calyx of leaves in two rows trailing from its back, the heart of sap (pink) at
the root of the blade. The crest: a forked twig, a bud on each tip. The blade's membrane has no outline (the
region's rule). The clips' names, order, frame counts and durations are quoted by data/enemies/samarelle.json."""
from outremonde_common import *  # noqa: F401,F403
from outremonde_common import raster

P = PAL["racines"]
C = (16.0, 18.0)       # the seed's centre (idle, frame 0): an oval 10x8 in x 11-20, y 14-21
A = (13.5, 14.5)       # where the blade is rooted, and the heart
RAD = math.radians

# the rotor, one turn in six frames: (angle in degrees, length, width, behind the seed)
SPIN = [(-129.5, 14.5, 6.0, False), (-90.0, 12.0, 5.0, False), (-45.0, 15.0, 6.0, False),
        (-8.0, 14.5, 3.0, False), (197.0, 11.0, 4.5, True), (183.0, 12.5, 6.0, False)]
BOB = [0, 1, 1, 0, -1, -1]


class SPose(Pose):
    DEFAULTS = dict(dx=0.0, dy=0.0, tilt=0.0, swell=0.0, blade=SPIN[0], curl=0.0, loose=None, glow=0.0, eye=1.0,
                    crest=0.0, rad=0.0, roots=1.0, babies=None, split=None, shed=((),))


def blade(cv, at, ang, ln, wd, back=False, curl=0.0):
    """The one wing, in frame pixels: rooted at `at`, `ln` long towards `ang`, `wd` wide; a straight thick leading
    edge (the side it turns to), a round trailing edge with a pale rim, a shorter, deeper layer over the root, veins
    out from the rib. `back`: seen from behind the seed, one tone deeper. Under 3.5 wide it is seen edge-on: the rib
    and a sliver of membrane."""
    k, w, c, s = 1 if back else 0, wd - 1.0, math.cos(ang), math.sin(ang)
    u = (cv.px - at[0]) * c + (cv.py - at[1]) * s
    v = (cv.py - at[1]) * c - (cv.px - at[0]) * s - curl * (np.clip(u, 0.0, ln) / ln) ** 2 * ln

    def out(ln, w):
        """How far the trailing edge of a blade `ln` long and `w` wide stands from the rib: a soft rise, a round end."""
        t = np.clip(u / ln, 0.0, 1.0)
        return np.where(t < 0.62, 0.8 + (w - 0.8) * np.sin(PI / 2 * np.minimum(t / 0.62, 1.0)) ** 1.2,
                        w * np.sqrt(1.0 - (np.maximum(t - 0.62, 0.0) / 0.38) ** 2))

    def lay(sel, tone):
        return cv.put(sel, T[min(3, tone + k)], P.spore)
    cv.part(line=False)
    lead = 1.05 * np.sqrt(np.clip((1.0 - np.clip(u / ln, 0.0, 1.0)) / 0.12, 0.0, 1.0))
    whole = lay(((u >= 0.9) | (np.hypot(u - 0.9, v) <= 1.1)) & (u <= ln) & (v <= lead) & (v >= -out(ln, w)), 1)
    if w >= 2.5:
        x1, n = cv.R == 1, 3 if wd > 5.0 else 2
        if x1:  # whole columns or rows of pixels, 3 apart: a slanted vein would break up into a checker
            up = abs(s) > 1.1 * abs(c)  # across the blade, or swept on the diagonal
            d, p = (s, cv.py) if up else (c, cv.px)
            j = (np.floor(p) - math.floor(at[up] + d * ln * 0.4)) * math.copysign(1.0, d)  # pixels past the first vein
            veins = (j % 3 == 0) & (j >= 0) & (j < 3 * n)
        else:  # a fan swept towards the tip, each cell of the membrane bulging into the rim
            cell = (u + 0.55 * v - 0.05 * v * v) / ln * 5.2 - 0.6
            veins = (np.abs(cell - np.round(cell)) < 0.13) & (cell > 0.5) & (cell < 3.5)
        rim = raster._disc_max((~whole).astype(np.int32), 1) if x1 else v < 0.45 + 0.3 * np.abs(np.cos(PI * cell)) - out(ln, w)
        lay(whole & veins, 2)
        lap, wide = (0.36, 0.6) if x1 else (0.52, 0.72)
        small = whole & (v >= -out(ln * lap, w * wide)) & (u < ln * lap)  # the layer over the root
        if not x1:
            lay(small, 0)
            small = whole & (v >= 0.35 - out(ln * lap, w * wide)) & (u < ln * lap - 0.35)
        if not (x1 and back):  # too dark a stub there
            lay(small, 2)
        lay(whole & (rim > 0) & (v < -0.3) & (u > ln * 0.22), 0)
    rib = (v > (0.05 if cv.R == 1 else -0.4)) & (u < ln - 0.8) if w >= 2.5 else v > 1.6 * (u / ln) ** 2 - 0.4
    lay(whole & rib, 2)  # the thick leading edge
    lay(whole & ((u / (0.31 * ln)) ** 2 + (v / 1.25) ** 2 < 1.0), 3)  # deeper towards its root


def core(cv, at, glow):
    """The heart at the root of the blade, a bulb of its own. `glow` below 1 is the kit's (-1 out, -0.5 dull, 0 at
    rest: a 3x3 pearl, its middle bright), but at 0.5, the idle's pulse, only the middle grows, to a cross: the white
    3x3 belongs to the attack. From 1 it flares, pixel-true: 1 a 5x5 pearl with a white cross, 1.5 a white 3x3
    middle, 2 its glow also spills on the seed and the blade."""
    q = cv.T(at)
    q = (math.floor(q[0]) + 0.5, math.floor(q[1]) + 0.5)
    if glow < 1.0:
        heart(cv, at, 1.5, P.spore, pulse=min(glow, 0.0), decal=False)
        if glow > 0.0:
            cv.disc(q, 1.05, P.spore, flat=T[0])
        return
    cv.part(line=False)
    if glow >= 2.0:
        cv.disc(q, 3.5, P.spore, flat=T[2], decal=True)
    cv.disc(q, 2.5, P.spore, flat=T[1])
    cv.disc(q, 1.5 if glow >= 1.5 else 1.3, P.spore, flat=T[0])


def shell(cv, c, s, lean, cup):
    """Half of the split seed (s = -1 the left one, +1 the right one): `cup` False, a half of the seed tipping away
    from the crack, its cut face pale; True, a small empty shell lying open."""
    cv.part()
    if cup:
        cv.ellipse(c, 2.5, 1.9, P.bark, ang=s * lean)
        return cv.ellipse((c[0] - s * 0.5, c[1] - 0.5), 1.5, 0.56, P.seed, flat=T[0], decal=True)
    kx, ky = s * math.cos(lean), math.sin(lean)  # the kept side: away from the crack

    def side(px, py):
        return (px - c[0]) * kx + (py - c[1]) * ky
    cv.ellipse(c, 5.0, 4.0, P.bark, ang=s * lean, within=lambda px, py: side(px, py) >= 0.0)
    cv.ellipse(c, 4.0, 3.0, P.seed, ang=s * lean, flat=T[0], decal=True, within=lambda px, py: abs(side(px, py) - 0.5) <= 0.5)


def baby(cv, c, hang=0.0):
    """A small samara, a 2x2 seed and its wing. `hang` > 0: still held under the belly, the wing dangling that
    long, its rib on the right (a key on its tree); 0: let go, it falls seed first, the wing up behind it."""
    cv.part(line=False)
    if hang:
        cv.tcapsule((c[0], c[1] + 1.0), (c[0], c[1] + 0.2 + hang), 0.75, 1.0, P.spore, flat=T[1])
        cv.tcapsule((c[0] + 0.5, c[1] + 1.0), (c[0] + 0.5, c[1] + 0.4 + hang), 0.45, 0.45, P.spore, flat=T[2], decal=True)
    else:
        cv.tcapsule((c[0] - 0.5, c[1] - 1.5), (c[0] - 1.6, c[1] - 2.6), 0.5, 0.75, P.spore, flat=T[1])
    cv.part()
    cv.tdisc(c, 1.0, P.bark, flat=T[0])


def dropped(cv, leaves, twig=None):
    """What the seed sheds as it breaks: loose leaves (x, y, angle, length) and a twig of the crest (x, y, angle)."""
    for x, y, a, ln in leaves:
        leaf(cv, (x - cv.t_off[0], y - cv.t_off[1]), RAD(a), ln, 1.3, P.leaf)
    if twig:
        tip = polar(twig[:2], RAD(twig[2]), 4.0)
        cv.part()
        cv.line(twig[:2], tip, P.bark, inten=T[0])
        cv.part(line=False)
        cv.px_set(math.floor(tip[0]), math.floor(tip[1]), P.leaf, inten=T[1])


class Samarelle:
    ID = "samarelle"
    W, H = 32, 32
    BOX = (9, 12, 23, 24)  # pivot [16, 24]

    def draw(self, p):
        cv = TCanvas(self.W, self.H, rot=p.tilt, center=C, offset=(p.dx, p.dy))
        root_at = cv.T(A)
        b = p.blade
        if p.loose:  # the blade torn off (death): (x, y, angle, length, width), in frame pixels
            blade(cv, p.loose[:2], RAD(p.loose[2]), p.loose[3], p.loose[4], back=True)
        if b and b[3]:
            blade(cv, root_at, RAD(b[0]) + p.tilt, b[1], b[2], back=True, curl=p.curl)
        if p.split is not None:  # the seed in two on the ground: (half the gap, lean, lying open)
            for s in (-1, 1):
                shell(cv, cv.T((C[0] + s * p.split[0], C[1] + (1.5 if p.split[2] else 0.0))), s, p.split[1], p.split[2])
            dropped(cv, *p.shed)
            return finish(cv)
        # two rootlets, fine uneven filaments that part from each other; `roots`: how long
        for k, (x, a, ln, cu) in enumerate(((15.0, 103.0, 5.0, 0.2), (17.2, 80.0, 2.3, -0.2))):
            cv.part()
            cv.tchain(root_pts((x, 21.0), RAD(a + 20 * p.rad * (1.0 - 0.3 * k)), ln * p.roots, n=4, curl=cu - 0.15 * p.rad),
                      [0.6, 0.55, 0.5, 0.5, 0.5] if cv.R == 1 else [0.6, 0.5, 0.4, 0.3, 0.2], P.bark, flat=T[1])
        if p.babies is not None:  # the three small samaras: (how far under the belly, how long they hang)
            for x, y in ((13.0, 22.0), (17.0, 23.0), (21.0, 22.0)):
                baby(cv, (x, y + p.babies[0]), p.babies[1])
        up, back = max(0.0, p.crest), min(0.0, p.crest)  # the crest: a forked twig, a bud on each tip
        sa = RAD(-80 + 26 * back)
        fork = polar((18.0, 14.8), sa, 2.3 + 0.7 * up)
        cv.part()
        cv.tline((18.0, 14.8), fork, P.bark, inten=T[0])
        for k, (da, ln) in enumerate(((-30.0 + 14.0 * up, 2.6), (44.0 - 20.0 * up, 3.4))):
            tip = polar(fork, sa + RAD(da + 7.0 * p.rad * (1.0 - up)), ln + up)
            cv.part()
            cv.tline(fork, tip, P.bark, inten=T[0])
            cv.part(line=False)
            cv.tpx((math.floor(tip[0]), math.floor(tip[1])), P.leaf, inten=T[0 if up > 0.5 else 1])
            if cv.R != 1:  # finer: the bud opens in a point
                cv.tcapsule(tip, polar(tip, sa + RAD(da), 1.0), 0.62, 0.12, P.leaf, flat=T[0 if up > 0.5 else 1])
        blob(cv, [(C, 5.0 + 0.5 * p.swell, 4.0 + 0.5 * p.swell, 0.0)], P.bark)
        cv.tline((11.5, 18.5), (15.5, 19.5), P.bark, inten=T[3], decal=True)  # the seam along the long axis
        cv.tline((15.5, 19.5), (20.5, 18.5), P.bark, inten=T[3], decal=True)
        # the calyx: a fan of leaves trailing from the back, a long row and a short pale row over it; it flutters,
        # streams when the seed moves, bristles with the crest
        leaf_wing(cv, (13.6, 18.4), RAD(198 + 10 * p.rad + 8 * up), 7.0, P.leaf, n=3,
                  spread=1.25 + 0.3 * up + 0.6 * back, rows=2, m2=P.moss, wd=1.6)
        if b and not b[3]:
            blade(cv, root_at, RAD(b[0]) + p.tilt, b[1], b[2], curl=p.curl)
        eye(cv, (17.0, 17.0), 1.0, P.eye, open=p.eye)
        ex, ey = (math.floor(q + 0.5) for q in cv.T((17.0, 17.0)))  # the far eye, half as wide, bark on both sides
        cv.part(line=False)
        if p.eye > 0.25:
            cv.capsule((ex + 2.5, ey - 0.5), (ex + 2.5, ey + 0.5), 0.56, 0.56, P.eye, flat=T[1])
        cv.px_set(ex + 2, ey, DARK, inten=T[4])  # its pupil, or its lid closed
        core(cv, A, p.glow)
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(SPose(**kw))  # noqa: E731
        up = lambda a, ln=14.0: (a, ln, 5.0, False)  # noqa: E731  (the blade stood up)
        hurt = dict(dx=-2.0, glow=-0.5, blade=(102.0, 14.0, 4.0, False), curl=0.12, eye=0.0, crest=-0.6, rad=-1.0)
        dead = dict(blade=None, glow=-1.0, eye=0.0, crest=-1.0)
        out = [
            clip("idle", [F(blade=SPIN[i], dy=BOB[i], rad=sway(i, 6), glow=0.5 if i == 4 else 0.0)
                          for i in range(6)], fps=12),
            clip("move", [F(blade=SPIN[i], dy=BOB[i], tilt=0.14, crest=-1.0, rad=-1.0 + 0.4 * sway(i, 3),
                            glow=0.5 if i == 4 else 0.0) for i in range(6)], fps=16),
            clip("telegraph", [
                F(blade=up(-104.0, 12.5), glow=1.0, crest=0.85, swell=0.5, dy=0.0),
                F(blade=up(-94.0), glow=1.5, crest=1.0, swell=1.0, dy=1.0, rad=0.5),
                F(blade=up(-86.0), glow=2.0, crest=1.0, swell=1.0, dy=1.0, rad=-1.0, roots=0.8,
                  babies=(2.0, 2.0)),
                F(blade=up(-92.0, 14.5), glow=2.0, crest=1.0, swell=1.0, dy=1.0, rad=-1.2, roots=0.8, babies=(3.0, 3.0))],
                 durations=[0.14, 0.16, 0.18, 0.22]),
            clip("attack", [
                F(blade=(0.0, 14.5, 4.0, False), glow=2.0, crest=1.0, dy=-2.0, rad=1.0, babies=(7.0, 0.0)),
                F(blade=(76.0, 13.0, 5.0, False), curl=-0.65, glow=0.5, crest=0.4, dy=-1.0, rad=0.5),
                F(blade=SPIN[4], glow=0.0, dy=0.0, rad=-0.5),
                F(blade=SPIN[0], glow=0.0, dy=0.0)],
                 durations=[0.06, 0.08, 0.10, 0.14], events=[(0, "fire")]),
            clip("hurt", [flash(F(**hurt)), F(dx=-1.0, blade=(118.0, 13.0, 4.0, False), curl=0.06, eye=0.0, crest=-0.3)],
                 fps=12),
            clip("death", [
                flash(F(**hurt)),
                F(dx=-2.0, dy=1.0, tilt=-0.2, loose=(9.0, 12.0, -125.0, 11.5, 5.0), **dead),
                F(dx=-2.0, dy=4.0, tilt=-0.5, loose=(12.5, 9.0, -150.0, 13.0, 6.0), **dead),
                F(dx=-1.0, dy=9.0, tilt=-0.1, loose=(14.5, 14.0, -172.0, 12.0, 4.0), roots=0.0, **dead),
                F(dx=0.0, dy=9.0, blade=None, loose=(10.5, 20.0, 168.0, 10.0, 5.0), split=(1.6, 0.35, False),
                  shed=(((24.0, 23.0, -40.0, 4.5), (8.0, 30.0, 200.0, 5.0)), (25.0, 30.0, -12.0))),
                F(dx=2.0, dy=10.0, blade=None, loose=(10.5, 28.7, 180.0, 10.0, 3.55), split=(3.4, 0.2, True),
                  shed=(((25.5, 30.0, -8.0, 5.0),),))],
                 fps=10),
        ]
        assert [(n, len(f)) for n, f, _ in out] == [("idle", 6), ("move", 6), ("telegraph", 4), ("attack", 4),
                                                     ("hurt", 2), ("death", 6)], "the sheet's contract"
        return out


emit(Samarelle, __name__)
