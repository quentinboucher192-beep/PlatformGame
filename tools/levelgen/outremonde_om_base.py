"""L'Outremonde, étape 4 « La base » : ce que le monde pose pour la base — le terrain du Seuil (om_terrain : 16 × 7 cases
de 24 pixels au plus, contre le mur ouest) et la Brocante. Appelé par outremonde.py après les coffres et l'Épicerie :
rien de ce qui existait ne bouge (seul le décor de fond debout sur le terrain ou derrière l'étal est retiré).

Rien de tout cela n'est nommé par les sauvegardes (ni coffre, ni objet gardé) : la liste des noms livrés ne change pas.
"""
from levelkit import T

COLS, ROWS, CASE = 16, 7, 24   # the plot at its largest (game/outremonde/Base.h)
# Where they stand, in columns counted from the Seuil's left edge: never moved once delivered.
TERRAIN = 2      # against the west wall, 24 columns of ground
ETAL = 32        # the Brocante's stall (columns 33 to 38), between the trapdoor and the Mini passage of étape 3


def touche(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def places(rid):
    """The columns [a, b) of a room that the base stands on (as outremonde_om_objets.places: nothing is dug there)."""
    return [(TERRAIN, TERRAIN + COLS * CASE // T), (ETAL + 1, ETAL + 7)] if rid == "seuil" else []


def poser(L, rooms):
    R = rooms["seuil"]
    floor = R.F * T
    assert COLS * CASE % T == 0
    x0, w_tiles = R.x0 + TERRAIN, COLS * CASE // T
    assert x0 == R.X0 and "w" not in R.doors, "a door opens in the Seuil's west wall: the plot would stand in the way"
    assert all(hx + 6 <= x0 or x0 + w_tiles <= hx for hx, side in R.holes if side == "s"), "a hole opens under the plot"
    plot = [x0 * T, floor - ROWS * CASE, COLS * CASE, ROWS * CASE]
    L.obj("om_terrain", plot, props={"lieu": "seuil"}, oid="terrain_base")
    x = R.x0 + ETAL
    stall = [x * T + 16, floor - 72, 96, 72]
    L.obj("om_marchand", stall, props={"boutique": "brocante"}, oid="brocante")
    solid = [o["rect"] for o in L.data["objects"] if o["type"] in ("oneway", "solid") and o["rect"][1] < floor]
    assert not any(touche(r, plot) or touche(r, stall) for r in solid), "a platform crosses the plot or the Brocante"
    # Nothing delivered by another step stands there (a sign, a passage, a chest, a balise…).
    for o in L.data["objects"]:
        if o["type"] in ("decor", "light", "emitter", "camera_zone", "solid", "oneway", "om_terrain") or o.get("id") == "brocante":
            continue
        if o.get("layer") == "background":
            continue
        assert not touche(o["rect"], plot) and not touche(o["rect"], stall), f"{o.get('id')} ({o['type']}) stands on the plot or behind the Brocante"

    # The scenery standing on the plot or behind the stall would show through them.
    def hidden(o):
        r = o["rect"]
        return o["type"] == "decor" and o["layer"] == "bg_decor" and r[1] + r[3] == floor and (touche(r, plot) or touche(r, stall))
    before = len(L.data["objects"])
    L.data["objects"][:] = [o for o in L.data["objects"] if not hidden(o)]
    return {"terrain": plot, "brocante": stall[0], "decor retire": before - len(L.data["objects"])}
