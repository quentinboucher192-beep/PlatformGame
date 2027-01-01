"""Outremonde, les Lacs du dessous (2.248, « toutes les entités définitives »): the Nacrelle (40x32, box 16x12), a moth of nacre flying low
over the lakes: mother-of-pearl wings (a forewing veined and rimmed, a hindwing, the far pair darker, pale iridescent glints), a furry pale
body with ringed abdomen, feathery antennae, no eyes to speak of, a small coral heart in its thorax. It fans nacre shards at Nova; at death
its wings shatter into flakes. Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

F0, F1, F2, F3 = FLESH
N0, N1, N2, N3, N4 = NACRE
DESSIN = """
P #5b586f 19,14 21,4 19,1 16,2 17,15 [aile loin : avant]
P #38364a 17,16 14,10 11,10 12,16 [aile loin : arrière]
P #837f95 16,16 10,9 5,10 4,14 7,18 13,19 [aile : arrière]
T1 #a39fab 15,16 7,12 [aile : arrière veine]
E #c9a8e8 7,14 7,14 [aile : arrière reflet]
E #a89ca0 7,16 17,20 [abdomen]
T1 #857984 10,17 10,19 [abdomen : anneau]
T1 #857984 13,16 13,20 [abdomen : anneau]
T1 #ffe6df 9,17 15,16 [abdomen : poil]
T1 #574c5b 14,20 15,23 [patte]
T1 #574c5b 18,19 19,23 [patte]
E #a89ca0 15,13 22,20 [thorax]
T1 #ffe6df 16,14 20,14 [thorax : poil]
E #857984 20,15 25,19 [tête]
E #cfc6b0 23,16 23,16 [tête : oeil laiteux]
T1 #a89ca0 22,15 25,11 28,8 [antenne]
T1 #857984 24,13 23,11 [antenne : plume]
T1 #857984 26,10 25,8 [antenne : plume]
T1 #857984 25,12 27,12 [antenne : plume]
T1 #857984 27,9 29,10 [antenne : plume]
E #6b1f2a 16,15 19,18 [logement du coeur]
E #ff9a8c 17,16 18,17 [coeur]
P #9690a2 18,14 14,3 10,1 7,2 5,5 6,9 10,13 16,16 [aile : avant]
P #837f95 5,5 7,2 8,3 7,8 10,12 7,10 [aile : avant bord]
T1 #a39fab 17,14 11,3 [aile : avant veine]
T1 #a39fab 16,15 8,5 [aile : avant veine]
T1 #a39fab 9,9 13,6 14,4 [aile : avant veine]
E #e6fbff 12,3 12,3 [aile : reflet]
E #c9a8e8 10,6 10,6 [aile : reflet]
E #ffe6df 14,9 14,9 [aile : reflet]
E #e6fbff 8,8 8,8 [aile : reflet]
"""
ROOT = (18.0, 15.0)
WINGS = ("aile", "aile loin")


def bat(k, s=1.0):
    """The wings folded by `k`: 1 raised (the drawing), 0 flat, negative under the body; `s` their span."""
    return [(WINGS, scale(ROOT, s, k))]


def eclats(k, n=5):
    """The fan of nacre shards thrown forward, `k` its progress."""
    out = []
    for i in range(n):
        a = math.radians(-40 + 20 * i)
        r = 9 + 6 * k
        x, y = ROOT[0] + 4 + r * math.cos(a), ROOT[1] + r * math.sin(a)
        out.append(Pm((N0, ABYSS[0], JELLY[0])[i % 3], [(x, y), (x - 3 * math.cos(a) + math.sin(a), y - 3 * math.sin(a) - math.cos(a)), (x - 2 * math.cos(a), y - 2 * math.sin(a) + 1)], "éclat"))
    return out


class Nacrelle(Bete):
    ID = "nacrelle"
    REGION = "lacs"
    W, H = 40, 32
    SHIFT = (2, 2)                         # the drawing below moved by (2, 2) in its frame
    BOX = (12, 14, 28, 26)                 # x 12..28, y 14..26: pivot [20, 26]
    CENTER = (18, 17)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", None)

    def rangees(self):
        F = self.f
        idle = [F(moves=bat(1)), F(dy=1, moves=bat(0.4)), F(dy=1, moves=bat(-0.5), coeur=1), F(moves=bat(0.2)), F(dy=-1, moves=bat(0.9))]
        move_ = [F(tilt=6, moves=bat(1)), F(tilt=6, dy=1, moves=bat(0.3)), F(tilt=5, dy=1, moves=bat(-0.6)), F(tilt=6, moves=bat(0.1)),
                 F(tilt=6, dy=-1, moves=bat(0.8))]
        shine = {"aile : avant": N0, "aile : avant bord": N1, "aile : reflet": ABYSS[0]}
        glints = lambda r, n, t: etincelles(ABYSS[0], (12, 8), r, n, t)  # noqa: E731
        tele = [F(tilt=-6, moves=bat(1, 1.05)), F(tilt=-10, moves=bat(1.05, 1.1), coeur=1, cols=shine, add=glints(7, 4, 0)),
                F(tilt=-12, moves=bat(1.05, 1.1), coeur=2, cols=shine, add=glints(8, 6, 0.3)),
                F(tilt=-12, dy=1, moves=bat(1.05, 1.1), coeur=2, cols=shine, add=glints(8, 6, 0.6))]
        attack = [F(tilt=10, moves=bat(-0.6), coeur=1, add=eclats(0)), F(tilt=6, moves=bat(0.2), add=eclats(0.5)[1:4]), F(tilt=2, moves=bat(0.8))]
        hurt = [F(dx=-2, tilt=-16, coeur="h", moves=bat(0.3)), F(dx=-1, tilt=-6, moves=bat(0.8))]
        flakes = lambda dy: [Pm(c, [(x, y + dy), (x + 2, y + dy - 1), (x + 1, y + dy + 1)], "paillette") for x, y, c in  # noqa: E731
                             ((10, 6, N1), (22, 3, N0), (6, 12, N2), (26, 8, ABYSS[0]), (14, 2, JELLY[0]))]
        death = [F(coeur="h", tilt=-10, moves=bat(1.1)), F(coeur=-1, tilt=-20, dy=1, moves=bat(1), keep={WINGS: 0.5}, add=flakes(0)),
                 F(coeur=-1, tilt=-40, dy=3, hide=WINGS, add=flakes(4)), F(coeur=-2, tilt=-80, dy=6, hide=WINGS, add=flakes(9)),
                 self.vide([eclat(N1, (12, 29)), eclat(N3, (18, 29), 0.3), eclat(F2, (24, 29), -0.2)] + miettes(N0, [(9, 27), (27, 28)])),
                 self.vide([eclat(N2, (14, 29)), eclat(N1, (22, 29), 0.3)])]
        return [
            clip("idle", idle, fps=12),
            clip("move", move_, fps=14),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.06, 0.07, 0.07], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12]),
            clip("death", death, durations=[0.1, 0.1, 0.12, 0.14, 0.2, 0.3]),
        ]


emit(Nacrelle, __name__)
