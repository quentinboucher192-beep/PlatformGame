"""Outremonde, les Lacs du dessous (2.248, « toutes les entités définitives »): the Limnette (38x30, box 16x14), a cave pond snail: a tall
conical spiral shell of tuf (a body whorl and two upper whorls, dark sutures, pits, lit from above), a soft pale foot and head, two long
tentacles and no eyes, a mouth that glows green with acid, a venom-green heart in the mantle at the shell's mouth. Slow; it spits acid.
Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

F0, F1, F2, F3 = FLESH
T0, T1_, T2_, T3_, T4_ = TUF
DESSIN = """
T1 #857984 21,20 22,16 22,13 [tentacule : loin]
P #a89ca0 4,25 6,22 12,21 21,21 25,22 27,25 [pied]
T1 #857984 6,25 26,25 [pied : dessous]
T1 #ffe6df 8,22 18,22 [pied : reflet]
E #a89ca0 20,18 27,24 [tête]
T1 #ffe6df 22,19 25,19 [tête : reflet]
E #574c5b 26,22 27,23 [bouche]
T1 #a89ca0 24,19 26,14 27,11 [tentacule : près]
E #ffe6df 27,11 27,11 [tentacule : bout]
P #969085 8,4 10,0 12,4 [coquille : apex]
E #77726a 7,3 13,9 [coquille : tour 3]
E #969085 8,4 10,7 [coquille : tour 3 lumière]
E #77726a 6,7 16,14 [coquille : tour 2]
E #969085 7,8 11,12 [coquille : tour 2 lumière]
T1 #4b4742 7,8 10,6.5 13,7 [coquille : suture 2]
E #77726a 4,11 20,22 [coquille : masse]
E #969085 5,12 12,19 [coquille : lumière]
T1 #a49d8f 6,16 7,14 9,13 [coquille : reflet]
P #4b4742 9,21 20,21 20,18 15,20 [coquille : ombre]
T1 #4b4742 6,12 10,11 15,11 18,13 [coquille : suture 1]
T1 #969085 13,14 16,15 18,17 [coquille : strie]
E #4b4742 8,17 8,17 [coquille : pore]
E #4b4742 14,13 14,13 [coquille : pore]
E #4b4742 10,9 10,9 [coquille : pore]
E #a49d8f 16,16 16,16 [coquille : grain]
E #a49d8f 12,5 12,5 [coquille : grain]
E #292826 14,17 20,22 [ouverture]
E #4e6a24 16,18 18,20 [logement du coeur]
E #b8e05a 17,19 17,19 [coeur]
"""
SHELL = ("coquille", "ouverture", "logement du coeur", "coeur")
HEAD = ("tête", "bouche", "tentacule")
APEX, FOOT = (11, 2), (14, 25)


def crachat(x, y, k):
    """The acid spat forward: a glob and its drops (VENOM), `k` the frame."""
    return [Em(VENOM[2], x + 4 * k, y - 1, x + 3 + 4 * k, y + 2, "acide"), Em(VENOM[1], x + 1 + 4 * k, y, x + 2 + 4 * k, y + 1, "acide"),
            Em(VENOM[1], x - 2 + 2 * k, y + 1, x - 1 + 2 * k, y + 2, "acide")]


class Limnette(Bete):
    ID = "limnette"
    REGION = "lacs"
    W, H = 38, 30
    SHIFT = (1, 4)                         # the drawing below moved by (1, 4) in its frame
    BOX = (9, 16, 25, 30)                  # x 9..25, y 16..30: pivot [17, 30]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", None)

    def rangees(self):
        F = self.f
        head = lambda dx, dy=0: [(HEAD, move(dx, dy)), ("pied", where(lambda x, y: x > 21, move(dx, 0)))]  # noqa: E731
        tent = lambda k: [(("tentacule",), where(lambda x, y: y < 16, move(k, -abs(k))))]  # noqa: E731
        shell = lambda dx, dy=0: [(SHELL, move(dx, dy))]  # noqa: E731
        green = {"bouche": VENOM[1]}
        idle = [F(), F(moves=tent(1)), F(moves=tent(1) + shell(0, -1), coeur=1), F(moves=tent(-1)), F()]
        walk = [F(), F(moves=head(1) + tent(1)), F(moves=head(1) + shell(1)), F(moves=head(1) + shell(1) + tent(-1)), F(moves=head(0) + shell(0, -1))]
        tele = [F(moves=head(1, -1) + tent(1)), F(moves=head(2, -2) + tent(2), coeur=1, cols=green),
                F(moves=head(3, -2) + tent(2), coeur=2, cols=green, add=[Em(VENOM[1], 28, 20, 29, 21, "acide")]),
                F(dx=-1, moves=head(3, -2) + tent(2), coeur=2, cols={"bouche": VENOM[0]}, add=[Em(VENOM[1], 28, 20, 29, 21, "acide")])]
        attack = [F(moves=head(-1, -1), coeur=1, cols=green, add=crachat(27, 19, 0)), F(moves=head(-1), add=crachat(27, 19, 1)[:2]), F(moves=head(0))]
        hurt = [F(dx=-1, coeur="h", moves=head(-2, 1) + tent(-2)), F(moves=head(-1))]
        hide = [(HEAD, toward((16, 21), 0.6)), ("pied", scale(FOOT, 0.7, 0.6))]
        topple = lambda deg: [("*", turn((12, 24), deg))]  # noqa: E731
        death = [F(coeur="h", moves=hide), F(coeur=-1, moves=hide + topple(15)), F(coeur=-1, hide=HEAD, moves=topple(40), add=[fente([(10, 5), (12, 12), (11, 18)])]),
                 F(coeur=-2, hide=HEAD + ("pied",), moves=topple(70), cols={"coquille : masse": T3_, "coquille : lumière": T2_}, keep={"*": 0.6}),
                 self.vide([eclat(T2_, (10, 25)), eclat(T3_, (17, 25), 0.3), eclat(T1_, (22, 25), -0.2)] + gouttes(VENOM[3], [(14, 23)])),
                 self.vide([eclat(T3_, (12, 25)), eclat(T2_, (19, 25), 0.3)])]
        return [
            clip("idle", idle, fps=4),
            clip("walk", walk, fps=5),
            clip("telegraph", tele, durations=[0.13, 0.15, 0.16, 0.16]),
            clip("attack", attack, durations=[0.06, 0.07, 0.07], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12]),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.2, 0.3]),
        ]


emit(Limnette, __name__)
