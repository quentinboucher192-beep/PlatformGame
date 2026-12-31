"""2.244 « Les armures des régions » : le plan de chaque armure d'une région ouverte et de quoi la forger
(game/outremonde/Vif.cpp, docs/OUTREMONDE_VIF.md « Les armures »).

outremonde.py appelle poser(G) une fois, quand tout le reste est posé (après les recoins des formes) : seulement des
ajouts, des « om_objet » aux ids nouveaux (leur place), rien d'autre ne bouge.

Par région de ARMURES dont des salles sont dans le monde :

* le plan (« plan_<armure> »), appris dès qu'on le prend : dans une salle cachée de la région (un détour), sinon dans sa
  salle ordinaire la plus profonde ;
* le matériau, PILES piles de PAR_PILE (de quoi forger, et un peu plus), chacune dans une salle ordinaire différente
  de la région, tirées par son nom (« outremonde armures <région> »).

Chaque objet attend sur le dessus d'un sol de la salle (« solid » ou « oneway »), où rien d'autre ne se tient : ni mur,
ni créature, ni liquide, ni objet, ni zone qui a un corps, sur deux tuiles et demie de haut. Une salle sans une telle
place n'en reçoit pas (la suivante dans l'ordre la prend).

Une région fermée reçoit les siens à son ouverture, par la même table : sa session n'a rien à écrire ici, sauf passer
« pret » à vrai, dans data/outremonde/objets.json, pour son plan et son matériau (seuls les objets prêts sont posés ; ceux
qui attendent sont nommés dans la sortie du générateur).
"""
import json
import os
import random

T = 16
# region -> (armour, its material); the same as game/outremonde/Vif.cpp (kArmures). The Unisson (le Cœur) asks two of
# each material: it takes only its plan.
ARMURES = {
    "nuages": ("eclaircie", "perle"),
    "sables": ("croute", "verre"),
    "forge": ("tison", "ferraille"),
    "conduits": ("chaudronne", "ferraille"),
    "lacs": ("conque", "bois"),
    "cite": ("ressort", "cristal"),
    "jardins": ("corolle", "soie"),
    "archipel": ("halo", "pierre"),
    "ciel": ("proue", "ferraille"),
    "cristal": ("facette", "cristal"),
    "galeries": ("veilleuse", "soie"),
    "coeur": ("unisson", None),
}
PILES, PAR_PILE = 4, 2
# What does not take room: the scenery, the zones without a body.
CALMES = ("decor", "light", "emitter", "camera_zone", "secret_area", "combat_zone", "music_zone", "dark_zone", "sign",
          "updraft", "current")
SOLS = ("solid", "oneway")


def touche(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def places(G, R, objets):
    """The spots [x, y] (px, the object's top-left) where a 16 x 16 object waits on a floor of the room, in a fixed order."""
    box = [R.x0 * T, R.y0 * T, (R.x1 - R.x0) * T, (R.y1 - R.y0) * T]
    inside = [o for o in objets if touche(o["rect"], box)]
    durs = [o["rect"] for o in inside if o["type"] not in CALMES]
    out = []
    for o in inside:
        if o["type"] not in SOLS or not o["props"].get("collision", True):
            continue
        x0, top, w, _ = o["rect"]
        for x in range(int(x0) + 8, int(x0 + w) - 24, T):
            obj = [x, top - 28, 16, 16]
            garde = [x - 8, top - 40, 32, 40]  # two tiles and a half over the floor, half a tile on each side
            if not (box[0] + 3 * T <= garde[0] and garde[0] + garde[2] <= box[0] + box[2] - 3 * T and box[1] + 2 * T <= garde[1]):
                continue
            if any(touche(garde, d) for d in durs):
                continue
            out.append(obj)
    return sorted(out, key=lambda p: (p[1], p[0]))


def prets():
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "outremonde", "objets.json"), encoding="utf-8") as f:
        return {o["id"] for o in json.load(f)["objets"] if o.get("pret")}


def poser(G):
    """Rend le résumé : {région: [(salle, objet)]}."""
    L = G.L
    ok = prets()
    meta = {m["id"]: m for m in G.meta_rooms}
    hidden = set(G.hidden)
    pris = {}
    for region, (armure, materiau) in ARMURES.items():
        # 800 salles par région: the rooms its bands add (G.bande_neuve) are not drawn from, or what is delivered would move
        neuve = getattr(G, "bande_neuve", lambda r: False)
        salles = sorted(r for r, m in meta.items() if r in G.rooms and m.get("region") == region and "type" not in m and not neuve(r))
        if not salles:
            continue  # not in the world yet
        cachees = [r for r in salles if r in hidden]
        ordinaires = [r for r in salles if r not in hidden and meta[r]["kind"] == "salle"]
        rng = random.Random("outremonde armures " + region)
        depth = getattr(G, "depth", {})
        profondes = sorted(ordinaires, key=lambda r: (-depth.get(r, 0), r))
        a_poser = [("plan_" + armure, 1, cachees + profondes)]
        if materiau:
            tirees = rng.sample(ordinaires, len(ordinaires))
            for k in range(PILES):
                a_poser.append((materiau, PAR_PILE, tirees[k::PILES]))
        faites = set()
        attend = sorted({o for o, _, _ in a_poser if o not in ok})
        if attend:
            print("  armures : %s ouverte, mais pas encore prêts (objets.json) : %s" % (region, ", ".join(attend)))
        for objet, n, ordre in a_poser:
            if objet not in ok:
                continue
            for rid in ordre:
                if rid in faites:
                    continue
                spots = places(G, G.rooms[rid], L.data["objects"])
                if not spots:
                    continue
                rect = rng.choice(spots)
                L.obj("om_objet", rect, props={"objet": objet, "n": n})
                faites.add(rid)
                pris.setdefault(region, []).append((rid, objet))
                break
            else:
                print("  armures : %s sans place pour %s" % (region, objet))
    return pris
