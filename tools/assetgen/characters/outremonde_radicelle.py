"""Outremonde, les Racines suspendues: the Radicelle (24x16, box 12x10), a bulb on three rootlets under two leaf
ears. It trots up and nips: the base creature of the region, and what the Aieule-Racine hatches."""
from outremonde_common import *  # noqa: F401,F403
from raster import LABELS  # noqa: E402

P = PAL["racines"]
BULB = P.root          # the turnip: pale wood e9e2c4 over the bark tones
GROUND = 15.5          # the centre of the frame's last row
HEART = (10.0, 12.0)   # the corner shared by the four pixels of the pearl (x 9-10, y 11-12)
LEGS = (15, 12, 8)     # the columns of the three rootlet legs: front, middle, back


class RPose(Pose):
    # glow: the heart's pulse (-1 out, -0.5 dull, 0 at rest, 0.5 bright, 1 swollen and white)
    # mouth: 0 shut, 1 a slit with two teeth, 2 wide open;  eye: 1 two upright strokes, 0 two flat ones, 2 two dots
    # curl: how far the leaves arch outwards (0: straight)
    # rise: how much longer they stretch (the crest stands up for a telegraph)
    DEFAULTS = dict(dx=0.0, dy=0.0, tilt=0.0, sx=1.0, sy=1.0, spread=0.0, lean=0.0, curl=0.5, rise=0.0, glow=0.0,
                    mouth=0, eye=1, step=None, tail=0.0, split=0.0)


def _cell(q):
    """The centre of the pixel the frame point `q` falls in."""
    return (math.floor(q[0]) + 0.5, math.floor(q[1]) + 0.5)


def stroke(cv, a, b, m, tone, **kw):
    """A pixel-true stroke between the pixels of the body points `a` and `b` (a dot if they are the same)."""
    cv.capsule(_cell(cv.T(a)), _cell(cv.T(b)), 0.56, 0.56, m, flat=T[tone], **kw)


class Radicelle:
    ID = "radicelle"
    W, H = 24, 16
    BOX = (6, 6, 18, 16)   # pivot [12, 16]

    # ---------------------------------------------------------------- pieces
    def legs(self, cv, p):
        """Three rootlets of 1x2 under the bulb, each hung from a hip hidden behind it (drawn before the bulb)."""
        cv.part()
        for k, x in enumerate(LEGS):
            hip = _cell(cv.T((x + 0.5 + 0.35 * (12 - x), 13.5)))
            kx, ky = _cell(cv.T((x + 0.5, 14.5)))
            ky = min(ky, GROUND - 1.0)
            gx, gy = gait(p.step, -k * TAU / 3, 0.8, 1.0)
            cv.line(hip, (kx, ky), BULB, T[2])
            if k == 0 and p.tilt <= -0.2:  # rearing: the front rootlet paws the air
                cv.line((kx, ky), (kx + 1.0, ky + (1.0 if p.tilt > -0.3 else 0.0)), BULB, T[3])
            elif gy >= -0.5:  # on the ground (lifted, the rootlet tucks up under the bulb)
                foot = (kx + math.floor(gx + 0.5), GROUND)
                cv.line((kx, ky), foot, BULB, T[2])
                cv.line(foot, foot, BULB, T[3])

    def tail(self, cv, p):
        """A rootlet trailing behind the bulb, thinner and thinner, forked at its end; `p.tail` (-1..1) whips the
        fork."""
        pts = [_cell(cv.T(q)) for q in ((7.5, 12.5), (5.5, 13.5), (4.5, 13.5))]
        pts = [(x, min(y, GROUND - 1.0)) for x, y in pts]
        x, y = pts[-1]
        cv.part()
        cv.chain(pts, [0.75, 0.56, 0.5], BULB, flat=T[2])
        end = (x - (1.0 if p.tail > 0 else 2.0), y - (1.0 if p.tail < 0 else 2.0))
        cv.chain([(x, y), (x - 1.0, y - 1.0), end], [0.45, 0.4, 0.28], BULB, flat=T[3])
        cv.capsule((x, y), (x - 1.0, y + 1.0), 0.4, 0.28, BULB, flat=T[3])

    def bulb(self, cv, side=0, front=4.2):
        """The turnip (10x8 at rest) under a collar of two small sepals; `side` -1 / +1: only its back / front half,
        the pale flesh showing along the cut (the death); `front`: how far the front sepal reaches. Returns its mask."""
        q, r = cv.T((12.0, 10.0)), cv.t_rot

        def cut(d):
            return None if not side else (
                lambda px, py: side * ((px - q[0]) * math.cos(r) + (py - q[1]) * math.sin(r)) > d)
        cv.part(line=False)  # over the rootlets, without darkening them
        if side:
            cv.tellipse((12.0, 10.2), 5.0, 4.1, P.seed, flat=T[0], within=cut(0.0))
        cv.tellipse((12.0, 10.2), 5.0, 4.1, BULB, bias=-0.12, within=cut(1.0))
        body = cv.pid == cv.cur
        # the second row of the plumage, under the ears: a short leaf laid on each shoulder, pale at the tip
        for sgn in [u for u in (-1.0, 1.0) if side * u >= 0]:
            pts = [cv.T((12.0 + sgn * dx, y)) for dx, y in ((1.0, 6.9), (2.7, 7.3), (4.2 if sgn < 0 else front, 8.6))]
            cv.part(line=False)
            cv.chain(pts, [0.8, 0.95, 0.56], P.leaf, flat=T[3], clip=body)
            cv.chain([(x, y - 0.5) for x, y in pts], [0.5, 0.6, 0.3], P.leaf, flat=T[2], clip=body)
            tip = _cell(pts[-1])
            cv.disc(tip, 0.56, P.leaf, flat=T[1 if sgn < 0 else 2], clip=body)
        return body

    def ears(self, cv, p, which=(0, 1)):
        """The crest: two leaf ears in a V, the back one first, lit on their top left edge. They never tilt with the
        bulb."""
        for k in which:
            sgn = (-1.0, 1.0)[k]
            base = cv.T((12.0 + sgn * (1.6 + 0.9 * max(0.0, -p.spread)), 6.6))  # upright, they stand apart
            ang = -PI / 2 + sgn * (0.52 + p.spread) + p.lean
            ln = 4.9 + 0.6 * k + p.rise
            if math.sin(ang) < -0.2:  # the tip and its outline stay in the frame
                ln = min(ln, (base[1] - 1.5) / -math.sin(ang))
            pts = root_pts(base, ang, ln, n=4, curl=sgn * p.curl)
            pts[-1] = _cell(pts[-1])
            rs = [0.6, 1.5, 1.7, 1.0, 0.4]  # a narrow stalk, a belly, a drawn-out point
            ax, ay = pts[-1][0] - pts[0][0], pts[-1][1] - pts[0][1]
            u = (1.0 if ay * 0.62 - ax * 0.78 >= 0 else -1.0) / (math.hypot(ax, ay) or 1.0)
            nx, ny = u * ay, -u * ax  # across the leaf, away from the light
            cv.part()
            mask = cv.chain(pts, rs, P.leaf, flat=T[1])
            # the half of the blade away from the light, the midrib, the pale last quarter
            cv.chain([(x + nx * 1.3, y + ny * 1.3) for x, y in pts], rs, P.leaf, flat=T[2], clip=mask)
            cv.chain(pts[:-1], [0.6, 0.5, 0.4, 0.3], P.leaf, flat=T[3], clip=mask)
            cv.capsule(lerp2(pts[-2], pts[-1], 0.4), pts[-1], 0.8, 0.45, P.leaf, flat=T[0], clip=mask)

    def face(self, cv, p, body):
        """The eyes (two dark strokes) and the mouth, in whole pixels from the pixel each one is anchored to."""
        def px(at, dx, dy, m=DARK, tone=0):
            cv.disc((at[0] + dx, at[1] + dy), 0.56, m, flat=T[tone], clip=body)
        cv.part(line=False)
        for x in (12.5, 15.5):
            e = _cell(cv.T((x, 9.5)))
            if p.mouth == 2 or p.eye == 2:  # squinting over the bite
                px(e, 0, -1 if p.mouth == 2 else 0, tone=4)
            elif p.eye:
                cv.capsule(e, (e[0], e[1] + 1.0), 0.56, 0.56, DARK, flat=T[4], clip=body)
            else:  # shut: a flat stroke
                cv.capsule((e[0] - 1.0, e[1] + 1.0), (e[0], e[1] + 1.0), 0.56, 0.56, DARK, flat=T[4], clip=body)
        if not p.mouth:
            return
        if p.mouth == 1:  # a slit under the eyes, a tooth at each end
            m = _cell(cv.T((15.5, 12.5)))
            for _ in range(2):  # inside the bulb, bark in front of the last tooth
                if not body[int(m[1] * cv.R), int((m[0] + 1.0) * cv.R)]:
                    m = (m[0] - 1.0, m[1])
            if not body[int(min(m[1] + 1.0, GROUND) * cv.R), int(m[0] * cv.R)]:  # and bark under the slit
                m = (m[0], m[1] - 1.0)
            for k in range(3):
                px(m, -k, 0)
            for k in (0, 2):
                px(m, -k, 0, P.fang, 1)
            return
        # the open mouth: a notch two rows high through the front of the bulb, a lip and a tooth on each jaw
        m = _cell(cv.T((16.5, 11.0)))
        cv.erase(body & (cv.px > m[0] - 2.5) & (cv.py > m[1] - 0.5) & (cv.py < m[1] + 1.5))
        for dx in (-3, -2, -1, 0, 1):
            px(m, dx, -1, BULB, 1)
            px(m, dx, 2, BULB, 2)
        px(m, -3, 0)
        px(m, -3, 1)
        cv.disc(m, 0.56, P.fang, flat=T[1])
        cv.disc((m[0] - 1.0, m[1] + 1.0), 0.56, P.fang, flat=T[1])

    def sap(self, cv, p, body):
        """The heart, an amber pearl of 2x2 in the kit's own bands (`heart`: -1 out, -0.5 dull, 0 at rest, 0.5
        bright, 1 swollen with a white middle), but kept one pixel inside the bulb: a light has no outline, so on
        the silhouette's edge it would open the contour."""
        R = cv.R
        inner = body.copy()
        for ax, d in ((0, R), (0, -R), (1, R), (1, -R)):
            inner &= np.roll(body, d, ax)
        lv = int(math.floor(2 * p.glow + 0.5))
        c = _cell(cv.T((HEART[0] - 0.5, HEART[1] - 0.5)))
        c = (c[0] + 0.5, c[1] + 0.5)  # the corner shared by the pearl's four pixels
        for _ in range(3):  # a squashed bulb: up, until bark shows under the whole pearl
            if not all(body[int(min(c[1] + 1.5, GROUND) * R), int((c[0] + d) * R)] for d in (-0.5, 0.5)):
                c = (c[0], c[1] - 1.0)
        cv.part(line=False)
        if lv == 2:  # swollen: 3x3 and white, in a thin ring
            c = (c[0] - 0.5, c[1] - 0.5)
            e = _cell(cv.T((12.5, 9.5)))  # the back eye: the ring leaves a pixel of bark beside it
            ring = inner & (np.hypot(cv.px - e[0], np.maximum(np.abs(cv.py - e[1] - 0.5) - 0.5, 0.0)) > 1.1)
            for rad, tone, clip_to in ((2.3, 2, ring), (2.05, 1, ring), (1.5, 0, inner)):
                cv.disc(c, rad, P.sap, flat=T[tone], clip=clip_to)
            return
        if lv == 1:
            cv.disc(c, 1.6, P.sap, flat=T[2], clip=inner)
        cv.disc(c, 1.0, P.sap, flat=T[{-2: 3, -1: 2, 0: 1, 1: 0}[lv]], clip=inner)
        if lv == 0:
            cv.disc((c[0] - 0.5, c[1] - 0.5), 0.56, P.sap, flat=T[0], clip=inner)

    # ---------------------------------------------------------------- frames
    def draw(self, p):
        cv = TCanvas(self.W, self.H, rot=p.tilt, center=(9.0, 15.0), offset=(p.dx, p.dy), scale=(p.sx, p.sy))
        self.tail(cv, p)
        self.legs(cv, p)
        body = self.bulb(cv, front=2.2 if p.mouth == 2 else 4.2)
        self.sap(cv, p, body)
        if p.split:  # the death: the crack before the halves part
            cv.part(line=False)
            for a, b in zip(((12.5, 6.5), (11.5, 8.5), (12.5, 10.5)), ((11.5, 8.5), (12.5, 10.5), (11.5, 13.5))):
                stroke(cv, a, b, DARK, 4, clip=body)
        self.face(cv, p, body)
        self.ears(cv, p)
        return whole(finish(cv))

    def halves(self, k):
        """The death: the bulb in two halves `k` apart, each with its limp leaf."""
        cv = TCanvas(self.W, self.H, center=(12.0, 15.0), scale=(1.0, 0.85))
        p = RPose(spread=1.25, curl=0.8, glow=-1.0, eye=0)
        for side in (-1, 1):
            cv.t_rot, cv.t_off = side * 0.9 * k, (side * 1.4 * k, 0.6 * k)
            body = self.bulb(cv, side)
            self.ears(cv, p, which=((side + 1) // 2,))
            if side < 0:
                self.sap(cv, p, body)
        return whole(finish(cv))

    def heap(self, shards, bits):
        """What is left: a small heap of broken bark and a few bits of leaf (`bits`: from pixel to pixel)."""
        cv = TCanvas(self.W, self.H)
        for pts in shards:
            cv.part()
            cv.poly(pts, P.bark, bevel=1.0, base=0.6)
        cv.part()
        for a, b in bits:
            cv.capsule(_cell(a), _cell(b), 0.56, 0.5, P.leaf, flat=T[2])
        return whole(finish(cv))

    def clips(self):
        F = lambda **kw: self.draw(RPose(**kw))  # noqa: E731
        hurt = dict(sy=0.8, dx=-0.6, spread=0.4, eye=0, glow=-0.5, tail=1)
        # it crouches and rears, a spring (the tilt takes it back 2 px in all)
        rear = [dict(tilt=-0.1, dx=-0.5, sy=0.94, spread=-0.2, curl=0.2, rise=1.0, glow=0.5),
                dict(tilt=-0.2, dx=-1, sy=0.9, spread=-0.38, curl=0.0, rise=2.0, glow=1.0),
                dict(tilt=-0.25, dx=-1, sy=0.88, spread=-0.4, curl=0.0, rise=2.0, glow=1.0, tail=-1),
                dict(tilt=-0.32, dx=-1.5, sy=0.84, spread=-0.46, curl=0.0, rise=2.0, glow=1.0, mouth=1, tail=1)]
        lunge = [dict(dx=2, sx=1.12, sy=0.88, lean=-0.8, spread=-0.2, curl=0.0, glow=1.0, mouth=2),
                 dict(dx=3, dy=-1, sx=1.12, sy=0.88, lean=-1.1, spread=-0.3, curl=0.0, glow=1.0, mouth=2, tail=-1),
                 dict(dx=4, sx=1.08, sy=0.92, tilt=0.05, lean=-0.95, spread=-0.15, curl=0.0, glow=1.0, mouth=1,
                      eye=2, tail=1),
                 dict(dx=1, lean=0.15, glow=0.0)]
        walk = []
        for i in range(6):
            walk.append(F(step=TAU * i / 6, dy=-1 if i in (1, 4) else 0, sy=0.94 if i in (2, 5) else 1.0,
                          lean=(0.0, -0.08, -0.18, -0.1, 0.0, 0.08)[i], tail=(0, 1, 1, 0, -1, -1)[i]))
        return [
            clip("idle", [F(), F(sy=0.88, spread=0.16), F(glow=0.5), F(lean=0.16)], fps=6),
            clip("walk", walk, fps=10),
            clip("telegraph", [F(**kw) for kw in rear], durations=[0.08, 0.10, 0.10, 0.12]),
            clip("attack", [F(**kw) for kw in lunge], durations=[0.05, 0.05, 0.08, 0.10], events=[(2, "hit")]),
            clip("hurt", [F(**hurt), F(sy=0.9, dx=-0.3, spread=0.25, glow=-0.5)], fps=12),
            clip("death", [F(**hurt), F(sy=0.85, spread=1.1, curl=0.6, eye=0, glow=-0.5),
                           F(sy=0.85, spread=1.25, curl=0.8, eye=0, glow=-1.0, split=1), self.halves(0.6),
                           self.heap((((12.4, 16), (13, 14), (14.2, 14.2), (15, 16)),
                                      ((9, 16), (9, 14.3), (10.4, 13), (12, 13), (13, 16))),
                                     (((5.5, 15.5), (6.5, 15.5)), ((17.5, 15.5), (18.5, 15.5)))),
                           self.heap((((10, 16), (10, 14.3), (12.6, 14), (14, 16)),), (((17.5, 15.5),) * 2,))], fps=10),
        ]


def whole(img):
    """The self-check of every frame: nothing but the outline may touch the frame's left, top and right edges
    (the outline of a drawing that touches them would be cut off)."""
    s = Canvas.SCALE
    ink = (img[..., 3] > 0) & (img[..., :3] != np.array(OUTLINE[:3], np.uint8)).any(-1)
    assert LABELS.on or not (ink[:s].any() or ink[:, :s].any() or ink[:, -s:].any()), "radicelle: a frame is cut"
    return img


emit(Radicelle, __name__)
