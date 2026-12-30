#!/usr/bin/env python3
"""Drakonys, la planète des dragons (version 2.155) : ses créatures (data/enemies/*.json).

Leurs planches viennent de tools/assetgen/characters/drakonys_sheets.py (animations/<id>.json), leurs
parties de coup de tools/assetgen/hitparts.py (profil « rig », RIGS « drakonys:<id> »).

* cinq dragonnets, un par type, ennemis ordinaires (12x12) : dragonnet_braise (feu), dragonnet_givre
  (glace), dragonnet_orage (foudre), dragonnet_ronce (plante), dragonnet_abysse (eau) ;
* quatre montures à apprivoiser (le bloc `mount`, lu par le jeu à partir de 2.155) : drake_coureur
  (coureur : rapide, charge et morsure), wyverne (volante : franchit les gouffres), drake_grimpeur
  (grimpe aux murs), drake_nageur (nage vite) ;
* cinq dragons mini-boss, trois phases chacun, un par type : dragon_braise, dragon_givre,
  dragon_orage, dragon_ronce, dragon_abysse (jamais apprivoisables) ;
* le gigaboss, le Tricéphale : un dragon des ténèbres à trois têtes, huit phases (une tous les 12,5 %
  de ses PV) sur le modèle de Pyrrhax, en vol, avec les attaques du dragon (game/enemies/DragonAttacks :
  piqué, atterrissage, nuée, rafale), des rayons, des tirs à tête chercheuse et des spirales. Chaque
  tête est un point faible, le corps est normal, les ailes sont blindées. Son arène (celle de
  Pyrrhax, tools/levelgen/stellar_core.py Star.giant_arena) réagit aux phases 3, 5, 7 et 8 ;
* un écho de chaque dragon et du Tricéphale pour l'Arène des Échos (echo_<id> : variantOf, teinte).

Les origines des tirs (`origin`, pixels du dessin depuis les pieds) sont les gueules des images
d'attaque de leurs planches (Miniboss.snout, Gigaboss.mouths).
Run from the repository root:  python3 tools/contentgen/drakonys.py
"""
import copy
import json
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bosses import _atk  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DATA = os.path.join(ROOT, "data", "enemies")

CLASSIC = ("telegraph", "attack")            # il se cabre, puis mord ou crache (`fire` à l'image 1)
SPECIAL = ("telegraph_special", "special")   # il inspire, puis souffle
RAISE = ("telegraph_special", "summon")      # il inspire, puis rugit vers le ciel
ROAR = ("summon", "summon")
RUN = ("telegraph", "move")                  # une ruée : il court pendant l'attaque
FIRE = dict(hitEffect="fire_burst")
ICE = dict(hitEffect="ice_burst", slow=0.5, slowDuration=1.4)
NO_POWERS = {"teleport": {"enabled": False}, "defend": {"enabled": False}, "reinforcements": {"enabled": False}}
ECHO_TINT = "#a894ff"


def enemy(id, name, desc, family, size, hp, attacks, *, flying=False, movement="patrol", reaction="chase", speed=50,
          chase=1.4, contact=1, knockback=0.2, detect=220, attack_range=200, lose=420, preferred=110, hop=0,
          scale=1.0, mult=None, score=300, drops=None, light="#ffffff", radius=48, sounds=None, los=True):
    return {
        "format": "cosmic.enemy", "id": id, "name": name, "description": desc, "family": family,
        "animation": f"animations/{id}.json", "size": size, "scale": scale, "hp": hp, "contactDamage": contact,
        "speed": speed, "chaseSpeedMultiplier": chase, "flying": flying, "knockbackResist": knockback,
        "detectionRange": detect, "attackRange": attack_range, "loseRange": lose, "needsLineOfSight": los,
        "movement": movement, "reaction": reaction, "fleeHealthRatio": 0, "preferredDistance": preferred,
        "hopVelocity": hop, "attacks": attacks, "powers": copy.deepcopy(NO_POWERS), "damageMultipliers": mult or {},
        "rewards": {"score": score, "drops": drops if drops is not None else [{"type": "energy_orb", "chance": 0.5}]},
        "light": {"color": light, "radius": radius},
        "sounds": sounds or {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/enemy_death.wav",
                             "alert": "sounds/enemy_alert.wav"},
    }


# ====================================================================== les dragonnets
DRAGONLET_MOUTH = [13, -9]  # la gueule à l'image du tir (32x24, pivot [16, 22])


def dragonnets():
    o = DRAGONLET_MOUTH
    bite = dict(lungeSpeed=230, minRange=0, knockback=200)
    kinds = [
        ("braise", "Dragonnet de braise", "#ff9a5a",
         "Un petit dragon des volcans de Drakonys. Il crache des boules de feu et fond sur sa proie.",
         [_atk("crachat", "Crachat de braise", "projectile", 1, 220, 0.6, 0.2, 0.5, 2.2, *CLASSIC, projectile="fireball",
               projectileSpeed=150, origin=o, sound="sounds/fireball.wav", **FIRE),
          _atk("morsure", "Morsure ardente", "lunge", 1, 70, 0.5, 0.35, 0.6, 3.0, *CLASSIC, **bite)]),
        ("givre", "Dragonnet de givre", "#7ff6ff",
         "Un petit dragon des glaciers. Ses éclats de givre ralentissent qui les reçoit.",
         [_atk("eclats", "Éclats de givre", "spread", 1, 220, 0.65, 0.2, 0.5, 2.6, *CLASSIC, projectile="ice_shard",
               projectileSpeed=170, count=3, spread=14, origin=o, sound="sounds/freeze.wav", **ICE),
          _atk("morsure", "Morsure gelée", "lunge", 1, 70, 0.5, 0.35, 0.6, 3.2, *CLASSIC, slow=0.5, slowDuration=1.2,
               **bite)]),
        ("orage", "Dragonnet d'orage", "#ffe85a",
         "Un petit dragon des pics foudroyés. Il lance des étincelles rapides et fond comme l'éclair.",
         [_atk("etincelle", "Étincelle", "projectile", 1, 240, 0.45, 0.2, 0.45, 1.8, *CLASSIC, projectile="solar_bolt",
               projectileSpeed=260, origin=o, hitEffect="charge_spark", sound="sounds/enemy_shoot.wav"),
          _atk("eclair", "Bond de l'éclair", "lunge", 1, 110, 0.4, 0.3, 0.6, 2.8, *CLASSIC, lungeSpeed=360, minRange=0,
               knockback=240)]),
        ("ronce", "Dragonnet de ronce", "#a8e05a",
         "Un petit dragon des canopées. Ses spores laissent une traînée de poison qui alourdit les sauts.",
         [_atk("spore", "Spore épineuse", "arc", 1, 220, 0.6, 0.2, 0.5, 2.6, *CLASSIC, projectile="spore",
               projectileSpeed=150, gravity=380, origin=o, trail="poison", hitEffect="acid_burst",
               sound="sounds/spore_spit.wav"),
          _atk("morsure", "Morsure de ronce", "lunge", 1, 70, 0.5, 0.35, 0.6, 3.0, *CLASSIC, **bite)]),
        ("abysse", "Dragonnet des abysses", "#5ab4ff",
         "Un petit dragon des grands fonds. Ses bulles ondulent dans l'air et ralentissent qui les touche.",
         [_atk("bulle", "Bulle des abysses", "projectile", 1, 220, 0.6, 0.2, 0.5, 2.4, *CLASSIC, projectile="bubble",
               projectileSpeed=120, wave=10, waveFrequency=2, origin=o, slow=0.6, slowDuration=1.0,
               hitEffect="splash_water"),
          _atk("morsure", "Morsure des abysses", "lunge", 1, 70, 0.5, 0.35, 0.6, 3.0, *CLASSIC, **bite)]),
    ]
    return [enemy("dragonnet_" + k, name, desc, "flying", [12, 12], 6, atks, flying=True, movement="fly",
                  reaction="keepDistance", speed=58, chase=1.3, detect=240, attack_range=220, lose=480, preferred=110,
                  light=light, score=340, mult={"wave": 1.2})
            for k, name, light, desc, atks in kinds]


# ====================================================================== les montures
def mount_attack(name, kind, damage, stamina, cooldown, range, **kw):
    a = {"name": name, "kind": kind, "damage": damage, "stamina": stamina, "cooldown": cooldown, "range": range}
    a.update(kw)
    return a


def mounts():
    """Montures : sauvages, ce sont des ennemis ; apprivoisées (PV sous `tameRatio`), Nova les monte.
    `seat` : la hauteur de la selle, part de la hauteur de leur boîte depuis leurs pieds."""
    bite = dict(count=1, spread=0, effect="hit_spark", sound="sounds/slash_hit.wav")
    out = []
    w = enemy("wyverne", "Wyverne",
              "Un mini-dragon des falaises de Drakonys. Apprivoisée, elle porte Nova d'un battement d'ailes "
              "au-dessus des gouffres.", "flying", [32, 24], 10,
              [_atk("crachat", "Crachat de braise", "projectile", 1, 240, 0.6, 0.2, 0.5, 2.4, *CLASSIC,
                    projectile="ember", projectileSpeed=180, origin=[37, -28], sound="sounds/fireball.wav", **FIRE),
               _atk("pique", "Piqué", "lunge", 1, 120, 0.5, 0.4, 0.6, 3.0, *CLASSIC, lungeSpeed=300, minRange=20,
                    knockback=220)],
              flying=True, movement="fly", reaction="keepDistance", speed=70, detect=240, attack_range=240,
              preferred=120, light="#ffb070", score=600)
    w["mount"] = {"kind": "flyer", "tameRatio": 0.35, "hp": 6, "stamina": 120, "staminaRegen": 30,
                  "effortCost": 25, "effortSpeed": 140, "speed": 1.25, "jump": 1.1, "seat": 0.79,
                  "attacks": [mount_attack("Crachat de braise", "breath", 2, 15, 0.6, 260, count=1, spread=0, speed=320,
                                           projectile="ember", effect="fire_burst", sound="sounds/fireball.wav",
                                           fire=True),  # simulation 52: it melts the melting crystals
                              mount_attack("Morsure", "bite", 2, 5, 0.4, 26, **bite)]}
    out.append(w)
    c = enemy("drake_coureur", "Drake coureur",
              "Un drake bipède des plaines de Drakonys, plus rapide que le vent. Apprivoisé, il charge et mord.",
              "fast", [28, 38], 12,
              [_atk("ruee", "Ruée", "charge", 1, 260, 0.6, 1.2, 0.7, 3.2, "telegraph", "run", lungeSpeed=300, minRange=40,
                    knockback=260),
               _atk("morsure", "Morsure", "melee", 1, 34, 0.4, 0.2, 0.5, 1.6, *CLASSIC, knockback=200)],
              speed=95, chase=1.6, knockback=0.3, detect=220, attack_range=180, preferred=40, score=650)
    c["light"] = {}  # ni lueur ni flamme : un coureur des plaines
    c["mount"] = {"kind": "runner", "tameRatio": 0.35, "hp": 6, "stamina": 100, "staminaRegen": 35,
                  "effortCost": 30, "effortSpeed": 170, "speed": 1.6, "jump": 1.35, "seat": 0.84,
                  "attacks": [mount_attack("Ruée", "charge", 3, 30, 1.5, 140, count=1, spread=0, speed=420,
                                           effect="dash_burst", sound="sounds/dash.wav"),
                              mount_attack("Morsure", "bite", 2, 5, 0.35, 26, **bite),
                              mount_attack("Piétinement", "stomp", 2, 20, 1.2, 48, count=1, spread=0,
                                           effect="slam_dust", sound="sounds/golem_slam.wav")]}
    out.append(c)
    g = enemy("drake_grimpeur", "Drake grimpeur",
              "Un drake-gecko des falaises de ronces. Ses doigts en ventouses tiennent aux murs et aux plafonds : "
              "apprivoisé, il y emmène Nova.", "ground", [40, 18], 11,
              [_atk("glu", "Crachat gluant", "projectile", 1, 200, 0.6, 0.2, 0.5, 2.6, *CLASSIC, projectile="sticky_glob",
                    projectileSpeed=150, origin=[34, -11], slow=0.6, slowDuration=1.2, hitEffect="web_burst",
                    sound="sounds/spore_spit.wav"),
               _atk("morsure", "Morsure", "melee", 1, 30, 0.4, 0.2, 0.5, 1.6, *CLASSIC, knockback=180)],
              speed=48, chase=1.5, detect=200, attack_range=200, preferred=60, score=600)
    g["light"] = {}
    g["mount"] = {"kind": "climber", "tameRatio": 0.35, "hp": 6, "stamina": 110, "staminaRegen": 35,
                  "effortCost": 20, "effortSpeed": 150, "speed": 1.15, "jump": 1.05, "seat": 0.92,
                  "attacks": [mount_attack("Morsure", "bite", 2, 5, 0.35, 26, **bite),
                              mount_attack("Crachat gluant", "breath", 1, 15, 0.8, 220, count=1, spread=0, speed=260,
                                           projectile="sticky_glob", effect="web_burst",
                                           sound="sounds/spore_spit.wav")]}
    out.append(g)
    n = enemy("drake_nageur", "Drake nageur",
              "Un petit serpent de mer des lagons de Drakonys. Apprivoisé, il file sous l'eau avec Nova sur le dos.",
              "ground", [40, 28], 11,
              [_atk("bulles", "Jet de bulles", "spread", 1, 220, 0.6, 0.2, 0.5, 2.6, *CLASSIC, projectile="bubble",
                    projectileSpeed=140, count=3, spread=12, origin=[40, -29], hitEffect="splash_water"),
               _atk("morsure", "Morsure", "melee", 1, 32, 0.4, 0.2, 0.5, 1.6, *CLASSIC, knockback=180)],
              speed=44, chase=1.5, detect=200, attack_range=220, preferred=70, light="#7ad8ff", score=600)
    n["mount"] = {"kind": "swimmer", "tameRatio": 0.35, "hp": 6, "stamina": 100, "staminaRegen": 35,
                  "effortCost": 10, "effortSpeed": 260, "speed": 1.0, "jump": 1.0, "seat": 0.54,
                  "attacks": [mount_attack("Jet de bulles", "breath", 1, 12, 0.6, 240, count=3, spread=12, speed=280,
                                           projectile="bubble", effect="splash_water", sound="sounds/story_bubbles.wav"),
                              mount_attack("Plongeon", "charge", 2, 25, 1.4, 160, count=1, spread=0, speed=480,
                                           effect="splash_water", sound="sounds/dash.wav"),
                              mount_attack("Morsure", "bite", 2, 5, 0.35, 26, **bite)]}
    out.append(n)
    return out


# ====================================================================== les dragons mini-boss
# Les gueules (sprite, depuis les pieds) : à l'image du tir (attack), du souffle (special), du rugissement.
MOUTHS = {
    "dragon_braise": ([63, -68], [59, -69], [54, -87]),
    "dragon_givre": ([46, -65], [41, -66], [37, -82]),
    "dragon_orage": ([65, -35], [61, -36], [60, -54]),
    "dragon_ronce": ([63, -59], [58, -60], [55, -76]),
    "dragon_abysse": ([61, -52], [56, -54], [54, -71]),
}
BOX = {"dragon_braise": (60, 60), "dragon_givre": (48, 64), "dragon_orage": (48, 42), "dragon_ronce": (56, 48),
       "dragon_abysse": (48, 46)}  # la boîte des planches (pixels du dessin), × l'échelle 1.25 en jeu
SCALE = 1.25


def phase(name, threshold, attacks, speed=1.0, cooldown=1.0, text="", summon=False, combo=1, telegraph=1.0, **kw):
    p = {"name": name, "hpThreshold": threshold, "attacks": attacks, "speedMultiplier": speed,
         "cooldownMultiplier": cooldown, "combo": combo, "telegraphMultiplier": telegraph}
    if text:
        p["enterText"] = text
    if summon:
        p["summonOnEnter"] = True
    p.update(kw)
    return p


def miniboss(id, name, title, desc, hp, attacks, phases, parts, *, flying=False, movement="guard", reaction="chase",
             speed=40, preferred=150, light="#ffffff", roar="sounds/boss_roar.wav", mult=None, icon="portrait"):
    w, h = BOX[id]
    d = enemy(id, name, desc, "miniboss", [round(w * SCALE), round(h * SCALE)], hp, attacks, flying=flying,
              movement=movement, reaction=reaction, speed=speed, chase=1.25, contact=2, knockback=1, detect=420,
              attack_range=420, lose=2400, preferred=preferred, scale=SCALE, mult=mult, score=7000,
              drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}], light=light,
              radius=120, sounds={"hurt": "sounds/enemy_hurt.wav", "death": roar, "alert": roar}, los=False)
    d["boss"] = {"title": title, "phases": phases, "barIcon": icon, "enrageTime": 75}  # a fight that drags on enrages it
    d["parts"] = {"profile": "rig", "roles": parts}
    d["partsFromVersion"] = 17
    return d


def summon(kind, name):
    return _atk("appel", name, "summon", 0, 600, 0.9, 0.4, 0.8, 12, *ROAR, summonId="dragonnet_" + kind, summonCount=2,
                maxSummoned=3)


def dragon_braise():
    atk, sp, _ = MOUTHS["dragon_braise"]
    attacks = [
        _atk("crachat", "Crachat de braises", "spread", 1, 460, 0.7, 0.25, 0.6, 2.6, *CLASSIC, projectile="fireball",
             projectileSpeed=210, count=3, spread=14, origin=atk, sound="sounds/fireball.wav", **FIRE),
        _atk("ruee", "Ruée de lave", "charge", 2, 440, 0.8, 1.8, 1.0, 4.0, *RUN, lungeSpeed=280, minRange=70,
             knockback=280),
        _atk("souffle", "Souffle de forge", "laser", 2, 380, 1.0, 1.5, 1.0, 5.5, *SPECIAL, laserLength=360,
             sweepDegrees=70, origin=sp, color="#ff8a3d", beamTexture="flame", beamWidth=20),
        _atk("geysers", "Geysers de lave", "eruption", 2, 480, 1.0, 0.3, 0.9, 4.5, *RAISE, projectile="fireball",
             projectileSpeed=420, count=5, spread=58, gravity=700, warningEffect="eruption_warning_fire",
             eruptionEffect="eruption_fire", **FIRE),
        _atk("scories", "Pluie de scories", "rain", 1, 520, 0.9, 0.3, 0.8, 4.2, *RAISE, projectile="magma_glob",
             projectileSpeed=180, count=6, spread=50, gravity=260, rainHeight=260, **FIRE),
        summon("braise", "Couvée de braise"),
    ]
    phases = [
        phase("Braises", 1.0, ["crachat", "ruee", "souffle", "geysers"], 1.0, 0.85),  # the geysers find a player perched out of reach
        phase("Coulée", 0.66, ["crachat", "ruee", "geysers", "appel"], 1.1, 0.9, "Braisard appelle sa couvée !", True),
        phase("Brasier", 0.33, ["scories", "souffle", "ruee", "geysers", "crachat"], 1.2, 0.8,
              "La crinière de Braisard s'embrase !", combo=2, telegraph=0.85),
    ]
    parts = {"tête": {"role": "weak", "damage": 2, "hurtDuring": ["ruee"]}, "cou": {"role": "normal", "damage": 1},
             "corps": {"role": "normal", "damage": 1}, "pattes": {"role": "normal", "damage": 1},
             "ailes": {"role": "normal", "damage": 1}, "queue": {"role": "armour", "damage": 0.5},
             "flammes": {"role": "hurt"}}
    return miniboss("dragon_braise", "Braisard", "BRAISARD, LE DRAGON DE LA FORGE",
                    "Un dragon de feu dressé et fier, à la crinière de flammes vivantes. Ses écailles sombres se "
                    "fendent de lave ; il fonce sur sa proie et crache le feu de la forge.", 140, attacks, phases, parts, speed=44, light="#ff8a3d",
                    roar="sounds/boss_roar_fire.wav", mult={"ground_pound": 1.2, "charge_shot": 1.2}, icon="flame")


def dragon_givre():
    atk, sp, _ = MOUTHS["dragon_givre"]
    attacks = [
        _atk("eclats", "Éclats de givre", "spread", 1, 460, 0.7, 0.25, 0.6, 2.6, *CLASSIC, projectile="ice_shard",
             projectileSpeed=210, count=5, spread=12, origin=atk, sound="sounds/freeze.wav", **ICE),
        _atk("orbes", "Orbes de givre", "arc", 1, 440, 0.8, 0.25, 0.7, 3.0, *CLASSIC, projectile="frost_orb",
             projectileSpeed=160, count=3, spread=22, gravity=420, origin=atk, projectileRadius=6, **ICE),
        _atk("pics", "Pics de glace", "eruption", 2, 480, 1.0, 0.3, 0.8, 4.2, *RAISE, projectile="ice_shard",
             projectileSpeed=420, count=5, spread=58, gravity=700, warningEffect="eruption_warning_ice",
             eruptionEffect="eruption_ice", **ICE),
        _atk("souffle", "Souffle glacial", "laser", 2, 420, 1.1, 1.5, 1.0, 5.5, *SPECIAL, laserLength=400,
             sweepDegrees=80, origin=sp, color="#7ff6ff", beamTexture="frost", beamWidth=18, slow=0.5,
             slowDuration=1.6),
        _atk("sol", "Sol de givre", "frost_floor", 0, 520, 0.9, 0.3, 0.8, 9.0, *RAISE, duration=4.0, grip=0.35),
        _atk("grele", "Grêle de cristaux", "rain", 1, 520, 1.0, 0.3, 0.8, 4.0, *RAISE, projectile="ice_shard",
             projectileSpeed=180, count=7, spread=48, gravity=260, rainHeight=260, **ICE),
        summon("givre", "Couvée de givre"),
    ]
    phases = [
        phase("Statue de givre", 1.0, ["eclats", "orbes", "pics"]),
        phase("Gel", 0.66, ["eclats", "souffle", "sol", "appel"], 1.0, 0.9, "Givrelle appelle sa couvée !", True),
        phase("Blizzard", 0.33, ["grele", "souffle", "pics", "sol", "eclats"], 1.0, 0.8,
              "Givrelle déchaîne le blizzard !", combo=2, telegraph=0.85),
    ]
    parts = {"tête": {"role": "weak", "damage": 2}, "cou": {"role": "normal", "damage": 1},
             "corps": {"role": "normal", "damage": 1}, "pattes": {"role": "normal", "damage": 1},
             "ailes": {"role": "armour", "damage": 0.5}, "queue": {"role": "armour", "damage": 0.5}}
    return miniboss("dragon_givre", "Givrelle", "GIVRELLE, LA SENTINELLE DE CRISTAL",
                    "Une dragonne de glace assise comme une statue, les ailes repliées en manteau de givre. Son souffle "
                    "fige le sol et le sang.", 150, attacks, phases, parts, movement="stationary", speed=0,
                    light="#7ff6ff", roar="sounds/boss_roar_ice.wav", mult={"charge_shot": 1.2, "wave": 1.2},
                    icon="snowflake")


def dragon_orage():
    atk, sp, roar = MOUTHS["dragon_orage"]
    bolt = dict(projectile="solar_bolt", hitEffect="charge_spark")
    attacks = [
        _atk("etincelles", "Salve d'étincelles", "spread", 1, 460, 0.6, 0.25, 0.6, 2.4, *CLASSIC, projectileSpeed=260,
             count=4, spread=16, origin=atk, sound="sounds/enemy_shoot.wav", **bolt),
        _atk("pique", "Piqué de l'éclair", "dive", 2, 900, 0.7, 0.2, 0.6, 3.4, *CLASSIC, lungeSpeed=700, count=1,
             radius=220, burstInterval=0.6, lead=0.6, knockback=320),
        _atk("rayon", "Rayon d'orage", "laser", 2, 420, 1.0, 1.4, 1.0, 5.5, *SPECIAL, laserLength=420,
             sweepDegrees=100, origin=sp, color="#fff27a", beamTexture="plasma", beamWidth=16),
        _atk("foudre", "Foudre", "rain", 1, 540, 0.9, 0.3, 0.8, 4.0, *RAISE, projectileSpeed=320, count=5, spread=44,
             gravity=600, rainHeight=300, stagger=0.12, lead=0.6, **bolt),
        _atk("onde", "Onde électrique", "ring", 2, 700, 0.8, 0.2, 0.7, 5.0, *SPECIAL, projectileSpeed=190, spread=54,
             radius=600, knockback=220),
        _atk("boules", "Boules d'éclair", "projectile", 1, 600, 0.6, 0.25, 0.5, 3.4, *CLASSIC, projectile="wave_orb",
             projectileSpeed=150, count=3, spread=30, homing=2.0, homingTime=1.6, origin=atk, hitEffect="charge_spark"),
        summon("orage", "Couvée d'orage"),
    ]
    phases = [
        phase("Nuée", 1.0, ["etincelles", "pique", "rayon"]),
        phase("Tonnerre", 0.66, ["foudre", "pique", "onde", "appel"], 1.1, 0.9, "Fulgor appelle sa couvée !", True),
        phase("Tempête", 0.33, ["foudre", "rayon", "boules", "pique", "onde"], 1.2, 0.8, "Fulgor déchaîne la tempête !",
              combo=2, telegraph=0.85),
    ]
    parts = {"tête": {"role": "weak", "damage": 2, "hurtDuring": ["pique"]}, "cou": {"role": "normal", "damage": 1},
             "corps": {"role": "normal", "damage": 1, "hurtDuring": ["pique"]},
             "ailes": {"role": "normal", "damage": 1}, "pattes": {"role": "normal", "damage": 1},
             "queue": {"role": "armour", "damage": 0.5}}
    return miniboss("dragon_orage", "Fulgor", "FULGOR, LE DRAGON DES ORAGES",
                    "Un dragon jaune rayé de nuit qui vit dans les nuages d'orage. Ses ailes crépitent et il fond sur "
                    "sa proie comme la foudre.", 140, attacks, phases, parts, flying=True, movement="fly",
                    reaction="keepDistance", speed=62, preferred=170, light="#fff27a", roar="sounds/wyrm_roar.wav",
                    mult={"charge_shot": 1.25})


def dragon_ronce():
    atk, sp, _ = MOUTHS["dragon_ronce"]
    attacks = [
        _atk("spores", "Salve de spores", "arc", 1, 440, 0.8, 0.25, 0.7, 3.0, *CLASSIC, projectile="spore_big",
             projectileSpeed=160, count=3, spread=22, gravity=420, origin=atk, projectileRadius=6, trail="poison",
             hitEffect="acid_burst", sound="sounds/spore_spit.wav"),
        _atk("ronces", "Ronces jaillissantes", "eruption", 2, 460, 1.0, 0.3, 0.8, 4.2, *RAISE, projectile="spore",
             projectileSpeed=380, count=4, spread=64, gravity=700, warningEffect="eruption_warning_spore",
             eruptionEffect="eruption_spore"),
        _atk("racine", "Racine traqueuse", "tracker", 2, 520, 0.8, 0.2, 0.6, 4.5, *RAISE, projectile="root_spike",
             projectileSpeed=140, duration=2.6, hitEffect="acid_burst", knockback=240),
        _atk("cage", "Cage de ronces", "cage", 1, 420, 1.0, 0.3, 0.8, 9.0, *RAISE, duration=3.0),
        _atk("souffle", "Souffle de pollen", "laser", 2, 400, 1.0, 1.4, 1.0, 5.5, *SPECIAL, laserLength=380,
             sweepDegrees=60, origin=sp, color="#c6ff6a", beamTexture="thorn", beamWidth=18),
        _atk("pollen", "Pluie de pollen", "rain", 1, 520, 0.9, 0.3, 0.8, 4.0, *RAISE, projectile="pollen",
             projectileSpeed=160, count=7, spread=50, gravity=220, rainHeight=260, hitEffect="spores"),
        summon("ronce", "Couvée de ronce"),
    ]
    phases = [
        phase("Floraison", 1.0, ["spores", "ronces", "souffle"]),
        phase("Épines", 0.66, ["spores", "racine", "cage", "appel"], 1.1, 0.9, "Ronceroi appelle sa couvée !", True),
        phase("Jungle", 0.33, ["pollen", "ronces", "racine", "cage", "souffle"], 1.2, 0.8,
              "La jungle de Ronceroi se referme !", combo=2, telegraph=0.85),
    ]
    parts = {"tête": {"role": "weak", "damage": 2}, "cou": {"role": "normal", "damage": 1},
             "corps": {"role": "normal", "damage": 1}, "pattes": {"role": "normal", "damage": 1},
             "ailes": {"role": "normal", "damage": 1}, "queue": {"role": "armour", "damage": 0.5},
             "buisson": {"role": "hurt"}}
    return miniboss("dragon_ronce", "Ronceroi", "RONCEROI, LE DRAGON DES RONCES",
                    "Un dragon au long cou dont le dos est un buisson d'épines en fleurs. Ses racines traquent sa proie "
                    "et ses spores empoisonnent l'air.", 150, attacks, phases, parts, speed=34, light="#b4ff6a",
                    mult={"charge_shot": 1.2, "wave": 1.2})


def dragon_abysse():
    atk, sp, _ = MOUTHS["dragon_abysse"]
    attacks = [
        _atk("bulles", "Salve de bulles", "spread", 1, 460, 0.7, 0.25, 0.6, 2.6, *CLASSIC, projectile="bubble",
             projectileSpeed=150, count=4, spread=14, wave=8, origin=atk, slow=0.6, slowDuration=1.0,
             hitEffect="splash_water"),
        _atk("orbes", "Orbes des grands fonds", "projectile", 1, 600, 0.6, 0.25, 0.5, 3.4, *CLASSIC,
             projectile="wave_orb", projectileSpeed=140, count=3, spread=30, homing=1.8, homingTime=1.6, origin=atk,
             hitEffect="splash_water"),
        _atk("plongee", "Plongée", "dive", 2, 900, 0.7, 0.2, 0.6, 3.6, *CLASSIC, lungeSpeed=640, count=1, radius=220,
             burstInterval=0.6, lead=0.6, knockback=320),
        _atk("jet", "Jet des abysses", "laser", 2, 420, 1.0, 1.4, 1.0, 5.5, *SPECIAL, laserLength=420,
             sweepDegrees=90, origin=sp, color="#5ab4ff", beamTexture="plasma", beamWidth=18, slow=0.6,
             slowDuration=1.2),
        _atk("tourbillon", "Tourbillon", "vortex", 2, 700, 0.8, 0.2, 0.7, 7.0, *RAISE, pull=100, duration=2.4,
             knockback=260),
        _atk("maree", "Marée noire", "flood", 2, 2000, 1.2, 0.5, 0.6, 11.0, *RAISE, duration=4.5, height=150,
             look="tide"),
        summon("abysse", "Couvée des abysses"),
    ]
    phases = [
        phase("Courant", 1.0, ["bulles", "orbes", "plongee"]),
        phase("Remous", 0.66, ["bulles", "tourbillon", "jet", "appel"], 1.1, 0.9, "Abyssale appelle sa couvée !", True),
        phase("Grand fond", 0.33, ["maree", "jet", "orbes", "plongee", "tourbillon"], 1.2, 0.8,
              "Les eaux noires montent !", combo=2, telegraph=0.85),
    ]
    parts = {"tête": {"role": "weak", "damage": 2, "hurtDuring": ["plongee"]},
             "corps": {"role": "normal", "damage": 1, "hurtDuring": ["plongee"]},
             "nageoires": {"role": "normal", "damage": 1}}
    return miniboss("dragon_abysse", "Abyssale", "ABYSSALE, LE DRAGON DES PROFONDEURS",
                    "Un dragon des mers au long corps de serpent, frangé de nageoires, qui nage dans l'air. Ses "
                    "taches luisent dans le noir, et les eaux sombres montent à son appel.", 145, attacks, phases, parts, flying=True, movement="fly",
                    reaction="keepDistance", speed=56, preferred=160, light="#5ab4ff", roar="sounds/wyrm_roar.wav",
                    mult={"charge_shot": 1.25})


# ====================================================================== le Tricéphale (gigaboss)
CROWN = [77, -114]     # la gueule de la tête couronnée quand elle frappe (sprite, depuis les pieds)
SERPENT = [113, -19]   # celle de la tête serpent
CENTRAL = [113, -64]   # celle de la tête centrale pendant son souffle
HEADS2 = ("telegraph", "attack")                 # les têtes couronnée et serpent se cabrent puis frappent
BREATH = ("telegraph_special", "special")        # la tête centrale inspire puis souffle
DIVE = ("telegraph_dive", "dive")                # il se cabre, replie les ailes et pique
PERCH = ("telegraph_special", "perch")           # il se pose et souffle à ras de terre
GIGA_LIGHTS = ["#b583ff", "#9dff3a", "#d07aff", "#8a7aff", "#ff5a8e", "#ff86b0", "#ffd06a", "#f492ff"]
BROOD = [("braise", "Couvée de braise"), ("givre", "Couvée de givre"), ("orage", "Couvée d'orage"),
         ("ronce", "Couvée de ronce"), ("abysse", "Couvée des abysses")]


def tricephale_attacks():
    void = dict(projectile="void_star", hitEffect="abyss_motes")
    venom = dict(projectile="acid_glob", hitEffect="acid_burst")
    out = [
        # la tête couronnée : les sorts
        _atk("orbes", "Orbes du vide", "projectile", 1, 1000, 0.55, 0.25, 0.45, 3.2, *HEADS2, projectileSpeed=150,
             count=3, spread=26, homing=2.2, homingTime=1.6, origin=CROWN, **void),
        _atk("etoiles", "Pluie d'étoiles noires", "rain", 1, 1200, 0.7, 0.3, 0.5, 3.4, *HEADS2, projectileSpeed=230,
             count=10, spread=44, gravity=260, rainHeight=360, lead=0.8, **void),
        _atk("spirale", "Spirale du vide", "spiral", 1, 1000, 0.7, 0.2, 0.5, 4.5, *BREATH, projectileSpeed=130,
             arms=3, spread=14, burstInterval=0.12, duration=3.5, **void),
        _atk("couronne", "Couronne d'ombre", "orbit", 2, 400, 0.75, 0.2, 0.5, 5.0, *HEADS2, projectile="void_star",
             projectileRadius=8, count=8, radius=170, spread=95, duration=3.0, knockback=220),
        _atk("nuees", "Nuées d'encre", "cloud_shot", 1, 1300, 0.7, 0.3, 0.5, 5.0, *HEADS2, projectile="void_star",
             projectileSpeed=320, gravity=520, count=3, spread=110, radius=52, duration=3.0, projectileRadius=8,
             origin=CROWN, lead=0.7, look="ink", hitEffect="abyss_motes"),
        # la tête serpent : le venin et la morsure
        _atk("venin", "Crachat de venin", "spread", 1, 900, 0.6, 0.3, 0.45, 2.6, *HEADS2, projectileSpeed=220,
             count=4, spread=14, origin=SERPENT, lead=0.6, trail="poison", **venom),
        _atk("morsure", "Morsure du serpent", "lunge", 2, 600, 0.6, 0.8, 0.6, 3.2, *HEADS2, lungeSpeed=420, minRange=60,
             knockback=300, lead=0.8),
        _atk("ombre", "Pas de l'ombre", "blink", 2, 1200, 0.6, 0.35, 0.6, 4.0, *HEADS2, radius=60, knockback=280),
        # la tête centrale : les souffles
        _atk("rayon", "Rayon d'ombre", "laser", 2, 900, 0.8, 1.8, 0.6, 4.5, *BREATH, laserLength=900, sweepDegrees=110,
             origin=CENTRAL, color="#ff5a9e", beamTexture="plasma", beamWidth=24),
        _atk("reflet", "Souffle réfléchi", "prism", 2, 1400, 1.0, 1.0, 0.6, 4.2, *BREATH, bounces=3, laserLength=1600,
             arms=2, origin=CENTRAL, color="#ff86b0", beamTexture="prism", beamWidth=14, knockback=220),
        _atk("anneau", "Onde des trois têtes", "ring", 2, 1000, 0.75, 0.2, 0.6, 5.0, *ROAR, projectileSpeed=195,
             spread=52, radius=600, knockback=240),
        # les ailes et le corps : les attaques du dragon (game/enemies/DragonAttacks)
        _atk("pique", "Piqué des trois têtes", "dive", 2, 1100, 0.7, 0.2, 0.6, 3.2, *DIVE, lungeSpeed=780, count=1,
             radius=240, burstInterval=0.6, lead=0.6, knockback=340),
        _atk("double_pique", "Double piqué", "dive", 2, 1100, 0.65, 0.2, 0.6, 5.0, *DIVE, lungeSpeed=820, count=2,
             radius=240, burstInterval=0.6, lead=0.6, knockback=340),
        _atk("ronde_piques", "Ronde des piqués", "dive", 2, 1200, 0.6, 0.2, 0.6, 6.5, *DIVE, lungeSpeed=880, count=3,
             radius=260, burstInterval=0.5, lead=0.65, knockback=340),
        _atk("atterrissage", "Atterrissage des ténèbres", "perch", 1, 1400, 0.85, 1.3, 0.5, 7.5, *PERCH,
             lungeSpeed=640, radius=260, height=44, duration=3.0, arms=1, vulnerability=1.5, lead=0.5, knockback=280,
             look="ink"),
        _atk("atterrissage_double", "Atterrissage des trois souffles", "perch", 1, 1400, 0.8, 1.2, 0.5, 7.0, *PERCH,
             lungeSpeed=700, radius=300, height=48, duration=3.5, arms=2, vulnerability=1.5, lead=0.5, knockback=280,
             look="ink"),
        _atk("rafale", "Rafale des ailes noires", "gust", 1, 1000, 0.8, 0.2, 0.6, 7.0, *RAISE, duration=2.2, pull=105,
             count=2, burstInterval=0.55, projectileSpeed=230, spread=12, projectile="star_shard",
             hitEffect="projectile_burst", knockback=200),
        _atk("tourbillon", "Tourbillon d'ombre", "vortex", 2, 900, 0.8, 0.2, 0.7, 7.0, *RAISE, pull=110, duration=2.4,
             knockback=280),
        _atk("puits", "Puits d'ombre", "well", 1, 900, 0.8, 0.2, 0.7, 8.0, *RAISE, pull=90, radius=120, duration=3.0),
    ]
    for kind, name in BROOD:  # la couvée des cinq : un dragonnet de chaque type
        out.append(_atk("couvee_" + kind, name, "summon", 0, 1500, 0.8, 0.4, 0.7, 10.0, *ROAR,
                        summonId="dragonnet_" + kind, summonCount=1, maxSummoned=2))
    out += [  # son dernier carré (jamais tiré au sort : EnemyDefinition::finalAttacks)
        _atk("dernier_souffle", "Dernier souffle", "ring", 2, 3000, 0.6, 0.2, 0.3, 0.0, *ROAR, projectileSpeed=320,
             spread=60, radius=600, knockback=260),
        _atk("derniere_pluie", "Pluie de la nuit", "rain", 1, 3000, 0.6, 0.3, 0.3, 0.0, *HEADS2, projectileSpeed=260,
             count=14, spread=48, gravity=300, rainHeight=360, lead=0.8, **void),
        _atk("dernier_pique", "Dernier piqué", "dive", 2, 3000, 0.7, 0.2, 0.3, 0.0, *DIVE, lungeSpeed=900, count=3,
             radius=260, burstInterval=0.55, lead=0.6, knockback=340),
    ]
    return out


def gphase(i, name, attacks, speed, cooldown, telegraph, text, combo=3, **kw):
    p = {"name": name, "hpThreshold": round(1.0 - 0.125 * i, 3), "attacks": attacks, "speedMultiplier": speed,
         "cooldownMultiplier": cooldown, "combo": combo, "telegraphMultiplier": telegraph, "enterText": text,
         "lightColor": GIGA_LIGHTS[i]}
    p.update(kw)
    return p


def tricephale_phases():
    brood = ["couvee_" + k for k, _ in BROOD]
    return [
        gphase(0, "Trois têtes", ["orbes", "venin", "rayon", "pique", "morsure"], 1.0, 1.0, 0.85,
               "Les trois têtes du Tricéphale s'éveillent !", combo=2),
        gphase(1, "Venin et encre", ["venin", "nuees", "morsure", "atterrissage", "orbes"], 1.05, 0.95, 0.82,
               "La tête serpent crache son venin !"),
        gphase(2, "Couronne d'étoiles noires", ["etoiles", "spirale", "couronne", "orbes", "double_pique"], 1.1, 0.92,
               0.8, "La tête couronnée fait pleuvoir les étoiles noires !"),
        gphase(3, "Tempête d'ombre", ["rafale", "tourbillon", "double_pique", "rayon", "venin"], 1.12, 0.9, 0.78,
               "Ses ailes noires déchaînent la tempête !"),
        gphase(4, "Gouffre", ["atterrissage", "puits", "etoiles", "venin", "morsure"], 1.15, 0.88, 0.75,
               "Le sol cède sous ses trois têtes !", enterSound="sounds/shell_shatter.wav"),
        gphase(5, "Trois souffles", ["reflet", "anneau", "rayon", "spirale", "double_pique"], 1.2, 0.85, 0.72,
               "Les trois gueules soufflent ensemble !"),
        gphase(6, "Couvée des cinq", brood + ["ombre", "pique", "atterrissage"], 1.25, 0.82, 0.7,
               "Le Tricéphale appelle les dragonnets des cinq terres !", summonOnEnter=True),
        gphase(7, "Nuit sans étoiles", ["orbes", "etoiles", "nuees", "venin", "morsure", "rayon", "reflet",
                                        "ronde_piques", "atterrissage_double", "rafale", "spirale", "ombre"], 1.3, 0.75,
               0.62, "Nuit sans étoiles ! Les trois têtes se déchaînent !", enrageTime=40,
               enterSound="sounds/supernova.wav"),
    ]


def tricephale():
    dives = ["pique", "double_pique", "ronde_piques", "dernier_pique"]
    d = enemy("tricephale", "Tricéphale",
              "Le roi des dragons de Drakonys, un dragon des ténèbres à trois têtes : la couronnée lance les sorts, la "
              "serpent crache le venin, la centrale souffle l'ombre. Huit phases, et sa couvée des cinq terres.",
              "miniboss", [140, 78], 820, tricephale_attacks(), flying=True, movement="fly", reaction="keepDistance",
              speed=64, chase=1.3, contact=2, knockback=1, detect=1000, attack_range=900, lose=4000, preferred=260,
              scale=SCALE, mult={"charge_shot": 1.2}, score=26000,
              drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}],
              light=GIGA_LIGHTS[0], radius=240,
              sounds={"hurt": "sounds/enemy_hurt.wav", "death": "sounds/supernova.wav", "alert": "sounds/boss_roar.wav"},
              los=False)
    d["boss"] = {"title": "LE TRICÉPHALE, ROI DES DRAGONS", "phases": tricephale_phases(), "barIcon": "crown",
                 "barColor": "#d0a0ff", "finalAttacks": ["dernier_souffle", "dernier_pique", "derniere_pluie",
                                                         "dernier_souffle"],
                 "finalText": "Sa dernière ombre : survivez !"}
    d["parts"] = {"profile": "rig", "roles": {
        "tête couronnée": {"role": "weak", "damage": 2},
        "tête centrale": {"role": "weak", "damage": 2, "hurtDuring": dives},
        "tête serpent": {"role": "weak", "damage": 2, "hurtDuring": ["morsure"] + dives},
        "cous": {"role": "normal", "damage": 1}, "corps": {"role": "normal", "damage": 1, "hurtDuring": dives},
        "pattes": {"role": "normal", "damage": 1}, "ailes": {"role": "armour", "damage": 0.5},
        "queue": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d


# ====================================================================== les échos (Arène des Échos)
def echo(orig):
    """Comme les échos des gardiens (tools/levelgen/stellar_bosses.py) : ses parties sont celles de
    son original (sans « parts »), le même « partsFromVersion », écrit en dernier."""
    d = copy.deepcopy(orig)
    d.pop("parts", None)
    parts_from = d.pop("partsFromVersion", None)
    name = orig["name"]
    d["id"] = "echo_" + orig["id"]
    d["variantOf"] = orig["id"]
    d["name"] = "Écho : " + name
    if name == "Tricéphale":  # « le Tricéphale » (son titre) : « du Tricéphale »
        of = "du " + name
    else:
        of = ("d'" + name) if name[0] in "AEIOUYÉÈÊaeiouyéèê" else ("de " + name)
    d["description"] = "Reflet %s, rappelé dans l'Arène des Échos draconiques. Il ne laisse aucun soin derrière lui." % of
    d["tint"] = ECHO_TINT
    d["rewards"]["drops"] = [{"type": "energy_orb", "chance": 1.0}]
    d["boss"]["title"] = "ÉCHO — " + d["boss"]["title"]
    if parts_from:
        d["partsFromVersion"] = parts_from
    return d


def all_enemies():
    bosses = [dragon_braise(), dragon_givre(), dragon_orage(), dragon_ronce(), dragon_abysse(), tricephale()]
    # The giga boss has no echo (as Pyrrhax or Singularis): the five dragons only, in their arena.
    return dragonnets() + mounts() + bosses + [echo(b) for b in bosses[:5]]


def main():
    for d in all_enemies():
        with open(os.path.join(DATA, d["id"] + ".json"), "w", encoding="utf-8") as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
            f.write("\n")
        print(d["id"], "PV", d["hp"], "attaques", len(d["attacks"]))


if __name__ == "__main__":
    main()
