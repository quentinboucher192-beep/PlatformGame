"""Outremonde, les Lacs du dessous (2.248): the Lampriole (48x22, box 22x8), a blind lamprey of the underground lakes. Heading
right: an eel-like body of grey violet flesh (nacre), a darker back, a pale belly, two low dorsal fins running into a small tail,
a row of round gill pores behind the head, no eye, and at its front the round sucking disc ringed with glassy teeth: shut
it is a blunt lipped snout, open it flares into a funnel of teeth. A small coral heart behind the gills. It opens its sucker
(« telegraph ») and lunges to latch on (« Ventouse »). Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

HEAD, TAIL, MIDY = 31.0, 9.0, 12.0


def y_at(x, phase, amp, sink=0.0, curl=0.0):
    t = min(1.0, max(0.0, (HEAD - x) / (HEAD - TAIL)))
    return MIDY + amp * math.sin(phase + t * TAU * 0.7) * t ** 0.9 + sink + curl * t * t * 6


def ligne(phase, amp, x0, x1, n=12, off=0.0, sink=0.0, curl=0.0):
    return [(x0 + (x1 - x0) * i / n, y_at(x0 + (x1 - x0) * i / n, phase, amp, sink, curl) + off) for i in range(n + 1)]


def disque(k, hy, x=32.0):
    """The oral disc: k = 0 shut (a lipped snout seen edge on), 1 wide open (a funnel of teeth turned toward Nova)."""
    if k <= 0:
        return [Em("#a39fab", x - 1, hy - 1.5, x + 2, hy + 1.5, "ventouse"),
                Px("#2c1f26", (round(x + 2), round(hy)), "ventouse : lèvre", bare=True)]
    r = 2 + 2.2 * k
    out = [Em("#a39fab", x, hy - r, x + 2 + 2 * k, hy + r, "ventouse"),
           Em("#2c1f26", x + 1 + k, hy - r + 1.5, x + 2 + 2 * k, hy + r - 1.5, "ventouse : gorge")]
    n = 6 if k > 0.6 else 4
    for i in range(n):
        a = TAU * (i + 0.5) / n
        out.append(Px("#e6fbff", (round(x + 1.5 + k + 0.9 * k * math.cos(a)), round(hy + (r - 1) * math.sin(a))), "ventouse : dent", bare=True))
    return out


def corps(phase=0.0, amp=1.5, sink=0.0, curl=0.0, k=0.0, pores="#2c1f26"):
    L = lambda x0, x1, off=0.0, n=12: ligne(phase, amp, x0, x1, n, off, sink, curl)  # noqa: E731
    hy = y_at(HEAD - 1, phase, amp, sink, curl)
    m = [Tm(2, "#5b586f", L(22, 9, -1.5, 8), "dorsale"), Tm(2, "#5b586f", L(11, 6, 0.0, 3), "queue"),
         Tm(3, "#837f95", L(31, 10), "corps"),
         Tm(1, "#5b586f", L(30, 11, -1.0), "corps : dos"), Tm(1, "#a39fab", L(29, 12, 1.0), "corps : ventre"),
         Pm("#837f95", [(25, hy - 1.5), (29, hy - 2), (32, hy - 1.5), (32, hy + 1.5), (29, hy + 2), (25, hy + 2)], "tête"),
         Tm(1, "#5b586f", [(25, hy - 1), (31, hy - 1.5)], "tête : dessus")]
    m += disque(k, hy)
    for i in range(5):
        x = 25 - 2 * i
        m.append(Px(pores, (round(x), round(y_at(x, phase, amp, sink, curl))), "pore", bare=True))
    cy = y_at(14.5, phase, amp, sink, curl)
    m += [Em("#5e1f33", 13, round(cy) - 1, 15, round(cy) + 1, "logement du coeur"), Px("#ff9a8c", (14, round(cy)), "coeur")]
    return m


class Lampriole(Bete):
    ID = "lampriole"
    REGION = "lacs"
    W, H = 48, 22
    SHIFT = (3, 1)
    BOX = (12, 9, 34, 17)                  # x 12..34, y 9..17: pivot [23, 17] (the drawing moved by SHIFT)
    MARKS = corps()
    COEUR = ("logement du coeur", "coeur", None)
    CENTER = (23, 12)

    def rangees(self):
        F = self.f
        B = corps
        idle = [F(marks=B(p, 1.8), dy=dy) for p, dy in ((0, 0), (1.6, 0), (3.1, 1), (4.7, 1))]
        mv = [F(marks=B(p, 2.6), tilt=2) for p in (0, 1.0, 2.1, 3.1, 4.2, 5.2)]
        tele = [F(marks=B(0.4, 1.6, k=0.3), coeur=1, dx=-1), F(marks=B(0.8, 2.0, k=0.6, curl=-0.2), coeur=1, dx=-2),
                F(marks=B(1.2, 2.4, k=1.0, curl=-0.3), coeur=2, dx=-3), F(marks=B(1.3, 2.4, k=1.0, curl=-0.3), coeur=2, dx=-2)]
        attack = [F(marks=B(2.0, 1.0, k=1.0), coeur=2, dx=3), F(marks=B(2.6, 0.8, k=0.6), coeur=1, dx=4, add=bulles([(41, 6)])),
                  F(marks=B(3.2, 1.6, k=0.2), dx=2), F(marks=B(3.8, 1.8), dx=1)]
        hurt = [F(marks=B(0.5, 3.0, k=0.5), dx=-2, coeur="h", tilt=-8), F(marks=B(1.5, 2.0), dx=-1)]
        rest = gouttes("#837f95", [(16, 18), (27, 18)]) + [eclat("#5b586f", (22, 19)), eclat("#e6fbff", (31, 19))]
        death = [F(marks=B(0.5, 3.2, k=0.6), coeur="h", dx=-1, tilt=-6),
                 F(marks=B(0.5, 0.6, sink=1, curl=0.5, k=0.3), coeur=-1),
                 F(marks=B(0.5, 0.3, sink=3, curl=0.8, pores="#38364a"), coeur=-2, tilt=10),
                 F(marks=B(0.5, 0.3, sink=4, curl=0.8, pores="#38364a"), coeur=-2, tilt=14, keep={"*": 0.5}),
                 self.vide(rest), self.vide(rest[2:])]
        return [
            clip("idle", idle, fps=6),
            clip("move", mv, fps=11),
            clip("telegraph", tele, durations=[0.11, 0.12, 0.13, 0.14]),
            clip("attack", attack, durations=[0.06, 0.07, 0.08, 0.09], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.12, 0.16, 0.24]),
        ]


emit(Lampriole, __name__)
