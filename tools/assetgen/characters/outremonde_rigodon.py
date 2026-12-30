"""Outremonde, la Cité des engrenages: the Rigodon (60x36, box 20x14), a spring trap that crawls and counts four notches.

Its fiche: tools/assetgen/characters/atelier_outremonde/cite/fiches/rigodon.md (the drawing below is its « DESSIN » as it is).
Four things, back to front: a round pierced coil that trails behind, ONE high brass hump, a flat steel tongue on the ground and, held
in the air above it by the spring blade, a square shoe of enamel (the open daylight under the shoe and the hole of the coil are never
filled: they keep it from reading as a shoe or a snail). It moves by notches: a pose jumps on a short frame, then it is held.
"""
from om_kit_cite import *  # noqa: F401,F403

DESSIN = """
spire de ressort qui traîne derrière le dos : E #8393a8 2,24 9,31
trou de la spire : EFFACE E 4,26 7,29
mors, une langue d'acier plate qui s'amincit vers l'avant : P #384353 13,35 13,32 29,32 36,34 47,34 47,35
arête du mors : T1 #8393a8 21,32 29,32 36,34 46,34
bosse arrière, un bloc de laiton haut et ramassé, plus raide derrière : P #7d6236 10,35 9,26 12,18 17,16 22,18 24,25 23,35
face éclairée de la bosse : P #a3854b 12,35 11,26 13,19 17,17 17,35
lueur du réverbère sur le bord arrière : T1 #e8b878 10,33 9,26 12,19
ressort, une lame d'acier plate qui sort de la bosse et porte le sabot en l'air : T2 #8393a8 22,20 30,20 36,21 41,24
bord clair du ressort : T1 #a9b6c6 23,19 30,19 36,20
butée avant, un sabot d'émail relevé, 3 px de jour au-dessus de la semelle : P #9d978c 39,28 39,22 44,21 46,28
bord clair de l'émail : T1 #cbc6ba 40,22 44,22
fêlure : px #4a443f 43,24 43,25 44,26
crête couchée, lame 1 : T1 #74459a 16,16 7,20
crête couchée, lame 2 : T1 #4c2a66 13,18 5,25
liseré du cœur, losange du haut : P #4a1060 17,20 19,23 17,26 15,23
cœur, losange du haut : P #ea5cff 18,19 20,22 18,25 16,22
centre du losange du haut : P #fbe6ff 18,21 19,22 18,23 17,22
liseré du cœur, losange du bas : P #4a1060 17,27 19,30 17,33 15,30
cœur, losange du bas : P #ea5cff 18,26 20,29 18,32 16,29
centre du losange du bas : P #fbe6ff 18,28 19,29 18,30 17,29
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 17,16 14,6 ; lame 2 T1 #74459a 14,17 7,9.
"""

SOL, HAUT = 35, 16                     # the ground row of the hump, its top row
HUMP = ("bosse arrière", "face éclairée", "lueur du réverbère")
COIL = ("spire de ressort", "trou de la spire")
TONGUE = ("mors", "arête du mors")
SHOE = ("butée avant", "bord clair de l'émail", "fêlure")
BLADE = ("ressort, une lame", "bord clair du ressort")
HEART = ("liseré du cœur", "cœur", "centre du losange")


def blade_f(h, bx, L, sy, bomb, plat):
    """Where a point of the spring blade goes: its root follows the hump, its end the shoe, a bulge of `bomb` px between them."""
    ay = -h * (SOL - 20) / (SOL - HAUT)                  # how far its root (22, 20) rises with the hump

    def f(q):
        t = min(1.0, max(0.0, (q[0] - 22) / 19.0))
        dev = q[1] - (20 + 4 * t)                        # its own curve round the chord (22, 20) - (41, 24)
        if plat:
            dev = -1.0 if dev < -1.0 else 0.0            # stretched straight: the light edge stays 1 px above
        x = q[0] + (1 - t) * bx + t * L
        y = 20 + 4 * t + dev + (1 - t) * ay + t * sy - bomb * math.sin(math.pi * t)
        return (x, y)
    return f


class Rigodon(Bete):
    ID = "rigodon"
    REGION = "cite"
    W, H = 60, 36
    BOX = (17, 22, 37, 36)              # pivot [27, 36]
    DESSIN = DESSIN

    def __init__(self):
        super().__init__()
        cls = type(self)
        if "_dense" not in cls.__dict__:  # the blade cut every 2 px, so that it can bulge
            cls._dense = True
            cls.MARKS = densifie(cls.MARKS, BLADE, 2.0)

    def p(self, h=0, bx=0, L=0, sy=0, bomb=0, plat=False, lid=False, moves=(), **kw):
        """One frame. h: the hump higher by h px (its foot stays), bx: the hump (and coil, heart, comb) moved forwards, L: the shoe and
        the tongue's tip moved forwards (below 0: back), sy: the shoe lower, bomb: the blade bulges up (below 0: it sags), plat: the blade
        stretched straight; lid: the hump open at its top (the end of the death)."""
        hump = enchaine(etire_haut(SOL, h, HAUT), decale(bx, 0))
        mv = [(HUMP, hump), (COIL, decale(bx, 0)), (TONGUE, selon_x(24, 40, bx, L)), (SHOE, decale(L, sy)),
              (BLADE, blade_f(h, bx, L, sy, bomb, plat)),
              (HEART, decale(bx, -entier(h * (SOL - 25.5) / (SOL - HAUT)))), ("crête", decale(bx, -h))] + list(moves)
        marks = None
        if lid:                         # a slot erased in the top of the hump, right after the hump is drawn
            marks = list(self.MARKS)
            at = next(i for i, m in enumerate(marks) if m.label.startswith("lueur du réverbère")) + 1
            marks.insert(at, Xm([(11, 12), (22, 12), (18, 21), (15, 21)], "fente de la bosse"))
        return self.f(moves=mv, marques=marks, **kw)

    pose = p                            # hurt_type and mort_debut of the kit go through it

    def rangees(self):
        F = self.p
        speed = [Tm(1, LAITON[4], [(1, y), (6, y)], "trait de vitesse", nu=True) for y in (19, 22, 33)]
        tele = [dict(h=2, L=-2, bomb=2), dict(h=2, L=-2, bomb=2, crete="quart"),
                dict(h=4, L=-4, bomb=4, crete="quart", coeur="gonfle"), dict(h=4, L=-4, bomb=4, crete="mi", coeur="gonfle"),
                dict(h=6, L=-6, bomb=8, crete="mi", coeur="gonfle"), dict(h=6, L=-6, bomb=8, crete=1, coeur="chaud"),
                dict(h=8, L=-8, bomb=9, crete=1, coeur="chaud"), dict(h=8, L=-8, bomb=9, crete=1, coeur="frappe", dx=1)]
        shot = dict(h=-4, L=8, sy=5, plat=True)          # the shoe slammed down on the tongue, 8 px in front
        shoe = [m for m in self.MARKS if m.label.startswith(SHOE)]
        lying = piece_a_plat(shoe, (46, 28), 90, (48, 35), "sabot tombé")        # the shoe fallen flat in front
        down = [Tm(2, ACIER[3], [(23, 30), (29, 30), (36, 32), (44, 32)], "lame à terre"),
                Tm(1, ACIER[4], [(23, 29), (29, 29), (36, 31), (44, 31)], "lame à terre, bord clair")]
        dead = dict(dx=1, coeur="eteint")
        return [
            clip("idle", [F(), F(coeur="tic"), F(), F(coeur="tac")], fps=5),
            clip("walk", [F(L=3, plat=True), F(L=3, plat=True), F(L=3, sy=-1, plat=True),
                          F(bx=3, L=3, bomb=2), F(bx=3, L=3, bomb=2), F(bx=2, L=3, bomb=2)], fps=10,
                 events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(**kw) for kw in tele], durations=crans(4, 0.08, 0.32),
                 events=[(0, "sfx:story_tick"), (2, "sfx:story_tick"), (4, "sfx:story_tick"), (6, "sfx:story_tick")]),
            clip("attack", [F(crete=1, coeur="frappe", **shot), F(crete=1, coeur="chaud", dy=-2, add=speed, **shot),
                            F(crete=1, coeur="gonfle", bx=6, **dict(shot, h=-4)), F(crete="mi", bomb=-2)],
                 durations=[0.05, 0.10, 0.12, 0.13], events=[(0, "fire")]),
            clip("hurt", [blanchi(F(dx=-1, moves=[(COIL, decale(1, 0))])),          # the coil stays: 1 empty pixel at the left
                          F(dx=1, crete="mi", add=[ecaille_qui_tombe((49, 26), 0.5)])], durations=[0.08, 0.14]),
            clip("death", self.mort_debut() + [
                F(plat=True, add=ressort_spiral((17, 15), 10, label="spirale qui se déroule"), **dead),       # the blade lets go, the coil springs up
                F(sy=6, bomb=-3, hide=SHOE, add=lying + ressort_spiral((17, 15), 6, label="spirale qui retombe"), **dead),
                F(lid=True, hide=SHOE + BLADE, moves=[("crête", decale(-3, 2))], add=down + lying + brin_mou((16, 20), 7, 1) + ecailles([(1, 35), (5, 35), (38, 29)]), **dead)],
                 durations=[0.10, 0.10, 0.18, 0.10, 0.10, 0.12]),
        ]


emit(Rigodon, __name__)
