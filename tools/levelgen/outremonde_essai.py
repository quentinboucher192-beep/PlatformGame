#!/usr/bin/env python3
"""L'essai « agrandir le monde » : ce qui est livré ne bouge pas quand on ajoute des salles.

    python3 tools/levelgen/outremonde_essai.py [autre copie de travail]

Il travaille sur des copies du générateur, dans un dossier temporaire : rien n'est écrit dans le dépôt. À lancer avant
chaque agrandissement du monde (20 à 40 s). Code de sortie 1 au moindre échec.

Partout, « rien de livré ne bouge » : les mêmes noms, balises, cœurs, tablettes, coffres et clés, les passages et les cages des
formes, et juste autant d'éclats rendus au sol d'une salle redessinée qu'elle en a perdu.

0. le monde livré se refait à l'octet près ;
1. chacune des 27 cases voisines du monde, seule, comme livraison suivante (les six des recoins doivent être refusées, pour
   cette raison) ;
2. toutes les cases possibles d'un coup et trois groupes (haut de 2, large de 2, carré de 4), puis --freeze (refusé sans LIVRES,
   accepté avec), le même monde refait une fois figé, puis chaque case voisine de ce second monde comme troisième livraison ;
3. la chaîne des clés pour 1 à 80 salles nouvelles ; 4. l'arrêt net quand une place livrée n'existe plus, et une clé livrée à
   cheval sur les deux sols d'une salle large, acceptée ;
5. les types de salles (outremonde_salles.py) : ce qu'un type a bâti ne bouge plus quand une livraison suivante ajoute des
   salles et des types ; un type qui renonce ne laisse aucune trace ; une salle mal écrite arrête tout, rien d'écrit ; le
   registre et le tirage prennent un type d'une à cinq variantes, la plus simple d'abord ;
6. les groupes de cases : une seule salle, sans mur intérieur, des portes à tous les étages ; un groupe mal formé est refusé ;
   la grille étendue au nord ne déplace pas la porte entre deux groupes livrés.
"""
import atexit, collections, json, os, re, shutil, subprocess, sys, tempfile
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


def bac(nom, source=None):
    """Une copie du générateur dans son dossier, assets et le reste de data en liens."""
    source = source or BASE
    d = os.path.join(SORTIE, nom)
    os.makedirs(d + "/tools/levelgen"), os.makedirs(d + "/data/outremonde")
    for f in os.listdir(source + "/tools/levelgen"):
        if f.endswith((".py", ".txt")):
            shutil.copy(source + "/tools/levelgen/" + f, d + "/tools/levelgen/")
    for f in ("assets", "docs"):
        os.symlink(WT + "/" + f, d + "/" + f)
    for f in os.listdir(WT + "/data"):
        if f != "outremonde":
            os.symlink(WT + "/data/" + f, d + "/data/" + f)
    shutil.copy(WT + "/data/outremonde/objets.json", d + "/data/outremonde/")
    return d


def lancer(d, *options, force=None):
    """`force` : les seuls types du tirage (OM_FORCE du générateur), pour un cas qui ne doit pas dépendre des vrais types inscrits."""
    env = {**os.environ, "OM_FORCE": force} if force else {k: v for k, v in os.environ.items() if k != "OM_FORCE"}
    r = subprocess.run([sys.executable, d + "/tools/levelgen/outremonde.py", *options], capture_output=True, text=True, env=env)
    return r.returncode, r.stdout + r.stderr


def monde(d):
    return json.loads(lire(d + "/data/outremonde/outremonde.json"))


def gele(d):
    return dict(l.split() for l in lire(d + "/tools/levelgen/outremonde_kept.txt").splitlines() if l.strip())


BASE = WT  # d'où partent les copies : le dépôt, puis (dès la deuxième livraison) le monde de la première, pour les essais à cases fixes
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
    k = {**cases(g), **(ajout if isinstance(ajout, dict) else dict.fromkeys(ajout, "R"))}
    xs, ys = [x for x, _ in k], [y for _, y in k]
    x0, y0 = min(0, min(xs)), min(0, min(ys))
    return ["".join(k.get((x, y), ".") for x in range(x0, max(max(xs) + 1, len(g[0])))) for y in range(y0, max(max(ys) + 1, len(g)))]


def reservees():
    """Les cases gardées aux recoins des formes livrées (outremonde_formes.lay) : aucune salle n'y va, jamais."""
    return {"r%d_%d" % (a, b) for r in json.loads(lire(WT + "/tools/levelgen/outremonde_formes_livres.txt"))["rooms"] for x, y, w, h in [r["rect"]]
            for a in (int(x // (CW * T)), int((x + w - 1) // (CW * T))) for b in (int(y // (CH * T)), int((y + h - 1) // (CH * T)))}


def poser_grille(d, g, livree=False):
    p = d + "/tools/levelgen/outremonde.py"
    s = lire(p)
    txt = "[\n" + "".join('    "%s",\n' % l for l in g) + "]"
    s = re.sub(r"^GRID = \[.*?^\]", lambda _: "GRID = " + txt, s, count=1, flags=re.S | re.M)
    if livree:
        s = re.sub(r"^(DELIVERED = \[\[.*?^\])\]", lambda m: m.group(1) + ", " + txt + "]", s, count=1, flags=re.S | re.M)
    ecrire(p, s)


def om(m):
    """Coffres, clés, étals, terrain et panneaux des étals, comptés depuis le Seuil : nom -> tout le reste.

    Un coffre ou une clé par son id ; un étal par sa boutique ; le terrain par son type ; un panneau par son texte."""
    sx, sy = next(r["rect"][:2] for r in m["metadata"]["outremonde"]["rooms"] if r["id"] == "seuil")
    out = {}
    for o in m["objects"]:
        props = o.get("props") or {}
        texte = props.get("text", "") if o["type"] == "sign" else ""
        if not (o["type"].startswith("om_") or "Épicerie" in texte or "Brocante" in texte):
            continue
        if o["type"] in ("om_coffre", "om_objet"):
            cle = o["id"]
        elif o["type"] == "om_marchand":
            cle = "om_marchand:" + props.get("boutique", "")
        elif o["type"] == "sign":
            cle = "sign:" + texte[:24]
        else:
            cle = o["type"]
        assert cle not in out, cle
        x, y, w, h = o["rect"]
        out[cle] = (o["type"], x - sx, y - sy, w, h, json.dumps(props, sort_keys=True))
    return out


def typees(m):
    """Ce que les types ont bâti, compté depuis le Seuil, les numéros des objets remplacés par leur place : salle -> compte de
    chaque morceau. Sans les murs ni les caméras, posés avec tout le monde."""
    salles = m["metadata"]["outremonde"]["rooms"]
    sx, sy = next(r["rect"][:2] for r in salles if r["id"] == "seuil")
    place = {o["id"]: "%s@%s" % (o["type"], [round(v - s, 6) for v, s in zip(o["rect"], (sx, sy, 0, 0))]) for o in m["objects"]}

    def lisible(v):
        if isinstance(v, dict):
            return {place.get(k, k): lisible(w) for k, w in v.items()}
        if isinstance(v, list):
            return [lisible(w) for w in v]
        return re.sub(r"[^,; ]+", lambda i: place.get(i[0], i[0]), v) if isinstance(v, str) else v
    out = {}
    for r in salles:
        if "type" in r:
            x, y, w, h = r["rect"]
            dedans = {o["id"] for o in m["objects"] if o["type"] != "camera_zone" and x + 2 * T <= o["rect"][0] + o["rect"][2] / 2 < x + w
                      and (y + 2 * T <= o["rect"][1] + o["rect"][3] / 2 < y + h)}
            c = collections.Counter({"fiche " + json.dumps(lisible({**r, "rect": [x - sx, y - sy, w, h]}), sort_keys=True): 1})
            c.update(place[o["id"]] + json.dumps(lisible({k: v for k, v in o.items() if k not in ("id", "rect")}), sort_keys=True)
                     for o in m["objects"] if o["id"] in dedans)
            c.update(json.dumps(lisible({k: v for k, v in e.items() if k != "id"}), sort_keys=True) for e in m["events"] if e["source"] in dedans)
            out[r["id"]] = c
    return out


def bougees(avant, m):
    """Les salles typées qui ont changé. Un passage ajouté n'y met que les branches de son escalier."""
    apres = typees(m)
    return [r for r, c in avant.items() if r not in apres or c - apres[r] or any(not k.startswith("oneway@") for k in apres[r] - c)]


def touche(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def eclats(m):
    """Par salle : (ses éclats, ceux que le générateur a rendus au sol), les cages des formes à part : elles sont posées après."""
    o = m["metadata"]["outremonde"]
    cages = [p["rect"] for p in o["passages"] if p["kind"] == "cage"]
    centres = [(x + w / 2, y + h / 2) for e in m["objects"] if e["type"] == "shard" and not any(touche(e["rect"], c) for c in cages) for x, y, w, h in [e["rect"]]]
    ici = {r["id"]: [b for a, b in centres if x <= a < x + w and y <= b < y + h] for r in o["rooms"] if "acces" not in r for x, y, w, h in [r["rect"]]}
    return {r["id"]: (len(ici[r["id"]]), sum(b == r["rect"][1] + r["rect"][3] - 1.5 * T for b in ici[r["id"]])) for r in o["rooms"] if r["id"] in ici}


def mal_rendus(ref, m):
    """Les salles livrées sans type à qui le générateur ne rend pas juste les éclats perdus en les redessinant."""
    apres = eclats(m)
    return [r for r, (n, _) in ref.items() if apres[r][0] < n or apres[r][1] and apres[r][0] != n]


def passages_des_formes(m):
    """Chaque passage des formes : ce qui touche sa cage, le sol dessous, ce qui bouche la place où Nova se tient."""
    o, out = m["metadata"]["outremonde"], {}
    sx, sy = next(r["rect"][:2] for r in o["rooms"] if r["id"] == "seuil")
    durs = [e for e in m["objects"] if e["type"] not in ("decor", "light", "emitter", "camera_zone", "secret_area") and e.get("props", {}).get("collision", True)]
    for p in o["passages"]:
        (x, y, w, h), (a, b) = p["rect"], p["mouth"]
        boite = [x - T, y - T, w + 2 * T, h + T] if p["kind"] == "cage" else [a, b - 1, 1, 1]
        sols = [e["rect"] for e in durs if e["type"] == "solid" and touche(e["rect"], [boite[0], b, boite[2], 1])]
        out[a - sx, b - sy] = (sorted(e["type"] for e in durs if touche(e["rect"], boite)),
                               sum(min(q[0] + q[2], boite[0] + boite[2]) - max(q[0], boite[0]) for q in sols),
                               [e["id"] for e in durs if e["type"] in ("solid", "spikes") and touche(e["rect"], [a - 8, b - 2 * T, 16, 2 * T])])
    return out


def vivants(m):
    """Les créatures et les éclats du monde, comptés depuis le Seuil : ce qu'une salle livrée garde à l'identique."""
    sx, sy = next(r["rect"][:2] for r in m["metadata"]["outremonde"]["rooms"] if r["id"] == "seuil")
    return collections.Counter((o["type"], o.get("props", {}).get("enemy", ""), round(o["rect"][0] - sx, 3), round(o["rect"][1] - sy, 3))
                               for o in m["objects"] if o["type"] in ("enemy", "shard"))


def juger(d, ref_om, ref_noms, ref_types={}, ref=None):
    """Ce qui a changé de ce qui était livré (`ref` : ce monde-là) : (perdus, changés, nouveaux, ennemis nés sur un objet ou dans la
    roche, balises sans sol)."""
    m = monde(d)
    noms = {o["id"]: o["type"] for o in m["objects"]}
    perdus = [i for i, t in ref_noms.items() if noms.get(i) != t]
    maintenant = om(m)
    changes = [i for i, v in ref_om.items() if maintenant.get(i) != v] + bougees(ref_types, m)
    if ref:
        formes = passages_des_formes(m)
        changes += ["éclats de " + r for r in mal_rendus(eclats(ref), m)] + ["passage %s" % (p,) for p, v in passages_des_formes(ref).items() if formes.get(p) != v]
        # Une salle livrée ne change que par son passage : aucune créature, aucun éclat ne disparaît ni ne bouge.
        changes += ["%s %s parti de (%d, %d)" % (t, k, x, y) for (t, k, x, y), n in (vivants(ref) - vivants(m)).items()]
    nouveaux = {i: v for i, v in maintenant.items() if i not in ref_om}
    objets = [o for o in m["objects"] if o["type"].startswith("om_")]
    sols = [o["rect"] for o in m["objects"] if o["type"] == "solid" and o["props"].get("collision", True)]
    dessus = [(e["id"], o["id"]) for e in m["objects"] if e["type"] == "enemy" for o in objets if touche(e["rect"], o["rect"])] + \
             [(e["id"], "roche") for e in m["objects"] if e["type"] == "enemy" and any(touche(e["rect"], s) for s in sols)]
    en_l_air = [o["id"] for o in m["objects"] if o["type"] in ("checkpoint", "om_coffre", "om_objet", "om_marchand")
                and not any(s[1] == -(-(o["rect"][1] + o["rect"][3]) // T) * T and s[0] < o["rect"][0] + o["rect"][2] and o["rect"][0] < s[0] + s[2] for s in sols)]
    return perdus, changes, nouveaux, dessus, en_l_air


def essai_case(prefixe, source, g, c, *refs):
    r = nom(g, c)
    d = bac(prefixe + r, source)
    poser_grille(d, avec(g, [c]))
    code, sortie = lancer(d)
    if code:
        return r, c, None, sortie.strip().replace("\n", " ")
    return r, c, juger(d, *refs), sortie


def serie(titre, prefixe, source, g, *refs):
    print("\n== " + titre)
    vs = voisines(g)
    ok, impossibles = [], []
    with ThreadPoolExecutor(os.cpu_count()) as ex:
        for r, c, v, texte in ex.map(lambda c: essai_case(prefixe, source, g, c, *refs), vs):
            if v is None:
                impossibles.append(r)
                # Une case gardée à un recoin est refusée pour cela, ou déjà faute de place pour un passage chez ses voisines.
                attendu = "is kept for the delivered recoin" in texte or "no way into" in texte
                print("%-7s IMPOSSIBLE : %s" % (r, texte))
                if not attendu:
                    echecs.append(prefixe + r)
                continue
            ok.append(c)
            perdus, changes, nouveaux, dessus, en_l_air = v
            print("%-7s perdus %d, changés %d, nouveaux %d, ennemis dessus %d%s" % (
                r, len(perdus), len(changes), len(nouveaux), len(dessus), ", SANS SOL : %s" % en_l_air if en_l_air else ""))
            if perdus or changes or dessus or en_l_air or r in RESERVEES:
                echecs.append(prefixe + r)
    print("%d cases : %d possibles, %d impossibles (%s)" % (len(vs), len(ok), len(impossibles), ", ".join(impossibles)))
    return ok


RESERVEES = reservees()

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
assert len(ref_om) >= 25  # 14 coffres, 9 clés, l'étal, son panneau : la première livraison
N = len(eval(re.search(r"^DELIVERED = (\[\[.*?^\]\])", SRC, re.S | re.M).group(1)))  # le numéro de la livraison à venir
possibles = serie("Une salle de plus (livraison %d)" % N, "1_", WT, g0, ref_om, ref_noms, typees(monde(d0)), monde(d0))

if N > 1:
    # Le monde a déjà grandi : toutes les cases possibles d'un coup autour de lui, livrées, figées, refaites. Puis les essais
    # à cases fixes (2 à 6) se jouent sur le monde de la première livraison, refait par le générateur d'aujourd'hui : ils
    # éprouvent le générateur, et leurs cases sont libres là.
    print("\n== %d salles d'un coup autour du monde d'aujourd'hui (livraison %d), livrées" % (len(possibles), N))
    dn = bac("tout_autour")
    poser_grille(dn, avec(g0, possibles), livree=True)
    code, s = lancer(dn)
    assert not code, s
    perdus, changes, nouveaux, dessus, en_l_air = juger(dn, ref_om, ref_noms, typees(monde(d0)), monde(d0))
    print("perdus %d, changés %d, nouveaux %d, ennemis dessus %d, sans sol %s" % (len(perdus), len(changes), len(nouveaux), len(dessus), en_l_air))
    if perdus or changes or dessus or en_l_air:
        echecs.append("tout autour")
    entree = re.search(r"for LIVRES in .*?:\n(%d: .*?\]\},)\n" % N, s, re.S)
    if entree:
        p = dn + "/tools/levelgen/outremonde_om_objets.py"
        t = lire(p)
        t2 = t.replace("\n}\nETAL", "\n    " + entree.group(1) + "\n}\nETAL")
        assert t2 != t
        ecrire(p, t2)
    avant = lire(dn + "/data/outremonde/outremonde.json")
    codes = [lancer(dn, "--freeze")[0], lancer(dn)[0]]
    print("--freeze, puis régénéré : même monde :", codes == [0, 0] and lire(dn + "/data/outremonde/outremonde.json") == avant)
    if codes != [0, 0] or lire(dn + "/data/outremonde/outremonde.json") != avant:
        echecs.append("tout autour, figé")

    BASE = os.path.join(SORTIE, "premiere_livraison")
    bac("premiere_livraison", WT)
    premiere = eval(re.search(r"^DELIVERED = \[(\[.*?^\])", SRC, re.S | re.M).group(1))
    txt = "[\n" + "".join('    "%s",\n' % l for l in premiere) + "]"
    SRC = re.sub(r"^DELIVERED = \[\[.*?^\]\]", lambda _: "DELIVERED = [" + txt + "]", SRC, count=1, flags=re.S | re.M)
    SRC = re.sub(r"^GRID = \[.*?^\]", lambda _: "GRID = " + txt, SRC, count=1, flags=re.S | re.M)
    ecrire(BASE + "/tools/levelgen/outremonde.py", SRC)
    p = BASE + "/tools/levelgen/outremonde_om_objets.py"
    ecrire(p, re.sub(r"\n    [1-9]\d*: \{.*?(?=\n\}\nETAL)", "", lire(p), count=1, flags=re.S))
    assert not re.search(r"^    [1-9]\d*: \{", lire(p), re.M), "LIVRES garde une livraison d'après la première"
    code, s = lancer(BASE, "--accept-lost", "--freeze")
    assert not code, s
    g0, d0 = grille(SRC), BASE
    # Ce monde refait est bien celui de la première livraison : ses salles et ses noms, d'après le témoin de la version livrée.
    temoins = sorted(f for f in os.listdir(WT + "/tests/data") if f.startswith("outremonde_temoin_"))
    alors = json.loads(lire(WT + "/tests/data/" + temoins[0]))["monde"]
    m0 = monde(d0)
    memes = sorted(alors["salles"]) == sorted(r["id"] for r in m0["metadata"]["outremonde"]["rooms"]) and \
        {i: v["type"] for i, v in alors["noms"].items()} == gele(d0)
    print("\n== Les essais à cases fixes, sur le monde de la première livraison : %d salles, %d noms, ceux du témoin %s : %s" % (
        len(alors["salles"]), len(gele(d0)), temoins[0], memes))
    if not memes:
        echecs.append("monde de la première livraison")
    ref_om, ref_noms = om(monde(d0)), gele(d0)
    possibles = serie("Une salle de plus autour du monde de la première livraison", "0_", BASE, g0, ref_om, ref_noms, {}, monde(d0))

# 2. Toutes d'un coup, livrées, puis une troisième livraison. Trois groupes en sont, avec deux types qui en demandent.
# Le haut touche le monde livré à ses deux étages, à l'est ; le large et le carré par une porte et par le bas, le carré au-dessus de la
# première ligne. Hors des cases réservées.
GROUPES = {(12, 3): "a", (12, 4): "a", (10, 1): "b", (11, 1): "b", (1, -1): "c", (2, -1): "c", (1, 0): "c", (2, 0): "c"}


def type_d_essai(d, nom, depuis, corps, forme=None, comme="mur_qui_ment", premiere=1):
    """Un type pour l'essai seul, sous un nom que personne n'écrira (« essai_… ») : il emprunte la fiche du type `comme` et
    se déclare prévu partout, dans le bac seulement ; `premiere` : sa variante la plus simple (règle 9)."""
    assert nom.startswith("essai_"), nom
    p = d + "/tools/levelgen/outremonde_salles.py"
    ecrire(p, lire(p) + "\n\nFICHES[%r] = dict(FICHES[%r], id=%r)\nPREMIERE[%r] = %d\nfor _p in PREVUS.values():\n    _p.add(%r)\n\n\n"
           "@type_de_salle(depuis=%r, tension=1, forme=%r)\ndef %s(K, R, v):\n    %s\n"
           % (nom, comme, nom, nom, premiere, nom, depuis, forme, nom, corps.replace("\n", "\n    ")))


ECLAT = "K.L.shard(R.X0 + 30.5, R.F - 10.5)\nK.fiche(R, recompense='eclats')\n"
PASSAGES = "for p in K.passages(R):\n    K.preuve(R, 'depuis ' + p, p, (30, 20))\n"
print("\n== %d salles et 3 groupes d'un coup (livraison 1), livrés, puis une salle de plus (livraison 2)" % len(set(possibles) - set(GROUPES)))
d1 = bac("livraison1")
type_d_essai(d1, "essai_puits", (0, 1), "assert R.cases[1] >= 2\n" + ECLAT + PASSAGES, "haute", comme="grand_puits", premiere=2)
type_d_essai(d1, "essai_voyage", (1,), "assert R.cases[0] >= 2\nK.L.shard(R.x1 - 30.5, R.F - 10.5)\nK.fiche(R, recompense='eclats')\n" + PASSAGES, "large", comme="voyage_suspendu")
g1 = avec(g0, {**dict.fromkeys(possibles, "R"), **GROUPES})
poser_grille(d1, g1, livree=True)
code, s = lancer(d1, "--freeze")
print("--freeze sans LIVRES :", "refusé" if code and "LIVRES" in s else "ACCEPTÉ")
if not code:
    echecs.append("freeze sans LIVRES")
code, s = lancer(d1)
assert not code, s
perdus, changes, nouveaux, dessus, en_l_air = juger(d1, ref_om, ref_noms, {}, monde(d0))
rendus = {r: v for r, v in eclats(monde(d1)).items() if v[1] and r in eclats(monde(d0))}
print("éclats rendus au sol des salles redessinées (salle : ses éclats, dont rendus) :", ", ".join("%s %d, %d" % (r, *v) for r, v in sorted(rendus.items())) or "aucun")
print("perdus %d, changés %d, nouveaux %d, ennemis dessus %d, sans sol %s" % (len(perdus), len(changes), len(nouveaux), len(dessus), en_l_air))
for i, v in sorted(nouveaux.items()):
    print("   ", i, v[5])
if perdus or changes or dessus or not nouveaux or rendus:  # plus aucune salle livrée n'est redessinée : aucun éclat à rendre
    echecs.append("livraison1")
entree = re.search(r"for LIVRES in .*?:\n(1: .*?\]\},)\n", s, re.S).group(1)
p = d1 + "/tools/levelgen/outremonde_om_objets.py"
t = lire(p)
t2 = t.replace("\n}\nETAL", "\n    " + entree + "\n}\nETAL")
assert t2 != t
avant = lire(d1 + "/data/outremonde/outremonde.json")
ecrire(p, t2)
code, s = lancer(d1, "--freeze")
print("--freeze avec LIVRES :", "accepté" if not code else s, "; même monde que tiré :", lire(d1 + "/data/outremonde/outremonde.json") == avant)
if code or lire(d1 + "/data/outremonde/outremonde.json") != avant:
    echecs.append("freeze avec LIVRES")
code, s = lancer(d1)  # ses salles redessinées, leurs noms livrés : aucun éclat de plus, rien de déplacé
print("régénéré après --freeze : même monde :", not code and lire(d1 + "/data/outremonde/outremonde.json") == avant)
if code or lire(d1 + "/data/outremonde/outremonde.json") != avant:
    echecs.append("régénéré après --freeze")
    ecrire(d1 + "/data/outremonde/outremonde.json", avant)
serie("Troisième livraison : une salle autour du monde agrandi", "2_", d1, g1, om(monde(d1)), gele(d1), typees(monde(d1)), monde(d1))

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

# Le sol d'une salle large est fait d'un solide par case du dessous : une clé livrée à cheval sur deux (colonne 70) a bien un sol.
# Aucun type ici : à côté, r-1_-1 reçoit un ancien modèle, des racines au-dessus de la place d'une créature volante.
d = bac("cle_a_cheval")
p = d + "/tools/levelgen/outremonde_salles.py"
ecrire(p, lire(p) + "\n\nTYPES.clear()\n")
p = d + "/tools/levelgen/outremonde_om_objets.py"
t = lire(p)
t2 = t.replace("\n    },\n}\nETAL", '\n    },\n    1: {"coffres": [], "cles": [("r5_1", 70, "clebronze")]},\n}\nETAL')
assert t2 != t
ecrire(p, t2)
poser_grille(d, avec(g0, {(4, -1): "R", (10, 1): "b", (11, 1): "b"}), livree=True)
code, s = lancer(d)
if code:
    print("clé à cheval sur deux sols : REFUSÉE : " + s.strip().replace("\n", " "))
    echecs.append("clé à cheval")
else:
    m = monde(d)
    perdus, changes, nouveaux, dessus, _ = juger(d, ref_om, ref_noms, {}, monde(d0))
    (x, y, w, h), = [o["rect"] for o in m["objects"] if o["id"] in nouveaux]
    portent = [o["rect"] for o in m["objects"] if o["type"] == "solid" and touche(o["rect"], [x, y + h, w, T]) and o["rect"][1] > y]
    print("clé à cheval sur deux sols (colonne 70 d'une salle large) : acceptée, %d solides dessous ; perdus %d, changés %d, ennemis dessus ou dans la roche %s" % (
        len(portent), len(perdus), len(changes), dessus))
    if len(portent) != 2 or perdus or changes or dessus:
        echecs.append("clé à cheval")

# 5. Les types de salles.
print("\n== Les types de salles")
ref_types = typees(monde(d1))
print("livraison 1 :", ", ".join("%s %s" % (r["id"], r["type"]) for r in monde(d1)["metadata"]["outremonde"]["rooms"] if "type" in r))
if not ref_types:
    echecs.append("aucune salle typée")
d = bac_types2 = bac("types_livraison2", d1)
p = d + "/tools/levelgen/outremonde_salles.py"
t = lire(p)
t2 = t.replace("@type_de_salle(depuis=(1,), tension=2)\ndef porte_qui", "@type_de_salle(depuis=(1, 2, 2, 2, 2), tension=2)\ndef porte_qui")
assert t2 != t
ecrire(p, t2)  # ses cinq variantes et un type de plus, pour la livraison 2
# Son cœur caché est montré par la fin de la salle : la fin le nomme, et il change de nom comme tout ce qui est gardé.
type_d_essai(d, "essai_coeur_cache", (2,), "c, t = K.L.heart(R.X0 + 30.5, R.F - 10.5), K.L.trigger(R.X0 + 20, R.F - 3, R.X0 + 23, R.F)\nK.objet(c)['props']['hidden'] = True\n"
             "K.L.event(t, 'enter', [{'type': 'spawn', 'target': c}])\nK.reussie(R, t, 'enter', changer={c: {'hidden': False}})\nK.fiche(R, recompense='coeur')", comme="butin_piege")
autour = [c for c in voisines(g1) if nom(g1, c) not in RESERVEES]
while True:
    poser_grille(d, avec(g1, autour))
    # Le type d'essai à coup sûr : sans OM_FORCE, les vrais types inscrits prennent toutes ses places (2.200).
    code, s = lancer(d, "--preuves", d + "/preuves.json", force="essai_coeur_cache;porte_qui_se_referme")
    seules = re.search(r"no way into ([^:]*):", s)
    if not code or not seules:
        break
    autour = [c for c in autour if nom(g1, c) not in seules[1].split(", ")]
assert not code, s
m = monde(d)
nouvelles = {r["id"]: r for r in m["metadata"]["outremonde"]["rooms"] if "type" in r and r["id"] not in ref_types}
gelees = [r["id"] for r in m["metadata"]["outremonde"]["rooms"] if r["id"] not in nouvelles and "type" in r]
perdus, changes, _, dessus, _ = juger(d, om(monde(d1)), gele(d1), ref_types, monde(d1))
neuves = [r for r, f in nouvelles.items() if (f["type"], f["variante"]) in (("essai_coeur_cache", 1), *(("porte_qui_se_referme", v) for v in (2, 3, 4, 5)))]
print("%d salles de plus (livraison 2), avec un type et quatre variantes de plus : %d typées, dont %d de ces nouveautés (%s) ; livraison 1 : %d salles typées, changées %s, perdus %d" % (
    len(autour), len(nouvelles), len(neuves), ", ".join("%s %d" % (nouvelles[r]["type"], nouvelles[r]["variante"]) for r in neuves), len(gelees), changes, len(perdus)))
if perdus or changes or dessus or sorted(gelees) != sorted(ref_types) or "essai_coeur_cache" not in {nouvelles[r]["type"] for r in neuves}:
    # Le type nouveau doit sortir ; les variantes 2 à 5 de la porte sont dites, pas exigées : leur tirage dépend des vrais
    # types inscrits et des salles gardées ordinaires pour les coffres (outremonde.reserver).
    echecs.append("types, livraison 2")
connus = {o["id"] for o in m["objects"]}
fins = [i for r in nouvelles.values() if "reussie" in r for i in [r["reussie"]["source"], *r["reussie"]["objets"]]]
print("fins de salle : %d noms cités, dont un cœur gardé %s, inconnus : %s" % (len(fins), any(i.startswith("coeur_") for i in fins), sorted(set(fins) - connus)))
if set(fins) - connus or not any(i.startswith("coeur_") for i in fins):
    echecs.append("fins de salle")
preuves = json.loads(lire(d + "/preuves.json"))["salles"]
cites = [i for f in preuves.values() for q in f["preuves"] for i in q["etapes"] + [r["id"] for r in q["remplace"]]] + \
        [i for f in preuves.values() for q in f["sans"] for i in q["retirer"] + q["hors_atteinte"]]
print("--preuves : %d salles, %d noms cités, inconnus : %s" % (len(preuves), len(cites), sorted(set(cites) - connus)))
if set(cites) - connus or not cites or sorted(preuves) != sorted([*nouvelles, *ref_types]):
    echecs.append("preuves")

# Un catalogue assez riche pour tout typer : la livraison garde quand même des salles ordinaires, ses coffres et ses clés.
d = bac("tout_type")
for i in range(12):
    type_d_essai(d, "essai_partout%d" % i, (1,), "K.L.shard(R.X0 + %d.5, R.F - 10.5)\nK.fiche(R, recompense=%r)" % (24 + i, "eclats"),
                 comme=("mur_qui_ment", "butin_piege", "porte_qui_se_referme", "salle_piege")[i % 4])
poser_grille(d, g1, livree=True)
code, s = lancer(d)
gardees = re.search(r"release 1: (\d+) rooms kept plain for its chests and keys: (.*)", s)
ordinaires = {r["id"] for r in monde(d)["metadata"]["outremonde"]["rooms"] if r["kind"] == "salle" and "type" not in r} if not code else set()
tire = re.search(r"for LIVRES in .*?:\n1: (.*?\]\},)\n", s, re.S)
fautes = re.search(r"; (\d+) salles ordinaires faute", s)
print("douze types de plus : %s salles gardées ordinaires (%s), toutes ordinaires : %s ; %s autres faute de type ; coffres et clés tirés : %s" % (
    gardees[1] if gardees else "AUCUNE", gardees[2] if gardees else "", bool(gardees) and set(gardees[2].split(", ")) <= ordinaires,
    fautes[1] if fautes else "?", bool(tire) and "'coffres': [(" in tire[1] and "'cles': [(" in tire[1]))
if code or not gardees or int(gardees[1]) < 2 or not set(gardees[2].split(", ")) <= ordinaires or not tire or "'coffres': [(" not in tire[1] or "'cles': [(" not in tire[1]:
    echecs.append("salles gardées aux coffres")

SALIT = """K.L.solid(R.X0 + 30, R.F - 5, R.X0 + 40, R.F, K.ROCK)
K.L.event(K.L.trigger(R.X0, R.Y0, R.X0 + 3, R.F), "enter", [])
R.take(R.X0, R.Y0, R.x1, R.F)
R.view = None
K.fiche(R, recompense="aucune" if len(K.way[R.id]) > 1 else "eclats")
K.calme(R, R.X0, R.Y0, R.x1, R.F)
random.random()
raise K.Impossible("essai")"""
# Le tirage dépend du nom du type et des salles du monde (le terrain de la base ferme la case au-dessus du Seuil : une salle
# de moins qu'avant) : le premier nom que le tirage essaie vraiment quelque part fait le pas.
for essai in range(12):
    d = bac("types_impossible%d" % essai, d1)
    type_d_essai(d, "essai_faute%d" % essai, (1,), SALIT)
    code, s = lancer(d)
    if code or "essai_faute%d, écarté : essai" % essai in s:
        break
s = s.replace("essai_faute%d, écarté" % essai, "essai_faute, écarté")
pareil = not code and lire(d + "/data/outremonde/outremonde.json") == lire(d1 + "/data/outremonde/outremonde.json")
print("un type qui écrit puis renonce : essayé %s, monde identique à l'octet : %s" % ("essai_faute, écarté : essai" in s, pareil))
if not pareil or "essai_faute, écarté : essai" not in s:
    echecs.append("type impossible")

NICHE = ECLAT + "xd, x0, x1, s = K.alcove(R)\nporte = K.L.door(xd, R.F - 8, 8)\n"
for quoi, corps, dit in (
        ("sans fiche", "pass", "K.fiche"),
        ("récompense absente", "K.fiche(R, recompense='coeur')", "aucun objet heart_container"),
        ("cible inexistante", ECLAT + "K.L.lever(R.X0 + 30, R.F, 'o999999')", "qui n'est pas dans la salle"),
        ("levier derrière sa porte", NICHE + "K.L.lever((x0 + x1) / 2, R.F, porte)", "hors d'atteinte"),
        ("largeur négative", ECLAT + "K.L.oneway(R.X0 + 20, 3, R.F - 5)", "largeur ou une hauteur nulle"),
        ("passage barré", ECLAT + "b = [c for c in range(R.X0 + 8, R.x1 - 8) if R.free(c, R.Y0, c + 1, R.F)]\n"
         "ici = [x for x, _ in K.passages(R).values()]\n"
         "b = [c for c in b if min(ici) < c < max(ici)]\nif not b:\n    raise K.Impossible('une seule issue')\n"
         "K.L.door(b[0], R.Y0, 38)", "règle 16"),
        ("déclencheur inconnu", ECLAT + "K.L.event(K.L.lever(R.X0 + 30, R.F, ''), 'collected', [])", "ne l'émet pas"),
        ("fin mal liée", NICHE + "l = K.L.lever(xd + 5 * s, R.F, porte)\nK.reussie(R, porte, 'open', changer={porte: {'open': True}, l: {'used': True, 'oneShot': False}})", "la fin attend")):
    d = bac("faute_" + re.sub(r"\W", "_", quoi))
    poser_grille(d, g1)  # la livraison 1 avant qu'elle ne soit livrée : on y écrit encore des types
    type_d_essai(d, "essai_faute", (1,), corps)
    code, s = lancer(d, force="essai_faute;halte")  # lui seul : la faute ne dépend pas des vrais types
    ecrit = os.path.exists(d + "/data/outremonde/outremonde.json")
    print("%s : code %d, écrit %s : %s" % (quoi, code, ecrit, next((l.strip() for l in s.splitlines() if dit in l), s.strip()[-300:])))
    if not code or ecrit or dit not in s:
        echecs.append(quoi)

# Le registre : une à cinq variantes, la plus simple écrite d'abord (règle 9 du catalogue).
for quoi, nom_, depuis, premiere_, bon in (("une", "essai_faute", (1,), 1, True), ("cinq", "essai_faute", (1, 1, 2, 2, 3), 1, True), ("la 5 seule", "essai_muet", (0, 0, 0, 0, 1), 5, True),
                                ("six", "essai_faute", (1,) * 6, 1, False), ("aucune", "essai_faute", (0,), 1, False), ("sans la plus simple", "essai_sol", (1, 1), 4, False)):
    d = bac("registre_" + quoi.replace(" ", "_"))
    type_d_essai(d, nom_, depuis, "pass", premiere=premiere_)
    code, s = lancer(d)
    print("registre, variantes écrites : %s, %s %s : %s" % (quoi, nom_, depuis, "accepté" if not code else "refusé, " + s.strip().splitlines()[-1]))
    if bool(code) == bon or code and nom_ not in s.splitlines()[-1]:
        echecs.append("registre " + quoi)

# 6. Les groupes de cases.
print("\n== Les groupes de cases")


def trouve(d, r):
    m = monde(d)
    return m, next(s for s in m["metadata"]["outremonde"]["rooms"] if s["id"] == r)


def ouvertures(m, rect):
    """Les colonnes, puis les lignes de la salle sans aucun mur de bout en bout : il y en a si rien ne la coupe."""
    x, y, w, h = rect
    murs = [o["rect"] for o in m["objects"] if o["type"] == "solid" and touche(o["rect"], [x + 2 * T, y + 2 * T, w - 2 * T, h - 2 * T])]
    return [c for c in range(2, w // T) if not any(r[0] < x + (c + 1) * T and x + c * T < r[0] + r[2] for r in murs)], \
           [l for l in range(2, h // T) if not any(r[1] < y + (l + 1) * T and y + l * T < r[1] + r[3] for r in murs)]


for c, taille in (((12, 3), (1, 2)), ((10, 1), (2, 1)), ((1, -1), (2, 2))):
    m, s = trouve(d1, nom(g0, c))
    colonnes, lignes = ouvertures(m, s["rect"])
    camera = any(o["type"] == "camera_zone" and o["rect"] == [s["rect"][0], s["rect"][1], s["rect"][2] + 2 * T, s["rect"][3] + 2 * T] for o in m["objects"])
    print("%s (%s) : %d x %d tuiles, %d colonnes et %d lignes libres, caméra sur la salle entière : %s" % (
        s["id"], s.get("type", "sans type"), s["rect"][2] // T, s["rect"][3] // T, len(colonnes), len(lignes), camera))
    if s["rect"][2:] != [taille[0] * CW * T, taille[1] * CH * T] or not colonnes or not lignes or not camera:
        echecs.append("groupe " + s["id"])
if not {"essai_puits", "essai_voyage"} & {trouve(d1, nom(g0, c))[1].get("type") for c in ((12, 3), (10, 1), (1, -1))}:
    echecs.append("aucun groupe typé")
# Un groupe livré, une porte à l'est de sa case du bas, puis une salle qui ne touche que celle du haut : une porte à
# mi-hauteur, un appui devant, et la porte d'avant change de numéro (E0 devient E1), dans les preuves aussi.
d2 = bac("etage", d1)
base = avec(g0, {(12, 3): "a", (12, 4): "a", (12, 5): "a", (13, 5): "R"})
ecrire(d2 + "/tools/levelgen/outremonde.py", SRC)
ecrire(d2 + "/tools/levelgen/outremonde_om_objets.py", lire(BASE + "/tools/levelgen/outremonde_om_objets.py"))
shutil.copy(BASE + "/tools/levelgen/outremonde_kept.txt", d2 + "/tools/levelgen/")
poser_grille(d2, base, livree=True)
code, s = lancer(d2, "--preuves", d2 + "/preuves.json")
assert not code, s
premiers = json.loads(lire(d2 + "/preuves.json"))["salles"][nom(g0, (12, 3))]["preuves"]
avant, r = typees(monde(d2)), nom(g0, (12, 3))
poser_grille(d2, avec(base, [(13, 3)]))
code, s = lancer(d2, "--preuves", d2 + "/preuves.json")
assert not code, s
m, s = trouve(d2, r)
x, sol = s["rect"][0] + s["rect"][2], s["rect"][1] + CH * T
appui = [o for o in m["objects"] if o["type"] == "oneway" and o["rect"][1] == sol and o["rect"][0] + o["rect"][2] == x]
porte = not any(o["type"] == "solid" and touche(o["rect"], [x, sol - 7 * T, 2 * T, 7 * T]) for o in m["objects"])
noms = [[p["depart"] for p in ps] for ps in (premiers, json.loads(lire(d2 + "/preuves.json"))["salles"][r]["preuves"])]
print("%s (%s), livré, reçoit une porte à mi-hauteur : ouverte %s, appui %d ; salles changées : %s ; ses preuves partent de %s, puis %s" % (
    r, s["type"], porte, len(appui), bougees(avant, m), *noms))
if not porte or not appui or bougees(avant, m) or "E0" not in noms[0] or noms[1] != [n.replace("E0", "E1") for n in noms[0]]:
    echecs.append("porte à mi-hauteur")
# Deux groupes hauts côte à côte, livrés : leur porte garde son étage quand la grille s'étend au nord.
d3, etages = bac("cote_a_cote"), []
base3 = avec(g0, {(12, 3): "a", (12, 4): "a", (13, 3): "b", (13, 4): "b"})
poser_grille(d3, base3, livree=True)
for g in (base3, avec(base3, [(4, -1)])):
    poser_grille(d3, g)
    code, s = lancer(d3)
    assert not code, s
    m, s = trouve(d3, "r8_3")
    x, y = s["rect"][:2]
    etages.append([e for e in (1, 2) if not any(o["type"] == "solid" and touche(o["rect"], [x, y + (e * CH - 7) * T, 2 * T, 7 * T]) for o in m["objects"])])
print("deux groupes livrés côte à côte, une ligne de plus au nord : porte à l'étage %s, puis %s" % tuple(etages))
if not etages[0] or etages[0] != etages[1]:
    echecs.append("porte entre deux groupes")
for quoi, ajout, dit in (
        ("en L", {(12, 3): "a", (12, 4): "a", (13, 4): "a"}, "making a rectangle"),
        ("de six cases", {(x, y): "a" for x in (12, 13) for y in (3, 4, 5)}, "making a rectangle"),
        ("d'une case", {(12, 3): "a"}, "making a rectangle"),
        ("en majuscules", {(3, -1): "B", (4, -1): "B"}, "only"),
        ("livré puis agrandi", {(12, 2): "a"}, "have grown")):
    d = bac("groupe_" + re.sub(r"\W", "_", quoi), d2 if "livré" in quoi else BASE)
    poser_grille(d, avec(base if "livré" in quoi else g0, ajout))
    code, s = lancer(d)
    ecrit = os.path.exists(d + "/data/outremonde/outremonde.json")
    print("un groupe %s : code %d, écrit %s : %s" % (quoi, code, ecrit, s.strip().replace("\n", " ")[:120]))
    if not code or ecrit or dit not in s:
        echecs.append("groupe " + quoi)
# Aucune plante sur un levier ni un panneau : les zones K.calme.
caches = [(a["id"], b["id"]) for r in monde(d1)["metadata"]["outremonde"]["rooms"] if "type" in r for m in [monde(d1)] for a in m["objects"]
          if a["type"] in ("lever", "sign") and touche(a["rect"], r["rect"]) for b in m["objects"] if b["type"] == "decor" and touche(a["rect"], b["rect"])]
print("décor sur un levier ou un panneau d'une salle typée :", caches)
if caches:
    echecs.append("décor")

# Les passages ont le nom que leur donne la preuve, et le gardent dans les preuves quand un passage ajouté décale les numéros.
import outremonde_preuve as P


def departs(d):
    """{salle: les départs de ses preuves, comptés depuis le coin de la salle}, puis les mêmes pour tous ses passages."""
    w, dits = P.Monde(d), json.loads(lire(d + "/preuves.json"))["salles"]
    lieux = {r: {k: (x - w.salle(r)["rect"][0], y - w.salle(r)["rect"][1]) for k, (x, y, _, _) in w.passages(r).items()} for r in dits}
    return {r: {lieux[r].get(q["depart"]) for q in f["preuves"] if re.fullmatch(r"[OEHB]\d", q["depart"])} for r, f in dits.items()}, \
           {r: set(l.values()) for r, l in lieux.items()}


code, s = lancer(d1, "--preuves", d1 + "/preuves.json")
assert not code, s
(avant, tous), (apres, plus) = departs(d1), departs(bac_types2)
faux = [r for r in ref_types if avant[r] and (avant[r] != tous[r] or apres[r] != avant[r])]
print("passages : %d salles à preuves, %d avec un passage de plus à la livraison 2, départs faux : %s" % (
    sum(bool(v) for v in avant.values()), sum(len(plus[r]) > len(tous[r]) for r in ref_types if avant[r]), faux))
if faux:
    echecs.append("noms des passages")

print("\nRÉSULTAT : " + ("0 échec" if not echecs else "%d ÉCHECS : %s" % (len(echecs), echecs)))
sys.exit(bool(echecs))
