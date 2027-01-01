"""Les Cavernes de cristal (rangées CRISTAL et plus ; antre « cathedrale », Le Prisme).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.

Le thème : des prismes, des lasers, des barrières de plasma. Aucun pouvoir de combat neuf (SANS_COMBAT_NEUF) : la seule
tablette est la Téléportation courte, au début du chemin, qui passe au travers des barrières de plasma (les « barrières de
phase » du jeu, power_gate « teleport »). Une salle de cristal tient d'un des genres ci-dessous (deux salles voisines n'ont
jamais le même), tirés par elle seule (son nom) : rien d'une autre salle ne la change.
  prismes    des piliers de cristal coiffés d'une corniche ; entre deux chapiteaux, un laser qui bat au-dessus des éclats
             (sous lui, le sol reste libre : on le passe en marchant, on le saute à son rythme) ;
  barrieres  des alcôves au sol fermées par une barrière de plasma : on les traverse en se téléportant, des éclats dedans ;
             devant l'une, un laser qui tombe d'un linteau jusqu'au sol et bat (on passe à son rythme), un autre dedans ;
  geode      une géode creuse au sol, sa coque de cristal, son entrée une grille où seule l'Ombre se glisse (« forme_seule » :
             la preuve d'accès la laisse de côté), des éclats dedans (aucune lumière : l'Ombre y fondrait),
             une lueur sur la voûte ; des druses basses autour ;
  druses     des amas de cristal en marches, des éclats sur les plus hauts ;
  eboulis    un escalier de dalles de quartz qui cèdent jusqu'à une corniche haute, des éclats là-haut ;
  rideaux    des corniches en étages, et entre elles, sous la voûte, des lasers qui tombent à tour de rôle (le sol, lui, n'en a
             aucun : le chemin du bas reste à qui le prend).
Partout : des corniches de cristal (_etages) vers le haut de la salle, des lueurs de quartz et d'améthyste, des poussières
de lumière.

L'entrée : la salle du bas de la couture, une halte calme avec sa balise. Le chemin obligé, de l'entrée à l'antre : la
tablette de la Téléportation courte au début, avec sa leçon dans la même salle (une barrière, puis une barrière entre deux
lasers qui battent : deux alcôves, hors du passage). Trois coffres de bois hors du chemin, leurs clés de bronze sur le
chemin, avant eux. Aucune barrière ne ferme un passage, et les lasers qui battent devant les alcôves s'éteignent à leur rythme : ils
gardent des éclats.

L'Ombre : les Cavernes la demandent (outremonde_tablettes.py), mais aucune salle du monde ne la donne encore (Les Jardins à
l'envers ne sont pas bâtis). Le chemin n'en a donc pas besoin : seules les géodes l'attendent.
Le Prisme laisse un cœur de cristal et la clé du Cœur (outremonde_tablettes.py ; « clecoeur » dans data/outremonde/objets.json),
cachée jusqu'à sa défaite : elle ouvre la serrure de l'entrée du Cœur de l'Outremonde (om_serrure, outremonde_coeur.py).
"""
import copy
import functools
import os
import random

from levelkit import T, enemy_size

ID = "cristal"
OUVERTE = False  # True at the release that opens the region (outremonde.py --ouvrir cristal to try it before)
GRANDE = 760  # 800 salles par région: its band under its grid (outremonde.py, GRANDES; outremonde_grilles.bande)
# Its rows of the grid, from its first row (outremonde.py: CRISTAL), 23 columns, the letters of GRID. 38 rooms, the den of
# Le Prisme (X) at the end, by a door on its side.
GRILLE = [
    ".....RaaRbbbRccr.......",
    ".....RaaReeuuccrff.....",
    "....ggvhhRiiRjjRff.....",
    "....ggvhhRiiRkssR......",
    "....llRmmwnnRkoox......",
    "....llRppwnnttqqxXX....",
]

ROCHE, CORNICHE = "crystal_rock", "crystal_ledge"
QUARTZ, AMETHYSTE, PLASMA = "#7ff8ff", "#c9a2f2", "#f24fc8"
GENRES = ("prismes", "barrieres", "geode", "druses", "eboulis", "rideaux")
BOIS = [[["eclat", 20]], [["fiole", 1], ["eclat", 10]], [["bombe", 2], ["piece", 1]]]  # the three chests, from the entry on
TELEPORT = ("La Téléportation courte : vise et pars. Elle passe au travers des barrières de plasma, jamais de la roche. "
            "Traverse la première alcôve, puis celle qu'encadrent deux lasers.")
FONTE = ("Un cristal fondant : aucun coup ne l'entame. Affaiblis la Scorielle, puis Interagir pour la monter : Attaque lui "
         "fait cracher du feu, qui le fond.")
CHANTS = "Des cristaux chantants : frappe-les dans l'ordre de leurs encoches, du plus grave au plus aigu."
# 1er janvier: the nine other bosses (tools/contentgen/outremonde_cristal_boss.py), each in the arena of its room type
# (outremonde_salles.champion and seigneur: the beast under its shell, three timed levers, the alcove), spread along the region.
BOSS = [("champion", 1), ("seigneur", 1), ("champion", 2), ("seigneur", 2), ("champion", 3), ("seigneur", 3),
        ("champion", 4), ("seigneur", 4), ("seigneur", 5)]
BOSS_ESSAIS = 60  # the rooms tried for each, in its stretch
LECON = "Une barrière de plasma : la Téléportation passe au travers. La seconde, entre deux lasers : attends qu'ils s'éteignent."

_genre = {}  # room -> its kind (a neighbour is never of the same)
_ou = {}     # 1er janvier: boss (type, variant) -> its room, in this pass of the world
_vus = set()  # the rooms built in this pass
_boss = {}   # room -> the boss (type, variant) whose arena it holds, None if it tried and it did not fit
_candidats = {}


# ----------------------------------------------------------------------------------------------------------- the plan
def _rng(R, quoi=""):
    return random.Random("outremonde cristal %s %s" % (R.id, quoi))


def _salles(G):
    """The rooms of its own grid (800 salles par région: those of its suite, G.bande_neuve, have their own progression)."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    return sorted((r for r in G.rooms if G.region(r) == ID and not neuve(r)), key=lambda r: (G.depth.get(r, 0), r))


def _chemin(G):
    """The rooms from the entry (the room below the couture) to the den, in order."""
    out, r = [], "cathedrale"
    while r and G.region(r) == ID:
        out.append(r)
        r = G.parent.get(r)
    return out[::-1]


def _plan(G):
    """Where the tablet, the chests and their keys go: from the tree alone."""
    ch = _chemin(G)
    route = ch[:-1]  # the den aside
    teleport = route[max(1, min(len(route) - 2, round(len(ch) * 0.2)))]
    hors = [r for r in _salles(G) if r not in ch and r not in G.balises]
    neuve = getattr(G, "bande_neuve", lambda r: False)
    fond = [r for r in hors if not [c for c in G.children.get(r, ()) if not neuve(c)]]  # dead ends first: a chest ends a way
    coffres = (fond + [r for r in hors if r not in fond])[:len(BOIS)]
    # The bronze keys on the way first, then in the rooms nearest the entry (a key lies on the floor: never behind a chest).
    cles = [r for r in route[1:] if r != teleport]
    cles = (cles + [r for r in hors if r not in coffres + cles])[:len(coffres)]
    # Simulation 52: the second chest behind a resistant crystal, the third behind a melting one, a Scorielle beside it.
    scelle, fonte = coffres[1] if len(coffres) > 1 else None, coffres[2] if len(coffres) > 2 else None
    if hasattr(G, "progression_bande"):  # 800 salles par région: its suite's chests and keys
        bande = G.progression_bande(ID)
        coffres, cles = coffres + bande["coffres"], cles + bande["cles"]
    plan = {"chemin": ch, "teleport": teleport, "coffres": coffres, "cles": cles, "scelle": scelle, "fonte": fonte,
            "boutiques": _boutiques(G, coffres + cles)}
    if _candidats.get("G") is not G:  # one world: its candidates once (this plan is asked again at every room)
        _candidats.update(G=G, boss=_boss_candidates(G, plan))
    plan["boss"] = _candidats["boss"]
    return plan


def _boutiques(G, pris):
    """800 salles par région (docs/OUTREMONDE_GRAND_MONDE.md, le remplissage): a shop every ≈ 100 rooms of its suite, in a
    room on the way (not a dead end), spread by depth; nothing else of the plan in it, nothing delivered there since."""
    neuve = getattr(G, "bande_neuve", lambda r: False)
    neuves = sorted((r for r in G.rooms if G.region(r) == ID and neuve(r)), key=lambda r: (G.depth.get(r, 0), r))
    if not neuves:
        return []
    cachees = getattr(G, "hidden", ())
    bons = [r for r in neuves if G.children.get(r) and r not in pris and r not in G.balises and r not in cachees
            and not getattr(G.rooms[r], "couture", None) and r not in _livrees() and r not in _hotes()]
    n = max(1, len(neuves) // 100)
    pas = max(1, len(bons) // n)
    return bons[pas // 2::pas][:n]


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
    """1er janvier, the nine bosses besides Le Prisme: {(type, variant): [rooms]}. The rooms of one cell of the whole region
    (its suite too) that the plan keeps nothing in, by depth, cut in nine stretches from the entry to the far end: each boss
    its stretch, tried room after room in the order the rooms are built (the first one its arena fits in takes it)."""
    pris = set(plan["chemin"]) | set(plan["coffres"]) | set(plan["cles"]) | set(plan["boutiques"])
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


def _arene(R, G, quoi):
    """The arena of a boss (outremonde_salles.champion or seigneur, variant v, their entry « cristal »), laid as the catalogue lays
    it, in the region's crystal; False, all as before, if it does not fit. A boss room is chosen by the plan, not drawn: the
    rules of the draw (how many of a type, how far apart) do not judge it here."""
    import outremonde_salles as S
    L, K = G.L, G.K
    kind, v = quoi
    objets, evenements = L.data["objects"], L.data["events"]
    n0, e0 = len(objets), len(evenements)
    avant = copy.deepcopy((L._next, L._ev, R.__dict__)), random.getstate()
    outils = K.ROCK, K.BRANCH, K.essai
    K.ROCK, K.BRANCH, K.essai = ROCHE, CORNICHE, quoi
    K.interdit = lambda R_, f: None  # (the instance's, over the method: for this room only)
    random.seed("outremonde cristal boss %s %s %d" % (R.id, kind, v))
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
        if os.environ.get("OM_CRISTAL_BOSS"):  # (what keeps a boss out of a room, when asked)
            print("cristal : %s %d refusé dans %s : %s" % (kind, v, R.id, e))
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
            o["props"]["music"] = "music/monolithe_boss.ogg"  # Le Prisme's: the music of the Cavernes' bosses
    return True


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
    """Ledges of crystal one over the other up to row `haut`, each within reach of one below (the floor first)."""
    L = G.L
    below, made = [(R.X0, R.x1)], []
    y = R.F - spacing
    premier = True
    while y >= haut:
        level = []
        for dy in ((0, 1, 2, 3) if premier else (0,)):
            yy = y - dy
            for _ in range(rng.randint(2, 4)):
                w = rng.randint(5, 9)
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
    R.cristal_sols.append((x0, x1, y))


def _niche(R, rect, forme):
    """What only a form reaches: the proof of access leaves it aside (outremonde_preuve.py, « forme_seule »)."""
    x0, y0, x1, y1 = rect
    R.forme_seule.append({"forme": forme, "rect": [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T]})


def _preuve(R, G, nom, but, pouvoirs=(), ouvert=None):
    """A run the solver must find, from each passage of the room to `but` (an id or (x, y) in tiles). `ouvert`: the id of
    a crystal in the way, gone for the run (the solver breaks none: tests/test_crystals.cpp proves they break)."""
    R.noms = G.K.passages(R)
    for p in sorted(R.noms):
        G.K.preuve(R, "%s depuis %s" % (nom, p), p, but, pouvoirs=pouvoirs,
                   remplace=[(ouvert, {"type": "decor"})] if ouvert else ())


def _place(R, w, h=6, marge=3, rng=None):
    """Floor columns [x, x + w) free `h` tiles up and `marge` beside: the one nearest the middle, or drawn."""
    xs = [x for x in range(R.X0 + 2, R.x1 - w - 2) if R.free(x - marge, R.F - h, x + w + marge, R.F)]
    if not xs:
        return None
    mid = (R.X0 + R.x1) / 2
    return rng.choice(xs) if rng else min(xs, key=lambda x: abs(x + w / 2 - mid))


def _laser_vertical(G, x, y_haut, n, on, off, phase):
    """A laser that falls from row y_haut, n tiles long, at column x (its emitter in the roof above it)."""
    return G.L.laser(x + 0.5, y_haut + 0.5, n, rotation=90, on=on, off=off, warn=0.6, phase=phase)


# ------------------------------------------------------------------------------------------------------- the kinds
def _druses(R, G, rng):
    L, F = G.L, R.F
    for a, b in _travees(R, 10, 12):
        x = a + rng.randint(2, 4)
        while True:
            w = rng.randint(5, 10)
            if x + w > b - 3:
                break
            h = rng.choice((2, 2, 3))
            L.solid(x, F - h, x + w, F, ROCHE)
            R.take(x - 1, F - h - 4, x + w + 1, F)
            _sol(R, x, x + w, F - h)
            top = F - h
            if w >= 8 and rng.random() < 0.5:  # a second step on the widest
                L.solid(x + 2, F - h - 3, x + w - 2, F - h, ROCHE)
                top = F - h - 3
                _sol(R, x + 2, x + w - 2, top)
                G.shards_over(x + 2, x + w - 2, top - 1.5, 3)
            elif rng.random() < 0.6:
                G.shards_over(x + 1, x + w - 1, top - 1.5, 2)
            x += w + rng.randint(5, 9)


def _prismes(R, G, rng):
    """Pillars of crystal crowned by a ledge; between two capitals a laser that beats over shards. Under it the floor is
    free (the beam is 5 tiles up at least)."""
    L, F = G.L, R.F
    for a, b in _travees(R, 16, 22):
        x = a + rng.randint(3, 5)
        prev = None
        while x + 2 <= b - 3:
            h = rng.randint(7, min(11, F - R.Y0 - 8))
            if not R.free(x - 3, F - h - 4, x + 5, F):
                x += 4
                prev = None
                continue
            L.solid(x, F - h, x + 2, F, ROCHE)
            L.oneway(x - 2, x + 4, F - h, CORNICHE)  # its capital, to stand on
            R.take(x - 3, F - h - 4, x + 5, F)
            _sol(R, x - 2, x + 4, F - h)
            L.light(x + 1, F - h - 1, QUARTZ, 70, 0.12)
            if prev is not None:
                px, ph = prev
                y = F - min(h, ph) + 1  # just under the lower capital: a beam from pillar to pillar
                if F - y >= 5 and x - (px + 2) >= 4:
                    L.laser(px + 2 + 0.5, y + 0.5, x - (px + 2) - 1, rotation=0, on=1.2, off=1.6, warn=0.6,
                            phase=round(rng.uniform(0, 2.8), 2))
                    L.shards_line(px + 3, y + 0.5, x - 1, y + 0.5, max(2, (x - px - 3) // 3))
            prev = (x, h)
            x += rng.randint(9, 13)


def _alcove(R, G, x, lasers=False, phase=0.0):
    """An alcove on the floor at column x, shut by a barrier of plasma (the Téléportation crosses it): its roof, its back
    wall, shards inside; with `lasers`, a laser that beats in front of the barrier and another inside. Rend le premier
    éclat (une preuve y va)."""
    L, F = G.L, R.F
    w = 8 if lasers else 6  # inside
    L.solid(x, F - 6, x + w + 2, F - 5, ROCHE)  # the roof
    L.solid(x + w + 1, F - 5, x + w + 2, F, ROCHE)  # its back wall
    L.obj("power_gate", [x * T, (F - 5) * T, T, 5 * T], "gameplay", {"power": "teleport"})
    first = L.shard(x + w - 0.5, F - 1.5)
    L.shards_line(x + w - 2.5, F - 1.5, x + w - 1.5, F - 1.5, 2)
    L.light(x + w / 2 + 1, F - 3, PLASMA, 60, 0.12)
    if lasers:
        _laser_vertical(G, x - 3, F - 6, 6, 1.0, 1.4, phase)        # in front: from a short lintel down to the floor
        L.solid(x - 4, F - 7, x - 1, F - 6, ROCHE)
        _laser_vertical(G, x + 3, F - 5, 5, 1.0, 1.4, phase + 1.2)  # inside, the other beat
    R.take(x - (6 if lasers else 1), F - 9, x + w + 3, F)
    _sol(R, x, x + w + 2, F - 6)
    return first


def _barrieres(R, G, rng, lecon=False):
    L, F = G.L, R.F
    faits, portes = [], []
    for k, lasers in enumerate((False, True) if lecon else (rng.random() < 0.5,)):
        w = 16 if lasers else 9
        x = _place(R, w, 10, 3, None if lecon else rng)
        if x is None:
            break
        portes.append(x + (6 if lasers else 1))
        faits.append((_alcove(R, G, portes[-1], lasers, round(rng.uniform(0, 1.0), 2)), lasers))
    if lecon and portes:
        L.sign(portes[0] - 0.5, F, LECON)  # in front of the first barrier (its place is kept: _alcove)
    _druses(R, G, rng)
    return faits


def _geode(R, G, rng, petite=False):
    """A hollow geode on the floor: its shell of crystal, its way in a grate only the Ombre slips through; `petite`: a nook
    of the kind in a room of another kind (nothing else around it)."""
    L, F = G.L, R.F
    w, h = (8, 6) if petite else (12, 7)
    x = _place(R, w, h + 3, 2, rng)
    if x is None:
        return None if petite else _druses(R, G, rng)
    s = rng.choice((1, -1))  # the side of its way in
    L.solid(x, F - h, x + w, F - h + 2, ROCHE)  # the vault
    mur = x if s > 0 else x + w - 1
    autre = x + w - 1 if s > 0 else x
    L.solid(mur, F - h + 2, mur + 1, F - 3, ROCHE)
    L.solid(autre, F - h + 2, autre + 1, F, ROCHE)
    L.obj("om_grille", [mur * T, (F - 3) * T, T, 3 * T], "gameplay")
    i0, i1 = x + 1, x + w - 1
    L.shards_line(i0 + 1, F - 1.5, i1 - 1, F - 1.5, 4)
    L.light((i0 + i1) / 2, F - h - 2, AMETHYSTE, 60, 0.12)  # over the vault: in a light's core the Ombre melts
    L.secret(i0, F - h + 2, i1, F, "Une géode : seule l'Ombre se glisse par sa grille.")
    _niche(R, (i0, F - h + 2, i1, F), "ombre")
    R.take(x - 2, F - h - 3, x + w + 2, F)
    _sol(R, x, x + w, F - h)
    if not petite:
        _druses(R, G, rng)


def _eboulis(R, G, rng):
    """A stair of quartz slabs that give way, up to a high ledge with shards."""
    L, F = G.L, R.F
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
        L.light(lx + 3, F - 17, QUARTZ, 80, 0.12)
        R.take(x - 2, F - 17, x + 22, F)
        _sol(R, lx, lx + 6, F - 15)
    _druses(R, G, rng)


def _rideaux(R, G, rng, made):
    """Under the vault, between the ledges already laid, lasers that fall in turn (never down to the floor)."""
    L = G.L
    n = 0
    for x0, x1, y in sorted(made, key=lambda m: m[2]):
        if n >= 3 or y - R.Y0 < 9:
            continue
        cx = x1 + 2
        if cx + 1 >= R.x1 - 2 or not R.free(cx - 1, y - 6, cx + 2, y + 1):
            continue
        L.solid(cx - 1, y - 7, cx + 2, y - 6, ROCHE)  # its lintel
        _laser_vertical(G, cx, y - 6, 6, 1.1, 1.3, round(0.8 * n, 2))
        G.shards_over(cx - 0.5, cx + 1.5, y - 3, 2)
        R.take(cx - 1, y - 7, cx + 2, y + 1)
        n += 1
    return n


GENRE = {"prismes": _prismes, "barrieres": _barrieres, "geode": _geode, "druses": _druses, "eboulis": _eboulis}


# ----------------------------------------------------------------------------------------------- what the plan lays
def _tablette(R, G, power, text):
    L, F = G.L, R.F
    x = _place(R, 12, 9, 2)
    assert x is not None, "%s : pas de place pour la tablette" % R.id
    L.solid(x + 3, F - 2, x + 9, F, ROCHE)
    t = L.power(x + 6, F - 3.5, power, text)
    L.light(x + 6, F - 5, PLASMA, 150, 0.14)
    R.take(x - 1, F - 9, x + 13, F)
    _sol(R, x + 3, x + 9, F - 2)
    return t


def _coffre(R, G, butin):
    L, F = G.L, R.F
    x = _place(R, 4, 5, 3)
    assert x is not None, "%s : pas de place pour le coffre" % R.id
    c = L.obj("om_coffre", [x * T + 16, F * T - 32, 32, 32], props={"sorte": "bois", "butin": butin})
    L.light(x + 2, F - 2, QUARTZ, 60, 0.1)
    R.take(x - 1, F - 5, x + 5, F)
    return c


def _cache(R, G, x, sorte, force):
    """Simulation 52: a nook on the floor at column x, sealed by a crystal (« crystal_block »: `force` blows; « crystal_melt »:
    `force` shots of fire): its roof, its back wall; inside, 6 columns from x + 2. Rend l'id du cristal."""
    L, F = G.L, R.F
    L.solid(x, F - 6, x + 9, F - 5, ROCHE)  # the roof, over the crystal too
    L.solid(x + 8, F - 5, x + 9, F, ROCHE)  # its back wall
    cle = {"crystal_block": "hits", "crystal_melt": "heat", "crystal_regrow": "regrow"}[sorte]
    c = L.obj(sorte, [x * T, (F - 5) * T, 2 * T, 5 * T], "gameplay", {cle: force})
    L.light(x + 5, F - 3, {"crystal_block": QUARTZ, "crystal_melt": "#ff9a50", "crystal_regrow": "#8cffd2"}[sorte], 60, 0.12)
    R.take(x - 1, F - 9, x + 10, F)
    _sol(R, x, x + 9, F - 6)
    return c


def _resistante(R, G, rng):
    """A nook of shards sealed by a resistant crystal (3 to 5 blows). Rend (le premier éclat, le cristal)."""
    x = _place(R, 9, 10, 3, rng)
    if x is None:
        return None
    c = _cache(R, G, x, "crystal_block", rng.choice((3, 4, 5)))
    first = G.L.shard(x + 6.5, R.F - 1.5)
    G.L.shards_line(x + 3, R.F - 1.5, x + 5, R.F - 1.5, 3)
    return first, c


def _repoussante(R, G, rng):
    """A nook of shards sealed by a regrowing crystal (it grows back after 3 to 5 s). Rend (le premier éclat, le cristal)."""
    x = _place(R, 9, 10, 3, rng)
    if x is None:
        return None
    c = _cache(R, G, x, "crystal_regrow", rng.choice((3.0, 4.0, 5.0)))
    first = G.L.shard(x + 6.5, R.F - 1.5)
    G.L.shards_line(x + 3, R.F - 1.5, x + 5, R.F - 1.5, 3)
    return first, c


def _chants(R, G, rng):
    """Three chiming crystals hanging from lintels, their orders shuffled (their notches tell them), and an energy door they
    open in front of a nook of shards. Rend (le premier éclat, la porte, [(x, y) sous chaque cristal]), ou None."""
    L, F = G.L, R.F
    x = _place(R, 26, 10, 2, rng)
    if x is None:
        return None
    rangs = [1, 2, 3]
    rng.shuffle(rangs)
    porte_x = x + 17
    L.solid(porte_x, F - 6, porte_x + 9, F - 5, ROCHE)  # the nook: its roof and back wall
    L.solid(porte_x + 8, F - 5, porte_x + 9, F, ROCHE)
    porte = L.obj("door", [porte_x * T, (F - 5) * T, 16, 5 * T], "gameplay")
    first = L.shard(porte_x + 6.5, F - 1.5)
    L.shards_line(porte_x + 3, F - 1.5, porte_x + 5, F - 1.5, 3)
    L.light(porte_x + 5, F - 3, AMETHYSTE, 60, 0.12)
    groupe = "chant_" + R.id
    sous = []
    for k, rang in enumerate(rangs):
        cx = x + 4 + 5 * k  # its middle column
        L.solid(cx - 1, F - 5, cx + 2, F - 4, ROCHE)  # the lintel it hangs from
        L.obj("crystal_chime", [cx * T + 4, F * T - 56, 24, 40], "gameplay", {"group": groupe, "order": rang, "targets": porte})
        L.light(cx + 0.5, F - 3, "#a0a8ff", 50, 0.12)
        sous.append((cx + 0.5, F))
    L.sign(x + 1, F, CHANTS)
    R.take(x - 1, F - 9, x + 27, F)
    _sol(R, porte_x, porte_x + 9, F - 6)
    for k in range(3):
        _sol(R, x + 3 + 5 * k, x + 6 + 5 * k, F - 5)
    return first, porte, sous


def _coffre_scelle(R, G, butin):
    """The second chest, behind a big resistant crystal (5 blows). Rend (le coffre, le cristal)."""
    x = _place(R, 9, 10, 3)
    assert x is not None, "%s : pas de place pour le coffre scellé" % R.id
    c = _cache(R, G, x, "crystal_block", 5)
    return G.L.obj("om_coffre", [(x + 4) * T, R.F * T - 32, 32, 32], props={"sorte": "bois", "butin": butin}), c


def _fonderie(R, G, butin):
    """The third chest, behind a melting crystal; 12 columns of bare floor before it, a Scorielle waiting there (tame it,
    ride it, spit fire on the crystal: it melts after 3 shots). Rend (le coffre, le cristal, (x, y) de la Scorielle), ou
    None si la salle n'a pas la place (le coffre est alors posé seul)."""
    L, F = G.L, R.F
    for x in range(R.X0 + 3, R.x1 - 25):
        sx = x + 5  # the Scorielle, 13 columns before the crystal: in reach of its spit (15 tiles)
        if R.free(x - 2, F - 10, x + 24, F) and (R.balise is None or abs(sx - R.balise) >= 2 + 18):
            break
    else:
        return None
    c = _cache(R, G, x + 14, "crystal_melt", 3)
    chest = L.obj("om_coffre", [(x + 18) * T, F * T - 32, 32, 32], props={"sorte": "bois", "butin": butin})
    L.enemy("scorielle", sx + 0.5, F, patrol_tiles=2)
    L.sign(x + 1, F, FONTE)
    R.take(x - 2, F - 10, x + 14, F)  # the bare floor between them: nothing in the way of its spit
    G.K.calme(R, x - 2, F - 10, x + 14, F)
    return chest, c, (sx + 0.5, F)


def _boutique(R, G):
    """800 salles par région: Lumen's stall (« epicerie », as at the Seuil), on bare floor; rend son id, ou None si la salle
    n'a pas la place (elle reste une salle ordinaire)."""
    L, F = G.L, R.F
    x = _place(R, 8, 7, 2)
    if x is None:
        return None
    m = L.obj("om_marchand", [(x + 1) * T + 16, F * T - 72, 96, 72], props={"boutique": "epicerie"})
    L.light(x + 4, F - 5, QUARTZ, 90, 0.12)
    R.take(x - 1, F - 7, x + 9, F)
    G.K.calme(R, x - 1, F - 7, x + 9, F)
    return m


def _cle(R, G):
    L, F = G.L, R.F
    x = _place(R, 3, 5, 2)
    assert x is not None, "%s : pas de place pour la clé" % R.id
    k = L.obj("om_objet", [x * T + 24, F * T - 28, 16, 16], props={"objet": "clebronze", "n": 1})
    R.take(x - 1, F - 5, x + 4, F)
    return k


def _ambiance(R, G, rng):
    L = G.L
    L.emitter(R.X0, R.Y0, R.x1, R.F, "star_motes", 0.6)
    for i in range(R.cases[0] * R.cases[1] + 1):
        L.light(rng.uniform(R.X0 + 6, R.x1 - 6), rng.uniform(R.Y0 + 6, R.F - 8), (QUARTZ, AMETHYSTE)[i % 2], 130, 0.12)


def batir(R, G):
    R.cristal_sols, R.forme_seule = [], []
    plan = _plan(G)
    rng = _rng(R)
    _ambiance(R, G, rng)
    # What the plan puts here first: its place is kept before the rest is drawn.
    gardes, scelles = [], []  # scelles: (what, the crystal in front of it)
    fonte = chants = None
    if R.id in plan["coffres"]:
        butin = BOIS[plan["coffres"].index(R.id) % len(BOIS)]
        if R.id == plan["fonte"]:
            fonte = _fonderie(R, G, butin)
        if fonte:
            scelles.append((fonte[0], fonte[1]))
        elif R.id == plan["scelle"]:
            scelles.append(_coffre_scelle(R, G, butin))
        else:
            gardes.append(_coffre(R, G, butin))
    if R.id in plan["cles"]:
        gardes.append(_cle(R, G))
    if R.id == plan["teleport"]:
        gardes.append(_tablette(R, G, "teleport", TELEPORT))
    if R.id in plan["boutiques"]:
        gardes.append(_boutique(R, G))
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
                print("cristal : %s %d dans %s (%d/%d)" % (quoi[0], quoi[1], R.id, len(_ou), len(BOSS)))
                return
    if R.id == plan["chemin"][0]:  # the entry: a halte, a few shards, nothing in the way
        _genre[R.id] = "entree"
        _druses(R, G, rng)
        for x0, x1, y in _etages(R, G, rng, R.F - 20)[:3]:
            G.shards_over(x0, x1, y - 1.5, 2)
        return
    alcoves = []
    if R.id == plan["teleport"]:  # its lesson: a barrier, then a barrier between two lasers that beat
        _genre[R.id] = "barrieres"
        alcoves = _barrieres(R, G, rng, lecon=True)
    else:
        voisins = {_genre.get(n) for n in G.way.get(R.id, ())}
        choix = [g for g in GENRES if g not in voisins] or list(GENRES)
        genre = choix[rng.randrange(len(choix))]
        _genre[R.id] = genre
        if genre not in ("geode", "barrieres") and rng.random() < 0.3:  # now and then a nook of the Ombre, first
            _geode(R, G, rng, petite=True)
        tirage = _rng(R, "cristaux")  # its own draws: the rest of the room is drawn as before
        if genre in ("prismes", "druses", "eboulis") and not fonte and rng.random() < 0.45:  # simulation 52
            cache = _resistante(R, G, rng)
            if cache:
                scelles.append(cache)
        elif genre in ("druses", "eboulis", "rideaux") and not fonte and tirage.random() < 0.4:  # the regrowing crystal
            cache = _repoussante(R, G, tirage)
            if cache:
                scelles.append(cache)
        if genre in ("druses", "rideaux", "prismes") and not fonte and tirage.random() < 0.3:  # the chimes
            chants = _chants(R, G, tirage)
        if genre == "barrieres":
            alcoves = _barrieres(R, G, rng)
        elif genre != "rideaux":
            GENRE[genre](R, G, rng)
        else:
            _druses(R, G, rng)
    # Upward: ledges of crystal, shards on some.
    made = _etages(R, G, rng, R.Y0 + 7)
    if _genre[R.id] == "rideaux" and not _rideaux(R, G, rng, made):
        _genre[R.id] = "druses"
    for x0, x1, y in rng.sample(made, min(len(made), 2 + R.cases[1])):
        G.shards_over(x0, x1, y - 1.5, 2)
        _sol(R, x0, x1, y)
    for i in gardes:
        if i:
            _preuve(R, G, "le trésor", i)
    for i, c in scelles:  # behind a crystal: once it is broken (or melted)
        _preuve(R, G, "le trésor scellé", i, ouvert=c)
    if chants:  # each chime can be reached, and the nook once the door is open
        for k, sous in enumerate(chants[2]):
            _preuve(R, G, "le cristal chantant %d" % (k + 1), sous)
        _preuve(R, G, "la niche des cristaux chantants", chants[0], ouvert=chants[1])
    if fonte:  # the Scorielle can be reached, to tame it
        _preuve(R, G, "la Scorielle", fonte[2])
    for i, lasers in alcoves:  # behind a barrier: with the Téléportation
        _preuve(R, G, "l'alcôve%s" % (" aux lasers" if lasers else ""), i, pouvoirs=("teleport",))


# ------------------------------------------------------------------------------------------------------- creatures
SOL = ("refletin", "geodine", "clignotin", "ricochelle")
AIR = ("prismouche", "plasmide")


def peupler(R, G, m):
    """3 to 10 creatures by the room's size, by draws of their own (nothing else moves): on the floor, on the tops of the
    druses and the capitals (the Lentillard, rooted; the Drusard on the widest), and in the air."""
    if (R.fiche or {}).get("type") in ("champion", "seigneur"):  # 1er janvier: the boss is alone in its arena
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde cristal peuple " + R.id)
    veut = {1: 3, 2: 5, 3: 7}.get(R.cases[0] * R.cases[1], 9) + rng.randint(0, 1)
    box = [R.x0 * T, R.y0 * T, R.x1 * T, R.y1 * T]
    ici = [o for o in L.data["objects"] if box[0] <= o["rect"][0] + o["rect"][2] / 2 < box[2] and box[1] <= o["rect"][1] + o["rect"][3] / 2 < box[3]]
    durs = [o["rect"] for o in ici if o["type"] in ("solid", "door", "om_coffre", "om_objet", "power_unlock", "om_grille", "power_gate",
                                                     "pipe", "sign", "checkpoint", "crumble_platform", "lever", "laser",
                                                     "crystal_block", "crystal_melt", "crystal_regrow", "crystal_chime", "door")]
    calmes = [tuple(c) for c in R.calmes]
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

    sols = [s for s in getattr(R, "cristal_sols", []) if s[1] - s[0] >= 4]
    lentilles, lourds = 0, 0  # the Lentillard, rooted on a top: two a room at most; the Drusard: one, on a wide top
    for x0, x1, y in rng.sample(sols, len(sols)):
        if len(poses) >= veut * 2 // 3:
            break
        if lourds < 1 and x1 - x0 >= 8 and rng.random() < 0.3:
            kind = "drusard"
        elif lentilles < 2 and rng.random() < 0.25:
            kind = "lentillard"
        else:
            kind = rng.choice(SOL[:3])
        if pose(kind, (x0 + x1) / 2, y, 0 if kind == "lentillard" else max(0, (x1 - x0) // 2 - 2)):
            lentilles += kind == "lentillard"
            lourds += kind == "drusard"
    spots = G.floor_spots(R, 3)
    for x in rng.sample(spots, len(spots)):
        if len(poses) >= veut - max(1, veut // 4):
            break
        pose(rng.choice(SOL), x + 1.5, F, rng.randint(2, 5))
    air = [(x, y) for x in range(R.X0 + 10, R.x1 - 10, 5) for y in range(R.Y0 + 6, F - 8, 5) if R.free(x - 1, y - 2, x + 2, y + 1)]
    for x, y in rng.sample(air, len(air)):
        if len(poses) >= veut:
            break
        pose(rng.choice(AIR), x, y, 3)
    return len(poses) + seconde_vague(R, G, libre, poses, sols, air)


# 1er janvier, the second wave (tools/contentgen/outremonde_cristal_creatures.py): twelve creatures more, and the rare ones of
# the first (the Drusard, the Ricochelle) more often. Their own draws, on the places the first wave left free: nothing laid
# before moves. The heavy ones (the Stalagmard, the Miroiton) on the floor or a wide top only.
SOL2 = ("quartzelle", "tailleroc", "lamelle", "amethis", "irisard", "quartzelle", "lamelle", "ricochelle")
LOURDS2 = ("stalagmard", "miroiton", "drusard")
HAUT2 = ("amethis", "irisard", "tailleroc", "quartzelle")  # on the tops of the druses and the capitals
AIR2 = ("scintille", "luminelle", "facettin", "plasmeduse", "givrelle", "scintille", "facettin", "plasmeduse")


def seconde_vague(R, G, libre, poses, sols, air):
    """2 to 4 creatures more by the room's size, on the places still free; returns how many. None in a room something was
    hosting a hidden room delivered: its door keeps the ground free before it (a recoin minds no creature)."""
    if R.id in _hotes():
        return 0
    L, F = G.L, R.F
    rng = random.Random("outremonde cristal seconde vague " + R.id)
    veut = {1: 2, 2: 3, 3: 3}.get(R.cases[0] * R.cases[1], 4) + rng.randint(0, 1)
    n, lourds = 0, 0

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
        if n >= veut * 2 // 3:
            break
        if y < F and rng.random() < 0.5:
            if lourds < 1 and x1 - x0 >= 9 and rng.random() < 0.3:
                lourds += pose(rng.choice(LOURDS2), (x0 + x1) / 2, y, max(0, (x1 - x0) // 2 - 3))
            else:
                pose(rng.choice(HAUT2), (x0 + x1) / 2, y, max(0, (x1 - x0) // 2 - 2))
    spots = G.floor_spots(R, 3)
    for x in rng.sample(spots, len(spots)):
        if n >= veut - 1:
            break
        if lourds < 1 and rng.random() < 0.25:
            lourds += pose(rng.choice(LOURDS2), x + 1.5, F, rng.randint(2, 4))
        else:
            pose(rng.choice(SOL2), x + 1.5, F, rng.randint(2, 5))
    for x, y in rng.sample(air, len(air)):
        if n >= veut:
            break
        pose(rng.choice(AIR2), x, y, 3)
    return n


# ------------------------------------------------------------------------------------------------------------- the den
def antre(R, G):
    """Le Prisme in the whole room (two cells): a floor of crystal, a pillar of quartz at each end to keep off its beams,
    three rows of ledges offset by half a pitch to keep off its rain of shards; a crystal heart on the door's landing once
    it is beaten."""
    L, F = G.L, R.F
    G.reserve_links(R)
    side, sol = R.doors[0]
    entry_w = side == "w"
    step = 1 if entry_w else -1
    near = R.X0 if entry_w else R.x1
    far = R.x1 if entry_w else R.X0
    door = L.door(near - (2 if entry_w else 0), sol - G.DOOR_H, G.DOOR_H, open_=True)
    hx = far - step * 30  # where it waits
    boss = L.enemy("le_prisme", hx, F, patrol_tiles=12, face_left=entry_w, dormant=True, boss=True)
    R.take(hx - 10, F - 8, hx + 10, F)
    # A pillar of quartz near the far wall, behind it: a shelter from the beam that sweeps.
    px = R.x1 - 10 if entry_w else R.X0 + 8
    L.solid(px, F - 5, px + 2, F, ROCHE)
    L.oneway(px - 2, px + 4, F - 5, CORNICHE)
    R.take(px - 3, F - 9, px + 5, F)
    # Three rows of ledges over the floor, offset by half a pitch: a jump from the floor, a jump from the one below.
    x0, x1 = (R.X0 + 12, R.x1 - 14) if entry_w else (R.X0 + 14, R.x1 - 12)
    for k, y in enumerate((F - 4, F - 8, F - 12)):
        for x in range(x0 + (k % 2) * 7, x1 - 6, 14):
            if R.free(x - 1, y - 3, x + 7, y + 1):
                L.oneway(x, x + 6, y, CORNICHE)
                R.take(x - 1, y - 3, x + 7, y + 1)
    L.combat(R.X0, R.Y0, R.x1, R.F, doors=door, waves=boss, lock=False, music="music/monolithe_boss.ogg")
    L.data["objects"][-1]["props"]["announce"] = False
    heart = L.heart(near + step * 5.5 - (0 if entry_w else 1), sol - 2.5)
    L.data["objects"][-1]["props"]["hidden"] = True  # its to give, on the door's landing: taken on the way out
    # Its gift (outremonde_tablettes.py, « donne » : la clé du Cœur), beside the heart, hidden until it is beaten: the lock
    # of the Cœur de l'Outremonde opens to it (om_serrure, outremonde_coeur.py).
    cle = L.obj("om_objet", [(near + step * 4.5) * T - 8, sol * T - 28, 16, 16], props={"objet": "clecoeur", "n": 1, "hidden": True})
    L.orb("health_orb", near + step * 3, sol - 1.5)
    L.event(boss, "bossDefeated", [{"type": "spawn", "target": heart}, {"type": "spawn", "target": cle}, {"type": "hint", "params": {
        "text": "Le Prisme se brise en mille éclats. La lumière qu'il gardait est libre ; le cœur de cristal est à toi, et la "
                "clé du Cœur qu'il cachait : elle ouvre le Cœur de l'Outremonde.", "duration": 5.5}}])
    for i in range(12):
        L.light(R.X0 + 6 + i * 11, R.Y0 + 6 + (i % 3) * 9, (QUARTZ, AMETHYSTE, PLASMA)[i % 3], 120, 0.15)
    L.emitter(R.X0, R.Y0, R.x1, R.F, "star_motes", 1.2)
