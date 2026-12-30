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
Les recoins des formes (outremonde_secrets.py) viennent ensuite dans les places restées libres du pont.
Ses propres tirages (random.Random(« outremonde ciel » + salle)) : rien d'autre du monde ne bouge.
"""
import random

import outremonde_formes  # noqa: F401  (the den gives no form: the Amiral leaves the plan of the teleporter)

ID = "ciel"
OUVERTE = False  # True at the release that opens the region (outremonde.py --ouvrir ciel to try it before)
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

_genre = {}  # room -> its kind (a neighbour is never of the same)


# ----------------------------------------------------------------------------------------------------------- the plan
def _rng(R, quoi=""):
    return random.Random("outremonde ciel %s %s" % (R.id, quoi))


def _salles(G):
    return sorted((r for r in G.rooms if G.region(r) == ID), key=lambda r: (G.depth.get(r, 0), r))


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
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises]
    fond = [r for r in hors if not G.children.get(r)]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(BOIS)]
    cles = [r for r in route[1:] if r != rappel]
    cles = (cles + [r for r in hors if r not in coffres + cles])[:len(coffres)]
    return {"chemin": ch, "rappel": rappel, "coffres": coffres, "cles": cles}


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
    R.ciel_sols = []
    plan = _plan(G)
    rng = _rng(R)
    gardes = []
    if R.id in plan["coffres"]:
        gardes.append(_coffre(R, G, BOIS[plan["coffres"].index(R.id)]))
    if R.id in plan["cles"]:
        gardes.append(_cle(R, G))
    if R.id == plan["rappel"]:
        t, door = _tablette(R, G)
        gardes.append(t)
        if door:
            gardes.append((door, ("recall",)) if getattr(R, "levier", None) is None else None)
    _ambiance(R, G, rng)
    if R.id == plan["chemin"][0]:  # the entry: a halte, a few pieces of hull, nothing that bites
        _genre[R.id] = "entree"
        _pont(R, G, rng)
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


def peupler(R, G, m):
    """3 to 9 creatures by the room's size, by draws of their own (nothing else moves): on the deck and the hulls the
    Ancrelle and the Poudrin, the Canonnet and the Vigie at their post (one of each at most: their shots add up), the
    flyers in the air. Never near the balise."""
    if m.get("type") or not hasattr(R, "ciel_sols"):
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde ciel peuple " + R.id)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 9)
    pris, postes = [], list(POSTE)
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
        else:
            kind = rng.choice(SOL)
            patrol = 0 if kind == "ancrelle" and x1 - x0 < 6 else max(0, (x1 - x0 - 2) // 2)
        if pose(kind, x, y, patrol):
            poses += 1
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.F - 22, R.F - 8, 3) if R.free(x - 1, y - 2, x + 2, y + 1)]
    for x, y in rng.sample(air, len(air)):
        if poses >= veut:
            break
        if loin(x, y) and pose(rng.choice(AIR), x, y, 3):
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
