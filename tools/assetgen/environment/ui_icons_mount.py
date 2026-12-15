"""2.157: icons of a ridden creature (ui/icons_mount.png 224x32), in the badge style of the power icons
(ui_icons.py): its attacks by kind, then its way of moving. The cells (game/gameplay/Hud.cpp, kMountIcon*):
  0 bite (Morsure)  1 charge  2 stomp (Piétinement)  3 breath (Souffle)  4 flight (Vol)  5 climb (Escalade)  6 swim (Nage)
Run alone: python3 tools/assetgen/environment/ui_icons_mount.py (writes only this sheet);
`--scale 4 --out DIR`: the same icons 4 times finer under DIR (the ×4 version, docs/ASSET_SPEC.md § 22: smooth edges and
bands of light instead of dithering)."""
import argparse
import os

import numpy as np

from helpers import col, hex_arr, new, poly_mask, put, save_png, shade_mask, thick_path_mask
from ui_icons import O, badge, glow_halo, grid, paint_symbol

ROSE = ["#7a1a3a", "#e83a6a", "#ff9ab4", "#fff0f4"]
BONE = ["#8a8070", "#d8d0bc", "#f4eedc", "#ffffff"]
AMBER = ["#8a4a0a", "#f0a020", "#ffd27a", "#fff4d8"]
EARTH = ["#5a3a1a", "#b07a3a", "#e0b070", "#fff0d0"]
EMBER = ["#9a3a12", "#ff7a2a", "#ffb47a", "#fff0dc"]
SKY = ["#1a4a8a", "#4aa0f0", "#a8dcff", "#f0faff"]
LEAF = ["#1a5a2a", "#3ac060", "#9af0a8", "#effff0"]
SEA = ["#0a3a6a", "#2a80d0", "#7ac8ff", "#e8f8ff"]
STEEL = ["#4a5a7a", "#8ca0c8", "#c8d6f0", "#f4f8ff"]


class G:
    """The pixels an icon is drawn on: the game's 32 x 32 (R = 1: the helpers of ui_icons.py, unchanged), or R samples a
    pixel for the ×K version (shapes in the same pixel coordinates, smooth shading, then reduced by SS)."""

    def __init__(self, k=1, ss=1):
        self.k, self.ss, self.R = k, ss, k * ss
        self.n = 32 * self.R

    def grid(self):
        if self.R == 1:
            return grid(32)
        yy, xx = np.mgrid[0:self.n, 0:self.n]
        return (xx + 0.5) / self.R, (yy + 0.5) / self.R

    def zeros(self):
        return np.zeros((self.n, self.n), bool)

    def poly(self, pts):
        if self.R == 1:
            return poly_mask(32, 32, pts)
        x, y = self.grid()
        inside = self.zeros()
        for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
            if y0 != y1:
                inside ^= ((y0 > y) != (y1 > y)) & (x < x0 + (y - y0) * (x1 - x0) / (y1 - y0))
        return inside

    def thick(self, pts, r):
        if self.R == 1:
            return thick_path_mask(32, 32, pts, r)
        x, y = self.grid()
        m = self.zeros()
        for px, py in pts:
            m |= (x - px) ** 2 + (y - py) ** 2 <= r * r
        return m

    def rect(self, x0, y0, x1, y1):
        m = self.zeros()
        m[y0 * self.R:y1 * self.R, x0 * self.R:x1 * self.R] = True
        return m

    def put(self, img, x, y, c):
        """One pixel of colour (a dot of the same size on the ×K version)."""
        if self.R == 1:
            return put(img, x, y, c)
        gx, gy = self.grid()
        img[(gx - int(x) - 0.5) ** 2 + (gy - int(y) - 0.5) ** 2 <= 0.36] = col(c)

    def badge(self, accent_dark, accent):
        if self.R == 1:
            return badge(accent_dark, accent)
        img = new(self.n, self.n)
        x, y = self.grid()
        d = np.hypot(x - 16, y - 16)
        diag = (x - 16) + (y - 16)
        fill = d <= 12.6
        t = np.clip(0.5 - diag / 40.0, 0, 1)
        stops = hex_arr(["#0b0f1e", "#0f1528", "#141d38", "#1a2747"])
        body = np.stack([np.interp(t, np.linspace(0, 1, 4), stops[:, i]) for i in range(3)], -1)
        img[fill, :3] = np.round(body[fill])
        img[fill, 3] = 255
        img[(d > 12.6) & (d <= 13.6)] = col("#0b0f1e")
        rim = (d > 13.6) & (d <= 15.0)
        img[rim] = col(accent_dark)
        img[rim & (diag < -6)] = col(accent)
        img[rim & (diag > 12)] = col("#1a2747")
        img[(d > 15.0) & (d <= 15.9)] = col(O)
        return img

    def halo(self, img, sym, c):
        if self.R == 1:
            return glow_halo(img, sym, c)
        h = self.zeros()
        R = self.R
        for dy in range(-R, R + 1):
            for dx in range(-R, R + 1):
                if dx * dx + dy * dy <= R * R:
                    h |= np.roll(np.roll(sym, dy, 0), dx, 1)
        x, y = self.grid()
        img[h & ~sym & (np.hypot(x - 16, y - 16) <= 12.6)] = col(c)

    def paint(self, img, m, ramp, light=(-1.0, -0.8)):
        if self.R == 1:
            return paint_symbol(img, m, ramp, light)
        lay = shade_mask(m, ramp, sigma=1.0 * self.R, ambient=0.62, contrast=0.9, light=light, dither_strength=0.0)
        img[m] = lay[m]

    def done(self, img):
        """The ×K picture: each SS x SS block of samples averaged (anti-aliased edges)."""
        if self.ss == 1:
            return img
        n, s = 32 * self.k, self.ss
        f = img.astype(np.float32).reshape(n, s, n, s, 4)
        a = f[..., 3].sum((1, 3))
        out = np.zeros((n, n, 4), np.uint8)
        out[..., :3] = np.clip((f[..., :3] * f[..., 3:4]).sum((1, 3)) / np.maximum(a, 1e-6)[..., None] + 0.5, 0, 255)
        out[..., 3] = np.clip(a / (s * s) + 0.5, 0, 255)
        return out


def _poly(pts, step=0.4):
    out = []
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        n = max(1, int(np.hypot(x1 - x0, y1 - y0) / step))
        for i in range(n):
            t = i / n
            out.append((x0 + (x1 - x0) * t, y0 + (y1 - y0) * t))
    out.append(pts[-1])
    return out


def _inside(g, m):
    x, y = g.grid()
    return m & (np.hypot(x - 16, y - 16) <= 12.4)


def icon_bite(g):
    img = g.badge("#4a0a1e", "#ff4a7a")
    upper = g.poly([(7, 9), (25, 9), (24, 13), (8, 13)])
    lower = g.poly([(8, 19), (24, 19), (25, 23), (7, 23)])
    fangs = g.zeros()
    for cx in (10, 14, 18, 22):
        fangs |= g.poly([(cx - 1.6, 13), (cx + 1.6, 13), (cx, 17.2)])
        fangs |= g.poly([(cx - 1.6 + 2, 19), (cx + 1.6 + 2, 19), (cx + 2, 15.4)])
    sym = _inside(g, upper | lower | fangs)
    g.halo(img, sym, "#2a0614")
    g.paint(img, _inside(g, upper | lower), ROSE)
    g.paint(img, _inside(g, fangs), BONE)
    return img


def icon_charge(g):
    img = g.badge("#4a2a04", "#ffb020")
    head = g.poly([(12, 11), (19, 11), (23, 16), (19, 21), (12, 21)])
    horn = g.poly([(19, 12), (26, 9.5), (22, 15)])
    trail = g.zeros()
    for (x0, x1, yy) in [(5, 10, 12), (4, 10, 16), (5, 10, 20)]:
        trail |= g.rect(x0, yy, x1, yy + 1)
    sym = _inside(g, head | horn | trail)
    g.halo(img, sym, "#2a1802")
    g.paint(img, _inside(g, head), AMBER)
    g.paint(img, _inside(g, horn), BONE)
    for (x0, x1, yy) in [(5, 10, 12), (4, 10, 16), (5, 10, 20)]:
        if g.R == 1:
            for x in range(x0, x1):
                put(img, x, yy, AMBER[2] if x > x0 + 1 else AMBER[1])
        else:  # the same streak, its two colours, rounded at its tail
            img[g.thick([(x0 + 0.5, yy + 0.5), (x0 + 1.5, yy + 0.5)], 0.5)] = col(AMBER[1])
            img[g.rect(x0 + 2, yy, x1, yy + 1)] = col(AMBER[2])
    g.put(img, 15, 14, AMBER[3])
    return img


def icon_stomp(g):
    img = g.badge("#3a2410", "#d0903a")
    x, y = g.grid()
    pad = np.hypot((x - 16) / 5.2, (y - 15) / 4.2) <= 1.0
    claws = g.zeros()
    for (cx, tip) in [(10.5, (9, 8)), (16, (16, 6)), (21.5, (23, 8))]:
        claws |= g.thick(_poly([(cx, 13), tip]), 1.3)
    ground = g.rect(7, 22, 26, 24)
    cracks = g.thick(_poly([(10, 22), (8, 26)]), 0.6) | g.thick(_poly([(22, 22), (24, 26)]), 0.6)
    sym = _inside(g, pad | claws | ground | cracks)
    g.halo(img, sym, "#22140a")
    g.paint(img, _inside(g, pad), EARTH)
    g.paint(img, _inside(g, claws), BONE)
    g.paint(img, _inside(g, ground | cracks), EARTH)
    for (px, py) in [(12, 19), (16, 20), (20, 19)]:
        g.put(img, px, py, EARTH[3])
    return img


def icon_breath(g):
    img = g.badge("#4a1a06", "#ff7a2a")
    x, y = g.grid()
    t = np.clip((x - 7) / 19.0, 0, 1)
    cone = (x >= 7) & (x <= 26) & (np.abs(y - 16 + 1.5 * np.sin(x * 0.9)) <= 1.2 + 6.0 * t)
    core = (x >= 8) & (x <= 22) & (np.abs(y - 16 + 1.2 * np.sin(x * 0.9)) <= 0.6 + 2.8 * t)
    sym = _inside(g, cone)
    g.halo(img, sym, "#2a0e04")
    g.paint(img, _inside(g, cone & ~core), EMBER)
    g.paint(img, _inside(g, core), ["#ffb47a", "#ffd2a0", "#fff0dc", "#ffffff"])
    for (px, py) in [(24, 9), (25, 22), (21, 7)]:
        g.put(img, px, py, EMBER[2])
    return img


def icon_flight(g):
    img = g.badge("#0e2a5a", "#5ab0ff")
    wing = g.poly([(8, 20), (13, 10), (19, 7), (26, 8), (22, 11), (25, 13), (20, 15), (23, 18), (16, 19)])
    sym = _inside(g, wing)
    g.halo(img, sym, "#081a3a")
    g.paint(img, _inside(g, wing), SKY)
    if g.R == 1:
        for (px, py) in _poly([(10, 18), (18, 9)], 1.0):
            put(img, int(px), int(py), SKY[0])
    else:  # the rib of the wing: the same stroke, one pixel wide
        img[g.thick(_poly([(10.5, 18.5), (18.5, 9.5)], 0.25), 0.5)] = col(SKY[0])
    up = [(16, 26), (14, 24), (18, 24), (16, 23)]
    for (px, py) in up:
        g.put(img, px, py, SKY[3])
    return img


def icon_climb(g):
    img = g.badge("#0e3a1a", "#4ad070")
    wall = g.rect(6, 5, 10, 28)
    marks = g.zeros()
    for dy in (0, 4, 8):
        marks |= g.thick(_poly([(13, 19 + dy - 4), (17, 14 + dy - 4)]), 0.8)
    arrow = g.poly([(22, 7), (26.5, 13), (23.8, 13), (23.8, 24), (20.2, 24), (20.2, 13), (17.5, 13)])
    sym = _inside(g, wall | marks | arrow)
    g.halo(img, sym, "#082a12")
    g.paint(img, _inside(g, wall), STEEL)
    g.paint(img, _inside(g, marks), BONE)
    g.paint(img, _inside(g, arrow), LEAF)
    return img


def icon_swim(g):
    img = g.badge("#062a4a", "#3a9af0")
    x, y = g.grid()
    fin = g.poly([(11, 17), (17, 7), (22, 17)])
    waves = g.zeros()
    for base in (18.5, 23.0):
        waves |= np.abs(y - base - 1.4 * np.sin(x * 0.75)) <= 1.0
    sym = _inside(g, fin | waves)
    g.halo(img, sym, "#041a30")
    g.paint(img, _inside(g, fin & ~waves), SKY)
    g.paint(img, _inside(g, waves), SEA)
    return img


ICONS = [icon_bite, icon_charge, icon_stomp, icon_breath, icon_flight, icon_climb, icon_swim]


def generate(k=1, out=None, ss=2):
    """The sheet; `k` > 1: its ×K version under `out` (never in assets/)."""
    g = G(k, ss if k > 1 else 1)
    n = 32 * k
    sheet = new(n * len(ICONS), n)
    for i, fn in enumerate(ICONS):
        sheet[:, i * n:(i + 1) * n] = g.done(fn(g))
    if k == 1:
        return [save_png(sheet, "ui/icons_mount.png")]
    from PIL import Image
    path = os.path.join(out, "ui/icons_mount.png")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    Image.fromarray(sheet, "RGBA").save(path, optimize=True)
    return [path]


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out")
    a = ap.parse_args()
    assert a.scale == 1 or a.out, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    print(generate(a.scale, a.out))
