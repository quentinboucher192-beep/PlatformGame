#!/usr/bin/env python3
"""Builds the levels of Drakonys (version 2.156), the planet of the dragons, open once Sylvanox,
Glacior and Pyralis are completed (data/planets/drakonys.json). Platforming and speedrun first:
the calibrated rooms of the trials (challenge.py), one dragon of a type at the end of each level,
and a wild creature to tame in each one (docs/ENEMY_FORMAT.md, « Domptable »): optional, but its
room has a fast way across that only the mount takes (flight, a climb, a swim, a sprint).

  data/levels/drakonys_01.json  "Les Serres de Braise"   fire: Braise; a runner (drake_coureur)
  data/levels/drakonys_02.json  "Le Col de Givre"        ice: Givre; a climber (drake_grimpeur)
  data/levels/drakonys_03.json  "Les Pics d'Orage"       lightning: Orage; a flyer (wyverne)
  data/levels/drakonys_04.json  "La Canopée des Ronces"  plant: Ronce; a flyer (wyverne)
  data/levels/drakonys_05.json  "Le Gouffre d'Abysse"    water: Abysse; a swimmer (drake_nageur)
  data/levels/drakonys_06.json  "L'Arène des Échos draconiques" the five dragons in echoes, then the
                                                         three-headed dragon (tricephale) in the
                                                         giant arena (EXTRÊME: one life)

Every enemy is a dragon (tools/contentgen/drakonys.py). Run from the repository root after it:
  python3 tools/levelgen/drakonys.py
"""
import copy
import os

from challenge import H, HEADROOM, THEMES
from levelkit import PLANETS, ROOT, T
from stellar_core import Star, enemy_def

TYPES = ("braise", "givre", "orage", "ronce", "abysse")


def tinted(planet, tint, fill_below=None):
    """The parallax stack of `planet` under a tint of Drakonys (no new art)."""
    layers = copy.deepcopy(PLANETS[planet]["background"])
    for layer in layers:
        layer["tint"] = tint + ("c0" if layer.get("foreground") else "")
        if fill_below and "fillBelow" in layer:
            layer["fillBelow"] = fill_below
    return layers


def biome(base, **kw):
    th = dict(THEMES[base])
    th.update(kw)
    return th


def pools(main, other):
    """Every enemy of a biome is a dragonnet: its own type, sometimes a neighbour's."""
    own, near = "dragonnet_" + main, "dragonnet_" + other
    return {"ground": [own, own, near], "air": [own, near], "turret": [own]}


BIOMES = {
    "braise": biome("pyralis", id="drakonys_01", name="Les Serres de Braise", seed=15601, boss="dragon_braise",
                    light="#ffa24a", music="music/pyralis_level.ogg", bossMusic="music/pyrogyre_boss.ogg",
                    ambience="music/pyralis_ambience.ogg", ambientLight="#a06a58", backgroundColor="#160a08",
                    background=tinted("pyralis", "#ffc8a0"), **pools("braise", "orage")),
    "givre": biome("glacior", id="drakonys_02", name="Le Col de Givre", seed=15602, boss="dragon_givre",
                   light="#a8ecff", music="music/glacior_level.ogg", bossMusic="music/aurorax_boss.ogg",
                   ambience="music/glacior_ambience.ogg", ambientLight="#8ca8cc", backgroundColor="#0a1426",
                   background=tinted("glacior", "#d8e8ff"), **pools("givre", "abysse")),
    "orage": biome("glacior", id="drakonys_03", name="Les Pics d'Orage", seed=15603, boss="dragon_orage",
                   floor="snow_rock", roof="frost_metal", accent="frost_metal", hazard="acid",
                   light="#c8b4ff", music="music/aethra_level.ogg", bossMusic="music/nyxara_boss.ogg",
                   ambience="music/aethra_ambience.ogg", ambientLight="#8a88c0", backgroundColor="#0c0a1e",
                   background=tinted("aethra", "#a8b0ff"), **pools("orage", "givre")),
    "ronce": biome("sylvanox", id="drakonys_04", name="La Canopée des Ronces", seed=15604, boss="dragon_ronce",
                   light="#9cff7a", music="music/sylvanox_level.ogg", bossMusic="music/mycelia_boss.ogg",
                   ambience="music/sylvanox_ambience.ogg", ambientLight="#7a9a78", backgroundColor="#08140a",
                   background=tinted("sylvanox", "#d0ffc0"), **pools("ronce", "braise")),
    "abysse": biome("sylvanox", id="drakonys_05", name="Le Gouffre d'Abysse", seed=15605, boss="dragon_abysse",
                    floor="nebula_rock", roof="crystal", accent="ancient_metal", oneway="root_branch", hazard=None,
                    light="#5ad8ff", music="music/sylvanox_depths.ogg", bossMusic="music/kraken_boss.ogg",
                    ambience="music/sylvanox_ambience.ogg", ambientLight="#5a7aa0", backgroundColor="#04101a",
                    background=tinted("glacior", "#5a8ab0", "#0a3050"), **pools("abysse", "ronce")),
}
PRESENTATION = ("music", "bossMusic", "ambience", "ambientLight", "backgroundColor", "background")
for _key, _th in BIOMES.items():
    THEMES["drakonys_" + _key] = _th
    PLANETS["drakonys_" + _key] = {k: _th[k] for k in PRESENTATION}  # the builders name the planet after the theme
# Drakonys among the planets (levelkit.Level.planet): the first biome's presentation; each level sets its own.
PLANETS["drakonys"] = dict(PLANETS["drakonys_braise"])

MOUNT_SIGNS = {
    "drake_coureur": "Un drake coureur sauvage ! Affaiblissez-le, puis Interagir pour le monter : après un peu d'élan, il galope et bondit plus loin.",
    "drake_grimpeur": "Un drake grimpeur sauvage ! Affaiblissez-le, puis Interagir pour le monter : il s'agrippe aux parois, Haut + Droite contre la paroi pour grimper et se hisser, Saut pour s'élancer.",
    "wyverne": "Une wyverne sauvage ! Affaiblissez-la, puis Interagir pour la monter. En vol, Saut tenu bat des ailes, Bas pique ; elle plane et reprend son souffle.",
    "drake_nageur": "Un drake nageur sauvage ! Affaiblissez-le, puis Interagir pour le monter : il file sous l'eau, Saut donne un coup de queue.",
}


class Drako(Star):
    """A Builder of Drakonys: the calibrated rooms, the biome's dragons, a mount's room."""

    def __init__(self, key, seed):
        super().__init__(BIOMES[key]["id"], BIOMES[key]["name"], "drakonys_" + key, seed=seed)
        self.key = key
        self.L.planet("drakonys_" + key)
        self.L.data["planet"] = "drakonys"
        self.L.crumble_style = self.th["crumble"]

    # ------------------------------------------------------------ the mounts
    def r_pen(self, kind):
        """A wild creature waiting on a wide floor, and how to tame it."""
        x, f = self.x, self.f
        w = 20
        self.ground(x, x + w, f)
        self.L.solid(x, f - 2, x + 1, f, self.th["floor"])  # 2.168.1: a wild runner charging left fell in the lava before
        self.roof(x, x + w, f - HEADROOM)
        self.L.sign(x + 3, f, MOUNT_SIGNS[kind])
        air = enemy_def(kind).get("flying", False)
        self.L.enemy(kind, x + 13, f - (5 if air else 0), patrol_tiles=4, face_left=True)
        self.L.light(x + 13, f - 7, self.th["light"], 100, flicker=0.1)
        self.flora(x + 6, x + w, f)
        self.x = x + w

    def r_sky_chasm(self):
        """A 34-tile chasm: two shuttles that make you wait, or a wyverne flying straight over."""
        x, f = self.x, self.f
        span = 34
        self.ground(x, x + 4, f)
        self.roof(x, x + span + 28, f - HEADROOM - 4)
        self.pit(x + 4, x + 4 + span)
        self.L.moving(x + 5, f, 4, 11, 0, speed=55, wait=1.0)
        self.L.moving(x + 21, f - 2, 4, 11, 0, speed=55, wait=1.0, phase=0.5)
        self.L.shards_line(x + 8, f - 9, x + span, f - 9, 6)  # the flyer's line
        self.foe(x + 20, f - 6, "air", 4)
        # 2.168.1: 24 tiles of landing (a glide let go stops 18.4 tiles on: 230² / (2 × 90) px), 4 before
        self.ground(x + 4 + span, x + span + 28, f)
        self.x = x + span + 28

    def r_cliff(self):
        """A 20-tile wall: one-way ledges in a zigzag (double jumps), or a climber straight up the wall."""
        x, f = self.x, self.f
        w, rise = 12, 20
        top = f - rise
        self.ground(x, x + w, f)
        self.roof(x, x + w + 6, top - 10)
        for i in range(1, 5):
            y = f - 4 * i
            if i % 2:
                self.L.oneway(x + 1, x + 6, y, self.th["oneway"])
            else:
                self.L.oneway(x + 6, x + 12, y, self.th["oneway"])
            self.L.shard(x + (3.5 if i % 2 else 8.5), y - 1.5)
        self.L.oneway(x + 1, x + 6, f - 18, self.th["oneway"])
        self.foe(x + 6, f - 11, "air", 2)
        self.ground(x + w, x + w + 6, top)
        self.x, self.f = x + w + 6, top
        self.r_flat(4)

    def r_flooded(self):
        """A flooded gallery: swim 26 tiles under a low vault (a swimmer goes twice as fast)."""
        x, f = self.x, self.f
        w = 36
        self.ground(x, x + 4, f)
        self.roof(x, x + w + 4, f - HEADROOM)
        self.L.liquid(x + 4, x + w, f, f + 8, "water")  # lot E: its surface level with its banks (it overflowed them)
        self.L.solid(x + 4, f + 8, x + w, H, self.th["floor"])
        self.L.solid(x + 7, f - HEADROOM, x + w - 3, f + 2, self.th["roof"], deco=False)  # the vault comes down into the water
        for a in (12, 20, 28):
            self.L.spikes(x + a, x + a + 2, f + 8, damage=2)
        self.L.shards_line(x + 9, f + 5, x + w - 5, f + 5, 5)
        self.foe(x + 18, f + 5, "air", 3)
        self.ground(x + w, x + w + 4, f)
        self.L.sign(x + 1, f, "La galerie est noyée : plongez, puis Haut pour sortir de l'eau.")
        self.x = x + w + 4

    def r_sprint(self):
        """A long run over slabs that crumble fast (0.4 s; 0.3 before 2.168.1): a runner crosses in one sprint."""
        x, f = self.x, self.f
        self.ground(x, x + 4, f)
        span = 30
        self.roof(x, x + span + 14, f - HEADROOM)
        self.pit(x + 4, x + 4 + span)
        for i in range(6):
            self.L.crumble(x + 4 + i * 5, f, 4, delay=0.4, respawn=2.0)
        self.ground(x + 4 + span, x + span + 14, f)
        self.foe(x + 18, f - 6, "air", 4)
        self.x = x + span + 14

    # ------------------------------------------------------------ the level
    def build(self, rooms, powers, description, motto, cp_names, boss_text):
        L, d = self.L, self.L.data
        self.CP_NAMES = cp_names
        d["description"] = description
        d["difficulty"] = 4
        d["startPowers"] = list(powers)
        self.f = 40
        self.opening(motto)
        for room in rooms:
            if room == "cp":
                self.checkpoint()
            elif room.startswith("pen:"):
                self.rooms.append({"type": "pen", "x": self.x, "floor": self.f, "mount": room[4:]})
                self.r_pen(room[4:])
            elif room == "cliff":
                if self.f < 42:
                    self.r_drop()
                self.rooms.append({"type": room, "x": self.x, "floor": self.f})
                self.r_cliff()
            else:
                self.rooms_of([room])
        if self.f < 34:
            self.r_drop()
        self.checkpoint()
        boss = self.th["boss"]
        self.rooms.append({"type": "boss", "x": self.x, "floor": self.f, "boss": boss})
        bid = self.boss_arena(boss)
        L.event(bid, "bossDefeated", [{"type": "hint", "params": {"text": boss_text, "duration": 4}}], delay=1.5,
                name="Dragon vaincu")
        width = self.finish("La route des dragons continue.")
        # Speedrun first: the reference from the length, tight medals (about 2.2 s per 10 tiles plus the rooms).
        ref = int(round(width * T / 130.0 + len(rooms) * 3 + 40))
        d["timer"] = {"mode": "limited", "limit": ref * 4, "onExpire": "gameover", "referenceTime": ref,
                      "challengeMaxDeaths": 0}
        d["medals"] = {"bronze": {}, "silver": {"maxTime": int(ref * 1.6)}, "gold": {"maxTime": int(ref * 1.2)},
                       "platinum": {"maxTime": ref, "maxDeaths": 0}}
        name = d["name"]
        self.drako_cinematics(name.upper(), motto, "DRAGON VAINCU")
        d["metadata"] = {"generator": "tools/levelgen/drakonys.py", "revision": 1, "rooms": self.rooms}
        L.save(os.path.join(ROOT, "data/levels/%s.json" % d["id"]))
        return width

    def drako_cinematics(self, title, motto, victory):
        self.cinematics(title, "Drakonys", motto, victory)
        self.L.data["outro"]["steps"][2]["params"]["subtitle"] = "Drakonys — " + self.L.data["name"]


LEVELS = [
    ("braise", ["dash", "glide", "grapple", "shield"], [
        "gaps", "crumble", "cp", "pen:drake_coureur", "sprint", "rafts", "cp", "dash_gap", "movers", "vents", "cp",
        "glide", "gaps"],
     "Les serres de Drakonys fument encore : ponts de basalte, radeaux sur la lave, cheminées brûlantes. "
     "Un drake coureur file plus vite que vous ; Braisard, le dragon du feu, garde la sortie.",
     "Sur Drakonys, la route se court : le feu ne laisse pas le temps d'hésiter.",
     ["Serre I", "Serre II", "Serre III", "Nid de Braise"],
     "Braisard s'éteint dans un dernier souffle. La route s'ouvre."),
    ("givre", ["dash", "glide", "triple_jump", "grapple"], [
        "ice_slope", "frail_bridges", "cp", "pen:drake_grimpeur", "cliff", "cp", "wind", "cp", "ice_peaks",
        "frail_bridges_fast", "cp", "gaps"],
     "Un col de glace vive entre deux pics : pentes glissantes, ponts qui cèdent, couloir des vents. "
     "Un drake grimpeur escalade les parois ; Givrelle, la dragonne de glace, attend au sommet.",
     "La glace ne retient personne : grimpez, ou glissez.",
     ["Col I", "Col II", "Col III", "Col IV", "Nid de Givre"],
     "Givrelle se brise en éclats. Le col est libre."),
    ("orage", ["dash", "glide", "grapple", "triple_jump"], [
        "gaps", "updraft", "cp", "pen:wyverne", "sky_chasm", "metronome", "cp", "anchors", "glide", "cp",
        "sky_chasm"],
     "Des pics fendus par la foudre au-dessus d'un gouffre d'acide : courants ascendants, éclairs en rythme, "
     "ancrages dans le vide. Une wyverne vole par-dessus tout ; Fulgor, le dragon de la foudre, tonne au bout.",
     "Entre deux éclairs, il n'y a que le vide : volez.",
     ["Pic I", "Pic II", "Pic III", "Nid d'Orage"],
     "Fulgor se tait. Le ciel des pics s'apaise."),
    ("ronce", ["dash", "grapple", "glide", "shield"], [
        "crumble", "movers", "cp", "pen:wyverne", "sky_chasm", "grapple", "cp", "spikes", "gaps", "cp", "climb", "cp",
        "glide"],
     "Une canopée de ronces géantes au-dessus d'un marais acide : ponts qui s'effritent, branches mobiles, "
     "épines. Une wyverne y niche ; Ronceroi, le dragon des ronces, règne sur la cime.",
     "Les ronces poussent plus vite que vous ne courez : ne vous arrêtez pas.",
     ["Canopée I", "Canopée II", "Canopée III", "Canopée IV", "Nid de Ronce"],
     "Ronceroi retourne à la terre. La canopée s'ouvre."),
    ("abysse", ["dash", "glide", "grapple", "shield"], [
        "rafts", "crumble", "cp", "pen:drake_nageur", "flooded", "movers", "cp", "rafts_long", "gaps", "cp",
        "dash_gap"],
     "Un gouffre noyé sous les falaises de cristal : radeaux, galeries inondées, eaux noires. Un drake nageur "
     "file sous l'eau ; Abyssale, la dragonne des eaux, attend au fond.",
     "Le gouffre est plein d'eau noire : nagez vite, ou nagez avec lui.",
     ["Gouffre I", "Gouffre II", "Gouffre III", "Nid d'Abysse"],
     "Abyssale sombre dans les eaux noires. Le gouffre est vaincu."),
]


def arena_of_echoes():
    """The five dragons in echoes, one after the other, then the three-headed dragon in the giant arena."""
    b = Drako("orage", seed=15606)
    L, d = b.L, b.L.data
    L.data["id"] = "drakonys_06"
    L.data["name"] = "L'Arène des Échos draconiques"
    d["description"] = ("Les cinq dragons de Drakonys reviennent en échos, l'un après l'autre ; puis le Dragon "
                        "à trois têtes sort des ténèbres. Aucun soin, aucun checkpoint : une seule vie.")
    d["difficulty"] = 5
    d["extreme"] = True
    d["bossMusic"] = "music/pyrrhax_boss.ogg"
    b.f = 40
    b.opening("L'Arène des Échos draconiques : cinq dragons à la suite, puis le Dragon à trois têtes. "
              "Ni soin ni checkpoint, une seule vie. Choisissez vos quatre pouvoirs.")
    b.tablets(["time_slow", "plasma_bomb", "impulse", "ground_pound", "triple_jump", "charge_shot"])
    for n, key in enumerate(TYPES, start=1):
        b.use("drakonys_" + key)
        boss = "echo_" + BIOMES[key]["boss"]
        b.zone_sign("Écho %d / 5 : %s." % (n, enemy_def(boss.replace("echo_", "", 1))["name"]))  # the dragon, not « Écho : … » twice
        b.rooms.append({"type": "echo", "x": b.x, "floor": b.f, "boss": boss})
        b.boss_arena(boss, health=False)
        b.ground(b.x, b.x + 6, b.f)
        b.roof(b.x, b.x + 6, b.f - HEADROOM)
        L.orb("energy_orb", b.x + 3, b.f - 1.5)
        b.x += 6
    b.use("drakonys_orage")
    b.zone_sign("Les ténèbres s'ouvrent : %s." % enemy_def("tricephale")["name"])
    b.rooms.append({"type": "giga", "x": b.x, "floor": b.f, "boss": "tricephale"})
    b.giant_arena("tricephale", music="music/pyrrhax_boss.ogg")
    width = b.finish("Les échos de Drakonys se sont tus.")
    ref = 5 * 75 + 240
    d["timer"] = {"mode": "challenge", "limit": 3600, "onExpire": "gameover", "referenceTime": ref, "challengeMaxDeaths": 0}
    d["medals"] = {"bronze": {}, "silver": {"maxTime": int(ref * 1.6)}, "gold": {"maxTime": int(ref * 1.2)},
                   "platinum": {"maxTime": ref, "maxDeaths": 0}}
    b.drako_cinematics("L'ARÈNE DES ÉCHOS", "Cinq dragons, puis trois têtes. Une seule vie.", "ÉCHOS VAINCUS")
    d["metadata"] = {"generator": "tools/levelgen/drakonys.py", "revision": 1, "rooms": b.rooms, "noHealing": True}
    L.save(os.path.join(ROOT, "data/levels/drakonys_06.json"))
    return width


def main():
    for key, powers, rooms, description, motto, cps, won in LEVELS:
        b = Drako(key, BIOMES[key]["seed"])
        b.build(rooms, powers, description, motto, cps, won)
    arena_of_echoes()


if __name__ == "__main__":
    main()
