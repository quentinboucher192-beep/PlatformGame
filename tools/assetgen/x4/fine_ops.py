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
import sys

import numpy as np

K = 1
_ORIG = {}


# ============================================================================ one original pixel on a fine image
def _dot(k):
    yy, xx = np.mgrid[0:3 * k, 0:3 * k]
    d = np.hypot((xx + 0.5) / k - 1.5, (yy + 0.5) / k - 1.5)
    return np.clip((0.62 - d) * k + 0.5, 0.0, 1.0).astype(np.float32)


_DOTS = {}


def paint_dot(f, x, y, c, k=None):
    """A round dot of colour c (RGB/RGBA) over the original pixel (x, y) of the fine image f (alpha over)."""
    k = k or K
    if k not in _DOTS:
        _DOTS[k] = _dot(k)
    cov = _DOTS[k]
    x, y = int(x), int(y)
    h, w = f.shape[:2]
    x0, y0 = (x - 1) * k, (y - 1) * k
    xa, ya, xb, yb = max(0, x0), max(0, y0), min(w, x0 + 3 * k), min(h, y0 + 3 * k)
    if xa >= xb or ya >= yb:
        return
    c = np.asarray(c, np.float32)
    if c.shape[0] == 3:
        c = np.append(c, 255.0)
    a = cov[ya - y0:yb - y0, xa - x0:xb - x0, None] * (c[3] / 255.0)
    blk = f[ya:yb, xa:xb].astype(np.float32)
    ab = blk[..., 3:4] / 255.0
    oa = a + ab * (1 - a)
    rgb = (c[:3] * a + blk[..., :3] * ab * (1 - a)) / np.maximum(oa, 1e-6)
    out = np.concatenate([rgb, oa * 255.0], axis=-1)
    out[oa[..., 0] <= 0] = 0
    f[ya:yb, xa:xb] = np.clip(np.round(out), 0, 255).astype(np.uint8)


class View:
    """The fine image f seen in original pixels, for helpers that read and write single pixels: `shape` is the
    original's, v[y, x, 3] the most opaque sample of that pixel (0: empty), v[y, x] its centre sample, and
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
                    return self._block(y, x)[..., 3].max()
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
    thr_f = np.asarray(Image.fromarray(thr.astype(np.float32), "F").resize((W, H), Image.BICUBIC), np.float32)
    keep = alpha_f & (t < thr_f)
    glow = alpha_f & (t >= thr_f) & (t < thr_f + edge)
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


def empty_put(f, x, y, c):
    x, y = int(x), int(y)
    v = as_view(f)
    if 0 <= y < v.shape[0] and 0 <= x < v.shape[1] and v[y, x, 3] == 0:
        v[y, x] = c


# ============================================================================ installing
REPLACE = {  # module: {name: replacement or "view" (the original run through a View)}
    "raster": {"put": put, "outline_rgba": outline_rgba, "blank": blank, "shift": shift},
    "boss": {"shake": shake},
    "boss_b_fx": {"shake": shake, "shatter": shatter, "puff": puff},
    "effects": {"put": put, "sparkle": "view", "burst": burst, "chunk": "view", "dissolve": dissolve},
    "boss_a_common": {"put": put, "empty_put": empty_put, "motes": "view", "ring": "view", "streak": "view",
                      "glow_orb": glow_orb, "dust_cloud": dust_cloud, "debris": "view", "shard": "view",
                      "split_frame": split_frame, "shake": shake},
    "boss_c_common": {"clip_below": clip_below, "hline": "view", "dash_arc": "view", "scatter_px": "view"},
    "gigaboss_kit": {"blob": blob, "halo": "view"},
}


def install_record(store):
    """The ×1 pass: only the effects whose draws are replayed at ×K, recording into `store` (a list)."""
    global K, RECORD
    K, RECORD = 1, store
    import importlib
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
