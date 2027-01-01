"""Outremonde, les Sables creux (1er janvier, champion): Le Céraste (112x56, box 60x30), the horned viper of the great dunes: a thick
body the colour of the sand coiled in an S on the ground (a back loop behind the front coil), brown diamonds along it, the neck
raised in a second S, a flat triangular head with two small horns over the eyes, a forked red tongue and two white fangs that show
when it opens its mouth, a poison-green heart set in the middle of the coil. It bites by throwing its neck forward, sinks into the
sand (only its back shows) and bursts up under Nova, spits its venom. Drawn by the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T4 #8a4a28 21,54 26,53 32,52 [queue : ombre]
T2 #c9783c 21,53 26,52 32,50 [queue : écailles]
T6 #8a4a28 36,49 39,44 44,40 51,39 57,40 62,45 [boucle : ombre]
T5 #c9783c 37,47 40,43 45,39 51,38 56,39 60,43 [boucle : écailles]
T2 #d98f4c 41,41 45,37 51,36 55,37 [boucle : reflet]
P #8a4a28 41,42 43,40 45,42 43,44 [boucle : tache]
P #8a4a28 55,41 57,39 59,41 57,43 [boucle : tache]
T6 #8a4a28 29,53 38,53 46,53 54,53 60,52 64,50 [corps : ombre]
T6 #d98f4c 29,50 38,49 46,49 54,49 59,48 63,46 [corps : écailles]
T1 #4a2418 33,46 40,45 48,45 55,45 61,43 [corps : pli]
T1 #eaa85e 33,47 40,46 48,46 55,46 60,45 [corps : reflet]
T1 #4a2418 29,55 44,55 60,55 [corps : ventre]
P #8a4a28 34,50 36,48 38,50 36,52 [corps : tache]
T1 #4a2418 36,49 36,51 [corps : tache]
P #8a4a28 42,50 44,48 46,50 44,52 [corps : tache]
P #8a4a28 50,50 52,48 54,50 52,52 [corps : tache]
P #8a4a28 57,49 59,47 61,49 59,51 [corps : tache]
T6 #8a4a28 66,49 67,44 66,40 66,37 69,34 72,33 [cou : ombre]
T5 #d98f4c 64,47 64,43 63,39 64,36 68,33 71,32 [cou : écailles]
T2 #eaa85e 67,46 67,42 66,39 67,36 [cou : gorge]
P #8a4a28 61,41 63,39 65,41 63,43 [cou : tache]
P #4d1f1c 73,34 86,33 85,35 74,35 [gueule]
T2 #8a4a28 76,29 76,25 [corne : loin]
P #c9783c 68,31 72,27 78,27 83,29 88,31 89,33 86,34 74,35 68,35 [tête : crâne]
T1 #eaa85e 71,28 78,28 84,30 [tête : reflet]
P #8a4a28 72,29 75,28 76,30 73,31 [tête : tache]
T1 #4a2418 70,33 75,32 79,31 [tête : bande]
P #d98f4c 69,35 86,34 89,33 86,36 79,38 71,38 [tête : mâchoire]
T1 #eaa85e 72,37 82,36 [tête : mâchoire lèvre]
T1 #b3543a 88,33 92,33 [langue]
T1 #b3543a 92,33 94,32 [langue : fourche]
T1 #b3543a 92,33 94,34 [langue : fourche]
E #4a2418 86,31 86,31 [tête : narine]
E #1a0d16 80,29 81,30 [oeil]
T2 #d98f4c 79,28 80,25 [corne : près]
T1 #f3e7da 80,26 80,24 [corne : pointe]
T1 #f3e7da 84,34 84,37 [crochet]
E #142a10 46,42 54,49 [logement du coeur]
E #9cff5a 47,43 53,48 [coeur]
E #e8ffd0 48,44 49,45 [point blanc]
"""

PIVOT = (56, 56)
BASE = (64, 47)               # where the neck leaves the coil
HINGE = (73, 34)              # the corner of the mouth
HEAD = ("tête", "corne", "oeil", "langue", "crochet", "gueule")
UPPER = ("tête : crâne", "tête : reflet", "tête : tache", "tête : bande", "tête : narine", "oeil", "corne", "langue", "crochet")
JAW = ("tête : mâchoire", "tête : mâchoire lèvre")
FRONT = HEAD + ("cou",)
COIL = ("queue", "boucle", "corps") + HEART
ALL = FRONT + COIL
DUST, SAND, PALE, VENOM, CLEAR = "#d98f4c", "#c9783c", "#eaa85e", "#9cff5a", "#e8ffd0"


def gueule(deg):
    """The mouth opened by `deg` degrees: the head up by half of it, the lower jaw down by all of it (round the corner of the mouth).
    The inside of the mouth follows both: its upper points with the head, its lower ones with the jaw."""
    if not deg:
        return []
    return [(UPPER, turn(HINGE, -deg / 2)), ("gueule", where(lambda x, y: y < 34, turn(HINGE, -deg / 2))),
            (JAW, turn(HINGE, deg)), ("gueule", where(lambda x, y: y >= 34.5, turn(HINGE, deg)))]


def dune(x0=28, x1=92, y=52):
    """The sand heaped where it goes in or comes out: a low mound, its crest lit."""
    return [Em(SAND, x0, y, x1, 56, "dune"), Em(DUST, x0 + 4, y + 1, x1 - 4, 56, "dune"), Tm(1, PALE, [(x0 + 8, y + 1), (x1 - 8, y + 1)], "dune")]


class Ceraste(Bete):
    ID = "ceraste"
    REGION = "sables"
    W, H = 112, 56
    BOX = (26, 26, 86, 56)                 # x 26..86, y 26..56: pivot [56, 56]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        def F(mouth=0, neck=0, **kw):
            """A frame: the mouth opened by `mouth` degrees (fangs shown), the raised neck turned by `neck` degrees round its base
            (positive: forward and down), then the other moves."""
            kw["moves"] = gueule(mouth) + ([(FRONT, turn(BASE, neck))] if neck else []) + kw.get("moves", [])
            if mouth < 12:
                kw["hide"] = tuple(kw.get("hide", ())) + ("crochet",)
            return self.f(**kw)

        tongue_in = ("langue",)
        sway = lambda k: [(FRONT, move(0, k))]  # noqa: E731
        idle = [F(hide=tongue_in), F(neck=-2, hide=tongue_in), F(neck=-3, coeur=1), F(neck=-2), F(neck=1, moves=sway(1), hide=tongue_in), F(hide=tongue_in)]
        # Reptation: the coil rolls in waves from the tail to the neck, its humps lifted in turn.
        wave = lambda ph: [(COIL, lambda q: (q[0], q[1] - 1.6 * max(0.0, math.sin(q[0] / 5.0 - ph)) * (q[0] < 66)))]  # noqa: E731
        walk = [F(neck=2 * math.sin(i * TAU / 6), moves=wave(i * TAU / 6), hide=tongue_in if i % 3 else ()) for i in range(6)]
        # The bite: it draws its neck back, opens, then throws it forward (the neck stretched, the head low).
        tele = [F(neck=-10, hide=tongue_in), F(neck=-18, mouth=10, coeur=1, hide=tongue_in), F(neck=-24, mouth=26, coeur=2, hide=tongue_in),
                F(dx=-1, neck=-26, mouth=30, coeur=2, hide=tongue_in)]
        lunge = lambda k: [(FRONT, along(BASE, (84, 32), 11 * k, 5 * k, 1.4))]  # noqa: E731
        trail = [Tm(1, CLEAR, [(94, 30), (99, 36), (97, 44)], "traînée")]
        attack = [F(mouth=34, neck=6, moves=lunge(1), add=trail, hide=tongue_in), F(dx=1, mouth=14, neck=8, moves=lunge(1), coeur=1, hide=tongue_in),
                  F(mouth=4, neck=4, moves=lunge(0.5), hide=tongue_in), F(neck=1, hide=tongue_in), F()]
        # The dive: it bows to the sand and goes in (only its back shows), then bursts up under Nova in a spray of sand.
        sink = lambda k: [(ALL, move(0, k))]  # noqa: E731
        spray = lambda y0, n: sable([(30 + 9 * i, y0 - (i % 3) * 3 - n) for i in range(7)])  # noqa: E731
        tp = [F(neck=20, hide=tongue_in), F(neck=40, moves=sink(2), coeur=1, hide=tongue_in, add=[nuage(88, 55)]),
              F(neck=55, moves=sink(6), coeur=2, hide=tongue_in, add=dune(60, 96) + [nuage(92, 53, 4)]),
              F(dx=-1, neck=60, moves=sink(10), coeur=2, hide=tongue_in, add=dune(44, 100) + [nuage(94, 52, 5)] + sable([(86, 46), (96, 44), (102, 48)]))]
        plongee = [F(neck=60, moves=sink(8), hide=tongue_in, add=dune(30, 96) + [nuage(30, 54, 4)] + sable([(26, 50), (34, 48)])),
                   self.vide(dune(34, 80) + [nuage(56, 54, 5), nuage(40, 55, 3)] + sable([(44, 48), (52, 46), (62, 47), (70, 49)])),
                   F(neck=-24, mouth=36, moves=sink(-6), coeur=1, add=dune(24, 92) + [nuage(30, 54, 5), nuage(86, 54, 5)] + spray(44, 4)),
                   F(neck=-12, mouth=20, moves=sink(-3), add=dune(30, 86) + spray(48, 0)), F(neck=-4, add=[nuage(34, 55, 4), nuage(80, 55, 4)]), F()]
        # The spit: it rears its head back and opens wide, a drop of venom swells in the mouth, then flies.
        def drop(neck, mouth, r=1):
            c = chain(turn(HINGE, -mouth / 2), turn(BASE, neck))((83, 34))
            x, y = round(c[0]), round(c[1]) + 1
            return [Em(VENOM, x - r, y - r, x + r, y + r, "venin"), Em(CLEAR, x - r + 1, y - r + 1, x - r + 1, y - r + 1, "venin")] if r > 1 else \
                [Em(VENOM, x - 1, y - 1, x, y, "venin")]
        tc = [F(neck=-8, mouth=12, hide=tongue_in), F(neck=-14, mouth=24, coeur=1, hide=tongue_in, add=drop(-14, 24)),
              F(neck=-20, mouth=34, coeur=2, hide=tongue_in, add=drop(-20, 34, 2)), F(dx=-1, neck=-20, mouth=36, coeur=2, hide=tongue_in, add=drop(-20, 36, 2))]
        shot = lambda x, y: [Em(VENOM, x - 3, y - 2, x + 3, y + 2, "venin"), Em(CLEAR, x - 1, y - 1, x + 1, y, "venin"),  # noqa: E731
                             Em(VENOM, x - 8, y, x - 6, y + 1, "venin")]
        crachat = [F(neck=6, mouth=36, hide=tongue_in, add=shot(96, 36)), F(neck=4, mouth=24, coeur=1, hide=tongue_in, add=shot(104, 38)),
                   F(neck=2, mouth=10, hide=tongue_in), F()]
        slump = [(FRONT, chain(turn(BASE, 18), move(0, 2)))]
        recover = [F(moves=slump, coeur=1), F(moves=slump + sway(1), hide=tongue_in), F(neck=-4, moves=slump, hide=tongue_in)]
        ring = lambda r, col=VENOM: Tm(1, col, [(50 + r * math.cos(TAU * i / 16), 46 + r * math.sin(TAU * i / 16)) for i in range(17)], "anneau")  # noqa: E731
        roar = [F(), F(neck=-14, mouth=20, hide=tongue_in), F(neck=-26, mouth=40, coeur=2, add=[ring(10)]), F(neck=-28, mouth=44, coeur=2, add=[ring(15)]),
                F(neck=-18, mouth=30, coeur=1, add=[ring(18, CLEAR)]), F()]
        dull = {"coeur": "#4fa82a"}
        hurt = [F(dx=-2, neck=-6, mouth=16, coeur="h", cols=dull, hide=tongue_in, add=sable([(40, 34), (62, 30), (90, 38)])), F(dx=-1, neck=-3, hide=tongue_in)]
        # Death: it stiffens, the head thrown up, then falls along the sand; the colours of the sand go out into bone, it crumbles.
        dry1 = {"corps : écailles": "#eaa85e", "cou : écailles": "#eaa85e", "tête : crâne": "#d98f4c", "boucle : écailles": "#d98f4c",
                "tête : mâchoire": PALE, "langue": "#7f3527"}
        dry2 = {"queue : écailles": "#b8a5a8", "corps : écailles": "#b8a5a8", "cou : écailles": "#b8a5a8", "tête : crâne": "#b8a5a8",
                "boucle : écailles": "#9a8796", "corps : reflet": "#d3c2c0", "corps : pli": "#3b2033", "boucle : reflet": "#b8a5a8", "tête : reflet": "#d3c2c0",
                "tête : mâchoire": "#d3c2c0", "tête : mâchoire lèvre": "#f3e7da", "cou : gorge": "#d3c2c0", "tête : tache": "#5d4a5e", "corps : ombre": "#5d4a5e", "cou : ombre": "#5d4a5e", "queue : ombre": "#5d4a5e",
                "boucle : ombre": "#3b2033", "corps : tache": "#5d4a5e", "boucle : tache": "#3b2033", "cou : tache": "#5d4a5e",
                "tête : bande": "#5d4a5e", "langue": "#7f3527", "gueule": "#3b2033"}
        fall = lambda deg, dy: [(FRONT, chain(turn(BASE, deg), move(0, dy))), (COIL, scale((46, 56), 1.04, 0.85))]  # noqa: E731
        death = [F(dx=-2, neck=-8, mouth=20, coeur="h", cols=dull, hide=tongue_in),
                 F(neck=-20, mouth=40, coeur=-1, cols=dry1),
                 F(mouth=30, coeur=-1, cols=dry2, moves=fall(40, 2), hide=tongue_in),
                 F(mouth=24, coeur=-2, cols=dry2, moves=fall(62, 4), hide=tongue_in),
                 F(mouth=24, coeur=-2, cols=dry2, moves=fall(64, 5), hide=tongue_in, keep={"*": 0.75}),
                 F(mouth=24, coeur=-2, cols=dry2, moves=fall(64, 5), hide=tongue_in, keep={"*": 0.5}, add=sable([(40, 54), (58, 55), (76, 54)], "#b8a5a8")),
                 F(mouth=24, coeur=-2, cols=dry2, moves=fall(64, 5), hide=tongue_in + ("tête", "corne", "oeil", "gueule", "boucle"), keep={"*": 0.3},
                   add=sable([(36, 55), (48, 54), (62, 55), (80, 55)], "#b8a5a8"))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_plongee", tp, durations=[0.14, 0.15, 0.16, 0.18]),
            clip("plongee", plongee, durations=[0.06, 0.06, 0.05, 0.06, 0.06, 0.06], events=[(2, "hit")]),
            clip("telegraph_crachat", tc, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("crachat", crachat, durations=[0.05, 0.05, 0.05, 0.05], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.14, 0.16, 0.2, 0.3]),
        ]


emit(Ceraste, __name__)
