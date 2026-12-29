"""Outremonde, la Mer de nuages: le Berger des lunes (144x124, box 56x80), the guardian of the region (2.237).

A tall, thin shepherd of night mist gliding over the storm: a long cape of cloud pricked with small stars that frays into
wisps at the bottom (no legs), a pointed hood, the face hidden behind a pale mask in the shape of a crescent moon. He holds
a houlette, a crook of silver; from its crook hangs a lantern, a little moon that glows pale gold. His flock, the
« agnelunes », small round moons in a woolly halo of cloud, float around him (ronde, sifflet).
Hit parts (`cv.tag`, tools/assetgen/hitparts.py, profile « rig »): corps, masque, lanterne, cape, houlette; what is drawn
without a tag (the flock, the stars, the swoosh, the rings of the whistle) is an effect, never a part.

    python3 tools/assetgen/characters/outremonde_berger_des_lunes.py              x1: assets/sprites/enemies/berger_des_lunes.png
                                                                                  and assets/animations/berger_des_lunes.json
    python3 tools/assetgen/characters/outremonde_berger_des_lunes.py --scale 4 --out DIR    the x4, never under assets/
"""
from outremonde_common import *  # noqa: F401,F403
import outremonde_common as om
from outremonde_common import mat

# The colours of la Mer de nuages (om_kit_nuages.py: CLOUD, STORM, DUSK, EYE), a night ramp and the pale gold of the lantern.
NIGHT = mat("om_berger_night", ["#6d62a8", "#4e4890", "#3e3a72", "#2a2650", "#1a1630"], th=TH)
CLOUD = mat("om_berger_cloud", ["#f4f2ff", "#dcd8f8", "#b4b0ec", "#8a84d0", "#5e58a8"], th=TH)
SILVER = mat("om_berger_silver", ["#ffffff", "#c6cfe8", "#8e9cc8", "#5c6898", "#384068"], th=TH)
MOON = mat("om_berger_moon", ["#fffdf0", "#f4f2ff", "#dcd8f8", "#b4b0ec", "#8a84d0"], th=TH)
VOID = mat("om_berger_void", ["#3e3a72", "#2a2650", "#1a1630", "#120f24", "#0b0a18"], th=TH)
GOLD = mat("om_berger_gold", ["#fffbe0", "#ffe8a0", "#f0c860", "#c09040", "#6e5228"], emissive=True, th=TH)
HALO = mat("om_berger_halo", ["#fffbe0", "#ffe8a0", "#f0c860", "#c09040", "#6e5228"], emissive=True, outline=None, th=TH)
STAR = mat("om_berger_star", ["#ffffff", "#fffbe0", "#e8e6ff", "#b4b0ec", "#8a84d0"], emissive=True, outline=None, th=TH)
MIST = mat("om_berger_mist", ["#f4f2ff", "#dcd8f8", "#b4b0ec", "#8a84d0", "#5e58a8"], outline=None, th=TH)
om.BACKDROPS.setdefault("nuages", (om.hex_rgba("#2a2650"), om.hex_rgba("#3e3a72"), om.hex_rgba("#6d62a8"), om.hex_rgba("#e8e6ff")))

PIVOT = (70.0, 86.0)       # what the body leans about
HAND = (95.0, 76.0)        # the front hand at rest, holding the houlette
CAPE_STARS = ((60, 76), (64, 92), (58, 99), (70, 84), (74, 97), (67, 69), (83, 90), (79, 75), (62, 85), (85, 99), (57, 90))


class BPose(Pose):
    DEFAULTS = dict(
        bx=0.0, by=0.0, lean=0.0,                    # the body: offset, tilt about PIVOT
        wv=0.0, wa=1.0, trail=0.0, torn=0.0,         # the cape: phase and depth of its waves, its hem dragged back, frayed
        hand=HAND, sa=-PI / 2 + 0.06, ls=40.0, lb=34.0,  # the houlette: the hand, its angle (hand -> crook), its lengths
        lit=0.0, sw=0.0, moon=0.0,                   # the lantern: lit (-1 dim .. 1), its swing, a full moon at the crook
        bh=None, ml=0.0, ht=0.0, eye=0,              # the back hand (None: in the cape), mask lifted, head tilt, eye lit
        tw=0, back=None, front=None)


# ------------------------------------------------------------------ pieces
def unit(a):
    return (math.cos(a), math.sin(a))


def crescent(c, r, face, k=0.42, ri=0.86, n=48):
    """The points of a crescent moon: the disc of radius `r` around `c` less the disc of radius `ri * r` pushed `k * r` behind
    (away from `face`, an angle); its round back towards `face`, its horns behind."""
    f = unit(face)
    ic = (c[0] - f[0] * k * r, c[1] - f[1] * k * r)
    outer = [polar(c, face + PI * (2 * i / n - 1), r) for i in range(n + 1)]
    outer = [q for q in outer if math.hypot(q[0] - ic[0], q[1] - ic[1]) >= ri * r]
    inner = [polar(ic, face + PI * (2 * i / n - 1), ri * r) for i in range(n + 1)]
    inner = [q for q in inner if math.hypot(q[0] - c[0], q[1] - c[1]) <= r]
    return outer + inner[::-1]


def puff(cv, c, r, m, tone, **kw):
    cv.tellipse(c, r, r * 0.8, m, flat=T[tone], **kw)


def star(cv, q, size, tone=0):
    """A little star: a point (size 1), a cross (2), a cross with a heart (3); whole pixels."""
    cv.part(line=False)
    x, y = math.floor(q[0]), math.floor(q[1])
    cv.tpx((x, y), STAR, T[tone])
    if size >= 2:
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            cv.tpx((x + dx, y + dy), STAR, T[min(4, tone + 2)])
    if size >= 3:
        for dx, dy in ((2, 0), (-2, 0), (0, 2), (0, -2)):
            cv.tpx((x + dx, y + dy), STAR, T[min(4, tone + 3)])


def agnelune(cv, c, r=3.2, look=1, tone=1):
    """One of the flock: a little round moon in a halo of cloud wool (an effect: the game draws the real ones)."""
    cv.part()
    for k in range(7):
        a = TAU * k / 7 + 0.4
        puff(cv, polar(c, a, r * 0.95), r * 0.55, CLOUD, 1 if math.sin(a) < 0 else 2)
    cv.part()
    cv.tdisc(c, r * 0.78, MOON, flat=T[tone])
    cv.tpx((c[0] - 1 + look, c[1] - 1), MOON, T[0])
    cv.tpx((c[0] + look, c[1]), VOID, T[2])


def ring(cv, c, r, a0, a1, m, tone, w=0.55):
    """An arc of light, `w` thick."""
    cv.part(line=False)
    n = max(4, int(r * abs(a1 - a0) / 2.5))
    q = [polar(c, a0 + (a1 - a0) * i / n, r) for i in range(n + 1)]
    cv.tchain(q, [w * (0.5 + 0.5 * math.sin(PI * (i + 0.5) / (n + 1))) + 0.3 for i in range(n + 1)], m, flat=T[tone])


def full_moon(cv, c, r, tone=1):
    """The great moon he throws: a pale disc, its shaded edge, two craters."""
    cv.part()
    cv.tdisc(c, r, MOON, flat=T[tone])
    cv.tdisc((c[0] + r * 0.25, c[1] + r * 0.25), r * 0.75, MOON, flat=T[min(4, tone + 1)], decal=True,
             clip=None)
    cv.tdisc((c[0] - r * 0.12, c[1] - r * 0.12), r * 0.72, MOON, flat=T[tone], decal=True)
    cv.part(line=False)
    cv.tdisc((c[0] + r * 0.3, c[1] - r * 0.2), r * 0.22, MOON, flat=T[3], decal=True)
    cv.tdisc((c[0] - r * 0.25, c[1] + r * 0.35), r * 0.16, MOON, flat=T[3], decal=True)


# ------------------------------------------------------------------ the creature
class BergerDesLunes:
    ID = "berger_des_lunes"
    REGION = "nuages"
    W, H = 144, 124
    BOX = (42, 34, 98, 114)

    # -------------------------------------------------------------- the transforms of the canvas
    def world(self, cv):
        cv.t_rot, cv.t_c, cv.t_off, cv.t_s = 0.0, (0.0, 0.0), (0.0, 0.0), (1.0, 1.0)

    def upper(self, cv, p):
        cv.t_rot, cv.t_c, cv.t_off, cv.t_s = p.lean, PIVOT, (p.bx, p.by), (1.0, 1.0)

    # -------------------------------------------------------------- the parts
    def hem(self, p):
        """The bottom of the cape, right to left: long tongues of cloud that wave and drag behind."""
        pts = []
        n = 8
        for k in range(n + 1):
            u = k / n
            x = 88.0 - 36.0 * u
            base = 103.0 + 2.0 * u
            if k % 2 == 0:  # a tongue
                ln = (9.0, 13.0, 8.0, 12.0, 10.0)[k // 2] * (1.0 - 0.5 * p.torn)
                y = base + ln + p.wa * 1.6 * math.sin(p.wv + k * 0.9)
                x += -p.trail * (0.8 + 0.8 * u) + p.wa * 1.4 * math.cos(p.wv + k * 0.9) - 1.5 * u
            else:
                y = base + (0.5, -1.5, 1.5, -0.5)[k // 2]
                x += -p.trail * 0.5 * (0.6 + 0.6 * u)
            pts.append((x, min(y, 117.0 - max(0.0, p.by))))
        return pts

    def cape(self, cv, p):
        cv.tag = "cape"
        self.upper(cv, p)
        w = p.wa * 0.8 * math.sin(p.wv + 1.1)
        left = [(65, 55), (61, 64), (57.5 + w * 0.5, 80), (55 + w, 93), (52.5 - p.trail * 0.4, 104)]
        right = [(88 - p.trail * 0.1, 103), (88.5 - w * 0.4, 93), (88, 80), (86.5, 66), (83, 55)]
        hem = self.hem(p)
        cv.part()
        cv.tpoly(left + hem[::-1] + right, NIGHT, flat=T[3])
        # the folds: a lit panel down the front, a deep fold at the back, the hem paling into cloud
        cv.part(line=False)
        cv.tpoly([(79, 60), (85, 64), (87, 80), (88 - w * 0.4, 96), (86, 104), (81, 104), (80.5, 90), (79, 76)], NIGHT, flat=T[2], decal=True)
        cv.tpoly([(83, 62), (85.5, 70), (86.5, 84), (84.5, 82), (83, 70)], NIGHT, flat=T[1], decal=True)
        cv.tpoly([(63, 62), (60, 72), (58 + w * 0.5, 86), (56.5 + w, 99), (60, 102), (61.5, 88), (63, 74)], NIGHT, flat=T[4], decal=True)
        for x0, x1 in ((69, 67), (75, 76)):  # two folds that run down
            cv.tline((x0, 66), (x1, 100), NIGHT, inten=T[4], decal=True)
        lo = [(x, y - 7.0) for x, y in hem]
        cv.tpoly(hem + lo[::-1], CLOUD, flat=T[4], decal=True)
        lo2 = [(x, y - 3.5) for x, y in hem]
        cv.tpoly(hem + lo2[::-1], CLOUD, flat=T[3], decal=True)
        for i, (x, y) in enumerate(CAPE_STARS):  # pricked with stars that twinkle
            k = (i + p.tw) % 4
            cv.tpx((x, y), STAR, T[0 if k == 0 else 1 if k == 1 else 2], decal=True)
        cv.part(line=False)  # a rim of cloud along its back edge
        cv.tchain(left[1:], [0.8, 1.0, 1.1, 1.0], CLOUD, flat=T[3], decal=True)
        # wisps of mist off the tongues
        cv.part()
        for i, (x, y) in enumerate(hem[::2]):
            if p.torn < 0.9:
                d = 1.6 + 0.9 * math.sin(p.wv + i * 2.0)
                puff(cv, (x - 1.5 - p.trail * 0.3, min(y + d, 120.0 - max(0.0, p.by))), 1.0 + 0.3 * (i % 2), MIST, 2 + i % 2)
        # the collar of cloud on the shoulders
        cv.part()
        for c, r, t in (((63, 58), 3.3, 2), ((67, 55.5), 3.6, 1), ((72, 54.5), 3.4, 1), ((82, 56), 3.2, 1), ((86, 58.5), 2.8, 2)):
            puff(cv, c, r, CLOUD, t)
        cv.part(line=False)
        for c in ((67, 54), (72, 53), (82, 54.5)):
            cv.tellipse(c, 1.6, 1.0, CLOUD, flat=T[0], decal=True)

    def hood(self, cv, p):
        cv.tag = "corps"
        self.upper(cv, p)
        cv.t_rot += p.ht
        cv.part()
        cv.tpoly([(65, 57), (63.5, 46), (65, 38), (69, 33), (73.5, 31.5), (79, 34), (84, 40), (86, 48), (84.5, 57)], NIGHT, flat=T[3])
        cv.part(line=False)
        cv.tpoly([(66, 50), (66, 40), (70, 34.5), (73, 33.5), (69, 39), (68, 48)], NIGHT, flat=T[2], decal=True)
        cv.tpoly([(73.5, 32), (77.5, 34), (75, 35)], NIGHT, flat=T[1], decal=True)
        cv.part()
        cv.tellipse((79.5, 46.5), 4.2, 6.2, VOID, flat=T[2])  # the opening: night inside
        if p.ml > 0:  # the face under the mask: two stars for eyes
            star(cv, (80, 45), 1, 0)
            star(cv, (82.5, 45), 1, 1)

    def mask(self, cv, p):
        cv.tag = "masque"
        self.upper(cv, p)
        cv.t_rot += p.ht
        c = (80.0 - 1.5 * p.ml, 46.0 - 7.0 * p.ml)
        face = -0.15 - 0.9 * p.ml
        cv.part()
        cv.tpoly(crescent(c, 7.8, face, 0.8, 1.15), MOON, flat=T[1])
        cv.part(line=False)
        cv.tpoly(crescent(c, 7.8, face, 0.45, 1.08), MOON, flat=T[0], decal=True)  # its lit back
        cv.tpoly(crescent((c[0] + 1.2 * math.cos(face + PI), c[1] + 1.2 * math.sin(face + PI)), 7.8, face, 0.8, 1.15), MOON, flat=T[3], decal=True)  # its inner edge in shade
        e = polar(c, face - 0.35, 4.6)  # the eye: a slit, a glint of star when he looks
        cv.tcapsule((e[0] - 1.0, e[1]), (e[0] + 1.0, e[1] - 0.2), 0.55, 0.55, VOID, flat=T[3], decal=True)
        if p.eye:
            cv.tpx((e[0], e[1] - 0.5), STAR, T[0])

    def back_arm(self, cv, p):
        if p.bh is None:
            return
        cv.tag = "corps"
        self.upper(cv, p)
        sh = cv.T((64, 60))
        self.world(cv)
        hx, hy = cv_bh = (p.bh[0] + p.bx, p.bh[1] + p.by)
        el = lerp2(sh, cv_bh, 0.5)
        el = (el[0] - 2.0, el[1] + 1.5)
        cv.part()
        cv.tchain([sh, el, cv_bh], [3.3, 2.8, 2.2], NIGHT, flat=T[4])
        cv.part()
        puff(cv, lerp2(el, cv_bh, 0.75), 2.2, CLOUD, 2)
        cv.part()
        cv.tdisc((hx, hy), 1.9, SILVER, flat=T[2])

    def staff_points(self, p):
        """The hand (world), the axis to the crook, the top, the bottom."""
        h = (p.hand[0] + p.bx, p.hand[1] + p.by)
        d = unit(p.sa)
        top = (h[0] + d[0] * p.ls, h[1] + d[1] * p.ls)
        bot = (h[0] - d[0] * p.lb, h[1] - d[1] * p.lb)
        return h, d, top, bot

    def crook(self, p):
        """The points of the crook: up from the top, over, forward and down; its tip."""
        h, d, top, bot = self.staff_points(p)
        n = (-d[1], d[0])  # the side the crook curls to
        if n[0] < 0:
            n = (-n[0], -n[1])
        r = 4.6
        cc = (top[0] + n[0] * r, top[1] + n[1] * r)
        u = (-n[0], -n[1])
        pts = [top]
        for i in range(1, 8):
            f = PI * 1.22 * i / 7
            pts.append((cc[0] + r * (math.cos(f) * u[0] + math.sin(f) * d[0]), cc[1] + r * (math.cos(f) * u[1] + math.sin(f) * d[1])))
        return pts

    def front_arm(self, cv, p):
        cv.tag = "corps"
        self.upper(cv, p)
        sh = cv.T((83, 60))
        self.world(cv)
        h = (p.hand[0] + p.bx, p.hand[1] + p.by)
        el = lerp2(sh, h, 0.5)
        el = (el[0] - 1.5, el[1] + 3.0)
        cv.part()
        cv.tchain([sh, el, h], [3.6, 3.1, 2.4], NIGHT, flat=T[2])
        cv.part(line=False)
        cv.tcapsule(sh, el, 1.2, 1.0, NIGHT, flat=T[1], decal=True)
        cv.part()
        puff(cv, lerp2(el, h, 0.7), 2.5, CLOUD, 1)

    def houlette(self, cv, p):
        cv.tag = "houlette"
        self.world(cv)
        h, d, top, bot = self.staff_points(p)
        cv.part()
        cv.tcapsule(bot, top, 1.0, 1.25, SILVER, flat=T[2])
        cv.part(line=False)
        cv.tcapsule(lerp2(bot, top, 0.1), lerp2(bot, top, 0.95), 0.45, 0.45, SILVER, flat=T[1], decal=True)
        cv.part()
        cr = self.crook(p)
        cv.tchain(cr, [1.25, 1.2, 1.15, 1.1, 1.05, 1.0, 0.95, 0.9], SILVER, flat=T[1])
        cv.part(line=False)
        cv.tchain(cr[1:5], [0.45] * 4, SILVER, flat=T[0], decal=True)
        # the front hand closed on it
        cv.tag = "corps"
        cv.part()
        cv.tellipse(h, 2.2, 2.0, SILVER, flat=T[1])
        cv.part(line=False)
        cv.tpx((h[0] - 1.0, h[1] - 1.0), SILVER, T[0], decal=True)

    def lantern(self, cv, p):
        """A little moon hung from the tip of the crook on a thread of silver."""
        self.world(cv)
        tip = self.crook(p)[-1]
        c = (tip[0] + p.sw, tip[1] + 7.5)
        if p.lit > 0.25:  # its halo (an effect)
            cv.tag = None
            cv.part(line=False)
            cv.tdisc(c, 4.4 + 2.6 * p.lit, HALO, flat=T[3])
            cv.tdisc(c, 3.8 + 1.6 * p.lit, HALO, flat=T[2])
        cv.tag = "lanterne"
        cv.part(line=False)
        cv.tline(tip, (c[0], c[1] - 3.0), SILVER, inten=T[2])
        cv.part()
        dim = p.lit < 0
        cv.tdisc(c, 3.3, GOLD if not dim else MOON, flat=T[1 if not dim else 3])
        cv.part(line=False)
        cv.tdisc((c[0] - 0.9, c[1] + 0.9), 2.4, GOLD if not dim else MOON, flat=T[3 if not dim else 4], decal=True)
        cv.tdisc((c[0] + 0.5, c[1] - 0.5), 2.2, GOLD if not dim else MOON, flat=T[1 if not dim else 3], decal=True)
        cv.tpx((c[0] + 0.8, c[1] - 1.6), GOLD if not dim else MOON, T[0], decal=True)
        if p.moon > 0:  # a full moon swelling at the crook (lancer)
            cv.tag = None
            q = (c[0] + 2.0, c[1] - 6.0 - 5.0 * p.moon)
            cv.part(line=False)
            cv.tdisc(q, 3.5 + 7.5 * p.moon, MIST, flat=T[3])
            full_moon(cv, q, 2.5 + 6.0 * p.moon, 1)

    # -------------------------------------------------------------- one frame
    def draw(self, p):
        cv = TCanvas(self.W, self.H)
        if p.back:
            cv.tag = None
            self.world(cv)
            p.back(cv)
        self.back_arm(cv, p)
        self.cape(cv, p)
        self.hood(cv, p)
        self.mask(cv, p)
        self.front_arm(cv, p)
        self.houlette(cv, p)
        self.lantern(cv, p)
        self.world(cv)
        if p.front:
            cv.tag = None
            p.front(cv)
        return finish(cv, 2)

    # -------------------------------------------------------------- the clips
    def clips(self):
        F = lambda **kw: self.draw(BPose(**kw))  # noqa: E731

        def seq(*frames, **base):
            return [F(**{**base, **f}) for f in frames]

        def bob(i, n, a=1.5):
            return -a * math.sin(TAU * i / n)

        idle = [F(by=round(bob(i, 8), 1), wv=TAU * i / 8, sw=0.6 * math.sin(TAU * i / 8 - 1.0), tw=i // 2,
                  hand=(HAND[0], HAND[1] + 0.5 * math.sin(TAU * i / 8)), lit=0.3 if i in (3, 4) else 0.0) for i in range(8)]
        move = [F(by=round(bob(i, 8, 1.0), 1), bx=1.0, lean=0.07, wv=TAU * i / 8 * 1.5, wa=1.3, trail=4.0 + math.sin(TAU * i / 8),
                  sw=-1.5 + 0.5 * math.sin(TAU * i / 8), tw=i // 2, sa=-PI / 2 + 0.2, hand=(97, 75)) for i in range(8)]
        # the houlette raised, the lantern lit
        up = lambda k: dict(hand=(95 + 2 * k, 76 - 14 * k), sa=-PI / 2 + 0.06 - 0.12 * k, lit=k, by=-1.5 * k)  # noqa: E731
        tele = [F(wv=0.5 * i, tw=i, eye=int(i >= 3), **up(k)) for i, k in enumerate((0.15, 0.4, 0.7, 0.9, 1.0, 1.0))]
        tele[-1] = F(wv=2.5, tw=5, eye=1, ml=0.0, sw=0.8, **{**up(1.0), "by": -2.0})
        # the blow of the crook: wound back, swept forward and down
        swoosh = lambda a0, a1: lambda cv: ring(cv, (90, 76), 33.0, a0, a1, MIST, 1, 0.9)  # noqa: E731
        thou = seq(
            dict(hand=(94, 68), sa=-PI / 2 - 0.08, lean=-0.02),
            dict(hand=(93, 62), sa=-PI / 2 - 0.15, lean=-0.04, lit=0.4, bx=-1),
            dict(hand=(93, 56), sa=-PI / 2 - 0.22, lean=-0.06, lit=0.7, bx=-2, eye=1),
            dict(hand=(92, 52), sa=-PI / 2 - 0.28, lean=-0.08, lit=1.0, bx=-2.5, eye=1, sw=-1.0),
            dict(hand=(92, 50), sa=-PI / 2 - 0.3, lean=-0.09, lit=1.0, bx=-3, eye=1, sw=-1.5, ht=-0.04),
            wv=1.0, ls=34.0, lb=30.0)
        hou = seq(
            dict(hand=(96, 66), sa=-PI / 2 + 0.4, lean=0.02, bx=0, sw=-3, back=swoosh(-2.6, -1.6)),
            dict(hand=(103, 74), sa=-0.35, lean=0.10, bx=3, sw=-4, back=swoosh(-2.0, -0.4), ls=30.0, lb=26.0),
            dict(hand=(103, 80), sa=0.25, lean=0.12, bx=4, sw=-3, back=swoosh(-1.2, 0.3), ls=28.0, lb=24.0),
            dict(hand=(101, 80), sa=0.15, lean=0.08, bx=3, sw=-1, ls=30.0, lb=26.0),
            dict(hand=(99, 78), sa=-0.6, lean=0.04, bx=1, sw=1),
            dict(hand=(96, 76), sa=-PI / 2 + 0.2, lean=0.0, sw=0.5),
            wv=2.0, wa=1.4, trail=2.0, lit=0.6, eye=1, ls=34.0, lb=30.0)
        # the throw of a full moon
        tlan = seq(
            dict(hand=(95, 72), sa=-PI / 2 + 0.0, moon=0.15, lit=0.6),
            dict(hand=(95, 67), sa=-PI / 2 - 0.04, moon=0.35, lit=0.8, by=-1),
            dict(hand=(95, 62), sa=-PI / 2 - 0.08, moon=0.6, lit=1.0, by=-1.5, bx=-1, lean=-0.03, eye=1),
            dict(hand=(95, 59), sa=-PI / 2 - 0.1, moon=0.85, lit=1.0, by=-2, bx=-1.5, lean=-0.05, eye=1),
            dict(hand=(95, 58), sa=-PI / 2 - 0.1, moon=1.0, lit=1.0, by=-2, bx=-2, lean=-0.05, eye=1, sw=0.6),
            wv=0.8, ls=36.0)
        thrown = lambda x, y, r: lambda cv: (cv.part(line=False), cv.tdisc((x, y), r + 2, MIST, flat=T[3]), full_moon(cv, (x, y), r, 1))  # noqa: E731
        lan = seq(
            dict(hand=(100, 66), sa=-PI / 2 + 0.6, lean=0.06, bx=2, lit=1.0, sw=-3, front=thrown(118, 40, 8.0)),
            dict(hand=(102, 72), sa=-0.5, lean=0.09, bx=3, lit=0.7, sw=-3, front=thrown(128, 44, 8.5), ls=32.0),
            dict(hand=(100, 74), sa=-0.75, lean=0.07, bx=2, lit=0.5, sw=-1, ls=34.0),
            dict(hand=(97, 75), sa=-PI / 2 + 0.4, lean=0.03, bx=1, lit=0.3, sw=1),
            dict(hand=(95, 76), sa=-PI / 2 + 0.1, lit=0.1, sw=0.5),
            wv=1.5, wa=1.2, trail=1.5, eye=1)
        # the round: the flock turning about him
        def flock(n, r, k, size=3.2, front=True):
            def fx(cv):
                for j in range(n):
                    a = TAU * j / n + k
                    q = (70 + r * math.cos(a), 78 + r * 0.32 * math.sin(a))
                    if (math.sin(a) > 0) == front:
                        agnelune(cv, q, size * (0.85 + 0.15 * math.sin(a)), look=1 if math.cos(a) < 0 else 0)
            return fx
        tron = [F(hand=(96 - k, 72 - 4 * k), sa=-PI / 2 + 0.3 * k, bh=(56 - 6 * k, 70 - 4 * k), lit=0.5 + 0.5 * k, eye=int(k > 0.5),
                  wv=0.6 * i, tw=i, back=flock(4, 18 + 26 * k, 0.9 * i, 2.0 + 2.4 * k, False), front=flock(4, 18 + 26 * k, 0.9 * i, 2.0 + 2.4 * k, True))
                for i, k in enumerate((0.1, 0.35, 0.6, 0.85, 1.0))]
        ronde = [F(hand=(95, 68), sa=-PI / 2 + 0.3, bh=(50, 66), lit=1.0, eye=1, wv=TAU * i / 8, tw=i // 2, by=round(bob(i, 8, 1.0), 1),
                   back=flock(4, 46, TAU * i / 16 + 2.7, 4.4, False), front=flock(4, 46, TAU * i / 16 + 2.7, 4.4, True)) for i in range(8)]
        # the whistle: the mask raised, the call in rings
        call = lambda k: lambda cv: [ring(cv, (86, 40), 6.0 + 5.0 * j + 4.0 * k, -1.1, 0.5, MIST, 1 + j, 0.6) for j in range(3)]  # noqa: E731
        sif = seq(
            dict(ml=0.2, bh=(70, 62)),
            dict(ml=0.5, bh=(74, 54), ht=-0.03),
            dict(ml=0.85, bh=(78, 50), ht=-0.06, front=call(0)),
            dict(ml=1.0, bh=(78, 49), ht=-0.08, front=call(1)),
            dict(ml=1.0, bh=(78, 49), ht=-0.08, front=call(2), tw=1),
            dict(ml=0.4, bh=(70, 60), ht=-0.02),
            wv=1.2, lit=0.6, hand=(96, 74))
        # the rain of stars: both arms up
        sky = lambda k, n: lambda cv: [star(cv, (40 + 14 * j + 3 * math.sin(j * 2.3), 18 - 4 * k + 5 * math.cos(j * 1.7)), 3 if (j + n) % 3 == 0 else 2, (j + n) % 2)  # noqa: E731
                                       for j in range(n)]
        tplu = seq(
            dict(bh=(58, 58), hand=(96, 70), sa=-PI / 2 + 0.0, lit=0.5),
            dict(bh=(56, 48), hand=(97, 62), sa=-PI / 2 - 0.05, lit=0.7, by=-1, front=sky(0, 2)),
            dict(bh=(55, 40), hand=(97, 54), sa=-PI / 2 - 0.1, lit=0.9, by=-2, front=sky(0.5, 4)),
            dict(bh=(54, 34), hand=(97, 48), sa=-PI / 2 - 0.1, lit=1.0, by=-3, eye=1, front=sky(1, 6), ht=-0.06),
            dict(bh=(54, 33), hand=(97, 47), sa=-PI / 2 - 0.1, lit=1.0, by=-3, eye=1, front=sky(1, 7), ht=-0.08, ml=0.15),
            wv=0.7, ls=34.0, lb=30.0)
        drops = lambda k: lambda cv: [(cv.part(line=False), cv.tcapsule((x, y - 4), (x, y), 0.4, 1.0, STAR, flat=T[1]), star(cv, (x, y), 1, 0))  # noqa: E731
                                      for x, y in ((40 + 18 * j, 26 + 14 * k + 6 * (j % 3)) for j in range(6))]
        plu = seq(
            dict(bh=(54, 32), hand=(97, 46), lit=1.0, by=-3, front=lambda cv: (sky(1.2, 7)(cv),)),
            dict(bh=(56, 38), hand=(97, 52), lit=0.8, by=-2, front=drops(0)),
            dict(bh=(58, 46), hand=(97, 58), lit=0.6, by=-1, front=drops(1)),
            dict(bh=(60, 54), hand=(96, 66), lit=0.4, front=drops(2)),
            dict(bh=None, hand=(96, 72), lit=0.3, front=drops(3)),
            dict(hand=(95, 76), lit=0.2),
            wv=1.5, eye=1, ls=34.0, lb=30.0, sa=-PI / 2 - 0.1)
        # struck, stunned
        hit = dict(bx=-3, lean=-0.08, ht=-0.12, hand=(92, 74), sa=-PI / 2 - 0.25, sw=2.5, wv=2.0, wa=1.4, lit=-1)
        hurt = [flash(F(**hit)), F(**{**hit, "bx": -1.5, "lean": -0.04, "ht": -0.05, "lit": 0.2})]
        dizzy = lambda k: lambda cv: [star(cv, (78 + 10 * math.cos(k + j * TAU / 3), 28 + 3 * math.sin(k + j * TAU / 3)), 2, j % 2) for j in range(3)]  # noqa: E731
        stun = [F(by=5 + round(0.8 * math.sin(TAU * i / 6), 1), lean=0.12, ht=0.18 + 0.03 * math.sin(TAU * i / 6), hand=(94, 82), sa=-PI / 2 + 0.35, lb=26.0,
                  sw=1.5 * math.sin(TAU * i / 6), lit=(-1, 0.4, -1, -1, 0.3, -1)[i], wv=0.5 * i, wa=0.6, front=dizzy(TAU * i / 6)) for i in range(6)]
        # the death: he comes undone in mist and stars
        sink = dict(lit=-1, ht=0.2, lean=0.10, wa=1.6, sa=-PI / 2 + 0.5, hand=(93, 84), lb=24.0)
        death = [
            flash(F(**hit)),
            F(**{**hit, "bx": -2, "lit": 1.0, "ml": 0.3, "ht": -0.2}),
            F(**{**sink, "by": 3, "torn": 0.3, "wv": 1.0, "ml": 0.5}),
            F(**{**sink, "by": 6, "torn": 0.6, "wv": 2.0, "ml": 0.7, "sa": -PI / 2 + 0.8, "front": dizzy(0.5)}),
            F(**{**sink, "by": 9, "torn": 1.0, "wv": 3.0, "ml": 0.9, "sa": -PI / 2 + 1.1, "lean": 0.14}),
        ]
        last = F(**{**sink, "by": 12, "torn": 1.0, "wv": 4.0, "ml": 1.0, "sa": -PI / 2 + 1.3, "lean": 0.16})
        death += [last] + spore_death(last, 6, STAR, seed=7, rise=12.0, count=40)
        return [
            clip("idle", idle, fps=8),
            clip("move", move, fps=10),
            clip("telegraph", tele, durations=[0.10, 0.11, 0.12, 0.13, 0.14, 0.16]),
            clip("telegraph_houlette", thou, durations=[0.10, 0.11, 0.12, 0.14, 0.16]),
            clip("houlette", hou, durations=[0.04, 0.04, 0.06, 0.08, 0.10, 0.12], events=[(1, "hit")]),
            clip("telegraph_lancer", tlan, durations=[0.10, 0.12, 0.13, 0.14, 0.16]),
            clip("lancer", lan, durations=[0.05, 0.06, 0.08, 0.10, 0.12], events=[(0, "fire")]),
            clip("telegraph_ronde", tron, durations=[0.10, 0.11, 0.12, 0.13, 0.15]),
            clip("ronde", ronde, fps=12, loop=True, events=[(0, "fire")]),
            clip("sifflet", sif, durations=[0.08, 0.08, 0.10, 0.12, 0.12, 0.12], events=[(2, "fire")]),
            clip("telegraph_pluie", tplu, durations=[0.10, 0.11, 0.12, 0.14, 0.16]),
            clip("pluie", plu, durations=[0.05, 0.06, 0.08, 0.10, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("stunned", stun, fps=8, loop=True),
            clip("death", death, fps=14)]  # 12 images in 0.86 s: a dead enemy is gone after 0.9 s (Enemy::kill)


emit(BergerDesLunes, __name__)
