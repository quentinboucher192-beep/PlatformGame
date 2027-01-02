"""Les Jardins à l'envers à dix boss (1er janvier) : le Jardinier renversé, leur gardien, et neuf autres, comme aux Sables
creux : quatre champions (type de salle « champion », variantes 1 à 4) et cinq seigneurs des lieux (type « seigneur »,
variantes 1 à 5), chacun dans l'arène de sa salle (tools/levelgen/outremonde_jardins.py, BOSS ; tools/levelgen/
outremonde_salles.py, CHAMPION, CHAMPIONS et SEIGNEURS, entrée « jardins »). Écrits dans data/enemies par
tools/contentgen/outremonde.py (région « jardins », `ecrire`), puis durcis comme tous les boss de L'Outremonde
(outremonde_boss_durs.durcir : +1 cœur par coup, +1 encore de près passé la Cité, le poison des Jardins sur les coups de
près et sur le tir le plus fort, plus de PV, plus vite au contact).

Le joueur les voulait bien plus durs : chacun vient au corps à corps (une attaque de près au moins dans chaque phase, et
la poursuite), tire vite (de 300 à 420 px/s) et porte en plus ses propres effets néfastes, choisis par sa nature (la
ronce et le pollen empoisonnent, la soie et la sève ralentissent, la piqûre paralyse, la rosée acide brûle). Tous leurs
types d'attaque sont déjà dans le moteur : aucune règle de simulation ne change.

Les champions :
  mante_orchidee   La Mante-Orchidée : une mante rose qui se fait fleur ; elle surgit derrière Nova (« blink »), fauche de
                   ses deux faux et lance une gerbe de pétales tranchants.
  bourdon_pendu    Le Bourdon pendu : un bourdon qui vole la tête en bas ; il pique, lâche des nuées de pollen qui
                   empoisonnent, et son vrombissement repousse.
  herisson_ronces  Le Hérisson de ronces : roulé en boule d'épines, il rebondit d'un mur à l'autre, hérisse une couronne
                   d'épines et charge.
  chauve_fleur     La Chauve-Fleur : une chauve-souris aux ailes de pétales qui pend du plafond ; elle pique en deux temps,
                   crache une pluie de rosée qui remonte et crie (l'onde paralyse).

Les seigneurs des lieux :
  vigne_serpent    La Vigne-Serpent : une vigne qui rampe comme un serpent ; ses racines courent sous le sol, sa cage de
                   sarments enferme Nova, elle mord et s'élance.
  saule_envers     Le Saule renversé : un saule pleureur pendu au plafond, ses branches remontent ; il attire Nova dans
                   ses branches, fait pleuvoir la pluie qui monte et fouette de ses rameaux.
  dionee           La Dionée : un piège à mouches grand comme une porte ; sa mâchoire claque, son nectar attire, ses
                   graines acides brûlent.
  epouvantail      L'Épouvantail pendu : un épouvantail de paille accroché la tête en bas ; il passe d'un piquet à l'autre,
                   lâche ses corbeaux de paille et frappe de son râteau.
  mere_chenille    La Mère-Chenille : une chenille longue comme la salle, pendue à son fil de soie ; elle se laisse tomber
                   sur Nova, crache sa soie qui colle et fait trembler le jardin en se tordant.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy, phase  # noqa: E402

ORCHIDEE, PETALE, FEUILLE, ROSEE, TERRE = "#e07cff", "#ff9cc4", "#9fe0b8", "#9ff0ff", "#9a7458"
POLLEN, RONCE, SOIE, SEVE, ACIDE, PAILLE = "#ffd84a", "#8e3460", "#e8fdff", "#7cf0a8", "#c8ff5a", "#e2bf62"

# Les tirs (animations/outremonde_projectiles_jardins.json : les trois d'avant et ceux des boss, 2.249).
PETALES = dict(projectile="petale", gravity=0, projectileRadius=4, hitEffect="spores", sound="sounds/slash.wav")
GOUTTE = dict(projectile="goutte_montante", projectileRadius=4, hitEffect="spores", sound="sounds/slime_split.wav")
GRAINE = dict(projectile="graine_lourde", projectileRadius=5, hitEffect="burrow_dirt", sound="sounds/slime_split.wav")
EPINE = dict(projectile="epine_vive", gravity=0, projectileRadius=4, hitEffect="rock_shatter", sound="sounds/enemy_shoot.wav")
POLLENS = dict(projectile="pollen_dore", gravity=0, projectileRadius=5, hitEffect="spores", sound="sounds/poison_hit.wav")
SOIES = dict(projectile="fil_de_soie", gravity=0, projectileRadius=4, hitEffect="spores", sound="sounds/spiral.wav")
BAIE = dict(projectile="baie_acide", projectileRadius=5, hitEffect="spores", sound="sounds/poison_hit.wav")
PAILLES = dict(projectile="corbeau_paille", gravity=0, projectileRadius=5, hitEffect="slam_dust", sound="sounds/bat_screech.wav")
SLOW = dict(slow=0.5, slowDuration=1.8)


def _sons():
    return {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/boss_roar.wav", "alert": "sounds/boss_roar.wav"}


def _bete(id, name, title, desc, size, hp, attacks, phases, light, *, enrage=60, **kw):
    """Un boss des Jardins : `bossKind` champion (la petite barre : le gardien reste le Jardinier), 2 500 points, un orbe de
    vie et un d'énergie à sa chute."""
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000,
              score=2500, drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}],
              light=light, radius=90, los=False, sounds=_sons(), **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": enrage, "phases": phases}
    d["bossKind"] = "champion"
    return d


# ====================================================================== les champions
def mante_orchidee():
    return _bete(
        "mante_orchidee", "La Mante-Orchidée", "LA MANTE-ORCHIDÉE, FLEUR QUI CHASSE",
        "Une mante rose qui se tient immobile comme une orchidée : elle surgit derrière toi, fauche de ses deux faux et "
        "lance une gerbe de pétales qui coupent.", [44, 56], 52,
        [_atk("double_fauche", "Double fauche", "melee", 2, 64, 0.5, 0.25, 0.5, 1.2, *CLASSIC, knockback=260, poison=5.0,
              sound="sounds/slash.wav"),
         _atk("eclosion_dans_le_dos", "Éclosion dans le dos", "blink", 2, 620, 0.55, 0.35, 0.6, 2.4, "telegraph_eclosion",
              "eclosion", minRange=90, radius=56, knockback=250, stun=0.5, sound="sounds/shadow_step.wav"),
         _atk("gerbe_de_petales", "Gerbe de pétales", "spread", 1, 480, 0.55, 0.25, 0.45, 1.8, "telegraph_gerbe", "gerbe",
              minRange=0, projectileSpeed=410, count=5, spread=40, lead=0.6, origin=[18, -34], knockback=150, **PETALES),
         _atk("bond_de_mante", "Bond de mante", "leap", 2, 560, 0.6, 0.3, 0.5, 2.4, "telegraph_eclosion", "eclosion",
              minRange=70, leapTime=0.6, projectileSpeed=220, knockback=260, lead=0.6, stun=0.4,
              sound="sounds/golem_slam.wav")],
        [phase("Fleur immobile", 1.0, ["double_fauche", "eclosion_dans_le_dos", "gerbe_de_petales", "bond_de_mante"],
               lightColor=ORCHIDEE),
         phase("Pleine floraison", 0.5, ["double_fauche", "eclosion_dans_le_dos", "gerbe_de_petales", "bond_de_mante"],
               1.2, 0.85, "La Mante-Orchidée s'ouvre : ses pétales volent de partout !", lightColor=PETALE)],
        ORCHIDEE, movement="guard", reaction="chase", speed=58, chase=1.7, attack_range=300, preferred=50,
        mult={"charge_shot": 1.3})


def bourdon_pendu():
    return _bete(
        "bourdon_pendu", "Le Bourdon pendu", "LE BOURDON PENDU, VROMBISSEMENT À L'ENVERS",
        "Un bourdon gros comme un tonneau qui vole la tête en bas : il pique sur toi, lâche des nuées de pollen qui "
        "empoisonnent, et le vent de ses ailes te repousse.", [56, 48], 48,
        [_atk("dard_de_bourdon", "Dard de bourdon", "melee", 2, 60, 0.45, 0.25, 0.5, 1.0, *CLASSIC, knockback=240,
              stun=0.5, sound="sounds/slash.wav"),
         _atk("pique_pollinisateur", "Piqué pollinisateur", "dive", 2, 480, 0.5, 0.2, 0.35, 1.5, "telegraph_pique",
              "pique", lungeSpeed=600, count=2, radius=72, lead=0.5, burstInterval=0.35, knockback=240,
              sound="sounds/bat_screech.wav"),
         _atk("nuee_de_pollen", "Nuée de pollen", "spread", 1, 480, 0.55, 0.25, 0.45, 1.3, "telegraph_pollen", "pollen",
              minRange=0, projectileSpeed=380, count=3, spread=24, bursts=2, burstInterval=0.35, lead=0.5,
              origin=[10, 10], knockback=150, poison=4.0, **POLLENS),
         _atk("vrombissement", "Vrombissement", "gust", 1, 280, 0.6, 0.9, 0.4, 3.0, "telegraph_pollen", "pollen",
              pull=170, duration=0.9, burstInterval=0.5, count=1, spread=8, projectileSpeed=90, knockback=160,
              **POLLENS, **SLOW)],
        [phase("Butinage", 1.0, ["dard_de_bourdon", "pique_pollinisateur", "nuee_de_pollen", "vrombissement"],
               lightColor=POLLEN),
         phase("Essaim", 0.5, ["dard_de_bourdon", "pique_pollinisateur", "nuee_de_pollen", "vrombissement"], 1.15, 0.85,
               "Le Bourdon pendu s'affole : le pollen emplit le jardin !", lightColor=PAILLE)],
        POLLEN, flying=True, movement="fly", reaction="chase", speed=66, chase=1.7, attack_range=320, preferred=70,
        mult={"wave": 1.3})


def herisson_ronces():
    return _bete(
        "herisson_ronces", "Le Hérisson de ronces", "LE HÉRISSON DE RONCES, BOULE D'ÉPINES",
        "Un hérisson dont les piquants sont des ronces : roulé en boule, il rebondit d'un mur à l'autre, hérisse une "
        "couronne d'épines et fonce sur toi, museau bas.", [52, 40], 54,
        [_atk("coup_de_museau", "Coup de museau", "melee", 2, 58, 0.5, 0.25, 0.5, 1.3, *CLASSIC, knockback=270,
              stun=0.4, sound="sounds/golem_slam.wav"),
         _atk("boule_de_ronces", "Boule de ronces", "shell", 2, 560, 0.5, 0.3, 0.35, 2.0, "telegraph_boule", "boule",
              lungeSpeed=520, bounces=1, duration=1.1, vulnerability=1.5, armor=0.35, knockback=260, stun=0.4,
              poison=5.0, sound="sounds/dash.wav"),
         _atk("piquants_leves", "Piquants levés", "ring", 1, 160, 0.6, 1.1, 0.6, 3.2, "telegraph_piquants", "piquants",
              projectileSpeed=320, radius=200, spread=70, knockback=170, **EPINE),
         _atk("salve_d_epines", "Salve d'épines", "spread", 1, 460, 0.55, 0.25, 0.45, 1.9, "telegraph_piquants",
              "piquants", minRange=60, projectileSpeed=420, count=4, spread=30, lead=0.7, origin=[20, -20],
              knockback=150, **EPINE),
         # des ronces lancées en cloche : elles retombent sur une corniche, d'où l'on guettait le Hérisson à l'abri
         _atk("ronces_lobees", "Ronces lancées", "arc", 1, 640, 0.55, 0.3, 0.45, 1.8, "telegraph_piquants", "piquants",
              minRange=90, projectileSpeed=380, count=3, spread=24, lead=0.8, origin=[20, -20], knockback=150,
              poison=3.0, **dict(EPINE, gravity=780)),
         _atk("charge_museau_bas", "Charge museau bas", "charge", 2, 480, 0.6, 0.6, 0.8, 2.6, "telegraph_boule", "boule",
              minRange=80, lungeSpeed=400, knockback=280, stun=0.5, sound="sounds/dash.wav")],
        [phase("Roulé", 1.0, ["coup_de_museau", "boule_de_ronces", "salve_d_epines", "piquants_leves", "ronces_lobees"],
               lightColor=RONCE),
         phase("Hérissé", 0.5, ["coup_de_museau", "boule_de_ronces", "salve_d_epines", "piquants_leves",
                                "ronces_lobees", "charge_museau_bas"], 1.2, 0.85, "Le Hérisson de ronces se hérisse : gare aux épines !",
               lightColor=PETALE)],
        RONCE, movement="guard", reaction="chase", speed=56, chase=1.7, attack_range=300, preferred=50,
        mult={"ground_pound": 1.3})


def chauve_fleur():
    return _bete(
        "chauve_fleur", "La Chauve-Fleur", "LA CHAUVE-FLEUR, AILES DE PÉTALES",
        "Une chauve-souris aux ailes de pétales qui dort pendue au plafond comme une fleur fanée : réveillée, elle pique "
        "en deux temps, crache une pluie de rosée qui remonte et son cri te cloue sur place.", [60, 44], 46,
        [_atk("morsure_de_nuit", "Morsure de nuit", "melee", 2, 60, 0.45, 0.25, 0.5, 1.3, *CLASSIC, knockback=240,
              poison=5.0, sound="sounds/slash.wav"),
         _atk("double_pique_fane", "Double piqué fané", "dive", 2, 480, 0.55, 0.2, 0.4, 2.0, "telegraph_pique", "pique",
              lungeSpeed=560, count=2, radius=72, lead=0.5, burstInterval=0.5, knockback=240,
              sound="sounds/bat_screech.wav"),
         _atk("rosee_acide", "Rosée acide", "spread", 1, 460, 0.55, 0.25, 0.45, 1.8, "telegraph_cri", "cri", minRange=0,
              projectileSpeed=400, count=4, spread=30, lead=0.6, origin=[10, 10], gravity=-300, knockback=150,
              burn=2.0, **{k: v for k, v in GOUTTE.items()}),
         _atk("cri_strident", "Cri strident", "ring", 1, 300, 0.65, 1.1, 0.6, 3.6, "telegraph_cri", "cri",
              projectileSpeed=320, radius=200, spread=80, knockback=170, stun=0.5, **PETALES)],
        [phase("Fleur fanée", 1.0, ["morsure_de_nuit", "double_pique_fane", "rosee_acide", "cri_strident"],
               lightColor=PETALE),
         phase("Nuit des jardins", 0.5, ["morsure_de_nuit", "double_pique_fane", "rosee_acide", "cri_strident"], 1.15,
               0.85, "La Chauve-Fleur se déploie : ses cris déchirent le jardin !", lightColor=ORCHIDEE)],
        PETALE, flying=True, movement="fly", reaction="chase", speed=68, chase=1.7, attack_range=320, preferred=70,
        mult={"wave": 1.3})


# ====================================================================== les seigneurs des lieux
def vigne_serpent():
    return _bete(
        "vigne_serpent", "La Vigne-Serpent", "LA VIGNE-SERPENT, SARMENT QUI RAMPE",
        "Une vigne qui s'est mise à ramper comme un serpent : ses racines courent sous le sol jusqu'à toi, ses sarments "
        "t'enferment, et sa tête de grappes mord.", [64, 32], 56,
        [_atk("morsure_de_grappe", "Morsure de grappe", "melee", 3, 60, 0.5, 0.25, 0.6, 1.5, *CLASSIC, knockback=260,
              poison=6.0, sound="sounds/slash.wav"),
         _atk("elan_de_sarment", "Élan de sarment", "lunge", 2, 420, 0.55, 0.35, 0.6, 2.2, "telegraph_elan", "elan",
              minRange=70, lungeSpeed=480, knockback=260, **SLOW, sound="sounds/dash.wav"),
         _atk("racine_courante", "Racine courante", "tracker", 2, 480, 0.7, 0.2, 0.5, 3.0, "telegraph_racine", "racine",
              projectile="epine_vive", projectileSpeed=260, duration=2.4, radius=12, height=40, hitEffect="burrow_dirt",
              knockback=200, poison=5.0),
         _atk("cage_de_sarments", "Cage de sarments", "cage", 1, 900, 0.8, 0.2, 0.6, 7.0, "telegraph_racine", "racine",
              duration=3.4, radius=110, height=120, knockback=200, projectile="epine_vive", projectileSpeed=180,
              burstInterval=0.4),
         _atk("grappes_lancees", "Grappes lancées", "arc", 1, 620, 0.55, 0.3, 0.45, 1.7, "telegraph_elan", "elan",
              minRange=90, projectileSpeed=360, gravity=780, count=3, spread=26, lead=0.8, origin=[24, -20],
              knockback=150, **BAIE)],
        [phase("Sous la treille", 1.0, ["morsure_de_grappe", "elan_de_sarment", "racine_courante", "grappes_lancees"],
               lightColor=SEVE),
         phase("Vendange", 0.5, ["morsure_de_grappe", "elan_de_sarment", "racine_courante", "grappes_lancees",
                                 "cage_de_sarments"], 1.2, 0.85, "La Vigne-Serpent se noue : ses sarments t'enferment !",
               lightColor=RONCE)],
        SEVE, movement="guard", reaction="chase", speed=52, chase=1.6, attack_range=280, preferred=50,
        mult={"impulse": 1.2})


def saule_envers():
    return _bete(
        "saule_envers", "Le Saule renversé", "LE SAULE RENVERSÉ, PLEURS QUI MONTENT",
        "Un saule pleureur pendu au plafond par ses racines : ses branches remontent au lieu de pendre, elles t'attirent "
        "à lui, fouettent, et ses pleurs tombent vers le haut.", [56, 72], 58,
        [_atk("rameaux_fouetteurs", "Rameaux fouetteurs", "melee", 3, 70, 0.5, 0.3, 0.6, 1.4, *CLASSIC, knockback=260,
              **SLOW, sound="sounds/slash.wav"),
         _atk("etreinte_des_branches", "Étreinte des branches", "vortex", 1, 420, 0.55, 0.3, 0.4, 2.4,
              "telegraph_etreinte", "etreinte", pull=170, duration=1.6, knockback=200, **SLOW, sound="sounds/inhale.wav"),
         _atk("pleurs_montants", "Pleurs montants", "spread", 1, 480, 0.55, 0.25, 0.45, 1.8, "telegraph_pleurs",
              "pleurs", minRange=0, projectileSpeed=380, count=5, spread=44, lead=0.6, origin=[0, 20], gravity=-300,
              knockback=150, **GOUTTE),
         _atk("couronne_de_feuilles", "Couronne de feuilles", "orbit", 2, 400, 0.5, 1.2, 0.35, 2.2, "telegraph_etreinte",
              "etreinte", count=5, spread=90, radius=90, duration=1.2, knockback=200, **PETALES),
         _atk("chute_du_saule", "Chute du saule", "dive", 2, 480, 0.6, 0.2, 0.5, 2.6, "telegraph_pleurs", "pleurs",
              lungeSpeed=540, count=1, radius=70, lead=0.5, burstInterval=0.3, knockback=260, stun=0.5,
              sound="sounds/dash.wav")],
        [phase("Saule pleureur", 1.0, ["rameaux_fouetteurs", "etreinte_des_branches", "pleurs_montants", "chute_du_saule"],
               lightColor=FEUILLE),
         phase("Averse à l'envers", 0.5, ["rameaux_fouetteurs", "etreinte_des_branches", "pleurs_montants",
                                          "couronne_de_feuilles", "chute_du_saule"], 1.2, 0.85,
               "Le Saule renversé pleure de plus belle : l'averse remonte !", lightColor=ROSEE)],
        FEUILLE, flying=True, movement="fly", reaction="chase", speed=58, chase=1.6, attack_range=300, preferred=60,
        mult={"charge_shot": 1.2})


def dionee():
    return _bete(
        "dionee", "La Dionée", "LA DIONÉE, MÂCHOIRE DU JARDIN",
        "Un piège à mouches grand comme une porte, la gueule hérissée de cils : son nectar t'attire vers sa mâchoire "
        "qui claque, et ses graines acides brûlent où elles tombent.", [60, 56], 60,
        [_atk("claquement", "Claquement", "melee", 3, 66, 0.5, 0.25, 0.6, 1.3, *CLASSIC, knockback=280, stun=0.6,
              sound="sounds/slash.wav"),
         _atk("nectar_attirant", "Nectar attirant", "well", 1, 660, 0.6, 1.8, 0.35, 3.6, "telegraph_nectar", "nectar",
              pull=130, radius=26, duration=1.8, knockback=200, **SLOW),
         _atk("graines_acides", "Graines acides", "arc", 1, 620, 0.55, 0.3, 0.45, 1.7, "telegraph_graines", "graines",
              minRange=0, projectileSpeed=360, gravity=780, count=4, spread=30, lead=0.8, origin=[20, -40],
              knockback=140, burn=2.0, **BAIE),
         _atk("bond_de_la_gueule", "Bond de la gueule", "leap", 2, 560, 0.65, 0.3, 0.6, 2.6, "telegraph_nectar", "nectar",
              minRange=70, leapTime=0.7, projectileSpeed=220, knockback=260, quake=True, stun=0.6, lead=0.6,
              sound="sounds/golem_slam.wav"),
         _atk("semis_acide", "Semis acide", "eruption", 1, 600, 0.7, 0.3, 0.6, 3.4, "telegraph_graines", "graines",
              minRange=60, projectileSpeed=260, gravity=600, count=7, spread=30, stagger=0.08, lead=0.7, knockback=190,
              projectile="graine_lourde", projectileRadius=6, warningEffect="shockwave_dust", eruptionEffect="burrow_dirt",
              hitEffect="burrow_dirt", burn=2.0)],
        [phase("Piège ouvert", 1.0, ["claquement", "nectar_attirant", "graines_acides", "bond_de_la_gueule"],
               lightColor=ACIDE),
         phase("Faim de mouches", 0.5, ["claquement", "nectar_attirant", "graines_acides", "bond_de_la_gueule",
                                        "semis_acide"], 1.15, 0.85, "La Dionée a faim : tout le jardin devient sa gueule !",
               lightColor=RONCE)],
        ACIDE, movement="guard", reaction="chase", speed=42, chase=1.5, attack_range=220, preferred=60,
        mult={"ground_pound": 1.3})


def epouvantail():
    return _bete(
        "epouvantail", "L'Épouvantail pendu", "L'ÉPOUVANTAIL PENDU, GARDIEN DES SEMIS",
        "Un épouvantail de paille et de toile accroché la tête en bas à son piquet : il passe d'un piquet à l'autre "
        "sans toucher terre, lâche ses corbeaux de paille et frappe de son râteau.", [44, 72], 56,
        [_atk("coup_de_rateau", "Coup de râteau", "melee", 3, 68, 0.5, 0.25, 0.6, 1.5, *CLASSIC, knockback=270,
              poison=6.0, sound="sounds/slash.wav"),
         _atk("piquet_a_piquet", "De piquet en piquet", "blink", 2, 620, 0.55, 0.35, 0.6, 2.2, "telegraph_piquet",
              "piquet", minRange=90, radius=56, knockback=250, stun=0.6, sound="sounds/shadow_step.wav"),
         _atk("corbeaux_de_paille", "Corbeaux de paille", "spread", 1, 480, 0.55, 0.25, 0.45, 1.9, "telegraph_corbeaux",
              "corbeaux", minRange=0, projectileSpeed=400, count=3, spread=22, bursts=2, burstInterval=0.35, lead=0.5,
              origin=[10, -50], knockback=150, **PAILLES),
         _atk("sillon_de_rateau", "Sillon de râteau", "slam", 3, 160, 0.7, 0.3, 0.8, 2.4, "telegraph_piquet", "piquet",
              projectileSpeed=300, knockback=300, stun=0.5, sound="sounds/golem_slam.wav"),
         _atk("vol_de_corbeaux", "Vol de corbeaux", "rain", 2, 640, 0.7, 0.3, 0.5, 3.6, "telegraph_corbeaux", "corbeaux",
              projectileSpeed=300, count=7, spread=42, lead=0.8, rainHeight=100, knockback=150, **PAILLES)],
        [phase("Au piquet", 1.0, ["coup_de_rateau", "piquet_a_piquet", "corbeaux_de_paille", "sillon_de_rateau"],
               lightColor=PAILLE),
         phase("Épouvante", 0.5, ["coup_de_rateau", "piquet_a_piquet", "corbeaux_de_paille", "sillon_de_rateau",
                                  "vol_de_corbeaux"], 1.2, 0.85, "L'Épouvantail pendu lâche tous ses corbeaux !",
               lightColor=TERRE)],
        PAILLE, movement="guard", reaction="chase", speed=48, chase=1.6, attack_range=260, preferred=50,
        mult={"impulse": 1.2})


def mere_chenille():
    return _bete(
        "mere_chenille", "La Mère-Chenille", "LA MÈRE-CHENILLE, FIL DU JARDIN",
        "Une chenille verte longue comme une barque, pendue à son fil de soie : elle se laisse tomber sur toi, crache "
        "une soie qui colle et fait trembler tout le jardin en se tordant.", [72, 36], 60,
        [_atk("mandibules_vertes", "Mandibules vertes", "melee", 3, 62, 0.5, 0.25, 0.6, 1.4, *CLASSIC, knockback=260,
              poison=6.0, sound="sounds/slash.wav"),
         _atk("chute_au_fil", "Chute au fil", "leap", 2, 560, 0.65, 0.3, 0.6, 2.4, "telegraph_chute", "chute",
              minRange=70, leapTime=0.7, projectileSpeed=220, knockback=260, quake=True, stun=0.6, lead=0.6,
              sound="sounds/golem_slam.wav"),
         _atk("soie_collante", "Soie collante", "spread", 1, 460, 0.55, 0.25, 0.45, 1.9, "telegraph_soie", "soie",
              minRange=0, projectileSpeed=400, count=3, spread=24, lead=0.6, origin=[30, -14], knockback=140,
              slow=0.45, slowDuration=2.2, **SOIES),
         _atk("spirale_de_soie", "Spirale de soie", "spiral", 1, 420, 0.55, 1.2, 0.4, 2.6, "telegraph_soie", "soie",
              projectileSpeed=280, arms=4, spread=16, burstInterval=0.12, duration=1.2, knockback=150, **SOIES),
         _atk("torsion", "Torsion", "quake", 2, 1500, 0.8, 0.2, 0.6, 7.0, "telegraph_chute", "chute", duration=3.0,
              burstInterval=0.75, projectile="graine_lourde", count=3, spread=150, radius=20, height=42, stagger=0.6,
              arms=2, projectileRadius=8, gravity=900, projectileSpeed=0, knockback=240)],
        [phase("Au bout du fil", 1.0, ["mandibules_vertes", "chute_au_fil", "soie_collante", "spirale_de_soie"],
               lightColor=FEUILLE),
         phase("Mue", 0.5, ["mandibules_vertes", "chute_au_fil", "soie_collante", "spirale_de_soie", "torsion"], 1.15,
               0.85, "La Mère-Chenille se tord : tout le jardin tremble !", lightColor=SEVE)],
        FEUILLE, movement="guard", reaction="chase", speed=46, chase=1.5, attack_range=240, preferred=60,
        mult={"charge_shot": 1.2})


CHAMPIONS = (mante_orchidee, bourdon_pendu, herisson_ronces, chauve_fleur)
SEIGNEURS = (vigne_serpent, saule_envers, dionee, epouvantail, mere_chenille)
IDS = tuple(f.__name__ for f in CHAMPIONS + SEIGNEURS)


def tous():
    """Les neuf, champions d'abord (l'ordre du bestiaire : leur salle vient ensuite, tools/levelgen)."""
    return [f() for f in CHAMPIONS + SEIGNEURS]
