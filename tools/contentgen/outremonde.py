#!/usr/bin/env python3
"""Le bestiaire de l'Outremonde, le monde caché (docs/OUTREMONDE.md) : ses créatures (data/enemies/*.json).

Première région, « Les Racines suspendues » (`"outremonde": "racines"`) : huit créatures et leur gardienne,
L'Aïeule-Racine. Leurs planches viennent de tools/assetgen/characters/outremonde_<id>.py, les parties de coup de
la gardienne de tools/assetgen/hitparts.py (profil « rig », RIGS « aieule_racine »), leurs tirs (samare, bulle_seve,
aigrette, pousse) de animations/outremonde_projectiles.json.

Quatre attaques propres à la région, chacune montrée par une créature puis reprise par la gardienne :
pluie_samares (samarelle), bulles_de_seve (lumignon), aigrette (akene), pousses (marcotte).

Deuxième région, « Les Conduits » (`"outremonde": "conduits"`) : huit créatures et leur gardien, Le Ver des conduits
(RIGS « ver_conduits »), leurs tirs (rivet, bille, tortillon, ecrou, goutte, colonne) de
animations/outremonde_projectiles_conduits.json. Les attaques propres à la région : grande_aspiration (avaloir),
grand_souffle (cornevent, repris par le gardien : contre_courant), bille_folle (grenaillon), ronde_d_ecrous (girovanne,
repris : manege_de_vannes), coup_de_cymbale (cymbalune), rideau_de_vapeur (lichevent, repris : purge).

Les gardiens gardent trois phases : à huit, ce serait un giga-boss (game/content/BossStories.h).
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
PILOT, PATINA, COPPER = "#6fc4ff", "#7fd0bd", "#ffc08a"  # la veilleuse, le vert-de-gris, le cuivre chaud


def energy(chance):
    return {"type": "energy_orb", "chance": chance}


def health(chance):
    return {"type": "health_orb", "chance": chance}


def sounds(death="enemy_death", alert="enemy_alert", hurt="enemy_hurt"):
    return {"hurt": f"sounds/{hurt}.wav", "death": f"sounds/{death}.wav", "alert": f"sounds/{alert}.wav"}


# Les tirs des Racines : ce qui ne change pas d'un tireur à l'autre.
SPIT = dict(sound="sounds/spore_spit.wav")
SAMARE = dict(projectile="samare", gravity=0, projectileRadius=5, warningEffect="eruption_warning_spore",
              hitEffect="spores", **SPIT)
BULLE = dict(projectile="bulle_seve", hitEffect="splash_water", **SPIT)
AIGRETTE = dict(projectile="aigrette", gravity=0, projectileRadius=5, hitEffect="spores", **SPIT)
POUSSE = dict(projectile="pousse", warningEffect="eruption_warning_spore", eruptionEffect="crumble_debris",
              hitEffect="slam_dust")

# Ceux des Conduits.
JET = dict(color="#cfe0ff", beamTexture="frost")
RIVET = dict(projectile="rivet", projectileRadius=4, hitEffect="block_sparks")
TORTILLON = dict(projectile="tortillon", projectileRadius=5, hitEffect="steam_puff")
ECROU = dict(projectile="ecrou", sound="sounds/inhale.wav")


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


# ====================================================================== les conduits
def conduits():
    # Le courant, le vent et l'anneau traversent les murs : avaloir, cornevent et cymbalune doivent voir Nova (los, le
    # défaut), sinon ils la prennent dans la salle voisine.
    return [
        enemy("fuitard", "Fuitard",
              "Une bête-tuyau au joint mal serré : elle rampe dans les conduits les plus étroits et siffle un court "
              "jet de vapeur droit sur toi.",
              "ground", [16, 11], 3,
              [_atk("jet_de_fuite", "Jet de fuite", "laser", 1, 60, 0.65, 0.55, 0.75, 2.2, *CLASSIC, laserLength=64,
                    sweepDegrees=0, origin=[13, -6], beamWidth=10, knockback=170, **JET)],
              speed=26, chase=1.6, knockback=0, detect=130, attack_range=58, lose=220, score=100, drops=[energy(0.3)],
              light=PILOT, radius=22),
        # lead 0 : anticipés, ses rivets porteraient à plus d'une salle (256 px).
        enemy("rivetin", "Rivetin",
              "Une puce au corps de rivet : elle saute de bride en bride et lance deux rivets en cloche.",
              "ground", [12, 12], 2,
              [_atk("jet_de_rivets", "Jet de rivets", "arc", 1, 96, 0.6, 0.2, 0.6, 2.4, *CLASSIC, minRange=20,
                    projectileSpeed=120, gravity=520, count=2, spread=38, lead=0, origin=[2, -11], knockback=140,
                    sound="sounds/enemy_shoot.wav", **RIVET)],
              movement="hop", speed=46, chase=1.3, knockback=0, detect=140, attack_range=92, lose=220, hop=210,
              score=90, drops=[energy(0.3)], light=PILOT, radius=20),
        enemy("avaloir", "Avaloir",
              "Tapi dans la bouche d'un tuyau, il ouvre son pavillon et avale l'air : cours à contre-courant, ou il "
              "claque sur toi.",
              "heavy", [30, 28], 9,
              [_atk("grande_aspiration", "Grande aspiration", "vortex", 1, 150, 0.8, 2.0, 1.1, 4.5, *CLASSIC,
                    minRange=36, pull=92, duration=2.0, knockback=230),
               _atk("claquement", "Claquement de pavillon", "melee", 2, 30, 0.5, 0.15, 0.9, 1.8, "telegraph_claque",
                    "claque", knockback=230)],
              movement="guard", reaction="guardZone", speed=18, chase=1.0, knockback=0.85, detect=165,
              attack_range=145, lose=240, mult={"impulse": 1.5, "wave": 0.5}, score=340,
              drops=[health(0.5), energy(0.5)], light=PILOT, radius=42, sounds=sounds(death="shell_shatter")),
        # knockback 0.8 : sous 0.75 un coup l'étourdirait sans arrêter son vent.
        enemy("cornevent", "Cornevent",
              "Une outre de cuir et de cuivre coiffée de trois bourdons : son souffle te repousse et charrie des "
              "tortillons de vapeur.",
              "caster", [26, 28], 7,
              [_atk("grand_souffle", "Grand souffle", "gust", 1, 175, 0.9, 2.2, 0.9, 4.4, *CLASSIC, pull=95,
                    duration=2.2, burstInterval=0.7, count=1, spread=8, projectileSpeed=60, knockback=150,
                    **TORTILLON)],
              reaction="keepDistance", speed=24, chase=1.0, knockback=0.8, detect=200, attack_range=170, lose=250,
              preferred=105, mult={"charge_shot": 1.5}, score=320, drops=[health(0.3), energy(0.6)], light=PILOT,
              radius=40, sounds=sounds(death="explosion")),
        enemy("grenaillon", "Grenaillon",
              "Un long cloporte de fer qui garde les conduits bas : il crache une bille d'acier qui ricoche jusqu'à "
              "toi.",
              "ground", [20, 12], 5,
              [_atk("bille_folle", "Bille folle", "projectile", 1, 150, 0.7, 0.2, 0.6, 2.8, *CLASSIC, minRange=24,
                    projectile="bille", projectileSpeed=58, gravity=420, bounces=6, count=1, spread=0,
                    projectileRadius=4, origin=[13, -9], knockback=160, hitEffect="block_sparks",
                    sound="sounds/enemy_shoot.wav"),
               _atk("ruade", "Ruade", "melee", 1, 22, 0.4, 0.15, 0.6, 1.6, "telegraph_ruade", "ruade", knockback=210)],
              reaction="keepDistance", speed=30, chase=1.0, knockback=0.5, detect=180, attack_range=145, lose=240,
              preferred=84, mult={"charge_shot": 1.5, "melee": 0.75}, score=260, drops=[energy(0.5), health(0.2)],
              light=PILOT, radius=26, sounds=sounds(hurt="shield_block")),
        enemy("girovanne", "Girovanne",
              "Un volant de vanne vivant : il tourne sur lui-même et fait danser trois écrous autour de lui.",
              "flying", [16, 16], 4,
              [_atk("ronde_d_ecrous", "Ronde d'écrous", "orbit", 1, 88, 0.8, 3.0, 0.9, 3.4, *CLASSIC, count=3,
                    spread=115, radius=64, duration=3.0, projectileRadius=5, knockback=160, **ECROU)],
              flying=True, movement="fly", speed=52, chase=1.2, knockback=0, detect=190, attack_range=80, lose=250,
              score=170, drops=[energy(0.3)], light=PILOT, radius=30),
        enemy("cymbalune", "Cymbalune",
              "Deux disques de laiton qui planent l'un contre l'autre : quand ils se choquent, l'onde ne laisse qu'une "
              "ouverture.",
              "flying", [22, 10], 4,
              [_atk("coup_de_cymbale", "Coup de cymbale", "ring", 1, 108, 0.95, 1.15, 0.9, 3.8, *CLASSIC,
                    projectileSpeed=95, radius=120, spread=88, knockback=170)],
              flying=True, movement="fly", reaction="keepDistance", speed=44, chase=1.0, knockback=0, detect=190,
              attack_range=104, lose=250, preferred=76, mult={"wave": 1.5}, score=190, drops=[energy(0.3)],
              light=PILOT, radius=30),
        # Balayage négatif : le jet part au ras du sol et monte (celui du gardien aussi).
        enemy("lichevent", "Lichévent",
              "Un lichen qui a pris racine dans une soupape : fixe et patient, il lève son jet de vapeur comme un "
              "rideau.",
              "turret", [18, 20], 5,
              [_atk("rideau_de_vapeur", "Rideau de vapeur", "laser", 1, 126, 0.9, 0.9, 0.9, 2.8, *CLASSIC,
                    laserLength=136, sweepDegrees=-50, origin=[5, -19], beamWidth=12, knockback=170, **JET)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=200, attack_range=122,
              lose=250, mult={"melee": 1.5}, score=180, drops=[energy(0.4), health(0.15)], light=PILOT, radius=44,
              sounds=sounds(death="slime_split")),
    ]


# ====================================================================== le gardien
def ver_conduits():
    attacks = [
        _atk("coup_de_tariere", "Coup de tarière", "charge", 2, 260, 0.8, 0.85, 0.8, 3.4, "telegraph_tariere",
             "tariere", minRange=76, lungeSpeed=260, knockback=260),
        _atk("purge", "Purge du collecteur", "laser", 1, 300, 0.85, 0.9, 0.6, 3.6, "telegraph_purge", "purge",
             laserLength=300, sweepDegrees=-44, origin=[62, -24], beamWidth=18, knockback=190, **JET),
        _atk("bombes_de_condensat", "Bombes de condensat", "arc", 1, 460, 0.75, 0.3, 0.5, 2.8, *CLASSIC,
             projectile="goutte", projectileSpeed=190, gravity=520, count=3, spread=45, lead=0.8, projectileRadius=6,
             origin=[0, -70], knockback=170, hitEffect="splash_water", sound="sounds/spore_spit.wav"),
        _atk("soupapes_du_sol", "Soupapes du sol", "eruption", 1, 620, 0.85, 0.3, 0.55, 3.4, "telegraph_soupapes",
             "soupapes", projectile="colonne", projectileSpeed=230, gravity=430, count=3, spread=40, lead=0.8,
             projectileRadius=6, knockback=190, warningEffect="eruption_warning_ice", eruptionEffect="steam_burst",
             hitEffect="steam_puff"),
        _atk("grande_vrille", "Grande vrille", "spiral", 1, 420, 0.9, 1.8, 0.7, 4.8, "telegraph_vrille", "vrille",
             projectileSpeed=95, arms=3, spread=17, burstInterval=0.16, duration=1.8, knockback=150, **RIVET),
        _atk("contre_courant", "Contre-courant", "gust", 1, 420, 0.9, 2.2, 0.7, 5.2, "telegraph_souffle", "souffle",
             pull=95, duration=2.2, burstInterval=0.6, count=2, spread=14, projectileSpeed=120, knockback=160,
             **TORTILLON),
        _atk("manege_de_vannes", "Manège d'écrous", "orbit", 2, 170, 0.9, 3.0, 0.7, 5.2, "telegraph_vrille", "vrille",
             count=4, spread=80, radius=126, duration=3.0, projectileRadius=8, knockback=200, **ECROU),
    ]
    first = ["coup_de_tariere", "purge", "bombes_de_condensat", "soupapes_du_sol"]
    second = first + ["grande_vrille", "contre_courant"]
    d = enemy("ver_conduits", "Le Ver des conduits",
              "Le plus vieux locataire des tuyaux : chacun de ses anneaux est un raccord avalé, et sa tarière a creusé "
              "tous les passages.",
              "miniboss", [120, 44], 150, attacks, movement="guard", speed=46, chase=1.2, contact=2, knockback=1,
              detect=360, attack_range=170, lose=2000, preferred=150, mult={"charge_shot": 1.2, "impulse": 1.2},
              score=6000, drops=[health(1.0), energy(1.0)], light=PILOT, radius=110,
              sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "LE VER DES CONDUITS, SOUFFLE DU GRAND COLLECTEUR", "barColor": PILOT, "enrageTime": 75,
                 "phases": [
        phase("Basse pression", 1.0, first, lightColor=PILOT),
        # Le moteur divise l'annonce par la vitesse de la phase : un telegraphMultiplier égal garde la durée du clip.
        phase("Pression montante", 0.66, second, 1.15, 0.88, "Les brides du Ver sifflent : la pression monte !",
              telegraph=1.15, lightColor=PATINA),
        phase("Surpression", 0.33, second + ["manege_de_vannes"], 1.25, 0.78,
              "Le Ver est chauffé à blanc : tout le conduit tremble !", combo=2, telegraph=1.25, lightColor=COPPER),
    ]}
    # Le cœur, un tambour de verre au sommet de l'arche, s'atteint par le dessus ; les brides sont un blindage.
    d["parts"] = {"profile": "rig", "roles": {
        "cœur": {"role": "weak", "damage": 2}, "corps": {"role": "normal", "damage": 1},
        "tête": {"role": "normal", "damage": 1, "hurtDuring": ["coup_de_tariere"]},
        "queue": {"role": "normal", "damage": 1}, "cheminées": {"role": "normal", "damage": 1},
        "anneaux": {"role": "armour", "damage": 0.5}}}
    d["partsFromVersion"] = 17
    return d


def main():
    for region, natives in (("racines", racines() + [aieule_racine()]), ("conduits", conduits() + [ver_conduits()])):
        for d in natives:
            d["outremonde"] = region
            with open(os.path.join(DATA, d["id"] + ".json"), "w", encoding="utf-8") as f:
                json.dump(d, f, ensure_ascii=False, indent=2)
                f.write("\n")
            print(d["id"], "PV", d["hp"], "attaques", len(d["attacks"]))


if __name__ == "__main__":
    main()
