#!/usr/bin/env python3
"""Fabrique un grand monde d'essai de L'Outremonde, HORS du dépôt, pour mesurer (docs/PERFORMANCE.md, « La relance d'une
visite de L'Outremonde, monde par monde »). Rien du dépôt n'est modifié.

    python3 tools/perf/outremonde_grand_monde.py <dépôt> <dossier de sortie hors dépôt> <nombre de salles>

Il copie tools/levelgen dans la sortie, y agrandit la grille du générateur (des salles ordinaires ajoutées en anneaux
autour du monde livré), y écarte la seule règle qui refuse une région de plus de 150 salles sans 18 types de salles
(elle juge la variété, pas la taille), puis lance la copie : <sortie>/data/outremonde/outremonde.json. Le reste des
données du jeu est lié (liens symboliques) : une copie de cosmic_tests ou du jeu posée dans <sortie>/bin/ joue ce monde.
965 salles : environ 30 s et 14 Mo ; 4 200 salles : environ 8 min et 61 Mo."""
import json, os, re, shutil, subprocess, sys, time
WT, OUT, N = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), int(sys.argv[3])
T, CW, CH = 16, 72, 40
lire = lambda p: open(p, encoding="utf-8").read()
shutil.rmtree(OUT, ignore_errors=True)
os.makedirs(OUT + "/tools/levelgen"); os.makedirs(OUT + "/data/outremonde")
for f in os.listdir(WT + "/tools/levelgen"):
    if f.endswith((".py", ".txt")): shutil.copy(WT + "/tools/levelgen/" + f, OUT + "/tools/levelgen/")
for f in ("assets", "docs"): os.symlink(WT + "/" + f, OUT + "/" + f)
for f in os.listdir(WT + "/data"):
    if f != "outremonde": os.symlink(WT + "/data/" + f, OUT + "/data/" + f)
for f in os.listdir(WT + "/data/outremonde"):
    if f != "outremonde.json": shutil.copy(WT + "/data/outremonde/" + f, OUT + "/data/outremonde/")
# Monde d'essai : la règle « 18 types dans une grande région » juge la variété, pas la taille ; écartée dans la copie.
sal = lire(OUT + "/tools/levelgen/outremonde_salles.py")
assert "if len(ici) >= 150 and" in sal
open(OUT + "/tools/levelgen/outremonde_salles.py", "w", encoding="utf-8").write(sal.replace("if len(ici) >= 150 and", "if False and"))
src = lire(OUT + "/tools/levelgen/outremonde.py")
g = eval(re.search(r"^GRID = (\[.*?^\])", src, re.S | re.M).group(1))
k = {(x, y): c for y, l in enumerate(g) for x, c in enumerate(l) if c != "."}
s = min(c for c, v in k.items() if v == "S")
res = set()
for r in json.loads(lire(WT + "/tools/levelgen/outremonde_formes_livres.txt"))["rooms"]:
    x, y, w, h = r["rect"]
    for a in (int(x // (CW * T)), int((x + w - 1) // (CW * T))):
        for b in (int(y // (CH * T)), int((y + h - 1) // (CH * T))): res.add((a + s[0], b + s[1]))
# en anneaux autour du monde livré, jusqu'à N salles (59 livrées hors recoins + 6 recoins)
need, ring = N - 65, 0
while need > 0:
    ring += 1
    x0, y0, x1, y1 = -ring * 2, -ring, len(g[0]) + ring * 2, len(g) + ring
    for y in range(y0, y1):
        for x in range(x0, x1):
            if need > 0 and (x, y) not in k and (x, y) not in res: k[(x, y)] = "R"; need -= 1
xs, ys = [x for x, _ in k], [y for _, y in k]
grid = ["".join(k.get((x, y), ".") for x in range(min(xs), max(xs) + 1)) for y in range(min(ys), max(ys) + 1)]
txt = "[\n" + "".join('    "%s",\n' % l for l in grid) + "]"
src = re.sub(r"^GRID = \[.*?^\]", lambda _: "GRID = " + txt, src, count=1, flags=re.S | re.M)
open(OUT + "/tools/levelgen/outremonde.py", "w", encoding="utf-8").write(src)
print("grille %d x %d" % (len(grid[0]), len(grid)))
t = time.time()
r = subprocess.run([sys.executable, OUT + "/tools/levelgen/outremonde.py"], capture_output=True, text=True)
print(r.returncode, (r.stdout + r.stderr)[-1500:], "%.0f s" % (time.time() - t))
f = OUT + "/data/outremonde/outremonde.json"
if os.path.exists(f):
    m = json.load(open(f))
    print("salles", len(m["metadata"]["outremonde"]["rooms"]), "objets", len(m["objects"]), "Mo", os.path.getsize(f) / 1e6)
