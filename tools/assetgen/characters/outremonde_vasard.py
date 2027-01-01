"""Outremonde, les Lacs du dessous (2.248, toutes les entités définitives): the Vasard (36x24, box 18x12), a mud larva crawling on
the lake shores: a glistening grey-brown body of four soft segments, a wet sheen on each, stubby dark legs under them, a blunt
head with a round pale-lipped mouth and no eyes, a coral heart under the skin of its back. It sinks into the mud (« teleport_out »)
and comes out elsewhere (« teleport_in »), and spits mud. Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
E #2b1d1a 7,22 29,23 [flaque]
E #4a3228 7,16 13,21 [segment : queue]
E #4a3228 10,14 17,21 [segment : deux]
E #4a3228 14,13 21,21 [segment : trois]
E #4a3228 18,13 26,21 [tête]
E #6e4b36 8,16 11,18 [segment : queue dos]
E #6e4b36 11,14 15,16 [segment : deux dos]
E #6e4b36 15,13 19,15 [segment : trois dos]
E #6e4b36 19,13 24,15 [tête : dos]
T1 #574c5b 9,20 24,20 [ventre]
T1 #2b1d1a 13,15 13,20 [pli]
T1 #2b1d1a 17,14 17,20 [pli]
T1 #2b1d1a 21,14 21,20 [pli]
T1 #2b1d1a 10,21 9,23 [patte]
T1 #2b1d1a 14,21 13,23 [patte]
T1 #2b1d1a 18,21 17,23 [patte]
T1 #2b1d1a 22,21 21,23 [patte]
E #87a0a9 9,16 9,16 [reflet]
E #87a0a9 12,14 12,14 [reflet]
E #e6fbff 19,13 19,13 [reflet]
E #87a0a9 23,14 23,14 [reflet]
E #574c5b 23,15 27,19 [bouche : lèvre]
E #2f2836 24,16 26,18 [bouche]
E #6b1f2a 14,16 16,18 [logement du coeur]
E #ff9a8c 15,17 15,17 [coeur]
"""

BODY = ("patte", "segment", "tête", "ventre", "reflet", "pli", "bouche", "logement du coeur", "coeur")
HEAD = ("tête", "bouche")
MUD, DARK, SHEEN = "#6e4b36", "#4a3228", "#87a0a9"
GROUND = Moitie((0, 22), (36, 22))


class Vasard(Bete):
    ID = "vasard"
    REGION = "lacs"
    W, H = 36, 24
    BOX = (9, 12, 27, 24)                  # x 9..27, y 12..24: pivot [18, 24]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", None)

    def sunk(self, k, w=11, **kw):
        """Sunk k pixels into its puddle: only what is above the mud is drawn."""
        pool = [Em(DARK, 18 - w, 21, 18 + w, 23, "flaque"), Tm(1, SHEEN, [(18 - w + 3, 22), (18 - w // 2, 22)], "flaque : reflet")]
        return over(self.vide(pool), self.f(hide="flaque", moves=[(BODY, move(0, k))], cut=GROUND, **kw))

    def rangees(self):
        F = self.f
        head = lambda dy, dx=0: [(HEAD, move(dx, dy))]  # noqa: E731
        seg = lambda sel, dy: [(sel, move(0, dy))]  # noqa: E731
        idle = [F(), F(moves=head(-1)), F(coeur=1, moves=seg("segment : deux", -1)), F(moves=seg("segment : trois", -1))]
        walk = [F(moves=seg(("segment : queue", "segment : queue dos"), -1)), F(moves=seg(("segment : deux", "segment : deux dos"), -1)),
                F(moves=seg(("segment : trois", "segment : trois dos"), -1) + head(0, 1)), F(moves=head(-1, 1)),
                F(moves=[(BODY, scale((18, 22), 1.06, 0.92))]), F()]
        out = [self.sunk(0, 9, coeur=1), self.sunk(3, 11), self.sunk(6, 12), self.vide([Em(DARK, 8, 21, 28, 23, "flaque"),
                                                                                         Em(SHEEN, 16, 20, 18, 22, "bulle")])]
        in_ = [self.vide([Em(DARK, 8, 21, 28, 23, "flaque"), Em(SHEEN, 20, 20, 22, 22, "bulle")]), self.sunk(6, 12), self.sunk(3, 11, coeur=1),
               F(coeur=1, add=gouttes(MUD, [(6, 15), (29, 14)]))]
        rear = lambda k: [(BODY, along((8, 22), (27, 18), 0, -k, 1.6))]  # noqa: E731
        swell = lambda k: [("bouche : lèvre", scale((25, 17), 1 + 0.08 * k)), ("bouche", scale((25, 17), 1 + 0.2 * k))]  # noqa: E731
        tele = [F(moves=rear(1)), F(coeur=1, moves=rear(2) + swell(0.5)), F(coeur=2, moves=rear(3) + swell(1)), F(dx=-1, coeur=2, moves=rear(3) + swell(1.2))]
        glob = lambda x, y: [Em(DARK, x - 2, y - 2, x + 1, y + 1, "crachat"), Px(MUD, (x - 1, y - 2), "crachat : reflet")]  # noqa: E731
        attack = [F(dx=1, coeur=1, moves=head(0, 1) + swell(0.6), add=glob(31, 16)), F(moves=head(0, 1), add=gouttes(MUD, [(29, 17)])), F()]
        hurt = [F(dx=-1, coeur="h", moves=rear(-1)), F(dx=-1)]
        splat = [Em(DARK, 5, 20, 31, 23, "flaque"), Em(MUD, 10, 20, 20, 21, "flaque : boue"), Tm(1, SHEEN, [(12, 21), (17, 21)], "flaque : reflet")]
        death = [F(dx=-1, coeur="h"), F(coeur=-1, moves=[(BODY, scale((18, 22), 1.1, 0.8))]),
                 F(coeur=-2, moves=[(BODY, scale((18, 22), 1.2, 0.55))], cols={"segment": DARK, "tête : dos": DARK}),
                 self.vide(splat + gouttes(MUD, [(6, 15), (28, 14), (17, 12)])), self.vide(splat + gouttes(MUD, [(4, 18), (30, 18)])), self.vide(splat)]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=9),
            clip("teleport_out", out, durations=[0.06, 0.07, 0.08, 0.1], loop=False),
            clip("teleport_in", in_, durations=[0.08, 0.07, 0.07, 0.1], loop=False),
            clip("telegraph", tele, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.07, 0.07], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.08, 0.1, 0.1, 0.12, 0.16, 0.3], loop=False),
        ]


emit(Vasard, __name__)
