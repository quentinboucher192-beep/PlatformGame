"""Shared kit of the gigaboss of « L'Horloger » (raid 2, docs/HORLOGER.md « Les gigaboss de l'Horloger »), drawn before
their fight is coded: le Colosse de givre (boss_o_colosse.py), le Forgeron-fourneau (boss_o_forgeron.py), le Pèlerin
(boss_o_pelerin.py), le Bibliothécaire (boss_o_bibliothecaire.py) and la Sentinelle (boss_o_sentinelle.py).

Each boss is a skeleton (joints placed by its pose: angles, a lean, a crouch) dressed with MASSES: each mass is the union
of a few shapes (capsules, ellipses, polygons) shaded as ONE volume (`Rig.vol`: a height field from its distance to its
own edge, its normals lit by the game's single light, top left, plus a broad gradient across the whole mass), so a limb
and its joint read as one form, never as a pile of primitives. Over the raster's own rules (tools/assetgen/characters/
raster.py: material ramps, a darker contour where a part in front touches a part behind, the 1 px outline) it adds:

  * the shadow a part in front casts on the parts behind it (2 px down-right, one tone darker);
  * a selective outline: each outline pixel a very dark shade of what it borders (darkest away from the light);
  * anti-aliasing by hand: the outer steps of the outline half-filled, the inner corners of the drawing softened;
  * a dithered glow around what shines (eyes, cores), never a soft smear.

Every pixel also records the part of the body it was drawn for (`Rig.tag`): the starting hit parts of each sheet
(assets/hitparts/<sheet>.json, profile « rig », built with the very functions of tools/assetgen/hitparts.py), to be
refined when the boss's fight is coded (data/enemies then names it and hitparts.py rebuilds them; until then
hitparts.py keeps them: AWAITING).

Frames 320x320, pivot [160, 308] (the middle of its feet on the ground), drawn at scale 2.5 in a raid arena: the frames
of the Jardinier (boss_o_jardinier.py), the first of the family. Each boss is designed in a 224x224 space whose ground
is y = 212 (DESIGN_GY), placed in its frame by `Rig.design` (its feet on the pivot, its own scale). Like the Jardinier,
it is half there: a faint double of its edge 2 px off in the colour of its phase (`ghost`). Deterministic (fixed seeds, no clock); `--check` renders once and compares with the files on disk (tests/
test_horloger_gigaboss.cpp);
`--review out.png` writes the labelled preview (x3, dark background: the three phases x its poses, its effects).
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
for _d in (HERE, os.path.dirname(HERE)):
    if _d not in sys.path:
        sys.path.insert(0, _d)

import gigaboss_kit as kit  # noqa: E402
from boss_a_common import C, mat  # noqa: E402,F401  (re-exported for the generators)
from common.palette import OUTLINE  # noqa: E402
from raster import LIGHT3, TCanvas  # noqa: E402
from sheet import ASSETS, dumps  # noqa: E402

import hitparts as HP  # noqa: E402  (tools/assetgen/hitparts.py: the same parts, the same pieces)

W = H = 320
GY = 308
PIVOT = [W // 2, GY]
DESIGN_GY = 212.0
COLUMNS = 12
TAU = 2 * math.pi
L2 = (-0.62, -0.78)  # toward the light, in the picture (top left)
OUT = np.array(OUTLINE[:3], np.float32)


# ============================================================================ poses
class Pose:
    """A frame's pose: its place (dx, dy), its tilt, a flash (hurt), a burst of its power, dust, its fading (death),
    a seed (the sparks), and the boss's own numbers (`p.k`: angles of its limbs, how far it crouches…)."""

    def __init__(self, **k):
        self.dx = k.pop("dx", 0.0)
        self.dy = k.pop("dy", 0.0)
        self.tilt = k.pop("tilt", 0.0)
        self.flash = k.pop("flash", 0.0)
        self.burst = k.pop("burst", 0.0)
        self.dust = k.pop("dust", 0.0)
        self.fade = k.pop("fade", 0.0)
        self.seed = k.pop("seed", 0)
        self.k = k

    def __getattr__(self, name):
        if name.startswith("__"):
            raise AttributeError(name)
        return self.__dict__["k"].get(name, 0.0)

    def get(self, name, default=0.0):
        return self.k.get(name, default)


def lerp(a, b, t):
    return a + (b - a) * t


def mix(p, q, t):
    return Pose(**{**{n: lerp(getattr(p, n), getattr(q, n), t) for n in ("dx", "dy", "tilt", "flash", "burst", "dust", "fade")},
                   **{n: lerp(p.get(n), q.get(n), t) for n in set(p.k) | set(q.k)}, "seed": p.seed})


def ease(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def wave(t, a=1.0):
    return math.sin(t * TAU) * a


def polar(c, ang, r):
    return (c[0] + math.cos(ang) * r, c[1] + math.sin(ang) * r)


def add(a, b):
    return (a[0] + b[0], a[1] + b[1])


def ik(root, target, l1, l2, bend=1.0):
    """Two-bone IK: the middle joint (the raster's ik2), `bend` picking its side."""
    dx, dy = target[0] - root[0], target[1] - root[1]
    d = max(1e-4, min(math.hypot(dx, dy), l1 + l2 - 1e-3))
    a = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
    h = math.sqrt(max(0.0, l1 * l1 - a * a))
    ux, uy = dx / d, dy / d
    return (root[0] + ux * a + uy * h * bend, root[1] + uy * a - ux * h * bend)


def reach(root, target, l1, l2):
    """Where a limb of lengths l1 + l2 from `root` ends when it points at `target` (clamped to its length)."""
    dx, dy = target[0] - root[0], target[1] - root[1]
    d = math.hypot(dx, dy)
    m = l1 + l2 - 0.5
    if d <= m:
        return target
    return (root[0] + dx / d * m, root[1] + dy / d * m)


# ============================================================================ the canvas
def _erode(m, diag):
    out = m.copy()
    out[1:] &= m[:-1]
    out[:-1] &= m[1:]
    out[:, 1:] &= m[:, :-1]
    out[:, :-1] &= m[:, 1:]
    if diag:
        out[1:, 1:] &= m[:-1, :-1]
        out[1:, :-1] &= m[:-1, 1:]
        out[:-1, 1:] &= m[1:, :-1]
        out[:-1, :-1] &= m[1:, 1:]
    return out


def _blur(a):
    out = a.copy()
    out[1:-1, 1:-1] = (a[:-2, :-2] + a[:-2, 1:-1] + a[:-2, 2:] + a[1:-1, :-2] + a[1:-1, 1:-1] * 2 + a[1:-1, 2:] + a[2:, :-2] + a[2:, 1:-1]
                       + a[2:, 2:]) / 10.0
    return out


def dilate(m, n=1):
    for _ in range(n):
        o = m.copy()
        o[1:] |= m[:-1]
        o[:-1] |= m[1:]
        o[:, 1:] |= m[:, :-1]
        o[:, :-1] |= m[:, 1:]
        m = o
    return m


MAX_SIDE = 7900  # px: the largest side of a preview
BAYER = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) + 0.5) / 16.0


def bayer(h, w):
    return np.tile(BAYER, (h // 4 + 1, w // 4 + 1))[:h, :w]


class Rig(TCanvas):
    """A frame being drawn: the raster's canvas (through the pose's transform: its tilt about `center`, its place)
    with masses shaded as volumes, and the part of the body of each pixel (`tag`, one of `names`)."""

    @classmethod
    def design(cls, names, scale=1.0, rot=0.0):
        """A frame drawn in the 224x224 design space (ground y = 212), its feet on the frame's pivot, at `scale`."""
        return cls(names, rot=rot, center=(112.0, DESIGN_GY), scale=(scale, scale), offset=(PIVOT[0] - 112.0, PIVOT[1] - DESIGN_GY))

    def __init__(self, names=(), rot=0.0, center=(112.0, 140.0), offset=(0.0, 0.0), scale=(1.0, 1.0), size=(W, H)):
        super().__init__(size[0], size[1], rot=rot, center=center, offset=offset, scale=scale)
        self.names = list(names)
        self.lab = np.zeros((size[1], size[0]), np.uint8)
        self.tag = None

    # ---------------------------------------------------------------- the part of each pixel
    def put(self, mask, inten, mat_, bias=0.0, decal=False, clip=None, within=None):
        m = super().put(mask, inten, mat_, bias=bias, decal=decal, clip=clip, within=within)
        if not decal and m is not None and m.any():
            self.lab[m] = self.names.index(self.tag) + 1 if self.tag else 0
        return m

    # ---------------------------------------------------------------- shapes (masks, through the transform)
    def m_cap(self, p0, p1, r0, r1=None):
        r1 = r0 if r1 is None else r1
        a, b = self.T(p0), self.T(p1)
        r0, r1 = self._r(r0), self._r(r1)
        dx, dy = b[0] - a[0], b[1] - a[1]
        ll = dx * dx + dy * dy
        qx, qy = self.px - a[0], self.py - a[1]
        t = np.zeros_like(qx) if ll < 1e-6 else np.clip((qx * dx + qy * dy) / ll, 0, 1)
        ex, ey = self.px - (a[0] + t * dx), self.py - (a[1] + t * dy)
        return ex * ex + ey * ey <= (r0 + (r1 - r0) * t) ** 2

    def m_chain(self, pts, radii):
        m = np.zeros((self.h, self.w), bool)
        for i in range(len(pts) - 1):
            m |= self.m_cap(pts[i], pts[i + 1], radii[i], radii[i + 1])
        return m

    def m_ell(self, c, rx, ry, ang=0.0):
        q = self.T(c)
        rx, ry = rx * abs(self.t_s[0]), ry * abs(self.t_s[1])
        a = ang + self.t_rot
        dx, dy = self.px - q[0], self.py - q[1]
        ca, sa = math.cos(a), math.sin(a)
        u = (dx * ca + dy * sa) / max(rx, 1e-3)
        v = (-dx * sa + dy * ca) / max(ry, 1e-3)
        return u * u + v * v <= 1.0

    def m_poly(self, pts):
        return self.poly_mask([self.T(p) for p in pts])

    def m_ring(self, c, r0, r1, ry=None, ang=0.0):
        k = (ry / r1) if ry else 1.0
        return self.m_ell(c, r1, r1 * k, ang) & ~self.m_ell(c, r0, r0 * k, ang)

    # ---------------------------------------------------------------- painting
    def vol(self, mask, mat_, depth=6, bias=0.0, form=0.3, line=True, tag=None, flat=None, decal=False, steep=1.0, light=None, base=-0.17):
        """`mask` painted as one volume: a height rising from its edge over `depth` px (a rounded rim), its normals lit
        from the top left, plus a gradient across the whole mass (`form`). `flat` paints one tone (a plain plate)."""
        if tag is not None:
            self.tag = tag
        if not decal:
            self.part(line)
        if not mask.any():
            return mask
        if flat is not None:
            return self.put(mask, float(flat), mat_, bias, decal=decal)
        ys, xs = np.nonzero(mask)
        y0, y1, x0, x1 = max(0, ys.min() - 2), min(self.h, ys.max() + 3), max(0, xs.min() - 2), min(self.w, xs.max() + 3)
        sub = mask[y0:y1, x0:x1]
        d = np.zeros(sub.shape, np.float32)
        core = sub.copy()
        for k in range(depth):
            core = _erode(core, k % 2 == 1)
            if not core.any():
                break
            d += core
        t = (d + 0.5) / (depth + 0.5)
        hgt = depth * np.sqrt(np.clip(1.0 - (1.0 - t) ** 2, 0, 1)) * sub
        hgt = _blur(_blur(hgt))
        gx = np.zeros_like(hgt)
        gy = np.zeros_like(hgt)
        gx[:, 1:-1] = (hgt[:, 2:] - hgt[:, :-2]) * 0.5
        gy[1:-1] = (hgt[2:] - hgt[:-2]) * 0.5
        nz = np.full_like(hgt, 1.0 / max(0.2, steep))
        nn = np.sqrt(gx * gx + gy * gy + nz * nz)
        L = LIGHT3 if light is None else light
        lam = (-gx * L[0] - gy * L[1] + nz * L[2]) / nn
        inten = 0.5 + 0.5 * lam + base
        if form:
            yy, xx = ys - y0, xs - x0
            cx, cy = xx.mean(), yy.mean()
            proj = (xx - cx) * L2[0] + (yy - cy) * L2[1]
            ext = max(4.0, float(np.abs(proj).max()))
            X, Y = np.meshgrid(np.arange(sub.shape[1]), np.arange(sub.shape[0]))
            inten = inten + form * ((X - cx) * L2[0] + (Y - cy) * L2[1]) / ext
        full = np.zeros((self.h, self.w), np.float32)
        full[y0:y1, x0:x1] = inten
        return self.put(mask, full, mat_, bias, decal=decal)

    def flatfill(self, mask, mat_, inten, line=True, tag=None, decal=False):
        if tag is not None:
            self.tag = tag
        if not decal:
            self.part(line)
        return self.put(mask, float(inten), mat_, 0.0, decal=decal)

    def facet(self, pts, mat_, light_side=0.82, dark_side=0.42, line=1, tag=None, split=None):
        """A crystal (or a blade): a polygon whose two halves face the light differently, split from its tip (pts[1])
        to the middle of its base (or along `split`: two points), its lit edge a line of the lightest tone."""
        if tag is not None:
            self.tag = tag
        self.part(line)
        m = self.m_poly(pts)
        if split is None:
            a, b = pts[1], ((pts[0][0] + pts[2][0]) / 2, (pts[0][1] + pts[2][1]) / 2)
        else:
            a, b = split
        A, B = self.T(a), self.T(b)
        side = (self.px - A[0]) * (B[1] - A[1]) - (self.py - A[1]) * (B[0] - A[0])
        # The side facing the light: the one whose outward normal points up-left.
        nx, ny = (B[1] - A[1]), -(B[0] - A[0])
        lit_pos = (nx * L2[0] + ny * L2[1]) > 0
        lit = (side > 0) if lit_pos else (side < 0)
        inten = np.where(lit, light_side, dark_side).astype(np.float32)
        return self.put(m, inten, mat_, 0.0)

    def tlines(self, pts, mat_, inten=0.9):
        for a, b in zip(pts, pts[1:]):
            self.tline(a, b, mat_, inten=inten, decal=True)

    # ---------------------------------------------------------------- render
    def render(self, outline=True, inner=True, outline_diag=False, inner_shift=2):
        """The raster's render, plus the shadow of the parts in front (2 px down-right, one tone darker)."""
        occ = self.mat >= 0
        emis = np.zeros(occ.shape, bool)
        for i, m in enumerate(self.mats):
            if m.emissive:
                emis |= self.mat == i
        lineable = np.zeros(occ.shape, bool)
        for pid, fl in self.part_line.items():
            if fl:
                lineable |= self.pid == pid
        shade = np.zeros(occ.shape, bool)
        for dy, dx in ((2, 2), (1, 2), (2, 1)):
            nb = np.roll(np.roll(self.pid, dy, 0), dx, 1)
            nl = np.roll(np.roll(lineable & ~emis & occ, dy, 0), dx, 1)
            sh = occ & nl & (nb > self.pid) & ~emis
            sh[:dy] = False
            sh[:, :dx] = False
            shade |= sh
        saved = self.inten.copy()
        self.inten = np.where(shade, self.inten - 0.2, self.inten).astype(np.float32)
        img = super().render(outline=outline, inner=inner, outline_diag=outline_diag, inner_shift=inner_shift)
        self.inten = saved
        return finish(img, self)


def finish(img, cv):
    """Selective outline and anti-aliasing by hand over a rendered frame (the raster's 1 px outline)."""
    drawn = cv.mat >= 0
    emis = np.zeros(drawn.shape, bool)
    for i, m in enumerate(cv.mats):
        if m.emissive:
            emis |= cv.mat == i
    a = img[:, :, 3] > 0
    ol = a & ~drawn
    body = drawn & ~emis
    rgb = img[:, :, :3].astype(np.float32)
    acc = np.zeros(rgb.shape, np.float32)
    n = np.zeros(drawn.shape, np.float32)
    lit = np.zeros(drawn.shape, bool)
    for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        nb = np.roll(np.roll(body, -dy, 0), -dx, 1)  # the neighbour at (y+dy, x+dx) is body
        col = np.roll(np.roll(rgb, -dy, 0), -dx, 1)
        acc += np.where(nb[..., None], col, 0)
        n += nb
        if (dy, dx) in ((1, 0), (0, 1)):
            lit |= nb  # the body lies below or right of it: an outline on its lit side
    mean = acc / np.maximum(n, 1)[..., None]
    k = np.where(lit, 0.34, 0.17)[..., None]
    sel = ol & (n > 0)
    out = img.copy()
    col = mean * k + OUT * (1 - k)
    out[sel, :3] = np.clip(col[sel], 0, 255).astype(np.uint8)
    # Hand anti-aliasing: the empty pixel in the crook of a step of the outline, half filled; a corner of the body poking
    # out of a curve, softened toward its outline.
    olc = out[:, :, :3].astype(np.float32)
    up, dn = np.roll(ol, 1, 0), np.roll(ol, -1, 0)
    lf, rt = np.roll(ol, 1, 1), np.roll(ol, -1, 1)
    empty = ~a
    for v, hz, vy, hx in ((up, lf, 1, 1), (up, rt, 1, -1), (dn, lf, -1, 1), (dn, rt, -1, -1)):
        diag = np.roll(np.roll(drawn, vy, 0), hx, 1)
        crook = empty & v & hz & diag
        crook[:2] = crook[-2:] = False
        crook[:, :2] = crook[:, -2:] = False
        if crook.any():
            c1 = np.roll(olc, vy, 0)
            c2 = np.roll(olc, hx, 1)
            out[crook, :3] = ((c1[crook] + c2[crook]) * 0.5).astype(np.uint8)
            out[crook, 3] = 120
    emp = ~a
    eu, ed, el, er = np.roll(emp | ol, 1, 0), np.roll(emp | ol, -1, 0), np.roll(emp | ol, 1, 1), np.roll(emp | ol, -1, 1)
    corner = body & (((eu & el) & ~ed & ~er) | ((eu & er) & ~ed & ~el) | ((ed & el) & ~eu & ~er) | ((ed & er) & ~eu & ~el))
    if corner.any():
        out[corner, :3] = (out[corner, :3].astype(np.float32) * 0.72 + col[corner] * 0.28).astype(np.uint8)
    return out


# ============================================================================ shared shapes
def crystal(cv, base, ang, length, width, mat_, tag=None, line=1):
    """One spear of ice from `base` toward `ang`, its two faces lit differently."""
    tip = polar(base, ang, length)
    n = (math.cos(ang + math.pi / 2) * width, math.sin(ang + math.pi / 2) * width)
    cv.facet([(base[0] + n[0], base[1] + n[1]), tip, (base[0] - n[0], base[1] - n[1])], mat_, tag=tag, line=line)


def cluster(cv, base, ang, sizes, mat_, spread=0.45, tag=None):
    """A cluster of ice crystals: the side ones first (behind), the long middle one last."""
    k = len(sizes)
    order = sorted(range(k), key=lambda i: -abs(i - (k - 1) / 2))
    for i in order:
        a = ang + (i - (k - 1) / 2) * spread
        L, w = sizes[i]
        crystal(cv, polar(base, a, 2), a, L, w, mat_, tag=tag)


def gear(cv, c, r, teeth, turn, mat_, bias=0.0, tag=None):
    """A small gear of frosted brass (its joints are clockwork)."""
    q = cv.T(c)
    r = cv._r(r)
    X, Y = cv.px - q[0], cv.py - q[1]
    rr = np.hypot(X, Y)
    th = np.arctan2(Y, X) - turn
    tooth = ((th * teeth / TAU) % 1.0) < 0.5
    m = ((rr <= r - 1.2) | ((rr <= r + 0.6) & tooth)) & (rr > r * 0.32)
    cv.vol(m, mat_, depth=2, bias=bias, line=1, tag=tag)


def fringe(cv, a, b, side, n, length, seed=0, slant=0.45):
    """A fringe of shaggy fur along a->b (on `side`: +1 right of the direction): a mask of tufts."""
    m = np.zeros((cv.h, cv.w), bool)
    ang = math.atan2(b[1] - a[1], b[0] - a[0])
    nrm = ang + math.pi / 2 * side
    for k in range(n):
        t = (k + 0.5) / n
        q = (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
        L = length * (0.7 + 0.3 * ((k * 7 + seed) % 3) / 2)
        tip = polar(polar(q, nrm, L), ang, -L * slant)
        w = (math.hypot(b[0] - a[0], b[1] - a[1]) / n) * 0.62
        m |= cv.m_poly([polar(q, ang, -w), tip, polar(q, ang, w)])
    return m


def smooth(pts, it=2, closed=True):
    """Chaikin's corner cutting (`it` times): a polygon's corners rounded into curves (the robes, the masks)."""
    for _ in range(it):
        out = []
        n = len(pts)
        rng_ = range(n) if closed else range(n - 1)
        if not closed:
            out.append(pts[0])
        for i in rng_:
            a, b = pts[i], pts[(i + 1) % n]
            out.append((a[0] * 0.75 + b[0] * 0.25, a[1] * 0.75 + b[1] * 0.25))
            out.append((a[0] * 0.25 + b[0] * 0.75, a[1] * 0.25 + b[1] * 0.75))
        if not closed:
            out.append(pts[-1])
        pts = out
    return pts


def folds(cv, mask, mat_, n_top, n_bottom, sway=0.0, bias=0.0, tag=None, depth_=0.8, line=True):
    """`mask` shaded as cloth falling in deep vertical folds: across each row a corrugated cylinder (ridges catching the
    light from the top left, sharp shadows in the valleys), fewer folds at the top, more and deeper toward the bottom.
    Returns the fold phase of each pixel (the hem's strands follow it)."""
    if tag is not None:
        cv.tag = tag
    cv.part(line)
    h, w = mask.shape
    rows = np.nonzero(mask.any(1))[0]
    if len(rows) == 0:
        return np.zeros((h, w), np.float32)
    y0, y1 = rows.min(), rows.max()
    xs = np.arange(w)[None, :].repeat(h, 0)
    big = np.where(mask, xs, 10 ** 6).min(1)
    small = np.where(mask, xs, -1).max(1)
    left = big[:, None].astype(np.float32)
    width = np.maximum(1.0, (small - big)[:, None].astype(np.float32))
    u = np.clip((xs - left) / width, 0, 1)
    t = ((np.arange(h)[:, None] - y0) / max(1, y1 - y0)).astype(np.float32)
    f = n_top + (n_bottom - n_top) * t
    theta = u * f * TAU + sway * t * 3.0
    cyl = (2 * u - 1) * 0.55
    s = np.sin(theta) * depth_ * (0.35 + 0.65 * t)
    nx = np.clip(cyl + s, -0.98, 0.98)
    nz = np.sqrt(1 - nx * nx)
    inten = 0.5 + 0.5 * (nx * LIGHT3[0] + nz * LIGHT3[2] - 0.3 * LIGHT3[1] * (0.5 - t)) - 0.12 - 0.12 * t
    cv.put(mask, inten.astype(np.float32), mat_, bias)
    return theta


def lp(a, b, t):
    """The point a fraction `t` of the way from a to b."""
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)


# ============================================================================ effects over a frame
def glow(img, src, color, radius=3, alpha=170, inner=0.0):
    """A dithered glow around the pixels of `src` (what shines): fewer pixels farther out."""
    h, w = src.shape
    th = bayer(h, w)
    cur = src.copy()
    a = img[:, :, 3] > 0
    for k in range(1, radius + 1):
        nxt = dilate(cur)
        ring = nxt & ~cur
        keep = ring & (th < 1.0 - (k - 0.5) / (radius + 0.5)) & ~a
        img[keep] = (color[0], color[1], color[2], alpha)
        if inner:
            inn = ring & a & (th < inner * (1.0 - k / (radius + 1)))
            img[inn, :3] = ((img[inn, :3].astype(np.float32) + np.array(color[:3], np.float32)) * 0.5).astype(np.uint8)
        cur = nxt
    return img


def ghost(img, color, seed):
    """Half there (the family's mark, like the Jardinier): a faint double of its edge 2 px off (left or right by
    turns), in the colour of its phase, where nothing else is drawn."""
    a = img[:, :, 3] > 0
    g = np.roll(a, 2 if seed % 2 == 0 else -2, axis=1)
    g[:, :3] = False
    g[:, -3:] = False
    img[g & ~a] = color
    return img


def flash(img, k):
    if k <= 0:
        return img
    a = img[:, :, 3] > 0
    rgb = img[:, :, :3].astype(np.float32)
    rgb[a] = rgb[a] + (255 - rgb[a]) * k
    img[:, :, :3] = np.clip(rgb, 0, 255).astype(np.uint8)
    return img


def fade(img, k, seed=0):
    """Dying: the drawing comes apart from the top down in an ordered dither (never a salt of random pixels), its
    colours sinking toward `OUT`."""
    if k <= 0:
        return img
    h, w = img.shape[:2]
    a = img[:, :, 3] > 0
    if not a.any():
        return img
    ys = np.nonzero(a.any(1))[0]
    top, bot = ys.min(), ys.max() + 1
    yy = (np.arange(h)[:, None] - top) / max(1, bot - top)
    th = bayer(h, w)
    gone = th < np.clip(k * 1.6 - yy * 0.9, 0, 1)
    img[gone & a] = 0
    a = img[:, :, 3] > 0
    img[a, :3] = (img[a, :3].astype(np.float32) * (1 - 0.5 * k) + OUT * 0.5 * k).astype(np.uint8)
    return img


def dot(img, x, y, r, c):
    x, y = int(round(x)), int(round(y))
    h, w = img.shape[:2]
    for yy in range(y - r, y + r + 1):
        for xx in range(x - r, x + r + 1):
            if 0 <= xx < w and 0 <= yy < h and (xx - x) ** 2 + (yy - y) ** 2 <= r * r + r:
                img[yy, xx] = c


def sparks(img, center, radius, n, colors, seed, squash=0.7, size=(0, 2)):
    rng = np.random.RandomState(seed)
    for k in range(n):
        ang = k / max(1, n) * TAU + rng.uniform(-0.25, 0.25)
        d = radius + rng.uniform(-8, 8)
        dot(img, center[0] + math.cos(ang) * d, center[1] + math.sin(ang) * d * squash, int(rng.randint(size[0], size[1])), colors[k % len(colors)])
    return img


def dust(img, x0, x1, k, color, seed, top=None):
    """Dust (or powder snow) kicked up along the ground between x0 and x1."""
    rng = np.random.RandomState(seed)
    top = GY - 26 if top is None else top
    for _ in range(int(40 * k)):
        x = rng.uniform(x0, x1)
        y = rng.uniform(top, GY + 1)
        dot(img, x, y, int(rng.randint(0, 3)), color)
    return img


def trim(img):
    img[GY + 3:] = 0
    img[:2] = 0
    img[:, :2] = 0
    img[:, -2:] = 0
    return img


# ============================================================================ sheets, hit parts, files
def pack(clips, fw, fh, columns=COLUMNS):
    """The kit's packing (several clips a row, never split), plus the clip that follows a clip (`next`)."""
    img, meta = kit.pack(clips, fw, fh, columns)
    for name, _, kw in clips:
        if kw.get("next"):
            meta[name]["next"] = kw["next"]
    return img, meta


frames_of = kit.frames_of


def _sheet_hitparts(stem, lab_img, rgba_img, meta, names):
    """The hit parts of a sheet from its label map (profile « rig »): tools/assetgen/hitparts.py's own functions."""
    a = {"frameWidth": W, "frameHeight": H, "pivot": PIVOT, "clips": meta}
    labels, masks = {}, {}
    for rc in HP.cells_of(a):
        r, c = rc
        rgba = rgba_img[r * H:(r + 1) * H, c * W:(c + 1) * W]
        lab = lab_img[r * H:(r + 1) * H, c * W:(c + 1) * W]
        masks[rc] = rgba[:, :, 3] > HP.ALPHA
        labels[rc] = HP.rig(rgba, lab, names)
    HP.rig_fill(labels, masks, names)
    res = [(rc, {n: HP.pieces(m) for n, m in labels[rc].items() if m.any()}) for rc in sorted(labels)]
    return HP.encode("animations/%s.json" % stem, a, "rig", names, res)


def boss_outputs(name, draw, clips, names, aliases=None, extras=()):
    """Its three phase sheets (draw(pose, phase) -> (rgba, labels)), their animations and their hit parts, then
    `extras` ((stem, (img, meta), fw, fh, pivot)…): (relative path, bytes) of every file, in a fixed order."""
    out = []
    for phase in range(3):
        rendered = [(clip, [draw(p, phase) for p in fn()], kw) for clip, fn, kw in clips]
        img, meta = pack([(c, [f[0] for f in fr], kw) for c, fr, kw in rendered], W, H)
        lab4 = []
        for c, fr, kw in rendered:
            lab4.append((c, [np.dstack([f[1]] * 4) for f in fr], kw))
        lab, _ = pack(lab4, W, H)
        for alias, target in (aliases or {}).items():
            meta[alias] = dict(meta[target])
        stem = name if phase == 0 else "%s_p%d" % (name, phase + 1)
        out += kit.sheet_entry(stem, img, meta, W, H, PIVOT)
        out.append(("hitparts/%s.json" % stem, _sheet_hitparts(stem, lab[:, :, 0], img, meta, names).encode("utf-8")))
    for stem, (img, meta), fw, fh, pivot in extras:
        out += kit.sheet_entry(stem, img, meta, fw, fh, pivot)
    return out


def label_frame(img, lab, drawn):
    """The label map of a finished frame: what was drawn after the canvas (sparks, glows, dust) is an effect."""
    lab = lab.copy()
    lab[(img[:, :, 3] > 0) & ~drawn] = HP.RIG_EFFECT
    lab[img[:, :, 3] == 0] = 0
    return lab


# ============================================================================ the preview
def _font(size):
    return ImageFont.truetype(os.path.join(ASSETS, "fonts", "ChakraPetch-Regular.ttf"), size)


def fitted(d, text, font, width):
    if d.textlength(text, font=font) <= width:
        return text
    while text and d.textlength(text + "…", font=font) > width:
        text = text[:-1]
    return text.rstrip() + "…"


def wrapped(d, text, font, width):
    lines, cur = [], ""
    for w in text.split(" "):
        cand = (cur + " " + w).strip()
        if cur and d.textlength(cand, font=font) > width:
            lines.append(cur)
            cur = w
        else:
            cur = cand
    if cur:
        lines.append(cur)
    return lines


def review(path, title, legend, phases, picks, draw, extras, per=6, zoom=3, bg=(16, 18, 28, 255), accent=(150, 210, 255, 255)):
    """The preview, x`zoom` (less when a side would pass MAX_SIDE) on a dark background: its title and legend, then for each phase its poses (`picks`:
    (caption, pose)) captioned in French, then its effects (`extras`: (caption, rgba image) at x`zoom`). Every caption
    is measured: cut to its cell (never over its neighbour), the legend wrapped to the sheet."""
    frames = [[draw(p, k)[0] for _, p in picks] for k in range(3)]
    occ = np.zeros((H, W), bool)
    for row in frames:
        for f in row:
            occ |= f[:, :, 3] > 0
    ys, xs = np.nonzero(occ)
    y0, y1, x0, x1 = max(0, ys.min() - 3), min(H, ys.max() + 4), max(0, xs.min() - 3), min(W, xs.max() + 4)
    rows_ = (len(picks) + per - 1) // per
    ex_h_ = sum(img.shape[0] + 30 for _, img in extras)
    while zoom > 1 and (per * ((x1 - x0) * zoom + 16) > MAX_SIDE or 3 * rows_ * ((y1 - y0) * zoom + 50) + ex_h_ * zoom + 600 > MAX_SIDE):
        zoom -= 1  # every side under MAX_SIDE (the previews are sent as they are)
    cw, ch = (x1 - x0) * zoom, (y1 - y0) * zoom
    title = title.replace("×3", "×%d" % zoom)
    big, mid, small = _font(40), _font(30), _font(22)
    gap, cap = 16, 34
    width = per * (cw + gap) + gap
    probe = ImageDraw.Draw(Image.new("RGBA", (8, 8)))
    leg = wrapped(probe, legend, small, width - 2 * gap)
    rows = (len(picks) + per - 1) // per
    head = 20 + 52 + len(leg) * 30 + 16
    phase_h = 50 + rows * (cap + ch + gap)
    ex_rows, x, cur_h, ex_h = [[]], gap, 0, 0
    for lab, img in extras:
        w_ = img.shape[1] * zoom
        if x + w_ > width - gap and ex_rows[-1]:
            ex_rows.append([])
            x = gap
        ex_rows[-1].append((lab, img, x))
        x += max(w_, 60) + gap * 2
    for r in ex_rows:
        if r:
            ex_h += cap + max(img.shape[0] * zoom for _, img, _ in r) + gap
    sheet = Image.new("RGBA", (width, head + 3 * phase_h + 50 + ex_h + gap), bg)
    d = ImageDraw.Draw(sheet)
    d.text((gap, 20), fitted(d, title, big, width - 2 * gap), fill=(255, 240, 214, 255), font=big)
    for i, ln in enumerate(leg):
        d.text((gap, 76 + i * 30), ln, fill=(200, 204, 222, 255), font=small)
    y = head
    for k in range(3):
        d.text((gap, y + 8), fitted(d, "Phase %d · %s" % (k + 1, phases[k]), mid, width - 2 * gap), fill=accent, font=mid)
        y += 50
        for i, (caption, _) in enumerate(picks):
            cx = gap + (i % per) * (cw + gap)
            cy = y + (i // per) * (cap + ch + gap)
            d.text((cx + 2, cy + 4), fitted(d, caption, small, cw - 4), fill=(255, 222, 180, 255), font=small)
            im = Image.fromarray(np.ascontiguousarray(frames[k][i][y0:y1, x0:x1]), "RGBA").resize((cw, ch), Image.NEAREST)
            sheet.alpha_composite(im, (cx, cy + cap))
        y += rows * (cap + ch + gap)
    d.text((gap, y + 8), "Effets de ses attaques", fill=accent, font=mid)
    y += 50
    for r in ex_rows:
        if not r:
            continue
        hh = max(img.shape[0] * zoom for _, img, _ in r)
        for lab, img, x in r:
            room = img.shape[1] * zoom
            nxt = [xx for _, _, xx in r if xx > x]
            room = max(room, (min(nxt) if nxt else width - gap) - x - gap)
            d.text((x + 2, y + 4), fitted(d, lab, small, room - 4), fill=(255, 222, 180, 255), font=small)
            im = Image.fromarray(np.ascontiguousarray(img), "RGBA").resize((img.shape[1] * zoom, img.shape[0] * zoom), Image.NEAREST)
            sheet.alpha_composite(im, (x, y + cap))
        y += cap + hh + gap
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    sheet.save(path)
    return path


def strip(frames, pad=2):
    """Frames side by side (one image), `pad` px apart."""
    h = max(f.shape[0] for f in frames)
    w = sum(f.shape[1] for f in frames) + pad * (len(frames) - 1)
    out = np.zeros((h, w, 4), np.uint8)
    x = 0
    for f in frames:
        out[h - f.shape[0]:, x:x + f.shape[1]] = f
        x += f.shape[1] + pad
    return out


def check(outputs, script):
    """The files on disk are the generator's output (one render compared with them: the sheets are long to draw, and a
    render that differed from the last would differ from the files)."""
    import io
    errs = []
    for rel, data in outputs():
        path = os.path.join(ASSETS, rel)
        if not os.path.exists(path):
            errs.append("%s: missing (python3 tools/assetgen/characters/%s)" % (rel, script))
            continue
        if rel.endswith(".json"):
            with open(path, "rb") as f:
                if f.read().replace(b"\r", b"") != data:
                    errs.append("%s: not the generator's output (regenerate)" % rel)
        else:
            disk = np.array(Image.open(path).convert("RGBA"))
            fresh = np.array(Image.open(io.BytesIO(data)).convert("RGBA"))
            if disk.shape != fresh.shape or (disk != fresh).any():
                errs.append("%s: not the generator's output (regenerate)" % rel)
    return errs


def main(argv, outputs, do_review, name, script):
    """`--check` (the files are its output), `--review out.png` (the preview), else writes every file."""
    if len(argv) > 1 and argv[1] == "--check":
        e = check(outputs, script)
        print("\n".join(e) or "OK")
        sys.exit(1 if e else 0)
    if len(argv) > 2 and argv[1] == "--review":
        print(do_review(argv[2]))
        return
    files = outputs()
    for rel, data in files:
        path = os.path.join(ASSETS, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        print(rel, len(data))


__all__ = ["W", "H", "GY", "PIVOT", "DESIGN_GY", "ghost", "TAU", "Pose", "Rig", "C", "mat", "lerp", "mix", "ease", "wave", "polar", "add", "ik", "reach", "glow",
           "flash", "fade", "dot", "sparks", "dust", "trim", "pack", "frames_of", "crystal", "cluster", "gear", "fringe", "lp", "smooth", "folds", "boss_outputs", "label_frame", "review", "strip", "main", "dilate",
           "bayer", "dumps"]
