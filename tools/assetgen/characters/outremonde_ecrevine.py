"""Outremonde, les Lacs du dessous (2.248, « toutes les entités définitives »): the Écrevine (52x26, box 20x12), a pale cave crayfish,
white-pink and half translucent: a fan tail, a segmented abdomen, a smooth carapace with its groove, a pointed rostrum and no eyes, two
pincers held raised forward (they stop blows from the front), two long antennae swept back, four thin legs, a small coral heart seen
through its shell. Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

F0, F1, F2, F3 = FLESH
PALE = CORAL[0]
DESSIN = """
T1 #857984 26,10 29,5 30,1 24,-1 12,0 [antenne : longue]
T1 #574c5b 26,11 32,9 36,5 [antenne : courte]
T2 #574c5b 21,13 25,11 28,10 [pince loin : bras]
E #574c5b 28,8 32,12 [pince loin : paume]
P #574c5b 31,8 36,8 36,9 32,10 [pince loin : doigt]
P #574c5b 31,11 36,10 35,12 32,12 [pince loin : pouce]
T1 #574c5b 14,15 13,19 [patte : 1]
T1 #574c5b 17,15 17,19 [patte : 2]
T1 #857984 19,15 20,19 [patte : 3]
T1 #857984 21,14 23,19 [patte : 4]
P #a89ca0 2,11 6,10 8,12 6,16 2,16 [queue : éventail]
T1 #857984 3,13 7,13 [queue : nervure]
T1 #ffe6df 3,11 6,11 [queue : reflet]
P #a89ca0 7,11 10,9 16,8 17,15 8,15 [abdomen]
T1 #ffe6df 9,10 15,9 [abdomen : reflet]
T1 #857984 10,10 10,14 [abdomen : anneau]
T1 #857984 13,9 13,14 [abdomen : anneau]
T1 #574c5b 8,15 16,15 [abdomen : dessous]
E #a89ca0 15,8 24,15 [carapace]
T1 #ffe6df 17,9 22,9 [carapace : reflet]
T1 #857984 20,10 19,13 [carapace : sillon]
T1 #574c5b 16,15 23,14 [carapace : dessous]
P #a89ca0 23,10 28,11 23,13 [rostre]
E #6b1f2a 17,11 19,13 [logement du coeur]
E #ff9a8c 18,12 18,12 [coeur]
T3 #2f2836 23,12 25,9 29,5 [pince : liseré]
T2 #a89ca0 22,13 25,9 29,5 [pince : bras]
E #2f2836 28,1 35,8 [pince : liseré]
P #2f2836 33,1 39,1 39,4 38,7 33,8 [pince : liseré]
E #a89ca0 29,2 34,7 [pince : paume]
T1 #574c5b 30,7 33,7 [pince : dessous]
T1 #ffe6df 30,3 33,3 [pince : reflet]
P #a89ca0 33,2 38,2 38,3 34,4 [pince : doigt]
P #a89ca0 33,5 38,5 37,6 34,7 [pince : pouce]
T1 #2f2836 34,4 38,4 [pince : doigt fente]
"""
HINGE, SHOULDER, TAIL = (33, 3), (22, 13), (8, 13)
CLAWS = ("pince", "pince loin")
FINGERS = ("pince : doigt",)
LEGS = ("patte",)


class Ecrevine(Bete):
    ID = "ecrevine"
    REGION = "lacs"
    W, H = 52, 26
    SHIFT = (6, 6)                         # the drawing below moved by (6, 6) in its frame
    BOX = (12, 14, 32, 26)                 # x 12..32, y 14..26: pivot [22, 26]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", None)

    def rangees(self):
        F = self.f
        ant = lambda k: [(("antenne",), where(lambda x, y: y < 5, move(k, 0)))]  # noqa: E731
        claw = lambda deg, fin=0: [(CLAWS, turn(SHOULDER, deg)), (FINGERS, turn(turn(SHOULDER, deg)(HINGE), -fin))]  # noqa: E731
        tail = lambda deg: [(("queue",), turn(TAIL, deg))]  # noqa: E731
        legs = lambda a: [(("patte : 1", "patte : 3"), where(lambda x, y: y > 17, move(a, 0))), (("patte : 2", "patte : 4"), where(lambda x, y: y > 17, move(-a, 0)))]  # noqa: E731
        idle = [F(), F(moves=ant(1)), F(moves=ant(2) + claw(-4), coeur=1), F(moves=ant(1) + tail(-6)), F(moves=claw(-2))]
        walk = [F(moves=legs(1)), F(dy=-1, moves=legs(0) + ant(1)), F(moves=legs(-1)), F(dy=-1, moves=legs(0) + ant(-1))]
        tele = [F(moves=claw(-8, 12)), F(moves=claw(-14, 24) + tail(-8), coeur=1), F(moves=claw(-18, 34) + tail(-12), coeur=2),
                F(dx=-1, moves=claw(-18, 36) + tail(-12), coeur=2)]
        attack = [F(dx=2, moves=claw(6, 30) + tail(10), coeur=1), F(dx=2, moves=claw(10, -6) + tail(14), add=[Tm(1, PALE, [(39, 1), (39, 8)], "traînée")]),
                  F(dx=1, moves=claw(4)), F()]
        hurt = [F(dx=-2, tilt=-8, coeur="h", moves=claw(-10, 10)), F(dx=-1)]
        flip = [(("*",), chain(scale((15, 13), 1, -1), move(0, -5)))]
        death = [F(dx=-1, coeur="h", moves=claw(-10, 20)), F(coeur=-1, tilt=-20, moves=claw(10)),
                 F(coeur=-1, moves=flip), F(coeur=-2, moves=flip + legs(1), cols={"*": F1}),
                 F(coeur=-2, moves=flip, cols={"*": F2}, keep={"*": 0.5}),
                 self.vide([eclat(F1, (10, 19)), eclat(F2, (20, 19), 0.3)] + gouttes(CORAL[2], [(15, 18)]))]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.1, 0.11, 0.12, 0.12]),
            clip("attack", attack, durations=[0.05, 0.06, 0.07, 0.07], events=[(1, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12]),
            clip("death", death, durations=[0.1, 0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Ecrevine, __name__)
