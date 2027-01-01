"""Outremonde, le Ciel des épaves, seconde vague : le kit de dessin de ses champions, de ses seigneurs des lieux et de ses
nouvelles créatures.

Pas une créature (son nom ne commence pas par outremonde_). Il reprend le kit du Ciel (om_kit_ciel : les couleurs des épaves
ajoutées à la feuille de style du kit des Racines, le cœur « follet ») et ajoute de quoi bâtir toutes les rangées d'une bête
d'un seul appel (`Epave.rangs`), comme le kit de la Forge (om_kit_forge2.Forgee) :

    class Proue(Epave):
        ID = "figure_proue"
        W, H = 112, 88
        BOX = (34, 30, 80, 84)        # sa boîte (size du JSON), le pivot en bas au milieu
        MARKS = lis(DESSIN)           # son dessin au repos ; le cœur : « logement du coeur », « coeur », « point blanc »
        CORPS = ("tête", "bras")      # ce qui respire (monte d'un pixel au repos)

        def rangees(self):
            return self.rangs(
                marche=lambda k: dict(tilt=(-2, 0, 2, 0, -2, 0)[k]),          # six images de marche (ou de vol)
                coups=[("", pose_armee, pose_frappe, "hit"),                  # telegraph / attack
                       ("eperon", armee2, ruee2, "fire")])                   # telegraph_eperon / eperon

Chaque coup : (suffixe, armer(t), frapper(t), événement) ; armer et frapper rendent les arguments d'une image (`F`) pour t de
0 à 1 (quatre images d'annonce, t = 0,25 .. 1 ; cinq de coup, t = 0 .. 1 : l'événement à la première). Le cœur monte seul
pendant l'annonce et retombe pendant le coup. Les rangées rendues : idle, walk, chaque telegraph_x / x, recover, roar, hurt,
death (les trois exigées par la construction y sont).

Couleurs (om_kit_ciel) : le bois blanchi BOIS (WOOD, clair à sombre), le laiton rouillé LAITON (BRASS), la toile TOILE (SAIL),
le fer FER (IRON), la lueur des fantômes SPECTRE (GHOST), l'encre des yeux EYE. Le signe de la région sur chaque bête :
quelque chose d'un navire (planche, voile, cordage, ferrure), la lueur verte qui vient du dedans, le cœur un petit feu follet
dans une cage de bois ou de laiton."""
import math
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from om_kit_ciel import *  # noqa: E402,F401,F403
from om_kit_ciel import WOOD, BRASS, SAIL, IRON, GHOST, EYE, HEART, brume  # noqa: E402
from om_kit_racines2 import Bete, Tm, Em, Moitie, fente, eclat, miettes, move, scale  # noqa: E402

BOIS, LAITON, TOILE, FER, SPECTRE = WOOD, BRASS, SAIL, IRON, GHOST
COEUR3 = HEART
# une bête éteinte : la lueur passe au vert sombre, le laiton et la toile pâlissent vers le gris
ETEINT = {GHOST[0]: GHOST[3], GHOST[1]: GHOST[3], GHOST[2]: GHOST[4], BRASS[0]: BRASS[3], BRASS[1]: BRASS[3],
          SAIL[0]: SAIL[3], SAIL[1]: SAIL[3], WOOD[0]: WOOD[2], WOOD[1]: WOOD[3]}


def anneau(c, r, col=GHOST[1], n=18, label="anneau"):
    """Un cercle de 1 pixel de rayon `r` autour de `c` (le cri, l'onde, la rafale)."""
    return Tm(1, col, [(c[0] + r * math.cos(TAU * i / n), c[1] + r * math.sin(TAU * i / n)) for i in range(n + 1)], label)


def souffle(a, b, col=SAIL[0], label="souffle"):
    """Un trait de vent de a à b (la rafale, le sillage)."""
    return Tm(1, col, [a, b], label, bare=True)


def vent(x, y, k=0, col=SAIL[0]):
    """Trois traits de vent en avant de (x, y), plus loin à chaque image k."""
    return [souffle((x + k, y - 4), (x + 6 + k, y - 5), col), souffle((x + 1 + k, y), (x + 8 + k, y), SAIL[1]),
            souffle((x + k, y + 4), (x + 6 + k, y + 5), col)]


def lueurs(pts, col=GHOST[2], label="lueur"):
    return [Em(col, x - 1, y - 1, x + 1, y + 1, label) for x, y in pts]


def poussiere(x, y, r=3, col=WOOD[2]):
    return Em(col, x - r, y - r // 2 - 1, x + r, y, "poussière")


class Epave(Bete):
    """Une bête du Ciel des épaves (voir l'en-tête) : REGION ciel, le cœur follet, ses rangées d'un seul appel."""
    REGION = "ciel"
    COEUR = COEUR3
    CORPS = "*"          # ce qui respire au repos
    SOL = None           # la ligne du sol (par défaut le bas de BOX)
    TAS = None           # ce qui reste d'elle (des marques), sinon quelques éclats de bois
    VOL = False          # une volante : elle flotte au repos, ses débris tombent quand même

    def _respire(self, k):
        return [(self.CORPS, move(0, -k))] if k else []

    def _eteint(self):
        cols = {}
        for i, m in enumerate(self.MARKS):
            if m.col in ETEINT:
                cols[i] = ETEINT[m.col]
        return cols

    def rangs(self, marche, coups, repos=None, cri=None, mort=None):
        F = self.f
        x0, y0, x1, y1 = self.BOX
        mid = ((x0 + x1) / 2.0, (y0 + y1) / 2.0)
        sol = self.SOL or y1
        up = (0, 1, 1, 1, 0, 0) if not self.VOL else (0, 1, 2, 2, 1, 0)
        idle = []
        for k in range(6):
            kw = dict((repos or (lambda k: {}))(k))
            kw["moves"] = self._respire(up[k]) + list(kw.get("moves", []))
            kw.setdefault("coeur", 1 if k == 2 else 0)
            idle.append(F(**kw))
        walk = [F(**marche(k)) for k in range(6)]
        rows = [clip("idle", idle, fps=6), clip("walk", walk, fps=8 if not self.VOL else 9,
                                                 events=[] if self.VOL else [(1, "footstep"), (4, "footstep")])]
        for suffixe, armer, frapper, evenement in coups:
            tele, att = [], []
            for i, t in enumerate((0.25, 0.5, 0.75, 1.0)):
                kw = dict(armer(t))
                kw.setdefault("coeur", (1, 1, 2, 2)[i])
                if i == 3:
                    kw["dx"] = kw.get("dx", 0) + (1 if kw.get("dx", 0) >= 0 else -1)
                tele.append(F(**kw))
            for i, t in enumerate((0.0, 0.25, 0.5, 0.75, 1.0)):
                kw = dict(frapper(t))
                kw.setdefault("coeur", (2, 1, 1, 0, 0)[i])
                att.append(F(**kw))
            rows.append(clip("telegraph_" + suffixe if suffixe else "telegraph", tele, durations=[0.14, 0.16, 0.16, 0.16]))
            rows.append(clip(suffixe or "attack", att, durations=[0.05, 0.07, 0.09, 0.1, 0.12], events=[(0, evenement)]))
        lourd = self._respire(-1)
        rows.append(clip("recover", [F(dy=1, moves=lourd, coeur=1), F(dy=1, moves=lourd), F()], durations=[0.18, 0.22, 0.24]))
        c = cri or (lambda k: {})
        roar = []
        for k in range(6):
            kw = dict(c(k))
            kw.setdefault("moves", [("*", scale((mid[0], sol), 1 + 0.02 * min(k, 3), 1 + 0.02 * min(k, 3)))] if 1 <= k <= 4 else [])
            kw.setdefault("coeur", 2 if 2 <= k <= 4 else 1 if k == 1 else 0)
            if 2 <= k <= 4:
                r = min(0.35 * (x1 - x0) + 6 * (k - 1), mid[0] - 2, self.W - mid[0] - 3, mid[1] - 2, self.H - mid[1] - 3)
                kw["add"] = list(kw.get("add", [])) + [anneau(mid, r, GHOST[1] if k < 4 else GHOST[0])]
            roar.append(F(**kw))
        rows.append(clip("roar", roar, fps=8, loop=False))
        rows.append(clip("hurt", [F(dx=-2, coeur="h", add=miettes(WOOD[1], [(x0 + 2, mid[1] - 4), (x1 - 2, mid[1] - 8)])),
                                  F(dx=-1)], fps=12, loop=False))
        rows.append(clip("death", self._mort(mid, sol, mort), durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3], loop=False))
        return rows

    def _mort(self, mid, sol, mort):
        F = self.f
        noir = self._eteint()
        cx = round(mid[0])
        crack = [fente([(cx, round(mid[1]) - 10), (cx + 1, round(mid[1])), (cx, sol - 2)], w=2)]
        split = ((cx, 0), (cx, self.H))
        chute = 4 if self.VOL else 0
        halves = lambda k: [Moitie(*split, -10 - 6 * k, -1, about=(cx - 8, sol - 1), dx=-k, dy=chute + k),  # noqa: E731
                            Moitie(*split, 12 + 6 * k, 1, about=(cx + 8, sol - 1), dx=2 + k, dy=chute + k)]
        tas = self.TAS or ([eclat(WOOD[2], (cx - 10, sol - 1)), eclat(WOOD[3], (cx, sol - 1), 0.4), eclat(IRON[2], (cx + 10, sol - 1), -0.3),
                            eclat(WOOD[1], (cx - 4, sol - 1), 0.2, 3)] + brume(GHOST[1], [(cx - 14, sol - 3), (cx + 13, sol - 4)]))
        frames = [F(dx=-2, coeur="h"), F(coeur=-1, cols=noir, dy=chute // 2), F(coeur=-1, cols=noir, dy=chute, add=crack),
                  F(coeur=-2, cols=noir, dy=chute, add=crack, moves=[("*", scale((mid[0], sol), 0.97, 0.97))]),
                  F(coeur=-2, cols=noir, cut=halves(0)), self.vide(tas), self.vide(tas)]
        return frames


__all__ = [n for n in dir() if not n.startswith("_")]
