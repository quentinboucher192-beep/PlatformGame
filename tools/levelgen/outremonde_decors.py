#!/usr/bin/env python3
"""L'Outremonde: the look of each region that has its own — its terrain material, its one-way platform, and the
backdrop its rooms are seen against (docs/OUTREMONDE.md, « Le décor d'une région »).

The world's generator (outremonde.py) imports this when a region opens:

    from outremonde_decors import DECORS, region_fields
    ROCK, BRANCH = DECORS["conduits"]["material"], DECORS["conduits"]["platform"]     # the region's rooms
    {"id": "conduits", "name": "Les Conduits", "color": "#5b74d8", **region_fields("conduits")}   # metadata.outremonde.regions

A region without an entry here (Le Seuil, Les Racines suspendues) declares nothing and keeps the level's own background,
background colour and ambient light. The images are drawn by tools/assetgen/environment/outremonde_<region>.py.

The vertical reference of the planes. In L'Outremonde the game draws them around the middle of the ROOM the player is in
(GameScene::outremondeUpdate -> GameRenderer::setParallaxReference), not around the middle of the level: the same picture
in every room, however high or low in the world. A vertical factor other than 0 is therefore allowed, and moves a plane
by (camera - middle of the room) x factor: at most 185 px x factor in a room of 640 px (ROOM_H) seen at 270 px (VIEW_H).
A plane with no fillAbove / fillBelow must keep covering the view after that move (checked below: SLACK).

    the rule     reference = the middle of the room Nova is in; |move| <= (room height - view height) / 2 x factor
    a room       (640 - 270) / 2 = 185 px: factor 0.05 -> 9 px, 0.12 -> 22 px, 0.2 -> 37 px, all under the 45 px
                 of slack of a plane of 360 px ((360 - 270) / 2); 0.24 is the most a plane without fill can take
    the smallest the hidden nooks of the world as shipped are 80 and 96 px tall, less than the view: (80 - 270) / 2
                 is negative, the room bounds nothing there. The camera then frames Nova in the nook and the cell of
                 640 px it is dug beside, so the move stays under the 185 px of that cell: the rooms of 640 px are
                 the case to design for. Every room of the world as shipped is 640 px tall or such a nook.

    python3 tools/levelgen/outremonde_decors.py --check     textures present, materials and styles declared, planes covering
                                                --json      DECORS, as JSON (tests/test_outremonde_decors.cpp reads it)
"""
import copy
import json
import os
import sys

sys.dont_write_bytecode = True

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ASSETS = os.path.join(ROOT, "assets")

ROOM_H, VIEW_H, PLANE_H = 640, 270, 360
SLACK = (PLANE_H - VIEW_H) // 2           # 45 px: how far a plane may move before its edge enters the view

DECORS = {
    # Les Conduits: a giant gallery, the mouth of a colossal pipe far away; two banks of steam drift.
    "conduits": {
        "material": "conduit_iron",
        "platform": "conduit_pipe",
        "backgroundColor": "#0c0c20",
        "ambientLight": "#c0c6e8",
        "background": [
            {"texture": "backgrounds/outremonde_conduits/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_conduits/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_conduits/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_conduits/abyss.png", "factor": [0.4, 0.2], "offset": [0, 120], "scroll": [5, 0]},
            {"texture": "backgrounds/outremonde_conduits/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#0c0c20", "fillBelow": "#0c0c20"},
            # In front of the world and moving with it: a bank of steam under the ceiling of a room of 640 px.
            {"texture": "backgrounds/outremonde_conduits/fg_vapeur.png", "factor": [1.15, 1.0], "offset": [0, -330],
             "scroll": [-8, 0], "foreground": True, "tint": "#ffffffc0"},
        ],
    },
    # Les Sables creux: every plane fixed in height (drawn so), dust drifting behind and in front.
    "sables": {
        "material": "hollow_sandstone",
        "platform": "sand_shelf",
        "backgroundColor": "#1e121a",
        "ambientLight": "#d0b09a",
        "background": [
            {"texture": "backgrounds/outremonde_sables/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_sables/far.png", "factor": [0.1, 0.0], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_sables/fg_dust.png", "factor": [0.18, 0.0], "offset": [0, 0], "scroll": [-4, 0],
             "tint": "#ffffff70"},
            {"texture": "backgrounds/outremonde_sables/mid.png", "factor": [0.25, 0.0], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_sables/abyss.png", "factor": [0.4, 0.0], "offset": [0, 0], "fillBelow": "#4a2c25"},
            {"texture": "backgrounds/outremonde_sables/near.png", "factor": [0.5, 0.0], "offset": [0, 0],
             "fillAbove": "#1e121a", "fillBelow": "#1e121a"},
            {"texture": "backgrounds/outremonde_sables/fg_dust.png", "factor": [1.15, 0.0], "offset": [120, 0], "scroll": [-14, 0],
             "foreground": True, "tint": "#ffffffc0"},
        ],
    },
    # La Forge noyée: a drowned hall; the swell of lava drifts, and shows more as one goes down a room.
    "forge": {
        "material": "drowned_slag",
        "platform": "forge_grate",
        "backgroundColor": "#0c0708",
        "ambientLight": "#dac8c2",
        "background": [
            {"texture": "backgrounds/outremonde_forge/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_forge/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_forge/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_forge/abyss.png", "factor": [0.4, 0.15], "offset": [0, 0], "scroll": [-5, 0]},
            {"texture": "backgrounds/outremonde_forge/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#0b0706", "fillBelow": "#160c0b"},
        ],
    },
    # Les Lacs du dessous: the vault of a drowned cave lit from above, its columns, still water; drops drift in front.
    # Drawn by tools/assetgen/environment/outremonde_lacs.py.
    "lacs": {
        "material": "pale_limestone",
        "platform": "calcite_ledge",
        "backgroundColor": "#0c1018",
        "ambientLight": "#c8d8e0",
        "background": [
            {"texture": "backgrounds/outremonde_lacs/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_lacs/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_lacs/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_lacs/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#0c1018", "fillBelow": "#0e1a26"},
            {"texture": "backgrounds/outremonde_lacs/fg_gouttes.png", "factor": [1.15, 1.0], "offset": [0, -40],
             "scroll": [-6, 0], "foreground": True, "tint": "#ffffffc0"},
        ],
    },
    # La Mer de nuages (2.235): dusk under the forest, its moons; the roots of the Racines hang over it, the sea of clouds
    # fills the bottom; wisps drift in front. Drawn by tools/assetgen/environment/outremonde_nuages.py.
    "nuages": {
        "material": "cloud_bank",
        "platform": "cloud_puff",
        "backgroundColor": "#1c1844",
        "ambientLight": "#d4d2f4",
        "background": [
            {"texture": "backgrounds/outremonde_nuages/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_nuages/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_nuages/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_nuages/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#120f2a", "fillBelow": "#4a3f86"},
            {"texture": "backgrounds/outremonde_nuages/fg_brume.png", "factor": [1.15, 1.0], "offset": [0, -40],
             "scroll": [-10, 0], "foreground": True, "tint": "#ffffffc0"},
        ],
    },
    # Le Cœur de l'Outremonde (the last region): the dark of the chamber, far away the great heart glows; the ribs of its
    # vault, the eight threads coming down to it with their beads; the flesh of the roof above, braided roots below;
    # spores drift in front. Drawn by tools/assetgen/environment/outremonde_coeur.py.
    "coeur": {
        "material": "heart_stone",
        "platform": "braid_ledge",
        "backgroundColor": "#1e0e2a",
        "ambientLight": "#ecd4f0",
        "background": [
            {"texture": "backgrounds/outremonde_coeur/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_coeur/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_coeur/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_coeur/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#12081a", "fillBelow": "#1a0c22"},
            {"texture": "backgrounds/outremonde_coeur/fg_spores.png", "factor": [1.15, 1.0], "offset": [0, -40],
             "scroll": [-6, 0], "foreground": True, "tint": "#ffffffb0"},
        ],
    },
    # Le Ciel des épaves: a pale stormy sky, the sun behind a bank of cloud; the hulls of a sunken fleet hang in it, ropes
    # and chains fall from the wrecks above, the sea of cloud fills the bottom; strokes of wind drift in front.
    # Drawn by tools/assetgen/environment/outremonde_ciel.py.
    "ciel": {
        "material": "wreck_plank",
        "platform": "wreck_spar",
        "backgroundColor": "#3a5468",
        "ambientLight": "#e4eef2",
        "background": [
            {"texture": "backgrounds/outremonde_ciel/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_ciel/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_ciel/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_ciel/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#1a2632", "fillBelow": "#8aa4b4"},
            {"texture": "backgrounds/outremonde_ciel/fg_vent.png", "factor": [1.15, 1.0], "offset": [0, -40],
             "scroll": [-24, 0], "foreground": True, "tint": "#ffffffa0"},
        ],
    },
    # La Cité des engrenages: a deserted city of clockmakers, steel grey, its street lamps in warm halos, the light from
    # the side; a bank of soot drifts through the streets behind, flakes of it in front. Drawn by
    # tools/assetgen/environment/outremonde_cite.py.
    "cite": {
        "material": "brass_cobble",
        "platform": "gear_catwalk",
        "backgroundColor": "#1b1e24",
        "ambientLight": "#d8cfc2",
        "background": [
            {"texture": "backgrounds/outremonde_cite/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_cite/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_cite/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_cite/abyss.png", "factor": [0.4, 0.15], "offset": [0, 0], "scroll": [-6, 0]},
            {"texture": "backgrounds/outremonde_cite/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#0c0e12", "fillBelow": "#121418"},
            # In front of the world and moving with it: soot, around the middle of a room of 640 px.
            {"texture": "backgrounds/outremonde_cite/fg_suie.png", "factor": [1.15, 1.0], "offset": [0, 0],
             "scroll": [-12, 0], "foreground": True, "tint": "#ffffffb0"},
        ],
    },
    # Les Galeries de poussière: the dark of the galleries, the mouths of far tunnels and their cold glow, pillars of dust and
    # their webs, the drifts below; motes of dust drift in front. Drawn by tools/assetgen/environment/outremonde_galeries.py.
    "galeries": {
        "material": "packed_dust",
        "platform": "silk_beam",
        "backgroundColor": "#0a0908",
        "ambientLight": "#c8c0b4",
        "background": [
            {"texture": "backgrounds/outremonde_galeries/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_galeries/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_galeries/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_galeries/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#0a0908", "fillBelow": "#2a241e"},
            {"texture": "backgrounds/outremonde_galeries/fg_poussiere.png", "factor": [1.15, 1.0], "offset": [0, 0],
             "scroll": [-6, 2], "foreground": True, "tint": "#ffffff90"},
        ],
    },
    "cristal": {
        "material": "crystal_rock",
        "platform": "crystal_ledge",
        "backgroundColor": "#0e0c1c",
        "ambientLight": "#c8d4f0",
        "background": [
            {"texture": "backgrounds/outremonde_cristal/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_cristal/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_cristal/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_cristal/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#0e0c1c", "fillBelow": "#1c1a34"},
            {"texture": "backgrounds/outremonde_cristal/fg_eclats.png", "factor": [1.15, 1.0], "offset": [0, -40],
             "foreground": True, "tint": "#ffffffa0"},
        ],
    },
    # Les Jardins à l'envers: a garden hanging from the top, a sea-green dusk; the rain rises in front (it scrolls up).
    # Drawn by tools/assetgen/environment/outremonde_jardins.py.
    "jardins": {
        "material": "hanging_loam",
        "platform": "garden_trellis",
        "backgroundColor": "#0c1a1c",
        "ambientLight": "#cfe6dc",
        "background": [
            {"texture": "backgrounds/outremonde_jardins/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_jardins/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_jardins/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_jardins/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#0c1a18", "fillBelow": "#10221e"},
            {"texture": "backgrounds/outremonde_jardins/fg_pluie.png", "factor": [1.15, 1.0], "offset": [0, 0],
             "scroll": [0, -24], "foreground": True, "tint": "#ffffffa0"},
        ],
    },
    # L'Archipel des lunes (30 décembre): the night of the void, a band of galaxy, far moons and a great ringed one;
    # rocks drift at the top and the bottom, star dust in front. Drawn by tools/assetgen/environment/outremonde_archipel.py.
    "archipel": {
        "material": "moon_regolith",
        "platform": "moon_shard",
        "backgroundColor": "#0a1018",
        "ambientLight": "#dde6ea",
        "background": [
            {"texture": "backgrounds/outremonde_archipel/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/outremonde_archipel/far.png", "factor": [0.08, 0.04], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_archipel/mid.png", "factor": [0.2, 0.1], "offset": [0, 0]},
            {"texture": "backgrounds/outremonde_archipel/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
             "fillAbove": "#0a1018", "fillBelow": "#151a22"},
            {"texture": "backgrounds/outremonde_archipel/fg_poussiere.png", "factor": [1.15, 1.0], "offset": [0, 0],
             "scroll": [-6, -2], "foreground": True, "tint": "#ffffffc0"},
        ],
    },
}


def region_fields(region):
    """What metadata.outremonde.regions[] takes for this region: « background », « backgroundColor », « ambientLight »
    ({}: a region with no look of its own keeps the level's)."""
    d = DECORS.get(region)
    return {k: copy.deepcopy(d[k]) for k in ("background", "backgroundColor", "ambientLight")} if d else {}


def _declared(name, *sources):
    """`name` is written, quoted, in each of these source files (the game's own lists)."""
    return [s for s in sources if f'"{name}"' not in open(os.path.join(ROOT, s), encoding="utf-8").read()]


def check():
    errs = []
    styles = json.load(open(os.path.join(ASSETS, "textures/tiles/platforms.json"), encoding="utf-8"))["styles"]
    for region, d in DECORS.items():
        m, p = d["material"], d["platform"]
        for ext in ("png", "json"):
            if not os.path.exists(os.path.join(ASSETS, f"textures/tiles/{m}.{ext}")):
                errs.append(f"{region}: missing textures/tiles/{m}.{ext}")
        for src in _declared(m, "game/levels/TerrainRenderer.cpp", "game/levels/ObjectTypes.cpp"):
            errs.append(f"{region}: the material {m} is not declared in {src} (it would be drawn as ruin_stone)")
        if p not in styles:
            errs.append(f"{region}: the style {p} has no row in platforms.json (it would be drawn as row 0)")
        for src in _declared(p, "game/levels/ObjectTypes.cpp"):
            errs.append(f"{region}: the style {p} is not declared in {src}")
        if not d["background"] or not d["background"][0].get("fill"):
            errs.append(f"{region}: the first plane fills the screen (a sky), or the view shows the bare colour")
        for layer in d["background"]:
            tex = layer["texture"]
            if not os.path.exists(os.path.join(ASSETS, tex)):
                errs.append(f"{region}: missing {tex}")
            if layer.get("fill") or layer.get("foreground"):
                continue
            fy, oy = layer["factor"][1], layer.get("offset", [0, 0])[1]
            move = (ROOM_H - VIEW_H) / 2 * fy
            if fy < 0 or fy > 0.3:
                errs.append(f"{region}: {tex}: a vertical factor of {fy} (0 to 0.3: the reference is the room's middle)")
            # Its upper edge enters the view when it goes down by more than SLACK - offset, its lower one likewise.
            if "fillAbove" not in layer and oy <= 0 and move > SLACK + oy:
                errs.append(f"{region}: {tex}: its upper edge shows at the top of a room (fillAbove, or a smaller factor)")
            if "fillBelow" not in layer and oy >= 0 and move > SLACK - oy and oy < SLACK:
                errs.append(f"{region}: {tex}: its lower edge shows at the bottom of a room (fillBelow, or a smaller factor)")
    return errs


def main(argv):
    if argv == ["--json"]:
        print(json.dumps(DECORS, indent=1))
        return 0
    if argv != ["--check"]:
        print(__doc__)
        return 2
    errs = check()
    print("\n".join(errs) or f"outremonde_decors: OK ({', '.join(DECORS)})")
    return 1 if errs else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
