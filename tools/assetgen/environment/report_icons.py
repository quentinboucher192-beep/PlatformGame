#!/usr/bin/env python3
"""The icons of ADMINISTRATION › Rapports (docs/PERFORMANCE.md): one per kind of report.

One sheet, deterministic (no randomness; the shapes drawn four times larger with Pillow's ImageDraw,
then averaged down by numpy, a dark outline under each so they read on every panel):

* ui/report_icons.png + ui/report_icons.json: icons of 32 px, in the order of reports::Kind
  (engine/core/Reports.h), each in the colour the screen gives its kind:
    performance  a gauge and its needle (a performance report written on demand)   cyan
    slow         an hourglass (« lenteur »: a session that had hitches or stalls)    orange
    hang         two pause bars in a ring (« blocage »: the game stopped answering) violet
    crash        a warning triangle (« plantage »)                                   red
  The manifest names each cell: [x, y, w, h], and the colour of each kind (« colors »).

    python3 tools/assetgen/environment/report_icons.py           # writes the two files
    python3 tools/assetgen/environment/report_icons.py --check   # 0: the files are the generator's

`--check` renders the sheet twice (the same bytes) and compares the JSON bytes and the PNG pixels with
the files on disk (tests/test_perf.cpp runs it)."""
import io
import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
ASSETS = os.path.join(REPO, "assets")
PNG = "ui/report_icons.png"
MANIFEST = "ui/report_icons.json"
CELL = 32
S = 4  # supersampling
OUTLINE = (12, 14, 30, 255)

COLORS = {"performance": (90, 220, 255), "slow": (255, 180, 80), "hang": (190, 130, 255), "crash": (255, 96, 110)}
ORDER = ["performance", "slow", "hang", "crash"]  # reports::Kind


def shape(kind, d, col, grow=0.0):
    """Draws `kind` on a CELL × S canvas; `grow` widens every stroke (the outline pass)."""
    c = CELL * S / 2.0
    u = CELL * S / 32.0  # one pixel of the final icon
    g = grow * u
    fill = col
    if kind == "performance":  # a gauge: its arc, the needle up-right, the hub
        cy = c + 5 * u
        box = [c - 14 * u - g, cy - 14 * u - g, c + 14 * u + g, cy + 14 * u + g]
        d.pieslice(box, start=180, end=360, fill=fill)
        a = -math.pi * 0.3
        d.line([(c, cy), (c + 10 * u * math.cos(a), cy + 10 * u * math.sin(a))], fill=fill, width=int(3 * u + 2 * g))
        d.ellipse([c - 3.4 * u - g, cy - 3.4 * u - g, c + 3.4 * u + g, cy + 3.4 * u + g], fill=fill)
        d.rectangle([c - 14 * u - g, cy + 3 * u - g, c + 14 * u + g, cy + 6.5 * u + g], fill=fill)
    elif kind == "slow":  # an hourglass: its two plates and its two bulbs
        d.rectangle([c - 11 * u - g, c - 14 * u - g, c + 11 * u + g, c - 10.5 * u + g], fill=fill)
        d.rectangle([c - 11 * u - g, c + 10.5 * u - g, c + 11 * u + g, c + 14 * u + g], fill=fill)
        d.polygon([(c - 8.5 * u - g, c - 11 * u), (c + 8.5 * u + g, c - 11 * u), (c + 1.6 * u + g, c), (c - 1.6 * u - g, c)], fill=fill)
        d.polygon([(c - 1.6 * u - g, c), (c + 1.6 * u + g, c), (c + 8.5 * u + g, c + 11 * u), (c - 8.5 * u - g, c + 11 * u)], fill=fill)
    elif kind == "hang":  # a ring and two pause bars
        d.ellipse([c - 14 * u - g, c - 14 * u - g, c + 14 * u + g, c + 14 * u + g], outline=fill, width=int(3.4 * u + 2 * g))
        d.rectangle([c - 6 * u - g, c - 7.5 * u - g, c - 2 * u + g, c + 7.5 * u + g], fill=fill)
        d.rectangle([c + 2 * u - g, c - 7.5 * u - g, c + 6 * u + g, c + 7.5 * u + g], fill=fill)
    elif kind == "crash":  # a warning triangle
        d.polygon([(c, c - 14 * u - g * 1.6), (c + 14.5 * u + g * 1.4, c + 12.5 * u + g), (c - 14.5 * u - g * 1.4, c + 12.5 * u + g)], fill=fill)


def details(kind, d):
    """What is cut out of a shape (the sand's gap, the triangle's mark), drawn after it, transparent."""
    c = CELL * S / 2.0
    u = CELL * S / 32.0
    clear = (0, 0, 0, 0)
    if kind == "performance":  # the dial's face hollowed, the needle and the hub kept
        cy = c + 5 * u
        d.pieslice([c - 10 * u, cy - 10 * u, c + 10 * u, cy + 10 * u], start=180, end=360, fill=clear)
        a = -math.pi * 0.3
        d.line([(c, cy), (c + 10 * u * math.cos(a), cy + 10 * u * math.sin(a))], fill=COLORS[kind] + (255,), width=int(3 * u))
        d.ellipse([c - 3.4 * u, cy - 3.4 * u, c + 3.4 * u, cy + 3.4 * u], fill=COLORS[kind] + (255,))
    elif kind == "slow":  # the upper bulb half empty: the sand has begun to fall
        d.polygon([(c - 6.2 * u, c - 9.2 * u), (c + 6.2 * u, c - 9.2 * u), (c + 3.6 * u, c - 5 * u), (c - 3.6 * u, c - 5 * u)], fill=clear)
    elif kind == "crash":  # its « ! »
        d.polygon([(c - 2.2 * u, c - 6 * u), (c + 2.2 * u, c - 6 * u), (c + 1.3 * u, c + 4 * u), (c - 1.3 * u, c + 4 * u)], fill=clear)
        d.ellipse([c - 1.9 * u, c + 6 * u, c + 1.9 * u, c + 9.8 * u], fill=clear)


def icon(kind):
    big = CELL * S
    col = COLORS[kind] + (255,)
    outline = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    shape(kind, ImageDraw.Draw(outline), OUTLINE, grow=1.6)
    body = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    shape(kind, ImageDraw.Draw(body), col)
    details(kind, ImageDraw.Draw(body))
    # A light from the top: the upper half a little brighter (read as a lit relief, not a flat glyph).
    a = np.asarray(body).astype(np.float32)
    ramp = np.linspace(1.18, 0.86, big, dtype=np.float32)[:, None, None]
    a[..., :3] = np.clip(a[..., :3] * ramp, 0, 255)
    body = Image.fromarray(a.astype(np.uint8), "RGBA")
    # The cut-outs show the outline's dark through them (readable on a light panel too).
    out = Image.alpha_composite(outline, body)
    # Averaged down (premultiplied, so the edges do not darken).
    arr = np.asarray(out).astype(np.float32) / 255.0
    rgb, al = arr[..., :3] * arr[..., 3:4], arr[..., 3:4]
    rgb = rgb.reshape(CELL, S, CELL, S, 3).mean(axis=(1, 3))
    al = al.reshape(CELL, S, CELL, S, 1).mean(axis=(1, 3))
    rgb = np.where(al > 1e-6, rgb / np.maximum(al, 1e-6), 0.0)
    res = np.concatenate([rgb, al], axis=-1)
    return np.clip(np.round(res * 255.0), 0, 255).astype(np.uint8)


def render():
    cols = len(ORDER)  # one row: UIContext::icon picks an icon by its index
    sheet = np.zeros((CELL, cols * CELL, 4), np.uint8)
    cells = {}
    for i, kind in enumerate(ORDER):
        x = i * CELL
        sheet[0:CELL, x:x + CELL] = icon(kind)
        cells[kind] = [x, 0, CELL, CELL]
    manifest = {"texture": PNG, "icon": CELL, "cells": cells,
                "colors": {k: list(COLORS[k]) for k in ORDER},
                "comment": "Written by tools/assetgen/environment/report_icons.py: never edit by hand."}
    buf = io.BytesIO()
    Image.fromarray(sheet, "RGBA").save(buf, format="PNG", optimize=False)
    text = json.dumps(manifest, ensure_ascii=False, indent=1) + "\n"
    return buf.getvalue(), text, sheet


def main():
    png, text, sheet = render()
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        png2, text2, sheet2 = render()
        if text != text2 or not np.array_equal(sheet, sheet2):
            print("report_icons: not deterministic")
            return 1
        try:
            with open(os.path.join(ASSETS, MANIFEST), encoding="utf-8") as f:
                on_disk = f.read()
            disk = np.asarray(Image.open(os.path.join(ASSETS, PNG)).convert("RGBA"))
        except OSError as e:
            print("report_icons: %s" % e)
            return 1
        if on_disk != text or disk.shape != sheet.shape or not np.array_equal(disk, sheet):
            print("report_icons: the files on disk are not the generator's (run it)")
            return 1
        print("report_icons: ok")
        return 0
    os.makedirs(os.path.dirname(os.path.join(ASSETS, PNG)), exist_ok=True)
    with open(os.path.join(ASSETS, PNG), "wb") as f:
        f.write(png)
    with open(os.path.join(ASSETS, MANIFEST), "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote assets/%s and assets/%s" % (PNG, MANIFEST))
    return 0


if __name__ == "__main__":
    sys.exit(main())
