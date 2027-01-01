"""Outremonde, la Cité des engrenages, « toutes les entités définitives »: the kit of the region's nine bosses and twelve new
creatures, on top of om_kit_cite (its marks, its colours, its double heart, its comb, its hurt and its death: everything of
om_kit_cite works as there). Not a creature (its name does not start with outremonde_).

What it adds:
* Two materials more, for the beasts of the new wave only (written in fiches/_style.md, « Seconde vague »):
    VERDET  the verdigris of bronze eaten by the years (the Lustre, the Herse): #1c332c #2f5446 #4f8a70 #7fc4a0;
    FEU     the gas flame and the reddened rivet (the Réverbère noir, the Manège): #5a220c #a84a1a #e8782a #ffb45a #fff0d8
            (#ffb45a and #fff0d8 are lights: only shots, flames and sparks, never a surface).
* `Machine`, the base of a new beast: its drawing is its marks (`corps()`: the fiche's block read with `lis`, or marks made in
  code), its double heart (`COEUR_AT` = (cx, top, hw, hh, gap), drawn after the body) and its comb (`LAMES`, the blades of a
  `Crete`, drawn just before the heart); its rows are built from a few poses the beast gives:
    repos(i)         the idle frames 0..3 (the heart beats tic, then tac, by itself);
    pas(i)           the walk (ground) or move (flying) frames 0..5;
    arme(g, k)       the wind-up of the gesture `g` (a name of GESTES) at k = 0.5 (the first notch) and 1 (held);
    frappe(g, k)     the strike at k = 1 (the blow) and 0.5 (coming back);
    effet(g, i)      marks added to the strike's frames 0 and 1 (the blow's light, a spark, the arc of a sound);
    affaisse(k)      the recover (k 0.5, 1) and the pose the death starts its fall from;
    chute(k)         the death's fall, k = 1, 2 (by default the body tips forwards round its foot `PIED` and settles).
  Each returns keyword arguments of `Bete.f` (moves, add, hide, cols, dx, dy...), merged in order (their moves and adds joined).
  GESTES = [(telegraph clip, attack clip, "pres" | "tir"), ...]: one pair per attack of its definition (data/enemies/<id>.json);
  two attacks may share a pair. The telegraph moves by NOTCHES (crans: the pose jumps, then it is held), the heart swells, then its
  bar lights (« chaud »), then strikes (« frappe »); the attack fires on its first frame (« hit » for a blow, « fire » for a shot).
  Also: recover, roar (the change of phase), hurt and death (om_kit_cite's: blanched, a shiver, the heart OUT and nothing moves, the
  spring that uncoils, the fall, the slack strand among chips of enamel), and `EXTRA` rows a beast adds (its `rage`).

    python3 tools/assetgen/characters/om_kit_cite2.py      the self-check: the colours added are new, a small machine builds
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_cite as kit  # noqa: E402
from om_kit_cite import *  # noqa: E402,F401,F403

VERDET = ("#1c332c", "#2f5446", "#4f8a70", "#7fc4a0")
FEU = ("#5a220c", "#a84a1a", "#e8782a", "#ffb45a", "#fff0d8")
ADDED = tuple(dict.fromkeys(VERDET + FEU))
_NEW = tuple(c for c in ADDED if c not in kit.STYLE)
kit.STYLE = kit.STYLE + _NEW   # encre and Bete.clips read the kit's STYLE when they draw
kit._LIGHT.update({FEU[3], FEU[4]})
STYLE = kit.STYLE


def _merge(*ds):
    out = {}
    for d in ds:
        for k, v in (d or {}).items():
            if k in ("moves", "add", "under", "hide") and k in out:
                a = out[k] if isinstance(out[k], (list, tuple)) else [out[k]]
                b = v if isinstance(v, (list, tuple)) else [v]
                out[k] = list(a) + list(b)
            elif k == "cols" and k in out:
                out[k] = dict(out[k], **v)
            elif k in ("dx", "dy") and k in out:
                out[k] = out[k] + v
            else:
                out[k] = v
    return out


def etincelle(c, r=3, label="éclat du coup"):
    """A star of light #fbe6ff of four rays round `c` (the light of a blow, drawn without outline)."""
    x, y = c
    return [Tm(1, CENTRE, [(x - r, y), (x + r, y)], label, nu=True), Tm(1, CENTRE, [(x, y - r), (x, y + r)], label, nu=True),
            Px(FRAPPE, (x, y), label)]


def son(c, radii, a0, a1, col=None, label="arc du son"):
    """Arcs of 1 px round `c`, from the angle a0 to a1 (degrees, y down): a sound, a swing, a gust."""
    out = []
    for r in radii:
        n = max(4, int(r))
        pts = [(entier(c[0] + r * math.cos(math.radians(a0 + (a1 - a0) * k / n))),
                entier(c[1] + r * math.sin(math.radians(a0 + (a1 - a0) * k / n)))) for k in range(n + 1)]
        out.append(Tm(1, col or VIOLET[3], pts, label, nu=True))
    return out


def vitesse(x0, x1, ys, col=None, label="ligne de vitesse"):
    """Lines of speed of 1 px behind a beast that rushes (from x0 to x1, one per row of `ys`)."""
    return [Tm(1, col or ACIER[3], [(x0, y), (x1, y)], label, nu=True) for y in ys]


class Machine(Bete):
    """A beast of the second wave of the Cité (see the docstring)."""
    REGION = "cite"
    DESSIN = ""
    COEUR_AT = None
    LAMES = ()
    GESTES = ()
    FLY = False
    PIED = None          # the point it tips over round when it dies (default: the middle of the bottom of its box)
    RESSORT = None       # where the spring of its death uncoils from
    ECAILLES = ()        # where its chips of enamel lie at the end
    ECAILLE = None       # where the chip of its hurt falls from
    EXTRA = ()           # [(name, [pose kwargs ...], durations)]

    def __init__(self):
        cls = type(self)
        if "_read" not in cls.__dict__:
            cls._read = True
            body = lis(cls.DESSIN) + list(self.corps())
            comb = [Tm(w, ca, a, "crête couchée, lame %d" % (k + 1)) for k, (w, a, b, ca, cb) in enumerate(cls.LAMES)]
            heart = coeur_double(*cls.COEUR_AT) if cls.COEUR_AT else []
            cls.MARKS = body + comb + heart + list(self.devant())
            cls.COEUR = tuple(cls.COEUR_AT) if cls.COEUR_AT else None
            cls.CRETE = Crete(cls.LAMES) if cls.LAMES else None

    # ---------------------------------------------------------------- what a beast gives
    def corps(self):
        return []

    def devant(self):
        return []

    def repos(self, i):
        return {}

    def pas(self, i):
        return {"dy": (0, -1, 0, 0, -1, 0)[i]}

    def arme(self, g, k):
        return {}

    def frappe(self, g, k):
        return {}

    def effet(self, g, i):
        return []

    def affaisse(self, k):
        return {"dy": entier(k)}

    def chute(self, k):
        foot = self.PIED or ((self.BOX[0] + self.BOX[2]) / 2.0, self.BOX[3])
        if self.FLY:
            drop = self.H - 2 - self.BOX[3]
            return {"moves": [("*", enchaine(tourne(foot, 20 * k), decale(0, min(drop, entier(drop * k / 2)))))]}
        return {"moves": [("*", tourne(foot, 9 * k))], "dy": k}

    # ---------------------------------------------------------------- the rows
    def P(self, *ds, **kw):
        return self.f(**_merge(*ds, kw))

    def rangees(self):
        P = self.P
        gestes = list(self.GESTES)
        rows = [clip("idle", [P(self.repos(0)), P(self.repos(1), coeur="tic"), P(self.repos(2)), P(self.repos(3), coeur="tac")],
                     fps=5)]
        rows.append(clip("move" if self.FLY else "walk", [P(self.pas(i)) for i in range(6)], fps=8,
                         events=None if self.FLY else [(1, "footstep"), (4, "footstep")]))
        faits = set()
        for tele, atk, kind in gestes:
            g = atk
            if tele not in faits:
                faits.add(tele)
                rows.append(clip(tele, [P(self.arme(g, 0.5), crete="mi"), P(self.arme(g, 0.5), crete="mi", coeur="gonfle"),
                                        P(self.arme(g, 1.0), crete=1, coeur="chaud"),
                                        P(self.arme(g, 1.0), crete=1, coeur="frappe", dx=1)],
                                 durations=crans(2, 0.08, 0.16)))
            if atk not in faits:
                faits.add(atk)
                rows.append(clip(atk, [P(self.frappe(g, 1.0), crete=1, coeur="frappe", add=self.effet(g, 0)),
                                       P(self.frappe(g, 1.0), crete=1, coeur="chaud", add=self.effet(g, 1)),
                                       P(self.frappe(g, 0.5), crete="mi"), P(crete="mi")],
                                 durations=[0.05, 0.1, 0.1, 0.12], events=[(0, "hit" if kind == "pres" else "fire")]))
        rows.append(clip("recover", [P(self.affaisse(0.5), crete="mi"), P(self.affaisse(1.0)), P(self.affaisse(0.5))],
                         durations=[0.16, 0.2, 0.2]))
        g0 = gestes[0][1] if gestes else None
        rows.append(clip("roar", [P(self.arme(g0, 0.5), crete="mi", coeur="gonfle"), P(self.arme(g0, 1.0), crete=1, coeur="chaud"),
                                  P(self.arme(g0, 1.0), crete=1, coeur="frappe", dx=1, add=self.effet(g0, 1)),
                                  P(self.arme(g0, 1.0), crete=1, coeur="frappe", dx=-1, add=self.effet(g0, 1)),
                                  P(self.arme(g0, 0.5), crete=1, coeur="chaud"), P(crete="mi", coeur="gonfle")], fps=7))
        for name, poses, durs in self.EXTRA:
            rows.append(clip(name, [P(p) for p in poses], durations=durs))
        rows.append(clip("hurt", self.hurt_type(ecaille=self.ECAILLE or (self.BOX[2] - 2, self.BOX[1] + 2)), durations=[0.08, 0.14]))
        base = self.RESSORT or ((self.BOX[0] + self.BOX[2]) // 2, self.BOX[1] + 2)
        sol = self.H - 1
        eca = list(self.ECAILLES) or [(self.BOX[0] - 2, sol), (self.BOX[2] + 2, sol)]
        rows.append(clip("death", self.mort_debut() + [
            P(self.affaisse(1.0), coeur="eteint", add=ressort_spiral(base, 8)),
            P(self.chute(1), coeur="eteint", add=ressort_spiral((base[0], base[1] + 3), 4, label="ressort qui retombe")),
            P(self.chute(2), coeur="eteint", add=brin_mou((base[0], sol), 4, 1) + ecailles(eca))],
            durations=[0.10, 0.10, 0.18, 0.10, 0.12, 0.16]))
        return rows


__all__ = [n for n in kit.__all__] + ["VERDET", "FEU", "STYLE", "Machine", "etincelle", "son", "vitesse", "_merge"]


def _selfcheck():
    known = set(kit.STYLE[:len(kit.STYLE) - len(_NEW)])
    assert not set(ADDED) & known, "a colour added is already in the style sheet: %s" % sorted(set(ADDED) & known)

    class Essai(Machine):
        ID = "essai_cite2"
        W, H = 40, 40
        BOX = (12, 16, 28, 40)
        DESSIN = """
        corps : P #7d6236 13,39 13,18 27,18 27,39
        face éclairée : P #a3854b 13,39 13,18 18,18 18,39
        lueur : T1 #e8b878 13,38 13,19
        lame de vert-de-gris : P #4f8a70 20,20 26,20 26,24 20,24
        """
        COEUR_AT = (22, 27, 2, 3, 1)
        LAMES = [(1, [(14, 18), (8, 14)], [(15, 18), (13, 8)], VIOLET[2], VIOLET[3])]
        GESTES = [("telegraph", "attack", "pres")]

    rows = Essai().clips()
    assert [r[0] for r in rows][:4] == ["idle", "walk", "telegraph", "attack"], [r[0] for r in rows]
    print("om_kit_cite2: ok (%d colours added, %d rows for a machine)" % (len(_NEW), len(rows)))


if __name__ == "__main__":
    _selfcheck()
