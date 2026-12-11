"""Titan 19 (docs/RAIDS.md §13ter): the lair's armory (« Vestiaire de l'antre », zone 9) of each part of Asterion,
dressed in its arena's theme after the validated mockup.

raid_armory.py builds the room and everything it does (the tablets up on their ledges, the « Prêts » plate that
wants every player present, its door, the way back: docs/RAIDS.md §20); raid_asterion.write_json hands each
armory_lair.json of Asterion here before writing it. Only its look changes, never a place one stands on or
touches: its planet and sky, the materials of its floor and walls, its vault (the arena's: arches of the skull,
icicles of the crevasse, crenels of the bridgehead… all over row 8, far over the labels of the tablets), a wall
behind the passage, its decor (sprites of the game's atlases, behind the players), its lights and particles. 2.140: the
mockup's own props (fangs, spines and orbits of the skull, aurora, lava veins, standing ribs and the heart, arches of
flesh and drops of acid, lockers, banners, star trails) drawn by the atlas asterion_decor (decor_asterion.py), each
stretched to the mockup's size (`props`), behind the players like the rest (the tall ones between the tablets, the
others over row 14, above their labels).

Never run alone: python3 tools/levelgen/raid_armory.py regenerates the armories.
"""

import math

import raid_arena_shapes as R
from levelkit import Level, T

FLOOR, HEIGHT = 24, 30  # raid_armory.F, raid_armory.H


def vaults(x0, x1, n, y, rise, top):
    """A ceiling of arches between x0 and x1 (their feet at y, their apex at y - rise), as the mockup's vaults()."""
    pts = [(x0, top), (x1, top), (x1, y)]
    w = (x1 - x0) / float(n)
    for i in range(n - 1, -1, -1):
        for j in range(8, -1, -1):
            u = j / 8.0
            pts.append((x0 + w * i + w * u, y - rise * math.sin(u * math.pi)))
    pts.append((x0, y))
    return pts


def jag(x0, x1, y, top, amp, step):
    """A jagged ceiling (icicles, rock teeth), as the mockup's jag()."""
    pts = [(x0, top), (x1, top), (x1, y)]
    x, i = x1, 0
    while x >= x0:
        pts.append((x, y + (amp * (0.6 + 0.4 * abs(math.sin(x * 1.7))) if i % 2 else 0)))
        i += 1
        x -= step / 2.0
    pts.append((x0, y))
    return pts


def wave(x0, x1, y, top, amp, per):
    """A soft ceiling (flesh, roots), as the mockup's wave()."""
    pts = [(x0, top), (x1, top)]
    x = x1
    while x >= x0:
        pts.append((x, y + amp * math.sin(x / per * 2 * math.pi)))
        x -= 0.8
    return pts


def crenels(x0, x1, y, top):
    """The bridgehead's crenellated lintel (the mockup's jambe_droite)."""
    pts = [(x0, top), (x1, top), (x1, y)]
    x = x1
    while x >= x0:
        pts.append((x, y))
        pts.append((x - 0.01, y + 1.2 if (int(x // 2) % 2) else y))
        x -= 2
    pts.append((x0, y))
    return pts


W = 136
# Per part: the mockup's planet, sky, tint, floor and walls, its vault, its colour, its decor (sprite, x, y, scale, alpha,
# tint), what hangs from its vault (sprite, x, scale, tint), its particles (effect, rate) and (2.140) its props: (sprite,
# x, y, w, h, options of raid_arena_shapes.stretched) in tiles, y "vault" = hanging from the vault over x, h "vault" =
# standing from the floor up to it, h "floor" = hanging down to the floor. The columns between the tablets: x = 3.5 + 5k
# (their ledges from x = 15 + 5k, two tiles wide).
GAPS = [13.5 + 15 * k for k in range(8)]  # 13.5, 28.5 … 118.5


def trail(x0, y0, x1, y1, f=0.9):
    """A star drawn toward (x1, y1) from (x0, y0) (the coeur's): its centre, its length and its turn."""
    return ("asterion_traine", (x0 + x1) / 2.0, (y0 + y1) / 2.0, math.hypot(x1 - x0, y1 - y0) * f, 0.9,
            dict(alpha=0.7, rotation=math.degrees(math.atan2(y1 - y0, x1 - x0))))


SPECS = {
    "crane": dict(planet="pyralis", sky=("#1a0b24", "#07030c"), tint="#46145a", alpha=0.40, floor="obsidian", wall="sanctum_stone",
                  ceil=vaults(0, W + 4, 14, 6.5, 3, -8), col="#ff4fa0",
                  decor=[("bones_ancient", x, FLOOR, 1.6, 0.55, "#e8dcc8") for x in range(13, W - 20, 20)]
                  + [("statue_head", x, FLOOR, 1.4, 0.5, "#c9a6ff") for x in (33, 73, 113)],
                  hang=[("asterion_crocs", x, 1.6, "#ffffff") for x in range(10, W, 10)],  # fangs at the arches' feet
                  fx=[("embers_rising", 1.5), ("abyss_motes", 1.2)],
                  props=[("asterion_colonne", x, FLOOR, 1.75, "vault", dict(alpha=0.7)) for x in (48.5, 68.5, 88.5)]
                  + [("asterion_orbite", x, 12, 6, 4.6, dict(alpha=0.9)) for x in (56, 96)]),
    "bras_gauche": dict(planet="glacior", sky=("#0b1e3a", "#050b18"), tint="#1e508c", alpha=0.22, floor="snow_rock", wall="glacier_ice",
                        ceil=jag(0, W + 4, 5.2, -8, 2.2, 2.4), col="#7ad8ff",
                        decor=[("ice_crystal_big", x, FLOOR, 1.5, 0.55, "#bfe6ff") for x in range(18, W - 20, 26)]
                        + [("frozen_statue", x, FLOOR, 1.2, 0.45, "#ffffff") for x in (44, 96)],
                        hang=[("icicles_long", x, 1.0, "#ffffff") for x in range(8, W, 12)],
                        fx=[("snowfall", 2.0), ("aurora_motes", 1.0)],
                        props=[("asterion_aurore", x, 10.6 + 0.4 * (-1) ** k, 32, 8.5, dict(alpha=0.55, flip=k % 2 == 1))
                               for k, x in enumerate((22, 50, 78, 106))]),
    "bras_droit": dict(planet="pyralis", sky=("#2a0a06", "#0a0302"), tint="#781e00", alpha=0.26, floor="basalt", wall="obsidian",
                       ceil=jag(0, W + 4, 5, -8, 1.6, 3.2), col="#ff7a2a",
                       decor=[("obsidian_spire", x, FLOOR, 1.5, 0.5, "#ffffff") for x in range(35, W - 20, 26)],
                       hang=[("asterion_coulee", x, 1.0, "#ffffff") for x in (38.5, 58.5, 78.5, 103.5)],  # lava veins
                       fx=[("embers_rising", 2.0), ("ash_fall", 1.0)]),
    "torse": dict(planet="noyau", sky=("#2a0612", "#0c0206"), tint="#780a28", alpha=0.38, floor="ancient_metal", wall="root",
                  ceil=wave(0, W + 4, 5.4, -8, 0.8, 9), col="#ff4a6a",
                  decor=[("asterion_cote_debout", x, FLOOR, 1.0, 0.6, "#d9c9b0") for x in GAPS],  # ribs standing
                  hang=[("hanging_vine_long", x, 1.2, "#ff8aa0") for x in range(16, W, 14)],
                  fx=[("spores", 1.5)],
                  props=[("asterion_coeur", 76, 10, 8, 7.3, dict(alpha=0.85)),
                         ("asterion_veine", 72.5, 8.5, 1.2, 12, dict(alpha=0.8, rotation=72)),
                         ("asterion_veine", 79.5, 10, 1.2, 14, dict(alpha=0.8, rotation=-84, flip=True))]),
    "abdomen": dict(planet="sylvanox", sky=("#0b2210", "#030a05"), tint="#285a1e", alpha=0.34, floor="ruin_stone", wall="root",
                    ceil=wave(0, W + 4, 5.8, -8, 1.3, 6.5), col="#9dff6a",
                    decor=[("asterion_arche_chair", x, FLOOR, sc, 0.55, "#ffffff") for x, sc in ((40, 2.0), (72, 2.4), (104, 2.0))]
                    + [("mushroom_tall", x, FLOOR, 1.2, 0.55, "#ffffff") for x in (36, 84)],
                    hang=[("hanging_vine_short", x, 1.2, "#c8ff8a") for x in range(7, W, 11)],
                    fx=[("acid_bubbles", 1.2), ("spores", 1.0)],
                    props=[("asterion_goutte", x, "vault", 1.4, "floor", dict(alpha=0.9)) for x in (38.5, 63.5, 88.5, 108.5)]),
    "jambe_gauche": dict(planet="aethra", sky=("#0b1430", "#04070f"), tint="#283c8c", alpha=0.30, floor="ancient_metal", wall="frost_metal",
                         ceil=R.box(-2, -6, W + 6, 11.4), col="#6ab0ff",
                         decor=[("asterion_casier", x, 21, 2.0, 0.6, "#ffffff") for x in range(14, W - 16, 12)]  # lockers
                         + [("aurora_lamp", x, FLOOR, 1.0, 0.8, "#ffffff") for x in range(20, W - 20, 24)],
                         hang=[("hanging_chain", x, 1.0, "#bfd6ff") for x in range(8, W, 16)],
                         fx=[("aurora_motes", 1.4)]),
    "jambe_droite": dict(planet="pyralis", sky=("#24100a", "#080302"), tint="#501e0a", alpha=0.30, floor="obsidian", wall="forge_metal",
                         ceil=crenels(0, W + 4, 5, -8), col="#ffb14a",
                         decor=[("forge_brazier", x, FLOOR, 1.0, 0.85, "#ffffff") for x in (28, 58, 94)],
                         hang=[("hanging_chain_long", x, 1.0, "#ffffff") for x in range(16, W, 26)],
                         fx=[("embers_rising", 1.8)],
                         props=[("asterion_banniere", x, "vault", 3, 7, dict(alpha=0.95)) for x in (38.5, 63.5, 88.5)]),
    "coeur": dict(planet="noyau", sky=("#160620", "#050109"), tint="#5a1450", alpha=0.32, floor="nebula_rock", wall="crystal",
                  ceil=jag(0, W + 4, 5, -8, 1.8, 4.2), col="#ff7ad2",
                  decor=[("crystal_big", x, FLOOR, 1.4, 0.55, "#c8a6ff") for x in range(15, W - 16, 18)],
                  hang=[("icicles", x, 1.2, "#ff9ae0") for x in range(12, W, 16)],
                  fx=[("aurora_motes", 2.0), ("rune_glow", 0.8)],
                  props=[trail(x, y, 120, 14) for x, y in ((72, 6.5), (82, 8.5), (92, 10.5))]),
}


class _Room(Level):
    """raid_armory's level, as a levelkit.Level to add to (its objects kept, new ids after theirs)."""

    def __init__(self, d):
        self.data = d
        ids = [int(o["id"][1:]) for o in d["objects"] if o["id"][:1] == "o" and o["id"][1:].isdigit()]
        self._next = max(ids + [0]) + 1
        self._ev = 1
        self.crumble_style = "ruins"


def dress(part, d):
    """Dresses the lair's armory of `part` (a dict, raid_armory.build's) in its arena's theme. Nothing one stands on,
    touches or walks through moves: the floor stays at its row, the tablets, their ledges, the plate, the door and the
    passages stay where they are; the vault stays over row 8."""
    sp = SPECS.get(part)
    if sp is None:
        return d
    L = _Room(d)
    keep_bg = (d.get("music"), d.get("bossMusic"), d.get("ambience"))
    L.planet(sp["planet"])
    d["music"], d["bossMusic"], d["ambience"] = keep_bg
    R.tint_background(L, sp["sky"], sp["tint"], sp["alpha"])
    # The room: raid_armory's three solids (floor, left wall, ceiling) drawn again in the theme.
    solids = [o for o in d["objects"] if o["type"] == "solid"]
    assert len(solids) == 3 and solids[0]["rect"][1] == FLOOR * T, part
    d["objects"] = [o for o in d["objects"] if o["type"] != "solid"]
    b = R.Board(L, W, HEIGHT, 0, FLOOR, 1, 1)
    b.poly(sp["ceil"], sp["wall"])
    b.rect(0, 0, 2, FLOOR, sp["wall"])
    b.rect(W - 2, 0, W, FLOOR, sp["wall"])  # behind the passage, as in the mockup
    b.rect(0, FLOOR, W, HEIGHT, sp["floor"])
    low = max(y for y in range(FLOOR) for x in range(W) if b.solid_at(x, y) and 2 <= x < W - 2)
    assert low <= 8, (part, low)  # the vault far over the labels of the tablets (upper ones at row 17)
    b.build()
    for name, x, y, scale, alpha, tint in sp["decor"]:
        L.decor(name, x, y, scale=scale, alpha=alpha, tint=tint)
    for name, x, scale, tint in sp["hang"]:  # from the underside of the vault over x
        L.decor(name, x, b.ceiling(int(x), FLOOR - 1), scale=scale, alpha=0.85, tint=tint)
    for x in range(10, W - 8, 18):
        L.light(x, 9, sp["col"], 120, flicker=0.25)
    for effect, rate in sp["fx"]:
        L.emitter(4, 8, W - 4, FLOOR, effect, rate)
    for name, x, y, w, h, opts in sp.get("props", ()):  # 2.140: the mockup's props (atlas asterion_decor)
        vault = b.ceiling(int(x), FLOOR - 1)
        if y == "vault":
            y = vault - 0.4
        if h == "vault":
            h = FLOOR - vault + 0.4
        elif h == "floor":
            h = FLOOR - 0.5 - y
        R.stretched(L, name, x, y, w, h, **opts)
    ids = [o["id"] for o in d["objects"]]
    assert len(ids) == len(set(ids)), part
    return d
