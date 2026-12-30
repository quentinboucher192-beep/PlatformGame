"""Outremonde, les Cavernes de cristal: the drawing kit of its creatures, the kit of the Racines' second wave (om_kit_racines2.py) with
the region's colours added to its style sheet, like om_kit_nuages.py. Not a creature (its name does not start with outremonde_).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules); only the colours below are
added: the quartz (cyan to deep teal), the amethyst (lilac to violet), the cave rock (slate to near black), the plasma (pink to plum),
an ink for the eyes. Two hearts: `plasma` (#f24fc8, the creatures of the caves) and `quartz` (#7ff8ff, Le Prisme). A creature says
`REGION = "cristal"` (its contact sheet's background).

The four signs of the region, on every creature: facets (flat polygons, never round, but for the Plasmide which is plasma), one light
edge of white on the top left of each crystal, a heart of plasma that swells then whitens, and a body that splits along its facets at
death, leaving shards on the ground.

The guardian's hit parts: a creature whose class sets PARTS = {label: part} has its marks tagged (`cv.tag`, read by
tools/assetgen/hitparts.py in label mode) by the start of their label; a mark whose label is not in PARTS is an effect.

    python3 tools/assetgen/characters/om_kit_cristal.py      the self-check: every colour added is new, the two hearts draw
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

QUARTZ = ["#e6fcff", "#9ef0f6", "#4fc8d8", "#2a8aa6", "#1b4f6e"]   # light to dark
AMETHYST = ["#f0dcff", "#c9a2f2", "#9468d6", "#6440a6", "#3c2470"]
ROCK = ["#8a86a8", "#625e84", "#45405f", "#2e2a44", "#1c1a2c"]
PLASMA = ["#fff0fb", "#ff9be6", "#f24fc8", "#a8288c", "#5c1450"]
GLOW = "#7ff8ff"                                                  # the heart of Le Prisme, the beams
EYE = "#101428"
ADDED = tuple(dict.fromkeys(QUARTZ + AMETHYST + ROCK + PLASMA + [GLOW, EYE]))

_BEFORE = kit.STYLE
kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["plasma"] = ("#f24fc8", "#fff0fb", "#a8288c", "#5c1450")     # bright, clear, out, out at last
kit.COEURS["quartz"] = ("#7ff8ff", "#e6fcff", "#2a8aa6", "#1b4f6e")
kit._LIGHT.update({"#fff0fb", "#ff9be6", "#f24fc8", "#7ff8ff", "#e6fcff"})
om.BACKDROPS["cristal"] = (om.hex_rgba("#1c1a2c"), om.hex_rgba("#2e2a44"), om.hex_rgba("#45405f"), om.hex_rgba("#e6fcff"))
COEURS = kit.COEURS

_raster_plain = kit._raster


def _raster_tagged(cv, m, f, clip=None):
    """The kit's own drawing of a mark; on a canvas that names parts (`cv.parts`), the mark's part first (`cv.tag`)."""
    parts = getattr(cv, "parts", None)
    if parts is not None:
        cv.tag = parts.get(kit._key(m.label), parts.get(m.label))
    return _raster_plain(cv, m, f, clip)


kit._raster = _raster_tagged   # a canvas without `parts` draws exactly as before (every other creature of the kit)


class Cristal(Bete):
    """A creature of the Cavernes de cristal: `Bete` with its region, and its parts tagged when PARTS is set."""
    REGION = "cristal"
    PARTS = None

    def f(self, dx=0, dy=0, tilt=0.0, center=None, cut=None, **kw):
        if not self.PARTS:
            return super().f(dx, dy, tilt, center, cut, **kw)
        orig = kit.Toile.__init__
        parts = self.PARTS

        def init(cv, *a, **k):
            orig(cv, *a, **k)
            cv.parts = parts
        kit.Toile.__init__ = init
        try:
            return super().f(dx, dy, tilt, center, cut, **kw)
        finally:
            kit.Toile.__init__ = orig


def eclats(cols, pts):
    """Shards of 2x1 pixels lying where a crystal broke (lone one-pixel crumbs on an empty frame fail the x4 likeness check)."""
    return [Em(c, x, y, x + 1, y, "éclat") for c, (x, y) in zip(cols * len(pts), pts)]


def facette(col, x, y, k=1):
    """A small shard lying on the ground, its foot at (x, y): a triangle of 3 to 5 pixels."""
    return Pm(col, [(x - k, y), (x, y - 1 - k), (x + k + 1, y)], "éclat")


def _selfcheck():
    import numpy as np
    assert not set(ADDED) & set(_BEFORE), "a colour of the caves is already in the style sheet: %s" % sorted(set(ADDED) & set(_BEFORE))
    heart = ("logement du coeur", "coeur", "point blanc")
    for kind in ("plasma", "quartz"):
        vif, clair, o1, o2 = COEURS[kind]
        marks = lis("""P #45405f 1,1 16,1 16,16 1,16 [roche]
E #2e2a44 4,4 12,12 [logement du coeur]
E %s 5,5 11,11 [coeur]
E %s 6,6 8,8 [point blanc]""" % (vif, clair))
        for n in (0, 1, 2, "h", -1, -2):
            c = Toile(18, 18)
            dessine(c, marks, coeur=n, heart=heart)
            img = finish(c)
            cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
            assert cols <= set(STYLE), (kind, n, sorted(cols - set(STYLE)))
            assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_cristal: ok (%d colours added, hearts plasma and quartz)" % len(ADDED))


if __name__ == "__main__":
    _selfcheck()
