"""Outremonde, l'Archipel des lunes (30 décembre): the drawing kit of its creatures, the kit of the Racines' second wave
(om_kit_racines2.py) with the region's colours added to its style sheet, as om_kit_nuages.py does for the Mer de nuages. Not a
creature (its name does not start with outremonde_).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules); only the colours below are
added: the regolith of the little moons (warm grey to bone white), the night between them (deep slate teal), the opal of their
tides (pale aqua), the comet (gold to rust), an ink for the eyes. One heart: `comete` (#7fe8ff, the ice of a comet's head). A
creature says `REGION = "archipel"` (its contact sheet's background).

    python3 tools/assetgen/characters/om_kit_archipel.py      the self-check: every colour added is new, the heart draws
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

REGOLITHE = ["#f6f3e6", "#ddd8c4", "#bdb6a0", "#958e7a", "#6a6456"]   # light to dark
NUIT = ["#5e7f8f", "#456575", "#30495a", "#1f3140", "#121d28"]
OPALE = ["#e4fbf6", "#b8eee6", "#86d8d2", "#57aeb4", "#367a88"]
COMETE = ["#fff4d6", "#ffd27a", "#f0a04a", "#b8642a", "#6e3a1c"]
GLACE = ["#7fe8ff", "#e8fdff", "#2b6476", "#183442"]                  # the heart: bright, clear, out, out at last
OEIL = "#0c1218"
SOMBRE = "#3f3a33"                                                   # the regolith in a crater, under a dense moon
ADDED = tuple(dict.fromkeys(REGOLITHE + NUIT + OPALE + COMETE + GLACE + [OEIL, SOMBRE]))

_BEFORE = kit.STYLE
kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["comete"] = tuple(GLACE)
kit._LIGHT.update({"#7fe8ff", "#e8fdff", "#fff4d6", "#ffd27a", "#e4fbf6"})
om.BACKDROPS["archipel"] = (om.hex_rgba("#121d28"), om.hex_rgba("#1f3140"), om.hex_rgba("#456575"), om.hex_rgba("#ddd8c4"))
COEURS = kit.COEURS
HEART = ("logement du coeur", "coeur", "point blanc")


def poussiere(col, pts):
    """Specks of 2x1 pixels, what is left of a beast of moon dust (lone one-pixel crumbs on an empty frame fail the x4 likeness
    check)."""
    return [Em(col, x, y, x + 1, y, "poussière") for x, y in pts]


def selfcheck():
    import numpy as np
    clash = set(ADDED) & (set(_BEFORE) | set(kit.STYLE_LACS) | set(kit.STYLE_FORGE))
    assert not clash, "a colour of the Archipel is already in the style sheet: %s" % sorted(clash)
    vif, clair, o1, o2 = COEURS["comete"]
    marks = lis("""P #958e7a 1,1 16,1 16,16 1,16 [lune]
E #30495a 4,4 12,12 [logement du coeur]
E %s 5,5 11,11 [coeur]
E %s 6,6 8,8 [point blanc]""" % (vif, clair))
    for n in (0, 1, 2, "h", -1, -2):
        c = Toile(18, 18)
        dessine(c, marks, coeur=n, heart=HEART)
        img = finish(c)
        cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
        assert cols <= set(STYLE), (n, sorted(cols - set(STYLE)))
        assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_archipel: ok (%d colours added, heart comete)" % len(ADDED))


if __name__ == "__main__":
    selfcheck()
