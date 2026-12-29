#!/usr/bin/env python3
"""Builds data/levels/pyralis_01.json — "Les Forges Englouties", first level of Pyralis (2.185 redesign).

Seven zones and a hidden world. The ash threshold (a hollow wall at the start, lava steps, the first
updraft, the grapple), the cracked vats (Ground Pound tablet, three floors broken one under the other,
the forger's cache behind a hollow wall, a cracked slab over the conduit to the hidden world), the
chain bridge (grapple chain over the lava lake), the anvil hall (combat arena), the furnaces (pound,
bulwarks, the chimney whose top hides the Ancients' hammer on the furnace roof, a crumbling bridge),
Magmaroth's forge (boss) and the crucible ascent, whose last cliff hides a heart.
World 2, « Réserve du forgeron », is reached only through the conduit: a vault of shards and the star
ingot, and a portal back to the chain bridge.
Run from the repository root:  python3 tools/levelgen/pyralis_01.py
"""
import os

from levelkit import Level, ROOT, T
from pyralis_common import Pyra, FORGE_GLOW, LAVA_GLOW, EMBER_GLOW

W, H = 496, 86             # the main world (tiles)
LAVA = 78
BX, BW = W + 16, 60        # the hidden world: 16 tiles (256 px, LevelData::kWorldGap) after the main one
M = "forge_metal"
L = Level("pyralis_01", "Les Forges Englouties", W, H)
P = Pyra(L, LAVA, seed=1185)
R = P.rock
P.base(W, H,
       "Sous les cendres de Pyralis, les forges des Anciens sombrent lentement dans la lave. Apprenez la "
       "Frappe sismique, brisez les sols fissurés et faites taire le Marteau des Profondeurs.",
       difficulty=3,
       start_powers=["dash", "wave", "shield", "impulse", "teleport", "glide", "grapple"],
       limit=1080, ref=120, medals=(None, 235, 160, 120))
d = L.data
SECRET_GLOW = "#ffd98a"


def pool(x0, x1, y=64):
    """Lava between two rocks, at the height of the surroundings (the sea itself is far below)."""
    L.liquid(x0, x1, y, LAVA, "lava")


# =====================================================================================
# ZONE 1 — Le Seuil des Cendres (a hollow wall, lava steps, updraft, grapple)
# =====================================================================================
R(0, 8, 3)                                    # left cliff
L.solid(3, 50, 13, 54, "basalt")              # top of the hollow wall
L.fake_wall(3, 54, 13, 60, "basalt")          # the wall at the start is hollow
L.shards_line(5, 58, 10, 58, 4)
L.orb("health_orb", 7.5, 56.5)
L.light(8, 57, SECRET_GLOW, 55)
L.secret(3, 54, 13, 60, "Un passage secret derrière la roche !")
L.shards_line(14, 58, 15, 58, 2)              # the trail that vanishes into the rock
R(3, 60, 30)                                  # start terrace (top 60)
start = L.start(19, 60)
L.decor("basalt_column", 16, 60)
P.banner(21, 60)
P.brazier(25, 60)
L.sign(23, 60, "Pyralis, la forge en fusion. La lave est mortelle : restez sur la roche !")
# 2.186: rune blocks over the terrace: hit them from below (bricks break, the middle one gives shards)
L.hit_block(26, 57)
L.hit_block(27, 57, "shards", 3)
L.hit_block(28, 57)
L.sign(15.5, 60, "Certains murs de Pyralis sont creux : quand des éclats disparaissent dans la roche, suivez-les.")
L.emitter(3, 48, 30, 59, "embers_rising", 1.0)
pool(30, 34)
R(34, 58, 40)                                 # lava steps
pool(40, 44)
R(44, 56, 49)
L.shards_arc(30, 34, 57, 2, 3)
L.shards_arc(40, 44, 55, 2, 3)
L.enemy("ember_mite", 37, 58, patrol_tiles=2)
L.sign(46.5, 56, "Un courant ascendant ! Sautez au-dessus, puis maintenez Saut pour planer : la chaleur vous soulève.")
pool(49, 53)
R(53, 62, 58)                                 # vent rock in the lava
P.vent(53, 58, 36, 62)
L.decor("lava_vent", 52, 64)
L.shards_line(55.5, 58, 55.5, 40, 6)
pool(58, 63)
# plateau (top 48); 2.186: its left face is hollow under the top: an alcove with a portal, a ledge of its
# roof lets Nova jump back up through it (glide into the face from the vent, following the shards)
R(71, 48, 80)
R(63, 53, 71)
L.solid(63, 48, 66, 49, "basalt")
L.oneway(66, 71, 48, "basalt_ledge")
L.fake_wall(63, 49, 64, 53, "basalt")
L.shards_line(59.5, 51, 62.5, 51, 3)
L.light(67, 51, "#c9a0ff", 50)
L.secret(63, 49, 71, 53, "Un portail caché dans la roche !")
L.decor("basalt_column_broken", 65, 48)
L.enemy("ember_mite", 69, 48, patrol_tiles=3)
L.enemy("ember_mite", 74, 48, patrol_tiles=3, face_left=True)
L.orb("health_orb", 66, 46)
L.sign(77, 48, "Près d'un point d'ancrage, appuyez sur Interagir : le Grappin vous y projette.")
pool(80, 94, 58)
L.grapple(87, 43)                             # over the lava gap
L.shards_line(81, 46, 86, 44, 3)
L.shards_arc(88, 96, 44, 2, 4)
R(94, 50, 110)                                # quay (top 50)
L.checkpoint(99, 50, "Quai des cendres")
L.light(99, 45, FORGE_GLOW, 90)
L.enemy("forge_drone", 104, 44, patrol_tiles=4)

# =====================================================================================
# ZONE 2 — Les Cuves Fissurées (Ground Pound: three floors, the forger's cache, the conduit)
# =====================================================================================
L.solid(108, 30, 180, 36, M)                  # roof of the vats
P.chains(110, 178, 36, every=6, layer="bg_decor")
# floor A (top 50): the tablet, the first cracked slab, a dead end
L.solid(110, 50, 126, 54, M)
power_gp = L.power(116, 48.8, "ground_pound",
                   "En l'air, Bas + Attaque : plongeon sismique. Brise les sols fissurés et écrase les ennemis.")
L.light(116, 44, "#8ffff0", 110)
L.decor("forge_anvil", 112.5, 50)
L.sign(123.5, 50, "Frappe sismique : sautez, puis Bas + Attaque en l'air. Brisez ce sol fissuré !")
L.cracked_floor(126, 131, 50)
L.solid(131, 50, 140, 54, M)
L.solid(140, 36, 144, 54, M)                  # machinery wall: floor A goes no further
L.decor("gear_wreck", 137, 50)
L.light(128.5, 48, EMBER_GLOW, 50)
# the forger's cache (relic 1): under floor A, behind a hollow wall at the left end of floor B
L.fake_wall(110, 54, 118, 59, "basalt")
L.relic(112.5, 57, "Sceau du Forgeron")
L.shards_line(114.5, 57.5, 116.5, 57.5, 2)
L.light(113, 57, SECRET_GLOW, 50)
L.secret(110, 54, 118, 59, "La cache du forgeron, derrière la roche !")
L.shards_line(119, 57.5, 122, 57.5, 3)
# floor B (top 59): a pack of ember mites, the second cracked slab
L.solid(110, 59, 150, 61, M)
L.solid(110, 61, 144, LAVA + 3, "basalt")
L.sign(129, 59, "Une meute de Braisites : écrasez-les d'une Frappe sismique au milieu du groupe !")
for i, x in enumerate((134, 137, 140.5, 144)):
    L.enemy("ember_mite", x, 59, patrol_tiles=2, face_left=i % 2 == 1)
L.cracked_floor(150, 155, 59)
L.solid(155, 59, 160, 61, M)
L.solid(160, 36, 166, 61, M)                  # right wall of floors A and B
L.orb("health_orb", 146.5, 57)
L.light(152.5, 57, EMBER_GLOW, 50)
# floor C (top 67): the checkpoint, a bulwark, the conduit under a cracked slab, the chimney out
L.solid(144, 67, 168, 69, M)
L.checkpoint(157, 67, "Cuves fissurées")
L.light(157, 63, FORGE_GLOW, 80)
L.cracked_floor(168, 172, 67)                 # over the conduit to the hidden world
L.shards_line(169, 65, 171, 65, 3)
L.solid(172, 67, 198, 69, M)
L.solid(144, 69, 164, LAVA + 3, "basalt")
L.solid(178, 69, 198, LAVA + 3, "basalt")
L.solid(164, 73, 178, LAVA + 3, "basalt")     # the conduit chamber (rows 69-73)
L.solid(164, 71, 166, 73, "basalt")           # a step under the hole, to climb back up
L.secret(164, 69, 178, 73, "Un conduit vers la réserve du forgeron !")
L.light(171, 71, "#c9a0ff", 70)
L.sign(178.5, 67, "Un Rempart de forge pare de face : sautez par-dessus et frappez son dos d'une Frappe sismique.")
L.enemy("forge_bulwark", 186, 67, patrol_tiles=4, face_left=True)
L.decor("slag_pile", 182, 67)
L.sign(190, 67, "Planez dans le courant ascendant pour remonter vers la sortie.")
P.vent(192, 198, 40, 67)
L.shards_line(195, 62, 195, 44, 5)
P.scatter(111, 124, 59, 0.3, tall=False)
P.scatter(173, 190, 67, 0.3, tall=False, forge=True)

# =====================================================================================
# ZONE 3 — Le Pont des Chaînes (grapple chain over the lava lake; the hidden world's way back)
# =====================================================================================
R(198, 54, 205)                               # ground after the chimney (top 54)
L.oneway(205, 212, 54, "basalt_ledge")        # over the return portal's alcove (jump up through it)
L.solid(205, 58, 212, LAVA + 3, "basalt")
R(212, 54, 220)
P.scatter(212, 218, 54, 0.35)
L.light(208.5, 56, "#c9a0ff", 50)
L.checkpoint(215, 54, "Pont des chaînes")
L.light(215, 49, FORGE_GLOW, 90)
pool(220, 247, 62)
L.grapple(225, 49)
L.grapple(233.5, 47)
L.grapple(241.5, 48)
L.shards_line(225, 51, 241, 51, 5)
L.enemy("ash_wing", 236, 56, patrol_tiles=5)
P.lavafall(229.5, 20, 62, hazard=False, alpha=0.6)
# landing before the arena (top 52); 2.186: hollow, a pipe on it leads down into the room under it, whose
# floor of rune bricks breaks under a Ground Pound (shards in the pocket below)
R(247, 52, 264, 54)
R(247, 54, 249)
R(262, 54, 264)
R(249, 59, 252)
R(257, 59, 262)
R(252, 62, 257)
L.pipes(251, 50, 259, 57)
for x in range(252, 257):
    L.hit_block(x, 59)
L.hit_block(250, 56, "shards", 4)
L.shards_line(252.5, 61, 256.5, 61, 5)
L.sign(254.5, 59, "Les briques runiques cèdent sous une Frappe sismique : brisez-les par le dessus !")
L.light(255, 57, SECRET_GLOW, 70)
L.secret(249, 54, 262, 62, "Une salle sous le palier !")
L.checkpoint(256, 52, "Salle des enclumes")
L.light(256, 47, FORGE_GLOW, 90)
L.orb("health_orb", 249, 50)
P.glow_line(220, 247, 60, every=9)

# =====================================================================================
# ZONE 4 — La Salle des Enclumes (combat arena, three waves)
# =====================================================================================
L.solid(264, 52, 318, LAVA + 3, "basalt")
L.solid(262, 24, 320, 30, M)                  # ceiling
# 2.186: the attic over the arena's ceiling, reached only by the plateau's portal: a belt runs back toward
# the portal under a row of rune blocks
L.solid(266, 16, 314, 18, M)
L.solid(266, 18, 268, 24, M)
L.solid(312, 18, 314, 24, M)
L.portals(68, 53, 270.5, 24, color="cyan")
L.conveyor(274, 308, 24, -80)
for x, kind in ((278, "shards"), (281, "brick"), (282, "brick"), (285, "health"), (289, "shards"), (292, "brick"),
                (296, "shards"), (300, "brick"), (301, "brick")):
    L.hit_block(x, 21, kind, 4)
L.shards_line(304, 22.5, 309, 22.5, 4)
L.orb("energy_orb", 310, 22)
L.light(290, 20, SECRET_GLOW, 120)
L.secret(268, 18, 312, 24, "Le grenier des enclumes !")
L.solid(264, 30, 267, 44, M)
L.solid(315, 30, 318, 44, M)
arena_l = L.door(265, 44, 8, open_=True)
arena_r = L.door(316, 44, 8)
L.oneway(274, 281, 46, "chain_grate")
L.oneway(301, 308, 46, "chain_grate")
L.oneway(286, 296, 40, "chain_grate")
# 2.185: two waves of four (the TAS spent 32 s here, too long for the planet's first level), one flier in
# the second, one that dives at Nova (drones keep their distance: left alone, one drifted out of reach for 11 s)
w1 = [L.enemy("ember_mite", 276, 52, 3, dormant=True), L.enemy("ember_mite", 304, 52, 3, True, dormant=True),
      L.enemy("ember_mite", 286, 52, 3, dormant=True), L.enemy("magma_gloop", 296, 52, 4, True, dormant=True)]
w2 = [L.enemy("ash_wing", 278, 42, 4, dormant=True), L.enemy("magma_gloop", 304, 52, 4, True, dormant=True),
      L.enemy("lava_stalker", 284, 52, 5, dormant=True), L.enemy("forge_bulwark", 300, 52, 4, True, dormant=True)]
arena = L.combat(270, 30, 312, 52, doors=arena_l + "," + arena_r,
                 waves=";".join(",".join(w) for w in (w1, w2)))
L.event(arena, "cleared", [{"type": "hint", "params": {"text": "La salle des enclumes se tait. En avant !",
                                                       "duration": 3.5}}], delay=0.8)
L.decor("burnt_banner", 271, 30, rotation=180)
L.decor("burnt_banner", 311, 30, rotation=180, flip=True)
L.decor("forge_anvil", 290, 52)
L.decor("gear_wreck", 309, 52, alpha=0.9)
P.brazier(272, 52)
P.brazier(308, 52)
P.chains(270, 312, 30, every=7, layer="bg_decor")
L.light(291, 36, "#ff4d1e", 140, flicker=0.25)
L.orb("health_orb", 277.5, 44)
L.orb("health_orb", 304.5, 44)
L.orb("energy_orb", 291, 38)

# =====================================================================================
# ZONE 5 — Les Fourneaux (pound into the furnace, bulwarks, the chimney, a crumbling bridge;
#          the Ancients' hammer hidden on the furnace roof)
# =====================================================================================
L.solid(316, 38, 366, 42, M)                  # furnace roof (top 38), next to the chimney
L.solid(318, 30, 334, 32, M)                  # the hammer's niche at the roof's left end
L.fake_wall(318, 32, 330, 38, M)
L.relic(322, 35.5, "Marteau des Anciens")
L.light(323, 35, SECRET_GLOW, 55)
L.secret(318, 32, 330, 38, "Le marteau caché sur le toit du fourneau !")
L.shards_line(331, 36.5, 362, 36.5, 8)        # the roof's trail, into the hollow wall
L.solid(318, 52, 336, 56, M)                  # upper floor (top 52)
L.checkpoint(322, 52, "Fourneaux")
L.light(322, 47, FORGE_GLOW, 80)
L.cracked_floor(336, 341, 52)
L.solid(341, 52, 352, 56, M)
L.solid(352, 42, 356, 56, M)                  # the upper floor is a dead end
L.solid(318, 56, 326, LAVA + 3, "basalt")
L.solid(326, 62, 372, LAVA + 3, "basalt")     # furnace floor (top 62)
L.decor("forge_brazier", 330, 62)
L.enemy("ember_mite", 334, 62, patrol_tiles=2)
L.enemy("forge_bulwark", 346, 62, patrol_tiles=3, face_left=True)
L.enemy("forge_bulwark", 357, 62, patrol_tiles=2, face_left=True)
L.orb("health_orb", 352, 60)
L.light(345, 59, EMBER_GLOW, 70)
P.vent(366, 372, 30, 62)                      # the chimney (its top is level with the roof's niche)
L.decor("lava_vent", 369, 62)
L.shards_line(369, 58, 369, 34, 6)
R(372, 46, 384)                               # ledge after the chimney (top 46)
L.enemy("fire_wisp", 378, 40, patrol_tiles=3)
L.sign(382.5, 46, "Les ponts d'obsidienne s'effritent : ne traînez pas !")
pool(384, 399, 52)
L.crumble(385, 47, 3, delay=0.4, respawn=3)
L.crumble(390, 48, 3, delay=0.4, respawn=3)
L.crumble(395, 48, 3, delay=0.4, respawn=3)
L.shards_arc(384, 399, 45, 2, 6)
L.zipline(383, 42, 399.5, 46.5)               # 2.186: or the zip line over the bridges (jump into it)
R(399, 50, 412)                               # before the forge (top 50)
L.checkpoint(400, 50, "Forge du Marteau")       # at the terrace's start: room for the station (Wave) before the arena
L.light(400, 45, FORGE_GLOW, 90)
L.orb("health_orb", 411, 48)

# =====================================================================================
# ZONE 6 — La Forge du Marteau (Magmaroth)
# =====================================================================================
boss, boss_l, boss_r = P.boss_arena(
    412, 462, 52, 28, "magmaroth", 452, ledges=[(420, 427, 46), (447, 454, 46), (432, 442, 39)],
    name="Magmaroth", defeated_text="Le Marteau des Profondeurs s'est tu. La forge s'ouvre.",
    floor_mat="basalt", mat=M)
L.decor("forge_anvil", 437, 52, scale=1.5)
P.brazier(418, 52)
P.brazier(456, 52)
L.decor("burnt_banner", 424, 28, rotation=180)
L.decor("burnt_banner", 450, 28, rotation=180, flip=True)
P.chains(416, 460, 28, every=6, layer="bg_decor")
L.light(437, 36, LAVA_GLOW, 170, flicker=0.08)
L.orb("health_orb", 423.5, 44)
L.orb("health_orb", 450.5, 44)
L.event(boss, "bossStart", [{"type": "dialogue", "params": {
    "speaker": "Nova", "text": "Un colosse de basalte... Frappez-le après ses coups de marteau !", "duration": 3.5}}])

# =====================================================================================
# ZONE 7 — L'Ascension du Creuset (updrafts to the exit; a heart behind the last cliff)
# =====================================================================================
R(462, 52, 472)
L.checkpoint(466, 52, "Ascension du creuset")
L.light(466, 47, FORGE_GLOW, 90)
P.vent(472, 476, 32, 54)
R(472, 54, 476)
R(477, 38, 483)                               # ledge (top 38)
P.vent(483, 487, 22, 42)
R(483, 42, 487)
L.solid(487, 28, W, 30, "basalt")             # exit balcony (top 28)
L.solid(487, 36, W, LAVA + 3, "basalt")
L.solid(W - 2, 0, W, 28, "basalt")
L.solid(W - 1, 30, W, 36, "basalt")
exit_id = L.exit(491, 28)
L.light(491, 24, SECRET_GLOW, 140)
P.brazier(488.5, 28)
L.shards_line(474, 50, 474, 36, 4)
L.shards_line(485, 40, 485, 26, 4)
# the heart: the balcony's cliff is hollow (drift right while rising in the last updraft)
L.fake_wall(487, 30, W - 1, 36, "basalt")
L.heart(491.5, 34)
L.light(491.5, 33, "#ff8aa0", 55)
L.secret(487, 30, W - 1, 36, "Un cœur de cristal derrière la roche !")

# =====================================================================================
# WORLD 2 — La Réserve du Forgeron (hidden world: shards, the star ingot)
# =====================================================================================
L.liquid(BX, BX + BW, LAVA, H, "lava")
L.solid(BX, 0, BX + 2, LAVA + 3, "obsidian")
L.solid(BX + BW - 2, 0, BX + BW, LAVA + 3, "obsidian")
L.solid(BX + 2, 16, BX + BW - 2, 20, "obsidian")   # vault ceiling
R(BX + 2, 60, BX + 14)
portal_a, portal_b = L.portals(175, 73, BX + 6, 60)     # conduit -> vault
pool(BX + 14, BX + 19)
R(BX + 19, 58, BX + 25)
pool(BX + 25, BX + 29)
R(BX + 29, 64, BX + 34)                            # lot E: level with the pools beside it (it held them 2 tiles low)
P.vent(BX + 29, BX + 34, 28, 64)                   # to the ingot's shelf
pool(BX + 34, BX + 38)
R(BX + 38, 58, BX + 44)
pool(BX + 44, BX + 48)
R(BX + 48, 60, BX + BW - 2)
L.solid(BX + 36, 33, BX + 47, 35, "obsidian")      # shelf (top 33)
L.relic(BX + 43, 31, "Lingot d'étoile")
L.light(BX + 43, 30, SECRET_GLOW, 70)
L.shards_line(BX + 37, 31.5, BX + 41, 31.5, 4)
for gx in (14, 25, 34, 44):
    L.shards_arc(BX + gx, BX + gx + (5 if gx == 14 else 4), 56, 3, 4)
L.shards_line(BX + 31.5, 62, BX + 31.5, 32, 7)
L.shards_line(BX + 4, 25, BX + 54, 25, 12)
L.orb("health_orb", BX + 21, 56)
L.orb("energy_orb", BX + 41, 56)
portal_c, portal_d = L.portals(BX + 54, 60, 208.5, 58)    # vault -> chain bridge
L.secret(BX + 2, 20, BX + BW - 2, 60, "La réserve secrète du forgeron !")
for lx in (8, 22, 36, 50):
    L.light(BX + lx, 40, "#ffcf7a", 120, flicker=0.15)
L.emitter(BX + 2, 20, BX + BW - 2, 60, "embers_rising", 1.5)
d["bounds"] = [0, 0, (BX + BW) * T, H * T]
d["worlds"] = [{"id": "w1", "name": "Les Forges", "x": 0, "w": W * T},
               {"id": "w2", "name": "Réserve du forgeron", "x": BX * T, "w": BW * T}]

# =====================================================================================
# Ambience and events
# =====================================================================================
P.glow_line(0, W, LAVA - 2, every=26)
P.autodecorate(density=0.32, fg_every=1)
for x in range(14, W, 41):
    L.decor("obsidian_spire", x + P.rng.random() * 10, 20 + P.rng.random() * 6, "bg_decor", alpha=0.35,
            tint="#ff9a7a", scale=1.5)
L.event("level", "levelStart", [{"type": "hint", "params": {
    "text": "Traversez les forges englouties jusqu'au creuset.", "duration": 4}}])
L.event("ground_pound", "unlocked", [{"type": "hint", "params": {
    "text": "Plus la chute est longue, plus la Frappe sismique est puissante.", "duration": 4}}], delay=6)
L.event("level", "time", [{"type": "hint", "params": {"text": "Plus que 5 minutes !", "duration": 3}}],
        params={"seconds": 780})
P.intro("PYRALIS", "Les Forges Englouties",
        "Les forges des Anciens sombrent dans la lave... mais leurs marteaux battent encore.",
        "Quelle chaleur ! Le signal vient du fond des forges. Restons loin de la lave.",
        cut=(150, 44), pan=(290, 40), low=(360, 58))
P.outro("CREUSET ATTEINT", "Pyralis — Les Forges Englouties")
d["metadata"] = {"generator": "tools/levelgen/pyralis_01.py", "revision": 6}

L.save(os.path.join(ROOT, "data/levels/pyralis_01.json"))
