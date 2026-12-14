#!/usr/bin/env python3
"""Drakonys, phase 1 : les planches de concept des créatures (sans texte), chaque créature à sa taille
de jeu agrandie ×4 au plus proche voisin, sur un fond sombre neutre.

    python3 tools/assetgen/characters/drakonys_concepts.py DOSSIER [minibosses gigaboss montures ennemis]

N'écrit rien dans assets/ : les planches vont dans DOSSIER (une validation avant les planches animées)."""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))  # tools/assetgen -> `common`


def main(argv):
    from drakonys_common import plate
    out = argv[0]
    only = set(argv[1:])
    os.makedirs(out, exist_ok=True)
    jobs = {
        "minibosses": lambda: __import__("drakonys_minibosses").concept_rows(),
        "gigaboss": lambda: __import__("drakonys_gigaboss").concept_rows(),
        "montures": lambda: __import__("drakonys_mounts").concept_rows(),
        "ennemis": lambda: __import__("drakonys_dragonlets").concept_rows(),
    }
    for name, rows in jobs.items():
        if only and name not in only:
            continue
        path = os.path.join(out, name + ".png")
        plate(rows()).save(path)
        print(path)


if __name__ == "__main__":
    main(sys.argv[1:])
