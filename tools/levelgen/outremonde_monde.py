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
]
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
    }, om["regions"]


def monde():
    fichiers, regions = [], []
    for ident, chemin in FICHIERS:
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
    return {"format": "cosmic-outremonde-monde", "version": 1, "fichiers": fichiers, "regions": regions}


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
