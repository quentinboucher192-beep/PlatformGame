"""La faune du ciel de la Mer de nuages (1er janvier) : douze créatures ordinaires de plus (vingt avec les huit d'avant),
écrites dans data/enemies par tools/contentgen/outremonde.py (région « nuages ») et posées dans les salles de la région par
tools/levelgen/outremonde_nuages_faune.py, chacune à partir de sa distance à l'entrée de la région (son FAUNE_DES).

La règle de la région (le joueur) : aucune salle n'a de sol, sous les nuages le trou noir ; toutes volent. Chacune joue d'une
règle que le moteur sait déjà, tournée vers le vide ou vers un effet néfaste :

  Brisaile (brisaile)      un goéland de grain : sa rafale pousse vers le bord (« gust »), puis il fond sur toi (« lunge »).
  Grêlinette (grelinette)  une fée de grêle : trois éclats de glace en éventail qui ralentissent.
  Orageon (orageon)        un petit nuage d'orage : ses étincelles tombent en pluie autour de toi et paralysent.
  Flammèche (flammeche)    un martinet de braise : ses braises brûlent, son piqué aussi.
  Volétine (voletine)      un cerf-volant de papier : son fil balaie le ciel à ta hauteur (« sweep ») ; saute-le.
  Ombrelune (ombrelune)    une phalène de nuit : elle s'efface et reparaît sur toi (« blink »), ses ailes empoisonnent.
  Bulleciel (bulleciel)    une méduse à bulles : une couronne de bulles tourne autour d'elle (« orbit »).
  Arcelet (arcelet)        une anguille d'arc-en-ciel : son rayon court balaie le ciel et brûle (« laser »).
  Tournevent (tournevent)  une petite trombe : elle t'aspire vers elle (« vortex ») et cogne au contact.
  Plumeau (plumeau)        un oiseau-plume : ses plumes te suivent un moment (« homing ») et ralentissent.
  Nimbule (nimbule)        un mouton de nuage : son bêlement roule en anneau (« ring ») et paralyse.
  Comételle (cometelle)    une hirondelle-comète : deux piqués à la suite, une traînée de feu derrière elle.

Les passes de toutes les créatures ordinaires des régions ouvertes s'appliquent ensuite (outremonde_durcir.py, puis
outremonde_creatures_vives.py : des tirs plus vifs, qui visent où Nova sera). Aucune règle neuve du moteur.
"""
from bosses import _atk  # noqa: E402
from drakonys import enemy  # noqa: E402

SKY = "#ffe066"
PRES = ("telegraph_pique", "pique")
LOIN = ("telegraph", "attack")


def _vol(id, name, desc, size, hp, attacks, score, light=SKY, **kw):
    kw.setdefault("reaction", "keepDistance")
    return enemy(id, name, desc, "flying", size, hp, attacks, flying=True, movement="fly", knockback=kw.pop("knockback", 0.3),
                 detect=kw.pop("detect", 260), lose=kw.pop("lose", 320), score=score,
                 drops=[{"type": "energy_orb", "chance": 0.35}], light=light, radius=26, los=False, **kw)


def tous():
    brisaile = _vol(
        "brisaile", "Brisaile",
        "Un goéland de grain, gris et blanc. Sa rafale te pousse vers le bord du nuage, puis il fond sur toi.",
        [22, 16], 4,
        [_atk("rafale_de_grain", "Rafale de grain", "gust", 0, 220, 0.8, 1.6, 0.6, 5.0, *LOIN, pull=70, duration=1.6,
              burstInterval=0.6, count=1, spread=8, projectileSpeed=80, projectile="rafale", knockback=0),
         _atk("coup_de_bec", "Coup de bec", "lunge", 1, 90, 0.6, 0.3, 0.6, 2.2, *PRES, lungeSpeed=260, knockback=160)],
        210, speed=62, chase=1.2, attack_range=220, preferred=110)
    grelinette = _vol(
        "grelinette", "Grêlinette",
        "Une petite fée de grêle aux ailes de givre. Elle lance trois éclats de glace qui engourdissent les jambes.",
        [16, 18], 3,
        [_atk("eclats_de_grele", "Éclats de grêle", "spread", 1, 240, 0.65, 0.2, 0.6, 2.6, *LOIN, projectile="ice_shard",
              projectileSpeed=200, count=3, spread=16, gravity=0, projectileRadius=4, knockback=120, slow=0.5, slowDuration=1.6,
              hitEffect="hit_spark", sound="sounds/freeze.wav")],
        190, light="#a8d8ff", speed=52, chase=1.1, attack_range=240, preferred=130)
    orageon = _vol(
        "orageon", "Orageon",
        "Un petit nuage noir qui gronde tout seul. Ses étincelles tombent autour de toi, et celle qui touche paralyse.",
        [22, 16], 4,
        [_atk("pluie_d_etincelles", "Pluie d'étincelles", "rain", 1, 260, 0.75, 0.3, 0.6, 3.4, *LOIN, projectileSpeed=140,
              count=3, spread=50, lead=0.5, rainHeight=110, knockback=120, warningEffect="eruption_warning_spore",
              projectile="etincelle_orage", gravity=0, projectileRadius=5, stun=0.5, hitEffect="hit_spark",
              sound="sounds/laser_charge.wav")],
        210, speed=40, chase=1.1, attack_range=260, preferred=120)
    flammeche = _vol(
        "flammeche", "Flammèche",
        "Un petit martinet de braise, la queue en flamme. Ses braises brûlent, et il pique sur toi comme une étincelle.",
        [18, 14], 3,
        [_atk("braise", "Braise", "projectile", 1, 230, 0.6, 0.2, 0.6, 2.4, *LOIN, projectile="ember", projectileSpeed=200,
              gravity=0, count=1, projectileRadius=4, knockback=120, burn=1.6, hitEffect="hit_spark", sound="sounds/fireball.wav"),
         _atk("pique_ardent", "Piqué ardent", "lunge", 1, 110, 0.6, 0.3, 0.6, 2.8, *PRES, lungeSpeed=300, knockback=150,
              burn=1.6)],
        220, light="#ff8a3c", speed=66, chase=1.3, attack_range=230, preferred=110)
    voletine = _vol(
        "voletine", "Volétine",
        "Un petit cerf-volant de papier qui vole tout seul. Son fil balaie le ciel à ta hauteur : saute par-dessus.",
        [18, 22], 4,
        [_atk("fil_de_papier", "Fil de papier", "sweep", 1, 260, 0.8, 0.4, 0.8, 3.6, *LOIN, count=1, projectile="fil_noir",
              projectileSpeed=220, height=26, projectileRadius=5, burstInterval=1.1, knockback=150, hitEffect="hit_spark")],
        200, light="#ff7c6a", speed=48, chase=1.1, attack_range=260, preferred=140)
    ombrelune = _vol(
        "ombrelune", "Ombrelune",
        "Une grande phalène de nuit, des lunes pâles sur les ailes. Elle s'efface et reparaît contre toi : sa poudre empoisonne.",
        [20, 16], 4,
        [_atk("pas_de_phalene", "Pas de phalène", "blink", 1, 220, 0.75, 0.4, 0.7, 3.4, *PRES, minRange=60, radius=36,
              knockback=150, poison=4.0, projectile="eclat_lune", sound="sounds/teleport_in.wav")],
        230, light="#b48cff", speed=46, chase=1.1, attack_range=220, preferred=120)
    bulleciel = _vol(
        "bulleciel", "Bulleciel",
        "Une méduse transparente qui souffle des bulles de brume : elles tournent autour d'elle et crèvent sur toi.",
        [20, 22], 5,
        [_atk("ronde_de_bulles", "Ronde de bulles", "orbit", 1, 100, 0.8, 2.6, 0.7, 4.0, *LOIN, count=4, spread=120, radius=46,
              duration=2.6, projectileRadius=6, knockback=140, projectile="bulle_brume", sound="sounds/inhale.wav")],
        210, light="#dcd8f8", speed=36, chase=1.0, attack_range=100, preferred=60, reaction="chase")
    arcelet = _vol(
        "arcelet", "Arcelet",
        "Une petite anguille aux couleurs de l'arc-en-ciel. Elle se tend, puis son rayon balaie le ciel devant elle et brûle.",
        [26, 12], 4,
        [_atk("rayon_d_arcelet", "Rayon d'arcelet", "laser", 1, 200, 0.8, 0.8, 0.7, 4.0, *LOIN, laserLength=190,
              sweepDegrees=50, color="#ff9ad0", beamTexture="prism", beamWidth=8, knockback=150, burn=1.6)],
        230, light="#ff7cc0", speed=50, chase=1.1, attack_range=200, preferred=120)
    tournevent = _vol(
        "tournevent", "Tournevent",
        "Une petite trombe de vent qui tourne sur elle-même. Elle t'aspire vers son cœur, et son cœur cogne.",
        [18, 24], 5,
        [_atk("aspiration", "Aspiration", "vortex", 1, 160, 0.8, 1.6, 0.7, 4.2, *LOIN, pull=70, duration=1.6, minRange=30,
              knockback=180)],
        220, light="#9fe8e0", speed=44, chase=1.2, attack_range=160, preferred=70, contact=1, knockback=0.6)
    plumeau = _vol(
        "plumeau", "Plumeau",
        "Un oiseau tout en duvet, qui lance ses plumes : elles te suivent un moment, et celle qui touche alourdit tes pas.",
        [18, 16], 3,
        [_atk("plumes_chercheuses", "Plumes chercheuses", "projectile", 1, 260, 0.7, 0.25, 0.6, 3.0, *LOIN, projectile="feather",
              projectileSpeed=240, count=2, spread=20, homing=1.8, homingTime=1.8, gravity=0, projectileRadius=4,
              knockback=110, slow=0.5, slowDuration=1.6, hitEffect="hit_spark", sound="sounds/enemy_shoot.wav")],
        200, light="#f4f2ff", speed=50, chase=1.1, attack_range=260, preferred=130)
    nimbule = _vol(
        "nimbule", "Nimbule",
        "Un mouton de nuage qui flotte, la laine pleine d'orage. Quand il bêle, le tonnerre roule en cercle autour de lui.",
        [24, 20], 6,
        [_atk("belement_d_orage", "Bêlement d'orage", "ring", 1, 180, 0.85, 1.0, 0.8, 4.2, *LOIN, projectileSpeed=150,
              radius=170, spread=70, knockback=160, stun=0.5, sound="sounds/golem_slam.wav")],
        230, speed=34, chase=1.0, attack_range=180, preferred=90, knockback=0.6)
    cometelle = _vol(
        "cometelle", "Comételle",
        "Une hirondelle à la queue de comète. Elle pique deux fois sur toi, et derrière elle l'air brûle un moment.",
        [20, 14], 3,
        [_atk("double_comete", "Double comète", "dive", 1, 240, 0.65, 0.2, 0.7, 3.2, *PRES, lungeSpeed=420, count=2, radius=70,
              lead=0.5, burstInterval=0.5, knockback=160, trail="fire", trailDuration=1.4, trailSpacing=18, trailDamage=1)],
        240, light="#ffc870", speed=72, chase=1.3, attack_range=240, preferred=150, reaction="above")
    return [brisaile, grelinette, orageon, flammeche, voletine, ombrelune, bulleciel, arcelet, tournevent, plumeau, nimbule,
            cometelle]


IDS = ["brisaile", "grelinette", "orageon", "flammeche", "voletine", "ombrelune", "bulleciel", "arcelet", "tournevent", "plumeau",
       "nimbule", "cometelle"]
