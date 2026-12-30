"""L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova ») : what only a form reaches, laid over the world
tools/levelgen/outremonde.py has built. Called once, after every room and camera zone exists: nothing built before is
moved and no id changes (the objects made here come after all the others).

For the Mini form:

* « recoins » — small chambers dug in the solid rock of the empty cells beside a room. A passage one tile high runs
  through the room's wall at its floor: a crack (« fissure ») or a pipe (« tuyau »). In one chamber out of three a
  wire is stretched over a pit of spikes. Shards wait inside, a crystal heart in the first two pipes. Each one is a
  hidden room of the world (metadata rooms, kind « cachee », « acces » mini).
* « cages » — a small box of stone standing in a room (the Seuil first), a crack at the foot of one wall, shards
  inside that Nova sees and cannot take.

The reward of the Aïeule-Racine's den: the room « antre » gives the form « mini » (metadata rooms[].forme): hung on the
room, never on the creature that keeps it.

metadata.outremonde.passages lists each passage: {"forme", "kind", "mouth": [x, y] (feet in pixels, where Nova stands
in front of it), "dir": -1 / 1 (the way in), "rect": [x, y, w, h] (pixels: what is behind)}. The tests walk a Mini from
each mouth and check that everything kept in the rect is taken (tests/test_outremonde_formes.cpp).

For the Foreuse form (once a room of the world gives it: metadata rooms[].forme « foreuse »):

* « terre » — a recoin whose way in is soft earth, two tiles high, through the room's wall: Nova and Mini meet a wall,
  the Foreuse digs it. Shards wait in the chamber behind.

The rooms added after the delivered passages (`age`, outremonde.py's) may get passages of their own, drawn here
(_draw_more). What a room gets depends on that room alone — its name and its region — never on the order or the number
of the other rooms: the world grows by lots, and nothing drawn for a room may move when rooms are laid around it. A
region that is not in STYLES gets none (the Racines' new rooms: none). PLAFOND is the most recoins a region ever holds;
no recoin in a cell of EXCLUES. Each cell taken is printed. `outremonde.py --freeze` adds them to the delivered file
at their release; from then on they are made again as they were and their cell is kept. No cage for these rooms: the
creatures of a room built by a type walk its whole floor, a cage finds no place there (tried).

Its random choices are its own (a generator per place, seeded by the place's name): the rooms' layouts never depend
on them.
"""
import copy
import json
import os
import random
import sys

from levelkit import T

ROCK, STONE = "root", "ruin_stone"
# For the rooms added to the world, by region (a region that is not in STYLES: nothing is drawn for its rooms).
STYLES = {"conduits": ("tuyau", "terre", "fissure", "tuyau", "fil", "terre")}  # a room starts at a kind of its own draw
PART = {"conduits": 0.5}         # the share of a region's rooms that draw a recoin
PLAFOND = {"conduits": 6}        # the most recoins the region ever holds, the delivered ones counted
EXCLUES = set()                  # cells "rX_Y" (from the Seuil's first one) the world keeps free of a recoin
QUIET = ("solid", "decor", "light", "emitter", "camera_zone", "secret_area", "combat_zone")  # never in a passage's way


def _tiles(o):
    x, y, w, h = o["rect"]
    return int(x // T), int(y // T), int(-(-(x + w) // T)), int(-(-(y + h) // T))


class Grid:
    """The world in tiles: what is solid (the terrain that collides), what stands somewhere (anything else)."""

    def __init__(self, L, W, H):
        self.W, self.H = W, H
        self.solid = bytearray(W * H)
        self.busy = bytearray(W * H)
        self.walked = bytearray(W * H)  # busy, and where the creatures walk
        for o in L.data["objects"]:
            p = o.get("props", {})
            x0, y0, x1, y1 = _tiles(o)
            if o["type"] == "solid":
                if p.get("collision", True):
                    self.fill(self.solid, x0, y0, x1, y1)
                else:
                    self.fill(self.busy, x0, y0, x1, y1)  # a secret wall: a way through
            elif o["type"] not in QUIET:
                reach = int(-(-p.get("patrol", 0) // T)) if o["type"] == "enemy" else 0
                self.fill(self.busy, x0 - 1, y0 - 1, x1 + 1, y1 + 1)
                self.fill(self.walked, x0 - 1 - reach, y0 - 1, x1 + 1 + reach, y1 + 1)

    def fill(self, g, x0, y0, x1, y1, v=1):
        for y in range(max(0, y0), min(self.H, y1)):
            for x in range(max(0, x0), min(self.W, x1)):
                g[y * self.W + x] = v

    def every(self, g, x0, y0, x1, y1, v):
        if x0 < 0 or y0 < 0 or x1 > self.W or y1 > self.H:
            return False
        return all(g[y * self.W + x] == v for y in range(y0, y1) for x in range(x0, x1))


LIVRES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "outremonde_formes_livres.txt")


def livres():
    """What is released, in pixels from the Seuil's first cell: the names of its shards, and for each passage where Nova stands
    before it (x, y) and the columns [a, b) (tiles) it keeps free: its mouth, its cage."""
    if not os.path.exists(LIVRES):
        return set(), []
    with open(LIVRES, encoding="utf-8") as f:
        d = json.load(f)
    return {"fragment_%d_%d" % (round(x + w / 2), round(y + h / 2)) for o in d["objects"] if o["type"] == "shard" for x, y, w, h in [o["rect"]]}, \
           [(*q["mouth"], min(q["mouth"][0], q["rect"][0]) / T - 3, max(q["mouth"][0], q["rect"][0] + q["rect"][2]) / T + 3) for q in d["passages"]]


_carves = []   # this run's carvings, in order
_pieces = []   # the solids they made (pieces of the terrain, not objects of a passage)


def carve(L, grid, x0, y0, x1, y1):
    """Empties [x0, x1) x [y0, y1) (tiles) of the terrain: each solid it meets is cut in up to four pieces, the first one
    under the solid's own id and place in the list."""
    for o in list(L.data["objects"]):
        if o["type"] != "solid" or not o.get("props", {}).get("collision", True):
            continue
        a, b, c, e = _tiles(o)
        if x1 <= a or x0 >= c or y1 <= b or y0 >= e:
            continue
        pieces = []
        if b < y0:
            pieces.append((a, b, c, y0))
        if y1 < e:
            pieces.append((a, y1, c, e))
        if a < x0:
            pieces.append((a, max(b, y0), x0, min(e, y1)))
        if x1 < c:
            pieces.append((x1, max(b, y0), c, min(e, y1)))
        if not pieces:
            L.data["objects"].remove(o)
            continue
        for i, (pa, pb, pc, pe) in enumerate(pieces):
            rect = [float(pa * T), float(pb * T), float((pc - pa) * T), float((pe - pb) * T)]
            if i == 0:
                o["rect"] = rect
            else:
                L.obj("solid", rect, o["layer"], dict(o.get("props", {})))
                _pieces.append(id(L.data["objects"][-1]))
    _carves.append([x0, y0, x1, y1])
    grid.fill(grid.solid, x0, y0, x1, y1, 0)


def _passage(kind, mouth_x, floor, way, rect, forme="mini"):
    x0, y0, x1, y1 = rect
    return {"forme": forme, "kind": kind, "mouth": [mouth_x * T, floor * T], "dir": way,
            "rect": [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T]}


def recoin(L, grid, R, side, style, heart, rng):
    """A chamber in the rock behind the `side` wall ("w" / "e") of room R, a passage one tile high at the floor.
    Returns (room rect in tiles, passage) or None when the rock, or the room in front of it, does not allow it."""
    F = R.F
    way = -1 if side == "w" else 1               # the way in, seen from the room
    face = R.X0 if side == "w" else R.x1         # the wall's face on the room: [face - 2, face) or [face, face + 2)
    earth = style == "terre"                     # the Foreuse's: the way in is soft earth, two tiles high
    plen = rng.choice((3, 4, 5)) if style in ("fissure", "terre") else rng.choice((7, 8, 9))  # rock crossed behind the wall
    cw, ch = (12, 5) if style == "fil" else (rng.choice((8, 9, 10)), rng.choice((4, 5)))
    depth = 2 + plen + cw                        # tiles from the room's face to the chamber's far wall

    def span(d0, d1):
        """Tiles d0..d1 (counted from the face, into the rock) as a column interval [x0, x1)."""
        return (face - d1, face - d0) if side == "w" else (face + d0, face + d1)

    # In front of it: three free tiles on a floor, nothing standing there.
    mx0, mx1 = (face, face + 4) if side == "w" else (face - 4, face)
    if not grid.every(grid.solid, mx0, F - 4, mx1, F, 0) or not grid.every(grid.busy, mx0, F - 4, mx1, F, 0):
        return None
    if not grid.every(grid.solid, mx0, F, mx1, F + 1, 1):
        return None
    # Behind it: rock all around what is dug (two tiles past the chamber, two over it, the floor under it).
    ax0, ax1 = span(0, depth + 2)
    pit = style == "fil"
    if not grid.every(grid.solid, ax0, F - ch - 2, ax1, F + (4 if pit else 2), 1):
        return None
    if not grid.every(grid.busy, ax0, F - ch - 2, ax1, F + (4 if pit else 2), 0):
        return None

    px0, px1 = span(0, 2 + plen)
    cx0, cx1 = span(2 + plen, depth)
    carve(L, grid, px0, F - (2 if earth else 1), px1, F)
    carve(L, grid, cx0, F - ch, cx1, F)
    if earth:
        L.obj("soft_earth", [px0 * T, (F - 2) * T, (px1 - px0) * T, 2 * T], "gameplay")
    else:
        L.obj("crevice", [px0 * T, (F - 1) * T, (px1 - px0) * T, T], "gameplay", {"style": "tuyau" if style == "tuyau" else "fissure"})
    near, far = (cx1, cx0) if side == "w" else (cx0, cx1)  # the chamber's ends: by the passage, at the back

    def at(d):
        """Column d tiles from the chamber's near end toward its back (a tile's centre)."""
        return near + way * (d + 0.5)

    if pit:
        # Two tiles of floor, a pit of spikes two tiles deep with a wire over it at the floor's height, the reward's ledge.
        w0, w1 = sorted((near + way * 2, far - way * 3))
        carve(L, grid, w0, F, w1, F + 2)
        L.spikes(w0, w1, F + 2)
        L.obj("wire", [w0 * T, F * T, (w1 - w0) * T, 4], "gameplay")
        for d in (cw - 2.6, cw - 1.6):
            L.shard(at(d), F - 0.5)
        for i in range(3):
            L.shard((w0 + w1) / 2 + (i - 1) * 2, F - 0.6)
        L.light((w0 + w1) / 2, F - 2, "#7fe9ff", 90, 0.15)
    else:
        n = 3 if heart else rng.choice((4, 5))
        for i in range(n):
            L.shard(at(1.5 + i * (cw - 4.5 if heart else cw - 3) / max(1, n - 1)), F - 0.5)
        if heart:
            L.heart(at(cw - 1.5), F - 0.5)
        L.decor("crystal_cluster", at(cw - 1), F, "bg_decor")
        L.light((cx0 + cx1) / 2, F - 2, "#c58cff", 90, 0.2)
    L.secret(cx0, F - ch, cx1, F, "Un recoin que seule la Foreuse atteint !" if earth else "Un recoin que seule Mini atteint !")
    # Its room on the map: the chamber, its passage and their rock, up to the wall of the room in front (that wall is
    # the room's own on its west side, the rock's on its east side).
    # Its floor is the ceiling of the cell under it, which may be a room: not its own.
    room = (cx0 - 1, F - ch - 1, face - 2, F) if side == "w" else (face, F - ch - 1, cx1 + 1, F)
    behind = (min(cx0, px0), F - ch - 1, max(cx1, px1), F + 1)
    return room, _passage(style, face - way * 1.5, F, way, behind, "foreuse" if earth else "mini")


def cage(L, grid, R, rng, pipe=False):
    """A box of stone standing on the floor of room R (7 x 3 tiles, 5 x 2 inside), a crack at the foot of one wall
    (`pipe`: a length of pipe that sticks out of it instead)."""
    F = R.F
    mid = (R.X0 + R.x1) / 2
    spots = [x for x in range(R.X0 + 8, R.x1 - 15)
             if grid.every(grid.solid, x - 3, F - 6, x + 10, F, 0) and grid.every(grid.walked, x - 3, F - 5, x + 10, F, 0)
             and grid.every(grid.solid, x - 3, F, x + 10, F + 1, 1)]
    if not spots:
        return None
    x = min(spots, key=lambda v: (abs(abs(v + 3.5 - mid) - 20), v))  # some twenty tiles from the middle
    west = rng.random() < 0.5  # the crack's side
    L.solid(x, F - 3, x + 7, F - 2, STONE)
    for wx in (x, x + 6):
        open_ = (wx == x) == west
        L.solid(wx, F - 2, wx + 1, F - (1 if open_ else 0), STONE, deco=False)
        if open_ and pipe:
            L.obj("crevice", [(wx - (1 if west else 0)) * T, (F - 1) * T, 2 * T, T], "gameplay", {"style": "tuyau"})
        elif open_:
            L.obj("crevice", [wx * T, (F - 1) * T, T, T], "gameplay", {"style": "fissure"})
    for i in range(3):
        L.shard(x + 2 + i * 1.5, F - 0.5)
    L.light(x + 3.5, F - 1, "#f2c36b", 60, 0.1)
    R.take(x - 4, F - 5, x + 11, F)
    grid.fill(grid.busy, x - 4, F - 5, x + 11, F)
    grid.fill(grid.walked, x - 4, F - 5, x + 11, F)
    if pipe:  # the Seuil's: what it is, and who gives the form
        L.sign((x - 3.5) if west else (x + 10.5), F, "Un tuyau trop étroit pour Nova. La forme Mini s'y glisse : "
                                                     "l'Aïeule-Racine, au fond des Racines, la garde.")
    way = 1 if west else -1
    return _passage("cage", (x - 2.5) if west else (x + 9.5), F, way, (x + 1, F - 2, x + 6, F))


GARDIENS = {"antre": "mini", "bergerie": "helico", "palais": "boule"}  # 2.237 : le Berger des lunes donne l'Hélicoptère ; 2.241 : la Reine des sables, la Boule


def lay(L, rooms, room_of, meta_rooms, cell, seuil, age=None):
    """The passages of the world. Those released are in outremonde_formes_livres.txt and are made again exactly as they
    were (the same carvings, the same objects, the same hidden rooms): the saves name what is behind them, and a world
    that grows must not move them. Without that file they are drawn (_draw); `outremonde.py --freeze` writes it at the
    release that delivers them. Passages for later rooms (`age`: room -> the release it came with, as outremonde.py
    counts them; None: none is drawn): another draw (_draw_more), added to the file at their own release."""
    for m in meta_rooms:
        if m["id"] in GARDIENS:
            m["forme"] = GARDIENS[m["id"]]  # what its guardian gives
    # Kept from the Seuil's first cell, as the names are: a grid that grows up or to the left moves every cell.
    ox, oy = seuil[0] * cell[0], seuil[1] * cell[1]

    def shift(livres, k):
        """The delivered list moved by k × (ox, oy) tiles, in place."""
        livres["carves"] = [[a + k * ox, b + k * oy, c + k * ox, e + k * oy] for a, b, c, e in livres["carves"]]
        for o in livres["objects"] + livres["rooms"] + livres["passages"]:
            o["rect"] = [round(o["rect"][0] + k * ox * T, 3), round(o["rect"][1] + k * oy * T, 3)] + list(o["rect"][2:])
        for q in livres["passages"]:
            q["mouth"] = [q["mouth"][0] + k * ox * T, q["mouth"][1] + k * oy * T]
        return livres

    if os.path.exists(LIVRES):
        with open(LIVRES, encoding="utf-8") as f:
            livres = shift(json.load(f), 1)
        # The cell of a delivered recoin is kept: a room laid there would swallow it (its fragments inside a wall,
        # its hidden room inside another). The generator stops; the grid takes another cell.
        for r in livres["rooms"]:
            x, y, w, h = r["rect"]
            for cx in sorted({int(x // (T * cell[0])), int((x + w - 1) // (T * cell[0]))}):
                for cy in sorted({int(y // (T * cell[1])), int((y + h - 1) // (T * cell[1]))}):
                    if (cx, cy) in room_of:
                        sys.exit("formes: cell r%d_%d is kept for the delivered recoin %s: no room there"
                                 % (cx - seuil[0], cy - seuil[1], r["id"]))
        W = max(R.x1 for R in rooms.values()) + 2
        H = max(R.y1 for R in rooms.values()) + 2
        grid = Grid(L, W, H)
        for x0, y0, x1, y1 in livres["carves"]:
            carve(L, grid, x0, y0, x1, y1)
        for o in livres["objects"]:
            o = copy.deepcopy(o)
            L.obj(o["type"], o["rect"], o["layer"], o.get("props"), o.get("rotation", 0), o.get("flipX", False), o.get("z", 0))
        meta_rooms.extend(copy.deepcopy(livres["rooms"]))
        print("formes: %d passages delivered (outremonde_formes_livres.txt)" % len(livres["passages"]))
        passages = copy.deepcopy(livres["passages"])
        # The rooms that came with a release the file does not hold yet: their own passages, after the delivered ones.
        covered = livres.get("livraisons", 1)
        new = {r for r, a in (age or {}).items() if a >= covered and r in rooms}
        if not new:
            return passages
        held = {}  # the recoins each region holds already
        for r in livres["rooms"]:
            held[r.get("region")] = held.get(r.get("region"), 0) + 1
        del _carves[:], _pieces[:]
        before = {id(o) for o in L.data["objects"]}
        known = len(meta_rooms)
        more = _draw_more(L, Grid(L, W, H), rooms, room_of, meta_rooms, cell, seuil, new, held)
        if "--freeze" in sys.argv:
            # Their release: what was drawn joins the delivered file, after what it holds, and the file covers these
            # rooms from now on (a room delivered without a passage never gets one later).
            made = [{k: v for k, v in o.items() if k != "id"} for o in L.data["objects"] if id(o) not in before and id(o) not in _pieces]
            added = shift(copy.deepcopy({"carves": _carves, "objects": made, "rooms": meta_rooms[known:], "passages": more}), -1)
            livres = shift(livres, -1)
            for k in ("carves", "objects", "rooms", "passages"):
                livres[k] = livres[k] + added[k]
            livres["livraisons"] = max(age.values()) + 1
            with open(LIVRES, "w", encoding="utf-8") as f:
                json.dump(livres, f, ensure_ascii=False, indent=1)
                f.write("\n")
            print("formes: %d passages added to outremonde_formes_livres.txt (delivered)" % len(more))
        return passages + more
    del _carves[:], _pieces[:]
    before = {id(o) for o in L.data["objects"]}
    known = len(meta_rooms)
    passages = _draw(L, rooms, room_of, meta_rooms, cell, seuil)
    if "--freeze" in sys.argv:
        made = [{k: v for k, v in o.items() if k != "id"} for o in L.data["objects"] if id(o) not in before and id(o) not in _pieces]
        with open(LIVRES, "w", encoding="utf-8") as f:
            json.dump(shift(copy.deepcopy({"carves": _carves, "objects": made, "rooms": meta_rooms[known:], "passages": passages}), -1),
                      f, ensure_ascii=False, indent=1)
            f.write("\n")
        print("formes: written to outremonde_formes_livres.txt (delivered)")
    return passages


def _own(rid):
    """A room's own draw, from its name alone: its rank for a recoin, and the generator that goes on."""
    rng = random.Random("outremonde formes ajout " + rid)
    return rng.random(), rng


def _draw_more(L, grid, rooms, room_of, meta_rooms, cell, seuil, new, held):
    """Recoins for the rooms `new` (ids), on a world whose delivered passages are laid. `held`: the recoins each region
    holds already ({region: n}).

    A room's lot is its own (_own): whether it draws a recoin (PART), the kind it starts at among its region's (STYLES;
    « terre » only once a room of the world gives the Foreuse), the wall it tries first. One recoin per room at most,
    behind the wall at its floor, in the half of the empty cell on its side (two rooms across one cell never meet); no
    crystal heart (the world has its ten). The cap takes the rooms by their own rank, never by their place: a room
    over the cap is told. Only plain rooms (« salle »). What stands in the room before its wall is the room's: a room
    whose furniture changes before its release may lose or gain its recoin; once delivered, nothing moves."""
    CW, CH = cell
    region = {m["id"]: m.get("region") for m in meta_rooms}
    plain = {m["id"] for m in meta_rooms if m["kind"] == "salle"}
    foreuse = any(m.get("forme") == "foreuse" for m in meta_rooms)
    can = sorted(rid for rid in new if rid in plain and region.get(rid) in STYLES)
    passages = []
    for rank, rid in sorted((_own(rid)[0], rid) for rid in can):
        reg = region[rid]
        if rank >= PART.get(reg, 0):
            continue
        if held.get(reg, 0) >= PLAFOND.get(reg, 0):
            print("formes: aucun recoin pour %s (le plafond de la région « %s » est atteint)" % (rid, reg))
            continue
        R = rooms[rid]
        rng = _own(rid)[1]
        k0 = rng.randrange(len(STYLES[reg]))
        kinds = list(dict.fromkeys(s for s in STYLES[reg][k0:] + STYLES[reg][:k0] if foreuse or s != "terre"))
        row = (R.F - 1) // CH  # the cells beside its floor
        sides = [("w", (R.x0 // CW - 1, row), R.x0), ("e", (R.x1 // CW, row), R.x1)]
        if rng.random() < 0.5:
            sides.reverse()
        for side, n, edge in sides:
            name = "r%d_%d" % (n[0] - seuil[0], n[1] - seuil[1])
            if edge % CW or n in room_of or not (0 <= n[0] < grid.W // CW) or name in EXCLUES:
                continue
            done = None
            for style in kinds:  # its own first kind, else the next one the rock allows
                done = recoin(L, grid, R, side, style, False, random.Random("outremonde formes recoin %s %s" % (rid, side)))
                if done:
                    break
            if not done:
                continue
            held[reg] = held.get(reg, 0) + 1
            (x0, y0, x1, y1), p = done
            passages.append(p)
            meta_rooms.append({"id": "recoin_%d_%d" % (x0 - seuil[0] * CW, y0 - seuil[1] * CH),
                               "rect": [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T],
                               "region": reg, "kind": "cachee", "acces": p["forme"]})
            print("formes: recoin en %s (%s, %s) contre %s" % (name, style, p["forme"], rid))
            break
    print("formes: %d passages for the %d rooms added since" % (len(passages), len(new)))
    return passages


def _draw(L, rooms, room_of, meta_rooms, cell, seuil):
    """See the module's text. `rooms`: the generator's Room objects by id, `room_of`: cell -> room id, `cell`: a cell's
    size in tiles, `seuil`: the Seuil's first cell (the ids' origin). Returns the passages (metadata)."""
    CW, CH = cell
    W = max(R.x1 for R in rooms.values()) + 2
    H = max(R.y1 for R in rooms.values()) + 2
    grid = Grid(L, W, H)
    passages = []
    for m in meta_rooms:
        if m["id"] in GARDIENS:
            m["forme"] = GARDIENS[m["id"]]  # what its guardian gives

    # Cages: the Seuil (the first crack Nova sees), then a few rooms.
    plain = sorted(m["id"] for m in meta_rooms if m["kind"] == "salle")
    pick = random.Random("outremonde formes cages")
    for rid in ["seuil"] + pick.sample(plain, len(plain)):
        if len(passages) >= 5:
            break
        p = cage(L, grid, rooms[rid], random.Random("outremonde formes cage " + rid), pipe=rid == "seuil")
        if p:
            passages.append(p)

    # Recoins: every wall of a room on an empty cell, the three kinds in turn.
    styles = ("fissure", "tuyau", "fil")
    hearts = made = 0
    for (cx, cy), rid in sorted(room_of.items(), key=lambda kv: (kv[0][1], kv[0][0])):
        R = rooms[rid]
        if rid in ("seuil", "antre"):
            continue
        for side, n in (("w", (cx - 1, cy)), ("e", (cx + 1, cy))):
            if n in room_of or not (0 <= n[0] < W // CW):
                continue
            if (side == "w" and cx * CW != R.x0) or (side == "e" and (cx + 1) * CW != R.x1):
                continue  # not this room's outer wall
            rng = random.Random("outremonde formes recoin %s %s" % (rid, side))
            done = None
            for k in range(3):  # the kind whose turn it is, else the next one the rock allows
                style = styles[(made + k) % 3]
                heart = style == "tuyau" and hearts < 2
                done = recoin(L, grid, R, side, style, heart, rng)
                if done:
                    break
            if not done:
                continue
            made += 1
            hearts += 1 if heart else 0
            (x0, y0, x1, y1), p = done
            passages.append(p)
            meta_rooms.append({"id": "recoin_%d_%d" % (x0 - seuil[0] * CW, y0 - seuil[1] * CH),
                               "rect": [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T],
                               "region": "racines", "kind": "cachee", "acces": "mini"})
    print("formes: %d cages, %d recoins (%d hearts)" % (sum(p["kind"] == "cage" for p in passages), made, hearts))
    return passages
