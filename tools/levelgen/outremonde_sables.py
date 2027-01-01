"""2.241 : Les Sables creux (rangées SABLES et plus ; antre « palais », La Reine des sables, qui donne la Boule).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

Une salle de grès tient d'un des genres ci-dessous (deux salles voisines n'ont jamais le même), tirés par elle seule (son
nom) : rien d'une autre salle ne la change.
  dunes      des buttes de grès au sol, une seconde marche sur les plus larges, des éclats dessus ;
  mouvant    un plateau de grès percé de fosses de sable mouvant (il ralentit Nova), un banc de sable qui s'y enfonce
             sous elle, une traînée d'éclats par-dessus (l'Aimant les ramène) ;
  eboulis    des blocs tombés, un escalier de dalles qui s'éboulent jusqu'à une corniche, et des caches sous une dalle
             fissurée (la Frappe sismique) ;
  ensevelie  une chambre ensevelie sous la terre tendre : seule la Foreuse la creuse (« forme_seule », comme les recoins
             des formes : la preuve d'accès la laisse de côté) ;
  rigoles    les rigoles de la Boule : un turbo, un looping, un second turbo et une niche fermée par un battant que seule
             une Boule lancée pousse (un levier dedans ouvre la porte du fond pour en ressortir) ; une pente de
             gouttière jusqu'en haut d'une butte ;
  colonnes   des piliers de grès, des corniches de sable entre eux, des éclats en haut.
Partout : des corniches de sable (G.tiers) vers le haut de la salle, la lumière chaude et la poussière qui tombe.

L'entrée : la salle du bas de la couture (le tuyau qui descend de la Mer de nuages), une halte calme avec sa balise.
Le chemin obligé, de l'entrée à l'antre : la tablette de l'Aimant au début (avec sa leçon : une traînée d'éclats au-dessus
d'un sable mouvant), celle de la Frappe sismique au fond, dans la salle d'avant l'antre (une dalle fissurée, puis deux
empilées). Trois coffres de bois hors du chemin, leurs clés de bronze sur le chemin, avant eux. Une salle d'une case,
au bout d'une branche, prend le parcours de la Boule (outremonde_salles.parcours_boule, posé d'office : le tirage du
catalogue ne passe pas par les régions qui ont leur module).

La Foreuse : les Sables la demandent (outremonde_tablettes.py), mais aucune salle du monde ne la donne encore (Les Conduits
ne sont pas bâtis). Le chemin n'en a donc pas besoin : seules les chambres ensevelies l'attendent.
"""
import functools
import os
import copy
import random

from levelkit import T, enemy_size

ID = "sables"
OUVERTE = True  # True at the release that opens the region (outremonde.py --ouvrir sables to try it before)
# Row 60 stays clear of the columns 13 to 15: under them is r3_58 of the Mer de nuages (a balise, a delivered moon), and a
# couture there would lay that room out again (the moon lost). The couture goes into r-3_59, an empty room of the Nuages.
GRILLE = [  # its rows of the grid, from its first row (outremonde.py: SABLES), 23 columns, the letters of GRID
    ".......RssRR...........",
    ".......RssR.RRRRvv.....",
    "......RwRRuuRRRRRxx....",
    "......RwR.uuRyyRRxx....",
    ".......RRRRQQRRR.......",
]

GRES, CORNICHE = "hollow_sandstone", "sand_shelf"
CHAUD = "#ffcf8a"
GENRES = ("dunes", "mouvant", "eboulis", "ensevelie", "rigoles", "colonnes")
BOIS = [[["eclat", 20]], [["fiole", 1], ["eclat", 10]], [["bombe", 2], ["piece", 1]]]  # the three chests, from the entry on
# 1er janvier: the nine other bosses (tools/contentgen/outremonde_sables_boss.py), each in the arena of its room type
# (outremonde_salles.champion and seigneur: the beast under its shell, three timed levers, the alcove), spread along the region.
BOSS = [("champion", 1), ("seigneur", 1), ("champion", 2), ("seigneur", 2), ("champion", 3), ("seigneur", 3),
        ("champion", 4), ("seigneur", 4), ("seigneur", 5)]
BOSS_ESSAIS = 60  # the rooms tried for each, in its stretch
MAGNET = "L'Aimant : les éclats proches viennent à toi. Passe au-dessus du sable mouvant sans t'arrêter."
FRAPPE = "La Frappe sismique : en l'air, Bas + Attaque. Elle brise les dalles fissurées, et ouvre la Forge noyée."

_genre = {}      # room -> its kind (a neighbour is never of the same)
_parcours = {}   # room -> the course of the Boule took it
_ou = {}         # 1er janvier: boss (type, variant) -> its room, in this pass of the world
_vus = set()     # the rooms built in this pass
_boss = {}       # room -> the boss (type, variant) whose arena it holds, None if it tried and it did not fit


# ----------------------------------------------------------------------------------------------------------- the plan
def _rng(R, quoi=""):
    return random.Random("outremonde sables %s %s" % (R.id, quoi))


def _salles(G):
    """The rooms of its own grid (800 salles par région: those of its suite, G.bande_neuve, have their own progression)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    return sorted((r for r in G.rooms if G.region(r) == ID and not neuve(r)), key=lambda r: (G.depth.get(r, 0), r))


def _chemin(G):
    """The rooms from the entry (the room below the couture) to the den, in order."""
    out, r = [], "palais"
    while r and G.region(r) == ID:
        out.append(r)
        r = G.parent.get(r)
    return out[::-1]


def _plan(G):
    """Where the tablets, the chests and their keys, and the course of the Boule go: from the tree alone."""
    ch = _chemin(G)
    route = ch[:-1]  # the den aside
    magnet = route[max(1, min(len(route) - 2, round(len(ch) * 0.2)))]
    frappe = route[-1]
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises]
    neuve = getattr(G, "bande_neuve", lambda r: False)
    fond = [r for r in hors if not [c for c in G.children.get(r, ()) if not neuve(c)]]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(BOIS)]
    boule = [r for r in fond if G.rooms[r].cases == (1, 1) and r not in coffres]
    # The bronze keys on the way first, then in the rooms nearest the entry (a key lies on the floor: never behind a chest).
    cles = [r for r in route[1:] if r not in (magnet, frappe)]
    cles = (cles + [r for r in hors if r not in coffres + boule + cles])[:len(coffres)]
    if hasattr(G, "progression_bande"):  # 800 salles par région: its suite's chests and keys
        bande = G.progression_bande(ID)
        coffres, cles = coffres + bande["coffres"], cles + bande["cles"]
    plan = {"chemin": ch, "magnet": magnet, "frappe": frappe, "coffres": coffres, "cles": cles, "boule": boule}
    if _candidats.get("G") is not G:  # one world: its candidates once (this plan is asked again at every room)
        _candidats.update(G=G, boss=_boss_candidates(G, plan))
    plan["boss"] = _candidats["boss"]
    return plan


_candidats = {}


@functools.lru_cache(maxsize=1)
def _hotes():
    """The rooms a hidden room delivered opens from, and those hidden rooms (outremonde_cachees_livres.txt)."""
    import json
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "outremonde_cachees_livres.txt"), encoding="utf-8") as f:
        return {r for c in json.load(f)["cachees"] for r in (c["id"], c["hote"])}


@functools.lru_cache(maxsize=1)
def _livrees():
    """The rooms something was delivered in since they were built (a mechanism, a hidden room or its host, a catch-up
    object, a carved passage of a form): an arena lays its room out again, so none of these ever holds one."""
    import json
    ici = os.path.dirname(os.path.abspath(__file__))
    lire = lambda nom: json.load(open(os.path.join(ici, nom), encoding="utf-8"))
    out = set(lire("outremonde_mecaniques_livres.txt")["salles"])  # (a recoin: its place is kept, _recoins)
    out |= {o["salle"] for o in lire("outremonde_rattrapage_livres.txt")["objets"]}
    for c in lire("outremonde_cachees_livres.txt")["cachees"]:
        out |= {c["id"], c["hote"]}
    for x0, y0, x1, y1 in lire("outremonde_formes_livres.txt").get("carves", ()):
        for cx in range(x0 // 72, (x1 - 1) // 72 + 1):
            for cy in range(y0 // 40, (y1 - 1) // 40 + 1):
                out.add("r%d_%d" % (cx, cy))
    return out


def _recoins(G, rid):
    """The recoins delivered in this room (outremonde_secrets_livres.txt): their places in tiles, and their pieces (px)."""
    import outremonde_secrets as SEC
    places, pieces = [], []
    ox, oy = G.SEUIL[0] * G.CW * T, G.SEUIL[1] * G.CH * T
    for item in SEC._charger().get("salles", {}).get(rid, []):
        x, F, w = item["place"]
        places.append(SEC.emprise(item["forme"], x + G.SEUIL[0] * G.CW, F + G.SEUIL[1] * G.CH, w, item.get("double")))
        pieces += [[o["rect"][0] + ox, o["rect"][1] + oy] + list(o["rect"][2:]) for o in item["objets"]
                   if o["type"] not in SEC.CALMES]
    return places, pieces


def _boss_candidates(G, plan):
    """1er janvier, the nine bosses besides the Queen: {(type, variant): [rooms]}. The rooms of one cell of the whole region
    (its suite too) that the plan keeps nothing in, by depth, cut in nine stretches from the entry to the far end: each boss
    its stretch, tried room after room in the order the rooms are built (the first one its arena fits in takes it)."""
    pris = set(plan["chemin"]) | set(plan["coffres"]) | set(plan["cles"]) | set(plan["boule"])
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


def _etages(R, G, rng, haut, spacing=4):
    """Shelves of sand one over the other up to row `haut`, each within reach of one below (the floor first). Unlike
    G.tiers every place is looked at, and the first row may climb a tile or two over what is kept on the floor."""
    L = G.L
    below, made = [(R.X0, R.x1)], []
    y = R.F - spacing
    premier = True
    while y >= haut:
        level = []
        for dy in ((0, 1, 2, 3) if premier else (0,)):
            yy = y - dy
            want = rng.randint(2, 4)
            for _ in range(want):
                w = rng.randint(5, 10)
                xs = [x for x in range(R.X0 + 1, R.x1 - w)
                      if any(x <= b + 2 and x + w >= a - 2 for a, b in below) and R.free(x - 2, yy - 3, x + w + 2, yy + 1)]
                if not xs:
                    continue
                x = rng.choice(xs)
                L.oneway(x, x + w, yy, CORNICHE)
                R.take(x - 2, yy - 3, x + w + 2, yy + 1)
                level.append((x, x + w))
                made.append((x, x + w, yy))
            if level:
                y = yy
                break
        if not level:
            break
        premier = False
        below = level
        y -= spacing
    return made


def _sol(R, x0, x1, y):
    """A place to stand (creatures, peupler)."""
    R.sables_sols.append((x0, x1, y))


def _niche(R, G, rect, forme):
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


# ------------------------------------------------------------------------------------------------------- the kinds
def _dunes(R, G, rng):
    L, F = G.L, R.F
    for a, b in _travees(R, 10, 12):
        x = a + rng.randint(2, 4)
        while True:
            w = rng.randint(6, 12)
            if x + w > b - 3:
                break
            h = rng.choice((2, 3, 3))
            L.solid(x, F - h, x + w, F, GRES)
            R.take(x - 1, F - h - 4, x + w + 1, F)
            _sol(R, x, x + w, F - h)
            top = F - h
            if w >= 9 and rng.random() < 0.5:  # a second step on the widest
                L.solid(x + 2, F - h - 3, x + w - 2, F - h, GRES)
                top = F - h - 3
                _sol(R, x + 2, x + w - 2, top)
                G.shards_over(x + 2, x + w - 2, top - 1.5, 3)
            elif rng.random() < 0.6:
                G.shards_over(x + 1, x + w - 1, top - 1.5, 2)
            x += w + rng.randint(5, 9)


def _fosse(R, G, x0, x1, y, rng, leçon=False):
    """A pit of quicksand [x0, x1) from row y to the floor: it slows Nova; a sand bank sinks into it under her; a trail of
    shards over it."""
    L, F = G.L, R.F
    L.obj("slow_zone", [x0 * T, (y - 1) * T, (x1 - x0) * T, (F - y + 1) * T], "gameplay",
          {"factor": 0.4, "style": "ash", "visible": True})
    if x1 - x0 >= 8:
        c = (x0 + x1) // 2 - 1
        L.obj("moving_platform", [c * T, y * T, 3 * T, T], "gameplay", {"dx": 0, "dy": (F - 1 - y) * T, "speed": 30, "back": 20,
                                                                         "weighted": True, "oneway": True, "style": CORNICHE})
    R.sables_fosses.append((x0, x1))
    L.shards_arc(x0 + 0.5, x1 - 0.5, y - 1.5, 3 if leçon else 2, 5 if leçon else 3)


def _mouvant(R, G, rng, leçon=False):
    L, F = G.L, R.F
    fait = False
    for a, b in _travees(R, 8, 16):
        x, bord = a, a  # the plateau from `bord`, pits on its way
        while x + 16 <= b:
            x += rng.randint(4, 7)
            w = rng.randint(6, 9)
            if x + w + 4 > b:
                break
            if x > bord:
                L.solid(bord, F - 3, x, F, GRES)
                _sol(R, bord, x, F - 3)
            _fosse(R, G, x, x + w, F - 3, rng, leçon and not fait)
            fait = True
            bord = x = x + w
        if b > bord:
            L.solid(bord, F - 3, b, F, GRES)
            _sol(R, bord, b, F - 3)
        R.take(a, F - 6, b, F)
    if leçon and not fait:  # a short floor all the same: a bank, the pit, a bank
        for a, b in _travees(R, 8, 10):
            w = min(9, b - a - 4)
            L.solid(a, F - 3, a + 2, F, GRES)
            _fosse(R, G, a + 2, a + 2 + w, F - 3, rng, True)
            L.solid(a + 2 + w, F - 3, b, F, GRES)
            _sol(R, a, a + 2, F - 3)
            _sol(R, a + 2 + w, b, F - 3)
            R.take(a, F - 6, b, F)
            fait = True
            break
    return fait


def _dalles(R, G, x, n):
    """Caches under a cracked slab (the Frappe au sol): `n` slabs one over the other, shards under the last."""
    L, F = G.L, R.F
    h = 2 + n  # the cache (2 tiles), the slabs over it
    L.solid(x, F - h, x + 1, F, GRES)
    L.solid(x + 6, F - h, x + 7, F, GRES)
    for k in range(n):
        L.cracked_floor(x + 1, x + 6, F - h + k)
    L.shards_line(x + 1.5, F - 1, x + 5.5, F - 1, 3)
    R.take(x - 1, F - h - 4, x + 8, F)
    _sol(R, x, x + 7, F - h)


def _eboulis(R, G, rng):
    L, F = G.L, R.F
    # The stair of slabs that fall: up to a ledge of sand with shards.
    s = rng.choice((1, -1))
    xs = [x for x in range(R.X0 + 2, R.x1 - 20) if R.free(x - 2, F - 17, x + 20, F)]
    if xs:
        x = rng.choice(xs)
        steps = [(x + 1 + 4 * i, F - 3 - 3 * i) if s > 0 else (x + 15 - 4 * i, F - 3 - 3 * i) for i in range(4)]
        for sx, sy in steps:
            L.crumble(sx, sy, 3, delay=0.5, respawn=3.0)
        lx = x + 15 if s > 0 else x - 1
        L.oneway(lx, lx + 6, F - 15, CORNICHE)
        L.shards_arc(lx + 0.5, lx + 5.5, F - 16.5, 1.5, 4)
        R.take(x - 2, F - 17, x + 22, F)
        _sol(R, lx, lx + 6, F - 15)
    # The caches under the cracked slabs.
    for _ in range(rng.randint(1, 2)):
        x = _place(R, 7, 8, 2, rng)
        if x is not None:
            _dalles(R, G, x, rng.choice((1, 1, 2)))
    # Blocks fallen from the vault.
    for a, b in _travees(R, 6, 8):
        for _ in range((b - a) // 14):
            w, h = rng.choice(((2, 2), (3, 2), (3, 3), (4, 2)))
            x = rng.randint(a + 1, b - w - 1)
            if R.free(x - 1, F - h - 3, x + w + 1, F):
                L.solid(x, F - h, x + w, F, GRES)
                R.take(x - 1, F - h - 3, x + w + 1, F)
                _sol(R, x, x + w, F - h)


def _ensevelie(R, G, rng):
    """A chamber buried under soft earth (the Foreuse digs it, every cell for good: a tunnel for everybody after her).
    Its shell is sandstone, its way in two tiles of soft earth at the floor."""
    L, F = G.L, R.F
    w, h = 14, 8
    x = _place(R, w, h + 3, 2, rng)
    if x is None:
        return _dunes(R, G, rng)
    s = rng.choice((1, -1))  # the side of its way in
    L.solid(x, F - h, x + w, F - h + 2, GRES)  # the vault
    mur = x if s > 0 else x + w - 2  # the wall of its way in, the other one
    autre = x + w - 2 if s > 0 else x
    L.solid(mur, F - h + 2, mur + 2, F - 2, GRES)
    L.solid(autre, F - h + 2, autre + 2, F, GRES)
    L.obj("soft_earth", [mur * T, (F - 2) * T, 2 * T, 2 * T], "gameplay")
    i0, i1 = x + 2, x + w - 2
    L.obj("soft_earth", [i0 * T, (F - h + 2) * T, (i1 - i0) * T, (h - 2) * T], "gameplay")
    L.shards_line(i0 + 1, F - 1.5, i1 - 1, F - 1.5, 4)
    L.shards_line(i0 + 2, F - 4.5, i1 - 2, F - 4.5, 3)
    L.secret(i0, F - h + 2, i1, F, "Une salle ensevelie : seule la Foreuse creuse la terre tendre.")
    L.light((i0 + i1) / 2, F - 3, CHAUD, 70, 0.1)
    _niche(R, G, (x, F - h + 2, x + w, F), "foreuse")  # the plug and the chamber
    R.take(x - 2, F - h - 3, x + w + 2, F)
    _sol(R, x, x + w, F - h)
    # Around it: low dunes.
    _dunes(R, G, rng)


def _rigoles(R, G, rng):
    """The gutters of the Boule (game/outremonde/FormesEntities.h): a turbo, a ring, a second turbo, a niche shut by a
    flap only a Boule launched pushes; a lever inside opens its back door, to come out once Nova again."""
    L, F = G.L, R.F
    runs = _travees(R, 8, 40)
    if not runs:
        return _dunes(R, G, rng)
    a, b = max(runs, key=lambda ab: ab[1] - ab[0])
    a, b = a + 1, b - 1
    s = rng.choice((1, -1))  # the way she rolls: toward the niche, at that end of the run

    def col(k0, k1):  # the columns k0 .. k1 - 1 counted from the niche's end
        return (b - k1, b - k0) if s > 0 else (a + k0, a + k1)

    at = lambda k: col(k, k + 1)[0]
    # The niche: its back door at 0, inside from 1 to 6, the flap at 7, its roof over all.
    n0, n1 = col(0, 8)
    L.solid(n0, F - 5, n1, F - 4, GRES)
    porte = L.door(at(0), F - 4, 4)
    L.obj("om_battant", [at(7) * T, (F - 4) * T, T, 4 * T])
    i0, i1 = col(1, 7)
    L.lever((i0 + i1) / 2, F, porte, one_shot=True)
    L.shards_line(i0 + 0.5, F - 2, i1 - 0.5, F - 2, 4)
    _niche(R, G, (i0, F - 4, i1, F), "boule")
    # The second turbo (the flap opens to 240 px/s), the ring, the first turbo.
    vers = "right" if s > 0 else "left"
    L.boost(*col(8, 14), F, vers, 600)
    g0, g1 = col(16, 26)
    L.obj("om_gouttiere", [g0 * T, (F - 6) * T, (g1 - g0) * T, 6 * T], props={"style": "looping", "vitesse_min": 0})
    L.boost(*col(28, 34), F, vers, 650)
    L.sign(at(36) + 0.5, F, "En Boule, roule vers le battant : les turbos te lancent dans l'anneau, le second pousse le "
                            "battant. Dedans, un levier ouvre la porte du fond.")
    lo, hi = col(0, 37)
    R.take(lo - 1, F - 8, hi + 1, F)
    R.sables_calmes.append((lo, hi))
    _sol(R, n0, n1, F - 5)
    # A slope of gutter up a mound, if there is room: up it in Boule, by a double jump otherwise.
    for c, d in _travees(R, 10, 20):
        x = c + 2
        if s > 0:
            L.obj("om_gouttiere", [x * T, (F - 6) * T, 10 * T, 6 * T], props={"style": "pente"})
            L.solid(x + 10, F - 6, x + 16, F, GRES)
            _sol(R, x + 10, x + 16, F - 6)
            G.shards_over(x + 10.5, x + 15.5, F - 7.5, 3)
        else:
            L.solid(x, F - 6, x + 6, F, GRES)
            L.obj("om_gouttiere", [(x + 6) * T, (F - 6) * T, 10 * T, 6 * T], props={"style": "pente", "flip": True})
            _sol(R, x, x + 6, F - 6)
            G.shards_over(x + 0.5, x + 5.5, F - 7.5, 3)
        R.take(x - 1, F - 10, x + 17, F)
        break


def _colonnes(R, G, rng):
    L, F = G.L, R.F
    for a, b in _travees(R, 16, 14):
        x = a + rng.randint(3, 6)
        while x + 2 <= b - 3:
            h = rng.randint(6, min(12, F - R.Y0 - 8))
            if not R.free(x - 3, F - h - 4, x + 5, F):
                x += 4
                continue
            L.solid(x, F - h, x + 2, F, GRES)
            L.oneway(x - 2, x + 4, F - h, CORNICHE)  # its capital, to stand on
            R.take(x - 3, F - h - 4, x + 5, F)
            _sol(R, x - 2, x + 4, F - h)
            G.shards_over(x - 1, x + 3, F - h - 1.5, 2)
            # A ledge halfway up, on the side with room.
            if h >= 7:
                m = F - h // 2
                lx = x + 2 if rng.random() < 0.5 else x - 5
                if R.free(lx - 1, m - 3, lx + 6, m + 1):
                    L.oneway(lx, lx + 5, m, CORNICHE)
                    R.take(lx - 1, m - 3, lx + 6, m + 1)
            x += rng.randint(11, 15)
    L.decor("ruin_pillar", R.X0 + 6, F, "bg_decor", tint="#d9b38a")


GENRE = {"dunes": _dunes, "mouvant": _mouvant, "eboulis": _eboulis, "ensevelie": _ensevelie, "rigoles": _rigoles, "colonnes": _colonnes}


# ----------------------------------------------------------------------------------------------- what the plan lays
def _tablette(R, G, power, text):
    L, F = G.L, R.F
    x = _place(R, 12, 9, 2)
    assert x is not None, "%s : pas de place pour la tablette" % R.id
    L.solid(x + 3, F - 2, x + 9, F, "ruin_stone")
    t = L.power(x + 6, F - 3.5, power, text)
    L.light(x + 6, F - 5, "#ffd98a", 150, 0.12)
    L.decor("ruin_pillar", x + 1, F, "bg_decor", tint="#d9b38a")
    R.take(x - 1, F - 9, x + 13, F)
    _sol(R, x + 3, x + 9, F - 2)
    return t


def _coffre(R, G, butin):
    L, F = G.L, R.F
    x = _place(R, 4, 5, 3)
    assert x is not None, "%s : pas de place pour le coffre" % R.id
    c = L.obj("om_coffre", [x * T + 16, F * T - 32, 32, 32], props={"sorte": "bois", "butin": butin})
    L.light(x + 2, F - 2, CHAUD, 60, 0.1)
    R.take(x - 1, F - 5, x + 5, F)
    return c


def _cle(R, G):
    L, F = G.L, R.F
    x = _place(R, 3, 5, 2)
    assert x is not None, "%s : pas de place pour la clé" % R.id
    k = L.obj("om_objet", [x * T + 24, F * T - 28, 16, 16], props={"objet": "clebronze", "n": 1})
    R.take(x - 1, F - 5, x + 4, F)
    return k


def _parcours_boule(R, G):
    """The course of the Boule (outremonde_salles.py), laid as the catalogue lays it; False, all as before, if it does not fit."""
    import outremonde_salles as S
    L, K = G.L, G.K
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    K.essai = "parcours_boule", 1
    try:
        S.TYPES["parcours_boule"].batir(K, R, 1)
    except S.Impossible:
        (L._next, L._ev, R.__dict__), etat = avant
        del objets[n0:], evenements[e0:]
        random.setstate(etat)
        return False
    R.objets, R.evenements = objets[n0:], evenements[e0:]  # what K.verifier reads
    return True


def _arene(R, G, quoi):
    """The arena of a boss (outremonde_salles.champion or seigneur, variant v, their entry « sables »), laid as the catalogue lays
    it, in the region's sandstone; False, all as before, if it does not fit. A boss room is chosen by the plan, not drawn: the
    rules of the draw (how many of a type, how far apart) do not judge it here."""
    import outremonde_salles as S
    L, K = G.L, G.K
    kind, v = quoi
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    outils = K.ROCK, K.BRANCH, K.essai
    K.ROCK, K.BRANCH, K.essai = GRES, CORNICHE, quoi
    K.interdit = lambda R_, f: None  # (the instance's, over the method: for this room only)
    random.seed("outremonde sables boss %s %s %d" % (R.id, kind, v))
    places, pieces = _recoins(G, R.id)
    for x0, y0, x1, y1 in places:  # a recoin delivered here keeps its place: the arena is laid around it
        R.take(x0 - 1, y0 - 1, x1 + 1, y1 + 1)
    try:
        S.TYPES[kind].batir(K, R, v)
        del K.interdit
        import outremonde_secrets as SEC
        for o in objets[n0:]:
            if o["type"] not in SEC.CALMES and o["type"] != "enemy" and any(SEC.touche(o["rect"], q) for q in pieces):
                raise S.Impossible("sur un recoin livré")
        # Built, it is judged as K.verifier will judge it once the world is made (two rooms that shut Nova in, far apart…):
        # a fault, and it is undone here, the boss going on to its next room.
        faute = K.interdit(R, R.fiche) if getattr(R, "fiche", None) else None
        if faute:
            raise S.Impossible(faute)
    except S.Impossible as e:
        if os.environ.get("OM_SABLES_BOSS"):  # (what keeps a boss out of a room, when asked)
            print("sables : %s %d refusé dans %s : %s" % (kind, v, R.id, e))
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
            o["props"]["music"] = "music/monolithe_boss.ogg"  # the Queen's: the music of the Sables' bosses
    return True


def _ambiance(R, G, rng):
    L = G.L
    L.emitter(R.X0, R.Y0, R.x1, R.F, "ash_fall", 0.6)
    for _ in range(R.cases[0] * R.cases[1] + 1):
        L.light(rng.uniform(R.X0 + 6, R.x1 - 6), rng.uniform(R.Y0 + 6, R.F - 8), CHAUD, 130, 0.12)


def batir(R, G):
    R.sables_sols, R.sables_fosses, R.sables_calmes, R.forme_seule = [], [], [], []
    plan = _plan(G)
    rng = _rng(R)
    _ambiance(R, G, rng)
    # What the plan puts here first: its place is kept before the rest is drawn.
    gardes = []
    if R.id in plan["coffres"]:
        gardes.append(_coffre(R, G, BOIS[plan["coffres"].index(R.id) % len(BOIS)]))
    if R.id in plan["cles"]:
        gardes.append(_cle(R, G))
    if R.id == plan["magnet"]:
        gardes.append(_tablette(R, G, "magnet", MAGNET))
    if R.id == plan["frappe"]:
        gardes.append(_tablette(R, G, "ground_pound", FRAPPE))
    if R.id in _vus:  # built again: a new pass of the world, its bosses placed again
        _vus.clear()
        _ou.clear()
    _vus.add(R.id)
    for quoi, salles in plan["boss"].items():  # 1er janvier: a boss, in the first room of its stretch its arena fits in
        if R.id in salles:
            _boss[R.id] = None
            if quoi not in _ou and _arene(R, G, quoi):
                _boss[R.id] = quoi
                _ou[quoi] = R.id
                # Its neighbours read the kind it would have had (drawn as below, from the same stream): the rooms around
                # an arena are built as before it, what was delivered in them stays where it is.
                voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
                choix = [g for g in GENRES if g not in voisins] or list(GENRES)
                _genre[R.id] = choix[rng.randrange(len(choix))]
                print("sables : %s %d dans %s (%d/%d)" % (quoi[0], quoi[1], R.id, len(_ou), len(BOSS)))
                return
    if R.id in plan["boule"] and not any(_parcours.get(r) for r in plan["boule"][:plan["boule"].index(R.id)]):
        _parcours[R.id] = _parcours_boule(R, G)
        if _parcours[R.id]:
            _genre[R.id] = "parcours"
            return
    else:
        _parcours[R.id] = False
    if R.id == plan["chemin"][0]:  # the entry: a halte, a few shards, nothing in the way
        _genre[R.id] = "entree"
        G.L.decor("ruin_arch", (R.X0 + R.x1) / 2, R.F, "bg_decor", tint="#d9b38a")
        _dunes(R, G, rng)  # low mounds of sandstone: the first look at the region, nothing that bites
        for x0, x1, y in _etages(R, G, rng, R.F - 20)[:3]:
            G.shards_over(x0, x1, y - 1.5, 2)
        return
    # The lessons of the tablets: a pit of quicksand under a trail of shards; slabs, then two one over the other.
    if R.id == plan["magnet"]:
        _genre[R.id] = "mouvant"
        _mouvant(R, G, rng, leçon=True)
    elif R.id == plan["frappe"]:
        _genre[R.id] = "eboulis"
        for n in (1, 2):
            x = _place(R, 7, 8, 2)
            if x is not None:
                _dalles(R, G, x, n)
        _eboulis(R, G, rng)
    else:
        voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
        choix = [g for g in GENRES if g not in voisins] or list(GENRES)
        genre = choix[rng.randrange(len(choix))]
        _genre[R.id] = genre
        GENRE[genre](R, G, rng)
    # Upward: shelves of sand, shards on some.
    haut = R.Y0 + 7  # up to the vault: a room of sand is climbed too
    made = _etages(R, G, rng, haut)
    for x0, x1, y in rng.sample(made, min(len(made), 2 + R.cases[1])):
        G.shards_over(x0, x1, y - 1.5, 2)
        _sol(R, x0, x1, y)
    for i in gardes:
        if i:
            _preuve(R, G, "le trésor", i)


# ------------------------------------------------------------------------------------------------------- creatures
SOL = ("bechon", "crissel", "portejarre", "sillonnier")
AIR = ("gouttambre", "voilesel")


def peupler(R, G, m):
    """3 to 10 creatures by the room's size, by draws of their own (nothing else moves): on the floor, on the tops of
    the mounds and the plateaus (the Fumerose, rooted), in the pits of quicksand (the Enlisard), and in the air."""
    if (R.fiche or {}).get("type") in ("champion", "seigneur"):  # 1er janvier: the boss is alone in its arena
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde sables peuple " + R.id)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 9) + rng.randint(0, 1)
    box = [R.x0 * T, R.y0 * T, R.x1 * T, R.y1 * T]
    ici = [o for o in L.data["objects"] if box[0] <= o["rect"][0] + o["rect"][2] / 2 < box[2] and box[1] <= o["rect"][1] + o["rect"][3] / 2 < box[3]]
    durs = [o["rect"] for o in ici if o["type"] in ("solid", "door", "om_coffre", "om_objet", "power_unlock", "om_battant", "soft_earth",
                                                     "pipe", "sign", "checkpoint", "power_gate", "crumble_platform", "lever")]
    calmes = [(a * T, (F - 8) * T, (b - a) * T, 8 * T) for a, b in getattr(R, "sables_calmes", [])] + [tuple(c) for c in R.calmes]
    poses = []

    def libre(x, y, w, h):
        rect = (x * T - w / 2, y * T - h, w, h)
        if any(rect[0] < a + c and a < rect[0] + rect[2] and rect[1] < b + e and b < rect[1] + rect[3] for a, b, c, e in durs + calmes):
            return False
        return all(abs(x - px) >= 4 or abs(y - py) >= 4 for px, py in poses)

    def pose(kind, x, y, patrol):
        w, h = enemy_size(kind)
        if not libre(x, y, w, h):
            return False
        L.enemy(kind, x, y, patrol_tiles=patrol, face_left=rng.random() < 0.5)
        poses.append((x, y))
        return True

    fosses = getattr(R, "sables_fosses", [])
    for x0, x1 in rng.sample(fosses, len(fosses)):
        if len(poses) < veut // 3 and pose("enlisard", (x0 + x1) / 2, F, 0):
            pass
    sols = [s for s in getattr(R, "sables_sols", []) if s[1] - s[0] >= 4]
    roses = 0  # the Fumerose, rooted on a top: two a room at most
    for x0, x1, y in rng.sample(sols, len(sols)):
        if len(poses) >= veut * 2 // 3:
            break
        kind = "fumerose" if roses < 2 and rng.random() < 0.4 else rng.choice(SOL[:2])
        roses += kind == "fumerose"
        pose(kind, (x0 + x1) / 2, y, 0 if kind == "fumerose" else max(0, (x1 - x0) // 2 - 2))
    for x in rng.sample(G.floor_spots(R, 3), len(G.floor_spots(R, 3))):
        if len(poses) >= veut - max(1, veut // 4):
            break
        pose(rng.choice(SOL), x + 1.5, F, rng.randint(2, 5))
    air = [(x, y) for x in range(R.X0 + 10, R.x1 - 10, 5) for y in range(R.Y0 + 6, F - 8, 5) if R.free(x - 1, y - 2, x + 2, y + 1)]
    for x, y in rng.sample(air, len(air)):
        if len(poses) >= veut:
            break
        pose(rng.choice(AIR), x, y, 3)
    return len(poses) + seconde_vague(R, G, libre, poses, fosses, sols, air)


# 1er janvier, the second wave (tools/contentgen/outremonde_sables_creatures.py): twelve creatures more, and the rare ones of
# the first (the Enlisard in the pits left empty, the Sillonnier and the Portejarre on the floor) more often. Their own draws,
# on the places the first wave left free: nothing laid before moves.
SOL2 = ("grainier", "scarabelle", "mirageole", "cliquette", "lezardune", "scorpillon", "chapardune", "ecaillon",
        "sillonnier", "portejarre")
HAUT2 = ("entonnelle", "scarabelle", "cliquette", "ecaillon", "sillonnier")  # on the tops of the mounds and the plateaus
AIR2 = ("charognette", "vitrelle", "miroitine", "charognette", "vitrelle", "miroitine", "voilesel")


def seconde_vague(R, G, libre, poses, fosses, sols, air):
    """2 to 4 creatures more by the room's size, on the places still free; returns how many. None in a room something was
    hosting a hidden room delivered: its door keeps the ground free before it (a recoin minds no creature)."""
    if R.id in _hotes():
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde sables seconde vague " + R.id)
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

    for x0, x1 in rng.sample(fosses, len(fosses)):  # a pit left empty: an Enlisard, one time in two
        if rng.random() < 0.5:
            pose("enlisard", (x0 + x1) / 2, F, 0)
    for x0, x1, y in rng.sample(sols, len(sols)):
        if n >= veut * 2 // 3:
            break
        if y < F and rng.random() < 0.5:
            kind = rng.choice(HAUT2)
            pose(kind, (x0 + x1) / 2, y, 0 if kind == "entonnelle" else max(0, (x1 - x0) // 2 - 2))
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
    """La Reine des sables in the whole room (two cells): her floor of sandstone, a pool of quicksand at each end where
    she does not go, two rows of shelves to keep off her geysers; a crystal heart on the door's landing once she is
    beaten. Her reward is the Boule (the room's « forme », outremonde_formes.GARDIENS)."""
    L, F = G.L, R.F
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    step = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - step * 30  # where she waits
    boss = L.enemy("reine_sables", hx, F, patrol_tiles=12, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 10, F - 8, hx + 10, F)
    # The quicksand at the far wall, behind her (she does not go there: guard).
    a, b = (R.x1 - 12, R.x1 - 4) if entry_w else (R.X0 + 4, R.X0 + 12)
    L.solid(a - 2, F - 2, a, F, GRES)
    L.solid(b, F - 2, b + 2, F, GRES)
    L.obj("slow_zone", [a * T, (F - 3) * T, (b - a) * T, 3 * T], "gameplay", {"factor": 0.4, "style": "ash", "visible": True})
    R.take(a - 2, F - 6, b + 2, F)
    # Two rows of shelves over the floor, offset by half a pitch: a jump from the floor, a jump from the first.
    x0, x1 = (R.X0 + 12, R.x1 - 14) if entry_w else (R.X0 + 14, R.x1 - 12)
    for k, y in enumerate((F - 4, F - 8, F - 12)):
        for x in range(x0 + (k % 2) * 7, x1 - 6, 14):
            if R.free(x - 1, y - 3, x + 7, y + 1):
                L.oneway(x, x + 6, y, CORNICHE)
                R.take(x - 1, y - 3, x + 7, y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/monolithe_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + step * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # hers to give, on the door's landing: taken on the way out
    L.orb("health_orb", near + step * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "hint", "params": {
        "text": "La Reine des sables retombe en poussière. Le cœur de cristal qu'elle gardait est à toi, et la Boule aussi : "
                "change de forme dans la roue.", "duration": 5.0}}])
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, "#ffb46a", 120, 0.15)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "ash_fall", 1.2)
