"""Outremonde, les Galeries de poussière (seconde vague) : la Taupette (46x30, box 20x12), une courtilière : un corps de velours
brun couché bas, l'abdomen annelé et ses deux cerques en arrière, deux ailes courtes de poussière repliées sur le dos, un grand
corselet bombé comme un bouclier, une petite tête aux antennes courtes et à l'œil de lueur froide, et devant, ses deux pattes de
pelle, larges, dentées, aux griffes de poussière claire ; de fortes cuisses arrière ; le cœur de lueur dans l'abdomen. Elle fouille
le sol et le fait jaillir en gerbes de gravier, ou frappe de sa pelle (attaques CLASSIC « eruption » et « melee ») : l'annonce
plonge ses pelles dans le sol, nez bas, la terre volant derrière elle ; le coup les relève d'un jet, une gerbe de gravier devant.
Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
T1 #5c4434 22,21 24,23 25,25 [patte B : loin]
T1 #5c4434 17,21 15,23 13,25 [patte A : loin]
T1 #5c4434 11,18 7,15 5,15 [cerque]
T1 #5c4434 11,20 7,21 5,20 [cerque]
E #86664e 9,15 22,23 [abdomen]
E #b08e6e 10,15 21,19 [abdomen : dos]
P #5c4434 9,20 12,23 18,23 22,21 19,22 12,22 [abdomen : ombre]
T1 #86664e 13,16 12,19 13,22 [abdomen : anneau]
T1 #86664e 16,16 15,19 16,22 [abdomen : anneau]
T1 #d8c0a0 14,16 15,15 [abdomen : reflet]
E #5c4434 10,16 13,19 [logement du coeur]
E #c8d0ff 11,17 12,18 [coeur]
E #eef0ff 11,17 11,17 [point blanc]
P #9c8c78 15,15 20,14 24,15 24,17 19,18 15,17 [aile]
T1 #c4b49a 16,15 21,15 [aile : reflet]
T1 #7a6c5c 18,17 23,16 [aile : nervure]
E #5c4434 21,12 30,21 [corselet]
E #86664e 22,12 29,17 [corselet : dos]
P #4e4540 21,18 24,21 28,21 30,18 27,20 24,20 [corselet : ombre]
T1 #b08e6e 23,13 26,12 28,13 [corselet : reflet]
T1 #e6dccb 24,13 24,13 [corselet : lustre]
T1 #5c4434 23,16 26,17 [corselet : pli]
E #86664e 29,14 33,20 [tête]
T1 #b08e6e 30,15 31,14 [tête : reflet]
E #1a1820 31,15 32,16 [tête : oeil]
E #c8d0ff 31,15 31,15 [tête : lueur]
T1 #5c4434 33,18 34,19 [tête : palpe]
T1 #5c4434 32,14 35,11 38,11 [antenne]
T1 #86664e 35,11 35,11 [antenne : reflet]
P #86664e 27,19 31,19 33,21 30,22 27,21 [pelle : bras]
P #b08e6e 31,20 35,20 37,22 36,25 32,25 30,23 [pelle]
T1 #d8c0a0 32,20 35,21 [pelle : reflet]
T1 #5c4434 31,24 35,24 [pelle : ombre]
T1 #e6dccb 36,25 37,26 [pelle : griffe]
T1 #c4b49a 34,25 34,26 [pelle : griffe]
T1 #c4b49a 32,25 32,26 [pelle : griffe]
T1 #5c4434 24,20 24,23 23,25 [patte B : près]
P #b08e6e 13,19 18,18 20,20 15,22 [cuisse]
T1 #d8c0a0 14,19 17,19 [cuisse : reflet]
T1 #5c4434 15,22 13,24 10,25 [cuisse : jambe]
T1 #c4b49a 12,24 12,24 [cuisse : éperon]
"""

PELLE = (29, 20)                                   # l'épaule : la pelle tourne autour
AVANT = ("corselet", "tête", "antenne", "pelle")
CORPS = ("abdomen", "logement du coeur", "coeur", "point blanc", "aile", "corselet", "tête", "antenne", "cerque")


def pelle(deg, dx=0, dy=0):
    return [("pelle", chain(turn(PELLE, deg), move(dx, dy)))]


def gerbe(t):
    """La gerbe de gravier qui jaillit devant elle : des grains et un peu de poussière qui montent puis retombent."""
    h = {0.0: 3, 0.25: 7, 0.5: 9, 0.75: 7}.get(t)
    if h is None:
        return []
    return ([Em(DUST[3], 37, 24 - h, 38, 25 - h, "gravier"), Em(DUST[2], 40, 25 - h // 2, 41, 26 - h // 2, "gravier"),
             Px(DUST[1], (37, 24 - h), "gravier : reflet"), Em(DUST[4], 35, 23 - h // 2 - 2, 36, 24 - h // 2 - 2, "gravier")]
            + poussiere(DUST[1], [(40, 24 - h), (35, 23 - h)]))


class Taupette(Galerienne):
    ID = "taupette"
    W, H = 46, 30
    SHIFT = (0, 2)                                 # de la place au-dessus pour la gerbe
    BOX = (12, 16, 32, 28)                         # x 12..32, y 16..28 (le dessin descendu de 2) : pivot [22, 28]
    SOL = 26                                       # le sol du dessin (avant SHIFT)
    MARKS = lis(DESSIN)
    CORPS = CORPS

    def rangees(self):
        def marche(k):
            rame = (-20, -35, -10, 0, -5, -10)[k]
            jambe = [("cuisse : jambe", where(lambda x, y: y > 23, move((0, -1, -2, 0, 1, 1)[k], 0)))]
            pas = [("patte B", where(lambda x, y: y > 22, move((1, 0, -1, -1, 0, 1)[k], (0, -1, 0, 0, -1, 0)[k])))]
            return dict(moves=pelle(rame, 0, -1 if rame < -15 else 0) + jambe + pas + [(CORPS, move(0, -1 if k in (1, 4) else 0))])

        def armer(t):
            specks = (poussiere(DUST[2], [(6, 24 - round(4 * t)), (3, 22 - round(5 * t))]) + poussiere(DUST[3], [(8, 20 - round(3 * t))])
                      + poussiere(DUST[3], [(38, 25), (40, 25)]) + poussiere(DUST[2], [(39, 24)])) if t >= 0.5 else []
            return dict(tilt=3 * t, moves=pelle(-6 * t, 1, -round(t)) + [(AVANT, move(0, round(t)))], add=specks)

        def frapper(t):
            deg = {0.0: -70, 0.25: -80, 0.5: -60, 0.75: -30, 1.0: 0}[t]
            tilt = {0.0: -6, 0.25: -6, 0.5: -4, 0.75: -2, 1.0: 0}[t]
            return dict(tilt=tilt, dx=1 if t <= 0.5 else 0, moves=pelle(deg, 1, -1 if t <= 0.5 else 0), add=gerbe(t))

        return self.petite(marche, armer, frapper, repos=lambda k: dict(moves=[("antenne", turn((32, 14), (0, -5, -8, -5, 0, 3)[k]))]))


emit(Taupette, __name__)
