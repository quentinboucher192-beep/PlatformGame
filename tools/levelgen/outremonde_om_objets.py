"""L'Outremonde, étape 2 « Vies et objets » : ce que le monde pose pour les objets — les coffres à clés, leurs clés,
l'Épicerie de Lumen au Seuil. Appelé par outremonde.py une fois toutes les salles posées : rien de ce qui existait ne
bouge (les places libres qui restent seulement, un tirage par salle).

Les sauvegardes nomment coffres et clés par leur place : ce qui est livré est écrit dans LIVRES et posé tel quel ; seules
les salles d'une livraison plus récente sont tirées, livraison par livraison.

Seuls les objets dont l'effet marche (`pret` dans data/outremonde/objets.json) sont posés ; chaque coffre a sa clé
ailleurs dans le monde, dans la même livraison : une clé de bronze par terre, une clé d'argent par terre ou dans un coffre
de bois, une clé de cristal dans un coffre de fer.
"""
import json
import os
import random
import sys

import outremonde_om_base
import outremonde_om_boutiques
from levelkit import ROOT, T

# What the save names (outremonde.py: its id is its place).
KEPT = {"om_coffre": "coffre", "om_objet": "objet"}

BOIS = [[["eclat", 20]], [["fiole", 1], ["eclat", 10]], [["bombe", 2], ["piece", 1]], [["orbe", 1], ["eclat", 12]], [["fiole", 2], ["piece", 2]]]
# (the coffers of the rooms to come: what is delivered is in LIVRES below and never changes)
# The treasures to sell at the Brocante (piece 40, gemme 80, statuette 150): the richer the chest, the dearer.
FER = [[["gfiole", 1], ["eclat", 30], ["balise", 1]], [["fgivre", 2], ["eclat", 25], ["carte", 1], ["gemme", 1]], [["etoile", 1], ["piece", 3], ["boussole", 1]],
       [["bombe", 3], ["eclat", 20], ["balise", 1], ["gemme", 1]]]
CRISTAL = [[["plume", 1], ["poche", 1], ["statuette", 1]], [["passe", 1], ["eclat", 60], ["poche", 1]], [["etoile", 1], ["gfiole", 1], ["gemme", 2]],
           [["retour", 1], ["eclat", 80], ["statuette", 1]]]

# What each release (its number in DELIVERED) laid, never edited afterwards. Columns count from the room's left edge.
# coffres: (room, column, kind, loot); cles: (room, column, object). The generator prints the entry of a release to come.
LIVRES = {
    0: {
        "coffres": [  # with the four fragments of a heart (frecep): a later release draws none
            ("r1_1", 42, "bois", [["eclat", 20], ["cleargent", 1]]),
            ("r3_1", 43, "bois", [["fiole", 1], ["eclat", 10], ["cleargent", 1]]),
            ("r4_4", 57, "bois", [["bombe", 2], ["cleargent", 1]]),
            ("r5_5", 59, "bois", [["orbe", 1], ["eclat", 12]]),
            ("r2_4", 15, "bois", [["fiole", 2]]),
            ("r1_3", 65, "fer", [["gfiole", 1], ["eclat", 30], ["frecep", 1], ["clecristal", 1]]),
            ("r5_2", 9, "bois", [["eclat", 20]]),
            ("r-1_2", 9, "fer", [["fgivre", 2], ["eclat", 25], ["frecep", 1], ["clecristal", 1]]),
            ("r-1_0", 64, "bois", [["fiole", 1], ["eclat", 10]]),
            ("r-3_1", 25, "fer", [["etoile", 1], ["frecep", 1]]),
            ("r-4_4", 19, "fer", [["bombe", 3], ["eclat", 20], ["frecep", 1]]),
            ("r-1_5", 9, "cristal", [["plume", 1]]),
            ("r0_4", 65, "fer", [["gfiole", 1], ["eclat", 30]]),
            ("r-1_3", 10, "cristal", [["passe", 1], ["eclat", 60]]),
        ],
        "cles": [
            ("r0_1", 41, "clebronze"),
            ("r2_1", 59, "clebronze"),
            ("r2_0", 59, "clebronze"),
            ("r3_2", 7, "clebronze"),
            ("r3_3", 51, "clebronze"),
            ("r4_5", 23, "clebronze"),
            ("r3_5", 41, "cleargent"),
            ("r2_5", 52, "clebronze"),
            ("r5_4", 20, "cleargent"),
        ],
    },
    1: {  # 2.200.0 : 242 salles
        "coffres": [
            ("r7_7", 10, "bois", [["eclat", 20], ["cleargent", 1]]),
            ("r6_0", 26, "bois", [["fiole", 1], ["eclat", 10], ["cleargent", 1]]),
            ("r-6_2", 30, "bois", [["bombe", 2], ["piece", 1]]),
            ("r-4_5", 64, "bois", [["orbe", 1], ["eclat", 12]]),
            ("r-7_3", 28, "bois", [["fiole", 2], ["piece", 2]]),
            ("r-10_2", 32, "fer", [["gfiole", 1], ["eclat", 30], ["balise", 1], ["clecristal", 1]]),
            ("r-1_8", 29, "bois", [["eclat", 20]]),
            ("r-10_4", 60, "fer", [["fgivre", 2], ["eclat", 25], ["carte", 1], ["gemme", 1], ["clecristal", 1]]),
            ("r-10_5", 58, "bois", [["fiole", 1], ["eclat", 10]]),
            ("r-1_11", 58, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1]]),
            ("r0_10", 45, "fer", [["etoile", 1], ["piece", 3], ["boussole", 1]]),
            ("r-7_10", 42, "cristal", [["passe", 1], ["eclat", 60], ["poche", 1]]),
            ("r-10_10", 23, "fer", [["bombe", 3], ["eclat", 20], ["balise", 1], ["gemme", 1]]),
        ],
        "cles": [
            ("r6_6", 56, "clebronze"),
            ("r8_7", 32, "clebronze"),
            ("r8_11", 10, "clebronze"),
            ("r8_0", 10, "clebronze"),
            ("r-6_1", 18, "clebronze"),
            ("r-7_1", 10, "clebronze"),
            ("r10_2", 60, "cleargent"),
            ("r10_3", 24, "clebronze"),
            ("r-5_5", 46, "cleargent"),
        ],
    },
    2: {  # 2.201.0 : 276 salles
        "coffres": [
            ("r8_14", 51, "bois", [["eclat", 20], ["cleargent", 1]]),
            ("r-4_13", 11, "fer", [["gfiole", 1], ["eclat", 30], ["balise", 1]]),
        ],
        "cles": [("r7_13", 34, "clebronze")],
    },
    3: {  # 2.202.0 : 310 salles
        "coffres": [
            ("r1_15", 34, "bois", [["eclat", 20], ["cleargent", 1]]),
            ("r-1_16", 9, "bois", [["fiole", 1], ["eclat", 10]]),
            ("r6_15", 37, "bois", [["bombe", 2], ["piece", 1]]),
            ("r7_15", 59, "fer", [["gfiole", 1], ["eclat", 30], ["balise", 1]]),
            ("r8_16", 10, "fer", [["fgivre", 2], ["eclat", 25], ["carte", 1], ["gemme", 1]]),
        ],
        "cles": [("r0_15", 43, "clebronze"), ("r-1_15", 13, "clebronze"), ("r2_15", 37, "clebronze"), ("r-4_15", 60, "cleargent")],
    },
    4: {  # 2.204.0 : 339 salles
        "coffres": [
            ("r-2_17", 58, "bois", [["eclat", 20], ["cleargent", 1]]),
            ("r3_18", 58, "bois", [["fiole", 1], ["eclat", 10]]),
            ("r5_17", 46, "bois", [["bombe", 2], ["piece", 1]]),
            ("r-5_18", 60, "fer", [["gfiole", 1], ["eclat", 30], ["balise", 1], ["clecristal", 1]]),
            ("r-7_17", 52, "fer", [["fgivre", 2], ["eclat", 25], ["carte", 1], ["gemme", 1]]),
            ("r-7_18", 54, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1]]),
        ],
        "cles": [("r-1_17", 27, "clebronze"), ("r3_17", 35, "clebronze"), ("r-3_17", 16, "clebronze"), ("r4_17", 60, "cleargent")],
    },
    5: {  # 2.205.0 (1/3) : 388 salles
        "coffres": [
            ("r-2_19", 56, "bois", [["eclat", 20], ["cleargent", 1]]),
            ("r1_19", 30, "bois", [["fiole", 1], ["eclat", 10], ["cleargent", 1]]),
            ("r0_21", 63, "bois", [["bombe", 2], ["piece", 1]]),
            ("r4_20", 19, "bois", [["orbe", 1], ["eclat", 12]]),
            ("r-4_20", 14, "bois", [["fiole", 2], ["piece", 2]]),
            ("r2_20", 43, "fer", [["gfiole", 1], ["eclat", 30], ["balise", 1], ["clecristal", 1]]),
            ("r-5_20", 11, "bois", [["eclat", 20]]),
            ("r5_21", 12, "fer", [["fgivre", 2], ["eclat", 25], ["carte", 1], ["gemme", 1], ["clecristal", 1]]),
            ("r-6_20", 59, "fer", [["etoile", 1], ["piece", 3], ["boussole", 1]]),
            ("r-6_21", 24, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1]]),
            ("r8_20", 60, "fer", [["bombe", 3], ["eclat", 20], ["balise", 1], ["gemme", 1]]),
            ("r-8_21", 57, "cristal", [["passe", 1], ["eclat", 60], ["poche", 1]]),
        ],
        "cles": [("r-1_19", 46, "clebronze"), ("r0_19", 10, "clebronze"), ("r3_19", 6, "clebronze"), ("r4_19", 46, "clebronze"),
                 ("r-3_20", 51, "clebronze"), ("r1_20", 37, "clebronze"), ("r2_19", 4, "cleargent"), ("r5_19", 10, "cleargent")],
    },
    6: {  # 2.205.0 (2/3) : 437 salles
        "coffres": [
            ("r-1_22", 57, "bois", [["eclat", 20], ["cleargent", 1]]),
            ("r-4_23", 32, "bois", [["fiole", 1], ["eclat", 10], ["cleargent", 1]]),
            ("r3_22", 59, "bois", [["bombe", 2], ["piece", 1]]),
            ("r-5_23", 60, "bois", [["orbe", 1], ["eclat", 12]]),
            ("r4_22", 9, "bois", [["fiole", 2], ["piece", 2]]),
            ("r-7_22", 49, "fer", [["gfiole", 1], ["eclat", 30], ["balise", 1], ["clecristal", 1]]),
            ("r5_22", 61, "bois", [["eclat", 20]]),
            ("r-7_24", 26, "fer", [["fgivre", 2], ["eclat", 25], ["carte", 1], ["gemme", 1]]),
            ("r6_23", 58, "fer", [["etoile", 1], ["piece", 3], ["boussole", 1]]),
            ("r4_24", 56, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1]]),
            ("r7_24", 30, "fer", [["bombe", 3], ["eclat", 20], ["balise", 1], ["gemme", 1]]),
        ],
        "cles": [("r0_22", 38, "clebronze"), ("r1_22", 29, "clebronze"), ("r-1_24", 56, "clebronze"), ("r-5_22", 11, "clebronze"),
                 ("r0_23", 34, "clebronze"), ("r-2_24", 61, "clebronze"), ("r-4_24", 40, "cleargent"), ("r-6_22", 32, "cleargent")],
    },
    7: {  # 2.205.0 (3/3) : 483 salles
        "coffres": [
            ("r-1_26", 60, "bois", [["eclat", 20], ["cleargent", 1]]),
            ("r-3_25", 31, "bois", [["fiole", 1], ["eclat", 10], ["cleargent", 1]]),
            ("r-4_25", 24, "bois", [["bombe", 2], ["piece", 1]]),
            ("r-3_27", 61, "bois", [["orbe", 1], ["eclat", 12]]),
            ("r-4_27", 61, "bois", [["fiole", 2], ["piece", 2]]),
            ("r4_25", 59, "fer", [["gfiole", 1], ["eclat", 30], ["balise", 1], ["clecristal", 1]]),
            ("r4_26", 56, "bois", [["eclat", 20]]),
            ("r-8_25", 55, "fer", [["fgivre", 2], ["eclat", 25], ["carte", 1], ["gemme", 1]]),
            ("r6_25", 27, "fer", [["etoile", 1], ["piece", 3], ["boussole", 1]]),
            ("r5_27", 6, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1]]),
            ("r9_26", 34, "fer", [["bombe", 3], ["eclat", 20], ["balise", 1], ["gemme", 1]]),
        ],
        "cles": [("r-1_25", 9, "clebronze"), ("r-2_25", 61, "clebronze"), ("r0_25", 32, "clebronze"), ("r0_26", 58, "clebronze"),
                 ("r-2_27", 19, "clebronze"), ("r0_27", 34, "clebronze"), ("r1_26", 125, "cleargent"), ("r-5_25", 51, "cleargent")],
    },
    8: {  # 2.206.0 : 535 salles
        "coffres": [
            ("r-1_28", 19, "bois", [["eclat", 20], ["cleargent", 1]]),
            ("r-3_29", 13, "bois", [["fiole", 1], ["eclat", 10], ["cleargent", 1]]),
            ("r-4_29", 32, "bois", [["bombe", 2], ["piece", 1]]),
            ("r1_28", 56, "bois", [["orbe", 1], ["eclat", 12]]),
            ("r1_29", 57, "bois", [["fiole", 2], ["piece", 2]]),
            ("r-7_28", 41, "fer", [["gfiole", 1], ["eclat", 30], ["balise", 1], ["clecristal", 1]]),
            ("r3_28", 9, "bois", [["eclat", 20]]),
            ("r-6_29", 10, "fer", [["fgivre", 2], ["eclat", 25], ["carte", 1], ["gemme", 1], ["clecristal", 1]]),
            ("r6_28", 24, "fer", [["etoile", 1], ["piece", 3], ["boussole", 1]]),
            ("r6_29", 36, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1]]),
            ("r-9_29", 34, "fer", [["bombe", 3], ["eclat", 20], ["balise", 1], ["gemme", 1]]),
            ("r9_28", 11, "cristal", [["passe", 1], ["eclat", 60], ["poche", 1]]),
        ],
        "cles": [("r-2_28", 14, "clebronze"), ("r-2_29", 34, "clebronze"), ("r-3_28", 48, "clebronze"), ("r-1_30", 58, "clebronze"),
                 ("r-3_30", 37, "clebronze"), ("r-5_28", 42, "clebronze"), ("r0_29", 28, "cleargent"), ("r-6_28", 59, "cleargent")],
    },
    9: {  # 2.207.0 : 582 salles
        "coffres": [
            ("r-2_32", 39, "bois", [["eclat", 30], ["cleargent", 1]]),
            ("r-3_32", 59, "bois", [["fiole", 2], ["eclat", 15], ["cleargent", 1]]),
            ("r0_32", 9, "bois", [["bombe", 3], ["piece", 2]]),
            ("r-6_31", 22, "bois", [["orbe", 2], ["eclat", 18]]),
            ("r2_31", 12, "bois", [["fiole", 3], ["piece", 3]]),
            ("r1_33", 26, "fer", [["gfiole", 2], ["eclat", 45], ["balise", 1], ["clecristal", 1]]),
            ("r5_31", 12, "bois", [["eclat", 30]]),
            ("r-7_32", 22, "fer", [["fgivre", 3], ["eclat", 38], ["carte", 1], ["gemme", 2], ["clecristal", 1]]),
            ("r5_33", 61, "fer", [["etoile", 1], ["piece", 5], ["boussole", 1]]),
            ("r-7_33", 58, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1]]),
            ("r8_31", 9, "fer", [["bombe", 6], ["eclat", 40], ["balise", 1], ["gemme", 3]]),
            ("r9_33", 56, "cristal", [["passe", 1], ["eclat", 120], ["poche", 1], ["gemme", 1]]),
        ],
        "cles": [("r-2_31", 10, "clebronze"), ("r-3_31", 47, "clebronze"), ("r-1_32", 38, "clebronze"), ("r-4_31", 15, "clebronze"), ("r0_31", 15, "clebronze"), ("r-2_33", 60, "clebronze"), ("r-5_32", 40, "cleargent"), ("r0_33", 45, "cleargent")],
    },
    10: {  # 2.208.0 : 648 salles, deux fichiers (la couture)
        "coffres": [
            ("r-1_34", 9, "bois", [["eclat", 30], ["cleargent", 1]]),
            ("r-3_35", 43, "bois", [["fiole", 2], ["eclat", 15], ["cleargent", 1]]),
            ("r-2_35", 52, "bois", [["bombe", 4], ["piece", 2], ["cleargent", 1]]),
            ("r-5_35", 59, "bois", [["orbe", 2], ["eclat", 24]]),
            ("r-6_35", 61, "bois", [["fiole", 4], ["piece", 4]]),
            ("r0_37", 18, "fer", [["gfiole", 2], ["eclat", 60], ["balise", 1], ["gemme", 1], ["clecristal", 1]]),
            ("r-5_36", 48, "bois", [["eclat", 40]]),
            ("r-9_34", 58, "fer", [["fgivre", 4], ["eclat", 50], ["carte", 1], ["gemme", 3], ["clecristal", 1]]),
            ("r2_36", 27, "bois", [["fiole", 2], ["eclat", 20]]),
            ("r-8_36", 44, "fer", [["etoile", 1], ["piece", 6], ["boussole", 1], ["gemme", 1]]),
            ("r4_35", 12, "fer", [["bombe", 6], ["eclat", 40], ["balise", 1], ["gemme", 3]]),
            ("r4_37", 20, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1], ["gemme", 1]]),
            ("r5_37", 61, "fer", [["gfiole", 2], ["eclat", 60], ["balise", 1], ["gemme", 1]]),
            ("r9_34", 10, "cristal", [["passe", 1], ["eclat", 120], ["poche", 1], ["gemme", 1]]),
            ("r7_37", 53, "fer", [["fgivre", 4], ["eclat", 50], ["carte", 1], ["gemme", 3]]),
        ],
        "cles": [
            ("r-2_34", 24, "clebronze"),
            ("r-3_34", 60, "clebronze"),
            ("r-1_35", 17, "clebronze"),
            ("r-4_34", 37, "clebronze"),
            ("r-1_36", 41, "clebronze"),
            ("r-4_35", 43, "clebronze"),
            ("r0_35", 61, "cleargent"),
            ("r-2_37", 27, "clebronze"),
            ("r-4_37", 9, "cleargent"),
            ("r-7_35", 10, "cleargent"),
        ],
    },
    11: {  # 2.210.0 : 797 salles, neuf rangs de plus aux profondeurs
        "coffres": [
            ("r-4_38", 23, "bois", [["eclat", 40], ["cleargent", 1]]),
            ("r-5_38", 46, "bois", [["fiole", 2], ["eclat", 20], ["cleargent", 1]]),
            ("r-6_38", 9, "bois", [["bombe", 4], ["piece", 2], ["cleargent", 1]]),
            ("r-7_39", 57, "bois", [["orbe", 2], ["eclat", 24], ["cleargent", 1]]),
            ("r3_38", 58, "bois", [["fiole", 4], ["piece", 4], ["cleargent", 1]]),
            ("r-7_40", 44, "bois", [["eclat", 40], ["cleargent", 1]]),
            ("r2_40", 37, "bois", [["fiole", 2], ["eclat", 20]]),
            ("r-2_41", 26, "bois", [["bombe", 4], ["piece", 2]]),
            ("r-8_40", 56, "bois", [["orbe", 2], ["eclat", 24]]),
            ("r2_41", 35, "bois", [["fiole", 4], ["piece", 4]]),
            ("r-9_40", 12, "bois", [["eclat", 40]]),
            ("r-1_45", 57, "bois", [["fiole", 2], ["eclat", 20]]),
            ("r-5_40", 60, "bois", [["bombe", 4], ["piece", 2]]),
            ("r1_44", 12, "fer", [["gfiole", 2], ["eclat", 60], ["balise", 1], ["gemme", 1], ["clecristal", 1]]),
            ("r5_40", 60, "bois", [["orbe", 2], ["eclat", 24]]),
            ("r-3_43", 30, "fer", [["fgivre", 4], ["eclat", 50], ["carte", 1], ["gemme", 3], ["clecristal", 1]]),
            ("r-5_42", 58, "bois", [["fiole", 4], ["piece", 4]]),
            ("r2_44", 61, "fer", [["etoile", 1], ["piece", 6], ["boussole", 1], ["gemme", 1], ["clecristal", 1]]),
            ("r5_38", 60, "bois", [["eclat", 40]]),
            ("r-3_44", 24, "fer", [["bombe", 6], ["eclat", 40], ["balise", 1], ["gemme", 3], ["clecristal", 1]]),
            ("r1_45", 60, "bois", [["fiole", 2], ["eclat", 20]]),
            ("r4_43", 34, "fer", [["gfiole", 2], ["eclat", 60], ["balise", 1], ["gemme", 1], ["clecristal", 1]]),
            ("r6_41", 74, "bois", [["bombe", 4], ["piece", 2]]),
            ("r5_43", 14, "fer", [["fgivre", 4], ["eclat", 50], ["carte", 1], ["gemme", 3], ["clecristal", 1]]),
            ("r-3_46", 57, "bois", [["orbe", 2], ["eclat", 24]]),
            ("r-6_44", 41, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1], ["gemme", 1]]),
            ("r3_45", 46, "fer", [["etoile", 1], ["piece", 6], ["boussole", 1], ["gemme", 1]]),
            ("r7_39", 42, "cristal", [["passe", 1], ["eclat", 120], ["poche", 1], ["gemme", 1]]),
            ("r9_41", 30, "fer", [["bombe", 6], ["eclat", 40], ["balise", 1], ["gemme", 3]]),
            ("r4_45", 41, "cristal", [["etoile", 1], ["gfiole", 2], ["gemme", 5]]),
            ("r8_43", 58, "fer", [["gfiole", 2], ["eclat", 60], ["balise", 1], ["gemme", 1]]),
            ("r-7_44", 37, "cristal", [["retour", 1], ["eclat", 160], ["statuette", 1], ["gemme", 1]]),
            ("r5_45", 54, "fer", [["fgivre", 4], ["eclat", 50], ["carte", 1], ["gemme", 3]]),
            ("r8_40", 53, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1], ["gemme", 1]]),
            ("r9_43", 6, "fer", [["etoile", 1], ["piece", 6], ["boussole", 1], ["gemme", 1]]),
            ("r9_44", 13, "cristal", [["passe", 1], ["eclat", 120], ["poche", 1], ["gemme", 1]]),
            ("r6_46", 41, "fer", [["bombe", 6], ["eclat", 40], ["balise", 1], ["gemme", 3]]),
        ],
        "cles": [("r-2_38", 9, "clebronze"), ("r0_38", 61, "clebronze"), ("r-4_39", 31, "clebronze"), ("r1_38", 41, "clebronze"), ("r-3_39", 32, "clebronze"), ("r-1_40", 44, "clebronze"), ("r-7_38", 37, "clebronze"), ("r0_39", 29, "clebronze"), ("r2_39", 30, "clebronze"), ("r-1_41", 41, "clebronze"), ("r-2_40", 46, "clebronze"), ("r-8_39", 33, "clebronze"), ("r1_39", 34, "clebronze"), ("r3_39", 43, "clebronze"), ("r-1_42", 55, "cleargent"), ("r-3_40", 48, "clebronze"), ("r-7_41", 38, "clebronze"), ("r-9_38", 39, "cleargent"), ("r0_41", 61, "clebronze"), ("r3_40", 11, "clebronze"), ("r-2_42", 24, "cleargent"), ("r1_41", 33, "clebronze"), ("r4_39", 47, "cleargent"), ("r-3_42", 58, "cleargent"), ("r-4_41", 57, "cleargent")],
    },
    12: {  # 2.211.0 : 845 salles, trois rangs de plus et cinq boss aux Racines
        "coffres": [
            ("r-2_48", 61, "bois", [["eclat", 40], ["cleargent", 1]]),
            ("r-3_47", 56, "bois", [["fiole", 2], ["eclat", 20], ["cleargent", 1]]),
            ("r-4_47", 35, "bois", [["bombe", 4], ["piece", 2]]),
            ("r3_47", 15, "fer", [["gfiole", 2], ["eclat", 60], ["balise", 1], ["gemme", 1], ["clecristal", 1]]),
            ("r-6_48", 91, "bois", [["orbe", 2], ["eclat", 24]]),
            ("r-7_48", 56, "fer", [["fgivre", 4], ["eclat", 50], ["carte", 1], ["gemme", 3]]),
            ("r5_48", 50, "fer", [["etoile", 1], ["piece", 6], ["boussole", 1], ["gemme", 1]]),
            ("r6_48", 103, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1], ["gemme", 1]]),
            ("r8_47", 17, "fer", [["bombe", 6], ["eclat", 40], ["balise", 1], ["gemme", 3]]),
        ],
        "cles": [("r-1_47", 33, "clebronze"), ("r0_48", 61, "clebronze"), ("r-2_49", 64, "clebronze"), ("r1_48", 37, "clebronze"), ("r-3_48", 53, "cleargent"), ("r1_49", 40, "cleargent")],
    },
    13: {  # 2.232.0 : 894 salles, trois rangs de plus et cinq seigneurs aux Racines
        "coffres": [
            ("r-3_50", 43, "bois", [["eclat", 40], ["cleargent", 1]]),
            ("r0_50", 34, "bois", [["fiole", 2], ["eclat", 20], ["cleargent", 1]]),
            ("r0_51", 56, "bois", [["bombe", 4], ["piece", 2]]),
            ("r0_52", 35, "bois", [["orbe", 2], ["eclat", 24]]),
            ("r-8_50", 60, "bois", [["fiole", 4], ["piece", 4]]),
            ("r3_52", 11, "fer", [["gfiole", 2], ["eclat", 60], ["balise", 1], ["gemme", 1], ["clecristal", 1]]),
            ("r-6_51", 35, "bois", [["eclat", 40]]),
            ("r8_50", 57, "fer", [["fgivre", 4], ["eclat", 50], ["carte", 1], ["gemme", 3]]),
            ("r6_51", 120, "fer", [["etoile", 1], ["piece", 6], ["boussole", 1], ["gemme", 1]]),
            ("r6_52", 5, "cristal", [["plume", 1], ["poche", 1], ["statuette", 1], ["gemme", 1]]),
            ("r9_51", 42, "fer", [["bombe", 6], ["eclat", 40], ["balise", 1], ["gemme", 3]]),
        ],
        "cles": [("r-2_50", 41, "clebronze"), ("r-1_51", 40, "clebronze"), ("r-3_51", 4, "clebronze"), ("r-1_52", 9, "clebronze"),
                 ("r-2_51", 44, "clebronze"), ("r1_50", 61, "clebronze"), ("r-6_50", 60, "cleargent"), ("r2_50", 36, "cleargent")],
    },
}
ETAL, PANNEAU = 87, 97  # the shop and its sign, columns of the Seuil


def catalogue():
    with open(os.path.join(ROOT, "data", "outremonde", "objets.json"), encoding="utf-8") as f:
        return {o["id"]: o for o in json.load(f)["objets"]}


def touche(a, b):
    """Two rects [x, y, w, h] overlap."""
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def places(rid):
    """The columns [a, b) of a room that what is delivered stands on."""
    out = [(ETAL - 1, ETAL + 9), (PANNEAU - 1, PANNEAU + 3)] if rid == "seuil" else []
    out += outremonde_om_base.places(rid)  # étape 4: the plot of the base and the Brocante
    out += outremonde_om_boutiques.places(rid)  # the Cartographe and the Forge d'Ardoise
    for livre in LIVRES.values():
        out += [(c[1] - 1, c[1] + 5) for c in livre["coffres"] if c[0] == rid] + [(c[1], c[1] + 4) for c in livre["cles"] if c[0] == rid]
    return out


# 2.207: deeper, richer. What piles up gives half as much again from 30 passages on, twice as much from 60, never past its
# pile; past 60 an iron or a crystal chest holds one gem more (sold 80 at the Brocante). Only the chests still to draw.
PLUS = ("eclat", "piece", "bombe", "fiole", "gfiole", "fgivre", "orbe", "gemme")


def plus_fort(loot, kind, dp, cat):
    f = 1 + 0.5 * min(dp // 30, 2)
    out = [[oid, min(cat[oid].get("pile", 999), -(-n * 2 * f // 2)) if oid in PLUS else n] for oid, n in loot]
    if dp >= 60 and kind != "bois":
        g = next((p for p in out if p[0] == "gemme"), None)
        if g:
            g[1] = min(cat["gemme"].get("pile", 999), g[1] + 1)
        else:
            out.append(["gemme", 1])
    return [[oid, int(n)] for oid, n in out]


assert plus_fort([["eclat", 25], ["fiole", 8], ["balise", 1]], "fer", 70, {"eclat": {}, "fiole": {"pile": 10}, "balise": {}, "gemme": {"pile": 20}}) \
    == [["eclat", 50], ["fiole", 10], ["balise", 1], ["gemme", 1]] and plus_fort([["eclat", 25]], "bois", 35, {"eclat": {}}) == [["eclat", 38]]


def tirer(rooms, order, foes, floor_spots, depth):
    """The chests and the keys of one release, among its own rooms (`order`: from the nearest to the deepest)."""
    cat = catalogue()
    spot = {}
    for rid in order:
        random.seed("outremonde 2192 objets " + rid)
        R = rooms[rid]
        all_xs = floor_spots(R, 4)
        ground = [o for o in foes if (R.F - 2) * T < o["rect"][1] + o["rect"][3] <= R.F * T]  # on a low mound too: a chest's height
        for walk in (48, 0):  # px around those that walk, unless it leaves no room
            near = [(o["rect"][0] - m, o["rect"][0] + o["rect"][2] + m) for o in ground for m in [walk if o["props"]["patrol"] > 0 else 0]]
            xs = [v for v in all_xs if all((v + 4) * T + 16 <= x0 or x1 <= v * T - 16 for x0, x1 in near)]
            if xs:
                spot[rid] = random.choice(xs) - R.x0
                break
    order = [r for r in order if r in spot]
    chests = []  # (room, kind)
    held = order[1::3]
    counts = {"bois": 0, "fer": 0, "cristal": 0}
    loot = {}
    for k, rid in enumerate(held):
        third = 3 * k // len(held)
        kind = "bois" if third == 0 else ("fer" if k % 2 else "bois") if third == 1 else ("cristal" if k % 2 else "fer")
        if kind == "cristal" and counts["cristal"] == counts["fer"]:
            kind = "fer"  # a small release: each crystal key needs a chest of iron
        table = {"bois": BOIS, "fer": FER, "cristal": CRISTAL}[kind]
        loot[rid] = plus_fort(table[counts[kind] % len(table)], kind, depth[rid], cat)
        counts[kind] += 1
        chests.append((rid, kind))

    # The keys: never behind the chest they open.
    lying = []  # (room, object): one a room
    free = [r for r in order if r not in loot]
    wood = [rid for rid, kind in chests if kind == "bois"]
    iron = [rid for rid, kind in chests if kind == "fer"]
    assert len(free) >= len(chests) and counts["cristal"] <= len(iron), "not enough places for the keys"
    fi = 0
    silver = 0
    for rid, kind in chests:
        if kind == "bois":
            lying.append((free[fi], "clebronze"))
            fi += 1
        elif kind == "fer":
            if silver % 2 == 0 and silver // 2 < len(wood):
                loot[wood[silver // 2]].append(["cleargent", 1])
            else:
                lying.append((free[fi], "cleargent"))
                fi += 1
            silver += 1
    for i in range(counts["cristal"]):
        loot[iron[i]].append(["clecristal", 1])
    return {"coffres": [(rid, spot[rid], kind, loot[rid]) for rid, kind in chests],
            "cles": [(rid, spot[rid], oid) for rid, oid in lying]}


def poser(L, rooms, depth, age, plain, floor_spots):
    """`plain` : les salles ordinaires (ni Seuil, ni antre, ni sanctuaire). Rend ce qui a été posé (pour le résumé) et
    ce qui a été tiré : {livraison: ce que LIVRES doit en garder}."""
    cat = catalogue()

    # ------------------------------------------------------------------------------------------- the shop, at the Seuil
    R = rooms["seuil"]
    x = R.x0 + ETAL
    L.obj("om_marchand", [x * T + 16, R.F * T - 72, 96, 72], props={"boutique": "epicerie"})
    stall = L.data["objects"][-1]["rect"]
    # The scenery standing where the stall is would show through its open middle.
    L.data["objects"][:] = [o for o in L.data["objects"] if not (
        o["type"] == "decor" and o["layer"] == "bg_decor" and o["rect"][1] + o["rect"][3] == R.F * T and touche(o["rect"], stall))]
    L.sign(R.x0 + PANNEAU + 1, R.F, "L'Épicerie de Lumen : les éclats sont la monnaie, et tous les 100 ramassés donnent une vie. "
                                    "Le sac est dans la pause ; l'objet rapide s'utilise avec Haut + Interagir.")

    # -------------------------------------------------------------------------------------------- the chests, their keys
    foes = [o for o in L.data["objects"] if o["type"] == "enemy"]
    counts = {"bois": 0, "fer": 0, "cristal": 0}
    keys = 0
    drawn = {}
    for release in sorted({age[r] for r in plain}):
        livre = LIVRES.get(release)
        if not livre:
            order = sorted((r for r in plain if age[r] == release), key=lambda r: (depth[r], r))
            livre = drawn[release] = tirer(rooms, order, foes, floor_spots, depth)
        for rid, col, kind, loot in livre["coffres"]:
            for oid, _ in loot:
                assert cat[oid].get("pret"), "a chest holds %s, whose effect does not work yet" % oid
            R = rooms[rid]
            L.obj("om_coffre", [(R.x0 + col) * T + 16, R.F * T - 32, 32, 32], props={"sorte": kind, "butin": loot})
            counts[kind] += 1
        for rid, col, oid in livre["cles"]:
            assert cat[oid].get("pret")
            R = rooms[rid]
            L.obj("om_objet", [(R.x0 + col) * T + 24, R.F * T - 28, 16, 16], props={"objet": oid, "n": 1})
            keys += 1

    # Each stands on solid ground, nothing on it: a room laid out again must leave it where it is.
    ours = [o for o in L.data["objects"] if o["type"] in ("om_coffre", "om_objet", "om_marchand")]
    # (2.236: a cloud of the Mer de nuages holds its treasure as the ground does)
    solids = [o["rect"] for o in L.data["objects"] if o["type"] in ("solid", "oneway") and o["props"].get("collision", True)]
    others = [o for o in L.data["objects"] if o["type"] not in (
        "om_coffre", "om_objet", "om_marchand", "decor", "light", "emitter", "camera_zone", "secret_area",
        "combat_zone", "dark_zone", "updraft", "current")]  # 2.226 : l'arène d'un champion couvre sa salle, son alcôve comprise ; une zone n'a pas de corps
    # (2.239 : l'orage, le vent qui retient et le courant de la Mer de nuages, des zones aussi)
    for o in ours:
        x, y, w, h = o["rect"]
        floor = -(-(y + h) // T) * T
        on = next((e for e in others if touche(o["rect"], e["rect"])), None)
        # (a wide room's floor is one solid for each cell below: two of them may hold it)
        if on or not all(any(s[1] == floor and s[0] <= c < s[0] + s[2] for s in solids) for c in range(int(x), int(x + w), T // 2)):
            rid = next(r for r, R in rooms.items() if R.x0 * T <= x < R.x1 * T and R.y0 * T <= y < R.y1 * T)
            sys.exit("%s: %s (column %d) %s. What is delivered never moves: change the room added next to it,\n"
                     "or what now lies there. Nothing was written."
                     % (rid, o["type"], x // T - rooms[rid].x0, "has %s on it" % on["type"] if on else "has no floor under it any more"))
    return {"coffres": counts, "cles": keys, "boutique": "epicerie"}, drawn
