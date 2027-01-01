"""Outremonde, les Lacs du dessous (2.248): the Anguillette (40x20, box 24x8), a small blind electric eel. Heading right: a long
thin body of pale grey flesh that undulates, a darker back, a pale belly, the long ribbon of its anal fin under it, a blunt head
with a milky vestigial eye, a row of faint yellow electric spots down its flank and a small cyan heart behind the head. The
charge runs down its spots to its head (« telegraph ») and it spits a spark (« Étincelle »). Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

HEAD, TAIL, MIDY = 33.0, 7.0, 12.0
SPOTS = (13, 17, 21, 25)


def ligne(phase, amp, x0=HEAD, x1=TAIL, n=14, off=0.0, sink=0.0, curl=0.0):
    """The points of the body's centreline from x0 to x1: a wave that grows toward the tail (the head holds its course)."""
    out = []
    for i in range(n + 1):
        x = x0 + (x1 - x0) * i / n
        t = (HEAD - x) / (HEAD - TAIL)
        y = MIDY + amp * math.sin(phase + t * TAU * 0.75) * t ** 0.8 + off + sink + curl * t * t * 6
        out.append((x, y))
    return out


def y_at(x, phase, amp, sink=0.0, curl=0.0):
    t = (HEAD - x) / (HEAD - TAIL)
    return MIDY + amp * math.sin(phase + t * TAU * 0.75) * t ** 0.8 + sink + curl * t * t * 6


def corps(phase=0.0, amp=1.5, sink=0.0, curl=0.0, spots="#9a7a1e", lit=()):
    """The eel at one instant: `lit` the spots already charged (bright)."""
    L = lambda x0, x1, off=0.0, n=14: ligne(phase, amp, x0, x1, n, off, sink, curl)  # noqa: E731
    hy = y_at(HEAD - 2, phase, amp, sink, curl)
    m = [Tm(1, "#627f8c", L(27, 9, 2.0, 10), "nageoire"),
         Tm(3, "#857984", L(31, 10), "corps"), Tm(2, "#857984", L(11, 7, 0.0, 3), "corps : queue"),
         Tm(1, "#574c5b", L(30, 9, -1.0), "corps : dos"), Tm(1, "#a89ca0", L(30, 11, 1.0), "corps : ventre"),
         Pm("#857984", [(28, hy - 2), (33, hy - 2), (36, hy), (35, hy + 1.5), (28, hy + 2)], "tête"), Tm(1, "#574c5b", [(29, hy - 1.5), (34, hy - 1.5)], "tête : dessus"),
         Px("#2f2836", (35, round(hy + 1)), "tête : bouche"), Px("#a39fab", (33, round(hy - 1)), "tête : oeil")]
    for x in SPOTS:
        m.append(Px("#fff27a" if x in lit else spots, (x, round(y_at(x, phase, amp, sink, curl))), "tache"))
    cy = y_at(27, phase, amp, sink, curl)
    m += [Em("#1c5a7e", 26, round(cy) - 1, 28, round(cy) + 1, "logement du coeur"), Px("#7fe8ff", (27, round(cy)), "coeur")]
    return m


def charge(c, r, col="#fff27a", n=5, t=0.0):
    return etincelles(col, c, r, n, t)


class Anguillette(Bete):
    ID = "anguillette"
    REGION = "lacs"
    W, H = 48, 22
    SHIFT = (3, 1)
    BOX = (11, 9, 35, 17)                  # x 11..35, y 9..17: pivot [23, 17] (the drawing moved by SHIFT)
    MARKS = corps()
    COEUR = ("logement du coeur", "coeur", None)
    CENTER = (20, 12)

    def rangees(self):
        F = self.f
        B = lambda *a, **k: corps(*a, **k)  # noqa: E731
        idle = [F(marks=B(p, 2.2), dy=dy) for p, dy in ((0, 0), (1.6, 0), (3.1, 1), (4.7, 1))]
        mv = [F(marks=B(p, 3.0), tilt=2) for p in (0, 1.0, 2.1, 3.1, 4.2, 5.2)]
        mouth = (36, 12)
        tele = [F(marks=B(0.4, 1.8, lit=SPOTS[:1]), coeur=1, add=charge(mouth, 5, "#e8c83a")),
                F(marks=B(0.8, 1.4, lit=SPOTS[:2]), coeur=1, dx=-1, add=charge(mouth, 4, "#fff27a", 4, 0.5)),
                F(marks=B(1.2, 1.0, lit=SPOTS[:3]), coeur=2, dx=-1, add=charge(mouth, 3, "#fffde8")),
                F(marks=B(1.4, 0.8, lit=SPOTS), coeur=2, dx=-2, add=[Em("#fff27a", 35, 11, 37, 13, "charge")])]
        attack = [F(marks=B(2.0, 2.4, lit=SPOTS), coeur=2, dx=1, add=[Em("#fff27a", 35, 10, 38, 13, "éclair"), Px("#fffde8", (36, 11), "éclair")]
                    + charge((37, 12), 3, "#fffde8", 4)),
                  F(marks=B(2.8, 2.4, lit=SPOTS[2:]), coeur=1, add=charge((37, 12), 2, "#e8c83a", 4, 0.5)),
                  F(marks=B(3.6, 2.0))]
        hurt = [F(marks=B(0.5, 3.4), dx=-2, coeur="h", tilt=-8), F(marks=B(1.5, 2.2), dx=-1)]
        dead = "#4a3a10"
        rest = gouttes("#857984", [(14, 17), (24, 17)]) + [eclat("#574c5b", (19, 18))] + gouttes("#9a7a1e", [(29, 17)])
        death = [F(marks=B(0.5, 3.4, lit=SPOTS), coeur="h", dx=-1, tilt=-6),
                 F(marks=B(0.5, 0.6, sink=1, curl=0.5, spots=dead), coeur=-1),
                 F(marks=B(0.5, 0.3, sink=3, curl=0.8, spots=dead), coeur=-2, tilt=10),
                 F(marks=B(0.5, 0.3, sink=4, curl=0.8, spots=dead), coeur=-2, tilt=14, keep={"*": 0.5}),
                 self.vide(rest), self.vide(rest[2:])]
        return [
            clip("idle", idle, fps=7),
            clip("move", mv, fps=12),
            clip("telegraph", tele, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.07, 0.07], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.12, 0.16, 0.24]),
        ]


emit(Anguillette, __name__)
