"""Outremonde, la Forge noyée (2.242, the lava mount): the Scorielle (62x32, box 36x18), a flat ray of the lava under a
shell of cooled slag: a dome of dark iron cracked with embers, two pairs of paddle fins, a blunt head with a gold eye, an
ember heart set in its shell (the Forge's signal). Wild, it paddles on the lava and spits slag; tamed (« mount », a runner
that floats on lava: EnemyMount::lava), it sails a lava pool with Nova on its back, rides its waves and surfs their
slopes. Its clips: idle, walk, run, jump, fall, float (afloat on lava, still), surf (afloat, moving), telegraph, attack,
hurt, death. Its body is drawn for each frame from its paddle (a phase) and its bob: the same marks give the x1 and the x4.
Drawn by the kit om_kit_racines2, in the colours of the Forge (STYLE_FORGE); x4: --scale 4 --out DIR."""
from om_kit_racines2 import *  # noqa: F401,F403

REGION_FORGE = "forge"
SHELL_L, SHELL, SHELL_D, SHELL_DD = "#5b656e", "#3b4249", "#23282e", "#121417"
SKIN, SKIN_D, SKIN_DD = "#955851", "#6e3a3d", "#45222a"
EMBER, EMBER_D = "#ff7a3a", "#c2481c"
EYE, PUPIL = "#d8b45c", "#0e0b0d"
LAVA = "#ff9a3a"


def corps(phase=0.0, bob=0.0, glow=0.0, crete=0.0):
    """Its marks for this paddle (`phase`), its bob (px, its whole body), its cracks' `glow` (0 dim, 1 bright) and its
    open mouth (`crete`, 0 to 1: it is about to spit), back to front."""
    y = 22.0 + bob
    fa = 2.5 * math.sin(phase)            # the front fins' stroke
    fb = 2.5 * math.sin(phase + math.pi)  # the back fins', half a stroke behind
    shell = [(13, y + 3), (14, y - 3), (18, y - 7), (25, y - 9), (32, y - 9), (38, y - 7), (42, y - 3), (43, y + 3)]
    belly = [(43, y + 3), (38, y + 6), (28, y + 7), (18, y + 6), (13, y + 3)]
    jaw = mix([(48, y + 2), (52, y + 1), (49, y + 4)], [(48, y + 2), (53, y + 3), (48, y + 6)], crete)
    crack = EMBER if glow > 0.5 else EMBER_D
    return [
        Pm(SKIN_D, [(17, y + 4), (12 - fb, y + 8 + fb * 0.4), (15, y + 9), (21, y + 6)], "nageoire arrière"),
        Pm(SKIN_D, [(36, y + 4), (32 - fa, y + 9 + fa * 0.4), (36, y + 10), (41, y + 6)], "nageoire avant"),
        Pm(SKIN, [(13, y + 1), (8, y - 1), (9, y + 3), (13, y + 4)], "queue"),
        Pm(SKIN, belly + [(13, y + 3)], "ventre"),
        Pm(SHELL, shell + list(reversed(belly)), "carapace"),
        Tm(1, SHELL_L, [(17, y - 4), (22, y - 7), (30, y - 8), (36, y - 6)], "reflet"),
        Tm(1, SHELL_DD, [(14, y + 2), (28, y + 4), (42, y + 2)], "bord"),
        Tm(1, crack, [(19, y - 5), (22, y - 2), (21, y + 1)], "fente de braise"),
        Tm(1, crack, [(34, y - 7), (36, y - 3), (39, y - 2)], "fente de braise 2"),
        Pm(SKIN, [(42, y - 3), (47, y - 4), (51, y - 1), (52, y + 1), (48, y + 3), (43, y + 3)], "tête"),
        Pm(SKIN_DD, jaw, "crête : mâchoire"),
        Em(EYE, 46, y - 3, 48, y - 1, "oeil"),
        Em(PUPIL, 47, y - 2, 47, y - 2, "pupille"),
        Em("#5a1a0c", 26, y - 6, 31, y - 2, "logement du coeur"),
        Em(LAVA, 27, y - 5, 30, y - 3, "coeur"),
        Em("#fff2d0", 28, y - 5, 28, y - 5, "point blanc"),
    ]


def scorie(n):
    """The slag it spits, `n` pixels out of its mouth."""
    return [Em(EMBER_D, 52 + n, 22, 54 + n, 24, "scorie"), Em(EMBER, 53 + n, 22, 53 + n, 23, "braise de scorie")]


def remous(k):
    """Its wake on the lava: drops thrown behind it (k: 0 to 2, its frame)."""
    return [Em(EMBER, 6 - k, 27 - k, 7 - k, 28 - k, "remous"), Em(EMBER_D, 9 - 2 * k, 29 - k, 10 - 2 * k, 29 - k, "remous 2")]


class Scorielle(Bete):
    ID = "scorielle"
    REGION = REGION_FORGE
    W, H = 62, 32
    BOX = (10, 14, 46, 32)               # x 10..46, y 14..32: pivot [28, 32]
    CENTER = (28, 26)
    MARKS = corps()
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def f(self, phase=0.0, bob=0.0, glow=0.0, crete=0.0, **kw):
        kw.setdefault("marks", corps(phase, bob, glow, crete))
        return super().f(**kw)

    def rangees(self):
        F = self.f
        P6 = [TAU * k / 6 for k in range(6)]
        idle = [F(phase=p * 0.3, bob=0.5 * math.sin(p), glow=1 if k in (2, 3) else 0, coeur=1 if k == 3 else 0) for k, p in enumerate(P6)]
        walk = [F(phase=p, dy=-1 if k % 3 == 1 else 0) for k, p in enumerate(P6)]
        run = [F(phase=p * 1.0, glow=1, dy=-1 if k % 2 else 0, tilt=-2) for k, p in enumerate(P6)]
        jump = [F(phase=0.5, tilt=-14, glow=1), F(phase=1.5, tilt=-8)]
        fall = [F(phase=2.0, tilt=10), F(phase=3.0, tilt=14, dy=1)]
        floats = [F(phase=p * 0.5, bob=1.0 * math.sin(p), glow=1 if k % 3 == 0 else 0) for k, p in enumerate(P6)]
        surf = [F(phase=p * 1.4, bob=0.5 * math.sin(p), glow=1, tilt=-3, add=remous(k % 3)) for k, p in enumerate(P6)]
        tele = [F(crete=c, coeur=n, glow=1, dx=-d) for c, n, d in ((0.5, 1, 0), (1, 1, 1), (1, 2, 1), (1, 2, 2))]
        attack = [F(crete=1, coeur=2, glow=1, dx=1, add=scorie(1)), F(crete=1, coeur=1, glow=1, dx=1, add=scorie(4)),
                  F(crete=0.5, coeur=1, add=scorie(5)), F()]
        hurt = [F(phase=2.0, dx=-2, tilt=-8, coeur="h", glow=1), F(phase=2.6, dx=-1)]
        dead = {("carapace", "tête"): SHELL_D, ("ventre", "queue"): SKIN_D}
        death = [F(phase=1.0, coeur=1, glow=1, add=[fente([(24, 15), (27, 18), (25, 21)])]),
                 F(phase=2.0, coeur=-1, dy=1, cols=dead),
                 F(phase=2.5, coeur=-1, dy=2, cols=dead, keep={("nageoire avant", "nageoire arrière"): 0.5}),
                 F(phase=2.8, coeur=-2, dy=3, cols=dead, keep={("nageoire avant", "nageoire arrière", "queue"): 0.3}),
                 self.vide([eclat(SHELL, (18, 30)), eclat(EMBER_D, (30, 30), 0.4), eclat(SHELL_D, (40, 30), -0.2)]),
                 self.vide([eclat(SHELL_D, (26, 30), -0.3)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10, events=[(0, "footstep")]),
            clip("run", run, fps=14),
            clip("jump", jump, fps=8, loop=False),
            clip("fall", fall, fps=6, loop=True),
            clip("float", floats, fps=6, loop=True),
            clip("surf", surf, fps=12, loop=True),
            clip("telegraph", tele, durations=[0.08, 0.1, 0.12, 0.16]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "fire")]),
            clip("hurt", hurt, durations=[0.08, 0.14]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Scorielle, __name__)
