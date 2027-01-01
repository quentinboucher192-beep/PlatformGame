"""1er janvier : douze créatures de plus au Cœur de l'Outremonde (vingt en tout avec les huit de la 2.193), pour que la dernière
région compte autant d'espèces que les autres.

Appelé par tools/contentgen/outremonde.py (main, la liste du Cœur) : `faune()` rend leurs douze fiches, avant la passe des
créatures dures (outremonde_durcir.durcir : tirs plus rapides, plus agressives) et celle des créatures vives
(outremonde_creatures_vives.vivifier). Chacune a deux attaques, l'une de loin, l'autre au corps à corps, et son effet propre,
posé ici : le poison du sang noué, la paralysie du battement, le ralentissement des fils qui collent, la brûlure de la fièvre.
Leurs planches : tools/assetgen/characters/outremonde_<id>.py (kit om_kit_coeur, la classe Petite) ; elles sont posées par
tools/levelgen/outremonde_coeur.py (SOL, RACINE, AIR).

Au sol :
  tressin    le Tressin : un bout de tresse vivant, qui rampe ; il fouette (ça colle) et crache un fil ;
  grumelle   la Grumelle : un grumeau de sang qui saute et retombe (le choc paralyse), crache de la glu ;
  battoir    le Battoir : un petit cœur sur deux pattes ; il frappe le sol (paralyse), son pouls part en anneau ;
  ganglion   le Ganglion : un nodule de pierre chair sur six pattes ; il mord (poison) et crache des spores ;
  fuselle    la Fuselle : un fuseau qui roule sur lui-même ; il fonce sur Nova et lance des perles ;
  cordelle   la Cordelle : un serpent de corde ; il se détend sur Nova (poison) et lance une goutte en cloche.
Fixe :
  saignee    la Saignée : une plaie de pierre chair dans le sol ; elle fait jaillir le sang (brûle) et pique qui s'approche.
Dans les airs :
  plaquette  la Plaquette : un disque de sang qui plane ; il pique droit sur Nova (paralyse) et tire en éventail ;
  globuline  la Globuline : une bulle de sang ; son nuage empoisonne, elle cogne ;
  effilure   l'Effilure : une touffe de fils effilochés ; ses fils tournent en spirale (ralentit), elle fouette ;
  batteline  la Batteline : une chauve-souris dont le corps est un cœur ; elle pique (poison) et fait pleuvoir des gouttes ;
  bouclette  la Bouclette : une boucle de fil qui vole ; ses perles la suivent, elle se jette sur Nova (ralentit).
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy  # noqa: E402

ORCHID, SANG, OR = "#e070ff", "#ff6a8a", "#ffd86a"
FIL = dict(projectile="fil_coeur", projectileRadius=4, hitEffect="hit_spark", sound="sounds/spore_spit.wav")
PERLE = dict(projectile="perle_huit", projectileRadius=5, hitEffect="hit_spark", sound="sounds/inhale.wav")
GOUTTE = dict(projectile="goutte_coeur", projectileRadius=4, hitEffect="spores", sound="sounds/spore_spit.wav")
GLU = dict(projectile="sticky_glob", projectileRadius=5, hitEffect="splash_water", sound="sounds/spore_spit.wav")
SPORE = dict(projectile="spore", projectileRadius=4, hitEffect="spores", sound="sounds/spore_spit.wav")
JAILLI = dict(projectile="goutte_coeur", projectileRadius=5, warningEffect="eruption_warning_spore", eruptionEffect="spores",
              hitEffect="spores")
POISON = dict(poison=4.0)
BRULE = dict(burn=1.8)
LENT = dict(slow=0.55, slowDuration=1.4)


def choc(s=0.4):
    return dict(stun=s)


def energy(chance):
    return {"type": "energy_orb", "chance": chance}


def health(chance):
    return {"type": "health_orb", "chance": chance}


def _faune(d):
    d["outremonde"] = "coeur"
    return d


def faune():
    return [_faune(d) for d in [
        # ------------------------------------------------------------------------------------------------ au sol
        enemy("tressin", "Tressin",
              "Un bout de tresse tombé du Cœur, qui rampe comme un ver : il fouette de sa tête nouée (ses fils collent) et "
              "crache un fil de loin.",
              "ground", [16, 10], 4,
              [_atk("fil_crache", "Fil craché", "projectile", 1, 150, 0.55, 0.2, 0.5, 2.2, *CLASSIC, projectileSpeed=200,
                    origin=[9, -5], knockback=130, **FIL, **LENT),
               _atk("coup_de_tresse", "Coup de tresse", "lunge", 1, 60, 0.5, 0.3, 0.5, 2.4, "telegraph_fouet", "fouet",
                    lungeSpeed=300, knockback=180, **LENT)],
              speed=40, chase=1.5, knockback=0.3, detect=170, attack_range=140, lose=250, preferred=60, score=150,
              drops=[energy(0.35)], light=ORCHID, radius=22),
        enemy("grumelle", "Grumelle",
              "Un grumeau de sang caillé qui saute de dalle en dalle : elle retombe de tout son poids (le choc paralyse) et "
              "crache une glu qui colle.",
              "ground", [14, 12], 4,
              [_atk("glu_crachee", "Glu crachée", "arc", 1, 130, 0.55, 0.2, 0.5, 2.4, *CLASSIC, minRange=24,
                    projectileSpeed=160, gravity=520, count=1, spread=0, lead=0, origin=[9, -8], knockback=150,
                    **GLU, **LENT),
               _atk("chute_de_grumeau", "Chute de grumeau", "leap", 1, 110, 0.5, 0.6, 0.5, 2.8, "telegraph_saut", "saut",
                    minRange=20, lead=0.5, leapTime=0.6, knockback=200, **choc(0.35))],
              movement="hop", hop=220, speed=42, chase=1.4, knockback=0.2, detect=170, attack_range=116, lose=250,
              score=150, drops=[energy(0.35)], light=SANG, radius=22),
        enemy("battoir", "Battoir",
              "Un petit cœur de pierre chair sur deux pattes courtes : il frappe le sol à chaque battement (le choc "
              "paralyse), et son pouls part en anneau.",
              "heavy", [18, 18], 6,
              [_atk("pouls_du_battoir", "Pouls", "ring", 1, 140, 0.8, 1.0, 0.8, 3.2, *CLASSIC, projectileSpeed=150,
                    radius=130, spread=80, knockback=170, sound="sounds/golem_slam.wav"),
               _atk("coup_de_battoir", "Coup de battoir", "slam", 1, 80, 0.6, 0.3, 0.8, 2.6, "telegraph_frappe", "frappe",
                    projectileSpeed=180, knockback=220, sound="sounds/golem_slam.wav", **choc(0.4))],
              speed=22, chase=1.3, contact=1, knockback=0.8, detect=170, attack_range=130, lose=250, preferred=60,
              mult={"ground_pound": 1.5}, score=210, drops=[health(0.3), energy(0.4)], light=ORCHID, radius=30),
        enemy("ganglion", "Ganglion",
              "Un nodule de pierre chair sur six pattes fines : il court vers toi, mord (le sang noué empoisonne) et crache "
              "une poignée de spores.",
              "ground", [16, 12], 5,
              [_atk("spores_du_ganglion", "Spores", "spread", 1, 150, 0.6, 0.25, 0.5, 2.6, *CLASSIC, projectileSpeed=200,
                    count=3, spread=30, origin=[8, -6], knockback=130, **SPORE, **POISON),
               _atk("morsure_du_ganglion", "Morsure", "melee", 1, 24, 0.4, 0.15, 0.45, 1.4, "telegraph_morsure", "morsure",
                    knockback=160, **POISON)],
              speed=48, chase=1.6, knockback=0.3, detect=170, attack_range=140, lose=250, preferred=40, score=160,
              drops=[energy(0.35)], light=ORCHID, radius=22),
        enemy("fuselle", "Fuselle",
              "Un fuseau de tisserand qui roule sur lui-même, du fil d'or plein le ventre : il fonce droit sur toi et "
              "lance des perles.",
              "ground", [18, 12], 5,
              [_atk("perles_lancees", "Perles lancées", "projectile", 1, 160, 0.55, 0.2, 0.5, 2.4, *CLASSIC,
                    projectileSpeed=210, origin=[10, -6], knockback=140, **PERLE, **choc(0.3)),
               _atk("fuseau_fou", "Fuseau fou", "charge", 1, 120, 0.6, 0.9, 0.8, 2.8, "telegraph_roule", "roule",
                    minRange=26, lungeSpeed=240, knockback=200, sound="sounds/dash.wav")],
              speed=30, chase=1.5, knockback=0.3, detect=170, attack_range=150, lose=250, preferred=90, score=170,
              drops=[energy(0.35)], light=OR, radius=24),
        enemy("cordelle", "Cordelle",
              "Un serpent de corde de huit brins : il se love, puis se détend d'un coup sur toi (le sang noué "
              "empoisonne), ou lance une goutte en cloche.",
              "ground", [20, 10], 5,
              [_atk("goutte_en_cloche", "Goutte en cloche", "arc", 1, 150, 0.55, 0.2, 0.5, 2.4, *CLASSIC, minRange=24,
                    projectileSpeed=170, gravity=520, count=1, spread=0, lead=0, origin=[10, -8], knockback=140,
                    **GOUTTE, **BRULE),
               _atk("detente", "Détente", "lunge", 1, 80, 0.5, 0.3, 0.5, 2.2, "telegraph_love", "love", lungeSpeed=340,
                    knockback=200, **POISON)],
              speed=36, chase=1.5, knockback=0.3, detect=170, attack_range=140, lose=250, preferred=60, score=170,
              drops=[energy(0.35)], light=SANG, radius=22),
        # ------------------------------------------------------------------------------------------------ fixe
        enemy("saignee", "Saignée",
              "Une plaie de pierre chair ouverte dans le sol : elle fait jaillir un sang brûlant autour d'elle et pique "
              "de ses lèvres qui s'approche trop.",
              "turret", [20, 16], 6,
              [_atk("sang_jailli", "Sang jailli", "eruption", 1, 170, 0.8, 0.3, 0.6, 3.2, *CLASSIC, projectileSpeed=260,
                    gravity=430, count=3, spread=40, lead=0.6, knockback=170, **JAILLI, **BRULE),
               _atk("levres_de_la_plaie", "Lèvres de la plaie", "melee", 1, 30, 0.45, 0.2, 0.5, 1.6, "telegraph_pique",
                    "pique", knockback=180, **POISON)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=180, attack_range=170,
              lose=240, preferred=0, score=200, drops=[energy(0.4)], light=SANG, radius=28),
        # ------------------------------------------------------------------------------------------------ dans les airs
        enemy("plaquette", "Plaquette",
              "Un disque de sang qui plane au-dessus du Cœur : il tire un éventail d'éclats et pique droit sur toi (le choc "
              "paralyse).",
              "flying", [16, 10], 4,
              [_atk("eclats_de_plaquette", "Éclats", "spread", 1, 170, 0.6, 0.25, 0.5, 2.6, *CLASSIC, projectileSpeed=200,
                    count=3, spread=30, origin=[8, -2], knockback=130, **GOUTTE),
               _atk("pique_de_plaquette", "Piqué", "dive", 1, 180, 0.55, 0.5, 0.6, 2.6, "telegraph_pique", "pique",
                    lungeSpeed=360, count=1, radius=40, lead=0.4, knockback=200, **choc(0.35))],
              flying=True, movement="fly", reaction="keepDistance", speed=54, chase=1.2, knockback=0.5, detect=210,
              attack_range=170, lose=270, preferred=100, score=170, drops=[energy(0.3)], light=SANG, radius=24),
        enemy("globuline", "Globuline",
              "Une bulle de sang noir qui flotte en tremblant : elle crache un nuage qui empoisonne, puis vient cogner.",
              "flying", [14, 14], 4,
              [_atk("nuage_de_globuline", "Nuage", "cloud_shot", 1, 170, 0.6, 0.25, 0.6, 3.0, *CLASSIC,
                    projectile="spore_big", projectileSpeed=200, gravity=300, count=1, spread=0, lead=0.6, radius=34,
                    duration=2.8, look="ash", projectileRadius=5, origin=[0, -2], knockback=120, hitEffect="slam_dust",
                    **POISON),
               _atk("coup_de_bulle", "Coup de bulle", "lunge", 1, 60, 0.5, 0.3, 0.5, 2.2, "telegraph_cogne", "cogne",
                    lungeSpeed=300, knockback=180, **POISON)],
              flying=True, movement="fly", reaction="chase", speed=44, chase=1.3, knockback=0.5, detect=200,
              attack_range=160, lose=260, preferred=70, score=160, drops=[energy(0.3)], light=SANG, radius=22),
        enemy("effilure", "Effilure",
              "Une touffe de fils effilochés qui flotte comme une méduse : ses fils tournent en spirale autour d'elle (ils "
              "collent) et elle fouette ce qui passe.",
              "flying", [16, 18], 4,
              [_atk("fils_en_spirale", "Fils en spirale", "spiral", 1, 160, 0.7, 1.2, 0.6, 3.2, *CLASSIC,
                    projectileSpeed=170, arms=3, spread=18, burstInterval=0.18, duration=1.2, knockback=120, **FIL, **LENT),
               _atk("fouet_d_effilure", "Fouet", "melee", 1, 30, 0.45, 0.2, 0.5, 1.6, "telegraph_fouet", "fouet",
                    knockback=170, **LENT)],
              flying=True, movement="fly", reaction="chase", speed=46, chase=1.3, knockback=0.5, detect=200,
              attack_range=150, lose=260, preferred=60, score=170, drops=[energy(0.3)], light=ORCHID, radius=24),
        enemy("batteline", "Batteline",
              "Une chauve-souris dont le corps est un petit cœur qui bat : elle fait pleuvoir des gouttes brûlantes et "
              "pique sur toi (le sang noué empoisonne).",
              "flying", [20, 12], 4,
              [_atk("gouttes_de_batteline", "Gouttes", "rain", 1, 180, 0.65, 0.3, 0.5, 3.0, *CLASSIC, projectileSpeed=220,
                    count=4, spread=36, lead=0.6, rainHeight=90, knockback=120, warningEffect="eruption_warning_spore",
                    **GOUTTE, **BRULE),
               _atk("pique_de_batteline", "Piqué", "dive", 1, 200, 0.55, 0.5, 0.6, 2.6, "telegraph_pique", "pique",
                    lungeSpeed=380, count=1, radius=40, lead=0.4, knockback=200, **POISON)],
              flying=True, movement="fly", reaction="keepDistance", speed=60, chase=1.3, knockback=0.5, detect=220,
              attack_range=180, lose=280, preferred=100, score=180, drops=[energy(0.3)], light=SANG, radius=24),
        enemy("bouclette", "Bouclette",
              "Une boucle de fil d'or qui vole en se tordant : ses perles la suivent et te suivent, puis elle se jette sur "
              "toi pour t'enrouler (ça ralentit).",
              "flying", [14, 14], 4,
              [_atk("perles_qui_suivent", "Perles qui suivent", "projectile", 1, 180, 0.6, 0.3, 0.6, 3.2, *CLASSIC,
                    projectileSpeed=130, count=2, spread=30, homing=2.0, homingTime=2.2, origin=[0, -4], knockback=130,
                    **PERLE),
               _atk("enroulement", "Enroulement", "lunge", 1, 70, 0.5, 0.3, 0.5, 2.2, "telegraph_boucle", "boucle",
                    lungeSpeed=320, knockback=180, **LENT)],
              flying=True, movement="fly", reaction="chase", speed=50, chase=1.3, knockback=0.5, detect=210,
              attack_range=170, lose=270, preferred=70, score=170, drops=[energy(0.3)], light=OR, radius=22),
    ]]
