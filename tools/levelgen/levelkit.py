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
for _atlas in ("sylvanox", "pyralis", "glacior"):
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
    "sylvanox_01": [],
    "sylvanox_02": ["teleport", "wave", "dash", "impulse"],
    "sylvanox_03": ["wave", "dash", "glide", "teleport"],
    "sylvanox_04": ["dash", "wave", "grapple", "shield"],
    "glacior_01": ["ground_pound", "glide", "grapple", "dash"],
    "glacior_02": ["triple_jump", "grapple", "teleport", "dash"],
    "glacior_03": ["triple_jump", "grapple", "ground_pound", "glide"],
    "glacior_04": ["glide", "triple_jump", "dash", "shield"],
    "pyralis_01": ["glide", "grapple", "dash", "shield"],
    "pyralis_02": ["ground_pound", "wave", "glide", "grapple"],
    "pyralis_03": ["grapple", "shield", "glide", "teleport"],
    "pyralis_04": ["glide", "ground_pound", "charge_shot", "dash"],
    "noyau_01": ["dash", "wave", "shield", "charge_shot"],
    "noyau_02": ["dash", "wave", "shield", "grapple"],
    "noyau_03": ["dash", "grapple", "glide", "charge_shot"],  # 2.33: the rooms of the dying star
    "confins_01": ["dash", "grapple", "glide", "charge_shot"],  # 2.48: the rooms of the scorched crust
    "confins_02": ["dash", "grapple", "glide", "charge_shot"],  # 2.49: the granite galleries
    "confins_03": ["dash", "grapple", "glide", "charge_shot"],  # 2.53: the abyssal trench
    "confins_04": ["dash", "grapple", "glide", "charge_shot"],  # 2.56: the nest of ashes
    "confins_05": ["dash", "grapple", "glide", "charge_shot"],  # 2.57: the crypt of names
    "confins_06": ["dash", "grapple", "glide", "charge_shot"],  # 2.58: the drowned foundry
    # Aethra (2.19): three powers, the fourth slot for the new power whose tablet waits at the
    # start of the level.
    "aethra_01": ["dash", "wave", "grapple"],
    "aethra_02": ["glide", "dash", "triple_jump"],
    "aethra_03": ["glide", "dash", "charge_shot"],
    "aethra_04": ["dash", "grapple", "glide"],
}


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

    def enemy(self, kind, x, y_ground, patrol_tiles=6, face_left=False, dormant=False, boss=False):
        """(x, y_ground) in tiles = feet of the enemy (flying ones hover from there)."""
        w, h = enemy_size(kind)
        return self.obj("enemy", [x * T - w / 2, y_ground * T - h, w, h],
                        props={"enemy": kind, "faceLeft": face_left, "patrol": patrol_tiles * T,
                               "dormant": dormant, "boss": boss})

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
        orbs = [o for o in self.data["objects"] if o["type"] == "health_orb"]
        drop = {id(o) for i, o in enumerate(orbs) if i % 2 == 1}
        self.data["objects"] = [o for o in self.data["objects"] if id(o) not in drop]

    def save(self, path):
        if self.data.get("metadata", {}).get("generator") not in ("tools/levelgen/challenge.py", "tools/levelgen/stellar_core.py",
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
        ids = [o["id"] for o in self.data["objects"]]
        assert len(ids) == len(set(ids)), "duplicate ids"
        with open(path, "w", encoding="utf-8") as f:
            json.dump(self.data, f, ensure_ascii=False, indent=1)
            f.write("\n")
        print("wrote %s: %d objects, %d events" % (path, len(self.data["objects"]), len(self.data["events"])))
