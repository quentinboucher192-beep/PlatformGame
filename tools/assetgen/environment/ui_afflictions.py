"""Simulation 57 (« des boss plus durs »): the icons of what a blow leaves on Nova, under her hearts (game/gameplay/Hud.cpp,
drawAfflictions) and in « Ce qui vous touche » (ui/screens/StatisticsScene.cpp). ui/afflictions.png, 256 x 16: four effects
of four frames each, cell = effect * 4 + frame:
  0-3 poison (a green drop, its bubbles rising)   4-7 brûlure (a flame that flickers)
  8-11 ralentissement (a blue snowflake turning)  12-15 paralysie (a yellow spark that flashes)
Run alone: python3 tools/assetgen/environment/ui_afflictions.py (writes only this sheet);
`--scale 4 --out DIR`: the same icons 4 times finer under DIR (the ×4 version, docs/ASSET_SPEC.md § 22)."""
import argparse
import math
import os

from PIL import Image, ImageDraw

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
CELL, FRAMES = 16, 4
SS = 8  # supersampling of a cell before it is reduced

GREEN = [(20, 70, 30), (60, 190, 80), (150, 250, 130), (235, 255, 220)]
FIRE = [(120, 30, 10), (240, 100, 30), (255, 190, 80), (255, 245, 210)]
ICE = [(20, 60, 120), (70, 150, 240), (170, 220, 255), (240, 250, 255)]
SPARK = [(120, 80, 10), (240, 190, 40), (255, 235, 120), (255, 255, 235)]


def badge(d, n, ring):
    """The round dark badge every icon sits on (the HUD's chips), its ring in the effect's colour."""
    d.ellipse([n * 0.04, n * 0.04, n * 0.96, n * 0.96], fill=(10, 14, 28, 225), outline=ring + (255,), width=max(1, n // 14))


def drop(d, n, f):
    c = GREEN
    badge(d, n, c[1])
    cx, top, bot = n * 0.5, n * 0.16, n * 0.82
    r = n * 0.25
    d.polygon([(cx, top), (cx - r, bot - r), (cx + r, bot - r)], fill=c[1] + (255,))
    d.ellipse([cx - r, bot - 2 * r, cx + r, bot], fill=c[1] + (255,))
    d.ellipse([cx - r * 0.6, bot - 1.5 * r, cx - r * 0.05, bot - 0.95 * r], fill=c[3] + (255,))
    for k in range(2):  # its bubbles rise, one after the other
        t = ((f + k * 2) % FRAMES) / FRAMES
        by = n * (0.72 - 0.5 * t)
        bx = n * (0.74 if k == 0 else 0.26)
        br = n * (0.07 + 0.03 * (1 - t))
        d.ellipse([bx - br, by - br, bx + br, by + br], fill=c[2] + (int(255 * (1 - t * 0.6)),))


def flame(d, n, f):
    c = FIRE
    badge(d, n, c[1])
    sway = [0.0, 0.06, 0.0, -0.06][f]
    tall = [0.0, 0.05, -0.03, 0.04][f]

    def tongue(w, h, col):
        """A tongue of flame: a round belly at the bottom, its tip up (swaying with the frame)."""
        cx, cy = n * (0.5 + sway * 0.3), n * 0.6
        tip = (n * (0.5 + sway), n * (0.78 - h - tall))
        pts = [(cx + math.cos(math.pi * i / 16) * n * w, cy + math.sin(math.pi * i / 16) * n * w) for i in range(17)]
        d.polygon([tip] + pts, fill=col + (255,))
    tongue(0.26, 0.62, c[1])
    tongue(0.17, 0.48, c[2])
    tongue(0.08, 0.32, c[3])


def flake(d, n, f):
    c = ICE
    badge(d, n, c[1])
    cx = cy = n * 0.5
    a0 = f * (math.pi / 3) / FRAMES  # a sixth of a turn over the four frames
    w = max(1, n // 11)
    for k in range(6):
        a = a0 + k * math.pi / 3
        ex, ey = cx + math.cos(a) * n * 0.32, cy + math.sin(a) * n * 0.32
        d.line([(cx, cy), (ex, ey)], fill=c[2] + (255,), width=w)
        for s in (-1, 1):
            mx, my = cx + math.cos(a) * n * 0.2, cy + math.sin(a) * n * 0.2
            b = a + s * math.pi / 4
            d.line([(mx, my), (mx + math.cos(b) * n * 0.1, my + math.sin(b) * n * 0.1)], fill=c[1] + (255,), width=w)
    d.ellipse([cx - n * 0.07, cy - n * 0.07, cx + n * 0.07, cy + n * 0.07], fill=c[3] + (255,))


def spark(d, n, f):
    c = SPARK
    badge(d, n, c[1])
    glow = [1.0, 0.6, 0.85, 0.45][f]
    col = c[3] if f == 0 else c[2]
    pts = [(0.58, 0.14), (0.3, 0.54), (0.48, 0.54), (0.38, 0.86), (0.72, 0.42), (0.53, 0.42), (0.64, 0.14)]
    d.polygon([(x * n, y * n) for x, y in pts], fill=col + (255,), outline=c[1] + (255,))
    r = n * 0.05 * glow + n * 0.02
    for (x, y) in ((0.24, 0.3), (0.78, 0.7)):
        d.ellipse([x * n - r, y * n - r, x * n + r, y * n + r], fill=c[3] + (int(255 * glow),))


DRAW = [drop, flame, flake, spark]


def sheet(scale=1):
    cell = CELL * scale
    out = Image.new("RGBA", (cell * FRAMES * len(DRAW), cell), (0, 0, 0, 0))
    for e, fn in enumerate(DRAW):
        for f in range(FRAMES):
            n = cell * SS
            img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
            fn(ImageDraw.Draw(img), n, f)
            small = img.resize((cell, cell), Image.LANCZOS if scale > 1 else Image.BOX)
            if scale == 1:  # the game's pixels: hard edges (alpha cut at half)
                px = small.load()
                for y in range(cell):
                    for x in range(cell):
                        r, g, b, a = px[x, y]
                        px[x, y] = (r, g, b, 255 if a >= 128 else 0) if a >= 128 else (0, 0, 0, 0)
            out.paste(small, ((e * FRAMES + f) * cell, 0))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--scale", type=int, default=1)
    ap.add_argument("--out", default=os.path.join(ROOT, "assets"))
    a = ap.parse_args()
    path = os.path.join(a.out, "ui", "afflictions.png")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    sheet(a.scale).save(path)
    print(os.path.relpath(path, ROOT) if path.startswith(ROOT) else path)


if __name__ == "__main__":
    main()
