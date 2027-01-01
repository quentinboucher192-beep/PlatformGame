"""Les boss des Cavernes de cristal (en plus du Prisme, son gardien) : quatre champions et cinq seigneurs des lieux.

Comme à la Forge (outremonde_forge_boss.py) : chacun seul dans son arène, sous une carapace que trois leviers à minuterie
mettent à nu (tools/levelgen/outremonde_cristal.py, BOSS : les salles choisies d'après l'arbre), `bossKind` champion, deux
phases. Chacun joue d'une règle de boss que le moteur sait déjà, tournée vers la lumière prise dans le cristal : la taille
et les stalactites du Facetteur, le miroir qui renvoie son rayon et ses doubles, la géode qui roule et fait jaillir ses
pointes, le lustre qui tourne et balaie la caverne ; le reflet qui passe d'un miroir à l'autre, la lentille qui croise ses
lasers et enferme Nova dans une cage de lumière, le plasma qui aspire, la druse qui hérisse le sol et charge, le
kaléidoscope qui tourne ses rayons en rosace.

Écrits ici avant la passe « des boss plus durs » (outremonde_boss_durs.py, appelée par outremonde.py comme pour tout boss de
la région) : elle ajoute le ralentissement (le givre du cristal) de près et la paralysie (l'éclat) de loin, un cœur de plus
par coup (deux de près), des points de vie, la poursuite de plus près. Les tirs partent déjà vite (300 à 400 px/s) : le
joueur trouvait les tirs trop lents. Les coups de près sont des ruées ou des bonds : ils viennent chercher Nova.
Leurs planches : tools/assetgen/characters/outremonde_<id>.py (kit om_kit_cristal)."""
from bosses import _atk
from drakonys import CLASSIC, enemy, phase

QUARTZ, BLANC, AMETHYSTE, PLASMA = "#7ff8ff", "#e6fcff", "#c9a2f2", "#f24fc8"
ECLAT = dict(projectile="eclat_prisme", gravity=0, projectileRadius=4, hitEffect="crystal_shatter",
             sound="sounds/ice_shatter.wav")
CHUTE = {k: v for k, v in ECLAT.items() if k != "gravity"}  # the same shard, falling (its gravity its own)
AMETHYSTE_TIR = dict(projectile="eclat_amethyste", projectileRadius=5, hitEffect="crystal_shatter",
                     sound="sounds/shell_shatter.wav")
PERLE = dict(projectile="perle_plasma", gravity=0, projectileRadius=5, hitEffect="charge_spark", sound="sounds/prism.wav")
ROAR = dict(death="sounds/boss_roar.wav", alert="sounds/boss_roar.wav", hurt="sounds/enemy_hurt.wav")

# (id) des champions (type « champion », 1 à 4) et des seigneurs (type « seigneur », 1 à 5) : l'ordre des tables de
# tools/levelgen/outremonde_salles.py (CHAMPION, CHAMPIONS, SEIGNEURS, entrée « cristal »).
CHAMPIONS = ["facetteur", "miroitiere", "geode_mere", "chandelier"]
SEIGNEURS = ["dame_reflets", "rayonneur", "plasmere", "druse_roi", "kaleidoscope"]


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


# --------------------------------------------------------------------------------------------------------- champions
def facetteur():
    atk = [
        _atk("coup_de_taille", "Coup de taille", "lunge", 2, 170, 0.6, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=400,
             lead=0.6, knockback=300, sound="sounds/shell_shatter.wav"),
        _atk("gerbe_de_facettes", "Gerbe de facettes", "spread", 1, 440, 0.6, 0.25, 0.5, 2.4, "telegraph_gerbe",
             "gerbe", projectileSpeed=380, count=5, spread=50, lead=0.6, origin=[22, -34], knockback=140, **ECLAT),
        # the stalactites fall where Nova is: nowhere to perch out of reach
        _atk("stalactites", "Stalactites", "rain", 1, 900, 0.65, 0.3, 0.5, 3.0, "telegraph_stalactites", "stalactites",
             projectileSpeed=320, gravity=900, count=7, spread=44, lead=0.7, rainHeight=120, knockback=150,
             warningEffect="eruption_warning_ice", **CHUTE),
        _atk("bond_de_quartz", "Bond de quartz", "leap", 2, 560, 0.6, 1.4, 0.6, 4.0, "telegraph_bond", "bond",
             minRange=70, projectileSpeed=280, lead=0.9, leapTime=0.7, knockback=280, sound="sounds/golem_slam.wav"),
    ]
    return _bete("facetteur", "Le Facetteur", "LE FACETTEUR, TAILLEUR DES CAVERNES",
                 "Un bloc de quartz qui se taille lui-même : ses deux bras sont des burins. Il fonce sur toi, fait pleuvoir "
                 "les stalactites de la voûte et retombe de tout son poids.", [48, 52], 48, atk,
                 _deux("Quartz brut", "Quartz taillé", "Le Facetteur se taille à vif : la voûte pleut en stalactites !",
                       [a["id"] for a in atk], QUARTZ, BLANC),
                 QUARTZ, movement="guard", speed=42, chase=1.4, attack_range=150, preferred=60,
                 mult={"charge_shot": 1.2})


def miroitiere():
    atk = [
        _atk("pique_de_miroir", "Piqué de miroir", "dive", 2, 700, 0.6, 0.2, 0.6, 2.6, *CLASSIC, lungeSpeed=580,
             count=1, radius=200, lead=0.8, knockback=300, sound="sounds/dash.wav"),
        _atk("rayon_renvoye", "Rayon renvoyé", "prism", 2, 520, 0.8, 0.6, 0.6, 3.4, "telegraph_rayon", "rayon",
             laserLength=520, bounces=2, arms=0, beamTexture="prism", beamWidth=12, color=QUARTZ, origin=[0, -6],
             knockback=220, sound="sounds/prism.wav"),
        _atk("traque_de_lumiere", "Traque de lumière", "tracker", 1, 640, 0.7, 0.2, 0.6, 4.0, "telegraph_traque",
             "traque", projectile="perle_plasma", projectileSpeed=140, duration=2.6, radius=12, height=40,
             hitEffect="charge_spark", knockback=200, sound="sounds/prism.wav"),
        _atk("doubles_de_miroir", "Doubles de miroir", "mirror", 0, 900, 0.75, 0.3, 0.4, 11.0, "telegraph_doubles",
             "doubles", duration=6.0, projectile="eclat_prisme", count=2),
    ]
    return _bete("miroitiere", "La Miroitière", "LA MIROITIÈRE, MIROIR DES PROFONDEURS",
                 "Un grand miroir de quartz poli qui vole tout seul : il renvoie contre les murs la lumière qu'il prend, "
                 "fond sur toi par la tranche et se dédouble en reflets.", [44, 40], 44, atk,
                 _deux("Miroir clair", "Mille reflets", "La Miroitière se dédouble : un seul des miroirs est vrai !",
                       [a["id"] for a in atk], QUARTZ, AMETHYSTE),
                 QUARTZ, flying=True, movement="fly", reaction="chase", speed=62, chase=1.4, attack_range=260,
                 preferred=90, mult={"wave": 1.3})


def geode_mere():
    atk = [
        _atk("ecrasement_de_geode", "Écrasement", "lunge", 2, 190, 0.6, 0.25, 0.7, 1.5, *CLASSIC, lungeSpeed=380,
             lead=0.6, knockback=300, sound="sounds/story_stone.wav"),
        _atk("jaillissement", "Jaillissement", "eruption", 1, 1100, 0.65, 0.3, 0.5, 2.0, "telegraph_jaillir", "jaillir",
             projectileSpeed=320, gravity=320, count=5, spread=36, lead=0.7, knockback=200,
             warningEffect="eruption_warning_ice", eruptionEffect="crystal_shatter", **AMETHYSTE_TIR),
        _atk("onde_de_druse", "Onde de druse", "ring", 1, 900, 0.75, 0.2, 0.6, 4.6, "telegraph_onde", "onde",
             projectileSpeed=260, radius=700, spread=40, knockback=220, sound="sounds/shell_shatter.wav"),
        _atk("roulade_de_geode", "Roulade de géode", "shell", 2, 1600, 0.75, 0.3, 0.5, 3.8, "telegraph_roulade",
             "roulade", lungeSpeed=440, bounces=1, duration=1.3, vulnerability=1.5, armor=0.35, knockback=320,
             weight=0.6, sound="sounds/story_stone.wav"),
    ]
    return _bete("geode_mere", "La Géode-Mère", "LA GÉODE-MÈRE, VENTRE D'AMÉTHYSTE",
                 "La plus vieille géode des cavernes, fendue sur un ventre d'améthyste : elle écrase, se roule en boule "
                 "de pierre, et ses pointes jaillissent du sol sous tes pieds.", [56, 44], 52, atk,
                 _deux("Coque fermée", "Ventre ouvert", "La Géode-Mère s'ouvre : elle se roule en boule de pierre !",
                       [a["id"] for a in atk], AMETHYSTE, PLASMA),
                 AMETHYSTE, movement="guard", speed=32, chase=1.4, attack_range=150, preferred=70,
                 mult={"melee": 1.2})


def chandelier():
    atk = [
        _atk("chute_du_lustre", "Chute du lustre", "dive", 2, 700, 0.6, 0.2, 0.6, 2.8, *CLASSIC, lungeSpeed=560,
             count=1, radius=200, lead=0.8, knockback=300, sound="sounds/shell_shatter.wav"),
        _atk("pendeloques", "Pendeloques", "rain", 1, 900, 0.6, 0.25, 0.5, 2.6, "telegraph_pluie", "pluie",
             projectileSpeed=320, gravity=900, count=7, spread=46, lead=0.7, rainHeight=110, knockback=140,
             warningEffect="eruption_warning_ice", **CHUTE),
        _atk("faisceau_du_lustre", "Faisceau du lustre", "laser", 2, 420, 0.8, 1.2, 0.7, 4.2, "telegraph_faisceau",
             "faisceau", laserLength=420, sweepDegrees=90, beamTexture="prism", beamWidth=12, color=QUARTZ,
             origin=[0, 18], sound="sounds/laser_fire.wav", telegraphSound="sounds/laser_charge.wav"),
        _atk("couronne_de_pendeloques", "Couronne de pendeloques", "orbit", 1, 110, 0.7, 3.0, 0.8, 4.5,
             "telegraph_couronne", "couronne", projectile="eclat_prisme", count=6, spread=130, radius=60, duration=3.0,
             projectileRadius=5, knockback=160, sound="sounds/prism.wav"),
    ]
    return _bete("chandelier", "Le Chandelier de quartz", "LE CHANDELIER DE QUARTZ, LUSTRE DES CAVERNES",
                 "Un lustre de pendeloques de quartz pendu à rien : il tourne au-dessus de toi, lâche ses pendeloques, "
                 "balaie la caverne d'un faisceau et tombe d'un coup.", [48, 44], 46, atk,
                 _deux("Lustre éteint", "Lustre allumé", "Le Chandelier s'allume : ses pendeloques tournent autour de lui !",
                       [a["id"] for a in atk], QUARTZ, BLANC),
                 QUARTZ, flying=True, movement="fly", reaction="chase", speed=58, chase=1.3, attack_range=260,
                 preferred=90, mult={"charge_shot": 1.2})


# --------------------------------------------------------------------------------------------------------- seigneurs
def dame_reflets():
    atk = [
        _atk("coupure_de_miroir", "Coupure de miroir", "lunge", 2, 170, 0.55, 0.25, 0.6, 1.8, *CLASSIC,
             lungeSpeed=420, lead=0.7, knockback=260, sound="sounds/ice_shatter.wav"),
        _atk("pas_du_reflet", "Pas du reflet", "blink", 2, 620, 0.65, 0.4, 1.0, 3.0, "telegraph_pas", "pas",
             minRange=100, radius=52, knockback=240, projectile="eclat_prisme", sound="sounds/teleport_in.wav"),
        _atk("rayon_plie", "Rayon plié", "prism", 2, 520, 0.8, 0.6, 0.6, 3.6, "telegraph_rayon", "rayon",
             laserLength=500, bounces=1, arms=0, beamTexture="prism", beamWidth=12, color="#ff9be6", origin=[0, -44],
             knockback=220, sound="sounds/prism.wav"),
        _atk("galerie_des_glaces", "Galerie des glaces", "mirror", 0, 900, 0.75, 0.3, 0.4, 11.0, "telegraph_glaces",
             "glaces", duration=6.0, projectile="eclat_prisme", count=2),
    ]
    return _bete("dame_reflets", "La Dame des reflets", "LA DAME DES REFLETS, REINE DES MIROIRS",
                 "Une dame de miroirs debout au milieu de sa galerie : elle passe d'un reflet à l'autre sans traverser "
                 "la salle, coupe de sa robe de verre et plie la lumière contre les murs.", [36, 60], 46, atk,
                 _deux("Reflet", "Galerie des glaces", "La Dame des reflets se multiplie : cherche la vraie !",
                       [a["id"] for a in atk], "#ff9be6", QUARTZ),
                 "#ff9be6", movement="guard", speed=48, chase=1.5, attack_range=150, preferred=60,
                 mult={"charge_shot": 1.2})


def rayonneur():
    atk = [
        _atk("coup_de_lentille", "Coup de lentille", "lunge", 2, 170, 0.6, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=380,
             lead=0.6, knockback=280, sound="sounds/shell_shatter.wav"),
        _atk("croix_de_lasers", "Croix de lasers", "prism", 2, 1000, 0.8, 0.8, 0.7, 3.6, "telegraph_croix", "croix",
             laserLength=900, bounces=2, arms=2, beamTexture="plasma", beamWidth=12, color=PLASMA, origin=[0, -40],
             knockback=220, sound="sounds/laser_fire.wav", telegraphSound="sounds/laser_charge.wav"),
        # aimed where Nova goes: no ledge out of its reach (tests/test_bosses.cpp, the camper)
        _atk("eventail_de_plasma", "Éventail de plasma", "spread", 1, 900, 0.65, 0.25, 0.5, 2.6, "telegraph_spirale",
             "spirale", projectileSpeed=380, count=5, spread=40, lead=0.6, origin=[0, -40], knockback=140, **PERLE),
        _atk("cage_de_lumiere", "Cage de lumière", "cage", 1, 900, 0.8, 0.2, 0.7, 7.5, "telegraph_cage", "cage",
             duration=3.4, radius=110, height=120, knockback=200, projectile="eclat_prisme", projectileSpeed=260,
             burstInterval=0.45, sound="sounds/prism.wav"),
    ]
    return _bete("rayonneur", "Le Rayonneur", "LE RAYONNEUR, LENTILLE DES CAVERNES",
                 "Une grande lentille de quartz sur trois pieds de roche : elle croise ses lasers à travers la salle, "
                 "lance ses perles de plasma en éventail et t'enferme dans une cage de lumière.", [44, 56], 48, atk,
                 _deux("Lentille froide", "Foyer ardent", "Le Rayonneur fait le point : sa cage de lumière se referme !",
                       [a["id"] for a in atk], QUARTZ, PLASMA),
                 QUARTZ, movement="guard", speed=36, chase=1.4, attack_range=150, preferred=70,
                 mult={"wave": 1.2})


def plasmere():
    atk = [
        _atk("gifle_de_plasma", "Gifle de plasma", "lunge", 2, 170, 0.6, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=380,
             lead=0.6, knockback=280, sound="sounds/prism.wav"),
        _atk("nuee_de_plasma", "Nuée de plasma", "cloud_shot", 2, 520, 0.7, 0.25, 0.6, 3.8, "telegraph_nuee", "nuee",
             projectile="perle_plasma", projectileSpeed=320, gravity=420, count=1, spread=0, lead=0.7, radius=40,
             duration=2.8, projectileRadius=6, origin=[0, -40], knockback=160, hitEffect="charge_spark",
             sound="sounds/prism.wav"),
        _atk("aspiration", "Aspiration", "vortex", 1, 640, 0.7, 0.2, 0.7, 6.5, "telegraph_aspire", "aspire", pull=130,
             duration=2.4, knockback=240, sound="sounds/story_steam.wav"),
        _atk("anneaux_de_plasma", "Anneaux de plasma", "ring", 1, 900, 0.7, 0.2, 0.6, 4.2, "telegraph_anneaux",
             "anneaux", projectileSpeed=280, radius=600, spread=40, knockback=220, sound="sounds/prism.wav"),
    ]
    return _bete("plasmere", "La Plasmère", "LA PLASMÈRE, MÈRE DES PLASMIDES",
                 "La bulle de plasma d'où naissent les plasmides, grosse comme une salle : elle t'aspire vers son cœur "
                 "brûlant, crache des nuées de plasma et roule ses anneaux sur le sol.", [52, 52], 50, atk,
                 _deux("Bulle", "Cœur nu", "La Plasmère se gonfle : ses anneaux roulent sur tout le sol !",
                       [a["id"] for a in (atk[0], atk[1], atk[3], atk[2])], PLASMA, BLANC),  # les anneaux dès la phase 1
                 PLASMA, movement="guard", speed=32, chase=1.4, attack_range=150, preferred=70,
                 mult={"projectile": 0.8, "charge_shot": 1.3})


def druse_roi():
    atk = [
        _atk("coup_de_sceptre", "Coup de sceptre", "slam", 2, 150, 0.6, 0.3, 0.7, 2.2, *CLASSIC, projectileSpeed=260,
             knockback=280, sound="sounds/golem_slam.wav"),
        _atk("herse_de_cristal", "Herse de cristal", "eruption", 1, 620, 0.65, 0.3, 0.5, 3.0, "telegraph_herse",
             "herse", projectileSpeed=320, gravity=320, count=6, spread=40, lead=0.7, knockback=200,
             warningEffect="eruption_warning_ice", eruptionEffect="crystal_shatter", **AMETHYSTE_TIR),
        _atk("ruee_du_roi", "Ruée du roi", "charge", 2, 440, 0.7, 0.8, 0.8, 3.0, "telegraph_ruee", "ruee",
             minRange=80, lungeSpeed=360, knockback=300, sound="sounds/story_stone.wav"),
        _atk("chute_de_druses", "Chute de druses", "missile", 2, 900, 0.65, 0.3, 0.6, 5.5, "telegraph_chute", "chute",
             count=3, burstInterval=0.6, stagger=0.3, duration=0.8, radius=30, knockback=240,
             sound="sounds/shell_shatter.wav"),
    ]
    return _bete("druse_roi", "Le Druse-Roi", "LE DRUSE-ROI, COURONNÉ DE POINTES",
                 "Une druse lourde qui porte sa couronne de pointes comme un roi : son sceptre fait trembler le sol, "
                 "le sol se hérisse de cristal sous tes pieds et ses druses tombent là où tu étais.", [60, 52], 54, atk,
                 _deux("Pointes", "Couronne hérissée", "Le Druse-Roi se hérisse : ses druses tombent de la voûte !",
                       [a["id"] for a in atk], AMETHYSTE, QUARTZ),
                 AMETHYSTE, movement="guard", speed=30, chase=1.4, attack_range=150, preferred=70,
                 mult={"impulse": 1.2})


def kaleidoscope():
    atk = [
        _atk("coup_de_rosace", "Coup de rosace", "dive", 2, 700, 0.6, 0.2, 0.6, 2.6, *CLASSIC, lungeSpeed=560,
             count=1, radius=200, lead=0.8, knockback=300, sound="sounds/dash.wav"),
        _atk("rosace_de_rayons", "Rosace de rayons", "prism", 2, 520, 0.8, 0.8, 0.7, 3.6, "telegraph_rosace", "rosace",
             laserLength=460, bounces=1, arms=2, beamTexture="prism", beamWidth=10, color=AMETHYSTE, origin=[0, 0],
             knockback=220, sound="sounds/prism.wav"),
        _atk("spirale_d_eclats", "Spirale d'éclats", "spiral", 1, 300, 0.7, 0.2, 0.5, 4.2, "telegraph_spirale",
             "spirale", projectileSpeed=320, arms=5, spread=12, burstInterval=0.2, duration=1.8, origin=[0, 0],
             knockback=130, **ECLAT),
        _atk("mille_reflets", "Mille reflets", "mirror", 0, 900, 0.75, 0.3, 0.4, 11.0, "telegraph_reflets", "reflets",
             duration=6.0, projectile="eclat_prisme", count=2),
    ]
    return _bete("kaleidoscope", "Le Kaléidoscope", "LE KALÉIDOSCOPE, ROSACE VIVANTE",
                 "Une rosace de verres colorés qui tourne sur elle-même au-dessus de la salle : ses rayons se croisent, "
                 "ses éclats partent en spirale, et elle fond sur toi par son centre.", [48, 48], 46, atk,
                 _deux("Rosace", "Mille couleurs", "Le Kaléidoscope tourne plus vite : ses reflets se multiplient !",
                       [a["id"] for a in atk], AMETHYSTE, PLASMA),
                 AMETHYSTE, flying=True, movement="fly", reaction="chase", speed=60, chase=1.4, attack_range=260,
                 preferred=90, mult={"charge_shot": 1.2})


def tous():
    """Les neuf, dans l'ordre : les quatre champions, puis les cinq seigneurs."""
    return [facetteur(), miroitiere(), geode_mere(), chandelier(), dame_reflets(), rayonneur(), plasmere(), druse_roi(),
            kaleidoscope()]
