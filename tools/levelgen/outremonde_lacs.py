"""Les Lacs du dessous (rangées LACS et plus ; antre « gouffre », Le Léviathan pâle, qui donne le Poisson).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

Une salle des Lacs : son sol reste sec là où Nova pose les pieds en entrant (le seuil d'une porte, le pied de l'escalier
d'un trou, la balise). Entre ces sols, des bassins d'eau calme, chacun tenu par la roche sur ses côtés et tout son dessous
(tests/test_liquid_containment.cpp) : des rives ou des marches de calcaire de part et d'autre, le sol de la salle dessous.
Le moteur ne noie pas : l'eau ralentit, porte, pousse (les courants) et cache. Chaque salle tient d'un genre (deux salles
reliées n'ont jamais le même), tiré par elle seule (son nom) :
  ilots     un lac peu profond semé d'îlots de calcaire, des éclats au fond entre deux îlots, des courants dans un creux sur deux ;
  courants  un bassin profond (des marches de 4 tuiles jusqu'à sa rive) que traversent deux courants contraires, l'un sous
            l'autre, un îlot pour souffler ; des éclats dans le courant du fond ;
  poches    un bassin profond coupé par des murs de roche qui pendent de la voûte jusque sous l'eau : on plonge sous chacun ;
            dans le pied de chaque mur, une poche d'air (une cloche de roche ouverte par le bas, l'eau plus basse dedans) où
            attendent des éclats — dans les salles de SECRETS, un cœur de cristal dans la dernière ;
  bulles    un bassin bas sous des bulles d'eau qui flottent (forme « bulle ») : on y saute, on nage, on en ressort par le
            haut (game/gameplay/LiquidShape.h) jusqu'aux corniches hautes ;
  vagues    un bassin à houle d'une rive à l'autre, des corniches de calcite au-dessus des crêtes, une sur quatre qui cède ;
  grotte    une grotte presque sèche : des buttes de calcaire, des flaques entre elles, une niche fermée par un mur fêlé que
            seul le poids de la Géante brise (« forme_seule », que la preuve d'accès laisse de côté : la forme qu'il faut
            pour entrer dans les Lacs) ;
  ondoyelle le grand lac de la monture : les Ondoyelles y flottent ; domptée, l'une porte Nova d'une rive à l'autre. Depuis
            la 2.241 (simulation 54) elle y a de vrais rôles : elle surfe la houle, remonte le courant de surface qui
            repousse vers la rive de départ, passe d'un coup de queue le jet qui monte au milieu du lac ;
  abysse    (2.241, ABYSSES : des salles ajoutées dans les cases libres de la grille) la salle entièrement sous l'eau, sur le
            principe des salles noyées de la Forge : un dédale de galeries dans le calcaire, tout d'eau (le tracé de la Forge,
            outremonde_forge._labyrinthe), ses lieux secs (une porte et son escalier, un trou, la balise) murés ; des
            courants le long du chemin (avec Nova), des tourbillons aux carrefours, des jets qui battent dans les puits, des
            blocs écraseurs dans les galeries, des cloches d'air ; au bout d'un cul-de-sac, un courant fort que seuls la
            Plombeline (la monture qui plonge) et le Poisson remontent, et derrière un faux plafond la grotte cachée — et
            dans la grotte, un coffret qu'une forme ouvre, coupé par un second mur qu'une autre forme passe (le secret dans
            le secret, outremonde_secrets.coffret). Les Plombelines y attendent, sauvages, au fond. Pas de noyade : le
            moteur ne noie pas.
Partout : des corniches de calcite vers la voûte, la lumière qui tombe d'en haut, des gouttes.

Le plan, tiré de l'arbre seul (le chemin de l'entrée — la salle du bas de la couture — jusqu'à l'antre) : la tablette du
Ralenti temporel dans la salle d'avant le gouffre, sur le chemin obligé, avec sa leçon (deux tirs alternés, puis une herse
qui retombe) ; les Ondoyelles dans les plus grandes salles ; trois coffres de bois hors du chemin, leurs clés de bronze
sur le chemin, avant eux. La Géante : les Lacs la demandent (outremonde_tablettes.py) ; le chemin n'en a pas besoin, seules
les niches à mur fêlé l'attendent.
Ses propres tirages (random.Random(« lacs » + salle)) : rien d'autre du monde ne bouge.
"""
import random
import sys

import outremonde_forge
import outremonde_formes
import outremonde_secrets

ID = "lacs"
OUVERTE = True  # True at the release that opens the region (outremonde.py --ouvrir lacs to try it before)
# Its rows of the grid, from its first row (outremonde.py: LACS), 23 columns, the letters of GRID. 40 rooms, the den of
# Le Léviathan pâle (L) at the end, by a door on its side.
GRILLE = [
    "......RaaRbbRccR.......",
    ".....eeRff.R.cc.dd.....",
    ".....eeRggRRRttRddR....",
    "....RkkRggRhhRuRmmR....",
    ".....kkRssshhRuRmmR....",
    "....ppR.nnRR.qqR.RLL...",
]
SECRETS = {(10, 0), (13, 3), (5, 1), (16, 1)}  # rooms (first cell, row from LACS) whose last air pocket keeps a heart
# 2.241: the rooms wholly under the water (first cell, row from LACS), added in the free cells of the grid (s, t, u).
ABYSSES = {(8, 4), (13, 2), (14, 3)}
PASSAGES = {}  # room -> the forms' passages of its grotto's box (laid again, replaced): outremonde.py adds them to
#                metadata.outremonde.passages
COURANT_FORT = 200  # px/s: the current of a grotto's blind alley (Nova swims 90; the Plombeline takes a quarter, the Poisson too)
GROTTE = "Une grotte cachée sous les eaux !"

CALCAIRE, CORNICHE = "pale_limestone", "calcite_ledge"
PALE = "#a8d4e0"  # the light from above
EMBRUN = "abyss_motes"
GENRES = ("ilots", "courants", "poches", "bulles", "vagues", "grotte")
BOIS = [[["perle", 1], ["eclat", 20]], [["fiole", 1], ["eclat", 15]], [["bombe", 2], ["perle", 1]]]  # the three chests, from the entry on
RALENTI = ("Le Ralenti temporel : tout ralentit autour de toi un instant. Passe entre deux tirs, puis sous la herse ; "
           "il ouvre la Cité des engrenages.")

outremonde_formes.GARDIENS.setdefault("gouffre", "poisson")  # Le Léviathan pâle gives the Poisson (the den's « forme »)

_genre = {}  # room -> its kind (two rooms linked never share it)
_plan_cache = {}


# ----------------------------------------------------------------------------------------------------------- the plan
def _salles(G):
    return sorted((r for r in G.rooms if G.region(r) == ID), key=lambda r: (G.depth.get(r, 0), r))


def _chemin(G):
    """The rooms from the entry (the room below the couture) to the den, in order."""
    out, r = [], "gouffre"
    while r and G.region(r) == ID:
        out.append(r)
        r = G.parent.get(r)
    return out[::-1]


def _plan(G):
    """Where the tablet, the mounts, the chests and their keys go: from the tree alone."""
    if _plan_cache:
        return _plan_cache
    ch = _chemin(G)
    route = ch[:-1]  # the den aside
    ralenti = route[-2] if len(route) > 2 else route[-1] if len(route) > 1 else None  # the room by the den keeps its balise
    # 800 salles par région: the rooms of the band under the region's grid (G.bande_neuve) have their own progression
    # (G.progression_bande); the grid's plan is drawn without them, as it was delivered.
    neuve = getattr(G, "bande_neuve", lambda r: False)
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises and r != "gouffre" and not neuve(r)
            and _cle(G.rooms[r], G) not in ABYSSES]  # 2.241: the abysses keep no chest, key nor mount
    fond = [r for r in hors if not [c for c in G.children.get(r, ()) if not neuve(c)]]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(BOIS)]
    cles = [r for r in route[1:] if r != ralenti]
    cles = (cles + [r for r in hors if r not in coffres + cles])[:len(coffres)]
    grandes = sorted((r for r in _salles(G) if r != "gouffre" and r not in (ch[:1] + [ralenti]) and r not in coffres + cles and not neuve(r)
                      and _cle(G.rooms[r], G) not in ABYSSES),
                     key=lambda r: (-G.rooms[r].cases[0] * G.rooms[r].cases[1], -G.rooms[r].cases[0], r))
    monture = [r for r in grandes if G.rooms[r].cases[0] >= 2][:3]
    if hasattr(G, "progression_bande"):
        bande = G.progression_bande(ID)
        coffres, cles, monture = coffres + bande["coffres"], cles + bande["cles"], monture + bande["grandes"]
    _plan_cache.update({"chemin": ch, "ralenti": ralenti, "coffres": coffres, "cles": cles, "monture": monture})
    return _plan_cache


# ------------------------------------------------------------------------------------------------------------ tools
class _Salle:
    """What a room of the Lacs is drawn with: the generator, the room, its own draws, and what Nova may stand on."""

    def __init__(self, R, G):
        self.R, self.G, self.L, self.T = R, G, G.L, G.T
        self.rng = random.Random("lacs " + R.id)
        self.appuis = []  # (x0, x1, y): the tops Nova stands on (banks, islets, mounds, ledges): creatures start there
        self.iles = []  # (x0, x1, y): those wide enough for a creature of the ground
        self.bassins = []  # (x0, x1, y): the surface of each pool (its level at rest)
        self.lacs = []  # (x0, x1, y): the open water of a lake, where the mounts float
        self.noyee = False  # 2.241: the whole room under the water (abysse)
        self.fond = []  # (x0, x1): the runs of water along its floor (the Plombelines)

    def bloc(self, x0, y0, x1, y1, appui=True):
        self.L.solid(x0, y0, x1, y1, CALCAIRE)
        self.R.take(x0, y0, x1, y1)
        if appui:
            self.appuis.append((x0, x1, y0))
            if x1 - x0 >= 4:
                self.iles.append((x0, x1, y0))

    def corniche(self, x0, x1, y, appui=True):
        self.L.oneway(x0, x1, y, CORNICHE)
        self.R.take(x0 - 1, y - 3, x1 + 1, y + 1)
        if appui:
            self.appuis.append((x0, x1, y))

    def fragile(self, x0, x1, y, respawn=2.5):
        self.L.crumble(x0, y, x1 - x0, delay=0.5, respawn=respawn)
        self.R.take(x0 - 1, y - 3, x1 + 1, y + 1)

    def eau(self, x0, x1, y0, y1=None, houle=None):
        """A pool from y0 down to y1 (the floor); `houle`: (swell in tiles, length, frequency, motion)."""
        y1 = self.R.F if y1 is None else y1
        if x1 <= x0 or y1 <= y0:
            return
        self.L.liquid(x0, x1, y0, y1, "water")
        if houle:
            s, n, f, m = houle
            self.L.data["objects"][-1]["props"].update({"swell": s, "swellLength": n, "swellFrequency": f, "swellMotion": m,
                                                         "waveHeight": 1.0})
        self.R.take(x0, y0 - (houle[0] if houle else 0) - 1, x1, y1)
        self.bassins.append((x0, x1, y0))

    def courant(self, x0, y0, x1, y1, sens, vitesse):
        self.L.current(x0, y0, x1, y1, direction=sens, speed=vitesse)

    def ecraseur(self, x0, y0, w, h, dx=0, dy=0, **p):
        """A crushing block (simulation 50, docs/LEVEL_FORMAT.md « Blocs écraseurs »): from its frame to dx, dy (tiles)."""
        T = self.T
        self.L.obj("crusher", [x0 * T, y0 * T, w * T, h * T], "gameplay", {"dx": dx * T, "dy": dy * T, "style": "basalt", **p})

    def eclats(self, x0, x1, y, n):
        if x1 - x0 >= 1 and n > 0:
            self.G.shards_over(x0, x1, y, n)

    def libre(self, x0, y0, x1, y1):
        return self.R.free(x0, y0, x1, y1)


def _sols(R):
    """The floor kept free in the room, [a, b) from wall to wall: a door's landing, the foot of a hole's stair, a trapdoor,
    the balise (what reserve_links and poser_balise have taken down to the floor)."""
    out = []
    for a, b, c, e in sorted(R.taken):
        if e >= R.F:
            a, c = max(R.X0, a), min(R.x1, c)
            if out and a <= out[-1][1]:
                out[-1] = (out[-1][0], max(out[-1][1], c))
            elif c > a:
                out.append((a, c))
    return out


def _mers(R, sols):
    """What lies between them, [a, b): where the pools go."""
    bords = [R.X0] + [v for ab in sols for v in ab] + [R.x1]
    return [(a, b) for a, b in zip(bords[::2], bords[1::2]) if b > a]


def _cle(R, G):
    cx, cy = G.cells_of[R.id][0]
    return cx, cy - G.LACS


def _marches(S, a, b, prof):
    """Steps of limestone on both ends of [a, b) up to the brim, 4 tiles a step, 3 wide (2 for the last one when the basin is
    shallow): returns the water's span [x0, x1) and its surface."""
    F = S.R.F
    hs = list(range(4, prof, 4)) + [prof]
    w = 3 if len(hs) > 1 else 2
    for k, h in enumerate(hs):
        S.bloc(a + w * k, F - h, a + w * k + w, F)
        S.bloc(b - w * k - w, F - h, b - w * k, F)
    return a + w * len(hs), b - w * len(hs), F - prof


def _remplir(S, x0, x1, surface, piliers):
    """The water of [x0, x1) up to `surface`, cut by pillars (x0, x1, top) standing on the floor: one pool between two of
    those that come out of the water, a pool on top of those under it (held by it, and by the pools beside)."""
    F = S.R.F
    bords, x = [], x0
    for p0, p1, top in sorted(piliers):
        S.bloc(p0, top, p1, F, appui=top <= surface)
        if top > surface:  # under the water: the water on top of it
            S.eau(p0, p1, surface, top)
        else:
            bords.append((x, p0))
            x = p1
    bords.append((x, x1))
    for a, b in bords:
        S.eau(a, b, surface)


# ------------------------------------------------------------------------------------------------------- the kinds
def _ilots(S, a, b):
    """ilots: a shallow lake (4 tiles: a jump from the floor) sown with islets of limestone, shards on the floor of some
    hollows, a current in one in two."""
    rng, F = S.rng, S.R.F
    if b - a < 12:
        return _grotte(S, a, b)
    x0, x1, surface = _marches(S, a, b, 4)
    piliers, x = [], x0 + rng.randint(4, 7)
    while x1 - x >= 9:
        w = rng.randint(3, 5)
        piliers.append((x, x + w, surface - rng.choice((1, 1, 2, 3))))
        x += w + rng.randint(4, 8)
    _remplir(S, x0, x1, surface, piliers)
    trous = list(zip([x0] + [p[1] for p in piliers], [p[0] for p in piliers] + [x1]))
    for k, (p, q) in enumerate(trous):
        if q - p >= 4 and k % 2:
            S.eclats(p + 1, q - 1, F - 1.5, min(3, q - p - 2))
        if q - p >= 5 and k % 2 == 0 and rng.random() < 0.6:
            S.courant(p, surface, q, F, rng.choice(("left", "right")), 80)


def _courants(S, a, b):
    """courants: a deep basin (8 tiles) crossed by two currents, one under the other, each its own way; an islet in the
    middle to breathe on; shards in the current of the bottom."""
    rng, F = S.rng, S.R.F
    if b - a < 22:
        return _ilots(S, a, b)
    x0, x1, surface = _marches(S, a, b, 8)
    m = (x0 + x1) // 2
    piliers = [(m - 2, m + 2, surface - 1)] if x1 - x0 >= 20 else []
    _remplir(S, x0, x1, surface, piliers)
    sens = rng.choice(("left", "right"))
    autre = "right" if sens == "left" else "left"
    for p, q in ((x0, m - 2), (m + 2, x1)) if piliers else ((x0, x1),):
        if q - p >= 3:
            S.courant(p, surface, q, surface + 4, sens, rng.choice((90, 110, 130)))
            S.courant(p, surface + 4, q, F, autre, rng.choice((70, 90)))
            S.eclats(p + 1, q - 1, F - 1.5, min(4, (q - p) // 3))


def _poches(S, a, b, coeur):
    """poches: a deep basin (9 tiles) cut by walls hanging from the vault to 3 tiles under the water: Nova dives under each.
    In the foot of each wall, an air pocket: a bell of rock open below, the water lower inside it, shards over it (in a room
    of SECRETS, a crystal heart in the last one)."""
    R, rng, F, L = S.R, S.rng, S.R.F, S.L
    if b - a < 26:
        return _courants(S, a, b)
    x0, x1, surface = _marches(S, a, b, 9)
    yb = surface + 3  # the foot of a wall: 6 tiles of water under it
    murs, x = [], x0 + 5
    while x1 - x >= 11:
        if S.libre(x, R.Y0, x + 6, yb):
            murs.append(x)
            x += 6 + rng.randint(6, 9)
        else:
            x += 2
    bords, x = [], x0
    for k, m in enumerate(murs):
        yr = surface - 2  # the roof of the pocket: 5 tiles of air over the water inside
        L.solid(m, R.Y0, m + 6, yr, CALCAIRE)  # the wall, from the vault
        L.solid(m, yr, m + 1, yb, CALCAIRE)  # the bell's two sides
        L.solid(m + 5, yr, m + 6, yb, CALCAIRE)
        R.take(m, R.Y0, m + 6, F)
        S.eau(m, m + 6, yb)  # the water under the wall (held by the pools beside it), lower inside the pocket
        bords.append((x, m))
        x = m + 6
        if coeur and k == len(murs) - 1:
            L.heart(m + 3, yb - 2.5)
        else:
            S.eclats(m + 1.5, m + 4.5, yb - 1.5, 2)
        L.light(m + 3, yb - 2, PALE, 50, 0.1)
    bords.append((x, x1))
    for p, q in bords:
        S.eau(p, q, surface)
        if q - p >= 4:
            S.eclats(p + 1, q - 1, F - 1.5, min(3, (q - p) // 3))
    if not murs:  # no wall fits (passages over it): an islet instead
        pass


def _bulles(S, a, b):
    """bulles: a low basin (3 tiles) under bubbles of water floating in the air: one jumps into one, swims, and leaps out
    of its top (LiquidShape.h) towards the high ledges, where the shards are."""
    R, rng, F, L = S.R, S.rng, S.R.F, S.L
    if b - a < 16:
        return _grotte(S, a, b)
    x0, x1, surface = _marches(S, a, b, 3)
    _remplir(S, x0, x1, surface, [])
    y, made = surface - 2, []
    for cx in range(x0 + 4, x1 - 4, 9):
        size = rng.choice((5, 6))
        bx, by = cx - size // 2, y - size
        if by < R.Y0 + 4 or not S.libre(bx - 1, by - 1, bx + size + 1, by + size + 1):
            continue
        L.obj("liquid", [bx * S.T, by * S.T, size * S.T, size * S.T], "gameplay", {"kind": "water", "forme": "bulle", "waveHeight": 1.5})
        R.take(bx - 1, by - 1, bx + size + 1, by + size + 1)
        made.append((bx, bx + size, by))
        y = max(R.Y0 + 12, min(surface - 2, y + rng.choice((-3, -2, 0, 2))))
    for bx0, bx1, by in made[1::2]:  # a ledge over one bubble in two, shards on it
        cy = by - 4
        if S.libre(bx0 - 1, cy - 3, bx1 + 1, cy + 1) and cy > R.Y0 + 4:
            S.corniche(bx0, bx1, cy)
            S.eclats(bx0, bx1, cy - 1.5, 3)


def _vagues(S, a, b):
    """vagues: a pool with a swell from one bank to the other (its banks over the crest), ledges of calcite over the
    crests, one in four crumbling."""
    R, rng, F = S.R, S.rng, S.R.F
    if b - a < 14:
        return _grotte(S, a, b)
    S.bloc(a, F - 5, a + 2, F)
    S.bloc(b - 2, F - 5, b, F)
    houle = (1.0, rng.choice((10, 12, 14)), rng.choice((0.4, 0.5, 0.6)), rng.choice(("right", "left", "standing")))
    S.eau(a + 2, b - 2, F - 3, houle=houle)
    y = F - 8
    n = max(1, round((b - a - 4) / 9) - 1)
    step = (b - a - 4) / (n + 1)
    for k in range(n):
        x = round(a + 2 + step * (k + 1) - 2)
        y = min(F - 7, max(F - 10, y + rng.choice((-2, -1, 0, 1, 2))))
        if k % 4 == 2:
            S.fragile(x, x + 4, y)
        else:
            S.corniche(x, x + 4, y)
            if k % 2:
                S.eclats(x, x + 4, y - 1.5, 2)


def _ondoyelle(S, a, b):
    """ondoyelle: the great lake of the mount, its swell low, ledges over it for those who walk; the Ondoyelles float on
    it, waiting (docs/OUTREMONDE.md, « Les montures »)."""
    R, rng, F = S.R, S.rng, S.R.F
    if b - a < 24:
        return _vagues(S, a, b)
    S.bloc(a, F - 3, a + 2, F)  # a step up to each bank
    S.bloc(b - 2, F - 3, b, F)
    S.bloc(a + 2, F - 7, a + 5, F)
    S.bloc(b - 5, F - 7, b - 2, F)
    houle = (0.8, rng.choice((14, 16, 18)), rng.choice((0.3, 0.35, 0.4)), rng.choice(("right", "left")))
    S.eau(a + 5, b - 5, F - 5, houle=houle)
    S.lacs.append((a + 5, b - 5, F - 5))
    # 2.241 (simulation 54): its roles. A current along the surface that drives back to one bank (the Ondoyelle surfs up
    # it: it takes half of it), and in the middle of the lake a jet across it, on a cycle (its tail stroke goes through).
    sens = rng.choice(("left", "right"))
    S.courant(a + 5, F - 7, b - 5, F - 3, sens, 150)
    m = (a + b) // 2
    S.courant(m - 1, F - 7, m + 2, F, "left" if sens == "right" else "right", 260)
    S.L.data["objects"][-1]["props"].update({"on": 1.5, "off": 1.5, "warn": 0.6})
    y = F - 10
    n = max(1, round((b - a - 10) / 9) - 1)
    step = (b - a - 10) / (n + 1)
    for k in range(n):
        x = round(a + 5 + step * (k + 1) - 2)
        y = min(F - 10, max(F - 13, y + rng.choice((-2, -1, 0, 1, 2))))
        if k % 4 == 2:
            S.fragile(x, x + 4, y)
        else:
            S.corniche(x, x + 4, y)


def _grotte(S, a, b):
    """grotte: an almost dry cave: mounds of limestone, puddles between them (each held by the mounds beside it), often a
    flat bench of 32 tiles first."""
    rng, F = S.rng, S.R.F
    x, h = a, 2
    if b - a >= 40 and rng.random() < 0.7:  # a bench of 32 tiles, flat: the Tirecoque's (190 px of floor on each side)
        S.bloc(x, F - 2, x + 32, F)
        x += 32
    while b - x >= 4:
        w = rng.randint(4, 9)
        if b - x - w < 4:
            w = b - x
        nh = max(1, min(4, h + rng.choice((-1, 0, 1))))
        S.bloc(x, F - nh, x + w, F)
        x, h = x + w, nh
        if b - x >= 7 and rng.random() < 0.6:  # a puddle, held by this mound and the next (at least as high)
            g = rng.randint(3, 4)
            S.bloc(x + g, F - nh, min(b, x + g + rng.randint(3, 6)), F)
            S.eau(x, x + g, F - nh + 1)
            S.eclats(x + 0.5, x + g - 0.5, F - nh + 1 - 1.5, 1)
            x = S.appuis[-1][1]
    if b > x:
        S.bloc(x, F - 1, b, F)


def _niche_geante(S):
    """A niche closed by a cracked wall at the foot of a mound of limestone: only the weight of the Géante breaks it (the
    proof of access leaves it aside: « forme_seule »)."""
    R, L, F, T = S.R, S.L, S.R.F, S.T
    w, h = 12, 7
    xs = [x for x in range(R.X0 + 3, R.x1 - w - 3) if S.libre(x - 2, F - h - 3, x + w + 2, F)]
    if not xs:
        return False
    x = S.rng.choice(xs)
    sens = S.rng.choice((1, -1))
    L.solid(x, F - h, x + w, F - h + 2, CALCAIRE)  # its vault
    mur, autre = (x, x + w - 2) if sens > 0 else (x + w - 2, x)
    L.solid(mur, F - h + 2, mur + 2, F - 3, CALCAIRE)
    L.solid(autre, F - h + 2, autre + 2, F, CALCAIRE)
    L.obj("cracked_wall", [mur * T, (F - 3) * T, 2 * T, 3 * T], "gameplay")
    i0, i1 = x + 2, x + w - 2
    L.shards_line(i0 + 1, F - 1.5, i1 - 1, F - 1.5, 4)
    L.secret(i0, F - h + 2, i1, F, "Une niche sous le calcaire : seul le poids de la Géante brise le mur fêlé.")
    L.light((i0 + i1) / 2, F - 3, PALE, 60, 0.1)
    R.forme_seule.append({"forme": "geante", "rect": [x * T, (F - h + 2) * T, w * T, (h - 2) * T]})
    R.take(x - 2, F - h - 3, x + w + 2, F)
    S.appuis.append((x, x + w, F - h))
    S.iles.append((x, x + w, F - h))
    return True


# ------------------------------------------------------------------------------------------------- the drowned rooms
def _abysse(S):
    """abysse: the whole room under the water (2.241): the Forge's maze of passages (outremonde_forge._labyrinthe), all
    water; what the room keeps free (a door and its stair, a hole, the balise) stays dry, walled in limestone. Returns False
    (nothing drawn) when no draw of the maze passes, or when the room holds the couture."""
    R = S.R
    if getattr(R, "couture", None) is not None:
        return False
    zones = [(max(a, R.X0), max(b, R.Y0), min(c, R.x1), min(d, R.F)) for a, b, c, d in R.taken]
    zones = [z for z in zones if z[2] > z[0] and z[3] > z[1]]
    portes = [z for z in zones if z[3] >= R.F and (z[0] <= R.X0 or z[2] >= R.x1)]  # the doors in the side walls, at the floor
    fondu = True
    while fondu:  # a door above the floor and its stair down the wall: one place
        fondu = False
        for p in zones:
            for q in zones:
                if p is not q and p[0] <= q[2] and q[0] <= p[2] and p[1] <= q[3] and q[1] <= p[3]:  # touching: one place
                    zones.remove(p)
                    zones.remove(q)
                    zones.append((min(p[0], q[0]), min(p[1], q[1]), max(p[2], q[2]), max(p[3], q[3])))
                    fondu = True
                    break
            if fondu:
                break
    for essai in range(48):
        plan = outremonde_forge._labyrinthe(S, zones, random.Random("lacs abysse %s %d" % (R.id, essai)))
        if plan:
            g = plan[0]
            for a, b, c, d in portes:  # no water on a door's sill (a shaft beside it pours there): the rock, a step to climb
                for y in range(max(b, R.Y0), min(d, R.F)):
                    for x in range(max(a, R.X0), min(c, R.x1)):
                        if g[y - R.Y0][x - R.X0] == "l":
                            g[y - R.Y0][x - R.X0] = "r"
            _poser_abysse(S, *plan)
            return True
    return False


def _formes_donnees(G):
    """The forms a guardian of the world gives (what a game can win): only they get a box."""
    f = {v for k, v in outremonde_formes.GARDIENS.items() if k in G.rooms}
    return [x for x in outremonde_secrets.FORMES if x in f]


def _grotte_cachee(S, g, voisins, domes, grille, rng):
    """The grotto hidden over a blind alley of the top row of the maze: a shaft of water from the passage up to a floor of
    limestone, a false ceiling over its foot (it looks like the rock), the air of the grotto over the floor. Painted in
    `g` ('r' rock, 'l' water, 'a' air); returns (i, j, its rect in tiles, the shaft's columns) or None."""
    R = S.R
    X0, x1, Y0, F = R.X0, R.x1, R.Y0, R.F
    nx, ny, cx, yb = grille

    def at(x, y):
        return g[y - Y0][x - X0] if X0 <= x < x1 and Y0 <= y < F else "r"

    def tout(a, b, c, d, v):
        return all(at(x, y) == v for y in range(b, d) for x in range(a, c))

    def cloches(a, b, c, d):
        """The air bells of the maze in the way (no one drowns in the Lakes: the grotto may fill them with rock)."""
        return [(k, m) for k, m in domes if a < cx(k) + 7 and cx(k) + 1 < c and b < yb(m) - 5 and yb(m) - 9 < d]

    def roc(a, b, c, d):
        pris = cloches(a, b, c, d)
        return all(at(x, y) == "r" or any(cx(k) + 1 <= x < cx(k) + 7 and yb(m) - 9 <= y < yb(m) - 5 for k, m in pris)
                   for y in range(b, d) for x in range(a, c))

    culs = sorted(c for c in voisins if len(voisins[c]) == 1 and c[1] > 0)
    rng.shuffle(culs)
    for i, j in sorted(culs, key=lambda c: -c[1]):
        top = Y0 + 1
        fond = yb(j) - 9  # the grotto's floor (the shaft's water rises to it)
        if fond - top < 4 or not tout(cx(i) + 4, yb(j) - 5, cx(i) + 8, yb(j) - 4, "l"):
            continue
        # the widest the rock allows (room for a double box beyond the shaft), from 30 down to 18 tiles
        essais = [(w, d) for w in range(30, 17, -2) for d in sorted(range(-w + 9, 4), key=lambda d: (min(abs(d - 3), abs(d + w - 9)), d))]
        for w, d in essais:
            gx0, gx1 = cx(i) + d, cx(i) + d + w
            if gx0 < X0 + 2 or gx1 > x1 - 2 or not gx0 + 1 <= cx(i) + 4 or not cx(i) + 8 <= gx1 - 1:
                continue
            if not roc(gx0 - 1, top - 1, gx1 + 1, fond + 1) or not roc(cx(i) + 3, fond, cx(i) + 9, yb(j) - 5):
                continue
            for k, m in cloches(gx0 - 1, top - 1, gx1 + 1, yb(j) - 5):
                for y in range(yb(m) - 9, yb(m) - 5):
                    for x in range(cx(k) + 1, cx(k) + 7):
                        g[y - Y0][x - X0] = "r"
                domes.remove((k, m))
            for y in range(top, fond):
                for x in range(gx0, gx1):
                    g[y - Y0][x - X0] = "a"
            for y in range(fond, yb(j) - 5):
                for x in range(cx(i) + 4, cx(i) + 8):
                    g[y - Y0][x - X0] = "l"
            return i, j, (gx0, top, gx1, fond), (cx(i) + 4, cx(i) + 8)
    return None


def _poser_abysse(S, g, liens, domes, seches, grille, rng):
    R, L, G, T = S.R, S.L, S.G, S.T
    X0, x1, Y0, F = R.X0, R.x1, R.Y0, R.F
    nx, ny, cx, yb = grille
    voisins = {}
    for lien in liens:
        a, b = tuple(lien)
        voisins.setdefault(a, []).append(b)
        voisins.setdefault(b, []).append(a)
    grotte = _grotte_cachee(S, g, voisins, domes, grille, random.Random("lacs grotte " + R.id))

    def at(x, y):
        return g[y - Y0][x - X0] if X0 <= x < x1 and Y0 <= y < F else "r"

    def tout(a, b, c, d, v):
        return all(at(x, y) == v for y in range(b, d) for x in range(a, c))

    def rects(v):
        """The tiles of v in rectangles: runs of a row, stacked while the rows below repeat them."""
        out, pris = [], set()
        for y in range(Y0, F):
            x = X0
            while x < x1:
                if at(x, y) != v or (x, y) in pris:
                    x += 1
                    continue
                e = x
                while e < x1 and at(e, y) == v and (e, y) not in pris:
                    e += 1
                b = y + 1
                while b < F and all(at(u, b) == v and (u, b) not in pris for u in range(x, e)) and at(x - 1, b) != v and at(e, b) != v:
                    b += 1
                for yy in range(y, b):
                    for u in range(x, e):
                        pris.add((u, yy))
                out.append((x, y, e, b))
                x = e
        return out

    for a, b, c, d in rects("r"):
        L.solid(a, b, c, d, CALCAIRE)
    for a, b, c, d in rects("l"):
        L.liquid(a, c, b, d, "water")
    R.take(X0, Y0, x1, F)
    debut = min((c for c in voisins if c[1] == 0), default=min(voisins)) if voisins else (0, 0)
    avant, file = {debut: None}, [debut]
    for c in file:
        for n in sorted(voisins.get(c, [])):
            if n not in avant:
                avant[n] = c
                file.append(n)
    chemin, c = [], file[-1]  # the long way: from a shaft of the floor to the farthest cell
    while c is not None:
        chemin.append(c)
        c = avant.get(c)
    sur = {frozenset(p) for p in zip(chemin, chemin[1:])}
    rang = {c: k for k, c in enumerate(reversed(chemin))}
    culs = [c for c in voisins if len(voisins[c]) == 1 and c[1] > 0]
    cul_grotte = grotte[:2] if grotte else None
    for k, lien in enumerate(sorted(liens, key=sorted)):
        (i, j), (m, n) = sorted(lien)
        vers_grotte = cul_grotte in ((i, j), (m, n))
        if j == n:
            a, b = cx(i) + 6, cx(m) + 6  # from the middle of a cell to the middle of the next: no two overlap
            if not tout(a, yb(j) - 5, b, yb(j), "l"):
                continue
            if vers_grotte:  # the strong current of the grotto's alley: back out of it
                L.current(a, yb(j) - 5, b, yb(j), "left" if cul_grotte == (m, n) else "right", COURANT_FORT)
                continue
            if (lien not in sur and rng.random() < 0.6) or (lien in sur and k % 2):
                continue
            droite = rang[(i, j)] < rang[(m, n)] if lien in sur else len(voisins[(m, n)]) == 1
            L.current(a, yb(j) - 5, b, yb(j), "right" if droite else "left", rng.choice((40, 50, 60)))
            if lien in sur and k % 3 == 0 and tout(cx(i) + 10, yb(j) - 5, cx(i) + 13, yb(j), "l"):
                S.ecraseur(cx(i) + 10, yb(j) - 5, 3, 2, dy=3, mode=rng.choice(("slam", "watch")),
                           rest=round(rng.uniform(1.2, 1.8), 1), phase=round(rng.uniform(0, 2), 1))
        elif tout(cx(i) + 8, yb(n) - 5, cx(i) + 11, yb(j) - 5, "l"):
            if vers_grotte:
                L.current(cx(i) + 8, yb(n) - 5, cx(i) + 11, yb(j) - 5, "down" if cul_grotte == (m, n) else "up", COURANT_FORT)
            elif lien in sur:  # a jet in the shaft, its way the path's: it beats, then rests
                haut = rang[(i, j)] < rang[(m, n)]
                L.current(cx(i) + 8, yb(n) - 5, cx(i) + 11, yb(j) - 5, "up" if haut else "down", 140)
                L.data["objects"][-1]["props"].update({"on": 1.4, "off": 1.6, "warn": 0.6, "phase": round(rng.random(), 2)})
    # The whirlpools: a crossroads of three ways or more turns (it draws a little towards its middle).
    for (i, j), ns in sorted(voisins.items()):
        if len(ns) >= 3 and j > 0 and tout(cx(i) + 1, yb(j) - 5, cx(i) + 11, yb(j), "l") and rng.random() < 0.7:
            L.current(cx(i) + 1, yb(j) - 5, cx(i) + 11, yb(j), rng.choice(("cw", "ccw")), rng.choice((90, 110)))
            L.data["objects"][-1]["props"]["pull"] = 0.25
    for i, j in culs:
        if (i, j) != cul_grotte and tout(cx(i) + 2, yb(j) - 2, cx(i) + 10, yb(j), "l"):
            S.eclats(cx(i) + 2, cx(i) + 10, yb(j) - 1, 3)
    if grotte:
        _remplir_grotte(S, *grotte)
    print(f"lacs : abysse {R.id}" + (f", grotte cachée {grotte[2]}" if grotte else ", pas de place pour la grotte cachée")
          + (f", coffret {'+'.join(p['forme'] for p in PASSAGES[R.id])}" if R.id in PASSAGES else ""), file=sys.stderr)
    for a, b, c, d in seches:
        L.light((a + c) / 2, d - 4, PALE, 90, 0.2)
    for i, j in domes:
        L.light(cx(i) + 3.5, yb(j) - 7, PALE, 70, 0.15)
    L.dark_zone(X0, Y0, x1, F, 0.7)
    S.noyee = True
    S.fond = [(a, e) for a, e in _fonds(g, X0, x1, Y0, F)]


def _fonds(g, X0, x1, Y0, F):
    """The runs of water along the floor (where the Plombelines graze)."""
    out, x = [], X0
    while x < x1:
        if g[F - 1 - Y0][x - X0] != "l":
            x += 1
            continue
        e = x
        while e < x1 and g[F - 1 - Y0][e - X0] == "l":
            e += 1
        out.append((x, e))
        x = e
    return out


def _remplir_grotte(S, i, j, rect, puits):
    """The grotto: its false ceiling over the shaft's foot, the shards on its floor, its light, its secret; a box of the
    forms on its far side (a second wall inside it that another form passes: the secret in the secret)."""
    R, L, G, T = S.R, S.L, S.G, S.T
    gx0, top, gx1, fond = rect
    p0, p1 = puits
    L.fake_wall(p0, fond + 1, p1, fond + 4, CALCAIRE)  # seen from the passage: the rock
    est = p0 - gx0 < gx1 - p1  # the shaft at the west end: the box at the east one
    L.secret(gx0, top, gx1, fond, GROTTE)
    L.light((gx0 + gx1) / 2, fond - 2, PALE, 110, 0.15)
    R.forme_seule.append({"forme": "poisson", "rect": [gx0 * T, top * T, (gx1 - gx0) * T, (fond - top) * T]})
    pres = (p1 + 1, p1 + 6) if est else (p0 - 6, p0 - 1)
    S.eclats(pres[0], pres[1], fond - 1, 3)
    formes = _formes_donnees(G)
    o = list(formes)
    random.Random("lacs grotte formes " + R.id).shuffle(o)
    dehors = [f for f in o if f not in ("ressort", "poisson", "boule", "helico")]
    for forme in dehors:
        dedans = [f for f in o if f != forme and f not in ("ressort", "poisson", "geante")]
        if forme != "mini" and "mini" in dedans:
            dedans = ["mini"]
        double = dedans[0] if dedans else None
        iw, ih = outremonde_secrets.mesures(forme, double)
        elan, recul = outremonde_secrets.gabarit(forme)[3:]
        bw = iw + 2
        if ih + 1 > fond - top:
            continue
        if est:
            x = gx1 - recul - bw
            if x - elan < p1 + 1:
                continue
        else:
            x = gx0 + recul
            if x + bw + elan > p0 - 1:
                continue
        PASSAGES[R.id] = outremonde_secrets.coffret(G, forme, x, fond, est, False, interieure=double)
        return
    L.heart((gx1 - 3) if est else (gx0 + 3), fond - 1.5)  # no form to give yet: a crystal heart at the far end


# ------------------------------------------------------------------------------------------------------------ above
def _etages(S, haut, spacing=4):
    """Ledges of calcite one over the other up to row `haut`, each within reach of one below (the double jump)."""
    R, rng = S.R, S.rng
    below = [(R.X0, R.x1)]
    y, made = R.F - spacing - 3, []
    while y >= haut:
        level = []
        for _ in range(rng.randint(2, 4)):
            w = rng.randint(4, 8)
            xs = [x for x in range(R.X0 + 1, R.x1 - w)
                  if any(x <= q + 2 and x + w >= p - 2 for p, q in below) and S.libre(x - 2, y - 3, x + w + 2, y + 1)]
            if not xs:
                continue
            x = rng.choice(xs)
            S.corniche(x, x + w, y, appui=False)
            level.append((x, x + w))
            made.append((x, x + w, y))
        if not level:
            break
        below = level
        y -= spacing
    return made


# ----------------------------------------------------------------------------------------------- what the plan lays
def _tablette(S):
    """The tablet of the Ralenti temporel on its stone, near the middle of a floor kept dry, and its lesson on another dry
    stretch: two lasers that fire in turn (pass between two shots), then a portcullis that falls and rises again."""
    R, L, F, G = S.R, S.L, S.R.F, S.G
    mid = (R.X0 + R.x1) / 2

    def place(w, h):
        xs = [x for x in range(R.X0 + 3, R.x1 - w - 3) if S.libre(x - 1, F - h, x + w + 1, F)]
        return min(xs, key=lambda v: abs(v + w / 2 - mid)) if xs else None
    x = place(12, 9)
    assert x is not None, "%s : pas de place pour la tablette du Ralenti temporel (%s ; pris au sol : %s)" % (
        R.id, (R.X0, R.x1, R.F), sorted(t for t in R.taken if t[3] > F - 9))
    L.solid(x + 3, F - 2, x + 9, F, "ruin_stone")
    t = L.power(x + 6, F - 3.5, "time_slow", RALENTI)
    L.light(x + 6, F - 5, PALE, 150, 0.12)
    L.decor("ruin_pillar", x + 1, F, "bg_decor", tint="#a8c0cc")
    R.take(x - 1, F - 9, x + 13, F)
    S.appuis.append((x + 3, x + 9, F - 2))
    # The lesson: two beams from the vault, in turn, then the portcullis (a crushing block that falls to the floor).
    y = place(10, 10)
    if y is not None:
        for k, cx in enumerate((y + 1, y + 4)):
            L.laser(cx + 0.5, F - 10, 10, rotation=90, on=0.9, off=0.9, warn=0.5, phase=round(k * 0.9, 1))
        L.obj("crusher", [(y + 6) * G.T, (F - 9) * G.T, 3 * G.T, 2 * G.T], "gameplay",
              {"dx": 0, "dy": 7 * G.T, "style": "steel", "mode": "slam", "rest": 1.6, "phase": 0.4})
        R.take(y - 1, F - 10, y + 11, F)
        L.sign(y - 0.5, F, "Ralentis le temps (le pouvoir équipé) pour passer entre deux tirs, puis sous la herse.")
    return t


def _sol_sec(S, w, h=5, marge=3):
    """Floor columns [x, x + w) free `h` tiles up and `marge` beside, the nearest the middle: kept dry (taken down to the
    floor, the pools go around it)."""
    R = S.R
    xs = [x for x in range(R.X0 + 3, R.x1 - w - 3) if S.libre(x - marge, R.F - h, x + w + marge, R.F)]
    if not xs:
        return None
    mid = (R.X0 + R.x1) / 2
    x = min(xs, key=lambda v: abs(v + w / 2 - mid))
    R.take(x - 1, R.F - h, x + w + 1, R.F)
    return x


def _coffre(S, butin):
    R, L, F, T = S.R, S.L, S.R.F, S.T
    x = _sol_sec(S, 4)
    assert x is not None, "%s : pas de place pour le coffre" % R.id
    c = L.obj("om_coffre", [x * T + 16, F * T - 32, 32, 32], props={"sorte": "bois", "butin": butin})
    L.light(x + 2, F - 2, PALE, 60, 0.1)
    return c


def _cle_bronze(S):
    R, L, F, T = S.R, S.L, S.R.F, S.T
    x = _sol_sec(S, 3, marge=2)
    assert x is not None, "%s : pas de place pour la clé" % R.id
    return L.obj("om_objet", [x * T + 16, F * T - 28, 16, 16], props={"objet": "clebronze", "n": 1})


def _preuve(R, G, nom, but):
    """A run the solver must find, from each passage of the room to `but` (an id)."""
    R.noms = G.K.passages(R)
    for p in sorted(R.noms):
        G.K.preuve(R, "%s depuis %s" % (nom, p), p, but)


# ------------------------------------------------------------------------------------------------------------- build
def batir(R, G):
    S = _Salle(R, G)
    R.forme_seule = []
    plan = _plan(G)
    cle = _cle(R, G)
    gardes = []
    if R.id == plan["ralenti"]:
        gardes.append(_tablette(S))
    if R.id in plan["coffres"]:
        gardes.append(_coffre(S, BOIS[plan["coffres"].index(R.id) % len(BOIS)]))
    if R.id in plan["cles"]:
        gardes.append(_cle_bronze(S))
    PASSAGES.pop(R.id, None)
    if cle in ABYSSES and _abysse(S):  # 2.241: the whole room under the water
        _genre[R.id] = "abysse"
        R.lacs = S
        G.L.emitter(R.X0, R.Y0, R.x1, R.F, EMBRUN, 0.6)
        return
    if R.id == plan["chemin"][0]:
        genre = "grotte"  # the entry: a halte, nothing in the way
    elif R.id in plan["monture"]:
        genre = "ondoyelle"
    elif cle in SECRETS:
        genre = "poches"  # its heart in the last air pocket
    else:
        voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
        choix = [g for g in GENRES if g not in voisins] or list(GENRES)
        genre = choix[S.rng.randrange(len(choix))]
    _genre[R.id] = genre
    import outremonde_lacs_boss  # the bosses of the Lacs, their arenas (their genre drawn all the same: the neighbours keep theirs)
    if R.id in outremonde_lacs_boss.SALLES:
        R.lacs = None  # peupler lays nothing there: the boss alone
        outremonde_lacs_boss.arene(R, G)
        return
    if genre == "grotte" and R.id != plan["chemin"][0]:
        _niche_geante(S)
    coeur = cle in SECRETS
    for a, b in _mers(R, _sols(R)):
        if b - a < 8:  # a few tiles of bare floor between two passages
            continue
        if genre == "ilots":
            _ilots(S, a, b)
        elif genre == "courants":
            _courants(S, a, b)
        elif genre == "poches":
            _poches(S, a, b, coeur)
            coeur = False
        elif genre == "bulles":
            _bulles(S, a, b)
        elif genre == "vagues":
            _vagues(S, a, b)
        elif genre == "ondoyelle":
            _ondoyelle(S, a, b)
        else:
            _grotte(S, a, b)
    made = _etages(S, R.Y0 + 7)
    for x0, x1, y in S.rng.sample(made, min(len(made), 2 + R.cases[1])):
        S.eclats(x0, x1, y - 1.5, 2)
    S.appuis += [m for m in made if m[1] - m[0] >= 5][:4]
    for i in gardes:
        if i:
            _preuve(R, G, "le trésor", i)
    R.lacs = S  # what peupler places its creatures on
    G.L.emitter(R.X0, R.Y0, R.x1, R.F, EMBRUN, 1.0)
    for _ in range(R.cases[0] * R.cases[1] + 1):
        G.L.light(S.rng.uniform(R.X0 + 6, R.x1 - 6), S.rng.uniform(R.Y0 + 4, R.Y0 + 14), PALE, 140, 0.1)
    for x0, x1, y in S.rng.sample(S.bassins, min(2, len(S.bassins))):
        G.L.light((x0 + x1) / 2, y + 1, "#6fb4d0", 90, 0.15)


# ------------------------------------------------------------------------------------------------------- creatures
SOL = ("perlaguet", "souffleau", "tirecoque", "affleurine", "perlaguet", "affleurine")  # the small ones of the ground
AIR = ("larmiere", "larmiere", "bercelame")
MEUTE = ("perlaguet", "souffleau", "tirecoque", "affleurine")  # the pack a Bercelame leads


def peupler(R, G, m):
    """3 to 10 creatures by the size of the room: two in three on what stands out of the water (banks, islets, mounds),
    the rest in the air over the lakes. A Tufarque (with the Souffleau it spawns behind it, 84 px away) or a Buvonde on a
    wide top, one at most; a Bercelame at most a room (her death stuns the whole pack of the world: none is ever laid
    asleep). The Ondoyelles wait on the lake of the mount; the Buvonde (a still basin) needs a top of 5 tiles only. The rules of the bestiary (docs/OUTREMONDE.md, « Les Lacs du
    dessous ») are kept: the Tufarque faces right with 130 px of flat top behind him and 100 px of free ceiling, a
    Tirecoque only on a top of 30 tiles, a Perlaguet never by a door (the first path) and a true energy orb in his room,
    a Larmière 5 tiles from any wall, a Bercelame over two pack beasts at least and 4 free tiles below her."""
    S = getattr(R, "lacs", None)
    if S is None:
        return 0
    if S.noyee:  # 2.241: the Plombelines graze along the floor of a drowned room, two at most, far from the balise
        n = 0
        for x0, x1 in sorted(S.fond, key=lambda f: f[0] - f[1])[:2]:
            if x1 - x0 >= 14:
                before = len(G.L.data["objects"])
                G.foe(R, "plombeline", (x0 + x1) / 2, R.F, max(2, (x1 - x0) // 2 - 3))
                n += len(G.L.data["objects"]) > before
        import outremonde_lacs_boss
        return n + outremonde_lacs_boss.abysse(R, G, S)  # 2.241: more of them, and the swimmers of the Lacs
    rng = random.Random("lacs peuple " + R.id)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 10)
    pris = []  # (x, y): one creature a spot
    perle = []
    debut = len(G.L.data["objects"])
    n = 0

    def loin(x, y):
        return all(abs(x - a) >= 5 or abs(y - b) >= 3 for a, b in pris)

    def pose(kind, x, y, patrol):
        nonlocal n
        before = len(G.L.data["objects"])
        G.foe(R, kind, x, y, patrol)
        if len(G.L.data["objects"]) > before:
            pris.append((x, y))
            n += 1

    for x0, x1, y in S.lacs:  # the mounts, waiting on the waves
        for k, x in enumerate(range(x0 + 6, x1 - 6, 22)):
            if k < 2:
                pose("ondoyelle", x + 0.5, y + 1, 4)
    dedans = lambda p: R.X0 + 6 <= p[0] and p[1] <= R.x1 - 6
    larges = [i for i in S.iles if dedans(i) and i[1] - i[0] >= 11 and S.libre(i[0], i[2] - 7, i[1], i[2])]
    petits = [p for p in S.iles + S.appuis if dedans(p) and p[1] - p[0] >= 3 and p not in larges]
    sol = max(1, veut * 2 // 3)
    gros = rng.choice(("tufarque", "buvonde", "tufarque", "buvonde", None))
    if gros == "tufarque" and not larges:
        gros = "buvonde"
    if gros == "tufarque":  # its Souffleau spawns 84 px behind it, on the same top
        places = [(x0 + 9.5, y) for x0, x1, y in larges]
    else:  # a still basin of 24 px: a top of 5 tiles under 3 free ones
        places = [((x0 + x1) / 2, y) for x0, x1, y in S.iles + S.appuis
                  if dedans((x0, x1)) and x1 - x0 >= 5 and S.libre(x0, y - 3, x1, y)]
    for x, y in rng.sample(places, len(places)):
        if not gros or n >= sol:
            break
        if loin(x, y):
            pose(gros, x, y, 0)
            gros = None
    for x0, x1, y in [p for p in petits if p[1] - p[0] >= 30][:1]:  # the bench of a cave: its Tirecoque
        if n < sol and loin((x0 + x1) / 2, y):
            pose("tirecoque", (x0 + x1) / 2, y, 2)
    for x0, x1, y in rng.sample(petits, len(petits)):
        if n >= sol:
            break
        x = (x0 + x1) / 2
        kind = rng.choice(SOL)
        if kind == "tirecoque" and x1 - x0 < 30:  # 190 px of flat top on each side
            kind = "affleurine"
        vraie = None  # the true orb he mimics, in sight on another top, 8 tiles away at least
        if kind == "perlaguet":
            autres = [((a + b) / 2, c) for a, b, c in S.iles + S.appuis if dedans((a, b))
                      and abs((a + b) / 2 - x) >= 8 and abs((a + b) / 2 - x) <= 30 and S.libre(a, c - 2, b, c)]
            vraie = perle[0] if perle else (autres[0] if autres else None)
            if vraie is None or any(abs(x - (R.X0 if d == "w" else R.x1)) < 12 for d, _ in R.doors):
                kind = "souffleau"  # never on the first path, never without his orb
        if loin(x, y):
            pose(kind, x, y, 0 if kind == "perlaguet" else max(0, (x1 - x0 - 2) // 2))
            if kind == "perlaguet" and pris[-1:] == [(x, y)] and not perle:
                perle.append(vraie)
                G.L.orb("energy_orb", vraie[0], vraie[1] - 1.5)
                pris.append(vraie)
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.F - 22, R.F - 9, 3)
           if S.libre(x - 1, y - 2, x + 2, y + 1)]
    cheffe = False
    meute = sum(1 for o in G.L.data["objects"][debut:] if o.get("props", {}).get("enemy") in MEUTE)
    for x, y in rng.sample(air, len(air)):
        if n >= veut:
            break
        if loin(x, y):
            kind = rng.choice(AIR)
            if kind == "bercelame" and (cheffe or meute < 2 or not S.libre(x - 1, y, x + 2, y + 4)):
                kind = "larmiere"
            if kind == "larmiere" and not S.libre(x - 5, y - 2, x + 6, y + 1):
                continue  # 80 px from any wall
            cheffe = cheffe or kind == "bercelame"
            pose(kind, x, y, 3)
    import outremonde_lacs_boss  # 2.241: the new creatures of the Lacs, in the place of some already drawn
    outremonde_lacs_boss.nouvelles(R, G, S, debut)
    return n


# ------------------------------------------------------------------------------------------------------------ the den
def antre(R, G):
    """Le Léviathan pâle in the whole room: a floor of limestone where he walks (dry: his waves run on it), perches of
    calcite 4 and 8 tiles up, a pool of still water held against the far wall behind him, the light falling from the vault.
    Nova has no Poisson yet: it is his to give (the room's « forme », outremonde_formes.GARDIENS)."""
    L, T = G.L, G.T
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    step = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - step * 20
    boss = L.enemy("leviathan_pale", hx, R.F, patrol_tiles=10, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 7, R.F - 10, hx + 7, R.F)
    # The pool behind him, against the far wall: held by the wall, a bank of limestone and the floor.
    p0, p1 = (far - 6, far) if entry_w else (far, far + 6)
    b0, b1 = (p0 - 2, p0) if entry_w else (p1, p1 + 2)
    if R.free(min(p0, b0), R.F - 3, max(p1, b1), R.F):
        L.solid(b0, R.F - 3, b1, R.F, CALCAIRE)
        L.liquid(p0, p1, R.F - 3, R.F, "water")
        R.take(min(p0, b0), R.F - 4, max(p1, b1), R.F)
    a, b = (R.X0 + 14, R.x1 - 10) if entry_w else (R.X0 + 10, R.x1 - 14)
    for k, y in enumerate((R.F - 4, R.F - 8)):
        for x in range(a + (k % 2) * 7, b - 5, 14):
            if R.free(x - 1, y - 3, x + 6, y + 1):
                L.oneway(x, x + 5, y, CORNICHE)
                R.take(x - 1, y - 3, x + 6, y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/mycelia_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + step * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # his to give, by the door: taken on the way out
    L.orb("health_orb", near + step * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "hint", "params": {
        "text": "Le Léviathan pâle s'enfonce dans l'eau sans fond. Le cœur de cristal qu'il gardait est à toi.", "duration": 4.0}}])
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 4 + (i % 3) * 5, PALE, 130, 0.12)
    L.emitter(R.X0, R.Y0, R.x1, R.F, EMBRUN, 1.6)
