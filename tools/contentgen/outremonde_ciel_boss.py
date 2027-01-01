"""Le Ciel des épaves à dix boss : L'Amiral fantôme, son gardien, et neuf autres, comme dans les régions ouvertes : quatre
champions (type de salle « champion », variantes 1 à 4) et cinq seigneurs des lieux (type « seigneur », variantes 1 à 5),
chacun dans l'arène de sa salle (tools/levelgen/outremonde_ciel.py, BOSS ; tools/levelgen/outremonde_salles.py, CHAMPION,
CHAMPIONS et SEIGNEURS, entrée « ciel »). Écrits dans data/enemies par tools/contentgen/outremonde.py (région « ciel »), puis
durcis comme tous les boss de L'Outremonde (outremonde_boss_durs.durcir : +1 cœur par coup et +1 encore de près, la brûlure
du feu follet sur les coups de près, le ralentissement de la rafale sur le tir le plus fort, plus de PV, plus vite au contact).

Le joueur les voulait bien plus durs : chacun vient au corps à corps (une attaque de près dans chaque phase, la poursuite),
tire vite (300 à 420 px/s, la limite de ce qui se lit : outremonde_durcir.SHOT_MAX) et porte en plus ses propres effets
néfastes, choisis par sa nature (la poudre étourdit, le goudron et la suie empoisonnent, le feu follet brûle, le vent
ralentit). Tous leurs types d'attaque sont déjà dans le moteur : aucune règle de simulation ne change.

Les champions :
  figure_proue   La Figure de proue : la sirène de bois arrachée à sa proue ; elle éperonne, bondit de tout son poids,
                 crache ses échardes, et les vergues tombent du ciel autour d'elle.
  voile_spectre  La Voile-Spectre : une grande voile fantôme sur son squelette de vergues ; elle fond sur Nova, la pousse
                 de sa traîne vers le vide, fait pleuvoir la mitraille et lâche les feux de Saint-Elme qui la suivent.
  cabestan       Le Cabestan : le treuil d'un vaisseau amiral, qui marche sur ses barres ; il frappe, roule sur le pont,
                 vire sa chaîne et tire Nova vers lui, balaie le pont de boulets ramés.
  sainte_barbe   La Sainte-Barbe : la soute à poudre du vaisseau amiral, levée sur ses tonneaux ; son refouloir, ses
                 grappes de tonnelets qui comptent et sautent, les mines de poudre sous Nova, la salve de ses pierriers.

Les seigneurs des lieux :
  timonier       Le Timonier : le fantôme de l'homme de barre, sa roue à la main ; il disparaît et reparaît dans le dos de
                 Nova, sa roue tourne en spirale de boulets, ses rayons tournent autour de lui.
  albatros       L'Albatros de suie : l'oiseau noir qui suit les épaves ; il pique serres en avant, lâche ses plumes de
                 suie (poison), et ses ailes soulèvent la tempête.
  noeud_coulant  Le Nœud-Coulant : un nœud de haubans goudronnés qui a pris vie ; il fouette, enferme Nova dans un filet de
                 cordages, la ramène à lui, et son cordage balaie le pont à hauteur d'homme.
  lanterne_mere  La Lanterne-Mère : le grand fanal de poupe ; son trait de lumière balaie la salle, son essaim de feux
                 follets la suit, sa couronne de follets tourne autour d'elle.
  brise_mats     Le Brise-Mâts : le géant de la tempête qui a brisé la flotte ; il frappe d'un tronçon de mât, charge, fait
                 tomber les mâts du ciel et son pas fait courir une onde sur le pont.
Leurs planches : tools/assetgen/characters/outremonde_<id>.py (kit om_kit_ciel2) ; leurs tirs, la planche du Ciel
(tools/assetgen/outremonde_projectiles_ciel.py : boulet, tonnelet, feu_follet, rafale, ancre, mitraille, boulet_rame et, pour
eux, plume_suie, goutte_goudron, clou_rouille, eclat_fanal)."""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy, phase  # noqa: E402

FOLLET, PALE, BLANC, LAITON, SUIE = "#5ff0d8", "#9ff2e0", "#e4fff8", "#e8c060", "#8a94a8"

BOULET = dict(projectile="boulet", gravity=0, projectileRadius=5, hitEffect="rock_shatter", sound="sounds/bomb_explode.wav")
MITRAILLE = dict(projectile="mitraille", projectileRadius=5, hitEffect="rock_shatter", sound="sounds/story_tick.wav")
FOLLETS = dict(projectile="feu_follet", gravity=0, projectileRadius=5, hitEffect="hit_spark", sound="sounds/wisp_teleport.wav")
RAFALE = dict(projectile="rafale", gravity=0, projectileRadius=5, hitEffect="slam_dust", sound="sounds/inhale.wav")
PLUME = dict(projectile="plume_suie", gravity=0, projectileRadius=4, hitEffect="slam_dust", sound="sounds/bat_screech.wav")
GOUDRON = dict(projectile="goutte_goudron", projectileRadius=5, hitEffect="spores", sound="sounds/spore_spit.wav")
CLOU = dict(projectile="clou_rouille", gravity=0, projectileRadius=4, hitEffect="hit_spark", sound="sounds/shield_block.wav")
FANAL = dict(projectile="eclat_fanal", gravity=0, projectileRadius=4, hitEffect="hit_spark", sound="sounds/shell_shatter.wav")
RAME = dict(projectile="boulet_rame", projectileRadius=6, hitEffect="rock_shatter", sound="sounds/story_chain.wav")
SANS_G = lambda d: {k: v for k, v in d.items() if k != "gravity"}  # noqa: E731  (a rain falls by its own gravity)
POUDRE = dict(stun=0.6)           # l'explosion étourdit
POISON = dict(poison=5.0)         # la suie, le goudron
VENT = dict(slow=0.5, slowDuration=1.8)

# (id, variante) des champions (type « champion », 1 à 4) et des seigneurs (type « seigneur », 1 à 5) : l'ordre des tables
# de tools/levelgen/outremonde_salles.py (CHAMPION, CHAMPIONS, SEIGNEURS, entrée « ciel »).
CHAMPIONS = ["figure_proue", "voile_spectre", "cabestan", "sainte_barbe"]
SEIGNEURS = ["timonier", "albatros", "noeud_coulant", "lanterne_mere", "brise_mats"]


def _sons():
    return {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/boss_roar.wav", "alert": "sounds/boss_roar.wav"}


def _bete(id, name, title, desc, size, hp, attacks, phases, light, **kw):
    """Un boss du Ciel : `bossKind` champion (la petite barre : le gardien reste l'Amiral), 2 500 points, un orbe de vie et
    un d'énergie à sa chute."""
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000,
              score=2500, drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}],
              light=light, radius=96, los=False, sounds=_sons(), **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": 70, "phases": phases}
    d["bossKind"] = "champion"
    return d


def _deux(nom1, nom2, texte, attaques, light1, light2):
    """Deux phases : les trois premières attaques (le coup de près, toujours le premier), puis toutes, plus vite, deux coups
    par enchaînement."""
    return [phase(nom1, 1.0, attaques[:3], lightColor=light1),
            phase(nom2, 0.5, attaques, 1.2, 0.85, texte, combo=2, lightColor=light2)]


# ------------------------------------------------------------------------------------------------------- les champions
def figure_proue():
    atk = [  # (the fall of spars among the first three: no ledge is safe from it)
        _atk("eperonnage", "Éperonnage", "lunge", 2, 200, 0.6, 0.3, 0.6, 1.8, *CLASSIC, lungeSpeed=400, lead=0.6,
             knockback=300, sound="sounds/story_stone.wav"),
        _atk("plongeon_de_proue", "Plongeon de proue", "leap", 2, 560, 0.6, 1.4, 0.6, 3.6, "telegraph_plongeon", "plongeon",
             minRange=70, projectileSpeed=280, lead=0.9, leapTime=0.7, knockback=280, sound="sounds/golem_slam.wav",
             **POUDRE),
        _atk("chute_de_vergues", "Chute de vergues", "skyfall", 2, 1800, 0.6, 0.6, 0.5, 4.2, "telegraph_vergues", "vergues",
             count=2, duration=0.9, radius=30, projectileSpeed=340, projectileRadius=10, burstInterval=0.4,
             knockback=300, sound="sounds/story_stone.wav"),
        _atk("echardes", "Échardes", "spread", 1, 440, 0.6, 0.25, 0.5, 2.4, "telegraph_echardes", "echardes",
             count=5, spread=50, projectileSpeed=360, lead=0.5, origin=[18, -40], knockback=140, **CLOU),
    ]
    return _bete("figure_proue", "La Figure de proue", "LA FIGURE DE PROUE, SIRÈNE DE L'AMIRAL",
                 "La sirène de bois sculptée sous le beaupré du vaisseau amiral, arrachée à sa proue quand il a sombré : elle "
                 "éperonne tout ce qui passe, crache ses échardes et fait tomber les vergues autour d'elle.", [40, 52], 50, atk,
                 _deux("Bois peint", "Bois fendu", "La Figure de proue se fend : les vergues pleuvent sur le pont !",
                       [a["id"] for a in atk], LAITON, FOLLET),
                 FOLLET, movement="guard", speed=44, chase=1.4, attack_range=200, preferred=60,
                 mult={"charge_shot": 1.2})


def voile_spectre():
    atk = [
        _atk("pique_de_voile", "Piqué de voile", "dive", 2, 700, 0.6, 0.2, 0.6, 2.6, *CLASSIC, lungeSpeed=560, count=1,
             radius=200, lead=0.8, knockback=300, sound="sounds/inhale.wav"),
        _atk("pluie_de_mitraille", "Pluie de mitraille", "rain", 1, 900, 0.6, 0.25, 0.5, 2.6, "telegraph_pluie", "pluie",
             projectileSpeed=320, gravity=900, count=6, spread=44, lead=0.7, rainHeight=110, knockback=140,
             warningEffect="shockwave_dust", **MITRAILLE),
        _atk("traine_de_tempete", "Traîne de tempête", "gust", 1, 480, 0.8, 2.2, 0.8, 5.0, "telegraph_traine", "traine",
             pull=170, duration=2.2, burstInterval=0.45, count=1, spread=10, projectileSpeed=300, origin=[20, -4],
             knockback=150, **RAFALE),
        _atk("feux_de_saint_elme", "Feux de Saint-Elme", "tracker", 1, 640, 0.7, 0.2, 0.6, 3.6, "telegraph_feux", "feux",
             projectileSpeed=300, duration=2.4, radius=12, height=40, knockback=200, **FOLLETS),
    ]
    return _bete("voile_spectre", "La Voile-Spectre", "LA VOILE-SPECTRE, GRAND-VOILE DES NOYÉS DU CIEL",
                 "La grand-voile du vaisseau amiral, restée gonflée d'un vent que plus rien ne souffle : elle fond sur toi, "
                 "sa traîne te pousse vers le vide et ses feux de Saint-Elme te suivent.", [48, 44], 46, atk,
                 _deux("Vent portant", "Vent de tempête", "La Voile-Spectre se gonfle : ses feux de Saint-Elme te traquent !",
                       [a["id"] for a in (atk[0], atk[1], atk[3], atk[2])], PALE, BLANC),  # les feux dès la phase 1
                 FOLLET, flying=True, movement="fly", reaction="chase", speed=62, chase=1.3, attack_range=280,
                 preferred=90, mult={"wave": 1.3})


def cabestan():
    atk = [
        _atk("coup_de_barre", "Coup de barre", "lunge", 2, 260, 0.6, 0.25, 0.7, 1.5, *CLASSIC, lungeSpeed=440, lead=0.6,
             knockback=300, sound="sounds/story_tock.wav"),
        # (its chain is swung high and comes down on a ledge as well as on the deck)
        _atk("chaine_balayee", "Chaîne balayée", "arc", 2, 1400, 0.7, 0.3, 0.6, 1.9, "telegraph_chaine", "chaine",
             count=2, spread=18, projectileSpeed=480, gravity=520, lead=0.8, origin=[0, -30], knockback=180, **RAME),
        _atk("tour_de_cabestan", "Tour de cabestan", "shell", 2, 1600, 0.75, 0.3, 0.5, 4.6, "telegraph_tour", "tour",
             lungeSpeed=440, bounces=1, duration=1.3, vulnerability=1.5, armor=0.35, knockback=320, weight=0.6,
             sound="sounds/story_stone.wav"),
        _atk("virer_au_cabestan", "Virer au cabestan", "vortex", 1, 640, 0.7, 0.2, 0.7, 6.0, "telegraph_virer", "virer",
             pull=130, duration=2.4, knockback=240, sound="sounds/story_chain.wav"),
    ]
    return _bete("cabestan", "Le Cabestan", "LE CABESTAN, TREUIL DU VAISSEAU AMIRAL",
                 "Le grand treuil du pont de l'amiral, qui a appris à marcher sur ses barres : il frappe, roule sur le pont "
                 "comme une meule, et sa chaîne vire et te ramène à lui.", [48, 40], 52, atk,
                 _deux("Chaîne tendue", "Chaîne folle", "Le Cabestan s'emballe : sa chaîne te tire vers lui !",
                       [a["id"] for a in atk], LAITON, FOLLET),
                 LAITON, movement="guard", speed=60, chase=1.5, attack_range=260, preferred=60,
                 mult={"charge_shot": 1.3})


def sainte_barbe():
    atk = [
        _atk("coup_de_refouloir", "Coup de refouloir", "lunge", 2, 180, 0.6, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=380,
             lead=0.6, knockback=300, sound="sounds/golem_slam.wav"),
        _atk("tonnelets_en_grappe", "Tonnelets en grappe", "arc", 2, 520, 0.65, 0.3, 0.5, 2.8, "telegraph_tonnelets",
             "tonnelets", projectile="tonnelet", projectileSpeed=320, gravity=620, count=3, spread=50, lead=0.6, fuse=1.2,
             explosionRadius=36, origin=[10, -50], projectileRadius=5, knockback=220, sound="sounds/boomerang_throw.wav",
             **POUDRE),
        _atk("mine_de_poudre", "Mine de poudre", "eruption", 2, 620, 0.7, 0.3, 0.5, 3.4, "telegraph_mine", "mine",
             projectile="boulet", projectileSpeed=300, gravity=300, count=5, spread=36, lead=0.7, projectileRadius=6,
             knockback=220, warningEffect="shockwave_dust", eruptionEffect="rock_shatter", hitEffect="rock_shatter",
             sound="sounds/bomb_explode.wav", **POUDRE),
        _atk("salve_de_pierriers", "Salve de pierriers", "missile", 2, 900, 0.65, 0.3, 0.6, 5.0, "telegraph_salve", "salve",
             count=3, burstInterval=0.6, stagger=0.3, duration=0.8, radius=30, knockback=240,
             sound="sounds/bomb_explode.wav"),
    ]
    return _bete("sainte_barbe", "La Sainte-Barbe", "LA SAINTE-BARBE, SOUTE À POUDRE DE LA FLOTTE",
                 "La soute à poudre du vaisseau amiral, levée sur ses tonneaux : son refouloir frappe, ses tonnelets comptent "
                 "avant de sauter, et le pont explose sous tes pieds.", [52, 48], 54, atk,
                 _deux("Poudre sèche", "Poudre vive", "La Sainte-Barbe prend feu : ses pierriers tirent en salve !",
                       [a["id"] for a in atk], LAITON, "#ff9a3a"),
                 LAITON, movement="guard", speed=32, chase=1.4, attack_range=200, preferred=70,
                 mult={"melee": 1.2})


# ----------------------------------------------------------------------------------------------- les seigneurs des lieux
def timonier():
    atk = [
        _atk("coup_de_barre_franche", "Coup de barre franche", "lunge", 2, 180, 0.55, 0.25, 0.6, 1.8, *CLASSIC,
             lungeSpeed=400, lead=0.7, knockback=260, sound="sounds/story_tock.wav"),
        _atk("cap_perdu", "Cap perdu", "blink", 2, 620, 0.7, 0.4, 1.0, 3.2, "telegraph_cap", "cap", minRange=100,
             radius=52, knockback=240, projectile="feu_follet", sound="sounds/wisp_teleport.wav"),
        _atk("roue_du_gouvernail", "Roue du gouvernail", "spiral", 1, 320, 0.7, 0.2, 0.5, 4.2, "telegraph_roue", "roue",
             projectileSpeed=300, arms=4, spread=14, burstInterval=0.22, duration=1.8, origin=[0, -30], knockback=130,
             **BOULET),
        _atk("rayons_de_la_roue", "Rayons de la roue", "orbit", 1, 110, 0.7, 3.0, 0.8, 4.5, "telegraph_rayons", "rayons",
             count=6, spread=130, radius=60, duration=3.0, knockback=160, **FOLLETS),
    ]
    return _bete("timonier", "Le Timonier", "LE TIMONIER, HOMME DE BARRE DE L'AMIRAL",
                 "Le fantôme de l'homme de barre, qui n'a jamais lâché sa roue : il perd le cap et reparaît dans ton dos, "
                 "et sa roue tourne en spirale de boulets.", [32, 56], 46, atk,
                 _deux("Cap tenu", "Cap perdu", "Le Timonier lâche la barre : les rayons de sa roue tournent autour de lui !",
                       [a["id"] for a in atk], PALE, BLANC),
                 FOLLET, movement="guard", speed=48, chase=1.5, attack_range=200, preferred=60,
                 mult={"charge_shot": 1.2})


def albatros():
    atk = [
        _atk("serres_de_suie", "Serres de suie", "dive", 2, 700, 0.6, 0.2, 0.6, 2.6, *CLASSIC, lungeSpeed=580, count=2,
             radius=200, lead=0.8, knockback=300, sound="sounds/bat_screech.wav"),
        _atk("plumes_de_suie", "Plumes de suie", "spread", 1, 440, 0.6, 0.25, 0.5, 2.2, "telegraph_plumes", "plumes",
             projectileSpeed=380, count=5, spread=44, lead=0.6, origin=[24, -6], knockback=130, **PLUME, **POISON),
        _atk("grele_de_suie", "Grêle de suie", "rain", 1, 900, 0.6, 0.25, 0.5, 3.0, "telegraph_grele", "grele",
             projectileSpeed=320, gravity=900, count=7, spread=46, lead=0.7, rainHeight=110, knockback=140,
             warningEffect="shockwave_dust", **SANS_G(PLUME)),
        _atk("tempete_d_ailes", "Tempête d'ailes", "gust", 1, 480, 0.8, 2.2, 0.8, 5.5, "telegraph_tempete", "tempete",
             pull=170, duration=2.2, burstInterval=0.45, count=1, spread=10, projectileSpeed=300, origin=[24, -6],
             knockback=150, **RAFALE),
    ]
    return _bete("albatros", "L'Albatros de suie", "L'ALBATROS DE SUIE, OISEAU DES NAUFRAGES",
                 "Le grand oiseau noir qui suit les épaves depuis qu'elles sont tombées dans le ciel : il pique serres en "
                 "avant, ses plumes de suie empoisonnent et ses ailes soulèvent la tempête.", [60, 32], 44, atk,
                 _deux("Vol plané", "Vol d'orage", "L'Albatros de suie bat des ailes : la tempête te pousse vers le vide !",
                       [a["id"] for a in atk], SUIE, PALE),
                 SUIE, flying=True, movement="fly", reaction="chase", speed=70, chase=1.4, attack_range=280,
                 preferred=90, mult={"wave": 1.3})


def noeud_coulant():
    atk = [
        _atk("coup_de_fouet", "Coup de fouet", "lunge", 2, 200, 0.55, 0.25, 0.6, 1.8, *CLASSIC, lungeSpeed=400, lead=0.6,
             knockback=280, sound="sounds/story_chain.wav"),
        _atk("cordage_balaye", "Cordage balayé", "sweep", 2, 640, 0.7, 0.4, 0.9, 2.8, "telegraph_cordage", "cordage",
             count=1, projectileSpeed=360, height=30, burstInterval=1.0, knockback=180, **GOUDRON, **POISON),
        _atk("noeud_serre", "Nœud serré", "vortex", 1, 640, 0.7, 0.2, 0.7, 6.0, "telegraph_noeud", "noeud",
             pull=130, duration=2.4, knockback=240, sound="sounds/story_chain.wav"),
        _atk("filet_de_haubans", "Filet de haubans", "cage", 1, 900, 0.8, 0.2, 0.7, 7.5, "telegraph_filet", "filet",
             duration=3.4, radius=110, height=120, knockback=200, projectileSpeed=260, burstInterval=0.45,
             **GOUDRON),
    ]
    return _bete("noeud_coulant", "Le Nœud-Coulant", "LE NŒUD-COULANT, GRÉEMENT DES PENDUS DU CIEL",
                 "Un nœud de haubans goudronnés qui a pris vie dans la mâture d'une épave : il fouette, te ramène à lui, et "
                 "son filet de cordages t'enferme avec lui.", [48, 44], 50, atk,
                 _deux("Cordage lâche", "Cordage tendu", "Le Nœud-Coulant se resserre : son filet t'enferme !",
                       [a["id"] for a in (atk[0], atk[1], atk[2], atk[3])], LAITON, FOLLET),
                 FOLLET, movement="guard", speed=42, chase=1.5, attack_range=200, preferred=60,
                 mult={"impulse": 1.2})


def lanterne_mere():
    atk = [
        _atk("coup_de_fanal", "Coup de fanal", "lunge", 2, 180, 0.6, 0.25, 0.7, 1.8, *CLASSIC, lungeSpeed=380, lead=0.6,
             knockback=280, sound="sounds/shield_block.wav"),
        _atk("essaim_de_follets", "Essaim de follets", "tracker", 1, 640, 0.7, 0.2, 0.6, 3.6, "telegraph_essaim", "essaim",
             projectileSpeed=300, duration=2.4, radius=12, height=40, knockback=200, **FOLLETS),
        # (its glass among the first three: it bursts as far as a ledge across the deck)
        _atk("eclats_de_verre", "Éclats de verre", "spread", 1, 1200, 0.6, 0.25, 0.5, 2.4, "telegraph_eclats", "eclats",
             projectileSpeed=420, count=5, spread=56, lead=0.5, origin=[0, -44], knockback=140, **FANAL),
        _atk("trait_de_fanal", "Trait de fanal", "laser", 2, 420, 0.8, 1.2, 0.7, 4.2, "telegraph_trait", "trait",
             laserLength=380, sweepDegrees=60, beamWidth=14, color=PALE, origin=[0, -44], sound="sounds/supernova.wav"),
        _atk("couronne_de_follets", "Couronne de follets", "orbit", 1, 110, 0.7, 3.0, 0.8, 4.5, "telegraph_couronne",
             "couronne", count=6, spread=130, radius=62, duration=3.0, knockback=160, **FOLLETS),
    ]
    return _bete("lanterne_mere", "La Lanterne-Mère", "LA LANTERNE-MÈRE, FANAL DE POUPE",
                 "Le grand fanal de poupe du vaisseau amiral, qui brûle encore d'un feu follet : son trait de lumière "
                 "balaie le pont, ses follets te suivent et son verre éclate en tous sens.", [40, 56], 48, atk,
                 _deux("Feu veilleur", "Feu d'alarme", "La Lanterne-Mère s'embrase : sa couronne de follets tourne !",
                       [a["id"] for a in atk], PALE, BLANC),
                 FOLLET, movement="guard", speed=36, chase=1.4, attack_range=200, preferred=70,
                 mult={"charge_shot": 1.2})


def brise_mats():
    atk = [
        # (his reach is a whole mast: from 320 px he throws himself at a player who runs, he does not wait for one to come)
        _atk("coup_de_mat", "Coup de mât", "lunge", 2, 320, 0.6, 0.3, 0.7, 1.8, *CLASSIC, lungeSpeed=480, lead=0.8,
             knockback=320, sound="sounds/golem_slam.wav"),
        _atk("onde_de_pont", "Onde de pont", "ring", 1, 900, 0.6, 0.2, 0.5, 2.6, "telegraph_onde", "onde",
             projectileSpeed=340, radius=420, spread=44, knockback=220, sound="sounds/story_stone.wav", **POUDRE),
        _atk("mats_qui_tombent", "Mâts qui tombent", "skyfall", 2, 1800, 0.6, 0.6, 0.5, 3.4, "telegraph_mats", "mats",
             count=2, duration=0.9, radius=30, projectileSpeed=340, projectileRadius=10, burstInterval=0.4,
             knockback=300, sound="sounds/story_stone.wav"),
        _atk("ruee_de_tempete", "Ruée de tempête", "charge", 2, 440, 0.7, 0.8, 0.8, 3.0, "telegraph_ruee", "ruee",
             minRange=80, lungeSpeed=360, knockback=300, sound="sounds/inhale.wav"),
        _atk("grele_de_clous", "Grêle de clous", "rain", 1, 900, 0.6, 0.25, 0.5, 3.2, "telegraph_grele", "grele",
             projectileSpeed=320, gravity=900, count=7, spread=46, lead=0.7, rainHeight=110, knockback=140,
             warningEffect="shockwave_dust", **SANS_G(CLOU)),
    ]
    return _bete("brise_mats", "Le Brise-Mâts", "LE BRISE-MÂTS, GÉANT DE LA TEMPÊTE",
                 "Le géant de la tempête qui a brisé la flotte et l'a jetée dans le ciel : il frappe d'un tronçon de mât, "
                 "charge comme un grain, et les mâts tombent du ciel sur son passage.", [52, 60], 56, atk,
                 _deux("Grain", "Tempête", "Le Brise-Mâts hurle : les mâts tombent, les clous pleuvent !",
                       [a["id"] for a in atk], SUIE, BLANC),
                 SUIE, movement="guard", speed=70, chase=1.6, attack_range=320, preferred=60,
                 mult={"impulse": 1.2})


def tous():
    """Les neuf, dans l'ordre : les quatre champions, puis les cinq seigneurs."""
    return [figure_proue(), voile_spectre(), cabestan(), sainte_barbe(), timonier(), albatros(), noeud_coulant(),
            lanterne_mere(), brise_mats()]
