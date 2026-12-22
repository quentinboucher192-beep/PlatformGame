#!/usr/bin/env python3
"""Le bestiaire de l'Outremonde, le monde caché (docs/OUTREMONDE.md) : ses créatures (data/enemies/*.json).

Première région, « Les Racines suspendues » (`"outremonde": "racines"`) : huit créatures et leur gardienne,
L'Aïeule-Racine. Leurs planches viennent de tools/assetgen/characters/outremonde_<id>.py, les parties de coup de
la gardienne de tools/assetgen/hitparts.py (profil « rig », RIGS « aieule_racine »), leurs tirs (samare, bulle_seve,
aigrette, pousse) de animations/outremonde_projectiles.json.

Quatre attaques propres à la région, chacune montrée par une créature puis reprise par la gardienne :
pluie_samares (samarelle), bulles_de_seve (lumignon), aigrette (akene), pousses (marcotte).

La gardienne garde trois phases : à huit, ce serait un giga-boss (game/content/BossStories.h).
Run from the repository root:  python3 tools/contentgen/outremonde.py
"""
import json
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, DATA, enemy, phase  # noqa: E402

AMBER, PINK, GREEN = "#ffc24a", "#ff7cc0", "#7cf0a8"  # la sève, la fleur, la canopée


def energy(chance):
    return {"type": "energy_orb", "chance": chance}


def health(chance):
    return {"type": "health_orb", "chance": chance}


def sounds(death="enemy_death", alert="enemy_alert"):
    return {"hurt": "sounds/enemy_hurt.wav", "death": f"sounds/{death}.wav", "alert": f"sounds/{alert}.wav"}


# Les tirs de la région : ce qui ne change pas d'un tireur à l'autre.
SPIT = dict(sound="sounds/spore_spit.wav")
SAMARE = dict(projectile="samare", gravity=0, projectileRadius=5, warningEffect="eruption_warning_spore",
              hitEffect="spores", **SPIT)
BULLE = dict(projectile="bulle_seve", hitEffect="splash_water", **SPIT)
AIGRETTE = dict(projectile="aigrette", gravity=0, projectileRadius=5, hitEffect="spores", **SPIT)
POUSSE = dict(projectile="pousse", warningEffect="eruption_warning_spore", eruptionEffect="crumble_debris",
              hitEffect="slam_dust")


# ====================================================================== les racines suspendues
def racines():
    souchard = enemy(
        "souchard", "Souchard",
        "Une vieille souche qui marche : elle se cache derrière son bras d'écorce et frappe le sol pour lancer une "
        "onde.",
        "heavy", [26, 30], 8,
        [_atk("coup_de_souche", "Coup de souche", "slam", 2, 84, 0.85, 0.3, 1.0, 2.8, *CLASSIC, projectileSpeed=150,
              knockback=220)],
        movement="guard", speed=20, chase=1.3, knockback=0.9, detect=150, attack_range=60, lose=240,
        mult={"ground_pound": 2.0, "impulse": 1.5, "wave": 0.5}, score=320, drops=[health(0.5), energy(0.5)],
        light=AMBER, radius=40, sounds=sounds(death="thorn_wall"))
    souchard["powers"]["defend"] = {"enabled": True, "duration": 1.4, "cooldown": 3.0}
    # Pousses et pluie naissent près de Nova, pas du tireur : marcotte et samarelle doivent la voir (los), sinon elles
    # la frappent dans la salle voisine.
    return [
        # La radicelle d'abord : la gardienne l'invoque.
        enemy("radicelle", "Radicelle",
              "Un bulbe sur trois radicelles, coiffé de deux feuilles : il trottine vers toi et pince.",
              "ground", [12, 10], 2,
              [_atk("pincement", "Pincement", "melee", 1, 20, 0.4, 0.15, 0.45, 1.3, *CLASSIC, knockback=150)],
              speed=30, chase=1.8, knockback=0, detect=120, attack_range=20, lose=220, score=90, drops=[energy(0.2)],
              light=AMBER, radius=22),
        enemy("bogue", "Bogue",
              "Une bogue hérissée qui se referme et roule droit devant elle ; elle reste sonnée quand elle heurte un "
              "mur.",
              "ground", [14, 14], 3,
              [_atk("roulade", "Roulade", "charge", 1, 90, 0.6, 0.9, 0.9, 2.6, *CLASSIC, minRange=26, lungeSpeed=180,
                    knockback=200)],
              speed=24, chase=1.5, knockback=0.2, detect=130, attack_range=90, lose=240, score=120, drops=[energy(0.3)],
              light=AMBER, radius=22),
        souchard,
        enemy("marcotte", "Marcotte",
              "Une racine arquée qui avance comme une chenille : elle plonge la tête dans le sol et fait jaillir des "
              "pousses sous tes pieds.",
              "caster", [26, 18], 4,
              [_atk("pousses", "Pousses vives", "eruption", 1, 140, 0.8, 0.3, 0.7, 3.0, *CLASSIC, minRange=30,
                    projectileSpeed=150, gravity=205, count=3, spread=28, lead=0.18, projectileRadius=5, knockback=170,
                    **POUSSE)],
              reaction="keepDistance", speed=30, chase=1.0, knockback=0.3, detect=190, attack_range=140, lose=256,
              score=190, drops=[energy(0.4)], light=AMBER, radius=30, sounds=sounds(alert="burrow")),
        enemy("akene", "Akène",
              "Une haute tige coiffée d'une aigrette : elle souffle une graine qui te suit lentement, longtemps.",
              "caster", [12, 44], 4,
              [_atk("aigrette", "Aigrette chercheuse", "projectile", 1, 190, 0.8, 0.2, 0.7, 3.2, *CLASSIC, minRange=36,
                    projectileSpeed=45, count=1, spread=0, homing=3.2, homingTime=2.6, origin=[6, -40], knockback=150,
                    **AIGRETTE)],
              reaction="keepDistance", speed=34, chase=1.0, knockback=0, detect=200, attack_range=190, lose=256,
              preferred=130, mult={"wave": 1.5}, score=200, drops=[energy(0.4)], light=PINK, radius=34),
        enemy("samarelle", "Samarelle",
              "Une samare vivante qui tournoie sous la voûte et sème un lent rideau de graines ailées.",
              "flying", [14, 12], 3,
              [_atk("pluie_samares", "Pluie de samares", "rain", 1, 130, 0.7, 0.3, 0.7, 3.4, *CLASSIC,
                    projectileSpeed=55, count=3, spread=28, lead=0.26, rainHeight=48, knockback=140, **SAMARE)],
              flying=True, movement="fly", reaction="keepDistance", speed=46, chase=1.2, knockback=0, detect=190,
              attack_range=130, lose=256, preferred=84, score=150, drops=[energy(0.3)], light=PINK, radius=26),
        enemy("phyllie", "Phyllie",
              "Un insecte-feuille aux ailes roses : il se replie en fléchette, pique, puis reste étourdi un instant.",
              "flying", [14, 10], 2,
              [_atk("pique_feuille", "Piqué-feuille", "lunge", 1, 120, 0.5, 0.5, 0.9, 2.2, *CLASSIC, minRange=30,
                    lungeSpeed=250, knockback=170)],
              flying=True, movement="fly", speed=58, chase=1.6, knockback=0, detect=170, attack_range=120, lose=256,
              score=130, drops=[energy(0.3)], light=PINK, radius=22, sounds=sounds(alert="bat_screech"), los=False),
        # Gravité négative : ses bulles montent de plus en plus vite (une cheminée au-dessus de la plante).
        enemy("lumignon", "Lumignon",
              "Une plante-urne pleine de sève lumineuse : ses bulles montent de plus en plus vite et traversent les "
              "branches.",
              "turret", [14, 24], 4,
              [_atk("bulles_de_seve", "Bulles de sève", "projectile", 1, 240, 0.75, 0.25, 0.6, 2.6, *CLASSIC,
                    projectileSpeed=24, gravity=-16, count=3, spread=22, projectileRadius=5, origin=[2, -32],
                    knockback=140, **BULLE)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=240, attack_range=240,
              lose=256, mult={"melee": 1.5}, score=170, drops=[energy(0.4), health(0.15)], light=AMBER, radius=44,
              sounds=sounds(death="slime_split"), los=False),
    ]


# ====================================================================== la gardienne
def aieule_racine():
    attacks = [
        _atk("frappe_racine", "Frappe-racine", "slam", 2, 130, 0.75, 0.3, 0.7, 3.0, "telegraph_frappe", "frappe",
             projectileSpeed=190, knockback=240),
        _atk("pousses", "Pousses vives", "eruption", 1, 620, 0.85, 0.3, 0.55, 3.4, "telegraph_pousses", "pousses",
             projectileSpeed=155, gravity=200, count=5, spread=34, lead=0.7, projectileRadius=6, knockback=200,
             **POUSSE),
        _atk("pluie_samares", "Pluie de samares", "rain", 1, 640, 0.8, 0.3, 0.5, 3.6, *CLASSIC, projectileSpeed=70,
             count=7, spread=42, lead=0.8, rainHeight=100, knockback=150, **SAMARE),
        _atk("bulles_de_seve", "Bulles de sève", "spread", 1, 420, 0.7, 0.25, 0.5, 2.8, "telegraph_coeur", "coeur",
             projectileSpeed=110, gravity=-30, count=3, spread=10, projectileRadius=6, origin=[30, -14], knockback=170,
             **BULLE),
        _atk("arrachement", "Arrachement", "leap", 2, 560, 0.6, 1.6, 0.6, 5.0, "telegraph_bond", "bond", minRange=60,
             projectileSpeed=200, lead=0.9, leapTime=0.8, knockback=260),
        _atk("eclosion", "Éclosion", "summon", 0, 900, 0.9, 0.4, 0.8, 11, "telegraph", "summon", summonId="radicelle",
             summonCount=2, maxSummoned=4),
        _atk("nuee_aigrettes", "Nuée d'aigrettes", "projectile", 1, 400, 0.9, 0.3, 0.7, 8.0, *CLASSIC, minRange=60,
             projectileSpeed=70, count=3, spread=35, homing=2.4, homingTime=3.5, origin=[18, -100], knockback=150,
             **AIGRETTE),
    ]
    first = ["frappe_racine", "pousses", "pluie_samares", "bulles_de_seve"]
    second = first + ["arrachement", "eclosion"]
    # Not « la Mère-Racine »: that is Mycélia (data/enemies/mycelia.json). Her elder, deeper down.
    d = enemy("aieule_racine", "L'Aïeule-Racine",
              "Le plus vieil arbre de l'Outremonde : elle dort sous son manteau de feuilles, et toute la forêt pendue "
              "pousse de sa sève.",
              "miniboss", [58, 66], 130, attacks, movement="guard", speed=40, chase=1.2, contact=2, knockback=1,
              detect=360, attack_range=150, lose=2000, preferred=150, mult={"charge_shot": 1.2, "wave": 1.2},
              score=5000, drops=[health(1.0), energy(1.0)], light=AMBER, radius=110,
              sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "L'AÏEULE-RACINE, CŒUR DE SÈVE", "barColor": AMBER, "enrageTime": 75, "phases": [
        phase("Sève dormante", 1.0, first, lightColor=GREEN),
        # Le moteur raccourcit déjà les annonces par la vitesse de la phase : telegraphMultiplier reste à 1.
        phase("Floraison", 0.66, second, 1.1, 0.9, "L'Aïeule-Racine fleurit : ses rejetons sortent de terre !",
              summon=True, lightColor=PINK),
        phase("Sève ardente", 0.33, second + ["nuee_aigrettes"], 1.2, 0.8, "La sève de l'Aïeule-Racine s'embrase !",
              combo=2, lightColor=AMBER),
    ]}
    # De face, le cœur et la tête ; dans son dos, le manteau de feuilles est un blindage.
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "tête": {"role": "weak", "damage": 2},
        "corps": {"role": "normal", "damage": 1},
        "bras": {"role": "normal", "damage": 1, "hurtDuring": ["frappe_racine"]},
        "racines": {"role": "normal", "damage": 1}, "feuilles": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d


def main():
    for d in racines() + [aieule_racine()]:
        d["outremonde"] = "racines"
        with open(os.path.join(DATA, d["id"] + ".json"), "w", encoding="utf-8") as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
            f.write("\n")
        print(d["id"], "PV", d["hp"], "attaques", len(d["attacks"]))


if __name__ == "__main__":
    main()
