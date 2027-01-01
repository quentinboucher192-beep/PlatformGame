"""Les boss de La Forge noyée (en plus du Fondeur, son gardien) : quatre champions et cinq seigneurs des lieux.

Comme aux Racines (les champions de la 2.211, les seigneurs de la 2.232) : chacun seul dans son arène, sous une carapace que
trois leviers à minuterie mettent à nu (tools/levelgen/outremonde_forge.py, ARENES), `bossKind` champion, deux phases. Chacun
joue d'une règle de boss que le moteur sait déjà, tournée vers la forge et la lave : les presses du martinet, la rafale du
soufflet, la carapace roulante et les tapis du laminoir, l'éruption et la pluie de la crassière, la marée de lave, le pas de
braise, la cloche qui tombe et la cage de chaînes, la couronne et la coulée du creuset, le treuil et la chaîne de la grue.

Écrits ici avant la passe « des boss plus durs » (outremonde_boss_durs.py, appelée par outremonde.py comme pour tout boss de
la région) : elle ajoute la brûlure (l'effet de la Forge, de près et de loin), un cœur de plus par coup, des points de vie,
la poursuite de plus près. Les tirs partent déjà vite (250 à 380 px/s) : le joueur les trouvait trop lents.
Leurs planches : tools/assetgen/characters/outremonde_<id>.py (kit om_kit_forge2)."""
from bosses import _atk
from drakonys import CLASSIC, enemy, phase

EMBER, GOLD, WHITE = "#ff7a3a", "#ffc24a", "#fff2d0"  # la braise, l'or de la coulée, le blanc de la fonte
FEU = dict(hitEffect="fire_burst")
ETINCELLE = dict(projectile="etincelle_fer", gravity=0, projectileRadius=5, hitEffect="hit_spark",
                 sound="sounds/shield_block.wav")
FONTE = dict(projectile="goutte_fonte", projectileRadius=5, hitEffect="fire_burst", sound="sounds/spore_spit.wav")
ROAR = dict(death="sounds/boss_roar.wav", alert="sounds/boss_roar.wav", hurt="sounds/enemy_hurt.wav")

# (id, variante) des champions (type « champion », 1 à 4) et des seigneurs (type « seigneur », 1 à 5) : l'ordre des tables
# de tools/levelgen/outremonde_salles.py (CHAMPION, CHAMPIONS, SEIGNEURS, entrée « forge »).
CHAMPIONS = ["marteleur", "soufflerie", "laminoir", "crassiere"]
SEIGNEURS = ["coulee_mere", "tisonnier", "cloche_noyee", "creuset_roi", "grue_noyee"]


def _bete(id, name, title, desc, size, hp, attacks, phases, light, **kw):
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000,
              score=2500, drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}],
              light=light, radius=96, los=False, sounds=dict(ROAR), **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": 70, "phases": phases}
    d["bossKind"] = "champion"
    return d


def _deux(nom1, nom2, texte, attaques, light1, light2):
    """Deux phases : les trois premières attaques, puis toutes, plus vite, deux coups par enchaînement."""
    return [phase(nom1, 1.0, attaques[:3], lightColor=light1),
            phase(nom2, 0.5, attaques, 1.2, 0.85, texte, combo=2, lightColor=light2)]


def marteleur():
    atk = [
        _atk("coup_de_marteau", "Coup de marteau", "melee", 2, 66, 0.6, 0.25, 0.7, 2.2, *CLASSIC, knockback=300,
             sound="sounds/golem_slam.wav"),
        _atk("etincelles_d_enclume", "Étincelles d'enclume", "spread", 1, 420, 0.65, 0.25, 0.5, 2.6,
             "telegraph_etincelles", "etincelles", projectileSpeed=340, count=5, spread=56, lead=0.5,
             origin=[20, -30], knockback=140, **ETINCELLE),
        _atk("bond_d_enclume", "Bond d'enclume", "leap", 2, 560, 0.6, 1.4, 0.6, 4.0, "telegraph_bond", "bond",
             minRange=70, projectileSpeed=260, lead=0.9, leapTime=0.7, knockback=280, sound="sounds/golem_slam.wav"),
        _atk("martinets", "Martinets", "press", 2, 1500, 0.75, 0.3, 0.5, 6.0, "telegraph_martinets", "martinets",
             count=3, arms=1, burstInterval=0.7, duration=0.5, knockback=320, sound="sounds/golem_slam.wav"),
    ]
    return _bete("marteleur", "Le Marteleur", "LE MARTELEUR, MARTINET DE LA FORGE NOYÉE",
                 "Un martinet de forge qui a appris à marcher : il frappe tout ce qui passe comme il battait le fer, "
                 "et la voûte retombe en presses à chaque coup.", [48, 48], 48, atk,
                 _deux("Fer chaud", "Fer blanc", "Le Marteleur bat la mesure : la voûte tombe en presses !",
                       [a["id"] for a in atk], GOLD, WHITE),
                 EMBER, movement="guard", speed=40, chase=1.4, attack_range=150, preferred=60,
                 mult={"charge_shot": 1.2})


def soufflerie():
    atk = [
        _atk("bouffee_de_braises", "Bouffée de braises", "spread", 1, 440, 0.6, 0.25, 0.5, 2.0, *CLASSIC,
             projectile="ember", projectileSpeed=330, count=5, spread=40, lead=0.6, projectileRadius=5,
             origin=[22, -4], knockback=130, sound="sounds/fireball.wav", **FEU),
        _atk("pique_de_tuyere", "Piqué de tuyère", "dive", 2, 700, 0.6, 0.2, 0.6, 3.0, "telegraph_pique", "pique",
             lungeSpeed=560, count=1, radius=200, lead=0.8, knockback=300, sound="sounds/fireball.wav"),
        _atk("coup_de_soufflet", "Coup de soufflet", "gust", 1, 480, 0.8, 2.2, 0.8, 5.5, "telegraph_souffle", "souffle",
             pull=160, duration=2.2, burstInterval=0.45, count=1, spread=10, projectileSpeed=260, projectile="ember",
             origin=[22, -4], knockback=150, sound="sounds/story_steam.wav"),
        _atk("nuee_de_cendre", "Nuée de cendre", "cloud_shot", 2, 520, 0.7, 0.25, 0.6, 4.2, "telegraph_cendre",
             "cendre", projectile="magma_glob", projectileSpeed=290, gravity=420, count=1, spread=0, lead=0.7, radius=44,
             duration=3.0, look="ash", projectileRadius=7, origin=[22, -4], knockback=160, sound="sounds/lava_rise.wav",
             **FEU),
    ]
    return _bete("soufflerie", "La Soufflerie", "LA SOUFFLERIE, POUMON DE LA FORGE",
                 "Un soufflet de forge qui respire encore tout seul : il crache des braises, fond sur toi par sa "
                 "tuyère et son souffle te pousse vers la lave.", [44, 36], 44, atk,
                 _deux("Braise", "Grand soufflet", "La Soufflerie gonfle ses cuirs : sa cendre retombe en nuées !",
                       [a["id"] for a in (atk[0], atk[1], atk[3], atk[2])], EMBER, GOLD),  # la cendre dès la phase 1
                 EMBER, flying=True, movement="fly", reaction="chase", speed=60, chase=1.3, attack_range=260,
                 preferred=90, mult={"wave": 1.3})


def laminoir():
    atk = [
        _atk("ecrasement", "Écrasement", "lunge", 2, 160, 0.6, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=380, lead=0.6,
             knockback=300, sound="sounds/story_stone.wav"),
        # the splinters fly up and fall back where the player is: nowhere to perch out of reach
        _atk("eclats_de_laminage", "Éclats de laminage", "rain", 1, 900, 0.6, 0.25, 0.5, 2.4, *CLASSIC,
             projectile="etincelle_fer", projectileSpeed=300, gravity=900, count=5, spread=40, lead=0.7,
             rainHeight=110, projectileRadius=5, knockback=140, warningEffect="eruption_warning_fire",
             hitEffect="hit_spark", sound="sounds/shield_block.wav"),
        _atk("ruee_des_cylindres", "Ruée des cylindres", "charge", 2, 440, 0.7, 0.8, 0.8, 3.0, "telegraph_ruee",
             "ruee", minRange=80, lungeSpeed=320, knockback=300, sound="sounds/story_tock.wav"),
        _atk("roulade_brulante", "Roulade brûlante", "shell", 2, 1600, 0.75, 0.3, 0.5, 7.0, "telegraph_roulade",
             "roulade", lungeSpeed=430, bounces=1, duration=1.3, vulnerability=1.5, armor=0.35, knockback=320,
             weight=0.6, sound="sounds/story_stone.wav"),
        _atk("tapis_de_fonte", "Tapis de fonte", "belt", 0, 1600, 0.6, 0.3, 0.4, 8.5, "telegraph_tapis", "tapis",
             pull=110, burstInterval=0.8, duration=4.5, sound="sounds/story_tock.wav"),
    ]
    return _bete("laminoir", "Le Laminoir", "LE LAMINOIR, CYLINDRES DE LA FORGE NOYÉE",
                 "Deux cylindres rougis qui roulent encore l'un contre l'autre : il écrase, fonce, se roule en boule "
                 "brûlante, et le sol de sa salle se met à défiler.", [56, 36], 50, atk,
                 _deux("Laminage", "Cylindres rouges", "Le Laminoir s'emballe : tout le sol défile vers lui !",
                       [a["id"] for a in atk], GOLD, EMBER),
                 EMBER, movement="guard", speed=44, chase=1.4, attack_range=150, preferred=60,
                 mult={"charge_shot": 1.3})


def crassiere():
    atk = [
        _atk("pelletee", "Pelletée", "slam", 2, 140, 0.65, 0.3, 0.7, 2.4, *CLASSIC, projectileSpeed=240,
             knockback=260, sound="sounds/golem_slam.wav"),
        _atk("eruption_de_crasse", "Éruption de crasse", "eruption", 1, 620, 0.7, 0.3, 0.5, 3.4, "telegraph_eruption",
             "eruption", projectile="magma_glob", projectileSpeed=260, gravity=300, count=5, spread=36, lead=0.7,
             projectileRadius=6, knockback=200, warningEffect="eruption_warning_fire", eruptionEffect="eruption_fire",
             hitEffect="fire_burst", sound="sounds/lava_rise.wav"),
        _atk("pluie_de_scories", "Pluie de scories", "rain", 1, 640, 0.7, 0.3, 0.5, 3.6, "telegraph_pluie", "pluie",
             projectile="larme_scorie", projectileSpeed=280, gravity=900, count=7, spread=46, lead=0.7, rainHeight=110,
             projectileRadius=5, knockback=140, warningEffect="eruption_warning_fire", hitEffect="fire_burst",
             sound="sounds/slime_split.wav"),
        _atk("onde_de_laitier", "Onde de laitier", "ring", 1, 900, 0.8, 0.2, 0.6, 5.0, "telegraph_onde", "onde",
             projectileSpeed=240, radius=700, spread=40, knockback=220, sound="sounds/lava_bubble.wav"),
    ]
    return _bete("crassiere", "La Crassière", "LA CRASSIÈRE, MÈRE DES SCORIES",
                 "Un tas de crasse de fonte qui s'est levé : elle pellette à grands coups, fait jaillir la lave sous "
                 "tes pieds et son laitier roule en ondes.", [56, 48], 52, atk,
                 _deux("Crasse froide", "Crasse vive", "La Crassière se fend : son laitier roule en ondes !",
                       [a["id"] for a in atk], GOLD, EMBER),
                 EMBER, movement="guard", speed=30, chase=1.4, attack_range=150, preferred=70,
                 mult={"melee": 1.2})


def coulee_mere():
    atk = [
        _atk("gifle_de_lave", "Gifle de lave", "lunge", 2, 170, 0.6, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=380,
             lead=0.6, knockback=280, sound="sounds/lava_bubble.wav"),
        _atk("jets_de_fonte", "Jets de fonte", "arc", 1, 640, 0.65, 0.8, 0.5, 2.6, "telegraph_jets", "jets",
             minRange=40, projectileSpeed=300, gravity=620, count=3, spread=60, bursts=2, burstInterval=0.6, lead=0.4,
             origin=[10, -46], knockback=140, **FONTE),
        _atk("maree_de_lave", "Marée de lave", "flood", 2, 2000, 1.0, 0.5, 0.6, 7.0, "telegraph_maree", "maree",
             duration=3.5, height=56, sound="sounds/lava_rise.wav"),
        _atk("couronne_de_fonte", "Couronne de fonte", "orbit", 1, 110, 0.7, 3.0, 0.8, 4.5, "telegraph_couronne",
             "couronne", projectile="magma_glob", count=5, spread=120, radius=62, duration=3.0, projectileRadius=7,
             knockback=160, sound="sounds/lava_bubble.wav"),
    ]
    return _bete("coulee_mere", "La Coulée-Mère", "LA COULÉE-MÈRE, SOURCE DE LA LAVE",
                 "La première coulée de la forge, levée comme une femme de lave : quand elle gonfle, toute la salle "
                 "se noie. Monte sur les grilles et attends qu'elle retombe.", [52, 52], 50, atk,
                 _deux("Coulée lente", "Coulée folle", "La Coulée-Mère bouillonne : une couronne de fonte tourne autour d'elle !",
                       [a["id"] for a in atk], GOLD, WHITE),
                 EMBER, movement="guard", speed=30, chase=1.4, attack_range=150, preferred=70,
                 mult={"wave": 1.2})


def tisonnier():
    atk = [
        _atk("coup_de_tisonnier", "Coup de tisonnier", "lunge", 2, 170, 0.55, 0.25, 0.6, 1.8, *CLASSIC, lungeSpeed=400,
             lead=0.7, knockback=260, sound="sounds/shield_block.wav"),
        _atk("pas_de_braise", "Pas de braise", "blink", 2, 620, 0.7, 0.4, 1.0, 3.2, "telegraph_pas", "pas",
             minRange=100, radius=52, knockback=240, projectile="ember", sound="sounds/fireball.wav"),
        _atk("braise_tracante", "Braise traçante", "tracker", 1, 640, 0.7, 0.2, 0.6, 4.0, "telegraph_traque", "traque",
             projectile="ember", projectileSpeed=260, duration=2.4, radius=12, height=40, hitEffect="fire_burst",
             knockback=200, sound="sounds/fireball.wav"),
        _atk("spirale_d_etincelles", "Spirale d'étincelles", "spiral", 1, 300, 0.7, 0.2, 0.5, 4.6,
             "telegraph_spirale", "spirale", projectileSpeed=220, arms=4, spread=14, burstInterval=0.22, duration=1.8,
             origin=[0, -30], knockback=130, **ETINCELLE),
    ]
    return _bete("tisonnier", "Le Tisonnier", "LE TISONNIER, GARDIEN DES BRAISES",
                 "Un tisonnier chauffé à blanc qui tient debout tout seul : il passe d'une braise à l'autre sans "
                 "traverser la salle, et frappe là où tu ne l'attends pas.", [28, 56], 44, atk,
                 _deux("Braises", "Chauffé à blanc", "Le Tisonnier blanchit : ses étincelles tournent en spirale !",
                       [a["id"] for a in atk], EMBER, WHITE),
                 EMBER, movement="guard", speed=48, chase=1.5, attack_range=150, preferred=60,
                 mult={"charge_shot": 1.2})


def cloche_noyee():
    atk = [
        _atk("coup_de_battant", "Coup de battant", "lunge", 2, 220, 0.6, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=380,
             lead=0.6, knockback=300, sound="sounds/story_tock.wav"),
        _atk("glas", "Glas", "ring", 1, 900, 0.6, 0.2, 0.5, 2.4, "telegraph_glas", "glas", projectileSpeed=340,
             radius=420, spread=44, knockback=220, sound="sounds/story_tock.wav"),
        _atk("chute_de_cloche", "Chute de cloche", "skyfall", 2, 1800, 0.6, 0.6, 0.5, 3.2, "telegraph_chute", "chute",
             count=1, duration=0.9, radius=30, projectileSpeed=320, projectileRadius=10, burstInterval=0.4,
             knockback=300, sound="sounds/golem_slam.wav"),
        _atk("cage_de_chaines", "Cage de chaînes", "cage", 1, 900, 0.8, 0.2, 0.7, 7.5, "telegraph_cage", "cage",
             duration=3.4, radius=110, height=120, knockback=200, projectile="etincelle_fer", projectileSpeed=200,
             burstInterval=0.45, sound="sounds/story_chain.wav"),
    ]
    return _bete("cloche_noyee", "La Cloche noyée", "LA CLOCHE NOYÉE, GLAS DE LA FORGE",
                 "La grande cloche fondue pour la forge, tombée dans la lave avant d'être pendue : elle sonne un glas "
                 "qui roule sur le sol, saute et retombe de tout son poids.", [48, 52], 52, atk,
                 _deux("Bronze", "Glas", "La Cloche noyée sonne le glas : ses chaînes t'enferment !",
                       [a["id"] for a in atk], GOLD, EMBER),
                 GOLD, movement="guard", speed=44, chase=1.5, attack_range=200, preferred=60,
                 mult={"impulse": 1.2})


def creuset_roi():
    atk = [
        _atk("coup_de_louche", "Coup de louche", "melee", 2, 70, 0.6, 0.25, 0.7, 2.2, *CLASSIC, knockback=280,
             sound="sounds/story_stone.wav"),
        _atk("coulee_droite", "Coulée droite", "laser", 2, 420, 0.8, 1.2, 0.7, 4.2, "telegraph_coulee", "coulee",
             laserLength=380, sweepDegrees=60, beamTexture="flame", beamWidth=14, color="#ff9a3a", origin=[18, -40],
             sound="sounds/supernova.wav"),
        _atk("lingots_rouges", "Lingots rouges", "missile", 2, 900, 0.65, 0.3, 0.6, 5.5, "telegraph_lingots",
             "lingots", count=3, burstInterval=0.7, stagger=0.3, duration=0.8, radius=30, knockback=240,
             sound="sounds/lava_rise.wav"),
        _atk("couronne_de_braises", "Couronne de braises", "orbit", 1, 110, 0.7, 3.0, 0.8, 4.5, "telegraph_couronne",
             "couronne", projectile="ember", count=6, spread=130, radius=60, duration=3.0, projectileRadius=6,
             knockback=160, sound="sounds/fireball.wav"),
    ]
    return _bete("creuset_roi", "Le Creuset-Roi", "LE CREUSET-ROI, COURONNÉ DE FONTE",
                 "Le plus grand creuset de la forge, couronné de ses propres coulures : il verse un trait de fonte "
                 "qui balaie la salle, et ses lingots rouges tombent là où tu étais.", [44, 50], 50, atk,
                 _deux("Fonte dorée", "Couronne de feu", "Le Creuset-Roi déborde : sa couronne de braises tourne !",
                       [a["id"] for a in atk], GOLD, EMBER),
                 GOLD, movement="guard", speed=34, chase=1.4, attack_range=150, preferred=70,
                 mult={"charge_shot": 1.2})


def grue_noyee():
    atk = [
        _atk("coup_de_crochet", "Coup de crochet", "lunge", 2, 170, 0.6, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=380,
             lead=0.6, knockback=280, sound="sounds/story_chain.wav"),
        _atk("chaine_tendue", "Chaîne tendue", "sweep", 2, 640, 0.7, 0.4, 0.9, 2.8, "telegraph_chaine", "chaine",
             count=1, projectileSpeed=340, height=30, burstInterval=1.0, knockback=180, projectile="limaille",
             projectileRadius=5, hitEffect="hit_spark", sound="sounds/story_chain.wav"),
        _atk("treuil", "Treuil", "vortex", 1, 640, 0.7, 0.2, 0.7, 6.5, "telegraph_treuil", "treuil", pull=120,
             duration=2.4, knockback=240, sound="sounds/story_chain.wav"),
        _atk("lest_de_fonte", "Lest de fonte", "cloud_shot", 2, 520, 0.7, 0.25, 0.6, 4.0, "telegraph_lest", "lest",
             projectile="creuset_plein", projectileSpeed=290, gravity=600, count=1, spread=0, lead=0.6, radius=30,
             duration=2.6, projectileRadius=7, origin=[24, -50], knockback=160, sound="sounds/lava_rise.wav", **FEU),
    ]
    return _bete("grue_noyee", "La Grue noyée", "LA GRUE NOYÉE, BRAS DE LA FORGE",
                 "La vieille grue de coulée, restée debout quand la forge s'est noyée : son crochet te ramène à elle, "
                 "sa chaîne balaie la salle à hauteur d'homme, et son lest tombe plein de fonte.", [40, 60], 50, atk,
                 _deux("Bras levé", "Treuil fou", "La Grue noyée lâche son lest : son treuil te tire vers elle !",
                       [a["id"] for a in (atk[0], atk[1], atk[3], atk[2])], GOLD, EMBER),  # le lest dès la phase 1
                 GOLD, movement="guard", speed=30, chase=1.4, attack_range=150, preferred=70,
                 mult={"wave": 1.2})


def tous():
    """Les neuf, dans l'ordre : les quatre champions, puis les cinq seigneurs."""
    return [marteleur(), soufflerie(), laminoir(), crassiere(), coulee_mere(), tisonnier(), cloche_noyee(),
            creuset_roi(), grue_noyee()]
