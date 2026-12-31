#!/usr/bin/env python3
"""Écrit data/outremonde/monde.json — l'index du monde de L'Outremonde (docs/OUTREMONDE_GRAND_MONDE.md, étape 4).

Le monde tient en un ou plusieurs fichiers de niveau (un par groupe de régions). L'index dit, pour chacun, où il
se trouve dans le monde et ce qu'il contient, sans qu'il faille l'ouvrir : le jeu, la carte, le voyage entre balises
et le wiki du site voient ainsi UN monde. Tout y est tiré des fichiers eux-mêmes : on ne l'édite jamais à la main.

    python3 tools/levelgen/outremonde_monde.py           écrit l'index
    python3 tools/levelgen/outremonde_monde.py --check   dit s'il est à jour (code 1 sinon), sans rien écrire

Un point du monde = un point du fichier + « origine » (le repère du monde est celui du fichier livré en 2.191).
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DATA = os.path.join(ROOT, "data")
OUT = os.path.join(DATA, "outremonde", "monde.json")

# Les fichiers du monde, dans l'ordre où ils s'ouvrent au joueur. Le premier est celui où une partie commence.
FICHIERS = [
    ("seuil", "outremonde/outremonde.json"),
    ("profondeurs", "outremonde/profondeurs.json"),  # 2.208 (étape 5, la couture) : les rangées 34 et plus des Racines
    ("nuages", "outremonde/nuages.json"),  # 2.235 : la Mer de nuages, les rangées 53 et plus
]
# 2.240 : chaque région ouverte a son fichier (outremonde.py, FICHIERS), dans l'ordre du monde. Une région fermée n'est pas
# déclarée par le Seuil : son fichier d'essai resté là (--ouvrir) n'entre pas dans le monde.
REGIONS_A_FICHIER = ["sables", "forge", "conduits", "lacs", "cite", "jardins", "galeries", "archipel", "ciel", "cristal", "coeur"]
BANDE = 32  # la roche que deux fichiers coupés dans une région partagent, au plus (outremonde.py, bandes ; Monde.cpp, kBande)


def fichier(ident, chemin):
    with open(os.path.join(DATA, chemin), encoding="utf-8") as f:
        level = json.load(f)
    om = level["metadata"]["outremonde"]
    origine = om.get("origine", [0, 0])
    if not (isinstance(origine, list) and len(origine) == 2 and all(isinstance(v, int) for v in origine)):
        sys.exit("outremonde_monde : %s : « origine » doit être deux entiers. Rien n'a été écrit." % chemin)
    b = level["bounds"]
    rect = [b[0] + origine[0], b[1] + origine[1], b[2], b[3]]
    if any(v != int(v) for v in rect):
        sys.exit("outremonde_monde : %s : des bornes qui ne sont pas entières. Rien n'a été écrit." % chemin)
    rooms = om["rooms"]
    regions = [r["id"] for r in om["regions"] if any(room["region"] == r["id"] for room in rooms)]
    return {
        "id": ident,
        "fichier": chemin,
        "origine": origine,
        "rect": [int(v) for v in rect],
        "regions": regions,
        "salles": len(rooms),
        "balises": sum(1 for o in level["objects"] if o["type"] == "checkpoint"),
        "liste": liste(level, rooms),
    }, om["regions"]


def liste(level, rooms):
    """2.212, le mode admin de la pause : chaque salle du fichier — [id, son type (sinon sa sorte), sa région, ses boss
    (l'id de leur créature), 2.216 : la force de ses autres créatures (« force » d'outremonde.py, 1 sinon), 2.232 : l'id de
    l'objet de chacun de ses boss, dans le même ordre (le bestiaire lit « vaincu » dans la sauvegarde, d'un fichier à
    l'autre), 2.239 : les régions où ses passages mènent, s'il y en a (rooms[].vers)], dans l'ordre du fichier, celles qui ont un
    point d'arrivée (rooms[].arrivee : pas les recoins)."""
    boss = {r["id"]: [] for r in rooms}
    gardiens = {r["id"]: [] for r in rooms}
    force = {r["id"]: 1 for r in rooms}
    for o in level["objects"]:
        p = o.get("props") or {}
        if o["type"] == "enemy":
            x, y, w, h = o["rect"]
            for r in rooms:
                X, Y, W, H = r["rect"]
                if X <= x + w / 2 < X + W and Y <= y + h / 2 < Y + H:
                    if p.get("boss"):
                        boss[r["id"]].append(p.get("enemy", ""))
                        gardiens[r["id"]].append(o["id"])
                    else:
                        force[r["id"]] = max(force[r["id"]], p.get("force", 1))
                    break
    return [[r["id"], r.get("type") or r["kind"], r["region"], boss[r["id"]], force[r["id"]], gardiens[r["id"]], *([r["vers"]] if r.get("vers") else [])]
            for r in rooms if "arrivee" in r]  # un recoin : non


def ouverts():
    with open(os.path.join(DATA, FICHIERS[0][1]), encoding="utf-8") as f:
        declarees = {r["id"] for r in json.load(f)["metadata"]["outremonde"]["regions"]}
    out = []
    for ident, chemin in FICHIERS:  # la Mer de nuages aussi : sa suite, « nuages_2 »... (800 salles par région)
        out.append((ident, chemin))
        n = 2
        while ident == "nuages" and os.path.isfile(os.path.join(DATA, "outremonde", "%s_%d.json" % (ident, n))):
            out.append(("%s_%d" % (ident, n), "outremonde/%s_%d.json" % (ident, n)))
            n += 1
    for r in REGIONS_A_FICHIER:
        if r in declarees:
            out.append((r, "outremonde/%s.json" % r))
            n = 2  # 800 salles par région (docs/OUTREMONDE_GRAND_MONDE.md § 7) : les fichiers qu'une région ajoute, « lacs_2 »...
            while os.path.isfile(os.path.join(DATA, "outremonde", "%s_%d.json" % (r, n))):
                out.append(("%s_%d" % (r, n), "outremonde/%s_%d.json" % (r, n)))
                n += 1
    return out


def monde():
    fichiers, regions = [], []
    for ident, chemin in ouverts():
        f, declared = fichier(ident, chemin)
        for other in fichiers:
            a, b = f["rect"], other["rect"]
            iw = min(a[0] + a[2], b[0] + b[2]) - max(a[0], b[0])
            ih = min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1])
            if iw > BANDE and ih > BANDE:
                sys.exit("outremonde_monde : %s et %s se recouvrent dans le monde. Rien n'a été écrit." % (ident, other["id"]))
        for r in declared:
            if r["id"] not in f["regions"]:
                continue
            if any(r["id"] == known["id"] for known in regions):
                continue  # étape 5 : une région continue dans le fichier suivant ; sa fiche nomme le premier
            regions.append({"id": r["id"], "name": r["name"], "color": r["color"], "fichier": ident})
        fichiers.append(f)
    # 2.212, le mode admin : le nom de chaque type de salle présent, tel que le catalogue l'écrit
    with open(os.path.join(ROOT, "docs", "media", "outremonde_salles.json"), encoding="utf-8") as f:
        noms = {t["id"]: t["nom"] for t in json.load(f)["types"]}
    presents = sorted({e[1] for f in fichiers for e in f["liste"]} & set(noms))
    return {"format": "cosmic-outremonde-monde", "version": 1, "fichiers": fichiers, "regions": regions,
            "types": [{"id": t, "name": noms[t]} for t in presents]}  # « name »: tools/i18n/extract.py en fait un texte


def main():
    unknown = sorted(set(sys.argv[1:]) - {"--check"})
    if unknown:
        sys.exit("outremonde_monde : option inconnue : %s" % " ".join(unknown))
    text = json.dumps(monde(), ensure_ascii=False, indent=1) + "\n"
    if "--check" in sys.argv:
        try:
            with open(OUT, encoding="utf-8") as f:
                same = f.read() == text
        except OSError:
            same = False
        print("data/outremonde/monde.json : " + ("à jour" if same else "PAS à jour (relancer tools/levelgen/outremonde_monde.py)"))
        sys.exit(0 if same else 1)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("data/outremonde/monde.json : %d fichier(s), %d région(s), %d salles" % (
        len(json.loads(text)["fichiers"]), len(json.loads(text)["regions"]), sum(f["salles"] for f in json.loads(text)["fichiers"])))


if __name__ == "__main__":
    main()
