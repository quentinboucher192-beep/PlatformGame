#!/usr/bin/env python3
"""The line icons of ADMINISTRATION (ui/widgets/LineIcons.cpp): its side panel's entries, its dashboard's cards, its
« Aller à… » search. They were strokes drawn by the renderer; they are these frames now (CLAUDE.md « Graphismes »).

* ui/line_icons.png: 64x64 frames in one row, in the order of lineicon::ids() (frame i at x = 64 i). WHITE (tinted by
  the game with the icon's colour): luminance in the colour (the strokes lit from above, a fine darker edge), coverage
  in the alpha; drawn with linear filtering. The strokes are those of the old drawing: points in a 0..1 square, the pen
  8.5 % of its side, round ends and joints. After them, filled icons: play, pause, step_back, step_forward (the
  players of the hit parts' stage) and music, sound (the assets' preview).

Deterministic. Run from the repository root:
    python3 tools/assetgen/line_icons.py                    # writes assets/ui/line_icons.png
    python3 tools/assetgen/line_icons.py --check            # the file on disk is this output
    python3 tools/assetgen/line_icons.py --scale 4 --out D  # the x4 sheet (256x256 frames) into D, for the site
"""
import argparse
import io
import math
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
PNG_REL = "ui/line_icons.png"
F = 64
SS = 4
PEN = 0.085  # the stroke, of the square's side
PI = math.pi

IDS = ["dashboard", "players", "clans", "gifts", "campaign", "enemies", "creations", "assets", "films", "calendar", "raids",
       "log", "backups", "reports", "tas", "shield", "search", "chevron_left", "chevron_right", "close", "site",
       "play", "pause", "step_back", "step_forward", "music", "sound"]


class Pen:
    """The strokes of one icon, as a distance field over the frame (0..1 coordinates, y down)."""

    def __init__(self, k):
        n = F * k * SS
        c = (np.arange(n) + 0.5) / n
        self.y, self.x = np.meshgrid(c, c, indexing="ij")
        self.d = np.full_like(self.x, 1e9)
        self.k = k
        self.n = n
        self.t = max(1.2 / F, PEN)  # as the game: never under 1.2 px of 64

    def _add(self, d):
        self.d = np.minimum(self.d, d)

    def seg(self, x0, y0, x1, y1, r=None):
        r = self.t * 0.5 if r is None else r
        px, py = self.x - x0, self.y - y0
        dx, dy = x1 - x0, y1 - y0
        h = np.clip((px * dx + py * dy) / max(dx * dx + dy * dy, 1e-12), 0.0, 1.0)
        self._add(np.hypot(px - dx * h, py - dy * h) - r)

    def line(self, x0, y0, x1, y1):
        self.seg(x0, y0, x1, y1)

    def poly(self, pts, closed):
        for a, b in zip(pts, pts[1:]):
            self.seg(a[0], a[1], b[0], b[1])
        if closed and len(pts) > 2:
            self.seg(pts[-1][0], pts[-1][1], pts[0][0], pts[0][1])

    def ring(self, x, y, rad):
        self._add(np.abs(np.hypot(self.x - x, self.y - y) - rad) - self.t * 0.5)

    def dot(self, x, y, rad):
        self._add(np.hypot(self.x - x, self.y - y) - rad)

    def _rrect(self, x, y, w, h, rad):
        cx, cy = x + w / 2, y + h / 2
        hx, hy = w / 2 - rad, h / 2 - rad
        qx, qy = np.abs(self.x - cx) - hx, np.abs(self.y - cy) - hy
        return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - rad

    def solid(self, pts):
        """A filled convex polygon (its points in either order)."""
        cx = sum(q[0] for q in pts) / len(pts)
        cy = sum(q[1] for q in pts) / len(pts)
        d = np.full_like(self.x, -1e9)
        for i in range(len(pts)):
            ax, ay = pts[i]
            bx, by = pts[(i + 1) % len(pts)]
            nx, ny = by - ay, -(bx - ax)
            ln = math.hypot(nx, ny)
            nx, ny = nx / ln, ny / ln
            if (cx - ax) * nx + (cy - ay) * ny > 0:
                nx, ny = -nx, -ny
            d = np.maximum(d, (self.x - ax) * nx + (self.y - ay) * ny)
        self._add(d)

    def rect(self, x0, y0, x1, y1):
        self.solid([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])

    def box(self, x, y, w, h, rad):
        self._add(np.abs(self._rrect(x, y, w, h, rad)) - self.t * 0.5)

    def fill(self, x, y, w, h, rad):
        self._add(self._rrect(x, y, w, h, rad))

    def arc(self, x, y, rad, a0, a1, n=48):
        pts = [(x + rad * math.cos(a0 + (a1 - a0) * i / n), y + rad * math.sin(a0 + (a1 - a0) * i / n)) for i in range(n + 1)]
        self.poly(pts, False)

    def ellipse(self, x, y, rx, ry, a0=0.0, a1=2 * PI, n=48):
        pts = [(x + rx * math.cos(a0 + (a1 - a0) * i / n), y + ry * math.sin(a0 + (a1 - a0) * i / n)) for i in range(n + 1)]
        self.poly(pts, False)

    def triangle(self, a, b, c):
        d = np.full_like(self.x, -1e9)
        cx, cy = (a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3
        for p, q in ((a, b), (b, c), (c, a)):
            nx, ny = q[1] - p[1], -(q[0] - p[0])
            ln = math.hypot(nx, ny)
            nx, ny = nx / ln, ny / ln
            if (cx - p[0]) * nx + (cy - p[1]) * ny > 0:
                nx, ny = -nx, -ny
            d = np.maximum(d, (self.x - p[0]) * nx + (self.y - p[1]) * ny)
        self._add(d)


def draw(pen, ident):
    """The strokes of `ident`, as ui/widgets/LineIcons.cpp drew them."""
    p = pen
    if ident == "dashboard":
        p.box(0.10, 0.10, 0.34, 0.34, 0.06)
        p.fill(0.56, 0.10, 0.34, 0.34, 0.06)
        p.box(0.10, 0.56, 0.34, 0.34, 0.06)
        p.box(0.56, 0.56, 0.34, 0.34, 0.06)
    elif ident == "players":
        p.ring(0.50, 0.32, 0.17)
        p.arc(0.50, 0.98, 0.36, PI * 1.08, PI * 1.92)
        p.line(0.16, 0.86, 0.84, 0.86)
    elif ident == "clans":
        p.line(0.22, 0.08, 0.22, 0.94)
        p.poly([(0.22, 0.12), (0.84, 0.12), (0.70, 0.31), (0.84, 0.50), (0.22, 0.50)], False)
    elif ident == "gifts":
        p.box(0.14, 0.42, 0.72, 0.48, 0.04)
        p.box(0.08, 0.28, 0.84, 0.16, 0.03)
        p.line(0.50, 0.28, 0.50, 0.90)
        p.ellipse(0.38, 0.19, 0.11, 0.08)
        p.ellipse(0.62, 0.19, 0.11, 0.08)
    elif ident == "campaign":
        p.ring(0.50, 0.50, 0.24)
        p.ellipse(0.50, 0.50, 0.44, 0.14, PI * 0.05, PI * 0.95)
        p.line(0.08, 0.47, 0.24, 0.44)
        p.line(0.92, 0.47, 0.76, 0.44)
    elif ident == "enemies":
        p.ring(0.50, 0.56, 0.30)
        p.poly([(0.27, 0.36), (0.16, 0.10), (0.40, 0.28)], False)
        p.poly([(0.73, 0.36), (0.84, 0.10), (0.60, 0.28)], False)
        p.dot(0.39, 0.54, 0.06)
        p.dot(0.61, 0.54, 0.06)
        p.line(0.40, 0.71, 0.60, 0.71)
    elif ident == "creations":
        p.arc(0.50, 0.52, 0.38, PI * 0.22, PI * 1.92)
        p.poly([(0.87, 0.43), (0.68, 0.53), (0.79, 0.76)], False)
        p.dot(0.34, 0.38, 0.07)
        p.dot(0.52, 0.30, 0.07)
        p.dot(0.34, 0.62, 0.07)
    elif ident == "assets":
        p.poly([(0.08, 0.24), (0.38, 0.24), (0.46, 0.34), (0.92, 0.34), (0.92, 0.84), (0.08, 0.84)], True)
        p.line(0.08, 0.44, 0.92, 0.44)
    elif ident == "site":
        p.box(0.08, 0.16, 0.84, 0.68, 0.08)
        p.line(0.08, 0.34, 0.92, 0.34)
        p.dot(0.19, 0.25, 0.035)
        p.dot(0.29, 0.25, 0.035)
        p.line(0.38, 0.72, 0.64, 0.46)
        p.poly([(0.46, 0.46), (0.64, 0.46), (0.64, 0.64)], False)
    elif ident == "films":
        p.box(0.08, 0.20, 0.84, 0.60, 0.08)
        p.triangle((0.42, 0.36), (0.42, 0.64), (0.66, 0.50))
        for x in (0.18, 0.82):
            for y in (0.31, 0.50, 0.69):
                p.dot(x, y, 0.035)
    elif ident == "calendar":
        p.box(0.10, 0.18, 0.80, 0.72, 0.06)
        p.line(0.10, 0.38, 0.90, 0.38)
        p.line(0.32, 0.08, 0.32, 0.26)
        p.line(0.68, 0.08, 0.68, 0.26)
        for x in (0.30, 0.50, 0.70):
            for y in (0.55, 0.74):
                p.dot(x, y, 0.045)
    elif ident == "raids":
        p.line(0.16, 0.16, 0.78, 0.78)
        p.line(0.84, 0.16, 0.22, 0.78)
        p.line(0.58, 0.80, 0.80, 0.58)
        p.line(0.42, 0.80, 0.20, 0.58)
        p.dot(0.86, 0.86, 0.05)
        p.dot(0.14, 0.86, 0.05)
    elif ident == "log":
        p.box(0.16, 0.08, 0.68, 0.84, 0.06)
        p.line(0.30, 0.30, 0.70, 0.30)
        p.line(0.30, 0.50, 0.70, 0.50)
        p.line(0.30, 0.70, 0.56, 0.70)
    elif ident == "backups":
        p.ellipse(0.50, 0.22, 0.34, 0.10)
        p.ellipse(0.50, 0.50, 0.34, 0.10, 0.0, PI)
        p.ellipse(0.50, 0.78, 0.34, 0.10, 0.0, PI)
        p.line(0.16, 0.22, 0.16, 0.78)
        p.line(0.84, 0.22, 0.84, 0.78)
    elif ident == "reports":
        p.line(0.10, 0.88, 0.90, 0.88)
        p.fill(0.18, 0.52, 0.14, 0.30, 0.02)
        p.fill(0.43, 0.26, 0.14, 0.56, 0.02)
        p.fill(0.68, 0.40, 0.14, 0.42, 0.02)
    elif ident == "tas":
        p.box(0.24, 0.24, 0.52, 0.52, 0.06)
        p.fill(0.38, 0.38, 0.24, 0.24, 0.03)
        for k in (0.36, 0.50, 0.64):
            p.line(k, 0.08, k, 0.22)
            p.line(k, 0.78, k, 0.92)
            p.line(0.08, k, 0.22, k)
            p.line(0.78, k, 0.92, k)
    elif ident == "shield":
        p.poly([(0.50, 0.08), (0.86, 0.22), (0.80, 0.62), (0.50, 0.92), (0.20, 0.62), (0.14, 0.22)], True)
        p.poly([(0.34, 0.50), (0.46, 0.62), (0.68, 0.38)], False)
    elif ident == "search":
        p.ring(0.42, 0.42, 0.26)
        p.line(0.62, 0.62, 0.88, 0.88)
    elif ident == "chevron_left":
        p.poly([(0.62, 0.20), (0.32, 0.50), (0.62, 0.80)], False)
    elif ident == "chevron_right":
        p.poly([(0.38, 0.20), (0.68, 0.50), (0.38, 0.80)], False)
    elif ident == "close":
        p.line(0.24, 0.24, 0.76, 0.76)
        p.line(0.76, 0.24, 0.24, 0.76)
    # Filled ones (the players of the sheets and of the assets' preview): drawn into a square twice the height of the
    # game's old drawing, centred, so 0.5 is its centre and 0.25 / 0.75 its top and bottom.
    elif ident == "play":
        p.solid([(0.31, 0.25), (0.75, 0.50), (0.31, 0.75)])
    elif ident == "pause":
        p.rect(0.29, 0.25, 0.45, 0.75)
        p.rect(0.55, 0.25, 0.71, 0.75)
    elif ident == "step_forward":
        p.solid([(0.29, 0.25), (0.65, 0.50), (0.29, 0.75)])
        p.rect(0.65, 0.25, 0.76, 0.75)
    elif ident == "step_back":
        p.solid([(0.71, 0.25), (0.35, 0.50), (0.71, 0.75)])
        p.rect(0.24, 0.25, 0.35, 0.75)
    # The note and the speaker of the assets' preview, in their square (the old drawing's size, its centre 0.5).
    elif ident == "music":
        p.dot(0.28, 0.82, 0.18)
        p.rect(0.42, 0.08, 0.48, 0.82)
        p.rect(0.42, 0.08, 0.78, 0.15)
    elif ident == "sound":
        p.rect(0.04, 0.36, 0.24, 0.64)
        p.solid([(0.22, 0.36), (0.48, 0.12), (0.48, 0.88), (0.22, 0.64)])
        p.arc(0.48, 0.50, 0.30, -0.7, 0.7)
        p.arc(0.48, 0.50, 0.44, -0.7, 0.7)


def render(k):
    m = F * k
    out = np.zeros((m, m * len(IDS), 4), dtype=np.uint8)
    for i, ident in enumerate(IDS):
        pen = Pen(k)
        draw(pen, ident)
        a = (pen.d < 0).astype(np.float64)
        # lit from above, a fine darker edge (the strokes read as engraved metal when tinted)
        edge = np.clip(1.0 + pen.d / (pen.t * 0.35), 0.0, 1.0)
        lum = (1.0 - 0.16 * pen.y) * (1.0 - 0.18 * edge)
        al = a.reshape(m, SS, m, SS).mean(axis=(1, 3))
        lm = (lum * a).reshape(m, SS, m, SS).mean(axis=(1, 3)) / np.maximum(al, 1e-6)
        lm = np.where(al > 1e-6, lm, 1.0)
        v = np.clip(np.round(lm * 255), 0, 255).astype(np.uint8)
        x0 = i * m
        for ch in range(3):
            out[:, x0:x0 + m, ch] = v
        out[:, x0:x0 + m, 3] = np.clip(np.round(al * 255), 0, 255).astype(np.uint8)
    return Image.fromarray(out, "RGBA")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=1)
    ap.add_argument("--out")
    a = ap.parse_args()
    path = os.path.join(ROOT, "assets", PNG_REL)
    if a.scale != 1 or a.out:
        if not a.out:
            ap.error("--scale needs --out")
        os.makedirs(a.out, exist_ok=True)
        render(a.scale).save(os.path.join(a.out, "line_icons.png"))
        return 0
    img = render(1)
    if a.check:
        ok = os.path.exists(path) and np.array_equal(np.asarray(Image.open(path).convert("RGBA")), np.asarray(img))
        print("line_icons: à jour" if ok else "line_icons: PAS à jour (relancer tools/assetgen/line_icons.py)")
        return 0 if ok else 1
    b = io.BytesIO()
    img.save(b, "PNG", optimize=True)
    with open(path, "wb") as f:
        f.write(b.getvalue())
    print("écrit", PNG_REL)
    return 0


if __name__ == "__main__":
    sys.exit(main())
