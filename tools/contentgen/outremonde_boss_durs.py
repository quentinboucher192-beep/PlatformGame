"""« Des boss plus durs » (simulation 57) : les gardiens et les champions de L'Outremonde, durcis après coup.

Le joueur les trouvait tous beaucoup trop faciles : on les bat à l'épée simple, de près, en buvant des fioles. Ce module
reprend chaque fiche de boss que tools/contentgen/outremonde.py vient de bâtir (`durcir(d)`, appelé juste avant l'écriture,
toutes régions comprises) et la rend nettement plus dure, sans rien toucher aux créatures ordinaires :

* Des coups plus forts : +1 cœur à chaque attaque qui blesse et au contact ; à partir de la Cité (le septième antre), +1
  encore aux attaques de près.
* Des effets néfastes (game/gameplay/Afflictions.h), choisis par région (EFFETS) : l'effet « de près » sur toutes ses
  attaques au corps à corps (coup, onde au sol, bond, ruée, piqué, balayage, pas de lumière), l'effet « de loin » sur son
  tir le plus fort (ses deux plus forts quand il frappe peu de près) ; toujours deux attaques au moins. Le poison (un cœur toutes les 2 s, jamais le dernier, les
  fioles soignent moitié moins) punit le soin : c'est la réponse aux grosses réserves de fioles.
* Plus de corps à corps : plus rapide (sauf le Fileciel, qui pend pris dans son fil), il poursuit Nova de plus près ; ses attaques de près reviennent plus vite et plus
  souvent (poids doublé) ; les volants qui frappent de près la poursuivent au lieu de garder leurs distances, le Fileciel
  et la Mère Brume planent au-dessus d'elle pour piquer droit dessus (`above`), les autres gardent leurs distances de plus
  près (120 px au plus).
* Tenir compte des fioles : plus de points de vie (× 1,45 aux Racines, jusqu'à × 1,9 aux Galeries : le stock de cœurs et
  de fioles grandit d'un antre à l'autre), une dernière phase plus rapide (vitesse + 0,15, recharges × 0,85, un coup de plus
  par enchaînement), la rage plus tôt (60 s au lieu de 75).
* Les annonces raccourcissent un peu (× 0,9), jamais sous 0,7 s pour la Mer de nuages (ses tests) ni sous 0,55 s ailleurs :
  chaque attaque reste annoncée.

Les chiffres d'avant et d'après (le robot à l'épée simple de tests/test_boss_bench.cpp) sont dans docs/OUTREMONDE.md,
« Des boss plus durs »."""

import outremonde_creatures_vives  # noqa: E402  (des créatures plus vives : les créatures ordinaires des régions ouvertes)

# L'ordre des antres (le plafond des cœurs monte de 5 à chacun) : la marche de la difficulté.
ORDRE = ["racines", "nuages", "sables", "forge", "conduits", "lacs", "cite", "ciel", "cristal", "coeur", "jardins",
         "archipel", "galeries"]

# Par région : l'effet de ses coups de près, puis celui de ses tirs.
EFFETS = {
    "racines": ("poison", "poison"),   # la sève, les spores
    "nuages": ("stun", "slow"),        # la foudre, le vent
    "sables": ("slow", "poison"),      # le sable qui enlise, le dard
    "forge": ("burn", "burn"),         # la fonte
    "conduits": ("stun", "burn"),      # la décharge, la vapeur
    "lacs": ("slow", "slow"),          # l'eau froide
    "cite": ("stun", "stun"),          # le choc des engrenages
    "ciel": ("burn", "slow"),          # le feu follet, la rafale
    "cristal": ("slow", "stun"),       # le givre du cristal, l'éclat
    "coeur": ("poison", "stun"),       # le sang noué, le battement
    "jardins": ("poison", "poison"),   # les épines, le pollen
    "archipel": ("slow", "stun"),      # la gravité des lunes, le choc
    "galeries": ("poison", "slow"),    # la poussière, la toile
}

PRES = {"melee", "slam", "leap", "charge", "lunge", "dive", "sweep", "blink", "perch"}
# Les tirs et les rayons qui portent un effet (les zones qui durent, cage, crue, puits, rafale, ne le portent pas).
LOIN = {"projectile", "spread", "arc", "rain", "eruption", "cloud_shot", "tracker", "orbit", "spiral", "ring",
        "laser", "prism"}

# Les volants qui frappent de près : ils poursuivent Nova (ceux des nuages planent au-dessus d'elle pour piquer).
POURSUIVENT = {"amiral_fantome", "eperviere", "fileuse_orbites", "tisseur_poussiere", "berger_des_lunes"}
AU_DESSUS = {"fileciel", "mere_brume"}
# Le Fileciel pris dans son fil pend là où il est (tests/test_nuages_boss.cpp) : plus vite, il glisserait hors de sa fenêtre.
SA_VITESSE = {"fileciel"}


def _effet(a, effet, pres):
    """Pose l'effet `effet` sur l'attaque `a` (ses secondes : plus courtes pour un tir, qui touche plus souvent)."""
    if effet == "poison":
        a["poison"] = 6.0 if pres else 5.0
    elif effet == "burn":
        a["burn"] = 2.6 if pres else 2.0
    elif effet == "slow":
        a["slow"] = min(a.get("slow", 1.0) or 1.0, 0.5)
        a["slowDuration"] = max(a.get("slowDuration", 0.0), 2.2 if pres else 1.8)
    elif effet == "stun":
        a["stun"] = max(a.get("stun", 0.0), 0.7 if pres else 0.5)


def durcir_fiche(d, rang, pres_effet, loin_effet, *, pv, plancher=0.55, coups_pres_bonus=False, vitesse=1.35,
                 coups=1, rage=60, distances=True, au_dessus=(), poursuivent=(), plafond=None, annonce=0.9, pres_plus=True, choregraphie=True):
    """La passe, en place sur la fiche de boss `d` (aussi pour la campagne : tools/contentgen/campagne_boss_durs.py).

    `pv` : le facteur des points de vie ; `coups` : ce qu'ajoute chaque attaque qui blesse (et le contact), +1 encore de
    près si `coups_pres_bonus` ; `plafond` : jamais plus que ces cœurs par coup ; `rage` : la rage au plus tard (None :
    rien ne change, celle d'une phase reste la sienne) ; `distances` : il serre Nova de plus près ; `annonce` : le facteur de
    ses annonces (jamais sous `plancher`) ; `pres_plus` : ses attaques de près reviennent plus vite et plus souvent ;
    `choregraphie` : il poursuit plus vite et sa dernière phase s'accélère (False : les siennes, réglées au pas près)."""
    d["hp"] = int(round(d["hp"] * pv))
    borne = (lambda n: min(n, plafond)) if plafond else (lambda n: n)
    if coups:
        d["contactDamage"] = borne(d.get("contactDamage", 1) + coups)
    d["speed"] = int(round(d.get("speed", 40) * vitesse))
    if choregraphie:
        d["chaseSpeedMultiplier"] = max(d.get("chaseSpeedMultiplier", 1.2), 1.5)
    if not distances:
        pass
    elif not d.get("flying"):
        d["preferredDistance"] = min(d.get("preferredDistance", 150), 70)
    elif d["id"] in au_dessus:
        d["reaction"] = "above"
        d["preferredDistance"] = 110
    elif d["id"] in poursuivent:
        d["reaction"] = "chase"
        d["preferredDistance"] = min(d.get("preferredDistance", 150), 80)
    else:  # les autres volants gardent leurs distances, mais de plus près (l'Éclairaie : planer au-dessus lui faisait manquer ses piqués)
        d["preferredDistance"] = min(d.get("preferredDistance", 150), 120)
    pres, loin = [], []
    for a in d.get("attacks", []):
        if a.get("damage", 0) >= 1:
            if coups:
                a["damage"] = borne(a["damage"] + coups + (1 if coups_pres_bonus and a["type"] in PRES else 0))
            (pres if a["type"] in PRES else loin if a["type"] in LOIN else []).append(a)
        a["telegraph"] = round(max(min(a["telegraph"], plancher), a["telegraph"] * annonce), 3)
        if pres_plus and a["type"] in PRES:
            a["cooldown"] = round(a["cooldown"] * 0.65, 2)
            a["weight"] = a.get("weight", 1.0) * 2.0
    for a in pres:
        _effet(a, pres_effet, True)
    # Son tir le plus fort (le premier écrit, à force égale), deux s'il a moins de deux attaques de près : deux au moins.
    loin.sort(key=lambda a: -a["damage"])
    for a in loin[:1 if len(pres) >= 2 else 2]:
        _effet(a, loin_effet, False)
    boss = d["boss"]
    if rage is not None:
        boss["enrageTime"] = min(boss.get("enrageTime", 75), rage)
    if choregraphie and boss.get("phases"):
        p = boss["phases"][-1]
        p["speedMultiplier"] = round(p.get("speedMultiplier", 1.0) + 0.15, 2)
        p["cooldownMultiplier"] = round(p.get("cooldownMultiplier", 1.0) * 0.85, 3)
        p["combo"] = min(3, p.get("combo", 1) + 1)
    return d


def durcir(d):
    """La fiche `d` d'un boss de L'Outremonde (sa région dans d["outremonde"]), durcie ; une créature ordinaire d'une région
    ouverte, plus vive (outremonde_creatures_vives.py) ; toute autre fiche, intacte."""
    region = d.get("outremonde")
    if not d.get("boss"):
        # Des créatures plus vives : les créatures ordinaires des régions ouvertes passent par ici aussi (le générateur
        # appelle durcir pour chaque fiche écrite), après outremonde_durcir.py.
        return outremonde_creatures_vives.vivifier(d)
    if region not in EFFETS:
        return d
    rang = ORDRE.index(region)
    pres_effet, loin_effet = EFFETS[region]
    return durcir_fiche(d, rang, pres_effet, loin_effet, pv=1.45 + 0.0375 * rang,
                        plancher=0.7 if region == "nuages" else 0.55, coups_pres_bonus=rang >= ORDRE.index("cite"),
                        au_dessus=AU_DESSUS, poursuivent=POURSUIVENT, vitesse=1.0 if d["id"] in SA_VITESSE else 1.35)


# Les champions des Racines écrits à la main, sans générateur : leur fiche d'avant est gardée ici (outremonde_boss_base/), et
# data/enemies/<id>.json en est toujours refait durci (jamais durci deux fois).
SANS_GENERATEUR = ["deracine", "eperviere", "haute_voile"]


def ecrire_sans_generateur(data):
    import json
    import os
    base = os.path.join(os.path.dirname(os.path.abspath(__file__)), "outremonde_boss_base")
    for id in SANS_GENERATEUR:
        with open(os.path.join(base, id + ".json"), encoding="utf-8") as f:
            d = json.load(f)
        durcir(d)
        with open(os.path.join(data, id + ".json"), "w", encoding="utf-8") as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
            f.write("\n")
        print(id, "PV", d["hp"], "attaques", len(d.get("attacks", [])), "(champion sans générateur, durci)")
