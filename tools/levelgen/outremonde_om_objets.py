"""L'Outremonde, étape 2 « Vies et objets » : ce que le monde pose pour les objets — les coffres à clés, leurs clés,
l'Épicerie de Lumen au Seuil. Appelé par outremonde.py une fois toutes les salles posées : rien de ce qui existait ne
bouge (les places libres qui restent seulement, un tirage par salle).

Seuls les objets dont l'effet marche (`pret` dans data/outremonde/objets.json) sont posés ; chaque coffre a sa clé
ailleurs dans le monde : une clé de bronze par terre, une clé d'argent par terre ou dans un coffre de bois, une clé de
cristal dans un coffre de fer.
"""
import json
import os
import random

from levelkit import ROOT, T

# What the save names (outremonde.py: its id is its place).
KEPT = {"om_coffre": "coffre", "om_objet": "objet"}

BOIS = [[["eclat", 20]], [["fiole", 1], ["eclat", 10]], [["bombe", 2]], [["orbe", 1], ["eclat", 12]], [["fiole", 2]]]
FER = [[["gfiole", 1], ["eclat", 30]], [["fgivre", 2], ["eclat", 25]], [["etoile", 1]], [["bombe", 3], ["eclat", 20]]]
CRISTAL = [[["plume", 1]], [["passe", 1], ["eclat", 60]], [["etoile", 1], ["gfiole", 1]], [["retour", 1], ["eclat", 80]]]
FRAGMENTS = 8  # fragments de réceptacle : deux cœurs, dans les coffres de fer et de cristal


def catalogue():
    with open(os.path.join(ROOT, "data", "outremonde", "objets.json"), encoding="utf-8") as f:
        return {o["id"]: o for o in json.load(f)["objets"]}


def poser(L, rooms, depth, plain, floor_spots):
    """`plain` : les salles ordinaires (ni Seuil, ni antre, ni sanctuaire). Rend ce qui a été posé (pour le résumé)."""
    cat = catalogue()

    # ------------------------------------------------------------------------------------------- the shop, at the Seuil
    R = rooms["seuil"]
    random.seed("outremonde 2192 objets seuil")
    xs = floor_spots(R, 8)
    assert xs, "no room for the shop at the Seuil"
    cx = (R.X0 + R.x1) / 2
    x = min(xs, key=lambda v: (abs(v + 4 - cx), v))
    L.obj("om_marchand", [x * T + 16, R.F * T - 72, 96, 72], props={"boutique": "epicerie"})
    R.take(x - 1, R.F - 6, x + 9, R.F)
    xs = floor_spots(R, 2)
    if xs:
        sx = min(xs, key=lambda v: (abs(v - (x + 10)), v))
        L.sign(sx + 1, R.F, "L'Épicerie de Lumen : les éclats sont la monnaie, et tous les 100 ramassés donnent une vie. "
                            "Le sac est dans la pause ; l'objet rapide s'utilise avec Haut + Interagir.")
        R.take(sx - 1, R.F - 6, sx + 3, R.F)

    # ------------------------------------------------------------------------------------------------------ the chests
    order = [r for r in sorted(plain, key=lambda r: (depth.get(r, 0), r))]
    spot = {}
    for rid in order:
        random.seed("outremonde 2192 objets " + rid)
        R = rooms[rid]
        xs = floor_spots(R, 4)
        if len(xs) >= 2:
            a = random.choice(xs)
            far = [v for v in xs if abs(v - a) >= 8]
            spot[rid] = (a, random.choice(far) if far else None, random.random())
    order = [r for r in order if r in spot]
    n = len(order)
    chests = []  # (room, kind)
    for i, rid in enumerate(order):
        if i % 3 != 1:
            continue
        third = 3 * i // n
        k = len(chests)
        kind = "bois" if third == 0 else ("fer" if k % 2 else "bois") if third == 1 else ("cristal" if k % 2 else "fer")
        chests.append((rid, kind))
    loot = {rid: None for rid, _ in chests}
    counts = {"bois": 0, "fer": 0, "cristal": 0}
    for rid, kind in chests:
        table = {"bois": BOIS, "fer": FER, "cristal": CRISTAL}[kind]
        loot[rid] = [list(p) for p in table[counts[kind] % len(table)]]
        counts[kind] += 1
    rich = [rid for rid, kind in chests if kind != "bois"]
    for i in range(FRAGMENTS if len(rich) >= FRAGMENTS else 4 if len(rich) >= 4 else 0):
        loot[rich[i * len(rich) // FRAGMENTS if len(rich) >= FRAGMENTS else i]].append(["frecep", 1])

    # The keys: never behind the chest they open.
    lying = []  # (room, object)
    free = [r for r in order if r not in loot]
    wood = [rid for rid, kind in chests if kind == "bois"]
    iron = [rid for rid, kind in chests if kind == "fer"]
    assert len(free) >= len(chests) and counts["cristal"] <= len(iron), "not enough places for the keys"
    fi = 0
    silver = 0
    for rid, kind in chests:
        if kind == "bois":
            lying.append((free[fi % len(free)], "clebronze"))
            fi += 1
        elif kind == "fer":
            if silver % 2 == 0 and wood:
                loot[wood[(silver // 2) % len(wood)]].append(["cleargent", 1])
            else:
                lying.append((free[fi % len(free)], "cleargent"))
                fi += 1
            silver += 1
    for i in range(counts["cristal"]):
        loot[iron[i % len(iron)]].append(["clecristal", 1])

    for rid, kind in chests:
        R = rooms[rid]
        x = spot[rid][0]
        for oid, k in loot[rid]:
            assert cat[oid].get("pret"), "a chest holds %s, whose effect does not work yet" % oid
        L.obj("om_coffre", [x * T + 16, R.F * T - 32, 32, 32], props={"sorte": kind, "butin": loot[rid]})
        R.take(x - 1, R.F - 4, x + 5, R.F)
    used = set()
    for rid, oid in lying:
        assert cat[oid].get("pret")
        R = rooms[rid]
        a, b, _ = spot[rid]
        x = a if rid not in used or b is None else b
        if rid in used and b is None:
            x = a + 1.5  # two keys in a room with a single place: side by side
        used.add(rid)
        L.obj("om_objet", [x * T + 24, R.F * T - 28, 16, 16], props={"objet": oid, "n": 1})
    return {"coffres": dict(counts), "cles": len(lying), "boutique": "epicerie"}
