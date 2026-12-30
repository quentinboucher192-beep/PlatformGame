#!/usr/bin/env python3
"""L'Outremonde : le plan des tablettes de pouvoir — QUEL pouvoir se trouve dans QUELLE région, et à quelle profondeur.

Ce fichier ne pose aucune salle : il est LU par le générateur du monde (tools/levelgen/outremonde.py et ses salles), qui
place chaque tablette dans la bande de profondeur demandée. Le plan en clair, avec ses raisons : docs/OUTREMONDE_POUVOIRS.md
(« Le plan des tablettes du monde »).

    from outremonde_tablettes import REGIONS, TABLETTES, tablettes_de, bande_de

    python3 tools/levelgen/outremonde_tablettes.py            # le plan, région par région
    python3 tools/levelgen/outremonde_tablettes.py --check    # les preuves (code de sortie 0 : tout tient)

Ce que « --check » prouve :
  1. chaque pouvoir du jeu (data/powers/*.json) est placé une fois au plus, et aucun pouvoir inconnu n'est placé ;
  2. aucune région ne demande un pouvoir que son chemin d'accès ne donne pas : la tablette est dans une région ouverte
     AVANT, sur le chemin obligé de cette région (« obligatoire ») ;
  3. toutes les régions s'ouvrent (aucun cercle : une région qui demande ce qu'elle seule donne) ;
  4. les tablettes déjà livrées sont à leur place d'aujourd'hui (lues dans data/outremonde/outremonde.json, jamais écrit) ;
  5. un pouvoir de combat neuf attend avant chaque gardien, sauf les exceptions déclarées (SANS_COMBAT_NEUF) ;
  6. chaque tablette a sa leçon (« L'épreuve du pouvoir ») : un geste à apprendre, écrit ici, et son tracé s'il existe ;
  7. un pouvoir qui dépend d'un autre (DEPEND : la Ruée aérienne « avec le Dash ») n'est jamais trouvé avant lui ;
  8. une tablette qui ouvre une région est au milieu ou au fond d'une région que TOUT joueur traverse — jamais dans une
     branche facultative (FACULTATIVES, recalculées : les régions dont le Cœur ne dépend pas) ;
  9. le Cœur ne donne rien, n'a pas de tablette, et ne demande aucun pouvoir.

Changer le plan (par exemple quatre ou trois tablettes aux Racines) : seuls TABLETTES et, s'il le faut, SANS_COMBAT_NEUF
changent ; un pouvoir retiré du plan n'est simplement plus placé (« une fois au plus »).
"""

import json
import os
import sys

RACINE = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))

# Les bandes de profondeur d'une région, de son entrée à l'antre de son gardien : la part du chemin (0 = l'entrée,
# 1 = l'antre) où la tablette doit se trouver. Le générateur mesure ce chemin en salles.
BANDES = {"debut": (0.0, 1 / 3), "milieu": (1 / 3, 2 / 3), "fond": (2 / 3, 1.0)}

# Ce qu'il faut pour entrer dans une région (la maquette validée, docs/media/outremonde_maquette.html, table RG) :
#   ("rien",)            dès le portail
#   ("pouvoir", id)      un pouvoir, donc une tablette trouvée avant
#   ("forme", nom)       une forme, donnée par le gardien d'une autre région
#   ("objet", nom)       un objet (hors de ce plan : le générateur le pose)
#   ("tout",)            les huit formes et la clé du Cœur
# « donne » : ce que le gardien vaincu laisse (une forme, une clé, un plan).
REGIONS = {
    "seuil":    {"nom": "Le Seuil",                  "besoin": ("rien",),                    "gardien": None,                       "donne": None},
    "racines":  {"nom": "Les Racines suspendues",    "besoin": ("rien",),                    "gardien": "L'Aïeule-Racine",          "donne": ("forme", "mini")},
    # 2.237 : la Mer de nuages, sous les Racines (son seuil est à leur bas) ; son gardien, Le Berger des lunes, donne
    # l'Hélicoptère (GARDIENS de tools/levelgen/outremonde_formes.py). Aucune tablette : SANS_COMBAT_NEUF.
    "nuages":   {"nom": "La Mer de nuages",          "besoin": ("rien",),                    "gardien": "Le Berger des lunes",      "donne": ("forme", "helicoptere")},
    # 30 décembre : l'ordre des rangées. Les Sables s'ouvrent sous la Mer de nuages (la Foreuse ne sert qu'à leurs chambres
    # ensevelies, facultatives) ; la Forge sous les Sables ; les Conduits sous la Forge, par la couture (la Frappe sismique
    # ouvre la Forge, donc le chemin des Conduits). La Mini des Racines sert à leurs secrets, jamais au chemin.
    "conduits": {"nom": "Les Conduits",              "besoin": ("pouvoir", "ground_pound"),  "gardien": "Le Ver des conduits",      "donne": ("forme", "foreuse")},
    "sables":   {"nom": "Les Sables creux",          "besoin": ("rien",),                    "gardien": "La Reine des sables",      "donne": ("forme", "boule")},
    "forge":    {"nom": "La Forge noyée",            "besoin": ("pouvoir", "ground_pound"),  "gardien": "Le Fondeur",               "donne": ("forme", "geante")},
    "lacs":     {"nom": "Les Lacs du dessous",       "besoin": ("forme", "geante"),          "gardien": "Le Léviathan pâle",        "donne": ("forme", "poisson")},
    "cite":     {"nom": "La Cité des engrenages",    "besoin": ("pouvoir", "time_slow"),     "gardien": "L'Horloge sans aiguilles", "donne": ("forme", "ressort")},
    "jardins":  {"nom": "Les Jardins à l'envers",    "besoin": ("forme", "ressort"),         "gardien": "Le Jardinier renversé",    "donne": ("forme", "ombre")},
    "galeries": {"nom": "Les Galeries de poussière", "besoin": ("objet", "lanterne"),        "gardien": "Le Tisseur de poussière",  "donne": ("plan", "second_nid")},
    # 30 décembre : le Berger garde la Mer de nuages depuis la 2.237 ; l'Archipel a son gardien à lui, La Fileuse d'orbites,
    # qui laisse le plan de la Lunette des marées (l'Archipel devient une branche : FACULTATIVES).
    "archipel": {"nom": "L'Archipel des lunes",      "besoin": ("pouvoir", "glide"),         "gardien": "La Fileuse d'orbites",     "donne": ("plan", "lunette")},
    "ciel":     {"nom": "Le Ciel des épaves",        "besoin": ("forme", "helicoptere"),     "gardien": "L'Amiral fantôme",         "donne": ("plan", "teleporteur")},
    "cristal":  {"nom": "Les Cavernes de cristal",   "besoin": ("forme", "ombre"),           "gardien": "Le Prisme",                "donne": ("cle", "coeur")},
    "coeur":    {"nom": "Le Cœur de l'Outremonde",   "besoin": ("tout",),                    "gardien": "Le Cœur lui-même",         "donne": None},
}
FORMES = ("mini", "foreuse", "boule", "geante", "poisson", "ressort", "ombre", "helicoptere")

# Les pouvoirs qui servent à se battre : d'attaque, puis de défense. Les autres déplacent Nova ou l'aident à ramasser.
ATTAQUE = ("wave", "charge_shot", "boomerang", "boomerang_charge", "plasma_bomb", "ground_pound", "frost_nova", "impulse")
DEFENSE = ("shield", "time_slow", "decoy")
COMBAT = ATTAQUE + DEFENSE

# Un pouvoir passif qui ne sert qu'avec un autre : jamais trouvé avant lui.
DEPEND = {"air_dash": "dash"}

# Les branches : les régions dont aucune autre ne dépend pour atteindre le Cœur (leur gardien laisse un plan, pas une
# forme). Aucune tablette qui ouvre une région ne s'y trouve. « --check » recalcule cette liste.
FACULTATIVES = ("galeries", "archipel", "ciel")

# Les gardiens que Nova affronte sans pouvoir de combat neuf dans leur région : onze pouvoirs de combat pour onze
# gardiens (hors Cœur), dont trois aux Racines — la plainte du joueur porte sur le premier gardien. Le Cœur : tout y est déjà.
SANS_COMBAT_NEUF = ("nuages", "ciel", "cristal", "coeur")

# Les tablettes. Dans chaque région, l'ordre de la liste est l'ordre de rencontre sur le chemin.
#   bande        "debut" | "milieu" | "fond" (BANDES)
#   obligatoire  True : sur le chemin que nul ne peut manquer (toute tablette qui ouvre une région, la première attaque)
#   avant        "gardien" : la tablette est avant l'antre, sur son chemin (un pouvoir de combat pour ce gardien)
#   livree       l'identifiant de la salle où elle est aujourd'hui (data/outremonde/outremonde.json) ; None : à poser
#   lecon        le geste que la salle « L'épreuve du pouvoir » qui suit apprend ; trace : True si son tracé est écrit
#                dans tools/levelgen/outremonde_salles.py (epreuve_du_pouvoir)
#   pourquoi     une phrase
def _t(pouvoir, bande, pourquoi, lecon, obligatoire=False, avant=None, livree=None, trace=False):
    return {"pouvoir": pouvoir, "bande": bande, "obligatoire": obligatoire, "avant": avant, "livree": livree,
            "lecon": lecon, "trace": trace, "pourquoi": pourquoi}


TABLETTES = {
    "seuil": [],
    "nuages": [],
    "racines": [
        _t("wave", "debut", "La première attaque, dès la troisième salle : Nova ne traverse jamais une région les mains nues.",
           "Toucher de loin : un récepteur derrière une grille, puis un ennemi sur une corniche, puis deux alignés.",
           obligatoire=True, avant="gardien", livree="r2_1"),
        _t("dash", "milieu", "Le premier verrou de la région : les murs de cristal ouvrent ses branches.",
           "Foncer dans un pan de cristal : au sol, en l'air, au plafond.", obligatoire=True, livree="r3_4", trace=True),
        _t("triple_jump", "milieu", "Derrière un mur de cristal : les corniches hautes, donc les cœurs et les reliques.",
           "Trois sauts comptés : une colonne, puis un vide large, puis les deux à la suite.", livree="r-2_3"),
        # 2.211 : gardées par deux champions, au fond des profondeurs (le gardien a déjà son pouvoir de combat neuf, l'Onde)
        _t("charge_shot", "fond", "Une seconde attaque sans touche nouvelle (maintenir Attaque) : la récompense de L'Épervière.",
           "Charger puis relâcher : percer trois cibles alignées, puis charger pendant un saut.", livree="r-4_48"),
        _t("shield", "fond", "Tenir sous les salves, renvoyer les tirs : la récompense du Déraciné.",
           "Lever la bulle au bon moment : un tir renvoyé sur son tireur, puis un rideau traversé.", livree="r0_47"),
    ],
    "conduits": [
        _t("air_dash", "debut", "La suite du Dash, là où les courants d'air portent : un Dash de plus avant le sol.",
           "Deux Dash sans toucher terre : d'un courant à l'autre au-dessus du vide."),
        _t("boomerang", "fond", "Dans les tuyaux, une lame qui revient frappe ce qui est derrière un coude.",
           "Toucher à l'aller et au retour : deux cibles dos à dos, puis une cible derrière un angle.", avant="gardien"),
    ],
    "sables": [
        _t("magnet", "debut", "Les salles ensevelies sèment leurs éclats dans le sable : l'Aimant les ramène.",
           "Passer près sans s'arrêter : une traînée d'éclats au-dessus d'un sable mouvant."),
        _t("ground_pound", "fond", "Ouvre la Forge noyée (sols fissurés) et écrase ce qui s'enterre : sur le chemin obligé.",
           "Plonger sur un sol fissuré : une dalle, puis deux empilées, puis un ennemi sous Nova.",
           obligatoire=True, avant="gardien"),
    ],
    "forge": [
        _t("frost_nova", "milieu", "Geler dans la fonderie : un ennemi gelé devient une marche au-dessus de la lave.",
           "Geler puis monter : un ennemi figé sert de plateforme, puis deux en escalier.", avant="gardien"),
    ],
    "lacs": [
        _t("time_slow", "fond", "Ouvre la Cité des engrenages (portes à chrono) : sur le chemin obligé, avant le Léviathan.",
           "Ralentir pour passer : entre deux tirs, puis sous une herse qui retombe.", obligatoire=True, avant="gardien"),
    ],
    "cite": [
        _t("boomerang_charge", "milieu", "La mesure de la Cité : charger, relâcher au temps juste.",
           "Tenir puis lâcher : la lame chargée tourne sur la première cible ; la garder sur un rouage.", avant="gardien"),
    ],
    "jardins": [
        _t("impulse", "debut", "Tête en bas, la propulsion verticale devient un plongeon : elle ouvre les jardins.",
           "Monter d'un coup : briser une roche fissurée au-dessus, repousser un ennemi du bord.", avant="gardien"),
        _t("glide", "fond", "Ouvre l'Archipel des lunes (grands sauts) : sur le chemin obligé, sous la pluie qui monte.",
           "Tenir Saut en chute : un vide trop large pour trois sauts, puis un couloir de vent.", obligatoire=True),
    ],
    "galeries": [
        _t("decoy", "milieu", "Dans le noir, ce qui chasse Nova suit sa copie lumineuse.",
           "Poser le leurre, passer derrière : un guetteur détourné, puis deux tirs croisés.", avant="gardien"),
    ],
    "archipel": [
        _t("grapple", "debut", "D'une lune à l'autre : les ancres remplacent le sol.",
           "Viser une ancre : une, puis deux à la suite sans toucher terre."),
        _t("plasma_bomb", "fond", "Une bombe qui rebondit fait le tour d'une petite lune.",
           "Lancer pour le rebond : une roche fissurée derrière un angle, puis une cible de l'autre côté.", avant="gardien"),
    ],
    "ciel": [
        _t("recall", "milieu", "Dans les hauteurs, poser une balise avant un saut dont on peut tomber.",
           "Poser, tenter, revenir : un interrupteur loin au-dessus du vide, retour avant que la porte se ferme."),
    ],
    "cristal": [
        _t("teleport", "debut", "Les barrières de plasma et les lasers des prismes : passer au travers.",
           "Traverser une barrière : une, puis une barrière entre deux lasers qui battent."),
    ],
    "coeur": [],
}


def tablettes_de(region):
    """Les tablettes d'une région, dans l'ordre de rencontre."""
    return list(TABLETTES[region])


def bande_de(pouvoir):
    """(région, bande) d'un pouvoir placé ; None s'il ne l'est pas."""
    for region, liste in TABLETTES.items():
        for t in liste:
            if t["pouvoir"] == pouvoir:
                return region, t["bande"]
    return None


def ordre_d_ouverture():
    """Les régions dans l'ordre où elles s'ouvrent, par point fixe sur ce que Nova a quand elle arrive à leur porte.
    Rend (ordre, fermees) : `fermees` n'est pas vide quand une région demande ce que rien d'ouvert ne donne."""
    ouvertes, pouvoirs, formes, cles = [], set(), set(), set()
    reste = list(REGIONS)
    avance = True
    while avance and reste:
        avance = False
        for r in list(reste):
            genre = REGIONS[r]["besoin"]
            ok = (genre[0] in ("rien", "objet")
                  or (genre[0] == "pouvoir" and genre[1] in pouvoirs)
                  or (genre[0] == "forme" and genre[1] in formes)
                  or (genre[0] == "tout" and formes >= set(FORMES) and "coeur" in cles))
            if not ok:
                continue
            reste.remove(r)
            ouvertes.append(r)
            pouvoirs |= {t["pouvoir"] for t in TABLETTES[r]}
            donne = REGIONS[r]["donne"]
            if donne and donne[0] == "forme":
                formes.add(donne[1])
            if donne and donne[0] == "cle":
                cles.add(donne[1])
            avance = True
            break  # une région à la fois : l'ordre reste celui de REGIONS quand plusieurs sont ouvrables
    return ouvertes, reste


def necessaires(region, vu=None):
    """Les régions que TOUT joueur traverse pour entrer dans `region` : celle qui donne la forme ou la clé demandée,
    celle où attend le pouvoir demandé, et les leurs."""
    vu = set() if vu is None else vu
    besoin = REGIONS[region]["besoin"]
    sources = []
    if besoin[0] == "forme":
        sources = [r for r, i in REGIONS.items() if i["donne"] == ("forme", besoin[1])]
    elif besoin[0] == "pouvoir":
        sources = [r for r, liste in TABLETTES.items() if any(t["pouvoir"] == besoin[1] for t in liste)]
    elif besoin[0] == "tout":
        sources = [r for r, i in REGIONS.items() if i["donne"] and (i["donne"][0] == "forme" or i["donne"] == ("cle", "coeur"))]
    for r in sources:
        if r not in vu and r != region:
            vu.add(r)
            necessaires(r, vu)
    return vu


def pouvoirs_du_jeu():
    dossier = os.path.join(RACINE, "data", "powers")
    ids = []
    for nom in sorted(os.listdir(dossier)):
        if nom.endswith(".json"):
            with open(os.path.join(dossier, nom), encoding="utf-8") as f:
                ids.append(json.load(f)["id"])
    return ids


def tablettes_livrees():
    """{pouvoir: (salle, région)} du monde livré, lu dans ses fichiers (data/outremonde : le Seuil, puis les profondeurs)."""
    salles, objets = [], []
    for nom in ("outremonde.json", "profondeurs.json"):  # shortcut: the two files of today, read monde.json when a third comes
        chemin = os.path.join(RACINE, "data", "outremonde", nom)
        if os.path.exists(chemin):
            with open(chemin, encoding="utf-8") as f:
                monde = json.load(f)
            salles += monde["metadata"]["outremonde"]["rooms"]
            objets += monde["objects"]
    out = {}
    for o in objets:
        if o.get("type") != "power_unlock":
            continue
        x, y, w, h = o["rect"]
        cx, cy = x + w / 2, y + h / 2
        for s in salles:
            sx, sy, sw, sh = s["rect"]
            if sx <= cx < sx + sw and sy <= cy < sy + sh:
                out[o["props"]["power"]] = (s["id"], s["region"])
                break
        else:
            out[o["props"]["power"]] = (None, None)
    return out


def verifier():
    """La liste des défauts du plan (vide : tout tient)."""
    defauts = []
    jeu = pouvoirs_du_jeu()
    places = [(r, t) for r, liste in TABLETTES.items() for t in liste]
    # 0. La forme des données.
    if set(TABLETTES) != set(REGIONS):
        defauts.append("TABLETTES et REGIONS ne nomment pas les mêmes régions")
    for r, t in places:
        if t["bande"] not in BANDES:
            defauts.append(f"{r} : bande inconnue « {t['bande']} » pour {t['pouvoir']}")
        if t["avant"] not in (None, "gardien"):
            defauts.append(f"{r} : « avant » inconnu pour {t['pouvoir']}")
        if not t["lecon"].strip() or not t["pourquoi"].strip():
            defauts.append(f"{r} : {t['pouvoir']} sans leçon ou sans raison")
    for r, liste in TABLETTES.items():
        rangs = [list(BANDES).index(t["bande"]) for t in liste if t["bande"] in BANDES]
        if rangs != sorted(rangs):
            defauts.append(f"{r} : les tablettes ne sont pas dans l'ordre de leurs bandes")
    # 1. Chaque pouvoir du jeu une fois au plus ; aucun inconnu.
    vus = {}
    for r, t in places:
        if t["pouvoir"] not in jeu:
            defauts.append(f"{r} : « {t['pouvoir']} » n'est pas un pouvoir du jeu (data/powers)")
        if t["pouvoir"] in vus:
            defauts.append(f"« {t['pouvoir']} » est placé deux fois ({vus[t['pouvoir']]} et {r})")
        vus[t["pouvoir"]] = r
    for p in COMBAT:
        if p not in jeu:
            defauts.append(f"COMBAT nomme « {p} », qui n'est pas un pouvoir du jeu")
    # 2 et 3. Les portes : tout s'ouvre, et le pouvoir demandé attend avant, sur le chemin obligé.
    ordre, fermees = ordre_d_ouverture()
    for r in fermees:
        defauts.append(f"{REGIONS[r]['nom']} ne s'ouvre jamais : son besoin {REGIONS[r]['besoin']} n'est donné par aucune région ouverte avant elle")
    for r, info in REGIONS.items():
        if info["besoin"][0] != "pouvoir":
            continue
        p = info["besoin"][1]
        ou = vus.get(p)
        if ou is None:
            defauts.append(f"{info['nom']} demande « {p} », qui n'a pas de tablette")
            continue
        if ou == r or (r in ordre and ou in ordre and ordre.index(ou) >= ordre.index(r)):
            defauts.append(f"{info['nom']} demande « {p} », dont la tablette est dans {REGIONS[ou]['nom']} : pas avant sa porte")
        t = next(t for t in TABLETTES[ou] if t["pouvoir"] == p)
        if not t["obligatoire"]:
            defauts.append(f"« {p} » ouvre {info['nom']} : sa tablette doit être sur le chemin obligé de {REGIONS[ou]['nom']}")
    for r, info in REGIONS.items():
        donne = info["donne"]
        if donne and donne[0] == "forme" and donne[1] not in FORMES:
            defauts.append(f"{info['nom']} donne une forme inconnue : {donne[1]}")
    # 4. Les tablettes livrées, à leur place d'aujourd'hui.
    livrees = tablettes_livrees()
    for p, (salle, region) in sorted(livrees.items()):
        ou = vus.get(p)
        if ou is None:
            defauts.append(f"« {p} » est livré (salle {salle}) et n'est pas dans le plan")
            continue
        t = next(t for t in TABLETTES[ou] if t["pouvoir"] == p)
        if ou != region or t["livree"] != salle:
            defauts.append(f"« {p} » est livré dans {region}/{salle} ; le plan dit {ou}/{t['livree']}")
    for r, t in places:
        if t["livree"] is not None and t["pouvoir"] not in livrees:
            defauts.append(f"{r} : « {t['pouvoir']} » est dit livré (salle {t['livree']}) et n'est pas dans le monde")
    # 5. Un pouvoir de combat neuf avant chaque gardien, la première tablette du monde est une attaque.
    for r, info in REGIONS.items():
        if not info["gardien"]:
            continue
        neufs = [t["pouvoir"] for t in TABLETTES[r] if t["avant"] == "gardien"]
        for p in neufs:
            if p not in COMBAT:
                defauts.append(f"{info['nom']} : « {p} » est dit « avant le gardien » sans être un pouvoir de combat")
        if not neufs and r not in SANS_COMBAT_NEUF:
            defauts.append(f"{info['nom']} : aucun pouvoir de combat neuf avant {info['gardien']}")
        if neufs and r in SANS_COMBAT_NEUF:
            defauts.append(f"{info['nom']} est dans SANS_COMBAT_NEUF et a un pouvoir de combat neuf")
    premiere = next((t for r in ordre for t in TABLETTES[r]), None)
    if not premiere or premiere["pouvoir"] not in ATTAQUE or not premiere["obligatoire"]:
        defauts.append("la première tablette du monde n'est pas une attaque sur le chemin obligé")
    # 7. Un pouvoir qui dépend d'un autre n'est jamais trouvé avant lui.
    rang = {t["pouvoir"]: (ordre.index(r), i) for r in ordre for i, t in enumerate(TABLETTES[r])}
    for p, de in DEPEND.items():
        if p not in jeu or de not in jeu:
            defauts.append(f"DEPEND nomme « {p} » ou « {de} », qui n'est pas un pouvoir du jeu")
        elif p in rang and (de not in rang or rang[de] > rang[p]):
            defauts.append(f"« {p} » dépend de « {de} » et se trouve avant lui")
    # 8. Les branches, et les tablettes qui ouvrent une région.
    if "coeur" in REGIONS:
        branches = sorted(r for r in REGIONS if r not in necessaires("coeur") and r not in ("seuil", "coeur"))
        if branches != sorted(FACULTATIVES):
            defauts.append(f"FACULTATIVES dit {sorted(FACULTATIVES)} ; le calcul donne {branches}")
    for r, info in REGIONS.items():
        if info["besoin"][0] != "pouvoir" or info["besoin"][1] not in vus:
            continue
        ou = vus[info["besoin"][1]]
        t = next(t for t in TABLETTES[ou] if t["pouvoir"] == info["besoin"][1])
        if ou in FACULTATIVES:
            defauts.append(f"« {t['pouvoir']} » ouvre {info['nom']} depuis une branche facultative ({REGIONS[ou]['nom']})")
        if t["bande"] not in ("milieu", "fond"):
            defauts.append(f"« {t['pouvoir']} » ouvre {info['nom']} : sa tablette doit être au milieu ou au fond de {REGIONS[ou]['nom']}")
    # 9. Le Cœur : rien à donner, rien à trouver, aucun pouvoir demandé.
    coeur = REGIONS.get("coeur")
    if not coeur or coeur["besoin"] != ("tout",) or coeur["donne"] is not None or TABLETTES.get("coeur"):
        defauts.append("le Cœur doit demander les huit formes et la clé, ne rien donner et n'avoir aucune tablette")
    if len([r for r, i in REGIONS.items() if i["donne"] == ("cle", "coeur")]) != 1:
        defauts.append("la clé du Cœur doit être donnée par un gardien, un seul")
    if sorted(i["donne"][1] for i in REGIONS.values() if i["donne"] and i["donne"][0] == "forme") != sorted(FORMES):
        defauts.append("les huit formes doivent être données chacune par un gardien, une fois")
    return defauts


def traces_prouves():
    """Les tracés (pouvoir, style) de « L'épreuve du pouvoir » que outremonde_salles.py tient pour prouvés, donc tirés."""
    import outremonde_salles
    return set(outremonde_salles.TRACES_PROUVES)


def lecons_a_ecrire():
    """Les pouvoirs sans tracé prouvé de « L'épreuve du pouvoir » (ni livré, ni dans TRACES_PROUVES), dans l'ordre d'ouverture."""
    ordre, _ = ordre_d_ouverture()
    faits = {p for p, _ in traces_prouves()}
    return [t["pouvoir"] for r in ordre for t in TABLETTES[r] if not t["trace"] and t["pouvoir"] not in faits]


def main(argv):
    if "--check" in argv:
        defauts = verifier()
        for d in defauts:
            print("DÉFAUT :", d)
        ordre, _ = ordre_d_ouverture()
        places = sum(len(v) for v in TABLETTES.values())
        print(f"{places} tablettes sur {len(pouvoirs_du_jeu())} pouvoirs du jeu, {len(ordre)} régions ouvertes sur {len(REGIONS)}, "
              f"{len(lecons_a_ecrire())} leçons à écrire, {len(defauts)} défaut(s)")
        return 1 if defauts else 0
    ordre, _ = ordre_d_ouverture()
    for r in ordre:
        info = REGIONS[r]
        print(f"{info['nom']} — pour entrer : {' '.join(info['besoin'])} ; gardien : {info['gardien'] or 'aucun'}")
        for t in TABLETTES[r]:
            marques = [t["bande"]] + (["chemin obligé"] if t["obligatoire"] else []) + (["avant le gardien"] if t["avant"] else []) \
                + ([f"livrée ({t['livree']})"] if t["livree"] else [])
            print(f"    {t['pouvoir']:<17} {', '.join(marques)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
