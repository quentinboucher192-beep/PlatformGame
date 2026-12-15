"""The sprites of the Tricéphale's story (« L'Œuf aux trois cœurs », 2.155, version 2): the actors of
its six animated shots, drawn frame by frame like the game's sprites (sheets under
assets/stories/tricephale/, clips in assets/animations/stories/tricephale_<name>.json;
data/stories/tricephale.json places them).

  oeuf        the egg with three hearts: falling ablaze, beating, cracking, cracked          40x52
  coque       the bottom of its shell once hatched (in front of the hatchling's necks)       40x52
  eclat       a shard of its shell, spinning                                                 16x16
  traine      its trail of fire as it falls (drawn added, along FALL)                        64x80
  couronnee   the hatchling's crowned head on its neck: idle, snapping, crying       } the heads of the
  centrale    its central head                                                       } gigaboss's rig
  serpent     its serpent head                                                       } (drakonys_gigaboss.py), each alone
  tricephale  grown up, standing: idle, its three heads striking together, roaring           256x192
  onde        the shock of a head's strike, in its colour (violet, rose, vert)               32x32
  grain       a stone falling                                                                16x16
  astre       a twinkling star                                                               16x16

The five dragons and the dragonets are the game's own sheets (animations/dragon_*.json,
animations/dragonnet_*.json).  One sheet pixel is two units of the story's stage.  Deterministic."""
import math

import numpy as np

import drakonys_gigaboss as giga
from raster import Canvas, TCanvas
from story_monolithe_sprites import C, blank, grain_clips, putpx, twinkle_clips  # noqa: F401

TAU = 2 * math.pi
HEART = [("#b583ff", (-5, -6)), ("#ff5a8e", (5, -1)), ("#9dff3a", (-1, 7))]  # its three hearts: crowned, central, serpent
SHELL = ["#6a5a94", "#46386c", "#2e2450", "#1c1434", "#0e0a1c"]
FALL = math.radians(-60)  # the direction of its trail (up and to the right: it falls down to the left)


def _rgb(h):
    return np.array([int(h[i:i + 2], 16) for i in (1, 3, 5)], np.float32)


# ======================================================================= the ×K versions (docs/ASSET_SPEC.md § 22)
def _fine():
    """Samples a pixel for the ×K versions (the builder sets raster.Canvas.SCALE and SS; 1: the game's sheets)."""
    return Canvas.SCALE * Canvas.SS


def _fgrid(w, h):
    """(x, y) of the samples of a w x h frame drawn R times finer, in the frame's continuous pixels (a pixel's
    centre at +0.5, like the loops of the game's sheets)."""
    R = _fine()
    yy, xx = np.mgrid[0:h * R, 0:w * R].astype(np.float64)
    return (xx + 0.5) / R, (yy + 0.5) / R


def _fstroke(f, p0, p1, col, r, only_on=True):
    """A stroke of half-width r (pixels) on a fine frame (continuous pixel coordinates; a dot when p0 == p1)."""
    R = _fine()
    h, w = f.shape[:2]
    x0 = max(0, int((min(p0[0], p1[0]) - r) * R) - 1)
    x1 = min(w, int((max(p0[0], p1[0]) + r) * R) + 2)
    y0 = max(0, int((min(p0[1], p1[1]) - r) * R) - 1)
    y1 = min(h, int((max(p0[1], p1[1]) + r) * R) + 2)
    if x1 <= x0 or y1 <= y0:
        return
    yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float64)
    px, py = (xx + 0.5) / R, (yy + 0.5) / R
    dx, dy = p1[0] - p0[0], p1[1] - p0[1]
    ll = dx * dx + dy * dy
    t = np.clip(((px - p0[0]) * dx + (py - p0[1]) * dy) / ll, 0, 1) if ll > 1e-9 else 0.0
    m = (px - p0[0] - t * dx) ** 2 + (py - p0[1] - t * dy) ** 2 <= r * r
    sub = f[y0:y1, x0:x1]
    if only_on:
        m &= sub[..., 3] > 0
    sub[m] = col


def _egg_fine(k, n, heat=0.0, crack=0.0, flicker=0.0, half=None):
    """`_egg` R times finer: the same shell, hearts and cracks, smooth (its scales round dots, no dithering)."""
    x, y = _fgrid(40, 52)
    a = TAU * k / n
    beats = [0.5 + 0.5 * math.sin(a + TAU * j / 3) for j in range(3)]
    dx, dy = (x - EC[0]) / ER[0], (y - EC[1]) / ER[1]
    d = dx * dx + dy * dy
    on = d <= 1.0
    xi, yi = np.floor(x), np.floor(y)
    if half is not None:
        on &= ~(y - 0.5 < half + 2.5 * np.sin((x - 0.5) * 1.7) + np.where(xi % 5 == 0, 2, 0))
    shade = 0.35 + 0.65 * d + 0.45 * (dx * 0.6 + dy * 0.5)
    q = (xi + (yi // 4) * 2) % 4
    lattice = ((yi % 4 == 0) & (q == 0)) | ((q == 2) & (yi % 4 == 2))
    scale = lattice & ((x - xi - 0.5) ** 2 + (y - yi - 0.5) ** 2 < 0.22)
    ci = np.clip(shade * 3.2 + np.where(scale, 0.6, 0.0) + 0.15, 0, 4).astype(int)
    col = np.array([_rgb(c) for c in SHELL])[ci]
    glow = np.zeros(x.shape + (3,))
    for j, (hc, (hx, hy)) in enumerate(HEART):  # the hearts glowing through the shell
        r = np.hypot(x - EC[0] - hx, y - EC[1] - hy)
        rr = 4.5 + 1.5 * beats[j] + 1.5 * heat
        glow += _rgb(hc) * np.where(r < rr, np.clip(1 - r / rr, 0, 1) ** 1.5 * (0.45 + 0.55 * beats[j]), 0.0)[..., None]
    if heat > 0:
        hh = np.maximum(0.0, -dx * 0.7 + dy * 0.7) * heat
        glow += np.array([255, 210, 240]) * (np.maximum(0.0, hh - 0.25) * 1.2)[..., None]
    if half is not None:
        glow += _rgb("#d8a8ff") * 0.5 * (y - 0.5 < half + 5)[..., None]
    f = np.zeros(x.shape + (4,), np.uint8)
    f[..., :3] = np.clip(col + glow, 0, 255).astype(np.uint8)
    f[..., 3] = 255
    rim = d > 0.86
    f[rim] = C("#08040e") if heat == 0 else (255, 193, 235, 255)  # lit: its two colours mixed
    f[~on] = 0
    if crack > 0:
        for i, pts in enumerate(CRACKS):
            m = int(len(pts) * min(1.0, crack * (1.2 - 0.12 * i)))
            for j in range(1, m):
                (x0, y0), (x1, y1) = pts[j - 1], pts[j]
                for s in np.linspace(0, 1, 6):
                    px, py = x0 + (x1 - x0) * s, y0 + (y1 - y0) * s
                    near = min(range(3), key=lambda q_: math.hypot(px - EC[0] - HEART[q_][1][0], py - EC[1] - HEART[q_][1][1]))
                    hot = 0.6 + 0.4 * math.sin(a * 2 + j + i) * flicker
                    c = _rgb(HEART[near][0]) * (0.5 + 0.5 * hot) + 255 * 0.5 * hot
                    _fstroke(f, (px, py), (px, py), tuple(int(v) for v in np.clip(c, 0, 255)) + (255,), 0.6)
                    if (int(px) + int(py)) % 2 == 0:
                        _fstroke(f, (px + 1.0, py), (px + 1.0, py), C("#ffffff") if hot > 0.8 else C(HEART[near][0]), 0.42)
    return f


# ======================================================================= the egg
EC, ER = (20.0, 29.0), (14.0, 19.0)  # its centre and radii in the 40x52 frame (its foot on y = 48)


def _cracks(seed=155):
    """Jagged cracks from the crown of the egg running down and around it (points from start to end)."""
    rng = np.random.default_rng(seed)
    out = []
    for a0 in (-1.9, -1.2, -0.5, 0.25, 2.6):
        pts, a = [], a0
        for j in range(14):
            u = j / 13
            r = 0.15 + 0.85 * u
            a += rng.uniform(-0.35, 0.35)
            pts.append((EC[0] + math.cos(a) * ER[0] * r * 0.95, EC[1] - ER[1] * (1 - u * 1.4) + math.sin(a) * 2.5))
        out.append(pts)
    return out


CRACKS = _cracks()


def _egg(k, n, heat=0.0, crack=0.0, flicker=0.0, half=None):
    if _fine() != 1:
        return _egg_fine(k, n, heat, crack, flicker, half)
    f = blank(40, 52)
    a = TAU * k / n
    beats = [0.5 + 0.5 * math.sin(a + TAU * j / 3) for j in range(3)]
    lit = np.zeros((52, 40, 3), np.float32)
    for y in range(52):
        for x in range(40):
            dx, dy = (x + 0.5 - EC[0]) / ER[0], (y + 0.5 - EC[1]) / ER[1]
            d = dx * dx + dy * dy
            if d > 1.0:
                continue
            if half is not None and y < half + 2.5 * math.sin(x * 1.7) + (2 if x % 5 == 0 else 0):
                continue
            shade = 0.35 + 0.65 * d + 0.45 * (dx * 0.6 + dy * 0.5)  # lit from the upper left
            scale = (y % 4 == 0 and (x + (y // 4) * 2) % 4 == 0) or ((x + (y // 4) * 2) % 4 == 2 and y % 4 == 2)
            ci = int(min(4, max(0, shade * 3.2 + (0.6 if scale else 0) + (0.3 if (x + y) % 2 else 0))))
            col = _rgb(SHELL[ci])
            glow = np.zeros(3, np.float32)
            for j, (hc, (hx, hy)) in enumerate(HEART):  # the hearts glowing through the shell
                r = math.hypot(x + 0.5 - EC[0] - hx, y + 0.5 - EC[1] - hy)
                rr = 4.5 + 1.5 * beats[j] + 1.5 * heat
                if r < rr:
                    g = (1 - r / rr) ** 1.5 * (0.45 + 0.55 * beats[j])
                    glow += _rgb(hc) * g
            if heat > 0:  # ablaze: its leading side (down and to the left) white hot
                h = max(0.0, -dx * 0.7 + dy * 0.7) * heat
                glow += np.array([255, 210, 240], np.float32) * max(0.0, h - 0.25) * 1.2
            if half is not None and y < half + 5:  # the broken rim lit by what is inside
                glow += _rgb("#d8a8ff") * 0.5
            c = np.clip(col + glow, 0, 255)
            f[y, x] = (int(c[0]), int(c[1]), int(c[2]), 255)
            lit[y, x] = glow
            if d > 0.86:
                f[y, x] = C("#08040e") if heat == 0 else C("#ffe8ff") if (x + y + k) % 2 else C("#ff9ad8")
    if crack > 0:
        for i, pts in enumerate(CRACKS):
            m = int(len(pts) * min(1.0, crack * (1.2 - 0.12 * i)))
            for j in range(1, m):
                (x0, y0), (x1, y1) = pts[j - 1], pts[j]
                for s in np.linspace(0, 1, 6):
                    x, y = x0 + (x1 - x0) * s, y0 + (y1 - y0) * s
                    near = min(range(3), key=lambda q: math.hypot(x - EC[0] - HEART[q][1][0], y - EC[1] - HEART[q][1][1]))
                    hot = 0.6 + 0.4 * math.sin(a * 2 + j + i) * flicker
                    c = _rgb(HEART[near][0]) * (0.5 + 0.5 * hot) + 255 * 0.5 * hot
                    xi, yi = int(x), int(y)
                    if 0 <= yi < 52 and 0 <= xi < 40 and f[yi, xi, 3]:
                        f[yi, xi] = tuple(int(v) for v in np.clip(c, 0, 255)) + (255,)
                        if xi + 1 < 40 and f[yi, xi + 1, 3] and (xi + yi) % 2 == 0:
                            f[yi, xi + 1] = C("#ffffff") if hot > 0.8 else C(HEART[near][0])
    return f


def egg_clips():
    return [("fall", [_egg(i, 6, heat=1.0) for i in range(6)], dict(fps=12)),
            ("pulse", [_egg(i, 8) for i in range(8)], dict(fps=7)),
            ("crack", [_egg(i, 6, crack=0.15 + 0.17 * i, flicker=1.0) for i in range(6)],
             dict(durations=[0.3, 0.25, 0.25, 0.2, 0.2, 0.3], loop=False, next="fendu")),
            ("fendu", [_egg(i, 4, crack=1.0, flicker=1.0) for i in range(4)], dict(fps=10))]


def shell_clips():
    return [("idle", [_egg(i, 4, half=32.0) for i in range(4)], dict(fps=6))]


def shard_clips():
    fr = []
    tri = [(-4.5, -2.0), (3.5, -3.0), (1.0, 4.0), (-2.0, 2.5)]
    for i in range(6):
        f = blank(16, 16)
        a = TAU * i / 6
        ca, sa = math.cos(a), math.sin(a)
        pts = [(8 + x * ca - y * sa, 8 + x * sa + y * ca) for x, y in tri]
        if _fine() != 1:  # the ×K version: the same shard, its light rim, shaded in bands (lit from the top left)
            px, py = _fgrid(16, 16)
            inside = np.ones(px.shape, bool)
            edge = np.full(px.shape, 1e9)
            for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
                cr = (x1 - x0) * (py - y0) - (y1 - y0) * (px - x0)
                inside &= cr >= 0
                edge = np.minimum(edge, np.abs(cr) / math.hypot(x1 - x0, y1 - y0))
            f = np.zeros(px.shape + (4,), np.uint8)
            lit = (px - 8) * -0.6 + (py - 8) * -0.8
            f[inside] = C(SHELL[2])
            f[inside & (lit > 1.2)] = C(SHELL[1])
            f[inside & (lit < -1.6)] = C(SHELL[3])
            f[inside & (edge < 0.6)] = C("#9a7ad0")
            fr.append(f)
            continue
        for y in range(16):
            for x in range(16):
                px, py = x + 0.5, y + 0.5
                inside = True
                for j in range(len(pts)):
                    (x0, y0), (x1, y1) = pts[j], pts[(j + 1) % len(pts)]
                    if (x1 - x0) * (py - y0) - (y1 - y0) * (px - x0) < 0:
                        inside = False
                        break
                if inside:
                    edge = min(abs((x1 - x0) * (py - y0) - (y1 - y0) * (px - x0)) / math.hypot(x1 - x0, y1 - y0)
                               for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]))
                    f[y, x] = C("#9a7ad0") if edge < 0.6 and (x + y + i) % 2 else C(SHELL[1 + (x + y + i) % 3])
        fr.append(f)
    return [("spin", fr, dict(fps=10))]


def trail_clips():
    """A plume of fire behind the falling egg: from its head (the pivot) up along FALL, flickering."""
    fr = []
    hx, hy = 8.0, 72.0
    ux, uy = math.cos(FALL), math.sin(FALL)
    ramp = [_rgb(c) for c in ("#ffffff", "#ffd8f4", "#ff8ad0", "#b583ff", "#6a3ab0", "#2a1050")]
    rng = np.random.default_rng(156)
    noise = rng.random((4, 80, 64))
    for i in range(4):
        if _fine() != 1:  # the ×K version: the same plume on the samples, its grain smoothed between the pixels
            from PIL import Image
            x, y = _fgrid(64, 80)
            nz = np.asarray(Image.fromarray(noise[i].astype(np.float32), "F").resize(x.shape[::-1], Image.BICUBIC), np.float64)
            dx, dy = x - hx, y - hy
            s = dx * ux + dy * uy
            d = np.abs(-dx * uy + dy * ux)
            w = 3.0 + np.maximum(0.0, s) * 0.11 + 0.8 * np.sin(s * 0.5 - i * 1.6)
            v = np.clip(1 - np.clip(s, 0, None) / 78, 0, None) ** 1.3 * np.exp(-(d / w) ** 2) - 0.25 * nz * (s / 78)
            v = np.where(s < 0, v * np.exp(-(s / 2) ** 2), v)
            on = (s >= -3) & (s <= 78) & (v > 0.06)
            ci = np.clip(((1 - v) * 6).astype(int), 0, 5)
            f = np.zeros(x.shape + (4,), np.uint8)
            f[..., :3] = np.array(ramp)[ci].astype(np.uint8)
            f[..., 3] = np.clip(90 + 200 * v, 0, 255).astype(np.uint8)
            f[~on] = 0
            fr.append(f)
            continue
        f = blank(64, 80)
        for y in range(80):
            for x in range(64):
                dx, dy = x + 0.5 - hx, y + 0.5 - hy
                s = dx * ux + dy * uy
                d = abs(-dx * uy + dy * ux)
                if s < -3 or s > 78:
                    continue
                w = 3.0 + max(0.0, s) * 0.11 + 0.8 * math.sin(s * 0.5 - i * 1.6)
                v = (1 - max(0.0, s) / 78) ** 1.3 * math.exp(-(d / w) ** 2) - 0.25 * noise[i, y, x] * (s / 78)
                if s < 0:
                    v *= math.exp(-(s / 2) ** 2)
                if v <= 0.06:
                    continue
                ci = min(5, int((1 - v) * 6))
                c = ramp[ci]
                f[y, x] = (int(c[0]), int(c[1]), int(c[2]), int(min(255, 90 + 200 * v)))
        fr.append(f)
    return [("burn", fr, dict(fps=14))]


# ======================================================================= the heads, alone (the hatchling)
NECK_R = {"couronnee": [10.0, 6.5], "centrale": [14.0, 9.5], "serpent": [9.5, 6.0]}
DRAW_HEAD = {"couronnee": "_head_crowned", "centrale": "_head_central", "serpent": "_head_serpent"}


def _head_alone(k, p):
    g = giga.Gigaboss()
    cv = TCanvas(giga.W, giga.H, rot=0.0, center=(128.0, 160.0), offset=(0.0, 0.0))
    seam = (giga.GLOW_A, 0.16, 0.5 + 0.25 * p.glow)
    g._neck(cv, p, k, 1.5 * math.sin(p.t), NECK_R[k], seam)
    cv.tag = "tête"
    getattr(g, DRAW_HEAD[k])(cv, p, g.head(p, k))
    return cv.render()


def _head_poses(k):
    """Its clips as poses (dx, dy, da, jaw) of its head: idle, snapping at a brother, crying."""
    idle = [(0.0, 1.5 * math.sin(TAU * i / 6), 0.05 * math.sin(TAU * i / 6 + 1.0), 0.15 + 0.1 * math.sin(TAU * i / 6)) for i in range(6)]
    snap = [(-4.0, -3.0, -0.3, 0.6), (-5.0, -4.0, -0.35, 1.0), (6.0, 2.0, 0.2, 1.0), (9.0, 3.0, 0.28, 0.0),
            (5.0, 1.0, 0.12, 0.1), (0.0, 0.0, 0.0, 0.3)]
    cry = [(-2.0, -6.0 - 1.0 * (i % 2), -0.55 + 0.04 * (i % 2), 1.0 - 0.1 * (i % 2)) for i in range(4)]
    return {"idle": idle, "snap": snap, "cry": cry}


def head_sheet(k):
    """(fw, fh, pivot, clips): one head on its neck, cropped to every pose it takes; its point the root of its neck."""
    poses = _head_poses(k)

    def render():
        raw = {}
        for name, ps in poses.items():
            raw[name] = []
            for i, (dx, dy, da, jaw) in enumerate(ps):
                heads = dict(giga.GPose.DEFAULTS["heads"])
                heads[k] = (dx, dy, da, jaw)
                raw[name].append(_head_alone(k, giga.GPose(t=TAU * i / len(ps), glow=0.8, heads=heads)))
        return raw
    raw = render()
    fine = Canvas.SCALE
    if fine != 1:  # the ×K version: cropped where the game's sheet is (its frames found at ×1)
        Canvas.SCALE, ss = 1, Canvas.SS
        Canvas.SS = 1
        try:
            raw1 = render()
        finally:
            Canvas.SCALE, Canvas.SS = fine, ss
    else:
        raw1 = raw
    alpha = np.max([f[..., 3] for fs in raw1.values() for f in fs], axis=0)
    ys, xs = np.nonzero(alpha)
    x0, y0, x1, y1 = int(xs.min()) - 1, int(ys.min()) - 1, int(xs.max()) + 2, int(ys.max()) + 2
    bx, by = giga.NECK_BASE[k]
    clips = []
    for name, fs in raw.items():
        meta = dict(fps=7) if name == "idle" else dict(fps=10) if name == "cry" else dict(durations=[0.14, 0.12, 0.06, 0.16, 0.14, 0.14])
        clips.append((name, [f[y0 * fine:y1 * fine, x0 * fine:x1 * fine].copy() for f in fs], meta))
    return (x1 - x0, y1 - y0, [int(bx) - x0, int(by) - y0], lambda: clips)


# ======================================================================= the Tricéphale grown up, standing
ADULT_PIVOT = [120, 191]


def _adult_poses():
    def heads(t, over=None):
        h = {}
        for j, (k, (dx, dy, da, jaw)) in enumerate(giga.GPose.DEFAULTS["heads"].items()):
            h[k] = (dx, dy + 1.5 * math.sin(t + j * 2.1), da + 0.04 * math.sin(t + j * 1.3), jaw)
        h.update(over or {})
        return h
    idle = [dict(t=TAU * i / 8, wing=0.15 + 0.1 * math.sin(TAU * i / 8), glow=0.6, heads=heads(TAU * i / 8)) for i in range(8)]
    strike = []
    for i, (back, fwd, jaw) in enumerate(((0.3, 0, 0.5), (0.7, 0, 0.8), (1.0, 0, 1.0), (1.0, 0, 1.0), (0, 0.7, 1.0), (0, 1.0, 0.9),
                                          (0, 1.0, 0.2), (0, 0.6, 0.3))):
        h = {k: (-5 * back + 12 * fwd, -8 * back + 9 * fwd, -0.45 * back + 0.4 * fwd, 0.2 + 0.8 * jaw) for k in giga.HEADS}
        strike.append(dict(t=0.0, wing=0.2 + 0.5 * back, glow=0.7 + 0.3 * max(back, fwd), tilt=-0.04 * back + 0.05 * fwd, heads=h))
    roar = [dict(t=TAU * i / 4, wing=0.6 + 0.1 * (i % 2), glow=1.0, tilt=-0.04,
                 heads={k: (-3, -8 - (i % 2), -0.5 + 0.03 * (i % 2), 1.0) for k in giga.HEADS}) for i in range(4)]
    return {"idle": idle, "strike": strike, "roar": roar}


_MOUTHS = {}


def adult_mouths(clip="idle", frame=0):
    """Where its three maws are in a frame of its sheet (pixels): {head: (x, y)}."""
    key = (clip, frame)
    if key not in _MOUTHS:
        g = giga.Gigaboss()
        g.draw(giga.GPose(**_adult_poses()[clip][frame]))
        _MOUTHS[key] = {k: (float(pt[0]), float(pt[1])) for k, (pt, _) in g.mouths.items()}
    return _MOUTHS[key]


def adult_clips():
    g = giga.Gigaboss()
    poses = _adult_poses()
    out = []
    for name, ps in poses.items():
        fr = [g.draw(giga.GPose(**p)) for p in ps]
        if name == "idle":
            out.append((name, fr, dict(fps=8)))
        elif name == "strike":
            out.append((name, fr, dict(durations=[0.16, 0.16, 0.2, 0.3, 0.06, 0.08, 0.3, 0.3], loop=False, next="roar")))
        else:
            out.append((name, fr, dict(fps=9)))
    return out


# ======================================================================= the shock of a strike
WAVE = {"violet": ("#ffffff", "#d8b8ff", "#b583ff", "#5a2a9a"), "rose": ("#ffffff", "#ffc0d4", "#ff5a8e", "#8a1848"),
        "vert": ("#ffffff", "#e4ffb0", "#9dff3a", "#3a8a1a")}


def wave_clips():
    out = []
    for name, cols in WAVE.items():
        fr = []
        for i in range(4):
            f = blank(32, 32)
            r = 7.0 + 2.0 * i
            if _fine() != 1:  # the ×K version: the same arc in bands, its dithered outer band half seen
                x, y = _fgrid(32, 32)
                dx, dy = x - 16, y - 16
                ang = np.arctan2(dy, dx)
                band = np.abs(np.hypot(dx, dy) - r)
                on = (np.abs(ang) <= 1.25) & (dx > 0) & (band < 2.2)
                ci = np.minimum(3, (band * 1.4 + np.abs(ang) * 0.9).astype(int))
                f = np.zeros(x.shape + (4,), np.uint8)
                f[..., :3] = np.array([C(c)[:3] for c in cols], np.uint8)[ci]
                f[..., 3] = np.array([255, 255, 200, 100], np.uint8)[ci]
                f[~on] = 0
                fr.append(f)
                continue
            for y in range(32):
                for x in range(32):
                    dx, dy = x + 0.5 - 16, y + 0.5 - 16
                    d = math.hypot(dx, dy)
                    ang = math.atan2(dy, dx)
                    if abs(ang) > 1.25 or dx <= 0:
                        continue
                    band = abs(d - r)
                    if band < 2.2:
                        ci = min(3, int(band * 1.4 + abs(ang) * 0.9))
                        if ci < 3 or (x + y + i) % 2 == 0:
                            f[y, x] = C(cols[ci], 255 if ci < 2 else 200)
            fr.append(f)
        out.append((name, fr, dict(fps=12)))
    return out


SHEETS = {
    "oeuf": (40, 52, [20, 48], egg_clips),
    "coque": (40, 52, [20, 48], shell_clips),
    "eclat": (16, 16, [8, 8], shard_clips),
    "traine": (64, 80, [8, 72], trail_clips),
    "tricephale": (giga.W, giga.H, ADULT_PIVOT, adult_clips),
    "onde": (32, 32, [16, 16], wave_clips),
    "grain": (16, 16, [8, 8], grain_clips),
    "astre": (16, 16, [8, 8], twinkle_clips),
}


def sheets():
    """Every sheet, the heads cropped to their poses (drawn once)."""
    out = dict(SHEETS)
    for k in giga.HEADS:
        out[k] = head_sheet(k)
    return out
