"""2.242 : La Forge noyée (rangées FORGE et plus ; antre « fonderie », Le Fondeur, qui donne la Géante).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

Une salle de la Forge : son sol est noyé de lave, sauf là où Nova pose les pieds en entrant (le seuil d'une porte, le pied de
l'escalier d'un trou, la balise). Entre ces sols sûrs, la « traversée » que donne le plan de la salle (PLAN, une lettre par
case, comme GRILLE) :
  G  des îlots de scorie entre des fosses de lave, des geysers qui jaillissent des fosses ; une salle sur deux, un îlot creux
     cache une poche, et la poche une autre (SECRETS) : on y entre par le flanc de l'îlot, juste au-dessus de la lave ;
  V  un bassin de lave à vagues d'une rive à l'autre, des grilles au-dessus des crêtes, quelques-unes qui cèdent ;
  P  une fosse de lave calme sous une file de plateformes fragiles, une grille solide de loin en loin ;
  B  une fosse de lave sous des balanciers de forge (les chaînes-balançoires) ;
  M  le grand lac de lave (la monture de lave) ;
  N  la salle noyée (la combinaison, les blocs écraseurs).
Tout bassin est tenu (tests/test_liquid_containment.cpp) : un îlot, une rive ou le sol de la salle sur ses côtés et dessous.
Ce qui passe d'un sol sûr à l'autre ne demande que le double saut : les geysers du chemin ne montent pas plus haut qu'un saut
au-dessus des îlots (l'analyse d'accès tient leur colonne pour mortelle), les plus hauts gardent les éclats.
Ses propres tirages (random.Random(« forge » + salle)) : rien d'autre du monde ne bouge.
"""
import heapq
import random

import outremonde_formes

ID = "forge"
OUVERTE = True  # True at the release that opens the region (outremonde.py --ouvrir forge to try it before)
# Its rows of the grid, from its first row (outremonde.py: FORGE), 23 columns, the letters of GRID. 40 rooms, the den of
# Le Fondeur (F) at the end, by a door on its side.
GRILLE = [
    "......RaaRbbbRccR......",
    ".....ddR.gg.R.cchhR....",
    ".....ddRiiiRjj.Rhh.....",
    ".....kkRllR.mR.nnR.....",
    "....RkkRll.Rm.Rnn..R...",
    "....qqqRooRrrrR.sssRFF.",
]
# The crossing of each room, read at its first cell (the smallest column, then row): see the top of the file.
PLAN = [
    "......GVVPMMMGNNB......",
    ".....VVP.MM.G.NNGG.....",
    ".....VVBMMMPVV.GG.....",
    ".....NNGVV.B.G.MMP.....",
    "....GNNGVV.B.G.MM..G...",
    "....MMMBNNGVVVG.MMMPFF.",
]
SECRETS = {(6, 0), (13, 0), (12, 1), (7, 3), (13, 3), (10, 5)}  # the rooms (first cell, row from FORGE) whose island hides a pocket
ENTREE = (7, 0)  # the room the pipe from Les Sables creux opens into: the lava suit lies there (the rooms N need it)
LANTERNE = (10, 0)  # the lake beside it: the ember lantern lies there (« lanterne_braise »: under the lava, Nova sees 15 tiles, not 5)
COEURS = {(13, 3), (10, 5)}  # ... and whose second pocket keeps a crystal heart (the others: shards)

LAVE = "#ff7a3d"
BRAISE = "embers_rising"

outremonde_formes.GARDIENS.setdefault("fonderie", "geante")  # Le Fondeur gives the Géante (the den's « forme »)


# ------------------------------------------------------------------------------------------------------------ tools
class _Salle:
    """What a Forge room is drawn with: the generator, the room, its own draws, and what Nova may stand on."""

    def __init__(self, R, G):
        self.R, self.G, self.L, self.T = R, G, G.L, G.T
        self.rng = random.Random("forge " + R.id)
        self.appuis = []  # (x0, x1, y): the tops Nova stands on (islands, banks, grates): perches and creatures start there
        self.iles = []  # (x0, x1, y): the islands and banks wide enough for a creature of the ground
        self.fosses = []  # (x0, x1, y): the surface of each pool (its level at rest)
        self.grilles = []  # (x0, x1, y): the grates of the crossing: a small creature of the ground keeps to one

    # the room's own shapes
    def bloc(self, x0, y0, x1, y1):
        self.L.solid(x0, y0, x1, y1, self.G.ROCK)
        self.R.take(x0, y0, x1, y1)

    def grille(self, x0, x1, y, appui=True):
        self.L.oneway(x0, x1, y, self.G.BRANCH)
        self.R.take(x0 - 1, y - 3, x1 + 1, y + 1)
        if appui:
            self.appuis.append((x0, x1, y))
            self.grilles.append((x0, x1, y))

    def fragile(self, x0, x1, y, respawn=2.5):
        self.L.crumble(x0, y, x1 - x0, delay=0.45, respawn=respawn, style="basalt")
        self.R.take(x0 - 1, y - 3, x1 + 1, y + 1)

    def lave(self, x0, x1, y, houle=None):
        """A pool from its surface y down to the floor; `houle`: (swell in tiles, length, frequency, motion)."""
        self.L.liquid(x0, x1, y, self.R.F, "lava")
        if houle:
            s, n, f, m = houle
            self.L.data["objects"][-1]["props"].update({"swell": s, "swellLength": n, "swellFrequency": f, "swellMotion": m,
                                                         "waveHeight": 1.0})
        self.R.take(x0, y - (houle[0] if houle else 0) - 1, x1, self.R.F)
        self.fosses.append((x0, x1, y))

    def geyser(self, cx, haut, periode, phase, jet=1.4, largeur=2, pied=None):
        """A geyser of lava from the floor of a calm pool at column cx, or from a solid top at row `pied` (its mouth in a pool
        without waves or on the ground: tests/test_liquid_containment.cpp)."""
        T, F = self.T, self.R.F if pied is None else pied
        self.L.obj("geyser", [(cx - largeur / 2) * T, (F - haut) * T, largeur * T, haut * T], "gameplay",
                   {"kind": "lava", "columnWidth": largeur, "columnHeight": haut, "period": periode, "jetTime": jet,
                    "warnTime": 0.8, "phase": round(phase, 2)})

    def ecraseur(self, x0, y0, w, h, dx=0, dy=0, **p):
        """A crushing block (simulation 50, docs/LEVEL_FORMAT.md « Blocs écraseurs »): from its frame to dx, dy (tiles)."""
        T = self.T
        self.L.obj("crusher", [x0 * T, y0 * T, w * T, h * T], "gameplay", {"dx": dx * T, "dy": dy * T, "style": "forge", **p})

    def eclats(self, x0, x1, y, n):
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
    """What lies between them: the seas of lava, [a, b)."""
    bords = [R.X0] + [v for ab in sols for v in ab] + [R.x1]
    return [(a, b) for a, b in zip(bords[::2], bords[1::2]) if b > a]


def _plan(R, G):
    cx, cy = G.cells_of[R.id][0]
    return PLAN[cy - G.FORGE][cx], (cx, cy - G.FORGE)


# ------------------------------------------------------------------------------------------------------- the crossings
def _iles(S, a, b, poche=False):
    """G: islands of slag between pits of lava, geysers in some pits. Each pit is held by the islands on its sides."""
    R, rng, F = S.R, S.rng, S.R.F
    poche_faite = not poche or b - a < 28
    x, h = a, 3
    pits = []
    while True:
        reste = b - x
        if not poche_faite and reste >= 25 and x - a >= 4:  # by the first pit, where it fits
            x = _ile_creuse(S, x)
            poche_faite = True
        else:
            w = rng.randint(10, 13) if reste >= 24 and rng.random() < 0.3 else rng.randint(4, 7)  # now and then a plateau
            if reste - w < 7:  # the last one: up to the floor beyond
                w = reste
            nh = max(3, min(6, h + rng.choice((-1, 0, 1, 1))))
            S.bloc(x, F - nh, x + w, F)
            S.appuis.append((x, x + w, F - nh))
            if w >= 4:
                S.iles.append((x, x + w, F - nh))
            x, h = x + w, nh
        if x >= b:
            break
        gap = min(rng.randint(3, 6), b - x - 3)
        S.lave(x, x + gap, F - 2)
        pits.append((x, x + gap))
        x += gap
    # Geysers: one pit in two, staggered; a jet never higher than a jump over the islands beside it.
    for k, (p0, p1) in enumerate(pits):
        if p1 - p0 >= 4 and rng.random() < 0.6:
            S.geyser((p0 + p1) / 2, rng.choice((4, 5)), rng.uniform(2.6, 4.2), rng.uniform(0, 3), jet=rng.uniform(1.0, 1.6))


def _ile_creuse(S, x, sens=1, mur=False):
    """An island holding a pocket, and the pocket another (SECRETS): one walks into its flank just over the lava, at the
    level of the pit before it (a secret wall from the floor up to its roof). `x`: that flank, the island going `sens`
    (1: to the right); 18 tiles wide, its top 8 tiles up; against a wall (`mur`), 16, the wall closing it. Returns its far
    edge."""
    F, L, G = S.R.F, S.L, S.G
    top, n = F - 8, 16 if mur else 18
    span = lambda u, v: (x + u, x + v) if sens > 0 else (x - v, x - u)  # [u, v) tiles from the flank, inward
    a, b = span(1, n)
    S.bloc(a, top, b, F - 6)  # its roof
    if not mur:
        a, b = span(16, 18)
        S.bloc(a, F - 6, b, F)  # its far end
    a, b = span(0, 1)
    L.fake_wall(a, top, b, F - 6, G.ROCK)  # its flank, by the pit: the way in, from its top down to the floor...
    a, b = span(0, 10)
    L.fake_wall(a, F - 6, b, F, G.ROCK)  # ... with the first pocket behind it, hidden until Nova is in it
    a, b = span(10, 16)
    L.fake_wall(a, F - 6, b, F, G.ROCK)  # the second, behind the first, hidden until she is in it
    a, b = span(0, n)
    S.R.take(a, top, b, F)
    S.appuis.append((a, b, top))
    S.iles.append((a + 1, b - 1, top))
    a, b = span(2, 9)
    S.eclats(a, b, F - 1.5, 5)
    S.L.light((a + b) / 2, F - 3, LAVE, 70, 0.2)
    a, b = span(11, 16)
    S.poches.append((a, b, F))
    return x + sens * n


def _file(s0, s1, pitch, w):
    """Evenly along [s0, s1): the left edges of pieces `w` wide, about `pitch` apart (the gaps never wider than pitch - w)."""
    n = max(1, round((s1 - s0) / pitch) - 1)
    step = (s1 - s0) / (n + 1)
    return [round(s0 + step * (k + 1) - w / 2) for k in range(n)]


def _vagues(S, a, b):
    """V: a pool of lava with waves from one bank to the other; grates over its crests, one in four crumbling."""
    R, rng, F = S.R, S.rng, S.R.F
    S.bloc(a, F - 5, a + 2, F)
    S.bloc(b - 2, F - 5, b, F)
    S.appuis += [(a, a + 2, F - 5), (b - 2, b, F - 5)]
    houle = (1.0, rng.choice((10, 12, 14)), rng.choice((0.4, 0.5, 0.6)), rng.choice(("right", "left", "standing")))
    S.lave(a + 2, b - 2, F - 3, houle)
    y = F - 8
    for k, x in enumerate(_file(a + 2, b - 2, 9, 4)):
        y = min(F - 8, max(F - 11, y + rng.choice((-2, -1, 0, 1, 2))))
        if k % 4 == 2:
            S.fragile(x, x + 4, y)
        else:
            S.grille(x, x + 4, y)


def _fragiles(S, a, b):
    """P: a calm pit of lava under a file of crumbling platforms, a solid grate one in four."""
    R, rng, F = S.R, S.rng, S.R.F
    S.bloc(a, F - 4, a + 1, F)
    S.bloc(b - 1, F - 4, b, F)
    S.appuis += [(a, a + 1, F - 4), (b - 1, b, F - 4)]
    S.lave(a + 1, b - 1, F - 2)
    for k, x in enumerate(_file(a + 1, b - 1, 6, 3)):
        y = F - rng.choice((5, 6, 7))
        if k % 4 == 3:
            S.grille(x, x + 3, y)
        else:
            S.fragile(x, x + 3, y, respawn=rng.choice((2.0, 2.5, 3.0)))
    if b - a > 24 and rng.random() < 0.7:  # a geyser at the middle of the pit, low: it chases the slow
        S.geyser((a + b) / 2, 4, rng.uniform(3.0, 4.0), rng.uniform(0, 3))


def _balanciers(S, a, b):
    """B: a pit of lava cut by pillars of slag; over each stretch, the swinging weight of the forge (a pendulum), its
    weight within a jump of the pillars at rest."""
    R, rng, F = S.R, S.rng, S.R.F
    S.bloc(a, F - 4, a + 1, F)
    S.bloc(b - 1, F - 4, b, F)
    S.appuis += [(a, a + 1, F - 4), (b - 1, b, F - 4)]
    k = max(1, -(-(b - a - 2 + 3) // 17))  # stretches of 14 tiles at most, a pillar of 3 between two
    large = (b - a - 2 - 3 * (k - 1)) / k
    murs, x = [(a, a + 1)], a + 1
    for i in range(k):
        x0, x1 = round(x), round(x + large)
        cx, longueur = (x0 + x1) / 2, 8
        pivot = F - 6 - longueur
        if i % 2:  # the chain to swing on (« Chaîne-balançoire »): Nova grips its rod (Up), its foot as low as the weight
            S.L.pendulum(cx, F - 16, length_tiles=10, width_tiles=1, amplitude=50, period=3.2, phase=round(rng.random(), 2),
                         world="forge")
        else:
            S.L.pendulum(cx, pivot, length_tiles=longueur, width_tiles=3, amplitude=rng.choice((30, 35, 40)),
                         period=rng.choice((2.6, 3.0, 3.4)), phase=round(rng.random(), 2), world="forge")
        R.take(cx - 7, F - 16, cx + 7, F - 3)
        x = x + large
        if i < k - 1:
            S.bloc(x1, F - 6, x1 + 3, F)
            S.appuis.append((x1, x1 + 3, F - 6))
            murs.append((x1, x1 + 3))
            x += 3
    murs.append((b - 1, b))
    for (p0, p1), (q0, q1) in zip(murs, murs[1:]):  # the pit, one pool between two solids
        if q0 > p1:
            S.lave(p1, q0, F - 2)


def _monture(S, a, b):
    """M: the great lake of lava, its waves high. The Scorielles float on it: tamed, one carries Nova from bank to bank,
    surfing the slopes, but a jet of the geysers between the grates burns it and throws her off. The grates over the
    crests are the way of those who walk (one in four crumbling)."""
    R, rng, F, G = S.R, S.rng, S.R.F, S.G
    S.bloc(a, F - 5, a + 2, F)
    S.bloc(b - 2, F - 5, b, F)
    S.appuis += [(a, a + 2, F - 5), (b - 2, b, F - 5)]
    houle = (1.5, rng.choice((14, 16, 18)), rng.choice((0.35, 0.4, 0.45)), rng.choice(("right", "left")))
    xs, y = _file(a + 2, b - 2, 9, 4), F - 9
    for k, x in enumerate(xs):
        y = min(F - 9, max(F - 12, y + rng.choice((-2, -1, 0, 1, 2))))
        if k % 4 == 2:
            S.fragile(x, x + 4, y)
        else:
            S.grille(x, x + 4, y)
    # in one gap of two: a jet from a pillar of slag standing out of the crests (a geyser never rises from a pool with
    # waves); the Scorielle leaps it between two jets. The lake: one pool between two pillars.
    murs = [(a, a + 2)]
    for k, (x, n) in enumerate(zip(xs, xs[1:])):
        if k % 2 == rng.randrange(2):
            gx = round((x + 4 + n) / 2)
            S.bloc(gx - 1, F - 5, gx + 1, F)
            S.geyser(gx, 3, rng.uniform(3.2, 4.4), rng.uniform(0, 3), jet=1.2, pied=F - 5)
            murs.append((gx - 1, gx + 1))
    murs.append((b - 2, b))
    for (p0, p1), (q0, q1) in zip(murs, murs[1:]):
        if q0 > p1:
            S.lave(p1, q0, F - 3, houle)
    for x in _file(a + 6, b - 6, 24, 1):  # the mounts, waiting on the waves
        G.foe(R, "scorielle", x + 0.5, F - 3, 4)


def _noyee(S, a, b, poche):
    """N: the drowned room. Stairs of slag on each side up to the brim of a basin ten tiles deep, cut by pillars of slag
    whose tops stand out of the lava; between two, a stretch Nova swims through with the lava suit (12 tiles at most:
    the reserve lasts 8 s, it fills again on a pillar), a crushing block beating down to its floor, shards on the floor.
    Too narrow, or with a pocket to hide: islands and geysers (the crossing G)."""
    R, rng, F = S.R, S.rng, S.R.F
    if poche or b - a < 30:
        return _iles(S, a, b, poche)
    for k, h in enumerate((4, 8, 12)):
        S.bloc(a + 3 * k, F - h, a + 3 * k + 3, F)
        S.bloc(b - 3 * k - 3, F - h, b - 3 * k, F)
        S.appuis += [(a + 3 * k, a + 3 * k + 3, F - h), (b - 3 * k - 3, b - 3 * k, F - h)]
    p0, p1, surface = a + 9, b - 9, F - 10
    k = max(1, -(-(p1 - p0 + 3) // 15))
    large, x = (p1 - p0 - 3 * (k - 1)) / k, p0
    for i in range(k):
        x0, x1 = round(x), round(x + large)
        S.lave(x0, x1, surface)
        cx = (x0 + x1) / 2
        S.ecraseur(cx - 1.5, surface + 1, 3, 2, dy=F - 2 - (surface + 1), mode=rng.choice(("slam", "slam", "watch")),
                   rest=round(rng.uniform(1.2, 2.0), 1), phase=round(rng.uniform(0, 2), 1))
        S.eclats(x0 + 0.5, cx - 2.5, F - 1, 2)
        S.eclats(cx + 2.5, x1 - 0.5, F - 1, 2)
        x += large
        if i < k - 1:
            S.bloc(x1, F - 12, x1 + 3, F)
            S.appuis.append((x1, x1 + 3, F - 12))
            x += 3


def _noyee_totale(S):
    """N, the whole room under the lava (the player's mock-up, 2.242): a maze of passages in the slag, all lava. What the
    room keeps free (a door and its stair, a hole, the balise) stays dry, walled in slag: a hole in the ceiling becomes a
    dry shaft with a shallow pool at its foot, joined to the passages; a place on the floor gets a lock beside it, two
    steps and a well diving into the passages. Every other cell of the maze has a dome of air with a ledge, where the
    suit fills again (and the top of each shaft of the floor); currents along the way (with Nova on the way across, against
    her in the blind alleys; none in a shaft of the floor, and none that would leave a pocket of air with no way back within
    the reserve: _sens_uniques), crushing
    blocks in the passages, shards in the blind alleys, a dome hidden behind the slag in one of them. Dark: Nova sees a
    few tiles around her. Drawn on a grid of tiles, drained (lava held on no side or from below becomes air,
    tests/test_liquid_containment.cpp), then checked: one body of lava reaching every lock, shaft and dome. Returns False
    (nothing drawn) when no draw of the maze passes."""
    R, G = S.R, S.G
    if getattr(R, "couture", None) is not None:
        return False
    zones = [(max(a, R.X0), max(b, R.Y0), min(c, R.x1), min(d, R.F)) for a, b, c, d in R.taken]
    zones = [z for z in zones if z[2] > z[0] and z[3] > z[1]]
    fondu = True
    while fondu:  # a door above the floor and its stair down the wall: one place
        fondu = False
        for p in zones:
            for q in zones:
                if p is not q and p[0] < q[2] and q[0] < p[2] and p[1] <= q[3] and q[1] <= p[3]:
                    zones.remove(p)
                    zones.remove(q)
                    zones.append((min(p[0], q[0]), min(p[1], q[1]), max(p[2], q[2]), max(p[3], q[3])))
                    fondu = True
                    break
            if fondu:
                break
    for essai in range(10):
        plan = _labyrinthe(S, zones, random.Random("forge noyee %s %d" % (R.id, essai)))
        if plan:
            _poser_noyee(S, *plan)
            return True
    return False


def _labyrinthe(S, zones, rng):
    R = S.R
    X0, x1, Y0, F = R.X0, R.x1, R.Y0, R.F
    w, h = x1 - X0, F - Y0
    g = [["r"] * w for _ in range(h)]

    def paint(a, b, c, d, v):
        for y in range(max(Y0, b), min(F, d)):
            for x in range(max(X0, a), min(x1, c)):
                g[y - Y0][x - X0] = v

    def at(x, y):
        return g[y - Y0][x - X0] if X0 <= x < x1 and Y0 <= y < F else "r"

    def tout(a, b, c, d, v):
        return all(at(x, y) == v for y in range(b, d) for x in range(a, c))

    # the dry places first: their walls, their air, the shaft's pool or the lock
    bouches, seches, murs, airs, fonds = [], [], [], [], []
    for a, b, c, d in zones:
        if d < F:
            continue
        if b <= Y0 + 1:  # a shaft, from the ceiling to the floor
            murs.append((a - 1, b, c + 1, F))
            airs.append((a, b, c, F))
            fonds.append((a - 2, F - 2, c + 2, F, "l"))
            bouches.append((a, F - 1))
            seches.append((a, b, c, F))
            continue
        cote = 1 if a <= X0 else -1 if c >= x1 else 0  # in the middle: a lock on each side, the floor's passage goes through
        top = min(b, F - 12)
        if cote == 0:
            murs.append((a - 8, top - 1, c + 8, F))
            airs.append((a - 7, top, c + 7, F))
            fonds += [(c, F - 3, c + 2, F, "r"), (c + 2, F - 6, c + 4, F, "r"), (c + 4, F - 6, c + 7, F, "l"), (c + 7, F - 5, c + 9, F, "l"),
                      (a - 2, F - 3, a, F, "r"), (a - 4, F - 6, a - 2, F, "r"), (a - 7, F - 6, a - 4, F, "l"), (a - 9, F - 5, a - 7, F, "l")]
            bouches += [(c + 5, F - 1), (a - 5, F - 1)]
            seches.append((a - 7, top, c + 7, F))
        elif cote > 0:
            murs.append((a - 1, top - 1, c + 8, F))
            airs.append((a, top, c + 7, F))
            fonds += [(c, F - 3, c + 2, F, "r"), (c + 2, F - 6, c + 4, F, "r"), (c + 4, F - 6, c + 7, F, "l"), (c + 7, F - 5, c + 9, F, "l")]
            bouches.append((c + 5, F - 1))
            seches.append((a, top, c + 7, F))
        else:
            murs.append((a - 8, top - 1, c + 1, F))
            airs.append((a - 7, top, c, F))
            fonds += [(a - 2, F - 3, a, F, "r"), (a - 4, F - 6, a - 2, F, "r"), (a - 7, F - 6, a - 4, F, "l"), (a - 9, F - 5, a - 7, F, "l")]
            bouches.append((a - 5, F - 1))
            seches.append((a - 7, top, c, F))
    sec = lambda a, b, c, d: any(a < m[2] and m[0] < c and b < m[3] and m[1] < d for m in murs)
    # the maze, on the cells clear of them
    cw, ch = 12, 10
    nx, ny = max(1, (w - 4) // cw), max(1, (h - 2) // ch)
    ox = X0 + (w - nx * cw) // 2
    cx = lambda i: ox + i * cw
    yb = lambda j: F - j * ch
    libres = {(i, j) for i in range(nx) for j in range(1, ny) if not sec(cx(i), yb(j) - 11, cx(i) + 12, yb(j) + 1)}
    liens, vu = set(), set()
    for c0 in sorted(libres, key=lambda c: (c[1], c[0])):
        if c0 in vu:
            continue
        vu.add(c0)
        pile = [c0]
        while pile:
            i, j = pile[-1]
            autour = [n for n in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)) if n in libres and n not in vu]
            if not autour:
                pile.pop()
                continue
            n = rng.choice(autour)
            liens.add(frozenset(((i, j), n)))
            vu.add(n)
            pile.append(n)
    for _ in range(nx // 3):
        i, j = rng.randrange(nx - 1), rng.randrange(1, ny)
        if (i, j) in libres and (i + 1, j) in libres:
            liens.add(frozenset(((i, j), (i + 1, j))))
    for i, j in libres:
        paint(cx(i) + 1, yb(j) - 5, cx(i) + 11, yb(j), "l")
    for lien in liens:
        (i, j), (k, m) = sorted(lien)
        if j == m:
            paint(cx(i) + 1, yb(j) - 5, cx(k) + 11, yb(j), "l")
        else:
            paint(cx(i) + 8, yb(m) - 5, cx(i) + 11, yb(j), "l")
    # the passage along the floor, cut by the dry places; each piece rises to the maze by a shaft
    for x in range(X0, x1):
        if not sec(x, F - 5, x + 1, F):
            paint(x, F - 5, x + 1, F, "l")
    x, morceaux = X0, []
    while x < x1:
        if at(x, F - 1) != "l":
            x += 1
            continue
        e = x
        while e < x1 and at(e, F - 1) == "l":
            e += 1
        morceaux.append((x, e))
        x = e
    hauts = set()  # the cells a shaft of the floor rises to
    for a, e in morceaux:
        puits = [(i, j) for i, j in libres if a <= cx(i) + 8 and cx(i) + 11 <= e and not sec(cx(i) + 7, yb(j) - 5, cx(i) + 12, F)]
        for i, j in sorted(puits, key=lambda c: (c[1], rng.random()))[:1 + (e - a > 50)]:
            paint(cx(i) + 8, yb(j) - 5, cx(i) + 11, F - 5, "l")
            liens.add(frozenset(((i, j), (i, 0))))
            hauts.add((i, j))
    for z in murs:
        paint(*z, "r")
    for z in airs:
        paint(*z, "a")
    for z in zones:  # what the room keeps free stays free, whatever a lock beside it draws
        if z[3] >= F:
            paint(*z, "a")
    for z in fonds:
        paint(*z)
    # the domes
    domes = []
    # the passage along the floor: about every 20 tiles a plug of slag under a bell of air: Nova rises, stands on it (the
    # suit fills again) and dives on the other side; the way across passes through the air (the reserve lasts 8 s)
    dernier = X0
    for x in range(X0, x1):
        if at(x, F - 1) != "l":
            dernier = x
            continue
        if x - dernier >= 18 and tout(x - 5, F - 10, x + 8, F - 5, "r") and tout(x - 4, F - 5, x + 7, F, "l"):
            paint(x - 4, F - 9, x + 7, F - 5, "a")
            paint(x, F - 6, x + 3, F, "r")
            bouches += [(x - 2, F - 5), (x + 5, F - 5)]
            dernier = x + 3
    for i, j in sorted(libres):
        # 1er janvier: the top of a shaft of the floor always breathes (forge_2, r-9_295: 20 tiles of lava from the
        # floor to a dome, beyond the suit's reserve)
        if ((i + j) % 2 and (i, j) not in hauts) or yb(j) - 10 < Y0:
            continue
        if tout(cx(i) - 1, yb(j) - 10, cx(i) + 8, yb(j) - 5, "r") and tout(cx(i) + 1, yb(j) - 5, cx(i) + 4, yb(j) - 4, "l"):
            paint(cx(i) + 1, yb(j) - 9, cx(i) + 6, yb(j) - 5, "a")
            paint(cx(i) + 3, yb(j) - 6, cx(i) + 6, yb(j) - 5, "r")
            domes.append((i, j))
            bouches.append((cx(i) + 2, yb(j) - 5))
    # every pool held (tests/test_liquid_containment.cpp): lava with air beside it or under it is a draw to throw away
    if any(at(x, y) == "l" and "a" in (at(x - 1, y), at(x + 1, y), at(x, y + 1)) for y in range(Y0, F) for x in range(X0, x1)):
        return None
    # one body of lava, reaching every dry place and every dome
    depart = next(((x, y) for x, y in bouches if at(x, y) == "l"), None)
    if depart is None or len(seches) < 1:
        return None
    corps, file = {depart}, [depart]  # through the lava and the air between (the bells over the plugs, the locks)
    for x, y in file:
        for u, v in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if at(u, v) in "la" and X0 <= u < x1 and Y0 <= v < F and (u, v) not in corps:
                corps.add((u, v))
                file.append((u, v))
    if any(b not in corps for b in bouches):
        return None
    if sum(1 for x, y in corps if at(x, y) == "l") != sum(r.count("l") for r in g):  # a pocket of lava left alone
        return None
    return g, liens, domes, seches, (nx, ny, cx, yb), rng


NAGE = {(1, 0): 105.0, (-1, 0): 105.0, (0, -1): 72.0, (0, 1): 70.0}  # Nova in the suit, px/s: run 150 × 0.7, swim 90 × 0.8, sinking
RESERVE = 7.0  # kLavaReserve (game/player/LavaSuit.h, 8 s) less a second for the way into and out of a dome


def _sens_uniques(g, X0, Y0, courants):
    """1er janvier: how many (pocket, pocket) pairs of air Nova can swim from one to the other but never back, within the
    suit's reserve, the currents counted (forge_2: a dome at the end of 24 tiles of current, 8.5 s against it)."""
    H, W = len(g), len(g[0])
    pousse = {}
    for a, b, c, d, sens, v in courants:
        dx, dy = {"right": (1, 0), "left": (-1, 0), "up": (0, -1), "down": (0, 1)}[sens]
        for y in range(b - Y0, d - Y0):
            for x in range(a - X0, c - X0):
                pousse[(x, y)] = (dx * v, dy * v)
    poche, k = {}, 0
    for y in range(H):
        for x in range(W):
            if g[y][x] != "a" or (x, y) in poche:
                continue
            poche[(x, y)], file = k, [(x, y)]
            for u, v in file:
                for p in ((u + 1, v), (u - 1, v), (u, v + 1), (u, v - 1)):
                    if 0 <= p[0] < W and 0 <= p[1] < H and g[p[1]][p[0]] == "a" and p not in poche:
                        poche[p] = k
                        file.append(p)
            k += 1
    bords = {}
    for (x, y), n in poche.items():
        for p in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if 0 <= p[0] < W and 0 <= p[1] < H and g[p[1]][p[0]] == "l":
                bords.setdefault(n, set()).add(p)
    atteint = {}
    for n, bord in bords.items():
        temps, tas = dict.fromkeys(bord, 0.0), [(0.0, p) for p in bord]
        while tas:
            t, (x, y) = heapq.heappop(tas)
            if t > temps[(x, y)]:
                continue
            c = pousse.get((x, y), (0, 0))
            for (dx, dy), base in NAGE.items():
                p = (x + dx, y + dy)
                vit = base + c[0] * dx + c[1] * dy
                if vit <= 5 or not (0 <= p[0] < W and 0 <= p[1] < H) or g[p[1]][p[0]] != "l":
                    continue
                tp = t + 16.0 / vit
                if tp <= RESERVE and tp < temps.get(p, 1e9):
                    temps[p] = tp
                    heapq.heappush(tas, (tp, p))
        atteint[n] = {m for m, b in bords.items() if m != n and not temps.keys().isdisjoint(b)}
    ferme = {}
    for n in bords:
        vu, file = {n}, [n]
        for m in file:
            for o in atteint[m] - vu:
                vu.add(o)
                file.append(o)
        ferme[n] = vu
    return sum(1 for n in bords for m in ferme[n] if n not in ferme[m])


def _poser_noyee(S, g, liens, domes, seches, grille, rng):
    R, L, G = S.R, S.L, S.G
    X0, x1, Y0, F = R.X0, R.x1, R.Y0, R.F
    nx, ny, cx, yb = grille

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
        L.solid(a, b, c, d, G.ROCK)
    S.laves = rects("l")  # what peupler_lave fills (the creatures that swim in the lava)
    for a, b, c, d in S.laves:
        L.liquid(a, c, b, d, "lava")
    R.take(X0, Y0, x1, F)
    voisins = {}
    for lien in liens:
        a, b = tuple(lien)
        voisins.setdefault(a, []).append(b)
        voisins.setdefault(b, []).append(a)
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
    courants = []  # laid once the reserve is checked (_sens_uniques)
    for k, lien in enumerate(sorted(liens, key=sorted)):
        (i, j), (m, n) = sorted(lien)
        if j == n:
            a, b = cx(i) + 6, cx(m) + 6  # from the middle of a cell to the middle of the next: no two overlap
            if not tout(a, yb(j) - 5, b, yb(j), "l") or (lien not in sur and rng.random() < 0.7) or (lien in sur and k % 2):
                continue
            if lien in sur:
                droite = rang[(i, j)] < rang[(m, n)]
            else:
                droite = len(voisins[(m, n)]) == 1
            courants.append((a, yb(j) - 5, b, yb(j), "right" if droite else "left", rng.choice((40, 50, 60))))
            if lien in sur and k % 3 == 0 and tout(cx(i) + 10, yb(j) - 5, cx(i) + 13, yb(j), "l"):
                S.ecraseur(cx(i) + 10, yb(j) - 5, 3, 2, dy=3, mode=rng.choice(("slam", "watch")),
                           rest=round(rng.uniform(1.2, 1.8), 1), phase=round(rng.uniform(0, 2), 1))
        elif lien in sur and j > 0 and tout(cx(i) + 8, yb(n) - 5, cx(i) + 11, yb(j) - 5, "l"):  # never in a shaft of the floor:
            # against her, its 40 px/s left Nova 30 px/s to swim back down, longer than the reserve
            courants.append((cx(i) + 8, yb(n) - 5, cx(i) + 11, yb(j) - 5, "up" if rang[(i, j)] < rang[(m, n)] else "down", 40))
    # 1er janvier: every pocket of air left both ways within the reserve; the current that frees the most goes first
    reste = _sens_uniques(g, X0, Y0, courants)
    while reste and courants:
        reste, k = min((_sens_uniques(g, X0, Y0, courants[:k] + courants[k + 1:]), k) for k in range(len(courants)))
        del courants[k]
    if reste:  # the way itself longer than the reserve, no current to blame (none met in the 2.248 world)
        print("forge noyée %s : %d poches d'air sans retour, même sans courant" % (R.id, reste))
    for a, b, c, d, sens, v in courants:
        L.current(a, b, c, d, sens, v)
    cachee = rng.choice([c for c in culs if c in domes] or [None])
    for i, j in culs:
        if (i, j) != cachee and tout(cx(i) + 2, yb(j) - 2, cx(i) + 10, yb(j), "l"):
            S.eclats(cx(i) + 2, cx(i) + 10, yb(j) - 1, 3)
    if cachee:
        i, j = cachee
        L.fake_wall(cx(i) + 1, yb(j) - 9, cx(i) + 6, yb(j) - 5, G.ROCK)
        if _plan(R, G)[1] in COEURS:
            L.heart(cx(i) + 4.5, yb(j) - 7.5)
        else:
            S.eclats(cx(i) + 3.5, cx(i) + 5.5, yb(j) - 7, 2)
    for a, b, c, d in seches:
        L.light((a + c) / 2, d - 4, LAVE, 90, 0.3)
    L.dark_zone(X0, Y0, x1, F, 0.9)
    S.noyee = True


# ------------------------------------------------------------------------------------------------------------ above
def _perchoirs(S, n):
    """Stairs of grates from what Nova stands on, 4 tiles a step, shards on the last one (the Triple saut or a pendulum
    reaches them sooner)."""
    R, rng = S.R, S.rng
    depart = [p for p in S.appuis if p[1] - p[0] >= 2]
    for x0, x1, y in rng.sample(depart, min(n, len(depart))):
        last = None
        for _ in range(rng.randint(2, 4)):
            w = rng.randint(3, 5)
            nx = min(R.x1 - w - 2, max(R.X0 + 2, x0 + rng.choice((-1, 1)) * rng.randint(2, 5)))
            ny = y - 4
            if ny < R.Y0 + 5 or not S.libre(nx - 1, ny - 3, nx + w + 1, ny + 1):
                break
            S.grille(nx, nx + w, ny, appui=False)
            last, x0, y = (nx, nx + w, ny), nx, ny
        if last:
            S.eclats(last[0], last[1], last[2] - 1.5, 3)


def _haut(S):
    """The upper cell of a room two cells tall: towers of grates zigzagging up from the islands, a step every 4 tiles
    (the double jump), shards at the top of each; the passages up there have their own stairs (reserve_links)."""
    R, rng = S.R, S.rng
    pieds = sorted((p for p in S.appuis if p[1] - p[0] >= 3), key=lambda p: p[0])
    n = min(len(pieds), 1 + R.cases[0])
    for k in range(n):
        x0, x1, y = pieds[(2 * k + 1) * len(pieds) // (2 * n)]
        cx, side, last = (x0 + x1) / 2, rng.choice((-1, 1)), None
        y -= 4
        while y > R.Y0 + 6:
            pas = rng.randint(4, 7)
            for dx in (side * pas, -side * pas, 0):
                w = rng.randint(3, 5)
                x = round(cx + dx - w / 2)
                if R.X0 + 2 <= x and x + w <= R.x1 - 2 and S.libre(x - 1, y - 3, x + w + 1, y + 1):
                    if last and rng.random() < 0.25:  # now and then a step that gives way
                        S.fragile(x, x + w, y)
                    else:
                        S.grille(x, x + w, y, appui=False)
                    cx, side, last = x + w / 2, -side, (x, x + w, y)
                    break
            else:
                break
            y -= 4
        if last and last[2] < R.F - 20:
            S.eclats(last[0], last[1], last[2] - 1.5, 3)


# ------------------------------------------------------------------------------------------------------ the beasts' arenas
# Les quatre champions et les cinq seigneurs des lieux de la Forge (tools/contentgen/outremonde_forge_boss.py) : chacun dans
# une salle d'une case de la région, l'arène du champion des Racines (outremonde_salles.arene_de_bete : toute la salle, sa
# carapace, trois leviers à minuterie, l'alcôve et sa récompense), bâtie ici avec la roche et les grilles de la Forge. Son sol
# est de scorie : aucune fosse de lave où la bête marche (la lave la prendrait). Salle -> (type, variante) : les tables
# CHAMPION, CHAMPIONS et SEIGNEURS de outremonde_salles.py, entrée « forge ».
ARENES = {  # room id -> ("champion"|"seigneur", variante): nine rooms of the suite from row 290 to 342, each with 56 tiles
    # of floor free from wall to wall (an arena of 32 and its branches), no hole, and nothing delivered in it (the rooms of
    # outremonde_*_livres.txt keep their secrets and mechanisms where they are)
    "r8_290": ("champion", 1), "r0_298": ("seigneur", 1), "r3_307": ("champion", 2), "r0_312": ("seigneur", 2),
    "r2_317": ("champion", 3), "r9_321": ("seigneur", 3), "r-5_324": ("champion", 4), "r3_336": ("seigneur", 4),
    "r-8_342": ("seigneur", 5),
}


class _KForge:
    """Le contexte du catalogue (G.K) pour une arène de la Forge : sa roche et ses grilles, et une fiche sans les règles de
    tirage des Racines (la salle est choisie ici, pas tirée)."""

    def __init__(self, G):
        self._K, self.ROCK, self.BRANCH = G.K, G.ROCK, G.BRANCH

    def __getattr__(self, nom):
        return getattr(self._K, nom)

    def fiche(self, R, mecanique="", *, recompense, mortelle=False, ferme=False):
        R.noms = self._K.passages(R)


def arene(R, G):
    """L'arène de la bête de la salle R (ARENES)."""
    import outremonde_salles as OS
    genre, v = ARENES[R.id]
    K = _KForge(G)
    if genre == "champion":
        nom, large, haut, gain, vol, haute = (OS.CHAMPION[ID], 26, 15, "cle", False, False) if v == 1 else OS.CHAMPIONS[ID][v]
        basses = v == 1 or not vol
    else:
        nom, large, haut, gain, vol = OS.SEIGNEURS[ID][v]
        basses, haute = not vol, vol
    avant = len(G.L.data["objects"])
    OS.arene_de_bete(K, R, nom, large, haut, [gain], gain, vol=vol, basses=basses, haute=haute)
    for o in G.L.data["objects"][avant:]:
        if o["type"] == "combat_zone":
            o["props"]["music"] = "music/pyralis_boss.ogg"  # la musique des boss de la Forge (l'antre du Fondeur)
    for i in range(1 + R.cases[0] * 3):
        G.L.light(R.X0 + 5 + i * 10, R.Y0 + 5 + (i % 3) * 7, LAVE, 110, 0.22)
    G.L.emitter(R.X0, R.Y0, R.x1, R.F, BRAISE, 1.4)
    R.forge = None  # peupler : la bête seule


# ------------------------------------------------------------------------------------------------------------- build
def batir(R, G):
    if R.id in ARENES:
        return arene(R, G)
    S = _Salle(R, G)
    S.poches = []
    lettre, cle = _plan(R, G)
    poche = cle in SECRETS
    S.noyee = False
    if lettre == "N" and not poche and _noyee_totale(S):
        R.forge = S
        return
    for a, b in _mers(R, _sols(R)):
        if b - a < 8:  # a few tiles of bare floor between two passages
            continue
        # A sea against a wall without a passage: a landing of slag there, the shards the crossing leads to.
        if poche and not S.poches and b - a >= 26 and (b == R.x1 or a == R.X0):  # the pocket in the landing
            if b == R.x1:
                b = _ile_creuse(S, b - 16, mur=True) - 16
                S.eclats(b + 3, b + 14, R.F - 9.5, 4)  # what the crossing leads to, seen; the rest is inside
            else:
                a = _ile_creuse(S, a + 16, -1, mur=True) + 16
                S.eclats(a - 14, a - 3, R.F - 9.5, 4)
            poche = False
        if b == R.x1 and b - a >= 20:
            S.bloc(b - 7, R.F - 5, b, R.F)
            S.appuis.append((b - 7, b, R.F - 5))
            S.eclats(b - 6, b - 1, R.F - 6.5, 4)
            b -= 7
        if a == R.X0 and b - a >= 20:
            S.bloc(a, R.F - 5, a + 7, R.F)
            S.appuis.append((a, a + 7, R.F - 5))
            S.eclats(a + 1, a + 6, R.F - 6.5, 4)
            a += 7
        if lettre == "V":
            _vagues(S, a, b)
        elif lettre == "P":
            _fragiles(S, a, b)
        elif lettre == "B":
            _balanciers(S, a, b)
        elif lettre == "M":
            _monture(S, a, b)
        elif lettre == "N":
            _noyee(S, a, b, poche)
            poche = poche and not S.poches
        else:
            _iles(S, a, b, poche)
            poche = poche and not S.poches
    for x0, x1, F in S.poches:  # the pocket inside the pocket
        if cle in COEURS:
            G.L.heart((x0 + x1) / 2, F - 1.5)
        else:
            S.eclats(x0 + 0.5, x1 - 0.5, F - 1.5, 4)
    for ou, objet in ((ENTREE, "combinaison"), (LANTERNE, "lanterne_braise")):  # on the top Nova stands on nearest the middle
        if cle == ou:
            x0, x1, y = min((p for p in S.appuis if p[1] - p[0] >= 3), key=lambda p: abs((p[0] + p[1]) / 2 - (R.X0 + R.x1) / 2))
            # lying there, never in a chest: a chest wants its key, and the drowned rooms want the suit
            G.L.obj("om_objet", [(x0 + x1) / 2 * G.T - 8, y * G.T - 28, 16, 16], props={"objet": objet, "n": 1})
            S.appuis.remove((x0, x1, y))  # no perch, no creature over it
    if R.cases[1] > 1:
        _haut(S)
    _perchoirs(S, 2 + (R.cases[0] * R.cases[1] > 1))
    R.forge = S  # what peupler places its creatures on
    G.L.emitter(R.X0, R.Y0, R.x1, R.F, BRAISE, 1.2)
    for x0, x1, y in S.rng.sample(S.fosses, min(3, len(S.fosses))):
        G.L.light((x0 + x1) / 2, y - 1, LAVE, 120, 0.25)


# ------------------------------------------------------------------------------------------------------- creatures
SOL = ("lingotin", "lingotin", "tenaillon", "tenaillon", "gueusard")  # the small ones of the ground


def peupler(R, G, m):
    """3 to 10 creatures by the size of the room: two in three on the ground (the islands, the grates of the crossing), the
    rest flying over the lava. The Creusard and the Lingotière want room around them, the Roulebande a plateau far from
    the pits (docs/OUTREMONDE.md « La Forge noyée ») ; one Croquepalan at most (it steals a power)."""
    S = getattr(R, "forge", None)
    if S is None:
        return 0
    if S.noyee:  # the drowned room: only what swims in the lava (the second wave)
        return _peupler_noyee(R, G, S)
    L = G.L
    rng = random.Random("forge peuple " + R.id)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 10)
    pris = []  # (x, y): one creature a spot

    def loin(x, y):
        return all(abs(x - a) >= 5 or abs(y - b) >= 3 for a, b in pris)

    def pose(kind, x, y, patrol):
        L.enemy(kind, x, y, patrol_tiles=patrol, face_left=rng.random() < 0.5)
        pris.append((x, y))

    dedans = lambda p: R.X0 + 6 <= p[0] and p[1] <= R.x1 - 6
    larges = [i for i in S.iles if dedans(i) and i[1] - i[0] >= 10 and S.libre(i[0], i[2] - 7, i[1], i[2])]
    petits = [p for p in S.iles + S.grilles if dedans(p) and p[1] - p[0] >= 3 and p not in larges]
    sol, poses = max(1, veut * 2 // 3), 0
    gros = ["lingotiere", "creusard", "roulebande"]
    rng.shuffle(gros)
    for x0, x1, y in rng.sample(larges, len(larges)):
        if poses >= sol or not gros:
            break
        x, kind = (x0 + x1) / 2, gros.pop()
        if kind == "roulebande" and x1 - x0 < 12:
            kind = "lingotin"
        if loin(x, y):
            pose(kind, x, y, 0 if kind in ("lingotiere", "creusard") else 2)
            poses += 1
    for x0, x1, y in rng.sample(petits, len(petits)):
        if poses >= sol:
            break
        x = (x0 + x1) / 2
        if loin(x, y):
            pose(rng.choice(SOL), x, y, max(0, (x1 - x0 - 2) // 2))
            poses += 1
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.F - 22, R.F - 7, 3)
           if S.libre(x - 1, y - 2, x + 2, y + 1)]
    croque = False
    for x, y in rng.sample(air, len(air)):
        if poses >= veut:
            break
        if loin(x, y):
            kind = "croquepalan" if not croque and rng.random() < 0.35 else "coulaile"
            croque = croque or kind == "croquepalan"
            pose(kind, x, y, 3)
            poses += 1
    return poses + _seconde_vague(R, G, S, pris, larges, petits, air)


# The second wave (tools/contentgen/outremonde_forge_creatures.py): eleven creatures more, and the big ones of the first
# wave more often. Drawn after the first with their own draw: no creature placed before moves.
VAGUE_SOL = ("fondelle", "fondelle", "machelot", "machelot", "enclumot", "rivelame", "rivelame", "coquefer", "tuyaulin")
VAGUE_AIR = ("cendreuse", "crochetier", "braisillon")
VAGUE_LAVE = ("bullefonte", "nagefonte", "nagefonte", "braisillon")
GROS = ("lingotiere", "creusard", "roulebande")


def _seconde_vague(R, G, S, pris, larges, petits, air):
    """One creature more on the ground (two in a room of several cells), a big one of the first wave on a free island one
    time in two or so; one more in the air; one in a pool of lava deep enough to swim in."""
    L = G.L
    rng = random.Random("forge peuple 2 " + R.id)
    n = 0

    def loin(x, y):
        return all(abs(x - a) >= 5 or abs(y - b) >= 3 for a, b in pris)

    def pose(kind, x, y, patrol):
        nonlocal n
        L.enemy(kind, x, y, patrol_tiles=patrol, face_left=rng.random() < 0.5)
        pris.append((x, y))
        n += 1

    plusieurs = R.cases[0] * R.cases[1] > 1
    for _ in range(1 + plusieurs):
        # a big one of the first wave: an island of 6 tiles with 6 of room above it is enough for the Lingotière and the
        # Creusard (1.5 tiles wide), 9 for the Roulebande
        libres = [i for i in larges + petits if i[1] - i[0] >= 6 and loin((i[0] + i[1]) / 2, i[2]) and S.libre(i[0], i[2] - 6, i[1], i[2])]
        if libres and rng.random() < 0.45:
            x0, x1, y = rng.choice(libres)
            # the Roulebande, the rarest (17 in the first wave), on any island of 9 tiles, one time in two
            kind = rng.choice(GROS + ("roulebande",) if x1 - x0 >= 9 else GROS[:2])
            pose(kind, (x0 + x1) / 2, y, 0 if kind != "roulebande" else 2)
            continue
        spots = [p for p in petits + larges if loin((p[0] + p[1]) / 2, p[2])]
        if spots:
            x0, x1, y = rng.choice(spots)
            kind = rng.choice(VAGUE_SOL)
            pose(kind, (x0 + x1) / 2, y, 0 if kind == "tuyaulin" else max(0, (x1 - x0 - 2) // 2))
    # the Roulebande, the rarest of the first wave (17 in 806 rooms): an island of 6 tiles is enough for it (40 px, two tiles
    # of patrol), one room in two
    plateaux = [i for i in larges + petits if i[1] - i[0] >= 6 and loin((i[0] + i[1]) / 2, i[2]) and S.libre(i[0], i[2] - 3, i[1], i[2])]
    if plateaux and rng.random() < 0.5:
        x0, x1, y = rng.choice(plateaux)
        pose("roulebande", (x0 + x1) / 2, y, 2)
    libres = [q for q in air if loin(*q)]
    if libres:
        pose(rng.choice(VAGUE_AIR), *rng.choice(libres), 3)
    bains = [(x0, x1, y) for x0, x1, y in S.fosses if x1 - x0 >= 4 and R.F - y >= 3 and loin((x0 + x1) / 2, y + 2)]
    if bains:
        x0, x1, y = rng.choice(bains)
        pose(rng.choice(VAGUE_LAVE[:3]), (x0 + x1) / 2, y + 2, max(0, (x1 - x0 - 3) // 2))
    return n


def _peupler_noyee(R, G, S):
    """The drowned room: 2 to 4 creatures that swim (the Bullefonte, the Nagefonte, the Braisillon), in the widest
    passages of lava, far from one another; none in a dome of air (where the suit fills again)."""
    rng = random.Random("forge peuple noyee " + R.id)
    veut = min(4, 2 + (R.cases[0] * R.cases[1] > 1) + (rng.random() < 0.5))
    pris, n = [], 0
    bains = [(a, b, c, d) for a, b, c, d in getattr(S, "laves", []) if c - a >= 4 and d - b >= 3]
    for a, b, c, d in rng.sample(bains, len(bains)):
        if n >= veut:
            break
        x, y = (a + c) / 2, d - 0.5
        if all(abs(x - u) >= 8 or abs(y - v) >= 5 for u, v in pris):
            G.L.enemy(rng.choice(VAGUE_LAVE), x, y, patrol_tiles=max(0, (c - a - 3) // 2), face_left=rng.random() < 0.5)
            pris.append((x, y))
            n += 1
    return n


# ------------------------------------------------------------------------------------------------------------ the den
def antre(R, G):
    """Le Fondeur in the whole room: a floor of slag over the drowned forge (no pool where he walks: lava would take him
    too), perches of grates 4 and 8 tiles up (144 px at most), lava falling behind them in the walls. Nova has no Géante
    yet: it is his to give (the room's « forme », outremonde_formes.GARDIENS)."""
    L, T = G.L, G.T
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    step = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - step * 18
    boss = L.enemy("fondeur", hx, R.F, patrol_tiles=10, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 6, R.F - 10, hx + 6, R.F)
    a, b = (R.X0 + 14, R.x1 - 6) if entry_w else (R.X0 + 6, R.x1 - 14)
    for k, y in enumerate((R.F - 4, R.F - 8)):
        for x in range(a + (k % 2) * 7, b - 5, 14):
            if R.free(x - 1, y - 3, x + 6, y + 1):
                L.oneway(x, x + 5, y, G.BRANCH)
                R.take(x - 1, y - 3, x + 6, y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/pyralis_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + step * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # his to give, by the door: taken on the way out
    L.orb("health_orb", near + step * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "hint", "params": {
        "text": "Le Fondeur pose son joug. Le cœur de cristal qu'il gardait est à toi.", "duration": 4.0}}])
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, LAVE, 120, 0.25)
    L.emitter(R.X0, R.Y0, R.x1, R.F, BRAISE, 2.0)


if __name__ == "__main__":  # python3 tools/levelgen/outremonde_forge.py: _sens_uniques on 30 tiles of lava between two airs
    couloir = [list("a" + "l" * 30 + "a")]
    assert _sens_uniques(couloir, 0, 0, []) == 0  # 4.4 s each way
    assert _sens_uniques(couloir, 0, 0, [(1, 0, 31, 1, "left", 60)]) == 1  # 10.3 s against it: no way back
    print("ok")
