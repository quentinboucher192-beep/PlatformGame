#!/usr/bin/env python3
"""Builds data/levels/pyralis_02.json — "Le Fleuve de Lave", second level of Pyralis (2.185 redesign).

Six zones and a hidden world. The scorched banks (a hollow ground left of the start hides the
salamander scale, the first raft, the bomb and the cracked wall, the Charged Shot tablet), the
aqueduct (a receptor at the far end of a low conduit calls the raft, an energy barrier, shield-bearers
to shoot from afar), the ferrymen's bastion (combat arena), the lava river (rafts under a lava fall,
the lift, the obsidian vault's receptor raft, collapsing bridges and the eruption, the islet crypt and
its oar, the grapple relays, the cataract geysers — behind the burning cascade, a portal), Ignivore's
lava lake (boss) and the far shore, whose overhang is hollow and keeps a heart.
World 2, « Grotte des passeurs », is reached only through the cascade: a raft along an underground
river full of shards, Ignivore's eye at its end, and a portal back to the top of the cataract.
Run from the repository root:  python3 tools/levelgen/pyralis_02.py
"""
import os

from levelkit import Level, ROOT, T
from pyralis_common import Pyra, FORGE_GLOW, LAVA_GLOW, EMBER_GLOW

W, H = 560, 78
LAVA = 70
BX, BW = W + 16, 56        # the hidden world, 16 tiles (LevelData::kWorldGap) after the main one
M = "forge_metal"
L = Level("pyralis_02", "Le Fleuve de Lave", W, H)
P = Pyra(L, LAVA, seed=2185)
R = P.rock
P.base(W, H,
       "Un fleuve de lave traverse les forges de Pyralis. Empruntez les radeaux des passeurs, apprenez le "
       "Tir chargé et affrontez Ignivore, le serpent qui règne sur le lac de feu.",
       difficulty=4,
       start_powers=["dash", "wave", "shield", "impulse", "teleport", "glide", "grapple", "ground_pound"],
       limit=1140, ref=140, medals=(None, 280, 195, 140))
d = L.data
SECRET_GLOW = "#ffd98a"

# =====================================================================================
# ZONE 1 — Les Berges Calcinées (hollow ground, first raft, bomb and cracked wall, Charged Shot)
# =====================================================================================
R(0, 10, 3)
L.solid(3, 54, 6, 57, "basalt")
L.fake_wall(6, 54, 11, 57, "basalt")          # the ground left of the start is hollow
L.solid(11, 54, 37, 57, "basalt")
L.solid(16, 57, 37, LAVA + 3, "basalt")
L.solid(3, 62, 16, LAVA + 3, "basalt")        # the cache under the bank (rows 57-62)
L.solid(7, 59, 10, 62, "basalt")              # a step under the hole, to jump back out
L.relic(4.5, 60.5, "Écaille de salamandre")
L.shards_line(11.5, 60.5, 15, 60.5, 3)
L.light(8, 60, SECRET_GLOW, 55)
L.secret(3, 55, 16, 62, "Une cache sous la berge !")  # from inside the hollow ground (54-57)
L.shards_line(7, 52.5, 10, 52.5, 3)           # the trail over the hollow ground
start = L.start(20, 54)
L.decor("basalt_column", 24, 54)
P.brazier(17, 54)
L.sign(27, 54, "Le fleuve de lave... Les passeurs y faisaient dériver leurs radeaux de forge.")
L.sign(34, 54, "Montez sur le radeau : il vous fera traverser.")
raft1 = L.moving(37, 54, 4, 16, 0, speed=48, wait=0.8)
L.liquid(37, 57, 54.5, LAVA, "lava")
L.shards_line(40, 51, 54, 51, 5)
L.enemy("ash_wing", 48, 47, patrol_tiles=6)
R(57, 54, 98)                                 # far bank (top 54)
L.checkpoint(61, 54, "Berges calcinées")
L.light(61, 49, FORGE_GLOW, 90)
L.enemy("ember_mite", 67, 54, patrol_tiles=3)
L.sign(66.5, 54, "Un mur fissuré barre la route. Touchez la bombe, puis reculez vite !")
L.bomb(73, 54, fuse=2.0, radius=80)
L.cracked_wall(77, -3, 54, 2)
L.power(86, 52.8, "charge_shot",
        "Maintenez Attaque pour charger, relâchez : la sphère de plasma porte loin, perce et active les récepteurs.")
L.light(86, 49, "#8ffff0", 110)
L.decor("forge_anvil", 82.5, 54)
L.orb("energy_orb", 90, 52)
# 2.186: a rune block grows a vine up to the conduit's hood: a pipe on its roof, a zip line down to the quay
L.hit_block(91, 51, "vine", 22)

# =====================================================================================
# ZONE 2 — L'Aqueduc (conduit receptor, energy barrier, shield-bearers' bridge)
# =====================================================================================
L.solid(96, 30, 122, 36, M)                   # the conduit's hood (2.186: a room inside it, rows 36-44)
L.solid(96, 44, 122, 52, M)
L.solid(96, 36, 100, 44, M)
L.solid(118, 36, 122, 44, M)
L.shards_line(97, 28.5, 105, 28.5, 4)
L.pipes(108, 28, 102, 42)
L.conveyor(105, 117, 44, -70)
for x, kind in ((106, "shards"), (108, "brick"), (109, "brick"), (110, "health"), (112, "shards"), (114, "brick"),
                (115, "brick")):
    L.hit_block(x, 41, kind, 4)
L.shards_line(115.5, 42.5, 117, 42.5, 2)
L.light(109, 40, SECRET_GLOW, 90)
L.secret(100, 36, 118, 44, "Une salle dans la hotte du conduit !")
L.zipline(122.2, 30.6, 134, 50.5)
L.liquid(98, 122, 54.5, 58, "lava")
L.solid(98, 58, 122, LAVA + 3, "basalt", deco=False)
raft2 = L.moving(98, 54, 4, 20, 0, speed=110, wait=0.8, active=False)  # 2.185: waits at the quay; shot from it, it crosses at once
L.sign(93, 54, "Montez sur le radeau ! Le récepteur est trop loin pour l'Onde : maintenez Attaque pour charger, relâchez pour tirer.")
P.chains(97, 121, 52, every=4, layer="bg_decor", long_ratio=0.0)
L.light(110, 53, LAVA_GLOW, 90, flicker=0.2)
L.shards_line(102, 53, 117, 53, 5)            # collected while riding the conduit raft
R(122, 54, 148)                               # far quay (top 54)
L.receptor(123, 54, raft2)
L.light(123, 51, "#8ffff0", 50)
L.checkpoint(128, 54, "Quai du conduit")
L.light(128, 49, FORGE_GLOW, 90)
L.enemy("ember_mite", 131, 54, patrol_tiles=2)
L.solid(136, 26, 144, 46, "basalt")
L.gate(139, 46, 2, 8, "wave")                 # energy barrier
L.sign(133.5, 54, "Une barrière d'énergie : le Tir chargé la dissout aussi.")
L.solid(148, 54, 175, 56, M)                  # shield-bearers' bridge
L.liquid(148, 154, 59, LAVA, "lava")
L.liquid(156, 167, 59, LAVA, "lava")
L.liquid(169, 175, 59, LAVA, "lava")
L.solid(154, 56, 156, LAVA + 3, M)
L.solid(167, 56, 169, LAVA + 3, M)
L.sign(146.5, 54, "Les Remparts parent de près : abattez-les de loin au Tir chargé, il perce leur garde !")
L.enemy("forge_bulwark", 160, 54, patrol_tiles=3, face_left=True)
L.enemy("forge_bulwark", 170, 54, patrol_tiles=3, face_left=True)
L.enemy("forge_drone", 164, 47, patrol_tiles=4)
P.chains(148, 175, 56, every=4, layer="bg_decor", long_ratio=0.3)
L.shards_line(150, 51.5, 174, 51.5, 6)
R(175, 54, 198)
L.checkpoint(179, 54, "Gué du passeur")
L.light(179, 49, FORGE_GLOW, 90)
L.orb("health_orb", 184, 52)
L.orb("energy_orb", 187, 52)
L.enemy("lava_stalker", 192, 54, patrol_tiles=4, face_left=True)

# =====================================================================================
# ZONE 3 — Le Bastion des Passeurs (combat arena: ash wings, bombers)
# =====================================================================================
L.solid(198, 54, 250, LAVA + 3, "basalt")
L.solid(196, 26, 252, 32, M)
L.solid(198, 32, 201, 46, M)
L.solid(247, 32, 250, 46, M)
a_l = L.door(199, 46, 8, open_=True)
a_r = L.door(248, 46, 8)
L.oneway(207, 214, 48, "basalt_ledge")
L.oneway(234, 241, 48, "basalt_ledge")
L.oneway(219, 229, 42, "chain_grate")
# 2.185: two waves of four (the TAS spent 36 s on three waves of five): a sharp fight, not a long one
w1 = [L.enemy("ash_wing", 212, 44, 4, dormant=True), L.enemy("ash_wing", 236, 44, 4, True, dormant=True),
      L.enemy("ember_mite", 218, 54, 3, dormant=True), L.enemy("ember_mite", 230, 54, 3, True, dormant=True)]
w2 = [L.enemy("forge_bomber", 224, 38, 4, dormant=True), L.enemy("forge_bulwark", 231, 54, 3, True, dormant=True),
      L.enemy("lava_stalker", 216, 54, 5, dormant=True), L.enemy("magma_golem", 235, 54, 4, True, dormant=True)]
arena = L.combat(204, 32, 244, 54, doors=a_l + "," + a_r, waves=";".join(",".join(w) for w in (w1, w2)))
L.event(arena, "cleared", [{"type": "hint", "params": {"text": "Le bastion est tombé. Le fleuve vous attend.",
                                                       "duration": 3.5}}], delay=0.8)
L.decor("burnt_banner", 205, 32, rotation=180)
L.decor("burnt_banner", 243, 32, rotation=180, flip=True)
P.brazier(206, 54)
P.brazier(242, 54)
L.decor("gear_wreck", 224, 54, alpha=0.9)
P.chains(204, 244, 32, every=7, layer="bg_decor")
L.light(224, 38, "#ff4d1e", 140, flicker=0.25)
L.orb("health_orb", 210.5, 46)
L.orb("health_orb", 237.5, 46)
L.orb("energy_orb", 224, 40)

# =====================================================================================
# ZONE 4 — Le Fleuve de Lave (rafts, lift, the vault's receptor raft, collapsing bridges,
#          the islet crypt, grapple relays, the cataract and its burning cascade)
# =====================================================================================
R(250, 54, 260)
L.checkpoint(254, 54, "Fleuve de lave")
L.light(254, 49, FORGE_GLOW, 90)
L.moving(260, 54, 4, 14, 0, speed=52, wait=0.7)                  # raft A: 260 -> 274
L.liquid(260, 278, 54.5, LAVA, "lava")
R(278, 50, 282)                                                   # basalt pile (top 50)
L.enemy("cinder_bloom", 280, 50, face_left=True)
L.moving(282, 54, 4, 14, 0, speed=52, wait=0.7, phase=0.5)        # raft B: 282 -> 296
L.liquid(282, 300, 54.5, LAVA, "lava")
L.enemy("forge_bomber", 276, 42, patrol_tiles=8)
L.solid(286, 44, 292, 48, "basalt")                             # floating slag outcrop
P.lavafall(289, 48, 54, hazard=True)                             # falls on raft B's route
L.sign(257, 54, "Une chute de lave barre la route du second radeau : passez-la sous Bouclier.")
L.shards_line(262, 51, 294, 51, 8)
R(300, 54, 310)                                                   # islet (top 54)
L.enemy("lava_burrower", 304, 54)
L.orb("health_orb", 302, 52)
# 2.186: one-way (Nova jumps through it from below): solid, its rise could push her inside it (the TAS clip at 48 s)
L.moving(310, 54, 3, 0, -12, speed=45, wait=1.0, oneway=True)    # lift 54 -> 42
L.liquid(310, 313, 54.5, LAVA, "lava")
L.shards_line(311.5, 51, 311.5, 44, 4)
R(314, 42, 324, 50)                                               # cliff top (top 42)
# the cliff foot beside the lift is hollow: a shelter (walk off the lowered lift into the wall). The
# hollow column beside the lift runs up to a ledge at the top: riding the lift half in it never
# presses Nova into the rock (a TAS found it), and from the ledge she can drop into the shelter.
L.oneway(313, 314, 42, "basalt_ledge")
L.fake_wall(313, 43, 314, 54, "basalt")
R(321, 50, 324, 54)
R(313, 54, 324)
L.shards_line(312, 52.5, 319.5, 52.5, 5)                         # the first one, over the lowered lift, shows the way in
L.orb("health_orb", 320, 52.5)
L.data["objects"][-1]["_keep"] = True
L.light(317, 52, SECRET_GLOW, 50)
L.secret(313, 50, 321, 54, "Un abri au pied de la falaise !")
L.checkpoint(315, 42, "Falaise de l'aqueduc")
L.light(315, 37, FORGE_GLOW, 90)
L.enemy("ember_weaver", 318, 42, patrol_tiles=2, face_left=True)
L.solid(321, 24, 349, 30, "obsidian")                           # the obsidian vault (2.185: 6 rows over the raft, no head bump while it moves)
# 2.186: its right end is hollow (a ledge leads to it): a portal inside goes up to an attic over the vault
L.solid(321, 30, 342, 36, "obsidian")
L.solid(342, 35, 349, 36, "obsidian")
L.fake_wall(348, 30, 349, 35, "obsidian")
L.oneway(350, 354, 38, "basalt_ledge")
L.light(345, 33, "#c9a0ff", 45)
L.secret(342, 30, 349, 35, "Un portail caché dans la voûte !")
L.solid(321, 14, 349, 16, "obsidian")                           # the attic: a ceiling of rune bricks, shards over it
L.solid(321, 16, 323, 24, "obsidian")
L.solid(347, 16, 349, 24, "obsidian")
L.portals(344.5, 35, 325.5, 24, color="cyan")
for x in range(328, 346):
    L.hit_block(x, 20, "shards" if x in (331, 337, 343) else "brick", 3)
L.shards_line(328.5, 18.5, 345.5, 18.5, 9)
L.light(335, 20, SECRET_GLOW, 120)
L.secret(323, 16, 347, 24, "Le grenier de la voûte !")
L.liquid(324, 346, 42.5, 46, "lava")
L.solid(324, 46, 346, LAVA + 3, "basalt", deco=False)
raft_c = L.moving(324, 42, 4, 18, 0, speed=95, wait=0.8, active=False)  # 2.185: faster, the ride is no wait
R(346, 42, 355)                                                   # far landing (top 42)
L.receptor(347.5, 42, raft_c)
L.light(347.5, 39, "#8ffff0", 50)
L.sign(322, 42, "L'aqueduc de lave : réveillez le radeau d'un Tir chargé sur le récepteur, tout au bout.")
P.chains(324, 346, 36, every=4, layer="bg_decor", long_ratio=0.0)
L.light(335, 41, LAVA_GLOW, 90, flicker=0.2)
L.shards_line(327, 41, 343, 41, 5)
L.checkpoint(351, 42, "Rive des radeaux")
L.light(351, 37, FORGE_GLOW, 90)
L.sign(353.5, 42, "Les ponts d'obsidienne s'effondrent sous vos pas. Courez !")
L.liquid(355, 390, 46.5, LAVA, "lava")
for x, y in zip([356, 361, 366, 371, 376, 381, 386], [43, 43, 42, 42, 43, 43, 42]):
    L.crumble(x, y, 3, delay=0.35, respawn=3.5)
L.shards_arc(356, 392, 40, 3, 9)
erupt = L.trigger(368, 28, 374, 44)
erupt_fx = [L.light(364, LAVA - 1, LAVA_GLOW, 60), L.light(379, LAVA - 1, LAVA_GLOW, 60)]
wings = [L.enemy("ash_wing", 364, 36, 4, dormant=True), L.enemy("ash_wing", 384, 34, 4, True, dormant=True)]
L.event(erupt, "enter", [
    {"type": "shake", "params": {"amount": 0.6}},
    {"type": "effect", "target": erupt_fx[0], "params": {"effect": "eruption_fire", "scale": 2.5}},
    {"type": "effect", "target": erupt_fx[1], "params": {"effect": "eruption_fire", "scale": 2.5}},
    {"type": "flash", "params": {"color": "#ff6a2a", "duration": 0.25}},
    {"type": "spawn", "target": ",".join(wings)},
    {"type": "hint", "params": {"text": "Éruption ! Des Ailes de cendre jaillissent du fleuve.", "duration": 2.5}},
], name="Éruption du fleuve")
L.grapple(374, 34)                                                # rescue anchor over the bridges
# the islet crypt (relic 2): pound the cracked slab, the updraft lifts back out
L.solid(390, 44, 397, 45, "basalt")
L.cracked_floor(397, 400, 44)
L.solid(400, 44, 406, 45, "basalt")
L.solid(390, 45, 395, 51, "basalt")
L.solid(403, 45, 406, 51, "basalt")
L.solid(390, 51, 406, LAVA + 3, "basalt")
L.relic(401.5, 49.5, "Rame du passeur")
L.shards_line(396, 49.5, 399, 49.5, 3)
P.vent(397, 400, 38, 51)
L.secret(395, 45, 403, 51, "Une crypte sous l'îlot !")
L.light(401.5, 49, SECRET_GLOW, 50)
L.enemy("lava_burrower", 404, 44)
L.orb("health_orb", 392, 42)
L.liquid(406, 428, 45.5, LAVA, "lava")                           # grapple relays
L.grapple(410, 38)
L.crumble(413, 42, 3, delay=0.35, respawn=3.5)
L.grapple(419.5, 36.5)
L.crumble(423, 40, 5, delay=0.4, respawn=3.5)
L.enemy("forge_bomber", 418, 30, patrol_tiles=6)
L.shards_line(408, 36, 426, 36, 4)
R(428, 40, 442)                                                   # cataract foot (top 40)
L.checkpoint(432, 40, "Pied de la cataracte")
L.light(432, 35, FORGE_GLOW, 90)
L.orb("health_orb", 436, 38)
L.sign(439, 40, "Les geysers de la cataracte soulèvent ceux qui planent.")
P.vent(442, 446, 24, 40)
R(442, 40, 446)
R(446, 32, 453)                                                   # ledge (top 32)
L.enemy("forge_bulwark", 450, 32, patrol_tiles=1, face_left=True)
P.vent(453, 457, 12, 38)
R(453, 38, 457)
L.solid(457, 30, 463, LAVA + 3, "basalt")                       # top of the cataract (top 30)
L.shards_line(444, 37, 444, 26, 4)
L.shards_line(455, 35, 455, 18, 5)
# behind the burning cascade (enter from the second geyser under Shield): the portal to the hidden world
L.solid(444, 10, 452, 14, "obsidian")
L.solid(444, 19, 452, 20, "obsidian")
L.solid(444, 14, 445, 19, "obsidian")
P.lavafall(452.3, 12, 20, hazard=True)
L.secret(445, 14, 452, 19, "Un passage derrière la cascade !")
L.light(448.5, 17, "#c9a0ff", 55)
# the return portal: an alcove under the cataract's top, behind a ledge one jumps up through
L.oneway(463, 470, 30, "basalt_ledge")
L.solid(463, 34, 470, LAVA + 3, "basalt")
L.solid(470, 30, 474, LAVA + 3, "basalt")
L.light(466.5, 32, "#c9a0ff", 45)
L.enemy("magma_gloop", 460, 30, patrol_tiles=2)

# =====================================================================================
# ZONE 5 — Le Lac de Feu (Ignivore)
# =====================================================================================
L.checkpoint(470, 30, "Lac de feu")
L.light(470, 25, FORGE_GLOW, 90)
L.orb("health_orb", 472, 28)
L.solid(474, 33, 476, LAVA + 3, "basalt")                       # step down (top 33)
boss, boss_l, boss_r = P.boss_arena(
    476, 528, 36, 10, "ignivore", 514, boss_y=26,
    ledges=[(484, 491, 30), (513, 520, 30), (497, 507, 23)],
    name="Ignivore", defeated_text="Ignivore sombre dans le lac de feu. La rive lointaine vous attend.",
    floor_mat="basalt", mat="obsidian", ledge_style="basalt_ledge")
P.brazier(482, 36)
P.brazier(522, 36)
L.decor("skull_rock", 502, 36, scale=1.5)
L.light(502, 20, LAVA_GLOW, 180, flicker=0.08)
L.orb("health_orb", 487.5, 28)
L.orb("health_orb", 516.5, 28)
L.event(boss, "bossStart", [{"type": "dialogue", "params": {
    "speaker": "Nova", "text": "Il vole trop haut... Tirs chargés quand il plonge !", "duration": 3.5}}])

# =====================================================================================
# ZONE 6 — La Rive Lointaine (the overhang is hollow: a heart on a ledge inside)
# =====================================================================================
R(528, 36, 542)
L.checkpoint(532, 36, "Rive lointaine")
L.light(532, 31, FORGE_GLOW, 90)
L.solid(531, 22, 541, 26, "basalt")                             # the overhang above the shore
L.fake_wall(531, 26, 541, 32, "basalt")
L.oneway(533, 540, 31, "basalt_ledge")                          # its hidden floor (jump up through it)
L.heart(536.5, 29.5)
L.light(536.5, 29, "#ff8aa0", 55)
L.secret(531, 26, 541, 32, "Un cœur de cristal au-dessus de la rive !")
L.shards_line(538.5, 34.5, 538.5, 33, 2)
L.solid(542, 32, W, LAVA + 3, "basalt")                         # exit platform (top 32)
L.solid(W - 2, 0, W, 32, "basalt")
exit_id = L.exit(553, 32)
L.light(553, 28, SECRET_GLOW, 140)
P.brazier(546, 32)
P.brazier(557, 32)

# =====================================================================================
# WORLD 2 — La Grotte des Passeurs (hidden world: a raft on the underground river, Ignivore's eye)
# =====================================================================================
L.liquid(BX, BX + BW, LAVA, H, "lava")
L.solid(BX, 0, BX + 2, LAVA + 3, "obsidian")
L.solid(BX + BW - 2, 0, BX + BW, LAVA + 3, "obsidian")
L.solid(BX + 2, 14, BX + BW - 2, 18, "obsidian")               # cave ceiling
R(BX + 2, 50, BX + 10)
portal_a, portal_b = L.portals(448.5, 19, BX + 5, 50)          # cascade -> cave
L.liquid(BX + 10, BX + 46, 52, LAVA, "lava")
L.moving(BX + 10, 50, 4, 30, 0, speed=60, wait=1.0)            # the ferryman's raft
L.shards_line(BX + 12, 47, BX + 44, 47, 12)
L.shards_arc(BX + 14, BX + 26, 44, 4, 6)
L.shards_arc(BX + 30, BX + 42, 44, 4, 6)
L.solid(BX + 24, 34, BX + 32, 36, "obsidian")                  # a ledge over the river
L.shards_line(BX + 25, 32.5, BX + 31, 32.5, 4)
R(BX + 46, 50, BX + BW - 2)
R(BX + 47, 46, BX + 51)                                        # the eye's pedestal (top 46)
L.relic(BX + 49, 44, "Œil d'Ignivore")
L.light(BX + 49, 43, SECRET_GLOW, 70)
L.orb("health_orb", BX + 7, 48)
portal_c, portal_d = L.portals(BX + 53, 50, 466.5, 34)         # cave -> cataract top
L.secret(BX + 2, 18, BX + BW - 2, 50, "La grotte secrète des passeurs !")
for lx in (8, 20, 32, 44):
    L.light(BX + lx, 36, "#ffcf7a", 120, flicker=0.15)
L.emitter(BX + 2, 18, BX + BW - 2, 50, "embers_rising", 1.5)
d["bounds"] = [0, 0, (BX + BW) * T, H * T]
d["worlds"] = [{"id": "w1", "name": "Le Fleuve", "x": 0, "w": W * T},
               {"id": "w2", "name": "Grotte des passeurs", "x": BX * T, "w": BW * T}]

# =====================================================================================
# Ambience and events
# =====================================================================================
L.enemy("forge_drone", 47, 45, patrol_tiles=4)
L.enemy("ash_wing", 268, 46, patrol_tiles=6)
L.enemy("forge_drone", 319, 35, patrol_tiles=3)
L.enemy("fire_wisp", 398, 36, patrol_tiles=3)
L.enemy("forge_drone", 466, 22, patrol_tiles=4)
P.brazier(125, 54)
P.banner(131, 54)
P.brazier(150, 54)
P.banner(173, 54, flip=True)
L.decor("obsidian_spire", 322.5, 24, scale=1.2)
L.decor("obsidian_spire", 347, 24, scale=1.4, flip=True)
L.decor("lava_vent", 304, 54)
L.decor("skull_rock", 468, 30)
P.chains(150, 174, 56, every=3, layer="fg_decor", long_ratio=0.2)
P.glow_line(0, W, LAVA - 2, every=24)
P.autodecorate(density=0.45, fg_every=1)
for x in (40, 52, 268, 294, 364, 382, 414, 424):                # sunken forge wrecks in the river
    L.decor(P.rng.choice(["gear_wreck", "basalt_column_broken", "obsidian_spire"]), x, LAVA + 0.6, "bg_decor",
            alpha=0.85, scale=1.3)
for x in range(10, W, 43):
    L.decor("obsidian_spire", x + P.rng.random() * 10, 24 + P.rng.random() * 6, "bg_decor", alpha=0.35,
            tint="#ff9a7a", scale=1.5)
L.event("level", "levelStart", [{"type": "hint", "params": {
    "text": "Descendez le fleuve de lave jusqu'au lac de feu.", "duration": 4}}])
L.event("charge_shot", "unlocked", [{"type": "hint", "params": {
    "text": "Le Tir chargé coûte de l'énergie : ramassez les orbes d'énergie.", "duration": 4}}], delay=6)
L.event("level", "time", [{"type": "hint", "params": {"text": "Plus que 5 minutes !", "duration": 3}}],
        params={"seconds": 840})
P.intro("PYRALIS", "Le Fleuve de Lave",
        "Le fleuve emporte les forges des Anciens vers le lac de feu... et ce qui y dort.",
        "Le fleuve est trop large pour sauter. Il me faut un radeau.",
        cut=(200, 40), pan=(380, 38), low=(502, 24))
P.outro("FLEUVE TRAVERSÉ", "Pyralis — Le Fleuve de Lave")
d["metadata"] = {"generator": "tools/levelgen/pyralis_02.py", "revision": 7}

L.save(os.path.join(ROOT, "data/levels/pyralis_02.json"))
