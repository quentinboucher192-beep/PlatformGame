"""Le Cœur de l'Outremonde (rangées COEUR et plus ; antre « chambre », Le Cœur lui-même, le dernier gardien : il ne donne
rien, c'est la fin de l'Outremonde).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

La dernière région : courte et dense. On y entre avec tout ce que Nova a trouvé (les huit formes et la clé du Cœur,
tools/levelgen/outremonde_tablettes.py) ; rien de neuf à y apprendre, tout y est noué. Chaque salle est une « tresse » :
deux gestes venus de deux régions d'avant, noués dans la même salle (docs/OUTREMONDE_SALLES.md, « La tresse »), sur un sol
de pierre chair où l'on marche toujours d'un passage à l'autre ; ce qu'ils gardent est en hauteur :
  pouls    les dalles qui battent (beat_platform, deux battements par mesure, comme le Cœur) en escalier vers les éclats,
           des tapis de chair au sol, dans les deux sens (Les Conduits) ;
  souffle  le vent des Conduits au ras du sol, et au-dessus des corniches de scorie qui cèdent (La Forge noyée) ;
  fils     des plateformes qui courent le long de fils tendus, entre des piliers de pierre chair (Les Racines) ;
  envol    une colonne d'air qui porte jusqu'à une tresse haute (La Mer de nuages), des piliers au sol ;
  vannes   une paire de tuyaux du sol à une corniche haute (Les Conduits), des dalles qui battent pour y monter aussi.
Les huit corps, l'autre signature de la région : chaque salle ordinaire reçoit ses recoins à forme (outremonde_secrets.py),
toutes les formes de Nova, puisqu'elle les a toutes.
Le plan, sur le chemin de l'entrée (la salle du bas de la couture, une halte) à la chambre : aucune tablette (le Cœur n'en a
pas) ; trois coffres hors du chemin (deux de bois, un de fer), leurs clés sur le chemin, avant eux.
Ses propres tirages (random.Random(« outremonde coeur » + salle)) : rien d'autre du monde ne bouge.
"""
import copy
import os
import random

ID = "coeur"
OUVERTE = False  # True at the release that opens the region (outremonde.py --ouvrir coeur to try it before)
GRANDE = 760  # 1er janvier, 800 salles par région: a band of new rows under its grid (outremonde_grilles.bande), coeur_2, coeur_3...
# Its rows of the grid, from its first row (outremonde.py: COEUR), 23 columns, the letters of GRID. 35 rooms, the chamber
# of Le Cœur lui-même (Z) at the end, by a door on its side.
GRILLE = [
    "..RaaRbbRccRddR........",
    "..eRffRgghhRiijj.......",
    "..ekkRllRmmRnnR........",
    "..RooRppRqqRrr.........",
    "...........RZ..........",
]

CHAIR, TRESSE = "heart_stone", "braid_ledge"
ROSE = "#f0a0d0"
ORCHIDEE = "#e070ff"
FILS = ["#ffd86a", "#6fb4ff", "#3fe0d0", "#9cf04a", "#ff8a7a", "#f4ee78", "#b48aff", "#f6f0ff"]
COFFRES = [("bois", [["eclat", 25], ["gfiole", 1]]), ("fer", [["frecep", 1], ["eclat", 30]]),
           ("bois", [["bombe", 2], ["eclat", 15]])]  # the three chests, from the entry on
CLE = {"bois": "clebronze", "fer": "cleargent"}
GENRES = ("pouls", "souffle", "fils", "envol", "vannes")
ENTREE = ("Le Cœur de l'Outremonde : tout ce que tu as trouvé sert ici. Chaque salle noue deux gestes de deux régions ; "
          "au fond, la chambre du Cœur.")

# The creatures of the region (docs/OUTREMONDE.md, « Le Cœur de l'Outremonde »), by the way they move; since the 1st of January
# twelve more (tools/contentgen/outremonde_coeur_faune.py): twenty kinds, each met in turn from room to room.
SOL = ("nouette", "pulsine", "bobinelle", "tressin", "grumelle", "battoir", "ganglion", "fuselle", "cordelle")
ECHO = "redite"  # the echo follows Nova all over its room: one room in four, one at most
RACINE = ("chapelet", "valvule", "saignee")  # rooted on the floor
AIR = ("tisseline", "navetine", "plaquette", "globuline", "effilure", "batteline", "bouclette")
# 1er janvier: the nine other bosses (tools/contentgen/outremonde_coeur_boss.py), each in the arena of its room type
# (outremonde_salles.champion and seigneur: the beast under its shell, three timed levers, the alcove; their entry « coeur »),
# spread along the region from its entry to the far end of its band.
BOSS = [("champion", 1), ("seigneur", 1), ("champion", 2), ("seigneur", 2), ("champion", 3), ("seigneur", 3),
        ("champion", 4), ("seigneur", 4), ("seigneur", 5)]
BOSS_ESSAIS = 60  # the rooms tried for each, in its stretch
BOUTIQUES = 110   # Lumen's stall (outremonde_salles.etal 1), one for about that many rooms of the band
BOUTIQUE_ESSAIS = 30
# The chests of the band (G.progression_bande: one for about 50 rooms, its bronze key before it on the way), in turn.
BUTINS = [[["eclat", 30], ["gfiole", 1]], [["bombe", 3], ["eclat", 20]], [["fiole", 2], ["eclat", 25]],
          [["frecep", 1], ["eclat", 20]], [["eclat", 40]]]

_genre = {}  # room -> its kind (a neighbour is never of the same)


# ----------------------------------------------------------------------------------------------------------- the plan
def _rng(R, quoi=""):
    return random.Random("outremonde coeur %s %s" % (R.id, quoi))


def _salles(G):
    """The rooms of its own grid (800 salles par région: those of its band, G.bande_neuve, have their own progression)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    return sorted((r for r in G.rooms if G.region(r) == ID and not neuve(r)), key=lambda r: (G.depth.get(r, 0), r))


def _toutes(G):
    return sorted((r for r in G.rooms if G.region(r) == ID), key=lambda r: (G.depth.get(r, 0), r))


def _chemin(G):
    """The rooms from the entry (the room below the couture) to the chamber, in order."""
    out, r = [], "chambre"
    while r and G.region(r) == ID:
        out.append(r)
        r = G.parent.get(r)
    return out[::-1]


def _plan(G):
    """Where the chests and their keys go: from the tree alone."""
    ch = _chemin(G)
    route = ch[1:-1]  # the entry and the chamber aside
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises and r not in G.hidden]
    fond = [r for r in hors if not G.children.get(r)]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(COFFRES)]
    cles = (route + [r for r in hors if r not in coffres])[:len(coffres)]
    plan = {"chemin": ch, "coffres": coffres, "cles": cles, "bande_coffres": [], "bande_cles": []}
    if hasattr(G, "progression_bande"):  # 800 salles par région: its band's chests and keys
        bande = G.progression_bande(ID)
        plan["bande_coffres"], plan["bande_cles"] = bande["coffres"], bande["cles"]
    if _candidats.get("G") is not G:  # one world: its candidates once (this plan is asked again at every room)
        _candidats.update(G=G, boss=_boss_candidates(G, plan), boutiques=_boutiques(G, plan))
    plan["boss"], plan["boutiques"] = _candidats["boss"], _candidats["boutiques"]
    return plan


_candidats = {}
_ou = {}         # boss (type, variant) -> its room, in this pass of the world
_vus = set()     # the rooms built in this pass
_etals = set()   # the rooms Lumen's stall took, in this pass


def _libres(G, plan):
    """The rooms of one cell of the whole region that the plan keeps nothing in, by depth (the entry, a couture, a balise,
    a hidden room aside)."""
    pris = set(plan["chemin"]) | set(plan["coffres"]) | set(plan["cles"]) | set(plan["bande_coffres"]) | set(plan["bande_cles"])
    cachees = getattr(G, "hidden", ())
    out = [r for r in _toutes(G) if G.rooms[r].cases == (1, 1) and r not in pris and r not in G.balises and r not in cachees
           and not getattr(G.rooms[r], "couture", None)]
    return sorted(out, key=lambda r: (G.depth.get(r, 0), r))


def _boss_candidates(G, plan):
    """The nine bosses besides Le Cœur lui-même: {(type, variant): [rooms]}. The free rooms of one cell, cut in nine stretches
    from the entry to the far end: each boss its stretch, tried room after room in the order the rooms are built (the
    first one its arena fits in takes it)."""
    libres = _libres(G, plan)
    out = {}
    n = len(BOSS)
    for i, quoi in enumerate(BOSS):
        a, b = len(libres) * i // n, len(libres) * (i + 1) // n
        tranche = libres[a + (b - a) // 3:b] + libres[a:a + (b - a) // 3]  # from a third into its stretch (no two side by side)
        tranche += libres[b:b + (b - a)] if i + 1 < n else libres[max(0, a - (b - a)):a]  # and the next one, if none fits
        out[quoi] = sorted(tranche[:BOSS_ESSAIS], key=lambda r: (G.age.get(r, 0), G.depth.get(r, 0), r))
    return out


def _boutiques(G, plan):
    """Lumen's stalls in the band: [[rooms tried], ...], one list for about BOUTIQUES rooms, by depth (never a boss's)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    boss = {r for rs in _boss_candidates(G, plan).values() for r in rs[:6]}
    libres = [r for r in _libres(G, plan) if neuve(r) and r not in boss]
    n = max(1, sum(1 for r in G.rooms if G.region(r) == ID and neuve(r)) // BOUTIQUES) if libres else 0
    out = []
    for i in range(n):
        a, b = len(libres) * i // n, len(libres) * (i + 1) // n
        out.append(libres[(a + b) // 2:b][:BOUTIQUE_ESSAIS] + libres[a:(a + b) // 2][:BOUTIQUE_ESSAIS])
    return out


# -------------------------------------------------------------------------------------------------------- the tools
def _sol(R, x0, x1, y):
    """A place to stand (creatures, peupler)."""
    R.coeur_sols.append((x0, x1, y))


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


def _coffre(R, G, sorte, butin):
    L, F = G.L, R.F
    x = _place(R, 4, 5, 3)
    assert x is not None, "%s : pas de place pour le coffre" % R.id
    c = L.obj("om_coffre", [x * G.T + 16, F * G.T - 32, 32, 32], props={"sorte": sorte, "butin": butin})
    L.light(x + 2, F - 2, ROSE, 60, 0.1)
    R.take(x - 1, F - 5, x + 5, F)
    return c


def _cle(R, G, objet):
    L, F = G.L, R.F
    x = _place(R, 3, 5, 2)
    assert x is not None, "%s : pas de place pour la clé" % R.id
    k = L.obj("om_objet", [x * G.T + 24, F * G.T - 28, 16, 16], props={"objet": objet, "n": 1})
    R.take(x - 1, F - 5, x + 4, F)
    return k


def _ambiance(R, G, rng):
    L = G.L
    L.emitter(R.X0, R.Y0, R.x1, R.F, "fireflies", 0.5)
    for i in range(R.cases[0] * R.cases[1] + 1):
        L.light(rng.uniform(R.X0 + 6, R.x1 - 6), rng.uniform(R.Y0 + 6, R.F - 8), FILS[rng.randrange(8)] if i % 2 else ORCHIDEE,
                130, 0.12)


def _pilier(R, G, x, w, h):
    L, F = G.L, R.F
    L.solid(x, F - h, x + w, F, CHAIR)
    R.take(x - 1, F - h - 4, x + w + 1, F)
    _sol(R, x, x + w, F - h)


# ------------------------------------------------------------------------------------------------------- the kinds
def _battantes(R, G, rng, x0, x1, y_bas, y_haut, n=4):
    """A stair of beating slabs (beat_platform) from y_bas up to y_haut between x0 and x1: two beats a bar, as the Cœur
    (on 0.9 s of 1.6 s, each the next a little later); a braid ledge at the top keeps the shards. Rends the top."""
    L = G.L
    if x1 - x0 < 12 or y_bas - y_haut < 6:
        return None
    pas = (y_bas - y_haut) / n
    sens = rng.choice((1, -1))
    for i in range(n):
        y = round(y_bas - pas * (i + 1))
        u = (i + 0.5) / n
        x = round(x0 + 2 + (x1 - x0 - 8) * (u if sens > 0 else 1 - u))
        if not R.free(x - 1, y - 4, x + 5, y + 1):
            return None
    tops = []
    for i in range(n):
        y = round(y_bas - pas * (i + 1))
        u = (i + 0.5) / n
        x = round(x0 + 2 + (x1 - x0 - 8) * (u if sens > 0 else 1 - u))
        L.beat_platform(x, y, 4, period=1.6, on=0.9, offset=round(0.2 * i, 2), warn=0.3)
        R.take(x - 1, y - 4, x + 5, y + 1)
        tops.append((x, y))
    x, y = tops[-1]
    G.shards_over(x, x + 4, y - 1.5, 3)
    return tops[-1]


def _pouls(R, G, rng):
    """Conveyors of flesh along the floor, one way then the other; above, stairs of beating slabs to the shards."""
    L, F = G.L, R.F
    hauts = _travees(R, 18, 20)[:2]  # before the floor is laid: the conveyors take it
    for a, b in _travees(R, 8, 12):
        x, s = a + 2, rng.choice((-1, 1))
        while x + 8 <= b - 2:
            w = min(b - 2 - x, rng.randint(8, 14))
            L.conveyor(x, x + w, F, s * rng.choice((50, 60, 70)))
            R.take(x, F - 4, x + w, F)
            _sol(R, x, x + w, F)
            x, s = x + w + rng.randint(2, 5), -s
    for a, b in hauts:
        _battantes(R, G, rng, a, b, F - 2, F - 14)


def _souffle(R, G, rng):
    """Wind of the Conduits along the floor (it pushes, never kills: one walks against it, slowly); above, ledges of
    the Forge's slag that give way, shards on them."""
    L, F = G.L, R.F
    hauts = _travees(R, 16, 16)[:2]
    for a, b in _travees(R, 8, 14):
        x = a + 2
        while x + 12 <= b - 2:
            w = min(b - 2 - x, rng.randint(10, 16))
            L.current(x, F - 4, x + w, F, rng.choice(("left", "right")), 80)
            R.take(x, F - 5, x + w, F)
            G.shards_over(x + 2, x + w - 2, F - 1.5, 3)
            _sol(R, x, x + w, F)
            x += w + rng.randint(3, 6)
    for a, b in hauts:
        x, y = a + 2, F - 6
        while x + 5 <= b - 2 and y > R.Y0 + 8:
            y -= rng.choice((3, 4))
            if not R.free(x - 1, y - 4, x + 5, y + 1):
                break
            L.crumble(x, y, 4, delay=0.45, respawn=2.5, style="basalt")
            R.take(x - 1, y - 4, x + 5, y + 1)
            if rng.random() < 0.5:
                G.shards_over(x, x + 4, y - 1.5, 2)
            x += rng.randint(5, 7)


def _fils(R, G, rng):
    """Pillars of flesh-stone on the floor, and platforms running along taut threads between them (moving_platform, back
    and forth), the shards high up on them; a braid ledge at each end of the thread."""
    L, F = G.L, R.F
    hauts = _travees(R, 16, 24)[:2]
    for a, b in _travees(R, 10, 10):
        x = a + rng.randint(2, 4)
        while True:
            w, h = rng.randint(3, 5), rng.choice((2, 3, 3, 4))
            if x + w > b - 2:
                break
            _pilier(R, G, x, w, h)
            x += w + rng.randint(5, 9)
    for a, b in hauts:
        y = F - rng.choice((10, 11, 12))
        x0, x1 = a + 2, b - 2
        if x1 - x0 < 20 or not R.free(x0 - 1, y - 4, x1 + 1, y + 1):
            continue
        L.oneway(x0, x0 + 4, y, TRESSE)
        L.oneway(x1 - 4, x1, y, TRESSE)
        dx = x1 - x0 - 12
        L.moving(x0 + 4, y, 4, dx, 0, speed=50, wait=0.6, phase=round(rng.random(), 2), oneway=True)
        L.data["objects"][-1]["props"]["style"] = TRESSE
        R.take(x0 - 1, y - 4, x1 + 1, y + 1)
        L.light((x0 + x1) / 2, y - 2, FILS[rng.randrange(8)], 90, 0.1)
        G.shards_over(x0, x0 + 4, y - 1.5, 2)
        G.shards_over(x1 - 4, x1, y - 1.5, 2)
        _sol(R, x0, x0 + 4, y)
        _sol(R, x1 - 4, x1, y)


def _envol(R, G, rng):
    """A column of rising air from a vent on the floor (the Mer de nuages) to a braid ledge high in the room, shards up
    there; low pillars elsewhere."""
    L, F = G.L, R.F
    x = _place(R, 4, 22, 3, rng)
    hy = max(R.Y0 + 6, F - 20)
    if x is not None:
        cotes = [c for c in (x - 10, x + 6) if R.X0 + 3 <= c and c + 8 <= R.x1 - 3 and R.free(c - 1, hy - 5, c + 9, hy + 1)]
        if cotes:
            c = rng.choice(cotes)
            L.updraft(x, x + 4, hy - 4, F, strength=230)
            R.take(x - 1, hy - 4, x + 5, F)
            L.oneway(c, c + 8, hy, TRESSE)
            R.take(c - 1, hy - 5, c + 9, hy + 1)
            G.shards_over(c + 1, c + 7, hy - 1.5, 4)
            L.light(c + 4, hy - 3, ORCHIDEE, 80, 0.1)
            _sol(R, c, c + 8, hy)
    for a, b in _travees(R, 8, 12):
        x = a + rng.randint(3, 6)
        while x + 4 <= b - 3:
            _pilier(R, G, x, rng.randint(3, 4), rng.choice((2, 3)))
            x += rng.randint(10, 16)


def _vannes(R, G, rng):
    """A pair of pipes from the floor up to a ledge of flesh-stone high in the room (Down on a mouth), shards up there;
    beating slabs climb there too, for those who keep the beat."""
    L, F, T = G.L, R.F, G.T
    hauts = _travees(R, 16, 20)[:1]
    x = _place(R, 4, 8, 2, rng)
    if x is None:
        return _fils(R, G, rng)
    hy = max(R.Y0 + 6, F - 18)
    cotes = [c for c in range(R.X0 + 3, R.x1 - 12) if abs(c - x) >= 14 and R.free(c - 1, hy - 5, c + 11, hy + 1)]
    if not cotes:
        return _fils(R, G, rng)
    c = rng.choice(cotes)
    L.solid(c, hy, c + 10, hy + 1, CHAIR)
    R.take(c - 1, hy - 5, c + 11, hy + 1)
    a = L.obj("pipe", [(x + 1) * T, (F - 2) * T, 2 * T, 2 * T], props={"link": ""})
    b = L.obj("pipe", [(c + 1) * T, (hy - 2) * T, 2 * T, 2 * T], props={"link": a})
    next(o for o in L.data["objects"] if o["id"] == a)["props"]["link"] = b
    R.take(x - 1, F - 6, x + 5, F)
    G.shards_over(c + 4, c + 9, hy - 1.5, 4)
    L.light(c + 5, hy - 3, ROSE, 70, 0.1)
    _sol(R, c, c + 10, hy)
    for a0, b0 in hauts:
        _battantes(R, G, rng, a0, b0, F - 2, F - 12, 3)


GENRE = {"pouls": _pouls, "souffle": _souffle, "fils": _fils, "envol": _envol, "vannes": _vannes}


# ------------------------------------------------------------------------------------------------------------- build
SERRURE = ("La serrure du Cœur : la clé du Cœur l'ouvre. Le Prisme la garde, au fond des Cavernes de cristal.")


def _serrure(R, G):
    """The entry of the Cœur (the room below the couture, R.couture: the pipe Nova comes out of): the pipe's landing shut
    between two locks (om_serrure « clecoeur »), from the floor to the ceiling, 2 tiles wide each, on each side of it. A
    lock opens to a player carrying the Clé du Cœur (the Prisme's gift, outremonde_cristal.py) and stays open; the key
    stays in the bag. The ceiling of the entry is the cut between the files: no hole over the landing."""
    hx = getattr(R, "couture", None)
    if hx is None:
        return
    L, T, W = G.L, G.T, G.HOLE_W
    x0, x1 = hx - 5, hx + W + 3  # outside what the pipe's landing keeps free (trou: hx - 3 .. hx + W + 3)
    assert not any(x0 < h + W and h < x1 + 2 for h, way in R.holes if way == "n"), "%s : un trou au-dessus de la serrure" % R.id
    for x in (x0, x1):
        L.obj("om_serrure", [x * T, R.Y0 * T, 2 * T, (R.F - R.Y0) * T], "gameplay", {"objet": "clecoeur"})
        R.take(x - 1, R.Y0, x + 3, R.F)
    L.sign(hx - 1.5, R.F, SERRURE)  # inside, beside the pipe: read on arrival
    L.light(hx + W / 2, R.F - 4, ROSE, 90, 0.2)


def _catalogue(R, G, kind, v, graine, musique=None):
    """A room type of the catalogue (outremonde_salles: champion, seigneur, etal), laid as the catalogue lays it, in the
    region's flesh-stone and braid ledges; False, all as before, if it does not fit. Such a room is chosen by the plan, not
    drawn: the rules of the draw (how many of a type, how far apart) do not judge it here."""
    import outremonde_salles as S
    L, K = G.L, G.K
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    outils = K.ROCK, K.BRANCH, K.essai
    K.ROCK, K.BRANCH, K.essai = CHAIR, TRESSE, (kind, v)
    K.interdit = lambda R_, f: None  # (the instance's, over the method: for this room only)
    random.seed("outremonde coeur %s %s %s %d" % (graine, R.id, kind, v))
    try:
        S.TYPES[kind].batir(K, R, v)
        del K.interdit
        # Built, it is judged as K.verifier will judge it once the world is made (two rooms that shut Nova in, far apart…):
        # a fault, and it is undone here, the boss going on to its next room.
        faute = K.interdit(R, R.fiche) if getattr(R, "fiche", None) else None
        if faute:
            raise S.Impossible(faute)
    except S.Impossible as e:
        if os.environ.get("OM_COEUR_BOSS"):  # (what keeps a boss out of a room, when asked)
            print("coeur : %s %d refusé dans %s : %s" % (kind, v, R.id, e))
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
        if o["type"] == "combat_zone" and musique:
            o["props"]["music"] = musique
    return True


def _arene(R, G, quoi):
    """The arena of a boss (outremonde_salles.champion or seigneur, variant v, their entry « coeur »), with the Cœur's lights."""
    if not _catalogue(R, G, quoi[0], quoi[1], "boss", "music/singularis_boss.ogg"):
        return False
    rng = _rng(R, "arene")
    for i in range(1 + R.cases[0] * 3):
        G.L.light(R.X0 + 5 + i * 10, R.Y0 + 5 + (i % 3) * 7, FILS[rng.randrange(8)], 110, 0.18)
    G.L.emitter(R.X0, R.Y0, R.x1, R.F, "fireflies", 0.9)
    return True


def batir(R, G):
    _serrure(R, G)
    plan = _plan(G)
    rng = _rng(R)
    if R.id in _vus:  # built again: a new pass of the world, its bosses placed again
        _vus.clear()
        _ou.clear()
        _etals.clear()
    _vus.add(R.id)
    R.__dict__.pop("coeur_sols", None)  # (peupler: nothing of the region's own in an arena)
    for quoi, salles in plan["boss"].items():  # a boss, in the first room of its stretch its arena fits in
        if R.id in salles and quoi not in _ou and _arene(R, G, quoi):
            _ou[quoi] = R.id
            _genre[R.id] = "arene"
            print("coeur : %s %d dans %s (%d/%d)" % (quoi[0], quoi[1], R.id, len(_ou), len(BOSS)))
            return
    for i, salles in enumerate(plan["boutiques"]):  # Lumen's stall, in the first room of its stretch it fits in
        if R.id in salles and not any(r in _etals for r in salles) and _catalogue(R, G, "etal", 1, "boutique %d" % i):
            _etals.add(R.id)
            _genre[R.id] = "etal"
            return
    R.coeur_sols = []
    gardes = []
    if R.id in plan["coffres"]:
        sorte, butin = COFFRES[plan["coffres"].index(R.id)]
        gardes.append(_coffre(R, G, sorte, butin))
    if R.id in plan["cles"]:
        gardes.append(_cle(R, G, CLE[COFFRES[plan["cles"].index(R.id)][0]]))
    if R.id in plan["bande_coffres"]:
        k = plan["bande_coffres"].index(R.id)
        gardes.append(_coffre(R, G, "bois", BUTINS[k % len(BUTINS)]))
    if R.id in plan["bande_cles"]:
        gardes.append(_cle(R, G, "clebronze"))
    _ambiance(R, G, rng)
    if R.id == plan["chemin"][0]:  # the entry: a halte, a few pillars, nothing that bites, what the region asks
        _genre[R.id] = "entree"
        x = _place(R, 3, 5, 2) or R.X0 + 6
        G.L.sign(x + 1, R.F, ENTREE)
        R.take(x - 1, R.F - 5, x + 4, R.F)
        _fils(R, G, rng)
    else:
        voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
        choix = [g for g in GENRES if g not in voisins] or list(GENRES)
        genre = choix[rng.randrange(len(choix))]
        _genre[R.id] = genre
        GENRE[genre](R, G, rng)
    # Upward: tiers of braid ledges (the double jump), shards on some.
    made = G.tiers(R)
    for x0, x1, y in rng.sample(made, min(len(made), 2 + R.cases[1])):
        G.shards_over(x0, x1, y - 1.5, min(3, x1 - x0 - 1))
        _sol(R, x0, x1, y)
    _preuves(R, G, [i for i in gardes if i])


# ------------------------------------------------------------------------------------------------------- creatures
_rangs = {}  # room -> its rank in the whole region (by depth), for one world


def peupler(R, G, m):
    """3 to 9 creatures by the room's size, by draws of their own (nothing else moves): on the floor and the pillars, a
    Chapelet or a Valvule rooted on the floor (one, in a room of two cells or more, far from the passages) and the flyers
    in the air."""
    if m.get("type") or not hasattr(R, "coeur_sols"):
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde coeur peuple " + R.id)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 9)
    pris = []

    def loin(x, y):
        return all(abs(x - a) >= 5 or abs(y - b) >= 3 for a, b in pris)

    def pose(kind, x, y, patrol):
        if R.balise is not None and abs(x - R.balise) < patrol + 18:
            return False
        L.enemy(kind, x, y, patrol_tiles=patrol, face_left=rng.random() < 0.5)
        pris.append((x, y))
        return True
    poses, poses_kinds = 0, []
    # Each kind in turn from room to room (by the room's rank in the region): every creature of the bestiary is met.
    if _rangs.get("G") is not G or R.id not in _rangs:  # (its band too: a rank of 0 for all its rooms gave them the same kinds)
        _rangs.clear()
        _rangs.update({r: i for i, r in enumerate(_toutes(G))}, G=G)
    rang = _rangs.get(R.id, 0)
    tour = lambda kinds, k: kinds[(rang + k) % len(kinds)]
    dedans = lambda x: R.X0 + 8 <= x <= R.x1 - 8
    sols = [s for s in R.coeur_sols if s[1] - s[0] >= 3 and dedans((s[0] + s[1]) / 2)]
    sols += [(x, x + 6, F) for x in G.floor_spots(R, 6) if dedans(x + 3)][::4]
    au_sol = max(1, veut * 2 // 3)
    if R.cases[0] * R.cases[1] >= 2:
        xs = [x for x in G.floor_spots(R, 8) if R.X0 + 20 <= x <= R.x1 - 28]
        if xs and pose(tour(RACINE, 0), rng.choice(xs) + 4, F, 0):
            poses += 1
    for x0, x1, y in rng.sample(sols, len(sols)):
        if poses >= au_sol:
            break
        x = (x0 + x1) / 2
        kind = ECHO if rang % 4 == 0 and not any(k == ECHO for k in poses_kinds) else tour(SOL, poses)
        if loin(x, y) and pose(kind, x, y, max(0, (x1 - x0 - 2) // 2)):
            poses_kinds.append(kind)
            poses += 1
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.F - 22, R.F - 8, 3) if R.free(x - 1, y - 2, x + 2, y + 1)]
    vols = 0
    for x, y in rng.sample(air, len(air)):
        if poses >= veut or vols >= max(1, veut // 3):
            break
        if loin(x, y) and pose(tour(AIR, vols), x, y, 3):
            poses += 1
            vols += 1
    return poses


# ------------------------------------------------------------------------------------------------------------ the den
def antre(R, G):
    """Le Cœur lui-même in his chamber (docs/OUTREMONDE.md, « Le Cœur de l'Outremonde ») : the whole floor for his beats
    (the ground beats with him: jump on the beat), his pulse (rings with a gap), his taut threads and his drops; four braid
    ledges to leave the floor when he beats, none over him. The crystal heart on the door's landing once he is beaten:
    he gives nothing else, the Outremonde ends with him."""
    L, F = G.L, R.F
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    s = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - s * 18
    boss = L.enemy("coeur_lui_meme", hx, F, patrol_tiles=6, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 10, F - 10, hx + 10, F)
    for u, y in ((12, 5), (22, 9), (32, 5), (42, 9)):  # off the floor when the ground beats
        x = near + s * u
        L.oneway(x - 3, x + 3, F - y, TRESSE)
        R.take(x - 4, F - y - 3, x + 4, F - y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/singularis_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + s * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # his to give, on the door's landing: taken on the way out
    L.orb("health_orb", near + s * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "hint", "params": {
        "text": "Le Cœur lui-même bat plus doucement, puis se tait. Ses huit fils se dénouent : l'Outremonde n'a plus "
                "rien à te cacher.", "duration": 6.0}}])
    for i in range(12):
        L.light(R.X0 + 6 + i * 5.5, R.Y0 + 6 + (i % 3) * 9, FILS[i % 8], 120, 0.15)
    L.light((R.X0 + R.x1) / 2, R.F - 12, ORCHIDEE, 220, 0.2)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "fireflies", 0.8)
