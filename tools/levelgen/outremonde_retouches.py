"""2.228 : les salles retouchées dans l'éditeur du jeu (pause › Carte › Mode admin › « Éditer cette salle ») remises
dans le monde à chaque génération (docs/OUTREMONDE_VOYAGE.md, « Éditer une salle »).

Une retouche (tools/levelgen/retouches/<salle>.json, tirée du serveur par tools/release/pull_retouches.sh) remplace tout
ce que la salle possède : ses objets (la plus petite salle qui tient leur milieu, un recoin deux tuiles plus profond :
la règle du jeu, Layout::roomAt, et du serveur) et les événements qu'ils lancent. Les identifiants sont refaits ici, car
ceux du générateur changent d'une génération à l'autre :
  - un objet que les sauvegardes nomment (fragment_x_y, coeur_x_y…) garde son nom s'il était dans la salle ;
  - sinon, un objet à la même place et du même type qu'un objet de la salle reprend l'identifiant de celui-ci (les liens
    venus d'autres salles tiennent) ;
  - un objet d'une retouche d'avant de la même salle (rt_<salle>_<n>) garde le sien ;
  - sinon il devient rt_<salle>_<n>, un numéro que rien d'autre ne porte.
Rien n'est cru : un fichier mal formé, ou un objet hors de sa salle, arrête la génération.

python3 tools/levelgen/outremonde_retouches.py : l'essai de ce module.
"""

import json
import os
import re
import sys

DOSSIER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "retouches")
ID = re.compile(r"^[A-Za-z0-9_.:-]{1,64}$")
TYPE = re.compile(r"^[a-z0-9_]{1,48}$")
MOT = re.compile(r"^[a-z0-9_]{1,40}$")
NOMMES = re.compile(r"^(fragment|coeur|tablette|relique|balise|gardien|[a-z]+)_-?\d+_-?\d+$")


def boite(m):
    x, y, w, h = m["rect"]
    return (x, y, w, h + (32 if m["id"].startswith("recoin_") else 0))


def salle_de(salles, px, py):
    """L'identifiant de la plus petite salle qui tient le point (Layout::roomAt), None hors de toute salle."""
    best, aire = None, 0
    for m in salles:
        x, y, w, h = boite(m)
        if x <= px < x + w and y <= py < y + h and (best is None or w * h < aire):
            best, aire = m["id"], w * h
    return best


def milieu(o):
    x, y, w, h = o["rect"]
    return x + w / 2, y + h / 2


def lire(chemin, salles_ids):
    """Une retouche telle que le serveur la garde, vérifiée : ses objets et événements bien formés (sinon : sys.exit)."""
    def non(pourquoi):
        sys.exit("%s : %s. Rien n'a été écrit." % (os.path.relpath(chemin), pourquoi))
    try:
        with open(chemin, encoding="utf-8") as f:
            r = json.load(f)
    except (OSError, ValueError) as e:
        non("illisible (%s)" % e)
    if not isinstance(r, dict) or r.get("format") != "cosmic-outremonde-retouche":
        non("pas une retouche")
    if not isinstance(r.get("id"), int) or r["id"] <= 0 or r.get("room") not in salles_ids:
        non("son numéro ou sa salle ne vont pas (salle %r)" % r.get("room"))
    objets, evenements = r.get("objects"), r.get("events")
    if not isinstance(objets, list) or not 0 < len(objets) <= 4000 or not isinstance(evenements, list) or len(evenements) > 500:
        non("ses listes d'objets et d'événements ne vont pas")
    vus = set()
    for o in objets:
        ok = isinstance(o, dict) and isinstance(o.get("id"), str) and ID.match(o["id"]) and isinstance(o.get("type"), str) and TYPE.match(o["type"])
        ok = ok and isinstance(o.get("rect"), list) and len(o["rect"]) == 4 and all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in o["rect"])
        ok = ok and o["rect"][2] > 0 and o["rect"][3] > 0 and isinstance(o.get("props", {}), dict) and isinstance(o.get("layer", "gameplay"), str)
        if not ok or o["id"] in vus:
            non("un objet est mal formé ou en double (%r)" % (o.get("id") if isinstance(o, dict) else o))
        vus.add(o["id"])
    for e in evenements:
        ok = isinstance(e, dict) and isinstance(e.get("id"), str) and ID.match(e["id"]) and e.get("source") in vus
        ok = ok and isinstance(e.get("trigger"), str) and MOT.match(e["trigger"]) and isinstance(e.get("actions"), list)
        ok = ok and all(isinstance(a, dict) and isinstance(a.get("type"), str) and MOT.match(a["type"]) for a in e["actions"])
        if not ok:
            non("un événement est mal formé ou part d'un objet absent (%r)" % (e.get("id") if isinstance(e, dict) else e))
    return r


def renommer(v, nouveaux):
    """`v` où chaque identifiant (seul ou dans une liste « a,b ») passe sous son nouveau nom."""
    if isinstance(v, dict):
        return {k: renommer(w, nouveaux) for k, w in v.items()}
    if isinstance(v, list):
        return [renommer(w, nouveaux) for w in v]
    if isinstance(v, str) and any(p in nouveaux for p in v.split(",")):
        return ",".join(nouveaux.get(p, p) for p in v.split(","))
    return v


def appliquer(objets, evenements, salles, retouches):
    """Remet chaque retouche dans le monde (listes changées en place). Rend {salle: numéro de la retouche} et les liens
    d'autres salles vers un objet qui n'y est plus (à dire)."""
    appliquees, perdus = {}, []
    for r in sorted(retouches, key=lambda r: r["room"]):
        salle = r["room"]
        m = next(x for x in salles if x["id"] == salle)
        for o in r["objects"]:
            if salle_de(salles, *milieu(o)) != salle:
                sys.exit("retouche %d de %s : l'objet %s n'est plus dans la salle (le monde a changé autour ?). Rien n'a été écrit."
                         % (r["id"], salle, o["id"]))
        siens = [o for o in objets if salle_de([x for x in salles if _touche(x, m)], *milieu(o)) == salle]
        ids_siens = {o["id"] for o in siens}
        libres = {(o["type"], tuple(round(v) for v in o["rect"])): o["id"] for o in siens}
        ailleurs = {o["id"] for o in objets} - ids_siens
        nouveaux = {}
        for o in r["objects"]:  # d'abord ce qui garde son nom : nommé par sa place, ou d'une retouche d'avant de la salle
            if (NOMMES.match(o["id"]) and o["id"] in ids_siens) or (o["id"].startswith("rt_%s_" % salle) and o["id"] not in ailleurs):
                nouveaux[o["id"]] = o["id"]
        pris = set(nouveaux.values())
        for o in r["objects"]:  # puis ce qui est à la place d'un objet de la salle
            cle = (o["type"], tuple(round(v) for v in o["rect"]))
            if o["id"] not in nouveaux and libres.get(cle) and libres[cle] not in pris:
                nouveaux[o["id"]] = libres[cle]
                pris.add(libres[cle])
        n = 0
        for o in r["objects"]:  # le reste : un nom neuf, jamais un déjà pris
            if o["id"] not in nouveaux:
                while "rt_%s_%d" % (salle, n) in pris or "rt_%s_%d" % (salle, n) in ailleurs:
                    n += 1
                nouveaux[o["id"]] = "rt_%s_%d" % (salle, n)
                pris.add(nouveaux[o["id"]])
        if pris & ailleurs:
            sys.exit("retouche %d de %s : %s est déjà un objet d'une autre salle. Rien n'a été écrit." % (r["id"], salle, sorted(pris & ailleurs)[0]))
        # à la place du premier objet de la salle dans la liste : le reste du monde garde son ordre
        ou = next((i for i, o in enumerate(objets) if o["id"] in ids_siens), len(objets))
        objets[:] = [o for o in objets[:ou] if o["id"] not in ids_siens] + [
            {"layer": "gameplay", "props": {}, **renommer(o, nouveaux), "id": nouveaux[o["id"]]}  # le générateur lit props partout
            for o in r["objects"]] + [o for o in objets[ou:] if o["id"] not in ids_siens]
        evenements[:] = [e for e in evenements if e["source"] not in ids_siens]
        for n, e in enumerate(r["events"]):
            evenements.append({**renommer(e, nouveaux), "id": "rt_%s_e%d" % (salle, n)})  # d'aucune sauvegarde : refaits
        if "reussie" in m:  # ce qui dit la salle réussie : seulement ce qui y est encore
            rs = renommer(m["reussie"], nouveaux)
            if rs.get("source") not in pris:
                del m["reussie"]
            else:
                rs["objets"] = {k: v for k, v in rs.get("objets", {}).items() if k in pris}
                m["reussie"] = rs
        partis = ids_siens - pris
        for e in evenements:
            for a in e["actions"]:
                perdus += ["%s → %s" % (e["source"], t) for t in (a.get("target") or "").split(",") if t in partis]
        appliquees[salle] = r["id"]
    return appliquees, perdus


def _touche(a, b):
    ax, ay, aw, ah = boite(a)
    bx, by, bw, bh = boite(b)
    return ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah


def charger(salles_ids):
    """Les retouches du dossier, une par salle (la plus récente : le dossier n'en garde qu'une)."""
    if not os.path.isdir(DOSSIER):
        return []
    return [lire(os.path.join(DOSSIER, n), salles_ids) for n in sorted(os.listdir(DOSSIER)) if n.endswith(".json")]


def _essai():
    salles = [{"id": "a", "rect": [0, 0, 100, 100], "reussie": {"source": "o2", "trigger": "cleared", "objets": {"o3": None}}},
              {"id": "b", "rect": [100, 0, 100, 100]}, {"id": "recoin_c", "rect": [10, 60, 20, 40]}]
    objets = [{"id": "o1", "type": "solid", "rect": [0, 90, 100, 10]}, {"id": "o2", "type": "combat_zone", "rect": [0, 0, 100, 90]},
              {"id": "o3", "type": "door", "rect": [80, 40, 10, 40]}, {"id": "fragment_50_50", "type": "shard", "rect": [45, 45, 10, 10]},
              {"id": "o9", "type": "solid", "rect": [100, 90, 100, 10]}, {"id": "o8", "type": "lever", "rect": [150, 50, 10, 10]},
              {"id": "o7", "type": "shard", "rect": [15, 90, 10, 10]}]  # o7 : dans le recoin (plus petit), pas dans a
    evenements = [{"id": "ev1", "source": "o8", "trigger": "activated", "actions": [{"type": "open", "target": "o3"}]},
                  {"id": "ev2", "source": "o2", "trigger": "cleared", "actions": [{"type": "open", "target": "o3"}]}]
    r = {"id": 7, "room": "a", "objects": [
        {"id": "o1", "type": "solid", "rect": [0, 90, 100, 10]},          # même place : garde o1
        {"id": "fragment_50_50", "type": "shard", "rect": [60, 20, 10, 10]},  # déplacé : garde son nom (sauvegardes)
        {"id": "o9", "type": "spikes", "rect": [20, 80, 30, 10]},        # nouveau, et o9 est d'une autre salle : rt_a_1
        {"id": "o40", "type": "combat_zone", "rect": [0, 0, 90, 90], "props": {"doors": "o9"}},
        {"id": "rt_a_0", "type": "shard", "rect": [70, 20, 10, 10]}],   # d'une retouche d'avant : garde son nom
        "events": [{"id": "ev5", "source": "o40", "trigger": "cleared", "actions": [{"type": "kill", "target": "o9,o1"}]}]}
    appliquees, perdus = appliquer(objets, evenements, salles, [r])
    ids = {o["id"]: o for o in objets}
    assert appliquees == {"a": 7}
    assert set(ids) == {"o1", "fragment_50_50", "rt_a_0", "rt_a_1", "rt_a_2", "o9", "o8", "o7"}, sorted(ids)
    assert ids["fragment_50_50"]["rect"] == [60, 20, 10, 10] and ids["rt_a_2"]["props"] == {"doors": "rt_a_1"}
    assert [e["id"] for e in evenements] == ["ev1", "rt_a_e0"] and evenements[1]["actions"][0]["target"] == "rt_a_1,o1"
    assert evenements[1]["source"] == "rt_a_2"
    assert "reussie" not in salles[0]  # sa zone de combat d'origine n'y est plus
    assert perdus == ["o8 → o3"], perdus  # le levier de b ouvrait une porte qui n'y est plus : dit
    print("outremonde_retouches : essai réussi")


if __name__ == "__main__":
    _essai()
