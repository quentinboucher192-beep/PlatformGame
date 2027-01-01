"""Le Ciel des épaves (rangées EPAVES et plus ; antre « amiraute », L'Amiral fantôme).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

Une branche facultative (outremonde_tablettes.py : FACULTATIVES), dans les hauteurs : une flotte entière a sombré dans le
ciel et y reste suspendue. Chaque salle est le pont d'une épave (le sol de planches), et par-dessus, ses mâts, ses vergues
et ses voiles. Une salle tient d'un des genres ci-dessous (deux salles voisines n'ont jamais le même), tirés par elle seule
(son nom) : rien d'une autre salle ne la change.
  pont        des morceaux de coque sur le pont, de hauteurs diverses, des éclats dessus ; au-dessus d'un grand écart, une
              colonne de vent qui retient la chute (elle porte qui plane : Player.cpp) ;
  rafales     des rafales au ras du pont (un courant : le vent pousse, il ne tue pas), un bout de coque où chacune s'arrête,
              des éclats dans le vent ;
  haubans     un mât brisé, une échelle de vergues tout autour, et du haut du mât une tyrolienne (un hauban) qui descend
              loin à travers la salle jusqu'à une vergue ;
  bordee      un canon de bord sur le pont qui tire Nova tout droit vers une vergue haute qu'aucun saut n'atteint ;
  gréement    des planches pourries qui cèdent et des voiles qui battent (là la moitié du temps) en escalier jusqu'à
              une vergue haute, des éclats en haut.
Partout : des vergues (G.tiers) jusqu'en haut de la salle, la lueur des feux follets et le vent.
Ce qui va d'un passage à l'autre ne demande que le double saut ; le vent et le canon portent plus haut, vers les éclats.

L'entrée : la salle du bas de la couture, une halte calme avec sa balise. Le chemin obligé, de l'entrée à l'antre : la
tablette de la Balise de rappel au milieu (outremonde_tablettes.py, bande « milieu »), avec sa leçon dans la même salle :
une cabine fermée sur le pont, une porte qu'un levier loin d'elle, en hauteur, ouvre 5 s ; poser la balise devant la porte, tirer le
levier, revenir. Trois coffres de bois hors du chemin, leurs clés de bronze sur le chemin, avant eux.
Aucun pouvoir de combat neuf (SANS_COMBAT_NEUF) : on affronte l'Amiral avec ce qu'on a.
1er janvier (800 salles par région) : une bande d'environ 760 salles sous sa grille (GRANDE, outremonde_grilles.bande),
bâties des mêmes genres ; ses coffres et leurs clés (G.progression_bande) ; une boutique de Lumen toutes les cent salles
de la bande, à côté d'une balise ; les neuf autres boss (4 champions, 5 seigneurs des lieux : outremonde_ciel_boss.py),
chacun dans l'arène de son type (outremonde_salles, CHAMPIONS / SEIGNEURS « ciel »), seul, dans la première salle de son
tronçon où elle tient (tronçons tirés de l'arbre, jamais d'une place) ; la seconde vague de créatures (outremonde_ciel_faune.py)
mêlée à la première. Rien ne mord dans l'entrée ni près de Lumen.
Les recoins des formes (outremonde_secrets.py) viennent ensuite dans les places restées libres du pont.
Ses propres tirages (random.Random(« outremonde ciel » + salle)) : rien d'autre du monde ne bouge.
"""
import copy
import os
import random

import outremonde_formes  # noqa: F401  (the den gives no form: the Amiral leaves the plan of the teleporter)

ID = "ciel"
OUVERTE = False  # True at the release that opens the region (outremonde.py --ouvrir ciel to try it before)
GRANDE = 760  # 800 salles par région (1er janvier): a band of about that many rooms under its grid (outremonde.py, GRANDES)
# Its rows of the grid, from its first row (outremonde.py: EPAVES), 23 columns, the letters of GRID. 40 rooms, the den of
# L'Amiral fantôme (M, two cells) at the end, by a door on its side.
GRILLE = [
    "......RaaRbbRccR.......",
    "......dR.RRe.RfR.......",
    "......dRggRe.RfR.......",
    "......RRRhhRRiiR.......",
    ".......jjR.RkkRll......",
    ".......RRnnR.RMM.......",
]

PLANCHE, VERGUE = "wreck_plank", "wreck_spar"
FOLLET = "#9ff2e0"
JOUR = "#fff4d8"
BOIS = [[["eclat", 20]], [["fiole", 1], ["eclat", 10]], [["bombe", 2], ["piece", 1]]]  # the three chests, from the entry on
RAPPEL = ("La Balise de rappel : pose-la, tente le saut, et reviens-y d'un geste. Ici, pose-la devant la cabine, tire "
          "le levier là-haut et reviens avant que la porte se referme.")
GENRES = ("pont", "rafales", "haubans", "bordee", "greement")
# 1er janvier: the nine other bosses (tools/contentgen/outremonde_ciel_boss.py), each in the arena of its room type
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
    return random.Random("outremonde ciel %s %s" % (R.id, quoi))


def _salles(G):
    """The rooms of its own grid (800 salles par région: those of its band, G.bande_neuve, have their own progression)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    return sorted((r for r in G.rooms if G.region(r) == ID and not neuve(r)), key=lambda r: (G.depth.get(r, 0), r))


def _chemin(G):
    """The rooms from the entry (the room below the couture) to the den, in order."""
    out, r = [], "amiraute"
    while r and G.region(r) == ID:
        out.append(r)
        r = G.parent.get(r)
    return out[::-1]


def _plan(G):
    """Where the tablet, the chests and their keys go: from the tree alone."""
    ch = _chemin(G)
    route = ch[:-1]  # the den aside
    # The band « milieu »: a third to two thirds of the way; there, the widest room without a balise (the lesson wants room),
    # the nearest to the middle of the way.
    bande = [k for k in range(max(1, len(ch) // 3), max(2, (2 * len(ch) + 2) // 3)) if k < len(route)] or [len(route) - 1]
    taille = lambda k: G.rooms[route[k]].cases[0] * G.rooms[route[k]].cases[1]
    k = max(bande, key=lambda k: (route[k] not in G.balises, taille(k), -abs(k - len(ch) / 2)))
    rappel = route[k]
    neuve = getattr(G, "bande_neuve", lambda r: False)
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises]
    fond = [r for r in hors if not [c for c in G.children.get(r, ()) if not neuve(c)]]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(BOIS)]
    cles = [r for r in route[1:] if r != rappel]
    cles = (cles + [r for r in hors if r not in coffres + cles])[:len(coffres)]
    if hasattr(G, "progression_bande"):  # 800 salles par région: its band's chests and keys
        bande = G.progression_bande(ID)
        coffres, cles = coffres + bande["coffres"], cles + bande["cles"]
    plan = {"chemin": ch, "rappel": rappel, "coffres": coffres, "cles": cles}
    if _candidats.get("G") is not G:  # one world: its candidates once (this plan is asked again at every room)
        _candidats.update(G=G, boss=_boss_candidates(G, plan), boutiques=_boutiques(G, plan))
    plan["boss"], plan["boutiques"] = _candidats["boss"], _candidats["boutiques"]
    return plan


def _libres(G, plan):
    """The rooms of one cell of the whole region (its band too) the plan keeps nothing in, by depth."""
    pris = set(plan["chemin"]) | set(plan["coffres"]) | set(plan["cles"]) | {plan["rappel"]}
    cachees = set(getattr(G, "hidden", ()))
    out = [r for r in G.rooms if G.region(r) == ID and G.rooms[r].cases == (1, 1) and r not in pris and r not in G.balises
           and r not in cachees and not getattr(G.rooms[r], "couture", None) and r != "amiraute"]
    return sorted(out, key=lambda r: (G.depth.get(r, 0), r))


def _boss_candidates(G, plan):
    """The nine bosses besides the Amiral: {(type, variant): [rooms]}. The free rooms of one cell (_libres) cut in nine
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
    R.ciel_sols.append((x0, x1, y))


def _place(R, w, h=6, marge=3, rng=None, loin=None):
    """Floor columns [x, x + w) free `h` tiles up and `marge` beside: the one nearest the middle (or the farthest from
    `loin`), or drawn."""
    xs = [x for x in range(R.X0 + 2, R.x1 - w - 2) if R.free(x - marge, R.F - h, x + w + marge, R.F)]
    if not xs:
        return None
    if rng:
        return rng.choice(xs)
    if loin is not None:
        return max(xs, key=lambda x: abs(x + w / 2 - loin))
    mid = (R.X0 + R.x1) / 2
    return min(xs, key=lambda x: abs(x + w / 2 - mid))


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


def _vergue(R, G, x0, x1, y, appui=True):
    G.L.oneway(x0, x1, y, VERGUE)
    R.take(x0 - 1, y - 3, x1 + 1, y + 1)
    if appui:
        _sol(R, x0, x1, y)


def _coque(R, G, x0, x1, h):
    """A piece of hull on the deck, `h` tiles high."""
    G.L.solid(x0, R.F - h, x1, R.F, PLANCHE)
    R.take(x0 - 1, R.F - h - 4, x1 + 1, R.F)
    _sol(R, x0, x1, R.F - h)


def _preuves(R, G, buts=()):
    """The runs the solver must find: from each passage of the room to each other one (the crossings), and to each of
    `buts` (ids, or (id, powers))."""
    R.noms = G.K.passages(R)
    noms = sorted(R.noms)
    for p in noms:
        for q in noms:
            if q != p:
                G.K.preuve(R, "la traversée de %s à %s" % (p, q), p, q)
        for but in buts:
            i, pouvoirs = but if isinstance(but, tuple) else (but, ())
            G.K.preuve(R, "le trésor depuis %s" % p, p, i, pouvoirs=pouvoirs)


def _coffre(R, G, butin):
    L, F = G.L, R.F
    x = _place(R, 4, 5, 3)
    assert x is not None, "%s : pas de place pour le coffre" % R.id
    c = L.obj("om_coffre", [x * G.T + 16, F * G.T - 32, 32, 32], props={"sorte": "bois", "butin": butin})
    L.light(x + 2, F - 2, FOLLET, 60, 0.1)
    R.take(x - 1, F - 5, x + 5, F)
    return c


def _cle(R, G):
    L, F = G.L, R.F
    x = _place(R, 3, 5, 2)
    assert x is not None, "%s : pas de place pour la clé" % R.id
    k = L.obj("om_objet", [x * G.T + 24, F * G.T - 28, 16, 16], props={"objet": "clebronze", "n": 1})
    R.take(x - 1, F - 5, x + 4, F)
    return k


def _tablette(R, G):
    """The tablet of the Balise de rappel and its lesson, in one room: the tablet on a step of planks; against a wall, a
    closed cabin on the deck (a roof, a wall, a door that stays shut), its shards inside; far from it and high up, on a
    spar, the lever that opens the door for 5 s (« Poser, tenter, revenir »). Returns the tablet's id and the cabin's
    reward."""
    L, F, T = G.L, R.F, G.T
    x = next((v for v in (_place(R, 12, h, m) for h, m in ((9, 2), (7, 1), (6, 0))) if v is not None), None)
    if x is not None:
        L.solid(x + 3, F - 2, x + 9, F, PLANCHE)
        t = L.power(x + 6, F - 3.5, "recall", RAPPEL)
        R.take(x, F - 7, x + 12, F)
        _sol(R, x + 3, x + 9, F - 2)
    else:  # the deck is all passages: on a spar, a double jump above it
        x, y = next((v, F - 4) for v in range(R.X0 + 8, R.x1 - 16) if R.free(v - 1, F - 9, v + 13, F - 3))
        _vergue(R, G, x + 2, x + 10, y)
        t = L.power(x + 6, y - 1.5, "recall", RAPPEL)
        R.take(x - 1, F - 9, x + 13, F - 3)
    L.light(x + 6, F - 5, JOUR, 150, 0.12)
    # The cabin, on the deck far from the tablet: a wall of planks, a roof, a door on the other side that stays shut.
    c = _place(R, 10, 10, 4, loin=x + 6)
    if c is None:
        return t, None
    s = 1 if c > x else -1  # the door faces the tablet: the wall on the far side
    L.solid(c, F - 6, c + 10, F - 5, PLANCHE)  # its roof
    mur, porte = (c + 9, c) if s > 0 else (c, c + 9)
    L.solid(mur, F - 5, mur + 1, F, PLANCHE)
    door = L.door(porte, F - 5, 5)
    G.shards_over(c + 1.5, c + 8.5, F - 1.5, 4)
    L.light(c + 5, F - 3, FOLLET, 60, 0.15)
    R.take(c - 4, F - 10, c + 14, F)  # the cabin and its doorsteps
    # The lever: high and far from the door, on a spar, a stair of spars up to it.
    ly = F - 12
    lx = next((v for v in sorted(range(R.X0 + 6, R.x1 - 12), key=lambda v: abs(abs(v - porte) - 22))
               if abs(v - porte) >= 18 and R.free(v - 1, ly - 4, v + 7, ly + 1) and R.free(v + 6, F - 11, v + 13, F - 7)), None)
    if lx is None:
        return t, door
    _vergue(R, G, lx, lx + 6, ly, appui=False)
    R.levier = (L.timed_lever(lx + 3, ly, door, duration=5.0), (lx + 3, ly))
    _vergue(R, G, lx + 7, lx + 12, F - 8)  # a stair of spars up to it (its first step if there is room)
    if R.free(lx + 1, F - 7, lx + 8, F - 3):
        _vergue(R, G, lx + 2, lx + 7, F - 4)
    return t, door


def _arene(R, G, quoi):
    """The arena of a boss (outremonde_salles.champion or seigneur, variant v, their entry « ciel »), laid as the catalogue
    lays it, in the wrecks' planks and spars; False, all as before, if it does not fit. A boss room is chosen by the plan,
    not drawn: the rules of the draw (how many of a type, how far apart) do not judge it here."""
    import outremonde_salles as S
    L, K = G.L, G.K
    kind, v = quoi
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    outils = K.ROCK, K.BRANCH, getattr(K, "essai", None)
    K.ROCK, K.BRANCH, K.essai = PLANCHE, VERGUE, quoi
    K.interdit = lambda R_, f: None  # (the instance's, over the method: for this room only)
    random.seed("outremonde ciel boss %s %s %d" % (R.id, kind, v))
    try:
        S.TYPES[kind].batir(K, R, v)
        del K.interdit
        # Built, it is judged as K.verifier will judge it once the world is made: a fault, and it is undone here, the boss
        # going on to its next room.
        faute = K.interdit(R, R.fiche) if getattr(R, "fiche", None) else None
        if faute:
            raise S.Impossible(faute)
    except S.Impossible as e:
        if os.environ.get("OM_CIEL_BOSS"):  # (what keeps a boss out of a room, when asked)
            print("ciel : %s %d refusé dans %s : %s" % (kind, v, R.id, e))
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
            o["props"]["music"] = "music/kraken_boss.ogg"  # the Amiral's: the music of the Ciel's bosses
    for i in range(1 + R.cases[0] * 3):
        L.light(R.X0 + 5 + i * 10, R.Y0 + 5 + (i % 3) * 7, FOLLET, 110, 0.08)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "soul_motes", 0.6)
    return True


def _boutique(R, G):
    """A shop of Lumen (om_marchand « epicerie », as the etal of the catalogue): 14 tiles of deck, lamps, its sign; the way
    to it proved. None if the deck has no room."""
    L, F, T = G.L, R.F, G.T
    x = _place(R, 14, 7, 1)
    if x is None:
        return None
    R.take(x, F - 7, x + 14, F)
    L.obj("om_marchand", [(x + 5) * T, F * T - 72, 96, 72], props={"boutique": "epicerie"})
    L.sign(x + 2, F, LUMEN)
    for dx in (1, 8, 13):
        L.light(x + dx, F - 5, "#ffd98a", 110, 0.08)
    _sol(R, x, x + 14, F)
    return (x + 8, F)


def _ambiance(R, G, rng):
    L = G.L
    L.emitter(R.X0, R.Y0, R.x1, R.F, "soul_motes", 0.5)
    for _ in range(R.cases[0] * R.cases[1] + 1):
        L.light(rng.uniform(R.X0 + 6, R.x1 - 6), rng.uniform(R.Y0 + 6, R.F - 8), FOLLET, 130, 0.12)


# ------------------------------------------------------------------------------------------------------- the kinds
def _pont(R, G, rng):
    """Pieces of hull on the deck, 2 to 5 tiles high, a hop from one to the next; over the widest gap, a column of wind."""
    F = R.F
    for a, b in _travees(R, 10, 10):
        x, ecarts = a + rng.randint(2, 4), []
        while True:
            w, h = rng.randint(4, 8), rng.choice((2, 3, 3, 4, 5))
            if x + w > b - 2:
                break
            _coque(R, G, x, x + w, h)
            if rng.random() < 0.6:
                G.shards_over(x, x + w, F - h - 1.5, min(3, w - 1))
            g = rng.randint(4, 8)
            ecarts.append((x + w, x + w + g))
            x += w + g
        large = [e for e in ecarts if e[1] - e[0] >= 7 and e[1] <= b - 2 and R.free(e[0] + 1, F - 14, e[1] - 1, F)]
        if large:
            e0, e1 = max(large, key=lambda e: e[1] - e[0])
            G.L.updraft(e0 + 1, e1 - 1, F - 14, F, strength=230)
            R.take(e0 + 1, F - 14, e1 - 1, F)
            G.shards_over(e0 + 1, e1 - 1, F - 7.5, 3)


def _rafales(R, G, rng):
    """Gusts along the deck: each stretch blows one way (90 px/s: one walks against it, slowly), a piece of hull at its
    end where the wind stops; shards in the wind."""
    F = R.F
    for a, b in _travees(R, 8, 14):
        x = a + 2
        while x + 14 <= b - 2:
            w = min(b - 5 - x, rng.randint(10, 16))
            sens = rng.choice(("left", "right"))
            G.L.current(x, F - 5, x + w, F, sens, 90)
            R.take(x, F - 5, x + w, F)
            G.shards_over(x + 2, x + w - 2, F - 1.5, 3)
            _sol(R, x, x + w, F)
            bout = x + w if sens == "right" else x - 3
            if R.free(bout, F - 3, bout + 3, F) and bout >= a:
                _coque(R, G, bout, bout + 3, 2)
            x += w + rng.randint(4, 7)


def _haubans(R, G, rng):
    """A broken mast on the deck, a ladder of spars on one side, and from its top a zip line (a stay) down across the room
    to a spar on the other side."""
    L, F = G.L, R.F
    haut = min(20, F - R.Y0 - 8)
    x = _place(R, 2, haut + 3, 7, rng)
    if x is None or haut < 12:
        return _pont(R, G, rng)
    L.solid(x, F - haut, x + 2, F, PLANCHE)
    R.take(x, F - haut - 4, x + 2, F)
    _vergue(R, G, x - 2, x + 4, F - haut)  # the crow's nest on the top
    top = F - haut - 2
    for sens in rng.sample((1, -1), 2):
        echelle = x - 4 if sens > 0 else x + 3  # the ladder on the other side
        for y in range(F - 4, F - haut + 1, -4):
            if R.free(echelle - 1, y - 3, echelle + 4, y + 1):
                _vergue(R, G, echelle, echelle + 3, y)
        for n in range(30, 13, -2):
            xa, xb = x + 1 + sens * 3, x + 1 + sens * n
            yb = F - rng.randint(5, 8)
            if not R.X0 + 4 <= xb <= R.x1 - 4 or yb - top < 6:
                continue
            m = abs(xb - xa)
            pts = [(int(xa + (xb - xa) * k / m), int(top + (yb - top) * k / m)) for k in range(3, m - 1)]
            land = (xb - 3, xb + 3)
            if all(R.free(px - 1, py - 1, px + 2, py + 2) for px, py in pts) and R.free(land[0] - 1, yb - 1, land[1] + 1, yb + 3):
                L.zipline(xa, top, xb, yb, speed=240)
                for px, py in pts:
                    R.take(px - 1, py - 1, px + 2, py + 2)
                _vergue(R, G, land[0], land[1], yb + 2)
                G.shards_over(land[0], land[1], yb + 0.5, 3)
                return
        break
    G.shards_over(x - 2, x + 4, F - haut - 1.5, 3)


def _bordee(R, G, rng):
    """A ship's cannon on the deck shoots Nova straight up to a spar no jump reaches, shards up there; pieces of hull
    around it."""
    L, F, T = G.L, R.F, G.T
    rt = rng.randint(17, 21)
    for _ in range(12):
        x = _place(R, 4, rt + 1, 3, rng)
        if x is None:
            break
        cx, ny = x + 2, F - rt + 3
        if ny < R.Y0 + 5 or not R.free(cx - 4, ny - 3, cx + 4, F):
            continue
        L.obj("cannon", [cx * T - 16, F * T - 32, 32, 32], "gameplay", {"dir": "up", "speed": 700, "range": rt * T, "delay": 0.35})
        _vergue(R, G, cx - 3, cx + 3, ny)
        R.take(cx - 4, ny - 3, cx + 4, F)
        G.shards_over(cx - 3, cx + 3, ny - 1.5, 4)
        L.light(cx, ny - 3, JOUR, 70, 0.1)
        break
    _pont(R, G, rng)


def _greement(R, G, rng):
    """Rotten planks that give way and sails that beat (there half of the time), a stair up to a high spar."""
    L, F = G.L, R.F
    for a, b in _travees(R, 16, 18)[:2]:
        x, y = a + 3, F
        while x + 4 <= b - 3 and y - 4 > R.Y0 + 6:
            y -= 4
            w = rng.randint(3, 5)
            if not R.free(x - 1, y - 3, x + w + 1, y + 1):
                break
            if rng.random() < 0.5:
                L.crumble(x, y, w, delay=0.45, respawn=2.5, style="ruins")
            else:
                L.beat_platform(x, y, w, period=3.0, on=1.8, offset=rng.choice((0.0, 1.5)))
            R.take(x - 1, y - 3, x + w + 1, y + 1)
            x += w + rng.randint(2, 4)
        if y < F - 8 and R.free(x - 1, y - 7, x + 6, y - 3):
            _vergue(R, G, x, x + 5, y - 4)
            G.shards_over(x, x + 5, y - 5.5, 4)


GENRE = {"pont": _pont, "rafales": _rafales, "haubans": _haubans, "bordee": _bordee, "greement": _greement}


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
                print("ciel : %s %d dans %s (%d/%d)" % (quoi[0], quoi[1], R.id, len(_ou), len(BOSS)))
                return
    R.ciel_sols = []
    rng = _rng(R)
    gardes = []
    for liste in plan["boutiques"]:  # a shop of Lumen: the first room of its list that has room (and no boss)
        if R.id in liste and not any(_genre.get(r) == "boutique" for r in liste[:liste.index(R.id)]):
            lieu = _boutique(R, G)
            if lieu:
                _genre[R.id] = "boutique"
                gardes.append((lieu, ()))  # (a place, not an id: _preuves reads a tuple as (goal, powers))
    if R.id in plan["coffres"]:
        gardes.append(_coffre(R, G, BOIS[plan["coffres"].index(R.id) % len(BOIS)]))
    if R.id in plan["cles"]:
        gardes.append(_cle(R, G))
    if R.id == plan["rappel"]:
        t, door = _tablette(R, G)
        gardes.append(t)
        if door:
            gardes.append((door, ("recall",)) if getattr(R, "levier", None) is None else None)
    _ambiance(R, G, rng)
    if _genre.get(R.id) == "boutique":  # Lumen's deck: pieces of hull around it, nothing that bites near him
        _pont(R, G, rng)
        R.ciel_calme = True
    elif R.id == plan["chemin"][0]:  # the entry: a halte, a few pieces of hull, nothing that bites
        _genre[R.id] = "entree"
        _pont(R, G, rng)
        R.ciel_calme = True
    elif R.id == plan["rappel"]:
        _genre[R.id] = "lecon"
    else:
        voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
        choix = [g for g in GENRES if g not in voisins] or list(GENRES)
        genre = choix[rng.randrange(len(choix))]
        _genre[R.id] = genre
        GENRE[genre](R, G, rng)
    # Upward: spars (the double jump), shards on some.
    made = G.tiers(R)
    for x0, x1, y in rng.sample(made, min(len(made), 2 + R.cases[1])):
        G.shards_over(x0, x1, y - 1.5, min(3, x1 - x0 - 1))
        _sol(R, x0, x1, y)
    _preuves(R, G, [b for b in gardes if b])
    if getattr(R, "levier", None):  # the lesson, in two runs (the solver goes straight for its goal): up to the lever, then
        levier, haut = R.levier     # from it, the lever pulled on the way, into the cabin before the door shuts
        for p in sorted(R.noms):
            G.K.preuve(R, "le levier depuis %s" % p, p, levier)
        G.K.preuve(R, "la cabine depuis le levier", haut, door, etapes=[levier], mode="HUNDRED_PERCENT", pouvoirs=("recall",))


# ------------------------------------------------------------------------------------------------------- creatures
SOL = ("ancrelle", "poudrin", "poudrin")
POSTE = ("canonnet", "vigie")
AIR = ("moussaillon", "voilure", "lanterneau", "gaffeline")
# 1er janvier: the second wave (tools/contentgen/outremonde_ciel_faune.py): what walks the deck, what stands at its post
# (the Écoutille waits shut in the planks, the Cornebrume and the Hublotin on a hull), what flies.
SOL2 = ("goudronnier", "clouquet", "cordelier", "sabordeur", "bernaclier", "gabier")
POSTE2 = ("ecoutille", "cornebrume", "hublotin")
AIR2 = ("goelandre", "grainasse", "boussolin")


def peupler(R, G, m):
    """3 to 9 creatures by the room's size, by draws of their own (nothing else moves): on the deck and the hulls the
    Ancrelle and the Poudrin, the Canonnet and the Vigie at their post (one of each at most: their shots add up), the
    flyers in the air. Never near the balise."""
    if m.get("type") or not hasattr(R, "ciel_sols") or _genre.get(R.id) == "arene" or getattr(R, "ciel_calme", False):
        return 0  # (a boss is alone in its arena; nothing bites in the entry nor by Lumen)
    L, F = G.L, R.F
    rng = random.Random("outremonde ciel peuple " + R.id)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 9) + rng.randint(0, 1)
    pris, postes = [], list(POSTE) + list(POSTE2)
    rng.shuffle(postes)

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
    sols = [s for s in R.ciel_sols if s[1] - s[0] >= 3 and dedans((s[0] + s[1]) / 2)]
    sols += [(x, x + 6, F) for x in G.floor_spots(R, 6) if dedans(x + 3)][::4]
    au_sol = max(1, veut * 2 // 3)
    for x0, x1, y in rng.sample(sols, len(sols)):
        if poses >= au_sol:
            break
        x = (x0 + x1) / 2
        if not loin(x, y):
            continue
        if postes and rng.random() < 0.3:
            kind, patrol = postes.pop(), 0
            postes = [k for k in postes if k not in POSTE] if kind in POSTE else [k for k in postes if k not in POSTE2]
        else:
            kind = rng.choice(SOL + SOL2)
            patrol = 0 if kind == "ancrelle" and x1 - x0 < 6 else max(0, (x1 - x0 - 2) // 2)
        if pose(kind, x, y, patrol):
            poses += 1
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.F - 22, R.F - 8, 3) if R.free(x - 1, y - 2, x + 2, y + 1)]
    for x, y in rng.sample(air, len(air)):
        if poses >= veut:
            break
        if loin(x, y) and pose(rng.choice(AIR + AIR2), x, y, 3):
            poses += 1
    return poses


# ------------------------------------------------------------------------------------------------------------ the den
def antre(R, G):
    """L'Amiral fantôme on the deck of his flagship: the whole deck for his sabre and his broadside, spars 4 and 8 tiles
    up (out of the sweep of his stern wind), none over the place he wakes at. The crystal heart on the door's landing once
    he is beaten, and the plan of the teleporter beside it (om_objet « plantelep », hidden until his bossDefeated)."""
    L, F = G.L, R.F
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    s = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - s * 18
    boss = L.enemy("amiral_fantome", hx, F - 4, patrol_tiles=10, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 8, F - 12, hx + 8, F)
    a, b = (R.X0 + 14, R.x1 - 6) if entry_w else (R.X0 + 6, R.x1 - 14)
    for k, y in enumerate((F - 4, F - 8)):
        for x in range(a + (k % 2) * 7, b - 5, 14):
            if R.free(x - 1, y - 3, x + 6, y + 1):
                L.oneway(x, x + 5, y, VERGUE)
                R.take(x - 1, y - 3, x + 6, y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/kraken_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + s * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # his to give, on the door's landing: taken on the way out
    # His gift (outremonde_tablettes.py, « donne » : le plan du téléporteur), beside the heart, hidden until he is beaten:
    # at the workbench of the base it makes the teleporter (game/outremonde/BaseAtelier.cpp).
    plan = L.obj("om_objet", [(near + s * 4.5) * G.T - 8, sol * G.T - 28, 16, 16], props={"objet": "plantelep", "n": 1, "hidden": True})
    L.orb("health_orb", near + s * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "spawn", "target": plan}, {"type": "hint", "params": {
        "text": "L'Amiral fantôme salue une dernière fois et se dissipe dans le vent. Le cœur de cristal qu'il gardait est à toi, "
                "et le plan du téléporteur de sa flotte : construis-le à l'établi de ta base.", "duration": 5.5}}])
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, FOLLET, 120, 0.15)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "soul_motes", 1.0)
