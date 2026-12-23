"""Outremonde, les Sables creux: La Reine des sables (128x128, box 84x72), the guardian of the region.

A sovereign of bedded rock: a gown of five bare slabs laid askew, a waist of fulgurite glass where the heart glows, a bust of
chitin, a lozenge of a mask with two slits, a crown of seven gypsum petals, two long arms that end in blades. She has no legs:
the slabs slide. Hit parts (`cv.tag`, tools/assetgen/hitparts.py, profile « rig »): robe, cœur, corps, tête, lames, pétales; what
is drawn without a tag, on the canvas of the effects (sand thrown up, dust), is never a part."""
import outremonde_common as om
from outremonde_common import *  # noqa: F401,F403

P = PAL["sables"]
# A slab: its abscissas, its top; its leaves of rock, from the top (thickness, left end, right end, kind: "t" the lit upper face,
# "h" hard, "s" soft, "p" a pale or pink bed); its material, tones darker, pits; how much it leans; its faults (x, the shift of the beds
# beyond); its cracks, broken lines.
SLABS = (
    ((18, 104), 112, ((2, 24, 100, "t"), (4, 22, 102, "h"), (1, 24, 100, "s"), (1, 21, 102, "p"), (3, 20, 104, "h"), (1, 21, 103, "s"), (3, 18, 104, "h")),
     P.sandstone, 1, 8, 0.0, ((57, 1),),
     (((57, 113), (57.6, 119), (55.5, 121), (56, 127)), ((89, 115), (88, 118), (90, 120)), ((32, 121), (34, 123.5), (33, 127)), ((71, 124), (76, 122.5), (81, 123.5)))),
    ((34, 106), 101, ((2, 43, 97, "t"), (3, 40, 102, "h"), (1, 41, 101, "s"), (3, 36, 106, "h"), (1, 37, 106, "p"), (2, 40, 103, "h")),
     P.sandstone, 0, 0, 0.03, ((62, 1),),
     (((62, 103), (62, 107), (60, 110), (61, 113)), ((48, 103), (50, 104.5), (49.5, 107)), ((97, 105), (95.5, 108)))),
    ((30, 90), 91, ((2, 38, 84, "t"), (4.5, 31, 90, "h"), (1, 32, 89, "s"), (4, 34, 87, "h")),
     P.salt, 0, 0, -0.045, ((71, -1),),
     (((71, 93), (71, 98), (69, 102)), ((43, 94), (46, 97.5)))),
    ((45, 92), 84, ((2, 51, 84, "t"), (4, 45, 92, "h"), (1, 46, 90, "s"), (2.5, 48, 88, "h")),
     P.sandstone, 0, 3, 0.05, ((75, 1),),
     (((75, 86), (75.5, 90), (77, 93)), ((55, 86.5), (53.5, 89.5)))),
    ((47, 79), 78, ((2, 53, 75, "t"), (3, 47, 79, "h"), (1, 48, 77, "s"), (2.5, 50, 76, "h")),
     P.sandstone, 1, 0, -0.03, (), (((69, 80), (68, 83)),)))
THORNS = ((35, 113, -2.95, 10, 3.6, 1), (37, 112, -2.45, 12, 4.4, 0), (101, 112, -0.45, 10, 4.2, 0))  # blades of gypsum caught between the two lowest slabs
WAIST = (64.0, 60.0)                       # the bust turns on it
# An arm: its elbow, its wrist, where its blade points. The bust carries them (`hold`=0: planted, they stay).
REST_B, REST_F = (33, 58, 28, 71, PI / 2), (96, 57, 101, 68, PI / 2)
PLANT_B, PLANT_F = (27, 78, 24.5, 107, PI / 2), (100, 78, 103.5, 107, PI / 2)
CROSS_B, CROSS_F = (33, 68, 53, 80, -0.62), (96, 68, 77, 80, PI + 0.62)
SHUT = (1.0,) * 7


class QPose(Pose):
    DEFAULTS = dict(
        dx=0, dy=0,                                   # the whole queen (whole pixels)
        slide=(0,) * 5, lift=(0,) * 5,                # each slab: slid, raised above the ground (a gap opens under it)
        bx=0, by=0, bow=0.0,                          # the bust: moved, bowed
        nod=0.0, hx=0, hy=0, fan=0.0, eye=1.0, look=0.0,       # the mask (the crown follows it, turned by `fan` more)
        up=0.0, lay=0.0, wide=0.0, tall=1.0, sizes=SHUT, off=0.0, pale=0, veil=False,  # the crown: erect, thrown back; petals: opened, their lengths, leaving, whitened; its sides before the raised arms
        ab=REST_B, af=REST_F, hold=1, over=False, layer="top", lump=False, shine=False,  # the arms; the back one before the bust; where the front one passes
        glow=0.0, big=0.0, crack=False, dull=False, sunk=False,   # the heart, the glass of the waist
        run=0.0, climb=False, fossil=False, light=False, chip=0,  # the sand that runs; the spiral lit; light under the gown
        fx=())                                        # the effects, functions of the canvas


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def shade(cv, mask, dx, dy, k=0.2):
    """What `mask`, just drawn, throws on the pieces under it: a shadow `dx`, `dy` pixels away."""
    sel = om._moved(mask, dx, dy, cv) & (cv.pid != cv.cur) & (cv.mat >= 0)
    cv.inten[sel] = np.maximum(cv.inten[sel] - k, 0.05)


def blade(cv, c, a, k=0):
    """One of her two blades of gypsum, 20 pixels long, cut out in dark on what it covers; `k` tones darker. Returns its tip."""
    at = frame(c, a)
    cv.part(line=False)
    cv.tpoly([at(-1, -4), at(12, -4.6), at(21.5, 0), at(12, 4.6), at(-1, 4)], P.hole, flat=T[3], decal=True)
    tip = shard(cv, c, a, 20, 7, P.salt, root=0.85, belly=0.6, shade=k)
    side = 1 if math.cos(a + PI / 2) + math.sin(a + PI / 2) > 0 else -1  # the facet in the shade
    for u in (5, 9, 13):
        cv.tcapsule(at(u, 0.6 * side), at(u - 1.2, 2.6 * side), 0.5, 0.5, P.salt, flat=T[min(4, 3 + k)], decal=True)
    return tip


def slab(cv, k, dx=0.0, dy=0.0, a=0.0, x0=-999, x1=999):
    """The slab `k` of the gown: beds of uneven thickness that end in steps, faulted, a lit face above a darker front. Moved by `dx`,
    `dy`, turned by `a` more, or only the piece of it between two abscissas. Returns its mask and what maps a point of it on the canvas."""
    (l, r), top, leaves, m, bias, pits, lean, faults, cracks = SLABS[k]
    ends = np.concatenate([[0.0], np.cumsum([e[0] for e in leaves])])
    mx, my = (max(l, x0) + min(r, x1)) / 2, top + ends[-1] / 2
    a += lean
    c = cv.T((mx + dx, my + dy))
    u, v = om._own(cv, c, a)
    u, v = u + mx, v + my - top
    for x, by in faults:
        v = v - by * (u > x)
    v = np.where((u > l + 4) & (u < r - 4), np.minimum(v, ends[-1] - 0.01 + (v > ends[-1] + 0.5) * 9), v)
    n = np.clip(np.searchsorted(ends, v, side="right") - 1, 0, len(leaves) - 1)
    lo, hi = (np.array([e[j] for e in leaves])[n] for j in (1, 2))
    kind = np.array([e[3] for e in leaves])[n]
    deep = v - ends[n]
    jag = 3.0 * np.random.default_rng(k + 11).random((len(leaves), 2))[n] - 1.5
    mask = (v >= -1.0) & (v < ends[-1]) & (u >= np.maximum(lo + 0.3 * deep, x0 + 1.6 * jag[..., 0])) & (u <= np.minimum(hi - 0.35 * deep, x1 + 1.6 * jag[..., 1])) & (cv.py < cv.T((0, 127))[1])
    f = (u - l) / (r - l)
    left, right = u - (l + 0.24 * (r - l) + 0.9 * v + jag[..., 0]), u - (l + 0.74 * (r - l) - 0.9 * v + jag[..., 1])  # three great planes, cut aslant through the beds
    tone = np.where(left < 0, 1, np.where(right < 0, 2, 3))
    tone = np.where((deep < 1) & (right < 0), tone - 1, tone) + bias  # the lit edge of a bed
    tone = np.where(kind == "s", np.where(tone < 3, 3, 4), np.minimum(tone, 3))
    tone = np.where(kind == "t", np.where((deep < 1) & (f < 0.8), 0, 1), tone)
    cv.part()
    om._lay(cv, mask, np.clip(tone, 0, 4), m)
    om._lay(cv, mask & (kind == "p") & (f < 0.86), np.where(right < 0, 1, 2), P.clay, decal=True)
    ca, sa = math.cos(a), math.sin(a)

    def on(x, y):
        return mx + dx + (x - mx) * ca - (y - my) * sa, my + dy + (x - mx) * sa + (y - my) * ca
    for line in cracks:
        for q0, q1 in zip(line[:-1], line[1:]):
            cv.tcapsule(on(*q0), on(*q1), 0.5, 0.5, m, flat=T[4 if m is P.sandstone else 3], decal=True, clip=mask)
    for x, y in np.random.default_rng(k + 50).random((pits, 2)):
        cv.tdisc(on(l + 6 + (r - l - 12) * x, top + 3 + (ends[-1] - 4) * y), 0.5, m, flat=T[4], decal=True, clip=mask)
    return mask, on


# ------------------------------------------------------------------ effects: each returns a function of the canvas
def tongues(cv, x, w, h, m, t=0.1, seed=1, lean=0.0, n=5):
    """Sand that bursts out of one point of the ground: pointed tongues, uneven, that open like a fan `w` wide and `h` high."""
    rnd = np.random.default_rng(seed).random((n, 3))
    grow = 0.8 + 0.9 * t
    cv.part(line=False)
    for k in sorted(range(n), key=lambda k: -abs(2 * k - n + 1)):
        f = 2 * k / (n - 1) - 1
        hh = h * grow * (1 - 0.45 * abs(f)) * (0.55 + 0.45 * (1 - rnd[k, 0] if k % 2 else 1))
        tip = min(max(x + f * w * 0.5 + lean, 3), 125), 127.5 - hh
        mid = x + 0.30 * (tip[0] - x), 127.5 - 0.62 * hh
        pts = [lerp2(lerp2((x + 1.6 * f, 128), mid, i / 6), lerp2(mid, tip, i / 6), i / 6) for i in range(7)]
        cv.tchain(pts, [max(0.35, (0.4 + 0.075 * w) * (1 - i / 6) ** 0.7) for i in range(7)], m, flat=T[(0, 1, 2)[(k + (abs(f) > 0.9)) % 3]])
        cv.tdisc((min(max(tip[0] + 1.5 * f + 0.5, 2), 126), tip[1] - 2 - 3 * rnd[k, 1]), 0.56, m, flat=T[0])


def cloud(cv, x, r, m, age=0.0, seed=1, y=127.5):
    """A roll of dust that sits on the ground (`y`): four billows over one another, lit from the top left; as it ages they part and wear away."""
    rnd = np.random.default_rng(seed).random((4, 2))
    cv.part(line=False)
    balls = []
    for (u, v, q), (a, b) in zip(((-0.85, 0.0, 0.55), (0.9, 0.0, 0.50), (0.42, 0.55, 0.56), (-0.12, 0.35, 0.80)), rnd):
        rr = r * q * (1 - age * (0.62 + 0.5 * a))
        if rr > 0.4:
            balls.append((min(max(x + u * r * (1 + 1.1 * age), rr + 2), 126 - rr), y - max(rr, 0.6) - (v + 0.5 * age * b) * r * (1 + 0.4 * age), max(rr, 0.6)))
    for tone, off, size in ((2, 0.0, 1.0), (0 if age < 0.6 else 1, 0.26, 0.66)):
        for bx, by, rr in balls:
            if tone == 2 or rr > 0.9:
                cv.tdisc((bx - off * rr, by - off * rr), rr * size, m, flat=T[tone])
    for a, b in rnd[:3]:  # the grains that tie it to the ground
        cv.tdisc((min(max(x + (a - 0.5) * 3.6 * r, 2), 126), y - 0.5 - 1.2 * r * b * b), 0.56, m, flat=T[1])


def burst(t, m=P.dust, w=20, h=16, xs=(18, 108), n=5, seed=1):
    """Sand thrown up on both sides of the gown: a sheaf of tongues, then rolls of dust that run outwards under the drops that fall back."""
    def f(cv):
        for k, x in enumerate(xs):
            s = 1 if x > 64 else -1
            if t < 0.3:
                tongues(cv, x, w, h, m, t, seed + 3 * k, 3 * s, n)
                continue
            cv.part(line=False)
            for a, b in np.random.default_rng(seed + 7 * k).random((n + 2, 2)):  # drops, longer the higher they are
                q = min(max(x + s * (a - 0.35) * w * (0.8 + 0.5 * t), 4), 124), 127 - h * (0.3 + 0.75 * b) * (1.2 - t)
                cv.tcapsule(q, (q[0] - 0.6 * s * (a - 0.35), q[1] + 2.6 * b), 0.5, 0.8 * (1.3 - t), m, flat=T[int(3 * a)])
            cloud(cv, x + s * w * (0.30 + 0.25 * t), 0.27 * w, m, 0.75 * t, k + 3)
            cloud(cv, x - s * w * 0.18, 0.20 * w, m, 0.9 * t, k + 5)
    return f


def ring(w, age, h=3.0):
    """The dust that runs away on the ground, a roll at each end."""
    def f(cv):
        if h:
            pool(cv, (64, 128), w, h, P.dust, ripples=0, taper=0.5)
        for s in (-1, 1):
            for d, r in ((0.0, 5.0), (10.0, 3.6)):
                cloud(cv, 64 + s * (w / 2 - 6 - d), r, P.dust, 0.85 * age, int(d) + 3 + (s > 0))
    return f


def collar(w, h, m=P.sandstone):
    """The sand that closes round what sinks."""
    def f(cv):
        cv.tag = "robe"
        dune(cv, (64, 128), w, h, m, lean=0.05, seed=2)
        cv.tag = None
    return f


def mounds(h, w=13):
    """The sand pushed up round the two planted blades."""
    return lambda cv: [dune(cv, (x, 128), w, h, P.dust, lean=0.1, seed=3) for x in (24.5, 103.5)]


def squirt(t):
    """Sand that spurts out from between the slabs, both ways, and falls in arcs."""
    def f(cv):
        for k, (x0, x1, y) in enumerate(((31, 104, 113), (32, 95, 102), (42, 93, 93), (47, 84, 85))):
            for x, s in ((x0, -1), (x1, 1)):
                rnd = np.random.default_rng(k + 9 * (s > 0)).random((3, 2))
                cv.part(line=False)
                for j, (a, b) in enumerate(rnd):  # three jets, thick at their head
                    way = lambda q: (x + s * (3 + 5 * j + 4 * a) * q * 1.3, y - (7 + 4 * b - 3 * j) * q + 11 * q * q)  # noqa: E731,B023
                    if t > 0.9:  # nothing left but grains
                        for q in (0.80, 1.0, 1.15):
                            cv.tdisc((min(max(way(q)[0], 5), 121), way(q)[1]), 0.56, P.dust, flat=T[j])
                        continue
                    pts = [way(max(0.0, t - 0.45) + (t - max(0.0, t - 0.45)) * i / 4) for i in range(5)]
                    cv.tchain(pts, [0.5 + (0.9 - 0.7 * t) * i / 4 for i in range(5)], P.dust, flat=T[j])
                if t < 0.9:
                    cloud(cv, x + s * (2 + 7 * t), 3.6, P.dust, 0.8 * t, k + 2, y + 1 + 2 * t)
    return f


def petals(pts):
    """Fallen petals: (x, y, angle, length)."""
    def f(cv):
        cv.tag = "pétales"
        for k, (x, y, a, ln) in enumerate(pts):
            shard(cv, (x, y), a, ln, max(3.0, 0.33 * ln), P.salt, root=0.3, belly=0.5, shade=k % 2)
        cv.tag = None
    return f


def grains(pts, tone=0):
    def f(cv):
        cv.part(line=False)
        for x, y in pts:
            cv.tdisc((x + 0.5, y + 0.5), 0.56, P.dust, flat=T[tone])
    return f


def chips(pts, m=P.flare):
    """Splinters of gypsum: (x, y, angle, length)."""
    return lambda cv: [shard(cv, (x, y), a, ln, 1.8, m) for x, y, a, ln in pts]


class ReineSables:
    ID = "reine_sables"
    REGION = "sables"
    W, H = 128, 128
    BOX = (22, 56, 106, 128)

    # ------------------------------------------------------------------ the pieces
    def crown(self, cv, at, p, only=(1, 3, 5, 0, 2, 4, 6)):  # every other one behind
        cv.tag = "pétales"
        c, sizes = at(65 + p.hx, 36 + p.hy), p.sizes
        lo, hi = -3.00 - 0.13 * p.up - p.wide, -0.46 + 0.40 * p.up + p.wide
        lo, hi = lo + (-3.75 - lo) * p.lay, hi + (-2.35 - hi) * p.lay
        for k in only:
            f = k / 6
            a = lo + (hi - lo) * f + p.bow + p.fan
            ln = 31.0 * p.tall * sizes[k] * (0.90 + 0.10 * math.sin(PI * f)) * (0.87 + 0.13 * p.up)
            if ln < 2:
                continue
            gone = k in (1, 2, 4, 5)
            m = (P.salt, P.solid(P.brine), P.solid(P.flare))[p.pale * gone]
            shard(cv, polar(c, a, 3.0 + p.off * gone), a, ln, max(3.0, (8.6 + 1.6 * p.up) * min(1.0, 0.3 + 0.7 * sizes[k])), m, root=0.3, belly=0.5,
                  shade=(0 if k % 2 == 0 or p.pale * gone or p.up > 0.9 else 1) + (p.veil and 1 < k < 5))

    def arm(self, cv, near, p, sh, pose):
        cv.tag = "lames"
        ex, ey, wx, wy, a = pose
        if p.hold:
            ex, ey, wx, wy = ex + p.bx, ey + p.by, wx + p.bx, wy + p.by
        m = P.chitin if near else P.far(P.chitin)
        b = blade(cv, (wx, wy), a, 0 if near else 1)
        cv.part()
        cv.tcapsule(sh, (ex, ey), 3.2, 1.7, m, bias=0.05)
        cv.part()
        cv.tcapsule((ex, ey), polar((wx, wy), a, 1.0), 2.2, 1.5, m, bias=0.05)
        g = frame((wx, wy), a)
        cv.part()  # the cuff that holds the blade
        cv.tpoly([g(-2, -2.4), g(1.5, -3.6), g(3, 0), g(1.5, 3.6), g(-2, 2.4)], P.sandstone, flat=T[2 if near else 3])
        cv.tcapsule(g(-1.5, -1.6), g(1.5, -2.4), 0.6, 0.6, P.sandstone, flat=T[0 if near else 1], decal=True)
        ln, b2 = math.hypot(wx - ex, wy - ey), math.atan2(wy - ey, wx - ex)
        g = frame((ex, ey), b2)
        o = 1 if (math.cos(b2 + PI / 2) * (ex - sh[0]) + math.sin(b2 + PI / 2) * (ey - sh[1])) > 0 else -1  # the outer side
        cv.part()  # a plate of sandstone on the forearm, its spur past the elbow
        plate = cv.tpoly([g(-4.5, 2.2 * o), g(-1, -1.6 * o), g(0.62 * ln, -0.8 * o), g(0.80 * ln, 1.4 * o), g(0.45 * ln, 3.4 * o), g(1, 3.8 * o)], P.sandstone, flat=T[2 if near else 3])
        cv.tcapsule(g(-3.5, 2.2 * o), g(0.72 * ln, 1.8 * o), 0.6, 0.6, P.sandstone, flat=T[0 if near else 1], decal=True, clip=plate)
        cv.tcapsule(g(0.40 * ln, -1.5 * o), g(0.40 * ln - 1, 4 * o), 0.5, 0.5, P.sandstone, flat=T[4], decal=True, clip=plate)
        if p.shine:  # a light runs down to the blades
            for q0, q1 in ((sh, (ex, ey)), ((ex, ey), (wx, wy))):
                cv.tcapsule(lerp2(q0, q1, 0.12), lerp2(q0, q1, 0.88), 0.6, 0.6, P.fulgur, flat=T[1], decal=True)
        if p.lump and near:  # a clod, or a jar: the same dark mass
            q = polar(b, a, -1.0)
            cv.part()
            for t, d in ((4, 0.0), (3, -0.9), (2, -2.6)):
                for u, v, r in ((-1.7, 1.2, 4.3), (1.9, 0.4, 4.1), (0.2, -1.8, 4.2)):
                    cv.tdisc((q[0] + u + d, q[1] + v + d), r - 0.65 * (4 - t) * (1.2 if t == 2 else 0.6), P.clay, flat=T[t], decal=t < 4)

    def gown(self, cv, p, only=range(5)):
        """The slabs `only`, the lowest first."""
        for k in only:
            x, y = p.slide[k], -p.lift[k]
            (l, r), top, leaves = SLABS[k][:3]
            below = p.lift[k - 1] if k else 0
            cv.tag = "robe"
            if p.lift[k] > below:  # daylight under it: none
                y1 = top + sum(e[0] for e in leaves)
                cv.part(line=False)
                cv.tpoly([(l + 6 + x, y1 + y - 2), (r - 7 + x, y1 + y - 2), (r - 7 + x, y1 - below), (l + 6 + x, y1 - below)], P.hole, flat=T[3])
            if k == 1:
                for tx, ty, a, ln, w, sh in THORNS:
                    a += 0.12 * p.up * (1 if tx < 64 else -1)
                    shard(cv, (tx + p.slide[0], ty - 0.5 * p.lift[1]), a, ln * (1 + 0.12 * p.up), w, P.salt, root=0.6, belly=0.4, shade=sh)
            mask, on = slab(cv, k, x, y, x0=25 if p.chip and not k else -999)
            if k:
                shade(cv, mask, 1, 2, 0.26)
            cv.part(line=False)
            if k == 0:
                ammonite(cv, (48 + x, 120 + y), 4.8, P.salt, tone=0 if p.fossil else 1, clip=mask)
            if k == 1:  # a fish in the stone
                for q0, q1 in (((69, 108), (86, 108)), ((73, 106), (73, 110)), ((76, 105), (76, 111)), ((79, 105), (79, 111)), ((82, 106), (82, 110)), ((87, 106), (87, 110)), ((67, 107), (68, 109))):
                    cv.tline(on(q0[0] + 0.5, q0[1] + 0.5), on(q1[0] + 0.5, q1[1] + 0.5), P.salt, T[0], decal=True)

    def sands(self, cv, p):
        """The sand that runs between the slabs."""
        cv.tag = "robe"
        run = 1 - p.run if p.climb else p.run
        x, y = 84 + p.slide[1], 113 - p.lift[1]  # the broad one falls from the edge of a slab, before its shade
        cv.part(line=False)
        cv.tcapsule((x, y), (x, y + 2.5), 1.0, 1.0, P.dust, flat=T[0])
        for n in range(3):
            q = y + 4 + 8.5 * ((run + n / 3) % 1.0)
            cv.tcapsule((x, q), (x, q + 0.8), 0.9, 1.0, P.dust, flat=T[0])
        for n, (k, x, y, ln) in enumerate(((1, 40, 104, 9), (2, 80, 94, 7))):
            trickle(cv, (x + p.slide[k] + 0.5, y - p.lift[k] + 0.5), ln, (run + 0.3 * n) % 1.0, P.dust, n=2, seed=n + 1, thread=0.45)

    def waist(self, cv, p, at, low):
        """Glass that a bolt left in the sand: a broken cup round the heart, a crooked stem, three roots that bite into the slab."""
        cv.tag = "cœur"
        m = P.far(P.glass) if p.dull else P.glass
        base = 3 if p.glow < 0.7 else 2 if p.glow < 0.9 else 1
        x, y, foot = 0.5 * p.bx, 0.6 * p.by, p.slide[4]
        co, si = math.cos(0.5 * p.bow), math.sin(0.5 * p.bow)
        mid = lambda a, b: (WAIST[0] + p.bx + (a - 64) * co - (b - 60) * si, WAIST[1] + p.by + (a - 64) * si + (b - 60) * co)  # noqa: E731
        root = lambda a, b: (a + foot, b + low)  # noqa: E731
        for line, r in ((((61, 76), (56, 80), (53.5, 82), (51, 87)), 1.7), (((70, 76), (74, 79.5), (75, 82), (79, 84)), 1.6), (((66, 78), (64, 83), (66.5, 86), (65.5, 91)), 1.9)):
            cv.part()
            cv.tchain([root(*q) for q in line], [r, 0.8 * r, 0.6 * r, 0.4], m, flat=T[base])
            cv.tchain([root(a - 0.4, b - 0.3) for a, b in line[:3]], [0.5, 0.5, 0.5], m, flat=T[max(0, base - 2)], decal=True)
        cv.part()
        glass = cv.tpoly([at(49.5, 57), at(79, 57), mid(76.5, 62.5), mid(78, 66), mid(73, 66.5), (70.8 + x, 70 + y), (71.8 + x, 74 + 0.5 * (y + low)), root(73.5, 80), root(69.5, 79), root(68, 82), root(64, 79.5), root(60.5, 81.5), root(57, 80),
                          (59.6 + x, 75 + 0.5 * (y + low)), (58.8 + x, 71 + y), mid(55.5, 68), mid(54.5, 64.5), mid(50, 63.5)], m, flat=T[base])
        cut = lambda t, *pts: cv.tpoly(pts, m, flat=T[min(4, t)], decal=True, clip=glass)  # noqa: E731
        cut(base - 1, at(49, 56), at(58, 56), mid(60, 66), (64 + x, 72 + y), (59 + x, 73 + y), mid(54, 67), mid(48, 63))     # facets, all aslant
        cut(base + 1, at(72, 56), at(80, 56), mid(78, 67), (69 + x, 71 + y), (66 + x, 75 + y))
        cut(base + 1, (59 + x, 73 + y), (65 + x, 76 + y), root(61, 82), root(56, 82))
        cut(base - 1, (70 + x, 71 + y), (72.5 + x, 74 + y), root(74, 81), root(69, 80), root(68, 77))
        for q0, q1 in ((mid(50.8, 63), at(50.5, 57.5)), (mid(55.8, 65), mid(56.6, 68)), ((59.8 + x, 71.3 + y), (60.6 + x, 74.8 + 0.5 * (y + low)))):  # its lit edge
            cv.tcapsule(q0, q1, 0.6, 0.6, m, flat=T[0], decal=True, clip=glass)

    def bolt(self, cv, p, c, low):
        """The light that runs down from the heart along a crooked crack of the glass."""
        cv.tag = "cœur"
        x, y, foot = 0.5 * p.bx, 0.6 * p.by, p.slide[4]
        pts = [(c[0], c[1] + 5.5), (66.5 + x, 71 + y), (63.5 + x, 73.5 + y), (67.5 + x, 76.5 + 0.5 * (y + low)), (65 + foot, 80 + low), (65.5 + foot, 86 + low)]
        cv.part(line=False)
        ends = np.concatenate([[0.0], np.cumsum([math.dist(a, b) for a, b in zip(pts[:-1], pts[1:])])])
        for a, b in zip(pts[:-1], pts[1:]):
            cv.tcapsule(a, b, 0.5, 0.5, P.fulgur, flat=T[2 if p.glow >= 0.5 else 3], decal=True)
        for k in (0, 0.5):  # two sparks go down it
            d = (p.run + k) % 1.0 * ends[-1]
            i = min(len(pts) - 2, int(np.searchsorted(ends, d, side="right")) - 1)
            q = lerp2(pts[i], pts[i + 1], (d - ends[i]) / (ends[i + 1] - ends[i]))
            cv.tcapsule(lerp2(q, pts[i], 0.35), q, 0.7, 0.7, P.fulgur, flat=T[1], decal=True)

    def bust(self, cv, at, p):
        cv.tag = "corps"
        a = p.bow
        cv.part()
        cv.tcapsule(at(68, 48), at(68 + p.hx, 38 + p.hy), 7.0, 6.0, P.chitin, flat=T[3])  # the neck
        shell = strata(cv, [at(*q) for q in ((52, 60.5), (77, 60.5), (87, 53), (84, 45), (78, 42), (50, 42), (44, 45), (41, 53))], P.chitin, band=3.0, seed=3, ang=a, step=0.3)
        shade(cv, shell, 1, 2)
        plate = strata(cv, [at(*q) for q in ((57, 57), (77, 57), (82, 51), (77, 45), (56, 45), (53, 50))], P.sandstone, band=2.5, seed=6, ang=a, step=0.3)
        shade(cv, plate, 1, 1, 0.12)

    def pauldron(self, cv, at, x, y, near):
        cv.tag = "corps"
        m = P.chitin if near else P.far(P.chitin)
        for (u, v, rx, ry) in ((0, 1.5, 5.6, 4.6), (0, -1.5, 5.0, 3.6)):
            cv.part()
            cv.ellipse(cv.T(at(x + u, y + v)), rx, ry, m, bias=0.1)

    def mask(self, cv, c, a, p):
        """The lozenge: two facets on a ridge, a brow, two slits, no mouth. `c` the middle of its face."""
        cv.tag = "tête"
        co, si = math.cos(a), math.sin(a)

        def at(x, y):
            x, y = x - 69, y - 31
            return c[0] + x * co - y * si, c[1] + x * si + y * co
        q = lambda *pts: [at(*z) for z in pts]  # noqa: E731
        m = P.sandstone
        cv.part()
        face = cv.tpoly(q((55.5, 30), (62, 19), (74, 16.5), (84, 28), (78, 40), (71.5, 47), (62, 40)), m, flat=T[1])
        shade(cv, face, 1, 2, 0.15)
        cut = lambda t, *pts: cv.tpoly(q(*pts), m, flat=T[t], decal=True, clip=face)  # noqa: E731
        cut(2, (75, 15), (86, 15), (86, 48), (71.5, 48))                        # the facet in the shade
        cut(2, (54, 37), (62, 37), (71.5, 43), (71.5, 50), (54, 50))            # the cheek turns under
        cut(3, (72, 43), (79, 36), (86, 27), (86, 50), (71, 50))
        cut(1, (72, 15), (86, 15), (86, 28.5), (73, 25))                        # the brow, its lit edge
        cut(0, (54, 31), (61, 17), (74.5, 15), (73, 18.5), (63.5, 20.5), (57, 31))
        cv.tcapsule(at(59, 38), at(62.5, 38), 0.5, 0.5, m, flat=T[3], decal=True, clip=face)                 # a bed
        cv.tcapsule(at(74.8, 25), at(72.0, 46), 0.6, 0.5, m, flat=T[3], decal=True, clip=face)               # the ridge
        cv.tcapsule(at(73.6, 26), at(71.4, 40), 0.5, 0.5, m, flat=T[0], decal=True, clip=face)
        for x, w, s in ((67.0, 1.7, -1), (78.6, 1.25, 1)):  # the slits lean in towards the ridge, the front one narrower, a dark brow over each
            cv.part(line=False)
            d = 1.5 * s
            cut = cv.tpoly(q((x + d - w, 24.5 + s), (x + d + w, 24.5 - s), (x + d + w, 26), (x - d + w, 34.5), (x - d, 35.5), (x - d - w, 34.5), (x + d - w, 26)), P.hole, flat=T[4], decal=True, clip=face)
            cv.tcapsule(at(x + 3.4 * s, 22.4), at(x + (1.6 - 1.7 * w) * s, 24.2 + 0.3 * w), 0.7, 0.6, m, flat=T[4], decal=True, clip=face)
            if p.eye:
                h, y = (1.5, 0.5)[p.eye < 1], 30.2 + p.look
                cv.tcapsule(at(x + 0.13 * s * h, y - h + 0.5), at(x - 0.13 * s * h, y + h - 0.5), 0.6, 0.6, P.eye, flat=T[0], decal=True, clip=cut)

    # ------------------------------------------------------------------ one frame
    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, p.dy))
        co, si = math.cos(p.bow), math.sin(p.bow)

        def at(x, y):  # a point of the bust, moved and bowed with it
            x, y = x - WAIST[0], y - WAIST[1]
            return WAIST[0] + p.bx + x * co - y * si, WAIST[1] + p.by + x * si + y * co
        top = -p.lift[4]
        head = at(69 + p.hx, 31 + p.hy)
        back = lambda: self.arm(cv, False, p, at(46, 50), p.ab)  # noqa: E731
        front = lambda: self.arm(cv, True, p, at(83, 49), p.af)  # noqa: E731
        if p.veil:  # the crossed blades between the middle of the crown and its wings
            self.crown(cv, at, p, (3, 2, 4))
            back()
            front()
            self.crown(cv, at, p, (1, 5, 0, 6))
        else:
            self.crown(cv, at, p)
        if p.sunk:  # fallen into the empty gown
            back()
            front()
            self.pauldron(cv, at, 46, 48, False)
            self.bust(cv, at, p)
            self.pauldron(cv, at, 83, 47, True)
            self.mask(cv, head, p.nod, p)
            self.gown(cv, p)
            return self.effects(finish(cv, 2), p)
        if not p.over:
            back()
        if p.layer == "mid":
            front()
        self.gown(cv, p, range(2))
        if p.layer == "in":
            front()
        self.gown(cv, p, range(2, 5))
        self.waist(cv, p, at, top)
        self.pauldron(cv, at, 46, 48, False)
        self.bust(cv, at, p)
        cv.tag = "cœur"
        c = (64 + p.bx // 2 + round(3 * p.bow), 62.5 + p.by)
        fulgurite(cv, c, (7 + p.big, 5.5 + p.big), P.fulgur, pulse=p.glow, crack=p.crack)
        if p.glow > -1:
            self.bolt(cv, p, c, top)
        self.sands(cv, p)
        self.mask(cv, head, p.bow + p.nod, p)
        if p.over and not p.veil:
            back()
        if p.layer == "top" and not p.veil:
            front()
        self.pauldron(cv, at, 83, 47, True)
        if p.light:
            cv.tag = "robe"
            cv.part(line=False)
            cv.tcapsule((25, 126.5), (101, 126.5), 0.5, 0.5, P.fulgur, flat=T[1])
        return self.effects(finish(cv, 2), p)

    def effects(self, img, p):
        if p.fx:
            st = TCanvas(self.W, self.H)
            for f in p.fx:
                f(st)
            img = over(img, finish(st))
        return img

    # ------------------------------------------------------------------ the clips
    def clips(self):
        F = lambda **kw: self.draw(QPose(**kw))  # noqa: E731

        def seq(*frames, **base):  # the frames of a clip: each what it changes in `base`
            return [F(**{**base, "run": i / 6, **f}) for i, f in enumerate(frames)]
        def down(n):  # the gown pressed by `n` pixels
            return dict(lift=(0, -(n // 3), -(2 * n // 3), -n, -n), by=n)

        def raised(*lift):
            return dict(lift=lift, by=-((lift[4] + 1) // 2))
        open_b, open_f = (30, 50, 24, 62, 2.0), (99, 50, 105, 62, 1.14)      # the arms spread, low
        lift_b, lift_f = (29, 44, 21, 55, 1.95), (99, 44, 107, 55, 1.19)     # elbows high, blades hanging: she lifts her gown
        wave = lambda i, k, n=8: math.sin(TAU * (i - k) / n)  # noqa: E731
        idle = [F(run=i / 8, by=(0, 1, 1, 1, 0, -1, -1, 0)[i], glow=(0, .4, .4, 0, 0, 0, 0, 0)[i], wide=(0, .03, .07, .05, .02, 0, 0, 0)[i], nod=(0, 0, .015, .03, .015, 0, .035, .015)[i],
                  look=(i in (3, 4)), fossil=i == 4, sizes=[1 + 0.08 * wave(i, k) for k in range(7)],  # the crown breathes, petal after petal; the blades a beat behind the bust
                  ab=mix(REST_B, (32, 58, 26, 73, PI / 2 + 0.10), breath(i - 1, 8)), af=mix(REST_F, (97, 57, 103, 70, PI / 2 - 0.10), breath(i - 1, 8)))
                for i in range(8)]
        steps = ((2, -1, 0, 1, 1), (1, 2, -1, 0, 0), (0, 1, 2, -1, -1), (-1, 0, 1, 2, 2))  # each slab thrusts forward, then the one over it
        rear_b, fore_b, rear_f, fore_f = (31, 57, 24, 69, 1.95), (36, 60, 36, 74, 1.30), (94, 59, 94, 73, 1.85), (99, 55, 108, 65, 1.05)
        walk = [F(run=i / 8, slide=steps[i % 4], bx=(1, 0, -1, 1)[i % 4], bow=(0.08, 0.06, 0.05, 0.06)[i % 4], by=(1, 0, 0, 0)[i % 4],
                  ab=mix(rear_b, fore_b, breath(i, 8)), af=mix(rear_f, fore_f, breath(i - 1, 8)), wide=0.03 * (i % 2), glow=0.4 * (i % 4 == 3), sizes=[1 + 0.05 * wave(i, k) for k in range(7)],
                  fx=[lambda cv, h=(4, 3, 2, 3)[i % 4]: dune(cv, (107, 128), 15, h + 0.6, P.dust, lean=-0.2, seed=3),
                      grains([(17 - (3 * k + 2 * i) % 13, 127 - (0, 2, 1, 4, 0)[k]) for k in range(5)], 1)]) for i in range(8)]
        # the slabs rise one after the other, hang, fall
        tst = seq(
            dict(ab=CROSS_B, af=CROSS_F, up=0.15, glow=0.2, by=1),
            dict(ab=mix(CROSS_B, lift_b, 0.6), af=mix(CROSS_F, lift_f, 0.6), up=0.35, glow=0.4, **raised(0, 0, 0, 2, 2)),
            dict(ab=lift_b, af=lift_f, up=0.55, wide=0.03, glow=0.4, **raised(0, 0, 2, 3, 3)),
            dict(ab=lift_b, af=lift_f, up=0.75, wide=0.05, tall=0.95, glow=0.5, big=0.5, **raised(0, 2, 3, 4, 4)),
            dict(ab=lift_b, af=lift_f, up=1, wide=0.10, tall=0.91, glow=0.75, big=0.5, **raised(0, 2, 4, 5, 5)),
            dict(ab=lift_b, af=lift_f, up=1, wide=0.10, tall=0.91, glow=1.0, big=0.5, slide=(0, 1, -1, 1, 0), fx=[grains(((40, 114), (58, 113), (90, 114), (47, 104), (76, 103), (60, 95), (83, 96), (98, 119), (34, 119)))],
                 **raised(0, 2, 4, 5, 5)), over=True)
        drop_b, drop_f = (31, 64, 24, 78, 1.8), (98, 64, 105, 76, 1.34)
        stt = seq(
            dict(ab=drop_b, af=drop_f, up=0.9, wide=0.1, glow=0.75, fx=[burst(0.0, P.flare, 22, 18)], **down(4)),
            dict(ab=drop_b, af=drop_f, up=0.8, glow=0.5, fx=[ring(108, 0.1), burst(0.35, P.dust, 24, 26, (14, 112))], **down(3)),
            dict(ab=REST_B, af=REST_F, up=0.6, glow=0.4, fx=[ring(114, 0.4), burst(0.6, P.dust, 24, 26, (14, 112))], **raised(0, 0, 1, 2, 2)),
            dict(up=0.4, fx=[ring(116, 0.65, 2)]),
            dict(up=0.2, by=1, fx=[ring(116, 0.85, 0)]),
            dict())
        # the front blade digs a clod out of the gown
        poise = (35, 58, 32, 72, 1.3)
        tmo = seq(
            dict(af=(102, 66, 101, 83, 2.55), layer="in", nod=0.06, up=0.15, glow=0.2),
            dict(af=(101, 68, 97, 86, 2.65), layer="in", nod=0.10, up=0.25, glow=0.4, slide=(0, 0, 1, -1, 1), fx=[grains(((97, 100), (104, 96), (101, 104), (94, 106)))]),
            dict(af=(104, 58, 103, 73, 1.25), lump=True, up=0.4, glow=0.4, nod=0.04, slide=(0, 0, -1, 0, 0), fx=[grains(((101, 104), (112, 103), (106, 110)))]),
            dict(af=(101, 42, 100, 29, -1.95), ab=poise, layer="mid", lump=True, up=0.6, glow=0.5, big=0.5, bx=-1),
            dict(af=(101, 41, 99, 28, -2.0), ab=poise, layer="mid", lump=True, up=1, glow=0.75, big=0.5, bx=-2),
            dict(af=(101, 41, 99, 28, -2.1), ab=poise, layer="mid", lump=True, up=1, glow=1.0, big=0.5, bx=-4, nod=-0.05))
        mot = seq(
            dict(af=(91, 61, 97, 69.5, 0.0), up=0.9, glow=0.75, fx=[chips(((112, 62, -0.7, 7), (116, 70, 0.0, 6), (112, 77, 0.7, 7)))]),
            dict(af=(95, 62, 98, 80, 1.15), bx=4, by=1, nod=0.06, up=0.7, glow=0.5, fx=[grains(((117, 72), (114, 80), (119, 84), (110, 74)), 1)]),
            dict(af=(95, 61, 98, 76, 1.3), bx=3, nod=0.04, up=0.5, glow=0.4, fx=[grains(((117, 92), (113, 99), (119, 101), (108, 106)), 1)]),
            dict(af=(96, 58, 101, 71, 1.35), bx=2, up=0.3),
            dict(af=mix(REST_F, (98, 56, 105, 66, 1.35), 0.6), bx=1, up=0.15),
            dict())
        # the reverence: the crown opens before her like a fan
        curt_b, curt_f = (47, 35, 33, 42, PI - 0.25), (91, 88, 97, 101, 0.75)
        low = dict(bow=0.86, nod=-0.36, fan=0.40, bx=1, by=5, hx=10, hy=7, ab=curt_b, af=curt_f, hold=0, tall=1.0, up=1)
        tco = seq(
            dict(ab=open_b, af=open_f, up=0.15, glow=0.2),
            dict(ab=(33, 47, 24, 55, 2.45), af=(101, 62, 107, 74, 1.0), hold=0, bow=0.35, up=0.4, glow=0.4),
            dict(ab=(40, 40, 28, 48, 2.7), af=(98, 76, 104, 89, 0.85), hold=0, bow=0.65, nod=-0.15, fan=0.2, hx=5, hy=4, bx=1, up=0.7, tall=0.94, glow=0.4, by=2),
            dict(low, up=0.9, glow=0.5, big=0.5),
            dict(low, off=1.5, pale=1, glow=0.75, big=0.5),
            dict(low, off=2.5, pale=1, glow=1.0, big=0.5, bow=0.89))
        bare = (1, 0, 0, 1, 0, 0, 1)
        cou = seq(
            dict(low, off=6, pale=2, tall=0.86, glow=0.75, fx=[chips(((106, 40, -0.9, 6), (118, 57, -0.1, 5), (111, 76, 0.7, 6)))]),
            dict(low, bow=0.78, bx=0, sizes=bare, up=0.7, glow=0.5, fx=[grains(((112, 44), (119, 52), (117, 66), (108, 78)), 0)]),
            dict(ab=(35, 46, 26, 55, 2.4), af=(100, 64, 105, 76, 1.05), hold=0, bow=0.38, hy=1, bx=-1, sizes=bare, up=0.4, glow=0.4),
            dict(ab=mix(REST_B, open_b, 0.6), af=mix(REST_F, open_f, 0.6), bow=0.1, sizes=bare, up=0.2),
            dict(ab=mix(REST_B, open_b, 0.2), af=mix(REST_F, open_f, 0.2), sizes=(1, .56, .56, 1, .56, .56, 1)),
            dict(sizes=(1, .78, .78, 1, .78, .78, 1)))
        # the two blades raised, then planted against the gown
        pl = dict(ab=PLANT_B, af=PLANT_F, hold=0, by=2)
        tsi = seq(
            dict(ab=(29, 44, 31, 30, -1.2), af=(100, 44, 98, 30, -1.94), up=0.15, glow=0.2),
            dict(ab=(31, 30, 45, 14, 1.75), af=(101, 30, 92, 14, 1.4), up=0.3, glow=0.4, by=-1),
            dict(pl, up=0.4, glow=0.4, by=3, fx=[mounds(3), burst(0.3, P.dust, 14, 12, (24.5, 103.5), 3)]),
            dict(pl, up=0.6, glow=0.5, big=0.5, fx=[mounds(4, 15)]),
            dict(pl, up=1, glow=0.75, big=0.5, shine=True, fx=[mounds(4, 15)]),
            dict(pl, up=1, glow=1.0, big=0.5, shine=True, light=True, slide=(0, 0, 1, 0, 0), fx=[mounds(5, 16)]), over=True)
        jet = lambda t, m=P.dust, h=32, k=5: lambda cv: tongues(cv, 114, 15, h, m, t, k, 2) if t < 0.3 else cloud(cv, 116, 5, m, t, k)  # noqa: E731
        sil = seq(
            dict(pl, up=0.9, glow=0.75, light=True, fx=[mounds(4, 15), jet(0.05, P.flare)], **{**down(3), "by": 5}),
            dict(pl, up=0.8, glow=0.5, light=True, slide=(0, 1, 0, 1, 0), fx=[mounds(4, 15), jet(0.24)]),
            dict(pl, up=0.8, glow=0.5, light=True, slide=(0, -1, 0, -1, 0), fx=[mounds(4, 15), jet(0.12, h=26, k=6)]),
            dict(pl, up=0.7, glow=0.4, slide=(0, 1, 0, 1, 0), fx=[mounds(4, 15), jet(0.24, h=22, k=7)]),
            dict(pl, up=0.5, glow=0.4, slide=(0, -1, 0, -1, 0), fx=[mounds(3, 15), jet(0.12, h=18, k=8)]),
            dict(pl, up=0.2, by=-1, nod=-0.03, fx=[mounds(4, 14), jet(0.7, h=16)]), over=True)
        # she goes down into the sand, slab by slab
        side = dict(ab=(37, 62, 36, 78, PI / 2), af=(91, 62, 92, 78, PI / 2), up=1)
        tem = seq(
            dict(side, ab=REST_B, af=REST_F, glow=0.75, big=0.5, look=1),
            dict(side, dy=14, glow=0.75, big=0.5, fx=[burst(0.15, P.dust, 18, 14, (18, 110)), collar(100, 3)]),
            dict(side, dy=26, glow=0.75, big=0.5, fx=[burst(0.3, P.dust, 20, 18, (22, 106)), collar(94, 5)]),
            dict(side, dy=48, glow=1.0, big=0.5, fx=[burst(0.2, P.dust, 18, 16, (28, 100)), collar(90, 5)]),
            dict(side, dy=61, glow=1.0, big=0.5, fx=[burst(0.4, P.dust, 18, 18, (28, 100)), collar(84, 5)]),
            dict(side, dy=74, glow=0.5, fx=[burst(0.25, P.dust, 16, 14, (32, 96)), collar(80, 5)]),
            dict(side, dy=104, fx=[burst(0.45, P.dust, 14, 12, (34, 94)), collar(70, 6)]),
            dict(side, dy=112, sizes=(0, 0, 1, 1, 1, 0, 0), fx=[collar(60, 6), grains(((40, 121), (90, 120)))]))
        wings_b, wings_f = (30, 42, 25, 34, -2.25), (99, 42, 104, 34, -0.89)
        eme = seq(
            dict(dy=-6, lay=1, up=1, ab=wings_b, af=wings_f, glow=0.75, fx=[burst(0.05, P.flare, 20, 26, (18, 110)), collar(78, 5)]),
            dict(dy=-8, lay=1, up=1, ab=wings_b, af=wings_f, glow=0.5, fx=[burst(0.35, P.dust, 22, 40, (16, 112)), collar(84, 6)]),
            dict(dy=-2, lay=0.8, up=0.8, ab=open_b, af=open_f, glow=0.4, fx=[burst(0.6, P.dust, 22, 40, (16, 112)), collar(88, 4)]),
            dict(lay=0.5, up=0.7, ab=drop_b, af=drop_f, fx=[ring(108, 0.2)], **down(3)),
            dict(lay=0.15, up=0.5, by=1, fx=[ring(114, 0.6, 2)]),
            dict())
        # the blades cross over the mask; the sand of the gown climbs back
        cut_b, cut_f = (25, 32, 59, 19, -0.84), (109, 32, 77, 19, PI + 0.84)
        fan = (1.2, 1.2, 0.6, 0.6, 0.6, 1.2, 1.2)  # the crown leaves them the middle, and opens wide on both sides
        tvo = seq(
            dict(ab=(30, 42, 23, 51, 2.0), af=(99, 42, 106, 51, 1.14), up=0.15, glow=0.2),
            dict(ab=(31, 36, 38, 24, -1.6), af=(98, 36, 92, 24, -1.54), up=0.3, glow=0.4),
            dict(ab=cut_b, af=cut_f, up=0.3, tall=0.85, glow=0.4, by=3, veil=True, sizes=fan),
            dict(ab=cut_b, af=cut_f, up=0.6, tall=0.95, wide=0.10, veil=True, glow=0.5, big=0.5, climb=True, sizes=fan, **{**raised(0, 0, 2, 3, 3), "by": 3}),
            dict(ab=cut_b, af=cut_f, up=1, tall=0.93, wide=0.18, veil=True, glow=0.75, big=0.5, climb=True, sizes=fan, **{**raised(0, 0, 2, 3, 3), "by": 3}),
            dict(ab=cut_b, af=cut_f, up=1, tall=0.93, wide=0.18, veil=True, glow=1.0, big=0.5, climb=True, sizes=fan, dx=1, fx=[grains(((14, 8), (27, 20), (110, 6), (117, 24), (101, 14), (20, 42), (112, 46)))], **{**raised(0, 0, 2, 3, 3), "by": 3}), over=True)
        cry_b, cry_f = (29, 42, 19, 50, 2.35), (99, 42, 109, 50, 0.79)
        roar = seq(
            dict(ab=CROSS_B, af=CROSS_F, by=1, nod=0.10, glow=0.0),
            dict(ab=CROSS_B, af=CROSS_F, nod=0.16, hy=1, glow=-0.5, eye=0.5, **down(3)),
            dict(ab=cry_b, af=cry_f, up=1, wide=0.06, glow=1.0, big=0.5, nod=-0.05, fx=[burst(0.1, P.dust, 20, 16)]),
            dict(ab=cry_b, af=cry_f, up=1, wide=0.10, glow=1.0, big=0.5, tall=0.96, fx=[squirt(0.35), burst(0.4, P.dust, 22, 18)], **raised(0, 1, 1, 1, 1)),
            dict(ab=cry_b, af=cry_f, up=1, wide=0.10, glow=0.75, big=0.5, dx=-2, fx=[squirt(0.7)]),
            dict(ab=cry_b, af=cry_f, up=1, wide=0.10, glow=0.75, big=0.5, dx=2, chip=1, fx=[squirt(0.95), lambda cv: strata(cv, [(11, 117), (16, 114), (19, 117), (17, 121), (13, 121)], P.sandstone, band=2, notch=0, seed=2)]),
            dict(ab=mix(REST_B, cry_b, 0.5), af=mix(REST_F, cry_f, 0.5), up=0.5, glow=0.4, chip=1, fx=[lambda cv: strata(cv, [(9, 125), (14, 121), (18, 124), (18, 128), (9, 128)], P.sandstone, band=2, notch=0, seed=2)]),
            dict(up=0.1, chip=1), over=True)
        fall = grains(((40, 104), (91, 112), (80, 95)))
        hurt = [flash(F(dx=-1)), F(dx=1, up=0.5, glow=-0.5, eye=0.5, run=0.4, fx=[fall])]
        dry = lambda img, k=0.3: flash(img, k, P.sandstone.ramp[2])  # noqa: E731
        out = dict(glow=-1.0, dull=True, eye=0)
        limp_b, limp_f = (33, 66, 30, 80, PI / 2 + 0.1), (96, 66, 99, 78, PI / 2 - 0.1)
        death = [flash(F(eye=0)), F(crack=True, eye=0, nod=0.04), dry(F(**out, by=1, nod=0.06), 0.2),
                 dry(F(**out, by=2, nod=0.10, sizes=(0, 1, 0, 1, 0, 1, 0), wide=-0.15, ab=limp_b, af=limp_f,
                       fx=[petals(((12, 124, 0.25, 17), (116, 125, PI - 0.2, 17), (30, 60, 2.2, 18), (104, 40, 0.9, 18)))])),
                 dry(F(**out, by=18, nod=0.22, hx=1, sunk=True, sizes=(0, 0, 0, 1, 0, .8, 0), ab=(29, 74, 24, 86, 1.75), af=(99, 74, 103, 86, 1.4),
                       fx=[petals(((8, 125, 0.1, 17), (119, 126, PI - 0.1, 17), (38, 124, -0.15, 16), (84, 100, 0.35, 17)))])),
                 dry(self.ruin(0)), dry(self.ruin(1)), dry(self.ruin(2), 0.2), self.ruin(3)]
        d = [0.05, 0.05, 0.05, 0.05, 0.06]
        return [
            clip("idle", idle, fps=7),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph_strates", tst, durations=[0.12, 0.13, 0.13, 0.14, 0.14, 0.14]),
            clip("strates", stt, durations=[0.04] + d, events=[(0, "fire")]),
            clip("telegraph_mottes", tmo, durations=[0.12, 0.12, 0.12, 0.13, 0.13, 0.13]),
            clip("mottes", mot, durations=[0.04] + d, events=[(0, "fire")]),
            clip("telegraph_couronne", tco, durations=[0.12, 0.12, 0.12, 0.13, 0.13, 0.13]),
            clip("couronne", cou, durations=[0.04] + d, events=[(0, "fire")]),
            clip("telegraph_sillage", tsi, durations=[0.14, 0.14, 0.14, 0.14, 0.14, 0.15]),
            clip("sillage", sil, durations=[0.15, 0.19, 0.19, 0.19, 0.19, 0.19], events=[(0, "fire")]),
            clip("telegraph_emergence", tem, durations=[0.10, 0.10, 0.11, 0.11, 0.11, 0.11, 0.11, 0.10], events=[(1, "sfx:burrow")]),
            clip("emergence", eme, durations=[0.05, 0.06, 0.07, 0.07, 0.07, 0.08], events=[(0, "fire")]),
            clip("telegraph_voute", tvo, durations=[0.14, 0.14, 0.14, 0.14, 0.14, 0.15]),
            clip("roar", roar, durations=[0.20] * 8, events=[(2, "sfx:boss_roar")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, fps=10, loop=False)]

    def ruin(self, t):
        """The end of the queen: 0 her upper slabs slide apart, 1 the lower ones open, 2 a great dune, 3 what is left of it."""
        cv = TCanvas(self.W, self.H)
        p = QPose(eye=0)

        def piece(k, dx, dy, a=0.0, x0=-999, x1=999):  # the slab `k` moved and turned, or the piece of it between two abscissas
            cv.tag = "robe"
            shade(cv, slab(cv, k, dx, dy, a, x0, x1)[0], 1, 2)

        def petal(x, y, a, ln, k=0):
            cv.tag = "pétales"
            shard(cv, (x, y), a, ln, max(3.0, 0.33 * ln), P.salt, root=0.3, belly=0.5, shade=k)

        def knife(x, y, a, k=0):
            cv.tag = "lames"
            blade(cv, (x, y), a, k)

        def heap(w, h, lean=0.1, x=64):
            cv.tag = "robe"
            return dune(cv, (x, 128), w, h, P.sandstone, lean=lean, seed=4)
        cv.tag = "corps"
        if t == 0:
            knife(24, 104, 1.75, 1)
            petal(66, 78, -1.5, 22)
            cv.tag = "corps"
            strata(cv, [(50, 80), (80, 80), (85, 88), (80, 100), (48, 100), (43, 88)], P.chitin, band=3, seed=3)
            self.mask(cv, (68, 76), 0.45, p)
            piece(0, 0, 0)
            piece(1, 0, 1)
            piece(2, -11, 4, -0.16)
            piece(3, 16, 12, 0.22)
            piece(4, -14, 16, -0.30)
            knife(104, 100, 1.2)
            petal(8, 126, 0.05, 17)
            petal(120, 126, PI - 0.05, 17, 1)
            petal(80, 119, 0.3, 16)
        elif t == 1:
            petal(74, 98, -1.25, 20)
            heap(84, 30)
            self.mask(cv, (68, 99), 0.75, p)
            piece(1, -18, 4, -0.42, x1=62)
            piece(1, 14, 5, 0.42, x0=70)
            piece(2, -10, 19, -0.30, x1=60)
            piece(0, -5, 0, -0.12, x1=56)
            piece(0, 5, 0, 0.12, x0=78)
            piece(3, 2, 34, 0.12)
            knife(101, 104, 0.85)
            petal(9, 126, 0.05, 16)
            petal(119, 126, PI - 0.05, 16, 1)
        elif t == 2:
            petal(84, 118, -1.25, 21)
            knife(44, 121, -2.25, 1)
            heap(96, 18)
            self.mask(cv, (60, 107), 1.25, p)
            cv.tag = "robe"
            dune(cv, (64, 128), 92, 13, P.sandstone, lean=0.25, seed=5)
            petal(24, 126, -0.1, 14, 1)
        else:  # the dune seen through, the last petal whole
            cv.tag = "robe"
            dune(cv, (52, 128), 66, 8, P.sandstone, lean=0.1, seed=6)
            top = dune(cv, (72, 128), 74, 13, P.sandstone, lean=0.2, seed=4, soft=1)
            om._lay(cv, top & ~om._moved(top, 0, 2, cv), 0, P.sandstone, decal=True)
            last = TCanvas(self.W, self.H)
            last.tag = "pétales"
            shard(last, (82, 119), -1.25, 21, 7, P.salt, root=0.3, belly=0.5)
            cv.tag = None
            return over(fade(finish(cv, 2), 0.6), finish(last, 2))
        cv.tag = None
        if t < 3:
            for n, (x, y) in enumerate(((22, 98), (106, 94), (40, 88), (92, 84), (56, 70), (30, 112), (100, 108))[t::2 if t else 1]):
                trickle(cv, (x + 0.5, y + 0.5), 14, 0.17 * n, P.dust, n=2, seed=n + 1, thread=0.0)
        return finish(cv, 2)


emit(ReineSables, __name__)
