"""2.244 : les mécanismes des régions de leur propre module (la Mer de nuages, les Sables, la Forge, les Conduits, les
Lacs, et les régions fermées quand elles s'ouvrent), à côté de ce que leurs salles ont déjà.

outremonde.py appelle poser(G) une fois, en dernier (après les recoins d'outremonde_secrets) : ce qui est posé ici
vient après tout, rien d'autre ne bouge. Seulement des ajouts, avec des ids nouveaux.

Un mécanisme est une petite épreuve posée à côté du chemin, jamais dessus : à partir d'une plateforme que Nova atteint
(ou du sol de la salle), il monte vers une corniche où attendent des éclats. Chaque région a les siens, faits des
objets du moteur :

* les Nuages — « éphémères » : des nuages qui ne tiennent qu'un temps (beat_platform), décalés en escalier ;
               « vent » : une colonne de vent qui monte (current « up ») vers une corniche ;
* les Sables — « piliers » : des piliers de sable qui s'enfoncent sous Nova (moving_platform « weighted ») ;
               « sable mouvant » : une fosse qui ralentit (slow_zone) au pied d'un escalier de dalles qui tombent ;
               « éboulis » : des dalles de grès qui s'éboulent sous Nova ;
* la Forge   — « fragiles » : des grilles de basalte qui cèdent (crumble_platform) ;
               « pilon » : la corniche est sous un bloc écraseur (crusher, au rythme) ;
* les Conduits — « soufflerie » : une colonne d'air qui monte d'une grille au sol (current « up », sa grille) ;
               « vanne » : un placard fermé, et le levier qui l'ouvre ; « grilles » : des grilles rouillées qui cèdent ;
* les Lacs   — « bulles » : des bulles porteuses (bubble) qui montent vers la corniche ;
               « fragiles » : des dalles qui cèdent au-dessus de l'eau.

Toujours jouable : la corniche d'un mécanisme que l'analyse du jeu ne suit pas (le vent, les éphémères, les bulles) est
à 8 tuiles au plus au-dessus de ce dont il part (le Triple saut l'atteint aussi) ; un escalier de plateformes (dalles,
piliers) monte de 3 tuiles par marche. Rien n'est posé sous une porte, un trou, une balise, un recoin ou un passage
des formes ; rien n'est posé là où il couperait une montée (cinq tuiles libres sous chaque marche).

Livré (`outremonde.py --freeze`), ce qui est posé est écrit dans LIVRES et posé de nouveau tel quel ensuite, comme les
recoins : les éclats que nomme une sauvegarde ne bougent plus.
"""
import copy
import json
import os
import random
import sys

import outremonde_secrets as S

T = 16
LIVRES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "outremonde_mecaniques_livres.txt")
PAR_SALLE = 2        # au plus, dans une salle ordinaire d'une région de son propre module
MARGE_MUR = 5

# Ce que chaque région propose, dans l'ordre où sa salle les essaie (tiré de son nom).
CATALOGUE = {
    "nuages": ("ephemeres", "vent"),
    "sables": ("piliers", "sable_mouvant", "eboulis"),
    "forge": ("fragiles", "pilon"),
    "conduits": ("soufflerie", "vanne", "grilles"),
    "lacs": ("bulles", "fragiles"),
    "cite": ("pilon", "fragiles"),
    "jardins": ("fragiles", "vent"),
    "archipel": ("ephemeres", "bulles"),
    "ciel": ("vent", "ephemeres"),
    "cristal": ("fragiles", "piliers"),
    "coeur": ("ephemeres", "pilon"),
}
STYLES = {  # (corniche, dalles qui cèdent, écraseur)
    "nuages": ("cloud_puff", "star", "steel"),
    "sables": ("sand_shelf", "ruins", "basalt"),
    "forge": ("forge_grate", "basalt", "forge"),
    "conduits": ("conduit_pipe", "ruins", "steel"),
    "lacs": ("ruin_bridge", "ruins", "basalt"),
    "cite": ("gear_catwalk", "ruins", "steel"),
    "jardins": ("root_branch", "ruins", "basalt"),
    "archipel": ("cloud_puff", "star", "steel"),
    "ciel": ("cloud_puff", "star", "steel"),
    "cristal": ("crystal_ledge", "ice", "basalt"),
    "coeur": ("braid_ledge", "star", "steel"),
}
MESSAGES = {  # le panneau caché de la corniche (secret_area) : ce qu'elle garde
    "ephemeres": "Des nuages qui ne tiennent qu'un temps !",
    "vent": "Une colonne de vent !",
    "piliers": "Des piliers de sable qui s'enfoncent !",
    "sable_mouvant": "Un escalier au-dessus du sable mouvant !",
    "fragiles": "Des dalles qui cèdent !",
    "pilon": "Une corniche sous le pilon !",
    "soufflerie": "Une soufflerie !",
    "vanne": "Un placard à vanne !",
    "eboulis": "Des dalles de grès qui s'éboulent !",
    "grilles": "Des grilles rouillées qui cèdent !",
    "bulles": "Des bulles qui montent !",
}


# ------------------------------------------------------------------------------------------------------------- shapes
#
# A mechanism is drawn from its foot (bx, by): the column where Nova stands at its edge, by the row she stands on, s the
# side it goes (1: east, -1: west). It returns its pieces in tiles: (kind, x0, y0, x1, y1, extra) and the box it takes.

def _cols(bx, s, a, b):
    """The columns [a, b) counted from bx on side s, as (x0, x1)."""
    return (bx + a, bx + b) if s > 0 else (bx - b + 1, bx - a + 1)


def escalier(bx, by, s, n=3, haut=3, pas=4, w=3):
    """n steps of w tiles, each `haut` over the last and `pas` across, then the ledge (5 tiles) one step more."""
    pieces = []
    for i in range(n):
        x0, x1 = _cols(bx, s, 2 + pas * i, 2 + pas * i + w)
        pieces.append(("marche", x0, by - haut * (i + 1), x1, by - haut * (i + 1) + 1, i))
    x0, x1 = _cols(bx, s, 2 + pas * n, 2 + pas * n + 5)
    pieces.append(("corniche", x0, by - haut * (n + 1), x1, by - haut * (n + 1) + 1, None))
    return pieces


def colonne(bx, by, s, haut=8, w=3):
    """A column of w tiles beside the foot, from its row up to `haut` + 2 tiles, and the ledge beside its top, `haut`
    tiles over the foot."""
    c0, c1 = _cols(bx, s, 2, 2 + w)
    l0, l1 = _cols(bx, s, 2 + w + 1, 2 + w + 6)
    return [("colonne", c0, by - haut - 3, c1, by, None), ("corniche", l0, by - haut, l1, by - haut + 1, None)]


def boite(pieces):
    x0 = min(p[1] for p in pieces)
    x1 = max(p[3] for p in pieces)
    y0 = min(p[2] for p in pieces)
    y1 = max(p[4] for p in pieces)
    return x0, y0, x1, y1


FORMES = {  # each a list of variants, the biggest first: the first that fits is laid
    "ephemeres": [lambda bx, by, s: escalier(bx, by, s, n=3, haut=2), lambda bx, by, s: escalier(bx, by, s, n=2, haut=2)],
    "vent": [lambda bx, by, s, h=h: colonne(bx, by, s, haut=h) for h in (8, 7, 6, 5)],
    "soufflerie": [lambda bx, by, s, h=h, w=w: colonne(bx, by, s, haut=h, w=w) for h, w in ((8, 3), (7, 3), (6, 2), (5, 2))],
    "bulles": [lambda bx, by, s, h=h: colonne(bx, by, s, haut=h, w=2) for h in (8, 7, 6, 5)],
    "piliers": [lambda bx, by, s, n=n: escalier(bx, by, s, n=n, haut=3) for n in (3, 2, 1)],
    "sable_mouvant": [lambda bx, by, s, n=n: escalier(bx, by, s, n=n, haut=3) for n in (3, 2, 1)],
    "fragiles": [lambda bx, by, s, n=n: escalier(bx, by, s, n=n, haut=3) for n in (3, 2, 1)],
    "eboulis": [lambda bx, by, s, n=n: escalier(bx, by, s, n=n, haut=3) for n in (3, 2, 1)],
    "grilles": [lambda bx, by, s, n=n: escalier(bx, by, s, n=n, haut=3) for n in (3, 2, 1)],
    "pilon": [lambda bx, by, s: escalier(bx, by, s, n=2, haut=3), lambda bx, by, s: escalier(bx, by, s, n=1, haut=3)],
}
SOL_SEUL = ("soufflerie", "sable_mouvant", "vanne")  # their foot is the room's floor (a vent's grate, a pit, a closet)


# ------------------------------------------------------------------------------------------------------------- place

def _libre(loc, x0, y0, x1, y1):
    return loc.every(loc.solid, x0, y0, x1, y1, 0) and loc.every(loc.busy, x0, y0, x1, y1, 0) and loc.every(loc.leger, x0, y0, x1, y1, 0)


def convient(loc, R, nom, bx, by, s, sol):
    """The pieces of `nom` from foot (bx, by) on side s, or None: all in the room, in the clear with a tile around and
    three tiles over the ledge, five tiles clear under each step (it caps no climb), and nothing born on it."""
    if nom == "vanne":
        return placard(loc, R, bx, by, s)
    for forme in FORMES[nom]:
        pieces = _convient(loc, R, nom, forme(bx, by, s), bx, by, sol)
        if pieces:
            return pieces
    return None


def _convient(loc, R, nom, pieces, bx, by, sol):
    x0, y0, x1, y1 = boite(pieces)
    haut = 7 if nom == "pilon" else 3  # clear over the ledge: Nova on it, and the pounder's block and its frame
    if not S.dans_salle(R, x0 - 1, y0 - haut, x1 + 1, by) or x0 < R.X0 + MARGE_MUR or x1 > R.x1 - MARGE_MUR:
        return None
    if not _libre(loc, x0 - 1, y0 - haut, x1 + 1, by):
        return None
    for p in pieces:
        if p[0] in ("marche", "corniche") and not _libre(loc, p[1] - 1, p[4], p[3] + 1, min(p[4] + 5, by)):
            return None
    if not loc.every(loc.solid, bx - 1, by, bx + 2, by + 1, 1) and sol:  # the foot stands on the floor
        return None
    for p in pieces:  # a vent's grate on the floor; a pit of quicksand under all of it
        if (p[0] == "colonne" and nom == "soufflerie" and not loc.every(loc.solid, p[1], by, p[3], by + 1, 1)) \
                or (nom == "sable_mouvant" and not loc.every(loc.solid, x0, by, x1, by + 1, 1)):
            return None
    if S.sous(loc, (x0 - 1, y0 - haut, x1 + 1, by)):
        return None
    return pieces


def placard(loc, R, bx, by, s):
    """The closet of a vanne: on the floor, 5 inside, 4 high (its roof included), its door on the foot's side, its lever 3 tiles in front."""
    x0, x1 = _cols(bx, s, 3, 10)
    if not S.dans_salle(R, bx - 2, by - 6, bx + 2, by) or x0 < R.X0 + MARGE_MUR or x1 > R.x1 - MARGE_MUR:
        return None
    l0, l1 = min(bx, x0, x1), max(bx + 1, x0, x1)
    if not _libre(loc, l0 - 1, by - 6, l1 + 1, by) or not loc.every(loc.solid, l0 - 1, by, l1 + 1, by + 1, 1):
        return None
    if S.sous(loc, (l0 - 1, by - 7, l1 + 1, by)):
        return None
    return [("placard", x0, by - 4, x1, by, s), ("levier", bx, by - 1, bx + 1, by, None)]


def pieds(G, R, loc, rng, nom):
    """The feet to try: the room's floor (the rows of R.F up), and the edges of the platforms Nova jumps onto from
    another (outremonde_secrets.perche)."""
    out = []
    for F in range(R.F, R.Y0 + 10, -1):
        xs = [x for x in range(R.X0 + MARGE_MUR, R.x1 - MARGE_MUR) if loc.every(loc.solid, x - 1, F, x + 2, F + 1, 1)
              and _libre(loc, x - 1, F - 3, x + 2, F)]
        rng.shuffle(xs)
        out += [(x, F, rng.choice((1, -1)), True) for x in xs[:16]]
    if nom not in SOL_SEUL:
        appuis = [(a0, F, a1) for a0, F, a1 in loc.appuis if R.X0 <= a0 and a1 <= R.x1 and R.Y0 < F <= R.F
                  and any((b0, G2, b1) != (a0, F, a1) and b0 - 5 <= a1 and a0 - 5 <= b1 and 0 <= G2 - F <= 5 for b0, G2, b1 in loc.appuis)]
        rng.shuffle(appuis)
        for a0, F, a1 in appuis[:30]:
            out.append((a1 - 1, F, 1, False))
            out.append((a0, F, -1, False))
    rng.shuffle(out)
    return out


# -------------------------------------------------------------------------------------------------------------- lay

def poser_pieces(G, reg, nom, pieces, rng):
    L = G.L
    corniche, dalle, pilon = STYLES.get(reg, STYLES["forge"])
    rect = lambda x0, y0, x1, y1: [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T]
    for kind, x0, y0, x1, y1, extra in pieces:
        if kind == "marche":
            i = extra
            if nom == "ephemeres":
                L.beat_platform(x0, y0, x1 - x0, period=3.0, on=1.8, offset=round(1.0 * i, 2), warn=0.6)
            elif nom == "piliers":
                L.obj("moving_platform", rect(x0, y0, x1, y1), "gameplay", {"dx": 0, "dy": 2 * T, "speed": 40, "back": 25,
                                                                             "weighted": True, "oneway": True, "style": corniche})
            else:
                L.crumble(x0, y0, x1 - x0, delay=0.5, respawn=3.0, style=dalle)
        elif kind == "corniche":
            if nom == "pilon":
                L.solid(x0, y0, x1, y1, "ruin_stone", deco=False)  # a solid shelf: the block crushes on it
                L.obj("crusher", rect(x0 + 1, y0 - 6, x1 - 1, y0 - 4), "gameplay",
                      {"dx": 0, "dy": 4 * T, "mode": "slam", "rest": 1.6, "warn": 0.6, "hold": 0.4,
                       "phase": round(rng.uniform(0, 2.5), 2), "style": pilon})
            else:
                L.oneway(x0, x1, y0, corniche)
            n = 3 if x1 - x0 >= 5 else 2
            for k in range(n):
                L.shard(x0 + 1 + k * (x1 - x0 - 2) / max(1, n - 1) if n > 1 else (x0 + x1) / 2, y0 - 1.5)
            L.light((x0 + x1) / 2, y0 - 2, "#ffe9a8", 70, 0.15)
            L.secret(x0, y0 - 3, x1, y0, MESSAGES[nom])
        elif kind == "colonne":
            if nom == "bulles":
                L.obj("bubble", rect(x0, y1 - 2, x1, y1 - 1), "gameplay", {"dx": 0, "dy": -(y1 - y0 - 4) * T, "speed": 70,
                                                                          "respawn": 2.0})
            else:  # a rising current carries Nova up (Mechanics3.cpp: it holds her fall); a vent's grate under the soufflerie
                L.current(x0, y0, x1, y1, "up", 200)
                if nom == "soufflerie":
                    L.updraft(x0, x1, y1 - 2, y1, strength=230, vent=True)
        elif kind == "placard":
            s = extra
            L.solid(x0, y0 - 1, x1, y0, "ruin_stone", deco=False)  # roof
            back, front = (x1 - 1, x0) if s > 0 else (x0, x1 - 1)
            L.solid(back, y0, back + 1, y1, "ruin_stone", deco=False)
            door = L.door(front, y0, h_tiles=y1 - y0, open_=False)
            inner = [c for c in range(x0 + 1, x1 - 1)]
            for c in inner[1::2]:
                L.shard(c + 0.5, y1 - 0.5)
            L.light((x0 + x1) / 2, y1 - 1.5, "#8fe3ff", 60, 0.15)
            L.secret(x0 + 1, y0, x1 - 1, y1, MESSAGES["vanne"])
            poser_pieces._door = door
        elif kind == "levier":
            L.lever(x0 + 0.5, y1, poser_pieces._door)  # the game reads a string (« a,b »)
    if nom == "sable_mouvant":
        x0, y0, x1, y1 = boite(pieces)
        L.obj("slow_zone", rect(x0, y1 - 2, x1, y1), "gameplay", {"factor": 0.5, "style": "ash", "visible": True})


def _charger():
    if not os.path.exists(LIVRES):
        return {}
    with open(LIVRES, encoding="utf-8") as f:
        return json.load(f)


def poser(G):
    """The mechanisms of the regions of their own module. Returns {region: how many}."""
    L, rooms = G.L, G.rooms
    ox, oy = G.SEUIL[0] * G.CW * T, G.SEUIL[1] * G.CH * T
    sx, sy = G.SEUIL[0] * G.CW, G.SEUIL[1] * G.CH
    salles = _charger().get("salles", {})
    meta = {m["id"]: m for m in G.meta_rooms}
    hidden = set(G.hidden)
    ordinaires = sorted(r for r, m in meta.items() if r in rooms and "type" not in m and m["kind"] == "salle"
                        and r not in hidden and m.get("region") in CATALOGUE)
    index = {}
    for o in L.data["objects"]:
        a, b, c, e = S.tuiles(o["rect"])
        for cx in range(a // G.CW, (c - 1) // G.CW + 1):
            for cy in range(b // G.CH, (e - 1) // G.CH + 1):
                index.setdefault((cx, cy), []).append(o)
    autres = [p["rect"] for p in getattr(G, "passages", [])]
    compte, livres, neuf = {}, 0, {}
    for rid in ordinaires:
        R = rooms[rid]
        reg = meta[rid]["region"]
        vus, objets = set(), []
        for cx in range(R.x0 // G.CW - 1, R.x1 // G.CW + 1):
            for cy in range(R.y0 // G.CH - 1, R.y1 // G.CH + 1):
                for o in index.get((cx, cy), []):
                    if id(o) not in vus:
                        vus.add(id(o))
                        objets.append(o)
        # Delivered first, as they were.
        for item in salles.get(rid, []):
            livres += 1
            n0, noms_ids = len(L.data["objects"]), {}
            for o in item["objets"]:
                r = [o["rect"][0] + ox, o["rect"][1] + oy] + list(o["rect"][2:])
                if o["type"] not in S.CALMES and any(S.touche(r, q["rect"]) for q in objets if q["type"] not in S.CALMES and q["type"] != "enemy"):
                    sys.exit("%s : le mécanisme %s livré (outremonde_mecaniques_livres.txt) a quelque chose sur sa place, posé depuis.\n"
                             "Ce qui est livré ne bouge jamais : pose cet objet ailleurs. Rien n'a été écrit." % (rid, item["nom"]))
                noms_ids[o.get("id")] = L.obj(o["type"], r, o["layer"], copy.deepcopy(o.get("props")))
            for q in L.data["objects"][n0:]:  # a lever aims at its closet's door: the door's id of today
                if q.get("props", {}).get("targets"):
                    q["props"]["targets"] = ",".join(noms_ids.get(t, t) for t in q["props"]["targets"].split(","))
            objets = objets + L.data["objects"][n0:]
        loc = S.Local(G, R, objets)
        for a, b, c, e in [S.tuiles(r) for r in autres]:
            loc.fill(loc.busy, a - 3, b - 2, c + 3, e + 1)
        for r in R.calmes:
            loc.fill(loc.busy, *S.tuiles(r))
        for hx, way in R.holes:
            loc.fill(loc.busy, hx - 3, R.Y0, hx + G.HOLE_W + 3, R.F + 1)
        if R.balise is not None:
            loc.fill(loc.busy, R.balise - 6, R.F - 8, R.balise + 6, R.F)
        veut = PAR_SALLE - len(salles.get(rid, []))
        if veut <= 0:
            continue
        rng = random.Random("outremonde mecaniques " + rid)
        noms = list(CATALOGUE[reg])
        rng.shuffle(noms)
        faits = 0
        for nom in noms:
            if faits >= veut:
                break
            seed = random.Random("outremonde mecaniques %s %s" % (rid, nom))
            for bx, by, s, sol in pieds(G, R, loc, seed, nom):
                pieces = convient(loc, R, nom, bx, by, s, sol)
                if not pieces:
                    continue
                n0 = len(L.data["objects"])
                poser_pieces(G, reg, nom, pieces, seed)
                x0, y0, x1, y1 = boite(pieces)
                loc.fill(loc.busy, x0 - 3, y0 - 8, x1 + 3, by + 1)
                faits += 1
                compte[reg] = compte.get(reg, 0) + 1
                faits_objs = L.data["objects"][n0:]
                neuf.setdefault(rid, []).append({
                    "nom": nom, "pied": [bx - sx, by - sy, s],
                    "objets": [{"id": q["id"], "type": q["type"], "layer": q["layer"],
                                "rect": [q["rect"][0] - ox, q["rect"][1] - oy] + list(q["rect"][2:]),
                                **({"props": q["props"]} if q.get("props") else {})} for q in faits_objs]})
                break
    print("mécanismes (2.244) : %d livrés, %d nouveaux ; par région : %s"
          % (livres, sum(compte.values()), ", ".join("%s %d" % kv for kv in sorted(compte.items()))))
    if "--freeze" in sys.argv and neuf:
        for rid, items in neuf.items():
            salles.setdefault(rid, []).extend(items)
        with open(LIVRES, "w", encoding="utf-8") as f:
            f.write('{"salles": {\n' + ",\n".join(json.dumps(k, ensure_ascii=False) + ": " + json.dumps(v, ensure_ascii=False, separators=(",", ":"))
                                                    for k, v in sorted(salles.items())) + "\n}}\n")
        print("mécanismes : écrits dans outremonde_mecaniques_livres.txt (livrés)")
    return compte
