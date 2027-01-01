"""Outremonde, les Lacs du dessous (2.248, « toutes les entités définitives »): the drawing kit of the region's bosses and of its
new creatures — the kit of the Racines' second wave (om_kit_racines2.py) with the Lacs' colours (already accepted there:
STYLE_LACS, the pale flesh, the water, the gills, the coral heart; STYLE_LACS2, the limestone and the nacre) and a few more below.
Not a creature (its name does not start with outremonde_).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules); only the colours below are
added, each for one thing of the deep waters:
  ABYSS  the deep water and what lives in it without light (blue black to a pale blue: the fins, the veils, the glow of a lure);
  JELLY  the bell of a jellyfish and its stinging threads (violet);
  VENOM  the venom and the mud that poisons (a sick green);
  SPARK  the charge of an electric beast (yellow white);
  BOIL   the boiling water of a hot spring (orange: it burns).
Hearts: `corail` (the region's, of om_kit_racines2), `abysse` (#7fe8ff) and `vase` (#b8e05a, not `venin`: that name is the Sables' poison green). A creature says `REGION = "lacs"`
(its contact sheet's background).

    python3 tools/assetgen/characters/om_kit_lacs.py      the self-check: every colour added is new, the hearts draw
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

ABYSS = ["#e6fbff", "#7fe8ff", "#3f9fc4", "#1c5a7e", "#0c2a40"]   # light to dark
JELLY = ["#f0e2ff", "#c9a8e8", "#9a78cc", "#6a4c9e", "#3a2a60"]
VENOM = ["#eef8c8", "#b8e05a", "#7fa83a", "#4e6a24", "#2a3a16"]
SPARK = ["#fffde8", "#fff27a", "#e8c83a", "#9a7a1e", "#4a3a10"]
BOIL = ["#fff0d8", "#ffb45a", "#e8782a", "#a84a1a", "#5a220c"]
EYE = "#0a0e18"
ADDED = tuple(dict.fromkeys(ABYSS + JELLY + VENOM + SPARK + BOIL + [EYE]))

kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE and c not in kit.STYLE_LACS and c not in kit.STYLE_LACS2
                              and c not in kit.STYLE_FORGE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["abysse"] = ("#7fe8ff", "#e6fbff", "#1c5a7e", "#0c2a40")     # bright, clear, out, out at last
kit.COEURS["vase"] = ("#b8e05a", "#eef8c8", "#4e6a24", "#2a3a16")
kit._LIGHT.update({"#e6fbff", "#7fe8ff", "#b8e05a", "#eef8c8", "#fffde8", "#fff27a", "#fff0d8", "#ffb45a", "#f0e2ff", "#c9a8e8"})
COEURS = kit.COEURS
# The Lacs' own colours, as om_kit_racines2 names them: the flesh, the water, the gills, the coral (STYLE_LACS), the tuf, the nacre
# (STYLE_LACS2): written out here so that a drawing can name them.
FLESH = ["#a89ca0", "#857984", "#574c5b", "#2f2836"]
WATER = ["#87a0a9", "#627f8c", "#3b5766", "#203543"]
GILL = ["#b04a5c", "#5e1f33"]
CORAL = ["#ffe6df", "#ff9a8c", "#6b1f2a", "#2c1f26"]
TUF = ["#a49d8f", "#969085", "#77726a", "#4b4742", "#292826"]
NACRE = ["#a39fab", "#9690a2", "#837f95", "#5b586f", "#38364a"]


def gouttes(col, pts):
    """Drops of 2x2 pixels (what a beast of water leaves when it falls): lone one-pixel crumbs on an empty frame fail the x4
    likeness check."""
    return [Em(col, x, y, x + 1, y + 1, "goutte") for x, y in pts]


def bulles(pts, col="#87a0a9"):
    """Bubbles: a ring of 3x3 with a pale dot, at each point (x, y) of their top left corner."""
    out = []
    for x, y in pts:
        out += [Em(col, x, y, x + 2, y + 2, "bulle"), Px("#e6fbff", (x + 1, y), "bulle : reflet")]
    return out


__all__ = [n for n in kit.__all__] + ["ABYSS", "JELLY", "VENOM", "SPARK", "BOIL", "EYE", "FLESH", "WATER", "GILL", "CORAL", "TUF",
                                      "NACRE", "COEURS", "STYLE", "gouttes", "bulles"]


def _selfcheck():
    import numpy as np
    known = set(kit.STYLE[:len(kit.STYLE) - len(ADDED)]) | set(kit.STYLE_LACS) | set(kit.STYLE_LACS2) | set(kit.STYLE_FORGE)
    assert not set(ADDED) & known, "a colour of the Lacs' kit is already in the style sheet: %s" % sorted(set(ADDED) & known)
    heart = ("logement du coeur", "coeur", "point blanc")
    for kind in ("abysse", "vase", "corail"):
        vif, clair, o1, o2 = COEURS[kind]
        marks = lis("""P #3b5766 1,1 16,1 16,16 1,16 [corps]
E #1c5a7e 4,4 12,12 [logement du coeur]
E %s 5,5 11,11 [coeur]
E %s 6,6 8,8 [point blanc]""" % (vif, clair))
        for n in (0, 1, 2, "h", -1, -2):
            c = Toile(18, 18)
            dessine(c, marks, coeur=n, heart=heart)
            img = finish(c)
            cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
            allowed = set(STYLE) | set(kit.STYLE_LACS) | set(kit.STYLE_LACS2) | set(kit.STYLE_FORGE)
            assert cols <= allowed, (kind, n, sorted(cols - allowed))
            assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_lacs: ok (%d colours added, hearts abysse, vase and corail)" % len(ADDED))


if __name__ == "__main__":
    _selfcheck()
