"""Les Archives Figées: the fifth world of raid 2 « L'Horloger » (docs/HORLOGER.md « Les Archives Figées et leur gardien, le
Bibliothécaire »), its data and the builders of what is its own, used by raid_horloger.py (which draws the grid every world
shares: five floors × five sectors around the central well).

Its law: everything is frozen between two seconds. In each wing, a SUSPENDED SECOND (H16) holds its ambush room: for a moment
its enemies, their shots, the players' shots and its pages stop (only the players move; a frozen shot is a step), then time runs
again; its SUSPENDED PAGES are platforms while it is frozen, and fall when it runs. Its MEMORY: two rooms of the REGISTER (at the
arrival of the second floor's west wing and of the fourth floor's east wing): an open book shows the day a door opened, three
mechanisms (levers) worked one after the other, each at its own hour of the clock of the hours (H18) over the room. Standing at
the book, one sees it replay: each mechanism lights up when the clock reaches its hour, in their order. The players work the
three mechanisms in the same order, each at its hour, and the door opens; a wrong one (another mechanism, another hour) jams
them: the sequence starts again. The order and the hours are drawn from the instance (game/raid/RaidRun: Sequences), the same on
every computer of it. Once a group has replayed a register, the world's archives keep its transcription (an objective of the
world, accepted by the server like a mission, once its ambushes are beaten): the other groups see the order and the hours shine
on their own mechanisms without reading the book.

This module never imports raid_horloger (run as a script, it would run twice): its builders get it as `H`.
"""

import raid_asterion as A
from levelkit import T

tr = A.tr

PREFIX = "archives"
BOSS_OBJECTIVE = "archives_bibliothecaire"

# ------------------------------------------------------------------ its look (the Noyau's ancient metal, crystal, pale ink)
THEME = dict(planet="noyau", ground="ancient_metal", alt="crystal", ledge="tech_ledge", crumble="ruins", cross="pistons",
             sea=None, glow="#c9d4ff", style="abyss",
             hazard=("Marée d'encre", "Ink tide"), advice=("montez sur les corniches", "climb onto the ledges"),
             alarm=("L'encre des registres déborde ! Restez en hauteur", "The registers' ink spills over! Stay up high"),
             small="gloop_dormeur", mid="frost_bloom", flyer="eclat_stellaire", flyer2="frost_wisp", heavy="aurorax", guardian="astrarque",
             deco_small=["crystal_cluster", "holo_glyph", "pipe_broken"],
             deco_tall=["tech_panel", "ruin_pillar", "statue_head", "frozen_statue"], dust="abyss_motes")

# ------------------------------------------------------------------ its bestiary (WORLD_ENEMIES["archives"]) and its plan
# Its mini-bosses: the stars that stopped (the Astrarque, the heaviest, only from the fourth floor), the aurora frozen in the sky
# (Aurorax and its echo), Nyxara the night that hunts in the air; its creatures: the sleeping gloops and the book-worms on the
# ground, the frost flowers on the ledges, the stellar shards, the frozen wisps and the abyssal lights in the air. As in the
# other worlds: mini-bosses from the third wave, two together in the last, three in the two hardest (the fifth floor), one more
# in an earlier wave from the fourth floor; never three of one in a wave; each ambush its own composition. Measured with
# simulated players who can fall, the plan is eased below (TOP_FLOORS_TWO_MINIBOSSES): two mini-bosses in the last wave only
# from the fourth floor.
ENEMIES = dict(minibosses=["astrarque", "aurorax", "echo_aurorax", "nyxara"], ground=["gloop_dormeur", "burrower"],
               ledge=["frost_bloom"], air=["eclat_stellaire", "frost_wisp", "photophore"])
AS, AU, EAU, NY = "astrarque", "aurorax", "echo_aurorax", "nyxara"
GD, BU, FB, ES, FW, PH = "gloop_dormeur", "burrower", "frost_bloom", "eclat_stellaire", "frost_wisp", "photophore"
FLYERS = (AS, NY, PH)  # placed in the air when they come as reinforcements (raid_horloger.FLYERS)
PLAN = {
    (1, "ouest"): dict(mission="wind", up="stairs", ambush=[
        ([GD, BU], [FB], [ES]),
        ([BU, BU], [FB], []),
        ([GD, GD], [FB], [FW]),
        ([BU], [FB], [ES]),
        ([AU, EAU], [FB], [FW])]),
    (1, "est"): dict(mission="hold", up="stairs", ambush=[
        ([GD, GD], [FB], [FW]),
        ([BU], [FB, FB], []),
        ([GD, BU], [FB], [ES]),
        ([BU, BU], [FB], []),
        ([NY, EAU], [FB], [ES])]),
    (2, "ouest"): dict(mission="carry", up="lift", ambush=[
        ([BU, GD], [FB], [FW]),
        ([GD, GD], [FB], [PH]),
        ([BU, BU], [FB], [ES]),
        ([BU], [FB, FB], []),
        ([EAU, AU], [FB], [ES])]),
    (2, "est"): dict(mission="defend", up="stairs", ambush=[
        ([BU, BU], [FB], []),
        ([GD], [FB], [ES, FW]),
        ([BU, GD], [FB, FB], []),
        ([BU], [FB], [PH]),
        ([AU, EAU], [FB], [FW])]),
    (3, "ouest"): dict(mission="hold", up="stairs", ambush=[
        ([GD, GD], [FB, FB], []),
        ([BU, BU], [FB], [FW]),
        ([BU], [FB], [ES, PH]),
        ([BU, GD], [FB], []),
        ([AU, EAU], [FB], [PH])]),
    (3, "est"): dict(mission="carry", up="lift", ambush=[
        ([BU], [FB], [PH]),
        ([BU, GD, GD], [FB], []),
        ([GD], [FB, FB], [FW]),
        ([BU, BU], [FB], []),
        ([NY, AU], [FB], [ES])]),
    (4, "ouest"): dict(mission="defend", up="stairs", ambush=[
        ([BU, GD], [FB], [ES]),
        ([BU, BU], [FB], []),
        ([EAU, GD], [FB], [FW]),
        ([BU], [FB, FB], []),
        ([EAU, AU], [FB], [PH])]),
    (4, "est"): dict(mission="wind", up="stairs", ambush=[
        ([BU, BU], [FB], []),
        ([GD], [FB], [PH]),
        ([AU, BU], [FB], []),
        ([BU, GD], [FB], [ES]),
        ([NY, EAU], [FB], [FW])]),
    (5, "ouest"): dict(mission="wind", up=None, ambush=[
        ([BU, GD], [FB], [FW]),
        ([BU, BU], [FB], []),
        ([AU, GD], [FB], [ES]),
        ([BU, GD], [FB], []),
        ([NY, AU, EAU], [FB], [PH])]),
    (5, "est"): dict(mission="hold", up=None, ambush=[
        ([GD, GD], [FB], [ES]),
        ([BU], [FB, FB], []),
        ([EAU, BU], [FB], []),
        ([BU, BU], [FB], [PH]),
        ([AS, AU, EAU], [FB], [FW])]),
}
# Measured with simulated players who can fall (HORLOGER_REVISION 2, docs/HORLOGER.md § 20): the flyers of the first four waves
# kept the ones who came to raise a fallen player under their fire for minutes; an ambush keeps its flyers in its last wave only
# (with its mini-bosses).
FIRST_WAVES_FLYERS = False
if not FIRST_WAVES_FLYERS:
    for _wing in PLAN.values():
        _last = len(_wing["ambush"]) - 1
        _wing["ambush"] = [(g, l, a if k == _last else []) for k, (g, l, a) in enumerate(_wing["ambush"])]
# Measured the same way: from the fourth floor, the group split between the two wings' ambushes (four players on each) fell
# again and again before three or four mini-bosses; there, an ambush keeps two mini-bosses, in its last wave (an earlier
# one's becomes a book-worm, the third of the fifth floor's last wave goes).
TOP_FLOORS_TWO_MINIBOSSES = True
if TOP_FLOORS_TWO_MINIBOSSES:
    _MB = set(ENEMIES["minibosses"])
    for (_floor, _side), _wing in PLAN.items():
        if _floor < 4:
            continue
        _last = len(_wing["ambush"]) - 1
        _waves = []
        for k, (g, l, a) in enumerate(_wing["ambush"]):
            if k < _last:
                g = [BU if e in _MB else e for e in g]
            else:
                g = [e for e in g if e in _MB][:2] + [e for e in g if e not in _MB]
            _waves.append((g, l, a))
        _wing["ambush"] = _waves
# Their reinforcements (creatures only: the mini-bosses are in the ambushes and by the pieces), the guards of the pieces (the carries: floors 2 and 3), of the ways up, the waves of the defences.
REINFORCE = {
    "wind": [[(BU, "entry"), (FW, "centre"), (ES, "far")], [(BU, "far"), (GD, "centre"), (ES, "centre")]],
    "hold": [[(BU, "far"), (ES, "centre"), (GD, "entry")], [(BU, "entry"), (FW, "centre"), (GD, "centre")]],
}
GUARDS = {2: [(EAU, 52, 0), (ES, 60, 6)], 3: [(AU, 52, 0), (FW, 60, 6)]}
STAIR_GUARDS = [[(BU, 84, 0), (ES, 80, 7)], [(FB, 84, 0), (GD, 78, 0)], [(GD, 84, 0), (FW, 80, 7)], [(FB, 84, 0), (BU, 78, 0)]]
DEFEND = [[(BU, "entry"), (ES, "far"), (GD, "centre")],
          [(GD, "far"), (FW, "centre")],
          [(EAU, "entry"), (PH, "centre")],
          [(BU, "far"), (BU, "entry"), (ES, "centre")]]
WELL_DEFEND = [[(BU, "w"), (ES, "e"), (GD, "c")],
               [(GD, "e"), (FW, "c")],
               [(AU, "w"), (PH, "c")],
               [(BU, "e"), (GD, "w"), (ES, "c")]]
WELL_MISSION = ("archives_grand_registre", ("Défendre le grand registre du puits pendant sa réparation",
                                            "Defend the well's great register while it is repaired"))
HAZARD = (1, "est")  # its ink tide, on the first floor's east wing (until the repair)

# ------------------------------------------------------------------ its law of time in the map (H16)
SECOND_FROZEN, SECOND_RUNNING = 2.5, 5.0  # the ambush rooms' suspended second: frozen 2,5 s every 7,5 s
PAGES_AT = ((28, 4), (40, 8), (82, 5))    # its pages in the ambush room: (u, rows over the floor), clear of its ledges
PAGE_FALL = 160                           # how far a page falls as time runs again (px), at most
# A page carries who stands on it exactly (game/gameplay/entities/ClockworkBase.cpp carryRiders: no collision), and stays solid
# while it fades to half (SuspendedPageEntity::offsetAt: 0.875² of its distance): it must stop over the floor, never in it.
PAGE_SOLID_FALL = 0.875 ** 2
PAGE_CLEAR = 8                            # px left between the page at the bottom of its solid fall and the floor


def surface_under(objects, x, y, w):
    """The top (px) of the first floor or ledge under a page at (x, y) px, `w` px wide (None: nothing)."""
    tops = [o["rect"][1] for o in objects if o["type"] in ("solid", "oneway") and o["rect"][0] < x + w and x < o["rect"][0] + o["rect"][2]
            and o["rect"][1] >= y + 8]
    return min(tops) if tops else None


def page_fall(objects, x, y, w):
    """The distance a page at (x, y) px falls: PAGE_FALL, or less so that it never carries anyone into the floor or a ledge."""
    top = surface_under(objects, x, y, w)
    return PAGE_FALL if top is None else min(PAGE_FALL, int((top - y - PAGE_CLEAR) / PAGE_SOLID_FALL) // 8 * 8)

# ------------------------------------------------------------------ its memory: the rooms of the register
# (floor, side) of each register (at the arrival of its wing, before its ambush): the world's objectives (role « archive »),
# after its missions. A world has 24 objectives at most (raid::kLinkBit0): 10 ambushes, 11 missions, 2 registers, its guardian.
REGISTERS = [(2, "ouest"), (4, "est")]
HOUR_SECONDS = 1.5   # the clock of the hours of a register: 1,5 s an hour, its dial in 18 s
REGISTER_TEXT = ("Rejouer la séquence du registre du %s étage (%s)", "Replay the register's sequence on the %s floor (%s)")


def register_id(f, side):
    return "%s_registre_%d_%s" % (PREFIX, f, side)


def objectives(H):
    """The registers' objectives: (id, label, label_en)."""
    out = []
    for f, side in REGISTERS:
        fr, en = H.FLOOR_NAMES[f]
        out.append((register_id(f, side), REGISTER_TEXT[0] % (fr, side.capitalize()), REGISTER_TEXT[1] % (en, H.SIDE_EN[side])))
    return out


def arrival(H, b, f, side, a, top, ceil_):
    """The room of the register at the arrival of a wing (tiles 13 to 27 from its entry, after the way up from the floor under
    it, before its ambush): its book on its lectern, the clock of the hours over it (H18), its three mechanisms (a lever on the
    floor, one on a ledge, one by the door) and its door: a wall from the slab above to the floor. metadata.raid.sequences says
    what game/raid/RaidRun reads: its mechanisms in their places' order, its clock, its door, its book, its room."""
    if (f, side) not in REGISTERS:
        return
    z, L = b.z, b.L
    oid = register_id(f, side)
    x0, x1 = a.tiles_span(13, 27)
    # The book: a lectern (a panel of the archives) and its light; its place (where one stands to read it).
    bx = a.at(15)
    L.decor("tech_panel", bx, top, flip=a.d < 0, alpha=0.95)
    L.light(bx, top - 3, "#f4e8c8", 90, flicker=0.1)
    book = [bx * T - T, (top - 4) * T, 3 * T, 4 * T]
    # The clock of the hours over the room (its hours drive nothing: the register reads it).
    cx = a.at(20)
    clock = L.hour_clock(cx - 1, ceil_ + 1, "", hours="", hour=HOUR_SECONDS, start=12, mode="open", size_tiles=3, world=PREFIX)
    L.light(cx, ceil_ + 2, "#f4e8c8", 70, flicker=0.05)
    # Its mechanisms: on the floor, on a ledge, by the door.
    lx0, lx1 = a.tiles_span(20, 25)
    z.ledge(lx0, lx1, top - 4)
    levers = [L.lever(a.at(17), top, "", one_shot=False), L.lever((lx0 + lx1) // 2, top - 4, "", one_shot=False),
              L.lever(a.at(25), top, "", one_shot=False)]
    for lv in levers:
        o = next(x for x in L.data["objects"] if x["id"] == lv)
        L.light(o["rect"][0] // T, o["rect"][1] // T - 1, "#ffd27a", 50, flicker=0.2)
    # The door at its end: a wall from the slab above to the floor.
    wx = a.at(27)
    z.slab(wx, ceil_, wx + 1, top - 4)
    door = L.door(wx, top - 4, 4)
    L.light(wx, top - 5, "#c9d4ff", 80, flicker=0.1)
    L.sign(a.at(14), top, tr("Registre : approchez-vous du livre, il rejoue le jour où cette porte s'est ouverte. Actionnez les trois "
                             "mécanismes dans le même ordre, chacun à son heure (l'horloge au-dessus).",
                             "Register: come close to the book, it replays the day this door opened. Work the three mechanisms in the "
                             "same order, each at its hour (the clock above)."))
    z.objective(oid, door, "sequence")
    room = [x0 * T, ceil_ * T, (x1 - x0) * T, (top - ceil_) * T]
    b.sequences.append({"id": oid, "levers": levers, "clock": clock, "door": door, "book": book, "room": room,
                        "ambushes": b.ambushes_up_to(side, f - 1), "floor": f, "side": side})


def law(H, b):
    """The world's law felt in its map: in each wing a suspended second (H16) over its ambush room (frozen SECOND_FROZEN s every
    SECOND_FROZEN + SECOND_RUNNING s, each wing its own phase) and three pages (H16) in it, steps while it is frozen."""
    L = b.L
    b.clock = {"suspended_second": [], "suspended_page": []}
    for f in range(1, H.GRID_FLOORS + 1):
        top, ceil_ = H.GRID_TOPS[f - 1], H.ceiling(f)
        for k, side in enumerate(H.SIDES):
            (first, _), d = H.wing(side, f)
            a = H.Along(first, d)
            x0, x1 = a.tiles_span(H.Along.tiles(26), H.SECTOR_W - 6)
            sid = L.suspended_second(x0, ceil_, x1, top, frozen=SECOND_FROZEN, running=SECOND_RUNNING,
                                     phase=round(((f * 2 + k) * 1.3) % (SECOND_FROZEN + SECOND_RUNNING), 2), world=PREFIX)
            b.clock["suspended_second"].append(sid)
            for u, dy in PAGES_AT:
                px_ = a.x(u)
                fall = page_fall(L.data["objects"], (px_ - 1) * T, (top - dy) * T, 3 * T)
                b.clock["suspended_page"].append(L.suspended_page(px_ - 1, top - dy, w_tiles=3, second=sid, drift="fall", distance=fall,
                                                                   world=PREFIX))


def check(H, cat, levels):
    """Its own rules: each register in its room (its three levers, its clock, its book and its door inside its wing, the door a
    wall to the slab above), its objective (role « archive ») waiting for the ambushes of its wing under it; a suspended second
    over each ambush room."""
    lv1 = levels[1]
    raid = lv1["metadata"]["raid"]
    objs = {o["id"]: o for o in lv1["objects"]}
    seqs = raid.get("sequences", [])
    assert sorted(s["id"] for s in seqs) == sorted(register_id(f, s) for f, s in REGISTERS), seqs
    roles = {o["id"]: o for o in cat["objectives"]}
    for s in seqs:
        o = roles[s["id"]]
        assert o["role"] == "archive" and sorted(o["ambushes"]) == sorted(s["ambushes"]), (s["id"], o)
        assert sorted(s["ambushes"]) == sorted(H.ambush_id(PREFIX, k, s["side"]) for k in range(1, s["floor"])), s["id"]
        room = s["room"]
        inside = lambda r: room[0] <= r[0] + r[2] / 2 <= room[0] + room[2] and room[1] <= r[1] + r[3] / 2 <= room[1] + room[3]
        assert len(s["levers"]) == 3 and all(objs[lv]["type"] == "lever" and inside(objs[lv]["rect"]) for lv in s["levers"]), s["id"]
        assert objs[s["clock"]]["type"] == "hour_clock" and inside(objs[s["clock"]]["rect"]), s["id"]
        assert inside(s["book"]), s["id"]
        door = objs[s["door"]]
        assert door["type"] == "door", s["id"]
        col = int(door["rect"][0] // T)
        for row in range(int(room[1] // T), int((room[1] + room[3]) // T)):
            assert H.covered(lv1, col, row), (s["id"], "a way past its door", row)
        assert any(x["source"] == s["door"] and x["trigger"] == "sequence" and x["id"] == s["id"] for x in raid["objectives"]), s["id"]
    seconds = [o for o in lv1["objects"] if o["type"] == "suspended_second"]
    zones = [o for o in lv1["objects"] if o["type"] == "combat_zone"]
    assert len(seconds) == len(zones) == 2 * H.GRID_FLOORS, (len(seconds), len(zones))
    for z_ in zones:
        c = (z_["rect"][0] + z_["rect"][2] / 2, z_["rect"][1] + z_["rect"][3] - 8)
        assert any(s_["rect"][0] <= c[0] <= s_["rect"][0] + s_["rect"][2] and s_["rect"][1] <= c[1] <= s_["rect"][1] + s_["rect"][3]
                   for s_ in seconds), (z_["id"], "no suspended second over it")
    # Each page stops over what is under it while it is solid: whoever stands on it is never carried into the floor.
    for p in (o for o in lv1["objects"] if o["type"] == "suspended_page"):
        x0, y0, w0, _ = p["rect"]
        under = surface_under(lv1["objects"], x0, y0, w0)
        assert under is not None, (p["id"], "nothing under its page")
        assert y0 + p["props"]["distance"] * PAGE_SOLID_FALL <= under - PAGE_CLEAR + 0.01, (p["id"], "its page sinks into the floor")
        assert p["props"]["distance"] >= 32, (p["id"], "its page hardly falls")


# ------------------------------------------------------------------ its overview (raid_horloger.overview)
MAP_NAMES = {AS: "A", AU: "X", EAU: "x", NY: "N"}
MAP_ROLES = {AS: "Astrarque (lourde : étoiles arrêtées, rayons, vol)", AU: "Aurorax (aurore figée : voiles, éclats)",
             EAU: "Écho d'Aurorax", NY: "Nyxara (la nuit qui chasse en vol)"}
MAP_COLOURS = ((62, 66, 96), (170, 178, 214))
DUST = "#dfe6ff"
TITLE = "#c9d4ff"

DESCRIPTION = ("Les Archives Figées : des rayonnages où tout reste figé entre deux secondes, sur cinq étages autour du puits central. "
               "Dans chaque salle d'embuscade, une seconde suspendue arrête ennemis, tirs et pages ; deux registres gardent la "
               "mémoire d'une porte ouverte à une heure précise. Ses missions réparent son mécanisme ; à 100 %, le portail du puits s'ouvre.",
               "The Frozen Archives: shelves where everything stays frozen between two seconds, on five floors around the central well. "
               "In each ambush room, a suspended second stops enemies, shots and pages; two registers keep the memory of a door opened "
               "at a precise hour. Its missions repair its mechanism; at 100 %, the well's portal opens.")
INSIDE = ("Embuscades à plusieurs mini-boss des étoiles arrêtées (Astrarque, Aurorax et son écho, Nyxara) à chaque étage ; une seconde "
          "suspendue dans chaque salle d'embuscade ; deux registres à rejouer",
          "Ambushes with several mini-bosses of the stopped stars (Astrarque, Aurorax and its echo, Nyxara) on every floor; a suspended "
          "second in each ambush room; two registers to replay")
EVENT = "Marée d'encre toutes les 75 s au premier étage, à l'est (jusqu'à la réparation)"
ARENA_DESCRIPTION = ("L'arène du gardien des Archives : le Bibliothécaire, ses six bras et leurs six règles, le temps qui se fige et "
                     "repart, ses pages-lames suspendues en marches jusqu'à sa tête.",
                     "The arena of the Archives' guardian: the Librarian, its six arms and their six rules, time that freezes and runs "
                     "again, its page-blades hanging as steps up to its head.")
