"""Les Galeries de poussière (rangées GALERIES et plus ; antre « metier », Le Tisseur de poussière, qui laisse un plan de
la base, caché jusqu'à son bossDefeated ; le « second nid » que nomme outremonde_tablettes.py n'a pas encore de meuble).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

Une branche facultative (outremonde_tablettes.FACULTATIVES), dans le noir : chaque salle est sombre (une zone d'ombre sur
toute la salle), la Lanterne (vendue par le Cartographe) éclaire autour de Nova ; des lichens froids marquent les
poutres de soie. Une salle de poussière tient d'un des genres ci-dessous (deux salles voisines n'ont jamais le même),
tirés par elle seule (son nom) : rien d'une autre salle ne la change.
  noir       le plus noir : presque rien ne se voit sans la Lanterne ; des tas de poussière au sol, des poutres de soie
             jusqu'en haut, chacune marquée d'un lichen froid, des éclats sur les plus hautes ;
  toiles     des toiles tendues au ras du sol entre des piliers de poussière (elles collent : Nova y avance lentement), des
             poutres de soie par-dessus, des éclats pris dans les toiles ;
  eboulis    des blocs de poussière tombés, un escalier de corniches qui s'effritent jusqu'à une poutre haute et ses éclats ;
  terrier    une chambre creusée sous la poussière, que seule la Foreuse ouvre (« forme_seule », comme les recoins des
             formes : la preuve d'accès la laisse de côté), des tas autour ;
  piliers    des piliers de poussière tassée, des poutres de soie de l'un à l'autre, des éclats en haut.
Partout : des poutres de soie (G.tiers) vers le haut de la salle, la poussière qui tombe.

L'entrée : la salle du bas de la couture (le tuyau qui descend de la région du dessus), une halte calme avec sa balise.
Le chemin, de l'entrée à l'antre : la tablette du Leurre holographique au milieu, avant le gardien, avec sa leçon (un
guetteur sur une poutre, deux tireurs aux deux bouts de la salle : le leurre posé d'un côté, on passe de l'autre).
Trois coffres de bois hors du chemin, leurs clés de bronze sur le chemin, avant eux.
Ses propres tirages (random.Random(« outremonde galeries » + salle)) : rien d'autre du monde ne bouge.
"""
import copy
import functools
import json
import os
import random

from levelkit import T, enemy_size

ID = "galeries"
OUVERTE = False  # True at the release that opens the region (outremonde.py --ouvrir galeries to try it before)
# 1er janvier, 800 salles par région: a band of about that many rooms under its grid (outremonde.py reads GRANDE once the region
# is drawn: --ouvrir galeries, then at its release), built by this module as any of its rooms (its kinds, creatures, bosses).
GRANDE = 760
# 1er janvier: the nine other bosses (tools/contentgen/outremonde_galeries_boss.py), each in the arena of its room type
# (outremonde_salles.champion and seigneur, entry « galeries »: the beast under its shell, three timed levers, the alcove),
# spread along the region, its band too.
BOSS = [("champion", 1), ("seigneur", 1), ("champion", 2), ("seigneur", 2), ("champion", 3), ("seigneur", 3),
        ("champion", 4), ("seigneur", 4), ("seigneur", 5)]
BOSS_ESSAIS = 60  # the rooms tried for each, in its stretch
# Its rows of the grid, from its first row (outremonde.py: GALERIES), 23 columns, the letters of GRID. 38 rooms, the den of
# Le Tisseur de poussière (W) at the end, by a door on its side.
GRILLE = [
    "......RaaRbbRccRddR....",
    ".......aaRbbRee.dd.....",
    ".....ffRggRhhhRiiRjj...",
    ".....ffR.kkRmm.iiRjj...",
    "......RnnkkRooRppR.....",
    ".......nn...RqqR.RWW...",
]

POUSSIERE, SOIE = "packed_dust", "silk_beam"
LUEUR = "#c8d0ff"     # the cold glow of the lichens
TIEDE = "#e6dccb"     # the pale light of the tablet, the chests
GENRES = ("noir", "toiles", "eboulis", "terrier", "piliers")
BOIS = [[["eclat", 20]], [["fiole", 1], ["eclat", 10]], [["bombe", 2], ["piece", 1]]]  # the three chests, from the entry on
LEURRE = ("Le Leurre holographique : pose une copie lumineuse de toi. Dans le noir, ce qui te chasse la suit : "
          "pose-la d'un côté, passe de l'autre.")
OMBRE, NOIR = 0.6, 0.88  # the darkness of a room, and of a room « noir »

_genre = {}  # room -> its kind (a neighbour is never of the same)
_ou = {}     # 1er janvier: boss (type, variant) -> its room, in this pass of the world
_vus = set()  # the rooms built in this pass
_candidats = {}


# ----------------------------------------------------------------------------------------------------------- the plan
def _rng(R, quoi=""):
    return random.Random("outremonde galeries %s %s" % (R.id, quoi))


def _salles(G):
    """The rooms of its own grid (800 salles par région: those of its band, G.bande_neuve, have their own progression)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    return sorted((r for r in G.rooms if G.region(r) == ID and not neuve(r)), key=lambda r: (G.depth.get(r, 0), r))


def _chemin(G):
    """The rooms from the entry (the room below the couture) to the den, in order."""
    out, r = [], "metier"
    while r and G.region(r) == ID:
        out.append(r)
        r = G.parent.get(r)
    return out[::-1]


def _plan(G):
    """Where the tablet, the chests and their keys go: from the tree alone."""
    ch = _chemin(G)
    route = ch[:-1]  # the den aside
    # The tablet in the middle of the way, in a room without a balise (a balise's room has no creature: the lesson needs three).
    sans = [i for i in range(1, len(route)) if route[i] not in G.balises] or list(range(1, len(route)))
    leurre = route[min(sans, key=lambda i: (abs(i - len(route) // 2), i))]
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises]
    neuve = getattr(G, "bande_neuve", lambda r: False)
    fond = [r for r in hors if not [c for c in G.children.get(r, ()) if not neuve(c)]]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(BOIS)]
    cles = [r for r in route[1:] if r != leurre]
    cles = (cles + [r for r in hors if r not in coffres + cles])[:len(coffres)]
    if hasattr(G, "progression_bande"):  # 800 salles par région: its band's chests and keys
        bande = G.progression_bande(ID)
        coffres, cles = coffres + bande["coffres"], cles + bande["cles"]
    plan = {"chemin": ch, "leurre": leurre, "coffres": coffres, "cles": cles}
    if _candidats.get("G") is not G:  # one world: its candidates once (this plan is asked again at every room)
        _candidats.update(G=G, boss=_boss_candidates(G, plan))
    plan["boss"] = _candidats["boss"]
    return plan


@functools.lru_cache(maxsize=1)
def _livrees():
    """The rooms something was delivered in since they were built (a mechanism, a hidden room or its host, a catch-up
    object, a carved passage of a form): an arena lays its room out again, so none of these ever holds one."""
    ici = os.path.dirname(os.path.abspath(__file__))
    lire = lambda nom: json.load(open(os.path.join(ici, nom), encoding="utf-8"))  # noqa: E731
    out = set(lire("outremonde_mecaniques_livres.txt")["salles"])
    out |= {o["salle"] for o in lire("outremonde_rattrapage_livres.txt")["objets"]}
    for c in lire("outremonde_cachees_livres.txt")["cachees"]:
        out |= {c["id"], c["hote"]}
    for x0, y0, x1, y1 in lire("outremonde_formes_livres.txt").get("carves", ()):
        for cx in range(x0 // 72, (x1 - 1) // 72 + 1):
            for cy in range(y0 // 40, (y1 - 1) // 40 + 1):
                out.add("r%d_%d" % (cx, cy))
    return out


def _boss_candidates(G, plan):
    """1er janvier, the nine bosses besides the Tisseur: {(type, variant): [rooms]}. The rooms of one cell of the whole
    region (its band too) that the plan keeps nothing in, by depth, cut in nine stretches from the entry to the far end:
    each boss its stretch, tried room after room in the order the rooms are built (the first one its arena fits in)."""
    pris = set(plan["chemin"]) | set(plan["coffres"]) | set(plan["cles"]) | {plan["leurre"]}
    cachees = getattr(G, "hidden", ())
    libres = [r for r in G.rooms if G.region(r) == ID and G.rooms[r].cases == (1, 1) and r not in pris and r not in G.balises
              and r not in cachees and not getattr(G.rooms[r], "couture", None) and r not in _livrees()]
    libres.sort(key=lambda r: (G.depth.get(r, 0), r))
    out = {}
    n = len(BOSS)
    for i, quoi in enumerate(BOSS):
        a, b = len(libres) * i // n, len(libres) * (i + 1) // n
        tranche = libres[a + (b - a) // 3:b] + libres[a:a + (b - a) // 3]  # from a third into its stretch (no two side by side)
        tranche += libres[b:b + (b - a)] if i + 1 < n else libres[max(0, a - (b - a)):a]  # and the next one, if none fits
        out[quoi] = sorted(tranche[:BOSS_ESSAIS], key=lambda r: (G.age.get(r, 0), G.depth.get(r, 0), r))
    return out


# -------------------------------------------------------------------------------------------------------- the tools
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


def _sol(R, x0, x1, y):
    """A place to stand (creatures, peupler)."""
    R.galeries_sols.append((x0, x1, y))


def _niche(R, rect, forme):
    """What only a form reaches: the proof of access leaves it aside (outremonde_preuve.py, « forme_seule »)."""
    x0, y0, x1, y1 = rect
    R.forme_seule.append({"forme": forme, "rect": [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T]})


def _preuve(R, G, nom, but):
    """A run the solver must find, from each passage of the room to `but` (an id)."""
    R.noms = G.K.passages(R)
    for p in sorted(R.noms):
        G.K.preuve(R, "%s depuis %s" % (nom, p), p, but)


def _place(R, w, h=6, marge=3, rng=None):
    """Floor columns [x, x + w) free `h` tiles up and `marge` beside: the one nearest the middle, or drawn."""
    xs = [x for x in range(R.X0 + 2, R.x1 - w - 2) if R.free(x - marge, R.F - h, x + w + marge, R.F)]
    if not xs:
        return None
    mid = (R.X0 + R.x1) / 2
    return rng.choice(xs) if rng else min(xs, key=lambda x: abs(x + w / 2 - mid))


def _lichen(G, x, y):
    """A dot of the cold lichen: a little light where Nova may stand."""
    G.L.light(x, y, LUEUR, 46, 0.18)


def _poutres(R, G, rng, haut, spacing=4):
    """Beams of silk one over the other up to row `haut`, each within reach of one below (the floor first), a lichen on
    each (the dark): as G.tiers, but every place is looked at."""
    L = G.L
    below, made = [(R.X0, R.x1)], []
    y = R.F - spacing
    while y >= haut:
        level = []
        for _ in range(rng.randint(2, 4)):
            w = rng.randint(5, 9)
            xs = [x for x in range(R.X0 + 1, R.x1 - w)
                  if any(x <= b + 2 and x + w >= a - 2 for a, b in below) and R.free(x - 2, y - 3, x + w + 2, y + 1)]
            if not xs:
                continue
            x = rng.choice(xs)
            L.oneway(x, x + w, y, SOIE)
            R.take(x - 2, y - 3, x + w + 2, y + 1)
            _lichen(G, x + w / 2, y - 0.5)
            level.append((x, x + w))
            made.append((x, x + w, y))
        if not level:
            break
        below = level
        y -= spacing
    return made


def _tas(R, G, rng, n=None):
    """Low heaps of dust on the floor (a hop), some with shards."""
    L, F = G.L, R.F
    for a, b in _travees(R, 8, 10):
        x = a + rng.randint(2, 4)
        k = 0
        while (n is None or k < n) and x + 6 <= b - 3:
            w, h = rng.randint(4, 8), rng.choice((1, 2, 2))
            if x + w > b - 3:
                break
            L.solid(x, F - h, x + w, F, POUSSIERE)
            R.take(x - 1, F - h - 4, x + w + 1, F)
            _sol(R, x, x + w, F - h)
            if rng.random() < 0.4:
                G.shards_over(x + 1, x + w - 1, F - h - 1.5, 2)
            x += w + rng.randint(5, 9)
            k += 1


# ------------------------------------------------------------------------------------------------------- the kinds
def _noir(R, G, rng):
    R.galeries_ombre = NOIR
    _tas(R, G, rng)


def _toiles(R, G, rng):
    """Webs stretched low between pillars of dust: they slow Nova (she walks through them, slowly); shards caught in
    them; beams of silk over them (the beams of every room)."""
    L, F = G.L, R.F
    for a, b in _travees(R, 9, 14):
        x = a + 2
        while x + 12 <= b - 2:
            w = min(b - 4 - x, rng.randint(7, 11))
            L.solid(x, F - 4, x + 2, F, POUSSIERE)  # the pillars the web hangs from
            L.solid(x + 2 + w, F - 4, x + 4 + w, F, POUSSIERE)
            L.obj("slow_zone", [(x + 2) * T, (F - 3) * T, w * T, 3 * T], "gameplay", {"factor": 0.45, "style": "ash", "visible": True})
            L.shards_line(x + 3, F - 1.5, x + 1 + w, F - 1.5, min(3, max(1, w // 3)))
            R.take(x - 1, F - 7, x + 5 + w, F)
            _sol(R, x, x + 2, F - 4)
            _sol(R, x + 2 + w, x + 4 + w, F - 4)
            x += w + 4 + rng.randint(4, 7)


def _eboulis(R, G, rng):
    """Blocks of dust fallen from the vault; a stair of crumbling ledges up to a high beam of silk and its shards."""
    L, F = G.L, R.F
    s = rng.choice((1, -1))
    xs = [x for x in range(R.X0 + 2, R.x1 - 20) if R.free(x - 2, F - 17, x + 20, F)]
    if xs:
        x = rng.choice(xs)
        steps = [(x + 1 + 4 * i, F - 3 - 3 * i) if s > 0 else (x + 15 - 4 * i, F - 3 - 3 * i) for i in range(4)]
        for sx, sy in steps:
            L.crumble(sx, sy, 3, delay=0.5, respawn=3.0)
        lx = x + 15 if s > 0 else x - 1
        L.oneway(lx, lx + 6, F - 15, SOIE)
        _lichen(G, lx + 3, F - 15.5)
        L.shards_arc(lx + 0.5, lx + 5.5, F - 16.5, 1.5, 4)
        R.take(x - 2, F - 17, x + 22, F)
        _sol(R, lx, lx + 6, F - 15)
    for a, b in _travees(R, 6, 8):
        for _ in range((b - a) // 14):
            w, h = rng.choice(((2, 2), (3, 2), (3, 3), (4, 2)))
            x = rng.randint(a + 1, b - w - 1)
            if R.free(x - 1, F - h - 3, x + w + 1, F):
                L.solid(x, F - h, x + w, F, POUSSIERE)
                R.take(x - 1, F - h - 3, x + w + 1, F)
                _sol(R, x, x + w, F - h)


def _terrier(R, G, rng):
    """A chamber dug under the dust (the Foreuse digs it, every cell for good: a tunnel for everybody after her). Its
    shell is packed dust, its way in two tiles of soft earth at the floor."""
    L, F = G.L, R.F
    w, h = 14, 8
    x = _place(R, w, h + 3, 2, rng)
    if x is None:
        return _tas(R, G, rng)
    s = rng.choice((1, -1))  # the side of its way in
    L.solid(x, F - h, x + w, F - h + 2, POUSSIERE)  # the vault
    mur = x if s > 0 else x + w - 2
    autre = x + w - 2 if s > 0 else x
    L.solid(mur, F - h + 2, mur + 2, F - 2, POUSSIERE)
    L.solid(autre, F - h + 2, autre + 2, F, POUSSIERE)
    L.obj("soft_earth", [mur * T, (F - 2) * T, 2 * T, 2 * T], "gameplay")
    i0, i1 = x + 2, x + w - 2
    L.obj("soft_earth", [i0 * T, (F - h + 2) * T, (i1 - i0) * T, (h - 2) * T], "gameplay")
    L.shards_line(i0 + 1, F - 1.5, i1 - 1, F - 1.5, 4)
    L.shards_line(i0 + 2, F - 4.5, i1 - 2, F - 4.5, 3)
    L.secret(i0, F - h + 2, i1, F, "Un terrier sous la poussière : seule la Foreuse creuse la terre tendre.")
    _lichen(G, (i0 + i1) / 2, F - 3)
    _niche(R, (x, F - h + 2, x + w, F), "foreuse")  # the plug and the chamber
    R.take(x - 2, F - h - 3, x + w + 2, F)
    _sol(R, x, x + w, F - h)
    _tas(R, G, rng, 2)


def _piliers(R, G, rng):
    """Pillars of packed dust, 3 to 7 tiles high; a beam of silk from one to the next, shards on the tops."""
    L, F = G.L, R.F
    for a, b in _travees(R, 12, 14):
        x = a + rng.randint(2, 4)
        prev = None
        while True:
            w, h = rng.randint(2, 4), rng.choice((3, 4, 5, 6, 7))
            if x + w > b - 2:
                break
            L.solid(x, F - h, x + w, F, POUSSIERE)
            R.take(x - 1, F - h - 4, x + w + 1, F)
            _sol(R, x, x + w, F - h)
            if rng.random() < 0.5:
                G.shards_over(x, x + w, F - h - 1.5, min(2, w))
            if prev and x - prev[0] <= 12:  # a beam between the two tops, at the lower one's height
                y = max(prev[1], F - h)
                if R.free(prev[0] + 1, y - 3, x - 1, y + 1) and x - 1 - (prev[0] + 1) >= 3:
                    L.oneway(prev[0] + 1, x - 1, y, SOIE)
                    _lichen(G, (prev[0] + x) / 2, y - 0.5)
                    R.take(prev[0] + 1, y - 3, x - 1, y + 1)
            prev = (x + w, F - h)
            x += w + rng.randint(4, 8)


GENRE = {"noir": _noir, "toiles": _toiles, "eboulis": _eboulis, "terrier": _terrier, "piliers": _piliers}


# ------------------------------------------------------------------------------------------------- the plan's places
def _tablette(R, G, power, text):
    """The tablet on a step of dust, near a wall: the middle of the room is its lesson's."""
    L, F = G.L, R.F
    xs = [x for x in range(R.X0 + 2, R.x1 - 14) if R.free(x - 2, F - 9, x + 14, F)]
    assert xs, "%s : pas de place pour la tablette" % R.id
    x = min(xs, key=lambda x: min(x - R.X0, R.x1 - x - 12))
    assert x is not None, "%s : pas de place pour la tablette" % R.id
    L.solid(x + 3, F - 2, x + 9, F, POUSSIERE)
    t = L.power(x + 6, F - 3.5, power, text)
    L.light(x + 6, F - 5, TIEDE, 150, 0.12)
    R.take(x - 1, F - 9, x + 13, F)
    _sol(R, x + 3, x + 9, F - 2)
    return t


def _coffre(R, G, butin):
    L, F = G.L, R.F
    x = _place(R, 4, 5, 3)
    assert x is not None, "%s : pas de place pour le coffre" % R.id
    c = L.obj("om_coffre", [x * T + 16, F * T - 32, 32, 32], props={"sorte": "bois", "butin": butin})
    L.light(x + 2, F - 2, TIEDE, 60, 0.1)
    R.take(x - 1, F - 5, x + 5, F)
    return c


def _cle(R, G):
    L, F = G.L, R.F
    x = _place(R, 3, 5, 2)
    assert x is not None, "%s : pas de place pour la clé" % R.id
    k = L.obj("om_objet", [x * T + 24, F * T - 28, 16, 16], props={"objet": "clebronze", "n": 1})
    L.light(x + 1.5, F - 1.5, TIEDE, 40, 0.1)
    R.take(x - 1, F - 5, x + 4, F)
    return k


def _lecon(R, G, rng):
    """The lesson of the Leurre: a beam high in the middle of the room for the watcher (a Phalénuit, drawn to light: the
    hologram's), the shooters at the two ends (peupler puts them on the places kept here); heaps on the floor between."""
    L, F = G.L, R.F
    mid = (R.X0 + R.x1) // 2
    # The watcher's beam: the free place nearest the middle, 9 to 11 tiles up.
    spots = [(x, y) for y in (F - 9, F - 10, F - 11) for x in range(R.X0 + 14, R.x1 - 14) if R.free(x - 5, y - 4, x + 5, y + 1)]
    if spots:
        x, y = min(spots, key=lambda p: (abs(p[0] - mid), -p[1]))
        L.oneway(x - 4, x + 4, y, SOIE)
        _lichen(G, x, y - 0.5)
        R.take(x - 5, y - 4, x + 5, y + 1)
        R.galeries_lecon.append(("phalenuit", x, y - 3))
    # The two shooters: a beam in each outer third, as far from the middle as is free (never on a passage's calm place).
    tiers = (R.x1 - R.X0) // 3
    for lo, hi, loin in ((R.X0 + 10, R.X0 + tiers, min), (R.x1 - tiers, R.x1 - 14, max)):
        spots = [(x, y) for y in (F - 6, F - 7, F - 8) for x in range(lo, hi) if R.free(x - 1, y - 4, x + 5, y + 1)]
        if spots:
            x, y = loin(spots, key=lambda p: (p[0], -p[1]))
            L.oneway(x, x + 4, y, SOIE)
            _lichen(G, x + 2, y - 0.5)
            R.take(x - 1, y - 4, x + 5, y + 1)
            R.galeries_lecon.append(("leurrette", x + 2, y - 3))
        else:  # a crowded third: a lower beam, nearer the middle; else in the air (a Leurrette flies: no beam needed)
            spots = [(x, y) for y in range(F - 5, F - 12, -1) for x in range(R.X0 + 6, R.x1 - 10)
                     if (lo <= x < hi or abs(x - (lo + hi) // 2) <= tiers) and R.free(x - 1, y - 4, x + 5, y + 1)]
            if spots:
                x, y = min(spots, key=lambda p: (abs(p[0] + 2 - (lo + hi) // 2), -p[1]))
                L.oneway(x, x + 4, y, SOIE)
                _lichen(G, x + 2, y - 0.5)
                R.take(x - 1, y - 4, x + 5, y + 1)
                R.galeries_lecon.append(("leurrette", x + 2, y - 3))
            else:
                air = [(x, y) for y in range(F - 4, R.Y0 + 3, -1) for x in range(R.X0 + 4, R.x1 - 4) if R.free(x - 1, y - 2, x + 2, y + 1)]
                if air:
                    x, y = min(air, key=lambda p: (abs(p[0] - (lo + hi) // 2), abs(p[1] - (F - 7))))
                    R.take(x - 1, y - 2, x + 2, y + 1)
                    R.galeries_lecon.append(("leurrette", x, y))
    if _sans_veilleur(R):  # no beam for the watcher either: in the air, the free place nearest the middle
        air = [(x, y) for y in range(F - 6, R.Y0 + 3, -1) for x in range(R.X0 + 6, R.x1 - 6) if R.free(x - 2, y - 3, x + 3, y + 1)]
        if air:
            x, y = min(air, key=lambda p: (abs(p[0] - mid), abs(p[1] - (F - 10))))
            R.take(x - 2, y - 3, x + 3, y + 1)
            R.galeries_lecon.insert(0, ("phalenuit", x, y))
    _tas(R, G, rng, 2)


def _sans_veilleur(R):
    return not any(k == "phalenuit" for k, _, _ in R.galeries_lecon)


def _ambiance(R, G, rng):
    L = G.L
    L.emitter(R.X0, R.Y0, R.x1, R.F, "ash_fall", 0.4)
    for _ in range(R.cases[0] * R.cases[1]):
        L.light(rng.uniform(R.X0 + 6, R.x1 - 6), rng.uniform(R.Y0 + 6, R.F - 8), LUEUR, 90, 0.2)


def _arene(R, G, quoi):
    """The arena of a boss (outremonde_salles.champion or seigneur, variant v, their entry « galeries »), laid as the catalogue
    lays it, in the region's dust and silk, in a half dark (the lichens light it); False, all as before, if it does not fit.
    A boss room is chosen by the plan, not drawn: the rules of the draw (how many of a type, how far apart) do not judge it."""
    import outremonde_salles as S
    L, K = G.L, G.K
    kind, v = quoi
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    outils = K.ROCK, K.BRANCH, K.essai
    K.ROCK, K.BRANCH, K.essai = POUSSIERE, SOIE, quoi
    K.interdit = lambda R_, f: None  # (the instance's, over the method: for this room only)
    random.seed("outremonde galeries boss %s %s %d" % (R.id, kind, v))
    try:
        S.TYPES[kind].batir(K, R, v)
        del K.interdit
        # Built, it is judged as K.verifier will judge it once the world is made: a fault, and it is undone here, the boss
        # going on to its next room.
        faute = K.interdit(R, R.fiche) if getattr(R, "fiche", None) else None
        if faute:
            raise S.Impossible(faute)
    except S.Impossible as e:
        if os.environ.get("OM_GALERIES_BOSS"):  # (what keeps a boss out of a room, when asked)
            print("galeries : %s %d refusé dans %s : %s" % (kind, v, R.id, e))
        (L._next, L._ev, R.__dict__), etat = avant
        del objets[n0:], evenements[e0:]
        random.setstate(etat)
        return False
    finally:
        K.ROCK, K.BRANCH, K.essai = outils
        K.__dict__.pop("interdit", None)
    random.setstate(avant[1])
    R.objets, R.evenements = objets[n0:], evenements[e0:]  # what K.verifier reads
    for o in R.objets:
        if o["type"] == "combat_zone":
            o["props"]["music"] = "music/mycelia_boss.ogg"  # the Tisseur's: the music of the Galeries' bosses
    L.dark_zone(R.X0, R.Y0, R.x1, R.F, 0.4)  # the dark of the region, lighter: a boss is fought in sight
    for i in range(1 + R.cases[0] * 3):
        L.light(R.X0 + 5 + i * 10, R.Y0 + 5 + (i % 3) * 7, LUEUR, 120, 0.2)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "ash_fall", 0.5)
    return True


# ------------------------------------------------------------------------------------------------------------- build
def batir(R, G):
    R.galeries_sols, R.galeries_lecon, R.forme_seule = [], [], getattr(R, "forme_seule", [])
    R.galeries_ombre = OMBRE
    plan = _plan(G)
    rng = _rng(R)
    if R.id in _vus:  # built again: a new pass of the world, its bosses placed again
        _vus.clear()
        _ou.clear()
    _vus.add(R.id)
    if os.environ.get("OM_GALERIES_BOSS") and any(R.id in salles for salles in plan["boss"].values()):
        print("galeries : bâtir %s (fiche %s, %d déjà placés)" % (R.id, (getattr(R, "fiche", None) or {}).get("type"), len(_ou)))
    for quoi, salles in plan["boss"].items():  # 1er janvier: a boss, in the first room of its stretch its arena fits in
        if R.id in salles and quoi not in _ou and _arene(R, G, quoi):
            _ou[quoi] = R.id
            # Its neighbours read the kind it would have had (drawn as below, from the same stream).
            voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
            choix = [g for g in GENRES if g not in voisins] or list(GENRES)
            _genre[R.id] = choix[rng.randrange(len(choix))]
            R.galeries_sols, R.galeries_lecon = [], []
            print("galeries : %s %d dans %s (%d/%d)" % (quoi[0], quoi[1], R.id, len(_ou), len(BOSS)))
            return
    _ambiance(R, G, rng)
    # What the plan puts here first: its place is kept before the rest is drawn.
    gardes = []
    if R.id in plan["coffres"]:
        gardes.append(_coffre(R, G, BOIS[plan["coffres"].index(R.id) % len(BOIS)]))
    if R.id in plan["cles"]:
        gardes.append(_cle(R, G))
    if R.id == plan["leurre"]:
        gardes.append(_tablette(R, G, "decoy", LEURRE))
    if R.id == plan["chemin"][0]:  # the entry: a halte, low heaps, a little more light, nothing that bites
        _genre[R.id] = "entree"
        R.galeries_ombre = 0.45
        _tas(R, G, rng, 2)
    elif R.id == plan["leurre"]:
        _genre[R.id] = "lecon"
        _lecon(R, G, rng)
    else:
        voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
        choix = [g for g in GENRES if g not in voisins] or list(GENRES)
        genre = choix[rng.randrange(len(choix))]
        _genre[R.id] = genre
        GENRE[genre](R, G, rng)
    # Upward: beams of silk, a lichen on each, shards on some.
    made = _poutres(R, G, rng, R.Y0 + 7)
    for x0, x1, y in rng.sample(made, min(len(made), 2 + R.cases[1])):
        G.shards_over(x0, x1, y - 1.5, 2)
        _sol(R, x0, x1, y)
    G.L.dark_zone(R.X0, R.Y0, R.x1, R.F, R.galeries_ombre)
    for i in gardes:
        if i:
            _preuve(R, G, "le trésor", i)


# ------------------------------------------------------------------------------------------------------- creatures
SOL = ("poudrille", "stridule", "suivante", "roulecendre")
AIR = ("fileuse", "leurrette", "phalenuit")


def peupler(R, G, m):
    """3 to 10 creatures by the room's size, by draws of their own (nothing else moves): on the floor and the heaps and
    pillars (the Cocondre on a top: two a room at most, its eggs hatch into Fileuses), and in the air. The room of the
    Leurre has its watcher and its two shooters on the places its lesson kept, and no other creature."""
    if (getattr(R, "fiche", None) or {}).get("type") in ("champion", "seigneur"):  # 1er janvier: the boss alone in its arena
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde galeries peuple " + R.id)
    if not hasattr(R, "galeries_sols"):
        return 0
    box = [R.x0 * T, R.y0 * T, R.x1 * T, R.y1 * T]
    ici = [o for o in L.data["objects"] if box[0] <= o["rect"][0] + o["rect"][2] / 2 < box[2] and box[1] <= o["rect"][1] + o["rect"][3] / 2 < box[3]]
    durs = [o["rect"] for o in ici if o["type"] in ("solid", "door", "om_coffre", "om_objet", "power_unlock", "soft_earth",
                                                     "pipe", "sign", "checkpoint", "power_gate", "crumble_platform", "lever")]
    calmes = [tuple(c) for c in R.calmes]
    poses = []

    def libre(x, y, w, h, ecart=4):
        rect = (x * T - w / 2, y * T - h, w, h)
        if any(rect[0] < a + c and a < rect[0] + rect[2] and rect[1] < b + e and b < rect[1] + rect[3] for a, b, c, e in durs + calmes):
            return False
        return all(abs(x - px) >= ecart or abs(y - py) >= ecart for px, py in poses)

    def pose(kind, x, y, patrol, ecart=4):
        w, h = enemy_size(kind)
        if not libre(x, y, w, h, ecart):
            return False
        L.enemy(kind, x, y, patrol_tiles=patrol, face_left=rng.random() < 0.5)
        poses.append((x, y))
        return True

    if R.galeries_lecon:  # the lesson's three, each on its beam (a step aside if something stands there)
        for kind, x, y in R.galeries_lecon:
            if not any(pose(kind, x + dx, y, 0) for dx in (0, -1, 1, -2, 2, -3, 3)):
                # its beam taken (a passage's calm place, a nook): on the floor, the spot nearest the beam
                spots = sorted(G.floor_spots(R, 3), key=lambda s: abs(s + 1.5 - x))
                if not any(pose(kind, s + 1.5, F, 0) for s in spots):
                    # a crowded little room: the same, two tiles apart only, then any floor tile of the room
                    if not any(pose(kind, s + 1.5, F, 0, 2) for s in spots):
                        tuiles = sorted((t for t in range(R.X0 + 1, R.x1 - 1) if R.free(t, F - 2, t + 1, F)), key=lambda t: abs(t + 0.5 - x))
                        any(pose(kind, t + 0.5, F, 0, 2) for t in tuiles)
        assert len(poses) == len(R.galeries_lecon) == 3, "%s : la leçon du Leurre n'a que %d bêtes" % (R.id, len(poses))
        return len(poses)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 9) + rng.randint(0, 1)
    sols = [s for s in R.galeries_sols if s[1] - s[0] >= 4]
    cocons = 0
    for x0, x1, y in rng.sample(sols, len(sols)):
        if len(poses) >= veut * 2 // 3:
            break
        kind = "cocondre" if cocons < 2 and y < F and rng.random() < 0.35 else rng.choice(SOL[:3])
        if pose(kind, (x0 + x1) / 2, y, 0 if kind == "cocondre" else max(0, (x1 - x0) // 2 - 2)):
            cocons += kind == "cocondre"
    lourde = 0  # one Roulecendre a room: its charge crosses the whole floor
    for x in rng.sample(G.floor_spots(R, 3), len(G.floor_spots(R, 3))):
        if len(poses) >= veut - max(1, veut // 4):
            break
        kind = rng.choice(SOL if not lourde else SOL[:3])
        if pose(kind, x + 1.5, F, rng.randint(2, 5)):
            lourde += kind == "roulecendre"
    air = [(x, y) for x in range(R.X0 + 10, R.x1 - 10, 5) for y in range(R.Y0 + 6, F - 8, 5) if R.free(x - 1, y - 2, x + 2, y + 1)]
    for x, y in rng.sample(air, len(air)):
        if len(poses) >= veut:
            break
        pose(rng.choice(AIR), x, y, 3)
    return len(poses) + seconde_vague(R, G, libre, poses, sols, air)


# 1er janvier, the second wave (tools/contentgen/outremonde_galeries_faune.py): twelve creatures more. Their own draws, on the
# places the first wave left free: nothing laid before moves.
SOL2 = ("acarine", "acarine", "pholque", "lepisme", "grisette", "grisette", "fourmisse", "fourmisse", "mygale", "taupette",
        "cuirassin")
HAUT2 = ("acarine", "pholque", "mygale", "grisette")  # on the heaps, the pillars and the beams
AIR2 = ("pipistrelle", "lampyron", "mitelle", "spectrelle", "pipistrelle", "mitelle")


def seconde_vague(R, G, libre, poses, sols, air):
    """2 to 4 creatures more by the room's size, on the places still free; returns how many. None in the entry (a halte)."""
    if _genre.get(R.id) == "entree":
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde galeries seconde vague " + R.id)
    veut = {1: 2, 2: 3, 3: 3}.get(R.cases[0] * R.cases[1], 4) + rng.randint(0, 1)
    n = 0

    def pose(kind, x, y, patrol):
        nonlocal n
        w, h = enemy_size(kind)
        if n >= veut or not libre(x, y, w, h):
            return False
        L.enemy(kind, x, y, patrol_tiles=patrol, face_left=rng.random() < 0.5)
        poses.append((x, y))
        n += 1
        return True

    for x0, x1, y in rng.sample(sols, len(sols)):
        if n >= veut // 2:
            break
        if rng.random() < 0.5:
            pose(rng.choice(HAUT2), (x0 + x1) / 2, y, max(0, (x1 - x0) // 2 - 2))
    spots = G.floor_spots(R, 3)
    for x in rng.sample(spots, len(spots)):
        if n >= veut - 1:
            break
        pose(rng.choice(SOL2), x + 1.5, F, rng.randint(2, 5))
    for x, y in rng.sample(air, len(air)):
        if n >= veut:
            break
        pose(rng.choice(AIR2), x, y, 3)
    return n



# ------------------------------------------------------------------------------------------------------------- the den
def antre(R, G):
    """Le Tisseur de poussière in his loom (two cells), in a half dark: he flies and keeps his distance, his threads
    cage, his beam sweeps; three rows of beams of silk to keep off his rain of dust, none right over his place. A crystal
    heart and his gift, a plan of the base (outremonde_tablettes.py, « donne »), on the door's landing once he is beaten."""
    L, F = G.L, R.F
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    step = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - step * 24  # where he waits
    boss = L.enemy("tisseur_poussiere", hx, F - 8, patrol_tiles=10, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 8, F - 14, hx + 8, F)
    x0, x1 = (R.X0 + 12, R.x1 - 14) if entry_w else (R.X0 + 14, R.x1 - 12)
    for k, y in enumerate((F - 4, F - 8, F - 12)):
        for x in range(x0 + (k % 2) * 7, x1 - 6, 14):
            if R.free(x - 1, y - 3, x + 7, y + 1):
                L.oneway(x, x + 6, y, SOIE)
                _lichen(G, x + 3, y - 0.5)
                R.take(x - 1, y - 3, x + 7, y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/mycelia_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + step * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # his to give, on the door's landing: taken on the way out
    # His gift (outremonde_tablettes.py, « donne »): a plan of the base, beside the heart, hidden until he is beaten.
    plan = L.obj("om_objet", [(near + step * 4.5) * T - 8, sol * T - 28, 16, 16], props={"objet": "plan", "n": 1, "hidden": True})
    L.orb("health_orb", near + step * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "spawn", "target": plan}, {"type": "hint", "params": {
        "text": "Le Tisseur de poussière se défait en un nuage de fils. Le cœur de cristal qu'il gardait est à toi, et le plan "
                "qu'il tissait : agrandis ta base au Seuil.", "duration": 5.0}}])
    L.dark_zone(R.X0, R.Y0, R.x1, R.F, 0.45)
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, LUEUR, 110, 0.18)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "ash_fall", 0.6)
