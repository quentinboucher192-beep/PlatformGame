"""Builds data/outremonde/outremonde.json — « L'Outremonde » (2.191, docs/OUTREMONDE.md), the hidden world behind the
portal of the campaign map (30 secret relics). Step 1: le Seuil (the hub) and les Racines suspendues, a forest hanging
from the ceiling, in rooms laid on a grid of cells.

Each cell is a room (the Seuil and the guardian's den take two; since release 1, a lowercase letter joins two to four
cells, making a rectangle, into one room): its left wall and its ceiling are its own (two tiles), the cell on its right
and the one under it draw the others. The rooms are linked by a random spanning tree grown from the
Seuil (deep first: long branches to explore) and a few loops; a link is a door at the floor (side by side) or a hole in
the floor with a one-way trapdoor over it and a stair of sub-platforms under it (one above the other). A door of the
upper cells of a tall room has a landing before it and a stair along the wall.

Nova's reach (data/player.json): a jump 3.6 tiles, the double jump 6.4, the Triple saut 9.1, the Dash 4.3 across.
The route needs only what she has at the start (the Onde énergétique, found in its third room, opens nothing: it hits
from afar): the Dash, in the first sanctuary, breaks the crystal walls closing some branches (the second
sanctuary, the Triple saut, is behind one); the Triple saut reaches the high ledges (8 tiles above the floor, 12 tiles
at least from any wall or platform). Hidden rooms are leaves of the tree behind a secret wall or a false floor.
The guardian, L'Aïeule-Racine, waits in her den at the bottom.

metadata.outremonde lists the regions and the rooms (rect in pixels, region, kind): the game counts the rooms visited
(game/outremonde/Outremonde.h). Not part of the campaign: no seals, stations nor rating.

The player's save names rooms, checkpoints and what is kept once taken (shards, hearts, tablets, guardians) by their id:
these ids are places counted from the Seuil's first cell (rooms: cells; objects: pixels), never the order they were
built in. The world can grow on any side, and a room be laid out again, without a save pointing at something else:
the rooms already released (DELIVERED) are drawn first, as they were, and the rooms added since hang on them with draws
of their own. outremonde_kept.txt lists the ids released: the world is not written while one of them is gone. A shard
that moved inside its room (a door or a hole added, a draw of a released room changed) keeps a released name away from
the place it tells: the run says how many, room by room.

Run from the repository root:  python3 tools/levelgen/outremonde.py
  --freeze       at each release, once its grid is in DELIVERED and its chests and keys (printed by a run without option)
                 in LIVRES (outremonde_om_objets.py): the new ids join outremonde_kept.txt
  --accept-lost  a loss that is meant (a room laid out again): the ids gone leave outremonde_kept.txt
  --preuves F    writes in F (json) what each room built by a type of the catalogue declares to be proven
"""
import bisect
import copy
import json
import os
import pprint
import random
import subprocess
import sys
import zlib

from levelkit import Level, ROOT, T, enemy_size
import outremonde_om_base
import outremonde_garnir
import outremonde_om_boutiques
import outremonde_om_objets
import outremonde_salles
from sylvanox_common import flora, vines
import outremonde_decors
import outremonde_formes
import outremonde_retouches
import outremonde_sables  # 2.239: Les Sables creux, their rooms (REGION_MODULES)
import outremonde_forge  # 2.239: La Forge noyée, its rooms
import outremonde_conduits  # Les Conduits, their rooms
import outremonde_lacs  # Les Lacs du dessous, their rooms
import outremonde_jardins  # Les Jardins à l'envers, their rooms
import outremonde_cristal  # Les Cavernes de cristal, their rooms
import outremonde_coeur  # Le Cœur de l'Outremonde, its rooms
import outremonde_cite  # La Cité des engrenages, its rooms
import outremonde_ciel  # Le Ciel des épaves, its rooms
import outremonde_galeries  # Les Galeries de poussière, their rooms
import outremonde_archipel  # L'Archipel des lunes, its rooms
import outremonde_nuages_boss  # 2.240: the bosses of the Mer de nuages, their arenas (SALLES)
import outremonde_nuages_faune  # 1er janvier : la faune du ciel de la Mer de nuages (douze créatures, les rares plus présentes)
import outremonde_nuages_astres  # 1er janvier : mini-planètes, ancres de grappin et ponts renversés de la Mer de nuages
import outremonde_secrets  # 2.243: the nooks a form alone reaches, in every room
import outremonde_mecaniques  # 2.244: the mechanisms of the regions of their own module, beside their rooms' own
import outremonde_durcir  # chantier « plus dur » : le platforming des salles ordinaires, plus exigeant
import outremonde_grilles  # grand monde, 800 rooms a region: the grids of the new bands
import outremonde_armures_plans  # 2.244: the plans of the regions' armours and their materials

options, proofs = sys.argv[1:], None  # proofs: where the types' declarations go
if "--preuves" in options:
    i = options.index("--preuves")
    if i + 1 == len(options) or options[i + 1].startswith("--"):
        sys.exit("--preuves needs the file to write. Nothing was written.")
    proofs = options[i + 1]
    del options[i:i + 2]
ouvrir = set()  # 2.239: --ouvrir sables / forge, a region tried before its release
while "--ouvrir" in options:
    i = options.index("--ouvrir")
    if i + 1 == len(options) or options[i + 1] not in ("sables", "forge", "conduits", "lacs", "cite", "jardins", "galeries", "archipel", "ciel", "cristal", "coeur") or "--freeze" in options:
        sys.exit("--ouvrir needs sables, forge, conduits, lacs, cite, jardins, galeries, archipel, ciel, cristal or coeur, and never goes with --freeze. Nothing was written.")
    ouvrir.add(options[i + 1])
    del options[i:i + 2]
unknown = sorted(set(options) - {"--freeze", "--accept-lost"})
if unknown:
    sys.exit("unknown option: %s (only --freeze, --accept-lost, --preuves <file> and --ouvrir <région>). Nothing was written." % " ".join(unknown))

random.seed(2191)

CW, CH = 72, 40  # a cell in tiles, its left wall and ceiling (2 tiles) included
GRID = [
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",  # 2.235 : la Mer de nuages (NUAGES), son propre fichier
    "...RRRbbRRaaRRRccRRBB..",  # 2.237 : la bergerie (B), l'arène du Berger des lunes, au bout de la Mer de nuages
    "...RRRRRRRRRRRRccRRR...",
    "..RRddRReeeRRRRffRRRR..",  # 2.239 : la Mer de nuages agrandie (quatre rangs, 56 salles : NUAGES_NEUVES)
    "..RRddRRRRRgggRffRRRR..",
    "..RRRRhhRRRRRRiiRRRjR..",
    "..RRRRhhRRkkkkiiRRRjR..",
]
# The grid of each release, in order, never edited afterwards: the saves name its rooms and what they hold.
DELIVERED = [[
    "...RRSSRR...",
    "..RRRRRRRR..",
    ".RRRRRRRRRR.",
    "RRRRRRRRRRRR",
    ".RRRRRRRRRRR",
    "..RRRRRRRRR.",
    "....RRAAR...",
], [  # 2.200.0 : 242 salles
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
], [  # 2.201.0 : 276 salles
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
], [  # 2.202.0 : 310 salles
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
], [  # 2.204.0 : 339 salles
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
], [  # 2.205.0 (1/3) : 388 salles
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
], [  # 2.205.0 (2/3) : 437 salles
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
], [  # 2.205.0 (3/3) : 483 salles
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
], [  # 2.206.0 : 535 salles
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
], [  # 2.207.0 : 582 salles
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
], [
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
], [  # 2.210.0 : 797 salles, neuf rangs de plus aux profondeurs
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
], [  # 2.211.0 : 845 salles, trois rangs de plus et cinq boss aux Racines
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
], [  # 2.232.0 : 894 salles, trois rangs de plus et cinq seigneurs aux Racines
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
], [  # 2.235.0 : 933 salles, la Mer de nuages (trois rangs, un troisième fichier)
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",
    "...RRRbbRRaaRRRccRR....",
    "...RRRRRRRRRRRRccRRR...",
], [
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",  # 2.235 : la Mer de nuages (NUAGES), son propre fichier
    "...RRRbbRRaaRRRccRRBB..",  # 2.237 : la bergerie (B), l'arène du Berger des lunes, au bout de la Mer de nuages
    "...RRRRRRRRRRRRccRRR...",
], [  # 2.239.0 : 990 salles, la Mer de nuages agrandie (quatre rangs de plus), la bergerie
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",
    "...RRRbbRRaaRRRccRRBB..",
    "...RRRRRRRRRRRRccRRR...",
    "..RRddRReeeRRRRffRRRR..",
    "..RRddRRRRRgggRffRRRR..",
    "..RRRRhhRRRRRRiiRRRjR..",
    "..RRRRhhRRkkkkiiRRRjR..",
], [  # 2.240.0 : 1 150 salles, les Sables creux, la Forge noyée, les Conduits et les Lacs du dessous ouverts
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",
    "...RRRbbRRaaRRRccRRBB..",
    "...RRRRRRRRRRRRccRRR...",
    "..RRddRReeeRRRRffRRRR..",
    "..RRddRRRRRgggRffRRRR..",
    "..RRRRhhRRRRRRiiRRRjR..",
    "..RRRRhhRRkkkkiiRRRjR..",
    ".......RssRR...........",
    ".......RssR.RRRRvv.....",
    "......RwRRuuRRRRRxx....",
    "......RwR.uuRyyRRxx....",
    ".......RRRRQQRRR.......",
    "......RaaRbbbRccR......",
    ".....ddR.gg.R.cchhR....",
    ".....ddRiiiRjj.Rhh.....",
    ".....kkRllR.mR.nnR.....",
    "....RkkRll.Rm.Rnn..R...",
    "....qqqRooRrrrR.sssRFF.",
    ".....RaaRRbbRRccR......",
    ".....dRe..RRffRgR......",
    ".....dRe.RhhRR.gR......",
    "......RRiiR.RjjR.......",
    "......RkRRllRRV........",
    "......RkR...RR.........",
    "......RaaRbbRccR.......",
    ".....eeRff.R.cc.dd.....",
    ".....eeRggRRR..RddR....",
    "....RkkRggRhhR.RmmR....",
    ".....kkR...hhR.RmmR....",
    "....ppR.nnRR.qqR.RLL...",
], [  # 2.241.0 : 1 153 salles, trois abysses sous les Lacs du dessous (r-3_81, r2_79, r3_80)
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",
    "...RRRbbRRaaRRRccRRBB..",
    "...RRRRRRRRRRRRccRRR...",
    "..RRddRReeeRRRRffRRRR..",
    "..RRddRRRRRgggRffRRRR..",
    "..RRRRhhRRRRRRiiRRRjR..",
    "..RRRRhhRRkkkkiiRRRjR..",
    ".......RssRR...........",
    ".......RssR.RRRRvv.....",
    "......RwRRuuRRRRRxx....",
    "......RwR.uuRyyRRxx....",
    ".......RRRRQQRRR.......",
    "......RaaRbbbRccR......",
    ".....ddR.gg.R.cchhR....",
    ".....ddRiiiRjj.Rhh.....",
    ".....kkRllR.mR.nnR.....",
    "....RkkRll.Rm.Rnn..R...",
    "....qqqRooRrrrR.sssRFF.",
    ".....RaaRRbbRRccR......",
    ".....dRe..RRffRgR......",
    ".....dRe.RhhRR.gR......",
    "......RRiiR.RjjR.......",
    "......RkRRllRRV........",
    "......RkR...RR.........",
    "......RaaRbbRccR.......",
    ".....eeRff.R.cc.dd.....",
    ".....eeRggRRRttRddR....",
    "....RkkRggRhhRuRmmR....",
    ".....kkRssshhRuRmmR....",
    "....ppR.nnRR.qqR.RLL...",
], [  # 2.243.0 : les Lacs du dessous à 866 salles (une bande sous leur grille, deux fichiers de plus : lacs_2, lacs_3)
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",
    "...RRRbbRRaaRRRccRRBB..",
    "...RRRRRRRRRRRRccRRR...",
    "..RRddRReeeRRRRffRRRR..",
    "..RRddRRRRRgggRffRRRR..",
    "..RRRRhhRRRRRRiiRRRjR..",
    "..RRRRhhRRkkkkiiRRRjR..",
    ".......RssRR...........",
    ".......RssR.RRRRvv.....",
    "......RwRRuuRRRRRxx....",
    "......RwR.uuRyyRRxx....",
    ".......RRRRQQRRR.......",
    "......RaaRbbbRccR......",
    ".....ddR.gg.R.cchhR....",
    ".....ddRiiiRjj.Rhh.....",
    ".....kkRllR.mR.nnR.....",
    "....RkkRll.Rm.Rnn..R...",
    "....qqqRooRrrrR.sssRFF.",
    ".....RaaRRbbRRccR......",
    ".....dRe..RRffRgR......",
    ".....dRe.RhhRR.gR......",
    "......RRiiR.RjjR.......",
    "......RkRRllRRV........",
    "......RkR...RR.........",
    "......RaaRbbRccR.......",
    ".....eeRff.R.cc.dd.....",
    ".....eeRggRRRttRddR....",
    "....RkkRggRhhRuRmmR....",
    ".....kkRssshhRuRmmR....",
    "....ppR.nnRR.qqR.RLL...",
    "..hRR.Rcc.RRRccR.RR....",
    "..hRR.R.Rz..Raa.R.R....",
    "..h.RRRbbz.hRR.RgRRR...",
    "...RRRRRRRRhRbhRgvvRR..",
    "..RR.RRRpRpRRbhRgR.RR..",
    "..RRRRRRpRpRRbRRR.RRR..",
    "..sRRRRRRRR..RRl.RRjj..",
    "..sRRyy...RRR.wlRRdd...",
    "..sxxRqll.RR.Rw.RRR....",
    "..RddRq.RR.RRRR.gRRR...",
    "...RRR.ssRRrrttRgRffR..",
    "..RkkkRssRffRRR.g.RRR..",
    "..R.RRggqmmRRRRRRRRR...",
    "..RRRRggqgggRR.RRRRRR..",
    "..llnnRRR.rrRRRffvbbR..",
    "...ggRReeRwwR.RRRvR.R..",
    "...ggR.eeRR.RuuRRvllR..",
    "..RRR.RRRRR.RR.RRooRR..",
    "..RRRRR.RffRccc..RzzR..",
    "..RR.RRRRRRR.ReeRRRRR..",
    "..bRR..xxmmRddeeRReRR..",
    "..bRRRRRRmmzRR.RRReww..",
    "..RffRRvvv.zRR.RRhhRR..",
    "..RRR.R.nnRRRyyRRhhRR..",
    "...RRRddR..Rbbddee.....",
    "..R.R.ddRRR..RRRjjR....",
    "..RjjRR.RRRRRlllRR.R...",
    "..RccR.R.RRiiRRRRRRRi..",
    "..RRRaRR.R.iiRnnvvRRi..",
    "..zzzacc..RxRccRRkkRR..",
    "..RR.acc.RRx.ccR.RRRR..",
    "..RttxxRRRlR.RRRRRrRR..",
    "..RttjjooRlooRRRRRrxx..",
    "..uuRzzzzR.ooRR.RR.R...",
    "..uuRRRttRR.RRRRRRRRR..",
    "..R.RR..fRRRRR.RR.ppR..",
    "..RRR..RfRRRR.RqqaaRR..",
    "..RRR.RRRRR.R.RRRRzzz..",
    "..RRRe.ffllnn.RffRRRR..",
    "..RRReRffRRRRRRrruunn..",
    "..R.kkddRRnnnRvvbbbRt..",
    "..ppRRR.RR..RRvvRRRRt..",
    "..RRRRR.RRRRR.R.RR.RR..",
    "..nnRlj.cRRyRffRRhRR...",
    "..R.RljRcRRyuuRRRhR....",
    "....RuuuRRRyRRccR.RRb..",
    "...whhhRR.R.R..zRffRb..",
    "..RwRRRRRReeR..zRRR.R..",
    "....xxR..RRRRRRRRkkR...",
    "..RRRRRRRnRRkkRRRkkRR..",
    "..RRRRRRRnRReRRkRRR....",
    "..RooRR...RReRRk.llRR..",
    "...R...R.R.RRaaRRRdRR..",
    "..RRR..RRRR.RnqqqRd.n..",
    "..Rjj.RRR.zRRnRRRRrrn..",
    "...RRRR.RRz.R.RR.RRR...",
    "..y.RRmmR.zR..dxRRRR...",
    "..yR..R..RR.eRdxR.RRR..",
    "..RRR.RRRyRReRiRRR.RR..",
    "..R.xRR.RyRRlliRRR.RR..",
    "..RRxRRRRRRRssiyR.d.R..",
    "..RRRRRmmRR.ffRyRRd.R..",
    "..RyyR.Rd.RRffRRRRRuu..",
    "..Ryy..RdRggRww.ww.RR..",
    "....kkqqRqqRRwwRRaaRR..",
    ".....RRRRRR.iiiiRaaRR..",
], [  # 2.244.0 : les Nuages à 1 013 salles (une suite sous le monde, rattachée à leur région par une couture lointaine)
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",
    "...RRRbbRRaaRRRccRRBB..",
    "...RRRRRRRRRRRRccRRR...",
    "..RRddRReeeRRRRffRRRR..",
    "..RRddRRRRRgggRffRRRR..",
    "..RRRRhhRRRRRRiiRRRjR..",
    "..RRRRhhRRkkkkiiRRRjR..",
    ".......RssRR...........",
    ".......RssR.RRRRvv.....",
    "......RwRRuuRRRRRxx....",
    "......RwR.uuRyyRRxx....",
    ".......RRRRQQRRR.......",
    "......RaaRbbbRccR......",
    ".....ddR.gg.R.cchhR....",
    ".....ddRiiiRjj.Rhh.....",
    ".....kkRllR.mR.nnR.....",
    "....RkkRll.Rm.Rnn..R...",
    "....qqqRooRrrrR.sssRFF.",
    ".....RaaRRbbRRccR......",
    ".....dRe..RRffRgR......",
    ".....dRe.RhhRR.gR......",
    "......RRiiR.RjjR.......",
    "......RkRRllRRV........",
    "......RkR...RR.........",
    "......RaaRbbRccR.......",
    ".....eeRff.R.cc.dd.....",
    ".....eeRggRRRttRddR....",
    "....RkkRggRhhRuRmmR....",
    ".....kkRssshhRuRmmR....",
    "....ppR.nnRR.qqR.RLL...",
    "..hRR.Rcc.RRRccR.RR....",
    "..hRR.R.Rz..Raa.R.R....",
    "..h.RRRbbz.hRR.RgRRR...",
    "...RRRRRRRRhRbhRgvvRR..",
    "..RR.RRRpRpRRbhRgR.RR..",
    "..RRRRRRpRpRRbRRR.RRR..",
    "..sRRRRRRRR..RRl.RRjj..",
    "..sRRyy...RRR.wlRRdd...",
    "..sxxRqll.RR.Rw.RRR....",
    "..RddRq.RR.RRRR.gRRR...",
    "...RRR.ssRRrrttRgRffR..",
    "..RkkkRssRffRRR.g.RRR..",
    "..R.RRggqmmRRRRRRRRR...",
    "..RRRRggqgggRR.RRRRRR..",
    "..llnnRRR.rrRRRffvbbR..",
    "...ggRReeRwwR.RRRvR.R..",
    "...ggR.eeRR.RuuRRvllR..",
    "..RRR.RRRRR.RR.RRooRR..",
    "..RRRRR.RffRccc..RzzR..",
    "..RR.RRRRRRR.ReeRRRRR..",
    "..bRR..xxmmRddeeRReRR..",
    "..bRRRRRRmmzRR.RRReww..",
    "..RffRRvvv.zRR.RRhhRR..",
    "..RRR.R.nnRRRyyRRhhRR..",
    "...RRRddR..Rbbddee.....",
    "..R.R.ddRRR..RRRjjR....",
    "..RjjRR.RRRRRlllRR.R...",
    "..RccR.R.RRiiRRRRRRRi..",
    "..RRRaRR.R.iiRnnvvRRi..",
    "..zzzacc..RxRccRRkkRR..",
    "..RR.acc.RRx.ccR.RRRR..",
    "..RttxxRRRlR.RRRRRrRR..",
    "..RttjjooRlooRRRRRrxx..",
    "..uuRzzzzR.ooRR.RR.R...",
    "..uuRRRttRR.RRRRRRRRR..",
    "..R.RR..fRRRRR.RR.ppR..",
    "..RRR..RfRRRR.RqqaaRR..",
    "..RRR.RRRRR.R.RRRRzzz..",
    "..RRRe.ffllnn.RffRRRR..",
    "..RRReRffRRRRRRrruunn..",
    "..R.kkddRRnnnRvvbbbRt..",
    "..ppRRR.RR..RRvvRRRRt..",
    "..RRRRR.RRRRR.R.RR.RR..",
    "..nnRlj.cRRyRffRRhRR...",
    "..R.RljRcRRyuuRRRhR....",
    "....RuuuRRRyRRccR.RRb..",
    "...whhhRR.R.R..zRffRb..",
    "..RwRRRRRReeR..zRRR.R..",
    "....xxR..RRRRRRRRkkR...",
    "..RRRRRRRnRRkkRRRkkRR..",
    "..RRRRRRRnRReRRkRRR....",
    "..RooRR...RReRRk.llRR..",
    "...R...R.R.RRaaRRRdRR..",
    "..RRR..RRRR.RnqqqRd.n..",
    "..Rjj.RRR.zRRnRRRRrrn..",
    "...RRRR.RRz.R.RR.RRR...",
    "..y.RRmmR.zR..dxRRRR...",
    "..yR..R..RR.eRdxR.RRR..",
    "..RRR.RRRyRReRiRRR.RR..",
    "..R.xRR.RyRRlliRRR.RR..",
    "..RRxRRRRRRRssiyR.d.R..",
    "..RRRRRmmRR.ffRyRRd.R..",
    "..RyyR.Rd.RRffRRRRRuu..",
    "..Ryy..RdRggRww.ww.RR..",
    "....kkqqRqqRRwwRRaaRR..",
    ".....RRRRRR.iiiiRaaRR..",
    ".......................",
    ".....RRRRRRRRRzzmRRRR..",
    "..R..RRRRqqRqmoom.RRR..",
    "..uu.RR.Rdvvqm.RRR.RR..",
    "..RRRRwRRdRRRzzzRmmR...",
    "..cc.RweeeeRRRRR.ooog..",
    "..cciR.RRR.RRR..RRRfg..",
    "..RRi.ssRRzzR.RRRRRfR..",
    "...RR.RoooR.RRvvRRhww..",
    "..RR..yRRhh.R.RR.lhRR..",
    "..RyRRy.kk..RRttRlRRR..",
    "..RyRReekkRRRRttRReRr..",
    "..RRqRRRRRRRRR.ooReRr..",
    "..RRqRRR..wRwRRRRReRR..",
    "..mmRRRRRRwRwRRRjRRRR..",
    "..mmRRRRRR...R.RjsrRR..",
    "..RR.RRRRRbbRR.RRsrRR..",
    "...R..iRRRRRduuuu.rR...",
    "..uRhRiRRRRRdRRRRRRtR..",
    "..uRh.RRRxRRRRmmmmRtR..",
    "..aaa.RRRxRRrRjjRRppp..",
    "..RRR.RRRR.Rr.RRRRRR...",
    "..RRRbbhhR.R.RR.RRR.R..",
    "..RR.ee.RRR.R.R.RRRRR..",
    "..RffRRcc.R.RRRRRR.RR..",
    "..RR.RRRRRRR.RRR.RR.R..",
    "..RkkRRRR.RR.RRRRkkdd..",
    "...tRR..RnRttRR.Rkkdd..",
    "..lt.RRmmn.RdR.RmmRpp..",
    "..lR.rrRaa.RdRRRmmRR...",
    "..lcR.RiiRzzRRss.RRkR..",
    "..RcRRRiiRR.R.RRR.RkR..",
    "..iR.RRRRmmqqqR.RRRk...",
    "..iRRRttpmmRuuR.R.mmp..",
    "...RRReepRRRhheeeRR.p..",
    "..kkRnRRR.RuuuuRRRR.p..",
    "..RzenR.vvR.R.RmmR.hh..",
    "..Rze.RRvv.RttttRRRtR..",
    "..RzeRRRRRuRRR.R.RRtv..",
    "..RRRRRRRRuRRyR.RmmRv..",
    "..RR..RRwwwwRyRRRRRRv..",
    "..R.RRwrRRRRRyRR.RRRR..",
    "...RjjwrRRRRtxR.RRR....",
    "..RffRwR.RRhtxRzzRRRR..",
    "..Rg..RRRxlhRRRRRRRRR..",
    "..RgRRRRRxlR.RRRRRRoo..",
    "..RgR.RRrrrr.RRR.RqqR..",
    "..iiiffRRRRRyRRRRRR.R..",
    "..ssRffR.RRRyRddRRhhR..",
    "..RRRRkkRR..roRRRRRRc..",
    "..RRRRkk.RRRroRRR..Rc..",
    "..eeRRR.RRpRRccc.R.Rc..",
    "..eexx.RR.pRRRR.RRttR..",
    "...Rxx.RRRssRRRRlllla..",
    "..R.RRnnnnxRllRRrrR.a..",
    "..RRRRRRRRxR..ssrrdda..",
    "...ssRRhRRwR..RRRRdd...",
    "...R..RhRfwRR.kkRRRR...",
    "..RRRR.ggfwRRjjRRbbRR..",
    "...RRRssRRRRyy.R.R.RR..",
    "..jj.RRRRRRnnkkqRRR.R..",
    "..RtnzRR.R.lllRqnnRjj..",
    "...tnz.RRRRR.hwwddRRR..",
    "..R..RdRR.RRRhwwRRR.R..",
    "..RRbbdRll.RRR.RRRR.R..",
    "..RRRRdRRRRRR..R.RaRR..",
    "..RR.xRRRR.RRRRRkkaRf..",
    "...RRxRh.rrR.R.RRRRRf..",
    "..R.RRRh.RR.RR.RRkRRw..",
    "..ffRRR.rR.RRRRRRk.Rw..",
    "..buu.RRr.R.RRRRll.Rw..",
    "..bRR.RRRRRRRR.RR.ttR..",
    "..R.R..R.RRRRRRR.RttR..",
], [  # 2.245.0 : les Sables creux à 815 salles (une suite sous le monde, rattachée à leur région par une couture lointaine)
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",
    "...RRRbbRRaaRRRccRRBB..",
    "...RRRRRRRRRRRRccRRR...",
    "..RRddRReeeRRRRffRRRR..",
    "..RRddRRRRRgggRffRRRR..",
    "..RRRRhhRRRRRRiiRRRjR..",
    "..RRRRhhRRkkkkiiRRRjR..",
    ".......RssRR...........",
    ".......RssR.RRRRvv.....",
    "......RwRRuuRRRRRxx....",
    "......RwR.uuRyyRRxx....",
    ".......RRRRQQRRR.......",
    "......RaaRbbbRccR......",
    ".....ddR.gg.R.cchhR....",
    ".....ddRiiiRjj.Rhh.....",
    ".....kkRllR.mR.nnR.....",
    "....RkkRll.Rm.Rnn..R...",
    "....qqqRooRrrrR.sssRFF.",
    ".....RaaRRbbRRccR......",
    ".....dRe..RRffRgR......",
    ".....dRe.RhhRR.gR......",
    "......RRiiR.RjjR.......",
    "......RkRRllRRV........",
    "......RkR...RR.........",
    "......RaaRbbRccR.......",
    ".....eeRff.R.cc.dd.....",
    ".....eeRggRRRttRddR....",
    "....RkkRggRhhRuRmmR....",
    ".....kkRssshhRuRmmR....",
    "....ppR.nnRR.qqR.RLL...",
    "..hRR.Rcc.RRRccR.RR....",
    "..hRR.R.Rz..Raa.R.R....",
    "..h.RRRbbz.hRR.RgRRR...",
    "...RRRRRRRRhRbhRgvvRR..",
    "..RR.RRRpRpRRbhRgR.RR..",
    "..RRRRRRpRpRRbRRR.RRR..",
    "..sRRRRRRRR..RRl.RRjj..",
    "..sRRyy...RRR.wlRRdd...",
    "..sxxRqll.RR.Rw.RRR....",
    "..RddRq.RR.RRRR.gRRR...",
    "...RRR.ssRRrrttRgRffR..",
    "..RkkkRssRffRRR.g.RRR..",
    "..R.RRggqmmRRRRRRRRR...",
    "..RRRRggqgggRR.RRRRRR..",
    "..llnnRRR.rrRRRffvbbR..",
    "...ggRReeRwwR.RRRvR.R..",
    "...ggR.eeRR.RuuRRvllR..",
    "..RRR.RRRRR.RR.RRooRR..",
    "..RRRRR.RffRccc..RzzR..",
    "..RR.RRRRRRR.ReeRRRRR..",
    "..bRR..xxmmRddeeRReRR..",
    "..bRRRRRRmmzRR.RRReww..",
    "..RffRRvvv.zRR.RRhhRR..",
    "..RRR.R.nnRRRyyRRhhRR..",
    "...RRRddR..Rbbddee.....",
    "..R.R.ddRRR..RRRjjR....",
    "..RjjRR.RRRRRlllRR.R...",
    "..RccR.R.RRiiRRRRRRRi..",
    "..RRRaRR.R.iiRnnvvRRi..",
    "..zzzacc..RxRccRRkkRR..",
    "..RR.acc.RRx.ccR.RRRR..",
    "..RttxxRRRlR.RRRRRrRR..",
    "..RttjjooRlooRRRRRrxx..",
    "..uuRzzzzR.ooRR.RR.R...",
    "..uuRRRttRR.RRRRRRRRR..",
    "..R.RR..fRRRRR.RR.ppR..",
    "..RRR..RfRRRR.RqqaaRR..",
    "..RRR.RRRRR.R.RRRRzzz..",
    "..RRRe.ffllnn.RffRRRR..",
    "..RRReRffRRRRRRrruunn..",
    "..R.kkddRRnnnRvvbbbRt..",
    "..ppRRR.RR..RRvvRRRRt..",
    "..RRRRR.RRRRR.R.RR.RR..",
    "..nnRlj.cRRyRffRRhRR...",
    "..R.RljRcRRyuuRRRhR....",
    "....RuuuRRRyRRccR.RRb..",
    "...whhhRR.R.R..zRffRb..",
    "..RwRRRRRReeR..zRRR.R..",
    "....xxR..RRRRRRRRkkR...",
    "..RRRRRRRnRRkkRRRkkRR..",
    "..RRRRRRRnRReRRkRRR....",
    "..RooRR...RReRRk.llRR..",
    "...R...R.R.RRaaRRRdRR..",
    "..RRR..RRRR.RnqqqRd.n..",
    "..Rjj.RRR.zRRnRRRRrrn..",
    "...RRRR.RRz.R.RR.RRR...",
    "..y.RRmmR.zR..dxRRRR...",
    "..yR..R..RR.eRdxR.RRR..",
    "..RRR.RRRyRReRiRRR.RR..",
    "..R.xRR.RyRRlliRRR.RR..",
    "..RRxRRRRRRRssiyR.d.R..",
    "..RRRRRmmRR.ffRyRRd.R..",
    "..RyyR.Rd.RRffRRRRRuu..",
    "..Ryy..RdRggRww.ww.RR..",
    "....kkqqRqqRRwwRRaaRR..",
    ".....RRRRRR.iiiiRaaRR..",
    ".......................",
    ".....RRRRRRRRRzzmRRRR..",
    "..R..RRRRqqRqmoom.RRR..",
    "..uu.RR.Rdvvqm.RRR.RR..",
    "..RRRRwRRdRRRzzzRmmR...",
    "..cc.RweeeeRRRRR.ooog..",
    "..cciR.RRR.RRR..RRRfg..",
    "..RRi.ssRRzzR.RRRRRfR..",
    "...RR.RoooR.RRvvRRhww..",
    "..RR..yRRhh.R.RR.lhRR..",
    "..RyRRy.kk..RRttRlRRR..",
    "..RyRReekkRRRRttRReRr..",
    "..RRqRRRRRRRRR.ooReRr..",
    "..RRqRRR..wRwRRRRReRR..",
    "..mmRRRRRRwRwRRRjRRRR..",
    "..mmRRRRRR...R.RjsrRR..",
    "..RR.RRRRRbbRR.RRsrRR..",
    "...R..iRRRRRduuuu.rR...",
    "..uRhRiRRRRRdRRRRRRtR..",
    "..uRh.RRRxRRRRmmmmRtR..",
    "..aaa.RRRxRRrRjjRRppp..",
    "..RRR.RRRR.Rr.RRRRRR...",
    "..RRRbbhhR.R.RR.RRR.R..",
    "..RR.ee.RRR.R.R.RRRRR..",
    "..RffRRcc.R.RRRRRR.RR..",
    "..RR.RRRRRRR.RRR.RR.R..",
    "..RkkRRRR.RR.RRRRkkdd..",
    "...tRR..RnRttRR.Rkkdd..",
    "..lt.RRmmn.RdR.RmmRpp..",
    "..lR.rrRaa.RdRRRmmRR...",
    "..lcR.RiiRzzRRss.RRkR..",
    "..RcRRRiiRR.R.RRR.RkR..",
    "..iR.RRRRmmqqqR.RRRk...",
    "..iRRRttpmmRuuR.R.mmp..",
    "...RRReepRRRhheeeRR.p..",
    "..kkRnRRR.RuuuuRRRR.p..",
    "..RzenR.vvR.R.RmmR.hh..",
    "..Rze.RRvv.RttttRRRtR..",
    "..RzeRRRRRuRRR.R.RRtv..",
    "..RRRRRRRRuRRyR.RmmRv..",
    "..RR..RRwwwwRyRRRRRRv..",
    "..R.RRwrRRRRRyRR.RRRR..",
    "...RjjwrRRRRtxR.RRR....",
    "..RffRwR.RRhtxRzzRRRR..",
    "..Rg..RRRxlhRRRRRRRRR..",
    "..RgRRRRRxlR.RRRRRRoo..",
    "..RgR.RRrrrr.RRR.RqqR..",
    "..iiiffRRRRRyRRRRRR.R..",
    "..ssRffR.RRRyRddRRhhR..",
    "..RRRRkkRR..roRRRRRRc..",
    "..RRRRkk.RRRroRRR..Rc..",
    "..eeRRR.RRpRRccc.R.Rc..",
    "..eexx.RR.pRRRR.RRttR..",
    "...Rxx.RRRssRRRRlllla..",
    "..R.RRnnnnxRllRRrrR.a..",
    "..RRRRRRRRxR..ssrrdda..",
    "...ssRRhRRwR..RRRRdd...",
    "...R..RhRfwRR.kkRRRR...",
    "..RRRR.ggfwRRjjRRbbRR..",
    "...RRRssRRRRyy.R.R.RR..",
    "..jj.RRRRRRnnkkqRRR.R..",
    "..RtnzRR.R.lllRqnnRjj..",
    "...tnz.RRRRR.hwwddRRR..",
    "..R..RdRR.RRRhwwRRR.R..",
    "..RRbbdRll.RRR.RRRR.R..",
    "..RRRRdRRRRRR..R.RaRR..",
    "..RR.xRRRR.RRRRRkkaRf..",
    "...RRxRh.rrR.R.RRRRRf..",
    "..R.RRRh.RR.RR.RRkRRw..",
    "..ffRRR.rR.RRRRRRk.Rw..",
    "..buu.RRr.R.RRRRll.Rw..",
    "..bRR.RRRRRRRR.RR.ttR..",
    "..R.R..R.RRRRRRR.RttR..",
    ".......................",
    "..ssR...RllRRRRuuuu.R..",
    "..ssRRRuullRuuRpRRRRR..",
    "..iiRn.RRRR.uuRplllRR..",
    "....Rn..R.RR..RRffRfb..",
    "..RRRRRR.RR.llRRffRfb..",
    "..RR.RRR...R.RRR.R.fR..",
    "..R.RRR.mmRRRRRRR.RRR..",
    "..RwwRR...RRo.RRbb.Rn..",
    "..RRRRppiRmmoRRRbbRRn..",
    "..RRqRkRiRRRRRRRRR..n..",
    "..RRqRk.R.R.RRRcc.RRR..",
    "..RRRRR.RRR.R..RRRR.R..",
    "...RRffRRR.vvRRrRrrrR..",
    "...ooR..eecccRRr..vvR..",
    "...RRRssee.fR.RpppRii..",
    "..RllR.nnnRfjjRRdRwww..",
    "..RRRR.RRvvccRR.dRRRR..",
    "..RRgggRRvvRRR.adffRR..",
    "..dRRRRzzRRRRRRa.RsRw..",
    "..dRRRR.R.RllRRRRRsRw..",
    "...RR.RaaaallRbttRRRw..",
    "..RRRRRR..RRRgbRRRdRb..",
    "....R.R.RffffgRR.bdRb..",
    "....RsssRRiiRRRRRbRRR..",
    "..Rnnzzzz.qqqRRuRnnRR..",
    "..RR.RRRRRRRRR.ueRvvR..",
    "..aR.R.ppRa.RR.ueRvvR..",
    "..aR.zzR..aRRcxxeRRRR..",
    "..ggRRoRve.RRc.RRoRRR..",
    "..sseRo.veRii.R.RoR.R..",
    "..RRe.R.RR.RRmmppppRR..",
    "..R.e.RRRR.RRRvvccqqR..",
    "..kddxRRjjRRRRRRR.RRR..",
    "..kRRxRRRRR.vvvRnRppp..",
    "..Rtt.ddRRRRRmmRn.RoR..",
    "...pmRddaaaaRwessRRoR..",
    "...pmrrRRReeewessRR.R..",
    "..RR.RRRnRRRRRvRRRzRR..",
    "..R.uu.RnzzRRRvRRRzRR..",
    "...RR..RRRRRRRvRRRRRR..",
    "..RRyyyRkRR.RggRccRRR..",
    "..hhoo.Rkeecc..RccoRR..",
    ".....RRR.eeRRRRbbboRR..",
    "..dddR...t.RttRRRRoRR..",
    "..R.llRRRtRRRRRRRRRR...",
    "..bb.R.RRkkkRnnvRppRR..",
    "..RRRRRRRRRRtR.vRppRR..",
    "..RRR.RRkk.Rt.RrrRRR...",
    "..RRRRR..RRRRRRRRdd....",
    "..R.RR.vRRRR.RRR.R.R...",
    "..RRRRRvRRRRRoooRRsR...",
    "..RRRR.RRRpppRRRR.sRR..",
    "..RRR..ccRRRRRRuu.sR...",
    "..RRR.fffRRrrR.uuRRRR..",
    "..R.RRRRRRRRRR.pcc.eR..",
    "...RRR.ReeeRRkmpccReR..",
    "..RRRgiiRRRRRkmRRRRtt..",
    "..RR.gRRRggRRee.RRiii..",
    "..RRRRRRRRRR.kRRqqRR...",
    "..jj.RRRR.jR.kRRRRRRR..",
    "..RRRRRRRRjR.kRRRq.RR..",
    "...R.R.RiiRnnqqRRqRRR..",
], [  # 2.246.0 : la Forge noyée à 809 salles (une suite sous le monde, rattachée à sa région par une couture lointaine)
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",
    "...RRRbbRRaaRRRccRRBB..",
    "...RRRRRRRRRRRRccRRR...",
    "..RRddRReeeRRRRffRRRR..",
    "..RRddRRRRRgggRffRRRR..",
    "..RRRRhhRRRRRRiiRRRjR..",
    "..RRRRhhRRkkkkiiRRRjR..",
    ".......RssRR...........",
    ".......RssR.RRRRvv.....",
    "......RwRRuuRRRRRxx....",
    "......RwR.uuRyyRRxx....",
    ".......RRRRQQRRR.......",
    "......RaaRbbbRccR......",
    ".....ddR.gg.R.cchhR....",
    ".....ddRiiiRjj.Rhh.....",
    ".....kkRllR.mR.nnR.....",
    "....RkkRll.Rm.Rnn..R...",
    "....qqqRooRrrrR.sssRFF.",
    ".....RaaRRbbRRccR......",
    ".....dRe..RRffRgR......",
    ".....dRe.RhhRR.gR......",
    "......RRiiR.RjjR.......",
    "......RkRRllRRV........",
    "......RkR...RR.........",
    "......RaaRbbRccR.......",
    ".....eeRff.R.cc.dd.....",
    ".....eeRggRRRttRddR....",
    "....RkkRggRhhRuRmmR....",
    ".....kkRssshhRuRmmR....",
    "....ppR.nnRR.qqR.RLL...",
    "..hRR.Rcc.RRRccR.RR....",
    "..hRR.R.Rz..Raa.R.R....",
    "..h.RRRbbz.hRR.RgRRR...",
    "...RRRRRRRRhRbhRgvvRR..",
    "..RR.RRRpRpRRbhRgR.RR..",
    "..RRRRRRpRpRRbRRR.RRR..",
    "..sRRRRRRRR..RRl.RRjj..",
    "..sRRyy...RRR.wlRRdd...",
    "..sxxRqll.RR.Rw.RRR....",
    "..RddRq.RR.RRRR.gRRR...",
    "...RRR.ssRRrrttRgRffR..",
    "..RkkkRssRffRRR.g.RRR..",
    "..R.RRggqmmRRRRRRRRR...",
    "..RRRRggqgggRR.RRRRRR..",
    "..llnnRRR.rrRRRffvbbR..",
    "...ggRReeRwwR.RRRvR.R..",
    "...ggR.eeRR.RuuRRvllR..",
    "..RRR.RRRRR.RR.RRooRR..",
    "..RRRRR.RffRccc..RzzR..",
    "..RR.RRRRRRR.ReeRRRRR..",
    "..bRR..xxmmRddeeRReRR..",
    "..bRRRRRRmmzRR.RRReww..",
    "..RffRRvvv.zRR.RRhhRR..",
    "..RRR.R.nnRRRyyRRhhRR..",
    "...RRRddR..Rbbddee.....",
    "..R.R.ddRRR..RRRjjR....",
    "..RjjRR.RRRRRlllRR.R...",
    "..RccR.R.RRiiRRRRRRRi..",
    "..RRRaRR.R.iiRnnvvRRi..",
    "..zzzacc..RxRccRRkkRR..",
    "..RR.acc.RRx.ccR.RRRR..",
    "..RttxxRRRlR.RRRRRrRR..",
    "..RttjjooRlooRRRRRrxx..",
    "..uuRzzzzR.ooRR.RR.R...",
    "..uuRRRttRR.RRRRRRRRR..",
    "..R.RR..fRRRRR.RR.ppR..",
    "..RRR..RfRRRR.RqqaaRR..",
    "..RRR.RRRRR.R.RRRRzzz..",
    "..RRRe.ffllnn.RffRRRR..",
    "..RRReRffRRRRRRrruunn..",
    "..R.kkddRRnnnRvvbbbRt..",
    "..ppRRR.RR..RRvvRRRRt..",
    "..RRRRR.RRRRR.R.RR.RR..",
    "..nnRlj.cRRyRffRRhRR...",
    "..R.RljRcRRyuuRRRhR....",
    "....RuuuRRRyRRccR.RRb..",
    "...whhhRR.R.R..zRffRb..",
    "..RwRRRRRReeR..zRRR.R..",
    "....xxR..RRRRRRRRkkR...",
    "..RRRRRRRnRRkkRRRkkRR..",
    "..RRRRRRRnRReRRkRRR....",
    "..RooRR...RReRRk.llRR..",
    "...R...R.R.RRaaRRRdRR..",
    "..RRR..RRRR.RnqqqRd.n..",
    "..Rjj.RRR.zRRnRRRRrrn..",
    "...RRRR.RRz.R.RR.RRR...",
    "..y.RRmmR.zR..dxRRRR...",
    "..yR..R..RR.eRdxR.RRR..",
    "..RRR.RRRyRReRiRRR.RR..",
    "..R.xRR.RyRRlliRRR.RR..",
    "..RRxRRRRRRRssiyR.d.R..",
    "..RRRRRmmRR.ffRyRRd.R..",
    "..RyyR.Rd.RRffRRRRRuu..",
    "..Ryy..RdRggRww.ww.RR..",
    "....kkqqRqqRRwwRRaaRR..",
    ".....RRRRRR.iiiiRaaRR..",
    ".......................",
    ".....RRRRRRRRRzzmRRRR..",
    "..R..RRRRqqRqmoom.RRR..",
    "..uu.RR.Rdvvqm.RRR.RR..",
    "..RRRRwRRdRRRzzzRmmR...",
    "..cc.RweeeeRRRRR.ooog..",
    "..cciR.RRR.RRR..RRRfg..",
    "..RRi.ssRRzzR.RRRRRfR..",
    "...RR.RoooR.RRvvRRhww..",
    "..RR..yRRhh.R.RR.lhRR..",
    "..RyRRy.kk..RRttRlRRR..",
    "..RyRReekkRRRRttRReRr..",
    "..RRqRRRRRRRRR.ooReRr..",
    "..RRqRRR..wRwRRRRReRR..",
    "..mmRRRRRRwRwRRRjRRRR..",
    "..mmRRRRRR...R.RjsrRR..",
    "..RR.RRRRRbbRR.RRsrRR..",
    "...R..iRRRRRduuuu.rR...",
    "..uRhRiRRRRRdRRRRRRtR..",
    "..uRh.RRRxRRRRmmmmRtR..",
    "..aaa.RRRxRRrRjjRRppp..",
    "..RRR.RRRR.Rr.RRRRRR...",
    "..RRRbbhhR.R.RR.RRR.R..",
    "..RR.ee.RRR.R.R.RRRRR..",
    "..RffRRcc.R.RRRRRR.RR..",
    "..RR.RRRRRRR.RRR.RR.R..",
    "..RkkRRRR.RR.RRRRkkdd..",
    "...tRR..RnRttRR.Rkkdd..",
    "..lt.RRmmn.RdR.RmmRpp..",
    "..lR.rrRaa.RdRRRmmRR...",
    "..lcR.RiiRzzRRss.RRkR..",
    "..RcRRRiiRR.R.RRR.RkR..",
    "..iR.RRRRmmqqqR.RRRk...",
    "..iRRRttpmmRuuR.R.mmp..",
    "...RRReepRRRhheeeRR.p..",
    "..kkRnRRR.RuuuuRRRR.p..",
    "..RzenR.vvR.R.RmmR.hh..",
    "..Rze.RRvv.RttttRRRtR..",
    "..RzeRRRRRuRRR.R.RRtv..",
    "..RRRRRRRRuRRyR.RmmRv..",
    "..RR..RRwwwwRyRRRRRRv..",
    "..R.RRwrRRRRRyRR.RRRR..",
    "...RjjwrRRRRtxR.RRR....",
    "..RffRwR.RRhtxRzzRRRR..",
    "..Rg..RRRxlhRRRRRRRRR..",
    "..RgRRRRRxlR.RRRRRRoo..",
    "..RgR.RRrrrr.RRR.RqqR..",
    "..iiiffRRRRRyRRRRRR.R..",
    "..ssRffR.RRRyRddRRhhR..",
    "..RRRRkkRR..roRRRRRRc..",
    "..RRRRkk.RRRroRRR..Rc..",
    "..eeRRR.RRpRRccc.R.Rc..",
    "..eexx.RR.pRRRR.RRttR..",
    "...Rxx.RRRssRRRRlllla..",
    "..R.RRnnnnxRllRRrrR.a..",
    "..RRRRRRRRxR..ssrrdda..",
    "...ssRRhRRwR..RRRRdd...",
    "...R..RhRfwRR.kkRRRR...",
    "..RRRR.ggfwRRjjRRbbRR..",
    "...RRRssRRRRyy.R.R.RR..",
    "..jj.RRRRRRnnkkqRRR.R..",
    "..RtnzRR.R.lllRqnnRjj..",
    "...tnz.RRRRR.hwwddRRR..",
    "..R..RdRR.RRRhwwRRR.R..",
    "..RRbbdRll.RRR.RRRR.R..",
    "..RRRRdRRRRRR..R.RaRR..",
    "..RR.xRRRR.RRRRRkkaRf..",
    "...RRxRh.rrR.R.RRRRRf..",
    "..R.RRRh.RR.RR.RRkRRw..",
    "..ffRRR.rR.RRRRRRk.Rw..",
    "..buu.RRr.R.RRRRll.Rw..",
    "..bRR.RRRRRRRR.RR.ttR..",
    "..R.R..R.RRRRRRR.RttR..",
    ".......................",
    "..ssR...RllRRRRuuuu.R..",
    "..ssRRRuullRuuRpRRRRR..",
    "..iiRn.RRRR.uuRplllRR..",
    "....Rn..R.RR..RRffRfb..",
    "..RRRRRR.RR.llRRffRfb..",
    "..RR.RRR...R.RRR.R.fR..",
    "..R.RRR.mmRRRRRRR.RRR..",
    "..RwwRR...RRo.RRbb.Rn..",
    "..RRRRppiRmmoRRRbbRRn..",
    "..RRqRkRiRRRRRRRRR..n..",
    "..RRqRk.R.R.RRRcc.RRR..",
    "..RRRRR.RRR.R..RRRR.R..",
    "...RRffRRR.vvRRrRrrrR..",
    "...ooR..eecccRRr..vvR..",
    "...RRRssee.fR.RpppRii..",
    "..RllR.nnnRfjjRRdRwww..",
    "..RRRR.RRvvccRR.dRRRR..",
    "..RRgggRRvvRRR.adffRR..",
    "..dRRRRzzRRRRRRa.RsRw..",
    "..dRRRR.R.RllRRRRRsRw..",
    "...RR.RaaaallRbttRRRw..",
    "..RRRRRR..RRRgbRRRdRb..",
    "....R.R.RffffgRR.bdRb..",
    "....RsssRRiiRRRRRbRRR..",
    "..Rnnzzzz.qqqRRuRnnRR..",
    "..RR.RRRRRRRRR.ueRvvR..",
    "..aR.R.ppRa.RR.ueRvvR..",
    "..aR.zzR..aRRcxxeRRRR..",
    "..ggRRoRve.RRc.RRoRRR..",
    "..sseRo.veRii.R.RoR.R..",
    "..RRe.R.RR.RRmmppppRR..",
    "..R.e.RRRR.RRRvvccqqR..",
    "..kddxRRjjRRRRRRR.RRR..",
    "..kRRxRRRRR.vvvRnRppp..",
    "..Rtt.ddRRRRRmmRn.RoR..",
    "...pmRddaaaaRwessRRoR..",
    "...pmrrRRReeewessRR.R..",
    "..RR.RRRnRRRRRvRRRzRR..",
    "..R.uu.RnzzRRRvRRRzRR..",
    "...RR..RRRRRRRvRRRRRR..",
    "..RRyyyRkRR.RggRccRRR..",
    "..hhoo.Rkeecc..RccoRR..",
    ".....RRR.eeRRRRbbboRR..",
    "..dddR...t.RttRRRRoRR..",
    "..R.llRRRtRRRRRRRRRR...",
    "..bb.R.RRkkkRnnvRppRR..",
    "..RRRRRRRRRRtR.vRppRR..",
    "..RRR.RRkk.Rt.RrrRRR...",
    "..RRRRR..RRRRRRRRdd....",
    "..R.RR.vRRRR.RRR.R.R...",
    "..RRRRRvRRRRRoooRRsR...",
    "..RRRR.RRRpppRRRR.sRR..",
    "..RRR..ccRRRRRRuu.sR...",
    "..RRR.fffRRrrR.uuRRRR..",
    "..R.RRRRRRRRRR.pcc.eR..",
    "...RRR.ReeeRRkmpccReR..",
    "..RRRgiiRRRRRkmRRRRtt..",
    "..RR.gRRRggRRee.RRiii..",
    "..RRRRRRRRRR.kRRqqRR...",
    "..jj.RRRR.jR.kRRRRRRR..",
    "..RRRRRRRRjR.kRRRq.RR..",
    "...R.R.RiiRnnqqRRqRRR..",
    ".......................",
    "..RxRRRfffRRuuuuvyRqq..",
    "..Rx.RnnReefRRRRvy.RR..",
    "..RRR.ppppRfRR.RRRccc..",
    "..RR.R..R.RRRRggfRRRR..",
    "..RR.wwRRRRR.RRRfRRRR..",
    "..RfRRRRRRR.R..RRRRRs..",
    "..RfRRccR.zzzRR.RRRns..",
    "..RRc.ccRRRRRRRR.RRnR..",
    "..RRcR.R.R..RRqR.RRne..",
    "..RRRRRRRRfffRq.RRRRe..",
    "..RRRppRR.R.R.R.RRRRe..",
    "..RllppRR.RRbbR.xRRxR..",
    "...R.RR..RRRRRRRxRRxR..",
    "..RRRRRRRRR.RRRmm.RxR..",
    "..r.RR.uuRRReeRvwRRyR..",
    "..r.R.RuuRR.RoovwRRyR..",
    "..RRRRR..RRR.RRRtttRR..",
    "..Rw.Rqqff.R..hhRyRRR..",
    "..Rw.RqqRuuRRRR..ylRR..",
    "..RRuuR.dddRRRReeRlRR..",
    "..R.RRR.nnRR.xRzzR.tt..",
    "..RRR.bbnnRvvxRzz..RR..",
    "...RRRzRR.rrrrRRyyyRp..",
    "..RRRRz....RRRRRllR.p..",
    "..RRRjkkRqyRss.RRttR...",
    "..RRRjtttqyggRR..RR.R..",
    "..ee.xxxRRvRRRRccR.RR..",
    "..RRRllRRRvRR.lcc.RR...",
    "..RaallcccRRR.l.RRRRR..",
    "..RaaRbbb.R..RRRR.RRR..",
    "..R.RRR...RRR..R.RRbb..",
    "..RgzRhh.bbRwRRRttffj..",
    "..ngzRhhRR.Rw.eoRRffj..",
    "..n.zRRRRRRRwReo.R.Rj..",
    "..Rdd.RR..RRRR.R.R.RR..",
    "....R.R.oRssRvllRRRRR..",
    "..kppRRRo.RRRv.RR.RRR..",
    "..kRRnnnRRRR.aaRRR.RR..",
    "..RhhRRR.RqRRRRxxxkkk..",
    "..RhhRRRRRq.RRRReeRRR..",
    "..Rn.RRbbRRRRRRRRRRff..",
    "..Rn.RRRfffRRR.R.R.ff..",
    "..Rtt.RRRR.Ruu.RRR.Rz..",
    "..rrRR.ggRR.dRRR..ssz..",
    "..rrRR.RRRpRdR.vdRRR...",
    "..RRRR...RpRdRRvdRRdR..",
    "..RRRRRzzzR.RRRRdRRdR..",
    "..RR.qqR.RRRRRRmmRnnR..",
    "..RddddR.RRRRRRRRRRRR..",
    "..RRRR.R..RRRRRRR..RR..",
    "..kkRaaRRR.RRRRRRRRRg..",
    "..RRRRR.RRR.dd.RRRRRg..",
    "..RRRz.R.RRRdd.RRRww...",
    "..RRRzRRR.yyRRmmmrrss..",
    "..RRRRRR.RyywwRR.R.ss..",
    "..RRR.jRRRRR.RRR.ddRR..",
    "..RRRRjRR.R..RRRRddRR..",
    "..R.RRwRRR.RRRRRhhRaa..",
    "...RR.wRRpppwRRRhhRxx..",
    "....R..R.R.RwRRRRRR.R..",
], [  # 2.247.0 : les Conduits à 907 salles (une suite sous le monde, rattachée à leur région par une couture lointaine)
    "aRRRRRRRRRRSSRR.RRRRRRa",
    "aRRRRRR.RRRRRRRRRRRRRRa",
    "aRRRRR.RRRRRRRRRR.RRRRR",
    "RRRRRRRRRRRRRRRRRRRRRRR",
    "RRRaRRRRRRRRRRRRRRaaRRa",
    "RRRaRRRRRRRRRRRRR.aaRRa",
    "RRRRRRRRRRRRAAR.RRRRRRa",
    "RRRRaaRRRRRRRRRRRRRRRRR",
    "RRRRaaR..RRRRRbb..RRRRR",
    "RRRRRRR..aRRRRbb..RRRRR",
    ".RRRRRR..aRRRaaa..RRRR.",
    ".RRRRR....RRRRR...RRRR.",
    "..RRRR....RRRR.....aa..",
    ".RRRRRRRRRRccRRRRRRRRR.",
    "..RddRRR.RRccRR.RRReeR.",
    "..RRRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRRRRR.RRR...",
    "...RRRRRRRRffRRRRRRRR..",
    "....RRRR.RRffRRRR.RR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRgRRRRR.RRRRRRRRRR..",
    "..RRgRRR..RRRR..RRRR...",
    "..RRRRRRR.RRRRRRRRRRR..",
    "...RRRiRR.RRRRR.RRRRR..",
    "....RRiRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRRRRRR..",
    "...RRRRR.RRRhhRRR.RRR..",
    "....RRRRRRRRhhRRRRR....",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRjRRRR.RRRRRRRRRR..",
    "..RRRjRRRRRRRR.RRRRR...",
    "...RRRRRRR.RRRkkRRRRR..",
    "....RRRRRRRRRRkkRR.R...",
    "...RRRRRRRRRRRRRRRRRR..",
    "..RRRllRRRR.RRRRRmmRR..",
    "...RRRRRRRRRRnnRRRRRR..",
    "..RRRRoRRRR.RRRRRRppR..",
    "...RRRoRRRRRRRRRRRRR...",
    "..RRRRRRRR.RRRRRRRRRR..",
    "...RRqqRRRRRRRRtRRRRR..",
    "..RRRRRRRRR.RRRtRRRR...",
    "...RRRRuRRRRRRRRRvvRR..",
    "..RRRRRuRRRR.RRRRRRRR..",
    "...RRRRRRRwwRRRRRR.RR..",
    "..RRxRRRRRwwRRRRRyyRR..",
    "...RxRRRRRRRRRRRRRRR...",
    "...RRRRRRRRzzRRRRRRR...",
    "..RRRRRRRRRR.RRR.RRRR..",
    "...RRaaRRRRRRRRRRbbRR..",
    "...RRRRRRR.RRRRRRRR....",
    "..RRRRRRRRRRRRR.R.RRR..",
    "...RRRccRRRR.RRRRddRR..",
    "...RRRRRRRRRRRRRRRR....",
    "....RRRRRRaaRRRRRR.....",
    "...RRRbbRRaaRRRccRRBB..",
    "...RRRRRRRRRRRRccRRR...",
    "..RRddRReeeRRRRffRRRR..",
    "..RRddRRRRRgggRffRRRR..",
    "..RRRRhhRRRRRRiiRRRjR..",
    "..RRRRhhRRkkkkiiRRRjR..",
    ".......RssRR...........",
    ".......RssR.RRRRvv.....",
    "......RwRRuuRRRRRxx....",
    "......RwR.uuRyyRRxx....",
    ".......RRRRQQRRR.......",
    "......RaaRbbbRccR......",
    ".....ddR.gg.R.cchhR....",
    ".....ddRiiiRjj.Rhh.....",
    ".....kkRllR.mR.nnR.....",
    "....RkkRll.Rm.Rnn..R...",
    "....qqqRooRrrrR.sssRFF.",
    ".....RaaRRbbRRccR......",
    ".....dRe..RRffRgR......",
    ".....dRe.RhhRR.gR......",
    "......RRiiR.RjjR.......",
    "......RkRRllRRV........",
    "......RkR...RR.........",
    "......RaaRbbRccR.......",
    ".....eeRff.R.cc.dd.....",
    ".....eeRggRRRttRddR....",
    "....RkkRggRhhRuRmmR....",
    ".....kkRssshhRuRmmR....",
    "....ppR.nnRR.qqR.RLL...",
    "..hRR.Rcc.RRRccR.RR....",
    "..hRR.R.Rz..Raa.R.R....",
    "..h.RRRbbz.hRR.RgRRR...",
    "...RRRRRRRRhRbhRgvvRR..",
    "..RR.RRRpRpRRbhRgR.RR..",
    "..RRRRRRpRpRRbRRR.RRR..",
    "..sRRRRRRRR..RRl.RRjj..",
    "..sRRyy...RRR.wlRRdd...",
    "..sxxRqll.RR.Rw.RRR....",
    "..RddRq.RR.RRRR.gRRR...",
    "...RRR.ssRRrrttRgRffR..",
    "..RkkkRssRffRRR.g.RRR..",
    "..R.RRggqmmRRRRRRRRR...",
    "..RRRRggqgggRR.RRRRRR..",
    "..llnnRRR.rrRRRffvbbR..",
    "...ggRReeRwwR.RRRvR.R..",
    "...ggR.eeRR.RuuRRvllR..",
    "..RRR.RRRRR.RR.RRooRR..",
    "..RRRRR.RffRccc..RzzR..",
    "..RR.RRRRRRR.ReeRRRRR..",
    "..bRR..xxmmRddeeRReRR..",
    "..bRRRRRRmmzRR.RRReww..",
    "..RffRRvvv.zRR.RRhhRR..",
    "..RRR.R.nnRRRyyRRhhRR..",
    "...RRRddR..Rbbddee.....",
    "..R.R.ddRRR..RRRjjR....",
    "..RjjRR.RRRRRlllRR.R...",
    "..RccR.R.RRiiRRRRRRRi..",
    "..RRRaRR.R.iiRnnvvRRi..",
    "..zzzacc..RxRccRRkkRR..",
    "..RR.acc.RRx.ccR.RRRR..",
    "..RttxxRRRlR.RRRRRrRR..",
    "..RttjjooRlooRRRRRrxx..",
    "..uuRzzzzR.ooRR.RR.R...",
    "..uuRRRttRR.RRRRRRRRR..",
    "..R.RR..fRRRRR.RR.ppR..",
    "..RRR..RfRRRR.RqqaaRR..",
    "..RRR.RRRRR.R.RRRRzzz..",
    "..RRRe.ffllnn.RffRRRR..",
    "..RRReRffRRRRRRrruunn..",
    "..R.kkddRRnnnRvvbbbRt..",
    "..ppRRR.RR..RRvvRRRRt..",
    "..RRRRR.RRRRR.R.RR.RR..",
    "..nnRlj.cRRyRffRRhRR...",
    "..R.RljRcRRyuuRRRhR....",
    "....RuuuRRRyRRccR.RRb..",
    "...whhhRR.R.R..zRffRb..",
    "..RwRRRRRReeR..zRRR.R..",
    "....xxR..RRRRRRRRkkR...",
    "..RRRRRRRnRRkkRRRkkRR..",
    "..RRRRRRRnRReRRkRRR....",
    "..RooRR...RReRRk.llRR..",
    "...R...R.R.RRaaRRRdRR..",
    "..RRR..RRRR.RnqqqRd.n..",
    "..Rjj.RRR.zRRnRRRRrrn..",
    "...RRRR.RRz.R.RR.RRR...",
    "..y.RRmmR.zR..dxRRRR...",
    "..yR..R..RR.eRdxR.RRR..",
    "..RRR.RRRyRReRiRRR.RR..",
    "..R.xRR.RyRRlliRRR.RR..",
    "..RRxRRRRRRRssiyR.d.R..",
    "..RRRRRmmRR.ffRyRRd.R..",
    "..RyyR.Rd.RRffRRRRRuu..",
    "..Ryy..RdRggRww.ww.RR..",
    "....kkqqRqqRRwwRRaaRR..",
    ".....RRRRRR.iiiiRaaRR..",
    ".......................",
    ".....RRRRRRRRRzzmRRRR..",
    "..R..RRRRqqRqmoom.RRR..",
    "..uu.RR.Rdvvqm.RRR.RR..",
    "..RRRRwRRdRRRzzzRmmR...",
    "..cc.RweeeeRRRRR.ooog..",
    "..cciR.RRR.RRR..RRRfg..",
    "..RRi.ssRRzzR.RRRRRfR..",
    "...RR.RoooR.RRvvRRhww..",
    "..RR..yRRhh.R.RR.lhRR..",
    "..RyRRy.kk..RRttRlRRR..",
    "..RyRReekkRRRRttRReRr..",
    "..RRqRRRRRRRRR.ooReRr..",
    "..RRqRRR..wRwRRRRReRR..",
    "..mmRRRRRRwRwRRRjRRRR..",
    "..mmRRRRRR...R.RjsrRR..",
    "..RR.RRRRRbbRR.RRsrRR..",
    "...R..iRRRRRduuuu.rR...",
    "..uRhRiRRRRRdRRRRRRtR..",
    "..uRh.RRRxRRRRmmmmRtR..",
    "..aaa.RRRxRRrRjjRRppp..",
    "..RRR.RRRR.Rr.RRRRRR...",
    "..RRRbbhhR.R.RR.RRR.R..",
    "..RR.ee.RRR.R.R.RRRRR..",
    "..RffRRcc.R.RRRRRR.RR..",
    "..RR.RRRRRRR.RRR.RR.R..",
    "..RkkRRRR.RR.RRRRkkdd..",
    "...tRR..RnRttRR.Rkkdd..",
    "..lt.RRmmn.RdR.RmmRpp..",
    "..lR.rrRaa.RdRRRmmRR...",
    "..lcR.RiiRzzRRss.RRkR..",
    "..RcRRRiiRR.R.RRR.RkR..",
    "..iR.RRRRmmqqqR.RRRk...",
    "..iRRRttpmmRuuR.R.mmp..",
    "...RRReepRRRhheeeRR.p..",
    "..kkRnRRR.RuuuuRRRR.p..",
    "..RzenR.vvR.R.RmmR.hh..",
    "..Rze.RRvv.RttttRRRtR..",
    "..RzeRRRRRuRRR.R.RRtv..",
    "..RRRRRRRRuRRyR.RmmRv..",
    "..RR..RRwwwwRyRRRRRRv..",
    "..R.RRwrRRRRRyRR.RRRR..",
    "...RjjwrRRRRtxR.RRR....",
    "..RffRwR.RRhtxRzzRRRR..",
    "..Rg..RRRxlhRRRRRRRRR..",
    "..RgRRRRRxlR.RRRRRRoo..",
    "..RgR.RRrrrr.RRR.RqqR..",
    "..iiiffRRRRRyRRRRRR.R..",
    "..ssRffR.RRRyRddRRhhR..",
    "..RRRRkkRR..roRRRRRRc..",
    "..RRRRkk.RRRroRRR..Rc..",
    "..eeRRR.RRpRRccc.R.Rc..",
    "..eexx.RR.pRRRR.RRttR..",
    "...Rxx.RRRssRRRRlllla..",
    "..R.RRnnnnxRllRRrrR.a..",
    "..RRRRRRRRxR..ssrrdda..",
    "...ssRRhRRwR..RRRRdd...",
    "...R..RhRfwRR.kkRRRR...",
    "..RRRR.ggfwRRjjRRbbRR..",
    "...RRRssRRRRyy.R.R.RR..",
    "..jj.RRRRRRnnkkqRRR.R..",
    "..RtnzRR.R.lllRqnnRjj..",
    "...tnz.RRRRR.hwwddRRR..",
    "..R..RdRR.RRRhwwRRR.R..",
    "..RRbbdRll.RRR.RRRR.R..",
    "..RRRRdRRRRRR..R.RaRR..",
    "..RR.xRRRR.RRRRRkkaRf..",
    "...RRxRh.rrR.R.RRRRRf..",
    "..R.RRRh.RR.RR.RRkRRw..",
    "..ffRRR.rR.RRRRRRk.Rw..",
    "..buu.RRr.R.RRRRll.Rw..",
    "..bRR.RRRRRRRR.RR.ttR..",
    "..R.R..R.RRRRRRR.RttR..",
    ".......................",
    "..ssR...RllRRRRuuuu.R..",
    "..ssRRRuullRuuRpRRRRR..",
    "..iiRn.RRRR.uuRplllRR..",
    "....Rn..R.RR..RRffRfb..",
    "..RRRRRR.RR.llRRffRfb..",
    "..RR.RRR...R.RRR.R.fR..",
    "..R.RRR.mmRRRRRRR.RRR..",
    "..RwwRR...RRo.RRbb.Rn..",
    "..RRRRppiRmmoRRRbbRRn..",
    "..RRqRkRiRRRRRRRRR..n..",
    "..RRqRk.R.R.RRRcc.RRR..",
    "..RRRRR.RRR.R..RRRR.R..",
    "...RRffRRR.vvRRrRrrrR..",
    "...ooR..eecccRRr..vvR..",
    "...RRRssee.fR.RpppRii..",
    "..RllR.nnnRfjjRRdRwww..",
    "..RRRR.RRvvccRR.dRRRR..",
    "..RRgggRRvvRRR.adffRR..",
    "..dRRRRzzRRRRRRa.RsRw..",
    "..dRRRR.R.RllRRRRRsRw..",
    "...RR.RaaaallRbttRRRw..",
    "..RRRRRR..RRRgbRRRdRb..",
    "....R.R.RffffgRR.bdRb..",
    "....RsssRRiiRRRRRbRRR..",
    "..Rnnzzzz.qqqRRuRnnRR..",
    "..RR.RRRRRRRRR.ueRvvR..",
    "..aR.R.ppRa.RR.ueRvvR..",
    "..aR.zzR..aRRcxxeRRRR..",
    "..ggRRoRve.RRc.RRoRRR..",
    "..sseRo.veRii.R.RoR.R..",
    "..RRe.R.RR.RRmmppppRR..",
    "..R.e.RRRR.RRRvvccqqR..",
    "..kddxRRjjRRRRRRR.RRR..",
    "..kRRxRRRRR.vvvRnRppp..",
    "..Rtt.ddRRRRRmmRn.RoR..",
    "...pmRddaaaaRwessRRoR..",
    "...pmrrRRReeewessRR.R..",
    "..RR.RRRnRRRRRvRRRzRR..",
    "..R.uu.RnzzRRRvRRRzRR..",
    "...RR..RRRRRRRvRRRRRR..",
    "..RRyyyRkRR.RggRccRRR..",
    "..hhoo.Rkeecc..RccoRR..",
    ".....RRR.eeRRRRbbboRR..",
    "..dddR...t.RttRRRRoRR..",
    "..R.llRRRtRRRRRRRRRR...",
    "..bb.R.RRkkkRnnvRppRR..",
    "..RRRRRRRRRRtR.vRppRR..",
    "..RRR.RRkk.Rt.RrrRRR...",
    "..RRRRR..RRRRRRRRdd....",
    "..R.RR.vRRRR.RRR.R.R...",
    "..RRRRRvRRRRRoooRRsR...",
    "..RRRR.RRRpppRRRR.sRR..",
    "..RRR..ccRRRRRRuu.sR...",
    "..RRR.fffRRrrR.uuRRRR..",
    "..R.RRRRRRRRRR.pcc.eR..",
    "...RRR.ReeeRRkmpccReR..",
    "..RRRgiiRRRRRkmRRRRtt..",
    "..RR.gRRRggRRee.RRiii..",
    "..RRRRRRRRRR.kRRqqRR...",
    "..jj.RRRR.jR.kRRRRRRR..",
    "..RRRRRRRRjR.kRRRq.RR..",
    "...R.R.RiiRnnqqRRqRRR..",
    ".......................",
    "..RxRRRfffRRuuuuvyRqq..",
    "..Rx.RnnReefRRRRvy.RR..",
    "..RRR.ppppRfRR.RRRccc..",
    "..RR.R..R.RRRRggfRRRR..",
    "..RR.wwRRRRR.RRRfRRRR..",
    "..RfRRRRRRR.R..RRRRRs..",
    "..RfRRccR.zzzRR.RRRns..",
    "..RRc.ccRRRRRRRR.RRnR..",
    "..RRcR.R.R..RRqR.RRne..",
    "..RRRRRRRRfffRq.RRRRe..",
    "..RRRppRR.R.R.R.RRRRe..",
    "..RllppRR.RRbbR.xRRxR..",
    "...R.RR..RRRRRRRxRRxR..",
    "..RRRRRRRRR.RRRmm.RxR..",
    "..r.RR.uuRRReeRvwRRyR..",
    "..r.R.RuuRR.RoovwRRyR..",
    "..RRRRR..RRR.RRRtttRR..",
    "..Rw.Rqqff.R..hhRyRRR..",
    "..Rw.RqqRuuRRRR..ylRR..",
    "..RRuuR.dddRRRReeRlRR..",
    "..R.RRR.nnRR.xRzzR.tt..",
    "..RRR.bbnnRvvxRzz..RR..",
    "...RRRzRR.rrrrRRyyyRp..",
    "..RRRRz....RRRRRllR.p..",
    "..RRRjkkRqyRss.RRttR...",
    "..RRRjtttqyggRR..RR.R..",
    "..ee.xxxRRvRRRRccR.RR..",
    "..RRRllRRRvRR.lcc.RR...",
    "..RaallcccRRR.l.RRRRR..",
    "..RaaRbbb.R..RRRR.RRR..",
    "..R.RRR...RRR..R.RRbb..",
    "..RgzRhh.bbRwRRRttffj..",
    "..ngzRhhRR.Rw.eoRRffj..",
    "..n.zRRRRRRRwReo.R.Rj..",
    "..Rdd.RR..RRRR.R.R.RR..",
    "....R.R.oRssRvllRRRRR..",
    "..kppRRRo.RRRv.RR.RRR..",
    "..kRRnnnRRRR.aaRRR.RR..",
    "..RhhRRR.RqRRRRxxxkkk..",
    "..RhhRRRRRq.RRRReeRRR..",
    "..Rn.RRbbRRRRRRRRRRff..",
    "..Rn.RRRfffRRR.R.R.ff..",
    "..Rtt.RRRR.Ruu.RRR.Rz..",
    "..rrRR.ggRR.dRRR..ssz..",
    "..rrRR.RRRpRdR.vdRRR...",
    "..RRRR...RpRdRRvdRRdR..",
    "..RRRRRzzzR.RRRRdRRdR..",
    "..RR.qqR.RRRRRRmmRnnR..",
    "..RddddR.RRRRRRRRRRRR..",
    "..RRRR.R..RRRRRRR..RR..",
    "..kkRaaRRR.RRRRRRRRRg..",
    "..RRRRR.RRR.dd.RRRRRg..",
    "..RRRz.R.RRRdd.RRRww...",
    "..RRRzRRR.yyRRmmmrrss..",
    "..RRRRRR.RyywwRR.R.ss..",
    "..RRR.jRRRRR.RRR.ddRR..",
    "..RRRRjRR.R..RRRRddRR..",
    "..R.RRwRRR.RRRRRhhRaa..",
    "...RR.wRRpppwRRRhhRxx..",
    "....R..R.R.RwRRRRRR.R..",
    ".......................",
    "...RRRddRR.RbbRRwwwRc..",
    "..RxxRRRRRRRbbR.RRRRc..",
    "..Rhhbb.RR..RyymR.RRc..",
    "..RRRbbRRRR.Ryymqq.RR..",
    "..RR..rrrRRRnnnRRRRzz..",
    "..R...RRRRcRRRuRR..RR..",
    "..R..RRRiic..RuRRlllR..",
    "..RRRRRRaaReeeRRRR.kR..",
    "..R.RzRR.R..RRR.RffkR..",
    "..RRRz...RRRkkgRRRRtt..",
    "....RzRffRRRRRgRRR.RR..",
    "...RRRRRRRRRRRgia.llR..",
    "..RRiiiRRRRRRRRiayRRe..",
    "..R.RRRRiiRRR.RRRyRRe..",
    "..RRRhhhii.aRRR.RbbR...",
    "..cRRoooohhaRR.RRRyyy..",
    "..c.ddalkkRaReRRnnnRR..",
    "..RRddalkkRR.ewRRR.f...",
    "...RRtRyyyR.vvwRo.RfR..",
    "..RRRtR.RRRppRRRoRRRR..",
    "..RRR.qq.xxx.RR.RRRRR..",
    "..RRReeeeRR.RRRRRRzRR..",
    "...R.ffRR.ReexxReezRR..",
    "..eeRffRRRRRR.RRRRRll..",
    "..tt...RuuRRRtR.RRRRR..",
    "...RR.R.RRhh.tRRR.RR...",
    "....RffRRRRxx.Rcc.Rff..",
    "..kk.ff.RRooRRRR.RRRR..",
    "...RR.RRRRRRRRRRRjRyR..",
    "..RRssRRRR.dduu.Rj.yR..",
    "..RRpR.RRRRR.RRRppxxR..",
    "..oopRRsRRR.RyR.ppRaa..",
    "..oo.RRsRRRRRy...RvvR..",
    "...RRnnnRRR.RRR.RRvvR..",
    "..wwRR.RR.RRRR.RR.R.R..",
    "..RRRRRkkR..R.RRRRuuR..",
    "..RRRRskkRRRRrrrRR..R..",
    "...o.Rsg.Rgg.RReeRRkR..",
    "..RoR.RgRRggRjjqqRRk...",
    "..wRRnngRRRRRjjqqR.RR..",
    "..w.r.zzRssRccR.R.RRt..",
    "..yRrRssRvvRgggg.RR.t..",
    "..yRRRss.vvwR.R..Rhhh..",
    "..Rn.R.RhRRwRRR.RRR.R..",
    "..RnRR.RhppR..R.RRR....",
    "..RhhhoRkRRR.hRRzzRRR..",
    "..RR..oRk..RRh.ssRRRR..",
    "...RRR.RaaRRR..RwwwwR..",
    "..RRRRkRR..xRRRRRR.RR..",
    "....RRkRRRRxRRR.zzRRR..",
    "..jpRa.RRRRxRR.RRRR.R..",
    "..jpRaR.llRRRRmmmR.RR..",
    "..Rp.eeRllRRRRgggwwRR..",
    "..qqk.RRoooRRR.RrRR....",
    "..RRkR.RRRRRRp..rllRR..",
    "..sssRRRR.RRRpR.RR.RR..",
    "..RRdwwRRbb.RRRbbbbRR..",
    "..RbdR.R.RRR.RRaacR....",
    "..RbdRRRR.RR..RRRcRRR..",
    "..qqqRff.dRRRRRRR..RR..",
    "..R.xRRRRdR.hhRRRRRbb..",
    "..R.xReerrvvRRRRRRRbb..",
    "..RddRRRrrkRpppRaaaRR..",
    "...ddRRRRRkRtt.dddRRR..",
    "..RRRR.RxRkR.RRRRnR.R..",
    "..RR.gRRx.qqRRRttnR.R..",
    "..iR.g.zzzaaR.Rtt.fuu..",
    "..i..R.RccRRRRRRggfR...",
]]
SABLES, SABLE = 60, ("hollow_sandstone", "sand_shelf")  # 2.239 : la première rangée des Sables creux, sa roche et ses corniches
FORGE, FORGEE = 65, ("drowned_slag", "forge_grate")  # 2.239 : la première rangée de la Forge noyée, sa roche et ses grilles
CONDUITS, CONDUITE = 71, ("conduit_iron", "conduit_pipe")  # la première rangée des Conduits, leur fer et leurs tuyaux
LACS, LAC = 77, ("pale_limestone", "calcite_ledge")  # la première rangée des Lacs du dessous, son calcaire et ses corniches
CITE, CITEE = 83, ("brass_cobble", "gear_catwalk")  # la première rangée de la Cité des engrenages, ses pavés et ses passerelles
JARDINS, JARDIN = 89, ("hanging_loam", "garden_trellis")  # la première rangée des Jardins à l'envers, leur terre et leurs treillages
GALERIES, GALERIE = 95, ("packed_dust", "silk_beam")  # la première rangée des Galeries de poussière, leur poussière et leurs poutres
GALERIES_ICI = False  # its rows drawn (open, or --ouvrir galeries): only then has it a file of its own (COUPES, FICHIERS)
ARCHIPEL, LUNAIRE = 101, ("moon_regolith", "moon_shard")  # la première rangée de l'Archipel des lunes, son régolithe et ses éclats
ARCHIPEL_ICI = False  # its rows drawn (open, or --ouvrir archipel): only then has it a file of its own (COUPES, FICHIERS)
EPAVES, EPAVE = 107, ("wreck_plank", "wreck_spar")  # la première rangée du Ciel des épaves, ses planches et ses vergues
CRISTAL, CRISTALE = 113, ("crystal_rock", "crystal_ledge")  # la première rangée des Cavernes de cristal, leur roche et leurs corniches
COEUR, COEURE = 119, ("heart_stone", "braid_ledge")  # la première rangée du Cœur de l'Outremonde, sa pierre chair et ses tresses
# Grand monde, 800 salles par région (docs/OUTREMONDE_GRAND_MONDE.md § 7): a region is a list of bands of rows (BANDES).
# The regions delivered keep their rows (SABLES ... LACS); the last of them may grow on the spot, downward. The regions
# not open yet are drawn one under the other, from the world's last row: their rows (CITE ... COEUR) are set here. A region
# of GRANDES gets a band of new rows under its own grid (outremonde_grilles.py: about that many rooms, a file of the world
# for each piece of RANGS_FICHIER rows), the same for all its creatures, mechanisms and progression (its module builds
# them as any of its rooms).
GRANDES = {"cite": 760, "lacs": 760}  # 2.243: les Lacs à 866 salles (bande sous leur grille, lacs_2 et lacs_3)
# 2.249: a closed region's module asks for its band itself (GRANDE = 760 in outremonde_<id>.py): its session touches no line here
for _m in (outremonde_cite, outremonde_jardins, outremonde_galeries, outremonde_archipel, outremonde_ciel, outremonde_cristal, outremonde_coeur):
    if getattr(_m, "GRANDE", 0):
        GRANDES.setdefault(_m.ID, _m.GRANDE)
if os.environ.get("OM_GRANDES") is not None:  # essais : OM_GRANDES=lacs (ou vide : aucune) — jamais pour une livraison
    GRANDES = {k: GRANDES.get(k, 760) for k in os.environ["OM_GRANDES"].split(",") if k}
RANGS_FICHIER = 24  # ≈ 300 rooms a file (the limit of 430 a file: § 3)
# A region delivered between two others (its rows taken above and below) grows in a « suite »: a band of its own further
# down the world, under a row of rock, whose first room a couture from afar links to a room of the region (coudre_loin).
SUITES = {"nuages": 760, "sables": 760, "forge": 760, "conduits": 760}  # 2.244: les Nuages à 1 013 salles (une suite sous le monde) ; 2.245: les Sables à 815 ; 2.246: la Forge ; 2.247: les Conduits
if os.environ.get("OM_SUITES") is not None:  # essais : OM_SUITES=sables — jamais pour une livraison
    SUITES = {k: 760 for k in os.environ["OM_SUITES"].split(",") if k}
ACCROCHES = {}  # the first row of a band reached by a couture from afar -> the region it hangs on
BANDES = [(0, "racines"), (53, "nuages")]  # (53: NUAGES, below)  # (its first row, its region), in the order of the rows
EN_PLUS = []  # (the first row of a file a band adds, its id)
NEUVES = []  # (first row, row after the last, region) of each band of GRANDES
ESSAI = {}  # a region not open yet, drawn (--ouvrir): id -> its first row
ICI = set()  # the regions drawn


def grandir(mod):
    """The rows a region of GRANDES gets under its grid (and, for a module that reads a PLAN, its letters)."""
    global GRID
    if mod.ID not in GRANDES:
        return
    lettres = sorted(set("".join(getattr(mod, "PLAN", ""))) - set(".") - set(c for c in "".join(mod.GRILLE) if c.isupper() and c != "R"))
    dessus = "".join(c if c == "R" or c.islower() else "." for c in GRID[-1])  # never under a den: it hangs on nothing
    rows, coupes, plan = outremonde_grilles.bande(mod.ID, GRANDES[mod.ID], dessus, RANGS_FICHIER, plan="".join(lettres) or None)
    premiere = len(GRID)
    NEUVES.append((premiere, premiere + len(rows), mod.ID))
    for i, c in enumerate(coupes):  # (its first piece in its region's file)
        EN_PLUS.append((premiere + c, "%s_%d" % (mod.ID, i + 2)))
    GRID = GRID + rows
    if plan:
        mod.PLAN = list(mod.PLAN) + plan  # (the module reads PLAN[row from its first][column]: its own rows first)


# 2.239: a region of its own module brings its rows (GRILLE, from its first row) once it is open (OUVERTE), or with
# --ouvrir <id> to try it before its release (never with --freeze).
for mod, premiere in ((outremonde_sables, SABLES), (outremonde_forge, FORGE), (outremonde_conduits, CONDUITS), (outremonde_lacs, LACS)):
    if mod.GRILLE and (mod.OUVERTE or mod.ID in ouvrir):
        if len(GRID) > premiere:
            sys.exit("%s: its rows (from %d) are under the rows another region took (it grew: GRANDES). A region delivered keeps\n"
                     "its rows; only the last one grows on the spot. Nothing was written." % (mod.ID, premiere))
        assert all(len(r) == len(GRID[0]) for r in mod.GRILLE), mod.ID
        GRID = GRID + ["." * len(GRID[0])] * (premiere - len(GRID)) + mod.GRILLE
        BANDES.append((premiere, mod.ID))
        ICI.add(mod.ID)
        grandir(mod)
_suites = False
for mod in (None, outremonde_sables, outremonde_forge, outremonde_conduits):  # None: la Mer de nuages (room_nuages)
    rid = "nuages" if mod is None else mod.ID
    if rid in SUITES and (mod is None or mod.ID in ICI):
        GRID = GRID + ["." * len(GRID[0])]  # a row of rock: the suite touches nothing above it
        premiere = len(GRID)
        lettres = sorted(set("".join(getattr(mod, "PLAN", ""))) - set(".") - set(c for c in "".join(getattr(mod, "GRILLE", "")) if c.isupper() and c != "R"))
        rows, coupes, plan = outremonde_grilles.bande("suite " + rid, SUITES[rid], None, RANGS_FICHIER, plan="".join(lettres) or None, meme_fichier=False)
        base = next(b for b, r in BANDES if r == rid)  # its first row (its module's grid)
        BANDES.append((premiere, rid))
        NEUVES.append((premiere, premiere + len(rows), rid))
        n0 = 2 + sum(i.startswith(rid + "_") for _, i in EN_PLUS)
        for i, c in enumerate([0] + coupes):
            EN_PLUS.append((premiere + c, "%s_%d" % (rid, n0 + i)))
        ACCROCHES[premiere] = rid
        if plan:  # (the module reads PLAN[row from its first][column]: the rows between are rock)
            mod.PLAN = list(mod.PLAN) + ["." * len(GRID[0])] * (premiere - base - len(mod.PLAN)) + plan
        GRID = GRID + rows
        _suites = True
for mod in (outremonde_cite, outremonde_jardins, outremonde_galeries, outremonde_archipel, outremonde_ciel, outremonde_cristal,
            outremonde_coeur):
    if mod.GRILLE and (mod.OUVERTE or mod.ID in ouvrir):
        if _suites:  # under the suites: a row of rock, and a couture from afar from the last region delivered (les Lacs)
            GRID = GRID + ["." * len(GRID[0])]
            ACCROCHES[len(GRID)] = "lacs"
            _suites = False
        premiere = ESSAI[mod.ID] = len(GRID)  # right under the world's last row, to hang on it (its own draws follow its place)
        if mod is outremonde_cite:
            CITE = premiere
        elif mod is outremonde_jardins:
            JARDINS = premiere
        elif mod is outremonde_galeries:
            GALERIES = premiere
        elif mod is outremonde_archipel:
            ARCHIPEL = premiere
        elif mod is outremonde_ciel:
            EPAVES = premiere
        elif mod is outremonde_cristal:
            CRISTAL = premiere
        else:
            COEUR = premiere
        assert all(len(r) == len(GRID[0]) for r in mod.GRILLE), mod.ID
        ARCHIPEL_ICI = ARCHIPEL_ICI or mod is outremonde_archipel
        GALERIES_ICI = GALERIES_ICI or mod is outremonde_galeries
        GRID = GRID + mod.GRILLE
        BANDES.append((premiere, mod.ID))
        ICI.add(mod.ID)
        grandir(mod)
if not GALERIES_ICI:
    GALERIES = 10 ** 6  # no row of the world is the Galeries' (and no empty file between the Jardins and the Ciel)
if not ARCHIPEL_ICI:
    ARCHIPEL = 10 ** 6  # no row of the world is the Archipel's (and no empty file between the Jardins and the Ciel)
_PREMIERS = [b for b, _ in BANDES]


def region_du_rang(cy):
    """The region a row of the grid is in (BANDES)."""
    return BANDES[bisect.bisect_right(_PREMIERS, cy) - 1][1]
GY, GX = len(GRID), len(GRID[0])
W, H = GX * CW + 2, GY * CH + 2
ROCK, BRANCH = RACINE = "root", "root_branch"
NUAGES_NEUVES = 16  # 2.239 : les salles des Nuages de cette livraison et des suivantes ont les mécanismes du ciel (ciel_entre, canon, ...)
NUAGES, NUAGE = 53, ("cloud_bank", "cloud_puff")  # 2.235 : la première rangée de la Mer de nuages, sa roche et ses plateformes
# 2.239 : les régions bâties par leurs propres salles (room_nuages ; outremonde_sables.py, outremonde_forge.py) : ni types du
# catalogue, ni décor, coffres de LIVRES, créatures, embuscades ou mécanismes des Racines.
PROPRES = ("nuages", "sables", "forge", "conduits", "lacs", "cite", "jardins", "galeries", "archipel", "ciel", "cristal", "coeur")
ARENES = ("bergerie", "palais", "fonderie", "collecteur", "gouffre", "horlogerie", "serre", "metier", "orbites", "amiraute", "cathedrale", "chambre")  # the guardians' arenas added after the first release: a door on their side


def matiere(cy):
    """The rock and the platforms of a row of the grid: its region's."""
    return {"racines": RACINE, "nuages": NUAGE, "sables": SABLE, "forge": FORGEE, "conduits": CONDUITE, "lacs": LAC, "cite": CITEE,
            "jardins": JARDIN, "galeries": GALERIE, "archipel": LUNAIRE, "ciel": EPAVE, "cristal": CRISTALE, "coeur": COEURE}[region_du_rang(cy)]


DOOR_H, HOLE_W = 7, 6
HAUT_DEPUIS, HAUT = 3, 22  # 2.202 : entre deux salles de cette livraison ou des suivantes, une porte sur trois en haut du mur

L = Level("outremonde", "L'Outremonde", W, H)
d = L.data
# 800 salles par région: an object of a band of GRANDES (its top in the band's rows) is named by a count of its own
# (« lacs-o12 »): the count of the world (« o<N> ») stays the one it would be without the band, so that the objects of the
# rooms delivered keep their names, and their creatures the draws of their names (GameWorld::birthOf).
_obj_monde, _neufs = L.obj, {}


_cachee_murs = []  # the hidden room being drawn (its walls, by murs; its furniture, in dans_cachee): ids of its own


class dans_cachee:
    """`with G.dans_cachee(rid):` — what is laid inside is named « <rid>-o1 »... (a count of its own): the ids of the world
    never shift for a hidden room hung on (accrocher_cachee). Its place says nothing: a light of the room beside may stand
    in its rock."""

    def __init__(self, rid):
        self.rid = rid

    def __enter__(self):
        _cachee_murs[:] = [self.rid]
        return rooms.get(self.rid)

    def __exit__(self, *exc):
        del _cachee_murs[:]
        return False


def _obj_bande(type_, rect, layer="gameplay", props=None, rotation=0, flip=False, z=0, oid=None):
    if oid is None and _cachee_murs:
        rid = _cachee_murs[0]
        _neufs[rid] = _neufs.get(rid, 0) + 1
        oid = "%s-o%d" % (rid, _neufs[rid])
    if oid is None:
        for a, b, rid in NEUVES:
            if a * CH * T <= rect[1] < b * CH * T:
                _neufs[rid] = _neufs.get(rid, 0) + 1
                oid = "%s-o%d" % (rid, _neufs[rid])
                break
    return _obj_monde(type_, rect, layer, props, rotation, flip, z, oid)


L.obj = _obj_bande
L.planet("sylvanox")
d["description"] = ("Le monde caché derrière le portail : des salles à perte de vue, des salles cachées, des gardiens. "
                    "Le but : visiter le plus de choses possible.")
d["difficulty"] = 3
d["bossMusic"] = "music/mycelia_boss.ogg"
d["ambientLight"] = "#8a90b8"
d["backgroundColor"] = "#07110f"
for layer in d["background"]:
    layer["tint"] = "#4f6a62"
    if "fillBelow" in layer:
        layer["fillBelow"] = "#081510"  # under the last layer: the dark of the depths (seen on the map only)
d["timer"] = {"mode": "unlimited", "limit": 3600, "onExpire": "continue", "referenceTime": 3600, "challengeMaxDeaths": 0}
d["medals"] = {}
d["startPowers"] = []
d["maxPowers"] = 4
d["metadata"] = {"generator": "tools/levelgen/outremonde.py"}

# ----------------------------------------------------------------------------------------------------------- the graph
def named(grid):
    """The Seuil's first cell (the ids' origin) and the room of each cell of a grid. A group of cells (the same lowercase
    letter, side by side) is one room, named as the first of them."""
    seuil = min((cx, cy) for cy, row in enumerate(grid) for cx, ch in enumerate(row) if ch == "S")
    room_of = {}
    for cy, row in enumerate(grid):
        for cx, ch in enumerate(row):
            if ch == "S":
                room_of[(cx, cy)] = "seuil"
            elif ch == "A":
                room_of[(cx, cy)] = "antre"
            elif ch == "B":
                room_of[(cx, cy)] = "bergerie"
            elif ch == "Q":
                room_of[(cx, cy)] = "palais"  # 2.239: the den of La Reine des sables
            elif ch == "F":
                room_of[(cx, cy)] = "fonderie"  # 2.239: the den of Le Fondeur
            elif ch == "V":
                room_of[(cx, cy)] = "collecteur"  # the den of Le Ver des conduits
            elif ch == "L":
                room_of[(cx, cy)] = "gouffre"  # the den of Le Léviathan pâle (Les Lacs du dessous)
            elif ch == "J":
                room_of[(cx, cy)] = "serre"  # the den of Le Jardinier renversé (Les Jardins à l'envers)
            elif ch == "H":
                room_of[(cx, cy)] = "horlogerie"  # the workshop of L'Horloge sans aiguilles (La Cité des engrenages)
            elif ch == "X":
                room_of[(cx, cy)] = "cathedrale"  # the den of Le Prisme
            elif ch == "W":
                room_of[(cx, cy)] = "metier"  # the loom of Le Tisseur de poussière (Les Galeries de poussière)
            elif ch == "Z":
                room_of[(cx, cy)] = "chambre"  # the chamber of Le Cœur lui-même
            elif ch == "O":
                room_of[(cx, cy)] = "orbites"  # the den of La Fileuse d'orbites (L'Archipel des lunes)
            elif ch == "M":
                room_of[(cx, cy)] = "amiraute"  # the den of L'Amiral fantôme (two cells: one room)
            elif ch == "R":
                room_of[(cx, cy)] = "r%d_%d" % (cx - seuil[0], cy - seuil[1])
            elif ch.islower() and (cx, cy) not in room_of:
                group, todo = {(cx, cy)}, [(cx, cy)]
                while todo:
                    x, y = todo.pop()
                    new = {(i, j) for i, j in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1))
                           if 0 <= j < len(grid) and 0 <= i < len(grid[j]) and grid[j][i] == ch} - group
                    group |= new
                    todo += new
                xs, ys = {x for x, _ in group}, {y for _, y in group}
                rid = "r%d_%d" % (cx - seuil[0], cy - seuil[1])
                if not 2 <= len(group) <= 4 or len(group) != len(xs) * len(ys):
                    sys.exit("%s: the %d cells \"%s\" side by side are one room: two to four cells, making a rectangle (two rooms\n"
                             "touching each other take two letters). Nothing was written." % (rid, len(group), ch))
                room_of.update(dict.fromkeys(sorted(group), rid))  # in order: the draws of its passages follow it
            elif ch != "." and (cx, cy) not in room_of:
                sys.exit("GRID has \"%s\" (column %d, row %d): only \".\", S, A, B, Q, F, V, L, H, J, O, M, X, Z, R and the lowercase letters of the groups. Nothing was written." % (ch, cx, cy))
    return seuil, room_of


def placed(grid):
    """The cells of a grid, counted from the Seuil's first one, each with its room."""
    (sx, sy), rooms = named(grid)
    return {(cx - sx, cy - sy, r) for (cx, cy), r in rooms.items()}


SEUIL, room_of = named(GRID)
_ici = placed(GRID)  # (once: the grid of the grand monde has thousands of cells)
_avant = [(placed(grid), None) for grid in DELIVERED]
_avant = [(p, {q for _, _, q in p}) for p, _ in _avant]
moved = sorted({r for p, qs in _avant for x, y, r in p ^ _ici
                if (x, y, r) in p or r in qs})  # a cell added to a room released counts too
if moved:
    sys.exit("%d rooms already released are gone from GRID, or have moved from the Seuil's first cell, or have grown: %s%s\n"
             "Players' saves name the rooms and what they hold from that cell: the world only grows around them, each keeps its\n"
             "cells. Nothing was written." % (len(moved), ", ".join(moved[:8]), ", ..." if len(moved) > 8 else ""))
age = {}  # room -> the release it came with (len(DELIVERED): not released yet)
for i, grid in enumerate(DELIVERED + [GRID]):
    for r in named(grid)[1].values():
        age.setdefault(r, i)
cells_of = {}
for c, r in sorted(room_of.items()):
    cells_of.setdefault(r, []).append(c)

# Grand monde, étape 5 (la couture, docs/OUTREMONDE_GRAND_MONDE.md): past 45 000 objects a file is full. The world is cut
# along rows of the grid: COUPES[i] is the first row of the file FICHIERS[i + 1]. A file keeps the world's frame (nothing
# moves) and the wall between two files is in both (the floor of the one above, the ceiling of the one below). The only
# way from one file to the next is a pair of pipes (coudre).
# 800 salles par région: a file for each band (its region's id), and for each piece a band adds (EN_PLUS: « lacs_2 »...),
# in the order of the rows; the files of the regions not drawn are kept at the end, unused.
_coupes = sorted([(34, ("profondeurs", "profondeurs.json"))] +
                 [(c, (rid, rid + ".json")) for k, (c, rid) in enumerate(BANDES) if k and rid not in [r for _, r in BANDES[:k]]] +
                 [(c, (ident, ident + ".json")) for c, ident in EN_PLUS if c < len(GRID)])
COUPES = [c for c, _ in _coupes]
FICHIERS = [("seuil", "outremonde.json")] + [f for _, f in _coupes]
FICHIERS += [(rid, rid + ".json") for rid in ("sables", "forge", "conduits", "lacs", "cite", "jardins", "galeries", "archipel", "ciel", "cristal",
                                             "coeur")
             if rid not in ICI and (rid != "archipel" or ARCHIPEL_ICI) and (rid != "galeries" or GALERIES_ICI)]
assert COUPES == sorted(set(COUPES)) and all(c < len(GRID) for c in COUPES)


def fichier_de(r):
    """The file a room is in (its first cell's row; a room never straddles a cut)."""
    k = sum(cells_of[r][0][1] >= c for c in COUPES)
    assert all(sum(y >= c for c in COUPES) == k for _, y in cells_of[r]), "%s straddles a cut of the files" % r
    return k


cousus = {}  # file -> (room above, room below, hole column; or (its column in each) for a couture from afar): its couture
_loin_faits = set()  # the bands reached from afar already linked (coudre_loin)

pairs = {}  # frozenset(room a, room b) -> [(cell a, cell b), ...] (4-neighbours)
for (cx, cy), r in room_of.items():
    for nx, ny in ((cx + 1, cy), (cx, cy + 1)):
        n = room_of.get((nx, ny))
        if n and n != r:
            pairs.setdefault(frozenset((r, n)), []).append(((cx, cy), (nx, ny)))
adj = {}
for k in pairs:
    a, b = tuple(k)
    adj.setdefault(a, set()).add(b)
    adj.setdefault(b, set()).add(a)

# The tree, the den, the sanctuaries, the hidden rooms and the loops are drawn among the rooms of the first release only:
# a room added since would shift every draw after it.
parent, depth = {"seuil": None}, {"seuil": 0}
stack = ["seuil"]
while stack:
    r = stack[-1]
    opts = sorted(n for n in adj[r] if n not in parent and n != "antre" and age[n] == 0)
    if not opts:
        stack.pop()
        continue
    n = random.choice(opts)
    parent[n], depth[n] = r, depth[r] + 1
    stack.append(n)
children = {}
for n, p in parent.items():
    if p:
        children.setdefault(p, []).append(n)


def subtree(r):
    out, todo = set(), [r]
    while todo:
        x = todo.pop()
        out.add(x)
        todo += children.get(x, [])
    return out


def horizontal(a, b):
    return any(ca[1] == cb[1] for ca, cb in pairs[frozenset((a, b))])


# The den: a leaf behind the deepest of its side neighbours, by a door.
side = [n for n in adj["antre"] if horizontal(n, "antre") and age[n] == 0]
den_parent = max(sorted(side), key=lambda n: depth[n])
parent["antre"], depth["antre"] = den_parent, depth[den_parent] + 1
children.setdefault(den_parent, []).append("antre")

# The sanctuaries: the Dash on the open route, the Triple saut behind a crystal wall.
plain = [r for r in parent if r not in ("seuil", "antre")]
dash_room = min(sorted(plain), key=lambda r: (abs(depth[r] - 9), r))
gates = []  # child rooms whose link to their parent is a crystal wall (the Dash breaks it)
for r in sorted(plain, key=lambda r: (-len(subtree(r)), r)):
    if len(gates) >= 6:
        break
    if depth[r] < 4 or len(subtree(r)) < 3 or dash_room in subtree(r) or not horizontal(r, parent[r]):
        continue
    if any(abs(depth[r] - depth[g]) < 4 and (r in subtree(g) or g in subtree(r)) for g in gates):
        continue
    gates.append(r)
assert gates, "no crystal wall"
inside = sorted(x for x in subtree(gates[0]) if x != gates[0] and x != "antre")
triple_room = max(inside, key=lambda r: (depth[r], r)) if inside else gates[0]


def zone(r):
    """The crystal wall a room is behind (None: the open route)."""
    while r:
        if r in gates:
            return r
        r = parent[r]
    return None


# Hidden rooms: leaves of the tree, by a door (secret wall) or from above (false floor).
leaves = sorted(r for r in plain if not children.get(r) and r not in (dash_room, triple_room))
hidden = []
for r in sorted(leaves, key=lambda r: random.random()):
    if len(hidden) >= 11:
        break
    p = parent[r]
    if horizontal(r, p) or any(ca[1] < cb[1] for ca, cb in [(a, b) if room_of[a] == p else (b, a) for a, b in pairs[frozenset((r, p))]]):
        hidden.append(r)

links = {frozenset((r, p)) for r, p in parent.items() if p}
# A few loops, never into a hidden room, the den or across a crystal wall.
for k in sorted(pairs, key=lambda k: sorted(k)):
    a, b = sorted(k)
    if age[a] or age[b] or k in links or {a, b} & ({"antre", "seuil"} | set(hidden)) or zone(a) != zone(b):
        continue
    if random.random() < 0.14:
        links.add(k)

way = {}
for k in links:
    a, b = tuple(k)
    way.setdefault(a, set()).add(b)
    way.setdefault(b, set()).add(a)


def near(r, steps):
    """The rooms within `steps` passages of r."""
    seen, edge = {r}, {r}
    for _ in range(steps):
        edge = {n for x in edge for n in way.get(x, ())} - seen
        seen |= edge
    return seen


# A balise within three rooms of any room: a fall never costs a long walk back.
balises = {"seuil", dash_room, triple_room, den_parent}
for r in sorted(plain, key=lambda r: (depth[r], r)):
    if r not in hidden and not near(r, 3) & balises:
        balises.add(r)


# -------------------------------------------------------------------------------------------------------- geometry
def cell_box(c):
    cx, cy = c
    x0, y0 = cx * CW, cy * CH
    return x0, y0, x0 + CW, y0 + CH  # interior: [x0 + 2, x1) x [y0 + 2, y1); the floor's top is y1


class Room:
    def __init__(self, rid):
        self.id = rid
        cs = cells_of[rid]
        self.x0 = min(c[0] for c in cs) * CW
        self.y0 = min(c[1] for c in cs) * CH
        self.x1 = (max(c[0] for c in cs) + 1) * CW
        self.y1 = (max(c[1] for c in cs) + 1) * CH
        self.X0, self.Y0, self.F = self.x0 + 2, self.y0 + 2, self.y1  # interior left, top, floor
        self.cases = (self.x1 - self.x0) // CW, (self.y1 - self.y0) // CH  # its size in cells: across, up
        self.taken = []
        self.doors = []   # (side "w"/"e", the row it stands on: the bottom of its cell)
        self.holes = []   # (hx, "n"/"s")
        self.own = 0, 0   # how many of these doors and holes it was released with: those added since come after
        self.tard = []    # 2.237: the doors cut in a later release than the room's own (room_nuages keeps its sea there)
        self.puits_tard = []  # 2.239: and the holes cut since in its floor (mer_tard opens their wells)
        self.view = (self.x0, self.y0, self.x1 + 2, self.y1 + 2)  # what the camera keeps to: the room and its walls
        self.balise = None  # its balise's column, if it has one
        # A room built by a type of the catalogue (outremonde_salles.py): its card, its end, its proofs, where no decor goes.
        self.fiche, self.reussie, self.preuves, self.calmes = None, None, {"preuves": [], "sans": []}, []
        self.objets, self.evenements = [], []  # and what it is made of
        self.posees = None  # a plain room once laid: (type, box in tiles, patrol in tiles) of all it holds, for the passages added since
        self.empreinte = None  # 2.219: a type rebuilt keeps the place its first version took (outremonde_salles._ombre)
        self.pris = None  # and what it takes now: its garnish keeps off that
        self.ombre = []  # and what it laid: its neighbours are garnished as before

    def free(self, x0, y0, x1, y1):
        if x0 < self.X0 or x1 > self.x1 or y0 < self.Y0 or y1 > self.F:
            return False
        return all(x1 <= a or x0 >= c or y1 <= b or y0 >= e for a, b, c, e in self.taken)

    def take(self, x0, y0, x1, y1):
        self.taken.append((x0, y0, x1, y1))


rooms = {r: Room(r) for r in cells_of}


FORM_SHARDS, FORM_PASSAGES = outremonde_formes.livres()
SECRET_SHARDS = outremonde_secrets.eclats()  # 2.240: those of the nooks a form reaches, laid again after the rooms
# 2.209 : les éclats des recoins de la passe Garnir, livrés (écrit avec outremonde_kept.txt) : Garnir les pose à nouveau à la
# même place, ils ne sont donc pas dus au sol d'une salle refaite (owed), comme ceux des cages des formes.
GARNIS_FILE = os.path.join(ROOT, "tools", "levelgen", "outremonde_garnis.txt")
GARNIS = set(open(GARNIS_FILE, encoding="utf-8").read().split()) if os.path.exists(GARNIS_FILE) else set()


def places(R):
    """The columns [a, b) of a room, from its left edge, that what is delivered stands on: the chests, the keys, the shop, the
    cages and the mouths of the forms' passages."""
    x0 = R.x0 - SEUIL[0] * CW
    return outremonde_om_objets.places(R.id) + [(a - x0, b - x0) for x, y, a, b in FORM_PASSAGES
                                                if room_of.get((int(x // T) // CW + SEUIL[0], (int(y // T) - 1) // CH + SEUIL[1])) == R.id]


def hits(R, x0, x1):
    """Columns [x0, x1) touch one of these places."""
    return any(x0 < R.x0 + b and R.x0 + a < x1 for a, b in places(R))


# The links: doors in a cell's left wall, holes in a cell's ceiling (hole x shared by both rooms).
door_cut = {}   # cell -> ("open" / "secret" / "crystal", the row the door stands on)
RECOIN_DEPUIS = 3  # 2.202 : les salles ordinaires de cette livraison et des suivantes (celles livrées ne bougent pas)
# 2.202 : les salles ordinaires livrées avant reçoivent aussi leur recoin, là où un mur est libre du sol au plafond. Écrits ici à
# cette livraison (comme LIVRES), jamais modifiés ensuite : les passages des livraisons suivantes n'y percent rien (passe).
RECOINS_ANCIENS = [('r-10_1', 'w'), ('r-10_4', 'w'), ('r-1_0', 'w'), ('r-1_10', 'w'), ('r-1_11', 'e'), ('r-1_2', 'e'), ('r-1_3', 'e'), ('r-1_4', 'e'), ('r-2_0', 'e'), ('r-2_1', 'e'), ('r-2_13', 'w'), ('r-2_2', 'e'), ('r-2_4', 'e'), ('r-3_3', 'w'), ('r-3_4', 'e'), ('r-4_13', 'w'), ('r-4_2', 'e'), ('r-4_3', 'e'), ('r-4_5', 'w'), ('r-5_9', 'w'), ('r-6_1', 'e'), ('r-6_10', 'w'), ('r-7_1', 'e'), ('r-7_5', 'w'), ('r0_1', 'e'), ('r0_10', 'e'), ('r0_2', 'e'), ('r0_4', 'w'), ('r0_6', 'w'), ('r10_3', 'e'), ('r10_4', 'e'), ('r10_7', 'e'), ('r10_8', 'e'), ('r1_2', 'w'), ('r1_4', 'e'), ('r2_13', 'e'), ('r2_2', 'w'), ('r2_4', 'e'), ('r2_5', 'e'), ('r2_7', 'e'), ('r3_0', 'e'), ('r3_2', 'e'), ('r3_3', 'w'), ('r3_5', 'e'), ('r4_1', 'w'), ('r4_2', 'w'), ('r4_5', 'e'), ('r5_4', 'e'), ('r5_5', 'w'), ('r6_0', 'w'), ('r6_3', 'w'), ('r7_13', 'e'), ('r8_11', 'e')]  # 2.202.0 ; [(salle, côté "w" / "e"), ...] ; None : pas encore livrés, tirés à la fin et affichés


def bande(R, side):
    """La bande d'un recoin, du plafond au sol : la cheminée (3), son pilier (1), le recoin jusqu'à son faux mur (9)."""
    return (R.X0, R.Y0, R.X0 + 10, R.F) if side == "w" else (R.x1 - 10, R.Y0, R.x1, R.F)


def touche_bande(b, z):
    return z[0] < b[2] and b[0] < z[2] and z[1] < b[3] and b[1] < z[3]
hole_cut = {}   # cell -> (hx, "open" / "secret")

def dessous(R, side, sol):
    """The next door or the floor under a door on row `sol` of this side."""
    return min([s for c, s in R.doors if c == side and s > sol] + [R.F])


def arrivee(R):
    """2.212, le mode admin de la pause (docs/OUTREMONDE_VOYAGE.md « Mode admin ») : où Nova pose les pieds quand on l'y
    téléporte (px du fichier) — sur le seuil d'une porte de côté, deux tuiles dedans ; sans porte, à côté d'un trou."""
    sol = R.F - (LEVE if region(R.id) == "nuages" else 0)  # 2.238: in the Nuages, on the cloud over the black hole
    for side, s in sorted(R.doors):
        return [round(((R.X0 + 2.5) if side == "w" else (R.x1 - 4.5)) * T), seuil(R, s) * T]
    for hx, way in sorted(R.holes):
        x = hx - 2.5 if way == "s" and hx - 3 >= R.X0 else hx + HOLE_W + 2.5 if way == "s" else hx + HOLE_W / 2
        return [round(x * T), sol * T]
    return [round((R.X0 + R.x1 - 2) / 2 * T), sol * T]


def seuil(R, sol):
    """2.238: where Nova's feet are in this door of the room (seuil_porte)."""
    return seuil_porte(NUAGES if region(R.id) == "nuages" else 0, sol)


def porte(R, side, sol):
    """What the passage of a door keeps free: before it, and its stair down the wall when it is above the floor."""
    low = dessous(R, side, sol)
    return ((R.X0 if side == "w" else R.x1 - 7), sol - DOOR_H - 2, (R.X0 + 7 if side == "w" else R.x1),
            low - DOOR_H - 2 if (side, low) in R.doors and low > sol else low)


def trou(R, x, way):
    """What a hole keeps free: its stair, all the way up, in the lower room; the place of its trapdoor in the upper one."""
    return (x - 6, R.Y0, x + HOLE_W + 7, R.F) if way == "n" else (x - 3, R.F - 6, x + HOLE_W + 3, R.F)


_recoins_livres = {}
_formes_livrees = []


def formes_livrees():
    """The objects and the boxes of the passages of the forms delivered (outremonde_formes_livres.txt), in tiles of the world
    (x, y, w, h): no hidden room hung on (accrocher_cachee) draws its walls over them."""
    if not _formes_livrees and os.path.exists(outremonde_formes.LIVRES):
        with open(outremonde_formes.LIVRES, encoding="utf-8") as f:
            livre = json.load(f)
        ox, oy = SEUIL[0] * CW * T, SEUIL[1] * CH * T
        _formes_livrees.extend(((x + ox) / T, (y + oy) / T, w / T, h / T) for x, y, w, h in
                               [o["rect"] for o in livre.get("objects", ())] + [q["rect"] for q in livre.get("passages", ())])
        _formes_livrees.append((0, 0, 0, 0))  # read once, even with nothing in it
    return _formes_livrees


def recoins_livres(rid):
    """The objects of the recoins delivered in a room (outremonde_secrets_livres.txt), in tiles of the world: what no passage
    added since may take."""
    if not _recoins_livres:
        _recoins_livres[None] = []
        for r, items in outremonde_secrets._charger().get("salles", {}).items():
            _recoins_livres[r] = [((x + ox) / T, (y + oy) / T, w / T, h / T) for item in items for o in item["objets"]
                                  for x, y, w, h in [o["rect"]]]
    return _recoins_livres.get(rid, ())


def passe(R, zone, born=0):
    """A passage added since may take this zone of a room already there. Built by a type: the zone is free. A plain room
    laid before (R.posees) changes by its passage only, and nothing of it goes nor moves: the zone holds only what Nova
    passes through (branches, shards, orbs: they stay, the stair comes beside them). Otherwise the place is refused. After
    the release of the recoins (RECOINS_ANCIENS), never in the wall's band of a recoin delivered."""
    if born > RECOIN_DEPUIS and any(r == R.id and touche_bande(bande(R, c), zone) for r, c in RECOINS_ANCIENS or ()):
        return False
    if born >= len(DELIVERED) and any(x < zone[2] + 1 and zone[0] - 1 < x + w and y < zone[3] + 1 and zone[1] - 1 < y + h for x, y, w, h in recoins_livres(R.id)):
        return False  # 800 salles par région: a recoin delivered (outremonde_secrets_livres.txt) stays clear (the passages
        # delivered with it are where they were)
    if R.fiche:
        return R.free(*zone)
    if R.posees is None:  # of this very release: laid with its passages
        return True
    a, b, c, e = zone
    # 2.237: the black hole of a Mer de nuages room gives way to a door's landing (mer_tard): nothing of the room moves.
    mer = ("black_hole",) if region(R.id) == "nuages" else ()
    return not any(x < c and a < x + w and y < e and b < y + h for t, (x, y, w, h), _ in R.posees if t not in ("oneway", "shard", "health_orb") + mer)


def colonnes(low, born):
    """The columns a hole in this cell's ceiling may take: (the best ones, all of them)."""
    lo, hi = rooms[room_of[low]], rooms[room_of[(low[0], low[1] - 1)]]
    x0 = low[0] * CW
    used = [h for h, _ in lo.holes + hi.holes]
    cols = list(range(x0 + 14, x0 + CW - 20))
    xs = [x for x in cols if all(abs(x - u) >= 22 for u in used)] or cols
    # Added since: beside the places of what was delivered before it, beside all that a type has built.
    for R, way in (lo, "n"), (hi, "s"):
        if age[R.id] < born:
            xs, cols = ([x for x in some if not hits(R, trou(R, x, way)[0], trou(R, x, way)[2])
                         and passe(R, trou(R, x, way), born)] for some in (xs, cols))
    return xs, cols


def cotes(p):
    """A door between two cells side by side: (left cell, right cell, its row)."""
    left, right = sorted(p)
    return left, right, (left[1] + 1) * CH


def possibles(k, born):
    """The pairs of cells where a passage added since fits between two rooms. Built by a type, a room never moves."""
    def fits(p):
        if p[0][1] != p[1][1]:
            return any(colonnes(max(p, key=lambda c: c[1]), born))
        left, right, sol = cotes(p)
        return all(age[R.id] >= born or passe(R, porte(R, side, sol), born) for R, side in ((rooms[room_of[left]], "e"), (rooms[room_of[right]], "w")))
    return [p for p in pairs[k] if fits(p)]


def relier(k):
    """Cuts the door or the hole of a link."""
    a, b = sorted(k)
    born = max(age[a], age[b])  # the release the link came with
    cand = possibles(k, born) if born else pairs[k]
    hz = [p for p in cand if p[0][1] == p[1][1]]
    rnd = random if born == 0 else random.Random("outremonde 2191 lien %s %s" % (a, b))  # added since: its own draws
    ca, cb = rnd.choice(hz if hz else cand)
    child = a if parent.get(a) == b else b if parent.get(b) == a else None
    secret = child in hidden
    if ca[1] == cb[1]:
        left, right, sol = cotes((ca, cb))
        if born >= HAUT_DEPUIS and min(age[a], age[b]) >= HAUT_DEPUIS and rnd.random() < 0.5:
            sol -= HAUT  # son palier et son escalier le long du mur : reserve_links
        door_cut[right] = ("crystal" if child in gates else "secret" if secret else "open", sol)
        for R, side in (rooms[room_of[left]], "e"), (rooms[room_of[right]], "w"):
            if R.fiche:  # already built: the next link sees this one
                R.take(*porte(R, side, sol))
            elif R.posees is not None:
                a, b, c, e = porte(R, side, sol)
                R.posees.append(("passage", (a, b, c - a, e - b), 0))
            R.doors.append((side, sol))
            if age[R.id] < born:
                R.tard.append((side, sol))
    else:
        low = ca if ca[1] > cb[1] else cb
        up = cb if low == ca else ca
        lo, hi = rooms[room_of[low]], rooms[room_of[up]]
        xs, cols = colonnes(low, born)
        hx = rnd.choice(xs or cols)
        hole_cut[low] = (hx, "secret" if secret and room_of[low] == child else "open")
        lo.holes.append((hx, "n"))
        hi.holes.append((hx, "s"))
        if age[hi.id] < born:
            hi.puits_tard.append(hx)
        for R, way in (lo, "n"), (hi, "s"):
            if R.fiche:  # already built: the next link sees this one
                R.take(*trou(R, hx, way))
            elif R.posees is not None:
                a, b, c, e = trou(R, hx, way)
                R.posees.append(("passage", (a, b, c - a, e - b), 0))
    for r in k:
        if age[r] == born:
            rooms[r].own = len(rooms[r].doors), len(rooms[r].holes)


for k in sorted(links, key=sorted):
    relier(k)


def coudre(r, p, release):
    """The couture between two files: instead of a hole, a pipe standing on the floor of each room, at the same column
    (the place a hole would take: free in the room above). Down on one, Nova comes out of the other, in the other file."""
    rnd = random.Random("outremonde 2191 couture %s %s" % tuple(sorted((r, p))))
    up, low = rnd.choice([c for c in possibles(frozenset((r, p)), release) if c[0][1] != c[1][1]])
    up, low = (up, low) if up[1] < low[1] else (low, up)
    assert fichier_de(room_of[low]) == fichier_de(room_of[up]) + 1, "a couture goes from a file to the next one, downward"
    xs, cols = colonnes(low, release)
    hx = rnd.choice(xs or cols)
    for R in rooms[room_of[up]], rooms[room_of[low]]:
        R.holes.append((hx, "s"))  # the floor kept free there, as above a trapdoor; no hole is cut (hole_cut)
        R.couture = hx  # ... and not a passage: the proofs go room by room, file by file (K.passages)
    cousus[fichier_de(room_of[low])] = (room_of[up], room_of[low], hx)


_gardes = []  # the places named by the saves (frozen), in tiles of the world


def sol_libre(R, release):
    """The columns of a room's floor (its lowest cells) where a couture's pipe stands, the floor kept free over it."""
    bas = max(y for _, y in cells_of[R.id])
    used = [h for h, _ in R.holes]
    tout = [x for cx, cy in cells_of[R.id] if cy == bas for x in range(cx * CW + 14, cx * CW + CW - 20)]
    xs = [x for x in tout if all(abs(x - u) >= 22 for u in used)] or tout
    if age[R.id] < release:  # a room already there: beside what it holds
        xs = [x for x in xs if not hits(R, trou(R, x, "s")[0], trou(R, x, "s")[2]) and passe(R, trou(R, x, "s"), release)]
        # and never by what a save names (a shard, a chest of the sky on its cloud): what the pipe takes away would be lost
        if not _gardes:
            for k in frozen:
                px, py = k.split("_")[-2:]
                _gardes.append(((float(px) + ox) / T, (float(py) + oy) / T))
        y0, y1 = bas * CH + CH - 24, bas * CH + CH  # its floor and what stands over it (a cloud floats 6 tiles up)
        gardes = [gx for gx, gy in _gardes if y0 <= gy <= y1]
        xs = [x for x in xs if not any(x - 8 <= g <= x + HOLE_W + 8 for g in gardes)]
    return xs


def coudre_loin(rangee, release):
    """800 salles par région: the band whose first row is `rangee` is reached by a couture from afar: a room of its first
    row (the entry) gets a pipe, and a room of the region it hangs on (ACCROCHES), a halte if one has the place, the other.
    Returns the entry, its host, or None while no room of that region has the place."""
    rnd = random.Random("outremonde couture lointaine %d" % rangee)
    entrees = sorted(r for r in cells_of if cells_of[r][0][1] == rangee and r not in parent and sol_libre(rooms[r], release))
    hotes = sorted(r for r in parent if r != "seuil" and region(r) == ACCROCHES[rangee] and r not in ["antre", *ARENES] + hidden
                   and sol_libre(rooms[r], release))
    if not entrees or not hotes:
        return None
    haltes = [r for r in hotes if r in balises]
    p = rnd.choice(haltes or hotes)
    r = entrees[len(entrees) // 2]
    hp, hr = rnd.choice(sol_libre(rooms[p], release)), rnd.choice(sol_libre(rooms[r], release))
    for R, hx in (rooms[p], hp), (rooms[r], hr):
        R.holes.append((hx, "s"))  # the floor kept free there, as for any couture
        R.couture = hx
    cousus[fichier_de(r)] = (p, r, (hp, hr))
    return r, p


def pousser(release):
    """The world grew: each room of this release hangs on a room already there (never a hidden one nor the den: dead
    ends), by a draw of its own. (The grand monde: the hosts of a room are drawn again only when a room beside it, or beside
    its host, has just been laid, or a couture made: the same rooms as drawing them all again at each room, in a time
    that grows with the rooms rather than with their square.)"""
    todo = set(r for r in cells_of if age[r] == release)

    def hotes(r, halte):  # a couture opens in a halte (a balise room: no ambush) if one is there, else anywhere
        return sorted(n for n in adj.get(r, ()) if n in parent and n not in ["antre", *ARENES] + hidden
                      and (fichier_de(n) == fichier_de(r) or (fichier_de(r) not in cousus and (n in balises or not halte)))
                      and (r not in ARENES or horizontal(n, r))  # by a door on its side: the arena's landing
                      and possibles(frozenset((n, r)), release))
    cache, pret, sale = {}, {True: set(), False: set()}, set(todo)
    while todo:
        for q in sale & todo:
            cache[q, True] = hotes(q, True)
            cache[q, False] = cache[q, True] or hotes(q, False)
            for h in True, False:
                (pret[h].add if cache[q, h] else pret[h].discard)(q)
        sale = set()
        halte = bool(pret[True])
        loin = sorted(a for a in ACCROCHES if a not in _loin_faits and any(cells_of[q][0][1] == a for q in todo))
        if not pret[halte] and loin:  # all else laid: the next band reached from afar
            _loin_faits.add(loin[0])
            lien = coudre_loin(loin[0], release)
            if lien:
                r, p = lien
                parent[r], depth[r] = p, depth[p] + 1
                children.setdefault(p, []).append(r)
                links.add(frozenset((r, p)))
                way.setdefault(r, set()).add(p)
                way.setdefault(p, set()).add(r)
                todo.remove(r)
                pret[True].discard(r)
                pret[False].discard(r)
                balises.add(r)  # the room below a couture is a halte
                sale |= set(todo) & ({q for q in todo if fichier_de(q) == fichier_de(r)} | adj.get(r, set()))
            continue
        if not pret[halte]:
            sys.exit("no way into %s: a room added must touch a room that is neither hidden nor the den, and that has the place\n"
                     "for a passage. Nothing was written." % ", ".join(sorted(todo)))
        r = min(pret[halte])
        p = random.Random("outremonde 2191 pousse " + r).choice(cache[r, halte])
        parent[r], depth[r] = p, depth[p] + 1
        children.setdefault(p, []).append(r)
        links.add(frozenset((r, p)))
        way.setdefault(r, set()).add(p)
        way.setdefault(p, set()).add(r)
        if fichier_de(r) != fichier_de(p):
            coudre(r, p, release)
            sale |= {q for q in todo if fichier_de(q) in (fichier_de(r), fichier_de(p))}
        else:
            relier(frozenset((r, p)))
        todo.remove(r)
        pret[True].discard(r)
        pret[False].discard(r)
        sale |= adj.get(r, set()) | adj.get(p, set())
        if r not in ARENES and (r in (c[1] for c in cousus.values()) or not near(r, 3) & balises):
            balises.add(r)  # the room below a couture is a halte: a balise on each side


# 2.238, the player's rule (« le sol n'est pas un vrai trou noir ») : in the Mer de nuages the black hole goes from wall to
# wall. What stood on the floor stands on a cloud LEVE tiles up, just over the black hole: the landing of a door at floor
# level (its sill in the wall raised as much), the foot of a stair, a balise, the pipe of the couture. Only the trapdoor of
# a hole in the floor keeps its well through the black hole (a cloud as wide as the hole: Down + Jump to go through).
LEVE = 3


def seuil_porte(cy, sol):
    """Where Nova's feet are in a door of a cell of row cy standing on row sol: in the Nuages, a door at the bottom of its
    cell (a floor's level: every row a multiple of CH) has its sill LEVE tiles up; a raised door (HAUT) stays as it is."""
    return sol - LEVE if region_du_rang(cy) == "nuages" and sol % CH == 0 else sol


def murs():
    """Walls, ceilings, the rock of the empty cells, the world's border."""
    global ROCK, BRANCH
    for cy in range(GY):
        ROCK, BRANCH = matiere(cy)  # 2.235 : les bancs de nuage de la Mer de nuages ; 2.239 : les grès, les scories
        for cx in range(GX):
            x0, y0, x1, y1 = cell_box((cx, cy))
            del _cachee_murs[:]
            r = room_of.get((cx, cy)) or _CACHEE_DE.get((cx, cy))
            if not r:
                L.solid(x0, y0, x1, y1, ROCK, deco=False)
                continue
            if r in CACHEES:  # the rock it took had this number: the next objects keep theirs; its walls, ids of its own
                L._next += 1
                _cachee_murs.append(r)
            if room_of.get((cx - 1, cy)) != r:
                cut, sol = door_cut.get((cx, cy), (None, y1))
                if cut:
                    haute, sol = sol < y1, seuil_porte(cy, sol)  # 2.238 : aux Nuages, une porte au sol a son seuil sur le palier
                    L.solid(x0, y0, x0 + 2, sol - DOOR_H, ROCK, deco=False)
                    if haute:  # une porte haute : le mur reprend dessous
                        L.solid(x0, sol, x0 + 2, y1, ROCK, deco=False)
                    elif sol < y1:  # 2.238 : son appui, un id à lui (les numéros des objets suivants ne changent pas)
                        L.obj("solid", [x0 * T, sol * T, 2 * T, (y1 - sol) * T], "terrain", {"material": ROCK, "decorTop": False},
                              oid="appui_%d_%d" % (cx, cy))
                    if cut == "secret":
                        L.fake_wall(x0, sol - DOOR_H, x0 + 2, sol, ROCK)
                    elif cut == "crystal":
                        L.gate(x0, sol - DOOR_H, 2, DOOR_H, "dash")
                else:
                    L.solid(x0, y0, x0 + 2, y1, ROCK, deco=False)
            hole = hole_cut.get((cx, cy))
            if hole:
                hx, kind = hole
                L.solid(x0, y0, hx, y0 + 2, ROCK)
                L.solid(hx + HOLE_W, y0, x1, y0 + 2, ROCK)
                if kind == "secret":
                    L.fake_wall(hx, y0, hx + HOLE_W, y0 + 2, ROCK)
                else:
                    L.oneway(hx, hx + HOLE_W, y0, BRANCH)
            elif room_of.get((cx, cy - 1)) != r:
                L.solid(x0, y0, x1, y0 + 2, ROCK)
    del _cachee_murs[:]
    for k, (y0, y1) in enumerate(bandes()):  # each file its right border and the floor under its last row
        ROCK, BRANCH = matiere(y0 // CH)
        L.solid(GX * CW, y0, W, y1, ROCK, deco=False)
        force[L.solid(0, y1 - 2, W, y1, ROCK)] = k  # in the band of the next file's ceiling: the file above's own floor
    ROCK, BRANCH = RACINE


force = {}  # id -> the file it goes in, whatever its place


def bandes():
    """The rows (tiles) of each file, top and bottom: two files share the wall between them."""
    tops = [0] + [c * CH for c in COUPES]
    return [(y0, (COUPES[k] * CH if k < len(COUPES) else GY * CH) + 2) for k, y0 in enumerate(tops)]


# ---------------------------------------------------------------------------------------------------------- content
# The region's own creatures (tools/contentgen/outremonde.py). The lists may change freely: enemy_kind draws the same.
GROUND_EASY = ["bogue", "radicelle"]
GROUND_HARD = ["akene", "akene", "souchard", "marcotte", "souchard", "bogue"]
FLYING = ["samarelle", "phyllie"]
RARES = [("lumignon", 20), ("baliveau", 30), ("couvain", 40)]  # (espèce des Racines, profondeur d'où on la croise)
# 2.223 : les ronces, à partir de la profondeur 10, une créature sur trois de celles-ci. Pendant la construction la créature
# tirée reste elle-même (un Ronce : sa boîte, ses tirages, ses contrôles) ; poser_ronces la change en ronce, à sa place,
# une fois le monde posé : rien d'autre ne bouge dans le monde.
RONCES = {"bogue": "epinette", "akene": "epinette", "souchard": "ronceau", "marcotte": "ronceau", "samarelle": "murelle",
          "phyllie": "murelle"}
poses_nouvelles = {}  # ce que poser_ronces a posé, par espèce
_rangs = {}  # enemy_kind ne connaît que sa salle : le rang de la créature dans la salle sert de clé


class Ronce(str):
    """Le nom de la créature tirée ; `.ronce`, celui de la ronce qui prendra sa place."""


# 2.225 : la troisième vague. De la même clé, une autre part : plus loin du Seuil (la profondeur de chacune), une créature
# sur trois de celles qui ne deviennent pas ronces devient l'une de celles-ci (la première, la deuxième de sa liste). Les
# ronces de la 2.223 restent où elles sont ; la nouvelle prend sa place de la même façon (poser_ronces).
# 2.227 : la quatrième vague. Les places 0 et 1 restent celles de la troisième ; la part qui n'en avait aucune (b == 2) se
# partage en trois (places 2, 3, 4) par une autre part de la même clé : aucune créature posée avant ne change.
# 2.231 : la cinquième vague prend les places 2 à 4 restées libres (de la même part b == 2) : rien de posé ne change.
# Sur les espèces qu'on croise souvent (la Radicelle et le Lumignon sont trop rares loin du Seuil).
# 2.236 : les montures de l'Outremonde (tools/contentgen/outremonde.py, montures()) prennent des places restées libres,
# une sur neuf de leur espèce (environ 70 chacune) : le Cerfrêne la troisième de l'Aubier, le Grimpaud sa quatrième, la
# Cirrelle la cinquième de la Samarelle, loin du Seuil (la Samarelle est partout). ("", 999) : une place laissée libre.
NOUVELLES = {"radicelle": [("glandin", 4), ("ortille", 2)],
             "bogue": [("strobile", 16), ("glandin", 10), ("bardane", 14), ("virevolte", 12), ("grillonne", 10)],
             "aubier": [("crosselle", 12), ("", 999), ("cerfrene", 8), ("grimpaud", 10)],
             "akene": [("chardonne", 15), ("gousset", 12), ("bulbille", 14), ("impatiente", 6), ("drageonne", 12)],
             "marcotte": [("morillon", 15), ("lierrette", 18), ("belladone", 10), ("cuscute", 16)],
             "souchard": [("tracante", 20), ("ecussonne", 22), ("noyelle", 20), ("nepenthe", 16)],
             "lumignon": [("vesseloup", 25), ("resinelle", 24)],
             "baliveau": [("rossolis", 32)],
             "samarelle": [("lucelle", 14), ("eventaille", 22), ("meandrine", 16), ("bourdonne", 20), ("cirrelle", 55)],
             "phyllie": [("cetoine", 12), ("pollinelle", 20), ("libelline", 14), ("brumille", 24), ("guepine", 18)]}


def ronce(kind, dp, *cle):
    """`kind`, ou un Ronce, selon une clé fixe de sa place (salle et position)."""
    h = zlib.crc32(repr(cle).encode())
    if dp >= 10 and kind in RONCES and h % 3 == 0:
        r = Ronce(kind)
        r.ronce = RONCES[kind]
        return r
    nouvelles = NOUVELLES.get(kind, [])
    b = h // 3 % 3
    if b == 2:
        b += h // 9 % 3
    if b < len(nouvelles) and dp >= nouvelles[b][1]:
        r = Ronce(kind)
        r.ronce = nouvelles[b][0]
        return r
    return kind


def poser_ronces(objets):
    """Chaque Ronce devient sa ronce (ou sa créature de la troisième vague) : même pied, même milieu, sa boîte à elle."""
    n = 0
    # 2.227 : une boîte plus haute ne doit pas recouvrir un coffre, un objet ou un marchand ; sinon la créature reste.
    garde = [o["rect"] for o in objets if o.get("type") in TRESORS]
    for o in objets:
        k = o.get("props", {}).get("enemy")
        if isinstance(k, Ronce):
            x, y, w, h = o["rect"]
            nw, nh = enemy_size(k.ronce)
            r = [x + w / 2 - nw / 2, y + h - nh, nw, nh]
            if any(r[0] < g[0] + g[2] and g[0] < r[0] + r[2] and r[1] < g[1] + g[3] and g[1] < r[1] + r[3] for g in garde):
                o["props"]["enemy"] = str(k)
                continue
            o["rect"] = r
            o["props"]["enemy"] = k.ronce
            n += 1
            poses_nouvelles[k.ronce] = poses_nouvelles.get(k.ronce, 0) + 1
    return n


def enemy_kind(r, flying=False):
    deep = depth.get(r, 0) > 7
    state = random.getstate()
    # 2.201: the Aubier in the deep rooms of release 2 and later; the draws of the rooms released before do not change
    hard = GROUND_HARD + ["aubier"] if age.get(r, 0) >= 2 else GROUND_HARD
    kind = random.choice(FLYING if flying else hard if deep else GROUND_EASY)
    _rangs[r] = _rangs.get(r, 0) + 1
    kind = ronce(kind, depth.get(r, 0), r, _rangs[r])
    random.setstate(state)
    random.randrange(4 if deep and not flying else 2)  # as the lists of the first release drew: other creatures move no shard
    return kind


def foe(R, kind, x, y_ground, patrol_tiles):
    """An enemy, unless it could reach the room's balise (the longest attack: 16 tiles): Nova comes back there."""
    if R.balise is None or abs(x - R.balise) >= patrol_tiles + 18:
        L.enemy(kind, x, y_ground, patrol_tiles=patrol_tiles)


def reserve_links(R, late=False):
    """Keeps the doors' passages, the holes and the stairs free; builds the stairs: of the links the room was released
    with, or (late) of those added since."""
    n, m = R.own
    doors, holes = (R.doors[n:], R.holes[m:]) if late else (R.doors[:n], R.holes[:m])
    if doors + holes and late:  # laid out again: nothing where what is delivered stands
        for a, b in places(R):
            R.take(R.x0 + a, R.F - 6, R.x0 + b, R.F)
    for side, sol in doors:
        R.take(*porte(R, side, sol))
        if sol < R.F:  # above the floor: its landing, then a stair down the wall
            haut = seuil(R, sol)  # 2.238: in the Nuages, from its sill raised (a door at the floor of the room beside)
            rise = dessous(R, side, sol) - haut
            n = -(-rise // 3)
            for i in range(n):
                w = 5 if i else 7
                x = R.X0 if side == "w" else R.x1 - w
                L.oneway(x, x + w, round(haut + rise * i / n), BRANCH)
    for hx, way in holes:
        R.take(*trou(R, hx, way))
        if way == "s":
            continue
        # The stair: zigzag sub-platforms from the floor, the last three one above the other under the hole.
        rise = R.F - (R.Y0 + 1)
        n = -(-rise // 3)
        for i in range(1, n + 1):
            y = round(R.F - rise * i / n)
            if i > n - 3:
                L.oneway(hx, hx + HOLE_W, y, BRANCH)
            elif i % 2:
                L.oneway(hx - 5, hx + 1, y, BRANCH)
            else:
                L.oneway(hx + 5, hx + 11, y, BRANCH)


def floor_spots(R, w):
    """Floor columns [x, x + w) free from the floor up to 6 tiles."""
    return [x for x in range(R.X0 + 2, R.x1 - w - 2) if R.free(x, R.F - 6, x + w, R.F)]


def espaces(rng, xs, n, gap=2):
    """Up to n of xs (floor_spots: neighbouring columns) drawn at random, gap tiles apart at least (a creature is a tile
    wide or less): never two creatures on top of each other."""
    pris = []
    for x in rng.sample(xs, len(xs)):
        if len(pris) == n:
            break
        if all(abs(x - p) >= gap for p in pris):
            pris.append(x)
    return pris


_e = espaces(random.Random(1), list(range(30)), 6, 3)  # six picks block 30 columns at most: always six, never closer than 3
assert len(_e) == 6 and all(abs(a - b) >= 3 for k, a in enumerate(_e) for b in _e[:k])


def shards_over(x0, x1, y, n):
    if n == 1 or x1 - x0 <= 1:  # a line of no length (a narrow room of a band): one shard, not n in the same place
        L.shard((x0 + x1) / 2, y)
    else:
        L.shards_line(x0 + 0.5, y, x1 - 0.5, y, n)


def tiers(R, top_limit=None, spacing=4):
    """Sous-bois: layers of sub-platforms, each piece within reach of one below (double jump)."""
    below = [(R.X0, R.x1)]
    y = R.F - spacing
    top = top_limit or R.Y0 + 6
    made = []
    while y >= top:
        level = []
        want = random.randint(2, 4)
        for _ in range(12):
            if len(level) >= want:
                break
            w = random.randint(5, 10)
            bx0, bx1 = random.choice(below)
            lo, hi = max(R.X0 + 1, bx0 - w - 2), min(R.x1 - w - 1, bx1 + 2)
            if lo > hi:
                continue
            x = random.randint(lo, hi)
            if R.free(x - 2, y - 3, x + w + 2, y + 1):  # Nova's head room over it (3 tiles), its neighbours apart
                L.oneway(x, x + w, y, BRANCH)
                R.take(x - 2, y - 3, x + w + 2, y + 1)
                level.append((x, x + w))
                made.append((x, x + w, y))
        if not level:
            break
        below = level
        y -= spacing
    return made


def decorate(R):
    first = len(d["objects"])
    flora(L, R.X0, R.x1, R.F, density=0.3)
    vines(L, R.X0 + 1, R.x1 - 1, R.Y0, every=6, kinds=["hanging_vine_short", "hanging_vine_long", "roots", "lantern_pod"])
    L.emitter(R.X0, R.Y0, R.x1, R.F, "fireflies", 1.2)
    for _ in range(2):
        L.light(random.uniform(R.X0 + 6, R.x1 - 6), random.uniform(R.Y0 + 6, R.F - 8), "#7cf0a8", 110, 0.15)
    if R.calmes:  # nothing over a lever (the fireflies are everywhere)
        d["objects"][first:] = [o for o in d["objects"][first:] if o["type"] == "emitter" or not any(
            outremonde_om_objets.touche(o["rect"], z) for z in R.calmes)]


def poser_balise(R):
    xs = floor_spots(R, 8)
    x = min(xs, key=lambda v: abs(v + 4 - (R.X0 + R.x1) / 2))
    sol = R.F - (LEVE if region(R.id) == "nuages" else 0)  # 2.238: in the Nuages, on the cloud of its threshold (room_nuages)
    L.checkpoint(x + 2, sol, "Balise")
    if sol != R.F:  # its name stays the one of the place it was released at, on the floor: the saves name it
        L.data["objects"][-1]["_place"] = [(x + 2) * T - 12, R.F * T - 48, 24, 48]
    L.orb("health_orb", x + 5, sol - 1.5)
    L.data["objects"][-1]["_keep"] = True  # every balise has its own (levelkit.harden)
    R.take(x - 4, R.F - 7, x + 12, R.F)
    R.balise = x + 2


def room_sous_bois(R):
    made = tiers(R)
    for x0, x1, y in sorted(made, key=lambda m: m[2])[:3]:
        shards_over(x0, x1, y - 1.5, min(4, x1 - x0 - 1))
    spots = floor_spots(R, 10)
    if spots:
        x = random.choice(spots)
        foe(R, enemy_kind(R.id), x + 5, R.F, 6)
    if made and random.random() < 0.6:
        x0, x1, y = random.choice(made)
        foe(R, enemy_kind(R.id, flying=True), (x0 + x1) / 2, y - 4, 8)


def room_racines(R):
    """Root masses hanging from the ceiling down to the highest branches, shards under them (a hop from the branch)."""
    made = tiers(R, top_limit=R.F - 16, spacing=4)
    hung, low = 0, R.F - 14  # the feet of the one that flies: under a mass that hangs where it starts
    for x0, x1, y in sorted(made, key=lambda m: (m[2], m[0])):
        w = min(x1 - x0, random.randint(4, 8))
        x = x0 + (x1 - x0 - w) // 2
        if hung < 4 and R.free(x - 4, R.Y0, x + w + 4, y - 3):
            L.solid(x, R.Y0, x + w, y - 4, ROCK)
            R.take(x - 4, R.Y0, x + w + 4, y - 3)
            for vx in range(x, x + w, 2):
                L.decor(random.choice(["hanging_vine_short", "roots", "hanging_vine_long"]), vx + 1, y - 4, "bg_decor", sway=1.5)
            shards_over(x - 0.5, x + w + 0.5, y - 2.5, 3)
            hung += 1
            if x - 1 < (R.X0 + R.x1) / 2 < x + w + 1:
                low = max(low, y - 2)
    for x0, x1, y in made[:2]:
        shards_over(x0, x1, y - 1.5, 2)
    foe(R, enemy_kind(R.id, flying=True), (R.X0 + R.x1) / 2, low, 12)
    spots = floor_spots(R, 10)
    if spots:
        foe(R, enemy_kind(R.id), random.choice(spots) + 5, R.F, 6)


def room_epines(R):
    """Mounds of roots and thorn strips between them, branches above the thorns."""
    x = R.X0 + 8
    while x < R.x1 - 14:
        w = random.randint(4, 8)
        if R.free(x, R.F - 6, x + w + 4, R.F):
            hgt = random.randint(1, 3)
            L.solid(x, R.F - hgt, x + w, R.F, ROCK)
            sx = x + w
            sw = random.randint(2, 3)
            L.spikes(sx, sx + sw, R.F)
            if R.free(sx - 2, R.F - 7, sx + sw + 2, R.F - 4):
                L.oneway(sx - 1, sx + sw + 1, R.F - 5, BRANCH)
                L.shard(sx + sw / 2, R.F - 6.5)
            R.take(x, R.F - 7, x + w + sw + 1, R.F)
            if random.random() < 0.4:
                foe(R, enemy_kind(R.id), x + w / 2, R.F - hgt, 1)
            x += w + sw + random.randint(3, 6)
        else:
            x += 3
    made = tiers(R, top_limit=R.F - 20)
    for x0, x1, y in made[-2:]:
        shards_over(x0, x1, y - 1.5, 3)


def room_champignons(R):
    """Bouncing caps (7 tiles up) to the high layers, spores in the air."""
    pads = []
    for x in floor_spots(R, 4)[::9][:4]:
        if R.free(x, R.F - 6, x + 4, R.F):
            L.bounce(x + 2, R.F)
            R.take(x - 1, R.F - 14, x + 5, R.F)
            pads.append(x + 2)
    for px in pads:
        y = R.F - 11
        for x in (px - 9, px + 4):
            if R.free(x - 1, y - 4, x + 7, y + 1):
                L.oneway(x, x + 6, y, BRANCH)
                R.take(x - 1, y - 4, x + 7, y + 1)
                shards_over(x, x + 6, y - 1.5, 3)
                L.decor("mushroom_tall", x + 3, y, "bg_decor")
                break
    made = tiers(R, top_limit=R.Y0 + 8, spacing=4)
    for x0, x1, y in made[-2:]:
        shards_over(x0, x1, y - 1.5, 3)
    spots = floor_spots(R, 6)
    if spots:
        foe(R, "lumignon", random.choice(spots) + 3, R.F, 0)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "spores", 1.0)


def room_lianes(R):
    """Moving branches across the room."""
    for y in (R.F - 9, R.F - 17):
        x = R.X0 + 10
        if R.free(x - 1, y - 4, R.x1 - 9, y + 1):
            span = (R.x1 - R.X0) - 26
            L.moving(x, y, 5, span, 0, speed=random.choice([50, 60, 70]), wait=0.8, phase=random.random())
            R.take(x - 1, y - 4, R.x1 - 9, y + 1)
            L.shards_line(x + 6, y - 2, x + span, y - 2, 6)
    made = tiers(R, top_limit=R.F - 8)
    if not made:
        made = tiers(R, top_limit=R.F - 12)
    spots = floor_spots(R, 10)
    if spots:
        foe(R, enemy_kind(R.id), random.choice(spots) + 5, R.F, 6)


# What the plain rooms are drawn from (since release 1, only those no type of the catalogue fits: outremonde_salles.py):
# {release a list starts with: list}, a room taking the last list its age allows.
# A list already released stays frozen, as DELIVERED does (its length and its order make the draw), and so do the draws of
# its functions. Another kind of room: a new function, in the list of the release to come, len(DELIVERED); if there is
# none yet, add it (a copy of the last one, then the change).
ARCHETYPES = {
    0: [room_sous_bois, room_sous_bois, room_racines, room_racines, room_epines, room_champignons, room_lianes],
    1: [room_sous_bois, room_sous_bois, room_racines, room_racines, room_epines, room_champignons, room_lianes],
}


def corniche(R, reward):
    """A high ledge for the Triple saut: 8 tiles above the floor, 12 from any wall or platform."""
    xs = [x for x in range(R.X0 + 14, R.x1 - 18) if R.free(x - 14, R.Y0, x + 18, R.F)]
    if not xs:
        return False
    x = random.choice(xs)
    L.oneway(x, x + 4, R.F - 8, BRANCH)
    R.take(x - 14, R.Y0, x + 18, R.F)
    L.decor("glow_flowers", x + 2, R.F - 8, "bg_decor")
    if reward == "heart":
        L.heart(x + 2, R.F - 9.5)
    else:
        L.shards_arc(x, x + 4, R.F - 9.5, 1.5, 5)
    L.light(x + 2, R.F - 10, "#ffd98a", 70, 0.1)
    return True


recoins_coeurs = 0
# Releases 3 to 5 counted the cœurs of the recoins of their blank layout (a_blanc) as the world's: the rooms delivered since
# the 2.202 hang on it. From release 6 on, a blank layout leaves the count as it found it (else each release would shift
# the recoins of the ones before).
BLANC_COMPTE = 5


def recoin_haut(R, cote=None, coeur=False):
    """Les hauteurs (2.202) : une cheminée de trois tuiles le long d'un mur, un pilier de racine devant, qu'on remonte en
    sautant d'une paroi à l'autre ; tout en haut, un recoin derrière un faux mur, des éclats dedans (parfois un cœur).
    Quelques éclats montent dans la cheminée : ils la montrent. Rend la place de la récompense, ou None (pas la place)."""
    global recoins_coeurs
    F, Y = R.F, R.Y0
    for side in [cote] if cote else random.sample("we", 2):
        a, _, b, _ = bande(R, side)
        if not cote and not R.free(a, Y, b, F):
            continue
        R.take(a, Y, b, F)
        s = 1 if side == "w" else -1
        mur = R.X0 if side == "w" else R.x1  # la paroi de la salle
        col = lambda k: mur + s * k if s > 0 else mur + s * k - 1  # la colonne k depuis la paroi (0 : la première)
        p = col(3)  # le pilier
        L.solid(p, Y + 6, p + 1, F - 5, ROCK)
        L.solid(min(col(3), col(8)), Y + 6, max(col(3), col(8)) + 1, Y + 7, ROCK)  # le sol du recoin, au-dessus du pilier
        fm = col(8)  # le faux mur qui ferme le recoin côté salle
        L.fake_wall(fm, Y, fm + 1, Y + 6, ROCK)
        i0, i1 = min(col(0), col(7)), max(col(0), col(7)) + 1  # le dedans du recoin
        L.secret(i0, Y, i1, Y + 6, "Un recoin tout en haut !")
        if cote:  # une salle livrée avant : tiré dans RECOINS_ANCIENS, quoi qu'ajoutent les livraisons suivantes
            haut = coeur
        else:
            haut = recoins_coeurs < 3 and random.random() < 0.12  # tirée par salle : ne dépend d'aucune autre salle
            recoins_coeurs += haut
        if haut:
            but = L.heart((min(col(4), col(6)) + max(col(4), col(6)) + 1) / 2, Y + 4.5)
        else:
            n = len(L.data["objects"])
            L.shards_arc(min(col(4), col(7)) + 0.5, max(col(4), col(7)) + 0.5, Y + 5, 1.5, 5)
            but = L.data["objects"][n]["id"]
        c = (min(col(0), col(2)) + max(col(0), col(2)) + 1) / 2  # le milieu de la cheminée
        for y in range(F - 9, Y + 8, -7):
            L.shard(c, y)
        L.decor("glow_flowers", c, F, "bg_decor")
        L.light(c, F - 6, "#ffd98a", 60, 0.1)
        L.light((i0 + i1) / 2, Y + 3, "#ffd98a", 70, 0.15)
        R.noms = K.passages(R)  # les passages du jour : un passage ajouté depuis décale les numéros (K.preuves)
        K.preuve(R, "la cheminée, du sol au recoin", (c, F), but)  # du sol : par un trou du plafond, on y tomberait
        return but
    return None


def room_cachee(R, entry):
    """A hidden chamber dug in the roots (the rest of the cell solid): shards, sometimes a crystal heart."""
    cw, chh = 30, 12
    if entry == "w":
        cx0 = R.X0
    elif entry == "e":
        cx0 = R.x1 - cw
    else:
        cx0 = None
    if cx0 is None:
        room_sous_bois(R)  # entered from above: a whole room, its stair inside
        cx0, cx1, cy0 = R.X0, R.x1, R.Y0
    else:
        cx1, cy0 = cx0 + cw, R.F - chh
        if cx0 > R.X0:
            L.solid(R.X0, R.Y0, cx0, R.F, ROCK, deco=False)
        if cx1 < R.x1:
            L.solid(cx1, R.Y0, R.x1, R.F, ROCK, deco=False)
        L.solid(cx0, R.Y0, cx1, cy0, ROCK, deco=False)
        R.take(R.X0, R.Y0, R.x1, R.F)
        L.oneway(cx0 + 8, cx0 + 14, R.F - 4, BRANCH)
        L.oneway(cx0 + 17, cx0 + 23, R.F - 7, BRANCH)
        L.shards_arc(cx0 + 4, cx1 - 4, R.F - 2, 7, 12)
        L.decor("crystal_big", cx0 + 3, R.F, "bg_decor")
        L.decor("crystal_cluster", cx1 - 3, R.F, "bg_decor")
        L.light((cx0 + cx1) / 2, R.F - 6, "#c58cff", 130, 0.2)
        L.emitter(cx0, cy0, cx1, R.F, "abyss_motes", 1.0)
        R.view = (cx0 - 2, cy0 - 2, cx1 + 2, R.F + 2)
    L.secret(cx0, cy0, cx1, R.F, "Une salle cachée dans les racines !")
    return (cx0 + cx1) / 2


def room_sanctuaire(R, power, text):
    reserve_links(R)
    cx = (R.X0 + R.x1) // 2
    xs = [x for x in range(R.X0 + 8, R.x1 - 16) if R.free(x, R.F - 8, x + 14, R.F)]
    x = min(xs, key=lambda v: abs(v + 7 - cx)) if xs else cx - 7
    L.solid(x + 4, R.F - 2, x + 10, R.F, "ruin_stone")
    L.power(x + 7, R.F - 4.5, power, text)
    L.checkpoint(x + 1, R.F, "Sanctuaire")
    R.take(x - 1, R.F - 8, x + 15, R.F)
    L.decor("crystal_big", x + 12, R.F, "bg_decor")
    L.decor("ruin_pillar", x + 2, R.F - 2, "bg_decor")
    L.light(x + 7, R.F - 5, "#59e3ff", 160, 0.12)
    L.emitter(x, R.F - 12, x + 14, R.F, "abyss_motes", 1.5)
    tiers(R, top_limit=R.F - 20)


def room_seuil(R):
    reserve_links(R)
    cx = (R.X0 + R.x1) // 2
    x = min((v for v in range(R.X0 + 10, R.x1 - 30) if R.free(v, R.F - 8, v + 24, R.F)), key=lambda v: abs(v + 12 - cx))
    L.start(x + 6, R.F)
    L.checkpoint(x + 12, R.F, "Balise du Seuil")
    L.sign(x + 18, R.F, "L'Outremonde : chaque salle visitée compte, et la carte (pause) garde tout ce que tu as vu. "
                        "Les balises gardent ton chemin.")
    L.sign(x + 1, R.F, "Les Racines suspendues commencent ici. Les murs de cristal cèdent au Dash, caché dans un sanctuaire.")
    L.sign(x - 4, R.F, "Bas + Saut pour descendre d'une plateforme traversable.")
    R.take(x - 6, R.F - 9, x + 26, R.F)
    for px in (x - 8, x + 30):
        L.decor("ruin_arch", px, R.F, "bg_decor", tint="#ffe2a8")
    L.decor("statue_head", x + 24, R.F, "bg_decor", tint="#ffe2a8")
    for i in range(6):
        L.light(R.X0 + 8 + i * (R.x1 - R.X0 - 16) / 5, R.Y0 + 10, "#f2c36b", 170, 0.08)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "falling_leaves", 1.0)
    made = tiers(R, top_limit=R.F - 16)
    for x0, x1, y in made[-3:]:
        shards_over(x0, x1, y - 1.5, 2)


def room_antre(R):
    """L'Aïeule-Racine in the whole room (2.218), a crystal heart behind her. Her carapace stops every blow: three levers
    on a timer, on the highest branch of each third of the room, bare her 30 s each (« armor »). She and her heart stand
    where the den of 56 x 18 by the door had them: the saves name them by their place."""
    entry_w = R.doors[0][0] == "w"
    ax0 = R.X0 if entry_w else R.x1 - 56
    near, far = (ax0, ax0 + 56) if entry_w else (ax0 + 56, ax0)
    step = 1 if entry_w else -1
    door = L.door(near - (2 if entry_w else 0), R.F - DOOR_H, DOOR_H, open_=True)
    boss = L.enemy("aieule_racine", far - step * 12, R.F, patrol_tiles=6, face_left=entry_w, dormant=True, boss=True)
    L.data["objects"][-1]["props"]["armor"] = True
    hx = far - step * 6
    # Branches over the whole room, a row every 4 tiles, each row offset by half a pitch: one double jump from a branch
    # to the next up. A lever on a branch of each third, low, high, half-way: far apart.
    rows = list(range(R.F - 4, R.Y0 + 7, -4))
    want = {0: rows[2], 1: rows[-1], 2: rows[len(rows) // 2]}
    third = (R.x1 - R.X0) / 3
    levers = {}
    for k, y in enumerate(rows):
        for x in range(R.X0 + 3 + (k % 2) * 9, R.x1 - 9, 18):
            if y > R.F - 8 and x + 7 > min(hx, far - step * 12) - 5 and x < max(hx, far - step * 12) + 5:
                continue  # neither over her head nor over her heart
            L.oneway(x, x + 7, y, BRANCH)
            t = int((x + 3.5 - R.X0) // third)
            if want.get(t) == y and t not in levers and abs(x - R.X0 - (t + 0.5) * third) < 12:
                levers[t] = L.timed_lever(x + 3.5, y, boss, duration=30.0)
    assert len(levers) == 3, "the den: a lever in each third"
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/mycelia_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    L.solid(hx - 3, R.F - 2, hx + 3, R.F, "ruin_stone")
    heart = L.heart(hx, R.F - 4)
    L.data["objects"][-1]["props"]["hidden"] = True  # hers to give: one jump over her head took it before
    L.orb("health_orb", near + step * 5, R.F - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "hint", "params": {
        "text": "L'Aïeule-Racine se rendort. Le cœur de cristal qu'elle gardait est à toi.", "duration": 4.0}}])
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, "#ff8fb1", 120, 0.2)
    flora(L, R.X0, R.x1, R.F, density=0.2)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "spores", 1.5)


TROU_NOIR = {"pull": 4, "damage": 1}  # 2.237 : le bas d'une salle des Nuages (le moteur : type "black_hole")


def trou_noir(x0, x1, y, oid=None):
    """2.237, the player's rule: no Mer de nuages room has a floor; under its clouds, a black hole that swallows who falls
    (two tiles where the storm sea was; not a liquid: no rim holds it)."""
    L.obj("black_hole", [x0 * T, (y - 2) * T, (x1 - x0) * T, 2 * T], "gameplay", dict(TROU_NOIR), oid=oid)


def puits_de(R):
    """2.238: the columns of the wells through the black hole of a Nuages room: its trapdoors (the pipe of a couture stands
    on a cloud)."""
    return sorted(hx for hx, way in R.holes if way == "s" and getattr(R, "couture", None) != hx and hx not in R.puits_tard)


def trou_noir_plein(R, puits, compte):
    """2.238: the black hole of a Nuages room from wall to wall, in one piece; only the trapdoor of a hole in its floor keeps
    its well, as wide as the hole. The first piece takes the next number (compte: the room had one at this point of its
    drawing), the others an id of their own."""
    x = R.X0
    for hx in puits + [R.x1]:
        if hx > x:
            trou_noir(x, hx, R.F, None if compte else "%s_trou_noir_%d" % (R.id, x))
            compte = False
        x = hx + HOLE_W


def paliers(R, sol, puits):
    """2.238: a cloud LEVE tiles over the black hole on each of these columns [a, b) (a threshold, once the floor), but over
    the wells (fondre takes away the steps of the stairs it covers)."""
    y = R.F - LEVE
    for a, b in sol:
        for hx in puits:
            if a < hx + HOLE_W and hx < b:
                if hx > a:
                    nuage(R, a, hx, y)
                a = max(a, hx + HOLE_W)
        if b > a:
            nuage(R, a, b, y)


def nuage(R, a, b, y):
    """2.238: a threshold's cloud, an id of its own: the numbers of what comes after stay as they were."""
    L.obj("oneway", [a * T, y * T, (b - a) * T, T], "terrain", {"style": BRANCH}, oid="%s_palier_%d" % (R.id, a))


def fondre(first):
    """2.238: the first step of a stair (reserve_links) on the row of a threshold's cloud, under it: the cloud takes its place."""
    une = [o for o in d["objects"][first:] if o["type"] == "oneway"]
    dedans = lambda o, p: o is not p and o["rect"][1] == p["rect"][1] and p["rect"][0] <= o["rect"][0] and \
        o["rect"][0] + o["rect"][2] <= p["rect"][0] + p["rect"][2] and (o["rect"][2], id(o)) < (p["rect"][2], id(p))
    ote = {id(o) for o in une if any(dedans(o, p) for p in une)}
    d["objects"][first:] = [o for o in d["objects"][first:] if id(o) not in ote]


def mer_tard(R):
    """2.237: a door cut since in a Mer de nuages room, at floor level: its landing (2.238: a cloud over the black hole, which
    goes from wall to wall). The rest of the room stays as it was released (room_nuages drew it without it)."""
    for side, sol in R.tard:
        if sol < R.F:
            continue  # raised: its stair hangs over the black hole (reserve_links)
        paliers(R, [(R.X0, R.X0 + 7) if side == "w" else (R.x1 - 7, R.x1)], [])
    # 2.239: a hole cut since in its floor (passe kept its place free): its well through the black hole, a threshold's cloud
    # on each side, as for a hole of its own. The first piece of a black hole cut keeps its id, the other one has its own.
    for hx in R.puits_tard:
        for o in [o for o in d["objects"] if o["type"] == "black_hole" and o["rect"][1] == (R.F - 2) * T
                  and R.x0 * T <= o["rect"][0] < R.x1 * T and o["rect"][0] < (hx + HOLE_W) * T and hx * T < o["rect"][0] + o["rect"][2]]:
            a, b = o["rect"][0] / T, (o["rect"][0] + o["rect"][2]) / T
            if hx > a:
                o["rect"][2] = (hx - a) * T
                if b > hx + HOLE_W:
                    trou_noir(hx + HOLE_W, b, R.F, "%s_trou_noir_%d" % (R.id, hx + HOLE_W))
            elif b > hx + HOLE_W:
                o["rect"][0], o["rect"][2] = (hx + HOLE_W) * T, (b - hx - HOLE_W) * T
            else:
                d["objects"].remove(o)
        a, _, b, _ = trou(R, hx, "s")
        paliers(R, [(max(R.X0, a), min(R.x1, b))], [hx])


def room_bergerie(R):
    """2.237, Le Berger des lunes in the whole room, a flyer (no Nuages room has a floor): the black hole from wall to wall
    (2.238: before a door at floor level, its landing on a cloud), and over it a lattice of clouds, a row every 5 tiles (one jump), each
    row offset by half a pitch. Nova has no Hélicoptère yet (it is his to give, the room's « forme »): the fight is won from
    the clouds, by jumps and the Dash."""
    reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    step = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    palier = 7 if sol >= R.F else 0  # a door at floor level keeps its landing; a raised one, its stair down the wall
    door = L.door(near - (2 if entry_w else 0), seuil(R, sol) - DOOR_H, DOOR_H, open_=True)
    a, b = (R.X0 + palier, R.x1) if entry_w else (R.X0, R.x1 - palier)
    # 2.238: the black hole from wall to wall; a door at floor level has its landing on a cloud over it (and its sill raised)
    trou_noir(R.X0, R.x1, R.F)
    if palier:
        paliers(R, [(R.X0, R.X0 + palier) if entry_w else (R.x1 - palier, R.x1)], [])
    R.take(a, R.F - 3, b, R.F)
    a, b = (R.X0 + 12, R.x1) if entry_w else (R.X0, R.x1 - 12)  # the lattice: clear of the door and its stair
    hx = far - step * 16  # where he waits, high over the black hole
    boss = L.enemy("berger_des_lunes", hx, R.F - 16, patrol_tiles=10, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 6, R.F - 24, hx + 6, R.F - 10)
    for k, y in enumerate(range(R.F - 5, R.Y0 + 6, -5)):
        for x in range(a + 4 + (k % 2) * 6, b - 6, 12):
            if R.free(x - 1, y - 3, x + 6, y + 1):
                L.oneway(x, x + 5, y, BRANCH)
                R.take(x - 1, y - 3, x + 6, y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/nyxara_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    pied = seuil(R, sol)  # 2.238: on the landing's cloud, if the door is at floor level
    heart = L.heart(near + step * 5.5 - (0 if entry_w else 1), pied - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # his to give, on the door's landing: taken on the way out
    if pied != sol:  # its name stays the one of the place it was released at
        L.data["objects"][-1]["_place"] = [v + (sol - pied) * T * (k == 1) for k, v in enumerate(L.data["objects"][-1]["rect"])]
    L.orb("health_orb", near + step * 3, pied - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "hint", "params": {
        "text": "Le Berger des lunes se défait en brume. Le cœur de cristal qu'il gardait est à toi.", "duration": 4.0}}])
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, "#c9c2ff", 120, 0.15)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "star_motes", 1.5)


_regions = {}  # room -> its region (asked millions of times by the catalogue's rules: kept)


def region(r):
    try:
        return _regions[r]
    except KeyError:
        _regions[r] = _region(r)
        return _regions[r]


def _region(r):
    if r == "seuil":
        return "seuil"
    return region_du_rang(cells_of[r][0][1])


# Les salles cachées accrochées (la session Secrets, outremonde_secrets.cachees) : une case de roche contre une salle, sans
# passage (le module perce l'entrée et la meuble). Ses objets ont des ids à elle (« <salle>-o1 »...), et la roche qu'elle
# remplace garde son numéro : aucun id du monde ne glisse. rid -> (salle hôte, côté).
CACHEES = {}
_CACHEE_DE = {}  # cell -> its hidden room: not in room_of (the forms' passages read it) nor in rooms until all is built
_CACHEES_SALLES = {}  # rid -> Room: joins rooms once the rooms are built (a module's plan never counts it)
_COTES = {"o": (-1, 0), "w": (-1, 0), "e": (1, 0), "n": (0, -1), "s": (0, 1)}


def accrocher_cachee(salle, cote, w=None, h=None):
    """Accroche une salle cachée d'une case contre le côté `cote` (« o »/« w », « e », « n », « s ») de `salle` : la première
    case de roche libre le long de ce côté, dans le même fichier et la même région, hors des rangs de roche entre deux bandes.
    Rend son id (« r<x>_<y> » depuis le Seuil, comme les autres) ou None s'il n'y a pas de place. Pas de passage, pas de
    porte : c'est la salle d'un module. `w`, `h` (tuiles) : ce qu'il veut y meubler, au plus une case (CW - 2, CH - 2).
    Appelée par outremonde_secrets.cachees(G), après l'arbre de la dernière livraison et avant les murs ; une salle cachée
    livrée doit retrouver sa case : à None, le module s'arrête (Rien n'a été écrit)."""
    if salle not in cells_of or cote not in _COTES or (w or 0) > CW - 2 or (h or 0) > CH - 2:
        return None
    dx, dy = _COTES[cote]
    for cx, cy in sorted(cells_of[salle], key=lambda c: (c[1] * dy, c[0] * dx, c)):
        n = (cx + dx, cy + dy)
        if not (0 <= n[0] < GX and 0 <= n[1] < GY) or n in room_of or n in _CACHEE_DE or not GRID[n[1]].strip("."):
            continue
        k = sum(n[1] >= c for c in COUPES)
        if k != fichier_de(salle) or region_du_rang(n[1]) != region(salle):
            continue
        rid = "r%d_%d" % (n[0] - SEUIL[0], n[1] - SEUIL[1])
        if rid in rooms or rid in _CACHEES_SALLES:
            continue
        a, b, c, e = cell_box(n)
        if any(x < c and a < x + w and y < e and b < y + h for x, y, w, h in recoins_livres(salle)):
            continue  # a recoin delivered digs into this rock: it stays rock
        if any(x < c and a < x + w and y < e and b < y + h for x, y, w, h in formes_livrees()):
            continue  # so does a passage of the forms delivered (its cage, its nook: recoin_288_34 in r4_0)
        _CACHEE_DE[n] = rid
        cells_of[rid] = [n]
        age[rid] = max(age.values())  # (never a release of its own: what counts the releases stays as it was)
        parent[rid], depth[rid] = salle, depth.get(salle, 0) + 1  # (pas dans children : l'hôte reste un bout de chemin)
        _CACHEES_SALLES[rid] = Room(rid)
        CACHEES[rid] = (salle, cote)
        return rid
    return None


def bande_neuve(r):
    """800 salles par région: a room of a band of GRANDES (its region's own grid, delivered or not, aside)."""
    return r in cells_of and any(a <= cells_of[r][0][1] < b for a, b, _ in NEUVES)


def progression_bande(region_id, par_coffre=50, par_grande=250):
    """800 salles par région: what the rooms of the bands of a region hold for the progression, from the tree alone (a
    module calls it from its plan, beside what its own grid holds): a chest every `par_coffre` rooms, at the end of a way;
    its key in a room before it on the way there (never behind it), a « grande » (the module's mount, its big set piece)
    every `par_grande` rooms. Returns {"coffres": [...], "cles": [...], "grandes": [...]} (the n-th key opens a chest of the
    n-th's kind)."""
    neuves = sorted((r for r in rooms if region(r) == region_id and bande_neuve(r)), key=lambda r: (depth.get(r, 0), r))
    if not neuves:
        return {"coffres": [], "cles": [], "grandes": []}
    libres = [r for r in neuves if r not in balises and r not in hidden]
    fonds = [r for r in libres if not children.get(r)]
    n = max(1, len(neuves) // par_coffre)
    pas = max(1, len(fonds) // n)
    coffres, cles = [], []
    for c in fonds[pas // 2::pas][:n]:
        q = parent.get(c)
        while q and bande_neuve(q) and (q in coffres or q in cles or q in balises or q in hidden or q == c):
            q = parent.get(q)
        for _ in range(2):  # a step or two up the way, when it is still in the band
            up = parent.get(q)
            if up and bande_neuve(up) and up not in coffres + cles + [c] and up not in balises:
                q = up
        if q and bande_neuve(q) and q not in coffres + cles:
            coffres.append(c)
            cles.append(q)
    prises = set(coffres + cles)
    grandes = sorted((r for r in libres if r not in prises and rooms[r].cases[0] >= 2),
                     key=lambda r: (-rooms[r].cases[0] * rooms[r].cases[1], -rooms[r].cases[0], r))
    grandes = sorted(grandes[:max(1, len(neuves) // par_grande)], key=lambda r: (depth.get(r, 0), r))
    return {"coffres": coffres, "cles": cles, "grandes": grandes}


# 2.239: a region built by its own module: batir(R, G) an ordinary room (its passages and balise laid), peupler(R, G, m) its
# creatures (their count), antre(R, G) its guardian's den. G is this generator itself (L, T, rooms, R.take, shards_over...).
REGION_MODULES = {"sables": outremonde_sables, "forge": outremonde_forge, "conduits": outremonde_conduits, "lacs": outremonde_lacs,
                  "cite": outremonde_cite, "jardins": outremonde_jardins, "galeries": outremonde_galeries, "archipel": outremonde_archipel, "ciel": outremonde_ciel,
                  "cristal": outremonde_cristal,
                  "coeur": outremonde_coeur}
G = sys.modules[__name__]

K = outremonde_salles.K(L=L, T=T, ROCK=ROCK, BRANCH=BRANCH, DOOR_H=DOOR_H, HOLE_W=HOLE_W, floor_spots=floor_spots, tiers=tiers,
                        foe=foe, enemy_kind=enemy_kind, zone=zone, shards_over=shards_over, rooms=rooms, depth=depth, age=age,
                        way=way, parent=parent, proches=near, balises=balises, region=region)


def typer(R):
    """Builds a room added since from a type of the catalogue, with the passages of its release only: apart (R.objets,
    R.evenements), so that a later release leaves it as it is. No type fits: nothing is kept, it will be a plain room."""
    avant = copy.deepcopy(R.__dict__)
    world = d["objects"], d["events"]
    d["objects"], d["events"] = R.objets, R.evenements = [], []
    random.seed("outremonde 2191 " + R.id)
    reserve_links(R)
    if R.id in balises:
        poser_balise(R)
    if K.batir(R):
        decorate(R)
        R.objets, R.evenements = d["objects"], d["events"]
        for o in R.objets:  # the passages of a later release stand beside all this
            if o["type"] == "health_orb":  # all that a type has laid is written: an end or a proof may name it (levelkit.harden)
                o["_keep"] = True
            if o["type"] not in ("decor", "light", "emitter", "secret_area"):
                x, y, w, h = (v / T for v in o["rect"])
                R.take(x, y, x + w, y + h)
        if R.empreinte is not None:  # the passages added since were cut beside its first version: they still are
            R.pris, R.taken = R.taken, list(R.empreinte)
    else:
        R.__dict__.update(avant)
    d["objects"], d["events"] = world


# The ids released are in the players' saves. A door or a hole added changes its room by the passage only (ouvrir_tard):
# its creatures and its shards stay where they were.
kept_file = os.path.join(ROOT, "tools", "levelgen", "outremonde_kept.txt")
if not os.path.exists(kept_file):  # never an empty list: every id released would be lost without a word
    sys.exit("%s is missing: take it back from git (git checkout -- %s). Nothing was written."
             % ((os.path.relpath(kept_file, ROOT),) * 2))
with open(kept_file, encoding="utf-8") as f:
    frozen = dict(line.split() for line in f if line.strip())
ox, oy = SEUIL[0] * CW * T, SEUIL[1] * CH * T


def home(i):
    """The room of the place an id names."""
    x, y = map(int, i.split("_")[1:])
    return room_of.get(((x + ox) // (CW * T), (y + oy) // (CH * T)))


def du_recoin(i, R, rid):
    """A shard of the recoin of a room released before RECOIN_DEPUIS (RECOINS_ANCIENS, drawn after every room): the recoin lays
    it again. Owed to the floor, it stood in the recoin's own band: the 2.202 and 2.203 could not run again on their own world."""
    cote = dict(RECOINS_ANCIENS or ()).get(rid) if age[rid] < RECOIN_DEPUIS else None
    if cote is None:
        return False
    x, y = map(int, i.split("_")[1:])
    a, b, c, e = (v * T for v in bande(R, cote))
    return a <= x + ox < c and b <= y + oy < e


meta_rooms = []
hearts = 0
corniches = 0


def ouvrir_tard(R, first):
    """The passages added since the room was released, once it is laid as it was: their stairs, and nothing else (passe
    has refused every place where something of the room would be in the way)."""
    if R.own != (len(R.doors), len(R.holes)):
        reserve_links(R, late=True)


GENENT = {"solid", "spikes", "conveyor", "moving_platform", "crumble_platform", "oneway", "enemy"}  # what would stand in a passage


def room_nuages(R):
    """2.235, la Mer de nuages : sous les nuages, un trou noir (2.237 ; la mer d'orage de la 2.235 avant lui) : la salle n'a
    pas de sol, seulement un seuil de nuage devant les passages et sous la balise ; entre eux, des nuages loin les uns des autres (6 à 9 cases, parfois 12 : un saut et le Dash),
    et plus haut, des éclats posés sur des nuages qu'on n'atteint qu'au Triple saut. 2.235 aussi : des nuages qui s'enfoncent
    sous Nova vers l'orage, et des nuages qui la montent vers des éclats ; laissés, ils reviennent doucement à leur place.
    2.236 : un trésor du ciel par salle, à revendre à la Brocante, sur un nuage où rien d'autre n'est posé."""
    debut = len(d["objects"])
    puits = puits_de(R)
    surs = [(R.X0, R.X0 + 7) if side == "w" else (R.x1 - 7, R.x1) for side, sol in R.doors if (side, sol) not in R.tard]  # a door and its stair
    surs += [(trou(R, hx, way)[0], trou(R, hx, way)[2]) for hx, way in R.holes  # a hole, its stair, a trapdoor, a couture
             if not (way == "s" and hx in R.puits_tard)]  # 2.239: not one cut since (mer_tard)
    if R.balise is not None:
        surs.append((R.balise - 6, R.balise + 10))
    sol = []
    for a, b in sorted((max(R.X0, a), min(R.x1, b)) for a, b in surs):
        if sol and a <= sol[-1][1]:
            sol[-1] = (sol[-1][0], max(sol[-1][1], b))
        else:
            sol.append((a, b))
    bords = [R.X0] + [v for ab in sol for v in ab] + [R.x1]
    mers = [(a, b) for a, b in zip(bords[::2], bords[1::2]) if b > a]
    made = []
    neuve = age[R.id] >= NUAGES_NEUVES  # 2.239: the sky's mechanisms, by draws of their own (the rooms delivered stay as they were)
    rm = random.Random("outremonde 2239 ciel " + R.id)
    orage = neuve and rm.random() < 0.25
    eclairs = 0
    paliers(R, sol, puits)  # 2.238: the thresholds, once the floor, now clouds over the black hole
    if not mers:
        trou_noir_plein(R, puits, False)
    for k, (a, b) in enumerate(mers):
        # 2.237: no rim (the black hole is no liquid). What the 2.235 rims took stays taken: the rest of the room is drawn
        # as it was.
        a1, b1 = a + (a > R.X0), b - (b < R.x1)
        for x0, x1 in ((a, a1), (b1, b)):
            if x1 > x0:
                R.take(x0, R.F - 3, x1, R.F)
        # 2.238: one black hole from wall to wall, at the number of the first piece; the others' numbers are left unused.
        if k == 0:
            trou_noir_plein(R, puits, True)
        else:
            L._next += 1
        x, y = a, R.F  # where she jumps from: the end of the last cloud, its top (2.238: the cloud of a threshold, higher)
        while b - x > 9:
            w = random.randint(4, 6)
            ny = min(R.F - 4, max(R.F - 12, y + random.randint(-5, 4)))
            monte = y - ny
            g = random.randint(10, 12) if monte <= 0 and random.random() < 0.25 else random.randint(6, 9 - max(0, monte) // 2)
            if x + g + w > b - 1:  # the last one: the floor ahead is within a jump
                break
            if random.random() < 0.3:  # a cloud that sinks under her to the black hole, back up slowly once she has left it
                L.obj("moving_platform", [(x + g) * T, ny * T, w * T, T], "gameplay", {"dx": 0, "dy": (R.F - 1 - ny) * T,
                      "speed": 40, "back": 25, "weighted": True, "oneway": True, "style": "cloud_puff"})
                R.take(x + g - 1, ny - 3, x + g + w + 1, R.F)
            elif neuve and rm.random() < 0.3:  # 2.239: a cloud in time (there half of the time), or a star that crumbles
                if rm.random() < 0.5:
                    L.beat_platform(x + g, ny, w, period=3.0, on=1.8, offset=rm.choice((0.0, 1.5)))
                else:
                    L.obj("crumble_platform", [(x + g) * T, ny * T, w * T, T], "gameplay",
                          {"delay": 0.45, "respawn": 3.0, "oneway": True, "style": "star"})
                R.take(x + g - 1, ny - 3, x + g + w + 1, ny + 1)
            else:
                L.oneway(x + g, x + g + w, ny, BRANCH)
                R.take(x + g - 1, ny - 3, x + g + w + 1, ny + 1)
                made.append((x + g, x + g + w, ny))
            if neuve:
                eclairs += ciel_entre(R, rm, x, y, x + g, ny, orage and eclairs < 2)
            x, y = x + g + w, ny
    for x0, x1, y in random.sample(made, min(2, len(made))):
        shards_over(x0, x1, y - 1.5, 2)
    # Higher: a stair of clouds 7 or 8 tiles apart (the Triple saut), shards on the last one.
    hauts = R.cases[1]
    # A cloud beside one of them that lifts her as long as she stands on it, to shards high above (back down once left).
    if random.random() < 0.75:
        for x0, x1, y in random.sample(made, len(made)):
            w, monte = random.randint(4, 5), min(7 * hauts + 1, y - R.Y0 - 6)
            lieu = next((nx for nx in (x1 + 3, x0 - 3 - w) if monte >= 8 and R.X0 + 2 <= nx and nx + w <= R.x1 - 2
                         and R.free(nx - 1, y - monte - 3, nx + w + 1, y + 1)), None)
            if lieu is not None:
                L.obj("moving_platform", [lieu * T, y * T, w * T, T], "gameplay", {"dx": 0, "dy": -monte * T,
                      "speed": 55, "back": 25, "weighted": True, "oneway": True, "style": "cloud_puff"})
                R.take(lieu - 1, y - monte - 3, lieu + w + 1, y + 1)
                shards_over(lieu, lieu + w, y - monte - 1.5, 3)
                break
    perches = []  # the clouds of the stairs, higher up
    for x0, x1, y in random.sample(made, min(2, len(made))):
        last = None
        for _ in range(hauts):
            w = random.randint(4, 6)
            nx = min(R.x1 - w - 2, max(R.X0 + 2, x0 + random.choice((-1, 1)) * random.randint(3, 6)))
            ny = y - random.randint(7, 8)
            if ny < R.Y0 + 5 or not R.free(nx - 1, ny - 3, nx + w + 1, ny + 1):
                break
            L.oneway(nx, nx + w, ny, BRANCH)
            R.take(nx - 1, ny - 3, nx + w + 1, ny + 1)
            last, x0, y = (nx, nx + w, ny), nx, ny
            perches.append(last)
        if last:
            shards_over(last[0], last[1], last[2] - 1.5, 3)
    if neuve:  # 2.239
        tyrolienne(R, rm, made, perches)
        if rm.random() < 0.5:
            canon(R, rm, made, perches, debut)
        if orage:  # a stormy room: darker, its lightnings drawn by ciel_entre
            L.dark_zone(R.X0, R.Y0, R.x1, R.F, 0.55)
            for _ in range(3):
                L.light(rm.uniform(R.X0 + 6, R.x1 - 6), rm.uniform(R.Y0 + 6, R.F - 8), "#9fb7ff", 140, 0.15)
    # Lot E (2.236): one or two bubbles of water floating over a wide gap between two clouds, just above their line: one
    # jumps into it, swims across and leaves it by its other side (game/gameplay/LiquidShape.h). A stream of its own:
    # the room's other draws stay as they were.
    rb = random.Random("outremonde bulles " + str(R.id))
    nuages = sorted(made)
    places = [((a1 + b0) / 2, min(ay, by)) for (a0, a1, ay), (b0, b1, by) in zip(nuages, nuages[1:]) if b0 - a1 >= 7]
    for cx, top in rb.sample(places, min(len(places), rb.randint(1, 2))):
        size = rb.choice((5, 6, 7))
        bx, by = int(round(cx - size / 2)), top - size - 1
        if by < R.Y0 + 3 or not R.free(bx - 1, by - 1, bx + size + 1, by + size + 1):
            continue
        L.obj("liquid", [bx * T, by * T, size * T, size * T], "gameplay", {"kind": "water", "forme": "bulle", "waveHeight": 1.5})
        R.take(bx - 1, by - 1, bx + size + 1, by + size + 1)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "star_motes", 1.0)
    for _ in range(2):
        L.light(random.uniform(R.X0 + 6, R.x1 - 6), random.uniform(R.Y0 + 6, R.F - 8), "#c9c2ff", 120, 0.1)
    R.nuages = made  # 2.236 : les nuages qui ne bougent pas, où peupler_nuages pose ses créatures
    # 2.236 : the treasure (data/outremonde/objets.json), on a cloud nothing stands on: the highest of the stairs if one is
    # free (a glass moon, the dearest, the hardest to reach), else a low one (a dew pearl, sometimes a storm amber). Its own draw:
    # the rest of a room delivered in 2.235 stays as it was.
    rng = random.Random("outremonde 2236 tresor " + R.id)
    vides = ("decor", "light", "emitter", "camera_zone", "secret_area", "dark_zone", "updraft", "current")  # 2.239: the last three, zones
    libres = [c for c in made + perches if not any(o["type"] not in vides and outremonde_om_objets.touche(
        [c[0] * T, (c[2] - 3) * T, (c[1] - c[0]) * T, 3 * T], o["rect"]) for o in d["objects"][debut:])]
    hauts_libres = [c for c in libres if c in perches]
    if libres:
        x0, x1, y = min(hauts_libres, key=lambda c: c[2]) if hauts_libres else rng.choice(libres)  # the highest stair first
        oid = "lune" if hauts_libres else "ambre" if rng.random() < 0.25 else "perle"
        L.obj("om_objet", [(x0 + x1) / 2 * T - 8, y * T - 28, 16, 16], props={"objet": oid, "n": 1})
    role = roles_nuages(R.id).get(R.id) if neuve else None
    dessus = lambda c: [o for o in d["objects"][debut:] if outremonde_om_objets.touche(
        [c[0] * T, (c[2] - 3) * T, (c[1] - c[0]) * T, 3 * T], o["rect"]) and o["type"] not in vides]
    libres = [c for c in made if all(o["type"] == "shard" for o in dessus(c))]
    if role and not libres and bande_neuve(R.id):
        # 800 salles par région: a room of its suite with no fixed cloud free (its passages take all) still holds its chest
        # or its key: a cloud of its own at the height of a threshold's cloud, one easy jump (three to six tiles) beside it.
        y, w = R.F - LEVE, 5
        for a, b in sol:
            nx = next((nx for g in range(3, 7) for nx in (b + g, a - g - w) if R.X0 + 2 <= nx and nx + w <= R.x1 - 2
                       and R.free(nx - 1, y - 3, nx + w + 1, y + 1) and not dessus((nx - 1, nx + w + 1, y))), None)
            if nx is not None:
                L.oneway(nx, nx + w, y, BRANCH)
                R.take(nx - 1, y - 3, nx + w + 1, y + 1)
                libres = [(nx, nx + w, y)]
                break
        else:  # no room for it either (every cloud moves, crumbles or beats): the widest that crumbles or beats, on her way,
            # stands still (in its place, its id kept: no draw changes)
            pas = [o for o in d["objects"][debut:] if o["type"] in ("crumble_platform", "beat_platform") and not dessus(
                (o["rect"][0] / T, (o["rect"][0] + o["rect"][2]) / T, o["rect"][1] / T))]
            if pas:
                o = max(pas, key=lambda o: (o["rect"][2], -o["rect"][0]))
                o.update({"type": "oneway", "layer": "terrain", "props": {"style": BRANCH}})
                o["rect"][3] = T
                libres = [(o["rect"][0] / T, (o["rect"][0] + o["rect"][2]) / T, o["rect"][1] / T)]
    if role and libres:  # 2.239: a wooden chest of the sky, or the bronze key that opens it, on a cloud nothing else stands on
        x0, x1, y = c = rm.choice(libres)
        ote = {id(o) for o in dessus(c)}  # its shards (of this release: none is kept yet) leave it the place
        d["objects"][debut:] = [o for o in d["objects"][debut:] if id(o) not in ote]
        if role == "coffre":
            L.obj("om_coffre", [(x0 + x1) / 2 * T - 16, y * T - 32, 32, 32], props={"sorte": "bois", "butin": rm.choice(BUTINS_CIEL)})
        else:
            L.obj("om_objet", [(x0 + x1) / 2 * T - 8, y * T - 28, 16, 16], props={"objet": "clebronze", "n": 1})


BUTINS_CIEL = ([["perle", 2], ["eclat", 30]], [["ambre", 1], ["fiole", 2]], [["perle", 1], ["gfiole", 1]], [["eclat", 50], ["lune", 1]])
_roles = {}


def roles_nuages(r=None):
    """2.239: the new rooms of the Mer de nuages (not those of 2 × 2 cells, the bosses' to come), by depth: a bronze key, then a
    wooden chest it opens, then two rooms with neither."""
    if not _roles:
        neuves = sorted((r for r in rooms if r not in ARENES and region(r) == "nuages" and age[r] >= NUAGES_NEUVES
                         and rooms[r].cases != (2, 2) and not bande_neuve(r)), key=lambda r: (depth.get(r, 0), r))
        _roles.update({r: ("cle", "coffre", None, None)[i % 4] for i, r in enumerate(neuves)})
    if r is not None and bande_neuve(r) and r not in _roles:
        # 800 salles par région: its suite has a progression of its own, the rooms delivered keep their roles. Asked by
        # its first room: the rooms delivered are built with their releases, before the suite's tree is drawn.
        bande = progression_bande("nuages")
        _roles.update({q: None for q in rooms if region(q) == "nuages" and bande_neuve(q)})
        _roles.update({q: "cle" for q in bande["cles"]})
        _roles.update({q: "coffre" for q in bande["coffres"]})
        print("nuages, suite : %d coffres et leurs clés" % len(bande["coffres"]))
    return _roles


def ciel_entre(R, rm, xa, ya, xb, yb, eclair):
    """2.239, the Mer de nuages agrandie: what blows or strikes in the gap between two clouds of a new room, from (xa, ya) to
    (xb, yb). A wide gap (10 tiles or more) often has a column of wind that holds a fall up (Player.cpp: an updraft slows
    whoever does not glide), a gap of 6 to 8 tiles sometimes a gust across it (against her one way, with her the other), and
    in a stormy room a lightning from the clouds above, on and off (a laser): Nova crosses between two strikes. 1: a lightning."""
    g, haut = xb - xa, min(ya, yb)
    cx = xa + g // 2
    if eclair and g >= 7 and R.free(cx - 1, R.Y0 + 2, cx + 2, haut - 4):
        L.laser(cx + 0.5, R.Y0 + 2, R.F - R.Y0 - 2, rotation=90, on=1.0, off=2.0, warn=0.7, phase=round(rm.uniform(0, 3), 1))
        R.take(cx - 1, R.Y0 + 2, cx + 2, haut - 4)
        return 1
    if g >= 10 and rm.random() < 0.6:
        L.updraft(xa + 1, xb - 1, haut - 8, R.F, strength=230, vent=False)
    elif 6 <= g <= 8 and rm.random() < 0.25:
        L.current(xa, haut - 7, xb, max(ya, yb) + 1, direction=rm.choice(("left", "right")), speed=70)
    return 0


def tyrolienne(R, rm, made, perches):
    """2.239: in a room two cells high, a zip line from the top of a stair down to a cloud far away, across the room."""
    if R.cases[1] < 2 or not perches:
        return
    hx0, hx1, hy = min(perches, key=lambda c: c[2])
    for x0, x1, y in rm.sample(made, len(made)):
        if y - hy < 6:
            continue
        if x0 - hx1 >= 12:
            xa, xb = hx1, x0 + 1
        elif hx0 - x1 >= 12:
            xa, xb = hx0, x1 - 1
        else:
            continue
        ya, yb, n = hy - 2, y - 2, abs(xb - xa)
        pts = [(int(xa + (xb - xa) * k / n), int(ya + (yb - ya) * k / n)) for k in range(3, n - 2)]
        if all(R.free(px - 1, py - 1, px + 2, py + 2) for px, py in pts):
            L.zipline(xa, ya, xb, yb, speed=260)
            for px, py in pts:
                R.take(px - 1, py - 1, px + 2, py + 2)
            return


def canon(R, rm, made, perches, debut):
    """2.239: a cannon on a cloud of a new room shoots Nova straight up to a cloud no jump reaches: the highest of the room,
    where room_nuages puts its treasure (the highest stair)."""
    for x0, x1, y in rm.sample(made, len(made)):
        cx, rt = (x0 + x1) // 2, rm.randint(17, 21)
        ny = y - rt + 3
        bouche = [cx * T - 16, (y - 3) * T, 32, 3 * T]
        if ny < R.Y0 + 5 or not R.free(cx - 4, ny - 3, cx + 4, y - 4) or any(
                o["type"] not in ("decor", "light", "emitter") and outremonde_om_objets.touche(bouche, o["rect"]) for o in d["objects"][debut:]):
            continue
        L.obj("cannon", [cx * T - 16, y * T - 32, 32, 32], "gameplay", {"dir": "up", "speed": 700, "range": rt * T, "delay": 0.35})
        L.oneway(cx - 3, cx + 3, ny, BRANCH)
        R.take(cx - 4, ny - 3, cx + 4, y - 4)
        perches.append((cx - 3, cx + 3, ny))
        return


def batir(rid):
    """Lays a room: release by release, hearts and corniches count as before."""
    global hearts, corniches, ROCK, BRANCH
    R = rooms[rid]
    ROCK, BRANCH = matiere(cells_of[rid][0][1])
    first = len(d["objects"])
    random.seed("outremonde 2191 " + rid)  # a room laid out again leaves the others as they were (and their saved ids)
    kind = "salle"
    rect = [R.x0 * T, R.y0 * T, (R.x1 - R.x0) * T, (R.y1 - R.y0) * T]
    if R.fiche:  # built once and for all: only a passage added since joins it
        objets = R.objets
        if R.empreinte is not None:  # 2.219: rebuilt beyond the place of its first version, a passage added since may cross it
            zones = [porte(R, side, sol) for side, sol in R.doors[R.own[0]:]] + [trou(R, hx, way) for hx, way in R.holes[R.own[1]:]]
            gene = lambda o: o["type"] in GENENT and any(
                o["rect"][0] < c * T and a * T < o["rect"][0] + o["rect"][2] and o["rect"][1] < e * T and b * T < o["rect"][1] + o["rect"][3]
                for a, b, c, e in zones)
            for o in objets:
                if gene(o):
                    print("%s : %s %s ôté, sur un passage ajouté depuis" % (rid, o["type"], o["id"]))
            objets = [o for o in objets if not gene(o)]
        d["objects"] += objets
        d["events"] += R.evenements
        reserve_links(R, late=True)
    elif rid == "seuil":
        room_seuil(R)
        kind = "seuil"
    elif rid == "antre":
        room_antre(R)
        kind = "gardien"
    elif rid == "bergerie":
        room_bergerie(R)
        kind = "gardien"
    elif rid in ("palais", "fonderie", "collecteur", "gouffre", "horlogerie", "serre", "metier", "orbites", "amiraute", "cathedrale", "chambre"):  # 2.239: the den of a region of its own module
        REGION_MODULES[region(rid)].antre(R, G)
        kind = "gardien"
    elif rid == dash_room:
        room_sanctuaire(R, "dash", "Le Dash : fonce dans les murs de cristal pour les briser.")
        kind = "sanctuaire"
    elif rid == triple_room:
        room_sanctuaire(R, "triple_jump", "Le Triple saut : les corniches hautes des Racines sont à ta portée.")
        kind = "sanctuaire"
    elif region(rid) == "nuages":
        reserve_links(R)
        if rid in balises:
            poser_balise(R)
        if rid in outremonde_nuages_boss.SALLES:  # 2.240: a boss of the Nuages, its arena over the black hole
            outremonde_nuages_boss.arene(R, G)
            kind = "gardien"  # (no creature of the discovery in it: peupler takes the « salle » only)
        else:
            room_nuages(R)
        mer_tard(R)
    elif region(rid) in REGION_MODULES:  # 2.239: tools/levelgen/outremonde_<région>.py
        reserve_links(R)
        if rid in balises:
            poser_balise(R)
        # 800 salles par région: a room delivered is drawn by its module with the passages it was delivered with, as it was;
        # those added since (a band under it) come after, by their stairs only (ouvrir_tard), like a plain room's.
        # Its neighbours too (a module draws a room unlike those beside it): those of its release or before.
        tous, voisines = (R.doors, R.holes), way.get(rid)
        R.doors, R.holes = R.doors[:R.own[0]], R.holes[:R.own[1]]
        if region(rid) == "forge" and bande_neuve(rid):
            # 800 salles par région: the letters of a suite are drawn before its passages. The drowned room (N) floods its
            # floor from wall to wall and is drawn for one cell: with a hole in its floor or two cells, islands (G).
            cx, cy = cells_of[rid][0]
            ligne = outremonde_forge.PLAN[cy - FORGE]
            if ligne[cx] == "N" and (R.cases != (1, 1) or any(w == "s" for _, w in R.holes)):
                outremonde_forge.PLAN[cy - FORGE] = ligne[:cx] + "G" + ligne[cx + 1:]
        if voisines is not None:
            way[rid] = type(voisines)(n for n in voisines if age.get(n, 0) <= age[rid])
        try:
            REGION_MODULES[region(rid)].batir(R, G)
        finally:
            R.doors, R.holes = tous
            if voisines is not None:
                way[rid] = voisines
    elif rid in hidden:
        p = parent[rid]
        side_door = [side for side, _ in R.doors]
        entry = None
        for (ca, cb) in pairs[frozenset((rid, p))]:
            mine, theirs = (ca, cb) if room_of[ca] == rid else (cb, ca)
            if mine[1] == theirs[1]:
                entry = "w" if theirs[0] < mine[0] else "e"
        if entry and entry not in side_door:
            entry = None
        reserve_links(R)
        room_cachee(R, entry)
        if hearts < 4 and entry:
            hearts += 1
            L.heart((R.X0 + 15) if entry == "w" else (R.x1 - 15), R.F - 9)
        kind = "cachee"
    else:
        reserve_links(R)
        if rid in balises:
            poser_balise(R)
        if corniches < 7 and depth[rid] > 3 and random.random() < 0.35:
            if corniche(R, "heart" if corniches in (1, 4) else "shards"):
                corniches += 1
        if age[rid] >= RECOIN_DEPUIS:
            recoin_haut(R)
        plain_rooms = ARCHETYPES[max(k for k in ARCHETYPES if k <= age[rid])]
        if R.cases != (1, 1):  # drawn for one cell: a branch would take 83 s to cross, masses 140 tiles long cut the room
            plain_rooms = [a for a in plain_rooms if a not in (room_racines, room_lianes)]
        random.choice(plain_rooms)(R)
    if not R.fiche:
        ouvrir_tard(R, first)
    if region(rid) == "nuages":
        fondre(first)
    if R.own != (len(R.doors), len(R.holes)) and not R.fiche:
        # Those of the forms' cages are laid after (outremonde_formes.lay): not lost, not owed.
        # 2.243: only the floor's line (where they are laid again, their id says so): a kept shard elsewhere in the room is
        # laid by its own pass, later (an abyss of the Lacs, a recoin), and is not owed to the floor (2.242 laid 11 twice).
        ligne = round((R.F - 1.5) * T) - oy
        au_sol = lambda i: int(i.rsplit("_", 1)[1]) == ligne
        owed = sum(t == "shard" and au_sol(i) and i not in FORM_SHARDS and i not in SECRET_SHARDS and i not in GARNIS and home(i) == rid and not du_recoin(i, R, rid) for i, t in frozen.items()) - sum(
            o["type"] == "shard" and round(o["rect"][1] + o["rect"][3] / 2) == ligne + oy for o in d["objects"][first:])
        rects = [[v / T for v in o["rect"]] for o in d["objects"][first:] if o["type"] not in ("decor", "light", "emitter")]
        clear = [x for x in range(R.X0 + 2, R.x1 - 3, 2) if all(
            x + 2 <= rx or rx + rw <= x or ry + rh <= R.F - 2 or R.F <= ry for rx, ry, rw, rh in rects + list(recoins_livres(rid))) and not hits(R, x, x + 2)]
        # (2.242: nor on a recoin delivered, laid after the rooms: its place is kept)
        # shortcut: a floor laid out again may have only a dozen free places (12 shards at most in a room released, 16 in a new one), a kind of room much richer needs a second row
        for x in clear[:max(0, owed)]:  # on its floor
            L.shard(x + 1, R.F - 1.5)
    if rid not in hidden and not R.fiche and region(rid) not in PROPRES:
        decorate(R)
    ROCK, BRANCH = RACINE
    vers = sorted({region(n) for k in links if rid in k for n in k} - {region(rid)})  # 2.239: the admin mode, « → région »
    meta_rooms.append({"id": rid, "rect": rect, "region": region(rid), "kind": kind, **(R.fiche or {}),
                       **({"reussie": R.reussie} if R.reussie else {}), "arrivee": arrivee(R), **({"vers": vers} if vers else {}),
                       **({"forme_seule": R.forme_seule} if getattr(R, "forme_seule", None) else {})})  # 2.241: a region's module


blanc = 0, 0


def a_blanc(release):
    """Lays the plain rooms of a release to know what each holds (R.posees), then takes everything back: the passages of
    the releases after it are cut where nothing of theirs stands (passe). The world itself is laid at the end, the same."""
    global hearts, corniches, blanc, recoins_coeurs
    etat = len(d["objects"]), len(d["events"]), L._next, L._ev, random.getstate(), hearts, corniches, len(meta_rooms)
    coeurs = recoins_coeurs
    hearts, corniches = blanc
    for rid in sorted((r for r in rooms if age[r] == release), key=lambda r: (depth.get(r, 0), r)):
        R = rooms[rid]
        if R.fiche:
            continue
        avant, n = copy.deepcopy(R.__dict__), len(d["objects"])
        batir(rid)
        posees = [(o["type"], tuple(v / T for v in o["rect"]), o.get("props", {}).get("patrol", 0) / T)
                  for o in d["objects"][n:] if o["type"] not in ("decor", "light", "emitter")]
        R.__dict__.update(avant)
        R.posees = posees
    blanc = hearts, corniches
    del d["objects"][etat[0]:], d["events"][etat[1]:], meta_rooms[etat[7]:]
    L._next, L._ev, hearts, corniches = etat[2], etat[3], etat[5], etat[6]
    random.setstate(etat[4])
    if release > BLANC_COMPTE:  # the cœurs of its recoins, drawn here, are not the world's: they would shift every room after
        recoins_coeurs = coeurs


def reserver(release):
    """The rooms of a release kept plain, whatever the catalogue offers: the chests and the keys of a release are drawn among
    its plain rooms only (outremonde_om_objets.tirer), and a catalogue rich enough would leave none. From four rooms on, one
    in five and never fewer than two (a chest and the key that opens it), spread along the way in. The crossroads first
    (three passages or more: the types find little place there, and many ask for a wall without a door), then the dead
    ends when there are two; never a balise (a halte) nor a group of cells (kept for the types that ask for one). Only
    this release's rooms count: a later one changes nothing."""
    neuves = sorted((r for r in rooms if age[r] == release), key=lambda r: (depth[r], r))
    libres = [r for r in neuves if r not in balises and r not in hidden and rooms[r].cases == (1, 1)]
    n = 0 if len(neuves) < 4 else min(len(libres), max(2, len(neuves) // 5))
    etales = lambda rs, k: [rs[(2 * i + 1) * len(rs) // (2 * k)] for i in range(k)]
    carrefours = [r for r in libres if len(way.get(r, ())) >= 3]
    prises = etales(carrefours, min(n, len(carrefours)))
    bouts = [r for r in libres if not children.get(r) and r not in prises]  # a chest is found at the end of a way
    reste = bouts if len(bouts) >= 2 else [r for r in libres if r not in prises]
    return prises + etales(reste, min(n - len(prises), len(reste)))


# Release by release: the draws of one never depend on the next.
reservees = {}
a_blanc(0)
for release in range(1, max(age.values()) + 1):
    pousser(release)
    reservees[release] = reserver(release)
    for rid in sorted((r for r in rooms if age[r] == release), key=lambda r: (depth[r], r)):
        if rid not in reservees[release] and region(rid) not in PROPRES:  # the catalogue has no type for them yet
            typer(rooms[rid])
    a_blanc(release)
if hasattr(outremonde_secrets, "cachees"):  # the hidden rooms hung on the world (accrocher_cachee), before the walls
    outremonde_secrets.cachees(G)
murs()
for rid in sorted(rooms, key=lambda r: (age[r], depth.get(r, 0), r)):
    batir(rid)
# The hidden rooms hung on (accrocher_cachee), now that the others are built: empty, their module furnishes them.
for rid, R in sorted(_CACHEES_SALLES.items()):
    rooms[rid] = R
    meta_rooms.append({"id": rid, "rect": [R.x0 * T, R.y0 * T, (R.x1 - R.x0) * T, (R.y1 - R.y0) * T], "region": region(rid),
                       "kind": "cachee", "hote": CACHEES[rid][0], "arrivee": arrivee(R)})

# The coutures (étape 5): their two pipes, each in its file, standing where the floor was kept free (coudre).
COUTURE_TEXTE = {(1, 0): "Ce tuyau descend vers les profondeurs des Racines : Bas sur sa bouche pour y entrer.",
                 (1, 1): "Ce tuyau remonte vers les Racines : Bas sur sa bouche pour y entrer.",
                 (2, 0): "Ce tuyau descend vers la Mer de nuages : Bas sur sa bouche pour y entrer.",
                 (2, 1): "La Mer de nuages : sous les nuages, un trou noir avale qui y tombe. Équipe le Dash et le "
                         "Triple saut (onglet Pouvoirs de la pause). Ce tuyau remonte vers les Racines : Bas sur sa bouche.",
                 (3, 0): "Ce tuyau descend sous la Mer de nuages, vers les Sables creux : Bas sur sa bouche pour y entrer.",  # 2.241
                 (3, 1): "Les Sables creux : du grès, du sable mouvant, des salles ensevelies, et la Reine des sables tout au "
                         "fond. Ce tuyau remonte vers la Mer de nuages : Bas sur sa bouche.",
                 # 2.242: the couture between Les Sables creux and La Forge noyée (outremonde_forge.py)
                 (4, 0): "Ce tuyau descend vers la Forge noyée : Bas sur sa bouche pour y entrer.",
                 (4, 1): "La Forge noyée : ne touche jamais la lave. Ce tuyau remonte vers les Sables creux : Bas sur sa bouche.",
                 # the couture between La Forge noyée and Les Conduits (outremonde_conduits.py)
                 (5, 0): "Ce tuyau descend vers les Conduits : Bas sur sa bouche pour y entrer.",
                 (5, 1): "Les Conduits : la vapeur brûle, le vent porte. Ce tuyau remonte vers la Forge noyée : Bas sur sa bouche."}
# The couture into Les Lacs du dessous (outremonde_lacs.py), whatever the file just above it.
_k = next(i for i, (f, _) in enumerate(FICHIERS) if f == "lacs")
COUTURE_TEXTE.update({(_k, 0): "Ce tuyau descend vers les Lacs du dessous : Bas sur sa bouche pour y entrer.",
                      (_k, 1): "Les Lacs du dessous : de l'eau partout, des poches d'air sous la roche, et le Léviathan pâle "
                               "tout au fond. Ce tuyau remonte : Bas sur sa bouche."})
# The couture into La Cité des engrenages (outremonde_cite.py), whatever the file just above it.
_k = next(i for i, (f, _) in enumerate(FICHIERS) if f == "cite")
COUTURE_TEXTE.update({(_k, 0): "Ce tuyau descend vers la Cité des engrenages : Bas sur sa bouche pour y entrer.",
                      (_k, 1): "La Cité des engrenages : chaque bête bat sa mesure, compte avant d'entrer. Ce tuyau remonte : "
                               "Bas sur sa bouche."})
_k = [f for f, _ in FICHIERS].index("jardins")  # the couture into Les Jardins à l'envers (outremonde_jardins.py)
COUTURE_TEXTE[_k, 0] = "Ce tuyau descend vers les Jardins à l'envers : Bas sur sa bouche pour y entrer."
COUTURE_TEXTE[_k, 1] = ("Les Jardins à l'envers : la terre pend du plafond, la pluie remonte, et dans les zones roses tu tombes "
                        "vers le haut. Ce tuyau remonte : Bas sur sa bouche.")
if GALERIES_ICI:  # the couture into Les Galeries de poussière (outremonde_galeries.py), whatever file is above it
    _k = [f for f, _ in FICHIERS].index("galeries")
    COUTURE_TEXTE[_k, 0] = "Ce tuyau descend vers les Galeries de poussière : Bas sur sa bouche pour y entrer."
    COUTURE_TEXTE[_k, 1] = ("Les Galeries de poussière : le noir, la poussière et la soie. Sans la Lanterne, tu n'y vois "
                            "presque rien. Ce tuyau remonte : Bas sur sa bouche.")
if ARCHIPEL_ICI:  # the couture into L'Archipel des lunes (outremonde_archipel.py), whatever file is above it
    _k = [f for f, _ in FICHIERS].index("archipel")
    COUTURE_TEXTE[_k, 0] = "Ce tuyau descend vers l'Archipel des lunes : Bas sur sa bouche pour y entrer."
    COUTURE_TEXTE[_k, 1] = ("L'Archipel des lunes : de petites lunes dans le vide. Le Planeur te porte d'une lune à l'autre. "
                            "Ce tuyau remonte vers les régions du dessus : Bas sur sa bouche.")
_k = [f for f, _ in FICHIERS].index("ciel")  # the couture of Le Ciel des épaves (outremonde_ciel.py), whatever file is above it
COUTURE_TEXTE[_k, 0] = "Ce tuyau mène au Ciel des épaves : Bas sur sa bouche pour y entrer."
COUTURE_TEXTE[_k, 1] = ("Le Ciel des épaves : une flotte a sombré dans le ciel, et son Amiral la garde encore. Ce tuyau ramène "
                        "en arrière : Bas sur sa bouche.")
_k = next(i for i, (f, _) in enumerate(FICHIERS) if f == "cristal")  # the couture into Les Cavernes de cristal (outremonde_cristal.py)
COUTURE_TEXTE[_k, 0] = "Ce tuyau descend vers les Cavernes de cristal : Bas sur sa bouche pour y entrer."
COUTURE_TEXTE[_k, 1] = ("Les Cavernes de cristal : les lasers battent, le plasma barre la route. Ce tuyau remonte : "
                        "Bas sur sa bouche.")
# The couture into Le Cœur de l'Outremonde (outremonde_coeur.py), whatever the file just above it.
_k = next(i for i, (f, _) in enumerate(FICHIERS) if f == "coeur")
COUTURE_TEXTE.update({(_k, 0): "Ce tuyau descend vers le Cœur de l'Outremonde : Bas sur sa bouche pour y entrer.",
                      (_k, 1): "Le Cœur de l'Outremonde : tout ce que tu as trouvé y sert. Ce tuyau remonte : Bas sur sa bouche."})
# 800 salles par région: the couture from a piece of a band to the next one, inside the region (EN_PLUS).
PLUS_LOIN = {"nuages": ("Ce tuyau mène plus loin dans la Mer de nuages : Bas sur sa bouche pour y entrer.",
                        "Ce tuyau ramène vers le reste de la Mer de nuages : Bas sur sa bouche."),
             "sables": ("Ce tuyau mène plus loin dans les Sables creux : Bas sur sa bouche pour y entrer.",
                        "Ce tuyau ramène vers le reste des Sables creux : Bas sur sa bouche."),
             "forge": ("Ce tuyau mène plus loin dans la Forge noyée : Bas sur sa bouche pour y entrer.",
                       "Ce tuyau ramène vers le reste de la Forge noyée : Bas sur sa bouche."),
             "conduits": ("Ce tuyau mène plus loin dans les Conduits : Bas sur sa bouche pour y entrer.",
                          "Ce tuyau ramène vers le reste des Conduits : Bas sur sa bouche."),
             "lacs": ("Ce tuyau descend plus loin dans les Lacs du dessous : Bas sur sa bouche pour y entrer.",
                      "Ce tuyau remonte, toujours dans les Lacs du dessous : Bas sur sa bouche."),
             "cite": ("Ce tuyau descend plus loin dans la Cité des engrenages : Bas sur sa bouche pour y entrer.",
                      "Ce tuyau remonte, toujours dans la Cité des engrenages : Bas sur sa bouche."),
             "jardins": ("Ce tuyau descend plus loin dans les Jardins à l'envers : Bas sur sa bouche pour y entrer.",
                         "Ce tuyau remonte, toujours dans les Jardins à l'envers : Bas sur sa bouche."),
             "galeries": ("Ce tuyau descend plus loin dans les Galeries de poussière : Bas sur sa bouche pour y entrer.",
                          "Ce tuyau remonte, toujours dans les Galeries de poussière : Bas sur sa bouche."),
             "archipel": ("Ce tuyau descend plus loin dans l'Archipel des lunes : Bas sur sa bouche pour y entrer.",
                          "Ce tuyau remonte, toujours dans l'Archipel des lunes : Bas sur sa bouche."),
             "ciel": ("Ce tuyau descend plus loin dans le Ciel des épaves : Bas sur sa bouche pour y entrer.",
                      "Ce tuyau remonte, toujours dans le Ciel des épaves : Bas sur sa bouche."),
             "cristal": ("Ce tuyau descend plus loin dans les Cavernes de cristal : Bas sur sa bouche pour y entrer.",
                         "Ce tuyau remonte, toujours dans les Cavernes de cristal : Bas sur sa bouche."),
             "coeur": ("Ce tuyau descend plus loin dans le Cœur de l'Outremonde : Bas sur sa bouche pour y entrer.",
                       "Ce tuyau remonte, toujours dans le Cœur de l'Outremonde : Bas sur sa bouche.")}
for _c, _ident in EN_PLUS:
    if any(f == _ident for f, _ in FICHIERS):
        _k = [f for f, _ in FICHIERS].index(_ident)
        COUTURE_TEXTE[_k, 0], COUTURE_TEXTE[_k, 1] = PLUS_LOIN[_ident.rsplit("_", 1)[0]]
for k, (up, low, hxs) in sorted(cousus.items()):
    for R, other, sens in (rooms[up], low, 0), (rooms[low], up, 1):
        hx = hxs[sens] if isinstance(hxs, tuple) else hxs  # a couture from afar: a column in each room
        sol = R.F - (LEVE if region(R.id) == "nuages" else 0)  # 2.238: in the Nuages, on the cloud of its threshold
        L.obj("pipe", [(hx + 2) * T, (sol - 2) * T, 2 * T, 2 * T], props={"fichier": FICHIERS[fichier_de(other)][0], "vers": "couture_" + other},
              oid="couture_" + R.id)
        L.sign(hx + 6, sol, COUTURE_TEXTE[k, sens])
        if sens:  # the file below starts on its pipe
            force[L.start(hx + 3, sol - 2)] = k


# The camera keeps to the room Nova is in: a hidden room stays hidden until she is in it (after the rooms' own zones:
# the first zone holding her wins).
# 2.209 : un peu de recul pour lire la salle (« dézoomer si nécessaire ») : 0,75 dans une salle d'une case (une échelle
# entière en 1080p et en 720p), 0,6 dans une plus grande ; une salle cachée garde la vue du jeu.
for rid in sorted(rooms):
    if rooms[rid].view:
        x0, y0, x1, y1 = rooms[rid].view
        cases = rooms[rid].cases[0] * rooms[rid].cases[1] if rid not in hidden and rid not in CACHEES else 0
        if rid in CACHEES:  # (its own id: the zones after it keep their numbers)
            with dans_cachee(rid):
                L.camzone(x0, y0, x1, y1, "clamp", 0.0)
        else:
            L.camzone(x0, y0, x1, y1, "clamp", 0.75 if cases == 1 else 0.6 if cases > 1 else 0.0)

# 2.192, étape 2 : les coffres à clés, leurs clés, l'Épicerie (dans les places restées libres : rien d'autre ne bouge).
# Those delivered are written in LIVRES; those of a release to come are drawn, among the rooms no type has built.
om_objets, drawn = outremonde_om_objets.poser(L, rooms, depth, age, [m["id"] for m in meta_rooms if m["kind"] == "salle" and "type" not in m and m["region"] not in PROPRES], floor_spots)
if drawn and "--freeze" in sys.argv:
    sys.exit("The chests and the keys of the release %s are not in LIVRES (outremonde_om_objets.py) yet: run without --freeze\n"
             "and copy there what is printed. Nothing was written." % ", ".join(map(str, drawn)))
# Étape 3: what only a form of Nova reaches (after everything else: no id before it changes).
passages = outremonde_formes.lay(L, rooms, room_of, meta_rooms, (CW, CH), SEUIL)
passages += [q for r in sorted(outremonde_lacs.PASSAGES) for q in outremonde_lacs.PASSAGES[r]]  # 2.241: the boxes of the forms in the grottoes of the drowned rooms of the Lacs

# 2.193: the Onde énergétique, early on the open route (the third room after the Seuil), in a place left free, written here
# and never edited once released: after everything else (the passages too) and without a draw, so that no released object moves nor changes id.
ONDE = ("r2_1", 17)  # room, column from its left edge


def petit_sanctuaire(R, col, power, text):
    """A stone and its tablet over 14 columns, as in room_sanctuaire, without a balise."""
    x = R.x0 + col
    place = [x * T, (R.F - 8) * T, 14 * T, 8 * T]
    solids = [o["rect"] for o in d["objects"] if o["type"] == "solid" and o["props"].get("collision", True)]
    on = next((o for o in d["objects"] if o["type"] not in ("decor", "light", "emitter", "camera_zone", "secret_area")
               and outremonde_om_objets.touche(place, o["rect"])), None)
    if on or not any(s[1] == R.F * T and s[0] <= place[0] and place[0] + place[2] <= s[0] + s[2] for s in solids):
        sys.exit("%s: the tablet %s (column %d) %s. What is delivered never moves: change what the room lays there.\n"
                 "Nothing was written." % (R.id, power, col, "has %s on its place" % on["type"] if on else "has no floor under it"))
    L.solid(x + 4, R.F - 2, x + 10, R.F, "ruin_stone")
    # One tile lower than in room_sanctuaire: walking over the stone takes it (the first tablet met is never passed under).
    L.power(x + 7, R.F - 3.5, power, text)
    L.decor("ruin_pillar", x + 2, R.F, "bg_decor")
    L.light(x + 7, R.F - 5, "#59e3ff", 160, 0.12)
    L.emitter(x, R.F - 12, x + 14, R.F, "abyss_motes", 1.5)


petit_sanctuaire(rooms[ONDE[0]], ONDE[1], "wave", "L'Onde énergétique : frappe les ennemis de loin, sans t'en approcher.")
# Étape 4 : le terrain de la base et la Brocante, au Seuil (rien d'autre ne bouge, aucun nom gardé).
om_base = outremonde_om_base.poser(L, rooms)
om_boutiques = outremonde_om_boutiques.poser(L, rooms)  # the Cartographe and the Forge d'Ardoise, at the Seuil


def bande_libre(R, side):
    """Rien dans la bande d'un recoin, que du décor (les passages, les coffres, les cages des formes y sont déjà)."""
    a, b, c, e = (v * T for v in bande(R, side))
    return not any(o["type"] not in ("decor", "light", "emitter", "camera_zone", "secret_area")
                   and outremonde_om_objets.touche([a, b, c - a, e - b], o["rect"]) for o in d["objects"])


# 2.202 : les recoins des salles ordinaires livrées avant, après tout le reste : rien de livré ne bouge ni ne change de nom.
if max(age.values()) >= RECOIN_DEPUIS:
    recoins = RECOINS_ANCIENS
    if recoins is None:
        anciens = sorted(m["id"] for m in meta_rooms
                         if m["kind"] == "salle" and "type" not in m and age[m["id"]] < RECOIN_DEPUIS and rooms[m["id"]].cases == (1, 1))
        recoins = [(r, c[0]) for r in anciens
                   for c in [[s for s in random.Random("outremonde recoin " + r).sample("we", 2) if bande_libre(rooms[r], s)]] if c]
        print("release %d, for RECOINS_ANCIENS in outremonde.py (%d salles):\n%r" % (RECOIN_DEPUIS, len(recoins), recoins))
        if "--freeze" in sys.argv:
            sys.exit("The recoins of the release %d are not in RECOINS_ANCIENS (outremonde.py) yet: run without --freeze and copy\n"
                     "there what is printed. Nothing was written." % RECOIN_DEPUIS)
    coeurs = 0
    for r, c in recoins:
        coeur = coeurs < 3 and random.Random("outremonde recoin coeur " + r).random() < 0.1  # trois cœurs au plus
        coeurs += coeur
        if not bande_libre(rooms[r], c):
            sys.exit("%s: something stands in the wall's band of its recoin (%s), delivered: a passage added since must go\n"
                     "elsewhere (passe). Nothing was written." % (r, c))
        recoin_haut(rooms[r], c, coeur)

# 2.206 : l'embuscade des salles ordinaires, celles livrées comprises, comme dans les niveaux classiques : au milieu de la
# salle, ses passages se ferment et des vagues de créatures endormies se lèvent ; plus profond, plus de vagues et plus de
# créatures. Après tout le reste et par des tirages à elle : rien de livré ne bouge ni ne change de nom. Gagnée, la salle
# est réussie : l'embuscade ne revient plus. Ni dans une salle à balise (Nova y revient), ni tout près du Seuil.
EMBUSCADE_DES = 2  # la profondeur de la première


TRESORS = ("om_coffre", "om_objet", "om_marchand")  # no creature is born on them (tests/test_outremonde_objets.cpp)


def embuscade_troupe(dp):
    """[(vagues de créatures : au sol, en vol)] selon la profondeur : 2 vagues de 3 près du Seuil, 3 vagues de 5 passé 40
    (la plupart des salles du monde de la 2.206 sont entre 30 et 59). Quatre vagues de 5 : le solveur ne trouvait plus
    la montée d'une salle quand Nova arrive par le bas, en 12 minutes."""
    vagues, n = (2, 3) if dp < 15 else (2, 4) if dp < 25 else (3, 4) if dp < 40 else (3, 5)
    vol = 0 if dp < 6 else 1 if dp < 25 else 2
    return [(n - vol, vol)] * vagues


def embuscade(R, objs=None):
    """(`objs`: what may touch the room, a superset in any order; all of the world when left out.)"""
    objs = d["objects"] if objs is None else objs
    rng = random.Random("outremonde embuscade " + R.id)
    dp = depth[R.id]
    portes = []
    for side, sol in R.doors:  # les portes ouvertes de ses murs ; un mur secret, un cristal restent comme ils sont
        if door_cut.get(((R.x0 if side == "w" else R.x1) // CW, (sol - 1) // CH), (None,))[0] == "open":
            portes.append(L.door(R.x0 + 1 if side == "w" else R.x1, sol - DOOR_H, DOOR_H, open_=True))
    for hx, way in R.holes:  # ses trous : une porte couchée sous la branche du plafond, ou du sol
        y = R.y0 if way == "n" else R.y1
        if hole_cut.get((hx // CW, y // CH), (0, None))[1] == "open":
            portes.append(L.obj("door", [hx * T, (y + 1) * T, HOLE_W * T, T], props={"open": True}, rotation=90))
    # jamais sur une créature déjà éveillée dans la salle : trois cases autour d'elle (pied, en tuiles)
    vifs = [((o["rect"][0] + o["rect"][2] / 2) / T, (o["rect"][1] + o["rect"][3]) / T) for o in objs if o["type"] == "enemy"
            and not o["props"].get("dormant") and R.x0 * T <= o["rect"][0] < R.x1 * T and R.y0 * T <= o["rect"][1] < R.y1 * T]
    seul = lambda x, y: all(abs(x - a) >= 3 or abs(y - b) >= 3 for a, b in vifs)
    sol = [x for x in floor_spots(R, 3) if R.X0 + 8 <= x <= R.x1 - 11 and seul(x + 1.5, R.F)] or list(range(R.X0 + 8, R.x1 - 11, 3))
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 3) for y in (R.F - 7, R.F - 10, R.F - 13) if R.free(x - 1, y - 2, x + 2, y + 1) and seul(x, y)] \
        or [(x, R.F - 8) for x in range(R.X0 + 8, R.x1 - 8, 4)]
    sortes = GROUND_EASY if dp <= 7 else GROUND_HARD + ["aubier"]
    murs = [o["rect"] for o in objs if o["type"] in ("solid", "door", *TRESORS) and o.get("props", {}).get("collision", True)
            and o["rect"][0] < R.x1 * T and R.x0 * T < o["rect"][0] + o["rect"][2] and o["rect"][1] < R.y1 * T and R.y0 * T < o["rect"][1] + o["rect"][3]]

    eveilles = [o["rect"] for o in objs if o["type"] == "enemy" and not o["props"].get("dormant")
                and R.x0 * T <= o["rect"][0] < R.x1 * T and R.y0 * T <= o["rect"][1] < R.y1 * T]  # « seul » a pu manquer de place

    def creature(kind, x, y):  # une créature, si elle ne touche ni la roche, ni une porte, ni une créature éveillée
        n = len(d["objects"])
        i = L.enemy(kind, x, y, patrol_tiles=2, face_left=rng.random() < 0.5, dormant=True)
        ex, ey, ew, eh = d["objects"][n]["rect"]
        if any(ex < a + c and a < ex + ew and ey < b + e and b < ey + eh for a, b, c, e in murs + eveilles):
            del d["objects"][n]
            return None
        return i

    vagues = []
    for au_sol, en_vol in embuscade_troupe(dp):
        v = [creature(ronce(rng.choice(sortes), dp, R.x0, R.y0, x), x + 1.5, R.F) for x in espaces(rng, sol, au_sol)]
        v += [creature(ronce(rng.choice(FLYING), dp, R.x0, R.y0, x, y), x, y) for x, y in rng.sample(air, min(en_vol, len(air)))]
        if any(v):
            vagues.append(",".join(filter(None, v)))
    if not vagues:
        return None
    zone = L.combat(R.X0 + 3, R.Y0 + 4, R.x1 - 3, R.F, doors=",".join(portes), waves=";".join(vagues), lock=False)
    if len(vagues) >= 3:  # de quoi tenir jusqu'au bout
        L.orb("health_orb", (R.X0 + R.x1) / 2, R.F - 1.5)
    K.reussie(R, zone, "cleared", retirer=[zone, *portes])
    R.noms = K.passages(R)
    P = sorted(R.noms)
    if len(P) >= 2:
        K.preuve(R, "l'embuscade, de %s à %s" % (P[0], P[-1]), P[0], P[-1], mode="NO_DEATH")
    return zone



# 2.206 : à la découverte, au moins 3 créatures dans une salle d'une case, 5 dans deux, 7 dans trois, 10 au-delà (les vagues
# d'une embuscade, endormies, ne comptent pas). Ni au Seuil, ni chez le gardien, ni dans un sanctuaire, une salle cachée, une
# salle à balise, une halte, ni là où une dalle se foule (une créature la presserait). Après tout le reste, par des tirages à
# elles : rien de livré ne bouge ni ne change de nom.
def peupler(R, m):
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 10)
    box = [R.x0 * T, R.y0 * T, R.x1 * T, R.y1 * T]
    dedans = lambda o: box[0] <= o["rect"][0] + o["rect"][2] / 2 < box[2] and box[1] <= o["rect"][1] + o["rect"][3] / 2 < box[3]
    ici = [o for o in d["objects"] if dedans(o)]
    if any(o["type"] == "pressure_plate" for o in ici):
        return 0
    manque = veut - sum(o["type"] == "enemy" and not o["props"].get("dormant") and not o["props"].get("boss") for o in ici)
    if manque <= 0:
        return 0
    rng = random.Random("outremonde peuple " + R.id)
    dp = depth.get(R.id, 0)
    murs = [o["rect"] for o in ici if o["type"] in ("solid", "door") and o.get("props", {}).get("collision", True)]
    calmes = R.calmes
    # Never on top of a creature already awake there: a tile and a half left free on each side (the embuscades come
    # after, and their sleepers keep three tiles away from these).
    betes = [(a - 1.5 * T, b - T, c + 3 * T, e + 2 * T) for a, b, c, e in (o["rect"] for o in ici if o["type"] == "enemy" and not o["props"].get("dormant"))]
    libre = lambda x0, y0, x1, y1: not any(x0 * T < a + c and a < x1 * T and y0 * T < b + e and b < y1 * T for a, b, c, e in murs + calmes + betes)
    sol = [x for x in floor_spots(R, 3) if R.X0 + 8 <= x <= R.x1 - 11 and not hits(R, x, x + 3) and libre(x, R.F - 4, x + 3, R.F)]
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 3) for y in (R.F - 8, R.F - 12, R.F - 16)
           if R.free(x - 1, y - 2, x + 2, y + 1) and libre(x - 1, y - 2, x + 2, y + 1)]
    sortes = GROUND_EASY if dp <= 7 else GROUND_HARD + ["aubier"]
    rares = [k for k, des in RARES if dp >= des]  # 2.209 : les plus rares, plus loin du Seuil (une sur dix, puis une sur cinq)
    vol = min(len(air), manque // 3 if dp >= 4 else 0)
    sols = espaces(rng, sol, manque - vol)
    vol = min(len(air), manque - len(sols))  # what the floor cannot hold flies: the count first, even near the Seuil
    poses = 0
    tresors = [o["rect"] for o in ici if o["type"] in TRESORS]

    def pose(kind, x, y, **kw):  # dropped when it touches the rock, a door or a chest (the draws stay the same)
        n = len(d["objects"])
        L.enemy(kind, x, y, **kw)
        ex, ey, ew, eh = d["objects"][n]["rect"]
        if any(ex < a + c and a < ex + ew and ey < b + e and b < ey + eh for a, b, c, e in murs + tresors):
            del d["objects"][n]
            return 0
        return 1

    nid = False
    for x in sols:
        rare = rares and rng.random() < (0.2 if dp >= 40 else 0.1)
        kind = rng.choice(rares) if rare else rng.choice(sortes)
        if kind == "couvain" and nid:
            kind = rng.choice(sortes)  # un seul nid par salle : il relâche ses Phyllies sans fin
        nid = nid or kind == "couvain"
        kind = ronce(kind, dp, R.x0, R.y0, x)
        poses += pose(kind, x + 1.5, R.F, patrol_tiles=0 if kind in ("lumignon", "couvain") else 4, face_left=rng.random() < 0.5)
    for x, y in rng.sample(air, vol):
        poses += pose(ronce(rng.choice(FLYING), dp, R.x0, R.y0, x, y), x, y, patrol_tiles=3)
    return poses


def peupler_nuages(R):
    """2.236, la Mer de nuages : 3 à 10 créatures selon la taille de la salle, par des tirages à elles (rien d'autre ne bouge).
    Sur les nuages qui ne bougent pas, loin des passages, une par nuage : le Virebise et son croissant de bise qui revient, et
    une salle sur deux un seul Tonnebond, dont l'atterrissage fait trembler toute la salle. Dans le ciel, au-dessus des
    nuages, les Piqueciels qui se placent au-dessus de Nova et piquent sur elle."""
    outremonde_nuages_astres.poser(R, G)  # 1er janvier : une mini-planète, des ancres de grappin ou un pont renversé, à côté du chemin
    rng = random.Random("outremonde nuages peuple " + R.id)
    debut = len(d["objects"])
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 10)
    box = [R.x0 * T, R.y0 * T, R.x1 * T, R.y1 * T]
    ici = [o for o in d["objects"] if box[0] <= o["rect"][0] + o["rect"][2] / 2 < box[2] and box[1] <= o["rect"][1] + o["rect"][3] / 2 < box[3]]
    murs = [o["rect"] for o in ici if o["type"] in ("solid", "door") or o["type"] in TRESORS]
    loin = lambda a, b, c, e: not any(a < x + w and x < c and b < y + h and y < e for x, y, w, h in murs + R.calmes)
    nuages = [(x0, x1, y) for x0, x1, y in getattr(R, "nuages", []) if R.X0 + 8 <= x0 and x1 <= R.x1 - 8 and loin(x0 * T, (y - 2) * T, x1 * T, y * T)]
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.Y0 + 5, R.F - 13, 4)
           if R.free(x - 1, y - 2, x + 2, y + 1) and loin((x - 1) * T, (y - 2) * T, (x + 2) * T, (y + 1) * T)]
    vol = min(len(air), max(1, veut // 3))
    sols = rng.sample(nuages, min(len(nuages), veut - vol))
    vol = min(len(air), veut - len(sols))  # what the clouds cannot hold flies
    poses = 0
    tonne = rng.random() < 0.5
    for x0, x1, y in sols:
        kind = "tonnebond" if tonne else "virebise"
        tonne = False
        L.enemy(kind, (x0 + x1) / 2, y, patrol_tiles=0, face_left=rng.random() < 0.5)
        poses += 1
    piques = rng.sample(air, vol)
    for x, y in piques:
        L.enemy("piqueciel", x, y, patrol_tiles=3)
        poses += 1
    poses += peupler_ciel(R, nuages, sols, [a for a in air if all(abs(a[0] - x) > 4 or abs(a[1] - y) > 4 for x, y in piques)])
    return poses + outremonde_nuages_faune.peupler(R, G, nuages, sols, air, ici, debut)  # 1er janvier : la faune du ciel, ses tirages à elle


CIEL = ("zebrelle", "alourdine", "crevenue")  # the fliers of the second wave, one by one in the sky


def peupler_ciel(R, nuages, sols, air):
    """La Mer de nuages, suite : 1 à 3 créatures de plus par salle selon sa taille, par des tirages à elles (ce que
    peupler_nuages a posé ne bouge pas). Une salle sur trois, un Givron sur un nuage resté libre (il ne le quitte jamais) ; une
    salle sur trois, une paire de Jumeclairs de part et d'autre du vide entre deux nuages voisins, leur fil d'éclair en travers
    du saut ; le reste dans le ciel : Zébrelle, Alourdine ou Crèvenue, loin des Piqueciels."""
    rng = random.Random("outremonde nuages ciel " + R.id)
    veut = {1: 1, 2: 2, 3: 2}.get(R.cases[0] * R.cases[1], 3)
    poses = 0
    faits = []

    def pose(kind, x, y, patrol, face_left=False):
        """An id of its own (the room, its rank): no other number of the world moves."""
        w, h = enemy_size(kind)
        faits.append(L.obj("enemy", [x * T - w / 2, y * T - h, w, h], props={"enemy": kind, "faceLeft": face_left, "patrol": patrol * T,
                                                                             "dormant": False, "boss": False},
                           oid="%s_ciel_%d" % (R.id, len(faits))))
    libres = [n for n in nuages if n not in sols and n[1] - n[0] >= 4]
    if libres and rng.random() < 0.34:
        x0, x1, y = rng.choice(libres)
        pose("givron", (x0 + x1) / 2, y, 0, rng.random() < 0.5)
        poses += 1
    if poses < veut and rng.random() < 0.34:
        # Two neighbouring clouds 6 to 12 tiles apart: one Jumeclair over each edge of the gap, 5 tiles above the higher one,
        # out of the room kept over a cloud (their link reaches 220 px: 13 tiles).
        paires = []
        for (a0, a1, ay), (b0, b1, by) in zip(sorted(nuages), sorted(nuages)[1:]):
            y = min(ay, by) - 5
            if 6 <= b0 - a1 <= 12 and y - 2 > R.Y0 + 3 and R.free(a1 - 1, y - 2, a1 + 2, y + 1) and R.free(b0 - 2, y - 2, b0 + 1, y + 1):
                paires.append((a1, b0, y))
        if paires:
            a, b, y = rng.choice(paires)
            pose("jumeclair", a, y, 2)
            pose("jumeclair", b, y, 2, True)
            poses += 1
    for x, y in rng.sample(air, min(len(air), veut - poses)):
        pose(rng.choice(CIEL), x, y, 3)
        poses += 1
    return poses


peuples = [0, 0]
for m in meta_rooms:
    R = rooms.get(m["id"])
    if m["kind"] == "salle" and m.get("type") != "halte" and m["id"] not in hidden and R.balise is None:
        n = (outremonde_nuages_boss.seigneur(R, G) or peupler_nuages(R) + outremonde_nuages_boss.champions(R, G)) if m["region"] == "nuages" else REGION_MODULES[m["region"]].peupler(R, G, m) if m["region"] in REGION_MODULES \
            else peupler(R, m)
        peuples[0] += n > 0
        peuples[1] += n
print("créatures à la découverte : %d de plus dans %d salles" % (peuples[1], peuples[0]))

# The embuscades after the creatures of the discovery: their sleepers keep three tiles away from every creature awake
# (« seul »), so none wakes inside another.
def indexer(objets):
    index = {}
    for o in objets:
        x, y, w, h = o["rect"]
        for cx in range(int(x // T) // CW, int((x + w) // T) // CW + 1):
            for cy in range(int(y // T) // CH, int((y + h) // T) // CH + 1):
                index.setdefault((cx, cy), []).append(o)
    return index


embuscades = 0
_emb, _emb_n = None, 0  # the grand monde: the objects by cell (indexer), each room reading only its own (the same, in its time)
for m in meta_rooms:
    R = rooms.get(m["id"])
    if m["kind"] == "salle" and "type" not in m and m["id"] not in hidden and R.balise is None and depth.get(m["id"], 0) >= EMBUSCADE_DES \
            and m["region"] not in PROPRES:
        if _emb is None:
            _emb, _emb_n = indexer(d["objects"]), len(d["objects"])
        elif len(d["objects"]) > _emb_n:
            for _c, _os in indexer(d["objects"][_emb_n:]).items():
                _emb.setdefault(_c, []).extend(_os)
            _emb_n = len(d["objects"])
        _vus = {}
        for _cx in range(R.x0 // CW, R.x1 // CW):
            for _cy in range(R.y0 // CH, R.y1 // CH):
                for _o in _emb.get((_cx, _cy), ()):
                    _vus[id(_o)] = _o
        if embuscade(R, list(_vus.values())):
            m["reussie"] = R.reussie
            embuscades += 1
print("embuscades : %d salles ordinaires" % embuscades)


# 2.209 : chaque salle garnie jusqu'à 80 % de sa place (docs/OUTREMONDE_SALLES.md, « Garnir ») : branches, plateformes qui
# tournent, une niche qu'ouvre un pouvoir, une corniche à liane. Après tout le reste (créatures et embuscades comprises), par
# des tirages à elle : rien de livré ne bouge ni ne change de nom.

def garnir_salle(R, mine):
    """2.209 : la salle garnie jusqu'à 80 % (outremonde_garnir), après tout le reste : ce qu'elle tient reste où il est, rien
    de livré ne bouge ni ne change de nom, et son propre hasard ne change pas les tirages des autres."""
    rng = random.Random("garnir " + R.id)
    reserve = list(R.taken if R.pris is None else R.pris) + [porte(R, side, sol) for side, sol in R.doors] + [trou(R, hx, way) for hx, way in R.holes]
    reserve += [(R.x0 + a - 1, R.F - 7, R.x0 + b + 1, R.F) for a, b in places(R)]
    reserve += [(int(x // T), int(y // T), int(-(-(x + w) // T)), int(-(-(y + h) // T))) for x, y, w, h in R.calmes]
    if R.balise is not None:
        reserve.append((R.balise - 5, R.F - 7, R.balise + 5, R.F))
    trous = [(hx - 1, hx + HOLE_W + 1) for hx, way in R.holes if way == "s"]

    def dernier(oid):
        return d["objects"][-1]

    def bombe(x, y0, y1):
        mur = dernier(L.cracked_wall(x, y0, y1, 1))
        return mur

    def avec(o, **p):  # 2.221 : ses propriétés en plus
        o.setdefault("props", {}).update(p)
        return o

    poser = {
        "branche": lambda x, y, w: dernier(L.oneway(x, x + w, y, BRANCH)),
        "orbite": lambda x, y, w, rx, ry, ph: dernier(L.obj("moving_platform", [x * T, y * T, w * T, T], "gameplay", {
            "dx": rx * T, "dy": ry * T, "speed": 55, "orbit": True, "oneway": True, "phase": round(ph, 3), "active": True,
            "triggered": False, "wait": 0})),
        "roche": lambda a, b, c, e: dernier(L.solid(a, b, c, e, ROCK)),
        "porte_pouvoir": lambda x, y0, y1, pw: dernier(L.gate(x, y0, 1, y1 - y0, pw)),
        "roche_felee": bombe,
        "eclats": lambda x, y, n: [L.shard(x + i, y) for i in range(n)] and d["objects"][-1],
        "bloc_liane": lambda x, y, n: dernier(L.hit_block(x, y, "vine", n)),
        "bloc_eclats": lambda x, y, n: dernier(L.hit_block(x, y, "shards", n)),
        "caisse": lambda x, y_sol: dernier(L.carry_block(x, y_sol)),
        "bombe": lambda x, y: dernier(L.bomb(x, y)),
        "brique": lambda x, y: dernier(L.hit_block(x, y, "brick")),
        "volant": lambda x, y: dernier(L.enemy(rng.choice(FLYING), x, y, patrol_tiles=3)),
        "tapis": lambda x0, x1, y, v: dernier(L.conveyor(x0, x1, y, v)),
        # 2.221 (l'étape 2 bis) : le bloc invisible à liane, les couleurs de la salle (son groupe), le passage d'un levier
        "bloc_cache": lambda x, y, n: avec(dernier(L.hit_block(x, y, "vine", n)), invisible=True),
        "couleur": lambda a, b, c, e, color: avec(dernier(L.color_block(a, b, c, e, color)), group=R.id),
        "interrupteur": lambda x, y_sol: avec(dernier(L.color_switch(x, y_sol)), group=R.id),
        "passage": lambda a, b, c, e: dernier(L.color_block(a, b, c, e, "green")),
        "levier": lambda x, y_sol, cibles, duree: dernier(L.timed_lever(x, y_sol, ",".join(cibles), duree)),
        "secret": lambda a, b, c, e, message: dernier(L.secret(a, b, c, e, message)),
    }
    typee = (R.fiche or {}).get("type")
    # 2.212 : jusqu'à deux volantes de plus que ce que la salle veut à la découverte (peupler), seulement là où peupler en pose
    calme = typee or R.balise is not None or any(o["type"] == "pressure_plate" for o in mine)
    eveillees = sum(o["type"] == "enemy" and not o["props"].get("dormant") for o in mine)
    volants = 0 if calme else max(0, {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 10) + 2 - eveillees)
    # 2.213 : les salles ordinaires ont leurs branches en série de mécanismes (outremonde_garnir, étape 6), selon leur nom :
    # le hasard, lui, ne change pas. Des appuis au rythme (une fois sur deux en vague), des tapis, ou (2.214) des branches
    # qui s'effritent.
    h = zlib.crc32(R.id.encode())
    serie = None if calme else ("vague" if h // 3 % 2 else "rythme", "tapis", "effrite")[h % 3]
    # 2.216 : une salle sur quatre porte des caisses (outremonde_garnir, « caisse »), prise aux trois autres séries.
    if serie and h // 5 % 4 == 0:
        serie = "caisse"
    # 2.221 : une niche de plus, en hauteur, qu'on atteint par un bloc invisible à liane, deux couleurs ou un passage à
    # minuterie, selon son nom ; son propre hasard (« cachee ») : ce qui précède ne change pas d'un octet.
    cachee = None if calme else (("liane", "couleur", "minuterie")[h // 11 % 3], random.Random("cachee " + R.id))
    fait, avant, apres = outremonde_garnir.garnir((R.x0, R.y0, R.x1, R.y1, R.X0, R.Y0, R.F), mine, poser, rng, reserve=reserve,
                                                  trous=trous, typee=typee, volants=volants, serie=serie, cachee=cachee)
    GARNIES[R.id] = (round(avant, 3), round(apres, 3), fait)




GARNIES = {}
_avant_garnir = len(d["objects"])


_index = indexer(d["objects"])
# 2.219: a room rebuilt (R.ombre) is seen by its neighbours as it was: what spills over their walls stays the same
_refaits = {id(o) for R in rooms.values() if R.ombre for o in R.objets}
_avant = indexer([o for o in d["objects"] if id(o) not in _refaits] + [o for R in rooms.values() for o in R.ombre]) if _refaits else _index
for m in meta_rooms:
    R = rooms.get(m["id"])
    if m["kind"] == "salle" and m["id"] not in hidden and m["region"] not in PROPRES:  # 2.235 : les mécanismes des Racines
        vus, mine = set(), []
        for cx in range(R.x0 // CW, R.x1 // CW):
            for cy in range(R.y0 // CH, R.y1 // CH):
                for o in (_index if R.ombre else _avant).get((cx, cy), []):
                    x, y, w, h = o["rect"]
                    if id(o) not in vus and x < R.x1 * T and R.x0 * T < x + w and y < R.y1 * T and R.y0 * T < y + h:
                        vus.add(id(o))
                        mine.append(o)
        garnir_salle(R, mine)
del _index, _avant
garnis = {o["id"] for o in d["objects"][_avant_garnir:] if o["type"] == "shard"}
g = list(GARNIES.values())
print("garnir : %d salles, %.0f %% → %.0f %% en moyenne ; %d au-dessus de 80 %% (%d avant) ; %s" % (
    len(g), 100 * sum(a for a, _, _ in g) / len(g), 100 * sum(b for _, b, _ in g) / len(g), sum(b >= 0.8 for _, b, _ in g),
    sum(a >= 0.8 for a, _, _ in g), ", ".join("%s %d" % (k, sum(f.get(k, 0) for _, _, f in g)) for k in ("branches", "orbites", "niches", "lianes", "volants", "rythme", "vague", "tapis", "effrite", "caisse", "caisses", "sommets", "liane", "couleur", "minuterie"))))


# 2.210 (simulation 36) : plus loin du Seuil, les mêmes créatures plus fortes (le jeu : EnemySpawnEntity, « force ») : leurs
# PV, leurs coups et ce qu'elles rapportent × la force, leurs attaques (f + 1) / 2 fois plus souvent. Un quart de plus tous les
# 20 de profondeur, jusqu'à × 2 ; jamais un gardien ni un champion (« boss »), qui ont leur propre force.
def force_de(dp):
    return min(2.0, 1 + 0.25 * (dp // 20))


_salle_de = {(cx, cy): rid for rid, R in rooms.items() for cx in range(R.x0 // CW, R.x1 // CW) for cy in range(R.y0 // CH, R.y1 // CH)}
forces = {}
for o in d["objects"]:
    if o["type"] == "enemy" and not o["props"].get("boss"):
        x, y, w, h = o["rect"]
        rid = _salle_de.get((int((x + w / 2) // T) // CW, int((y + h / 2) // T) // CH))
        f = force_de(depth.get(rid, 0)) if rid else 1.0
        if f > 1.0:
            o["props"]["force"] = f
        forces[f] = forces.get(f, 0) + 1
del _salle_de
print("force selon la profondeur : %s" % ", ".join("× %g : %d" % (f, n) for f, n in sorted(forces.items())))
# 2.243 : les recoins qu'une forme seule atteint, après tout le reste (les coffres, les passages des formes, les créatures,
# Garnir) : ils ne déplacent rien de ce qui est posé avant eux ; ids nouveaux, livrés dans outremonde_secrets_livres.txt.
_avant_recoins = len(d["objects"])  # chantier « plus dur » : ce qui suit n'est jamais durci
passages = passages + outremonde_secrets.poser(G)
# 2.244 : les mécanismes des régions de leur propre module, après les recoins (ils n'en déplacent aucun) ; livrés dans
# outremonde_mecaniques_livres.txt.
outremonde_mecaniques.poser(G)
# 2.244 : le plan de l'armure de chaque région ouverte et son matériau, après tout (ids nouveaux, rien ne bouge).
print("armures : %s" % ", ".join("%s %d" % (r, len(v)) for r, v in sorted(outremonde_armures_plans.poser(G).items())))

# Chantier « plus dur » (30 décembre) : le platforming des salles ordinaires, après tout le reste (outremonde_durcir.py).
print("durcir : %s" % "; ".join("%s %s" % (r, ", ".join("%s %d" % kv for kv in sorted(n.items())))
                                 for r, n in sorted(outremonde_durcir.poser(G, _avant_recoins).items())))


# 800 salles par région (2.245): the chests and keys a band's tree asks for (progression_bande), when its module did not lay
# them (the Lacs drew their plan before their band had a tree: lacs_2, lacs_3 of the 2.243 had none). Only additions, after
# all the rest: a wooden chest or its bronze key on a floor where nothing stands (outremonde_armures_plans' rule, as wide
# as a chest), nothing else moves; after durcir, which reshapes a room around what it holds.
def _place_libre(R, large):
    """[x, y] px (top-left) where a box `large` px wide and as high stands on a floor of the room with nothing on it."""
    box = [R.x0 * T, R.y0 * T, (R.x1 - R.x0) * T, (R.y1 - R.y0) * T]
    ici = [o for o in d["objects"] if outremonde_armures_plans.touche(o["rect"], box)]
    durs = [o["rect"] for o in ici if o["type"] not in outremonde_armures_plans.CALMES]
    for o in sorted((o for o in ici if o["type"] in outremonde_armures_plans.SOLS and o["props"].get("collision", True)),
                    key=lambda o: (-o["rect"][1], o["rect"][0])):  # the lowest floors first
        x0, top, w, _ = o["rect"]
        for x in range(int(x0) + 8, int(x0 + w) - large - 8, T):
            garde = [x - 8, top - large - 24, large + 16, large + 24]
            if not (box[0] + 3 * T <= garde[0] and garde[0] + garde[2] <= box[0] + box[2] - 3 * T and box[1] + 2 * T <= garde[1]):
                continue
            if not any(outremonde_armures_plans.touche(garde, r) for r in durs):
                return [x, top - large]
    return None


# Delivered (--freeze), they are written in outremonde_rattrapage_livres.txt and laid again as they were, before anything
# is drawn: a chest a save opened never moves (the room's floor may change since: a nook, a mechanism).
RATTRAPAGE_LIVRES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "outremonde_rattrapage_livres.txt")
_rox, _roy = SEUIL[0] * CW * T, SEUIL[1] * CH * T
_rlivres = json.load(open(RATTRAPAGE_LIVRES, encoding="utf-8"))["objets"] if os.path.exists(RATTRAPAGE_LIVRES) else []
for _i, _o in enumerate(_rlivres):
    _r = [_o["rect"][0] + _rox, _o["rect"][1] + _roy] + list(_o["rect"][2:])
    _gene = [q for q in d["objects"] if q["type"] not in outremonde_secrets.CALMES and q["type"] != "enemy"
             and outremonde_secrets.touche(_r, q["rect"])]
    if _gene:
        sys.exit("%s : le %s livré (outremonde_rattrapage_livres.txt) a quelque chose sur sa place, posé depuis (%s %s).\n"
                 "Ce qui est livré ne bouge jamais : pose cet objet ailleurs. Rien n'a été écrit."
                 % (_o["salle"], _o["type"], _gene[0]["type"], _gene[0].get("id", "")))
    L.obj(_o["type"], _r, props=copy.deepcopy(_o["props"]), oid="rattrape_livre_%d" % _i)  # (no number after it shifts)
_rneufs = []
rattrapes, _pris = {}, set()
for _reg in sorted({rg for _, _, rg in NEUVES}):
    _pb = progression_bande(_reg)
    _mod = REGION_MODULES.get(_reg)
    _butins = getattr(_mod, "BOIS", None) or BUTINS_CIEL
    _bande = [r for r in rooms if region(r) == _reg and bande_neuve(r)]
    _boites = [rooms[r].view for r in _bande]
    if any(o["type"] == "om_coffre" and any(x0 * T <= o["rect"][0] < x1 * T and y0 * T <= o["rect"][1] < y1 * T
                                            for x0, y0, x1, y1 in _boites) for o in d["objects"]):
        continue  # its module lays the chests of its band (on a plan of its own): nothing to catch up
    for _k, (_c, _q) in enumerate(zip(_pb["coffres"], _pb["cles"])):
        def _a(rid, quoi):
            dedans = [o for o in d["objects"] if rooms[rid].x0 * T <= o["rect"][0] < rooms[rid].x1 * T
                      and rooms[rid].y0 * T <= o["rect"][1] < rooms[rid].y1 * T]
            return any(o["type"] == "om_coffre" for o in dedans) if quoi == "coffre" else \
                any(o["type"] == "om_objet" and o["props"].get("objet") == "clebronze" for o in dedans)
        if _a(_c, "coffre") or _a(_q, "cle"):
            continue  # its module laid them
        # The chest: in its room, else a step or three up the way (still in the band, never the key's room); the key only
        # with its chest.
        _ou, _r = None, _c
        for _ in range(4):
            if not _r or not bande_neuve(_r) or _r == _q or _r in _pris:
                break
            _p = _place_libre(rooms[_r], 32) if _r not in hidden else None
            if _p is not None:
                _ou = (_r, _p)
                break
            _r = parent.get(_r)
        _pc = _place_libre(rooms[_q], 16)
        if _ou is None or _pc is None:
            print("  rattrapage : pas de place pour le coffre de %s ou sa clé (%s)" % (_c, _q))
            continue
        _r, _p = _ou
        _pris.update((_r, _q))
        L.obj("om_coffre", [_p[0], _p[1], 32, 32], props={"sorte": "bois", "butin": _butins[_k % len(_butins)]},
              oid="%s_rattrape_coffre" % _r)  # (an id of its own: no number after it shifts)
        L.obj("om_objet", [_pc[0], _pc[1] - 12, 16, 16], props={"objet": "clebronze", "n": 1},
              oid="%s_rattrape_cle" % _q)  # (12 px over the floor, as the others)
        for _o, _s in ((d["objects"][-2], _r), (d["objects"][-1], _q)):
            _rneufs.append({"salle": _s, "type": _o["type"], "rect": [_o["rect"][0] - _rox, _o["rect"][1] - _roy] + _o["rect"][2:],
                            "props": copy.deepcopy(_o["props"])})
        rattrapes.setdefault(_reg, []).extend(("coffre", "cle"))
if _rneufs and "--freeze" in sys.argv:
    with open(RATTRAPAGE_LIVRES, "w", encoding="utf-8") as _f:
        _f.write('{"objets": [\n' + ",\n".join(json.dumps(o, ensure_ascii=False, separators=(",", ":"))
                                               for o in _rlivres + _rneufs) + "\n]}\n")
    print("rattrapage : écrit dans outremonde_rattrapage_livres.txt (livrés)")
if rattrapes:
    print("rattrapage des bandes : %s" % ", ".join("%s %d coffres, %d clés" % (r, v.count("coffre"), v.count("cle")) for r, v in sorted(rattrapes.items())))


meta = d["metadata"]
# Grand monde, step 2: the world's frame is the frame of the file delivered in 2.191, where the Seuil's first cell was the
# sixth of the first row. A save keeps places in its pixels (bags left on the ground, portable balise, map seen): when
# the grid grows to the left or upward the file's corner moves in the world, and « origine » says where it is
# (world = file + origine). The game alone converts (outremonde::origineOf); nothing delivered changes place.
SEUIL_2191 = (5, 0)
ORIGINE = [(SEUIL_2191[0] - SEUIL[0]) * CW * T, (SEUIL_2191[1] - SEUIL[1]) * CH * T]
meta["outremonde"] = {
    "version": 1,
    "origine": ORIGINE,
    "regions": [
        {"id": "seuil", "name": "Le Seuil", "color": "#f2c36b"},
        {"id": "racines", "name": "Les Racines suspendues", "color": "#6fd58a"},
        {"id": "nuages", "name": "La Mer de nuages", "color": "#a8a6e8", **outremonde_decors.region_fields("nuages")},
        *({"id": i, "name": n, "color": c, **outremonde_decors.region_fields(i)}  # 2.239: once the region has rooms
          for i, n, c in (("sables", "Les Sables creux", "#e0b46a"), ("forge", "La Forge noyée", "#e0603a"),
                          ("conduits", "Les Conduits", "#5b74d8"),
                          ("lacs", "Les Lacs du dessous", "#7fb0c8"),
                          ("cite", "La Cité des engrenages", "#c9a86a"), ("jardins", "Les Jardins à l'envers", "#c46cff"),
                          ("galeries", "Les Galeries de poussière", "#c4b49a"), ("archipel", "L'Archipel des lunes", "#bdb6a0"),
                          ("ciel", "Le Ciel des épaves", "#3fd0c0"),
                          ("cristal", "Les Cavernes de cristal", "#7fd8e8"),
                          ("coeur", "Le Cœur de l'Outremonde", "#c070d8"))
          if any(region(r) == i for r in rooms)),
    ],
    "rooms": meta_rooms,
    "passages": passages,
}

# What the save names: its id is its place, counted from the Seuil's first cell.
KEPT = {"shard": "fragment", "heart_container": "coeur", "power_unlock": "tablette", "relic": "relique", "checkpoint": "balise",
        **outremonde_om_objets.KEPT}
rename = {}
for o in d["objects"]:
    name = KEPT.get(o["type"]) or ("gardien" if o["type"] == "enemy" and o["props"].get("boss") else None)
    place = o.pop("_place", None)  # 2.238: moved since its release (a balise of the Nuages on its cloud), it keeps its name
    if name:
        x, y, w, h = place or o["rect"]
        if name == "gardien":
            y, h = y + h - 64, 64  # from its feet: a creature of another height in its place keeps its name
        rename[o["id"]] = "%s_%d_%d" % (name, round(x + w / 2 - ox), round(y + h / 2 - oy))
if len(set(rename.values())) != len(rename):
    _deux = {}
    for _i, _n in rename.items():
        _deux.setdefault(_n, []).append(_i)
    sys.exit("two kept objects at the same place: " + "; ".join("%s (%s)" % (n, ", ".join(ids)) for n, ids in sorted(_deux.items())
                                                                 if len(ids) > 1)[:2000] + ". Nothing was written.")
vacant = {}  # room -> its shards' names no longer in place
for i in sorted(frozen.keys() - set(rename.values())):
    if frozen[i] == "shard":
        vacant.setdefault(home(i), []).append(i)
displaced = {}  # room -> its shards that take a released name away from the place it tells
for k, i in sorted(rename.items(), key=lambda e: e[1]):
    if i.startswith("fragment_") and i not in frozen and vacant.get(home(i)):
        displaced[home(i)] = displaced.get(home(i), 0) + 1
        rename[k] = vacant[home(i)].pop(0)
# 2.240: a treasure that a passage into a region opened below has moved (a room of the Mer de nuages laid out again over
# the Sables) keeps its released name when it is the only one of its room to have moved, and the same treasure.
objets_vacants = {}
for i in sorted(frozen.keys() - set(rename.values())):
    if frozen[i] == "om_objet":
        objets_vacants.setdefault(home(i), []).append(i)
if objets_vacants:
    sortes = {}  # released name -> its treasure, as the files delivered hold it
    for _, nom in FICHIERS:
        chemin = os.path.join(ROOT, "data", "outremonde", nom)
        if os.path.exists(chemin):
            with open(chemin, encoding="utf-8") as f:
                sortes.update((o["id"], o["props"].get("objet")) for o in json.load(f)["objects"] if o["type"] == "om_objet")
    nouveaux = {}
    for o in d["objects"]:
        k = rename.get(o["id"])
        if o["type"] == "om_objet" and k not in frozen:
            nouveaux.setdefault(home(k), []).append(o)
    for r, vs in objets_vacants.items():
        ns = nouveaux.get(r, [])
        if len(vs) == 1 and len(ns) == 1 and sortes.get(vs[0]) == ns[0]["props"].get("objet"):
            print("%s : %s déplacé, il garde son nom %s" % (r, ns[0]["props"].get("objet"), vs[0]))
            rename[ns[0]["id"]] = vs[0]
# Delivered so (2.239, frozen with --accept-lost): their shards already carry these names in the world played.
DEPLACES_LIVRES = {"r-6_34", "r0_13", "r0_46", "r2_35", "r6_34", "r8_12"}
moved = sorted(r for r in displaced if rooms[r].fiche and r not in DEPLACES_LIVRES)
if moved and "--accept-lost" not in sys.argv:
    sys.exit("%s: the shards of a room delivered have moved. A room built by a type never changes once delivered: its function,\n"
             "its line in the register and the catalogue it is drawn from stay as they were. Nothing was written." % ", ".join(moved))


def renamed(v):
    """The same, each id under its new name (a card's end, the proofs)."""
    if isinstance(v, dict):
        return {rename.get(k, k): renamed(w) for k, w in v.items()}
    return [renamed(w) for w in v] if isinstance(v, list) else rename.get(v, v) if isinstance(v, str) else v


now = {rename[o["id"]]: o["type"] for o in d["objects"] if o["id"] in rename}
for o in d["objects"]:
    o["id"] = rename.get(o["id"], o["id"])
    for key in ("doors", "waves", "targets"):  # targets (2.218): the levers of the den aim at its guardian
        if o.get("props", {}).get(key):
            v = o["props"][key]  # the game reads a string (propStr): a list (outremonde_mecaniques) is written as one
            o["props"][key] = ",".join(rename.get(i, i) for i in (v if isinstance(v, list) else v.split(",")))
for e in d["events"]:
    e["source"] = rename.get(e["source"], e["source"])
    for a in e["actions"]:
        if a.get("target"):
            a["target"] = ",".join(rename.get(i, i) for i in a["target"].split(","))
for m in meta_rooms:
    if "reussie" in m:
        m["reussie"] = rooms[m["id"]].reussie = renamed(m["reussie"])  # verifier reads the room's
notes = K.verifier()  # the 17 rules of the catalogue, and what each room says of itself: it stops here if one is broken

# 2.228: the rooms an administrator touched up in the game's editor (outremonde_retouches.py, tools/levelgen/retouches/):
# each one replaces what its room owns, after the names and before the guard of the ids released, which covers it too.
retouchees, liens_perdus = outremonde_retouches.appliquer(d["objects"], d["events"], meta_rooms,
                                                         outremonde_retouches.charger({m["id"] for m in meta_rooms}))
if retouchees:
    meta["outremonde"]["retouches"] = retouchees
    present = {o["id"]: o["type"] for o in d["objects"]}
    now = {i: t for i, t in now.items() if present.get(i) == t}
    now.update({o["id"]: o["type"] for o in d["objects"] if o["id"].startswith("rt_")
                and (KEPT.get(o["type"]) or (o["type"] == "enemy" and o.get("props", {}).get("boss")))})
    print("retouches : %s" % ", ".join("%s (n° %d)" % kv for kv in sorted(retouchees.items())))
    if liens_perdus:
        print("retouches, liens d'autres salles vers un objet qui n'y est plus : %s" % ", ".join(liens_perdus))

# 2.242: the admin mode's arrival, now that all is laid (the coutures' pipes, a step of the room): never in a solid. Nova
# (10 × 22 px, feet at the bottom centre) slides along the floor, to the nearest place free inside the room.
_dur = [o["rect"] for o in d["objects"] if (o["type"] == "solid" and o.get("props", {}).get("collision", True))
        or o["type"] == "pipe" or (o["type"] == "door" and not o.get("props", {}).get("open"))]
_dur_index = {}
for _r in _dur:
    for _cx in range(int(_r[0] // T) // CW, int((_r[0] + _r[2]) // T) // CW + 1):
        for _cy in range(int(_r[1] // T) // CH, int((_r[1] + _r[3]) // T) // CH + 1):
            _dur_index.setdefault((_cx, _cy), []).append(_r)


def _arrivee_libre(x, y):
    a, b, c, e = x - 5, y - 22, x + 5, y
    near = {id(r): r for cx in range(int(a // T) // CW, int(c // T) // CW + 1) for cy in range(int(b // T) // CH, int(e // T) // CH + 1)
            for r in _dur_index.get((cx, cy), ())}
    return not any(a < r[0] + r[2] and r[0] < c and b < r[1] + r[3] and r[1] < e for r in near.values())


arrivees_deplacees = []
for m in meta_rooms:
    if not m.get("arrivee") or _arrivee_libre(*m["arrivee"]):
        continue
    x, y = m["arrivee"]
    rx, ry, rw, rh = m["rect"]
    for k in range(1, 4 * CW):
        libre = [xx for xx in (x + k * 4, x - k * 4) if rx + 3 * T <= xx <= rx + rw - 3 * T and _arrivee_libre(xx, y)]
        if libre:
            m["arrivee"] = [libre[0], y]
            arrivees_deplacees.append(m["id"])
            break
if arrivees_deplacees:
    print("arrivées du mode admin déplacées hors d'un solide : %s" % ", ".join(arrivees_deplacees))

# The world is not written while an id released is gone.
lost = sorted(i for i, t in frozen.items() if now.get(i) != t)
if lost and "--accept-lost" not in sys.argv:
    sys.exit("%d ids of %s are gone (or of another type): %s%s\n"
             "Players' saves name them: what was taken there would be there again, a balise would be lost. Nothing was written.\n"
             "A loss that is meant (a room laid out again)? Run again with --accept-lost: they leave the list."
             % (len(lost), os.path.relpath(kept_file, ROOT), ", ".join(lost[:8]), ", ..." if len(lost) > 8 else ""))
if os.environ.get("OM_GRILLE"):  # essais : écrit la grille tirée, pour DELIVERED
    open(os.environ["OM_GRILLE"], "w").write(json.dumps(GRID))
if "--freeze" in sys.argv:
    assert GRID == DELIVERED[-1], "--freeze is for a release: add its grid to DELIVERED first"
    frozen = now



def partager():
    """Étape 5: the world in its files (FICHIERS, cut at COUPES). An object goes in the file of the row its middle is in
    (or where `force` puts it) and must lie inside that file; an event goes with its source and acts in its file only; a
    room's card goes with its room. Each file then carries `ailleurs`: what the others hold that the game counts over the
    whole world (docs/OUTREMONDE_GRAND_MONDE.md: never on the file loaded alone)."""
    spans = [(y0 * T, y1 * T) for y0, y1 in bandes()]
    tops = [c * CH * T for c in COUPES]
    of, objs = {}, [[] for _ in spans]
    for o in d["objects"]:
        x, y, w, h = o["rect"]
        k = force.get(o["id"], sum(y + h / 2 >= t for t in tops))
        if o["type"] == "light" and h <= 2 * T and not (spans[k][0] <= y + 0.01 and y + h <= spans[k][1] + 0.01):
            o["rect"][1] = y = min(max(y, spans[k][0]), spans[k][1] - h)  # a glow on the wall between two files: a few pixels in
        if not (spans[k][0] <= y + 0.01 and y + h <= spans[k][1] + 0.01):
            sys.exit("%s (%s) lies across the cut between two files of the world. Nothing was written." % (o["id"], o["type"]))
        of[o["id"]] = k
        objs[k].append(o)
    evs = [[] for _ in spans]
    for e in d["events"]:
        k = of.get(e["source"])
        cibles = [t for a in e["actions"] for t in (a.get("target") or "").split(",") if t]
        if k is None or any(of.get(t, k) != k for t in cibles):
            sys.exit("the event of %s acts in another file of the world. Nothing was written." % e["source"])
        evs[k].append(e)
    salle = lambda m: sum(m["rect"][1] + m["rect"][3] / 2 >= t for t in tops)
    cartes = [[m for m in meta_rooms if salle(m) == k] for k in range(len(spans))]
    files = []
    for k, (y0, y1) in enumerate(spans):
        tient = {"pouvoirs": sorted(o["props"]["power"] for o in objs[k] if o["type"] == "power_unlock"),
                 "formes": sorted({m["forme"] for m in cartes[k] if m.get("forme")}),
                 "coeurs": {o["id"]: o["props"].get("hearts", 1) for o in objs[k] if o["type"] == "heart_container"},
                 "fragments": sum(o["type"] == "shard" for o in objs[k]),
                 "antres": [{"region": m["region"], "gardiens": [o["id"] for o in objs[k] if o["type"] == "enemy" and o["props"].get("boss")
                                                                   and m["rect"][0] <= o["rect"][0] + o["rect"][2] / 2 < m["rect"][0] + m["rect"][2]
                                                                   and m["rect"][1] <= o["rect"][1] + o["rect"][3] / 2 < m["rect"][1] + m["rect"][3]]}
                            for m in cartes[k] if m["kind"] == "gardien"],
                 "salles": [m["id"] for m in cartes[k]]}
        files.append(tient)
    out = []
    for k, (y0, y1) in enumerate(spans):
        f = {**d, "bounds": [0, y0, W * T, y1 - y0], "objects": objs[k], "events": evs[k],
             "metadata": {**d["metadata"], "outremonde": {**meta["outremonde"], "rooms": cartes[k],
                                                          "passages": [p for p in meta["outremonde"]["passages"] if salle(p) == k]}}}
        if len(spans) > 1:
            autres = [files[j] for j in range(len(spans)) if j != k]
            f["metadata"]["outremonde"]["ailleurs"] = {
                "pouvoirs": sorted(p for a in autres for p in a["pouvoirs"]),
                "formes": sorted({x for a in autres for x in a["formes"]}),
                "coeurs": {i: n for a in autres for i, n in sorted(a["coeurs"].items())},
                "fragments": sum(a["fragments"] for a in autres),
                "antres": [x for a in autres for x in a["antres"] if x["gardiens"]],
                "salles": [i for a in autres for i in a["salles"]]}
        out.append(f)
    return out


# Grand monde: the game refuses a level of more than 50 000 objects (LevelData.cpp, a guard against hostile files). Past
# 45 000 a file is full: the world takes one more (COUPES, FICHIERS), never forced in.
OBJETS_MAX = 90000  # 2.209 : la passe qui garnit les salles (le jeu en lit 100 000 par fichier)
mondes = partager()
for (ident, nom), f in zip(FICHIERS, mondes):
    if len(f["objects"]) > OBJETS_MAX and not os.environ.get("COSMIC_OM_BANC_SANS_LIMITE"):  # the bench alone goes past, outside the repository
        sys.exit("%s: %d objects in one file: at most %d (the game refuses a level past 50 000). Cut the world once more\n"
                 "(COUPES, FICHIERS; docs/OUTREMONDE_GRAND_MONDE.md). Nothing was written." % (nom, len(f["objects"]), OBJETS_MAX))
os.makedirs(os.path.join(ROOT, "data", "outremonde"), exist_ok=True)
print("ronces : %d créatures devenues ronces" % sum(poser_ronces(f["objects"]) for f in mondes))
print("ronces, troisième, quatrième et cinquième vagues : " + ", ".join("%s %d" % kv for kv in sorted(poses_nouvelles.items())))
for (ident, nom), f in zip(FICHIERS, mondes):
    L.data = f
    L.save(os.path.join(ROOT, "data", "outremonde", nom))
L.data = d
# 800 salles par région: a piece of a band (« lacs_3.json ») left by an earlier run of a larger band is taken away, so that the
# index (outremonde_monde.py, which follows « <région>_2 », « _3 »... while they are there) never takes it in.
_ecrits = {nom for (_, nom), _f in zip(FICHIERS, mondes)}
for _rid in ("nuages", "sables", "forge", "conduits", "lacs", "cite", "jardins", "galeries", "archipel", "ciel", "cristal", "coeur"):
    for _n in range(2, 100):
        _nom = "%s_%d.json" % (_rid, _n)
        if _nom not in _ecrits and os.path.exists(os.path.join(ROOT, "data", "outremonde", _nom)):
            os.remove(os.path.join(ROOT, "data", "outremonde", _nom))
            _otes = True
if "_otes" in globals() and os.path.isfile(os.path.join(ROOT, "data", "outremonde", "monde.json")):
    # the index named it: written again, or outremonde_preuve (the lessons' trial world) would look for it
    subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "outremonde_monde.py")], check=True)
if "--freeze" in sys.argv or lost:  # after the world: a save that fails leaves the list as it was
    with open(kept_file, "w", encoding="utf-8") as f:
        f.writelines("%s %s\n" % (i, t) for i, t in sorted(frozen.items()) if now.get(i) == t)
    print("wrote %s: %d ids, %d left out" % (kept_file, len(now.keys() & frozen.keys()), len(lost)))
    with open(GARNIS_FILE, "w", encoding="utf-8") as f:
        f.writelines("%s\n" % i for i in sorted(rename[o] for o in garnis))
if proofs:
    with open(proofs, "w", encoding="utf-8") as f:
        json.dump({"salles": {m["id"]: {"type": m.get("type"), "variante": m.get("variante"), **renamed(K.preuves(rooms[m["id"]])),
                                        **({"lecon": rooms[m["id"]].lecon} if getattr(rooms.get(m["id"]), "lecon", None) else {})}
                              for m in meta_rooms if "type" in m or (m["id"] in rooms and rooms[m["id"]].preuves["preuves"])}}, f, ensure_ascii=False, indent=1)
for release, rs in sorted(reservees.items()):
    if rs:
        print("release %d: %d rooms kept plain for its chests and keys: %s" % (release, len(rs), ", ".join(rs)))
if displaced:  # meant after a door or a hole added; a released room's draws changed by mistake show here too
    print("shards with a released name at another place: %s" % ", ".join("%s %d" % e for e in sorted(displaced.items())))
print("rooms %d (hidden %d, sanctuaries 2, crystal walls %d, ledges %d, hearts %d), balises %d, deepest %d" % (
    len(meta_rooms), len(hidden), len(gates), corniches, sum(o["type"] == "heart_container" for o in d["objects"]),
    len(balises), max(depth.values())))
print("objets", om_objets)
print("base", om_base)
for i, livre in drawn.items():  # what LIVRES must hold before --freeze
    print("release %d, for LIVRES in outremonde_om_objets.py:\n%d: %s," % (i, i, pprint.pformat(livre, width=118, sort_dicts=False)))
if now.keys() - frozen.keys():
    print("%d ids are not in outremonde_kept.txt yet: --freeze at the release" % len(now.keys() - frozen.keys()))
for n in notes:
    print(n)
