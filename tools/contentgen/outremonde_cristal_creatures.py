"""Les Cavernes de cristal, seconde vague : douze créatures ordinaires de plus (vingt en tout avec les huit d'avant).

Chacune a deux attaques, l'une de près (la première, ses images « telegraph » et « attack »), l'autre de loin (ses images
« telegraph_tir » et « tir ») : aucune ne marche sans tirer. Leurs effets sont ceux du cristal : le givre ralentit, l'éclat
paralyse, le plasma brûle. Les passes de outremonde.py s'y appliquent comme à toute créature de la région : un cœur de plus
au corps à corps et aux tirs isolés (outremonde_durcir.py), des tirs encore plus vifs (outremonde_creatures_vives.py). Leurs
tirs partent déjà vite (280 à 360 px/s) : le joueur trouvait ceux des créatures trop lents.

Sept vivent au sol (dont deux lourdes), cinq volent ; tools/levelgen/outremonde_cristal.py (VAGUE_SOL, VAGUE_AIR) les pose dans
les salles de la région, par une seconde vague tirée à part (rien de posé avant ne bouge).
Leurs planches : tools/assetgen/characters/outremonde_<id>.py (kit om_kit_cristal2)."""
from bosses import _atk
from drakonys import CLASSIC, enemy

QUARTZ, AMETHYSTE, PLASMA = "#7ff8ff", "#c9a2f2", "#f24fc8"
ENERGIE = [{"type": "energy_orb", "chance": 0.3}]
TIR = ("telegraph_tir", "tir")
ECLAT = dict(projectile="eclat_prisme", gravity=0, projectileRadius=4, hitEffect="crystal_shatter",
             sound="sounds/ice_shatter.wav")
CHUTE = {k: v for k, v in ECLAT.items() if k != "gravity"}  # the same shard, falling (its gravity its own)
AMETHYSTE_TIR = dict(projectile="eclat_amethyste", projectileRadius=5, hitEffect="crystal_shatter",
                     sound="sounds/shell_shatter.wav")
PERLE = dict(projectile="perle_plasma", gravity=0, projectileRadius=4, hitEffect="charge_spark", sound="sounds/prism.wav")
GIVRE = dict(slow=0.55, slowDuration=1.4)

SOL = ["quartzelle", "tailleroc", "lamelle", "amethis", "irisard"]
LOURDS = ["stalagmard", "miroiton"]
AIRS = ["scintille", "luminelle", "facettin", "plasmeduse", "givrelle"]


def _c(id, name, desc, family, size, hp, attacks, light=QUARTZ, **kw):
    return enemy(id, name, desc, family, size, hp, attacks, light=light, radius=24, drops=list(ENERGIE), **kw)


def quartzelle():
    return _c("quartzelle", "Quartzelle",
              "Un scarabée dont les élytres sont deux lames de quartz. Il mord en courant, puis ouvre ses élytres et en "
              "lâche les éclats en éventail.",
              "ground", [24, 16], 4,
              [_atk("morsure_de_quartz", "Morsure de quartz", "melee", 1, 28, 0.5, 0.2, 0.6, 1.6, *CLASSIC,
                    knockback=170, sound="sounds/ice_shatter.wav", **GIVRE),
               _atk("elytres", "Élytres", "spread", 1, 260, 0.55, 0.2, 0.5, 2.4, *TIR, projectileSpeed=330, count=3,
                    spread=24, origin=[6, -10], **ECLAT)],
              speed=46, chase=1.5, knockback=0.3, detect=180, attack_range=220, lose=260, preferred=70, score=140)


def tailleroc():
    return _c("tailleroc", "Tailleroc",
              "Un crabe de roche dont la pince est un burin de cristal. Il fonce pince en avant, puis lance ses éclats "
              "d'améthyste par-dessus les druses.",
              "ground", [30, 20], 6,
              [_atk("coup_de_burin", "Coup de burin", "lunge", 2, 100, 0.55, 0.35, 0.7, 2.0, *CLASSIC, lungeSpeed=320,
                    minRange=0, lead=0.6, knockback=220, stun=0.35, sound="sounds/shell_shatter.wav"),
               _atk("lancer_d_amethyste", "Lancer d'améthyste", "arc", 1, 240, 0.6, 0.2, 0.5, 2.4, *TIR,
                    projectileSpeed=300, gravity=560, count=2, spread=16, origin=[10, -12], **AMETHYSTE_TIR)],
              light=AMETHYSTE, speed=34, chase=1.5, knockback=0.5, detect=180, attack_range=220, lose=250, preferred=60,
              score=170)


def lamelle():
    return _c("lamelle", "Lamelle",
              "Un lézard mince comme une lame de mica. Il file sur le sol et tranche en passant ; de loin, il crache un "
              "éclat qui file droit.",
              "fast", [34, 12], 4,
              [_atk("tranche", "Tranche", "charge", 2, 140, 0.55, 0.6, 0.7, 2.2, *CLASSIC, minRange=24, lungeSpeed=340,
                    lead=0.5, knockback=240, sound="sounds/dash.wav"),
               _atk("eclat_crache", "Éclat craché", "projectile", 1, 280, 0.5, 0.2, 0.45, 2.0, *TIR,
                    projectileSpeed=360, count=1, origin=[14, -6], **ECLAT)],
              speed=60, chase=1.6, knockback=0.4, detect=200, attack_range=260, lose=280, preferred=80, score=150)


def amethis():
    return _c("amethis", "Améthis",
              "Un escargot dont la coquille est une géode d'améthyste. Il frappe de sa coquille, et ses pointes en "
              "jaillissent du sol autour de toi.",
              "ground", [28, 22], 6,
              [_atk("coup_de_coquille", "Coup de coquille", "melee", 2, 30, 0.6, 0.2, 0.7, 1.8, *CLASSIC,
                    knockback=220, sound="sounds/story_stone.wav", **GIVRE),
               _atk("pointes_d_amethyste", "Pointes d'améthyste", "eruption", 1, 260, 0.7, 0.3, 0.5, 3.0, *TIR,
                    projectileSpeed=300, gravity=320, count=3, spread=28, lead=0.6, knockback=180,
                    warningEffect="eruption_warning_ice", eruptionEffect="crystal_shatter", **AMETHYSTE_TIR)],
              light=AMETHYSTE, speed=20, chase=1.4, knockback=0.6, detect=170, attack_range=200, lose=240, preferred=50,
              score=180)


def irisard():
    return _c("irisard", "Irisard",
              "Un lézard aux écailles irisées qui boivent la lumière. Il griffe de près ; de loin, il la renvoie en un "
              "rayon qui rebondit sur le sol.",
              "ground", [30, 18], 5,
              [_atk("griffe_irisee", "Griffe irisée", "lunge", 2, 90, 0.55, 0.35, 0.7, 2.0, *CLASSIC, lungeSpeed=300,
                    minRange=0, lead=0.6, knockback=200, sound="sounds/ice_shatter.wav"),
               _atk("rayon_irise", "Rayon irisé", "prism", 1, 240, 0.8, 0.5, 0.6, 3.2, *TIR, laserLength=260, bounces=1,
                    arms=0, beamTexture="prism", beamWidth=8, color="#ff9be6", origin=[12, -8], knockback=150, stun=0.35,
                    sound="sounds/prism.wav")],
              light="#ff9be6", speed=40, chase=1.5, knockback=0.4, detect=200, attack_range=240, lose=280, preferred=80,
              score=190)


def stalagmard():
    return _c("stalagmard", "Stalagmard",
              "Une stalagmite qui s'est arrachée du sol et marche sur sa base. Elle retombe de tout son poids et l'onde "
              "file jusqu'à toi ; ses pointes partent en gerbe.",
              "heavy", [26, 34], 9,
              [_atk("chute_de_stalagmite", "Chute de stalagmite", "slam", 2, 110, 0.8, 0.3, 0.7, 2.4, *CLASSIC,
                    projectileSpeed=300, knockback=230, stun=0.4, sound="sounds/golem_slam.wav"),
               _atk("gerbe_de_pointes", "Gerbe de pointes", "spread", 1, 240, 0.6, 0.2, 0.5, 2.6, *TIR,
                    projectileSpeed=320, count=4, spread=40, origin=[0, -28], **ECLAT)],
              speed=20, chase=1.3, knockback=0.9, contact=2, detect=170, attack_range=200, lose=240, preferred=50,
              score=240)


def miroiton():
    return _c("miroiton", "Miroiton",
              "Une tortue qui porte un miroir en guise de carapace. Elle pince de près ; de loin, son miroir rend la "
              "lumière en un trait droit, à hauteur de tes genoux.",
              "heavy", [32, 22], 8,
              [_atk("pince_de_verre", "Pince de verre", "melee", 2, 30, 0.5, 0.2, 0.7, 1.8, *CLASSIC, knockback=220,
                    sound="sounds/shell_shatter.wav"),
               _atk("trait_de_miroir", "Trait de miroir", "laser", 1, 280, 0.9, 0.6, 0.7, 3.0, *TIR, laserLength=280,
                    sweepDegrees=0, origin=[12, -10], color=QUARTZ, beamTexture="prism", beamWidth=8, knockback=170,
                    sound="sounds/laser_fire.wav", telegraphSound="sounds/laser_charge.wav", **GIVRE)],
              speed=18, chase=1.3, knockback=0.9, contact=2, detect=180, attack_range=240, lose=260, preferred=60,
              score=230)


def scintille():
    return _c("scintille", "Scintille",
              "Une luciole de quartz grosse comme le poing. Elle vole en essaim, lâche ses étincelles en éventail, "
              "puis pique.",
              "flying", [18, 16], 3,
              [_atk("pique_scintillant", "Piqué scintillant", "dive", 1, 110, 0.7, 0.2, 0.5, 2.6, *CLASSIC,
                    lungeSpeed=460, count=1, radius=50, lead=0.5, knockback=160, sound="sounds/dash.wav"),
               _atk("etincelles_de_quartz", "Étincelles de quartz", "spread", 1, 260, 0.5, 0.2, 0.45, 2.0, *TIR,
                    projectileSpeed=320, count=3, spread=26, origin=[6, -4], **ECLAT)],
              flying=True, movement="fly", reaction="keepDistance", speed=88, chase=1.2, knockback=0.4, detect=210,
              attack_range=240, lose=280, preferred=100, score=140)


def luminelle():
    return _c("luminelle", "Luminelle",
              "Un papillon de nuit aux ailes de lumière pâle. Il éblouit de près d'un battement, et de loin sa perle de "
              "plasma te suit un moment.",
              "flying", [28, 22], 4,
              [_atk("battement_eblouissant", "Battement éblouissant", "dive", 1, 120, 0.6, 0.2, 0.5, 2.4, *CLASSIC,
                    lungeSpeed=420, count=1, radius=50, lead=0.5, knockback=150, stun=0.4, sound="sounds/dash.wav"),
               _atk("perle_suiveuse", "Perle suiveuse", "projectile", 1, 280, 0.6, 0.2, 0.5, 2.8, *TIR,
                    projectileSpeed=120, homing=2.0, count=1, origin=[0, -4], burn=1.2, **PERLE)],
              light=PLASMA, flying=True, movement="fly", reaction="keepDistance", speed=70, chase=1.2, knockback=0.4,
              detect=220, attack_range=260, lose=300, preferred=110, score=170)


def facettin():
    return _c("facettin", "Facettin",
              "Une chauve-souris aux ailes taillées en facettes. Elle fond sur toi ailes fermées, puis remonte et crache "
              "deux éclats.",
              "flying", [30, 18], 4,
              [_atk("pique_de_facettes", "Piqué de facettes", "dive", 2, 120, 0.6, 0.2, 0.5, 2.4, *CLASSIC,
                    lungeSpeed=480, count=1, radius=60, lead=0.6, knockback=180, sound="sounds/dash.wav", **GIVRE),
               _atk("deux_eclats", "Deux éclats", "projectile", 1, 280, 0.55, 0.2, 0.45, 2.2, *TIR,
                    projectileSpeed=350, count=2, spread=12, origin=[6, 2], **ECLAT)],
              flying=True, movement="fly", reaction="chase", speed=86, chase=1.3, knockback=0.5, detect=220,
              attack_range=260, lose=300, preferred=70, score=170)


def plasmeduse():
    return _c("plasmeduse", "Plasméduse",
              "Une méduse de plasma qui flotte entre les cristaux. Ses filaments brûlent quand elle fond sur toi, et son "
              "cœur éclate en anneau tout autour d'elle.",
              "flying", [24, 28], 5,
              [_atk("filaments", "Filaments", "lunge", 2, 110, 0.55, 0.4, 0.6, 2.0, *CLASSIC, lungeSpeed=340,
                    minRange=0, lead=0.6, knockback=200, burn=1.2, sound="sounds/prism.wav"),
               _atk("anneau_de_plasma", "Anneau de plasma", "ring", 1, 110, 0.8, 0.9, 0.6, 2.4, *TIR,
                    projectileSpeed=260, radius=110, spread=80, knockback=170, burn=1.2, sound="sounds/prism.wav")],
              light=PLASMA, flying=True, movement="fly", reaction="chase", speed=54, chase=1.2, knockback=0.5,
              detect=200, attack_range=200, lose=280, preferred=70, score=190)


def givrelle():
    return _c("givrelle", "Givrelle",
              "Une libellule aux ailes de givre cristallisé. Elle frappe de la queue en passant, puis lâche sa pluie "
              "d'aiguilles de givre sur ta tête.",
              "flying", [32, 16], 4,
              [_atk("coup_de_queue", "Coup de queue", "dive", 1, 120, 0.6, 0.2, 0.5, 2.4, *CLASSIC, lungeSpeed=460,
                    count=1, radius=60, lead=0.6, knockback=170, sound="sounds/dash.wav", **GIVRE),
               _atk("aiguilles_de_givre", "Aiguilles de givre", "rain", 1, 260, 0.6, 0.3, 0.5, 3.0, *TIR,
                    projectileSpeed=300, gravity=900, count=4, spread=30, lead=0.6, rainHeight=90, knockback=130,
                    warningEffect="eruption_warning_ice", **CHUTE)],
              flying=True, movement="fly", reaction="keepDistance", speed=80, chase=1.2, knockback=0.4, detect=220,
              attack_range=240, lose=300, preferred=100, score=160)


def tous():
    return [quartzelle(), tailleroc(), lamelle(), amethis(), irisard(), stalagmard(), miroiton(), scintille(), luminelle(),
            facettin(), plasmeduse(), givrelle()]
