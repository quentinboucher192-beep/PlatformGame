#!/usr/bin/env python3
"""Une leçon de « L'épreuve du pouvoir » bâtie pour de bon, en petit niveau (tools/levelgen/outremonde_salles.py : LECONS).

    python3 tools/levelgen/outremonde_lecons_essai.py <pouvoir> <style> <niveau.json> [<pouvoir> <style> <niveau.json> …]
    python3 tools/levelgen/outremonde_lecons_essai.py --liste

Il travaille sur une copie du générateur, dans un dossier temporaire : rien n'est écrit dans le dépôt, le monde livré n'est
jamais régénéré ici. Dans la copie seulement, le monde reçoit douze salles de plus (AJOUT), le tirage ne connaît que
« L'épreuve du pouvoir » (OM_FORCE) et toutes ses salles enseignent le pouvoir demandé (OM_LECON) ; la salle bâtie est
découpée comme le fait la preuve (outremonde_preuve.Monde.niveau) : passages bouchés, Nova à la bouche de la galerie,
le pouvoir de la leçon seul. À côté du niveau, <niveau.json>.reperes.json donne les lieux des preuves de la salle, en
pixels du niveau : {nom de la preuve: {"depart": [x, y], "arrivee": [x, y]}} (les pieds de Nova).
C'est le niveau que joue tests/test_outremonde_lecons.cpp. Code de sortie 1 si la salle n'a pas pu être bâtie.
Plusieurs leçons d'un coup (2.249) : un monde d'essai par leçon, générés en même temps (une vingtaine de minutes en tout
au lieu d'une par leçon). Pas un seul monde pour toutes : les règles 1 et 2 du tirage n'y posent qu'une ou deux épreuves.
"""
import atexit, json, os, re, shutil, subprocess, sys, tempfile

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
    with open(p, "w", encoding="utf-8") as f:
        f.write(s[:i] + s[i:].replace(AJOUT[0], AJOUT[1], 1))
    # 2.243 : une salle cachée livrée est accrochée dans une case qu'AJOUT remplit (r-2_11) : la copie ne garde pas celles-là.
    grille = re.findall(r'"([^"]*)"', s[i:s.index("]", i)])
    y0 = next(y for y in range(len(grille)) if grille[y:y + len(_AVANT)] == _AVANT)
    sx, sy = min((x, y) for y, l in enumerate(grille) for x, ch in enumerate(l) if ch == "S")
    remplies = {"r%d_%d" % (x - sx, y0 + k - sy) for k, (a, b) in enumerate(zip(_AVANT, _APRES)) for x in range(len(a)) if a[x] != b[x]}
    q = d + "/tools/levelgen/outremonde_cachees_livres.txt"
    if os.path.exists(q):
        with open(q, encoding="utf-8") as f:
            livre = json.load(f)
        livre["cachees"] = [c for c in livre.get("cachees", []) if c["id"] not in remplies]
        with open(q, "w", encoding="utf-8") as f:
            json.dump(livre, f, ensure_ascii=False)
    return d


def batir(pouvoir, style, sortie):
    import outremonde_preuve as preuve
    d = bac()
    # La première salle d'un type est sa variante la plus simple (règle 9 du tirage) : un autre style se tire avec le style 1.
    # Le monde d'essai, jamais livré, a douze salles de plus que le livré : le plafond d'objets d'un fichier ne le concerne pas.
    env = {**os.environ, "OM_FORCE": "epreuve_du_pouvoir:" + ",".join(map(str, sorted({1, style}))), "OM_LECON": pouvoir,
           "COSMIC_OM_BANC_SANS_LIMITE": "1", "PYTHONIOENCODING": "utf-8"}  # Windows : « → » n'existe pas en cp1252 (2.209)
    # 2.217 : ses salles ajoutées refont leurs voisines (r-2_9), qui perdent des éclats gardés : dans la copie seulement.
    r = subprocess.run([sys.executable, d + "/tools/levelgen/outremonde.py", "--preuves", d + "/preuves.json", "--accept-lost"], cwd=d, env=env,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding="utf-8", errors="replace")
    if r.returncode:
        sys.exit("le monde d'essai ne se génère pas :\n" + r.stdout[-2000:])
    with open(WT + "/data/outremonde/outremonde.json", encoding="utf-8") as f:
        livrees = {r["id"] for r in json.load(f)["metadata"]["outremonde"]["rooms"]}  # elles gardent leur leçon (2.200.0)
    with open(d + "/preuves.json", encoding="utf-8") as f:
        salles = {k: v for k, v in json.load(f)["salles"].items()
                  if v.get("type") == "epreuve_du_pouvoir" and v.get("variante") == style and k not in livrees}
    if not salles:
        sys.exit("aucune salle n'a reçu la leçon « %s », style %d :\n%s" % (pouvoir, style, r.stdout[-1500:]))
    decouper(preuve, preuve.Monde(d), pouvoir, style, sortie, *sorted(salles.items())[0])


def decouper(preuve, monde, pouvoir, style, sortie, s, fiche):
    """La salle `s` de la leçon, découpée en petit niveau dans `sortie` (et ses repères à côté)."""
    bouche = next(p["arrivee"] for p in fiche["preuves"] if p["nom"].startswith(("la bouche depuis ", "le pied des murs depuis ")))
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
    a = sys.argv[1:]
    if not a or len(a) % 3 or any(not a[i + 1].isdigit() or (a[i], int(a[i + 1])) not in salles.LECONS for i in range(0, len(a), 3)):
        sys.exit(__doc__)
    if len(a) == 3:
        return batir(a[0], int(a[1]), os.path.abspath(a[2]))
    enfants = [subprocess.Popen([sys.executable, os.path.abspath(__file__), *a[i:i + 3]], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                encoding="utf-8", errors="replace") for i in range(0, len(a), 3)]
    sorties = [e.communicate()[0] for e in enfants]
    for e, out in zip(enfants, sorties):
        print(out, end="")
    sys.exit(max(e.returncode for e in enfants))


if __name__ == "__main__":
    main()
