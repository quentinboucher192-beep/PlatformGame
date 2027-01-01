"""La Forge noyée, seconde vague : onze créatures ordinaires de plus (vingt en tout avec les neuf d'avant et la Scorielle).

Chacune a deux attaques, l'une de près, l'autre de loin (aucune ne marche sans tirer : le bond automatique des
créatures qui ne font que mordre, outremonde_creatures_vives.py, ne s'y ajoute pas). Les passes de outremonde.py s'y
appliquent comme à toute créature de la Forge : la brûlure (outremonde_durcir.py), un cœur de plus au corps à corps, des
tirs encore plus vifs (outremonde_creatures_vives.py). Leurs tirs partent déjà vite (260 à 340 px/s) : le joueur trouvait
ceux des créatures trop lents.

Trois vivent dans la lave, là où rien ne vivait : la Bouillonne, la Nagefonte et le Braisillon volent, et le moteur ne
brûle que ce qui marche (game/gameplay/entities/HazardEntities.cpp) ; tools/levelgen/outremonde_forge.py les pose dans les
salles noyées, sous la surface, que Nova traverse en combinaison.
Leurs planches : tools/assetgen/characters/outremonde_<id>.py (kit om_kit_forge2)."""
from bosses import _atk
from drakonys import CLASSIC, enemy

SLAG = "#ff7a3a"
ENERGIE = [{"type": "energy_orb", "chance": 0.3}]
ETINCELLE = dict(projectile="etincelle_fer", gravity=0, projectileRadius=4, hitEffect="hit_spark",
                 sound="sounds/shield_block.wav")
FONTE = dict(projectile="goutte_fonte", projectileRadius=5, hitEffect="fire_burst", sound="sounds/spore_spit.wav")
BRAISE = dict(projectile="ember", gravity=0, projectileRadius=4, hitEffect="fire_burst", sound="sounds/fireball.wav")

# Dans l'ordre où la Forge les montre : les trois de la lave d'abord (outremonde_forge.py, LAVE_VIVE), puis celles des îles.
LAVE_VIVE = ["bouillonne", "nagefonte", "braisillon"]
ILES = ["fondelle", "machelot", "enclumot", "rivelame", "coquefer", "tuyaulin"]
AIRS = ["cendreuse", "crochetier"]


def _c(id, name, desc, family, size, hp, attacks, light=SLAG, **kw):
    return enemy(id, name, desc, family, size, hp, attacks, light=light, radius=24, drops=list(ENERGIE), **kw)


def bouillonne():
    return _c("bouillonne", "Bouillonne",
              "Une bulle de lave qui ne crève jamais : elle monte du fond, gonfle, éclate en gouttes tout autour d'elle et "
              "se reforme aussitôt. Sous la surface, elle te suit.",
              "flying", [22, 22], 4,
              [_atk("eclatement", "Éclatement", "ring", 1, 110, 0.8, 0.9, 0.6, 2.2, *CLASSIC, projectileSpeed=260,
                    radius=110, spread=80, knockback=170, burn=1.2, sound="sounds/lava_bubble.wav"),
               _atk("crachat_de_bulle", "Crachat de bulle", "arc", 1, 240, 0.6, 0.2, 0.5, 2.4, "telegraph_crachat",
                    "crachat", projectileSpeed=280, gravity=520, count=2, spread=18, origin=[0, -8], **FONTE)],
              flying=True, movement="fly", reaction="chase", speed=58, chase=1.2, knockback=0.5, detect=200,
              attack_range=200, lose=280, preferred=70, score=170)


def nagefonte():
    return _c("nagefonte", "Nagefonte",
              "Une anguille de fonte qui nage dans la lave comme dans l'eau. Elle mord en passant, puis crache sa scorie "
              "de loin.",
              "flying", [40, 16], 5,
              [_atk("morsure_de_fonte", "Morsure de fonte", "lunge", 2, 120, 0.55, 0.4, 0.6, 2.0, *CLASSIC,
                    lungeSpeed=360, minRange=0, lead=0.6, knockback=220, burn=1.2, sound="sounds/dash.wav"),
               _atk("crachat_de_scorie", "Crachat de scorie", "spread", 1, 280, 0.6, 0.2, 0.5, 2.6, "telegraph_crachat",
                    "crachat", projectile="larme_scorie", projectileSpeed=320, gravity=0, count=3, spread=20,
                    projectileRadius=5, origin=[20, -4], hitEffect="fire_burst", sound="sounds/spore_spit.wav")],
              flying=True, movement="fly", reaction="chase", speed=86, chase=1.3, knockback=0.6, detect=220,
              attack_range=260, lose=300, preferred=60, score=200)


def braisillon():
    return _c("braisillon", "Braisillon",
              "Un papillon de braise aux ailes de cendre fine. Il vole en essaim au ras de la lave et lâche ses étincelles "
              "en éventail, puis pique.",
              "flying", [20, 18], 3,
              [_atk("volee_de_braises", "Volée de braises", "spread", 1, 260, 0.5, 0.2, 0.45, 2.0, *CLASSIC,
                    projectileSpeed=320, count=3, spread=26, origin=[6, -6], burn=1.2, **BRAISE),
               _atk("pique_de_braise", "Piqué de braise", "dive", 1, 110, 0.7, 0.2, 0.5, 2.6, "telegraph_pique", "pique",
                    lungeSpeed=460, count=1, radius=50, lead=0.5, knockback=160, sound="sounds/dash.wav")],
              flying=True, movement="fly", reaction="keepDistance", speed=90, chase=1.2, knockback=0.4, detect=210,
              attack_range=240, lose=280, preferred=100, score=140)


def fondelle():
    return _c("fondelle", "Fondelle",
              "Une limace de fonte encore molle, qui coule sur le sol plus qu'elle ne rampe. Elle mord brûlant et crache "
              "des gouttes qui retombent où tu vas.",
              "ground", [30, 14], 5,
              [_atk("morsure_brulante", "Morsure brûlante", "melee", 1, 28, 0.5, 0.2, 0.6, 1.6, *CLASSIC,
                    knockback=170, burn=1.2, sound="sounds/fireball.wav"),
               _atk("crachat_de_fonte", "Crachat de fonte", "arc", 1, 220, 0.6, 0.2, 0.5, 2.4, "telegraph_crachat",
                    "crachat", projectileSpeed=270, gravity=560, count=2, spread=16, origin=[12, -10], **FONTE)],
              speed=26, chase=1.5, knockback=0.3, detect=170, attack_range=200, lose=240, preferred=60, score=120)


def machelot():
    return _c("machelot", "Mâchelot",
              "Une mâchoire de mâchefer sur deux pattes courtes. Elle bondit mâchoire ouverte, et ce qu'elle serre reste "
              "étourdi ; de loin, elle recrache ses scories.",
              "ground", [26, 22], 5,
              [_atk("machee", "Mâchée", "lunge", 2, 90, 0.55, 0.35, 0.7, 2.0, *CLASSIC, lungeSpeed=300, minRange=0,
                    lead=0.6, knockback=220, stun=0.35, sound="sounds/story_stone.wav"),
               _atk("crachat_de_machefer", "Crachat de mâchefer", "spread", 1, 240, 0.6, 0.2, 0.5, 2.6,
                    "telegraph_crachat", "crachat", projectile="rock", projectileSpeed=300, gravity=0, count=3,
                    spread=22, projectileRadius=5, origin=[12, -12], hitEffect="slam_dust",
                    sound="sounds/story_stone.wav")],
              speed=40, chase=1.5, knockback=0.5, detect=180, attack_range=220, lose=250, preferred=70, score=150)


def enclumot():
    return _c("enclumot", "Enclumot",
              "Une petite enclume à pattes, lourde comme un homme. Elle frappe le sol de tout son poids et l'onde file "
              "jusqu'à toi.",
              "heavy", [30, 24], 8,
              [_atk("coup_d_enclume", "Coup d'enclume", "melee", 2, 34, 0.6, 0.2, 0.8, 2.0, *CLASSIC, knockback=260,
                    sound="sounds/golem_slam.wav"),
               _atk("onde_d_enclume", "Onde d'enclume", "slam", 2, 110, 0.8, 0.3, 0.7, 2.4, "telegraph_onde", "onde",
                    projectileSpeed=300, knockback=230, stun=0.4, sound="sounds/golem_slam.wav")],
              speed=22, chase=1.3, knockback=0.9, contact=2, detect=170, attack_range=110, lose=240, preferred=50,
              score=230)


def rivelame():
    return _c("rivelame", "Rivelame",
              "Une roue de rivets brûlants qui roule d'une île à l'autre. Elle fonce droit sur toi, puis se cabre et "
              "projette ses rivets.",
              "ground", [24, 24], 4,
              [_atk("ruee_de_rivets", "Ruée de rivets", "charge", 2, 140, 0.6, 0.6, 0.7, 2.2, *CLASSIC, minRange=24,
                    lungeSpeed=320, lead=0.5, knockback=240, sound="sounds/dash.wav"),
               _atk("rivets", "Rivets", "spread", 1, 260, 0.55, 0.2, 0.5, 2.4, "telegraph_rivets", "rivets",
                    projectileSpeed=340, count=4, spread=40, origin=[0, -14], burn=1.2, **ETINCELLE)],
              speed=44, chase=1.6, knockback=0.5, detect=190, attack_range=240, lose=260, preferred=80, score=160)


def coquefer():
    return _c("coquefer", "Coquefer",
              "Un crabe sous une carapace de fonte rivetée. Il pince fort, puis se ferme et roule sur toi : frappe-le "
              "quand il se rouvre.",
              "heavy", [32, 20], 7,
              [_atk("pince_de_fer", "Pince de fer", "melee", 2, 30, 0.5, 0.2, 0.7, 1.8, *CLASSIC, knockback=220,
                    sound="sounds/shield_block.wav"),
               _atk("carapace_roulante", "Carapace roulante", "shell", 2, 240, 0.8, 0.3, 0.5, 3.0, "telegraph_carapace",
                    "carapace", lungeSpeed=330, bounces=1, duration=1.0, vulnerability=1.5, armor=0.35,
                    knockback=240, burn=1.2, sound="sounds/dash.wav")],
              speed=30, chase=1.4, knockback=0.8, contact=2, detect=180, attack_range=220, lose=250, preferred=50,
              score=210)


def tuyaulin():
    return _c("tuyaulin", "Tuyaulin",
              "Un tuyau de soufflerie qui a pris racine dans la scorie. Il crache sa braise en rafales et fait jaillir "
              "la fonte sous tes pieds.",
              "turret", [24, 34], 6,
              [_atk("jet_de_braise", "Jet de braise", "spread", 1, 300, 0.55, 0.3, 0.5, 2.0, *CLASSIC,
                    projectileSpeed=340, count=2, spread=12, bursts=2, burstInterval=0.3, origin=[8, -30], **BRAISE),
               _atk("jaillissement", "Jaillissement", "eruption", 1, 220, 0.8, 0.3, 0.5, 2.6, "telegraph_jaillissement",
                    "jaillissement", minRange=24, projectileSpeed=300, gravity=260, count=1, spread=0, lead=0.3,
                    projectileRadius=5, knockback=180, projectile="magma_glob", warningEffect="eruption_warning_fire",
                    eruptionEffect="eruption_fire", hitEffect="fire_burst", burn=1.2, sound="sounds/lava_rise.wav")],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=230, attack_range=280,
              lose=300, preferred=0, score=190)


def cendreuse():
    return _c("cendreuse", "Cendreuse",
              "Un voile de cendre chaude qui a gardé la forme d'une robe. Son nuage alourdit chaque pas ; son souffle te "
              "pousse vers la lave.",
              "flying", [24, 32], 4,
              [_atk("voile_de_cendre", "Voile de cendre", "cloud_shot", 1, 180, 0.6, 0.25, 0.5, 2.2, *CLASSIC,
                    projectile="magma_glob", projectileSpeed=260, gravity=420, count=1, spread=0, lead=0.6, radius=36,
                    duration=2.6, look="ash", projectileRadius=6, origin=[0, -8], knockback=150,
                    hitEffect="burrow_dirt", slow=0.55, slowDuration=1.6, sound="sounds/spore_spit.wav"),
               _atk("souffle_de_cendre", "Souffle de cendre", "gust", 1, 190, 0.8, 2.0, 0.6, 3.0, "telegraph_souffle",
                    "souffle", pull=110, duration=2.0, burstInterval=0.6, count=1, spread=8, projectileSpeed=90,
                    knockback=150, projectile="ember", projectileRadius=4, hitEffect="fire_burst")],
              flying=True, movement="fly", reaction="keepDistance", speed=54, chase=1.1, knockback=0.5, detect=210,
              attack_range=200, lose=280, preferred=110, score=180, light="#cfc6b0")


def crochetier():
    return _c("crochetier", "Crochetier",
              "Un crochet de levage pendu à sa chaîne, qui vole sans poulie. Il tire vers lui tout ce qui passe, puis "
              "plonge, crochet en avant.",
              "flying", [20, 30], 4,
              [_atk("croc", "Croc", "dive", 2, 110, 0.7, 0.2, 0.45, 2.2, *CLASSIC, lungeSpeed=520, count=1, radius=60,
                    lead=0.5, knockback=200, stun=0.3, sound="sounds/lever.wav"),
               _atk("treuil", "Treuil", "vortex", 1, 170, 0.8, 1.6, 0.7, 3.2, "telegraph_treuil", "treuil",
                    minRange=36, pull=105, duration=1.6, knockback=220, sound="sounds/lever.wav")],
              flying=True, movement="fly", reaction="chase", speed=70, chase=1.2, knockback=0.6, detect=200,
              attack_range=160, lose=260, preferred=90, score=180)


def tous():
    return [f() for f in (bouillonne, nagefonte, braisillon, fondelle, machelot, enclumot, rivelame, coquefer, tuyaulin,
                          cendreuse, crochetier)]
