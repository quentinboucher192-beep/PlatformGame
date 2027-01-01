"""Les Galeries de poussière à dix boss (1er janvier) : le Tisseur de poussière, leur gardien, et neuf autres, comme aux
Sables creux : quatre champions (type de salle « champion », variantes 1 à 4) et cinq seigneurs des lieux (type
« seigneur », variantes 1 à 5), chacun dans l'arène de sa salle (tools/levelgen/outremonde_galeries.py, BOSS ;
tools/levelgen/outremonde_salles.py, CHAMPION, CHAMPIONS et SEIGNEURS, entrée « galeries »). Écrits dans data/enemies par
tools/contentgen/outremonde.py (région « galeries »), puis durcis comme tous les boss de L'Outremonde
(outremonde_boss_durs.durcir : +1 cœur par coup, le poison de la poussière sur les coups de près, le ralentissement de la
toile sur le tir le plus fort, plus de PV, plus vite au contact).

Le joueur les voulait bien plus durs : chacun vient au corps à corps (une attaque de près au moins dans chaque phase, et
la poursuite), tire vite (de 320 à 420 px/s, la limite de ce qui se lit : outremonde_durcir.SHOT_MAX) et porte en plus ses
propres effets néfastes, choisis par sa nature (la suie empoisonne, la toile ralentit, la lueur froide paralyse, la
poussière ardente des lampes brûle). Tous leurs types d'attaque sont déjà dans le moteur : aucune règle de simulation ne
change. Leurs tirs sont ceux des planches de tirs déjà livrées (flocon, fil, ecaille, lueur des Galeries ; venin, fil_noir,
gravier_tuf d'autres régions) : aucune nouvelle planche de tirs.

Les champions :
  mante_cendre    La Mante de cendre : une mante religieuse faite de cendre tassée ; ses faux fauchent de près et au bout
                  d'une ruée, elle se défait dans le noir et se refait derrière Nova, lance des volées de cendre.
  grande_phalene  La Grande Phalène : la mère des phalènes, attirée par toute lumière ; elle pique deux fois, fait tourner
                  sa couronne d'écailles et lâche un nuage de poudre qui colle.
  scutigere       La Scutigère : un mille-pattes aux pattes immenses ; elle court sur Nova, mord (poison), crache son
                  venin en gerbe et balaie la salle de ses pattes.
  veuve_suie      La Veuve de suie : une araignée noire pendue à la voûte ; elle tend sa toile autour de Nova, descend
                  d'un coup sur elle, fait pleuvoir la suie et croise ses fils.

Les seigneurs des lieux :
  cloporte_roi    Le Cloporte-Roi : un cloporte de cendre grand comme une charrette ; il se roule en boule et rebondit
                  d'un mur à l'autre, fait crouler la voûte et frappe de sa carapace.
  lampyre_mere    La Lampyre-Mère : la reine des vers luisants ; son rayon de lueur froide balaie et paralyse, ses
                  grains de lueur partent en gerbe, elle se dédouble et appelle ses leurrettes.
  bombyx          Le Bombyx : le ver à soie des galeries, énorme ; il crache ses fils en spirale, balaie la salle d'un fil
                  tendu, s'enferme avec Nova dans un cocon et sa mue part en anneau.
  taupe_ombre     La Taupe d'ombre : elle creuse sous la poussière et ressort sous Nova, fait jaillir la poussière du sol,
                  bondit griffes devant et lance le gravier de ses galeries.
  mangelampe      Le Mangelampe : ce qui a éteint les lampes des galeries ; sa gueule aspire Nova vers elle, il se rue,
                  crache des ombres qui empoisonnent et son cri de nuit paralyse.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy, phase  # noqa: E402

LUEUR, LUEUR_PALE, LUEUR_NOIRE = "#c8d0ff", "#eef0ff", "#5a5c8c"
POUSSIERE, SOIE, SUIE, BRAISE_FROIDE = "#e6dccb", "#f6f2ea", "#433e4c", "#ffcf8a"

FLOCON = dict(projectile="flocon", gravity=0, projectileRadius=5, hitEffect="slam_dust", sound="sounds/story_puff.wav")
FIL = dict(projectile="fil", gravity=0, projectileRadius=4, hitEffect="slam_dust", sound="sounds/story_thread.wav")
ECAILLE = dict(projectile="ecaille", gravity=0, projectileRadius=4, hitEffect="slam_dust", sound="sounds/story_wings.wav")
GRAIN = dict(projectile="lueur", gravity=0, projectileRadius=4, hitEffect="hit_spark", sound="sounds/story_glow.wav")
VENIN = dict(projectile="venin", gravity=0, projectileRadius=4, hitEffect="spores", sound="sounds/poison_hit.wav")
OMBRE = dict(projectile="fil_noir", gravity=0, projectileRadius=4, hitEffect="slam_dust", sound="sounds/shadow_step.wav")
GRAVIER = dict(projectile="gravier_tuf", projectileRadius=5, hitEffect="burrow_dirt", sound="sounds/slime_split.wav")
SLOW = dict(slow=0.5, slowDuration=1.8)

# (id, variante) des champions (type « champion », 1 à 4) et des seigneurs (type « seigneur », 1 à 5) : l'ordre des tables
# de tools/levelgen/outremonde_salles.py (CHAMPION, CHAMPIONS, SEIGNEURS, entrée « galeries »).
CHAMPIONS = ["mante_cendre", "grande_phalene", "scutigere", "veuve_suie"]
SEIGNEURS = ["cloporte_roi", "lampyre_mere", "bombyx", "taupe_ombre", "mangelampe"]


def _sons():
    return {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/boss_roar.wav", "alert": "sounds/boss_roar.wav"}


def _bete(id, name, title, desc, size, hp, attacks, phases, light, *, enrage=60, **kw):
    """Un boss des Galeries : `bossKind` champion (la petite barre : le gardien reste le Tisseur), 2 500 points, un orbe de
    vie et un d'énergie à sa chute."""
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000,
              score=2500, drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}],
              light=light, radius=90, los=False, sounds=_sons(), **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": enrage, "phases": phases}
    d["bossKind"] = "champion"
    return d


# ====================================================================== les champions
def mante_cendre():
    return _bete(
        "mante_cendre", "La Mante de cendre", "LA MANTE DE CENDRE, FAUCHEUSE DES GALERIES",
        "Une mante religieuse de cendre tassée, plus haute qu'une porte : ses faux fauchent tout ce qui passe, et elle se "
        "défait dans le noir pour se refaire derrière toi.", [40, 56], 48,
        [_atk("coup_de_faux", "Coup de faux", "melee", 2, 64, 0.5, 0.25, 0.5, 1.2, *CLASSIC, knockback=280, poison=5.0,
              sound="sounds/slash.wav"),
         _atk("fauchee", "Fauchée", "lunge", 2, 220, 0.55, 0.3, 0.5, 1.8, "telegraph_faux", "faux", lungeSpeed=540,
              lead=0.6, knockback=300, sound="sounds/slash.wav"),
         _atk("volee_de_cendre", "Volée de cendre", "spread", 1, 480, 0.5, 0.25, 0.45, 1.8, "telegraph_cendre", "cendre",
              minRange=0, projectileSpeed=400, count=5, spread=44, lead=0.6, origin=[14, -40], knockback=150, **FLOCON),
         _atk("pas_de_cendre", "Pas de cendre", "blink", 2, 600, 0.6, 0.3, 0.6, 3.2, "telegraph_ombre", "ombre",
              radius=50, knockback=260, sound="sounds/shadow_step.wav"),
         _atk("pluie_de_cendre", "Pluie de cendre", "rain", 1, 700, 0.6, 0.3, 0.5, 3.0, "telegraph_cendre", "cendre",
              count=7, spread=44, stagger=0.1, lead=0.7, rainHeight=110, projectileSpeed=340,
              knockback=130, warningEffect="shockwave_dust", **{**FLOCON, "gravity": 900}, **SLOW)],
        [phase("Faux levées", 1.0, ["coup_de_faux", "fauchee", "volee_de_cendre", "pluie_de_cendre"], lightColor=POUSSIERE),
         phase("Cendre vive", 0.5, ["coup_de_faux", "fauchee", "volee_de_cendre", "pas_de_cendre", "pluie_de_cendre"],
               1.2, 0.85, "La Mante de cendre se défait dans le noir : retourne-toi !", combo=2, lightColor=LUEUR)],
        POUSSIERE, movement="guard", reaction="chase", speed=58, chase=1.7, attack_range=260, preferred=50,
        mult={"charge_shot": 1.2})


def grande_phalene():
    return _bete(
        "grande_phalene", "La Grande Phalène", "LA GRANDE PHALÈNE, MÈRE DES PHALÈNES",
        "La plus grande phalène des galeries, ses ailes poudrées larges comme une salle : toute lumière l'attire, et la "
        "tienne plus que toute autre.", [64, 40], 44,
        [_atk("coup_d_aile", "Coup d'aile", "melee", 2, 70, 0.45, 0.25, 0.5, 1.3, *CLASSIC, knockback=260,
              sound="sounds/story_wings.wav"),
         _atk("double_pique", "Double piqué", "dive", 2, 480, 0.55, 0.2, 0.4, 2.0, "telegraph_pique", "pique",
              lungeSpeed=560, count=2, radius=72, lead=0.5, burstInterval=0.5, knockback=240,
              sound="sounds/story_wings.wav"),
         _atk("ecailles_volantes", "Écailles volantes", "spread", 1, 480, 0.5, 0.25, 0.45, 1.7, "telegraph_poudre",
              "poudre", minRange=0, projectileSpeed=410, count=5, spread=40, lead=0.5, origin=[0, 10], knockback=150,
              **ECAILLE),
         _atk("nuage_de_poudre", "Nuage de poudre", "cloud_shot", 1, 520, 0.6, 0.25, 0.5, 3.0, "telegraph_poudre",
              "poudre", projectile="flocon", projectileSpeed=320, gravity=420, count=1, spread=0, lead=0.7, radius=44,
              duration=3.0, look="ash", projectileRadius=7, origin=[0, 10], knockback=140, hitEffect="slam_dust",
              sound="sounds/story_puff.wav", **SLOW),
         _atk("couronne_d_ecailles", "Couronne d'écailles", "orbit", 1, 120, 0.6, 3.0, 0.6, 4.0, "telegraph_poudre",
              "poudre", projectile="ecaille", count=6, spread=130, radius=80, duration=3.0, projectileRadius=5,
              knockback=160, sound="sounds/story_wings.wav")],
        [phase("Vol poudré", 1.0, ["coup_d_aile", "double_pique", "ecailles_volantes", "nuage_de_poudre"], lightColor=BRAISE_FROIDE),
         phase("Vers la lumière", 0.5, ["coup_d_aile", "double_pique", "ecailles_volantes", "nuage_de_poudre",
                                        "couronne_d_ecailles"], 1.2, 0.85,
               "La Grande Phalène a vu ta lumière : elle ne la quitte plus !", combo=2, lightColor=LUEUR_PALE)],
        BRAISE_FROIDE, flying=True, movement="fly", reaction="chase", speed=66, chase=1.7, attack_range=320,
        preferred=70, mult={"wave": 1.3})


def scutigere():
    return _bete(
        "scutigere", "La Scutigère", "LA SCUTIGÈRE, CENT PATTES DU NOIR",
        "Un mille-pattes aux pattes longues comme des lances : elle court plus vite que toi, mord d'un venin qui brûle "
        "les veines, et ses pattes balaient toute la salle.", [64, 28], 46,
        [_atk("morsure_venimeuse", "Morsure venimeuse", "melee", 2, 56, 0.45, 0.2, 0.5, 1.3, *CLASSIC, knockback=240,
              poison=5.0, sound="sounds/slash.wav"),
         _atk("ruee_des_pattes", "Ruée des pattes", "charge", 2, 480, 0.6, 0.7, 0.8, 2.6, "telegraph_ruee", "ruee",
              minRange=80, lungeSpeed=420, knockback=260, sound="sounds/dash.wav"),
         _atk("gerbe_de_venin", "Gerbe de venin", "spread", 1, 460, 0.5, 0.25, 0.45, 1.8, "telegraph_venin", "venin",
              minRange=0, projectileSpeed=410, count=5, spread=44, lead=0.6, origin=[28, -10], knockback=140,
              poison=4.0, **VENIN),
         _atk("balayage_des_pattes", "Balayage des pattes", "sweep", 2, 560, 0.65, 0.4, 1.0, 3.2, "telegraph_fouet",
              "fouet", count=1, projectileSpeed=380, height=24, knockback=220, weight=2.0, **FIL, **SLOW),
         _atk("pluie_de_venin", "Pluie de venin", "rain", 1, 700, 0.6, 0.3, 0.5, 2.6, "telegraph_venin", "venin",
              count=6, spread=44, stagger=0.1, lead=0.7, rainHeight=110, projectileSpeed=340, knockback=130,
              warningEffect="shockwave_dust", poison=3.0, **{**VENIN, "gravity": 900}),
         _atk("bond_de_scutigere", "Bond de scutigère", "leap", 2, 520, 0.55, 1.2, 0.6, 3.6, "telegraph_ruee", "ruee",
              minRange=70, projectileSpeed=260, lead=0.9, leapTime=0.6, knockback=260, sound="sounds/dash.wav")],
        [phase("Pattes froides", 1.0, ["morsure_venimeuse", "ruee_des_pattes", "gerbe_de_venin", "balayage_des_pattes",
                                       "pluie_de_venin"],
               lightColor=LUEUR),
         phase("Cent pattes", 0.5, ["morsure_venimeuse", "ruee_des_pattes", "gerbe_de_venin", "balayage_des_pattes",
                                    "pluie_de_venin", "bond_de_scutigere"], 1.2, 0.85, "La Scutigère s'emballe : ses pattes sont partout !",
               combo=2, lightColor=LUEUR_PALE)],
        LUEUR, movement="guard", reaction="chase", speed=66, chase=1.7, attack_range=220, preferred=50,
        mult={"charge_shot": 1.3})


def veuve_suie():
    return _bete(
        "veuve_suie", "La Veuve de suie", "LA VEUVE DE SUIE, REINE DES TOILES",
        "Une araignée noire comme la suie, pendue à la voûte par un seul fil : sa toile se referme autour de toi, et "
        "elle descend d'un coup planter ses crochets.", [52, 44], 46,
        [_atk("crochets", "Crochets", "melee", 2, 62, 0.45, 0.25, 0.5, 1.3, *CLASSIC, knockback=260, poison=5.0,
              sound="sounds/slash.wav"),
         _atk("descente_du_fil", "Descente du fil", "dive", 2, 520, 0.55, 0.2, 0.4, 2.0, "telegraph_descente",
              "descente", lungeSpeed=560, count=1, radius=200, lead=0.8, knockback=280, sound="sounds/story_thread.wav"),
         _atk("fils_croises", "Fils croisés", "spread", 1, 480, 0.5, 0.25, 0.45, 1.8, "telegraph_toile", "toile",
              minRange=0, projectileSpeed=400, count=4, spread=36, bursts=2, burstInterval=0.35, lead=0.5,
              origin=[0, 14], knockback=140, **FIL),
         _atk("pluie_de_suie", "Pluie de suie", "rain", 1, 700, 0.6, 0.3, 0.5, 2.8, "telegraph_toile", "toile",
              count=7, spread=46, stagger=0.1, lead=0.7, rainHeight=110, projectileSpeed=340, knockback=130,
              warningEffect="shockwave_dust", poison=4.0, **{**OMBRE, "gravity": 900}),
         _atk("toile_de_suie", "Toile de suie", "cage", 1, 240, 0.7, 1.6, 0.6, 5.0, "telegraph_toile", "toile",
              radius=80, height=70, duration=1.6, count=4, burstInterval=0.35, projectileSpeed=140, knockback=140,
              **FIL, **SLOW)],
        [phase("Fil tendu", 1.0, ["crochets", "descente_du_fil", "fils_croises", "pluie_de_suie"], lightColor=LUEUR_NOIRE),
         phase("Toile noire", 0.5, ["crochets", "descente_du_fil", "fils_croises", "pluie_de_suie", "toile_de_suie"],
               1.2, 0.85, "La Veuve de suie referme sa toile : ne reste pas dedans !", combo=2, lightColor=LUEUR)],
        LUEUR_NOIRE, flying=True, movement="fly", reaction="chase", speed=64, chase=1.7, attack_range=320,
        preferred=60, mult={"wave": 1.2})


# ====================================================================== les seigneurs des lieux
def cloporte_roi():
    return _bete(
        "cloporte_roi", "Le Cloporte-Roi", "LE CLOPORTE-ROI, CARAPACE DES GALERIES",
        "Un cloporte de cendre grand comme une charrette : roulé en boule, il rebondit d'un mur à l'autre, et toute la "
        "voûte tremble quand il retombe.", [60, 36], 52,
        [_atk("coup_de_carapace", "Coup de carapace", "melee", 2, 66, 0.5, 0.25, 0.45, 1.0, *CLASSIC, knockback=300,
              stun=0.5, sound="sounds/golem_slam.wav"),
         _atk("grande_boule", "Grande boule", "shell", 2, 560, 0.5, 0.3, 0.35, 1.7, "telegraph_boule", "boule",
              lungeSpeed=560, bounces=1, duration=0.8, vulnerability=1.0, armor=0.35, knockback=260, stun=0.4,
              sound="sounds/dash.wav"),
         _atk("eclats_de_carapace", "Éclats de carapace", "spread", 1, 460, 0.5, 0.25, 0.4, 1.4, "telegraph_seisme",
              "seisme", minRange=0, projectileSpeed=390, count=5, spread=50, lead=0.6, origin=[10, -26],
              knockback=150, **ECAILLE),
         _atk("voute_qui_croule", "Voûte qui croule", "rain", 1, 800, 0.6, 0.3, 0.45, 2.3, "telegraph_seisme", "seisme",
              count=7, spread=46, stagger=0.1, lead=0.7, rainHeight=110, projectileSpeed=300, knockback=150,
              warningEffect="shockwave_dust", **{**GRAVIER, "gravity": 900}),
         _atk("eboulement", "Éboulement", "quake", 2, 1400, 0.8, 0.2, 0.6, 7.0, "telegraph_seisme", "seisme",
              duration=2.6, burstInterval=0.7, projectile="gravier_tuf", count=3, spread=150, radius=20, height=40,
              stagger=0.6, arms=2, projectileRadius=9, gravity=900, projectileSpeed=0, knockback=240)],
        [phase("Carapace grise", 1.0, ["coup_de_carapace", "grande_boule", "eclats_de_carapace", "voute_qui_croule"],
               lightColor=POUSSIERE),
         phase("Roi roulant", 0.5, ["coup_de_carapace", "grande_boule", "eclats_de_carapace", "voute_qui_croule",
                                    "eboulement"], 1.15, 0.85, "Le Cloporte-Roi se roule : toute la voûte croule !",
               combo=2, lightColor=LUEUR)],
        POUSSIERE, movement="guard", reaction="chase", speed=50, chase=1.7, attack_range=300, preferred=60,
        mult={"ground_pound": 1.4, "melee": 0.8})


def lampyre_mere():
    return _bete(
        "lampyre_mere", "La Lampyre-Mère", "LA LAMPYRE-MÈRE, DERNIÈRE LUMIÈRE DES GALERIES",
        "La reine des vers luisants, qui garde pour elle la dernière lumière des galeries : son rayon froid te cloue sur "
        "place, et ses filles brillent partout où elle n'est pas.", [48, 40], 44,
        [_atk("effleurement_froid", "Effleurement froid", "lunge", 2, 200, 0.45, 0.3, 0.5, 1.4, *CLASSIC,
              lungeSpeed=480, lead=0.6, knockback=240, stun=0.4, sound="sounds/story_glow.wav"),
         _atk("rayon_de_lueur", "Rayon de lueur", "laser", 2, 420, 0.7, 1.0, 0.6, 3.6, "telegraph_rayon", "rayon",
              laserLength=380, sweepDegrees=60, beamTexture="frost", beamWidth=12, color=LUEUR, origin=[0, 12],
              stun=0.5, sound="sounds/laser_fire.wav"),
         _atk("grains_de_lueur", "Grains de lueur", "spread", 1, 480, 0.5, 0.25, 0.45, 1.7, "telegraph_lueur", "lueur",
              minRange=0, projectileSpeed=410, count=5, spread=40, lead=0.5, origin=[0, 12], knockback=140, **GRAIN),
         _atk("pluie_de_lueurs", "Pluie de lueurs", "rain", 1, 700, 0.6, 0.3, 0.5, 2.8, "telegraph_lueur", "lueur",
              count=6, spread=44, stagger=0.1, lead=0.7, rainHeight=110, projectileSpeed=340, knockback=130,
              warningEffect="shockwave_dust", stun=0.4, **{**GRAIN, "gravity": 900}),
         _atk("filles_de_lueur", "Filles de lueur", "mirror", 0, 800, 0.8, 0.4, 0.6, 11.0, "telegraph_appel", "appel",
              duration=7.0, sound="sounds/mirror_split.wav"),
         _atk("appel_des_leurrettes", "Appel des leurrettes", "summon", 0, 900, 0.8, 0.4, 0.8, 12.0, "telegraph_appel",
              "appel", summonId="leurrette", summonCount=2, maxSummoned=3, sound="sounds/summon.wav")],
        [phase("Lueur froide", 1.0, ["effleurement_froid", "rayon_de_lueur", "grains_de_lueur", "pluie_de_lueurs"],
               lightColor=LUEUR_PALE),
         phase("Mille lueurs", 0.5, ["effleurement_froid", "rayon_de_lueur", "grains_de_lueur", "pluie_de_lueurs",
                                     "filles_de_lueur", "appel_des_leurrettes"], 1.2, 0.85,
               "La Lampyre-Mère se dédouble : une seule est vraie !", combo=2, summon=True, lightColor=LUEUR)],
        LUEUR_PALE, flying=True, movement="fly", reaction="chase", speed=62, chase=1.7, attack_range=320,
        preferred=70, mult={"wave": 1.2})


def bombyx():
    return _bete(
        "bombyx", "Le Bombyx", "LE BOMBYX, VER À SOIE DES GALERIES",
        "Le ver à soie des galeries, gros comme un tonneau : toute la soie des poutres sort de lui. Il crache ses fils "
        "en spirale et t'enferme dans son cocon.", [60, 36], 54,
        [_atk("morsure_de_soie", "Morsure de soie", "melee", 2, 62, 0.5, 0.25, 0.5, 1.3, *CLASSIC, knockback=260,
              slow=0.5, slowDuration=1.8, sound="sounds/slash.wav"),
         _atk("ruee_du_ver", "Ruée du ver", "lunge", 2, 220, 0.55, 0.35, 0.5, 1.8, *CLASSIC, lungeSpeed=460, lead=0.6,
              knockback=280, sound="sounds/dash.wav"),
         _atk("spirale_de_soie", "Spirale de soie", "spiral", 1, 420, 0.6, 1.6, 0.6, 3.6, "telegraph_soie", "soie",
              projectileSpeed=320, arms=3, spread=17, burstInterval=0.16, duration=1.6, knockback=150, **FIL),
         _atk("fil_balaye", "Fil balayé", "sweep", 2, 600, 0.6, 0.4, 0.9, 2.8, "telegraph_soie", "soie", count=1,
              projectileSpeed=380, height=30, burstInterval=1.0, knockback=180, **FIL),
         _atk("grande_mue", "Grande mue", "ring", 1, 900, 0.7, 0.2, 0.6, 4.0, "telegraph_cocon", "cocon",
              projectileSpeed=320, radius=700, spread=40, knockback=200, stun=0.5, **FLOCON),
         _atk("cocon", "Cocon", "cage", 1, 240, 0.7, 1.8, 0.6, 5.5, "telegraph_cocon", "cocon", radius=84, height=72,
              duration=1.8, count=4, burstInterval=0.35, projectileSpeed=150, knockback=140, **FIL, **SLOW)],
        [phase("Soie blanche", 1.0, ["morsure_de_soie", "ruee_du_ver", "spirale_de_soie", "fil_balaye", "grande_mue"],
               lightColor=SOIE),
         phase("Cocon noir", 0.5, ["morsure_de_soie", "ruee_du_ver", "spirale_de_soie", "fil_balaye", "grande_mue",
                                   "cocon"], 1.2, 0.85, "Le Bombyx file son cocon : sors avant qu'il se ferme !", combo=2,
               lightColor=LUEUR)],
        SOIE, movement="guard", reaction="chase", speed=46, chase=1.7, attack_range=260, preferred=60,
        mult={"charge_shot": 1.2})


def taupe_ombre():
    return _bete(
        "taupe_ombre", "La Taupe d'ombre", "LA TAUPE D'OMBRE, CREUSEUSE DES GALERIES",
        "Elle a creusé la moitié des galeries à la force de ses griffes : elle plonge sous la poussière et ressort sous "
        "tes pieds, et le sol jaillit partout où elle passe.", [52, 36], 50,
        [_atk("griffes_d_ombre", "Griffes d'ombre", "melee", 2, 62, 0.45, 0.25, 0.5, 1.2, *CLASSIC, knockback=260,
              poison=5.0, sound="sounds/slash.wav"),
         _atk("sortie_sous_toi", "Sortie sous toi", "blink", 2, 700, 0.6, 0.3, 0.6, 3.0, "telegraph_terre", "terre",
              radius=52, knockback=280, sound="sounds/story_stone.wav"),
         _atk("jaillissement", "Jaillissement", "eruption", 1, 620, 0.6, 0.3, 0.5, 2.6, "telegraph_terre", "terre",
              projectileSpeed=360, count=5, spread=36, lead=0.7, knockback=200,
              warningEffect="shockwave_dust", eruptionEffect="burrow_dirt", **{**GRAVIER, "gravity": 900}),
         _atk("gravier_lance", "Gravier lancé", "spread", 1, 460, 0.5, 0.25, 0.45, 1.8, "telegraph_bond", "bond",
              minRange=0, projectileSpeed=400, count=4, spread=36, lead=0.6, origin=[20, -10], knockback=140,
              **{**GRAVIER, "gravity": 0}),
         _atk("bond_griffu", "Bond griffu", "leap", 2, 560, 0.55, 1.2, 0.6, 3.4, "telegraph_bond", "bond", minRange=70,
              projectileSpeed=260, lead=0.9, leapTime=0.6, knockback=280, sound="sounds/golem_slam.wav")],
        [phase("Sous la poussière", 1.0, ["griffes_d_ombre", "jaillissement", "gravier_lance", "bond_griffu"],
               lightColor=LUEUR_NOIRE),
         phase("Galeries vives", 0.5, ["griffes_d_ombre", "sortie_sous_toi", "jaillissement", "gravier_lance",
                                       "bond_griffu"], 1.2, 0.85, "La Taupe d'ombre plonge : le sol n'est plus sûr !",
               combo=2, lightColor=LUEUR)],
        LUEUR_NOIRE, movement="guard", reaction="chase", speed=58, chase=1.7, attack_range=300, preferred=50,
        mult={"ground_pound": 1.3})


def mangelampe():
    return _bete(
        "mangelampe", "Le Mangelampe", "LE MANGELAMPE, CELUI QUI A ÉTEINT LES GALERIES",
        "Ce qui a mangé les lampes des galeries, une à une : une gueule d'ombre sur quatre pattes de suie. Elle aspire "
        "toute lumière, la tienne aussi, et crache une ombre qui ronge.", [56, 44], 54,
        [_atk("happe_lumiere", "Happe-lumière", "melee", 2, 68, 0.5, 0.25, 0.5, 1.2, *CLASSIC, knockback=280,
              poison=5.0, sound="sounds/slash.wav"),
         _atk("ruee_d_ombre", "Ruée d'ombre", "lunge", 2, 220, 0.55, 0.35, 0.5, 1.8, *CLASSIC, lungeSpeed=500, lead=0.6,
              knockback=280, sound="sounds/shadow_step.wav"),
         _atk("grande_aspiration", "Grande aspiration", "vortex", 1, 640, 0.7, 0.2, 0.7, 5.0, "telegraph_gueule",
              "gueule", pull=140, duration=2.2, knockback=240, sound="sounds/story_steam.wav"),
         _atk("crachat_d_ombre", "Crachat d'ombre", "spread", 1, 480, 0.5, 0.25, 0.45, 1.7, "telegraph_ombre", "ombre",
              minRange=0, projectileSpeed=410, count=5, spread=40, lead=0.6, origin=[24, -20], knockback=140,
              poison=4.0, **OMBRE),
         _atk("ombres_qui_tombent", "Ombres qui tombent", "rain", 1, 700, 0.6, 0.3, 0.5, 2.8, "telegraph_ombre",
              "ombre", count=7, spread=46, stagger=0.1, lead=0.7, rainHeight=110, projectileSpeed=340, knockback=130,
              warningEffect="shockwave_dust", **{**OMBRE, "gravity": 900}, **SLOW),
         _atk("cri_de_nuit", "Cri de nuit", "ring", 1, 900, 0.7, 0.2, 0.6, 4.2, "telegraph_gueule", "gueule",
              projectileSpeed=320, radius=700, spread=40, knockback=200, stun=0.6, **OMBRE)],
        [phase("Faim d'ombre", 1.0, ["happe_lumiere", "ruee_d_ombre", "crachat_d_ombre", "ombres_qui_tombent",
                                     "grande_aspiration"], lightColor=LUEUR_NOIRE),
         phase("Nuit noire", 0.5, ["happe_lumiere", "ruee_d_ombre", "crachat_d_ombre", "ombres_qui_tombent",
                                   "grande_aspiration", "cri_de_nuit"], 1.2, 0.85,
               "Le Mangelampe a faim de ta lumière : il aspire tout !", combo=2, lightColor=SUIE)],
        LUEUR_NOIRE, movement="guard", reaction="chase", speed=54, chase=1.7, attack_range=300, preferred=50,
        mult={"charge_shot": 1.2})


def tous():
    """Les neuf, dans l'ordre : les quatre champions, puis les cinq seigneurs."""
    return [mante_cendre(), grande_phalene(), scutigere(), veuve_suie(), cloporte_roi(), lampyre_mere(), bombyx(),
            taupe_ombre(), mangelampe()]


# Les rangées de chaque planche (tools/assetgen/characters/outremonde_<id>.py) : CLASSIC (telegraph, attack) et celles-ci
# (telegraph_<x>, <x>), en plus de idle, walk, recover, roar, hurt, death.
RANGEES = {
    "mante_cendre": ["faux", "cendre", "ombre"], "grande_phalene": ["pique", "poudre"],
    "scutigere": ["ruee", "venin", "fouet"], "veuve_suie": ["descente", "toile"],
    "cloporte_roi": ["boule", "seisme"], "lampyre_mere": ["rayon", "lueur", "appel"], "bombyx": ["soie", "cocon"],
    "taupe_ombre": ["terre", "bond"], "mangelampe": ["gueule", "ombre"],
}


if __name__ == "__main__":  # the self-check: every animation an attack names is a row of its sheet
    for d in tous():
        rows = {"telegraph", "attack"} | {p + x for x in RANGEES[d["id"]] for p in ("", "telegraph_")}
        for a in d["attacks"]:
            assert a["telegraphAnim"] in rows and a["attackAnim"] in rows, (d["id"], a["id"])
        used = {a["attackAnim"] for a in d["attacks"]}
        assert used >= set(RANGEES[d["id"]]), (d["id"], set(RANGEES[d["id"]]) - used)
        print(d["id"], len(d["attacks"]), "attaques")
