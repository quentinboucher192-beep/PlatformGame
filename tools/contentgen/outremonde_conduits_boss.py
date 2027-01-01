"""2.248 : les boss des Conduits, portés à dix comme ceux des Racines (le gardien, quatre champions, cinq seigneurs des lieux).

Appelé par tools/contentgen/outremonde.py (main, la liste des Conduits) : `boss()` rend leurs neuf fiches, avant la passe des
boss durs (outremonde_boss_durs.durcir : +1 cœur par coup, la paralysie de près, la brûlure de loin, plus de PV). Chacun porte en
plus son effet propre, posé ici : le poison de l'égout, le ralentissement du cambouis et de la prise, la brûlure de la vapeur,
la paralysie de la décharge ; tous viennent au corps à corps et tirent vite. Leurs planches :
tools/assetgen/characters/outremonde_<id>.py (kit om_kit_conduits) ; leurs arènes : tools/levelgen/outremonde_salles.py
(CHAMPION, CHAMPIONS, SEIGNEURS, entrée « conduits »), posées par tools/levelgen/outremonde_conduits.py (BOSS_SALLES).

Les champions (`bossKind` champion, comme aux Racines) :
  vanne_mere    La Vanne-Mère : une chaudière sur quatre pattes de tuyau, la grande vanne rouge du collecteur sur le dos ; sa
                pince est une clé à molette (elle serre : ralentit), elle lâche son volant qui roule, frappe comme un coup de
                bélier et avale l'air ;
  chaudronnier  Le Chaudronnier : une chaudière debout qui tient un marteau de forge ; ses escarbilles brûlent, il saute et
                retombe de tout son poids, et sa purge balaie le sol ;
  murene_cuivre La Murène de cuivre : une anguille de tuyaux qui nage dans l'air des conduits ; ses morsures paralysent, son arc
                électrique balaie, ses étincelles tournent en spirale ;
  etouffoir     L'Étouffoir : un papillon de suie né dans une cheminée ; sa suie empoisonne, il pique droit sur Nova.
Les seigneurs des lieux :
  siphon        Le Siphon : un escargot d'égout dans une coquille de fonte ; sa ventouse et ses crachats empoisonnent, sa crue
                d'égout remplit le bas de la salle et son tourbillon attire ;
  grand_piston  Le Grand Piston : une presse hydraulique qui marche ; il écrase, saute et fait courir une onde sur le sol ;
  manometre     Le Manomètre : une jauge sur des jambes de tuyau qui passe d'une conduite à l'autre ; ses doubles, ses bouchons
                qui suivent Nova, son aiguille qui balaie ;
  rongefer      Le Rongefer : un mille-pattes de rouille ; sa morsure empoisonne (la rouille), il creuse sous le sol et roule ;
  broyeuse      La Broyeuse : une machine à broyer sur chenilles ; elle aspire Nova vers ses meules, l'enferme dans ses copeaux
                et crache de la mitraille.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy, phase  # noqa: E402

PILOT, PATINA, COPPER, RUST = "#6fc4ff", "#7fd0bd", "#ffc08a", "#e39a5c"
SLUDGE, EMBER, BRASS = "#c8d88a", "#ffb35a", "#fbe6a2"

JET = dict(color="#cfe0ff", beamTexture="frost")           # la vapeur
PURGE = dict(color="#ffb35a", beamTexture="flame")         # la vapeur brûlante
FOUDRE = dict(color="#a9e4ff", beamTexture="plasma")       # l'arc électrique
RIVET = dict(projectile="rivet", projectileRadius=4, hitEffect="block_sparks")
ECROU = dict(projectile="ecrou", projectileRadius=5, sound="sounds/inhale.wav")
BILLE = dict(projectile="bille", projectileRadius=4, hitEffect="block_sparks", sound="sounds/enemy_shoot.wav")
BOUE = dict(projectile="acid_glob", projectileRadius=5, hitEffect="splash_water", sound="sounds/spore_spit.wav")
ESCARBILLE = dict(projectile="ember", projectileRadius=5, hitEffect="fire_burst")
ETINCELLE = dict(projectile="etincelle_fer", projectileRadius=4, hitEffect="block_sparks")
COLONNE = dict(projectile="colonne", projectileRadius=6, warningEffect="eruption_warning_ice", eruptionEffect="steam_burst",
               hitEffect="steam_puff")
ROUGE = dict(poison=6.0)                                   # la rouille, l'égout
LENT = dict(slow=0.5, slowDuration=2.0)                    # le cambouis, la prise
CHAUD = dict(burn=2.4)                                     # la vapeur
CHOC = dict(stun=0.6)                                      # la décharge


def _boss(id, name, title, desc, size, hp, attacks, phases, light, kind="champion", **kw):
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, contact=2, knockback=1, detect=380, lose=2000, score=2500,
              drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}], light=light, radius=90,
              los=False, sounds={"hurt": "sounds/enemy_hurt.wav", "death": "sounds/boss_roar.wav", "alert": "sounds/boss_roar.wav"},
              **kw)
    d["boss"] = {"title": title, "barColor": light, "enrageTime": 65, "phases": phases}
    d["bossKind"] = kind
    return d


def vanne_mere():
    return _boss(
        "vanne_mere", "La Vanne-Mère", "LA VANNE-MÈRE, MAÎTRESSE DU COLLECTEUR",
        "Une vieille chaudière sur quatre pattes de tuyau, la grande vanne rouge du collecteur sur le dos : sa clé à molette "
        "serre ce qu'elle attrape, et son volant lâché roule sur tout ce qui traîne.", [52, 48], 42,
        [_atk("tour_de_cle", "Tour de clé", "melee", 2, 58, 0.55, 0.25, 0.7, 1.8, *CLASSIC, knockback=250, **LENT),
         _atk("volant_lache", "Volant lâché", "charge", 2, 460, 0.7, 0.8, 1.2, 3.2, "telegraph_roue", "roue", minRange=80,
              lungeSpeed=300, knockback=260),
         _atk("appel_d_air", "Appel d'air", "vortex", 1, 260, 0.75, 1.8, 0.8, 5.0, "telegraph_appel", "appel", minRange=40,
              pull=135, duration=1.8, knockback=230),
         _atk("coup_de_belier", "Coup de bélier", "ring", 2, 260, 0.75, 1.0, 0.8, 4.0, "telegraph_belier", "belier",
              projectileSpeed=250, radius=220, spread=80, knockback=200, **CHOC),
         _atk("fuites_du_sol", "Fuites du sol", "eruption", 2, 1100, 0.75, 0.3, 0.5, 3.6, "telegraph_belier", "belier",
              projectileSpeed=300, gravity=430, count=3, spread=44, lead=0.8, knockback=190, **COLONNE, **CHAUD)],
        [phase("Vanne serrée", 1.0, ["tour_de_cle", "volant_lache", "appel_d_air", "fuites_du_sol"], lightColor=PILOT),
         phase("Pleine pression", 0.5, ["tour_de_cle", "volant_lache", "appel_d_air", "coup_de_belier", "fuites_du_sol"], 1.15,
               0.85, "La Vanne-Mère ouvre tout : le collecteur cogne !", combo=2, lightColor=RUST)],
        RUST, movement="guard", speed=44, chase=1.5, attack_range=180, preferred=60, mult={"charge_shot": 1.2})


def chaudronnier():
    return _boss(
        "chaudronnier", "Le Chaudronnier", "LE CHAUDRONNIER, MARTEAU DES CONDUITS",
        "Une chaudière debout qui a pris un marteau de forge : chaque coup fait trembler les tuyaux, et ses escarbilles "
        "brûlent longtemps.", [46, 58], 44,
        [_atk("coup_de_marteau", "Coup de marteau", "slam", 2, 130, 0.6, 0.3, 0.8, 2.2, *CLASSIC, projectileSpeed=300,
              knockback=260),
         _atk("escarbilles", "Escarbilles", "cloud_shot", 2, 560, 0.6, 0.25, 0.6, 2.4, "telegraph_gueule", "gueule",
              projectileSpeed=320, gravity=420, count=1, spread=0, lead=0.8, radius=44, duration=3.0, look="ash",
              origin=[10, -40], knockback=160, **ESCARBILLE, **CHAUD),
         _atk("chute_de_chaudiere", "Chute de chaudière", "leap", 3, 540, 0.65, 1.4, 0.7, 4.2, "telegraph_saut", "saut",
              minRange=60, projectileSpeed=240, lead=0.9, leapTime=0.7, knockback=280, **CHOC),
         _atk("pluie_de_scories", "Pluie de scories", "rain", 1, 1100, 0.7, 0.3, 0.5, 3.0, "telegraph_gueule", "gueule",
              projectileSpeed=240, count=6, spread=44, lead=0.8, rainHeight=120, knockback=150,
              warningEffect="eruption_warning_fire", **ESCARBILLE, **CHAUD),
         _atk("purge_brulante", "Purge brûlante", "laser", 2, 260, 0.75, 0.9, 0.6, 4.0, "telegraph_purge", "purge",
              laserLength=260, sweepDegrees=-40, origin=[20, -30], beamWidth=16, knockback=200, **PURGE, **CHAUD)],
        [phase("Feu couvé", 1.0, ["coup_de_marteau", "escarbilles", "chute_de_chaudiere"], lightColor=EMBER),
         phase("Chauffé à blanc", 0.5, ["coup_de_marteau", "escarbilles", "chute_de_chaudiere", "pluie_de_scories", "purge_brulante"],
               1.15, 0.85, "Le Chaudronnier rougit : ses scories pleuvent !", combo=2, lightColor="#ff7a3a")],
        EMBER, movement="guard", speed=40, chase=1.5, attack_range=170, preferred=60, mult={"wave": 1.2})


def murene_cuivre():
    return _boss(
        "murene_cuivre", "La Murène de cuivre", "LA MURÈNE DE CUIVRE, FIL DES CONDUITS",
        "Une anguille faite de tuyaux de cuivre qui nage dans l'air des conduits : sa morsure crépite et paralyse, et son arc "
        "électrique court d'un bout à l'autre de la salle.", [60, 26], 38,
        [_atk("morsure_electrique", "Morsure électrique", "dive", 2, 460, 0.6, 0.5, 0.6, 1.2, "telegraph_plonge", "plonge",
              lungeSpeed=520, count=1, radius=60, lead=0.5, knockback=220, **CHOC),
         _atk("coup_de_queue", "Coup de queue", "lunge", 2, 200, 0.5, 0.3, 0.5, 1.4, *CLASSIC, lungeSpeed=460, knockback=240),
         _atk("arc_electrique", "Arc électrique", "laser", 2, 240, 0.7, 0.8, 0.6, 2.2, "telegraph_arc", "arc",
              laserLength=240, sweepDegrees=70, origin=[26, -12], beamWidth=10, knockback=190, **FOUDRE, **CHOC),
         _atk("etincelles", "Étincelles", "spiral", 1, 480, 0.7, 1.6, 0.6, 2.4, "telegraph_arc", "arc", projectileSpeed=200,
              arms=4, spread=16, burstInterval=0.14, duration=1.6, knockback=150, **ETINCELLE),
         _atk("anneau_de_foudre", "Anneau de foudre", "orbit", 1, 110, 0.75, 2.6, 0.6, 4.2, "telegraph_arc", "arc", count=4,
              spread=90, radius=84, duration=2.6, knockback=170, **ETINCELLE)],
        [phase("Courant faible", 1.0, ["morsure_electrique", "coup_de_queue", "arc_electrique", "etincelles"], lightColor=PILOT),
         phase("Haute tension", 0.5, ["morsure_electrique", "coup_de_queue", "arc_electrique", "etincelles", "anneau_de_foudre"],
               1.15, 0.85, "La Murène se charge : l'air crépite !", combo=2, lightColor="#a9e4ff")],
        PILOT, flying=True, movement="fly", reaction="chase", speed=100, chase=1.4, attack_range=200, preferred=60,
        mult={"charge_shot": 1.2})


def etouffoir():
    return _boss(
        "etouffoir", "L'Étouffoir", "L'ÉTOUFFOIR, PAPILLON DES CHEMINÉES",
        "Un papillon de suie éclos dans une cheminée froide : ses ailes lâchent une suie qui empoisonne, et il pique droit "
        "sur ce qui respire.", [56, 36], 38,
        [_atk("pique_de_suie", "Piqué de suie", "dive", 2, 320, 0.6, 0.5, 0.6, 2.2, "telegraph_pique", "pique",
              lungeSpeed=500, count=1, radius=60, lead=0.5, knockback=220, **ROUGE),
         _atk("coup_d_aile", "Coup d'aile", "melee", 2, 60, 0.5, 0.25, 0.6, 1.7, *CLASSIC, knockback=240),
         _atk("nuee_de_suie", "Nuée de suie", "cloud_shot", 1, 520, 0.6, 0.25, 0.6, 2.6, "telegraph_nuee", "nuee",
              projectile="spore_big", projectileSpeed=300, gravity=300, count=1, spread=0, lead=0.8, radius=46,
              duration=3.4, look="ash", projectileRadius=6, origin=[0, -6], knockback=150, hitEffect="slam_dust", **ROUGE),
         _atk("pluie_de_suie", "Pluie de suie", "rain", 1, 1100, 0.7, 0.3, 0.5, 3.0, "telegraph_nuee", "nuee",
              projectile="spore", projectileSpeed=240, count=6, spread=44, lead=0.8, rainHeight=110, projectileRadius=5,
              knockback=140, hitEffect="slam_dust", **ROUGE),
         _atk("souffle_des_ailes", "Souffle des ailes", "gust", 1, 220, 0.7, 2.0, 0.7, 4.6, "telegraph_nuee", "nuee", pull=130,
              duration=2.0, burstInterval=0.5, count=2, spread=14, projectileSpeed=200, knockback=160, projectile="tortillon",
              projectileRadius=5, hitEffect="steam_puff")],
        [phase("Suie froide", 1.0, ["pique_de_suie", "coup_d_aile", "nuee_de_suie", "pluie_de_suie"], lightColor=BRASS),
         phase("Feu de cheminée", 0.5, ["pique_de_suie", "coup_d_aile", "nuee_de_suie", "pluie_de_suie", "souffle_des_ailes"],
               1.15, 0.85, "L'Étouffoir secoue ses ailes : la suie tombe partout !", combo=2, lightColor=EMBER)],
        BRASS, flying=True, movement="fly", reaction="chase", speed=64, chase=1.4, attack_range=200, preferred=60,
        mult={"wave": 1.2})


def siphon():
    return _boss(
        "siphon", "Le Siphon", "LE SIPHON, BOUCHE DE L'ÉGOUT",
        "Un escargot d'égout dans une coquille de fonte : sa ventouse et ses crachats empoisonnent, et quand il se vide, "
        "toute la salle se remplit d'une eau noire. Grimpe et attends qu'elle redescende.", [56, 44], 44,
        [_atk("ventouse", "Ventouse", "melee", 2, 58, 0.55, 0.3, 0.7, 1.8, *CLASSIC, knockback=240, **ROUGE),
         _atk("crachat_d_egout", "Crachat d'égout", "spread", 1, 560, 0.6, 0.25, 0.6, 2.4, "telegraph_crachat", "crachat",
              projectileSpeed=300, count=5, spread=44, origin=[24, -30], knockback=150, **BOUE, **ROUGE),
         _atk("crue_d_egout", "Crue d'égout", "flood", 1, 2000, 1.0, 0.5, 0.6, 10.0, "telegraph_crue", "crue", duration=3.5,
              height=56, look="acid"),
         _atk("tourbillon", "Tourbillon", "well", 2, 520, 0.8, 0.2, 0.6, 7.0, "telegraph_crue", "crue", pull=95, radius=24,
              duration=3.2, knockback=220, **LENT),
         _atk("bave_acide", "Bave acide", "arc", 1, 1100, 0.6, 0.3, 0.5, 3.0, "telegraph_crachat", "crachat",
              projectileSpeed=300, gravity=520, count=3, spread=30, lead=0.8, origin=[24, -30], knockback=150, **BOUE, **LENT)],
        [phase("Égout calme", 1.0, ["ventouse", "crachat_d_egout", "crue_d_egout", "bave_acide"], lightColor=SLUDGE),
         phase("Égout en crue", 0.5, ["ventouse", "crachat_d_egout", "crue_d_egout", "tourbillon", "bave_acide"], 1.15, 0.85,
               "Le Siphon s'ouvre : l'eau noire tourbillonne !", combo=2, lightColor=PATINA)],
        SLUDGE, kind="champion", movement="guard", speed=34, chase=1.5, attack_range=160, preferred=60, mult={"melee": 1.2})


def grand_piston():
    return _boss(
        "grand_piston", "Le Grand Piston", "LE GRAND PISTON, PRESSE QUI MARCHE",
        "Une presse hydraulique qui s'est mise à marcher : son piston écrase tout ce qui passe dessous, et chaque coup "
        "envoie une onde le long du sol.", [48, 60], 46,
        [_atk("coup_de_piston", "Coup de piston", "melee", 3, 62, 0.6, 0.25, 0.8, 2.0, *CLASSIC, knockback=280),
         _atk("onde_hydraulique", "Onde hydraulique", "slam", 2, 160, 0.65, 0.3, 0.8, 2.6, "telegraph_frappe", "frappe",
              projectileSpeed=320, knockback=250, **CHOC),
         _atk("ecrasement", "Écrasement", "leap", 3, 540, 0.65, 1.4, 0.7, 4.0, "telegraph_saut", "saut", minRange=60,
              projectileSpeed=260, lead=0.9, leapTime=0.7, knockback=290),
         _atk("soupapes_de_decharge", "Soupapes de décharge", "eruption", 2, 620, 0.7, 0.3, 0.5, 3.4, "telegraph_frappe",
              "frappe", projectileSpeed=300, gravity=430, count=4, spread=40, lead=0.8, knockback=190, **COLONNE, **CHAUD),
         _atk("charge_de_bielle", "Charge de bielle", "charge", 2, 460, 0.65, 0.8, 1.2, 3.2, "telegraph_charge", "charge",
              minRange=80, lungeSpeed=320, knockback=270, **LENT)],
        [phase("Basse pression", 1.0, ["coup_de_piston", "onde_hydraulique", "ecrasement"], lightColor=PILOT),
         phase("Haute pression", 0.5, ["coup_de_piston", "onde_hydraulique", "ecrasement", "soupapes_de_decharge",
                                       "charge_de_bielle"], 1.15, 0.85, "Le Grand Piston siffle : la pression monte !",
               combo=2, lightColor=COPPER)],
        COPPER, movement="guard", speed=40, chase=1.5, attack_range=170, preferred=60, mult={"charge_shot": 1.2})


def manometre():
    return _boss(
        "manometre", "Le Manomètre", "LE MANOMÈTRE, L'AIGUILLE FOLLE",
        "Une grosse jauge sur des jambes de tuyau : elle disparaît dans une conduite pour ressortir derrière toi, et son "
        "aiguille folle balaie la salle d'un jet brûlant.", [38, 54], 40,
        [_atk("coup_d_aiguille", "Coup d'aiguille", "melee", 2, 54, 0.5, 0.25, 0.6, 1.7, *CLASSIC, knockback=240),
         _atk("saut_de_conduite", "Saut de conduite", "blink", 2, 620, 0.7, 0.4, 0.8, 3.2, "telegraph_fondu", "fondu",
              minRange=90, radius=50, knockback=240, projectile="goutte", sound="sounds/teleport_in.wav", **CHOC),
         _atk("surpression", "Surpression", "ring", 2, 240, 0.7, 1.0, 0.8, 3.6, "telegraph_aiguille", "aiguille",
              projectileSpeed=240, radius=200, spread=84, knockback=200),
         _atk("bouchons_fous", "Bouchons fous", "projectile", 1, 480, 0.6, 0.3, 0.6, 3.6, "telegraph_aiguille", "aiguille",
              minRange=40, projectileSpeed=150, count=3, spread=36, homing=2.2, homingTime=2.6, origin=[0, -44], knockback=150,
              **ECROU, **CHAUD),
         _atk("manometres_jumeaux", "Manomètres jumeaux", "mirror", 0, 900, 0.7, 0.3, 0.4, 12.0, "telegraph_fondu", "fondu",
              duration=6.0, projectile="goutte", count=1),
         _atk("aiguille_brulante", "Aiguille brûlante", "laser", 2, 260, 0.75, 1.0, 0.6, 4.2, "telegraph_aiguille", "aiguille",
              laserLength=260, sweepDegrees=90, origin=[0, -44], beamWidth=12, knockback=190, **PURGE, **CHAUD)],
        [phase("Aiguille au repos", 1.0, ["coup_d_aiguille", "saut_de_conduite", "surpression", "bouchons_fous"], lightColor=BRASS),
         phase("Aiguille dans le rouge", 0.5, ["coup_d_aiguille", "saut_de_conduite", "surpression", "bouchons_fous",
                                               "manometres_jumeaux", "aiguille_brulante"], 1.15, 0.85,
               "L'aiguille du Manomètre passe dans le rouge : lequel est le vrai ?", combo=2, lightColor="#ff7a3a")],
        BRASS, movement="guard", speed=40, chase=1.5, attack_range=180, preferred=60, mult={"charge_shot": 1.2, "wave": 1.2})


def rongefer():
    return _boss(
        "rongefer", "Le Rongefer", "LE RONGEFER, MANGEUR DE ROUILLE",
        "Un mille-pattes long comme un tuyau, qui ronge le fer et le recrache en rouille : sa morsure empoisonne, il creuse "
        "sous le sol et roule en boule de plaques.", [64, 28], 42,
        [_atk("morsure_de_rouille", "Morsure de rouille", "melee", 2, 56, 0.5, 0.25, 0.6, 1.6, *CLASSIC, knockback=240, **ROUGE),
         _atk("galerie", "Galerie de rouille", "eruption", 2, 1100, 0.7, 0.3, 0.5, 2.6, "telegraph_terre", "terre", projectileSpeed=300,
              gravity=430, count=3, spread=44, lead=0.8, knockback=210, projectile="colonne", projectileRadius=6,
              warningEffect="eruption_warning_ice", eruptionEffect="burrow_dirt", hitEffect="burrow_dirt", **ROUGE),
         _atk("boule_de_plaques", "Boule de plaques", "shell", 3, 320, 0.65, 0.3, 0.5, 2.6, "telegraph_roule", "roule",
              lungeSpeed=340, bounces=1, duration=1.1, knockback=260),
         _atk("ecailles_de_rouille", "Écailles de rouille", "spread", 1, 1100, 0.55, 0.25, 0.5, 2.4, *CLASSIC,
              projectileSpeed=320, count=5, spread=48, origin=[28, -14], knockback=150, **RIVET, **LENT),
         _atk("ruee_de_pattes", "Ruée des cent pattes", "charge", 2, 460, 0.6, 0.8, 1.0, 3.0, "telegraph_roule", "roule",
              minRange=80, lungeSpeed=340, knockback=260, **ROUGE)],
        [phase("Rouille sèche", 1.0, ["morsure_de_rouille", "galerie", "boule_de_plaques", "ecailles_de_rouille", "ruee_de_pattes"], lightColor=RUST),
         phase("Rouille vive", 0.5, ["morsure_de_rouille", "galerie", "boule_de_plaques", "ecailles_de_rouille", "ruee_de_pattes"],
               1.15, 0.85, "Le Rongefer se hérisse : ses cent pattes s'emballent !", combo=2, lightColor=SLUDGE)],
        RUST, movement="guard", speed=48, chase=1.5, attack_range=170, preferred=60, mult={"melee": 1.2})


def broyeuse():
    return _boss(
        "broyeuse", "La Broyeuse", "LA BROYEUSE, MEULES DU FOND",
        "Une machine à broyer sur chenilles qui a mangé son mécanicien : elle aspire ce qui passe vers ses meules, "
        "l'enferme dans une ronde de copeaux et crache de la mitraille.", [60, 44], 46,
        [_atk("broyage", "Broyage", "melee", 3, 60, 0.55, 0.3, 0.7, 1.8, *CLASSIC, knockback=260, **LENT),
         _atk("grande_aspiration_broyeuse", "Aspiration des meules", "vortex", 1, 260, 0.75, 1.8, 0.8, 3.6, "telegraph_avale",
              "avale", minRange=40, pull=140, duration=1.8, knockback=230),
         _atk("mitraille", "Mitraille", "arc", 1, 1100, 0.55, 0.25, 0.5, 2.4, "telegraph_crache", "crache",
              projectileSpeed=340, gravity=520, count=5, spread=40, lead=0.8, origin=[30, -18], knockback=150, **BILLE, **CHAUD),
         _atk("ronde_de_copeaux", "Ronde de copeaux", "orbit", 1, 120, 0.75, 2.6, 0.6, 4.0, "telegraph_tourne", "tourne",
              count=5, spread=72, radius=80, duration=2.6, knockback=170, **ECROU),
         _atk("cage_de_copeaux", "Cage de copeaux", "cage", 1, 1100, 0.8, 0.2, 0.6, 4.0, "telegraph_tourne", "tourne",
              duration=3.2, radius=110, height=110, knockback=200, projectileSpeed=140, burstInterval=0.4, **RIVET)],
        [phase("Meules lentes", 1.0, ["broyage", "grande_aspiration_broyeuse", "mitraille", "cage_de_copeaux"], lightColor=COPPER),
         phase("Meules folles", 0.5, ["broyage", "grande_aspiration_broyeuse", "mitraille", "ronde_de_copeaux", "cage_de_copeaux"],
               1.15, 0.85, "La Broyeuse s'emballe : les copeaux volent !", combo=2, lightColor=RUST)],
        COPPER, movement="guard", speed=36, chase=1.5, attack_range=170, preferred=60, mult={"charge_shot": 1.2})


CHAMPIONS = [vanne_mere, chaudronnier, murene_cuivre, etouffoir]
SEIGNEURS = [siphon, grand_piston, manometre, rongefer, broyeuse]


def boss():
    """Les neuf fiches, champions puis seigneurs (la région est posée par outremonde.py)."""
    return [f() for f in CHAMPIONS + SEIGNEURS]
