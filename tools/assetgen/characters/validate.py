"""Checks every file produced by the characters generator against the
contract in docs/ASSET_SPEC.md (names, frame sizes, pivots, clip names and
frame counts, events, image sizes).

    python3 tools/assetgen/characters/validate.py
"""
import json
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

from PIL import Image  # noqa: E402

from sheet import ASSETS, REPO  # noqa: E402

# name: (frameW, frameH, pivot, [(clip, count), ...] in row order, required events {clip: [(frame, name)]},
#        required next {clip: next})
ANIMS = {
    "nova": (32, 32, [16, 32], [
        ("idle", 6), ("walk", 8), ("run", 8), ("jump", 3), ("double_jump", 6), ("fall", 3), ("land", 3),
        ("slide", 3), ("wall_slide", 2), ("climb", 4), ("attack", 5), ("air_attack", 4), ("cast", 4), ("dash", 4),
        ("hurt", 3), ("death", 10), ("respawn", 10), ("victory", 10), ("interact", 4)],
        {"attack": [(2, "hit")], "air_attack": [(1, "hit")], "cast": [(1, "fire")]},
        {"land": "idle"}),
    "glowmite": (24, 16, [12, 16], [("idle", 4), ("walk", 6), ("telegraph", 3), ("attack", 4), ("hurt", 2),
                                    ("death", 6)], {"attack": [(2, "hit")]}, {}),
    "sentinel": (32, 32, [16, 32], [("idle", 6), ("move", 6), ("telegraph", 6), ("attack", 3), ("hurt", 2),
                                    ("death", 8)], {"attack": [(0, "fire")]}, {}),
    "sporeflower": (32, 32, [16, 32], [("idle", 6), ("telegraph", 5), ("attack", 4), ("hurt", 2), ("death", 7)],
                    {"attack": [(1, "fire")]}, {}),
    "stalker": (32, 24, [16, 24], [("idle", 4), ("run", 6), ("telegraph", 4), ("attack", 4), ("recover", 3),
                                   ("hurt", 2), ("death", 7)], {}, {}),
    "golem": (48, 48, [24, 48], [("idle", 4), ("walk", 6), ("defend", 3), ("telegraph", 5), ("attack", 5),
                                 ("hurt", 2), ("death", 9)], {"attack": [(3, "impact")]}, {}),
    "wisp": (24, 24, [12, 24], [("idle", 6), ("move", 6), ("telegraph", 5), ("attack", 4), ("teleport_out", 5),
                                ("teleport_in", 5), ("summon", 6), ("hurt", 2), ("death", 7)],
             {"attack": [(2, "fire")]}, {}),
    "thornwarden": (96, 96, [48, 96], [
        ("idle", 6), ("walk", 8), ("telegraph_slam", 6), ("slam", 6), ("telegraph_charge", 4), ("charge", 6),
        ("telegraph_barrage", 6), ("barrage", 4), ("summon", 6), ("roar", 8), ("telegraph_laser", 6), ("laser", 4),
        ("hurt", 2), ("death", 14)], {"slam": [(3, "impact")], "barrage": [(1, "fire")]}, {}),
    "projectiles": (16, 16, [8, 8], [("player_wave", 4), ("drone_bolt", 4), ("spore", 4), ("wisp_orb", 4),
                                     ("boss_thorn", 4), ("boss_orb", 4)], {}, {}),
    "checkpoint": (24, 48, [12, 48], [("inactive", 1), ("activate", 8), ("active", 6)], {}, {"activate": "active"}),
    "exit_portal": (64, 64, [32, 64], [("idle", 8), ("active", 8)], {}, {}),
    "shard": (12, 12, [6, 6], [("spin", 8)], {}, {}),
    "relic": (16, 16, [8, 8], [("idle", 8)], {}, {}),
    "health_orb": (12, 12, [6, 6], [("idle", 6)], {}, {}),
    "energy_orb": (12, 12, [6, 6], [("idle", 6)], {}, {}),
    "power_unlock": (32, 32, [16, 16], [("dash", 8), ("wave", 8), ("shield", 8), ("impulse", 8), ("teleport", 8)],
                     {}, {}),
    "door": (16, 64, [8, 64], [("closed", 1), ("opening", 6), ("open", 1), ("closing", 6)], {},
             {"opening": "open", "closing": "closed"}),
    "lever": (16, 16, [8, 16], [("off", 1), ("switching", 4), ("on", 1)], {}, {"switching": "on"}),
    "receptor": (16, 32, [8, 32], [("off", 1), ("on", 6)], {}, {}),
    "bounce_pad": (32, 16, [16, 16], [("idle", 1), ("bounce", 5)], {}, {"bounce": "idle"}),
    "breakable_wall": (32, 64, [16, 64], [("intact", 1), ("cracked", 1)], {}, {}),
    "phase_wall": (16, 64, [8, 64], [("idle", 6)], {}, {}),
    "sign": (24, 24, [12, 24], [("idle", 1)], {}, {}),
    "laser_emitter": (16, 16, [8, 16], [("off", 1), ("charging", 4), ("on", 4)], {}, {}),
}

LOOPING = {
    "nova": {"idle", "walk", "run", "fall", "wall_slide", "climb", "dash"},
    "projectiles": {"player_wave", "drone_bolt", "spore", "wisp_orb", "boss_thorn", "boss_orb"},
    "checkpoint": {"active"}, "exit_portal": {"idle", "active"}, "shard": {"spin"}, "relic": {"idle"},
    "health_orb": {"idle"}, "energy_orb": {"idle"},
    "power_unlock": {"dash", "wave", "shield", "impulse", "teleport"}, "receptor": {"on"}, "phase_wall": {"idle"},
    "laser_emitter": {"on"}, "thornwarden": {"charge", "laser", "idle", "walk"},
}

TEXTURES = {
    "nova": "sprites/player/nova.png", "projectiles": "sprites/projectiles/projectiles.png",
}
for e in ("glowmite", "sentinel", "sporeflower", "stalker", "golem", "wisp", "thornwarden"):
    TEXTURES[e] = f"sprites/enemies/{e}.png"
for o in ("checkpoint", "exit_portal", "shard", "relic", "health_orb", "energy_orb", "power_unlock", "door", "lever",
          "receptor", "bounce_pad", "breakable_wall", "phase_wall", "sign", "laser_emitter"):
    TEXTURES[o] = f"sprites/objects/{o}.png"

# ------------------------------------------------------------------ v2 content
ANIMS["nova"][3].extend([("glide", 4), ("pound_dive", 2), ("pound_land", 4), ("charge", 4), ("shoot", 3),
                         ("grapple", 4), ("grapple_pull", 2)])
ANIMS["nova"][4].update({"pound_land": [(0, "impact")], "shoot": [(0, "fire")], "grapple": [(1, "fire")]})
ANIMS["nova"][5].update({"pound_land": "idle", "shoot": "idle"})
LOOPING["nova"] |= {"glide", "pound_dive", "charge", "grapple_pull"}
V2_PROJECTILES = ["charge_shot", "fireball", "magma_glob", "ember", "ice_shard", "frost_orb", "bomb", "acid_glob", "web",
                  "spore_big", "energy_disc", "rock", "grapple_hook"]
ANIMS["projectiles"][3].extend((n, 4) for n in V2_PROJECTILES)
LOOPING["projectiles"] |= set(V2_PROJECTILES)
V2_POWERS = ["glide", "ground_pound", "charge_shot", "grapple", "triple_jump"]
ANIMS["power_unlock"][3].extend((n, 8) for n in V2_POWERS)
LOOPING["power_unlock"] |= set(V2_POWERS)
# later powers: the tablet rows follow power_symbols.POWERS (single source of the clip order)
import power_symbols  # noqa: E402
_LATER_POWERS = [n for n in power_symbols.POWERS if n not in {c for c, _ in ANIMS["power_unlock"][3]}]
ANIMS["power_unlock"][3].extend((n, 8) for n in _LATER_POWERS)
LOOPING["power_unlock"] |= set(_LATER_POWERS)
ANIMS["nova"][3].append(("crouch", 3))  # row 26 (2.17)
ANIMS["nova"][3].extend([("attack_up", 5), ("air_attack_up", 4), ("air_attack_down", 4)])  # rows 27-29 (2.71)
ANIMS["nova"][3].extend([("ride", 4), ("ride_cast", 4), ("ride_hurt", 3)])  # rows 30-32 (2.157)
ANIMS.update({
    "grapple_point": (24, 24, [12, 12], [("idle", 6), ("active", 4)], {}, {}),
    "cracked_floor": (32, 16, [16, 16], [("intact", 1), ("cracked", 1)], {}, {}),
    "updraft_vent": (32, 16, [16, 16], [("idle", 6)], {}, {}),
    "heart_container": (16, 16, [8, 16], [("idle", 8)], {}, {}),
})
LOOPING.update({"grapple_point": {"idle", "active"}, "updraft_vent": {"idle"}, "heart_container": {"idle"}})
for o in ("grapple_point", "cracked_floor", "updraft_vent", "heart_container"):
    TEXTURES[o] = f"sprites/objects/{o}.png"
V2_SPECIES = {
    "nightwing": (32, 24, [16, 20], [("idle", 6), ("move", 6), ("telegraph", 3), ("attack", 4), ("hurt", 2),
                                     ("death", 6)], {"attack": [(1, "hit")]}, {}),
    "gloop": (24, 20, [12, 20], [("idle", 4), ("walk", 6), ("telegraph", 3), ("attack", 4), ("hurt", 2),
                                 ("death", 6)], {"attack": [(1, "fire")]}, {}),
    "weaver": (32, 24, [16, 24], [("idle", 4), ("walk", 6), ("telegraph", 3), ("attack", 4), ("hurt", 2),
                                  ("death", 6)], {"attack": [(1, "fire")]}, {}),
    "bulwark": (32, 32, [16, 32], [("idle", 4), ("walk", 6), ("defend", 3), ("telegraph", 4), ("attack", 5),
                                   ("hurt", 2), ("death", 8)], {"attack": [(2, "hit")]}, {}),
    "bomber": (32, 24, [16, 20], [("idle", 6), ("move", 6), ("telegraph", 4), ("attack", 4), ("hurt", 2),
                                  ("death", 8)], {"attack": [(1, "fire")]}, {}),
    "burrower": (32, 32, [16, 32], [("idle", 4), ("move", 4), ("teleport_out", 6), ("teleport_in", 6),
                                    ("telegraph", 3), ("attack", 4), ("hurt", 2), ("death", 7)],
                 {"attack": [(1, "fire")]}, {}),
}
ANIMS.update(V2_SPECIES)
V2_VARIANTS = {
    "glowmite": ("ember_mite", "frost_mite"), "sentinel": ("forge_drone", "cryo_drone"),
    "sporeflower": ("cinder_bloom", "frost_bloom"), "stalker": ("lava_stalker", "snow_stalker"),
    "golem": ("magma_golem", "ice_golem"), "wisp": ("fire_wisp", "frost_wisp"), "nightwing": ("ash_wing", "frost_wing"),
    "gloop": ("magma_gloop", "ice_gloop"), "weaver": ("ember_weaver", "frost_weaver"),
    "bulwark": ("forge_bulwark", "frost_bulwark"), "bomber": ("forge_bomber", "cryo_bomber"),
    "burrower": ("lava_burrower", "ice_burrower"),
}
for base, ids in V2_VARIANTS.items():
    for v in ids:
        ANIMS[v] = ANIMS[base]
_BOSS_SETS = {
    "knight": ([("idle", 6), ("walk", 8), ("telegraph_slam", 6), ("slam", 6), ("telegraph_charge", 4), ("charge", 6),
                ("telegraph_barrage", 6), ("barrage", 4), ("summon", 6), ("roar", 8), ("telegraph_laser", 6),
                ("laser", 4), ("hurt", 2), ("death", 14)], {"slam": [(3, "impact")], "barrage": [(1, "fire")]}),
    "hydra": ([("idle", 6), ("roar", 8), ("hurt", 2), ("death", 14), ("telegraph_bite", 5), ("bite", 5),
               ("telegraph_spores", 6), ("spores", 4), ("telegraph_vines", 5), ("vines", 4), ("summon", 6)],
              {"bite": [(2, "hit")], "spores": [(1, "fire")], "vines": [(1, "impact")]}),
    "core": ([("idle", 6), ("move", 6), ("roar", 8), ("hurt", 2), ("death", 14), ("telegraph_beam", 6), ("beam", 4),
              ("telegraph_volley", 5), ("volley", 4), ("telegraph_slam", 5), ("slam", 5), ("summon", 6)],
             {"volley": [(1, "fire")], "slam": [(2, "impact")]}),
    "wyrm": ([("idle", 6), ("move", 6), ("roar", 8), ("hurt", 2), ("death", 14), ("telegraph_breath", 6),
              ("breath", 4), ("telegraph_dive", 5), ("dive", 4), ("telegraph_meteor", 6), ("meteor", 4), ("summon", 6)],
             {"meteor": [(1, "fire")]}),
}
V2_BOSSES = {
    "spore_queen": ("hydra", 128, 112), "frost_hydra": ("hydra", 128, 112),
    "prime_sentinel": ("core", 112, 112), "forge_core": ("core", 112, 112),
    "magmaroth": ("knight", 96, 96), "glaciarch": ("knight", 96, 96),
    "ignivore": ("wyrm", 128, 96), "cryowyrm": ("wyrm", 128, 96),
}
for _id, (_set, _w, _h) in V2_BOSSES.items():
    _clips, _events = _BOSS_SETS[_set]
    # Pivot: bottom-centre of the collision box, read from the produced JSON (it depends on the rig).
    _pivot = None
    _jp = os.path.join(ASSETS, "animations", _id + ".json")
    if os.path.exists(_jp):
        with open(_jp) as _f:
            _pivot = json.load(_f).get("pivot")
    ANIMS[_id] = (_w, _h, _pivot or [_w // 2, _h], list(_clips), dict(_events), {})
for e in list(V2_SPECIES) + [v for ids in V2_VARIANTS.values() for v in ids] + list(V2_BOSSES):
    TEXTURES[e] = f"sprites/enemies/{e}.png"
LOOPING.update({k: {"idle", "move", "walk"} & {c for c, _ in ANIMS[k][3]} for k in V2_BOSSES})

# ------------------------------------------------------------------ 2.19: sanctuary guardians
def _guardian(walk, extras=()):
    return [("idle", 6), ("walk", walk), ("move", walk), ("telegraph", 6), ("attack", 5), ("telegraph_special", 6),
            ("special", 4), ("summon", 6), ("roar", 8), ("hurt", 2), ("death", 14)] + list(extras)


V3_BOSSES = {
    # id: (frame w, frame h, pivot, clips, events)
    "mycelia": (128, 112, [64, 112], _guardian(8, [("teleport_out", 6), ("teleport_in", 6)]),
                {"walk": [(0, "footstep"), (4, "footstep")], "move": [(0, "footstep"), (4, "footstep")],
                 "attack": [(2, "impact")]}),
    "aurorax": (128, 128, [64, 128], _guardian(8),
                {"walk": [(1, "footstep"), (5, "footstep")], "move": [(1, "footstep"), (5, "footstep")],
                 "attack": [(1, "fire")]}),
    "pyrogyre": (128, 128, [64, 92], _guardian(6), {"attack": [(1, "fire")]}),
    "nyxara": (128, 128, [64, 92], _guardian(6, [("teleport_out", 5), ("teleport_in", 5)]), {"attack": [(1, "fire")]}),
}
for _id, (_w, _h, _pv, _clips, _ev) in V3_BOSSES.items():
    ANIMS[_id] = (_w, _h, _pv, _clips, _ev, {})
    TEXTURES[_id] = f"sprites/enemies/{_id}.png"
    LOOPING[_id] = {"idle", "walk", "move", "special"}
V3_PROJECTILES = ["pollen", "aurora_shard", "solar_flame", "solar_bolt", "void_star"]
ANIMS["projectiles"][3].extend((n, 4) for n in V3_PROJECTILES)
LOOPING["projectiles"] |= set(V3_PROJECTILES)
V3_EFFECTS = {
    "root_spike": ("projectiles", 32, 64, [16, 64], [("travel", 4), ("erupt", 5), ("retract", 4)], {"travel"},
                   {"erupt": [(1, "hit")]}),
    "thorn_wall": ("projectiles", 32, 96, [16, 96], [("rise", 5), ("idle", 4), ("wither", 5)], {"idle"}, {}),
    "void_well": ("projectiles", 64, 64, [32, 32], [("open", 5), ("idle", 6), ("close", 4)], {"idle"}, {}),
    "eclipse_ring": ("projectiles", 16, 16, [8, 8], [("segment", 4), ("edge", 4)], {"segment", "edge"}, {}),
    "shadow_mark": ("projectiles", 32, 32, [16, 16], [("appear", 4), ("idle", 4), ("strike", 4)], {"idle"}, {}),
    "frost_floor": ("objects", 16, 16, [0, 4], [("form", 4), ("idle", 6), ("melt", 4)], {"idle"}, {}),
    "lava_flood": ("objects", 16, 16, [0, 0], [("surface", 8), ("body", 8)], {"surface", "body"}, {}),
    # 2.33: Singularis (boss_d_effects.py)
    "plasma_flood": ("objects", 16, 16, [0, 0], [("surface", 8), ("body", 8)], {"surface", "body"}, {}),
    "star_wall": ("projectiles", 32, 96, [16, 96], [("rise", 5), ("idle", 4), ("wither", 5)], {"idle"}, {}),
}
for _id, (_dir, _w, _h, _pv, _clips, _loop, _ev) in V3_EFFECTS.items():
    ANIMS[_id] = (_w, _h, _pv, _clips, _ev, {})
    TEXTURES[_id] = f"sprites/{_dir}/{_id}.png"
    LOOPING[_id] = set(_loop)

# ------------------------------------------------------------------ 2.33: Singularis (giga boss)
# Eight sheets, one per phase, clips packed several per row (`start`); `move` shares `walk`.
GIGA_CLIPS = [("idle", 8), ("telegraph", 6), ("walk", 8), ("move", 8), ("attack", 5), ("telegraph_special", 6),
              ("special", 4), ("hurt", 2), ("summon", 6), ("roar", 8), ("death", 14), ("teleport_out", 5),
              ("teleport_in", 5)]
for _k in range(8):
    _id = "singularis" if _k == 0 else "singularis_p%d" % (_k + 1)
    ANIMS[_id] = (192, 192, [96, 124], GIGA_CLIPS, {"attack": [(1, "fire")]}, {})
    TEXTURES[_id] = f"sprites/enemies/{_id}.png"
    LOOPING[_id] = {"idle", "walk", "move", "special"}
ANIMS["projectiles"][3].extend([("star_shard", 4), ("meteor", 4)])
LOOPING["projectiles"] |= {"star_shard", "meteor"}

# ------------------------------------------------------------------ Pyrrhax (giga boss, obsidian dragon)
# Eight sheets like Singularis, without the teleports (it flies).
DRAGON_CLIPS = [c for c in GIGA_CLIPS if not c[0].startswith("teleport")]
# 2.76.2: its dive with folded wings, packed after the others (the cells of before unchanged).
PYRRHAX_CLIPS = DRAGON_CLIPS + [("telegraph_dive", 6), ("dive", 4)]
for _k in range(8):
    _id = "pyrrhax" if _k == 0 else "pyrrhax_p%d" % (_k + 1)
    ANIMS[_id] = (256, 192, [128, 152], PYRRHAX_CLIPS, {"attack": [(1, "fire")]}, {})
    TEXTURES[_id] = f"sprites/enemies/{_id}.png"
    LOOPING[_id] = {"idle", "walk", "move", "special", "dive"}

# ------------------------------------------------------------------ Monolithe (golem giga boss)
# Eight sheets, one per phase, packed like Singularis' (no teleport); a walker: footsteps.
MONOLITHE_CLIPS = [("idle", 8), ("telegraph", 6), ("walk", 8), ("move", 8), ("attack", 5), ("telegraph_special", 6),
                   ("special", 4), ("hurt", 2), ("summon", 6), ("roar", 8), ("death", 14)]
# 2.52: its new attacks (shell, quake, titanic leap) add clips packed after the others.
MONOLITHE_V2_CLIPS = MONOLITHE_CLIPS + [("curl", 6), ("roll", 8), ("uncurl", 4), ("dizzy", 6), ("crouch", 4), ("leap", 3),
                                        ("fall", 2), ("land", 5), ("quake", 4)]
for _k in range(8):
    _id = "monolithe" if _k == 0 else "monolithe_p%d" % (_k + 1)
    ANIMS[_id] = (224, 224, [112, 212], MONOLITHE_V2_CLIPS,
                  {"attack": [(2, "impact")], "walk": [(0, "footstep"), (4, "footstep")],
                   "move": [(0, "footstep"), (4, "footstep")], "land": [(0, "impact")]}, {})
    TEXTURES[_id] = f"sprites/enemies/{_id}.png"
    LOOPING[_id] = {"idle", "walk", "move", "special", "roll", "dizzy", "fall", "quake"}

# ------------------------------------------------------------------ Kraken des Abysses (abyssal giga boss)
# Eight sheets packed like Pyrrhax' (no teleport: it swims, flying movement); the lash fires on f1.
for _k in range(8):
    _id = "kraken" if _k == 0 else "kraken_p%d" % (_k + 1)
    ANIMS[_id] = (256, 224, [128, 196], DRAGON_CLIPS, {"attack": [(1, "fire")]}, {})
    TEXTURES[_id] = f"sprites/enemies/{_id}.png"
    LOOPING[_id] = {"idle", "walk", "move", "special"}

# ------------------------------------------------------------------ Le Phénix Stellaire (phoenix giga boss)
# Eight sheets, one per phase, packed like Pyrrhax' (it flies: no teleport, no footsteps).
for _k in range(8):
    _id = "phenix" if _k == 0 else "phenix_p%d" % (_k + 1)
    ANIMS[_id] = (256, 192, [128, 190], DRAGON_CLIPS, {"attack": [(1, "fire")]}, {})
    TEXTURES[_id] = f"sprites/enemies/{_id}.png"
    LOOPING[_id] = {"idle", "walk", "move", "special"}

# ------------------------------------------------------------------ La Liche des Catacombes (lich giga boss)
# Eight sheets, one per phase, packed like Pyrrhax' (no teleport: it floats).
for _k in range(8):
    _id = "liche" if _k == 0 else "liche_p%d" % (_k + 1)
    ANIMS[_id] = (224, 224, [112, 218], DRAGON_CLIPS, {"attack": [(1, "fire")]}, {})
    TEXTURES[_id] = f"sprites/enemies/{_id}.png"
    LOOPING[_id] = {"idle", "walk", "move", "special"}

# The crystal of the Liche's soul (2.57, phylactere.py): it floats on an altar, does not attack.
ANIMS["phylactere"] = (48, 64, [24, 64], [("idle", 8), ("hurt", 2), ("death", 10)], {}, {})
TEXTURES["phylactere"] = "sprites/enemies/phylactere.png"
LOOPING["phylactere"] = {"idle"}

# ------------------------------------------------------------------ Titan Mécanique (war machine giga boss)
# Eight sheets packed like Monolithe's (same clips, no teleport); a walker: footsteps.
for _k in range(8):
    _id = "titan" if _k == 0 else "titan_p%d" % (_k + 1)
    ANIMS[_id] = (256, 224, [128, 212], MONOLITHE_CLIPS,
                  {"attack": [(2, "impact")], "walk": [(0, "footstep"), (4, "footstep")],
                   "move": [(0, "footstep"), (4, "footstep")]}, {})
    TEXTURES[_id] = f"sprites/enemies/{_id}.png"
    LOOPING[_id] = {"idle", "walk", "move", "special"}

# The shots with behaviours (shot_projectiles.py), then 2.128: the Phénix's and the Liche's shots
# (boss_projectiles.py), appended to the projectile sheet in this order.
import boss_projectiles  # noqa: E402
import shot_projectiles  # noqa: E402

ANIMS["projectiles"][3].extend((n, 4) for n in shot_projectiles.NAMES + boss_projectiles.NAMES)
LOOPING["projectiles"] |= set(shot_projectiles.NAMES + boss_projectiles.NAMES)

# 2.128: the marks of the bosses' attacks (attack_fx.py).
ATTACK_SHEETS = {
    "attack_soft": (64, 64, [32, 32], [("puff", 4), ("wisp", 4), ("halo", 4), ("mark", 4), ("streak", 1), ("beam", 4), ("chevron", 2),
                                       ("dash", 1), ("spark", 4), ("crack", 4), ("reticle", 2), ("swirl", 1), ("glyph", 4),
                                       ("runecircle", 1), ("flake", 4), ("fog", 1), ("veil", 1), ("trail", 1), ("lane", 1), ("pool", 2),
                                       ("shield", 1), ("arc", 1)], {"puff", "wisp", "beam", "spark"}),
    "attack_fx": (16, 16, [8, 8], [("stripes", 1), ("digits", 11), ("plate", 1), ("chip", 3), ("dent", 2), ("bone", 2), ("skull", 1),
                                   ("rib", 1), ("tentacle", 2), ("tentacle_tip", 1)], set()),
    "attack_fx32": (32, 32, [16, 16], [("rock", 4), ("rock_rune", 4), ("missile", 4), ("pebble", 4)], {"missile"}),
    "titan_press": (16, 22, [8, 22], [("head_l", 1), ("head_m", 1), ("head_r", 1), ("rod", 1)], set()),
    "quake_spike": (32, 64, [16, 64], [("spike", 3), ("spike_vein", 3)], set()),
}
for _id, (_w, _h, _pv, _clips, _loop) in ATTACK_SHEETS.items():
    ANIMS[_id] = (_w, _h, _pv, _clips, {}, {})
    TEXTURES[_id] = "sprites/projectiles/%s.png" % _id
    LOOPING[_id] = set(_loop)

# Lot D of the textures (world_fx.py): the revivals, the objects of the levels, the powers' shapes, Bip.
WORLD_SHEETS = {
    "revive_fx": ("sprites/fx", 64, 64, [32, 32], [("soul", 8), ("soul_core", 1), ("strand", 4), ("ring", 1), ("anchor", 4), ("mote", 4),
                                                   ("aside", 1), ("glide", 1), ("fill", 24)], {"soul", "strand", "anchor"}),
    "object_fx": ("sprites/objects", 64, 64, [32, 32], [("bubble", 1), ("bubble_shine", 1), ("pop", 4), ("nova", 1), ("frost_ring", 1),
                                                        ("orb", 1), ("blade", 1), ("rope", 4), ("shackle", 1), ("bar", 1), ("star", 1),
                                                        ("zone", 1), ("sleep_z", 1)],
                  {"rope"}),
    "level_parts": ("sprites/objects", 16, 16, [8, 8], [("ember_l", 1), ("ember_m", 2), ("ember_r", 1), ("ember_seam", 4), ("ember_flame", 4),
                                                        ("belt", 1), ("roller", 1), ("lamp", 2), ("press_lamp", 2), ("needle", 1), ("ice", 1)],
                    {"ember_seam", "ember_flame"}),
    "level_parts_tall": ("sprites/objects", 16, 32, [8, 32], [("housing_l", 1), ("housing_m", 1), ("housing_r", 1), ("cylinder", 1)], set()),
    "crypt_altar": ("sprites/objects", 48, 40, [24, 40], [("altar", 1), ("runes", 3), ("eyes", 1), ("candle", 1), ("valve", 1)], set()),
    "bip": ("ui", 96, 96, [48, 48], [("bip", 1), ("bip_blink", 1)], set()),
    "cosmetic_soft": ("sprites/fx", 64, 64, [32, 32], [("dot", 1), ("line", 1), ("star", 1)], set()),
    "cosmetic_rings_soft": ("sprites/fx", 128, 128, [64, 64], [("ring_%d" % _k, 1) for _k in range(6)], set()),
}
for _id, (_dir, _w, _h, _pv, _clips, _loop) in WORLD_SHEETS.items():
    ANIMS[_id] = (_w, _h, _pv, _clips, {}, {})
    TEXTURES[_id] = "%s/%s.png" % (_dir, _id)
    LOOPING[_id] = set(_loop)

# 2.164: the companions' sheets (companion_art.py, built with lot D by world_fx.py).
import companion_art as _companion_art  # noqa: E402
for _id, (_dir, _w, _h, _pv, _clips, _loop) in _companion_art.manifest().items():
    ANIMS[_id] = (_w, _h, _pv, _clips, {}, {})
    TEXTURES[_id] = "%s/%s.png" % (_dir, _id)
    LOOPING[_id] = set(_loop)

# The pressure valves of the Titan's foundry (2.58, vanne.py): they appear when it stalls.
ANIMS["vanne"] = (48, 48, [24, 47], [("idle", 6), ("hurt", 2), ("death", 10)], {}, {})
TEXTURES["vanne"] = "sprites/enemies/vanne.png"
LOOPING["vanne"] = {"idle"}

STATIC = {
    "sprites/objects/moving_platform.png": (48, 32),
    "sprites/objects/crumble_platform.png": (48, 48),
    "sprites/objects/spikes.png": (32, 16),
    "sprites/objects/laser_beam.png": (64, 8),
    "sprites/objects/liquid_acid.png": (128, 32),
    "sprites/objects/liquid_water.png": (128, 32),
    "sprites/objects/liquid_lava.png": (128, 32),
    "sprites/objects/lava_flood.png": (128, 32),
    "sprites/objects/plasma_flood.png": (128, 32),
    "sprites/objects/crumble_platform_star.png": (48, 48),
    "textures/fx/glow.png": (64, 64), "textures/fx/particle.png": (8, 8), "textures/fx/spark.png": (8, 8),
    "textures/fx/star.png": (8, 8), "textures/fx/ring.png": (64, 64), "textures/fx/smoke.png": (64, 16),
    "textures/fx/dust.png": (80, 16), "textures/fx/slash.png": (192, 32), "textures/fx/hit.png": (120, 24),
    "textures/fx/explosion.png": (384, 48), "textures/fx/shield.png": (288, 48),
    "textures/fx/teleport.png": (256, 32), "textures/fx/warning.png": (16, 16),
    "textures/fx/petal.png": (128, 32), "textures/fx/leaf.png": (128, 32), "textures/fx/snowflake.png": (32, 32),
    "textures/fx/drop.png": (32, 32), "textures/fx/bubble.png": (32, 32), "textures/fx/shard.png": (32, 32),
    "textures/fx/feather.png": (32, 32), "textures/fx/flame.png": (192, 32), "textures/fx/bolt.png": (128, 32),
    "textures/fx/rune.png": (128, 32), "textures/fx/heart.png": (32, 32), "textures/fx/gear.png": (32, 32),
    "textures/fx/star4.png": (32, 32), "textures/fx/puff.png": (192, 32), "textures/fx/shockwave.png": (64, 64),
    "textures/fx/streak.png": (32, 32), "textures/fx/debris.png": (32, 32), "textures/fx/wisp.png": (128, 32),
    "textures/fx/confetti.png": (128, 32),
    "ui/app_icon.png": (256, 256),
}
# Horlogerie (simulation 23): the sheets of the clockwork objects (a row per world) and their icons.
import clockwork  # noqa: E402

STATIC.update(clockwork.static_sizes())


def check_anim(name, errors):
    fw, fh, pivot, clips, events, nexts = ANIMS[name]
    jpath = os.path.join(ASSETS, "animations", name + ".json")
    if not os.path.exists(jpath):
        errors.append(f"{name}: missing {jpath}")
        return
    meta = json.load(open(jpath))
    if meta.get("texture") != TEXTURES[name]:
        errors.append(f"{name}: texture {meta.get('texture')} != {TEXTURES[name]}")
    tpath = os.path.join(ASSETS, meta["texture"])
    if not os.path.exists(tpath):
        errors.append(f"{name}: texture file missing {tpath}")
        return
    if (meta["frameWidth"], meta["frameHeight"]) != (fw, fh):
        errors.append(f"{name}: frame {meta['frameWidth']}x{meta['frameHeight']} != {fw}x{fh}")
    if meta["pivot"] != pivot:
        errors.append(f"{name}: pivot {meta['pivot']} != {pivot}")
    got = meta["clips"]
    if list(got.keys()) != [c for c, _ in clips]:
        errors.append(f"{name}: clips {list(got.keys())} != {[c for c, _ in clips]}")
    cells = {}  # (row, column) -> clip: clips may share a row (packed sheets), never a frame
    max_col, max_row = 0, 0
    for cname, count in clips:
        c = got.get(cname)
        if c is None:
            continue
        if c["count"] != count:
            errors.append(f"{name}.{cname}: count {c['count']} != {count}")
        start = c.get("start", 0)
        max_col = max(max_col, start + c["count"])
        max_row = max(max_row, c["row"])
        for col in range(start, start + c["count"]):
            other = cells.get((c["row"], col))
            alias = other is not None and (got[other]["row"], got[other].get("start", 0), got[other]["count"]) == (
                c["row"], start, c["count"])
            if other is not None and not alias:
                errors.append(f"{name}.{cname}: frame {col} of row {c['row']} already used by {other}")
                break
            cells[(c["row"], col)] = cname
        if "durations" in c:
            if len(c["durations"]) != c["count"] or any(d <= 0 for d in c["durations"]):
                errors.append(f"{name}.{cname}: bad durations")
        elif not c.get("fps", 0) > 0:
            errors.append(f"{name}.{cname}: no fps/durations")
        for ev in c.get("events", []):
            if not 0 <= ev["frame"] < c["count"]:
                errors.append(f"{name}.{cname}: event frame {ev['frame']} out of range")
            n = ev["name"]
            if n not in ("footstep", "hit", "fire", "impact") and not n.startswith("sfx:"):
                errors.append(f"{name}.{cname}: unknown event {n}")
        for (fr, ev) in events.get(cname, []):
            if {"frame": fr, "name": ev} not in c.get("events", []):
                errors.append(f"{name}.{cname}: missing event {ev}@{fr}")
        if cname in nexts and c.get("next") != nexts[cname]:
            errors.append(f"{name}.{cname}: next {c.get('next')} != {nexts[cname]}")
        if c.get("next") and c["next"] not in got:
            errors.append(f"{name}.{cname}: next -> unknown clip {c['next']}")
        if cname in LOOPING.get(name, set()) and not c["loop"]:
            errors.append(f"{name}.{cname}: should loop")
    img = Image.open(tpath)
    need = (max_col * fw, (max_row + 1) * fh)
    if img.size[0] < need[0] or img.size[1] < need[1]:
        errors.append(f"{name}: texture {img.size} smaller than required {need}")
    if img.mode != "RGBA":
        errors.append(f"{name}: texture mode {img.mode} (expected RGBA)")
    # every frame must have some content except intentionally empty last frames
    import numpy as np
    a = np.array(img.convert("RGBA"))
    for cname, count in clips:
        c = got.get(cname)
        if not c:
            continue
        for f in range(count):
            x0, y0 = (c.get("start", 0) + f) * fw, c["row"] * fh
            if a[y0:y0 + fh, x0:x0 + fw, 3].max() == 0:
                errors.append(f"{name}.{cname}: frame {f} is empty")


def run():
    errors = []
    for name in ANIMS:
        check_anim(name, errors)
    for rel, size in STATIC.items():
        p = os.path.join(ASSETS, rel)
        if not os.path.exists(p):
            errors.append(f"missing {rel}")
            continue
        im = Image.open(p)
        if im.size != size:
            errors.append(f"{rel}: size {im.size} != {size}")
    ico = os.path.join(REPO, "installer", "app.ico")
    if not os.path.exists(ico):
        errors.append("missing installer/app.ico")
    else:
        sizes = set(Image.open(ico).ico.sizes())
        want = {(16, 16), (32, 32), (48, 48), (256, 256)}
        if not want <= sizes:
            errors.append(f"app.ico sizes {sorted(sizes)} missing {sorted(want - sizes)}")
    return errors


if __name__ == "__main__":
    errs = run()
    for e in errs:
        print("ERROR:", e)
    print(f"{len(ANIMS)} animation sheets, {len(STATIC)} static images, app.ico checked: "
          f"{'OK' if not errs else str(len(errs)) + ' problem(s)'}")
    sys.exit(1 if errs else 0)
