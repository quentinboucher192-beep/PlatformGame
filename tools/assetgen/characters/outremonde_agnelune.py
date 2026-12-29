"""Outremonde, la Mer de nuages: l'Agnelune (20x20, box 12x12), one of the flock of the Berger des lunes (2.237).

A little round moon in a woolly halo of cloud, two sleepy eyes: it floats, rolls through the air towards Nova when its shepherd
whistles, and bursts into star dust. The colours are the Berger's (outremonde_berger_des_lunes.py).

    python3 tools/assetgen/characters/outremonde_agnelune.py                    x1: assets/sprites/enemies/agnelune.png and its JSON
    python3 tools/assetgen/characters/outremonde_agnelune.py --scale 4 --out DIR  the x4, never under assets/
"""
from outremonde_common import *  # noqa: F401,F403
from outremonde_berger_des_lunes import CLOUD, MOON, STAR, VOID, puff, star


class APose(Pose):
    DEFAULTS = dict(dy=0.0, dx=0.0, roll=0.0, wool=1.0, eye=1.0, sq=1.0, cheek=0, sparks=())


class Agnelune:
    ID = "agnelune"
    REGION = "nuages"
    W, H = 20, 20
    BOX = (4, 4, 16, 16)

    def draw(self, p):
        c = (10.0 + p.dx, 10.0 + p.dy)
        cv = TCanvas(self.W, self.H, rot=p.roll, center=c, scale=(2.0 - p.sq, p.sq))
        cv.part()
        for k in range(7):  # the wool: seven tufts of cloud, the lower ones in shade
            a = TAU * k / 7 - PI / 2
            r = 4.3 + 0.5 * p.wool
            puff(cv, polar(c, a, r), 2.1 + 0.3 * p.wool, CLOUD, 2 if math.sin(a) < -0.2 else 3 if math.sin(a) < 0.5 else 4)
        cv.part(line=False)
        for k in (0, 1, 6):
            q = polar(c, TAU * k / 7 - PI / 2, 4.6 + 0.5 * p.wool)
            cv.tellipse((q[0] - 0.4, q[1] - 0.5), 1.0, 0.7, CLOUD, flat=T[1], decal=True)
        cv.part()
        cv.tdisc(c, 4.0, MOON, flat=T[0])  # the little moon
        cv.part(line=False)
        cv.tdisc((c[0] + 1.0, c[1] + 1.0), 3.2, MOON, flat=T[2], decal=True)
        cv.tdisc((c[0] - 0.4, c[1] - 0.4), 3.0, MOON, flat=T[0], decal=True)
        cv.tdisc((c[0] - 2.0, c[1] + 1.6), 0.8, MOON, flat=T[3], decal=True)  # a crater
        cv.tpx((c[0] - 2.0, c[1] - 2.5), MOON, T[0], decal=True)
        for x in (-0.5, 1.5):  # two sleepy eyes
            q = (c[0] + x, c[1] - 0.5)
            if p.eye >= 1:
                cv.tpx(q, VOID, T[3], decal=True)
            else:
                cv.tline((q[0] - 0.4, q[1] + 0.5), (q[0] + 0.9, q[1] + 0.5), VOID, inten=T[3], decal=True)
        cv.t_rot, cv.t_s = 0.0, (1.0, 1.0)
        for q in p.sparks:
            star(cv, q, 2 if q[2:] else 1, 0)
        return finish(cv, 1)

    def clips(self):
        F = lambda **kw: self.draw(APose(**kw))  # noqa: E731
        idle = [F(dy=round(-0.8 * math.sin(TAU * i / 6), 1), wool=0.5 + 0.5 * math.cos(TAU * i / 6), eye=0.0 if i == 4 else 1.0) for i in range(6)]
        move = [F(roll=TAU * i / 6, dy=round(-0.5 * abs(math.sin(TAU * i / 6)), 1), wool=0.8) for i in range(6)]
        hurt = [flash(F(sq=0.88, eye=0.0, wool=0.6)), F(sq=0.95, eye=0.0, wool=0.8)]
        pop = F(wool=1.8, eye=0.0, sq=1.05, sparks=((3, 4), (16, 5, 1), (2, 15), (17, 15)))
        death = [flash(F(eye=0.0, wool=1.2)), pop] + spore_death(F(wool=1.8, eye=0.0), 4, STAR, seed=3, rise=5.0, count=10)
        return [
            clip("idle", idle, fps=6),
            clip("move", move, fps=10),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.06, 0.08, 0.09, 0.10, 0.12, 0.14])]


emit(Agnelune, __name__)
