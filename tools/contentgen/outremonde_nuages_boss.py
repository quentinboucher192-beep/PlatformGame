"""Les boss de la Mer de nuages (2.240) : trois volants, chacun son arène au-dessus du trou noir (tools/levelgen/
outremonde_nuages_boss.py), écrits dans data/enemies par tools/contentgen/outremonde.py (région « nuages »).

  L'Éclairaie (eclairaie), une raie d'orage : elle plonge sur Nova et laisse derrière elle des traînées de foudre qui blessent
      un moment (un piqué à « trail » : « shock », simulation 49).
  Le Fileciel (fileciel), un cerf-volant noir : son fil balaie la salle (la lame d'ailes du moteur, « sweep » : basse, on saute
      par-dessus ; haute, on passe dessous) ; on le frappe quand il se pose sur un nuage (« perch ») ou quand son fil se prend
      dans les nuages après un balayage (« vulnerability » sur un « sweep », simulation 49) : ailleurs, sa toile tendue amortit
      les coups (× 0,5).
  La Mère-Brume (mere_brume), une méduse de brume : frappée à bout, elle se divise (« deathSpawn » sur un boss, simulation 49)
      en deux Brumelines, qui se divisent chacune en deux Brumettes ; chacune a moins de PV. Le combat est gagné quand la
      dernière Brumette tombe.

Tout s'annonce (0,7 s au moins) et rien n'est inévitable depuis un nuage : chacun se bat sans pouvoir rare (le Dash et le
Triple saut des Nuages suffisent, l'Hélico n'y est pas nécessaire : tests/test_nuages_boss.cpp).
"""
from bosses import _atk  # noqa: E402
from drakonys import enemy, phase  # noqa: E402

SKY, STORM, VIOLET = "#ffe066", "#8e9cc8", "#b4b0ec"
SOOT, SOOT_RED = "#5c6898", "#ff7c6a"
BRUME, BRUME_PALE, AUBE = "#dcd8f8", "#f4f2ff", "#f0a0c0"


def _sons(cri="boss_roar"):
    return {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/%s.wav" % cri, "alert": "sounds/%s.wav" % cri}


def _boss(d, title, color, phases, enrage=75):
    d["boss"] = {"title": title, "barColor": color, "enrageTime": enrage, "phases": phases}
    # 31 décembre : des seigneurs des lieux, comme ceux des Racines ; le gardien de la région reste le Berger des lunes (le
    # bestiaire ne donne la grande bande qu'à lui : « bossKind », affichage seul).
    d["bossKind"] = "champion"
    return d


# ====================================================================== L'Éclairaie
ECLAIR = dict(trail="shock", trailDuration=2.4, trailSpacing=18, trailDamage=1)
ETINCELLE = dict(projectile="etincelle_orage", gravity=0, projectileRadius=5, hitEffect="hit_spark",
                 sound="sounds/laser_fire.wav")


def eclairaie():
    """La raie d'orage. Elle plane haut au-dessus de Nova (un dragon : son piqué se lit 0,45 s, la ligne figée) et plonge à
    travers les nuages ; derrière elle, sur toute sa ligne, une traînée de foudre qui blesse 2,4 s (en l'air aussi : on ne
    saute pas à travers). Ses étincelles vont droit, en éventail serré ; et une averse d'éclairs tombe
    là où Nova va (3 en file, 80 px d'écart) : qui reste sur place prend celui du milieu."""
    attacks = [
        _atk("pique_d_eclair", "Piqué d'éclair", "dive", 1, 640, 0.85, 0.3, 0.6, 2.0, "telegraph_pique", "pique",
             lungeSpeed=470, radius=150, count=1, burstInterval=0.6, lead=0.8, knockback=170, **ECLAIR),
        _atk("etincelles", "Étincelles", "spread", 1, 420, 0.75, 0.25, 0.5, 2.4, "telegraph", "attack", projectileSpeed=200, lead=0.7,
             count=3, spread=16, origin=[0, -4], knockback=120, **ETINCELLE),
        _atk("double_pique", "Double piqué", "dive", 1, 460, 0.95, 0.3, 1.0, 5.0, "telegraph_pique", "pique",
             lungeSpeed=470, radius=140, count=2, burstInterval=0.7, lead=0.8, knockback=170, **ECLAIR),
        _atk("averse", "Averse d'éclairs", "rain", 1, 640, 0.85, 0.3, 0.5, 3.4, "telegraph", "attack", projectileSpeed=120,
             count=3, spread=80, stagger=0, lead=0.6, rainHeight=120, knockback=130,
             warningEffect="eruption_warning_spore", **{**ETINCELLE, "sound": "sounds/laser_charge.wav"}),
        _atk("orage_en_chaine", "Orage en chaîne", "dive", 1, 460, 1.0, 0.3, 1.2, 7.0, "telegraph_pique", "pique",
             lungeSpeed=500, radius=130, count=3, burstInterval=0.65, lead=0.8, knockback=170,
             **{**ECLAIR, "trailDuration": 2.0}),
    ]
    first = ["pique_d_eclair", "etincelles", "averse"]
    second = first + ["double_pique"]
    third = second + ["orage_en_chaine"]
    d = enemy("eclairaie", "L'Éclairaie",
              "Une grande raie d'orage aux ailes de nuée, le ventre zébré d'éclairs. Elle plane au-dessus de toi, puis plonge : "
              "derrière elle, l'air garde sa foudre un moment.",
              "miniboss", [72, 28], 70, attacks, flying=True, movement="fly", reaction="keepDistance", speed=140, chase=1.2,
              contact=1, knockback=1, detect=640, attack_range=640, lose=2400, preferred=170, score=6000,
              drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}], light=SKY, radius=110,
              sounds=_sons(), los=False)
    return _boss(d, "L'ÉCLAIRAIE, RAIE D'ORAGE", SKY, [
        phase("La traque", 1.0, first, lightColor=SKY),
        phase("L'orage gronde", 0.66, second, 1.1, 0.9, "L'Éclairaie s'électrise : elle plonge deux fois !", lightColor="#fff2a0"),
        phase("La tempête", 0.33, third, 1.2, 0.85, "La tempête éclate : les éclairs tombent autour de toi !",
              lightColor="#ffffff"),
    ])


# ====================================================================== Le Fileciel
FIL = dict(projectile="fil_noir", projectileRadius=5, hitEffect="hit_spark", sound="sounds/story_thread.wav")


def fileciel():
    """Le cerf-volant noir. Son fil traverse toute la salle à la hauteur du nuage de Nova : bas (30 px), on saute par-dessus ;
    haut (de 34 à 92 px au-dessus du nuage), on reste dessous. Son fil passé, il se prend dans les nuages : il pend, immobile,
    2 s, et prend × 3 (× 0,5 sinon, sa toile tendue). Il se pose aussi sur le nuage de Nova (le choc sous lui blesse) et y
    souffle un nuage de suie, court, d'un seul côté : posé, il prend × 3. Plus tard, il pique et soulève une bourrasque qui
    pousse Nova (bien moins vite qu'elle ne marche : on la tient en marchant contre)."""
    attacks = [
        _atk("fil_tendu", "Fil tendu", "sweep", 1, 640, 0.75, 0.4, 1.1, 1.4, "telegraph_fil", "fil", count=1,
             projectileSpeed=300, height=30, burstInterval=1.1, vulnerability=3, knockback=150, **FIL),
        _atk("se_poser", "Se poser", "perch", 1, 320, 0.7, 0.8, 0.4, 4.0, "telegraph", "pose", lungeSpeed=560, radius=64,
             height=26, duration=1.3, vulnerability=3, look="ink", knockback=150, hitEffect="hit_spark",
             sound="sounds/dash.wav"),
        _atk("double_fil", "Double fil", "sweep", 1, 640, 1.0, 0.4, 2.2, 5.5, "telegraph_fil", "fil", count=2,
             projectileSpeed=300, height=30, burstInterval=1.1, vulnerability=3, knockback=150, **FIL),
        _atk("plongeon", "Plongeon", "dive", 1, 440, 0.7, 0.3, 0.4, 1.8, "telegraph", "pique", lungeSpeed=520, radius=120,
             count=1, burstInterval=0.6, lead=0.8, knockback=160),
        _atk("bourrasque", "Bourrasque", "gust", 0, 640, 1.0, 2.0, 0.8, 8.0, "telegraph", "attack", pull=55, duration=2.0,
             knockback=0),
    ]
    first = ["fil_tendu", "se_poser", "plongeon"]
    second = first + ["double_fil"]
    third = second + ["bourrasque"]
    # Sa toile tendue amortit les coups ; posé ou empêtré, il les prend × 3 (× 1,5 en tout). Le Tir chargé et les explosions
    # la percent : eux frappent en plein.
    tendu = {k: 0.5 for k in ("melee", "wave", "dash", "impulse", "projectile", "ground_pound")}
    d = enemy("fileciel", "Le Fileciel",
              "Un grand cerf-volant noir, sa toile de suie tendue sur des baguettes, un œil rouge peint au milieu. Son fil "
              "balaie le ciel : saute par-dessus, ou passe dessous. Frappe-le quand il se pose, ou quand son fil se prend.",
              "miniboss", [44, 52], 56, attacks, flying=True, movement="fly", reaction="keepDistance", speed=140, chase=1.2,
              contact=1, knockback=1, detect=460, attack_range=640, lose=2400, preferred=150, mult=tendu, score=6000,
              drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}], light=SOOT_RED, radius=100,
              sounds=_sons(), los=False)
    return _boss(d, "LE FILECIEL, CERF-VOLANT NOIR", SOOT_RED, [
        phase("Le vent se lève", 1.0, first, lightColor=SOOT_RED),
        phase("Le fil double", 0.66, second, 1.1, 0.9, "Le Fileciel double son fil : bas, puis haut !", lightColor="#ffa090"),
        phase("La bourrasque", 0.33, third, 1.2, 0.85, "Le vent forcit : tiens bon sur ton nuage !", lightColor="#ffd0c8"),
    ])


# ====================================================================== La Mère-Brume
GOUTTE = dict(projectile="goutte_brume", gravity=0, projectileRadius=5, hitEffect="splash_water", sound="sounds/spore_spit.wav")
BULLE = dict(projectile="bulle_brume", gravity=0, projectileRadius=8, shotHp=1, homing=1.1, homingTime=2.0,
             hitEffect="splash_water", sound="sounds/inhale.wav")


def brumette():
    """La plus petite de la Mère-Brume (deux par Brumeline) : vive, elle vient piquer Nova ; six coups."""
    return enemy(
        "brumette", "Brumette",
        "Un petit lambeau de la Mère-Brume, vif comme une goutte au vent. Il vient te piquer.",
        "flying", [16, 16], 6,
        [_atk("piqure", "Piqûre de brume", "lunge", 1, 80, 0.7, 0.3, 0.7, 2.0, "telegraph", "attack", lungeSpeed=190,
              knockback=110)],
        flying=True, movement="fly", reaction="chase", speed=58, chase=1.1, contact=1, knockback=0.5, detect=600,
        attack_range=80, lose=2400, preferred=40, score=120, drops=[{"type": "energy_orb", "chance": 0.3}], light=AUBE,
        radius=24, los=False)


def brumeline():
    """La moitié de la Mère-Brume : elle lance une bulle lente et vient se frotter à Nova ; frappée à bout, elle se divise en
    deux Brumettes (« deathSpawn », comme une gelée)."""
    d = enemy(
        "brumeline", "Brumeline",
        "La moitié d'une Mère-Brume. Elle te lance une bulle de brume, puis se divise encore quand on la crève.",
        "flying", [30, 30], 15,
        [_atk("bulle", "Bulle de brume", "projectile", 1, 300, 0.8, 0.25, 0.7, 3.4, "telegraph", "attack", projectileSpeed=70,
              count=1, spread=0, origin=[0, -14], knockback=120, **BULLE),
         _atk("bourrade", "Bourrade de brume", "lunge", 1, 90, 0.8, 0.3, 0.8, 2.6, "telegraph", "attack", lungeSpeed=170,
              knockback=140)],
        flying=True, movement="fly", reaction="keepDistance", speed=46, chase=1.1, contact=1, knockback=0.4, detect=600,
        attack_range=300, lose=2400, preferred=110, score=300, drops=[{"type": "energy_orb", "chance": 0.5}], light=AUBE,
        radius=40, los=False)
    d["deathSpawn"] = {"id": "brumette", "count": 2}
    return d


def mere_brume():
    """La méduse de brume. Elle dérive au-dessus des nuages : ses filaments piquent sous elle, sa bruine tombe en file autour
    de Nova (jamais sur elle), ses bulles lentes la suivent un peu (un coup les crève). Frappée à bout, elle se divise : deux
    Brumelines (15 PV), chacune deux Brumettes (6 PV) ; sa barre montre alors ce qui reste de sa couvée, et le combat est
    gagné quand la dernière tombe."""
    attacks = [
        _atk("filaments", "Filaments", "melee", 1, 70, 0.8, 0.3, 0.7, 2.6, "telegraph", "attack", knockback=180),
        _atk("bruine", "Bruine", "rain", 1, 640, 0.85, 0.3, 0.5, 3.2, "telegraph", "attack", projectileSpeed=110, count=3,
             spread=80, stagger=0, lead=0.6, rainHeight=110, knockback=130, warningEffect="eruption_warning_spore", **GOUTTE),
        _atk("bulle", "Bulle de brume", "projectile", 1, 420, 0.75, 0.25, 0.5, 2.6, "telegraph", "attack", projectileSpeed=110, lead=0.7,
             count=1, spread=0, origin=[0, -24], knockback=130, **BULLE),
        _atk("gerbe", "Gerbe de brume", "spread", 1, 380, 0.85, 0.25, 0.6, 4.0, "telegraph", "attack", projectileSpeed=170, lead=0.8,
             count=5, spread=18, origin=[0, -20], knockback=120, **GOUTTE),
        _atk("trois_bulles", "Trois bulles", "projectile", 1, 380, 0.9, 0.3, 0.7, 5.0, "telegraph", "attack",
             projectileSpeed=65, count=3, spread=30, origin=[0, -24], knockback=130, **BULLE),
    ]
    first = ["bruine", "bulle", "gerbe"]
    second = first + ["filaments"]
    third = second + ["trois_bulles"]
    d = enemy("mere_brume", "La Mère-Brume",
              "Une immense méduse de brume pâle, un cœur d'aube dans sa cloche, ses filaments traînant sous elle. Crève-la : "
              "elle se divise en deux, puis en quatre, de plus en plus petites.",
              "miniboss", [56, 56], 36, attacks, flying=True, movement="fly", reaction="keepDistance", speed=50, chase=1.1,
              contact=1, knockback=1, detect=460, attack_range=380, lose=2400, preferred=120, score=6000,
              drops=[{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}], light=AUBE, radius=110,
              sounds=_sons(), los=False)
    d["deathSpawn"] = {"id": "brumeline", "count": 2}
    return _boss(d, "LA MÈRE-BRUME, MÉDUSE DE BRUME", AUBE, [
        phase("La dérive", 1.0, first, lightColor=AUBE),
        phase("La marée de brume", 0.66, second, 1.1, 0.9, "La Mère-Brume gonfle : ses filaments s'allongent !",
              lightColor="#ffc0d8"),
        phase("Le brouillard", 0.33, third, 1.2, 0.85, "Elle s'effiloche… frappe encore : elle va se diviser !",
              lightColor=BRUME_PALE),
    ])


def tous():
    """Dans l'ordre d'écriture : une entité nommée (deathSpawn) avant celle qui la nomme."""
    return [brumette(), brumeline(), mere_brume(), eclairaie(), fileciel()]


# Les trois boss entrent dans la Mer de nuages (leur région, le bestiaire) avec leurs arènes : à passer à True en même temps
# que tools/levelgen/outremonde_nuages_boss.py SALLES. D'ici là, leurs fiches sont jouables (tests, site) sans région : le
# bestiaire ne promet que des créatures qu'on rencontre (tests/test_outremonde_bestiaire.cpp, « bestiaire 3 »).
EN_JEU = True


def en_jeu():
    return tous() if EN_JEU else []


def hors_jeu():
    return [] if EN_JEU else tous()
