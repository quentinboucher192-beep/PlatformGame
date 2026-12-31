#!/usr/bin/env python3
"""The drawings of the Otherworld's film, « L'OUTREMONDE » (docs/OUTREMONDE_ANTICHAMBRE.md § 4 and § 7).

    python3 tools/assetgen/environment/story_outremonde.py                      # the game's sheets (assets/)
    python3 tools/assetgen/environment/story_outremonde.py --scale 4 --out DIR  # the same drawings 4 times finer
    python3 tools/assetgen/environment/story_outremonde.py --review FILE.png    # a contact sheet, nothing written in assets/

The film's thread is the luminous sap: it leaves the Threshold and lights the world room by room.

  coupe  (640 x 360)        the world in section, unlit: its real rooms taken in the roots, the ceiling above them and
                            the abyss under them. A still picture, always covered by the sap.
  seve   (640 x 360, 6 + 4) the sap and the lit windows, in the same frame, transparent: « allume » (6 frames at 1.7 a
                            second, once: the light gains the ranks), « bat » (4 frames at 4 a second, looping).
  voute  (560 x 300, 4)     a frame of roots, leaves and a ledge in front of everything, transparent: « idle » (4 frames
                            at 3 a second: the leaves move).

THE SECTION COMES FROM THE REAL ROOMS: data/outremonde/outremonde.json, metadata.outremonde.rooms, but those of kind
« cachee » (rock in their place, as on the pause's map). A room covers the cells (x // 1152, y // 640) of its rect; a
cell is drawn 50 x 36 pixels (12 x 7 cells = 600 x 252, centred; when the world grows the cell shrinks to fit). The
Threshold is golden, the other rooms a dull green. The veins of sap follow the grid from the Threshold: they are
decoration, they do not claim to show the passages. A room's rank is its distance in cells to the Threshold, spread
over the six frames of « allume ». RUN IT AGAIN WHEN THE WORLD GROWS (then tools/levelgen/outremonde_film.py).

Also written: assets/animations/stories/outremonde_anneau.json and outremonde_poussiere.json, two animation files (one
frame each, the point at the centre) over the EXISTING pictures ui/map/portal_ring.png and ui/map/portal_dust.png, so
that the film can turn them (a scene only turns a sprite, never a plain picture). No picture of the game is changed.

Original pixel art: Sylvanox's palette darkened, the portal's violet (#c8a0ff), the green of the luminous sap (#8fe8a0),
the Threshold's gold (#f2c36b). The ×K versions (story_pyrrhax_layers.Fine: K x SS samples a pixel, smooth gradients
instead of ordered dithering, then reduced by SS) are proposed on the site, never in the repository. Deterministic.
"""
import argparse
import json
import math
import os
import sys
from collections import deque

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import story_pyrrhax_layers as PL  # noqa: E402
import story_stage as S  # noqa: E402

BOSS = "outremonde"
WORLD = os.path.join(REPO, "data", "outremonde", "outremonde.json")
CW, CH = 640, 360        # the section and the sap
VW, VH = 560, 300        # the vault
CELL = (1152, 640)       # a cell of the world, in its pixels
GRID = (600, 252)        # the room the cells have in the section
ALLUME, BAT, FEUILLES = 6, 4, 4
LEDGE_Y = 251.0          # the top of the vault's ledge (where Nova stands), in its pixels
LEDGE_X = (18.0, 214.0)  # from … to …
TAU = 2 * math.pi

GREEN, GOLD, VIOLET = "#8fe8a0", "#f2c36b", "#c8a0ff"
ROCK = ["#050b0a", "#07110f", "#0a1815", "#0e211c", "#132b24"]
STRATA = ["#04090a", "#060e0e", "#091513"]
ROOM = ["#07120f", "#0a1a15", "#0e231c", "#122d24", "#17382c"]
SEUIL = ["#17110a", "#231a0d", "#302411", "#3f2f16", "#4f3c1c"]
ANTRE = ["#050a0a", "#070f0e", "#0a1513", "#0d1b18"]
ABYSS = ["#04030a", "#070512", "#0c081c", "#130c2a", "#1c1238"]
BARK = ["#120d0e", "#1e1516", "#2b1d1a", "#3e2a24", "#55392e"]


def rgb(h):
    return PL.rgb(h)


# =================================================================== the world
def world():
    """The rooms shown (every one but the hidden), each with the cells it covers, its place in the section and its rank
    (its distance in cells to the Threshold); the cells' tree from the Threshold (the veins follow it)."""
    index = os.path.join(os.path.dirname(WORLD), "monde.json")  # grand monde step 5: every file of the world, one frame
    files = [os.path.join(REPO, "data", f["fichier"]) for f in json.load(open(index, encoding="utf-8"))["fichiers"]] if os.path.isfile(index) else [WORLD]
    rooms = []
    for r in [r for f in files for r in json.load(open(f, encoding="utf-8"))["metadata"]["outremonde"]["rooms"]]:
        if r.get("kind") == "cachee":
            continue
        x, y, w, h = r["rect"]
        rooms.append(dict(id=r["id"], kind=r.get("kind", "salle"), c0=(x // CELL[0], y // CELL[1]),
                          c1=((x + w - 1) // CELL[0], (y + h - 1) // CELL[1])))
    ox, oy = min(r["c0"][0] for r in rooms), min(r["c0"][1] for r in rooms)
    nx, ny = max(r["c1"][0] for r in rooms) - ox + 1, max(r["c1"][1] for r in rooms) - oy + 1
    k = -(-ny // GRID[1]) if ny > CH else 1  # past CH rows of cells (the Conduits' suite, 2.247): k rows in one row of pixels
    if k > 1:
        for r in rooms:
            r["c0"], r["c1"] = (r["c0"][0], oy + (r["c0"][1] - oy) // k), (r["c1"][0], oy + (r["c1"][1] - oy) // k)
        ny = -(-ny // k)
    # shortcut: at least a pixel per cell, so a world taller than GRID (2.245: 285 rows, 2.246: 346) overflows into the margin; past CH rows, rows are merged above.
    cw, ch = max(1, min(50, GRID[0] // nx)), max(1, min(36, GRID[1] // ny))
    gx, gy = (CW - nx * cw) // 2, (CH - ny * ch) // 2
    owner = {}
    for r in rooms:
        r["c0"], r["c1"] = (r["c0"][0] - ox, r["c0"][1] - oy), (r["c1"][0] - ox, r["c1"][1] - oy)
        r["cells"] = [(cx, cy) for cy in range(r["c0"][1], r["c1"][1] + 1) for cx in range(r["c0"][0], r["c1"][0] + 1)]
        r["rect"] = (gx + r["c0"][0] * cw, gy + r["c0"][1] * ch, gx + (r["c1"][0] + 1) * cw, gy + (r["c1"][1] + 1) * ch)
        for c in r["cells"]:
            owner[c] = r
    seuil = next(r for r in rooms if r["kind"] == "seuil")
    # The ranks: through the cells of the rooms, from the Threshold's.
    rank, parent = {c: 0 for c in seuil["cells"]}, {}
    todo = deque(sorted(seuil["cells"]))
    while todo:
        c = todo.popleft()
        for d in ((0, 1), (-1, 0), (1, 0), (0, -1)):
            n = (c[0] + d[0], c[1] + d[1])
            if n in owner and n not in rank:
                rank[n] = rank[c] + (0 if owner[n] is owner[c] else 1)
                parent[n] = c
                todo.append(n)
    far = max(rank.values())
    for r in rooms:  # a room nothing reaches (none today): by its distance on the grid
        r["rank"] = min((rank[c] for c in r["cells"] if c in rank),
                        default=min(far, abs(r["c0"][0] - seuil["c0"][0]) + abs(r["c0"][1] - seuil["c0"][1])))
    edges = [(parent[c], c) for c in sorted(parent) if owner[c] is not owner[parent[c]]]
    return dict(rooms=rooms, seuil=seuil, cell=(cw, ch), origin=(gx, gy), size=(nx, ny), edges=edges, owner=owner,
                ranks=max(r["rank"] for r in rooms),
                box=(gx, gy, gx + nx * cw, gy + ny * ch))


def centre(wd, cell):
    return (wd["origin"][0] + (cell[0] + 0.5) * wd["cell"][0], wd["origin"][1] + (cell[1] + 0.5) * wd["cell"][1])


def frame_of(wd, rank):
    """The frame of « allume » a room of that rank lights at (0: the Threshold alone)."""
    return 0 if rank <= 0 else 1 + ((rank - 1) * (ALLUME - 1)) // max(1, wd["ranks"])


def room_centre(room):
    x0, y0, x1, y1 = room["rect"]
    return ((x0 + x1) / 2.0, (y0 + y1) / 2.0)


# =================================================================== the drawing kit (pixels, R samples each)
def canvas(w, h):
    """A transparent picture: (h, w, 4) floats, colours 0..255 (not multiplied), alpha 0..1."""
    return np.zeros((h * PL.Fine.R, w * PL.Fine.R, 4), np.float32)


def window(out, x0, y0, x1, y1):
    """The part of `out` over the pixels [x0, x1) x [y0, y1): (view, yy, xx), the samples' places in pixels."""
    R = PL.Fine.R
    h, w = out.shape[0] // R, out.shape[1] // R
    x0, y0, x1, y1 = max(0, int(math.floor(x0))), max(0, int(math.floor(y0))), min(w, int(math.ceil(x1))), min(h, int(math.ceil(y1)))
    if x1 <= x0 or y1 <= y0:
        return None
    yy, xx = np.mgrid[y0 * R:y1 * R, x0 * R:x1 * R].astype(np.float32)
    return out[y0 * R:y1 * R, x0 * R:x1 * R], (yy + 0.5) / R - 0.5, (xx + 0.5) / R - 0.5


def over(view, a, col):
    """`col` laid over `view` with the cover `a` (0..1, an array or a number)."""
    a = np.clip(np.broadcast_to(np.asarray(a, np.float32), view.shape[:2]), 0.0, 1.0)
    if view.shape[2] == 3:
        view[...] = view * (1 - a[..., None]) + np.asarray(col, np.float32)[:3] * a[..., None]
        return
    under = view[..., 3] * (1 - a)
    total = a + under
    view[..., :3] = (np.asarray(col, np.float32)[:3] * a[..., None] + view[..., :3] * under[..., None]) / np.maximum(total, 1e-6)[..., None]
    view[..., 3] = total


def finish(img):
    """A float picture -> bytes (reduced by SS on the ×K versions)."""
    out = np.zeros(img.shape, np.uint8)
    out[..., :3] = np.clip(img[..., :3] + 0.5, 0, 255)
    if img.shape[2] == 4:
        out[..., 3] = np.clip(img[..., 3] * 255.0 + 0.5, 0, 255)
        out[out[..., 3] == 0, :3] = 0
    return PL.down(out)


_LATTICE = {}


def noise(xx, yy, seed, scale):
    """Smooth noise in 0..1 (a lattice of 64 x 64 values `scale` pixels apart, wrapped): the same at every R."""
    if seed not in _LATTICE:
        _LATTICE[seed] = np.random.default_rng(seed).random((64, 64)).astype(np.float32)
    lat = _LATTICE[seed]
    x, y = np.asarray(xx, np.float32) / scale, np.asarray(yy, np.float32) / scale
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - x0, y - y0
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a, b = lat[y0 % 64, x0 % 64], lat[y0 % 64, (x0 + 1) % 64]
    c, d = lat[(y0 + 1) % 64, x0 % 64], lat[(y0 + 1) % 64, (x0 + 1) % 64]
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy


def fbm(xx, yy, seed, scale):
    return (noise(xx, yy, seed, scale) * 0.55 + noise(xx, yy, seed + 1, scale / 2.3) * 0.3 + noise(xx, yy, seed + 2, scale / 5.1) * 0.15)


def box(xx, yy, x0, y0, x1, y1, r):
    """The distance to a rounded box (negative inside)."""
    qx = np.abs(xx - (x0 + x1) / 2.0) - (x1 - x0) / 2.0 + r
    qy = np.abs(yy - (y0 + y1) / 2.0) - (y1 - y0) / 2.0 + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def edge(d, lo, hi):
    """1 where lo <= d < hi (hard at ×1; one sample of softness on the ×K versions comes from the reduction)."""
    return ((d >= lo) & (d < hi)).astype(np.float32)


def line(out, pts, col, r=0.5, alpha=1.0):
    for p, q in zip(pts, pts[1:]):
        PL.stroke(out, p, q, col, r, alpha)


def wobbly(rng, p, q, sway, step=6.0):
    """A path from p to q that sways (a root, a vein)."""
    n = max(2, int(math.hypot(q[0] - p[0], q[1] - p[1]) / step))
    nx_, ny_ = -(q[1] - p[1]), q[0] - p[0]
    ln = math.hypot(nx_, ny_) or 1.0
    pts = []
    for i in range(n + 1):
        u = i / n
        off = float(rng.uniform(-sway, sway)) * math.sin(math.pi * u) ** 0.5 if 0 < i < n else 0.0
        pts.append((p[0] + (q[0] - p[0]) * u + nx_ / ln * off, p[1] + (q[1] - p[1]) * u + ny_ / ln * off))
    return pts


# =================================================================== a room and what is in it
INSET, ROUND = 3.0, 5.0


def cavity(room, xx, yy):
    """The distance to the room's hollow (its walls of roots are INSET pixels thick; its edge is uneven)."""
    x0, y0, x1, y1 = room["rect"]
    seed = 300 + (room["c0"][0] * 31 + room["c0"][1] * 17) % 50
    pl, pt, pr, pb = np.random.default_rng(500 + room["c0"][0] * 37 + room["c0"][1] * 11).uniform(INSET - 0.6, INSET + 1.6, 4)
    return box(xx, yy, x0 + pl, y0 + pt, x1 - pr, y1 - pb, ROUND) + (noise(xx, yy, seed, 5.0) - 0.5) * 2.2


def furniture(room):
    """What a room holds, the same unlit (the section) and lit (the sap): its floor, its ledges, the roots hanging from
    its ceiling, its lanterns."""
    x0, y0, x1, y1 = room["rect"]
    rng = np.random.default_rng(7000 + room["c0"][0] * 101 + room["c0"][1] * 13)
    w = x1 - x0
    f = dict(floor=y1 - INSET - float(rng.uniform(6.0, 7.5)), ledges=[], roots=[], lamps=[], seed=int(rng.integers(1, 10000)))
    n = int(rng.integers(1, 3)) + (2 if w > 60 else 0)
    for k in range(n):
        lx = x0 + 8 + (w - 16) * (k + float(rng.uniform(0.15, 0.85))) / n
        ly = y0 + float(rng.uniform(11.0, max(11.0, y1 - y0 - 13.0)))
        ledge = (lx - float(rng.uniform(3, 6)), lx + float(rng.uniform(3, 6)), round(ly))
        if y1 - y0 >= 24:  # 2.200.0: a world of 23 x 13 cells leaves a room 19 pixels high, its floor and roots only
            f["ledges"].append(ledge)
    for k in range(int(rng.integers(2, 4)) + (2 if w > 60 else 0)):
        f["roots"].append((x0 + float(rng.uniform(7, w - 7)), float(rng.uniform(3.0, 8.0)), float(rng.uniform(-1.5, 1.5))))
    if room["kind"] == "seuil":
        f["lamps"] = [(x0 + w * 0.30, f["floor"] - 9.0), (x0 + w * 0.62, f["floor"] - 11.0), (x0 + w * 0.84, f["floor"] - 6.0)]
        f["stall"] = x0 + w * 0.30
        f["beacon"] = x0 + w * 0.62
    elif room["kind"] == "sanctuaire":
        f["lamps"] = [((x0 + x1) / 2.0, f["floor"] - 8.0)]
    elif room["kind"] == "gardien":
        f["lamps"] = []
    else:
        for a, b, y in f["ledges"][:2]:
            if rng.random() < 0.75:
                f["lamps"].append((round((a + b) / 2.0) + 0.0, y - 2.0))
        if not f["lamps"] or rng.random() < 0.5:
            f["lamps"].append((x0 + float(rng.uniform(9, w - 9)), f["floor"] - 2.0))
    return f


# =================================================================== coupe: the world in section, unlit
def coupe(wd=None):
    wd = wd or world()
    R = PL.Fine.R
    yy, xx = PL.grid(CH, CW)
    bx0, by0, bx1, by1 = wd["box"]
    # The rock: darker towards the edges of the picture, strata in the ceiling.
    n = fbm(xx, yy, 11, 46.0)
    vign = np.clip(1.0 - np.hypot((xx - CW / 2) / (CW * 0.62), (yy - (by0 + by1) / 2) / (CH * 0.62)) ** 2.2, 0, 1)
    out = PL.ramp(0.12 + 0.62 * n * (0.45 + 0.55 * vign), ROCK).astype(np.float32)
    lines = np.sin((yy + 9.0 * noise(xx, yy, 21, 60.0)) * 0.9) * 0.5 + 0.5
    top = np.clip((by0 - 2.0 - yy) / 14.0, 0, 1)
    over(out, top * 0.75, [0, 0, 0])
    out[...] = np.where((top > 0.02)[..., None], out * 0.4 + PL.ramp(0.15 + 0.7 * lines * (0.3 + 0.7 * n), STRATA) * 0.6, out)
    # The abyss under the world: the rock ends on a torn edge, a violet mist far below.
    lip = by1 + 9.0 + 12.0 * noise(xx, yy * 0.0, 31, 28.0) + 5.0 * noise(xx, yy * 0.0, 32, 7.0)
    deep = np.clip((yy - lip) / max(1.0, CH - by1 - 14.0), 0, 1)
    mist = noise(xx + 40.0, yy * 2.2, 33, 44.0)
    ab = PL.ramp(0.08 + 0.9 * np.clip(deep * 1.25, 0, 1) * (0.55 + 0.45 * mist), ABYSS).astype(np.float32)
    out[...] = np.where((yy >= lip)[..., None], ab, out)
    over(out, edge(yy - lip, -1.0, 0.0) * 0.7, rgb("#132b24"))

    # Cracks and stones in the rock, a few specks of crystal.
    cr = np.abs(noise(xx, yy, 23, 13.0) - 0.5)
    over(out, ((cr < 0.022) & (yy < lip)) * 0.5, rgb("#030706"))
    stone = (noise(xx, yy, 25, 6.0) > 0.74) & (noise(xx, yy, 26, 30.0) > 0.45) & (yy < lip)
    over(out, stone * 0.5, rgb("#16302a"))
    img = np.concatenate([out, np.ones(out.shape[:2] + (1,), np.float32)], -1)
    rng = np.random.default_rng(27)
    for k in range(70):
        PL.dots(img, [(float(rng.uniform(2, CW - 2)), float(rng.uniform(2, by1 + 6)))], rgb("#2f6a5a" if k % 4 else "#5a4a8a"), 0.5, alpha=1.0)

    # The roots of a tree far above: they fan out under the ceiling, come down through the whole world (the rooms are
    # taken in them) and hang into the abyss; thinner ones branch from them.
    rng = np.random.default_rng(41)
    cw, ch = wd["cell"]
    nx, ny = wd["size"]
    strands = []  # (points, radius at its start, radius at its end)
    mains = nx + 1
    for i in range(mains):
        u = i / (mains - 1.0)
        sx = CW / 2.0 + (u - 0.5) * 150.0 + float(rng.uniform(-5, 5))
        ex = bx0 + u * (bx1 - bx0) + float(rng.uniform(-6, 6))
        pts = [(sx, -2.0), ((sx * 0.55 + ex * 0.45), by0 * 0.45), (ex * 0.9 + sx * 0.1, by0 - 3.0)]
        x = ex
        y = float(by0)
        end = by1 + float(rng.uniform(12, 46))
        while y < end:
            y += float(rng.uniform(9, 15))
            x += float(rng.uniform(-3.2, 3.2)) + (ex - x) * 0.25
            pts.append((x, min(y, end)))
        strands.append((pts, float(rng.uniform(2.4, 3.4)), 0.7))
        for b_ in range(int(rng.integers(3, 6))):  # its branches
            j = int(rng.integers(3, len(pts) - 1))
            px, py = pts[j]
            side = -1.0 if rng.random() < 0.5 else 1.0
            ln = float(rng.uniform(14, 44))
            strands.append((wobbly(rng, (px, py), (px + side * ln, py + float(rng.uniform(4, 22))), 2.2, 5.0), 1.1, 0.5))
    for k in range(20):  # the hair of roots under the world
        x = float(rng.uniform(bx0 + 4, bx1 - 4))
        y0 = by1 + float(rng.uniform(2, 12))
        strands.append((wobbly(rng, (x, y0), (x + float(rng.uniform(-7, 7)), y0 + float(rng.uniform(10, 36))), 2.0, 5.0), 0.7, 0.5))
    for k in range(16):  # and from the ceiling
        x = float(rng.uniform(6, CW - 6))
        strands.append((wobbly(rng, (x, 0.0), (x + float(rng.uniform(-10, 10)), float(rng.uniform(10, max(11.0, by0 - 6.0)))), 2.4, 5.0), 1.1, 0.5))  # 2.246: the world reaches the top

    def taper(pts, r0, r1, col, grow=0.0, shift=(0.0, 0.0)):
        n_ = max(1, len(pts) - 1)
        for q, (a_, b_) in enumerate(zip(pts, pts[1:])):
            r = r0 + (r1 - r0) * q / n_ + grow
            if r >= 0.45:
                PL.stroke(img, (a_[0] + shift[0], a_[1] + shift[1]), (b_[0] + shift[0], b_[1] + shift[1]), col, r, 1.0)

    for pts, r0, r1 in strands:
        taper(pts, r0, r1, rgb(BARK[0]), grow=0.9)
    for pts, r0, r1 in strands:
        taper(pts, r0, r1, rgb(BARK[2]))
    for pts, r0, r1 in strands:
        if r0 >= 2.0:
            taper(pts, r0 - 1.3, r1 - 1.3, rgb(BARK[3]), shift=(-0.7, -0.3))

    # The rooms: hollows in the roots, a dull green (the Threshold a dull gold, the lair darker).
    for room in wd["rooms"]:
        x0, y0, x1, y1 = room["rect"]
        view, wy, wx = window(img, x0, y0, x1, y1)
        d = cavity(room, wx, wy)
        f = furniture(room)
        pal = SEUIL if room["kind"] == "seuil" else ANTRE if room["kind"] == "gardien" else ROOM
        cx, cy = room_centre(room)
        t = 0.2 + 0.5 * np.clip(1.0 - np.hypot((wx - cx) / (x1 - x0), (wy - cy) / (y1 - y0)) * 1.7, 0, 1) + 0.3 * noise(wx, wy, f["seed"], 9.0)
        inside = (d < 0).astype(np.float32)
        over(view, inside, [0, 0, 0])
        view[..., :3] = np.where((d < 0)[..., None], PL.ramp(t, pal), view[..., :3])
        over(view, edge(d, -1.2, 0.0) * (wy < cy) * 0.55, rgb("#020505"))          # the ceiling's shadow
        over(view, edge(d, 0.0, 2.6), rgb(BARK[2]))                                 # its rind of roots
        over(view, edge(d, 1.6, 2.6) * ((wy < cy) | (noise(wx, wy, f["seed"] + 5, 4.0) > 0.6)), rgb(BARK[3]))
        over(view, edge(d, 0.0, 0.9), rgb(BARK[0]))
        over(view, edge(d, 2.6, 3.6) * 0.6, rgb("#030706"))
        ground = (wy >= f["floor"] + 1.2 * (noise(wx, wy * 0.0, f["seed"] + 3, 6.0) - 0.5)) & (d < 0)
        soil, grass = (("#3a2c16", "#6b5428") if room["kind"] == "seuil" else ("#0c1a15", "#17302a") if room["kind"] == "gardien"
                       else ("#10241c", "#24483a"))
        over(view, ground.astype(np.float32), rgb(soil))
        over(view, (ground & ~np.roll(ground, R, axis=0)).astype(np.float32), rgb(grass))
    for room in wd["rooms"]:
        f = furniture(room)
        x0, y0, x1, y1 = room["rect"]
        gold = room["kind"] == "seuil"
        for rx, ln, lean in f["roots"]:
            line(img, [(rx, y0 + INSET), (rx + lean, y0 + INSET + ln)], rgb(BARK[2]), 0.5)
        if room["kind"] == "gardien":  # a knot of roots, nothing else: what lives here is not shown
            cx, cy = room_centre(room)
            for k in range(7):
                a = TAU * k / 7.0
                line(img, wobbly(np.random.default_rng(90 + k), (cx, f["floor"] - 6.0), (cx + math.cos(a) * 20.0, f["floor"] - 6.0 + math.sin(a) * 8.0), 1.2),
                     rgb(BARK[1]), 1.1)
            continue
        for a, b, y in f["ledges"]:
            line(img, [(a, y), (b, y)], rgb("#4f3c1c" if gold else "#1c3a2e"), 0.5)
        if gold:  # Lumen's stall (its striped awning) and a beacon, unlit
            sx = f["stall"]
            line(img, [(sx - 6, f["floor"] - 1), (sx - 6, f["floor"] - 9)], rgb(BARK[3]), 0.5)
            line(img, [(sx + 6, f["floor"] - 1), (sx + 6, f["floor"] - 9)], rgb(BARK[3]), 0.5)
            line(img, [(sx - 5, f["floor"] - 3), (sx + 5, f["floor"] - 3)], rgb(BARK[4]), 1.0)
            for k in range(-7, 8):
                PL.dots(img, [(sx + k, f["floor"] - 10), (sx + k, f["floor"] - 11)], rgb("#5a3a5a" if (k // 2) % 2 else "#7a6230"), alpha=1.0)
            bxn = f["beacon"]
            line(img, [(bxn, f["floor"] - 1), (bxn, f["floor"] - 10)], rgb("#6b5428"), 0.5)
        if room["kind"] == "sanctuaire":  # a crystal on its stone, asleep
            cx = (x0 + x1) / 2.0
            line(img, [(cx - 3, f["floor"] - 1), (cx + 3, f["floor"] - 1)], rgb("#2a3a3a"), 1.0)
            for k, hw in enumerate((0, 1, 2, 1, 0)):
                line(img, [(cx - hw, f["floor"] - 10 + k), (cx + hw, f["floor"] - 10 + k)], rgb("#2f5a66"), 0.5)
        for lx, ly in f["lamps"]:
            PL.dots(img, [(lx, ly)], rgb("#6b5428" if gold else "#35584a"), 0.7, alpha=1.0)
    return finish(img)[..., :3]


# =================================================================== seve: the sap and the lit windows
def seve(wd, lit, pulse):
    """One frame of the sap. `lit`: {room id: brightness 0..1.3} of the rooms it has reached (more than 1: just lit);
    `pulse`: the beat of the veins between them (0..1 by rank)."""
    R = PL.Fine.R
    img = canvas(CW, CH)
    green, pale, deepg = rgb(GREEN), rgb("#eafff4"), rgb("#2fb98a")
    gold, palegold, deepgold = rgb(GOLD), rgb("#fff2b0"), rgb("#e08a2c")
    rooms = {r["id"]: r for r in wd["rooms"]}
    # The veins between the cells of two lit rooms (through the wall of roots between them).
    rng = np.random.default_rng(53)
    for a, b in wd["edges"]:
        ra, rb = wd["owner"][a], wd["owner"][b]
        path = wobbly(rng, centre(wd, a), centre(wd, b), 1.2, 5.0)
        if ra["id"] not in lit or rb["id"] not in lit:
            continue
        k = pulse(rb["rank"])
        line(img, path, deepg, 2.2, 0.35 + 0.25 * k)
        line(img, path, green, 1.2, 0.75 + 0.25 * k)
        if k > 0.5:
            line(img, path, pale, 0.5, 1.0)
    for rid, b in lit.items():
        room = rooms[rid]
        x0, y0, x1, y1 = room["rect"]
        f = furniture(room)
        seuil = room["kind"] == "seuil"
        c_main, c_pale, c_deep = (gold, palegold, deepgold) if seuil else (green, pale, deepg)
        k = pulse(room["rank"])
        view, wy, wx = window(img, x0 - 5, y0 - 5, x1 + 5, y1 + 5)
        d = cavity(room, wx, wy)
        # The sap runs in the wall round the room: a halo, a bright line, its core.
        dim = 0.55 if room["kind"] == "gardien" else 1.0
        over(view, edge(d, 0.0, 4.2) * (0.20 + 0.16 * k) * min(1.0, b) * dim, c_deep)
        over(view, edge(d, 0.9, 2.4) * (0.62 + 0.38 * k) * min(1.0, b) * dim, c_main)
        if k > 0.75 or b > 1.0:
            over(view, edge(d, 1.3, 2.0) * dim, c_pale)
        # Inside: nothing of the veins, then its air lit from its lanterns (the section stays readable under it).
        inside = d < 0
        view[inside] = 0.0
        cx, cy = room_centre(room)
        fall = 0.14 + 0.05 * k + 0.0 * wx
        for lx, ly in f["lamps"]:  # lit from its lanterns
            fall = np.maximum(fall, 0.14 + (0.44 + 0.08 * k) * np.clip(1.0 - np.hypot(wx - lx, (wy - ly) * 1.25) / 19.0, 0, 1) ** 1.3)
        air = min(1.0, b) * fall
        if R == 1:  # a few flat steps, dithered
            air = (np.floor(air * 6.0 + PL.bayer(*air.shape)) / 6.0).astype(np.float32)
        over(view, inside * air, c_main if not seuil else rgb("#f7b548"))
        if b > 1.0:  # just reached: a white breath
            over(view, inside * (b - 1.0) * 0.85, c_pale)
        ground = (wy >= f["floor"] + 1.2 * (noise(wx, wy * 0.0, f["seed"] + 3, 6.0) - 0.5)) & inside
        over(view, (ground & ~np.roll(ground, R, axis=0)) * (0.85 * min(1.0, b)), c_main)
        if room["kind"] == "gardien":
            continue
        for a_, b_, y in f["ledges"]:
            line(img, [(a_, y), (b_, y)], rgb("#c9963c") if seuil else rgb("#3fbf86"), 0.5, 0.95 * min(1.0, b))
        if seuil:
            sx = f["stall"]
            for q in range(-7, 8):
                PL.dots(img, [(sx + q, f["floor"] - 10), (sx + q, f["floor"] - 11)], rgb("#c8a0ff" if (q // 2) % 2 else "#f2c36b"), alpha=1.0)
            line(img, [(sx - 5, f["floor"] - 3), (sx + 5, f["floor"] - 3)], rgb("#c49a6c"), 1.0)
            line(img, [(f["beacon"], f["floor"] - 1), (f["beacon"], f["floor"] - 10)], rgb("#fff2b0"), 0.5)
        if room["kind"] == "sanctuaire":
            mx = (x0 + x1) / 2.0
            for q, hw in enumerate((0, 1, 2, 1, 0)):
                line(img, [(mx - hw, f["floor"] - 10 + q), (mx + hw, f["floor"] - 10 + q)], rgb("#a9f4ff" if q < 2 else "#57d0e8"), 0.5)
        for i, (lx, ly) in enumerate(f["lamps"]):
            on = min(1.0, b) * (1.0 if (k > 0.3 or i % 2 == 0) else 0.7)
            v2 = window(img, lx - 3, ly - 3, lx + 4, ly + 4)
            if v2 is not None:
                vv, ly2, lx2 = v2
                dd = np.hypot(lx2 - lx, ly2 - ly)
                over(vv, (dd < 2.4) * (cavity(room, lx2, ly2) < 0) * 0.45 * on, c_main)
            PL.dots(img, [(lx, ly)], c_pale, 0.7, alpha=on)
    return finish(img)


def seve_frames(wd=None):
    """(« allume », « bat »): the light gains the ranks from the Threshold, then beats."""
    wd = wd or world()
    allume = []
    for k in range(ALLUME):
        lit = {}
        for r in wd["rooms"]:
            at = frame_of(wd, r["rank"])
            if at <= k:
                lit[r["id"]] = 1.3 if (at == k and k > 0) else 1.0
        allume.append(seve(wd, lit, lambda rank: 0.5))
    bat = []
    for j in range(BAT):
        lit = {r["id"]: 1.0 for r in wd["rooms"]}
        bat.append(seve(wd, lit, lambda rank, j=j: 0.5 + 0.5 * math.cos(TAU * (j / BAT - rank / 4.0))))
    return allume, bat


# =================================================================== voute: the frame of roots in front
def voute_masks():
    """The roots of the vault (the same in every frame): its mask and its shades."""
    yy, xx = PL.grid(VH, VW)
    u = (xx - VW / 2.0) / (VW / 2.0)
    wob = (fbm(xx, yy, 61, 30.0) - 0.5)
    arch = 16.0 + 40.0 * np.abs(u) ** 2.4 + 16.0 * wob + 5.0 * (noise(xx, yy * 0.0, 64, 9.0) - 0.5)
    side = 16.0 + 30.0 * (np.abs(yy - VH * 0.52) / (VH * 0.5)) ** 2.0 + 14.0 * (fbm(yy, xx * 0.0 + 7.0, 67, 34.0) - 0.5)
    left, right = xx < side, xx > VW - 1 - (side + 6.0 * (noise(yy, xx * 0.0, 69, 20.0) - 0.5))
    # The ledge: flat on top (Nova and a beacon stand on it), its end rounded, roots under it.
    end = LEDGE_X[1] + 10.0
    drop = np.clip((xx - (end - 26.0)) / 26.0, 0, 1) ** 2.2 * 60.0
    ledge = (yy >= LEDGE_Y + drop) & (xx < end + 4.0 * (noise(yy, xx * 0.0, 71, 6.0) - 0.5))
    floor = yy >= VH - 9.0 - 12.0 * np.clip((xx - 400.0) / 160.0, 0, 1) ** 1.6 - 5.0 * noise(xx, yy * 0.0, 73, 16.0)
    mask = (yy < arch) | left | right | ledge | floor
    return mask, ledge, yy, xx


def voute(k, n=FEUILLES, parts=None):
    mask, ledge, yy, xx = parts or voute_masks()
    R = PL.Fine.R
    img = canvas(VW, VH)
    grain = fbm(xx * 0.5, yy, 81, 18.0)
    fibre = np.sin((xx * 0.9 + yy * 0.35 + 22.0 * noise(xx, yy, 82, 40.0)) * 0.8) * 0.5 + 0.5
    body = PL.ramp(0.08 + 0.5 * grain + 0.3 * fibre * grain, ["#07050c", "#0c0914", "#130f1c", "#1c1626", "#261d30"]).astype(np.float32)
    img[..., :3] = body
    img[..., 3] = mask
    # Lit from the world behind it: the edges that face the opening take its green.
    inner = mask.copy()
    for s in range(1, R + 1):
        inner &= np.roll(mask, s, 0) & np.roll(mask, -s, 0) & np.roll(mask, s, 1) & np.roll(mask, -s, 1)
    rim = mask & ~inner
    rim[:R], rim[-R:], rim[:, :R], rim[:, -R:] = False, False, False, False
    inner2 = inner.copy()
    for s in range(1, 2 * R + 1):
        inner2 &= np.roll(inner, s, 0) & np.roll(inner, -s, 0) & np.roll(inner, s, 1) & np.roll(inner, -s, 1)
    over(img[..., :3], (inner & ~inner2) * 0.6, rgb("#173a30"))
    over(img[..., :3], rim * 1.0, rgb("#2f7a5c"))
    over(img[..., :3], (rim & (noise(xx, yy, 83, 5.0) > 0.55)) * 1.0, rgb("#6fd58a"))
    # The moss of the ledge, its small lights.
    top = ledge & ~np.roll(ledge, R, axis=0) & (xx < LEDGE_X[1] - 6.0)
    over(img[..., :3], top * 1.0, rgb("#2f9a5c"))
    over(img[..., :3], (np.roll(top, R, axis=0) & mask) * 0.8, rgb("#1f6b45"))
    rng = np.random.default_rng(85)
    for i in range(34):  # blades of grass, bending with the leaves
        x = float(rng.uniform(4.0, LEDGE_X[1] - 10.0))
        h = float(rng.uniform(2.0, 5.5))
        sway = math.sin(TAU * (k / n + float(rng.uniform(0, 1)))) * 0.9
        if 70.0 < x < 186.0 and h > 3.0:  # short where Nova and the beacon stand
            h = 2.2
        line(img, [(x, LEDGE_Y), (x + sway * 0.4, LEDGE_Y - h * 0.5), (x + sway, LEDGE_Y - h)], rgb("#2f9a5c" if i % 3 else "#6fd58a"), 0.5)
    for i in range(7):  # mushrooms of light on its side and on the trunks
        x, y = [(30, 268), (72, 281), (150, 272), (9, 150), (548, 118), (540, 212), (500, 289)][i]
        line(img, [(x, y), (x, y - 3)], rgb("#cfe8c0"), 0.5)
        line(img, [(x - 1.5, y - 4), (x + 1.5, y - 4)], rgb(VIOLET if i % 2 else GREEN), 1.0)
    # The vines hanging from the arch, their leaves moving.
    rng = np.random.default_rng(87)
    for i in range(15):
        x = float(rng.uniform(26.0, VW - 26.0))
        if 232.0 < x < 328.0:  # none over the very middle: the Threshold is under it
            x += 100.0 if x > 280.0 else -100.0
        uu = (x - VW / 2.0) / (VW / 2.0)
        y0 = 10.0 + 38.0 * abs(uu) ** 2.4
        ln = float(rng.uniform(22.0, 70.0)) * (0.6 + 0.6 * abs(uu))
        if 120.0 < x < 440.0:  # short over the middle: the title is written there
            ln = min(ln, 30.0)
        ph = float(rng.uniform(0, 1))
        amp = float(rng.uniform(1.2, 3.0))
        pts = []
        steps = max(3, int(ln / 5.0))
        for s in range(steps + 1):
            v = s / steps
            pts.append((x + amp * v * v * math.sin(TAU * (k / n + ph)) + 1.5 * math.sin(v * 5.0 + i), y0 + ln * v))
        line(img, pts, rgb("#143d2c"), 0.6)
        for s in range(1, steps + 1):
            px, py = pts[s]
            sgn = -1.0 if (s + i) % 2 else 1.0
            flap = 0.8 * math.sin(TAU * (k / n + ph + 0.13 * s))
            tip = (px + sgn * 4.2, py + 1.6 + flap)
            line(img, [(px, py), ((px + tip[0]) / 2.0, py - 0.6 + flap * 0.5), tip], rgb("#1f6b45"), 1.0)
            line(img, [((px + tip[0]) / 2.0, py - 1.0 + flap * 0.5), tip], rgb("#2f9a5c"), 0.5)
        ex, ey = pts[-1]
        bud = rgb(VIOLET if i % 3 == 0 else GREEN)
        line(img, [(ex, ey), (ex, ey + 1.0)], bud, 1.0)
        PL.dots(img, [(ex, ey + 0.5)], rgb("#ffffff") if (k + i) % n == 0 else bud, 0.5, alpha=1.0)
    return finish(img)


# =================================================================== the sheets
def sheets(wd=None):
    """{name: Sheet} of the sap and the vault (drawn at the current scale)."""
    wd = wd or world()
    allume, bat = seve_frames(wd)
    parts = voute_masks()
    return {
        "seve": S.sheet_from(f"stories/{BOSS}/seve.png", CW, CH, [0, 0],
                             [("allume", allume, dict(fps=1.7, loop=False, next="bat")), ("bat", bat, dict(fps=4, loop=True))]),
        "voute": S.sheet_from(f"stories/{BOSS}/voute.png", VW, VH, [0, 0],
                              [("idle", [voute(k, FEUILLES, parts) for k in range(FEUILLES)], dict(fps=3, loop=True))]),
    }


TURNING = {  # animation files over the map's own pictures, so that the film turns them
    "anneau": ("ui/map/portal_ring.png", "the portal's ring"),
    "poussiere": ("ui/map/portal_dust.png", "the portal's dust"),
}


def turning():
    """{relative path under assets/: animation} of the two pictures the film turns."""
    out = {}
    for name, (texture, _) in TURNING.items():
        w, h = Image.open(os.path.join(S.ASSETS, texture)).size
        out[f"animations/stories/{BOSS}_{name}.json"] = {"texture": texture, "frameWidth": w, "frameHeight": h, "pivot": [w // 2, h // 2],
                                                         "clips": {"idle": {"row": 0, "count": 1, "fps": 1, "loop": True}}}
    return out


def check_sizes(k):
    """The limits of docs/OUTREMONDE_ANTICHAMBRE.md § 7 (×1: 4096 a side and 4 194 304 pixels; ×4: 16 384 and 67 108 864)."""
    side, area = (4096, 4194304) if k == 1 else (4096 * k, 4194304 * k * k)
    for name, (w, h) in {"coupe": (CW, CH), "seve": (CW * max(ALLUME, BAT), CH * 2), "voute": (VW * FEUILLES, VH)}.items():
        assert w * k <= side and h * k <= side and w * h * k * k <= area, (name, w * k, h * k)


def build():
    """The game's sheets and their animation files (assets/); returns the files written."""
    S.chars_path()
    from sheet import save_json, save_png
    check_sizes(1)
    wd = world()
    files = [save_png(Image.fromarray(coupe(wd), "RGB"), f"stories/{BOSS}/coupe.png")]
    for name, sh in sheets(wd).items():
        rel = f"animations/stories/{BOSS}_{name}.json"
        sh.save(rel)
        files += [os.path.join(S.ASSETS, sh.texture), os.path.join(S.ASSETS, rel)]
    for rel, meta in turning().items():
        files.append(save_json(meta, rel))
    return files


def check():
    """Whether assets/ holds this generator's pictures (the rooms of the world as they are now); writes nothing."""
    S.chars_path()
    import numpy as np
    wd = world()
    want = {f"stories/{BOSS}/coupe.png": ("RGB", coupe(wd))}
    for sh in sheets(wd).values():
        want[sh.texture] = ("RGBA", sh.image())
    same = True
    for rel, (mode, px) in want.items():
        try:
            with Image.open(os.path.join(S.ASSETS, rel)) as was:
                ok = np.array_equal(np.asarray(was.convert(mode)), np.asarray(px))
        except OSError:
            ok = False
        print("  %s: %s" % (rel, "up to date" if ok else "DIFFERS from its generator"))
        same = same and ok
    return same


def build_fine(out, k=4, ss=2):
    """The ×K versions under `out` (never in assets/): the pictures alone, their frames are the ×1's."""
    S.chars_path()
    from sheet import Sheet
    check_sizes(k)
    PL.Fine.k, PL.Fine.ss, PL.Fine.R = k, ss, k * ss
    Sheet.SCALE = k
    files = []
    try:
        wd = world()
        folder = os.path.join(out, "stories", BOSS)
        os.makedirs(folder, exist_ok=True)
        Image.fromarray(coupe(wd), "RGB").save(os.path.join(folder, "coupe.png"), optimize=True)
        files.append(os.path.join(folder, "coupe.png"))
        for name, sh in sheets(wd).items():
            p = os.path.join(out, sh.texture)
            Image.fromarray(sh.image(), "RGBA").save(p, optimize=True)
            files.append(p)
    finally:
        PL.Fine.k, PL.Fine.ss, PL.Fine.R = 1, 1, 1
        Sheet.SCALE = 1
    return files


def review(path):
    """A contact sheet: the section, the section under each frame of the sap, the vault over the last."""
    wd = world()
    base = Image.fromarray(coupe(wd), "RGB").convert("RGBA")
    allume, bat = seve_frames(wd)
    parts = voute_masks()
    tiles = [base] + [Image.alpha_composite(base, Image.fromarray(f, "RGBA")) for f in allume + bat]
    last = tiles[-1].copy()
    v = Image.fromarray(voute(0, FEUILLES, parts), "RGBA").resize((int(VW * 1.2), int(VH * 1.2)), Image.NEAREST)
    last.alpha_composite(v, ((CW - v.width) // 2, (CH - v.height) // 2))
    tiles.append(last)
    cols = 3
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new("RGBA", (cols * (CW + 4), rows * (CH + 4)), (40, 30, 50, 255))
    for i, t in enumerate(tiles):
        sheet.paste(t, ((i % cols) * (CW + 4) + 2, (i // cols) * (CH + 4) + 2))
    sheet.save(path)
    return path


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=1, help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where a ×K version goes: OUT/stories/outremonde/<name>.png (never under assets/)")
    ap.add_argument("--ss", type=int, choices=(1, 2), default=2, help="samples a side of a ×K pixel (2: smoother edges)")
    ap.add_argument("--review", help="writes a contact sheet there and nothing else")
    ap.add_argument("--check", action="store_true", help="compare with the files of assets/, write nothing")
    a = ap.parse_args()
    if a.check:
        sys.exit(0 if check() else 1)
    if a.review:
        print(review(a.review))
        return
    if a.scale != 1:
        if not a.out:
            sys.exit("--scale %d needs --out DIR (a ×K version is proposed, never installed)" % a.scale)
        if os.path.abspath(a.out).startswith(os.path.abspath(S.ASSETS) + os.sep) or os.path.abspath(a.out) == os.path.abspath(S.ASSETS):
            sys.exit("--out must not be under assets/: no ×K image in the repository")
        files = build_fine(a.out, a.scale, a.ss)
    else:
        if a.out:
            sys.exit("--out goes with --scale 2 or 4 (the ×1 goes to assets/)")
        files = build()
    for f in files:
        print(os.path.relpath(f, REPO) if f.startswith(REPO) else f)


if __name__ == "__main__":
    main()
