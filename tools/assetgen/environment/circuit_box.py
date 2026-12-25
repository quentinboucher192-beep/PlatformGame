#!/usr/bin/env python3
"""2.206: the junction box of the circuit (`circuit`, game/gameplay/entities/Mechanics6.cpp) at its real size, 64 × 24
— sprites/objects/circuit_box.png + .json. Before, the square frame of mechanics.png was stretched over the 64 × 24 of
every circuit of the game: blurred and squashed.

    python3 circuit_box.py                      # the ×1 sheet, installed in assets/sprites/objects
    python3 circuit_box.py --scale 4 --out DIR  # the same sheet 4 times finer (the ×4 version, proposed on the site)

Eight frames: « off0…3 », a standby lamp breathing at the right end; « on0…3 », current running along the copper trace
under the window and the lamp lit. The game draws one lamp per input needed in the dark window across the middle
(x 15 to 49, y 7 to 13): the box leaves it empty.
"""
from __future__ import annotations

import argparse
import json
import math
import os

from PIL import Image

from mechanics_art import SS, Canvas, grain, mix, shade

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
OUT = os.path.join(REPO, "assets", "sprites", "objects")
W, H, N = 64, 24, 4  # a frame, in logical pixels; frames per state
FRAMES = [(f"off{i}", i, False) for i in range(N)] + [(f"on{i}", i, True) for i in range(N)]

CASE, FACE, EDGE = (34, 38, 50, 255), (62, 68, 88, 255), (96, 104, 128, 255)
COPPER, WINDOW = (176, 122, 64, 255), (14, 16, 24, 255)
GREEN, RED = (120, 255, 170), (255, 96, 80)


def box(c: Canvas, i, on):
    # Two bolted tabs, then the casing, its face and a bevel along the top.
    for x0 in (0, W - 7):
        c.rect(x0, 8, x0 + 7, 18, CASE, r=1.5)
        c.ellipse(x0 + 2, 11.5, x0 + 5, 14.5, (150, 154, 168, 255))
        c.ellipse(x0 + 3, 12.5, x0 + 4, 13.5, (60, 62, 72, 255))
    c.rect(5, 2, W - 5, H - 1, CASE, r=3)
    c.rect(6.5, 3.5, W - 6.5, H - 2.5, FACE, r=2.2)
    c.line([(8, 4.2), (W - 8, 4.2)], EDGE, 0.8)
    grain(c, 4201, amount=7)
    # The window the game fills with its lamps, the copper trace under it, the cables at both ends.
    c.rect(14, 6, 50, 14, (24, 26, 36, 255), r=2)
    c.rect(15, 7, 49, 13, WINDOW, r=1.5)
    c.line([(11, 17), (53, 17)], mix(COPPER, (60, 40, 20, 255), 0.35), 1.4)
    c.line([(11, 17), (11, 22.5)], COPPER, 1.4)
    c.line([(53, 17), (53, 22.5)], COPPER, 1.4)
    for x in (11, 53):  # the glands the cables leave by
        c.rect(x - 2, 20.5, x + 2, 23, (44, 48, 62, 255), r=0.8)
    if on:  # the current: three sparks running left to right along the trace
        for s in range(3):
            t = ((i / N + s) / 3) % 1.0  # a third of the trace apart, a quarter of that a frame: it loops
            x = 11 + t * 42
            c.ellipse(x - 2.2, 15.8, x + 2.2, 18.2, (*GREEN, 70))
            c.ellipse(x - 1.0, 16.4, x + 1.0, 17.6, (220, 255, 230, 255))
    # The status lamp, at the right of the window: breathing red when off, steady green when on.
    glow = 0.55 + 0.45 * math.sin(i / N * 2 * math.pi) if not on else 1.0
    col = GREEN if on else RED
    c.ellipse(52.5, 7.5, 58.5, 13.5, (20, 22, 30, 255))
    c.ellipse(53.5, 8.5, 57.5, 12.5, (*mix((50, 40, 40), col, glow), 255))
    c.ellipse(54.2, 9.0, 55.6, 10.4, (255, 255, 255, int(150 * glow)))
    # Four screws at the corners of the face.
    for (x, y) in ((8.5, 6), (W - 8.5, 6), (8.5, H - 5), (W - 8.5, H - 5)):
        c.ellipse(x - 1, y - 1, x + 1, y + 1, (170, 172, 184, 255))
    shade(c)


def build(scale):
    k = scale * SS
    sheet = Image.new("RGBA", (W * N * scale, H * 2 * scale), (0, 0, 0, 0))
    rects = {}
    for n, (name, i, on) in enumerate(FRAMES):
        c = Canvas(W, H, k)
        box(c, i, on)
        x, y = (n % N) * W, (n // N) * H
        sheet.alpha_composite(c.img.resize((W * scale, H * scale), Image.LANCZOS), (x * scale, y * scale))
        rects[name] = [x, y, W, H]
    return sheet, rects


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1)
    ap.add_argument("--out")
    a = ap.parse_args()
    assert a.scale == 1 or a.out, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    out = a.out or OUT
    os.makedirs(out, exist_ok=True)
    sheet, rects = build(a.scale)
    sheet.save(os.path.join(out, "circuit_box.png"), optimize=True)
    if a.scale == 1:
        with open(os.path.join(out, "circuit_box.json"), "w", encoding="utf-8") as f:
            json.dump({"texture": "sprites/objects/circuit_box.png", "frames": rects}, f, indent=1)
            f.write("\n")
    print(f"circuit_box.png ×{a.scale}: {sheet.size[0]}×{sheet.size[1]}, {len(rects)} images -> {out}")


if __name__ == "__main__":
    main()
