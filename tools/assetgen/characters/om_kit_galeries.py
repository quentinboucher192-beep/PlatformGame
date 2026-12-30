"""Outremonde, les Galeries de poussière: the drawing kit of its creatures, the kit of the Racines' second wave (om_kit_racines2.py)
with the region's colours added to its style sheet, as the Mer de nuages did (om_kit_nuages.py). Not a creature (its name does not
start with outremonde_).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules); only the colours below are
added: the dust (pale grey-beige to dusty brown), the silk (white of old linen), the ash (grey violet, the beasts of soot), the moth's
powder (fawn), the cold glow of the beasts of the dark (lavender white) and an ink for the eyes. One heart: `lueur` (#c8d0ff). A
creature says `REGION = "galeries"` (its contact sheet's background).

One thing more, for the guardian's hit parts (tools/assetgen/hitparts.py, profile « rig »): a Bete may give `TAGS`, {label key: part}
(the key: a mark's label before « : » or « , », as the selectors read it; "*" for every other mark); each mark is then drawn under
its part (`cv.tag`), what has no part is an effect. Without TAGS nothing changes.

    python3 tools/assetgen/characters/om_kit_galeries.py      the self-check: every colour added is new, the heart draws
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

DUST = ["#e6dccb", "#c4b49a", "#9c8c78", "#7a6c5c", "#4e4540"]     # light to dark
SILK = ["#f6f2ea", "#ddd6ca", "#b8b0a4"]
ASH = ["#8a8490", "#625c6a", "#433e4c", "#2c2834"]
MOTH = ["#d8c0a0", "#b08e6e", "#86664e", "#5c4434"]
GLOW = ["#eef0ff", "#c8d0ff", "#8e96d8", "#5a5c8c", "#34345a"]
EYE = "#1a1820"
ADDED = tuple(dict.fromkeys(DUST + SILK + ASH + MOTH + GLOW + [EYE]))

kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["lueur"] = ("#c8d0ff", "#eef0ff", "#5a5c8c", "#34345a")     # bright, clear, out, out at last
kit._LIGHT.update({"#eef0ff", "#c8d0ff", "#8e96d8"})
om.BACKDROPS["galeries"] = (om.hex_rgba("#1c1a20"), om.hex_rgba("#2c2832"), om.hex_rgba("#5c5464"), om.hex_rgba("#e6dccb"))
COEURS = kit.COEURS

_raster = kit._raster


def _tagged(cv, m, f, clip=None):
    """kit._raster, the mark drawn under its part when the canvas carries `tags` (the guardian's hit parts)."""
    tags = getattr(cv, "tags", None)
    if tags is not None:
        cv.tag = tags.get(kit._key(m.label), tags.get("*"))
    return _raster(cv, m, f, clip)


kit._raster = _tagged


class BeteTaguee(Bete):
    """A Bete whose marks are drawn under their part (`TAGS`, see the docstring)."""
    TAGS = {}

    def f(self, dx=0, dy=0, tilt=0.0, center=None, cut=None, **kw):
        import math
        c = center or self.CENTER or ((self.BOX[0] + self.BOX[2]) // 2, self.BOX[3])
        kw.setdefault("heart", self.COEUR)
        if self.CRETE:
            kw.setdefault("erect", self.CRETE)
        if isinstance(cut, (list, tuple)):
            return over(*[self.f(dx, dy, tilt, center, h, **kw) for h in cut])
        cv = Toile(self.W, self.H, rot=math.radians(tilt), center=c, offset=(dx, dy), cut=cut)
        cv.tags = self.TAGS
        effects = kw.pop("effets", ())  # marks drawn as effects (no part): a shot, a puff
        dessine(cv, kw.pop("marks", self.MARKS), **kw)
        if effects:
            cv.tags = {}
            dessine(cv, [], add=effects)
        return finish(cv)


def poussiere(col, pts):
    """Specks of 2x1 pixels, what is left of a beast of dust: lone one-pixel crumbs on an empty frame fail the x4 likeness check."""
    return [Em(col, x, y, x + 1, y, "poussière") for x, y in pts]


def nuage(col, c, r, label="nuage"):
    """A puff of dust: three overlapping ellipses round `c`, `r` its half width."""
    x, y = c
    return [Em(col, x - r, y - r * 0.6, x, y + r * 0.4, label, bare=True), Em(col, x - r * 0.4, y - r, x + r * 0.6, y + r * 0.2, label, bare=True),
            Em(col, x, y - r * 0.5, x + r, y + r * 0.5, label, bare=True)]


__all__ = kit.__all__ + ["kit", "DUST", "SILK", "ASH", "MOTH", "GLOW", "EYE", "ADDED", "BeteTaguee", "poussiere", "nuage"]


def _selfcheck():
    import numpy as np
    assert not set(ADDED) & set(kit.STYLE[:len(kit.STYLE) - len(ADDED)]), "a colour of the galleries is already in the style sheet"
    heart = ("logement du coeur", "coeur", "point blanc")
    vif, clair, o1, o2 = COEURS["lueur"]
    marks = lis("""P #7a6c5c 1,1 16,1 16,16 1,16 [poussière]
E #4e4540 4,4 12,12 [logement du coeur]
E %s 5,5 11,11 [coeur]
E %s 6,6 8,8 [point blanc]""" % (vif, clair))
    for n in (0, 1, 2, "h", -1, -2):
        c = Toile(18, 18)
        dessine(c, marks, coeur=n, heart=heart)
        img = finish(c)
        cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
        assert cols <= set(STYLE), (n, sorted(cols - set(STYLE)))
        assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_galeries: ok (%d colours added, heart lueur)" % len(ADDED))


if __name__ == "__main__":
    _selfcheck()
