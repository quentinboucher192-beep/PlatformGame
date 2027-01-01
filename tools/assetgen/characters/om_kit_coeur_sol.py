"""Outremonde, le Cœur de l'Outremonde: the pieces shared by its five ground bosses (Le Grand Nœud, La Chambre close, Le
Ventricule, La Grande Valve, La Tresseuse), on top of the region's kit om_kit_coeur (its colours, its heart, its braid `fils`).
Not a creature (its name does not start with outremonde_). Every piece is a list of marks (om_kit_racines2), drawn back to front:

  * `masse(x0, y0, x1, y1, ramp, label)`   a rounded mass of the stone of flesh: dark under, mid, a lighter cap, a bright spot;
  * `plaque(pts, ramp, label)`             a slab: its dark lower rim, its body, a lighter inset toward its top;
  * `membre(pts, w, ramp, label)`          a limb or a pillar `w` thick: its body, a light line on its upper side, a dark one below;
  * `corde(pts, w, colours, label)`        a thick braid along a polyline: the dark between the threads (KNOT) and one line per
                                           thread, each crossing the others (the same order of colours as `fils`);
  * `chambre(c, r, label)`                 the heart set in its chamber: a rim of flesh, its socket, the orchid heart, its white
                                           point (the labels of HEART_LABELS: `coeur=` of a frame grows it, lights it, puts it out);
  * `effilochures(bases, k, ...)`          the frayed ends of the threads, lying (k 0) to bristling (k 1);
  * `couture(pts)`                         a seam where the flesh shows through the stone;
  * effects (no part of the beast): `onde_sol`, `anneau`, `perles`, `trainee`, `aspiration`, `flot`, `gouttes_sang`, `eclats`.

    python3 tools/assetgen/characters/om_kit_coeur_sol.py      the self-check: every piece draws in the colours of the sheet
"""
import math
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from om_kit_coeur import *  # noqa: E402,F401,F403
import om_kit_coeur as coeur_kit  # noqa: E402

SANG = FLESH[4]          # the dark blood of the Heart
CREUX = STONE[4]         # a dark hollow of the stone


def _normal(a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    n = math.hypot(dx, dy) or 1.0
    nx, ny = -dy / n, dx / n
    return (nx, ny) if ny < 0 or (ny == 0 and nx < 0) else (-nx, -ny)   # the one that points up (the light)


def masse(x0, y0, x1, y1, ramp=STONE, label="corps", eclat=True):
    """A rounded mass: dark under (ramp[3]), mid (ramp[2]), a lighter cap (ramp[1]) and one bright spot up and left (ramp[0])."""
    w, h = x1 - x0, y1 - y0
    out = [Em(ramp[3], x0, y0 + 1, x1, y1, label + " : ombre"), Em(ramp[2], x0, y0, x1, y1 - max(1, h // 6), label + " : corps"),
           Em(ramp[1], x0 + w * 0.16, y0 + h * 0.08, x1 - w * 0.32, y0 + h * 0.46, label + " : reflet")]
    if eclat and w >= 6 and h >= 6:
        out.append(Em(ramp[0], x0 + w * 0.25, y0 + h * 0.15, x0 + w * 0.25 + max(1, w // 8), y0 + h * 0.15 + max(1, h // 9),
                      label + " : éclat"))
    return out


def plaque(pts, ramp=STONE, label="plaque", biseau=1.0, k=0.62):
    """A slab: the polygon (ramp[2]), its dark lower rim (ramp[3]) and a lighter inset toward its top (ramp[1])."""
    cx = sum(p[0] for p in pts) / len(pts)
    cy = sum(p[1] for p in pts) / len(pts)
    low = [(p[0], p[1] + biseau) for p in pts]
    inset = [(round(cx + (p[0] - cx) * k), round(cy + (p[1] - cy) * k - biseau)) for p in pts]
    return [Pm(ramp[3], low, label + " : ombre"), Pm(ramp[2], pts, label + " : corps"), Pm(ramp[1], inset, label + " : reflet")]


def membre(pts, w, ramp=STONE, label="membre", reflet=True):
    """A limb `w` pixels thick along `pts`: its body (ramp[2]), a light line on its upper side and a dark one on its lower side."""
    out = [Tm(w, ramp[2], pts, label + " : corps")]
    if w >= 3 and reflet:
        k = (w - 1) / 2.0
        up, down = [], []
        for i, q in enumerate(pts):
            a, b = (pts[i - 1], q) if i else (q, pts[i + 1])
            nx, ny = _normal(a, b)
            up.append((round(q[0] + nx * (k - 0.5)), round(q[1] + ny * (k - 0.5))))
            down.append((round(q[0] - nx * (k - 0.5)), round(q[1] - ny * (k - 0.5))))
        out += [Tm(1, ramp[3], down, label + " : ombre"), Tm(1, ramp[1] if w < 5 else ramp[0], up, label + " : reflet")]
    return out


def _resample(pts, step=1.0):
    """The polyline `pts` every `step` pixels: [(x, y, s)], s its length from the start."""
    out = [(pts[0][0], pts[0][1], 0.0)]
    s = 0.0
    for a, b in zip(pts[:-1], pts[1:]):
        ln = math.hypot(b[0] - a[0], b[1] - a[1])
        n = max(1, int(math.ceil(ln / step)))
        for i in range(1, n + 1):
            t = i / n
            out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, s + ln * t))
        s += ln
    return out


def corde(pts, w, colours, label="tresse", period=3.0, amp=None, phase=0.0, ame=KNOT):
    """A thick braid along the polyline `pts`: a band `w` thick, its edges the dark between the threads (`ame`), filled with the
    strands of its threads: the first colour of `colours` as its body, and every `period` pixels a slanted dark groove between two
    strands, one strand in each `len(colours)` taking the next colour (the order of the braid); `phase` (0..1 of a strand's step)
    slides the strands along (a braid that turns on itself). `amp` is unused (kept for the callers of the first drafts)."""
    samp = _resample(pts, 0.5)
    total = samp[-1][2]
    flat = [(round(x), round(y)) for x, y in pts]
    out = [Tm(w, ame, flat, label + " : âme")]
    if w >= 3:
        out.append(Tm(w - 2, THREADS[colours[0]], flat, "%s : fil %s" % (label, colours[0])))
    h = max(0.5, w / 2.0 - 0.8)
    sk = period * 0.45
    j = int(math.floor(-phase)) - 1
    idx = 0
    while True:
        s0 = (j + phase) * period
        j += 1
        if s0 > total - 0.5:
            break
        if s0 < 0.5:
            continue
        while idx < len(samp) - 1 and samp[idx][2] < s0:
            idx += 1
        x, y, _ = samp[idx]
        a = samp[max(0, idx - 2)]
        b = samp[min(len(samp) - 1, idx + 2)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        ln = math.hypot(dx, dy) or 1.0
        tx, ty = dx / ln, dy / ln
        nx, ny = -ty, tx
        groove = [(round(x - nx * h - tx * sk), round(y - ny * h - ty * sk)), (round(x + nx * h + tx * sk), round(y + ny * h + ty * sk))]
        out.append(Tm(1, ame, groove, label + " : sillon"))
        rank = j % len(colours)
        if rank and w >= 5 and colours[rank] != colours[0]:
            m = (x + tx * period * 0.5, y + ty * period * 0.5)
            hh = h - 0.6
            out.append(Tm(1, THREADS[colours[rank]], [(round(m[0] - nx * hh - tx * sk), round(m[1] - ny * hh - ty * sk)),
                                                      (round(m[0] + nx * hh + tx * sk), round(m[1] + ny * hh + ty * sk))],
                          "%s : fil %s" % (label, colours[rank])))
    return out


def chambre(c, r, label="chair", rim=FLESH[2]):
    """The orchid heart of radius `r` in its chamber at `c`: a rim of flesh (r + 4), its dark socket (r + 1.5), the heart, its
    white point up and left: the labels of HEART_LABELS, so that `coeur=` grows it (the socket grows with it, inside the rim)."""
    x, y = c
    return [Em(rim, x - r - 4, y - r - 4, x + r + 4, y + r + 4, label + " : bord du coeur"),
            Em(FLESH[3], x - r - 3, y - r - 2, x + r + 3, y + r + 4, label + " : creux du coeur"),
            Em(CREUX, x - r - 1.5, y - r - 1.5, x + r + 1.5, y + r + 1.5, "logement du coeur"),
            Em(HEART[0], x - r, y - r, x + r, y + r, "coeur"),
            Em(HEART[1], x - r + 1, y - r + 1, x - r + 1 + max(1, r // 2), y - r + 1 + max(1, r // 2), "point blanc")]


def effilochures(bases, k=0.0, lie=200.0, up=270.0, ln=7.0, colours=ORDER, label="effilochure", sway=0.0, curl=25.0):
    """The frayed ends of the threads, one per base (pixels), each of a colour of `colours` in turn: a line of one pixel in two
    bends, lying (k 0, at the angle `lie`, degrees, 0 right, 90 down) to bristling (k 1, toward `up`, fanned out); `sway` swings
    them all (degrees)."""
    out = []
    n = len(bases)
    for i, (bx, by) in enumerate(bases):
        fan = (i - (n - 1) / 2.0) * (18.0 if n > 1 else 0.0)
        a = math.radians(lie + (up + fan - lie) * k + sway)
        a2 = a + math.radians(curl * (1.0 - k) * (1 if i % 2 else -1) + curl * 0.3)
        m = (bx + math.cos(a) * ln * 0.55, by + math.sin(a) * ln * 0.55)
        t = (m[0] + math.cos(a2) * ln * 0.5, m[1] + math.sin(a2) * ln * 0.5)
        name = colours[i % len(colours)]
        out.append(Tm(1, THREADS[name], [(round(bx), round(by)), (round(m[0]), round(m[1])), (round(t[0]), round(t[1]))],
                      "%s : %s" % (label, name)))
    return out


def couture(pts, col=FLESH[2], w=1, label="couture"):
    """A seam of the stone, where the flesh shows."""
    return [Tm(w, col, pts, label)]


# ------------------------------------------------------------------ effects (no part of the beast)
def onde_sol(x, y, side, k, col=FLESH[1], h=4):
    """A wave running along the ground from x (side +1 right, -1 left), `k` its progress (pixels): a hump of dust."""
    x0 = x + side * k
    return [Tm(2, col, [(round(x0), y), (round(x0 + 2 * side), y - h), (round(x0 + 5 * side), y)], "onde")]


def anneau(c, r, ry=None, col=FLESH[0], w=2, a0=0, a1=360, step=12):
    """A ring of pulse of radius `r` round `c` (an ellipse of half-height `ry`)."""
    ry = r if ry is None else ry
    pts = [(round(c[0] + r * math.cos(math.radians(a))), round(c[1] + ry * math.sin(math.radians(a)))) for a in range(a0, a1 + 1, step)]
    return [Tm(w, col, pts, "onde")]


def perles(c, r, a0, ry=None, n=8, size=2, colours=ORDER):
    """`n` beads of the threads' colours in a ring round `c`, turned by `a0` degrees."""
    ry = r * 0.6 if ry is None else ry
    out = []
    for k in range(n):
        a = math.radians(a0 + 360.0 * k / n)
        x, y = c[0] + r * math.cos(a), c[1] + ry * math.sin(a)
        col = THREADS[colours[k % len(colours)]]
        out += [Em(col, round(x) - size, round(y) - size, round(x) + size, round(y) + size, "perle"),
                Px(THREADS["blanc"] if colours[k % len(colours)] != "blanc" else THREADS["soleil"], (round(x) - size + 1, round(y) - size + 1), "perle")]
    return out


def trainee(pts, col=FLESH[0], label="traînée"):
    """A trail of speed (one line of one pixel)."""
    return [Tm(1, col, pts, label)]


def aspiration(c, i, r0=30, n=5, col=FLESH[1]):
    """Streaks drawn toward `c` (what is pulled in), `i` the frame (they run inward)."""
    out = []
    for j in range(n):
        a = math.radians(-70 + 35 * j + 7 * i)
        r = r0 - 4 * ((i + j) % 3)
        p = (c[0] + math.cos(a) * r, c[1] + math.sin(a) * r * 0.8)
        q = (c[0] + math.cos(a) * (r - 7), c[1] + math.sin(a) * (r - 7) * 0.8)
        out.append(Tm(1, col, [(round(p[0]), round(p[1])), (round(q[0]), round(q[1]))], "aspiration"))
    return out


def flot(x0, x1, y, h=3, col=SANG, hi=FLESH[2], label="flot"):
    """A sheet of dark blood on the ground from x0 to x1, `h` pixels high, a lighter gleam on it."""
    w = x1 - x0
    return [Em(col, x0, y - h, x1, y + h, label), Tm(1, hi, [(round(x0 + w * 0.25), y - h + 1), (round(x0 + w * 0.6), y - h + 1)], label)]


def gouttes_sang(pts, col=SANG, hi=FLESH[2], label="goutte"):
    """Drops of blood (3 to 5 pixels each), their top at each point."""
    out = []
    for x, y in pts:
        out += [Pm(col, [(x, y), (x + 1, y + 2), (x + 1, y + 3), (x - 1, y + 3), (x - 1, y + 2)], label), Px(hi, (x, y + 2), label)]
    return out


def eclats(col, pts, label="éclat"):
    """Chips of stone lying on the ground: 3x2 pixels each."""
    return [Pm(col, [(x - 1, y - 1), (x + 1, y - 1), (x + 2, y), (x - 1, y)], label) for x, y in pts]


__all__ = coeur_kit.__all__ + ["SANG", "CREUX", "masse", "plaque", "membre", "corde", "chambre", "effilochures", "couture",
                               "onde_sol", "anneau", "perles", "trainee", "aspiration", "flot", "gouttes_sang", "eclats", "math"]


def _selfcheck():
    import numpy as np
    marks = (masse(2, 2, 30, 24) + plaque([(2, 30), (4, 26), (28, 26), (30, 30)]) + membre([(4, 34), (28, 38)], 5)
             + corde([(2, 42), (16, 40), (30, 44)], 5, ORDER[:3]) + chambre((16, 14), 3) + effilochures([(8, 4), (12, 3)], 0.5)
             + couture([(4, 20), (10, 22)]) + onde_sol(4, 46, 1, 2) + anneau((16, 14), 10) + perles((16, 14), 12, 0)
             + trainee([(2, 2), (8, 2)]) + aspiration((16, 14), 1) + flot(2, 30, 46) + gouttes_sang([(20, 30)]) + eclats(STONE[3], [(6, 46)]))
    for n in (0, 1, 2, "h", -1, -2):
        c = Toile(34, 50)
        dessine(c, marks, coeur=n, heart=HEART_LABELS)
        img = finish(c)
        cols = {"#%02x%02x%02x" % tuple(px[:3]) for px in img.reshape(-1, 4) if px[3]}
        assert cols <= set(STYLE), (n, sorted(cols - set(STYLE)))
        assert set(np.unique(img[..., 3])) <= {0, 255}
    print("om_kit_coeur_sol: ok")


if __name__ == "__main__":
    _selfcheck()
