"""Outremonde, les Racines suspendues: the Bogue (24x24, box 14x14), a chestnut bur that shuts and rolls.

Three layers: the chestnut of bark in the slit, the shell of leaf bracts in rows under twelve spines, the pearl of
sap under the eye. Shut, the pearl only shows as a line of light along the seam (telegraph, roll).

    python3 tools/assetgen/characters/outremonde_bogue.py [--assets DIR] [--scale 4 --out DIR] [--contact FILE.png]
"""
from outremonde_common import *  # noqa: F401,F403

P = PAL["racines"]
W, H = 24, 24
C = (12.0, 14.0)  # the centre of the shell, idle
R = 7.0           # its radius: x 5-19, y 7-21
EPS = 0.02        # a 1-pixel stroke on a pixel boundary (the shell is 14 wide: no middle column) always falls the same side
SPINES = [2, 3, 2, 1, 2, 3, 3, 3, 2, 0, 2, 2]  # lengths, one every 30 degrees from the front; the crest takes the top
ROOT = (18.5, 14.0)  # where the bracts fan from: behind the slit
BRACTS = [(ROOT[0] - d * math.cos(math.radians(a)), ROOT[1] - d * math.sin(math.radians(a)))  # back to front, each row
          for d, fan in ((9.8, (-28, 28, 0)), (5.4, (-52, 52, -17, 17))) for a in fan]  # over the last
AIR = (95, 55)  # on its back: where the two feet leave the shell (degrees from the front, clockwise)
HALF, TIP, RIM = 2.5, 0.8, 0.2  # a bract's half width, its pale point's, how much lighter this is
# at x1 seven bracts would be specks: three big leaves in two rows, `.` the line between them, `A` a leaf's pale point
LEAVES = np.array([list(row) for row in (
    "    oooooo    ",
    "   oooooooo   ",
    "  oooooooooo  ",
    " Aoooo....... ",
    "Aooo..oooooooo",
    "Aoo.AAoooooooo",
    "oo.Aoooooooooo",
    "...ooooooooooo",
    "oo.ooooooooooo",
    "ooo..ooooooooo",
    " oooo........ ",
    "  oooooooooo  ",
    "   oooooooo   ",
    "    oooooo    ")])
CONTRACT = [("idle", 4), ("walk", 6), ("telegraph", 5), ("attack", 4), ("recover", 4), ("hurt", 2), ("death", 6)]


class BPose(Pose):
    DEFAULTS = dict(dx=0.0, dy=0.0, rot=0.0, sq=0.0,  # the shell: moved, turned (clockwise), squashed by `sq` pixels
                    open=1.0, eye=1.0, glow=0,        # the slit 0..1; the eye 1 / 0.5 / 0 / "x"; the pearl 0 1 2, "dull"
                    seam=0,                           # shut: the seam's light, 1 (its middle alight) .. 4 white
                    bristle=0.0, droop=0.0,           # the spines: longer by, hanging by
                    feet="stand", step=None, kick=(0.0, 0.0),  # "stand" (on the ground), "air" (on its back), None
                    crest=0.0, sway=0.0,              # the tuft: -1 flat, 0 at rest, 1 erect
                    crack=False, streaks=False, star=None)


def _fit(q, u, ln):
    """`ln` shortened until the tip of a spine from `q` towards `u` stays inside the frame, its outline too (but the
    ground may cut that)."""
    while ln > 0 and not (1.0 <= q[0] + u[0] * (ln - 0.5) < W - 1.05 and 1.0 <= q[1] + u[1] * (ln - 0.5) < H - 0.05):
        ln -= 0.25
    return ln


def _stroke(cv, a, b, m, tone, decal=False):
    """A 1-pixel stroke between two frame points."""
    cv.line((a[0] + EPS, a[1] + EPS), (b[0] + EPS, b[1] + EPS), m, inten=T[tone], decal=decal)


def _spine(cv, surf, u, ln):
    """One spine from the surface point `surf` towards `u`, its tip pale (call `cv.part(line=False)` first)."""
    ln = _fit(surf, u, ln)
    if ln <= 0:
        return
    tip = (surf[0] + u[0] * (ln - 0.5), surf[1] + u[1] * (ln - 0.5))
    _stroke(cv, (surf[0] + u[0] * 0.5, surf[1] + u[1] * 0.5), tip, P.leaf, 1 if u[0] + u[1] < 0.5 else 2)
    _stroke(cv, tip, tip, P.leaf, 0)


def _unit(x, y):
    d = math.hypot(x, y) or 1.0
    return x / d, y / d


def _corner(q):
    return (math.floor(q[0] + 0.5), math.floor(q[1] + 0.5))  # the middle of a 2x2 block


def pearl(cv, c, glow, clip):
    """The heart: a 2x2 pearl of sap in the slit, its top left pixel the lightest of the sprite."""
    q = _corner(cv.T(c))
    cv.part(line=False)

    def ring(r, tone, clip=clip):
        cv.disc(q, r, P.sap, flat=T[tone], decal=True, clip=clip)
    if glow == "dull":
        return ring(1.0, 2)
    if glow >= 2:  # it swells: the glow passes the slit, under the bracts
        ring(2.3, 3, None)
        ring(2.0, 1, None)
        ring(1.0, 0, None)
    else:
        ring(2.0, 3 - glow)
        ring(1.0, 1 - glow, None)
        cv.disc((q[0] - 0.5, q[1] - 0.5), 0.56, P.sap, flat=T[0], decal=True)


def plumage(cv, shell, c, turn, sy):
    """The big leaves over the x1 `shell`: LEAVES turned by whole quarters (`turn`), so that nothing flickers when the
    ball only sways; the light of the ball in flat bands, a lighter rim along the lit side of the lines."""
    x, y, ct, st = cv.px - c[0], cv.py - c[1], (1, 0, -1, 0)[turn % 4], (0, 1, 0, -1)[turn % 4]
    u, v = x * ct + y * st, (y * ct - x * st) / sy
    g = np.where(shell, LEAVES[tuple(np.clip(np.floor(q + R), 0, 13).astype(int) for q in (v, u))], " ")
    ball, line = np.clip(P.leaf.quantise(cv.inten), 1, 3), g == "."
    rim = (np.roll(line, 1, 0) | np.roll(line, 1, 1)) & (ball == 2) & (turn == 0) & (y < 2)
    tone = np.where(line, np.where(ball == 3, 4, 3), np.where((g == "A") & (x + y < -2.5), 0, ball - rim))
    cv.put(shell, np.array(T)[tone], P.leaf, decal=True)


def calm(img, shell):
    """The x1 frame without lone light pixels on the leaves (a squash drops a row, the slit covers their neighbours)."""
    ramp = np.array(P.leaf.ramp, np.uint8)
    for k in (0, 1):
        light = np.any([(img == ramp[j]).all(-1) for j in range(k + 1)], axis=0)
        near = np.any([np.roll(light, (d, e), (0, 1)) for d in (-1, 0, 1) for e in (-1, 0, 1)
                       if 0 < abs(d) + abs(e) < 3 - k], axis=0)
        img[shell & light & ~near] = ramp[k + 1]
    return img


def seam(cv, lvl):
    """Shut: the pearl is a line of light along the seam, wider, whiter and from pole to pole with `lvl` (1..4)."""
    pts = [(14.0, 8.6), (15.6, 10.4), (16.4, 12.6), (16.4, 15.4), (15.6, 17.6), (14.0, 19.4)]
    cv.part(line=False)
    if lvl < 2:
        pts = pts[1:-1]
    cv.tchain(pts, [1.5] * len(pts), P.sap, flat=T[3 if lvl < 3 else 2], decal=True)
    for k, (a, b) in enumerate(zip(pts[:-1], pts[1:])):
        _stroke(cv, cv.T(a), cv.T(b), P.sap, 0 if lvl == 4 or (lvl == 3 and 0 < k < 4) else 1, decal=True)
    if lvl < 3:  # its middle first
        _stroke(cv, cv.T((16.4, 14.0 - 0.7 * (lvl - 1))), cv.T((16.4, 14.0 + 0.7 * (lvl - 1))), P.sap, 0, decal=True)


def husk(cv, c, r, face, n=5):
    """Half a shell fallen open, its cut looking towards `face`: the pale thickness of the shell along the cut."""
    f = (math.cos(face), math.sin(face))

    def cut(px, py):
        return (px - c[0]) * f[0] + (py - c[1]) * f[1]
    cv.part()
    cv.disc(c, r, P.leaf, bias=-0.2, within=lambda px, py: cut(px, py) <= 0.0)
    cv.part()
    cv.disc(c, r - 0.9, P.root, bias=-0.1, within=lambda px, py: (cut(px, py) <= 0.0) & (cut(px, py) > -1.05))
    cv.part(line=False)
    for j in range(n):
        a = face + PI + (j - (n - 1) / 2.0) * 0.62
        u = (math.cos(a), math.sin(a))
        if r > 4 or u[1] < 0.7:  # a cup sits on the ground: none under it
            _spine(cv, (c[0] + u[0] * r, c[1] + u[1] * r), u, 2 if r > 4 else 1.5)


def nut(cv, c, r, tilt=0.0):
    """The chestnut out of its shell: glossy bark on its pale base, the eye shut, the heart gone out."""
    at = frame(c, tilt)
    cv.part()
    body = cv.disc(c, r, P.bark, bias=-0.12)
    if r >= 2:
        cv.ellipse(at(0.0, r), r * 0.8, r * 0.42, P.root, ang=tilt, flat=T[2], decal=True, clip=body)
    cv.part(line=False)
    if r >= 2.5:
        q = _corner(at(1.0, -1.0))
        cv.capsule((q[0] - 0.5, q[1] + 0.5), (q[0] + 0.5, q[1] + 0.5), 0.5, 0.5, DARK, flat=0.3, decal=True, clip=body)
        cv.disc(_corner(at(-1.0, 0.0)), 1.0, P.sap, flat=T[3], decal=True, clip=body)
    else:
        q = at(0.5, -0.3)
        cv.disc((math.floor(q[0]) + 0.5, math.floor(q[1]) + 0.5), 0.8, P.sap, flat=T[3], decal=True, clip=body)


class Bogue:
    ID = "bogue"
    W, H = W, H
    BOX = (5, 10, 19, 24)
    HEART = (16, 17)  # the middle of the pearl (pixels x 15-16, y 16-17)
    EYE = (16, 13)    # the middle of the eye (pixels x 15-16, y 12-13)

    def draw(self, p):
        sy = 1.0 - p.sq / 14.0
        cv = TCanvas(W, H, rot=p.rot, center=C, offset=(p.dx, p.dy + R * (1.0 - sy)), scale=(1.0, sy))
        c = cv.T(C)

        # the feet of bark, behind the shell
        cv.part()
        for k, x in enumerate((8.0, 14.0)):
            if p.feet == "stand":
                gx, gy = gait(p.step, k * PI, 1.0, 1.5)
                x0, y0 = x + p.dx + gx, 21.0 + gy
                # the ankle in shadow, the top, the sole
                for tone, ya, cut in ((4, -1, 0.0), (4, 0, 0.0), (1, 1, 0.45), (2, 2, 0.0)):
                    cv.poly([(x0 + cut, y0 + ya), (x0 + 3 - cut, y0 + ya), (x0 + 3, y0 + ya + cut), (x0 + 3, y0 + ya + 1),
                             (x0, y0 + ya + 1), (x0, y0 + ya + cut)], P.bark, flat=T[tone])
            elif p.feet == "air":  # on its back: they kick
                a = math.radians(AIR[k])
                at = frame(C, a)
                cv.tcapsule(at(5.5, 0.0), at(8.9, p.kick[k]), 1.2, 1.5, P.bark, bias=0.05)

        # the crest: a tuft of three dry hairs fanned from one root on the shell
        e = p.crest
        up = max(e, 0.0)
        cv.part()
        root = cv.T((12.5, 6.5 - 0.4 * (e < 0)))
        cr, sr = math.cos(p.rot), math.sin(p.rot)

        def hair(x, y):
            q = (root[0] + x * cr - y * sr, root[1] + x * sr + y * cr)
            if Canvas.SCALE == 1:  # from pixel to pixel: true diagonals
                q = [math.floor(root[i]) + 0.5 + round(q[i] - root[i]) for i in (0, 1)]
            return min(max(q[0], 1.5), W - 1.5), min(max(q[1], 1.5), H - 1.5)
        _stroke(cv, hair(-1.0, 0.0), hair(1.0, 0.0), P.seed, 3)
        for k in (-1, 1, 0):  # the middle hair last, the longest and palest
            if e < 0:
                tip = hair(2.0 * k - 1.0, -1.0 - (k == 0))
            else:
                lean = max(0.0, k * p.sway)  # the one it sways towards comes down, the others follow it
                tip = hair(k * (3.0 + 1.2 * up) + p.sway - k * lean, lean - (2.0 + 2.5 * up if k else 3.0 + 3.0 * up))
            step = k and e >= 0 and Canvas.SCALE == 1  # one pixel out, one up from the root's end: a true diagonal
            _stroke(cv, hair(2.0 * k, -1.0) if step else hair(0.8 * k, 0.0), tip, P.seed, 2 + (k > 0))

        # the shell: one ball, its bracts in rows (each a pointed leaf with the light of the ball, its tip paler)
        cv.part()
        shell, k, body = cv.tdisc(C, R, P.leaf, bias=-0.2), cv._r(1.0), cv.cur
        if Canvas.SCALE == 1:
            plumage(cv, shell, c, round(p.rot / (PI / 2)), sy)
        for b in BRACTS if Canvas.SCALE > 1 else ():
            q, u = cv.T(b), _unit(b[0] - ROOT[0], b[1] - ROOT[1])
            u = (u[0] * cr - u[1] * sr, u[0] * sr + u[1] * cr)

            def bract(px, py, q=q, u=u, rim=99.0, half=HALF):
                f = ((px - q[0]) * u[0] + (py - q[1]) * u[1]) / k
                g = np.abs((py - q[1]) * u[0] - (px - q[0]) * u[1]) / k
                e = 2.7 - 0.32 * g * g - f  # how far inside its rounded edge
                return (e >= 0) & (e < rim) & (g <= half)
            cv.part()
            cv.tdisc(C, R, P.leaf, bias=-0.2, within=bract)
            cv.tdisc(C, R, P.leaf, bias=RIM - 0.2, within=lambda px, py, bract=bract: bract(px, py, rim=1.0, half=TIP))
        cv.part(line=False)  # the spines, on the shell
        for k, ln in enumerate(SPINES):
            if ln and not (p.feet == "air" and k in (2, 3)) and not (e > 0.4 and k == 10):  # the feet, the tuft
                ub = (math.cos(k * PI / 6), math.sin(k * PI / 6))
                surf = cv.T((C[0] + ub[0] * R, C[1] + ub[1] * R))
                _spine(cv, surf, _unit(surf[0] - c[0], surf[1] - c[1] + p.droop * R), max(1.0, ln + p.bristle))
        # a young leaf laid back at the foot of the tuft
        leaf(cv, (11.8, 7.3), PI + 0.15 + 0.9 * up - 0.25 * (e < 0), 4.6 + 0.6 * up, 1.4, P.leaf, vein=False)
        if p.crack:
            pts = [cv.T(q) for q in ((12.5, 7.2), (11.4, 11.0), (13.3, 14.5), (12.2, 20.7))]
            for a, b in zip(pts[:-1], pts[1:]):
                _stroke(cv, a, b, DARK, 4, decal=True)

        # the slit on the chestnut: the eye, the pearl; or the seam
        if p.open > 0:
            w = 2.0 * p.open
            cv.part()
            slit = cv.tellipse((18.0 - w, 14.0), w, 4.0, P.bark, bias=-0.3)
            if p.eye == "x":  # wide open, a dark cross on the lit bark
                q = [math.floor(v) + 0.5 for v in cv.T((15.8, 12.8))]
                slit = slit | cv.disc(q, 2.1, P.bark, flat=T[1], clip=shell)
                for s in (-1, 1):
                    cv.capsule((q[0] - 1, q[1] - s), (q[0] + 1, q[1] + s), 0.5, 0.5, DARK, flat=T[4], decal=True)
            pearl(cv, self.HEART, p.glow, slit)
            if p.eye != "x":
                eye(cv, self.EYE, 1.0, P.eye, open=p.eye, lid=P.bark)
        elif p.seam:
            seam(cv, p.seam)

        cv.part(line=False)
        if p.streaks:  # the roll: two streaks of speed behind
            for y in (10.5, 19.5):
                cv.line((0.5, y), (1.5, y), P.bare(P.leaf), inten=T[0])
        if p.star is not None:  # stunned: two sparks take turns
            for k, q in enumerate(((8.5, 3.5), (16.5, 2.5))):
                if k == p.star:
                    for d in (-1, 1):
                        cv.disc((q[0] + d, q[1]), 0.56, P.sap, flat=T[1])
                        cv.disc((q[0], q[1] + d), 0.56, P.sap, flat=T[1])
                    cv.disc(q, 0.56, P.sap, flat=T[0])
                else:
                    cv.disc(q, 0.56, P.sap, flat=T[2])
        return calm(finish(cv), cv.pid == body) if Canvas.SCALE == 1 else finish(cv)

    def fall(self, k):
        """The death after the crack (k = 2..5): the halves open and wither into two cups, the chestnut rolls out."""
        c, r, face, nc, nr, tilt = {2: ((7.6, 15.6), 5.6, -0.55, (12.0, 21.0), 3.0, 0.0),
                                    3: ((6.4, 18.6), 4.4, -1.1, (14.0, 21.0), 3.0, 1.2),
                                    4: ((4.5, 21.2), 2.8, -1.3, (14.0, 22.0), 2.0, 1.57),
                                    5: ((4.0, 22.0), 2.5, -1.5, (14.5, 22.5), 1.5, 1.57)}[k]
        cv = TCanvas(W, H)
        for x, f in ((c[0], face), (W - c[0] + (k == 4) * 0.6, PI - face)):  # room for the chestnut
            husk(cv, (x, c[1]), r, f, 5 if k < 5 else 0)
        if k == 5:  # their spines have dropped, one lies between
            cv.part(line=False)
            _spine(cv, (8.0, 23.5), (1.0, 0.0), 3)
        nut(cv, nc, nr, tilt)
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(BPose(**kw))  # noqa: E731
        ball = dict(open=0.0, feet=None, dy=1.0)  # shut, on the ground
        back = dict(dy=1.0, feet="air", crest=-1.0)  # on its back
        hurt = dict(dx=-2.0, sq=2.0, droop=0.5, bristle=-1.0, eye=0.0, glow="dull", crest=-1.0, rot=-0.1)
        out = [
            clip("idle", [F(), F(sq=1.0, sway=-1.0), F(eye=0.0, sway=0.0), F(glow=1, sway=1.0)], fps=5),
            clip("walk", [F(step=TAU * i / 6, rot=0.12 * sway(i, 6), dy=-float(i % 3 == 1), sway=-sway(i, 6, 0.15),
                            glow=i % 3 == 0) for i in range(6)], fps=8, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(open=0.5, eye=0.5, glow=2, crest=0.3),
                               F(open=0.0, seam=1, crest=0.5),
                               F(seam=2, crest=0.7, **ball),
                               F(seam=3, crest=1.0, bristle=1.0, dx=-1.0, rot=-0.38, **ball),
                               F(seam=4, crest=1.0, bristle=1.0, rot=-0.16, **ball)],
                 durations=[0.10, 0.10, 0.12, 0.14, 0.14]),
            clip("attack", [F(rot=i * PI / 2, seam=4, crest=-1.0, bristle=1.0, streaks=i % 2 == 1, **ball)
                            for i in range(4)], fps=16, loop=True),
            clip("recover", [F(rot=-2.2, eye="x", kick=(-1.2, 1.2), star=0, **back),
                             F(rot=-1.9, eye="x", kick=(1.2, -1.2), star=1, **back),
                             F(rot=-2.0, eye="x", kick=(-1.2, 1.2), star=0, **back),
                             F(rot=-1.7, eye="x", kick=(-1.0, -2.0), star=1, **back)],
                 durations=[0.12, 0.14, 0.16, 0.20]),
            clip("hurt", [flash(F(**hurt), 0.5), F(**dict(hurt, dx=-1.0, sq=1.0, eye=0.5, rot=0.0))], fps=12, loop=False),
            clip("death", [flash(F(**hurt), 0.5), F(**dict(hurt, dx=0.0, crack=True))] + [self.fall(k) for k in (2, 3, 4, 5)],
                 fps=10, loop=False),
        ]
        assert [(n, len(f)) for n, f, _ in out] == CONTRACT, "the game's definitions name these clips and counts"
        assert out[0][1][0][-1, :, 3].any(), "idle: the feet stand on the last row"
        return out


emit(Bogue, __name__)
