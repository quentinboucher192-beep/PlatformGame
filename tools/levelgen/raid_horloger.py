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

« La Serre d'Avant » (Sylvanox's roots, vines and spores; its guardian the Jardinier, raid_jardinier.py) and « Le Glacier de
Demain » (Glacior's ice, its snow falling in slow motion: carrying snowflakes, frozen hourglasses, slow time fields, slippery
glacier ice; its guardian the Colosse de givre, raid_colosse.py) and « La Forge en Boucle » (Pyralis's iron, slag and lava,
the same hour starting over: at the arrival of each wing a time loop, its echo of Nova and the vanne they open together; its
guardian the Forgeron-fourneau, raid_forgeron.py) have their map; the three other worlds come later: until then the Dôme shows
them closed, with their reason (never an empty map).

Never edit the JSON by hand: run
    python3 tools/levelgen/raid_horloger.py                     (the raid, its worlds, the server copy)
    python3 tools/levelgen/raid_horloger.py --en horloger_en.json   (also the English of every text, then
        python3 tools/i18n/extract.py --merge horloger_en.json)
from the repository root (the output is stable: the same bytes at each run).
"""
import json
import math
import os
import random
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import raid_archives as ARC  # noqa: E402
import raid_asterion as A  # noqa: E402
import raid_armory  # noqa: E402
import raid_bibliothecaire as BI  # noqa: E402
import raid_colosse as CO  # noqa: E402
import raid_forgeron as FG  # noqa: E402
import raid_jardinier as J  # noqa: E402
import raid_pelerin as PL  # noqa: E402
import raid_sentinelle as SE  # noqa: E402
import horloger_arenas as HA  # noqa: E402
from levelkit import Level, ROOT, T  # noqa: E402

tr = A.tr

# Raise when a world, its missions or the rules of the raid change how it plays: every game of an instance must have the
# same (the relay's GO carries « <world revision>.<horloger revision> »).
HORLOGER_REVISION = 7  # 1: the skeleton (the Dôme, la Serre d'Avant and its four missions, the sealed arenas and route)
# 2: the floors and the finite foes (docs/HORLOGER.md §17): an enemy only aims at and hits a player of its floor; a mission's
# waves come once (sized for the players in play), a slain enemy never comes back (loops, ambushes, summoners)
# 3: the seven arenas and their seven vestiaires redone after the owner's validated board « Arènes de l'Horloger »
# (docs/HORLOGER.md §24 « Les arènes et les vestiaires de la maquette »: horloger_arenas.py, VESTIAIRES, the decor atlas
# horloger_decor)
# 4: the guardians' entry films (docs/HORLOGER.md §25, docs/RAIDS.md §51): the group's first arrival in a guardian's arena (or
# l'Innommé's) holds its zone for the transition, the film and its fade (game/raid/EntryFilms.h); no world changes
# 5: a passage that changes zone is taken by pressing « Interagir » in it (docs/RAIDS.md « Les portes se passent avec
# Interagir »), no longer by walking into it; no world changes
# 6: the same rules between the groups as Asterion's (docs/HORLOGER.md §22, docs/RAIDS.md « Le groupe de relève reprend tout
# tel quel »): a group whose world's guardian fell spectates, a wiped group never comes back, a finished group relieves a
# wiped one in its very instance (even while other groups play in that world); no world changes
# 7: a group whose world's guardian fell goes first to a world no group has started yet (the first in the order of the hours)
# and spectates only once every world is taken (docs/HORLOGER.md §22); no world changes
WORLD_REVISION = 3  # 2: the Serre d'Avant's arena opens on the Gardener's fight (its health shared: « world_boss »); 3: its arena
# and vestiaire of the board (HORLOGER_REVISION 3)
# Each world's own revision (its map and its guardian's arena: « <world revision>.<HORLOGER_REVISION> » in the relay's GO).
WORLD_REVISIONS = {"serre": WORLD_REVISION, "glacier": 2, "forge": 2, "ruines": 2, "archives": 2, "cadran": 2}  # glacier 1: its map and the
# Colosse de givre's fight; forge 1: its map (its loops, their echoes and vannes) and the Forgeron-fourneau's fight; ruines 1: its
# map (its bridges of rewind stones, its rising rubble, its escapements that rewind, its clock hands) and the Pèlerin's fight;
# archives 1: its map, its registers and the Bibliothécaire's fight; cadran 1: its map (its rooms that change rule, their dials)
# and the Sentinelle's fight; 2 for each of the five: its arena and its vestiaire of the board (HORLOGER_REVISION 3)
# A world's name is feminine (« la Serre … réparée ») or masculine (« le Glacier … réparé »).
FEMININE = {"serre": True, "glacier": False, "forge": True, "ruines": True, "archives": True, "cadran": False}
PLURAL = {"ruines", "archives"}  # « les Ruines … sont réparées », « les Archives Figées … sont réparées »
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
     ("Les lois des autres mondes changent d'heure en heure", "The laws of the other worlds change from hour to hour"),
     ("Chaque salle retrouve l'heure juste", "Every room finds the right hour again"),
     ("La Sentinelle", "The Sentinel"), "sentinelle_cadran", "#e8d49a"),
]
CLOSED_REASON = ("Sa carte arrive avec les mécanismes d'horlogerie de la prochaine étape.",
                 "Its map comes with the clockwork mechanisms of the next step.")
FINAL = ("horloger_montee", ("La Montée vers l'atelier", "The Climb to the Workshop"),
         ("Un parcours sans embuscade jusqu'à l'atelier de l'Horloger, ouvert quand les six gardiens sont tombés.",
          "A route without ambushes up to the Clockmaker's workshop, open once the six guardians have fallen."),
         ("La Montée vers l'atelier — scellée jusqu'à la chute des six gardiens", "The Climb to the Workshop — sealed until the six guardians fall"))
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

# ------------------------------------------------------------------ le Glacier de Demain: its look (Glacior: snow, glacier ice, frosted brass)
GLACIER_THEME = dict(CO.GLACIER)
GLACIER_THEME.update(alarm=("L'avalanche dévale au ralenti ! Montez sur les corniches", "The avalanche rolls down in slow motion! Climb onto the ledges"))
GLACIER_BOSS_OBJECTIVE = "glacier_colosse"

# ------------------------------------------------------------------ la Forge en Boucle: its look (Pyralis: iron, slag, lava)
FORGE_THEME = dict(planet="pyralis", ground="forge_metal", alt="obsidian", ledge="chain_grate", crumble="basalt", cross="pistons",
                   sea=None, glow="#ffb46a", style="coulee",
                   hazard=("Coulée de lave", "Lava flow"), advice=("montez sur les grilles", "climb onto the grates"),
                   alarm=("La lave déborde du creuset ! Restez en hauteur", "Lava spills out of the crucible! Stay up high"),
                   small="ember_weaver", mid="cinder_bloom", flyer="drone_titan", flyer2="drone_titan", heavy="magmaroth", guardian="crucible_heart",
                   deco_small=["slag_pile", "gear_wreck", "ash_rock_small"],
                   deco_tall=["basalt_column", "steam_pipe"], dust="embers_rising")
FORGE_BOSS_OBJECTIVE = "forge_forgeron"
# ------------------------------------------------------------------ les Ruines d'Aethra: its look (Aethra: floating temples, broken bridges)
RUINES_THEME = dict(PL.RUINS)
RUINES_THEME.update(advice=("montez sur les ponts", "climb onto the bridges"),
                    alarm=("Les gravats remontent du sol ! Restez en hauteur", "The rubble rises from the floor! Stay up high"))
RUINES_BOSS_OBJECTIVE = "ruines_pelerin"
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
                    ground=["ice_burrower", "ice_gloop", "ice_gloop_small", "frost_weaver"], ledge=["frost_bloom"], air=["frost_wisp", "cryo_bomber"]),
    # La Forge en Boucle: Pyralis's and the Noyau's furnaces.
    "forge": dict(minibosses=["magmaroth", "echo_magmaroth", "ignivore", "echo_ignivore", "crucible_heart", "echo_crucible_heart", "pyrogyre",
                              "echo_pyrogyre", "forge_core", "echo_forge_core"],
                  ground=["ember_weaver", "magma_gloop_small"], ledge=["cinder_bloom"], air=["drone_titan"]),
    # Les Ruines d'Aethra: the catacombs' archon, the night (Nyxara, the Astrarque), the stone sentinels of its temples.
    "ruines": dict(minibosses=["archon_catacombs", "echo_archon_catacombs", "nyxara", "echo_nyxara", "prime_sentinel", "echo_prime_sentinel",
                               "astrarque"],
                   ground=["burrower", "gloop_dormeur"], ledge=["sporeflower", "cinder_bloom"], air=["eclat_stellaire", "photophore", "frost_wisp"]),
    # Les Archives Figées: the stars that stopped (the Confins).
    "archives": ARC.ENEMIES,
    # Le Cadran Central: the sentinels and drones of the dial.
    "cadran": dict(minibosses=["prime_sentinel", "echo_prime_sentinel", "forge_core", "echo_forge_core", "astrarque"], ground=["burrower"],
                   ledge=["cinder_bloom"], air=["drone_titan", "eclat_stellaire", "cryo_bomber"]),
}
SERRE_ENEMIES = WORLD_ENEMIES["serre"]
MINIBOSSES = tuple(SERRE_ENEMIES["minibosses"])
FLYERS = ("photophore", "eclat_stellaire", "frost_wisp", "cryo_bomber", "drone_titan", "cryowyrm", "echo_cryowyrm", "howling_wyrm", "echo_howling_wyrm",
          "ignivore", "echo_ignivore", "pyrogyre", "echo_pyrogyre", "forge_core", "echo_forge_core", "nyxara", "echo_nyxara", "prime_sentinel",
          "echo_prime_sentinel", "astrarque") + ARC.FLYERS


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
        # raid_jardinier.py, raid_colosse.py, raid_forgeron.py, raid_pelerin.py and raid_sentinelle.py draw guardians of the
        # Horloger (the Gardener of the Serre d'Avant, the Frost Colossus of the Glacier de Demain, the Furnace Smith of the Forge
        # en Boucle, the Pilgrim of the Ruines d'Aethra, the Sentinel of the Cadran Central), not raid 1's.
        if f.startswith("raid_") and f.endswith(".py") and f not in (os.path.basename(__file__), "raid_jardinier.py", "raid_colosse.py",
                                                                      "raid_forgeron.py", "raid_bibliothecaire.py", "raid_archives.py",
                                                                      "raid_pelerin.py", "raid_sentinelle.py"):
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

# ------------------------------------------------------------------ le Glacier de Demain: its plan (« la neige y tombe au ralenti »)
# Glacior's guardians and their echoes on the ground of its ambushes (the glacier-arch and the aurora's knight, heavy; the frost
# hydra, rooted; the wyrms take off from it), its creatures of ice: the worm under the ice, the gloops that hop, the frost weaver
# that shoots from the floor or a ledge, the frost flowers on the ledges, the frozen wisps and the cryo bombers in the air.
# Its guardians are heavier than the Serre's (80 to 120 health against 60 to 95): each ambush has its own composition, its roles
# mixed, two mini-bosses together in its last wave (a heavy one and a lighter one), three in the two hardest (the fifth floor),
# and one more in an earlier wave from the fourth floor; never three of one in a wave.
GA, EGA, FH, EFH, CW, ECW = "glaciarch", "echo_glaciarch", "frost_hydra", "echo_frost_hydra", "cryowyrm", "echo_cryowyrm"
AX, EAX, HW, EHW = "aurorax", "echo_aurorax", "howling_wyrm", "echo_howling_wyrm"
IB, IG, WV, FL, WI, CY = "ice_burrower", "ice_gloop", "frost_weaver", "frost_bloom", "frost_wisp", "cryo_bomber"
GLACIER_PLAN = {
    (1, "ouest"): dict(mission="hold", up="stairs", ambush=[
        ([IB, IG], [FL], [WI]),
        ([IG, WV], [FL], [CY]),
        ([IB, IB], [FL], [WI, CY]),
        ([IB, IG], [FL, WV], [CY]),
        ([AX, ECW], [FL], [WI])]),
    (1, "est"): dict(mission="wind", up="stairs", ambush=[
        ([IB], [FL, FL], [CY]),
        ([IB, IG], [WV], [WI]),
        ([IG, WV], [FL], [CY, WI]),
        ([IG, IB], [FL], [CY]),
        ([GA, EFH], [FL], [WI])]),
    (2, "ouest"): dict(mission="defend", up="stairs", ambush=[
        ([IB, IB], [FL], [WI]),
        ([IG], [FL, WV], [CY]),
        ([IB, IG], [FL], [WI, WI]),
        ([IB, WV], [FL], [CY, WI]),
        ([EAX, FH], [FL], [CY])]),
    (2, "est"): dict(mission="carry", up="lift", ambush=[
        ([IG, IG], [FL], [CY]),
        ([IB, WV], [FL], [WI]),
        ([IB, IG], [WV], [CY, CY]),
        ([IG], [FL, WV], [CY, WI]),
        ([EHW, CW], [FL], [WI])]),
    (3, "ouest"): dict(mission="carry", up="lift", ambush=[
        ([IB], [FL, FL], [WI]),
        ([IG, IB], [WV], [CY]),
        ([IB, WV], [FL], [CY, WI]),
        ([IG, IG], [FL], [WI]),
        ([EGA, ECW], [FL], [CY])]),
    (3, "est"): dict(mission="hold", up="stairs", ambush=[
        ([IG, WV], [FL], [CY]),
        ([IB, IB], [FL], [WI, CY]),
        ([IG, IB], [FL, FL], [WI]),
        ([IB], [FL, WV], [CY]),
        ([HW, FH], [FL], [WI])]),
    (4, "ouest"): dict(mission="wind", up="stairs", ambush=[
        ([IB, IG], [FL], [CY, WI]),
        ([WV], [FL, FL], [CY]),
        ([IB, IG], [WV], [WI]),
        ([ECW, IB], [FL], [CY]),
        ([AX, EFH], [FL], [WI, CY])]),
    (4, "est"): dict(mission="defend", up="stairs", ambush=[
        ([IG], [FL, WV], [WI]),
        ([IB, IB], [FL], [CY]),
        ([IG, WV], [FL], [CY, WI]),
        ([FH, IG], [FL], [WI]),
        ([EAX, CW], [WV], [CY])]),
    (5, "ouest"): dict(mission="hold", up=None, ambush=[
        ([IB, IG], [FL, FL], [CY]),
        ([IB], [WV], [WI, CY]),
        ([EFH, IG], [FL], [WI]),
        ([IB, WV], [FL], [CY]),
        ([GA, ECW, FH], [FL], [WI])]),
    (5, "est"): dict(mission="wind", up=None, ambush=[
        ([IG, IG], [FL], [WI, CY]),
        ([IB, WV], [FL], [WI]),
        ([CW, IB], [FL], [CY]),
        ([IG], [FL, WV], [WI, CY]),
        ([EHW, EFH, ECW], [FL], [CY])]),
}
# Their reinforcements (a lighter guardian and a companion, then three creatures), the guards of their pieces, of their ways up.
GLACIER_REINFORCE = {
    "wind": [[(ECW, "entry"), (WI, "centre")], [(IB, "far"), (CY, "centre"), (IG, "centre")]],
    "hold": [[(FH, "far"), (CY, "centre")], [(IG, "entry"), (WI, "centre"), (WV, "centre")]],
}
GLACIER_GUARDS = {2: [(FH, 52, 0), (CY, 60, 6)], 3: [(EFH, 52, 0), (WI, 60, 6)]}
GLACIER_STAIR_GUARDS = [[(IB, 84, 0), (WI, 80, 7)], [(IG, 84, 0), (CY, 80, 7)], [(WV, 84, 0), (WI, 80, 7)], [(FL, 84, 0), (IB, 78, 0)]]
GLACIER_DEFEND = [[(IB, "entry"), (CY, "far"), (WI, "centre")],
                  [(IG, "far"), (WV, "centre")],
                  [(ECW, "entry"), (CY, "centre")],
                  [(IB, "far"), (IG, "entry"), (WI, "centre")]]
GLACIER_WELL_DEFEND = [[(IB, "w"), (CY, "e"), (WI, "c")],
                       [(IG, "e"), (WV, "c")],
                       [(GA, "w"), (CY, "c")],
                       [(IB, "e"), (WI, "w"), (CY, "c")]]
GLACIER_WELL_MISSION = ("glacier_grand_sablier", ("Défendre le grand sablier du puits pendant sa réparation",
                                                  "Defend the well's great hourglass while it is repaired"))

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
FORGE_WELL_MISSION = ("forge_grand_balancier", ("Défendre le grand balancier du puits pendant sa réparation",
                                                "Defend the well's great pendulum while it is repaired"))

# ------------------------------------------------------------------ les Ruines d'Aethra: its plan (« les pierres tombées remontent à rebours »)
# The catacombs' archon (heavy, on the ground), Nyxara and the Astrarque (the night, in the air: the heaviest, 140 and 190
# health), the Sentinelle Prime (the temples' stone sentinel, in the air) and their echoes on the ground of its ambushes; its
# creatures: the burrower that surfaces under the players and the sleeping gloop on the ground, the spore flower and the
# cinder bloom on the ledges (turrets), the stellar shard, the abyssal photophore and the frozen wisp in the air. Each ambush
# its own composition and several mini-bosses: two together in its last wave; from the fourth floor one more in its third
# wave; three together in the last wave of the two hardest (the fifth floor), the Astrarque only there.
AC, EAC, NX, ENX = "archon_catacombs", "echo_archon_catacombs", "nyxara", "echo_nyxara"
PS, EPS, AS = "prime_sentinel", "echo_prime_sentinel", "astrarque"
GD = "gloop_dormeur"
RUINES_PLAN = {
    (1, "ouest"): dict(mission="wind", up="stairs", ambush=[
        ([BU, GD], [SF], [PH]),
        ([BU, BU], [CB], []),
        ([GD, GD], [SF], [ES]),
        ([BU], [CB], [FW]),
        ([AC, PS], [SF], [PH])]),
    (1, "est"): dict(mission="hold", up="stairs", ambush=[
        ([GD, GD], [CB], [ES]),
        ([BU], [SF, CB], []),
        ([BU, GD], [SF], [PH]),
        ([BU, BU], [CB], []),
        ([EAC, EPS], [SF], [FW])]),
    (2, "ouest"): dict(mission="carry", up="stairs", ambush=[
        ([BU, GD], [CB], [PH]),
        ([GD, GD], [SF], [ES]),
        ([BU, BU], [CB], [FW]),
        ([BU], [SF, CB], []),
        ([NX, EAC], [SF], [ES])]),
    (2, "est"): dict(mission="defend", up="lift", ambush=[
        ([BU, BU], [SF], []),
        ([GD], [CB], [PH, ES]),
        ([BU, GD], [SF, CB], []),
        ([BU], [CB], [FW]),
        ([AC, EPS], [SF], [PH])]),
    (3, "ouest"): dict(mission="hold", up="lift", ambush=[
        ([GD, GD], [SF, CB], []),
        ([BU, BU], [CB], [ES]),
        ([BU], [SF], [PH, FW]),
        ([BU, GD], [CB], []),
        ([ENX, PS], [SF], [ES])]),
    (3, "est"): dict(mission="wind", up="stairs", ambush=[
        ([BU], [SF], [PH]),
        ([BU, GD, GD], [CB], []),
        ([GD], [SF, CB], [ES]),
        ([BU, BU], [SF], []),
        ([EAC, PS], [CB], [FW])]),
    (4, "ouest"): dict(mission="defend", up="stairs", ambush=[
        ([BU, GD], [CB], [PH]),
        ([BU, BU], [SF], []),
        ([EPS, GD], [CB], [ES]),
        ([BU], [SF, CB], []),
        ([NX, AC], [SF], [PH])]),
    (4, "est"): dict(mission="carry", up="stairs", ambush=[
        ([BU, BU], [SF], []),
        ([GD], [CB], [FW]),
        ([EAC, BU], [SF], []),
        ([BU, GD], [CB], [ES]),
        ([ENX, PS], [SF], [PH])]),
    (5, "ouest"): dict(mission="hold", up=None, ambush=[
        ([BU, GD], [SF], [PH]),
        ([BU, BU], [CB], []),
        ([ENX, GD], [SF], [ES]),
        ([BU, GD], [CB], []),
        ([AC, EPS, EAC], [SF], [FW])]),
    (5, "est"): dict(mission="wind", up=None, ambush=[
        ([GD, GD], [CB], [ES]),
        ([BU], [SF, CB], []),
        ([PS, BU], [SF], []),
        ([BU, BU], [CB], [PH]),
        ([AS, EAC, EPS], [SF], [ES])]),
}
RUINES_REINFORCE = {
    "wind": [[(EAC, "entry"), (PH, "centre")], [(BU, "far"), (ES, "centre"), (GD, "centre")]],
    "hold": [[(EPS, "far"), (ES, "centre")], [(GD, "entry"), (PH, "centre"), (FW, "centre")]],
}
# The guards of its pieces: on the ground (the Archonte on the second floor, its echo on the fourth). A flying guard that steps
# through the shadow (Nyxara's echo, before) left its pieces after the players, from floor to floor down the well: a mini-boss
# loose in the world, met again and again, that nobody had to beat.
RUINES_GUARDS = {2: [(AC, 52, 0), (PH, 60, 6)], 4: [(EAC, 52, 0), (ES, 60, 6)]}
RUINES_STAIR_GUARDS = [[(BU, 84, 0), (PH, 80, 7)], [(SF, 84, 0), (GD, 78, 0)], [(GD, 84, 0), (ES, 80, 7)], [(CB, 84, 0), (BU, 78, 0)]]
RUINES_DEFEND = [[(BU, "entry"), (PH, "far"), (GD, "centre")],
                 [(GD, "far"), (ES, "centre")],
                 [(EAC, "entry"), (PH, "centre")],
                 [(BU, "far"), (GD, "entry"), (ES, "centre")]]
RUINES_WELL_DEFEND = [[(BU, "w"), (PH, "e"), (GD, "c")],
                      [(GD, "e"), (ES, "c")],
                      [(AC, "w"), (PH, "c")],
                      [(BU, "e"), (FW, "w"), (ES, "c")]]
RUINES_WELL_MISSION = ("ruines_grand_cadran", ("Défendre le grand cadran du puits pendant sa réparation",
                                               "Defend the well's great dial while it is repaired"))
# The Ruines' law of time in its map (docs/LEVEL_FORMAT.md « Horlogerie »), in each wing: at its arrival « la brèche », a
# bridge of rewind stones (H14: fallen in the breach between two stone terraces, they rise back into their places as one
# comes, and fall again a few seconds after: one crosses while it holds); in its ambush room a column of rising rubble (H15:
# a lift of stones falling upward to its high bridge); in its mission's sector an escapement that climbs notch by notch then
# rewinds in one stroke (H3 « rewind ») beside the mission's high bridge, and a giant clock hand turning by notches (H17: one
# rides it up to an energy orb).
BRECHE = (20, 22, 30, 33)   # the first sector (tiles from its entry): the near terrace, the breach (its bridge), the far terrace
# Rows: the terraces' height (the bridge's row). Its fallen stones lie flush in the floor of the breach: rising, they lift
# whoever is in it back up to the bridge (a body is never shut under it), and a soul down there is revived from the bridge
# (2 rows: within the reach of a revival, GameWorld::kReviveReachY).
BRECHE_UP = 2
RUBBLE_AT = (64, 66)        # the ambush room (tiles): the column of rising rubble under its high bridge, up to it
RUINS_AT = {"wind": (51, 61), "hold": (26, 21), "carry": (25, 64), "defend": (54, 16)}  # the mission's sector (u): escapement, clock hand
# Le Cadran Central (docs/HORLOGER.md « Le Cadran Central et sa gardienne, la Sentinelle »): the same grid, its own plan. Its
# mini-bosses: the sentinels and machines of the dial (the Sentinelle Prime and its echo, the Forgeron Primordial and its echo,
# all flying; the Astrarque, the heaviest at 190 health, only in the hardest wave), its creatures: the worm on the ground,
# the cinder bloom on the ledges, the drone, the star shard and the cryo bomber in the air. Each ambush its own composition:
# a mini-boss from its third wave and in its last, two together there from the third floor, three on the fifth. Its
# rooms change rule (below, RULES): its ambushes are fought fast, slow or frozen as its dials say.
# PS, EPS, AS: the Ruines' (above).
CDT, CES, CCY = "drone_titan", "eclat_stellaire", "cryo_bomber"
CADRAN_PLAN = {
    (1, "ouest"): dict(mission="hold", up="stairs", ambush=[
        ([BU, BU], [CI], [CDT]),
        ([BU], [CI], [CES, CDT]),
        ([EPS, BU], [CI], []),
        ([BU, BU], [CI], [CES]),
        ([PS, BU], [CI], [CDT])]),
    (1, "est"): dict(mission="wind", up="stairs", ambush=[
        ([BU], [CI, CI], [CES]),
        ([BU, BU], [CI], [CDT]),
        ([EFC], [CI], [CCY]),
        ([BU], [CI], [CDT, CES]),
        ([FC, BU], [CI], [CES])]),
    (2, "ouest"): dict(mission="carry", up="lift", ambush=[
        ([BU, BU], [CI], [CCY]),
        ([BU], [CI, CI], [CDT]),
        ([PS, BU], [CI], [CES]),
        ([BU], [CI], [CCY, CDT]),
        ([EPS, BU], [CI], [CDT])]),
    (2, "est"): dict(mission="defend", up="stairs", ambush=[
        ([BU], [CI], [CDT, CCY]),
        ([BU, BU], [CI, CI], []),
        ([EFC, BU], [CI], [CDT]),
        ([BU], [CI], [CES, CCY]),
        ([FC, BU], [CI], [CES])]),
    (3, "ouest"): dict(mission="defend", up="stairs", ambush=[
        ([BU, BU], [CI], [CES]),
        ([BU], [CI], [CDT, CCY]),
        ([EPS], [CI, CI], [CDT]),
        ([BU, BU], [CI], [CCY]),
        ([PS, EFC], [CI], [CES, CDT])]),
    (3, "est"): dict(mission="carry", up="lift", ambush=[
        ([BU], [CI], [CCY, CES]),
        ([BU, BU], [CI], [CDT]),
        ([FC, BU], [CI], []),
        ([BU], [CI, CI], [CES]),
        ([EPS, FC], [CI], [CCY])]),
    (4, "ouest"): dict(mission="wind", up="stairs", ambush=[
        ([BU, BU], [CI], [CDT, CES]),
        ([BU], [CI], [CCY]),
        ([PS, EFC], [CI], [CDT]),
        ([BU], [CI, CI], [CES]),
        ([PS, EPS], [CI], [CDT])]),
    (4, "est"): dict(mission="hold", up="stairs", ambush=[
        ([BU], [CI, CI], [CDT]),
        ([BU, BU], [CI], [CCY, CES]),
        ([EPS, FC], [CI], []),
        ([BU], [CI], [CDT]),
        ([EFC, PS], [CI], [CES])]),
    (5, "ouest"): dict(mission="wind", up=None, ambush=[
        ([BU, BU], [CI, CI], [CES]),
        ([BU], [CI], [CDT, CCY]),
        ([FC, BU], [CI], [CES]),
        ([BU], [CI], [CDT]),
        ([AS, EPS, EFC], [CI], [CDT])]),
    (5, "est"): dict(mission="hold", up=None, ambush=[
        ([BU], [CI], [CES, CDT]),
        ([BU, BU], [CI], [CCY]),
        ([PS, BU], [CI, CI], []),
        ([BU], [CI], [CES, CCY]),
        ([FC, PS, EPS], [CI], [CDT])]),
}
CADRAN_REINFORCE = {
    "wind": [[(EPS, "entry"), (CDT, "centre")], [(BU, "far"), (CES, "centre"), (CCY, "centre")]],
    "hold": [[(EFC, "far"), (CES, "centre")], [(BU, "entry"), (CDT, "centre"), (CCY, "centre")]],
}
CADRAN_GUARDS = {2: [(PS, 52, 0), (CDT, 60, 6)], 3: [(EFC, 52, 0), (CES, 60, 6)]}
CADRAN_STAIR_GUARDS = [[(BU, 84, 0), (CDT, 80, 7)], [(CI, 84, 0), (CES, 80, 7)], [(BU, 84, 0), (CCY, 80, 7)], [(CI, 84, 0), (BU, 78, 0)]]
CADRAN_DEFEND = [[(BU, "entry"), (CDT, "far"), (CES, "centre")],
                 [(BU, "far"), (CCY, "centre")],
                 [(EPS, "entry"), (CDT, "centre")],
                 [(BU, "far"), (BU, "entry"), (CES, "centre")]]
CADRAN_WELL_DEFEND = [[(BU, "w"), (CDT, "e"), (CES, "c")],
                      [(BU, "e"), (CCY, "c")],
                      [(PS, "w"), (CDT, "c")],
                      [(BU, "e"), (CES, "w"), (CDT, "c")]]
CADRAN_WELL_MISSION = ("cadran_grand_cadran", ("Défendre le grand cadran du puits pendant sa réparation",
                                               "Defend the well's great dial while it is repaired"))
CADRAN_THEME = dict(SE.CADRAN)
CADRAN_BOSS_OBJECTIVE = "cadran_sentinelle"
# « Les zones changent de règle » (the instability, the Cadran's law): the ambush room of each wing is ruled by a dial (H18,
# its mode « active »): every RULE_HOUR s its hand turns an hour, and each rule holds three hours of its twelve — the laws of
# the other worlds: the time runs fast (the Serre's: a field H5 × RULE_FAST over the room), slow (the Glacier's: a field
# × RULE_SLOW), it freezes (the Archives': a frozen hourglass H10 stops the enemies and their shots RULE_FROZEN s), or it is
# the right hour (nothing). The order of the rules in each room is the generator's (its default) — in a game, the instance's
# seed (its event) deals them again room by room (game/raid/RaidRun: the same for everyone of the instance, known as soon as
# its event is, the same at each replay). The rule to come is shown on the room's dial and over the room before it applies.
RULE_HOUR = 4.0
RULE_FAST, RULE_SLOW, RULE_FROZEN = 1.5, 0.6, 11.5  # frozen: nearly its whole three hours (the rule shown is the rule felt)
RULE_SPAN = (24, 96)  # the ambush room (u): its rules' fields
RULES = [("Accélération", "Acceleration", "fast"), ("Ralenti", "Slow motion", "slow"), ("Figé", "Frozen", "frozen"),
         ("Heure juste", "Right hour", "")]
# The other mechanisms of the Échappement in its mission sectors (u), off the way: a clock hand (H17) turning over the floor,
# a gear (H1) and an energy orb on its crown, escapement steps (H3) up to it.
CADRAN_HAND_AT = {"wind": 52, "hold": 22, "carry": 56, "defend": 14}

# What GridBuilder needs of a world: its plan and creatures, where its law is felt, its light and dust, its well's mission;
# `clockwork`: its mechanisms of the Échappement placed in the map (the Glacier: carrying snowflakes H9, frozen hourglasses
# H10, slow time fields H5, slippery glacier ice); `loops`: the Forge's loop room at the arrival of each wing (a time loop H11,
# its echo of Nova H12, the plate H13 of its vanne, escapement steps H3 and a gear H1 that the loop brings back); `ruins`: the
# Ruines' bridge of rewind stones at the arrival of each wing (H14), its rising rubble (H15), its escapements that rewind (H3)
# and its clock hands (H17).
SERRE_WORLD = dict(prefix="serre", plan=SERRE_PLAN, reinforce=SERRE_REINFORCE, guards=SERRE_GUARDS, stairs=STAIR_GUARDS, defend=SERRE_DEFEND,
                   well_defend=SERRE_WELL_DEFEND, hazard=SERRE_HAZARD, light="#c8ffb0", dust="spores", well_mission=WELL_MISSION,
                   enemies=SERRE_ENEMIES, clockwork=False, loops=False)
GLACIER_WORLD = dict(prefix="glacier", plan=GLACIER_PLAN, reinforce=GLACIER_REINFORCE, guards=GLACIER_GUARDS, stairs=GLACIER_STAIR_GUARDS,
                     defend=GLACIER_DEFEND, well_defend=GLACIER_WELL_DEFEND, hazard=(1, "est"), light="#bff6ff", dust="snowfall",
                     well_mission=GLACIER_WELL_MISSION, enemies=WORLD_ENEMIES["glacier"], clockwork=True, loops=False)
FORGE_WORLD = dict(prefix="forge", plan=FORGE_PLAN, reinforce=FORGE_REINFORCE, guards=FORGE_GUARDS, stairs=FORGE_STAIR_GUARDS, defend=FORGE_DEFEND,
                   well_defend=FORGE_WELL_DEFEND, hazard=(1, "est"), light=FORGE_THEME["glow"], dust=FORGE_THEME["dust"],
                   well_mission=FORGE_WELL_MISSION, enemies=WORLD_ENEMIES["forge"], clockwork=False, loops=True)
RUINES_WORLD = dict(prefix="ruines", plan=RUINES_PLAN, reinforce=RUINES_REINFORCE, guards=RUINES_GUARDS, stairs=RUINES_STAIR_GUARDS,
                    defend=RUINES_DEFEND, well_defend=RUINES_WELL_DEFEND, hazard=(1, "est"), light=RUINES_THEME["glow"], dust=RUINES_THEME["dust"],
                    well_mission=RUINES_WELL_MISSION, enemies=WORLD_ENEMIES["ruines"], clockwork=False, loops=False, ruins=True)
# `instability`: the Cadran's rooms that change rule (its ambush rooms, their dials) and its other mechanisms (RULES above).
CADRAN_WORLD = dict(prefix="cadran", plan=CADRAN_PLAN, reinforce=CADRAN_REINFORCE, guards=CADRAN_GUARDS, stairs=CADRAN_STAIR_GUARDS,
                    defend=CADRAN_DEFEND, well_defend=CADRAN_WELL_DEFEND, hazard=(1, "est"), light=CADRAN_THEME["glow"], dust=CADRAN_THEME["dust"],
                    well_mission=CADRAN_WELL_MISSION, enemies=WORLD_ENEMIES["cadran"], clockwork=False, loops=False, instability=True)
# The Glacier's mechanisms (tiles, a share u of a sector: see Along): the slippery ice at the arrival of each wing, a slow
# field before each way up, a frozen hourglass in each ambush room (and by each defended press), two carrying snowflakes in
# each mission's sector, and a column of them down the central well.
ICE_SPAN = (1, 14)          # the first sector of each wing, before its checkpoint (u)
SLOW_SPAN = (78, 89)        # the second sector, before the way up (u)
SLOW_FACTOR = 0.5
HOURGLASS_AT = 27           # the ambush room (u)
FLAKES_AT = {"wind": (51, 55), "hold": (22, 28), "carry": (56, 64), "defend": (12, 20)}  # the mission's sector (u), clear of its places

AMBUSH_TEXT = ("Vaincre l'embuscade du %s étage (%s, toutes ses vagues)", "Defeat the %s floor's ambush (%s, all its waves)")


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

    def __init__(self, z, world):
        self.z, self.L, self.th = z, z.L, z.th
        self.e = A.Expedition(z)
        self.W = world
        self.prefix, self.plan = world["prefix"], world["plan"]
        # The slippery glacier ice of a world with its mechanisms: floor -> [(x0, x1)] tiles of its surface.
        self.ice = {}
        if world["clockwork"]:
            for f in range(1, GRID_FLOORS + 1):
                for side in SIDES:
                    (first, _), d = wing(side, f)
                    self.ice.setdefault(f, []).append(Along(first, d).span(*ICE_SPAN))
        self.missions, self.gates, self.coops, self.checkpoints = [], [], [], []
        self.balconies = []
        self.well = None
        self.mechanism = None
        self.sectors = []  # (floor, side, x0, x1, role): the overview's labels (role: « ambush » or the mission's kind; ids only)
        self.loops = []    # the Forge's loop rooms: {id, rect (tiles), plate, vanne, floor, side} (the overview, the checks)
        self.sequences = []  # the Archives' registers (raid_archives.arrival): metadata.raid.sequences
        self.rules = []    # the Cadran's rooms that change rule: metadata.raid.instability (game/raid/RaidRun deals their rules)
        # The Ruines' mechanisms (ids): its bridges of rewind stones (one list a wing), its rising rubble, escapements, clock hands.
        self.ruins = {"bridges": [], "rubble": [], "escapement": [], "hand": []}

    def ambushes_up_to(self, side, f):
        return [ambush_id(self.prefix, k, side) for k in range(1, f + 1)]

    def strip(self, a, b, row, f, rock=False):
        """Floor `f`'s surface row from a to b: its ice patches in glacier ice, the rest in the world's slab (or rock)."""
        z = self.z
        cuts = sorted((max(a, i0), min(b, i1)) for i0, i1 in self.ice.get(f, []) if i0 < b and a < i1)
        put = (lambda x0, x1, mat=None: z.rock(x0, row, x1, mat)) if rock else (lambda x0, x1, mat=None: z.slab(x0, row, x1, row + 1, mat))
        for i0, i1 in cuts:
            if i0 > a:
                put(a, i0)
            put(i0, i1, "glacier_ice")
            a = i1
        if a < b:
            put(a, b)

    # ---------------------------------------------------------------- the frame: walls, floors, roof, shafts
    def frame(self):
        z, L = self.z, self.L
        z.slab(0, 0, 2, GRID_H)
        z.slab(GRID_W - 2, 0, GRID_W, GRID_H)
        if self.ice:
            self.strip(2, GRID_W - 2, GRID_TOPS[0], 1, rock=True)  # floor 1, the well's bottom included (its ice patches)
        else:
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
                            self.strip(a, c0, row, f if row == top else 0)
                        a = c1
                    if a < s1:
                        self.strip(a, s1, row, f if row == top else 0)
            # A balcony over the well on each side: the mechanism and its repair seen from every floor.
            z.ledge(WELL[0], WELL[0] + 3, top)
            z.ledge(WELL[1] - 3, WELL[1], top)
            for bx in (WELL[0], WELL[1] - 3):
                self.balconies.append([bx * T, (top - 4) * T, 3 * T, 4 * T])
                L.light(bx + 1, top - 3, self.W["light"], 70, flicker=0.2)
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
        if self.W.get("ruins"):
            # Les Ruines: on the near terrace of its breach (a.x(20) is over the breach, under its bridge when it holds).
            tx0, tx1 = a.tiles_span(BRECHE[0], BRECHE[1])
            L.orb("health_orb", (tx0 + tx1) // 2, top - BRECHE_UP - 2)
        else:
            L.orb("health_orb", a.x(20), top - 2)
        if self.W["loops"]:
            self.loop_room(f, side, a, top, ceil_)
        if self.W.get("arrival"):
            self.W["arrival"](sys.modules[__name__], self, f, side, a, top, ceil_)  # the Archives' registers (raid_archives.py)
        if self.W.get("ruins"):
            self.breche(f, side, a, top)
        # The ambush's room: two ledges over the floor (its creatures on two storeys), its zone over the whole height.
        for u0, u1, dy in ((34, 48, 5), (60, 74, 5), (46, 62, 9)):
            x0, x1 = a.span(u0, u1)
            z.ledge(x0, x1, top - dy)
        if self.W.get("ruins"):
            # The rising rubble (H15): a lift of stones falling upward under its high bridge, up to it (harmless here: a way up
            # in the middle of a fight).
            rx0, _ = a.tiles_span(*RUBBLE_AT)
            self.ruins["rubble"].append(L.rising_rubble(rx0, top - 10, top, w_tiles=2, count=3, speed=34, damage=0, phase=0.25 * (f % 4),
                                                        world=self.prefix))
            L.light(rx0 + 1, top - 5, self.W["light"], 80, flicker=0.2)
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
        if self.W.get("instability"):
            self.rule_room(f, side, a, top, ceil_)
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
        if self.W.get("instability"):
            self.dial_works(f, side, c, top, kind)
        if self.W.get("ruins"):
            self.ruins_mission(c, top, kind)
        if (f, side) == self.W["hazard"]:
            hx0, hx1 = c.span(2, 86)
            z.y = top
            dz = z.hazard(hx0, hx1, period=75.0, first=50.0)
            if self.th["style"] == "coulee":  # la Forge: its lava flow pours from the wall of its wing
                next(o for o in self.L.data["objects"] if o["id"] == dz)["props"]["from"] = "east" if side == "est" else "west"
            for u in (8, 60):
                lx0, lx1 = c.span(u, u + 6)
                z.ledge(lx0, lx1, top - 4)
        if kind != "carry":  # a carry's pieces have their own guards (never four together: a pack)
            stairs = self.W["stairs"]
            for kind_, u, dy in stairs[(f + (1 if side == "est" else 0)) % len(stairs)]:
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
        world = self.prefix
        x0, x1 = a.tiles_span(2, 27)
        lid, _ = L.time_loop(x0, ceil_, x1, top, period=LOOP_PERIOD, world=world, echo=True)
        # Escapement steps (H3) up toward a gear (H1) turning under the slab, an energy orb over its crown: the loop brings them
        # back to their start at each turn (the way up is a matter of timing, never the only way: the floor goes on).
        sx0, _ = a.tiles_span(13, 19)
        L.escapement_stairs(sx0, top - 2, n=3, w_tiles=2, rise=1, interval=1.0, world=world)
        gx = a.x(18)
        L.gear(gx, top - 7, radius_tiles=2, teeth=10, speed=45 if side == "ouest" else -45, solid=False, world=world)
        L.orb("energy_orb", gx, top - 10)
        L.light(gx, top - 8, self.W["light"], 90, flicker=0.2)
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
                  "Loop: every %d s, this room comes back to its start and your echo plays the turn before again. The valve opens when a "
                  "player and an echo hold its plate together: stay on it for a turn, your echo will join you there." % LOOP_PERIOD))
        self.coops.append({"id": "vanne_boucle_%d_%s" % (f, side), "rect": rect, "players": 1, "echoes": 1, "targets": [door], "action": "open",
                           "ambushes": self.ambushes_up_to(side, f - 1), "label": tr("Vanne de la boucle", "Loop valve"),
                           "message": tr("La vanne s'ouvre : un joueur et son écho ont tenu sa plaque ensemble",
                                         "The valve opens: a player and their echo held its plate together")})
        self.loops.append({"id": lid, "rect": [x0, ceil_, x1, top], "plate": rect, "vanne": wx, "floor": f, "side": side})

    # ---------------------------------------------------------------- les Ruines: the breach, its bridge of rewind stones
    def breche(self, f, side, a, top):
        """The breach at the arrival of a wing of the Ruines, after its checkpoint, before its ambush: two terraces of temple
        stone (BRECHE_UP rows), between them its bridge of rewind stones (H14) — fallen flush in the floor of the breach, they
        rise back into their places as one comes and fall again `stay` s after (never under a body): one crosses while it holds.
        Who falls in is lifted back up to the bridge by its stones (no room is ever left under it: nobody shut in, no soul or orb
        out of reach), an energy orb over the middle of the bridge, the wing's health orb on its near terrace."""
        z, L = self.z, self.L
        t0, t1, t2, t3 = BRECHE
        row = top - BRECHE_UP
        for u0, u1 in ((t0, t1), (t2, t3)):
            x0, x1 = a.tiles_span(u0, u1)
            z.slab(x0, row, x1, top)
        bx0, bx1 = a.tiles_span(t1, t2)
        stones = L.rewind_bridge(bx0, bx1, row, w_tiles=2, mode="approach", drop=BRECHE_UP * T, rise=0.3, stay=3.0, radius=56,
                                 world=self.prefix)
        self.ruins["bridges"].append(stones)
        mid = (bx0 + bx1) // 2
        L.orb("energy_orb", mid, row - 3)
        L.light(mid, row - 2, self.W["light"], 90, flicker=0.2)
        sx0, _ = a.tiles_span(t0 - 4, t0 - 3)
        L.sign(sx0, top, tr("Pont à rebours : ses pierres tombées remontent à votre approche, puis retombent quelques secondes après. Traversez pendant qu'il tient.",
                            "Rewind bridge: its fallen stones rise as you come, then fall again a few seconds later. Cross while it holds."))

    def ruins_mission(self, c, top, kind):
        """The mission's sector of a wing of the Ruines: an escapement that climbs notch by notch beside the mission's high
        bridge, then rewinds in one stroke (H3 « rewind »), and a giant clock hand turning by notches (H17) up to an energy
        orb, both clear of the mission's places."""
        L = self.L
        ue, uh = RUINS_AT[kind]
        ex0, _ = c.span(ue, ue + 3)
        self.ruins["escapement"].append(L.escapement(ex0, top - 1, w_tiles=3, h_tiles=1, step=(0, -1), steps=5, interval=0.8, move=0.15,
                                                     back="rewind", world=self.prefix))
        hx = c.x(uh)
        self.ruins["hand"].append(L.clock_hand(hx, top - 7, length_tiles=4, back_tiles=1, speed=24, angle=90 if c.d > 0 else 270, ticks=12,
                                               max_slope=40, world=self.prefix))
        L.orb("energy_orb", hx, top - 11)
        L.light(hx, top - 7, "#ffd27a", 80, flicker=0.1)
    # ---------------------------------------------------------------- le Cadran: the rooms that change rule
    def rule_room(self, f, side, a, top, ceil_):
        """The Cadran's instability in a wing's ambush room: its dial (H18, mode « active ») and the mechanisms of its rules —
        a field where time runs fast (H5, × RULE_FAST), one where it runs slow (× RULE_SLOW), a frozen hourglass (H10) under
        the slab that stops the enemies and their shots RULE_FROZEN s, and the right hour (nothing) —, each rule three hours of
        its twelve (RULE_HOUR s each). Their order here is the generator's; a game deals it again (metadata.raid.instability,
        the instance's seed: game/raid/RaidRun). The dial and the screen show the rule to come before it applies."""
        L, world = self.L, self.prefix
        x0, x1 = a.span(*RULE_SPAN)
        x0, x1 = min(x0, x1), max(x0, x1)
        fast = L.time_field(x0, ceil_ - 2, x1, top + 2, factor=RULE_FAST, active=False, world=world)
        slow = L.time_field(x0, ceil_ - 2, x1, top + 2, factor=RULE_SLOW, active=False, world=world)
        hx = (x0 + x1) // 2
        hg = L.frozen_hourglass(hx, ceil_ + 1, radius=(x1 - x0) * T // 2, duration=RULE_FROZEN, cooldown=RULE_HOUR * 3, world=world)
        targets = {"fast": [fast], "slow": [slow], "frozen": [hg], "": []}
        windows = ["12-2", "3-5", "6-8", "9-11"]
        default = []
        for k, (_, _, what) in enumerate(RULES):
            default += ["%s@%s" % (t, windows[k]) for t in targets[what]]
        cx = a.x(18)  # out of its fields and of its hourglass's reach: its hours never run fast, slow or frozen
        clock = L.hour_clock(cx - 1, ceil_ + 1, ", ".join(default), hours="12-2", hour=RULE_HOUR, start=12, mode="active", size_tiles=3, world=world)
        L.light(cx, ceil_ + 2, self.W["light"], 90, flicker=0.1)
        L.sign(a.x(22), top, tr("Salle instable : son cadran change sa règle toutes les %d s (accélération, ralenti, figé, heure juste). "
                                "La prochaine règle s'affiche avant de s'appliquer." % int(RULE_HOUR * 3),
                                "Unstable room: its dial changes its rule every %d s (acceleration, slow motion, frozen, right hour). "
                                "The next rule is shown before it applies." % int(RULE_HOUR * 3)))
        rules = []
        for k, (fr, en, what) in enumerate(RULES):
            r = {"name": tr(fr, en), "targets": targets[what]}
            if what == "fast":
                r["factor"] = RULE_FAST
            elif what == "slow":
                r["factor"] = RULE_SLOW
            rules.append(r)
        self.rules.append({"id": "regle_%d_%s" % (f, side), "clock": clock, "rect": px((x0, ceil_, x1, top)), "hour": RULE_HOUR, "span": 3,
                           "rules": rules, "floor": f, "side": side})

    def dial_works(self, f, side, c, top, kind):
        """The Cadran's other mechanisms in a wing's mission sector, off its way and its places: a clock hand (H17) turning over
        the floor (a platform to ride), a gear (H1) under the slab, an energy orb over its crown."""
        L, world = self.L, self.prefix
        u = CADRAN_HAND_AT[kind]
        hx = c.x(u)
        L.clock_hand(hx, top - 8, length_tiles=6, back_tiles=1, speed=24 if side == "ouest" else -24, angle=90 * ((f + (side == "est")) % 4),
                     ticks=0, max_slope=40, world=world)
        gx = c.x(u + 8)
        L.gear(gx, top - 11, radius_tiles=2, teeth=10, speed=40 if side == "est" else -40, solid=False, world=world)
        L.orb("energy_orb", gx, top - 14)
        L.light(hx, top - 8, self.W["light"], 90, flicker=0.15)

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
                              "every": REINFORCE_EVERY, "waves": self.reinforcements(c, top, self.W["reinforce"]["wind"])})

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
                              "every": REINFORCE_EVERY, "waves": self.reinforcements(c, top, self.W["reinforce"]["hold"])})

    def mission_carry(self, c, top, mid, waits):
        homes = [[c.x(20) * T, top * T], [c.x(44) * T, (top - 5) * T], [c.x(72) * T, top * T]]
        for h in homes:
            self.L.light(h[0] // T, h[1] // T - 2, "#ffd27a", 60, flicker=0.3)
        for kind, u, dy in self.W["guards"][self.floor]:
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
                              "every": DEFEND_EVERY, "waves": self.reinforcements(c, top, self.W["defend"]), "ambushes": list(waits)})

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
            L.light(cx, GRID_TOPS[k] - 5, self.W["light"], 160, flicker=0.15)
        L.emitter(x0 + 2, GRID_ROOF + 2, x1 - 2, top, self.W["dust"], 2.4)
        self.well = {"rect": px((x0, GRID_ROOF, x1, top)), "mechanism": self.mechanism, "portal": "p1_2", "balconies": self.balconies}
        spots = {"w": x0 + 2, "e": x1 - 2, "c": cx}
        wid, _ = well_mission
        ws = [[{"enemy": kind, "at": [spots[side] * T + 12 * (i % 2), (top - 10 if kind in FLYERS else top) * T]} for i, (kind, side) in enumerate(wv)]
              for wv in self.W["well_defend"]]
        self.missions.append({"id": wid, "kind": "defend", "mechanism": self.mechanism, "seconds": DEFEND_WELL, "hp": 120, "radius": 112,
                              "damage": 3, "every": DEFEND_EVERY, "waves": ws,
                              "ambushes": [ambush_id(self.prefix, 1, s) for s in SIDES]})
        self.sectors.append((0, "well", x0, x1, "well"))

    # ---------------------------------------------------------------- the mechanisms of the Échappement (the Glacier)
    def clockwork(self):
        """The world's law of time felt in its map (docs/LEVEL_FORMAT.md « Horlogerie »): in each wing, a frozen hourglass in
        its ambush room (struck: the enemies and their shots stand still around it), two carrying snowflakes in its mission's
        sector (platforms falling slowly from the slab above), a slow time field before its way up (the snow falls in slow
        motion there, and so does whoever crosses it); a frozen hourglass by each defended mechanism; a column of carrying
        snowflakes down the central well. The ice of its arrivals is laid by frame()."""
        L, world = self.L, self.prefix
        self.clock = {"hourglass": [], "snowflake": [], "time_field": []}
        for f in range(1, GRID_FLOORS + 1):
            top, ceil_ = GRID_TOPS[f - 1], ceiling(f)
            for side in SIDES:
                (first, second), d = wing(side, f)
                a, c = Along(first, d), Along(second, d)
                self.clock["hourglass"].append(L.frozen_hourglass(a.x(HOURGLASS_AT), top, radius=160, duration=4.0, cooldown=8.0, world=world))
                if self.plan[(f, side)]["mission"] == "defend":
                    self.clock["hourglass"].append(L.frozen_hourglass(c.x(34), top, radius=160, duration=4.0, cooldown=8.0, world=world))
                for k, u in enumerate(FLAKES_AT[self.plan[(f, side)]["mission"]]):
                    self.clock["snowflake"].append(L.snowflake(c.x(u), ceil_ + 1, fall_tiles=top - ceil_ - 4, speed=26, respawn=1.0, sway=6,
                                                               phase=0.5 * k, world=world))
                x0, x1 = c.span(*SLOW_SPAN)
                self.clock["time_field"].append(L.time_field(x0, top - 7, x1, top + 2, factor=SLOW_FACTOR, world=world))
        wx0, wx1 = WELL
        for k, x in enumerate((wx0 + 5, (wx0 + wx1) // 2 - 1, wx1 - 7)):
            self.clock["snowflake"].append(L.snowflake(x, GRID_ROOF + 3, fall_tiles=GRID_TOPS[0] - 12 - GRID_ROOF, speed=40, respawn=1.0, sway=8,
                                                       phase=k / 3.0, world=world))


def build_grid(spec, z, world):
    """A world of the grid: the frame, then each floor's two wings, the central well, its mechanisms."""
    b = GridBuilder(z, world)
    b.frame()
    for f in range(1, GRID_FLOORS + 1):
        for side in SIDES:
            b.build_wing(f, side)
    b.central_well(world["well_mission"])
    b.clock = {}
    if world["clockwork"]:
        b.clockwork()
    if world.get("law"):
        world["law"](sys.modules[__name__], b)  # the Archives' suspended seconds (raid_archives.py)
    z.x, z.y = GRID_W, GRID_TOPS[0]
    return b



def serre():
    """La Serre d'Avant: zone 1 (the world: the grid of 5 floors × 5 sectors), zone 2 (the Gardener's arena and its fight), zone
    9 (the armory before it)."""
    return grid_world(0, SERRE_WORLD, SERRE_THEME, SERRE_BOSS_OBJECTIVE,
                      ("Embuscades à plusieurs mini-boss de Sylvanox (Thornwarden, Reine sporale, Mycélia et leurs échos) à chaque étage",
                       "Ambushes with several mini-bosses of Sylvanox (Thornwarden, Spore Queen, Mycelia and their echoes) on every floor"),
                      "Poussée des ronces toutes les 75 s au premier étage, à l'ouest (jusqu'à la réparation)",
                      ("La Serre d'Avant : un monde de racines et de lianes qui poussent trop vite, sur cinq étages autour du puits central. "
                       "Ses missions réparent son mécanisme ; à 100 %, le portail du puits s'ouvre.",
                       "The Greenhouse of Before: a world of roots and vines that grow too fast, on five floors around the central well. "
                       "Its missions repair its mechanism; at 100 %, the well's portal opens."),
                      J, ("L'arène du gardien de la Serre : le Jardinier, ses cisailles, ses graines qui deviennent des lianes, ses ronces "
                          "et son heure folle.",
                          "The arena of the Greenhouse's guardian: the Gardener, its shears, its seeds that turn into vines, its brambles and "
                          "its mad hour."))


def glacier():
    """Le Glacier de Demain: zone 1 (the world: the same grid, its mechanisms of the Échappement), zone 2 (the Frost Colossus's
    arena and its fight), zone 9 (the armory before it)."""
    return grid_world(1, GLACIER_WORLD, GLACIER_THEME, GLACIER_BOSS_OBJECTIVE,
                      ("Embuscades à plusieurs mini-boss de Glacior (Glaciarque, Hydre de givre, Cryowyrm, Aurorax, Wyrm hurlante et leurs échos) à chaque étage",
                       "Ambushes with several mini-bosses of Glacior (Glaciarch, Frost Hydra, Cryowyrm, Aurorax, Howling Wyrm and their echoes) on every floor"),
                      "Avalanche au ralenti toutes les 75 s au premier étage, à l'est (jusqu'à la réparation)",
                      ("Le Glacier de Demain : un monde de glace où la neige tombe au ralenti, sur cinq étages autour du puits central : des flocons "
                       "qui portent, des sabliers gelés, des champs où le temps ralentit et de la glace qui glisse. Ses missions réparent son "
                       "mécanisme ; à 100 %, le portail du puits s'ouvre.",
                       "The Glacier of Tomorrow: a world of ice where the snow falls in slow motion, on five floors around the central well: "
                       "snowflakes that carry, frozen hourglasses, fields where time slows down and slippery ice. Its missions repair its "
                       "mechanism; at 100 %, the well's portal opens."),
                      CO, ("L'arène du gardien du Glacier : le Colosse de givre, ses éclats suspendus, ses flocons géants, son souffle qui gèle "
                           "et son sablier retourné.",
                           "The arena of the Glacier's guardian: the Frost Colossus, its hanging shards, its giant snowflakes, its freezing "
                           "breath and its hourglass turned over."))


def forge():
    """La Forge en Boucle: zone 1 (the world: the same grid, a loop room and its vanne at the arrival of each wing: H11, H12,
    H13, with escapements H3 and gears H1; its lava flow), zone 2 (the Furnace Smith's arena and its fight,
    tools/levelgen/raid_forgeron.py), zone 9 (the armory before it)."""
    return grid_world(2, FORGE_WORLD, FORGE_THEME, FORGE_BOSS_OBJECTIVE,
                      ("Embuscades à plusieurs mini-boss des forges (Magmaroth, Ignivore, Cœur du Creuset, Pyrogyre, Forgeron Primordial et leurs "
                       "échos) à chaque étage ; une boucle et sa vanne à l'arrivée de chaque aile",
                       "Ambushes with several mini-bosses of the forges (Magmaroth, Ignivore, Crucible Heart, Pyrogyre, Primordial Smith and their "
                       "echoes) on every floor; a loop and its valve at the start of each wing"),
                      "Coulée de lave toutes les 75 s au premier étage, à l'est (jusqu'à la réparation)",
                      ("La Forge en Boucle : une fonderie où la même heure recommence sans fin, sur cinq étages autour du puits central. "
                       "À l'arrivée de chaque aile, une boucle ramène la salle à son départ et votre écho rejoue le tour d'avant ; "
                       "ses missions réparent son mécanisme ; à 100 %, le portail du puits s'ouvre.",
                       "The Looping Forge: a foundry where the same hour starts over and over, on five floors around the central well. "
                       "At the start of each wing, a loop brings the room back to its start and your echo plays the turn before again; "
                       "its missions repair its mechanism; at 100 %, the well's portal opens."),
                      FG, ("L'arène du gardien de la Forge : le Forgeron-fourneau, ses coups de marteau et leurs ondes de choc, ses PV qu'il "
                           "rembobine et les échos de ses coups de la boucle d'avant.",
                           "The arena of the Forge's guardian: the Furnace Smith, its hammer blows and their shock waves, the health it rewinds "
                           "and the echoes of its blows of the loop before."))


def ruines():
    """Les Ruines d'Aethra: zone 1 (the world: the same grid, at the arrival of each wing a bridge of rewind stones H14, rising
    rubble H15 in each ambush room, an escapement that rewinds H3 and a clock hand H17 in each mission's sector; its rising
    rubble), zone 2 (the Pilgrim's arena and its fight, tools/levelgen/raid_pelerin.py), zone 9 (the armory before it)."""
    return grid_world(3, RUINES_WORLD, RUINES_THEME, RUINES_BOSS_OBJECTIVE,
                      ("Embuscades à plusieurs mini-boss d'Aethra (Archonte des Catacombes, Nyxara, Sentinelle Prime, Astrarque et leurs "
                       "échos) à chaque étage ; un pont à rebours à l'arrivée de chaque aile",
                       "Ambushes with several mini-bosses of Aethra (Archon of the Catacombs, Nyxara, Prime Sentinel, Astrarque and their "
                       "echoes) on every floor; a rewind bridge at the start of each wing"),
                      "Remontée des gravats toutes les 75 s au premier étage, à l'est (jusqu'à la réparation)",
                      ("Les Ruines d'Aethra : des temples suspendus où les pierres tombées remontent à rebours, sur cinq étages autour du "
                       "puits central : des ponts qui se reconstruisent sous vos pieds, des gravats qui montent, des échappements qui "
                       "rembobinent et des aiguilles géantes. Ses missions réparent son mécanisme ; à 100 %, le portail du puits s'ouvre.",
                       "The Ruins of Aethra: hanging temples where the fallen stones rise backwards, on five floors around the central "
                       "well: bridges that rebuild under your feet, rubble that rises, escapements that rewind and giant clock hands. Its "
                       "missions repair its mechanism; at 100 %, the well's portal opens."),
                      PL, ("L'arène du gardien des Ruines : le Pèlerin, ses coups joués à l'envers, ses aiguilles qui reviennent vers lui, "
                           "ses colonnes et son cadran qui ramène chacun où il était.",
                           "The arena of the Ruins' guardian: the Pilgrim, its blows played backward, its hands that come back to it, its "
                           "columns and its dial that takes everyone back to where they were."))
def cadran():
    """Le Cadran Central: zone 1 (the world: the same grid, its rooms that change rule — their dials H18 dealing the laws of the
    other worlds, fields H5 fast and slow, frozen hourglasses H10 — and its clock hands H17, gears H1; its great hand sweeping
    its floor), zone 2 (the Sentinel's arena and her fight, tools/levelgen/raid_sentinelle.py), zone 9 (the armory before it)."""
    return grid_world(5, CADRAN_WORLD, CADRAN_THEME, CADRAN_BOSS_OBJECTIVE,
                      ("Embuscades à plusieurs mini-boss du cadran (Sentinelle Prime, Forgeron Primordial, Astrarque et leurs échos) à chaque "
                       "étage ; des salles qui changent de règle",
                       "Ambushes with several mini-bosses of the dial (Prime Sentinel, Primordial Smith, Astrarch and their echoes) on every "
                       "floor; rooms that change rule"),
                      "Grande aiguille toutes les 75 s au premier étage, à l'est (jusqu'à la réparation)",
                      ("Le Cadran Central : un monde de rouages, de cadrans et d'aiguilles démesurées où les lois des autres mondes changent "
                       "d'heure en heure, sur cinq étages autour du puits central. Dans chaque salle d'embuscade, un cadran annonce la règle "
                       "à venir : le temps accélère, ralentit, se fige ou reprend l'heure juste. Ses missions réparent son mécanisme ; "
                       "à 100 %, le portail du puits s'ouvre.",
                       "The Central Dial: a world of gears, dials and giant hands where the laws of the other worlds change from hour to "
                       "hour, on five floors around the central well. In each ambush room, a dial announces the rule to come: time speeds up, "
                       "slows down, freezes or returns to the right hour. Its missions repair its mechanism; at 100 %, the well's portal opens."),
                      SE, ("L'arène de la gardienne du Cadran : la Sentinelle, ses heures qui jouent la loi de chaque monde, ses aiguilles "
                           "géantes qui balaient l'arène et midi, où seules quelques cases sont sûres.",
                           "The arena of the Dial's guardian: the Sentinel, her hours that play the law of each world, her giant hands "
                           "sweeping the arena, and noon, when only a few cells are safe."))


# Les Archives Figées (raid_archives.py): the same grid, its suspended seconds (H16) in its ambush rooms, its two registers (a sequence
# of three mechanisms at their hours, H18) at the arrival of two wings; its ink tide.
ARCHIVES_THEME = ARC.THEME
ARCHIVES_WORLD = dict(prefix=ARC.PREFIX, plan=ARC.PLAN, reinforce=ARC.REINFORCE, guards=ARC.GUARDS, stairs=ARC.STAIR_GUARDS, defend=ARC.DEFEND,
                      well_defend=ARC.WELL_DEFEND, hazard=ARC.HAZARD, light=ARC.THEME["glow"], dust=ARC.THEME["dust"],
                      well_mission=ARC.WELL_MISSION, enemies=WORLD_ENEMIES["archives"], clockwork=False, loops=False,
                      arrival=ARC.arrival, law=ARC.law, registers=ARC.objectives, check=ARC.check)


def archives():
    """Les Archives Figées: zone 1 (the world: the same grid, a suspended second in each ambush room, two registers to replay),
    zone 2 (the Librarian's arena and its fight, tools/levelgen/raid_bibliothecaire.py), zone 9 (the armory before it)."""
    return grid_world(4, ARCHIVES_WORLD, ARCHIVES_THEME, ARC.BOSS_OBJECTIVE, ARC.INSIDE, ARC.EVENT, ARC.DESCRIPTION, BI, ARC.ARENA_DESCRIPTION)


def grid_world(index, world, theme, boss_objective, inside, event, description, fight_mod, arena_description):
    """A world of the grid (WORLDS[index]): zone 1 (the world), zone 2 (its guardian's arena, `fight_mod`.fight()), zone 9 (the
    armory before it). Returns (spec, {zone: level}, builder)."""
    parts = WORLDS[index]
    name, name_en = parts[3]
    boss, boss_en = parts[6]
    prefix = world["prefix"]
    feminine = boss.startswith("La ")  # la Sentinelle: « Arène de la Sentinelle », « elle ne tombe qu'une fois »
    check_plan(world["plan"], world["enemies"])
    ambushes, missions = grid_objectives(prefix, world["plan"], world["well_mission"])
    objectives = [(oid, 1, fr, en, False, "ambush", "", "", 0) for oid, fr, en in ambushes]
    objectives += [(oid, 1, fr, en, False, "mission", "", kind, weight) for oid, kind, fr, en, weight in missions]
    # The Archives' registers (role « archive »): a sequence replayed, accepted for the world like a mission (raid_archives.py).
    objectives += [(oid, 1, fr, en, False, "archive", "", "", 0) for oid, fr, en in (world["registers"](sys.modules[__name__]) if world.get("registers") else [])]
    objectives.append((boss_objective, 2, "Vaincre %s (une seule fois pour tous)" % boss, "Defeat %s (once for everyone)" % boss_en,
                       False, "gigaboss", "", "", 0))
    assert len(objectives) <= 24, len(objectives)  # the bits of a world's state under the links' (raid::kLinkBit0)
    zones = [(1, name, name_en, "le monde · 5 étages × 5 secteurs · %d missions" % len(missions), 300, 380, tr(*inside), event),
             (2, ("Arène de la %s" if feminine else "Arène du %s") % boss.split(" ", 1)[1], "%s's arena" % boss_en.split(" ", 1)[1],
              "GIGABOSS · %s" % boss, 700, 380,
              tr("%s : sa vie partagée par tous les groupes, %s ne tombe qu'une fois" % (boss, "elle" if feminine else "il"),
                 "%s: %s health shared by every group, %s falls only once" % (boss_en, "her" if feminine else "its", "she" if feminine else "it")),
              "")]
    spec = WorldSpec(parts[0], parts[1], name, name_en, boss, boss_en, zones, objectives, [(1, 2, "repair", False)], theme)
    spec.world = world
    z = WorldZone(spec, 1, description[0], description[1], height=GRID_H)
    b = build_grid(spec, z, world)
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
    if b.sequences:
        z.raid["sequences"] = b.sequences
    z.raid["checkpoints"] = b.checkpoints
    if b.rules:
        z.raid["instability"] = b.rules
    z.raid["grid"] = {"floors": GRID_FLOORS, "sectors": 5, "tops": [t * T for t in GRID_TOPS], "well": [WELL[0] * T, WELL[1] * T],
                      "side": 2 * SECTOR_W, "parts": [{"floor": f, "side": s, "x": [x0 * T, x1 * T], "role": role} for f, s, x0, x1, role in b.sectors]}
    z.raid["repair"] = {"law": tr(*parts[4]), "calm": tr(*parts[5])}
    z1 = z.save()
    z2 = arena(spec, parts[7], fight_mod, boss_objective, arena_description)
    z9 = lair_armory(spec)
    return spec, {1: z1, 2: z2, LAIR_ARMORY: z9}, b


# ------------------------------------------------------------------ zone 2: the boss's arena
ARENA_W, ARENA_FLOOR, H2 = A.ARENA_W, A.ARENA_FLOOR, A.H8
assert (ARENA_W, ARENA_FLOOR, H2) == (J.ARENA_W, J.FLOOR, J.H8)  # the Gardener's arena is drawn for these
assert (ARENA_W, ARENA_FLOOR, H2) == (CO.ARENA_W, CO.FLOOR, CO.H8)  # and the Frost Colossus's
assert (ARENA_W, ARENA_FLOOR, H2) == (FG.ARENA_W, FG.FLOOR, FG.H8)  # and the Furnace Smith's
assert (ARENA_W, ARENA_FLOOR, H2) == (PL.ARENA_W, PL.FLOOR, PL.H8)  # and the Pilgrim's
assert (ARENA_W, ARENA_FLOOR, H2) == (BI.ARENA_W, BI.FLOOR, BI.H8)  # and the Librarian's
assert (ARENA_W, ARENA_FLOOR, H2) == (SE.ARENA_W, SE.FLOOR, SE.H8)  # and the Sentinel's


def arena(spec, boss_enemy, fight_mod, objective, description):
    """The boss's arena: an antechamber (the way back to the world, the arrival from the armory), then its guardian's arena
    and its fight, as its generator draws it (raid_jardinier.py, raid_colosse.py: fight(), its storeys, its four places to
    hold together; raid_forgeron.py: its anvils and the balancier on its back; the boss, its objective, metadata.raid.arena and .gigaboss). Its health is shared by every instance that
    fights it (the server: the reports « world_boss »): it falls once for all."""
    z = WorldZone(spec, 2, description[0], description[1], height=H2)
    th = spec.theme
    z.y = ARENA_FLOOR
    z.rock(0, ARENA_FLOOR, 32)
    z.passage(1, 1, ARENA_FLOOR)
    z.arrive(1, 9, ARENA_FLOOR)
    z.start([(10, ARENA_FLOOR), (14, ARENA_FLOOR)])
    z.raid["spawns"][str(LAIR_ARMORY)] = [[10 * T, ARENA_FLOOR * T], [14 * T, ARENA_FLOOR * T]]
    z.x = 32
    x0 = z.flat(28)
    z.L.sign(x0 + 6, ARENA_FLOOR, tr(*fight_mod.SIGN))
    z.L.decor(th["deco_tall"][0], x0 + 2, ARENA_FLOOR)
    z.L.light(x0 + 14, ARENA_FLOOR - 6, "#ffd27a", 140, flicker=0.3)
    z.L.emitter(x0 + 14, ARENA_FLOOR - 16, x0 + 28, ARENA_FLOOR, spec.world["dust"], 2.5)
    _, boss_at = fight_mod.fight(A, z, th, objective)

    z.raid["arena"]["boss"] = boss_enemy
    z.raid["arena"]["boss_at"] = boss_at
    return z.save()


# ------------------------------------------------------------------ zone 9: the armory before the arena
# The vestiaires of the seven arenas (HORLOGER_REVISION 3, the owner's validated board « Arènes de l'Horloger », its
# vestiaires drawn over the hall's end, x 84 to 136, its patterns carried along the whole hall): its floor, its walls and
# ceiling, its tablets' ledges, its colour, its ceiling's shape (« vaults »: arches over every 70/n tiles, their springs at
# row y, rising `rise` tiles; « jag »: a line at row y with teeth hanging `amp` lower every step/2 tiles; « flat »: down to
# row y), the effects in its air and what stands in it (decor of the atlas horloger_decor and the planets').
VESTIAIRES = {
    "serre": dict(floor="root", wall="frost_metal", ledge="ice_ledge", col="#7affa0", ceil=("vaults", 5, 6, 2.6),
                  air=(("falling_leaves", 1.2), ("abyss_motes", 1.0))),
    "glacier": dict(floor="glacier_ice", wall="snow_rock", ledge="snow_bridge", col="#ffd9a0", ceil=("jag", 5.2, 1.4, 2.8),
                    air=(("snowfall", 1.4), ("rune_glow", 0.8))),
    "forge": dict(floor="sanctum_stone", wall="forge_metal", ledge="ruin_bridge", col="#ff8a3a", ceil=("vaults", 6, 6, 2.2),
                  air=(("embers_rising", 2.0), ("ash_fall", 0.8))),
    "ruines": dict(floor="ruin_stone", wall="sanctum_stone", ledge="tech_ledge", col="#c08aff", ceil=("jag", 4.8, 1.2, 6),
                   air=(("spores", 1.2), ("ash_fall", 0.4))),
    "archives": dict(floor="sanctum_stone", wall="ruin_stone", ledge="tech_ledge", col="#ffd27a", ceil=("vaults", 5, 6.4, 3),
                     air=(("rune_glow", 1.2),)),
    "cadran": dict(floor="ancient_metal", wall="sanctum_stone", ledge="root_branch", col="#ffcf6a", ceil=("vaults", 7, 6, 2),
                   air=(("rune_glow", 1.6),)),
    "montee": dict(floor="nebula_rock", wall="forge_metal", ledge="chain_grate", col="#b48aff", ceil=("flat", 5),
                   air=(("spores", 1.6),)),
}


def vestiaire_shell(L, look, W, F):
    """A vestiaire's floor, its west and east walls and its ceiling (the board's shapes: bands of solids)."""
    L.solid(0, F, W, raid_armory.H, look["floor"])
    L.solid(0, 0, 2, F, look["wall"])
    L.solid(W - 2, 0, W, F - 4, look["wall"])  # over the passage to the arena (its rect: W-6 to W-2, F-4 to F)
    kind = look["ceil"]
    if kind[0] == "flat":
        L.solid(2, 0, W - 2, kind[1], look["wall"])
    elif kind[0] == "vaults":
        n, y, rise = kind[1:]
        w = 70.0 / n
        HA.bands(L, 2, W - 2, lambda xc: (0, int(round(y - rise * math.sin((xc % w) / w * math.pi)))), look["wall"], step=1)
    else:
        y, amp, step = kind[1:]
        HA.bands(L, 2, W - 2, lambda xc: (0, int(round(y + (amp * (0.6 + 0.4 * abs(math.sin(xc * 1.7))) if int(xc // (step / 2.0)) % 2 else 0)))),
                 look["wall"], step=1)


def vestiaire_decor(L, world, look, W, F):
    """What stands in a vestiaire (the board's, at its places by the hall's end; its patterns carried along the hall)."""
    col = look["col"]
    for effect, rate in look["air"]:
        L.emitter(3, 6, W - 3, F, effect, rate)
    if world == "serre":  # its glass roof between brass ribs, vines hanging from it, light falling through it
        w = 70.0 / look["ceil"][1]
        for k in range(int((W - 4) // w)):
            L.decor("serre_vitre", 2 + w * (k + 0.5), 7.5, alpha=0.8)
        for k, x in enumerate(range(9, W - 6, 7)):
            L.decor(("hanging_vine_long", "hanging_vine_short")[k % 2], x, 6, sway=0.6, alpha=0.9)
        for x in range(6, W - 4, 13):
            L.light(x, 5, "#e8ffd0", 90, flicker=0.15)
    elif world == "glacier":  # its two great hourglasses (gold sand running), smaller ones along the hall, icicles
        for x, sc in ((30, 2.0), (60, 2.0), (92, 2.7), (118, 2.7)):
            L.decor("glacier_sablier", x, 13 + 38 * sc / T, scale=sc, alpha=0.9)
            L.light(x, 13, col, 70 + 20 * sc, flicker=0.05)
        for x in range(5, W - 4, 8):
            L.decor(("icicles", "icicles_long")[(x // 8) % 2], x, 6, alpha=0.9)
    elif world == "forge":  # anvils, chains from the hoods, two furnaces glowing at the hall's end
        for x in (93, 111):
            L.decor("forge_anvil", x, F, scale=1.5)
        for x in (102, 120):
            L.decor("forge_gueule", x, F, scale=1.1, alpha=0.95)
            L.light(x, F - 3, col, 110, flicker=0.3)
        for x in (10, 22, 34, 46, 58, 70, 88, 100, 124):
            L.decor("hanging_chain_long", x, 6, scale=1.75, sway=0.4, alpha=0.9)
        for x in (28, 64):
            L.decor("forge_brazier", x, F)
    elif world == "ruines":  # broken columns of the sanctuary's stone behind the tablets (no collision), its mauve glow
        for x, h in ((12, 10), (34, 14), (56, 8), (74, 12), (88, 15), (98, 9), (108, 17), (119, 12)):
            L.solid(x - 1, F - h, x + 1, F, "sanctum_stone", layer="bg_decor", collision=False)
            L.solid(x - 2, F - h - 1, x + 2, F - h, "sanctum_stone", layer="bg_decor", collision=False)
        for x in range(20, W - 6, 24):
            L.light(x, 12, col, 140, flicker=0.2)
    elif world == "archives":  # bookcases along the hall, pointed windows over them, pages frozen in flight
        for k, x in enumerate(range(8, W - 6, 10)):
            L.decor("archives_rayonnage", x, F, scale=1.3, alpha=0.9, flip=k % 2 == 1)
        for x in range(10, W - 4, 20):
            L.decor("archives_vitrail", x, 10.5, scale=1.1, alpha=0.9)
        for k, (x, y) in enumerate(((20, 9), (41, 14), (63, 8), (86, 12), (97, 16), (108, 9), (119, 14), (130, 10))):
            L.decor("archives_page", x, y, scale=1.5, alpha=0.95, sway=0.5, rotation=(k * 37) % 60 - 30)
    elif world == "cadran":  # wall clocks, their hands turning, gears of the dial's movement
        for x, y, sc in ((20, 12, 1.6), (48, 11, 2.0), (72, 13, 1.7), (94, 12, 2.05), (116, 13, 1.7)):
            L.decor("cadran_horloge", x, y, scale=sc, alpha=0.95)
        for x, y, name in ((34, 20, "horloger_rouage_petit"), (60, 19, "horloger_rouage_moyen"), (105, 20, "horloger_rouage_moyen")):
            L.decor(name, x, y, scale=1.2, alpha=0.85)
    elif world == "montee":  # the Clockmaker's movement: great gears turning, a pendulum swinging
        for x, y, name, sc in ((20, 12, "horloger_rouage_moyen", 1.6), (44, 10, "horloger_rouage_grand", 1.6), (66, 14, "horloger_rouage_petit", 2.0),
                               (92, 11, "horloger_rouage_grand", 2.0), (100.2, 16.6, "horloger_rouage_moyen", 1.85), (118, 10, "horloger_rouage_grand", 1.6)):
            L.decor(name, x, y, scale=sc, alpha=0.85)
        L.decor("forge_balancier", 109, 5, scale=1.75, alpha=0.85)


def lair_armory(spec):
    """raid_armory.build(lair=True) for a world of the Horloger: the power tablets up on their ledges, the « Prêts » plate
    (every player present: those on it go to the arena together), the way back to the world; its hall in its world's look
    (VESTIAIRES, HORLOGER_REVISION 3)."""
    th = spec.theme
    look = VESTIAIRES[spec.folder]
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
    vestiaire_shell(L, look, W, F)
    vestiaire_decor(L, spec.folder, look, W, F)
    starts = [(8 + k, F) for k in range(0, 16, 2)]
    L.start(*starts[0])
    L.sign(11, F, tr("Vestiaire de l'arène : ajustez vos pouvoirs pour %s. Sautez sur une tablette ; quatre au plus." % spec.gigaboss,
                     "Arena's armory: adjust your powers for %s. Jump onto a tablet; four at most." % spec.gigaboss_en))
    x = 16
    for k, p in enumerate(raid_armory.powers()):
        ledge = F - (raid_armory.LOW if k % 2 == 0 else raid_armory.HIGH)
        L.oneway(x - 1, x + 1, ledge, look["ledge"])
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
    L.light(W - 16, F - 3, look["col"], 80, flicker=0.1)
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
            n = min(int(m["seconds"] // m["every"]) + 1, len(m["waves"]))  # HORLOGER_REVISION 2: its waves once
            hp = sum(A.enemy_hp(e["enemy"]) for k in range(n) for e in m["waves"][k])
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
    # The slow time fields (H5) crossed on the way, at their pace (the group split in two: each half crosses its wing's).
    t += sum(o["rect"][2] / T / A.GROUP_SPEED * (1.0 / o["props"]["factor"] - 1.0) for o in level["objects"]
             if o["type"] == "time_field" and o["props"].get("active", True) and 0.0 < o["props"]["factor"] < 1.0) / 2.0
    # The Cadran's rooms that change rule (their fields off until their dial switches them on): a quarter of the time fast, a
    # quarter slow, a quarter frozen (its enemies stopped), a quarter the right hour — their ambushes at about the same pace.

    # A register of the Archives: its book watched one turn of its clock, then its three mechanisms worked at their hours.
    t += sum(12 * ARC.HOUR_SECONDS + 10.0 for _ in raid.get("sequences", []))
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


def check_world(cat, levels, world=None):
    """The catalog and the levels agree, and the grid is closed: each floor's slab whole but for the ways up from the floor under
    it and the well; each gate a wall (or its door) from the slab over it to the floor, waiting for every ambush of its wing up to
    its floor; each mission and lift waiting for the same; every ambush an objective; no pack outside an ambush; the weights
    add up to 100; each edge its passages. La Forge: each wing's loop room (its loop, its echo, its plate, its vanne: a wall to the
    slab above, waiting for the ambushes of its wing below), nothing of an ambush in a loop (no enemy, no door would come back)."""
    world = world or SERRE_WORLD
    lv1 = levels[1]
    raid = lv1["metadata"]["raid"]
    # The owner's wish: no monster of raid 1 here, each world its own bestiary.
    check_bestiary()
    check_plan(world["plan"], world["enemies"])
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
        if m["id"] == world["well_mission"][0]:
            assert sorted(m["ambushes"]) == sorted(ambush_id(world["prefix"], 1, s) for s in SIDES), m["id"]
            continue
        f, side = wing_of(m["id"])
        assert sorted(m["ambushes"]) == up_to(side, f), (m["id"], m["ambushes"])
    for c in raid["coop"]:
        f, side = int(c["id"].split("_")[2]), c["id"].split("_")[3]
        # A goods lift waits for its wing's ambushes up to its floor; a vanne (at the arrival of a wing) for those under it.
        assert sorted(c["ambushes"]) == up_to(side, f - 1 if c.get("echoes") else f), (c["id"], c["ambushes"])
    loops = [o for o in lv1["objects"] if o["type"] == "time_loop"]
    vannes = [c for c in raid["coop"] if c.get("echoes")]
    assert len(vannes) == (2 * GRID_FLOORS if world["loops"] else 0) == len(loops), (len(vannes), len(loops))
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
    if world.get("check"):
        world["check"](sys.modules[__name__], cat, levels)  # its own rules (raid_archives.check)
    if world["clockwork"]:
        # Its mechanisms of the Échappement, of its world (their colours), in their places: never in a wall, a mechanism's
        # time never in the well's mechanism (its repair runs on the world's time).
        kinds = {o["type"] for o in lv1["objects"] if o.get("props", {}).get("world") == world["prefix"]}
        assert {"snowflake", "frozen_hourglass", "time_field"} <= kinds, kinds
        assert any(o["type"] == "solid" and o["props"].get("material") == "glacier_ice" for o in lv1["objects"]), "no glacier ice"
        mech = raid["well"]["mechanism"]
        for o in lv1["objects"]:
            if o["type"] in ("snowflake", "frozen_hourglass"):
                r = o["rect"]
                assert not covered(lv1, (r[0] + r[2] // 2) // T, (r[1] + r[3] // 2) // T), (o["id"], o["type"], "in a wall")
            if o["type"] == "time_field":
                r = o["rect"]
                assert r[0] + r[2] <= mech[0] or mech[0] + mech[2] <= r[0] or r[1] + r[3] <= mech[1], (o["id"], "over the well's mechanism")
    rooms = raid.get("instability", [])
    if world.get("instability"):
        # Le Cadran: each wing's ambush room changes rule. Its dial (an hour clock in mode « active », out of a wall) holds the
        # four rules, three hours each of its twelve; each rule's mechanisms exist, are of the world, off at the start (the
        # dial switches them), inside the room and nowhere else on the dial; the room holds its wing's ambush.
        assert len(rooms) == 2 * GRID_FLOORS, len(rooms)
        by_id = {o["id"]: o for o in lv1["objects"]}
        zones = [o for o in lv1["objects"] if o["type"] == "combat_zone"]
        for room in rooms:
            clock = by_id[room["clock"]]
            assert clock["type"] == "hour_clock" and clock["props"]["mode"] == "active", room["id"]
            assert room["span"] * len(room["rules"]) == 12 and len(room["rules"]) == len(RULES), room["id"]
            r = clock["rect"]
            assert not covered(lv1, (r[0] + r[2] // 2) // T, (r[1] + r[3] // 2) // T), (room["id"], "its dial in a wall")
            box = room["rect"]
            inside = lambda q: box[0] <= q[0] + q[2] / 2 <= box[0] + box[2] and box[1] <= q[1] + q[3] / 2 <= box[1] + box[3] + T
            listed_ = [t for rule in room["rules"] for t in rule["targets"]]
            assert len(listed_) == len(set(listed_)) == 3, (room["id"], listed_)
            entries = [e.strip() for e in clock["props"]["targets"].split(",") if e.strip()]
            assert sorted(e.split("@")[0] for e in entries) == sorted(listed_), (room["id"], entries)
            for t in listed_:
                o = by_id[t]
                assert o["type"] in ("time_field", "frozen_hourglass") and o["props"].get("world") == world["prefix"], (room["id"], t)
                assert inside(o["rect"]), (room["id"], t, "outside its room")
                if o["type"] == "time_field":
                    assert not o["props"]["active"], (room["id"], t, "on at the start")
                # Its dial out of each of its mechanisms' reach (a field's ellipse, an hourglass's ring): its hours keep the
                # world's time, whatever rule the room is at.
                cx, cy = r[0] + r[2] / 2, r[1] + r[3] / 2
                q = o["rect"]
                if o["type"] == "time_field":
                    ex, ey = (cx - q[0] - q[2] / 2) / (q[2] / 2), (cy - q[1] - q[3] / 2) / (q[3] / 2)
                    assert ex * ex + ey * ey > 1.0, (room["id"], t, "its dial in the field")
                else:
                    assert math.hypot(cx - q[0] - q[2] / 2, cy - q[1] - q[3] / 2) > o["props"]["radius"], (room["id"], t, "its dial frozen")
            assert any(inside(z["rect"]) for z in zones), (room["id"], "no ambush in it")
    else:
        assert not rooms, "rooms that change rule outside the Cadran"
    if world.get("ruins"):
        # Its mechanisms, of its world, in every wing: a bridge of rewind stones (each one's place free, the floor under where it
        # lies fallen, the terraces at its ends), rising rubble, an escapement that rewinds, a clock hand (never in a wall,
        # nothing of an ambush on its bridge), and none in the well (nothing climbs the well).
        mine = [o for o in lv1["objects"] if o.get("props", {}).get("world") == world["prefix"]]
        count = lambda t: len([o for o in mine if o["type"] == t])  # noqa: E731
        wings = 2 * GRID_FLOORS
        assert count("rising_rubble") == wings and count("escapement") == wings and count("clock_hand") == wings, \
            (count("rising_rubble"), count("escapement"), count("clock_hand"))
        stones = [o for o in mine if o["type"] == "rewind_stone"]
        assert len(stones) == wings * (BRECHE[2] - BRECHE[1]) // 2, len(stones)
        for o in mine:
            r = o["rect"]
            assert not (WELL[0] * T <= r[0] + r[2] / 2 < WELL[1] * T), (o["id"], "in the well")
            cx, cy = (r[0] + r[2] // 2) // T, (r[1] + r[3] // 2) // T
            assert not covered(lv1, cx, cy), (o["id"], o["type"], "in a wall")
        for s in stones:
            r = s["rect"]
            row, col = r[1] // T, r[0] // T
            assert covered(lv1, col, (r[1] + s["props"]["drop"]) // T + 1), (s["id"], "its fallen place over nothing")
            # Flush in the floor when fallen (rising, it lifts whoever is in the breach), nothing to pick up under it.
            assert covered(lv1, col, (r[1] + s["props"]["drop"]) // T) and not covered(lv1, col, (r[1] + s["props"]["drop"]) // T - 1), \
                (s["id"], "not flush in the floor of its breach")
            assert not any(o["type"] in ("health_orb", "energy_orb") and o["rect"][0] < r[0] + r[2] and r[0] < o["rect"][0] + o["rect"][2]
                           and r[1] < o["rect"][1] + o["rect"][3] and o["rect"][1] < r[1] + s["props"]["drop"] + r[3]
                           for o in lv1["objects"]), (s["id"], "an orb under its bridge")
            assert not any(o["type"] in ("enemy", "door") and o["rect"][0] < r[0] + r[2] and r[0] < o["rect"][0] + o["rect"][2]
                           and o["rect"][1] < r[1] + r[3] and r[1] < o["rect"][1] + o["rect"][3] for o in lv1["objects"]), s["id"]
        for f in range(1, GRID_FLOORS + 1):
            for side in SIDES:
                (first, _), d = wing(side, f)
                a = Along(first, d)
                for u0, u1 in ((BRECHE[0], BRECHE[1]), (BRECHE[2], BRECHE[3])):
                    x0, x1 = a.tiles_span(u0, u1)
                    assert all(covered(lv1, x, GRID_TOPS[f - 1] - BRECHE_UP) for x in range(x0, x1)), (f, side, "a terrace of its breach")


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


def world_elements(folder):
    """The world's own sight in the film's second shot: the Serre's vines grow too fast then calm down, the Glacier's snow falls
    in slow motion then at its own speed, the Forge's anvils strike the same hour again and again then stop (their time held, then running again: the story engine's « hold »)."""
    if folder == "glacier":
        out = []
        for k in range(9):
            x = 60.0 + 105.0 * k
            out.append({"id": "flocon%d" % k, "sprite": "animations/stories/horloger_flocon.json", "depth": 0.85 + 0.01 * (k % 3),
                        "keys": [{"t": 0.0, "pos": [x, -20.0 - 60.0 * (k % 4)], "scale": 1.6 + 0.3 * (k % 3), "clip": "idle", "offset": 0.13 * k},
                                 {"t": 2.0, "pos": [x + 6.0, 20.0 + 30.0 * (k % 4)], "ease": "linear"},
                                 {"t": 7.0, "pos": [x + 24.0, 600.0]}]})
        return out
    if folder == "archives":
        # Its pages hang between two seconds, then fall at last.
        return [{"id": "page%d" % k, "sprite": "animations/stories/horloger_page.json", "depth": 0.85 + 0.01 * (k % 3),
                 "keys": [{"t": 0.0, "pos": [70.0 + 110.0 * k, 80.0 + 70.0 * (k % 4)], "scale": 1.4 + 0.2 * (k % 3), "clip": "idle"},
                          {"t": 2.0, "pos": [70.0 + 110.0 * k, 80.0 + 70.0 * (k % 4)], "ease": "in"},
                          {"t": 7.0, "pos": [90.0 + 110.0 * k, 620.0]}]}
                for k in range(8)]
    if folder == "ruines":
        # Its fallen stones rise backwards, then stop where they are (their time held from 2 s).
        return [{"id": "pierre%d" % k, "sprite": "animations/stories/horloger_debris.json", "depth": 0.85 + 0.01 * (k % 3), "hold": [2.0],
                 "keys": [{"t": 0.0, "pos": [80.0 + 115.0 * k, 600.0 - 25.0 * (k % 3)], "scale": 2.4 + 0.4 * (k % 3), "clip": "roche"},
                          {"t": 7.0, "pos": [92.0 + 115.0 * k, 180.0 + 40.0 * (k % 4)], "ease": "linear"}]}
                for k in range(8)]
    if folder == "cadran":
        # Its hands run mad (the laws of the worlds changing from hour to hour), then hold the right hour.
        return [{"id": "aiguille%d" % k, "sprite": "animations/stories/horloger_aiguille_%s.json" % ("m" if k % 2 == 0 else "h"), "depth": 0.85,
                 "hold": [2.0], "keys": [{"t": 0.0, "pos": [200.0 + 280.0 * k, 470.0], "scale": 1.5 + 0.2 * (k % 2), "clip": "folle", "offset": 0.19 * k}]}
                for k in range(3)]
    if folder == "forge":
        # Its anvils strike the same hour again and again, then stop.
        return [{"id": "enclume%d" % k, "sprite": "animations/stories/horloger_enclume.json", "depth": 0.85, "hold": [2.0],
                 "keys": [{"t": 0.0, "pos": [150.0 + 330.0 * k, 520.0], "scale": 1.6 + 0.2 * (k % 2), "clip": "frappe", "offset": 0.21 * k}]}
                for k in range(3)]
    return [
        # Its vines grow too fast, then calm down: their time held from 2 s (the story engine's « hold »).
        {"id": "lianes%d" % k, "sprite": "animations/stories/horloger_lianes.json", "depth": 0.85, "hold": [2.0],
         "keys": [{"t": 0.0, "pos": [90.0 + 200.0 * k, 560.0], "scale": 1.9 + 0.2 * (k % 2), "clip": "pousse", "offset": 0.17 * k}]}
        for k in range(5)
    ]


FILM_DUST = {"serre": "#8fe8a0", "glacier": "#e6fbff", "forge": "#ffb46a", "ruines": "#d6a8ff", "archives": ARC.DUST, "cadran": "#ffe08a"}
TITLE_COLOUR = {"serre": "#c8ffb0", "glacier": "#bff6ff", "forge": "#ffb46a", "ruines": "#e0c8ff", "archives": ARC.TITLE, "cadran": "#ffe08a"}


def repaired(folder, upper=False):
    """« est réparée » (a feminine world), « est réparé » or « sont réparées » (a plural one, PLURAL)."""
    word = "réparée" if FEMININE.get(folder, True) else "réparé"
    word = ("sont " + word + "s") if folder in PLURAL else ("est " + word)
    return word.upper() if upper else word


def repaired_en(folder, upper=False):
    """« is repaired » or « are repaired » (a plural world)."""
    word = "are repaired" if folder in PLURAL else "is repaired"
    return word.upper() if upper else word


def write_film(spec, world):
    """data/raids/horloger_<dir>_reparee.json (the shots: captions, lengths, titles; English with --en) and its scenes."""
    part, folder, hour, name, law, calm, boss, enemy, colour = world
    shots = []
    for scene, length, (fr, en) in FILM_SHOTS:
        shot = {"scene": scene, "duration": length, "text": ""}
        if scene == "rouages":
            shot["text"] = tr(fr, en)
        elif scene == "monde":
            shot["text"] = tr(fr % (name[0], calm[0][0].lower() + calm[0][1:]), en % (name[1], calm[1][0].lower() + calm[1][1:]))
        else:
            shot["titles"] = [{"t": 0.8, "to": 6.6, "text": tr("%s %s" % (name[0].upper(), repaired(folder, True)), "%s %s" % (name[1].upper(), repaired_en(folder, True))),
                               "subtitle": tr("Le portail du puits est ouvert", "The well's portal is open"),
                               "pos": [0.5, 0.36], "width": 0.84, "size": 60, "color": TITLE_COLOUR.get(folder, "#c8ffb0")}]
        shots.append(shot)
    film = {"format": "cosmic.film", "version": 1,
            "comment": "Written by tools/levelgen/raid_horloger.py: the film of a world of the Horloger repaired (docs/HORLOGER.md), played to "
                       "every player of an instance in the world at the step its repair reaches 100 %. Its scenes are in the file next to it.",
            "boss": "horloger", "kind": "film", "title": tr("%s %s" % (name[0].upper(), repaired(folder, True)), "%s %s" % (name[1].upper(), repaired_en(folder, True))),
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
        ] + world_elements(folder) + [
            {"id": "gardien", "sprite": "animations/stories/horloger_gardien.json", "depth": 0.6, "pulse": [0.15, 0.13],
             "keys": [{"t": 0.0, "pos": [760.0, 580.0], "scale": 1.445, "alpha": 0.0, "clip": folder}, {"t": 3.5, "alpha": 0.0, "ease": "linear"},
                      {"t": 6.5, "alpha": 0.55}]},
            {"id": "feuilles", "particles": "dust", "color": FILM_DUST.get(folder, "#8fe8a0"), "area": [60.0, 100.0, 840.0, 400.0], "depth": 0.9,
             "keys": [{"t": 0.0, "alpha": 0.6}]},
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
        if role in ("mission", "archive"):
            # The ambushes it waits for (the gates between it and the well; a register, those of its wing under it): the server
            # refuses it before them.
            o["ambushes"] = next((list(m["ambushes"]) for m in missions if m["id"] == oid), [])
        objectives.append(o)
    done, done_en = repaired(spec.folder), repaired_en(spec.folder)
    locks = {"repair": {"hint": tr("le portail s'ouvre quand %s %s (toutes ses missions et ses embuscades)" % (spec.title, done),
                                   "the portal opens once %s %s (all its missions and ambushes)" % (spec.title_en, done_en)),
                        "message": tr("%s %s : le portail du puits s'ouvre !" % (spec.title, done),
                                      "%s %s: the well's portal opens!" % (spec.title_en, done_en)),
                        "objective": tr("réparer %s (toutes ses missions)" % spec.title, "repair %s (all its missions)" % spec.title_en)}}
    return {"id": spec.id, "revision": WORLD_REVISIONS[spec.folder], "raid": "horloger", "branch": spec.part, "world": spec.folder,

            "name": spec.title.upper(), "gigaboss": spec.gigaboss, "start_zone": 1, "generators_needed": 0, "lock_texts": locks,
            "zones": zones, "edges": [{"a": a, "b": b, "lock": lock, "secret": s} for a, b, lock, s in spec.edges],
            "objectives": objectives}


def raid_catalog(open_parts, final_open=False):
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
            # The final route's map (tools/levelgen/raid_montee.py: data/raids/horloger/montee): open once the six guardians fell.
            "final": {"id": fid, "dir": "montee", "open": final_open, "name": tr(*fname), "description": tr(*fdesc), "sealed": tr(*flabel)},
            "innomme": {"name": tr(*INNOMME[0]), "description": tr(*INNOMME[1])}}


# ------------------------------------------------------------------ the overview of a world (--map FILE.png)
MAP_NAMES = {"thornwarden": "T", "echo_thornwarden": "t", "spore_queen": "Q", "echo_spore_queen": "q", "mycelia": "M", "echo_mycelia": "m"}
MAP_ROLES = {"thornwarden": "Thornwarden (gardien lourd : charge, frappe le sol, ronces)", "echo_thornwarden": "Écho de Thornwarden",
             "spore_queen": "Reine sporale (enracinée : morsures, pluie de spores)", "echo_spore_queen": "Écho de la Reine sporale",
             "mycelia": "Mycélia (cages, tourbillons, spores qui suivent)", "echo_mycelia": "Écho de Mycélia"}
# The Glacier's mini-bosses (Glacior's guardians and their echoes).
GLACIER_MAP_NAMES = {"glaciarch": "G", "echo_glaciarch": "g", "frost_hydra": "H", "echo_frost_hydra": "h", "cryowyrm": "C", "echo_cryowyrm": "c",
                     "aurorax": "A", "echo_aurorax": "a", "howling_wyrm": "W", "echo_howling_wyrm": "w"}
GLACIER_MAP_ROLES = {"glaciarch": "Glaciarque (lourd : lame sismique, charge, forêt de glace)", "echo_glaciarch": "Écho du Glaciarque",
                     "frost_hydra": "Hydre de givre (enracinée : morsures, stalactites)", "echo_frost_hydra": "Écho de l'Hydre de givre",
                     "cryowyrm": "Cryowyrm (volant : souffle et piqués)", "echo_cryowyrm": "Écho du Cryowyrm",
                     "aurorax": "Aurorax (prismes, charges, lac gelé)", "echo_aurorax": "Écho d'Aurorax",
                     "howling_wyrm": "Wyrm hurlante (volante : éclats, piqués, météores)", "echo_howling_wyrm": "Écho de la Wyrm hurlante"}
FORGE_MAP_NAMES = {"magmaroth": "M", "echo_magmaroth": "m", "ignivore": "I", "echo_ignivore": "i", "crucible_heart": "C",
                   "echo_crucible_heart": "c", "pyrogyre": "P", "echo_pyrogyre": "p", "forge_core": "F", "echo_forge_core": "f"}
FORGE_MAP_ROLES = {"magmaroth": "Magmaroth (lourd : marteau, ruée, gerbes de magma)", "echo_magmaroth": "Écho de Magmaroth",
                   "ignivore": "Ignivore (volant : flammes, piqués)", "echo_ignivore": "Écho d'Ignivore",
                   "crucible_heart": "Cœur du Creuset (enraciné : coulées, gerbes)", "echo_crucible_heart": "Écho du Cœur du Creuset",
                   "pyrogyre": "Pyrogyre (volant : anneaux de feu)", "echo_pyrogyre": "Écho de Pyrogyre",
                   "forge_core": "Forgeron Primordial (volant : creusets, chaînes)", "echo_forge_core": "Écho du Forgeron Primordial"}
RUINES_MAP_NAMES = {"archon_catacombs": "A", "echo_archon_catacombs": "a", "nyxara": "N", "echo_nyxara": "n", "prime_sentinel": "S",
                    "echo_prime_sentinel": "s", "astrarque": "R"}
RUINES_MAP_ROLES = {"archon_catacombs": "Archonte des Catacombes (lourd, au sol : charge, ronces, rayon du cœur)",
                    "echo_archon_catacombs": "Écho de l'Archonte des Catacombes",
                    "nyxara": "Nyxara (volante : pas de l'ombre, étoiles, puits gravitationnel)", "echo_nyxara": "Écho de Nyxara",
                    "prime_sentinel": "Sentinelle Prime (volante : disques, rayon de l'œil, plongée)", "echo_prime_sentinel": "Écho de la Sentinelle Prime",
                    "astrarque": "Astrarque (volant, le plus lourd : rayon de fusion, grêle, piqué)"}
# The Cadran's mini-bosses (the sentinels and machines of the dial).
CADRAN_MAP_NAMES = {"prime_sentinel": "S", "echo_prime_sentinel": "s", "forge_core": "F", "echo_forge_core": "f", "astrarque": "A"}
CADRAN_MAP_ROLES = {"prime_sentinel": "Sentinelle Prime (volante : rayons, drones)", "echo_prime_sentinel": "Écho de la Sentinelle Prime",
                    "forge_core": "Forgeron Primordial (volant : creusets, chaînes)", "echo_forge_core": "Écho du Forgeron Primordial",
                    "astrarque": "Astrarque (volant, lourd : étoiles, comètes)"}
MAP_OF = {"serre": (MAP_NAMES, MAP_ROLES), "glacier": (GLACIER_MAP_NAMES, GLACIER_MAP_ROLES), "forge": (FORGE_MAP_NAMES, FORGE_MAP_ROLES),
          "ruines": (RUINES_MAP_NAMES, RUINES_MAP_ROLES), "archives": (ARC.MAP_NAMES, ARC.MAP_ROLES),
          "cadran": (CADRAN_MAP_NAMES, CADRAN_MAP_ROLES)}
# The colours of a world's overview: its rock, its ledges.
MAP_COLOURS = {"serre": ((46, 92, 56), (120, 170, 96)), "glacier": ((58, 84, 128), (176, 214, 240)), "forge": ((86, 58, 50), (196, 150, 96)),
               "ruines": ((70, 56, 96), (186, 160, 214)), "archives": ARC.MAP_COLOURS, "cadran": ((92, 84, 60), (232, 212, 154))}
MARGIN = 34  # the overview's left margin (the floors' numbers)
MAP_KINDS = {"carry": "Porter des pièces", "wind": "Remonter les clés", "hold": "Tenir les plaques", "defend": "Défendre la réparation"}


def overview(level, path, scale=3, folder="serre"):
    """A reduced picture of the whole world (PIL): its five floors and five sectors, the central well and its balconies, the
    gates, the ways up (stairs, lifts), the ambushes (their zone; their mini-bosses counted in their label), the missions (keys,
    plates and lever, pieces and their guards, defended mechanisms), the checkpoints, the world's law; each sector labelled
    (fitted to its width: never over the next one nor out of the picture), a legend under it. For the documentation and the
    reviews only (the game never reads it)."""
    from PIL import Image, ImageDraw, ImageFont

    raid = level["metadata"]["raid"]
    grid = raid["grid"]
    names, roles = MAP_OF[folder]
    rock_c, ledge_c = MAP_COLOURS[folder]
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
            rect(o["rect"], fill=(150, 226, 255) if o["props"].get("material") == "glacier_ice" else rock_c)
        elif t == "oneway":
            rect(o["rect"], fill=ledge_c)
        elif t == "moving_platform":
            rect(o["rect"], fill=(159, 216, 255))
        elif t == "damage_zone":
            rect(o["rect"], fill=(200, 110, 50))
        elif t == "combat_zone":
            rect(o["rect"], outline=(170, 110, 255), width=2)
    # The Forge's loops (H11): the room that comes back, its escapement steps (H3), its gear (H1), the plate of its vanne (H13).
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
        elif o["type"] == "clock_hand" and raid.get("instability"):
            # (the Cadran's: its circle: where it sweeps; a line: its hand at the start)
            r_, pr = o["rect"], o["props"]
            cx, cy = to((r_[0] + r_[2] / 2) / T, (r_[1] + r_[3] / 2) / T)
            rr = pr["length"] / T * scale
            d.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], outline=(120, 100, 60), width=1)
            a_ = math.radians(pr["angle"])
            d.line([cx, cy, cx + rr * math.sin(a_), cy - rr * math.cos(a_)], fill=(255, 196, 120), width=2)
    # The Archives (H16, H18): a suspended second (its room, outlined), its pages (steps while frozen), a register's room (its three
    # mechanisms, its clock of the hours, its book).
    seqs = raid.get("sequences", [])
    for o in objs:
        if o["type"] == "suspended_second":
            rect(o["rect"], outline=(201, 212, 255), width=1)
    for sq in seqs:
        rect(sq["room"], fill=(52, 46, 84))
        rect(sq["book"], fill=(244, 232, 200))
    for o in objs:
        if o["type"] == "suspended_page":
            r_ = o["rect"]
            rect([r_[0], r_[1] - 8, r_[2], r_[3] + 8], fill=(232, 236, 255))
        elif o["type"] == "lever":
            rect(o["rect"], fill=(255, 210, 122))
        elif o["type"] == "hour_clock":
            x0_, y0_ = to(o["rect"][0] / T, o["rect"][1] / T)
            x1_, y1_ = to((o["rect"][0] + o["rect"][2]) / T, (o["rect"][1] + o["rect"][3]) / T)
            d.ellipse([x0_, y0_, x1_ - 1, y1_ - 1], outline=(244, 232, 200), width=2)
    # The Ruines: a bridge of rewind stones (H14: each stone in its place, a line down to where it lies fallen), rising rubble
    # (H15: its column, dots rising), a clock hand (H17: the circle it sweeps).
    ruins = set()
    for o in objs:
        r = o["rect"]
        if o["type"] == "rewind_stone":
            ruins.add("rewind_stone")
            rect(r, fill=(214, 168, 255))
            x0_, y0_ = to((r[0] + r[2] / 2) / T, (r[1] + r[3]) / T)
            _, y1_ = to(0, (r[1] + r[3] + o["props"]["drop"]) / T)
            for yy in range(int(y0_) + 2, int(y1_), 3):
                d.point((x0_, yy), fill=(214, 168, 255))
        elif o["type"] == "rising_rubble":
            ruins.add("rising_rubble")
            x0_, y0_ = to(r[0] / T, r[1] / T)
            x1_, y1_ = to((r[0] + r[2]) / T, (r[1] + r[3]) / T)
            d.rectangle([x0_, y0_, x1_ - 1, y1_ - 1], outline=(190, 150, 230))
            for yy in range(int(y0_) + 3, int(y1_) - 1, 7):
                d.rectangle([x0_ + 2, yy, x1_ - 3, yy + 2], fill=(190, 150, 230))
        elif o["type"] == "clock_hand" and not raid.get("instability"):
            ruins.add("clock_hand")
            cx_, cy_ = to((r[0] + r[2] / 2) / T, (r[1] + r[3] / 2) / T)
            rr = o["props"]["length"] / T * scale
            d.ellipse([cx_ - rr, cy_ - rr, cx_ + rr, cy_ + rr], outline=(255, 210, 122), width=1)
            d.line([cx_, cy_, cx_ + rr, cy_], fill=(255, 210, 122), width=2)
    for o in objs:
        if o["type"] == "door":
            rect(o["rect"], fill=(255, 150, 120))
    # The mechanisms of the Échappement: a slow time field (its bubble), a carrying snowflake (where it starts, its fall), a
    # frozen hourglass (its hourglass and the ring it freezes).
    clock = set()
    # Le Cadran: the rooms that change rule (their box, their dial: hour clocks H18, its hand on its first hour); their
    # mechanisms (a fast field, a slow one, a frozen hourglass) are theirs, drawn with them.
    rooms = raid.get("instability", [])
    ruled = {t for room in rooms for rule in room["rules"] for t in rule["targets"]}
    for room in rooms:
        rect(room["rect"], outline=(255, 224, 138), width=2)
        c_ = next(x for x in objs if x["id"] == room["clock"])["rect"]
        cx, cy = to((c_[0] + c_[2] / 2) / T, (c_[1] + c_[3] / 2) / T)
        d.ellipse([cx - 7, cy - 7, cx + 7, cy + 7], outline=(255, 224, 138), width=2, fill=(40, 34, 20))
        d.line([cx, cy, cx, cy - 6], fill=(255, 224, 138), width=2)
        d.line([cx, cy, cx + 4, cy], fill=(255, 224, 138), width=1)
    for o in objs:
        r = o["rect"]
        if o["id"] in ruled:
            if o["type"] == "time_field":
                x0, y0 = to(r[0] / T, r[1] / T)
                x1, y1 = to((r[0] + r[2]) / T, (r[1] + r[3]) / T)
                fast = o["props"]["factor"] > 1.0
                inset = 0 if fast else 4
                d.ellipse([x0 + inset, y0 + inset, x1 - inset, y1 - inset], outline=(255, 140, 90) if fast else (120, 200, 255), width=1)
            else:
                cx, by = to((r[0] + r[2] / 2) / T, (r[1] + r[3]) / T)
                d.polygon([(cx - 4, by - 12), (cx + 4, by - 12), (cx, by - 6)], fill=(200, 240, 255))
                d.polygon([(cx - 4, by), (cx + 4, by), (cx, by - 6)], fill=(200, 240, 255))
            continue
        if o["type"] == "time_field":
            clock.add("time_field")
            x0, y0 = to(r[0] / T, r[1] / T)
            x1, y1 = to((r[0] + r[2]) / T, (r[1] + r[3]) / T)
            d.ellipse([x0, y0, x1, y1], outline=(120, 200, 255), width=2)
        elif o["type"] == "snowflake":
            clock.add("snowflake")
            x0, y0 = to(r[0] / T, r[1] / T)
            x1, _ = to((r[0] + r[2]) / T, 0)
            _, y1 = to(0, (r[1] + o["props"]["fall"]) / T)
            for yy in range(int(y0) + 4, int(y1), 6):
                d.point(((x0 + x1) // 2, yy), fill=(230, 245, 255))
            d.rectangle([x0, y0, x1 - 1, y0 + 2], fill=(255, 255, 255))
        elif o["type"] == "frozen_hourglass":
            clock.add("frozen_hourglass")
            cx, by = to((r[0] + r[2] / 2) / T, (r[1] + r[3]) / T)
            d.polygon([(cx - 4, by - 12), (cx + 4, by - 12), (cx, by - 6)], fill=(255, 214, 120))
            d.polygon([(cx - 4, by), (cx + 4, by), (cx, by - 6)], fill=(255, 214, 120))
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
            extra = "boucle et vanne, " if loops else "pont à rebours, " if ruins else ""
            if any(sq["floor"] == f and sq["side"] == side for sq in seqs):
                extra = "registre, "
            label("%s · %spoint de contrôle, %s (%d vagues), barrage" % (head, extra, "embuscade en salle instable" if rooms else "embuscade", n),
                  (x0, y + 2, x1, 0), (200, 160, 255))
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
    law = raid["magma"]["name"] if raid.get("magma") else "poussée des ronces"
    rows = [(rock_c, "roche, dalles des étages"), (ledge_c, "corniches, escaliers, balcons"), ((255, 90, 90), "barrage (attend les embuscades de son aile)"),
            ((255, 150, 120), "porte"), ((170, 110, 255), "zone d'une embuscade"), ((200, 110, 50), "loi du monde : %s" % law[0].lower() + law[1:]),
            ((159, 216, 255), "monte-charge"), ((255, 230, 120), "point de contrôle"), ((255, 255, 255), "apparition (fond du puits)"),
            ((200, 140, 255), "portail (s'ouvre à 100 %)"), ((159, 255, 240), "balcon sur le puits (la réparation se voit)")]
    if rooms:
        rows += [((255, 224, 138), "salle instable et son cadran (H18) : sa règle change toutes les %d s, annoncée avant" % int(RULE_HOUR * 3)),
                 ((255, 140, 90), "accélération (H5 : un champ où tout va %s fois plus vite)" % ("%g" % RULE_FAST).replace(".", ",")),
                 ((120, 200, 255), "ralenti (H5 : un champ où tout va %s fois moins vite)" % ("%.2g" % (1 / RULE_SLOW)).replace(".", ",")),
                 ((200, 240, 255), "figé (H10 : un sablier fige ennemis et tirs %d s)" % int(RULE_FROZEN)),
                 ((255, 196, 120), "aiguille (H17) à chevaucher, engrenage (H1) et orbe d'énergie")]
    if clock and not rooms:
        rows += [((150, 226, 255), "glace qui glisse"), ((120, 200, 255), "champ temporel lent (H5 : tout y va deux fois moins vite)"),
                 ((230, 245, 255), "flocon porteur (H9 : il descend lentement, pointillés : sa chute)"),
                 ((255, 214, 120), "sablier gelé (H10 : frappé, il fige ennemis et tirs autour de lui)")]
    if seqs:
        rows += [((201, 212, 255), "seconde suspendue (H16) : tout s'y fige %.1f s toutes les %.1f s, sauf les joueurs"
                  % (ARC.SECOND_FROZEN, ARC.SECOND_FROZEN + ARC.SECOND_RUNNING)),
                 ((232, 236, 255), "page suspendue (H16) : une marche tant que le temps est figé"),
                 ((52, 46, 84), "registre : le livre rejoue la séquence, ses 3 mécanismes à leurs heures ouvrent la porte"),
                 ((244, 232, 200), "livre du registre ; cercle : horloge des heures (H18)"),
                 ((255, 210, 122), "mécanisme du registre (levier)")]
    if loops:
        rows += [((150, 120, 255), "boucle (H11) : la salle revient à son départ toutes les %d s ; son écho de Nova (H12)" % LOOP_PERIOD),
                 ((57, 240, 216), "plaque de la vanne (H13) : un joueur et son écho ensemble l'ouvrent"),
                 ((255, 196, 120), "échappements (H3) et engrenage (H1), ramenés par la boucle")]
    if ruins:
        rows += [((214, 168, 255), "pont à rebours (H14) : ses pierres tombées remontent à l'approche"),
                 ((190, 150, 230), "gravats montants (H15) : un ascenseur de pierres vers le pont haut"),
                 ((255, 196, 120), "échappement qui rembobine (H3) : il monte cran par cran, puis redescend d'un coup"),
                 ((255, 210, 122), "aiguille géante (H17) : elle tourne par crans, on monte dessus")]
    for k, (c, t) in enumerate(rows):
        x = 14 + (k % 3) * 520
        y = ly + (k // 3) * 20
        d.rectangle([x, y + 3, x + 12, y + 13], fill=c)
        label(t, (x + 18, y, x + 510, 0), (200, 204, 236), 12)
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


# Each world with a map: its builder, the minutes of its guardian's fight as measured (docs/HORLOGER.md « Mesure »), the owner's
# aim for the world with 8 players (the raid lasts two hours, its worlds shared by several groups).
MAPPED = [(serre, 6.0, (40.0, 55.0)), (glacier, 6.0, (45.0, 55.0)), (forge, 6.0, (45.0, 55.0)), (ruines, 6.0, (45.0, 55.0)),
          (archives, 6.0, (45.0, 55.0)), (cadran, 6.0, (45.0, 55.0))]


def main():
    cats, built = [], []
    for build, fight_minutes, (lo, hi) in MAPPED:
        spec, levels, _ = build()
        minutes = {1: round(estimate_minutes(levels[1]), 1), 2: fight_minutes}
        assert lo <= minutes[1] <= hi, (spec.part, "for 8 players", minutes[1])
        print("%s : %.1f min pour 8 joueurs (modèle estimate_minutes), %d tuiles de large" % (spec.part, minutes[1], levels[1]["bounds"][2] // T))
        for m in levels[1]["metadata"]["raid"]["missions"]:
            # HORLOGER_REVISION 2: a mission's waves come once; a defence's cover its repair (one every `every` seconds).
            if m["kind"] == "defend":
                assert len(m["waves"]) * m["every"] >= m["seconds"], (m["id"], "too few waves for its repair")
        cat = world_catalog(spec, minutes, levels[1]["metadata"]["raid"]["missions"] + levels[1]["metadata"]["raid"].get("sequences", []))
        check_world(cat, levels, spec.world)
        A.write_json(os.path.join(RAID_DIR, spec.folder, "branch.json"), cat)
        write_film(spec, next(w for w in WORLDS if w[0] == spec.part))
        cats.append(cat)
        built.append((spec, levels))
    # The final route and l'Innommé (docs/HORLOGER.md « La Montée, l'Horloger et l'Innommé »): its own generator, its catalog
    # apart from the six worlds' (the server counts the guardians fallen on `catalogs` only).
    import raid_montee  # noqa: E402
    final_cat, _ = raid_montee.build()
    raid = raid_catalog({c["branch"] for c in cats}, True)
    A.write_json(os.path.join(RAID_DIR, "horloger.json"), raid)
    server = dict(raid)
    server["catalogs"] = cats
    server["final_catalog"] = final_cat
    A.write_json(SERVER_COPY, server)
    if "--en" in sys.argv and sys.argv.index("--en") + 1 < len(sys.argv):
        A.write_english(sys.argv[sys.argv.index("--en") + 1])
    if "--map" in sys.argv and sys.argv.index("--map") + 1 < len(sys.argv):
        # « --map FILE.png [world] »: the overview of a world (the Serre's by default).
        args = sys.argv[sys.argv.index("--map") + 1:]
        folder = args[1] if len(args) > 1 and not args[1].startswith("--") else "serre"
        spec, levels = next((s, lv) for s, lv in built if s.folder == folder)
        overview(levels[1], args[0], folder=folder)



if __name__ == "__main__":
    main()
