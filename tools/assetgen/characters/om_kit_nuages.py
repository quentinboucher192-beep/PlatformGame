"""Outremonde, la Mer de nuages (2.236): the drawing kit of its creatures, the kit of the Racines' second wave (om_kit_racines2.py)
with the region's colours added to its style sheet. Not a creature (its name does not start with outremonde_).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules); only the colours below are
added: the clouds (lavender to white), the storm (grey blue), the lightning (yellow), the dusk (rose), an ink for the eyes. Two hearts:
`foudre` (#ffe066, the storm's creatures) and `aube` (#f0a0c0). A creature says `REGION = "nuages"` (its contact sheet's background).

    python3 tools/assetgen/characters/om_kit_nuages.py      the self-check: every colour added is new, the two hearts draw
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

CLOUD = ["#f4f2ff", "#dcd8f8", "#b4b0ec", "#8a84d0", "#5e58a8"]   # light to dark
STORM = ["#c6cfe8", "#8e9cc8", "#5c6898", "#384068", "#232846"]
BOLT = ["#fffbe0", "#ffe066", "#f0b43c", "#a8742a", "#5c3e1e"]
DUSK = ["#ffe0ec", "#f0a0c0", "#b8608a", "#6e2e56", "#3a3474"]
EYE = "#1a1630"
ADDED = tuple(dict.fromkeys(CLOUD + STORM + BOLT + DUSK + [EYE]))

kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["foudre"] = ("#ffe066", "#fffbe0", "#a8742a", "#5c3e1e")     # bright, clear, out, out at last
kit.COEURS["aube"] = ("#f0a0c0", "#ffe0ec", "#6e2e56", "#3a3474")
kit._LIGHT.update({"#fffbe0", "#ffe066", "#f0b43c", "#ffe0ec", "#f0a0c0"})
om.BACKDROPS["nuages"] = (om.hex_rgba("#2a2650"), om.hex_rgba("#3e3a72"), om.hex_rgba("#6d62a8"), om.hex_rgba("#e8e6ff"))
COEURS = kit.COEURS


def poussiere(col, pts):
    """Specks of 2x1 pixels, what is left of a beast of cloud: lone one-pixel crumbs on an empty frame fail the x4 likeness check."""
    return [Em(col, x, y, x + 1, y, "poussière") for x, y in pts]


def _selfcheck():
    import numpy as np
    assert not set(ADDED) & set(kit.STYLE[:len(kit.STYLE) - len(ADDED)]), "a colour of the clouds is already in the style sheet"
    heart = ("logement du coeur", "coeur", "point blanc")
    for kind in ("foudre", "aube"):
        vif, clair, o1, o2 = COEURS[kind]
        marks = lis("""P #5c6898 1,1 16,1 16,16 1,16 [nuage]
E #384068 4,4 12,12 [logement du coeur]
E %s 5,5 11,11 [coeur]
E %s 6,6 8,8 [point blanc]""" % (vif, clair))
        for n in (0, 1, 2, "h", -1, -2):
            c = Toile(18, 18)
            dessine(c, marks, coeur=n, heart=heart)
            img = finish(c)
            cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
            assert cols <= set(STYLE), (kind, n, sorted(cols - set(STYLE)))
            assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_nuages: ok (%d colours added, hearts foudre and aube)" % len(ADDED))


if __name__ == "__main__":
    _selfcheck()
