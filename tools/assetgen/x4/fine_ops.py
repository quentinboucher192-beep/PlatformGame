"""Scale-aware versions of the per-pixel helpers of tools/assetgen/characters, for the ×K renders (x4/fine_run.py).

At ×K the frames come out of raster.Canvas K times finer, but many generators then touch them pixel by pixel in the
frame's own pixels (a mote here, a 1 px streak, a ring of dots, a jagged split, a dissolve into particles, every row
under the ground cleared). Run on the fine image, those helpers would put everything K times too close to the top
left. `install(k)` replaces them, in every module that holds them, by versions that read their coordinates in the
original pixels and draw at the fine size:

* one pixel (put, empty_put and every helper built on them: motes, ring, streak, shard, sparkle, chunk, hline, dash_arc,
  scatter_px, halo) -> a round dot of one original pixel, anti-aliased, where that pixel was (`View`);
* filled shapes drawn pixel by pixel (glow_orb, burst, blob, dust_cloud) -> the same formula sampled per fine pixel;
* whole-image operations in pixels (shake, split_frame, clip_below, dissolve, outline_rgba) -> the same at K × the
  distances (an outline is one original pixel wide, as raster.Canvas draws it at ×K).

The random draws are the generator's own, in the same order: the same motes, the same cracks, the same particles."""
import math
import weakref
import sys

import numpy as np

K = 1
_ORIG = {}


# ============================================================================ one original pixel on a fine image
_R_DOT = 0.62     # a painted original pixel: a round dot of this radius (in original pixels)
_STROKES = {}     # id(fine image) -> (weak reference, {(x, y): colour}): the pixels painted on it so far
_NB = [(-1, -1), (0, -1), (1, -1), (-1, 0), (1, 0), (-1, 1), (0, 1), (1, 1)]


def _painted(f):
    """The pixels already painted as dots on f (a stroke joins them to their neighbours)."""
    key = id(f)
    e = _STROKES.get(key)
    if e is not None and e[0]() is f:
        return e[1]
    if len(_STROKES) > 4096:
        for kk in [kk for kk, (r, _) in _STROKES.items() if r() is None]:
            del _STROKES[kk]
    d = {}
    try:
        _STROKES[key] = (weakref.ref(f), d)
    except TypeError:
        pass
    return d


def _seg_dist(px, py, ax, ay, bx, by):
    vx, vy = bx - ax, by - ay
    t = np.clip(((px - ax) * vx + (py - ay) * vy) / max(1e-9, vx * vx + vy * vy), 0.0, 1.0)
    return np.hypot(px - ax - t * vx, py - ay - t * vy)


def _stamp(f, k, x, y, c, segs):
    """Colour c over the fine image f: the dot of the original pixel (x, y) and the strokes `segs` (segments in
    original pixel centres), alpha over, edges antialiased."""
    h, w = f.shape[:2]
    x0, y0 = (x - 2) * k, (y - 2) * k
    xa, ya, xb, yb = max(0, x0), max(0, y0), min(w, x0 + 5 * k), min(h, y0 + 5 * k)
    if xa >= xb or ya >= yb:
        return
    yy, xx = np.mgrid[ya:yb, xa:xb]
    sx, sy = (xx + 0.5) / k, (yy + 0.5) / k
    d = np.hypot(sx - x - 0.5, sy - y - 0.5)
    for (ax, ay, bx, by) in segs:
        d = np.minimum(d, _seg_dist(sx, sy, ax + 0.5, ay + 0.5, bx + 0.5, by + 0.5))
    cov = np.clip((_R_DOT - d) * k + 0.5, 0.0, 1.0).astype(np.float32)
    c = np.asarray(c, np.float32)
    if c.shape[0] == 3:
        c = np.append(c, 255.0)
    a = cov[..., None] * (c[3] / 255.0)
    blk = f[ya:yb, xa:xb].astype(np.float32)
    ab = blk[..., 3:4] / 255.0
    oa = a + ab * (1 - a)
    rgb = (c[:3] * a + blk[..., :3] * ab * (1 - a)) / np.maximum(oa, 1e-6)
    out = np.concatenate([rgb, oa * 255.0], axis=-1)
    out[oa[..., 0] <= 0] = 0
    keep = cov <= 0
    out[keep] = blk[keep]
    f[ya:yb, xa:xb] = np.clip(np.round(out), 0, 255).astype(np.uint8)


def paint_dot(f, x, y, c, k=None):
    """The original pixel (x, y) painted in colour c (RGB/RGBA) on the fine image f: a round dot, joined by a
    stroke to each neighbouring pixel already painted on f (the ×1's lines and rings stay unbroken, an isolated
    pixel stays one dot)."""
    k = k or K
    x, y = int(x), int(y)
    ct = tuple(int(v) for v in np.asarray(c).ravel()[:4])
    done = _painted(f)
    same, other = [], []
    for dx, dy in _NB:
        q = done.get((x + dx, y + dy))
        if q is None:
            continue
        if q == ct:
            same.append((x, y, x + dx, y + dy))
        else:
            other.append((x + dx, y + dy, q))
    for qx, qy, qc in other:
        _stamp(f, k, qx, qy, qc, [(qx, qy, qx + (x - qx) * 0.5, qy + (y - qy) * 0.5)])
    _stamp(f, k, x, y, ct, same + [(x, y, x + (qx - x) * 0.5, y + (qy - y) * 0.5) for qx, qy, _ in other])
    done[(x, y)] = ct


class View:
    """The fine image f seen in original pixels, for helpers that read and write single pixels: `shape` is the
    original's, v[y, x, 3] its centre sample's alpha (or a dot's, when painted there), v[y, x] its centre sample, and
    v[y, x] = c paints a round dot of one original pixel."""

    def __init__(self, f, k=None):
        self.f = f
        self.k = k or K
        self.shape = (f.shape[0] // self.k, f.shape[1] // self.k) + f.shape[2:]
        self.dtype = f.dtype

    def _block(self, y, x):
        k = self.k
        return self.f[y * k:(y + 1) * k, x * k:(x + 1) * k]

    def __getitem__(self, idx):
        if isinstance(idx, tuple) and len(idx) in (2, 3) and all(isinstance(i, (int, np.integer)) for i in idx[:2]):
            y, x = int(idx[0]), int(idx[1])
            if y < 0:
                y += self.shape[0]
            if x < 0:
                x += self.shape[1]
            if not (0 <= y < self.shape[0] and 0 <= x < self.shape[1]):
                raise IndexError("View: pixel (%d, %d) outside %r" % (x, y, self.shape[:2]))
            if len(idx) == 3:
                if idx[2] == 3:
                    # occupied: its centre sample is (the fine drawing covers it), or it was painted as a dot here; the
                    # edge of a neighbour's dot spilling into it does not count (or a stroke could not run on)
                    a = self.f[y * self.k + self.k // 2, x * self.k + self.k // 2, 3]
                    if a:
                        return a
                    q = _painted(self.f).get((x, y))
                    return (q[3] if len(q) > 3 else 255) if q is not None else 0
                return self.f[y * self.k + self.k // 2, x * self.k + self.k // 2, idx[2]]
            return self.f[y * self.k + self.k // 2, x * self.k + self.k // 2]
        raise TypeError("View: only single pixels can be read, not %r" % (idx,))

    def __setitem__(self, idx, c):
        if isinstance(idx, tuple) and len(idx) == 2 and all(isinstance(i, (int, np.integer)) for i in idx):
            paint_dot(self.f, int(idx[1]), int(idx[0]), c, self.k)
            return
        raise TypeError("View: only single pixels can be written, not %r" % (idx,))


def fine_of(f):
    return f.f if isinstance(f, View) else f


def as_view(f):
    return f if isinstance(f, View) else View(f)


def viewed(fn):
    """fn(f, …) drawing pixel by pixel on f, run on the fine image through a View; returns the fine image."""
    def run(f, *a, **kw):
        fn(as_view(f), *a, **kw)
        return fine_of(f)
    run.__name__ = fn.__name__
    run._x4_orig = fn
    return run


# ============================================================================ helpers drawn per fine pixel
def _grid(f):
    k = K
    h, w = f.shape[:2]
    ys, xs = np.mgrid[0:h, 0:w]
    return (xs + 0.5) / k, (ys + 0.5) / k


def _window(f, x0, y0, x1, y1):
    """The fine rows/columns of the original box [x0, x1) × [y0, y1), clipped; and their sample centres."""
    k = K
    h, w = f.shape[:2]
    a, b = max(0, int(math.floor(x0 * k))), min(w, int(math.ceil(x1 * k)))
    c, d = max(0, int(math.floor(y0 * k))), min(h, int(math.ceil(y1 * k)))
    if a >= b or c >= d:
        return None
    ys, xs = np.mgrid[c:d, a:b]
    return (slice(c, d), slice(a, b)), (xs + 0.5) / k, (ys + 0.5) / k


def glow_orb(f, cx, cy, r, cols, only_empty=False):
    f = fine_of(f)
    win = _window(f, cx - r - 1, cy - r - 1, cx + r + 2, cy + r + 2)
    if win is None:
        return f
    sl, xs, ys = win
    d = np.hypot(xs - cx, ys - cy)
    inside = d <= r
    if only_empty:
        inside &= f[sl][..., 3] == 0
    band = np.minimum(len(cols) - 1, (d / max(r, 1e-3) * len(cols)).astype(int))
    pal = np.array([tuple(c) + ((255,) if len(c) == 3 else ()) for c in cols], np.uint8)
    sub = f[sl]
    sub[inside] = pal[band[inside]]
    return f


def burst(img, cx, cy, r, cols, rays=0, seed=0, jag=0.25):
    img = fine_of(img)
    rng = np.random.default_rng(seed)
    nb = 16
    jit = 1.0 + (rng.random(nb) - 0.5) * 2 * jag
    win = _window(img, cx - r * 1.6 - 1, cy - r * 1.6 - 1, cx + r * 1.6 + 2, cy + r * 1.6 + 2)
    if win is not None:
        sl, xs, ys = win
        dx, dy = xs - cx, ys - cy
        d = np.hypot(dx, dy)
        a = (np.arctan2(dy, dx) / (2 * math.pi)) % 1.0
        kk = a * nb
        i0 = kk.astype(int) % nb
        fr = kk - np.floor(kk)
        rr = r * (jit[i0] * (1 - fr) + jit[(i0 + 1) % nb] * fr)
        inside = d <= rr
        band = np.minimum(len(cols) - 1, (d / np.maximum(rr, 1e-3) * len(cols)).astype(int))
        pal = np.array([tuple(c) + ((255,) if len(c) == 3 else ()) for c in cols], np.uint8)
        sub = img[sl]
        sub[inside] = pal[band[inside]]
    v = View(img)
    for i in range(rays):
        a = rng.random() * 2 * math.pi
        ln = r * (1.3 + rng.random() * 0.5)
        for t in np.linspace(r * 0.8, ln, int(ln * 2)):
            put(v, int(cx + math.cos(a) * t), int(cy + math.sin(a) * t), cols[min(1, len(cols) - 1)])
    return img


def blob(img, x, y, r, c):
    img = fine_of(img)
    win = _window(img, x - r, y - r, x + r + 1, y + r + 1)
    if win is None:
        return
    sl, xs, ys = win
    # the ×1 keeps the pixels whose corner (xx, yy) is within r of (x, y): their centres within r of (x + .5, y + .5)
    inside = np.hypot(xs - x - 0.5, ys - y - 0.5) <= r + 0.5 * (r > 0)
    sub = img[sl]
    sub[inside] = c


def dust_cloud(f, cx, cy, r, cols, seed, flat=0.55, n=4):
    f = fine_of(f)
    rng = np.random.default_rng(seed)
    tmp = np.zeros_like(f)
    for kk in range(n):
        ox = (rng.random() - 0.5) * r * 2.2
        oy = (rng.random() - 0.3) * r * 0.5
        rr = r * (0.55 + 0.45 * rng.random())
        burst(tmp, cx + ox, cy + oy, rr, cols, seed=seed * 7 + kk, jag=0.45)
    rows = np.floor((np.arange(f.shape[0]) + 0.5) / K)
    keep = rows >= cy - r * flat * 1.6
    tmp[~np.broadcast_to(keep[:, None], tmp.shape[:2])] = 0
    sel = (tmp[:, :, 3] > 0) & (f[:, :, 3] == 0)
    f[sel] = tmp[sel]
    return f


def shake(f, dx, dy=0):
    f = fine_of(f)
    dx, dy = int(round(dx * K)), int(round(dy * K))
    out = np.zeros_like(f)
    h, w = f.shape[:2]
    ys0, ys1 = max(0, dy), h + min(0, dy)
    xs0, xs1 = max(0, dx), w + min(0, dx)
    if ys0 < ys1 and xs0 < xs1:
        out[ys0:ys1, xs0:xs1] = f[ys0 - dy:ys1 - dy, xs0 - dx:xs1 - dx]
    return out


def shift(img, dx, dy):
    return shake(img, dx, dy)


def _grow(mask, n):
    """mask grown by n samples (4-neighbourhood steps)."""
    out = mask.copy()
    cur = mask
    for _ in range(n):
        nxt = cur.copy()
        nxt[1:] |= cur[:-1]
        nxt[:-1] |= cur[1:]
        nxt[:, 1:] |= cur[:, :-1]
        nxt[:, :-1] |= cur[:, 1:]
        cur = nxt
    out |= cur
    return out


def outline_rgba(img, color=None, diag=False):
    """A one original pixel outline around the opaque samples (raster.outline_rgba at ×K)."""
    from common.palette import OUTLINE
    color = OUTLINE if color is None else color
    img = fine_of(img)
    alpha = img[:, :, 3] > 0
    ring_ = _grow(alpha, K) & ~alpha
    img[ring_] = color
    return img


def split_frame(img, cx, cy, ang, offs, hot, seed=0, jag=2.5, cuts=1):
    from boss_a_common import TAU
    img = fine_of(img)
    h, w = img.shape[:2]
    xs, ys = _grid(img)
    rng = np.random.default_rng(seed)
    label = np.zeros((h, w), np.int32)
    for c in range(cuts):
        a = ang + c * math.pi / cuts
        nx, ny = -math.sin(a), math.cos(a)
        tx, ty = math.cos(a), math.sin(a)
        t = (xs - cx) * tx + (ys - cy) * ty
        ph = rng.random(3) * TAU
        noise = jag * (0.6 * np.sin(t * 0.55 + ph[0]) + 0.3 * np.sin(t * 1.3 + ph[1]) + 0.25 * np.sign(
            np.sin(t * 2.1 + ph[2])))
        side = ((xs - cx) * nx + (ys - cy) * ny + noise) > 0
        label = label * 2 + side.astype(np.int32)
    out = np.zeros_like(img)
    opaque = img[:, :, 3] > 0
    for kk in range(2 ** cuts):
        sel = opaque & (label == kk)
        if not sel.any():
            continue
        piece = np.zeros_like(img)
        piece[sel] = img[sel]
        other = opaque & (label != kk)
        edge = _grow(other, K) & sel
        piece[edge] = hot
        dx, dy = offs[kk % len(offs)]
        piece = shake(piece, int(round(dx)), int(round(dy)))
        outline_rgba(piece)
        sel2 = piece[:, :, 3] > 0
        out[sel2] = piece[sel2]
    return out


def clip_below(f, y):
    out = fine_of(f).copy()
    out[int(y) * K:] = 0
    return out


def dissolve(img, t, seed=1, colors=None, rise=14.0, drift=3.0, top_first=True,
             edge=0.12, particle_rate=0.45, life=0.55, bounds=None):
    """effects.dissolve at ×K: the same random field per original pixel (the same pixels go first), its threshold
    smoothed between the pixels' centres (soft holes, not squares), the glowing edge and the particles (round dots of
    one original pixel) where the ×1 puts them."""
    import effects as FX
    from common.palette import OUTLINE
    from PIL import Image
    colors = FX.CYAN_FADE if colors is None else colors
    img = fine_of(img)
    k = K
    H, W = img.shape[:2]
    h, w = H // k, W // k
    alpha_f = img[:, :, 3] > 0
    alpha = alpha_f.reshape(h, k, w, k).any(axis=(1, 3))
    ys, xs = np.nonzero(alpha)
    out = np.zeros_like(img)
    if len(ys) == 0:
        return out
    y0, y1 = ys.min(), ys.max() + 1
    rnd = np.random.default_rng(seed).random((h, w))
    yy = np.mgrid[0:h, 0:w][0].astype(np.float32)
    ny = (yy - y0) / max(1, (y1 - y0))
    order = ny if top_first else 1 - ny
    thr = (0.55 * rnd + 0.45 * order) * (1 - edge)

    def smooth(m1):
        # the original's pixels, the same ones, their corners rounded: the mask interpolated between the pixels'
        # centres, cut at its half (a lone pixel a round dot, neighbours joined)
        up = Image.fromarray(m1.astype(np.float32), "F").resize((W, H), Image.BILINEAR)
        return np.asarray(up, np.float32) >= 0.5

    keep1 = alpha & (t < thr)
    glow1 = alpha & (t >= thr) & (t < thr + edge)
    keep = alpha_f & smooth(keep1)
    glow = alpha_f & smooth(keep1 | glow1) & ~keep
    out[keep] = img[keep]
    if t > 0:
        kk = min(0.5, t * 0.6)
        c = np.array(colors[1][:3], np.float32)
        sel = keep & (img[:, :, 0] != OUTLINE[0])
        out[sel, :3] = np.clip(img[sel, :3] * (1 - kk) + c * kk, 0, 255).astype(np.uint8)
    rnd_f = np.repeat(np.repeat(rnd, k, 0), k, 1)
    c0 = np.array(tuple(colors[0]) + ((255,) if len(colors[0]) == 3 else ()), np.uint8)
    c1 = np.array(tuple(colors[1]) + ((255,) if len(colors[1]) == 3 else ()), np.uint8)
    out[glow & (rnd_f > 0.5)] = c0
    out[glow & ~(rnd_f > 0.5)] = c1
    prng = np.random.default_rng(seed + 991)
    pr = prng.random((h, w, 3))
    v = View(out)
    for (y, x) in zip(ys, xs):
        if pr[y, x, 0] > particle_rate:
            continue
        born = thr[y, x] + edge
        age = t - born
        if age < 0 or age > life:
            continue
        a = age / life
        px = x + (pr[y, x, 1] - 0.5) * 2 * drift * a
        py = y - rise * a * (0.6 + 0.8 * pr[y, x, 2])
        ci = min(len(colors) - 1, int(a * len(colors)))
        ix, iy = int(round(px)), int(round(py))
        if bounds is not None:
            bx0, by0, bx1, by1 = bounds
            if bx1 > w or by1 > h:  # bounds taken from the fine image's shape: in original pixels
                bx0, by0, bx1, by1 = bx0 / k, by0 / k, bx1 / k, by1 / k
            if not (bx0 <= ix < bx1 and by0 <= iy < by1):
                continue
        if 0 <= ix < w and 0 <= iy < h and v[iy, ix, 3] == 0:
            v[iy, ix] = colors[ci]
    return out


def blank(w, h):
    return np.zeros((h * K, w * K, 4), np.uint8)


# ============================================================================ record at ×1, replay at ×K
# Some effects draw lots over the opaque pixels of the ×1 frame (boss_b_fx.shatter: Voronoi seeds chosen among them);
# the fine frame's pixels are not the ×1's, so the same draws would pick other cells. fine_run.py runs the generator
# at ×1 first with RECORD on (each call's cells kept in order), then at ×K replaying them.
RECORD = None   # a list being filled (×1 pass)
REPLAY = None   # the list recorded (×K pass)
_REPLAY_I = [0]


def _shatter_cells(img, seed, n):
    """The ×1 Voronoi cells of boss_b_fx.shatter: (labels h × w, sx, sy) — the same draws."""
    h, w = img.shape[:2]
    alpha = img[:, :, 3] > 0
    ys, xs = np.nonzero(alpha)
    rng = np.random.default_rng(seed)
    idx = rng.choice(len(ys), size=min(n, len(ys)), replace=False)
    sx, sy = xs[idx].astype(np.float32), ys[idx].astype(np.float32)
    noise = np.random.default_rng(seed + 7).random(len(ys)) * 6.0
    d = (xs[:, None] - sx[None]) ** 2 + (ys[:, None] - sy[None]) ** 2 + noise[:, None] * 4.0
    lab = np.argmin(d, axis=1)
    labels = np.full((h, w), -1, np.int32)
    labels[ys, xs] = lab
    return labels, sx, sy


def shatter(img, t, seed, out_col, edge_cols, n=12, center=None, ground=95, spread=1.0, pop=1.0, grav=40.0,
            order_seed=None):
    """boss_b_fx.shatter. ×1: the original (its cells recorded when RECORD is on). ×K: the recorded cells, each fine
    sample in the cell of its original pixel; the moves, the glowing cut edges and the outline in original pixels."""
    if K == 1:
        if RECORD is not None and np.any(img[:, :, 3] > 0):
            RECORD.append(_shatter_cells(img, seed, n))
        return _ORIG[("boss_b_fx", "shatter")](img, t, seed, out_col, edge_cols, n=n, center=center, ground=ground,
                                                spread=spread, pop=pop, grav=grav, order_seed=order_seed)
    img = fine_of(img)
    k = K
    H, W = img.shape[:2]
    h, w = H // k, W // k
    if not np.any(img[:, :, 3] > 0):
        return img.copy()
    labels, sx, sy = REPLAY[_REPLAY_I[0]]
    _REPLAY_I[0] += 1
    assert labels.shape == (h, w), (labels.shape, (h, w))
    lab_f = np.repeat(np.repeat(labels, k, 0), k, 1)
    alpha_f = img[:, :, 3] > 0
    lab_f = np.where(alpha_f, lab_f, -1)
    ys1, xs1 = np.nonzero(labels >= 0)
    if center is None:
        center = (xs1.mean(), ys1.mean())
    out = np.zeros_like(img)
    vrng = np.random.default_rng(seed + 31)
    order = list(range(len(sx)))
    order.sort(key=lambda q: -sy[q])
    oc = np.array(out_col, np.uint8)
    yy_f, xx_f = np.mgrid[0:H, 0:W]
    yy1, xx1 = yy_f // k, xx_f // k
    for q in order:
        sel1 = labels == q
        if not sel1.any():
            continue
        py, px = np.nonzero(sel1)
        vx = (sx[q] - center[0]) * 0.35 * spread + vrng.normal() * 3.0 * spread
        vy = -(4.0 + 8.0 * vrng.random()) * pop
        dx = vx * t
        dy = vy * t + grav * t * t
        bottom = py.max()
        if bottom + dy > ground:
            dy = ground - bottom
        dx = min(max(dx, 2 - px.min()), w - 3 - px.max())
        dx, dy = int(round(dx)), int(round(dy))
        sel = lab_f == q
        piece = np.zeros_like(img)
        piece[sel] = img[sel]
        if t > 0:
            other = (lab_f >= 0) & (lab_f != q)
            cut = _grow(other, k) & sel & ~np.all(img == oc, axis=2)
            ec = np.array([tuple(c) + ((255,) if len(c) == 3 else ()) for c in edge_cols], np.uint8)
            piece[cut] = ec[((yy1 * 3 + xx1) % len(edge_cols))[cut]]
        piece = outline_rgba(piece, out_col)
        tgt = shake(piece, dx, dy)
        m = tgt[:, :, 3] > 0
        out[m] = tgt[m]
    return out


def puff(f, x, y, r, cols, seed=0, over=False):
    """boss_b_fx.puff per fine sample: the same random edge per original pixel (drawn in the ×1's order)."""
    f = fine_of(f)
    k = K
    rng = np.random.default_rng(seed)
    H, W = f.shape[:2]
    h, w = H // k, W // k
    pal = np.array([tuple(c) + ((255,) if len(c) == 3 else ()) for c in cols], np.uint8)
    for yy in range(int(y - r - 1), int(y + r + 2)):
        for xx in range(int(x - r - 1), int(x + r + 2)):
            if not (0 <= xx < w and 0 <= yy < h):
                continue
            lim = 1.0 - 0.18 * rng.random()
            blk = f[yy * k:(yy + 1) * k, xx * k:(xx + 1) * k]
            sy_, sx_ = np.mgrid[0:k, 0:k]
            dx, dy = xx + (sx_ + 0.5) / k - x, yy + (sy_ + 0.5) / k - y
            d = np.hypot(dx, dy) / max(r, 0.5)
            m = d <= lim
            if not over:
                m &= blk[..., 3] == 0
            lit = -(dx + dy) / max(r, 0.5) * 0.5 + 0.5 - 0.3 * d
            ci = np.where(lit > 0.62, 0, np.where(lit > 0.3, 1, 2))
            blk[m] = pal[np.minimum(ci, len(cols) - 1)[m]]
    return f


def put(img, x, y, c):
    x, y = int(x), int(y)
    v = as_view(img)
    if 0 <= y < v.shape[0] and 0 <= x < v.shape[1]:
        v[y, x] = c


def putpx(img, x, y, c, only_empty=False):
    """story_*_sprites.putpx at ×K: the original pixel (floor of x, y) filled whole, only where empty if asked."""
    x, y = int(math.floor(x)), int(math.floor(y))
    v = as_view(img)
    if 0 <= y < v.shape[0] and 0 <= x < v.shape[1]:
        if only_empty and v[y, x, 3]:
            return
        v[y, x] = c


def empty_put(f, x, y, c):
    x, y = int(x), int(y)
    v = as_view(f)
    if 0 <= y < v.shape[0] and 0 <= x < v.shape[1] and v[y, x, 3] == 0:
        v[y, x] = c


def _alpha1(f):
    """The original-pixel alpha mask of the fine image f (a pixel is opaque if any of its samples is)."""
    k = K
    h, w = f.shape[0] // k, f.shape[1] // k
    return f[:h * k, :w * k, 3].reshape(h, k, w, k).max(axis=(1, 3)) > 0


def wyrm_aura(f, col, step, n=1):
    """boss_b_wyrm_clips.aura at ×K: the same dotted rings of original pixels round the silhouette, each chosen
    pixel a round dot over the empty samples only (the checker's dots touch diagonally: they stay apart)."""
    if K == 1:
        return _ORIG[("boss_b_wyrm_clips", "aura")](f, col, step, n)
    a = _alpha1(f)
    for _ in range(n):
        g = a.copy()
        g[1:, :] |= a[:-1, :]
        g[:-1, :] |= a[1:, :]
        g[:, 1:] |= a[:, :-1]
        g[:, :-1] |= a[:, 1:]
        ring = g & ~a
        for y, x in zip(*np.nonzero(ring)):
            if (x + y + step) % 2 == 0:
                k = K
                y0, y1, x0, x1 = max(0, (y - 1) * k), (y + 2) * k, max(0, (x - 1) * k), (x + 2) * k
                win = f[y0:y1, x0:x1]
                before = win.copy()
                _stamp(f, k, x, y, col, [])
                occ = before[..., 3] > 0
                win[occ] = before[occ]
        a = g
    return f


def rim_halo(img, color, density, seed, rings=1, floor=None):
    """boss_l_gigaboss.halo at ×K: the same rim of original pixels (grown `rings` pixels, the same draws), each
    chosen pixel a round dot over empty samples only."""
    import boss_l_gigaboss as g
    floor = g.GY if floor is None else floor
    out = img.copy()
    rng = np.random.RandomState(seed)
    a = _alpha1(out)
    gm = a.copy()
    for _ in range(rings):
        n = gm.copy()
        n[1:] |= gm[:-1]
        n[:-1] |= gm[1:]
        n[:, 1:] |= gm[:, :-1]
        n[:, :-1] |= gm[:, 1:]
        gm = n
    rim = gm & ~a
    rim[floor:] = False
    sel = rim & (rng.uniform(0, 1, rim.shape) < density)
    for y, x in zip(*np.nonzero(sel)):
        empty_put(out, x, y, color)
    return out


def trim_l(img):
    """boss_l_gigaboss.trim at ×K: nothing under the ground line nor on the frame's border (in original pixels)."""
    import boss_l_gigaboss as g
    k = K
    img[(g.GY + 3) * k:, :, :] = 0
    img[:2 * k, :, :] = 0
    img[:, :2 * k, :] = 0
    img[:, -2 * k:, :] = 0
    return img


class PhenixShower:
    """boss_h_phenix.Shower at ×K: the same draws per original pixel (which falls when, where it goes, ember or ash);
    a pixel still in place keeps its fine samples, a falling one is a round dot."""

    def __init__(self, base, seed):
        import boss_h_phenix as P
        k = K
        img = np.asarray(base).copy()
        h, w = img.shape[0] // k, img.shape[1] // k
        alpha_f = img[:, :, 3] > 0
        out_f = np.all(img[:, :, :3] == np.array(P.OUTLINE[:3], np.uint8), axis=2) & alpha_f
        blk = lambda m: m[:h * k, :w * k].reshape(h, k, w, k).mean(axis=(1, 3))
        a1 = blk(alpha_f) > 0
        inner = blk(alpha_f & ~out_f)
        self.img, self.alpha_f, self.outline_f = img, alpha_f, out_f
        tag, ys, xs = REPLAY[_REPLAY_I[0]]  # the ×1's own pixels (its draws follow their count and order)
        _REPLAY_I[0] += 1
        assert tag == "shower", tag
        self.ys, self.xs = ys, xs
        rng = np.random.default_rng(seed)
        y0, y1 = ys.min(), ys.max()
        hn = (ys - y0) / max(1, y1 - y0)
        self.delay = 0.04 + 0.42 * rng.random(len(ys)) + 0.4 * hn
        self.vx = rng.normal(0.0, 8.0, len(ys))
        self.g = 380.0 + 160.0 * rng.random(len(ys))
        self.ph = rng.random(len(ys)) * P.TAU
        self.part = rng.random(len(ys)) < 0.5
        lm = P.light_mask(img)
        self.ember = lm[ys * k + k // 2, xs * k + k // 2] | (rng.random(len(ys)) < 0.16)
        self.hh = rng.random(len(ys))
        self.shape1 = (h, w)

    def frame(self, t):
        import boss_h_phenix as P
        k = K
        out = np.zeros_like(self.img)
        age = t - self.delay
        stay = age <= 0
        ys, xs = self.ys, self.xs
        m = np.zeros(self.shape1, bool)
        m[ys[stay], xs[stay]] = True
        up = lambda q: np.repeat(np.repeat(q, k, axis=0), k, axis=1)
        out[self.outline_f & up(P._dilate(m))] = P.OUTLINE
        keep = up(m) & self.alpha_f & ~self.outline_f
        out[keep] = self.img[keep]
        edge = stay & (age > -0.07)
        for tone in (2, 3):
            e = np.zeros(self.shape1, bool)
            sel = edge & ((self.hh > 0.5) if tone == 2 else (self.hh <= 0.5))
            e[ys[sel], xs[sel]] = True
            out[up(e) & self.alpha_f & ~self.outline_f] = P.PC[tone]
        fall = (~stay) & self.part
        a = age[fall]
        fy = ys[fall] + self.g[fall] * a * a + 12 * a
        fx = xs[fall] + self.vx[fall] * a + 1.6 * np.sin(a * 9 + self.ph[fall])
        ok = (fy < P.GROUND - 2) & (fx >= 3) & (fx < P.W - 3) & (fy >= 3)
        emb = self.ember[fall]
        v = View(out)
        done = set()
        for i in np.nonzero(ok)[0]:
            X, Y = int(fx[i]), int(fy[i])
            if (X, Y) in done or v[Y, X, 3]:
                continue
            done.add((X, Y))
            c = P.LADDER[min(len(P.LADDER) - 1, 2 + int(a[i] * 12))] if emb[i] else P.ASH[1 + min(3, int(a[i] * 7))]
            _stamp(out, k, X, Y, c, [])  # a grain: one round dot, apart from its neighbours (as the ×1's pixels)
        return out


# ============================================================================ installing
REPLACE = {  # module: {name: replacement or "view" (the original run through a View)}
    "story_monolithe_sprites": {"putpx": putpx},
    "story_pyrrhax_sprites": {"putpx": putpx},
    "raster": {"put": put, "outline_rgba": outline_rgba, "blank": blank, "shift": shift},
    "boss": {"shake": shake},
    "boss_b_fx": {"shake": shake, "shatter": shatter, "puff": puff},
    "effects": {"put": put, "sparkle": "view", "burst": burst, "chunk": "view", "dissolve": dissolve},
    "boss_a_common": {"put": put, "empty_put": empty_put, "motes": "view", "ring": "view", "streak": "view",
                      "glow_orb": glow_orb, "dust_cloud": dust_cloud, "debris": "view", "shard": "view",
                      "split_frame": split_frame, "shake": shake},
    "boss_c_common": {"clip_below": clip_below, "hline": "view", "dash_arc": "view", "scatter_px": "view"},
    "gigaboss_kit": {"blob": blob, "halo": "view"},
    "boss_l_gigaboss": {"halo": rim_halo, "trim": trim_l},
    "boss_h_phenix": {"Shower": PhenixShower},
    "boss_b_wyrm_clips": {"aura": wyrm_aura},
}


def alpha1(img):
    """The original's opacity mask of a frame drawn over its pixels: ×1 the frame's own; ×K the one the ×1 pass
    recorded for this call (the fine frame's own reduction can hold a few more pixels, which would change the draws)."""
    if K == 1:
        return img[:, :, 3] > 0
    tag, a = REPLAY[_REPLAY_I[0]]
    _REPLAY_I[0] += 1
    assert tag == "alpha1" and a.shape == (img.shape[0] // K, img.shape[1] // K), (tag, getattr(a, "shape", None))
    return a


_EMPTY_FROM = ("boss_b_wyrm_clips",)  # modules whose draws hang on boss_b_fx.empty_at (a draw made only if empty)


def _wrap_empty_at():
    """boss_b_fx.empty_at, called from _EMPTY_FROM: ×1 records each answer, ×K gives the recorded one back (the fine
    silhouette's edge can cover a pixel the ×1 left empty: the draws would fall out of step)."""
    import importlib
    try:
        fx = importlib.import_module("boss_b_fx")
    except ImportError:
        return
    orig = fx.empty_at
    if getattr(orig, "_x4_empty", False):
        return

    def empty_at(f, x, y):
        if sys._getframe(1).f_globals.get("__name__") not in _EMPTY_FROM:
            return orig(f, x, y)
        if K == 1:
            r = bool(orig(f, x, y))
            if RECORD is not None:
                RECORD.append(("empty", r))
            return r
        if REPLAY is None:
            return orig(f, x, y)
        tag, r = REPLAY[_REPLAY_I[0]]
        _REPLAY_I[0] += 1
        assert tag == "empty", tag
        if r and not (0 <= int(x) < f.shape[1] // K and 0 <= int(y) < f.shape[0] // K):
            r = False
        return r
    empty_at._x4_empty = True
    fx.empty_at = empty_at


def install_record(store):
    """The ×1 pass: only the effects whose draws are replayed at ×K, recording into `store` (a list)."""
    global K, RECORD
    K, RECORD = 1, store
    import importlib
    _wrap_empty_at()
    try:  # the phoenix's shower of cinders: the pixels that fall (their draws follow their count and order)
        ph = importlib.import_module("boss_h_phenix")
        sh_init = ph.Shower.__init__

        def sh_rec(self, base, seed, _init=sh_init):
            _init(self, base, seed)
            RECORD.append(("shower", self.ys.copy(), self.xs.copy()))
        ph.Shower.__init__ = sh_rec
    except ImportError:
        pass
    try:  # the Kraken's ink: the original's alpha of each dying frame (its draws are made over its pixels)
        kr = importlib.import_module("boss_g_kraken")
        ink = kr.Kraken.ink_dissolve

        def ink_rec(self, base, t, seed, _ink=ink):
            RECORD.append(("alpha1", np.asarray(base)[:, :, 3] > 0))
            return _ink(self, base, t, seed)
        kr.Kraken.ink_dissolve = ink_rec
    except ImportError:
        pass
    for modname, name, rep in (("boss_b_fx", "shatter", shatter),):
        try:
            mod = importlib.import_module(modname)
        except ImportError:
            continue
        orig = getattr(mod, name)
        _ORIG[(modname, name)] = orig
        for m in list(sys.modules.values()):
            d = getattr(m, "__dict__", None) if m is not None else None
            if d:
                for attr, val in list(d.items()):
                    if val is orig:
                        setattr(m, attr, rep)


def install(k):
    """Replaces the helpers (in their module and wherever a module imported them by name) for renders at ×k."""
    global K
    K = k
    import importlib
    _wrap_empty_at()
    for modname, table in REPLACE.items():
        try:
            mod = importlib.import_module(modname)
        except ImportError:
            continue
        for name, rep in table.items():
            orig = _ORIG.get((modname, name))
            if orig is None:
                orig = getattr(mod, name, None)
                if orig is None:
                    continue
                _ORIG[(modname, name)] = orig
            new = viewed(orig) if rep == "view" else rep
            for m in list(sys.modules.values()):
                if m is None or m is sys.modules[__name__]:
                    continue
                d = getattr(m, "__dict__", None)
                if not d:
                    continue
                for attr, val in list(d.items()):
                    if val is orig:
                        setattr(m, attr, new)
            _ORIG[(modname, name, "new")] = new
