"""Les Lacs du dessous, « toutes les entités définitives » (2.248) : neuf boss de plus (dix avec Le Léviathan pâle), comme les
Racines : quatre champions et cinq seigneurs des lieux, chacun dans son arène des Lacs (tools/levelgen/outremonde_lacs_boss.py,
SALLES ; leurs bêtes sont rangées dans les tables CHAMPION, CHAMPIONS et SEIGNEURS de tools/levelgen/outremonde_salles.py,
entrée « lacs »). Écrits dans data/enemies par tools/contentgen/outremonde.py (région « lacs »), puis durcis comme tous les
boss de L'Outremonde (outremonde_boss_durs.durcir : +1 cœur par coup, × 1,64 PV, le ralentissement de l'eau froide de près
et sur le plus fort tir, le corps à corps plus souvent).

Le joueur les trouvait trop faciles : chacun frappe de près (son coup le plus fort est au corps à corps, et il y vient : ni
tenir ses distances de loin, ni planer hors d'atteinte), tire vite (240 à 380 px/s) et laisse un effet néfaste qui lui est
propre, en plus du froid de la région : la paralysie (la Torpille noire, le Crabe-Meule, le Tourbillonneur), le poison (la
Méduse-Cloche, la Mère-Vase, le Silure aveugle), la brûlure (la Geysire : l'eau bouillante ; plonger l'éteint), le grand
froid (le Brochet-Lame, l'Ammonite reine). Tout s'annonce (0,55 s au moins après le durcissement).

  Champions (l'arène du champion, trois leviers qui mettent la bête à nu) :
    torpille_noire  La Torpille noire, une raie électrique qui nage dans le bassin de l'arène : décharge de près, ruée qui
                    laisse une traînée de foudre, arcs en éventail ; puis une onde électrique en anneau.
    crabe_meule     Le Crabe-Meule, un crabe de tuf : pince qui paralyse, ruée de côté, gravats en cloche ; puis la meule
                    qui fend le sol.
    meduse_cloche   La Méduse-Cloche, une méduse qui flotte au-dessus du bassin : filaments qui empoisonnent, pluie
                    d'aiguilles, étreinte qui attire ; puis la cloche qui sonne en anneau.
    brochet_lame    Le Brochet-Lame, un brochet de verre : morsure en bond, dents en éventail très rapides, traversées ;
                    puis la frénésie (trois traversées d'affilée).
  Seigneurs des lieux :
    mere_vase       La Mère-Vase, une grosse bête de vase : écrasement, crachats de vase qui collent, bond ; puis la marée
                    de vase qui monte dans le bas de la salle (on attend sur les corniches).
    tourbillonneur  Le Tourbillonneur, un banc de poissons d'argent autour d'un cœur de nacre : il aspire (le tourbillon),
                    frappe de son remous, tire des écailles en spirale ; puis le courant qui repousse.
    ammonite_reine  L'Ammonite reine, sous sa coquille : tentacules, roulade de coquille, spirale de nacre ; puis l'encre.
    geysire         La Geysire, une source chaude de tuf : ébouillantage de près, jets bouillants qui jaillissent du sol,
                    vapeur ; puis les grandes colonnes.
    silure_aveugle  Le Silure aveugle, un silure géant de la vase : gueule béante, coup de barbillons, saut hors de l'eau ;
                    puis la vague de boue.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy, phase  # noqa: E402

CORAL = "#ff9a8c"
ABYSSE, ABYSSE_PALE = "#7fe8ff", "#e6fbff"
VIOLET = "#c9a8e8"
VENIN = "#b8e05a"
ORANGE = "#ffb45a"
TUF = "#a49d8f"
NACRE = "#a39fab"

# Les tirs des boss des Lacs, leur planche à eux (tools/assetgen/outremonde_projectiles_lacs_boss.py).
ETINCELLE = dict(projectile="etincelle_anguille", gravity=0, projectileRadius=5, hitEffect="charge_spark",
                 sound="sounds/laser_fire.wav")
GRAVIER = dict(projectile="gravier_tuf", projectileRadius=6, hitEffect="rock_shatter", sound="sounds/shell_shatter.wav")
AIGUILLE = dict(projectile="aiguille_meduse", gravity=0, projectileRadius=4, hitEffect="splash_water",
                sound="sounds/spore_spit.wav")
DENT = dict(projectile="dent_brochet", gravity=0, projectileRadius=4, hitEffect="ice_burst", sound="sounds/ice_shatter.wav")
VASE = dict(projectile="boule_vase", projectileRadius=7, hitEffect="splash_water", sound="sounds/slime_split.wav")
NACRE_TIR = dict(projectile="nacre_tournante", gravity=0, projectileRadius=5, hitEffect="ice_burst",
                 sound="sounds/shell_shatter.wav")
BOUILLANTE = dict(projectile="eau_bouillante", projectileRadius=6, hitEffect="splash_water", sound="sounds/inhale.wav")
ECAILLE = dict(projectile="ecaille_tourbillon", gravity=0, projectileRadius=4, hitEffect="ice_burst",
               sound="sounds/enemy_shoot.wav")
SHOCK_TRAIL = dict(trail="shock", trailDuration=1.6, trailSpacing=18, trailDamage=1)


def _sons():
    return {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/boss_roar.wav", "alert": "sounds/boss_roar.wav"}


def _bete(id, name, title, desc, size, hp, attacks, phases, light, **kw):
    """Un boss des Lacs : comme les champions et les seigneurs des Racines, `bossKind` champion (le gardien de la région reste
    Le Léviathan pâle), deux phases, 2 500 points, une orbe de vie et une d'énergie."""
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000, score=2500,
              drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}], light=light,
              radius=90, sounds=_sons(), los=False, **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": 65, "phases": phases}
    d["bossKind"] = "champion"
    return d


# ====================================================================== les champions
def torpille_noire():
    return _bete(
        "torpille_noire", "La Torpille noire", "LA TORPILLE NOIRE, RAIE DES EAUX MORTES",
        "Une raie noire large comme une porte, qui nage dans l'eau de son arène : sa décharge te fige sur place, et derrière "
        "sa ruée l'eau garde sa foudre un moment.", [60, 24], 46,
        [_atk("decharge", "Décharge", "melee", 2, 110, 0.6, 0.2, 0.6, 1.8, *CLASSIC, knockback=240, stun=0.9,
              weight=2.0, sound="sounds/laser_fire.wav"),
         _atk("ruee_electrique", "Ruée électrique", "dive", 2, 560, 0.7, 0.35, 0.6, 2.6, "telegraph_ruee", "ruee",
              lungeSpeed=480, radius=150, count=1, burstInterval=0.6, lead=0.7, knockback=200, **SHOCK_TRAIL),
         _atk("arcs_electriques", "Arcs électriques", "spread", 1, 460, 0.6, 0.25, 0.5, 1.6, "telegraph_arcs", "arcs", weight=3.0,
              projectileSpeed=340, count=3, spread=18, lead=0.6, origin=[20, -12], knockback=140, stun=0.4, **ETINCELLE),
         _atk("onde_electrique", "Onde électrique", "ring", 1, 420, 0.8, 1.0, 0.8, 2.6, "telegraph_onde", "onde", weight=3.0,
              projectileSpeed=240, radius=170, spread=90, knockback=180, stun=0.5, projectile="etincelle_anguille")],
        [phase("L'eau morte", 1.0, ["decharge", "ruee_electrique", "arcs_electriques", "onde_electrique"], lightColor=ABYSSE),
         phase("L'orage des fonds", 0.5, ["decharge", "ruee_electrique", "arcs_electriques", "onde_electrique"], 1.15, 0.85,
               "La Torpille noire s'électrise : l'eau tout autour crépite !", lightColor="#fff27a")],
        "#fff27a", flying=True, movement="fly", reaction="chase", speed=70, chase=1.4, attack_range=90, preferred=40,
        mult={"charge_shot": 1.25})


def crabe_meule():
    return _bete(
        "crabe_meule", "Le Crabe-Meule", "LE CRABE-MEULE, CARAPACE DE TUF",
        "Un crabe grand comme une meule, dont la carapace a pris le tuf des sources : sa pince broie et paralyse, ses "
        "pattes jettent des gravats, et il charge de côté sans prévenir.", [56, 34], 50,
        [_atk("pince_broyeuse", "Pince broyeuse", "melee", 2, 64, 0.55, 0.25, 0.7, 1.6, *CLASSIC, knockback=260, stun=0.6,
              weight=2.0, sound="sounds/shell_shatter.wav"),
         _atk("ruee_de_cote", "Ruée de côté", "charge", 2, 440, 0.7, 0.8, 1.2, 3.2, "telegraph_ruee", "ruee", minRange=80,
              lungeSpeed=300, knockback=260, sound="sounds/story_stone.wav"),
         _atk("gravats_de_tuf", "Gravats de tuf", "arc", 1, 540, 0.65, 0.3, 0.5, 1.6, "telegraph_gravats", "gravats", weight=3.0,
              minRange=70, projectileSpeed=320, gravity=700, count=3, spread=44, lead=0.7, origin=[0, -30],
              knockback=160, **GRAVIER),
         _atk("coup_de_meule", "Coup de meule", "slam", 2, 170, 0.75, 0.3, 0.8, 3.0, "telegraph_meule", "meule",
              projectileSpeed=280, knockback=250, stun=0.5, sound="sounds/golem_slam.wav")],
        [phase("Pinces closes", 1.0, ["pince_broyeuse", "ruee_de_cote", "gravats_de_tuf", "coup_de_meule"], lightColor=TUF),
         phase("La meule tourne", 0.5, ["pince_broyeuse", "ruee_de_cote", "gravats_de_tuf", "coup_de_meule"], 1.15, 0.85,
               "Le Crabe-Meule frappe le sol : la roche se fend sous toi !", lightColor=CORAL)],
        CORAL, movement="guard", reaction="chase", speed=54, chase=1.5, attack_range=150, preferred=60,
        mult={"charge_shot": 1.2})


def meduse_cloche():
    return _bete(
        "meduse_cloche", "La Méduse-Cloche", "LA MÉDUSE-CLOCHE, CELLE QUI SONNE SOUS L'EAU",
        "Une méduse pâle grande comme une cloche d'église : ses filaments brûlent de venin, et quand elle sonne, l'eau "
        "tremble jusqu'aux murs.", [44, 48], 44,
        [_atk("filaments_urticants", "Filaments urticants", "melee", 2, 70, 0.6, 0.35, 0.6, 1.8, *CLASSIC, knockback=200,
              poison=6.0, weight=2.0, sound="sounds/slime_split.wav"),
         _atk("pluie_urticante", "Pluie urticante", "rain", 1, 900, 0.7, 0.3, 0.5, 3.0, "telegraph_pluie", "pluie",
              projectileSpeed=300, count=6, spread=44, stagger=0, lead=0.7, rainHeight=110, knockback=130, poison=4.0,
              warningEffect="eruption_warning_spore", **AIGUILLE),
         _atk("etreinte", "Étreinte", "well", 1, 480, 0.8, 0.2, 0.7, 4.5, "telegraph_etreinte", "etreinte", pull=110,
              radius=26, duration=3.0, knockback=220),
         _atk("coup_de_cloche", "Coup de cloche", "ring", 1, 180, 0.85, 1.0, 0.8, 4.4, "telegraph_cloche", "cloche",
              projectileSpeed=240, radius=170, spread=90, knockback=190, poison=3.0, projectile="aiguille_meduse")],
        [phase("La cloche muette", 1.0, ["filaments_urticants", "pluie_urticante", "etreinte"], lightColor=VIOLET),
         phase("Le glas", 0.5, ["filaments_urticants", "pluie_urticante", "etreinte", "coup_de_cloche"], 1.15, 0.85,
               "La Méduse-Cloche sonne : son venin court dans l'eau !", lightColor=VENIN)],
        VIOLET, flying=True, movement="fly", reaction="chase", speed=56, chase=1.4, attack_range=200, preferred=70,
        mult={"wave": 1.25})


def brochet_lame():
    return _bete(
        "brochet_lame", "Le Brochet-Lame", "LE BROCHET-LAME, DENTS DE VERRE",
        "Un brochet long comme une barque, aux dents de verre : il traverse l'arène d'un trait et crache ses dents plus "
        "vite qu'on ne les voit.", [70, 22], 46,
        [_atk("morsure_du_brochet", "Morsure", "lunge", 2, 190, 0.5, 0.35, 0.6, 1.8, *CLASSIC, lungeSpeed=520, minRange=0,
              knockback=240, weight=2.0, sound="sounds/shell_shatter.wav"),
         _atk("dents_de_verre", "Dents de verre", "spread", 1, 480, 0.55, 0.2, 0.45, 1.4, "telegraph_dents", "dents", weight=3.0,
              projectileSpeed=380, count=3, spread=14, lead=0.7, origin=[34, -10], knockback=130, **DENT),
         _atk("traversee", "Traversée", "dive", 2, 620, 0.65, 0.35, 0.8, 2.6, "telegraph_ruee", "ruee", lungeSpeed=520,
              radius=150, count=2, burstInterval=0.55, lead=0.8, knockback=220, stun=0.4),
         _atk("frenesie", "Frénésie", "dive", 2, 620, 0.75, 0.35, 1.1, 6.5, "telegraph_ruee", "ruee", lungeSpeed=540,
              radius=140, count=3, burstInterval=0.5, lead=0.8, knockback=220, stun=0.4)],
        [phase("Le guet", 1.0, ["morsure_du_brochet", "dents_de_verre", "traversee"], lightColor=ABYSSE_PALE),
         phase("La frénésie", 0.5, ["morsure_du_brochet", "dents_de_verre", "traversee", "frenesie"], 1.15, 0.85,
               "Le Brochet-Lame sent le sang : il ne s'arrête plus !", lightColor=CORAL)],
        ABYSSE_PALE, flying=True, movement="fly", reaction="chase", speed=80, chase=1.4, attack_range=220, preferred=70,
        mult={"charge_shot": 1.25})


# ====================================================================== les seigneurs des lieux
def mere_vase():
    return _bete(
        "mere_vase", "La Mère-Vase", "LA MÈRE-VASE, CELLE QUI COUVE AU FOND",
        "Une bête de vase qui couve au fond des lacs : elle t'écrase de tout son poids, crache une boue qui colle et "
        "empoisonne, et sa marée de vase remplit le bas de la salle.", [60, 40], 50,
        [_atk("ecrasement", "Écrasement", "slam", 2, 150, 0.7, 0.3, 0.8, 2.6, *CLASSIC, projectileSpeed=260, knockback=250,
              poison=5.0, weight=2.0, sound="sounds/golem_slam.wav"),
         _atk("crachat_de_vase", "Crachat de vase", "cloud_shot", 1, 560, 0.6, 0.25, 0.6, 2.2, "telegraph_crachat",
              "crachat", projectileSpeed=320, gravity=500, count=1, spread=0, lead=0.7, radius=44, duration=3.0,
              look="poison", origin=[18, -30], knockback=150, poison=4.0, **VASE),
         _atk("bond_de_vase", "Bond de vase", "leap", 2, 540, 0.6, 1.4, 0.6, 4.5, "telegraph_bond", "bond", minRange=60,
              projectileSpeed=240, lead=0.9, leapTime=0.75, knockback=260, poison=5.0),
         _atk("maree_de_vase", "Marée de vase", "flood", 1, 2000, 1.0, 0.5, 0.6, 10.0, "telegraph_maree", "maree",
              duration=3.5, height=56, look="tide")],
        [phase("La vase dort", 1.0, ["ecrasement", "crachat_de_vase", "bond_de_vase"], lightColor=VENIN),
         phase("La vase monte", 0.5, ["ecrasement", "crachat_de_vase", "bond_de_vase", "maree_de_vase"], 1.15, 0.85,
               "La Mère-Vase se répand : monte sur les corniches, vite !", lightColor="#7fa83a")],
        VENIN, movement="guard", reaction="chase", speed=40, chase=1.5, attack_range=150, preferred=60,
        mult={"wave": 1.2})


def tourbillonneur():
    return _bete(
        "tourbillonneur", "Le Tourbillonneur", "LE TOURBILLONNEUR, BANC D'ARGENT",
        "Mille poissons d'argent qui tournent autour d'un cœur de nacre : leur tourbillon t'aspire, leur remous te "
        "paralyse, et leurs écailles volent en spirale.", [48, 48], 46,
        [_atk("coup_de_remous", "Coup de remous", "melee", 2, 70, 0.55, 0.3, 0.6, 1.4, *CLASSIC, knockback=240, stun=0.7,
              weight=2.0, sound="sounds/slime_split.wav"),
         _atk("aspiration", "Aspiration", "vortex", 2, 640, 0.8, 0.2, 0.7, 3.0, "telegraph_aspiration", "aspiration",
              pull=120, duration=2.4, knockback=260),
         _atk("ecailles_en_spirale", "Écailles en spirale", "spiral", 1, 340, 0.7, 0.2, 0.6, 1.6, "telegraph_spirale",
              "spirale", weight=3.0, projectileSpeed=240, arms=4, spread=14, burstInterval=0.25, duration=1.6, knockback=130,
              **ECAILLE),
         _atk("courant_contraire", "Courant contraire", "gust", 1, 420, 0.85, 1.4, 0.7, 3.5, "telegraph_courant",
              "courant", pull=150, duration=2.0, burstInterval=0.5, count=2, spread=10, projectileSpeed=260, knockback=150,
              stun=0.4, projectile="ecaille_tourbillon")],
        [phase("Le banc tourne", 1.0, ["coup_de_remous", "aspiration", "ecailles_en_spirale", "courant_contraire"], 1.0, 0.75, lightColor=NACRE),
         phase("Le grand remous", 0.5, ["coup_de_remous", "aspiration", "ecailles_en_spirale", "courant_contraire"], 1.15,
               0.85, "Le Tourbillonneur s'emballe : son courant te repousse contre les murs !", lightColor=ABYSSE)],
        ABYSSE, flying=True, movement="fly", reaction="chase", speed=64, chase=1.4, attack_range=200, preferred=70,
        mult={"charge_shot": 1.2})


def ammonite_reine():
    return _bete(
        "ammonite_reine", "L'Ammonite reine", "L'AMMONITE REINE, COQUILLE DES PREMIERS LACS",
        "Une ammonite plus vieille que les lacs, sortie de sa pierre : ses tentacules gèlent ce qu'ils touchent, et elle "
        "se roule dans sa coquille pour tout écraser.", [52, 48], 50,
        [_atk("tentacules", "Tentacules", "melee", 2, 70, 0.55, 0.3, 0.6, 1.3, *CLASSIC, knockback=230, weight=2.0,
              slow=0.4, slowDuration=2.4, sound="sounds/slime_split.wav"),
         _atk("roulade_de_coquille", "Roulade de coquille", "shell", 2, 1400, 0.8, 0.3, 0.5, 4.5, "telegraph_roulade",
              "roulade", lungeSpeed=420, bounces=1, duration=1.2, vulnerability=1.5, armor=0.35, knockback=300,
              weight=0.6),
         _atk("spirale_de_nacre", "Spirale de nacre", "spiral", 1, 340, 0.7, 0.2, 0.6, 1.6, "telegraph_spirale", "spirale", weight=3.0,
              projectileSpeed=250, arms=3, spread=14, burstInterval=0.25, duration=1.6, knockback=130, slow=0.5,
              slowDuration=1.6, **NACRE_TIR),
         _atk("jet_d_encre", "Jet d'encre", "cloud_shot", 1, 560, 0.65, 0.25, 0.6, 2.0, "telegraph_encre", "encre",
              projectile="boule_vase", projectileSpeed=320, gravity=520, count=2, spread=60, lead=0.7, radius=44,
              duration=3.0, look="ink", origin=[10, -34], projectileRadius=7, knockback=150, slow=0.5, slowDuration=1.6,
              hitEffect="splash_water", sound="sounds/slime_split.wav"),
         _atk("volee_de_nacre", "Volée de nacre", "arc", 1, 1100, 0.65, 0.3, 0.5, 1.8, "telegraph_spirale", "spirale",
              weight=2.5, projectileSpeed=340, count=3, spread=40, lead=0.7, origin=[0, -40], knockback=140,
              slow=0.5, slowDuration=1.6, **{**NACRE_TIR, "gravity": 650})],
        [phase("La coquille close", 1.0, ["tentacules", "roulade_de_coquille", "spirale_de_nacre", "jet_d_encre", "volee_de_nacre"],
               lightColor=NACRE),
         phase("L'encre des premiers lacs", 0.5, ["tentacules", "roulade_de_coquille", "spirale_de_nacre", "jet_d_encre",
                                                  "volee_de_nacre"],
               1.15, 0.85, "L'Ammonite reine crache son encre : la salle s'assombrit !", lightColor=CORAL)],
        CORAL, movement="guard", reaction="chase", speed=52, chase=1.5, attack_range=150, preferred=60,
        mult={"charge_shot": 1.25})


def geysire():
    return _bete(
        "geysire", "La Geysire", "LA GEYSIRE, SOURCE BRÛLANTE",
        "Une source chaude qui a pris corps dans son tuf : elle t'ébouillante de près, fait jaillir l'eau bouillante sous "
        "tes pieds et souffle une vapeur qui brûle. Plonge : l'eau froide éteint la brûlure.", [44, 52], 48,
        [_atk("ebouillantage", "Ébouillantage", "melee", 2, 70, 0.55, 0.3, 0.6, 1.8, *CLASSIC, knockback=230, burn=3.0,
              weight=2.0, sound="sounds/inhale.wav"),
         _atk("jets_bouillants", "Jets bouillants", "eruption", 2, 640, 0.7, 0.4, 0.5, 2.6, "telegraph_jets", "jets",
              projectileSpeed=360, count=3, spread=70, stagger=0, lead=0.6, knockback=170, burn=2.5,
              warningEffect="eruption_warning_spore", eruptionEffect="splash_water", **BOUILLANTE),
         _atk("vapeur_brulante", "Vapeur brûlante", "cloud_shot", 1, 520, 0.6, 0.25, 0.6, 2.6, "telegraph_vapeur", "vapeur",
              projectileSpeed=300, gravity=480, count=1, spread=0, lead=0.7, radius=44, duration=2.6, look="fire",
              origin=[0, -46], knockback=140, burn=2.0, **BOUILLANTE),
         _atk("grandes_colonnes", "Grandes colonnes", "eruption", 2, 900, 0.85, 0.5, 0.6, 5.0, "telegraph_colonnes",
              "colonnes", projectileSpeed=380, count=5, spread=90, stagger=0.15, lead=0.5, knockback=190, burn=2.5,
              warningEffect="eruption_warning_spore", eruptionEffect="splash_water", **BOUILLANTE)],
        [phase("L'eau qui fume", 1.0, ["ebouillantage", "jets_bouillants", "vapeur_brulante"], lightColor=ORANGE),
         phase("La source bout", 0.5, ["ebouillantage", "jets_bouillants", "vapeur_brulante", "grandes_colonnes"], 1.15, 0.85,
               "La Geysire entre en ébullition : le sol crache partout !", lightColor="#ffffff")],
        ORANGE, movement="guard", reaction="chase", speed=42, chase=1.5, attack_range=150, preferred=60,
        mult={"wave": 1.2})


def silure_aveugle():
    return _bete(
        "silure_aveugle", "Le Silure aveugle", "LE SILURE AVEUGLE, CELUI QUI SENT TOUT",
        "Un silure énorme, sans yeux, qui sent chacun de tes pas dans la vase : sa gueule empoisonne, ses barbillons "
        "fouettent, et il saute hors de l'eau pour retomber sur toi.", [76, 30], 52,
        [_atk("gueule_beante", "Gueule béante", "melee", 2, 70, 0.55, 0.3, 0.6, 1.8, *CLASSIC, knockback=240, poison=6.0,
              weight=2.0, sound="sounds/shell_shatter.wav"),
         _atk("coup_de_barbillons", "Coup de barbillons", "lunge", 2, 200, 0.5, 0.35, 0.6, 2.4, "telegraph_barbillons",
              "barbillons", lungeSpeed=460, minRange=0, knockback=230),
         _atk("saut_hors_de_l_eau", "Saut hors de l'eau", "leap", 2, 560, 0.6, 1.4, 0.6, 4.2, "telegraph_saut", "saut",
              minRange=60, projectileSpeed=260, lead=0.9, leapTime=0.75, knockback=260, poison=4.0),
         _atk("vague_de_boue", "Vague de boue", "slam", 2, 200, 0.75, 0.3, 0.8, 3.4, "telegraph_vague", "vague",
              projectileSpeed=300, knockback=250, poison=4.0, sound="sounds/golem_slam.wav")],
        [phase("Le fond remue", 1.0, ["gueule_beante", "coup_de_barbillons", "saut_hors_de_l_eau"], lightColor=TUF),
         phase("La vase se lève", 0.5, ["gueule_beante", "coup_de_barbillons", "saut_hors_de_l_eau", "vague_de_boue"], 1.15,
               0.85, "Le Silure aveugle fouette la vase : elle déferle sur toi !", lightColor=VENIN)],
        TUF, movement="guard", reaction="chase", speed=48, chase=1.5, attack_range=150, preferred=60,
        mult={"charge_shot": 1.25})


CHAMPIONS = [torpille_noire, crabe_meule, meduse_cloche, brochet_lame]
SEIGNEURS = [mere_vase, tourbillonneur, ammonite_reine, geysire, silure_aveugle]


def en_jeu():
    """Les neuf, dans l'ordre du bestiaire : les champions, puis les seigneurs (Le Léviathan pâle, le gardien, vient après)."""
    return [f() for f in CHAMPIONS + SEIGNEURS]
