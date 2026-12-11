"""Titan 19: the shapes of the eight arenas of Asterion, drawn after the validated mockup
(« Arènes d'Asterion », docs/RAIDS.md §13ter): each gigaboss gets its own silhouette (a skull's
dome, a frozen crevasse, a caldera, a ribcage, a gut, a capsule, a hanging bridge, a stellar
chamber) instead of the box of 200 × 56 tiles shared until titan 18.

Called by the lairs' generators (raid_skullmaw.py, raid_dreadfang.py, raid_bras_droit.py,
raid_heartbreaker.py, raid_voidworm.py, raid_graviton.py, raid_titanus.py, raid_coeur.py), never
run alone.

The mockup draws in its own tiles: one of them is two of the game's (« aujourd'hui la boîte fait
100 × 28 tuiles », the box of 200 × 56). `Board` turns its polygons into the game's solids: each
polygon is painted on a grid (one cell a game tile, sampled every board row: two game rows, the
mockup's own steps), the later ones over the earlier ones, then the grid is cut into rectangles
(runs of a row, merged with the identical runs under them). Its ledges are put on the storeys of
the arena (every 6 rows over the floor: the plain jump of a player, the bots' graph) and kept out
of the walls (shortened to where 3 rows over them are free).

The arrival keeps the rule of the transition's board: at the left, at the floor's height, the
way back to the zone before set in the wall (a niche) and the players in front of it; the fight
wakes only once a player walks out of that niche (the combat zone starts a few tiles further).
"""

import math

S = 2         # game tiles per board tile
STOREY = 6    # rows between two storeys (a plain jump)


def arc(cx, cy, rx, ry, a0, a1, n):
    """Points of an ellipse's arc (degrees, board tiles), as the mockup's H.arc."""
    out = []
    for i in range(n + 1):
        a = math.radians(a0 + (a1 - a0) * i / float(n))
        out.append((cx + math.cos(a) * rx, cy + math.sin(a) * ry))
    return out


def ring(cx, cy, rx, ry, th, a0, a1, n):
    """A band between two arcs (the outer one, then the inner one back), as the mockup's H.ring."""
    return arc(cx, cy, rx, ry, a0, a1, n) + list(reversed(arc(cx, cy, rx - th, ry - th, a0, a1, n)))


def box(x, y, w, h):
    return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]


def mirror(pts, cx):
    return [(2 * cx - x, y) for x, y in pts]


def wave(x0, x1, f, bottom, n):
    """A floor (or a ceiling) along a curve f(x), closed at `bottom` (the mockup's H.wave)."""
    pts = [(x0 + (x1 - x0) * i / float(n), f(x0 + (x1 - x0) * i / float(n))) for i in range(n + 1)]
    return pts + [(x1, bottom), (x0, bottom)]


def _spans(poly, y):
    """The x intervals of a polygon on the horizontal line y (even-odd rule)."""
    xs = []
    n = len(poly)
    for i in range(n):
        (x0, y0), (x1, y1) = poly[i], poly[(i + 1) % n]
        if (y0 <= y < y1) or (y1 <= y < y0):
            xs.append(x0 + (y - y0) * (x1 - x0) / float(y1 - y0))
    xs.sort()
    return [(xs[k], xs[k + 1]) for k in range(0, len(xs) - 1, 2)]


class Board:
    """The arena's grid: board coordinates (the mockup's tiles, its view starting at `top`) to game tiles."""

    def __init__(self, L, W, H, top, floor, sx=S, sy=S):
        self.L, self.W, self.H, self.top = L, W, H, top
        self.sx = sx  # game tiles per board tile across (the heart's chamber is drawn wider: 3)
        self.sy = sy  # and up (the vestiaires' boards are drawn in game tiles: 1)
        self.cells = [[None] * W for _ in range(H)]
        self.F = self.gy(floor)

    def gx(self, bx):
        return int(round(self.sx * bx))

    def gy(self, by):
        return int(round(self.sy * (by - self.top)))

    def tx(self, bx):
        """A board column in game tiles, not rounded (where a decor goes)."""
        return self.sx * bx

    def ty(self, by):
        return self.sy * (by - self.top)

    def storey(self, row):
        """The storey (a row F - 6k) nearest to `row`."""
        k = max(1, int(round((self.F - row) / float(STOREY))))
        return self.F - STOREY * k

    # ---------------------------------------------------------------- painting
    def poly(self, pts, mat):
        """Paints a polygon (board tiles) on the grid, sampled at the middle of each board row."""
        for r0 in range(0, self.H, self.sy):
            by = self.top + (r0 + self.sy / 2.0) / self.sy
            for xa, xb in _spans(pts, by):
                a, b = max(0, int(round(self.sx * xa))), min(self.W, int(round(self.sx * xb)))
                for r in range(r0, min(self.H, r0 + self.sy)):
                    for x in range(a, b):
                        self.cells[r][x] = mat

    def rect(self, x0, y0, x1, y1, mat):
        """Paints a rectangle of game tiles (None: carves it free)."""
        for r in range(max(0, y0), min(self.H, y1)):
            for x in range(max(0, x0), min(self.W, x1)):
                self.cells[r][x] = mat

    def solid_at(self, x, y):
        return 0 <= x < self.W and 0 <= y < self.H and self.cells[y][x] is not None

    def free(self, x0, x1, y0, y1):
        return all(not self.solid_at(x, y) for y in range(y0, y1) for x in range(x0, x1))

    def surface(self, x, below=None):
        """The first solid row under `below` (or from the top) at column x."""
        for y in range(0 if below is None else below, self.H):
            if self.solid_at(x, y):
                return y
        return self.H

    def ceiling(self, x, y):
        """The last free row going up from y at column x (the underside of what is over it)."""
        while y > 0 and not self.solid_at(x, y - 1):
            y -= 1
        return y

    def build(self, deco=True):
        """The grid cut into solids: runs of each row, merged with identical runs below. Returns their ids."""
        out, open_ = [], {}
        for r in range(self.H + 1):
            runs = []
            if r < self.H:
                row, x = self.cells[r], 0
                while x < self.W:
                    m = row[x]
                    if m is None:
                        x += 1
                        continue
                    x1 = x
                    while x1 < self.W and row[x1] == m:
                        x1 += 1
                    runs.append((x, x1, m))
                    x = x1
            keys = set(runs)
            for k in list(open_):
                if k not in keys:
                    x0, x1, m = k
                    out.append(self.L.solid(x0, open_.pop(k), x1, r, m, deco=deco))
            for k in runs:
                if k not in open_:
                    open_[k] = r
        return out

    # ---------------------------------------------------------------- platforms
    def ledge(self, x0, x1, row, style, snap=True, headroom=3):
        """A one-way ledge (game tiles) on its storey, kept out of the walls: shortened to the longest run of
        columns where the row itself and `headroom` rows over it are free. Returns (id, x0, x1, row) or None."""
        if snap:
            row = self.storey(row)
        best, run = None, None
        for x in range(max(0, x0), min(self.W, x1) + 1):
            ok = x < min(self.W, x1) and self.free(x, x + 1, row - headroom, row + 1)
            if ok and run is None:
                run = x
            if not ok and run is not None:
                if best is None or x - run > best[1] - best[0]:
                    best = (run, x)
                run = None
        if best is None or best[1] - best[0] < 2:
            return None
        oid = self.L.oneway(best[0], best[1], row, style)
        return oid, best[0], best[1], row

    def board_ledge(self, bx, by, bw, style, snap=True):
        """A ledge of the mockup ([x, y, w] in board tiles)."""
        return self.ledge(self.gx(bx), self.gx(bx + bw), self.gy(by), style, snap=snap)


def stretched(L, name, x, y, w, h, layer="bg_decor", flip=False, alpha=1.0, tint="#ffffff", sway=0.0, glow=True,
              rotation=0.0):
    """2.140: the decor sprite `name` stretched to w × h game tiles, its pivot (its foot, its top or its centre, as its
    atlas says) at (x, y) tiles, turned by `rotation` degrees (clockwise, around its top when it hangs, its foot when it
    stands). The mockup's props drawn by the atlas asterion_decor (tools/assetgen/environment/decor_asterion.py): no
    collision, no rule reads them; like every entity, each one counts in its zone's lockstep digest (its box)."""
    from levelkit import DECOR, T
    s = DECOR[name]
    px, py = s["pivot"][0] / float(s["rect"][2]), s["pivot"][1] / float(s["rect"][3])
    rect = [(x - px * w) * T, (y - py * h) * T, w * T, h * T]
    props = {"sprite": name, "alpha": alpha, "tint": tint, "animSpeed": 1.0, "glow": glow, "sway": sway}
    return L.obj("decor", [round(v, 2) for v in rect], layer, props, rotation=round(rotation, 1), flip=flip)


def toward(x, y, tx, ty):
    """The rotation (degrees, clockwise) that turns a sprite hanging down from (x, y) toward (tx, ty)."""
    return math.degrees(math.atan2(-(tx - x), ty - y))


def tint_background(L, sky, tint, alpha):
    """The mockup's sky (two colours) and tint over the planet's parallax planes."""
    L.data["backgroundColor"] = sky[1]
    for layer in L.data["background"]:
        if layer.get("foreground"):
            continue
        layer["tint"] = mix_tint(layer.get("tint", "#ffffff"), tint, alpha)


def mix_tint(base, tint, alpha):
    b = [int(base[i:i + 2], 16) for i in (1, 3, 5)]
    t = [int(tint[i:i + 2], 16) for i in (1, 3, 5)]
    c = [int(round(b[k] * (1 - alpha) + t[k] * alpha)) for k in range(3)]
    return "#%02x%02x%02x" % tuple(c)


def open_lair(A, spec, W, H, top, floor, desc, desc_en, music, sky, tint, alpha=0.35, planet=None, n=8, sx=S):
    """Zone `n` (8: a branch's lair) of a branch, its arena only (no antechamber any more): W × H game tiles,
    the mockup's view from row `top`, its floor at board row `floor`. Returns (zone, board)."""
    z = A.Zone(spec, n, desc, desc_en, height=H)
    L = z.L
    if planet and planet != L.data["planet"]:
        L.planet(planet)
    L.data["bossMusic"] = music
    tint_background(L, sky, tint, alpha)
    b = Board(L, W, H, top, floor, sx)
    z.x = W
    return z, b


def arrival(A, z, b, x, row, mat, sign, sign_en, combat_gap=12):
    """The way in, at the left at the floor's height (the transition's board): a niche in the wall (the way back to
    zone 7, its door a decor of the wall), the players in front of it. Paints the niche's floor and carves it free;
    call before Board.build. Returns the column where the arena (its fight) begins."""
    b.rect(x, row, x + 14, row + 2, mat)   # the floor of the niche and of the landing in front of it
    b.rect(x, row - 6, x + 14, row, None)  # the niche and the landing, free
    z.arrival_at = (x, row, sign, sign_en)
    return x + combat_gap


def place_arrival(A, z, back=7):
    """After Board.build: the way back to zone `back` (7: lock « ambushes:7 », as before), the spawns, the sign."""
    x, row, sign, sign_en = z.arrival_at
    L = z.L
    z.passage(back, x + 1, row, z.lockdoor(back, x + 6, row))
    z.arrive(back, x + 8, row)
    z.start([(x + 8, row), (x + 10, row)])
    L.sign(x + 11, row, A.tr(sign, sign_en))
    L.light(x + 9, row - 5, "#ffd27a", 120, flicker=0.3)


def lair_metadata(A, z, b, x0, y0, x1, y1, floor_row, entry_x, entry_row):
    """metadata.raid.arena (game/raid/RaidBranch: the camera, the bots): its rectangle in tiles, floor, entry."""
    T = A.T
    z.raid["arena"] = {"rect": [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], "floor": floor_row * T, "door": "",
                       "entry": [entry_x * T, entry_row * T], "players": 8}


def surfaces(L, b):
    """Where a player stands (game tiles): the solids' free tops and the ledges, as runs (x0, x1, row)."""
    T = 16
    out = []
    for r in range(1, b.H):
        x = 0
        while x < b.W:
            if b.solid_at(x, r) and not b.solid_at(x, r - 1) and not b.solid_at(x, r - 2):
                x1 = x
                while x1 < b.W and b.solid_at(x1, r) and not b.solid_at(x1, r - 1) and not b.solid_at(x1, r - 2):
                    x1 += 1
                out.append((x, x1, r))
                x = x1
            else:
                x += 1
    for o in L.data["objects"]:
        if o["type"] in ("oneway", "crumble_platform") or (o["type"] == "moving_platform" and o["props"]["dx"] == 0 and o["props"]["dy"] == 0):
            rr = o["rect"]
            out.append((int(rr[0] // T), int((rr[0] + rr[2]) // T), int(rr[1] // T)))
    return out


def check_reach(L, b, start, goals, rise=6, across=9, name=""):
    """A rough check of the climb (a plain jump: `rise` rows up within `across` tiles, any drop within twice
    that): every goal (x, row) reachable from start (x, row). Raises with the ones out of reach."""
    surf = surfaces(L, b)

    def on(p):
        x, row = p
        for k, (a, c, r) in enumerate(surf):
            if r == row and a - 1 <= x <= c:
                return k
        return None

    def head_clear(x, r0, r1):
        lo, hi = min(r0, r1), max(r0, r1)
        return all(not b.solid_at(x, y) for y in range(lo - 2, hi))

    edges = {k: [] for k in range(len(surf))}
    for i, (a, c, r) in enumerate(surf):
        for j, (a2, c2, r2) in enumerate(surf):
            if i == j:
                continue
            gap = max(0, max(a, a2) - min(c, c2))
            up = r - r2
            if (0 < up <= rise and gap <= across) or (up <= 0 and gap <= across * 2):
                # a column between them where the jump (or the fall) passes: free from over the higher one to the lower one.
                xs = range(max(a, a2) - 1, min(c, c2) + 1) if gap == 0 else range(min(c, c2), max(a, a2))
                if any(head_clear(x, r, r2) for x in xs):
                    edges[i].append(j)
    s = on(start)
    assert s is not None, "%s: the start %s stands on nothing" % (name, start)

    def walk(graph):
        seen, todo = {s}, [s]
        while todo:
            k = todo.pop()
            for j in graph[k]:
                if j not in seen:
                    seen.add(j)
                    todo.append(j)
        return seen
    seen = walk(edges)
    missing = [g for g in goals if on(g) is None or on(g) not in seen]
    assert not missing, "%s: out of reach from %s: %s" % (name, start, missing)
    # No trap: from every place a player can get to, the way back to the start (and so to every goal).
    back = {k: [] for k in edges}
    for i, js in edges.items():
        for j in js:
            back[j].append(i)
    home = walk(back)
    traps = [surf[k] for k in seen if k not in home and surf[k][1] - surf[k][0] >= 2]
    assert not traps, "%s: no way back from %s" % (name, traps)
