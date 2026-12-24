#!/usr/bin/env python3
"""Le monde à ~240 salles, en attente : ses grilles, et de quoi le refaire à l'identique. DORMANT : la génération livrée
(outremonde.py) ne lit pas ce fichier, et rien n'est écrit dans le dépôt.

    python3 tools/levelgen/outremonde_candidat.py monde   <dossier> [244|242]   le monde seul, sans le jeu
    python3 tools/levelgen/outremonde_candidat.py arbre   <dossier> [244|242]   l'arbre d'essai (il faut build/bin) : preuves, tests
    python3 tools/levelgen/outremonde_candidat.py cherche <dossier> <graine> <essais>   d'autres grilles, de la même forme

Tout ce qui définit le candidat est sa GRILLE : le reste (arbre des salles, types, réserves, balises, coffres) est tiré par
outremonde.py d'après le nom des salles. Un type ajouté ou changé au catalogue, un butin de plus, et le même plan donne un
autre monde : la commande dit si le monde est encore celui qui a été mesuré. Suite : docs/OUTREMONDE_CANDIDAT.md.
"""
import collections
import hashlib
import json
import os
import random
import re
import shutil
import subprocess
import sys

DEPOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GENERATEUR = os.path.join("tools", "levelgen", "outremonde.py")
MONDE = os.path.join("data", "outremonde", "outremonde.json")

GRILLES = {
    "244": [
        "RRRRRRRRRRRSSRR.RRRRRRR",
        "RRRRRRR.RRRRRRRRRRRRRRR",
        "aaRRRR.RRRRRRRRRR.RRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRR",
        "RRabbRaRRRRRRRRRRRRRRRR",
        "RRabbRaRRRRRRRRRR.RRRRa",
        "RRRRRRaRRRRRAAR.RRRRRRa",
        "RRRaaaRRRRRRRRRRRaaaRRa",
        "RRRRRRR..RRRRRRR..RRRaR",
        "RRRRRRR..RRRRRRR..RRRaR",
        ".RRbbRR..RRRRRRR..RRRR.",
        ".aaaRR....RRRRR...RRRR.",
        "..RRRR....RRRR.....RR..",
    ],
    "242": [
        "aRRRRRRRRRRSSRR.RRRRRRa",
        "aRRRRRR.RRRRRRRRRRRRRRa",
        "aRRRRR.RRRRRRRRRR.RRRRR",
        "RRRRRRRRRRRRRRRRRRRRRRR",
        "RRRaRRRRRRRRRRRRRRaaRRa",
        "RRRaRRRRRRRRRRRRR.aaRRa",
        "RRRRRRRRRRRRAAR.RRRRRRa",
        "RRRRaaRRRRRRRRRRRRRRRRR",
        "RRRRaaR..RRRRRbb..RRRRR",
        "RRRRRRR..aRRRRbb..RRRRR",
        ".RRRRRR..aRRRaaa..RRRR.",
        ".RRRRR....RRRRR...RRRR.",
        "..RRRR....RRRR.....aa..",
    ],
}
MESURE = {"244": "14433e9da6cb223a7aab55e95f2ef675",
          "242": "d9a844bcb20cad946c517091e1e0b79a"}  # `empreinte` de chaque grille, le jour où elle a été mesurée

# La forme dont elles viennent : deux ailes, trois racines qui descendent. Première colonne : 6 à l'ouest du bloc livré.
DESSIN = [
    "######............#####",
    "######............#####",
    "######............#####",
    "######............#####",
    "######............#####",
    "######............#####",
    "######............#####",
    "#######################",
    "#######..#######..#####",
    "#######..#######..#####",
    ".######..#######..####.",
    ".#####....#####...####.",
    "..####....####.....##..",
]
GROUPES = [[(1, 0)], [(0, 1)], [(1, 0), (2, 0)], [(0, 1), (0, 2)], [(1, 0), (0, 1), (1, 1)]]  # les salles de 2 à 4 cases
# Cases tenues libres : la roche derrière les salles cachées livrées, au bord du premier monde (comptées depuis sa colonne 0).
LIBRES = {(9, 0), (1, 1), (0, 2), (11, 2), (11, 5), (9, 6)}


def lire(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


def grille_livree():
    return eval(re.search(r"^GRID = (\[.*?^\])", lire(os.path.join(DEPOT, GENERATEUR)), re.S | re.M).group(1))


def forme(graine, part):
    """Une grille de cette forme : `part` des cases commencent une grande salle, tirée avec cette graine."""
    livre = {(x, y): c for y, l in enumerate(grille_livree()) for x, c in enumerate(l) if c != "."}
    aj = {(i - 6, y): "R" for y, l in enumerate(DESSIN) for i, c in enumerate(l)
          if (i - 6, y) not in livre and (i - 6, y) not in LIBRES and (c == "#" or (0 <= i - 6 < 12 and y < 7))}
    rnd = random.Random(graine)
    for (x, y) in sorted(aj):
        if aj[(x, y)] != "R" or rnd.random() > part:
            continue
        for f in rnd.sample(GROUPES, len(GROUPES)):
            cs = [(x, y)] + [(x + a, y + b) for a, b in f]
            if all(aj.get(c) == "R" for c in cs):
                autour = {aj.get((cx + a, cy + b)) for cx, cy in cs for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))}
                aj.update(dict.fromkeys(cs, next(ch for ch in "abcdefghijklmnopqrstuvwxyz" if ch not in autour)))
                break
    tout = {**livre, **aj}
    xs, ys = [x for x, _ in tout], [y for _, y in tout]
    return ["".join(tout.get((x, y), ".") for x in range(min(xs), max(xs) + 1)) for y in range(min(ys), max(ys) + 1)]


def copie(d):
    """Le générateur et ses données, sans le jeu : les gros dossiers en liens."""
    os.makedirs(os.path.join(d, "tools", "levelgen"))
    os.makedirs(os.path.join(d, "data", "outremonde"))
    for f in os.listdir(os.path.join(DEPOT, "tools", "levelgen")):
        if f.endswith((".py", ".txt")):
            shutil.copy(os.path.join(DEPOT, "tools", "levelgen", f), os.path.join(d, "tools", "levelgen"))
    for f in ("assets", "docs"):
        os.symlink(os.path.join(DEPOT, f), os.path.join(d, f))
    for f in os.listdir(os.path.join(DEPOT, "data")):
        if f != "outremonde":
            os.symlink(os.path.join(DEPOT, "data", f), os.path.join(d, "data", f))
    for f in os.listdir(os.path.join(DEPOT, "data", "outremonde")):
        if f != "outremonde.json":
            shutil.copy(os.path.join(DEPOT, "data", "outremonde", f), os.path.join(d, "data", "outremonde"))


def generer(d, grille):
    """Pose la grille dans le générateur du dossier et le lance : (code, texte)."""
    p = os.path.join(d, GENERATEUR)
    texte = "[\n" + "".join('    "%s",\n' % l for l in grille) + "]"
    neuf = re.sub(r"^GRID = \[.*?^\]", lambda _: "GRID = " + texte, lire(p), count=1, flags=re.S | re.M)
    with open(p, "w", encoding="utf-8") as f:
        f.write(neuf)
    r = subprocess.run([sys.executable, p, "--preuves", os.path.join(d, "preuves.json")], capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def types(d):
    salles = json.loads(lire(os.path.join(d, MONDE)))["metadata"]["outremonde"]["rooms"]
    return len(salles), collections.Counter(r["type"] for r in salles if r.get("type"))


def empreinte(d):
    """Ce dont les preuves dépendent : salles, événements, objets — sans le butin des coffres, les marchands ni le décor."""
    m = json.loads(lire(os.path.join(d, MONDE)))
    objets = []
    for o in m["objects"]:
        if o["type"] in ("decor", "light", "emitter", "om_marchand"):
            continue
        objets.append(dict(o, props={k: v for k, v in o.get("props", {}).items() if k != "butin"}) if o["type"] == "om_coffre" else o)
    return hashlib.md5(json.dumps([m["metadata"]["outremonde"], m["events"], objets], sort_keys=True).encode()).hexdigest()


def main(argv):
    if len(argv) < 2 or argv[0] not in ("monde", "arbre", "cherche"):
        sys.exit(__doc__)
    quoi, d = argv[0], os.path.abspath(argv[1])
    if os.path.commonpath([d, DEPOT]) == DEPOT or os.path.exists(d):
        sys.exit("%s : il faut un dossier neuf, hors du dépôt. Rien n'est écrit." % d)
    if quoi == "arbre":
        r = subprocess.run([sys.executable, os.path.join(DEPOT, "tools", "levelgen", "outremonde_preuve.py"), "arbre", d])
        if r.returncode:
            sys.exit(r.returncode)
    else:
        copie(d)
    if quoi == "cherche":
        rnd = random.Random(int(argv[2]))
        for _ in range(int(argv[3])):
            graine, part = rnd.randrange(10 ** 6), rnd.choice([0.05, 0.07])
            code, _texte = generer(d, forme(graine, part))
            if code:
                continue
            n, t = types(d)
            haltes = t.pop("halte", 0)
            print("forme(%d, %.2f) : %d salles, %d typées, %d haltes, %d types, le moins posé %d fois"
                  % (graine, part, n, sum(t.values()), haltes, len(t) + 1, min(t.values())), flush=True)
        return
    nom = argv[2] if len(argv) > 2 else "244"
    if nom not in GRILLES:
        sys.exit("grille inconnue : %s (%s)" % (nom, ", ".join(GRILLES)))
    code, texte = generer(d, GRILLES[nom])
    print("\n".join(l[:400] for l in texte.splitlines() if l.startswith(("rooms", "types", "tension", "no way"))))
    if code:
        sys.exit(texte[-600:])
    pareil = empreinte(d) == MESURE[nom]
    print("%s : %s" % (nom, "le monde mesuré (au butin des coffres et au décor près)" if pareil else
                       "PAS le monde mesuré : le catalogue ou le générateur a changé depuis, preuves et mesures sont à refaire"))


if __name__ == "__main__":
    main(sys.argv[1:])
