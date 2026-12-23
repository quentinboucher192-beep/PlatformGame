#!/usr/bin/env python3
"""Essais seulement. Dans un arbre déjà synchronisé (sync.py <dossier>), remplace les créatures des Racines par celles des
Conduits : conduits.py <dossier>. Substitution brute des noms : elle peut mettre plusieurs avaloirs dans une salle, ce que
combat_aux_conduits (outremonde_salles.py) évite."""
import os, sys
DEPOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
d = os.path.abspath(sys.argv[1])
if os.path.realpath(d) == os.path.realpath(DEPOT):
    sys.exit("un arbre d'essai, jamais le dépôt")
p = d + "/tools/levelgen/outremonde.py"
s = open(p, encoding="utf-8").read()
s = s.replace('GROUND_EASY = ["bogue", "radicelle"]', 'GROUND_EASY = ["fuitard", "rivetin"]')
s = s.replace('GROUND_HARD = ["akene", "akene", "souchard", "marcotte", "souchard", "bogue"]', 'GROUND_HARD = ["grenaillon", "grenaillon", "avaloir", "cornevent", "lichevent", "fuitard"]')
s = s.replace('FLYING = ["samarelle", "phyllie"]', 'FLYING = ["girovanne", "cymbalune"]')
assert "girovanne" in s and "grenaillon" in s and "rivetin" in s
open(p, "w", encoding="utf-8").write(s)
p = d + "/tools/levelgen/outremonde_salles.py"
s = open(p, encoding="utf-8").read()
a = s.index("Le butin piégé")
tete, s = s[:a], s[a:]
for x, y in (("bogue", "fuitard"), ("radicelle", "rivetin"), ("souchard", "avaloir"), ("akene", "grenaillon"), ("marcotte", "cornevent")):
    s = s.replace('"%s"' % x, '"%s"' % y)
open(p, "w", encoding="utf-8").write(tete + s)
