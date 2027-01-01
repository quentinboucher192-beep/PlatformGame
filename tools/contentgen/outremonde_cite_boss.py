"""La Cité des engrenages, « toutes les entités définitives » : neuf boss de plus (dix avec L'Horloge sans aiguilles, la
gardienne), comme les Lacs et la Forge : quatre champions et cinq seigneurs des lieux, chacun dans son arène de la Cité
(tools/levelgen/outremonde_cite.py, BOSS : l'arène du champion, outremonde_salles.arene_de_bete ; leurs bêtes sont rangées
dans les tables CHAMPION, CHAMPIONS et SEIGNEURS de tools/levelgen/outremonde_salles.py, entrée « cite »). Écrits dans
data/enemies par tools/contentgen/outremonde.py (région « cite »), puis durcis comme tous les boss de L'Outremonde
(outremonde_boss_durs.durcir : +1 cœur par coup, +1 encore de près à partir de la Cité, × 1,68 PV, la paralysie du choc des
engrenages de près et sur le plus fort tir, le corps à corps plus souvent).

Ce sont des pièces de la ville qui se sont mises à vivre, comme ses bêtes (tools/assetgen/characters/atelier_outremonde/cite/
fiches/_style.md) : ni tête, ni œil, ni cadran, ni aiguille, ni couronne dentée ; laiton terni, acier poli, émail fêlé, et le
cœur d'améthyste double. Elles bougent par crans : toutes leurs annonces restent sur la demi-mesure de la région (0,2 s).

Le joueur les trouvait trop faciles : chacune frappe de près (son coup le plus fort est au corps à corps, et elle y vient),
tire vite (300 à 400 px/s) et laisse un effet néfaste qui lui est propre, en plus du choc de la région : le poison du
vert-de-gris (la Herse, le Lustre), la brûlure des étincelles et du gaz (le Manège, le Réverbère noir), le ralentissement
(le Beffroi : le bourdon assourdit ; le Métronome : hors de la mesure ; le Remontoir : le ressort qui retient), la
paralysie (le Balancier, l'Échappement). Tout s'annonce (0,55 s au moins après le durcissement).

  Champions (l'arène du champion, trois leviers qui mettent la bête à nu) :
    beffroi        Le Beffroi, un clocher de fonte qui marche : coup de battant, volée de battants en cloche, glas en
                   anneau qui assourdit ; puis la pluie de cloches.
    herse          La Herse, une grille de porte de ville : elle tombe de tout son poids, crache ses pointes de vert-de-gris
                   en éventail, charge ; puis les herses qui tombent du plafond.
    metronome      Le Métronome, un balancier de mesure haut comme deux hommes : coup de balancier, balayage de palettes
                   d'acier, saut de mesure ; puis l'accélérando (ses clics en rafale).
    manege         Le Manège, un carrousel de laiton arraché à sa place : roulade, coup de barre qui brûle, ronde de rivets
                   rougis ; puis le plancher tournant (tapis qui entraîne).
  Seigneurs des lieux :
    balancier      Le Balancier, la presse à frapper la monnaie : frappe du balancier, flans en éventail, presses ; puis
                   la pluie de flans (le plafond croule).
    remontoir      Le Remontoir, une clé de remontage géante qui vole : tour de clé, détente (un piqué), l'aspiration du
                   ressort, spirale de dents ; tout retient.
    lustre         Le Lustre, un lustre de bronze rongé de vert-de-gris : griffes de bronze, pluie de pampilles, chute ;
                   puis le nuage de vert-de-gris.
    reverbere_noir Le Réverbère noir, le dernier bec de gaz allumé : coup de hampe, rayon de la lanterne, flamme de gaz ;
                   puis les jets de gaz qui sortent des pavés.
    echappement    L'Échappement, une ancre d'horlogerie qui bat seule : croc d'ancre, pas de l'ancre (elle passe d'un cran
                   à l'autre), palettes ; puis la cage d'échappement.

Aucune règle nouvelle du moteur : des attaques et des effets (poison, brûlure, ralentissement, paralysie) qui existent déjà.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy, phase  # noqa: E402

AMETHYSTE, AMETHYSTE_PALE, AMETHYSTE_BLANC = "#ea5cff", "#f07cff", "#f6a8ff"
LAITON = "#c4a868"
ACIER = "#a9b6c6"
LUEUR = "#e8b878"
VERT_DE_GRIS = "#7fc4a0"
GAZ = "#ffb45a"

# Les tirs des boss de la Cité, leur planche à eux (tools/assetgen/outremonde_projectiles_cite_boss.py), et ceux de la région.
BATTANT = dict(projectile="battant_de_cloche", projectileRadius=6, hitEffect="charge_spark", sound="sounds/story_gong.wav")
VERDET = dict(projectile="goutte_de_vert_de_gris", gravity=0, projectileRadius=4, hitEffect="charge_spark",
              sound="sounds/spore_spit.wav")
PALETTE = dict(projectile="palette_d_acier", gravity=0, projectileRadius=4, hitEffect="hit_spark", sound="sounds/story_tick.wav")
RIVET = dict(projectile="rivet_rougi", gravity=0, projectileRadius=4, hitEffect="fire_burst", sound="sounds/story_tock.wav")
FLAN = dict(projectile="flan_de_laiton", gravity=0, projectileRadius=5, hitEffect="charge_spark", sound="sounds/lever.wav")
PAMPILLE = dict(projectile="pampille", projectileRadius=4, hitEffect="ice_burst", sound="sounds/ice_shatter.wav")
FLAMME = dict(projectile="flammeche_de_gaz", projectileRadius=6, hitEffect="fire_burst", sound="sounds/fireball.wav")
DENT = dict(projectile="dent_de_compte", gravity=0, projectileRadius=5, hitEffect="charge_spark", sound="sounds/lever.wav")
PICOT = dict(projectile="picot_tournant", gravity=0, projectileRadius=4.5, hitEffect="charge_spark", sound="sounds/story_tick.wav")
TIMBRE = dict(projectile="timbre_fele", projectileRadius=6, hitEffect="charge_spark", sound="sounds/story_gong.wav")


def _sons():
    return {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/boss_roar.wav", "alert": "sounds/boss_roar.wav"}


def _bete(id, name, title, desc, size, hp, attacks, phases, light, **kw):
    """Un boss de la Cité : comme les champions et les seigneurs des Lacs, `bossKind` champion (la gardienne de la région reste
    L'Horloge sans aiguilles), deux phases, 2 500 points, une orbe de vie et une d'énergie."""
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000, score=2500,
              drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}], light=light,
              radius=90, sounds=_sons(), los=False, **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": 65, "phases": phases}
    d["bossKind"] = "champion"
    return d


# ====================================================================== les champions
def beffroi():
    return _bete(
        "beffroi", "Le Beffroi", "LE BEFFROI, CLOCHER QUI MARCHE",
        "Le clocher de la place a quitté son toit : il marche sur ses quatre pieds de fonte, frappe de son battant et "
        "sonne un glas qui assourdit. Sous sa cloche, son cœur double bat à toute volée.", [48, 56], 52,
        [_atk("coup_de_battant", "Coup de battant", "melee", 2, 72, 0.6, 0.3, 0.6, 1.6, *CLASSIC, knockback=260, stun=0.6,
              weight=2.0, sound="sounds/story_gong.wav"),
         _atk("volee_de_battants", "Volée de battants", "arc", 1, 560, 0.6, 0.3, 0.5, 1.6, "telegraph_volee", "volee",
              weight=3.0, minRange=70, projectileSpeed=340, gravity=700, count=3, spread=40, lead=0.8, origin=[0, -50],
              knockback=160, **BATTANT),
         _atk("glas", "Glas", "ring", 1, 420, 0.8, 1.0, 0.8, 2.6, "telegraph_glas", "glas", weight=2.0,
              projectileSpeed=260, radius=170, spread=60, knockback=180, slow=0.5, slowDuration=1.6, projectile="tintement"),
         _atk("pluie_de_cloches", "Pluie de cloches", "rain", 1, 900, 0.7, 0.3, 0.5, 3.0, "telegraph_pluie", "pluie",
              projectileSpeed=340, count=6, spread=44, stagger=0, lead=0.7, rainHeight=120, knockback=140, slow=0.5,
              slowDuration=1.4, warningEffect="eruption_warning_spore", **TIMBRE)],
        [phase("À la volée", 1.0, ["coup_de_battant", "volee_de_battants", "glas"], lightColor=LAITON),
         phase("Le tocsin", 0.5, ["coup_de_battant", "volee_de_battants", "glas", "pluie_de_cloches"], 1.15, 0.85,
               "Le Beffroi sonne le tocsin : les cloches tombent du ciel !", lightColor=AMETHYSTE)],
        AMETHYSTE, movement="guard", reaction="chase", speed=46, chase=1.5, attack_range=150, preferred=60,
        mult={"charge_shot": 1.2})


def herse():
    return _bete(
        "herse", "La Herse", "LA HERSE, GRILLE DE LA PORTE DE VILLE",
        "La grille de la porte de ville s'est détachée de ses chaînes : elle tombe de tout son poids, charge, et ses pointes "
        "rongées de vert-de-gris empoisonnent ce qu'elles griffent.", [56, 44], 50,
        [_atk("chute_de_herse", "Chute de herse", "slam", 2, 150, 0.7, 0.3, 0.8, 2.4, *CLASSIC, projectileSpeed=300,
              knockback=260, poison=5.0, weight=2.0, sound="sounds/golem_slam.wav"),
         _atk("pointes_de_vert_de_gris", "Pointes de vert-de-gris", "arc", 1, 900, 0.6, 0.25, 0.5, 1.6, "telegraph_pointes",
              "pointes", weight=3.0, minRange=70, projectileSpeed=340, count=3, spread=40, lead=0.8, origin=[0, -30],
              knockback=130, poison=4.0, **{**VERDET, "gravity": 700}),
         _atk("ruee_de_herse", "Ruée de herse", "charge", 2, 460, 0.7, 0.8, 1.1, 3.0, "telegraph_ruee", "ruee", minRange=80,
              lungeSpeed=340, knockback=270, poison=4.0, sound="sounds/story_chain.wav"),
         _atk("herses_tombantes", "Herses tombantes", "rain", 1, 900, 0.7, 0.3, 0.5, 3.2, "telegraph_herses", "herses",
              projectileSpeed=360, count=6, spread=44, stagger=0, lead=0.7, rainHeight=120, knockback=150, slow=0.5,
              slowDuration=1.4, warningEffect="eruption_warning_spore", **{k: v for k, v in PICOT.items() if k != "gravity"})],
        [phase("La porte close", 1.0, ["chute_de_herse", "pointes_de_vert_de_gris", "ruee_de_herse", "herses_tombantes"], lightColor=VERT_DE_GRIS),
         phase("La ville assiégée", 0.5, ["chute_de_herse", "pointes_de_vert_de_gris", "ruee_de_herse", "herses_tombantes"],
               1.15, 0.85, "La Herse arrache ses chaînes : les grilles tombent de partout !", lightColor=AMETHYSTE)],
        VERT_DE_GRIS, movement="guard", reaction="chase", speed=48, chase=1.5, attack_range=150, preferred=60,
        mult={"charge_shot": 1.25})


def metronome():
    return _bete(
        "metronome", "Le Métronome", "LE MÉTRONOME, CELUI QUI DONNE LA MESURE",
        "Un balancier de mesure haut comme une porte, sur sa pyramide de bois : il bat la mesure de toute la ville, et qui "
        "sort de sa mesure est ralenti. Son coup de balancier revient toujours au même temps.", [36, 60], 48,
        [_atk("coup_de_balancier", "Coup de balancier", "melee", 2, 76, 0.6, 0.3, 0.6, 1.6, *CLASSIC, knockback=260, stun=0.5,
              weight=2.0, sound="sounds/story_tick.wav"),
         _atk("balayage_de_palettes", "Balayage de palettes", "sweep", 2, 560, 0.7, 0.4, 0.9, 2.6, "telegraph_balayage",
              "balayage", count=1, projectileSpeed=380, height=28, burstInterval=1.0, knockback=190, slow=0.5,
              slowDuration=1.6, **PALETTE),
         _atk("saut_de_mesure", "Saut de mesure", "leap", 2, 540, 0.6, 1.4, 0.6, 3.6, "telegraph_saut", "saut", minRange=60,
              projectileSpeed=260, lead=0.9, leapTime=0.7, knockback=260, slow=0.5, slowDuration=1.4),
         _atk("accelerando", "Accélérando", "projectile", 1, 520, 0.6, 0.2, 0.5, 3.0, "telegraph_accelerando", "accelerando",
              projectileSpeed=400, count=1, spread=0, lead=0.85, bursts=4, burstInterval=0.2, origin=[0, -56],
              knockback=130, slow=0.5, slowDuration=1.2, **PALETTE)],
        [phase("Andante", 1.0, ["coup_de_balancier", "balayage_de_palettes", "saut_de_mesure"], lightColor=ACIER),
         phase("Presto", 0.5, ["coup_de_balancier", "balayage_de_palettes", "saut_de_mesure", "accelerando"], 1.15, 0.85,
               "Le Métronome accélère : sa mesure ne laisse plus de silence !", lightColor=AMETHYSTE)],
        AMETHYSTE, movement="guard", reaction="chase", speed=52, chase=1.5, attack_range=150, preferred=60,
        mult={"charge_shot": 1.2})


def manege():
    return _bete(
        "manege", "Le Manège", "LE MANÈGE, CARROUSEL ARRACHÉ À SA PLACE",
        "Le carrousel de la place a quitté son axe : il roule sur son plancher, frappe de ses barres de laiton rougies par "
        "le frottement et crache ses rivets brûlants tout autour de lui.", [60, 44], 52,
        [_atk("coup_de_barre", "Coup de barre", "melee", 2, 78, 0.6, 0.3, 0.6, 1.3, *CLASSIC, knockback=260, burn=3.0,
              weight=2.0, sound="sounds/story_chain.wav"),
         _atk("roulade_du_manege", "Roulade du manège", "shell", 2, 1400, 0.8, 0.3, 0.5, 4.5, "telegraph_roulade", "roulade",
              lungeSpeed=420, bounces=1, duration=1.2, vulnerability=1.5, armor=0.35, knockback=300, weight=0.6, burn=2.0),
         _atk("ronde_de_rivets", "Ronde de rivets", "spiral", 1, 340, 0.7, 0.2, 0.6, 1.3, "telegraph_ronde", "ronde",
              weight=3.0, projectileSpeed=280, arms=4, spread=14, burstInterval=0.25, duration=1.6, knockback=130,
              burn=2.0, **RIVET),
         _atk("volee_de_rivets", "Volée de rivets", "arc", 1, 900, 0.6, 0.25, 0.5, 1.4, "telegraph_ronde", "ronde",
              weight=2.5, minRange=70, projectileSpeed=340, count=3, spread=40, lead=0.8, origin=[0, -30], knockback=130,
              burn=2.0, **{**RIVET, "gravity": 700}),
         _atk("plancher_tournant", "Plancher tournant", "belt", 0, 1600, 0.6, 0.3, 0.4, 8.0, "telegraph_plancher", "plancher",
              pull=110, burstInterval=0.8, duration=4.5, sound="sounds/story_tock.wav")],
        [phase("Le tour de piste", 1.0, ["coup_de_barre", "roulade_du_manege", "ronde_de_rivets", "volee_de_rivets"],
               lightColor=LAITON),
         phase("La fête foraine", 0.5, ["coup_de_barre", "roulade_du_manege", "ronde_de_rivets", "volee_de_rivets",
                                        "plancher_tournant"], 1.15, 0.85,
               "Le Manège s'emballe : le plancher tourne sous tes pieds !", lightColor=GAZ)],
        GAZ, movement="guard", reaction="chase", speed=50, chase=1.5, attack_range=150, preferred=60,
        mult={"charge_shot": 1.25})


# ====================================================================== les seigneurs des lieux
def balancier():
    return _bete(
        "balancier", "Le Balancier", "LE BALANCIER, PRESSE DE LA MONNAIE",
        "La presse à frapper la monnaie de la ville : ses deux boules de fonte font tourner sa vis, et sa frappe écrase "
        "tout ce qui passe dessous. Elle crache ses flans de laiton à toute volée.", [52, 60], 54,
        [_atk("frappe_du_balancier", "Frappe du balancier", "slam", 2, 160, 0.7, 0.3, 0.8, 2.4, *CLASSIC, projectileSpeed=300,
              knockback=270, stun=0.6, weight=2.0, sound="sounds/golem_slam.wav"),
         _atk("flans_en_eventail", "Flans en éventail", "arc", 1, 900, 0.6, 0.25, 0.5, 1.6, "telegraph_flans", "flans",
              weight=3.0, minRange=70, projectileSpeed=340, count=4, spread=40, lead=0.8, origin=[20, -30], knockback=130,
              stun=0.3, **{**FLAN, "gravity": 700}),
         _atk("presses", "Presses", "press", 2, 1500, 0.75, 0.3, 0.5, 5.5, "telegraph_presses", "presses",
              count=3, arms=1, burstInterval=0.7, duration=0.5, knockback=320, stun=0.5, sound="sounds/golem_slam.wav"),
         _atk("pluie_de_flans", "Pluie de flans", "quake", 2, 1400, 0.8, 0.2, 0.6, 4.5, "telegraph_pluie", "pluie",
              duration=2.6, burstInterval=0.7, count=3, spread=150, radius=20, height=40, stagger=0.6, arms=2,
              projectileRadius=6, gravity=900, projectileSpeed=0, knockback=240, projectile="flan_de_laiton")],
        [phase("La vis serrée", 1.0, ["frappe_du_balancier", "flans_en_eventail", "presses", "pluie_de_flans"], lightColor=LAITON),
         phase("La fausse monnaie", 0.5, ["frappe_du_balancier", "flans_en_eventail", "presses", "pluie_de_flans"], 1.15,
               0.85, "Le Balancier frappe le plafond : les flans pleuvent !", lightColor=AMETHYSTE)],
        LAITON, movement="guard", reaction="chase", speed=44, chase=1.5, attack_range=150, preferred=60,
        mult={"wave": 1.2})


def remontoir():
    return _bete(
        "remontoir", "Le Remontoir", "LE REMONTOIR, CLÉ DE LA GRANDE HORLOGE",
        "La clé qui remontait la grande horloge vole seule : elle tourne sur elle-même en semant des dents, fond sur toi "
        "d'un coup de détente, te retient de son ressort et crache en spirale les dents de la roue qu'elle remontait. Tout ce qu'elle touche ralentit.", [44, 52], 48,
        [_atk("tour_de_cle", "Tour de clé", "ring", 1, 420, 0.6, 0.6, 0.5, 1.6, *CLASSIC, knockback=200, slow=0.4,
              slowDuration=2.0, weight=2.0, projectileSpeed=260, radius=150, spread=45, **DENT),
         _atk("detente", "Détente", "dive", 2, 620, 0.65, 0.35, 0.6, 1.4, "telegraph_detente", "detente", lungeSpeed=720,
              radius=150, count=1, burstInterval=0.55, lead=0.8, knockback=230, slow=0.5, slowDuration=1.4),
         _atk("aspiration_du_ressort", "Aspiration du ressort", "vortex", 2, 640, 0.8, 0.2, 0.5, 3.2, "telegraph_aspiration",
              "aspiration", pull=120, duration=1.6, knockback=250),
         _atk("spirale_de_dents", "Spirale de dents", "spiral", 1, 520, 0.7, 0.2, 0.5, 1.0, "telegraph_spirale", "spirale",
              weight=3.0, projectileSpeed=280, arms=3, spread=14, burstInterval=0.25, duration=1.0, knockback=130, slow=0.5,
              slowDuration=1.4, **DENT)],
        [phase("Remonté", 1.0, ["tour_de_cle", "detente", "spirale_de_dents"], lightColor=ACIER),
         phase("À bout de ressort", 0.5, ["tour_de_cle", "detente", "aspiration_du_ressort", "spirale_de_dents"], 1.15, 0.85,
               "Le Remontoir se tend jusqu'au dernier cran : son ressort t'attire !", lightColor=AMETHYSTE)],
        AMETHYSTE, flying=True, movement="fly", reaction="chase", speed=86, chase=1.4, attack_range=320, preferred=120,
        mult={"charge_shot": 1.2})


def lustre():
    return _bete(
        "lustre", "Le Lustre", "LE LUSTRE, BRONZE RONGÉ DE VERT-DE-GRIS",
        "Le grand lustre de l'opéra s'est décroché : il plane sous les voûtes, griffe de ses bras de bronze rongés, et ses "
        "pampilles tombent en pluie de vert-de-gris. Le poison colle longtemps.", [56, 44], 46,
        [_atk("griffes_de_bronze", "Griffes de bronze", "melee", 2, 72, 0.6, 0.35, 0.6, 1.4, *CLASSIC, knockback=220,
              poison=6.0, weight=2.0, sound="sounds/story_chain.wav"),
         _atk("pluie_de_pampilles", "Pluie de pampilles", "rain", 1, 900, 0.7, 0.3, 0.5, 2.6, "telegraph_pluie", "pluie",
              weight=2.0, projectileSpeed=340, count=6, spread=44, stagger=0, lead=0.7, rainHeight=110, knockback=130,
              poison=4.0, warningEffect="eruption_warning_spore", **PAMPILLE),
         _atk("chute_du_lustre", "Chute du lustre", "dive", 2, 620, 0.7, 0.35, 0.8, 2.2, "telegraph_chute", "chute",
              lungeSpeed=500, radius=150, count=1, burstInterval=0.6, lead=0.8, knockback=240, poison=4.0),
         _atk("nuage_de_vert_de_gris", "Nuage de vert-de-gris", "cloud_shot", 1, 560, 0.65, 0.25, 0.6, 2.2, "telegraph_nuage",
              "nuage", projectileSpeed=320, count=2, spread=50, lead=0.7, radius=44, duration=3.0, look="ash",
              origin=[0, 10], knockback=150, poison=4.0, **{**VERDET, "gravity": 500})],
        [phase("Les bougies éteintes", 1.0, ["griffes_de_bronze", "pluie_de_pampilles", "chute_du_lustre", "nuage_de_vert_de_gris"],
               lightColor=VERT_DE_GRIS),
         phase("L'opéra en ruine", 0.5, ["griffes_de_bronze", "pluie_de_pampilles", "chute_du_lustre", "nuage_de_vert_de_gris"],
               1.15, 0.85, "Le Lustre se balance : son vert-de-gris retombe en nuage !", lightColor=AMETHYSTE)],
        VERT_DE_GRIS, flying=True, movement="fly", reaction="chase", speed=58, chase=1.4, attack_range=200, preferred=70,
        mult={"wave": 1.25})


def reverbere_noir():
    return _bete(
        "reverbere_noir", "Le Réverbère noir", "LE RÉVERBÈRE NOIR, DERNIER BEC DE GAZ",
        "Le dernier bec de gaz encore allumé de la ville : il frappe de sa hampe de fonte, balaie la rue du rayon de sa "
        "lanterne et souffle une flamme de gaz qui brûle. Sous les pavés, ses conduites crachent le feu.", [32, 72], 50,
        [_atk("coup_de_hampe", "Coup de hampe", "melee", 2, 76, 0.6, 0.3, 0.6, 1.6, *CLASSIC, knockback=260, stun=0.5,
              weight=2.0, sound="sounds/golem_slam.wav"),
         _atk("rayon_de_lanterne", "Rayon de lanterne", "laser", 2, 380, 0.8, 1.0, 0.7, 3.8, "telegraph_rayon", "rayon",
              laserLength=380, sweepDegrees=60, beamTexture="flame", beamWidth=12, color=GAZ, origin=[10, -68], burn=2.4,
              knockback=170, sound="sounds/supernova.wav"),
         _atk("flamme_de_gaz", "Flamme de gaz", "cloud_shot", 1, 520, 0.6, 0.25, 0.6, 2.4, "telegraph_flamme", "flamme",
              weight=3.0, projectileSpeed=320, gravity=480, count=1, spread=0, lead=0.7, radius=44, duration=2.6,
              origin=[10, -68], knockback=140, burn=2.0, **FLAMME),
         _atk("jets_de_gaz", "Jets de gaz", "eruption", 2, 900, 0.85, 0.5, 0.6, 5.0, "telegraph_jets", "jets",
              projectileSpeed=380, count=5, spread=90, stagger=0.15, lead=0.5, knockback=190, burn=2.5,
              warningEffect="eruption_warning_spore", eruptionEffect="fire_burst", **FLAMME)],
        [phase("La veilleuse", 1.0, ["coup_de_hampe", "rayon_de_lanterne", "flamme_de_gaz"], lightColor=LUEUR),
         phase("Le grand feu", 0.5, ["coup_de_hampe", "rayon_de_lanterne", "flamme_de_gaz", "jets_de_gaz"], 1.15, 0.85,
               "Le Réverbère noir ouvre tout son gaz : les pavés crachent le feu !", lightColor=GAZ)],
        GAZ, movement="guard", reaction="chase", speed=46, chase=1.5, attack_range=150, preferred=60,
        mult={"wave": 1.2})


def echappement():
    return _bete(
        "echappement", "L'Échappement", "L'ÉCHAPPEMENT, L'ANCRE QUI BAT SEULE",
        "L'ancre de la grande horloge bat encore, sans plus rien à retenir : elle passe d'un cran à l'autre sans traverser "
        "l'espace entre les deux, accroche de son croc et jette ses palettes d'acier.", [52, 48], 48,
        [_atk("croc_d_ancre", "Croc d'ancre", "melee", 2, 74, 0.55, 0.3, 0.6, 1.4, *CLASSIC, knockback=250, stun=0.7,
              weight=2.0, sound="sounds/story_tock.wav"),
         _atk("pas_de_l_ancre", "Pas de l'ancre", "blink", 2, 620, 0.6, 0.35, 0.7, 2.6, "telegraph_pas", "pas", minRange=90,
              radius=56, knockback=250, stun=0.6, sound="sounds/shadow_step.wav"),
         _atk("palettes", "Palettes", "spread", 1, 480, 0.55, 0.2, 0.45, 1.4, "telegraph_palettes", "palettes", weight=3.0,
              projectileSpeed=380, count=2, spread=12, lead=0.75, origin=[24, -24], knockback=130, slow=0.5,
              slowDuration=1.2, **PALETTE),
         _atk("cage_d_echappement", "Cage d'échappement", "cage", 1, 900, 0.8, 0.2, 0.6, 5.0, "telegraph_cage", "cage",
              duration=3.4, radius=110, height=120, knockback=200, projectileSpeed=200, burstInterval=0.4, **PICOT)],
        [phase("Tic", 1.0, ["croc_d_ancre", "pas_de_l_ancre", "palettes", "cage_d_echappement"], lightColor=ACIER),
         phase("Tac", 0.5, ["croc_d_ancre", "pas_de_l_ancre", "palettes", "cage_d_echappement"], 1.15, 0.85,
               "L'Échappement s'emballe : ses palettes t'enferment !", lightColor=AMETHYSTE)],
        AMETHYSTE, movement="guard", reaction="chase", speed=52, chase=1.5, attack_range=150, preferred=60,
        mult={"charge_shot": 1.25})


CHAMPIONS = [beffroi, herse, metronome, manege]
SEIGNEURS = [balancier, remontoir, lustre, reverbere_noir, echappement]


def en_jeu():
    """Les neuf, dans l'ordre du bestiaire : les champions, puis les seigneurs (L'Horloge sans aiguilles, la gardienne, vient
    après)."""
    return [f() for f in CHAMPIONS + SEIGNEURS]
