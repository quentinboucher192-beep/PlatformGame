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


# ------------------------------------------------------------------ the bosses of the gardens (1er janvier: nine more, the champions
# and the lords of the place, tools/contentgen/outremonde_jardins_boss.py): one way of animating them all, each script its drawing.
class BossJardin(Bete):
    """A boss of the gardens. Its script gives its drawing (MARKS, COEUR) and the pieces that move, as (selectors, pivot):
    ARME the limb that strikes (telegraph, attack), TETE its head, AILES its wings (flyers: they beat), PATTES its legs (they
    step), PIED the point its body squashes on (the feet); A, B the names of its two other moves (telegraph_A, A ...) and
    fx_a(k), fx_b(k) (k = 0, 1, 2) the marks they throw. VOL: it flies (its clip « move », else « walk »). TERNE: the colours
    of its death ({selector: colour}), POUSSIERE: what is left of it (marks)."""
    REGION = "jardins"
    COEUR = COEUR
    ARME = TETE = AILES = PATTES = None
    PIED = None
    A, B = "tir", "special"
    VOL = False
    TERNE = {}
    POUSSIERE = ()
    SWING = (-35, 40)  # the limb back at the telegraph, forward at the strike (degrees)

    def fx_a(self, k):
        return []

    def fx_b(self, k):
        return []

    def _m(self, arme=0.0, tete=0.0, ailes=0.0, pattes=0.0, sx=1.0, sy=1.0):
        out = []
        if (sx, sy) != (1.0, 1.0):
            out.append(("*", scale(self.PIED or ((self.BOX[0] + self.BOX[2]) // 2, self.BOX[3]), sx, sy)))
        for piece, a in ((self.ARME, arme), (self.TETE, tete), (self.AILES, ailes), (self.PATTES, pattes)):
            if piece and a:
                out.append((piece[0], turn(piece[1], a)))
        return out

    def rangees(self):
        F, m = self.f, self._m
        s0, s1 = self.SWING
        bat = (lambda i: (-18, 0, 18, 0)[i % 4]) if self.AILES else (lambda i: 0)
        idle = [F(dy=(0, 0, 1, 1, 0, 0)[i] if not self.VOL else (0, -1, -1, 0, 1, 1)[i], coeur=1 if i == 2 else 0,
                  moves=m(ailes=bat(i), tete=(0, 2, 3, 2, 0, -2)[i], sx=(1.0, 1.01, 1.02, 1.01, 1.0, 1.0)[i],
                          sy=(1.0, 0.99, 0.98, 0.99, 1.0, 1.0)[i])) for i in range(6)]
        walk = [F(dy=(0, -1, 0, 0, -1, 0)[i], moves=m(pattes=(12, 6, 0, -12, -6, 0)[i], ailes=bat(i),
                                                      tete=(2, 0, -2, 2, 0, -2)[i])) for i in range(6)]
        tele = [F(coeur=c, dx=tremble(i, 4), moves=m(arme=s0 * t, tete=-6 * t, ailes=bat(i)))
                for i, (t, c) in enumerate(((0.4, 1), (0.8, 1), (1.0, 2), (1.0, 2)))]
        attack = [F(dx=3, coeur=2, moves=m(arme=s1, tete=6, ailes=bat(0))), F(dx=2, coeur=1, moves=m(arme=s1 * 0.6, tete=3)),
                  F(dx=1, moves=m(arme=s1 * 0.2)), F()]
        tele_a = [F(coeur=c, dx=tremble(i, 4), moves=m(sx=1.0 + 0.04 * t, sy=1.0 - 0.06 * t, tete=-10 * t, ailes=bat(i)))
                  for i, (t, c) in enumerate(((0.4, 1), (0.8, 1), (1.0, 2), (1.0, 2)))]
        a = [F(dx=2, coeur=2 - min(k, 2) // 2, moves=m(sx=0.97, sy=1.04, tete=8, arme=s1 * 0.5, ailes=bat(k)), add=self.fx_a(min(k, 2)))
             for k in range(4)]
        tele_b = [F(coeur=c, dx=tremble(i, 4), tilt=-3 * t, moves=m(tete=-14 * t, arme=s0 * 0.6 * t, ailes=bat(i)))
                  for i, (t, c) in enumerate(((0.4, 1), (0.8, 1), (1.0, 2), (1.0, 2)))]
        b = [F(coeur=2 if k < 2 else 1, tilt=4, moves=m(tete=10, arme=s1 * 0.7, sx=1.03, sy=0.97, ailes=bat(k)), add=self.fx_b(min(k, 2)))
             for k in range(4)]
        recover = [F(dy=1, coeur=1, moves=m(tete=-4)), F(dy=1, moves=m(tete=-2)), F()]
        roar = [F(), F(moves=m(tete=-12, arme=s0 * 0.5), coeur=1), F(dx=1, moves=m(tete=-18, arme=s0, ailes=-18), coeur=2),
                F(dx=-1, moves=m(tete=-18, arme=s0, ailes=18), coeur=2), F(moves=m(tete=-8), coeur=1), F()]
        hurt = [F(dx=-3, coeur="h", moves=m(tete=-8, sx=1.03, sy=0.96)), F(dx=-1, moves=m(tete=-3))]
        t = self.TERNE
        death = [F(dx=-3, coeur="h", cols=t, moves=m(tete=-10)), F(coeur=-1, cols=t, moves=m(tete=16, arme=s1, sx=1.04, sy=0.94)),
                 F(coeur=-2, cols=t, dy=2, moves=m(tete=24, arme=s1, sx=1.08, sy=0.86)),
                 F(coeur=-2, cols=t, dy=3, moves=m(tete=28, arme=s1, sx=1.1, sy=0.8), keep={"*": 0.6}),
                 F(coeur=-2, cols=t, dy=4, moves=m(tete=28, arme=s1, sx=1.12, sy=0.76), keep={"*": 0.3}),
                 self.vide(list(self.POUSSIERE))]
        return [
            clip("idle", idle, fps=6),
            clip("move" if self.VOL else "walk", walk, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.05, 0.07, 0.1, 0.12], events=[(0, "hit")]),
            clip("telegraph_" + self.A, tele_a, durations=[0.12, 0.14, 0.16, 0.16]),
            clip(self.A, a, durations=[0.06, 0.08, 0.1, 0.12], loop=False, events=[(0, "fire")]),
            clip("telegraph_" + self.B, tele_b, durations=[0.14, 0.16, 0.18, 0.18]),
            clip(self.B, b, durations=[0.08, 0.1, 0.12, 0.14], loop=False, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.16, 0.2, 0.22]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


class PetiteJardin(BossJardin):
    """A creature of the gardens (1er janvier, the twelve more): the animation of BossJardin without the boss's own clips (its
    second move, « recover », « roar »): idle, walk or move, telegraph and attack, telegraph_A and A, hurt, death."""
    B = "_sans"

    def rangees(self):
        garde = {"telegraph_" + self.B, self.B, "recover", "roar"}
        return [r for r in BossJardin.rangees(self) if r[0] not in garde]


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
