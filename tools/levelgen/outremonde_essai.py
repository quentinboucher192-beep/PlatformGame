#!/usr/bin/env python3
"""L'essai « agrandir le monde » : ce qui est livré ne bouge pas quand on ajoute des salles.

    python3 tools/levelgen/outremonde_essai.py [autre copie de travail]

Il travaille sur des copies du générateur, dans un dossier temporaire : rien n'est écrit dans le dépôt. À lancer avant
chaque agrandissement du monde (environ 10 s). Code de sortie 1 au moindre échec.

1. chacune des 27 cases voisines du monde, seule, comme livraison suivante ;
2. toutes les cases possibles d'un coup, puis --freeze (refusé sans LIVRES, accepté avec), puis chaque case voisine de
   ce second monde comme troisième livraison ;
3. la chaîne des clés pour 1 à 80 salles nouvelles ; 4. l'arrêt net quand une place livrée n'existe plus.
"""
import atexit, json, os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

ICI = os.path.dirname(os.path.abspath(__file__))
WT = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(ICI))
SORTIE = tempfile.mkdtemp(prefix="outremonde_essai_")
atexit.register(shutil.rmtree, SORTIE, ignore_errors=True)
T, CW, CH = 16, 72, 40
echecs = []


def lire(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


def ecrire(p, s):
    with open(p, "w", encoding="utf-8") as f:
        f.write(s)


def bac(nom, source=WT):
    """Une copie du générateur dans son dossier, assets et le reste de data en liens."""
    d = os.path.join(SORTIE, nom)
    os.makedirs(d + "/tools/levelgen"), os.makedirs(d + "/data/outremonde")
    for f in os.listdir(source + "/tools/levelgen"):
        if f.endswith((".py", ".txt")):
            shutil.copy(source + "/tools/levelgen/" + f, d + "/tools/levelgen/")
    os.symlink(WT + "/assets", d + "/assets")
    for f in os.listdir(WT + "/data"):
        if f != "outremonde":
            os.symlink(WT + "/data/" + f, d + "/data/" + f)
    shutil.copy(WT + "/data/outremonde/objets.json", d + "/data/outremonde/")
    return d


def lancer(d, *options):
    r = subprocess.run([sys.executable, d + "/tools/levelgen/outremonde.py", *options], capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def monde(d):
    return json.loads(lire(d + "/data/outremonde/outremonde.json"))


def gele(d):
    return dict(l.split() for l in lire(d + "/tools/levelgen/outremonde_kept.txt").splitlines() if l.strip())


SRC = lire(WT + "/tools/levelgen/outremonde.py")
grille = lambda src: eval(re.search(r"^GRID = (\[.*?^\])", src, re.S | re.M).group(1))


def cases(g):
    return {(x, y): c for y, l in enumerate(g) for x, c in enumerate(l) if c != "."}


def origine(g):
    return min(k for k, c in cases(g).items() if c == "S")


def nom(g, c):
    s = origine(g)
    return "r%d_%d" % (c[0] - s[0], c[1] - s[1])


def voisines(g):
    k = cases(g)
    return sorted({(x + a, y + b) for x, y in k for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))} - set(k), key=lambda c: (c[1], c[0]))


def avec(g, ajout):
    k = {**cases(g), **{c: "R" for c in ajout}}
    xs, ys = [x for x, _ in k], [y for _, y in k]
    x0, y0 = min(0, min(xs)), min(0, min(ys))
    return ["".join(k.get((x, y), ".") for x in range(x0, max(max(xs) + 1, len(g[0])))) for y in range(y0, max(max(ys) + 1, len(g)))]


def poser_grille(d, g, livree=False):
    p = d + "/tools/levelgen/outremonde.py"
    s = lire(p)
    txt = "[\n" + "".join('    "%s",\n' % l for l in g) + "]"
    s = re.sub(r"^GRID = \[.*?^\]", lambda _: "GRID = " + txt, s, count=1, flags=re.S | re.M)
    if livree:
        s = re.sub(r"^(DELIVERED = \[\[.*?^\])\]", lambda m: m.group(1) + ", " + txt + "]", s, count=1, flags=re.S | re.M)
    ecrire(p, s)


def om(m):
    """Coffres, clés et étal, comptés depuis le Seuil : nom (ou type) -> tout le reste."""
    sx, sy = next(r["rect"][:2] for r in m["metadata"]["outremonde"]["rooms"] if r["id"] == "seuil")
    out = {}
    for o in m["objects"]:
        if o["type"].startswith("om_") or (o["type"] == "sign" and "Épicerie" in o["props"]["text"]):
            x, y, w, h = o["rect"]
            out[o["id"] if o["type"] in ("om_coffre", "om_objet") else o["type"]] = (o["type"], x - sx, y - sy, w, h, json.dumps(o["props"], sort_keys=True))
    return out


def touche(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def juger(d, ref_om, ref_noms):
    """Ce qui a changé de ce qui était livré : (perdus, changés, nouveaux, ennemis dessus, balises sans sol)."""
    m = monde(d)
    noms = {o["id"]: o["type"] for o in m["objects"]}
    perdus = [i for i, t in ref_noms.items() if noms.get(i) != t]
    maintenant = om(m)
    changes = [i for i, v in ref_om.items() if maintenant.get(i) != v]
    nouveaux = {i: v for i, v in maintenant.items() if i not in ref_om}
    objets = [o for o in m["objects"] if o["type"].startswith("om_")]
    dessus = [(e["id"], o["id"]) for e in m["objects"] if e["type"] == "enemy" for o in objets if touche(e["rect"], o["rect"])]
    sols = [o["rect"] for o in m["objects"] if o["type"] == "solid" and o["props"].get("collision", True)]
    en_l_air = [o["id"] for o in m["objects"] if o["type"] in ("checkpoint", "om_coffre", "om_objet", "om_marchand")
                and not any(s[1] == -(-(o["rect"][1] + o["rect"][3]) // T) * T and s[0] < o["rect"][0] + o["rect"][2] and o["rect"][0] < s[0] + s[2] for s in sols)]
    return perdus, changes, nouveaux, dessus, en_l_air


def essai_case(prefixe, source, g, c, ref_om, ref_noms):
    r = nom(g, c)
    d = bac(prefixe + r, source)
    poser_grille(d, avec(g, [c]))
    code, sortie = lancer(d)
    if code:
        return r, c, None, sortie.strip().splitlines()[-1]
    return r, c, juger(d, ref_om, ref_noms), sortie


def serie(titre, prefixe, source, g, ref_om, ref_noms):
    print("\n== " + titre)
    vs = voisines(g)
    ok, impossibles = [], []
    with ThreadPoolExecutor(os.cpu_count()) as ex:
        for r, c, v, texte in ex.map(lambda c: essai_case(prefixe, source, g, c, ref_om, ref_noms), vs):
            if v is None:
                impossibles.append(r)
                attendu = "no way into" in texte or "is kept for the delivered recoin" in texte  # étape 3: outremonde_formes.lay
                print("%-7s IMPOSSIBLE : %s" % (r, texte))
                if not attendu:
                    echecs.append(prefixe + r)
                continue
            ok.append(c)
            perdus, changes, nouveaux, dessus, en_l_air = v
            print("%-7s perdus %d, changés %d, nouveaux %d, ennemis dessus %d%s" % (
                r, len(perdus), len(changes), len(nouveaux), len(dessus), ", SANS SOL : %s" % en_l_air if en_l_air else ""))
            if perdus or changes or dessus:
                echecs.append(prefixe + r)
    print("%d cases : %d possibles, %d impossibles (%s)" % (len(vs), len(ok), len(impossibles), ", ".join(impossibles)))
    return ok


# 0. Le monde d'aujourd'hui, à l'octet.
d0 = bac("aujourdhui")
code, s = lancer(d0, "--freeze")
f = "data/outremonde/outremonde.json"
pareil = not code and lire(os.path.join(d0, f)) == lire(os.path.join(WT, f))
print("%s régénéré = celui du dépôt : %s" % (f, pareil))
if not pareil:
    echecs.append(f)
# Avant une livraison, la liste du dépôt attend encore les noms nouveaux : aucun de ceux qu'elle a ne manque.
avant, apres = gele(WT), gele(d0)
print("outremonde_kept.txt : %d noms livrés, tous gardés : %s ; à geler à la livraison : %s" % (
    len(avant), avant.items() <= apres.items(), ", ".join(sorted(apres.keys() - avant.keys())) or "aucun"))
if not avant.items() <= apres.items():
    echecs.append("outremonde_kept.txt")

# 1. Une case.
g0 = grille(SRC)
ref_om, ref_noms = om(monde(d0)), gele(d0)
assert len(ref_om) == 25  # 14 coffres, 9 clés, l'étal, son panneau
possibles = serie("Une salle de plus (livraison 1)", "1_", WT, g0, ref_om, ref_noms)

# 2. Toutes d'un coup, livrées, puis une troisième livraison.
print("\n== %d salles d'un coup (livraison 1), livrées, puis une salle de plus (livraison 2)" % len(possibles))
d1 = bac("livraison1")
g1 = avec(g0, possibles)
poser_grille(d1, g1, livree=True)
code, s = lancer(d1, "--freeze")
print("--freeze sans LIVRES :", "refusé" if code and "LIVRES" in s else "ACCEPTÉ")
if not code:
    echecs.append("freeze sans LIVRES")
code, s = lancer(d1)
assert not code, s
perdus, changes, nouveaux, dessus, en_l_air = juger(d1, ref_om, ref_noms)
print("perdus %d, changés %d, nouveaux %d, ennemis dessus %d, sans sol %s" % (len(perdus), len(changes), len(nouveaux), len(dessus), en_l_air))
for i, v in sorted(nouveaux.items()):
    print("   ", i, v[5])
if perdus or changes or dessus or not nouveaux:
    echecs.append("livraison1")
entree = re.search(r"for LIVRES in .*?:\n(1: .*?\]\},)\n", s, re.S).group(1)
p = d1 + "/tools/levelgen/outremonde_om_objets.py"
t = lire(p)
t2 = t.replace("\n    },\n}\nETAL", "\n    },\n    " + entree + "\n}\nETAL")
assert t2 != t
avant = lire(d1 + "/data/outremonde/outremonde.json")
ecrire(p, t2)
code, s = lancer(d1, "--freeze")
print("--freeze avec LIVRES :", "accepté" if not code else s, "; même monde que tiré :", lire(d1 + "/data/outremonde/outremonde.json") == avant)
if code or lire(d1 + "/data/outremonde/outremonde.json") != avant:
    echecs.append("freeze avec LIVRES")
serie("Troisième livraison : une salle autour du monde agrandi", "2_", d1, g1, om(monde(d1)), gele(d1))

# 3. La chaîne des clés, livraison de n salles.
sys.path.insert(0, WT + "/tools/levelgen")
sys.dont_write_bytecode = True
import outremonde_om_objets as M


class Salle:
    F, x0 = 40, 0


for n in range(1, 81):
    order = ["s%d" % i for i in range(n)]
    l = M.tirer({r: Salle for r in order}, order, [], lambda R, w: list(range(9, 60)))
    ouverts, sac = set(), [o for _, _, o in l["cles"]]
    clef = {"bois": "clebronze", "fer": "cleargent", "cristal": "clecristal"}
    while True:
        k = next((i for i, c in enumerate(l["coffres"]) if i not in ouverts and clef[c[2]] in sac), None)
        if k is None:
            break
        ouverts.add(k)
        sac.remove(clef[l["coffres"][k][2]])
        sac += [o for o, q in l["coffres"][k][3] for _ in range(q)]
    salles = [c[0] for c in l["coffres"] + l["cles"]]
    if len(ouverts) != len(l["coffres"]) or set(sac) & set(clef.values()) or len(salles) != len(set(salles)) or "frecep" in str(l):
        echecs.append("chaîne %d" % n)
print("\n== Chaîne des clés, 1 à 80 salles : %s" % ("tout s'ouvre, aucune clé de trop" if not any("chaîne" in e for e in echecs) else "BLOCAGE"))

# 4. Une place livrée qui n'existe plus : arrêt, rien d'écrit.
print("\n== Une place livrée qui n'existe plus")
m0 = monde(d0)
sallesm = {r["id"]: r["rect"] for r in m0["metadata"]["outremonde"]["rooms"]}
rx, ry, rw, rh = sallesm["r1_1"]
trou = next(((o["rect"][0] - rx) / T, r) for r, (rx, ry, rw, rh) in sallesm.items() for o in m0["objects"]
            if o["type"] == "oneway" and o["rect"][1] == ry + rh and rx <= o["rect"][0] < rx + rw and r not in ("seuil",))
COFFRE, ONDE = '("r1_1", 42, "bois"', 'ONDE = ("r2_1", 17)'
for quoi, f, ancien, nouveau in (("trappe dessous", "outremonde_om_objets.py", COFFRE, '("%s", %d, "bois"' % (trou[1], int(trou[0]))),
                                 ("dans le mur", "outremonde_om_objets.py", COFFRE, '("r-5_3", -1, "bois"'),
                                 ("tablette sur un tertre", "outremonde.py", ONDE, 'ONDE = ("r2_1", 8)')):
    d = bac("arret_" + quoi.replace(" ", "_"))
    p = d + "/tools/levelgen/" + f
    t = lire(p)
    assert ancien in t
    ecrire(p, t.replace(ancien, nouveau))
    code, s = lancer(d)
    ecrit = os.path.exists(d + "/data/outremonde/outremonde.json")
    print("%s : code %d, écrit %s : %s" % (quoi, code, ecrit, s.strip().replace("\n", " ")))
    if not code or ecrit or "never moves" not in s:
        echecs.append(quoi)

print("\nRÉSULTAT : " + ("0 échec" if not echecs else "%d ÉCHECS : %s" % (len(echecs), echecs)))
sys.exit(bool(echecs))
