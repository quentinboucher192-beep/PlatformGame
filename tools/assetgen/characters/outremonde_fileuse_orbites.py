"""Outremonde, l'Archipel des lunes: La Fileuse d'orbites (124x110, box 60x60), the guardian of the region (30 décembre).

A spider of the night between the moons: its abdomen is a little moon of regolith pitted with craters, its head a mask of slate
under a crescent of bone white, six pale eyes; six long legs of night that row in the void. From its spinneret runs a thread of
opal, and three small moons hang round it on threads: it spins them into orbits (the « couronne de lunes »), throws them so
that they bounce from rock to rock, draws the void towards itself (the « puits des marées »), sweeps the room with its thread
(the « fil d'argent »), calls meteors down on locked spots, and lays Lunules. Its comet heart beats under the mask.

    python3 tools/assetgen/characters/outremonde_fileuse_orbites.py              x1: assets/sprites/enemies/fileuse_orbites.png
                                                                                 and assets/animations/fileuse_orbites.json
    python3 tools/assetgen/characters/outremonde_fileuse_orbites.py --scale 4 --out DIR    the x4, never under assets/
"""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
T2 #1f3140 52,58 38,44 24,40 12,46 [patte arrière : haut]
T2 #1f3140 52,64 36,62 22,70 14,84 [patte arrière : milieu]
T2 #1f3140 56,68 46,80 38,92 36,100 [patte arrière : bas]
T1 #86d8d2 34,58 22,22 [fil : gauche]
T1 #86d8d2 56,40 56,10 [fil : haut]
T1 #86d8d2 78,54 92,22 [fil : droite]
E #ddd8c4 16,14 28,26 [lune : gauche]
E #958e7a 22,20 26,24 [lune : gauche, ombre]
E #ddd8c4 50,2 62,14 [lune : haut]
E #958e7a 56,8 60,12 [lune : haut, ombre]
E #ddd8c4 86,14 98,26 [lune : droite]
E #958e7a 92,20 96,24 [lune : droite, ombre]
E #6a6456 18,40 62,84 [abdomen : ombre]
E #958e7a 18,38 62,80 [abdomen]
E #bdb6a0 22,40 46,60 [abdomen : clair]
E #6a6456 28,62 36,68 [cratère]
E #6a6456 44,48 50,53 [cratère : haut]
E #6a6456 46,68 52,73 [cratère : bas]
T1 #86d8d2 22,72 14,80 [filière]
E #30495a 52,46 86,78 [tête : ombre]
E #456575 52,44 86,74 [tête]
E #5e7f8f 56,46 72,58 [tête : clair]
P #f6f3e6 54,48 60,40 70,36 82,38 90,46 82,42 72,41 62,44 [croissant]
E #e4fbf6 72,52 75,55 [oeil : 1]
E #e4fbf6 78,51 81,54 [oeil : 2]
E #e4fbf6 70,58 72,60 [oeil : 3]
E #e4fbf6 76,58 78,60 [oeil : 4]
E #e4fbf6 82,57 84,59 [oeil : 5]
E #e4fbf6 66,54 68,56 [oeil : 6]
E #1f3140 64,62 72,70 [logement du coeur]
E #7fe8ff 65,63 71,69 [coeur]
E #e8fdff 66,64 67,65 [point blanc]
T1 #121d28 76,66 84,66 [bouche]
T2 #30495a 80,64 92,54 104,56 108,66 [patte avant : haut]
T2 #30495a 82,70 96,76 102,88 100,100 [patte avant : milieu]
T2 #30495a 70,74 72,86 66,96 62,102 [patte avant : bas]
"""

HIP = (64, 62)
MOONS = ("lune",)
THREADS = ("fil",)
LEGS_FRONT = ("patte avant",)
LEGS_BACK = ("patte arrière",)
CROWN = MOONS + THREADS
GREY, OPAL, PALE = "#958e7a", "#86d8d2", "#ddd8c4"


def eclats(c, r):
    return etincelles("#86d8d2", c, r, n=10)


class FileuseOrbites(Bete):
    ID = "fileuse_orbites"
    REGION = "archipel"
    W, H = 124, 110
    SHIFT = (4, 5)                         # the drawing moved in its frame: the crown and the legs keep their outline
    BOX = (30, 45, 90, 105)                # x 30..90, y 45..105: pivot [60, 105]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (56, 60)

    def rangees(self):
        F = self.f
        row = lambda k: [(LEGS_FRONT, turn(HIP, 6 * k)), (LEGS_BACK, turn(HIP, -5 * k))]  # noqa: E731
        orb = lambda deg: [(CROWN, turn((56, 60), deg))]  # noqa: E731
        bob = ((0, 0), (0.5, 0), (1, 1), (0.5, 1), (0, 0), (-0.5, -1), (-1, -1), (-0.5, 0))
        idle = [F(moves=row(k) + orb(2 * i), dy=d) for i, (k, d) in enumerate(bob)]
        fly = [F(moves=row(2 * k) + orb(3 * i), dy=d, tilt=4) for i, (k, d) in enumerate(bob)]
        tele = [F(moves=row(-1) + orb(-8), coeur=1, dy=-1), F(moves=row(-2) + orb(-16), coeur=1, dy=-2),
                F(moves=row(-2.5) + orb(-22), coeur=2, dy=-2), F(dx=tremble(3, 4), moves=row(-2.5) + orb(-24), coeur=2, dy=-2)]
        attack = [F(moves=row(2) + orb(30), coeur=2, dx=2), F(moves=row(1.5) + orb(45), coeur=1, dx=1), F(moves=row(0.5) + orb(50))]
        # The thread: the crown drawn in, the spinneret aimed, then the thread taut ahead of it.
        tight = [(CROWN, toward((56, 60), 0.35))]
        tele_fil = [F(moves=row(-1) + tight, coeur=1), F(moves=row(-2) + tight, coeur=1, tilt=-4),
                    F(moves=row(-2) + tight, coeur=2, tilt=-6), F(dx=tremble(3, 4), moves=row(-2) + tight, coeur=2, tilt=-6)]
        fil = [F(moves=row(1) + tight, coeur=2, add=[Tm(1, "#e4fbf6", [(88, 60), (114, 58)], "fil tendu")]),
               F(moves=row(1.5) + tight, coeur=2, add=[Tm(1, "#86d8d2", [(88, 60), (114, 60)], "fil tendu")]),
               F(moves=row(1) + tight, coeur=1)]
        hurt = [F(dx=-2, coeur="h", moves=row(-2) + orb(-10), add=miettes(PALE, [(14, 34), (100, 40)])), F(dx=-1, moves=row(-1))]
        dull = {"abdomen": "#6a6456", "abdomen : clair": "#958e7a", "tête": "#30495a", "tête : clair": "#456575", "croissant": "#bdb6a0",
                "oeil": "#57aeb4", "fil": "#367a88"}
        limp = [(LEGS_FRONT, turn(HIP, 25)), (LEGS_BACK, turn(HIP, -20))]
        fall = [(MOONS, move(0, 30)), (THREADS, scale((56, 60), 1.0, 0.4))]
        death = [F(dx=-2, coeur="h", cols=dull, moves=limp), F(coeur=-1, cols=dull, moves=limp + fall, add=eclats((56, 60), 30)),
                 F(coeur=-2, cols=dull, moves=limp + fall, hide=THREADS, dy=4, add=[fente([(30, 48), (40, 60), (36, 76)])]),
                 F(coeur=-2, cols=dull, moves=limp + fall, hide=THREADS, dy=8, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, moves=limp + fall, hide=THREADS, dy=10, keep={"*": 0.3}),
                 self.vide(poussiere(GREY, [(34, 96), (46, 98), (58, 97), (70, 98)]) + poussiere(OPAL, [(40, 94), (64, 95)]))]
        return [
            clip("idle", idle, fps=8),
            clip("move", fly, fps=10),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.08, 0.14, 0.2], events=[(0, "fire")]),
            clip("telegraph_fil", tele_fil, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("fil", fil, durations=[0.1, 0.1, 0.2], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.12, 0.14, 0.18, 0.2, 0.24, 0.4]),
        ]


emit(FileuseOrbites, __name__)
