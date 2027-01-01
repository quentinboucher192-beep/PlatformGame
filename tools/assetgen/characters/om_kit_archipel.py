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


# ------------------------------------------------------------------ 1er janvier: the beasts of its second wave
# The nine bosses and the twelve creatures of its second wave are drawn as the Forge's are (om_kit_forge2.Forgee.rangs: every
# clip of a beast in one call), in the colours of the Archipel: `Lunaire`. A creature script:
#
#     from om_kit_archipel import *
#     class Orbitelle(Lunaire):
#         ID = "orbitelle"
#         W, H = 48, 40
#         BOX = (14, 10, 34, 30)         # its box (the JSON size), the pivot at the bottom in the middle
#         MARKS = lis(DESSIN)            # its rest drawing; the heart: « logement du coeur », « coeur », « point blanc »
#         VOL = True
#         def rangees(self):
#             return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer2, tir, "fire")])
#     emit(Orbitelle, __name__)
#
# The clips made: idle, walk, each telegraph_x / x, recover, roar, hurt, death (docstring of om_kit_forge2).
import om_kit_forge2 as _forge2  # noqa: E402

ECLAT_LUNE = (REGOLITHE[0], OPALE[1])                                # the ring of a roar, the glint of a blow
ETEINT = {OPALE[0]: OPALE[4], OPALE[1]: OPALE[4], OPALE[2]: OPALE[4], GLACE[0]: GLACE[2], GLACE[1]: GLACE[2],
          COMETE[0]: COMETE[3], COMETE[1]: COMETE[3], COMETE[2]: COMETE[4], REGOLITHE[0]: REGOLITHE[2],
          REGOLITHE[1]: REGOLITHE[3]}


def anneau(c, r, col=OPALE[1], n=18, label="anneau"):
    """A ring of 1 pixel, `r` round `c` (the roar, the wave)."""
    return Tm(1, col, [(c[0] + r * math.cos(TAU * i / n), c[1] + r * math.sin(TAU * i / n)) for i in range(n + 1)], label)


def jet(a, b, col=OPALE[1], w=2, label="jet"):
    """A stroke of light from a to b (a beam, a breath)."""
    return Tm(w, col, [a, b], label)


def gouttes(pts, col=OPALE[1], label="goutte"):
    return [Em(col, x - 1, y - 1, x + 1, y + 1, label) for x, y in pts]


def nuage(x, y, r=3, col=REGOLITHE[2]):
    """A puff of moon dust, on the floor or in the air."""
    return Em(col, x - r, y - r // 2 - 1, x + r, y, "poussière")


class Lunaire(_forge2.Forgee):
    """A beast of the Archipel's second wave: Forgee.rangs in the colours of the Archipel, the comet heart."""
    REGION = "archipel"
    COEUR = HEART

    def _eteint(self):
        return {i: ETEINT[m.col] for i, m in enumerate(self.MARKS) if m.col in ETEINT}

    def rangs(self, marche, coups, repos=None, cri=None, mort=None):
        # Forgee.rangs reads the Forge's glow and ash: the Archipel's, for the time of the call.
        keep = _forge2.LUEUR, _forge2.CENDRE, _forge2.anneau
        _forge2.LUEUR, _forge2.CENDRE, _forge2.anneau = (OPALE[1], REGOLITHE[0]), (REGOLITHE[1], REGOLITHE[3]), anneau
        try:
            return super().rangs(marche, coups, repos, cri, mort)
        finally:
            _forge2.LUEUR, _forge2.CENDRE, _forge2.anneau = keep

    def _mort(self, mid, sol, mort):
        F = self.f
        noir = self._eteint()
        cx = round(mid[0])
        crack = [fente([(cx, round(mid[1]) - 10), (cx + 1, round(mid[1])), (cx, sol - 2)], w=2)]
        split = ((cx, 0), (cx, self.H))
        chute = 4 if self.VOL else 0
        halves = lambda k: [Moitie(*split, -10 - 6 * k, -1, about=(cx - 8, sol - 1), dx=-k, dy=chute + k),  # noqa: E731
                            Moitie(*split, 12 + 6 * k, 1, about=(cx + 8, sol - 1), dx=2 + k, dy=chute + k)]
        tas = self.TAS or [eclat(REGOLITHE[2], (cx - 10, sol - 1)), eclat(OPALE[2], (cx, sol - 1), 0.4),
                           eclat(REGOLITHE[3], (cx + 10, sol - 1), -0.3), eclat(NUIT[2], (cx - 4, sol - 1), 0.2, 3)] \
            + poussiere(REGOLITHE[1], [(cx - 14, sol - 1), (cx + 14, sol - 1)])
        return [F(dx=-2, coeur="h"), F(coeur=-1, cols=noir, dy=chute // 2), F(coeur=-1, cols=noir, dy=chute, add=crack),
                F(coeur=-2, cols=noir, dy=chute, add=crack, moves=[("*", scale((mid[0], sol), 0.97, 0.97))]),
                F(coeur=-2, cols=noir, cut=halves(0)), self.vide(tas), self.vide(tas)]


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
