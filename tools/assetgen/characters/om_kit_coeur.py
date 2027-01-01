"""Outremonde, le Cœur de l'Outremonde: the drawing kit of its creatures and of its guardian, the kit of the Racines' second wave
(om_kit_racines2.py) with the region's colours added to its style sheet. Not a creature (its name does not start with outremonde_).

The last region, where every thread of the hidden world is tied: its beasts are knots of the eight threads (one of each form Nova
found: gold, blue, turquoise, green, coral, sun, violet, white) round a heart that beats. Four signs on each of them:
  * THE BRAID: a band of two or three threads crossing each other (« tresse »), always in the same order of colours;
  * THE STONE OF FLESH: their body is a dark plum stone, smooth, that a lighter flesh-pink shows through at its seams;
  * THE HEART: orchid (#e070ff), set in a chamber of the stone; it beats twice (« ba-boum ») in the idle, swells and whitens in
    every announce, goes out at death;
  * THE FRAY: their crest is the frayed ends of their threads, lying at rest, bristling up during every announce; at death the
    knot comes undone (the threads drop loose, the stone splits).

Everything of om_kit_racines2 works as there (marks, `dessine`, `Bete`, the hearts, the x1 / x4 rules); added here: the colours
below, the heart `orchidee_du_coeur` (the Jardins already name theirs `orchidee`), `fils(...)` a braid of threads as marks, `battement(k)` the double beat of the idle, and the hit
parts of a guardian (`Gardien`: each mark's part read from its label, `PARTS`).

    python3 tools/assetgen/characters/om_kit_coeur.py      the self-check: every colour added is new, the heart draws at its levels
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_racines2 as kit  # noqa: E402
from om_kit_racines2 import *  # noqa: E402,F401,F403

STONE = ["#9a7aa8", "#6e4e80", "#4a3058", "#2e1c3a", "#1a1024"]        # the stone of flesh, light to dark
FLESH = ["#f4d0de", "#dc94b4", "#ac5c88", "#74365e", "#441e3a"]        # what shows at its seams
THREADS = {"or": "#ffd86a", "bleu": "#6fb4ff", "turquoise": "#3fe0d0", "vert": "#9cf04a", "corail": "#ff8a7a",
           "soleil": "#f4ee78", "violet": "#b48aff", "blanc": "#f6f0ff"}  # the eight threads, in the order of the braid
ORDER = ("or", "bleu", "turquoise", "vert", "corail", "soleil", "violet", "blanc")
KNOT = "#2a1838"                                                        # the dark between two threads
HEART = ("#e070ff", "#fbe8ff", "#6a2a8a", "#2e1640")                    # bright, clear, out, out at last
ADDED = tuple(dict.fromkeys(STONE + FLESH + list(THREADS.values()) + [KNOT] + list(HEART)))

kit.STYLE = kit.STYLE + tuple(c for c in ADDED if c not in kit.STYLE)   # `ink` reads the kit's STYLE when it draws
STYLE = kit.STYLE
kit.COEURS["orchidee_du_coeur"] = HEART
kit._LIGHT.update({HEART[0], HEART[1]} | set(THREADS.values()))
om.BACKDROPS["coeur"] = (om.hex_rgba("#140a1c"), om.hex_rgba("#24122e"), om.hex_rgba("#5a3a6a"), om.hex_rgba("#f4d0de"))
COEURS = kit.COEURS
HEART_LABELS = ("logement du coeur", "coeur", "point blanc")


def fils(a, b, colours, w=1, label="tresse", waves=3, amp=1.0):
    """A braid from a to b (pixels): one line per colour, each crossing the others `waves` times (a sine of `amp` pixels across the
    braid, shifted by its rank), drawn as T marks labelled « tresse : <colour> »."""
    import math
    (x0, y0), (x1, y1) = a, b
    ln = math.hypot(x1 - x0, y1 - y0) or 1.0
    nx, ny = -(y1 - y0) / ln, (x1 - x0) / ln
    n = max(2, int(ln))
    out = []
    for r, name in enumerate(colours):
        pts = []
        for i in range(n + 1):
            t = i / n
            off = amp * math.sin(TAU * waves * t + TAU * r / len(colours))
            pts.append((round(x0 + (x1 - x0) * t + nx * off), round(y0 + (y1 - y0) * t + ny * off)))
        dedup = [p for k, p in enumerate(pts) if k == 0 or p != pts[k - 1]]
        out.append(Tm(w, THREADS[name], dedup, "%s : %s" % (label, name)))
    return out


def battement(k):
    """The double beat of the heart (« ba-boum »): the scale of a beating body at idle frame k of 6 (1, swell, rest, swell less,
    rest, rest)."""
    return (1.0, 1.06, 1.0, 1.03, 1.0, 1.0)[k % 6]


def effiloche(col, pts, label="effilochure"):
    """A frayed end of thread: a line of one pixel (a crest mark, to be erected through `CRETE`)."""
    return Tm(1, col, pts, label)


class Gardien(Bete):
    """A guardian: each mark is drawn under the hit part its label names (`PARTS`: {label start: part}, the first that matches; else
    `PART`); hitparts.py reads them in label mode (cv.tag)."""
    REGION = "coeur"
    PARTS = {}
    PART = "corps"

    def part_of(self, label):
        for start, part in self.PARTS.items():
            if label == start or label.startswith(start):
                return part
        return self.PART


_raster = kit._raster
_CURRENT = []


def _tagged(cv, m, f, clip=None):
    if _CURRENT and _CURRENT[-1] is not None:
        cv.tag = _CURRENT[-1].part_of(m.label)
    return _raster(cv, m, f, clip)


kit._raster = _tagged  # dessine looks it up in the kit at each mark: only a Gardien's frames set a tag


def _f(self, *a, **kw):
    _CURRENT.append(self if isinstance(self, Gardien) else None)
    try:
        return Bete._f_plain(self, *a, **kw)
    finally:
        _CURRENT.pop()


if not hasattr(Bete, "_f_plain"):
    Bete._f_plain = Bete.f
    Bete.f = _f
    _vide = Bete.vide

    def _vide_tagged(self, marks):
        _CURRENT.append(self if isinstance(self, Gardien) else None)
        try:
            return _vide(self, marks)
        finally:
            _CURRENT.pop()
    Bete.vide = _vide_tagged


def poussiere(col, pts):
    """Specks of 2x1 pixels, what is left of an undone knot: lone one-pixel crumbs on an empty frame fail the x4 likeness check."""
    return [Em(col, x, y, x + 1, y, "poussière") for x, y in pts]


def _selfcheck():
    import numpy as np
    assert not set(ADDED) & set(kit.STYLE[:len(kit.STYLE) - len(ADDED)]), "a colour of the Heart is already in the style sheet"
    marks = lis("""P #4a3058 1,1 16,1 16,16 1,16 [pierre]
E #2e1c3a 4,4 12,12 [logement du coeur]
E #e070ff 5,5 11,11 [coeur]
E #fbe8ff 6,6 8,8 [point blanc]""") + fils((1, 14), (16, 14), ORDER[:3])
    for n in (0, 1, 2, "h", -1, -2):
        c = Toile(18, 18)
        dessine(c, marks, coeur=n, heart=HEART_LABELS)
        img = finish(c)
        cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
        assert cols <= set(STYLE), (n, sorted(cols - set(STYLE)))
        assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_coeur: ok (%d colours added, heart orchidee_du_coeur, braid of %d threads)" % (len(ADDED), len(ORDER)))


__all__ = [n for n in kit.__all__] + ["STONE", "FLESH", "THREADS", "ORDER", "KNOT", "HEART", "HEART_LABELS", "fils", "battement",
                                      "effiloche", "Gardien", "poussiere", "kit", "COEURS"]

if __name__ == "__main__":
    _selfcheck()
