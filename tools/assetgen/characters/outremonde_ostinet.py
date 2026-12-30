"""Outremonde, la Cité des engrenages: the Ostinet (60x44, box 14x22), a squat bollard that knocks every three beats.

Its fiche: tools/assetgen/characters/atelier_outremonde/cite/fiches/ostinet.md (the drawing below is its « DESSIN » as it is).
A squat brass bollard on a flat heel set askew, capped with a slanted slab of enamel, and ONE short arm raised in front of it with a
standing steel wedge at its end: a fist ready to knock at a door. The arm turns round its hinge (the dull ruby at 23,24); it rises,
it never hangs along the post (hanging, it read as a coffee pot), but in the last frames of the death. No face under the slab.
"""
from om_kit_cite import *  # noqa: F401,F403

DESSIN = """
talon, un pied plat posé de travers : P #384353 10,43 11,40 25,39 27,43
borne, elle penche d'1 px vers l'avant et s'évase en haut : P #7d6236 13,40 14,29 11,22 24,20 23,30 24,40
face éclairée : P #a3854b 13,40 14,29 11,22 16,21 18,30 18,40
lueur du réverbère : T1 #e8b878 13,39 14,29 11,22
dalle du dessus, en émail, biseautée vers l'arrière : P #b9b3a6 10,22 12,18 25,16 26,20
fêlure de la dalle : T1 #4a443f 18,17 20,20
bras du heurtoir, levé devant sa charnière : T2 #8393a8 23,24 30,22 33,17
tête du heurtoir, un coin d'acier debout : P #5d6b80 29,10 34,8 39,17 34,19
arête de la tête : T1 #a9b6c6 29,10 34,8
axe du heurtoir, un rubis d'horlogerie éteint : px #4c2a66 23,24 23,25
crête couchée, lame 1 : T1 #74459a 12,18 22,14
crête couchée, lame 2 : T1 #4c2a66 11,20 6,25
liseré du cœur, losange du haut : P #4a1060 18,25 20,28 18,31 16,28
cœur, losange du haut : P #ea5cff 19,24 21,27 19,30 17,27
centre du losange du haut : P #fbe6ff 19,26 20,27 19,28 18,27
liseré du cœur, losange du bas : P #4a1060 18,33 20,36 18,39 16,36
cœur, losange du bas : P #ea5cff 19,32 21,35 19,38 17,35
centre du losange du bas : P #fbe6ff 19,34 20,35 19,36 18,35
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 13,18 11,9 ; lame 2 T1 #74459a 11,20 5,13.
"""

SOL = 44                                  # the ground row
CHARNIERE = (23.0, 24.0)                  # the hinge of the arm (the ruby)
BOUT = (33.0, 17.0)                       # the end of the arm, where the wedge sits
TALON = "talon"
DALLE = ("dalle du dessus", "fêlure de la dalle")
ARM = "bras du heurtoir"
TETE = ("tête du heurtoir", "arête de la tête")
CORPS = lambda lab: not lab.startswith("talon")  # noqa: E731  everything but the heel (the heart and the comb with it)


def penche(k):
    """The bollard leaning forwards by `k` px at its top (y 8), its foot (the ground) still."""
    return lambda q: (q[0] + k * (SOL - q[1]) / (SOL - 8.0), q[1])


def bras(deg=0.0, ext=0.0, d=(0, 0)):
    """The moves of the arm: turned by `deg` round its hinge (below 0: backwards), stretched by `ext` px along itself (the wedge carried
    out to the end), the whole moved by `d`."""
    rot = tourne(CHARNIERE, deg)
    ex, ey = rot(BOUT)
    ln = math.hypot(ex - CHARNIERE[0], ey - CHARNIERE[1])
    ux, uy = (ex - CHARNIERE[0]) / ln, (ey - CHARNIERE[1]) / ln
    full = math.hypot(BOUT[0] - CHARNIERE[0], BOUT[1] - CHARNIERE[1])

    def arm(q):
        t = min(1.0, math.hypot(q[0] - CHARNIERE[0], q[1] - CHARNIERE[1]) / full)
        x, y = rot(q)
        return (x + ext * t * ux + d[0], y + ext * t * uy + d[1])

    head = enchaine(rot, decale(ext * ux + d[0], ext * uy + d[1]))
    return [(ARM, arm), (TETE, head)]


def eclat(c, r0, r1, label="éclat"):
    """A star of light #fbe6ff round `c`: eight rays from r0 to r1 px (r0 0: full; above 0: a pierced star)."""
    out = []
    for k in range(8):
        a = math.radians(45 * k)
        rr = r1 if k % 2 == 0 else max(r0, r1 - 1)
        out.append(Tm(1, CENTRE, [(entier(c[0] + r0 * math.cos(a)), entier(c[1] + r0 * math.sin(a))),
                                  (entier(c[0] + rr * math.cos(a)), entier(c[1] + rr * math.sin(a)))], label, nu=True))
    return out


class Ostinet(Bete):
    ID = "ostinet"
    REGION = "cite"
    W, H = 60, 44
    BOX = (12, 22, 26, 44)                # pivot [19, 44]
    DESSIN = DESSIN

    def rangees(self):
        F = self.f
        lift_back = [(TALON, selon_x(10, 27, 0, 0, -2, 0)), (CORPS, enchaine(penche(1), decale(0, -1)))]
        lift_front = [(TALON, selon_x(10, 27, 0, 0, 0, -2)), (CORPS, enchaine(penche(-1), decale(0, -1)))]
        hit = bras(56, 11)                # the arm level in front: the wedge's face at x 53, y 30
        dead = dict(coeur="eteint")
        slab = [m for m in self.MARKS if m.label.startswith(DALLE)]
        tilt = enchaine(tourne((24, 20), -12), decale(0, 1))                       # the slab fallen back askew on the post, rear down
        tilted = [m.copy(pts=[tilt(q) for q in m.pts], label="dalle de travers") for m in slab]
        lean4 = (CORPS, penche(4))
        return [
            clip("idle", [F(), F(coeur="tic"), F(), F(coeur="tac")], fps=5),
            clip("walk", [F(dx=-1, moves=lift_back), F(dx=1), F(dx=1),
                          F(dx=-1, moves=lift_front), F(dx=1), F(dx=1)], fps=10, events=[(1, "footstep"), (4, "footstep")]),
            clip("telegraph", [F(moves=bras(-25), crete="mi"), F(moves=bras(-25), crete="mi", coeur="gonfle"),
                               F(moves=bras(-52), crete=1, coeur="chaud"), F(moves=bras(-52, d=(1, 0)), crete=1, coeur="frappe")],
                 durations=crans(2, 0.07, 0.13)),
            clip("attack", [F(moves=hit, crete=1, coeur="frappe", add=eclat((54, 30), 0, 3)),
                            F(moves=hit, crete=1, coeur="chaud", add=eclat((54, 30), 2, 4)),
                            F(moves=bras(36, 11), crete="mi"), F(crete="mi")],
                 durations=[0.04, 0.05, 0.05, 0.06], events=[(0, "fire")]),
            clip("hurt", self.hurt_type(ecaille=(25, 21)), durations=[0.08, 0.14]),
            clip("death", [blanchi(F()), F(moves=bras(0, d=(1, 0))), F(moves=bras(0, d=(1, 0)), **dead),
                           F(moves=[(DALLE + ("crête",), monte(6))], under=ressort_spiral((18, 21), 7, label="ressort sous la dalle"), **dead),
                           F(hide=DALLE, moves=bras(100) + [("crête", tilt)], add=tilted, **dead),
                           F(hide=DALLE, moves=bras(100) + [("crête", tilt), lean4],
                             add=tilted + brin_mou((18, 21), 4, 1) + ecailles([(31, 43), (36, 43)]),
                             **dead)],
                 durations=[0.10, 0.10, 0.18, 0.10, 0.10, 0.12]),
        ]


emit(Ostinet, __name__)
