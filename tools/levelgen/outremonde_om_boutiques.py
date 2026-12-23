"""L'Outremonde, étape 2 « Vies et objets » : les deux autres boutiques du Seuil — « Le Cartographe » et « La Forge
d'Ardoise » — posées à droite de l'Épicerie, sur le sol nu entre deux plateformes. Appelé par outremonde.py après la
base : rien de ce qui existait ne bouge (seul le décor de fond debout derrière un étal est retiré).

Rien de tout cela n'est nommé par les sauvegardes (ni coffre, ni objet gardé) : la liste des noms livrés ne change pas.
"""
from levelkit import T

# Where they stand, in columns counted from the Seuil's left edge: never moved once delivered. A stall takes the columns
# [c + 1, c + 7) (96 pixels), as Lumen's and the Brocante's.
ETALS = (("cartographe", 114), ("ardoise", 121))


def touche(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def places(rid):
    """The columns [a, b) of a room that the stalls stand on (as outremonde_om_objets.places: nothing is dug there)."""
    return [(c + 1, c + 7) for _, c in ETALS] if rid == "seuil" else []


def poser(L, rooms):
    R = rooms["seuil"]
    floor = R.F * T
    out = {}
    stalls = []
    for shop, col in ETALS:
        x = R.x0 + col
        stall = [x * T + 16, floor - 72, 96, 72]
        assert all(hx + 6 <= x + 1 or x + 7 <= hx for hx, side in R.holes if side == "s"), "a hole opens under the stall of %s" % shop
        L.obj("om_marchand", stall, props={"boutique": shop}, oid=shop)
        stalls.append(stall)
        out[shop] = stall[0]
    ours = {shop for shop, _ in ETALS}
    # Solid ground under each, whole; no platform across it.
    solids = [o["rect"] for o in L.data["objects"] if o["type"] == "solid" and o["props"].get("collision", True)]
    for stall in stalls:
        assert all(any(s[1] == floor and s[0] <= c < s[0] + s[2] for s in solids) for c in range(stall[0], stall[0] + stall[2], T // 2)), \
            "no floor under a stall of the Seuil"
    above = [o["rect"] for o in L.data["objects"] if o["type"] in ("oneway", "solid") and o["rect"][1] < floor]
    assert not any(touche(r, stall) for r in above for stall in stalls), "a platform crosses a stall of the Seuil"
    # Nothing delivered by another step stands there (a sign, a passage, a chest, a balise, another stall…).
    for o in L.data["objects"]:
        if o["type"] in ("decor", "light", "emitter", "camera_zone", "solid", "oneway") or o.get("id") in ours or o.get("layer") == "background":
            continue
        assert not any(touche(o["rect"], stall) for stall in stalls), f"{o.get('id')} ({o['type']}) stands behind a stall of the Seuil"

    # The scenery standing behind a stall would show through its open middle.
    def hidden(o):
        r = o["rect"]
        return o["type"] == "decor" and o["layer"] == "bg_decor" and r[1] + r[3] == floor and any(touche(r, stall) for stall in stalls)
    before = len(L.data["objects"])
    L.data["objects"][:] = [o for o in L.data["objects"] if not hidden(o)]
    out["decor retire"] = before - len(L.data["objects"])
    return out
