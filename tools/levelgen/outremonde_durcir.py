"""Un platforming plus dur dans les salles ordinaires de L'Outremonde (le chantier « plus dur », 30 décembre).

outremonde.py appelle poser(G, premier) une fois, quand tout le reste est posé (les salles, Garnir, les recoins des formes,
les mécanismes des régions, les plans des armures) : ce qui est fait ici vient après tout. `premier` : le premier objet
des recoins ; ni eux ni rien de posé après eux n'est touché (ils sont livrés tels quels, et rien d'ici ne s'en approche).

Dans chaque salle ordinaire (« salle », sans type du catalogue, ni cachée), avec son propre hasard (« durcir » + la salle) :
  * les branches (oneway) rapetissent : un saut plus juste, des sauts plus longs entre elles ;
  * certaines s'effritent (crumble_platform), d'autres suivent un rythme (beat_platform) ou glissent d'un bord à l'autre
    de leur ancienne place (moving_platform) ;
  * des pointes au sol, en bandes qu'on saute d'un appui sûr à l'autre, sous les sauts.
Ce qui change ne fait jamais qu'ôter : une plateforme reste dans sa place d'avant (elle rapetisse, elle glisse dedans),
aucune ne s'ajoute, aucun objet gardé ne bouge ni ne change de nom, et rien n'atteint plus haut ou plus loin qu'avant (les
recoins des formes restent hors d'atteinte de Nova). Rien hors de l'intérieur de la salle (ni au ras du sol ni au
plafond : les nuages-trappes des puits des Nuages), près d'une porte, d'un trou, d'une balise, d'une place livrée
(coffres, cages des formes, recoins), ni sous une créature, ni sur une plateforme qui porte quelque chose.

La difficulté monte avec la profondeur : NIVEAU (la région) et, dans une région, la profondeur de la salle depuis le Seuil.
Les Racines restent abordables. EPARGNEES : les salles qu'une preuve a refusées, revenues à leur version d'avant.

    python3 tools/levelgen/outremonde_durcir.py mesure <dossier data/outremonde>   — les mesures d'un monde, par région
    OM_SANS_DURCIR=1 python3 tools/levelgen/outremonde.py                         — le monde sans cette passe (comparer)
"""
import json
import math
import os
import random
import sys

T = 16
# 0 : rien ne change ; 1 : le plus dur. L'ordre des régions, de la surface au fond.
NIVEAU = {"racines": 0.3, "nuages": 0.4, "sables": 0.5, "forge": 0.6, "conduits": 0.65, "lacs": 0.7, "cite": 0.75,
          "jardins": 0.8, "galeries": 0.85, "archipel": 0.9, "ciel": 0.92, "cristal": 0.95, "coeur": 1.0}
MONTEE_REGION = 0.15  # ce que la profondeur ajoute, de la première salle d'une région à sa plus profonde
# Les salles revenues à leur version d'avant : le solveur n'y trouvait plus une course qu'il trouvait avant (30 décembre,
# budget de 2 min : r6_51 E0 → H0, B0 → H0, B1 → B0 ; r-4_41 B0 → O0, B0 → E0).
EPARGNEES = {"r6_51", "r-4_41"}
DECOR = {"decor", "background", "foreground", "bg_decor", "fg_decor"}
HORS_JEU = {"light", "room", "camera_zone", "music_zone", "dark_zone", "parallax", "emitter", "sign"}
ZONES = {"combat_zone", "trigger", "secret_area", "secret", "wind_zone"}  # ce qui n'occupe pas le sol
PORTE_RIEN = {"shard", "trigger", "secret_area", "solid", "oneway", "crumble_platform", "moving_platform", "beat_platform",
              "vanish_floor", "combat_zone", "liquid", "damage_zone", "gravity_zone", "wind_zone"}  # rien qui se tienne dessus
PLATEFORMES = {"oneway", "crumble_platform", "moving_platform", "beat_platform", "vanish_floor"}
PIEGES = {"spikes", "laser", "damage_zone", "crusher", "saw", "thorns", "fire_jet", "geyser"}
SAUT_SOL = 6  # tuiles : la plus large bande de pointes (un saut sans élan de trop en porte 6,3)


def tuiles(r):
    x, y, w, h = r
    return math.floor(x / T), math.floor(y / T), math.ceil((x + w) / T), math.ceil((y + h) / T)


def touche(a, b):
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


def niveau(G, rid, profondeurs):
    reg = G.region(rid)
    lo, hi = profondeurs.get(reg, (0, 0))
    p = (G.depth.get(rid, lo) - lo) / (hi - lo) if hi > lo else 0
    return min(1.0, NIVEAU.get(reg, 0.5) + MONTEE_REGION * p)


def poser(G, premier):
    """Durcit les salles ordinaires. Rend {région: {ce qui a changé: combien}}. OM_SANS_DURCIR=1 : rien (la référence)."""
    if os.environ.get("OM_SANS_DURCIR") == "1":
        return {}
    L, d = G.L, G.L.data
    objets = d["objects"]
    meta = {m["id"]: m for m in G.meta_rooms}
    hidden = set(G.hidden)
    ordinaires = sorted(r for r, m in meta.items() if r in G.rooms and "type" not in m and m["kind"] == "salle"
                        and r not in hidden and r not in EPARGNEES)
    profondeurs = {}
    for r in ordinaires:
        reg, p = G.region(r), G.depth.get(r, 0)
        lo, hi = profondeurs.get(reg, (p, p))
        profondeurs[reg] = (min(lo, p), max(hi, p))
    index = {}
    for k, o in enumerate(objets):
        a, b, c, e = tuiles(o["rect"])
        for cx in range(a // G.CW, (c - 1) // G.CW + 1):
            for cy in range(b // G.CH, (e - 1) // G.CH + 1):
                index.setdefault((cx, cy), []).append(k)
    cites = set()  # ce qu'un événement ou un autre objet nomme : il garde sa forme
    for e in d["events"]:
        cites.add(e.get("source"))
        for a in e.get("actions", []):
            cites.update(str(a.get("target") or "").split(","))
    for o in objets:
        for key in ("doors", "waves", "targets", "target", "group_of"):
            v = (o.get("props") or {}).get(key)
            if isinstance(v, str):
                cites.update(v.split(","))
    passages = [tuiles(p["rect"]) for p in getattr(G, "passages", []) if p.get("rect")]
    styles = {}  # région -> le style des dalles qui s'effritent qu'elle a déjà
    for o in objets:
        if o["type"] == "crumble_platform" and (o.get("props") or {}).get("style"):
            x, y = o["rect"][0] / T, o["rect"][1] / T
            r = G.room_of.get((int(x) // G.CW, int(y) // G.CH))
            if r:
                styles.setdefault(G.region(r), (o["props"]["style"]))
    compte = {}
    nouveaux = []
    for rid in ordinaires:
        R = G.rooms[rid]
        k = niveau(G, rid, profondeurs)
        reg = G.region(rid)
        rng = random.Random("durcir " + rid)
        boite = (R.x0, R.y0, R.x1, R.y1 + 1)  # et la rangée du sol, sous la salle
        vus, mien = set(), []
        for cx in range(R.x0 // G.CW, R.x1 // G.CW):
            for cy in range(R.y0 // G.CH, R.y1 // G.CH + 1):
                for i in index.get((cx, cy), []):
                    if i not in vus and touche(tuiles(objets[i]["rect"]), boite):
                        vus.add(i)
                        mien.append(i)
        mien.sort()
        reserve = [G.porte(R, side, sol) for side, sol in R.doors] + [G.trou(R, hx, way) for hx, way in R.holes]
        reserve += [(R.x0 + a - 2, R.F - 8, R.x0 + b + 2, R.F) for a, b in G.places(R)]
        reserve += [tuiles(z) for z in R.calmes]
        reserve += [(a - 4, b - 4, c + 4, e + 4) for a, b, c, e in passages if touche((a, b, c, e), boite)]
        if R.balise is not None:
            reserve.append((R.balise - 6, R.F - 8, R.balise + 6, R.F))
        reserve += [(a - 3, b - 3, c + 3, e + 3) for a, b, c, e in (tuiles(objets[i]["rect"]) for i in mien if i >= premier)]
        jeu = [i for i in mien if objets[i].get("layer") not in DECOR and objets[i]["type"] not in HORS_JEU]
        n = compte.setdefault(reg, {})

        def porte_quelque_chose(i, a, b, c):
            """Une chose posée dessus (sauf les éclats) : la plateforme garde sa forme."""
            for j in jeu:
                if j == i or objets[j]["type"] in PORTE_RIEN:
                    continue
                p, q, r_, s = tuiles(objets[j]["rect"])
                if p < c and a < r_ and b - 1 <= s <= b and q < b:
                    return True
            return False

        # 1. les branches : plus petites, et certaines s'effritent, suivent un rythme ou glissent.
        for i in jeu:
            o = objets[i]
            if i >= premier or o["type"] not in ("oneway", "crumble_platform") or o["id"] in cites or o["rect"][3] != T:
                continue
            seche = o["type"] == "crumble_platform"  # déjà une dalle qui cède : elle rapetisse, sans plus
            a, b, c, e = tuiles(o["rect"])
            w = c - a
            if w < (4 if seche else 3) or not (R.Y0 <= b < R.F - 1 and R.x0 <= a and c <= R.x1) or any(touche((a - 1, b - 4, c + 1, e + 1), z) for z in reserve) or porte_quelque_chose(i, a, b, c):
                continue
            neuf = max(2 if k >= 0.45 else 3, round(w * (1 - 0.55 * k)))
            if neuf < w:
                gauche = a + rng.randint(0, w - neuf) if w - neuf > 1 else a + (w - neuf) // 2
                o["rect"] = [gauche * T, o["rect"][1], neuf * T, T]
                n["rapetissees"] = n.get("rapetissees", 0) + 1
                n["tuiles_otees"] = n.get("tuiles_otees", 0) + w - neuf
            else:
                gauche = a
            tirage = rng.random()
            if seche:
                continue
            style = (o.get("props") or {}).get("style")
            if tirage < 0.05 + 0.3 * k:
                o.update(type="crumble_platform", layer="gameplay",
                         props={"delay": round(0.45 - 0.2 * k, 2), "respawn": 3.0, **({"style": styles[reg]} if reg in styles else {})})
                n["effritees"] = n.get("effritees", 0) + 1
            elif k >= 0.45 and tirage < 0.05 + 0.45 * k:
                o.update(type="beat_platform", layer="gameplay",
                         props={"period": 3.0, "on": round(1.9 - 0.5 * k, 2), "offset": round((gauche % 6) * 0.5, 2), "warn": 0.6})
                n["rythme"] = n.get("rythme", 0) + 1
            elif k >= 0.4 and tirage < 0.05 + 0.6 * k and w - neuf >= 2:
                # dans sa place d'avant, d'un bord à l'autre : elle ne porte jamais Nova plus loin qu'avant
                o["rect"] = [a * T, o["rect"][1], neuf * T, T]
                o.update(type="moving_platform", layer="gameplay",
                         props={"dx": (w - neuf) * T, "dy": 0, "speed": round(40 + 30 * k), "wait": 0.5,
                                "phase": round(rng.random(), 2), "active": True, "triggered": False, "oneway": True,
                                **({"style": style} if style else {})})
                n["glissantes"] = n.get("glissantes", 0) + 1

        # 2. des pointes au sol, sous les sauts : des bandes qu'on saute d'un appui sûr à l'autre.
        if reg == "nuages":  # le bas d'une salle des Nuages est un trou noir : pas de sol
            continue
        sols = [tuiles(objets[i]["rect"]) for i in jeu if objets[i]["type"] == "solid"]
        sol_ok = lambda x: any(p <= x < r_ and q <= R.F < s for p, q, r_, s in sols)
        gene = [tuiles(objets[i]["rect"]) for i in jeu if objets[i]["type"] not in ZONES
                and (objets[i]["type"] != "solid" or tuiles(objets[i]["rect"])[1] < R.F)]
        creatures = [tuiles(objets[i]["rect"]) for i in jeu if objets[i]["type"] == "enemy"]
        libre = []
        for x in range(R.X0 + 3, R.x1 - 3):
            col = (x, R.F - 3, x + 1, R.F)
            libre.append(sol_ok(x) and not any(touche(col, z) for z in reserve) and not any(touche(col, z) for z in gene)
                         and not any(touche((x - 1, R.F - 3, x + 2, R.F), z) for z in creatures))
        large = min(SAUT_SOL, 2 + round(3 * k) + (rng.random() < k))
        appui = max(2, 4 - round(2 * k))
        x, xs = 0, list(range(R.X0 + 3, R.x1 - 3))
        while x < len(xs):
            if not libre[x]:
                x += 1
                continue
            y = x
            while y < len(xs) and libre[y]:
                y += 1
            # [x, y) : un sol libre ; un appui sûr à chaque bout, des bandes entre
            p = x + appui
            while p + large + appui <= y:
                if rng.random() < 0.45 + 0.55 * k:
                    nouveaux.append((xs[p], xs[p] + large, R.F, 2 if k >= 0.75 else 1))
                    n["pointes"] = n.get("pointes", 0) + large
                    p += large + appui
                else:
                    p += appui + 1
            x = y
    for x0, x1, sol, degats in nouveaux:
        L.spikes(x0, x1, sol, damage=degats)
    return compte


# ---------------------------------------------------------------------------------------------------------------------
# Les mesures (le rapport) : par région, l'écart moyen des sauts, la taille moyenne des plateformes, les pièges.

def mesurer(dossier):
    salles, objets = [], []
    for nom in sorted(os.listdir(dossier)):
        if not nom.endswith(".json") or nom.startswith(("film", "monde", "objets", "antichambre")):
            continue
        with open(os.path.join(dossier, nom), encoding="utf-8") as f:
            j = json.load(f)
        salles += (j.get("metadata", {}).get("outremonde") or {}).get("rooms", []) if "metadata" in j else []
        objets += j.get("objects", [])
    salles = {m["id"]: m for m in salles if m.get("kind") == "salle" and "type" not in m}
    boites = {r: tuiles(m["rect"]) for r, m in salles.items()}
    grille = {}
    for r, (a, b, c, e) in boites.items():
        for cx in range(a // 72, (c - 1) // 72 + 1):
            for cy in range(b // 40, (e - 1) // 40 + 1):
                grille[(cx, cy)] = r
    par = {}
    for o in objets:
        a, b, c, e = tuiles(o["rect"])
        r = grille.get((((a + c) // 2) // 72, ((b + e) // 2) // 40))
        if r:
            par.setdefault(r, []).append(o)
    out = {}
    for r, os_ in par.items():
        reg = salles[r]["region"]
        m = out.setdefault(reg, {"salles": 0, "plateformes": 0, "largeur": 0, "sauts": 0, "ecart": 0, "pieges": 0, "pointes": 0})
        m["salles"] += 1
        pl = [tuiles(o["rect"]) for o in os_ if o["type"] in PLATEFORMES]
        m["plateformes"] += len(pl)
        m["largeur"] += sum(c - a for a, b, c, e in pl)
        for a, b, c, e in pl:  # le saut jusqu'à la plus proche voisine à hauteur voisine (±3 tuiles), sans recouvrement
            g = [max(p - c, a - r_) for p, q, r_, s in pl if abs(q - b) <= 3 and (p, q) != (a, b) and (p >= c or r_ <= a)]
            if g:
                m["sauts"] += 1
                m["ecart"] += min(g)
        for o in os_:
            if o["type"] in PIEGES or (o["type"] == "liquid" and (o.get("props") or {}).get("kind") in ("lava", "acid")):
                m["pieges"] += 1
            if o["type"] == "spikes":
                m["pointes"] += round(o["rect"][2] / T)
    return out


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "mesure":
        out = mesurer(sys.argv[2])
        print(json.dumps(out, ensure_ascii=False, indent=1) if "--json" in sys.argv else "")
        if "--json" not in sys.argv:
            print("%-10s %6s %12s %10s %8s %8s" % ("région", "salles", "écart saut", "largeur", "pièges", "pointes"))
            for reg in NIVEAU:
                m = out.get(reg)
                if m:
                    print("%-10s %6d %12.2f %10.2f %8d %8d" % (reg, m["salles"], m["ecart"] / max(1, m["sauts"]),
                                                               m["largeur"] / max(1, m["plateformes"]), m["pieges"], m["pointes"]))
        return 0
    print(__doc__)
    return 1


if __name__ == "__main__":
    sys.exit(main())
