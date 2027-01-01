"""Les Galeries de poussière, deuxième vague (1er janvier) : douze créatures de plus (vingt en tout), comme la 2.231 aux
Racines et la deuxième vague des Sables creux. Chacune joue d'une règle que le moteur sait déjà (aucune règle de simulation
ne change) et porte un effet néfaste propre à sa nature ; leurs tirs partent vite (ils passent ensuite par
outremonde_durcir, comme toutes les créatures ordinaires : × 1,5, jamais plus de 420 px/s). Écrites dans data/enemies par
tools/contentgen/outremonde.py (région « galeries ») ; posées dans les salles de la région par
tools/levelgen/outremonde_galeries.py (peupler, seconde vague : sur les places restées libres, rien de ce qui était posé
ne bouge). Leurs planches : tools/assetgen/characters/outremonde_<id>.py (rangées idle, walk, telegraph, attack, hurt,
death : toutes leurs attaques sont CLASSIC).

  acarine      Acarine : un acarien de poussière qui bondit (« hop ») et mord : sa morsure empoisonne.
  pholque      Pholque : une araignée aux pattes immenses et fines ; elle lance un fil qui colle, puis se jette sur Nova.
  lepisme      Lépisme : un poisson d'argent, vif comme l'éclair ; il file d'un coin d'ombre à l'autre (« teleport »).
  pipistrelle  Pipistrelle : une petite chauve-souris des galeries ; elle pique, et son cri part en anneau qui paralyse.
  lampyron     Lampyron : un ver luisant mâle qui vole ; ses grains de lueur froide partent en gerbe et paralysent.
  mitelle      Mitelle : une mite des vieux tissus ; elle lâche un nuage de poudre qui ralentit et empoisonne.
  grisette     Grisette : une boule de poussière tassée qui roule ; frappée, elle éclate (« fuse ») et ses voisines avec.
  fourmisse    Fourmisse : une fourmi soldat de cendre ; elle charge tête baissée et ses mandibules empoisonnent.
  mygale       Mygale : l'araignée du terrier, velue et lourde ; elle crache une boule de soie et bondit crochets devant.
  taupette     Taupette : une courtilière ; elle fouille le sol et le fait jaillir en gerbes de gravier sous Nova.
  cuirassin    Cuirassin : un coléoptère de suie à la carapace de face (« frontShield ») ; il fonce et écrase.
  spectrelle   Spectrelle : une silhouette de poussière où tout passe un moment (« phase ») ; son souffle froid ralentit.
"""
from bosses import _atk  # noqa: E402
from drakonys import CLASSIC, enemy  # noqa: E402

LUEUR, LUEUR_PALE, LUEUR_NOIRE = "#c8d0ff", "#eef0ff", "#5a5c8c"
POUSSIERE = "#e6dccb"
FLOCON = dict(projectile="flocon", gravity=0, projectileRadius=5, hitEffect="slam_dust", sound="sounds/story_puff.wav")
FIL = dict(projectile="fil", gravity=0, projectileRadius=4, hitEffect="slam_dust", sound="sounds/story_thread.wav")
GRAIN = dict(projectile="lueur", gravity=0, projectileRadius=4, hitEffect="hit_spark", sound="sounds/story_glow.wav")
GRAVIER = dict(projectile="gravier_tuf", projectileRadius=5, hitEffect="burrow_dirt", sound="sounds/slime_split.wav")


def _sons(hurt="enemy_hurt", death="enemy_death", alert="enemy_alert"):
    return {"hurt": f"sounds/{hurt}.wav", "death": f"sounds/{death}.wav", "alert": f"sounds/{alert}.wav"}


def _e(chance):
    return {"type": "energy_orb", "chance": chance}


def _h(chance):
    return {"type": "health_orb", "chance": chance}


def toutes():
    acarine = enemy(
        "acarine", "Acarine",
        "Un acarien de poussière gros comme une bille : il bondit sans cesse dans le noir, et sa morsure empoisonne.",
        "ground", [12, 10], 3,
        [_atk("morsure_d_acarien", "Morsure d'acarien", "melee", 1, 18, 0.4, 0.15, 0.4, 1.2, *CLASSIC, knockback=130,
              poison=4.0),
         _atk("saut_d_acarien", "Saut d'acarien", "leap", 1, 140, 0.45, 0.3, 0.5, 2.0, *CLASSIC, leapTime=0.55,
              projectileSpeed=170, knockback=150, poison=3.0)],
        movement="hop", hop=260, reaction="chase", speed=42, chase=1.5, knockback=0, detect=170, attack_range=140,
        lose=240, preferred=30, score=110, drops=[_e(0.3)], light=LUEUR, radius=16)
    pholque = enemy(
        "pholque", "Pholque",
        "Une araignée aux pattes immenses et fines comme des cheveux : son fil colle de loin, puis elle se jette sur toi.",
        "ground", [18, 14], 3,
        [_atk("fil_de_pholque", "Fil de pholque", "projectile", 1, 200, 0.5, 0.2, 0.45, 2.0, *CLASSIC, minRange=40,
              projectileSpeed=260, lead=0.6, origin=[4, -10], knockback=120, slow=0.5, slowDuration=1.6, **FIL),
         _atk("jetee_de_pholque", "Jetée", "lunge", 1, 90, 0.45, 0.3, 0.5, 1.6, *CLASSIC, lungeSpeed=320,
              knockback=170, poison=3.0)],
        movement="patrol", reaction="chase", speed=40, chase=1.5, knockback=0, detect=180, attack_range=180, lose=250,
        preferred=60, score=160, drops=[_e(0.35)], light=LUEUR, radius=20, sounds=_sons(alert="story_thread"))
    lepisme = enemy(
        "lepisme", "Lépisme",
        "Un poisson d'argent des vieux papiers, vif comme l'éclair : il file d'un coin d'ombre à l'autre et frappe où tu "
        "ne regardes pas.", "fast", [20, 8], 3,
        [_atk("coup_d_argent", "Coup d'argent", "lunge", 1, 90, 0.4, 0.3, 0.45, 1.4, *CLASSIC, lungeSpeed=340,
              knockback=170, poison=3.0),
         _atk("ecailles_d_argent", "Écailles d'argent", "spread", 1, 170, 0.5, 0.2, 0.45, 2.4, *CLASSIC, minRange=40,
              projectile="ecaille", projectileSpeed=260, gravity=0, count=3, spread=24, projectileRadius=4,
              origin=[8, -4], knockback=120, hitEffect="slam_dust")],
        movement="patrol", reaction="chase", speed=64, chase=1.6, knockback=0, detect=180, attack_range=170, lose=250,
        preferred=50, score=170, drops=[_e(0.4)], light=LUEUR_PALE, radius=18)
    lepisme["powers"]["teleport"] = {"enabled": True, "cooldown": 3.0, "range": 100}
    pipistrelle = enemy(
        "pipistrelle", "Pipistrelle",
        "Une petite chauve-souris des galeries, qui voit avec ses oreilles : elle pique sur toi, et son cri part en "
        "anneau qui te cloue sur place.", "flying", [18, 12], 3,
        [_atk("pique_de_pipistrelle", "Piqué", "dive", 1, 220, 0.45, 0.2, 0.45, 1.8, *CLASSIC, lungeSpeed=430, count=1,
              radius=60, lead=0.5, knockback=170, poison=3.0),
         _atk("cri_aigu", "Cri aigu", "ring", 1, 120, 0.6, 1.0, 0.6, 3.2, *CLASSIC, projectileSpeed=200, radius=130,
              spread=70, stun=0.5, knockback=130, projectile="flocon", sound="sounds/bat_screech.wav")],
        flying=True, movement="fly", reaction="chase", speed=58, chase=1.5, knockback=0, detect=200, attack_range=190,
        lose=260, preferred=70, mult={"wave": 1.5}, score=170, drops=[_e(0.4)], light=LUEUR_NOIRE, radius=20,
        sounds=_sons(alert="bat_screech"))
    lampyron = enemy(
        "lampyron", "Lampyron",
        "Un ver luisant mâle qui vole au ras des voûtes : ses grains de lueur froide partent en gerbe, et qui en prend un "
        "reste figé un instant.", "flying", [14, 12], 3,
        [_atk("gerbe_de_lueur", "Gerbe de lueur", "spread", 1, 200, 0.55, 0.2, 0.5, 2.2, *CLASSIC, minRange=40,
              projectileSpeed=260, count=3, spread=28, lead=0.5, origin=[4, 4], knockback=120, stun=0.4, **GRAIN),
         _atk("frolement", "Frôlement", "lunge", 1, 80, 0.45, 0.3, 0.5, 1.6, *CLASSIC, lungeSpeed=300, knockback=150)],
        flying=True, movement="fly", reaction="keepDistance", speed=50, chase=1.4, knockback=0, detect=200,
        attack_range=190, lose=260, preferred=90, mult={"wave": 1.5}, score=170, drops=[_e(0.4), _h(0.1)],
        light=LUEUR_PALE, radius=34)
    mitelle = enemy(
        "mitelle", "Mitelle",
        "Une mite des vieux tissus, toute de poudre grise : elle lâche sur toi un nuage qui colle aux jambes et ronge.",
        "flying", [16, 12], 3,
        [_atk("nuage_de_mite", "Nuage de mite", "cloud_shot", 1, 200, 0.6, 0.25, 0.5, 2.8, *CLASSIC,
              projectile="flocon", projectileSpeed=220, gravity=420, count=1, spread=0, lead=0.6, radius=34,
              duration=2.4, look="ash", projectileRadius=6, origin=[0, 6], knockback=110, hitEffect="slam_dust",
              slow=0.5, slowDuration=1.6, poison=3.0, sound="sounds/story_puff.wav"),
         _atk("battement_de_mite", "Battement", "lunge", 1, 80, 0.45, 0.3, 0.5, 1.6, *CLASSIC, lungeSpeed=280,
              knockback=150)],
        flying=True, movement="fly", reaction="chase", speed=48, chase=1.4, knockback=0, detect=190, attack_range=190,
        lose=250, preferred=80, mult={"wave": 1.5}, score=160, drops=[_e(0.35)], light=POUSSIERE, radius=22,
        sounds=_sons(alert="story_wings"))
    grisette = enemy(
        "grisette", "Grisette",
        "Une boule de poussière tassée qui roule vers toi : frappe-la, et elle éclate en un nuage qui fait éclater ses "
        "voisines.", "ground", [14, 12], 2,
        [_atk("roule_poussiere", "Roule-poussière", "charge", 1, 140, 0.5, 0.6, 0.5, 2.2, *CLASSIC, minRange=30,
              lungeSpeed=240, knockback=170, slow=0.5, slowDuration=1.4, sound="sounds/story_puff.wav")],
        movement="patrol", reaction="chase", speed=36, chase=1.4, knockback=0, detect=160, attack_range=140, lose=240,
        preferred=30, score=140, drops=[_e(0.3)], light=POUSSIERE, radius=18, sounds=_sons(death="story_puff"))
    grisette["fuse"] = {"seconds": 2.5, "trigger": "hit", "radius": 48, "damage": 2, "knockback": 260, "chain": True,
                        "effect": "slam_dust", "sound": "sounds/story_puff.wav"}
    fourmisse = enemy(
        "fourmisse", "Fourmisse",
        "Une fourmi soldat de cendre, la tête plus grosse que le corps : elle charge tête baissée et ses mandibules "
        "empoisonnent.", "ground", [20, 12], 4,
        [_atk("charge_de_fourmi", "Charge de fourmi", "charge", 1, 160, 0.55, 0.6, 0.6, 2.4, *CLASSIC, minRange=30,
              lungeSpeed=260, knockback=200),
         _atk("mandibules", "Mandibules", "melee", 1, 20, 0.4, 0.15, 0.45, 1.3, *CLASSIC, knockback=160, poison=4.0)],
        movement="patrol", reaction="chase", speed=44, chase=1.5, knockback=0.4, detect=170, attack_range=160, lose=240,
        preferred=30, score=170, drops=[_e(0.35)], light=LUEUR, radius=20)
    mygale = enemy(
        "mygale", "Mygale",
        "L'araignée du terrier, velue et lourde : elle crache une boule de soie qui colle, puis bondit crochets devant.",
        "heavy", [24, 16], 5,
        [_atk("boule_de_soie", "Boule de soie", "arc", 1, 190, 0.55, 0.2, 0.5, 2.4, *CLASSIC, minRange=40,
              projectileSpeed=240, count=1, lead=0.6, origin=[10, -8], knockback=130, slow=0.45,
              slowDuration=1.8, **{**FIL, "gravity": 620}),
         _atk("bond_de_mygale", "Bond de mygale", "leap", 1, 150, 0.5, 0.3, 0.5, 2.2, *CLASSIC, leapTime=0.6,
              projectileSpeed=180, knockback=190, poison=4.0)],
        movement="guard", reaction="chase", speed=34, chase=1.4, knockback=0.6, detect=180, attack_range=190, lose=250,
        preferred=50, score=220, drops=[_e(0.4), _h(0.2)], light=LUEUR_NOIRE, radius=22)
    taupette = enemy(
        "taupette", "Taupette",
        "Une courtilière aux pattes de pelle : elle fouille le sol des galeries et le fait jaillir en gerbes de gravier "
        "sous tes pieds.", "ground", [20, 12], 4,
        [_atk("gerbe_de_gravier", "Gerbe de gravier", "eruption", 1, 160, 0.6, 0.3, 0.6, 2.6, *CLASSIC, minRange=30,
              projectileSpeed=230, count=3, spread=26, stagger=0.12, lead=0.4, knockback=160,
              warningEffect="shockwave_dust", eruptionEffect="burrow_dirt", **{**GRAVIER, "gravity": 560}),
         _atk("coup_de_pelle", "Coup de pelle", "melee", 1, 20, 0.4, 0.15, 0.45, 1.3, *CLASSIC, knockback=170,
              slow=0.5, slowDuration=1.4)],
        movement="patrol", reaction="chase", speed=34, chase=1.4, knockback=0.3, detect=170, attack_range=150,
        lose=240, preferred=40, score=180, drops=[_e(0.35), _h(0.1)], light=POUSSIERE, radius=20)
    cuirassin = enemy(
        "cuirassin", "Cuirassin",
        "Un coléoptère de suie à la carapace épaisse : de face, elle arrête tes coups ; il fonce et écrase tout devant "
        "lui.", "heavy", [22, 16], 5,
        [_atk("ruee_de_cuirassin", "Ruée de cuirassin", "charge", 2, 180, 0.6, 0.6, 0.6, 2.6, *CLASSIC, minRange=40,
              lungeSpeed=270, knockback=230, stun=0.4, sound="sounds/dash.wav"),
         _atk("ecrasement", "Écrasement", "melee", 1, 22, 0.45, 0.15, 0.5, 1.6, *CLASSIC, knockback=190)],
        movement="guard", reaction="chase", speed=30, chase=1.4, knockback=0.7, detect=170, attack_range=180, lose=240,
        preferred=40, mult={"ground_pound": 1.5}, score=220, drops=[_e(0.5), _h(0.2)], light=LUEUR_NOIRE, radius=22,
        sounds=_sons(hurt="shield_block", death="shell_shatter"))
    cuirassin["frontShield"] = {"angle": 140, "turnSpeed": 1.6, "sound": "sounds/shield_block.wav"}
    spectrelle = enemy(
        "spectrelle", "Spectrelle",
        "Une silhouette de poussière qui flotte entre les poutres : un moment, tout passe au travers d'elle ; puis son "
        "souffle froid te glace les jambes.", "flying", [16, 20], 4,
        [_atk("souffle_froid", "Souffle froid", "projectile", 1, 200, 0.55, 0.2, 0.5, 2.2, *CLASSIC, minRange=40,
              projectileSpeed=260, lead=0.6, origin=[6, -6], knockback=130, slow=0.5, slowDuration=1.6, **FLOCON),
         _atk("etreinte_de_poussiere", "Étreinte de poussière", "lunge", 1, 80, 0.45, 0.3, 0.5, 1.6, *CLASSIC,
              lungeSpeed=280, knockback=160, poison=3.0)],
        flying=True, movement="fly", reaction="chase", speed=46, chase=1.4, knockback=0, detect=190, attack_range=190,
        lose=250, preferred=70, score=200, drops=[_e(0.4), _h(0.2)], light=LUEUR_PALE, radius=26,
        sounds=_sons(alert="story_soul"))
    spectrelle["phase"] = {"cycleSeconds": 5.0, "phaseSeconds": 1.8, "telegraph": 0.6}
    return [acarine, pholque, lepisme, pipistrelle, lampyron, mitelle, grisette, fourmisse, mygale, taupette,
            cuirassin, spectrelle]


if __name__ == "__main__":
    for d in toutes():
        assert all(a["telegraphAnim"] == "telegraph" and a["attackAnim"] == "attack" for a in d["attacks"]), d["id"]
        print(d["id"], d["size"], len(d["attacks"]))
