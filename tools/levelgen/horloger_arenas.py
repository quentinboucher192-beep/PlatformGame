#!/usr/bin/env python3
"""The shapes the seven arenas of L'Horloger share (HORLOGER_REVISION 3, docs/HORLOGER.md « Les arènes »): the owner's
validated board drew each one in tiles of 32 px over a view of about 80 of them; the arenas keep their format (200 tiles
wide from ax0, their floor at row 62, their storeys at the same rows: a board row y is the game row 2·y), so a board x is
stretched between the board's walls and the arena's, and its shapes become solids laid in bands of columns (terrain is
made of rectangles: a curved wall is a staircase of them, its look given by its material and the decor in front).

Used by raid_jardinier.py, raid_colosse.py, raid_forgeron.py, raid_pelerin.py, raid_bibliothecaire.py,
raid_sentinelle.py and raid_montee.py. Never edit the JSON they write by hand.
"""
import math


def stretch(ax0, b0, b1, width=200):
    """A board x (between its walls b0 and b1) -> the arena's tile column (ax0 at b0, ax0 + width at b1)."""
    k = width / float(b1 - b0)
    return lambda b: ax0 + int(round((b - b0) * k))


def row(by):
    """A board row (32 px) -> the game's tile row (16 px)."""
    return int(round(2 * by))


def bands(L, x0, x1, span, mat, step=2, layer="terrain", collision=True, deco=True):
    """Solids over the columns [x0, x1), in bands `step` wide: span(xc) -> (top row, bottom row) of the band whose centre
    column is xc (None or an empty span: nothing). Neighbouring bands of the same span become one solid. Returns their ids."""
    out, run = [], None
    x = x0
    while x < x1:
        w = min(step, x1 - x)
        s = span(x + w / 2.0)
        s = None if not s or s[1] <= s[0] else (int(s[0]), int(s[1]))
        if run and run[2] == s and run[1] == x:
            run[1] = x + w
        else:
            if run and run[2]:
                out.append(L.solid(run[0], run[2][0], run[1], run[2][1], mat, deco=deco, layer=layer, collision=collision))
            run = [x, x + w, s]
        x += w
    if run and run[2]:
        out.append(L.solid(run[0], run[2][0], run[1], run[2][1], mat, deco=deco, layer=layer, collision=collision))
    return out


def ogive(d, half, spring, apex, pointed=1.6):
    """The row of a pointed vault at `d` tiles from its nearest wall: `spring` at the walls, `apex` at the middle
    (`half` tiles from them); `pointed` > 1 makes the two arcs meet in a point."""
    u = max(0.0, min(1.0, d / float(half)))
    r = pointed
    rise = math.sqrt(max(0.0, r * r - (r - u) ** 2)) / math.sqrt(r * r - (r - 1) ** 2)
    return spring - (spring - apex) * rise


def poly_x(points, y):
    """The x where the polyline `points` [(x, y)…] (monotonous in y between its points) crosses row y, or None."""
    for (xa, ya), (xb, yb) in zip(points, points[1:]):
        if min(ya, yb) <= y <= max(ya, yb) and ya != yb:
            return xa + (xb - xa) * (y - ya) / float(yb - ya)
    return None
