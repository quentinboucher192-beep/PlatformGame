"""Les seigneurs du ciel de la Mer de nuages (1er janvier) : six boss volants de plus (dix avec le Berger des lunes, l'Éclairaie,
le Fileciel et la Mère-Brume), écrits dans data/enemies par tools/contentgen/outremonde.py (région « nuages »), chacun dans une
salle de la région (tools/levelgen/outremonde_nuages_boss.py, SEIGNEURS : posé au-dessus des nuages de la salle, qui ne bouge
pas).

La demande du joueur : des boss bien plus durs, qui viennent au corps à corps, frappent fort, lancent des tirs rapides et
laissent des effets néfastes (poison, brûlure, ralentissement, paralysie). Chacun joue d'une règle que le moteur sait déjà,
tournée vers le vide sous les nuages :

  La Cyclonelle (cyclonelle), le martinet des tornades : elle aspire Nova vers elle (« vortex ») pour la trancher au bec,
      ses lames de vent vont vite et ralentissent, elle pique deux fois de suite.
  Le Grêleur (greleur), le nuage de grêle aux poings de glace : ses poings paralysent, sa grêle tombe en nappe, et il gèle
      les nuages (« frost_floor ») : on glisse vers le bord, vers le trou noir.
  L'Embrasée (embrasee), la grue du couchant : son piqué laisse une traînée de feu (« trail » : « fire »), sa couronne de
      flammes tourne autour d'elle, ses boules de couchant laissent un nuage qui brûle.
  Le Tonnant (tonnant), le taureau d'orage ailé : il fonce tête basse (« lunge » à 420 px/s), son tonnerre roule en anneau
      et paralyse, ses éclairs tombent en colonnes (« sunbeam »).
  La Nocturle (nocturle), la chouette d'éclipse : elle disparaît et reparaît sur Nova (« blink »), ses serres empoisonnent,
      ses plumes la suivent, elle se dédouble (« mirror ») et son cercle alourdit les sauts (« hex »).
  Le Serpentarc (serpentarc), le serpent d'arc-en-ciel : son rayon balaie le ciel et brûle, ses éclats rebondissent entre
      les murs (« prism »), sa morsure empoisonne, son corps fouette la salle à la hauteur de Nova (« sweep »).

Comme les autres boss des Nuages : trois phases, `bossKind` champion (le bestiaire ne donne la grande bande qu'au Berger), le
cri de la région, et la passe de tools/contentgen/outremonde_boss_durs.py (plus de PV, +1 cœur par coup, la paralysie de
près et le ralentissement de loin de la région, ses annonces jamais sous 0,7 s). Aucune règle neuve du moteur : la
simulation ne change pas.
"""
from bosses import _atk  # noqa: E402
from drakonys import enemy, phase  # noqa: E402

SCORE = 4000
DROPS = [{"type": "health_orb", "chance": 1.0}, {"type": "energy_orb", "chance": 1.0}]

VENT, VENT_PALE = "#9fe8e0", "#e0fff8"
GRELE, GRELE_PALE = "#a8d8ff", "#eef8ff"
BRAISE, COUCHANT = "#ff8a3c", "#ffc870"
TONNERRE, ECLAIR = "#ffe066", "#fffbe0"
ECLIPSE, ECLIPSE_PALE = "#b48cff", "#e6d8ff"
ARC, ARC_PALE = "#ff7cc0", "#ffe0f2"


def _sons(cri="boss_roar"):
    return {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/%s.wav" % cri, "alert": "sounds/%s.wav" % cri}


def _seigneur(id, name, title, desc, size, hp, attacks, phases, color, **kw):
    d = enemy(id, name, desc, "miniboss", size, hp, attacks, flying=True, movement="fly", contact=2, knockback=1, detect=560,
              lose=2400, score=SCORE, drops=DROPS, light=color, radius=110, sounds=_sons(), los=False, **kw)
    d["boss"] = {"title": title, "barColor": color, "enrageTime": 70, "phases": phases}
    d["bossKind"] = "champion"  # un seigneur des lieux ; le gardien de la région reste le Berger des lunes
    return d


# Ce qui se répète d'une attaque à l'autre : l'annonce de près (« pique ») et celle de loin (« telegraph »).
PRES = ("telegraph_pique", "pique")
LOIN = ("telegraph", "attack")


def cyclonelle():
    """Le martinet des tornades. Elle tourne au-dessus de Nova, l'aspire vers elle (92 px/s : on tient en marchant contre, pas
    en restant planté) puis la tranche au bec ; ses lames de vent partent en éventail à 320 px/s et ralentissent."""
    vent = dict(projectile="rafale", gravity=0, projectileRadius=6, hitEffect="hit_spark", sound="sounds/boomerang_throw.wav")
    attacks = [
        _atk("bec_tranchant", "Bec tranchant", "lunge", 2, 120, 0.8, 0.3, 0.6, 1.8, *PRES, lungeSpeed=360, lead=0.5,
             knockback=200),
        _atk("lames_de_vent", "Lames de vent", "spread", 1, 460, 0.8, 0.25, 0.5, 2.4, *LOIN, projectileSpeed=320, lead=0.85,
             count=5, spread=14, knockback=140, slow=0.5, slowDuration=1.8, **vent),
        _atk("tourbillon", "Tourbillon", "vortex", 1, 420, 0.85, 0.2, 0.6, 6.5, *LOIN, pull=92, duration=2.2, minRange=40,
             knockback=240),
        _atk("double_pique", "Double piqué", "dive", 2, 520, 0.85, 0.3, 0.8, 3.6, *PRES, lungeSpeed=520, radius=130, count=2,
             burstInterval=0.6, lead=0.8, knockback=200),
        _atk("spirale_de_vent", "Spirale de vent", "spiral", 1, 400, 0.85, 0.2, 0.5, 5.0, *LOIN, projectileSpeed=300, arms=4,
             spread=12, burstInterval=0.18, duration=2.0, **vent),
    ]
    first = ["bec_tranchant", "lames_de_vent", "tourbillon"]
    second = first + ["double_pique"]
    third = second + ["spirale_de_vent"]
    d = _seigneur("cyclonelle", "La Cyclonelle", "LA CYCLONELLE, MARTINET DES TORNADES",
                  "Un martinet grand comme une voile, les ailes en faux, qui file dans sa propre tornade. Elle t'aspire vers "
                  "elle pour te trancher au bec, et ses lames de vent coupent le ciel.",
                  [56, 30], 66, attacks, [
                      phase("Le vent tourne", 1.0, first, lightColor=VENT),
                      phase("La trombe", 0.66, second, 1.1, 0.9, "La Cyclonelle plonge deux fois : garde tes sauts !",
                            lightColor=VENT_PALE),
                      phase("L'œil du cyclone", 0.33, third, 1.2, 0.85, "La tornade se resserre : ses lames tournent autour d'elle !",
                            lightColor="#ffffff"),
                  ], VENT, reaction="chase", speed=150, chase=1.3, attack_range=460, preferred=90)
    return d


def greleur():
    """Le nuage de grêle. Lourd et lent, il vient pourtant cogner Nova de ses poings de glace, qui paralysent ; sa grêle tombe
    en nappe autour d'elle (jamais toute sur elle : on sort de la nappe), ses grêlons partent droit à 300 px/s, et son haleine
    gèle les nuages 5 s : on y glisse jusqu'au bord."""
    grele = dict(projectile="ice_shard", gravity=0, projectileRadius=5, hitEffect="hit_spark", sound="sounds/freeze.wav")
    attacks = [
        _atk("poing_de_grele", "Poing de grêle", "melee", 2, 80, 0.8, 0.3, 0.7, 1.9, *PRES, knockback=240, stun=0.8),
        _atk("averse_de_grele", "Averse de grêle", "rain", 1, 640, 0.8, 0.3, 0.5, 3.0, *LOIN, projectileSpeed=320, count=6,
             spread=60, stagger=0.1, lead=0.6, rainHeight=140, knockback=130, warningEffect="eruption_warning_spore",
             slow=0.5, slowDuration=2.0, **grele),
        _atk("grelons", "Grêlons", "spread", 1, 460, 0.8, 0.25, 0.5, 2.6, *LOIN, projectileSpeed=300, lead=0.85, count=3,
             spread=12, knockback=140, **{**grele, "projectile": "frost_orb"}),
        _atk("haleine_givrante", "Haleine givrante", "frost_floor", 0, 900, 0.9, 0.4, 0.6, 11.0, *LOIN, grip=0.15,
             duration=5.0),
        _atk("chute_de_glace", "Chute de glace", "dive", 2, 480, 0.9, 0.3, 0.9, 4.0, *PRES, lungeSpeed=480, radius=120,
             count=1, burstInterval=0.6, lead=0.8, knockback=240, trail="ice", trailDuration=2.0, trailSpacing=18,
             trailDamage=1),
    ]
    first = ["poing_de_grele", "averse_de_grele", "grelons"]
    second = first + ["haleine_givrante"]
    third = second + ["chute_de_glace"]
    return _seigneur("greleur", "Le Grêleur", "LE GRÊLEUR, NUAGE DE GRÊLE",
                     "Un gros nuage noir de grêle, deux poings de glace pendus sous lui. Il cogne, il grêle, et son haleine gèle "
                     "les nuages : on y glisse jusqu'au vide.",
                     [60, 46], 74, attacks, [
                         phase("Le ciel se charge", 1.0, first, lightColor=GRELE),
                         phase("Le gel", 0.66, second, 1.1, 0.9, "Le Grêleur souffle : les nuages gèlent sous tes pieds !",
                               lightColor=GRELE_PALE),
                         phase("La grêle noire", 0.33, third, 1.2, 0.85, "Le Grêleur tombe sur toi comme un bloc de glace !",
                               lightColor="#ffffff"),
                     ], GRELE, reaction="chase", speed=80, chase=1.3, attack_range=460, preferred=70)


def embrasee():
    """La grue du couchant. Ses serres et son piqué brûlent ; derrière son piqué, l'air garde le feu 2 s (en l'air aussi) ;
    sa couronne de flammes tourne autour d'elle ; ses boules de couchant retombent en un nuage qui brûle."""
    feu = dict(projectile="solar_flame", gravity=0, projectileRadius=6, hitEffect="hit_spark", sound="sounds/fireball.wav")
    attacks = [
        _atk("serres_ardentes", "Serres ardentes", "lunge", 2, 160, 0.8, 0.3, 0.6, 1.8, *PRES, lungeSpeed=380, lead=0.6,
             knockback=220, burn=2.6),
        _atk("pique_de_braise", "Piqué de braise", "dive", 2, 560, 0.85, 0.3, 0.7, 3.0, *PRES, lungeSpeed=500, radius=140,
             count=1, burstInterval=0.6, lead=0.8, knockback=200, burn=2.6, trail="fire", trailDuration=2.0, trailSpacing=18,
             trailDamage=1),
        _atk("plumes_de_feu", "Plumes de feu", "spread", 1, 460, 0.8, 0.25, 0.5, 2.6, *LOIN, projectileSpeed=320, lead=0.85,
             count=4, spread=12, knockback=140, burn=2.0, **{**feu, "projectile": "ember"}),
        _atk("couronne_de_flammes", "Couronne de flammes", "orbit", 1, 120, 0.85, 3.0, 0.7, 5.0, *LOIN, count=6, spread=150,
             radius=70, duration=3.0, knockback=180, burn=2.0, **feu),
        _atk("boule_de_couchant", "Boule de couchant", "cloud_shot", 1, 560, 0.85, 0.25, 0.6, 4.2, *LOIN, projectileSpeed=300,
             count=1, spread=0, lead=0.8, radius=50, duration=3.0, knockback=160, burn=2.0,
             **{**feu, "projectile": "fireball", "projectileRadius": 7, "gravity": 420}),
    ]
    first = ["serres_ardentes", "pique_de_braise", "plumes_de_feu"]
    second = first + ["couronne_de_flammes"]
    third = second + ["boule_de_couchant"]
    return _seigneur("embrasee", "L'Embrasée", "L'EMBRASÉE, GRUE DU COUCHANT",
                     "Une grande grue aux ailes de braise, la gorge rouge comme un soir d'orage. Elle plonge en laissant le feu "
                     "derrière elle, et ses serres brûlent longtemps.",
                     [62, 34], 68, attacks, [
                         phase("Le soir tombe", 1.0, first, lightColor=BRAISE),
                         phase("Le ciel rougeoie", 0.66, second, 1.1, 0.9, "L'Embrasée s'enflamme : sa couronne tourne !",
                               lightColor=COUCHANT),
                         phase("Le couchant", 0.33, third, 1.2, 0.85, "Le couchant déborde : le feu tombe en nuages !",
                               lightColor="#fff0c0"),
                     ], BRAISE, reaction="chase", speed=140, chase=1.3, attack_range=460, preferred=70)


def tonnant():
    """Le taureau d'orage ailé. Il fonce tête basse sur Nova (420 px/s, tout droit là où elle va : un saut de côté), son
    tonnerre roule en anneau autour de lui et paralyse qui le touche, ses éclairs tombent en colonnes là où elle va."""
    attacks = [
        _atk("coup_de_cornes", "Coup de cornes", "melee", 2, 120, 0.8, 0.3, 0.6, 1.8, *PRES, knockback=260, stun=0.8),
        _atk("ruee_d_orage", "Ruée d'orage", "lunge", 2, 380, 0.85, 0.5, 0.9, 3.0, *PRES, lungeSpeed=420, lead=0.85, minRange=60,
             knockback=260, stun=0.6),
        _atk("onde_de_tonnerre", "Onde de tonnerre", "ring", 1, 320, 0.85, 1.2, 0.7, 4.5, *LOIN, projectileSpeed=300,
             radius=280, spread=70, knockback=200, stun=0.6, sound="sounds/golem_slam.wav"),
        _atk("colonnes_d_eclairs", "Colonnes d'éclairs", "sunbeam", 2, 900, 0.85, 0.5, 0.5, 5.0, *LOIN, count=3, spread=90,
             stagger=0.2, burstInterval=0.6, arms=1, lead=0.6, radius=18, duration=0.35, knockback=200),
        _atk("eclairs_fourchus", "Éclairs fourchus", "spread", 1, 460, 0.8, 0.25, 0.5, 2.6, *LOIN, projectileSpeed=340,
             lead=0.85, count=3, spread=16, projectile="etincelle_orage", gravity=0, projectileRadius=5, knockback=140,
             hitEffect="hit_spark", sound="sounds/laser_fire.wav"),
    ]
    first = ["coup_de_cornes", "ruee_d_orage", "colonnes_d_eclairs"]
    second = first + ["eclairs_fourchus"]
    third = second + ["onde_de_tonnerre"]
    return _seigneur("tonnant", "Le Tonnant", "LE TONNANT, TAUREAU D'ORAGE",
                     "Un taureau noir aux ailes de nuée, les cornes chargées d'éclairs. Il fonce tête basse à travers le ciel, "
                     "et son tonnerre roule jusqu'à toi.",
                     [58, 40], 72, attacks, [
                         phase("Le grondement", 1.0, first, lightColor=TONNERRE),
                         phase("Le tonnerre", 0.66, second, 1.1, 0.9, "La foudre tombe en colonnes : ne reste pas sous lui !",
                               lightColor=ECLAIR),
                         phase("La foudre", 0.33, third, 1.2, 0.85, "Le Tonnant mugit : son tonnerre roule en cercle !",
                               lightColor="#ffffff"),
                     ], TONNERRE, reaction="chase", speed=130, chase=1.4, attack_range=460, preferred=70)


def nocturle():
    """La chouette d'éclipse. Elle fond en ombre et reparaît sur Nova, serres en avant (le poison : un cœur toutes les 2 s,
    les fioles soignent moitié moins) ; ses plumes d'ombre la suivent un peu ; elle se dédouble ; son cercle alourdit les
    sauts 4 s (de nuage en nuage, c'est le saut qui manque)."""
    plume = dict(projectile="feather", gravity=0, projectileRadius=5, hitEffect="hit_spark", sound="sounds/enemy_shoot.wav")
    attacks = [
        _atk("serres_d_ombre", "Serres d'ombre", "lunge", 2, 160, 0.8, 0.3, 0.6, 1.8, *PRES, lungeSpeed=380, lead=0.6,
             knockback=220, poison=6.0),
        _atk("pas_d_eclipse", "Pas d'éclipse", "blink", 2, 560, 0.8, 0.4, 0.8, 3.0, *PRES, minRange=80, radius=50,
             knockback=240, poison=6.0, projectile="eclat_lune", sound="sounds/teleport_in.wav"),
        _atk("plumes_d_ombre", "Plumes d'ombre", "projectile", 1, 460, 0.8, 0.25, 0.5, 2.8, *LOIN, projectileSpeed=280,
             count=3, spread=24, homing=2.0, homingTime=1.6, knockback=130, poison=5.0, **plume),
        _atk("doubles_d_eclipse", "Doubles d'éclipse", "mirror", 0, 800, 0.85, 0.4, 0.6, 12.0, *LOIN, duration=7.0,
             sound="sounds/mirror_split.wav"),
        _atk("cercle_d_eclipse", "Cercle d'éclipse", "hex", 0, 420, 0.8, 1.2, 0.5, 6.0, *LOIN, radius=64, curse=0.7,
             duration=4, lead=0.5),
    ]
    first = ["serres_d_ombre", "pas_d_eclipse", "plumes_d_ombre"]
    second = first + ["cercle_d_eclipse"]
    third = second + ["doubles_d_eclipse"]
    return _seigneur("nocturle", "La Nocturle", "LA NOCTURLE, CHOUETTE D'ÉCLIPSE",
                     "Une chouette d'ombre aux yeux de lune pâle. Elle s'efface dans le noir et reparaît sur toi, serres en "
                     "avant : ses griffes empoisonnent.",
                     [46, 44], 64, attacks, [
                         phase("La lune se voile", 1.0, first, lightColor=ECLIPSE),
                         phase("L'éclipse", 0.66, second, 1.1, 0.9, "La Nocturle trace un cercle : tes sauts s'alourdissent !",
                               lightColor=ECLIPSE_PALE),
                         phase("La nuit totale", 0.33, third, 1.2, 0.85, "La Nocturle se dédouble : laquelle est la vraie ?",
                               lightColor="#ffffff"),
                     ], ECLIPSE, reaction="chase", speed=130, chase=1.3, attack_range=460, preferred=70)


def serpentarc():
    """Le serpent d'arc-en-ciel. Son rayon balaie le ciel (70°) et brûle ; ses éclats de prisme rebondissent deux fois sur
    les murs ; sa morsure empoisonne ; son corps fouette la salle à la hauteur du nuage de Nova (bas : on saute par-dessus)."""
    attacks = [
        _atk("morsure_d_arc", "Morsure d'arc", "lunge", 2, 130, 0.8, 0.3, 0.6, 1.8, *PRES, lungeSpeed=380, lead=0.5,
             knockback=220, poison=6.0),
        _atk("rayon_d_arc", "Rayon d'arc-en-ciel", "laser", 2, 520, 0.9, 1.2, 0.7, 4.0, *LOIN, laserLength=520,
             sweepDegrees=70, color="#ff9ad0", beamTexture="prism", beamWidth=14, knockback=200, burn=2.0),
        _atk("eclats_de_prisme", "Éclats de prisme", "prism", 2, 700, 0.9, 0.9, 0.6, 5.0, *LOIN, bounces=2,
             laserLength=1100, color="#b4f0ff", beamTexture="prism", beamWidth=12, knockback=200),
        _atk("coup_de_queue", "Coup de queue", "sweep", 2, 640, 0.85, 0.4, 0.8, 4.5, *PRES, count=1, projectile="eclat_prisme",
             projectileSpeed=320, height=30, projectileRadius=5, burstInterval=1.1, knockback=200, hitEffect="hit_spark"),
        _atk("pluie_d_arc", "Pluie d'arc-en-ciel", "spread", 1, 460, 0.8, 0.25, 0.5, 2.6, *LOIN, projectileSpeed=340,
             lead=0.85, count=5, spread=14, projectile="eclat_prisme", gravity=0, projectileRadius=5, knockback=140,
             hitEffect="hit_spark", sound="sounds/laser_fire.wav"),
    ]
    first = ["morsure_d_arc", "pluie_d_arc", "rayon_d_arc"]
    second = first + ["coup_de_queue"]
    third = second + ["eclats_de_prisme"]
    return _seigneur("serpentarc", "Le Serpentarc", "LE SERPENTARC, SERPENT D'ARC-EN-CIEL",
                     "Un long serpent aux écailles de toutes les couleurs, qui nage dans le ciel après la pluie. Son rayon "
                     "brûle, sa morsure empoisonne, et sa queue fouette tout le ciel.",
                     [84, 28], 70, attacks, [
                         phase("Après la pluie", 1.0, first, lightColor=ARC),
                         phase("L'arc se tend", 0.66, second, 1.1, 0.9, "Le Serpentarc fouette le ciel : saute sa queue !",
                               lightColor=ARC_PALE),
                         phase("Le prisme", 0.33, third, 1.2, 0.85, "Ses écailles se brisent en éclats qui rebondissent !",
                               lightColor="#ffffff"),
                     ], ARC, reaction="chase", speed=140, chase=1.3, attack_range=520, preferred=90)


def tous():
    return [cyclonelle(), greleur(), embrasee(), tonnant(), nocturle(), serpentarc()]


IDS = ["cyclonelle", "greleur", "embrasee", "tonnant", "nocturle", "serpentarc"]
