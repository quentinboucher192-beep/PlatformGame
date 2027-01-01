"""Outremonde, les Sables creux (1er janvier, les neuf boss de plus et la deuxième vague de créatures): the drawing kit of the
Racines' second wave (om_kit_racines2.py) with the colours of the Sables added to its style sheet. Not a creature (its name does
not start with outremonde_).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules); only the colours below
are added, those of the region's own palette (outremonde_common, PAL["sables"]: the sandstone, the salt, the chitin, the amber,
the clay, the glass, the fulgurite) and a few of their lights. Three hearts: `fulgur` (#08f0e2, the glass of lightning the Sables'
creatures carry), `miel` (#f7b548, amber) and `venin` (#9cff5a, the poison green of the vipers). A creature says
`REGION = "sables"` (its contact sheet's background).

    python3 tools/assetgen/characters/om_kit_sables.py      the self-check: every colour added is new, the three hearts draw
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

GRES = ["#eaa85e", "#d98f4c", "#c9783c", "#8a4a28", "#4a2418"]      # the sandstone, light to dark
SEL = ["#f3e7da", "#d3c2c0", "#b8a5a8", "#9a8796", "#5d4a5e"]       # the salt, the bone
CHITINE = ["#b57a78", "#86505c", "#5e3347", "#3b2033", "#1f1220"]   # the shells
MIEL = ["#fff0c0", "#f7b548", "#e08a1e", "#a34a0e", "#5a2208"]      # the amber
ARGILE = ["#f2b594", "#d98062", "#b3543a", "#7f3527", "#4d1f1c"]    # the clay, the ochre
VERRE = ["#d6fffa", "#7fcdb9", "#3fa596", "#1f6d66", "#123f3d"]     # the glass
FULGUR = ["#ffffff", "#08f0e2", "#0a9c96", "#123634"]               # the glass of lightning
VENIN = ["#e8ffd0", "#9cff5a", "#4fa82a", "#24521a", "#142a10"]     # the poison
SOLEIL = ["#fff8e0", "#ffe08a", "#ffb347", "#ff8a3a"]               # the sun, the heat
EYE = "#1a0d16"
ADDED = tuple(dict.fromkeys(GRES + SEL + CHITINE + MIEL + ARGILE + VERRE + FULGUR + VENIN + SOLEIL + [EYE]))

kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["fulgur"] = ("#08f0e2", "#ffffff", "#0a9c96", "#123634")     # bright, clear, out, out at last
kit.COEURS["miel"] = ("#f7b548", "#fff0c0", "#a34a0e", "#5a2208")
kit.COEURS["venin"] = ("#9cff5a", "#e8ffd0", "#24521a", "#142a10")
kit._LIGHT.update({"#ffffff", "#08f0e2", "#f7b548", "#fff0c0", "#9cff5a", "#e8ffd0", "#fff8e0", "#ffe08a", "#ffb347", "#d6fffa"})
COEURS = kit.COEURS
HEART = ("logement du coeur", "coeur", "point blanc")


def sable(pts, col="#c9783c"):
    """Specks of 2x1 pixels, the sand a beast throws up or leaves: lone one-pixel crumbs fail the x4 likeness check."""
    return [Em(col, x, y, x + 1, y, "sable") for x, y in pts]


def nuage(x, y, r=3, col="#d98f4c"):
    """A puff of dust on the ground, centred on (x, y)."""
    return Em(col, x - r, y - r // 2 - 1, x + r, y, "poussière")


def _selfcheck():
    import numpy as np
    assert not set(ADDED) & set(kit.STYLE[:len(kit.STYLE) - len(ADDED)]), "a colour of the Sables is already in the style sheet"
    for kind in ("fulgur", "miel", "venin"):
        vif, clair, o1, o2 = COEURS[kind]
        marks = lis("""P #8a4a28 1,1 16,1 16,16 1,16 [dune]
E #4a2418 4,4 12,12 [logement du coeur]
E %s 5,5 11,11 [coeur]
E %s 6,6 8,8 [point blanc]""" % (vif, clair))
        for n in (0, 1, 2, "h", -1, -2):
            c = Toile(18, 18)
            dessine(c, marks, coeur=n, heart=HEART)
            img = finish(c)
            cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
            assert cols <= set(STYLE), (kind, n, sorted(cols - set(STYLE)))
            assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_sables: ok (%d colours added, hearts fulgur, miel and venin)" % len(ADDED))


if __name__ == "__main__":
    _selfcheck()
