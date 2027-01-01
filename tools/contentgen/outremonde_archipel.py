#!/usr/bin/env python3
"""L'Outremonde, « L'Archipel des lunes » (`"outremonde": "archipel"`, 30 décembre) : huit créatures et leur gardienne, La Fileuse
d'orbites. Appelé par tools/contentgen/outremonde.py (une ligne dans main) : ce module ne fait qu'écrire leurs définitions.

La région : de petites lunes dans le vide, chacune avec sa gravité (mini_planet), des ancres (grapple_point), de grands sauts
au Planeur. Aucun sol à perte de vue : six créatures volent, les deux autres tiennent un rocher (la Cratérelle n'en bouge pas,
le Sautelune saute d'un rocher à l'autre). Leurs règles, déjà dans le moteur mais neuves dans l'Outremonde, et toutes tournées
vers le vide et les lunes :
  lunule      les petites lunes semées qui freinent, restent suspendues dans le vide, puis éclatent (tir « accel » < 0, « split »)
  hameconne   les hameçons de lumière qui suivent Nova ; un coup ou un tir les brise (« homing », « shotHp »)
  cometon     la comète lente puis de plus en plus vite, qui laisse une traînée de glace (« accel » > 0, « trail » « ice »)
  eclipsine   l'éclipse totale : elle traverse tout quelques secondes (« phase »), puis fond sur Nova
  geodelune   trois plaques de régolithe, le dos de cristal pour point faible (« armorPlates », « weakBack ») ; brisée, deux
              Lunules s'en échappent (« deathSpawn »)
  densette    la petite lune si dense qu'elle attire, son cœur qui brûle (« pullAura » > 0, « coreRadius ») ; une onde de marée
  craterelle  les mottes de poussière qui se posent et attendent (« mine ») ; elle ne bouge jamais (stationary)
  sautelune   le lièvre qui disparaît quand on l'approche et reparaît plus loin (« powers.teleport »), puis revient mordre
La gardienne, La Fileuse d'orbites (« fileuse_orbites »), vole au milieu de son arène : sa couronne de lunes (« orbit »), le
puits des marées (« well »), ses lunes qui rebondissent de rocher en rocher (« arc », « bounces » : la leçon de la Bombe plasma
qu'on trouve juste avant elle), le fil d'argent qui balaie la salle (« laser », « sweepDegrees »), les météores verrouillés
(« missile ») et ses Lunules (« summon »). Elle laisse le plan de la Lunette des marées (tools/levelgen/outremonde_tablettes.py).

Les planches : tools/assetgen/characters/outremonde_<id>.py (kit om_kit_archipel) ; les tirs (lunette, hamecon, comete, motte) :
tools/assetgen/outremonde_projectiles_archipel.py. La région reste hors du monde tant que ses salles ne sont pas ouvertes
(tools/levelgen/outremonde_archipel.py, OUVERTE).
"""
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy, phase  # noqa: E402

GLACE, OPALE, NUIT_PROFONDE, OR = "#7fe8ff", "#86d8d2", "#30495a", "#ffd27a"  # le cœur de comète, l'opale, la nuit, l'or
LUNE = "#ddd8c4"  # le régolithe pâle (la barre de la gardienne)


def energy(chance):
    return {"type": "energy_orb", "chance": chance}


def health(chance):
    return {"type": "health_orb", "chance": chance}


def sounds(death="enemy_death", alert="enemy_alert", hurt="enemy_hurt"):
    return {"hurt": f"sounds/{hurt}.wav", "death": f"sounds/{death}.wav", "alert": f"sounds/{alert}.wav"}


def creatures():
    # accel -150 : partie à 120 px/s, la petite lune s'arrête en 0,8 s, reste suspendue et palpite, puis éclate en trois
    # éclats (eclat_lune, ceux du Berger) à la fin de sa vie. Deux par salve : elles barrent un saut, rien de plus.
    lunule = enemy(
        "lunule", "Lunule",
        "Un papillon de poussière de lune. Il sème de petites lunes qui s'arrêtent dans le vide, attendent, puis éclatent : "
        "ne saute pas à travers.",
        "flying", [16, 14], 3,
        [_atk("semis_de_lunes", "Semis de lunes", "spread", 1, 200, 0.7, 0.3, 0.6, 3.2, *CLASSIC, projectile="lunette",
              projectileSpeed=120, gravity=0, count=2, spread=30, lead=0, accel=-150, split=3, splitSpeed=90,
              splitProjectile="eclat_lune", projectileRadius=5, origin=[4, -14], knockback=120, hitEffect="crystal_shatter",
              sound="sounds/spore_spit.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=50, chase=1.1, knockback=0.4, detect=230,
        attack_range=200, lose=300, preferred=110, score=150, drops=[energy(0.3)], light=GLACE, radius=22, los=False)
    # homing 2.5 s puis tout droit ; shotHp 1 : un coup, l'Onde ou un tir le brise.
    hameconne = enemy(
        "hameconne", "Hameçonne",
        "Un poisson de la nuit entre les lunes. Il lance un hameçon de lumière qui te suit ; un coup le brise.",
        "flying", [18, 18], 4,
        [_atk("hamecon", "Hameçon", "projectile", 1, 240, 0.7, 0.2, 0.7, 3.4, *CLASSIC, projectile="hamecon",
              projectileSpeed=95, gravity=0, count=1, spread=0, lead=0, homing=2.2, homingTime=2.5, shotHp=1,
              projectileRadius=5, origin=[16, -16], knockback=130, hitEffect="hit_spark", sound="sounds/lever.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=44, chase=1.0, knockback=0.4, detect=250,
        attack_range=240, lose=320, preferred=140, score=200, drops=[energy(0.35)], light=OR, radius=24, los=False)
    # accel 260 : de 70 à 210 px/s ; sa traînée de glace (trail « ice ») ralentit qui la traverse ou s'y pose.
    cometon = enemy(
        "cometon", "Cométon",
        "Une petite comète vivante. Ce qu'elle crache part lentement, puis file de plus en plus vite et laisse de la glace "
        "derrière lui.",
        "flying", [18, 16], 3,
        [_atk("crachat_de_comete", "Crachat de comète", "projectile", 1, 260, 0.75, 0.2, 0.6, 3.0, *CLASSIC,
              projectile="comete", projectileSpeed=70, gravity=0, count=1, spread=0, lead=0.3, accel=260, maxSpeed=210,
              trail="ice", trailDuration=2.0, trailSpacing=20, projectileRadius=5, origin=[10, -8], knockback=140,
              hitEffect="ice_burst", sound="sounds/freeze.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=56, chase=1.1, knockback=0.3, detect=250,
        attack_range=260, lose=320, preferred=150, score=190, drops=[energy(0.3)], light=OR, radius=24, los=False)
    # Toutes les 5 s, 1,8 s d'éclipse totale (annoncée 0,6 s) : ni coups, ni blessures. Puis elle fond sur Nova.
    eclipsine = enemy(
        "eclipsine", "Éclipsine",
        "Une petite lune en éclipse. Quand l'éclipse est totale, rien ne la touche et elle ne touche rien : attends que la "
        "couronne revienne.",
        "flying", [18, 18], 4,
        [_atk("eclat_d_eclipse", "Éclat d'éclipse", "lunge", 1, 110, 0.6, 0.35, 0.7, 2.6, *CLASSIC, lungeSpeed=260,
              knockback=160, sound="sounds/dash.wav")],
        flying=True, movement="fly", reaction="chase", speed=48, chase=1.2, knockback=0.4, detect=230,
        attack_range=110, lose=300, preferred=60, score=200, drops=[energy(0.35)], light=OR, radius=26, los=False)
    eclipsine["phase"] = {"cycleSeconds": 5.0, "phaseSeconds": 1.8, "telegraph": 0.6}
    # Trois plaques de 2 avant ses PV, le dos (ses cristaux) nu ; brisée, deux Lunules en sortent.
    geodelune = enemy(
        "geodelune", "Géodelune",
        "Une géode à la dérive, prise dans trois plaques de régolithe. Ses cristaux, dans son dos, ne sont pas protégés ; "
        "brisée, elle libère deux Lunules.",
        "flying", [28, 26], 6,
        [_atk("coup_de_geode", "Coup de géode", "lunge", 2, 90, 0.8, 0.35, 0.9, 3.2, *CLASSIC, lungeSpeed=170,
              knockback=240, sound="sounds/story_stone.wav")],
        flying=True, movement="fly", reaction="chase", speed=26, chase=1.0, contact=1, knockback=0.9, detect=210,
        attack_range=90, lose=300, preferred=60, score=280, drops=[energy(0.45)], light=OPALE, radius=28, los=False)
    geodelune["armorPlates"] = {"plates": 3, "plateHp": 2, "weakBack": True}
    geodelune["deathSpawn"] = {"id": "lunule", "count": 2}
    # Attire (60 px/s, toujours moins vite que Nova ne court) dans 110 px ; son cœur (14 px) brûle. Elle vole lentement.
    densette = enemy(
        "densette", "Densette",
        "Une lune si petite et si lourde qu'elle attire tout ce qui passe près d'elle. Ne te laisse pas tomber dessus : "
        "son cœur brûle.",
        "flying", [20, 20], 6,
        [_atk("onde_de_maree", "Onde de marée", "ring", 1, 120, 0.9, 0.4, 0.8, 4.2, *CLASSIC, count=1, radius=110,
              duration=0.9, knockback=200, sound="sounds/inhale.wav")],
        flying=True, movement="fly", reaction="chase", speed=18, chase=1.0, knockback=1, detect=220,
        attack_range=120, lose=300, preferred=40, score=240, drops=[energy(0.4)], light=OPALE, radius=30, los=False)
    densette["pullAura"] = {"radius": 110, "strength": 60, "coreRadius": 14, "coreDamage": 1}
    # Lancées en cloche, les mottes se posent sur le rocher, s'arment en 0,8 s et attendent (36 px) ; 15 s au plus.
    craterelle = enemy(
        "craterelle", "Cratérelle",
        "Un cratère qui ne marche plus, l'œil au bout d'une tige. Ses mottes de poussière se posent et attendent qu'on "
        "marche dessus.",
        "turret", [24, 16], 5,
        [_atk("motte_de_lune", "Motte de lune", "arc", 1, 200, 0.8, 0.3, 0.7, 3.6, *CLASSIC, projectile="motte",
              projectileSpeed=200, gravity=460, count=1, spread=0, lead=0.4, mine=True, armSeconds=0.8, triggerRadius=26,
              explosionRadius=36, projectileRadius=5, origin=[6, -22], knockback=200, hitEffect="slam_dust",
              sound="sounds/spore_spit.wav")],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=220, attack_range=200, lose=300,
        preferred=0, score=220, drops=[energy(0.4)], light=GLACE, radius=24)
    # Approchée à moins de 90 px, il disparaît (toutes les 3 s au plus) et reparaît plus loin ; puis il revient mordre.
    sautelune = enemy(
        "sautelune", "Sautelune",
        "Un lièvre de poussière de lune. Approche-le et il disparaît, pour reparaître plus loin ; il revient toujours mordre.",
        "ground", [16, 16], 3,
        [_atk("morsure_de_lune", "Morsure de lune", "lunge", 1, 60, 0.45, 0.3, 0.6, 2.2, *CLASSIC, lungeSpeed=220,
              knockback=150, sound="sounds/slash.wav")],
        speed=60, chase=1.3, knockback=0.2, detect=200, attack_range=60, lose=280, preferred=50, score=170,
        drops=[energy(0.3)], light=GLACE, radius=20)
    sautelune["powers"]["teleport"] = {"enabled": True, "cooldown": 3.0, "range": 90}
    # La Lunule d'abord : la Géodelune la fait naître, la gardienne l'appelle.
    return [lunule, hameconne, cometon, eclipsine, geodelune, densette, craterelle, sautelune]


def fileuse_orbites():
    """La gardienne de l'Archipel des lunes : une araignée de nuit dont l'abdomen est une petite lune. Elle vole au milieu de
    son arène, entre des rochers et de petites lunes ; tout s'annonce, rien n'est inévitable depuis un rocher."""
    attacks = [
        # Près d'elle : ses pattes avant fauchent.
        _atk("fauchee", "Fauchée de pattes", "melee", 2, 80, 0.7, 0.3, 0.6, 2.2, *CLASSIC, knockback=240,
             sound="sounds/slash.wav"),
        # Ses trois lunes tournent autour d'elle 3 s, à 90 px : on passe entre elles.
        _atk("couronne_de_lunes", "Couronne de lunes", "orbit", 1, 600, 0.8, 0.2, 0.5, 4.0, *CLASSIC, projectile="lunette",
             projectileRadius=7, count=3, radius=90, spread=120, duration=3.0, knockback=180),
        # Deux lunes lancées en cloche qui rebondissent trois fois de rocher en rocher (la Bombe plasma, retournée).
        _atk("lunes_rebondies", "Lunes rebondies", "arc", 1, 520, 0.8, 0.3, 0.5, 2.6, *CLASSIC, projectile="lunette",
             projectileSpeed=220, gravity=420, count=2, spread=40, lead=0.5, bounces=3, bounceSpeed=0.8, bounceDamping=0.3,
             projectileRadius=6, origin=[30, -30], knockback=150, hitEffect="crystal_shatter",
             sound="sounds/boomerang_throw.wav"),
        # Une volée de petites lunes droit sur Nova, en trois rafales de deux : on saute entre les rafales.
        _atk("volee_de_lunes", "Volée de lunes", "spread", 1, 420, 0.7, 0.7, 0.5, 2.6, *CLASSIC, projectile="lunette",
             projectileSpeed=300, gravity=0, count=2, spread=22, bursts=3, burstInterval=0.3, lead=0.6, projectileRadius=6,
             origin=[30, -30], knockback=140, hitEffect="crystal_shatter", sound="sounds/boomerang_throw.wav"),
        # Son fil d'argent balaie 90° devant elle.
        _atk("fil_d_argent", "Fil d'argent", "laser", 1, 420, 1.0, 1.2, 0.7, 5.0, "telegraph_fil", "fil",
             laserLength=420, sweepDegrees=90, beamTexture="frost", beamWidth=8, color=OPALE, origin=[30, -40],
             knockback=180, sound="sounds/supernova.wav"),
        # Le puits des marées : le vide est tiré vers elle 3,5 s (toujours moins vite que Nova ne court).
        _atk("puits_des_marees", "Puits des marées", "well", 1, 520, 0.9, 0.2, 0.7, 9.0, *CLASSIC, pull=70, radius=24,
             duration=3.5, knockback=220, sound="sounds/inhale.wav"),
        # Trois cibles se verrouillent sur Nova, l'une après l'autre ; un météore tombe sur chacune.
        _atk("meteores", "Météores verrouillés", "missile", 2, 900, 0.7, 0.3, 0.6, 6.0, *CLASSIC, count=3,
             burstInterval=0.9, stagger=0.3, duration=0.8, radius=30, knockback=240, sound="sounds/golem_slam.wav"),
        _atk("ponte", "Ponte de Lunules", "summon", 0, 900, 0.9, 0.4, 0.8, 11, *CLASSIC, summonId="lunule", summonCount=2,
             maxSummoned=3, sound="sounds/boss_roar.wav"),
    ]
    first = ["fauchee", "couronne_de_lunes", "lunes_rebondies", "volee_de_lunes"]
    second = first + ["fil_d_argent", "puits_des_marees"]
    third = second + ["meteores", "ponte"]
    d = enemy("fileuse_orbites", "La Fileuse d'orbites",
              "Une araignée de la nuit entre les lunes, l'abdomen fait d'une petite lune. Elle file les orbites de l'Archipel "
              "et y tient trois lunes au bout de ses fils.",
              "miniboss", [60, 60], 80, attacks, flying=True, movement="fly", reaction="keepDistance", speed=90,
              chase=1.2, contact=2, knockback=1, detect=420, attack_range=260, lose=2400, preferred=150,
              mult={"explosion": 1.2, "charge_shot": 1.2}, score=7200, drops=[health(1.0), energy(1.0)], light=GLACE,
              radius=120, sounds=sounds(death="boss_roar", alert="boss_roar"), los=False)
    d["boss"] = {"title": "LA FILEUSE D'ORBITES, GARDIENNE DE L'ARCHIPEL", "barColor": LUNE, "enrageTime": 75, "phases": [
        phase("La couronne", 1.0, first, lightColor=GLACE),
        phase("Le fil d'argent", 0.66, second, 1.1, 0.9, "La Fileuse tend son fil d'argent : le vide se met à tirer !",
              lightColor=OPALE),
        phase("La pluie d'étoiles filantes", 0.33, third, 1.2, 0.8,
              "Les étoiles se décrochent : la Fileuse appelle ses Lunules !", summon=True, lightColor=OR),
    ]}
    return d


def toutes():
    """Les définitions, dans l'ordre où elles sont écrites : les huit créatures et la gardienne (30 décembre), puis (1er
    janvier) les douze créatures de la seconde vague et les neuf autres boss (outremonde_archipel_faune.py,
    outremonde_archipel_boss.py)."""
    import outremonde_archipel_boss
    import outremonde_archipel_faune
    return creatures() + [fileuse_orbites()] + outremonde_archipel_faune.toutes() + outremonde_archipel_boss.tous()


# 1er janvier : les créatures de l'Archipel passent aussi par « des créatures plus vives » (des tirs qui visent où Nova sera),
# comme celles des régions ouvertes ; la région reste fermée (tools/levelgen/outremonde_archipel.py, OUVERTE).
import outremonde_creatures_vives  # noqa: E402
outremonde_creatures_vives.OUVERTES.add("archipel")
