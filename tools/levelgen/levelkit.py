"""Small DSL used to author Cosmic Platformer levels from Python.

Coordinates are in tiles (16 px) unless noted; y grows downwards. The output is the
regular level JSON format, fully editable afterwards in the in-game level editor.
"""
import json
import os

T = 16
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))

# Decor sprites of every planet atlas (names are unique across atlases).
DECOR = {}
# 2.135: confins, the giga arenas' scenery; horloger: raid 2's arenas (decor_horloger.py); 2.140: asterion, the props of
# Asterion's arenas and vestiaires (decor_asterion.py).
for _atlas in ("sylvanox", "pyralis", "glacior", "confins", "horloger", "asterion"):
    _p = os.path.join(ROOT, "assets/sprites/decor/%s_decor.json" % _atlas)
    if os.path.exists(_p):
        with open(_p) as f:
            for _k, _v in json.load(f)["sprites"].items():
                DECOR.setdefault(_k, _v)


def enemy_size(kind):
    """Collision box of an enemy definition (data/enemies/<kind>.json)."""
    with open(os.path.join(ROOT, "data/enemies/%s.json" % kind), encoding="utf-8") as f:
        d = json.load(f)
    return d["size"][0] * 1.0, d["size"][1] * 1.0


# Per-planet presentation: music, light, parallax stack (see docs/ASSET_SPEC.md section 8).
PLANETS = {
    "sylvanox": {
        "music": "music/sylvanox_level.ogg", "bossMusic": "music/sylvanox_boss.ogg",
        "ambience": "music/sylvanox_ambience.ogg", "ambientLight": "#7480a8", "backgroundColor": "#0b0f1e",
        "background": [
            {"texture": "backgrounds/sylvanox/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/sylvanox/far.png", "factor": [0.1, 0.05], "offset": [0, -20]},
            {"texture": "backgrounds/sylvanox/mid.png", "factor": [0.25, 0.12], "offset": [0, 10]},
            {"texture": "backgrounds/sylvanox/abyss.png", "factor": [0.4, 0.3], "offset": [0, 210], "fillBelow": "#2f7a1a"},
            {"texture": "backgrounds/sylvanox/near.png", "factor": [0.5, 0.25], "offset": [0, 60]},
            {"texture": "backgrounds/sylvanox/fg_vines.png", "factor": [1.15, 1.0], "offset": [0, -330],
             "foreground": True, "tint": "#ffffffc0"},
        ],
    },
    "pyralis": {
        "music": "music/pyralis_level.ogg", "bossMusic": "music/pyralis_boss.ogg",
        "ambience": "music/pyralis_ambience.ogg", "ambientLight": "#9a6a5a", "backgroundColor": "#14090b",
        "background": [
            {"texture": "backgrounds/pyralis/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/pyralis/far.png", "factor": [0.1, 0.05], "offset": [0, -20]},
            {"texture": "backgrounds/pyralis/mid.png", "factor": [0.25, 0.12], "offset": [0, 10]},
            {"texture": "backgrounds/pyralis/abyss.png", "factor": [0.4, 0.3], "offset": [0, 210], "fillBelow": "#ff8a3d"},
            {"texture": "backgrounds/pyralis/near.png", "factor": [0.5, 0.25], "offset": [0, 60]},
            {"texture": "backgrounds/pyralis/fg_embers.png", "factor": [1.15, 1.0], "offset": [0, -330],
             "foreground": True, "tint": "#ffffffc0"},
        ],
    },
    "glacior": {
        "music": "music/glacior_level.ogg", "bossMusic": "music/glacior_boss.ogg",
        "ambience": "music/glacior_ambience.ogg", "ambientLight": "#8ca4c8", "backgroundColor": "#0a1428",
        "background": [
            {"texture": "backgrounds/glacior/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/glacior/far.png", "factor": [0.1, 0.05], "offset": [0, -20]},
            {"texture": "backgrounds/glacior/mid.png", "factor": [0.25, 0.12], "offset": [0, 10]},
            {"texture": "backgrounds/glacior/abyss.png", "factor": [0.4, 0.3], "offset": [0, 210], "fillBelow": "#c2dbef"},
            {"texture": "backgrounds/glacior/near.png", "factor": [0.5, 0.25], "offset": [0, 60]},
            {"texture": "backgrounds/glacior/fg_icicles.png", "factor": [1.15, 1.0], "offset": [0, -330],
             "foreground": True, "tint": "#ffffffc0"},
        ],
    },
    # Stellar Core (2.7): the star at the centre of the system; its sky is the star itself and
    # the three planets come back as echoes in its light.
    "noyau": {
        "music": "music/sylvanox_depths.ogg", "bossMusic": "music/pyralis_boss.ogg",
        "ambience": "music/pyralis_ambience.ogg", "ambientLight": "#a890c8", "backgroundColor": "#0a0716",
        "background": [
            {"texture": "backgrounds/noyau/sky.png", "factor": [0.0, 0.0], "fill": True},
            {"texture": "backgrounds/noyau/far.png", "factor": [0.1, 0.05], "offset": [0, -20]},
            {"texture": "backgrounds/noyau/mid.png", "factor": [0.25, 0.12], "offset": [0, 10]},
            {"texture": "backgrounds/noyau/abyss.png", "factor": [0.4, 0.3], "offset": [0, 210], "fillBelow": "#ffd98a"},
            {"texture": "backgrounds/noyau/near.png", "factor": [0.5, 0.25], "offset": [0, 60]},
            {"texture": "backgrounds/noyau/fg_motes.png", "factor": [1.15, 1.0], "offset": [0, -330],
             "foreground": True, "tint": "#ffffffc0"},
        ],
    },
    # 2.48: Les Confins, beyond the dying star: Pyralis' layers in ash and violet embers.
    "confins": {
        "music": "music/pyralis_level.ogg", "bossMusic": "music/pyrrhax_boss.ogg",
        "ambience": "music/pyralis_ambience.ogg", "ambientLight": "#8a6a8e", "backgroundColor": "#0c0610",
        "background": [
            {"texture": "backgrounds/pyralis/sky.png", "factor": [0.0, 0.0], "fill": True, "tint": "#9a7ab0"},
            {"texture": "backgrounds/pyralis/far.png", "factor": [0.1, 0.05], "offset": [0, -20], "tint": "#7a5a8a"},
            {"texture": "backgrounds/pyralis/mid.png", "factor": [0.25, 0.12], "offset": [0, 10], "tint": "#6a4a70"},
            {"texture": "backgrounds/pyralis/abyss.png", "factor": [0.4, 0.3], "offset": [0, 210], "fillBelow": "#b04a6a",
             "tint": "#c07a9a"},
            {"texture": "backgrounds/pyralis/near.png", "factor": [0.5, 0.25], "offset": [0, 60], "tint": "#584058"},
            {"texture": "backgrounds/pyralis/fg_embers.png", "factor": [1.15, 1.0], "offset": [0, -330],
             "foreground": True, "tint": "#ff9ad0c0"},
        ],
    },
}


def _aethra_background():
    """Parallax planes of Aethra (2.19, made by tools/assetgen): the usual stack of the other
    planets, read from the files present in assets/backgrounds/aethra (its foreground plane
    is whichever fg_*.png the art provides). Run the Aethra levels again after the art changes."""
    folder = os.path.join(ROOT, "assets", "backgrounds", "aethra")
    fg = sorted(f for f in os.listdir(folder) if f.startswith("fg_") and f.endswith(".png")) if os.path.isdir(folder) else []
    planes = [
        {"texture": "backgrounds/aethra/sky.png", "factor": [0.0, 0.0], "fill": True},
        {"texture": "backgrounds/aethra/far.png", "factor": [0.1, 0.05], "offset": [0, -20]},
        {"texture": "backgrounds/aethra/mid.png", "factor": [0.25, 0.12], "offset": [0, 10]},
        {"texture": "backgrounds/aethra/abyss.png", "factor": [0.4, 0.3], "offset": [0, 210], "fillBelow": "#2a1c4a"},
        {"texture": "backgrounds/aethra/near.png", "factor": [0.5, 0.25], "offset": [0, 60]},
    ]
    if fg:
        planes.append({"texture": "backgrounds/aethra/" + fg[0], "factor": [1.15, 1.0], "offset": [0, -330],
                       "foreground": True, "tint": "#ffffffc0"})
    return planes


# Aethra (2.19): the planet of the sanctuaries, islands over an ocean of nebula, violet and
# gold light; each level brings one element (roots, frost, magma, void) and its guardian's
# music (the level sets bossMusic).
PLANETS["aethra"] = {
    "music": "music/aethra_level.ogg", "bossMusic": "",
    "ambience": "music/aethra_ambience.ogg", "ambientLight": "#a294c8", "backgroundColor": "#0c0a1c",
    "background": _aethra_background(),
}


# Power slots (version 2.3): powers carried at once in every campaign level, and the
# start set of each level (the other powers come from tablets and power stations).
MAX_POWERS = 4
START_POWERS = {
    # 2.158: two powers at the start (sylvanox_01: none), the others from the stations as the
    # route asks for them; before every boss a ranged attack is carried or offered (BOSS_RANGED).
    "sylvanox_01": [],
    "sylvanox_02": ["dash", "wave"],
    "sylvanox_03": ["wave", "glide"],  # zone 2 teaches the grapple (its own tablet)
    "sylvanox_04": ["dash", "shield"],
    "glacior_01": ["dash", "ground_pound"],
    "glacior_02": ["triple_jump", "grapple"],  # the dive and the plasma alcove ask for the triple jump
    "glacior_03": ["triple_jump", "grapple"],
    "glacior_04": ["glide", "dash"],
    "pyralis_01": ["dash", "glide"],
    "pyralis_02": ["wave", "glide"],
    "pyralis_03": ["grapple", "glide"],
    "pyralis_04": ["dash", "glide", "grapple", "charge_shot"],  # 2.171: La Tour de Magma (no station)
    "noyau_01": ["dash", "wave", "shield", "charge_shot"],
    "noyau_02": ["dash", "wave", "shield", "grapple"],
    "noyau_03": ["dash", "grapple", "glide", "charge_shot"],  # 2.33: the rooms of the dying star
    "confins_01": ["dash", "grapple", "glide", "charge_shot"],  # 2.48: the rooms of the scorched crust
    "confins_02": ["dash", "grapple", "glide", "charge_shot"],  # 2.49: the granite galleries
    "confins_03": ["dash", "grapple", "glide", "charge_shot"],  # 2.53: the abyssal trench
    "confins_04": ["dash", "grapple", "glide", "charge_shot"],  # 2.56: the nest of ashes
    "confins_05": ["dash", "grapple", "glide", "charge_shot"],  # 2.57: the crypt of names
    "confins_06": ["dash", "grapple", "glide", "charge_shot"],  # 2.58: the drowned foundry
    # Aethra (2.19): the new power of the planet waits on its tablet at the start of the level.
    "aethra_01": ["dash", "grapple"],
    "aethra_02": ["glide", "dash"],
    "aethra_03": ["dash", "charge_shot"],
    "aethra_04": ["dash", "grapple"],
    # Drakonys (2.156): the planet of the dragons, platforming and speedrun; its mounts are optional.
    "drakonys_01": ["dash", "glide"],
    "drakonys_02": ["dash", "triple_jump"],
    "drakonys_03": ["glide", "grapple"],
    "drakonys_04": ["grapple", "shield"],
    "drakonys_05": ["dash", "glide"],
    "drakonys_06": ["dash", "glide", "grapple", "charge_shot"],  # the arena of echoes: the tablets to choose from
}

# 2.158: the ranged attack the station offers before the boss of a level that starts without one
# (CosmicPlatformer --plan-stations: `needsPower` "a|b..." of the boss, the first one offered).
BOSS_RANGED = {
    "sylvanox_03": "charge_shot", "sylvanox_04": "wave",
    "glacior_01": "charge_shot", "glacior_02": "charge_shot", "glacior_03": "charge_shot", "glacior_04": "boomerang",
    "pyralis_01": "wave", "pyralis_03": "charge_shot",
    "aethra_02": "wave", "aethra_04": "boomerang_charge",
    "drakonys_01": "wave", "drakonys_02": "charge_shot", "drakonys_03": "boomerang", "drakonys_04": "wave",
    "drakonys_05": "plasma_bomb",
}
RANGED = ["wave", "charge_shot", "boomerang", "boomerang_charge", "plasma_bomb"]
# 2.158: the levels whose start powers, stations or rooms changed: a new revision, fresh rankings.
REVISED_2158 = {"sylvanox_02", "sylvanox_03", "sylvanox_04", "glacior_01", "glacior_02", "glacior_03", "glacior_04",
                "pyralis_01", "pyralis_02", "pyralis_03", "pyralis_04", "aethra_01", "aethra_02", "aethra_03", "aethra_04",
                "drakonys_01", "drakonys_02", "drakonys_03", "drakonys_04", "drakonys_05", "drakonys_06", "noyau_02"}


def giga_powers(level_id):
    """2.50: the power tablets of a giga boss's arena: every power of the game (data/powers),
    except those carried from the start (START_POWERS), in a fixed order (by id): a new power of
    the game joins every giga boss arena when its level is generated again."""
    start = set(START_POWERS.get(level_id, []))
    ids = sorted(f[:-5] for f in os.listdir(os.path.join(ROOT, "data", "powers")) if f.endswith(".json"))
    return [p for p in ids if p not in start]
POWER_NAMES = {
    "dash": "le Dash", "wave": "l'Onde", "shield": "le Bouclier", "impulse": "l'Impulsion", "teleport": "la Téléportation",
    "glide": "le Planeur", "grapple": "le Grappin", "ground_pound": "la Frappe sismique", "charge_shot": "le Tir chargé",
    "triple_jump": "le Triple saut", "time_slow": "le Ralenti", "magnet": "l'Aimant", "air_dash": "la Ruée aérienne",
    "plasma_bomb": "la Bombe plasma",
    "boomerang": "la Lame boomerang", "boomerang_charge": "le Boomerang chargé", "frost_nova": "la Nova de givre", "decoy": "le Leurre holographique",
    "recall": "la Balise de rappel",
}

class Level:
    def __init__(self, level_id, name, width_tiles, height_tiles):
        self.data = {
            "format": "cosmic.level", "formatVersion": 1, "id": level_id, "name": name,
            "description": "", "planet": "sylvanox", "author": "Cosmic Studio", "version": "1.0",
            "difficulty": 2, "music": "", "bossMusic": "", "ambience": "",
            "bounds": [0, 0, width_tiles * T, height_tiles * T],
            "ambientLight": "#6e78a0", "backgroundColor": "#0b0f1e", "background": [],
            "timer": {}, "medals": {}, "startPowers": [], "cameraZoom": 1.0,
            "layers": [
                {"id": "bg_decor", "name": "Décor arrière", "order": 0, "visible": True, "locked": False},
                {"id": "terrain", "name": "Terrain", "order": 10, "visible": True, "locked": False},
                {"id": "gameplay", "name": "Gameplay", "order": 20, "visible": True, "locked": False},
                {"id": "fg_decor", "name": "Décor avant", "order": 30, "visible": True, "locked": False,
                 "foreground": True},
            ],
            "objects": [], "events": [], "intro": {}, "outro": {}, "metadata": {},
        }
        self._next = 1
        self._ev = 1
        self.crumble_style = "ruins"

    def planet(self, planet_id):
        """Applies the planet presentation preset (music, light, parallax background)."""
        import copy
        p = PLANETS[planet_id]
        d = self.data
        d["planet"] = planet_id
        for k in ("music", "bossMusic", "ambience", "ambientLight", "backgroundColor"):
            d[k] = p[k]
        d["background"] = copy.deepcopy(p["background"])
        self.crumble_style = {"pyralis": "basalt", "glacior": "ice"}.get(planet_id, "ruins")

    # ------------------------------------------------------------------ core
    def obj(self, type_, rect, layer="gameplay", props=None, rotation=0, flip=False, z=0, oid=None):
        if oid is None:
            oid = "o%d" % self._next
            self._next += 1
        o = {"id": oid, "type": type_, "layer": layer, "rect": [float(v) for v in rect]}
        if rotation:
            o["rotation"] = rotation
        if flip:
            o["flipX"] = True
        if z:
            o["z"] = z
        if props:
            o["props"] = props
        self.data["objects"].append(o)
        return oid

    def event(self, source, trigger, actions, once=True, delay=0.0, params=None, name=""):
        eid = "ev%d" % self._ev
        self._ev += 1
        e = {"id": eid, "source": source, "trigger": trigger, "once": once, "actions": actions}
        if delay:
            e["delay"] = delay
        if params:
            e["params"] = params
        if name:
            e["name"] = name
        self.data["events"].append(e)
        return eid

    # --------------------------------------------------------------- terrain
    island_bottom = None  # callable(y0) -> bottom tile for floating islands

    def solid(self, x0, y0, x1, y1, material="ruin_stone", deco=True, layer="terrain", collision=True):
        if y1 == "island" and self.island_bottom:
            y1 = self.island_bottom(x0, y0, x1)
        props = {"material": material}
        if not deco:
            props["decorTop"] = False
        if not collision:
            props["collision"] = False
        return self.obj("solid", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], layer, props)

    def fake_wall(self, x0, y0, x1, y1, material="ruin_stone"):
        """Secret wall (docs/LEVEL_FORMAT.md): looks like the terrain around it, Nova walks through it and
        it turns see-through while she is behind it. Display only: no collision."""
        o = self.solid(x0, y0, x1, y1, material, collision=False)
        self.data["objects"][-1]["props"]["secret"] = True
        return o

    def oneway(self, x0, x1, y, style="ruin_bridge"):
        return self.obj("oneway", [x0 * T, y * T, (x1 - x0) * T, T], "terrain", {"style": style})

    def moving(self, x, y, w_tiles, dx, dy, speed=60, wait=0.6, phase=0.0, active=True, triggered=False, oneway=False):
        return self.obj("moving_platform", [x * T, y * T, w_tiles * T, T], "gameplay",
                        {"dx": dx * T, "dy": dy * T, "speed": speed, "wait": wait, "phase": phase,
                         "active": active, "triggered": triggered, "oneway": oneway})

    def crumble(self, x, y, w_tiles=3, delay=0.45, respawn=3.0, style=None):
        props = {"delay": delay, "respawn": respawn}
        style = style or self.crumble_style
        if style != "ruins":
            props["style"] = style
        return self.obj("crumble_platform", [x * T, y * T, w_tiles * T, T], "gameplay", props)

    def gate(self, x, y, w_tiles, h_tiles, power, respawn=False):
        return self.obj("power_gate", [x * T, y * T, w_tiles * T, h_tiles * T], "gameplay",
                        {"power": power, "respawn": respawn})

    def bounce(self, x, y_ground, power=430):
        return self.obj("bounce_pad", [x * T - 16, y_ground * T - 16, 32, 16], "gameplay", {"power": power})

    def footholds(self, x0, x1, rows, style, keep=(), w=6, sub_gap=12, min_gap=18, clear=3):
        """Titan 13: more footholds in a boss arena. On each row (a tile row, the ledges' surface), every
        free span of at least `min_gap` tiles between x0 and x1 gets evenly spaced ledges `w` wide, so that
        no gap left on that row is wider than `sub_gap` (a plain jump). A ledge is never put in a keep-out
        rectangle (tiles: x0, y0, x1, y1: a mechanism, the boss's room…), on the path of a moving platform,
        in a solid or a ladder, or less than `clear` rows over or under another surface it overlaps.
        Reads the objects already placed: call it last. Returns the ids of the ledges added."""
        def tiles(o):
            r = o["rect"]
            return r[0] / T, r[1] / T, (r[0] + r[2]) / T, (r[1] + r[3]) / T
        blocks, surfaces = [list(k) for k in keep], []
        for o in self.data["objects"]:
            t = o["type"]
            if t in ("oneway", "crumble_platform"):
                surfaces.append(tiles(o))
            elif t == "moving_platform":
                a, b, c, d = tiles(o)
                dx, dy = o["props"]["dx"] / T, o["props"]["dy"] / T
                blocks.append([min(a, a + dx) - 2, min(b, b + dy) - 3, max(c, c + dx) + 2, max(d, d + dy) + 3])
            elif t in ("solid", "ladder"):
                a, b, c, d = tiles(o)
                if t == "solid" and o.get("props", {}).get("collision") is False:
                    continue
                blocks.append([a - 1, b - 2, c + 1, d + 1])
                surfaces.append((a, b, c, b + 1))
        added = []
        for row in rows:
            used = sorted((a, c) for a, b, c, _ in surfaces if b == row and c > x0 and a < x1)
            spans, at = [], x0
            for a, c in used:
                if a > at:
                    spans.append((at, a))
                at = max(at, c)
            if x1 > at:
                spans.append((at, x1))
            for a, c in spans:
                gap = c - a
                if gap < min_gap:
                    continue
                n = max(1, int(-(-(gap - sub_gap) // (w + sub_gap))))
                step = (gap - n * w) / float(n + 1)
                for k in range(n):
                    px = int(round(a + step * (k + 1) + w * k))
                    box = (px, row, px + w, row + 1)
                    if any(box[0] < b[2] and box[2] > b[0] and box[1] < b[3] and box[3] > b[1] for b in blocks):
                        continue
                    if any(abs(sb - row) < clear and sb != row and px < sc and px + w > sa for sa, sb, sc, _ in surfaces):
                        continue
                    added.append(self.oneway(px, px + w, row, style))
                    surfaces.append((px, row, px + w, row + 1))
        return added

    def ladder(self, x, y0, y1, w_tiles=1):
        return self.obj("ladder", [x * T, y0 * T, w_tiles * T, (y1 - y0) * T], "gameplay")

    def spikes(self, x0, x1, y_ground, rotation=0, damage=1):
        return self.obj("spikes", [x0 * T, y_ground * T - T, (x1 - x0) * T, T], "gameplay",
                        {"damage": damage}, rotation=rotation)

    def liquid(self, x0, x1, y0, y1, kind="acid"):
        return self.obj("liquid", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], "gameplay", {"kind": kind})

    def laser(self, x, y, length_tiles, rotation=0, on=1.5, off=1.5, warn=0.6, phase=0.0, active=True):
        # (x, y) = emitter centre in tiles; beam goes towards `rotation`.
        import math
        a = math.radians(rotation)
        L = length_tiles * T
        cx = x * T + math.cos(a) * (L / 2 - 8)
        cy = y * T + math.sin(a) * (L / 2 - 8)
        return self.obj("laser", [cx - L / 2, cy - 8, L, 16], "gameplay",
                        {"onTime": on, "offTime": off, "warnTime": warn, "phase": phase, "active": active},
                        rotation=rotation)

    # -------------------------------------------------------------- gameplay
    def start(self, x, y_ground):
        return self.obj("player_start", [x * T - 5, y_ground * T - 22, 10, 22])

    def checkpoint(self, x, y_ground, label="", optional=False):
        """optional: checkpoint of a detour or of an alternative route (the shortcut detector
        does not require the route to pass by it)."""
        props = {"label": label}
        if optional:
            props["optional"] = True
        return self.obj("checkpoint", [x * T - 12, y_ground * T - 48, 24, 48], props=props)

    def exit(self, x, y_ground, locked=False):
        return self.obj("exit", [x * T - 20, y_ground * T - 64, 40, 64], props={"locked": locked})

    def shard(self, x, y):
        return self.obj("shard", [x * T - 6, y * T - 6, 12, 12], props={"value": 50})

    def shards_line(self, x0, y0, x1, y1, n):
        for i in range(n):
            t = i / (n - 1) if n > 1 else 0
            self.shard(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t)

    def shards_arc(self, x0, x1, y, height, n):
        for i in range(n):
            t = i / (n - 1) if n > 1 else 0
            self.shard(x0 + (x1 - x0) * t, y - height * 4 * t * (1 - t))

    def relic(self, x, y, name):
        return self.obj("relic", [x * T - 8, y * T - 8, 16, 16], props={"value": 1000, "name": name})

    def orb(self, kind, x, y):
        return self.obj(kind, [x * T - 6, y * T - 6, 12, 12], props={"amount": 2 if kind == "health_orb" else 40})

    def power(self, x, y, power, message=""):
        return self.obj("power_unlock", [x * T - 12, y * T - 12, 24, 24], props={"power": power, "message": message})

    def door(self, x, y_top, h_tiles=4, open_=False):
        return self.obj("door", [x * T, y_top * T, 16, h_tiles * T], props={"open": open_})

    def lever(self, x, y_ground, targets, one_shot=True):
        return self.obj("lever", [x * T - 8, y_ground * T - 16, 16, 16], props={"targets": targets, "oneShot": one_shot})

    # 2.176 mechanics (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »)
    def timed_lever(self, x, y_ground, targets, duration=8.0):
        return self.obj("lever", [x * T - 8, y_ground * T - 16, 16, 16],
                        props={"targets": targets, "oneShot": False, "duration": duration})

    def conveyor(self, x0, x1, y_ground, speed):
        """A belt laid in the floor (its top on row y_ground); speed in px/s, negative to the left."""
        return self.obj("conveyor", [x0 * T, y_ground * T, (x1 - x0) * T, 8], props={"speed": speed})

    def boost(self, x0, x1, y_ground, direction="right", speed=520):
        return self.obj("boost_pad", [x0 * T, y_ground * T, (x1 - x0) * T, 8], props={"dir": direction, "speed": speed})

    def push_block(self, x, y_ground, w_tiles=3, h_tiles=3, speed=110):
        return self.obj("push_block", [x * T, (y_ground - h_tiles) * T, w_tiles * T, h_tiles * T], props={"speed": speed})

    def color_block(self, x0, y0, x1, y1, color="red"):
        return self.obj("color_block", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], props={"color": color})

    def color_switch(self, x, y_ground):
        return self.obj("color_switch", [x * T - 12, y_ground * T - 24, 24, 24])

    def beat_platform(self, x, y, w_tiles=3, period=3.0, on=1.5, offset=0.0, warn=0.6):
        return self.obj("beat_platform", [x * T, y * T, w_tiles * T, 16],
                        props={"period": period, "on": on, "offset": offset, "warn": warn})

    def melt_ice(self, x, y, w_tiles=4, melt=1.2, refreeze=3.0):
        return self.obj("melt_ice", [x * T, y * T, w_tiles * T, T], props={"melt": melt, "refreeze": refreeze})

    def vanish_floor(self, x0, x1, y, delay=0.3, respawn=0.0):
        return self.obj("vanish_floor", [x0 * T, y * T, (x1 - x0) * T, T], props={"delay": delay, "respawn": respawn})

    def current(self, x0, y0, x1, y1, direction="right", speed=120):
        return self.obj("current", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], props={"dir": direction, "speed": speed})

    def color_key(self, x, y, color="red"):
        return self.obj("color_key", [x * T - 12, y * T - 12, 24, 24], props={"color": color})

    def key_door(self, x, y_top, h_tiles=4, color="red"):
        return self.obj("key_door", [x * T, y_top * T, 16, h_tiles * T], props={"color": color})

    # 2.177 / 2.179 mechanics
    def cracked_wall(self, x, y0, y1, w_tiles=2):
        """A wall only a bomb breaks; from y0 = -3 it reaches the ceiling (nothing passes over it)."""
        return self.obj("cracked_wall", [x * T, y0 * T, w_tiles * T, (y1 - y0) * T])

    def bomb(self, x, y_ground, fuse=2.0, radius=80, damage=1):
        return self.obj("bomb", [x * T - 12, y_ground * T - 24, 24, 24], props={"fuse": fuse, "radius": radius, "damage": damage})

    def dark_zone(self, x0, y0, x1, y1, darkness=0.75):
        return self.obj("dark_zone", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], props={"darkness": darkness})

    def circuit(self, x, y, targets, need=2):
        """A logic circuit (a box 4 tiles wide centred on x, its top on row y): opens `targets` once `need` inputs are on."""
        if isinstance(targets, (list, tuple)):
            targets = ", ".join(targets)
        return self.obj("circuit", [x * T - 32, y * T, 64, 24], props={"need": need, "targets": targets})

    def carry_block(self, x, y_ground, size_tiles=2):
        return self.obj("carry_block", [x * T, (y_ground - size_tiles) * T, size_tiles * T, size_tiles * T])

    def portals(self, ax, ay_ground, bx, by_ground, color="violet"):
        """Two linked portals standing on the ground at (ax, ay_ground) and (bx, by_ground)."""
        a = "portal%d" % self._next
        b = "portal%d" % (self._next + 1)
        self.obj("portal", [ax * T - 16, ay_ground * T - 48, 32, 48], props={"link": b, "color": color}, oid=a)
        self.obj("portal", [bx * T - 16, by_ground * T - 48, 32, 48], props={"link": a, "color": color}, oid=b)
        return a, b

    # 2.186: pipes and hit blocks
    def pipes(self, ax, a_top, bx, b_top, b_down=False, w_tiles=2):
        """Two linked pipes: tile columns ax and bx (their left edge), mouths at rows a_top and b_top. The first stands on
        the ground below it; the second too, or hangs from the ceiling (b_down: its mouth at row b_top, at its bottom)."""
        a = "pipe%d" % self._next
        b = "pipe%d" % (self._next + 1)
        self.obj("pipe", [ax * T, a_top * T, w_tiles * T, 2 * T], props={"link": b}, oid=a)
        self.obj("pipe", [bx * T, (b_top - 2) * T if b_down else b_top * T, w_tiles * T, 2 * T],
                 props={"link": a, "dir": "down" if b_down else "up"}, oid=b)
        return a, b

    def pipe_body(self, pid, y_bottom):
        """Lengthens pipe `pid` down (an up pipe) to row y_bottom, so that it stands on the ground."""
        for o in self.data["objects"]:
            if o["id"] == pid:
                o["rect"][3] = float(y_bottom * T - o["rect"][1])
                return o
        raise KeyError(pid)

    def zipline(self, xa, ya, xb, yb, speed=260):
        """A zip line from (xa, ya), its high end, down to (xb, yb) (tiles)."""
        assert ya < yb, "the line starts at its high end"
        return self.obj("zipline", [min(xa, xb) * T, ya * T, abs(xb - xa) * T, (yb - ya) * T],
                        props={"dir": "right" if xb > xa else "left", "speed": speed})

    def hit_block(self, x, y, contents="brick", count=1):
        """A 1-tile block at tile (x, y): "brick", "shards" (count hits), "heart", "health", "vine" (count tiles high)."""
        props = {"contents": contents}
        if contents in ("shards", "vine"):
            props["count"] = count
        return self.obj("hit_block", [x * T, y * T, T, T], props=props)

    def receptor(self, x, y_ground, targets, duration=0.0):
        return self.obj("receptor", [x * T - 8, y_ground * T - 32, 16, 32],
                        props={"targets": targets, "duration": duration})

    def sign(self, x, y_ground, text, auto=True):
        return self.obj("sign", [x * T - 12, y_ground * T - 24, 24, 24], props={"text": text, "auto": auto})

    def trigger(self, x0, y0, x1, y1, once=True):
        return self.obj("trigger", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], props={"once": once})

    def combat(self, x0, y0, x1, y1, doors="", waves="", lock=True, music=""):
        return self.obj("combat_zone", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T],
                        props={"doors": doors, "waves": waves, "lockCamera": lock, "music": music})

    def camzone(self, x0, y0, x1, y1, mode="clamp", zoom=0.0):
        return self.obj("camera_zone", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T],
                        props={"mode": mode, "zoom": zoom})

    def secret(self, x0, y0, x1, y1, message):
        return self.obj("secret_area", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], props={"message": message})

    def enemy(self, kind, x, y_ground, patrol_tiles=6, face_left=False, dormant=False, boss=False, **more):
        """(x, y_ground) in tiles = feet of the enemy (flying ones hover from there). `more`: other level properties
        the engine reads (linkGroup, totem: game/levels/ObjectTypes.cpp)."""
        w, h = enemy_size(kind)
        return self.obj("enemy", [x * T - w / 2, y_ground * T - h, w, h],
                        props={"enemy": kind, "faceLeft": face_left, "patrol": patrol_tiles * T,
                               "dormant": dormant, "boss": boss, **more})

    # -------------------------------------------------------------- abilities
    def grapple(self, x, y):
        """Grapple anchor centred on (x, y) tiles; reachable from about 10 tiles."""
        return self.obj("grapple_point", [x * T - 12, y * T - 12, 24, 24])

    def updraft(self, x0, x1, y_top, y_bottom, strength=230, vent=True):
        return self.obj("updraft", [x0 * T, y_top * T, (x1 - x0) * T, (y_bottom - y_top) * T], "gameplay",
                        {"strength": strength, "vent": vent})

    def cracked_floor(self, x0, x1, y, h_tiles=1, respawn=False):
        """Floor slab broken by a ground pound (top at row y)."""
        return self.gate(x0, y, x1 - x0, h_tiles, "ground_pound", respawn)

    def heart(self, x, y, hearts=1):
        """Crystal heart (max health +1 for the level) centred on (x, y) tiles."""
        return self.obj("heart_container", [x * T - 8, y * T - 8, 16, 16], props={"hearts": hearts})

    # ----------------------------------------------------------------- decor
    def decor(self, name, x, y, layer="bg_decor", scale=1.0, flip=False, alpha=1.0, tint="#ffffff", sway=0.0,
              rotation=0, glow=True):
        """(x, y) in tiles = the sprite pivot position (bottom-centre for most sprites)."""
        s = DECOR[name]
        w, h = s["rect"][2] * scale, s["rect"][3] * scale
        px, py = s["pivot"][0] * scale, s["pivot"][1] * scale
        rect = [x * T - px, y * T - py, w, h]
        props = {"sprite": name, "alpha": alpha, "tint": tint, "animSpeed": 1.0, "glow": glow, "sway": sway}
        return self.obj("decor", rect, layer, props, rotation=rotation, flip=flip)

    def light(self, x, y, color="#39f0d8", radius=80, flicker=0.1, bloom=True):
        return self.obj("light", [x * T - 8, y * T - 8, 16, 16], "gameplay",
                        {"color": color, "radius": radius, "flicker": flicker, "bloom": bloom})

    def emitter(self, x0, y0, x1, y1, effect="fireflies", rate=1.5, layer="gameplay"):
        return self.obj("emitter", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], layer,
                        {"effect": effect, "rate": rate})

    # ------------------------------------------------------------ Horlogerie (simulation 23)
    # The mechanisms of the Échappement (raid 2, docs/RAIDS.md §34, docs/LEVEL_FORMAT.md « Horlogerie »). Tiles as
    # everywhere here; `world` is the world of the watch whose colours they take (serre, glacier, forge, ruines,
    # archives, cadran). Each one returns its id; ids are what links them (keys, plates, loops, clocks).
    def gear(self, cx, cy, radius_tiles=3, teeth=12, speed=40, phase=0.0, master="", active=True, solid=True,
             world="cadran", oid=None):
        """A gear centred on (cx, cy) whose crown (the top of its teeth) has this radius; `speed` in degrees per second
        (negative: the other way); `master`: the id of the gear that drives it (it turns the other way)."""
        r = radius_tiles * T
        return self.obj("gear", [cx * T - r, cy * T - r, 2 * r, 2 * r], props={
            "teeth": teeth, "speed": speed, "phase": phase, "master": master, "active": active, "solid": solid,
            "world": world}, oid=oid)

    def gear_train(self, cx, cy, radii, speed=40, teeth_per_tile=4, world="cadran"):
        """Gears side by side from (cx, cy), each driven by the one before (their teeth by their size): their ids."""
        ids, x, prev = [], cx, ""
        for i, r in enumerate(radii):
            if i:
                x += radii[i - 1] + r - 0.4  # their teeth mesh
            ids.append(self.gear(x, cy, r, teeth=max(6, int(r * teeth_per_tile)), speed=speed, master=prev, world=world))
            prev = ids[-1]
        return ids

    def pendulum(self, x, y_pivot, length_tiles=8, width_tiles=2, amplitude=40, period=3.0, phase=0.0, grip=True,
                 active=True, world="cadran"):
        """A pendulum hung at (x, y_pivot); its weight (a platform `width_tiles` wide) at `length_tiles` below."""
        return self.obj("pendulum", [x * T - width_tiles * T / 2, y_pivot * T, width_tiles * T, length_tiles * T + 8],
                        props={"amplitude": amplitude, "period": period, "phase": phase, "grip": grip,
                               "active": active, "world": world})

    def escapement(self, x, y, w_tiles=3, h_tiles=1, step=(0, -1), steps=4, interval=1.0, move=0.12, back="pingpong",
                   phase=0.0, solid=False, active=True, world="cadran"):
        """A block that advances by notches: `step` (tiles) each `interval` seconds, `steps` times, then comes back."""
        return self.obj("escapement", [x * T, y * T, w_tiles * T, h_tiles * T], props={
            "dx": step[0] * T, "dy": step[1] * T, "steps": steps, "interval": interval, "move": move, "back": back,
            "phase": phase, "solid": solid, "active": active, "world": world})

    def escapement_stairs(self, x, y_ground, n=4, w_tiles=2, rise=1, interval=1.0, world="cadran"):
        """A staircase climbing one step a second: `n` blocks side by side, each one notch later than the one before."""
        return [self.escapement(x + k * w_tiles, y_ground - 1, w_tiles, 1, (0, -rise), steps=n, interval=interval,
                                phase=k * interval, world=world) for k in range(n)]

    def winding_key(self, x, y_ground, targets, duration=6.0, ramp=1.5, world="cadran"):
        """A key standing on the ground at x: struck, it drives `targets` (ids, a list or « a, b ») for `duration`."""
        if isinstance(targets, (list, tuple)):
            targets = ", ".join(targets)
        return self.obj("winding_key", [x * T - 8, y_ground * T - 24, 16, 24],
                        props={"targets": targets, "duration": duration, "ramp": ramp, "world": world})

    def time_field(self, x0, y0, x1, y1, factor=0.5, active=True, world="cadran"):
        """A bubble (the ellipse in the rectangle) where time runs `factor` times as fast."""
        return self.obj("time_field", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T],
                        props={"factor": factor, "active": active, "world": world})

    def flash_vine(self, x, y0, y1, form="ladder", grow=0.8, hold=1.6, wither=0.6, rest=1.2, phase=0.0, world="serre",
                   flip=False):
        """A vine growing and withering in a loop: a ladder from y1 up to y0 (x, one tile wide), or a bridge (form
        « bridge »: from x0 = x to x1 = y1 on the row y0, rooted at its left; `flip`: at its right)."""
        props = {"form": form, "grow": grow, "hold": hold, "wither": wither, "rest": rest, "phase": phase, "world": world}
        if form == "bridge":
            return self.obj("flash_vine", [x * T, y0 * T, (y1 - x) * T, T], props=props, flip=flip)
        return self.obj("flash_vine", [x * T, y0 * T, T, (y1 - y0) * T], props=props)

    def bud(self, x, y, w_tiles=3, radius=64, stay=2.5, regrow=2.0, world="serre"):
        """A bud whose petals open into a platform (its top on row y) when someone comes within `radius` px."""
        return self.obj("bud", [x * T, y * T, w_tiles * T, T], props={"radius": radius, "stay": stay, "regrow": regrow,
                                                                      "world": world})

    def thorn_wall(self, x, y0, y1, travel_tiles, speed=70, w_tiles=2, damage=1, active=False, reset=True,
                   start_on="", world="serre"):
        """A wall of thorns from row y0 to y1 that advances `travel_tiles` (negative: leftwards) once set off;
        `start_on`: the id of a trigger (or plate) whose « enter » (« pressed ») sets it off."""
        oid = self.obj("thorn_wall", [x * T, y0 * T, w_tiles * T, (y1 - y0) * T], props={
            "dx": travel_tiles * T, "dy": 0, "speed": speed, "damage": damage, "active": active,
            "resetOnRespawn": reset, "world": world})
        if start_on:
            self.event(start_on, "enter", [{"type": "activate", "target": oid}], once=False)
        return oid

    def snowflake(self, x, y, fall_tiles=12, w_tiles=2, speed=28, respawn=0.8, sway=6, phase=0.0, world="glacier"):
        return self.obj("snowflake", [x * T, y * T, w_tiles * T, T], props={
            "fall": fall_tiles * T, "speed": speed, "respawn": respawn, "sway": sway, "phase": phase, "world": world})

    def frozen_hourglass(self, x, y_ground, radius=120, duration=4.0, cooldown=1.0, world="glacier"):
        return self.obj("frozen_hourglass", [x * T - 12, y_ground * T - 32, 24, 32],
                        props={"radius": radius, "duration": duration, "cooldown": cooldown, "world": world})

    def time_loop(self, x0, y0, x1, y1, period=8.0, targets="", phase=0.0, world="forge", echo=False, levers=True):
        """A loop over the rectangle; `echo`: with its echo of Nova (placed at its top left). Returns its id (and the
        echo's id when `echo`)."""
        oid = self.obj("time_loop", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T],
                       props={"period": period, "targets": targets, "phase": phase, "world": world})
        if not echo:
            return oid
        eid = self.nova_echo(x0 + 1, y0 + 1, oid, levers=levers, world=world)
        return oid, eid

    def nova_echo(self, x, y, loop, levers=True, world="forge"):
        return self.obj("nova_echo", [x * T, y * T, 24, 24], props={"loop": loop, "levers": levers, "world": world})

    def pressure_plate(self, x, y_ground, targets, w_tiles=2, invert=False, world="forge"):
        """A plate on the ground (its top on row y_ground): open `targets` while someone stands on it."""
        if isinstance(targets, (list, tuple)):
            targets = ", ".join(targets)
        return self.obj("pressure_plate", [x * T, y_ground * T - 8, w_tiles * T, 8],
                        props={"targets": targets, "invert": invert, "world": world})

    def rewind_stone(self, x, y, w_tiles=2, mode="approach", drop=96, rise=0.5, stay=0.0, radius=48, period=4.0,
                     phase=0.0, world="ruines"):
        """A block in its place (row y) that starts fallen `drop` px below and rises back (approach or cycle)."""
        return self.obj("rewind_stone", [x * T, y * T, w_tiles * T, T], props={
            "mode": mode, "drop": drop, "rise": rise, "stay": stay, "radius": radius, "period": period,
            "phase": phase, "world": world})

    def rewind_bridge(self, x0, x1, y, w_tiles=2, **kw):
        """A bridge of rewind stones from x0 to x1 that rebuilds itself under the feet."""
        return [self.rewind_stone(x, y, w_tiles, **kw) for x in range(x0, x1, w_tiles)]

    def rising_rubble(self, x, y_top, y_bottom, w_tiles=2, count=3, speed=40, damage=1, phase=0.0, world="ruines"):
        return self.obj("rising_rubble", [x * T, y_top * T, w_tiles * T, (y_bottom - y_top) * T], props={
            "count": count, "speed": speed, "damage": damage, "phase": phase, "world": world})

    def suspended_second(self, x0, y0, x1, y1, frozen=2.0, running=2.0, phase=0.0, world="archives"):
        return self.obj("suspended_second", [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T],
                        props={"frozen": frozen, "running": running, "phase": phase, "world": world})

    def suspended_page(self, x, y, w_tiles=2, second="", drift="fall", distance=160, world="archives"):
        return self.obj("suspended_page", [x * T, y * T, w_tiles * T, 8],
                        props={"second": second, "drift": drift, "distance": distance, "world": world})

    def clock_hand(self, cx, cy, length_tiles=10, back_tiles=2, speed=20, angle=90, ticks=0, max_slope=40, active=True,
                   world="cadran"):
        """A hand turning about (cx, cy); `angle` in degrees clockwise from twelve o'clock (90: pointing right)."""
        return self.obj("clock_hand", [cx * T - 8, cy * T - 8, 16, 16], props={
            "length": length_tiles * T, "back": back_tiles * T, "speed": speed, "angle": angle, "ticks": ticks,
            "maxSlope": max_slope, "active": active, "world": world})

    def hour_clock(self, x, y, targets, hours="3-5", hour=2.0, start=12, mode="open", size_tiles=3, world="cadran"):
        """A clock whose `targets` open (mode « open ») or switch on (« active ») at `hours` only; `targets` may give
        each one its own hours: {"porte": "3-5", "laser": "6,9"} or « porte@3-5, laser »."""
        if isinstance(targets, dict):
            targets = ", ".join(k + ("@" + v if v else "") for k, v in targets.items())
        elif isinstance(targets, (list, tuple)):
            targets = ", ".join(targets)
        return self.obj("hour_clock", [x * T, y * T, size_tiles * T, size_tiles * T], props={
            "hour": hour, "start": start, "targets": targets, "hours": hours, "mode": mode, "world": world})

    def apply_seals(self):
        """Gates computed by the shortcut detector (CosmicPlatformer --seal-levels
        tools/levelgen/seals): solid columns from the top of the level that force the route
        past the checkpoints."""
        seal = os.path.join(os.path.dirname(os.path.abspath(__file__)), "seals", self.data["id"] + ".json")
        if not os.path.exists(seal):
            return
        with open(seal, encoding="utf-8") as f:
            gates = json.load(f)
        for i, g in enumerate(gates):
            self.obj("solid", list(g["rect"]), "terrain", {"material": g.get("material", "ruin_stone"), "seal": True},
                     oid="seal_%d" % (i + 1))

    def needs(self, oid, power):
        """Marks an object as asking for a power (power stations planning): a hazard only
        the shield crosses, a receptor out of the wave's reach..."""
        for o in self.data["objects"]:
            if o["id"] == oid:
                o.setdefault("props", {})["needsPower"] = power
                return oid
        raise KeyError(oid)

    def apply_power_slots(self):
        """Power slots (version 2.3): a campaign level carries at most MAX_POWERS powers. The
        start set comes from START_POWERS; the power stations (tablets + sign) computed by
        CosmicPlatformer --plan-stations tools/levelgen/stations are added on the route."""
        lid = self.data["id"]
        if lid not in START_POWERS:
            return
        self.data["startPowers"] = list(START_POWERS[lid])
        self.data["maxPowers"] = MAX_POWERS
        if lid in BOSS_RANGED:
            first = BOSS_RANGED[lid]
            for o in self.data["objects"]:
                if o["type"] == "enemy" and o.get("props", {}).get("boss"):
                    o["props"]["needsPower"] = "|".join([first] + [p for p in RANGED if p != first])
        plan = os.path.join(os.path.dirname(os.path.abspath(__file__)), "stations", lid + ".json")
        if not os.path.exists(plan):
            return
        with open(plan, encoding="utf-8") as f:
            stations = json.load(f).get("stations", [])
        for i, st in enumerate(stations):
            for j, t in enumerate(st["tablets"]):
                cx, cy = t["center"]
                self.obj("power_unlock", [round(cx) - 12, round(cy) - 12, 24, 24],
                         props={"power": t["power"], "message": "", "station": True}, oid="station_%d_%d" % (i + 1, j + 1))
            names = ", ".join(POWER_NAMES.get(p, p) for p in st["upcoming"] if p)
            sx, sy = st["sign"]
            if st.get("mid"):
                text = "Station de pouvoirs : il faut maintenant %s. Le pouvoir que vous laissez reste ici." % names
            else:
                text = ("Station de pouvoirs. Pour la suite : %s. Vous portez %d pouvoirs au plus : "
                        "celui que vous laissez reste ici." % (names, MAX_POWERS))
            self.obj("sign", [round(sx) - 12, round(sy) - 24, 24, 24], props={"text": text, "auto": True},
                     oid="station_sign_%d" % (i + 1))

    def apply_power_keys(self):
        """Keys of the powers (version 2.31) computed by CosmicPlatformer --plan-power-keys
        tools/levelgen/power_keys: each power of the level used with a key of its own gets its
        key and gamepad button, the same in every campaign level. Not part of the gameplay: the
        fingerprints leave `powerKeys` out (records, replays and ghosts stay valid)."""
        plan = os.path.join(os.path.dirname(os.path.abspath(__file__)), "power_keys", self.data["id"] + ".json")
        if not os.path.exists(plan):
            return
        with open(plan, encoding="utf-8") as f:
            keys = json.load(f).get("powerKeys", {})
        present = set(self.data.get("startPowers", []))
        present |= {o.get("props", {}).get("power", "dash") for o in self.data["objects"] if o["type"] == "power_unlock"}
        for e in self.data.get("events", []):
            for a in e.get("actions", []):
                if a.get("type") == "givePower":
                    present.add(a.get("params", {}).get("power", ""))
        keys = {p: k for p, k in sorted(keys.items()) if p in present}
        if keys:
            self.data["powerKeys"] = keys
        else:
            self.data.pop("powerKeys", None)

    def harden(self):
        """Campaign difficulty (version 2.1.3): one health orb out of two is removed (hearts
        and energy orbs stay)."""
        # 2.185: a secret room's reward (marked "_keep") is never removed
        orbs = [o for o in self.data["objects"] if o["type"] == "health_orb" and not o.pop("_keep", False)]
        drop = {id(o) for i, o in enumerate(orbs) if i % 2 == 1}
        self.data["objects"] = [o for o in self.data["objects"] if id(o) not in drop]

    def save(self, path):
        if self.data.get("metadata", {}).get("generator") not in ("tools/levelgen/challenge.py", "tools/levelgen/stellar_core.py",
                                                                  "tools/levelgen/drakonys.py",
                                                                  "tools/levelgen/aethra.py"):
            self.harden()
        self.apply_seals()
        self.apply_power_slots()
        self.apply_power_keys()
        meta = self.data.setdefault("metadata", {})
        if meta.get("revision", 0) < 6:
            meta["revision"] = 6  # 2.5: energy 150, new powers (simulation 6)
        # 2.17: ranking generation 8 (power energy costs by strength, a boss's creatures
        # vanish with it): a new revision of every campaign level, fresh rankings.
        meta["revision"] = max(8, meta.get("revision", 0) + 1) if meta.get("revision", 0) < 8 else meta["revision"]
        # 2.112: ranking generation 9 (simulation 22: each enemy draws from its own random stream, each zone
        # between two checkpoints waits for the players): a new revision of every campaign level, fresh rankings.
        meta["revision"] += 1
        if self.data["id"] in REVISED_2158:
            meta["revision"] += 1
        ids = [o["id"] for o in self.data["objects"]]
        assert len(ids) == len(set(ids)), "duplicate ids"
        with open(path, "w", encoding="utf-8") as f:
            json.dump(self.data, f, ensure_ascii=False, indent=1)
            f.write("\n")
        print("wrote %s: %d objects, %d events" % (path, len(self.data["objects"]), len(self.data["events"])))
