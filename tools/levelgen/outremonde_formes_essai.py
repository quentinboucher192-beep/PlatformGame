#!/usr/bin/env python3
"""L'essai des passages des formes pour les salles ajoutées au monde (outremonde_formes.py : _draw_more).

    python3 tools/levelgen/outremonde_formes_essai.py

Il travaille sur des copies du générateur, dans un dossier temporaire : rien n'est écrit dans le dépôt, le monde livré
n'est jamais régénéré ici. Code de sortie 1 au moindre échec. Dans les copies seulement, outremonde.py passe l'âge des
salles à outremonde_formes.lay (`age=age`) ; le dépôt ne le fait pas tant que le propriétaire du monde ne l'a pas décidé.
La région des Conduits n'existe pas encore : les copies donnent ses réglages aux salles ajoutées des Racines.

A. le monde d'aujourd'hui, âges passés : le même, à l'octet (aucune salle ajoutée, rien de tiré) ;
B. des salles de plus dans les Racines, réglages du dépôt : rien de tiré (les Racines ne reçoivent rien) ;
C. les mêmes, les Racines réglées pour en recevoir : les passages livrés ne bougent pas, chaque recoin est imprimé,
   chacun a sa chambre, ses éclats, son entrée, sa bouche libre ; aucune cage ;
D. la moitié de ces salles seulement : celles qui restent ont exactement les mêmes passages (le lot d'une salle ne
   dépend que d'elle) ;
E. le plafond : un recoin de plus au plus, celui de la salle au plus petit rang, les autres sont dites ;
F. une case d'EXCLUES n'est jamais prise ;
G. la « terre » de la Foreuse : seulement si une salle donne la Foreuse ; terre meuble de deux cases de haut ;
H. --freeze : les nouveaux passages rejoignent le fichier livré à la suite des anciens ; régénéré ensuite, rien n'est
   tiré et le monde est le même ; la case d'un recoin ainsi livré est gardée (une salle posée dessus : refus).
"""
import atexit, json, os, re, shutil, subprocess, sys, tempfile

ICI = os.path.dirname(os.path.abspath(__file__))
WT = os.path.dirname(os.path.dirname(ICI))
SORTIE = tempfile.mkdtemp(prefix="outremonde_formes_essai_")
atexit.register(shutil.rmtree, SORTIE, ignore_errors=True)
T, CW, CH = 16, 72, 40
MONDE = "data/outremonde/outremonde.json"
# Des cases vides du monde livré (colonne, ligne de GRID), chacune contre une salle et avec une case vide à côté ;
# aucune n'est gardée à un recoin livré. MOITIE : celles qui restent à l'essai D (aucune ne touche une case retirée).
AJOUT = [(2, 0), (10, 1), (0, 4), (1, 5), (3, 6), (10, 6)]
MOITIE = [(10, 1), (3, 6), (10, 6)]
RECOIN = r"formes: recoin en (r-?\d+_-?\d+) \((\w+), (\w+)\) contre (\S+)"
CAGE = r"formes: cage dans (\S+)"
REGLAGES = ('STYLES = {"conduits": ("tuyau", "terre", "fissure", "tuyau", "fil", "terre")}',
            'PART = {"conduits": 0.5}', 'PLAFOND = {"conduits": 6}')
echecs = []


def lire(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


def ecrire(p, s):
    with open(p, "w", encoding="utf-8") as f:
        f.write(s)


def remplacer(d, fichier, avant, apres, fois=1):
    p = d + "/tools/levelgen/" + fichier
    s = lire(p)
    assert s.count(avant) == fois, (fichier, avant, s.count(avant))
    ecrire(p, s.replace(avant, apres))


def bac(nom, ajout=(), styles=None, plafond=99, part=1.0, foreuse=False, exclues=()):
    """Une copie du générateur dans son dossier, assets et le reste de data en liens ; l'âge des salles y est passé.
    `styles` : les Racines reçoivent ces styles (sinon les réglages du dépôt), `plafond` compté en tout."""
    d = os.path.join(SORTIE, nom)
    os.makedirs(d + "/tools/levelgen"), os.makedirs(d + "/data/outremonde")
    for f in os.listdir(ICI):
        if f.endswith((".py", ".txt")):
            shutil.copy(os.path.join(ICI, f), d + "/tools/levelgen/")
    for f in ("assets", "docs"):
        os.symlink(WT + "/" + f, d + "/" + f)
    for f in os.listdir(WT + "/data"):
        if f != "outremonde":
            os.symlink(WT + "/data/" + f, d + "/data/" + f)
    shutil.copy(WT + "/data/outremonde/objets.json", d + "/data/outremonde/")
    remplacer(d, "outremonde.py", "outremonde_formes.lay(L, rooms, room_of, meta_rooms, (CW, CH), SEUIL)",
              "outremonde_formes.lay(L, rooms, room_of, meta_rooms, (CW, CH), SEUIL, age=age)")
    if styles:
        for avant, apres in zip(REGLAGES, ('STYLES = {"racines": %r}' % (tuple(styles),), 'PART = {"racines": %r}' % part,
                                           'PLAFOND = {"racines": %d}' % plafond)):
            remplacer(d, "outremonde_formes.py", avant, apres)
    if exclues:
        remplacer(d, "outremonde_formes.py", "EXCLUES = set()", "EXCLUES = %r" % (set(exclues),))
    if foreuse:
        remplacer(d, "outremonde_formes.py", 'm["forme"] = "mini"  # what its guardian gives', 'm["forme"] = "foreuse"  # (essai)', fois=2)
    if ajout:
        poser_grille(d, ajout)
    return d


def lancer(d, *options):
    r = subprocess.run([sys.executable, d + "/tools/levelgen/outremonde.py", *options], capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def poser_grille(d, ajout, livree=False):
    p = d + "/tools/levelgen/outremonde.py"
    s = lire(p)
    g = eval(re.search(r"^GRID = (\[.*?^\])", s, re.S | re.M).group(1))
    g = ["".join("R" if (x, y) in ajout else c for x, c in enumerate(l)) for y, l in enumerate(g)]
    txt = "[\n" + "".join('    "%s",\n' % l for l in g) + "]"
    s = re.sub(r"^GRID = \[.*?^\]", lambda _: "GRID = " + txt, s, count=1, flags=re.S | re.M)
    if livree:
        s = re.sub(r"^(DELIVERED = \[\[.*?^\])\]", lambda m: m.group(1) + ", " + txt + "]", s, count=1, flags=re.S | re.M)
    ecrire(p, s)


def monde(d):
    return json.loads(lire(os.path.join(d, MONDE)))


def note(nom, ok, detail=""):
    print("%-62s %s%s" % (nom, "oui" if ok else "NON", (" — " + detail) if detail else ""))
    if not ok:
        echecs.append(nom)


def dedans(o, r):
    cx, cy = o["rect"][0] + o["rect"][2] / 2, o["rect"][1] + o["rect"][3] / 2
    return r[0] <= cx < r[0] + r[2] and r[1] <= cy < r[1] + r[3]


def juger(nom, d, sortie, livres):
    """Les passages d'un monde agrandi : salle -> ses passages nouveaux, comme le générateur les a imprimés."""
    m = monde(d)
    passages = m["metadata"]["outremonde"]["passages"]
    note(nom + " : les %d passages livrés, les mêmes" % len(livres), passages[:len(livres)] == livres)
    nouveaux = passages[len(livres):]
    recoins, cages = re.findall(RECOIN, sortie), re.findall(CAGE, sortie)
    dits = [r[3] for r in recoins] + cages  # l'ordre du générateur : les recoins, puis les cages
    note(nom + " : chaque passage nouveau imprimé (%d recoins, %d cages)" % (len(recoins), len(cages)),
         len(dits) == len(nouveaux) and [p["kind"] == "cage" for p in nouveaux] == [False] * len(recoins) + [True] * len(cages),
         ", ".join("%s %s contre %s" % (c, s, r) for c, s, _, r in recoins))
    solides = [o["rect"] for o in m["objects"] if o["type"] == "solid" and o.get("props", {}).get("collision", True)]
    salles = [r for r in m["metadata"]["outremonde"]["rooms"] if r["kind"] == "cachee" and "acces" in r]
    for p in nouveaux:
        x, y, w, h = p["rect"]
        eclats = [o for o in m["objects"] if o["type"] == "shard" and dedans(o, p["rect"])]
        portes = [o for o in m["objects"] if o["type"] in ("soft_earth", "crevice") and dedans(o, [x - 2 * T, y, w + 4 * T, h + T])]
        if p["kind"] == "cage":
            ok = len(eclats) == 3 and p["forme"] == "mini" and len(portes) == 1 and portes[0]["type"] == "crevice"
        else:
            # Derrière : des éclats, et sa salle cachée dit qui y entre.
            salle = [r for r in salles if r["rect"][0] < x + w and x < r["rect"][0] + r["rect"][2] and r["rect"][1] < y + h and y < r["rect"][1] + r["rect"][3]]
            ok = len(eclats) >= 3 and len(salle) == 1 and salle[0]["acces"] == p["forme"]
            # L'entrée : terre meuble de deux cases de haut pour la Foreuse, fissure ou tuyau d'une case pour Mini.
            if p["kind"] == "terre":
                ok = ok and p["forme"] == "foreuse" and len(portes) == 1 and portes[0]["type"] == "soft_earth" and portes[0]["rect"][3] == 2 * T
            else:
                ok = ok and p["forme"] == "mini" and len(portes) == 1 and portes[0]["type"] == "crevice" and portes[0]["rect"][3] == T
        # Devant la bouche : le sol de la salle (un solide sous ses pieds), rien de solide où Nova se tient.
        mx, my = p["mouth"]
        debout = [mx - 6, my - 28, 12, 28]
        ok = ok and any(s[1] == my and s[0] <= mx < s[0] + s[2] for s in solides)
        ok = ok and not any(s[0] < debout[0] + debout[2] and debout[0] < s[0] + s[2] and s[1] < debout[1] + debout[3] and debout[1] < s[1] + s[3] for s in solides)
        note(nom + " : %s en %s : éclats (%d), entrée, bouche" % (p["kind"], [int(x // T), int(y // T)], len(eclats)), ok)
    par_salle = {}
    for rid, p in zip(dits, nouveaux):
        par_salle.setdefault(rid, []).append(p)
    return par_salle, recoins, cages


RACINES = ("fissure", "tuyau", "fil")

# A. Aujourd'hui : aucune salle ajoutée, rien de tiré.
d0 = bac("aujourdhui")
code, s = lancer(d0)
note("A. monde d'aujourd'hui, âges passés : celui du dépôt", not code and lire(os.path.join(d0, MONDE)) == lire(os.path.join(WT, MONDE)), s[-300:] if code else "")
if code:
    print("\nRÉSULTAT : 1 échec(s) — le générateur ne passe pas")
    sys.exit(1)
LIVRES = monde(d0)["metadata"]["outremonde"]["passages"]
RECOINS_LIVRES = sum(p["kind"] != "cage" for p in LIVRES)
note("A. rien de tiré", not re.search(RECOIN, s) and not re.search(CAGE, s))

# B. Des salles de plus dans les Racines, réglages du dépôt : rien.
d = bac("depot", AJOUT)
code, s = lancer(d)
note("B. %d salles de plus, réglages du dépôt : rien de tiré" % len(AJOUT),
     not code and not re.search(RECOIN, s) and not re.search(CAGE, s) and monde(d)["metadata"]["outremonde"]["passages"] == LIVRES, s[-400:] if code else "")

# C. Les Racines réglées pour en recevoir : chaque salle tire son recoin.
dC = bac("tout", AJOUT, RACINES)
code, sC = lancer(dC)
tout, recoinsC, cagesC = ({}, [], [])
if code:
    note("C. les Racines réglées pour en recevoir", False, sC[-400:])
else:
    tout, recoinsC, cagesC = juger("C", dC, sC, LIVRES)
    note("C. des recoins sont tirés, un par salle au plus, aucune cage", len(recoinsC) >= 2 and len({r[3] for r in recoinsC}) == len(recoinsC) and not cagesC)

# D. La moitié des salles : les passages de celles qui restent ne changent pas.
d = bac("moitie", MOITIE, RACINES)
code, s = lancer(d)
if code:
    note("D. la moitié des salles", False, s[-400:])
else:
    moitie, _, _ = juger("D", d, s, LIVRES)
    restent = {"r%d_%d" % (x - 5, y) for x, y in MOITIE}
    note("D. les salles qui restent : exactement les mêmes passages", bool(moitie) and moitie == {r: p for r, p in tout.items() if r in restent},
         "%s / %s" % (sorted(moitie), sorted(tout)))

# E. Le plafond : un recoin de plus, celui du premier rang.
if len(recoinsC) >= 2:
    d = bac("plafond", AJOUT, RACINES, plafond=RECOINS_LIVRES + 1)
    code, s = lancer(d)
    if code:
        note("E. le plafond", False, s[-400:])
    else:
        _, recoins, cages = juger("E", d, s, LIVRES)
        note("E. un recoin de plus, celui du premier rang", recoins == recoinsC[:1] and not cages)
        note("E. les salles au-dessus du plafond sont dites", len(re.findall(r"formes: aucun recoin pour \S+ \(le plafond", s)) >= len(recoinsC) - 1)

# F. Une case exclue n'est jamais prise.
if recoinsC:
    exclue = recoinsC[0][0]
    d = bac("exclue", AJOUT, RACINES, exclues=[exclue])
    code, s = lancer(d)
    if code:
        note("F. une case exclue", False, s[-400:])
    else:
        _, recoins, _ = juger("F", d, s, LIVRES)
        note("F. la case exclue %s n'est pas prise, les autres recoins sont les mêmes" % exclue,
             all(r[0] != exclue for r in recoins) and [r for r in recoins if r[3] != recoinsC[0][3]] == recoinsC[1:])

# G. La « terre » : seulement avec la Foreuse.
d = bac("terre", AJOUT, ("terre",), foreuse=True)
code, s = lancer(d)
if code:
    note("G. la terre meuble, une salle donne la Foreuse", False, s[-400:])
else:
    _, recoins, _ = juger("G", d, s, LIVRES)
    note("G. une salle donne la Foreuse : des recoins de terre meuble", bool(recoins) and all(r[1:3] == ("terre", "foreuse") for r in recoins))
d = bac("sans_foreuse", AJOUT, ("terre", "tuyau"))
code, s = lancer(d)
if code:
    note("G. sans la Foreuse", False, s[-400:])
else:
    _, recoins, _ = juger("G'", d, s, LIVRES)
    note("G'. aucune salle ne donne la Foreuse : aucune terre, des tuyaux", bool(recoins) and all(r[1:3] == ("tuyau", "mini") for r in recoins))

# H. --freeze de la copie C : ajoutés au fichier livré, rejoués sans tirage, leur case gardée.
if tout:
    entree = re.search(r"for LIVRES in .*?:\n(1: .*?\]\},)\n", sC, re.S)
    if entree:  # les coffres et les clés de cette livraison, comme le veut outremonde.py avant --freeze
        remplacer(dC, "outremonde_om_objets.py", "\n    },\n}\nETAL", "\n    },\n    " + entree.group(1) + "\n}\nETAL")
    poser_grille(dC, AJOUT, livree=True)
    tire = lire(os.path.join(dC, MONDE))
    fichier = dC + "/tools/levelgen/outremonde_formes_livres.txt"
    avant = json.loads(lire(fichier))
    code, s = lancer(dC, "--freeze")
    note("H. --freeze accepté, même monde que tiré", not code and lire(os.path.join(dC, MONDE)) == tire, s[-400:] if code else "")
    if not code:
        apres = json.loads(lire(fichier))
        note("H. fichier livré : les anciens intacts, les nouveaux à la suite, livraisons = 2",
             apres.get("livraisons") == 2 and all(apres[k][:len(avant[k])] == avant[k] for k in ("carves", "objects", "rooms", "passages"))
             and len(apres["passages"]) == len(avant["passages"]) + len(recoinsC) + len(cagesC))

        # Rejoués ensuite sans tirage : les mêmes passages, les mêmes objets aux mêmes places (les morceaux de roche
        # découpés ne sont pas comptés : leur ordre dans le fichier est celui du rejeu), et deux fois le même monde.
        def contenu(m):
            return (m["metadata"]["outremonde"]["passages"],
                    sorted(json.dumps([o["type"], o["rect"], o.get("props")], sort_keys=True) for o in m["objects"] if o["type"] != "solid"),
                    sorted(json.dumps(r, sort_keys=True) for r in m["metadata"]["outremonde"]["rooms"]))
        code, s = lancer(dC)
        note("H. régénéré ensuite : rien de tiré, mêmes passages, objets et salles",
             not code and not re.search(RECOIN, s) and not re.search(CAGE, s) and contenu(monde(dC)) == contenu(json.loads(tire)), s[-400:] if code else "")
        une = lire(os.path.join(dC, MONDE))
        code, s = lancer(dC)
        note("H. régénéré deux fois : le même monde, à l'octet", not code and lire(os.path.join(dC, MONDE)) == une)
        # La case d'un recoin ainsi livré est gardée, comme les six premières : une salle posée dedans est refusée
        # (par les formes, ou plus tôt par le monde quand aucune salle ne mène à cette case).
        refus = []
        for r in recoinsC:
            x, y = (int(v) for v in r[0][1:].split("_"))
            poser_grille(dC, AJOUT + [(x + 5, y)])
            code, s = lancer(dC)
            refus.append((r[0], code != 0, "is kept for the delivered recoin" in s))
        gardees = {"r%d_%d" % (a - 5, b) for r in apres["rooms"] for x, y, w, h in [r["rect"]]
                   for a in (int((x + 5 * CW * T) // (CW * T)), int((x + 5 * CW * T + w - 1) // (CW * T))) for b in (int(y // (CH * T)), int((y + h - 1) // (CH * T)))}
        note("H. la case d'un recoin livré est gardée : une salle posée dedans est refusée", all(r[1] for r in refus) and all(r[0] in gardees for r in refus),
             ", ".join("%s %s" % (c, "gardée" if g else "refusée" if k else "ACCEPTÉE") for c, k, g in refus))

print("\nRÉSULTAT : %d échec(s)%s" % (len(echecs), "" if not echecs else " — " + " ; ".join(echecs)))
sys.exit(1 if echecs else 0)
