#!/usr/bin/env python3
"""L'essai des passages des formes pour les salles ajoutées au monde (outremonde_formes.py : _draw_more).

    python3 tools/levelgen/outremonde_formes_essai.py

Il travaille sur des copies du générateur, dans un dossier temporaire : rien n'est écrit dans le dépôt, le monde livré
n'est jamais régénéré ici. Code de sortie 1 au moindre échec. Dans les copies seulement, outremonde.py passe l'âge des
salles à outremonde_formes.lay (`age=age`) ; le dépôt ne le fait pas tant que le propriétaire du monde ne l'a pas décidé.

1. le monde d'aujourd'hui, âges passés : le même, à l'octet (aucune salle ajoutée, rien de tiré) ;
2. trois salles de plus, avec les styles des Racines : les passages livrés ne bougent pas, les recoins nouveaux sont
   imprimés avec leur case, chacun a sa chambre creusée et ses éclats ; aucune « terre » tant qu'aucune salle ne donne
   la Foreuse ; une case d'EXCLUES n'est jamais prise ; PLAFOND est tenu ;
3. les mêmes salles avec les styles des Conduits et une salle qui donne la Foreuse : une « terre » au moins, son
   entrée est de la terre meuble de deux cases de haut, son passage est celui de la Foreuse ;
4. --freeze : les nouveaux passages rejoignent le fichier livré sans toucher aux anciens, et le monde régénéré ensuite
   (sans tirage) est le même.
"""
import atexit, json, os, re, shutil, subprocess, sys, tempfile

ICI = os.path.dirname(os.path.abspath(__file__))
WT = os.path.dirname(os.path.dirname(ICI))
SORTIE = tempfile.mkdtemp(prefix="outremonde_formes_essai_")
atexit.register(shutil.rmtree, SORTIE, ignore_errors=True)
T, CW, CH = 16, 72, 40
MONDE = "data/outremonde/outremonde.json"
# Des cases vides du monde livré, chacune avec une case vide à côté. (Pas la case (2, 0) : gelée puis régénérée, elle
# donne trois éclats de plus à sa voisine — sans rapport avec les formes, signalé au propriétaire du monde.)
AJOUT = [(10, 1), (1, 5), (3, 6)]
echecs = []


def lire(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


def ecrire(p, s):
    with open(p, "w", encoding="utf-8") as f:
        f.write(s)


def bac(nom):
    """Une copie du générateur dans son dossier, assets et le reste de data en liens ; l'âge des salles y est passé."""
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
    return d


def remplacer(d, fichier, avant, apres, fois=1):
    p = d + "/tools/levelgen/" + fichier
    s = lire(p)
    assert s.count(avant) == fois, (fichier, avant, s.count(avant))
    ecrire(p, s.replace(avant, apres))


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
    print("%-58s %s%s" % (nom, "oui" if ok else "NON", (" — " + detail) if detail else ""))
    if not ok:
        echecs.append(nom)


def dedans(o, r):
    cx, cy = o["rect"][0] + o["rect"][2] / 2, o["rect"][1] + o["rect"][3] / 2
    return r[0] <= cx < r[0] + r[2] and r[1] <= cy < r[1] + r[3]


def juger(nom, d, sortie, livres, styles, foreuse, plafond=6, exclues=(), aucun=False):
    """Les passages d'un monde agrandi : (nouveaux passages, cases prises)."""
    m = monde(d)
    passages = m["metadata"]["outremonde"]["passages"]
    note(nom + " : les %d passages livrés, les mêmes" % len(livres), passages[:len(livres)] == livres)
    nouveaux = passages[len(livres):]
    prises = re.findall(r"formes: recoin en (r-?\d+_-?\d+) \((\w+), (\w+)\) contre (\S+)", sortie)
    note(nom + " : chaque recoin nouveau imprimé avec sa case", len(prises) == len(nouveaux) and (aucun or nouveaux),
         ", ".join("%s %s" % (c, s) for c, s, _, _ in prises))
    note(nom + " : PLAFOND tenu, EXCLUES jamais prises", len(nouveaux) <= plafond and not any(c in exclues for c, _, _, _ in prises))
    note(nom + " : leurs styles sont ceux de la région", all(p["kind"] in styles for p in nouveaux), ", ".join(p["kind"] for p in nouveaux))
    terres = [p for p in nouveaux if p["kind"] == "terre"]
    note(nom + (" : une « terre » au moins" if foreuse else " : aucune « terre » sans la Foreuse"), bool(terres) == foreuse or (aucun and not terres))
    solides = [o["rect"] for o in m["objects"] if o["type"] == "solid" and o.get("props", {}).get("collision", True)]
    salles = {tuple(r["rect"]): r for r in m["metadata"]["outremonde"]["rooms"] if r["kind"] == "cachee" and "acces" in r}
    for p in nouveaux:
        x, y, w, h = p["rect"]
        # Derrière : la chambre a du vide (une case au moins sans roche), des éclats, et sa salle cachée dit qui y entre.
        eclats = [o for o in m["objects"] if o["type"] == "shard" and dedans(o, p["rect"])]
        salle = [r for r in salles.values() if r["rect"][0] < x + w and x < r["rect"][0] + r["rect"][2] and r["rect"][1] < y + h and y < r["rect"][1] + r["rect"][3]]
        ok = len(eclats) >= 3 and len(salle) == 1 and salle[0]["acces"] == p["forme"]
        # L'entrée : terre meuble de deux cases de haut pour la Foreuse, fissure ou tuyau d'une case pour Mini.
        portes = [o for o in m["objects"] if o["type"] in ("soft_earth", "crevice") and dedans(o, [x, y, w, h + T])]
        if p["kind"] == "terre":
            ok = ok and p["forme"] == "foreuse" and len(portes) == 1 and portes[0]["type"] == "soft_earth" and portes[0]["rect"][3] == 2 * T
        else:
            ok = ok and p["forme"] == "mini" and len(portes) == 1 and portes[0]["type"] == "crevice" and portes[0]["rect"][3] == T
        # Devant la bouche : le sol de la salle (un solide sous ses pieds), rien de solide où Nova se tient.
        mx, my = p["mouth"]
        debout = [mx - 6, my - 28, 12, 28]
        ok = ok and any(s[1] == my and s[0] <= mx < s[0] + s[2] for s in solides)
        ok = ok and not any(s[0] < debout[0] + debout[2] and debout[0] < s[0] + s[2] and s[1] < debout[1] + debout[3] and debout[1] < s[1] + s[3] for s in solides)
        note(nom + " : recoin %s en %s, chambre, éclats (%d), entrée, bouche" % (p["kind"], [x // T, y // T], len(eclats)), ok)
    return nouveaux, prises


# 1. Aujourd'hui : aucune salle ajoutée, rien de tiré.
d0 = bac("aujourdhui")
code, s = lancer(d0)
note("monde d'aujourd'hui, âges passés : celui du dépôt", not code and lire(os.path.join(d0, MONDE)) == lire(os.path.join(WT, MONDE)), s[-300:] if code else "")
LIVRES = monde(d0)["metadata"]["outremonde"]["passages"] if not code else []
note("aucun recoin tiré", "recoin en" not in s)

# 2. Trois salles de plus, styles des Racines.
d1 = bac("racines")
poser_grille(d1, AJOUT)
code, s1 = lancer(d1)
if code:
    note("trois salles de plus", False, s1[-400:])
else:
    nouveaux1, prises1 = juger("Racines", d1, s1, LIVRES, ("fissure", "tuyau", "fil"), False)
    # Une case exclue, et un plafond de un : la case n'est plus prise, un seul recoin.
    if prises1:
        d1b = bac("racines_exclue")
        poser_grille(d1b, AJOUT)
        remplacer(d1b, "outremonde_formes.py", "EXCLUES = set()", "EXCLUES = {%r}" % prises1[0][0])
        remplacer(d1b, "outremonde_formes.py", 'PLAFOND = {"conduits": 6}', 'PLAFOND = {"conduits": 6, "racines": 1}')
        code, s = lancer(d1b)
        if code:
            note("case exclue", False, s[-400:])
        else:
            juger("Exclue", d1b, s, LIVRES, ("fissure", "tuyau", "fil"), False, plafond=1, exclues=(prises1[0][0],), aucun=True)

# 3. Les mêmes, styles des Conduits, une salle donne la Foreuse.
d2 = bac("conduits")
poser_grille(d2, AJOUT)
remplacer(d2, "outremonde_formes.py", 'STYLES = {"racines": ("fissure", "tuyau", "fil"), ', 'STYLES = {"racines": ("terre", "tuyau", "fissure", "tuyau", "fil", "terre"), "avant": ("fissure", "tuyau", "fil"), ')
remplacer(d2, "outremonde_formes.py", 'm["forme"] = "mini"  # what its guardian gives', 'm["forme"] = "foreuse"  # (essai)', fois=2)
code, s2 = lancer(d2)
nouveaux2 = []
if code:
    note("styles des Conduits", False, s2[-400:])
else:
    nouveaux2, _ = juger("Conduits", d2, s2, LIVRES, ("tuyau", "fissure", "terre", "fil"), True)
    # Sans salle qui donne la Foreuse, les mêmes styles : la « terre » est sautée.
    d2b = bac("conduits_sans_foreuse")
    poser_grille(d2b, AJOUT)
    remplacer(d2b, "outremonde_formes.py", 'STYLES = {"racines": ("fissure", "tuyau", "fil"), ', 'STYLES = {"racines": ("terre", "tuyau", "fissure", "tuyau", "fil", "terre"), "avant": ("fissure", "tuyau", "fil"), ')
    code, s = lancer(d2b)
    if code:
        note("styles des Conduits sans la Foreuse", False, s[-400:])
    else:
        juger("Sans Foreuse", d2b, s, LIVRES, ("tuyau", "fissure", "fil"), False)

# 4. --freeze : ajoutés au fichier livré, puis rejoués sans tirage.
if nouveaux2:
    entree = re.search(r"for LIVRES in .*?:\n(1: .*?\]\},)\n", s2, re.S)
    if entree:  # les coffres et les clés de cette livraison, comme le veut outremonde.py avant --freeze
        remplacer(d2, "outremonde_om_objets.py", "\n    },\n}\nETAL", "\n    },\n    " + entree.group(1) + "\n}\nETAL")
    poser_grille(d2, AJOUT, livree=True)
    tire = lire(os.path.join(d2, MONDE))
    fichier = d2 + "/tools/levelgen/outremonde_formes_livres.txt"
    avant = json.loads(lire(fichier))
    code, s = lancer(d2, "--freeze")
    note("--freeze accepté, même monde que tiré", not code and lire(os.path.join(d2, MONDE)) == tire, s[-400:] if code else "")
    if not code:
        apres = json.loads(lire(fichier))
        note("fichier livré : les anciens intacts, les nouveaux à la suite, livraisons = 2",
             apres.get("livraisons") == 2 and all(apres[k][:len(avant[k])] == avant[k] for k in ("carves", "objects", "rooms", "passages"))
             and len(apres["passages"]) == len(avant["passages"]) + len(nouveaux2))
        # Rejoués ensuite sans tirage : les mêmes passages, les mêmes objets aux mêmes places (les morceaux de roche
        # découpés ne sont pas comptés : leur ordre dans le fichier est celui du rejeu), et deux fois le même monde.
        def contenu(m):
            return (m["metadata"]["outremonde"]["passages"],
                    sorted(json.dumps([o["type"], o["rect"], o.get("props")], sort_keys=True) for o in m["objects"] if o["type"] != "solid"),
                    sorted(json.dumps(r, sort_keys=True) for r in m["metadata"]["outremonde"]["rooms"]))
        code, s = lancer(d2)
        note("régénéré ensuite : rien de tiré, mêmes passages, objets et salles", not code and "recoin en" not in s and contenu(monde(d2)) == contenu(json.loads(tire)),
             s[-400:] if code else "")
        une = lire(os.path.join(d2, MONDE))
        code, s = lancer(d2)
        note("régénéré deux fois : le même monde, à l'octet", not code and lire(os.path.join(d2, MONDE)) == une)

print("\nRÉSULTAT : %d échec(s)%s" % (len(echecs), "" if not echecs else " — " + " ; ".join(echecs)))
sys.exit(1 if echecs else 0)
