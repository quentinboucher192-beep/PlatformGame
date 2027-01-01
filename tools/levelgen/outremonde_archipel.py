"""L'Archipel des lunes (rangées ARCHIPEL et plus ; antre « orbites », La Fileuse d'orbites, qui garde le plan de la Lunette).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène de la gardienne.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

De petites lunes dans le vide, de régolithe pâle (moon_regolith), des éclats de lune pour corniches (moon_shard). Le sol
de chaque salle se traverse à pied et au double saut : ce que la région ajoute est au-dessus, pour qui le veut.
  lunes    une ou deux mini-planètes (mini_planet) en l'air, leur ceinture d'éclats ; un éclat de lune sous chacune
           pour y sauter ; on en fait le tour, on en repart d'un saut ;
  ancres   des points de grappin (grapple_point) en l'air, des éclats entre eux, une corniche haute que le Grappin atteint ;
  rochers  des rochers de régolithe au sol, des éclats dessus ;
  crateres des cratères au sol, hérissés d'épines, à sauter ; des éclats au-dessus de chacun.
Le plan, sur le chemin de l'entrée à l'antre : la tablette du Grappin au début (sa leçon : deux ancres à la suite au-dessus
d'un cratère), celle de la Bombe plasma dans la salle d'avant l'antre (sa leçon : une roche fissurée derrière une
corniche, des éclats derrière elle) ; trois coffres de bois hors du chemin, leurs clés de bronze sur le chemin, avant eux.
Les créatures du bestiaire de l'Archipel (docs/OUTREMONDE.md, « L'Archipel des lunes ») : six volent (les mini-planètes
n'attirent que Nova), la Cratérelle tient le sol, le Sautelune saute d'un bout à l'autre.
Ses propres tirages (random.Random(« outremonde archipel » + salle)) ; G.tiers, les étages d'éclats vers le haut, est
celui du générateur (comme pour les Conduits).
"""
import copy
import math
import os
import random

ID = "archipel"
OUVERTE = False  # True at the release that opens the region (outremonde.py --ouvrir archipel to try it before)
GRANDE = 760  # 800 salles par région (1er janvier): a band of about that many rooms under its grid (outremonde.py, GRANDES)
# Its rows of the grid, from its first row (outremonde.py: ARCHIPEL), 23 columns, the letters of GRID. 36 rooms, the den of
# La Fileuse d'orbites (O, two cells) at the end, by a door on its side.
GRILLE = [
    "....RaaRbbRRccRddR.....",
    "....e..RbbR..ffRgg.....",
    "....e.hhR...ii.Rgg.....",
    "....RjjR..kllRR..m.....",
    ".....jj.nnkll.RR.m.....",
    "......pppRqq...ROO.....",
]

ROC, ECLAT = "moon_regolith", "moon_shard"
OPALE = "#86d8d2"
LUNE = "#ece8d6"
BOIS = [[["eclat", 20]], [["fiole", 1], ["eclat", 10]], [["bombe", 2], ["piece", 1]]]  # the three chests, from the entry on
GRAPPIN = "Le Grappin : vise une ancre et lance-le. D'une lune à l'autre, les ancres remplacent le sol."
BOMBE = ("La Bombe plasma : elle rebondit et fait le tour d'une petite lune. Lance-la pour le rebond : "
         "une roche fissurée derrière un angle ne lui résiste pas.")
GENRES = ("lunes", "ancres", "rochers", "crateres", "filins", "geysers", "eclipse")
SOL = ("sautelune", "sautelune", "regolard", "gravilune", "astroche", "phasmelune")
AIR = ("lunule", "lunule", "hameconne", "cometon", "eclipsine", "orbitelle", "bolidon", "maregrise", "selenelle", "nebulin",
       "fusetoile", "crochelune")
TOURELLES = ("volcanule", "craterelle")  # what stands still on a floor (a crater that spits, the mines' layer)
# 1er janvier: the nine other bosses (tools/contentgen/outremonde_archipel_boss.py), each in the arena of its room type
# (outremonde_salles.champion and seigneur: the beast under its shell, three timed levers, the alcove), spread along the region,
# its band included: the rooms are chosen from the tree (never from a place: the region moves when it opens).
BOSS = [("champion", 1), ("seigneur", 1), ("champion", 2), ("seigneur", 2), ("champion", 3), ("seigneur", 3),
        ("champion", 4), ("seigneur", 4), ("seigneur", 5)]
BOSS_ESSAIS = 60  # the rooms tried for each, in its stretch
BOUTIQUE = 100    # a shop of Lumen (om_marchand « epicerie ») for about that many rooms of the band, next to a balise
LUMEN = "Lumen vend aussi ici : mêmes articles qu'au Seuil, au même tarif. Les éclats sont la monnaie."

_genre = {}  # room -> its kind (a neighbour is never of the same)
_ou = {}     # boss (type, variant) -> its room, in this pass of the world
_vus = set() # the rooms built in this pass
_boss = {}   # room -> the boss (type, variant) whose arena it holds, None if it tried and it did not fit
_candidats = {}


# ----------------------------------------------------------------------------------------------------------- the plan
def _rng(R, quoi=""):
    return random.Random("outremonde archipel %s %s" % (R.id, quoi))


def _salles(G):
    """The rooms of its own grid (800 salles par région: those of its band, G.bande_neuve, have their own progression)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    return sorted((r for r in G.rooms if G.region(r) == ID and not neuve(r)), key=lambda r: (G.depth.get(r, 0), r))


def _chemin(G):
    """The rooms from the entry (the first room of the region the world reaches) to the den, in order."""
    out, r = [], "orbites"
    while r and G.region(r) == ID:
        out.append(r)
        r = G.parent.get(r)
    return out[::-1]


def _plan(G):
    """Where the tablets, the chests and their keys go: from the tree alone."""
    ch = _chemin(G)
    route = ch[:-1]  # the den aside
    grappin = route[max(1, min(len(route) - 2, round(len(ch) * 0.2)))]
    bombe = route[-1]
    neuve = getattr(G, "bande_neuve", lambda r: False)
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises]
    fond = [r for r in hors if not [c for c in G.children.get(r, ()) if not neuve(c)]]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(BOIS)]
    cles = [r for r in route[1:] if r not in (grappin, bombe)]
    cles = (cles + [r for r in hors if r not in coffres + cles])[:len(coffres)]
    if hasattr(G, "progression_bande"):  # 800 salles par région: its band's chests and keys
        bande = G.progression_bande(ID)
        coffres, cles = coffres + bande["coffres"], cles + bande["cles"]
    plan = {"chemin": ch, "grappin": grappin, "bombe": bombe, "coffres": coffres, "cles": cles}
    if _candidats.get("G") is not G:  # one world: its candidates once (this plan is asked again at every room)
        _candidats.update(G=G, boss=_boss_candidates(G, plan), boutiques=_boutiques(G, plan))
    plan["boss"], plan["boutiques"] = _candidats["boss"], _candidats["boutiques"]
    return plan


def _libres(G, plan):
    """The rooms of one cell of the whole region (its band too) the plan keeps nothing in, by depth."""
    pris = set(plan["chemin"]) | set(plan["coffres"]) | set(plan["cles"])
    cachees = set(getattr(G, "hidden", ()))
    out = [r for r in G.rooms if G.region(r) == ID and G.rooms[r].cases == (1, 1) and r not in pris and r not in G.balises
           and r not in cachees and not getattr(G.rooms[r], "couture", None) and r != "orbites"]
    return sorted(out, key=lambda r: (G.depth.get(r, 0), r))


def _boss_candidates(G, plan):
    """The nine bosses besides the Fileuse: {(type, variant): [rooms]}. The free rooms of one cell (_libres) cut in nine
    stretches from the entry to the far end: each boss its stretch, tried room after room in the order the rooms are built
    (the first one its arena fits in takes it)."""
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
    """The rooms that may hold a shop of Lumen: in the band, one cell, next to a balise (the etal of the catalogue), one
    list for each hundred rooms of the band, by depth (the first that has room takes it)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    bande = [r for r in _libres(G, plan) if neuve(r) and any(n in G.balises for n in G.way.get(r, ()))]
    n = max(1, sum(1 for r in G.rooms if G.region(r) == ID and neuve(r)) // BOUTIQUE) if bande else 0
    return [bande[len(bande) * i // n:len(bande) * (i + 1) // n] for i in range(n)]


# -------------------------------------------------------------------------------------------------------- the tools
def _sol(R, x0, x1, y):
    """A place to stand (creatures, peupler)."""
    R.archipel_sols.append((x0, x1, y))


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


def _tablette(R, G, power, text):
    """The tablet on its plinth of regolith (12 tiles of floor); in a room whose floor the passages crowd, on the bare floor
    (8 tiles: a narrow room of the band)."""
    L, F = G.L, R.F
    x = _place(R, 12, 9, 2)
    if x is None:
        x = _place(R, 8, 6, 0)
        assert x is not None, "%s : pas de place pour la tablette (%s %s)" % (R.id, R.doors, R.holes)
        t = L.power(x + 4, F - 1.5, power, text)
        L.light(x + 4, F - 4, "#ffd98a", 150, 0.12)
        R.take(x, F - 6, x + 8, F)
        return t
    L.solid(x + 3, F - 2, x + 9, F, ROC)
    t = L.power(x + 6, F - 3.5, power, text)
    L.light(x + 6, F - 5, "#ffd98a", 150, 0.12)
    R.take(x - 1, F - 9, x + 13, F)
    _sol(R, x + 3, x + 9, F - 2)
    return t


def _coffre(R, G, butin):
    L, F = G.L, R.F
    x = _place(R, 4, 5, 3)
    if x is None:
        x = _place(R, 4, 4, 0)
    if x is None:  # a narrow room of the band whose passages take the floor: the generator's catch-up lays it elsewhere
        return None
    c = L.obj("om_coffre", [x * G.T + 16, F * G.T - 32, 32, 32], props={"sorte": "bois", "butin": butin})
    L.light(x + 2, F - 2, OPALE, 60, 0.1)
    R.take(x - 1, F - 5, x + 5, F)
    return c


def _cle(R, G):
    L, F = G.L, R.F
    x = _place(R, 3, 5, 2)
    if x is None:
        x = _place(R, 3, 4, 0)
    if x is None:  # (the generator's catch-up lays it elsewhere)
        return None
    k = L.obj("om_objet", [x * G.T + 24, F * G.T - 28, 16, 16], props={"objet": "clebronze", "n": 1})
    R.take(x - 1, F - 5, x + 4, F)
    return k


def _ambiance(R, G, rng):
    L = G.L
    L.emitter(R.X0, R.Y0, R.x1, R.F, "fireflies", 0.3)
    for _ in range(R.cases[0] * R.cases[1] + 1):
        L.light(rng.uniform(R.X0 + 6, R.x1 - 6), rng.uniform(R.Y0 + 6, R.F - 8), OPALE, 130, 0.1)


def _lune(R, G, cx, cy, rf, core, rng):
    """A small planet (mini_planet): its field a circle of `rf` tiles around (cx, cy), empty of tiles (taken); a belt of
    shards around its core (its top left out: out of reach but by the planet itself); an éclat de lune under the field to jump in
    from."""
    L, T = G.L, G.T
    L.obj("mini_planet", [(cx - rf) * T, (cy - rf) * T, 2 * rf * T, 2 * rf * T], "gameplay",
          {"core": core, "spin": rng.choice((-12, -8, 8, 12))})
    R.take(cx - rf, cy - rf, cx + rf, cy + rf)
    ceinture = core / T + 1.6
    for k in range(8):  # the belt, but its top: those two are out of a double jump's reach from the éclat below
        a = 2 * math.pi * k / 8 + math.pi / 8
        if math.sin(a) > -0.5:
            L.shard(cx + ceinture * math.cos(a), cy + ceinture * math.sin(a))
    L.light(cx, cy, LUNE, 40 + rf * 12, 0.05)
    y = cy + rf + 3
    if y <= R.F - 4 and R.free(cx - 4, y - 3, cx + 4, y + 1):
        L.oneway(cx - 3, cx + 3, y, ECLAT)
        R.take(cx - 4, y - 3, cx + 4, y + 1)
        _sol(R, cx - 3, cx + 3, y)


def _arene(R, G, quoi):
    """The arena of a boss (outremonde_salles.champion or seigneur, variant v, their entry « archipel »), laid as the catalogue
    lays it, in the region's regolith and shards; False, all as before, if it does not fit. A boss room is chosen by the plan,
    not drawn: the rules of the draw (how many of a type, how far apart) do not judge it here."""
    import outremonde_salles as S
    L, K = G.L, G.K
    kind, v = quoi
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    outils = K.ROCK, K.BRANCH, getattr(K, "essai", None)
    K.ROCK, K.BRANCH, K.essai = ROC, ECLAT, quoi
    K.interdit = lambda R_, f: None  # (the instance's, over the method: for this room only)
    random.seed("outremonde archipel boss %s %s %d" % (R.id, kind, v))
    try:
        S.TYPES[kind].batir(K, R, v)
        del K.interdit
        # Built, it is judged as K.verifier will judge it once the world is made: a fault, and it is undone here, the boss
        # going on to its next room.
        faute = K.interdit(R, R.fiche) if getattr(R, "fiche", None) else None
        if faute:
            raise S.Impossible(faute)
    except S.Impossible as e:
        if os.environ.get("OM_ARCHIPEL_BOSS"):  # (what keeps a boss out of a room, when asked)
            print("archipel : %s %d refusé dans %s : %s" % (kind, v, R.id, e))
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
            o["props"]["music"] = "music/nyxara_boss.ogg"  # the Fileuse's: the music of the Archipel's bosses
    for i in range(1 + R.cases[0] * 3):
        L.light(R.X0 + 5 + i * 10, R.Y0 + 5 + (i % 3) * 7, LUNE, 110, 0.06)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "fireflies", 0.5)
    return True


def _boutique(R, G):
    """A shop of Lumen (om_marchand « epicerie », as the etal of the catalogue): 14 tiles of floor, lamps, its sign; the way
    to it proved. None if the floor has no room."""
    L, F, T = G.L, R.F, G.T
    x = _place(R, 14, 7, 1)
    if x is None:
        return None
    R.take(x, F - 7, x + 14, F)
    m = L.obj("om_marchand", [(x + 5) * T, F * T - 72, 96, 72], props={"boutique": "epicerie"})
    L.sign(x + 2, F, LUMEN)
    for dx in (1, 8, 13):
        L.light(x + dx, F - 5, "#ffd98a", 110, 0.08)
    _sol(R, x, x + 14, F)
    return (x + 8, F)


# ------------------------------------------------------------------------------------------------------- the kinds
def _rochers(R, G, rng):
    """Boulders of regolith on the floor, 2 to 5 tiles high, shards on some; a hop from one to the next."""
    L, F = G.L, R.F
    for a, b in _travees(R, 10, 10):
        x = a + rng.randint(2, 4)
        while True:
            w, h = rng.randint(3, 6), rng.choice((2, 3, 3, 4, 5))
            if x + w > b - 2:
                break
            L.solid(x, F - h, x + w, F, ROC)
            R.take(x - 1, F - h - 4, x + w + 1, F)
            _sol(R, x, x + w, F - h)
            if rng.random() < 0.6:
                G.shards_over(x, x + w, F - h - 1.5, min(3, w - 1))
            x += w + rng.randint(4, 8)


def _crateres(R, G, rng):
    """Craters on the floor: a rim of regolith on each side (one tile high), spikes between (2 or 3 tiles: a jump), the
    shards over them."""
    L, F = G.L, R.F
    for a, b in _travees(R, 8, 12):
        x = a + rng.randint(2, 4)
        while x + 7 <= b - 2:
            n = rng.choice((2, 3))
            L.solid(x, F - 1, x + 1, F, ROC)
            L.spikes(x + 1, x + 1 + n, F)
            L.solid(x + 1 + n, F - 1, x + 2 + n, F, ROC)
            R.take(x - 1, F - 5, x + 3 + n, F)
            G.shards_over(x + 1, x + 1 + n, F - 3.5, n)
            _sol(R, x, x + 1, F - 1)
            x += n + 2 + rng.randint(5, 9)


def _lunes(R, G, rng):
    """One or two small planets in the air (two in a room of two cells), and boulders on the floor."""
    F = R.F
    n = 1 + (R.cases[0] * R.cases[1] > 1)
    faites = 0
    for _ in range(40):
        if faites >= n:
            break
        rf = rng.choice((5, 6))
        cx = rng.randint(R.X0 + rf + 4, R.x1 - rf - 4)
        cy = rng.randint(max(R.Y0 + rf + 4, F - 26), F - rf - 9)
        if R.free(cx - rf - 1, cy - rf - 1, cx + rf + 1, cy + rf + 1):
            _lune(R, G, cx, cy, rf, rng.choice((24, 28, 32)), rng)
            faites += 1
    _rochers(R, G, rng)


def _ancres(R, G, rng):
    """Grapple points in the air, shards between them, a high ledge they lead to; boulders on the floor."""
    L, F = G.L, R.F
    y = F - 12
    xs = [x for x in range(R.X0 + 8, R.x1 - 8, 12) if R.free(x - 2, y - 3, x + 3, y + 3)]
    for k, x in enumerate(xs[:2 + R.cases[0]]):
        yy = y - (k % 2) * 3
        L.grapple(x + 0.5, yy)
        R.take(x - 2, yy - 2, x + 3, yy + 2)
        if k:
            G.shards_over(x - 9, x - 3, yy - 1, 3)
    if xs:
        hy = F - 20
        for c in (xs[-1] + 6, xs[0] - 12):
            if R.X0 + 3 <= c and c + 8 <= R.x1 - 3 and R.free(c - 1, hy - 4, c + 9, hy + 1):
                L.solid(c, hy, c + 8, hy + 1, ROC)
                R.take(c - 1, hy - 4, c + 9, hy + 1)
                G.shards_over(c + 1, c + 7, hy - 1.5, 4)
                _sol(R, c, c + 8, hy)
                break
    _rochers(R, G, rng)


def _filins(R, G, rng):
    """Threads between the moons: a pillar of regolith (shards up to its top), and from its top a zip line down over a crater
    to the far side; craters on the floor. The floor still crosses on foot."""
    L, F = G.L, R.F
    _crateres(R, G, rng)
    for sens in rng.sample((1, -1), 2):
        h = rng.choice((8, 10, 12))
        x = R.X0 + 6 if sens > 0 else R.x1 - 9
        bout = x + sens * rng.randint(18, 26)
        a, b = (x - 1, bout + 2) if sens > 0 else (bout - 2, x + 4)
        if not (R.X0 + 3 <= a and b <= R.x1 - 3) or not R.free(x - 1, F - h - 5, x + 4, F) or not R.free(a, F - h - 3, b, F - 4):
            continue
        L.solid(x, F - h, x + 3, F, ROC)
        R.take(x - 1, F - h - 5, x + 4, F)
        for k, y in enumerate(range(F - 4, F - h, -4)):  # éclats de lune up its side, one jump each
            xo = x - 4 if sens > 0 else x + 3
            if R.free(xo - 1, y - 2, xo + 5, y + 1):
                L.oneway(xo, xo + 4, y, ECLAT)
                R.take(xo - 1, y - 3, xo + 5, y + 1)
                _sol(R, xo, xo + 4, y)
        _sol(R, x, x + 3, F - h)
        L.zipline(x + 1.5, F - h - 1, bout, F - 4)
        R.take(a, F - h - 3, b, F - 4)
        G.shards_over(min(x + 1.5, bout) + 2, max(x + 1.5, bout) - 2, (F - h + F - 4) / 2 + 1, 4)
        break


def _geysers(R, G, rng):
    """Vents of moon dust: columns of rising air (updraft) from the floor between boulders, a high ledge of regolith over each
    that the updraft carries Nova to, shards on it; boulders between."""
    L, F = G.L, R.F
    faits = 0
    for a, b in _travees(R, 22, 12):
        x = a + rng.randint(3, 5)
        while x + 8 <= b - 3 and faits < 1 + R.cases[0]:
            h = rng.choice((14, 16, 18))
            if R.free(x - 1, F - h - 4, x + 8, F):
                L.updraft(x + 1, x + 4, F - h - 2, F, strength=rng.choice((230, 260)))
                c = x + 4
                L.solid(c, F - h, c + 4, F - h + 1, ROC)
                G.shards_over(c + 0.5, c + 3.5, F - h - 1.5, 2)
                R.take(x - 1, F - h - 4, x + 8, F)
                _sol(R, c, c + 4, F - h)
                faits += 1
            x += 8 + rng.randint(6, 10)
    _rochers(R, G, rng)


def _eclipse(R, G, rng):
    """An eclipse: the room in shadow (dark_zone), a row of ledges that vanish under the feet high up, shards along it;
    craters on the floor."""
    L, F = G.L, R.F
    L.dark_zone(R.X0, R.Y0, R.x1, R.F, 0.55)
    y = F - 9
    x = R.X0 + 6
    while x + 5 <= R.x1 - 6:
        if R.free(x - 1, y - 3, x + 6, y + 1):
            L.vanish_floor(x, x + 4, y, delay=0.35, respawn=2.5)
            R.take(x - 1, y - 3, x + 6, y + 1)
            G.shards_over(x + 0.5, x + 3.5, y - 1.5, 2)
        x += rng.randint(8, 10)
    _crateres(R, G, rng)


GENRE = {"lunes": _lunes, "ancres": _ancres, "rochers": _rochers, "crateres": _crateres, "filins": _filins,
         "geysers": _geysers, "eclipse": _eclipse}


def _lecon_grappin(R, G, rng):
    """The Grappin's lesson: two anchors in a row over a crater, shards between them."""
    L, F = G.L, R.F
    cx = (R.X0 + R.x1) / 2
    y = F - 11
    for x in (cx - 6, cx + 6):
        if R.free(x - 2, y - 2, x + 2, y + 2):
            L.grapple(x, y)
            R.take(x - 2, y - 2, x + 2, y + 2)
    G.shards_over(cx - 4, cx + 4, y + 1, 4)
    _crateres(R, G, rng)


def _lecon_bombe(R, G, rng):
    """The Bombe plasma's lesson: a high ledge of regolith closed by a cracked rock behind its corner, shards behind it."""
    L, F = G.L, R.F
    hy = F - 8
    for c in (R.x1 - 18, R.X0 + 4):
        if R.free(c - 1, hy - 6, c + 15, hy + 1):
            L.solid(c, hy, c + 14, hy + 1, ROC)
            mur = c + 6 if c > R.X0 + 4 else c + 7
            L.cracked_wall(mur, hy - 4, hy, 1)
            L.solid(c if c > R.X0 + 4 else c + 13, hy - 5, (c if c > R.X0 + 4 else c + 13) + 1, hy, ROC)
            fond = (c + 1, mur) if c > R.X0 + 4 else (mur + 1, c + 13)
            G.shards_over(fond[0] + 0.5, fond[1] - 0.5, hy - 1.5, 4)
            R.take(c - 1, hy - 6, c + 15, hy + 1)
            _sol(R, c, c + 14, hy)
            break
    _rochers(R, G, rng)


# ------------------------------------------------------------------------------------------------------------- build
def batir(R, G):
    plan = _plan(G)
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
                _genre[R.id] = "arene"
                print("archipel : %s %d dans %s (%d/%d)" % (quoi[0], quoi[1], R.id, len(_ou), len(BOSS)))
                return
    R.archipel_sols = []
    rng = _rng(R)
    gardes = []
    for liste in plan["boutiques"]:  # a shop of Lumen: the first room of its list that has room (and no boss)
        if R.id in liste and not any(_genre.get(r) == "boutique" for r in liste[:liste.index(R.id)]):
            lieu = _boutique(R, G)
            if lieu:
                _genre[R.id] = "boutique"
                gardes.append(lieu)
    if R.id in plan["coffres"]:
        gardes.append(_coffre(R, G, BOIS[plan["coffres"].index(R.id) % len(BOIS)]))
    if R.id in plan["cles"]:
        gardes.append(_cle(R, G))
    if R.id == plan["grappin"]:
        gardes.append(_tablette(R, G, "grapple", GRAPPIN))
    if R.id == plan["bombe"]:
        gardes.append(_tablette(R, G, "plasma_bomb", BOMBE))
    _ambiance(R, G, rng)
    if _genre.get(R.id) == "boutique":  # Lumen's floor: boulders around it, nothing that bites near him
        _rochers(R, G, rng)
    elif R.id == plan["chemin"][0]:  # the entry: a halte, a few boulders, nothing that bites
        _genre[R.id] = "entree"
        _rochers(R, G, rng)
    elif R.id == plan["grappin"]:
        _genre[R.id] = "lecon"
        _lecon_grappin(R, G, rng)
    elif R.id == plan["bombe"]:
        _genre[R.id] = "lecon"
        _lecon_bombe(R, G, rng)
    else:
        voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
        choix = [g for g in GENRES if g not in voisins and (g != "eclipse" or rng.random() < 0.5)] or list(GENRES)
        genre = choix[rng.randrange(len(choix))]
        _genre[R.id] = genre
        GENRE[genre](R, G, rng)
    # Upward: tiers of éclats de lune (the double jump), shards on some.
    made = G.tiers(R)
    for x0, x1, y in rng.sample(made, min(len(made), 2 + R.cases[1])):
        G.shards_over(x0, x1, y - 1.5, min(3, x1 - x0 - 1))
        _sol(R, x0, x1, y)
    _preuves(R, G, [i for i in gardes if i])
    if _genre.get(R.id) == "boutique":
        R.archipel_calme = True  # peupler: nothing that bites by Lumen


# ------------------------------------------------------------------------------------------------------- creatures
def peupler(R, G, m):
    """3 to 9 creatures by the room's size, by draws of their own (nothing else moves): the Sautelune and the Cratérelle
    on the floor and the boulders, the flyers in the air; one Géodelune and one Densette at most, in a room of two cells
    or more (the Densette's pull and the Géodelune's plates want room)."""
    if m.get("type") or not hasattr(R, "archipel_sols"):
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde archipel peuple " + R.id)
    if _genre.get(R.id) in ("entree", "arene") or getattr(R, "archipel_calme", False):
        return 0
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
    poses = 0
    dedans = lambda x: R.X0 + 8 <= x <= R.x1 - 8
    sols = [s for s in R.archipel_sols if s[1] - s[0] >= 3 and dedans((s[0] + s[1]) / 2)]
    sols += [(x, x + 6, F) for x in G.floor_spots(R, 6) if dedans(x + 3)][::4]
    au_sol = max(1, veut // 3)
    tourelle = R.cases[0] * R.cases[1] >= 2 or rng.random() < 0.35  # one crater that spits at most, in a wider room mostly
    for x0, x1, y in rng.sample(sols, len(sols)):
        if poses >= au_sol:
            break
        x = (x0 + x1) / 2
        if loin(x, y):
            kind = rng.choice(TOURELLES) if tourelle and x1 - x0 >= 4 else rng.choice(SOL)
            fixe = kind in TOURELLES
            if pose(kind, x, y, 0 if fixe else max(0, (x1 - x0 - 2) // 2)):
                poses += 1
                tourelle = tourelle and not fixe
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.F - 22, R.F - 8, 3) if R.free(x - 1, y - 2, x + 2, y + 1)]
    gros = ["geodelune", "densette"] if R.cases[0] * R.cases[1] >= 2 else []
    rng.shuffle(gros)
    for x, y in rng.sample(air, len(air)):
        if poses >= veut:
            break
        if loin(x, y):
            kind = gros.pop() if gros else rng.choice(AIR)
            if pose(kind, x, y, 3):
                poses += 1
    return poses


# ------------------------------------------------------------------------------------------------------------ the den
def antre(R, G):
    """La Fileuse d'orbites in her observatory: the whole floor, éclats de lune at three heights (her lunges sweep the
    floor, her silver thread sweeps 90 degrees from her), two grapple points high up to leave the floor when her tidal
    well pulls. The crystal heart on the door's landing once she is beaten, and her plan of the base beside it (the plan of
    outremonde_tablettes.py: an om_objet « plan », hidden until her bossDefeated shows it)."""
    L, F = G.L, R.F
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    s = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - s * 30
    boss = L.enemy("fileuse_orbites", hx, F - 8, patrol_tiles=10, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 8, F - 18, hx + 8, F)
    for u, y in ((14, 5), (28, 9), (42, 13), (56, 9), (70, 5), (84, 9), (98, 13), (112, 5)):
        x = near + s * u
        if R.free(x - 4, F - y - 3, x + 4, F - y + 1):
            L.oneway(x - 3, x + 3, F - y, ECLAT)
            R.take(x - 4, F - y - 3, x + 4, F - y + 1)
    for u in (36, 92):
        x = near + s * u
        L.grapple(x, F - 20)
        R.take(x - 2, F - 22, x + 2, F - 18)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/nyxara_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + s * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # hers to give, on the door's landing: taken on the way out
    # Her gift (outremonde_tablettes.py, « donne »): a plan of the base, beside the heart, hidden until she is beaten.
    T = G.T
    plan = L.obj("om_objet", [(near + s * 4.5) * T - 8, sol * T - 28, 16, 16], props={"objet": "plan", "n": 1, "hidden": True})
    L.orb("health_orb", near + s * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "spawn", "target": plan}, {"type": "hint", "params": {
        "text": "La Fileuse d'orbites lâche ses fils et ses lunes s'éteignent. Le cœur de cristal qu'elle gardait est à toi, "
                "et le plan qu'elle tissait : agrandis ta base au Seuil.", "duration": 5.0}}])
    for i in range(14):
        L.light(R.X0 + 6 + i * 10, R.Y0 + 6 + (i % 3) * 9, LUNE, 120, 0.05)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "fireflies", 0.6)
