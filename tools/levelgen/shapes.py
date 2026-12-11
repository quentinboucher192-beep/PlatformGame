"""Shapes drawn in tiles (2.135): a polygon laid on the grid of a level, as rectangles of terrain.

The vaults of the giga arenas of the campaign (confins.py, stellar_core.py) are drawn as polygons in
the coordinates of their plan (tiles, x from the left wall of the arena, y with the floor at 40); a
tile belongs to the shape when the polygon covers enough of it (`cover`, sampled 4 x 4), and the
tiles are merged into as few rectangles as possible (one `solid` object each).
"""
import math

SUB = 4  # samples per tile side


def inside(poly, x, y):
    """Whether (x, y) lies inside the polygon (even-odd rule)."""
    n, c = len(poly), False
    for i in range(n):
        x0, y0 = poly[i]
        x1, y1 = poly[(i + 1) % n]
        if (y0 > y) != (y1 > y):
            if x < x0 + (y - y0) * (x1 - x0) / (y1 - y0):
                c = not c
    return c


def cells(poly, cover=0.5, cols=None, rows=None):
    """The tiles (cx, cy) the polygon covers at least `cover` of; `cols`/`rows` = (first, last + 1)
    limit the search (by default, the polygon's own box)."""
    xs = [p[0] for p in poly]
    ys = [p[1] for p in poly]
    c0, c1 = cols if cols else (math.floor(min(xs)), math.ceil(max(xs)))
    r0, r1 = rows if rows else (math.floor(min(ys)), math.ceil(max(ys)))
    c0, c1 = max(c0, math.floor(min(xs))), min(c1, math.ceil(max(xs)))
    r0, r1 = max(r0, math.floor(min(ys))), min(r1, math.ceil(max(ys)))
    need = cover * SUB * SUB
    out = set()
    for cx in range(c0, c1):
        for cy in range(r0, r1):
            k = 0
            for i in range(SUB):
                for j in range(SUB):
                    if inside(poly, cx + (i + 0.5) / SUB, cy + (j + 0.5) / SUB):
                        k += 1
            if k >= need - 1e-9:
                out.add((cx, cy))
    return out


def rects(tiles):
    """Tiles merged into rectangles (x0, y0, x1, y1): the runs of each column, then the same runs of
    neighbouring columns together (deterministic order: left to right, top to bottom)."""
    runs = {}
    for cx in sorted({t[0] for t in tiles}):
        ys = sorted(t[1] for t in tiles if t[0] == cx)
        start = prev = ys[0]
        for y in ys[1:] + [None]:
            if y is not None and y == prev + 1:
                prev = y
                continue
            runs.setdefault(cx, []).append((start, prev + 1))
            if y is not None:
                start = prev = y
    out = []
    used = set()
    for cx in sorted(runs):
        for run in runs[cx]:
            if (cx, run) in used:
                continue
            x1 = cx + 1
            while run in runs.get(x1, []) and (x1, run) not in used:
                used.add((x1, run))
                x1 += 1
            out.append((cx, run[0], x1, run[1]))
    return out

