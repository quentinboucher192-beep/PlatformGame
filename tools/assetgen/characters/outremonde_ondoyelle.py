"""Outremonde, les Lacs du dessous (2.236, les montures): the Ondoyelle (66x34, box 40x20), a long pale eel of the dark lakes: a body
of pale flesh that ripples, a veil of a fin along its back (the water's blue), a wide head with a red gill, a long fin on its throat
that rises before it strikes, a coral heart on its flank (the Lacs' signal). Wild, it slithers and spits water; tamed (« mount »,
swimmer), it swims fast with Nova on its back. Its clips are those of a swimming mount of the campaign (drake_nageur): idle, walk,
run, jump, fall, swim, telegraph, attack, hurt, death. Its body is drawn for each frame from its ripple (a phase, an amplitude):
the same marks give the x1 and the x4. Drawn by the kit om_kit_racines2, in the colours of the Lacs (STYLE_LACS); x4: --scale 4
--out DIR."""
from om_kit_racines2 import *  # noqa: F401,F403

REGION_LACS = "lacs"
FLESH, FLESH_D, FLESH_DD = "#a89ca0", "#857984", "#574c5b"
FIN, FIN_D = "#87a0a9", "#627f8c"
GILL = "#b04a5c"
X0, X1 = 6, 42  # its tail end, the back of its head
BASE = 24.0     # the line of its spine at rest


def spine(x, phase, amp):
    """The height of its spine at `x`: a ripple that grows toward the tail."""
    k = (X1 - x) / (X1 - X0)
    return BASE + amp * k * math.sin(phase - x * 0.32)


def corps(phase=0.0, amp=2.0, crete=0.0, coeur_dx=0.0):
    """Its marks for this ripple, back to front."""
    xs = list(range(X0, X1 + 1, 4))
    top = [(x, spine(x, phase, amp) - 4 + (2 if x < X0 + 8 else 0)) for x in xs]
    bot = [(x, spine(x, phase, amp) + 4 - (2 if x < X0 + 8 else 0)) for x in xs]
    fin = [(x, spine(x, phase, amp) - 4) for x in xs[1:-1]] + [(x, spine(x, phase, amp) - 8 - 1.5 * math.sin(phase + x * 0.5))
                                                              for x in reversed(xs[1:-1])]
    hy = spine(X1, phase, amp)
    throat_lying = [(46, hy + 4), (40, hy + 6), (44, hy + 5)]
    throat_up = [(46, hy + 4), (42, hy + 10), (45, hy + 7)]
    throat = mix(throat_lying, throat_up, crete)
    cx = 30 + coeur_dx
    cy = spine(cx, phase, amp)
    tail = [(X0, spine(X0, phase, amp) - 1), (X0 - 4, spine(X0, phase, amp) - 4), (X0 - 3, spine(X0, phase, amp) + 3)]
    return [
        Pm(FIN_D, tail, "nageoire de queue"),
        Pm(FIN, fin, "nageoire"),
        Pm(FLESH, top + list(reversed(bot)), "corps"),
        Tm(1, FLESH_D, [(x, spine(x, phase, amp) + 2) for x in xs[1:]], "flanc"),
        Em(FLESH, 39, hy - 5, 51, hy + 4, "tête"),
        Tm(1, FLESH_DD, [(46, hy + 2), (51, hy + 1)], "bouche"),
        Em("#2c1f26", 47, hy - 2, 47, hy - 2, "oeil"),
        Tm(1, GILL, [(42, hy - 3), (42, hy + 2)], "ouïe"),
        Pm(FIN_D, throat, "crête : gorge"),
        Em("#6b1f2a", cx - 2, cy - 2, cx + 2, cy + 2, "logement du coeur"),
        Em("#ff9a8c", cx - 1, cy - 1, cx + 1, cy + 1, "coeur"),
        Em("#ffe6df", cx - 1, cy - 1, cx - 1, cy - 1, "point blanc"),
    ]


def jet(n):
    """The water it spits, `n` pixels out of its mouth."""
    return [Tm(2, FIN, [(51, BASE + 1), (51 + n, BASE + 1)], "jet"), Em("#ffe6df", 50 + n, BASE, 52 + n, BASE + 2, "goutte")]


class Ondoyelle(Bete):
    ID = "ondoyelle"
    REGION = REGION_LACS
    W, H = 66, 34
    BOX = (8, 12, 48, 32)                # x 8..48, y 12..32: pivot [28, 32] (the drawing moved 4 px right: its tail fin)
    SHIFT = (4, 2)
    CENTER = (28, 26)
    MARKS = corps()
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def f(self, phase=0.0, amp=2.0, crete=0.0, **kw):
        kw.setdefault("marks", corps(phase, amp, crete))
        return super().f(**kw)

    def rangees(self):
        F = self.f
        P6 = [TAU * k / 6 for k in range(6)]
        idle = [F(phase=p, amp=1.0, coeur=1 if k == 2 else 0) for k, p in enumerate(P6)]
        walk = [F(phase=p, amp=2.5) for p in P6]
        run = [F(phase=p, amp=3.5, dy=-1 if k % 3 == 1 else 0) for k, p in enumerate(P6)]
        swim = [F(phase=p, amp=3.0, tilt=-3) for p in P6]
        jump = [F(phase=0.5, amp=4.0, tilt=-18), F(phase=1.5, amp=3.0, tilt=-12)]
        fall = [F(phase=2.0, amp=3.0, tilt=14), F(phase=3.0, amp=3.5, tilt=18, dy=1)]
        tele = [F(phase=0.4 * k, amp=1.5, crete=c, coeur=n, dx=-d) for k, (c, n, d) in enumerate(((0.5, 1, 0), (1, 1, 1), (1, 2, 1), (1, 2, 2)))]
        attack = [F(phase=0.0, amp=1.0, crete=1, coeur=2, dx=1, add=jet(3)), F(phase=0.6, amp=1.5, crete=1, coeur=1, dx=1, add=jet(6)),
                  F(phase=1.2, amp=2.0, crete=0.5, coeur=1, add=jet(2)), F()]
        hurt = [F(phase=2.0, amp=4.0, dx=-2, tilt=-8, coeur="h"), F(phase=2.6, amp=2.0, dx=-1)]
        dead = {("corps", "tête"): FLESH_D, "nageoire": FIN_D}
        death = [F(phase=1.0, amp=4.0, coeur=1, add=[fente([(24, 21), (27, 24), (25, 27)])]),
                 F(phase=2.0, amp=2.5, coeur=-1, dy=1, cols=dead),
                 F(phase=2.5, amp=1.0, coeur=-1, dy=2, cols=dead, keep={"nageoire": 0.5}),
                 F(phase=2.8, amp=0.0, coeur=-2, dy=3, cols=dead, keep={("nageoire", "nageoire de queue"): 0.3}),
                 self.vide([eclat(FLESH, (18, 29)), eclat(FIN, (30, 29), 0.4), eclat(FLESH_D, (40, 29), -0.2)]),
                 self.vide([eclat(FLESH, (24, 29), -0.3)])]
        return [
            clip("idle", idle, fps=8),
            clip("walk", walk, fps=10, events=[(0, "footstep")]),
            clip("run", run, fps=14),
            clip("jump", jump, fps=8, loop=False),
            clip("fall", fall, fps=6, loop=True),
            clip("swim", swim, fps=12),
            clip("telegraph", tele, durations=[0.08, 0.1, 0.12, 0.16]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "fire")]),
            clip("hurt", hurt, durations=[0.08, 0.14]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Ondoyelle, __name__)
