#!/usr/bin/env python3
"""La preuve qu'une salle de l'Outremonde se traverse et se réussit (docs/OUTREMONDE_SALLES.md, « Prouver une salle »).

    python3 tools/levelgen/outremonde_preuve.py arbre  <dossier> [--bin dossier]
    python3 tools/levelgen/outremonde_preuve.py salle  <dossier> <salle> [<départ> <arrivée>] [--pouvoirs a,b] [--etapes id,id]
                                                       [--remplace json] [--marge 0.7] [--id nom]
    python3 tools/levelgen/outremonde_preuve.py prouve <dossier> <niveau> [mode] [--budget minutes]
    python3 tools/levelgen/outremonde_preuve.py acces  <dossier> <niveau> ... [--pouvoirs a,b]
    python3 tools/levelgen/outremonde_preuve.py photo  <dossier> <salle> <image.png>
    python3 tools/levelgen/outremonde_preuve.py tout   <dossier> [--preuves fichier] [--salles id,id] [--fils n] [--budget minutes]
                                                       [--acces-seul]
    python3 tools/levelgen/outremonde_preuve.py essai  <dossier> [--bin dossier]

Rien n'est écrit dans le dépôt : tout va dans <dossier>, un arbre d'essai (binaires copiés, assets et data en liens, le
monde et le générateur à soi). Chaque programme tourne dans un sous-dossier neuf, effacé ensuite : deux lancements en
même temps ne se touchent pas.

Départ, arrivée : un passage (O0, E0, H0, B0 : ouest, est, haut, bas), l'id d'un objet, ou « x,y » en tuiles comptées
depuis le coin haut gauche de la salle (les pieds de Nova). Deux juges :
- le solveur (cosmic_tas) joue le vrai jeu : « trouvé » est une preuve, « pas trouvé » ne prouve pas l'impossible ;
- l'accès à portes fermées est généreux : « HORS D'ATTEINTE » est sûr pour les mécaniques qu'il connaît (ni gravité, ni blocs
  de couleur, ni tapis), « atteint » ne prouve rien.
"""
import argparse, contextlib, copy, json, math, os, re, shutil, subprocess, sys, tempfile, threading, time
from concurrent.futures import ThreadPoolExecutor

DEPOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
T, M = 16, 3 * 16  # une tuile ; la marge gardée autour de la salle (ses murs droit et bas sont aux voisines)
CADRE = os.path.join("data", "outremonde", "outremonde.json")
MODES = ("ANY_PERCENT", "NO_DAMAGE", "HUNDRED_PERCENT", "NO_DEATH")
GARDES = {"shard", "relic", "heart_container", "power_unlock", "om_coffre", "om_objet", "checkpoint"}
CLES = {"lever", "pressure_plate", "receptor", "winding_key", "color_key", "bomb", "energy_orb", "combat_zone", "trigger", "enemy", "carry_block", "crystal_chime"}
PORTES = {"door", "key_door", "cracked_wall"}
CAISSES = {"carry_block", "push_block"}
# Ce que LevelAnalyzer ignore et où Nova se tient : lu comme une plateforme.
APPUIS = {"beat_platform", "melt_ice", "vanish_floor", "bubble", "carry_block", "push_block", "escapement", "bud", "rewind_stone", "snowflake", "altar", "gear",
          "color_block"}  # 2.221 : une marche de couleur ou un passage de levier, généreux (l'analyse ne suit ni couleur ni minuterie)
TIR = {"wave", "charge_shot", "boomerang"}


def lire(p):
    try:
        with open(p, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError) as e:
        raise ValueError("%s : illisible (%s)" % (p, e))


def ecrire(p, d):
    with open(p, "w", encoding="utf-8") as f:
        json.dump(d, f, ensure_ascii=False)


def liste(s):
    return [m for m in re.split(r"[,;\s]+", str(s or "")) if m]


def props(o):
    return o.get("props") or {}


# ---------------------------------------------------------------------------------------------------------------------
# L'arbre d'essai

def arbre(d, bins):
    d = os.path.abspath(d)
    if os.path.commonpath([os.path.realpath(d), os.path.realpath(DEPOT)]) == os.path.realpath(DEPOT):
        sys.exit("%s est dans le dépôt : choisis un dossier ailleurs." % d)
    if os.path.isdir(d) and os.listdir(d):
        sys.exit("%s n'est pas vide : choisis un autre dossier, ou efface-le." % d)
    absents = [b for b in ("CosmicPlatformer", "cosmic_tas") if not os.path.isfile(os.path.join(bins, b))]
    if absents:
        sys.exit("%s : pas de %s. Compile le jeu, ou donne --bin <dossier des binaires>." % (bins, " ni de ".join(absents)))
    for s in ("bin", "data/levels", "data/outremonde", "tools/levelgen", "travail"):
        os.makedirs(os.path.join(d, s))
    for f in os.listdir(bins):  # des copies : un lien ramènerait le jeu aux données du dépôt
        if f in ("CosmicPlatformer", "cosmic_tas", "cosmic_tests") or ".so" in f:
            shutil.copy2(os.path.join(bins, f), os.path.join(d, "bin", f), follow_symlinks=False)
    for f in ("assets", "docs"):  # docs : le générateur y lit le catalogue
        os.symlink(os.path.join(DEPOT, f), os.path.join(d, f))
    for f in os.listdir(os.path.join(DEPOT, "data")):
        if f not in ("levels", "outremonde", "tas"):  # data/tas absent : le solveur y écrirait
            os.symlink(os.path.join(DEPOT, "data", f), os.path.join(d, "data", f))
    for f in os.listdir(os.path.join(DEPOT, "data", "outremonde")):
        shutil.copy(os.path.join(DEPOT, "data", "outremonde", f), os.path.join(d, "data", "outremonde"))
    for f in os.listdir(os.path.join(DEPOT, "tools", "levelgen")):
        if f.endswith((".py", ".txt")):
            shutil.copy(os.path.join(DEPOT, "tools", "levelgen", f), os.path.join(d, "tools", "levelgen"))
    with open(os.path.join(DEPOT, "game", "online", "LevelFingerprint.h"), encoding="utf-8") as f:
        jeu = int(re.search(r"kSimulationVersion = (\d+)", f.read()).group(1))
    # Le solveur dit sa version en commençant à jouer : un couloir vide suffit.
    r = solveur(d, micro(d, "couloir"), "ANY_PERCENT", 1)
    ecrire(os.path.join(d, "versions.json"), {"jeu": jeu, "solveur": r["simulation"]})
    print("%s : arbre prêt (simulation du jeu %d, du solveur %s)" % (d, jeu, r["simulation"] or "inconnue"))
    if not r["trouve"]:
        sys.exit("Le solveur n'a pas traversé un couloir vide : %s" % r["dit"])


def versions(d):
    v = lire(os.path.join(d, "versions.json"))
    if v["jeu"] != v["solveur"]:
        print("ATTENTION : le solveur joue la simulation %s, le jeu la %s. Ses courses ne valent que pour ce qui n'a pas changé entre les deux.\n"
              "Recompile cosmic_tas, puis refais l'arbre." % (v["solveur"], v["jeu"]))


def ouvrir(d):
    d = os.path.abspath(d)
    if not os.path.isfile(os.path.join(d, "versions.json")):
        sys.exit("%s n'est pas un arbre d'essai : commence par « arbre %s »." % (d, d))
    return d


@contextlib.contextmanager
def bac(d):
    """Un sous-dossier neuf où un programme du jeu peut tourner : ses niveaux, son monde et son dossier d'utilisateur à lui."""
    b = tempfile.mkdtemp(prefix="p%d_" % os.getpid(), dir=os.path.join(d, "travail"))
    try:
        for s in ("bin", "data/levels", "tmp"):
            os.makedirs(os.path.join(b, s))
        for f in ("CosmicPlatformer", "cosmic_tas"):
            os.link(os.path.join(d, "bin", f), os.path.join(b, "bin", f))  # lien dur : le jeu cherche data/ à côté de lui
        os.symlink(os.path.join(d, "assets"), os.path.join(b, "assets"))
        for f in os.listdir(os.path.join(d, "data")):
            if f != "levels":
                os.symlink(os.path.join(d, "data", f), os.path.join(b, "data", f))
        yield b
    finally:
        shutil.rmtree(b, ignore_errors=True)


def lancer(d, b, programme, *options):
    env = {**os.environ, "SDL_VIDEODRIVER": "offscreen", "SDL_AUDIODRIVER": "dummy", "TMPDIR": os.path.join(b, "tmp"),
           "LD_LIBRARY_PATH": os.path.join(d, "bin")}
    return subprocess.Popen([os.path.join(b, "bin", programme), *map(str, options), "--user-dir", os.path.join(b, "u")], cwd=b, env=env,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")


# ---------------------------------------------------------------------------------------------------------------------
# Une salle, en petit niveau

class Monde:
    def __init__(self, d):
        # Étape 5 (la couture) : le monde en plusieurs fichiers, que nomme monde.json. Ils partagent le même repère : leurs
        # objets, salles et passages mis ensemble font le monde entier (au-delà de ce qu'un seul fichier du jeu tient).
        index = os.path.join(d, "data", "outremonde", "monde.json")
        chemins = [os.path.join("data", f["fichier"]) for f in lire(index)["fichiers"]] if os.path.isfile(index) else [CADRE]
        self.fichiers = [lire(os.path.join(d, c)) for c in chemins]
        self.d = self.fichiers[0]
        if len(self.fichiers) > 1:
            om = self.d["metadata"]["outremonde"]
            self.d = {**self.d, "objects": [o for f in self.fichiers for o in f["objects"]], "events": [e for f in self.fichiers for e in f["events"]],
                      "metadata": {**self.d["metadata"], "outremonde": {**om, "rooms": [r for f in self.fichiers for r in f["metadata"]["outremonde"]["rooms"]],
                                                                         "passages": [p for f in self.fichiers for p in f["metadata"]["outremonde"].get("passages", [])]}}}
        self.salles = {r["id"]: r for r in self.d["metadata"]["outremonde"]["rooms"]}
        self.objets = {o["id"]: o for o in self.d["objects"]}
        # Ce que seule une forme atteint (outremonde_formes.py) : Nova n'y entre pas ; cosmic_tests "formes" le prouve.
        self.formes = [p["rect"] for p in self.d["metadata"]["outremonde"].get("passages", [])]
        # Et ce qu'une salle typée réserve à une forme (« forme_seule » de sa fiche : la niche du parcours de la Boule).
        self.formes += [z["rect"] for r in self.d["metadata"]["outremonde"]["rooms"] for z in r.get("forme_seule", [])]
        self.connus = {f[:-5] for f in os.listdir(os.path.join(d, "data", "powers")) if f.endswith(".json")}  # les pouvoirs du jeu
        self.pouvoirs = sorted({props(o)["power"] for o in self.d["objects"] if o["type"] == "power_unlock"})
        # Simulation 50 : la combinaison de lave, comme les pouvoirs, Nova l'a dès que le monde la donne (coffre ou objet).
        self.combinaison = any(o["type"] == "om_coffre" and any(b[0] == "combinaison" for b in props(o).get("butin", []))
                               or o["type"] == "om_objet" and props(o).get("objet") == "combinaison" for o in self.d["objects"])

    def salle(self, s):
        if s not in self.salles:
            raise ValueError("salle inconnue : %s" % s)
        return self.salles[s]

    def passages(self, s):
        """Les trous des quatre murs où Nova passe : {nom: (x, y, w, h)} en px du monde (faux murs et murs de cristal compris)."""
        X, Y, W, H = map(int, self.salle(s)["rect"])
        nx, ny = W // T + 4, H // T + 4  # la salle et deux tuiles autour
        plein = [[False] * nx for _ in range(ny)]
        for x, y, w, h in [o["rect"] for o in self.d["objects"] if o["type"] == "solid" and props(o).get("collision", True)] + self.formes:
            for j in range(max(0, math.floor((y - Y) / T) + 2), min(ny, math.ceil((y + h - Y) / T) + 2)):
                for i in range(max(0, math.floor((x - X) / T) + 2), min(nx, math.ceil((x + w - X) / T) + 2)):
                    plein[j][i] = True

        def trous(libres):
            a = None
            for k, v in enumerate(libres + [False]):
                if v and a is None:
                    a = k
                elif not v and a is not None:
                    yield a + 2, k - a
                    a = None

        # Murs gauche et haut : dans le rectangle de la salle ; droit et bas : les deux premières tuiles des voisines.
        colonne = lambda i: trous([not plein[j][i] and not plein[j][i + 1] for j in range(4, ny - 2)])
        ligne = lambda j: trous([not plein[j][i] and not plein[j + 1][i] for i in range(4, nx - 2)])
        out = {}
        out.update(("O%d" % n, (X, Y + a * T, 2 * T, k * T)) for n, (a, k) in enumerate(colonne(2)))
        out.update(("E%d" % n, (X + W, Y + a * T, 2 * T, k * T)) for n, (a, k) in enumerate(colonne(nx - 2)))
        out.update(("H%d" % n, (X + a * T, Y, k * T, 2 * T)) for n, (a, k) in enumerate(ligne(2)))
        out.update(("B%d" % n, (X + a * T, Y + H, k * T, 2 * T)) for n, (a, k) in enumerate(ligne(ny - 2)))
        return out

    def mures(self, s):
        """Les passages ouverts par le générateur et bouchés depuis : un mur qui s'arrête ailleurs qu'au coin d'une case borde un
        passage, et la tuile d'après est pleine. (passages, lui, ne voit plus un trou bouché.)"""
        X, Y, W, H = self.salle(s)["rect"]
        murs = [o["rect"] for o in self.d["objects"] if o["type"] == "solid" and props(o).get("collision", True)]
        out = []
        for cote, bx, by, debout in (("ouest", X, Y, True), ("est", X + W, Y, True), ("haut", X, Y, False), ("bas", X, Y + H, False)):
            long, case = (H, 40 * T) if debout else (W, 72 * T)
            for x, y, w, h in murs:
                a, e, k, l = (y - by, h, x - bx, w) if debout else (x - bx, w, y - by, h)
                if k < 0 or k + l > 2 * T:  # ce n'est pas le mur de ce côté
                    continue
                for bout, apres in ((a, a - T), (a + e, a + e)):
                    if 0 < bout < long and bout % case and any(
                            touche([bx, by + apres, 2 * T, T] if debout else [bx + apres, by, T, 2 * T], m) for m in murs):
                        out.append("%s, %s %d" % (cote, "ligne" if debout else "colonne", bout // T))
        return sorted(set(out))

    def dedans(self, s, i):
        """L'objet i, qui touche la salle s (ses murs compris)."""
        X, Y, W, H = self.salle(s)["rect"]
        if i not in self.objets:
            raise ValueError("objet inconnu « %s »" % i)
        if not touche(self.objets[i]["rect"], [X, Y, W + 2 * T, H + 2 * T]):
            raise ValueError("« %s » n'est pas dans la salle %s" % (i, s))
        return self.objets[i]

    def pieds(self, s, lieu, but=False):
        """Où Nova pose les pieds (px du monde) : pour partir d'un lieu, ou (but) pour y être arrivée."""
        P = self.passages(s)
        X, Y, W, H = self.salle(s)["rect"]
        if lieu in P:
            x, y, w, h = P[lieu]
            if but:
                return {"O": (x + 20, y + h), "E": (x + 12, y + h), "H": (x + w / 2, y + 40), "B": (x + w / 2, y + 32)}[lieu[0]]
            return {"O": (x + w + 24, y + h), "E": (x - 24, y + h), "H": (x + w / 2, y + h + 24), "B": (x + w / 2, y)}[lieu[0]]
        if lieu in self.objets:
            x, y, w, h = self.objets[lieu]["rect"]
            x, y = x + w / 2, y + h
        elif re.fullmatch(r"-?[\d.]+,-?[\d.]+", lieu):
            x, y = (float(v) * T for v in lieu.split(","))
            x, y = X + x, Y + y
        else:
            raise ValueError("lieu inconnu : « %s » (passages de %s : %s ; sinon l'id d'un objet, ou « x,y » en tuiles)" % (lieu, s, " ".join(P)))
        if not (X <= x <= X + W + 2 * T and Y <= y <= Y + H + 2 * T):
            raise ValueError("« %s » n'est pas dans la salle %s" % (lieu, s))
        return x, y

    def pouvoirs_du_passage(self, s, *lieux):
        """Un mur de cristal ferme ce passage : Nova qui vient par là a son pouvoir."""
        P = self.passages(s)
        return sorted({props(o)["power"] for o in self.d["objects"] if o["type"] == "power_gate" for l in lieux if l in P and touche(o["rect"], P[l])})

    def niveau(self, s, depart, arrivee, nom="salle", pouvoirs=(), etapes=(), remplace=(), marge=1.0):
        """La salle seule, passages bouchés, en niveau de campagne. Une étape = un éclat posé là, seul à ramasser : le solveur
        n'y passe qu'en HUNDRED_PERCENT (une balise ne servirait pas : il la compte passée de loin)."""
        X, Y, W, H = map(int, self.salle(s)["rect"])
        ox, oy, bw, bh = X - M, Y - M, W + 2 * M, H + 2 * M
        inconnus = sorted(set(pouvoirs) - self.connus)
        if inconnus:
            raise ValueError("pouvoirs inconnus : %s" % ", ".join(inconnus))
        change = {}
        for r in remplace:
            change[r["id"]] = {**self.dedans(s, r["id"]), **r["par"], "id": r["id"]}
        objets, gardes, poses = [], set(), set()
        for o in self.d["objects"]:
            o = change.get(o["id"], o)
            (x, y, w, h), t = o["rect"], o["type"]
            if t in ("solid", "liquid"):  # le terrain est coupé au cadre
                x0, y0, x1, y1 = max(x, ox), max(y, oy), min(x + w, ox + bw), min(y + h, oy + bh)
                if x1 <= x0 or y1 <= y0:
                    continue
                r = [x0 - ox, y0 - oy, x1 - x0, y1 - y0]
            else:
                if t in ("player_start", "camera_zone", "exit", "decor", "light", "emitter"):
                    continue
                if not (X <= x + w / 2 <= X + W + 2 * T and Y <= y + h / 2 <= Y + H + 2 * T):
                    continue
                if t in GARDES and any(touche(o["rect"], f) for f in self.formes):
                    continue
                r = [x - ox, y - oy, w, h]
            if t == "om_objet":  # le même id : ses événements « collected » restent
                o = {**o, "type": "shard", "props": {**{k: v for k, v in props(o).items() if k == "hidden"}, "value": 50}}
            if etapes and o["type"] in ("shard", "relic"):
                if o["id"] not in etapes:
                    continue
                poses.add(o["id"])  # déjà un éclat : c'est lui, l'étape, et son événement part
            if t == "checkpoint":
                o = {**o, "props": {**props(o), "optional": True}}
            if props(o).get("duration"):
                o = {**o, "props": {**props(o), "duration": props(o)["duration"] * marge}}
            objets.append({**o, "rect": r})
            gardes.add(o["id"])
        pose = lambda i, t, r, **p: objets.append({"id": i, "type": t, "layer": "terrain" if t == "solid" else "gameplay", "rect": r, "props": p})
        for n, e in enumerate(etapes):
            if e not in poses:
                x, y = self.pieds(s, e)
                pose("etape%d_" % n, "shard", [x - 6 - ox, y - 18 - oy, 12, 12], value=50)
        for k, (x, y, w, h) in self.passages(s).items():  # bouchés au milieu du mur : rien ne sort du cadre
            r = {"O": (x - T, y, T, h), "E": (x + w - T, y, T, h), "H": (x, y - T, w, T), "B": (x, y + h - 4, w, T)}[k[0]]
            pose("bouchon_" + k, "solid", [r[0] - ox, r[1] - oy, r[2], r[3]], material="root")
        for n, r in enumerate(([0, 0, bw, T], [0, bh - T, bw, T], [0, 0, T, bh], [bw - T, 0, T, bh])):
            pose("cadre%d_" % n, "solid", r, material="root")
        x, y = self.pieds(s, depart)
        dans = [o["id"] for o in objets if o["type"] == "solid" and props(o).get("collision", True) and touche([x - ox - 5, y - oy - 22, 10, 22], o["rect"])]
        if dans:
            raise ValueError("départ « %s » dans un solide (%s)" % (depart, dans[0]))
        pose("depart_", "player_start", [x - ox - 5, y - oy - 22, 10, 22])
        if self.combinaison:  # portée dès le départ (l'analyse compte la lave comme de l'eau, le solveur y nage)
            pose("combinaison_", "lava_suit", [x - ox - 12, y - oy - 24, 24, 24])
        x, y = self.pieds(s, arrivee, but=True)
        l, h = (40, 64) if arrivee in self.passages(s) else (12, 16)  # petite : elle ne se touche pas à travers la paroi d'une niche
        pose("arrivee_", "exit", [x - ox - l / 2, y - oy - h, l, h])
        pose("camera_", "camera_zone", [M, M, W, H], mode="clamp")
        assert len({o["id"] for o in objets}) == len(objets), "deux objets de même id"
        return {**entete(self.d), "id": nom, "name": "Salle " + s, "bounds": [0, 0, bw, bh], "startPowers": sorted(pouvoirs), "objects": objets,
                "events": [e for e in self.d.get("events", []) if e.get("source") in gardes]}


def touche(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def entete(d):
    return {**{k: v for k, v in d.items() if k not in ("objects", "events", "metadata")}, "description": "essai", "intro": {}, "outro": {}, "metadata": {}}


def micro(d, nom):
    """Un couloir de 78 x 24 tuiles, au plus une porte au milieu : de quoi savoir si l'outil marche encore."""
    F, o = 22, []

    def pose(i, t, x, y, w, h, **p):
        o.append({"id": i, "type": t, "layer": "terrain" if t == "solid" else "gameplay", "rect": [x, y, w, h], "props": p})
        return o[-1]

    for n, (x0, y0, x1, y1) in enumerate(((0, 0, 78, 2), (0, 0, 2, 24), (76, 0, 78, 24), (0, F, 78, 24))):
        pose("mur%d" % n, "solid", x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T, material="root")
    if nom != "couloir":
        pose("mur", "solid", 40 * T, 2 * T, T, (F - 6) * T, material="root")
        pose("porte", "door", 40 * T, (F - 4) * T, T, 4 * T, open=False)
    if nom in ("chrono", "chrono_impossible"):  # le levier est dans le dos de Nova : une étape
        pose("levier", "lever", 5 * T - 8, (F - 1) * T, T, T, targets="porte", oneShot=False, duration=5.0 if nom == "chrono" else 1.0)
        pose("etape", "shard", 5 * T - 6, F * T - 18, 12, 12, value=50)
    pose("depart_", "player_start", (5 if nom == "couloir" else 28) * T - 5, F * T - 22, 10, 22)
    pose("arrivee_", "exit", 66 * T - 20, F * T - 64, 40, 64)
    return {**entete(lire(os.path.join(d, CADRE))), "id": "micro_" + nom, "name": nom, "bounds": [0, 0, 78 * T, 24 * T], "startPowers": [], "objects": o, "events": []}


# ---------------------------------------------------------------------------------------------------------------------
# Le solveur

def solveur(d, lv, mode, budget):
    """Joue le niveau, arrêté à la première course entière. {"trouve", "dit", "duree", "simulation"}"""
    t0, fini, dit, simulation = time.time(), False, "aucune sortie", None
    # Coffres et marchand : le solveur n'en fait rien, et l'arrivée est posée sur le coffre.
    lv = {**lv, "objects": [o for o in lv["objects"] if not o["type"].startswith("om_")]}
    with bac(d) as b:
        ecrire(os.path.join(b, "data", "levels", lv["id"] + ".json"), lv)
        stop = os.path.join(b, "stop")
        p = lancer(d, b, "cosmic_tas", lv["id"], mode, "--budget", budget, "--threads", 2, "--stop-file", stop, "--out", os.path.join(b, "tas"))
        garde = threading.Timer(budget * 60 + 180, p.kill)  # il s'arrête seul à son budget ; ceci n'est qu'un filet
        garde.start()
        try:
            for l in p.stdout:
                m = re.match(r"cosmic_tas .* / sim (\d+)", l)
                simulation = int(m[1]) if m else simulation
                if "Course entière trouvée" in l:
                    fini = True
                    open(stop, "w").close()
                if l.startswith(("Vérifiée", "Aucune", "Niveau", "Pas d'empreinte", "Course refusée")) and not dit.startswith("Course refusée"):
                    dit = l.strip()
            code = p.wait()
        finally:
            garde.cancel()
            if p.poll() is None:
                p.kill()
    trouve = code == 0
    # Dans un tuyau, Nova est dans la paroi : la course est entière, mais la relecture la refuse (là, et là seulement).
    # shortcut: la relecture s'arrête au premier solide, un mur traversé après le tuyau ne se verrait pas ; lui faire ignorer les tuyaux
    ou = re.search(r"à travers un solide .*en \((-?[\d.]+), (-?[\d.]+)\) tuiles", dit)
    if not trouve and fini and ou and any(
            o["type"] == "pipe" and touche(o["rect"], [float(ou[1]) * T - 6, float(ou[2]) * T - 12, 12, 24]) for o in lv["objects"]):
        trouve, dit = True, "course par un tuyau, que la relecture refuse"
    m = re.match(r"Vérifiée.*? : (.*? \(\d+ ms\)), morts (\d+), dégâts (\d+), collectibles ([\d/]+)", dit)
    if m:
        dit = "course %s, dégâts %s, éclats %s" % (m[1], m[3], m[4])
    return {"trouve": trouve, "dit": dit, "duree": time.time() - t0, "simulation": simulation}


# ---------------------------------------------------------------------------------------------------------------------
# L'accès à portes fermées

def traduit(o, ouverts):
    """L'objet tel que LevelAnalyzer le comprend : il ignore les types qu'il ne connaît pas."""
    t, p, (x, y, w, h) = o["type"], props(o), o["rect"]
    pas = lambda x, y, w, h, k="oneway": {"id": "%s_%d_%d" % (o["id"], x, y), "type": k, "layer": "gameplay", "rect": [x, y, w, h], "props": {}}
    if t in PORTES:
        return [] if o["id"] in ouverts or p.get("open") else [{**o, "type": "solid", "props": {}}]
    if t in APPUIS:
        return [{**o, "type": "oneway", "props": {}}]
    if t == "moving_platform":  # tout son trajet, pas seulement son départ
        points = [(0, 0)] + ([tuple(float(v) for v in q.split(",")) for q in str(p["path"]).split(";") if q.strip()] if p.get("path")
                             else [(p.get("dx", 0), p.get("dy", 0))])
        out = []
        for (ax, ay), (bx, by) in zip(points, points[1:] + (points[:1] if p.get("loop") else [])):
            n = max(1, int(max(abs(bx - ax), abs(by - ay)) // T))
            out += [pas(x + ax + (bx - ax) * k / n, y + ay + (by - ay) * k / n, w, h) for k in range(n + 1)]
        return out
    if t == "zipline":
        n, droite = max(1, int(w // T)), p.get("dir", "right") == "right"
        return [pas(x + T * k if droite else x + w - T * (k + 1), y + h * k / n, T, 24, "ladder") for k in range(n)]
    if t == "pendulum":
        a = math.radians(p.get("amplitude", 40)) / 6
        return [pas(x + math.sin(a * k) * h, y + math.cos(a * k) * h - 16, w, 32, "ladder") for k in range(-6, 7)]
    if t == "cannon":
        vx, vy = {"up": (0, -1), "up_right": (.71, -.71), "up_left": (-.71, -.71), "right": (1, 0), "left": (-1, 0)}[p.get("dir", "up")]
        return [pas(x + vx * k * T, y + vy * k * T, 32, 32, "ladder") for k in range(int(p.get("range", 240) // T) + 1)]
    return [o]


def analyse(d, lv, terrain, questions, pouvoirs):
    """Le vrai modèle du jeu (--analyze-levels), un petit niveau par question (départ, cible) : la cible est-elle atteinte ?"""
    if not questions:
        return []
    with bac(d) as b:
        for i, ((ax, ay), (cx, cy)) in enumerate(questions):
            ecrire(os.path.join(b, "data", "levels", "c%04d.json" % i), {
                **lv, "id": "c%04d" % i, "startPowers": sorted(pouvoirs), "events": [], "objects": terrain + [
                    {"id": "depart_", "type": "player_start", "layer": "gameplay", "rect": [ax - 5, ay - 22, 10, 22], "props": {}},
                    {"id": "arrivee_", "type": "exit", "layer": "gameplay", "rect": [cx - 20, cy - 64, 40, 64], "props": {}}]})
        sortie = lancer(d, b, "CosmicPlatformer", "--headless", "--analyze-levels", os.path.join(b, "analyse")).communicate(timeout=600)[0]
    blocs = dict(re.findall(r"^c(\d{4})\s(.*(?:\n    - .*)*)", sortie, re.M))
    if len(blocs) != len(questions):
        raise RuntimeError("l'analyse n'a répondu qu'à %d questions sur %d :\n%s" % (len(blocs), len(questions), sortie[-600:]))
    return [not re.search("sortie inaccessible selon|introuvable", blocs["%04d" % i]) for i in range(len(questions))]


def terrain_de(objets, ouverts):
    return [n for o in objets.values() if o["type"] not in ("exit", "player_start", "checkpoint", "power_unlock") for n in traduit(o, ouverts)]


def acces(d, lv, pouvoirs=(), cibles={}, departs=None):
    """Portes fermées = murs ; ce qui est atteint (levier, clé, bombe, arène...) ouvre ce qu'il commande ; on recommence.
    cibles : {lieu: point (px du niveau)}, en plus des objets. Rend (ids atteints, cibles atteintes, objets perdus, ordre).
    shortcut: monotone (un levier qui FERME n'est pas suivi), upgrade: énumérer les états pour « portes en bascule »."""
    objets = {o["id"]: copy.deepcopy(o) for o in lv["objects"]}
    centre = lambda r: (r[0] + r[2] / 2, r[1] + r[3] / 2)
    if departs is None:
        x, y, w, h = next(o["rect"] for o in lv["objects"] if o["type"] == "player_start")
        departs = [(x + w / 2, y + h)]
    def maree(o, monte):
        q = objets.get(props(o).get("liquid"))
        if q:
            monte *= props(o).get("rise", 96)
            q["rect"] = [q["rect"][0], q["rect"][1] - monte, q["rect"][2], q["rect"][3] + monte]

    hautes = [o for o in objets.values() if o["type"] == "tide" and props(o).get("up")]
    for o in hautes:  # le niveau donne le liquide en bas
        maree(o, 1)
    sources = {e["source"] for e in lv.get("events", [])}
    pris, vues, ouverts, compte, ordre, pouvoirs = set(), set(), set(), {}, [], set(pouvoirs) | set(lv.get("startPowers", []))

    def evenements(i):
        for e in lv.get("events", []):
            if e["source"] == i and e["trigger"] not in ("bossStart", "bossPhase", "start"):
                for a in e["actions"]:
                    if a["type"] in ("open", "spawn", "activate", "enable", "toggle", "break") or a["type"] == "close" and objets.get(a.get("target")) in hautes:
                        for c in liste(a.get("target")):
                            ouvre(c, (a.get("params") or {}).get("by", i))

    def ouvre(cible, par):
        o = objets.get(cible)
        if not o or cible in ouverts:
            return
        if o["type"] == "circuit":
            compte.setdefault(cible, set()).add(par)
            if len(compte[cible]) < props(o).get("need", 2):
                return
        ouverts.add(cible)
        ordre.append("%s ouvre %s (%s)" % (par, cible, o["type"]))
        for c in liste(props(o).get("targets")):
            ouvre(c, cible)
        if o["type"] in ("key_door", "cracked_wall", "power_gate"):  # seules portes qui disent quelque chose en s'ouvrant
            evenements(cible)
        if o["type"] == "tide":
            maree(o, -1 if o in hautes else 1)

    while True:
        utiles = [o for o in objets.values() if o["type"] in GARDES | CLES | {"exit"} or o["id"] in sources]
        cache = {o["id"] for o in objets.values() if props(o).get("hidden") and o["id"] not in ouverts}  # pas encore apparu
        reste = [o for o in utiles if o["id"] not in pris | cache]
        points = [(k, c) for k, c in cibles.items() if k not in vues | cache]
        buts = [(x + w / 2, y + h) if o["type"] == "exit" else centre(o["rect"]) for o in reste for x, y, w, h in [o["rect"]]] + [c for _, c in points]
        rep = analyse(d, lv, terrain_de(objets, ouverts), [(a, b) for a in departs for b in buts], pouvoirs)
        ok = [any(rep[n * len(buts) + k] for n in range(len(departs))) for k in range(len(buts))]
        avant = len(ouverts), len(pris), len(pouvoirs), len(vues)
        vues |= {k for (k, _), a in zip(points, ok[len(reste):]) if a}
        for o, a in zip(reste, ok):
            t, i, p = o["type"], o["id"], props(o)
            if not a or t == "receptor" and not pouvoirs & TIR:
                continue
            caisses = [c for c in objets.values() if c["type"] in CAISSES]  # une plaque retombe : il faut une caisse, s'il y en a une
            if t == "pressure_plate" and caisses and not any(c["type"] == "push_block" or c["id"] in pris for c in caisses):
                continue
            pris.add(i)
            if t == "power_unlock":
                pouvoirs.add(p["power"])
            for c in liste(p.get("targets")) + liste(p.get("doors")):
                ouvre(c, i)
            evenements(i)
            for k in objets.values():
                if t == "color_key" and k["type"] == "key_door" and props(k).get("color") == p.get("color"):
                    ouvre(k["id"], i)
                if t == "bomb" and k["type"] == "cracked_wall":
                    (cx, cy), (x, y, w, h) = centre(o["rect"]), k["rect"]
                    if math.hypot(max(x - cx, 0, cx - x - w), max(y - cy, 0, cy - y - h)) <= p.get("radius", 80):
                        ouvre(k["id"], i)
        if (len(ouverts), len(pris), len(pouvoirs), len(vues)) == avant:
            return pris, vues, [o for o in utiles if o["id"] not in pris], ordre


# ---------------------------------------------------------------------------------------------------------------------
# Tout : les preuves d'une salle

CHAMPS = {"salle": {"type", "variante", "preuves", "sans"}, "sans": {"retirer", "hors_atteinte"},
          "preuve": {"nom", "depart", "arrivee", "etapes", "mode", "pouvoirs", "remplace", "marge"}}


def prouver_salle(d, monde, s, declare, budget, solveur_aussi=True):
    """[(bon, quoi, détail)] : les quatre contrôles d'une salle."""
    lignes = []

    def note(bon, quoi, detail=""):
        lignes.append((bon, quoi, detail))

    def essaie(quoi, f):
        try:
            f()
        except (ValueError, KeyError, TypeError, RuntimeError, AssertionError, subprocess.TimeoutExpired) as e:
            note(False, quoi, "%s : %s" % (type(e).__name__, e))

    def champs(quoi, d):
        inconnus = set(d) - CHAMPS[quoi]
        if inconnus:
            raise ValueError("champs inconnus : %s" % ", ".join(sorted(inconnus)))

    fiche, P, mures = monde.salle(s), list(monde.passages(s)), monde.mures(s)
    note(not mures, "passages : " + ", ".join(P), "BOUCHÉ : " + " ; ".join(mures) if mures else "")
    if not P:
        return [(False, "passages", "aucun : personne n'entre dans cette salle")]
    couples = [(a, b) for a in P for b in P if a != b]
    X, Y = fiche["rect"][0] - M, fiche["rect"][1] - M

    def point(lieu, but=True):
        if lieu in monde.objets:  # le centre, comme pour les objets gardés
            monde.pieds(s, lieu)
            x, y, w, h = monde.objets[lieu]["rect"]
            return x + w / 2 - X, y + h / 2 - Y
        x, y = monde.pieds(s, lieu, but=but)
        return x - X, y - Y

    def passages():
        lv = monde.niveau(s, P[0], P[0])
        terrain = terrain_de({o["id"]: o for o in lv["objects"]}, set())
        groupes = {}
        for a, b in couples:
            groupes.setdefault(tuple(monde.pouvoirs_du_passage(s, a, b)), []).append((a, b))
        rates = []
        for pw, cs in groupes.items():
            rates += [c for c, ok in zip(cs, analyse(d, lv, terrain, [(point(a, False), point(b)) for a, b in cs], pw)) if not ok]
        note(not rates, "accès : les passages se rejoignent sans rien ouvrir",
             "HORS D'ATTEINTE : " + ", ".join("%s → %s" % c for c in rates) if rates else "%d couples" % len(couples))

    def gardes():
        vises = sorted({c for n in declare.get("sans", []) for c in n["hors_atteinte"]})
        lv = monde.niveau(s, P[0], P[0])
        pris, vues, perdus, ordre = acces(d, lv, monde.pouvoirs, {c: point(c) for c in vises})
        rates = sorted({o["id"] for o in perdus if o["type"] in GARDES} | set(vises) - vues)
        note(not rates, "accès : tout ce qui est gardé est atteint en ouvrant",
             "HORS D'ATTEINTE : " + ", ".join(rates) if rates else "%d gardés%s" % (sum(o["type"] in GARDES for o in lv["objects"]), " ; " + " ; ".join(ordre) if ordre else ""))
        muets = [o["id"] for o in perdus if o["type"] in CLES - {"enemy"} and o["id"] not in rates]
        if muets:
            note(None, "à regarder : jamais atteints", ", ".join(muets))

    def course(quoi, mode, *args, **options):
        lv = monde.niveau(s, *args, **options)
        essais = [lv]
        # Le solveur croit ouvertes les portes fermées : il s'entête devant. Si l'accès n'a besoin d'en ouvrir aucune, elles
        # deviennent d'abord des murs sans prise (une course trouvée ainsi vaut aussi avec les portes).
        fermees = {o["id"] for o in lv["objects"] if o["type"] in PORTES and not props(o).get("open")}
        if fermees:
            lieux = [point(l) for l in [*options.get("etapes", []), args[1]]]
            x, y = point(args[0], False)
            if all(analyse(d, lv, terrain_de({o["id"]: o for o in lv["objects"]}, set()), [((x, y), l) for l in lieux], lv["startPowers"])):
                murs = [{**o, "type": "solid", "layer": "terrain", "props": {"material": "root", "grip": False}} if o["id"] in fermees else o for o in lv["objects"]]
                essais.insert(0, {**lv, "objects": murs})
        t0 = time.time()
        for b, e in [(min(0.4, budget), e) for e in essais] + [(budget, e) for e in essais]:  # il garde parfois sa course jusqu'au bout de son temps
            r = solveur(d, e, mode, b)
            if r["trouve"]:
                break
        r["duree"] = time.time() - t0
        note(r["trouve"], quoi, "%s (%.0f s) %s" % ("trouvé" if r["trouve"] else "PAS TROUVÉ", r["duree"], r["dit"]))

    def preuve(p):
        champs("preuve", p)
        etapes = p.get("etapes", [])
        mode = p.get("mode") or ("HUNDRED_PERCENT" if etapes else "ANY_PERCENT")
        if mode not in MODES:
            raise ValueError("mode inconnu : %s" % mode)
        if etapes and mode != "HUNDRED_PERCENT":
            raise ValueError("des étapes en %s : le solveur ne les suit qu'en HUNDRED_PERCENT" % mode)
        course("preuve « %s »" % p["nom"], mode, p["depart"], p["arrivee"], pouvoirs=p.get("pouvoirs", []), etapes=etapes,
               remplace=p.get("remplace", []), marge=p.get("marge", 1.0))

    def sans(n, titre):
        champs("sans", n)
        for i in n["retirer"]:
            monde.dedans(s, i)
        if not n["hors_atteinte"]:
            raise ValueError("hors_atteinte est vide : rien à vérifier")
        lv = monde.niveau(s, P[0], P[0])
        lv["objects"] = [o for o in lv["objects"] if o["id"] not in n["retirer"]]
        vises = n["hors_atteinte"]
        vues = acces(d, lv, monde.pouvoirs, {c: point(c) for c in vises}, [point(a, False) for a in P])[1]
        note(not vues, titre, "ATTEINT QUAND MÊME : " + ", ".join(sorted(vues)) if vues else "hors d'atteinte : " + ", ".join(vises))

    essaie("fiche", lambda: champs("salle", declare))
    for champ in ("type", "variante"):
        if declare and declare.get(champ) != fiche.get(champ):
            note(False, "fiche", "%s : %s dans les preuves, %s dans le monde (un fichier d'un autre monde ?)" % (champ, declare.get(champ), fiche.get(champ)))
    if not declare.get("preuves") and fiche.get("recompense", "aucune") != "aucune":
        note(False, "preuve de la récompense (%s)" % fiche["recompense"], "aucune K.preuve déclarée (ou --preuves oublié)")
    if couples:
        essaie("accès : les passages se rejoignent sans rien ouvrir", passages)
    essaie("accès : tout ce qui est gardé est atteint en ouvrant", gardes)
    for a, b in couples if solveur_aussi else ():
        quoi = "%s → %s" % (a, b)
        essaie(quoi, lambda: course(quoi, "ANY_PERCENT", a, b, pouvoirs=monde.pouvoirs_du_passage(s, a, b)))
    for p in declare.get("preuves", []) if solveur_aussi else ():
        essaie("preuve « %s »" % p.get("nom"), lambda: preuve(p))
    for n in declare.get("sans", []):
        titre = "sans %s" % ", ".join(n.get("retirer", []))
        essaie(titre, lambda: sans(n, titre))
    return lignes


def tout(d, preuves, salles, fils, budget, solveur_aussi=True):
    versions(d)
    monde, t0 = Monde(d), time.time()
    declare = lire(preuves) if preuves else {"salles": {}}
    declare = declare.get("salles") if isinstance(declare, dict) else None
    objets = lambda l: isinstance(l, list) and all(isinstance(o, dict) for o in l)
    if not isinstance(declare, dict) or not all(isinstance(f, dict) and objets(f.get("preuves", [])) and objets(f.get("sans", [])) for f in declare.values()):
        raise ValueError("%s : il faut {\"salles\": {salle: {\"preuves\": [{…}], \"sans\": [{…}]}}}" % preuves)
    typees = [s for s, r in monde.salles.items() if r.get("type") or s in declare]  # 2.202 : une salle ordinaire déclare son recoin
    salles = salles or typees
    faute = 0
    for s in [s for s in salles if s not in monde.salles] + [s for s in declare if s not in typees]:
        print("%s : %s" % (s, "a des preuves, mais aucune salle typée ne porte ce nom" if s in declare else "salle inconnue"))
        faute += 1
    for s in [s for s in salles if preuves and s in typees and s not in declare]:
        print("%s : salle typée absente de %s (le générateur les y écrit toutes : le relancer)" % (s, preuves))
        faute += 1
    salles = [s for s in salles if s in monde.salles]
    if not salles:
        print("Aucune salle à prouver : le monde de l'arbre n'a pas de salle typée (--salles en nomme d'autres).")
        return faute > 0
    n = bons = sures = 0
    with ThreadPoolExecutor(fils) as ex:
        for s, lignes in zip(salles, ex.map(lambda s: prouver_salle(d, monde, s, declare.get(s, {}), budget, solveur_aussi), salles)):
            r, mauvais = monde.salles[s], sum(b is False for b, _, _ in lignes)
            print("\n%s  %s%s%s" % (s, "%s, variante %s" % (r["type"], r.get("variante")) if r.get("type") else "salle non typée",
                                    "" if s in declare else ", aucune preuve déclarée", "" if not mauvais else "  *** %d MANQUENT" % mauvais))
            for bon, quoi, detail in lignes:
                print("  %-6s %-58s %s" % ({True: "ok", False: "MANQUE", None: "note"}[bon], quoi, detail))
            n += sum(b is not None for b, _, _ in lignes)
            bons += sum(b is True for b, _, _ in lignes)
            sures += not mauvais
            sys.stdout.flush()
    print("\nTOTAL : %d salles prouvées sur %d ; %d preuves sur %d ; %.0f s" % (sures, len(salles), bons, n, time.time() - t0))
    return faute > 0 or bons < n


# ---------------------------------------------------------------------------------------------------------------------
# La photo, l'auto-contrôle

def photo(d, s, png):
    """La salle entière dans le vrai monde : Nova y part, et la caméra de la salle est reculée."""
    monde = Monde(d)
    X, Y, W, H = monde.salle(s)["rect"]
    sols = [o["rect"] for o in monde.d["objects"] if o["type"] in ("solid", "door", "power_gate")]
    dangers = [o["rect"] for o in monde.d["objects"] if o["type"] in ("spikes", "enemy", "liquid", "damage_zone", "trigger", "laser", "combat_zone")]
    libres = []
    for x in range(int(X) + 40, int(X + W) - 40, T):  # le sol libre le plus au milieu : hors des murs, des pics, des créatures
        for y in range(int(Y + H), int(Y) + 96, -T):
            if any(touche([x - 5, y, 10, 2], r) for r in sols) and not any(touche([x - 5, y - 22, 10, 22], r) for r in sols) \
                    and not any(touche([x - 60, y - 40, 120, 40], r) for r in dangers):
                libres.append((x, y))
                break
    if not libres:
        raise ValueError("aucun sol sûr où poser Nova dans %s" % s)
    px, py = min(libres, key=lambda p: abs(p[0] - X - W / 2))
    for o in monde.d["objects"]:
        x, y, w, h = o["rect"]
        if o["type"] == "player_start":
            o["rect"] = [px - 5, py - 22, 10, 22]
        elif o["type"] == "camera_zone" and X <= x + w / 2 < X + W and Y <= y + h / 2 < Y + H:
            o["props"]["zoom"], o["rect"] = 270 / H, [X, Y, W, H]
    png = os.path.abspath(png)
    with bac(d) as b:
        os.unlink(os.path.join(b, "data", "outremonde"))
        shutil.copytree(os.path.join(d, "data", "outremonde"), os.path.join(b, "data", "outremonde"))
        # Le fichier qui tient la salle (étape 5), ouvert par le jeu comme le premier : un seul fichier, sous sa limite.
        ecrire(os.path.join(b, CADRE), next(f for f in monde.fichiers if any(r["id"] == s for r in f["metadata"]["outremonde"]["rooms"])))
        p = lancer(d, b, "CosmicPlatformer", "--headless", "--outremonde", "--width", int(W), "--height", int(H), "--frames", 305,
                   "--shot", "300:" + os.path.join(b, "photo.png"))
        sortie = p.communicate(timeout=600)[0]
        if not os.path.isfile(os.path.join(b, "photo.png")):
            raise RuntimeError("pas d'image : " + sortie[-600:])
        shutil.copy(os.path.join(b, "photo.png"), png)
    print("%s : la salle %s, Nova en (%d, %d) tuiles" % (png, s, (px - X) // T, (py - Y) // T))


def essai(d):
    versions(d)
    monde, echecs, t0 = Monde(d), 0, time.time()

    def controle(quoi, attendu, eu, detail):
        nonlocal echecs
        echecs += attendu != eu
        print("%-6s %-62s %s" % ("ok" if attendu == eu else "ÉCHEC", quoi, detail), flush=True)

    for s, a, b in (("r1_1", "O0", "E0"), ("r3_3", "B0", "H0")):
        r = solveur(d, monde.niveau(s, a, b), "ANY_PERCENT", 1)
        controle("salle livrée %s, %s → %s : trouvé" % (s, a, b), True, r["trouve"], "%.0f s, %s" % (r["duree"], r["dit"]))
    r = solveur(d, micro(d, "chrono"), "HUNDRED_PERCENT", 1)
    controle("micro-salle possible (levier à chrono dans le dos) : trouvé", True, r["trouve"], "%.0f s, %s" % (r["duree"], r["dit"]))
    r = solveur(d, micro(d, "chrono_impossible"), "HUNDRED_PERCENT", 0.3)
    controle("micro-salle impossible (chrono d'une seconde) : pas trouvé", False, r["trouve"], "%.0f s, %s" % (r["duree"], r["dit"]))
    for nom, attendu in (("porte", False), ("chrono", True)):
        pris = acces(d, micro(d, nom))[0]
        controle("accès, %s : %s" % (("porte sans rien pour l'ouvrir", "HORS D'ATTEINTE") if not attendu else ("levier devant sa porte", "atteint")),
                 attendu, "arrivee_" in pris, "sortie atteinte" if "arrivee_" in pris else "sortie HORS D'ATTEINTE")
    bouches = [s for s in monde.salles if monde.mures(s)]
    controle("monde livré : aucun passage bouché", [], bouches, "%d salles" % len(monde.salles))
    x, y, w, h = monde.salle("r1_1")["rect"]
    monde.d["objects"].append({"id": "mur", "type": "solid", "rect": [x + w, y, 2 * T, h]})
    controle("passage est de r1_1 muré : vu", True, bool(monde.mures("r1_1")), " ; ".join(monde.mures("r1_1")))
    print("%s en %.0f s" % ("L'outil marche" if not echecs else "%d ÉCHECS" % echecs, time.time() - t0))
    return echecs > 0


# ---------------------------------------------------------------------------------------------------------------------

def niveau_lu(d, n):
    p = n if n.endswith(".json") else os.path.join(d, "data", "levels", n + ".json")
    if not os.path.isfile(p):
        raise ValueError("niveau inconnu : %s" % p)
    return lire(p)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="quoi", required=True, metavar="commande")
    cmd = {q: sp.add_parser(q) for q in ("arbre", "salle", "prouve", "acces", "photo", "tout", "essai")}
    for c in cmd.values():
        c.add_argument("dossier")
    for q in ("arbre", "essai"):
        cmd[q].add_argument("--bin", default=os.path.join(DEPOT, "build", "bin"))
    for q in ("salle", "acces"):
        cmd[q].add_argument("--pouvoirs", default="")
    for q in ("salle", "photo"):
        cmd[q].add_argument("salle")
    for q in ("prouve", "tout"):
        cmd[q].add_argument("--budget", type=float, default=2.0)
    c = cmd["salle"].add_argument
    c("depart", nargs="?"), c("arrivee", nargs="?"), c("--etapes", default=""), c("--remplace", type=json.loads, default=[])
    c("--marge", type=float, default=1.0), c("--id")
    cmd["prouve"].add_argument("niveau"), cmd["prouve"].add_argument("mode", nargs="?", choices=MODES, default="ANY_PERCENT")
    cmd["acces"].add_argument("niveau", nargs="+")
    cmd["photo"].add_argument("image")
    c = cmd["tout"].add_argument
    c("--preuves"), c("--salles", default=""), c("--fils", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    c("--acces-seul", action="store_true", help="sans le solveur : les contrôles d'accès seuls (rapides), toutes les salles")
    a = ap.parse_args()
    if a.quoi == "arbre":
        arbre(a.dossier, a.bin)
        return versions(os.path.abspath(a.dossier))
    if a.quoi == "essai" and not (os.path.isdir(a.dossier) and os.listdir(a.dossier)):
        arbre(a.dossier, a.bin)
    d = ouvrir(a.dossier)
    if a.quoi == "essai":
        return essai(d)
    if a.quoi == "tout":
        return tout(d, a.preuves, liste(a.salles), a.fils, a.budget, not a.acces_seul)
    if a.quoi == "photo":
        return photo(d, a.salle, a.image)
    if a.quoi == "salle":
        monde = Monde(d)
        if not a.arrivee:
            X, Y = monde.salle(a.salle)["rect"][:2]
            for k, (x, y, w, h) in monde.passages(a.salle).items():
                pw = monde.pouvoirs_du_passage(a.salle, k)
                print("%s  tuiles x %d, y %d, %d x %d%s" % (k, (x - X) // T, (y - Y) // T, w // T, h // T, "  (mur de cristal : %s)" % ", ".join(pw) if pw else ""))
            return
        if a.id and not re.fullmatch(r"\w+", a.id):  # un nom, pas un chemin : rien ne sort du dossier
            raise ValueError("--id : des lettres, des chiffres et « _ » seulement")
        nom = a.id or "salle_" + re.sub(r"\W", "_", "_".join((a.salle.replace("-", "m"), a.depart, a.arrivee)))
        lv = monde.niveau(a.salle, a.depart, a.arrivee, nom, liste(a.pouvoirs), liste(a.etapes), a.remplace, a.marge)
        ecrire(os.path.join(d, "data", "levels", nom + ".json"), lv)
        print("%s : %d objets, %s%s" % (nom, len(lv["objects"]), os.path.join(d, "data", "levels", nom + ".json"), " (à prouver en HUNDRED_PERCENT)" if a.etapes else ""))
        return
    if a.quoi == "prouve":
        versions(d)
        r = solveur(d, niveau_lu(d, a.niveau), a.mode, a.budget)
        print("%s %s : %s en %.0f s ; %s" % (a.niveau, a.mode, "trouvé" if r["trouve"] else "pas trouvé (cela ne prouve pas l'impossible)", r["duree"], r["dit"]))
        return not r["trouve"]
    faute = False
    for n in a.niveau:
        pris, _, perdus, ordre = acces(d, niveau_lu(d, n), liste(a.pouvoirs))
        faute |= bool(perdus)
        print("%s : %s%s" % (n, "HORS D'ATTEINTE : %d" % len(perdus) if perdus else "tout est atteint", "".join("\n    " + o for o in ordre)))
        print("".join("    atteint : %s\n" % i for i in sorted(pris)) + "".join(
            "    HORS D'ATTEINTE : %s %s, tuile (%d, %d)\n" % (o["type"], o["id"], o["rect"][0] // T, o["rect"][1] // T) for o in perdus), end="")
    return faute


if __name__ == "__main__":
    try:
        sys.exit(1 if main() else 0)
    except (ValueError, RuntimeError, subprocess.TimeoutExpired) as e:
        sys.exit(str(e))
    except (OSError, KeyError, TypeError, AttributeError) as e:  # un fichier qui manque, un niveau ou un objet mal formé
        sys.exit("%s : %s" % (type(e).__name__, e))
