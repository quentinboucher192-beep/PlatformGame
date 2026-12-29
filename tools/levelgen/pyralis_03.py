#!/usr/bin/env python3
"""Builds data/levels/pyralis_03.json — "La Fonderie Primordiale", last level of Pyralis (2.185 redesign).

No new power: the hardest Pyralis platforming, combining every ability, in a new order. The foundry
gates (belt, crucible, laser gantry; a hollow niche above the start keeps the miniature crucible), the
mechanical heart straight away (plasma curtains and phase barrier over the burning alcove's heart, the
burning chimneys whose top hides the primordial cog in a hollow wall, the hanging crucible, the press,
its conduit and its raft), the crucible hall (combat arena), the casting chain under its lasers
(a hollow wall at the left end of its housing's roof hides a portal; a lever on a timer opens the
grate), the vertical forge, the furnace hall (Forgeron Primordial) and the exit cliff with
the hidden second heart.
World 2, « L'Atelier oublié », is reached only through the housing's roof: a belt, two anchors over the
lava, the forger's ingot, and a portal back to the end of the chain.
Run from the repository root:  python3 tools/levelgen/pyralis_03.py
"""
import os

from levelkit import Level, ROOT, T
from pyralis_common import Pyra, FORGE_GLOW, LAVA_GLOW, EMBER_GLOW

W, H = 602, 84
LAVA = 76
BX, BW = W + 16, 56        # the hidden world, 16 tiles (LevelData::kWorldGap) after the main one
L = Level("pyralis_03", "La Fonderie Primordiale", W, H)
P = Pyra(L, LAVA, seed=3185)
R = P.rock
M = "forge_metal"
P.base(W, H,
       "Au cœur de Pyralis, la fonderie primordiale forge encore des machines sans maître. Réunissez tous vos "
       "pouvoirs pour atteindre le fourneau et éteindre le Forgeron Primordial.",
       difficulty=4,
       start_powers=["dash", "wave", "shield", "impulse", "teleport", "glide", "grapple", "ground_pound",
                     "charge_shot"],
       limit=1200, ref=155, medals=(None, 310, 215, 155))
d = L.data
SECRET_GLOW = "#ffd98a"

# =====================================================================================
# ZONE 1 — Les Portes de la Fonderie (belt, crucible, laser gantry; the hollow niche above the start)
# =====================================================================================
R(0, 8, 3)
R(3, 56, 25, mat=M)                               # gantry (top 56)
start = L.start(9, 56)
P.brazier(5, 56)
P.banner(12, 56)
L.decor("gear_wreck", 18, 56)
L.sign(15, 56, "La fonderie primordiale... Chaque pouvoir comptera. Les creusets débordent de lave.")
L.shards_line(13, 54, 23, 54, 4)
L.hit_block(18, 52)                               # 2.186: rune blocks (hit from below)
L.hit_block(19, 52, "shards", 3)
L.hit_block(20, 52)
R(25, 53, 30, mat=M)                              # step (top 53)
L.solid(30, 50, 32, 64, M)                        # crucible 1 (rims at 50, lava inside)
L.solid(42, 50, 44, 64, M)
L.solid(30, 64, 44, LAVA + 3, M)
L.liquid(32, 42, 53, 64, "lava")
L.grapple(37, 44)
L.shards_arc(32, 42, 47, 2, 5)
L.decor("lava_vent", 37, 53, "bg_decor", alpha=0.8)
# relic 1: a niche above the start, behind a hollow wall, reached by two anchors
L.solid(4, 42, 12, 44, M)
L.solid(3, 32, 13, 36, M)
L.fake_wall(4, 36, 13, 42, M)
L.grapple(17, 48)
L.grapple(14, 43)
L.relic(6, 40.5, "Creuset miniature")
L.shards_line(8, 40.5, 11, 40.5, 3)
L.secret(4, 36, 13, 42, "La niche du fondeur !")
L.light(7, 39, SECRET_GLOW, 50)
L.enemy("ember_mite", 22, 56, patrol_tiles=2, face_left=True)
R(44, 56, 72, mat=M)                              # floor with the laser gantry
L.solid(50, 38, 64, 41, M)
L.laser(54, 41, 15, rotation=90, on=1.2, off=1.4, warn=0.5)
L.laser(60, 41, 15, rotation=90, on=1.2, off=1.4, warn=0.5, phase=1.3)
L.sign(47, 56, "Les lasers de la fonderie s'allument par cycles : passez quand ils s'éteignent.")
L.shards_line(47, 53, 69, 53, 5)
L.enemy("ember_mite", 49, 56, patrol_tiles=3)
L.enemy("ember_mite", 57, 56, patrol_tiles=3, face_left=True)
L.enemy("forge_drone", 62, 49, patrol_tiles=4)
L.enemy("forge_bulwark", 68, 56, patrol_tiles=3, face_left=True)
R(72, 56, 90, mat=M)
L.checkpoint(76, 56, "Portes de la fonderie")
L.light(76, 51, FORGE_GLOW, 90)
L.orb("health_orb", 80, 54)
L.conveyor(79, 88, 56, -60)
L.sign(78, 56, "Les tapis de la fonderie tournent sans arrêt : courez contre eux.")

# =====================================================================================
# ZONE 2 — Le Cœur Mécanique (all abilities)
# =====================================================================================
# 2a. plasma curtains and phase barrier; heart 1 in the burning alcove under the floor
R(90, 56, 108, mat=M)
L.checkpoint(93, 56, "Rideaux de plasma")
L.light(93, 51, FORGE_GLOW, 90)
L.solid(98, 40, 142, 41, M)                       # corridor roof (2.186: hollow, rows 41-45)
L.solid(98, 45, 142, 46, M)
L.solid(98, 41, 104, 45, M)
L.solid(124, 41, 142, 45, M)
# 2.186: glide from the first chimney onto the roof: a pipe leads into the room inside it
L.pipes(130, 38, 106, 43)
L.shards_line(134, 38.5, 141, 38.5, 4)
L.conveyor(109, 123, 45, 60)
for x, kind in ((111, "shards"), (114, "brick"), (115, "health"), (116, "brick"), (119, "shards")):
    L.hit_block(x, 42, kind, 4)
L.shards_line(121, 43.5, 123, 43.5, 2)
L.light(114, 43, SECRET_GLOW, 80)
L.secret(104, 41, 124, 45, "Une salle dans le toit du couloir !")
L.gate(102, 46, 1, 10, "shield")
L.sign(99, 56, "Rideau de plasma : Bouclier. Barrière de phase : Téléportation. Le Bouclier se recharge en 5 s.")
L.gate(109.5, 46, 1, 10, "teleport")              # over the pit 108-112
L.liquid(108, 112, 66, LAVA, "lava")
L.solid(112, 56, 124, 58, M)
L.oneway(124, 128, 56, "chain_grate")             # exit of the heart alcove (updraft below)
R(128, 56, 142, mat=M)
L.laser(116, 55.2, 9, rotation=0, on=1.0, off=1.4, warn=0.5)   # ankle laser: jump it
L.laser(120, 46, 10, rotation=90, on=1.1, off=1.5, warn=0.5, phase=0.8)
L.gate(134, 46, 1, 10, "shield")
L.enemy("forge_drone", 126, 50, patrol_tiles=3)
L.orb("energy_orb", 130, 54)
L.shards_line(113, 54, 123, 54, 4)
L.gate(112, 58, 1, 6, "shield")                   # heart alcove (rows 58-64)
L.solid(112, 64, 128, LAVA + 3, M)
L.heart(117, 62)
L.shards_line(119, 62, 122, 62, 3)
P.vent(124, 128, 50, 64)
L.secret(113, 58, 124, 64, "Un cœur de cristal sous la fonderie !")
L.light(117, 61, "#ff8aa0", 60)
L.enemy("lava_stalker", 132, 56, patrol_tiles=2, face_left=True)
# 2b. burning chimneys: updraft gauntlet crossed by timed lasers; the cog behind a hollow wall at the top
R(142, 56, 148, mat=M)
L.checkpoint(144, 56, "Cheminées ardentes")
L.light(144, 51, FORGE_GLOW, 90)
L.orb("health_orb", 145, 54)
R(148, 60, 152)
P.vent(148, 152, 30, 60)
L.laser(144, 44, 9, rotation=0, on=1.2, off=1.3, warn=0.5)
R(152, 34, 158)                                   # ledge (top 34)
L.enemy("forge_drone", 155, 28, patrol_tiles=2)
R(158, 44, 162)
P.vent(158, 162, 12, 44)
L.laser(154, 26, 9, rotation=0, on=1.2, off=1.3, warn=0.5, phase=1.2)
R(162, 22, 170)                                   # top of the chimneys (top 22)
L.sign(163, 22, "Les creusets suspendus : enchaînez les ancrages du Grappin.")
L.sign(146, 56, "Les cheminées ardentes : planez dans les courants, attention aux lasers.")
L.shards_line(150, 56, 150, 37, 4)
L.shards_line(160, 41, 160, 25, 4)
L.solid(152, 7, 158, 9, "obsidian")
L.solid(152, 9, 153, 13, "obsidian")
L.solid(152, 13, 157, 14, "obsidian")
L.fake_wall(153, 9, 158, 13, "obsidian")
L.relic(154.5, 11.5, "Rouage primordial")
L.secret(153, 9, 158, 13, "Le rouage caché au sommet des cheminées !")
L.light(154.5, 11, SECRET_GLOW, 50)
L.shards_line(158.8, 11.5, 160.5, 11.5, 2)        # the trail that vanishes into the obsidian
L.enemy("ash_wing", 156, 20, patrol_tiles=4)
L.enemy("fire_wisp", 167, 14, patrol_tiles=3)
# 2c. hanging crucible (grapple chain), the press (ground pound twice), the lava conduit (a raft that sets off under Nova)
L.solid(174, 32, 176, 38, M)
L.solid(196, 32, 198, 38, M)
L.solid(174, 38, 198, 40, M)
L.liquid(170, 198, 52, LAVA, "lava")
L.liquid(176, 196, 34, 38, "lava")
P.chains(175, 197, 40, every=4, layer="bg_decor", long_ratio=0.8)
L.grapple(176, 21)
L.grapple(184, 20)
L.grapple(192, 20)
L.shards_line(176, 25, 194, 25, 5)
L.enemy("ash_wing", 188, 28, patrol_tiles=5)
L.solid(198, 26, 200, LAVA + 3, M)                # press: left wall, down into the lava (lot E: it holds the crucible's pool)
L.solid(200, 26, 206, 27, M)
L.checkpoint(202, 26, "La presse")
L.light(202, 21, FORGE_GLOW, 90)
L.cracked_floor(206, 210, 26)
L.solid(210, 26, 216, 27, M)
L.solid(216, 18, 220, 38, M)                      # press: right wall (the way on is down)
L.sign(203, 26, "La presse : frappez le sol, deux fois.")
for x in (202, 205, 208):
    L.enemy("ember_mite", x, 36, patrol_tiles=1)
L.enemy("forge_bulwark", 213, 36, patrol_tiles=1, face_left=True)
L.solid(200, 36, 208, 37, M)
L.obj("slow_zone", [200 * T, 29 * T, 16 * T, 7 * T], "gameplay", {"factor": 0.65, "visible": True, "style": "ash"})
L.cracked_floor(208, 212, 36)
L.solid(212, 36, 216, 37, M)
L.orb("health_orb", 201.5, 34)
L.shards_line(201, 34, 215, 34, 4)
R(200, 46, 214, mat=M)                            # conduit landing (top 46)
L.solid(212, 37, 238, 44, M)                      # conduit hood
L.solid(212, 0, 216, 26, M)                       # forge wall over the press: the conduit cannot be skipped over the hood
L.liquid(214, 236, 46.5, 50, "lava")
L.solid(214, 50, 236, LAVA + 3, "basalt", deco=False)
L.moving(214, 46, 4, 18, 0, speed=110, wait=0.8, triggered=True)  # 2.185: sets off under Nova (the Lava River has the receptor rafts)
R(236, 46, 250, mat=M)
L.sign(206, 46, "Le conduit de la presse : le radeau part dès que vous montez dessus.")
P.chains(213, 235, 44, every=4, layer="bg_decor", long_ratio=0.0)
L.light(224, 45, LAVA_GLOW, 90, flicker=0.2)
L.shards_line(215, 45, 231, 45, 5)
L.checkpoint(241, 46, "Conduit de la presse")
L.light(241, 41, FORGE_GLOW, 90)
L.decor("forge_anvil", 244, 46)
R(250, 50, 256, mat=M)                            # step down to the crucible hall (top 50)

# =====================================================================================
# ZONE 3 — La Salle des Creusets (combat arena, three heavy waves)
# =====================================================================================
L.solid(256, 56, 310, LAVA + 3, "basalt")
L.solid(254, 28, 312, 34, M)
L.solid(256, 34, 259, 48, M)
L.solid(307, 34, 310, 48, M)
a_l = L.door(257, 48, 8, open_=True)
a_r = L.door(308, 48, 8)
L.oneway(265, 272, 50, "chain_grate")
L.oneway(294, 301, 50, "chain_grate")
L.oneway(278, 288, 43, "chain_grate")
# 2.185: three waves of three, one flier each (they were 6, 5, 6): the hall stays a real fight, rising wave
# after wave, without stalling the run (a TAS spent a minute in it with four a wave)
w1 = [L.enemy("forge_drone", 268, 46, 4, dormant=True),
      L.enemy("ember_mite", 274, 56, 3, dormant=True), L.enemy("magma_gloop", 294, 56, 4, True, dormant=True)]
w2 = [L.enemy("forge_bulwark", 270, 56, 3, dormant=True), L.enemy("lava_stalker", 283, 56, 5, dormant=True),
      L.enemy("forge_bomber", 292, 40, 4, True, dormant=True)]
w3 = [L.enemy("magma_golem", 292, 56, 4, True, dormant=True),
      L.enemy("ember_weaver", 274, 56, 3, dormant=True), L.enemy("ash_wing", 283, 38, 4, dormant=True)]
arena = L.combat(262, 34, 304, 56, doors=a_l + "," + a_r, waves=";".join(",".join(w) for w in (w1, w2, w3)))
L.event(arena, "cleared", [{"type": "hint", "params": {"text": "Les creusets refroidissent. La chaîne de coulée vous attend.",
                                                       "duration": 3.5}}], delay=0.8)
L.decor("burnt_banner", 263, 34, rotation=180)
L.decor("burnt_banner", 303, 34, rotation=180, flip=True)
P.brazier(264, 56)
P.brazier(302, 56)
L.decor("forge_anvil", 283, 56, scale=1.5)
P.chains(262, 304, 34, every=6, layer="bg_decor")
L.light(283, 40, "#ff4d1e", 140, flicker=0.25)
L.orb("health_orb", 268.5, 48)
L.orb("health_orb", 297.5, 48)
L.orb("energy_orb", 283, 41)

# =====================================================================================
# ZONE 4 — La Chaîne de Coulée (a moving chain under timed lasers; the timed lever and the grate)
# =====================================================================================
R(310, 56, 318, mat=M)
L.solid(316, 34, 380, 42, M)                      # housing
P.chains(317, 379, 42, every=5, layer="bg_decor")
for x in (321, 327, 333, 339, 345, 351, 357, 363):
    L.moving(x, 56, 3, 5, 0, speed=36, wait=0.6)
L.liquid(318, 374, 62, LAVA, "lava")
for i, x in enumerate((330, 342, 354, 366)):
    L.laser(x, 42, 20, rotation=90, on=1.0, off=1.6, warn=0.5, phase=i * 0.65)
L.sign(314, 56, "La chaîne de coulée avance et recule d'un seul bloc : sautez d'un plateau à l'autre entre deux tirs.")
L.shards_line(323, 53, 369, 53, 9)
L.enemy("ash_wing", 348, 50, patrol_tiles=8)
R(374, 56, 375, mat=M)                            # end of the chain (top 56)
L.oneway(375, 381, 56, "chain_grate")             # over the return portal's alcove
L.solid(375, 60, 381, LAVA + 3, M)
L.light(378, 58, "#c9a0ff", 45)
R(381, 56, 410, mat=M)
L.checkpoint(386, 56, "Bout de la chaîne")
L.light(386, 51, FORGE_GLOW, 90)
L.orb("health_orb", 388, 54)
gate = L.door(401, 34, 22)
L.solid(400, 18, 404, 34, M)
L.solid(387, 18, 401, 48, M)                      # the forge's wall over the lever's run: the way up is past the grate
# 2.185: a lever on a timer (it was a crate to push 13 tiles): pull, then sprint past the gloop
L.timed_lever(389.5, 56, gate, duration=3.0)
L.sign(387.5, 56, "Une grille barre la forge verticale. Le levier l'ouvre quelques secondes : foncez !")
L.enemy("magma_gloop", 392, 56, patrol_tiles=2)
# the housing's roof: three anchors from the end of the chain, a hollow wall at its left end
L.grapple(377, 48)
L.grapple(381, 41)
L.grapple(383, 35)
L.hit_block(384, 53, "vine", 20)                  # 2.186: or a vine up to the roof
L.shards_line(324, 32, 374, 32, 10)
L.enemy("forge_drone", 348, 28, patrol_tiles=6)
L.enemy("cinder_bloom", 336, 34)
L.solid(312, 22, 324, 28, M)                      # the niche's roof
L.solid(312, 28, 316, 34, M)
L.fake_wall(316, 28, 323, 34, M)
L.secret(316, 28, 323, 34, "Un passage vers l'atelier oublié !")
L.light(319.5, 31, "#c9a0ff", 55)
L.shards_line(324, 32.5, 330, 32.5, 3)            # the trail that vanishes into the niche
# up to the vertical forge
P.vent(406, 410, 25, 56)                          # 2.185: tops out level with the station's tablets (it was 20: Nova glided over them)
L.sign(404.5, 56, "Remontez par la cheminée.")
L.shards_line(408, 52, 408, 28, 5)

# =====================================================================================
# ZONE 5 — La Forge Verticale (crystal wall, phase barrier over a pit, laser, grapple gap)
# =====================================================================================
R(410, 33, 412, mat=M)                            # 2.185: a step out of the vent (the station's first tablet over it)
R(412, 30, 428, mat=M)
L.solid(417, 14, 441, 22, M)                      # corridor roof
L.gate(419, 22, 2, 8, "dash")
L.gate(429.5, 22, 1, 8, "teleport")               # over the pit 428-432
L.liquid(428, 432, 34, LAVA, "lava")
R(432, 30, 441, mat=M)
L.laser(436, 22, 8, rotation=90, on=1.0, off=1.3, warn=0.5)
L.enemy("forge_bulwark", 439, 30, patrol_tiles=1, face_left=True)
L.enemy("fire_wisp", 424.5, 25, patrol_tiles=2)    # 2.185: past the crystal (it hovered over the station's tablets)
L.sign(413, 30, "Mur de cristal, barrière de phase, laser... puis le vide : gardez le Grappin prêt.")
L.shards_line(411, 28, 417, 28, 3)
L.shards_line(432, 28, 438, 28, 3)
L.liquid(441, 456, 40, LAVA, "lava")
L.grapple(445, 25)
L.grapple(452, 24)
L.shards_line(443, 28, 454, 28, 4)
L.zipline(441.5, 25.5, 456.5, 31)                 # 2.186: or the zip line (jump into it from the edge)
L.enemy("forge_bomber", 448, 16, patrol_tiles=5)
R(456, 34, 462, mat=M)                            # antechamber (top 34)
L.checkpoint(459, 34, "Antichambre du fourneau")
L.light(459, 29, FORGE_GLOW, 90)
L.orb("health_orb", 457, 32)
L.orb("health_orb", 461, 32)
L.solid(462, 37, 464, LAVA + 3, M)                # step (top 37)

# =====================================================================================
# ZONE 6 — La Salle du Fourneau (Forgeron Primordial)
# =====================================================================================
boss, boss_l, boss_r = P.boss_arena(
    464, 516, 40, 14, "forge_core", 502, boss_y=32,
    ledges=[(472, 479, 34), (501, 508, 34), (485, 495, 27)],
    name="Forgeron Primordial",
    defeated_text="Le Forgeron Primordial s'éteint. La fonderie se tait enfin.",
    floor_mat="forge_metal", mat="forge_metal")
P.brazier(470, 40)
P.brazier(510, 40)
L.decor("forge_anvil", 490, 40, scale=1.5)
L.decor("gear_wreck", 478, 40, alpha=0.9)
L.decor("gear_wreck", 504, 40, alpha=0.9, flip=True)
L.light(490, 24, LAVA_GLOW, 180, flicker=0.08)
L.orb("health_orb", 475.5, 32)
L.orb("health_orb", 504.5, 32)
L.event(boss, "bossStart", [{"type": "dialogue", "params": {
    "speaker": "Nova", "text": "Le cœur de la fonderie... Il faut l'éteindre !", "duration": 3.5}}])

# =====================================================================================
# ZONE 7 — La Falaise du Creuset (exit; the hidden second heart under the cliff)
# =====================================================================================
R(516, 40, 530, mat=M)
L.checkpoint(520, 40, "Falaise du creuset")
L.light(520, 35, FORGE_GLOW, 90)
L.enemy("ember_mite", 524, 40, patrol_tiles=2)
R(530, 44, 534)
P.vent(530, 534, 18, 44)
R(534, 28, 542, mat=M)                            # ledge (top 28)
L.shards_line(532, 42, 532, 26, 4)
L.shards_line(535, 26, 541, 26, 3)
L.enemy("cinder_bloom", 540.5, 28, face_left=True)
L.liquid(542, 550, 34, LAVA, "lava")
L.enemy("forge_drone", 545, 22, patrol_tiles=3)
L.enemy("forge_bomber", 538, 14, patrol_tiles=4)
L.solid(550, 24, 556, 25, "basalt")               # exit cliff: top slab, a cracked floor (secret), a grate
L.cracked_floor(556, 559, 24)
L.solid(559, 24, 574, 25, "basalt")
L.oneway(574, 578, 24, "chain_grate")
L.solid(578, 24, W, 25, "basalt")
L.solid(550, 25, 554, LAVA + 3, "basalt")
L.solid(554, 33, 580, LAVA + 3, "basalt")
L.solid(580, 25, W, LAVA + 3, "basalt")
L.solid(W - 2, 0, W, 24, "basalt")
exit_id = L.exit(590, 24)
L.light(590, 20, SECRET_GLOW, 140)
P.brazier(584, 24)
P.brazier(597, 24)
L.gate(562, 25, 1, 8, "wave")                     # hidden gauntlet under the cliff
L.gate(566, 25, 1, 8, "shield")
L.gate(570, 25, 1, 8, "teleport")
L.heart(573, 31)
P.vent(574, 578, 18, 33)
L.secret(555, 25, 580, 33, "Le second cœur de cristal, au cœur de la falaise !")
L.light(573, 30, "#ff8aa0", 60)
L.shards_line(557, 31, 560, 31, 3)

# =====================================================================================
# WORLD 2 — L'Atelier oublié (hidden world: a belt, two anchors over the lava, the forger's ingot)
# =====================================================================================
L.liquid(BX, BX + BW, LAVA, H, "lava")
L.solid(BX, 0, BX + 2, LAVA + 3, M)
L.solid(BX + BW - 2, 0, BX + BW, LAVA + 3, M)
L.solid(BX + 2, 16, BX + BW - 2, 20, M)           # workshop ceiling
R(BX + 2, 50, BX + 12, mat=M)
portal_a, portal_b = L.portals(319.5, 34, BX + 5, 50)          # housing's roof -> workshop
R(BX + 12, 50, BX + 26, mat=M)
L.conveyor(BX + 12, BX + 26, 50, 60)
L.liquid(BX + 26, BX + 44, 54, LAVA, "lava")
L.grapple(BX + 31, 45)
L.grapple(BX + 39, 44)
L.shards_line(BX + 13, 48, BX + 25, 48, 6)
L.shards_arc(BX + 26, BX + 44, 46, 3, 8)
R(BX + 44, 48, BX + BW - 2, mat=M)                # far bench (top 48)
R(BX + 46, 44, BX + 50, mat=M)                    # the ingot's anvil (top 44)
L.relic(BX + 48, 42, "Lingot du Forgeron")
L.light(BX + 48, 41, SECRET_GLOW, 70)
L.decor("forge_anvil", BX + 8, 50)
L.decor("gear_wreck", BX + 20, 50, alpha=0.9)
L.orb("health_orb", BX + 9, 48)
portal_c, portal_d = L.portals(BX + 52, 48, 378, 60)           # workshop -> end of the chain
L.secret(BX + 2, 20, BX + BW - 2, 50, "L'atelier secret du forgeron !")
for lx in (8, 20, 32, 44):
    L.light(BX + lx, 34, "#ffcf7a", 120, flicker=0.15)
L.emitter(BX + 2, 20, BX + BW - 2, 50, "embers_rising", 1.5)
d["bounds"] = [0, 0, (BX + BW) * T, H * T]
d["worlds"] = [{"id": "w1", "name": "La Fonderie", "x": 0, "w": W * T},
               {"id": "w2", "name": "L'Atelier oublié", "x": BX * T, "w": BW * T}]

# =====================================================================================
# Ambience and events
# =====================================================================================
P.brazier(92, 56)
P.banner(97, 56)
P.brazier(141, 56)
L.decor("steam_pipe", 147, 56)
P.brazier(250.5, 50)
L.decor("steam_pipe", 455.5, 34)
P.chains(98, 142, 46, every=5, layer="fg_decor", long_ratio=0.0)
P.chains(417, 441, 22, every=5, layer="fg_decor", long_ratio=0.0)
P.glow_line(0, W, LAVA - 2, every=24)
P.autodecorate(density=0.32, fg_every=1)
for x in range(12, W, 39):
    L.decor("obsidian_spire", x + P.rng.random() * 10, 20 + P.rng.random() * 6, "bg_decor", alpha=0.35,
            tint="#ff9a7a", scale=1.5)
L.event("level", "levelStart", [{"type": "hint", "params": {
    "text": "Atteignez le fourneau au cœur de la fonderie.", "duration": 4}}])
L.event("level", "time", [{"type": "hint", "params": {"text": "Plus que 5 minutes !", "duration": 3}}],
        params={"seconds": 900})
P.intro("PYRALIS", "La Fonderie Primordiale",
        "Ici, les Anciens forgeaient des étoiles. La fonderie, elle, ne s'est jamais arrêtée.",
        "Toute la fonderie tremble... Le cœur bat encore, là-bas. Allons-y.",
        cut=(120, 30), pan=(488, 26), low=(224, 44))
P.outro("FONDERIE ÉTEINTE", "Pyralis — La Fonderie Primordiale")
d["metadata"] = {"generator": "tools/levelgen/pyralis_03.py", "revision": 7}

L.save(os.path.join(ROOT, "data/levels/pyralis_03.json"))
