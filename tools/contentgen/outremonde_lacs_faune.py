"""Les Lacs du dessous, « toutes les entités définitives » (2.248) : onze créatures de plus (vingt créatures ordinaires, la
monture à part), réparties dans les salles de la région, celles sous l'eau comprises, par tools/levelgen/outremonde_lacs_boss.py
(NOUVELLES : chacune prend la place d'une créature déjà posée de même allure, par un tirage à elle ; rien d'autre ne bouge).
Écrites par tools/contentgen/outremonde.py (région « lacs »), puis rendues plus vives comme toutes les créatures des régions
ouvertes (outremonde_durcir.durcir, outremonde_creatures_vives.vivifier).

Chacune a une règle du moteur que les Lacs n'avaient pas encore, et un tir ou un coup rapide :
  Sur les rives
    vasard       Vasard, une larve de vase : il crache une boue qui colle, s'enfonce et ressort près de toi (téléportation).
    ecrevine     Écrevine, une écrevisse pâle : ses pinces en avant arrêtent les coups de face (bouclier) ; prends-la à revers.
    grenouve     Grenouve, une grenouille aveugle qui saute (movement hop) et lance sa langue : elle ralentit.
    limnette     Limnette, une limnée à coquille : deux plaques de coquille à casser, un dos tendre ; son crachat empoisonne.
    bouillonne   Bouillonne, une source chaude qui bout sur la rive (tourelle) : ses jets bouillants brûlent.
  Au-dessus des lacs (volantes) et sous l'eau
    alevine      Alevine, un alevin pâle qui fond sur toi en piqué ; blessé de moitié, il entre en rage.
    medusette    Médusette, une petite méduse : par moments elle n'est plus que de l'eau (phase) ; ses aiguilles empoisonnent.
    lampriole    Lampriole, une lamproie : sa ventouse te prend un pouvoir quelques secondes (vol de pouvoir).
    anguillette  Anguillette, une petite anguille électrique : ses étincelles paralysent un instant.
    nacrelle     Nacrelle, une phalène de nacre : son éventail d'éclats est très rapide ; abattue, elle libère les deux
                 Alevines qui dormaient sous ses ailes (deathSpawn).
    leurrine     Leurrine, une baudroie des abysses : son leurre ressemble à un éclat ; approche, et la gueule s'ouvre.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy  # noqa: E402

CORAL = "#ff9a8c"
ABYSSE = "#7fe8ff"
VENIN = "#b8e05a"
ORANGE = "#ffb45a"
SPARK = "#fff27a"
VIOLET = "#c9a8e8"
NACRE = "#a39fab"


def energy(chance):
    return {"type": "energy_orb", "chance": chance}


def creatures():
    vasard = enemy(
        "vasard", "Vasard",
        "Une larve de vase qui rampe au bord des lacs : elle crache une boue qui colle aux pieds, puis s'enfonce et ressort "
        "tout près de toi.",
        "ground", [18, 12], 4,
        [_atk("crachat_de_boue", "Crachat de boue", "arc", 1, 190, 0.55, 0.2, 0.5, 2.4, *CLASSIC, minRange=30,
              projectile="boule_vase", projectileSpeed=240, gravity=520, count=1, spread=0, lead=0.6, origin=[6, -8],
              projectileRadius=6, knockback=140, slow=0.5, slowDuration=1.4, hitEffect="splash_water",
              sound="sounds/slime_split.wav")],
        speed=38, chase=1.4, knockback=0.3, detect=190, attack_range=190, lose=260, preferred=90, score=200,
        drops=[energy(0.4)], light=VENIN, radius=22)
    vasard["powers"]["teleport"] = {"enabled": True, "cooldown": 4.0, "range": 100}
    ecrevine = enemy(
        "ecrevine", "Écrevine",
        "Une écrevisse pâle des grottes : ses pinces levées devant elle arrêtent les coups de face. Passe-lui dans le dos.",
        "ground", [20, 12], 5,
        [_atk("pince_d_ecrevine", "Coup de pinces", "melee", 1, 30, 0.45, 0.2, 0.5, 1.6, *CLASSIC, knockback=190,
              sound="sounds/shell_shatter.wav"),
         _atk("recul_d_ecrevine", "Coup de queue", "lunge", 1, 90, 0.5, 0.3, 0.6, 3.0, "telegraph", "attack",
              lungeSpeed=300, minRange=20, knockback=200)],
        speed=44, chase=1.5, knockback=0.4, detect=190, attack_range=40, lose=260, preferred=40, score=220,
        drops=[energy(0.4)], light=CORAL, radius=22)
    ecrevine["frontShield"] = {"angle": 120, "turnSpeed": 1.6, "sound": "sounds/shield_block.wav"}
    grenouve = enemy(
        "grenouve", "Grenouve",
        "Une grenouille sans yeux, blanche comme la craie : elle bondit de rive en rive et lance sa langue, qui colle.",
        "ground", [14, 12], 3,
        [_atk("langue_collante", "Langue collante", "lunge", 1, 110, 0.45, 0.25, 0.5, 2.2, *CLASSIC, lungeSpeed=340,
              minRange=0, knockback=170, slow=0.5, slowDuration=1.5)],
        movement="hop", speed=60, chase=1.4, hop=300, knockback=0.2, detect=200, attack_range=110, lose=260,
        preferred=70, score=190, drops=[energy(0.35)], light=CORAL, radius=20)
    limnette = enemy(
        "limnette", "Limnette",
        "Une limnée des grottes sous sa coquille de tuf : deux plaques à briser avant d'atteindre sa chair ; son crachat "
        "empoisonne.",
        "ground", [16, 14], 4,
        [_atk("crachat_acide", "Crachat acide", "projectile", 1, 200, 0.6, 0.2, 0.5, 2.4, *CLASSIC,
              projectile="aiguille_meduse", projectileSpeed=260, gravity=0, count=1, spread=0, lead=0.5, origin=[8, -8],
              projectileRadius=4, knockback=120, poison=3.0, hitEffect="splash_water", sound="sounds/spore_spit.wav")],
        speed=24, chase=1.3, knockback=0.6, detect=190, attack_range=200, lose=260, preferred=110, score=220,
        drops=[energy(0.45)], light=VENIN, radius=22)
    limnette["armorPlates"] = {"plates": 2, "plateHp": 1, "weakBack": True}
    bouillonne = enemy(
        "bouillonne", "Bouillonne",
        "Une source chaude qui bout sur la rive, la gueule ouverte dans son tuf : ses jets d'eau bouillante brûlent. Plonge "
        "pour éteindre la brûlure.",
        "turret", [20, 14], 6,
        [_atk("jet_bouillant", "Jet bouillant", "eruption", 1, 220, 0.6, 0.3, 0.5, 2.4, *CLASSIC, projectile="eau_bouillante",
              projectileSpeed=320, count=2, spread=50, stagger=0, lead=0.4, projectileRadius=6, knockback=150, burn=2.0,
              warningEffect="eruption_warning_spore", eruptionEffect="splash_water", hitEffect="splash_water",
              sound="sounds/inhale.wav")],
        movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1.0, detect=220, attack_range=220,
        lose=280, preferred=0, mult={"wave": 0.5}, score=230, drops=[energy(0.5)], light=ORANGE, radius=28)
    alevine = enemy(
        "alevine", "Alevine",
        "Un alevin pâle qui fond sur toi en piqué, sous l'eau comme dans l'air humide des grottes ; blessé, il entre en "
        "rage.",
        "flying", [12, 8], 2,
        [_atk("pique_d_alevine", "Piqué", "dive", 1, 120, 0.55, 0.2, 0.45, 2.4, *CLASSIC, lungeSpeed=380, count=1,
              radius=60, lead=0.2, knockback=160)],
        flying=True, movement="fly", speed=70, chase=1.5, knockback=0, detect=220, attack_range=120, lose=280, score=170,
        drops=[energy(0.3)], light=ABYSSE, radius=20)
    alevine["enrage"] = {"hpRatio": 0.5, "speedMultiplier": 1.6, "cooldownMultiplier": 0.5, "damageMultiplier": 1.0,
                         "tint": "#ff9a8c", "anim": "rage"}
    medusette = enemy(
        "medusette", "Médusette",
        "Une petite méduse qui dérive : par moments elle n'est plus que de l'eau, et les coups la traversent. Ses aiguilles "
        "empoisonnent.",
        "flying", [14, 16], 3,
        [_atk("aiguilles_de_medusette", "Aiguilles", "spread", 1, 200, 0.6, 0.2, 0.5, 2.6, *CLASSIC,
              projectile="aiguille_meduse", projectileSpeed=280, gravity=0, count=2, spread=20, lead=0.5, origin=[0, 4],
              projectileRadius=4, knockback=110, poison=3.0, hitEffect="splash_water", sound="sounds/spore_spit.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=40, chase=1.2, knockback=0.3, detect=210,
        attack_range=200, lose=270, preferred=100, score=200, drops=[energy(0.4)], light=VIOLET, radius=24)
    medusette["phase"] = {"phaseSeconds": 1.8, "cycleSeconds": 4.8, "telegraph": 0.6}
    lampriole = enemy(
        "lampriole", "Lampriole",
        "Une lamproie qui nage vers toi la bouche ouverte : sa ventouse te prend un pouvoir quelques secondes. Abats-la, il "
        "te revient.",
        "flying", [22, 8], 3,
        [_atk("ventouse", "Ventouse", "lunge", 1, 100, 0.5, 0.3, 0.5, 2.6, *CLASSIC, lungeSpeed=340, minRange=0,
              knockback=150)],
        flying=True, movement="fly", speed=60, chase=1.5, knockback=0.2, detect=210, attack_range=100, lose=270,
        score=210, drops=[energy(0.45)], light=CORAL, radius=22)
    lampriole["stealPower"] = {"seconds": 6}
    anguillette = enemy(
        "anguillette", "Anguillette",
        "Une petite anguille électrique qui ondule dans l'eau noire : ses étincelles te figent un instant.",
        "flying", [24, 8], 3,
        [_atk("etincelles_d_anguillette", "Étincelles", "projectile", 1, 230, 0.55, 0.2, 0.5, 2.2, *CLASSIC,
              projectile="etincelle_anguille", projectileSpeed=330, gravity=0, count=1, spread=0, lead=0.6, origin=[10, -2],
              projectileRadius=5, knockback=130, stun=0.4, hitEffect="charge_spark", sound="sounds/laser_fire.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=56, chase=1.3, knockback=0.2, detect=230,
        attack_range=230, lose=290, preferred=110, score=210, drops=[energy(0.4)], light=SPARK, radius=24)
    nacrelle = enemy(
        "nacrelle", "Nacrelle",
        "Une phalène de nacre qui vole au ras des lacs : son éventail d'éclats part très vite. Abattue, elle libère deux "
        "alevins qui dormaient sous ses ailes.",
        "flying", [16, 12], 3,
        [_atk("eventail_de_nacre", "Éventail de nacre", "spread", 1, 220, 0.55, 0.2, 0.5, 2.6, *CLASSIC,
              projectile="nacre_tournante", projectileSpeed=320, gravity=0, count=3, spread=24, lead=0.6, origin=[4, 0],
              projectileRadius=4, knockback=120, hitEffect="ice_burst", sound="sounds/shell_shatter.wav")],
        flying=True, movement="fly", reaction="keepDistance", speed=54, chase=1.2, knockback=0.2, detect=220,
        attack_range=220, lose=280, preferred=110, score=210, drops=[energy(0.4)], light=NACRE, radius=22)
    nacrelle["deathSpawn"] = {"id": "alevine", "count": 2}
    leurrine = enemy(
        "leurrine", "Leurrine",
        "Une baudroie des abysses au leurre pâle : dans le noir, son leurre ressemble à un éclat. Approche, et la gueule "
        "s'ouvre.",
        "flying", [20, 16], 5,
        [_atk("gueule_de_leurrine", "Gueule", "lunge", 1, 90, 0.45, 0.3, 0.6, 2.2, *CLASSIC, lungeSpeed=320, minRange=0,
              knockback=190)],
        flying=True, movement="fly", speed=40, chase=1.4, knockback=0.5, detect=120, attack_range=90, lose=240,
        preferred=50, score=220, drops=[energy(0.5)], light=ABYSSE, radius=24)
    leurrine["disguise"] = {"as": "shard", "revealRange": 56, "anim": "reveal"}
    return [vasard, ecrevine, grenouve, limnette, bouillonne, alevine, medusette, lampriole, anguillette, nacrelle, leurrine]
