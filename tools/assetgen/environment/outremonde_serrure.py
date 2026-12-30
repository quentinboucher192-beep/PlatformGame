#!/usr/bin/env python3
"""2.24x: the texture of the lock of the Cœur de l'Outremonde (om_serrure, game/outremonde/ObjetsMonde.cpp), the gate
that the Clé du Cœur opens.

One sheet, deterministic (no randomness): frames of 32 × 32, 8 frames that loop, two rows:

    fermee   a wall of heart stone (pierre chair) veined with eight threads of the colours of the eight forms, pulsing
             slowly: it repeats seamlessly upward and downward (the entity tiles it down the lock).
    serrure  the keyhole near its foot: a heart of rose quartz in a ring, its light beating twice a loop (the beat of the
             Cœur lui-même).

    sprites/objects/outremonde_serrure.png + animations/outremonde_serrure.json

    python3 tools/assetgen/environment/outremonde_serrure.py            # writes the two files (×1, in the repository)
    python3 tools/assetgen/environment/outremonde_serrure.py --check    # 0: the files are the generator's
    python3 tools/assetgen/environment/outremonde_serrure.py --x4 DIR   # the same sheet ×4, at DIR/sprites/objects/

The ×4 never enters the repository: it is proposed on the site (docs/ASSET_OVERRIDES.md § 8)."""
import argparse
import io
import json
import math
import os
import sys

from PIL import Image, ImageDraw

ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))), "assets")
F = 32
N = 8
SS = 4  # drawn 4 times larger, then reduced: smooth edges at every scale

CHAIR, CHAIR_LIT, CHAIR_DARK = (122, 52, 78), (168, 82, 112), (74, 28, 48)
ROSE, ROSE_LIT = (240, 160, 208), (255, 222, 240)
FILS = [(255, 216, 106), (111, 180, 255), (63, 224, 208), (156, 240, 74), (255, 138, 122), (244, 238, 120), (180, 138, 255),
        (246, 240, 255)]


def _beat(k):
    """Two beats a loop (0..1): the Cœur's measure."""
    t = k / N
    return max(0.0, math.cos((t * 2 % 1) * 2 * math.pi)) ** 3


def _pierre(d, s, k):
    u = lambda v: v * s  # noqa: E731
    d.rectangle([0, 0, u(F) - 1, u(F) - 1], fill=CHAIR)
    for y0 in (0, 16):  # two courses of stone a frame, the joints shifted: it repeats by F
        d.rectangle([0, u(y0), u(F) - 1, u(y0 + 1) - 1], fill=CHAIR_DARK)
        d.rectangle([0, u(y0 + 1), u(F) - 1, u(y0 + 2) - 1], fill=CHAIR_LIT)
        jx = 10 if y0 == 0 else 24
        d.rectangle([u(jx), u(y0), u(jx + 1) - 1, u(y0 + 16) - 1], fill=CHAIR_DARK)
    b = _beat(k)
    for i, x in enumerate((5, 14, 20, 28)):  # four threads down the stone (two frames side by side show all eight)
        c = FILS[(i * 2 + (1 if x > 16 else 0)) % 8]
        col = tuple(round(CHAIR[j] + (c[j] - CHAIR[j]) * (0.45 + 0.45 * b)) for j in range(3))
        pts = [(u(x + 1.2 * math.sin((y / F) * 2 * math.pi + i)), u(y)) for y in range(0, F + 1, 2)]
        d.line(pts, fill=col, width=max(1, round(1.2 * s)))


def _serrure(d, s, k):
    u = lambda v: v * s  # noqa: E731
    c = F / 2
    b = _beat(k)
    d.ellipse([u(c - 13), u(c - 13), u(c + 13), u(c + 13)], fill=CHAIR_DARK)
    d.ellipse([u(c - 11), u(c - 11), u(c + 11), u(c + 11)], outline=ROSE, width=max(1, round(1.5 * s)))
    for i in range(8):  # the eight threads tied to the ring
        a = i * math.pi / 4 - math.pi / 2
        d.ellipse([u(c + 11 * math.cos(a) - 1.6), u(c + 11 * math.sin(a) - 1.6), u(c + 11 * math.cos(a) + 1.6),
                   u(c + 11 * math.sin(a) + 1.6)], fill=FILS[i])
    r = 6.5 + 0.8 * b  # the heart, beating
    col = tuple(round(ROSE[j] + (ROSE_LIT[j] - ROSE[j]) * b) for j in range(3))
    heart = []
    for i in range(40):
        t = i * 2 * math.pi / 40
        x = 16 * math.sin(t) ** 3
        y = -(13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))
        heart.append((u(c + x * r / 16), u(c + y * r / 16 - 0.5)))
    d.polygon(heart, fill=col, outline=CHAIR_DARK)
    d.rectangle([u(c - 0.9), u(c - 1), u(c + 0.9), u(c + 3.5)], fill=CHAIR_DARK)  # the keyhole
    d.ellipse([u(c - 1.8), u(c - 2.6), u(c + 1.8), u(c + 1)], fill=CHAIR_DARK)


def sheet(scale=1):
    s = scale * SS
    out = Image.new("RGBA", (F * N * scale, F * 2 * scale), (0, 0, 0, 0))
    for row, draw in enumerate((_pierre, _serrure)):
        for k in range(N):
            im = Image.new("RGBA", (F * s, F * s), (0, 0, 0, 0))
            draw(ImageDraw.Draw(im), s, k)
            out.paste(im.resize((F * scale, F * scale), Image.LANCZOS), (k * F * scale, row * F * scale))
    return out


def anim():
    return {"texture": "sprites/objects/outremonde_serrure.png", "frameWidth": F, "frameHeight": F, "pivot": [0, 0],
            "clips": {"fermee": {"row": 0, "count": N, "fps": 8, "loop": True},
                      "serrure": {"row": 1, "count": N, "fps": 8, "loop": True}}}


def _png(im):
    b = io.BytesIO()
    im.save(b, "PNG", optimize=True)
    return b.getvalue()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--x4")
    a = ap.parse_args()
    png = os.path.join(ASSETS, "sprites", "objects", "outremonde_serrure.png")
    js = os.path.join(ASSETS, "animations", "outremonde_serrure.json")
    text = json.dumps(anim(), indent=2) + "\n"
    if a.x4:
        d = os.path.join(a.x4, "sprites", "objects")
        os.makedirs(d, exist_ok=True)
        sheet(4).save(os.path.join(d, "outremonde_serrure.png"))
        return 0
    if a.check:
        ok = os.path.exists(png) and Image.open(png).convert("RGBA").tobytes() == sheet().tobytes() and open(js).read() == text
        print("outremonde_serrure: %s" % ("ok" if ok else "DIFFERENT"))
        return 0 if ok else 1
    open(png, "wb").write(_png(sheet()))
    open(js, "w").write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
