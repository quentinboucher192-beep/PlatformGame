#!/usr/bin/env python3
"""Builds data/levels/pyralis_04.json — "La Tour de Magma" (2.171), the fourth trial of Pyralis.

A tower climbed floor by floor ahead of rising lava (a damage_zone of style « rising »): the hall,
six floors crossed alternately right-to-left and left-to-right (a staircase of traps, then a
chimney up to the next floor), and the Cœur du Creuset's arena at the top, above the height
where the lava stops. Each floor's first checkpoint remembers the lava's height when it was
taken: after a death it comes back there (never closer than 10 tiles under Nova) and pauses 2 s.
Run from the repository root:  python3 tools/levelgen/pyralis_04.py
"""
import os

from levelkit import Level, ROOT, T
from pyralis_common import Pyra, FORGE_GLOW, LAVA_GLOW

W, BASE = 64, 300          # tower width; the hall floor's top row
H = BASE + 6
X0, X1 = 3, 61             # inside of the tower (walls 3 tiles thick)
OW = 5                     # width of a floor's opening (its chimney)
GROUND = [0, 14, 52, 92, 134, 176, 218, 258]   # heights (tiles above the hall floor) of each walking slab
STOP = 254                 # the lava stops 4 tiles under the arena's floor
M, R = "forge_metal", "basalt"
SECRET_GLOW = "#ffd98a"


def Y(h):
    return BASE - h


L = Level("pyralis_04", "La Tour de Magma", W, H)
P = Pyra(L, BASE + 2, seed=4402)
L.planet("pyralis")
d = L.data
d["description"] = ("Au cœur de Pyralis, la lave monte dans une tour de la forge. Grimpez étage après étage, "
                    "sans vous arrêter, jusqu'au Cœur du Creuset qui veille au sommet.")
d["difficulty"] = 5
d["killY"] = (H - 1) * T
d["cameraZoom"] = 1.0
d["timer"] = {"mode": "limited", "limit": 900, "onExpire": "gameover", "referenceTime": 205, "challengeMaxDeaths": 0}
d["medals"] = {"bronze": {}, "silver": {"maxTime": 405}, "gold": {"maxTime": 280},
               "platinum": {"maxTime": 205, "maxDeaths": 0}}

# =====================================================================================
# The tower: walls, hall floor, roof, and every floor's slab with its opening
# =====================================================================================
L.solid(0, 0, X0, H, R)
L.solid(X1, 0, W, H, R)
L.solid(X0, BASE, X1, H, R)
L.solid(X0, 0, X1, Y(288), M)                  # roof over the arena


def side(i):
    """Side of the opening in slab GROUND[i]: the hall leaves on the right, then it alternates."""
    return "R" if i % 2 == 1 else "L"


for i in range(1, len(GROUND)):
    h = GROUND[i]
    if side(i) == "R":
        L.solid(X0, Y(h), X1 - OW, Y(h) + 2, M)
    else:
        L.solid(X0 + OW, Y(h), X1, Y(h) + 2, M)


class Floor:
    """Distances run from the wall the floor is entered by; heights from its own ground."""

    def __init__(self, i):
        self.g = GROUND[i]
        self.top = GROUND[i + 1]
        self.left = side(i + 1) == "L"     # it leaves by the left: crossed right-to-left
        self.s = self.top - self.g - 18    # its top step; the chimney climbs the last 18 tiles

    def x(self, dist):
        return X1 - dist if self.left else X0 + dist

    def span(self, d0, d1):
        a, b = self.x(d0), self.x(d1)
        return min(a, b), max(a, b)

    def y(self, h):
        return Y(self.g + h)

    def step(self, d0, d1, h, kind="solid"):
        x0, x1 = self.span(d0, d1)
        if kind == "solid":
            return L.solid(x0, self.y(h), x1, self.y(h) + 1, R)
        if kind == "crumble":
            return L.crumble(x0, self.y(h), x1 - x0, delay=0.4, respawn=2.5, style=R)
        return L.oneway(x0, x1, self.y(h), "chain_grate")

    def spikes(self, d0, d1, h=0):
        x0, x1 = self.span(d0, d1)
        L.spikes(x0, x1, self.y(h))

    def chimney(self, spacing=3):
        """The top step runs under the chimney's inner wall; ledges zigzag up to the next slab."""
        s, top = self.s, self.top - self.g
        self.step(45, 58, s)
        x0, x1 = self.span(51, 53)
        L.solid(x0, self.y(top) + 2, x1, self.y(s + 4), M)
        h, k = s + spacing, 0
        while h < top - 1:
            self.step(56, 58, h, "oneway") if k % 2 == 0 else self.step(53, 55, h, "oneway")
            h, k = h + spacing, k + 1
        L.light(self.x(55.5), self.y(top - 6), FORGE_GLOW, 70)

    def checkpoint(self, label):
        L.checkpoint(self.x(7), self.y(0), label)
        L.light(self.x(7), self.y(4), FORGE_GLOW, 80)


def vault(x0, x1, roof, floor, door_x, text, shards=3, orbs=1):
    """2.185: a secret room hanging under a slab (Mario-like hidden room): a block of forge metal from the
    slab's underside (`roof`, a height) down to its floor (top at height `floor`), hollow 3 tiles over its
    floor, one side a hollow wall (`door_x`: its x; Nova walks through it). Inside the tower, so the
    lava floods it like the rest."""
    L.solid(x0, Y(roof), x1, Y(floor + 3), M)
    L.solid(x0, Y(floor), x1, Y(floor) + 1, M)
    if door_x <= x0:
        L.fake_wall(x0, Y(floor + 3), x0 + 1, Y(floor), M)
    else:
        L.fake_wall(x1 - 1, Y(floor + 3), x1, Y(floor), M)
    a, b = (x0 + 1.5, x1 - 2.5) if door_x > x0 else (x0 + 2.5, x1 - 1.5)
    L.shards_line(a, Y(floor) - 0.5, b, Y(floor) - 0.5, shards)
    for k in range(orbs):  # deep inside, away from the door
        L.orb("health_orb", (a if door_x > x0 else b) + (k if door_x > x0 else -k), Y(floor + 1.5))
        L.data["objects"][-1]["_keep"] = True
    L.light((x0 + x1) / 2, Y(floor + 2), SECRET_GLOW, 60)
    s = 1 if door_x > x0 else -1  # the trail outside its door, rising away from it (secret walls hide what is behind)
    L.shards_line(door_x + s * 1.0, Y(floor) - 0.5, door_x + s * 2.0, Y(floor) - 1.5, 2)
    L.secret(x0, Y(floor + 3), x1, Y(floor), text)


def cell(x0, x1, floor, ceil, text, roof=0, left="wall", right="wall"):
    """2.186: a closed room (heights: its floor's top, its ceiling), the slab or a block up to `roof` above it;
    each side a wall 1 tile thick, a hollow wall ("fake") or nothing ("none": the tower's wall closes it)."""
    L.solid(x0, Y(floor), x1, Y(floor) + 1, M)
    if roof > ceil:
        L.solid(x0, Y(roof), x1, Y(ceil), M)
    for kind, a in ((left, x0), (right, x1 - 1)):
        if kind == "wall":
            L.solid(a, Y(ceil), a + 1, Y(floor), M)
        elif kind == "fake":
            L.fake_wall(a, Y(ceil), a + 1, Y(floor), M)
    L.light((x0 + x1) / 2, Y(floor + 2), SECRET_GLOW, 70)
    L.secret(x0, Y(ceil), x1, Y(floor), text)


# =====================================================================================
# The hall: the start, then the lava wakes up at the foot of the first chimney
# =====================================================================================
L.start(X0 + 4, Y(0))
L.sign(X0 + 9, Y(0), "La tour de magma... Dès que la lave se réveille, il faudra monter sans s'arrêter.")
P.brazier(X0 + 2, Y(0))
L.solid(X0 + 16, Y(2), X0 + 22, Y(0), R)
# 2.186: rune blocks over it (hit from below)
L.hit_block(X0 + 17, Y(5))
L.hit_block(X0 + 18, Y(5), "shards", 3)
L.hit_block(X0 + 19, Y(5))
L.solid(X0 + 26, Y(4), X0 + 30, Y(0), R)
L.solid(X0 + 34, Y(2), X0 + 40, Y(0), R)
# V1: the founders' stash in the hall's ceiling, against the left wall (a grate at height 5 below its door)
L.oneway(X0 + 11, X0 + 14, Y(5), "chain_grate")
vault(X0, X0 + 9, 12, 8, X0 + 9, "Une réserve cachée dans le plafond du hall !", shards=3)
for k, h in enumerate((3, 6, 9, 12)):
    a = X1 - 2 if k % 2 == 0 else X1 - OW
    L.oneway(a, a + 2, Y(h), "chain_grate")
wake = L.trigger(X1 - 14, Y(10), X1, Y(0))
lava = L.obj("damage_zone", [X0 * T, Y(STOP) * T, (X1 - X0) * T, (STOP + 2) * T], "gameplay", {
    "style": "rising", "active": False, "damage": 1, "interval": 0.5, "shieldProtects": False,
    "speeds": ",".join("%d:%g" % (h + 2, v) for h, v in
                       ((0, 1.6), (14, 1.08), (52, 1.12), (92, 1.18), (134, 1.19), (176, 1.23), (218, 1.38))),
    # 2.172: never more than 24 tiles under Nova: a fast climb keeps its time, not a stock of mistakes.
    "margin": 10, "grace": 2, "level": 0, "maxGap": 24, "catchUp": 8}, oid="tower_lava")
L.event(wake, "enter", [
    {"type": "enable", "target": lava},
    {"type": "shake", "params": {"amount": 0.5}},
    {"type": "hint", "params": {"text": "La lave monte ! Grimpez !", "duration": 3}},
], name="La lave se réveille")

# =====================================================================================
# Floor 1 — Les Remparts (right to left): crumbling steps over spikes
# =====================================================================================
f = Floor(1)
f.checkpoint("Les Remparts")
f.step(8, 12, 3)
f.step(15, 18, 6, "crumble")
f.step(21, 24, 9, "crumble")
f.step(26, 30, 11)
L.enemy("ember_mite", f.x(28), f.y(11), patrol_tiles=1)
f.step(33, 36, 14, "crumble")
f.step(39, 42, 17, "crumble")
f.spikes(14, 44)
f.chimney()

# R5 (2.186): a pipe on the chimney's step leads to a sealed store under the slab; its relic behind rune
# bricks (hit from below), a crystal heart in a block. The same pipe brings her back, at the chimney (the lava
# catches up with a Nova 24 tiles over it: a secret room never sends her back down).
L.pipes(11, f.y(22), 42, f.y(32))
cell(40, 57, f.g + 30, f.g + 36, "Un tuyau menait à une réserve sous la dalle !")
L.hit_block(46, f.y(33), "heart")
L.hit_block(48, f.y(33), "shards", 4)
L.solid(50, f.y(36), 51, f.y(33), M)          # the relic's alcove: closed by a wall and the bricks under it
for x in range(51, 56):
    L.hit_block(x, f.y(33))
L.relic(53.5, f.y(34) + 0.5, "Lanterne du fondeur")

# =====================================================================================
# Floor 2 — La Fonderie (left to right): moving grate, timed lasers, bounce pads
# =====================================================================================
f = Floor(2)
f.checkpoint("La Fonderie")
f.step(7, 11, 2)
L.moving(f.span(14, 17)[0], f.y(6), 3, 7 if not f.left else -7, 0, speed=55, wait=0.5)
f.step(29, 35, 9)
gx0, gx1 = f.span(30.5, 33.5)
L.solid(gx0, f.y(22), gx1, f.y(21), M)
L.laser(f.x(32), f.y(21), 11, rotation=90, on=1.2, off=1.6, warn=0.5)
L.bounce(f.x(34), f.y(9))
f.step(37, 41, 16)
L.laser(f.x(45.5), f.y(f.top - f.g - 2), 15.5, rotation=90, on=1.0, off=1.4, warn=0.5, phase=0.8)
f.step(42, 44, 19, "oneway")
f.spikes(12, 28)
L.enemy("forge_drone", f.x(25), f.y(18), patrol_tiles=3)
f.chimney()

# V2: a hollow block under the ceiling, its door beside the grate at height 19 (between laser pulses)
vault(f.x(35), f.x(42), f.g + 38, f.g + 24, f.x(42), "Une salle secrète au-dessus de la fonderie !", shards=4)

# =====================================================================================
# Floor 3 — Les Soufflets (right to left): heat vents to glide up, spikes under them
# =====================================================================================
f = Floor(3)
f.checkpoint("Les Soufflets")
f.step(7, 11, 3)
f.step(14, 17, 6)
ux0, ux1 = f.span(20, 25)
L.updraft(ux0, ux1, f.y(19), f.y(0), strength=250)
f.step(28, 32, 14)
ux0, ux1 = f.span(35, 39)
L.updraft(ux0, ux1, f.y(25), f.y(0), strength=260)
f.step(41, 44, 20, "oneway")
f.spikes(18, 27)
f.spikes(33, 44)
L.enemy("fire_wisp", f.x(30), f.y(22), patrol_tiles=3)
f.chimney()

# R6 (2.186): a rune block over the first step grows a vine up to a cache under the slab (its hollow wall
# faces the vine); a zip line from its door runs down to the far side, over both vents.
L.hit_block(f.x(9), f.y(6), "vine", 27)
cell(53, 61, f.g + 32, f.g + 36, "Une cache sous la voûte ! La tyrolienne vous ramène plus loin.", roof=f.g + 40, left="fake", right="none")
L.hit_block(57, f.y(35), "shards", 5)
L.relic(59.5, f.y(33), "Graine de braise")
L.zipline(52, f.y(33.6), 18, f.y(21.5))

# =====================================================================================
# Floor 4 — Les Chaînes (left to right): grapple swings over spikes, a lift
# =====================================================================================
f = Floor(4)
f.checkpoint("Les Chaînes")
f.step(7, 11, 3)
f.step(14, 17, 7)
L.grapple(f.x(22), f.y(16))
f.step(27, 30, 9)
L.grapple(f.x(34), f.y(18))
f.step(38, 41, 12)
# 2 tiles wide, short of the top step: Nova riding its edge never rises into the step's overhang (a TAS found it)
L.moving(f.span(42, 44)[0], f.y(12), 2, 0, -10, speed=45, wait=0.7)
f.spikes(18, 44)
L.enemy("ash_wing", f.x(32), f.y(24), patrol_tiles=4)
f.chimney()

# V3: over the chains, reached from the lift's top (its door faces it)
vault(f.x(27), f.x(37), f.g + 40, f.g + 27, f.x(37), "Une cache au-dessus des chaînes !", shards=4)

# =====================================================================================
# Floor 5 — Les Leviers (right to left): crystal walls to dash through, a lever opens the chimney
# =====================================================================================
f = Floor(5)
f.checkpoint("Les Leviers")
f.step(7, 12, 3)
f.step(15, 19, 6)
f.step(22, 30, 9)
L.gate(f.span(26, 27)[0], f.y(13), 1, 4, "dash")
px0, px1 = f.span(26, 27)
L.solid(px0, f.y(19), px1, f.y(13), M)
f.step(33, 37, 13)
f.step(39, 42, 17)
f.step(34, 37, 21, "oneway")
f.step(41, 43, 21, "oneway")
# the chimney's mouth under its inner wall (2 tiles wide: two doors), opened by the lever on the perch
doors = [L.door(f.span(a, a + 1)[0], f.y(28), 4) for a in (51, 52)]
L.lever(f.x(35.5), f.y(21), ",".join(doors))
L.sign(f.x(41.5), f.y(17), "La cheminée est fermée : le levier est juste au-dessus, en arrière.")
L.enemy("magma_gloop", f.x(20), f.y(0), patrol_tiles=4)
f.chimney()

# R7 (2.186): the pillar right of the lever's perch is hollow: a portal inside leads to a hall under the
# slab, where a belt runs back toward it under three rune blocks, the relic at its far end.
cell(28, 33, f.g + 21, f.g + 25, "Un portail caché dans le mur !", roof=f.g + 40, left="fake")
cell(42, 61, f.g + 33, f.g + 40, "Une salle derrière le portail !", right="none")
L.portals(30.5, f.y(21), 44.5, f.y(33), color="orange")
L.conveyor(47, 58, f.y(33), -70)
L.hit_block(49, f.y(36), "shards", 5)
L.hit_block(52, f.y(36), "health")
L.hit_block(55, f.y(36), "shards", 5)
L.relic(59.5, f.y(34), "Couronne de scories")

# =====================================================================================
# Floor 6 — La Couronne (left to right): everything at once, then the last chimney
# =====================================================================================
f = Floor(6)
f.checkpoint("La Couronne")
f.step(7, 10, 3, "crumble")
f.step(13, 16, 6, "crumble")
L.grapple(f.x(20), f.y(15))
f.step(24, 27, 9, "crumble")
f.step(30, 37, 12)
L.gate(f.span(32, 33)[0], f.y(16), 1, 4, "dash")
px0, px1 = f.span(32, 33)
L.solid(px0, f.y(22), px1, f.y(16), M)
L.bounce(f.x(35.5), f.y(12))
f.step(39, 42, 18)
f.spikes(17, 44)
L.enemy("forge_bomber", f.x(26), f.y(26), patrol_tiles=4)
f.chimney(spacing=4)

# =====================================================================================
# The crown: the Cœur du Creuset's arena, above the lava's last height
# =====================================================================================
A = 258
L.oneway(X1 - OW, X1, Y(A), "chain_grate")
L.checkpoint(X1 - 9, Y(A), "Le Sommet")
for (a, b, h) in ((X0 + 12, X0 + 20, 266), (X0 + 36, X0 + 44, 266), (X0 + 24, X0 + 32, 273)):
    L.oneway(a, b, Y(h), "chain_grate")
L.solid(X0 + 6, Y(288), X0 + 7, Y(A + 8), M)          # the alcove's wall over its door
exit_door = L.door(X0 + 6, Y(A + 8), 8)
L.exit(X0 + 3, Y(A))
boss = L.enemy("crucible_heart", X0 + 28, Y(A), patrol_tiles=6, face_left=True, dormant=True, boss=True)
L.combat(X0 + 8, Y(288), X1 - 8, Y(A), doors=exit_door, waves=boss, lock=False, music=d.get("bossMusic", ""))
d["objects"][-1]["props"]["announce"] = False
# V4: a stash in the crown's vault, over the highest grate (health for the fight)
vault(X0 + 26, X0 + 34, 288, 278, X0 + 26, "Une réserve de soins sous la voûte !", shards=3, orbs=2)
L.orb("health_orb", X0 + 16, Y(267.5))
L.orb("health_orb", X0 + 40, Y(267.5))
L.orb("health_orb", X0 + 28, Y(274.5))   # harden() keeps one orb out of two
L.light(X0 + 28, Y(280), LAVA_GLOW, 160)
L.event(boss, "bossDefeated", [
    {"type": "hint", "params": {"text": "Le Cœur du Creuset s'éteint. La sortie est ouverte.", "duration": 4}},
    {"type": "shake", "params": {"amount": 0.5}},
], delay=1.5, name="Cœur du Creuset vaincu")
L.event(boss, "bossPhase", [{"type": "shake", "params": {"amount": 0.4}}], once=False)

# =====================================================================================
# Ambience and cinematics
# =====================================================================================
for g in GROUND[1:]:
    L.emitter(X0, Y(g + 30), X1, Y(g + 4), "ash_fall", 1.0)
L.emitter(X0, Y(4), X1, Y(0), "embers_rising", 3)
P.autodecorate(density=0.25)
L.event("level", "levelStart", [{"type": "hint", "params": {
    "text": "Montez jusqu'au sommet de la tour avant que la lave vous rattrape.", "duration": 4}}])
d["intro"] = {"skippable": True, "letterbox": True, "steps": [
    {"type": "fade", "duration": 0.01, "params": {"to": 1}},
    {"type": "cut", "duration": 0.01, "params": {"x": 32 * T, "y": Y(272) * T}},
    {"type": "fade", "duration": 1.4, "wait": False, "params": {"to": 0}},
    {"type": "text", "duration": 3.5, "wait": False, "params": {"text": "PYRALIS", "subtitle": "La Tour de Magma"}},
    {"type": "camera", "duration": 5.0, "params": {"x": 32 * T, "y": Y(20) * T, "ease": "inOutSine"}},
    {"type": "text", "duration": 3.0, "wait": False, "params": {
        "text": "Sous la tour, la lave attend son heure. Elle ne redescend jamais.", "style": "caption"}},
    {"type": "camera", "duration": 2.0, "params": {"start": True, "ease": "inOutCubic"}},
]}
d["outro"] = {"skippable": True, "letterbox": True, "steps": [
    {"type": "zoom", "duration": 1.4, "wait": False, "params": {"zoom": 1.4}},
    {"type": "camera", "duration": 1.4, "params": {"player": True}},
    {"type": "text", "duration": 3.0, "wait": False, "params": {"text": "ÉPREUVE RÉUSSIE",
                                                                "subtitle": "Pyralis — La Tour de Magma"}},
    {"type": "playerAnim", "duration": 2.2, "params": {"anim": "victory"}},
    {"type": "fade", "duration": 0.9, "params": {"to": 1}},
]}
# 2.171: replaces « Le Creuset Profond » (revision 10); save() adds 2 (revision 11). 2.172: the lava's catch-up (12).
# 2.185: four secret rooms (13). 2.186: three relic rooms (pipe, vine, portal), rune blocks (14).
d["metadata"] = {"generator": "tools/levelgen/pyralis_04.py", "revision": 12}

L.save(os.path.join(ROOT, "data/levels/pyralis_04.json"))
