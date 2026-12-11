"""The arenas of the giga bosses of the campaign, each in its own shape (2.135, docs/CAMPAIGN_ARENAS.md).

Until 2.134 the seven giga bosses of the campaign (Singularis and the six of Les Confins) fought in the same
giant arena (stellar_core.Star.GIANT_*: 96 x 36 tiles under a flat roof). From 2.135 each arena keeps that
fight (its floor, its pits, its ledges, its debris, its curtains, its doors, its machinery: nothing the bosses
read moves) under a vault of its own, drawn from the plan validated with the arenas (Arenes-Campagne):

  Singularis  la coquille de l'étoile morte   a broken shell, the collapsed heart seen through its hole
  Pyrrhax     la gueule du dragon             the dragon's palate: fangs, a breach on a black sun
  Monolithe   la géode des runes              a geode: agate bands, a domed vault, hanging crystals
  Kraken      la coque retournée              the hull of a capsized galleon: keel, ribs, a breach
  Phénix      le nid de l'aube                a nest of woven branches open on a rising dawn
  Liche       la crypte des noms              three pointed vaults, a wall of niches with candles
  Titan       la halle aux dents de scie      a saw-tooth factory roof, a crane girder, furnaces

and its room of tablets in the same theme (ceiling, materials, scenery; the 15 tablets keep their places).

The plans are in tiles with the floor at 40, x from the left wall of the arena (0) to its right wall (97);
their vaults rise up to 14 tiles above the old roof (y 4), so these levels are 14 tiles taller (SHIFT):
everything is lowered by 14 tiles (floor 54, height 70) and the fight keeps its place relative to the floor.
The rooms of tablets are drawn in the level's own x (0..78), same y. The arena's combat zone stays the old
rectangle (the bosses' arena); its « viewAbove » lets the camera of the fight see the vault (display only).
"""
import copy
import math

from levelkit import PLANETS, T

SHIFT = 14             # tiles added above the old giant arena
FLOOR = 40 + SHIFT     # the floor of these levels
HEIGHT = 56 + SHIFT    # their height
TOP = -14              # the top of the level in plan coordinates


# ------------------------------------------------------------------ placing things from a plan
class Dresser:
    """Places scenery given in plan coordinates (x + ox, y + f - 40) in the builder's level."""

    def __init__(self, b, ox):
        self.L, self.ox, self.dy = b.L, ox, b.f - 40

    def decor(self, name, x, y, w, h, layer="bg_decor", flip=False, alpha=1.0, tint="#ffffff", sway=0.0, glow=True,
              speed=1.0):
        """The sprite `name` stretched to w x h tiles, its pivot (its foot, its top or its centre, as the atlas
        says) at (x, y)."""
        from levelkit import DECOR
        s = DECOR[name]
        px, py = s["pivot"][0] / s["rect"][2], s["pivot"][1] / s["rect"][3]
        rect = [(x + self.ox - px * w) * T, (y + self.dy - py * h) * T, w * T, h * T]
        props = {"sprite": name, "alpha": alpha, "tint": tint, "animSpeed": speed, "glow": glow, "sway": sway}
        return self.L.obj("decor", [round(v, 2) for v in rect], layer, props, flip=flip)

    def light(self, x, y, color, radius, flicker=0.1):
        return self.L.light(x + self.ox, y + self.dy, color, radius, flicker=flicker)

    def particles(self, effect, x0, y0, x1, y1, per_tile=0.004, chunk=24):
        """Emitters of `effect` over the box, in slices of `chunk` tiles (an emitter only emits near the camera:
        the slices keep the particles where the players look); `per_tile`: emissions per second per tile."""
        n = max(1, int(math.ceil((x1 - x0) / chunk)))
        w = (x1 - x0) / n
        for k in range(n):
            a, c = x0 + k * w, x0 + (k + 1) * w
            rate = round(max(0.3, per_tile * (c - a) * (y1 - y0)), 2)
            self.L.emitter(round(a + self.ox, 2), y0 + self.dy, round(c + self.ox, 2), y1 + self.dy, effect, rate)


def backdrop(d, planet, tints, fill_below=None, ambient=None, color=None):
    """The parallax planes of `planet` tinted (tints by file name), set for these taller levels: each plane
    keeps the place it had in the old arena (its offset follows the 14 tiles added above)."""
    layers = copy.deepcopy(PLANETS[planet]["background"])
    for layer in layers:
        name = layer["texture"].rsplit("/", 1)[-1]
        if name in tints:
            layer["tint"] = tints[name]
        if fill_below and "fillBelow" in layer:
            layer["fillBelow"] = fill_below
        fy = layer.get("factor", [0, 0])[1]
        if fy:
            off = layer.get("offset", [0, 0])
            layer["offset"] = [off[0], round(off[1] + SHIFT * T / 2 * fy, 2)]
    d["background"] = layers
    if ambient:
        d["ambientLight"] = ambient
    if color:
        d["backgroundColor"] = color


def vault(profile, base=4):
    """The roof of an arena from its profile (points of its underside from the right wall to the left one)."""
    return [(-6, TOP), (106, TOP), (106, base), (97, base)] + list(profile) + [(1, base), (-6, base)]


def ceiling(fn, step=1.0):
    """The roof of a room of tablets: its underside at 26 + fn(x) (the plan's room: floor 40, roof 26), sampled
    every `step` tiles, over the whole level."""
    pts = [(-2, TOP), (260, TOP)]
    k = int(260 / step)
    while k * step >= -2:
        x = k * step
        pts.append((x, 26 + fn(x)))
        k -= 1
    return pts


def ledges_of(ledges, perches=()):
    """The ledges of an arena in plan coordinates: (x0, x1, y) of each (not the perches of embers)."""
    out = []
    for h, ls in ledges.items():
        if h in perches:
            continue
        for (lx, lw) in ls:
            out.append((1 + lx, 1 + lx + lw, 40 - h))
    return out


# ------------------------------------------------------------------ Singularis: la coquille de l'étoile morte
SHELL = [(1, 4), (9, 2.5), (14, 3.5), (21, 1), (27, 2.2), (33, -1), (38, 0.4), (43, -7), (55, -7), (60, 0.4), (65, -1),
         (71, 2.2), (77, 1), (84, 3.5), (89, 2.5), (97, 4)]
SEAMS = [(9, 2.5), (21, 1), (33, -1), (43, -7), (55, -7), (65, -1), (77, 1), (89, 2.5)]


def singularis():
    def arena(z):
        z.decor("collapsed_heart", 49, -4, 31.4, 13.1)
        z.light(49, -4, "#ffe0a0", 240, 0.06)
        z.light(49, 1, "#ff7a3a", 300, 0.08)
        for (x, h) in ((12, 10), (86, 9), (49, 13)):
            z.decor("star_prominence", x, 40, 10.7, h + 1)
        for i, (x, y) in enumerate(SEAMS):
            z.decor("shell_seam", x, y, 1.6, 6, layer="terrain", flip=i >= 4)
        for x in (36, 62):
            z.light(x, 41, "#ffaa50", 150, 0.12)
        z.particles("star_motes", 2, -6, 96, 30)
        z.particles("embers_rising", 24, 30, 74, 44, per_tile=0.006)

    def room(z):
        for x in range(11, 78, 11):
            z.decor("shell_seam", x, 31, 1.2, 5)
        for x in (24, 57):
            z.light(x, 33, "#ff7a3a", 130, 0.1)
        z.particles("star_motes", 0, 26, 78, 40, per_tile=0.006)
        z.particles("embers_rising", 0, 30, 78, 42, per_tile=0.003)

    return {"roof": vault(reversed(SHELL)), "roof_m": "obsidian", "wall_m": "obsidian", "floor_m": "obsidian",
            "ceil_m": "obsidian", "extras": [], "ceiling": ceiling(lambda x: 1.2 if x % 11 < 1 else 0.0),
            "arena": arena, "room": room}


# ------------------------------------------------------------------ Pyrrhax: la gueule du dragon
def fang(x, y0, y1):
    return [(x - 1.3, y0), (x + 1.3, y0), (x + 0.2, y1), (x - 0.2, y1)]


def pyrrhax():
    prof = []
    for x in range(97, 0, -2):
        y = 4 - 6.5 * math.sin(math.pi * (x - 1) / 96) ** 0.8
        prof.append((x, -12.5 if 46 <= x <= 52 else y))

    def arena(z):
        z.decor("black_sun", 49, -9, 20.7, 20.7)
        z.light(49, -5, "#ff5ad2", 220, 0.12)
        for (x, w, h) in ((4, 9, 14), (18, 5, 20), (80, 6, 19), (92, 8, 13)):
            z.decor("obsidian_needle", x, 40, w, h, alpha=0.9, tint="#c8a0d0")
        for x in (36, 62):
            z.light(x, 41, "#ff5ad2", 150, 0.14)
        z.particles("embers_rose", 2, 4, 96, 40)
        z.particles("embers_rising", 24, 30, 74, 44, per_tile=0.006)
        z.particles("ash_fall", 2, -8, 96, 4, per_tile=0.003)

    def room(z):
        for x in (7, 18, 29, 40, 51, 62, 73):
            z.decor("obsidian_needle", x, 40, 2.8, 12.6, alpha=0.9, tint="#c8a0d0")
        for x in (16, 30, 44, 58, 72):
            z.light(x, 27.5, "#ff7a2a", 100, 0.14)
        z.particles("embers_rose", 0, 26, 78, 40, per_tile=0.005)
        z.particles("ash_fall", 0, 22, 78, 30, per_tile=0.002)

    def ceil(x):
        return -(1.6 if math.floor(x / 1.5) % 3 == 0 else 0.2) - (0.8 if x % 7 < 1 else 0.0)

    return {"roof": vault(prof), "roof_m": "obsidian", "wall_m": "obsidian", "floor_m": "obsidian", "ceil_m": "obsidian",
            "extras": [(fang(x, a, c), "obsidian", False) for (x, a, c) in
                       ((6, 3, 10), (11, 2, 8.5), (87, 2, 8.5), (92, 3, 10), (30, -1.5, 4), (68, -1.5, 4))],
            "ceiling": ceiling(ceil, 1.5), "arena": arena, "room": room}


# ------------------------------------------------------------------ Monolithe: la géode des runes
def mono_ry(x):
    return 4 - 11 * max(0.0, math.sin(math.pi * (x - 1) / 96)) ** 0.7


MONO_CRYSTALS = [(9, 3, 2.2, 0.3), (12, 4.5, 2.6, -0.2), (22, 3.2, 2, 0.4), (33, 4.6, 2.8, 0), (37, 3, 1.8, 0.5),
                 (61, 3.4, 2, -0.4), (65, 4.8, 2.8, 0), (76, 3.2, 2, -0.3), (86, 4.4, 2.6, 0.2), (89, 3, 2.2, -0.3)]
MONO_MENHIRS = [(25, 9), (41, 12), (57, 12), (73, 9)]


def monolithe():
    prof = []
    x = 97.0
    while x >= 1:
        prof.append((x, mono_ry(x)))
        x -= 1.5

    def crystal(x, ln, w, lean):
        y = mono_ry(x)
        return [(x - w / 2, y - 1.2), (x + w / 2, y - 1.2), (x + lean + 0.15, y + ln), (x + lean - 0.15, y + ln)]

    def arena(z):
        z.decor("geode_bands", 49, 44, 96, 48)
        for (x, h) in MONO_MENHIRS:
            z.decor("rune_menhir", x, 40, 4.4, h + 1.2)
        for i in range(18):
            a = math.pi + (i + 0.5) * math.pi / 18
            z.decor("rune_glyph", round(49 + math.cos(a) * 30, 2), round(30 + math.sin(a) * 22, 2), 1.6, 1.6)
        for (x, ln, w, lean) in MONO_CRYSTALS:
            z.light(round(x + lean, 2), round(mono_ry(x) + ln - 0.6, 2), "#9ae0ff", 60, 0.25)
        z.particles("geode_dust", 2, -6, 96, 40)

    def room(z):
        for x in range(9, 78, 9):
            z.decor("geode_crystal", x, 26, 1.6, 2.4, layer="terrain")
        for x in (6, 24, 42, 60, 72):
            z.decor("rune_menhir", x, 40, 2.8, 9.6)
        for x in (12, 30, 48, 66):
            z.light(x, 28, "#5ac8ff", 100, 0.1)
        z.particles("geode_dust", 0, 24, 78, 40, per_tile=0.005)

    return {"roof": vault(prof), "roof_m": "nebula_rock", "wall_m": "nebula_rock", "floor_m": "nebula_rock",
            "ceil_m": "nebula_rock", "extras": [(crystal(*c), "crystal", False) for c in MONO_CRYSTALS],
            "ceiling": ceiling(lambda x: 1.6 + (x % 2) if x % 9 < 1.5 else 0.0), "arena": arena, "room": room}


# ------------------------------------------------------------------ Kraken: la coque retournée
KX = 56


def kraken_ry(x):
    return 4 - 8.6 * ((x - 1) / (KX - 1) if x < KX else (97 - x) / (97 - KX)) ** 0.6


KRAKEN_RIBS = [12, 24, 36, 47, 78, 88]
KRAKEN_HOLES = [8, 19, 30, 41, 74, 84, 92]


def kraken():
    prof = []
    for x in range(97, 0, -1):
        if x == 67:
            prof += [(67, kraken_ry(67)), (67, -13.9), (62, -13.9)]
        elif 62 < x < 67:
            continue
        prof.append((x, kraken_ry(x)))

    def rib(x):
        y, d = kraken_ry(x), 1 if x < KX else -1
        return [(x - 0.45, y - 0.6), (x + 0.45, y - 0.6), (x + 0.55 + d * 0.5, y + 2.2), (x + 0.2 + d * 1.1, y + 3.6),
                (x - 0.35 + d * 0.9, y + 3.4), (x - 0.4 + d * 0.2, y + 2)]

    def arena(z):
        # the wreck behind the fight: its ribs seen from below, its broken mast, rocks
        for i in range(9):
            x = 9 + i * 10
            top = kraken_ry(x - 3) + 0.2
            z.decor("wreck_rib", x - 3 + (1.5 if i < 4 else 2.5), round(top, 2), 3 if i < 4 else 5, round(13 + i % 3 - top, 2),
                    alpha=0.9, tint="#c0d8e0")
        z.decor("wreck_mast", 28, 40, 20, 32, alpha=0.9)
        for (x, w, h) in ((5, 8, 9), (94, 8, 12), (50, 10, 6)):
            z.decor("obsidian_needle", x, 40, w, h, alpha=0.85, tint="#3a6a80")
        # the light of the surface through the breach, and through the portholes
        z.decor("light_shaft", 66, -13, 16, 53, alpha=0.5, tint="#aaebff")
        z.light(65, -2, "#aaebff", 260, 0.06)
        for x in KRAKEN_HOLES:
            y = round(kraken_ry(x) - 1.2, 2)
            z.decor("light_shaft", x + 0.5, y, 4, round(40 - y, 2), alpha=0.22, tint="#a0e6ff")
            z.decor("porthole", x, y, 1.6, 1.6, layer="terrain")
        for (x, h) in ((3, 8), (7, 6), (42, 7), (45, 9), (53, 8), (56, 6), (91, 9), (95, 7)):
            z.decor("kelp", x, 40, 1.4, h, sway=4)
        for (x, y) in ((30, 14), (58, 10), (82, 16)):
            z.decor("jellyfish", x, y, 2.6, 3.9)
        z.particles("bubbles_rising", 2, 6, 96, 44, per_tile=0.005)
        z.particles("fireflies", 2, 6, 96, 40, per_tile=0.002)
        z.particles("geode_dust", 2, 4, 96, 40, per_tile=0.002)

    def room(z):
        for x in range(0, 78, 4):
            z.decor("plank_band", x + 2, 25, 4, 1, layer="terrain")
        for x in range(10, 78, 10):
            z.decor("porthole", x, 25.5, 1.2, 1.2, layer="terrain")
        for (x, h) in ((8, 6), (15, 7), (26, 6), (33, 8), (40, 7), (47, 7), (64, 7), (71, 7)):
            z.decor("kelp", x, 40, 1.4, h, sway=4)
        z.particles("bubbles_rising", 0, 26, 78, 42, per_tile=0.006)
        z.particles("fireflies", 0, 26, 78, 40, per_tile=0.002)

    return {"roof": vault(prof), "roof_m": "root", "wall_m": "ruin_stone", "floor_m": "ruin_stone",
            "ceil_m": "ancient_metal", "extras": [(rib(x), "root", False) for x in KRAKEN_RIBS],
            "ceiling": ceiling(lambda x: 0.0), "arena": arena, "room": room}


# ------------------------------------------------------------------ Phénix: le nid de l'aube
def phenix_ry(x):
    return 4 - 8 * max(0.0, math.sin(math.pi * (x - 1) / 96)) ** 0.55


def phenix():
    prof = []
    x = 97.0
    while x >= 1:
        prof.append((x, phenix_ry(x) + (0.7 if math.floor(x) % 3 == 0 else 0.0)))
        x -= 1.5

    def arena(z):
        z.decor("dawn_sun", 49, 17, 38, 38)
        z.light(49, 17, "#ffd27a", 320, 0.05)
        z.decor("nest_weave", 14.5, 41, 27, 31)
        z.decor("nest_weave", 83.5, 41, 27, 31, flip=True)
        z.decor("eggshell_half", 29, 40, 6.4, 4.2)
        z.decor("eggshell_half", 66, 40, 5.2, 3.4)
        x = 3.0
        while x < 96:
            y = phenix_ry(x) + 0.5
            left = x < 49
            z.decor("nest_twig", round(x + (1.25 if left else -1.25), 2), round(y - 0.6, 2), 2.5, 2.4, layer="terrain",
                    flip=not left)
            x += 4.5
        z.particles("golden_feathers", 2, -6, 96, 40, per_tile=0.003)
        z.particles("embers_rising", 2, 10, 96, 44)
        z.particles("ash_fall", 0, -6, 98, 10, per_tile=0.002)

    def room(z):
        for x in range(0, 78, 3):
            z.decor("nest_twig", x + 1.2, 26.2, 2.4, 1.4 + (x % 2), layer="terrain")
        for x in (24, 60):
            z.light(x, 32, "#ffd27a", 200, 0.08)
        z.particles("golden_feathers", 0, 24, 78, 40, per_tile=0.003)
        z.particles("embers_rising", 0, 26, 78, 42, per_tile=0.004)

    return {"roof": vault(prof), "roof_m": "root", "wall_m": "root", "floor_m": "basalt", "ceil_m": "root",
            "extras": [], "ceiling": ceiling(lambda x: 0.5 * math.sin(x * 1.3)), "arena": arena, "room": room}


# ------------------------------------------------------------------ Liche: la crypte des noms
def liche():
    prof = []
    for a, b in ((97, 65), (65, 33), (33, 1)):
        for i in range(17):
            u = i / 16
            prof.append((a + (b - a) * u, 6 - 9 * math.sin(u * math.pi) ** 0.65))

    def arena(z):
        for r in range(4):
            for x in range(4, 96, 6):
                if r == 0 and (x < 6 or x > 92):
                    continue
                z.decor("crypt_niche", x, 13 + r * 6 + (0 if x % 12 == 4 else 1), 2.2, 2.8)
        for (p0, p1) in ((7, 23), (75, 91)):
            x = p0 + 1.6
            while x < p1 - 1:
                z.decor("bones_ancient", round(x, 2), 44, 3, 1.5, tint="#d8d0c0")
                x += 3.4
            z.particles("soul_motes", p0, 30, p1, 44, per_tile=0.01)
        z.particles("abyss_motes", 2, 0, 96, 40, per_tile=0.002)

    def room(z):
        x = 2.0
        while x < 77:
            z.decor("crypt_niche", round(x, 2), 31, 1.6, 2.2)
            x += 4.5
        z.particles("soul_motes", 0, 26, 78, 40, per_tile=0.005)
        z.particles("abyss_motes", 0, 24, 78, 40, per_tile=0.002)

    return {"roof": vault(prof, base=6), "roof_m": "sanctum_stone", "wall_m": "sanctum_stone", "floor_m": "ruin_stone",
            "ceil_m": "sanctum_stone", "extras": [([(x - 1, 3), (x + 1, 3), (x + 1, 7), (x - 1, 7)], "sanctum_stone", False)
                                                  for x in (33, 65)],
            "ceiling": ceiling(lambda x: -1.6 * math.sin(((x % 13) / 13) * math.pi)), "arena": arena, "room": room}


# ------------------------------------------------------------------ Titan: la halle aux dents de scie
TEETH = [(1 + i * 12, -1.5 - 4.5 * math.sin(math.pi * (i + 0.5) / 8)) for i in range(8)]


def titan_roof_y(x):
    i = min(7, max(0, int((x - 1) // 12)))
    x0, top = TEETH[i]
    return top + (4 - top) * (x - x0) / 12


def titan(ledges):
    prof = []
    for i in range(7, -1, -1):
        x0, top = TEETH[i]
        prof += [(x0 + 12, 4), (x0 + 0.01, top), (x0, 4)]
    roof = [(-6, TOP), (106, TOP), (106, 4)] + prof + [(-6, 4)]

    def arena(z):
        for i, (x0, top) in enumerate(TEETH):
            if x0 < 2:
                continue
            z.decor("skylight", x0 - 0.35, round(top + 0.2, 2), 0.7, round(3.7 - top, 2), layer="terrain")
            z.decor("light_ray", x0 + 4.1, round(top + 0.5, 2), 10, round(39.5 - top, 2), alpha=0.45, tint="#ffc882")
        for x in range(18, 81, 12):
            top = titan_roof_y(x)
            z.decor("hanging_chain_long", x, round(top, 2), 0.8, round(3 - top, 2))
        x = 15.4
        while x < 83:
            z.decor("hazard_band", round(x + 1, 2), 3.5, 2, 0.5, layer="terrain")
            x += 2.2
        for (x, w) in ((3, 7), (7, 9), (83, 7), (87, 9)):
            z.decor("lattice_tower", x + (w - 0.5) / 2, 40, w - 0.5, 20, alpha=0.9)
        for (x0, x1, y) in ledges:
            x = x0
            while x + 2 <= x1:
                z.decor("catwalk_rail", x + 1, y, 2, 1.2)
                x += 2
        for (x, y) in ((30, 30), (49, 28), (68, 30)):
            z.decor("foundry_furnace", x, y, 7, 8)
        z.decor("foundry_gear", 14, 14, 12, 12, alpha=0.85, tint="#a08878")
        z.decor("foundry_gear", 85, 12, 10, 10, flip=True, alpha=0.85, tint="#a08878")
        z.decor("foundry_gear", 24, 7, 6, 6, flip=True, alpha=0.85, tint="#b09888", speed=1.6)
        for x in (40, 58):
            z.decor("hanging_chain_long", x, 4.1, 0.8, 10)
        z.decor("foundry_ladle", 49, 4.4, 8, 5)
        z.decor("molten_pour", 49, 9.2, 0.8, 21, alpha=0.75)
        z.particles("embers_rising", 2, 20, 96, 44)
        z.particles("ash_fall", 0, -4, 98, 8, per_tile=0.002)

    def room(z):
        for x in range(0, 78, 2):
            z.decor("hazard_band", x + 1, 26, 2, 0.4, layer="terrain")
        for x in range(6, 78, 2):
            z.decor("catwalk_deck", x + 1, 27, 2, 0.75)
        for x in (10, 24, 44, 58, 70):
            z.decor("hanging_chain", x, 26, 0.6, 3)
        z.decor("foundry_gear", 20, 31, 6, 6, alpha=0.85, tint="#a08878")
        z.decor("foundry_gear", 48, 31, 6, 6, flip=True, alpha=0.85, tint="#a08878")
        z.decor("foundry_gear", 66, 30, 4.8, 4.8, alpha=0.85, tint="#a08878", speed=1.4)
        z.L.emitter(55.5 + z.ox, 28.5 + z.dy, 56.5 + z.ox, 29.5 + z.dy, "steam_puff", 1.2)
        for x in (16, 40, 64):
            z.light(x, 30, "#ff9a3c", 110, 0.12)
        z.particles("embers_rising", 0, 26, 78, 42, per_tile=0.004)
        z.particles("ash_fall", 0, 24, 78, 32, per_tile=0.002)

    return {"roof": roof, "roof_m": "ancient_metal", "wall_m": "obsidian", "floor_m": "forge_metal",
            "ceil_m": "obsidian", "extras": [([(15, 3), (83, 3), (83, 4.1), (15, 4.1)], "forge_metal", True)],
            "ceiling": ceiling(lambda x: 0.0), "arena": arena, "room": room}
