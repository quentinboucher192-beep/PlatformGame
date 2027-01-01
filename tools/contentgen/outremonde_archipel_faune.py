"""1er janvier : L'Archipel des lunes, seconde vague : douze créatures ordinaires de plus (vingt en tout avec les huit d'avant).

Appelé par tools/contentgen/outremonde_archipel.py (toutes). Chacune a deux attaques, l'une de près, l'autre de loin, et
son effet néfaste à elle (le ralentissement de la gravité, la paralysie du choc, la brûlure des comètes, le poison de la
poussière de lune). Les passes de outremonde.py s'y appliquent comme à toute créature de la région : outremonde_durcir.py
(l'Archipel, huitième en profondeur : plus de PV, un cœur de plus au corps à corps, des tirs plus vifs) et
outremonde_creatures_vives.py (l'Archipel y est ajouté par outremonde_archipel.py : des tirs qui visent où Nova sera). Leurs
tirs partent déjà vite (280 à 360 px/s) : le joueur trouvait ceux des créatures trop lents.

Sept volent, entre les lunes ; cinq tiennent le sol (tools/levelgen/outremonde_archipel.py, SOL2 et AIR2) :
  orbitelle   un petit satellite vivant : ses trois éclats lui tournent autour, puis il les lâche en éventail ;
  bolidon     un bolide grand comme un poing : il crache des comètes et pique droit sur Nova ;
  maregrise   une méduse grise des marées : son onde ralentit, ses filaments paralysent ;
  selenelle   une fée de pierre de lune : un trait de lumière court qui paralyse, des éclats visés ;
  nebulin     un nuage de poussière de lune : une nuée qui empoisonne, il fond sur Nova ;
  fusetoile   une étoile filante : des éclats en rafale, un piqué brûlant ;
  crochelune  un poisson-lune à hameçon : l'hameçon qui suit Nova, une morsure qui ralentit ;
  regolard    un tas de régolithe qui marche : il frappe le sol et lance ses mottes ;
  gravilune   une grenouille de lune : elle bondit de tout son poids et crache des lunettes ;
  astroche    un scarabée à carapace de cratère : il charge et crache de la poussière ;
  phasmelune  un phasme d'opale qui se tient sur les rochers : ses pattes fauchent, il lance des éclats ;
  volcanule   un petit cratère qui crache (il ne bouge pas) : une éruption de comètes, une onde au sol.
Leurs planches : tools/assetgen/characters/outremonde_<id>.py (kit om_kit_archipel, Lunaire.rangs)."""
from bosses import _atk
from drakonys import CLASSIC, enemy

GLACE, OPALE, OR, LUNE, BRAISE = "#7fe8ff", "#86d8d2", "#ffd27a", "#ddd8c4", "#f0a04a"
ENERGIE = [{"type": "energy_orb", "chance": 0.3}]
LUNES = dict(projectile="lunette", gravity=0, projectileRadius=5, hitEffect="crystal_shatter",
             sound="sounds/boomerang_throw.wav")
ECLATS = dict(projectile="eclat_lune", gravity=0, projectileRadius=4, hitEffect="crystal_shatter",
              sound="sounds/shield_block.wav")
COMETES = dict(projectile="comete", gravity=0, projectileRadius=5, hitEffect="fire_burst", sound="sounds/fireball.wav")
MOTTES = dict(projectile="motte", projectileRadius=5, hitEffect="burrow_dirt", sound="sounds/slime_split.wav")
BRULE = dict(burn=1.4)
POUDRE = dict(poison=4.0)
LOURD = dict(slow=0.55, slowDuration=1.6)
CHOC = dict(stun=0.45)

# Celles qui volent, puis celles du sol (l'ordre où la région les pose : tools/levelgen/outremonde_archipel.py).
AIR2 = ["orbitelle", "bolidon", "maregrise", "selenelle", "nebulin", "fusetoile", "crochelune"]
SOL2 = ["regolard", "gravilune", "astroche", "phasmelune", "volcanule"]


def _c(id, name, desc, family, size, hp, attacks, light=OPALE, **kw):
    return enemy(id, name, desc, family, size, hp, attacks, light=light, radius=24, drops=list(ENERGIE), **kw)


def _vol(**kw):
    base = dict(flying=True, movement="fly", reaction="chase", chase=1.3, knockback=0.4, detect=230, lose=300)
    base.update(kw)
    return base


def orbitelle():
    return _c("orbitelle", "Orbitelle",
              "Un petit satellite vivant : trois éclats de lune lui tournent autour, puis il les lâche en éventail sur toi.",
              "flying", [20, 20], 4,
              [_atk("tour_d_eclats", "Tour d'éclats", "orbit", 1, 90, 0.7, 2.2, 0.6, 3.0, *CLASSIC, count=3, spread=120,
                    radius=34, duration=2.2, knockback=150, **ECLATS, **CHOC),
               _atk("eventail_d_eclats", "Éventail d'éclats", "spread", 1, 260, 0.55, 0.2, 0.5, 2.4, "telegraph_tir", "tir",
                    projectileSpeed=320, count=3, spread=24, origin=[8, -6], **ECLATS)],
              **_vol(reaction="keepDistance", speed=62, attack_range=240, preferred=100, score=170))


def bolidon():
    return _c("bolidon", "Bolidon",
              "Un bolide grand comme un poing, qui fume encore de sa chute : il crache des comètes et pique droit sur toi.",
              "flying", [18, 18], 3,
              [_atk("pique_de_bolide", "Piqué de bolide", "dive", 1, 110, 0.6, 0.2, 0.5, 2.4, *CLASSIC, lungeSpeed=480,
                    count=1, radius=50, lead=0.5, knockback=170, sound="sounds/dash.wav", **BRULE),
               _atk("crachat_de_comete2", "Crachat de comète", "projectile", 1, 280, 0.55, 0.2, 0.5, 2.2, "telegraph_tir", "tir",
                    projectileSpeed=340, count=1, spread=0, origin=[8, -4], **COMETES, **BRULE)],
              light=BRAISE, **_vol(speed=90, attack_range=260, preferred=90, score=160))


def maregrise():
    return _c("maregrise", "Marégrise",
              "Une méduse grise qui suit les marées d'une lune à l'autre : son onde alourdit tes pas, ses filaments te "
              "figent sur place.",
              "flying", [22, 26], 5,
              [_atk("filaments_gris", "Filaments gris", "lunge", 1, 110, 0.55, 0.35, 0.6, 2.0, *CLASSIC, lungeSpeed=340,
                    minRange=0, lead=0.6, knockback=200, sound="sounds/slime_split.wav", **CHOC),
               _atk("onde_grise", "Onde grise", "ring", 1, 150, 0.7, 0.9, 0.6, 2.6, "telegraph_tir", "tir",
                    projectileSpeed=280, radius=150, spread=80, knockback=170, sound="sounds/story_tock.wav", **LOURD)],
              **_vol(speed=50, attack_range=180, preferred=70, score=190))


def selenelle():
    return _c("selenelle", "Sélénelle",
              "Une fée taillée dans la pierre de lune : son trait de lumière, court et vif, te paralyse, et ses éclats "
              "visent où tu vas.",
              "flying", [16, 24], 3,
              [_atk("trait_de_lune", "Trait de lune", "laser", 1, 170, 0.7, 0.5, 0.6, 3.0, *CLASSIC, laserLength=170,
                    sweepDegrees=30, beamTexture="frost", beamWidth=6, color=OPALE, origin=[6, -12], knockback=140,
                    sound="sounds/laser_fire.wav", **CHOC),
               _atk("eclats_vises", "Éclats visés", "projectile", 1, 280, 0.5, 0.2, 0.45, 2.0, "telegraph_tir", "tir",
                    projectileSpeed=350, count=1, spread=0, origin=[6, -12], **ECLATS, **CHOC)],
              light=GLACE, **_vol(reaction="keepDistance", speed=66, attack_range=260, preferred=120, score=180))


def nebulin():
    return _c("nebulin", "Nébulin",
              "Un petit nuage de poussière de lune qui a trouvé des yeux : sa nuée empoisonne qui la traverse, et il fond "
              "sur toi pour t'y noyer.",
              "flying", [24, 18], 4,
              [_atk("fondre_en_poussiere", "Fondre en poussière", "lunge", 1, 120, 0.55, 0.4, 0.6, 2.0, *CLASSIC,
                    lungeSpeed=330, minRange=0, lead=0.6, knockback=180, sound="sounds/dash.wav", **POUDRE),
               _atk("nuee_empoisonnee", "Nuée empoisonnée", "cloud_shot", 1, 260, 0.65, 0.25, 0.6, 3.2, "telegraph_tir",
                    "tir", projectileSpeed=300, gravity=320, count=1, spread=0, lead=0.7, radius=34, duration=2.6,
                    look="ash", origin=[8, -4], knockback=120, **MOTTES, **POUDRE)],
              light=LUNE, **_vol(speed=58, attack_range=240, preferred=90, score=180))


def fusetoile():
    return _c("fusetoile", "Fusétoile",
              "Une étoile filante tombée trop bas : elle lâche ses éclats en rafale et pique en brûlant, plus vite que "
              "ton saut.",
              "flying", [20, 14], 3,
              [_atk("pique_filant", "Piqué filant", "dive", 1, 120, 0.55, 0.2, 0.5, 2.2, *CLASSIC, lungeSpeed=520,
                    count=1, radius=54, lead=0.5, knockback=160, sound="sounds/dash.wav", **BRULE),
               _atk("rafale_d_etoile", "Rafale d'étoile", "spread", 1, 280, 0.5, 0.5, 0.45, 2.2, "telegraph_tir", "tir",
                    projectileSpeed=360, count=2, spread=16, bursts=2, burstInterval=0.25, origin=[8, -2], **COMETES)],
              light=OR, **_vol(reaction="keepDistance", speed=96, attack_range=260, preferred=110, score=170))


def crochelune():
    return _c("crochelune", "Crochelune",
              "Un poisson-lune à la lèvre percée d'un hameçon d'or : il lance un hameçon qui te suit, puis mord et "
              "t'alourdit.",
              "flying", [22, 18], 4,
              [_atk("morsure_lourde", "Morsure lourde", "lunge", 1, 110, 0.5, 0.35, 0.6, 1.8, *CLASSIC, lungeSpeed=340,
                    minRange=0, lead=0.6, knockback=200, sound="sounds/slash.wav", **LOURD),
               _atk("hamecon_d_or", "Hameçon d'or", "projectile", 1, 280, 0.6, 0.2, 0.6, 2.8, "telegraph_tir", "tir",
                    projectile="hamecon", projectileSpeed=140, gravity=0, count=1, spread=0, lead=0, homing=2.4,
                    homingTime=2.5, shotHp=1, projectileRadius=5, origin=[12, -6], knockback=130, hitEffect="hit_spark",
                    sound="sounds/lever.wav", **CHOC)],
              light=OR, **_vol(speed=60, attack_range=260, preferred=100, score=190))


def regolard():
    return _c("regolard", "Régolard",
              "Un tas de régolithe qui s'est mis à marcher : il frappe le sol à s'en fendre et lance ses mottes de "
              "poussière, qui empoisonnent.",
              "ground", [28, 26], 7,
              [_atk("coup_de_regolithe", "Coup de régolithe", "slam", 2, 80, 0.6, 0.3, 0.6, 2.2, *CLASSIC,
                    projectileSpeed=240, knockback=240, sound="sounds/golem_slam.wav", **CHOC),
               _atk("mottes_lancees", "Mottes lancées", "arc", 1, 280, 0.6, 0.3, 0.5, 2.6, "telegraph_tir", "tir",
                    minRange=0, projectileSpeed=320, gravity=640, count=2, spread=20, lead=0.9, origin=[10, -16],
                    knockback=140, **MOTTES, **POUDRE)],
              light=LUNE, movement="patrol", reaction="chase", speed=40, chase=1.5, knockback=0.7, detect=220,
              attack_range=240, lose=300, preferred=60, score=220)


def gravilune():
    return _c("gravilune", "Gravilune",
              "Une grenouille de lune si lourde qu'elle fait trembler le rocher en retombant : elle bondit sur toi et "
              "crache de petites lunes.",
              "ground", [22, 16], 5,
              [_atk("bond_lourd", "Bond lourd", "leap", 1, 220, 0.55, 0.3, 0.6, 2.4, *CLASSIC, minRange=40, leapTime=0.6,
                    projectileSpeed=220, lead=0.6, knockback=200, quake=True, sound="sounds/golem_slam.wav", **LOURD),
               _atk("crachat_de_lunettes", "Crachat de lunettes", "spread", 1, 260, 0.55, 0.2, 0.5, 2.4, "telegraph_tir",
                    "tir", projectileSpeed=320, count=2, spread=18, origin=[8, -8], **LUNES)],
              light=OPALE, movement="hop", reaction="chase", speed=50, chase=1.4, knockback=0.5, detect=220,
              attack_range=240, lose=300, preferred=70, hop=320, score=190)


def astroche():
    return _c("astroche", "Astroche",
              "Un scarabée dont la carapace est un petit cratère : il charge tête baissée et crache la poussière de son "
              "dos.",
              "ground", [26, 18], 6,
              [_atk("charge_d_astroche", "Charge d'astroche", "charge", 1, 200, 0.55, 0.7, 0.6, 2.4, *CLASSIC,
                    minRange=40, lungeSpeed=330, knockback=240, sound="sounds/dash.wav", **CHOC),
               _atk("poussiere_de_cratere", "Poussière de cratère", "arc", 1, 260, 0.55, 0.3, 0.5, 2.6, "telegraph_tir",
                    "tir", minRange=0, projectileSpeed=320, gravity=700, count=3, spread=26, lead=0.9, origin=[8, -12],
                    knockback=130, **MOTTES, **POUDRE)],
              light=LUNE, movement="patrol", reaction="chase", speed=54, chase=1.6, knockback=0.6, detect=220,
              attack_range=220, lose=300, preferred=50, score=200)


def phasmelune():
    return _c("phasmelune", "Phasmelune",
              "Un phasme d'opale, long comme une branche, qui se tient immobile sur les rochers : ses pattes fauchent "
              "de près et il lance ses éclats de loin.",
              "ground", [18, 34], 5,
              [_atk("fauche_de_phasme", "Fauche de phasme", "melee", 1, 60, 0.5, 0.25, 0.5, 1.6, *CLASSIC, knockback=220,
                    sound="sounds/slash.wav", **LOURD),
               _atk("eclats_de_phasme", "Éclats de phasme", "spread", 1, 280, 0.55, 0.2, 0.5, 2.2, "telegraph_tir", "tir",
                    projectileSpeed=340, count=3, spread=22, origin=[6, -26], **ECLATS, **CHOC)],
              light=OPALE, movement="guard", reaction="chase", speed=44, chase=1.5, knockback=0.5, detect=230,
              attack_range=260, lose=300, preferred=60, score=200)


def volcanule():
    return _c("volcanule", "Volcanule",
              "Un petit cratère qui respire encore : il ne bouge pas, mais il crache des comètes en gerbe et son sol "
              "tremble quand tu approches.",
              "turret", [26, 16], 6,
              [_atk("tremblement_de_cratere", "Tremblement de cratère", "slam", 1, 90, 0.6, 0.3, 0.6, 2.0, *CLASSIC,
                    projectileSpeed=240, knockback=220, sound="sounds/golem_slam.wav", **CHOC),
               _atk("gerbe_de_cometes", "Gerbe de comètes", "eruption", 1, 300, 0.7, 0.3, 0.6, 3.0, "telegraph_tir", "tir",
                    projectile="comete", projectileSpeed=300, gravity=420, count=4, spread=30, lead=0.7,
                    projectileRadius=5, knockback=160, warningEffect="eruption_warning_fire", eruptionEffect="eruption_fire",
                    hitEffect="fire_burst", sound="sounds/lava_rise.wav", **BRULE)],
              light=BRAISE, movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1.0, detect=240,
              attack_range=300, lose=320, preferred=0, score=180)


def toutes():
    """Les douze, dans l'ordre : celles qui volent (AIR2), puis celles du sol (SOL2)."""
    return [orbitelle(), bolidon(), maregrise(), selenelle(), nebulin(), fusetoile(), crochelune(), regolard(),
            gravilune(), astroche(), phasmelune(), volcanule()]
