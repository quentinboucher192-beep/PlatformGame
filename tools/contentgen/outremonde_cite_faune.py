"""La Cité des engrenages, « toutes les entités définitives » : douze créatures de plus (vingt créatures ordinaires), posées
dans les salles de la région par tools/levelgen/outremonde_cite.py (NOUVELLES : chacune a sa place à elle, où sa règle tient,
par un tirage de la salle). Écrites par tools/contentgen/outremonde.py (région « cite »), puis rendues plus vives comme
toutes les créatures des régions ouvertes (outremonde_durcir.durcir, outremonde_creatures_vives.vivifier : la Cité est dans
leurs régions ouvertes).

Comme les huit premières (tools/assetgen/characters/atelier_outremonde/cite/fiches/_style.md), ce sont des pièces de la ville
qui se sont mises à vivre, nommées d'après les danses et les mots de la mesure, sans tête ni œil, qui bougent par crans.
Chacune a une règle du moteur que la Cité n'avait pas encore, et un tir ou un coup rapide :
  Sur les pavés
    gavotte      Gavotte, une boîte aux lettres de fonte : son clapet levé devant elle arrête les coups de face (bouclier) ;
                 prends-la à revers. Elle crache ses lettres d'acier.
    bourree      Bourrée, une plaque d'égout qui saute de pavé en pavé (movement hop) ; elle retombe en onde qui paralyse.
    gigue        Gigue, un ressort de sommier qui rebondit partout (movement bounce) : sur ses spires Nova rebondit très haut.
    chaconne     Chaconne, un banc de fonte aux lattes d'émail : deux lattes à casser avant sa fonte, un dos nu (armure) ;
                 ses clous partent vite.
    menuet       Menuet, une boîte à musique remontée à bloc : au premier coup son ressort lâche, et trois secondes plus
                 tard elle éclate avec ses sœurs autour (compte à rebours).
    passacaille  Passacaille, un diable de livreur : il charge ; blessé de moitié, il s'emballe (rage).
  Au-dessus des rues (volantes)
    courante     Courante, une petite clé de remontage qui vole : ses coups te démontent un pouvoir quelques secondes (vol).
    canon        Canon, une girouette de toit ; elles vont par deux, reliées : l'une tombée, l'autre la relève (jumeaux liés).
    croche       Croche, un crochet de grue qui fond en piqué ; abattue, elle lâche deux Soupirs (deathSpawn).
    soupir       Soupir, un petit soufflet d'orgue : entre deux temps il n'est plus que de l'air (phase) ; ses bouffées
                 ralentissent.
    tarentelle   Tarentelle, l'aimant d'une grue : elle t'attire vers son cœur, qui blesse (aura d'aimant).
    fugue        Fugue, un plomb de fil à plomb : il fuit et reparaît plus loin (téléportation) ; ses éclats d'acier filent.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy  # noqa: E402

AMETHYST = "#ea5cff"
LUEUR = "#e8b878"
VERT_DE_GRIS = "#7fc4a0"
TIMBRE = dict(gravity=0, projectileRadius=4, hitEffect="charge_spark")


def energy(chance):
    return {"type": "energy_orb", "chance": chance}


def creatures():
    gavotte = enemy(
        "gavotte", "Gavotte",
        "Le petit tambour d'une boîte à musique, descendu de son socle : sa cymbale levée arrête les coups de face, et il "
        "lance ses baguettes d'acier. Passe-lui dans le dos.",
        "ground", [18, 22], 5,
        [_atk("lettre_d_acier", "Baguette d'acier", "projectile", 1, 220, 0.6, 0.2, 0.5, 2.2, *CLASSIC,
              projectile="palette_d_acier", projectileSpeed=280, count=1, spread=0, lead=0.6, origin=[8, -14], knockback=130,
              sound="sounds/story_tick.wav", **TIMBRE),
         _atk("coup_de_clapet", "Coup de cymbale", "melee", 1, 30, 0.45, 0.2, 0.5, 1.6, "telegraph", "attack",
              knockback=180, stun=0.4, sound="sounds/story_tock.wav")],
        speed=30, chase=1.4, knockback=0.5, detect=200, attack_range=220, lose=260, preferred=90, score=220,
        drops=[energy(0.45)], light=AMETHYST, radius=22)
    gavotte["frontShield"] = {"angle": 120, "turnSpeed": 1.6, "sound": "sounds/shield_block.wav"}
    bourree = enemy(
        "bourree", "Bourrée",
        "Une tabatière de laiton qui a sauté de la poche de son maître : elle bondit de pavé en pavé et retombe en claquant "
        "son couvercle, en une onde qui te fige.",
        "ground", [22, 10], 4,
        [_atk("retombee", "Retombée", "slam", 1, 120, 0.55, 0.3, 0.6, 2.2, *CLASSIC, projectileSpeed=220, knockback=170,
              stun=0.4, sound="sounds/golem_slam.wav")],
        movement="hop", speed=56, chase=1.4, hop=320, knockback=0.6, detect=200, attack_range=120, lose=260,
        preferred=60, score=200, drops=[energy(0.4)], light=AMETHYST, radius=22)
    gigue = enemy(
        "gigue", "Gigue",
        "Un petit poids d'horloge monté sur son ressort, qui ne s'arrête plus de sauter : sur ses flancs il cogne, sur son "
        "ressort il te renvoie très haut.",
        "fast", [14, 16], 3,
        [_atk("coup_de_spire", "Coup de spire", "melee", 1, 24, 0.35, 0.2, 0.4, 2.0, *CLASSIC, knockback=170,
              sound="sounds/lever.wav")],
        movement="bounce", speed=100, chase=1.0, knockback=0.3, detect=170, attack_range=24, lose=240, preferred=40,
        score=160, drops=[energy(0.3)], light=AMETHYST, radius=18)
    gigue["bounce"] = {"angle": 60, "gain": 6, "maxSpeed": 170, "bouncyTop": True, "boost": 500}
    chaconne = enemy(
        "chaconne", "Chaconne",
        "Un chariot d'atelier cuirassé de plaques d'émail, qui roule sur ses petites roues : deux plaques à casser par "
        "devant, une poupe sans plaque où bat son cœur. Il tire les rivets de ses plaques.",
        "heavy", [30, 16], 6,
        [_atk("clous_de_latte", "Rivets de plaque", "spread", 1, 230, 0.6, 0.2, 0.5, 2.4, *CLASSIC,
              projectile="picot_tournant", projectileSpeed=280, count=2, spread=14, lead=0.6, origin=[12, -10],
              knockback=130, sound="sounds/story_tick.wav", **{**TIMBRE, "projectileRadius": 4.5}),
         _atk("coup_de_pied_de_banc", "Coup d'étrave", "melee", 1, 34, 0.5, 0.2, 0.6, 1.8, "telegraph", "attack",
              knockback=200, sound="sounds/story_tock.wav")],
        speed=28, chase=1.3, knockback=0.8, detect=200, attack_range=230, lose=260, preferred=100, score=240,
        drops=[energy(0.5)], light=AMETHYST, radius=24)
    chaconne["armorPlates"] = {"plates": 2, "plateHp": 1, "weakBack": True}
    menuet = enemy(
        "menuet", "Menuet",
        "Une burette d'huile des ateliers, qui trotte sur ses deux pieds, sa mèche sur le dos. Au premier coup sa mèche "
        "s'allume : trois secondes, et elle éclate avec toutes ses sœurs autour.",
        "ground", [16, 14], 3,
        [_atk("pointe_de_cylindre", "Coup de bec", "melee", 1, 26, 0.5, 0.2, 0.5, 2.0, *CLASSIC, knockback=160,
              sound="sounds/story_tick.wav")],
        speed=26, chase=1.2, knockback=0.5, detect=160, attack_range=26, lose=230, preferred=40, score=170,
        drops=[energy(0.35)], light=AMETHYST, radius=22)
    menuet["fuse"] = {"seconds": 3, "trigger": "hit", "radius": 56, "damage": 2, "knockback": 280, "chain": True,
                      "effect": "charge_spark", "sound": "sounds/story_gong.wav"}
    passacaille = enemy(
        "passacaille", "Passacaille",
        "Un poids de fonte d'une horloge de clocher, descendu de sa chaîne sur trois pattes : il fonce droit sur toi, et "
        "blessé de moitié, il s'emballe.",
        "ground", [18, 20], 5,
        [_atk("ruee_du_diable", "Ruée du poids", "charge", 1, 160, 0.55, 0.6, 0.7, 2.4, *CLASSIC, lungeSpeed=320,
              minRange=30, knockback=220, sound="sounds/story_chain.wav"),
         _atk("coup_de_brancard", "Coup de poids", "melee", 1, 30, 0.45, 0.2, 0.5, 1.6, "telegraph", "attack",
              knockback=190, sound="sounds/story_tock.wav")],
        speed=52, chase=1.5, knockback=0.4, detect=210, attack_range=160, lose=270, preferred=40, score=230,
        drops=[energy(0.45)], light=AMETHYST, radius=22)
    passacaille["enrage"] = {"hpRatio": 0.5, "speedMultiplier": 1.6, "cooldownMultiplier": 0.5, "damageMultiplier": 1.0,
                             "tint": "#f07cff", "anim": "rage"}
    courante = enemy(
        "courante", "Courante",
        "Un boîtier de montre refermé qui vole sur deux pales d'acier : ses coups te démontent un pouvoir quelques secondes. "
        "Abats-le, il te revient.",
        "flying", [16, 10], 3,
        [_atk("tour_de_courante", "Coup de boîtier", "lunge", 1, 110, 0.5, 0.3, 0.5, 2.4, *CLASSIC, lungeSpeed=360, minRange=0,
              knockback=150, sound="sounds/lever.wav")],
        flying=True, movement="fly", speed=62, chase=1.5, knockback=0.2, detect=210, attack_range=110, lose=270,
        score=210, drops=[energy(0.45)], light=AMETHYST, radius=22)
    courante["stealPower"] = {"seconds": 6}
    canon = enemy(
        "canon", "Canon",
        "Une clochette de table qui sonne pour personne. Elles vont par deux, reliées : abats l'une, l'autre la relève "
        "si tu ne frappes pas aussi la seconde à temps.",
        "flying", [18, 16], 3,
        [_atk("coup_de_girouette", "Volée de clochette", "spread", 1, 220, 0.55, 0.2, 0.5, 2.4, *CLASSIC,
              projectile="picot_tournant", projectileSpeed=300, count=2, spread=20, lead=0.6, origin=[6, 0], knockback=120,
              sound="sounds/story_tick.wav", **{**TIMBRE, "projectileRadius": 4.5})],
        flying=True, movement="fly", reaction="keepDistance", speed=48, chase=1.2, knockback=0.2, detect=220,
        attack_range=220, lose=280, preferred=110, score=200, drops=[energy(0.4)], light=AMETHYST, radius=22)
    canon["link"] = {"reviveSeconds": 4, "beamDamage": 1, "beamColor": "#a071c4", "range": 220}
    croche = enemy(
        "croche", "Croche",
        "Un crochet de grue resté au bout de sa chaîne : il fond sur toi en piqué. Abattu, il lâche les deux Soupirs qu'il "
        "portait.",
        "flying", [14, 18], 3,
        [_atk("pique_de_croche", "Piqué", "dive", 1, 130, 0.55, 0.2, 0.45, 2.4, *CLASSIC, lungeSpeed=400, count=1,
              radius=60, lead=0.2, knockback=170, sound="sounds/story_chain.wav")],
        flying=True, movement="fly", speed=60, chase=1.5, knockback=0, detect=220, attack_range=130, lose=280, score=200,
        drops=[energy(0.35)], light=AMETHYST, radius=20)
    croche["deathSpawn"] = {"id": "soupir", "count": 2}
    soupir = enemy(
        "soupir", "Soupir",
        "Un petit soufflet d'orgue qui respire encore : entre deux temps il n'est plus que de l'air, et les coups le "
        "traversent. Ses bouffées alourdissent.",
        "flying", [14, 12], 2,
        [_atk("bouffee", "Bouffée", "projectile", 1, 200, 0.55, 0.2, 0.5, 2.6, *CLASSIC, projectile="tintement",
              projectileSpeed=260, count=1, spread=0, lead=0.5, origin=[6, 0], knockback=110, slow=0.5, slowDuration=1.4,
              sound="sounds/inhale.wav", **{**TIMBRE, "projectileRadius": 5})],
        flying=True, movement="fly", reaction="keepDistance", speed=44, chase=1.2, knockback=0.3, detect=210,
        attack_range=200, lose=270, preferred=100, score=160, drops=[energy(0.3)], light=AMETHYST, radius=20)
    soupir["phase"] = {"phaseSeconds": 1.6, "cycleSeconds": 4.8, "telegraph": 0.4}
    tarentelle = enemy(
        "tarentelle", "Tarentelle",
        "Une bobine des filatures qui plane au bout de son fil : elle t'enroule vers son cœur, et son cœur mord. Cours "
        "contre elle.",
        "flying", [22, 14], 5,
        [_atk("eclat_d_aimant", "Bout de fil", "projectile", 1, 240, 0.55, 0.2, 0.5, 2.2, *CLASSIC,
              projectile="dent_de_compte", projectileSpeed=300, count=1, spread=0, lead=0.6, origin=[0, 6],
              knockback=130, stun=0.3, sound="sounds/lever.wav", **{**TIMBRE, "projectileRadius": 5})],
        flying=True, movement="fly", reaction="keepDistance", speed=34, chase=1.2, knockback=0.6, detect=220,
        attack_range=240, lose=280, preferred=120, score=230, drops=[energy(0.5)], light=AMETHYST, radius=26)
    tarentelle["pullAura"] = {"radius": 110, "strength": 60, "coreRadius": 14, "coreDamage": 1}
    fugue = enemy(
        "fugue", "Fugue",
        "L'éteignoir de la chapelle, qui a filé de son clou : il disparaît, reparaît plus loin et lance ses éclats d'acier.",
        "flying", [12, 16], 3,
        [_atk("eclats_de_plomb", "Éclats d'éteignoir", "spread", 1, 230, 0.55, 0.2, 0.5, 2.2, *CLASSIC,
              projectile="palette_d_acier", projectileSpeed=320, count=3, spread=22, lead=0.6, origin=[0, 4],
              knockback=120, sound="sounds/story_tick.wav", **TIMBRE)],
        flying=True, movement="fly", reaction="keepDistance", speed=50, chase=1.2, knockback=0.2, detect=220,
        attack_range=230, lose=280, preferred=110, score=210, drops=[energy(0.4)], light=AMETHYST, radius=22)
    fugue["powers"]["teleport"] = {"enabled": True, "cooldown": 4.0, "range": 110}
    return [gavotte, bourree, gigue, chaconne, menuet, passacaille, courante, canon, soupir, croche, tarentelle, fugue]  # (le Soupir avant la Croche qui le lâche)
