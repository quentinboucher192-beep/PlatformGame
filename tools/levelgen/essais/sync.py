#!/usr/bin/env python3
"""Essais seulement. Recopie le générateur du dépôt dans un arbre d'essai (outremonde_preuve.py arbre <dossier>), GRID en 14 sur 9.
sync.py <dossier>, puis ESSAI="type:variante[,type:variante]" python3 <dossier>/tools/levelgen/outremonde.py --preuves <fichier>
bâtit ces variantes partout, même éteintes et sans les règles du tirage. Ne pas relancer pendant qu'une preuve lit l'arbre."""
import os, re, shutil, sys
DEPOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
d = os.path.abspath(sys.argv[1])
if os.path.realpath(d) == os.path.realpath(DEPOT):
    sys.exit("un arbre d'essai, jamais le dépôt")
os.makedirs(d + "/tools/levelgen", exist_ok=True)
for f in os.listdir(DEPOT + "/tools/levelgen"):
    if f.endswith((".py", ".txt")):
        shutil.copy(DEPOT + "/tools/levelgen/" + f, d + "/tools/levelgen/")
p = d + "/tools/levelgen/outremonde.py"
s = open(p, encoding="utf-8").read()
GRID = '''GRID = [
    "RRRRRRRRRRRRRR",
    "RRRRRRRRRRRRRR",
    "R...RRSSRR...R",
    "R..RRRRRRRR..R",
    "R.RRRRRRRRRR.R",
    "RRRRRRRRRRRRRR",
    "R.RRRRRRRRRRRR",
    "R..RRRRRRRRR.R",
    "R....RRAAR...R",
]
'''
s, n = re.subn(r'GRID = \[\n(?:    ".*",\n)+\]\n', lambda m: GRID, s, count=1)
assert n == 1
force = '''
import os as _os
if _os.environ.get("ESSAI"):
    _veut = [(a, int(b)) for a, b in (c.split(":") for c in _os.environ["ESSAI"].split(","))]
    def _batir(R, _K=K):
        if R.id in balises:
            return type(_K).batir(_K, R)
        k = sum(1 for r in rooms.values() if r.fiche and r.fiche["type"] != "halte")
        for nom, v in _veut[k % len(_veut):] + _veut[:k % len(_veut)]:
            objets, evenements = L.data["objects"], L.data["events"]
            avant = copy.deepcopy((objets, evenements, L._next, L._ev, R.__dict__)), random.getstate()
            _K.essai = nom, v
            try:
                outremonde_salles.TYPES[nom].batir(_K, R, v)
                return True
            except outremonde_salles.Impossible as e:
                _K.refus[nom + ":" + str(v), str(e)] += 1
            (objets[:], evenements[:], L._next, L._ev, R.__dict__), etat = avant
            L.data["objects"], L.data["events"] = objets, evenements
            random.setstate(etat)
        _K.ordinaires.append(R.id)
        return False
    K.batir = _batir
    K.interdit = lambda R, f: None
'''
anchor = "def typer(R):"
assert anchor in s
s = s.replace(anchor, force + "\n\n" + anchor, 1)
open(p, "w", encoding="utf-8").write(s)
print("arbre synchronisé :", d)
