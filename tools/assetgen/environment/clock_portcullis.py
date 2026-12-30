#!/usr/bin/env python3
"""2.24x: the texture of the herse d'horloge (power_gate « time_slow », game/gameplay/entities/PlatformEntities.cpp), the
gate of the Cité des engrenages that rises only while time is slowed.

One sheet, deterministic (no randomness): frames of 32 × 32, 8 frames that loop, two rows:

    closed  the bars of the portcullis: three iron bars, a brass band across, rivets; a glint runs down the bars. It
            repeats seamlessly upward and downward (the entity tiles it down the gate, two frames wide for 2 tiles).
    cog     the cog of its rack, drawn at the bottom edge of the bars: eight teeth turning (an eighth of a turn a loop),
            its amber heart breathing.

    sprites/objects/clock_portcullis.png + animations/clock_portcullis.json

    python3 tools/assetgen/environment/clock_portcullis.py            # writes the two files (×1, in the repository)
    python3 tools/assetgen/environment/clock_portcullis.py --check    # 0: the files are the generator's
    python3 tools/assetgen/environment/clock_portcullis.py --x4 DIR   # the same sheet ×4, at DIR/sprites/objects/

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

IRON, IRON_LIT, IRON_DARK = (58, 54, 66), (104, 98, 116), (30, 27, 36)
BRASS, BRASS_LIT, BRASS_DARK = (176, 128, 64), (232, 184, 120), (110, 74, 34)
AMBER = (255, 196, 110)


def _bars(d, s, k):
    """Frame k of the bars, in a canvas F*s wide and tall (s: pixels per unit)."""
    u = lambda v: round(v * s)  # noqa: E731
    for cx in (6, 16, 26):
        d.rectangle([u(cx - 2.5), 0, u(cx + 2.5) - 1, u(F) - 1], fill=IRON)
        d.rectangle([u(cx - 2.5), 0, u(cx - 1.5) - 1, u(F) - 1], fill=IRON_LIT)
        d.rectangle([u(cx + 1.5), 0, u(cx + 2.5) - 1, u(F) - 1], fill=IRON_DARK)
        # the glint running down: a lighter stretch 6 units long, an eighth of the frame a step (a loop of 8 frames)
        y = (k * F / N + cx * 1.5) % F
        for yy in (y, y - F):
            if min(F, yy + 6) - max(0, yy) < 0.5:
                continue
            d.rectangle([u(cx - 1.5), u(max(0, yy)), u(cx + 0.5) - 1, u(min(F, yy + 6)) - 1], fill=(150, 144, 162))
    # the brass band across, its rivets (at mid-height: the tile repeats by F)
    d.rectangle([0, u(13), u(F) - 1, u(19) - 1], fill=BRASS)
    d.rectangle([0, u(13), u(F) - 1, u(14) - 1], fill=BRASS_LIT)
    d.rectangle([0, u(18), u(F) - 1, u(19) - 1], fill=BRASS_DARK)
    for cx in (6, 16, 26):
        d.ellipse([u(cx - 1.4), u(14.6), u(cx + 1.4), u(17.4)], fill=BRASS_LIT, outline=BRASS_DARK, width=max(1, s // 2))


def _cog(d, s, k):
    u = lambda v: v * s  # noqa: E731
    c = F / 2
    a0 = k * (math.pi / 4) / N  # an eighth of a turn in a loop: the teeth come back in place
    pts = []
    for i in range(32):
        a = a0 + i * 2 * math.pi / 32
        r = 12.5 if (i // 2) % 2 == 0 else 9.5
        pts.append((u(c + r * math.cos(a)), u(c + r * math.sin(a))))
    d.polygon(pts, fill=BRASS, outline=BRASS_DARK)
    d.ellipse([u(c - 8), u(c - 8), u(c + 8), u(c + 8)], fill=BRASS_DARK)
    d.ellipse([u(c - 7), u(c - 7), u(c + 7), u(c + 7)], fill=BRASS)
    for i in range(4):  # the spokes
        a = a0 + i * math.pi / 2
        d.line([(u(c), u(c)), (u(c + 7 * math.cos(a)), u(c + 7 * math.sin(a)))], fill=BRASS_DARK, width=max(1, round(1.6 * s)))
    glow = 0.5 + 0.5 * math.sin(k * 2 * math.pi / N)
    col = tuple(round(BRASS_LIT[j] + (AMBER[j] - BRASS_LIT[j]) * glow) for j in range(3))
    d.ellipse([u(c - 3), u(c - 3), u(c + 3), u(c + 3)], fill=col, outline=BRASS_DARK, width=max(1, s // 2))


def sheet(scale=1):
    s = scale * SS
    out = Image.new("RGBA", (F * N * scale, F * 2 * scale), (0, 0, 0, 0))
    for row, draw in enumerate((_bars, _cog)):
        for k in range(N):
            im = Image.new("RGBA", (F * s, F * s), (0, 0, 0, 0))
            draw(ImageDraw.Draw(im), s, k)
            out.paste(im.resize((F * scale, F * scale), Image.LANCZOS), (k * F * scale, row * F * scale))
    return out


def anim():
    return {"texture": "sprites/objects/clock_portcullis.png", "frameWidth": F, "frameHeight": F, "pivot": [0, 0],
            "clips": {"closed": {"row": 0, "count": N, "fps": 8, "loop": True},
                      "cog": {"row": 1, "count": N, "fps": 8, "loop": True}}}


def _png(im):
    b = io.BytesIO()
    im.save(b, "PNG", optimize=True)
    return b.getvalue()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--x4")
    a = ap.parse_args()
    png = os.path.join(ASSETS, "sprites", "objects", "clock_portcullis.png")
    js = os.path.join(ASSETS, "animations", "clock_portcullis.json")
    text = json.dumps(anim(), indent=2) + "\n"
    if a.x4:
        d = os.path.join(a.x4, "sprites", "objects")
        os.makedirs(d, exist_ok=True)
        sheet(4).save(os.path.join(d, "clock_portcullis.png"))
        return 0
    if a.check:
        ok = os.path.exists(png) and Image.open(png).convert("RGBA").tobytes() == sheet().tobytes() and open(js).read() == text
        print("clock_portcullis: %s" % ("ok" if ok else "DIFFERENT"))
        return 0 if ok else 1
    open(png, "wb").write(_png(sheet()))
    open(js, "w").write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
