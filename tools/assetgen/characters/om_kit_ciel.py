"""Outremonde, le Ciel des épaves: the drawing kit of its creatures, the kit of the Racines' second wave (om_kit_racines2.py) with the
region's colours added to its style sheet, as the Mer de nuages does (om_kit_nuages.py). Not a creature (its name does not start with
outremonde_).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules); only the colours below are
added: the wood of the wrecks (bleached, light to dark), the rusted brass of their fittings, the canvas of their sails, the iron of
their cannons, the spectral sea-green of the ghosts that crew them, and an ink for the eyes. One heart: `follet` (#5ff0d8, the
will-o'-the-wisp every creature of the region carries). A creature says `REGION = "ciel"` (its contact sheet's background).

The signs of the region, on every creature: something of a ship (a plank, a sail, a rope, a fitting), the ghost-green glow coming
from inside it (never from outside), and the heart a little wisp in a cage of wood or brass.

    python3 tools/assetgen/characters/om_kit_ciel.py      the self-check: every colour added is new, the heart draws
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

try:  # the Mer de nuages first, when it is there: both kits may be imported in one run (outremonde_sheets.py)
    import om_kit_nuages  # noqa: E402,F401
except ImportError:  # pragma: no cover
    pass

WOOD = ["#e6d6b8", "#b89a72", "#86694c", "#5a4434", "#33261e"]     # bleached planks, light to dark
BRASS = ["#fff0b8", "#e8c060", "#b88a3a", "#7a5626", "#45301a"]    # the fittings, rusted brass
SAIL = ["#fbf6ea", "#e8dcc4", "#c4b49a", "#94846e", "#5e5446"]     # canvas
IRON = ["#b4bcc8", "#7e8898", "#525a6a", "#343a48", "#1e2230"]     # cannons, anchors, hoops
GHOST = ["#e4fff8", "#9ff2e0", "#5ff0d8", "#2a8a88", "#174a56"]    # the spectral glow of the crews
EYE = "#10141c"
ADDED = tuple(dict.fromkeys(WOOD + BRASS + SAIL + IRON + GHOST + [EYE]))

kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["follet"] = ("#5ff0d8", "#e4fff8", "#2a8a88", "#174a56")     # bright, clear, out, out at last
kit._LIGHT.update({"#5ff0d8", "#e4fff8", "#9ff2e0", "#fff0b8"})
om.BACKDROPS["ciel"] = (om.hex_rgba("#1c2a3a"), om.hex_rgba("#2c4256"), om.hex_rgba("#6a8aa0"), om.hex_rgba("#e8f2f0"))
COEURS = kit.COEURS
HEART = ("logement du coeur", "coeur", "point blanc")


def brume(col, pts):
    """Specks of 2x1 pixels, what is left of a ghost: lone one-pixel crumbs on an empty frame fail the x4 likeness check."""
    return [Em(col, x, y, x + 1, y, "brume") for x, y in pts]


def _selfcheck():
    import numpy as np
    clash = set(ADDED) & set(kit.STYLE[:len(kit.STYLE) - len(ADDED)])
    assert not clash, "a colour of the wrecks is already in the style sheet: %s" % sorted(clash)
    vif, clair, o1, o2 = COEURS["follet"]
    marks = lis("""P #5a4434 1,1 16,1 16,16 1,16 [planche]
E #33261e 4,4 12,12 [logement du coeur]
E %s 5,5 11,11 [coeur]
E %s 6,6 8,8 [point blanc]""" % (vif, clair))
    for n in (0, 1, 2, "h", -1, -2):
        c = Toile(18, 18)
        dessine(c, marks, coeur=n, heart=HEART)
        img = finish(c)
        cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
        assert cols <= set(STYLE), (n, sorted(cols - set(STYLE)))
        assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_ciel: ok (%d colours added, heart follet)" % len(ADDED))


if __name__ == "__main__":
    _selfcheck()
