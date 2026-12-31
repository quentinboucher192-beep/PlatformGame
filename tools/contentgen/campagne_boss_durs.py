#!/usr/bin/env python3
"""« Des boss plus durs », la campagne : les boss des planètes, de Drakonys, des Confins et de l'Arène des Échos.

La même passe que pour L'Outremonde (tools/contentgen/outremonde_boss_durs.py, `durcir_fiche`), avec un effet par planète
(EFFETS) : des coups plus forts, au moins deux attaques à effet (poison, brûlure, ralentissement, paralysie), plus de corps
à corps, plus de points de vie, une dernière phase plus rapide ; chaque attaque reste annoncée (jamais sous 0,55 s).

Trois sortes de boss (PROFILS) :
* les gardiens des planètes, les dragons de Drakonys, l'Astrarque : PV × 1,35 à × 1,5 selon la planète, +1 cœur par coup
  (3 au plus), rage à 60 s au plus tard (l'Astrarque reste à 9 étoiles : les 10 sont aux giga-boss) ;
* les giga-boss (huit phases : les Confins, Singularis, le Tricéphale) : PV × 1,25, +1 cœur par coup (3 au plus) ; leur
  vitesse, leur rage (celle de leur dernière phase) et leur chorégraphie restent les leurs : distances, annonces, rythme de
  leurs attaques (les presses du Titan laissent à Nova le temps de gagner la colonne verte, ses vannes celui de l'user) ;
* les échos (l'Arène des Échos du Noyau stellaire et celle de Drakonys) : une seule vie, aucun soin entre eux : leurs coups
  ne frappent pas plus fort, PV × 1,2 ; seulement les effets de leur planète et plus de corps à corps (jamais plus d'étoiles
  que leur original).

Hors de la passe : les raids (Asterion, l'Horloger), le boss du tutoriel, et le Gardien des ronces (`thornwarden`, le premier
boss du jeu, dans sylvanox_01 : son TAS de référence, data/tas/sylvanox_01, et les replays des tests le jouent tel quel ;
son écho de l'Arène des Échos reste aussi le sien, pour ne pas être plus dur que lui).

Les fiches d'avant sont gardées dans tools/contentgen/campagne_boss_base/ et data/enemies/<id>.json en est toujours refait
(jamais durci deux fois). Quand un générateur (guardians.py, drakonys.py, kraken.py…, tools/levelgen/stellar_bosses.py) refait
la fiche d'un de ces boss, la recopier dans campagne_boss_base/ (`--garder <id>`), puis relancer ce script.

    python3 tools/contentgen/campagne_boss_durs.py            # refait les fiches durcies
    python3 tools/contentgen/campagne_boss_durs.py --garder ID  # data/enemies/ID.json devient sa fiche de base

Les chiffres d'avant et d'après (le robot à l'épée simple de tests/test_boss_bench.cpp, COSMIC_BOSS_BENCH=campagne) sont dans
docs/OUTREMONDE.md, « Des boss plus durs : la campagne ».
"""
import json
import os
import shutil
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from outremonde_boss_durs import durcir_fiche  # noqa: E402

ICI = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(ICI))
DATA = os.path.join(ROOT, "data", "enemies")
BASE = os.path.join(ICI, "campagne_boss_base")

# L'ordre des planètes : la marche de la difficulté (les PV des gardiens montent de 0,04 par planète).
ORDRE = ["sylvanox", "glacior", "pyralis", "aethra", "drakonys", "noyau", "confins"]

# Par boss : sa planète, l'effet de ses coups de près, celui de ses tirs.
BOSS = {
    # Sylvanox : la sève et les spores.
    "spore_queen": ("sylvanox", "poison", "poison"),
    "prime_sentinel": ("sylvanox", "poison", "poison"),
    "archon_catacombs": ("sylvanox", "poison", "poison"),
    # Glacior : le froid qui ralentit, l'éclat de glace qui paralyse.
    "cryowyrm": ("glacior", "slow", "stun"),
    "frost_hydra": ("glacior", "slow", "stun"),
    "glaciarch": ("glacior", "slow", "stun"),
    "howling_wyrm": ("glacior", "slow", "stun"),
    # Pyralis : la lave.
    "magmaroth": ("pyralis", "burn", "burn"),
    "ignivore": ("pyralis", "burn", "burn"),
    "forge_core": ("pyralis", "burn", "burn"),
    "crucible_heart": ("pyralis", "burn", "burn"),
    # Aethra : la foudre des aurores, le vent.
    "mycelia": ("aethra", "stun", "slow"),
    "aurorax": ("aethra", "stun", "slow"),
    "pyrogyre": ("aethra", "stun", "slow"),
    "nyxara": ("aethra", "stun", "slow"),
    # Drakonys : chaque dragon son souffle.
    "dragon_braise": ("drakonys", "burn", "burn"),
    "dragon_givre": ("drakonys", "slow", "slow"),
    "dragon_orage": ("drakonys", "stun", "stun"),
    "dragon_ronce": ("drakonys", "poison", "poison"),
    "dragon_abysse": ("drakonys", "slow", "poison"),
    "tricephale": ("drakonys", "burn", "poison"),
    # Le Noyau stellaire.
    "astrarque": ("noyau", "burn", "stun"),
    "singularis": ("noyau", "slow", "stun"),
    # Les Confins.
    "pyrrhax": ("confins", "burn", "burn"),
    "monolithe": ("confins", "stun", "slow"),
    "kraken": ("confins", "slow", "poison"),
    "phenix": ("confins", "burn", "burn"),
    "liche": ("confins", "poison", "slow"),
    "titan": ("confins", "stun", "stun"),
}
# Les échos : ceux de l'Arène des Échos (les seize gardiens, le premier compris) et ceux de Drakonys (les cinq dragons).
ECHOS = ["spore_queen", "prime_sentinel", "archon_catacombs", "cryowyrm", "frost_hydra", "glaciarch",
         "howling_wyrm", "magmaroth", "ignivore", "forge_core", "crucible_heart", "mycelia", "aurorax", "pyrogyre", "nyxara",
         "dragon_braise", "dragon_givre", "dragon_orage", "dragon_ronce", "dragon_abysse"]


def profil(id):
    """(planète, effet de près, effet de loin, sorte) de ce boss, ou None : hors de la passe."""
    if id.startswith("echo_"):
        orig = id[len("echo_"):]
        if orig in ECHOS:
            planete, pres, loin = BOSS[orig]
            return planete, pres, loin, "echo"
        return None
    if id in BOSS:
        planete, pres, loin = BOSS[id]
        return planete, pres, loin, "giga" if id in GIGA else "gardien"
    return None


GIGA = {"pyrrhax", "monolithe", "kraken", "phenix", "liche", "titan", "singularis", "tricephale"}


def durcir(d):
    """La fiche `d` (de base) d'un boss de la campagne, durcie selon son profil ; toute autre fiche, intacte."""
    p = profil(d["id"])
    if not p or not d.get("boss"):
        return d
    planete, pres, loin, sorte = p
    rang = ORDRE.index(planete)
    if sorte == "gardien":
        return durcir_fiche(d, rang, pres, loin, pv=min(1.35 + 0.04 * rang, 1.5), plafond=3)
    if sorte == "giga":
        return durcir_fiche(d, rang, pres, loin, pv=1.25, plafond=3, vitesse=1.0, rage=None, distances=False, annonce=1.0,
                            pres_plus=False, choregraphie=False)
    return durcir_fiche(d, rang, pres, loin, pv=1.2, coups=0, vitesse=1.2, rage=None)


def ids():
    return sorted(list(BOSS) + ["echo_" + e for e in ECHOS])


def main(argv):
    os.makedirs(BASE, exist_ok=True)
    if argv[:1] == ["--garder"]:
        for id in argv[1:]:
            shutil.copyfile(os.path.join(DATA, id + ".json"), os.path.join(BASE, id + ".json"))
            print(id, ": fiche de base gardée")
        return
    for id in ids():
        base = os.path.join(BASE, id + ".json")
        if not os.path.exists(base):  # la première fois : la fiche livrée devient la fiche de base
            shutil.copyfile(os.path.join(DATA, id + ".json"), base)
        with open(base, encoding="utf-8") as f:
            d = json.load(f)
        avant = d["hp"]
        durcir(d)
        with open(os.path.join(DATA, id + ".json"), "w", encoding="utf-8") as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
            f.write("\n")
        print(id, "PV", avant, "->", d["hp"], "(" + profil(id)[3] + ")")


if __name__ == "__main__":
    main(sys.argv[1:])
