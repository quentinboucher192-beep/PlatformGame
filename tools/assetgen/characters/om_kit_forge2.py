"""Outremonde, La Forge noyée, seconde vague : le kit de dessin de ses champions, de ses seigneurs des lieux et de ses
nouvelles créatures.

Pas une créature (son nom ne commence pas par outremonde_). Il reprend le kit des Racines (om_kit_racines2 : les marques
P / E / T, `dessine`, le cœur à ses niveaux, les moitiés de la mort, le x1 plat et le x4 fait des mêmes marques) dans les
couleurs de la Forge (STYLE_FORGE, déjà acceptées par `ink` : la monture Scorielle, 2.242), et ajoute de quoi bâtir les
rangées d'une bête d'un seul coup (`Forgee.rangs`) :

    class Marteleur(Forgee):
        ID = "marteleur"
        W, H = 112, 80
        BOX = (32, 28, 80, 76)        # sa boîte (size du JSON), le pivot en bas au milieu
        MARKS = lis(DESSIN)           # son dessin au repos ; le cœur : « logement du coeur », « coeur », « point blanc »
        CORPS = ("tête", "bras")      # ce qui respire (monte d'un pixel au repos)

        def rangees(self):
            return self.rangs(
                marche=lambda k: dict(tilt=(-2, 0, 2, 0, -2, 0)[k]),          # six images de marche (ou de vol)
                coups=[("", pose_armee, pose_frappe, "hit"),                  # telegraph / attack
                       ("etincelles", armee2, tir2, "fire")])                # telegraph_etincelles / etincelles

Chaque coup : (suffixe, armer(t), frapper(t), événement) ; armer et frapper rendent les arguments d'une image (`F`) pour t de
0 à 1 (quatre images d'annonce, t = 0,25 .. 1 ; cinq de coup, t = 0 .. 1 : l'événement à la première). Le cœur monte seul
pendant l'annonce (n1, n1, n2, n2) et retombe pendant le coup, sauf si la pose donne le sien. Les rangées rendues : idle,
walk, chaque telegraph_x / x, recover, roar, hurt, death (les trois exigées par la construction y sont).

Couleurs (la feuille de style de la Forge, STYLE_FORGE) : le fer FER (clair à noir), la chair brûlée CHAIR, la braise
BRAISE (#ff7a3a, #c2481c, #5a1a0c), la lueur LUEUR (#ff9a3a, #fff2d0), l'or OR (#d8b45c), la cendre CENDRE (#cfc6b0,
#857b6a), le noir NOIR (#0e0b0d) ; et celles des Racines (écorce, sève ambre #ffc24a...) quand il en faut."""
import math
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from om_kit_racines2 import *  # noqa: E402,F401,F403
from om_kit_racines2 import Bete, Tm, Pm, Em, Px, Moitie, fente, eclat, miettes, etincelles, move, scale, chain  # noqa: E402

FER = ("#87939d", "#5b656e", "#3b4249", "#23282e", "#121417")
CHAIR = ("#bb8272", "#955851", "#6e3a3d", "#45222a", "#24131a")
BRAISE = ("#ff7a3a", "#c2481c", "#5a1a0c")
LUEUR = ("#ff9a3a", "#fff2d0")
OR = "#d8b45c"
CENDRE = ("#cfc6b0", "#857b6a")
NOIR = "#0e0b0d"
AMBRE = ("#fff2b0", "#ffc24a", "#e08a2c", "#8a4a1c")
COEUR3 = ("logement du coeur", "coeur", "point blanc")
# les couleurs d'une bête éteinte : chaque teinte claire passe à la plus sombre de sa famille
ETEINT = {BRAISE[0]: BRAISE[2], BRAISE[1]: BRAISE[2], LUEUR[0]: BRAISE[1], LUEUR[1]: CENDRE[1], OR: CENDRE[1],
          AMBRE[0]: AMBRE[3], AMBRE[1]: AMBRE[3], AMBRE[2]: AMBRE[3]}


def anneau(c, r, col=LUEUR[0], n=18, label="anneau"):
    """Un cercle de 1 pixel de rayon `r` autour de `c` (le cri, l'onde)."""
    return Tm(1, col, [(c[0] + r * math.cos(TAU * i / n), c[1] + r * math.sin(TAU * i / n)) for i in range(n + 1)], label)


def jet(a, b, col=LUEUR[0], w=2, label="jet"):
    """Un trait de feu de a à b (une coulée, un souffle)."""
    return Tm(w, col, [a, b], label)


def gouttes(pts, col=BRAISE[0], label="goutte"):
    return [Em(col, x - 1, y - 1, x + 1, y + 1, label) for x, y in pts]


def poussiere(x, y, r=3, col=CENDRE[1]):
    return Em(col, x - r, y - r // 2 - 1, x + r, y, "poussière")


class Forgee(Bete):
    """Une bête de la Forge (voir l'en-tête) : REGION forge, le cœur de braise, ses rangées d'un seul appel."""
    REGION = "forge"
    COEUR = COEUR3
    CORPS = "*"          # ce qui respire au repos
    SOL = None           # la ligne du sol (par défaut le bas de BOX)
    TAS = None           # ce qui reste d'elle (des marques), sinon quelques éclats
    VOL = False          # une volante : elle flotte au repos, ses éclats tombent quand même au sol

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
        rows = [clip("idle", idle, fps=6), clip("walk", walk, fps=8 if not self.VOL else 9, events=[] if self.VOL else [(1, "footstep"), (4, "footstep")])]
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
                kw["add"] = list(kw.get("add", [])) + [anneau(mid, r, LUEUR[0] if k < 4 else LUEUR[1])]
            roar.append(F(**kw))
        rows.append(clip("roar", roar, fps=8, loop=False))
        rows.append(clip("hurt", [F(dx=-2, coeur="h", add=miettes(CENDRE[1], [(x0 + 2, mid[1] - 4), (x1 - 2, mid[1] - 8)])), F(dx=-1)], fps=12, loop=False))
        rows.append(clip("death", self._mort(mid, sol, mort), durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3], loop=False))
        return rows

    def _mort(self, mid, sol, mort):
        F = self.f
        x0, _, x1, _ = self.BOX
        noir = self._eteint()
        cx = round(mid[0])
        crack = [fente([(cx, round(mid[1]) - 10), (cx + 1, round(mid[1])), (cx, sol - 2)], w=2)]
        split = ((cx, 0), (cx, self.H))
        chute = 4 if self.VOL else 0
        halves = lambda k: [Moitie(*split, -10 - 6 * k, -1, about=(cx - 8, sol - 1), dx=-k, dy=chute + k),  # noqa: E731
                            Moitie(*split, 12 + 6 * k, 1, about=(cx + 8, sol - 1), dx=2 + k, dy=chute + k)]
        tas = self.TAS or [eclat(FER[2], (cx - 10, sol - 1)), eclat(BRAISE[1], (cx, sol - 1), 0.4), eclat(FER[3], (cx + 10, sol - 1), -0.3),
                           eclat(CHAIR[2], (cx - 4, sol - 1), 0.2, 3)] + miettes(BRAISE[2], [(cx - 14, sol - 1), (cx + 14, sol - 1)])
        frames = [F(dx=-2, coeur="h"), F(coeur=-1, cols=noir, dy=chute // 2), F(coeur=-1, cols=noir, dy=chute, add=crack),
                  F(coeur=-2, cols=noir, dy=chute, add=crack, moves=[("*", scale((mid[0], sol), 0.97, 0.97))]),
                  F(coeur=-2, cols=noir, cut=halves(0)), self.vide(tas), self.vide(tas)]
        return frames


__all__ = [n for n in dir() if not n.startswith("_")]
