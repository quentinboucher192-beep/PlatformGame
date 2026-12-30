"""Outremonde, les Galeries de poussière: Le Tisseur de poussière (112x100, box 64x56), the guardian of the region, a great spider of
silk and dust hanging under the vault of its workshop by two threads: a big spindle of a belly (le fuseau), banded, its windows and
its lavender heart lit from inside like a lantern; a furred ash-grey body; a dark head with two big cold eyes and four small ones,
two pale fangs; eight long legs, the far ones darker, tufts of silk at their joints. Seen from the front (it faces Nova either way).

Hit parts (tools/assetgen/hitparts.py, profile « rig », TAGS of the kit om_kit_galeries): corps, fuseau, tête, pattes, fils; what is
drawn without a part (the silk it spins, the dust, the light of its spindle) is an effect, never a part.

Clips: idle, move, telegraph / attack (a blow of its front legs), telegraph_fils / fils (it plucks its threads: the cage, the rain
of dust), telegraph_fuseau / fuseau (its spindle swells and flares: the thread that sweeps, the descent, the call, the doubles, the
last weft), hurt, death. Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
T1 #ddd6ca 50,0 52,24 [fils]
T1 #ddd6ca 62,0 60,24 [fils]
T1 #b8b0a4 40,0 50,10 [fils : toile]
T1 #b8b0a4 72,0 62,10 [fils : toile]
T2 #2c2834 50,48 30,32 20,60 [patte : loin]
T2 #2c2834 50,54 28,50 22,80 [patte : loin]
T2 #2c2834 62,48 82,32 92,60 [patte : loin]
T2 #2c2834 62,54 84,50 90,80 [patte : loin]
E #625c6a 38,16 74,50 [fuseau]
E #8a8490 42,18 60,30 [fuseau : clair]
T2 #433e4c 40,24 72,24 [fuseau : bande]
T2 #433e4c 39,42 73,42 [fuseau : bande]
E #5a5c8c 42,31 46,37 [fuseau : fenêtre]
E #5a5c8c 66,31 70,37 [fuseau : fenêtre]
E #34345a 49,27 63,41 [logement du coeur]
E #c8d0ff 51,29 61,39 [coeur]
E #eef0ff 52,30 55,33 [point blanc]
E #433e4c 42,46 70,66 [corps]
P #625c6a 44,50 48,47 52,49 56,46 60,49 64,47 68,50 66,54 46,54 [corps : poil]
T1 #9c8c78 47,48 50,47 [corps : poussière]
T1 #9c8c78 61,47 64,48 [corps : poussière]
E #2c2834 46,60 66,76 [tête]
E #c8d0ff 49,64 53,68 [tête : oeil]
E #c8d0ff 59,64 63,68 [tête : oeil]
E #eef0ff 50,65 50,65 [tête : reflet]
E #eef0ff 60,65 60,65 [tête : reflet]
E #8e96d8 54,62 55,63 [tête : petit oeil]
E #8e96d8 57,62 58,63 [tête : petit oeil]
E #8e96d8 52,70 52,70 [tête : petit oeil]
E #8e96d8 60,70 60,70 [tête : petit oeil]
T2 #e6dccb 52,75 50,81 [tête : croc]
T2 #e6dccb 60,75 62,81 [tête : croc]
T3 #625c6a 44,56 24,44 14,74 [patte : près]
T3 #625c6a 44,62 26,66 20,90 [patte : près]
T3 #625c6a 68,56 88,44 98,74 [patte : près]
T3 #625c6a 68,62 86,66 92,90 [patte : près]
T1 #b8b0a4 23,43 25,45 [patte : soie]
T1 #b8b0a4 87,43 89,45 [patte : soie]
T1 #b8b0a4 25,65 27,67 [patte : soie]
T1 #b8b0a4 85,65 87,67 [patte : soie]
"""

TAGS = {"fils": "fils", "patte": "pattes", "fuseau": "fuseau", "logement du coeur": "fuseau", "coeur": "fuseau", "point blanc": "fuseau",
        "corps": "corps", "tête": "tête"}
HANG = (56, 24)
BODY = ("patte", "fuseau", "logement du coeur", "coeur", "point blanc", "corps", "tête")
LEFT = lambda x, y: x < 56  # noqa: E731
RIGHT = lambda x, y: x > 56  # noqa: E731
DUSTY, PALE, SILK, GLOW = "#9c8c78", "#e6dccb", "#f6f2ea", "#c8d0ff"


def jambes(near=0.0, far=0.0, front=0.0):
    """The legs turned at their root: `near` / `far` degrees (positive: raised), `front` the front pair only (the blow)."""
    mv = []
    for sel, deg, roots in ((("patte : près", "patte : soie"), near, ((44, 59), (68, 59))), (("patte : loin",), far, ((50, 51), (62, 51)))):
        if deg:
            mv += [(sel, where(LEFT, turn(roots[0], deg))), (sel, where(RIGHT, turn(roots[1], -deg)))]
    if front:
        mv += [(("patte : près",), where(lambda x, y: x < 56 and y < 70 and x < 46, turn((44, 56), front))),
               (("patte : près",), where(lambda x, y: x > 56 and y < 70 and x > 66, turn((68, 56), -front)))]
    return mv


def suspendu(dy):
    """The whole beast down `dy` pixels on its threads (they stretch)."""
    return [(BODY + ("patte : soie",), move(0, dy)), (("fils",), along((56, 0), HANG, 0, dy))]


def soie(k):
    """Threads spun down from its fangs and legs: `k` strands (effects)."""
    out = []
    for i, x in enumerate((50, 62, 30, 82, 40, 72)[:k]):
        y0 = 82 if i < 2 else 70
        out.append(Tm(1, SILK, [(x, y0), (x + (1 if i % 2 else -1), y0 + 8 + 2 * i)], "soie", bare=True))
    return out


def rayons(k):
    """The light of its spindle flaring: `k` short rays round it (effects)."""
    out = []
    for (x0, y0), (x1, y1) in (((56, 12), (56, 8)), ((34, 33), (30, 33)), ((78, 33), (82, 33)), ((40, 17), (37, 14)), ((72, 17), (75, 14)))[:k]:
        out.append(Tm(1, GLOW, [(x0, y0), (x1, y1)], "lueur", bare=True))
    return out


class TisseurPoussiere(BeteTaguee):
    ID = "tisseur_poussiere"
    REGION = "galeries"
    W, H = 112, 100
    BOX = (24, 34, 88, 90)                 # x 24..88, y 34..90: pivot [56, 90]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    TAGS = TAGS

    def rangees(self):
        F = self.f
        swell = lambda k: [(("fuseau", "logement du coeur", "coeur", "point blanc"), scale((56, 33), 1.0 + 0.05 * k, 1.0 + 0.05 * k))]  # noqa: E731
        lit = {"fuseau : fenêtre": "#8e96d8"}
        idle = [F(), F(moves=suspendu(1) + jambes(2, -2)), F(moves=suspendu(2) + jambes(3, -3), coeur=1), F(moves=suspendu(1) + jambes(1, -1)), F()]
        move_ = [F(moves=suspendu((0, 1, 2, 1)[i % 4]) + jambes(6 * s, -6 * s)) for i, s in enumerate((1, 0.5, -0.5, -1, -0.5, 0.5))]
        tele = [F(moves=jambes(front=-15), coeur=1), F(moves=jambes(front=-30) + suspendu(-1), coeur=1), F(moves=jambes(front=-40) + suspendu(-2), coeur=2),
                F(dx=1, moves=jambes(front=-40) + suspendu(-2), coeur=2)]
        attack = [F(moves=jambes(front=25) + suspendu(3), coeur=2, effets=nuage(DUSTY, (18, 86), 4) + nuage(DUSTY, (94, 86), 4)),
                  F(moves=jambes(front=20) + suspendu(2), coeur=1), F(moves=jambes(front=5) + suspendu(1)), F()]
        tele_fils = [F(moves=jambes(-8, -8), coeur=1), F(moves=jambes(-14, -14) + suspendu(-1), coeur=1, effets=soie(2)),
                     F(moves=jambes(-18, -18) + suspendu(-2), coeur=2, effets=soie(4)), F(dx=1, moves=jambes(-18, -18) + suspendu(-2), coeur=2, effets=soie(4))]
        fils = [F(moves=jambes(6, 6) + suspendu(1), coeur=2, effets=soie(6)), F(moves=jambes(-6, -6), coeur=2, effets=soie(4)),
                F(moves=jambes(6, 6) + suspendu(1), coeur=1, effets=soie(6)), F(moves=jambes(0, 0), coeur=1, effets=soie(2))]
        tele_fus = [F(moves=swell(1), coeur=1, cols=lit), F(moves=swell(2) + suspendu(-1), coeur=1, cols=lit, effets=rayons(2)),
                    F(moves=swell(3) + suspendu(-2), coeur=2, cols=lit, effets=rayons(4)), F(dx=1, moves=swell(3) + suspendu(-2), coeur=2, cols=lit, effets=rayons(5))]
        fuseau = [F(moves=swell(2) + jambes(4, 4), coeur=2, cols=lit, effets=rayons(5)), F(moves=swell(1), coeur=2, cols=lit, effets=rayons(3)),
                  F(moves=swell(2) + jambes(4, 4), coeur=2, cols=lit, effets=rayons(5)), F(coeur=1)]
        hurt = [F(dx=-2, coeur="h", moves=jambes(10, 10), effets=miettes(PALE, [(20, 30), (90, 28), (56, 6)])), F(dx=-1, moves=jambes(4, 4))]
        dull = {"fuseau": "#433e4c", "fuseau : clair": "#625c6a", "corps": "#2c2834", "tête : oeil": "#5a5c8c", "patte : près": "#433e4c",
                "fuseau : fenêtre": "#34345a"}
        curl = lambda k: jambes(22 * k, 22 * k)  # noqa: E731
        drop = lambda k: [(BODY + ("patte : soie",), move(0, 4 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull, moves=curl(0.3)), F(coeur=-1, cols=dull, moves=curl(0.6) + drop(1), keep={"fils": 0.5}),
                 F(coeur=-2, cols=dull, hide="fils", moves=curl(1.0) + drop(2)), F(coeur=-2, cols=dull, hide="fils", moves=curl(1.2) + drop(2.5), keep={"patte": 0.5}),
                 F(coeur=-2, cols=dull, hide="fils", moves=curl(1.2) + drop(2.5), keep={"*": 0.4}, effets=nuage(DUSTY, (56, 86), 8)),
                 F(coeur=-2, cols=dull, hide="fils", moves=curl(1.2) + drop(2.5), keep={"*": 0.15}, effets=nuage(PALE, (40, 90), 5) + nuage(DUSTY, (72, 90), 5)),
                 self.vide(poussiere(DUSTY, [(36, 96), (48, 95), (60, 96), (72, 95)]) + poussiere(SILK, [(42, 94), (66, 94)]))]
        return [
            clip("idle", idle, fps=5),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.16, 0.2, 0.22, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.14, 0.16], events=[(0, "hit")]),
            clip("telegraph_fils", tele_fils, durations=[0.2, 0.22, 0.24, 0.2]),
            clip("fils", fils, durations=[0.2, 0.25, 0.25, 0.3], loop=True),
            clip("telegraph_fuseau", tele_fus, durations=[0.2, 0.24, 0.26, 0.2]),
            clip("fuseau", fuseau, durations=[0.15, 0.2, 0.15, 0.3], loop=True),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.12, 0.14, 0.16, 0.18, 0.2, 0.24, 0.4]),
        ]


emit(TisseurPoussiere, __name__)
