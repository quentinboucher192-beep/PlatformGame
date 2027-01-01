"""Les Sables creux, deuxième vague (1er janvier) : douze créatures de plus (vingt en tout), comme la 2.231 aux Racines.
Chacune joue d'une règle que le moteur sait déjà (aucune règle de simulation ne change) et porte un effet néfaste propre
à sa nature ; leurs tirs partent vite (ils passent ensuite par outremonde_durcir, comme toutes les créatures ordinaires :
× 1,5, jamais plus de 420 px/s). Écrites dans data/enemies par tools/contentgen/outremonde.py (région « sables ») ; posées
dans les salles de la région par tools/levelgen/outremonde_sables.py (peupler, seconde vague : sur les places restées
libres, rien de ce qui était posé ne bouge).

  grainier     Grainier, la puce des sables : elle bondit (« hop ») et rue du sable qui ralentit.
  scarabelle   Scarabelle : un scarabée-bijou dont la carapace arrête les coups de face (« frontShield ») ; il roule.
  mirageole    Mirageole : un mirage qui prend l'air d'un orbe d'énergie (« disguise ») et brûle qui s'approche.
  cliquette    Cliquette : un grillon de sel qui éclate quand on le frappe (« fuse », au coup), et ses voisins avec.
  entonnelle   Entonnelle : un petit entonnoir de sable qui attire (« pullAura ») et crache des geysers.
  lezardune    Lézardune : un lézard des dunes qui enrage à mi-vie (« enrage ») ; son crachat brûle.
  scorpillon   Scorpillon : un petit scorpion d'ambre qui sort de son œuf (« egg ») ; son dard empoisonne.
  charognette  Charognette : un jeune charognard qui pique et lâche des plumes-lames.
  chapardune   Chapardune : une gerboise voleuse qui te prend un pouvoir (« stealPower ») et saute ailleurs (« teleport »).
  ecaillon     Écaillon : un roule-en-boule cuirassé de plaques (« armorPlates ») ; son dos est faible.
  vitrelle     Vitrelle : un esprit de verre qui saute de place en place (« teleport ») ; son rayon paralyse.
  miroitine    Miroitine : la chaleur qui danse : elle passe au travers de tout un moment (« phase ») ; son onde brûle.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy  # noqa: E402

FULGURITE = "#08f0e2"
GEYSER = dict(projectile="jet_sable", projectileRadius=6, warningEffect="shockwave_dust", eruptionEffect="burrow_dirt",
              hitEffect="burrow_dirt")
MOTTE = dict(projectile="motte_lourde", projectileRadius=5, hitEffect="burrow_dirt", sound="sounds/slime_split.wav")


def _sons(hurt="enemy_hurt", death="enemy_death", alert="enemy_alert"):
    return {"hurt": f"sounds/{hurt}.wav", "death": f"sounds/{death}.wav", "alert": f"sounds/{alert}.wav"}


def _e(chance):
    return {"type": "energy_orb", "chance": chance}


def _h(chance):
    return {"type": "health_orb", "chance": chance}


def toutes():
    grainier = enemy(
        "grainier", "Grainier",
        "Une puce des sables grosse comme un poing : elle bondit sans cesse et te rue du sable dans les jambes.",
        "ground", [12, 12], 3,
        [_atk("ruade_de_sable", "Ruade de sable", "arc", 1, 170, 0.55, 0.2, 0.5, 2.2, *CLASSIC, minRange=30,
              projectileSpeed=220, gravity=620, count=2, spread=18, lead=0.6, origin=[4, -6], knockback=120,
              slow=0.55, slowDuration=1.4, **MOTTE),
         _atk("morsure_de_puce", "Morsure de puce", "melee", 1, 16, 0.4, 0.15, 0.4, 1.2, *CLASSIC, knockback=130)],
        movement="hop", hop=260, reaction="chase", speed=40, chase=1.4, knockback=0, detect=170, attack_range=150,
        lose=240, preferred=60, score=110, drops=[_e(0.3)], light=FULGURITE, radius=18)
    scarabelle = enemy(
        "scarabelle", "Scarabelle",
        "Un scarabée-bijou aux élytres de verre vert : de face, sa carapace arrête tes coups ; il se roule en boule et "
        "fonce.", "heavy", [20, 16], 5,
        [_atk("roulade_de_bijou", "Roulade de bijou", "shell", 2, 240, 0.6, 0.3, 0.4, 2.6, "telegraph_roulade", "roulade",
              lungeSpeed=290, bounces=1, duration=1.0, vulnerability=1.5, armor=0.35, knockback=220, stun=0.35,
              sound="sounds/dash.wav"),
         _atk("coup_d_elytre", "Coup d'élytre", "melee", 1, 22, 0.45, 0.15, 0.5, 1.5, *CLASSIC, knockback=170)],
        movement="guard", reaction="chase", speed=30, chase=1.4, knockback=0.6, detect=170, attack_range=200, lose=240,
        preferred=40, mult={"ground_pound": 1.5}, score=200, drops=[_e(0.4), _h(0.2)], light=FULGURITE, radius=24,
        sounds=_sons(hurt="shield_block", death="shell_shatter"))
    scarabelle["frontShield"] = {"angle": 140, "turnSpeed": 1.6, "sound": "sounds/shield_block.wav"}
    mirageole = enemy(
        "mirageole", "Mirageole",
        "Un mirage qui a pris l'air d'un orbe d'énergie : approche-toi, il se déchire et te brûle.",
        "ground", [14, 14], 3,
        [_atk("brulure_du_mirage", "Brûlure du mirage", "lunge", 2, 90, 0.45, 0.35, 0.6, 1.6, *CLASSIC, lungeSpeed=300,
              knockback=180, burn=2.0, sound="sounds/burn_hit.wav")],
        movement="patrol", reaction="chase", speed=44, chase=1.5, knockback=0, detect=150, attack_range=90, lose=240,
        preferred=30, score=170, drops=[_e(0.5)], light="#ffe08a", radius=26)
    mirageole["disguise"] = {"as": "energy_orb", "revealRange": 56, "anim": "reveal"}
    cliquette = enemy(
        "cliquette", "Cliquette",
        "Un grillon de sel blanc qui crisse sur les dalles : frappe-le, et il éclate en une gerbe de sel qui fait éclater "
        "ses voisins.", "ground", [14, 12], 2,
        [_atk("saut_de_sel", "Saut de sel", "leap", 1, 140, 0.5, 0.3, 0.5, 2.0, *CLASSIC, leapTime=0.6,
              projectileSpeed=160, knockback=160, slow=0.55, slowDuration=1.4),
         _atk("crissement", "Crissement", "spread", 1, 160, 0.55, 0.2, 0.5, 2.6, *CLASSIC, minRange=30,
              projectile="note_sel", projectileSpeed=240, gravity=0, count=3, spread=30, projectileRadius=4,
              origin=[6, -6], knockback=130, hitEffect="rock_shatter")],
        movement="patrol", reaction="chase", speed=36, chase=1.4, knockback=0, detect=160, attack_range=150, lose=240,
        preferred=60, score=150, drops=[_e(0.3)], light="#e8f6ee", radius=20,
        sounds=_sons(death="shell_shatter"))
    cliquette["fuse"] = {"seconds": 2.5, "trigger": "hit", "radius": 48, "damage": 2, "knockback": 260, "chain": True,
                         "effect": "rock_shatter", "sound": "sounds/shell_shatter.wav"}
    entonnelle = enemy(
        "entonnelle", "Entonnelle",
        "Un petit entonnoir de sable qui tourne sur lui-même : il t'attire vers son fond et crache des geysers.",
        "turret", [24, 10], 5,
        [_atk("geysers_d_entonnoir", "Geysers d'entonnoir", "eruption", 1, 150, 0.6, 0.3, 0.6, 2.8, *CLASSIC,
              minRange=30, projectileSpeed=220, gravity=560, count=3, spread=26, stagger=0.12, lead=0.4, knockback=170,
              **GEYSER),
         _atk("happe", "Happe", "melee", 2, 20, 0.4, 0.2, 0.5, 1.4, *CLASSIC, knockback=200, slow=0.5, slowDuration=1.8)],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=170, attack_range=150, lose=250,
        score=190, drops=[_e(0.4), _h(0.2)], light=FULGURITE, radius=30)
    entonnelle["pullAura"] = {"radius": 100, "strength": 55, "coreRadius": 14, "coreDamage": 1}
    lezardune = enemy(
        "lezardune", "Lézardune",
        "Un lézard couleur de dune, vif comme l'éclair : blessé, il enrage et crache un jet brûlant.",
        "fast", [24, 12], 4,
        [_atk("coup_de_queue", "Coup de queue", "lunge", 1, 80, 0.45, 0.3, 0.5, 1.6, *CLASSIC, lungeSpeed=300,
              knockback=180),
         _atk("crachat_brulant", "Crachat brûlant", "projectile", 1, 190, 0.5, 0.2, 0.45, 2.2, *CLASSIC, minRange=40,
              projectile="eclat_verre", projectileSpeed=260, gravity=0, projectileRadius=4, lead=0.6, origin=[10, -5],
              knockback=130, burn=1.6, hitEffect="fire_burst")],
        movement="patrol", reaction="chase", speed=60, chase=1.6, knockback=0, detect=180, attack_range=180, lose=260,
        preferred=60, score=180, drops=[_e(0.4)], light="#ff9a5a", radius=22)
    lezardune["enrage"] = {"hpRatio": 0.5, "speedMultiplier": 1.6, "cooldownMultiplier": 0.5, "damageMultiplier": 1.0,
                           "tint": "#ff9060", "anim": "rage"}
    scorpillon = enemy(
        "scorpillon", "Scorpillon",
        "Un petit scorpion d'ambre sorti d'un œuf de résine : son dard part plus vite que toi, et il empoisonne.",
        "ground", [18, 12], 3,
        [_atk("dard_de_scorpillon", "Dard de scorpillon", "projectile", 1, 200, 0.5, 0.2, 0.45, 2.0, *CLASSIC,
              minRange=40, projectile="dard_ambre", projectileSpeed=260, gravity=0, projectileRadius=4, lead=0.6,
              origin=[2, -10], knockback=130, poison=4.0, hitEffect="rock_shatter"),
         _atk("pincee", "Pince d'ambre", "melee", 1, 18, 0.4, 0.15, 0.4, 1.3, *CLASSIC, knockback=150)],
        movement="patrol", reaction="chase", speed=40, chase=1.4, knockback=0, detect=170, attack_range=180, lose=240,
        preferred=70, score=160, drops=[_e(0.3), _h(0.15)], light="#f7b548", radius=22)
    scorpillon["egg"] = {"hatchSeconds": 4, "hp": 3, "anim": "egg", "size": [14, 12]}
    charognette = enemy(
        "charognette", "Charognette",
        "Un jeune charognard aux plumes poussiéreuses : il pique sur toi et lâche ses premières plumes-lames.",
        "flying", [18, 14], 3,
        [_atk("pique_de_charognette", "Piqué", "dive", 1, 220, 0.5, 0.2, 0.5, 2.0, *CLASSIC, lungeSpeed=430, count=1,
              radius=60, lead=0.5, knockback=170, poison=3.0),
         _atk("plumes_jetees", "Plumes jetées", "spread", 1, 200, 0.55, 0.2, 0.5, 2.6, *CLASSIC, minRange=50,
              projectile="plume_os", projectileSpeed=250, gravity=0, count=3, spread=24, projectileRadius=4,
              origin=[4, 4], knockback=130, hitEffect="slam_dust")],
        flying=True, movement="fly", reaction="chase", speed=54, chase=1.4, knockback=0, detect=190, attack_range=200,
        lose=260, preferred=80, mult={"wave": 1.5}, score=170, drops=[_e(0.4)], light="#efe4c8", radius=24,
        sounds=_sons(alert="bat_screech"))
    chapardune = enemy(
        "chapardune", "Chapardune",
        "Une gerboise aux longues oreilles et aux doigts agiles : elle te vole un pouvoir d'un coup de patte et saute "
        "ailleurs avant que tu la rattrapes.", "fast", [14, 14], 3,
        [_atk("larcin", "Larcin", "melee", 1, 18, 0.4, 0.15, 0.4, 1.4, *CLASSIC, knockback=140),
         _atk("bond_de_gerboise", "Bond de gerboise", "leap", 1, 150, 0.45, 0.3, 0.5, 2.0, *CLASSIC, leapTime=0.55,
              projectileSpeed=180, knockback=160)],
        movement="hop", hop=300, reaction="chase", speed=54, chase=1.6, knockback=0, detect=180, attack_range=150,
        lose=260, preferred=30, score=190, drops=[_e(0.5)], light="#ffd69a", radius=20)
    chapardune["stealPower"] = {"seconds": 6}
    chapardune["powers"]["teleport"] = {"enabled": True, "cooldown": 3.5, "range": 96}
    ecaillon = enemy(
        "ecaillon", "Écaillon",
        "Une bête cuirassée de plaques de grès : brise ses plaques une à une, ou frappe-la dans le dos, où elle n'en a "
        "pas. Elle se roule en boule et te fonce dessus.", "heavy", [26, 16], 6,
        [_atk("boule_d_ecailles", "Boule d'écailles", "shell", 2, 260, 0.6, 0.3, 0.45, 2.8, "telegraph_roulade",
              "roulade", lungeSpeed=300, bounces=1, duration=1.1, vulnerability=1.5, armor=0.35, knockback=240,
              stun=0.4, sound="sounds/dash.wav"),
         _atk("coup_de_plaque", "Coup de plaque", "melee", 1, 22, 0.45, 0.15, 0.5, 1.6, *CLASSIC, knockback=190)],
        movement="guard", reaction="chase", speed=30, chase=1.4, knockback=0.8, detect=170, attack_range=200, lose=240,
        preferred=40, mult={"ground_pound": 1.5}, score=230, drops=[_e(0.5), _h(0.25)], light=FULGURITE, radius=26,
        sounds=_sons(hurt="shield_block", death="shell_shatter"))
    ecaillon["armorPlates"] = {"plates": 3, "plateHp": 2, "weakBack": True}
    vitrelle = enemy(
        "vitrelle", "Vitrelle",
        "Un esprit de verre né d'une fulgurite : il saute d'un éclat de lumière à l'autre, et son rayon te cloue sur "
        "place.", "flying", [14, 16], 3,
        [_atk("rayon_vitreux", "Rayon vitreux", "laser", 1, 150, 0.6, 0.5, 0.5, 2.6, *CLASSIC, laserLength=150,
              sweepDegrees=30, origin=[6, -8], color=FULGURITE, beamTexture="star", beamWidth=6, knockback=140,
              stun=0.5, sound="sounds/laser_fire.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=50, chase=1.3, knockback=0, detect=190,
        attack_range=140, lose=260, preferred=90, mult={"wave": 1.5}, score=190, drops=[_e(0.5)], light=FULGURITE,
        radius=30)
    vitrelle["powers"]["teleport"] = {"enabled": True, "cooldown": 3.0, "range": 110}
    miroitine = enemy(
        "miroitine", "Miroitine",
        "La chaleur qui danse au-dessus du sable, devenue bête : un moment, tout passe au travers d'elle ; puis son onde "
        "brûlante part en anneau.", "flying", [16, 18], 4,
        [_atk("onde_de_chaleur", "Onde de chaleur", "ring", 1, 110, 0.65, 1.0, 0.6, 3.0, *CLASSIC, projectileSpeed=200,
              radius=140, spread=60, knockback=150, projectile="tourbillon", burn=1.6),
         _atk("effleurement", "Effleurement", "lunge", 1, 80, 0.45, 0.3, 0.5, 1.6, *CLASSIC, lungeSpeed=280,
              knockback=160, burn=1.6)],
        flying=True, movement="fly", reaction="chase", speed=48, chase=1.4, knockback=0, detect=180, attack_range=110,
        lose=250, preferred=60, score=200, drops=[_e(0.4), _h(0.2)], light="#ffe08a", radius=28)
    miroitine["phase"] = {"cycleSeconds": 5.0, "phaseSeconds": 1.8, "telegraph": 0.6}
    return [grainier, scarabelle, mirageole, cliquette, entonnelle, lezardune, scorpillon, charognette, chapardune,
            ecaillon, vitrelle, miroitine]
