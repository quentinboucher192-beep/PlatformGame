#!/usr/bin/env python3
"""La Mer de nuages : le trou noir au bas des salles sans sol (game/gameplay/entities/BlackHole.cpp).

Une planche, sprites/objects/black_hole.png (512 × 96 px logiques) :
  * rangée du haut : la bande, 8 images de 64 × 32 qui se raccordent bout à bout (le jeu les répète sur toute la
    largeur de la salle) : un vide indigo où des bras de matière violette filent et s'enroulent, une lèvre de lumière
    au bord haut (là où l'orage se fait aspirer), des grains d'étoiles emportés ; l'animation boucle sur 8 images ;
  * dessous, de gauche à droite : la spirale (64 × 64, trois bras ; le jeu la fait tourner et l'aplatit), le cœur
    (64 × 64, un disque noir cerclé d'un fin anneau lilas), quatre poussières d'étoiles (8 × 8), une traînée de
    l'appel d'air (8 × 48, plus vive en bas) et le voile de l'appel d'air (8 × 64, indigo, transparent en haut, plus
    dense en bas ; le jeu l'étire sur toute la hauteur de l'appel, 2.238).

Tout est un dessin calculé en pixels logiques puis échantillonné à l'échelle demandée : la version ×4 est le même
dessin, plus fin (jamais un agrandissement). Déterministe.

    python3 tools/assetgen/environment/black_hole.py              la planche ×1 dans assets/
    python3 tools/assetgen/environment/black_hole.py --x4 DIR     la même ×4 sous DIR (DIR/sprites/objects/black_hole.png)
    python3 tools/assetgen/environment/black_hole.py --check      le fichier de assets/ est celui que ce script fait
"""
import argparse
import io
import math
import os
import sys

sys.dont_write_bytecode = True

import numpy as np
from PIL import Image

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
ASSETS = os.path.join(REPO, "assets")
PATH = "sprites/objects/black_hole.png"
W, H = 512, 96
BAND_W, BAND_H, FRAMES = 64, 32, 8

# Du vide au blanc lilas : la rampe de la bande (quantifiée, tramée).
RAMP = np.array([
    (6, 3, 14), (14, 6, 32), (28, 11, 62), (48, 18, 104), (78, 32, 156), (112, 58, 206), (158, 108, 240), (214, 186, 255),
], dtype=np.float32)

BAYER4 = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], dtype=np.float32) / 16.0 - 0.5


def grid(w, h, s):
    """Pixel centres in logical units for a w × h logical area sampled s times finer."""
    xs = (np.arange(w * s, dtype=np.float32) + 0.5) / s
    ys = (np.arange(h * s, dtype=np.float32) + 0.5) / s
    return np.meshgrid(xs, ys)


def ramp(t, s, strength=0.9):
    """t in [0, 1] → RGB through RAMP, ordered dither (the dither cell stays one logical pixel at every scale)."""
    h, w = t.shape
    yy, xx = np.mgrid[0:h, 0:w]
    d = BAYER4[(yy // s) % 4, (xx // s) % 4]
    n = len(RAMP) - 1
    idx = np.clip(np.floor(t * n + 0.5 + d * strength), 0, n).astype(int)
    return RAMP[idx]


def band_frame(f, s):
    u, v = grid(BAND_W, BAND_H, s)
    ph = f / FRAMES
    tau = 2.0 * math.pi
    vn = v / BAND_H  # 0 at the lip, 1 at the bottom
    # Two families of arms, both periodic over the tile (64 px) and over the loop (8 frames).
    a1 = tau * (u / 32.0 - ph) + 2.6 * np.sin(math.pi * vn) + 1.3 * vn
    a2 = tau * (u / 64.0 * 3.0 + ph * 2.0) - 3.4 * vn * vn
    arms = 0.62 * (0.5 + 0.5 * np.cos(a1)) ** 2 + 0.38 * (0.5 + 0.5 * np.cos(a2)) ** 3
    depth = np.clip(1.0 - vn, 0.0, 1.0) ** 1.2  # darker toward the bottom: it goes down for ever
    t = 0.05 + 0.8 * arms * (0.2 + 0.8 * depth)
    # The lip: a ragged line of light near the top, waving with the loop.
    lip_y = 3.0 + 1.6 * np.sin(tau * (u / 64.0 * 2.0 + ph)) + 0.8 * np.sin(tau * (u / 64.0 * 5.0 - ph * 2.0))
    lip = np.exp(-((v - lip_y) ** 2) / 2.2)
    t = np.maximum(t, 0.25 + 0.75 * lip) + 0.3 * np.exp(-((v - lip_y - 3.5) ** 2) / 14.0)
    t = np.where(v < lip_y - 1.5, t * 0.55, t)  # above the lip: the storm's dark edge
    rgb = ramp(np.clip(t, 0.0, 1.0), s)
    alpha = np.where(v < lip_y - 2.5, np.clip((v - (lip_y - 5.0)) / 2.5, 0.0, 1.0), 1.0)
    img = np.dstack([rgb, alpha * 255.0])
    # Grains of stars carried along (they move 8 px a frame: the loop closes on the tile).
    rnd = np.random.default_rng(1729)
    for _ in range(18):
        gx, gy = rnd.uniform(0, BAND_W), rnd.uniform(5, BAND_H - 4)
        x = (gx + 8.0 * f + 2.0 * math.sin(gy)) % BAND_W
        y = gy + 1.5 * math.sin(tau * (ph + gx / BAND_W))
        bright = 0.6 + 0.4 * rnd.uniform()
        put_star(img, x, y, s, (235, 220, 255), bright, wrap=BAND_W * s)
    return img


def put_star(img, x, y, s, rgb, bright, wrap=None):
    """A grain of light one logical pixel wide (a soft cross at x4)."""
    cx, cy = x * s, y * s
    r = max(1.0, 0.8 * s)
    h, w = img.shape[:2]
    for yy in range(int(cy - r - 1), int(cy + r + 2)):
        for xx in range(int(cx - r - 1), int(cx + r + 2)):
            px = xx % wrap if wrap else xx
            if not (0 <= yy < h and 0 <= px < w):
                continue
            dx, dy = abs(xx + 0.5 - cx), abs(yy + 0.5 - cy)
            k = max(0.0, 1.0 - (min(dx, dy) * 2.0 + max(dx, dy) * 0.6) / r) * bright
            if k <= 0.0:
                continue
            img[yy, px, :3] = img[yy, px, :3] * (1.0 - k) + np.array(rgb, dtype=np.float32) * k
            img[yy, px, 3] = max(img[yy, px, 3], 255.0 * k)


def spiral(s):
    x, y = grid(64, 64, s)
    dx, dy = x - 32.0, y - 32.0
    r = np.sqrt(dx * dx + dy * dy) / 32.0
    th = np.arctan2(dy, dx)
    # Three logarithmic arms winding into the heart.
    arms = 0.5 + 0.5 * np.cos(3.0 * th + 7.5 * np.log(np.maximum(r, 0.02)))
    arms = arms ** 4
    fade = np.clip(1.0 - r, 0.0, 1.0) ** 0.8 * np.clip((r - 0.12) / 0.15, 0.0, 1.0)
    t = arms * fade
    rgb = np.dstack([150 + 100 * t, 90 + 120 * t, 230 + 25 * t])
    a = np.clip(t * 1.3, 0.0, 1.0) * 255.0
    a = np.floor(a / 32.0 + 0.5) * 32.0  # a few steps of light, as the rest of the art
    return np.dstack([rgb, np.clip(a, 0, 255)])


def heart(s):
    x, y = grid(64, 64, s)
    r = np.sqrt((x - 32.0) ** 2 + (y - 32.0) ** 2) / 32.0
    core = np.clip((0.46 - r) / 0.1, 0.0, 1.0)
    ring = np.exp(-((r - 0.43) ** 2) / 0.0012)
    halo = np.clip((0.8 - r) / 0.34, 0.0, 1.0) ** 2 * 0.45
    rgb = np.dstack([4 + 200 * ring, 2 + 170 * ring, 10 + 245 * ring])
    rgb = np.where(core[..., None] > 0.99, np.array([3, 1, 8], dtype=np.float32), rgb)
    a = np.clip(np.maximum(np.maximum(core, ring), halo), 0.0, 1.0) * 255.0
    halo_rgb = np.dstack([30 + 0 * r, 12 + 0 * r, 70 + 0 * r])
    rgb = np.where((core < 0.01)[..., None] & (ring < 0.2)[..., None], halo_rgb, rgb)
    return np.dstack([rgb, a])


def motes(s):
    img = np.zeros((8 * s, 32 * s, 4), dtype=np.float32)
    shapes = [
        ["...#....", "...#....", "..###...", "#######.", "..###...", "...#....", "...#....", "........"],
        ["........", "...#....", "..###...", ".#####..", "..###...", "...#....", "........", "........"],
        ["........", "........", "..##....", ".####...", ".####...", "..##....", "........", "........"],
        ["#.....#.", ".#...#..", "...#....", "..###...", "...#....", ".#...#..", "#.....#.", "........"],
    ]
    for k, rows in enumerate(shapes):
        for j, row in enumerate(rows):
            for i, c in enumerate(row):
                if c != "#":
                    continue
                d = abs(i - 3) + abs(j - 3)
                a = 255 if d <= 1 else 170 if d <= 2 else 110
                img[j * s:(j + 1) * s, (k * 8 + i) * s:(k * 8 + i + 1) * s] = (240, 228, 255, a)
    return img


def streak(s):
    x, y = grid(8, 48, s)
    across = np.exp(-((x - 4.0) ** 2) / 1.4)
    along = np.clip(y / 48.0, 0.0, 1.0) ** 1.6 * np.clip((48.0 - y) / 6.0, 0.0, 1.0)
    a = across * along * 255.0
    rgb = np.dstack([190 + 0 * x, 160 + 0 * x, 255 + 0 * x])
    return np.dstack([rgb, a])


def veil(s):
    _, y = grid(8, 64, s)
    a = (36.0 + 219.0 * np.clip(y / 64.0, 0.0, 1.0))
    rgb = np.dstack([40 + 0 * y, 18 + 0 * y, 90 + 0 * y])
    return np.dstack([rgb, a])


def paste(sheet, part, x, y, s):
    h, w = part.shape[:2]
    sheet[y * s:y * s + h, x * s:x * s + w] = part


def build(s):
    sheet = np.zeros((H * s, W * s, 4), dtype=np.float32)
    for f in range(FRAMES):
        paste(sheet, band_frame(f, s), f * BAND_W, 0, s)
    paste(sheet, spiral(s), 0, 32, s)
    paste(sheet, heart(s), 64, 32, s)
    paste(sheet, motes(s), 128, 32, s)
    paste(sheet, streak(s), 160, 32, s)
    paste(sheet, veil(s), 168, 32, s)
    out = np.clip(np.rint(sheet), 0, 255).astype(np.uint8)
    out[out[..., 3] == 0] = 0  # nothing hidden in the transparent pixels
    return Image.fromarray(out, "RGBA")


def png_bytes(img):
    b = io.BytesIO()
    img.save(b, "PNG", optimize=True)
    return b.getvalue()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--x4", metavar="DIR", help="écrit la version ×4 sous DIR (même arborescence que assets/)")
    ap.add_argument("--check", action="store_true", help="vérifie que assets/ contient ce que ce script fait")
    a = ap.parse_args()
    if a.check:
        want = np.asarray(build(1))
        have = np.asarray(Image.open(os.path.join(ASSETS, PATH)).convert("RGBA"))
        if want.shape != have.shape or not np.array_equal(want, have):
            print(f"{PATH} n'est pas celui que fait ce script : python3 tools/assetgen/environment/black_hole.py")
            return 1
        print(f"{PATH} : à jour")
        return 0
    root, scale = (a.x4, 4) if a.x4 else (ASSETS, 1)
    dst = os.path.join(root, PATH)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "wb") as fh:
        fh.write(png_bytes(build(scale)))
    print(f"{dst} ({W * scale} × {H * scale})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
