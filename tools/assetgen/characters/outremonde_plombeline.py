"""Outremonde, les Lacs du dessous (2.241, the diving mount): the Plombeline (60x32, box 36x18), a heavy ray of the deep lakes
under a dome of limestone set with cave pearls: it sinks like lead where the Ondoyelle floats. Two wide pectoral fins of the
water's blue that beat slowly, a short blunt head with a red gill, a tail like a rudder, a coral heart set in the top of its
dome (the Lacs' signal). Wild, it grazes the bottom and butts; tamed (« mount », a swimmer that dives: EnemyMount::dive, its
share of a current 0.25), it keeps its depth with Nova on its back and swims against the strongest currents. Its clips: idle,
walk, run, jump, fall, swim, dive (going down, nose first), telegraph, attack, hurt, death. Its body is drawn for each frame
from its fin beat (a phase) and its bob: the same marks give the x1 and the x4. Drawn by the kit om_kit_racines2, in the
colours of the Lacs (STYLE_LACS, STYLE_LACS2); x4: --scale 4 --out DIR."""
from om_kit_racines2 import *  # noqa: F401,F403

REGION_LACS = "lacs"
TUF_L, TUF, TUF_D, TUF_DD = "#a49d8f", "#969085", "#77726a", "#4b4742"
NACRE_L, NACRE, NACRE_D = "#a39fab", "#9690a2", "#5b586f"
FLESH, FLESH_D, FLESH_DD = "#a89ca0", "#857984", "#574c5b"
FIN, FIN_D, FIN_DD = "#87a0a9", "#627f8c", "#3b5766"
GILL = "#b04a5c"


def corps(phase=0.0, bob=0.0, crete=0.0):
    """Its marks for this fin beat (`phase`), its bob (px) and its lowered brow (`crete`, 0 to 1: it is about to butt),
    back to front."""
    y = 23.0 + bob
    fa = 3.0 * math.sin(phase)              # the near fin's beat
    fb = 2.0 * math.sin(phase + math.pi * 0.6)  # the far fin, out of step
    dome = [(14, y + 2), (15, y - 4), (19, y - 8), (26, y - 10), (33, y - 10), (39, y - 8), (43, y - 4), (44, y + 2)]
    belly = [(44, y + 2), (40, y + 6), (30, y + 7), (19, y + 6), (14, y + 2)]
    brow = mix([(44, y - 4), (49, y - 3), (52, y + 1)], [(44, y - 2), (49, y - 1), (53, y + 2)], crete)
    return [
        Pm(FIN_DD, [(30, y + 1), (24 - fb, y + 6 + fb), (29, y + 7), (36, y + 4)], "nageoire lointaine"),
        Pm(FLESH_D, [(14, y + 1), (8, y - 2), (6, y + 2), (8, y + 5), (14, y + 4)], "queue"),
        Tm(1, FLESH_DD, [(7, y + 1), (12, y + 2)], "gouvernail"),
        Pm(FLESH, belly + [(14, y + 2)], "ventre"),
        Pm(TUF, dome + list(reversed(belly)), "carapace"),
        Tm(1, TUF_L, [(18, y - 5), (24, y - 9), (32, y - 9), (38, y - 7)], "reflet"),
        Tm(1, TUF_DD, [(15, y + 2), (29, y + 4), (43, y + 2)], "bord"),
        Tm(1, TUF_D, [(22, y - 7), (24, y - 2), (22, y + 2)], "strie"),
        Tm(1, TUF_D, [(37, y - 7), (36, y - 2), (38, y + 2)], "strie 2"),
        Em(NACRE, 18, y - 3, 20, y - 1, "perle"),
        Em(NACRE_L, 18, y - 3, 18, y - 3, "perle : éclat"),
        Em(NACRE, 39, y - 4, 41, y - 2, "perle 2"),
        Em(NACRE_D, 31, y - 3, 33, y - 1, "perle 3"),
        Pm(FLESH, [(43, y - 3)] + brow + [(51, y + 4), (46, y + 5), (43, y + 3)], "tête"),
        Tm(1, FLESH_DD, [(47, y + 3), (51, y + 2)], "bouche"),
        Em("#2c1f26", 48, y - 1, 48, y - 1, "oeil"),
        Tm(1, GILL, [(45, y - 1), (45, y + 3)], "ouïe"),
        Pm(FIN, [(28, y + 2), (20 - fa, y + 8 + fa), (27, y + 9), (38, y + 5)], "nageoire"),
        Tm(1, FIN_D, [(23 - fa * 0.6, y + 7 + fa * 0.6), (33, y + 4)], "rayon"),
        Em("#6b1f2a", 26, y - 9, 32, y - 5, "logement du coeur"),
        Em("#ff9a8c", 27, y - 8, 31, y - 6, "coeur"),
        Em("#ffe6df", 28, y - 8, 28, y - 8, "point blanc"),
    ]


def bulles(k):
    """The bubbles it leaves behind (k: 0 to 2, its frame)."""
    return [Em(FIN_D, 5 - k, 19 - 2 * k, 6 - k, 20 - 2 * k, "bulle"), Em(FIN, 9 - k, 15 - 3 * k, 9 - k, 15 - 3 * k, "bulle 2")]


def choc(n):
    """The water its butt throws ahead, `n` pixels out."""
    return [Tm(1, FIN, [(53 + n, 20), (55 + n, 22), (53 + n, 25)], "onde"), Em(FIN_D, 55 + n, 21, 56 + n, 23, "onde 2")]


class Plombeline(Bete):
    ID = "plombeline"
    REGION = REGION_LACS
    W, H = 60, 32
    BOX = (12, 14, 48, 32)               # x 12..48, y 14..32: pivot [30, 32]
    CENTER = (30, 25)
    MARKS = corps()
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def f(self, phase=0.0, bob=0.0, crete=0.0, **kw):
        kw.setdefault("marks", corps(phase, bob, crete))
        return super().f(**kw)

    def rangees(self):
        F = self.f
        P6 = [TAU * k / 6 for k in range(6)]
        idle = [F(phase=p * 0.4, bob=0.5 * math.sin(p), coeur=1 if k == 3 else 0) for k, p in enumerate(P6)]
        walk = [F(phase=p * 0.6, dy=1 if k % 3 == 1 else 0, tilt=2 if k % 2 else -2) for k, p in enumerate(P6)]
        run = [F(phase=p, dy=-1 if k % 2 else 0, tilt=-2) for k, p in enumerate(P6)]
        jump = [F(phase=0.5, tilt=-12), F(phase=1.5, tilt=-6)]
        fall = [F(phase=2.0, tilt=8), F(phase=3.0, tilt=12, dy=1)]
        swim = [F(phase=p, bob=1.0 * math.sin(p), add=bulles(k % 3)) for k, p in enumerate(P6)]
        dive = [F(phase=p * 1.2, tilt=12, dy=-1, add=bulles(k % 3)) for k, p in enumerate(P6)]
        tele = [F(crete=c, coeur=n, dx=-d) for c, n, d in ((0.5, 1, 0), (1, 1, 1), (1, 2, 2), (1, 2, 2))]
        attack = [F(crete=1, coeur=2, dx=2, add=choc(0)), F(crete=1, coeur=1, dx=2, add=choc(1)), F(crete=0.5, dx=1, add=choc(1)), F()]
        hurt = [F(phase=2.0, dx=-2, tilt=-8, coeur="h"), F(phase=2.6, dx=-1)]
        dead = {("carapace", "tête"): TUF_D, ("ventre", "queue"): FLESH_D}
        death = [F(phase=1.0, coeur=1, add=[fente([(26, 16), (29, 19), (27, 22)])]),
                 F(phase=2.0, coeur=-1, dy=1, cols=dead),
                 F(phase=2.5, coeur=-1, dy=2, cols=dead, keep={("nageoire", "nageoire lointaine"): 0.5}),
                 F(phase=2.8, coeur=-2, dy=3, cols=dead, keep={("nageoire", "nageoire lointaine", "queue"): 0.3}),
                 self.vide([eclat(TUF, (20, 30)), eclat(NACRE, (31, 30), 0.4), eclat(TUF_D, (42, 30), -0.2)]),
                 self.vide([eclat(TUF_D, (28, 30), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=8, events=[(0, "footstep")]),
            clip("run", run, fps=12),
            clip("jump", jump, fps=8, loop=False),
            clip("fall", fall, fps=6, loop=True),
            clip("swim", swim, fps=8, loop=True),
            clip("dive", dive, fps=10, loop=True),
            clip("telegraph", tele, durations=[0.08, 0.1, 0.12, 0.16]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "fire")]),
            clip("hurt", hurt, durations=[0.08, 0.14]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Plombeline, __name__)
