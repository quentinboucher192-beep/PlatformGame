"""Outremonde, les Galeries de poussière, seconde vague (1er janvier) : le kit de dessin de ses champions, de ses seigneurs
des lieux et de ses nouvelles créatures. Pas une créature (son nom ne commence pas par outremonde_).

Il reprend le kit des Galeries (om_kit_galeries : les couleurs de la poussière, de la soie, de la cendre, de la poudre de
phalène, de la lueur froide, le cœur « lueur ») et la manière de la Forge (om_kit_forge2.Forgee.rangs : les rangées d'une
bête d'un seul appel), dans les couleurs du noir :

    class Mante(Galerienne):
        ID = "mante_cendre"
        W, H = 96, 88
        BOX = (28, 30, 68, 86)        # sa boîte (size du JSON), le pivot en bas au milieu
        MARKS = lis(DESSIN)           # son dessin au repos ; le cœur : « logement du coeur », « coeur », « point blanc »
        CORPS = ("tête", "faux")      # ce qui respire (monte d'un pixel au repos)

        def rangees(self):
            return self.rangs(marche=lambda k: dict(tilt=(-2, 0, 2, 0, -2, 0)[k]),
                              coups=[("", armer, frapper, "hit"), ("faux", armer2, frapper2, "fire")])

Chaque coup : (suffixe, armer(t), frapper(t), événement) ; armer et frapper rendent les arguments d'une image (`F`) pour t
de 0 à 1 (quatre images d'annonce, t = 0,25 .. 1 ; cinq de coup, t = 0 .. 1 : l'événement à la première). Les rangées
rendues : idle, walk, chaque telegraph_x / x, recover, roar, hurt, death.

Pour une créature ordinaire, `self.petite(marche, armer, frapper)` rend idle, walk, telegraph, attack, hurt, death.

Le cœur de toute bête des Galeries : « lueur » (#c8d0ff, clair #eef0ff ; éteint #5a5c8c puis #34345a).
Couleurs (om_kit_galeries) : DUST (#e6dccb .. #4e4540), SILK (#f6f2ea, #ddd6ca, #b8b0a4), ASH (#8a8490 .. #2c2834),
MOTH (#d8c0a0 .. #5c4434), GLOW (#eef0ff .. #34345a), EYE #1a1820.

    python3 tools/assetgen/characters/om_kit_galeries2.py      le contrôle : une bête d'essai, toutes ses rangées
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from om_kit_galeries import *  # noqa: E402,F401,F403
from om_kit_galeries import DUST, SILK, ASH, MOTH, GLOW, EYE, poussiere, nuage  # noqa: E402
from om_kit_forge2 import Forgee, anneau, jet, gouttes  # noqa: E402,F401
from om_kit_racines2 import Moitie, fente, eclat, miettes, etincelles, move, scale, turn, chain, clip, tremble, Tm, Em, Pm  # noqa: E402,F401

COEUR3 = ("logement du coeur", "coeur", "point blanc")
# les couleurs d'une bête éteinte : chaque teinte claire passe à une plus sombre de sa famille
ETEINT = {GLOW[0]: GLOW[3], GLOW[1]: GLOW[3], GLOW[2]: GLOW[4], DUST[0]: DUST[2], DUST[1]: DUST[3], SILK[0]: SILK[2],
          SILK[1]: SILK[2], MOTH[0]: MOTH[2], MOTH[1]: MOTH[3], ASH[0]: ASH[2], ASH[1]: ASH[3]}


def souffle(c, r, col=GLOW[1]):
    """Le cri d'une bête du noir : un anneau de lueur froide."""
    return anneau(c, r, col)


class Galerienne(Forgee):
    """Une bête des Galeries (voir l'en-tête) : REGION galeries, le cœur de lueur, ses rangées d'un seul appel."""
    REGION = "galeries"
    COEUR = COEUR3

    def _eteint(self):
        return {i: ETEINT[m.col] for i, m in enumerate(self.MARKS) if m.col in ETEINT}

    def rangs(self, marche, coups, repos=None, cri=None, mort=None):
        import om_kit_forge2 as forge
        avant = forge.LUEUR
        forge.LUEUR = (GLOW[1], GLOW[0])  # le cri : un anneau de lueur froide, pas de braise
        try:
            return Forgee.rangs(self, marche, coups, repos, cri, mort)
        finally:
            forge.LUEUR = avant

    def _mort(self, mid, sol, mort):
        F = self.f
        noir = self._eteint()
        cx = round(mid[0])
        crack = [fente([(cx, round(mid[1]) - 8), (cx + 1, round(mid[1])), (cx, sol - 2)], w=2, col=ASH[3])]
        split = ((cx, 0), (cx, self.H))
        chute = 4 if self.VOL else 0
        halves = lambda k: [Moitie(*split, -10 - 6 * k, -1, about=(cx - 8, sol - 1), dx=-k, dy=chute + k),  # noqa: E731
                            Moitie(*split, 12 + 6 * k, 1, about=(cx + 8, sol - 1), dx=2 + k, dy=chute + k)]
        tas = self.TAS or (poussiere(DUST[2], [(cx - 12, sol - 1), (cx - 4, sol - 2), (cx + 6, sol - 1), (cx + 13, sol - 2)])
                           + poussiere(ASH[1], [(cx - 8, sol - 1), (cx + 2, sol - 1), (cx + 10, sol - 1)])
                           + [eclat(DUST[3], (cx - 2, sol - 1), 0.3, 3)])
        return [F(dx=-2, coeur="h"), F(coeur=-1, cols=noir, dy=chute // 2), F(coeur=-1, cols=noir, dy=chute, add=crack),
                F(coeur=-2, cols=noir, dy=chute, add=crack, moves=[("*", scale((mid[0], sol), 0.97, 0.97))]),
                F(coeur=-2, cols=noir, cut=halves(0)), self.vide(tas), self.vide(tas)]

    def petite(self, marche, armer, frapper, repos=None):
        """Les rangées d'une créature ordinaire : idle, walk, telegraph, attack, hurt, death (ses attaques sont CLASSIC)."""
        rows = self.rangs(marche, [("", armer, frapper, "fire")], repos=repos)
        keep = ("idle", "walk", "telegraph", "attack", "hurt", "death")
        return [r for r in rows if r[0] in keep]


__all__ = [n for n in dir() if not n.startswith("_")]


def _selfcheck():
    class _Essai(Galerienne):
        ID = "g2_essai"
        W, H = 40, 30
        BOX = (10, 8, 30, 28)
        MARKS = lis("""E #625c6a 10,10 30,28 [corps]
E #34345a 16,14 24,22 [logement du coeur]
E #c8d0ff 17,15 23,21 [coeur]
E #eef0ff 18,16 19,17 [point blanc]
T1 #9c8c78 12,27 28,27 [pied]""")
        CORPS = ("corps",)

        def rangees(self):
            return self.rangs(lambda k: dict(tilt=(-1, 0, 1, 0, -1, 0)[k]),
                              [("", lambda t: dict(tilt=-2 * t), lambda t: dict(tilt=2 * (1 - t)), "hit")])
    rows = _Essai().rangees()
    names = [r[0] for r in rows]
    assert names == ["idle", "walk", "telegraph", "attack", "recover", "roar", "hurt", "death"], names
    small = _Essai().petite(lambda k: {}, lambda t: {}, lambda t: {})
    assert [r[0] for r in small] == ["idle", "walk", "telegraph", "attack", "hurt", "death"]
    print("om_kit_galeries2: ok")


if __name__ == "__main__":
    _selfcheck()
