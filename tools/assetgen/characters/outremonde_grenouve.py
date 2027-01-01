"""Outremonde, les Lacs du dessous (2.248): the Grenouve (52x24, box 14x12), a blind cave frog, chalk-pale and moist, faint pink veins
under the skin, long folded hind legs, a throat that swells before the sticky tongue lashes out; a coral heart shows through the chest.
No eye: two milky bumps where they were. It hops from shore to shore (« walk »: crouch, leap, in air, land). Drawn by om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

# design coordinates (the frog alone, facing right), moved by SHIFT in its frame
DESSIN = """
P #574c5b 5,21 16,21 17,20 8,20 [patte : pied]
P #2f2836 15,21 18,21 18,20 16,19 [patte : orteils]
P #574c5b 4,19 5,15 8,12 11,11 16,9 20,8 23,9 25,11 25,12 22,14 20,16 20,20 14,20 6,20 [corps]
P #857984 5,16 8,12 11,11 16,9 20,8 23,9 25,11 25,12 22,14 19,14 15,15 10,16 [corps : flanc]
P #a89ca0 7,13 11,11 16,9 20,8 23,9 24,10 20,10 15,11 10,13 [corps : dos]
T1 #ffe6df 8,12 10,11 [corps : reflet de hanche]
T1 #ffe6df 16,9 19,8 21,8 [corps : reflet de tête]
P #857984 3,19 5,15 9,13 13,15 15,18 14,20 5,20 [cuisse]
P #a89ca0 5,16 8,14 11,14 13,16 10,17 6,17 [cuisse : lumière]
T1 #2f2836 7,19 13,19 [cuisse : tibia replié]
T1 #574c5b 9,13 13,15 15,18 [cuisse : pli de la hanche]
T1 #857984 9,20 15,20 [patte : dessus du pied]
T1 #2f2836 19,13 25,12 [bouche]
E #574c5b 19,14 23,16 [gorge : ombre]
E #857984 19,13 22,15 [gorge]
E #9690a2 20,7 21,8 [bosse aveugle]
E #2f2836 24,10 24,10 [narine]
T1 #b04a5c 9,15 11,16 [veine : cuisse]
T1 #b04a5c 13,11 15,12 [veine : flanc]
T2 #857984 19,15 20,19 [bras]
P #574c5b 19,21 23,21 22,20 20,19 [bras : main]
E #6b1f2a 15,15 18,18 [logement du coeur]
E #ff9a8c 16,16 17,17 [coeur]
E #ffe6df 16,16 16,16 [point blanc]
T2 #857984 8,14 3,18 [saut : cuisse tendue]
T2 #574c5b 3,18 0,20 [saut : tibia tendu]
T1 #2f2836 0,20 -3,21 [saut : pied tendu]
"""

LEG = ("patte", "cuisse")
LONG = ("saut : cuisse tendue", "saut : tibia tendu", "saut : pied tendu")
JAW = ("gorge", "bouche", "bras")
HIP = (10.0, 15.0)



class Grenouve(Bete):
    ID = "grenouve"
    REGION = "lacs"
    W, H = 52, 24
    SHIFT = (12, 2)
    BOX = (19, 12, 33, 24)  # x 19..33, y 12..24: pivot [26, 24]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def tongue(self, n, coeur=0, **kw):
        """A frame with the tongue out by n pixels, the jaw dropped."""
        tip = [Tm(2, "#b04a5c", [(24, 12), (24 + n * 0.5, 12 + 0.06 * n), (24 + n, 13)], "langue"),
               Em("#ff9a8c", 23 + n, 11, 26 + n, 14, "langue : bout"), Px("#ffe6df", (24 + n, 12), "langue : reflet")]
        kw.setdefault("moves", [])
        kw["moves"] = kw["moves"] + [(JAW, turn((19, 13), 16))]
        return self.f(hide=LONG, add=tip, coeur=coeur, **kw)

    def rangees(self):
        F = self.f
        rest = dict(hide=LONG)
        breath = lambda k: [("gorge", scale((21, 13), 1 + k, 1 + k))]  # noqa: E731
        idle = [F(**rest), F(moves=breath(0.15), **rest), F(moves=breath(0.25), coeur=1, **rest), F(moves=breath(0.1), **rest)]
        squat = [("*", scale((14, 21), 1.05, 0.85))]
        jump = dict(hide=LEG)
        walk = [F(moves=squat, **rest), F(dy=-2, tilt=-18, **jump), F(dy=-6, tilt=-6, **jump),
                F(dy=-3, tilt=10, moves=[(LONG, turn(HIP, -25))], **jump), F(dx=1, moves=squat, **rest)]
        tele = [F(moves=breath(0.3), coeur=1, **rest), F(moves=breath(0.55) + squat, coeur=1, **rest),
                F(moves=breath(0.8) + squat, coeur=2, **rest), F(dx=-1, moves=breath(0.8) + squat, coeur=2, **rest)]
        attack = [self.tongue(11, coeur=2), self.tongue(9, coeur=1), self.tongue(4), F(**rest)]
        hurt = [F(dx=-2, tilt=-8, coeur="h", **rest), F(dx=-1, **rest)]
        flat = lambda k: [("*", scale((14, 21), 1 + 0.25 * k, 1 - 0.55 * k))]  # noqa: E731
        death = [F(dx=-1, tilt=-10, coeur="h", **rest), F(coeur=-1, moves=flat(0.3), **rest),
                 F(coeur=-1, moves=flat(0.6), keep={("corps", "cuisse", "gorge"): 0.8}, **rest),
                 F(coeur=-2, moves=flat(0.8), keep={"*": 0.55}, **rest),
                 self.vide(gouttes("#857984", [(6, 20), (13, 20), (21, 20)]) + [eclat("#a89ca0", (10, 21)), eclat("#574c5b", (18, 21), 0.3)]
                           + miettes("#6b1f2a", [(16, 21)])),
                 self.vide(gouttes("#574c5b", [(9, 20), (18, 20)]) + [eclat("#857984", (13, 21))])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, durations=[0.12, 0.1, 0.14, 0.1, 0.12], events=[(1, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.11, 0.12, 0.12]),
            clip("attack", attack, durations=[0.06, 0.06, 0.07, 0.06], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.12, 0.14, 0.2, 0.3]),
        ]


emit(Grenouve, __name__)
