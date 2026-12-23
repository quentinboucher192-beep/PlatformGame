#!/usr/bin/env python3
"""La sauvegarde témoin d'une livraison de l'Outremonde : tout ce qu'un joueur de cette version peut avoir dans son
fichier outremonde.json, et où cela se trouvait alors.

    python3 tools/levelgen/outremonde_temoin.py <version>      (ex. 2.194.0 ; depuis la racine du dépôt)
    python3 tools/levelgen/outremonde_temoin.py <version> <commit>   (après coup : le monde de ce commit de version)

À lancer UNE fois par livraison, sur le monde livré, AVANT de l'agrandir : écrit tests/data/outremonde_temoin_<version>.json,
jamais modifié ni refait ensuite (le fichier existe : rien n'est écrit). Le test « outremonde: a save of a version released
opens in the world of today and loses nothing » (tests/test_outremonde.cpp) relit tous les témoins dans le monde du dépôt.

Le témoin porte : « save », le fichier du joueur (toutes les salles visitées, tout ce qui se garde pris, la balise la plus
lointaine, la carte entière, une balise portable et un sac tombé : ces deux-là sont enregistrés en pixels du monde, pas en
noms comptés depuis le Seuil) ; « monde », ce que ces noms désignaient : chaque salle (sa place depuis le Seuil, sa taille),
chaque nom gardé (son type, sa salle, sa place depuis le Seuil), et la salle de la balise portable et du sac.
"""
import json
import os
import sys

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GARDES = {"shard", "heart_container", "power_unlock", "relic", "om_coffre", "om_objet"}  # outremonde::keptOnceTaken, sans le gardien
CELLULE = 64  # ExploredMap : la carte de la pause, en cellules


def temoin(monde):
    om = monde["metadata"]["outremonde"]
    salles = {r["id"]: r["rect"] for r in om["rooms"]}
    sx, sy = salles["seuil"][:2]

    def salle(x, y):
        """La plus petite salle qui tient ce point (un recoin plutôt que sa voisine), comme Layout::roomAt."""
        dedans = [(w * h, i) for i, (a, b, w, h) in salles.items() if a <= x < a + w and b <= y < b + h]
        return min(dedans)[1] if dedans else None

    noms = {}
    for o in monde["objects"]:
        garde = o["type"] in GARDES or o["type"] == "checkpoint" or (o["type"] == "enemy" and o.get("props", {}).get("boss"))
        if garde:
            x, y, w, h = o["rect"]
            noms[o["id"]] = {"type": o["type"], "salle": salle(x + w / 2, y + h / 2), "place": [x - sx, y - sy, w, h]}
    balises = sorted((o for o in monde["objects"] if o["type"] == "checkpoint"), key=lambda o: (o["rect"][1], o["rect"][0]))
    pieds = lambda o: [o["rect"][0] + o["rect"][2] / 2, o["rect"][1] + o["rect"][3]]
    camp, sac = pieds(balises[-1]), pieds(min(balises, key=lambda o: o["rect"][0]))
    camp[0] += 48  # à trois tuiles de la balise, sur le même sol
    # Le jeu enregistre ces places dans le repère du monde (fichier + « origine »), et le coin de la carte s'il n'est pas 0, 0.
    ox, oy = om.get("origine", [0, 0])
    bx, by, bw, bh = (monde["bounds"][k] for k in ("x", "y", "w", "h")) if isinstance(monde["bounds"], dict) else monde["bounds"]
    colonnes, lignes = -(-int(bw) // CELLULE), -(-int(bh) // CELLULE)
    save = {
        "format": "cosmic.outremonde", "version": 1,
        "visited": sorted(salles),
        "taken": sorted(i for i, n in noms.items() if n["type"] != "checkpoint"),
        "powers": [o["props"]["power"] for o in monde["objects"] if o["type"] == "power_unlock"],
        "checkpoint": balises[-1]["id"],
        "reussies": sorted(r["id"] for r in om["rooms"] if "reussie" in r),
        "map": {"columns": colonnes, "rows": lignes, "runs": [0, colonnes * lignes]},
        "objets": {"version": 1, "vies": 3, "bourse": 120, "ramasses": 665, "coeurs": 0, "sante": 3, "cases": 8, "sac": [[0, "fiole", 1]],
                   "chutes": [{"x": sac[0] + ox, "y": sac[1] + oy, "piles": [["fiole", 2]]}],
                   "camp": {"x": camp[0] + ox, "y": camp[1] + oy}},
    }
    if bx + ox or by + oy:
        save["map"]["origine"] = [int(bx + ox), int(by + oy)]
    return {"save": save,
            "monde": {"seuil": [sx, sy], "bornes": [bx, by, bw, bh],
                      "salles": {i: [x - sx, y - sy, w, h] for i, (x, y, w, h) in sorted(salles.items())},
                      "noms": dict(sorted(noms.items())),
                      # the creatures have no name kept, but a room released keeps them where they stood
                      "creatures": sorted([o["props"]["enemy"], o["rect"][0] - sx, o["rect"][1] - sy, o["rect"][2], o["rect"][3]]
                                          for o in monde["objects"] if o["type"] == "enemy" and not o.get("props", {}).get("boss")),
                      "camp": {"salle": salle(camp[0], camp[1] - 8), "depuis_le_seuil": [camp[0] - sx, camp[1] - sy]},
                      "sac": {"salle": salle(sac[0], sac[1] - 8), "depuis_le_seuil": [sac[0] - sx, sac[1] - sy]}}}


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    sortie = os.path.join(RACINE, "tests", "data", "outremonde_temoin_%s.json" % sys.argv[1])
    if os.path.exists(sortie):
        sys.exit("%s existe : un témoin ne se refait pas (il dit ce que les joueurs de cette version ont dans leur fichier)." % sortie)
    if len(sys.argv) == 3:  # une version déjà livrée : son monde est dans l'historique
        import subprocess
        lu = subprocess.run(["git", "-C", RACINE, "show", sys.argv[2] + ":data/outremonde/outremonde.json"], capture_output=True)
        if lu.returncode:
            sys.exit("%s : pas de monde de l'Outremonde dans ce commit. Rien n'est écrit." % sys.argv[2])
        t = temoin(json.loads(lu.stdout.decode("utf-8")))
        # Fait après coup : ce que la sauvegarde nomme est sûr ; où se tenaient les choses ne l'est plus (des versions
        # suivantes ont pu déplacer un gardien, changer les créatures). Le test ne demande alors que les noms et leurs salles.
        t["histoire"] = sys.argv[2]
        del t["monde"]["creatures"]
    else:
        with open(os.path.join(RACINE, "data", "outremonde", "outremonde.json"), encoding="utf-8") as f:
            t = temoin(json.load(f))
    with open(sortie, "w", encoding="utf-8") as f:
        json.dump(t, f, ensure_ascii=False, indent=1)
        f.write("\n")
