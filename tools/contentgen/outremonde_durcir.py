"""30 décembre, chantier « plus dur » : les créatures ordinaires de L'Outremonde deviennent dangereuses.

Une seule passe, appliquée par outremonde.py (main, ecrire_archipel) à chaque créature écrite qui n'est ni un boss (gardien,
champion, seigneur : leur durcissement est celui des boss) ni une monture. Les chiffres posés à la main dans les fiches de
chaque région restent la base ; cette passe les règle tous dans le même sens :

* des tirs plus rapides : ×1,5, davantage pour les tirs lents qu'on évitait en marchant (une vitesse v sous 100 px/s gagne
  encore la moitié de ce qui lui manque pour 100) ; un tir droit que sa gravité courbe garde son chemin (gravité × k²) ;
  un tir qui suit Nova reste plus lent qu'elle (`HOMING_MAX`) ; jamais plus de `SHOT_MAX` ; les ruées, les piqués et les
  charges vont 30 % plus vite, les bonds atterrissent plus tôt ;
* plus agressives : elles voient Nova de plus loin (×1,5, au moins +80 px), la gardent en vue plus longtemps, la
  poursuivent plus vite, tirent de plus loin et s'approchent davantage, avec moins de temps mort (récupération × 0,75,
  attente entre deux attaques × 0,65) ; l'annonce de chaque attaque (`telegraph`) ne change pas : un coup reste lisible ;
* plus de dégâts dans les régions profondes (`PROFONDEUR`, l'ordre du monde) : à partir de la Forge, les coups au corps à
  corps (mêlée, ruée, charge, piqué, bond, onde au sol…) font un cœur de plus ; à partir des Cavernes de cristal, les tirs
  isolés aussi, et le contact ; la distance au Seuil multiplie ensuite le tout comme avant (outremondeForces, × 1 à × 2) ;
* des effets selon la région (`EFFETS`, `AFFLICTIONS`) : le ralentissement et la paralysie ; depuis la simulation 57, le
  poison (les Racines, les Jardins) et la brûlure (la Forge, le feu follet du Ciel, le plasma des Cavernes, le soleil des
  Nuages), que portent les tirs comme les coups ;
* une vraie attaque pour celles qui ne faisaient qu'appeler, maudire ou geler le sol (`AJOUTS`), avec leurs propres images.

La Cité des engrenages bat la mesure (un temps vaut 0,4 s) : ses attentes restent sur la demi-mesure (0,2 s).
Les deux créatures qui ne se battent pas par nature (la cupule, qui fuit ; le tuteur, totem à briser) restent ainsi.
"""

SHOT_MAX = 420.0    # px/s : au-delà, plus rien ne se lit
HOMING_MAX = 125.0  # px/s : un tir qui suit reste plus lent que Nova à la course (on le sème)
LUNGE_MAX = 560.0

# L'ordre du monde, du Seuil au fond (game/outremonde/Outremonde.cpp, kNoms ; le Cœur en dernier).
PROFONDEUR = {"racines": 0, "conduits": 1, "sables": 2, "forge": 3, "lacs": 4, "cite": 5, "nuages": 5, "galeries": 6,
              "ciel": 6, "cristal": 7, "jardins": 7, "archipel": 8, "coeur": 9}
FORGE, CRISTAL = 3, 7

# Les types dont `projectileSpeed` est la vitesse d'un tir (ou d'une onde) qu'on doit esquiver.
TIRS = {"projectile", "spread", "arc", "rain", "spiral", "ring", "slam", "tracker", "eruption"}
# Les tirs droits dont la gravité courbe le chemin (l'arc, lui, vise où il tombe : Enemy::fireProjectiles).
GRAVES = {"projectile", "spread", "spiral"}
CORPS = {"melee", "lunge", "charge", "dive", "leap", "slam", "blink", "shell", "sweep"}
RUEES = {"lunge", "charge", "dive"}
DE_LOIN = {"projectile", "spread", "arc", "rain", "spiral", "laser", "eruption", "cloud_shot", "missile", "prism"}
NE_SE_BATTENT_PAS = {"cupule", "tuteur"}
# Détection qui sert de piège (la fausse orbe, la déguisée) : leur portée est celle où elles se découvrent.
PIEGES = {"perlaguet", "belladone"}

SLOW = dict(slow=0.55, slowDuration=1.4)
SLOW_FORT = dict(slow=0.45, slowDuration=1.6)


def stun(s):
    return dict(stun=s)


# Par créature : l'effet (de quoi se dégager à temps : ralentir, paralyser), et les types d'attaque qui le portent (les variantes plus loin du Seuil comprises).
EFFETS = {
    # Les Racines : la glu, la liane, la feuille qui colle ; l'onde de souche et le bond du gland qui sonnent.
    "lierrette": (SLOW, {"projectile"}), "volubile": (SLOW, {"spread"}), "rossolis": (SLOW_FORT, {"melee"}),
    "souchard": (stun(0.4), {"slam"}), "glandin": (stun(0.35), {"leap"}),
    # Les Conduits : la vapeur qui alourdit, la cymbale qui étourdit, le rivet qui retombe (AJOUTS).
    "lichevent": (SLOW, {"laser"}), "cymbalune": (SLOW, {"ring"}), "rivetin": (stun(0.35), {"leap"}),
    # Les Sables : le sable qui enlise, l'ambre qui englue.
    "sillonnier": (SLOW, {"eruption"}), "gouttambre": (SLOW, {"laser"}),
    # La Forge : la gueuse qui tombe (AJOUTS).
    "gueusard": (stun(0.4), {"slam"}),
    # Les Lacs : l'onde de la buvonde, la larme glacée.
    "buvonde": (stun(0.4), {"slam"}), "larmiere": (SLOW, {"arc"}),
    # La Cité : l'onde du pas de danse, la cloche qui assourdit.
    "pavane": (stun(0.3), {"slam"}), "tocsine": (SLOW, {"spread"}),
    # La Mer de nuages : la bise, le givre (AJOUTS).
    "virebise": (SLOW, {"projectile"}), "givron": (SLOW, {"spread"}),
    # Les Galeries : le bond du grillon sonne (son anneau, lui, ne paralyse pas : le moteur ne le porte pas).
    "stridule": (stun(0.4), {"leap"}),
    # Le Cœur : le battement qui sonne, la valve qui serre.
    "pulsine": (stun(0.4), {"slam"}), "valvule": (SLOW, {"ring"}),
    # Le Ciel des épaves : l'ancre qui tombe (le feu follet brûle : AFFLICTIONS).
    "ancrelle": (stun(0.45), {"slam"}),
    # Les Cavernes : la druse qui retombe, la lentille qui éblouit (le plasma brûle : AFFLICTIONS).
    "drusard": (stun(0.4), {"slam"}), "lentillard": (SLOW, {"laser"}),
    # Les Jardins : la fleur-ressort qui retombe, la pluie qui monte, les graines qui collent.
    "ressorelle": (stun(0.35), {"leap"}), "bruinelle": (SLOW, {"spread"}), "pendeloque": (SLOW, {"arc"}),
    # L'Archipel : la lune qui pèse, l'hameçon qui retient.
    "geodelune": (SLOW_FORT, {"lunge"}), "hameconne": (SLOW, {"projectile"}),
}


# Simulation 57 (le moteur des boss plus durs, game/gameplay/Afflictions.h) : le poison (un cœur toutes les 2 s, jamais le
# dernier) et la brûlure (un cœur toutes les 0,75 s, l'eau l'éteint) ; la paralysie passe désormais aussi par les tirs et les
# coups au contact. Une créature d'ici en remplace l'effet d'avant (le feu follet brûle au lieu de glacer).
POISON = dict(poison=3.0)
POISON_FORT = dict(poison=4.5)
BRULURE = dict(burn=1.2)
AFFLICTIONS = {
    # Les Racines : l'ortie, les spores, la vesse, la pelote de pollen, la bouche qui digère.
    "ortille": (POISON, {"melee"}), "morillon": (POISON, {"arc"}), "brumille": (POISON, {"spiral"}),
    "vesseloup": (POISON, {"ring"}), "bourdonne": (POISON, {"projectile"}), "nepenthe": (POISON_FORT, {"melee"}),
    # Les Jardins : les graines qui prennent racine, la racine qui court (le pollen marqué de la pollinaire, un « missile »,
    # ne porte aucun effet : un danger de boss).
    "pendeloque": (POISON, {"arc"}), "courtiliere": (POISON, {"tracker"}),
    # La Forge : les étincelles, la fonte, la scorie.
    "tenaillon": (BRULURE, {"spread"}), "lingotiere": (BRULURE, {"arc"}), "coulaile": (BRULURE, {"perch"}),
    # Le Ciel : le feu follet, le tonnelet qui éclate. Les Cavernes : le plasma. Les Nuages : le rayon de soleil.
    "lanterneau": (BRULURE, {"projectile"}), "poudrin": (BRULURE, {"arc"}), "plasmide": (BRULURE, {"ring"}),
    "zebrelle": (BRULURE, {"sunbeam"}),
    # Une paralysie portée par un tir, là où la région n'en avait aucune : la note de sel, l'onde de marée.
    "crissel": (stun(0.3), {"spread"}), "densette": (stun(0.3), {"ring"}),
}
_EFFETS_REMPLACES = ("slow", "slowDuration")


def _attaque(id, name, type, damage, range, telegraph, active, recover, cooldown, tele, anim, **kw):
    a = {"id": id, "name": name, "type": type, "damage": damage, "range": range, "telegraph": telegraph, "active": active,
         "recover": recover, "cooldown": cooldown, "telegraphAnim": tele, "attackAnim": anim, "knockback": 150}
    a.update(kw)
    return a


# Une vraie attaque pour qui ne faisait qu'appeler, maudire ou geler le sol ; et le bond qui paralyse là où la région n'en
# avait aucun. Leurs images sont celles de la créature, leurs tirs ceux de sa région.
AJOUTS = {
    "couvain": [_attaque("crachat_de_nymphe", "Crachat de nymphe", "spread", 1, 260, 0.7, 0.2, 0.6, 2.6, "telegraph",
                         "summon", projectile="samare", projectileSpeed=150, count=3, spread=24, origin=[0, -18],
                         sound="sounds/spore_spit.wav")],
    "lingotiere": [_attaque("eclaboussure_de_fonte", "Éclaboussure de fonte", "arc", 1, 220, 0.75, 0.2, 0.6, 2.8,
                            "telegraph", "summon", projectile="goutte_fonte", projectileSpeed=200, gravity=560, count=2,
                            spread=20, origin=[0, -20], sound="sounds/fireball.wav")],
    "givron": [_attaque("eclats_de_givre", "Éclats de givre", "spread", 1, 260, 0.7, 0.2, 0.6, 3.0, "telegraph",
                        "attack", projectile="ice_shard", projectileSpeed=200, count=3, spread=16, origin=[0, -14],
                        sound="sounds/freeze.wav")],
    "alourdine": [_attaque("chute_pesante", "Chute pesante", "lunge", 1, 120, 0.7, 0.45, 0.7, 2.6, "telegraph",
                           "attack", lungeSpeed=240, minRange=0, **SLOW_FORT)],
    "rivetin": [_attaque("saut_de_rivet", "Saut de rivet", "leap", 1, 150, 0.6, 0.6, 0.6, 3.2, "telegraph", "attack",
                         projectileSpeed=160, leapTime=0.6, lead=0.4, minRange=40)],
    "gueusard": [_attaque("chute_de_gueuse", "Chute de gueuse", "slam", 2, 80, 0.8, 0.3, 0.9, 3.4, "telegraph", "attack",
                          projectileSpeed=180, sound="sounds/story_stone.wav")],
}


def _tir(v, homing):
    if v <= 0:
        return v
    w = v * 1.5 + max(0.0, 100.0 - v) * 0.5
    if homing:
        w = min(w, max(v, HOMING_MAX))
    return round(min(w, max(v, SHOT_MAX)))


def _cite(t, least):
    return _arrondi(max(least, round(t / 0.2) * 0.2))


def _arrondi(x):
    return round(x, 2)


def durcir(d, region):
    """La passe, en place sur la fiche `d` de la région `region` (rien pour un boss, une monture, une non-combattante)."""
    if d.get("boss") or d.get("mount") or d["id"] in NE_SE_BATTENT_PAS or region not in PROFONDEUR:
        return d
    p = PROFONDEUR[region]
    cite = region == "cite"
    d["attacks"] = list(d.get("attacks", [])) + [dict(a) for a in AJOUTS.get(d["id"], [])]
    effet, porteurs = EFFETS.get(d["id"], (None, ()))
    mal, malades = AFFLICTIONS.get(d["id"], (None, ()))
    for a in d["attacks"]:
        t = a["type"]
        if t in TIRS and "projectileSpeed" in a:
            v = a["projectileSpeed"]
            a["projectileSpeed"] = _tir(v, a.get("homing", 0) > 0)
            if t in GRAVES and a.get("gravity") and v > 0:
                # Un tir qui retombe (ou qui monte, aux Jardins) garde son chemin, parcouru plus vite : sa gravité × k².
                a["gravity"] = round(a["gravity"] * (a["projectileSpeed"] / v) ** 2)
        if t in RUEES:
            a["lungeSpeed"] = round(min(a.get("lungeSpeed", 260) * 1.3, max(a.get("lungeSpeed", 260), LUNGE_MAX)))
        if t == "leap":
            a["leapTime"] = _arrondi(max(0.5, a.get("leapTime", 0.8) * 0.85))
        if t in DE_LOIN:
            a["range"] = round(a["range"] * 1.25)
        cd, rec = a.get("cooldown", 1.5) * 0.65, a.get("recover", 0.5) * 0.75
        a["cooldown"] = _cite(cd, 0.4) if cite else _arrondi(max(0.6, cd))
        a["recover"] = _cite(rec, 0.2) if cite else _arrondi(max(0.25, rec))
        if a.get("damage", 0) > 0 and t != "summon":
            if p >= FORGE and t in CORPS:
                a["damage"] = min(3, a["damage"] + 1)
            elif p >= CRISTAL and t in DE_LOIN and a.get("count", 1) <= 2 and t != "rain":
                a["damage"] = min(3, a["damage"] + 1)
        if effet and t in porteurs:
            a.update(effet)
        if mal and t in malades:
            if "burn" in mal:
                for k in _EFFETS_REMPLACES:
                    a.pop(k, None)
            a.update(mal)
    if d["id"] not in PIEGES:
        det = d["detectionRange"]
        d["detectionRange"] = round(min(max(det * 1.5, det + 80), max(det, 640)))
    d["loseRange"] = round(max(d["loseRange"], d["detectionRange"] * 2.2))
    if d.get("attackRange", 0) > 0 and any(a["type"] in DE_LOIN for a in d["attacks"]):
        d["attackRange"] = round(d["attackRange"] * 1.25)
    if d.get("reaction") == "chase":
        d["chaseSpeedMultiplier"] = _arrondi(min(2.2, d.get("chaseSpeedMultiplier", 1.4) * 1.25))
    elif d.get("reaction") == "keepDistance" and d.get("preferredDistance", 0) > 0:
        d["preferredDistance"] = round(d["preferredDistance"] * 0.85)
    if d.get("movement") not in ("stationary", "idle"):
        d["speed"] = round(d["speed"] * 1.1)
    if p >= CRISTAL and d.get("contactDamage", 0) > 0:
        d["contactDamage"] = min(3, d["contactDamage"] + 1)
    return d
