"""Outremonde, les Jardins à l'envers (1er janvier, a lord of the place): Le Saule renversé (108x100, box 56x72), a weeping willow
hanging from the ceiling by its roots: its roots on top, its trunk of grey-brown bark with an old face in it (two hollows that glow
orchid, a mouth of split bark), its long branches rising on both sides instead of hanging, fringed with narrow leaves, drops of dew
climbing along them. It draws Nova into its branches, rains upward and lashes. Drawn by the kit om_kit_jardins (BossJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #44302c 44,0 46,10 [racine]
T2 #44302c 60,0 58,10 [racine]
T1 #6c4c3c 36,0 42,8 [racine : fine]
T1 #6c4c3c 68,0 62,8 [racine : fine]
P #6c4c3c 42,8 62,8 64,60 58,74 46,74 40,60 [tronc]
P #9a7458 46,12 54,12 52,60 46,68 44,58 [tronc : clair]
T1 #44302c 58,14 60,60 [tronc : ombre]
T1 #44302c 48,24 50,40 [tronc : écorce]
E #281c1e 44,30 50,36 [visage : creux gauche]
E #281c1e 54,30 60,36 [visage : creux droit]
E #e07cff 46,32 48,34 [visage : lueur gauche]
E #e07cff 56,32 58,34 [visage : lueur droite]
P #281c1e 46,44 58,44 56,50 48,50 [visage : bouche]
T2 #6c4c3c 42,56 30,70 20,62 12,40 10,20 [branche : gauche]
T1 #5aa886 20,62 14,60 [branche : gauche, feuille]
T1 #5aa886 14,48 8,46 [branche : gauche, feuille]
T1 #5aa886 12,34 6,32 [branche : gauche, feuille]
T1 #5aa886 11,24 5,22 [branche : gauche, feuille]
T1 #9fe0b8 26,66 22,70 [branche : gauche, feuille]
T1 #9fe0b8 16,54 20,52 [branche : gauche, feuille]
T2 #6c4c3c 62,56 74,70 84,62 92,40 94,20 [branche : droite]
T1 #5aa886 84,62 90,60 [branche : droite, feuille]
T1 #5aa886 90,48 96,46 [branche : droite, feuille]
T1 #5aa886 92,34 98,32 [branche : droite, feuille]
T1 #5aa886 93,24 99,22 [branche : droite, feuille]
T1 #9fe0b8 78,66 82,70 [branche : droite, feuille]
T1 #9fe0b8 88,54 84,52 [branche : droite, feuille]
T2 #6c4c3c 52,74 52,84 [rameau]
P #5aa886 46,82 52,96 58,82 [rameau : feuilles]
P #9fe0b8 50,84 52,92 54,84 [rameau : clair]
E #281c1e 48,54 56,62 [logement du coeur]
E #e07cff 49,55 55,61 [coeur]
E #fbe4ff 49,55 50,56 [point blanc]
"""


def pleurs(k):
    """The tears it weeps: drops climbing along its branches."""
    return [p for x in (14, 90) for p in goutte(x, 50 - 12 * k, "pleur")]


class SauleEnvers(BossJardin):
    ID = "saule_envers"
    W, H = 116, 100
    SHIFT = (6, 2)
    BOX = (30, 26, 86, 98)                 # pivot [58, 98]: the tip of its lowest twig (it hangs, it flies)
    MARKS = lis(DESSIN)
    VOL = True
    ARME = (("rameau",), (52, 74))
    TETE = (("visage",), (52, 40))
    AILES = (("branche : gauche", "branche : droite"), (52, 56))
    PIED = (52, 56)
    A, B = "pleurs", "etreinte"
    SWING = (-30, 30)
    TERNE = {"tronc": "#44302c", "branche": "#44302c", "rameau": "#357060", ("visage : lueur gauche", "visage : lueur droite"): "#5e2678"}
    POUSSIERE = poussiere("#5aa886", [(40, 96), (64, 96)]) + poussiere("#6c4c3c", [(52, 95)])

    def fx_a(self, k):
        return pleurs(k)

    def fx_b(self, k):
        return etincelles("#9fe0b8", (52, 60), 14 + 8 * k, 8, 0.3 * k)


emit(SauleEnvers, __name__)
