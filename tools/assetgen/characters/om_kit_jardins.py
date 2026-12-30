"""Outremonde, les Jardins à l'envers: the drawing kit of its creatures, the kit of the Racines' second wave (om_kit_racines2.py)
with the region's colours added to its style sheet. Not a creature (its name does not start with outremonde_).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules); only the colours below are
added: the foliage of a garden grown from the ceiling (sea green), the petals (rose), the orchid (the region's heart), the dew that
falls upward (pale cyan), the soil of the hanging beds (violet brown), an ink for the eyes. One heart: `orchidee` (#e07cff).
The three signs of the region on every creature: a stem on top (it grew from above), a drop of dew rising over it, the orchid heart.
A creature says `REGION = "jardins"` (its contact sheet's background).

    python3 tools/assetgen/characters/om_kit_jardins.py      the self-check: every colour added is new, the heart draws
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

FEUILLE = ["#d8fbe6", "#9fe0b8", "#5aa886", "#357060", "#1e3f3c"]   # light to dark
PETALE = ["#ffe4ee", "#ff9cc4", "#d8608e", "#8e3460", "#4c1a38"]
ORCHIDEE = ["#fbe4ff", "#e07cff", "#a848c8", "#5e2678", "#321244"]
ROSEE = ["#e8fdff", "#9ff0ff", "#5cc0e0", "#2e7898", "#183c58"]
TERRE = ["#c8a888", "#9a7458", "#6c4c3c", "#44302c", "#281c1e"]
OEIL = "#140e1c"
ADDED = tuple(dict.fromkeys(FEUILLE + PETALE + ORCHIDEE + ROSEE + TERRE + [OEIL]))

kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["orchidee"] = ("#e07cff", "#fbe4ff", "#5e2678", "#321244")   # bright, clear, out, out at last
kit._LIGHT.update({"#e07cff", "#fbe4ff", "#e8fdff", "#9ff0ff"})
om.BACKDROPS["jardins"] = (om.hex_rgba("#1c2430"), om.hex_rgba("#26364a"), om.hex_rgba("#4a7a6c"), om.hex_rgba("#e8fdff"))
COEURS = kit.COEURS
COEUR = ("logement du coeur", "coeur", "point blanc")


def goutte(x, y, label="rosée"):
    """The drop of dew that rises over every creature of the region: a point on top, round below (it falls upward)."""
    return [Pm("#9ff0ff", [(x, y), (x + 1, y + 2), (x + 1, y + 3), (x - 1, y + 3), (x - 1, y + 2)], label),
            Px("#e8fdff", (x, y + 2))]


def poussiere(col, pts):
    """Specks of 2x1 pixels, what is left of a plant of the gardens (lone pixels fail the x4 likeness check)."""
    return [Em(col, x, y, x + 1, y, "poussière") for x, y in pts]


def _selfcheck():
    import numpy as np
    assert not set(ADDED) & set(kit.STYLE[:len(kit.STYLE) - len(ADDED)]), "a colour of the gardens is already in the style sheet"
    vif, clair, o1, o2 = COEURS["orchidee"]
    marks = lis("""P #357060 1,1 16,1 16,16 1,16 [tige]
E #5e2678 4,4 12,12 [logement du coeur]
E %s 5,5 11,11 [coeur]
E %s 6,6 8,8 [point blanc]""" % (vif, clair)) + goutte(14, 2)
    for n in (0, 1, 2, "h", -1, -2):
        c = Toile(18, 18)
        dessine(c, marks, coeur=n, heart=COEUR)
        img = finish(c)
        cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
        assert cols <= set(STYLE), (n, sorted(cols - set(STYLE)))
        assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_jardins: ok (%d colours added, heart orchidee)" % len(ADDED))


if __name__ == "__main__":
    _selfcheck()
