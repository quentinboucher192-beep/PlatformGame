"""Les Jardins à l'envers (rangées JARDINS et plus ; antre « serre », Le Jardinier renversé, qui donne l'Ombre).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

Un jardin poussé la tête en bas : la terre pend du plafond, ses fleurs poussent vers le sol, la pluie remonte. Le sol d'une
salle est un lit de ronces, sauf là où Nova pose les pieds en entrant (le seuil d'une porte, le pied de l'escalier d'un
trou, la balise). Entre ces sols sûrs, la « traversée » (une lettre par salle, tirée par sa place dans la région) :
  T  la tête en bas : une zone de gravité inversée (gravity_zone, 2.181) d'un sol sûr à l'autre ; Nova tombe vers le haut,
     marche sous les mottes de terre qui pendent du plafond, saute par-dessus les ronces des creux, et retombe sur le sol
     sûr d'en face en sortant de la zone. Dans chaque salle de ce genre, la première motte assez large cache une niche sous une
     fausse terre : la tête en bas, Nova y tombe vers le haut, et la niche ne se montre qu'une fois dedans ;
  R  les fleurs-ressorts : des buttes de terre entre des fosses de ronces, des fleurs-ressorts (bounce_pad) sur certaines,
     des boutons qui s'ouvrent en plateforme (bud) dans les fosses larges, des treillages hauts pour les éclats ;
  P  la pluie qui monte : un ravin de ronces sous un courant d'air montant (updraft : il freine la chute, le Planeur y
     monte), des treillages et des plateformes qui cèdent, la pluie qui remonte entre eux.
Ce qui passe d'un sol sûr à l'autre ne demande que le double saut (des marches de 4 tuiles, des creux de 6 au plus).
Le plan (sur le chemin de l'entrée, la salle du bas de la couture, à l'antre) : la tablette de l'Impulsion au début, celle du
Planeur au fond, dans une salle de pluie, sur le chemin obligé ; trois coffres de bois hors du chemin, leurs clés de bronze
sur le chemin. Ses propres tirages (random.Random(« jardins » + la place de la salle dans la région)) : rien d'autre du monde
ne bouge.
"""
import copy
import os
import sys
import random

import outremonde_formes

ID = "jardins"
OUVERTE = False  # True at the release that opens the region (outremonde.py --ouvrir jardins to try it before)
GRANDE = 760  # 800 salles par région: the band of rows under its grid (outremonde.py GRANDES, outremonde_grilles.bande)
# Its rows of the grid, from its first row (outremonde.py: JARDINS), 23 columns, the letters of GRID. 38 rooms, the den of
# Le Jardinier renversé (J) at the end, by a door on its side.
GRILLE = [
    "......RaaRbbRccR.......",
    "......dRReeRfRggR......",
    "......dRhhR.fRiiRjj....",
    ".......RkkRllRR..nnRJJ.",
    "........RRRppR.Rqq.....",
]

TERRE, TREILLE = "hanging_loam", "garden_trellis"
ORCHIDEE = "#e07cff"
ROSEE = "#9ff0ff"
BOIS = [[["eclat", 20]], [["fiole", 1], ["eclat", 10]], [["bombe", 2], ["piece", 1]]]  # the three chests, from the entry on
IMPULSION = ("L'Impulsion : une poussée d'un coup, droit vers le haut. Tête en bas, c'est un plongeon : "
             "elle ouvre les jardins.")
PLANEUR = ("Le Planeur : tiens Saut en tombant pour planer. Sous la pluie qui monte, le courant d'air te porte : "
           "il ouvre l'Archipel des lunes.")
ENTREE = ("Les Jardins à l'envers : ici la pluie remonte et la terre pend du plafond. Dans les zones roses, tu tombes "
          "vers le haut : marche sous les mottes et saute par-dessus les ronces.")

# 1er janvier: the nine other bosses (tools/contentgen/outremonde_jardins_boss.py), each in the arena of its room type
# (outremonde_salles.champion and seigneur: the beast under its shell, three timed levers, the alcove), spread along the region
# and its band, from the entry to the far end.
BOSS = [("champion", 1), ("seigneur", 1), ("champion", 2), ("seigneur", 2), ("champion", 3), ("seigneur", 3),
        ("champion", 4), ("seigneur", 4), ("seigneur", 5)]
BOSS_ESSAIS = 60  # the rooms tried for each, in its stretch
_ou = {}         # boss (type, variant) -> its room, in this pass of the world
_vus = set()     # the rooms built in this pass
_boss = {}       # room -> the boss (type, variant) whose arena it holds, None if it tried and it did not fit
_candidats = {}

outremonde_formes.GARDIENS.setdefault("serre", "ombre")  # Le Jardinier renversé gives the Ombre (the den's « forme »)


# ------------------------------------------------------------------------------------------------------------ tools
def _cle_salle(R, G):
    """The room's place in the region (column, row from JARDINS): its draws do not follow its id."""
    cx, cy = G.cells_of[R.id][0]
    return cx, cy - G.JARDINS


def _rng(R, G, quoi=""):
    return random.Random("jardins %s %s %s" % (_cle_salle(R, G) + (quoi,)))


class _Salle:
    """What a garden room is drawn with: the generator, the room, its own draws, and what Nova may stand on."""

    def __init__(self, R, G):
        self.R, self.G, self.L, self.T = R, G, G.L, G.T
        self.rng = _rng(R, G)
        self.appuis = []  # (x0, x1, y): the tops Nova stands on (mounds, landings, trellises): perches and creatures start there
        self.buttes = []  # (x0, x1, y): the mounds and landings wide enough for a creature of the ground
        self.plafonds = []  # (x0, x1, y): the undersides of the clods Nova walks under, upside down (y: their bottom row)
        self.zones = []  # (x0, x1): the columns where gravity is upside down (no tower, no perch there)

    def bloc(self, x0, y0, x1, y1):
        self.L.solid(x0, y0, x1, y1, TERRE)
        self.R.take(x0, y0, x1, y1)

    def treille(self, x0, x1, y, appui=True):
        self.L.oneway(x0, x1, y, TREILLE)
        self.R.take(x0 - 1, y - 3, x1 + 1, y + 1)
        if appui:
            self.appuis.append((x0, x1, y))

    def fragile(self, x0, x1, y, respawn=2.5):
        self.L.crumble(x0, y, x1 - x0, delay=0.45, respawn=respawn)
        self.R.take(x0 - 1, y - 3, x1 + 1, y + 1)

    def ronces(self, x0, x1, y=None, plafond=False):
        """A bed of thorns on the floor (or, `plafond`, under the ceiling's row y, pointing down)."""
        if x1 - x0 < 1:
            return
        if plafond:
            self.L.spikes(x0, x1, y + 1, rotation=180)
            self.R.take(x0, y, x1, y + 1)
        else:
            self.L.spikes(x0, x1, self.R.F)
            self.R.take(x0, self.R.F - 1, x1, self.R.F)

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
    """What lies between them: the beds to cross, [a, b)."""
    bords = [R.X0] + [v for ab in sols for v in ab] + [R.x1]
    return [(a, b) for a, b in zip(bords[::2], bords[1::2]) if b > a]


def _salles(G, toutes=False):
    """The rooms of its own grid; `toutes`: those of its band too (G.bande_neuve: they have their own progression)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    return sorted((r for r in G.rooms if G.region(r) == ID and (toutes or not neuve(r))), key=lambda r: (G.depth.get(r, 0), r))


def _chemin(G):
    """The rooms from the entry (the room below the couture) to the den, in order."""
    out, r = [], "serre"
    while r in G.rooms and G.region(r) == ID:
        out.append(r)
        r = G.parent.get(r)
    return out[::-1]


_plan_fait = {}


def _plan(G):
    """Where the tablets, the chests and their keys go, and the crossing of each room: from the tree alone."""
    if _plan_fait:
        return _plan_fait
    ch = _chemin(G)
    route = ch[:-1]  # the den aside
    if not route:
        _plan_fait.update({"chemin": ch, "impulsion": None, "planeur": None, "coffres": [], "cles": [], "lettre": {}})
        return _plan_fait
    impulsion = route[max(1, min(len(route) - 1, round(len(route) * 0.2)))] if len(route) > 1 else route[0]
    planeur = route[max(0, min(len(route) - 1, round(len(route) * 0.8)))]
    if planeur == impulsion:
        planeur = route[-1]
    neuve = getattr(G, "bande_neuve", lambda r: False)
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises]
    fond = [r for r in hors if not [c for c in G.children.get(r, ()) if not neuve(c)]]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(BOIS)]
    cles = [r for r in route[1:] if r not in (impulsion, planeur)]
    cles = (cles + [r for r in hors if r not in coffres + cles])[:len(coffres)]
    if hasattr(G, "progression_bande"):  # 800 salles par région: its band's chests and keys
        bande = G.progression_bande(ID)
        coffres, cles = coffres + bande["coffres"], cles + bande["cles"]
    # The crossings: neighbours differ when they can; the Planeur's room is one of rain, the entry one of springs.
    lettre = {}
    for r in _salles(G, toutes=True):
        if r == "serre":
            continue
        if r == planeur:
            lettre[r] = "P"
            continue
        if r == ch[0]:
            lettre[r] = "R"
            continue
        voisins = {lettre.get(n) for n in G.way.get(r, ())}
        choix = [c for c in "TTRP" if c not in voisins] or list("TTRP")  # the region's own: upside down, twice as often
        lettre[r] = random.Random("jardins traversée " + repr(_cle_salle(G.rooms[r], G))).choice(choix)
    _plan_fait.update({"chemin": ch, "impulsion": impulsion, "planeur": planeur, "coffres": coffres, "cles": cles,
                       "lettre": lettre})
    _plan_fait["boss"] = _boss_candidates(G, _plan_fait)
    return _plan_fait


def _boss_candidates(G, plan):
    """1er janvier, the nine bosses besides the Jardinier: {(type, variant): [rooms]}. The rooms of one cell of the whole
    region (its band too) that the plan keeps nothing in, by depth, cut in nine stretches from the entry to the far end: each
    boss its stretch, tried room after room in the order the rooms are built (the first one its arena fits in takes it)."""
    pris = set(plan["chemin"]) | set(plan["coffres"]) | set(plan["cles"]) | {plan["impulsion"], plan["planeur"]}
    cachees = getattr(G, "hidden", ())
    libres = [r for r in G.rooms if G.region(r) == ID and G.rooms[r].cases == (1, 1) and r not in pris and r not in G.balises
              and r not in cachees and r != "serre" and not getattr(G.rooms[r], "couture", None)]
    libres.sort(key=lambda r: (G.depth.get(r, 0), r))
    out = {}
    n = len(BOSS)
    for i, quoi in enumerate(BOSS):
        a, b = len(libres) * i // n, len(libres) * (i + 1) // n
        tranche = libres[a + (b - a) // 3:b] + libres[a:a + (b - a) // 3]  # from a third into its stretch (no two side by side)
        tranche += libres[b:b + (b - a)] if i + 1 < n else libres[max(0, a - (b - a)):a]  # and the next one, if none fits
        out[quoi] = sorted(tranche[:BOSS_ESSAIS], key=lambda r: (G.age.get(r, 0), G.depth.get(r, 0), r))
    return out


def _arene(R, G, quoi):
    """The arena of a boss (outremonde_salles.champion or seigneur, variant v, their entry « jardins »), laid as the catalogue
    lays it, in the gardens' earth and trellis; False, all as before, if it does not fit. A boss room is chosen by the plan,
    not drawn: the rules of the draw (how many of a type, how far apart) do not judge it here."""
    import outremonde_salles as S
    L, K = G.L, G.K
    kind, v = quoi
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    # (a module a room holds from an earlier pass — a kit, a catalogue — is kept as it is: it cannot be copied)
    garde = {id(m): m for m in list(sys.modules.values())}
    avant = copy.deepcopy((L._next, L._ev, R.__dict__), garde), random.getstate()
    outils = K.ROCK, K.BRANCH, K.essai
    K.ROCK, K.BRANCH, K.essai = TERRE, TREILLE, quoi
    K.interdit = lambda R_, f: None  # (the instance's, over the method: for this room only)
    random.seed("outremonde jardins boss %s %s %d" % (R.id, kind, v))
    try:
        S.TYPES[kind].batir(K, R, v)
        del K.interdit
        # Built, it is judged as K.verifier will judge it once the world is made: a fault, and it is undone here, the
        # boss going on to its next room.
        faute = K.interdit(R, R.fiche) if getattr(R, "fiche", None) else None
        if faute:
            raise S.Impossible(faute)
    except S.Impossible as e:
        if os.environ.get("OM_JARDINS_BOSS"):  # (what keeps a boss out of a room, when asked)
            print("jardins : %s %d refusé dans %s : %s" % (kind, v, R.id, e))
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
            o["props"]["music"] = "music/sylvanox_boss.ogg"  # the Jardinier's: the music of the gardens' bosses
    return True


def _place(R, w, h=6, marge=3):
    """Floor columns [x, x + w) free `h` tiles up and `marge` beside: the one nearest the middle."""
    xs = [x for x in range(R.X0 + 2, R.x1 - w - 2) if R.free(x - marge, R.F - h, x + w + marge, R.F)]
    if not xs:
        return None
    mid = (R.X0 + R.x1) / 2
    return min(xs, key=lambda x: abs(x + w / 2 - mid))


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
        if len(noms) == 1:  # a dead end: its far floor, where neither earth nor thorns stand
            T, loin = G.T, abs(R.noms[p][0] - R.X0) > abs(R.noms[p][0] - R.x1)
            genes = [o["rect"] for o in G.L.data["objects"] if (o["type"] == "solid" and o["props"].get("collision", True)
                     or o["type"] == "spikes") and o["rect"][1] < R.F * T and o["rect"][1] + o["rect"][3] > (R.F - 3) * T]
            libre = lambda x: not any(r[0] < (x + 1) * T and x * T < r[0] + r[2] for r in genes)
            xs = [x for x in (range(R.X0 + 3, R.x1 - 3) if loin else range(R.x1 - 4, R.X0 + 2, -1)) if libre(x) and libre(x + 1)]
            if xs:
                G.K.preuve(R, "le fond de la salle depuis %s" % p, p, (xs[0] + 1, R.F))


# ------------------------------------------------------------------------------------------------- what the plan lays
def _sanctuaire(R, G, power, text):
    """A stone and its tablet on the floor, before the crossing takes the rest."""
    L, F = G.L, R.F
    x = _place(R, 12, 9, 2)
    assert x is not None, "%s : pas de place pour la tablette" % R.id
    L.solid(x + 3, F - 2, x + 9, F, TERRE)
    t = L.power(x + 6, F - 3.5, power, text)
    L.light(x + 6, F - 5, ORCHIDEE, 150, 0.12)
    L.emitter(x, F - 12, x + 12, F, "fireflies", 1.2)
    R.take(x - 1, F - 9, x + 13, F)
    return t


def _coffre(R, G, butin):
    L, F = G.L, R.F
    x = _place(R, 4, 5, 3)
    assert x is not None, "%s : pas de place pour le coffre" % R.id
    c = L.obj("om_coffre", [x * G.T + 16, F * G.T - 32, 32, 32], props={"sorte": "bois", "butin": butin})
    L.light(x + 2, F - 2, ROSEE, 60, 0.1)
    R.take(x - 1, F - 5, x + 5, F)
    return c


def _cle(R, G):
    L, F = G.L, R.F
    x = _place(R, 3, 5, 2)
    assert x is not None, "%s : pas de place pour la clé" % R.id
    k = L.obj("om_objet", [x * G.T + 24, F * G.T - 28, 16, 16], props={"objet": "clebronze", "n": 1})
    R.take(x - 1, F - 5, x + 4, F)
    return k


# ------------------------------------------------------------------------------------------------------- the crossings
def _tete_en_bas(S, a, b, niche=False):
    """T: from one safe floor to the other, upside down. The zone spans [a, b) from the floor to the ceiling: Nova walks
    in from the floor, falls up, walks under the clods hanging from the ceiling (their bottoms 3 to 6 tiles down, steps of
    one tile at most between neighbours), jumps over the thorns between them, and falls back down past b. The thorns of the
    floor keep a bare tile at each end: the zone has turned her before she reaches them. Returns whether the niche is laid."""
    R, rng, L, T = S.R, S.rng, S.L, S.T
    top = R.Y0
    S.ronces(a + 2, b - 2)
    zone = L.obj("gravity_zone", [a * T, top * T, (b - a) * T, (R.F - 1 - top) * T], "gameplay", {"active": True})
    S.zones.append((a, b))
    x, d, fait, n0 = a, 4, False, len(S.plafonds)
    while x < b:
        reste = b - x
        w = rng.randint(5, 8)
        if niche and not fait and reste >= 20 and x - a >= 5:
            w, d = 14, 5
        if reste - w < 6:  # the last one: up to the floor beyond
            w = reste
        d = max(3, min(6, d + rng.choice((-1, 0, 1))))
        y1 = top + d  # its bottom row: Nova's feet press against it
        if w == 14 and not fait and niche:
            _motte_creuse(S, x, top, y1)
            fait = True
        else:
            S.bloc(x, top, x + w, y1)
        S.plafonds.append((x, x + w, y1))
        x += w
        if x >= b:
            break
        gap = min(rng.randint(3, 5), b - x - 3)
        S.ronces(x, x + gap, top, plafond=True)  # in the hollow, thorns on the ceiling (her floor, upside down)
        x += gap
    # What she gathers on the way, under her feet when she walks upside down: shards hanging under some clods.
    miennes = S.plafonds[n0:]  # this bed's clods only (a room may have two)
    for x0, x1, y in rng.sample(miennes, min(3, len(miennes))):
        if x1 - x0 >= 4:
            S.eclats(x0 + 1, x1 - 1, y + 1.5, min(3, x1 - x0 - 2))
    L.emitter(a, top, b, R.F, "bubbles_rising", 0.6)
    L.light((a + b) / 2, top + 8, ORCHIDEE, 160, 0.15)
    return fait


def _motte_creuse(S, x, top, y1):
    """A clod 14 wide holding a niche: under its middle 10 tiles, three rows of false earth. Nova, walking upside
    down under the clod, falls up into the niche, hidden until she is in it, its shards inside; she hops out on either
    side (3 tiles)."""
    L, R = S.L, S.R
    a, b = x + 2, x + 12
    S.bloc(x, top, x + 14, y1 - 3)
    S.bloc(x, y1 - 3, a, y1)
    S.bloc(b, y1 - 3, x + 14, y1)
    L.fake_wall(a, y1 - 3, b, y1, TERRE)
    R.take(a, y1 - 3, b, y1)
    S.eclats(a + 1, b - 1, y1 - 1.5, 4)
    L.light((a + b) / 2, y1 - 2, ORCHIDEE, 60, 0.2)


def _ressorts(S, a, b):
    """R: mounds of earth between pits of thorns. On one mound in three, a spring flower (bounce_pad) throws Nova up to a
    trellis with shards; in a pit five wide or more, a bud that opens into a platform when she comes near."""
    R, rng, F, L = S.R, S.rng, S.R.F, S.L
    x, h = a, 3
    while True:
        reste = b - x
        w = rng.randint(4, 7)
        if reste - w < 7:  # the last one: up to the floor beyond
            w = reste
        nh = max(3, min(6, h + rng.choice((-1, 0, 1, 1))))
        S.bloc(x, F - nh, x + w, F)
        S.appuis.append((x, x + w, F - nh))
        if w >= 4:
            S.buttes.append((x, x + w, F - nh))
        if w >= 5 and rng.random() < 0.35 and S.libre(x + 1, F - nh - 18, x + w - 1, F - nh - 1):
            cx = x + w / 2
            L.bounce(cx, F - nh, power=620)
            ty = F - nh - 12
            S.treille(round(cx) - 2, round(cx) + 3, ty)
            S.eclats(round(cx) - 2, round(cx) + 3, ty - 1.5, 3)
        x, h = x + w, nh
        if x >= b:
            break
        gap = min(rng.randint(3, 6), b - x - 3)
        S.ronces(x, x + gap)
        if gap >= 5:
            L.bud(x + (gap - 3) / 2, F - h - 1, 3, radius=72)
            R.take(x, F - h - 4, x + gap, F - h)
        x += gap


def _pluie(S, a, b):
    """P: a ravine of thorns under an updraft (it slows a fall, the Planeur climbs it), trellises and crumbling platforms
    over it (one in four gives way), the rain rising between them."""
    R, rng, F, L = S.R, S.rng, S.R.F, S.L
    S.bloc(a, F - 4, a + 1, F)
    S.bloc(b - 1, F - 4, b, F)
    S.appuis += [(a, a + 1, F - 4), (b - 1, b, F - 4)]
    S.ronces(a + 1, b - 1)
    n = max(1, round((b - a - 2) / 7) - 1)
    pas = (b - a - 2) / (n + 1)
    y = F - 6
    for k in range(n):
        x = round(a + 1 + pas * (k + 1) - 2)
        y = min(F - 5, max(F - 9, y + rng.choice((-2, -1, 0, 1, 2))))
        if k % 4 == 2:
            S.fragile(x, x + 4, y)
        else:
            S.treille(x, x + 4, y)
    L.updraft(a + 1, b - 1, F - 26, F - 1, strength=200, vent=False)
    L.emitter(a + 1, F - 26, b - 1, F, "bubbles_rising", 1.4)
    L.light((a + b) / 2, F - 12, ROSEE, 170, 0.2)


# ------------------------------------------------------------------------------------------------------------ above
def _perchoirs(S, n):
    """Stairs of trellis from what Nova stands on, 4 tiles a step, shards on the last one (never over a zone)."""
    R, rng = S.R, S.rng
    depart = [p for p in S.appuis if p[1] - p[0] >= 2 and not any(z0 - 6 < p[1] and p[0] < z1 + 6 for z0, z1 in S.zones)]
    for x0, x1, y in rng.sample(depart, min(n, len(depart))):
        last = None
        for _ in range(rng.randint(2, 4)):
            w = rng.randint(3, 5)
            nx = min(R.x1 - w - 2, max(R.X0 + 2, x0 + rng.choice((-1, 1)) * rng.randint(2, 5)))
            ny = y - 4
            if ny < R.Y0 + 9 or not S.libre(nx - 1, ny - 3, nx + w + 1, ny + 1) or \
                    any(z0 - 2 < nx + w and nx < z1 + 2 for z0, z1 in S.zones):
                break
            S.treille(nx, nx + w, ny, appui=False)
            last, x0, y = (nx, nx + w, ny), nx, ny
        if last:
            S.eclats(last[0], last[1], last[2] - 1.5, 3)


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
                R.jardins_lettre = "B"
                print("jardins : %s %d dans %s (%d/%d)" % (quoi[0], quoi[1], R.id, len(_ou), len(BOSS)))
                return
    S = _Salle(R, G)
    lettre = plan["lettre"].get(R.id, "R")
    gardes = []
    if R.id in plan["coffres"]:
        gardes.append(_coffre(R, G, BOIS[plan["coffres"].index(R.id) % len(BOIS)]))
    if R.id in plan["cles"]:
        gardes.append(_cle(R, G))
    if R.id == plan["impulsion"]:
        gardes.append(_sanctuaire(R, G, "impulse", IMPULSION))
    if R.id == plan["planeur"]:
        gardes.append(_sanctuaire(R, G, "glide", PLANEUR))
    if plan["chemin"] and R.id == plan["chemin"][0]:
        x = _place(R, 3, 4, 1)
        if x is not None:
            G.L.sign(x + 1, R.F, ENTREE)
            R.take(x - 1, R.F - 4, x + 4, R.F)
    niche = True  # the first clod wide enough in a bed upside down hides a niche
    for a, b in _mers(R, _sols(R)):
        if b - a < 8:  # a few tiles of bare floor between two passages
            continue
        # A bed against a wall without a passage: a landing of earth there, the shards the crossing leads to.
        if b == R.x1 and b - a >= 20:
            S.bloc(b - 7, R.F - 5, b, R.F)
            S.appuis.append((b - 7, b, R.F - 5))
            S.buttes.append((b - 7, b, R.F - 5))
            S.eclats(b - 6, b - 1, R.F - 6.5, 4)
            b -= 7
        if a == R.X0 and b - a >= 20:
            S.bloc(a, R.F - 5, a + 7, R.F)
            S.appuis.append((a, a + 7, R.F - 5))
            S.buttes.append((a, a + 7, R.F - 5))
            S.eclats(a + 1, a + 6, R.F - 6.5, 4)
            a += 7
        if lettre == "T" and b - a >= 12:
            niche = niche and not _tete_en_bas(S, a, b, niche)
        elif lettre == "P" and b - a >= 12:
            _pluie(S, a, b)
        else:
            _ressorts(S, a, b)
    _perchoirs(S, 2 + (R.cases[0] * R.cases[1] > 1) + (R.cases[1] > 1))
    R.jardins = S  # what peupler places its creatures on
    R.jardins_lettre = lettre
    G.L.emitter(R.X0, R.Y0, R.x1, R.F, "spores", 0.5)
    for _ in range(R.cases[0] * R.cases[1]):
        G.L.light(S.rng.uniform(R.X0 + 6, R.x1 - 6), S.rng.uniform(R.Y0 + 8, R.F - 8), ORCHIDEE, 120, 0.12)
    _preuves(R, G, [i for i in gardes if i])


# ------------------------------------------------------------------------------------------------------- creatures
SOL = ("bruinelle", "ressorelle", "courtiliere", "courtiliere")  # the small ones of the ground
PENDUES = ("fauchette", "pendeloque")  # those that hang from the ceiling
# the twelve of the second wave (outremonde_jardins_faune): the ground ones join SOL, the planted ones the big ones of the
# mounds, the Vrillette hangs with the Pendeloque, three more fly with the Pollinaire
SOL += ("cocciflore", "bavelle", "taupine", "ronceline", "crapaudine", "arrosette")
FIXES = ("chardonnet", "graineuse")
PENDUES += ("vrillette",)
AIR = ("pollinaire", "frelonne", "lucionne", "papillombre")


def peupler(R, G, m):
    """3 to 10 creatures by the size of the room: on the mounds and landings (the Limaçonne and the Treillade want room
    around them), hanging under the clods where Nova walks upside down (the Fauchette, the Pendeloque), and the
    Pollinaire in the air."""
    S = getattr(R, "jardins", None)
    if S is None or m.get("type") or _boss.get(R.id):
        return 0
    L, T = G.L, G.T
    rng = _rng(R, G, "peuple")
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 10)
    pris = []

    def loin(x, y):
        return all(abs(x - a) >= 5 or abs(y - b) >= 3 for a, b in pris) and (R.balise is None or abs(x - R.balise) >= 20)

    def pose(kind, x, y, patrol):
        L.enemy(kind, x, y, patrol_tiles=patrol, face_left=rng.random() < 0.5)
        pris.append((x, y))

    dedans = lambda p: R.X0 + 6 <= p[0] and p[1] <= R.x1 - 6
    larges = [i for i in S.buttes if dedans(i) and i[1] - i[0] >= 6 and S.libre(i[0], i[2] - 5, i[1], i[2])]
    petits = [p for p in S.buttes + S.appuis if dedans(p) and p[1] - p[0] >= 4 and p not in larges]
    poses, gros = 0, ["limaconne", "treillade", *FIXES]
    rng.shuffle(gros)
    for x0, x1, y in rng.sample(larges, len(larges)):
        if poses >= veut // 2 or not gros:
            break
        x = (x0 + x1) / 2
        if loin(x, y):
            kind = gros.pop()
            pose(kind, x, y, 0 if kind in ("treillade", *FIXES) else max(0, (x1 - x0 - 3) // 2))
            poses += 1
    for x0, x1, y in rng.sample(petits, len(petits)):
        if poses >= veut * 2 // 3:
            break
        x = (x0 + x1) / 2
        if loin(x, y):
            pose(rng.choice(SOL), x, y, max(0, (x1 - x0 - 2) // 2))
            poses += 1
    for x0, x1, y in rng.sample(S.plafonds, len(S.plafonds)):  # hanging: their top against the clod's bottom
        if poses >= veut or x1 - x0 < 4:
            continue
        x = (x0 + x1) / 2
        if loin(x, y) and rng.random() < 0.6:
            pose(rng.choice(PENDUES), x, y + 2, 0)
            poses += 1
    air = [(x, y) for x in range(R.X0 + 8, R.x1 - 8, 4) for y in range(R.F - 22, R.F - 9, 3)
           if S.libre(x - 1, y - 2, x + 2, y + 1) and not any(z0 - 3 <= x <= z1 + 3 for z0, z1 in S.zones)]
    volants = 0
    for x, y in rng.sample(air, len(air)):
        if poses >= veut or volants >= 1 + (R.cases[0] * R.cases[1] > 1):
            break
        if loin(x, y):
            pose(rng.choice(AIR), x, y, 3)
            poses += 1
            volants += 1
    return poses


# ------------------------------------------------------------------------------------------------------------ the den
def antre(R, G):
    """Le Jardinier renversé in the whole room: a floor of earth, trellises 4 and 8 tiles up, clods hanging from the
    ceiling. A zone of upside-down gravity spans the room, off: his second phase turns it on (« L'arène bascule » : Nova
    falls up and fights from under the clods), his third turns it off, his defeat too. Nova has no Ombre yet: it is his to
    give (the room's « forme », outremonde_formes.GARDIENS)."""
    L, T = G.L, G.T
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    step = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - step * 18
    boss = L.enemy("jardinier_renverse", hx, R.F - 6, patrol_tiles=10, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 6, R.F - 12, hx + 6, R.F)
    a, b = (R.X0 + 14, R.x1 - 6) if entry_w else (R.X0 + 6, R.x1 - 14)
    for k, y in enumerate((R.F - 4, R.F - 8)):
        for x in range(a + (k % 2) * 7, b - 5, 14):
            if R.free(x - 1, y - 3, x + 6, y + 1):
                L.oneway(x, x + 5, y, TREILLE)
                R.take(x - 1, y - 3, x + 6, y + 1)
    # Under the ceiling: clods 4 and 8 tiles down (her floor and her perches, upside down), one tile thick.
    for k, d in enumerate((4, 8)):
        for x in range(R.X0 + 8 + (k % 2) * 7, R.x1 - 12, 14):
            if R.free(x - 1, R.Y0 + d - 1, x + 6, R.Y0 + d + 4):
                L.solid(x, R.Y0 + d, x + 5, R.Y0 + d + 1, TERRE)
                R.take(x - 1, R.Y0 + d - 1, x + 6, R.Y0 + d + 4)
    zone = L.obj("gravity_zone", [(R.X0 + 1) * T, R.Y0 * T, (R.x1 - R.X0 - 2) * T, (R.F - R.Y0) * T], "gameplay",
                 {"active": False})
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/sylvanox_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + step * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # his to give, by the door: taken on the way out
    L.orb("health_orb", near + step * 3, sol - 1.5)
    L.event(boss, "bossPhase", [{"type": "open", "target": zone}], params={"phase": 2})
    L.event(boss, "bossPhase", [{"type": "close", "target": zone}, {"type": "hint", "params": {
        "text": "Le Jardinier remet son jardin à l'endroit : tu retombes !", "duration": 3.0}}], params={"phase": 3})
    L.event(boss, "bossDefeated", [{"type": "close", "target": zone}, {"type": "spawn", "target": heart}, {"type": "hint", "params": {
        "text": "Le Jardinier renversé pose son sécateur. Le cœur de cristal qu'il gardait est à toi.", "duration": 4.0}}])
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, ORCHIDEE, 120, 0.2)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "bubbles_rising", 1.5)
