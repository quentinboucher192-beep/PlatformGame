"""2.249 : douze créatures de plus aux Conduits (vingt en tout avec les huit de 2.193), pour que la région compte autant d'espèces
que les autres.

Appelé par tools/contentgen/outremonde.py (main, la liste des Conduits) : `faune()` rend leurs douze fiches, avant la passe des
créatures dures (outremonde_durcir.durcir : tirs plus rapides, plus agressives). Chacune a deux attaques, l'une de loin, l'autre
au corps à corps, et son effet propre, posé ici : le poison de l'égout et de la rouille, la brûlure de la vapeur et du
chalumeau, le ralentissement du cambouis et de la vapeur froide, la paralysie de la décharge et des chocs. Leurs planches :
tools/assetgen/characters/outremonde_<id>.py (kit om_kit_conduits, la classe Petite) ; elles sont posées par
tools/levelgen/outremonde_conduits.py (SOL, AIR, FIXES).

Au sol :
  clapette   la Clapette : un clapet de laiton devenu grenouille ; elle saute et retombe (le clapet paralyse), crache de la boue ;
  soudeuse   la Soudeuse : un scarabée de fer au museau de chalumeau ; sa flamme bleue brûle ;
  boulonne   la Boulonne : une tête de boulon sur pattes ; elle roule sur toi et mord de son filetage ;
  tartrier   le Tartrier : une limace de tartre ; ses crachats acides empoisonnent ;
  rouillard  le Rouillard : un rat de ferraille ; il bondit, mord (la rouille empoisonne) et lance des écailles ;
  jointier   le Jointier : un crabe-joint lourd ; il pince et frappe le sol de ses brides (le choc paralyse).
Fixe :
  purgeoir   le Purgeoir : une vanne de purge plantée dans le sol ; ses gouttes brûlantes en éventail, son jet vers le haut.
Dans les airs :
  vaporine   la Vaporine : une méduse de vapeur sous une cloche de cuivre ; son nuage brûle, elle plonge (ralentit) ;
  fusiblette la Fusiblette : un papillon-fusible ; ses étincelles la suivent et paralysent ;
  suintelle  la Suintelle : une chauve-souris de zinc mouillé ; sa pluie d'égout empoisonne ;
  ailette    l'Ailette : un ventilateur qui vole ; son souffle repousse et charrie des écrous ;
  manchonne  la Manchonne : un ver volant de manchons ; elle crache un rivet et s'enroule sur toi (ralentit).
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy  # noqa: E402

PILOT = "#6fc4ff"
JET = dict(color="#cfe0ff", beamTexture="frost")
FLAMME = dict(color="#6fc4ff", beamTexture="plasma")
RIVET = dict(projectile="rivet", projectileRadius=4, hitEffect="block_sparks", sound="sounds/enemy_shoot.wav")
ECROU = dict(projectile="ecrou", projectileRadius=5, hitEffect="block_sparks", sound="sounds/inhale.wav")
BOUE = dict(projectile="acid_glob", projectileRadius=5, hitEffect="splash_water", sound="sounds/spore_spit.wav")
GOUTTE = dict(projectile="goutte", projectileRadius=4, hitEffect="steam_puff", sound="sounds/spore_spit.wav")
BRAISE = dict(projectile="ember", projectileRadius=4, hitEffect="fire_burst", sound="sounds/enemy_shoot.wav")
ETINCELLE = dict(projectile="etincelle_fer", projectileRadius=4, hitEffect="block_sparks", sound="sounds/enemy_shoot.wav")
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


def _faune(d):
    d["outremonde"] = "conduits"
    return d


def faune():
    return [_faune(d) for d in [
        enemy("clapette", "Clapette",
              "Un clapet de laiton devenu grenouille : elle saute de bride en bride, retombe en claquant (le choc "
              "paralyse) et crache une boule de boue.",
              "ground", [14, 12], 4,
              [_atk("crachat_de_boue", "Crachat de boue", "arc", 1, 120, 0.55, 0.2, 0.5, 2.4, *CLASSIC, minRange=24,
                    projectileSpeed=150, gravity=520, count=1, spread=0, lead=0, origin=[10, -9], knockback=150,
                    **BOUE, **POISON),
               _atk("claque_du_clapet", "Claque du clapet", "leap", 1, 110, 0.5, 0.6, 0.5, 2.8, "telegraph_clapet",
                    "clapet", minRange=20, lead=0.5, leapTime=0.6, knockback=200, **choc(0.35))],
              movement="hop", hop=220, speed=42, chase=1.4, knockback=0.2, detect=170, attack_range=116, lose=250,
              score=150, drops=[energy(0.35)], light=PILOT, radius=22),
        enemy("soudeuse", "Soudeuse",
              "Un scarabée de fer dont le museau est un chalumeau : il rampe le long des tuyaux et souffle une courte "
              "flamme bleue qui brûle.",
              "ground", [18, 11], 5,
              [_atk("flamme_de_soudure", "Flamme de soudure", "laser", 1, 70, 0.55, 0.5, 0.6, 2.2, *CLASSIC,
                    laserLength=72, sweepDegrees=0, origin=[14, -8], beamWidth=9, knockback=150, **FLAMME, **BRULE),
               _atk("coup_de_chalumeau", "Coup de chalumeau", "lunge", 1, 60, 0.4, 0.3, 0.5, 2.0,
                    "telegraph_coup_de_chalumeau", "coup_de_chalumeau", minRange=0, lungeSpeed=260, knockback=190,
                    **BRULE)],
              speed=34, chase=1.6, knockback=0.2, detect=160, attack_range=66, lose=240, score=180,
              drops=[energy(0.4)], light=PILOT, radius=24),
        enemy("boulonne", "Boulonne",
              "Une tête de boulon qui a poussé des pattes : elle se roule dans son écrou et dévale le tuyau droit sur "
              "toi, puis mord de son filetage.",
              "ground", [14, 14], 6,
              [_atk("roule_boulon", "Roule-boulon", "charge", 1, 150, 0.6, 0.9, 0.8, 2.6, *CLASSIC, minRange=28,
                    lungeSpeed=260, knockback=220, **choc(0.3)),
               _atk("morsure_filetee", "Morsure filetée", "melee", 1, 22, 0.35, 0.15, 0.5, 1.4,
                    "telegraph_morsure_filetee", "morsure_filetee", knockback=180)],
              speed=30, chase=1.5, knockback=0.6, detect=170, attack_range=146, lose=240, score=200,
              drops=[energy(0.4), health(0.15)], light=PILOT, radius=24, sounds=sounds(hurt="shield_block")),
        enemy("tartrier", "Tartrier",
              "Une limace de tartre et de boue qui bouche les conduits : elle crache des glaires acides qui "
              "empoisonnent et laisse une bave verte.",
              "ground", [20, 10], 6,
              [_atk("glaire_acide", "Glaire acide", "spread", 1, 150, 0.6, 0.2, 0.6, 2.6, *CLASSIC, minRange=20,
                    projectileSpeed=170, count=3, spread=16, origin=[14, -5], knockback=140, **BOUE, **POISON),
               _atk("bave_du_tartrier", "Bave du tartrier", "melee", 1, 24, 0.4, 0.2, 0.6, 1.6, "telegraph_bave", "bave",
                    knockback=160, **POISON)],
              reaction="keepDistance", speed=22, chase=1.2, knockback=0.5, detect=180, attack_range=146, lose=240,
              preferred=80, score=190, drops=[energy(0.4), health(0.2)], light=PILOT, radius=24,
              sounds=sounds(death="slime_split")),
        enemy("rouillard", "Rouillard",
              "Un rat de ferraille et de rouille, vif comme l'eau qui fuit : il bondit sur toi et mord (la rouille "
              "empoisonne), et lance des écailles de rouille.",
              "ground", [18, 11], 4,
              [_atk("ecailles_du_rouillard", "Écailles de rouille", "spread", 1, 130, 0.5, 0.2, 0.5, 2.4, *CLASSIC,
                    minRange=30, projectile="etincelle_fer", projectileSpeed=170, count=3, spread=20, origin=[12, -7],
                    projectileRadius=4, knockback=130, hitEffect="block_sparks", sound="sounds/enemy_shoot.wav"),
               _atk("ruee_rouillee", "Ruée rouillée", "lunge", 1, 110, 0.4, 0.35, 0.5, 2.0, "telegraph_ruee_rouillee",
                    "ruee_rouillee", minRange=0, lungeSpeed=320, knockback=190, **POISON)],
              speed=56, chase=1.7, knockback=0, detect=180, attack_range=120, lose=260, score=170,
              drops=[energy(0.35)], light=PILOT, radius=22, sounds=sounds(alert="bat_screech")),
        enemy("jointier", "Jointier",
              "Un crabe lourd dont la carapace est un joint de caoutchouc serré entre deux brides : il pince, et frappe "
              "le sol de ses brides (le choc paralyse).",
              "heavy", [22, 18], 10,
              [_atk("coup_de_brides", "Coup de brides", "slam", 2, 90, 0.7, 0.3, 0.8, 2.8, *CLASSIC, projectileSpeed=200,
                    knockback=220, **choc(0.45)),
               _atk("serrage", "Serrage", "melee", 2, 30, 0.45, 0.15, 0.7, 1.6, "telegraph_serrage", "serrage",
                    knockback=230, **LENT)],
              movement="guard", speed=24, chase=1.4, knockback=0.85, detect=170, attack_range=80, lose=240,
              mult={"ground_pound": 1.5, "wave": 0.5}, score=320, drops=[health(0.5), energy(0.5)], light=PILOT,
              radius=36, sounds=sounds(hurt="shield_block", death="shell_shatter")),
        enemy("purgeoir", "Purgeoir",
              "Une vanne de purge plantée dans le sol : elle ouvre ses trois buses et lâche un éventail de gouttes "
              "brûlantes, ou un jet droit vers le haut. Elle ne bouge jamais.",
              "turret", [14, 22], 6,
              [_atk("eventail_brulant", "Éventail brûlant", "spread", 1, 150, 0.7, 0.2, 0.7, 2.6, *CLASSIC,
                    projectileSpeed=160, count=5, spread=28, origin=[0, -20], knockback=140, **BRAISE, **BRULE),
               _atk("purge_du_purgeoir", "Jet de purge", "laser", 1, 70, 0.6, 0.6, 0.7, 3.0, "telegraph_purge", "purge",
                    laserLength=80, sweepDegrees=-90, origin=[0, -21], beamWidth=10, knockback=170, **JET, **BRULE)],
              movement="stationary", reaction="none", speed=0, chase=1.0, knockback=1, detect=210, attack_range=150,
              lose=260, mult={"melee": 1.5}, score=200, drops=[energy(0.45), health(0.15)], light=PILOT, radius=36,
              sounds=sounds(death="explosion")),
        enemy("vaporine", "Vaporine",
              "Une méduse de vapeur sous une cloche de cuivre : elle plane, lâche un nuage qui brûle et se laisse "
              "tomber sur toi (ses filaments ralentissent).",
              "flying", [16, 16], 5,
              [_atk("nuage_brulant", "Nuage brûlant", "cloud_shot", 1, 130, 0.6, 0.25, 0.6, 3.0, *CLASSIC,
                    projectile="bouffee", projectileSpeed=150, gravity=300, count=1, spread=0, lead=0, radius=34,
                    duration=2.4, look="ash", projectileRadius=6, origin=[0, -4], knockback=140,
                    hitEffect="steam_puff", **BRULE),
               _atk("plongeon_de_vapeur", "Plongeon", "dive", 1, 110, 0.6, 0.2, 0.5, 2.8, "telegraph_plongeon",
                    "plongeon", lungeSpeed=380, count=1, radius=60, lead=0, knockback=180, **LENT)],
              flying=True, movement="fly", reaction="keepDistance", speed=46, chase=1.3, knockback=0, detect=200,
              attack_range=130, lose=260, preferred=80, score=200, drops=[energy(0.4)], light=PILOT, radius=30),
        enemy("fusiblette", "Fusiblette",
              "Un papillon au corps de fusible de verre : ses étincelles la suivent et paralysent, et elle se jette sur "
              "toi en crépitant.",
              "flying", [14, 12], 3,
              [_atk("etincelles_folles", "Étincelles folles", "projectile", 1, 170, 0.55, 0.2, 0.5, 2.6, *CLASSIC,
                    minRange=30, projectileSpeed=120, homing=2.6, count=2, spread=24, origin=[8, -6], knockback=120,
                    **ETINCELLE, **choc(0.3)),
               _atk("court_circuit", "Court-circuit", "lunge", 1, 110, 0.45, 0.35, 0.5, 2.2, "telegraph_court_circuit",
                    "court_circuit", minRange=0, lungeSpeed=330, knockback=180, **choc(0.35))],
              flying=True, movement="fly", speed=60, chase=1.6, knockback=0, detect=200, attack_range=160, lose=260,
              score=170, drops=[energy(0.35)], light=PILOT, radius=26, los=False),
        enemy("suintelle", "Suintelle",
              "Une chauve-souris de cuir mouillé et de zinc de gouttière : elle lâche une pluie de gouttes d'égout qui "
              "empoisonnent et rase le sol sur toi.",
              "flying", [14, 14], 4,
              [_atk("pluie_d_egout", "Pluie d'égout", "rain", 1, 130, 0.6, 0.3, 0.6, 2.8, *CLASSIC, projectileSpeed=150,
                    count=4, spread=30, lead=0.26, rainHeight=56, knockback=130, **GOUTTE, **POISON),
               _atk("rase_motte", "Rase-motte", "dive", 1, 110, 0.5, 0.2, 0.5, 2.6, "telegraph_rase_motte",
                    "rase_motte", lungeSpeed=380, count=1, radius=56, lead=0, knockback=170)],
              flying=True, movement="fly", reaction="keepDistance", speed=54, chase=1.4, knockback=0, detect=200,
              attack_range=130, lose=260, preferred=80, score=180, drops=[energy(0.35)], light=PILOT, radius=26,
              sounds=sounds(alert="bat_screech")),
        enemy("ailette", "Ailette",
              "Un ventilateur d'aération qui a appris à voler : ses pales soufflent un vent qui repousse et charrie des "
              "écrous, et elles coupent de près.",
              "flying", [14, 12], 5,
              [_atk("souffle_d_ailette", "Souffle d'ailette", "gust", 1, 150, 0.7, 1.6, 0.7, 3.4, *CLASSIC, pull=90,
                    duration=1.6, burstInterval=0.5, count=1, spread=10, projectileSpeed=170, knockback=160, **ECROU),
               _atk("coup_de_pale", "Coup de pale", "melee", 1, 24, 0.35, 0.15, 0.5, 1.4, "telegraph_coup_de_pale",
                    "coup_de_pale", knockback=190)],
              flying=True, movement="fly", reaction="keepDistance", speed=50, chase=1.4, knockback=0.5, detect=200,
              attack_range=146, lose=260, preferred=90, mult={"charge_shot": 1.5}, score=210,
              drops=[energy(0.45)], light=PILOT, radius=28),
        enemy("manchonne", "Manchonne",
              "Un ver volant fait de manchons de tuyau emboîtés : il ondule dans l'air, crache un rivet et s'enroule "
              "sur toi (ses anneaux ralentissent).",
              "flying", [20, 10], 5,
              [_atk("rivet_crache", "Rivet craché", "projectile", 1, 170, 0.5, 0.2, 0.5, 2.2, *CLASSIC, minRange=30,
                    projectileSpeed=260, count=1, spread=0, origin=[16, -5], knockback=150, **RIVET),
               _atk("enroulement", "Enroulement", "lunge", 1, 100, 0.45, 0.35, 0.6, 2.4, "telegraph_enroulement",
                    "enroulement", minRange=0, lungeSpeed=300, knockback=170, **LENT)],
              flying=True, movement="fly", speed=58, chase=1.5, knockback=0, detect=200, attack_range=160, lose=260,
              score=190, drops=[energy(0.4)], light=PILOT, radius=26),
    ]]
