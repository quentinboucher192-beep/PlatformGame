"""Outremonde, le Cœur de l'Outremonde (1er janvier): the small creatures of the region, the kit om_kit_coeur with a class `Petite`
that builds every clip of a small beast from its marks `corps(ph, ouvre, chaud)` (as the Conduits' `Petite` of om_kit_conduits.py
does), and a few pieces of the region made of marks. Not a creature (its name does not start with outremonde_).

Everything of om_kit_coeur works as there (the stone of flesh, the eight threads, `fils`, the orchid heart, `battement`,
`poussiere`). Added here:

* `BLOOD` (the blood of the Heart, light to dark: « rouge sombre » of the Grumelle, of the Plaquette; its last tone the black blood of the
  Globuline), colours the style sheet already has (the Lacs' reds);
* pieces, each a list of marks labelled `label : ...` so that one selector (`label`) picks the whole piece:
  `pierre(x0, y0, x1, y1, label)` a body of the stone of flesh (its dark underside, a seam of flesh, a light cap, one bright spot),
  `chambre(c, r)` the orchid heart in its chamber (the three marks of HEART_LABELS), `tresse(pts, colours)` a braid along a polyline
  (each thread crossing the others), `meche(a, couche, dresse, t, col)` a frayed end lying (t = 0) or bristling (t = 1), labelled
  « crête : <colour> », `oeil(c)`, `goutte(c)` a drop of blood, `perle(c, col)` a bead;
* `Petite`: the base of a small beast of the Heart (REGION "coeur", COEUR = HEART_LABELS). `corps(ph, ouvre, chaud)` gives its marks
  (ph: the phase of its step, its wingbeat or its roll, radians; ouvre 0..1: how far its blow has gone; chaud 0..2: its announce, the
  frayed ends bristling and the heart swelling with it), `bouge(ph, ouvre, chaud)` moves added to every frame, `trait()` the marks of its
  blow and `trait2()` those of its second one (DEUX: its clips telegraph_<DEUX> and <DEUX>). The clips are built here: idle (the double
  beat « ba-boum »), walk (or move when VOL; none when FIXE), telegraph, attack, telegraph_<DEUX>, <DEUX>, hurt, death (the heart out, the
  threads drop loose, the stone splits in two, then two loose threads and a little dust are left).

    python3 tools/assetgen/characters/om_kit_coeur_petites.py      the self-check: the pieces draw with the style sheet's colours
"""
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import om_kit_coeur as coeur_kit  # noqa: E402
from om_kit_coeur import *  # noqa: E402,F401,F403

BLOOD = ["#ff9a8c", "#b04a5c", "#6b1f2a", "#5e1f33", "#2c1f26"]   # light to dark; the last: the black blood


# ------------------------------------------------------------------ pieces (lists of marks)
def pierre(x0, y0, x1, y1, label="corps", ramp=None, couture=True, eclat=True):
    """A rounded body of the stone of flesh: its dark underside, its mass, the flesh at its lower seam, a lighter cap up and left, one
    bright spot (when it is big enough)."""
    ramp = ramp or STONE
    w, h = x1 - x0, y1 - y0
    out = [Em(ramp[3], x0, y0 + 1, x1, y1, label + " : ombre"), Em(ramp[2], x0, y0, x1, y1 - max(1, h // 6), label + " : masse")]
    if couture and h >= 5:
        out.append(Tm(1, FLESH[2], [(x0 + round(w * 0.25), y1 - max(1, h // 5)), (x0 + round(w * 0.5), y1 - max(1, h // 8)),
                                    (x1 - round(w * 0.22), y1 - max(1, h // 5))], label + " : couture"))
    out.append(Em(ramp[1], x0 + w * 0.16, y0 + h * 0.1, x1 - w * 0.34, y0 + h * 0.45, label + " : reflet"))
    if eclat and w >= 6 and h >= 5:
        out.append(Em(ramp[0], x0 + w * 0.24, y0 + h * 0.16, x0 + w * 0.24 + max(1, w // 8), y0 + h * 0.16, label + " : éclat"))
    return out


def chambre(c, r=1, fond=KNOT):
    """The orchid heart in its chamber of stone: the three marks of HEART_LABELS, radius `r` (the heart 2r + 1 pixels wide); r = 0.5: a
    heart of 2x2 pixels, its clear point on its upper left pixel (for the smallest beasts: it still swells to 6x6 in an announce)."""
    x, y = c
    if r == 0.5:
        return [Em(fond, x - 1, y - 1, x + 2, y + 2, HEART_LABELS[0]), Em(HEART[0], x, y, x + 1, y + 1, HEART_LABELS[1]),
                Em(HEART[1], x, y, x, y, HEART_LABELS[2])]
    return [Em(fond, x - r - 1, y - r - 1, x + r + 1, y + r + 1, HEART_LABELS[0]), Em(HEART[0], x - r, y - r, x + r, y + r, HEART_LABELS[1]),
            Em(HEART[1], x - r, y - r, x - r, y - r, HEART_LABELS[2])]


def _polyline(pts, n):
    """`n` + 1 points evenly along the polyline `pts`, with the unit normal there."""
    segs = [(a, b, math.hypot(b[0] - a[0], b[1] - a[1])) for a, b in zip(pts[:-1], pts[1:])]
    total = sum(s[2] for s in segs) or 1.0
    out = []
    for i in range(n + 1):
        d = total * i / n
        for a, b, ln in segs:
            if d <= ln + 1e-9 or (a, b, ln) == segs[-1]:
                t = min(1.0, d / ln) if ln else 0.0
                nx, ny = (-(b[1] - a[1]) / ln, (b[0] - a[0]) / ln) if ln else (0.0, 1.0)
                out.append(((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t), (nx, ny)))
                break
            d -= ln
    return out, total


def tresse(pts, colours, w=1, amp=1.0, waves=None, label="tresse", phase=0.0):
    """A braid along the polyline `pts`: one line per colour, each crossing the others (a sine of `amp` pixels across it, shifted by its
    rank and by `phase`), as T marks labelled « <label> : <colour> »."""
    samples, total = _polyline(pts, max(2, int(total_len(pts))))
    waves = waves if waves is not None else max(1.0, total / 5.0)
    lines = []
    for r, name in enumerate(colours):
        line = []
        for i, ((x, y), (nx, ny)) in enumerate(samples):
            t = i / (len(samples) - 1)
            off = amp * math.sin(TAU * waves * t + TAU * r / len(colours) + phase)
            line.append((round(x + nx * off), round(y + ny * off)))
        lines.append(line)
    # interleaved: the braid cut in short lengths, each thread on top in its turn (a true braid, not the last colour over all)
    n = len(samples)
    step = max(2, int(round(n / (waves * len(colours)))))
    out = []
    for j, s0 in enumerate(range(0, n - 1, step)):
        s1 = min(n, s0 + step + 1)
        for k in range(len(colours)):
            r = (k + j + 1) % len(colours)
            seg = [q for i, q in enumerate(lines[r][s0:s1]) if i == 0 or q != lines[r][s0 + i - 1]]
            out.append(Tm(w, THREADS[colours[r]], seg, "%s : %s" % (label, colours[r])))
    return out


def total_len(pts):
    return sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(pts[:-1], pts[1:]))


def meche(a, couche, dresse, t, col, label="crête"):
    """A frayed end of thread from `a`: along the points `couche` lying (t = 0), `dresse` bristling (t = 1), in between through `mix`."""
    tip = mix(couche, dresse, max(0.0, min(1.0, t)))
    return Tm(1, THREADS[col], [a] + [(round(x), round(y)) for x, y in tip], "%s : %s" % (label, col))


def oeil(c, col=HEART[1], label="oeil"):
    return Px(col, c, label)


def goutte(c, ramp=BLOOD, label="goutte"):
    """A drop of blood, its point up."""
    x, y = c
    return [Pm(ramp[2], [(x, y - 2), (x + 1, y), (x + 1, y + 1), (x - 1, y + 1), (x - 1, y)], label), Px(ramp[0], (x, y), label)]


def perle(c, col="blanc", label="perle"):
    x, y = c
    return [Em(THREADS[col], x - 1, y - 1, x + 1, y + 1, label), Px("#f6f0ff", (x - 1, y - 1), label)]


def _present(marks, sels):
    """The selectors of `sels` that pick at least one of `marks` (a death's moves name pieces a beast may not have)."""
    return tuple(s for s in sels if any(picks(s, i, m) for i, m in enumerate(marks)))


# ------------------------------------------------------------------ the class
class Petite(Bete):
    """A small creature of the Heart (see the docstring). VOL: it flies (move instead of walk, it bobs, it falls when it dies); FIXE: it
    does not move (no walk clip). AXE: the centre of its beat (its foot by default; a flyer: the middle of its box). SOMBRE: the colours
    of its death ({selector: colour}). FILS: the two threads left on the floor. FENTE: the crack that splits it (two points; a vertical
    line through its box by default)."""
    REGION = "coeur"
    COEUR = HEART_LABELS
    VOL = False
    FIXE = False
    AXE = None
    BATTE = "*"
    SOMBRE = {}
    FILS = ("or", "violet")
    FENTE = None
    DEUX = None
    ANG = None          # degrees each half of the split stone turns (tall beasts tip outward, flat ones lift their ends)
    CHUTE = 14          # degrees a flyer turns as it falls
    LACHE = ("tresse", "crête", "fil", "patte", "aile")   # what drops loose when the knot comes undone

    def corps(self, ph=0.0, ouvre=0.0, chaud=0):
        raise NotImplementedError

    def bouge(self, ph=0.0, ouvre=0.0, chaud=0):
        return []

    def trait(self):
        return []

    def trait2(self):
        return self.trait()

    def rangees(self):
        F = self.f
        x0, y0, x1, y1 = self.BOX
        cx, cy = (x0 + x1) // 2, (y0 + y1) // 2
        vol = self.VOL
        axe = self.AXE or ((cx, cy) if vol else (cx, y1 - 1))

        def fr(ph=0.0, ouvre=0.0, chaud=0, s=1.0, **kw):
            marks = self.corps(ph, ouvre, chaud)
            mv = list(self.bouge(ph, ouvre, chaud)) + list(kw.pop("moves", ()))
            if s != 1.0:
                mv.append((self.BATTE, scale(axe, s, 2.0 - s)))
            return F(marks=marks, moves=mv, **kw)

        bob = (0, -1, -1, 0, 1, 1)
        idle = [fr(TAU * k / 6, s=battement(k), coeur=1 if k in (1, 3) else 0, dy=bob[k] if vol else 0) for k in range(6)]
        walk = [fr(TAU * i / 6, dy=bob[i] if vol else (-1 if i % 3 == 0 else 0)) for i in range(6)]
        tele = [fr(0.0, 0.2, 1, s=1.04, coeur=1), fr(0.0, 0.5, 1, s=1.08, coeur=1, dx=-1),
                fr(0.0, 0.8, 2, s=1.1, coeur=2, dx=-1), fr(0.0, 0.8, 2, s=1.1, coeur=2, dx=tremble(3, 4) - 1)]
        attack = [fr(0.0, 1.0, 2, s=0.92, dx=1, coeur=2, add=self.trait()), fr(0.0, 1.0, 1, s=1.04, dx=1, coeur=1, add=self.trait()),
                  fr(0.0, 0.4, 0)]
        hurt = [fr(0.0, dx=-2, coeur="h", s=0.95), fr(0.0, dx=-1)]
        a, b = self.FENTE or ((cx, y0 + 1), (cx, y1 - 2))
        foot = (cx, cy) if vol else (cx, y1 - 1)
        ang = self.ANG if self.ANG is not None else (7 if (y1 - y0) >= 0.8 * (x1 - x0) else -3)
        half = lambda k: [Moitie(a, b, -ang * k, -1, about=foot, dx=-k, dy=k + (2 * k if vol else 0)),  # noqa: E731
                          Moitie(a, b, ang * k, about=foot, dx=k, dy=k + (2 * k if vol else 0))]
        rest = self.corps(0.0, 0.0, 0)
        lache = _present(rest, self.LACHE)
        sol = y1 - 1
        floor = self.H - 2 if vol else sol
        loose = lambda k: [(lache, lambda q: (q[0], np.minimum(q[1] + k, floor)))] if lache else []  # noqa: E731
        w = x1 - x0
        fils_ = [Tm(1, THREADS[self.FILS[0]], [(x0 + 1, sol), (x0 + 1 + w * 2 // 5, sol)], "fil"),
                 Tm(1, THREADS[self.FILS[1]], [(cx + 1, sol), (x1 - 2, sol - 1)], "fil")]
        death = [fr(0.0, dx=-2, coeur="h", add=[fente([a, b], STONE[4])]),
                 fr(0.0, 0.3, coeur=-1, cols=self.SOMBRE, moves=loose(1), dy=2 if vol else 0, tilt=self.CHUTE * 0.5 if vol else 0),
                 fr(0.0, 0.3, coeur=-2, cols=self.SOMBRE, moves=loose(2), cut=half(1)),
                 fr(0.0, 0.3, coeur=-2, cols=self.SOMBRE, moves=loose(3), cut=half(2), keep={"*": 0.55}),
                 self.vide(poussiere(STONE[2], [(x0 + 2, sol), (cx, sol), (x1 - 3, sol)]) + fils_)]
        deux = []
        if self.DEUX:
            deux = [clip("telegraph_" + self.DEUX, [fr(0.0, 0.4, 1, s=1.06, coeur=1, dx=-1), fr(0.0, 0.9, 2, s=1.1, coeur=2, dx=-2),
                                                   fr(0.0, 0.9, 2, s=1.1, coeur=2, dx=tremble(3, 4) - 2)],
                         durations=[0.12, 0.14, 0.14]),
                    clip(self.DEUX, [fr(0.0, 1.0, 2, s=0.92, dx=2, coeur=2, add=self.trait2()),
                                     fr(0.0, 1.0, 1, dx=1, coeur=1, add=self.trait2()), fr(0.0, 0.3, 0)],
                         durations=[0.06, 0.1, 0.12], events=[(0, "hit")])]
        rows = [clip("idle", idle, durations=[0.25, 0.1, 0.12, 0.1, 0.25, 0.3])]
        if not self.FIXE:
            rows.append(clip("move" if vol else "walk", walk, fps=10, events=[] if vol else [(0, "footstep"), (3, "footstep")]))
        return rows + [
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12], events=[(0, "fire")]),
        ] + deux + [
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3], loop=False),
        ]


__all__ = [n for n in coeur_kit.__all__] + ["BLOOD", "pierre", "chambre", "tresse", "total_len", "meche", "oeil", "goutte", "perle",
                                            "Petite", "coeur_kit"]


def _selfcheck():
    import numpy as np
    marks = (pierre(2, 4, 20, 16) + chambre((11, 10), 1) + tresse([(2, 18), (10, 20), (20, 18)], ORDER[:3])
             + [meche((4, 4), [(2, 1)], [(1, -1)], 0.5, "vert"), oeil((16, 8))] + goutte((20, 4)) + perle((5, 18)))
    for n in (0, 1, 2, "h", -1, -2):
        c = Toile(24, 24)
        dessine(c, marks, coeur=n, heart=HEART_LABELS)
        img = finish(c)
        cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
        allowed = set(STYLE) | set(STYLE_LACS) | {LINE}
        assert cols <= allowed, (n, sorted(cols - allowed))
        assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_coeur_petites: ok")


if __name__ == "__main__":
    _selfcheck()
