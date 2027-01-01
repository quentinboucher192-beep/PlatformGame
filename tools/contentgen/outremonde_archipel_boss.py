"""1er janvier : les boss de L'Archipel des lunes, portés à dix comme ceux des régions ouvertes (la gardienne, La Fileuse
d'orbites, quatre champions, cinq seigneurs des lieux).

Appelé par tools/contentgen/outremonde_archipel.py (toutes) : `tous()` rend leurs neuf fiches, avant la passe des boss durs
(outremonde_boss_durs.durcir, appelée par outremonde.py comme pour tout boss de la région : +1 cœur par coup, le
ralentissement de près et la paralysie de loin de l'Archipel, plus de PV, la poursuite de plus près). Chacun porte en plus
son effet à lui, posé ici : la brûlure des comètes et de la couronne du soleil, le poison de la poussière de lune, le
ralentissement de la gravité, la paralysie du choc des météores ; tous viennent au corps à corps et tirent vite (280 à
420 px/s : le joueur trouvait les tirs trop lents).

Chacun seul dans son arène, sous une carapace que trois leviers à minuterie mettent à nu (outremonde_salles.arene_de_bete,
posée par tools/levelgen/outremonde_archipel.py, BOSS) ; `bossKind` champion, deux phases. Leurs planches :
tools/assetgen/characters/outremonde_<id>.py (kit om_kit_archipel, Lunaire.rangs).

Les champions :
  bouc_meteore     Le Bouc-Météore : un bouc de régolithe aux cornes de météorite ; il charge, frappe le sol (un cratère qui
                   s'ouvre en onde), bondit sur Nova, et des éclats de météore lui retombent dessus ;
  mante_eclipse    La Mante d'éclipse (elle vole) : une mante au corps d'ombre et aux faux de couronne solaire ; elle passe
                   d'un pas de l'ombre derrière Nova, fauche, et sa spirale d'éclats brûle ;
  carapace_lune    La Carapace-Lune : une tortue dont la carapace est une petite lune ; elle s'y roule et rebondit, tire le
                   vide vers elle (sa gravité) et crache de la poussière qui empoisonne ;
  albatros_orbite  L'Albatros d'orbite (il vole) : un grand oiseau d'opale qui tient deux lunes en orbite ; il pique droit,
                   souffle de ses ailes et fait tourner ses lunes.
Les seigneurs des lieux :
  mere_marees      La Mère des marées : une grande méduse de lune ; sa marée d'opale monte dans la salle (on attend sur les
                   éclats), ses filaments paralysent, ses ondes roulent ;
  veilleur_eclipse Le Veilleur d'éclipse (il vole) : un œil immense dans un anneau de nuit ; son regard balaie la salle, il
                   enferme Nova dans une cage de lumière, apparaît derrière elle, et ses doubles la trompent ;
  grand_cometaire  Le Grand Cométaire : une comète qui a pris pied, crinière de glace et sabots de feu ; ses comètes tombent
                   sur les cibles verrouillées, il charge en laissant de la glace, il saute et retombe de tout son poids ;
  avaleur_astres   L'Avaleur d'astres : un ver des cratères, une gueule ronde pleine de dents de régolithe ; il avale le vide
                   (son aspiration), mord, crache des nuées de poussière qui empoisonnent ;
  roi_selenite     Le Roi-Sélénite : un colosse de pierre de lune ; ses presses tombent du ciel, le sol fait éruption en
                   cratères, son rayon se brise d'une paroi à l'autre.
"""
from bosses import _atk
from drakonys import CLASSIC, enemy, phase

LUNE, OPALE, NUIT, OR, GLACE, BRAISE = "#ddd8c4", "#86d8d2", "#30495a", "#ffd27a", "#7fe8ff", "#f0a04a"
ROAR = dict(death="sounds/boss_roar.wav", alert="sounds/boss_roar.wav", hurt="sounds/enemy_hurt.wav")
LUNES = dict(projectile="lunette", gravity=0, projectileRadius=6, hitEffect="crystal_shatter",
             sound="sounds/boomerang_throw.wav")
ECLATS = dict(projectile="eclat_lune", gravity=0, projectileRadius=5, hitEffect="crystal_shatter",
              sound="sounds/shield_block.wav")
COMETES = dict(projectile="comete", gravity=0, projectileRadius=6, hitEffect="fire_burst", sound="sounds/fireball.wav")
MOTTES = dict(projectile="motte", projectileRadius=6, hitEffect="burrow_dirt", sound="sounds/slime_split.wav")
BRULE = dict(burn=2.2)                       # la comète, la couronne du soleil
POUDRE = dict(poison=5.0)                    # la poussière de lune
LOURD = dict(slow=0.5, slowDuration=2.0)     # la gravité
CHOC = dict(stun=0.6)                        # le choc des météores

# (id, variante) des champions (type « champion », 1 à 4) et des seigneurs (type « seigneur », 1 à 5) : l'ordre des tables
# de tools/levelgen/outremonde_salles.py (CHAMPION, CHAMPIONS, SEIGNEURS, entrée « archipel »).
CHAMPIONS = ["bouc_meteore", "mante_eclipse", "carapace_lune", "albatros_orbite"]
SEIGNEURS = ["mere_marees", "veilleur_eclipse", "grand_cometaire", "avaleur_astres", "roi_selenite"]


def _bete(id, name, title, desc, size, hp, attacks, phases, light, **kw):
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000,
              score=2500, drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}],
              light=light, radius=96, los=False, sounds=dict(ROAR), **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": 70, "phases": phases}
    d["bossKind"] = "champion"
    return d


def _deux(nom1, nom2, texte, attaques, light1, light2, premiere=3):
    """Deux phases : les `premiere` premières attaques (trois ; quatre pour un volant qui garde ses distances, sinon son
    coup de près n'est jamais choisi contre un joueur qui court : tests/test_bosses.cpp), puis toutes, plus vite, deux coups
    par enchaînement."""
    return [phase(nom1, 1.0, attaques[:premiere], lightColor=light1),
            phase(nom2, 0.5, attaques, 1.2, 0.85, texte, combo=2, lightColor=light2)]


# ------------------------------------------------------------------------------------------------------ les champions
def bouc_meteore():
    atk = [
        _atk("coup_de_cornes", "Coup de cornes", "melee", 2, 70, 0.55, 0.25, 0.6, 1.8, *CLASSIC, knockback=320,
             sound="sounds/golem_slam.wav", **CHOC),
        _atk("ruee_meteore", "Ruée météore", "charge", 2, 460, 0.65, 0.8, 0.7, 2.8, "telegraph_ruee", "ruee",
             minRange=80, lungeSpeed=380, knockback=320, sound="sounds/dash.wav", **CHOC),
        _atk("cratere", "Cratère", "slam", 2, 160, 0.6, 0.3, 0.6, 2.6, "telegraph_cratere", "cratere",
             projectileSpeed=300, knockback=280, sound="sounds/golem_slam.wav", **LOURD),
        _atk("bond_du_bouc", "Bond du bouc", "leap", 2, 560, 0.6, 1.2, 0.6, 3.6, "telegraph_cratere", "cratere",
             minRange=70, leapTime=0.65, projectileSpeed=260, lead=0.8, quake=True, knockback=280,
             sound="sounds/golem_slam.wav", **CHOC),
        _atk("pluie_de_meteores", "Pluie de météores", "rain", 1, 900, 0.6, 0.25, 0.5, 3.0, "telegraph_ruee", "ruee",
             projectileSpeed=340, count=6, spread=44, lead=0.7, rainHeight=120,
             warningEffect="eruption_warning_fire", knockback=150, **dict(COMETES, gravity=900), **BRULE),
    ]
    return _bete("bouc_meteore", "Le Bouc-Météore", "LE BOUC-MÉTÉORE, CORNES DE L'ARCHIPEL",
                 "Un bouc de régolithe dont les cornes sont deux météorites tombées sur lui : il fonce tête baissée, "
                 "ouvre un cratère à chaque coup de sabot, et le ciel lui renvoie ses pierres.", [52, 44], 50, atk,
                 _deux("Cornes froides", "Cornes brûlantes", "Le Bouc-Météore frappe le sol : le ciel lui rend ses pierres !",
                       [a["id"] for a in atk], LUNE, BRAISE, premiere=4),
                 LUNE, movement="guard", speed=46, chase=1.5, attack_range=160, preferred=60,
                 mult={"charge_shot": 1.2})


def mante_eclipse():
    atk = [
        _atk("fauche_d_ombre", "Fauche d'ombre", "melee", 2, 76, 0.5, 0.25, 0.55, 1.6, *CLASSIC, knockback=260,
             sound="sounds/slash.wav", **LOURD),
        _atk("pas_d_eclipse", "Pas d'éclipse", "blink", 2, 620, 0.55, 0.35, 0.6, 2.6, "telegraph_eclipse", "eclipse",
             minRange=90, radius=56, knockback=250, sound="sounds/shadow_step.wav", **CHOC),
        _atk("pique_de_couronne", "Piqué de couronne", "dive", 2, 700, 0.6, 0.2, 0.6, 3.0, "telegraph_eclipse", "eclipse",
             lungeSpeed=580, count=1, radius=200, lead=0.8, knockback=300, sound="sounds/dash.wav", **BRULE),
        _atk("spirale_d_eclats", "Spirale d'éclats", "spiral", 1, 320, 0.7, 0.2, 0.5, 4.2, "telegraph_spirale",
             "spirale", projectileSpeed=300, arms=4, spread=14, burstInterval=0.2, duration=1.8, origin=[0, -24],
             knockback=130, **ECLATS, **BRULE),
    ]
    return _bete("mante_eclipse", "La Mante d'éclipse", "LA MANTE D'ÉCLIPSE, FAUX DU SOLEIL NOIR",
                 "Une mante faite de l'ombre d'une lune sur une autre, ses faux bordées de la couronne du soleil : elle "
                 "disparaît et reparaît dans ton dos, et ses éclats tournent en brûlant.", [36, 48], 44, atk,
                 _deux("Pénombre", "Éclipse totale", "La Mante d'éclipse éteint le ciel : ses éclats tournent en spirale !",
                       [a["id"] for a in atk], NUIT, BRAISE, premiere=4),  # la spirale dès la phase 1
                 BRAISE, flying=True, movement="fly", reaction="chase", speed=70, chase=1.4, attack_range=240,
                 preferred=70, mult={"wave": 1.2})


def carapace_lune():
    atk = [
        _atk("morsure_de_tortue", "Morsure de tortue", "lunge", 2, 160, 0.55, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=380,
             lead=0.6, knockback=280, sound="sounds/story_stone.wav", **POUDRE),
        _atk("roulade_lunaire", "Roulade lunaire", "shell", 2, 1600, 0.7, 0.3, 0.5, 6.5, "telegraph_roulade",
             "roulade", lungeSpeed=440, bounces=2, duration=1.4, vulnerability=1.5, armor=0.35, knockback=320,
             weight=0.6, sound="sounds/story_stone.wav", **CHOC),
        _atk("gravite", "Gravité", "vortex", 1, 640, 0.7, 0.2, 0.7, 6.0, "telegraph_gravite", "gravite", pull=120,
             duration=2.4, knockback=240, sound="sounds/inhale.wav", **LOURD),
        _atk("crachat_de_poussiere", "Crachat de poussière", "arc", 1, 900, 0.55, 0.3, 0.45, 1.5, "telegraph_gravite",
             "gravite", minRange=0, projectileSpeed=480, gravity=760, count=4, spread=30, lead=0.8, origin=[24, -16],
             knockback=140, **MOTTES, **POUDRE),
    ]
    return _bete("carapace_lune", "La Carapace-Lune", "LA CARAPACE-LUNE, TORTUE DES ORBITES",
                 "Une tortue si vieille que sa carapace est devenue une petite lune, avec ses cratères et sa gravité : "
                 "elle s'y roule en boule, tire le vide vers elle et crache une poussière qui empoisonne.", [56, 40], 52, atk,
                 _deux("Lune pleine", "Lune lourde", "La Carapace-Lune s'alourdit : tout le vide tombe vers elle !",
                       [a["id"] for a in (atk[0], atk[3], atk[2], atk[1])], LUNE, OPALE),  # la roulade (longue) en phase 2
                 LUNE, movement="guard", speed=36, chase=1.4, attack_range=160, preferred=60,
                 mult={"charge_shot": 1.3})


def albatros_orbite():
    atk = [
        _atk("coup_de_bec", "Coup de bec", "lunge", 2, 170, 0.5, 0.25, 0.6, 1.6, *CLASSIC, lungeSpeed=420, lead=0.7,
             knockback=260, sound="sounds/slash.wav", **CHOC),
        _atk("pique_d_orbite", "Piqué d'orbite", "dive", 2, 700, 0.6, 0.2, 0.6, 2.8, "telegraph_pique", "pique",
             lungeSpeed=580, count=1, radius=200, lead=0.8, knockback=300, sound="sounds/dash.wav", **LOURD),
        _atk("coup_d_ailes", "Coup d'ailes", "gust", 1, 480, 0.75, 2.0, 0.7, 5.0, "telegraph_ailes", "ailes",
             pull=170, duration=2.0, burstInterval=0.4, count=1, spread=10, projectileSpeed=320, origin=[20, -8],
             knockback=150, **dict(ECLATS, sound="sounds/story_steam.wav")),
        _atk("lunes_en_orbite", "Lunes en orbite", "orbit", 1, 120, 0.7, 3.0, 0.8, 4.4, "telegraph_ailes", "ailes",
             count=4, spread=90, radius=70, duration=3.0, knockback=170, **LUNES, **CHOC),
        _atk("volee_d_opale", "Volée d'opale", "spread", 1, 460, 0.55, 0.25, 0.5, 2.2, "telegraph_pique", "pique",
             projectileSpeed=380, count=5, spread=40, lead=0.6, origin=[20, -8], knockback=130, **ECLATS),
    ]
    return _bete("albatros_orbite", "L'Albatros d'orbite", "L'ALBATROS D'ORBITE, AILES DE L'ARCHIPEL",
                 "Un albatros d'opale qui fait le tour des lunes sans jamais se poser : deux petites lunes tournent "
                 "autour de lui, il pique droit sur toi et son coup d'ailes te rejette dans le vide.", [56, 36], 46, atk,
                 _deux("Vol plané", "Orbite basse", "L'Albatros d'orbite resserre son vol : ses lunes tournent autour de lui !",
                       [a["id"] for a in (atk[0], atk[1], atk[4], atk[2], atk[3])], OPALE, LUNE,
                       premiere=4),  # la volée et le coup d'ailes dès la phase 1
                 OPALE, flying=True, movement="fly", reaction="chase", speed=72, chase=1.4, attack_range=260,
                 preferred=80, mult={"wave": 1.2})


# ---------------------------------------------------------------------------------------------- les seigneurs des lieux
def mere_marees():
    atk = [
        _atk("filaments", "Filaments", "melee", 2, 72, 0.55, 0.3, 0.6, 1.8, *CLASSIC, knockback=240,
             sound="sounds/slime_split.wav", **CHOC),
        _atk("maree_d_opale", "Marée d'opale", "flood", 2, 2000, 1.0, 0.5, 0.6, 7.0, "telegraph_maree", "maree",
             duration=3.5, height=56, sound="sounds/lava_rise.wav", **LOURD),
        # (du haut d'une corniche, on n'est pas à l'abri : tests/test_bosses.cpp, le joueur perché)
        _atk("jet_d_opale", "Jet d'opale", "arc", 1, 1200, 0.55, 0.25, 0.5, 2.2, "telegraph_onde", "onde",
             minRange=0, projectileSpeed=500, count=3, spread=24, lead=0.8, origin=[0, -12], knockback=140,
             **dict(ECLATS, gravity=760), **LOURD),
        _atk("onde_de_maree", "Onde de marée", "ring", 1, 900, 0.6, 0.2, 0.5, 2.6, "telegraph_onde", "onde",
             projectileSpeed=340, radius=420, spread=44, knockback=220, sound="sounds/story_tock.wav", **LOURD),
        _atk("etreinte_de_lune", "Étreinte de lune", "lunge", 2, 170, 0.6, 0.25, 0.7, 2.0, "telegraph_onde", "onde",
             lungeSpeed=380, lead=0.6, knockback=280, sound="sounds/slime_split.wav", **CHOC),
        _atk("perles_de_maree", "Perles de marée", "orbit", 1, 110, 0.7, 3.0, 0.8, 4.5, "telegraph_maree", "maree",
             count=5, spread=120, radius=62, duration=3.0, knockback=160, **LUNES, **POUDRE),
    ]
    return _bete("mere_marees", "La Mère des marées", "LA MÈRE DES MARÉES, CŒUR DES LUNES",
                 "Une méduse grande comme une lune, qui tire les marées de tout l'Archipel : quand elle se gonfle, la "
                 "salle se remplit d'opale. Monte sur les éclats et attends qu'elle retombe.", [52, 56], 52, atk,
                 _deux("Marée basse", "Grande marée", "La Mère des marées se gonfle : ses perles tournent autour d'elle !",
                       [a["id"] for a in atk], OPALE, GLACE, premiere=4),
                 OPALE, movement="guard", speed=32, chase=1.4, attack_range=160, preferred=70,
                 mult={"wave": 1.2})


def veilleur_eclipse():
    atk = [
        _atk("battement_d_anneau", "Battement d'anneau", "lunge", 2, 180, 0.55, 0.25, 0.6, 1.8, *CLASSIC,
             lungeSpeed=420, lead=0.7, knockback=260, sound="sounds/story_tock.wav", **LOURD),
        _atk("regard_noir", "Regard noir", "laser", 2, 420, 0.8, 1.2, 0.7, 4.2, "telegraph_regard", "regard",
             laserLength=420, sweepDegrees=70, beamTexture="frost", beamWidth=12, color=OPALE, origin=[0, -4],
             sound="sounds/supernova.wav", **CHOC),
        _atk("cage_de_lumiere", "Cage de lumière", "cage", 1, 900, 0.8, 0.2, 0.7, 7.0, "telegraph_cage", "cage",
             duration=3.2, radius=110, height=120, knockback=200, projectile="eclat_lune", projectileSpeed=260,
             burstInterval=0.4, sound="sounds/story_chain.wav", **BRULE),
        _atk("pas_de_nuit", "Pas de nuit", "blink", 2, 620, 0.6, 0.35, 0.8, 3.0, "telegraph_regard", "regard",
             minRange=100, radius=54, knockback=240, sound="sounds/shadow_step.wav", **CHOC),
        _atk("reflets_d_eclipse", "Reflets d'éclipse", "mirror", 0, 800, 0.9, 0.4, 0.6, 10.0, "telegraph_cage", "cage",
             duration=10),
    ]
    return _bete("veilleur_eclipse", "Le Veilleur d'éclipse", "LE VEILLEUR D'ÉCLIPSE, ŒIL DE LA NUIT",
                 "Un œil immense pris dans un anneau de nuit, là où une lune passe devant l'autre : son regard balaie la "
                 "salle, sa cage de lumière t'enferme, et ses reflets te mentent.", [48, 48], 48, atk,
                 _deux("Regard", "Nuit totale", "Le Veilleur d'éclipse ferme le ciel : ses reflets te cernent !",
                       [a["id"] for a in atk], OPALE, NUIT),
                 OPALE, flying=True, movement="fly", reaction="chase", speed=60, chase=1.4, attack_range=260,
                 preferred=80, mult={"charge_shot": 1.2})


def grand_cometaire():
    atk = [
        _atk("sabot_de_feu", "Sabot de feu", "melee", 2, 70, 0.55, 0.25, 0.6, 1.8, *CLASSIC, knockback=300,
             sound="sounds/golem_slam.wav", **BRULE),
        _atk("cometes_verrouillees", "Comètes verrouillées", "missile", 2, 900, 0.65, 0.3, 0.6, 5.0, "telegraph_cometes",
             "cometes", count=3, burstInterval=0.7, stagger=0.3, duration=0.8, radius=30, knockback=240,
             sound="sounds/fireball.wav", **BRULE),
        _atk("galop_de_glace", "Galop de glace", "charge", 2, 460, 0.65, 0.8, 0.7, 3.0, "telegraph_galop", "galop",
             minRange=80, lungeSpeed=400, knockback=300, sound="sounds/dash.wav", **LOURD),
        _atk("chute_de_comete", "Chute de comète", "skyfall", 2, 1800, 0.6, 0.6, 0.5, 3.4, "telegraph_cometes", "cometes",
             count=1, duration=0.9, radius=30, projectileSpeed=340, projectileRadius=10, burstInterval=0.4,
             knockback=300, sound="sounds/golem_slam.wav", **CHOC),
        _atk("crins_de_glace", "Crins de glace", "spread", 1, 460, 0.55, 0.25, 0.5, 2.4, "telegraph_galop", "galop",
             projectileSpeed=400, count=5, spread=36, lead=0.6, origin=[22, -30], knockback=130, **COMETES, **LOURD),
    ]
    return _bete("grand_cometaire", "Le Grand Cométaire", "LE GRAND COMÉTAIRE, CRINIÈRE DE L'ARCHIPEL",
                 "Une comète qui a pris pied sur une lune et n'en est plus repartie : crinière de glace, sabots de feu. Il "
                 "galope en laissant du givre, et les comètes tombent là où il t'a vu.", [56, 48], 52, atk,
                 _deux("Queue de glace", "Tête de feu", "Le Grand Cométaire s'embrase : le ciel tombe en comètes !",
                       [a["id"] for a in atk], GLACE, BRAISE),
                 GLACE, movement="guard", speed=44, chase=1.5, attack_range=160, preferred=60,
                 mult={"charge_shot": 1.2})


def avaleur_astres():
    atk = [
        _atk("morsure_ronde", "Morsure ronde", "melee", 3, 66, 0.5, 0.25, 0.5, 1.4, *CLASSIC, knockback=280,
             sound="sounds/slash.wav", **POUDRE),
        _atk("avaler_le_vide", "Avaler le vide", "vortex", 1, 660, 0.7, 0.2, 0.7, 6.0, "telegraph_avaler", "avaler",
             pull=130, duration=2.4, knockback=240, sound="sounds/inhale.wav", **LOURD),
        _atk("nuee_de_poussiere", "Nuée de poussière", "cloud_shot", 2, 520, 0.7, 0.25, 0.6, 4.0, "telegraph_nuee",
             "nuee", projectile="motte", projectileSpeed=320, gravity=420, count=1, spread=0, lead=0.7, radius=44,
             duration=3.0, look="ash", projectileRadius=7, origin=[24, -20], knockback=160, sound="sounds/slime_split.wav",
             **POUDRE),
        _atk("surgir", "Surgir", "leap", 2, 560, 0.65, 0.3, 0.6, 2.6, "telegraph_avaler", "avaler", minRange=70,
             leapTime=0.7, projectileSpeed=220, knockback=260, quake=True, lead=0.6, sound="sounds/golem_slam.wav",
             **CHOC),
        _atk("crachat_d_astres", "Crachat d'astres", "spread", 1, 460, 0.55, 0.25, 0.5, 2.2, "telegraph_nuee", "nuee",
             projectileSpeed=380, count=4, spread=30, lead=0.6, origin=[24, -20], knockback=130, **LUNES, **POUDRE),
    ]
    return _bete("avaleur_astres", "L'Avaleur d'astres", "L'AVALEUR D'ASTRES, GUEULE DES CRATÈRES",
                 "Un ver des cratères, une gueule ronde bordée de dents de régolithe : il avale le vide et tout ce qui "
                 "y flotte, et recrache une poussière de lune qui empoisonne.", [56, 44], 54, atk,
                 _deux("Faim lente", "Faim d'astres", "L'Avaleur d'astres ouvre grand : il avale tout le vide !",
                       [a["id"] for a in atk], LUNE, OPALE, premiere=4),
                 LUNE, movement="guard", speed=38, chase=1.5, attack_range=180, preferred=60,
                 mult={"ground_pound": 1.3})


def roi_selenite():
    atk = [
        _atk("poing_de_selenite", "Poing de sélénite", "melee", 2, 70, 0.6, 0.25, 0.7, 2.0, *CLASSIC, knockback=300,
             sound="sounds/golem_slam.wav", **CHOC),
        _atk("presses_lunaires", "Presses lunaires", "press", 2, 1500, 0.75, 0.3, 0.5, 6.0, "telegraph_presses",
             "presses", count=3, arms=1, burstInterval=0.7, duration=0.5, knockback=320, sound="sounds/golem_slam.wav",
             **LOURD),
        _atk("crateres_en_feu", "Cratères en feu", "eruption", 1, 620, 0.7, 0.3, 0.5, 3.4, "telegraph_presses", "presses",
             projectile="comete", projectileSpeed=300, gravity=300, count=5, spread=36, lead=0.7, projectileRadius=6,
             knockback=200, warningEffect="eruption_warning_fire", eruptionEffect="eruption_fire", hitEffect="fire_burst",
             sound="sounds/lava_rise.wav", **BRULE),
        _atk("rayon_de_selenite", "Rayon de sélénite", "prism", 2, 360, 0.75, 0.5, 0.5, 3.2, "telegraph_rayon", "rayon",
             laserLength=340, bounces=2, arms=0, beamTexture="prism", beamWidth=8, color=OPALE, origin=[0, -56],
             knockback=160, sound="sounds/prism.wav", **CHOC),
        _atk("eclats_de_pierre", "Éclats de pierre", "ring", 1, 900, 0.7, 0.2, 0.6, 4.6, "telegraph_rayon", "rayon",
             projectileSpeed=300, radius=600, spread=40, knockback=220, sound="sounds/story_stone.wav", **LOURD),
    ]
    return _bete("roi_selenite", "Le Roi-Sélénite", "LE ROI-SÉLÉNITE, TRÔNE DE PIERRE DE LUNE",
                 "Un colosse de pierre de lune assis sur le plus vieux rocher de l'Archipel : ses presses tombent du "
                 "ciel, le sol s'ouvre en cratères de feu et son rayon rebondit d'une paroi à l'autre.", [48, 60], 56, atk,
                 _deux("Pierre pâle", "Pierre vive", "Le Roi-Sélénite se lève : ses cratères s'embrasent !",
                       [a["id"] for a in atk], LUNE, OR),
                 LUNE, movement="guard", speed=30, chase=1.4, attack_range=160, preferred=70,
                 mult={"charge_shot": 1.2})


def tous():
    """Les neuf, dans l'ordre : les quatre champions, puis les cinq seigneurs."""
    return [bouc_meteore(), mante_eclipse(), carapace_lune(), albatros_orbite(), mere_marees(), veilleur_eclipse(),
            grand_cometaire(), avaleur_astres(), roi_selenite()]
