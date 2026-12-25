#!/usr/bin/env python3
"""Une leçon de « L'épreuve du pouvoir » bâtie pour de bon, en petit niveau (tools/levelgen/outremonde_salles.py : LECONS).

    python3 tools/levelgen/outremonde_lecons_essai.py <pouvoir> <style> <niveau.json>
    python3 tools/levelgen/outremonde_lecons_essai.py --liste

Il travaille sur une copie du générateur, dans un dossier temporaire : rien n'est écrit dans le dépôt, le monde livré n'est
jamais régénéré ici. Dans la copie seulement, le monde reçoit douze salles de plus (AJOUT), le tirage ne connaît que
« L'épreuve du pouvoir » (OM_FORCE) et toutes ses salles enseignent le pouvoir demandé (OM_LECON) ; la salle bâtie est
découpée comme le fait la preuve (outremonde_preuve.Monde.niveau) : passages bouchés, Nova à la bouche de la galerie,
le pouvoir de la leçon seul. À côté du niveau, <niveau.json>.reperes.json donne les lieux des preuves de la salle, en
pixels du niveau : {nom de la preuve: {"depart": [x, y], "arrivee": [x, y]}} (les pieds de Nova).
C'est le niveau que joue tests/test_outremonde_lecons.cpp. Code de sortie 1 si la salle n'a pas pu être bâtie.
"""
import atexit, json, os, shutil, subprocess, sys, tempfile

ICI = os.path.dirname(os.path.abspath(__file__))
WT = os.path.dirname(os.path.dirname(ICI))
sys.path.insert(0, ICI)
# Douze cases vides dans le monde livré (le trou des colonnes 6 à 9, en bas, bordé de salles ordinaires : depuis la 2.200.0,
# chaque salle du bord bas est bâtie par un type et n'a plus la place d'un passage) : aucune n'est gardée à un recoin livré,
# et l'une des salles qu'elles donnent a la place d'une galerie de 37 tuiles.
_AVANT = ['RRRRRRR..aRRRRbb..RRRRR', '.RRRRRR..aRRRaaa..RRRR.', '.RRRRR....RRRRR...RRRR.', '..RRRR....RRRR.....aa..']
_APRES = ['RRRRRRRRRaRRRRbb..RRRRR', '.RRRRRRRRaRRRaaa..RRRR.', '.RRRRRRRRRRRRRR...RRRR.', '..RRRRRRRRRRRR.....aa..']
AJOUT = tuple("".join('    "%s",\n' % l for l in g) for g in (_AVANT, _APRES))  # 2.201 : des rangs livrés les suivent


def bac():
    d = tempfile.mkdtemp(prefix="outremonde_lecons_essai_")
    atexit.register(shutil.rmtree, d, ignore_errors=True)
    os.makedirs(d + "/tools/levelgen"), os.makedirs(d + "/data/outremonde")
    for f in os.listdir(ICI):
        if f.endswith((".py", ".txt")):
            shutil.copy(os.path.join(ICI, f), d + "/tools/levelgen/")
    for f in ("assets", "docs"):
        os.symlink(WT + "/" + f, d + "/" + f)
    for f in os.listdir(WT + "/data"):
        if f != "outremonde":
            os.symlink(WT + "/data/" + f, d + "/data/" + f)
    for f in os.listdir(WT + "/data/outremonde"):
        shutil.copy(WT + "/data/outremonde/" + f, d + "/data/outremonde/")
    p = d + "/tools/levelgen/outremonde.py"
    with open(p, encoding="utf-8") as f:
        s = f.read()
    i = s.index("GRID = [")
    assert s.count(AJOUT[0], i, s.index("DELIVERED = [")) == 1, "la grille du monde a changé : revoir AJOUT"
    # 2.202 : les recoins des salles livrées sont écrits une fois pour toutes ; les salles d'essai en bouchent quelques-uns,
    # que la copie saute (le monde livré, lui, refuse toujours un recoin bouché).
    garde = "        if not bande_libre(rooms[r], c):\n            sys.exit("
    assert s.count(garde) == 1, "la garde des recoins livrés a changé : revoir bac()"
    s = s.replace(garde, "        if not bande_libre(rooms[r], c):\n            continue\n            sys.exit(")
    with open(p, "w", encoding="utf-8") as f:
        f.write(s[:i] + s[i:].replace(AJOUT[0], AJOUT[1], 1))
    return d


def batir(pouvoir, style, sortie):
    import outremonde_preuve as preuve
    d = bac()
    # La première salle d'un type est sa variante la plus simple (règle 9 du tirage) : un autre style se tire avec le style 1.
    env = {**os.environ, "OM_FORCE": "epreuve_du_pouvoir:" + ",".join(map(str, sorted({1, style}))), "OM_LECON": pouvoir}
    r = subprocess.run([sys.executable, d + "/tools/levelgen/outremonde.py", "--preuves", d + "/preuves.json"], cwd=d, env=env,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode:
        sys.exit("le monde d'essai ne se génère pas :\n" + r.stdout[-2000:])
    with open(WT + "/data/outremonde/outremonde.json", encoding="utf-8") as f:
        livrees = {r["id"] for r in json.load(f)["metadata"]["outremonde"]["rooms"]}  # elles gardent leur leçon (2.200.0)
    with open(d + "/preuves.json", encoding="utf-8") as f:
        salles = {k: v for k, v in json.load(f)["salles"].items()
                  if v.get("type") == "epreuve_du_pouvoir" and v.get("variante") == style and k not in livrees}
    if not salles:
        sys.exit("aucune salle n'a reçu la leçon « %s », style %d :\n%s" % (pouvoir, style, r.stdout[-1500:]))
    s, fiche = sorted(salles.items())[0]
    bouche = next(p["arrivee"] for p in fiche["preuves"] if p["nom"].startswith(("la bouche depuis ", "le pied des murs depuis ")))
    monde = preuve.Monde(d)
    niveau = monde.niveau(s, bouche, bouche, nom="lecon_%s_%d" % (pouvoir, style), pouvoirs=[pouvoir])
    niveau["objects"] = [o for o in niveau["objects"] if o["type"] != "exit"]  # le test regarde la zone de fin, pas une sortie
    X, Y = (v - preuve.M for v in monde.salle(s)["rect"][:2])
    lieu = lambda l: [v - o for v, o in zip(monde.pieds(s, l), (X, Y))]
    reperes = {p["nom"]: {"depart": lieu(p["depart"]), "arrivee": lieu(p["arrivee"])} for p in fiche["preuves"]}
    with open(sortie, "w", encoding="utf-8") as f:
        json.dump(niveau, f, ensure_ascii=False)
    with open(sortie + ".reperes.json", "w", encoding="utf-8") as f:
        json.dump(reperes, f, ensure_ascii=False)
    print("%s : la leçon « %s », style %d, bâtie dans la salle %s (%d objets)" % (sortie, pouvoir, style, s, len(niveau["objects"])))


def main():
    import outremonde_salles as salles
    if sys.argv[1:] == ["--liste"]:
        for (p, v) in sorted(salles.LECONS):
            print("%s %d%s" % (p, v, "" if (p, v) in salles.TRACES_PROUVES else "  (pas encore prouvé : hors tirage)"))
        return
    if len(sys.argv) != 4 or (sys.argv[1], int(sys.argv[2])) not in salles.LECONS:
        sys.exit(__doc__)
    batir(sys.argv[1], int(sys.argv[2]), os.path.abspath(sys.argv[3]))


if __name__ == "__main__":
    main()
