"""Les Sables creux à dix boss (1er janvier) : la Reine des sables, leur gardienne, et neuf autres, comme aux Racines
suspendues : quatre champions (type de salle « champion », variantes 1 à 4) et cinq seigneurs des lieux (type « seigneur »,
variantes 1 à 5), chacun dans l'arène de sa salle (tools/levelgen/outremonde_sables.py, BOSS ; tools/levelgen/
outremonde_salles.py, CHAMPION, CHAMPIONS et SEIGNEURS, entrée « sables »). Écrits dans data/enemies par
tools/contentgen/outremonde.py (région « sables »), puis durcis comme tous les boss de L'Outremonde
(outremonde_boss_durs.durcir : +1 cœur par coup, le ralentissement du sable sur les coups de près, le poison sur le tir le
plus fort, plus de PV, plus vite au contact).

Le joueur les voulait bien plus durs : chacun vient au corps à corps (une attaque de près au moins dans chaque phase, et
la poursuite), tire vite (de 300 à 420 px/s, la limite de ce qui se lit : outremonde_durcir.SHOT_MAX) et porte en plus ses
propres effets néfastes, choisis par sa nature (le verre brûle, la foudre paralyse, le dard empoisonne, le sable ralentit).
Tous leurs types d'attaque sont déjà dans le moteur : aucune règle de simulation ne change.

Les champions :
  bousier       Le Bousier d'ocre : il roule une boule de grès plus grosse que lui (« shell »), la lance, la reprend ;
                sa corne soulève et étourdit.
  scolopendre   La Scolopendre de verre : cent pattes de verre fondu ; elle court sur Nova, mord (poison), et sa queue
                balaie la salle d'éclats brûlants.
  charognard    Le Charognard des dunes : un vautour d'os et de plumes sèches ; il pique en deux temps, lâche une volée de
                plumes, et soulève une rafale de sable qui repousse.
  ceraste       Le Céraste : la vipère à cornes ; elle plonge dans le sable et ressort sous Nova, crache un venin rapide.

Les seigneurs des lieux :
  trombe        La Trombe : un tourbillon de sable qui a pris une âme ; elle aspire, fait tourner une couronne de grains et
                fond sur Nova.
  fourmilion    Le Fourmilion : au fond de son entonnoir, il attire Nova vers ses mandibules et fait crouler la salle.
  obelisque     L'Obélisque : une pierre levée qui marche ; ses colonnes de soleil brûlent, ses runes éclatent, il bascule
                de tout son poids.
  fulgurine     La Fulgurine : un arbre de verre né de la foudre tombée dans le sable ; ses rayons rebondissent, sa décharge
                paralyse.
  scorpion_ambre  Le Scorpion d'ambre : ses pinces broient, son dard empoisonne de loin, sa cage d'ambre l'enferme avec Nova.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy, phase  # noqa: E402

FULGURITE, SALT, SAND = "#08f0e2", "#e8f6ee", "#ffd69a"
OCRE, AMBRE, VERRE, OS, VENIN, SOLEIL = "#e0a050", "#ffb347", "#7ff0ff", "#efe4c8", "#9cff5a", "#ffe08a"

# Les tirs des boss des Sables (animations/outremonde_projectiles_sables_boss.json).
BOULE = dict(projectile="boule_ocre", projectileRadius=6, hitEffect="burrow_dirt", sound="sounds/slime_split.wav")
ECLAT = dict(projectile="eclat_verre", gravity=0, projectileRadius=4, hitEffect="rock_shatter", sound="sounds/shell_shatter.wav")
PLUME = dict(projectile="plume_os", gravity=0, projectileRadius=4, hitEffect="slam_dust", sound="sounds/bat_screech.wav")
VENINS = dict(projectile="venin", gravity=0, projectileRadius=4, hitEffect="spores", sound="sounds/poison_hit.wav")
GRAIN = dict(projectile="tourbillon", gravity=0, projectileRadius=5, hitEffect="burrow_dirt", sound="sounds/spiral.wav")
DARD = dict(projectile="dard_ambre", gravity=0, projectileRadius=4, hitEffect="rock_shatter", sound="sounds/enemy_shoot.wav")
FOUDRE = dict(projectile="etincelle_verre", gravity=0, projectileRadius=4, hitEffect="hit_spark", sound="sounds/laser_fire.wav")
GEYSER = dict(projectile="jet_sable", projectileRadius=6, warningEffect="shockwave_dust", eruptionEffect="burrow_dirt",
              hitEffect="burrow_dirt")
SLOW = dict(slow=0.5, slowDuration=1.8)


def _sons():
    return {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/boss_roar.wav", "alert": "sounds/boss_roar.wav"}


def _bete(id, name, title, desc, size, hp, attacks, phases, light, *, enrage=60, **kw):
    """Un boss des Sables : `bossKind` champion (la petite barre : le gardien reste la Reine), 2 500 points, un orbe de vie
    et un d'énergie à sa chute, le vif de tous les seigneurs des lieux."""
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000,
              score=2500, drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}],
              light=light, radius=90, los=False, sounds=_sons(), **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": enrage, "phases": phases}
    d["bossKind"] = "champion"
    return d


# ====================================================================== les champions
def bousier():
    return _bete(
        "bousier", "Le Bousier d'ocre", "LE BOUSIER D'OCRE, ROULEUR DE DUNES",
        "Un scarabée d'ocre qui roule devant lui une boule de grès plus grosse que lui : il la lance sur toi, la "
        "reprend, et sa corne te soulève.", [52, 44], 48,
        [_atk("coup_de_corne", "Coup de corne", "melee", 2, 62, 0.5, 0.25, 0.5, 1.2, *CLASSIC, knockback=280, stun=0.5,
              sound="sounds/golem_slam.wav"),
         _atk("boule_roulante", "Boule roulante", "shell", 2, 560, 0.5, 0.3, 0.35, 2.0, "telegraph_boule", "boule",
              lungeSpeed=520, bounces=1, duration=1.1, vulnerability=1.5, armor=0.35, knockback=260, stun=0.4,
              sound="sounds/dash.wav"),
         _atk("grenaille_d_ocre", "Grenaille d'ocre", "arc", 1, 620, 0.45, 0.3, 0.35, 1.1, "telegraph_jet", "jet",
              minRange=90, projectileSpeed=340, gravity=760, count=3, spread=26, lead=0.8, origin=[20, -30],
              knockback=150, **SLOW, **BOULE),
         _atk("grand_roule", "Grand roulé", "charge", 2, 660, 0.5, 0.55, 0.45, 2.0, "telegraph_boule", "boule",
              minRange=80, lungeSpeed=380, knockback=300, stun=0.6, sound="sounds/dash.wav"),
         _atk("eboulement", "Éboulement", "quake", 2, 1400, 0.8, 0.2, 0.6, 7.0, "telegraph_jet", "jet",
              duration=2.6, burstInterval=0.7, projectile="boule_ocre", count=3, spread=150, radius=20, height=40,
              stagger=0.6, arms=2, projectileRadius=9, gravity=900, projectileSpeed=0, knockback=240)],
        [phase("Boule au pied", 1.0, ["coup_de_corne", "boule_roulante", "grenaille_d_ocre", "grand_roule"], lightColor=OCRE),
         phase("Dune en marche", 0.5, ["coup_de_corne", "boule_roulante", "grenaille_d_ocre", "grand_roule", "eboulement"],
               1.15, 0.85, "Le Bousier d'ocre s'emballe : toute la dune roule avec lui !", lightColor=AMBRE)],
        OCRE, movement="guard", reaction="chase", speed=54, chase=1.7, attack_range=320, preferred=60,
        mult={"ground_pound": 1.3})


def scolopendre():
    return _bete(
        "scolopendre", "La Scolopendre de verre", "LA SCOLOPENDRE DE VERRE, CENT PATTES DE FOUDRE",
        "Cent pattes de verre fondu, un corps d'anneaux qui tintent : elle court sur toi, mord, et sa queue fouette la "
        "salle d'éclats qui brûlent.", [64, 28], 46,
        [_atk("morsure_de_verre", "Morsure de verre", "melee", 2, 52, 0.5, 0.2, 0.6, 1.6, *CLASSIC, knockback=240,
              poison=5.0, sound="sounds/slash.wav"),
         _atk("ruee_des_cent_pattes", "Ruée des cent pattes", "charge", 2, 480, 0.65, 0.7, 0.9, 2.8, "telegraph_ruee",
              "ruee", minRange=80, lungeSpeed=400, knockback=260, sound="sounds/dash.wav"),
         _atk("eclats_brulants", "Éclats brûlants", "spread", 1, 460, 0.55, 0.25, 0.45, 1.9, "telegraph_eclats", "eclats",
              minRange=0, projectileSpeed=400, count=5, spread=44, lead=0.6, origin=[26, -14], knockback=150,
              burn=2.0, **ECLAT),
         _atk("fouet_caudal", "Fouet caudal", "sweep", 2, 560, 0.7, 0.4, 1.2, 3.6, "telegraph_fouet", "fouet",
              count=1, projectileSpeed=380, height=24, vulnerability=2, knockback=220, burn=2.0, weight=2.0, **ECLAT)],
        [phase("Anneaux froids", 1.0, ["morsure_de_verre", "ruee_des_cent_pattes", "eclats_brulants", "fouet_caudal"], lightColor=VERRE),
         phase("Verre en fusion", 0.5, ["morsure_de_verre", "ruee_des_cent_pattes", "eclats_brulants", "fouet_caudal"],
               1.2, 0.85, "La Scolopendre de verre rougit : ses éclats brûlent !", lightColor="#ff9a5a")],
        VERRE, movement="guard", reaction="chase", speed=62, chase=1.6, attack_range=200, preferred=50,
        mult={"charge_shot": 1.3})


def charognard():
    return _bete(
        "charognard", "Le Charognard des dunes", "LE CHAROGNARD DES DUNES, AILES D'OS",
        "Un vautour d'os blanchi et de plumes sèches qui tourne au-dessus des dunes : il pique en deux temps, lâche ses "
        "plumes comme des lames, et soulève le sable d'un battement.", [60, 40], 44,
        [_atk("serres", "Serres", "melee", 2, 60, 0.45, 0.25, 0.5, 1.3, *CLASSIC, knockback=240, poison=5.0,
              sound="sounds/slash.wav"),
         _atk("double_pique", "Double piqué", "dive", 2, 480, 0.55, 0.2, 0.4, 2.0, "telegraph_pique", "pique",
              lungeSpeed=560, count=2, radius=72, lead=0.5, burstInterval=0.5, knockback=240,
              sound="sounds/bat_screech.wav"),
         _atk("plumes_lames", "Plumes-lames", "spread", 1, 480, 0.55, 0.25, 0.45, 1.8, *CLASSIC, minRange=0,
              projectileSpeed=410, count=3, spread=22, bursts=2, burstInterval=0.35, lead=0.5, origin=[10, 8],
              knockback=150, **PLUME),
         _atk("rafale_de_sable", "Rafale de sable", "gust", 1, 280, 0.6, 1.3, 0.5, 3.6, "telegraph_rafale", "rafale",
              pull=150, duration=1.3, burstInterval=0.5, count=1, spread=8, projectileSpeed=90, knockback=160,
              **GRAIN, **SLOW)],
        [phase("Ronde haute", 1.0, ["serres", "double_pique", "plumes_lames", "rafale_de_sable"], lightColor=OS),
         phase("Faim des dunes", 0.5, ["serres", "double_pique", "plumes_lames", "rafale_de_sable"], 1.15, 0.85,
               "Le Charognard des dunes a faim : il soulève le désert !", lightColor=AMBRE)],
        OS, flying=True, movement="fly", reaction="chase", speed=66, chase=1.7, attack_range=320, preferred=70,
        mult={"wave": 1.3})


def ceraste():
    return _bete(
        "ceraste", "Le Céraste", "LE CÉRASTE, VIPÈRE À CORNES",
        "La vipère à cornes des grandes dunes : elle plonge dans le sable et ressort sous tes pieds, et son venin vole "
        "plus vite que toi.", [60, 30], 46,
        [_atk("morsure_cornue", "Morsure cornue", "melee", 2, 56, 0.5, 0.2, 0.6, 1.7, *CLASSIC, knockback=250,
              poison=6.0, sound="sounds/slash.wav"),
         _atk("plongee", "Plongée", "blink", 2, 640, 0.7, 0.35, 0.9, 3.0, "telegraph_plongee", "plongee",
              minRange=90, radius=56, knockback=260, poison=6.0, sound="sounds/burrow.wav"),
         _atk("crachat_de_venin", "Crachat de venin", "projectile", 1, 480, 0.55, 0.2, 0.45, 1.9, "telegraph_crachat",
              "crachat", minRange=60, projectileSpeed=420, count=1, spread=0, lead=0.7, origin=[28, -14],
              knockback=140, poison=5.0, **VENINS),
         _atk("sillage_de_cornes", "Sillage de cornes", "eruption", 1, 600, 0.7, 0.3, 0.6, 3.4, "telegraph_plongee",
              "plongee", minRange=60, projectileSpeed=240, gravity=600, count=7, spread=30, stagger=0.08, lead=0.7,
              knockback=190, **GEYSER)],
        [phase("Sous le sable", 1.0, ["morsure_cornue", "plongee", "crachat_de_venin"], lightColor=VENIN),
         phase("Mue", 0.5, ["morsure_cornue", "plongee", "crachat_de_venin", "sillage_de_cornes"], 1.15, 0.85,
               "Le Céraste mue : ses cornes labourent le sable !", lightColor=SAND)],
        VENIN, movement="guard", reaction="chase", speed=54, chase=1.6, attack_range=200, preferred=50,
        mult={"charge_shot": 1.2})


# ====================================================================== les seigneurs des lieux
def trombe():
    return _bete(
        "trombe", "La Trombe", "LA TROMBE, SABLE QUI DANSE",
        "Un tourbillon de sable qui a pris une âme : il t'aspire vers son œil, fait tourner autour de lui une couronne "
        "de grains et fond sur toi.", [48, 64], 50,
        [_atk("cinglee", "Cinglée", "dive", 2, 480, 0.45, 0.2, 0.35, 1.1, "telegraph_cinglee", "cinglee",
              lungeSpeed=600, count=1, radius=70, lead=0.5, burstInterval=0.3, knockback=240,
              sound="sounds/dash.wav"),
         _atk("oeil_du_vent", "Œil du vent", "vortex", 1, 420, 0.55, 0.3, 0.4, 2.4, "telegraph_oeil", "oeil",
              pull=170, duration=1.6, knockback=200, **SLOW, sound="sounds/inhale.wav"),
         _atk("couronne_de_grains", "Couronne de grains", "orbit", 2, 400, 0.5, 1.2, 0.35, 2.2, "telegraph_oeil", "oeil",
              count=5, spread=90, radius=80, duration=1.2, knockback=200, **GRAIN),
         _atk("spirale_de_poussiere", "Spirale de poussière", "spiral", 1, 420, 0.55, 1.2, 0.4, 2.4, "telegraph_oeil",
              "oeil", projectileSpeed=260, arms=4, spread=16, burstInterval=0.12, duration=1.2, knockback=150, **GRAIN)],
        [phase("Vent levé", 1.0, ["cinglee", "oeil_du_vent", "couronne_de_grains", "spirale_de_poussiere"], lightColor=SAND),
         phase("Tempête", 0.5, ["cinglee", "oeil_du_vent", "couronne_de_grains", "spirale_de_poussiere"], 1.2, 0.85,
               "La Trombe devient tempête : le sable tourne de partout !", lightColor=AMBRE)],
        SAND, flying=True, movement="fly", reaction="chase", speed=70, chase=1.7, attack_range=320, preferred=60,
        mult={"impulse": 1.3})


def fourmilion():
    return _bete(
        "fourmilion", "Le Fourmilion", "LE FOURMILION, MAÎTRE DE L'ENTONNOIR",
        "Une larve grosse comme une barque au fond de son entonnoir : tout ce qui marche autour glisse vers ses "
        "mandibules, et le plafond lui tombe dessus quand il tape le sol.", [60, 36], 54,
        [_atk("mandibules", "Mandibules", "melee", 3, 64, 0.45, 0.25, 0.5, 1.2, *CLASSIC, knockback=280, stun=0.5,
              sound="sounds/slash.wav"),
         _atk("entonnoir", "Entonnoir", "well", 1, 660, 0.6, 1.8, 0.35, 3.6, "telegraph_entonnoir", "entonnoir",
              pull=130, radius=26, duration=1.8, knockback=200, **SLOW),
         _atk("jet_de_sable", "Jet de sable", "arc", 1, 620, 0.55, 0.3, 0.45, 1.7, "telegraph_jet", "jet", minRange=0,
              projectileSpeed=360, gravity=780, count=4, spread=30, lead=0.8, origin=[24, -20], knockback=140,
              projectile="motte_lourde", projectileRadius=5, hitEffect="burrow_dirt", sound="sounds/slime_split.wav",
              **SLOW),
         _atk("bond_du_fond", "Bond du fond", "leap", 2, 560, 0.65, 0.3, 0.6, 2.6, "telegraph_bond", "bond",
              minRange=70, leapTime=0.7, projectileSpeed=220, knockback=260, quake=True, stun=0.6, lead=0.6,
              sound="sounds/golem_slam.wav"),
         _atk("effondrement", "Effondrement", "quake", 2, 1500, 0.8, 0.2, 0.6, 7.0, "telegraph_entonnoir", "entonnoir",
              duration=3.0, burstInterval=0.75, projectile="jarre", count=3, spread=150, radius=20, height=42,
              stagger=0.6, arms=2, projectileRadius=8, gravity=900, projectileSpeed=0, knockback=240)],
        [phase("Au fond du trou", 1.0, ["mandibules", "entonnoir", "jet_de_sable", "bond_du_fond"], lightColor=SAND),
         phase("La salle croule", 0.5, ["mandibules", "entonnoir", "jet_de_sable", "bond_du_fond", "effondrement"], 1.15,
               0.85, "Le Fourmilion sort de son trou : la salle croule !", lightColor=OCRE)],
        SAND, movement="guard", reaction="chase", speed=40, chase=1.5, attack_range=200, preferred=60,
        mult={"ground_pound": 1.3})


def obelisque():
    return _bete(
        "obelisque", "L'Obélisque", "L'OBÉLISQUE, PIERRE QUI MARCHE",
        "Une pierre levée couverte de runes qui s'est mise à marcher : ses runes appellent des colonnes de soleil, et "
        "elle bascule sur toi de tout son poids.", [40, 84], 58,
        [_atk("bascule", "Bascule", "slam", 3, 160, 0.7, 0.3, 0.8, 2.4, "telegraph_bascule", "bascule",
              projectileSpeed=300, knockback=300, stun=0.5, sound="sounds/golem_slam.wav"),
         _atk("coup_de_socle", "Coup de socle", "melee", 2, 54, 0.5, 0.2, 0.6, 1.8, *CLASSIC, knockback=260,
              sound="sounds/golem_slam.wav"),
         _atk("colonnes_de_soleil", "Colonnes de soleil", "sunbeam", 2, 520, 0.7, 0.5, 0.5, 3.0, "telegraph_soleil",
              "soleil", count=3, lead=0.5, burstInterval=0.4, radius=16, duration=0.35, knockback=160, burn=2.4),
         _atk("runes_eclatees", "Runes éclatées", "glyph", 2, 420, 0.65, 0.4, 0.5, 3.0, "telegraph_soleil", "soleil",
              count=4, spread=40, radius=16, height=44, burstInterval=0.4, stagger=0.1, duration=2.2, knockback=170,
              burn=2.0),
         _atk("rayon_zenithal", "Rayon zénithal", "laser", 2, 360, 0.75, 0.7, 0.6, 4.0, "telegraph_soleil", "soleil",
              laserLength=340, sweepDegrees=80, origin=[6, -76], beamWidth=10, color=SOLEIL, beamTexture="star",
              knockback=170, burn=2.4, sound="sounds/laser_fire.wav")],
        [phase("Pierre levée", 1.0, ["bascule", "coup_de_socle", "colonnes_de_soleil", "runes_eclatees"],
               lightColor=SOLEIL),
         phase("Midi", 0.5, ["bascule", "coup_de_socle", "colonnes_de_soleil", "runes_eclatees", "rayon_zenithal"], 1.2,
               0.85, "L'Obélisque s'embrase : le soleil de midi tombe de ses runes !", lightColor="#ff9a5a")],
        SOLEIL, movement="guard", reaction="chase", speed=36, chase=1.5, attack_range=180, preferred=50,
        mult={"charge_shot": 1.2})


def fulgurine():
    return _bete(
        "fulgurine", "La Fulgurine", "LA FULGURINE, FOUDRE PRISE DANS LE SABLE",
        "Un arbre de verre né de la foudre tombée dans les dunes : ses rayons rebondissent d'un mur à l'autre, et sa "
        "décharge te cloue sur place.", [44, 60], 52,
        [_atk("decharge", "Décharge", "melee", 2, 58, 0.5, 0.25, 0.6, 1.8, *CLASSIC, knockback=240, stun=0.7,
              sound="sounds/laser_fire.wav"),
         _atk("pas_de_foudre", "Pas de foudre", "blink", 2, 620, 0.55, 0.35, 0.6, 2.2, "telegraph_foudre", "foudre",
              minRange=90, radius=56, knockback=250, stun=0.7, sound="sounds/shadow_step.wav"),
         _atk("rayon_brise", "Rayon brisé", "prism", 2, 360, 0.75, 0.5, 0.5, 3.0, "telegraph_rayon", "rayon",
              laserLength=340, bounces=2, arms=0, beamTexture="prism", beamWidth=8, color=FULGURITE, origin=[0, -50],
              knockback=160, stun=0.5, sound="sounds/prism.wav"),
         _atk("onde_vitrifiee", "Onde vitrifiée", "ring", 1, 160, 0.7, 1.1, 0.6, 3.6, "telegraph_foudre", "foudre",
              projectileSpeed=320, radius=200, spread=80, knockback=170, stun=0.4, **FOUDRE),
         _atk("racine_de_verre", "Racine de verre", "tracker", 2, 480, 0.7, 0.2, 0.5, 3.2, "telegraph_rayon", "rayon",
              projectile="etincelle_verre", projectileSpeed=240, duration=2.4, radius=12, height=40,
              hitEffect="hit_spark", knockback=200, stun=0.5)],
        [phase("Verre froid", 1.0, ["decharge", "pas_de_foudre", "rayon_brise", "onde_vitrifiee", "racine_de_verre"], lightColor=FULGURITE),
         phase("Orage sec", 0.5, ["decharge", "pas_de_foudre", "rayon_brise", "onde_vitrifiee", "racine_de_verre"], 1.2,
               0.85, "La Fulgurine crépite : la foudre court sous le sable !", lightColor=SALT)],
        FULGURITE, movement="guard", reaction="chase", speed=44, chase=1.5, attack_range=300, preferred=60,
        mult={"wave": 1.2})


def scorpion_ambre():
    return _bete(
        "scorpion_ambre", "Le Scorpion d'ambre", "LE SCORPION D'AMBRE, DARD DU DÉSERT",
        "Un scorpion grand comme une charrette, taillé dans l'ambre : ses pinces broient, son dard t'empoisonne de loin, "
        "et sa cage d'ambre t'enferme avec lui.", [64, 44], 56,
        [_atk("pinces", "Pinces", "melee", 3, 60, 0.55, 0.25, 0.7, 1.9, *CLASSIC, knockback=270, stun=0.4,
              sound="sounds/slash.wav"),
         _atk("dard_d_ambre", "Dard d'ambre", "projectile", 2, 480, 0.55, 0.2, 0.45, 2.0, "telegraph_dard", "dard",
              minRange=70, projectileSpeed=420, count=1, spread=0, lead=0.8, origin=[6, -40], knockback=160,
              poison=6.0, **DARD),
         _atk("salve_de_dards", "Salve de dards", "spread", 1, 460, 0.6, 0.25, 0.5, 2.6, "telegraph_dard", "dard",
              minRange=70, projectileSpeed=380, count=5, spread=36, lead=0.6, origin=[6, -40], knockback=150,
              poison=4.0, **DARD),
         _atk("cage_d_ambre", "Cage d'ambre", "cage", 1, 900, 0.8, 0.2, 0.6, 7.0, "telegraph_cage", "cage",
              duration=3.4, radius=110, height=120, knockback=200, projectile="dard_ambre", projectileSpeed=160,
              burstInterval=0.4),
         _atk("charge_des_pinces", "Charge des pinces", "charge", 2, 480, 0.65, 0.7, 0.9, 3.0, "telegraph_charge",
              "charge", minRange=80, lungeSpeed=380, knockback=280, stun=0.5, sound="sounds/dash.wav")],
        [phase("Queue levée", 1.0, ["pinces", "dard_d_ambre", "salve_de_dards", "cage_d_ambre"], lightColor=AMBRE),
         phase("Ambre vive", 0.5, ["pinces", "dard_d_ambre", "salve_de_dards", "cage_d_ambre", "charge_des_pinces"], 1.2,
               0.85, "Le Scorpion d'ambre fonce, pinces ouvertes !", lightColor=VENIN)],
        AMBRE, movement="guard", reaction="chase", speed=46, chase=1.5, attack_range=200, preferred=60,
        mult={"impulse": 1.2})


CHAMPIONS = (bousier, scolopendre, charognard, ceraste)
SEIGNEURS = (trombe, fourmilion, obelisque, fulgurine, scorpion_ambre)


def tous():
    """Les neuf, champions d'abord (l'ordre du bestiaire : leur salle vient ensuite, tools/levelgen)."""
    return [f() for f in CHAMPIONS + SEIGNEURS]
