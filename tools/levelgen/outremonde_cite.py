"""La Cité des engrenages (rangées CITE et plus ; antre « horlogerie », L'Horloge sans aiguilles, qui donne le Ressort).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

Une salle de la Cité : une rue pavée d'une ville d'horlogerie désertée. Là où Nova pose les pieds en entrant (le seuil d'une
porte, le pied de l'escalier d'un trou, la balise), le sol de la salle ; entre ces sols, des trottoirs de pavés coupés de
fosses (des pointes au fond, 3 tuiles : on en ressort d'un saut), et la « traversée » que donne le plan de la salle (PLAN,
une lettre par case, comme GRILLE) :
  T  au pas de la mesure : une fosse sous des plateformes au rythme, deux voix qui se répondent (question et réponse) ;
  E  les engrenages : une fosse sous des balanciers et des échappements (des marches qui montent par crans) ;
  C  le relais : un mur coupe la rue, sa porte s'ouvre au levier à chrono, de chaque côté ; trois tronçons quand la rue
     est longue (le relais à trois tronçons) ;
  K  le circuit : une cache fermée dans un trottoir, que rouvre un levier en haut d'une tour de passerelles ;
  R  la rue : des trottoirs en marches, des passerelles au-dessus, des réverbères.
Aucun liquide : la Cité est sèche. Une salle sur trois cache une poche derrière un faux mur (SECRETS), au pied d'un
trottoir haut. Ses propres tirages (random.Random(« cite » + salle)) : rien d'autre du monde ne bouge.

Les créatures (docs/OUTREMONDE.md « La Cité des engrenages » ; leurs fiches dans
tools/assetgen/characters/atelier_outremonde/cite/fiches) : chacune où sa fiche la veut — l'Octrave à 8 tuiles au moins
de tout mur, la Pavane et la Sarabande sur un long sol plat, jamais la Tocsine sans bêtes de sol près d'elle ni avec une
Sarabande, le Quadrille au milieu d'un passage plat, loin des entrées.
"""
import copy
import os
import random

import outremonde_formes

ID = "cite"
OUVERTE = False  # True at the release that opens the region (outremonde.py --ouvrir cite to try it before)
GRANDE = 760  # 800 salles par région: the band under its grid (outremonde.py, GRANDES), built as soon as the region is drawn
# Its rows of the grid, from its first row (outremonde.py: CITE), 23 columns, the letters of GRID. 39 rooms, the den of
# L'Horloge sans aiguilles (H) at the end, by a door on its side.
GRILLE = [
    ".....RaaRbbRccRddR.....",
    "......eeRff..ggRhh.....",
    "......iiR.jjRkk.R......",
    ".....llR..mmRnn.R......",
    ".....ppR..qq.rrRss.....",
    "......tt.uuR.vvRHH.....",
]
# The crossing of each room, read at its first cell (the smallest column, then row): see the top of the file.
PLAN = [
    ".....TEECKKRTTCKKE.....",
    "......TTRCC..EEKTT.....",
    "......EER.CCKTT.T......",
    ".....EEC..KKRTT.C......",
    ".....KKE..TT.RRCEE.....",
    "......KK.TTE.RRCHH.....",
]
SECRETS = {(6, 0), (13, 1), (6, 2), (13, 3), (10, 4), (9, 5)}  # the rooms (first cell, row from CITE) whose pavement hides a pocket
COEURS = {(13, 3), (9, 5)}  # ... and whose pocket keeps a crystal heart (the others: shards)

REVERBERE = "#e8b878"  # the warm halo of the street lamps
AMETHYSTE = "#ea5cff"  # what beats here: the hearts of the creatures, the shards
SUIE = "ash_fall"  # the soot of the city, falling

outremonde_formes.GARDIENS.setdefault("horlogerie", "ressort")  # L'Horloge sans aiguilles gives the Ressort (the den's « forme »)

FOSSE = 3     # the depth of a pit under the pavement (tiles): one jump out of it
TROTTOIR = 3  # the height of a pavement over the floor of the room


# ------------------------------------------------------------------------------------------------------------ tools
class _Salle:
    """What a room of the Cité is drawn with: the generator, the room, its own draws, and what Nova may stand on."""

    def __init__(self, R, G):
        self.R, self.G, self.L, self.T = R, G, G.L, G.T
        self.debut = len(G.L.data["objects"])  # its objects: from there on
        self.rng = random.Random("cite " + R.id)
        self.appuis = []   # (x0, x1, y): the tops Nova stands on: perches, keys, chests and creatures start there
        self.plats = []    # (x0, x1, y): the flat pavements, wide enough for a creature of the ground
        self.fosses = []   # (x0, x1): the pits
        self.passerelles = []  # (x0, x1, y): the catwalks of the crossing
        self.poches = []
        self.eclats_poses = []  # (x0, x1, y): where shards hang (a chest, a key or a tablet never goes there)

    def bloc(self, x0, y0, x1, y1):
        self.L.solid(x0, y0, x1, y1, self.G.ROCK)
        self.R.take(x0, y0, x1, y1)

    def trottoir(self, x0, x1, h=TROTTOIR):
        """A pavement from the floor up, h tiles high: a top to stand on."""
        F = self.R.F
        self.bloc(x0, F - h, x1, F)
        self.appuis.append((x0, x1, F - h))
        if x1 - x0 >= 5:
            self.plats.append((x0, x1, F - h))

    def passerelle(self, x0, x1, y, appui=True):
        self.L.oneway(x0, x1, y, self.G.BRANCH)
        self.R.take(x0 - 1, y - 3, x1 + 1, y + 1)
        if appui:
            self.appuis.append((x0, x1, y))
            self.passerelles.append((x0, x1, y))

    def fosse(self, x0, x1):
        """A pit between two pavements: its floor is the room's, spikes on it (one jump out of them)."""
        self.L.spikes(x0, x1, self.R.F)
        self.R.take(x0, self.R.F - FOSSE, x1, self.R.F)
        self.fosses.append((x0, x1))

    def eclats(self, x0, x1, y, n):
        self.G.shards_over(x0, x1, y, n)
        self.eclats_poses.append((x0, x1, y))

    def nu(self, p):
        """A top with no shard over it."""
        return not any(a <= p[1] + 1 and p[0] - 1 <= b and p[2] - 6 <= y <= p[2] for a, b, y in self.eclats_poses)

    def libre(self, x0, y0, x1, y1):
        return self.R.free(x0, y0, x1, y1)

    def reverbere(self, x, y):
        self.L.light(x, y, REVERBERE, 110, 0.12)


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


def _rues(R, sols):
    """What lies between them: the streets to build, [a, b)."""
    bords = [R.X0] + [v for ab in sols for v in ab] + [R.x1]
    return [(a, b) for a, b in zip(bords[::2], bords[1::2]) if b > a]


def _plan(R, G):
    cx, cy = G.cells_of[R.id][0]
    return PLAN[cy - G.CITE][cx], (cx, cy - G.CITE)


def _file(s0, s1, pitch, w):
    """Evenly along [s0, s1): the left edges of pieces `w` wide, about `pitch` apart (the gaps never wider than pitch - w)."""
    n = max(1, round((s1 - s0) / pitch) - 1)
    step = (s1 - s0) / (n + 1)
    return [round(s0 + step * (k + 1) - w / 2) for k in range(n)]


def _bords(S, a, b):
    """A pavement at each end of a stretch (the way up to the crossing from the floor kept free), [a, b) then shrinks."""
    S.trottoir(a, a + 3)
    S.trottoir(b - 3, b)
    return a + 3, b - 3


# ------------------------------------------------------------------------------------------------------- the crossings
def _rythme(S, a, b):
    """T: a pit under platforms that beat (question and answer): two voices, one on while the other comes, half a period
    apart; a pavement every 18 tiles at most, to wait for the measure on."""
    rng, F = S.rng, S.R.F
    a, b = _bords(S, a, b)
    periode = rng.choice((2.4, 2.8, 3.2))
    on = round(periode * 0.65, 2)  # the two voices overlap: on the one, then the other comes before the first goes
    k = max(1, -(-(b - a + 3) // 21))  # stretches of 18 tiles at most, a pavement of 3 between two
    large = (b - a - 3 * (k - 1)) / k
    x = a
    for i in range(k):
        x0, x1 = round(x), round(x + large)
        S.fosse(x0, x1)
        for j, px in enumerate(_file(x0, x1, 5, 3)):
            y = F - 5 - (j % 2)
            S.L.beat_platform(px, y, 3, period=periode, on=on, offset=round((j % 2) * periode / 2, 2), warn=0.6)
            S.R.take(px - 1, y - 3, px + 4, y + 1)
        x += large
        if i < k - 1:
            S.trottoir(x1, x1 + 3, 4)
            S.eclats(x1, x1 + 3, F - 5.5, 2)
            x += 3


def _engrenages(S, a, b):
    """E: a pit cut by pillars; over each stretch a pendulum of the city (its weight within a jump of the pillars), and on a
    pillar, now and then, a stair of escapements climbing notch by notch to a perch of shards."""
    rng, F, L = S.rng, S.R.F, S.L
    a, b = _bords(S, a, b)
    k = max(1, -(-(b - a + 3) // 17))  # stretches of 14 tiles at most, a pillar of 3 between two
    large = (b - a - 3 * (k - 1)) / k
    x = a
    for i in range(k):
        x0, x1 = round(x), round(x + large)
        S.fosse(x0, x1)
        cx, longueur = (x0 + x1) / 2, 8
        pivot = F - 5 - longueur
        L.pendulum(cx, pivot, length_tiles=longueur, width_tiles=3, amplitude=rng.choice((30, 35, 40)),
                   period=rng.choice((2.4, 2.8, 3.2)), phase=round(rng.random(), 2), world="cadran")
        S.R.take(cx - 7, pivot - 1, cx + 7, F - 3)
        x += large
        if i < k - 1:
            S.trottoir(x1, x1 + 3, 5)
            x += 3
    # a stair of escapements up from a pavement of the ends, then shards over its top
    for x0, x1, y in rng.sample(S.appuis[:2], 1):
        sx = x0 if x0 > S.R.X0 + 8 else x1
        if S.libre(sx - 1, y - 12, sx + 3, y - 1) and y - 12 > S.R.Y0 + 4:
            L.escapement(sx, y - 3, 2, 1, (0, -1), steps=4, interval=0.8, back="pingpong", phase=0, world="cadran")
            S.R.take(sx - 1, y - 12, sx + 3, y - 1)
            S.eclats(sx, sx + 2, y - 9, 2)


def _relais(S, a, b):
    """C: the relay race. Vaults stand on the street (a pavement shut by a door on its side, a top to walk over), each
    opened for a while by a lever far off along the street: run before it shuts. The way through is never closed (the
    passages meet without opening anything). The countdown gives the run with a little time to spare
    (docs/OUTREMONDE_SALLES.md: distance / 9.4 x 1.45 + 1, then half as much again)."""
    R, rng, F, L = S.R, S.rng, S.R.F, S.L
    a, b = _bords(S, a, b)
    if b - a < 26:
        _rue(S, a, b)
        return
    caves = 2 if b - a >= 56 else 1
    largeur = (b - a) // caves
    for k in range(caves):
        x0, x1 = a + k * largeur, a + (k + 1) * largeur if k < caves - 1 else b
        gauche = rng.random() < 0.5  # the vault at one end of its stretch, its lever at the other
        cx = x0 + 2 if gauche else x1 - 11
        lx = x1 - 3 if gauche else x0 + 3
        if not S.libre(cx, F - 6, cx + 9, F):
            continue
        S.bloc(cx, F - 6, cx + 9, F - 5)  # the roof, a top to stand on
        porte_x = cx + 8 if gauche else cx  # the door faces the lever
        mur_x = cx if gauche else cx + 8
        S.bloc(mur_x, F - 5, mur_x + 1, F)
        porte = L.door(porte_x, F - 5, 5, open_=False)
        S.R.take(cx, F - 6, cx + 9, F)
        S.appuis.append((cx, cx + 9, F - 6))
        S.plats.append((cx, cx + 9, F - 6))
        S.eclats(cx + 2, cx + 7, F - 1.5, 4)
        L.light(cx + 4.5, F - 2, AMETHYSTE, 60, 0.2)
        duree = round(1.5 * ((abs(lx - porte_x) + 2) / 9.4 * 1.45 + 1), 1)
        L.timed_lever(lx, F, porte, duration=duree)
        R.take(lx - 1, F - 3, lx + 1, F)
        S.reverbere(lx, F - 9)


def _circuit(S, a, b):
    """K: a cache shut in a pavement (a door on its side), and the lever that opens it at the top of a tower of catwalks;
    streets and catwalks around, the way through never closed."""
    R, rng, F, L = S.R, S.rng, S.R.F, S.L
    a, b = _bords(S, a, b)
    if b - a < 20:
        _rue(S, a, b)
        return
    tour = b - a >= 32  # room for the tower beside the cache, else the lever on the cache's roof
    droite = rng.random() < 0.5
    cx = rng.randint(a + 3, b - 22) if tour and droite else rng.randint(a + 13, b - 12) if tour else rng.randint(a + 3, b - 13)
    S.bloc(cx, F - 6, cx + 10, F - 5)  # the roof of the cache, a top to stand on
    S.bloc(cx + 9, F - 5, cx + 10, F)  # its far wall
    porte = L.door(cx, F - 5, 5, open_=False)
    S.appuis.append((cx, cx + 10, F - 6))
    S.plats.append((cx, cx + 10, F - 6))
    S.R.take(cx, F - 6, cx + 10, F)
    S.eclats(cx + 2, cx + 8, F - 1.5, 4)
    S.L.light(cx + 5, F - 2, AMETHYSTE, 60, 0.2)
    # the tower: catwalks zigzagging up from the floor, 4 tiles a step, its lever at the top
    tx = b - 8 if droite else a + 2
    y, last = F - 4, None
    for k in range(4 if tour else 0):
        x = tx + (0 if k % 2 == 0 else 3)
        if not S.libre(x - 1, y - 3, x + 6, y + 1):
            break
        S.passerelle(x, x + 5, y, appui=k < 3)
        last = (x, x + 5, y)
        y -= 4
    if last:
        L.lever(last[0] + 2.5, last[2], porte, one_shot=True)
    else:
        L.lever(cx + 6, F - 6, porte, one_shot=True)  # no tower: the lever on the roof of the cache
    # between: the street
    reste = [(a, min(cx, tx) - 1), (max(cx + 10, tx + 9) + 1, b)] if last else [(a, cx - 1), (cx + 11, b)]
    for x0, x1 in reste:
        if x1 - x0 >= 6:
            _rue(S, x0, x1, bords=False)


def _rue(S, a, b, bords=True):
    """R: pavements in steps (1 to 4 tiles high), a catwalk over the gaps, a lamp now and then."""
    R, rng, F = S.R, S.rng, S.R.F
    x, h = a, 0
    while b - x >= 4:
        w = min(b - x, rng.randint(6, 12))
        if b - x - w < 4:
            w = b - x
        nh = max(1, min(4, h + rng.choice((-1, 0, 1, 1))))
        S.trottoir(x, x + w, nh)
        if rng.random() < 0.4:
            S.reverbere(x + w / 2, F - nh - 8)
        x, h = x + w, nh
    if b - a >= 16:
        for px in _file(a + 2, b - 2, 14, 4):
            y = F - 8 - rng.choice((0, 1, 2))
            if S.libre(px - 1, y - 3, px + 5, y + 1):
                S.passerelle(px, px + 4, y)
                S.eclats(px, px + 4, y - 1.5, 2)


def _poche(S, a, b, sens=1):
    """A pocket behind a secret wall, at the foot of a high pavement (SECRETS): one walks into its flank from the floor of
    the room. `a`: that flank, the pavement going `sens` (1: to the right); 14 tiles long, 6 high. Returns its far edge."""
    R, F, L, G = S.R, S.R.F, S.L, S.G
    span = lambda u, v: (a + u, a + v) if sens > 0 else (a - v, a - u)  # noqa: E731
    x0, x1 = span(0, 14)
    S.bloc(x0, F - 7, x1, F - 4)  # its roof, a pavement to stand on
    S.appuis.append((x0, x1, F - 7))
    S.plats.append((x0, x1, F - 7))
    e0, e1 = span(13, 14)
    S.bloc(e0, F - 4, e1, F)  # its far end
    f0, f1 = span(0, 13)
    L.fake_wall(f0, F - 4, f1, F, G.ROCK)  # the pocket, hidden until Nova is in it
    R.take(x0, F - 7, x1, F)
    S.poches.append(span(2, 11))
    return a + sens * 14


# ------------------------------------------------------------------------------------------------------------ above
def _perchoirs(S, n):
    """Stairs of catwalks from what Nova stands on, 4 tiles a step, shards on the last one."""
    R, rng = S.R, S.rng
    depart = [p for p in S.appuis if p[1] - p[0] >= 3]
    for x0, x1, y in rng.sample(depart, min(n, len(depart))):
        last = None
        for _ in range(rng.randint(2, 4)):
            w = rng.randint(3, 5)
            nx = min(R.x1 - w - 2, max(R.X0 + 2, x0 + rng.choice((-1, 1)) * rng.randint(2, 5)))
            ny = y - 4
            if ny < R.Y0 + 5 or not S.libre(nx - 1, ny - 3, nx + w + 1, ny + 1):
                break
            S.passerelle(nx, nx + w, ny, appui=False)
            last, x0, y = (nx, nx + w, ny), nx, ny
        if last:
            S.eclats(last[0], last[1], last[2] - 1.5, 3)


def _haut(S):
    """The upper cell of a room two cells tall: towers of catwalks zigzagging up, a step every 4 tiles (the double jump),
    now and then a pair of beat platforms instead; shards at the top of each."""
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
                    S.passerelle(x, x + w, y, appui=False)
                    cx, side, last = x + w / 2, -side, (x, x + w, y)
                    break
            else:
                break
            y -= 4
        if last and last[2] < R.F - 20:
            S.eclats(last[0], last[1], last[2] - 1.5, 3)


# ------------------------------------------------------------------------------------------- keys, chests, the tablet
_ordre = {}


def _region(G):
    """The rooms of the Cité but its den, from its entrance (by depth), and the den's way: what the tablet and the keys
    are placed by."""
    if not _ordre:
        salles = sorted((r for r in G.rooms if G.region(r) == ID and r not in G.ARENES and r not in G.hidden),
                        key=lambda r: (G.depth.get(r, 0), r))
        chemin, r = [], G.parent.get("horlogerie")
        while r is not None and G.region(r) == ID:
            chemin.append(r)
            r = G.parent.get(r)
        chemin.reverse()
        _ordre["salles"], _ordre["chemin"] = salles, chemin
        _ordre["ids"], _ordre["rooms"] = set(salles), G.rooms
        # The Boomerang chargé: in the middle third of the way to the den (outremonde_tablettes.py, « milieu »).
        if chemin:
            _ordre["tablette"] = chemin[min(len(chemin) - 1, max(0, len(chemin) // 2))]
        # The iron keys and their chests: one room in four a key, the next one in four its chest, by depth, in its grid; its
        # band (800 salles par région, G.bande_neuve) a chest every 50 rooms at the end of a way, its key before it.
        roles = {}
        neuve = getattr(G, "bande_neuve", lambda r: False)
        autres = [r for r in salles if r != _ordre.get("tablette") and not neuve(r)]
        for i, r in enumerate(autres):
            roles[r] = ("cle", "coffre", None, None)[i % 4]
        if hasattr(G, "progression_bande"):
            bande = G.progression_bande(ID)
            for r in bande["coffres"]:
                roles[r] = "coffre"
            for r in bande["cles"]:
                roles[r] = "cle"
        _ordre["roles"] = roles
        _ordre["boss"] = _boss_candidates(G, salles, chemin, roles, _ordre.get("tablette"))
        _ordre["boutiques"] = _boutiques(G, salles, chemin, roles, _ordre.get("tablette"))
    return _ordre


# ---------------------------------------------------------------------------------------- its bosses, Lumen's shops
# The nine other bosses (tools/contentgen/outremonde_cite_boss.py), each in the arena of its room type (outremonde_salles
# champion and seigneur, their entry « cite »), spread along the region, its band included: the rooms are chosen from the
# tree (never from a place: the region moves when it opens).
BOSS = [("champion", 1), ("seigneur", 1), ("champion", 2), ("seigneur", 2), ("champion", 3), ("seigneur", 3),
        ("champion", 4), ("seigneur", 4), ("seigneur", 5)]
BOSS_ESSAIS = 60  # the rooms tried for each, in its stretch
BOUTIQUE = 100    # a shop of Lumen (om_marchand « epicerie ») for about that many rooms of the band, next to a balise
LUMEN = "Lumen vend aussi ici : mêmes articles qu'au Seuil, au même tarif. Les éclats sont la monnaie."

_ou = {}     # boss (type, variant) -> its room, in this pass of the world
_vus = set() # the rooms built in this pass
_genre = {}  # room -> "arene" or "boutique"


def _libres(G, salles, chemin, roles, tablette):
    """The rooms of one cell of the whole region (its band too) nothing else is kept in, by depth."""
    pris = set(chemin) | {r for r, v in roles.items() if v} | {tablette}
    return [r for r in salles if G.rooms[r].cases == (1, 1) and r not in pris and r not in G.balises
            and not getattr(G.rooms[r], "couture", None)]


def _boss_candidates(G, salles, chemin, roles, tablette):
    """{(type, variant): [rooms]}: the free rooms of one cell cut in nine stretches from the entrance to the far end, each
    boss its stretch (from a third into it, then the next one), tried in the order the rooms are built: the first one its
    arena fits in takes it."""
    libres = _libres(G, salles, chemin, roles, tablette)
    out, n = {}, len(BOSS)
    for i, quoi in enumerate(BOSS):
        a, b = len(libres) * i // n, len(libres) * (i + 1) // n
        tranche = libres[a + (b - a) // 3:b] + libres[a:a + (b - a) // 3]
        tranche += libres[b:b + (b - a)] if i + 1 < n else libres[max(0, a - (b - a)):a]
        out[quoi] = sorted(tranche[:BOSS_ESSAIS], key=lambda r: (G.age.get(r, 0), G.depth.get(r, 0), r))
    return out


def _boutiques(G, salles, chemin, roles, tablette):
    """The rooms that may hold a shop of Lumen: in the band, one cell, next to a balise, one list for each hundred rooms of
    the band, by depth (the first that has room takes it)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    bande = [r for r in _libres(G, salles, chemin, roles, tablette) if neuve(r)
             and any(n in G.balises for n in G.way.get(r, ()))]
    n = max(1, sum(1 for r in salles if neuve(r)) // BOUTIQUE) if bande else 0
    return [bande[len(bande) * i // n:len(bande) * (i + 1) // n] for i in range(n)]


def _arene(R, G, quoi):
    """The arena of a boss (outremonde_salles.champion or seigneur, variant v, their entry « cite »), laid as the catalogue
    lays it, in the region's stone; False, all as before, if it does not fit. Built, it is judged as K.verifier will judge it
    once the world is made: a fault, and it is undone here, the boss going on to its next room."""
    import outremonde_salles as S
    L, K = G.L, G.K
    kind, v = quoi
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    outils = K.ROCK, K.BRANCH, getattr(K, "essai", None)
    K.ROCK, K.BRANCH, K.essai = G.ROCK, G.BRANCH, quoi
    K.interdit = lambda R_, f: None  # (the instance's, over the method: for this room only)
    random.seed("outremonde cite boss %s %s %d" % (R.id, kind, v))
    try:
        S.TYPES[kind].batir(K, R, v)
        del K.interdit
        faute = K.interdit(R, R.fiche) if getattr(R, "fiche", None) else None
        if faute:
            raise S.Impossible(faute)
    except S.Impossible as e:
        if os.environ.get("OM_CITE_BOSS"):  # (what keeps a boss out of a room, when asked)
            print("cite : %s %d refusé dans %s : %s" % (kind, v, R.id, e))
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
            o["props"]["music"] = "music/pyralis_boss.ogg"  # L'Horloge sans aiguilles's: the music of the Cité's bosses
    for k in range(2):
        L.light(R.X0 + 8 + k * (R.x1 - R.X0 - 16), R.Y0 + 6, REVERBERE, 120, 0.1)
    L.emitter(R.X0, R.Y0, R.x1, R.F, SUIE, 0.6)
    return True


def _boutique(S):
    """A shop of Lumen (om_marchand « epicerie », as the etal of the catalogue): 14 tiles of floor, street lamps, its sign.
    False if the floor has no room."""
    R, L, F, T = S.R, S.L, S.R.F, S.T
    xs = [x for x in range(R.X0 + 3, R.x1 - 17) if R.free(x - 1, F - 7, x + 15, F)]
    if not xs:
        return False
    mid = (R.X0 + R.x1) / 2
    x = min(xs, key=lambda x: abs(x + 7 - mid))
    R.take(x, F - 7, x + 14, F)
    L.obj("om_marchand", [(x + 5) * T, F * T - 72, 96, 72], props={"boutique": "epicerie"})
    L.sign(x + 2, F, LUMEN)
    for dx in (1, 13):
        S.reverbere(x + dx, F - 5)
    return True


BUTINS = ([["eclat", 40], ["fiole", 2]], [["eclat", 60]], [["fiole", 1], ["eclat", 30]], [["eclat", 50], ["fiole", 1]])


def _tresors(S):
    """The tablet of the Cité, a key or its chest: on the top Nova stands on nearest the middle, nothing else over it."""
    R, G, L, T = S.R, S.G, S.L, S.T
    o = _region(G)
    hauts = [p for p in S.appuis if p[1] - p[0] >= 3 and S.nu(p)]
    if not hauts:
        return
    milieu = lambda p: abs((p[0] + p[1]) / 2 - (R.X0 + R.x1) / 2)  # noqa: E731
    if R.id == o.get("tablette"):
        x0, x1, y = min(hauts, key=milieu)
        L.power((x0 + x1) / 2, y - 1.5, "boomerang_charge",
                "Le Boomerang chargé : tiens la touche, puis lâche au temps juste. La lame chargée tourne sur la première cible.")
        S.appuis.remove((x0, x1, y))
        hauts.remove((x0, x1, y))
    role = o["roles"].get(R.id)
    if role:  # (800 salles par région: a top where nothing of the room stands already, a lever, a catwalk, a wall)
        def nu_dessus(p):
            m = (p[0] + p[1]) / 2 * T
            box = (m - 16, p[2] * T - 32, 32, 32)
            return not any(e["type"] not in ("light", "emitter", "camera_zone", "secret_area", "decor") and
                           box[0] < e["rect"][0] + e["rect"][2] and e["rect"][0] < box[0] + box[2] and
                           box[1] < e["rect"][1] + e["rect"][3] and e["rect"][1] < box[1] + box[3]
                           for e in L.data["objects"][S.debut:])
        hauts = [p for p in hauts if nu_dessus(p)]
    if role and hauts:
        x0, x1, y = S.rng.choice(hauts)
        if role == "coffre":
            L.obj("om_coffre", [(x0 + x1) / 2 * T - 16, y * T - 32, 32, 32],
                  props={"sorte": "fer", "butin": S.rng.choice(BUTINS)})
        else:
            L.obj("om_objet", [(x0 + x1) / 2 * T - 8, y * T - 28, 16, 16], props={"objet": "cleargent", "n": 1})
        S.appuis.remove((x0, x1, y))
        if (x0, x1, y) in S.plats:
            S.plats.remove((x0, x1, y))
        m = (x0 + x1) / 2  # its place kept: nothing laid after it (a catwalk of _perchoirs, a nook) stands on it
        R.take(int(m - 2), y - 3, int(m + 2) + 1, y)


# ---------------------------------------------------------------------------------------------- the gate of the city
HERSE = ("La Cité des engrenages : sa herse d'horloge bat trop vite pour toi. Ralentis le temps près d'elle (Ralenti "
         "temporel) : elle se lève le temps du ralenti.")


def _herse(S):
    """The entry of the Cité (the room below the couture, R.couture: the pipe Nova comes out of): the pipe's landing shut
    between two herses d'horloge (power_gate « time_slow »), from the floor to the ceiling, 2 tiles wide each, on each side
    of it. A herse rises only while time is slowed near it, and falls again once the slow is over: the Cité asks for the
    Ralenti temporel (outremonde_tablettes.py, « besoin »), found at the bottom of the Lacs du dessous. The ceiling of the
    entry is the cut between the files: no hole over the landing."""
    R, G, L = S.R, S.G, S.L
    hx = getattr(R, "couture", None)
    if hx is None:
        return
    W = G.HOLE_W
    x0, x1 = hx - 5, hx + W + 3  # the two herses, outside what the pipe's landing keeps free (trou: hx - 3 .. hx + W + 3)
    assert not any(x0 < h + W and h < x1 + 2 for h, way in R.holes if way == "n"), "%s : un trou au-dessus de la herse" % R.id
    for x in (x0, x1):
        L.gate(x, R.Y0, 2, R.F - R.Y0, "time_slow")
        R.take(x - 1, R.Y0, x + 3, R.F)
    L.sign(hx - 1.5, R.F, HERSE)  # inside, beside the pipe: read on arrival
    S.reverbere(hx + W / 2, R.Y0 + 6)


# ------------------------------------------------------------------------------------------------------------- build
def _nouvelle_passe(R, G):
    """A new pass of the world: a room built again, or the region drawn again elsewhere (it moves when it opens: its rooms
    then have other ids, none of them seen, and the last pass's plan names rooms that are no longer its own)."""
    if R.id in _vus:
        return True
    if not _ordre:
        return False
    return _ordre.get("rooms") is not G.rooms or (R.id not in _ordre["ids"] and R.id not in G.ARENES and R.id not in G.hidden)


def batir(R, G):
    if _nouvelle_passe(R, G):  # a new pass of the world: its bosses (and its plan) placed again
        _vus.clear()
        _ou.clear()
        _genre.clear()
        _ordre.clear()
    _vus.add(R.id)
    R.__dict__.pop("cite", None)  # (the last pass's: it holds the generator)
    o = _region(G)
    for quoi, salles in o["boss"].items():  # a boss, in the first room of its stretch its arena fits in
        if R.id in salles and quoi not in _ou and _arene(R, G, quoi):
            _ou[quoi] = R.id
            _genre[R.id] = "arene"
            R.cite = None  # peupler: nothing more in the arena
            print("cite : %s %d dans %s (%d/%d)" % (quoi[0], quoi[1], R.id, len(_ou), len(BOSS)))
            return
    S = _Salle(R, G)
    _herse(S)
    for liste in o["boutiques"]:  # a shop of Lumen: the first room of its list that has room
        if R.id in liste and not any(_genre.get(r) == "boutique" for r in liste[:liste.index(R.id)]) and _boutique(S):
            _genre[R.id] = "boutique"
    lettre, cle = _plan(R, G)
    poche = cle in SECRETS
    for a, b in _rues(R, _sols(R)):
        if b - a < 8:  # a few tiles of bare floor between two passages
            continue
        # A street against a wall without a passage: the pocket there, or a landing with the shards the crossing leads to.
        if poche and b - a >= 30 and (b == R.x1 or a == R.X0):
            if b == R.x1:
                _poche(S, b - 1, b, sens=-1)
                b -= 15
            else:
                _poche(S, a + 1, a, sens=1)
                a += 15
            poche = False
        elif b == R.x1 and b - a >= 22:
            S.trottoir(b - 6, b, 5)
            S.eclats(b - 5, b - 1, R.F - 6.5, 3)
            b -= 6
        elif a == R.X0 and b - a >= 22:
            S.trottoir(a, a + 6, 5)
            S.eclats(a + 1, a + 5, R.F - 6.5, 3)
            a += 6
        if b - a < 8:
            continue
        if lettre == "T":
            _rythme(S, a, b)
        elif lettre == "E":
            _engrenages(S, a, b)
        elif lettre == "C":
            _relais(S, a, b)
        elif lettre == "K":
            _circuit(S, a, b)
        else:
            _rue(S, a, b)
    for x0, x1 in S.poches:  # what the pocket keeps
        if cle in COEURS:
            G.L.heart((x0 + x1) / 2, R.F - 1.5)
        else:
            S.eclats(x0 + 0.5, x1 - 0.5, R.F - 1.5, 5)
        G.L.light((x0 + x1) / 2, R.F - 2, AMETHYSTE, 60, 0.2)
    _tresors(S)
    if R.cases[1] > 1:
        _haut(S)
    _perchoirs(S, 2 + (R.cases[0] * R.cases[1] > 1))
    R.cite = S  # what peupler places its creatures on
    G.L.emitter(R.X0, R.Y0, R.x1, R.F, SUIE, 0.8)
    for k in range(R.cases[0] * 2):
        x = R.X0 + 8 + k * (R.x1 - R.X0 - 16) / max(1, R.cases[0] * 2 - 1)
        G.L.light(x, R.Y0 + 6 + (k % 2) * 6, REVERBERE, 120, 0.1)


# ------------------------------------------------------------------------------------------------------- creatures
SOL_FACILE = ("rigodon", "ostinet")
# The second wave (tools/contentgen/outremonde_cite_faune.py): on the pavements the Gavotte (its cymbal ahead), the Bourrée
# (it hops), the Gigue (it bounces) and the Menuet (two at most: they burst together) ; the Chaconne and the Passacaille
# on a long flat ; over the street the Courante, the Soupir, the Croche, the Tarentelle (one a room: its pull), the Fugue,
# and the Canons by two, tied (their linkGroup), 5 to 8 tiles apart.
SOL_VAGUE = ("gavotte", "bourree", "gigue", "menuet")
VOL_VAGUE = ("courante", "soupir", "croche", "tarentelle", "fugue")
VOL = ("syncope", "tocsine")


def peupler(R, G, m):
    """3 to 10 creatures by the size of the room: two in three on the pavements, the rest flying over the street, each where
    its card wants it (tools/assetgen/characters/atelier_outremonde/cite/fiches): the Octrave 8 tiles at least from any
    wall, on a pavement of its own, never patrolling more than 2 tiles; the Pavane and the Sarabande on a long flat (8 and
    10 tiles of it on each side of their place) and never two of them; a Rigodon per room, 8 tiles free before it; two
    Ostinets at most; the Quadrille in the middle of a flat 15 tiles long, 8 tiles from a door; the Tocsine only with
    creatures of the ground within 8 tiles of it, never in a room with a Sarabande."""
    S = getattr(R, "cite", None)
    if S is None or _genre.get(R.id) == "boutique":  # an arena, or Lumen's floor: nothing that bites
        return 0
    L = G.L
    rng = random.Random("cite peuple " + R.id)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 10)
    pris = []  # (x, y): one creature a spot
    portes = [(R.X0 if side == "w" else R.x1, sol) for side, sol in R.doors] + [(hx + 3, R.F) for hx, _ in R.holes]

    def loin(x, y, d=5):
        return all(abs(x - a) >= d or abs(y - b) >= 3 for a, b in pris)

    def pose(kind, x, y, patrol):
        L.enemy(kind, x, y, patrol_tiles=patrol, face_left=rng.random() < 0.5)
        pris.append((x, y))

    def du_mur(x):
        return min(x - R.X0, R.x1 - x)

    def des_portes(x, y):
        return min([abs(x - a) + abs(y - b) for a, b in portes] or [99])

    plats = [p for p in S.plats if R.X0 + 4 <= p[0] and p[1] <= R.x1 - 4]
    # 2.251: pavements side by side at one height are one flat (a street never lays one 20 tiles long, and the
    # Sarabande's charge runs 20: without this it was placed nowhere)
    suites = []
    for p in sorted(plats, key=lambda p: (p[2], p[0])):
        if suites and suites[-1][2] == p[2] and suites[-1][1] == p[0]:
            suites[-1] = (suites[-1][0], p[1], p[2])
        else:
            suites.append(p)
    larges = sorted((p for p in suites if p[1] - p[0] >= 15), key=lambda p: (p[0] - p[1], p[0], p[2]))
    sol, poses = max(1, veut * 2 // 3), 0
    lourds = ["octrave", "pavane", "sarabande", "quadrille", "chaconne", "passacaille"]
    rng.shuffle(lourds)
    sarabande = False
    for x0, x1, y in larges:
        if poses >= sol or not lourds:
            break
        x, kind = (x0 + x1) / 2, lourds.pop()
        if kind == "octrave" and du_mur(x) < 8:
            continue
        if kind == "quadrille" and des_portes(x, y) < 8:
            continue
        if kind == "sarabande" and x1 - x0 < 20:
            kind = "pavane" if x1 - x0 >= 16 else None
        if kind and loin(x, y, 8):
            pose(kind, x, y, 2 if kind in ("octrave", "pavane") else 0 if kind == "quadrille" else 1)
            sarabande = sarabande or kind == "sarabande"
            poses += 1
    petits = [p for p in plats + S.passerelles
              if p[1] - p[0] >= 3 and not any(a <= p[0] and p[1] <= b and y == p[2] for a, b, y in larges)]
    rigodon, ostinets, menuets = False, 0, 0
    for x0, x1, y in rng.sample(petits, len(petits)):
        if poses >= sol:
            break
        x = (x0 + x1) / 2
        kind = rng.choice(SOL_FACILE + SOL_VAGUE)
        if kind == "rigodon" and (rigodon or x1 - x0 < 9):
            kind = "ostinet"
        if kind == "ostinet" and ostinets >= 2:
            continue
        if kind == "menuet" and menuets >= 2:
            continue
        if loin(x, y):
            pose(kind, x, y, max(0, (x1 - x0 - 2) // 2))
            rigodon = rigodon or kind == "rigodon"
            ostinets += kind == "ostinet"
            menuets += kind == "menuet"
            poses += 1
    sols_poses = list(pris)
    tarentelle, canons = False, False
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.F - 20, R.F - 8, 3)
           if S.libre(x - 1, y - 2, x + 2, y + 1)]
    # the Tocsine wakes what is within 8 tiles: never alone, never with a Sarabande. 2.251: looked for over the whole
    # air of the room before the others (met at random among them, it was placed once in 800 rooms, then never)
    if not sarabande and poses < veut and rng.random() < 0.5:
        for x, y in rng.sample(air, len(air)):
            if loin(x, y) and 2 <= sum(abs(x - a) <= 8 and abs(y - b) <= 8 for a, b in sols_poses) <= 3:
                pose("tocsine", x, y, 3)
                poses += 1
                break
    for x, y in rng.sample(air, len(air)):
        if poses >= veut:
            break
        if not loin(x, y):
            continue
        kind = rng.choice(("syncope",) + VOL_VAGUE)
        if kind == "tarentelle" and tarentelle:
            kind = "syncope"
        if not canons and poses + 2 <= veut and rng.random() < 0.3:  # the Canons, by two, tied
            d = rng.choice((5, 6, 7, 8))
            if x + d < R.x1 - 8 and S.libre(x + d - 1, y - 2, x + d + 2, y + 1) and loin(x + d, y):
                lien = "canon_" + R.id
                for dx in (0, d):
                    L.enemy("canon", x + dx, y, patrol_tiles=2, face_left=rng.random() < 0.5, linkGroup=lien)
                    pris.append((x + dx, y))
                canons, poses = True, poses + 2
                continue
        pose(kind, x, y, 3)
        tarentelle = tarentelle or kind == "tarentelle"
        poses += 1
    return poses


# ------------------------------------------------------------------------------------------------------------ the den
def antre(R, G):
    """L'Horloge sans aiguilles in a hall of the city: a flat floor 56 tiles long between two pillars, a vault 20 tiles over
    it (her leap from a perch stays under it), perches of catwalks 5 tiles up (96 px at most: her card), no countdown nor
    beating platform during the fight (they would beat another measure than hers). Nova has no Ressort yet: it is hers to
    give (the room's « forme », outremonde_formes.GARDIENS)."""
    L, T = G.L, G.T
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    step = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    voute = R.F - 20
    if voute > R.Y0 + 1:  # the vault over the hall, from the ceiling of the room down
        L.solid(R.X0 + 8, R.Y0, R.x1 - 8, voute, G.ROCK)
        R.take(R.X0 + 8, R.Y0, R.x1 - 8, voute)
    hx = far - step * 18
    boss = L.enemy("horloge_sans_aiguilles", hx, R.F, patrol_tiles=10, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 6, R.F - 10, hx + 6, R.F)
    a, b = (R.X0 + 14, R.x1 - 8) if entry_w else (R.X0 + 8, R.x1 - 14)
    for x in range(a, b - 5, 14):
        y = R.F - 5
        if R.free(x - 1, y - 3, x + 6, y + 1):
            L.oneway(x, x + 5, y, G.BRANCH)
            R.take(x - 1, y - 3, x + 6, y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/pyralis_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + step * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # hers to give, by the door: taken on the way out
    L.orb("health_orb", near + step * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "hint", "params": {
        "text": "L'Horloge sans aiguilles se tait. Le cœur de cristal qu'elle gardait est à toi.", "duration": 4.0}}])
    for i in range(10):
        L.light(R.X0 + 6 + i * 7, voute + 3 + (i % 2) * 5, REVERBERE, 120, 0.12)
    L.emitter(R.X0, voute, R.x1, R.F, SUIE, 1.2)
