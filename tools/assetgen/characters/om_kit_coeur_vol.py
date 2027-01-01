"""Outremonde, le Cœur de l'Outremonde: the shared pieces of its great flyers and of its spectre (L'Artère vive, La Navette
d'or, Le Caillot, La Redite-Mère), on top of the kit of the Heart (om_kit_coeur.py, unchanged). Not a creature (its name does
not start with outremonde_).

Everything of om_kit_coeur works as there; added here: a few ramps made of the style sheet's colours (light to dark, nothing
new: `ink` refuses any other), and shaded pieces built of flat marks (as the Conduits' kit builds its own):
  * `masse(x0, y0, x1, y1, ramp, label)` a rounded mass (dark under, body, a lighter cap, one glint);
  * `plaque(pts, ramp, label)` a plate (its dark lower rim, its body, a lighter inset);
  * `tube(pts, w, ramp, label)` a thick line with a light upper edge and a dark lower one;
  * `coeur_en(c, r)` the three marks of the orchid heart (HEART_LABELS) in its chamber, centred on c;
  * `bouffee(c, r, ramp, label)` a puff (cloud, blood, dust); `vitesse(x, y, n)` the speed lines of a dive;
  * `ame(c, k, label)` a pale soul, a head and a wisp that trails behind it (k its phase);
  * `vague(ph, amp, n, x0, x1, y)` the points of a spine waving, the wave growing toward the tail.
`Volant`: the base of these four (REGION « coeur », the heart HEART_LABELS).

    python3 tools/assetgen/characters/om_kit_coeur_vol.py      the self-check: the ramps are of the style sheet
"""
import math
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from om_kit_coeur import *  # noqa: E402,F401,F403
import om_kit_coeur as _coeur  # noqa: E402

# the ramps, light to dark (five tones each), every colour one of the style sheet
SANG = ["#ff8a7a", "#b04a5c", "#74365e", "#5e1f33", "#2c1f26"]          # the blood of the Heart (coral thread to clot)
ROSE = ["#f4d0de", "#dc94b4", "#b04a5c", "#74365e", "#441e3a"]          # the pink of a living wall
PIERRE = list(STONE)                                                    # the stone of flesh
DORE = ["#fff2b0", "#f4ee78", "#ffd86a", "#e08a2c", "#8a4a1c"]          # the gold of the shuttle
PALE = ["#f6f0ff", "#f4d0de", "#b48aff", "#9a7aa8", "#6e4e80"]          # the pale threads of memory
NOIR = ["#6e4e80", "#4a3058", "#2e1c3a", "#2a1838", "#1a1024"]          # the black cloud
CHAMBRE = "#1a1024"


def _normal(a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    ln = math.hypot(dx, dy) or 1.0
    return dy / ln, -dx / ln  # the side « up » of a line drawn left to right


def masse(x0, y0, x1, y1, ramp, label, eclat=True):
    """A rounded mass: dark under (ramp[3]), body (ramp[2]), a lighter cap (ramp[1]) and (eclat) one glint (ramp[0])."""
    w, h = x1 - x0, y1 - y0
    out = [Em(ramp[3], x0, y0 + 1, x1, y1, label + " : ombre"), Em(ramp[2], x0, y0, x1, y1 - max(1, h // 6), label + " : corps"),
           Em(ramp[1], x0 + w * 0.16, y0 + h * 0.1, x1 - w * 0.3, y0 + h * 0.5, label + " : reflet")]
    if eclat and w >= 6 and h >= 6:
        out.append(Em(ramp[0], x0 + w * 0.26, y0 + h * 0.18, x0 + w * 0.26 + max(1, w // 7), y0 + h * 0.18 + max(1, h // 8), label + " : éclat"))
    return out


def plaque(pts, ramp, label, biseau=1.0, inset=0.62):
    """A plate: its dark lower rim (ramp[3]), its body (ramp[2]) and a lighter inset toward its top (ramp[1])."""
    cx = sum(p[0] for p in pts) / len(pts)
    cy = sum(p[1] for p in pts) / len(pts)
    low = [(p[0], p[1] + biseau) for p in pts]
    ins = [(round(cx + (p[0] - cx) * inset), round(cy + (p[1] - cy) * inset - biseau)) for p in pts]
    return [Pm(ramp[3], low, label + " : ombre"), Pm(ramp[2], pts, label + " : corps"), Pm(ramp[1], ins, label + " : reflet")]


def tube(pts, w, ramp, label, reflet=True):
    """A thick line `w` pixels wide along `pts`: its body (ramp[2]), a light line on its upper side and a dark one under (w >= 3)."""
    out = [Tm(w, ramp[2], pts, label + " : corps")]
    if w >= 3 and reflet:
        k = (w - 1) / 2.0
        up, down = [], []
        for i, q in enumerate(pts):
            a, b = (pts[i - 1], q) if i else (q, pts[i + 1])
            nx, ny = _normal(a, b)
            up.append((round(q[0] + nx * (k - 0.5)), round(q[1] + ny * (k - 0.5))))
            down.append((round(q[0] - nx * (k - 0.5)), round(q[1] - ny * (k - 0.5))))
        out += [Tm(1, ramp[3], down, label + " : ombre"), Tm(1, ramp[1] if w < 6 else ramp[0], up, label + " : reflet")]
    return out


def coeur_en(c, r):
    """The orchid heart in its chamber, centred on c, of radius r (the three marks HEART_LABELS)."""
    x, y = c
    return [Em(CHAMBRE, x - r - 1, y - r - 1, x + r + 1, y + r + 1, HEART_LABELS[0]), Em(HEART[0], x - r, y - r, x + r, y + r, HEART_LABELS[1]),
            Em(HEART[1], x - r + 1, y - r + 1, x - r + 1 + max(0, r // 2), y - r + 1 + max(0, r // 2), HEART_LABELS[2])]


def bouffee(c, r, ramp, label="bouffée"):
    """A puff of radius r: its body, a lighter lobe, a glint."""
    x, y = c
    return [Em(ramp[2], x - r, y - r * 0.8, x + r, y + r * 0.8, label), Em(ramp[1], x - r * 0.6, y - r * 0.7, x + r * 0.4, y + r * 0.2, label),
            Em(ramp[0], x - r * 0.4, y - r * 0.55, x - r * 0.4 + max(1, r // 3), y - r * 0.55 + max(1, r // 3), label)]


def vitesse(x, y, n=3, col="#dc94b4", ln=12, gap=6, label="vitesse"):
    """The speed lines of a dive: `n` short lines of 1 pixel, stacked, left of (x, y)."""
    return [Tm(1, col, [(x - 2 * j, y + gap * j), (x - 2 * j + ln, y + gap * j)], label) for j in range(n)]


def ame(c, k=0.0, label="âme", ramp=PALE, s=1.0):
    """A pale soul flying right: a round head with two dark eyes, a wisp waving behind it (k its phase, radians)."""
    x, y = c
    r = 3 * s
    tail = [(x - r, y), (x - r - 4 * s, y + 2 * s * math.sin(k)), (x - r - 8 * s, y - 2 * s * math.sin(k + 1.5)), (x - r - 11 * s, y + s * math.sin(k + 3))]
    return [Tm(max(1, round(2 * s)), ramp[2], tail, label + " : traîne"), Em(ramp[2], x - r - 1, y - r, x + r, y + r, label),
            Em(ramp[0], x - r, y - r, x + r - 1, y + r - 1, label + " : clair"),
            Em(NOIR[4], x, y - 1, x + max(1, round(s)) - 0, y, label + " : yeux")]


def vague(ph, amp=4.0, n=7, x0=24, x1=96, y=34, grow=0.7):
    """The points of a spine: a wave of phase `ph` (radians) that grows toward the tail (the first point)."""
    pts = []
    for i in range(n):
        t = i / (n - 1)
        pts.append((x0 + (x1 - x0) * t, y + amp * (1.0 - grow * t) * math.sin(ph + 5.0 * t)))
    return pts


class Volant(Bete):
    """A great beast of the Heart drawn with these pieces."""
    REGION = "coeur"
    COEUR = HEART_LABELS


def _selfcheck():
    for name, ramp in (("SANG", SANG), ("ROSE", ROSE), ("PIERRE", PIERRE), ("DORE", DORE), ("PALE", PALE), ("NOIR", NOIR)):
        for col in ramp:
            ink(col)  # fails on a colour outside the style sheet
        assert len(ramp) == 5, name
    c = Toile(40, 30)
    dessine(c, masse(4, 4, 20, 20, SANG, "m") + tube([(2, 25), (38, 25)], 4, ROSE, "t") + coeur_en((30, 10), 3) + ame((30, 20), 0.5),
            heart=HEART_LABELS, coeur=2)
    finish(c)
    print("om_kit_coeur_vol: ok")


__all__ = [n for n in _coeur.__all__] + ["SANG", "ROSE", "PIERRE", "DORE", "PALE", "NOIR", "CHAMBRE", "masse", "plaque", "tube", "coeur_en",
                                         "bouffee", "vitesse", "ame", "vague", "Volant"]

if __name__ == "__main__":
    _selfcheck()
