"""Les astres de la Mer de nuages (1er janvier) : les trois mécaniques du moteur encore absentes de la région, posées à côté du
chemin, jamais dessus, dans les salles ordinaires (ni cachée, ni balise, ni halte, ni arène de boss, ni salle d'un seigneur).

outremonde.py appelle poser(R, G) au début de peupler_nuages, avant les créatures (elles évitent ce qui est posé ici). Ses propres
tirages (« outremonde nuages astres <salle> ») : rien de ce qui a été posé avant ne bouge. Une salle sur cinq environ reçoit l'une
des trois épreuves, toujours au-dessus d'un nuage qui ne bouge pas (R.nuages) où Nova se tient déjà :

  - « lune » : une mini-planète (mini_planet) au-dessus du nuage, le bas de son champ à 5 tuiles de son dessus (un saut y entre) ;
    sa ceinture d'éclats, sauf le haut. Un saut assez fort ou la chute hors du champ la ramène au nuage, juste dessous ;
  - « ancres » : deux points de grappin (grapple_point) au-dessus du vide entre deux nuages voisins (8 à 18 tuiles), des éclats
    sous eux ; le vide lui-même reste franchissable comme avant (rien n'est posé sur le saut) ;
  - « envers » : une dalle de banc de nuage à 9 tuiles au-dessus du nuage et, sous elle, une zone de gravité inversée
    (gravity_zone) dont le bas est à 4 tuiles du nuage : debout sur le nuage, Nova n'y est pas ; un saut l'y fait tomber vers le
    haut, sous la dalle, où l'attendent des éclats ; un saut (vers le bas) hors de la zone la rend au nuage.

Toujours jouable : rien n'est posé sur un passage (R.calmes), ni là où se trouve déjà un objet de la salle (nuage, mur, porte,
trésor, danger, courant) : le champ d'une planète est vide, la colonne au-dessus du nuage d'un pont renversé aussi (aucun escalier
n'en part). Une ancre ne tient ni ne bloque rien : le vide reste franchissable comme avant. Nova sort toujours d'une planète par un
saut et d'une zone inversée par un saut vers le bas, au-dessus de son nuage. tests/test_nuages_astres.cpp relit le monde et
vérifie, pour chaque épreuve posée, le nuage d'où Nova l'atteint et le vide du champ de chaque planète.
"""
import atexit
import collections
import math
import random

import outremonde_secrets as S

CHANCE = {"lune": 0.08, "ancres": 0.08, "envers": 0.07}  # tirées dans cet ordre ; au plus une par salle
LUNE = "#d8e4ff"
BANC = "cloud_bank"
IGNORE = {"light", "emitter", "dark_zone", "camera_zone", "combat_zone", "trigger", "secret_area", "decor"}  # rien de tenu ni de dangereux
BILAN = collections.Counter()
atexit.register(lambda: BILAN and print("nuages astres : " + ", ".join("%s %d" % kv for kv in sorted(BILAN.items()))))


def _libre(R, G, ici, x0, y0, x1, y1, pris=False):
    """Rien dans [x0, x1) × [y0, y1) (en tuiles) : ni un objet de la salle (nuage, mur, danger, courant…), ni un passage ; avec
    `pris`, rien non plus de ce que la salle a réservé (R.free : ses arcs de saut)."""
    T = G.T
    if x0 < R.X0 + 2 or x1 > R.x1 - 2 or y0 < R.Y0 + 3 or y1 > R.F - 3:
        BILAN["refus bord"] += 1
        return False
    if pris and not R.free(x0, y0, x1, y1):
        BILAN["refus pris"] += 1
        return False
    a, b, c, e = x0 * T, y0 * T, x1 * T, y1 * T
    for o in ici:
        x, y, w, h = o["rect"]
        if o["type"] not in IGNORE and a < x + w and x < c and b < y + h and y < e:
            BILAN["refus " + o["type"]] += 1
            return False
    if any(a < x + w and x < c and b < y + h and y < e for x, y, w, h in R.calmes):
        BILAN["refus passage"] += 1
        return False
    return True


def _lune(R, G, rng, ici, nuages):
    L, T = G.L, G.T
    essais = [(n, rf, dx, g) for n in rng.sample(nuages, len(nuages)) for rf in (6, 5, 4) for g in (5, 4, 6) for dx in (0, -1, 1, -2, 2)]
    for (x0, x1, y), rf, dx, g in essais:  # the field's bottom g tiles over the cloud, its centre dx from the cloud's (still over it)
        cx, cy = (x0 + x1) / 2 + dx, y - g - rf
        if not x0 + 1 <= cx <= x1 - 1:
            continue
        if not _libre(R, G, ici, int(cx - rf - 1), int(cy - rf - 1), int(math.ceil(cx + rf + 1)), y - 3):
            continue
        core = rng.choice((24, 28, 32))
        L.obj("mini_planet", [(cx - rf) * T, (cy - rf) * T, 2 * rf * T, 2 * rf * T], "gameplay",
              {"core": core, "spin": rng.choice((-12, -8, 8, 12))})
        R.take(int(cx - rf - 1), int(cy - rf - 1), int(math.ceil(cx + rf + 1)), y - 3)
        ceinture = core / T + 1.6
        for k in range(8):  # the belt, but its top (out of reach but by the planet itself)
            a = 2 * math.pi * k / 8 + math.pi / 8
            if math.sin(a) > -0.5:
                L.shard(cx + ceinture * math.cos(a), cy + ceinture * math.sin(a))
        L.light(cx, cy, LUNE, 40 + rf * 12, 0.05)
        return 1
    return 0


def _ancres(R, G, rng, ici, nuages):
    L = G.L
    tries = sorted(nuages)
    paires = [(a1, b0, min(ay, by) - h) for (a0, a1, ay), (b0, b1, by) in zip(tries, tries[1:]) if 7 <= b0 - a1 <= 20
              for h in (7, 6, 8, 9)]
    for a1, b0, y in rng.sample(paires, len(paires)):
        xs = (a1 + (b0 - a1) / 3, a1 + 2 * (b0 - a1) / 3)
        if not all(_libre(R, G, ici, int(x) - 2, y - 2, int(x) + 3, y + 3) for x in xs):
            continue
        for x in xs:
            L.obj("grapple_point", [x * G.T - 12, y * G.T - 12, 24, 24])
            R.take(int(x) - 2, y - 2, int(x) + 3, y + 3)
        for x in xs:
            L.shard(x, y + 3)
        return 1
    return 0


def _envers(R, G, rng, ici, nuages):
    L, T = G.L, G.T
    for (x0, x1, y), h, m in [(n, h, m) for n in rng.sample(nuages, len(nuages)) for h in (9, 8, 10) for m in (2, 1, 3)]:
        a, b, ys = x0 - m, x1 + m, y - h
        if not _libre(R, G, ici, a - 1, ys - 3, b + 1, y - 3):
            continue
        L.solid(a, ys, b, ys + 1, BANC, deco=False)
        L.obj("gravity_zone", [a * T, (ys + 1) * T, (b - a) * T, (y - 4 - ys - 1) * T], "gameplay", {"active": True})
        R.take(a - 1, ys - 3, b + 1, y - 3)
        for k in range(3):
            L.shard(a + 1.5 + k * (b - a - 3) / 2, ys + 2)
        return 1
    return 0


_livres = {}


def livres(R, G):
    """Ce que les recoins et les mécanismes livrés posent plus tard dans la salle (outremonde_secrets, outremonde_mecaniques) :
    leur place est gardée, rien ne s'y pose."""
    T = G.T
    if "salles" not in _livres:
        _livres["salles"] = S._charger().get("salles", {})
    ox, oy = G.SEUIL[0] * G.CW * T, G.SEUIL[1] * G.CH * T
    out = [{"type": o["type"], "rect": [o["rect"][0] + ox - 1, o["rect"][1] + oy - 1, o["rect"][2] + 2, o["rect"][3] + 2]}
           for item in _livres["salles"].get(R.id, []) for o in item["objets"] if o["type"] not in S.CALMES]
    out += [{"type": "mecanisme livré", "rect": [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T]}
            for x0, y0, x1, y1 in S.mecaniques_livrees(G, R.id)]
    return out


SORTES = (("lune", _lune), ("ancres", _ancres), ("envers", _envers))


def poser(R, G):
    """Au plus une épreuve dans la salle ; le nombre posé (0 ou 1)."""
    d = G.L.data
    nuages = [n for n in getattr(R, "nuages", []) if n[1] - n[0] >= 4]
    if not nuages:
        return 0
    rng = random.Random("outremonde nuages astres " + R.id)
    tirage = rng.random()
    seuil = 0.0
    for nom, faire in SORTES:
        seuil += CHANCE[nom]
        if tirage < seuil:
            box = [R.x0 * G.T, R.y0 * G.T, R.x1 * G.T, R.y1 * G.T]
            ici = [o for o in d["objects"] if box[0] <= o["rect"][0] + o["rect"][2] / 2 < box[2]
                   and box[1] <= o["rect"][1] + o["rect"][3] / 2 < box[3]]
            garde = [o["rect"] for o in livres(R, G)]  # a nook delivered may take a cloud's place
            ici += livres(R, G)
            nuages = [(x0, x1, y) for x0, x1, y in nuages if not any(
                x0 * G.T - 16 < x + w and x < x1 * G.T + 16 and (y - 1) * G.T < yy + h and yy < (y + 6) * G.T for x, yy, w, h in garde)]
            n = faire(R, G, rng, ici, nuages)
            BILAN[nom + (" posée" if n else " sans place")] += 1
            for autre, refaire in SORTES:  # no room for it: another of the three, if one fits
                if n or autre == nom:
                    continue
                n = refaire(R, G, rng, ici, nuages)
                BILAN[autre + (" posée à la place" if n else " sans place")] += 1
            return n
    return 0
