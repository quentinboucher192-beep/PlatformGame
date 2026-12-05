#!/usr/bin/env python3
"""Raid 2 « L'HORLOGER » (docs/HORLOGER.md): the Échappement, a watch as big as a moon near Lyse, and the six worlds under
its dome, laid out as the hours of a dial. This script writes the raid's catalog and the worlds that have a map:

* data/raids/horloger/horloger.json — the raid (its revision, its six worlds in the order of the hours, the final route
  « La Montée vers l'atelier » and the last fight, l'Innommé), and its server copy server/src/raidHorloger.json (with the
  catalog of each world that has a map);
* data/raids/horloger/<world>/ — a world with its map: branch.json (its catalog, the same format as the branches of Asterion:
  zones, edges, objectives — its ambushes and its MISSIONS, each with its weight in the world's repair), zone_1.json (the
  world: one enormous map of 5 floors × 5 sectors, its central WELL in the middle sector where the mechanism is repaired in sight),
  armory_lair.json (the armory before the boss's arena, zone 9 of the game) and zone_2.json (the boss's arena, its door
  SEALED until the boss comes: « <boss> — prochaine version »).

A world's state of repair (0 to 100 %) is the weight of its missions done (by any instance of the event: accepted once, by
the consensus of each instance, as the objectives of Asterion). At 100 % the world's law calms down (its periodic danger
stops), a film plays to everyone in the world, and the PORTAL at the centre of the well opens (lock « repair »: every
mission and every ambush of the world done): it leads to the armory, then to the boss's arena.

The four missions (game/raid/Missions, in the simulation; their places in metadata.raid.missions, pixels):

* « carry »: cogs or springs lying on the floors, brought back to the central mechanism (Interagir picks one up; carrying,
  neither dash nor shot; a hit drops it where it falls, anyone may pick it up again);
* « wind »: keys spread over the floors, hit (a blow, a shot) before their spring runs out: all of them wound at once;
* « hold »: plates held at the same time by several players while another one works the lever (fewer players asked when
  fewer are in play: never a deadlock at 1 or 2);
* « defend »: the mechanism repairs itself for N seconds while waves attack it; it has health; too damaged, the repair
  goes back.

Only « La Serre d'Avant » (Sylvanox's roots, vines and spores) has its map in this version; the five other worlds come with
the clockwork mechanisms of the next step: until then the Dôme shows them closed, with their reason (never an empty map).

Never edit the JSON by hand: run
    python3 tools/levelgen/raid_horloger.py                     (the raid, its worlds, the server copy)
    python3 tools/levelgen/raid_horloger.py --en horloger_en.json   (also the English of every text, then
        python3 tools/i18n/extract.py --merge horloger_en.json)
from the repository root (the output is stable: the same bytes at each run).
"""
import json
import os
import random
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import raid_asterion as A  # noqa: E402
import raid_armory  # noqa: E402
import raid_jardinier as J  # noqa: E402
import raid_forgeron as FG  # noqa: E402
from levelkit import Level, ROOT, T  # noqa: E402

tr = A.tr

# Raise when a world, its missions or the rules of the raid change how it plays: every game of an instance must have the
# same (the relay's GO carries « <world revision>.<horloger revision> »).
HORLOGER_REVISION = 1  # 1: the skeleton (the Dôme, la Serre d'Avant and its four missions, the sealed arenas and route)
# Each world its own revision (its map, its arena, its boss: the first number of the relay's GO « <world>.<horloger> »).
WORLD_REVISIONS = {
    "serre": 2,  # 2: the Serre d'Avant's arena opens on the Gardener's fight (its health shared: « world_boss »)
    "forge": 1,  # 1: la Forge en Boucle (its loops, its echoes, its vannes) and the Furnace Smith's fight
}
WORLD_REVISION = WORLD_REVISIONS["serre"]
RAID_DIR = os.path.join(ROOT, "data", "raids", "horloger")
SERVER_COPY = os.path.join(ROOT, "server", "src", "raidHorloger.json")
LOW, MID, HIGH, H = A.LOW, A.MID, A.HIGH, A.H7  # the floors of the expeditions (top rows), the world's height
LAIR_ARMORY = A.LAIR_ARMORY
# The raid lasts two hours (the owner's decision): lost at 120 min if l'Innommé still stands.
RAID_MINUTES = 120

# ------------------------------------------------------------------ the six worlds, as the hours of the dial
# (part, folder, hour, name FR/EN, its law of time FR/EN, its law calmed FR/EN, its boss FR/EN, the boss's enemy id, colour)
WORLDS = [
    ("horloger_serre", "serre", 2, ("La Serre d'Avant", "The Greenhouse of Before"),
     ("Les lianes poussent trop vite", "The vines grow too fast"),
     ("Les lianes poussent de nouveau à leur rythme", "The vines grow at their own pace again"),
     ("Le Jardinier", "The Gardener"), "jardinier", "#3fa85a"),
    ("horloger_glacier", "glacier", 4, ("Le Glacier de Demain", "The Glacier of Tomorrow"),
     ("La neige tombe au ralenti", "The snow falls in slow motion"),
     ("La neige retombe à sa vitesse", "The snow falls at its own speed again"),
     ("Le Colosse de givre", "The Frost Colossus"), "colosse_givre", "#80c8f2"),
    ("horloger_forge", "forge", 6, ("La Forge en Boucle", "The Looping Forge"),
     ("La même heure recommence sans fin", "The same hour starts over and over"),
     ("Les heures se suivent de nouveau", "The hours follow one another again"),
     ("Le Forgeron-fourneau", "The Furnace Smith"), "forgeron_fourneau", "#e0701e"),
    ("horloger_ruines", "ruines", 8, ("Les Ruines d'Aethra", "The Ruins of Aethra"),
     ("Les pierres tombées remontent à rebours", "The fallen stones rise backwards"),
     ("Les pierres restent où elles tombent", "The stones stay where they fall"),
     ("Le Pèlerin", "The Pilgrim"), "pelerin", "#8a52c8"),
    ("horloger_archives", "archives", 10, ("Les Archives Figées", "The Frozen Archives"),
     ("Les pages restent figées entre deux secondes", "The pages hang frozen between two seconds"),
     ("Les pages retombent enfin", "The pages finally fall"),
     ("Le Bibliothécaire", "The Librarian"), "bibliothecaire", "#9aa0ae"),
    ("horloger_cadran", "cadran", 12, ("Le Cadran Central", "The Central Dial"),
     ("Une aiguille longue comme une rue balaie le sol", "A hand as long as a street sweeps the floor"),
     ("L'aiguille bat de nouveau la seconde", "The hand beats the second again"),
     ("La Sentinelle", "The Sentinel"), "sentinelle", "#e8d49a"),
]
CLOSED_REASON = ("Sa carte arrive avec les mécanismes d'horlogerie de la prochaine étape.",
                 "Its map comes with the clockwork mechanisms of the next step.")
FINAL = ("horloger_montee", ("La Montée vers l'atelier", "The Climb to the Workshop"),
         ("Un parcours sans embuscade jusqu'à l'atelier de l'Horloger, ouvert quand les six gardiens sont tombés.",
          "A route without ambushes up to the Clockmaker's workshop, open once the six guardians have fallen."),
         ("La Montée vers l'atelier — prochaine version", "The Climb to the Workshop — next version"))
INNOMME = (("L'Innommé", "The Nameless"),
           ("Le vrai maître : une entité hors du temps qui sort du dôme. Combattu par tous les groupes ensemble.",
            "The true master: an entity out of time that comes out of the dome. Fought by every group together."))

# ------------------------------------------------------------------ la Serre d'Avant: its look (Sylvanox: roots, vines, spores)
SERRE_THEME = dict(planet="sylvanox", ground="root", alt="root", ledge="root_branch", crumble="ruins", cross="breath",
                   sea=None, glow="#c8ffb0", style="toxic",
                   hazard=("Poussée des ronces", "Bramble surge"), advice=("montez sur les corniches", "climb onto the ledges"),
                   alarm=("Les ronces jaillissent du sol ! Restez en hauteur", "The brambles burst out of the floor! Stay up high"),
                   small="burrower", mid="sporeflower", flyer="photophore", flyer2="eclat_stellaire", heavy="spore_queen", guardian="thornwarden",
                   deco_small=["mushroom_cluster", "glow_fern", "glow_flowers", "mushroom_small"],
                   deco_tall=["mushroom_tall", "crystal_big"], dust="spores")

SERRE_BOSS_OBJECTIVE = "serre_jardinier"

# ------------------------------------------------------------------ la Forge en Boucle: its look (Pyralis: iron, slag, lava)
FORGE_THEME = dict(planet="pyralis", ground="forge_metal", alt="obsidian", ledge="chain_grate", crumble="basalt", cross="pistons",
                   sea=None, glow="#ffb46a", style="coulee",
                   hazard=("Coulée de lave", "Lava flow"), advice=("montez sur les grilles", "climb onto the grates"),
                   alarm=("La lave déborde du creuset ! Restez en hauteur", "Lava spills out of the crucible! Stay up high"),
                   small="ember_weaver", mid="cinder_bloom", flyer="drone_titan", flyer2="drone_titan", heavy="magmaroth", guardian="crucible_heart",
                   deco_small=["slag_pile", "gear_wreck", "ash_rock_small"],
                   deco_tall=["basalt_column", "steam_pipe"], dust="embers_rising")
FORGE_BOSS_OBJECTIVE = "forge_forgeron"
# The loops of the Forge (H11): every LOOP_PERIOD s the room at the arrival of each wing comes back to its start (its escapements,
# its gear); its echo of Nova (H12) plays the turn before again. Its VANNE (a door from the slab above to the floor) opens for
# good once a player and an echo stand on its plate (H13) together: alone, one stands on it for a turn and finds its echo there
# the next; the group lets one of them do it, then goes on.
LOOP_PERIOD = 8.0

# The bestiary of the Horloger (the owner's wish: other monsters than Asterion's, drawn from the whole catalogue of
# data/enemies, each world its own, to its theme). No enemy of raid 1 (data/raids/asterion and its generators) is ever in it:
# asterion_enemies() lists them, check_world() and tests/test_raid_horloger.cpp refuse a world that uses one. Each world: its
# MINI-BOSSES (the guardians of the campaign and their echoes: big, several phases; on the ground of an ambush or in a mission's
# waves), its creatures on the ground, on the ledges (turrets) and in the air. The worlds without a map yet already have theirs.
WORLD_ENEMIES = {
    # La Serre d'Avant: Sylvanox's guardians (thorns, spores, the root-mother), carnivorous flowers, worms, lights that float.
    "serre": dict(minibosses=["thornwarden", "echo_thornwarden", "spore_queen", "echo_spore_queen", "mycelia", "echo_mycelia"],
                  ground=["burrower"], ledge=["sporeflower", "cinder_bloom", "frost_bloom"],
                  air=["photophore", "eclat_stellaire", "frost_wisp"]),
    # Le Glacier de Demain: Glacior's guardians (the glacier-arch, the frost hydra, the wyrms, the aurora).
    "glacier": dict(minibosses=["glaciarch", "echo_glaciarch", "frost_hydra", "echo_frost_hydra", "cryowyrm", "echo_cryowyrm", "aurorax",
                                "echo_aurorax", "howling_wyrm", "echo_howling_wyrm"],
                    ground=["ice_burrower", "ice_gloop", "ice_gloop_small"], ledge=["frost_bloom"], air=["frost_wisp", "cryo_bomber"]),
    # La Forge en Boucle: Pyralis's and the Noyau's furnaces.
    "forge": dict(minibosses=["magmaroth", "echo_magmaroth", "ignivore", "echo_ignivore", "crucible_heart", "echo_crucible_heart", "pyrogyre",
                              "echo_pyrogyre", "forge_core", "echo_forge_core"],
                  ground=["ember_weaver", "magma_gloop_small"], ledge=["cinder_bloom"], air=["drone_titan"]),
    # Les Ruines d'Aethra: the catacombs' archon, the night.
    "ruines": dict(minibosses=["archon_catacombs", "echo_archon_catacombs", "nyxara", "echo_nyxara"], ground=["burrower"], ledge=["sporeflower"],
                   air=["eclat_stellaire", "photophore"]),
    # Les Archives Figées: the stars that stopped (the Confins).
    "archives": dict(minibosses=["astrarque", "aurorax", "echo_aurorax", "nyxara"], ground=["gloop_dormeur"], ledge=["frost_bloom"],
                     air=["eclat_stellaire", "frost_wisp"]),
    # Le Cadran Central: the sentinels and drones of the dial.
    "cadran": dict(minibosses=["prime_sentinel", "echo_prime_sentinel", "forge_core", "echo_forge_core", "astrarque"], ground=["burrower"],
                   ledge=["cinder_bloom"], air=["drone_titan", "eclat_stellaire"]),
}
SERRE_ENEMIES = WORLD_ENEMIES["serre"]
MINIBOSSES = tuple(SERRE_ENEMIES["minibosses"])
FLYERS = ("photophore", "eclat_stellaire", "frost_wisp", "cryo_bomber", "drone_titan")


def asterion_enemies():
    """Every enemy raid 1 uses: in its data (data/raids/asterion, its zones, ambushes, waves, gigabosses) and named in its
    generators (tools/levelgen/raid_*.py but this one) as an id of data/enemies."""
    known = {os.path.splitext(f)[0] for f in os.listdir(os.path.join(ROOT, "data", "enemies")) if f.endswith(".json")}
    out = set()

    def walk(o):
        if isinstance(o, dict):
            if o.get("type") == "enemy" and isinstance(o.get("props"), dict) and isinstance(o["props"].get("enemy"), str):
                out.add(o["props"]["enemy"])
            if isinstance(o.get("enemy"), str):
                out.add(o["enemy"])
            for v in o.values():
                walk(v)
        elif isinstance(o, list):
            for v in o:
                walk(v)

    for base, _, files in os.walk(os.path.join(ROOT, "data", "raids", "asterion")):
        for f in sorted(files):
            if f.endswith(".json"):
                with open(os.path.join(base, f), encoding="utf-8") as fh:
                    walk(json.load(fh))
    here = os.path.dirname(os.path.abspath(__file__))
    for f in sorted(os.listdir(here)):
        # raid_jardinier.py and raid_forgeron.py draw guardians of the Horloger (the Gardener of the Serre d'Avant, the Furnace
        # Smith of the Forge en Boucle), not raid 1's.
        if f.startswith("raid_") and f.endswith(".py") and f not in (os.path.basename(__file__), "raid_jardinier.py", "raid_forgeron.py"):
            with open(os.path.join(here, f), encoding="utf-8") as fh:
                out.update(w for w in re.findall(r'"([a-z0-9_]+)"', fh.read()) if w in known)
    return out


def check_bestiary():
    """Each world's bestiary: ids of data/enemies, none of Asterion's."""
    known = {os.path.splitext(f)[0] for f in os.listdir(os.path.join(ROOT, "data", "enemies")) if f.endswith(".json")}
    ast = asterion_enemies()
    for world, b in WORLD_ENEMIES.items():
        for role, ids in b.items():
            for e in ids:
                assert e in known, (world, role, e, "not in data/enemies")
                assert e not in ast, (world, role, e, "an enemy of Asterion")

# The times of the missions (seconds), read by the game from metadata.raid.missions.
WIND_SECONDS = 24.0   # a key's spring, with 8 players (longer when fewer are in play: game/raid/Missions)
DEFEND_WELL, DEFEND_PRESS = 50.0, 40.0
DEFEND_EVERY = 14.0   # a wave every 14 s while the repair runs
REINFORCE_EVERY = 22.0  # the reinforcements of a key or plate mission while it is under way


class WorldSpec:
    """What raid_asterion.Zone needs of a branch, for a world of the Horloger (one zone, its arena, its armory)."""

    def __init__(self, part, folder, title, title_en, boss, boss_en, zones, objectives, edges, theme):
        self.part, self.folder = part, folder
        self.id = part
        self.short = part
        self.title, self.title_en = title, title_en
        self.gigaboss, self.gigaboss_en = boss, boss_en
        self.zones = zones            # [(id, name, name_en, sub, x, y, inside, event)]
        self.objectives = objectives  # [(id, zone, label, label_en, optional, role, pair, mission, weight)]
        self.edges = edges            # [(a, b, lock, secret)]
        self.theme = theme
        self.gates = set()
        self.zone_names = {z[0]: tr(z[1], z[2]) for z in zones}
        self.zone_en = {z[0]: z[2] for z in zones}
        for o in objectives:
            tr(o[2], o[3])

    def lock_of(self, a, b):
        for x, y, lock, _ in self.edges:
            if {x, y} == {a, b}:
                return lock
        raise ValueError("%s: no edge %d-%d" % (self.part, a, b))

    def passage_lock(self, n, to):
        """The way on (to a zone further on) carries the edge's lock; the way back is always open."""
        return self.lock_of(n, to) if to > n else ""


class WorldZone(A.Zone):
    """A zone of a world of the Horloger: raid_asterion.Zone, its level named and saved in the raid's folder."""

    def __init__(self, spec, n, description, description_en, height=H):
        super().__init__(spec, n, description, description_en, height)
        name = spec.zone_names[n]
        A.EN.pop("Asterion · %s · %s" % (spec.title, name), None)  # Zone's own title: replaced below
        self.L.data["id"] = "%s_%d" % (spec.part, n)
        self.L.data["name"] = tr("L'Horloger · %s" % name, "The Clockmaker · %s" % spec.zone_en[n])
        self.L.data["metadata"]["generator"] = "tools/levelgen/raid_horloger.py"
        self.rng = random.Random(A.hash_seed(spec.part, n))

    def save(self):
        W = self.x
        d = self.L.data
        d["bounds"] = [0, 0, W * T, self.H * T]
        for x in range(0, W, 70):
            self.L.emitter(x, 4, min(W, x + 70), 26, self.th["dust"], 1.2)
        ids = [o["id"] for o in d["objects"]]
        assert len(ids) == len(set(ids)), "duplicate ids in %s zone %d" % (self.spec.part, self.n)
        for o in self.raid["objectives"]:
            assert o["source"] in ids, o
        for p in self.raid["passages"]:
            assert p["rect"][0] + p["rect"][2] <= W * T, p
        out = os.path.join(RAID_DIR, self.spec.folder)
        os.makedirs(out, exist_ok=True)
        A.write_json(os.path.join(out, "zone_%d.json" % self.n), d)
        return d


def px(rect_tiles):
    """A rectangle in tiles (x0, y0, x1, y1) as the metadata's pixels [x, y, w, h]."""
    x0, y0, x1, y1 = rect_tiles
    return [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T]


# ------------------------------------------------------------------ the grid of a world: 5 floors × 5 sectors (the owner's choice)
# Every world of the Horloger is laid out the same way: FIVE FLOORS stacked, each cut in FIVE SECTORS — the central WELL in the
# middle (the whole height of the five floors: the broken mechanism at its bottom, seen from a balcony of every floor), two
# sectors at the west, two at the east. Each wing of each floor is walked one way (the odd floors from the well outwards, the even
# ones from the outside inwards): its first sector holds a checkpoint and an AMBUSH (mini-bosses of the campaign among its waves)
# followed by a GATE (a wall from the slab above to the floor, its door opened by every ambush of its wing up to this floor),
# its second sector a MISSION and the way UP to the next floor (ledge stairs, or a goods lift for several players). Floors are
# closed slabs: the upper floors open only as the group progresses. Two wings: two ways up, so that 8 players (and several
# groups) never pile up; the well is the way down (a piece carried drops to the mechanism through it).
GRID_FLOORS = 5
GRID_TOPS = [74, 60, 46, 32, 18]   # the top row of each floor, from floor 1 (bottom) to floor 5
GRID_H = 80                        # the level's height (rows): rock under floor 1
GRID_ROOF = 4                      # the roof's slab (rows 4-6) over floor 5, the well open to the sky
SECTOR_W = 120                     # each of the four sectors of the wings
WELL_W = 40                        # the central sector
GRID_W = 2 + 2 * SECTOR_W + WELL_W + 2 * SECTOR_W + 2
WEST_OUT, WEST_IN = (2, 2 + SECTOR_W), (2 + SECTOR_W, 2 + 2 * SECTOR_W)
WELL = (WEST_IN[1], WEST_IN[1] + WELL_W)
EAST_IN, EAST_OUT = (WELL[1], WELL[1] + SECTOR_W), (WELL[1] + SECTOR_W, WELL[1] + 2 * SECTOR_W)
SIDES = ("ouest", "est")
SIDE_EN = {"ouest": "West", "est": "East"}
FLOOR_NAMES = {1: ("premier", "first"), 2: ("deuxième", "second"), 3: ("troisième", "third"), 4: ("quatrième", "fourth"), 5: ("cinquième", "fifth")}


def ceiling(f):
    """The first row under the slab over floor `f` (floor f + 1's, or the roof)."""
    return (GRID_TOPS[f] if f < GRID_FLOORS else GRID_ROOF) + 2


def wing(side, f):
    """The two sectors of a wing on floor `f` in the order they are walked, and the direction (+1 east, -1 west): the odd floors
    from the well outwards, the even ones inwards."""
    inner, outer = (WEST_IN, WEST_OUT) if side == "ouest" else (EAST_IN, EAST_OUT)
    outward = f % 2 == 1
    d = (1 if side == "est" else -1) * (1 if outward else -1)
    return (inner, outer) if outward else (outer, inner), d


class Along:
    """Positions in a sector along the way it is walked: u = 0 at its entry, 100 at its exit (a share of its width, SECTOR_W
    tiles), or `t` tiles from its entry (the ends: the way up, the gate), as tiles of the level."""

    def __init__(self, sector, d):
        self.s0, self.s1 = sector
        self.d = d

    @staticmethod
    def tiles(u):
        return int(round(u * SECTOR_W / 100.0))

    def at(self, t):
        return self.s0 + t if self.d > 0 else self.s1 - 1 - t

    def x(self, u):
        return self.at(self.tiles(u))

    def tiles_span(self, t0, t1):
        return (self.s0 + t0, self.s0 + t1) if self.d > 0 else (self.s1 - t1, self.s1 - t0)

    def span(self, u0, u1):
        return self.tiles_span(self.tiles(u0), self.tiles(u1))


def shaft(side, f):
    """The way up from floor `f` (tiles x0, x1, 8 wide) at the exit of its wing's second sector."""
    (_, second), d = wing(side, f)
    return Along(second, d).tiles_span(SECTOR_W - 12, SECTOR_W - 4)


def lift_notch(side, f):
    """Where a goods lift of floor `f` sits in its floor (tiles x0, x1: the shaft but a tile each side)."""
    x0, _ = shaft(side, f)
    return x0 + 1, x0 + 7


# The wing's plan for la Serre d'Avant, floor by floor: its mission (kind), the way up (stairs or a goods lift) and the waves of
# its ambush (per wave: the enemies on the ground, on the ledges, in the air). Each ambush its own composition (never the same
# twice), its roles mixed (the guardians, heavy or rooted, on the ground; the flowers that shoot from the ledges; the worm that
# surfaces under the players; the lights and the shards that fire from the air, the frozen wisp that calls others); its
# mini-bosses (WORLD_ENEMIES["serre"]["minibosses"]) from its third wave: one, then two together in its last, three in the two
# hardest (the fifth floor); never three copies of the same in a wave.
TW, ETW, SQ, ESQ, MY, EMY = "thornwarden", "echo_thornwarden", "spore_queen", "echo_spore_queen", "mycelia", "echo_mycelia"
BU, SF, CB, FB, PH, ES, FW = "burrower", "sporeflower", "cinder_bloom", "frost_bloom", "photophore", "eclat_stellaire", "frost_wisp"
SERRE_PLAN = {
    (1, "ouest"): dict(mission="wind", up="stairs", ambush=[
        ([BU, BU], [SF], [PH]),
        ([BU], [CB, SF], [ES]),
        ([TW, BU], [FB], [PH]),
        ([BU, BU], [SF, CB], [FW]),
        ([SQ, ETW], [SF], [PH])]),
    (1, "est"): dict(mission="hold", up="stairs", ambush=[
        ([BU], [SF, FB], [ES]),
        ([BU, BU], [CB], [PH]),
        ([MY], [SF], [ES, PH]),
        ([BU], [FB, CB], [FW]),
        ([TW, ESQ], [CB], [ES])]),
    (2, "ouest"): dict(mission="carry", up="lift", ambush=[
        ([BU, BU], [CB], [ES]),
        ([BU], [SF], [PH, FW]),
        ([EMY, BU], [FB], []),
        ([BU], [SF, CB], [PH]),
        ([SQ, TW], [FB], [FW])]),
    (2, "est"): dict(mission="defend", up="stairs", ambush=[
        ([BU], [FB, SF], [PH]),
        ([BU, BU], [CB], [ES]),
        ([ETW], [SF], [PH, ES]),
        ([BU], [CB, FB], [FW]),
        ([MY, ESQ], [SF], [ES])]),
    (3, "ouest"): dict(mission="hold", up="stairs", ambush=[
        ([BU, BU], [SF], [FW]),
        ([BU, BU], [CB], [PH]),
        ([BU], [FB, SF], [ES, PH]),
        ([ESQ, BU], [CB], [PH]),
        ([EMY, TW], [SF], [ES])]),
    (3, "est"): dict(mission="wind", up="lift", ambush=[
        ([BU], [CB, SF], [ES]),
        ([BU], [FB, SF], [PH]),
        ([BU, BU], [SF], [FW, PH]),
        ([ETW, BU], [CB], [ES]),
        ([MY, ESQ], [FB], [PH])]),
    (4, "ouest"): dict(mission="defend", up="stairs", ambush=[
        ([BU, BU], [FB], [PH, ES]),
        ([BU], [SF], [FW, ES]),
        ([BU], [CB, FB], [PH]),
        ([TW, BU], [SF], [ES]),
        ([SQ, ETW], [CB], [PH, FW])]),
    (4, "est"): dict(mission="carry", up="stairs", ambush=[
        ([BU], [SF, CB], [PH]),
        ([BU, BU], [FB], [ES]),
        ([BU, BU], [CB], [FW]),
        ([MY, BU], [SF], [PH]),
        ([TW, EMY], [FB], [ES, PH])]),
    (5, "ouest"): dict(mission="wind", up=None, ambush=[
        ([BU, BU], [CB, SF], [ES]),
        ([BU], [FB, CB], [PH, FW]),
        ([SQ, BU], [SF], [ES]),
        ([BU], [CB, FB], [PH]),
        ([MY, TW, ESQ], [SF], [ES])]),
    (5, "est"): dict(mission="hold", up=None, ambush=[
        ([BU], [FB, SF], [PH, ES]),
        ([BU, BU], [CB], [FW, PH]),
        ([TW, BU], [SF], [PH]),
        ([BU, BU], [FB], [ES, FW]),
        ([SQ, ETW, EMY], [CB], [PH])]),
}
# The reinforcements of a key or plate mission (they come while it is under way): a guardian and a companion, then another pair.
SERRE_REINFORCE = {
    "wind": [[(ETW, "entry"), (PH, "centre")], [(BU, "far"), (ES, "centre"), (FW, "centre")]],
    "hold": [[(TW, "far"), (ES, "centre")], [(BU, "entry"), (PH, "centre"), (ES, "centre")]],
}
# The guards of a carry mission's pieces, floor by floor: a guardian and a light (kind, u, rows over the floor).
SERRE_GUARDS = {2: [(SQ, 52, 0), (PH, 60, 6)], 4: [(EMY, 52, 0), (ES, 60, 6)]}
# The guards of the way up at the end of each wing (they wait there: two creatures), in turn.
STAIR_GUARDS = [[(BU, 84, 0), (PH, 80, 7)], [(CB, 84, 0), (ES, 80, 7)], [(FB, 84, 0), (FW, 80, 7)], [(SF, 84, 0), (BU, 78, 0)]]
# The waves of a defended press (one every 14 s, in turn) and of the well's great wheel: its mini-boss in the third wave (the
# repair half done), creatures around it (a guardian every wave buried the simulated players under them).
SERRE_DEFEND = [[(BU, "entry"), (PH, "far"), (ES, "centre")],
                [(BU, "far"), (FW, "centre")],
                [(ETW, "entry"), (ES, "centre")],
                [(BU, "far"), (BU, "entry"), (PH, "centre")]]
SERRE_WELL_DEFEND = [[(BU, "w"), (PH, "e"), (ES, "c")],
                     [(BU, "e"), (FW, "c")],
                     [(TW, "w"), (PH, "c")],
                     [(BU, "e"), (ES, "w"), (PH, "c")]]

# La Forge en Boucle (docs/HORLOGER.md « La Forge en Boucle »): the same grid, its own plan. Its mini-bosses: Pyralis's and the
# Noyau's furnaces (Magmaroth the heavy one, the Cœur du Creuset rooted in its crucible, Ignivore, Pyrogyre and the Forgeron
# Primordial in the air) and their echoes; its creatures: the ember weaver and the small magma gloop on the ground, the cinder
# bloom on the ledges, the drone in the air. Each ambush its own composition and several mini-bosses: two together in its last
# wave; from the fourth floor one more in its third wave and the heaviest ones (the Cœur du Creuset, Pyrogyre: 115 to 120
# health), three together in the last wave of the two hardest (the fifth floor). Heavier than the Serre's, they are fewer, so
# that the world (its loops and their vannes besides) keeps to the owner's 45 to 55 minutes.
MG, EMG, IG, EIG, CH, ECH = "magmaroth", "echo_magmaroth", "ignivore", "echo_ignivore", "crucible_heart", "echo_crucible_heart"
PG, EPG, FC, EFC = "pyrogyre", "echo_pyrogyre", "forge_core", "echo_forge_core"
EW, GS, CI, DT = "ember_weaver", "magma_gloop_small", "cinder_bloom", "drone_titan"
FORGE_PLAN = {
    (1, "ouest"): dict(mission="hold", up="stairs", ambush=[
        ([EW, GS], [CI], [DT]),
        ([EW, EW], [CI], []),
        ([GS, GS], [CI], [DT]),
        ([EW], [CI], [DT]),
        ([EMG, IG], [CI], [DT])]),
    (1, "est"): dict(mission="wind", up="stairs", ambush=[
        ([GS, GS], [CI], [DT]),
        ([EW], [CI, CI], []),
        ([EW, GS], [CI], [DT]),
        ([EW, EW], [CI], []),
        ([MG, EFC], [CI], [DT])]),
    (2, "ouest"): dict(mission="defend", up="stairs", ambush=[
        ([EW, GS], [CI], [DT]),
        ([GS, GS], [CI], [DT]),
        ([EW, EW], [CI], [DT]),
        ([EW], [CI, CI], []),
        ([FC, EMG], [CI], [DT])]),
    (2, "est"): dict(mission="carry", up="lift", ambush=[
        ([EW, EW], [CI], []),
        ([GS], [CI], [DT, DT]),
        ([EW, GS], [CI, CI], []),
        ([EW], [CI], [DT]),
        ([MG, FC], [CI], [DT])]),
    (3, "ouest"): dict(mission="wind", up="lift", ambush=[
        ([GS, GS], [CI, CI], []),
        ([EW, EW], [CI], [DT]),
        ([EW], [CI], [DT, DT]),
        ([EW, GS], [CI], []),
        ([FC, EIG], [CI], [DT])]),
    (3, "est"): dict(mission="hold", up="stairs", ambush=[
        ([EW], [CI], [DT]),
        ([EW, GS, GS], [CI], []),
        ([GS], [CI, CI], [DT]),
        ([EW, EW], [CI], []),
        ([EFC, EIG], [CI], [DT])]),
    (4, "ouest"): dict(mission="carry", up="stairs", ambush=[
        ([EW, GS], [CI], [DT]),
        ([EW, EW], [CI], []),
        ([EPG, GS], [CI], [DT]),
        ([EW], [CI, CI], []),
        ([CH, EIG], [CI], [DT])]),
    (4, "est"): dict(mission="defend", up="stairs", ambush=[
        ([EW, EW], [CI], []),
        ([GS], [CI], [DT]),
        ([ECH, EW], [CI], []),
        ([EW, GS], [CI], [DT]),
        ([PG, EMG], [CI], [DT])]),
    (5, "ouest"): dict(mission="hold", up=None, ambush=[
        ([EW, GS], [CI], [DT]),
        ([EW, EW], [CI], []),
        ([CH, GS], [CI], [DT]),
        ([EW, GS], [CI], []),
        ([MG, EIG, EFC], [CI], [DT])]),
    (5, "est"): dict(mission="wind", up=None, ambush=[
        ([GS, GS], [CI], [DT]),
        ([EW], [CI, CI], []),
        ([PG, EW], [CI], []),
        ([EW, EW], [CI], [DT]),
        ([IG, EMG, EPG], [CI], [DT])]),
}
FORGE_REINFORCE = {
    "wind": [[(EIG, "entry"), (DT, "centre")], [(EW, "far"), (GS, "centre"), (DT, "centre")]],
    "hold": [[(IG, "far"), (DT, "centre")], [(EW, "entry"), (GS, "centre"), (DT, "centre")]],
}
FORGE_GUARDS = {2: [(EMG, 52, 0), (DT, 60, 6)], 4: [(EFC, 52, 0), (DT, 60, 6)]}
FORGE_STAIR_GUARDS = [[(EW, 84, 0), (DT, 80, 7)], [(CI, 84, 0), (GS, 78, 0)], [(GS, 84, 0), (DT, 80, 7)], [(CI, 84, 0), (EW, 78, 0)]]
FORGE_DEFEND = [[(EW, "entry"), (DT, "far"), (GS, "centre")],
                [(GS, "far"), (DT, "centre")],
                [(EMG, "entry"), (DT, "centre")],
                [(EW, "far"), (EW, "entry"), (DT, "centre")]]
FORGE_WELL_DEFEND = [[(EW, "w"), (DT, "e"), (GS, "c")],
                     [(GS, "e"), (DT, "c")],
                     [(MG, "w"), (DT, "c")],
                     [(EW, "e"), (GS, "w"), (DT, "c")]]


def check_plan(plan, bestiary):
    """A world's plan: every enemy of its bestiary, its mini-bosses on the ground only, never three copies of one in a wave, each
    ambush its own composition."""
    allowed = set().union(*bestiary.values())
    seen = set()
    for key, wing in plan.items():
        for ground, ledge, air in wing["ambush"]:
            for e in ground + ledge + air:
                assert e in allowed, (key, e, "not in the world's bestiary")
            for e in ledge + air:
                assert e not in bestiary["minibosses"], (key, e, "a mini-boss on the ground only")
            for e in set(ground + ledge + air):
                assert (ground + ledge + air).count(e) < 3, (key, e, "three copies in a wave")
        comp = tuple(tuple(sorted(g + l + a)) for g, l, a in wing["ambush"])
        assert comp not in seen, (key, "the same composition as another ambush")
        seen.add(comp)


# Where the world's law of time is felt (the brambles' surge on the floor): its wing, floor and sector (stopped once repaired).
SERRE_HAZARD = (1, "ouest")
MISSION_TEXTS = {
    "wind": ("Remonter les clés du %s étage (%s, toutes en même temps)", "Wind the %s floor's keys (%s, all at once)"),
    "hold": ("Tenir les plaques du %s étage (%s) et actionner le levier", "Hold the %s floor's plates (%s) and work the lever"),
    "carry": ("Rapporter les rouages du %s étage (%s) au mécanisme du puits", "Bring the %s floor's cogs (%s) back to the well's mechanism"),
    "defend": ("Défendre le pressoir du %s étage (%s) pendant sa réparation", "Defend the %s floor's press (%s) while it is repaired"),
}
WELL_MISSION = ("serre_grande_roue", ("Défendre la grande roue du puits pendant sa réparation", "Defend the well's great wheel while it is repaired"))
AMBUSH_TEXT = ("Vaincre l'embuscade du %s étage (%s, toutes ses vagues)", "Defeat the %s floor's ambush (%s, all its waves)")

# Each world of the grid: its plan and what fills it (GridBuilder reads it).
SERRE_GRID = dict(world="serre", prefix="serre", plan=SERRE_PLAN, reinforce=SERRE_REINFORCE, guards=SERRE_GUARDS, stair_guards=STAIR_GUARDS,
                  defend=SERRE_DEFEND, well_defend=SERRE_WELL_DEFEND, hazard=SERRE_HAZARD, well_mission=WELL_MISSION, loops=False)
FORGE_HAZARD = (1, "est")
FORGE_WELL_MISSION = ("forge_grand_balancier", ("Défendre le grand balancier du puits pendant sa réparation",
                                                "Defend the well's great pendulum while it is repaired"))
FORGE_GRID = dict(world="forge", prefix="forge", plan=FORGE_PLAN, reinforce=FORGE_REINFORCE, guards=FORGE_GUARDS, stair_guards=FORGE_STAIR_GUARDS,
                  defend=FORGE_DEFEND, well_defend=FORGE_WELL_DEFEND, hazard=FORGE_HAZARD, well_mission=FORGE_WELL_MISSION, loops=True)


def ambush_id(prefix, f, side):
    return "%s_embuscade_%d_%s" % (prefix, f, side)


def mission_id(prefix, f, side, kind):
    return "%s_%s_%d_%s" % (prefix, {"wind": "remontoirs", "hold": "plaques", "carry": "rouages", "defend": "pressoir"}[kind], f, side)


def grid_objectives(prefix, plan, well_mission):
    """The objectives of a world of the grid in a fixed order (their bits never move): its ambushes (floor by floor, west then
    east), its missions (the well's, then floor by floor) with their weights (adding up to 100), its boss last."""
    ambushes, missions = [], []
    for f in range(1, GRID_FLOORS + 1):
        for side in SIDES:
            fr, en = FLOOR_NAMES[f]
            ambushes.append((ambush_id(prefix, f, side), AMBUSH_TEXT[0] % (fr, side.capitalize()), AMBUSH_TEXT[1] % (en, SIDE_EN[side])))
    wid, (wfr, wen) = well_mission
    missions.append((wid, "defend", wfr, wen))
    for f in range(1, GRID_FLOORS + 1):
        for side in SIDES:
            kind = plan[(f, side)]["mission"]
            fr, en = FLOOR_NAMES[f]
            missions.append((mission_id(prefix, f, side, kind), kind, MISSION_TEXTS[kind][0] % (fr, side.capitalize()),
                             MISSION_TEXTS[kind][1] % (en, SIDE_EN[side])))
    # The weights: the well's great wheel 12, the others the rest, as even as possible (the first ones one more).
    rest = 100 - 12
    n = len(missions) - 1
    weights = [12] + [rest // n + (1 if k < rest % n else 0) for k in range(n)]
    return ambushes, [(oid, kind, fr, en, w) for (oid, kind, fr, en), w in zip(missions, weights)]


class GridBuilder:
    """A world of the grid (zone 1), floor by floor and wing by wing (see above)."""

    def __init__(self, z, cfg):
        self.z, self.L, self.th = z, z.L, z.th
        self.e = A.Expedition(z)
        self.cfg = cfg
        self.prefix, self.plan = cfg["prefix"], cfg["plan"]
        self.missions, self.gates, self.coops, self.checkpoints = [], [], [], []
        self.balconies = []
        self.well = None
        self.mechanism = None
        self.sectors = []  # (floor, side, x0, x1, role): the overview's labels (role: « ambush » or the mission's kind; ids only)
        self.loops = []    # the Forge's loop rooms: {id, rect (tiles), plate, vanne, floor, side} (the overview, the checks)

    def ambushes_up_to(self, side, f):
        return [ambush_id(self.prefix, k, side) for k in range(1, f + 1)]

    # ---------------------------------------------------------------- the frame: walls, floors, roof, shafts
    def frame(self):
        z, L = self.z, self.L
        z.slab(0, 0, 2, GRID_H)
        z.slab(GRID_W - 2, 0, GRID_W, GRID_H)
        z.rock(2, GRID_TOPS[0], GRID_W - 2)  # floor 1, the well's bottom included
        for s0, s1 in ((2, WELL[0]), (WELL[1], GRID_W - 2)):
            z.slab(s0, GRID_ROOF, s1, GRID_ROOF + 2)  # the roof over floor 5 (the well open to the sky)
        for f in range(2, GRID_FLOORS + 1):
            top = GRID_TOPS[f - 1]
            # Floor f's slab, open over each way up from floor f - 1 (its stairs, its lift); its upper row notched under its own
            # goods lift (the lift sits in it, flush with the floor: one walks onto it).
            for s0, s1 in ((2, WELL[0]), (WELL[1], GRID_W - 2)):
                ways = [shaft(side, f - 1) for side in SIDES if s0 <= shaft(side, f - 1)[0] < s1]
                notches = [lift_notch(side, f) for side in SIDES if self.plan[(f, side)]["up"] == "lift" and s0 <= lift_notch(side, f)[0] < s1]
                for row, cuts in ((top, sorted(ways + notches)), (top + 1, sorted(ways))):
                    a = s0
                    for c0, c1 in cuts:
                        if c0 > a:
                            z.slab(a, row, c0, row + 1)
                        a = c1
                    if a < s1:
                        z.slab(a, row, s1, row + 1)
            # A balcony over the well on each side: the mechanism and its repair seen from every floor.
            z.ledge(WELL[0], WELL[0] + 3, top)
            z.ledge(WELL[1] - 3, WELL[1], top)
            for bx in (WELL[0], WELL[1] - 3):
                self.balconies.append([bx * T, (top - 4) * T, 3 * T, 4 * T])
                L.light(bx + 1, top - 3, self.th["glow"], 70, flicker=0.2)
        self.balconies.insert(0, [(WELL[0] + 1) * T, (GRID_TOPS[0] - 4) * T, 3 * T, 4 * T])
        self.balconies.insert(1, [(WELL[1] - 4) * T, (GRID_TOPS[0] - 4) * T, 3 * T, 4 * T])

    def stairs(self, side, f):
        """Ledge stairs in the shaft over floor `f` (8 wide), every 3 rows, then onto the slab of the floor above."""
        x0, _ = shaft(side, f)
        top = GRID_TOPS[f - 1]
        for i, dy in enumerate((3, 6, 9, 12)):
            a = x0 if i % 2 == 0 else x0 + 4
            self.z.ledge(a, a + 4, top - dy)
        fr, en = FLOOR_NAMES[f + 1]
        self.L.sign(x0 - 2 if side == "ouest" and f % 2 == 1 else x0 + 10, top, tr("Escalier vers le %s étage" % fr, "Stairs to the %s floor" % en))

    def lift(self, side, f):
        """A goods lift in the shaft over floor `f`: it starts once its players stand on it (and the ambushes of its wing up to
        this floor are beaten), then shuttles by itself."""
        x0, _ = shaft(side, f)
        top = GRID_TOPS[f - 1]
        lift = self.L.moving(x0 + 1, top, 6, 0, -14, speed=60, wait=2.0, active=False)  # in its notch: flush with both floors
        rect = [(x0 + 1) * T, (top - 4) * T, 6 * T, 4 * T]
        self.coops.append({"id": "monte_charge_%d_%s" % (f, side), "rect": rect, "players": 3, "targets": [lift], "action": "open",
                           "ambushes": self.ambushes_up_to(side, f), "label": tr("Monte-charge", "Goods lift"),
                           "message": tr("Le monte-charge démarre : il fait ensuite la navette tout seul",
                                         "The goods lift starts: it then shuttles up and down by itself")})
        self.L.sign(x0 - 2 if x0 > 4 else x0 + 10, top, tr("Monte-charge : il démarre quand 3 joueurs sont dessus, puis fait la navette tout seul.",
                                                            "Goods lift: it starts when 3 players stand on it, then shuttles by itself."))
        self.L.light(x0 + 4, top - 3, "#ffd27a", 100, flicker=0.2)

    # ---------------------------------------------------------------- a wing of a floor
    def build_wing(self, f, side):
        (first, second), d = wing(side, f)
        top, ceil_ = GRID_TOPS[f - 1], ceiling(f)
        a, c = Along(first, d), Along(second, d)
        plan = self.plan[(f, side)]
        fr, en = FLOOR_NAMES[f]
        z, L, e = self.z, self.L, self.e
        # The first sector: a checkpoint where the way from below arrives (floor 1: from the well), then the ambush.
        cp = L.checkpoint(a.x(16), top, tr("%s étage, %s" % (fr.capitalize(), side), "%s floor, %s" % (en.capitalize(), SIDE_EN[side].lower())))
        self.checkpoints.append(cp)
        z.raid["spawns"]["cp:" + cp] = [[a.x(16) * T, top * T]]
        L.orb("health_orb", a.x(20), top - 2)
        if self.cfg["loops"]:
            self.loop_room(f, side, a, top, ceil_)
        # The ambush's room: two ledges over the floor (its creatures on two storeys), its zone over the whole height.
        for u0, u1, dy in ((34, 48, 5), (60, 74, 5), (46, 62, 9)):
            x0, x1 = a.span(u0, u1)
            z.ledge(x0, x1, top - dy)
        spots = {"ground": [a.x(u) for u in (30, 40, 50, 60, 70, 80, 90)], "ledge": [a.x(u) for u in (38, 44, 64, 70, 50, 56)],
                 "air": [a.x(u) for u in (34, 48, 62, 76, 88)]}
        heights = {"ground": 0, "ledge": 5, "air": 7}
        waves = []
        for k, (ground, ledge, air) in enumerate(plan["ambush"]):
            wave = []
            for place, kinds in (("ground", ground), ("ledge", ledge), ("air", air)):
                for i, kind in enumerate(kinds):
                    sx = spots[place][(k * 2 + i) % len(spots[place])]
                    dy = heights[place] if place != "ledge" else (9 if (k + i) % 3 == 2 else 5)
                    if place == "ledge":
                        # On the ledge under it (the ledges at 5 rows: 34-48 and 60-74; at 9 rows: 46-62).
                        sx = a.x(51 if dy == 9 else (41 if (k + i) % 2 == 0 else 67))
                    wave.append(z.enemy(kind, sx, top - dy, patrol=4, flip=(i + k) % 2 == 1, dormant=True))
            waves.append(wave)
        zx0, zx1 = a.tiles_span(Along.tiles(24), SECTOR_W - 4)
        oid = ambush_id(self.prefix, f, side)
        zone = L.combat(zx0, ceil_, zx1, top, waves=";".join(",".join(w) for w in waves), lock=False)
        # An ambush, its mini-bosses (guardians of the campaign) in its waves: never a boss's arena (its fight, its camera).
        next(o for o in L.data["objects"] if o["id"] == zone)["props"]["ambush"] = True
        z.objective(oid, zone, "cleared")
        L.event(zone, "cleared", [{"type": "hint", "params": {"text": tr("L'embuscade du %s étage (%s) est repoussée !" % (fr, side),
                                                                          "The %s floor's ambush (%s) is driven back!" % (en, SIDE_EN[side].lower())),
                                                                      "duration": 3.5}}], delay=0.6)
        L.orb("energy_orb", a.x(55), top - 6)
        # The gate at its exit: a wall from the slab above to the floor, its door opened by every ambush of the wing so far.
        wx = a.at(SECTOR_W - 3)
        z.slab(wx, ceil_, wx + 1, top - 4)
        door = L.door(wx, top - 4, 4)
        self.gates.append({"id": "barrage_%d_%s" % (f, side), "rect": [wx * T, ceil_ * T, T, (top - ceil_) * T], "doors": [door],
                           "ambushes": self.ambushes_up_to(side, f)})
        L.light(wx, top - 5, "#ff6a5a", 80, flicker=0.1)
        # The second sector: the mission, then the way up.
        kind = plan["mission"]
        self.floor = f
        mid = mission_id(self.prefix, f, side, kind)
        waits = self.ambushes_up_to(side, f)
        x0, x1 = c.span(60, 76) if kind == "defend" else c.span(30, 50)  # a defended press stands under no ledge
        z.ledge(x0, x1, top - 5)
        getattr(self, "mission_" + kind)(c, top, mid, waits)
        if (f, side) == self.cfg["hazard"]:
            hx0, hx1 = c.span(2, 86)
            z.y = top
            dz = z.hazard(hx0, hx1, period=75.0, first=50.0)
            if self.th["style"] == "coulee":  # la Forge: its lava flow pours from the wall of its wing
                next(o for o in L.data["objects"] if o["id"] == dz)["props"]["from"] = "east" if side == "est" else "west"
            for u in (8, 60):
                lx0, lx1 = c.span(u, u + 6)
                z.ledge(lx0, lx1, top - 4)
        if kind != "carry":  # a carry's pieces have their own guards (never four together: a pack)
            guards = self.cfg["stair_guards"]
            for kind_, u, dy in guards[(f + (1 if side == "est" else 0)) % len(guards)]:
                z.enemy(kind_, c.x(u), top - dy, patrol=4, flip=c.d > 0)
        if plan["up"] == "stairs":
            self.stairs(side, f)
        elif plan["up"] == "lift":
            self.lift(side, f)
        for sector, role in ((first, "ambush"), (second, kind)):
            self.sectors.append((f, side, sector[0], sector[1], role))
        # Light and decor along the floor.
        for s0, s1 in (first, second):
            for x in range(s0 + 8, s1 - 4, 24):
                L.light(x, top - 6, self.th["glow"], 110, flicker=0.15)
            for x in range(s0 + 3, s1 - 3, 11):
                if z.rng.random() < 0.3:
                    pool = self.th["deco_tall"] if z.rng.random() < 0.35 else self.th["deco_small"]
                    L.decor(z.rng.choice(pool), x, top, flip=z.rng.random() < 0.5, alpha=0.9)

    # ---------------------------------------------------------------- la Forge: the loop room at the arrival of a wing
    def loop_room(self, f, side, a, top, ceil_):
        """The Forge's loop room at the arrival of a wing, before its ambush: a time loop (H11) over it — every LOOP_PERIOD s
        what it holds comes back to its start (its escapement steps, its gear) —, its echo of Nova (H12: each player who came
        in plays the turn before again), the plate of its VANNE (H13) and the vanne at its end: a wall from the slab above to
        the floor and its door, open for good once a player and an echo stand on the plate together (metadata.raid.coop,
        « echoes »: game/raid/RaidRun). Alone, one stands on it for a turn and finds its echo there the next; a group lets one
        of them do it. The checkpoint and the way up from the floor below are in it."""
        z, L = self.z, self.L
        world = self.cfg["world"]
        x0, x1 = a.tiles_span(2, 27)
        lid, _ = L.time_loop(x0, ceil_, x1, top, period=LOOP_PERIOD, world=world, echo=True)
        # Escapement steps (H3) up toward a gear (H1) turning under the slab, an energy orb over its crown: the loop brings them
        # back to their start at each turn (the way up is a matter of timing, never the only way: the floor goes on).
        sx0, _ = a.tiles_span(13, 19)
        L.escapement_stairs(sx0, top - 2, n=3, w_tiles=2, rise=1, interval=1.0, world=world)
        gx = a.x(18)
        L.gear(gx, top - 7, radius_tiles=2, teeth=10, speed=45 if side == "ouest" else -45, solid=False, world=world)
        L.orb("energy_orb", gx, top - 10)
        L.light(gx, top - 8, self.th["glow"], 90, flicker=0.2)
        # The vanne: its plate (4 tiles) against it, the wall and its door.
        px0, _ = a.tiles_span(22, 26)
        wx = a.at(27)
        z.slab(wx, ceil_, wx + 1, top - 4)
        door = L.door(wx, top - 4, 4)
        L.pressure_plate(px0, top, "", w_tiles=4, world=world)
        rect = [px0 * T, (top - 4) * T, 4 * T, 4 * T]
        L.light(px0 + 2, top - 2, "#39f0d8", 80, flicker=0.15)
        L.light(wx, top - 5, "#ffb46a", 80, flicker=0.1)
        L.sign(a.x(9) if f == 1 else a.x(14), top,
               tr("Boucle : toutes les %d s, cette salle revient à son départ et votre écho rejoue le tour d'avant. La vanne s'ouvre "
                  "quand un joueur et un écho tiennent sa plaque ensemble : restez-y un tour, votre écho vous y rejoindra." % LOOP_PERIOD,
                  "Loop: every %d s, this room comes back to its start and your echo plays the turn before again. The vanne opens when a "
                  "player and an echo hold its plate together: stay on it for a turn, your echo will join you there." % LOOP_PERIOD))
        self.coops.append({"id": "vanne_boucle_%d_%s" % (f, side), "rect": rect, "players": 1, "echoes": 1, "targets": [door], "action": "open",
                           "ambushes": self.ambushes_up_to(side, f - 1), "label": tr("Vanne de la boucle", "Loop vanne"),
                           "message": tr("La vanne s'ouvre : un joueur et son écho ont tenu sa plaque ensemble",
                                         "The vanne opens: a player and their echo held its plate together")})
        self.loops.append({"id": lid, "rect": [x0, ceil_, x1, top], "plate": rect, "vanne": wx, "floor": f, "side": side})

    # ---------------------------------------------------------------- the missions (in the second sector of a wing)
    def key_rect(self, kx, floor):
        return [kx * T - 12, (floor - 3) * T, 24, 3 * T]

    def reinforcements(self, c, top, waves):
        at = {"entry": c.x(6), "far": c.x(80), "centre": c.x(43)}
        return [[{"enemy": kind, "at": [at[side] * T + 16 * (i % 3), (top - 7 if kind in FLYERS else top) * T]}
                 for i, (kind, side) in enumerate(wave)] for wave in waves]

    def mission_wind(self, c, top, mid, waits):
        rects = [self.key_rect(c.x(14), top), self.key_rect(c.x(40), top - 5), self.key_rect(c.x(70), top)]
        for r in rects:
            self.L.light(r[0] // T + 1, r[1] // T - 1, "#ffd27a", 70, flicker=0.25)
        self.L.sign(c.x(6), top, tr("Remontoirs : frappez chaque clé avant que son ressort se vide. Il faut qu'elles soient toutes remontées en même temps.",
                                    "Winders: strike each key before its spring runs down. They must all be wound at the same time."))
        self.missions.append({"id": mid, "kind": "wind", "keys": rects, "seconds": WIND_SECONDS, "ambushes": list(waits),
                              "every": REINFORCE_EVERY, "waves": self.reinforcements(c, top, self.cfg["reinforce"]["wind"])})

    def mission_hold(self, c, top, mid, waits):
        plates = []
        for u0, u1, dy, players in ((8, 18, 0, 2), (34, 44, 5, 2), (56, 64, 0, 1)):
            x0, x1 = c.span(u0, u1)
            plates.append({"rect": px((x0, top - dy - 4, x1, top - dy)), "players": players})
            self.L.light((x0 + x1) // 2, top - dy - 2, "#ffd27a", 80, flicker=0.2)
        self.L.sign(c.x(4), top, tr("Plaques : tenez-les toutes en même temps pendant qu'un autre joueur actionne le levier (Interagir).",
                                    "Plates: hold them all at once while another player works the lever (Interact)."))
        self.L.light(c.x(76), top - 3, "#39f0d8", 70, flicker=0.1)
        self.missions.append({"id": mid, "kind": "hold", "plates": plates, "lever": self.key_rect(c.x(76), top), "ambushes": list(waits),
                              "every": REINFORCE_EVERY, "waves": self.reinforcements(c, top, self.cfg["reinforce"]["hold"])})

    def mission_carry(self, c, top, mid, waits):
        homes = [[c.x(20) * T, top * T], [c.x(44) * T, (top - 5) * T], [c.x(72) * T, top * T]]
        for h in homes:
            self.L.light(h[0] // T, h[1] // T - 2, "#ffd27a", 60, flicker=0.3)
        for kind, u, dy in self.cfg["guards"][self.floor]:
            self.z.enemy(kind, c.x(u), top - dy, patrol=5, flip=c.d < 0)
        self.L.sign(c.x(8), top, tr("Pièces : Interagir pour en prendre une, puis la porter au mécanisme du puits (on peut sauter dans le puits). "
                                    "En portant : ni dash ni tir ; touché, vous la lâchez.",
                                    "Pieces: Interact to pick one up, then carry it to the well's mechanism (you may jump down the well). "
                                    "Carrying: no dash, no shot; hit, you drop it."))
        self.missions.append({"id": mid, "kind": "carry", "pieces": homes, "need": len(homes), "piece": "rouage" if c.d < 0 else "ressort",
                              "ambushes": list(waits)})

    def mission_defend(self, c, top, mid, waits):
        x0, x1 = c.span(38, 50)
        mech = px((x0, top - 6, x1, top))
        self.L.sign(c.x(30), top, tr("Pressoir : Interagir lance sa réparation. Défendez-le jusqu'au bout : trop abîmé, la réparation recule.",
                                     "Press: Interact starts its repair. Defend it to the end: too damaged, the repair goes back."))
        self.L.light(c.x(44), top - 6, "#ffd27a", 140, flicker=0.2)
        self.missions.append({"id": mid, "kind": "defend", "mechanism": mech, "seconds": DEFEND_PRESS, "hp": 100, "radius": 112, "damage": 3,
                              "every": DEFEND_EVERY, "waves": self.reinforcements(c, top, self.cfg["defend"]), "ambushes": list(waits)})

    # ---------------------------------------------------------------- the central well
    def central_well(self, well_mission):
        z, L = self.z, self.L
        x0, x1 = WELL
        top = GRID_TOPS[0]
        cx = (x0 + x1) // 2
        # The portal over the great wheel: two steps, its platform, its passage (lock « repair », through the armory).
        z.ledge(x0 + 7, x0 + 11, top - 3)
        z.ledge(x1 - 11, x1 - 7, top - 3)
        z.ledge(cx - 5, cx + 5, top - 6)
        self.mechanism = px((cx - 6, top - 8, cx + 6, top))
        portal = [(cx - 2) * T, (top - 10) * T, 4 * T, 4 * T]
        name, name_en = self.z.spec.zone_names[2], self.z.spec.zone_en[2]
        z.raid["passages"].append({"id": "p1_2", "to": 2, "rect": portal, "lock": "repair", "door": "", "via": LAIR_ARMORY})
        L.sign(cx + 4, top - 6, tr("Portail vers : %s (il s'ouvre quand le monde est réparé)" % name,
                                   "Portal to: %s (it opens once the world is repaired)" % name_en))
        for src in ("2", str(LAIR_ARMORY)):
            z.raid["spawns"][src] = [[(cx - 4) * T, (top - 6) * T], [(cx + 4) * T, (top - 6) * T]]
        z.start([(x0 + 3, top), (x0 + 7, top), (x1 - 7, top), (x1 - 3, top)])
        L.sign(x0 + 14, top, tr("Le puits : le mécanisme brisé se répare ici, mission après mission ; chaque étage le voit de son balcon. À 100 %, le portail s'ouvre.",
                                "The well: the broken mechanism is repaired here, mission after mission; every floor sees it from its balcony. At 100 %, the portal opens."))
        for k in range(GRID_FLOORS):
            L.light(cx, GRID_TOPS[k] - 5, self.th["glow"], 160, flicker=0.15)
        L.emitter(x0 + 2, GRID_ROOF + 2, x1 - 2, top, self.th["dust"], 2.4)
        self.well = {"rect": px((x0, GRID_ROOF, x1, top)), "mechanism": self.mechanism, "portal": "p1_2", "balconies": self.balconies}
        spots = {"w": x0 + 2, "e": x1 - 2, "c": cx}
        wid, _ = well_mission
        ws = [[{"enemy": kind, "at": [spots[side] * T + 12 * (i % 2), (top - 10 if kind in FLYERS else top) * T]} for i, (kind, side) in enumerate(wv)]
              for wv in self.cfg["well_defend"]]
        self.missions.append({"id": wid, "kind": "defend", "mechanism": self.mechanism, "seconds": DEFEND_WELL, "hp": 120, "radius": 112,
                              "damage": 3, "every": DEFEND_EVERY, "waves": ws,
                              "ambushes": [ambush_id(self.prefix, 1, s) for s in SIDES]})
        self.sectors.append((0, "well", x0, x1, "well"))


def build_grid(spec, z, cfg):
    """A world of the grid: the frame, then each floor's two wings, the central well."""
    b = GridBuilder(z, cfg)
    b.frame()
    for f in range(1, GRID_FLOORS + 1):
        for side in SIDES:
            b.build_wing(f, side)
    b.central_well(cfg["well_mission"])
    z.x, z.y = GRID_W, GRID_TOPS[0]
    return b


# What each world of the grid says of itself (its index in WORLDS, its texts, its boss's arena and fight).
SERRE_WORLD = dict(
    index=0, grid=SERRE_GRID, theme=SERRE_THEME, boss_objective=SERRE_BOSS_OBJECTIVE, fight=J,
    inside=("Embuscades à plusieurs mini-boss de Sylvanox (Thornwarden, Reine sporale, Mycélia et leurs échos) à chaque étage",
            "Ambushes with several mini-bosses of Sylvanox (Thornwarden, Spore Queen, Mycelia and their echoes) on every floor"),
    event="Poussée des ronces toutes les 75 s au premier étage, à l'ouest (jusqu'à la réparation)",
    description=("La Serre d'Avant : un monde de racines et de lianes qui poussent trop vite, sur cinq étages autour du puits central. "
                 "Ses missions réparent son mécanisme ; à 100 %, le portail du puits s'ouvre.",
                 "The Greenhouse of Before: a world of roots and vines that grow too fast, on five floors around the central well. "
                 "Its missions repair its mechanism; at 100 %, the well's portal opens."),
    arena=("L'arène du gardien de la Serre : le Jardinier, ses cisailles, ses graines qui deviennent des lianes, ses ronces "
           "et son heure folle.",
           "The arena of the Greenhouse's guardian: the Gardener, its shears, its seeds that turn into vines, its brambles and "
           "its mad hour."))
FORGE_WORLD = dict(
    index=2, grid=FORGE_GRID, theme=FORGE_THEME, boss_objective=FORGE_BOSS_OBJECTIVE, fight=None,  # raid_forgeron (imported below)
    inside=("Embuscades à plusieurs mini-boss des forges (Magmaroth, Ignivore, Cœur du Creuset, Pyrogyre, Forgeron Primordial et leurs "
            "échos) à chaque étage ; une boucle et sa vanne à l'arrivée de chaque aile",
            "Ambushes with several mini-bosses of the forges (Magmaroth, Ignivore, Crucible Heart, Pyrogyre, Primordial Smith and their "
            "echoes) on every floor; a loop and its vanne at the start of each wing"),
    event="Coulée de lave toutes les 75 s au premier étage, à l'est (jusqu'à la réparation)",
    description=("La Forge en Boucle : une fonderie où la même heure recommence sans fin, sur cinq étages autour du puits central. "
                 "À l'arrivée de chaque aile, une boucle ramène la salle à son départ et votre écho rejoue le tour d'avant ; "
                 "ses missions réparent son mécanisme ; à 100 %, le portail du puits s'ouvre.",
                 "The Looping Forge: a foundry where the same hour starts over and over, on five floors around the central well. "
                 "At the start of each wing, a loop brings the room back to its start and your echo plays the turn before again; "
                 "its missions repair its mechanism; at 100 %, the well's portal opens."),
    arena=("L'arène du gardien de la Forge : le Forgeron-fourneau, ses coups de marteau et leurs ondes de choc, ses PV qu'il "
           "rembobine et les échos de ses coups de la boucle d'avant.",
           "The arena of the Forge's guardian: the Furnace Smith, its hammer blows and their shock waves, the health it rewinds "
           "and the echoes of its blows of the loop before."))


def grid_world(world):
    """A world of the grid: zone 1 (the world: 5 floors × 5 sectors), zone 2 (its boss's arena and its fight), zone 9 (the armory
    before it). Returns (spec, levels, the builder)."""
    cfg = world["grid"]
    parts = WORLDS[world["index"]]
    name, name_en = parts[3]
    boss, boss_en = parts[6]
    ambushes, missions = grid_objectives(cfg["prefix"], cfg["plan"], cfg["well_mission"])
    objectives = [(oid, 1, fr, en, False, "ambush", "", "", 0) for oid, fr, en in ambushes]
    objectives += [(oid, 1, fr, en, False, "mission", "", kind, weight) for oid, kind, fr, en, weight in missions]
    objectives.append((world["boss_objective"], 2, "Vaincre %s (une seule fois pour tous)" % boss, "Defeat %s (once for everyone)" % boss_en,
                       False, "gigaboss", "", "", 0))
    assert len(objectives) <= 24, len(objectives)  # the bits of a world's state under the links' (raid::kLinkBit0)
    zones = [(1, name, name_en, "le monde · 5 étages × 5 secteurs · %d missions" % len(missions), 300, 380, tr(*world["inside"]), world["event"]),
             (2, "Arène du %s" % boss.split(" ", 1)[1], "%s's arena" % boss_en.split(" ", 1)[1], "GIGABOSS · %s" % boss, 700, 380,
              tr("%s : sa vie partagée par tous les groupes, il ne tombe qu'une fois" % boss,
                 "%s: its health shared by every group, it falls only once" % boss_en), "")]
    spec = WorldSpec(parts[0], parts[1], name, name_en, boss, boss_en, zones, objectives, [(1, 2, "repair", False)], world["theme"])
    z = WorldZone(spec, 1, world["description"][0], world["description"][1], height=GRID_H)
    b = build_grid(spec, z, cfg)
    for m in b.missions:
        o = next(o for o in objectives if o[0] == m["id"])
        m["label"] = o[2]
        # Its short name (the label without its parenthesis), as the screens say it (« Remonter les clés du premier étage »).
        m["name"] = tr(o[2].split(" (")[0], o[3].split(" (")[0])
    order = [m[0] for m in missions]
    b.missions.sort(key=lambda m: order.index(m["id"]))
    z.raid["missions"] = b.missions
    z.raid["well"] = b.well
    z.raid["gates"] = b.gates
    z.raid["coop"] = b.coops
    z.raid["checkpoints"] = b.checkpoints
    z.raid["grid"] = {"floors": GRID_FLOORS, "sectors": 5, "tops": [t * T for t in GRID_TOPS], "well": [WELL[0] * T, WELL[1] * T],
                      "side": 2 * SECTOR_W, "parts": [{"floor": f, "side": s, "x": [x0 * T, x1 * T], "role": role} for f, s, x0, x1, role in b.sectors]}
    z.raid["repair"] = {"law": tr(*parts[4]), "calm": tr(*parts[5])}
    z1 = z.save()
    z2 = arena(spec, parts[7], world)
    z9 = lair_armory(spec)
    return spec, {1: z1, 2: z2, LAIR_ARMORY: z9}, b


def serre():
    """La Serre d'Avant: zone 1 (the world: the grid of 5 floors × 5 sectors), zone 2 (the Gardener's arena and its fight), zone
    9 (the armory before it)."""
    spec, levels, _ = grid_world(SERRE_WORLD)
    return spec, levels


def forge():
    """La Forge en Boucle: the same grid, its loop rooms and their vannes (H11, H12, H13, with escapements H3 and gears H1), its
    lava flow; zone 2 the Furnace Smith's arena and its fight (tools/levelgen/raid_forgeron.py), zone 9 its armory."""
    spec, levels, _ = grid_world(FORGE_WORLD)
    return spec, levels


# ------------------------------------------------------------------ zone 2: the boss's arena
ARENA_W, ARENA_FLOOR, H2 = A.ARENA_W, A.ARENA_FLOOR, A.H8
assert (ARENA_W, ARENA_FLOOR, H2) == (J.ARENA_W, J.FLOOR, J.H8)  # the Gardener's arena is drawn for these
assert (ARENA_W, ARENA_FLOOR, H2) == (FG.ARENA_W, FG.FLOOR, FG.H8)  # the Furnace Smith's too


def arena(spec, boss_enemy, world=SERRE_WORLD):
    """The boss's arena: an antechamber (the way back to the world, the arrival from the armory), then its boss's arena and its
    fight, as its generator draws it (fight(): raid_jardinier.py for the Gardener — its storeys, its four winding keys —,
    raid_forgeron.py for the Furnace Smith; the boss, its objective, metadata.raid.arena and .gigaboss). Its health is shared by
    every instance that fights it (the server: the reports « world_boss »): it falls once for all."""
    fight = world["fight"] or FG
    z = WorldZone(spec, 2, world["arena"][0], world["arena"][1], height=H2)
    th = spec.theme
    z.y = ARENA_FLOOR
    z.rock(0, ARENA_FLOOR, 32)
    z.passage(1, 1, ARENA_FLOOR)
    z.arrive(1, 9, ARENA_FLOOR)
    z.start([(10, ARENA_FLOOR), (14, ARENA_FLOOR)])
    z.raid["spawns"][str(LAIR_ARMORY)] = [[10 * T, ARENA_FLOOR * T], [14 * T, ARENA_FLOOR * T]]
    z.x = 32
    x0 = z.flat(28)
    z.L.sign(x0 + 6, ARENA_FLOOR, tr(*fight.SIGN))
    z.L.decor(th["deco_tall"][0], x0 + 2, ARENA_FLOOR)
    z.L.light(x0 + 14, ARENA_FLOOR - 6, "#ffd27a", 140, flicker=0.3)
    z.L.emitter(x0 + 14, ARENA_FLOOR - 16, x0 + 28, ARENA_FLOOR, th["dust"], 2.5)
    _, boss_at = fight.fight(A, z, th, world["boss_objective"])
    z.raid["arena"]["boss"] = boss_enemy
    z.raid["arena"]["boss_at"] = boss_at
    return z.save()


# ------------------------------------------------------------------ zone 9: the armory before the arena
def lair_armory(spec):
    """raid_armory.build(lair=True) for a world of the Horloger: the power tablets up on their ledges, the « Prêts » plate
    (every player present: those on it go to the arena together), the way back to the world."""
    th = spec.theme
    W, Hh, F = raid_armory.W, raid_armory.H, raid_armory.F
    L = Level("%s_vestiaire" % spec.part, tr("L'Horloger · %s · Vestiaire" % spec.title, "The Clockmaker · %s · Armory" % spec.title_en), W, Hh)
    L.planet(th["planet"])
    d = L.data
    d["description"] = tr("Le vestiaire de l'arène : chacun ajuste ses pouvoirs pour %s, puis tous les joueurs présents sur la plaque « Prêts »." % spec.gigaboss,
                          "The arena's armory: everyone adjusts their powers for %s, then every player present on the « Ready » plate." % spec.gigaboss_en)
    d["difficulty"] = 1
    d["startPowers"] = list(A.START_POWERS)
    d["maxPowers"] = 4
    d["killY"] = (Hh - 1) * T
    d["timer"] = {"mode": "unlimited", "limit": 3600, "onExpire": "continue", "referenceTime": 600, "challengeMaxDeaths": 0}
    d["medals"] = {"bronze": {}, "silver": {"maxTime": 3000}, "gold": {"maxTime": 2400}, "platinum": {"maxTime": 1800, "maxDeaths": 0}}
    L.solid(0, F, W, Hh, th["ground"])
    L.solid(0, 0, 2, F, th["ground"])
    L.solid(0, 0, W, 2, th["ground"])
    starts = [(8 + k, F) for k in range(0, 16, 2)]
    L.start(*starts[0])
    L.sign(11, F, tr("Vestiaire de l'arène : ajustez vos pouvoirs pour %s. Sautez sur une tablette ; quatre au plus." % spec.gigaboss,
                     "Arena's armory: adjust your powers for %s. Jump onto a tablet; four at most." % spec.gigaboss_en))
    x = 16
    for k, p in enumerate(raid_armory.powers()):
        ledge = F - (raid_armory.LOW if k % 2 == 0 else raid_armory.HIGH)
        L.oneway(x - 1, x + 1, ledge, th["ledge"])
        L.power(x, ledge - 1, p)
        L.data["objects"][-1]["props"].update({"armory": True, "station": True})
        L.light(x, ledge - 3, th["glow"], 46, flicker=0.05)
        x += 5
    assert x <= W - 24, x
    raid_armory.check_reach(L)
    door = L.door(W - 10, F - 4, 4)
    plate = {"id": "vestiaire_prets", "rect": [(W - 20) * T, (F - 4) * T, 8 * T, 4 * T], "players": 8, "targets": [door],
             "action": "open", "label": tr("Prêts", "Ready"),
             "message": tr("Tous les joueurs présents sont prêts : en route vers l'arène !", "Every player present is ready: on to the arena!")}
    L.sign(W - 22, F, tr("Plaque « Prêts » : tous les joueurs présents dessus partent ensemble vers l'arène.",
                         "« Ready » plate: every player present on it leaves for the arena together."))
    L.light(W - 16, F - 3, "#ffd27a", 80, flicker=0.1)
    arena_name, arena_en = spec.zone_names[2], spec.zone_en[2]
    L.sign(W - 4, F, tr("Passage vers : %s" % arena_name, "Way to: %s" % arena_en))
    passages = [{"id": "p%d_2" % LAIR_ARMORY, "to": 2, "rect": [(W - 6) * T, (F - 4) * T, 4 * T, 4 * T], "lock": "", "door": "", "plate": "vestiaire_prets"},
                {"id": "p%d_1" % LAIR_ARMORY, "to": 1, "rect": [2 * T, (F - 4) * T, 2 * T, 4 * T], "lock": "", "door": ""}]
    L.sign(5, F, tr("Retour vers : %s" % spec.zone_names[1], "Back to: %s" % spec.zone_en[1]))
    L.light(3, F - 2, "#9fd8ff", 70, flicker=0.05)
    spawns = {"start": [[sx * T, sy * T] for sx, sy in starts]}
    spawns["1"] = spawns["start"]
    d["metadata"] = {"generator": "tools/levelgen/raid_horloger.py",
                     "raid": {"branch": spec.id, "zone": LAIR_ARMORY, "spawns": spawns, "passages": passages, "objectives": [],
                              "magma": None, "sealed": None, "coop": [plate]}}
    ids = [o["id"] for o in d["objects"]]
    assert len(ids) == len(set(ids)), spec.part
    A.write_json(os.path.join(RAID_DIR, spec.folder, "armory_lair.json"), d)
    return d


# ------------------------------------------------------------------ how long a world takes (8 players)
def mission_seconds(level):
    """The missions of a world (the model of raid_asterion.estimate_minutes, its numbers): a carry is the way back from its
    farthest piece to the well's edge (the pieces carried in parallel, without a dash: 70 % of the speed), the drop and the
    walk to the mechanism, its pickups; a key mission a tour of its keys, a plate mission gathering the players, and their
    reinforcements (two waves come while one runs); a defence its seconds and its waves' health (fought while the repair runs:
    half of it overlaps)."""
    raid = level["metadata"]["raid"]
    well = raid["well"]["rect"]
    t = 0.0
    for m in raid["missions"]:
        if m["kind"] == "carry":
            far = max(min(abs(p[0] - well[0]), abs(p[0] - (well[0] + well[2]))) for p in m["pieces"]) / T
            t += far / (A.GROUP_SPEED * 0.7) + 25.0
            # Dropped down the well with their pieces, the carriers climb back to their floor: the wings of the floors under
            # it, one after the other (their ambushes beaten already).
            if "grid" in raid:
                floor = next((k + 1 for k, top in enumerate(raid["grid"]["tops"]) if abs(m["pieces"][0][1] - top) <= 6 * T), 1)
                t += (floor - 1) * raid["grid"]["side"] / A.GROUP_SPEED
        elif m["kind"] in ("wind", "hold"):
            t += 40.0 if m["kind"] == "wind" else A.COOP_TIME + 20.0
            t += sum(A.enemy_hp(e["enemy"]) for k in range(2) for e in m["waves"][k % len(m["waves"])]) / A.GROUP_DPS
        elif m["kind"] == "defend":
            n = int(m["seconds"] // m["every"]) + 1
            hp = sum(A.enemy_hp(e["enemy"]) for k in range(n) for e in m["waves"][k % len(m["waves"])])
            t += m["seconds"] + hp / A.GROUP_DPS * 0.5
    return t


def estimate_minutes(level):
    """The world for a group of 8 (raid_asterion.estimate_minutes' numbers: 2 tiles a second, 4 health a second, 8 s a wave,
    30 s a mechanism for several players): the group splits in two, one half up each wing (the two ways up), so the walk is
    the five floors of one wing; every enemy of the level and every wave of its ambushes, the goods lifts and their rides,
    and the missions."""
    raid = level["metadata"]["raid"]
    grid = raid["grid"]
    walk = grid["floors"] * grid["side"] / A.GROUP_SPEED
    hp = sum(A.enemy_hp(o["props"]["enemy"]) for o in level["objects"] if o["type"] == "enemy" and not o["props"].get("boss"))
    waves = sum(len([w for w in o["props"].get("waves", "").split(";") if w]) for o in level["objects"] if o["type"] == "combat_zone")
    t = walk + hp / A.GROUP_DPS + waves * A.WAVE_TIME
    for c in raid.get("coop", []):
        # A vanne of the Forge: on the way, one player stays on its plate a whole turn, until its echo comes back there (the
        # others go on); a goods lift: the group gathered on it.
        t += LOOP_PERIOD + 5.0 if c.get("echoes") else A.COOP_TIME
        for o in level["objects"]:
            if o["id"] in c["targets"] and o["type"] == "moving_platform":
                t += 2 * abs(o["props"]["dy"]) / max(1.0, o["props"]["speed"])
    return (t + mission_seconds(level)) / 60.0


# ------------------------------------------------------------------ checks
def covered(lv, x, row):
    """Whether tile (x, row) is inside a solid or a door of the level."""
    px_, py_ = x * T + T // 2, row * T + T // 2
    return any(o["type"] in ("solid", "door") and o["rect"][0] <= px_ < o["rect"][0] + o["rect"][2] and o["rect"][1] <= py_ < o["rect"][1] + o["rect"][3]
               for o in lv["objects"])


def check_world(cat, levels, cfg=SERRE_GRID):
    """The catalog and the levels agree, and the grid is closed: each floor's slab whole but for the ways up from the floor under
    it and the well; each gate a wall (or its door) from the slab over it to the floor, waiting for every ambush of its wing up to
    its floor; each mission and lift waiting for the same; every ambush an objective; no pack outside an ambush; the weights
    add up to 100; each edge its passages. La Forge: each wing's loop room (its loop, its echo, its plate, its vanne: a wall to the
    slab above, waiting for the ambushes of its wing below), nothing of an ambush in a loop (no enemy, no door would come back)."""
    lv1 = levels[1]
    raid = lv1["metadata"]["raid"]
    # The owner's wish: no monster of raid 1 here, each world its own bestiary.
    check_bestiary()
    check_plan(cfg["plan"], WORLD_ENEMIES[cfg["world"]])
    ast = asterion_enemies()
    known = {os.path.splitext(f)[0] for f in os.listdir(os.path.join(ROOT, "data", "enemies")) if f.endswith(".json")}
    for zid, lv in levels.items():
        used = {o["props"]["enemy"] for o in lv["objects"] if o["type"] == "enemy"}
        for m in lv["metadata"]["raid"].get("missions", []):
            used.update(e["enemy"] for wv in m.get("waves", []) for e in wv)
        assert not (used & ast), (zid, "enemies of Asterion", sorted(used & ast))
        assert used <= known, (zid, sorted(used - known))
    sources = {o["source"]: o["id"] for o in raid["objectives"]}
    roles = {o["id"]: o for o in cat["objectives"]}
    missions = [o for o in cat["objectives"] if o["role"] == "mission"]
    assert sum(o["weight"] for o in missions) == 100, sum(o["weight"] for o in missions)
    assert sorted(m["id"] for m in raid["missions"]) == sorted(o["id"] for o in missions)
    for o in lv1["objects"]:
        if o["type"] == "combat_zone":
            assert o["id"] in sources and roles[sources[o["id"]]]["role"] == "ambush", ("an ambush that is not an objective", o["id"])

    def wing_of(oid):
        parts = oid.split("_")
        return int(parts[-2]), parts[-1]

    def up_to(side, f):
        return sorted(o["id"] for o in cat["objectives"] if o["role"] == "ambush" and wing_of(o["id"])[1] == side and wing_of(o["id"])[0] <= f)

    for g in raid["gates"]:
        f, side = int(g["id"].split("_")[1]), g["id"].split("_")[2]
        assert sorted(g["ambushes"]) == up_to(side, f), (g["id"], g["ambushes"])
        col = g["rect"][0] // T
        for row in range(g["rect"][1] // T, (g["rect"][1] + g["rect"][3]) // T):
            assert covered(lv1, col, row), (g["id"], "a way past it", row)
        assert covered(lv1, col, g["rect"][1] // T - 1), (g["id"], "no slab over it")
    for m in raid["missions"]:
        if m["id"] == cfg["well_mission"][0]:
            assert sorted(m["ambushes"]) == sorted(ambush_id(cfg["prefix"], 1, s) for s in SIDES), m["id"]
            continue
        f, side = wing_of(m["id"])
        assert sorted(m["ambushes"]) == up_to(side, f), (m["id"], m["ambushes"])
    for c in raid["coop"]:
        f, side = int(c["id"].split("_")[2]), c["id"].split("_")[3]
        # A goods lift waits for its wing's ambushes up to its floor; a vanne (at the arrival of a wing) for those under it.
        assert sorted(c["ambushes"]) == up_to(side, f - 1 if c.get("echoes") else f), (c["id"], c["ambushes"])
    loops = [o for o in lv1["objects"] if o["type"] == "time_loop"]
    vannes = [c for c in raid["coop"] if c.get("echoes")]
    assert len(vannes) == (2 * GRID_FLOORS if cfg["loops"] else 0) == len(loops), (len(vannes), len(loops))
    for lp in loops:
        box = lp["rect"]
        inside = lambda r: box[0] <= r[0] + r[2] / 2 < box[0] + box[2] and box[1] <= r[1] + r[3] / 2 < box[1] + box[3]
        echo = [o for o in lv1["objects"] if o["type"] == "nova_echo" and o["props"]["loop"] == lp["id"]]
        assert len(echo) == 1, (lp["id"], "its echo of Nova")
        plate = [c for c in vannes if inside(c["rect"])]
        assert len(plate) == 1, (lp["id"], "the plate of its vanne")
        door = next(o for o in lv1["objects"] if o["id"] == plate[0]["targets"][0])
        assert door["type"] == "door" and not inside(door["rect"]), (lp["id"], "its vanne outside it (a door in a loop comes back shut)")
        col = int(door["rect"][0] // T)
        for row in range(int(box[1] // T), int((box[1] + box[3]) // T)):
            assert covered(lv1, col, row), (lp["id"], "a way past its vanne", row)
        for o in lv1["objects"]:
            assert not (o["type"] in ("enemy", "combat_zone", "door", "lever", "moving_platform") and inside(o["rect"])), (lp["id"], o["id"], o["type"])
        assert any(o["type"] == "pressure_plate" and inside(o["rect"]) for o in lv1["objects"]), lp["id"]
        assert any(o["type"] == "escapement" and inside(o["rect"]) for o in lv1["objects"]), lp["id"]
        assert any(o["type"] == "gear" and inside(o["rect"]) for o in lv1["objects"]), lp["id"]
    # Titan 12's rule, floor by floor (raid_asterion.loose_packs reads one floor): no pack of four or more enemies outside an
    # ambush, each within 24 tiles of the next, on a floor.
    listed = {i for o in lv1["objects"] if o["type"] == "combat_zone" for w_ in o["props"].get("waves", "").split(";") for i in w_.split(",") if i}
    for f in range(1, GRID_FLOORS + 1):
        band = (ceiling(f) * T - 16 * T, GRID_TOPS[f - 1] * T)
        loose = sorted((o for o in lv1["objects"] if o["type"] == "enemy" and o["id"] not in listed
                        and band[0] < o["rect"][1] + o["rect"][3] <= band[1] + 2), key=lambda o: o["rect"][0])
        packs = []
        for o in loose:
            if not packs or o["rect"][0] - packs[-1][-1]["rect"][0] > 24 * T:
                packs.append([])
            packs[-1].append(o)
        assert all(len(pk) < 4 for pk in packs), ("a pack outside an ambush", f, [[o["id"] for o in pk] for pk in packs if len(pk) >= 4])
    # The floors are closed: the only ways up are the shafts at the end of each wing (and nothing climbs the well).
    for f in range(2, GRID_FLOORS + 1):
        holes = [shaft(side, f - 1) for side in SIDES]
        for x in range(2, GRID_W - 2):
            if WELL[0] <= x < WELL[1] or any(h0 <= x < h1 for h0, h1 in holes):
                continue
            # (the upper row is notched under a goods lift, which fills it: the lower row stays whole)
            assert covered(lv1, x, GRID_TOPS[f - 1] + 1), ("a hole in floor", f, x)
    for x in range(2, GRID_W - 2):
        if not (WELL[0] <= x < WELL[1]):
            assert covered(lv1, x, GRID_ROOF), ("a hole in the roof", x)
    for row in range(0, GRID_H):
        assert covered(lv1, 0, row) and covered(lv1, GRID_W - 1, row), ("a way round the walls", row)
    for e in cat["edges"]:
        for a, b in ((e["a"], e["b"]), (e["b"], e["a"])):
            ps = [p for p in levels[a]["metadata"]["raid"]["passages"] if p["to"] == b]
            assert len(ps) == 1, (a, b)
            assert ps[0]["lock"] == (e["lock"] if b > a else ""), (a, b, ps[0]["lock"])
    assert str(LAIR_ARMORY) in lv1["metadata"]["raid"]["spawns"] and "2" in lv1["metadata"]["raid"]["spawns"]


# ------------------------------------------------------------------ the film of a world repaired
# Played to every player of an instance who is in the world at the step its repair reaches 100 % (over the raid, which keeps
# running): its mechanism starts again, its law of time calms down, the portal opens. Made with the story engine and the
# existing pictures of raid 2 (assets/stories/horloger, animations/stories/horloger_*: the gears, the brass pieces, the world's
# picture, its vines, its guardian's silhouette, the tear of time): nothing drawn for it alone.
FILM_SHOTS = [
    ("rouages", 7.0, ("Les pièces reprennent leur place. Le mécanisme repart.", "The pieces fall back into place. The mechanism starts again.")),
    ("monde", 7.0, ("%s : %s.", "%s: %s.")),
    ("portail", 7.0, ("", "")),
]


def _gear(eid, anim, x, y, scale, clip, a0, a1, t0, t1):
    return {"id": eid, "sprite": "animations/stories/horloger_%s.json" % anim, "depth": 1.0,
            "keys": [{"t": 0.0, "pos": [x, y], "scale": scale, "alpha": a0, "clip": clip}, {"t": t0, "alpha": a0, "ease": "linear"},
                     {"t": t1, "alpha": a1}]}


def write_film(spec, world):
    """data/raids/horloger_<dir>_reparee.json (the shots: captions, lengths, titles; English with --en) and its scenes."""
    part, folder, hour, name, law, calm, boss, enemy, colour = world
    # Its law of time calming down (held from 2 s, the story engine's « hold »): the Serre's vines (below), the Forge's anvils
    # that strike the same hour again and again, then stop.
    law_calmed = None
    if folder == "forge":
        law_calmed = [{"id": "enclume%d" % k, "sprite": "animations/stories/horloger_enclume.json", "depth": 0.85, "hold": [2.0],
                       "keys": [{"t": 0.0, "pos": [150.0 + 330.0 * k, 520.0], "scale": 1.6 + 0.2 * (k % 2), "clip": "frappe", "offset": 0.21 * k}]}
                      for k in range(3)]
    shots = []
    for scene, length, (fr, en) in FILM_SHOTS:
        shot = {"scene": scene, "duration": length, "text": ""}
        if scene == "rouages":
            shot["text"] = tr(fr, en)
        elif scene == "monde":
            shot["text"] = tr(fr % (name[0], calm[0][0].lower() + calm[0][1:]), en % (name[1], calm[1][0].lower() + calm[1][1:]))
        else:
            shot["titles"] = [{"t": 0.8, "to": 6.6, "text": tr("%s EST RÉPARÉE" % name[0].upper(), "%s IS REPAIRED" % name[1].upper()),
                               "subtitle": tr("Le portail du puits est ouvert", "The well's portal is open"),
                               "pos": [0.5, 0.36], "width": 0.84, "size": 60, "color": spec.theme["glow"]}]
        shots.append(shot)
    film = {"format": "cosmic.film", "version": 1,
            "comment": "Written by tools/levelgen/raid_horloger.py: the film of a world of the Horloger repaired (docs/HORLOGER.md), played to "
                       "every player of an instance in the world at the step its repair reaches 100 %. Its scenes are in the file next to it.",
            "boss": "horloger", "kind": "film", "title": tr("%s EST RÉPARÉE" % name[0].upper(), "%s IS REPAIRED" % name[1].upper()),
            "color": colour, "accent": "#39f0d8", "music": "music/mecanisme_balancier.ogg",
            "scenes": "raids/horloger_%s_reparee_scenes.json" % folder, "shots": shots}
    tick = [{"sound": "sounds/story_tick.wav" if k % 2 == 0 else "sounds/story_tock.wav", "t": float(k), "volume": 0.35, "pitch": 1.0} for k in range(3)]
    rouages = {
        "size": [960, 540], "length": 7.0, "backdrop": "#05060c",
        "camera": [{"t": 0.0, "pos": [480.0, 280.0], "zoom": 1.0, "ease": "linear"}, {"t": 7.0, "pos": [480.0, 290.0], "zoom": 1.12}],
        "flash": [{"t": 3.1, "in": 0.1, "out": 0.9, "color": "#fff2c0", "alpha": 0.35}],
        "sfx": tick + [{"sound": "sounds/story_gong.wav", "t": 3.1, "volume": 0.7, "duck": True},
                       {"sound": "sounds/story_servo.wav", "t": 3.5, "volume": 0.45, "pitch": 1.0},
                       {"sound": "sounds/story_tick.wav", "t": 4.4, "volume": 0.45, "pitch": 1.2},
                       {"sound": "sounds/story_tock.wav", "t": 5.4, "volume": 0.45, "pitch": 1.2},
                       {"sound": "sounds/story_tick.wav", "t": 6.4, "volume": 0.45, "pitch": 1.2}],
        "elements": [
            {"id": "lueur", "glow": "#ffd27a", "radius": 320.0, "depth": 0.5,
             "keys": [{"t": 0.0, "pos": [480.0, 300.0], "alpha": 0.08}, {"t": 3.0, "alpha": 0.15, "ease": "linear"}, {"t": 3.6, "alpha": 0.45}],
             "pulse": [0.2, 1.0]},
            _gear("grand_arret", "engrenage_grand", 480.0, 300.0, 3.4, "arret", 1.0, 0.0, 3.0, 3.4),
            _gear("grand_tourne", "engrenage_grand", 480.0, 300.0, 3.4, "tourne", 0.0, 1.0, 3.0, 3.4),
            _gear("moyen_arret", "engrenage_moyen", 292.0, 352.0, 2.5, "arret", 1.0, 0.0, 3.0, 3.4),
            _gear("moyen_tourne", "engrenage_moyen", 292.0, 352.0, 2.5, "tourne", 0.0, 1.0, 3.0, 3.4),
            _gear("petit_arret", "engrenage_petit", 660.0, 368.0, 2.3, "arret", 0.6, 0.0, 3.0, 3.4),
            _gear("petit_tourne", "engrenage_petit", 660.0, 368.0, 2.3, "tourne", 0.0, 1.0, 3.0, 3.4),
        ] + [
            {"id": "piece%d" % k, "sprite": "animations/stories/horloger_laiton.json", "depth": 1.1,
             "keys": [{"t": 0.0, "pos": start, "scale": 2.6, "alpha": 1.0, "clip": clip}, {"t": 2.8, "pos": end, "ease": "in"},
                      {"t": 3.1, "alpha": 0.0}]}
            for k, (clip, start, end) in enumerate((("rouage", [-60.0, 120.0], [430.0, 280.0]), ("ressort", [1020.0, 160.0], [540.0, 300.0]),
                                                     ("rouage", [480.0, 620.0], [470.0, 330.0])))
        ] + [
            {"id": "etincelles", "particles": "dust", "color": "#ffe6a0", "area": [300.0, 200.0, 360.0, 200.0], "depth": 1.2,
             "keys": [{"t": 0.0, "alpha": 0.0}, {"t": 3.1, "alpha": 0.0, "ease": "step"}, {"t": 3.2, "alpha": 0.9}]},
        ]}
    monde = {
        "size": [960, 540], "length": 7.0, "backdrop": "#04040a",
        "camera": [{"t": 0.0, "pos": [470.0, 280.0], "zoom": 1.04, "ease": "linear"}, {"t": 7.0, "pos": [490.0, 270.0], "zoom": 1.1}],
        "sfx": [{"sound": "sounds/story_glow.wav", "t": 0.6, "volume": 0.35, "pitch": 1.2},
                {"sound": "sounds/story_freeze.wav", "t": 2.0, "volume": 0.4, "pitch": 1.4},
                {"sound": "sounds/story_tick.wav", "t": 3.0, "volume": 0.3, "pitch": 1.0},
                {"sound": "sounds/story_tock.wav", "t": 4.0, "volume": 0.3, "pitch": 1.0},
                {"sound": "sounds/story_tick.wav", "t": 5.0, "volume": 0.3, "pitch": 1.0},
                {"sound": "sounds/story_tock.wav", "t": 6.0, "volume": 0.3, "pitch": 1.0}],
        "elements": [
            {"id": "monde", "layer": "stories/horloger/monde_%s.png" % folder, "depth": 0.4, "drift": [-3.0, 0.0],
             "keys": [{"t": 0.0, "pos": [-60.0, -40.0], "scale": 2.2}]},
        ] + (law_calmed if law_calmed is not None else [
            # Its vines grow too fast, then calm down: their time held from 2 s (the story engine's « hold »).
            {"id": "lianes%d" % k, "sprite": "animations/stories/horloger_lianes.json", "depth": 0.85, "hold": [2.0],
             "keys": [{"t": 0.0, "pos": [90.0 + 200.0 * k, 560.0], "scale": 1.9 + 0.2 * (k % 2), "clip": "pousse", "offset": 0.17 * k}]}
            for k in range(5)
        ]) + [
            {"id": "gardien", "sprite": "animations/stories/horloger_gardien.json", "depth": 0.6, "pulse": [0.15, 0.13],
             "keys": [{"t": 0.0, "pos": [760.0, 580.0], "scale": 1.445, "alpha": 0.0, "clip": folder}, {"t": 3.5, "alpha": 0.0, "ease": "linear"},
                      {"t": 6.5, "alpha": 0.55}]},
            {"id": "feuilles" if folder == "serre" else "braises", "particles": "dust", "color": "#8fe8a0" if folder == "serre" else "#ffb46a",
             "area": [60.0, 100.0, 840.0, 400.0], "depth": 0.9, "keys": [{"t": 0.0, "alpha": 0.6}]},
            {"id": "vitre", "sprite": "animations/stories/horloger_verre.json", "depth": 1.2, "blend": "add",
             "keys": [{"t": 0.0, "pos": [480.0, 330.0], "scale": 4.3, "alpha": 0.35, "clip": "reflet", "offset": 0.8}]},
        ]}
    portail = {
        "size": [960, 540], "length": 7.0, "backdrop": "#05040c",
        "camera": [{"t": 0.0, "pos": [480.0, 270.0], "zoom": 1.0, "ease": "linear"}, {"t": 7.0, "pos": [480.0, 270.0], "zoom": 1.15}],
        "flash": [{"t": 0.5, "in": 0.1, "out": 0.8, "color": "#c8a0ff", "alpha": 0.3}],
        "sfx": [{"sound": "sounds/story_tear.wav", "t": 0.4, "volume": 0.6, "pitch": 1.1},
                {"sound": "sounds/story_amb_space.wav", "t": 0.0, "volume": 0.25, "fade": 0.6, "loop": True}],
        "elements": [
            {"id": "lueur", "sprite": "animations/stories/horloger_dechirure_lueur.json", "depth": 0.9, "blend": "add",
             "keys": [{"t": 0.0, "pos": [480.0, 300.0], "scale": 2.4, "alpha": 0.0, "clip": "ouverture"}, {"t": 0.4, "alpha": 0.0, "ease": "linear"},
                      {"t": 1.2, "alpha": 0.8}]},
            {"id": "portail", "sprite": "animations/stories/horloger_dechirure.json", "depth": 1.0,
             "keys": [{"t": 0.0, "pos": [480.0, 300.0], "scale": 2.4, "alpha": 0.0, "clip": "ouverture"}, {"t": 0.4, "alpha": 0.0, "ease": "linear"},
                      {"t": 1.0, "alpha": 1.0}]},
            _gear("roue", "engrenage_grand", 480.0, 470.0, 2.2, "tourne", 0.0, 0.9, 0.2, 1.6),
            {"id": "poussiere", "particles": "dust", "color": "#d6a8ff", "area": [280.0, 120.0, 400.0, 360.0], "depth": 1.1, "keys": [{"t": 0.0, "alpha": 0.5}]},
        ]}
    scenes = {"format": "cosmic.film_scenes", "version": 1,
              "comment": "Written by tools/levelgen/raid_horloger.py (write_film): the scenes of the film of a world repaired. Never edit by hand.",
              "scenes": {"rouages": rouages, "monde": monde, "portail": portail}}
    # Next to the films of the raids (data/raids: the story engine reads « scenes » under data/).
    out = os.path.join(ROOT, "data", "raids")
    A.write_json(os.path.join(out, "horloger_%s_reparee.json" % folder), film)
    A.write_json(os.path.join(out, "horloger_%s_reparee_scenes.json" % folder), scenes)


# ------------------------------------------------------------------ the catalogs
def world_catalog(spec, minutes, missions=()):
    zones = [{"id": n, "name": name, "sub": sub, "x": x, "y": y, "level": "zone_%d.json" % n, "inside": inside, "event": event,
              "secret": False, "boss": n == 2, "groups_required": 1, "minutes": minutes.get(n, 0)}
             for n, name, _, sub, x, y, inside, event in spec.zones]
    objectives = []
    for i, (oid, zone, label, _, opt, role, pair, mission, weight) in enumerate(spec.objectives):
        o = {"id": oid, "index": i, "zone": zone, "label": label, "optional": opt, "role": role, "pair": pair}
        if role == "mission":
            o["mission"] = mission
            o["weight"] = weight
            # The ambushes it waits for (the gates between it and the well): the server refuses it before them.
            o["ambushes"] = next((list(m["ambushes"]) for m in missions if m["id"] == oid), [])
        objectives.append(o)
    locks = {"repair": {"hint": tr("le portail s'ouvre quand %s est réparée (toutes ses missions et ses embuscades)" % spec.title,
                                   "the portal opens once %s is repaired (all its missions and ambushes)" % spec.title_en),
                        "message": tr("%s est réparée : le portail du puits s'ouvre !" % spec.title,
                                      "%s is repaired: the well's portal opens!" % spec.title_en),
                        "objective": tr("réparer %s (toutes ses missions)" % spec.title, "repair %s (all its missions)" % spec.title_en)}}
    return {"id": spec.id, "revision": WORLD_REVISIONS[spec.folder], "raid": "horloger", "branch": spec.part, "world": spec.folder,
            "name": spec.title.upper(), "gigaboss": spec.gigaboss, "start_zone": 1, "generators_needed": 0, "lock_texts": locks,
            "zones": zones, "edges": [{"a": a, "b": b, "lock": lock, "secret": s} for a, b, lock, s in spec.edges],
            "objectives": objectives}


def raid_catalog(open_parts):
    worlds = []
    for part, folder, hour, name, law, calm, boss, enemy, colour in WORLDS:
        opened = part in open_parts
        worlds.append({"part": part, "id": part, "dir": folder, "hour": hour, "name": tr(*name), "law": tr(*law), "calm": tr(*calm),
                       "boss": tr(*boss), "boss_enemy": enemy, "color": colour, "open": opened,
                       "reason": "" if opened else tr(*CLOSED_REASON)})
    fid, fname, fdesc, flabel = FINAL
    return {"format": "cosmic.raid_horloger", "revision": HORLOGER_REVISION, "raid": "horloger",
            "comment": "Written by tools/levelgen/raid_horloger.py: raid 2, the Clockmaker (docs/HORLOGER.md), its six worlds in the "
                       "order of the hours of its dial (open: a world whose map exists; closed: its reason), the final route and "
                       "the Nameless (sealed until the six guardians fall). Never edit by hand.",
            "name": "L'HORLOGER", "minutes": RAID_MINUTES, "worlds": worlds,
            "final": {"id": fid, "name": tr(*fname), "description": tr(*fdesc), "sealed": tr(*flabel)},
            "innomme": {"name": tr(*INNOMME[0]), "description": tr(*INNOMME[1])}}


# ------------------------------------------------------------------ the overview of a world (--map FILE.png)
MAP_NAMES = {"thornwarden": "T", "echo_thornwarden": "t", "spore_queen": "Q", "echo_spore_queen": "q", "mycelia": "M", "echo_mycelia": "m"}
MAP_ROLES = {"thornwarden": "Thornwarden (gardien lourd : charge, frappe le sol, ronces)", "echo_thornwarden": "Écho de Thornwarden",
             "spore_queen": "Reine sporale (enracinée : morsures, pluie de spores)", "echo_spore_queen": "Écho de la Reine sporale",
             "mycelia": "Mycélia (cages, tourbillons, spores qui suivent)", "echo_mycelia": "Écho de Mycélia"}
FORGE_MAP_NAMES = {"magmaroth": "M", "echo_magmaroth": "m", "ignivore": "I", "echo_ignivore": "i", "crucible_heart": "C",
                   "echo_crucible_heart": "c", "pyrogyre": "P", "echo_pyrogyre": "p", "forge_core": "F", "echo_forge_core": "f"}
FORGE_MAP_ROLES = {"magmaroth": "Magmaroth (lourd : marteau, ruée, gerbes de magma)", "echo_magmaroth": "Écho de Magmaroth",
                   "ignivore": "Ignivore (volant : flammes, piqués)", "echo_ignivore": "Écho d'Ignivore",
                   "crucible_heart": "Cœur du Creuset (enraciné : coulées, gerbes)", "echo_crucible_heart": "Écho du Cœur du Creuset",
                   "pyrogyre": "Pyrogyre (volant : anneaux de feu)", "echo_pyrogyre": "Écho de Pyrogyre",
                   "forge_core": "Forgeron Primordial (volant : creusets, chaînes)", "echo_forge_core": "Écho du Forgeron Primordial"}
MARGIN = 34  # the overview's left margin (the floors' numbers)
MAP_KINDS = {"carry": "Porter des pièces", "wind": "Remonter les clés", "hold": "Tenir les plaques", "defend": "Défendre la réparation"}


def overview(level, path, scale=3, names=None, roles=None, hazard="poussée des ronces"):
    """A reduced picture of the whole world (PIL): its five floors and five sectors, the central well and its balconies, the
    gates, the ways up (stairs, lifts), the ambushes (their zone; their mini-bosses counted in their label), the missions (keys,
    plates and lever, pieces and their guards, defended mechanisms), the checkpoints, the world's law; each sector labelled
    (fitted to its width: never over the next one nor out of the picture), a legend under it. For the documentation and the
    reviews only (the game never reads it)."""
    from PIL import Image, ImageDraw, ImageFont

    names = names or MAP_NAMES
    roles = roles or MAP_ROLES
    raid = level["metadata"]["raid"]
    grid = raid["grid"]
    W, Hh = int(level["bounds"][2] // T), int(level["bounds"][3] // T)
    top_h, legend_h = 58, 520
    img = Image.new("RGB", (W * scale + MARGIN + 10, top_h + Hh * scale + legend_h), (11, 15, 30))
    d = ImageDraw.Draw(img)
    fonts = os.path.join(ROOT, "assets", "fonts")

    def font(size):
        try:
            return ImageFont.truetype(os.path.join(fonts, "ChakraPetch-SemiBold.ttf"), size)
        except OSError:
            return ImageFont.load_default()

    def to(x, y):
        return (MARGIN + x * scale, top_h + y * scale)

    def rect(r, **kw):
        x0, y0 = to(r[0] / T, r[1] / T)
        x1, y1 = to((r[0] + r[2]) / T, (r[1] + r[3]) / T)
        d.rectangle([x0, y0, max(x0, x1 - 1), max(y0, y1 - 1)], **kw)

    placed = []

    def label(text, box, colour, size=12, min_size=8):
        """`text` in `box` (x0, y0, x1, y1 pixels): smaller until it fits, else cut with « … »; never over a label already
        placed (then left out)."""
        room = box[2] - box[0]
        for s in range(size, min_size - 1, -1):
            f = font(s)
            if d.textlength(text, font=f) <= room:
                break
        else:
            f = font(min_size)
            while text and d.textlength(text + "…", font=f) > room:
                text = text[:-1]
            text += "…"
        w = d.textlength(text, font=f)
        b = (box[0], box[1], box[0] + w, box[1] + f.size + 2)
        if b[2] > img.size[0] - 2 or any(not (b[2] <= p[0] or p[2] <= b[0] or b[3] <= p[1] or p[3] <= b[1]) for p in placed):
            return False
        placed.append(b)
        d.text((b[0], b[1]), text, fill=colour, font=f)
        return True

    d.rectangle([MARGIN, top_h, MARGIN + W * scale, top_h + Hh * scale], fill=(16, 22, 44))
    well = raid["well"]
    rect(well["rect"], fill=(22, 48, 52))
    objs = level["objects"]
    for o in objs:
        t = o["type"]
        if t == "solid":
            rect(o["rect"], fill=(46, 92, 56))
        elif t == "oneway":
            rect(o["rect"], fill=(120, 170, 96))
        elif t == "moving_platform":
            rect(o["rect"], fill=(159, 216, 255))
        elif t == "damage_zone":
            rect(o["rect"], fill=(200, 110, 50))
        elif t == "combat_zone":
            rect(o["rect"], outline=(170, 110, 255), width=2)
    loops = [o for o in objs if o["type"] == "time_loop"]
    for o in loops:
        rect(o["rect"], fill=(40, 34, 70))
        rect(o["rect"], outline=(150, 120, 255), width=2)
    for o in objs:
        if o["type"] == "escapement":
            rect(o["rect"], fill=(255, 196, 120))
        elif o["type"] == "gear":
            x0_, y0_ = to(o["rect"][0] / T, o["rect"][1] / T)
            x1_, y1_ = to((o["rect"][0] + o["rect"][2]) / T, (o["rect"][1] + o["rect"][3]) / T)
            d.ellipse([x0_, y0_, x1_ - 1, y1_ - 1], outline=(255, 196, 120), width=2)
        elif o["type"] == "pressure_plate":
            r_ = o["rect"]
            rect([r_[0], r_[1] - 16, r_[2], r_[3] + 16], fill=(57, 240, 216))
    for o in objs:
        if o["type"] == "door":
            rect(o["rect"], fill=(255, 150, 120))
    for g in raid["gates"]:
        rect(g["rect"], fill=(255, 90, 90))
    for b in well.get("balconies", []):
        rect(b, outline=(159, 255, 240))
    # The missions.
    colours = {"carry": (255, 210, 122), "wind": (57, 240, 216), "hold": (255, 170, 60), "defend": (124, 240, 168)}
    for m in raid["missions"]:
        c = colours[m["kind"]]
        if m["kind"] == "carry":
            places = [[p[0] - 8, p[1] - 16, 16, 16] for p in m["pieces"]]
        elif m["kind"] == "wind":
            places = list(m["keys"])
        elif m["kind"] == "hold":
            places = [pl["rect"] for pl in m["plates"]] + [m["lever"]]
        else:
            places = [m["mechanism"]]
        for r in places:
            rect(r, fill=c)
        for wv in m.get("waves", []):
            for e in wv:
                if e["enemy"] in names:
                    ex, ey = to(e["at"][0] / T, e["at"][1] / T)
                    d.ellipse([ex - 5, ey - 10, ex + 5, ey], outline=(255, 210, 122), width=1)
    # The enemies: dots; the mini-bosses outside an ambush (guards) a letter in a ring.
    listed = {i for o in objs if o["type"] == "combat_zone" for w_ in o["props"].get("waves", "").split(";") for i in w_.split(",") if i}
    for o in objs:
        if o["type"] != "enemy":
            continue
        kind = o["props"]["enemy"]
        x, y = to((o["rect"][0] + o["rect"][2] / 2) / T, (o["rect"][1] + o["rect"][3]) / T)
        if kind in names and o["id"] not in listed:
            d.ellipse([x - 7, y - 14, x + 7, y], outline=(90, 220, 255), width=2, fill=(30, 20, 40))
            d.text((x - 4, y - 14), names[kind], fill=(255, 210, 122), font=font(11))
        else:
            d.ellipse([x - 1, y - 3, x + 1, y - 1], fill=(220, 120, 120) if o["id"] in listed else (255, 230, 230))
    for cp in raid["checkpoints"]:
        o = next(x for x in objs if x["id"] == cp)
        x, y = to(o["rect"][0] / T, (o["rect"][1] + o["rect"][3]) / T)
        d.polygon([(x, y), (x, y - 12), (x + 7, y - 9), (x, y - 6)], fill=(255, 230, 120))
    for p in raid["passages"]:
        if p["id"] == well["portal"]:
            cx, cy = to((p["rect"][0] + p["rect"][2] / 2) / T, (p["rect"][1] + p["rect"][3] / 2) / T)
            d.ellipse([cx - 8, cy - 8, cx + 8, cy + 8], outline=(200, 140, 255), width=3)
    for s_ in raid["spawns"].get("start", []):
        x, y = to(s_[0] / T, s_[1] / T)
        d.rectangle([x - 2, y - 7, x + 2, y], fill=(255, 255, 255))
    # The labels: the floors' numbers in the margin, « PUITS CENTRAL » over the well, and under the map a table of its sectors
    # (one row per floor, one column per sector, aligned on them): what each one holds, fitted into its cell.
    zones = {o["id"]: o for o in objs if o["type"] == "combat_zone"}
    tops = [t_ // T for t_ in grid["tops"]]
    for f in range(1, len(tops) + 1):
        y0 = to(0, (tops[f] if f < len(tops) else GRID_ROOF) + 2)[1]
        y1 = to(0, tops[f - 1])[1]
        label("É%d" % f, (0, (y0 + y1) // 2 - 8, MARGIN - 2, 0), (238, 240, 255), 13)
    wx0, wx1 = to(well["rect"][0] / T, 0)[0], to((well["rect"][0] + well["rect"][2]) / T, 0)[0]
    label("PUITS CENTRAL", (wx0 + 4, top_h - 18, wx1 - 4, 0), (159, 255, 240), 13)
    ty = top_h + Hh * scale + 10
    row_h = 36
    up = {}
    for c in raid.get("coop", []):
        if c["id"].startswith("monte_charge_"):
            up[(int(c["id"].split("_")[2]), c["id"].split("_")[3])] = "monte-charge"
    for lab in grid["parts"]:
        f, side = lab["floor"], lab["side"]
        if f == 0:
            continue
        x0, x1 = to(lab["x"][0] / T, 0)[0] + 3, to(lab["x"][1] / T, 0)[0] - 3
        y = ty + (len(tops) - f) * row_h
        d.rectangle([x0 - 2, y, x1 + 2, y + row_h - 3], fill=(20, 26, 52))
        what = lab["role"]
        head = "É%d %s" % (f, "ouest" if side == "ouest" else "est")
        if what == "ambush":
            zone = next((o for o in zones.values() if lab["x"][0] <= o["rect"][0] < lab["x"][1] and abs(o["rect"][1] + o["rect"][3] - tops[f - 1] * T) < 2), None)
            counts, n = {}, 0
            if zone:
                for w_ in [w_ for w_ in zone["props"].get("waves", "").split(";") if w_]:
                    n += 1
                    for i in [i for i in w_.split(",") if i]:
                        k = next(x for x in objs if x["id"] == i)["props"]["enemy"]
                        if k in names:
                            counts[names[k]] = counts.get(names[k], 0) + 1
            label("%s · %spoint de contrôle, embuscade (%d vagues), barrage" % (head, "boucle et vanne, " if loops else "", n), (x0, y + 2, x1, 0),
                  (200, 160, 255))
            label("mini-boss : " + ", ".join("%d %s" % (cnt, k) for k, cnt in sorted(counts.items())), (x0, y + 18, x1, 0), (255, 210, 122), 11)
        else:
            way = up.get((f, side), "escalier" if f < len(tops) else "dernier étage")
            label("%s · %s" % (head, MAP_KINDS[what]), (x0, y + 2, x1, 0), colours[what])
            label("puis : " + way, (x0, y + 18, x1, 0), (185, 191, 230), 11)
    for f in range(1, len(tops) + 1):
        y = ty + (len(tops) - f) * row_h
        label("É%d" % f, (0, y + 9, MARGIN - 2, 0), (238, 240, 255), 13)
    y = ty + len(tops) * row_h
    d.rectangle([wx0 + 2, ty, wx1 - 2, y - 3], fill=(22, 48, 52))
    label("mécanisme,", (wx0 + 6, ty + 2, wx1 - 6, 0), (159, 255, 240), 11)
    label("balcons", (wx0 + 6, ty + 18, wx1 - 6, 0), (159, 255, 240), 11)
    # The title and the legend.
    d.text((10, 8), "%s · %d × %d tuiles · 5 étages × 5 secteurs (le puits au milieu) · durée estimée pour 8 joueurs : %.1f min"
           % (level["name"], W, Hh, estimate_minutes(level)), fill=(238, 240, 255), font=font(15))
    ly = top_h + Hh * scale + 10 + GRID_FLOORS * 36 + 12
    rows = [((46, 92, 56), "roche, dalles des étages"), ((120, 170, 96), "corniches, escaliers, balcons"), ((255, 90, 90), "barrage (attend les embuscades de son aile)"),
            ((255, 150, 120), "porte"), ((170, 110, 255), "zone d'une embuscade"), ((200, 110, 50), "loi du monde : " + hazard),
            ((159, 216, 255), "monte-charge"), ((255, 230, 120), "point de contrôle"), ((255, 255, 255), "apparition (fond du puits)"),
            ((200, 140, 255), "portail (s'ouvre à 100 %)"), ((159, 255, 240), "balcon sur le puits (la réparation se voit)")]
    if loops:
        rows += [((150, 120, 255), "boucle (H11) : la salle revient à son départ toutes les %d s ; son écho de Nova (H12)" % LOOP_PERIOD),
                 ((57, 240, 216), "plaque de la vanne (H13) : un joueur et son écho ensemble l'ouvrent"),
                 ((255, 196, 120), "échappements (H3) et engrenage (H1), ramenés par la boucle")]
    for k, (c, t) in enumerate(rows):
        x = 14 + (k % 3) * 440
        y = ly + (k // 3) * 20
        d.rectangle([x, y + 3, x + 12, y + 13], fill=c)
        label(t, (x + 18, y, x + 432, 0), (200, 204, 236), 12, 9)
    y = ly + ((len(rows) + 2) // 3) * 20 + 6
    for k, (kind, c) in enumerate(colours.items()):
        x = 14 + k * 330
        d.rectangle([x, y + 3, x + 12, y + 13], fill=c)
        d.text((x + 18, y), MAP_KINDS[kind], fill=(200, 204, 236), font=font(12))
    y += 28
    d.text((14, y), "Mini-boss : comptés dans le tableau, pour chaque embuscade (toutes ses vagues) ; anneau bleu : garde une mission ; anneau or : arrive pendant une mission.",
           fill=(255, 210, 122), font=font(12))
    for k, kind in enumerate(names):
        x = 14 + (k % 2) * 620
        yy = y + 22 + (k // 2) * 18
        d.text((x, yy), "%s · %s" % (names[kind], roles[kind]), fill=(200, 204, 236), font=font(12))
    y += 22 + ((len(names) + 1) // 2) * 18 + 10
    d.text((14, y), "Étages impairs : de puits vers l'extérieur ; pairs : vers le puits. Dans chaque aile : point de contrôle, embuscade, barrage, mission, puis l'escalier ou le monte-charge.",
           fill=(185, 191, 230), font=font(12))
    img = img.crop((0, 0, img.size[0], y + 30))
    img.save(path)
    print("wrote %s" % path)


# The worlds that have a map, in the order of the hours: their builder, the fight's minutes as measured (docs/HORLOGER.md «
# Mesure »), their overview's mini-bosses and law.
MAP_WORLDS = [
    (SERRE_WORLD, serre, 6.0, MAP_NAMES, MAP_ROLES, "poussée des ronces"),
    (FORGE_WORLD, forge, 6.0, FORGE_MAP_NAMES, FORGE_MAP_ROLES, "coulée de lave"),
]


def main():
    cats, built = [], {}
    for world, build, fight_minutes, names, roles, hazard in MAP_WORLDS:
        spec, levels = build()
        minutes = {1: round(estimate_minutes(levels[1]), 1), 2: fight_minutes}
        # The owner's aim: about 40 to 55 min for 8 players on a world (the raid lasts two hours, its worlds shared by several
        # groups); 45 to 55 for the Forge (its loops and their vannes included).
        low = 45.0 if spec.folder == "forge" else 40.0
        assert low <= minutes[1] <= 55.0, (spec.folder, "for 8 players", minutes[1])
        print("%s : %.1f min pour 8 joueurs (modèle estimate_minutes), %d tuiles de large" % (spec.part, minutes[1], levels[1]["bounds"][2] // T))
        cat = world_catalog(spec, minutes, levels[1]["metadata"]["raid"]["missions"])
        check_world(cat, levels, world["grid"])
        A.write_json(os.path.join(RAID_DIR, spec.folder, "branch.json"), cat)
        write_film(spec, WORLDS[world["index"]])
        cats.append(cat)
        built[spec.folder] = (levels, names, roles, hazard)
    raid = raid_catalog({c["id"] for c in cats})
    A.write_json(os.path.join(RAID_DIR, "horloger.json"), raid)
    server = dict(raid)
    server["catalogs"] = cats
    A.write_json(SERVER_COPY, server)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        A.write_english(sys.argv[sys.argv.index("--en") + 1])
    if "--map" in sys.argv and sys.argv.index("--map") + 1 < len(sys.argv):
        # --map FILE.png [--world forge]: the overview of a world (the Serre by default).
        which = sys.argv[sys.argv.index("--world") + 1] if "--world" in sys.argv and sys.argv.index("--world") + 1 < len(sys.argv) else "serre"
        levels, names, roles, hazard = built[which]
        overview(levels[1], sys.argv[sys.argv.index("--map") + 1], names=names, roles=roles, hazard=hazard)


if __name__ == "__main__":
    main()
