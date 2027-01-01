"""Les Conduits (rangées CONDUITS et plus ; antre « collecteur », Le Ver des conduits, qui donne la Foreuse).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

Les types de salles des Conduits sont au catalogue (outremonde_salles.py : le dédale des tuyaux, la longue mèche, les
lueurs perdues, l'eau à régler, le contre-courant, la piste d'élan, et ceux que la région partage avec les Racines). Le
tirage du catalogue ne passe pas par les régions qui ont leur module : chaque salle le fait ici, par un tirage à elle
(son nom), et le catalogue juge chaque essai avec ses propres règles (K.fiche) ; aucun ne tient, c'est une salle de fer :
  tuyauterie  des piliers de fer au sol, des éclats dessus, des tuyaux en étages jusqu'en haut ;
  soufflerie  des bouches de vent au ras du sol (le vent pousse, il ne tue pas), des tuyaux par-dessus ;
  tapis       des tapis roulants au sol, dans les deux sens, des tuyaux au-dessus ;
  vannes      une paire de tuyaux du sol à une corniche haute (Bas sur la bouche), des éclats là-haut.
Le plan, sur le chemin de l'entrée (la salle du bas de la couture, une halte) à l'antre : la tablette de la Ruée
aérienne au début, celle de la Lame boomerang dans la salle d'avant l'antre ; trois coffres de bois hors du chemin, leurs
clés de bronze sur le chemin, avant eux. Les salles du plan, l'entrée et les haltes restent des salles de fer.
Les créatures du bestiaire des Conduits (docs/OUTREMONDE.md, « Les Conduits ») : dans les salles de fer, et dans les salles
typées à la place de celles des Racines (outremonde_salles.combat_aux_conduits : un avaloir au plus).
"""
import copy
import json
import os
import random
import sys

from levelkit import ROOT, enemy_size

import outremonde_formes

ID = "conduits"
OUVERTE = True  # True at the release that opens the region (outremonde.py --ouvrir conduits to try it before)
# Its rows of the grid, from its first row (outremonde.py: CONDUITS), 23 columns, the letters of GRID. 42 rooms, the den of
# Le Ver des conduits (V) at the end, by a door on its side.
GRILLE = [
    ".....RaaRRbbRRccR......",
    ".....dRe..RRffRgR......",
    ".....dRe.RhhRR.gR......",
    "......RRiiR.RjjR.......",
    "......RkRRllRRV........",
    "......RkR...RR.........",
]

FER, TUYAU = "conduit_iron", "conduit_pipe"
BLEU = "#8fb4ff"
VAPEUR = "#cfe0ff"
BOIS = [[["eclat", 20]], [["fiole", 1], ["eclat", 10]], [["bombe", 2], ["piece", 1]]]  # the three chests, from the entry on
RUEE = "La Ruée aérienne : un Dash de plus avant de toucher le sol. Deux Dash de suite au-dessus du vide."
LAME = "La Lame boomerang : elle frappe à l'aller et au retour. Ce qui se cache derrière un coude ne lui échappe plus."
GENRES = ("tuyauterie", "soufflerie", "tapis", "vannes")

outremonde_formes.GARDIENS.setdefault("collecteur", "foreuse")  # Le Ver des conduits gives the Foreuse (the den's « forme »)

# The catalogue's types of the region, as they are written (outremonde_salles.py), the region's own first. Left out: the
# champion and the pack (their creatures are stand-ins), the stall, the great landmark (the hollow tree of the Racines),
# the den (laid here), the course of the Boule (Les Sables creux).
TYPES_ICI = ("dedale_tuyaux", "contre_courant", "piste_elan", "longue_meche", "lueurs_perdues", "eau_a_regler",
             "sol_interdit", "porte_qui_se_referme", "danger_aux_trousses", "grand_puits", "mur_qui_ment", "portes_en_bascule",
             "constellation", "caisse_porteuse", "tresor_sous_verre", "trois_grilles", "passage_retour", "butin_piege",
             "pas_un_bruit", "tenir_bon")
PROPRES = TYPES_ICI[:6]
# The creatures of the Racines a type names, and those of the Conduits in their place (by the way they move).
SOL = ("fuitard", "rivetin", "grenaillon", "cornevent")
AIR = ("girovanne", "cymbalune")
# 2.249: the twelve creatures more of the Conduits (tools/contentgen/outremonde_conduits_faune.py). They take the place of one
# creature in two of the same way of moving (a draw of their own, by room and place: no creature moves, none is added).
SOL_2 = ("clapette", "soudeuse", "boulonne", "tartrier", "rouillard", "jointier")
AIR_2 = ("vaporine", "fusiblette", "suintelle", "ailette", "manchonne")
FIXES_2 = ("purgeoir",)


def _espece(R, kind, x, y):
    """2.249: the species laid at (x, y) in R: one of SOL_2 in the place of one of SOL (AIR_2, FIXES_2 likewise), one time in two."""
    nouvelles = SOL_2 if kind in SOL else AIR_2 if kind in AIR else FIXES_2 if kind == "lichevent" else ()
    if not nouvelles:
        return kind
    rng = random.Random("outremonde conduits 2249 %s %s %s %s" % (R.id, kind, x, y))
    return rng.choice(nouvelles) if rng.random() < 0.5 else kind


def _pose_espece(pose, L, R, kind, x, y, *a, **k):
    """Lays the species of _espece in the place of `kind`, in the box `kind` had (the same feet: the game lays a creature by its
    feet, its size is its definition's): the passes after (the creatures of the discovery, the ambushes, garnir) find the room
    as it was delivered."""
    n = len(L.data["objects"])
    out = pose(_espece(R, kind, x, y), x, y, *a, **k)
    if len(L.data["objects"]) > n and L.data["objects"][n]["type"] == "enemy" and L.data["objects"][n]["props"]["enemy"] != kind:
        o = L.data["objects"][n]
        w, h = enemy_size(kind)
        fx, fy = o["rect"][0] + o["rect"][2] / 2, o["rect"][1] + o["rect"][3]
        o["rect"] = [float(fx - w / 2), float(fy - h), w, h]
    return out

_genre = {}  # room -> its kind (a neighbour is never of the same)
_types = {}  # room -> the type of the catalogue it took (None: a room of iron)


# ----------------------------------------------------------------------------------------------------------- the plan
def _rng(R, quoi=""):
    return random.Random("outremonde conduits %s %s" % (R.id, quoi))


def _salles(G):
    """The rooms of its own grid (800 salles par région: those of its suite, G.bande_neuve, have their own progression)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    return sorted((r for r in G.rooms if G.region(r) == ID and not neuve(r)), key=lambda r: (G.depth.get(r, 0), r))


def _chemin(G):
    """The rooms from the entry (the room below the couture) to the den, in order."""
    out, r = [], "collecteur"
    while r and G.region(r) == ID:
        out.append(r)
        r = G.parent.get(r)
    return out[::-1]


def _plan(G):
    """Where the tablets, the chests and their keys go: from the tree alone."""
    ch = _chemin(G)
    route = ch[:-1]  # the den aside
    ruee = route[max(1, min(len(route) - 2, round(len(ch) * 0.2)))]
    lame = route[-1]
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises]
    neuve = getattr(G, "bande_neuve", lambda r: False)
    fond = [r for r in hors if not [c for c in G.children.get(r, ()) if not neuve(c)]]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(BOIS)]
    cles = [r for r in route[1:] if r not in (ruee, lame)]
    cles = (cles + [r for r in hors if r not in coffres + cles])[:len(coffres)]
    if hasattr(G, "progression_bande"):  # 800 salles par région: its suite's chests and keys
        bande = G.progression_bande(ID)
        coffres, cles = coffres + bande["coffres"], cles + bande["cles"]
    return {"chemin": ch, "ruee": ruee, "lame": lame, "coffres": coffres, "cles": cles}


# -------------------------------------------------------------------------------------------------------- the tools
def _sol(R, x0, x1, y):
    """A place to stand (creatures, peupler)."""
    R.conduits_sols.append((x0, x1, y))


def _place(R, w, h=6, marge=3, rng=None):
    """Floor columns [x, x + w) free `h` tiles up and `marge` beside: the one nearest the middle, or drawn."""
    xs = [x for x in range(R.X0 + 2, R.x1 - w - 2) if R.free(x - marge, R.F - h, x + w + marge, R.F)]
    if not xs:
        return None
    mid = (R.X0 + R.x1) / 2
    return rng.choice(xs) if rng else min(xs, key=lambda x: abs(x + w / 2 - mid))


def _travees(R, haut, mini=1):
    """The longest runs of floor columns free `haut` tiles up: [(a, b)], `mini` long at least."""
    out, a = [], None
    for x in range(R.X0, R.x1 + 1):
        if x < R.x1 and R.free(x, R.F - haut, x + 1, R.F):
            a = x if a is None else a
        elif a is not None:
            if x - a >= mini:
                out.append((a, x))
            a = None
    return out


def _preuves(R, G, buts=()):
    """The runs the solver must find: from each passage of the room to each other one (the crossings), and to each of
    `buts` (ids)."""
    R.noms = G.K.passages(R)
    noms = sorted(R.noms)
    for p in noms:
        for q in noms:
            if q != p:
                G.K.preuve(R, "la traversée de %s à %s" % (p, q), p, q)
        for i in buts:
            G.K.preuve(R, "le trésor depuis %s" % p, p, i)
        if len(noms) == 1:  # a dead end: its far floor
            T, loin = G.T, abs(R.noms[p][0] - R.X0) > abs(R.noms[p][0] - R.x1)
            murs = [o["rect"] for o in G.L.data["objects"] if o["type"] == "solid" and o["props"].get("collision", True)
                    and o["rect"][1] < R.F * T and o["rect"][1] + o["rect"][3] > (R.F - 3) * T]
            libre = lambda x: not any(r[0] < (x + 1) * T and x * T < r[0] + r[2] for r in murs)
            xs = [x for x in (range(R.X0 + 3, R.x1 - 3) if loin else range(R.x1 - 4, R.X0 + 2, -1)) if libre(x) and libre(x + 1)]
            fond = (xs[0] + 1, R.F)
            G.K.preuve(R, "le fond de la salle depuis %s" % p, p, fond)


def _tablette(R, G, power, text):
    L, F = G.L, R.F
    x = _place(R, 12, 9, 2)
    assert x is not None, "%s : pas de place pour la tablette" % R.id
    L.solid(x + 3, F - 2, x + 9, F, FER)
    t = L.power(x + 6, F - 3.5, power, text)
    L.light(x + 6, F - 5, "#ffd98a", 150, 0.12)
    R.take(x - 1, F - 9, x + 13, F)
    _sol(R, x + 3, x + 9, F - 2)
    return t


def _coffre(R, G, butin):
    L, F = G.L, R.F
    x = _place(R, 4, 5, 3)
    assert x is not None, "%s : pas de place pour le coffre" % R.id
    c = L.obj("om_coffre", [x * G.T + 16, F * G.T - 32, 32, 32], props={"sorte": "bois", "butin": butin})
    L.light(x + 2, F - 2, BLEU, 60, 0.1)
    R.take(x - 1, F - 5, x + 5, F)
    return c


def _cle(R, G):
    L, F = G.L, R.F
    x = _place(R, 3, 5, 2)
    assert x is not None, "%s : pas de place pour la clé" % R.id
    k = L.obj("om_objet", [x * G.T + 24, F * G.T - 28, 16, 16], props={"objet": "clebronze", "n": 1})
    R.take(x - 1, F - 5, x + 4, F)
    return k


def _ambiance(R, G, rng):
    L = G.L
    L.emitter(R.X0, R.Y0, R.x1, R.F, "steam_puff", 0.4)
    for _ in range(R.cases[0] * R.cases[1] + 1):
        L.light(rng.uniform(R.X0 + 6, R.x1 - 6), rng.uniform(R.Y0 + 6, R.F - 8), BLEU, 130, 0.12)


# ------------------------------------------------------------------------------------------------- the catalogue
def _conduite(K, R):
    """While a type of the catalogue lays a room of the Conduits: their iron and their pipes, their creatures in the place
    of those of the Racines (one avaloir at most: their pulls add up), the pipes of the maze drawn in iron."""
    import outremonde_salles as S
    L, pose, avaloirs = K.L, K.L.enemy, []
    rng = random.Random("outremonde conduits faune " + R.id)

    def sorte_de(sorte):
        if sorte in SOL + AIR + SOL_2 + AIR_2 + FIXES_2 + ("avaloir", "lichevent"):
            return sorte
        if sorte in S.COMBAT_CONDUITS:
            return S.COMBAT_CONDUITS[sorte]
        try:
            with open(os.path.join(ROOT, "data", "enemies", sorte + ".json"), encoding="utf-8") as f:
                e = json.load(f)
        except OSError:
            return sorte
        if e.get("outremonde") != "racines":
            return sorte
        if e.get("flying"):
            return rng.choice(AIR)
        if e.get("movement") == "stationary":
            return "lichevent"
        return rng.choice(SOL)

    def enemy(sorte, *a, **k):
        sorte = sorte_de(sorte)
        if sorte == "avaloir":
            sorte = "fuitard" if avaloirs else sorte
            avaloirs.append(sorte)
        return _pose_espece(pose, L, R, sorte, *a, **k)
    avant = K.ROCK, K.BRANCH, S._DEDALE_TUYAUX_METAL
    K.ROCK, K.BRANCH, S._DEDALE_TUYAUX_METAL = FER, TUYAU, FER
    L.enemy = enemy
    return avant


def _rendre(K, avant):
    import outremonde_salles as S
    K.ROCK, K.BRANCH, S._DEDALE_TUYAUX_METAL = avant
    del K.L.enemy  # the class's own


# 2.248: the nine bosses of the Conduits (tools/contentgen/outremonde_conduits_boss.py): the champion (La Vanne-Mère, at last
# in the place of the stand-in), three more champions and five lords of the place, each in its arena (outremonde_salles.py,
# CHAMPION, CHAMPIONS, SEIGNEURS, « conduits »). The region was delivered before them, and what is delivered never moves: their
# rooms are plain rooms of one cell as delivered (no type of the catalogue took them), where no nook and no mechanism was
# delivered (outremonde_secrets_livres.txt, outremonde_mecaniques_livres.txt), spread from the top of the region to its bottom.
# Built in the order of BOSS as the rooms of SALLES_BOSS come (a room the rules or its arena refuse stays as it was), in the
# world's own building only (outremonde_secrets.cachees has run; the rooms laid « à blanc » before, outremonde.py a_blanc, are as
# delivered). Each is first laid as it was delivered, then taken back (batir, _comme_livree): it keeps for its neighbours the
# kind it had (GENRES: theirs is drawn unlike it) and its shards in their places (their names are their places: the saves
# name them). The rules of the catalogue of the other rooms do not see them (_sans_boss): no room draws another type for them.
BOSS = (("champion", 1), ("seigneur", 1), ("champion", 2), ("seigneur", 2), ("champion", 3), ("seigneur", 3), ("champion", 4),
        ("seigneur", 4), ("seigneur", 5))
SALLES_BOSS = ("r-2_355", "r1_358", "r-9_367", "r-4_375", "r2_380", "r-6_383", "r-2_385", "r-9_392", "r-2_396", "r-5_400",
               "r-9_407", "r7_410", "r2_400", "r9_398", "r3_407", "r7_407", "r3_408", "r9_412")  # in build order, the first 9 that
# take their arena get the bosses: the others refuse it (no room for it, or the catalogue's rules) or come after
_boss = {}  # (type, variante) -> the room that holds it
_comme_livree = set()  # the rooms of SALLES_BOSS being laid as they were delivered (batir)


def _sans_boss(K):
    """The rules of the catalogue (K.interdit) judge a room without the arenas of the bosses around it (they are judged with all)."""
    if getattr(K, "_conduits_boss", False):
        return
    interdit = K.interdit

    def sans(R, f):
        tenues = {r for r in _boss.values() if r != R.id and K.rooms[r].fiche}
        if not tenues:
            return interdit(R, f)
        gardees = {r: K.rooms[r].fiche for r in tenues}
        for r in tenues:
            K.rooms[r].fiche = None
        try:
            return interdit(R, f)
        finally:
            for r, fiche in gardees.items():
                K.rooms[r].fiche = fiche
    K.interdit, K._conduits_boss = sans, True


def _essai(K, R, nom, v):
    """Builds the type `nom`, variant v, in R with the Conduits' iron; False (all as before) if the catalogue refuses it."""
    import outremonde_salles as S
    L, t = K.L, S.TYPES[nom]
    raison = K.interdit(R, {"type": nom, "variante": v})
    if raison:
        K.refus[nom, raison] += 1
        return False
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    K.essai = nom, v
    garde = _conduite(K, R)
    try:
        if nom == "butin_piege":
            S.combat_aux_conduits(K, R, t.batir, nom, v)
        else:
            t.batir(K, R, v)
        if not R.fiche:
            raise S.Impossible("pas de fiche")
    except S.Impossible as e:
        _rendre(K, garde)
        (L._next, L._ev, R.__dict__), etat = avant
        del objets[n0:], evenements[e0:]
        random.setstate(etat)
        K.refus[nom, str(e)] += 1
        return False
    _rendre(K, garde)
    R.objets, R.evenements = objets[n0:], evenements[e0:]  # what K.verifier reads
    return True


def _typer(R, G):
    """A type of the catalogue for this room, by a draw of its own; None, all as before, if none fits."""
    import outremonde_salles as S
    L, K = G.L, G.K
    _sans_boss(K)
    if R.id in _comme_livree:  # a plain room as delivered (SALLES_BOSS: no type took it)
        return None
    if R.id in SALLES_BOSS and hasattr(G, "_cachees_compte"):  # 2.248: the boss of this room (laid again: the same), else the first of BOSS to come
        for b in sorted((b for b in BOSS if _boss.get(b, R.id) == R.id), key=lambda b: (_boss.get(b) != R.id, BOSS.index(b))):
            if _essai(K, R, *b):
                if b not in _boss:
                    print("conduits : %s %d dans %s (%d/%d)" % (b[0], b[1], R.id, len(_boss) + 1, len(BOSS)))
                _boss[b] = R.id
                return b[0]
            if _boss.get(b) == R.id:
                sys.exit("conduits : %s %d ne se rebâtit pas dans %s. Rien n'a été écrit." % (b[0], b[1], R.id))
        return None
    cases = dict(zip(("large", "haute"), R.cases))
    hasard = lambda *q: random.Random("outremonde conduits type " + " ".join(map(str, (R.id, *q)))).random()
    noms = [n for n in TYPES_ICI if n in S.TYPES and n in S.PREVUS[ID] and cases.get(S.TYPES[n].forme, 2) >= 2]
    poids = {n: S.FREQUENCE[S.FICHES[n]["frequence"]] * (3 if n in PROPRES else 1) for n in noms}
    noms = sorted((n for n in noms if poids[n]), key=lambda n: hasard(n) ** (1 / poids[n]), reverse=True)
    for nom in noms:
        t = S.TYPES[nom]
        premiere = S.PREMIERE.get(nom, 1)
        variantes = sorted((v for v, d in enumerate(t.depuis, 1) if d), key=lambda v: (v != premiere, hasard(nom, v)))
        for v in variantes:
            raison = K.interdit(R, {"type": nom, "variante": v})
            if raison:
                K.refus[nom, raison] += 1
                continue
            objets, evenements = L.data["objects"], L.data["events"]
            n0, e0 = len(objets), len(evenements)
            avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
            K.essai = nom, v
            garde = _conduite(K, R)
            try:
                if nom == "butin_piege":
                    S.combat_aux_conduits(K, R, t.batir, nom, v)
                else:
                    t.batir(K, R, v)
                if not R.fiche:
                    raise S.Impossible("pas de fiche")
            except S.Impossible as e:
                _rendre(K, garde)
                (L._next, L._ev, R.__dict__), etat = avant
                del objets[n0:], evenements[e0:]
                random.setstate(etat)
                K.refus[nom, str(e)] += 1
                continue
            _rendre(K, garde)
            R.objets, R.evenements = objets[n0:], evenements[e0:]  # what K.verifier reads
            return nom
    return None


# ------------------------------------------------------------------------------------------------------- the kinds
def _piliers(R, G, rng):
    """Pillars of iron on the floor, 2 to 6 tiles high, shards on some; a hop from one to the next."""
    L, F = G.L, R.F
    for a, b in _travees(R, 10, 10):
        x = a + rng.randint(2, 4)
        while True:
            w, h = rng.randint(3, 6), rng.choice((2, 3, 4, 4, 5))
            if x + w > b - 2:
                break
            L.solid(x, F - h, x + w, F, FER)
            R.take(x - 1, F - h - 4, x + w + 1, F)
            _sol(R, x, x + w, F - h)
            if rng.random() < 0.6:
                G.shards_over(x, x + w, F - h - 1.5, min(3, w - 1))
            x += w + rng.randint(4, 8)


def _soufflerie(R, G, rng):
    """Vents of wind along the floor: each stretch blows one way (80 px/s: one walks against it, slowly), a pillar of
    iron at its end where the wind stops; shards in the wind."""
    L, F = G.L, R.F
    for a, b in _travees(R, 8, 14):
        x = a + 2
        while x + 12 <= b - 2:
            w = min(b - 2 - x, rng.randint(10, 16))
            sens = rng.choice(("left", "right"))
            L.current(x, F - 4, x + w, F, sens, 80)
            R.take(x, F - 5, x + w, F)
            G.shards_over(x + 2, x + w - 2, F - 1.5, 3)
            _sol(R, x, x + w, F)
            x += w + rng.randint(3, 6)


def _tapis(R, G, rng):
    """Conveyors along the floor, one way then the other (they move, never harm)."""
    L, F = G.L, R.F
    for a, b in _travees(R, 8, 12):
        x, s = a + 2, rng.choice((-1, 1))
        while x + 8 <= b - 2:
            w = min(b - 2 - x, rng.randint(8, 14))
            L.conveyor(x, x + w, F, s * rng.choice((50, 60, 70)))
            R.take(x, F - 4, x + w, F)
            _sol(R, x, x + w, F)
            if rng.random() < 0.5:
                G.shards_over(x + 1, x + w - 1, F - 1.5, 2)
            x, s = x + w + rng.randint(2, 5), -s


def _vannes(R, G, rng):
    """A pair of pipes: from the floor up to a ledge of iron high in the room (Down on a mouth), shards up there; and the
    ledge is reached by the pipes, or by the tiers of pipes for those who climb."""
    L, F, T = G.L, R.F, G.T
    x = _place(R, 4, 8, 2, rng)
    if x is None:
        return _piliers(R, G, rng)
    hy = max(R.Y0 + 6, F - 22)
    cotes = [c for c in range(R.X0 + 3, R.x1 - 12) if abs(c - x) >= 14 and R.free(c - 1, hy - 5, c + 11, hy + 1)]
    if not cotes:
        return _piliers(R, G, rng)
    c = rng.choice(cotes)
    L.solid(c, hy, c + 10, hy + 1, FER)
    R.take(c - 1, hy - 5, c + 11, hy + 1)
    a = L.obj("pipe", [(x + 1) * T, (F - 2) * T, 2 * T, 2 * T], props={"link": ""})
    b = L.obj("pipe", [(c + 1) * T, (hy - 2) * T, 2 * T, 2 * T], props={"link": a})
    next(o for o in L.data["objects"] if o["id"] == a)["props"]["link"] = b
    R.take(x - 1, F - 6, x + 5, F)
    G.shards_over(c + 4, c + 9, hy - 1.5, 4)
    L.light(c + 5, hy - 3, BLEU, 70, 0.1)
    _sol(R, c, c + 10, hy)


GENRE = {"tuyauterie": _piliers, "soufflerie": _soufflerie, "tapis": _tapis, "vannes": _vannes}


# ------------------------------------------------------------------------------------------------------------- build
def batir(R, G):
    if R.id not in SALLES_BOSS or not hasattr(G, "_cachees_compte"):
        return _batir(R, G)
    # 2.248: a room of SALLES_BOSS in the world's own building: laid first as delivered, what it holds noted, then taken back.
    L = G.L
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    _comme_livree.add(R.id)
    try:
        _batir(R, G)
    finally:
        _comme_livree.discard(R.id)
    eclats = [copy.deepcopy(o) for o in objets[n0:] if o["type"] == "shard"]
    genre = _genre.get(R.id)
    (L._next, L._ev, R.__dict__), etat = avant
    del objets[n0:], evenements[e0:]
    random.setstate(etat)
    _batir(R, G)
    if _types.get(R.id):  # its arena: its shards where they were, the kind it was for its neighbours
        for o in eclats:
            L.obj("shard", o["rect"], o["layer"], o.get("props"))
        _genre[R.id] = genre


def _batir(R, G):
    R.conduits_sols = []
    plan = _plan(G)
    rng = _rng(R)
    gardes = []
    if R.id in plan["coffres"]:
        gardes.append(_coffre(R, G, BOIS[plan["coffres"].index(R.id) % len(BOIS)]))
    if R.id in plan["cles"]:
        gardes.append(_cle(R, G))
    if R.id == plan["ruee"]:
        gardes.append(_tablette(R, G, "air_dash", RUEE))
    if R.id == plan["lame"]:
        gardes.append(_tablette(R, G, "boomerang", LAME))
    _types[R.id] = None
    if not gardes and R.id not in G.balises and R.id != plan["chemin"][0]:
        _types[R.id] = _typer(R, G)
        if _types[R.id]:
            _genre[R.id] = _types[R.id]
            return
    _ambiance(R, G, rng)
    if R.id == plan["chemin"][0]:  # the entry: a halte, a few pillars, nothing that bites
        _genre[R.id] = "entree"
        _piliers(R, G, rng)
    elif R.id == plan["ruee"]:  # its lesson: two ledges far apart over the floor, shards between (two Dash in the air)
        _genre[R.id] = "lecon"
        y = R.F - 9
        for x0 in (R.X0 + 4, R.x1 - 12):
            if R.free(x0 - 1, y - 4, x0 + 9, y + 1):
                G.L.solid(x0, y, x0 + 8, y + 1, FER)
                R.take(x0 - 1, y - 4, x0 + 9, y + 1)
                _sol(R, x0, x0 + 8, y)
        G.shards_over((R.X0 + R.x1) / 2 - 6, (R.X0 + R.x1) / 2 + 6, y - 1.5, 5)
    else:
        voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
        choix = [g for g in GENRES if g not in voisins] or list(GENRES)
        genre = choix[rng.randrange(len(choix))]
        _genre[R.id] = genre
        GENRE[genre](R, G, rng)
    # Upward: tiers of pipes (the double jump), shards on some.
    made = G.tiers(R)
    for x0, x1, y in rng.sample(made, min(len(made), 2 + R.cases[1])):
        G.shards_over(x0, x1, y - 1.5, min(3, x1 - x0 - 1))
        _sol(R, x0, x1, y)
    _preuves(R, G, [i for i in gardes if i])


# ------------------------------------------------------------------------------------------------------- creatures
def peupler(R, G, m):
    """3 to 9 creatures by the room's size, by draws of their own (nothing else moves), in the rooms of iron only (a room
    of the catalogue has those its type lays): on the floor and the pillars, the Lichévent rooted on the floor, the
    Avaloir (one, in a room of two cells or more, far from the passages) and the flyers in the air."""
    if _types.get(R.id) or m.get("type") or not hasattr(R, "conduits_sols"):
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde conduits peuple " + R.id)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 9)
    pris = []

    def loin(x, y):
        return all(abs(x - a) >= 5 or abs(y - b) >= 3 for a, b in pris)

    def pose(kind, x, y, patrol):
        if R.balise is not None and abs(x - R.balise) < patrol + 18:
            return False
        _pose_espece(L.enemy, L, R, kind, x, y, patrol_tiles=patrol, face_left=rng.random() < 0.5)
        pris.append((x, y))
        return True
    poses = 0
    dedans = lambda x: R.X0 + 8 <= x <= R.x1 - 8
    sols = [s for s in R.conduits_sols if s[1] - s[0] >= 3 and dedans((s[0] + s[1]) / 2)]
    sols += [(x, x + 6, F) for x in G.floor_spots(R, 6) if dedans(x + 3)][::4]
    au_sol = max(1, veut * 2 // 3)
    if R.cases[0] * R.cases[1] >= 2:
        xs = [x for x in G.floor_spots(R, 8) if R.X0 + 20 <= x <= R.x1 - 28]
        if xs and pose("avaloir", rng.choice(xs) + 4, F, 0):
            poses += 1
    for x0, x1, y in rng.sample(sols, len(sols)):
        if poses >= au_sol:
            break
        x = (x0 + x1) / 2
        if loin(x, y):
            kind = "lichevent" if y == F and rng.random() < 0.25 else rng.choice(SOL)
            if pose(kind, x, y, 0 if kind == "lichevent" else max(0, (x1 - x0 - 2) // 2)):
                poses += 1
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.F - 22, R.F - 8, 3) if R.free(x - 1, y - 2, x + 2, y + 1)]
    vols = 0
    for x, y in rng.sample(air, len(air)):
        if poses >= veut or vols >= max(1, veut // 3):
            break
        if loin(x, y) and pose(rng.choice(AIR), x, y, 3):
            poses += 1
            vols += 1
    return poses


# ------------------------------------------------------------------------------------------------------------ the den
def antre(R, G):
    """Le Ver des conduits in his gallery (the closed arena of the catalogue, docs/OUTREMONDE_SALLES.md « L'antre du
    Ver ») : the whole floor for his auger (a charge of 16 tiles), his purge (a beam sweeping upward) and his valves
    (columns rising from the floor); four footbridges to leave the floor, none over him. The crystal heart on the door's
    landing once he is beaten, and the Foreuse (the room's « forme », outremonde_formes.GARDIENS)."""
    L, F = G.L, R.F
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    s = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - s * 18
    boss = L.enemy("ver_conduits", hx, F, patrol_tiles=8, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 10, F - 10, hx + 10, F)
    for u, y in ((12, 5), (24, 9), (36, 5), (48, 9)):  # the footbridges: off the floor when the valves announce themselves
        x = near + s * u
        L.oneway(x - 3, x + 3, F - y, TUYAU)
        R.take(x - 4, F - y - 3, x + 4, F - y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/mycelia_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + s * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # his to give, on the door's landing: taken on the way out
    L.orb("health_orb", near + s * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "hint", "params": {
        "text": "Le Ver des conduits se love et ne bouge plus. Le cœur de cristal qu'il gardait est à toi, et la Foreuse "
                "aussi : change de forme dans la roue.", "duration": 5.0}}])
    R.noms = G.K.passages(R)
    for p in sorted(R.noms):  # as the catalogue's den is proved: the fight, then the heart
        G.K.preuve(R, "vaincre le Ver, puis le cœur, depuis " + p, p, heart, mode="NO_DEATH")
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, VAPEUR, 120, 0.15)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "steam_puff", 0.8)
