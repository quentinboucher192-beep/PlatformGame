#!/usr/bin/env python3
"""Fabrique un monde d'essai de N salles hors du dépôt : outremonde_banc.py <dépôt> <dossier> <N> [--types] [--limite]
Sans --types, les salles ajoutées sont toutes ordinaires (typer() ne bâtit rien)."""
import json, os, re, shutil, subprocess, sys, time

DEPOT, D, N = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), int(sys.argv[3])
TYPES = "--types" in sys.argv
# Le dossier d'essai reçoit une copie des générateurs et un monde : jamais le dépôt, ni dedans, ni un autre arbre
# git, ni un dossier que cet outil n'a pas fait lui-même (il y laisse sa marque).
MARQUE = os.path.join(D, ".banc_outremonde")
_d, _depot = os.path.realpath(D), os.path.realpath(DEPOT)
if _d == _depot or _d.startswith(_depot + os.sep) or _depot.startswith(_d + os.sep):
    sys.exit("outremonde_banc : le dossier d'essai ne peut être ni le dépôt, ni dedans, ni autour. Rien n'a été écrit.")
if os.path.exists(D) and (os.path.exists(os.path.join(D, ".git")) or not os.path.isfile(MARQUE)):
    sys.exit("outremonde_banc : %s existe et n'est pas un dossier d'essai de cet outil (ou c'est un arbre git). "
             "Rien n'a été écrit." % D)
LIVREE = ["...RRSSRR...", "..RRRRRRRR..", ".RRRRRRRRRR.", "RRRRRRRRRRRR", ".RRRRRRRRRRR", "..RRRRRRRRR.", "....RRAAR..."]
GARDEES = {(4, 0), (-4, 1), (-5, 2), (6, 2), (6, 5), (4, 6)}  # depuis le Seuil (colonne 5, ligne 0)

if not os.path.isdir(D):
    for s in ("data/outremonde", "tools/levelgen"):
        os.makedirs(os.path.join(D, s))
    open(MARQUE, "w").write("dossier d'essai de tools/levelgen/outremonde_banc.py\n")
    for f in ("assets", "docs"):
        os.symlink(os.path.join(DEPOT, f), os.path.join(D, f))
    for f in os.listdir(os.path.join(DEPOT, "data")):
        if f not in ("outremonde",):
            os.symlink(os.path.join(DEPOT, "data", f), os.path.join(D, "data", f))
    for f in os.listdir(os.path.join(DEPOT, "data/outremonde")):  # everything but the world itself, made below
        if f != "outremonde.json":
            shutil.copy(os.path.join(DEPOT, "data/outremonde", f), os.path.join(D, "data/outremonde"))
for f in os.listdir(os.path.join(DEPOT, "tools/levelgen")):
    if f.endswith((".py", ".txt")):
        shutil.copy(os.path.join(DEPOT, "tools/levelgen", f), os.path.join(D, "tools/levelgen"))

def grille(n):
    if n <= 65:
        return LIVREE
    extra = n - 65
    cells = 78 + extra + 6  # 78 cases livrées en rectangle 12x7 moins les vides ; marge pour les gardées
    import math
    rows = max(7, round(math.sqrt((84 + extra) / 1.6)))
    cols = max(12, -(-(84 + extra + 30) // rows))
    ox, oy = (cols - 12) // 2, min(2, rows - 7)
    g = [["R"] * cols for _ in range(rows)]
    for y, l in enumerate(LIVREE):
        for x, c in enumerate(l):
            g[oy + y][ox + x] = c
    sx, sy = ox + 5, oy
    for x, y in GARDEES:
        g[sy + y][sx + x] = "."
    # retire des cases neuves depuis la fin jusqu'au compte voulu
    def compte():
        return sum(c == "R" for l in g for c in l) + 2 + 6
    y, x = rows - 1, cols - 1
    while compte() > n:
        if g[y][x] == "R" and not (oy <= y < oy + 7 and ox <= x < ox + 12):
            g[y][x] = "."
        x -= 1
        if x < 0:
            x, y = cols - 1, y - 1
    return ["".join(l) for l in g]

g = grille(N)
p = os.path.join(D, "tools/levelgen/outremonde.py")
s = open(p, encoding="utf-8").read()
txt = "[\n" + "".join('    "%s",\n' % l for l in g) + "]"
s = re.sub(r"^GRID = \[.*?^\]", lambda _: "GRID = " + txt, s, count=1, flags=re.S | re.M)
if not TYPES and N > 65:
    s = s.replace("    if K.batir(R):\n", "    if False and K.batir(R):\n")
    assert "if False and K.batir" in s
open(p, "w", encoding="utf-8").write(s)
t = time.time()
env = dict(os.environ)
if "--limite" not in sys.argv:  # --limite: the generator's own refusal past 45 000 objects is kept
    env["COSMIC_OM_BANC_SANS_LIMITE"] = "1"
r = subprocess.run([sys.executable, p], capture_output=True, text=True, env=env)
dt = time.time() - t
print(r.stdout[-1500:], r.stderr[-3000:])
out = os.path.join(D, "data/outremonde/outremonde.json")
if r.returncode == 0 and os.path.exists(out):
    # L'index du monde d'essai, tiré de son fichier (étape 4) : celui du dépôt, copié plus haut, parle du monde livré.
    subprocess.run([sys.executable, os.path.join(D, "tools/levelgen/outremonde_monde.py")], check=True, capture_output=True)
    m = json.load(open(out))
    print(json.dumps({"salles": len(m["metadata"]["outremonde"]["rooms"]), "objets": len(m["objects"]), "evenements": len(m["events"]),
                      "octets": os.path.getsize(out), "generateur_s": round(dt, 1), "grille": "%dx%d" % (len(g[0]), len(g)),
                      "bounds": m.get("bounds")}))
else:
    print("ECHEC", r.returncode, round(dt, 1))
