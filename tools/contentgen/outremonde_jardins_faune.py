"""1er janvier : douze créatures de plus aux Jardins à l'envers (vingt en tout avec les huit d'avant), pour que la région compte
autant d'espèces que les régions ouvertes.

Appelé par tools/contentgen/outremonde.py (ecrire_region « jardins ») : `toutes()` rend leurs douze fiches, qui passent ensuite
par les créatures dures (outremonde_durcir.durcir : tirs plus rapides, plus agressives) et les créatures vives
(outremonde_creatures_vives : les Jardins y sont comptés). Chacune a deux attaques, l'une de loin, l'autre au corps à corps,
et son effet propre, posé ici : le poison des épines et du pollen, la brûlure de la sève acide, le ralentissement de la bave
et de la soie, la paralysie des chocs et des piqûres. Leurs planches : tools/assetgen/characters/outremonde_<id>.py (kit
om_kit_jardins, la classe PetiteJardin) ; elles sont posées par tools/levelgen/outremonde_jardins.py (SOL_2, AIR_2, FIXES_2,
PENDUES_2).

Au sol :
  cocciflore  la Cocciflore : une coccinelle à pois d'orchidée qui marche sur le dos ; elle se retourne d'un bond (le choc
              paralyse) et lance ses pois ;
  bavelle     la Bavelle : une limace de rosée ; sa bave colle (ralentit), ses crachats remontent ;
  taupine     la Taupine : une taupe qui creuse le plafond de terre ; sa motte court sous le sol, elle griffe ;
  ronceline   la Ronceline : une boule de ronce qui roule ; elle fonce (les épines empoisonnent) et lance ses épines ;
  crapaudine  la Crapaudine : un crapaud de mousse ; sa langue claque de loin (elle paralyse), elle saute et retombe ;
  arrosette   l'Arrosette : un arrosoir qui a pris vie ; il arrose vers le haut (la pluie qui monte) et cogne.
Fixes :
  chardonnet  le Chardonnet : un chardon planté dans la terre ; ses aigrettes en éventail, ses épines de près ;
  graineuse   la Graineuse : une cosse mûre ; elle éclate en couronne de graines, et mord.
Pendue au plafond :
  vrillette   la Vrillette : une vrille qui pend des mottes ; elle fouette qui passe dessous, et lâche des baies acides.
Dans les airs :
  frelonne    la Frelonne : une guêpe des serres ; elle pique (paralyse) et tire son dard ;
  lucionne    la Lucionne : une luciole verte ; ses lueurs la suivent et brûlent ;
  papillombre la Papillombre : un papillon de nuit aux ailes de feuilles mortes ; sa poudre ralentit, elle plonge.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy  # noqa: E402

ORCHIDEE = "#e07cff"
PETALES = dict(projectile="petale", projectileRadius=4, hitEffect="spores", sound="sounds/slash.wav")
GOUTTE = dict(projectile="goutte_montante", projectileRadius=4, hitEffect="spores", sound="sounds/slime_split.wav")
GRAINE = dict(projectile="graine_lourde", projectileRadius=5, hitEffect="burrow_dirt", sound="sounds/slime_split.wav")
EPINE = dict(projectile="epine_vive", projectileRadius=4, hitEffect="rock_shatter", sound="sounds/enemy_shoot.wav")
POLLEN = dict(projectile="pollen_dore", projectileRadius=5, hitEffect="spores", sound="sounds/poison_hit.wav")
SOIE = dict(projectile="fil_de_soie", projectileRadius=4, hitEffect="spores", sound="sounds/spiral.wav")
BAIE = dict(projectile="baie_acide", projectileRadius=5, hitEffect="spores", sound="sounds/poison_hit.wav")
POISON = dict(poison=4.0)
BRULE = dict(burn=1.8)
LENT = dict(slow=0.55, slowDuration=1.4)


def choc(s=0.4):
    return dict(stun=s)


def energy(chance):
    return {"type": "energy_orb", "chance": chance}


def health(chance):
    return {"type": "health_orb", "chance": chance}


def sounds(death="enemy_death", alert="enemy_alert", hurt="enemy_hurt"):
    return {"hurt": f"sounds/{hurt}.wav", "death": f"sounds/{death}.wav", "alert": f"sounds/{alert}.wav"}


def toutes():
    return [
        enemy("cocciflore", "Cocciflore",
              "Une coccinelle à pois d'orchidée qui marche sur le dos, pattes en l'air : elle se retourne d'un bond et "
              "retombe sur toi (le choc paralyse), et lance ses pois comme des graines.",
              "ground", [16, 12], 5,
              [_atk("pois_lances", "Pois lancés", "arc", 1, 130, 0.55, 0.2, 0.5, 2.4, *CLASSIC, minRange=24,
                    projectileSpeed=170, gravity=520, count=2, spread=14, lead=0, origin=[8, -9], knockback=150, **GRAINE),
               _atk("culbute", "Culbute", "leap", 1, 110, 0.5, 0.6, 0.5, 2.8, "telegraph_culbute", "culbute",
                    minRange=20, lead=0.5, leapTime=0.6, knockback=200, **choc(0.35))],
              movement="hop", hop=220, speed=40, chase=1.4, knockback=0.3, detect=170, attack_range=126, lose=250,
              score=160, drops=[energy(0.35)], light=ORCHIDEE, radius=22),
        enemy("bavelle", "Bavelle",
              "Une limace de rosée, translucide et lente : sa bave colle aux pieds (tu ralentis) et ses crachats "
              "tombent vers le haut.",
              "ground", [20, 10], 6,
              [_atk("crachat_montant", "Crachat montant", "spread", 1, 150, 0.6, 0.2, 0.6, 2.6, *CLASSIC, minRange=20,
                    projectileSpeed=170, count=3, spread=16, origin=[14, -5], gravity=-260, knockback=140, **GOUTTE, **LENT),
               _atk("bave_collante", "Bave collante", "melee", 1, 24, 0.4, 0.2, 0.6, 1.6, "telegraph_bave", "bave",
                    knockback=160, **LENT)],
              reaction="keepDistance", speed=22, chase=1.2, knockback=0.5, detect=180, attack_range=146, lose=240,
              preferred=80, score=190, drops=[energy(0.4), health(0.2)], light="#9ff0ff", radius=24,
              sounds=sounds(death="slime_split")),
        enemy("taupine", "Taupine",
              "Une taupe de velours qui creuse la terre pendue au plafond : sa motte court sous le sol jusqu'à toi et "
              "éclate, et ses griffes en pelle fouillent.",
              "ground", [18, 12], 6,
              [_atk("motte_courante", "Motte courante", "tracker", 1, 200, 0.7, 0.2, 0.6, 3.0, *CLASSIC,
                    projectile="graine_lourde", projectileSpeed=160, duration=1.8, radius=10, height=30,
                    hitEffect="burrow_dirt", knockback=170),
               _atk("griffes_en_pelle", "Griffes en pelle", "melee", 1, 24, 0.4, 0.2, 0.5, 1.5, "telegraph_griffes",
                    "griffes", knockback=180, **POISON)],
              speed=34, chase=1.5, knockback=0.5, detect=180, attack_range=196, lose=250, score=190,
              drops=[energy(0.4), health(0.15)], light=ORCHIDEE, radius=22, sounds=sounds(death="burrow")),
        enemy("ronceline", "Ronceline",
              "Une boule de ronce qui roule au vent à l'envers : elle fonce sur toi (ses épines empoisonnent) et "
              "lance des épines en s'arrêtant.",
              "ground", [16, 16], 5,
              [_atk("epines_jetees", "Épines jetées", "spread", 1, 140, 0.5, 0.2, 0.5, 2.4, *CLASSIC, minRange=30,
                    projectileSpeed=180, count=3, spread=22, origin=[8, -8], knockback=130, **EPINE),
               _atk("roule_ronce", "Roule-ronce", "charge", 1, 150, 0.6, 0.9, 0.8, 2.6, "telegraph_roule", "roule",
                    minRange=28, lungeSpeed=280, knockback=220, **POISON)],
              speed=48, chase=1.6, knockback=0.3, detect=180, attack_range=146, lose=250, score=180,
              drops=[energy(0.35)], light="#d8608e", radius=22),
        enemy("crapaudine", "Crapaudine",
              "Un crapaud couvert de mousse qui dort sous les feuilles : sa langue claque de loin (elle paralyse), et "
              "il saute sur toi pour retomber de tout son poids.",
              "ground", [20, 14], 7,
              [_atk("langue_collante", "Langue collante", "lunge", 1, 90, 0.5, 0.3, 0.6, 2.2, *CLASSIC, minRange=0,
                    lungeSpeed=300, knockback=180, **choc(0.4)),
               _atk("saut_du_crapaud", "Saut du crapaud", "leap", 1, 130, 0.55, 0.6, 0.5, 2.8, "telegraph_saut", "saut",
                    minRange=30, lead=0.5, leapTime=0.65, knockback=220, **choc(0.35))],
              movement="hop", hop=240, speed=30, chase=1.4, knockback=0.6, detect=180, attack_range=126, lose=250,
              score=200, drops=[energy(0.4), health(0.2)], light="#7cf0a8", radius=24),
        enemy("arrosette", "Arrosette",
              "Un vieil arrosoir de fer-blanc qui a pris vie et marche sur son fond : il arrose vers le haut, la pluie "
              "qui monte retombe sur toi, et il cogne de son anse.",
              "ground", [18, 16], 6,
              [_atk("arrosage_montant", "Arrosage montant", "spread", 1, 150, 0.6, 0.25, 0.6, 2.6, *CLASSIC,
                    minRange=20, projectileSpeed=180, count=4, spread=24, origin=[12, -12], gravity=-280,
                    knockback=140, **GOUTTE),
               _atk("coup_d_anse", "Coup d'anse", "melee", 1, 26, 0.4, 0.2, 0.5, 1.5, "telegraph_anse", "anse",
                    knockback=200, **choc(0.3))],
              speed=30, chase=1.4, knockback=0.6, detect=180, attack_range=146, lose=240, score=190,
              drops=[energy(0.4), health(0.2)], light="#9ff0ff", radius=22, sounds=sounds(hurt="shield_block")),
        enemy("chardonnet", "Chardonnet",
              "Un chardon planté dans la terre, sa tête violette hérissée : il lâche ses aigrettes en éventail, et "
              "ses feuilles épineuses piquent qui s'approche (le poison).",
              "turret", [16, 22], 6,
              [_atk("aigrettes", "Aigrettes", "spread", 1, 180, 0.6, 0.25, 0.6, 2.4, *CLASSIC, minRange=0,
                    projectileSpeed=180, count=5, spread=40, origin=[0, -18], knockback=130, **PETALES),
               _atk("feuilles_epineuses", "Feuilles épineuses", "melee", 1, 30, 0.45, 0.2, 0.6, 1.6, "telegraph_epines",
                    "epines", knockback=190, **POISON)],
              movement="stationary", speed=0, chase=1.0, knockback=1.0, detect=200, attack_range=176, lose=260,
              score=180, drops=[energy(0.4)], light="#a848c8", radius=22),
        enemy("graineuse", "Graineuse",
              "Une cosse mûre grosse comme un tonneau, plantée la tête en bas : elle éclate en une couronne de "
              "graines, et sa fente mord qui la touche.",
              "turret", [18, 18], 7,
              [_atk("couronne_de_graines", "Couronne de graines", "ring", 1, 140, 0.7, 1.0, 0.6, 3.2, *CLASSIC,
                    projectileSpeed=180, radius=150, spread=70, knockback=150, **GRAINE),
               _atk("fente_mordante", "Fente mordante", "melee", 1, 28, 0.45, 0.2, 0.6, 1.6, "telegraph_fente", "fente",
                    knockback=190, **POISON)],
              movement="stationary", speed=0, chase=1.0, knockback=1.0, detect=190, attack_range=136, lose=260,
              score=190, drops=[energy(0.4), health(0.15)], light=ORCHIDEE, radius=22),
        enemy("vrillette", "Vrillette",
              "Une vrille de vigne qui pend des mottes de terre : elle fouette qui passe dessous et lâche sur toi des "
              "baies acides qui brûlent.",
              "turret", [12, 24], 5,
              [_atk("baies_lachees", "Baies lâchées", "arc", 1, 160, 0.55, 0.2, 0.5, 2.4, *CLASSIC, minRange=0,
                    projectileSpeed=150, gravity=520, count=2, spread=12, lead=0, origin=[0, 10], knockback=140,
                    **BAIE, **BRULE),
               _atk("fouet_de_vrille", "Fouet de vrille", "melee", 1, 34, 0.45, 0.25, 0.6, 1.6, "telegraph_fouet",
                    "fouet", knockback=200, **LENT)],
              flying=True, movement="stationary", speed=0, chase=1.0, knockback=1.0, detect=190, attack_range=156,
              lose=260, score=170, drops=[energy(0.35)], light="#7cf0a8", radius=20),
        enemy("frelonne", "Frelonne",
              "Une guêpe des serres, rayée d'ambre et de nuit : elle pique en plongeant (la piqûre paralyse) et tire "
              "son dard de loin.",
              "flying", [16, 12], 4,
              [_atk("dard_tire", "Dard tiré", "projectile", 1, 170, 0.5, 0.2, 0.5, 2.2, *CLASSIC, minRange=30,
                    projectileSpeed=200, count=1, spread=0, origin=[8, 4], knockback=140, **EPINE, **POISON),
               _atk("pique_de_frelonne", "Piqué de frelonne", "dive", 1, 150, 0.5, 0.2, 0.5, 2.6, "telegraph_pique",
                    "pique", lungeSpeed=300, count=1, radius=40, lead=0.5, knockback=180, **choc(0.35))],
              flying=True, movement="fly", speed=52, chase=1.6, knockback=0.2, detect=200, attack_range=166, lose=280,
              preferred=90, score=180, drops=[energy(0.35)], light="#ffc24a", radius=20, sounds=sounds(alert="bat_screech")),
        enemy("lucionne", "Lucionne",
              "Une luciole verte qui clignote entre les feuilles : ses lueurs la suivent et brûlent, et elle fonce "
              "sur toi en s'éteignant.",
              "flying", [12, 12], 4,
              [_atk("lueurs", "Lueurs", "spread", 1, 170, 0.55, 0.2, 0.5, 2.4, *CLASSIC, minRange=30,
                    projectileSpeed=170, count=3, spread=18, origin=[6, 2], knockback=130, **POLLEN, **BRULE),
               _atk("eclair_vert", "Éclair vert", "lunge", 1, 120, 0.45, 0.3, 0.5, 2.2, "telegraph_eclair", "eclair",
                    minRange=0, lungeSpeed=300, knockback=170, **BRULE)],
              flying=True, movement="fly", speed=48, chase=1.5, knockback=0.2, detect=200, attack_range=166, lose=280,
              preferred=90, score=170, drops=[energy(0.4)], light="#b9f5a8", radius=28),
        enemy("papillombre", "Papillombre",
              "Un papillon de nuit aux ailes de feuilles mortes : sa poudre alourdit (tu ralentis) et il plonge sur "
              "toi, ailes fermées.",
              "flying", [20, 14], 5,
              [_atk("poudre_d_ailes", "Poudre d'ailes", "spread", 1, 170, 0.6, 0.25, 0.6, 2.6, *CLASSIC, minRange=20,
                    projectileSpeed=160, count=4, spread=30, origin=[0, 6], knockback=120, **SOIE, **LENT),
               _atk("pique_plie", "Piqué plié", "dive", 1, 150, 0.5, 0.2, 0.5, 2.6, "telegraph_pique", "pique",
                    lungeSpeed=300, count=1, radius=40, lead=0.5, knockback=180, **POISON)],
              flying=True, movement="fly", speed=44, chase=1.5, knockback=0.2, detect=200, attack_range=166, lose=280,
              preferred=90, score=180, drops=[energy(0.35), health(0.1)], light="#c49a6c", radius=20),
    ]


SOL_2 = ("cocciflore", "bavelle", "taupine", "ronceline", "crapaudine", "arrosette")
FIXES_2 = ("chardonnet", "graineuse")
PENDUES_2 = ("vrillette",)
AIR_2 = ("frelonne", "lucionne", "papillombre")
