"""VFX textures (docs/ASSET_SPEC.md section 10) in assets/textures/fx/.
White / near-white so the engine can tint them, unless noted (explosion,
shield, teleport, slash edges and warning are coloured)."""
import math

import numpy as np

from common.palette import AMBER, CYAN, DANGER, OUTLINE, SKY, VIOLET, hex_rgba
from raster import outline_rgba
from sheet import save_png, strip

TAU = 2 * math.pi


def _grid(w, h):
    ys, xs = np.mgrid[0:h, 0:w]
    return xs + 0.5, ys + 0.5


def rgba_from(alpha, rgb=(255, 255, 255)):
    h, w = alpha.shape
    img = np.zeros((h, w, 4), np.uint8)
    img[..., 0], img[..., 1], img[..., 2] = rgb
    img[..., 3] = np.clip(alpha * 255 + 0.5, 0, 255).astype(np.uint8)
    img[img[..., 3] == 0] = 0
    return img


def glow():
    x, y = _grid(64, 64)
    r = np.hypot(x - 32, y - 32) / 32.0
    a = np.clip(1 - r, 0, 1) ** 2.2
    return rgba_from(a)


def particle():
    x, y = _grid(8, 8)
    r = np.hypot(x - 4, y - 4) / 4.0
    a = np.clip(1.15 - r, 0, 1)
    a = np.clip(a * 1.6, 0, 1) ** 1.4
    return rgba_from(a)


def spark():
    x, y = _grid(8, 8)
    d = np.sqrt(((x - 4) / 4.0) ** 2 + ((y - 4) / 1.1) ** 2)
    a = np.clip(1.05 - d, 0, 1) ** 0.8
    return rgba_from(np.clip(a * 1.3, 0, 1))


def star():
    img = np.zeros((8, 8, 4), np.uint8)
    W = (255, 255, 255)
    pts = {(3, 3): 255, (4, 3): 255, (3, 4): 255, (4, 4): 255,
           (3, 2): 230, (4, 2): 200, (3, 5): 200, (4, 5): 230, (2, 3): 230, (2, 4): 200, (5, 3): 200, (5, 4): 230,
           (3, 1): 150, (4, 6): 150, (1, 4): 150, (6, 3): 150, (3, 0): 70, (4, 7): 70, (0, 4): 70, (7, 3): 70}
    for (x, y), a in pts.items():
        img[y, x] = (*W, a)
    return img


def ring():
    x, y = _grid(64, 64)
    r = np.hypot(x - 32, y - 32)
    d = np.abs(r - 29.0)
    a = np.clip(1.0 - d / 1.8, 0, 1)
    inner = np.clip(1.0 - np.abs(r - 26.5) / 3.0, 0, 1) * 0.25 * (r < 29)
    return rgba_from(np.clip(a + inner, 0, 1))


def _blobs(w, h, blobs, falloff=1.6):
    x, y = _grid(w, h)
    a = np.zeros((h, w))
    for (cx, cy, r, k) in blobs:
        d = np.hypot(x - cx, y - cy) / r
        a = np.maximum(a, k * np.clip(1 - d, 0, 1) ** (1 / falloff))
    return a


def smoke():
    frames = []
    for i in range(4):
        t = i / 3
        s = 0.75 + 0.6 * t
        k = 1.0 - 0.6 * t
        blobs = [(8, 9 - 2 * t, 4.6 * s, k), (5.2, 10 - t, 3.4 * s, k * 0.9), (11, 9.5 - 1.5 * t, 3.6 * s, k * 0.9),
                 (8.5, 6 - 2 * t, 3.2 * s, k * 0.8)]
        a = _blobs(16, 16, blobs)
        # quantise into 4 alpha levels for a pixel-art feel
        a = np.round(a * 4) / 4
        img = rgba_from(np.clip(a, 0, 1), (236, 240, 246))
        frames.append(img)
    return strip(frames)


def dust():
    frames = []
    rng = np.random.default_rng(3)
    for i in range(5):
        t = i / 4
        img = np.zeros((16, 16, 4), np.uint8)
        k = 1.0 - 0.75 * t
        for side in (-1, 1):
            for j in range(3):
                cx = 8 + side * (1.5 + 5.5 * t + j * 1.2 * t)
                cy = 13.5 - 2.5 * t - j * 0.8
                r = 1.4 + 1.8 * t - j * 0.3
                for y in range(16):
                    for x in range(16):
                        if math.hypot(x + 0.5 - cx, y + 0.5 - cy) <= r:
                            a = int(255 * k * (0.9 if j == 0 else 0.7))
                            if img[y, x, 3] < a:
                                img[y, x] = (240, 236, 228, a)
        if i < 4:
            for _ in range(3 - i // 2):
                x = int(rng.integers(2, 14))
                y = int(rng.integers(6, 12))
                img[y, x] = (255, 255, 255, int(200 * k))
        frames.append(img)
    return strip(frames)


def slash():
    """Crescent slash (elliptic arc) sweeping top -> bottom in front of the hero."""
    frames = []
    W, H = 48, 32
    x, y = _grid(W, H)
    cx, cy = 6.0, 16.0
    rx, ry = 38.0, 15.2
    dx, dy = (x - cx) / rx, (y - cy) / ry
    rn = np.hypot(dx, dy)
    th = np.arctan2(dy, dx)
    spans = [(-1.45, -0.55, 0.45), (-1.45, 1.35, 1.0), (-0.75, 1.42, 0.7), (0.2, 1.45, 0.4)]
    cols = [(255, 255, 255, 255), CYAN[3], CYAN[2], CYAN[1], (CYAN[0][0], CYAN[0][1], CYAN[0][2], 170)]
    for i, (a0, a1, k) in enumerate(spans):
        img = np.zeros((H, W, 4), np.uint8)
        t = np.clip((th - a0) / (a1 - a0), 0, 1)
        within = (th >= a0) & (th <= a1)
        thick = 0.36 * k * np.sin(np.pi * np.clip(t * 0.8 + 0.2, 0, 1)) ** 0.6
        m = within & (rn <= 0.98) & (rn >= 0.98 - thick)
        rel = np.clip((0.98 - rn) / np.maximum(thick, 0.03), 0, 1)
        idx = np.clip((rel * 3.2 + (1 - t) * 1.4 + (1 - k) * 1.0).astype(int), 0, 4)
        if i == 3:
            m &= ((x.astype(int) + y.astype(int)) % 3 != 0)
        for j, c in enumerate(cols):
            img[m & (idx == j)] = c
        frames.append(img)
    return strip(frames)


def hit():
    frames = []
    for i in range(5):
        img = np.zeros((24, 24, 4), np.uint8)
        c = 12
        W_ = (255, 255, 255, 255)
        if i == 0:
            for d in range(-2, 3):
                img[c, c + d] = W_
                img[c + d, c] = W_
            img[c - 1:c + 1, c - 1:c + 1] = W_
        elif i in (1, 2):
            L = 9 if i == 1 else 11
            for d in range(-L, L + 1):
                a = 255 if abs(d) < L - 3 else 160
                img[c, c + d] = (255, 255, 255, a)
                img[c + d, c] = (255, 255, 255, a)
            dl = 5 if i == 1 else 7
            for d in range(-dl, dl + 1):
                for s in (1, -1):
                    x, y = c + d, c + s * d
                    if 0 <= x < 24 and 0 <= y < 24:
                        img[y, x] = (255, 255, 255, 220 if abs(d) < dl - 1 else 120)
            rr = 3 if i == 1 else 2
            for y in range(24):
                for x in range(24):
                    if math.hypot(x + 0.5 - c, y + 0.5 - c) < rr + 0.6:
                        img[y, x] = W_
            if i == 2:
                for y in range(24):
                    for x in range(24):
                        if abs(math.hypot(x + 0.5 - c, y + 0.5 - c) - 8.5) < 0.6:
                            img[y, x] = (255, 255, 255, 170)
        elif i == 3:
            for y in range(24):
                for x in range(24):
                    if abs(math.hypot(x + 0.5 - c, y + 0.5 - c) - 10.5) < 0.6 and (x + y) % 2 == 0:
                        img[y, x] = (255, 255, 255, 140)
            for k in range(8):
                a = TAU * k / 8 + 0.2
                for t in (7, 8):
                    img[int(c + math.sin(a) * t), int(c + math.cos(a) * t)] = (255, 255, 255, 200)
        else:
            for k in range(8):
                a = TAU * k / 8 + 0.2
                t = 10
                img[int(c + math.sin(a) * t), int(c + math.cos(a) * t)] = (255, 255, 255, 110)
        frames.append(img)
    return strip(frames)


def explosion():
    """Amber fireball with a white-hot core that breaks up into smoke (coloured)."""
    frames = []
    rng = np.random.default_rng(7)
    jit = rng.random(24)
    hot = [(255, 255, 255, 255), hex_rgba('#fff4d6'), AMBER[2], AMBER[1], DANGER[2], DANGER[1]]
    smoke_c = [SKY[4], SKY[3], SKY[2]]
    # smooth noise for smoke break-up
    x, y = _grid(48, 48)
    noise = np.zeros((48, 48))
    for _ in range(26):
        cx_, cy_, r_ = rng.uniform(4, 44), rng.uniform(4, 44), rng.uniform(3, 7)
        noise = np.maximum(noise, np.clip(1 - np.hypot(x - cx_, y - cy_) / r_, 0, 1))
    R_ = [6, 12, 17, 20, 20, 19, 18, 16]
    heat_ = [1.0, 1.0, 0.85, 0.6, 0.38, 0.22, 0.1, 0.0]
    for i in range(8):
        img = np.zeros((48, 48, 4), np.uint8)
        t = i / 7
        R, heat = R_[i], heat_[i]
        dx, dy = x - 24, y - 24 + 3 * t * t
        d = np.hypot(dx, dy)
        a = (np.arctan2(dy, dx) / TAU) % 1.0
        k = a * 24
        k0 = k.astype(int) % 24
        f = k - np.floor(k)
        j = jit[k0] * (1 - f) + jit[(k0 + 1) % 24] * f
        rr = R * (0.82 + 0.32 * j)
        rel = d / rr
        body = rel <= 1
        if i >= 4:
            body &= noise > (t - 0.45) * 0.9 + (rel - 0.4) * 0.4
        fire_r = heat * 0.95
        is_fire = body & (rel < fire_r)
        is_smoke = body & ~is_fire
        fi = np.clip((rel / np.maximum(fire_r, 1e-3)) * (len(hot) - 1) + (1 - heat) * 1.5, 0, len(hot) - 1).astype(int)
        for c_i, c in enumerate(hot):
            img[is_fire & (fi == c_i)] = c
        si = np.clip(((rel - fire_r) / np.maximum(1 - fire_r, 1e-3)) * 3, 0, 2).astype(int)
        for c_i, c in enumerate(smoke_c):
            img[is_smoke & (si == c_i)] = c
        # embers
        for e in range(10):
            ang = TAU * e / 10 + jit[e]
            dist = 6 + t * 24 * (0.7 + 0.5 * jit[e + 10])
            if 1 <= i <= 6 and dist < 23:
                ex, ey = int(24 + math.cos(ang) * dist), int(24 + math.sin(ang) * dist + t * t * 6)
                if 0 <= ex < 48 and 0 <= ey < 48 and img[ey, ex, 3] == 0:
                    img[ey, ex] = AMBER[2] if i < 4 else DANGER[2]
        frames.append(outline_soft(img) if i < 4 else img)
    return strip(frames)


def outline_soft(img):
    """Thin dark-red rim around the fireball for pixel-art readability."""
    o = outline_rgba(img.copy(), color=(90, 15, 30, 200))
    return o


def shield():
    frames = []
    x, y = _grid(48, 48)
    dx, dy = x - 24, y - 24
    r = np.hypot(dx, dy)
    th = np.arctan2(dy, dx)
    for i in range(6):
        ph = TAU * i / 6
        img = np.zeros((48, 48, 4), np.uint8)
        inside = r <= 21.5
        # translucent fill with a faint hex lattice
        hexv = (np.sin(dx * 0.75) + np.sin(dx * 0.375 + dy * 0.65) + np.sin(-dx * 0.375 + dy * 0.65 + ph))
        fill_a = 0.16 + 0.1 * (r / 21.5) ** 2 + 0.08 * (hexv > 2.2)
        img[inside] = np.stack([np.full(inside.sum(), CYAN[1][0]), np.full(inside.sum(), CYAN[1][1]),
                                np.full(inside.sum(), CYAN[1][2]), (fill_a[inside] * 255).astype(int)], -1)
        rim = (r <= 22.5) & (r > 20.5)
        img[rim] = (*CYAN[2][:3], 220)
        rim_in = (r <= 20.5) & (r > 19.5)
        img[rim_in] = (*CYAN[1][:3], 120)
        # rotating highlight arc on the rim + fixed top-left gloss
        hl = rim & (np.cos(th - ph) > 0.82)
        img[hl] = (255, 255, 255, 255)
        gloss = (np.hypot(dx + 8, dy + 9) < 4.2) & (np.hypot(dx + 7, dy + 8) > 2.6)
        img[gloss] = (*CYAN[3][:3], 200)
        frames.append(img)
    return strip(frames)


def teleport():
    frames = []
    for i in range(8):
        img = np.zeros((32, 32, 4), np.uint8)
        t = i / 7
        w = [1, 3, 5, 6, 5, 3, 2, 1][i]
        top = [24, 10, 2, 0, 0, 2, 8, 16][i]
        for y in range(top, 32):
            for x in range(16 - w, 16 + w):
                d = abs(x + 0.5 - 16) / max(1, w)
                if d < 0.35:
                    c = (255, 255, 255, 255)
                elif d < 0.65:
                    c = CYAN[2]
                else:
                    c = VIOLET[1] if (y + i) % 3 else VIOLET[2]
                fade = 1.0 if y > top + 3 else 0.6
                img[y, x] = (c[0], c[1], c[2], int(c[3] * fade))
        # ground flare
        if 1 <= i <= 5:
            for x in range(16 - 2 * w - 2, 16 + 2 * w + 2):
                if 0 <= x < 32:
                    img[31, x] = CYAN[2] if abs(x - 16) < w else VIOLET[1]
        # sparkles rising
        rng = np.random.default_rng(50 + i)
        for k in range(6 + 2 * (i in (2, 3, 4))):
            sx = int(16 + (rng.random() - 0.5) * 22)
            sy = int(32 - ((rng.random() * 32 + i * 5) % 32))
            if 0 <= sx < 32 and img[sy, sx, 3] == 0:
                img[sy, sx] = VIOLET[2] if k % 2 else CYAN[2]
        frames.append(img)
    return strip(frames)


def warning():
    """Red circular alert badge with a white '!' (coloured)."""
    img = np.zeros((16, 16, 4), np.uint8)
    x, y = _grid(16, 16)
    d = np.hypot(x - 8, y - 8)
    badge = d <= 6.6
    lit = (x - 8) * -0.6 + (y - 8) * -0.8
    img[badge] = DANGER[1]
    img[badge & (lit < -3.2)] = DANGER[0]
    img[badge & (lit > 3.6)] = hex_rgba('#ff8a9e')
    W_ = (255, 255, 255, 255)
    for yy in range(3, 10):
        img[yy, 7] = W_
        img[yy, 8] = W_ if yy < 8 else hex_rgba('#ffd0c0')
    img[3, 7] = img[3, 8] = W_
    for yy in (11, 12):
        img[yy, 7] = W_
        img[yy, 8] = hex_rgba('#ffd0c0')
    return outline_rgba(img, color=OUTLINE)


# --- Smooth particle textures (data/effects/effects_extra.json): white/grey, drawn SS times finer then averaged.
# An unstretched particle is drawn at a random rotation: the shapes that must stay upright (flame, wisp, heart) point
# their top toward +x and their presets use a tiny `stretch` (0.002), so they turn along their velocity.
SS = 4


def _hi(w=32, h=32):
    ys, xs = np.mgrid[0:h * SS, 0:w * SS]
    return (xs + 0.5) / SS, (ys + 0.5) / SS


def _smooth(a, v=1.0):
    """Supersampled alpha and grey (0..1) -> antialiased RGBA (the grey averaged under the alpha)."""
    a = np.clip(a, 0, 1)
    h, w = a.shape[0] // SS, a.shape[1] // SS
    am = a.reshape(h, SS, w, SS).mean((1, 3))
    g = (a * v).reshape(h, SS, w, SS).mean((1, 3)) / np.maximum(am, 1e-6)
    img = rgba_from(am)
    img[..., :3] = np.clip(g * 255 + 0.5, 0, 255).astype(np.uint8)[..., None]
    img[img[..., 3] == 0] = 0
    return img


def _sstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def _local(x, y, cx, cy, ang):
    c, s = math.cos(ang), math.sin(ang)
    return (x - cx) * c + (y - cy) * s, -(x - cx) * s + (y - cy) * c


def _lines(x, y, segs):
    """Distance to the nearest segment (x0, y0, x1, y1)."""
    out = np.full(x.shape, 1e9)
    for x0, y0, x1, y1 in segs:
        dx, dy = x1 - x0, y1 - y0
        t = np.clip(((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy), 0, 1)
        out = np.minimum(out, np.hypot(x - x0 - t * dx, y - y0 - t * dy))
    return out


def _glow_line(d, width=0.8, glow=0.4, reach=1.8):
    core = _sstep(width + 0.5, width - 0.3, d)
    return np.maximum(core, glow * np.exp(-d / reach)), 0.72 + 0.28 * core


def _facets(x, y, c, rim, greys):
    """Polygon `rim` fanned from its inner point `c`, one grey per facet -> (alpha, grey)."""
    a, v = np.zeros(x.shape), np.zeros(x.shape)
    for i, g in enumerate(greys):
        p, q = rim[i], rim[(i + 1) % len(rim)]
        s = [(b[0] - e[0]) * (y - e[1]) - (b[1] - e[1]) * (x - e[0]) for e, b in ((c, p), (p, q), (q, c))]
        m = ((s[0] >= 0) & (s[1] >= 0) & (s[2] >= 0)) | ((s[0] <= 0) & (s[1] <= 0) & (s[2] <= 0))
        a[m], v[m] = 1, g
    return a, v


def _tumble(shape):
    """4 phases of a flat shape flipping about its long axis: face, half, edge-on, back (darker)."""
    x, y = _hi()
    u, w = _local(x, y, 16, 16, -0.65)
    return strip([_smooth(*shape(u, w, k, g)) for k, g in ((1.0, 1.0), (0.6, 0.88), (0.28, 0.8), (0.6, 0.72))])


def petal():
    def shape(u, w, k, g):
        s = np.clip(u / 12.5, -1, 1)
        hw = 9.0 * k * np.sqrt(1 - s * s) * (0.3 + 0.7 * (s + 1) / 2)
        wc = w - 2.2 * (1 - k) * s * s  # curls when seen edge-on
        a = (np.abs(wc) <= hw) & (np.hypot(u - 13.5, wc / max(k, 0.3)) > 3.4)  # notched tip
        return a.astype(float), g * (0.82 + 0.18 * (s + 1) / 2 - 0.06 * np.exp(-(wc / 0.7) ** 2) * (s < 0.5))
    return _tumble(shape)


def leaf():
    def shape(u, w, k, g):
        s = np.clip(u / 11.5, -1, 1)
        hw = 6.2 * k * (1 - s * s) ** 0.85 * (1 + 0.15 * s)
        wc = w - 2.0 * (1 - k) * s * s
        blade = (np.abs(wc) <= hw) & (np.abs(u) < 11.5)
        stem = (np.abs(wc) < 0.6) & (u < -10) & (u > -14.5)
        vein = 0.4 * np.exp(-(wc / 0.55) ** 2) * (k > 0.3) * (s < 0.9)
        return (blade | stem).astype(float), np.where(stem, 0.6, g * (0.94 - vein - 0.1 * np.abs(wc) / 6.2))
    return _tumble(shape)


def snowflake():
    x, y = _hi()
    segs = []
    for k in range(6):
        a = TAU * k / 6 - TAU / 4
        c, s = math.cos(a), math.sin(a)
        segs.append((16, 16, 16 + 12.5 * c, 16 + 12.5 * s))
        for r0, ln in ((5.5, 4.2), (9.5, 3.0)):
            for side in (-1, 1):
                b = a + side * TAU / 6
                segs.append((16 + r0 * c, 16 + r0 * s, 16 + r0 * c + ln * math.cos(b), 16 + r0 * s + ln * math.sin(b)))
    a, v = _glow_line(_lines(x, y, segs), 0.75, 0.35, 1.5)
    hub = _sstep(3.0, 2.2, np.hypot(x - 16, y - 16))
    return _smooth(np.maximum(a, hub), np.maximum(v, hub))


def drop():
    """Water drop / streak: long axis along +x, bright head on the right (for `stretch`)."""
    x, y = _hi()
    hx, r = 23.0, 5.0
    t = np.clip((x - 3) / (hx - 3), 0, 1)
    hw = np.where(x < hx, r * t ** 1.6, np.sqrt(np.clip(r * r - (x - hx) ** 2, 0, None)))
    a = (np.abs(y - 16) <= hw) * np.where(x < hx, 0.25 + 0.75 * t ** 2, 1.0)
    return _smooth(a, 0.78 + 0.22 * np.exp(-((x - hx - 1.5) ** 2 + (y - 14.2) ** 2) / 3))


def bubble():
    x, y = _hi()
    r = np.hypot(x - 16, y - 16)
    rim = _sstep(1.5, 0.5, np.abs(r - 13))
    fill = (0.08 + 0.3 * _sstep(8, 13, r)) * (r < 13)
    hl = np.maximum(_sstep(2.6, 1.4, np.hypot(x - 11, y - 10.5)), 0.6 * _sstep(1.5, 0.7, np.hypot(x - 21.5, y - 21)))
    return _smooth(np.maximum.reduce([0.95 * rim, fill, hl]), 0.88 + 0.12 * hl)


def shard():
    x, y = _hi()
    rim = [(3, 29), (11, 3), (28, 5), (23, 19)]
    a, v = _facets(x, y, (15, 14), rim, (0.8, 1.0, 0.6, 0.48))
    edge = (_lines(x, y, [(11, 3, 28, 5)]) < 0.7) & (a > 0)
    return _smooth(a, np.where(edge, 1.0, v))


def feather():
    x, y = _hi()
    u, w = _local(x, y, 16, 16, -math.pi / 4)
    s = np.clip((u + 12) / 27, 0, 1)
    w = w + 3.0 * s * s - 1.5  # a gentle bend
    barb = u - np.abs(w) * 1.1
    hw = 5.4 * np.sin(np.pi * s) ** 0.5 * np.where(w > 0, 1.0, 0.75) * (1 - 0.1 * (np.cos(barb * 2.0) > 0.7))
    vane = (np.abs(w) <= hw) & (u > -12) & ~((np.abs(barb - 3.0) < 0.45) & (np.abs(w) > 1.4))  # a split in the vane
    shaft = (np.abs(w) < 0.8 - 0.45 * s) & (u > -17) & (u < 15)
    down = np.where(u < -6, 0.5, 0.95)  # fluffy near the quill
    a = np.maximum(vane * down, shaft.astype(float))
    v = np.where(shaft, 0.62, (0.78 + 0.22 * np.cos(barb * 2.0)) * (1 - 0.12 * np.abs(w) / 5.4))
    return _smooth(a, v)


def flame():
    """6 frames of a flame lick rising and thinning out, its tip toward +x."""
    x, y = _hi()

    def lick(R, cx, cy, tip, amp, ph):
        f = np.clip((x - cx) / (tip - cx), 0, 1)
        yc = cy + amp * np.sin(f * 3.0 + ph) * f
        hw = np.where(x < cx, np.sqrt(np.clip(R * R - (x - cx) ** 2, 0, None)),
                      R * (1 - f) ** 1.3 * (1 + 0.22 * np.sin(f * 9 + ph * 1.7)))
        d = np.abs(y - yc) / np.maximum(hw, 1e-3)
        return _sstep(1.0, 0.55, d) * (hw > 0), d, f
    frames = []
    for i in range(6):
        t = i / 5
        R, cx, tip = 6.5 * (1 - 0.55 * t), 9 + 7 * t, min(30.0, 24 + 6 * t)
        a, d, f = lick(R, cx, 16, tip, 1.5 + 2.5 * t, i * 1.1)
        side, _, _ = lick(R * 0.45, cx + R * 0.6, 16 + R * 0.55 * (-1) ** i, tip - 5, 2.0, i * 1.9 + 2)
        a = np.maximum(a, 0.85 * side) * (1 - 0.55 * t)
        frames.append(_smooth(a, np.clip(1.05 - 0.5 * np.minimum(d, 1.2) ** 2 - 0.25 * f, 0.5, 1)))
    return strip(frames)


def bolt():
    x, y = _hi()
    rng = np.random.default_rng(11)
    frames = []
    for i in range(4):
        n = 5 + i % 2
        xs = np.linspace(5, 27, n + 1)
        ys = np.clip(16 + rng.uniform(-6, 6, n + 1), 9, 23)
        segs = [(xs[k], ys[k], xs[k + 1], ys[k + 1]) for k in range(n)]
        if i % 2 == 0:  # a small fork
            segs.append((xs[2], ys[2], xs[2] + 5, np.clip(ys[2] + rng.choice([-6, 6]), 8, 24)))
        frames.append(_smooth(*_glow_line(_lines(x, y, segs), 0.6, 0.5, 1.4)))
    return strip(frames)


def rune():
    x, y = _hi()

    def ring_d(cx, cy, r):
        return np.abs(np.hypot(x - cx, y - cy) - r)
    glyphs = [
        _lines(x, y, [(16, 6, 16, 26), (16, 15, 10, 8), (16, 15, 22, 8)]),
        _lines(x, y, [(16, 6, 22, 12), (22, 12, 11, 26), (16, 6, 10, 12), (10, 12, 21, 26)]),
        np.minimum(ring_d(16, 16, 7.5), _lines(x, y, [(16, 6, 16, 26)])),
        np.minimum(_lines(x, y, [(16, 7, 25, 24), (25, 24, 7, 24), (7, 24, 16, 7)]), ring_d(16, 18.5, 2.3)),
    ]
    return strip([_smooth(*_glow_line(d, 0.75, 0.4, 1.6)) for d in glyphs])


def heart():
    """A heart, its lobes toward +x."""
    x, y = _hi()
    X, Y = (y - 16) / 11.5, (x - 14.5) / 11.5
    a = ((X * X + Y * Y - 1) ** 3 - X * X * Y ** 3 <= 0).astype(float)
    glint = np.exp(-(np.hypot(X + 0.45, Y - 0.55) / 0.16) ** 2)
    return _smooth(a, np.clip(0.98 - 0.35 * (X * X + (Y - 0.25) ** 2) + 0.3 * glint, 0.62, 1))


def gear():
    x, y = _hi()
    dx, dy = x - 16, y - 16
    r = np.hypot(dx, dy)
    tooth = np.clip(1.8 * np.cos(8 * np.arctan2(dy, dx)) + 0.6, 0, 1)
    body = ((r <= 10.5 + 3.8 * tooth) & (r >= 4.2)).astype(float)
    lit = -(dx + dy) / np.maximum(r, 1e-3) / math.sqrt(2)  # +1 toward the top left
    v = 0.74 + 0.2 * lit - 0.22 * (np.abs(r - 7.8) < 0.6) - 0.3 * lit * (r < 5.2)  # groove, hole's lit rim
    return _smooth(body, v)


def star4():
    x, y = _hi()
    dx, dy = np.abs(x - 16), np.abs(y - 16)

    def ray(along, across, ln, w):
        return np.exp(-(across / w) ** 2) * np.clip(1 - along / ln, 0, 1) ** 2
    a = np.maximum.reduce([ray(dx, dy, 15, 0.9), ray(dy, dx, 15, 0.9), 0.45 * ray((dx + dy) / 1.414, np.abs(dx - dy) / 1.414, 7, 0.8),
                           np.exp(-(np.hypot(dx, dy) / 3.2) ** 2)])
    return _smooth(np.clip(a * 1.2, 0, 1))


def puff():
    """A cloud puff appearing, swelling and thinning out: soft discs, each lit from the top left."""
    x, y = _hi()
    blobs = [(16, 15, 0.9), (9.5, 20, 0.7), (22.5, 20, 0.72), (16, 19, 1.0), (12, 14, 0.75), (20, 13.5, 0.8), (16, 10, 0.6)]
    frames = []
    for i, k in enumerate((0.9, 1.0, 1.0, 0.8, 0.5, 0.25)):
        t = i / 5
        s = 0.45 + 0.55 * min(1.0, t * 1.6)
        a, v = np.zeros(x.shape), np.ones(x.shape)
        for bx, by, br in blobs:
            dx, dy = x - 16 - (bx - 16) * s, y - 16 - (by - 16) * s + 1.5 * t
            r = br * 6.0 * s
            m = _sstep(1.0, 0.7 - 0.4 * t, np.hypot(dx, dy) / r)
            v = np.where(m > 0.5, 0.76 + 0.24 * np.clip(0.5 - (dx + dy) / (2.2 * r), 0, 1), v)
            a = np.maximum(a, m)
        frames.append(_smooth(a * k, v))
    return strip(frames)


def shockwave():
    x, y = _hi(64, 64)
    r = np.hypot(x - 32, y - 32)
    a = np.where(r <= 29.5, np.clip((r - 12) / 17.5, 0, 1) ** 2.2, _sstep(31.5, 29.5, r))
    return _smooth(a, 0.8 + 0.2 * (r > 27))


def streak():
    x, y = _hi()
    u = np.clip((x - 2) / 28, 0, 1)
    return _smooth(np.clip(1.3 * np.exp(-((y - 16) / 2.4) ** 2), 0, 1) * np.sin(np.pi * u) ** 0.7)


def debris():
    x, y = _hi()
    rim = [(4, 15), (9, 6), (18, 4), (26, 9), (28, 18), (22, 26), (12, 27), (6, 22)]
    c = (17.0, 17.5)
    greys = []
    for i in range(len(rim)):
        mx, my = (rim[i][0] + rim[(i + 1) % len(rim)][0]) / 2, (rim[i][1] + rim[(i + 1) % len(rim)][1]) / 2
        greys.append(0.62 + 0.33 * math.cos(math.atan2(my - c[1], mx - c[0]) + 3 * math.pi / 4))  # lit from the top left
    return _smooth(*_facets(x, y, c, rim, greys))


def wisp():
    """4 frames of a flickering soul flame, its tip toward +x."""
    x, y = _hi()
    frames = []
    for i in range(4):
        ph = TAU * i / 4
        f = np.clip((x - 11) / (18 + 1.5 * math.sin(ph)), 0, 1)
        yc = 16 + 2.2 * np.sin(f * 4.2 + ph) * f
        hw = np.where(x < 11, np.sqrt(np.clip(36 - (x - 11) ** 2, 0, None)), 6 * (1 - f) ** (0.9 + 0.3 * math.sin(ph)))
        d = np.abs(y - yc) / np.maximum(hw, 1e-3)
        core = np.exp(-np.hypot(x - 11.5, y - 16) ** 2 / 6)
        a = np.maximum(0.88 * _sstep(1.0, 0.55, d) * (hw > 0), 0.3 * np.exp(-np.hypot(x - 12, y - 16) / 4))
        frames.append(_smooth(np.maximum(a, core), np.clip(0.68 + 0.32 * np.maximum(core, 1 - d), 0, 1)))
    return strip(frames)


def confetti():
    x, y = _hi()
    u, w = _local(x, y, 16, 16, 0.35)
    frames = []
    for k, g in ((1.0, 1.0), (0.55, 0.86), (0.22, 0.75), (0.55, 0.68)):
        m = (np.abs(u) <= 11.5) & (np.abs(w) <= 6.5 * k + 0.4)
        frames.append(_smooth(m.astype(float), g * (0.9 + 0.1 * u / 11.5)))
    return strip(frames)


def build():
    out = {
        "glow.png": glow(), "particle.png": particle(), "spark.png": spark(), "star.png": star(),
        "ring.png": ring(), "smoke.png": smoke(), "dust.png": dust(), "slash.png": slash(), "hit.png": hit(),
        "explosion.png": explosion(), "shield.png": shield(), "teleport.png": teleport(), "warning.png": warning(),
        "petal.png": petal(), "leaf.png": leaf(), "snowflake.png": snowflake(), "drop.png": drop(),
        "bubble.png": bubble(), "shard.png": shard(), "feather.png": feather(), "flame.png": flame(), "bolt.png": bolt(),
        "rune.png": rune(), "heart.png": heart(), "gear.png": gear(), "star4.png": star4(), "puff.png": puff(),
        "shockwave.png": shockwave(), "streak.png": streak(), "debris.png": debris(), "wisp.png": wisp(),
        "confetti.png": confetti(),
    }
    for name, img in out.items():
        save_png(img, "textures/fx/" + name)
    return out
