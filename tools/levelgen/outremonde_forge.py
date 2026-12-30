"""2.239 : La Forge noyée (rangées FORGE et plus ; antre « fonderie », Le Fondeur, qui donne la Géante).

Appelé par outremonde.py (REGION_MODULES) pour chaque salle de la région, une fois ses passages réservés et sa balise posée :
  batir(R, G)     — la salle ordinaire (G est le générateur : G.L, G.T, G.rooms, G.ROCK, G.BRANCH, G.cells_of...) ;
  peupler(R, G, m) — ses créatures, rend leur nombre ;
  antre(R, G)     — l'arène du gardien.
Rien n'est appelé tant que la grille (GRID) n'a pas de salle dans ces rangées.
"""

ID = "forge"
OUVERTE = False  # True at the release that opens the region (outremonde.py --ouvrir forge to try it before)
GRILLE = []  # its rows of the grid, from its first row (outremonde.py: SABLES or FORGE), 23 columns, the letters of GRID


def batir(R, G):
    raise NotImplementedError("outremonde_forge.batir : la région n'est pas encore écrite")


def peupler(R, G, m):
    raise NotImplementedError("outremonde_forge.peupler : la région n'est pas encore écrite")


def antre(R, G):
    raise NotImplementedError("outremonde_forge.antre : la région n'est pas encore écrite")
