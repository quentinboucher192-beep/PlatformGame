"""Le Ciel des épaves, seconde vague : douze créatures ordinaires de plus (vingt en tout avec les huit d'avant).

Chacune a deux attaques, l'une de près, l'autre de loin (aucune ne marche sans tirer). Les passes de outremonde.py s'y
appliquent comme à toute créature du Ciel : les tirs plus vifs et l'agressivité (outremonde_durcir.py), puis, comme aux
régions ouvertes, des tirs qui obligent à bouger (outremonde_creatures_vives.py : la région « ciel » y est ajoutée ici, à
l'import, sans toucher la table des autres). Leurs tirs partent déjà vite (280 à 360 px/s) ; leurs effets viennent de leur
nature : le goudron et la rouille empoisonnent, le vent et le filet ralentissent, la poudre et le choc étourdissent, le feu
follet brûle.

Sur le pont (outremonde_ciel.py, SOL2) : le Goudronnier, le Clouquet, le Cordelier, l'Écoutille (un piège qui attend sur le
pont), le Sabordeur, le Bernaclier, le Gabier. Aux postes (POSTE2) : la Cornebrume et le Hublotin. Dans l'air (AIR2) : la
Goélandre, la Grainasse, le Boussolin.
Leurs planches : tools/assetgen/characters/outremonde_<id>.py (kit om_kit_ciel2)."""
from bosses import _atk
from drakonys import CLASSIC, enemy

import outremonde_creatures_vives

outremonde_creatures_vives.OUVERTES.add("ciel")  # le Ciel, prêt à ouvrir : ses créatures aussi vives que celles des régions ouvertes

FOLLET = "#5ff0d8"
ENERGIE = [{"type": "energy_orb", "chance": 0.35}]
GOUDRON = dict(projectile="goutte_goudron", projectileRadius=5, hitEffect="spores", sound="sounds/spore_spit.wav")
CLOU = dict(projectile="clou_rouille", gravity=0, projectileRadius=4, hitEffect="hit_spark", sound="sounds/shield_block.wav")
BOULET = dict(projectile="boulet", gravity=0, projectileRadius=5, hitEffect="rock_shatter", sound="sounds/bomb_explode.wav")
FOLLETS = dict(projectile="feu_follet", gravity=0, projectileRadius=5, hitEffect="hit_spark", sound="sounds/wisp_teleport.wav")
PLUME = dict(projectile="plume_suie", gravity=0, projectileRadius=4, hitEffect="slam_dust", sound="sounds/bat_screech.wav")
RAFALE = dict(projectile="rafale", gravity=0, projectileRadius=5, hitEffect="slam_dust", sound="sounds/inhale.wav")

SOL2 = ["goudronnier", "clouquet", "cordelier", "ecoutille", "sabordeur", "bernaclier", "gabier"]
POSTE2 = ["cornebrume", "hublotin"]
AIR2 = ["goelandre", "grainasse", "boussolin"]


def _c(id, name, desc, family, size, hp, attacks, **kw):
    return enemy(id, name, desc, family, size, hp, attacks, light=FOLLET, radius=24, drops=list(ENERGIE), **kw)


def goudronnier():
    return _c("goudronnier", "Goudronnier",
              "Un seau de goudron renversé qui rampe sur le pont, son pinceau planté dedans. Il te barbouille de près et "
              "lance ses gouttes brûlantes qui collent : le goudron empoisonne.",
              "ground", [24, 18], 5,
              [_atk("coup_de_pinceau", "Coup de pinceau", "melee", 1, 30, 0.5, 0.2, 0.6, 1.6, *CLASSIC, knockback=170,
                    poison=3.0, sound="sounds/slime_split.wav"),
               _atk("goutte_lancee", "Goutte lancée", "arc", 1, 230, 0.6, 0.2, 0.5, 2.4, "telegraph_goutte", "goutte",
                    projectileSpeed=280, gravity=560, count=2, spread=16, origin=[10, -14], poison=3.0, slow=0.6,
                    slowDuration=1.2, **GOUDRON)],
              speed=30, chase=1.5, knockback=0.3, detect=180, attack_range=210, lose=250, preferred=70, score=140)


def clouquet():
    return _c("clouquet", "Clouquet",
              "Une planche de bordage hérissée de clous rouillés, qui marche sur ses clous. Elle se jette sur toi, puis "
              "arrache ses clous et te les lance en éventail.",
              "ground", [26, 16], 4,
              [_atk("planche_jetee", "Planche jetée", "lunge", 2, 100, 0.55, 0.35, 0.7, 2.0, *CLASSIC, lungeSpeed=320,
                    minRange=0, lead=0.6, knockback=220, sound="sounds/story_stone.wav"),
               _atk("clous_arraches", "Clous arrachés", "spread", 1, 260, 0.55, 0.2, 0.5, 2.4, "telegraph_clous", "clous",
                    projectileSpeed=340, count=4, spread=40, origin=[0, -12], poison=2.5, **CLOU)],
              speed=42, chase=1.6, knockback=0.5, detect=190, attack_range=240, lose=260, preferred=80, score=160)


def cordelier():
    return _c("cordelier", "Cordelier",
              "Un bout de cordage qui ondule sur le pont comme un serpent, un nœud pour tête. Il mord en se détendant, et "
              "de loin il jette sa boucle qui te ramène à lui.",
              "ground", [30, 12], 4,
              [_atk("morsure_de_noeud", "Morsure de nœud", "lunge", 1, 110, 0.5, 0.35, 0.6, 1.8, *CLASSIC,
                    lungeSpeed=340, minRange=0, lead=0.6, knockback=200, sound="sounds/dash.wav"),
               _atk("boucle_jetee", "Boucle jetée", "vortex", 0, 180, 0.7, 0.2, 0.7, 4.5, "telegraph_boucle", "boucle",
                    pull=90, duration=1.4, knockback=0, slow=0.6, slowDuration=1.2, sound="sounds/story_chain.wav")],
              speed=40, chase=1.5, knockback=0.3, detect=190, attack_range=180, lose=250, preferred=60, score=150)


def ecoutille():
    return _c("ecoutille", "Écoutille",
              "Une trappe de pont qui n'est pas une trappe. Elle attend, fermée, que tu passes dessus, puis claque ses "
              "battants sur toi ; de loin, elle crache ce qu'elle a avalé.",
              "turret", [28, 12], 6,
              [_atk("claquement", "Claquement", "melee", 2, 40, 0.45, 0.2, 0.8, 1.8, *CLASSIC, knockback=240, stun=0.4,
                    sound="sounds/story_tock.wav"),
               _atk("crachat_de_cale", "Crachat de cale", "arc", 1, 240, 0.6, 0.2, 0.6, 2.6, "telegraph_crachat",
                    "crachat", projectileSpeed=300, count=3, spread=30, origin=[0, -8], **{**BOULET, "gravity": 600})],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=170, attack_range=240,
              lose=260, preferred=0, score=170)


def sabordeur():
    return _c("sabordeur", "Sabordeur",
              "Le fantôme d'un marin qui a sabordé son navire, sa hache à la main. Il fonce sur toi hache levée, et de "
              "loin il lance sa hachette qui tournoie.",
              "ground", [16, 26], 5,
              [_atk("coup_de_hache", "Coup de hache", "charge", 2, 140, 0.6, 0.6, 0.7, 2.2, *CLASSIC, minRange=24,
                    lungeSpeed=320, lead=0.5, knockback=240, sound="sounds/dash.wav"),
               _atk("hachette_lancee", "Hachette lancée", "projectile", 1, 260, 0.55, 0.2, 0.5, 2.4, "telegraph_hachette",
                    "hachette", projectile="ancre", projectileSpeed=330, gravity=0, count=1, spread=0, origin=[8, -20],
                    projectileRadius=5, knockback=180, hitEffect="rock_shatter", sound="sounds/boomerang_throw.wav")],
              speed=46, chase=1.6, knockback=0.4, detect=200, attack_range=240, lose=270, preferred=80, score=170)


def bernaclier():
    return _c("bernaclier", "Bernaclier",
              "Un crabe d'épave couvert de bernacles, gros comme un tonneau. Il pince fort, puis se ferme et roule sur "
              "le pont : frappe-le quand il se rouvre.",
              "heavy", [30, 20], 7,
              [_atk("pince_de_bernacle", "Pince de bernacle", "melee", 2, 30, 0.5, 0.2, 0.7, 1.8, *CLASSIC,
                    knockback=220, slow=0.6, slowDuration=1.2, sound="sounds/shield_block.wav"),
               _atk("roulade_de_coque", "Roulade de coque", "shell", 2, 240, 0.8, 0.3, 0.5, 3.0, "telegraph_roulade",
                    "roulade", lungeSpeed=330, bounces=1, duration=1.0, vulnerability=1.5, armor=0.35, knockback=240,
                    sound="sounds/dash.wav")],
              speed=28, chase=1.4, knockback=0.8, contact=2, detect=180, attack_range=220, lose=250, preferred=50,
              score=210)


def gabier():
    return _c("gabier", "Gabier",
              "Le fantôme d'un gabier, le marin des hunes, son coutelas entre les dents. Il bondit d'une vergue sur toi "
              "et frappe en retombant ; de loin, il lance ses épissoirs.",
              "ground", [14, 24], 4,
              [_atk("bond_du_gabier", "Bond du gabier", "leap", 2, 200, 0.55, 0.6, 0.5, 2.6, *CLASSIC, leapTime=0.6,
                    lead=0.6, minRange=30, projectileSpeed=220, knockback=200, sound="sounds/dash.wav"),
               _atk("epissoirs", "Épissoirs", "spread", 1, 260, 0.55, 0.2, 0.5, 2.6, "telegraph_epissoirs", "epissoirs",
                    projectileSpeed=340, count=3, spread=22, origin=[8, -16], **CLOU)],
              speed=48, chase=1.6, knockback=0.3, detect=200, attack_range=240, lose=270, preferred=80, score=170)


def cornebrume():
    return _c("cornebrume", "Cornebrume",
              "La corne de brume d'une épave, qui souffle encore toute seule. Son mugissement roule sur le pont en une "
              "onde qui étourdit ; de près, son pavillon te repousse d'un souffle.",
              "turret", [22, 22], 6,
              [_atk("mugissement", "Mugissement", "ring", 1, 200, 0.8, 0.9, 0.6, 2.6, *CLASSIC, projectileSpeed=260,
                    radius=200, spread=60, knockback=180, stun=0.4, sound="sounds/boss_roar.wav"),
               _atk("souffle_de_corne", "Souffle de corne", "gust", 1, 140, 0.7, 1.4, 0.7, 4.0, "telegraph_souffle",
                    "souffle", pull=120, duration=1.4, burstInterval=0.5, count=1, spread=8, projectileSpeed=280,
                    origin=[12, -12], knockback=150, **RAFALE)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=220, attack_range=200,
              lose=280, preferred=0, score=190)


def hublotin():
    return _c("hublotin", "Hublotin",
              "Un hublot de laiton resté accroché au bordage, et derrière sa vitre un œil de feu follet. Il te regarde, "
              "puis son regard brûlant balaie le pont ; de près, il lâche une gerbe d'éclats de verre.",
              "turret", [18, 18], 5,
              [_atk("regard_brulant", "Regard brûlant", "laser", 1, 180, 0.9, 0.7, 0.8, 3.2, *CLASSIC, laserLength=180,
                    sweepDegrees=60, origin=[9, -9], beamWidth=6, color=FOLLET, knockback=160, burn=1.4,
                    sound="sounds/supernova.wav"),
               _atk("gerbe_de_verre", "Gerbe de verre", "spread", 1, 160, 0.55, 0.2, 0.6, 2.6, "telegraph_gerbe", "gerbe",
                    projectile="eclat_fanal", projectileSpeed=340, gravity=0, count=5, spread=70, origin=[9, -9],
                    projectileRadius=4, knockback=140, hitEffect="hit_spark", sound="sounds/shell_shatter.wav")],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=210, attack_range=180,
              lose=260, preferred=0, score=200)


def goelandre():
    return _c("goelandre", "Goélandre",
              "Un goéland fantôme aux ailes de brume, qui crie en tournant au-dessus des épaves. Il pique bec en avant, "
              "et de loin il lâche ses plumes de suie qui empoisonnent.",
              "flying", [24, 16], 3,
              [_atk("pique_de_goeland", "Piqué de goéland", "dive", 1, 120, 0.6, 0.2, 0.5, 2.4, *CLASSIC,
                    lungeSpeed=460, count=1, radius=60, lead=0.5, knockback=160, sound="sounds/bat_screech.wav"),
               _atk("plumes_lachees", "Plumes lâchées", "spread", 1, 250, 0.5, 0.2, 0.45, 2.2, "telegraph_plumes",
                    "plumes", projectileSpeed=330, count=3, spread=26, origin=[8, -4], poison=2.5, **PLUME)],
              flying=True, movement="fly", reaction="keepDistance", speed=88, chase=1.2, knockback=0.4, detect=220,
              attack_range=240, lose=280, preferred=100, score=150)


def grainasse():
    return _c("grainasse", "Grainasse",
              "Un petit grain d'orage, un nuage noir gros comme un tonneau, qui suit les épaves. Il crève en averse "
              "au-dessus de toi, et de près sa bourrasque te repousse.",
              "flying", [26, 18], 4,
              [_atk("averse", "Averse", "rain", 1, 600, 0.7, 0.3, 0.5, 2.8, *CLASSIC, projectile="mitraille",
                    projectileSpeed=300, gravity=900, count=5, spread=40, lead=0.6, rainHeight=110, projectileRadius=4,
                    knockback=130, warningEffect="shockwave_dust", hitEffect="rock_shatter", slow=0.6,
                    slowDuration=1.2, sound="sounds/story_tick.wav"),
               _atk("bourrasque", "Bourrasque", "gust", 1, 150, 0.7, 1.4, 0.7, 4.0, "telegraph_bourrasque", "bourrasque",
                    pull=120, duration=1.4, burstInterval=0.5, count=1, spread=8, projectileSpeed=280, origin=[0, 0],
                    knockback=150, **RAFALE)],
              flying=True, movement="fly", reaction="keepDistance", speed=54, chase=1.2, knockback=0.2, detect=220,
              attack_range=240, lose=280, preferred=110, score=170)


def boussolin():
    return _c("boussolin", "Boussolin",
              "Une boussole de bord qui flotte dans son cerclage de laiton, l'aiguille folle. Son aiguille te cherche : "
              "elle tire des feux follets qui te suivent, et de près elle pique.",
              "flying", [16, 16], 3,
              [_atk("coup_d_aiguille", "Coup d'aiguille", "lunge", 1, 100, 0.5, 0.35, 0.6, 2.0, *CLASSIC,
                    lungeSpeed=340, minRange=0, lead=0.6, knockback=170, burn=1.2, sound="sounds/dash.wav"),
               _atk("cap_vise", "Cap visé", "projectile", 1, 240, 0.6, 0.2, 0.6, 2.8, "telegraph_cap", "cap",
                    projectileSpeed=120, count=1, spread=0, homing=2.4, homingTime=2.2, origin=[0, -8], knockback=130,
                    burn=1.2, **FOLLETS)],
              flying=True, movement="fly", reaction="keepDistance", speed=60, chase=1.2, knockback=0.3, detect=220,
              attack_range=240, lose=280, preferred=100, score=160)


def tous():
    return [goudronnier(), clouquet(), cordelier(), ecoutille(), sabordeur(), bernaclier(), gabier(), cornebrume(),
            hublotin(), goelandre(), grainasse(), boussolin()]
