"""2.243 : les recoins qu'une forme seule atteint (Mini, Foreuse, Boule, Géante, Poisson, Ressort, Ombre, Hélicoptère),
dans toutes les salles ordinaires de toutes les régions, et un secret dans le secret dans les salles cachées.

outremonde.py appelle poser(G) une fois, quand tout le reste est posé (les salles, les coffres, les passages des formes,
les créatures, les embuscades, la passe Garnir) : ce qui est posé ici vient après tout, rien d'autre ne bouge. Seulement
des ajouts, avec des ids nouveaux ; leurs éclats prennent le nom de leur place, comme les autres (« fragment_x_y »).

Un recoin est un coffret de pierre posé sur un sol de la salle : un toit, deux murs, l'intérieur (2 ou 3 tuiles de haut)
où attend la récompense (des éclats ; un cœur de cristal de temps en temps). Ce qui ferme l'un de ses murs, au pied, est
ce que seule sa forme passe :

* mini     — une fissure ou un tuyau d'une tuile (« crevice ») : le trou trop petit pour Nova ;
* foreuse  — un mur de terre meuble (« soft_earth ») qu'elle creuse ;
* boule    — un battant (« om_battant ») qu'une Boule lancée pousse : devant lui, sa rigole (« om_gouttiere », une
             pente qui descend vers lui) et le sol plat où elle prend son élan ;
* geante   — un mur fêlé (« cracked_wall ») que son poids brise (jamais près d'une bombe, qui le briserait aussi) ;
* ombre    — une grille (« om_grille ») où elle se glisse ;
* helico   — un nuage de poussière (« om_poussiere ») que son rotor souffle : le puits d'air, un coffret haut ;
* poisson  — une cuve d'eau tenue par ses murs, un courant qui repousse qui n'est pas le Poisson hors du fond ;
* ressort  — pas de coffret : une dalle en l'air, plus haut que ce qu'atteint Nova et loin de tout mur, que le
             méga-rebond seul atteint.

Une salle ordinaire (« salle », sans type du catalogue : les épreuves des salles typées restent ce qu'elles sont) reçoit au
plus PAR_SALLE recoins, de formes différentes, dans l'ordre que tire son nom. Une salle cachée (G.hidden) en reçoit un de
plus : un coffret plus long, coupé en deux par un second mur qu'une autre forme passe — le secret dans le secret, un cœur
de cristal au fond.

Seules les formes qu'un gardien du monde donne (metadata rooms[].forme, outremonde_formes.GARDIENS) reçoivent leurs
recoins : un passage qu'aucune forme gagnable n'ouvre serait une fausse promesse. Une forme qui arrive plus tard (les
Sables, la Forge…) reçoit les siens à sa livraison, dans les places restées libres ; ce qui est déjà posé ne bouge pas.
`--secrets-toutes` les pose toutes (pour essayer, jamais pour livrer).

Livré (`outremonde.py --freeze`), ce qui est posé est écrit dans LIVRES et posé de nouveau tel quel ensuite : un
générateur qui changerait de place ne déplace pas un recoin qu'une sauvegarde nomme. Si quelque chose ajouté depuis se
trouve sur un recoin livré, le générateur s'arrête.

Chaque recoin est un passage de metadata.outremonde.passages : {"forme", "kind", "mouth", "dir", "rect", "secret": 1}
(et "dans" : la forme du recoin qui le contient, pour le secret dans le secret). Les tests en partent
(tests/test_outremonde_formes.cpp pour Mini, tests/test_outremonde_secrets.cpp pour les autres) : Nova atteint la
bouche, rien de ce qui est derrière ; la forme prend tout.
"""
import copy
import json
import math
import os
import random
import sys

T = 16
FORMES = ("mini", "foreuse", "boule", "geante", "poisson", "ressort", "ombre", "helico")
PAR_SALLE = 3        # au plus, dans une salle ordinaire (une forme chacun)
MARGE_MUR = 5        # tuiles gardées libres le long des murs de la salle, devant ses portes
LIVRES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "outremonde_secrets_livres.txt")
# Ce qui ne gêne pas un coffret (ni ne s'y trouve) : le décor, les zones.
CALMES = ("decor", "light", "emitter", "camera_zone", "secret_area", "combat_zone", "music_zone", "dark_zone", "sign")
LEGERS = ("oneway", "health_orb", "energy_orb", "crumble_platform")
COEUR = 0.06         # la part des recoins ordinaires dont la récompense est un cœur de cristal (les autres : des éclats)

MESSAGES = {
    "mini": "Un recoin que seule Mini atteint !",
    "foreuse": "Un recoin que seule la Foreuse atteint !",
    "boule": "Un recoin que seule la Boule atteint !",
    "geante": "Un recoin que seule la Géante atteint !",
    "poisson": "Un recoin que seul le Poisson atteint !",
    "ressort": "Un recoin que seul le Ressort atteint !",
    "ombre": "Un recoin que seule l'Ombre atteint !",
    "helico": "Un puits d'air que seul l'Hélicoptère atteint !",
}
DANS = "Un secret dans le secret !"
LUMIERES = {"mini": "#c58cff", "foreuse": "#d9a066", "boule": "#f2c36b", "geante": "#ff8a5c", "poisson": "#59c8ff",
            "ressort": "#9dff6b", "ombre": "#8a7cff", "helico": "#bfe8ff"}


# -------------------------------------------------------------------------------------------------- the forms' shapes

def gabarit(forme):
    """(largeur intérieure, hauteur intérieure, hauteur de la porte, élan devant la porte, recul derrière) en tuiles."""
    return {
        "mini": (5, 2, 1, 3, 1),
        "foreuse": (6, 2, 2, 3, 1),
        "ombre": (6, 2, 2, 3, 1),
        "helico": (5, 3, 2, 3, 1),     # le puits d'air : plus haut, la porte de poussière au pied
        "geante": (6, 3, 3, 3, 1),     # elle mesure 44 px
        "boule": (6, 2, 1, 14, 1),     # sa rigole et son élan devant le battant
        "poisson": (7, 3, 3, 3, 1),
        "ressort": (5, 1, 0, 3, 3),    # la dalle (5 tuiles), en l'air
    }[forme]


RESSORT_HAUT = 12  # tuiles du sol au dessous de la dalle : au-delà du triple saut de Nova, sous le méga-rebond (210 px)


class Local:
    """Ce qu'il y a autour d'une salle, en tuiles : le terrain (solide), ce qui y est posé (pris), où vont les créatures."""

    def __init__(self, G, R, objets):
        self.x0, self.y0 = R.x0 - 2, R.y0 - 2
        self.W, self.H = R.x1 - R.x0 + 6, R.y1 - R.y0 + 6
        self.solid = bytearray(self.W * self.H)
        self.busy = bytearray(self.W * self.H)
        self.leger = bytearray(self.W * self.H)  # what Nova passes from below or takes (a branch, an orb): off the box alone
        self.bombes = []
        self.appuis = []  # the platforms that do not move: (x0, top, x1)
        self.betes = []  # the creatures (no guardian): never a box where one is born (one that walks into it turns back)
        self.R = R
        for o in objets:
            p = o.get("props", {})
            x0, y0, x1, y1 = tuiles(o["rect"])
            if o["type"] == "solid":
                self.fill(self.solid if p.get("collision", True) else self.busy, x0, y0, x1, y1)
            elif o["type"] == "enemy" and not p.get("boss"):
                self.betes.append(o)
            elif o["type"] in LEGERS:
                self.fill(self.leger, x0, y0, x1, y1)
                if o["type"] == "oneway":
                    self.appuis.append((x0, y0, x1))
            elif o["type"] not in CALMES:
                self.fill(self.busy, x0 - 1, y0 - 1, x1 + 1, y1 + 1)
                if o["type"] == "bomb":
                    self.bombes.append(((x0 + x1) / 2, (y0 + y1) / 2))

    def fill(self, g, x0, y0, x1, y1, v=1):
        self.__dict__.get("_sommes", {}).pop(id(g), None)  # its table of sums is computed again at the next every
        x0, y0, x1, y1 = math.floor(x0), math.floor(y0), math.ceil(x1), math.ceil(y1)
        for y in range(max(self.y0, y0), min(self.y0 + self.H, y1)):
            a, b = max(self.x0, x0) - self.x0, min(self.x0 + self.W, x1) - self.x0
            if a < b:
                g[(y - self.y0) * self.W + a:(y - self.y0) * self.W + b] = bytes([v]) * (b - a)

    def every(self, g, x0, y0, x1, y1, v):
        if x0 < self.x0 or y0 < self.y0 or x1 > self.x0 + self.W or y1 > self.y0 + self.H or x0 >= x1 or y0 >= y1:
            return False
        # A table of sums by grid (its cells hold 0 or 1): « every cell v » is a test of the sum over the box, in O(1).
        # The same answer as a walk over its rows (the grids change only by fill, which drops the table).
        sommes = self.__dict__.setdefault("_sommes", {})
        t = sommes.get(id(g))
        if t is None:
            W1 = self.W + 1
            t = [0] * (W1 * (self.H + 1))
            for y in range(self.H):
                run, row, prev = 0, (y + 1) * W1, y * W1
                for x in range(self.W):
                    run += g[y * self.W + x]
                    t[row + x + 1] = t[prev + x + 1] + run
            sommes[id(g)] = t
        W1 = self.W + 1
        a, b, c, d = x0 - self.x0, y0 - self.y0, x1 - self.x0, y1 - self.y0
        n = t[d * W1 + c] - t[b * W1 + c] - t[d * W1 + a] + t[b * W1 + a]
        return n == 0 if v == 0 else n == (c - a) * (d - b)


def tuiles(r):
    x, y, w, h = r
    return int(x // T), int(y // T), int(-(-(x + w) // T)), int(-(-(y + h) // T))


def touche(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def mesures(forme, double=None):
    """(largeur intérieure, hauteur intérieure) du coffret ; `double` : la forme de son second mur."""
    iw, ih = gabarit(forme)[:2]
    if double:
        return 2 * iw + 1, max(ih, gabarit(double)[1])
    return iw, ih


def emprise(forme, x, F, porte_ouest, double=None):
    """La place que prend le recoin dont le coffret commence à la colonne x, au sol F : (x0, y0, x1, y1) en tuiles, son élan
    compris, et deux tuiles au-dessus de lui (Nova passe par-dessus)."""
    elan, recul = gabarit(forme)[3:]
    iw, ih = mesures(forme, double)
    bw = iw + 2
    if forme == "ressort":
        return x - elan, F - RESSORT_HAUT - 6, x + bw + recul, F
    a, b = (x - elan, x + bw + recul) if porte_ouest else (x - recul, x + bw + elan)
    return a, F - ih - 1 - 2, b, F


def libre(loc, forme, x, F, porte_ouest, double=None):
    x0, y0, x1, y1 = emprise(forme, x, F, porte_ouest, double)
    if not loc.every(loc.solid, x0, F, x1, F + 1, 1):          # un sol sous tout, l'élan compris
        return False
    if not loc.every(loc.solid, x0, y0, x1, F, 0) or not loc.every(loc.busy, x0, y0, x1, F, 0):
        return False
    if not loc.every(loc.leger, x0, y0 + 1, x1, F, 0):  # a branch over the box leaves a tile to walk on its roof
        return False
    if forme == "ressort":  # loin de tout mur : rien de solide à quatre tuiles de la dalle ni sous elle, jusqu'au sol
        if not loc.every(loc.solid, x0 - 4, y0 - 2, x1 + 4, F, 0):
            return False
    if forme == "geante" and any(abs(bx - (x0 + x1) / 2) < 16 and abs(by - F) < 12 for bx, by in loc.bombes):
        return False  # une bombe briserait le mur fêlé
    return True


# -------------------------------------------------------------------------------------------------------- laying

class Pose:
    """Ce qu'un recoin pose : ses objets (pour LIVRES), son passage."""

    def __init__(self, G):
        self.G, self.L = G, G.L
        self.n0 = len(G.L.data["objects"])

    def faits(self):
        return self.L.data["objects"][self.n0:]


def porte(L, forme, xd, F, dh, ih):
    """Ce qui ferme le coffret à la colonne xd : la porte de la forme, au pied du mur, et le mur au-dessus."""
    rect = [xd * T, (F - dh) * T, T, dh * T]
    if forme == "mini":
        L.obj("crevice", rect, "gameplay", {"style": "tuyau" if xd % 2 else "fissure"})
    elif forme == "foreuse":
        L.obj("soft_earth", rect, "gameplay")
    elif forme == "ombre":
        L.obj("om_grille", rect, "gameplay")
    elif forme == "helico":
        L.obj("om_poussiere", rect, "gameplay")
    elif forme == "geante":
        L.obj("cracked_wall", rect, "gameplay")
    elif forme == "boule":
        L.obj("om_battant", rect, "gameplay")
    elif forme == "poisson":
        dh = 0  # the tank's wall is whole: the water is reached from above
    if dh < ih:
        L.solid(xd, F - ih, xd + 1, F - dh, PIERRE, deco=False)


def recompense(L, G, xs, F, coeur):
    """Des éclats sur le sol de l'intérieur (colonnes xs), un cœur au fond."""
    if coeur:
        L.heart(xs[-1] + 0.5, F - 0.5)
        xs = xs[:-1]
    for x in xs:
        L.shard(x + 0.5, F - 0.5)


def coffret(G, forme, x, F, porte_ouest, coeur, interieure=None, coeur_dans=True):
    """Le coffret de `forme` à la colonne x (son mur ouest), au sol F. `interieure` : la forme du second mur (le secret dans
    le secret) — le coffret est deux fois plus long, ce mur au milieu. Rend les passages (le premier : l'extérieur)."""
    L = G.L
    dh = gabarit(forme)[2]
    iw = gabarit(forme)[0]
    way = 1 if porte_ouest else -1
    if forme == "ressort":
        return [dalle(G, x, F, coeur)]
    n, ih = mesures(forme, interieure)
    bw = n + 2
    xa, xb = x, x + bw - 1                  # its two walls
    xd, xback = (xa, xb) if porte_ouest else (xb, xa)
    if forme != "poisson":                  # the tank is open above
        L.solid(x, F - ih - 1, x + bw, F - ih, PIERRE, deco=False)  # the roof
    L.solid(xback, F - ih, xback + 1, F, PIERRE, deco=False)
    porte(L, forme, xd, F, dh, ih)
    inner = [c for c in range(xa + 1, xb)]  # the inside's columns
    if not porte_ouest:
        inner.reverse()                     # from the door to the back
    passages = []
    if forme == "poisson":
        passages.append(cuve(G, xa, xb, F, ih, porte_ouest, coeur))
        return passages
    if forme == "boule":
        rigole(G, xd, F, way)
    if interieure:
        mid = inner[iw]                     # the second wall
        idh = gabarit(interieure)[2]
        porte(L, interieure, mid, F, idh, ih)
        a, b = inner[:iw], inner[iw + 1:]
        recompense(L, G, a[1:-1:2], F, False)
        recompense(L, G, b[1::2] if coeur_dans else b[::2], F, coeur_dans)
        L.light((min(b) + max(b) + 1) / 2, F - 1, LUMIERES[interieure], 70, 0.2)
        L.secret(min(b), F - ih, max(b) + 1, F, DANS)
        passages.append(passage(forme, bouche(xd, way), F, way, (min(a), F - ih, max(a) + 1, F), x))
        passages.append(dict(passage(interieure, bouche(mid, way), F, way, (min(b), F - ih, max(b) + 1, F), x), dans=forme))
    else:
        recompense(L, G, inner[1:-1:2] if forme != "helico" else inner[1::2], F, coeur)
        passages.append(passage(forme, bouche(xd, way), F, way, (min(inner), F - ih, max(inner) + 1, F), x))
    L.light((min(inner) + max(inner) + 1) / 2, F - ih + 0.5, LUMIERES[forme], 80, 0.2)
    L.secret(min(inner), F - ih, max(inner) + 1, F, MESSAGES[forme])
    return passages


def rigole(G, xd, F, way):
    """La rigole de la Boule, devant le battant : au bout de l'élan une marche de deux tuiles (elle y saute : 40 px), puis
    une pente qui en descend vers lui (elle y prend de la vitesse), puis quatre tuiles de sol plat."""
    if way > 0:
        s0, x0, x1 = xd - 14, xd - 12, xd - 4
    else:
        s0, x0, x1 = xd + 13, xd + 5, xd + 13
    G.L.solid(s0, F - 2, s0 + 2, F, PIERRE, deco=False)
    G.L.obj("om_gouttiere", [x0 * T, (F - 2) * T, (x1 - x0) * T, 2 * T], "gameplay", {"style": "pente", "flip": way > 0})


def cuve(G, xa, xb, F, ih, porte_ouest, coeur):
    """Le Poisson : la cuve pleine d'eau (tenue par ses murs et le sol), ouverte en haut d'une tuile sous son toit, un
    courant au fond qui repousse vers le haut qui n'est pas le Poisson ; la récompense au fond, côté de son mur plein."""
    L = G.L
    L.liquid(xa + 1, xb, F - ih + 1, F, "water")
    inner = list(range(xa + 1, xb)) if porte_ouest else list(range(xb - 1, xa, -1))
    L.current(min(inner), F - ih + 1, max(inner) + 1, F, "up", 360)
    recompense(L, G, inner[2::2], F, coeur)
    way = 1 if porte_ouest else -1
    return passage("poisson", bouche(xa if porte_ouest else xb, way), F, way, (min(inner), F - ih + 1, max(inner) + 1, F), xa)


def dalle(G, x, F, coeur):
    """Le Ressort : une dalle de cinq tuiles, son dessous RESSORT_HAUT tuiles au-dessus du sol, la récompense dessus."""
    L = G.L
    y = F - RESSORT_HAUT
    L.solid(x, y, x + 5, y + 1, PIERRE, deco=False)
    recompense(L, G, [x + 1, x + 2, x + 3], y, coeur)
    L.light(x + 2.5, y - 1, LUMIERES["ressort"], 80, 0.2)
    L.secret(x, y - 3, x + 5, y, MESSAGES["ressort"])
    return passage("ressort", x - 1.5, F, 1, (x, y - 3, x + 5, y), x)


def bouche(xd, way):
    """Where Nova stands before the wall at column xd that she goes through `way`: her middle a tile and a half off its face."""
    return xd + 0.5 - way * 2.0


def passage(forme, mouth_x, floor, way, rect, x):
    x0, y0, x1, y1 = rect
    return {"forme": forme, "kind": KINDS[forme], "mouth": [mouth_x * T, floor * T], "dir": way,
            "rect": [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T], "secret": 1}


KINDS = {"mini": "cage", "foreuse": "terre", "boule": "battant", "geante": "fele", "poisson": "cuve", "ressort": "dalle",
         "ombre": "grille", "helico": "puits"}
PIERRE = "ruin_stone"


# ---------------------------------------------------------------------------------------------------------- choice

def offertes(G):
    """Les formes qu'un gardien du monde donne (ce qu'une partie peut gagner)."""
    import outremonde_formes
    f = {m.get("forme") for m in G.meta_rooms if m.get("forme")}
    f |= {v for k, v in outremonde_formes.GARDIENS.items() if k in G.rooms}
    if "--secrets-toutes" in sys.argv:
        f |= set(FORMES)
    return [x for x in FORMES if x in f]


def ordre(rid):
    """L'ordre des formes d'une salle, tiré de son nom seul."""
    rng = random.Random("outremonde secrets " + rid)
    o = list(FORMES)
    rng.shuffle(o)
    return o, rng


def sols(G, R):
    """Les rangées de sol de la salle à essayer : son sol ; une salle de la Mer de nuages (sans sol) : ses nuages, du bas
    vers le haut."""
    return list(range(R.F, R.Y0 + 8, -1))


def placer(G, R, loc, forme, rng, double=None, lot=1):
    """(x, F, porte à l'ouest) pour le recoin, ou None : sur le premier sol qui en a, une place tirée au hasard parmi celles
    qui conviennent."""
    bw = mesures(forme, double)[0] + 2 if forme != "ressort" else 5
    ouest = rng.random() < 0.5
    for F in sols(G, R):
        for porte_ouest in (ouest, not ouest):
            xs = [x for x in range(R.X0 + MARGE_MUR, R.x1 - MARGE_MUR - bw)
                  if libre(loc, forme, x, F, porte_ouest, double) and dans_salle(R, *emprise(forme, x, F, porte_ouest, double))]
            rng.shuffle(xs)
            for x in xs:
                plan = ecarter(loc, emprise(forme, x, F, porte_ouest, double))
                if plan is not None:
                    return x, F, porte_ouest, plan, None, None
    if forme in ("ressort", "poisson"):
        return None
    # The Boule cannot climb onto a slab at another height (its jump is low): its lot 2 perches as the first lot.
    haut = perche if lot == 1 or forme == "boule" else perche_haut
    return creuse(G, R, loc, forme, rng, double) or haut(G, R, loc, forme, rng, double)


def perche_haut(G, R, loc, forme, rng, double=None):
    """2.244 (lot 2) : perche, the slab at the platform's height or up to three tiles over it (a plain jump
    across the two tiles between them, kept clear); the high and empty part of a room (the Forge over its lava, the
    sky) gets its nooks. (x, F, porte à l'ouest, plan, (x0, x1) de la dalle) ou None."""
    bw = mesures(forme, double)[0] + 2
    elan = gabarit(forme)[3]
    appuis = [(a0, F, a1) for a0, F, a1 in loc.appuis
              if any((b0, G2, b1) != (a0, F, a1) and b0 - 5 <= a1 and a0 - 5 <= b1 and 0 <= G2 - F <= 5 for b0, G2, b1 in loc.appuis)]
    rng.shuffle(appuis)
    for a0, Fa, a1 in appuis:
        for dy in rng.sample((0, -1, -2, -3), 4):  # never under the platform: Nova does not walk off into it
            F = Fa + dy
            for porte_ouest in (True, False):
                x = a1 + 2 + elan if porte_ouest else a0 - 2 - elan - bw
                x0, y0, x1, _ = emprise(forme, x, F, porte_ouest, double)
                if not dans_salle(R, x0, y0, x1, F + 2):
                    continue
                if not loc.every(loc.solid, x0, y0, x1, F + 2, 0) or not loc.every(loc.busy, x0, y0, x1, F + 2, 0) \
                        or not loc.every(loc.leger, x0, y0, x1, F + 2, 0):
                    continue
                if not loc.every(loc.leger, x0, F + 2, x1, F + 7, 0) or not loc.every(loc.solid, x0, F + 2, x1, F + 7, 0) \
                        or not loc.every(loc.busy, x0, F + 2, x1, F + 7, 0):
                    continue
                g0, g1 = (a1, x0) if porte_ouest else (x1, a0)  # the gap Nova jumps across, clear over both heights
                if not loc.every(loc.solid, g0, min(F, Fa) - 3, g1, max(F, Fa), 0):
                    continue
                plan = ecarter(loc, (x0, y0, x1, F + 2))
                if plan is not None:
                    return x, F, porte_ouest, plan, (x0, x1), None
    return None


def perche(G, R, loc, forme, rng, double=None):
    """Le coffret en l'air, sur une dalle à lui, posée à deux tuiles d'une plateforme qui ne bouge pas (une branche, un nuage),
    à sa hauteur (Nova y saute), la porte du côté de cette plateforme ; rien dessous à cinq tuiles (il ne coupe pas la
    montée). La Mer de nuages, qui n'a pas de sol, n'a que ceux-là. (x, F, porte à l'ouest, plan, (x0, x1) de la dalle) ou None."""
    bw = mesures(forme, double)[0] + 2
    elan = gabarit(forme)[3]
    # A platform Nova jumps onto from another (at most five tiles across, as high or up to five lower): one that only a
    # mechanism of the sky reaches (a geyser, a gust) is no place for the door of a nook.
    appuis = [(a0, F, a1) for a0, F, a1 in loc.appuis
              if any((b0, G2, b1) != (a0, F, a1) and b0 - 5 <= a1 and a0 - 5 <= b1 and 0 <= G2 - F <= 5 for b0, G2, b1 in loc.appuis)]
    rng.shuffle(appuis)
    for a0, F, a1 in appuis:
        for porte_ouest in (True, False):
            x = a1 + 2 + elan if porte_ouest else a0 - 2 - elan - bw
            e = emprise(forme, x, F, porte_ouest, double)
            x0, y0, x1, _ = e
            if not dans_salle(R, x0, y0, x1, F + 2):
                continue
            if not loc.every(loc.solid, x0, y0, x1, F + 2, 0) or not loc.every(loc.busy, x0, y0, x1, F + 2, 0) \
                    or not loc.every(loc.leger, x0, y0, x1, F + 2, 0):
                continue
            # Nothing to jump from under it (it would cap the way up), and the room's floor far enough below.
            if not loc.every(loc.leger, x0, F + 2, x1, F + 7, 0) or not loc.every(loc.solid, x0, F + 2, x1, F + 7, 0) \
                    or not loc.every(loc.busy, x0, F + 2, x1, F + 7, 0):
                continue
            plan = ecarter(loc, (x0, y0, x1, F + 2))
            if plan is not None:
                return x, F, porte_ouest, plan, (x0, x1), None
    return None


def sous(loc, e):
    x0, y0, x1, y1 = e
    return [o for o in loc.betes if touche(o["rect"], [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T])]


def creuse(G, R, loc, forme, rng, double=None):
    """Dans la roche : un coffret creusé dans un massif de la salle (une salle cachée est une chambre dans la roche), la porte
    au ras de son sol, contre un sol libre où Nova se tient. (x, F, porte à l'ouest, [], None, rectangle creusé) ou None."""
    iw, ih = mesures(forme, double)
    bw = iw + 2
    elan = 2  # Nova's place before its door
    if forme == "boule":
        return None  # her run-up asks for a floor
    ouest = rng.random() < 0.5
    for F in sols(G, R):
        for porte_ouest in (ouest, not ouest):
            xs = []
            for x in range(R.X0 + 2, R.x1 - 2 - bw):
                r0, r1 = (x, x + bw + 1) if porte_ouest else (x - 1, x + bw)  # its rock, a column more at its back
                a0, a1 = (x - elan, x) if porte_ouest else (x + bw, x + bw + elan)  # where Nova stands in front of it
                if not dans_salle(R, min(r0, a0), F - ih - 2, max(r1, a1), F):
                    continue
                if not loc.every(loc.solid, r0, F - ih - 2, r1, F + 1, 1) or not loc.every(loc.busy, r0, F - ih - 2, r1, F, 0):
                    continue
                if not loc.every(loc.solid, a0, F - 3, a1, F, 0) or not loc.every(loc.solid, a0, F, a1, F + 1, 1) \
                        or not loc.every(loc.busy, a0, F - 3, a1, F, 0) or not loc.every(loc.leger, a0, F - 3, a1, F, 0):
                    continue
                if sous(loc, (a0, F - 3, a1, F)):
                    continue
                xs.append(x)
            if xs:
                x = rng.choice(xs)
                return x, F, porte_ouest, [], None, (x, F - ih - 1, x + bw, F)
    return None


def carve(L, x0, y0, x1, y1):
    """Vide [x0, x1) x [y0, y1) (tuiles) du terrain : chaque solide touché est coupé en quatre morceaux au plus, le premier
    sous son id et à sa place dans la liste (comme outremonde_formes.carve)."""
    for o in list(L.data["objects"]):
        if o["type"] != "solid" or not o.get("props", {}).get("collision", True):
            continue
        a, b, c, e = tuiles(o["rect"])
        if x1 <= a or x0 >= c or y1 <= b or y0 >= e:
            continue
        pieces = []
        if b < y0:
            pieces.append((a, b, c, y0))
        if y1 < e:
            pieces.append((a, y1, c, e))
        if a < x0:
            pieces.append((a, max(b, y0), x0, min(e, y1)))
        if x1 < c:
            pieces.append((x1, max(b, y0), c, min(e, y1)))
        if not pieces:
            L.data["objects"].remove(o)
            continue
        for i, (pa, pb, pc, pe) in enumerate(pieces):
            rect = [float(pa * T), float(pb * T), float((pc - pa) * T), float((pe - pb) * T)]
            if i == 0:
                o["rect"] = rect
            else:
                L.obj("solid", rect, o["layer"], dict(o.get("props", {})))


def ecarter(loc, e):
    """The creatures stay where they are born (a save's history checks them: tests/test_outremonde.cpp): [] when none is
    born on the place `e` (tiles, with a tile around), None otherwise."""
    return None if sous(loc, e) else []


def dans_salle(R, x0, y0, x1, y1):
    return R.X0 + 2 <= x0 and x1 <= R.x1 - 2 and R.Y0 + 1 <= y0 and y1 <= R.F


def reserver(loc, forme, x, F, porte_ouest, double=None):
    x0, y0, x1, y1 = emprise(forme, x, F, porte_ouest, double)
    loc.fill(loc.busy, x0 - 2, y0 - 1, x1 + 2, F + 1)


# ------------------------------------------------------------------------------------------------------ delivered

def _charger():
    if not os.path.exists(LIVRES):
        return {}
    with open(LIVRES, encoding="utf-8") as f:
        return json.load(f)


def eclats():
    """Les noms des éclats des recoins livrés (comme outremonde_formes.livres) : le recoin les pose à nouveau, après les salles ;
    une salle retracée ne les doit donc pas à son sol."""
    return {"fragment_%d_%d" % (round(x + w / 2), round(y + h / 2)) for items in _charger().get("salles", {}).values()
            for item in items for o in item["objets"] if o["type"] == "shard" for x, y, w, h in [o["rect"]]}


_mecaniques = {}


def mecaniques_livrees(G, rid):
    """The objects of the mechanisms delivered in a room (outremonde_mecaniques_livres.txt), in tiles of the world. The
    mechanisms are laid after the nooks (outremonde_mecaniques.poser): a nook laid since on their place stops the run
    (« le mécanisme … livré a quelque chose sur sa place »), so no nook is laid there."""
    if not _mecaniques:
        import outremonde_mecaniques
        _mecaniques.update(outremonde_mecaniques._charger().get("salles", {}))
        _mecaniques.setdefault("", [])  # read once, even with nothing in it
    ox, oy = G.SEUIL[0] * G.CW * T, G.SEUIL[1] * G.CH * T
    return [tuiles([o["rect"][0] + ox, o["rect"][1] + oy] + list(o["rect"][2:]))
            for item in _mecaniques.get(rid, []) for o in item["objets"] if o["type"] not in CALMES]


def poser(G):
    """Les recoins du monde. Rend la liste des passages (metadata.outremonde.passages), à ajouter à ceux des formes."""
    L, rooms = G.L, G.rooms
    avant = {id(o) for o in L.data["objects"]}  # what the world had before its nooks (2.245: they are camouflaged into it)
    ox, oy = G.SEUIL[0] * G.CW * T, G.SEUIL[1] * G.CH * T
    formes = offertes(G)
    livres = _charger()
    salles = livres.get("salles", {})
    meta = {m["id"]: m for m in G.meta_rooms}
    hidden = set(G.hidden)
    ordinaires = sorted(r for r, m in meta.items() if r in rooms and "type" not in m and (m["kind"] == "salle" or r in hidden))
    # What stands near each room (an index by cell): its own pieces, its neighbours' walls.
    index = {}
    for o in L.data["objects"]:
        a, b, c, e = tuiles(o["rect"])
        for cx in range(a // G.CW, (c - 1) // G.CW + 1):
            for cy in range(b // G.CH, (e - 1) // G.CH + 1):
                index.setdefault((cx, cy), []).append(o)
    autres = [p["rect"] for p in getattr(G, "passages", [])]  # the forms' passages, laid before: nothing on them
    out, compte, coeurs = [], {}, 0
    neuf = {}
    for rid in ordinaires:
        R = rooms[rid]
        vus, objets = set(), []
        for cx in range(R.x0 // G.CW - 1, R.x1 // G.CW + 1):
            for cy in range(R.y0 // G.CH - 1, R.y1 // G.CH + 1):
                for o in index.get((cx, cy), []):
                    if id(o) not in vus:
                        vus.add(id(o))
                        objets.append(o)
        loc = Local(G, R, objets)
        for a, b, c, e in [tuiles(r) for r in autres]:
            loc.fill(loc.busy, a - 3, b - 2, c + 3, e + 1)
        for r in R.calmes:  # what a room's own trial keeps clear (px)
            loc.fill(loc.busy, *tuiles(r))
        for hx, way in R.holes:  # under a hole of its ceiling, Nova drops in; on one of its floor, she drops out
            loc.fill(loc.busy, hx - 3, R.Y0, hx + G.HOLE_W + 3, R.F + 1)
        if R.balise is not None:
            loc.fill(loc.busy, R.balise - 6, R.F - 8, R.balise + 6, R.F)
        for x0, y0, x1, y1 in mecaniques_livrees(G, rid):  # a mechanism delivered is laid after the nooks: its place kept
            loc.fill(loc.busy, x0, y0, x1, y1)
        mes = []
        # Delivered first, as they were: nothing may stand on them since.
        for item in salles.get(rid, []):
            if not item.get("lot"):  # the 2.244 lot (poser_plus) counts apart
                mes.append(item["forme"])
            x, F, w = item["place"]
            e = emprise(item["forme"], x + G.SEUIL[0] * G.CW, F + G.SEUIL[1] * G.CH, w, item.get("double"))
            if item.get("creux"):  # dug in the rock: dug again (the rock is the room's, not the save's)
                c = item["creux"]
                creux = (c[0] + G.SEUIL[0] * G.CW, c[1] + G.SEUIL[1] * G.CH, c[2] + G.SEUIL[0] * G.CW, c[3] + G.SEUIL[1] * G.CH)
                carve(G.L, *creux)
                loc.fill(loc.solid, *creux, v=0)
            for o in item["objets"]:
                r = [o["rect"][0] + ox, o["rect"][1] + oy] + list(o["rect"][2:])
                gene = [q for q in objets if q["type"] not in CALMES and q["type"] != "enemy" and touche(r, q["rect"])]
                if o["type"] not in CALMES and gene:
                    sys.exit("%s : le recoin %s livré (outremonde_secrets_livres.txt) a quelque chose sur sa place, posé depuis (%s %s sur "
                             "%s %s).\nCe qui est livré ne bouge jamais : pose cet objet ailleurs. Rien n'a été écrit."
                             % (rid, item["forme"], gene[0]["type"], gene[0].get("id", ""), o["type"], r))
                L.obj(o["type"], r, o["layer"], copy.deepcopy(o.get("props")))
            for p in item["passages"]:
                p = copy.deepcopy(p)
                p["mouth"] = [p["mouth"][0] + ox, p["mouth"][1] + oy]
                p["rect"] = [p["rect"][0] + ox, p["rect"][1] + oy] + list(p["rect"][2:])
                out.append(p)
                loc.fill(loc.busy, *[v - 2 for v in tuiles(p["rect"])[:2]], *[v + 2 for v in tuiles(p["rect"])[2:]])
            reserver(loc, item["forme"], x + G.SEUIL[0] * G.CW, F + G.SEUIL[1] * G.CH, w, item.get("double"))
            if item.get("dalle"):
                loc.fill(loc.busy, item["dalle"][0] + G.SEUIL[0] * G.CW - 2, F + G.SEUIL[1] * G.CH, item["dalle"][1] + G.SEUIL[0] * G.CW + 2, F + G.SEUIL[1] * G.CH + 3)
        # Then those its forms ask for and it has no place for yet, in its own order.
        o, rng = ordre(rid)
        veut = PAR_SALLE + (1 if rid in hidden else 0)
        essais = []  # (forme, the form of its second wall): a hidden room's secret in the secret first, then one per form
        if rid in hidden and not any(i.get("double") and not i.get("lot") for i in salles.get(rid, [])):
            for forme in o:
                inner = [f for f in o if f in formes and f != forme and f not in ("ressort", "poisson", "geante")]
                if forme != "mini" and "mini" in inner:
                    inner = ["mini"]  # Mini's walk takes all of what is behind her crack: she is the inner one when she can be
                if forme in formes and inner and forme not in ("ressort", "poisson", "boule"):
                    essais.append((forme, inner[0]))
        essais += [(forme, None) for forme in o]
        fait_double = False
        for forme, double in essais:
            if len(mes) >= veut:
                break
            if forme not in formes or (forme in mes and not double) or (double and fait_double):
                continue
            seed = random.Random("outremonde secrets %s %s%s" % (rid, forme, " " + double if double else ""))
            at = placer(G, R, loc, forme, seed, double=double)
            if at is None:
                continue
            fait_double = fait_double or bool(double)
            x, F, w, plan, slab, creux = at
            coeur = not double and seed.random() < COEUR
            if creux:
                carve(G.L, *creux)
                loc.fill(loc.solid, *creux, v=0)
            p0 = Pose(G)
            if slab:
                G.L.solid(slab[0], F, slab[1], F + 1, G.NUAGE[0] if G.region(rid) == "nuages" else PIERRE, deco=False)
            ps = coffret(G, forme, x, F, w, coeur, interieure=double)
            faits = p0.faits()
            coeurs += sum(q["type"] == "heart_container" for q in faits)
            reserver(loc, forme, x, F, w, double)
            if slab:
                loc.fill(loc.busy, slab[0] - 2, F, slab[1] + 2, F + 3)
            mes.append(forme)
            compte[forme] = compte.get(forme, 0) + 1
            out.extend(ps)
            neuf.setdefault(rid, []).append({
                "forme": forme, "place": [x - G.SEUIL[0] * G.CW, F - G.SEUIL[1] * G.CH, w], **({"double": double} if double else {}),
                **({"dalle": [slab[0] - G.SEUIL[0] * G.CW, slab[1] - G.SEUIL[0] * G.CW]} if slab else {}),
                **({"creux": [creux[0] - G.SEUIL[0] * G.CW, creux[1] - G.SEUIL[1] * G.CH, creux[2] - G.SEUIL[0] * G.CW,
                              creux[3] - G.SEUIL[1] * G.CH]} if creux else {}),
                "objets": [{"type": q["type"], "layer": q["layer"], "rect": [q["rect"][0] - ox, q["rect"][1] - oy] + list(q["rect"][2:]),
                            **({"props": q["props"]} if q.get("props") else {})} for q in faits],
                "passages": [{**p, "mouth": [p["mouth"][0] - ox, p["mouth"][1] - oy],
                              "rect": [p["rect"][0] - ox, p["rect"][1] - oy] + list(p["rect"][2:])} for p in ps]})
    plus = poser_plus(G, salles, neuf, out)
    salles_cachees = amenager(G, out, autres)
    # The boxes the region modules laid before (the grottoes of the Lacs, outremonde_lacs.coffret): camouflaged as the
    # nooks are, their stones and barriers taken as new, a façade over each of their chambers.
    modules = [q for q in getattr(G, "passages", []) if q.get("secret")]
    for o in L.data["objects"]:
        if id(o) in avant and (o["type"] in BARRIERES or (o["type"] == "solid" and o.get("props", {}).get("material") == PIERRE)) \
                and any(touche([q["rect"][0] - T, q["rect"][1] - T, q["rect"][2] + 2 * T, q["rect"][3] + 2 * T], o["rect"]) for q in modules):
            avant.discard(id(o))
    camoufles = camoufler(G, avant, out + modules)
    print("secrets (2.243) : formes %s ; %d recoins livrés, %d nouveaux (%s), %d cœurs, %d secrets dans le secret"
          % (", ".join(formes) or "aucune", sum(len(v) for v in salles.values()), sum(compte.values()),
             ", ".join("%s %d" % kv for kv in sorted(compte.items())), coeurs, sum(1 for p in out if p.get("dans"))))
    print("secrets (2.244, lot 2) : %d recoins livrés, %d nouveaux ; par région : %s"
          % (plus["livres"], sum(plus["neufs"].values()), ", ".join("%s %d" % kv for kv in sorted(plus["neufs"].items()))))
    if "--freeze" in sys.argv and neuf:
        if "--secrets-toutes" in sys.argv:
            sys.exit("--secrets-toutes est pour essayer : pas de --freeze avec lui. Rien n'a été écrit.")
        for rid, items in neuf.items():
            salles.setdefault(rid, []).extend(items)
        with open(LIVRES, "w", encoding="utf-8") as f:  # one room a line
            f.write('{"salles": {\n' + ",\n".join(json.dumps(k, ensure_ascii=False) + ": " + json.dumps(v, ensure_ascii=False, separators=(",", ":"))
                                                    for k, v in sorted(salles.items())) + "\n}}\n")
        print("secrets : écrits dans outremonde_secrets_livres.txt (livrés)")
    print("salles cachées (2.245) : %d ; par région : %s" % (sum(salles_cachees.values()), ", ".join(
        "%s %d" % kv for kv in sorted(salles_cachees.items()))))
    print("secrets (2.245) : %d barrières camouflées, %d pierres fondues dans la roche, %d lumières ôtées" % camoufles)
    return out


# 2.245 : every nook hidden. The player sees none with the naked eye: its barrier is drawn as the rock of the room
# (« camoufle », docs/LEVEL_FORMAT.md), its box of stone takes the rock of the room, and the light of its form goes; the
# dust (or the bubbles) from its open sides and the Boussole des secrets are the only hints. Place, ids and collisions:
# unchanged (the delivered nooks are laid as delivered, then camouflaged here, as the new ones).
BARRIERES = ("crevice", "soft_earth", "om_battant", "cracked_wall", "om_grille", "om_poussiere")


def camoufler(G, avant, passages=()):
    objs = G.L.data["objects"]
    cell = 256
    roche = {}
    for o in objs:
        if id(o) in avant and o["type"] == "solid" and o.get("layer") == "terrain" and o.get("props", {}).get("material", PIERRE) != PIERRE:
            x, y, w, h = o["rect"]
            for cx in range(int(x // cell), int((x + w - 1) // cell) + 1):
                for cy in range(int(y // cell), int((y + h - 1) // cell) + 1):
                    roche.setdefault((cx, cy), []).append(o)

    def proche(r):
        x, y, w, h = r
        cx, cy = int((x + w / 2) // cell), int((y + h / 2) // cell)
        best, bd = None, None
        for k in range(0, 4):  # rings of cells, nearest first
            for i in range(cx - k, cx + k + 1):
                for j in range(cy - k, cy + k + 1):
                    if max(abs(i - cx), abs(j - cy)) != k:
                        continue
                    for o in roche.get((i, j), []):
                        a, b, c, e = o["rect"]
                        d = max(a - (x + w), x - (a + c), 0) ** 2 + max(b - (y + h), y - (b + e), 0) ** 2
                        if bd is None or d < bd:
                            best, bd = o, d
            if best is not None:
                return best
        return None

    # A box and its barriers, touching one another, take one rock: the one nearest its barrier (the wall that touches it),
    # else the nearest to any of its stones. No seam of two materials around it, at the border of two regions either.
    neufs = [o for o in objs if id(o) not in avant
             and (o["type"] in BARRIERES or (o["type"] == "solid" and o.get("props", {}).get("material") == PIERRE))]
    chef = list(range(len(neufs)))

    def racine(i):
        while chef[i] != i:
            chef[i] = chef[chef[i]]
            i = chef[i]
        return i

    par_case = {}
    for i, o in enumerate(neufs):
        x, y, w, h = o["rect"]
        for cx in range(int((x - 1) // cell), int((x + w + 1) // cell) + 1):
            for cy in range(int((y - 1) // cell), int((y + h + 1) // cell) + 1):
                for j in par_case.get((cx, cy), []):
                    q = neufs[j]["rect"]
                    if x <= q[0] + q[2] and q[0] <= x + w and y <= q[1] + q[3] and q[1] <= y + h:
                        chef[racine(i)] = racine(j)
                par_case.setdefault((cx, cy), []).append(i)
    groupes = {}
    for i in range(len(neufs)):
        groupes.setdefault(racine(i), []).append(neufs[i])
    # The rock that touches a barrier (the floor it stands on, a perch's slab, a wall): what the box takes first.
    touchent = {}
    for o in objs:
        if o["type"] == "solid" and o.get("layer") == "terrain" and o.get("props", {}).get("material", PIERRE) != PIERRE:
            x, y, w, h = o["rect"]
            for cx in range(int(x // cell), int((x + w - 1) // cell) + 1):
                for cy in range(int(y // cell), int((y + h - 1) // cell) + 1):
                    touchent.setdefault((cx, cy), []).append(o)

    def contre(r):
        x, y, w, h = r
        for cx in range(int((x - 1) // cell), int((x + w + 1) // cell) + 1):
            for cy in range(int((y - 1) // cell), int((y + h + 1) // cell) + 1):
                for q in touchent.get((cx, cy), []):
                    a, b, c, e = q["rect"]
                    if a <= x + w and x <= a + c and b <= y + h and y <= b + e:
                        return q
        return None

    matiere = {}
    for g in groupes.values():
        barr = [o for o in g if o["type"] in BARRIERES]
        r = next((q for q in (contre(o["rect"]) for o in barr) if q is not None), None)
        if r is None:
            r = next((q for q in (proche(o["rect"]) for o in barr) if q is not None), None)
        if r is None:
            r = next((q for q in (proche(o["rect"]) for o in g) if q is not None), None)
        if r is None:  # no rock near (the middle of a great room): the rock of its row, its region's
            x, y = g[0]["rect"][:2]
            r = {"props": {"material": G.matiere(int(y // T) // G.CH)[0]}}
        for o in g:
            matiere[id(o)] = r["props"]

    lumieres = set(LUMIERES.values())
    garde, n = [], [0, 0, 0]
    for o in objs:
        if id(o) in avant:
            garde.append(o)
            continue
        props = o.setdefault("props", {}) if o["type"] in BARRIERES or o["type"] == "solid" else o.get("props", {})
        if o["type"] == "light" and props.get("color") in lumieres:
            n[2] += 1
            continue
        if o["type"] in BARRIERES:
            props["camoufle"] = True
            n[0] += 1
        elif o["type"] == "om_gouttiere":  # the Boule's run-up: not drawn until a Boule has rolled on it (2.243, Camouflage)
            o.setdefault("props", {})["camoufle"] = True
        elif o["type"] == "solid" and props.get("material") == PIERRE and id(o) in matiere:
            props["material"] = matiere[id(o)]["material"]
            if "decorTop" in matiere[id(o)]:  # and its decor: the crust, the moss of the room's own rock
                props["decorTop"] = matiere[id(o)]["decorTop"]
            else:
                props.pop("decorTop", None)
            n[1] += 1
        garde.append(o)
    objs[:] = garde
    # Its inside, seen from the side, hidden too: a secret wall (2.174: drawn as the rock, see-through while Nova is
    # behind it, no collision) over each chamber, of the box's own rock. 2.249: the Ressort's slab too (its treasure on top,
    # open to the sky, was seen from anywhere): a block of rock in the air, Nova drops through its top onto the slab.
    pierres = [o for o in neufs if o["type"] == "solid"]
    for p in passages:
        x, y, w, h = p["rect"]
        mat = next((o["props"]["material"] for o in pierres if touche([x - T, y - T, w + 2 * T, h + 2 * T], o["rect"])), None)
        if mat is None:
            q = proche(p["rect"])
            mat = q["props"]["material"] if q else G.matiere(int(y // T) // G.CH)[0]
        # An id by its place: the count of the world (« o<N> ») never shifts for it.
        G.L.obj("solid", [x, y, w, h], "terrain", {"material": mat, "decorTop": False, "collision": False, "secret": True},
                oid="facade_%d_%d" % (x, y))
    # 2.245: a chamber filled with a barrier, its treasure inside it (the buried rooms of the Sables, the burrows of the
    # galeries: soft earth over the shards), laid by a region before: hidden as well. The barrier and its plug (the
    # barrier touching it) camouflaged, a façade of the shell's rock over it, until the form opens it.
    tresors = {}
    for o in objs:
        if o["type"] in ("shard", "heart_container"):
            x, y, w, h = o["rect"]
            tresors.setdefault((int((x + w / 2) // cell), int((y + h / 2) // cell)), []).append((x + w / 2, y + h / 2))

    def garnie(r):
        x, y, w, h = r
        return any(x <= a < x + w and y <= b < y + h
                   for cx in range(int(x // cell), int((x + w) // cell) + 1) for cy in range(int(y // cell), int((y + h) // cell) + 1)
                   for a, b in tresors.get((cx, cy), []))

    ids = {o.get("id") for o in objs}
    barrieres = [o for o in objs if o["type"] in BARRIERES]
    for o in barrieres:
        if not garnie(o["rect"]):
            continue
        x, y, w, h = o["rect"]
        for q in barrieres:
            if touche([x - 1, y - 1, w + 2, h + 2], q["rect"]) and not q.setdefault("props", {}).get("camoufle"):
                q["props"]["camoufle"] = True
                n[0] += 1
        oid = "facade_%d_%d" % (x, y)
        if oid in ids:
            continue
        q = contre(o["rect"]) or proche(o["rect"])
        mat = q["props"]["material"] if q else G.matiere(int(y // T) // G.CH)[0]
        G.L.obj("solid", [x, y, w, h], "terrain", {"material": mat, "decorTop": False, "collision": False, "secret": True}, oid=oid)
        ids.add(oid)
    # No lamp in a chamber under a façade: its light would shine through the rock and give the chamber away.
    facades = [o["rect"] for o in objs if str(o.get("id", "")).startswith("facade_")]
    par = {}
    for r in facades:
        x, y, w, h = r
        for cx in range(int(x // cell), int((x + w) // cell) + 1):
            for cy in range(int(y // cell), int((y + h) // cell) + 1):
                par.setdefault((cx, cy), []).append(r)

    def cachee(o):
        x, y, w, h = o["rect"]
        a, b = x + w / 2, y + h / 2
        return any(r[0] - T <= a <= r[0] + r[2] + T and r[1] - T <= b <= r[1] + r[3] + T
                   for cx in range(int((a - T) // cell), int((a + T) // cell) + 1) for cy in range(int((b - T) // cell), int((b + T) // cell) + 1)
                   for r in par.get((cx, cy), []))

    avant_lampes = len(objs)
    objs[:] = [o for o in objs if not (o["type"] == "light" and cachee(o))]
    n[2] += avant_lampes - len(objs)
    return tuple(n)


# ------------------------------------------------------------------------------------------------- 2.244 : lot 2

# The regions in the order Nova goes through them: a form is earned in its guardian's region, and a nook of the lot 2
# asks only for a form earned there or before (never one she cannot have yet at that place).
REGIONS = ("racines", "nuages", "sables", "forge", "conduits", "lacs", "cite", "jardins", "galeries", "archipel", "ciel", "cristal",
           "coeur")  # 1er janvier : les Galeries, sous les Jardins (une branche : rien n'y est gagné)
PLUS = 3             # the lot 2's nooks in an ordinary room of a region of its own module, beside those of the first lot
PLUS_NUAGES = 2      # in the Mer de nuages
PLUS_RACINES = 1     # in les Racines (Mini alone is earned there)
DOUBLE_PART = 0.3    # the part of the ordinary rooms of a region of its own module where the lot 2 tries a secret in the secret
COEUR_PLUS = 0.03    # their reward is rarely a heart: the doubles of this lot keep shards in their heart too


def permises(G):
    """region -> the forms a guardian gives in it or in a region before it (those offered: offertes)."""
    import outremonde_formes
    gagnee = {}
    for m in G.meta_rooms:
        f = m.get("forme") or outremonde_formes.GARDIENS.get(m["id"])
        if f and m.get("region") in REGIONS and m["id"] in G.rooms:
            i = REGIONS.index(m["region"])
            gagnee[f] = min(i, gagnee.get(f, i))
    offre = set(offertes(G))
    return {r: [f for f in FORMES if f in offre and gagnee.get(f, 99) <= i] for i, r in enumerate(REGIONS)}


def poser_plus(G, salles, neuf, out):
    """The lot 2 (2.244): in every ordinary room of every region, those of the regions of their own module (Sables, Forge,
    Conduits, Lacs…) and the Mer de nuages included, PLUS nooks more, of the forms earned there or before; in some rooms
    of a module's region, the first of them a secret in the secret. Laid after the first lot, from a world where it is
    laid: nothing of it moves. Its items are delivered with the first's (« lot »: 2)."""
    L, rooms = G.L, G.rooms
    ox, oy = G.SEUIL[0] * G.CW * T, G.SEUIL[1] * G.CH * T
    sx, sy = G.SEUIL[0] * G.CW, G.SEUIL[1] * G.CH
    par_region = permises(G)
    meta = {m["id"]: m for m in G.meta_rooms}
    hidden = set(G.hidden)
    propres = set(getattr(G, "PROPRES", ()))
    ordinaires = sorted(r for r, m in meta.items() if r in rooms and "type" not in m and (m["kind"] == "salle" or r in hidden)
                        and m.get("region") in REGIONS)
    index = {}
    for o in L.data["objects"]:
        a, b, c, e = tuiles(o["rect"])
        for cx in range(a // G.CW, (c - 1) // G.CW + 1):
            for cy in range(b // G.CH, (e - 1) // G.CH + 1):
                index.setdefault((cx, cy), []).append(o)
    autres = [p["rect"] for p in getattr(G, "passages", [])] + [p["rect"] for p in out]
    livres, neufs = 0, {}
    for rid in ordinaires:
        reg = meta[rid]["region"]
        formes = par_region.get(reg, [])
        deja = [i for i in salles.get(rid, []) if i.get("lot")]
        livres += len(deja)
        veut = (PLUS_RACINES if reg == "racines" else PLUS_NUAGES if reg == "nuages" else PLUS) - len(deja)
        if not formes or veut <= 0:
            continue
        R = rooms[rid]
        vus, objets = set(), []
        for cx in range(R.x0 // G.CW - 1, R.x1 // G.CW + 1):
            for cy in range(R.y0 // G.CH - 1, R.y1 // G.CH + 1):
                for o in index.get((cx, cy), []):
                    if id(o) not in vus:
                        vus.add(id(o))
                        objets.append(o)
        loc = Local(G, R, objets)
        for a, b, c, e in [tuiles(r) for r in autres]:
            loc.fill(loc.busy, a - 3, b - 2, c + 3, e + 1)
        for r in R.calmes:
            loc.fill(loc.busy, *tuiles(r))
        for hx, way in R.holes:
            loc.fill(loc.busy, hx - 3, R.Y0, hx + G.HOLE_W + 3, R.F + 1)
        if R.balise is not None:
            loc.fill(loc.busy, R.balise - 6, R.F - 8, R.balise + 6, R.F)
        for x0, y0, x1, y1 in mecaniques_livrees(G, rid):  # a mechanism delivered is laid after the nooks: its place kept
            loc.fill(loc.busy, x0, y0, x1, y1)
        for item in salles.get(rid, []):  # every nook laid (both lots), its run-up and its slab kept clear
            x, F, w = item["place"]
            reserver(loc, item["forme"], x + sx, F + sy, w, item.get("double"))
            if item.get("dalle"):
                loc.fill(loc.busy, item["dalle"][0] + sx - 2, F + sy, item["dalle"][1] + sx + 2, F + sy + 3)
        for item in neuf.get(rid, []):
            x, F, w = item["place"]
            reserver(loc, item["forme"], x + sx, F + sy, w, item.get("double"))
            if item.get("dalle"):
                loc.fill(loc.busy, item["dalle"][0] + sx - 2, F + sy, item["dalle"][1] + sx + 2, F + sy + 3)
        rng = random.Random("outremonde secrets plus " + rid)
        o = [f for f in FORMES if f in formes]
        rng.shuffle(o)
        dans_salle_deja = [i["forme"] for i in salles.get(rid, []) + neuf.get(rid, [])]
        o.sort(key=lambda f: dans_salle_deja.count(f))  # the forms this room has not yet first, then again
        essais = []
        if reg in propres and not any(i.get("double") for i in deja) and rng.random() < DOUBLE_PART:
            for forme in o:
                # Nor the Boule inside: behind Mini's crack, two tiles high, the walk does not get her through its door.
                inner = [f for f in o if f != forme and f not in ("ressort", "poisson", "geante", "boule")]
                if forme != "mini" and "mini" in inner:
                    inner = ["mini"]
                if inner and forme not in ("ressort", "poisson", "boule"):
                    essais.append((forme, inner[0]))
                    break
        essais += [(f, None) for f in o] + [(f, None) for f in o]  # a form twice in a room when there is room
        faits_ici, fait_double = 0, False
        for k, (forme, double) in enumerate(essais):
            if faits_ici >= veut:
                break
            if double and fait_double:
                continue
            seed = random.Random("outremonde secrets plus %s %s %d%s" % (rid, forme, k, " " + double if double else ""))
            at = placer(G, R, loc, forme, seed, double=double, lot=2)
            if at is None:
                continue
            fait_double = fait_double or bool(double)
            x, F, w, plan, slab, creux = at
            coeur = not double and seed.random() < COEUR_PLUS
            if creux:
                carve(G.L, *creux)
                loc.fill(loc.solid, *creux, v=0)
            p0 = Pose(G)
            if slab:
                G.L.solid(slab[0], F, slab[1], F + 1, G.NUAGE[0] if reg == "nuages" else PIERRE, deco=False)
            ps = coffret(G, forme, x, F, w, coeur, interieure=double, coeur_dans=False)
            faits = p0.faits()
            reserver(loc, forme, x, F, w, double)
            if slab:
                loc.fill(loc.busy, slab[0] - 2, F, slab[1] + 2, F + 3)
            for p in ps:
                loc.fill(loc.busy, *[v - 2 for v in tuiles(p["rect"])[:2]], *[v + 2 for v in tuiles(p["rect"])[2:]])
            faits_ici += 1
            neufs[reg] = neufs.get(reg, 0) + 1
            out.extend(ps)
            neuf.setdefault(rid, []).append({
                "forme": forme, "lot": 2, "place": [x - sx, F - sy, w], **({"double": double} if double else {}),
                **({"dalle": [slab[0] - sx, slab[1] - sx]} if slab else {}),
                **({"creux": [creux[0] - sx, creux[1] - sy, creux[2] - sx, creux[3] - sy]} if creux else {}),
                "objets": [{"type": q["type"], "layer": q["layer"], "rect": [q["rect"][0] - ox, q["rect"][1] - oy] + list(q["rect"][2:]),
                            **({"props": q["props"]} if q.get("props") else {})} for q in faits],
                "passages": [{**p, "mouth": [p["mouth"][0] - ox, p["mouth"][1] - oy],
                              "rect": [p["rect"][0] - ox, p["rect"][1] - oy] + list(p["rect"][2:])} for p in ps]})
    return {"livres": livres, "neufs": neufs}


# ------------------------------------------------------------------------------------------- 2.245 : salles cachées

# Hidden rooms hung on the rooms of the world (G.accrocher_cachee, the session Grand monde): a cell of rock against the
# west or east wall of an ordinary room, filled with the rock of its row, a double box dug in it whose door is the shared
# wall itself: the first form's barrier (camouflaged), a chamber of shards, the second form's barrier, a heart at the back.
# The Boussole des secrets knows them (metadata rooms[], « kind » « cachee »). Delivered in outremonde_cachees_livres.txt
# (host, side, id, then its floor and its forms): what is delivered never moves.
CACHEES_LIVRES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "outremonde_cachees_livres.txt")
CACHEES_PAR_REGION = 60  # 2.249: 30 before (about 800 rooms a region now)
CACHEES_DEMANDES = 2  # cells asked for by region, per hidden room wanted: about one in two finds no way in (given back to rock)
# 2.250: the Forge noyée found a way into ten of its 120 cells (lava against its walls): it asks for more of them
CACHEES_DEMANDES_REGION = {"forge": 8}
CACHEES_DEHORS = ("seuil", "antre")  # never against these


def _cachees_livrees():
    if not os.path.exists(CACHEES_LIVRES):
        return []
    with open(CACHEES_LIVRES, encoding="utf-8") as f:
        return json.load(f).get("cachees", [])


def cachees(G):
    """Called by outremonde.py once, after the tree of the last release, before the walls: asks for the hidden rooms."""
    import outremonde_formes
    livrees = _cachees_livrees()
    G._cachees_livrees = {c["id"]: c for c in livrees}
    compte = {}
    for c in livrees:
        rid = G.accrocher_cachee(c["hote"], c["cote"])
        if rid != c["id"]:
            sys.exit("La salle cachée %s livrée (outremonde_cachees_livres.txt) ne retrouve pas sa case contre %s (côté %s) : %s.\n"
                     "Ce qui est livré ne bouge jamais. Rien n'a été écrit." % (c["id"], c["hote"], c["cote"], rid))
        compte[G.region(c["hote"])] = compte.get(G.region(c["hote"]), 0) + 1
    dehors = set(CACHEES_DEHORS) | set(G.hidden) | set(G.ARENES) | set(getattr(G, "balises", ())) | set(outremonde_formes.GARDIENS)
    hotes = {}
    for r in sorted(G.rooms):
        if r in dehors or r in G.CACHEES or not G.cells_of.get(r) or G.region(r) not in REGIONS:
            continue
        hotes.setdefault(G.region(r), []).append(r)
    for reg in REGIONS:
        rs = hotes.get(reg, [])
        rng = random.Random("outremonde cachees " + reg)
        rng.shuffle(rs)
        demandes = CACHEES_DEMANDES_REGION.get(reg, CACHEES_DEMANDES) * CACHEES_PAR_REGION
        for r in rs:
            if compte.get(reg, 0) >= demandes:
                break
            cotes = ["o", "e"]
            rng.shuffle(cotes)
            for cote in cotes:  # one on each side when there is rock there
                if compte.get(reg, 0) < demandes and G.accrocher_cachee(r, cote):
                    compte[reg] = compte.get(reg, 0) + 1
    G._cachees_compte = compte


ENTREE_PROFONDE = 16  # how far into the host's rock (tiles from the shared wall) the door of a hidden room may stand


def _entree(loc, H, cote, forme, double, F):
    """The door's column of a hidden room at floor F (tiles): at the face of the host's rock that runs to the shared wall,
    Nova on the ground before it, the box reaching through the wall into the hidden cell. None when there is none."""
    n, ih = mesures(forme, double)
    bw = n + 2
    elan = gabarit(forme)[3]
    haut = max(4, gabarit(forme)[2] + 1)
    for k in range(ENTREE_PROFONDE):
        if cote == "e":
            xd = H.x1 - k
            a0, a1 = xd - elan, xd
            r0, r1 = xd, H.x1 + 2  # the rock from the door through the wall
            if xd + bw - 1 < H.x1 + 2:  # the box must reach into the cell
                return None
        else:
            xd = H.x0 + 1 + k
            a0, a1 = xd + 1, xd + 1 + elan
            r0, r1 = H.x0, xd + 1
            if xd - bw + 1 >= H.x0:
                return None
        if a0 < H.X0 or a1 > H.x1:
            return None
        if not loc.every(loc.solid, r0, F - ih - 1, r1, F + 1, 1):
            continue
        b0, b1 = max(r0, H.X0), min(r1, H.x1)  # the host's rock it digs (none when the door is the wall itself)
        if b0 < b1 and not loc.every(loc.busy, b0, F - ih - 1, b1, F, 0):
            continue
        if not loc.every(loc.solid, a0, F - haut, a1, F, 0) or not loc.every(loc.solid, a0, F, a1, F + 1, 1):
            continue
        if not loc.every(loc.busy, a0, F - haut, a1, F, 0) or not loc.every(loc.leger, a0, F - haut, a1, F, 0) or sous(loc, (a0, F - haut, a1, F)):
            continue
        return xd
    return None


def amenager(G, out, autres):
    """Furnishes the hidden rooms hung on (cachees): returns their number by region; their passages go to `out`."""
    L = G.L
    cachees_ = sorted(getattr(G, "CACHEES", {}).items())
    if not cachees_:
        return {}
    livrees = getattr(G, "_cachees_livrees", {})
    formes_ici = permises(G)
    cell = 64
    index = {}
    for o in L.data["objects"]:
        a, b, c, e = tuiles(o["rect"])
        for cx in range(a // cell, (c - 1) // cell + 1):
            for cy in range(b // cell, (e - 1) // cell + 1):
                index.setdefault((cx, cy), []).append(o)
    gele, compte, rendues = [], {}, []
    for rid, (hote, cote) in cachees_:
        R, H = G.rooms[rid], G.rooms[hote]
        reg = G.region(hote)
        vus, objets = set(), []
        for cx in range((H.x0 - 4) // cell, (H.x1 + 6) // cell + 1):
            for cy in range((H.y0 - 4) // cell, (H.y1 + 6) // cell + 1):
                for o in index.get((cx, cy), []):
                    if id(o) not in vus:
                        vus.add(id(o))
                        objets.append(o)
        loc = Local(G, H, objets)
        for r in autres:  # the forms' passages (rects), then the nooks' (their mouths too)
            a, b, c, e = tuiles(r)
            loc.fill(loc.busy, a - 3, b - 2, c + 3, e + 1)
        for p in out:
            a, b, c, e = tuiles(p["rect"])
            loc.fill(loc.busy, a - 3, b - 2, c + 3, e + 1)
            mx, my = p["mouth"][0] / T, p["mouth"][1] / T
            loc.fill(loc.busy, mx - 3, my - 4, mx + 3, my)
        rng = random.Random("outremonde cachee " + rid)
        c = livrees.get(rid)
        if c:
            essais = [(c["forme"], c.get("double"), c["sol"])]
        else:
            dispo = [f for f in formes_ici.get(reg, []) if f not in ("boule", "poisson", "ressort")]
            rng.shuffle(dispo)
            essais = []
            for forme in dispo:
                inner = [f for f in formes_ici.get(reg, []) if f != forme and f not in ("ressort", "poisson", "geante", "boule")]
                if forme != "mini" and "mini" in inner:
                    inner = ["mini"]
                double = inner[0] if inner else None
                ih = mesures(forme, double)[1]
                sols = list(range(R.Y0 + ih + 2, min(R.F, H.F) + 1))
                rng.shuffle(sols)
                essais += [(forme, double, F) for F in sols]
        fait = None
        if not c and compte.get(reg, 0) >= CACHEES_PAR_REGION:
            essais = []  # the region has its own: this cell goes back to rock
        boite = [R.x0 * T, R.y0 * T, (R.x1 - R.x0) * T, (R.y1 - R.y0) * T]
        if any(m["id"] != rid and touche([v + 1 for v in boite[:2]] + [v - 2 for v in boite[2:]], m["rect"]) for m in G.meta_rooms):
            essais = []  # a room of the forms' passages (a recoin) dug in this rock: it stays rock
        for forme, double, F in essais:
            ih = mesures(forme, double)[1]
            if F - ih - 1 < R.Y0 or F > R.F or F > H.F or F - ih - 1 < H.Y0:
                continue
            xd = _entree(loc, H, cote, forme, double, F)
            if xd is None or (c and xd != c.get("porte", xd)):
                continue
            fait = forme, double, F, xd
            break
        if fait is None:
            if c:
                sys.exit("La salle cachée %s livrée (outremonde_cachees_livres.txt) n'a plus sa place d'entrée dans %s (sol %d).\n"
                         "Ce qui est livré ne bouge jamais. Rien n'a été écrit." % (rid, hote, c["sol"]))
            # No way in: the cell goes back to rock, off the list of the hidden rooms (the Boussole never points at it).
            # (a recoin of the forms dug in this rock stays as it is: the rock is laid around it, nothing is carved)
            creux = [tuiles(m["rect"]) for m in G.meta_rooms
                     if m["id"] != rid and touche([v + 1 for v in boite[:2]] + [v - 2 for v in boite[2:]], m["rect"])]
            with G.dans_cachee(rid):
                for a, b, c, e in sauf((R.X0, R.Y0, R.x1, R.F), creux):
                    L.solid(a, b, c, e, G.matiere(R.y0 // G.CH)[0], deco=False)
            G.meta_rooms[:] = [m for m in G.meta_rooms if m["id"] != rid]
            L.data["objects"][:] = [o for o in L.data["objects"] if not (o["type"] == "camera_zone" and str(o.get("id", "")).startswith(rid + "-"))]
            rendues.append(rid)
            continue
        forme, double, F, xd = fait
        n = mesures(forme, double)[0]
        bw = n + 2
        porte_ouest = cote == "e"
        x = xd if porte_ouest else xd - bw + 1
        roche = G.matiere(R.y0 // G.CH)[0]
        with G.dans_cachee(rid):
            L.solid(R.X0, R.Y0, R.x1, R.F, roche, deco=False)  # the cell, rock
            carve(L, x, F - ih_of(forme, double) - 1, x + bw, F)
            ps = coffret(G, forme, x, F, porte_ouest, False, interieure=double, coeur_dans=True)
        for p in ps:
            p["salle"] = rid
        out.extend(ps)
        for m in G.meta_rooms:  # where Nova arrives in it (the admin mode, a return): on the floor of its first chamber
            if m["id"] == rid:
                for q in reversed(ps):  # the deepest chamber that stands in the cell (the game takes only a point in it)
                    xa = q["rect"][0] + q["rect"][2] / 2
                    if R.x0 * T <= xa < R.x1 * T:
                        m["arrivee"] = [xa, F * T]
                        break
                else:  # 2.248: a chamber mostly in the host room (r-5_294): the middle of the part of it in the cell
                    for q in reversed(ps):
                        a, b = max(q["rect"][0], R.x0 * T), min(q["rect"][0] + q["rect"][2], R.x1 * T)
                        if a < b:
                            m["arrivee"] = [(a + b) / 2, F * T]
                            break
        compte[reg] = compte.get(reg, 0) + 1
        gele.append({"id": rid, "hote": hote, "cote": cote, "forme": forme, **({"double": double} if double else {}), "sol": F, "porte": xd})
    if "--freeze" in sys.argv and gele:
        with open(CACHEES_LIVRES, "w", encoding="utf-8") as f:
            f.write('{"cachees": [\n' + ",\n".join(json.dumps(g, ensure_ascii=False, separators=(",", ":")) for g in gele) + "\n]}\n")
        print("salles cachées : écrites dans outremonde_cachees_livres.txt (livrées)")
    if rendues:
        print("salles cachées sans entrée, rendues à la roche : %d (%s)" % (len(rendues), " ".join(rendues)))
    return compte


def sauf(r, trous):
    """The rectangle r (tiles) less the rectangles `trous`: the pieces that are left."""
    pieces = [r]
    for t0, u0, t1, u1 in trous:
        reste = []
        for a, b, c, e in pieces:
            if t1 <= a or t0 >= c or u1 <= b or u0 >= e:
                reste.append((a, b, c, e))
                continue
            if b < u0:
                reste.append((a, b, c, u0))
            if u1 < e:
                reste.append((a, u1, c, e))
            if a < t0:
                reste.append((a, max(b, u0), t0, min(e, u1)))
            if t1 < c:
                reste.append((t1, max(b, u0), c, min(e, u1)))
        pieces = reste
    return pieces


def ih_of(forme, double):
    return mesures(forme, double)[1]
