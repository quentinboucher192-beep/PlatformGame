"""Outremonde, les Galeries de poussière: La Cocondre (34x26, box 20x14), a sack of silk stuffed with dust that crawls on its threads:
pale linen strands round a grey-beige belly of dust, a dark face with two pale eyes and a round mouth, a lavender heart seen through
the silk. It spits a lump of dust that sticks (an arc). Brought down, it leaves a cocoon (the engine's « egg », its clip `egg`: the
cocoon whole, then cracking, then lit from inside): broken in time, that is its end; else a Fileuse comes out. Drawn by the kit
om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
T1 #b8b0a4 8,19 6,21 [patte]
T1 #b8b0a4 12,20 11,21 [patte]
T1 #b8b0a4 17,20 17,21 [patte]
T1 #b8b0a4 22,18 24,21 [patte]
P #ddd6ca 6,12 9,8 15,6 21,8 25,12 24,18 18,20 10,20 6,17 [sac]
E #9c8c78 9,12 20,18 [sac : poussière]
T1 #b8b0a4 9,9 12,19 [sac : fil]
T1 #b8b0a4 15,7 16,19 [sac : fil]
T1 #b8b0a4 20,9 20,18 [sac : fil]
T1 #f6f2ea 11,8 14,7 [sac : reflet]
E #7a6c5c 11,13 14,16 [logement du coeur]
E #c8d0ff 12,14 13,15 [coeur]
E #eef0ff 12,14 12,14 [point blanc]
P #4e4540 20,13 23,11 26,13 27,16 25,18 21,17 [tête]
E #eef0ff 23,13 23,13 [oeil]
E #eef0ff 25,13 25,13 [oeil]
E #8e96d8 24,12 24,12 [oeil]
T1 #b8b0a4 26,17 28,18 [bouche]
T1 #b8b0a4 24,18 25,19 [bouche]
T1 #f6f2ea 12,7 10,3 13,1 [sac : brin]
T1 #ddd6ca 17,6 18,2 [sac : brin]
"""

COCON = """
E #b8b0a4 9,9 21,22 [cocon : ombre]
E #ddd6ca 9,8 20,21 [cocon]
T1 #b8b0a4 10,11 19,13 [cocon : fil]
T1 #b8b0a4 9,15 20,17 [cocon : fil]
T1 #b8b0a4 11,19 18,20 [cocon : fil]
T1 #f6f2ea 12,9 15,9 [cocon : reflet]
"""

FEET = (15, 21)
BODY = ("sac", "logement du coeur", "coeur", "point blanc", "tête", "oeil", "bouche")
DUSTY, PALE, SILK = "#9c8c78", "#e6dccb", "#ddd6ca"


def motte(k):
    """The lump of dust leaving its mouth."""
    return [Em(DUSTY, 26 + k, 14 - k, 28 + k, 16 - k, "motte"), Em(PALE, 26 + k, 14 - k, 26 + k, 14 - k, "motte")]


class Cocondre(Bete):
    ID = "cocondre"
    REGION = "galeries"
    W, H = 34, 26
    SHIFT = (1, 4)
    BOX = (6, 12, 26, 26)                  # x 6..26, y 12..26: pivot [16, 26]
    MARKS = lis(DESSIN)
    EGG = lis(COCON)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def oeuf(self, k):
        """The cocoon, cracked `k` 0 .. 4: whole, two cracks, four, lit from inside, splitting open."""
        cracks = [[(13, 10), (12, 13), (14, 15)], [(18, 12), (17, 15), (18, 18)], [(11, 16), (13, 19)], [(16, 9), (15, 12)]]
        add = [fente(c, "#4e4540") for c in cracks[:min(k * 2, 4)]]
        cols = {"cocon": "#e6dccb"} if k >= 3 else None
        if k >= 3:
            add += [Em("#c8d0ff", 14, 13, 16, 16, "lueur"), Em("#eef0ff", 14, 14, 14, 14, "lueur")]
        dx = tremble(k, 5) if k >= 2 else 0
        return self.f(dx=dx, marks=self.EGG, heart=None, cols=cols, add=add, keep={"cocon": 0.8} if k >= 4 else None)

    def rangees(self):
        F = self.f
        squish = lambda sx, sy: [(BODY, scale(FEET, sx, sy))]  # noqa: E731
        legs = lambda k: [(("patte",), move(k, 0))]  # noqa: E731
        idle = [F(), F(moves=squish(1.03, 0.97)), F(moves=squish(1.05, 0.95), coeur=1), F(moves=squish(1.02, 0.98)), F()]
        walk = [F(moves=squish((1.06, 1.0, 0.96, 1.0)[i], (0.94, 1.0, 1.04, 1.0)[i]) + legs((1, 0, -1, 0)[i])) for i in range(4)]
        tele = [F(moves=squish(1.06, 0.92), coeur=1), F(moves=squish(1.1, 0.88), coeur=1), F(moves=squish(1.12, 0.86), coeur=2),
                F(dx=tremble(3, 4), moves=squish(1.12, 0.86), coeur=2)]
        attack = [F(moves=squish(0.92, 1.08), coeur=2, add=motte(0)), F(moves=squish(0.96, 1.04), coeur=1, add=motte(1)), F(), F()]
        hurt = [F(dx=-2, coeur="h", moves=squish(1.06, 0.94), add=miettes(PALE, [(4, 8), (7, 5)])), F(dx=-1)]
        dull = {"sac": "#b8b0a4", "sac : poussière": "#7a6c5c", "tête": "#2c2834", "oeil": "#5a5c8c"}
        sag = lambda k: [(BODY + ("sac : fil", "sac : reflet", "sac : poussière"), scale(FEET, 1.0 + 0.08 * k, 1.0 - 0.2 * k))]  # noqa: E731
        death = [F(dx=-1, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=sag(1)), F(coeur=-2, cols=dull, moves=sag(2), keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, moves=sag(3), keep={"*": 0.35}),
                 self.vide(poussiere(DUSTY, [(9, 21), (15, 20), (21, 21)]) + poussiere(SILK, [(12, 19), (18, 21)]))]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.16, 0.18, 0.2, 0.16]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.14], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
            clip("egg", [self.oeuf(k) for k in range(5)], fps=1, loop=False),
        ]


emit(Cocondre, __name__)
