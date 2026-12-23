"""Builds data/outremonde/antichambre.json — « L'Antichambre », the Outremonde's entrance tutorial
(docs/OUTREMONDE_ANTICHAMBRE.md): a visit of the Outremonde like any other (PlayOptions::outremonde), in a small world
of its own, on a save that lives in memory only (outremonde::Save::essai): nothing of it reaches the player's game.

Six rooms in a row, nine cards of Bip (event action « tutorial »); each gesture is proved by a door, not by a text:
  1. ac_arrivee    one world made of rooms (the next room counts);
  2. ac_verger     shards are the money: a purchase at Lumen's opens door A;
  3. ac_coffre     a chest, its key somewhere else; the chest opened gives what door B asks for: an object used;
  4. ac_balise     a balise nobody can miss: from there on a life lost comes back to it;
  5. ac_clairiere  a creature of this world announces its attack: the Marcotte beaten opens door C;
  6. ac_passage    one power at a time: the Dash, lent for the trial, breaks the crystal wall before the exit ring.
Nothing hurts before the balise. No object, enemy or decor of its own: everything here exists in the Outremonde.

Run from the repository root:  python3 tools/levelgen/outremonde_antichambre.py
"""
import json
import os
import random

from levelkit import Level, ROOT, T
from sylvanox_common import flora, vines

W, H = 286, 26
F = 24                 # the floor's top row
TOP = 3                # the ceiling takes the rows 0 to 2
DOOR_H = 7             # the openings: rows 17 to 23
WALLS = (0, 42, 104, 146, 188, 230, 284)   # two tiles thick
LEVEL_ID = "outremonde_antichambre"
ROCK, BRANCH = "root", "root_branch"

random.seed(20194)     # the decor only: the same file at every run

L = Level(LEVEL_ID, "L'Antichambre", W, H)
d = L.data
L.planet("sylvanox")
d["description"] = ("Le didacticiel d'entrée de l'Outremonde : six salles pour essayer ses règles avec Bip. "
                    "Rien de ce qui s'y passe ne touche à la vraie partie.")
d["difficulty"] = 1
d["bossMusic"] = ""
d["ambientLight"] = "#8a90b8"
d["backgroundColor"] = "#07110f"
for layer in d["background"]:
    layer["tint"] = "#5a4f7a"   # the Outremonde's planes, in the portal's violet
    if "fillBelow" in layer:
        layer["fillBelow"] = "#0c0814"
d["timer"] = {"mode": "unlimited", "limit": 3600, "onExpire": "continue", "referenceTime": 240, "challengeMaxDeaths": 0}
d["medals"] = {}
d["startPowers"] = []
d["maxPowers"] = 4


def named(oid, name):
    """The object just made, under a name that tells what it is (events, tests)."""
    o = next(o for o in d["objects"] if o["id"] == oid)
    o["id"] = name
    return name


def card(source, trigger, name, delay=0.0):
    L.event(source, trigger, [{"type": "tutorial", "params": {"card": name}}], delay=delay)


def opens(source, trigger, door):
    """A door answers a gesture, once: it opens under the player's eyes (an order given from the pause or the shop
    leaves the delay waiting until the world moves again)."""
    L.event(source, trigger, [{"type": "open", "target": door},
                              {"type": "hint", "params": {"text": "La porte s'ouvre.", "duration": 3}}], delay=0.5)


def zone(x0, name):
    return named(L.trigger(x0, TOP, x0 + 2, F), name)


def lamp(x, y, color="#c8a0ff", radius=120):
    L.light(x, y, color, radius, flicker=0.06)


# ----------------------------------------------------------------------------------------------- the rock
L.solid(0, 0, W, TOP, ROCK, deco=False)
L.solid(0, F, W, H, ROCK)
for x in WALLS:
    whole = x in (0, 284)   # the two ends are closed
    L.solid(x, TOP, x + 2, F if whole else F - DOOR_H, ROCK, deco=False)
rooms = []
for i, (x0, x1) in enumerate(zip(WALLS[:-1], WALLS[1:])):
    rid = ("ac_arrivee", "ac_verger", "ac_coffre", "ac_balise", "ac_clairiere", "ac_passage")[i]
    x1 = W if x1 == 284 else x1
    rooms.append({"id": rid, "rect": [x0 * T, 0, (x1 - x0) * T, H * T], "region": "antichambre", "kind": "salle"})
    L.camzone(x0, 0, x1, H, "clamp")
    flora(L, x0 + 2, x1, F, density=0.3, tall=False)
    vines(L, x0 + 3, x1 - 1, TOP, every=6)

# ----------------------------------------------------------------------------------------------- 1. the arrival
L.start(8, F)
L.decor("ruin_arch", 8, F, "bg_decor")
lamp(8, F - 5, "#c8a0ff", 150)
lamp(30, F - 5, "#8fe8a0", 110)
L.emitter(2, 12, 42, F, "fireflies", 1.0)
card("level", "levelStart", "om_monde", delay=0.4)

# ----------------------------------------------------------------------------------------------- 2. the orchard
card(zone(46, "ac_zone_verger"), "enter", "om_eclats")
SHARDS_BEFORE = len(d["objects"])
L.shards_line(50, F - 1.2, 72, F - 1.2, 12)                 # on the ground
L.oneway(50, 58, 20, BRANCH)
L.shards_line(50.5, 18.8, 57.5, 18.8, 8)                    # branch 1
L.oneway(64, 72, 20, BRANCH)
L.shards_line(64.5, 18.8, 71.5, 18.8, 8)                    # branch 2
L.oneway(56, 66, 16, BRANCH)
L.shards_line(56.5, 14.8, 65.5, 14.8, 12)                   # branch 3, above the two
L.obj("om_marchand", [88 * T + 16, F * T - 72, 96, 72], props={"boutique": "epicerie"}, oid="ac_lumen")
lamp(91, F - 5, "#f2c36b", 150)
lamp(61, 13, "#8fe8a0", 130)
door_a = named(L.door(104, F - DOOR_H, DOOR_H), "ac_porte_a")
opens("sac", "achat", door_a)

# ----------------------------------------------------------------------------------------------- 3. the chest
card(zone(108, "ac_zone_coffre"), "enter", "om_coffre")
L.solid(106, 10, 122, 12, ROCK)                             # the ledge: its key shines up there, seen from the floor
L.obj("om_objet", [116 * T, 10 * T - 28, 16, 16], props={"objet": "clebronze", "n": 1}, oid="ac_cle")
lamp(116.5, 8, "#f2c36b", 90)
L.obj("om_coffre", [126 * T, F * T - 32, 32, 32], props={"sorte": "bois", "butin": [["fgivre", 2], ["eclat", 80]]}, oid="ac_coffre")
L.oneway(134, 141, 20, BRANCH)
L.oneway(128, 134, 16, BRANCH)
L.oneway(125, 131, 12, BRANCH)
lamp(127, F - 4, "#c8a0ff", 110)
card("ac_coffre", "collected", "om_sac", delay=0.8)
door_b = named(L.door(146, F - DOOR_H, DOOR_H), "ac_porte_b")
opens("sac", "utilise", door_b)

# ----------------------------------------------------------------------------------------------- 4. the balise
L.solid(160, TOP, 176, 20, ROCK, deco=False)                # a corridor four tiles high: the balise cannot be missed
balise = named(L.checkpoint(168, F, "Balise de l'Antichambre"), "ac_balise")
card(balise, "checkpoint", "om_balise", delay=0.5)
lamp(168, F - 2, "#f2c36b", 110)
lamp(152, F - 6, "#c8a0ff", 110)
lamp(183, F - 6, "#c8a0ff", 110)

# ----------------------------------------------------------------------------------------------- 5. the clearing
card(zone(192, "ac_zone_clairiere"), "enter", "om_creature")
L.oneway(202, 209, 20, BRANCH)                              # out of reach of the shoots
marcotte = named(L.enemy("marcotte", 214, F, patrol_tiles=4, face_left=True), "ac_marcotte")
lamp(214, F - 7, "#8fe8a0", 160)
L.emitter(190, 12, 230, F, "fireflies", 1.2)
door_c = named(L.door(230, F - DOOR_H, DOOR_H), "ac_porte_c")
opens(marcotte, "killed", door_c)
card(marcotte, "killed", "om_vif", delay=1.6)             # the bar of the vif has just moved

# ----------------------------------------------------------------------------------------------- 6. the passage
named(L.power(242, 22.5, "dash", "Le Dash, prêté pour cet essai : fonce, même en l'air, et brise les murs de cristal."), "ac_tablette")
card("dash", "unlocked", "om_pouvoir", delay=0.6)
lamp(242, F - 4, "#59e3ff", 140)
L.solid(256, TOP, 258, F - DOOR_H, ROCK, deco=False)
named(L.gate(256, F - DOOR_H, 2, DOOR_H, "dash"), "ac_cristal")
lamp(257, F - 4, "#9ad7ff", 100)
card(zone(262, "ac_zone_sortie"), "enter", "om_seuil")      # past the crystal: what waits beyond the ring
named(L.exit(272, F), "ac_anneau")
lamp(272, F - 5, "#c8a0ff", 170)
L.emitter(262, 12, 284, F, "abyss_motes", 1.5)

# ----------------------------------------------------------------------------------------------- opening, end
d["intro"] = {}
d["outro"] = {"skippable": True, "letterbox": True, "steps": [
    {"type": "zoom", "duration": 1.4, "wait": False, "params": {"zoom": 1.4}},
    {"type": "camera", "duration": 1.4, "params": {"player": True}},
    {"type": "playerAnim", "duration": 1.6, "params": {"anim": "victory"}},
    {"type": "fade", "duration": 0.8, "params": {"to": 1}},   # black until the film
]}
d["metadata"] = {"generator": "tools/levelgen/outremonde_antichambre.py", "outremonde": {
    "version": 1,
    "regions": [{"id": "antichambre", "name": "L'Antichambre", "color": "#c8a0ff"}],
    "rooms": rooms,
}}

# ----------------------------------------------------------------------------------------------- what must hold
objets = json.load(open(os.path.join(ROOT, "data", "outremonde", "objets.json"), encoding="utf-8"))
catalogue = {o["id"]: o for o in objets["objets"]}
shards = [o for o in d["objects"] if o["type"] == "shard"]
assert len(shards) == 40, len(shards)
assert catalogue["bombe"]["prix"] <= 40 and catalogue["fiole"]["prix"] <= 40 < catalogue["fgivre"]["prix"], "prices changed"
ground = sum(1 for o in shards if o["rect"][1] > 21 * T)
assert ground < min(catalogue["bombe"]["prix"], catalogue["fiole"]["prix"]), "the ground alone must not pay"
assert sum(o["type"] == "om_coffre" for o in d["objects"]) == 1 and sum(o["type"] == "om_objet" for o in d["objects"]) == 1
chest = next(o for o in d["objects"] if o["type"] == "om_coffre")
for oid, n in chest["props"]["butin"]:
    assert oid == "eclat" or catalogue[oid].get("pret"), oid
assert 80 + min(catalogue["bombe"]["prix"], catalogue["fiole"]["prix"]) >= 100, "a life is won for sure"
for a, b in zip(rooms[:-1], rooms[1:]):
    assert a["rect"][0] + a["rect"][2] == b["rect"][0], "rooms side by side"
assert rooms[-1]["rect"][0] + rooms[-1]["rect"][2] == W * T
cards = [a["params"]["card"] for e in d["events"] for a in e["actions"] if a["type"] == "tutorial"]
assert cards == ["om_monde", "om_eclats", "om_coffre", "om_sac", "om_balise", "om_creature", "om_vif", "om_pouvoir", "om_seuil"], cards
ids = {o["id"] for o in d["objects"]}
for e in d["events"]:
    assert e["source"] in ids | {"level", "sac", "dash"}, e["source"]
    for a in e["actions"]:
        assert not a.get("target") or a["target"] in ids, a

out = os.path.join(ROOT, "data", "outremonde", "antichambre.json")
L.save(out)
