"""Outremonde, l'Archipel des lunes (seconde vague) : l'Astroche (64x40, box 26x18), un scarabée dont la carapace est un petit
cratère. Le dôme de régolithe ourlé de clair, creusé au sommet d'un cratère sombre plein de poussière ; la tête de nuit
armée d'une corne basse, un œil noir ; six pattes de nuit. Le cœur de comète luit sous le bord de la carapace. Il gratte le
sol et baisse la corne avant de charger, ou cabre son dos et crache en cloche la poussière de son cratère. Kit
om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
T1 #30495a 22,32 17,35 16,40 [pattes : 1]
T1 #30495a 29,33 28,37 26,40 [pattes : 2]
T1 #30495a 35,33 37,37 38,40 [pattes : 3]
T1 #456575 25,33 21,36 21,40 [pattes : 4]
T1 #456575 32,33 32,37 32,40 [pattes : 5]
T1 #456575 38,32 42,36 44,40 [pattes : 6]
E #30495a 38,25 49,35 [tete : ombre]
E #456575 38,24 49,34 [tete]
E #5e7f8f 40,25 47,29 [tete : reflet]
E #0c1218 44,27 46,29 [tete : oeil]
Px #f6f3e6 45,27 [tete : lueur]
P #30495a 47,31 53,28 55,29 49,34 [tete : corne]
T1 #5e7f8f 48,30 53,28 [tete : corne clair]
E #6a6456 18,22 42,36 [carapace : ombre]
E #958e7a 18,21 42,34 [carapace]
E #bdb6a0 20,21 38,29 [carapace : bord]
E #ddd8c4 22,21 30,24 [carapace : clair]
E #6a6456 23,23 35,29 [carapace : cratère]
E #3f3a33 24,25 34,29 [carapace : fond]
E #958e7a 26,26 30,28 [carapace : poussière]
T1 #6a6456 19,33 41,33 [carapace : ourlet]
E #1f3140 27,29 33,35 [logement du coeur]
E #7fe8ff 28,30 32,34 [coeur]
E #e8fdff 29,31 29,31 [point blanc]
"""

SOL = 40
PATTES_A = ("pattes : 1", "pattes : 3", "pattes : 5")
PATTES_B = ("pattes : 2", "pattes : 4", "pattes : 6")
DOS = ("carapace", "logement du coeur", "coeur", "point blanc")
TETE = ("tete",)


class Astroche(Lunaire):
    ID = "astroche"
    W, H = 64, 40
    BOX = (19, 22, 45, 40)          # pivot [32, 40]
    SOL = SOL
    MARKS = lis(DESSIN)
    CORPS = DOS + TETE

    def rangees(self):
        def marche(k):
            a = PATTES_A if k < 3 else PATTES_B
            lev = k % 3 == 1
            return dict(dx=(0, 1, 1, 0, -1, -1)[k], moves=[(a, move(1, -1 if lev else 0)), (DOS + TETE, move(0, -1 if lev else 0)),
                                                          (TETE, move(0, (0, 0, 1, 0, 0, 1)[k]))])

        def armer(t):
            # tête basse, corne en avant, il gratte le sol derrière lui
            add = [nuage(14 - round(3 * t), SOL, 2 + round(t)), Em(REGOLITHE[1], 10 - round(3 * t), SOL - 4, 11 - round(3 * t), SOL - 3, "miette")] if t >= 0.5 else []
            return dict(dx=-round(2 * t), tilt=6 * t, moves=[(TETE, chain(turn((40, 32), 14 * t), move(0, round(t)))),
                                                             ((PATTES_A if int(t * 4) % 2 else PATTES_B), move(-1, 0))], add=add)

        def frapper(t):
            # la charge : lancé vers l'avant, une traînée de poussière derrière lui
            dx = {0.0: 4, 0.25: 5, 0.5: 5, 0.75: 2, 1.0: 0}[t]
            add = []
            if t < 0.75:
                add = [nuage(14, SOL, 3), nuage(8, SOL - 1, 2, REGOLITHE[1]),
                       Tm(1, REGOLITHE[1], [(14, 28), (8, 28)], "traînée"), Tm(1, REGOLITHE[1], [(12, 32), (5, 32)], "traînée")]
            if t == 0.25:
                add += etincelles(OPALE[1], (50, 31), 3, 5)
            return dict(dx=dx, tilt={0.0: 8, 0.25: 10, 0.5: 6, 0.75: 2, 1.0: 0}[t],
                        moves=[(TETE, turn((40, 32), {0.0: 14, 0.25: 16, 0.5: 10, 0.75: 4, 1.0: 0}[t])),
                               (PATTES_A, move(-2 if t < 0.75 else 0, 0)), (PATTES_B, move(2 if t < 0.75 else 0, -1 if t < 0.75 else 0))], add=add)

        def armer_tir(t):
            # il cabre son dos, le cratère se tourne vers le ciel et se remplit d'une poussière claire
            return dict(dx=-round(t), tilt=-10 * t, moves=[(DOS, chain(turn((32, 34), -8 * t), move(0, -round(2 * t))))],
                        cols={"carapace : poussière": REGOLITHE[0], "carapace : fond": REGOLITHE[3]} if t >= 0.5 else {},
                        add=[Em(REGOLITHE[1], 27, 20 - round(3 * t), 30, 22 - round(3 * t), "poussière")] if t >= 0.75 else [])

        def tir(t):
            add = []
            if t < 1:
                # la gerbe monte du cratère et part en cloche vers l'avant
                path = [(30, 18), (36, 12), (44, 9), (51, 11), (56, 16)]
                i = int(t * 4)
                for j, (x, y) in enumerate(path[max(0, i - 1):i + 2]):
                    add.append(nuage(x, y + 2, 3 - (j == 0), REGOLITHE[1] if j else REGOLITHE[2]))
            return dict(dx=1 if t < 0.5 else 0, tilt=-6 if t < 0.5 else 0, moves=[(DOS, move(0, 1 if t < 0.25 else 0))], add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")],
                          repos=lambda k: dict(moves=[(TETE, move(0, (0, 0, 1, 1, 0, 0)[k]))]),
                          cri=lambda k: dict(moves=[(TETE, turn((40, 32), -14))] if 1 <= k <= 4 else []))


emit(Astroche, __name__)
