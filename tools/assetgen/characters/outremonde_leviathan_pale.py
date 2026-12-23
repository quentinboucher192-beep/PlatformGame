"""Outremonde, les Lacs du dessous: Le Léviathan pâle (160x128, box 74x80), the guardian of the region.

A WAVE that forgot to fall back, and on which the cave had time to drip: three sheets of flesh one behind the other, the last one stretched into a flat,
thin ledge cut clean, three very unequal draperies in its hollow, one curtain that comes down along the brow and leaves the end of the ledge bare (one at the
tip is a fang), tied by a band of calcite, the whole on a foot of gours. No head, no eye, no mouth: when the lip comes down it ROLLS like a breaker (`lip`). Every point is one of its sheet's. Hit parts (`cv.tag`,
tools/assetgen/hitparts.py, profile « rig »): corps, cœur, crête, draperies, pied; what is an effect has no tag.
"""
from outremonde_common import *  # noqa: F401,F403
import raster  # after the kit: it opens the way to it
from outremonde_common import _near  # what is drawn small is computed small

P = PAL["lacs"]


class LPose(Pose):
    """`lean`, `rise`, `swell`: pixels at the top of the three sheets (rear, middle, front), or one number for all; `lip`: how far the tip of the ledge comes down
    (34 in its blow, below 0 it rises), `tuck` 0..1 how much of it is drawn in; `back`: how far the foot stretches behind; `toe`: how far its front rises (1: its top step sinks instead), `wave`: the
    pixels its steps swell by, `beat` where."""
    DEFAULTS = dict(dx=0, lean=0, rise=0, swell=0, lip=0.0, tuck=0.0, back=0, toe=0.0, wave=0.0, beat=0.0, lag=0.0, hang=0.0, fly=0.0, sheaf=0.0, up=0.0, glow=0.0, fill=0.0, ribs=0.0, top=None,
                    deep=False, apron=False, crack=False, dead=False, fx=None)


def pts(s):
    return [tuple(int(v) for v in q.split(",")) for q in s.split()]


def dense(line, close=True, step=5.0, everywhere=False):
    """The points of a line, and others between them where the lip bends: it rolls in a curve."""
    out = []
    for a, b in zip(line, line[1:] + line[:1] if close else line[1:]):
        n = max(1, round(math.hypot(b[0] - a[0], b[1] - a[1]) / step)) if everywhere or max(a[0], b[0]) > 88 and min(a[1], b[1]) < 70 else 1
        out += [lerp2(a, b, k / n) for k in range(n)]
    return out if close else out + [line[-1]]


def eased(line):
    """An open line without elbows, its two ends still: a rib, a vein."""
    for _ in range(2):
        line = [line[0]] + [lerp2(a, b, t) for a, b in zip(line, line[1:]) for t in (0.25, 0.75)] + [line[-1]]
    return line


def plugged(img):
    """The finished frame without its pinholes: a void of 1 to 3 pixels shut in the drawing takes the outline beside it (the world would twinkle through)."""
    void, most = np.pad(img[..., 3] == 0, 1, constant_values=True), 3 * Canvas.SCALE ** 2
    void[-1] = False                                                      # the ground shuts it too
    for y, x in zip(*np.nonzero(void[:, 1:] & ~void[:, :-1])):
        hole, todo = {(y, x + 1)}, [(y, x + 1)]
        while todo and len(hole) <= most:
            j, i = todo.pop()
            for q in ((j - 1, i), (j + 1, i), (j, i - 1), (j, i + 1)):
                if 0 <= q[0] < void.shape[0] and 0 <= q[1] < void.shape[1] and void[q] and q not in hole:
                    hole.add(q)
                    todo.append(q)
        if len(hole) <= most:
            for j, i in hole:
                img[j - 1, i - 1] = img[y - 1, x - 1]
    return img


def stem(cv, line, radii, m, clip=None, **kw):
    """`tchain`, computed around it alone (a x4 frame has a million samples), and the part of `cv.part()` already open; its mask on the whole canvas."""
    near, box = _near(cv, line, max(radii) + 1)
    out = np.zeros(cv.mat.shape, bool)
    out[box] = near.tchain(line, radii, m, clip=None if clip is None else clip[box], **kw)
    return out


def patch(cv, line, m, tone, clip=None):
    """A flat polygon laid on what is drawn, computed around it alone."""
    near, box = _near(cv, line, 2)
    near.tpoly(line, m, flat=T[tone], decal=True, clip=None if clip is None else clip[box])


def eased_to(p, k):
    """The pose `p` (a dict) at `k` of its reach: the frame before a telegraph is full."""
    return {n: tuple(k * u for u in v) if isinstance(v, tuple) else v if isinstance(v, bool) or callable(v) else k * v for n, v in p.items()}


ROOT, REACH = (88, 14), 60.0                                              # where the lip begins to roll, how long it is


def roll(down):
    """The angle of a lip whose tip has come down by `down` pixels: an arc of its own length."""
    lo, hi = 0.0, 2.2
    for _ in range(24):
        a = (lo + hi) / 2
        lo, hi = (a, hi) if REACH * (1 - math.cos(a)) / a < abs(down) else (lo, a)
    return math.copysign(lo, down) if abs(down) > 0.01 else 0.0


class Leviathan:
    ID = "leviathan_pale"
    REGION = "lacs"
    W, H = 160, 128
    BOX = (39, 48, 113, 128)
    SHEETS = [pts("12,125 11,120 11,104 12,84 14,64 17,50 23,41 47,38 51,43 51,51 46,49 44,58 48,125"),
              pts("30,122 32,96 37,72 43,50 50,32 57,23 86,19 92,25 92,34 86,31 83,40 86,122"),
              pts("62,125 64,92 70,64 79,38 87,20 95,11 105,8 126,7 148,9 149,14 147,19 143,21 129,21 120,25 114,35 110,56 108,76 110,96 114,110 118,121 117,125")]
    HOLLOW = pts("98,125 95,100 95,76 98,56 103,40 111,27 120,20 130,18 146,18 143,21 129,21 120,25 114,35 110,56 108,76 110,96 114,110 118,121 117,125")
    DEEP = pts("104,70 104,54 108,40 114,30 121,24 128,22 120,26 114,36 110,56 108,72")
    BAND = pts("110,41 113,33 119,25 129,20 140,20 140,23 130,25 121,30 116,38 113,45")
    DRAPES = [pts("108,40 119,27 123,31 122,42 122,51 120,58 117,61 114,60 111,54 109,47"), pts("117,29 131,22 134,28 133,34 130,38 126,42 122,46 118,45"), pts("129,23 139,21 140,25 138,29 134,31 130,30")]
    HANG = [(116, 31), (125, 24), (134, 22)]                              # where each one is held
    RIBS = [(0, pts("22,116 23,90 27,66 35,50")), (1, pts("40,116 42,92 48,66 58,44 70,32")), (1, pts("54,116 56,94 61,72 68,52")),
            (2, pts("72,116 74,92 80,66 90,42 102,26")), (2, pts("84,116 85,96 89,74 95,56"))]
    SEEN = [((0, 0.55, 2), (0.62, 0.8, 1)), ((0, 0.34, 2), (0.34, 0.66, 3), (0.8, 1, 1)), ((0.1, 0.5, 1), (0.6, 0.95, 2)), ((0, 0.42, 3), (0.5, 0.9, 2)), ((0.05, 0.7, 1),)]    # what shows of each: from, to, how thick
    EDGES = [SHEETS[0][1:6], SHEETS[1][:6], SHEETS[2][:6]]                # their rear edges, from the ground up
    PORES = pts("66,36 72,33 79,38 84,42")
    VEINS = [(pts("94,88 64,80 34,56 24,46"), 2), (pts("101,76 105,48 118,24"), 1)]
    # its eight gills, lying then erect, from the root to the tip, each over the root of the one behind it: four on its back, two on the step, two on the lip
    CREST = [(0, "13,78 12,85 10,91", "13,78 11,85 8,91"), (0, "14,66 14,74 12,80", "15,65 12,73 9,79"), (0, "16,54 15,61 13,68", "17,53 14,60 11,67"), (0, "26,41 19,46 15,56", "27,40 18,44 13,54"),
             (0, "48,38 42,39 35,41", "48,37 42,37 35,39"), (1, "61,22 54,28 49,35", "61,21 53,26 47,34"), (1, "85,19 78,20 72,22", "85,18 78,18 72,20"), (2, "103,8 95,12 88,20", "103,7 94,10 86,18")]
    BARS = [pts("89,83 99,81 107,83"), pts("89,91 99,89 108,91"), pts("90,99 99,97 107,99")]
    BELLIES = [(0, 8, 4, 46, 104), (1, 9, 6, 40, 112), (2, 9, 6, 32, 104)]    # what each sheet shows of itself to the light: how far from its edge, how wide, from where to where
    FOLDS = [(0, "31,58 29,74 28,92 28,108", 1.0), (1, "62,46 56,62 52,82 51,98", 1.4), (2, "91,58 86,74 83,90 82,104", 1.2), (2, "101,15 91,28 85,42", 1.2)]
    DRIPS = [(0, "17,52 22,43 31,41 33,44 30,47 29,55 27,58 26,50 24,51 23,64 21,68 20,57"), (1, "76,21 87,20 88,24 84,31 83,42 81,45 80,33 78,28")]    # the calcite that ran down its shoulder and between its sheets
    CAPILLARIES = ["70,81 66,72 67,64", "52,71 50,80 46,85", "40,62 40,53 44,48"]
    CRUSTS = [pts("23,118 24,113 28,112 29,107 32,105 35,108 36,112 41,112 43,115 49,118"), pts("55,118 57,114 61,113 63,109 66,109 68,113 73,112 76,114 79,118"),
              pts("86,118 88,113 92,112 95,114 100,114 102,118")]    # what ran down between the sheets and set

    # ------------------------------------------------ the shape of the water: ONE function carries every point
    def at(self, line, i, p, close=True):
        """`line` (points of the sheet) carried by the sheet of flesh `i`: 0 the rear one, 1 the middle one, 2 the front one and its lip."""
        lean, rise, swell = ((v[i] if hasattr(v, "__len__") else v) for v in (p.lean, p.rise, p.swell))
        a, mid = roll(p.lip), (32, 62, 88)[i]
        out = []
        for x, y in dense(line, close):
            h = min(1.05, max(0.0, (118 - y) / 110.0))
            x2, y2 = x, y
            if i == 2 and x > ROOT[0] and (a or p.tuck):
                s, n, k = x - ROOT[0], min(24.0, y - ROOT[1]), smooth((70 - y) / 38.0)
                s2, t = s * (1 - p.tuck), a * s / REACH
                s2 -= (n - 6.5) * -math.tan(min(0.75, max(-0.3, t))) * (s / REACH) ** 3 if n < 14 else 0.0   # its broken end stays upright: slanted, it is a beak
                u, v = (s2 * math.sin(t) / t, s2 * (1 - math.cos(t)) / t) if t else (s2, 0.0)
                x2, y2 = x + k * (u - n * math.sin(t) - s), y + k * (v + n * (math.cos(t) - 1))
            x2 += lean * h ** 1.2 + swell * math.sin(PI * min(1.0, h * 1.1)) * max(-1.0, min(1.0, (x - mid) / 20.0)) * (0.5 if x > 100 else 1.0)
            x2 -= p.back * (1 - h) ** 2 * max(0.0, (100 - x) / 90.0)
            y2 -= rise * h + (p.toe if p.toe > 1 else 0) * max(0.0, min(1.0, (x - 92) / 26.0)) * max(0.0, min(1.0, (y - 96) / 20.0))
            out.append((x2, y2))
        return out

    def drape(self, k, p):
        """The drapery `k`: it hangs straight from the band, wherever the lip has gone; `lag` pixels its low end drifts, `hang` it stretches, `fly` 0..1: up to the level, forward, `sheaf` 0..1: the three drawn together."""
        hold, to = self.HANG[k], self.at([self.HANG[k]], 2, p, False)[0]
        line = swung(self.DRAPES[k], p.lag * (1.0, 0.5, 0.7)[k] + p.sheaf * (5, 0, -5)[k], p.hang * (1.0, 0.4, 0.65)[k])
        return turned(line, hold, -p.fly * (0.22, 0.4, 0.5)[k] + 0.2 * roll(p.lip) * (k == 2), to[0] - hold[0], to[1] - hold[1])

    def heart(self, cv, p):
        """Behind its three bars of flesh: it goes with the front sheet, in one piece, on whole pixels."""
        x, y = self.at([(101, 90)], 2, p, False)[0]
        dx, dy = round(x - 101), round(y - 90)
        c, rx, ry, _ = oval(91, 75, 107, 104)
        c = c[0] + dx, c[1] + dy
        cv.part(line=False)
        for a, b, k in ((-2.0, -1.5, 3), (1.5, 2.0, 1)):                   # the niche it has worn in the flesh: shade above and behind, a lip in the light under it
            cv.tellipse((c[0] + a, c[1] + b), rx + 1, ry + 1, P.flesh, flat=T[k], decal=True)
        cv.tag = "cœur"
        full = almond(cv, c, (rx, ry), P.coral, [[(a + dx, b + dy) for a, b in bar] for bar in self.BARS], P.flesh, pulse=p.glow, crack=p.crack)
        if -1 < p.glow < 0.75:                                            # at rest its dark rim shows under it and behind it only
            rim = full & (cv.mat == cv._mid(P.coral)) & (np.abs(cv.inten - T[3]) < 0.01)
            cv.put(rim & raster._shifted(full, -round(1 * cv.R), round(1 * cv.R)), T[2], P.coral)
        cv.tag = "corps"

    def foot(self, cv, p):
        """The gours, lifted where the ground pushes them: the whole of their front (`toe`), or a swell that runs along them (`wave`)."""
        cv.tag = "pied"
        for k, crust in enumerate(self.CRUSTS):
            tuf(cv, self.at(crust, min(k, 1), p), P.tuf, seed=2 + k, bite=0.6, soft=1.5, pits=0.5, glint=0)
        y, front = cv.py, cv.px - p.dx - 93
        up = p.wave * np.maximum(0, np.sin(cv.px / 18.0 - TAU * p.beat)) * np.clip((self.H - y) / 14.0, 0, 1)
        if p.toe > 1:
            up = np.where(front > 0, 1 + p.toe * np.clip(front / 27.0, 0, 1), 0)
        elif p.toe:
            up = np.where((front > 0) & (y < 120), -p.toe, 0)
        cv.py = y + (np.floor(up + 0.5) if cv.R == 1 else up)
        gours(cv, (63.5 - p.back / 2, self.H), 112 + p.back, 14, P.tuf, water=P.water, fill=p.fill)
        cv.py = y
        if p.toe > 1:                                                     # where it came off
            thread(cv, [(93, 115), (94, 120), (93, 127)], P.tuf, 4)
        if p.apron:                                                       # the skin comes over the first step
            cv.tag = "corps"
            flesh(cv, pts("12,113 18,110 30,111 44,109 58,111 74,109 90,111 104,110 113,112 115,117 104,119 92,116 77,120 61,116 47,119 31,116 20,119 12,117"), P.flesh, seed=5, glint=0)
            self.heart(cv, p)
        cv.tag = None

    def relief(self, cv, i, mask, p):
        """What the light does on the sheet `i`: a belly, soft folds, and the broad shade of the sheet before it."""
        cv.part(line=False)
        edge = lambda k, y: float(np.interp(y, [b for _, b in reversed(self.EDGES[k])], [a for a, _ in reversed(self.EDGES[k])]))  # noqa: E731
        side = lambda k, off, y0, y1: self.at([(edge(k, y) + off((y - y0) / (y1 - y0)), y) for y in np.linspace(y0, y1, 9)], k, p, False)  # noqa: E731
        _, off, wide, y0, y1 = self.BELLIES[i]
        patch(cv, side(i, lambda t: off + 0.8 * math.sin(9 * t), y0, y1) + side(i, lambda t: off + wide * math.sin(PI * min(1, 0.15 + 0.85 * t)) ** 0.7 + 0.8 * math.sin(7 * t), y0, y1)[::-1],
                 P.flesh, 2 if i == 0 else 1, mask)
        for k, line, r in self.FOLDS:                                     # dark on the left, its lit lip on the right: it turns like the sheets
            if k == i:
                line = eased(self.at(pts(line), i, p, False))
                n = len(line) - 1
                stem(cv, [(x + 1.6, y) for x, y in line], [0.4 + 0.9 * r * math.sin(PI * j / n) for j in range(n + 1)], P.flesh, flat=T[1 + (i == 0)], decal=True, clip=mask)
                stem(cv, line, [0.3 + r * math.sin(PI * j / n) for j in range(n + 1)], P.flesh, flat=T[3 + (i == 0)], decal=True, clip=mask)
        if i < 2:
            y0, y1 = ((36, 122), (24, 122))[i]
            for w, tone in ((6.5, 3), (2.2, 4)) if i else ((5.0, 4),):
                patch(cv, side(i + 1, lambda t: 4.0, y0, y1) + side(i + 1, lambda t: -w * (0.45 + 0.55 * math.sin(PI * (0.1 + 0.8 * t))) - 0.7 * math.sin(11 * t + i), y0, y1)[::-1], P.flesh, tone, mask)

    def ribs(self, cv, p):
        """Seen through the skin, the shade of each on its right: never two alike, lost in places; the second one comes to the surface."""
        for k, (i, rib) in enumerate(self.RIBS):
            line = eased(self.at([(x + p.ribs * (k - 2) * 0.5, y) for x, y in rib], i, p, False))
            n = len(line) - 1
            for a, b, w in self.SEEN[k]:
                part = line[round(a * n):round(b * n) + 1]
                thread(cv, [(x + w, y) for x, y in part], P.flesh, 3 if i else 4)
                thread(cv, part, P.tuf, 2, w=w)
                if i and b < 0.7:                                         # where it leans, its lit edge would only speckle
                    thread(cv, [(x - 1, y) for x, y in part], P.flesh, 1)
            if k == 1:                                                    # its lit side, out in the open, gnawed
                for a, b in ((0.36, 0.45), (0.48, 0.63)):
                    thread(cv, line[round(a * n):round(b * n) + 1], P.tuf, 1)

    def gill(self, cv, line, up):
        """One of its gills: thick at its root, thin at its tip, a clear thread above and a dark one under it."""
        line = eased(line)
        n = len(line) - 1
        r = [(0.8 + 0.5 * up) * (1.0 + 0.9 * math.sin(PI * min(1.0, 0.25 + 0.9 * j / n))) * (1 - 0.65 * (j / n) ** 2) for j in range(n + 1)]
        cv.part(line=False)                                               # its shade on the one it covers: feathers, not a ribbon
        stem(cv, [(x + 0.4, y + 1.2) for x, y in line], [v + 0.35 for v in r], P.gill, flat=T[3], decal=True)
        cv.part()
        mask = stem(cv, line, r, P.gill, flat=T[1])
        for s, tone in ((-1, 2), (1, 0)) if up > 0.3 else ((-1, 2),):
            rim = []
            for j, (x, y) in enumerate(line):
                a, b = line[max(0, j - 1)], line[min(n, j + 1)]
                d = math.hypot(b[0] - a[0], b[1] - a[1]) or 1.0
                out = s * r[j] * (0.75 if s > 0 else 0.9)
                rim.append((x + out * (b[1] - a[1]) / d * -1, y + out * (b[0] - a[0]) / d))
            stem(cv, rim[:-1] if s > 0 else rim, [0.5] * len(rim), P.gill, flat=T[tone], decal=True, clip=mask)

    def paint(self, cv, p):
        cv.tag = "corps"
        self.relief(cv, 0, flesh(cv, self.at(self.SHEETS[0], 0, p), P.flesh, shade=1, seed=1, glint=[self.at(pts("26,41 38,39"), 0, p, False)]), p)
        self.drips(cv, 0, p)
        self.relief(cv, 1, flesh(cv, self.at(self.SHEETS[1], 1, p), P.flesh, seed=2, glint=[self.at(pts(q), 1, p, False) for q in ("60,23 70,22", "76,21 79,21")]), p)
        self.drips(cv, 1, p)
        cv.tag = "draperies"
        for k in (2, 1, 0):                                               # BEHIND the lip, in its shade: one curtain, its folds, not teeth
            flesh(cv, self.drape(k, p), P.flesh, shade=1, soft=2.0, lit=0, glint=0, seed=k)
        cv.tag = "corps"
        lip = flesh(cv, self.at(self.SHEETS[2], 2, p), P.flesh, seed=3, soft=0.7, dark=self.at(self.HOLLOW, 2, p),
                    glint=[self.at(pts(q), 2, p, False) for q in ("106,8 121,7", "126,7 130,7", "137,8 140,8")])
        self.relief(cv, 2, lip, p)
        cv.part(line=False)
        patch(cv, [(x + 0.5, y + 0.5) for x, y in self.at(self.HOLLOW if p.deep else self.DEEP, 2, p)], P.flesh, 4)
        cv.tag = "draperies"
        tuf(cv, self.at(self.BAND, 2, p), P.tuf, lit=0.45, pits=0)        # the calcite over their roots
        cv.tag = "corps"
        self.ribs(cv, p)
        for line, w in self.VEINS:
            ends = (2, 2, 1, 0) if w == 2 else (2, 2, 2)                  # the sheet each point lies on
            thread(cv, eased([self.at([q], i, p, False)[0] for q, i in zip(line, ends)]), P.vein, w=w)
        for line, i in zip(self.CAPILLARIES, (2, 1, 1)):
            thread(cv, eased(self.at(pts(line), i, p, False)), P.vein)
        cv.tag = "crête"
        for k, (i, lie, stand) in enumerate(self.CREST):                  # the blood comes to them from behind
            up = min(1.0, max(0.0, p.up + (3.5 - k) * 0.3 * p.up * (1 - p.up)))
            self.gill(cv, [lerp2(a, b, up) for a, b in zip(self.at(pts(lie), i, p, False), self.at(pts(stand), i, p, False))], up)
        self.heart(cv, p)
        x, y = self.at([self.PORES[0]], 1, p, False)[0]
        dx, dy = round(x - self.PORES[0][0]), round(y - self.PORES[0][1])
        pores(cv, [(a + dx, b + dy) for a, b in self.PORES], P.flesh)

    def drips(self, cv, i, p):
        for k, (j, drip) in enumerate(self.DRIPS):
            if i == j:
                tuf(cv, self.at(pts(drip), i, p), P.tuf, seed=3 + k, bite=0.5, soft=1.2, pits=0, shade=1 - i, glint=0)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        self.paint(cv, p)
        self.foot(cv, p)
        if p.fx:
            p.fx(cv, p)
        img = plugged(finish(drain(cv) if p.dead else cv, 2))
        if p.top:                                                         # what stands before it, with an outline of its own
            cv = TCanvas(self.W, self.H)
            p.top(cv)
            img = over(img, finish(cv))
        return img

    # ------------------------------------------------ what its blows throw (effects: no tag)
    def sheaves(self, t):
        """Two sheaves thrown down and out by the blow, the front one higher; `t` 0 the blow, 1 what falls back: from x 24 to 128, the zone it strikes."""
        def top(cv):
            m = P.lined(P.flesh, "#ffe6df") if t == 0 else P.bare(P.flesh)
            k = 1 - 0.4 * t
            for x, way, tongues in ((108, 1, ((0, 5, 15), (2, 11, 13), (4, 15, 8), (5, 18, 4))), (45, -1, ((0, 3, 10), (3, 9, 12), (4, 14, 8), (6, 18, 5), (7, 20, 2)))):
                cv.part(line=False)
                stem(cv, [(x + way * (3 * j - 4), 127.5) for j in range(6)], [0.6, 1.6, 2.6, 2.6, 1.6, 0.6], m, flat=T[2], within=lambda px, py: py <= self.H)
                for j, (a, b, h) in enumerate(tongues):
                    line = [(x + way * (a + (b - a) * u ** 0.8), 127 - k * h * (1 - (1 - u) ** 1.7)) for u in (0, 0.25, 0.5, 0.75, 1)]
                    stem(cv, line, [2.6 * k, 2.2 * k, 1.7 * k, 1.1, 0.55], m, flat=T[j % 2], within=lambda px, py: py <= self.H)
            for x, y in ((119, 108), (30, 114), (125, 116)) if t else ():
                cv.tcapsule((x, y), (x, y + 1), 0.9, 0.9, m, flat=T[0])
        return top

    def crown(self, rows):
        """Drops (x, y, size) that leap from the two ends of its foot, on a canvas of their own."""
        def top(cv):
            for x, y, d in rows:
                cv.part(line=False)
                if d == 1:
                    cv.tpx((x, y), P.flare, T[1])
                else:
                    cv.tcapsule((x + d / 2, y), (x + d / 2, y + d - 1), 0.5, d / 2 + 0.05, P.flare, flat=T[1])   # a drop, its tail up
        return top

    def streaks(self, cv):                                                # two darts of water from the very foot
        m = P.bare(P.flesh)
        for a, b, c in (((114, 120), (126, 118), (138, 117)), ((116, 125), (125, 125), (133, 125))):
            cv.part(line=False)
            stem(cv, [a, b, c], [2.0, 1.2, 0.5], m, flat=T[0])

    def dots(self, where, m, tone=0):
        def fx(cv, p):
            cv.part(line=False)
            for q in where:
                cv.tpx(q, m, T[tone])
        return fx

    def pearls(self, cv, p):                                              # three of them grow under the skin of the front sheet
        x, y = self.at([(90, 32)], 2, p, False)[0]
        dx, dy = round(x - 90), round(y - 32)
        cv.tag = "corps"
        for (a, b), r in (((82, 43), 3.0), ((88, 33), 3.5), ((96, 24), 3.0)):    # one behind the other in the thread of the water, as bumps: round and bright, they are eyes
            cv.part(line=False)
            for k, (x, y, rx, ry, m, tone) in enumerate(((0.8, 1.6, r + 0.5, r, P.flesh, 3), (0, 0.2, r, r, P.flesh, 1), (-0.8, -1.2, r - 1, r - 2, P.nacre, 0))):
                cv.tellipse((a + dx + x, b + dy + y), rx, ry, m, ang=-0.6, flat=T[tone], decal=True)
        cv.tag = None

    def star(self, c, r):
        return lambda cv, p: burst(cv, c, r, P.flare, tone=1)

    def milk(self, cv, p):                                                # it climbs from the heart to the top, beside the vein, never on it
        thread(cv, eased(self.at(pts("97,74 100,50 107,30 113,15"), 2, p, False)), P.flesh, 0, w=2)

    def summit(self, p):                                                 # the middle of the top of the front sheet
        line = self.at(self.SHEETS[2], 2, p)
        top = min(y for _, y in line)
        xs = [x for x, y in line if y < top + 1.6]
        return round((min(xs) + max(xs)) / 2), round(top)

    def beads(self, cv, p):                                               # three beads of milk swell on the top, each on its neck
        self.milk(cv, p)
        x, y = self.summit(p)
        cv.part(line=False)
        for dx, dy, r in ((-6, -2, 1.5), (0, -5, 2.0), (5, -3, 1.5)):
            cv.tcapsule((x + dx * 0.6, y + 1.5), (x + dx, y + dy), 0.9, 0.7, P.bare(P.flesh), flat=T[0])
            cv.tdisc((x + dx + (r % 1 != 0) * 0.5, y + dy + (r % 1 != 0) * 0.5), r, P.flare, flat=T[1])

    def jet(self, w, t):
        """The milk it throws at the vault: wide at its foot, a heart of light on the first frame, a drop on each side."""
        def fx(cv, p):
            x, y = self.summit(p)
            m = P.bare(P.flesh)
            cv.part(line=False)
            stem(cv, [(x, 1), (x, y - 6), (x, y - 2), (x, y + 2)], [w / 2, w / 2, w / 2 + 1, w / 2 + 3], m, flat=T[0])
            if not t:
                stem(cv, [(x, 1), (x, y - 5), (x, y + 1)], [0.9, 0.9, 2], P.flare, flat=T[1])
            for dx, dy in ((-7 - 2 * t, -6 + 4 * t), (7 + 2 * t, -9 + 4 * t)):
                cv.tcapsule((x + dx, y + dy), (x + dx, y + dy + 1.5), 0.6, 1.1, m, flat=T[0])
        return fx

    def late(self, cv, p):                                                # the last two drops, heavy, on the top
        x, y = self.summit(p)
        for a, b in ((-4, -5), (4, -3)):
            cv.part(line=False)
            cv.tcapsule((x + a, y + b), (x + a, y + b + 2), 0.6, 1.4, P.bare(P.flesh), flat=T[0])

    NEEDLES = ((124, 126, 4), (128, 127, 2), (131, 134, 5), (135, 135, 3), (139, 142, 4))    # the anchor ice before its foot: from, to, how high

    def ice(self, h):
        """Uneven needles that lean each its own way, all from one crust on the ground; `h` 0..1."""
        def top(cv):
            m = P.bare(P.flesh)
            cv.part(line=False)
            stem(cv, [(121, 127.5), (142, 127.5)], [0.5, 0.5], m, flat=T[1])
            for x, to, high in self.NEEDLES:
                stem(cv, [(x + 0.5, 127.5), (x + 0.5 + (to - x) * h, 127.5 - high * h)], [1.0, 0.5], m, flat=T[0])
        return top

    def rime(self, cv, p):                                                # the last step goes pale
        for q in ("14,124 48,124", "55,124 97,124", "103,124 116,124"):
            thread(cv, pts(q), P.flesh, 0)

    def frost(self, tone):
        def fx(cv, p):
            m = P.flare if tone else P.bare(P.flesh)
            for a, b in ((1, 6 - p.back), (123, 158)):
                thread(cv, [(a, 127), (b, 127)], m, tone, decal=False)
            thread(cv, pts("9,127 120,127"), m, tone)
        return fx

    def trail(self, n):                                                   # the calcite its foot leaves behind it
        return lambda cv, p: thread(cv, [(2, 127), (1 + n, 127)], P.bare(P.tuf), 2, decal=False)

    def drop(self, t):
        return lambda cv, p: tear(cv, (lambda q: (round(q[0]), round(q[1])))(max(self.drape(1, p), key=lambda q: q[1])), t, P.water, fall=70)

    # ------------------------------------------------ its death: the water goes
    SLUMPS = [  # its three sheets as they come down, a wet cloth on its ribs: the lip folds over the front, then everything flows forward
        [pts("10,126 9,113 11,99 15,90 22,85 31,84 42,86 52,92 56,126"), pts("27,126 30,108 34,92 41,79 50,72 61,71 74,73 86,78 96,88 98,126"),
         pts("60,126 62,107 66,89 72,73 80,62 90,56 100,57 109,64 117,73 124,82 130,93 134,105 138,116 145,126")],
        [pts("7,126 8,116 13,108 21,105 28,101 36,107 46,112 56,114 62,126"), pts("24,126 29,112 38,103 48,96 57,90 66,99 77,104 88,104 98,110 102,126"),
         pts("56,126 62,112 70,100 80,89 88,84 96,90 106,99 117,103 127,105 135,112 141,120 148,126 136,127")],
        [pts("6,126 9,119 17,115 26,111 36,115 48,117 58,117 64,126"), pts("28,126 38,115 48,111 57,108 67,112 80,114 94,115 102,126"),
         pts("60,126 68,116 78,111 88,108 98,113 112,117 124,117 134,121 144,124 151,126")],
        [pts("5,126 14,121 28,119 44,121 60,120 66,126"), pts("50,126 62,120 78,118 96,121 114,121 130,123 142,124 153,126")],
        [pts("30,126 40,123 56,124 66,123 84,124 98,126")]]
    CREASES = [["17,92 15,106 16,120", "26,90 25,104 27,118", "40,84 37,100 36,116", "52,78 47,94 46,114", "68,78 60,96 56,116", "84,62 76,82 71,108", "95,60 88,78 85,104", "106,66 104,78 108,88"],
               ["18,110 15,118 15,124", "45,101 38,112 36,122", "60,97 54,110 54,120", "82,92 74,106 70,120", "92,92 94,106 90,120", "110,103 114,114 112,124", "126,109 128,116 134,124"],
               ["26,115 20,121", "57,112 48,121", "88,112 80,121", "110,119 118,124"], [], []]

    def slump(self, k):
        """Its skin alone, the water gone: the frame `k` of its fall."""
        cv = TCanvas(self.W, self.H)
        cv.tag = "corps"
        for i, line in enumerate(self.SLUMPS[k]):
            mask = flesh(cv, dense(line, step=6.0, everywhere=True) if k == 0 else line, P.flesh, seed=i, shade=1 if i == 0 and k < 3 else 0, soft=2.5, glint=0)
            cv.part(line=False)
            for crease in self.CREASES[k]:
                q = eased(pts(crease))
                if mask[min(mask.shape[0] - 1, int(q[1][1] * cv.R)), int(q[1][0] * cv.R)]:
                    n = len(q) - 1
                    stem(cv, [(x + 1.5, y) for x, y in q], [0.4 + 0.7 * math.sin(PI * j / n) for j in range(n + 1)], P.flesh, flat=T[1], decal=True, clip=mask)
                    stem(cv, q, [0.3 + 0.9 * math.sin(PI * j / n) for j in range(n + 1)], P.flesh, flat=T[3], decal=True, clip=mask)
        if k == 0:                                                        # the heart is out; its draperies trail on the ground, its gills lie on its back
            for q in ("110,96 119,89 128,93 133,106 136,116 143,126 116,126 115,112", ):
                cv.tag = "draperies"
                flesh(cv, pts(q), P.flesh, shade=1, seed=4, lit=0.1, glint=0)
                tuf(cv, pts("108,95 112,88 119,83 125,86 131,95 134,103 130,101 124,92 119,89 113,94 110,99"), P.tuf, pits=0, glint=0)
            cv.tag = "corps"
            thread(cv, eased(pts("95,104 74,100 50,90 26,91")), P.vein, w=2)
            c, rx, ry, _ = oval(88, 95, 103, 114)
            cv.tag = "cœur"
            almond(cv, c, (rx, ry), P.coral, [pts("87,101 95,99 102,101"), pts("87,106 95,104 103,106"), pts("88,111 95,109 102,111")], P.flesh, pulse=-1)
            cv.tag = "crête"
            for line in ("10,104 9,112 7,117", "13,92 10,99 9,106", "24,84 17,88 13,94", "41,84 34,83 27,86", "49,72 42,77 37,85", "74,72 67,70 60,72", "89,56 80,62 74,71"):
                self.gill(cv, pts(line), 0.0)
        elif k == 1:
            thread(cv, eased(pts("104,113 84,106 58,106 40,114")), P.vein)
        return finish(drain(cv))

    LYING = [(6, 127), (11, 123), (57, 127), (80, 123), (106, 127)]        # where the foot of each rib ends: two rows on the ground, five bones to be counted

    def bones(self, fell):
        """Its five ribs, standing, then down one after the other, the front one first (`fell` 0 .. 5), whole."""
        out = np.zeros((self.H * Canvas.SCALE, self.W * Canvas.SCALE, 4), np.uint8)
        for i in (1, 3, 0, 2, 4):
            rib, k = self.RIBS[i][1], smooth(min(1.0, max(0.0, fell - (4 - i))))
            cv = TCanvas(self.W, self.H)
            cv.tag = "corps"
            line = [(rib[0][0] + 0.72 * (x - rib[0][0]), self.H - 2 + 0.72 * (y - rib[0][1])) for x, y in eased(rib)]
            foot, tip = line[0], line[-1]
            to = lerp2(foot, (self.LYING[i][0], self.LYING[i][1] - 1), k)
            lie = PI / 2 - math.atan2(tip[0] - foot[0], foot[1] - tip[1])
            tuf(cv, turned(ribbon(line, 3), foot, k * lie, to[0] - foot[0], to[1] - foot[1]), P.tuf, seed=i, bite=0, pits=0, glint=0)
            out = over(out, finish(drain(cv)))
        return out

    def left(self, n):
        """The pearls it leaves, one after the other, in the open."""
        cv = TCanvas(self.W, self.H)
        for x, y in ((156, 127), (3, 127), (78, 121), (44, 122), (117, 122))[:n]:
            pearl(cv, (x, y), 1.0, P.nacre)
        return finish(cv)

    def steps(self, low):
        cv = TCanvas(self.W, self.H)
        cv.tag = "pied"
        gours(cv, (63.5, self.H), 112, low, P.tuf, steps=3 if low > 8 else 2)
        return finish(drain(cv))

    def end(self):
        ring = TCanvas(self.W, self.H)
        ring.tag = "pied"
        tidemark(ring, (79.5, self.H), 156, P.bare(P.tuf), h=7)
        ring = finish(ring)
        return [plugged(over(*f)) for f in (
            (self.bones(0), self.slump(0), self.steps(14)), (self.bones(0), self.slump(1), self.steps(13)), (self.bones(0), self.slump(2), self.steps(10), self.left(1)),
            (ring, self.slump(3), self.steps(6), self.bones(2.55), self.left(3)), (ring, self.slump(4), self.bones(5), self.left(5)))]

    def clips(self):
        F = lambda **kw: self.draw(LPose(**kw))  # noqa: E731
        S = lambda base, rows: [F(**{**base, **row}) for row in rows]  # noqa: E731
        G, U = (0.0, 0.0, 0.5, 0.5, 0.75, 1.0), (0.5, 0.6, 0.8, 1.0, 1.0, 1.0)
        tele = lambda rows, **kw: S(kw, [{**dict(up=U[i], glow=G[i], dx=-tremble(i, 6, 1)), **row} for i, row in enumerate(rows)])  # noqa: E731
        blow = lambda rows, **kw: S(kw, [{**dict(up=(1, 1, 0.9, 0.8, 0.65, 0.5)[i], glow=(1, 0.5, 0.5, 0, 0, 0)[i]), **row} for i, row in enumerate(rows)])  # noqa: E731
        idle = S({}, [
            dict(), dict(rise=(0, 1, 1), glow=0.5, up=0.04), dict(rise=(1, 1, 1), lip=1, lean=(0, 0, 1), lag=-1, glow=0.5, up=0.08),
            dict(rise=(1, 2, 1), lean=(0, 1, 1), up=0.1, fx=self.drop(0.5)), dict(rise=(1, 1, 0), up=0.06, fx=self.drop(0.75)),
            dict(rise=(1, 0, -1), lean=(0, 0, -1), lip=-1, up=0.03, fx=self.drop(0.93)), dict(rise=(0, -1, -1), lean=(0, -1, -1), lag=1), dict(rise=(-1, -1, 0), lag=1)])
        walk = S({}, [                                                    # the swell goes through its three sheets, from the rear to the front; it drops its weight on 0 and 4
            dict(back=4, lean=(-3, 0, 4), rise=(-3, 0, -3), lip=5, lag=-1, wave=2, beat=0), dict(back=4, lean=(-2, 3, 6), rise=(0, 1, -2), lip=7, lag=-3, up=0.08, wave=2, beat=0.12),
            dict(back=3, lean=(2, 5, 3), rise=(3, 2, -1), lip=3, lag=-4, up=0.12, wave=2, beat=0.25), dict(back=1, lean=(4, 2, 0), rise=(3, 3, 1), lip=-1, lag=-2, up=0.08, wave=2, beat=0.37),
            dict(lean=(2, -1, -1), rise=(-1, -3, -1), lip=-1, lag=1, wave=2, beat=0.5, fx=self.trail(7)), dict(back=1, lean=(-1, -3, 0), rise=(-2, 1, 2), lip=-3, lag=3, wave=2, beat=0.62, fx=self.trail(5)),
            dict(back=2, lean=(-3, -3, 1), rise=(-3, 2, 3), lip=-2, lag=3, wave=2, beat=0.75, fx=self.trail(3)), dict(back=3, lean=(-4, -2, 3), rise=(-3, 1, 1), lip=2, lag=1, wave=2, beat=0.87)])
        reared = dict(lean=(-3, -8, -15), rise=(-1, 0, -2), lip=-6, lag=3, toe=6)
        pressed = lambda p, **kw: {**p, "rise": tuple(v - 1 for v in p["rise"]), **kw}  # noqa: E731  its weight on it, at the very end
        t_lame = tele([dict(lean=(-1, -2, -4), lip=2, lag=2), dict(lean=(-2, -5, -8), rise=(0, 1, 0), lip=3, lag=4), dict(eased_to(reared, 0.62), lip=1, toe=3), eased_to(reared, 0.82), dict(reared, hang=1), pressed(reared, lag=4, hang=2)])
        lame = blow([
            dict(lean=(4, 9, 14), rise=(-3, -7, -12), lip=30, lag=-6, hang=-3), dict(lean=(4, 9, 15), rise=(-6, -11, -17), lip=33, hang=3, lag=2, top=self.sheaves(0)),
            dict(lean=(3, 6, 10), rise=(-5, -8, -11), lip=31, hang=3, lag=4, top=self.sheaves(1)), dict(lean=(1, 3, 5), rise=(-3, -4, -4), lip=20, lag=2),
            dict(lean=(0, 1, 1), rise=(-1, 0, 0), lip=9, lag=-2), dict(lag=-1)])
        full = dict(swell=(5, 5, 5), rise=(3, 3, 2), lip=9, lean=(-1, 0, 0), ribs=2, lag=1, deep=True)
        t_souffle = tele([
            dict(ribs=1, rise=(1, 0, 0)), dict(ribs=1, swell=(3, 1, 0), rise=(3, 0, 0)), dict(eased_to(full, 0.62), deep=False), eased_to(full, 0.82),
            dict(full, lag=2, fx=self.dots([(100, 107), (103, 110), (106, 113), (110, 116), (113, 119)], P.flesh)),
            dict(pressed(full, swell=(6, 6, 6), lag=3, hang=1), fx=self.dots([(102, 109), (105, 112), (108, 115), (112, 118), (115, 122)], P.flesh))])
        crown = [(2, 121, 3), (6, 115, 2), (1, 113, 1), (11, 111, 2), (9, 106, 1), (122, 121, 3), (126, 115, 3), (131, 119, 2), (121, 112, 1), (129, 109, 2), (134, 113, 1), (125, 105, 1)]
        crown2 = [(2, 116, 2), (7, 106, 1), (1, 108, 1), (130, 114, 2), (135, 109, 1), (127, 103, 1), (138, 118, 1)]
        souffle = blow([
            dict(rise=-4, swell=-2, lip=3, hang=-2, top=self.crown(crown)), dict(rise=(-5, -4, -4), swell=-2, back=3, lip=1, hang=-3, top=self.crown(crown2)),
            dict(rise=-7, swell=-1, back=3, lip=0, hang=-4, lag=1), dict(rise=-6, back=3, lip=-2, hang=-4, lag=3, fly=0.25), dict(rise=-3, back=1, lag=1), dict()])
        rolled = dict(lean=(-2, -5, -9), rise=(0, 1, 0), lip=34, sheaf=0.2, hang=2, lag=-2)
        t_crete = tele([
            dict(lip=12), dict(lip=22, sheaf=0.2, lag=2, lean=(-1, -2, -4)), dict(eased_to(rolled, 0.8), lip=36), dict(eased_to(rolled, 0.85), fx=self.pearls), dict(rolled, fx=self.pearls), dict(pressed(rolled, lag=-4, hang=3), fx=self.pearls)])
        crete = blow([
            dict(lean=(0, 1, 2), rise=(0, 1, 1), lip=-6, sheaf=0.6, lag=-3, fx=self.star((90, 32), 6)), dict(lean=(1, 3, 4), lip=-7, tuck=0.06, lag=2, fly=0.45, fx=lambda cv, p: burst(cv, (90, 32), 7, P.bare(P.nacre), hollow=0.6)),
            dict(lean=(1, 3, 4), lip=-6, tuck=0.12, fly=0.8), dict(lean=(1, 2, 3), lip=-4, tuck=0.12, fly=1.0), dict(lean=(0, 1, 1), lip=0, fly=0.5, lag=1), dict(fly=0.12)])
        crouched = dict(rise=(-4, -7, -12), lip=20, fill=1.0, lean=(0, 2, 5), lag=1)
        hot = self.dots([(x, y) for y, a, b in ((115, 110, 115), (116, 110, 118), (117, 112, 119)) for x in range(a, b)], P.flare, 1)
        t_embruns = tele([
            dict(toe=1, lip=3), dict(fill=0.6, lip=7, rise=(0, -1, -1)), dict(eased_to(crouched, 0.6), fill=1.0), dict(eased_to(crouched, 0.82), fill=1.0), dict(crouched, lag=2, fx=hot), dict(pressed(crouched, lag=3, hang=1), fx=hot)])
        embruns = blow([
            dict(rise=(-5, -8, -14), lip=24, lean=(1, 3, 6), fill=1.0, lag=-2, hang=-2, fx=self.star((116, 116), 4)), dict(rise=(-4, -6, -9), lip=17, lean=(0, 2, 4), fill=0.5, lag=-3, top=self.streaks),
            dict(rise=(-2, -3, -4), lip=9, toe=3, lag=2), dict(rise=(-1, -2, -2), lip=5, hang=-6, lag=3, fly=0.2), dict(rise=(-2, -3, -4), lip=10, lag=-2, up=0.9, glow=0.75, fx=self.star((116, 116), 4)),
            dict(lip=2, lag=1)])
        upright = dict(lean=(5, 0, -5), rise=(4, 1, -15), lip=-34, tuck=0.5, lag=-3, hang=5)
        t_lait = tele([
            dict(lean=(1, 0, -3), rise=(1, 0, -2), lip=-5, tuck=0.12), dict(lean=(2, 0, -4), rise=(2, 1, -8), lip=-14, tuck=0.26, lag=-1, hang=2), dict(lean=(3, 0, -5), rise=(3, 1, -12), lip=-24, tuck=0.38, lag=-2, hang=3),
            dict(eased_to(upright, 0.88), rise=(4, 1, -14), fx=self.milk), dict(upright, fx=self.beads), dict(pressed(upright, lag=-5, hang=6), fx=self.beads)])
        lait = blow([
            dict(upright, rise=(1, -2, -22), fx=self.jet(4, 0)), dict(upright, rise=(2, 0, -20), fx=self.jet(2, 1)), dict(upright, rise=(3, 0, -16), lip=-26, tuck=0.4, fx=self.late),
            dict(lean=(2, 0, -2), rise=(1, 1, -2), lip=-6, tuck=0.15, lag=-2), dict(lean=(0, 0, 1), lip=4, lag=-2), dict(lag=1)])
        spread = dict(rise=-24, back=4, lip=8, apron=True, lean=(-2, 0, 2))
        t_verglas = tele([
            dict(rise=-7, back=4, lip=3), dict(rise=-13, back=4, lip=6, apron=True), dict(spread, rise=-17), dict(spread, rise=-21, fx=self.rime), dict(spread, lag=1, fx=self.rime, top=self.ice(0.7)), dict(spread, rise=-25, lag=2, hang=1, fx=self.rime, top=self.ice(1))])
        verglas = blow([
            dict(spread, rise=-28, lip=14, hang=2, fx=self.frost(1)), dict(spread, rise=-27, lip=12, fx=self.frost(0)), dict(spread, rise=-20, lip=6, lag=-1, fx=self.rime, top=self.ice(1)),
            dict(rise=-12, back=3, lip=3, lag=-2, top=self.ice(0.7)), dict(rise=-4, back=2, top=self.ice(0.4)), dict(lag=1)])
        cry = dict(up=1.0, glow=1.0, lean=(3, 1, -4), rise=(6, 5, -4), lip=-9, tuck=0.08, fly=1.0, lag=2)
        roar = S({}, [
            dict(rise=-5, lip=5, up=0.2, lag=1), dict(rise=(-7, -10, -14), lip=26, up=0.5, glow=0.5, lag=-2, lean=(0, 1, 3)), cry, dict(cry, dx=-1, lag=4, fly=0.9), dict(cry, dx=1, lag=1), dict(cry, glow=0.75, fly=0.7, rise=(3, 3, -3), lip=-6),
            dict(up=0.5, glow=0.5, lip=-2, fly=0.3, lag=1), dict()])
        roar[4] = weep(roar[4], (52, 26), 0.6, P.water, n=5, fall=26, wide=70)
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph_lame", t_lame, durations=[0.13] * 5 + [0.15]),
            clip("lame", lame, durations=[0.05] * 6, events=[(0, "fire")]),
            clip("telegraph_souffle", t_souffle, durations=[0.13] * 5 + [0.15]),
            clip("souffle", souffle, durations=[0.05] * 6, events=[(0, "fire")]),
            clip("telegraph_crete", t_crete, durations=[0.12] * 5 + [0.15]),
            clip("crete", crete, durations=[0.05] * 6, events=[(0, "fire")]),
            clip("telegraph_embruns", t_embruns, durations=[0.12] * 5 + [0.15]),
            clip("embruns", embruns, durations=[0.06] * 5 + [0.05], events=[(0, "fire")]),
            clip("telegraph_lait", t_lait, durations=[0.13] * 5 + [0.15]),
            clip("lait", lait, durations=[0.05] * 6, events=[(0, "fire")]),
            clip("telegraph_verglas", t_verglas, durations=[0.13] * 5 + [0.15]),
            clip("verglas", verglas, durations=[0.05] * 6, events=[(0, "fire")]),
            clip("roar", roar, fps=5, loop=False, events=[(2, "sfx:boss_roar")]),
            clip("hurt", [flash(F(dx=-1)), weep(F(dx=1, up=0.5, glow=-0.5, lag=-2, lip=2), (112, 50), 0.5, P.water)], fps=12, loop=False),
            clip("death", [flash(F()), weep(F(crack=True, up=0.3), (101, 104), 0.4, P.water, run=6), F(dead=True, glow=-1.0, rise=-3, lip=3)] + self.end(), durations=[0.11] * 7 + [0.13]),
        ]


emit(Leviathan, __name__)
