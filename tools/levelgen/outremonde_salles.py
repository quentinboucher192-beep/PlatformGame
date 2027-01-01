"""L'Outremonde : les types de salles du catalogue validé (docs/OUTREMONDE_SALLES.md), pour les salles des livraisons
1 et suivantes. Ici : le registre, les outils donnés à un type (`K`), le tirage, les vérifications, puis les types.
Appelé par outremonde.py. « Écrire un type de salle », dans le même document, dit tout ce qu'il faut savoir pour en ajouter un.

Une salle bâtie par un type est livrée pour toujours : sa fonction, sa ligne dans le registre et sa fiche au catalogue ne
changent plus ensuite (une variante ou un type de plus : une livraison de plus).
"""
import collections
import copy
import json
import os
import random
import re
import sys

from levelkit import ROOT, T

with open(os.path.join(ROOT, "docs", "media", "outremonde_salles.json"), encoding="utf-8") as f:
    CATALOGUE = json.load(f)
FICHES = {t["id"]: t for t in CATALOGUE["types"]}
REGIONS = {"racines": "Les Racines suspendues",  # les régions du générateur : leur nom au catalogue
           "conduits": "Les Conduits"}         # pas encore bâtie : ses types sont inscrits, aucune salle ne les tire
REGIONS = {r: next(c for c in CATALOGUE["regions"] if c["nom"] == nom) for r, nom in REGIONS.items()}
PREVUS = {r: set(c["types_courants"] + c["types_rares"]) for r, c in REGIONS.items()}
FREQUENCE = {"courant": 30, "régulier": 20, "rare": 10, "unique": 0}  # le poids au tirage, et le plus de salles par région
REPERE = 20  # règle 11 (2.200) : les passages entre deux grands repères, au moins
MONTEE = 0.6  # règle 7 bis (2.200) : combien la distance au Seuil penche le tirage vers les salles tendues
LOIN = 7  # règle 2 : aucune salle de même variante jusque-là (5 au Seuil et au Cœur, le jour où ils en auront)
# Règle 9 : la plus simple variante d'un type est la 1, sauf pour ceux que la règle nomme.
PREMIERE = {"sol_interdit": 4, "grand_puits": 2, "tete_en_bas": 2, "pas_un_bruit": 5, "longue_meche": 3, "dedale_tuyaux": 4, "grande_casse": 2}
MECANIQUES = {"", "lianes", "sous_plateformes", "troncs"}
RECOMPENSES = {"eclats": "shard", "coeur": "heart_container", "coffre": "om_coffre", "objet": "om_objet", "cle": "om_objet",
               "relique": "relic", "tablette": "power_unlock", "raccourci": None, "aucune": None}  # classe : ce que la salle doit alors contenir
SANS_SIGNATURE = {"halte", "etal", "passage_retour", "grand_repere"}  # règle 3 : les exceptions du catalogue (le repère : un tous les REPERE passages, 2.200)

# Ce que chaque objet émet (un autre nom de déclencheur ne dirait rien : l'événement ne partirait jamais).
EMET = {"lever": {"activate", "deactivate"}, "receptor": {"activate", "deactivate"}, "pressure_plate": {"pressed", "released"},
        "combat_zone": {"start", "cleared"}, "enemy": {"killed", "bossDefeated"}, "trigger": {"enter", "exit"},
        "cracked_wall": {"break"}, "hit_block": {"activate", "break"}, "key_door": {"open"}, "color_key": {"collect"},
        "checkpoint": {"checkpoint"},
        **dict.fromkeys(("shard", "heart_container", "relic", "power_unlock", "health_orb", "energy_orb", "om_coffre", "om_objet"), {"collected"}),
        **dict.fromkeys(("power_gate", "color_switch", "bomb", "bounce_pad", "bounce_slope", "boost_pad", "cannon", "pipe", "portal"), {"activate"})}
GARDES = {"shard", "heart_container", "relic", "power_unlock", "om_coffre", "om_objet", "checkpoint"}
COMMANDES = {"lever", "receptor", "pressure_plate", "combat_zone", "enemy", "trigger", "color_key", "bomb", "energy_orb"}
PORTES = {"door", "key_door", "cracked_wall"}
SOL_QUI_CHANGE = {"crumble_platform", "vanish_floor", "moving_platform", "beat_platform", "damage_zone", "gravity_zone", "tide"}

TYPES = {}
Type = collections.namedtuple("Type", "batir depuis tension combat forme")
ETEINT = 999  # une variante écrite et prouvée, qu'aucune livraison n'a encore allumée : le tirage ne garde que 0 < depuis <= livraison


def type_de_salle(depuis=(1,), tension=1, combat=False, forme=None):
    """Inscrit une fonction (K, R, v) sous son nom, un identifiant du catalogue. `depuis` : la livraison à partir de laquelle
    existe chaque variante, de la 1 à la 5 au plus (0 : pas encore écrite ; la plus simple vient en premier) ; `tension` : 0 repos, 1 calme, 2 effort, 3 pression ;
    `forme` : "haute" ou "large" s'il lui faut au moins deux cases dans ce sens."""
    def inscrire(f):
        nom = f.__name__
        assert nom in FICHES, "%s n'est pas au catalogue (docs/media/outremonde_salles.json)" % nom
        assert any(nom in p for p in PREVUS.values()), "%s n'est prévu dans aucune région du générateur" % nom
        assert nom not in TYPES and 1 <= len(depuis) <= len(FICHES[nom]["variantes"]) and min(depuis) >= 0 and 0 <= tension <= 3, nom
        v = PREMIERE.get(nom, 1)
        assert depuis[v - 1:] and depuis[v - 1] == min(filter(None, depuis), default=-1), "%s : la première écrite est la variante %d (règle 9)" % (nom, v)
        assert forme in (None, "haute", "large"), nom
        assert all(d == ETEINT or d < ETEINT // 2 for d in depuis), "%s : une livraison ne s'approche jamais d'ETEINT, une variante éteinte ne serait plus sûre de l'être" % nom
        TYPES[nom] = Type(f, tuple(depuis), tension, combat, forme)
        return f
    return inscrire


class Impossible(Exception):
    """Ce type ne tient pas dans cette salle : le tirage remet tout comme avant et essaie le suivant."""


def ids(s):
    return [i for i in re.split(r"[,;\s]+", s or "") if i]


def props(o):
    return o.get("props") or {}


class K:
    """Ce qu'un type reçoit : les outils du générateur (outremonde.py les donne) et les aides ci-dessous."""
    Impossible = Impossible

    def __init__(self, **outils):
        self.__dict__.update(outils)
        self.essai = None                       # (type, variante) en train de se bâtir
        self.refus = collections.Counter()      # (type, raison) : pourquoi il n'est pas là
        self.ordinaires = []                    # les salles qu'aucun type n'a prises

    # ------------------------------------------------------------------------------------------- ce que dit une salle
    def fiche(self, R, mecanique="", *, recompense, mortelle=False, ferme=False):
        """Obligatoire. `mecanique` : celle de la région que la salle emploie ; `ferme` : elle enferme Nova."""
        nom, v = self.essai
        assert mecanique in MECANIQUES and recompense in RECOMPENSES, "%s : %s, %s" % (nom, mecanique, recompense)
        f = {"type": nom, "variante": v, "mecanique": mecanique, "tension": TYPES[nom].tension, "recompense": recompense,
             "mortelle": mortelle, "ferme": ferme}
        raison = self.interdit(R, f)
        if raison:
            raise Impossible(raison)
        R.fiche, R.noms = f, self.passages(R)

    def reussie(self, R, source, trigger, retirer=(), changer=None):
        """La fin de la salle : l'événement qui la réussit, ce qui disparaît alors, ce qui change ({id: propriétés})."""
        assert not R.reussie, "%s : une seule fin par salle" % R.id
        retirer = list(retirer)
        for i in list(retirer):  # une embuscade part avec ses créatures
            if self.objet(i)["type"] == "combat_zone":
                retirer += [e for e in ids(props(self.objet(i)).get("waves")) if e not in retirer]
        R.reussie = {"source": source, "trigger": trigger, "objets": {**dict.fromkeys(retirer), **(changer or {})}}

    def preuve(self, R, nom, depart, arrivee, etapes=(), mode="ANY_PERCENT", pouvoirs=(), remplace=(), marge=None):
        """Une course que le solveur doit trouver. `depart`, `arrivee` : un passage, un id, ou (x, y) en tuiles, comme partout ici ;
        `remplace` : [(id, ce qui change dans cet objet : {"props": {…}}, {"type": …})]."""
        p = {"nom": nom, "depart": self.lieu(R, depart), "arrivee": self.lieu(R, arrivee), "etapes": list(etapes), "mode": mode,
             "pouvoirs": list(pouvoirs), "remplace": []}
        for i, par in remplace:
            o = copy.deepcopy(self.objet(i))
            p["remplace"].append({"id": i, "par": {**o, **par, "props": {**props(o), **par.get("props", {})}}})
        R.preuves["preuves"].append({**p, **({"marge": marge} if marge else {})})

    def sans(self, R, retirer, hors_atteinte):
        """L'anti-contournement : ces objets ôtés, ces cibles ne doivent plus pouvoir être atteintes."""
        R.preuves["sans"].append({"retirer": list(retirer), "hors_atteinte": list(hors_atteinte)})

    # ---------------------------------------------------------------------------------------------------- pour bâtir
    def objet(self, i):
        return next(o for o in self.L.data["objects"] if o["id"] == i)

    def lieu(self, R, ou):
        return ou if isinstance(ou, str) else "%g,%g" % (ou[0] - R.x0, ou[1] - R.y0)  # compté depuis le coin de la salle

    def passages(self, R):
        """Les passages de la salle, nommés comme le fait la preuve : {nom: (x, y)}. O0…, E0… (portes, de haut en bas : le bord
        de la salle et la ligne où l'on marche), H0… (plafond), B0… (sol) : de gauche à droite, la première colonne du trou."""
        lieux = {"O": [(R.X0, y) for c, y in R.doors if c == "w"], "E": [(R.x1, y) for c, y in R.doors if c == "e"],
                 "H": [(x, R.Y0) for x, w in R.holes if w == "n"], "B": [(x, R.F) for x, w in R.holes if w == "s" and x != getattr(R, "couture", None)]}
        return {"%s%d" % (c, i): l for c, ls in lieux.items() for i, l in enumerate(sorted(ls))}

    def preuves(self, R):
        """Les preuves de la salle, ses passages sous leur nom d'aujourd'hui : un passage ajouté depuis décale les numéros."""
        noms = {l: n for n, l in self.passages(R).items()}
        neuf = lambda s: re.sub(r"\b[OEHB]\d+\b", lambda m: noms[R.noms[m[0]]] if m[0] in R.noms else m[0], s)
        return {**R.preuves, "preuves": [{**p, **{c: neuf(p[c]) for c in ("nom", "depart", "arrivee")}} for p in R.preuves["preuves"]]}

    def calme(self, R, x0, y0, x1, y1):
        """Le décor tiré au sort ne pose aucune plante ici : un levier, une lampe, une porte se voient."""
        R.calmes.append([x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T])

    def alcove(self, R, w=14, h=8, devant=3, haut=None):
        """Une niche fermée au sol contre un mur sans porte : `w` tuiles dedans et une pour la porte, que le type pose lui-même
        (L.door(xd, R.F - h, h)). `devant` tuiles restent libres et réservées devant elle, sur `haut` tuiles (h par
        défaut). Rend (colonne de la porte, x0 et x1 du dedans, sens : 1 si la salle est à droite de la porte, -1 sinon)."""
        F, haut = R.F, haut or h
        for cote in random.sample("we", 2):
            sens = 1 if cote == "w" else -1
            x0 = R.X0 if sens > 0 else R.x1 - w - 1
            x1 = x0 + w + 1
            d0, d1 = (x1, x1 + devant) if sens > 0 else (x0 - devant, x0)
            if not R.free(x0, F - h - 3, x1, F) or not R.free(d0, F - haut, d1, F):
                continue
            self.L.solid(x0, F - h - 1, x1, F - h, self.ROCK)  # le toit, porte comprise
            R.take(x0, F - h - 3, x1, F)  # et rien ne se pose dessus
            R.take(d0, F - haut, d1, F)
            xd = x1 - 1 if sens > 0 else x0
            self.calme(R, x0, F - h, x1, F)
            return xd, (x0 if sens > 0 else x0 + 1), (x1 - 1 if sens > 0 else x1), sens
        raise Impossible("pas de place pour la niche")

    # ---------------------------------------------------------------------------------------------------- le tirage
    def fiches(self, sauf=None):
        """Les salles qui ont un type ; l'antre livré compte comme le sien (il enferme, il est sous pression)."""
        out = {r: X.fiche for r, X in self.rooms.items() if X.fiche and r != sauf}
        out["antre"] = {"type": "antre_du_gardien", "variante": 1, "mecanique": "", "tension": 3, "recompense": "coeur",
                        "mortelle": False, "ferme": True}
        return out

    def rang(self, r):
        return self.age[r], self.depth[r], r

    def tendues(self, r, fiches, vues=()):
        """La plus longue suite de salles de tension 2 ou 3 qui passe par r (depuis r seulement, une fois en route)."""
        bras = sorted(self.tendues(n, fiches, (*vues, r)) for n in self.way[r]
                      if n not in vues and fiches.get(n, {}).get("tension", 1) >= 2)
        return 1 + sum(bras[-1:] if vues else bras[-2:])

    def interdit(self, R, f):
        """La règle du catalogue qui empêche cette fiche ici, ou None. Une fiche encore à compléter (avant de bâtir) n'est
        jugée que sur ce qu'elle dit. Les règles qui comptent (parts, premières fois) ne regardent que les salles d'avant."""
        r, nom, v, t = R.id, f["type"], f["variante"], TYPES[f["type"]]
        fiches = self.fiches(sauf=r)
        if os.environ.get("OM_FORCE"):  # essais (2.200.0) : les salles livrées et les nouvelles ne se voient pas
            neuf = max(self.age.values())
            fiches = {n: g for n, g in fiches.items() if n == "antre" or (self.age[n] == neuf) == (self.age[r] == neuf)}
        avant = [g for n, g in fiches.items() if self.rang(n) < self.rang(r)]
        voisines = [fiches[n] for n in self.way[r] if n in fiches]
        meme = [g for g in avant if g["type"] == nom]
        impose = nom == "halte"  # elle vient avec sa balise, on ne la tire pas : ni part, ni distance de variante
        # 2.248 : une bête par variante et par région (champion, seigneur) ; les arènes des Conduits ne répètent pas celles
        # des Racines : ni signature ni part ne les comptent (outremonde_conduits.SALLES_BOSS)
        arene = nom in ("champion", "seigneur") and self.region(r) in ARENES_PROPRES  # (les Conduits, l'Archipel)
        # 1er janvier : les arènes des Jardins à l'envers sont celles de leurs propres bêtes (outremonde_jardins.BOSS), dans
        # leur terre et leurs treilles : venues après toutes les autres régions, la signature les refuserait partout
        arene = arene or (nom in ("champion", "seigneur") and self.region(r) == "jardins")
        arene = arene or nom in ("champion", "seigneur") and self.region(r) == "coeur"  # 1er janvier : ses dix bêtes à elle
        # 1er janvier : celles des Galeries non plus (outremonde_galeries.BOSS, après les Sables et les Conduits)
        arene = arene or nom in ("champion", "seigneur") and self.region(r) == "galeries"
        dans = {n for n in self.rooms if self.region(n) == self.region(r) and self.age[n] <= self.age[r]}
        nouvelles = sum(self.age[n] >= 1 for n in dans)
        if any(fiches[n]["type"] == nom for n in self.proches(r, 2) if n in fiches):
            return "règle 1 (même type à 2 passages ou moins)"
        if not impose and any((fiches[n]["type"], fiches[n]["variante"]) == (nom, v) for n in self.proches(r, LOIN) if n in fiches):
            return "règle 2 (même variante à moins de %d passages)" % (LOIN + 1)
        if nom not in SANS_SIGNATURE and not arene and "mecanique" in f and sum((g["variante"], g["mecanique"]) == (v, f["mecanique"]) for g in meme) >= 2:
            return "règle 3 (signature déjà prise 2 fois)"
        if not impose and not arene:
            # Les parts se jugent sur la région finie : d'ici là, 5 salles par type et 2 par variante passent toujours.
            part = FREQUENCE[FICHES[nom]["frequence"]] or len(dans) // 30  # « unique » : un repère pour 30 salles (règle 11)
            if len(meme) >= part or len(meme) + 1 > max(5, 0.12 * len(dans)):
                return "règle 4 (part du type)"
            if sum(g["variante"] == v for g in meme) + 1 > max(2, 0.03 * len(dans)):
                return "règle 4 (part de la variante)"
        if t.tension == 3 and any(g["tension"] == 3 for g in voisines):
            return "règle 8 (deux salles de tension 3 côte à côte)"
        if t.tension >= 2 and self.tendues(r, fiches) > 3:
            return "règle 8 (4 salles de suite sans repos)"
        if not meme and (v != PREMIERE.get(nom, 1) or f.get("mortelle")):
            return "règle 9 (la première salle d'un type est la plus simple)"
        gain = f.get("recompense")
        if gain and gain != "aucune" and any(g["recompense"] == gain for g in voisines):
            return "règle 13 (même récompense que la salle d'à côté)"
        if gain == "aucune" and not impose and len(self.way[r]) == 1:
            return "règle 13 (une impasse finit par une récompense)"
        if t.combat and sum(TYPES[g["type"]].combat for g in avant if g["type"] in TYPES) + 1 > max(1, 0.3 * nouvelles):
            return "règle 14 (plus de 3 salles de combat sur 10)"
        if f.get("ferme") and any(fiches[n]["ferme"] for n in self.proches(r, 5) if n in fiches):
            return "règle 14 (deux salles qui enferment à moins de 6 passages)"
        return None

    def batir(self, R):
        """Un type du catalogue pour cette salle ; False, tout étant comme avant, si aucun ne convient. Ne dépend que de ce
        nom de salle, des salles déjà bâties et des types de sa livraison : chaque type a son propre tirage."""
        cases = dict(zip(("large", "haute"), R.cases))

        def hasard(*quoi):
            return random.Random("outremonde 2191 type " + " ".join(map(str, (R.id, *quoi)))).random()
        L, liv = self.L, self.age[R.id]
        choix = {n: [v for v, d in enumerate(t.depuis, 1) if 0 < d <= liv] for n, t in TYPES.items() if n in PREVUS[self.region(R.id)]}
        force = {n.strip(): [int(v) for v in vs.split(",") if v.strip()] for n, _, vs in
                 (e.partition(":") for e in os.environ.get("OM_FORCE", "").split(";") if e.strip())}
        if force and liv == max(self.age.values()):  # essais seulement, OM_FORCE="type:1,2;autre" : le tirage des salles
            # nouvelles ne connaît que ces types (et ces variantes) ; une salle livrée garde le sien (2.200.0)
            choix = {n: [v for v in vs if not force.get(n) or v in force[n]] for n, vs in choix.items()
                     if n in force or n == "halte" and R.id in self.balises}
        poids = {n: FREQUENCE[FICHES[n]["frequence"]] for n, vs in choix.items() if vs}
        if liv >= 1:
            # Règle 7 bis (2.200) : la tension monte avec la distance au Seuil. Près, le tirage préfère le calme ; loin,
            # l'effort et la pression. Les salles livrées avant (release 0) gardent leur tirage à l'octet.
            u = self.eloignement(R.id)
            poids = {n: p * max(0.25, 1 + MONTEE * (u - 0.5) * (TYPES[n].tension - 1.5)) for n, p in poids.items()}
        faites = set()
        if R.id in self.balises:
            noms = [n for n in poids if n == "halte"]
        else:
            noms = sorted((n for n, p in poids.items() if p and n != "halte"), key=lambda n: hasard(n) ** (1 / poids[n]), reverse=True)
            # Règle 11 (2.200) : un type « unique » (le grand repère) est essayé d'abord, là où aucun n'est à moins de REPERE passages.
            fiches = self.fiches(sauf=R.id)
            noms = [n for n, vs in choix.items() if vs and FICHES[n]["frequence"] == "unique" and not any(
                fiches[m]["type"] == n for m in self.proches(R.id, REPERE) if m in fiches)] + noms
            if liv >= 2:
                # Règle 15 (2.201) : une livraison montre ce qu'elle apporte. Dans ses salles, un type dont une variante
                # arrive avec elle et n'y est pas encore bâtie passe avant les autres (après un grand repère). Les salles
                # livrées avant gardent leur tirage : seules celles de cette livraison le voient.
                faites = {(f["type"], f["variante"]) for n, f in fiches.items() if n != "antre" and self.age.get(n) == liv}
                neuves = {n for n in noms if any(d == liv and (n, v) not in faites for v, d in enumerate(TYPES[n].depuis, 1))}
                noms.sort(key=lambda n: (FICHES[n]["frequence"] != "unique", n not in neuves))
            noms.sort(key=lambda n: not TYPES[n].forme)  # une grande salle est d'abord à ceux qui en demandent une
        for nom in [n for n in noms if cases.get(TYPES[n].forme, 2) < 2]:
            self.refus[nom, "demande une salle " + TYPES[nom].forme] += 1
            noms.remove(nom)
        for nom in noms:
            for v in sorted(choix[nom], key=lambda v: (nom == "halte" and self.interdit_variante(R, nom, v),
                                                       liv >= 2 and not (TYPES[nom].depuis[v - 1] == liv and (nom, v) not in faites),
                                                       hasard(nom, v))):
                raison = self.interdit(R, {"type": nom, "variante": v})
                if not raison:
                    objets, evenements = L.data["objects"], L.data["events"]
                    avant = copy.deepcopy((objets, evenements, L._next, L._ev, R.__dict__)), random.getstate()
                    self.essai = nom, v
                    try:
                        TYPES[nom].batir(self, R, v)
                        if not R.fiche:
                            sys.exit("%s : %s n'a pas appelé K.fiche (aucune salle vide). Rien n'a été écrit." % (R.id, nom))
                        return True
                    except Impossible as e:
                        raison = str(e)
                    (objets[:], evenements[:], L._next, L._ev, R.__dict__), etat = avant
                    L.data["objects"], L.data["events"] = objets, evenements
                    random.setstate(etat)
                self.refus[nom, raison] += 1
        self.ordinaires.append(R.id)
        return False

    def eloignement(self, r):
        """De 0 (la salle de sa livraison la plus proche du Seuil, dans sa région) à 1 (la plus loin)."""
        if not hasattr(self, "_loin"):
            self._loin = {}
        cle = self.age[r], self.region(r)
        if cle not in self._loin:  # a livraison at a time: the rooms of a later one have no depth yet
            d = [self.depth[n] for n in self.rooms if n in self.depth and (self.age[n], self.region(n)) == cle]
            self._loin[cle] = min(d), max(d)
        lo, hi = self._loin[cle]
        return (self.depth[r] - lo) / (hi - lo) if hi > lo else 0.5

    def interdit_variante(self, R, nom, v):
        """Une halte de la même variante trop près (règle 2) : à éviter quand une autre est écrite."""
        fiches = self.fiches(sauf=R.id)
        return any((fiches[n]["type"], fiches[n]["variante"]) == (nom, v) for n in self.proches(R.id, LOIN) if n in fiches)

    # ------------------------------------------------------------------------------------------------ les vérifications
    def verifier(self):
        """Les salles typées, une fois le monde construit et les noms gardés posés. Une faute : rien n'est écrit."""
        typees = sorted((r for r in self.fiches() if r != "antre"), key=self.rang)
        fautes = []
        for r in typees:
            R = self.rooms[r]
            raison = self.interdit(R, R.fiche)
            fautes += ["%s (%s) : %s" % (r, R.fiche["type"], f) for f in ([raison] if raison else []) + self.controler(R)]
        lignes = []
        for region in REGIONS:
            ici = [r for r in typees if self.region(r) == region]
            compte = collections.Counter(self.rooms[r].fiche["type"] for r in ici)
            vaines = [r for r in self.ordinaires if self.region(r) == region]
            if not ici and not vaines:
                continue
            uniques = [n for n in REGIONS[region]["exclusifs"] if n in compte]
            if len(ici) >= 150 and (len(compte) < 18 or len(uniques) < 2):  # en dessous, on ne peut pas encore les demander
                fautes.append("%s : règles 5 et 6, %d types (18 au moins), %d exclusifs (2 au moins)" % (region, len(compte), len(uniques)))
            lignes.append("types : %d salles bâties d'après le catalogue (%s) ; %d salles ordinaires faute de type possible" % (
                len(ici), ", ".join("%s %d" % c for c in sorted(compte.items())), len(vaines)))
            for liv in sorted({self.age[r] for r in ici if self.age[r] >= 1}):
                for sans_haltes in (False, True):  # règle 7 bis : la tension moyenne, du plus près du Seuil au plus loin
                    tiers = [[], [], []]
                    for r in ici:
                        if self.age[r] == liv and not (sans_haltes and self.rooms[r].fiche["type"] == "halte"):
                            tiers[min(2, int(3 * self.eloignement(r)))].append(self.rooms[r].fiche["tension"])
                    lignes.append("tension (livraison %d%s) : près %s, milieu %s, loin %s" % (liv, ", haltes à part" if sans_haltes else "", *(
                        "%.2f" % (sum(x) / len(x)) if x else "-" for x in tiers)))
            # Affichées seulement : la 5, la 6 et la 11 n'ont de sens que dans une grande région, la 7 et la 15 sont des buts.
            troupe = {r: sorted(props(o)["enemy"] for o in self.rooms[r].objets if o["type"] == "enemy") for r in ici}
            combat = {r for r in ici if TYPES[self.rooms[r].fiche["type"]].combat}
            repetees = [r for r in ici if troupe[r] and any(n != r and troupe[n] == troupe[r] and ({n, r} <= combat or n in self.proches(r, 7)) for n in ici)]
            lignes.append("  règles à suivre : %d types différents sur 18, exclusifs %d sur 2, repères %d (1 pour 30 salles), "
                          "%d suites de 5 salles sans rien de neuf, %d salles à la troupe déjà vue" % (
                              len(compte), len(uniques), sum(compte[n] for n in ("grand_repere", "champion", "epreuve_du_pouvoir")),
                              sum(self.rien_de_neuf(r) for r in ici), len(repetees)))
        for nom in sorted({n for n, _ in self.refus}):
            lignes.append("  %s, écarté : %s" % (nom, ", ".join("%s %d" % (q, n) for (t, q), n in self.refus.most_common() if t == nom)))
        if fautes:
            sys.exit("%d fautes dans les salles du catalogue :\n  %s\nRien n'a été écrit." % (len(fautes), "\n  ".join(fautes)))
        return lignes

    def rien_de_neuf(self, r):
        """Règle 7 : r finit une suite de cinq salles typées, sur le chemin depuis le Seuil, sans signature nouvelle."""
        chemin = []
        while r:
            if self.rooms[r].fiche:
                chemin.insert(0, tuple(self.rooms[r].fiche[c] for c in ("type", "variante", "mecanique")))
            r = self.parent[r]
        return len(chemin) >= 5 and all(s in chemin[:len(chemin) - 5 + i] for i, s in enumerate(chemin[-5:]))

    def controler(self, R):
        """Ce qu'une salle dit d'elle-même tient debout : ses objets, ses liens, sa fin, et le chemin vers ses trésors."""
        objs = {o["id"]: o for o in R.objets}
        evs, fautes = R.evenements, []
        cite = lambda i: "%s (%s)" % (i, objs[i]["type"]) if i in objs else i
        for i, o in objs.items():
            if o["rect"][2] <= 0 or o["rect"][3] <= 0:
                fautes.append("%s a une largeur ou une hauteur nulle : %s" % (cite(i), o["rect"]))
            for cle in ("targets", "doors", "waves", "link", "liquid", "master"):
                for c in ids(props(o).get(cle)):
                    if c not in objs:
                        fautes.append("%s vise %s, qui n'est pas dans la salle (un objet gardé ne se vise que par un événement)" % (cite(i), c))
        for e in evs:
            if e["source"] not in objs or e["trigger"] not in EMET.get(objs[e["source"]]["type"], ()):
                fautes.append("un événement attend « %s » de %s, qui ne l'émet pas" % (e["trigger"], cite(e["source"])))
            for a in e["actions"]:
                fautes += ["un événement vise %s, qui n'est pas dans la salle" % c for c in ids(a.get("target")) if c not in objs]
        attendu = RECOMPENSES[R.fiche["recompense"]]
        if attendu and not any(o["type"] == attendu for o in objs.values()):
            fautes.append("récompense « %s » annoncée, aucun objet %s" % (R.fiche["recompense"], attendu))
        if any(o["type"] == "combat_zone" and ";" in props(o).get("waves", "") for o in objs.values()) and \
                not any(o["type"] in SOL_QUI_CHANGE for o in objs.values()):
            fautes.append("règle 14 : des vagues sur un sol fixe")
        # La fin de la salle (docs/OUTREMONDE.md, « Les salles réussies »).
        fin = R.reussie or {"source": None, "trigger": None, "objets": {}}
        if R.reussie:
            if fin["source"] not in objs or fin["trigger"] not in EMET.get(objs[fin["source"]]["type"], ()):
                fautes.append("la fin attend « %s » de %s, qui ne l'émet pas" % (fin["trigger"], cite(fin["source"])))
            for i, p in fin["objets"].items():
                if i not in objs:
                    fautes.append("la fin change %s, qui n'est pas dans la salle" % i)
                elif p and p.get("used") and not {**props(objs[i]), **p}.get("oneShot"):
                    fautes.append("la fin laisse %s « used » sans « oneShot » : on pourrait encore le tirer" % cite(i))
                elif p and p.get("open"):
                    fautes += ["la fin laisse %s ouverte, mais %s peut la refermer : la retirer" % (cite(i), cite(j)) for j, o in objs.items()
                               if fin["objets"].get(j, 0) is not None and i in ids(props(o).get("targets")) + ids(props(o).get("doors"))]
                    fautes += ["la fin laisse %s ouverte, mais un événement de %s peut la refermer : la retirer" % (cite(i), cite(e["source"])) for e in evs
                               if fin["objets"].get(e["source"], 0) is not None and any(a["type"] in ("toggle", "close", "activate") and i in ids(a.get("target"))
                                                                                       for a in e["actions"])]
        for e in evs:
            for a in e["actions"]:
                for c in ids(a.get("target")):
                    if a["type"] == "spawn" and c in objs and objs[c]["type"] in GARDES and props(objs[c]).get("hidden") and e["trigger"] != "bossDefeated" \
                            and ((e["source"], e["trigger"]) != (fin["source"], fin["trigger"]) or (fin["objets"].get(c) or {}).get("hidden") is not False):
                        fautes.append("%s est caché : la fin de la salle doit être ce qui le montre, avec {\"hidden\": False}" % cite(c))
        return fautes + (self.chemin(R, objs, evs) if not fautes else [])

    def chemin(self, R, objs, evs):
        """Portes fermées, ce qui est atteint ouvre ce qu'il commande, et ainsi de suite. Sans les sauts : ce qui est dit
        hors d'atteinte l'est sûrement, ce qui est atteint reste à prouver (tools/levelgen/outremonde_preuve.py)."""
        def cases(o):
            x, y, w, h = o["rect"]
            return {(a, b) for a in range(int(x // T), int(-(-(x + w) // T))) for b in range(int(y // T), int(-(-(y + h) // T)))}
        rayon = lambda b, m: max(m["rect"][0] - b[0], 0, b[0] - m["rect"][0] - m["rect"][2]) ** 2 + max(m["rect"][1] - b[1], 0, b[1] - m["rect"][1] - m["rect"][3]) ** 2
        murs = set().union(*(cases(o) for o in objs.values() if o["type"] == "solid" and props(o).get("collision", True)))
        fermees = {i: cases(o) for i, o in objs.items() if o["type"] in PORTES and not props(o).get("open")}
        for i in list(fermees):  # la clé de couleur est ailleurs dans le monde : elle y sera trouvée
            if objs[i]["type"] == "key_door" and not any(o["type"] == "color_key" and props(o)["color"] == props(objs[i])["color"] for o in objs.values()):
                del fermees[i]
        seuils = [(min(x, R.x1 - 1), max(y - 1, R.Y0)) for x, y in self.passages(R).values()]

        def atteint():
            bloque = murs.union(*fermees.values())
            vus, todo = set(seuils[:1]), seuils[:1]
            while todo:
                x, y = todo.pop()
                suite = [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
                for a, b in liens:
                    if (x, y) in a:
                        suite += b
                for c in suite:
                    if c not in vus and c not in bloque and R.X0 <= c[0] < R.x1 and R.Y0 <= c[1] < R.F:
                        vus.add(c)
                        todo.append(c)
            return vus
        # Une bouche de tuyau est pleine : on passe par la tuile devant elle.
        autour = lambda o: {(x + a, y + b) for x, y in cases(o) for a, b in ((0, 0), (0, -1), (0, 1))}
        liens = [(autour(o), autour(objs[props(o)["link"]])) for o in objs.values() if o["type"] in ("pipe", "portal")]
        vus = atteint()
        if any(s not in vus for s in seuils):
            return ["règle 16 : une porte fermée ou un mur barre le passage entre deux sorties"]
        faits, compte = set(), collections.defaultdict(set)

        def ouvre(i, par):
            o = objs[i]
            if o["type"] == "circuit":
                compte[i].add(par)
                if len(compte[i]) >= props(o).get("need", 2) and i not in faits:
                    faits.add(i)
                    for c in ids(props(o)["targets"]):
                        ouvre(c, i)
            elif i in fermees:
                del fermees[i]
        while True:
            nouveaux = [i for i, o in objs.items() if o["type"] in COMMANDES and i not in faits and cases(o) & vus]
            if not nouveaux:
                break
            for i in nouveaux:
                faits.add(i)
                o, p = objs[i], props(objs[i])
                for c in ids(p.get("targets")) + ids(p.get("doors")):
                    ouvre(c, i)
                for e in evs:
                    if e["source"] == i:
                        for a in e["actions"]:
                            if a["type"] in ("open", "toggle", "activate", "break"):
                                for c in ids(a.get("target")):
                                    ouvre(c, (a.get("params") or {}).get("by", i))
                centre = o["rect"][0] + o["rect"][2] / 2, o["rect"][1] + o["rect"][3] / 2
                for c in [c for c in fermees if (o["type"] == "color_key" and objs[c]["type"] == "key_door" and props(objs[c])["color"] == p["color"])
                          or (o["type"] == "bomb" and objs[c]["type"] == "cracked_wall" and rayon(centre, objs[c]) <= p.get("radius", 80) ** 2)]:
                    del fermees[c]
            vus = atteint()
        return ["%s : rien de ce qu'on atteint ne l'ouvre" % i for i in fermees] + \
               ["%s (%s) est hors d'atteinte" % (i, o["type"]) for i, o in objs.items()
                if o["type"] in GARDES | COMMANDES and i not in faits and not cases(o) & vus]


# ---------------------------------------------------------------------------------------------------- les types de salles
# Une fonction par type : bâtir la salle entière, ou lever K.Impossible. Le nom de la fonction est l'identifiant du catalogue.

RENSEIGNEMENTS = [
    "Un levier à compte à rebours ne tient sa porte que quelques secondes : repère le chemin avant de le tirer.",
    "Derrière une porte à compte à rebours, un second levier la garde ouverte.",
    "Toucher une balise rend tous les cœurs, et c'est là que Nova revient après une chute.",
]


@type_de_salle(depuis=(1,), tension=0)
def halte(K, R, v):
    """La clairière : une balise au bord du chemin, de la lumière, un renseignement vrai, aucune créature."""
    L, x = K.L, R.balise
    if x is None:
        raise K.Impossible("pas de balise ici")
    K.fiche(R, recompense="aucune")
    L.sign(x + 7, R.F, random.choice(RENSEIGNEMENTS))
    K.calme(R, x - 2, R.F - 4, x + 9, R.F)
    for dx in (-5, 3.5, 12):
        L.light(x + dx, R.F - 5, "#ffd98a", 130, 0.08)
    L.emitter(R.X0, R.F - 12, R.x1, R.F, "falling_leaves", 0.8)
    K.tiers(R, top_limit=R.F - 12 if R.cases[1] == 1 else None)


@type_de_salle(depuis=(1,), tension=2)
def porte_qui_se_referme(K, R, v):
    """Préparer la course : un pan de racines coupe la route de la niche. On passe par-dessus, un levier sans chrono ouvre
    la herse à son pied ; on revient tirer le levier à chrono, et on court. Au fond, un second levier garde la porte ouverte."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, h, pan = K.L, R.F, 8, 24
    xd, x0, x1, s = K.alcove(R, w=12, h=h, devant=20, haut=pan + 4)

    def bande(a, b):  # de a à b tuiles devant la porte de la niche
        return (xd + 1 + a, xd + 1 + b) if s > 0 else (xd - b, xd - a)
    loins = [x + 2 for x in K.floor_spots(R, 4) if 30 <= abs(x + 2 - xd) <= 50]  # plus loin, passer par-dessus pendant le chrono deviendrait facile
    if not loins:
        raise K.Impossible("pas de place pour la course")
    K.fiche(R, recompense="eclats")
    # Le pan, sans prise : on ne le passe que par ses branches, du côté de la salle.
    px0, px1 = bande(8, 10)
    K.objet(L.solid(px0, F - pan, px1, F - 5, K.ROCK))["props"]["grip"] = False
    for i in range(1, pan // 4 + 1):
        L.oneway(*(bande(14, 19) if i % 2 else bande(10, 15)), F - 4 * i, K.BRANCH)
    herse = L.door(px0, F - 5, 5)
    xr = sum(bande(3, 5)) / 2
    raccourci = L.lever(xr, F, herse)
    # La course.
    porte = L.door(xd, F - h, h)
    circuit = L.circuit((x0 + x1) / 2, F - h, porte, need=1)  # un levier OU l'autre tient la porte
    xl = min(loins, key=lambda x: abs(abs(x - xd) - 42))
    chrono = L.timed_lever(xl, F, circuit, duration=round(abs(xl - xd) / 9.4 * 1.45 + 1, 1))  # 9,4 tuiles/s
    R.take(xl - 3, F - 4, xl + 3, F)
    dedans = L.lever(x0 + 2 if s > 0 else x1 - 2, F, circuit)
    n = len(L.data["objects"])
    L.shards_line(x0 + 4 if s > 0 else x0 + 1.5, F - 1.5, x1 - 1.5 if s > 0 else x1 - 4, F - 1.5, 8)
    tresor = [o["id"] for o in L.data["objects"][n:]]
    L.light((x0 + x1) / 2, F - 4, "#ffd98a", 90, 0.1)
    for x in (xr, xl, px0 + 1):
        K.calme(R, x - 2, F - 5, x + 2, F)
    for x in (xr, xl):
        L.light(x, F - 3, "#7cf0a8", 60, 0.1)
    K.tiers(R, top_limit=F - 12)
    tire = {"used": True, "oneShot": True}
    K.reussie(R, dedans, "activate", retirer=[porte, herse], changer=dict.fromkeys([raccourci, chrono, dedans], tire))
    haut = (sum(bande(8, 10)) / 2, F - pan)
    K.preuve(R, "du haut du pan au raccourci", haut, raccourci)  # en deux temps : le solveur fonce droit sur son but
    for p in K.passages(R):
        K.preuve(R, "le haut du pan depuis " + p, p, haut)
        K.preuve(R, "course depuis " + p, p, dedans, etapes=[chrono], mode="HUNDRED_PERCENT", marge=0.7,
                 remplace=[(herse, {"props": {"open": True}})])
    K.sans(R, [chrono], tresor + [dedans])


# ------------------------------------------------------------------------------------------------ Les portes en bascule
# Chaque levier OUVRE certaines portes et en FERME d'autres (un événement « open » + « close », jamais « toggle ») : le
# dernier levier qui touche une porte décide. Tirer les leviers dans le bon ordre réussit donc depuis n'importe quel état
# des portes (une sauvegarde relue ne garde que les portes ouvertes : aucun état ne bloque). Le contrôle d'accès ne suit
# pas un levier qui ferme : _portes_en_bascule_etats parcourt tous les états, ici même.

# « Ponts et rayons » (variante 3) n'est pas écrite (0 dans `depuis`) : un rayon ne se prouve pas encore comme une porte.


def _portes_en_bascule_etats(n, leviers, cible, enfilade=True):
    """{(portes, région): (coups, leviers tirés)} : le plus court chemin vers `cible` (un n-uplet : True = ouverte) depuis
    chaque état des portes et chaque endroit où Nova peut être, ou None si l'un d'eux, atteint de dehors, ne mène plus au but. leviers :
    [(région, portes ouvertes, portes fermées)]. `enfilade` : les portes se suivent dans une galerie, la région r est
    derrière les r premières (0 : dehors), et Nova ne passe que les portes ouvertes ; sinon tout se tire de dehors."""
    def suites(etat, r):
        if enfilade and r < n and etat[r]:
            yield (etat, r + 1), None
        if enfilade and r > 0 and etat[r - 1]:
            yield (etat, r - 1), None
        for i, (region, ouvre, ferme) in enumerate(leviers):
            if region == r:
                yield (tuple((o or k in ouvre) and k not in ferme for k, o in enumerate(etat)), r), i
    noeuds = [(tuple(bool(e >> k & 1) for k in range(n)), r) for e in range(2 ** n) for r in range(n + 1 if enfilade else 1)]
    vers = {a: list(suites(*a)) for a in noeuds}
    cout = {a: (0, ()) for a in noeuds if a[0] == tuple(cible)}
    while True:  # peu de nœuds (80 au plus) : on relâche jusqu'à ce que plus rien ne bouge
        mieux = False
        for a in noeuds:
            for b, levier in vers[a]:
                if b in cout:
                    c = cout[b][0] + (levier is not None), ((levier,) if levier is not None else ()) + cout[b][1]
                    if a not in cout or c[0] < cout[a][0]:
                        cout[a], mieux = c, True
        if not mieux:
            break
    vus = todo = {a for a in noeuds if a[1] == 0}  # Nova part de dehors, dans n'importe quel état des portes
    while todo:
        todo = {b for a in todo for b, _ in vers[a]} - vus
        vus = vus | todo
    return cout if vus <= cout.keys() else None


def _portes_en_bascule_tirage(n, regions, cible, depart_ok, coups, enfilade=True, tous=True):
    """Des leviers (un par région donnée) et un état de départ : résolu en `coups` (mini, maxi) leviers au moins, jamais
    en les tirant simplement dans l'ordre où ils sont posés, résoluble depuis tout état sans jamais enfermer Nova."""
    tout_etat = [tuple(bool(e >> k & 1) for k in range(n)) for e in range(2 ** n)]
    for _ in range(3000):
        leviers = []
        for r in regions:
            ouvre = set(random.sample(range(n), random.choice((1, 2, 2))))
            ferme = set(random.sample(sorted(set(range(n)) - ouvre), random.choice((0, 1, 1, 2)))) if len(ouvre) < n else set()
            leviers.append((r, frozenset(ouvre), frozenset(ferme)))
        if len({l[1:] for l in leviers}) < len(leviers):
            continue
        depart = random.choice(tout_etat)
        if depart == tuple(cible) or not depart_ok(depart):
            continue
        cout = _portes_en_bascule_etats(n, leviers, cible, enfilade)
        if not cout:  # un état sans issue, ou Nova enfermée
            continue
        c, suite = cout[depart, 0]
        if not coups[0] <= c <= coups[1] or (tous and set(suite) != set(range(len(leviers)))):
            continue

        def joue(ordre):  # tirer bêtement, de dehors : est-ce résolu à la fin ?
            etat = depart
            for i in ordre:
                etat = tuple((o or k in leviers[i][1]) and k not in leviers[i][2] for k, o in enumerate(etat))
            return etat == tuple(cible)
        dehors = [i for i, l in enumerate(leviers) if l[0] == 0]
        if joue(dehors) or joue(dehors[::-1]):
            continue
        return leviers, depart, suite
    raise Impossible("aucune combinaison de leviers ne convient")


def _portes_en_bascule_gain(K, R, choix):
    """La première récompense de `choix`, tirées dans le désordre, que la règle 13 permet ici."""
    nom, v = K.essai
    for g in random.sample(choix, len(choix)):
        if not K.interdit(R, {"type": nom, "variante": v, "mecanique": "", "recompense": g}):
            return g
    return choix[0]  # K.fiche dira pourquoi


def _portes_en_bascule_tresor(K, x, yg, gain, objet="cleargent", n=1):
    """Le trésor posé au sol en (x, yg) : un cœur, des éclats, ou un objet du sac. Rend ses identifiants."""
    L = K.L
    if gain == "coeur":
        return [L.heart(x, yg - 1.5)]
    if gain == "eclats":
        avant = len(L.data["objects"])
        L.shards_line(x - 1.5, yg - 1.5, x + 1.5, yg - 1.5, n)
        return [o["id"] for o in L.data["objects"][avant:]]
    return [L.obj("om_objet", [x * T - 8, yg * T - 28, 16, 16], props={"objet": objet, "n": n})]


def _portes_en_bascule_leviers(K, R, places, leviers, portes, couleurs=("#ffd98a", "#7fd4ff", "#ff9ad0", "#b7ff8a")):
    """Pose un levier par place (x, sol) : il ouvre et ferme ses portes par un événement, autant de fois qu'on le tire."""
    L, out = K.L, []
    for (x, yg), (_, ouvre, ferme), c in zip(places, leviers, couleurs):
        lev = L.lever(x, yg, "", one_shot=False)
        actions = [{"type": "open", "target": ",".join(portes[k] for k in sorted(ouvre))}]
        if ferme:
            actions.append({"type": "close", "target": ",".join(portes[k] for k in sorted(ferme))})
        L.event(lev, "activate", actions, once=False)
        L.light(x, yg - 3, c, 55, 0.08)
        K.calme(R, x - 2, yg - 5, x + 2, yg)
        out.append(lev)
    return out


def _portes_en_bascule_preuves(K, R, levs, places, leviers, portes, depart, suite, tresor, via=None):
    """Le solveur ne raisonne pas, et tire tout levier qu'il frôle : la suite trouvée par _portes_en_bascule_etats est
    rejouée coup par coup, les portes dans l'état de ce moment-là et les leviers figés ; puis le trésor, l'énigme résolue,
    depuis chaque passage (`via` : un point par où passer, en deux courses, quand le trésor n'est pas droit devant)."""
    fige = [(l, {"props": {"used": True, "oneShot": True}}) for l in levs]
    dans = lambda etat: [(p, {"props": {"open": o}}) for p, o in zip(portes, etat)] + fige
    for p in K.passages(R):
        K.preuve(R, "le premier levier depuis " + p, p, levs[suite[0]], remplace=dans(depart))
    etat = depart
    for k, i in enumerate(suite):
        if k:
            K.preuve(R, "le levier du coup %d, les portes comme elles sont alors" % (k + 1), places[suite[k - 1]], levs[i], remplace=dans(etat))
        etat = tuple((o or j in leviers[i][1]) and j not in leviers[i][2] for j, o in enumerate(etat))
    for p in K.passages(R):
        if via:
            K.preuve(R, "vers le trésor, depuis " + p, p, via, remplace=dans(etat))
        else:
            K.preuve(R, "le trésor, l'énigme résolue, depuis " + p, p, tresor, remplace=dans(etat))
    if via:
        K.preuve(R, "le trésor, l'énigme résolue", via, tresor, remplace=dans(etat))


@type_de_salle(depuis=(1, 1, 0, 1, 1), tension=1)
def portes_en_bascule(K, R, v):
    """Des leviers qui ouvrent certaines portes et en ferment d'autres : trouver dans quel ordre les tirer pour que le
    chemin du trésor soit ouvert d'un bout à l'autre. 1 : tout sous les yeux ; 2 : un levier enfermé derrière la première
    porte ; 4 : les leviers en bas, les portes à l'étage ; 5 : des portes couchées, plancher fermées, trou ouvertes."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F = K.L, R.F
    tire = {"used": True, "oneShot": True}
    if v == 5:
        return _portes_en_bascule_couchees(K, R, tire)
    # Une galerie fermée, quatre portes à la file, le trésor au fond. 1, 2 : au sol, les leviers devant (2 : l'un dans la
    # première cellule) ; 4 : à l'étage, hors de vue des leviers restés en bas.
    h, n, palier = 5, 4, 5
    ecarts = (0, 5, 8, 11) if v == 2 else (0, 3, 6, 9)
    w = ecarts[-1] + 5
    if v != 4:
        yg = F
        xd, x0, x1, s = K.alcove(R, w=w, h=h, devant=13, haut=h + 3)
    else:
        yg = F - 21
        for cote in random.sample("we", 2):
            s = 1 if cote == "w" else -1
            g0 = R.X0 if s > 0 else R.x1 - w - 1
            devant = (g0 + w + 1, g0 + w + 17) if s > 0 else (g0 - 16, g0)      # le palier, l'escalier, les leviers dessous
            if R.free(g0, yg - h - 4, g0 + w + 1, yg + 2) and R.free(devant[0], yg - h - 4, devant[1], F):
                break
        else:
            raise K.Impossible("pas de place pour la galerie haute")
        xd, x0, x1 = (g0 + w, g0, g0 + w) if s > 0 else (g0, g0 + 1, g0 + w + 1)
    gain = _portes_en_bascule_gain(K, R, ["cle", "objet"])
    K.fiche(R, mecanique="sous_plateformes" if v == 4 else "", recompense=gain)
    xs = [xd - s * e for e in ecarts]                                  # la colonne de chaque porte, de dehors vers le fond
    devant = lambda d: xd + 1 + d if s > 0 else xd - d                 # à d tuiles devant la galerie
    bande = lambda a, b: (devant(a), devant(b)) if s > 0 else (devant(b), devant(a))
    fond = (x0 + xs[-1]) / 2 if s > 0 else (xs[-1] + 1 + x1) / 2
    if v == 4:
        R.take(g0, yg - h - 4, g0 + w + 1, yg + 2)
        R.take(*bande(0, 16)[:1], yg - h - 4, bande(0, 16)[1], F)
        L.solid(g0, yg - h - 1, g0 + w + 1, yg - h, K.ROCK)                                   # le toit
        L.solid(min(g0, bande(0, palier)[0]), yg, max(g0 + w + 1, bande(0, palier)[1]), yg + 1, K.ROCK)  # le plancher et son palier
        for i, y in enumerate((F - 4, F - 7, F - 11, F - 14, F - 18)):                        # l'escalier, sous le palier
            L.oneway(*(bande(4, 9) if i % 2 else bande(7, 12)), y, K.BRANCH)
        K.calme(R, g0, yg - h, g0 + w + 1, yg)
    regions = [0, 0, 1] if v == 2 else [0] * (4 if v == 4 else 3)
    leviers, depart, suite = _portes_en_bascule_tirage(n, regions, (True,) * n, (lambda d: not d[0]) if v == 2 else (lambda d: not all(d)),
                                                       {1: (3, 3), 2: (3, 5), 4: (4, 4)}[v])
    portes = [L.door(x, yg - h, h, open_=o) for x, o in zip(xs, depart)]
    places = [(devant(2 + 3 * i), F) for i in range(4)] if v == 4 else [(devant(2.5 + 2.5 * i), F) for i in range(3)]
    if v == 2:
        places[2] = ((xs[0] + xs[1] + 1) / 2, F)
    levs = _portes_en_bascule_leviers(K, R, places, leviers, portes)
    tresor = _portes_en_bascule_tresor(K, fond, yg, gain, "cleargent" if gain == "cle" else "etoile" if v == 4 else "gfiole")
    fin = L.trigger(xs[-1] - s, yg - h, xs[-1] - s + 1, yg)             # la tuile juste derrière la dernière porte
    L.light(fond, yg - 3, "#ffd98a", 80, 0.1)
    L.sign(devant(14.5 if v == 4 else 10.5), F, {
        1: "Chaque levier ouvre des portes et en ferme d'autres. Trouve dans quel ordre les tirer : le trésor est derrière la dernière.",
        2: "Un des leviers est enfermé derrière la première porte. Ouvre-la, va le tirer, puis finis dehors, dans le bon ordre.",
        4: "Les portes sont là-haut, hors de vue. Tire un levier, monte voir ce qui a bougé, et retiens ce que chacun ouvre et ferme."}[v])
    K.calme(R, *bande(13, 16)[:1], F - 3, bande(13, 16)[1], F) if v == 4 else K.calme(R, *bande(9, 12)[:1], F - 3, bande(9, 12)[1], F)
    K.reussie(R, fin, "enter", retirer=portes, changer=dict.fromkeys(levs, tire))
    dehors = [l for l, r in zip(levs, regions) if r == 0]
    _portes_en_bascule_preuves(K, R, levs, places, leviers, portes, depart, suite, tresor[0], via=(devant(2.5), yg) if v == 4 else None)
    K.sans(R, dehors, tresor + ([levs[2]] if v == 2 else []))
    K.tiers(R, top_limit=F - 12)


def _portes_en_bascule_couchees(K, R, tire):
    """La variante 5 : une tour à deux étages. Chaque étage a un plancher escamotable (une porte couchée : fermée, on
    marche dessus) et, cinq tuiles plus haut, une trappe dans une dalle (ouverte, on passe). Dix tuiles sans rien : trop haut
    même pour le Triple saut, et les parois ne donnent pas prise. Il faut donc planchers FERMÉS et trappes OUVERTES. Limite
    connue : le Dash visé vers le haut franchit ces dix tuiles (aucune hauteur n'y résiste). Qui l'a se passe des planchers,
    pas des trappes : l'énigme reste, plus courte, et le tirage laisse toujours une trappe fermée au départ."""
    L, F, larg, haut = K.L, R.F, 10, 24
    for cote in random.sample("we", 2):
        s = 1 if cote == "w" else -1
        t0 = R.X0 if s > 0 else R.x1 - larg
        if R.free(*((t0, F - haut - 3, t0 + larg + 13, F) if s > 0 else (t0 - 13, F - haut - 3, t0 + larg, F))):
            break
    else:
        raise K.Impossible("pas de place pour la tour")
    gain = _portes_en_bascule_gain(K, R, ["cle", "objet"])
    K.fiche(R, recompense=gain)
    R.take(*((t0, F - haut - 3, t0 + larg + 13, F) if s > 0 else (t0 - 13, F - haut - 3, t0 + larg, F)))
    cols = lambda a, b: (t0 + a, t0 + b) if s > 0 else (t0 + larg - b, t0 + larg - a)   # de a à b tuiles depuis le mur de la salle
    devant = lambda d: t0 + larg + d if s > 0 else t0 - d

    def mur(a, b, y0, y1):  # sans prise : on ne grimpe pas dans la tour
        (xa, xb) = cols(a, b)
        K.objet(L.solid(xa, y0, xb, y1, K.ROCK))["props"]["grip"] = False

    def couchee(a, b, y, ouverte):
        (xa, xb) = cols(a, b)
        return L.obj("door", [xa * T, y * T, (xb - xa) * T, T], props={"open": ouverte}, rotation=90)
    leviers, depart, suite = _portes_en_bascule_tirage(4, [0, 0, 0], (False, True, False, True), lambda d: not (d[1] and d[3]),
                                                       (3, 3), enfilade=False)
    mur(0, 1, F - haut, F)
    mur(9, 10, F - haut, F - 3)                    # l'entrée : trois tuiles au pied de la tour
    mur(1, 9, F - haut, F - haut + 1)              # le toit
    portes = []
    for etage in (0, 1):
        y = F - 10 * etage
        portes.append(couchee(1, 5, y - 5, depart[2 * etage]))       # le plancher escamotable
        portes.append(couchee(1, 4, y - 10, depart[2 * etage + 1]))  # la trappe, dans la dalle
        mur(4, 9, y - 10, y - 9)
        L.light(sum(cols(6, 7)) / 2, y - 3, "#7cf0a8", 70, 0.1)
    levs = _portes_en_bascule_leviers(K, R, [(devant(2.5 + 2.5 * i), F) for i in range(3)], leviers, portes)
    xt = sum(cols(7, 8)) / 2
    tresor = _portes_en_bascule_tresor(K, xt, F - 20, gain, "cleargent" if gain == "cle" else "gfiole")
    fin = L.trigger(*cols(4, 6)[:1], F - 23, cols(4, 6)[1], F - 20)
    L.light(xt, F - 22, "#ffd98a", 80, 0.1)
    L.sign(devant(10.5), F, "Ici les portes sont couchées : fermée, une porte est un plancher ; ouverte, c'est un trou. "
                            "Il te faut des planchers pour monter et des trous pour passer.")
    K.calme(R, min(devant(9), devant(12)), F - 3, max(devant(9), devant(12)), F)
    K.calme(R, t0, F - haut, t0 + larg, F)
    # La salle réussie, les trappes s'en vont et les planchers restent fermés : un trésor laissé se reprend plus tard.
    K.reussie(R, fin, "enter", retirer=[portes[1], portes[3]],
              changer={**dict.fromkeys(levs, tire), portes[0]: {"open": False}, portes[2]: {"open": False}})
    places = [(devant(2.5 + 2.5 * i), F) for i in range(3)]
    _portes_en_bascule_preuves(K, R, levs, places, leviers, portes, depart, suite, tresor[0], via=(devant(2), F))
    K.sans(R, levs, tresor)
    K.tiers(R, top_limit=F - 12)


# ---------------------------------------------------------------------------------------------------- Le mur qui ment
# Une cache dans la pierre : creuse, mais couverte d'un faux mur (dessiné par-dessus tout, il cache ce qu'elle contient et
# s'efface quand Nova passe derrière). Aucun mécanisme : chaque variante donne un indice différent à regarder.

# « La phrase lue ailleurs » (variante 3) n'est pas écrite (0 dans `depuis`) : trois salles à la fois, le générateur n'en bâtit qu'une.
_MUR_QUI_MENT_SECRET = "Le mur mentait : une cache dans la pierre !"


def _mur_qui_ment_bloc(K, R, larg, haut):
    """Une place libre de `larg` × `haut` tuiles au sol contre un mur sans porte, réservée. Rend cols(a, b), les colonnes de
    a à b tuiles depuis ce mur, x(u), l'abscisse à u tuiles du mur, et le sens (1 : le mur est à gauche)."""
    for cote in random.sample("we", 2):
        s = 1 if cote == "w" else -1
        t0 = R.X0 if s > 0 else R.x1 - larg
        if R.free(t0, R.F - haut, t0 + larg, R.F):
            R.take(t0, R.F - haut, t0 + larg, R.F)
            K.calme(R, t0, R.F - haut, t0 + larg, R.F)
            bord = R.X0 if s > 0 else R.x1
            return (lambda a, b: (bord + a, bord + b) if s > 0 else (bord - b, bord - a)), (lambda u: bord + s * u), s
    raise Impossible("pas de place contre un mur")


def _mur_qui_ment_cache(K, R, cols, x, a, b, y0, y1, gain, n=6):
    """La cache, de a à b tuiles du mur et de la ligne y0 à y1 : le faux mur qui la couvre, le message, le trésor au fond
    (côté mur ; un cœur ou des éclats : le générateur refuse un objet du sac sous un faux mur), la fin de la salle. Rend les identifiants du trésor."""
    L = K.L
    xa, xb = cols(a, b)
    L.fake_wall(xa, y0, xb, y1, K.ROCK)
    L.secret(xa, y0, xb, y1, _MUR_QUI_MENT_SECRET)
    tresor = _portes_en_bascule_tresor(K, x(a + 2.5), y1, gain, n=n)
    fin = L.trigger(*cols(b - 3, b - 2)[:1], y0, cols(b - 3, b - 2)[1], y1)
    K.reussie(R, fin, "enter")
    for p in K.passages(R):
        K.preuve(R, "la cache depuis " + p, p, tresor[0])
    return tresor


def _mur_qui_ment_lampe(K, x, y_plafond, allumee=True):
    """Une lanterne pendue au plafond d'un couloir."""
    K.L.decor("lantern_pod", x, y_plafond, "bg_decor")
    if allumee:
        K.L.light(x, y_plafond + 1.5, "#ffd98a", 60, 0.1)


@type_de_salle(depuis=(1, 1, 0, 1, 1), tension=1)
def mur_qui_ment(K, R, v):
    """Une cache derrière un mur qu'on traverse. 1 : la trace (un éclat à moitié pris dans la pierre, une lueur sans
    source) ; 2 : l'intrus (quatre niches, une seule diffère) ; 4 : le passeur (une créature entre dans la pierre et en
    ressort) ; 5 : l'étage trop court (deux couloirs aux mêmes lampes, celui du bas s'arrête deux lampes plus tôt)."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F = K.L, R.F
    if v == 1:
        # Un bloc de roche contre le mur : rien ne le distingue, sauf un éclat pris à moitié dans sa face et une lueur dedans.
        cols, x, s = _mur_qui_ment_bloc(K, R, 15, 10)
        gain = _portes_en_bascule_gain(K, R, ["eclats", "coeur"])
        K.fiche(R, recompense=gain)
        xa, xb = cols(0, 11)
        L.solid(xa, F - 7, xb, F - 6, K.ROCK)                       # le dessus du bloc, vrai
        _mur_qui_ment_cache(K, R, cols, x, 0, 11, F - 6, F, gain, n=8)
        L.shard(x(11), F - 1.5)                                    # la trace : à cheval sur la face
        L.light(x(9.5), F - 3, "#ffd98a", 70, 0.15)                 # la lueur sans source
    elif v == 2:
        # Quatre niches l'une sur l'autre dans une grande masse ; derrière le mur du fond de l'une d'elles, la cache.
        cols, x, s = _mur_qui_ment_bloc(K, R, 24, 24)
        gain = _portes_en_bascule_gain(K, R, ["coeur", "eclats"])
        K.fiche(R, mecanique="sous_plateformes", recompense=gain)
        intrus = random.randrange(4)
        detail = random.choice(("fleur", "cristal", "lanterne"))
        for k in range(4):
            y = F - 5 * k                                           # le sol de la niche k
            xa, xb = cols(0, 13)
            L.solid(xa, y - 5, xb, y - 4, K.ROCK)                   # sa dalle du dessus (la dernière : le toit)
            if k == intrus:
                L.solid(*cols(0, 1)[:1], y - 4, cols(0, 1)[1], y, K.ROCK)
                tresor = _mur_qui_ment_cache(K, R, cols, x, 1, 9, y - 4, y, gain, n=6)
            else:
                L.solid(*cols(0, 9)[:1], y - 4, cols(0, 9)[1], y, K.ROCK)
            if k:
                L.oneway(*cols(13, 17), y, K.BRANCH)                # son balcon
                L.oneway(*cols(17, 21), y + 2, K.BRANCH)            # et la marche qui y mène
            # Le même décor dans chacune ; un seul détail change dans l'intruse.
            autre = k == intrus
            if not (autre and detail == "lanterne"):
                _mur_qui_ment_lampe(K, x(11), y - 4)
            else:
                L.light(x(11), y - 2.5, "#ffd98a", 60, 0.1)         # la lumière est là, pas la lanterne
            L.decor("glow_flowers", x(10), y, "bg_decor")
            L.decor("crystal_cluster" if autre and detail == "cristal" else "glow_flowers", x(12), y, "bg_decor")
            if autre and detail == "fleur":
                L.decor("glow_flowers", x(11), y, "bg_decor")
        L.sign(x(22.5), F, "Quatre niches pareilles, sauf une. Regarde-les bien : le mur du fond de celle-là ment.")
    elif v == 4:
        # Une corniche de roche à mi-hauteur ; sa moitié du fond est prise dans une masse. Une créature y fait sa ronde :
        # elle entre dans la pierre et en ressort.
        cols, x, s = _mur_qui_ment_bloc(K, R, 24, 18)
        if R.balise is not None and abs(x(9) - R.balise) < 6 + 18:
            raise K.Impossible("la bête passerait trop près de la balise")
        gain = _portes_en_bascule_gain(K, R, ["eclats", "coeur"])
        K.fiche(R, mecanique="sous_plateformes", recompense=gain)
        y = F - 10
        L.solid(*cols(0, 18)[:1], y, cols(0, 18)[1], y + 1, K.ROCK)  # la corniche
        L.solid(*cols(0, 9)[:1], y - 7, cols(0, 9)[1], y - 6, K.ROCK)  # le dessus de la masse
        _mur_qui_ment_cache(K, R, cols, x, 0, 9, y - 6, y, gain, n=8)
        K.foe(R, random.choice(("bogue", "radicelle")), x(9), y, 6)
        for i, yy in enumerate((F - 4, F - 7)):                     # la montée, au bout de la corniche
            L.oneway(*(cols(18, 23) if i % 2 else cols(19, 24)), yy, K.BRANCH)
        L.sign(x(22), F, "Certaines bêtes passent là où la pierre ment. Suis-la des yeux avant de la suivre.")
    else:
        # Deux couloirs l'un sur l'autre, des lanternes tous les quatre pas. Celui du bas s'arrête deux lanternes plus tôt.
        cols, x, s = _mur_qui_ment_bloc(K, R, 36, 13)
        gain = _portes_en_bascule_gain(K, R, ["coeur", "eclats"])
        K.fiche(R, mecanique="sous_plateformes", recompense=gain)
        long = 26
        L.solid(*cols(0, long)[:1], F - 10, cols(0, long)[1], F - 9, K.ROCK)  # le toit
        L.solid(*cols(0, long)[:1], F - 5, cols(0, long)[1], F - 4, K.ROCK)   # entre les deux
        _mur_qui_ment_cache(K, R, cols, x, 0, 9, F - 4, F, gain, n=6)
        for d in range(3, long, 4):                                           # à d pas de l'entrée
            _mur_qui_ment_lampe(K, x(long - d), F - 9)
            _mur_qui_ment_lampe(K, x(long - d), F - 4, allumee=long - d > 9)  # les deux du fond : derrière le mur
        L.oneway(*cols(long, long + 4), F - 5, K.BRANCH)                      # le balcon du haut, et sa marche
        L.oneway(*cols(long + 4, long + 8), F - 3, K.BRANCH)
        for u in (4, 10, 16, 22):
            L.shard(x(u), F - 6.5)
        L.sign(x(long + 8.5), F, "Deux couloirs, l'un sur l'autre, les mêmes lanternes au même pas. Alors pourquoi celui du bas est-il plus court ?")
    K.tiers(R, top_limit=F - 12)


# ---------------------------------------------------------------------------------------------------- Le code des cristaux
# Le décor donne un code, on le recopie. Deux montages, éprouvés dans le jeu :
# - « ces leviers-là et pas les autres » : les bons leviers sont les entrées d'un circuit ET qui ouvre la première grille,
#   les mauvais celles d'un circuit OU inversé qui ferme la seconde, ouverte au départ. Un levier se tire et se repousse :
#   aucun état n'est perdu ;
# - « dans cet ordre » : la dalle j allume l'entrée j et éteint celles des dalles suivantes ; le circuit j demande sa dalle
#   et le circuit d'avant (un circuit qui en commande un autre lui donne une entrée sans nom). Fouler 1 remet tout à zéro.
# Le contrôle d'accès ne suit pas ce qui ferme : la logique se prouve ici (_code_des_cristaux_ordre), le chemin par le solveur.

# « L'indice ailleurs » (variante 3) n'est pas écrite (0 dans `depuis`) : la fresque est dans la salle voisine, deux salles à la fois.
_CODE_DES_CRISTAUX_FIGE = {"props": {"used": True, "oneShot": True}}
_CODE_DES_CRISTAUX_FLEURS = ("mushroom_small", "mushroom_cluster", "glow_fern", "glow_flowers", "crystal_cluster")  # 2 tuiles de haut au plus


def _code_des_cristaux_ordre(n):
    """Parcourt tous les états du montage « dans cet ordre » à n dalles : de tout état, fouler 1, 2… n ouvre tout, et parmi
    les suites de n pas partant de zéro, une seule ouvre tout. Rend le nombre d'états visités."""
    import itertools

    def allume(e):  # le circuit j est allumé si sa dalle l'est et le circuit d'avant aussi
        return [all(e[:j + 1]) for j in range(n)]

    def foule(e, j):
        return tuple(True if i == j else False if i > j else b for i, b in enumerate(e))

    vus, pile = set(), [(False,) * n]
    while pile:
        e = pile.pop()
        if e in vus:
            continue
        vus.add(e)
        f = e
        for j in range(n):
            f = foule(f, j)
            pile.append(foule(e, j))
        assert all(allume(f)), "le bon ordre n'ouvre pas tout depuis %s" % (e,)
    gagnantes = 0
    for suite in itertools.product(range(n), repeat=n):
        e = (False,) * n
        for j in suite:
            e = foule(e, j)
        gagnantes += all(allume(e))
    assert gagnantes == 1, "%d suites de %d pas ouvrent tout" % (gagnantes, n)
    return len(vus)


def _code_des_cristaux_chambre(K, R, cols, x, gain, portes, toit):
    """La chambre du trésor contre le mur : son toit, ses grilles (colonne, ouverte ?), le trésor, la fin de la salle."""
    L, F = K.L, R.F
    L.solid(*cols(0, toit)[:1], F - 7, cols(0, toit)[1], F - 6, K.ROCK)
    grilles = [L.door(cols(u, u + 1)[0], F - 6, 6, open_=ouverte) for u, ouverte in portes]
    tresor = _portes_en_bascule_tresor(K, x(2), F, gain, "frecep" if gain == "objet" else "clecristal")
    fin = L.trigger(*cols(3, 4)[:1], F - 6, cols(3, 4)[1], F)
    K.reussie(R, fin, "enter", retirer=grilles)
    return grilles, tresor


def _code_des_cristaux_leviers(K, R, cols, x, gain, places, bons):
    """Le montage « ces leviers-là et pas les autres » : la chambre, ses deux grilles, les leviers posés en `places`
    [(x, sol)], dont `bons` (leurs rangs) font le code. Pose les preuves ; rend les leviers."""
    L, F = K.L, R.F
    (ga, gb), tresor = _code_des_cristaux_chambre(K, R, cols, x, gain, [(5, False), (8, True)], 9)
    et = L.circuit(x(3), F - 10, ga, need=len(bons))
    ou = L.circuit(x(8), F - 10, gb, need=1)
    K.objet(ou)["props"]["invert"] = True
    levs = [L.lever(px, yg, et if i in bons else ou, one_shot=False) for i, (px, yg) in enumerate(places)]
    for px, yg in places:
        K.calme(R, px - 1, yg - 3, px + 1, yg)
    faux = [(l, _CODE_DES_CRISTAUX_FIGE) for i, l in enumerate(levs) if i not in bons]
    for p in K.passages(R):
        K.preuve(R, "le trésor, les leviers du code tirés, depuis " + p, p, tresor[0], remplace=faux)
    K.sans(R, [levs[i] for i in bons], tresor)
    return levs


def _code_des_cristaux_marque(K, px, y, allume):
    """Une marque de fresque posée en (px, y) : un cristal allumé, ou une pierre terne."""
    L = K.L
    if allume:
        L.decor("crystal_big", px, y, "bg_decor")
        L.light(px, y - 1.5, "#9ae6ff", 45, 0.14)
    else:
        L.decor("rock_small", px, y, "bg_decor")


@type_de_salle(depuis=(1, 1, 0, 1, 1), tension=1)
def code_des_cristaux(K, R, v):
    """Un code donné par le décor, à recopier. 1 : le miroir (les cristaux d'un côté de l'axe, les leviers de l'autre) ;
    2 : l'ordre des cloches (quatre dalles à fouler dans l'ordre que disent les fleurs) ; 4 : le faux modèle (deux
    fresques, celle qui se trompe sur le nombre de leviers ment) ; 5 : la traduction (la fresque est en fleurs, les
    leviers sont rangés par hauteur, un coin dit quelle fleur vaut quelle hauteur)."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F = K.L, R.F
    if v == 1:
        cols, x, s = _mur_qui_ment_bloc(K, R, 34, 11)
        gain = _portes_en_bascule_gain(K, R, ["objet", "cle"])
        K.fiche(R, recompense=gain)
        bons = set(random.sample(range(5), random.choice((2, 3))))
        us = [12 + 2 * i for i in range(5)]
        _code_des_cristaux_leviers(K, R, cols, x, gain, [(x(u), F) for u in us], bons)
        L.decor("ruin_pillar", x(22), F, "bg_decor")                # l'axe du miroir
        L.light(x(22), F - 3, "#ffd98a", 50, 0.1)
        for i, u in enumerate(us):
            _code_des_cristaux_marque(K, x(44 - u), F, i in bons)
        L.sign(x(10), F, "Le pilier est un miroir. D'un côté les cristaux, de l'autre leurs leviers : tire ceux qui font face à un cristal allumé, et seulement ceux-là.")
    elif v == 2:
        cols, x, s = _mur_qui_ment_bloc(K, R, 27, 15)
        gain = _portes_en_bascule_gain(K, R, ["cle", "objet"])
        K.fiche(R, mecanique="sous_plateformes", recompense=gain)
        _code_des_cristaux_ordre(4)
        grilles, tresor = _code_des_cristaux_chambre(K, R, cols, x, gain, [(5, False), (7, False), (9, False), (11, False)], 12)
        circuits = []
        for j in reversed(range(4)):                                # du dernier au premier : chacun commande le suivant
            c = L.circuit(x(3 + 5 * (j % 2)), F - 10 - 2 * (j // 2), [grilles[j]] + circuits[:1], need=1 if j == 0 else 2)
            circuits.insert(0, c)
        rangs = random.sample(range(4), 4)                          # le rang de la dalle posée à chaque place
        dalles = [None] * 4
        for k, (a, y) in enumerate(((14, F - 4), (22, F - 4), (14, F - 8), (22, F - 8))):
            L.oneway(*cols(a, a + 4), y, K.BRANCH)
            loin = k % 2 == 1                                       # la dalle au bout de la corniche, loin de la montée
            pa = a + 2 if loin else a
            x0, x1 = cols(pa, pa + 2)
            dalles[rangs[k]] = L.pressure_plate(x0, y, [], w_tiles=2, world="ruines")
            for f in range(rangs[k] + 1):                           # autant de fleurs que son rang
                L.decor("mushroom_small", x((a if loin else a + 2) + 0.4 + 0.45 * f), y, "bg_decor")
            L.light(x(pa + 1), y - 2, "#9ae6ff", 40, 0.1)
        for yy in (F - 2, F - 6):                                   # la montée, entre les corniches
            L.oneway(*cols(19, 21), yy, K.BRANCH)
        for j, d in enumerate(dalles):
            L.event(d, "pressed", [{"type": "open", "target": circuits[j], "params": {"by": d}}] + [
                {"type": "close", "target": circuits[m], "params": {"by": dalles[m]}} for m in range(j + 1, 4)], once=False)
        L.sign(x(13), F, "Quatre dalles à fouler dans l'ordre : compte les champignons à côté de chacune, un, puis deux, trois, quatre. Une erreur, et les grilles suivantes retombent.")
        ouvertes = lambda n: [(g, {"props": {"open": True}}) for g in grilles[:n]]
        for p in K.passages(R):
            K.preuve(R, "la première dalle depuis " + p, p, dalles[0])
        for j in range(1, 4):
            K.preuve(R, "la dalle %d depuis la précédente" % (j + 1), dalles[j - 1], dalles[j], remplace=ouvertes(j))
        K.preuve(R, "le trésor, les quatre grilles levées", dalles[3], tresor[0], remplace=ouvertes(4))
        K.sans(R, dalles, tresor)
    elif v == 4:
        cols, x, s = _mur_qui_ment_bloc(K, R, 25, 14)
        gain = _portes_en_bascule_gain(K, R, ["objet", "cle"])
        K.fiche(R, mecanique="sous_plateformes", recompense=gain)
        us = [12 + 2 * i for i in range(5)]
        bons = set(random.sample(range(5), random.choice((2, 3))))
        vrai = [i in bons for i in range(5)]
        n_faux = random.choice((4, 6))                              # la menteuse compte un levier de moins, ou de trop
        while True:
            faux = [random.random() < 0.5 for _ in range(n_faux)]
            lus = [faux[:5], faux[-5:]] if n_faux == 6 else [faux + [False], [False] + faux]
            if 2 <= sum(faux) <= 3 and vrai not in lus:
                break
        _code_des_cristaux_leviers(K, R, cols, x, gain, [(x(u), F) for u in us], bons)
        hautes = random.sample((F - 5, F - 10), 2)                  # l'étagère de la fresque honnête, celle de la menteuse
        for y in hautes:
            L.oneway(*cols(11, 22), y, K.BRANCH)
        for u, a in zip(us, vrai):
            _code_des_cristaux_marque(K, x(u), hautes[0], a)
        for i, a in enumerate(faux):
            _code_des_cristaux_marque(K, x(11.5 + 10.0 * i / (n_faux - 1)), hautes[1], a)
        L.oneway(*cols(22, 25), F - 3, K.BRANCH)                    # pour monter les voir de près
        L.oneway(*cols(22, 25), F - 7, K.BRANCH)
        L.sign(x(10), F, "Deux fresques, deux codes : l'une ment. Compte ses marques, compte les leviers : la menteuse se trompe aussi sur cette salle. Recopie l'autre.")
    else:
        cols, x, s = _mur_qui_ment_bloc(K, R, 33, 16)
        gain = _portes_en_bascule_gain(K, R, ["cle", "objet"])
        K.fiche(R, mecanique="sous_plateformes", recompense=gain)
        bons = set(random.sample(range(5), random.choice((2, 3))))
        fleurs = random.sample(_CODE_DES_CRISTAUX_FLEURS, 5)        # la fleur de chaque hauteur
        places = []
        for i in range(5):                                          # cinq marches, un levier sur chacune
            y = F - 2 * (i + 1)
            L.oneway(*cols(12 + 3 * i, 15 + 3 * i), y, K.BRANCH)
            places.append((x(13.5 + 3 * i), y))
            L.oneway(*cols(30, 32), y, K.BRANCH)                    # le coin : la même hauteur, sa fleur
            L.decor(fleurs[i], x(31), y, "bg_decor")
        L.light(x(31), F - 6, "#ffd98a", 80, 0.1)
        _code_des_cristaux_leviers(K, R, cols, x, gain, places, bons)
        L.oneway(*cols(1, 8), F - 12, K.BRANCH)                     # la fresque, sur son étagère au-dessus de la chambre
        for n, i in enumerate(random.sample(sorted(bons), len(bons))):
            L.decor(fleurs[i], x(2.5 + 2 * n), F - 12, "bg_decor")
        L.light(x(4.5), F - 13.5, "#9ae6ff", 60, 0.14)
        L.sign(x(10), F, "La fresque, tout en haut au-dessus de la chambre, parle en fleurs. Dans le coin, chaque fleur est posée à sa hauteur : tire les leviers qui sont à la hauteur des fleurs de la fresque, et seulement ceux-là.")
    K.tiers(R, top_limit=F - 12)


# ---------------------------------------------------------------------------------------------------- La caisse porteuse
# Une caisse se soulève (Interagir), se porte au-dessus de la tête et se lance, à 8 tuiles environ, 5 de haut au plus fort.
# Une dalle n'ouvre que tant qu'on pèse dessus ; plusieurs dalles sur une même porte passent par un circuit, sinon la
# première qu'on quitte la referme. Le solveur sait soulever et lancer : les preuves sont de vraies parties.

# « Le contrepoids » (3) attend la balance, jamais livrée ; « La mise qui rapporte » (4) se joue mais ne se prouve pas : le
# solveur ne tient pas une suite de trois caisses (Interagir prend la plus proche, même quand on en porte une) ; « Le puits
# qui rend » (5) attend son signe.


def _caisse_porteuse_dalle(K, R, cols, a, b, portes=(), circuits=()):
    """Une dalle de a à b tuiles du mur : elle ouvre `portes` tant qu'on pèse dessus, et compte pour une entrée de `circuits`."""
    L = K.L
    x0, x1 = cols(a, b)
    d = L.pressure_plate(x0, R.F, list(portes), w_tiles=x1 - x0, world="ruines")
    for c in circuits:
        L.event(d, "pressed", [{"type": "open", "target": c, "params": {"by": d}}], once=False)
        L.event(d, "released", [{"type": "close", "target": c, "params": {"by": d}}], once=False)
    return d


def _caisse_porteuse_posee(K, caisse, cols, a):
    """Pour une preuve : la caisse posée au sol, de a à a + 2 tuiles du mur (elle pèse alors sur ce qui s'y trouve)."""
    x, y, w, h = K.objet(caisse)["rect"]
    return (caisse, {"rect": [cols(a, a + 2)[0] * K.T, y, w, h]})


@type_de_salle(depuis=(1, 1), tension=1)
def caisse_porteuse(K, R, v):
    """Une caisse à poser là où elle sert. 1 : deux dalles, une caisse (tenir la première soi-même et lancer la caisse sur
    l'autre, par la porte) ; 2 : le bouclier (un rayon mortel rase le sol d'un couloir bas, la caisse lancée devant sa
    bouche le coupe). Une dalle où la caisse doit tomber est toujours au pied d'un mur qui l'arrête."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, T = K.L, R.F, K.T

    def roc(a, b, y0, y1, lisse=False):
        s = L.solid(*cols(a, b)[:1], y0, cols(a, b)[1], y1, K.ROCK)
        if lisse:
            K.objet(s)["props"]["grip"] = False
        return s

    def porte(u, h=6):
        return L.door(cols(u, u + 1)[0], F - h, h)

    if v == 1:
        cols, x, s = _mur_qui_ment_bloc(K, R, 31, 11)
        gain = _portes_en_bascule_gain(K, R, ["cle", "objet"])
        K.fiche(R, recompense=gain)
        # Toute paroi est DOUBLE : la caisse portée dépasse Nova de 11 px de chaque côté, et lancée tout contre une paroi
        # d'une tuile elle la traverse (le moteur ignore ce qu'elle chevauche déjà). La seconde épaisseur l'arrête.
        roc(0, 6, F - 7, F - 6)                                     # le toit de la chambre du trésor
        roc(20, 31, F - 7, F - 6)                                   # celui de la cellule
        roc(29, 30, F - 6, F)                                       # son mur du fond,
        roc(30, 31, F - 6, F)                                       # en deux épaisseurs
        d_tresor, d_cellule = [porte(4), porte(5)], [porte(20), porte(21)]
        ou = L.circuit(x(25.5), F - 10, d_cellule, need=1)          # la cellule s'ouvre par l'une OU l'autre dalle
        p1 = _caisse_porteuse_dalle(K, R, cols, 13, 15, circuits=[ou])
        p2 = _caisse_porteuse_dalle(K, R, cols, 22, 29, portes=d_tresor, circuits=[ou])
        caisse = L.carry_block(cols(8, 10)[0], F)
        tresor = _portes_en_bascule_tresor(K, x(2), F, gain, "cleargent" if gain == "cle" else "gfiole")
        fin = L.trigger(*cols(3, 4)[:1], F - 6, cols(3, 4)[1], F)
        K.reussie(R, fin, "enter", retirer=d_tresor)
        L.sign(x(18), F, "Une dalle n'ouvre que tant qu'on pèse dessus. Tu n'as qu'une caisse pour deux dalles : laquelle tiens-tu toi-même ?")
        for p in K.passages(R):
            K.preuve(R, "jusqu'à la caisse depuis " + p, p, (x(11), F))
        K.preuve(R, "la caisse lancée dans la cellule, le trésor", (x(11), F), tresor[0])
        K.sans(R, [p1, p2], tresor)
        K.sans(R, [p1], tresor)                                     # sans la première dalle, pas de seconde
    else:
        # Un couloir bas (2 tuiles : on y court, on n'y saute pas) où file un rayon mortel, à hauteur de cheville. L'œil est
        # dehors, devant la bouche. La caisse lancée contre le linteau retombe devant la bouche et met tout le couloir à
        # l'ombre ; on passe par-dessus et on descend par le puits, juste derrière.
        cols, x, s = _mur_qui_ment_bloc(K, R, 32, 8)
        gain = _portes_en_bascule_gain(K, R, ["eclats", "coeur"])       # pas d'objet du sac : le rayon passe dessus
        K.fiche(R, recompense=gain, mortelle=True)
        roc(0, 16, F - 5, F - 2)                                    # la masse au-dessus du couloir
        roc(19, 20, F - 4, F - 2)                                   # le linteau ; entre les deux, le puits
        # Deux rayons, à 12 et à 5 px du sol : sous le premier seul, une glissade enchaînée au Dash passerait.
        rayons = [L.laser(x(22.5), F - h, 24, rotation=180 if s > 0 else 0, on=1.0, off=0.0) for h in (0.75, 0.3)]
        for r in rayons:
            K.objet(r)["props"]["damage"] = 99
        L.light(x(22.5), F - 1, "#ff6a5a", 40, 0.12)
        caisse = L.carry_block(cols(24, 26)[0], F)                  # à moins de 7 tuiles du linteau : tout lancer le touche
        tresor = _portes_en_bascule_tresor(K, x(2.5), F, gain, n=8)
        fin = L.trigger(*cols(5, 6)[:1], F - 2, cols(5, 6)[1], F)
        K.reussie(R, fin, "enter", retirer=rayons)
        # Le panneau est loin de l'endroit d'où on lance : à portée, c'est lui qu'Interagir choisirait, pas la caisse portée.
        L.sign(x(30.5), F, "Ce rayon tue. Lance la caisse contre le mur, devant la bouche du couloir : elle coupe le rayon. Passe par-dessus, puis descends par le puits.")
        for p in K.passages(R):
            K.preuve(R, "jusqu'à la caisse depuis " + p, p, (x(27.5), F))
        K.preuve(R, "la caisse lancée devant la bouche, le fond du puits", (x(27.5), F), (x(17.5), F), mode="NO_DAMAGE")
        K.preuve(R, "le trésor, la caisse devant la bouche", (x(26), F), tresor[0], mode="NO_DAMAGE",
                 remplace=[_caisse_porteuse_posee(K, caisse, cols, 20)])
    K.tiers(R, top_limit=F - 12)


# ---------------------------------------------------------------------------------------------------- Le trésor sous verre
# Un trésor en vue derrière une barrière que seul un pouvoir brise : la réponse n'est pas dans la salle. Les quatre autres
# variantes du catalogue demandent une autre salle (la clé d'à côté, l'autre entrée, le câble) ou des coffres à clé, que
# seule la livraison pose.

_TRESOR_SOUS_VERRE_TEXTES = {
    "dash": "Un mur de cristal garde ce trésor. Il ne cède qu'au Dash : retiens l'endroit, et reviens quand tu l'auras.",
    "wave": "Cette barrière ne cède qu'à l'Onde énergétique. Retiens l'endroit : tu reviendras quand tu l'auras.",
}


@type_de_salle(depuis=(1,), tension=1)
def tresor_sous_verre(K, R, v):
    """La serrure à pouvoir : une niche ouverte sur la salle, le trésor bien en vue, et pour seule paroi une barrière que
    brise le Dash ou l'Onde. Le tirage change le pouvoir, le côté et le trésor, pas le geste : lire, retenir, revenir."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F = K.L, R.F
    cols, x, s = _mur_qui_ment_bloc(K, R, 13, 9)
    gain = _portes_en_bascule_gain(K, R, ["coeur", "objet"])
    K.fiche(R, recompense=gain)
    # Derrière un mur de cristal, Nova a déjà le Dash : la réponse serait dans sa poche. Là, seule l'Onde manque encore.
    pouvoir = "wave" if K.zone(R.id) else random.choice(sorted(_TRESOR_SOUS_VERRE_TEXTES))
    toit = L.solid(*cols(0, 7)[:1], F - 7, cols(0, 7)[1], F - 5, K.ROCK)
    K.objet(toit)["props"]["grip"] = False
    barriere = L.gate(cols(5, 7)[0], F - 5, 2, 5, pouvoir)
    tresor = _portes_en_bascule_tresor(K, x(2), F, gain, "frecep")
    L.light(x(2), F - 2.5, "#9ae6ff", 50, 0.16)                      # le trésor se voit de loin
    fin = L.trigger(*cols(3, 4)[:1], F - 5, cols(3, 4)[1], F)
    K.reussie(R, fin, "enter", retirer=[barriere])
    L.sign(x(9.5), F, _TRESOR_SOUS_VERRE_TEXTES[pouvoir])
    for p in K.passages(R):
        K.preuve(R, "le trésor, le pouvoir en main, depuis " + p, p, tresor[0], pouvoirs=[pouvoir])
    K.tiers(R, top_limit=F - 12)


# ------------------------------------------------------------------------------------------------------ Le butin piégé
# Un trésor posé en vue, sans garde ; le prendre déclenche tout. Rien n'est une `combat_zone` : elle partirait dès que Nova
# y entre. Le trésor envoie lui-même ses événements, et un circuit compte les créatures tombées (une lampe chacune).

# Une pièce à la fois : un objet qui n'entre qu'à moitié dans le sac resterait en place sans rien déclencher.
BUTIN_PIEGE_OBJETS = [("fiole", 1), ("bombe", 1), ("orbe", 1), ("gfiole", 1)]
BUTIN_PIEGE_COFFRES = [[["eclat", 30]], [["fiole", 1], ["eclat", 15]], [["bombe", 2], ["eclat", 10]], [["orbe", 1], ["eclat", 15]]]


def butin_piege_fiche(K, R, gains, **quoi):
    """La fiche, avec la première des récompenses que les règles permettent ici ; rend celle qui est retenue."""
    for gain in random.sample(gains, len(gains)):
        try:
            K.fiche(R, recompense=gain, **quoi)
            return gain
        except K.Impossible as e:
            raison = e
    raise raison


def butin_piege_place(K, R, w, h, marge=2):
    """Une place libre au sol, w tuiles sur h, à `marge` tuiles de tout : sa première colonne, tirée au sort."""
    xs = [x for x in range(R.X0 + marge, R.x1 - w - marge + 1) if R.free(x - marge, R.F - h, x + w + marge, R.F)]
    if not xs:
        raise K.Impossible("pas de place au sol")
    return random.choice(xs)


def butin_piege_tresor(K, x, y, gain):
    """Le trésor, au milieu de la colonne x, sur du plein dont le dessus est la ligne y (outremonde_om_objets l'exige)."""
    objet, n = ("clebronze", 1) if gain == "cle" else random.choice(BUTIN_PIEGE_OBJETS)
    K.L.light(x, y - 1.5, "#ffd98a", 70, 0.1)
    return K.L.obj("om_objet", [x * T - 8, y * T - 28, 16, 16], props={"objet": objet, "n": n})


def butin_piege_troupe(K, R, places, volants=()):
    """Des créatures endormies (invisibles jusqu'au réveil) : au sol en `places` [(x, y)], en l'air en `volants`."""
    L = K.L
    return [L.enemy(K.enemy_kind(R.id), x, y, patrol_tiles=3, dormant=True) for x, y in places] + \
           [L.enemy(K.enemy_kind(R.id, flying=True), x, y, patrol_tiles=4, dormant=True) for x, y in volants]


def butin_piege_eveillee(troupe):
    """Pour une preuve : la troupe debout dès le départ. Le solveur ne rejoue pas une course où un événement réveille une
    créature (la course trouvée « ne termine pas la catégorie ») ; éveillée d'avance, elle gêne plus tôt : qui peut le plus."""
    return [(e, {"props": {"dormant": False}}) for e in troupe]


def butin_piege_lampes(K, x, y, troupe, portes):
    """Le circuit qui rouvre `portes` quand toute la troupe est tombée : une lampe par créature."""
    L = K.L
    circuit = L.circuit(x, y, portes, need=len(troupe))
    for e in troupe:
        L.event(e, "killed", [{"type": "open", "target": circuit, "params": {"by": e}}])
    return circuit


def butin_piege_arene(K, lampe, x0, y0, x1, y1, portes, troupe):
    """Pour une preuve : la lampe devient l'arène que le solveur sait combattre (il ne tue rien hors d'une arène)."""
    return (lampe, {"type": "combat_zone", "layer": "gameplay", "rect": [x0 * T, y0 * T, (x1 - x0) * T, (y1 - y0) * T],
                    "props": {"doors": ",".join(portes), "waves": ",".join(troupe), "lockCamera": False}})


@type_de_salle(depuis=(1, 1, 1, 1, 1), tension=3, combat=True)
def butin_piege(K, R, v):
    """Prendre le trésor déclenche le piège : on choisit l'instant, donc on regarde la salle avant."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    (butin_piege_fuite, butin_piege_fosse, butin_piege_gardien, butin_piege_barreaux, butin_piege_cages)[v - 1](K, R)
    K.tiers(R, top_limit=R.F - 14)


def butin_piege_fuite(K, R):
    """1. La fuite : une chambre à deux grilles, le trésor sur un autel suspendu. Les deux tombent quand on le prend, sauf
    une qui attend huit secondes : filer, ou rester se battre (la troupe tombée, tout se rouvre)."""
    L, F, w, h = K.L, R.F, 20, 8
    x0 = butin_piege_place(K, R, w + 2, h + 4)
    x1, cx = x0 + w + 2, x0 + 1 + w / 2
    gain = butin_piege_fiche(K, R, ["objet", "cle"], ferme=True)
    R.take(x0 - 2, F - h - 4, x1 + 2, F)
    K.calme(R, x0 - 1, F - h - 4, x1 + 1, F)
    L.solid(x0, F - h - 1, x1, F - h, K.ROCK)
    for x in (x0, x1 - 1):
        L.solid(x, F - h, x + 1, F - 4, K.ROCK)
    grilles = [L.door(x0, F - 4, 4, open_=True), L.door(x1 - 1, F - 4, 4, open_=True)]
    L.solid(cx - 2, F - 5, cx + 2, F - 4, K.ROCK)  # l'autel : on y monte d'un double saut, les marcheurs passent dessous
    butin = butin_piege_tresor(K, cx, F - 5, gain)
    lampe = L.light(cx, F - h + 1, "#ff8fb1", 80, 0.15)
    profond = K.depth[R.id] > 7
    sol = random.sample([(x0 + 4, F), (x1 - 4, F), (x0 + 7, F), (x1 - 7, F)], 3 if profond else 2)
    tard = random.randrange(2)  # la grille qui attend
    # La volante s'éveille sous le toit, du côté de la grille pressée : à l'opposé de la fuite, jamais sur le trésor.
    volante = [(x1 - 3.5 if tard == 0 else x0 + 3.5, F - h + 2)] if profond or random.random() < 0.5 else []
    troupe = butin_piege_troupe(K, R, sol, volante)
    # La grille qui attend passe par un relais : allumé au butin, éteint huit secondes après (elle tombe), rallumé par
    # la victoire. Vaincue avant les huit secondes, la troupe le garde allumé : rien ne retombe sur une salle gagnée.
    relais = L.circuit(cx, F - h - 4.5, [grilles[tard]], need=1)
    circuit = butin_piege_lampes(K, cx, F - h - 2.5, troupe, [grilles[1 - tard], relais])
    L.event(butin, "collected", [
        {"type": "close", "target": grilles[1 - tard]}, {"type": "spawn", "target": ",".join(troupe)},
        {"type": "open", "target": relais, "params": {"by": butin}},
        {"type": "hint", "params": {"text": ("La grille de gauche reste ouverte huit secondes : file, ou bats-toi.",
                                             "La grille de droite reste ouverte huit secondes : file, ou bats-toi.")[tard], "duration": 5.0}}])
    L.event(butin, "collected", [{"type": "close", "target": relais, "params": {"by": butin}}], delay=8.0)
    K.reussie(R, butin, "collected", retirer=[*grilles, circuit, relais, *troupe])
    dehors = (x0 - 1.5, F) if tard == 0 else (x1 + 1.5, F)  # dans la marge gardée libre autour de la chambre
    P = list(K.passages(R))
    fermees = [(g, {"props": {"open": False}}) for g in grilles]
    for i, p in enumerate(P):
        K.preuve(R, "le butin depuis " + p, p, butin)
        if len(P) > 1:
            K.preuve(R, "grilles tombées, par-dessus la chambre, de %s à %s" % (p, P[(i + 1) % len(P)]), p, P[(i + 1) % len(P)], remplace=fermees)
    # La fuite part du fond de la chambre, côté grille pressée : venue d'un passage, la course toucherait l'arrivée à l'aller.
    K.preuve(R, "prendre le butin et filer avant la grille", (x1 - 2.5, F) if tard == 0 else (x0 + 2.5, F), dehors,
             etapes=[butin], mode="HUNDRED_PERCENT", remplace=butin_piege_eveillee(troupe))
    K.preuve(R, "rester et vaincre la troupe", (cx, F - 5), P[0], mode="NO_DEATH",
             remplace=[butin_piege_arene(K, lampe, x0 + 1, F - h, x1 - 1, F, grilles, troupe)])


def butin_piege_fosse(K, R):
    """2. Le sol cède : une galerie basse, le trésor au fond. Le prendre fait tomber le plancher : la fosse dessous est
    habitée, et l'on remonte par l'entrée."""
    L, F = K.L, R.F
    trou = 13 if K.zone(R.id) is None else 16  # plus large qu'un saut (10 tuiles), et qu'un saut suivi du Dash (14,3)
    w, haut = 4 + trou + 2, F - 8              # l'île du trésor, le plancher, le seuil ; la ligne où l'on marche
    xd, a, b, s = K.alcove(R, w=w, h=11, devant=4)
    gain = butin_piege_fiche(K, R, ["objet", "cle"])

    def m(u0, u1):  # de u0 à u1 tuiles depuis le mur du fond
        return (a + u0, a + u1) if s > 0 else (b - u1, b - u0)
    for u0, u1 in ((0, 4), (4 + trou, w + 1)):  # l'île et le seuil : deux piliers pleins
        L.solid(m(u0, u1)[0], haut, m(u0, u1)[1], F, K.ROCK)
    dalles, u = [], 4
    while u < 4 + trou:
        l = 4 if (4 + trou - u) % 3 else 3
        dalles.append(L.crumble(m(u, u + l)[0], haut, l, respawn=0.0))
        K.objet(dalles[-1])["props"]["onEvent"] = True  # elles ne cèdent qu'au trésor, et restent tombées
        u += l
    butin = butin_piege_tresor(K, sum(m(0, 4)) / 2, haut, gain)
    L.oneway(*m(trou + 1, 4 + trou), F - 6, K.BRANCH)  # pour remonter, du côté du seuil
    L.oneway(*m(trou - 3, trou + 1), F - 3, K.BRANCH)
    L.oneway(*((xd + 1, xd + 4) if s > 0 else (xd - 3, xd)), F - 4, K.BRANCH)  # dehors : la marche vers le seuil
    milieu = lambda t: m(4, 4 + trou)[0] + trou * t
    troupe = butin_piege_troupe(K, R, [(milieu(0.3), F), (milieu(0.7), F)], [(milieu(0.5), F - 3)] if K.depth[R.id] > 7 else [])
    L.event(butin, "collected", [{"type": "break", "target": ",".join(dalles)}, {"type": "spawn", "target": ",".join(troupe)},
                                 {"type": "hint", "params": {"text": "Le sol cède ! La fosse est habitée : remonte par l'entrée.", "duration": 4.0}}])
    K.reussie(R, butin, "collected", retirer=troupe)
    P = list(K.passages(R))
    for p in P:
        K.preuve(R, "le butin depuis " + p, p, butin)
    K.preuve(R, "plancher tombé, remonter de la fosse", (sum(m(0, 4)) / 2, haut), P[0], mode="NO_DEATH",
             remplace=[(d, {"type": "decor"}) for d in dalles] + [(e, {"props": {"dormant": False}}) for e in troupe])


def butin_piege_gardien(K, R):
    """3. Le gardien du coffre : une niche à une seule grille, le coffre au fond, sa clé sur le toit. L'ouvrir réveille son
    gardien et ferme la grille ; le panneau le dit, on choisit son moment."""
    L, F, w, h = K.L, R.F, 18, 8
    xd, a, b, s = K.alcove(R, w=w, h=h, devant=4)
    K.fiche(R, recompense="coffre", ferme=True)

    def m(u):  # la colonne à u tuiles du mur du fond
        return a + u if s > 0 else b - u
    L.solid(xd, F - h, xd + 1, F - 4, K.ROCK)
    grille = L.door(xd, F - 4, 4, open_=True)
    L.solid(min(m(0), m(3)), F - 1, max(m(0), m(3)), F, K.ROCK)  # l'estrade du coffre
    coffre = L.obj("om_coffre", [m(1.5) * T - 16, (F - 1) * T - 32, 32, 32], props={"sorte": "bois", "butin": random.choice(BUTIN_PIEGE_COFFRES)})
    lampe = L.light(m(1.5), F - 4, "#ffd98a", 80, 0.1)
    L.light(m(w / 2), F - h - 3, "#ffd98a", 60, 0.1)
    cle = L.obj("om_objet", [m(w / 2) * T - 8, (F - h - 1) * T - 28, 16, 16], props={"objet": "clebronze", "n": 1})  # sur le toit
    xs = xd + 2.5 * s
    L.sign(xs, F, "Ce coffre est gardé : l'ouvrir réveille sa garde, et la grille tombe. Choisis ton moment.")
    K.calme(R, xs - 2, F - 4, xs + 2, F)
    troupe = [L.enemy("souchard", m(9), F, patrol_tiles=3, dormant=True)]
    if K.depth[R.id] > 7:
        troupe.append(L.enemy(random.choice(("akene", "marcotte")), m(14), F, patrol_tiles=2, dormant=True))
    circuit = butin_piege_lampes(K, m(w / 2), F - h, troupe, [grille])
    L.event(coffre, "collected", [{"type": "close", "target": grille}, {"type": "spawn", "target": ",".join(troupe)},
                                  {"type": "hint", "params": {"text": "La garde du coffre se réveille !", "duration": 3.5}}])
    K.reussie(R, coffre, "collected", retirer=[grille, circuit, *troupe])
    P = list(K.passages(R))
    for p in P:
        K.preuve(R, "la clé du toit depuis " + p, p, cle)
        K.preuve(R, "le coffre depuis " + p, p, coffre)
    K.preuve(R, "le coffre ouvert, vaincre le gardien et ressortir", (m(4), F), P[0], mode="NO_DEATH",
             remplace=[butin_piege_arene(K, lampe, min(a, b), F - h, max(a, b), F, [grille], troupe)])


def butin_piege_barreaux(K, R):
    """4. Du bon côté des barreaux : un kiosque sous une dalle suspendue. Prendre le trésor fait tomber les grilles autour
    de Nova (deux d'épaisseur : la lame traverse une grille seule) et réveille la salle ; trois leviers, un par côté."""
    L, F = K.L, R.F
    x0 = butin_piege_place(K, R, 23, 11, marge=0)
    a = x0 + 8  # le dedans : 7 colonnes, de a à a + 7
    gain = butin_piege_fiche(K, R, ["objet", "cle"], ferme=True)
    R.take(x0, F - 11, x0 + 23, F)
    K.calme(R, a - 3, F - 9, a + 10, F)
    for x in (a - 2, a + 5):  # la dalle, en deux morceaux autour de la trappe
        L.solid(x, F - 7, x + 4, F - 5, K.ROCK)
    L.solid(a + 2, F - 1, a + 5, F, K.ROCK)  # le socle : le trésor, et le levier de la trappe juste dessous
    for x in (x0 + 1, x0 + 19):  # une marche de chaque côté : sorti du mauvais côté, on repasse par-dessus la dalle
        L.oneway(x, x + 3, F - 4, K.BRANCH)
    butin = butin_piege_tresor(K, a + 2.5, F - 1, gain)
    cotes = {"gauche": [L.door(x, F - 5, 5, open_=True) for x in (a - 2, a - 1)],
             "droite": [L.door(x, F - 5, 5, open_=True) for x in (a + 7, a + 8)],
             "haut": [L.obj("door", [(a + 2) * T, y * T, 3 * T, T], props={"open": True}, rotation=90) for y in (F - 7, F - 6)]}
    leviers = {}
    for cote, x, y in (("gauche", a + 0.75, F), ("droite", a + 6.25, F), ("haut", a + 4.5, F - 1)):
        # Sans cible : un levier inverse, et tiré trop tôt il fermerait. L'événement ouvre, autant de fois qu'on veut.
        leviers[cote] = L.lever(x, y, "", one_shot=False)
        L.event(leviers[cote], "activate", [{"type": "open", "target": ",".join(cotes[cote])}], once=False)
    grilles = sum(cotes.values(), [])
    # Une créature par côté, pas davantage : en profondeur elles sont déjà plus dures, et c'est le côté qu'on choisit.
    troupe = butin_piege_troupe(K, R, [(x0 + 2.5, F), (x0 + 20.5, F)], [(a + 3.5, F - 9)])
    lampe = L.light(a + 3.5, F - 8.5, "#ff8fb1", 60, 0.15)
    L.event(butin, "collected", [{"type": "close", "target": ",".join(grilles)}, {"type": "spawn", "target": ",".join(troupe)},
                                 {"type": "hint", "params": {"text": "Te voilà du bon côté des barreaux. Regarde-les rôder, puis choisis ton levier.", "duration": 5.0}}])
    K.reussie(R, butin, "collected", retirer=[*grilles, *leviers.values(), *troupe])
    P = list(K.passages(R))
    for p in P:
        K.preuve(R, "le butin depuis " + p, p, butin)
    # Grilles tombées, la troupe dans une arène (le solveur ne combat que là) : chaque levier, seul, fait sortir de son côté ;
    # puis, du toit, on rejoint chaque passage malgré la troupe.
    fermees = [(g, {"props": {"open": False}}) for g in grilles]
    arene = butin_piege_arene(K, lampe, x0, F - 11, x0 + 23, F, [], troupe)
    dehors = {"gauche": (a - 3.5, F), "droite": (a + 10.5, F), "haut": (a + 0.5, F - 7)}
    for cote, levier in leviers.items():
        K.preuve(R, "sortir par le côté « %s »" % cote, (a + 3.5, F - 1), dehors[cote], etapes=[levier], mode="HUNDRED_PERCENT",
                 remplace=fermees + [arene] + [(l, {"type": "decor"}) for l in leviers.values() if l != levier])
    for p in P:
        K.preuve(R, "du toit du kiosque à %s, la troupe debout" % p, dehors["haut"], p, mode="NO_DEATH", remplace=fermees + [arene])


def butin_piege_cages(K, R):
    """5. Les cages calées : un couloir sous quatre cages habitées, le trésor au bout. Le prendre ouvre leurs trappes :
    il faudra repasser dessous. Sur le toit, entre les ronces, un levier par cage la cale d'avance."""
    L, F, w, h = K.L, R.F, 24, 9
    xd, a, b, s = K.alcove(R, w=w, h=h, devant=4, haut=h + 5)
    gain = butin_piege_fiche(K, R, ["objet", "cle"])

    def m(u0, u1=None):  # de u0 à u1 tuiles depuis le mur du fond ; un seul nombre : la colonne
        if u1 is None:
            return a + u0 if s > 0 else b - u0
        return (a + u0, a + u1) if s > 0 else (b - u1, b - u0)
    butin = butin_piege_tresor(K, m(1.5), F, gain)
    troupe, trappes, leviers = [], [], []
    for i in range(4):
        u = 4 + 4 * i  # la cage : 3 colonnes de u à u + 3, une paroi après
        c0, c1 = m(u, u + 3)
        L.solid(m(u + 3, u + 4)[0], F - h, m(u + 3, u + 4)[1], F - 4, K.ROCK)
        if i == 0:
            L.solid(m(u - 1, u)[0], F - h, m(u - 1, u)[1], F - 4, K.ROCK)
        troupe.append(L.enemy(random.choice(("bogue", "souchard") if K.depth[R.id] > 7 else ("bogue", "radicelle")),
                              (c0 + c1) / 2, F - 7, patrol_tiles=1))
        # Le plancher de la cage : une dalle qui ne cède qu'à l'événement, deux tuiles d'épaisseur (la lame en traverse une).
        # Pas une porte fermée : le contrôle ne compte pas un butin parmi ce qui ouvre.
        trappes.append(L.obj("crumble_platform", [c0 * T, (F - 7) * T, 3 * T, 2 * T], "gameplay", {"delay": 0.3, "respawn": 0.0, "onEvent": True}))
        cale = L.obj("door", [c0 * T, (F - 5) * T, 3 * T, T], props={"open": True}, rotation=90)
        haut = F - h - 1  # le dessus du toit : deux tuiles sûres pour le levier, des ronces sur le reste
        leviers.append(L.lever((c0 + c1) / 2, haut, cale))
        L.spikes(*((c1 - 0.5, c1 + 1.5) if s > 0 else (c0 - 1.5, c0 + 0.5)), haut)
        L.light((c0 + c1) / 2, haut - 2, "#7cf0a8", 50, 0.1)
    L.spikes(*m(0, 4.5), F - h - 1)
    xs = xd + 2.5 * s
    L.sign(xs, F, "Quatre cages s'ouvriront si tu prends le trésor. Là-haut, chaque levier en cale une : à toi de voir "
                  "combien de ronces vaut un retour plus calme.")
    K.calme(R, xs - 2, F - 4, xs + 2, F)
    K.calme(R, min(a, b) - 1, F - h - 5, max(a, b) + 1, F - h - 1)
    L.event(butin, "collected", [{"type": "break", "target": ",".join(trappes)},
                                 {"type": "hint", "params": {"text": "Les cages s'ouvrent !", "duration": 3.0}}])
    K.reussie(R, butin, "collected", retirer=troupe)
    P = list(K.passages(R))
    for p in P:
        K.preuve(R, "le butin depuis " + p, p, butin)
    for i in (0, 3):
        K.preuve(R, "le levier de la cage %d, sans une ronce" % (i + 1), P[0], leviers[i], mode="NO_DAMAGE")
    K.preuve(R, "les quatre cages ouvertes, ressortir", (m(1.5), F), P[0], mode="NO_DEATH",
             remplace=[(t, {"type": "decor"}) for t in trappes])


# ------------------------------------------------------------------------------------------------------- La salle-piège
# Une estrade bordée de parapets, couverte de créatures : trop pour la lame. Le magma seul les blesse (ni pics, ni lasers) :
# il ne tue pas d'un coup, Nova tombée dedans en ressort. Une lampe par créature tombée, la dernière ouvre le caveau des
# éclats, creusé dans l'estrade. Tout se retente : les dalles reviennent, les leviers resservent.
# La variante 4 (la mèche qui court) attend ses deux créatures : elle n'est pas écrite.

def salle_piege_place(K, R, w, h):
    """Une place libre au sol, w tuiles sur h : sa première colonne, tirée au sort."""
    xs = [x for x in range(R.X0 + 1, R.x1 - w) if R.free(x, R.F - h, x + w, R.F)]
    if not xs:
        raise K.Impossible("pas de place pour l'estrade")
    return random.choice(xs)


def salle_piege_estrade(K, R, gauche, fosse, droite):
    """L'estrade : une marche, un bloc de `gauche` tuiles, une fosse de `fosse` tuiles (0 : aucune) où dort le magma, un bloc
    de `droite` tuiles (7 au moins : le caveau est dedans, sa porte au flanc), une marche. Rend un sac de repères."""
    import types
    L, F = K.L, R.F
    w = 2 + gauche + fosse + droite + 2
    x0 = salle_piege_place(K, R, w, 13)
    K.fiche(R, recompense="eclats")
    R.take(x0, F - 13, x0 + w, F)
    K.calme(R, x0, F - 12, x0 + w, F)
    E = types.SimpleNamespace(x0=x0, w=w, D=F - 5, g0=x0 + 2, p0=x0 + 2 + gauche, p1=x0 + 2 + gauche + fosse, d1=x0 + w - 2)
    if random.random() < 0.5:  # le caveau d'un côté ou de l'autre : l'estrade en miroir
        E.g0, E.p0, E.p1, E.d1 = x0 + 2, x0 + 2 + droite, x0 + 2 + droite + fosse, x0 + w - 2
        E.miroir = True
    else:
        E.miroir = False
    D = E.D
    cav = (E.g0, E.p0) if E.miroir else (E.p1, E.d1)  # le bloc du caveau
    for a, b in ((E.g0, E.p0), (E.p1, E.d1)):
        if (a, b) != cav:
            L.solid(a, D, b, F, K.ROCK)
    # Le bloc du caveau : plein, sauf quatre tuiles sur trois contre son flanc extérieur, fermées par la porte.
    c0, c1 = (cav[0] + 1, cav[0] + 5) if E.miroir else (cav[1] - 5, cav[1] - 1)
    xp = cav[0] if E.miroir else cav[1] - 1
    L.solid(cav[0], D, cav[1], F - 3, K.ROCK)
    L.solid(c1 if E.miroir else cav[0], F - 3, cav[1] if E.miroir else c0, F, K.ROCK)
    E.porte = L.door(xp, F - 3, 3)
    n = len(L.data["objects"])
    L.shards_line(c0 + 0.75, F - 2.2, c1 - 0.75, F - 2.2, 4)
    L.shards_line(c0 + 0.75, F - 0.8, c1 - 0.75, F - 0.8, 4)
    E.eclats = [o["id"] for o in L.data["objects"][n:]]
    E.fin = L.trigger(c0, F - 3, c1, F)
    L.light((c0 + c1) / 2, F - 1.5, "#ffd98a", 50, 0.1)
    for x in (E.g0, E.d1 - 1):  # les parapets : une Bogue lancée s'y arrête, Nova les enjambe
        L.solid(x, D - 1, x + 1, D, K.ROCK)
    for x in (x0, x0 + w - 2):  # les marches, au-dessus du seuil du caveau
        L.oneway(x, x + 2, F - 3, K.BRANCH)
    if fosse:
        K.objet(L.obj("damage_zone", [E.p0 * T, (F - 2) * T, fosse * T, 2 * T], "gameplay",
                      {"style": "magma", "damage": 1, "interval": 0.8, "bounce": True}))  # Nova y rebondit : blessée, jamais prise
        L.light((E.p0 + E.p1) / 2, F - 2, "#ff7a3a", 70, 0.2)
    E.sols = [c for a, b in ((E.g0 + 1, E.p0), (E.p1, E.d1 - 1)) for c in range(a + 1, b - 1)]  # où poser une créature
    return E


def salle_piege_meute(K, R, E, n, sortes):
    """n créatures debout sur l'estrade, réparties, et leurs lampes : chacune tombée en allume une, la dernière ouvre le caveau."""
    L = K.L
    pas = len(E.sols) / n
    troupe = [L.enemy(random.choice(sortes), E.sols[int(i * pas + pas / 2)] + 0.5, E.D, patrol_tiles=2, face_left=random.random() < 0.5)
              for i in range(n)]
    circuit = E.circuit = L.circuit(E.x0 + E.w / 2, E.D - 11, E.porte, need=n)
    for e in troupe:
        L.event(e, "killed", [{"type": "open", "target": circuit, "params": {"by": e}}])
    K.reussie(R, E.fin, "enter", retirer=[E.porte, circuit, *troupe])
    return troupe


def salle_piege_preuves(K, R, E, troupe, autres=()):
    """Le caveau une fois ouvert, depuis chaque passage (les passages entre eux, meute debout, `tout` les joue de lui-même)."""
    apres = [(E.porte, {"props": {"open": True}})] + [(e, {"type": "decor"}) for e in troupe] + list(autres)
    for p in K.passages(R):
        K.preuve(R, "le caveau ouvert depuis " + p, p, E.eclats[0], remplace=apres)
    K.sans(R, [*troupe], E.eclats)


@type_de_salle(depuis=(1, 1, 1, 0, 1), tension=2, combat=True)
def salle_piege(K, R, v):
    """Trop de créatures pour la lame : la salle les vainc, Nova sert d'appât."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    {1: salle_piege_trappe, 2: salle_piege_taureau, 3: salle_piege_coulee, 5: salle_piege_pont}[v](K, R)
    K.tiers(R, top_limit=R.F - 16)


def salle_piege_trappe(K, R):
    """1. La trappe : huit tuiles de plancher au-dessus du magma, un perchoir et son levier juste au-dessus. La meute se
    masse sous Nova ; on tire quand elle y est. Le plancher revient, le levier ressert."""
    L, F = K.L, R.F
    E = salle_piege_estrade(K, R, 7, 8, 9)
    D, mil = E.D, (E.p0 + E.p1) / 2
    dalles = [L.obj("crumble_platform", [x * T, D * T, 4 * T, T], "gameplay", {"delay": 0.3, "respawn": 10.0, "onEvent": True})
              for x in (E.p0, E.p0 + 4)]
    L.oneway(mil - 2, mil + 2, D - 5, K.BRANCH)  # le perchoir, une branche : la meute voit Nova au travers et se masse dessous
    levier = L.lever(mil, D - 5, "", one_shot=False)
    L.event(levier, "activate", [{"type": "break", "target": ",".join(dalles)}], once=False)
    L.light(mil, D - 7, "#7cf0a8", 60, 0.1)
    profond = K.depth[R.id] > 7
    troupe = salle_piege_meute(K, R, E, 7 if profond else 6, ("bogue", "radicelle", "souchard") if profond else ("bogue", "radicelle"))
    salle_piege_preuves(K, R, E, troupe)
    # La meute posée sur la trappe, Nova au perchoir : le levier, l'attente, puis le caveau.
    K.preuve(R, "la trappe : le levier, puis le caveau", (mil, D - 5), E.eclats[0], etapes=[levier], mode="HUNDRED_PERCENT",
             remplace=salle_piege_sur(K, troupe, E.p0 + 0.5, E.p1 - 0.5))


def salle_piege_sur(K, troupe, x0, x1):
    """Pour une preuve : la meute posée de x0 à x1 (le solveur ne sait pas appâter ; ce qu'il montre, c'est que le piège tue)."""
    return [(e, {"rect": [(x0 + (i + 0.5) * (x1 - x0) / len(troupe)) * T - K.objet(e)["rect"][2] / 2, *K.objet(e)["rect"][1:]]})
            for i, e in enumerate(troupe)]


def salle_piege_taureau(K, R):
    """2. Le taureau : aucun levier, une fosse ouverte entre deux blocs. La Bogue charge sans regarder où elle roule :
    se montrer de l'autre côté du magma, et s'écarter."""
    L, F = K.L, R.F
    E = salle_piege_estrade(K, R, 9, 4, 10)  # quatre tuiles : la Bogue ne charge qu'à 90 px, d'un bord à l'autre
    L.sign(E.x0 + 1, F, "La Bogue charge droit devant elle, sans regarder où elle roule.")
    troupe = salle_piege_meute(K, R, E, 5 if K.depth[R.id] > 7 else 4, ("bogue",))
    salle_piege_preuves(K, R, E, troupe)
    # Le solveur ne sait pas appâter : il irait attendre devant le caveau, hors de vue. Pour la preuve, deux lampes deviennent
    # une cage au bord de la fosse (un toit, une grille que le circuit ouvre avec le caveau) et la meute est en face, à portée
    # de vue : les Bogues chargent, tombent, brûlent, et tout s'ouvre.
    D = E.D
    lampes = [L.light(x, D - 6, "#7cf0a8", 40, 0.1) for x in (E.p0 - 2, E.p1 + 2)]
    xg = E.p0 - 3 if E.miroir else E.p1 + 2
    cage = [(lampes[0], {"type": "door", "rect": [xg * T, (D - 4) * T, T, 4 * T], "props": {"open": False}}),
            (lampes[1], {"type": "solid", "layer": "terrain", "rect": [min(xg, E.p0) * T, (D - 5) * T, (abs(xg - (E.p1 if E.miroir else E.p0)) + 1) * T, T],
                         "props": {"material": K.ROCK}}),
            (E.circuit, {"props": {"targets": "%s, %s" % (E.porte, lampes[0])}})]
    en_face = (E.p1 + 0.5, E.p1 + 5) if E.miroir else (E.p0 - 5, E.p0 - 0.5)
    K.preuve(R, "les Bogues chargent dans la fosse, puis le caveau", (E.p0 - 0.6 if E.miroir else E.p1 + 0.6, D), E.eclats[0],
             mode="NO_DEATH", remplace=salle_piege_sur(K, troupe, *en_face) + cage)


def salle_piege_coulee(K, R):
    """3. La coulée : pas de fosse. Le levier, au milieu de la meute, appelle le magma sur toute l'estrade pendant dix
    secondes : il faut être perché, ou dehors, avant qu'il monte."""
    L, F = K.L, R.F
    E = salle_piege_estrade(K, R, 10, 0, 13)
    D, mil = E.D, E.x0 + E.w // 2
    E.sols = [c for c in E.sols if abs(c + 0.5 - mil) > 2]  # personne sur le levier
    magma = L.obj("damage_zone", [(E.g0 + 1) * T, (D - 2) * T, (E.d1 - E.g0 - 2) * T, 2 * T], "gameplay",
                  {"style": "magma", "damage": 1, "interval": 0.8, "active": False, "rise": 1.0, "fall": 1.0})
    for x in (E.g0, E.d1 - 1):  # lot E : les parapets montent d'une tuile, à la hauteur du magma (il ne déborde jamais)
        L.solid(x, D - 2, x + 1, D - 1, K.ROCK)
    L.solid(mil - 2, D - 5, mil + 2, D - 4, K.ROCK)  # le perchoir : un double saut depuis le levier, trois tuiles au-dessus de la coulée
    levier = L.lever(mil, D, "", one_shot=False)
    L.event(levier, "activate", [{"type": "hint", "params": {"text": "Le magma monte : perche-toi !", "duration": 3.0}}], once=False)
    L.event(levier, "activate", [{"type": "enable", "target": magma}], once=False, delay=1.5)
    L.event(levier, "activate", [{"type": "disable", "target": magma}], once=False, delay=11.5)
    L.light(mil, D - 8, "#ff7a3a", 60, 0.2)
    profond = K.depth[R.id] > 7
    troupe = salle_piege_meute(K, R, E, 9 if profond else 8, ("bogue", "radicelle", "souchard") if profond else ("bogue", "radicelle"))
    salle_piege_preuves(K, R, E, troupe, [(magma, {"type": "decor"})])
    K.preuve(R, "la coulée : le levier, le perchoir, puis le caveau", (mil, D), E.eclats[0], etapes=[levier], mode="HUNDRED_PERCENT")


def salle_piege_pont(K, R):
    """5. Le pont vermoulu : aucun levier, douze tuiles de dalles au-dessus du magma. Elles cèdent peu après le pas de
    Nova : traverser avec la meute sur les talons, pour qu'elle y soit encore quand elles tombent."""
    L, F = K.L, R.F
    E = salle_piege_estrade(K, R, 7, 12, 9)
    for x in range(E.p0, E.p1, 3):
        L.crumble(x, E.D, 3, delay=0.45, respawn=4.0)
    L.sign(E.x0 + 1, F, "Ce pont ne tient qu'un instant sous tes pas. Ne sème pas ceux qui te suivent.")
    profond = K.depth[R.id] > 7
    troupe = salle_piege_meute(K, R, E, 7 if profond else 6, ("bogue", "radicelle"))
    salle_piege_preuves(K, R, E, troupe)
    # Nova sur la dernière dalle, la meute sur ses talons, sur la même dalle : un pas vers le bloc du caveau, la dalle
    # cède sous la meute. (L'appât lui-même, le solveur ne sait pas le jouer.)
    depart = (E.p0 + 0.4, E.D) if E.miroir else (E.p1 - 0.4, E.D)
    sur = (E.p0 + 1.2, E.p0 + 2.9) if E.miroir else (E.p1 - 2.9, E.p1 - 1.2)
    K.preuve(R, "la dalle cède sous la meute, puis le caveau", depart, E.eclats[0], mode="NO_DEATH", remplace=salle_piege_sur(K, troupe, *sur))


# ------------------------------------------------------------------------------------------ L'arène qui se transforme
# Une salle close posée au sol, hors des passages : on y entre si l'on veut, la grille tombe, et les vagues se suivent.
# La `combat_zone` ne dit pas qu'une vague est tombée : un circuit compte ses créatures et envoie « open » à ce qui change
# (dalle friable, gravité, marée) ; pour le magma, qui n'entend pas « open », un bloc fissuré sert de relais (il émet « break »).

def arene_changeante_salle(K, R, large, haut, fosse=None):
    """Les murs : `large` tuiles dedans (les quatre du fond sont l'alcôve des éclats et sa porte), `haut` de plafond. Avec
    `fosse` (de a à b tuiles depuis l'entrée), l'arène est surélevée de quatre tuiles et creuse à cet endroit ; une marche
    mène à sa grille. Rend un sac de repères ; E.u(a, b) : de a à b tuiles depuis l'entrée."""
    import types
    L, F, socle = K.L, R.F, 4 if fosse else 0
    w = large + 2 + (2 if socle else 0)
    xs = [x for x in range(R.X0 + 1, R.x1 - w) if R.free(x, F - socle - haut - 4, x + w, F)]
    if not xs:
        raise K.Impossible("pas de place pour l'arène")
    xp = random.choice(xs)
    K.fiche(R, recompense="eclats", ferme=True)
    R.take(xp, F - socle - haut - 4, xp + w, F)
    K.calme(R, xp, F - socle - haut - 4, xp + w, F)
    s = random.choice((1, -1))  # 1 : l'entrée à gauche
    x0 = xp + 2 if socle and s > 0 else xp
    x1, A = x0 + large + 2, F - socle
    top = A - haut
    xe, xf = (x0, x1 - 1) if s > 0 else (x1 - 1, x0)
    xa = xf - 4 * s
    ar = (xe + 1, xa) if s > 0 else (xa + 1, xe)
    E = types.SimpleNamespace(x0=x0, x1=x1, A=A, top=top, s=s, ar=ar,
                              u=lambda a, b=None: (ar[0] + a if s > 0 else ar[1] - a) if b is None else ((ar[0] + a, ar[0] + b) if s > 0 else (ar[1] - b, ar[1] - a)))
    L.solid(x0, top - 1, x1, top, K.ROCK)
    E.murs = [L.solid(xe, top, xe + 1, A - 4, K.ROCK), L.solid(xa, top, xa + 1, A - 4, K.ROCK)]
    L.solid(xf, top, xf + 1, A, K.ROCK)
    E.grille, E.porte = L.door(xe, A - 4, 4, open_=True), L.door(xa, A - 4, 4)
    if socle:
        for a, b in (sorted((xe if s > 0 else xe + 1, E.u(fosse[0]))), sorted((E.u(fosse[1]), xf + 1 if s > 0 else xf))):
            L.solid(a, A, b, F, K.ROCK)
        L.oneway(*((xp, xp + 2) if s > 0 else (x1, x1 + 2)), F - 2, K.BRANCH)
    alc = (xa + 1, xf) if s > 0 else (xf + 1, xa)
    n = len(L.data["objects"])
    L.shards_line(alc[0] + 0.7, A - 2.6, alc[1] - 0.7, A - 2.6, 3)
    L.shards_line(alc[0] + 0.7, A - 1.0, alc[1] - 0.7, A - 1.0, 3)
    E.eclats = [o["id"] for o in L.data["objects"][n:]]
    L.light(sum(alc) / 2, A - 2, "#ffd98a", 50, 0.1)
    L.light(xe + 0.5, A - 5.5, "#ff8fb1", 50, 0.15)
    return E


def arene_changeante_troupe(K, R, E, places, dormant):
    """Une vague : [(u, hauteur au-dessus du sol)] ; au sol si la hauteur est 0 (ou une corniche), volante sinon."""
    return [K.L.enemy(K.enemy_kind(R.id, flying=bool(h) and not isinstance(h, tuple)), E.u(u) + 0.5, E.A - (h[0] if isinstance(h, tuple) else h),
                      patrol_tiles=2, dormant=dormant) for u, h in places]


def arene_changeante_combat(K, R, E, vagues, changements, apres=()):
    """L'arène : les vagues, un circuit par vague qui a une suite (il envoie « open » à `changements[k]`), la fin gardée,
    les preuves. `apres` : ce qui a changé une fois la victoire acquise, pour la preuve de la sortie."""
    L = K.L
    zone = L.combat(min(E.u(2), E.u(len(range(*E.ar)))), E.top, max(E.u(2), E.u(len(range(*E.ar)))), R.F,
                    doors="%s,%s" % (E.grille, E.porte), waves=";".join(",".join(v) for v in vagues), lock=False)
    circuits = []
    for k, cibles in enumerate(changements):
        c = L.circuit(E.x0 + 5 + 7 * k, E.top - 4, cibles, need=len(vagues[k]))
        circuits.append(c)
        for e in vagues[k]:
            L.event(e, "killed", [{"type": "open", "target": c, "params": {"by": e}}])
    K.reussie(R, zone, "cleared", retirer=[zone, E.grille, E.porte, *circuits])
    P = list(K.passages(R))
    for p in P:
        K.preuve(R, "l'arène depuis %s : les vagues, puis l'alcôve" % p, p, E.eclats[0], mode="NO_DEATH")
    K.preuve(R, "l'arène vaincue, ressortir", E.eclats[0], P[0],
             remplace=[(zone, {"type": "decor"}), (E.grille, {"props": {"open": True}}), (E.porte, {"props": {"open": True}}), *apres])
    K.sans(R, [zone], E.eclats)
    return zone


@type_de_salle(depuis=(1, 1, 1, 0), tension=3, combat=True)
def arene_changeante(K, R, v):
    """Deux ou trois vagues dans une salle close dont le sol change après chacune."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    (arene_changeante_sol, arene_changeante_gravite, arene_changeante_magma, arene_changeante_eau)[v - 1](K, R)
    K.tiers(R, top_limit=R.F - 18)


def arene_changeante_sol(K, R):
    """1. Le sol s'ouvre : la première vague tombée, la dalle du centre cède ; il reste deux bords et une fosse entre eux."""
    L = K.L
    E = arene_changeante_salle(K, R, 26, 8, fosse=(7, 15))
    a, b = sorted((E.u(7), E.u(15)))
    dalles = [L.obj("crumble_platform", [x * T, E.A * T, 4 * T, T], "gameplay", {"delay": 0.6, "respawn": 0.0, "onEvent": True}) for x in (a, a + 4)]
    v1 = arene_changeante_troupe(K, R, E, [(5, 0), (11, 0), (17, 0)], True)
    v2 = arene_changeante_troupe(K, R, E, [(4, 0), (18, 0), (11, 5)], True)
    arene_changeante_combat(K, R, E, [v1, v2], [dalles], apres=[(d, {"type": "decor"}) for d in dalles])


def arene_changeante_gravite(K, R):
    """2. La gravité bascule : la première vague se bat au sol ; la seconde vole, et Nova la reçoit depuis le plafond."""
    L = K.L
    E = arene_changeante_salle(K, R, 26, 7)
    gravite = L.obj("gravity_zone", [E.ar[0] * T, E.top * T, (E.ar[1] - E.ar[0]) * T, (E.A - E.top) * T], "gameplay", {"active": False})
    v1 = arene_changeante_troupe(K, R, E, [(6, 0), (12, 0), (18, 0)], True)
    v2 = arene_changeante_troupe(K, R, E, [(5, 3), (12, 4), (18, 3)], True)
    zone = arene_changeante_combat(K, R, E, [v1, v2], [[gravite]])
    L.event(zone, "cleared", [{"type": "close", "target": gravite}])


def arene_changeante_magma(K, R):
    """3. Le magma gagne : trois vagues. Après chacune un bloc du plafond se fend et un tiers du sol brûle : le fond, puis
    l'entrée ; il reste le milieu, et une branche au-dessus de chaque coulée."""
    L = K.L
    E = arene_changeante_salle(K, R, 28, 9)
    magmas, blocs = [], []
    for a, b in ((16, 24), (0, 8)):
        x0, x1 = E.u(a, b)
        # Lot E : une rive de roche à chaque bout de la coulée (le magma ne s'étale jamais à l'air libre).
        L.solid(x0, E.A - 1, x0 + 1, E.A, K.ROCK)
        L.solid(x1 - 1, E.A - 1, x1, E.A, K.ROCK)
        m = L.obj("damage_zone", [(x0 + 1) * T, (E.A - 1) * T, (x1 - x0 - 2) * T, T], "gameplay",
                  {"style": "magma", "damage": 1, "interval": 0.8, "active": False, "rise": 0.8, "fall": 0.8, "bounce": True})
        bloc = L.cracked_wall(x0 + 3, E.top, E.top + 1, 2)
        L.event(bloc, "break", [{"type": "hint", "params": {"text": "Le plafond se fend : le magma gagne ce côté !", "duration": 3.0}}])
        L.event(bloc, "break", [{"type": "enable", "target": m}], delay=1.2)
        L.oneway(x0 + 2, x1 - 2, E.A - 3, K.BRANCH)
        magmas.append(m)
        blocs.append(bloc)
    v1 = arene_changeante_troupe(K, R, E, [(5, 0), (12, 0), (20, 0)], True)
    v2 = arene_changeante_troupe(K, R, E, [(11, 0), (6, 5), (16, 6)], True)
    v3 = arene_changeante_troupe(K, R, E, [(13, 0), (9, 6), (18, 5)], True)
    zone = arene_changeante_combat(K, R, E, [v1, v2, v3], [[blocs[0]], [blocs[1]]])
    L.event(zone, "cleared", [{"type": "disable", "target": ",".join(magmas)}])


def arene_changeante_eau(K, R):
    """4. L'eau monte (prouvée, mais le catalogue ne la veut qu'aux Lacs du dessous et au Cœur : `depuis` à 0 jusque-là) : la première vague se bat à pied. Quand elle tombe, l'eau emplit la salle : c'est à la nage qu'on
    atteint les tireurs, jusque-là hors de portée sur leurs corniches."""
    L = K.L
    E = arene_changeante_salle(K, R, 26, 12)
    # Sans prise au-dedans (les corniches ne se gagnent qu'à la nage) ; le mur d'entrée garde la sienne dehors, pour qui
    # passe par-dessus la salle : il est doublé d'une paroi lisse.
    K.objet(E.murs[1])["props"]["grip"] = False
    K.objet(L.solid(*((E.ar[0], E.top, E.ar[0] + 1) if E.s > 0 else (E.ar[1] - 1, E.top, E.ar[1])), E.A - 4, K.ROCK))["props"]["grip"] = False
    eau = L.liquid(E.ar[0], E.ar[1], E.A, E.A + 1, "water")  # dans l'épaisseur du sol : on ne la voit qu'une fois montée
    maree = L.obj("tide", [E.ar[0] * T, (E.A - 1) * T, (E.ar[1] - E.ar[0]) * T, T], "gameplay", {"liquid": eau, "rise": 8 * T, "speed": 40})
    corniches = [5, 16]
    for u in corniches:
        x0, x1 = E.u(u, u + 3)
        L.solid(x0, E.A - 8, x1, E.A - 7, K.ROCK)
    v1 = arene_changeante_troupe(K, R, E, [(6, 0), (12, 0), (19, 0)], True)
    v2 = [L.enemy("akene", sum(E.u(u, u + 3)) / 2, E.A - 8, patrol_tiles=1, dormant=True) for u in corniches]
    zone = arene_changeante_combat(K, R, E, [v1, v2], [[maree]])
    L.event(zone, "cleared", [{"type": "close", "target": maree}])


# ---------------------------------------------------------------------- défis facultatifs, exploration et repos (Racines)


def constellation_loge(K, R, w=10, h=5, devant=4):
    """Une loge fermée posée au sol, contre un mur ou au milieu de la salle (K.alcove, elle, demande un mur sans porte) : un toit,
    une paroi au fond, `devant` tuiles réservées devant. La porte reste à poser : L.door(xd, R.F - h, h). Rend, comme K.alcove,
    (colonne de la porte, x0 et x1 du dedans, sens : 1 si la salle est à droite de la porte, -1 sinon)."""
    L, F = K.L, R.F
    places = []
    for x in range(R.X0, R.x1 - w - 1):
        for sens in (1, -1):
            d0, d1 = (x + w + 2, x + w + 2 + devant) if sens > 0 else (x - devant, x)
            if R.free(x, F - h - 4, x + w + 2, F) and R.free(d0, F - h - 4, d1, F):
                places.append((x, sens, d0, d1))
    if not places:
        raise K.Impossible("pas de place pour la loge")
    places.sort(key=lambda p: min(p[0] - R.X0, R.x1 - p[0] - w - 2))  # près d'un bord : le milieu de la salle reste au défi
    x, sens, d0, d1 = random.choice(places[:8])
    L.solid(x, F - h - 1, x + w + 2, F - h, K.ROCK)  # le toit, porte comprise
    fond = x if sens > 0 else x + w + 1
    L.solid(fond, F - h, fond + 1, F, K.ROCK)
    R.take(x, F - h - 4, x + w + 2, F)
    R.take(d0, F - h - 4, d1, F)
    K.calme(R, min(x, d0), F - h - 4, max(x + w + 2, d1), F)
    return (x + w + 1 if sens > 0 else x), x + 1, x + w + 1, sens


def constellation_etoile(K, x, y, cachee=False):
    """Une étoile : un orbe d'énergie (il revient à chaque visite ; un éclat déjà pris bloquerait la porte pour toujours)."""
    e = K.L.orb("energy_orb", x, y)
    if cachee:
        K.objet(e)["props"]["hidden"] = True
    return e


def constellation_fin(K, R, source, trigger, cachees, retirer=(), changer=None):
    """La fin de la salle, qui montre aussi ce qu'elle cachait : le jeu refuse un objet caché que la fin ne fait pas paraître."""
    if cachees:
        K.L.event(source, trigger, [{"type": "spawn", "target": e} for e in cachees])
    K.reussie(R, source, trigger, retirer=retirer, changer={**(changer or {}), **{e: {"hidden": False} for e in cachees}})


def constellation_tresor(K, R, x0, x1, objet=None, n=1, eclats=10):
    """Ce que garde la loge : des éclats, ou un objet du sac. Rend les identifiants."""
    L, F, a = K.L, R.F, len(K.L.data["objects"])
    if objet:
        L.obj("om_objet", [(x0 + x1) / 2 * K.T - 8, F * K.T - 28, 16, 16], props={"objet": objet, "n": n})
    else:
        L.shards_line(x0 + 1.5, F - 1.5, x1 - 1.5, F - 1.5, eclats)
    L.light((x0 + x1) / 2, F - 3, "#ffd98a", 90, 0.1)
    return [o["id"] for o in L.data["objects"][a:] if o["type"] != "light"]


def constellation_tige(K, R, n, x=None, loin=()):
    """Un tronc creux, ouvert en bas : `n` fleurs en quinconce y montent, une étoile au-dessus de chacune sauf la première.
    Ses parois sont sans prise : on n'y monte que par les fleurs. Sans `x` : rend les colonnes où il tient, à l'écart de `loin`.
    Avec `x` : le bâtit là et rend [(étoile, où se tenir dessous)]."""
    L, F, W = K.L, R.F, 10
    haut = F - 4 * n - 5  # le dessous du toit
    if x is None:
        return [x for x in range(R.X0 + 3, R.x1 - W - 3)
                if R.free(x - 3, haut - 2, x + W + 3, F) and all(abs(x - p) >= W + 12 for p in loin)]
    R.take(x - 3, haut - 2, x + W + 3, F)
    K.calme(R, x, haut - 1, x + W, F)
    L.solid(x, haut - 1, x + W, haut, K.ROCK)
    for mur in (x, x + W - 1):
        K.objet(L.solid(mur, haut, mur + 1, F - 7, K.ROCK))["props"]["grip"] = False
    cote = random.randrange(2)
    etoiles = []
    for k in range(n):
        bx = x + 1 if (k + cote) % 2 == 0 else x + 6
        y = F - 4 - 4 * k
        L.bud(bx, y, 3, radius=96, stay=2.5, regrow=2.0)
        if k:
            etoiles.append((constellation_etoile(K, bx + 1.5, y - 2), (bx + 1.5, y)))
    L.light(x + W / 2, F - 9, "#ffb3d9", 110, 0.1)
    return etoiles


@type_de_salle(depuis=(1, 1, 1, 0, 1), tension=1)
def constellation(K, R, v):
    """Toucher les étoiles de la salle : chacune allume une lampe au-dessus de la grille d'une loge. 1 : cinq sur huit, à choisir.
    2 : le fil, chacune fait paraître la suivante. 3 : l'éclosion, sur des fleurs qui s'ouvrent et se referment. 5 : la figure,
    des lampes placées comme les étoiles, dont une cachée. (4, d'un seul trait : attend la remise à zéro du compte.)"""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, h = K.L, R.F, 5
    xd, x0, x1, s = constellation_loge(K, R, w=10, h=h)
    K.fiche(R, recompense="objet" if v in (2, 5) else "eclats")
    porte = L.door(xd, F - h, h)
    tresor = constellation_tresor(K, R, x0, x1, *{2: ("gfiole",), 5: ("etoile",)}.get(v, ()), eclats=12 if v == 3 else 10)
    fin = L.trigger(*((x1 - 2, F - h, x1, F) if s > 0 else (x0, F - h, x0 + 2, F)))  # juste derrière la grille : un om_objet ne se pose pas sous un déclencheur
    cachees = []  # ce que la salle cache : la fin le montre aussi, pour que rien ne reste caché pour toujours
    panneau = lambda texte: L.sign(xd + 2.5 * s + 0.5, F, texte)
    lampes = lambda n: L.circuit(xd + 0.5, F - h - 3, porte, need=n)  # une lampe par étoile demandée, au-dessus de la grille
    P = list(K.passages(R))
    ouverte = [(porte, {"props": {"open": True}})]
    eclats = lambda etoiles: [(e, {"type": "shard"}) for e in etoiles]  # pour le solveur : l'étoile est elle-même l'étape à ramasser

    def compter(etoiles, circuit):
        for e in etoiles:
            L.event(e, "collected", [{"type": "activate", "target": circuit, "params": {"by": e}}])

    def lieux(branches, ecart=0):
        """Où poser une étoile, de la moins chère à la plus chère : (x, y de l'étoile, où se tenir). Le sol, puis les branches."""
        sol = [(x + 1.5, F - 1.5, (x + 1.5, F)) for x in K.floor_spots(R, 3)]
        random.shuffle(sol)
        out = []
        for l in sol + [((a + b) / 2, y - 2, ((a + b) / 2, y)) for a, b, y in sorted(branches, key=lambda b: (-b[2], b[0]))]:
            if all(abs(l[0] - o[0]) >= max(ecart, 6) or abs(l[1] - o[1]) >= (6 if ecart else 3) for o in out):
                out.append(l)
        return out

    if v == 1:
        tous = lieux(K.tiers(R))
        bas, hauts = [l for l in tous if l[1] == F - 1.5][:2], [l for l in tous if l[1] < F - 1.5]
        if len(bas) < 2 or len(hauts) < 6:
            raise K.Impossible("pas assez de place pour huit étoiles")
        choisis = bas + [hauts[round(i * (len(hauts) - 1) / 5)] for i in range(6)]
        etoiles = [constellation_etoile(K, x, y) for x, y, _ in choisis]
        compter(etoiles, lampes(5))
        panneau("Cinq étoiles ouvrent la grille. La salle en compte huit : prends celles qui te coûtent le moins.")
        for p in P:
            K.preuve(R, "cinq étoiles puis la loge depuis " + p, p, fin, etapes=etoiles[:5], mode="HUNDRED_PERCENT", remplace=eclats(etoiles[:5]))
        for e in etoiles[5:]:
            K.preuve(R, "une étoile chère", P[0], e)
        K.sans(R, etoiles[:4], tresor + [fin])
    elif v == 2:
        tous = lieux(K.tiers(R))
        if len(tous) < 5:
            raise K.Impossible("pas assez de place pour le fil")
        fil = [min(tous, key=lambda l: abs(l[0] - (R.X0 + R.x1) / 2) + 2 * abs(l[1] - (F - 14)))]  # la première : au milieu, bien en vue
        while len(fil) < 5:  # la suivante : loin de celle qu'on vient de prendre
            fil.append(max((l for l in tous if l not in fil), key=lambda l: abs(l[0] - fil[-1][0]) + 2 * abs(l[1] - fil[-1][1])))
        etoiles = [constellation_etoile(K, x, y, cachee=i > 0) for i, (x, y, _) in enumerate(fil)]
        cachees = etoiles[1:]
        for a, b in zip(etoiles, etoiles[1:]):
            L.event(a, "collected", [{"type": "spawn", "target": b}])
        L.event(etoiles[-1], "collected", [{"type": "open", "target": porte}])
        panneau("Une étoile en fait paraître une autre. Suis le fil jusqu'au bout : la dernière ouvre la cache.")
        for p in P:
            K.preuve(R, "la première étoile depuis " + p, p, etoiles[0])
        for i in range(4):
            K.preuve(R, "le fil, de l'étoile %d à la suivante" % (i + 1), fil[i][2], etoiles[i + 1])
        K.preuve(R, "de la dernière étoile à la cache", fil[4][2], fin, remplace=ouverte)
        K.sans(R, etoiles[-1:], tresor + [fin])
    elif v == 3:
        # Deux troncs creux (quatre fleurs, puis trois), ou un seul, plus haut : cinq étoiles.
        xs = constellation_tige(K, R, 4)
        deux = [(a, b) for a in xs for b in constellation_tige(K, R, 3, loin=[a])]
        if deux:
            a, b = random.choice(deux)
            fleurs = constellation_tige(K, R, 4, a) + constellation_tige(K, R, 3, b)
        elif constellation_tige(K, R, 6):
            fleurs = constellation_tige(K, R, 6, random.choice(constellation_tige(K, R, 6)))
        else:
            raise K.Impossible("pas de place pour un tronc creux")
        etoiles = [e for e, _ in fleurs]
        compter(etoiles, lampes(len(etoiles)))
        panneau("Ces fleurs s'ouvrent quand tu approches, puis se referment. Une étoile attend au-dessus de chacune, sauf la plus basse.")
        for e in etoiles:
            K.preuve(R, "une étoile sur sa fleur", P[0], e)
        for p in P:
            K.preuve(R, "la loge depuis " + p, p, fin, remplace=ouverte)
        K.sans(R, etoiles[:1], tresor + [fin])
        K.tiers(R)
    else:
        # Le tableau : au-dessus de la loge, la salle en petit (une tuile pour trois), une lampe par étoile.
        tw, th = 22, 12
        tx = max(R.X0, min(R.x1 - tw, round((x0 + x1) / 2 - tw / 2)))
        ty = F - h - 2 - th
        if not R.free(tx, ty - 1, tx + tw, F - h - 4):
            raise K.Impossible("pas de place pour le tableau")
        R.take(tx, ty - 1, tx + tw, F - h - 4)
        K.calme(R, tx, ty - 1, tx + tw, F - h - 4)
        L.solid(tx, ty, tx + tw, ty + th - 2, K.ROCK, deco=False, layer="bg_decor", collision=False)
        # L'étoile cachée : dans une butte qui n'en est pas une, parmi de vraies.
        buttes = [x for x in K.floor_spots(R, 9)]
        if len(buttes) < 1:
            raise K.Impossible("pas de place pour la butte")
        bx = random.choice(buttes) + 1
        R.take(bx - 1, F - 6, bx + 8, F)
        L.fake_wall(bx, F - 4, bx + 7, F, K.ROCK)
        vraies = [x for x in K.floor_spots(R, 9) if abs(x + 1 - bx) >= 14]
        for x in random.sample(vraies, min(1, len(vraies))):
            L.solid(x + 1, F - 4, x + 8, F, K.ROCK)
            R.take(x, F - 6, x + 9, F)
        # Cinq étoiles en vue, loin les unes des autres : deux lampes ne se touchent jamais sur le tableau.
        cachee = (bx + 3.5, F - 1.5, (bx + 3.5, F))
        ecart = lambda a, b: abs(a[0] - b[0]) >= 16 or abs(a[1] - b[1]) >= 7
        tous, choisis = lieux(K.tiers(R)), [cachee]
        while len(choisis) < 6:
            libres = [l for l in tous if all(ecart(l, c) for c in choisis)]
            if not libres:
                raise K.Impossible("pas assez de place pour la figure (%d lieux, %d choisis)" % (len(tous), len(choisis)))
            choisis.append(max(libres, key=lambda l: min(abs(l[0] - c[0]) + 2 * abs(l[1] - c[1]) for c in choisis)))
        choisis = choisis[1:] + [cachee]
        etoiles = [constellation_etoile(K, x, y) for x, y, _ in choisis]
        compte = lampes(len(etoiles))
        compter(etoiles, compte)
        for e, (x, y, _) in zip(etoiles, choisis):
            lampe = L.circuit(tx + 2 + (x - R.X0) / (R.x1 - R.X0) * (tw - 4), ty + (y - R.Y0) / (F - R.Y0) * (th - 3.5), "", need=1)
            L.event(e, "collected", [{"type": "activate", "target": lampe, "params": {"by": e}}])
        panneau("Les lampes du tableau sont placées comme les étoiles de la salle. Celle qui reste éteinte te dit où chercher.")
        for p in P:
            K.preuve(R, "toutes les étoiles puis la loge depuis " + p, p, fin, etapes=etoiles, mode="HUNDRED_PERCENT", remplace=eclats(etoiles))
        K.sans(R, etoiles[-1:], tresor + [fin])
    constellation_fin(K, R, fin, "enter", cachees, retirer=[porte])
    K.calme(R, xd - 3, F - h - 5, xd + 4, F)
    L.light(xd + 0.5, F - h - 2.2, "#7cf0a8", 70, 0.1)


def trois_grilles_voute(K, R, cw=6, h=5, devant=5):
    """Trois loges en enfilade contre un bord de la salle, une grille devant chacune : on entre par celle de bronze, puis l'argent,
    puis l'or, tout au fond. Dans chaque loge, un levier rouvre la grille par où l'on est entré : on n'y reste jamais enfermé.
    Rend (sens, bouche, [bronze, argent, or]) ; chaque loge : {porte, circuit, levier, x0, x1}. Sens 1 : la salle est à droite."""
    L, F, w = K.L, R.F, 3 * cw + 4
    places = []
    for x in range(R.X0, R.x1 - w + 1):
        for sens in (1, -1):
            d0, d1 = (x + w, x + w + devant) if sens > 0 else (x - devant, x)
            if R.free(x, F - h - 4, x + w, F) and R.free(d0, F - h - 4, d1, F):
                places.append((x, sens, d0, d1))
    places = [p for p in places if min(p[0] - R.X0, R.x1 - p[0] - w) <= 12 and (p[1] > 0) == (p[0] - R.X0 < R.x1 - p[0] - w)]
    if not places:
        raise K.Impossible("pas de place pour les trois loges")
    x, sens, d0, d1 = random.choice(places)
    L.solid(x, F - h - 1, x + w, F - h, K.ROCK)
    fond = x if sens > 0 else x + w - 1
    L.solid(fond, F - h, fond + 1, F, K.ROCK)
    R.take(x, F - h - 4, x + w, F)
    R.take(d0, F - h - 4, d1, F)
    K.calme(R, min(x, d0), F - h - 4, max(x + w, d1), F)
    loges = []
    for i, couleur in enumerate(("#ffd24a", "#cfd8e6", "#d08a4a")):  # de l'or, au fond, au bronze
        a = fond + sens * (1 + i * (cw + 1)) if sens > 0 else fond - (i + 1) * (cw + 1) + 1
        xd = a + cw if sens > 0 else a - 1
        porte = L.door(xd, F - h, h)
        circuit = L.circuit(xd + 0.5, F - h - 3, porte, need=1)  # le chrono OU le levier du dedans
        levier = L.lever(xd - 1.5 if sens > 0 else xd + 2.5, F, circuit)
        L.light(xd + 0.5, F - h - 1.6, couleur, 70, 0.1)
        loges.insert(0, {"porte": porte, "circuit": circuit, "levier": levier, "x0": a, "x1": a + cw,
                         "fond": a + 1.5 if sens > 0 else a + cw - 1.5})
    return sens, (x + w if sens > 0 else x), loges


def trois_grilles_gains(K, R, loges):
    """Bronze : 5 éclats ; argent : deux fioles ; or : une étoile de vie. Rend, par loge, ce qu'elle garde."""
    L, F, out = K.L, R.F, []
    for i, g in enumerate(loges):
        a = len(L.data["objects"])
        if i == 0:
            L.shards_line(g["x0"] + 1, F - 1.5, g["x1"] - 1, F - 1.5, 5)
        else:
            for dx in ((-1, 1), (0,))[i - 1]:  # un objet par pièce : à plusieurs, il se reprendrait sac plein
                L.obj("om_objet", [(g["fond"] + dx) * K.T - 8, F * K.T - 28, 16, 16], props={"objet": ("fiole", "etoile")[i - 1], "n": 1})
        out.append([o["id"] for o in L.data["objects"][a:]])
    return out


def trois_grilles_chrono(K, R, x, y, loges, temps):
    """Le levier qui ouvre les trois grilles, et les deux qui retombent avant la fin : l'or, puis l'argent (`temps` : bronze,
    argent, or, en secondes)."""
    L = K.L
    chrono = L.timed_lever(x, y, ",".join(g["circuit"] for g in loges), duration=temps[0])
    for g, t in list(zip(loges, temps))[1:]:
        L.event(chrono, "activate", [{"type": "close", "target": g["circuit"], "params": {"by": chrono}}], once=False, delay=t)
    K.calme(R, x - 2, y - 5, x + 2, y)
    L.light(x, y - 3, "#7cf0a8", 60, 0.1)
    return chrono


def trois_grilles_temps(longueurs, peine=0.0):
    """Les trois durées, pour des trajets de ces longueurs (bronze, argent, or) en tuiles : Nova court 9,4 tuiles par seconde."""
    b, a, o = (d / 9.4 + peine for d in longueurs)
    return [round(2.3 * b + 2, 1), round(1.8 * a + 1.5, 1), round(1.45 * o + 1, 1)]


@type_de_salle(depuis=(1, 1, 1), tension=3)
def trois_grilles(K, R, v):
    """Un levier ouvre trois grilles en enfilade ; l'or retombe d'abord, puis l'argent, puis le bronze. 1 : la course, des souches
    à sauter. 2 : la cueillette, cinq lanternes à rallumer avant de courir. 3 : l'aller-retour, le levier est
    perché au fond et l'on revient par la tyrolienne. (4 attend un cadran ; 5, le témoin, n'est pas encore écrit.)"""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, h = K.L, R.F, 5
    s, bouche, loges = trois_grilles_voute(K, R, h=h)
    K.fiche(R, recompense="objet")
    gains = trois_grilles_gains(K, R, loges)
    or_ = loges[2]
    tire = {"used": True, "oneShot": True}
    cachees = []
    fonds = [abs(g["fond"] - bouche) for g in loges]  # de la bouche au trésor de chaque loge
    P = list(K.passages(R))

    def prouver(chrono, depart, temps, etapes=(), etoiles=(), zones=()):  # une étoile se prouve en éclat : paraître au levier, être prise, allumer sa lanterne
        for i, (g, nom) in enumerate(zip(loges, ("bronze", "argent", "or"))):
            K.preuve(R, "%s : du levier à la loge" % nom, depart, (g["fond"], F), etapes=[chrono, *etapes], mode="HUNDRED_PERCENT", marge=0.7,
                     remplace=[(chrono, {"props": {"duration": temps[i]}}), *((e, {"type": "shard"}) for e in etoiles), *((z, {"type": "decor"}) for z in zones)])
            K.preuve(R, "%s : ressortir" % nom, (g["fond"], F), (bouche + 2 * s, F), etapes=[g["levier"]], mode="HUNDRED_PERCENT")
        for p in P:
            K.preuve(R, "le levier depuis " + p, p, chrono)
        K.sans(R, [chrono], [i for g in gains for i in g] + [g["levier"] for g in loges])

    if v == 1:
        xs = [x + 2 for x in K.floor_spots(R, 4) if 24 <= s * (x + 2 - bouche) <= 46]
        if not xs:
            raise K.Impossible("pas de place pour la course")
        xl = random.choice(xs)
        a, b = sorted((xl, bouche))
        if not R.free(a + 5 if s > 0 else a + 3, F - 8, b - 3 if s > 0 else b - 5, F - 6):
            raise K.Impossible("la piste est coupée")
        if not R.free(a + 6, F - 2, b - 6, F):  # (les 5 tuiles devant la bouche et la place du levier sont déjà prises)
            raise K.Impossible("un trou du sol coupe la piste")
        R.take(xl - 3, F - 5, xl + 3, F)
        # Les souches : deux tuiles de haut, à franchir sans casser sa course.
        souches = []
        for x in random.sample(range(int(a) + 6, int(b) - 7), int(b - a) - 13):
            if len(souches) < 3 and R.free(x - 2, F - 5, x + 4, F) and all(abs(x - o) >= 8 for o in souches):
                souches.append(x)
                L.solid(x, F - 2, x + 2, F, K.ROCK)
                R.take(x - 2, F - 5, x + 4, F)
        if len(souches) < 2:
            raise K.Impossible("pas de place pour les souches")
        R.take(a, F - 3, b, F)  # des branches au-dessus de la piste, jamais dedans
        temps = trois_grilles_temps([abs(xl - bouche) + f for f in fonds], peine=0.35 * len(souches))
        chrono = trois_grilles_chrono(K, R, xl, F, loges, temps)
        L.sign(xl - 2.5 * s, F, "Ce levier ouvre trois grilles. Celle d'or retombe la première, puis celle d'argent, puis celle de bronze. "
                                "Dans chaque loge, un levier te rouvre la sortie.")
        K.tiers(R, top_limit=F - 12)
        prouver(chrono, (xl, F), temps)
    elif v == 2:
        # La cueillette : cinq lanternes entre le levier et les loges, au sol et en l'air. Le levier les éteint et lance le compte ; on les
        # rallume toutes en passant, puis la grille. Chaque essai repart de zéro : rien ne reste d'un essai manqué.
        xs = [x + 2 for x in K.floor_spots(R, 4) if 22 <= s * (x + 2 - bouche) <= 42 and R.X0 + 9 <= x + 2 <= R.x1 - 9]
        xs = [x for x in xs if R.free(*((bouche + 5, F - 12, x - 3) if s > 0 else (x + 3, F - 12, bouche - 5)), F)]
        if not xs:
            raise K.Impossible("pas de place pour la cueillette")
        xl = random.choice(xs)
        d = abs(xl - bouche)
        vers = lambda t: xl - s * t  # à t tuiles du levier, vers les loges
        R.take(min(xl, bouche), F - 12, max(xl, bouche), F)
        xa, xe = vers(d * 0.3), vers(d * 0.66)
        L.oneway(round(xa) - 3, round(xa) + 3, F - 5, K.BRANCH)
        L.oneway(round(xe) - 3, round(xe) + 3, F - 6, K.BRANCH)
        places = [(vers(4), F - 1.5), (round(xa), F - 7), (round(xa) - 4 * s, F - 9), (vers(d * 0.48), F - 1.5), (round(xe), F - 8)]
        temps = trois_grilles_temps([d + f for f in fonds], peine=5.5)
        chrono = trois_grilles_chrono(K, R, xl, F, loges, temps)
        compte = L.circuit(xl, F - 7, ",".join(g["circuit"] for g in loges), need=len(places))  # ses lampes : les lanternes allumées
        K.calme(R, xl - 3, F - 9, xl + 3, F - 5)
        touches, zones, zero = [], [], []
        cachees = touches
        for x, y in places:
            lampe = L.circuit(x, y, "", need=1)  # elle montre ; c'est le compte qui compte (un circuit ne dit pas son nom à un autre)
            touche = L.trigger(x - 1, y - 1.5, x + 1, y + 1.5, once=False)
            allume = [{"type": "activate", "target": "%s,%s" % (lampe, compte), "params": {"by": touche}}]
            K.calme(R, x - 2, y - 2, x + 2, y + 2)
            L.event(touche, "enter", allume, once=False)
            etoile = constellation_etoile(K, x, y, cachee=True)  # au premier essai, une étoile paraît dans chaque lanterne
            L.event(etoile, "collected", allume)
            zero += [{"type": "close", "target": "%s,%s" % (lampe, compte), "params": {"by": touche}}, {"type": "spawn", "target": etoile}]
            touches.append(etoile)
            zones.append(touche)
        L.event(chrono, "activate", zero, once=False)
        for g in loges:  # la grille demande le chrono ET le compte ; le levier du dedans vaut les deux
            K.objet(g["circuit"])["props"]["need"] = 2
            L.event(g["levier"], "activate", [{"type": "activate", "target": g["circuit"], "params": {"by": g["levier"] + "+"}}])
        L.sign(xl + 2.5 * s, F, "Ce levier éteint les cinq lanternes et lance le compte à rebours. Rallume-les toutes en passant dedans, "
                                "dans l'ordre que tu veux : les grilles s'ouvrent alors, si elles ne sont pas déjà retombées.")
        K.tiers(R, top_limit=F - 16)
        # La preuve joue le premier essai, étoile par étoile : sans les zones, qui allumeraient une lanterne à côté de son éclat.
        prouver(chrono, (xl, F), temps, etapes=touches, etoiles=touches, zones=zones)
    else:
        # L'aller-retour : le levier est perché au fond ; on y monte par des branches, on en revient par la tyrolienne.
        xs = [x for x in range(R.X0 + 2, R.x1 - 9) if 26 <= s * (x + 3.5 - bouche) <= 50 and R.free(x - 2, F - 19, x + 9, F)]
        if not xs:
            raise K.Impossible("pas de place pour le perchoir")
        px = max(xs, key=lambda x: abs(x + 3.5 - bouche))
        R.take(px - 2, F - 19, px + 9, F)
        L.oneway(px + 2, px + 7, F - 4, K.BRANCH)
        L.oneway(px, px + 5, F - 8, K.BRANCH)
        L.oneway(px, px + 7, F - 12, K.BRANCH)
        xl = px + 3.5
        za, zb = (px - 1 if s > 0 else px + 8), bouche + 6 * s
        ligne = L.zipline(za, F - 15, zb, F - 3)
        long = ((za - zb) ** 2 + 12 ** 2) ** 0.5
        vol = long / (260 / K.T) + 1.0  # la tyrolienne file à 260 px/s ; le temps de la saisir
        temps = [round(m * (vol + (6 + f) / 9.4) + c, 1) for f, m, c in zip(fonds, (2.3, 1.8, 1.45), (2, 1.5, 1))]
        chrono = trois_grilles_chrono(K, R, xl, F - 12, loges, temps)
        L.sign(px + 4.5, F, "Le levier est là-haut. Il ouvre trois grilles, à l'autre bout de la salle : celle d'or retombe la première. "
                            "Pour revenir à temps, saute et attrape la tyrolienne.")
        K.tiers(R, top_limit=F - 20)
        mi = K.lieu(R, ((za + zb) / 2, F - 9 + 1.5))  # sous la ligne, à mi-course : les pieds de Nova pendue
        prouver(chrono, (xl, F - 12), temps, etapes=[mi])
    constellation_fin(K, R, or_["levier"], "activate", cachees, retirer=[g["porte"] for g in loges], changer={g["levier"]: tire for g in loges})


def epreuve_du_pouvoir_galerie(K, R, w, hh, devant=4):
    """Une galerie fermée posée au sol, collée à un bord de la salle ou plantée plus loin : un toit, un fond, une porte
    basse pour bouche. Tous ses murs sont sans prise. Décollée du bord, elle reçoit des branches des deux côtés : on la passe
    par son toit. Rend (sens, bouche, t, mur) ; t(a, b) : les colonnes de a à b tuiles de la bouche vers le fond ;
    mur(c0, y0, c1, y1) pose un bloc sans prise. Sens 1 : la salle est à droite de la bouche."""
    L, F = K.L, R.F
    places = []
    for sens in (1, -1):
        for recul in (0, *range(4, R.x1 - R.X0 - w - devant + 1)):  # du bord au fond de la galerie : collée, ou la place de 4 tuiles de branches
            x = R.X0 + recul if sens > 0 else R.x1 - w - recul
            d0, d1 = (x + w, x + w + devant) if sens > 0 else (x - devant, x)
            r0, r1 = (x - min(recul, 4), x) if sens > 0 else (x + w, x + w + min(recul, 4))
            if R.free(x, F - hh - 4, x + w, F) and R.free(d0, F - hh - 4, d1, F) and (not recul or R.free(r0, F - hh - 4, r1, F)):
                places.append((x, sens, d0, d1, r0, r1))
    if not places:
        raise K.Impossible("pas de place pour la galerie")
    x, sens, d0, d1, r0, r1 = random.choice(places)
    bouche = x + w if sens > 0 else x

    def t(a, b):
        return (bouche - b, bouche - a) if sens > 0 else (bouche + a, bouche + b)

    def mur(c0, y0, c1, y1):
        K.objet(L.solid(c0, y0, c1, y1, K.ROCK))["props"]["grip"] = False
    mur(x, F - hh - 1, x + w, F - hh)
    mur(*(t(w - 1, w)[0], F - hh, t(w - 1, w)[1], F))
    mur(*(t(0, 1)[0], F - hh, t(0, 1)[1], F - 4))  # la bouche : une porte basse, rien n'entre par le haut
    R.take(x, F - hh - 4, x + w, F)
    R.take(d0, F - hh - 4, d1, F)
    if r1 > r0:
        R.take(r0, F - hh - 4, r1, F)
        for k in range(1, (hh + 4) // 4 + 1):
            if 4 * k < hh + 1:
                L.oneway(d0, d1, F - 4 * k, K.BRANCH)
                L.oneway(r0, r1, F - 4 * k, K.BRANCH)
    K.calme(R, min(x, d0), F - hh - 4, max(x + w, d1), F)
    return sens, bouche, t, mur


# Les leçons des autres pouvoirs. Un TRACÉ est un couple (pouvoir, style) : les cinq variantes du catalogue sont cinq styles
# de leçon (1 la leçon, 2 sans toucher terre, 3 le détournement, 4 le geste retenu, 5 un seul par saut), et chaque pouvoir a les
# siens. Le pouvoir à enseigner est celui que donne `K.lecon(R)` (outremonde.py, d'après tools/levelgen/outremonde_tablettes.py :
# la tablette la plus proche en amont, que Nova a FORCÉMENT en entrant) ; sans lui, ou s'il rend None, le type fait ce qu'il a
# toujours fait : le Dash, derrière un mur de cristal. Un tracé n'est tiré que s'il est dans TRACES_PROUVES : au solveur pour ce
# que le solveur sait jouer, par un test du jeu qui rejoue le geste sinon (tests/test_outremonde_lecons.cpp). Dans un arbre
# d'essai, OM_LECON="pouvoir" force le pouvoir de ses salles nouvelles (pas des livrées) et lève cette garde.
TRACES_PROUVES = {
    # Au solveur, dans un monde agrandi de six salles : 11 courses trouvées sur 11 ; et la contre-épreuve — le deuxième mur n'est
    # pas trouvé sans pouvoir (il l'est avec le Dash seul : le Dash vaut un troisième saut), le dernier ni avec le Dash seul ni
    # avec le Triple saut seul.
    ("triple_jump", 1),
    # Par le jeu lui-même (tests/test_outremonde_lecons.cpp : la salle bâtie par ce type, le geste rejoué pas à pas, le trésor
    # pris ; et sans le geste, rien ne s'ouvre). Le solveur prouve le reste : accès, passages, trésor une fois tout ouvert.
    ("wave", 1),
    # ("shield", 1) : joué et réussi par le même test, mais hors tirage tant qu'aucune tablette du Bouclier n'est dans le monde —
    # d'ici là, la preuve dit son trésor « HORS D'ATTEINTE » (elle ne donne que les pouvoirs que le monde donne).
    # ("charge_shot", 1) : joué et réussi par le même test, mais hors tirage — le contrôle d'accès de outremonde_preuve.py veut
    # qu'un récepteur soit atteint à pied, et celui-ci ne se touche que de loin (« HORS D'ATTEINTE » pour le trésor).
}
LECONS = {}


def lecon(pouvoir, style):
    def inscrire(f):
        LECONS[pouvoir, style] = f
        return f
    return inscrire


def epreuve_du_pouvoir_lecon(K, R, v):
    """Le tracé de la salle s'il n'est pas l'un de ceux du Dash : bâtit la salle et rend True, ou rend False (le Dash)."""
    force = os.environ.get("OM_LECON", "")
    if force and K.age[R.id] < max(K.age.values()):
        force = ""  # a room delivered keeps its lesson (2.200.0): the tree of essai teaches in its own new rooms only
    pouvoir = force or (K.lecon(R) if hasattr(K, "lecon") else None)
    if not pouvoir or (pouvoir == "dash" and v <= 3):
        if v > 3:
            raise K.Impossible("pas de tracé pour ce pouvoir")
        return False
    if (pouvoir, v) not in LECONS or not (force or (pouvoir, v) in TRACES_PROUVES):
        raise K.Impossible("pas de tracé pour ce pouvoir")
    LECONS[pouvoir, v](K, R)
    return True


@lecon("triple_jump", 1)
def _lecon_triple_jump_1(K, R):
    """Le Triple saut, la leçon : trois murs à passer l'un après l'autre, chacun depuis le sol, sans danger. Le premier se
    passe en deux sauts, le deuxième en demande trois, le dernier trois et le Dash vers le haut (Nova a le Dash : le Triple
    saut des Racines est derrière un mur de cristal ; sans mur devant la salle, pas de leçon ici). Aucun mur ne se grimpe."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    if K.zone(R.id) is None:
        raise K.Impossible("la leçon du Triple saut compte sur le Dash : la salle n'est pas derrière un mur de cristal")
    L, F = K.L, R.F
    P = list(K.passages(R))
    # Mesuré au solveur : deux sauts 6,4 tuiles, trois 9,1 ; deux sauts et le Dash 10,7 ; trois et le Dash 13,4.
    h1, h2, h3 = 5, 8, 12
    w, hh = 25, h3 + 5
    s, bouche, t, mur = epreuve_du_pouvoir_galerie(K, R, w, hh)
    K.fiche(R, recompense="eclats")
    milieu = lambda a, b: sum(t(a, b)) / 2
    for a, b, h in ((5, 7, h1), (11, 13, h2), (17, w - 1, h3)):
        c0, c1 = t(a, b)
        mur(c0, F - h, c1, F)
    # Un linteau entre deux murs : on passe dessous, donc chaque mur se prend depuis le sol, jamais du sommet d'avant.
    for a in (8, 14):
        c0, c1 = t(a, a + 1)
        mur(c0, F - hh, c1, F - 3)
    f0, f1 = t(18.5, 20)
    fin = L.trigger(f0, F - h3 - 4, f1, F - h3)
    a, b = t(20.5, w - 2)
    L.shards_line(a, F - h3 - 1.5, b, F - h3 - 1.5, 6)
    L.light(milieu(20, w - 1), F - h3 - 3, "#ffd98a", 90, 0.1)
    for a in (6, 12):
        L.light(milieu(a, a), F - 10, "#39f0d8", 60, 0.1)
    L.sign(bouche + 2 * s, F, "Trois murs, aucun ne se grimpe. Le premier : deux sauts. Le deuxième : un troisième saut, en l'air. "
                              "Le dernier : trois sauts, puis le Dash vers le haut.")
    K.reussie(R, fin, "enter")
    K.tiers(R)
    lieux = [(milieu(1, 5), F), (milieu(7, 11), F), (milieu(13, 17), F), (milieu(20, w - 1), F - h3)]
    tous = ["dash", "triple_jump"]
    K.preuve(R, "le premier mur", lieux[0], lieux[1], pouvoirs=tous)
    K.preuve(R, "le deuxième mur", lieux[1], lieux[2], pouvoirs=tous)
    K.preuve(R, "le dernier mur", lieux[2], lieux[3], pouvoirs=tous)
    K.preuve(R, "ressortir", lieux[3], (bouche + 2 * s, F), pouvoirs=tous)
    for p in P:
        K.preuve(R, "le pied des murs depuis " + p, p, lieux[0], pouvoirs=tous)


def _lecon_galerie(K, R, w, hh):
    """La galerie d'une leçon sans mur de cristal devant : (sens, bouche, t, mur, milieu, les passages de la salle)."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    P = list(K.passages(R))
    s, bouche, t, mur = epreuve_du_pouvoir_galerie(K, R, w, hh)
    K.fiche(R, recompense="eclats")
    return s, bouche, t, mur, (lambda a, b: sum(t(a, b)) / 2), P


def _lecon_fin(K, R, t, milieu, f, e, y, retirer=()):
    """La fin d'une leçon : la zone qui la réussit (colonnes f, hauteur y), les éclats derrière (colonnes e). Rend le trésor."""
    L, F = K.L, R.F
    f0, f1 = t(*f)
    fin = L.trigger(f0, F - y, f1, F)
    a, b = t(*e)
    L.shards_line(a, F - 1.5, b, F - 1.5, 6)
    L.light(milieu(*e), F - 3, "#ffd98a", 90, 0.1)
    K.reussie(R, fin, "enter", retirer=retirer)
    K.tiers(R)
    return milieu(*e), F


@lecon("shield", 1)
def _lecon_shield_1(K, R):
    """Le Bouclier, la leçon : trois rideaux de plasma de plus en plus épais — 2, 3 puis 5 tuiles. Un rideau est un mur pour
    qui n'a pas le Bouclier levé, et il brûle qui le touche ; le Bouclier dure 2,2 s (une vingtaine de tuiles à la course) et
    revient en 5 s : levé devant le premier, il tient pour les trois si l'on ne s'arrête pas ; tombé entre deux, on l'attend.
    Preuve : tests/test_outremonde_lecons.cpp (le solveur ne joue pas le Bouclier)."""
    L, F = K.L, R.F
    w, hh = 33, 8
    s, bouche, t, mur, milieu, P = _lecon_galerie(K, R, w, hh)
    rideaux = []
    for a, b in ((5, 7), (12, 15), (20, 25)):
        c0, c1 = t(a, b)
        mur(c0, F - hh, c1, F - 4)
        rideaux.append(L.gate(c0, F - 4, c1 - c0, 4, "shield"))
        L.light(milieu(a, b), F - 5, "#8ffff0", 60, 0.1)
    L.sign(bouche + 2 * s, F, "Trois rideaux de plasma, de plus en plus épais. Lève le Bouclier juste devant le premier et ne t'arrête "
                              "pas : il tient pour les trois. S'il tombe entre deux rideaux, attends qu'il revienne.")
    tresor = _lecon_fin(K, R, t, milieu, (26, 28), (28.5, w - 2), 4, retirer=rideaux)
    ouverts = [(i, {"type": "decor"}) for i in rideaux]
    K.preuve(R, "le trésor, les rideaux levés", (bouche + 2 * s, F), tresor, remplace=ouverts)
    for p in P:
        K.preuve(R, "la bouche depuis " + p, p, (bouche + 2 * s, F))


@lecon("wave", 1)
def _lecon_wave_1(K, R):
    """L'Onde, la leçon : une barrière d'énergie au sol, une autre en fenêtre (on tire en sautant), puis un récepteur qui
    ouvre la porte du fond. L'Onde dissout les barrières et allume les récepteurs ; rien d'autre ici ne les ouvre.
    Preuve : tests/test_outremonde_lecons.cpp (le solveur ne joue pas l'Onde)."""
    L, F = K.L, R.F
    w, hh = 33, 8
    s, bouche, t, mur, milieu, P = _lecon_galerie(K, R, w, hh)
    c0, c1 = t(5, 7)
    mur(c0, F - hh, c1, F - 4)
    barrieres = [L.gate(c0, F - 4, 2, 4, "wave")]
    c0, c1 = t(13, 15)
    mur(c0, F - hh, c1, F - 6)
    mur(c0, F - 3, c1, F)
    barrieres.append(L.gate(c0, F - 6, 2, 3, "wave"))
    c0, c1 = t(23, 24)
    mur(c0, F - hh, c1, F - 4)
    porte = L.door(c0, F - 4, 4)
    L.receptor(milieu(20, 21), F, porte)
    for a in (6, 14, 20.5):
        L.light(milieu(a, a), F - 5, "#39f0d8", 60, 0.1)
    L.sign(bouche + 2 * s, F, "L'Onde dissout les barrières d'énergie et allume les récepteurs. La deuxième barrière est en hauteur : "
                              "tire en sautant.")
    tresor = _lecon_fin(K, R, t, milieu, (25, 27), (27.5, w - 2), 4, retirer=barrieres)
    ouverts = [(i, {"type": "decor"}) for i in barrieres] + [(porte, {"props": {"open": True}})]
    K.preuve(R, "le trésor, tout ouvert", (bouche + 2 * s, F), tresor, remplace=ouverts)
    for p in P:
        K.preuve(R, "la bouche depuis " + p, p, (bouche + 2 * s, F))


@lecon("charge_shot", 1)
def _lecon_charge_shot_1(K, R):
    """Le Tir chargé, la leçon : ce que l'Onde ne fait pas. Le récepteur est au fond d'un conduit fermé, vu par une meurtrière
    d'une tuile où Nova n'entre pas ; du plus près qu'elle puisse tirer (contre la meurtrière, en l'air) il reste 21,8 tuiles,
    et l'Onde en porte 20,4 au mieux (300 px, data/powers/wave.json) ; du socle, 26,2 au pire, et le Tir chargé en porte 28
    (420 px). Le socle met le tir à la hauteur de la meurtrière ; la porte est dessous, le trésor sous le conduit.
    Preuve : tests/test_outremonde_lecons.cpp (le solveur ne joue pas le Tir chargé)."""
    L, F = K.L, R.F
    w, hh = 32, 8
    s, bouche, t, mur, milieu, P = _lecon_galerie(K, R, w, hh)
    c0, c1 = t(3, 5)
    mur(c0, F - 4, c1, F)  # le socle
    c0, c1 = t(8, 10)
    mur(c0, F - hh, c1, F - 5)  # la meurtrière : la rangée F - 5, celle du tir de Nova debout sur le socle
    c0, c1 = t(8, w - 1)
    mur(c0, F - 4, c1, F - 3)  # le plancher du conduit, plafond de la chambre du trésor
    porte = L.door(t(8, 9)[0], F - 3, 3)
    L.receptor(milieu(29, 30), F - 4, porte)
    L.light(milieu(29, 30), F - 6, "#39f0d8", 60, 0.1)
    L.light(milieu(3, 5), F - 6, "#39f0d8", 60, 0.1)
    L.sign(bouche + 2 * s, F, "Le récepteur est au fond du conduit : trop loin pour l'Onde. Monte sur le socle, maintiens Attaque "
                              "jusqu'à l'éclat, puis relâche.")
    tresor = _lecon_fin(K, R, t, milieu, (11, 13), (14, 20), 3)
    socle = (milieu(3, 5), F - 4)
    K.preuve(R, "monter sur le socle", (bouche + 2 * s, F), socle)
    K.preuve(R, "le trésor, la porte ouverte", socle, tresor, remplace=[(porte, {"props": {"open": True}})])
    for p in P:
        K.preuve(R, "la bouche depuis " + p, p, (bouche + 2 * s, F))


@type_de_salle(depuis=(1, 1, 1), tension=2)
def epreuve_du_pouvoir(K, R, v):
    """Le Dash, que Nova a forcément derrière un mur de cristal. 1 : la leçon, trois pans de cristal — au sol, en l'air,
    au plafond. 2 : sans toucher terre, des îlots au-dessus de l'acide, trop loin pour deux sauts. 3 : le détournement, le Dash
    visé vers le haut sert d'ascenseur. (4 et 5 ne sont pas écrites : voir le rapport.)"""
    if epreuve_du_pouvoir_lecon(K, R, v):  # un autre pouvoir que le Dash (K.lecon) : son tracé
        return
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    if K.zone(R.id) is None:
        raise K.Impossible("le Dash n'est pas sûr ici : la salle n'est pas derrière un mur de cristal")
    L, F = K.L, R.F
    P = list(K.passages(R))
    if v == 1:
        w, hh = 41, 8
        s, bouche, t, mur = epreuve_du_pouvoir_galerie(K, R, w, hh)
        K.fiche(R, recompense="eclats")
        milieu = lambda a, b: sum(t(a, b)) / 2
        # Au sol : un pan dans un mur, on fonce dedans.
        c0, c1 = t(5, 7)
        mur(c0, F - hh, c1, F - 4)
        pans = [L.gate(c0, F - 4, 2, 4, "dash")]
        # En l'air : une fenêtre de cristal à hauteur de saut.
        c0, c1 = t(14, 16)
        mur(c0, F - hh, c1, F - 6)
        mur(c0, F - 3, c1, F)
        pans.append(L.gate(c0, F - 6, 2, 3, "dash"))
        # Au plafond : le trésor est à l'étage, sous une dalle ; le pan est dans la dalle.
        c0, c1 = t(23, 25)
        mur(c0, F - hh, c1, F - 3)
        d0, d1 = t(25, w - 1)
        p0, p1 = t(27, 30)
        mur(d0, F - 4, p0, F - 3)
        mur(p1, F - 4, d1, F - 3)
        pans.append(L.gate(p0, F - 4, 3, 1, "dash"))
        f0, f1 = t(30.5, 32.5)
        fin = L.trigger(f0, F - hh, f1, F - 4)
        n = len(L.data["objects"])
        a, b = t(33.5, w - 2)
        L.shards_line(a, F - 5.5, b, F - 5.5, 6)
        tresor = [o["id"] for o in L.data["objects"][n:]]
        L.light(milieu(30, w - 1), F - 6, "#ffd98a", 90, 0.1)
        for a in (6, 15, 28.5):
            L.light(milieu(a, a), F - 5, "#39f0d8", 60, 0.1)
        L.sign(bouche + 2 * s, F, "Trois pans de cristal : un au sol, un en l'air, un au plafond. Le Dash part où tu vises, même vers le haut.")
        K.reussie(R, fin, "enter", retirer=pans)
        K.tiers(R)
        etage = (milieu(33, w - 2), F - 4)
        K.preuve(R, "le pan du sol", (bouche + 2 * s, F), (milieu(9, 12), F), pouvoirs=["dash"])
        K.preuve(R, "la fenêtre", (milieu(9, 12), F), (milieu(18, 21), F), pouvoirs=["dash"])
        K.preuve(R, "le pan du plafond", (milieu(18, 21), F), etage, pouvoirs=["dash"])
        K.preuve(R, "ressortir", etage, (bouche + 2 * s, F), pouvoirs=["dash"])
        for p in P:
            K.preuve(R, "la bouche depuis " + p, p, (bouche + 2 * s, F), pouvoirs=["dash"])
    elif v == 2:
        # Mesuré au solveur : sans Dash, Nova passe 13 tuiles (saut, double saut, élan) et pas 15 ; avec lui, plus de 20.
        trou, ile, hh, n = 17, 3, 10, 2  # (trois trous ne tiennent pas dans une case)
        w = 4 + n * trou + (n - 1) * ile + 6
        s, bouche, t, mur = epreuve_du_pouvoir_galerie(K, R, w, hh)
        K.fiche(R, recompense="objet", mortelle=True)
        milieu = lambda a, b: sum(t(a, b)) / 2
        c0, c1 = t(2, 4)
        L.solid(c0, F - 2, c1, F, K.ROCK)  # le tremplin : on y monte en entrant
        appuis, a = [(2, 4)], 4
        for i in range(n):
            b = a + trou
            L.liquid(*t(a, b), F - 1, F, "acid")
            e = (b, b + ile) if i < n - 1 else (b, w - 1)
            mur(*(t(*e)[0], F - 2, t(*e)[1], F))
            appuis.append(e)
            a = e[1]
        g0, g1 = t(w - 4, w - 2)
        tresor = [L.obj("om_objet", [(g0 + g1) / 2 * K.T - 8, (F - 2) * K.T - 28, 16, 16], props={"objet": "etoile", "n": 1})]
        L.light((g0 + g1) / 2, F - 5, "#ffd98a", 90, 0.1)
        L.sign(bouche + 2 * s, F, "L'acide ne pardonne pas, et les îlots sont trop loin pour deux sauts. Saute, saute encore, puis Dash : "
                                  "il te revient dès que tu te poses.")
        K.tiers(R)
        lieux = [(milieu(*e), F - 2) for e in appuis]
        for i in range(n):
            K.preuve(R, "le trou %d" % (i + 1), lieux[i], lieux[i + 1], pouvoirs=["dash"])
            K.preuve(R, "le trou %d, au retour" % (i + 1), lieux[i + 1], lieux[i], pouvoirs=["dash"])
        for p in P:
            K.preuve(R, "le tremplin depuis " + p, p, lieux[0], pouvoirs=["dash"])
    else:
        w, hh, haut = 15, 15, 10  # deux sauts montent de 6,4 tuiles, trois de 9,1 : le rebord est plus haut
        s, bouche, t, mur = epreuve_du_pouvoir_galerie(K, R, w, hh)
        K.fiche(R, recompense="objet")
        milieu = lambda a, b: sum(t(a, b)) / 2
        c0, c1 = t(6, w - 1)
        mur(c0, F - haut, c1, F)  # le rebord, plus haut que deux sauts
        g0, g1 = t(w - 5, w - 3)
        tresor = [L.obj("om_objet", [x * K.T - 8, (F - haut) * K.T - 28, 16, 16], props={"objet": "orbe", "n": 1}) for x in (g0, g1)]
        L.light((g0 + g1) / 2, F - haut - 3, "#ffd98a", 90, 0.1)
        L.light(milieu(1, 6), F - haut, "#39f0d8", 70, 0.1)
        L.sign(bouche + 2 * s, F, "Deux sauts n'y suffisent pas, et ces murs ne se grimpent pas. Le Dash ne va pas que devant toi.")
        K.tiers(R)
        rebord = (milieu(7, 10), F - haut)
        K.preuve(R, "monter au rebord", (milieu(1, 6), F), rebord, pouvoirs=["dash"])
        K.preuve(R, "redescendre", rebord, (bouche + 2 * s, F), pouvoirs=["dash"])
        for p in P:
            K.preuve(R, "le pied du rebord depuis " + p, p, (milieu(1, 6), F), pouvoirs=["dash"])


def passage_retour_mur(K, R, dehors=6, dedans=6):
    """Un mur sans prise coupe la salle du sol jusqu'à 8 tuiles du plafond : on ne le passe que par son sommet. Le dehors est
    le côté du passage qui mène vers le Seuil ; il a ses branches contre le mur. Rend (colonne du mur, sens du dedans,
    sommet, passages du dehors, passages du dedans) ; le mur a 2 tuiles, `dehors` et `dedans` tuiles restent réservées de part
    et d'autre, sur toute la hauteur."""
    L, F = K.L, R.F
    pere = K.rooms[K.parent[R.id]]
    P = K.passages(R)
    vers = [n for n, (x, y) in P.items() if (n[0] == "O" and pere.x1 == R.x0) or (n[0] == "E" and pere.x0 == R.x1)
            or (n[0] == "H" and pere.y1 == R.y0 and pere.x0 <= x < pere.x1) or (n[0] == "B" and pere.y0 == R.y1 and pere.x0 <= x < pere.x1)]
    if not vers:
        raise K.Impossible("aucun passage vers le Seuil")
    sommet = R.Y0 + 8
    places = []
    for xm in range(R.X0 + 14, R.x1 - 15):
        cote = lambda n: -1 if P[n][0] < xm else 1
        so = cote(vers[0])
        ici, la = [n for n in P if cote(n) == so], [n for n in P if cote(n) != so]
        g, d = (dehors, dedans) if so < 0 else (dedans, dehors)
        if la and R.free(xm - g, R.Y0, xm + 2 + d, F):
            places.append((xm, -so, ici, la, g, d))
    if not places:
        raise K.Impossible("pas de place pour le mur, ou rien derrière lui")
    xm, si, ici, la, g, d = random.choice(places)
    K.objet(L.solid(xm, sommet, xm + 2, F, K.ROCK))["props"]["grip"] = False
    R.take(xm - g, R.Y0, xm + 2 + d, F)
    return xm, si, sommet, ici, la


def passage_retour_branches(K, R, xm, sens, sommet):
    """Des branches en quinconce contre le mur, du sol à son sommet, du côté `sens`. Rend leurs ids."""
    L, F, ids = K.L, R.F, []
    for k in range(1, (F - sommet - 1) // 4 + 1):
        a = 0 if k % 2 else 2
        x0, x1 = (xm + 2 + a, xm + 6 + a) if sens > 0 else (xm - 4 - a, xm - a)
        ids.append(L.oneway(x0, x1, F - 4 * k, K.BRANCH))
    return ids


@type_de_salle(depuis=(1, 1), tension=1)
def passage_retour(K, R, v):
    """Un grand mur coupe la salle ; à l'aller, on grimpe par-dessus. 1 : le toboggan — au retour, un tremplin renvoie Nova
    par-dessus le mur d'un seul bond. 2 : la grille — un levier, derrière le mur, ouvre pour de bon le passage du bas.
    (3, 4 et 5 ne sont pas écrites : voir le rapport.)"""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F = K.L, R.F
    xm, si, sommet, ici, la = passage_retour_mur(K, R)
    K.fiche(R, recompense="raccourci")
    P = K.passages(R)
    cote = lambda sens, t: xm + 1 + sens * (1 + t)  # à t tuiles du mur, de ce côté
    dehors, dedans = (cote(-si, 4), F), (cote(si, 4), F)
    passage_retour_branches(K, R, xm, -si, sommet)
    if v == 1:
        # Le tremplin : assez fort pour passer le sommet de 3 tuiles (g = 803 px/s², le saut du jeu).
        xr = cote(si, 2)
        ressort = L.bounce(xr, F, power=round((2 * 803 * (F - sommet + 3) * K.T) ** 0.5))
        K.calme(R, xr - 3, F - 5, xr + 3, F)
        L.light(xr, F - 3, "#e08aff", 70, 0.1)
        L.sign(cote(si, 5), F, "Ce tremplin te renvoie par-dessus le mur d'un seul bond. Dans l'autre sens, il faut grimper.")
        K.reussie(R, ressort, "activate")
        K.tiers(R)
        for p in ici:
            K.preuve(R, "l'aller, par-dessus le mur, depuis " + p, p, dedans)
        for p in la:
            K.preuve(R, "le retour par le tremplin depuis " + p, p, dehors, etapes=[ressort], mode="HUNDRED_PERCENT")
    else:
        branches = passage_retour_branches(K, R, xm, si, sommet)
        porte = L.door(xm if si > 0 else xm + 1, F - 4, 4)
        mur = next(o for o in L.data["objects"][::-1] if o["type"] == "solid")
        mur["rect"][3] -= 4 * K.T  # le mur s'arrête au linteau ; sous lui, la grille et une tuile de seuil
        xl = cote(si, 2.5)
        levier = L.lever(xl, F, porte)
        K.calme(R, xm - 4, F - 6, xm + 6, F)
        L.light(xl, F - 3, "#7cf0a8", 60, 0.1)
        L.sign(cote(-si, 3), F, "Cette grille ne s'ouvre que de l'autre côté. Grimpe par-dessus le mur : ensuite, le passage restera ouvert.")
        K.reussie(R, levier, "activate", retirer=[porte], changer={levier: {"used": True, "oneShot": True}})
        K.tiers(R)
        for p in P:
            K.preuve(R, "le levier depuis " + p, p, levier)
        K.preuve(R, "ressortir par la grille", dedans, dehors, etapes=[levier], mode="HUNDRED_PERCENT",
                 remplace=[(b, {"type": "decor"}) for b in branches])


# ============================================================================== Parcours des Racines (2)
def _parcours_fiche(K, R, recompenses, mecanique="", **quoi):
    """La fiche, avec la première récompense que les règles permettent ici ; rend celle qui est prise."""
    refus = None
    for gain in recompenses:
        try:
            K.fiche(R, mecanique, recompense=gain, **quoi)
            return gain
        except K.Impossible as e:
            refus = refus or e
    raise refus


def _parcours_rang(a, b, large, vide):
    """Des appuis de `large` tuiles répartis de a à b, séparés (et séparés des bords) par un vide proche de `vide` : leurs débuts."""
    n = max(1, round((b - a - vide) / (large + vide)))
    g = (b - a - n * large) / (n + 1)
    return [round(a + g * (k + 1) + large * k) for k in range(n)]


def _parcours_bande(K, R, long, y0=None):
    """Une bande de `long` colonnes contre un mur, libre du sol jusqu'à la ligne y0 (le plafond par défaut). Rend
    `col(a, b)` : les colonnes de a à b tuiles du mur, et le sens (1 : le mur est à gauche)."""
    for cote in random.sample("we", 2):
        s = 1 if cote == "w" else -1
        a, b = (R.X0, R.X0 + long) if s > 0 else (R.x1 - long, R.x1)
        if R.free(a, R.Y0 if y0 is None else y0, b, R.F):
            R.take(a, R.Y0 if y0 is None else y0, b, R.F)
            return (lambda u0, u1: (R.X0 + u0, R.X0 + u1) if s > 0 else (R.x1 - u1, R.x1 - u0)), s
    raise K.Impossible("pas de bande libre contre un mur")


def _parcours_tresor(K, R, gain, x0, x1, y):
    """Le trésor d'une niche de x0 à x1, posé sur la ligne y : des éclats, ou une fiole et quelques éclats (aucune zone ne doit
    toucher la fiole : le générateur le refuse). Rend ses identifiants."""
    L, n = K.L, len(K.L.data["objects"])
    if gain == "objet":
        L.obj("om_objet", [(x0 + x1) / 2 * K.T - 8, y * K.T - 28, 16, 16], props={"objet": "fiole", "n": 1})  # posé : à 12 px d'un sol plein
        k = 2 if x1 - x0 >= 9 else 1  # une niche étroite : un éclat de chaque côté de la fiole
        L.shards_line(x0 + 1.5, y - 1.5, (x0 + x1) / 2 - 2, y - 1.5, k) if k > 1 else L.shard(x0 + 1.5, y - 1.5)
        L.shards_line((x0 + x1) / 2 + 2, y - 1.5, x1 - 1.5, y - 1.5, k) if k > 1 else L.shard(x1 - 1.5, y - 1.5)
    else:
        L.shards_line(x0 + 1.5, y - 1.5, x1 - 1.5, y - 1.5, max(2, min(7, int(x1 - x0 - 2))))
    L.light((x0 + x1) / 2, y - 4, "#ffd98a", 90, 0.1)
    return [o["id"] for o in L.data["objects"][n:] if o["type"] != "light"]


def _parcours_voute(K, R, x0, x1, bas):
    """Des masses de racines pendues au plafond entre x0 et x1, jusqu'à la ligne `bas` au plus : sans prise, pour le regard seulement."""
    L, x = K.L, x0 + random.randint(1, 3)
    while x + 5 <= x1:
        w = min(random.randint(5, 9), x1 - x)
        y = bas - random.randint(0, 5)
        K.objet(L.solid(x, R.Y0, x + w, y, K.ROCK))["props"]["grip"] = False
        for vx in range(x, x + w, 2):
            L.decor(random.choice(["hanging_vine_short", "roots", "hanging_vine_long"]), vx + 1, y, "bg_decor", sway=1.5)
        x += w + random.randint(3, 6)


def _parcours_travee(K, R, y0, y1, mini, maxi):
    """La plus longue suite de colonnes libres entre les lignes y0 et y1, `mini` au moins, ramenée à `maxi` : (a, b)."""
    libres, a = [], None
    for x in range(R.X0, R.x1 + 1):
        if x < R.x1 and R.free(x, y0, x + 1, y1):
            a = x if a is None else a
        elif a is not None:
            libres.append((x - a, a, x))
            a = None
    long, a, b = max(libres, default=(0, 0, 0))
    if long < mini:
        raise K.Impossible("pas de travée libre assez longue")
    trop = long - maxi
    if trop > 0:  # on raccourcit du côté qui ne touche pas un mur de la salle, et de 8 tuiles au moins : pas de recoin étroit
        trop = max(trop, 8)
        if long - trop < mini:
            return a, b
        if (a == R.X0) != (b == R.x1):
            a, b = (a, b - trop) if a == R.X0 else (a + trop, b)
        else:
            k = random.choice((0, trop))
            a, b = a + k, b - (trop - k)
    return a, b


@type_de_salle(depuis=(1, 1, 0, 1), tension=2)
def sol_interdit(K, R, v):
    """Aller jusqu'à la grille du trésor sans poser le pied par terre : toucher le sol la referme, sans rien coûter.
    4, la plus simple, écrite en premier (règle 9) : L'aller à pied : le levier est au fond, on y va par le sol en lisant les
      deux lignes de branches ; une seule revient jusqu'à la grille. 1 Le grand saut mural : des piliers nus, on passe de
      paroi en paroi. 2 Un appui, une fois : des appuis qui cèdent à l'aller, d'autres, plus haut, pour revenir.
    (3, Les dos gelés, et 5, Les caisses jetées, ne sont pas écrites.)"""
    v = {4: 1, 1: 2, 2: 3}[v]  # dans le code ci-dessous : 1 l'aller à pied, 2 le saut mural, 3 les appuis qui cèdent
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, T, h = K.L, R.F, K.T, 8
    for Z in (32, 28) if v == 1 else (32, 28, 24):  # la longueur du sol interdit : la plus grande qui tient
        try:
            col, s = _parcours_bande(K, R, Z + (25 if v == 1 else 20))
            break
        except K.Impossible:
            if Z == (28 if v == 1 else 24):
                raise
    gain = _parcours_fiche(K, R, ("eclats", "objet"), mecanique="" if v == 2 else "sous_plateformes")
    lo = lambda u0, u1: col(u0, u1)[0]  # le bord gauche d'un morceau donné par ses distances au mur
    mur = lambda u0, u1, y0, y1: L.solid(col(u0, u1)[0], y0, col(u0, u1)[1], y1, K.ROCK)
    mid = lambda u0, u1: sum(col(u0, u1)) / 2

    def sol(u0, u1):  # la zone qui referme : une demi-tuile au ras du sol
        a, b = col(u0, u1)
        z = L.obj("trigger", [a * T, F * T - 8, (b - a) * T, 8], props={"once": False})
        for x in range(a + 2, b - 1, 5):
            L.light(x + 0.5, F - 0.4, "#ff5a4a", 34, 0.25)
        K.calme(R, a, F - 2, b, F)
        return z

    if v == 1:
        # Du mur : le socle du levier, le sol interdit, le perchoir, la grille, la cage, puis ses marches et le panneau.
        ug = Z + 7  # la grille
        mur(0, 4, F - 2, F)
        porte = L.door(lo(ug, ug + 1), F - h, h)
        levier = L.lever(mid(1, 3), F - 2, "", one_shot=False)
        L.event(levier, "activate", [{"type": "open", "target": porte}], once=False)
        zone = sol(4, ug)
        mur(ug, ug + 10, F - h - 1, F - h)  # le toit de la cage
        mur(ug + 9, ug + 10, F - h, F)      # son dos
        L.oneway(*col(ug + 10, ug + 13), F - 4, K.BRANCH)                                  # pour passer par-dessus
        L.oneway(*col(ug - 3, ug), F - 3, K.BRANCH)                                        # le perchoir devant la grille
        L.sign(mid(ug + 14, ug + 16), F, "Le levier du fond ouvre cette grille. Une fois qu'il est tiré, ne touche plus le sol : "
                                         "elle se refermerait. Deux lignes de branches reviennent ici ; celle du bas s'arrête en route.")
        for y in (F - 6, F - 10):  # du socle à la ligne haute, le long du mur
            L.oneway(*col(0, 3), y, K.BRANCH)
        # Les deux lignes, trop loin l'une de l'autre pour passer de la basse à la haute : la fausse s'arrête à 19 tuiles
        # au moins du perchoir.
        # (Une fausse ligne haute ne tromperait personne : de son bout on se laisse tomber sur l'autre, ou sur le perchoir.)
        fausse = "basse"
        for nom, ys in (("basse", (F - 4, F - 5)), ("haute", (F - 12, F - 13))):
            for u in [6] + _parcours_rang(10, ug - 3, 4, 5.5):
                if nom == fausse and u > 6 and u + 4 > ug - 22:  # à 19 tuiles au moins du perchoir : un double saut n'y suffit pas
                    break
                y = random.choice(ys)
                L.oneway(*col(u, u + 4), y, K.BRANCH)
                if u == 6:
                    K.shards_over(*col(u, u + 4), y - 1.5, 2)
                    if nom == "haute":
                        perchee = (mid(u, u + 4), y)  # la première branche du haut
        dedans, entree = col(ug + 3, ug + 9), col(ug + 1, ug + 3)
        depart = (mid(1, 3), F - 2)
    else:
        # Du mur : la niche, sa grille, le perchoir, le sol interdit, le socle du départ.
        ug, up = 10, Z + 14  # la grille, le socle
        mur(0, ug + 1, F - h - 1, F - h)
        porte = L.door(lo(ug, ug + 1), F - h, h)
        L.oneway(*col(ug + 1, ug + 4), F - 3, K.BRANCH)
        zone = sol(ug + 1, up)
        mur(up, up + 4, F - 2, F)
        socle = L.trigger(col(up, up + 4)[0], F - 5, col(up, up + 4)[1], F - 2, once=False)
        L.event(socle, "enter", [{"type": "open", "target": porte}], once=False)
        L.sign(mid(up + 4, up + 6), F, "Monte sur ce socle : la grille du trésor s'ouvre, là-bas. Elle se referme dès que tu touches le sol : "
                                       "va jusqu'à elle par les airs. Rien ne te blesse, et le socle la rouvre.")
        L.light(mid(up, up + 4), F - 4, "#7cf0a8", 60, 0.1)
        dedans, entree = col(0, ug - 2), col(ug - 2, ug)
        depart = (mid(up, up + 4), F - 2)
        if v == 2:
            # Des piliers nus, tour à tour bas et hauts : du bas on ne gagne le haut que par la paroi.
            haut = random.random() < 0.5
            for u in _parcours_rang(ug + 4, up, 2, 6):
                k = random.randint(11, 13) if haut else random.randint(5, 6)
                mur(u, u + 2, F - k, F)
                L.shard(mid(u, u + 2), F - k - 1.5)
                haut = not haut
        else:
            # À l'aller, des appuis qui cèdent ; au retour, ceux du haut, depuis le toit de la niche.
            for u in _parcours_rang(ug + 4, up, 3, 4):
                L.crumble(lo(u, u + 3), F - random.randint(3, 6), 3, delay=0.45, respawn=5.0)
            for u in _parcours_rang(ug + 1, up + 2, 3, 4):
                y = F - random.randint(11, 13)
                L.crumble(lo(u, u + 3), y, 3, delay=0.45, respawn=5.0)
                K.shards_over(*col(u, u + 3), y - 1.5, 2)
            retour = (mid(u, u + 3), y)
    L.event(zone, "enter", [{"type": "close", "target": porte}], once=False)
    tresor = _parcours_tresor(K, R, gain, *dedans, F)
    fin = L.trigger(entree[0], F - 4, entree[1], F)  # passé la grille : c'est gagné
    K.calme(R, min(dedans[0], lo(ug, ug + 1)), F - h, max(dedans[1], lo(ug, ug + 1) + 1), F)
    K.calme(R, depart[0] - 3, F - 6, depart[0] + 3, F)
    K.calme(R, *((col(ug + 13, ug + 17)[0], F - 4, col(ug + 13, ug + 17)[1], F) if v == 1 else (col(up + 3, up + 7)[0], F - 4, col(up + 3, up + 7)[1], F)))  # le panneau
    _parcours_voute(K, R, *col(0, Z + (25 if v == 1 else 20)), F - 18)
    K.tiers(R, top_limit=F - 12)
    K.reussie(R, fin, "enter", retirer=[porte], changer={levier: {"used": True, "oneShot": True}} if v == 1 else None)
    acide = [(zone, {"type": "liquid", "props": {"kind": "acid"}})]
    ouverte = acide + [(porte, {"props": {"open": True}})]
    if v == 1 and fausse == "basse":  # par le haut, la course est longue : le solveur la trouve en deux fois
        K.preuve(R, "du levier à la ligne haute, par le mur", depart, perchee, mode="NO_DAMAGE", remplace=ouverte)
        K.preuve(R, "de la ligne haute au trésor sans toucher le sol", perchee, fin, mode="NO_DAMAGE", remplace=ouverte)
    else:
        K.preuve(R, "du départ au trésor sans toucher le sol", depart, fin, mode="NO_DAMAGE", remplace=ouverte)
    if v == 3:
        K.preuve(R, "le retour par le haut", (mid(ug - 4, ug), F - h - 1), retour, mode="NO_DAMAGE", remplace=acide)
    for p in K.passages(R):
        K.preuve(R, "le départ depuis " + p, p, depart if v > 1 else levier)
    K.sans(R, [levier if v == 1 else socle], tresor + [fin])


# Le danger aux trousses tel qu'il était jusqu'à la 2.218 : on ne le pose plus, mais il est encore construit à blanc
# (_ombre) pour la place qu'il réservait : les passages des sorties d'après se sont percés à côté de lui, et le monde ne
# doit pas bouger.
_LA_MONTEE_TEXTE_2208 = ("Au fond de ce puits, une dalle : dès que tu pèses dessus, la porte se ferme et la sève acide monte. "
                    "Grimpe de branche en branche jusqu'au butin, tout en haut, avant qu'elle te rattrape.")


def _la_montee_2208(K, R):
    """3 La montée (2.208) : un puits contre un mur sans porte, fermé au pied par une porte ouverte. La dalle de son fond
    ferme cette porte et lance une marée (`tide`) de sève acide (un `liquid` qui tue d'une touche) ; on grimpe de branche en
    branche jusqu'à la corniche du butin. Là, la sève redescend et une porte s'ouvre en haut, sur le dehors. Mourir (sortir
    du puits) fait redescendre la sève et rouvre le pied : la salle attend qu'on revienne. Rien que des objets du moteur."""
    L, F = K.L, R.F
    W = 12                                                   # le dedans du puits, depuis le mur ; sa paroi est à W
    haut = min(F - R.Y0, 36)                                 # dans une salle haute, le puits s'arrête sous un toit
    cols, x, s = _mur_qui_ment_bloc(K, R, W + 4, haut)
    y0 = F - haut

    def roche(a, b, ya, yb):  # de a à b tuiles du mur, des lignes ya à yb (L.solid veut x0, y0, x1, y1)
        return L.solid(cols(a, b)[0], ya, cols(a, b)[1], yb, K.ROCK)
    if y0 > R.Y0:
        roche(0, W + 1, y0, y0 + 1)
        y0 += 1
    corniche = y0 + 6                                        # le sol du butin, contre la paroi

    def paroi(ya, yb):  # sans prise : on monte par les branches
        K.objet(roche(W, W + 1, ya, yb))["props"]["grip"] = False
    paroi(y0, corniche - 5)
    paroi(corniche, F - 5)
    porte_haut = L.door(cols(W, W + 1)[0], corniche - 5, 5)     # fermée : on n'entre pas par le haut
    pied = L.door(cols(W, W + 1)[0], F - 5, 5, open_=True)
    roche(7, W, corniche, corniche + 1)
    roche(W + 1, W + 3, corniche, corniche + 1)  # dehors, le seuil de la porte du haut
    # Une branche toutes les 4 tuiles, contre le mur puis contre la paroi ; la plus haute contre le mur, sous la corniche.
    ys = list(range(F - 4, corniche + 3, -4))
    for i, y in enumerate(ys):
        L.oneway(*(cols(0, 5) if (len(ys) - 1 - i) % 2 == 0 else cols(7, W)), y, K.BRANCH)
    # La sève dort dans l'épaisseur du sol, sur la couche du fond : la roche la cache. Elle monte jusque sous la corniche.
    seve = L.obj("liquid", [cols(0, W)[0] * T, (F + 1) * T, W * T, T], "bg_decor", {"kind": "acid"})
    vitesse = round((2.5 + 1.5 * K.eloignement(R.id)) * T)  # 2,5 à 4 tuiles par seconde, plus vite loin du Seuil
    maree = L.obj("tide", [cols(0, W)[0] * T, F * T, W * T, T], "gameplay", {"liquid": seve, "rise": (F - corniche) * T, "speed": vitesse})
    gain = _parcours_fiche(K, R, ("eclats", "objet"), mortelle=True)
    dalle = L.pressure_plate(cols(1, W - 2)[0], F, [], w_tiles=W - 3, world="ruines")  # tout le fond : on ne passe pas à côté
    L.event(dalle, "pressed", [{"type": "close", "target": pied}], once=False)
    L.event(dalle, "pressed", [{"type": "open", "target": maree}], once=False, delay=1.0)
    dedans = L.trigger(cols(0, W)[0], y0, cols(0, W)[1], F, once=False)  # en sortir, ou y mourir, remet tout
    L.event(dedans, "exit", [{"type": "close", "target": maree}, {"type": "open", "target": pied}], once=False)
    tresor = _portes_en_bascule_tresor(K, x(9.5), corniche, gain, "gfiole", n=8 if gain == "eclats" else 1)
    fin = L.trigger(cols(8, 11)[0], corniche - 4, cols(8, 11)[1], corniche)
    L.event(fin, "enter", [{"type": "close", "target": maree}, {"type": "open", "target": porte_haut}])
    K.reussie(R, fin, "enter", retirer=[dalle], changer={porte_haut: {"open": True}})
    for y in (F - 3, (F + corniche) // 2, corniche - 3):
        L.light(x(6), y, "#b7ff8a", 70, 0.1)
    L.sign(x(W + 2.5), F, _LA_MONTEE_TEXTE_2208)
    for p in K.passages(R):
        K.preuve(R, "jusqu'à la dalle depuis " + p, p, (x(W / 2), F))
    K.preuve(R, "la montée, de la dalle au butin", (x(W / 2), F), tresor[0])
    K.preuve(R, "du butin au dehors, par la porte du haut", (x(9.5), corniche), (x(W + 2), F))
    K.tiers(R, top_limit=F - 12)


def _trousses_2191(K, R, v):
    """Une galerie haute, au-dessus du passage : un mur de ronces s'y met en marche derrière Nova.
    1 La fourche : on court devant lui, par le sol sûr ou par les appuis riches du dessus.
    2 Le butin qui pèse : il ne part que lorsqu'on prend le butin au fond ; on ressort par où l'on est venue.
    3 La montée (2.208) : un puits où monte la sève acide (_la_montee).
    4 Se laisser doubler : il va plus vite que Nova ; on se couche dans une fosse, il passe, on repart derrière lui.
    (5, La bande de créatures, n'est pas écrite.)"""
    if v == 3:
        return _la_montee_2208(K, R)
    v = {1: 1, 2: 2, 4: 3}[v]  # dans le code ci-dessous, 3 : se laisser doubler
    L, F, T = K.L, R.F, K.T
    G = F - 18  # le sol de la galerie
    a, b = _parcours_travee(K, R, R.Y0, G + 2, 88 if v == 3 else 72, 100)
    n, s = b - a, random.choice((1, -1))  # sa longueur ; 1 : le mur part de la gauche
    gain = _parcours_fiche(K, R, ("objet", "eclats") if v == 2 else ("eclats", "objet"))
    col = lambda u0, u1: (a + u0, a + u1) if s > 0 else (b - u1, b - u0)  # les colonnes de u0 à u1 tuiles du départ du mur
    lo = lambda u0, u1: col(u0, u1)[0]
    mid = lambda u0, u1: sum(col(u0, u1)) / 2
    mur = lambda u0, u1, y0, y1: L.solid(lo(u0, u1), y0, col(u0, u1)[1], y1, K.ROCK)
    R.take(a, R.Y0, b, G + 4)
    acces = (n - 9, n - 4) if v == 2 else (4, 9)  # le trou par où l'on monte ; à l'autre bout, celui par où l'on sort
    trous = sorted({acces, (n - 9, n - 4)})
    fosses = [31, 57] if v == 3 else []
    bords = [0] + [u for t in trous + [(f, f + 3) for f in fosses] for u in t] + [n]
    for u0, u1 in sorted(zip(sorted(bords)[::2], sorted(bords)[1::2])):
        mur(u0, u1, G, G + 2)
    for u in (0, n - 3):  # la roche où le mur attend, celle où il s'enfonce
        K.objet(mur(u, u + 3, R.Y0, G))["props"]["grip"] = False
    for f in fosses:  # une poche sous le plancher : trois tuiles de fond, le mur passe au-dessus
        mur(f - 1, f + 4, G + 3, G + 4)
        mur(f - 1, f, G + 2, G + 3)
        mur(f + 3, f + 4, G + 2, G + 3)
        L.light(mid(f, f + 3), G + 1, "#7cf0a8", 50, 0.1)
    # La montée sous le trou d'accès, du sol de la salle au plancher de la galerie.
    x0, x1 = col(acces[0] - 2, acces[1] + 2)
    if not R.free(x0, G + 4, x1, F):
        raise K.Impossible("pas de place pour monter à la galerie")
    R.take(x0, G + 4, x1, F)
    for i, y in enumerate(range(F - 3, G, -3)):
        L.oneway(*(col(acces[0] - 2, acces[0] + 3) if i % 2 else col(acces[0] + 1, acces[1] + 2)), y, K.BRANCH)
    L.oneway(*col(*acces), G, K.BRANCH)
    vitesse = lambda u, delai: round(u * T / delai)  # pour arriver à u tuiles de son départ en `delai` secondes
    ronces = lambda vit: L.thorn_wall(lo(0, 2), R.Y0, G, s * (n - 2), speed=vit)
    if v == 1:
        murs = [ronces(100)]
        seuil = L.obj("trigger", [lo(12, 13) * T, R.Y0 * T, T, (G - R.Y0) * T], props={"once": False})
        trappe = L.obj("door", [lo(*acces) * T, G * T, (acces[1] - acces[0]) * T, T], props={"open": True}, rotation=90)
        L.event(seuil, "enter", [{"type": "activate", "target": murs[0]}, {"type": "close", "target": trappe}], once=False)
        L.event(seuil, "enter", [{"type": "open", "target": trappe}], once=False, delay=round((n - 2) * T / 100 + 0.5, 1))
        # Les fourches : en bas on court ; en haut, des appuis dont un sur deux cède, et les éclats.
        for u in range(16, n - 26, 22):
            L.oneway(*col(u, u + 3), G - 3, K.BRANCH)
            L.shard(mid(u + 9, u + 11), G - 1.5)
            for k, w in enumerate(_parcours_rang(u + 3, u + 21, 4, 2)):
                y = G - random.randint(5, 6)
                L.crumble(lo(w, w + 4), y, 4, delay=0.35, respawn=4.0) if k % 2 else L.oneway(*col(w, w + 4), y, K.BRANCH)
                K.shards_over(*col(w, w + 4), y - 1.5, 2)
        depart, arrivee = (mid(9, 11), G), (mid(n - 9, n - 4), G + 3)
        texte = ("Là-haut, un mur de ronces se met en marche dès que tu avances dans la galerie : cours jusqu'au bout. "
                 "Par le sol, le chemin est sûr ; par les branches, il est riche.")
    elif v == 2:
        murs = [ronces(90)]
        ub = 6
        mur(ub - 1, ub + 1, G - 1, G)
        if gain == "objet":
            butin = L.obj("om_objet", [mid(ub - 1, ub + 1) * T - 8, (G - 1) * T - 28, 16, 16], props={"objet": "fiole", "n": 1})
        else:
            L.shards_line(mid(ub - 1, ub + 1), G - 5.5, mid(ub - 1, ub + 1), G - 2.5, 4)
            butin = L.data["objects"][-1]["id"]
        L.light(mid(ub - 1, ub + 1), G - 4, "#ffd98a", 80, 0.1)
        L.event(butin, "collected", [{"type": "activate", "target": murs[0]}], delay=0.6)
        K.reussie(R, butin, "collected", retirer=murs)
        # Le chemin, lu à l'aller et refait en courant : des souches à sauter, des épines juste derrière.
        for k, u in enumerate(_parcours_rang(ub + 4, n - 12, 2, 11)):
            hh = random.randint(2, 3)
            mur(u, u + 2, G - hh, G)
            L.spikes(*col(u + 2, u + 4), G) if k % 2 else L.shard(mid(u, u + 2), G - hh - 1.5)
        depart, arrivee = (mid(ub + 2, ub + 4), G), (mid(n - 9, n - 4), G + 3)
        texte = ("Au fond de la galerie, là-haut, le butin réveille un mur de ronces. Regarde bien le chemin à l'aller : "
                 "tu le referas en courant.")
    else:
        # Deux murs, chacun lancé par un seuil qu'il rejoint en 1,2 s, bien plus vite que Nova ne court.
        murs, seuils = [], (24, 50)
        for u in seuils:  # si vifs que du premier seuil on ne gagne pas la seconde fosse, ni du second la sortie
            murs.append(ronces(vitesse(u - 2, 1.2)))
            z = L.obj("trigger", [lo(u, u + 1) * T, R.Y0 * T, T, (G - R.Y0) * T], props={"once": False})
            L.event(z, "enter", [{"type": "activate", "target": murs[-1]}], once=False)
            L.shards_line(lo(u, u + 1) + 2 * s + 0.5, G - 1.5, lo(u, u + 1) + 5 * s + 0.5, G - 1.5, 2)
        K.shards_over(*col(n - 22, n - 12), G - 1.5, 4)
        depart, arrivee = (mid(9, 11), G), (mid(n - 9, n - 4), G + 3)
        texte = ("Là-haut, les ronces vont plus vite que toi : inutile de courir. Descends dans une fosse du plancher, "
                 "laisse-les passer au-dessus, puis repars derrière elles.")
    L.sign(mid(acces[0] - 2, acces[0]) if acces[0] > 6 else mid(acces[1], acces[1] + 2), F, texte)
    K.calme(R, x0 - 3, F - 4, x1 + 3, F)
    _parcours_voute(K, R, lo(12, n - 4), col(12, n - 4)[1], G - 11)
    L.emitter(a, G - 8, b, G, "falling_leaves", 0.6)
    K.tiers(R, top_limit=F - 13)
    # Les preuves : la course, le mur un peu plus rapide qu'en jeu (0,7 : 30 % de temps en moins).
    vite = [(m, {"props": {"speed": round(K.objet(m)["props"]["speed"] / 0.7), **({"active": True} if v == 2 else {})}}) for m in murs]
    if v == 3:
        # Le solveur ne sait pas attendre au fond d'un trou que le danger passe. Trois tronçons : la course jusqu'à la fosse,
        # devant le mur ; puis, deux fois, Nova au fond de la fosse et le mur déjà sur elle : il passe au-dessus, elle repart.
        f1, f2 = ((mid(f, f + 3), G + 3) for f in fosses)
        def dessus(k):  # le mur k en marche, quatre tuiles avant sa fosse
            q, u = K.objet(murs[k]), fosses[k] - 4
            ici = {"rect": [lo(u, u + 2) * T] + q["rect"][1:], "props": {**q["props"], "dx": s * (n - 2 - u) * T, "active": True}}
            return [(murs[k], ici)] + [x for x in vite if x[0] != murs[k]]
        K.preuve(R, "jusqu'à la première fosse, devant les ronces", depart, f1, mode="NO_DAMAGE", remplace=vite)
        K.preuve(R, "le premier mur passe au-dessus, puis la seconde fosse", f1, f2, mode="NO_DAMAGE", remplace=dessus(0))
        K.preuve(R, "le second mur passe au-dessus, puis la sortie", f2, arrivee, mode="NO_DAMAGE", remplace=dessus(1))
    else:
        K.preuve(R, "la course devant les ronces", depart, arrivee, mode="NO_DAMAGE", remplace=vite)
    for p in K.passages(R):
        K.preuve(R, "la galerie depuis " + p, p, depart)


def _ombre(K, R, ancienne):
    """L'ancienne salle construite à blanc : rend la place qu'elle réservait (ses réservations, et la boîte de tout ce qu'elle
    posait hors décor, comme typer) et ce qu'elle posait, puis remet la salle, le hasard et le niveau comme avant. Ses refus
    restent les siens : la salle refaite va aux mêmes salles. Les passages des sorties d'après se sont percés hors de cette
    place : la salle refaite la garde (R.empreinte). Les salles voisines sont garnies comme si elle n'avait pas changé
    (R.ombre) : rien d'autre du monde ne bouge."""
    L = K.L
    avant, hasard = copy.deepcopy(R.__dict__), random.getstate()
    n0, e0, compte = len(L.data["objects"]), len(L.data["events"]), (L._next, L._ev)
    try:
        ancienne()
        posees = L.data["objects"][n0:]
        return list(R.taken) + [(x / T, y / T, (x + w) / T, (y + h) / T) for x, y, w, h in
                                (o["rect"] for o in posees if o["type"] not in ("decor", "light", "emitter", "secret_area"))], posees
    finally:
        del L.data["objects"][n0:], L.data["events"][e0:]
        L._next, L._ev = compte
        R.__dict__.clear()
        R.__dict__.update(avant)
        random.setstate(hasard)


_LA_MONTEE_TEXTE = ("Sur cette dalle, la sève acide se met à monter dans toute la salle. Grimpe d'un bout à l'autre jusqu'à "
                    "la corniche du butin, tout en haut : là, elle redescend.")
_TROUSSES_TEXTES = {
    1: ("Passé le bord de la salle, un mur de ronces surgit derrière toi et la balaie d'un bout à l'autre : cours ! Au sol, gare "
        "aux épines, aux tapis et aux créatures ; par les branches, le chemin est riche, mais elles cèdent."),
    2: ("Au bout de la salle, le butin réveille un mur de ronces qui la balaie d'un bout à l'autre. Regarde bien le chemin à "
        "l'aller : tu le referas en courant."),
    3: ("Ici, les ronces vont bien plus vite que toi : inutile de courir. Saute dans une fosse du plancher, laisse-les "
        "passer au-dessus, puis repars derrière elles."),
}


def _trousses_sol(K, R, x0, x1, sol, sortes):
    """La course au sol de x0 à x1, sur la ligne `sol` : à la suite, séparées de 3 à 5 tuiles de sol nu, des épreuves tirées
    de `sortes` (chacune une fois avant qu'une revienne) : « epines » (une rangée à sauter), « mobile » (une fosse d'épines,
    une plateforme mobile au milieu), « tapis » (deux tapis qui poussent vers les épines entre eux), « creature » (une
    créature qui barre la route), « souche » (une souche à sauter). Rien où la salle garde un passage. Rend leur nombre."""
    L, x, posees, ordre = K.L, x0 + random.randint(1, 3), 0, []
    while True:
        ordre = ordre or random.sample(sortes, len(sortes))
        sorte = ordre[0]
        w = {"epines": random.randint(3, 4), "mobile": 11, "tapis": 11, "creature": 8, "souche": 2}[sorte]
        if x + w > x1:
            return posees
        if not R.free(x, sol - 4, x + w, sol):
            x += 1
            continue
        ordre.pop(0)
        R.take(x, sol - 4, x + w, sol)
        if sorte in ("epines", "mobile"):
            L.spikes(x, x + w, sol)
            if sorte == "mobile":
                L.moving(x + 3, sol - 2, 3, 2, 0, speed=50, wait=0.4, phase=random.random(), oneway=True)  # rien ne passe dessous
        elif sorte == "tapis":
            L.conveyor(x, x + 4, sol, 90)
            L.spikes(x + 4, x + 7, sol)
            L.conveyor(x + 7, x + 11, sol, -90)
        elif sorte == "creature":
            K.foe(R, K.enemy_kind(R.id), x + 4, sol, 3)
        else:
            L.solid(x, sol - 2, x + 2, sol, K.ROCK)
        posees += 1
        x += w + random.randint(3, 5)


def _trousses_haut(K, R, x0, x1, y):
    """La fourche du dessus, de x0 à x1 vers la ligne y : par groupes de 18 tuiles, des appuis de 4 dont un sur deux cède,
    chacun sous deux éclats ; entre deux groupes, un vide à franchir. Rend le nombre d'éclats."""
    L, u, eclats = K.L, x0 + 2, 0
    while u + 18 <= x1:
        if R.free(u, y - 4, u + 18, y + 1):
            R.take(u, y - 4, u + 18, y + 1)
            for k, w in enumerate(_parcours_rang(u, u + 18, 4, 2)):
                yy = y - random.randint(0, 1)
                L.crumble(w, yy, 4, delay=0.35, respawn=4.0) if k % 2 else L.oneway(w, w + 4, yy, K.BRANCH)
                K.shards_over(w, w + 4, yy - 1.5, 2)
                eclats += 2
        u += 18 + random.randint(3, 5)
    return eclats


def _trousses_etages(K, R, x0, x1, y):
    """Le haut de la salle, de la ligne y jusque sous le plafond : un étage de branches toutes les 4 lignes (le double saut),
    décalé d'un étage à l'autre. Le mur de ronces y passe aussi ; on y gagne les portes hautes et les trous du plafond.
    Rien où la salle garde un passage. Rend le nombre de branches."""
    L, n, k = K.L, 0, 0
    while y >= R.Y0 + 5:
        for w in _parcours_rang(x0 + (5 if k % 2 else 0), x1, 4, 6):
            if w + 4 <= x1 and R.free(w - 1, y - 3, w + 5, y + 1):
                R.take(w - 1, y - 3, w + 5, y + 1)
                L.oneway(w, w + 4, y, K.BRANCH)
                n += 1
        y, k = y - 4, k + 1
    return n


def _trousses_armer(K, dedans, refuges, seuils, murs):
    """Le mur part toujours derrière Nova. `refuges` {côté : déclencheur au bord de la salle}, `seuils` {côté : [déclencheurs]},
    `murs` {côté : [murs]} : le k-ième seuil d'un côté lance son k-ième mur. Passer par le bord d'un côté arme ses seuils et
    désarme ceux d'en face ; un seuil franchi désarme tout le reste : une seule course par visite. `dedans` (toute la salle,
    posé avant les refuges : à la même image, il passe avant eux) désarme tout quand on y entre ; quand on en sort ou qu'on y
    meurt, il rend aussi les deux bords."""
    L = K.L
    liste = lambda ids: ",".join(ids)
    tous = seuils["w"] + seuils["e"]
    L.event(dedans, "enter", [{"type": "disable", "target": liste(tous)}], once=False)
    L.event(dedans, "exit", [{"type": "disable", "target": liste(tous)}, {"type": "enable", "target": liste(refuges.values())}],
            once=False)
    for c, o in (("w", "e"), ("e", "w")):
        L.event(refuges[c], "enter", [{"type": "enable", "target": liste(seuils[c])}, {"type": "disable", "target": liste(seuils[o])}],
                once=False)
        for t, m in zip(seuils[c], murs[c]):
            L.event(t, "enter", [{"type": "activate", "target": m},
                                 {"type": "disable", "target": liste([t] + seuils[o] + list(refuges.values()))}], once=False)


def _la_montee(K, R):
    """3 La montée (2.208 ; 2.219 : toute la salle). Une dalle au sol ; dès qu'on pèse dessus, la sève acide (`tide` d'un
    `liquid` qui tue d'une touche) monte dans toute la salle. On grimpe d'un bout à l'autre, de branche en plateforme mobile,
    entre des créatures qui volent, jusqu'à la corniche du butin, en haut contre un mur : là, la sève redescend. Sortir de la
    salle, ou y mourir, la fait redescendre. Avant d'y arriver, au sol, la course de _trousses_sol. Refusée si la salle a une
    balise : Nova y reviendrait dans la sève. Rien que des objets du moteur."""
    L, F = K.L, R.F
    empreinte, ombre = _ombre(K, R, lambda: _la_montee_2208(K, R))
    haut = min(F - R.Y0, 36)
    cols, x, s = _mur_qui_ment_bloc(K, R, 16, haut)  # la même place qu'avant contre un mur sans porte
    if R.balise is not None:
        raise K.Impossible("la sève monterait jusqu'à la balise")
    corniche = max(R.Y0 + 7, F - 30)
    m = -(-(F - corniche - 2) // 4)                          # les étages de la montée, 4 tuiles l'un au-dessus de l'autre
    D = 10                                                   # d'un étage au suivant, on avance de D tuiles vers le mur
    up = 12 + D * m                                          # la dalle, à up tuiles du mur
    if up + 8 > R.x1 - R.X0 - 4:
        raise K.Impossible("pas assez large pour la montée")
    gain = _parcours_fiche(K, R, ("eclats", "objet"), mortelle=True)
    K.objet(L.solid(cols(0, 10)[0], corniche, cols(0, 10)[1], corniche + 1, K.ROCK))["props"]["grip"] = False

    def appui(u, large, haut, bas):
        """Les bords d'un appui de `large` tuiles centré à u tuiles du mur, ou jusqu'à 4 tuiles à côté : dans le bloc du mur
        (à cette salle), toujours ; ailleurs, là où la salle ne garde rien. None si rien ne va : là passe un escalier de la
        salle, il sert d'appui (2.219 : on se pose au plus près, sans trou à franchir entre lui et la montée)."""
        for du in (0, 1, -1, 2, -2, 3, -3, 4, -4):
            a, b = sorted((x(u + du - large / 2), x(u + du + large / 2)))
            if u + du + large / 2 <= 16 or R.free(a, haut, b, bas):
                R.take(a, haut, b, bas)
                return a, b
        return None

    for k in range(1, m + 1):
        y, u = F - 4 * k, up - D * k                         # l'étage k : un appui à u tuiles du mur, un plus petit à mi-chemin
        mi = appui(u + D / 2, 3, y - 1, y + 3)
        if mi:
            L.oneway(*mi, y + 2, K.BRANCH)
        ab = appui(u, 5, y - 3, y + 1)
        if not ab:
            continue
        a, b = ab
        if k % 3 == 1:
            L.moving(a, y, 3, 3 * -s, 0, speed=45, wait=0.5, phase=random.random(), oneway=True)
        elif k % 3 == 2:
            L.crumble(a, y, 5, delay=0.45, respawn=3.0)
        else:
            L.oneway(a, b, y, K.BRANCH)
        if k in (2, m - 1):
            K.foe(R, K.enemy_kind(R.id, flying=True), x(u + D / 2), y - 2, 4)
    # La sève dort dans l'épaisseur du sol, sur la couche du fond : la roche la cache. Elle monte jusque sous la corniche.
    seve = L.obj("liquid", [R.X0 * T, (F + 1) * T, (R.x1 - R.X0) * T, T], "bg_decor", {"kind": "acid"})
    vitesse = round((1.2 + 0.4 * K.eloignement(R.id)) * T)  # 1,2 à 1,6 tuile par seconde, plus vite loin du Seuil
    maree = L.obj("tide", [R.X0 * T, F * T, (R.x1 - R.X0) * T, T], "gameplay", {"liquid": seve, "rise": (F - corniche) * T, "speed": vitesse})
    socle = min(x(up - 2), x(up + 2))  # la dalle sur un socle, 3 tuiles au-dessus du sol : qui traverse la salle passe dessous
    L.solid(socle, F - 3, socle + 4, F - 2, K.ROCK)
    R.take(socle, F - 3, socle + 4, F - 2)
    dalle = L.pressure_plate(socle, F - 3, [], w_tiles=4, world="ruines")
    L.event(dalle, "pressed", [{"type": "open", "target": maree}], once=False, delay=1.0)
    dedans = L.trigger(R.X0, R.Y0, R.x1, F, once=False)  # en sortir, ou y mourir, remet tout
    L.event(dedans, "exit", [{"type": "close", "target": maree}], once=False)
    tresor = _portes_en_bascule_tresor(K, x(5), corniche, gain, "gfiole", n=8 if gain == "eclats" else 1)
    fin = L.trigger(*cols(1, 9)[:1], corniche - 4, cols(1, 9)[1], corniche)
    L.event(fin, "enter", [{"type": "close", "target": maree}])
    K.reussie(R, fin, "enter", retirer=[dalle])
    lo, hi = sorted((x(up + 6), R.X0 + 1 if s < 0 else R.x1 - 1))
    _trousses_sol(K, R, lo, hi, F, ["epines", "tapis", "creature", "souche"])
    for y in (F - 3, (F + corniche) // 2, corniche - 3):
        L.light(x(up / 2), y, "#b7ff8a", 70, 0.1)
    L.sign(x(up + 3.5), F, _LA_MONTEE_TEXTE)
    K.calme(R, min(x(up - 3), x(up + 5)), F - 4, max(x(up - 3), x(up + 5)), F)
    for p in K.passages(R):
        K.preuve(R, "jusqu'à la dalle depuis " + p, p, (x(up), F - 3))
    K.preuve(R, "la montée, de la dalle au butin", (x(up), F - 3), tresor[0],
             remplace=[(maree, {"props": {"speed": round(vitesse / 0.7)}})])
    K.preuve(R, "du butin au sol", (x(5), corniche), (x(up), F))
    K.tiers(R, top_limit=F - 12)
    R.empreinte, R.ombre = empreinte, ombre


@type_de_salle(depuis=(1, 1, 10, 1), tension=3, forme="large")
def danger_aux_trousses(K, R, v):
    """Le danger aux trousses (2.219 : toute la salle). Un mur de ronces, caché au repos (thorn_wall « hidden »), surgit
    derrière Nova et balaie la salle d'un mur à l'autre, du plafond au sol ; il disparaît au bout de sa course. Il part
    toujours du côté par où elle est arrivée : passer par un bord de la salle (ses portes) arme ce côté (_trousses_armer), et
    la course ne se fait qu'une fois par visite. La course n'est jamais nue (_trousses_sol) : épines, fosses d'épines où une
    plateforme mobile attend, tapis qui poussent vers les épines, créatures qui barrent la route.
    1 La fourche : au sol, la course ; au-dessus, des appuis dont un sur deux cède, et les éclats.
    2 Le butin qui pèse : le butin, contre un mur, réveille le mur de ronces ; on traverse la salle en courant devant lui.
    3 La montée : toute la salle se remplit de sève acide (_la_montee).
    4 Se laisser doubler : plusieurs murs, bien plus vifs que Nova, au-dessus d'un plancher creusé de fosses ; on s'y couche,
      ils passent, on repart.
    (5, La bande de créatures, n'est pas écrite.)"""
    if v == 3:
        return _la_montee(K, R)
    empreinte, ombre = _ombre(K, R, lambda: _trousses_2191(K, R, v))
    v = {1: 1, 2: 2, 4: 3}[v]  # dans le code ci-dessous, 3 : se laisser doubler
    L, F, T = K.L, R.F, K.T
    s = random.choice((1, -1))
    gain = _parcours_fiche(K, R, ("objet", "eclats") if v == 2 else ("eclats", "objet"))
    X0, x1, n, Y0 = R.X0, R.x1, R.x1 - R.X0, R.Y0
    bas = F - 3 if v == 3 else F  # le pied des murs : au-dessus du plancher des fosses
    if v == 3 and not R.free(X0 + 12, F - 3, x1 - 12, F):
        raise K.Impossible("le plancher des fosses demande un sol libre")

    def ronces(c, vitesse):
        m = L.thorn_wall(X0 if c == "w" else x1 - 2, Y0, bas, (n - 12) * (1 if c == "w" else -1), speed=vitesse, damage=2)
        K.objet(m)["props"]["hidden"] = True
        return m
    vit = round((4.0 + 1.0 * K.eloignement(R.id)) * T)  # 4 à 5 tuiles par seconde ; Nova court à 9
    if v != 2:
        dedans = L.trigger(X0, Y0, x1, F, once=False)
        refuges = {"w": L.trigger(X0, Y0, X0 + 10, F, once=False), "e": L.trigger(x1 - 10, Y0, x1, F, once=False)}
    murs, seuils = {"w": [], "e": []}, {"w": [], "e": []}
    seuil = lambda u: L.trigger(X0 + u, Y0, X0 + u + 1, F, once=False)
    vite = lambda: [(m, {"props": {"speed": round(K.objet(m)["props"]["speed"] / 0.7)}}) for m in murs["w"] + murs["e"]]
    gauche, droite = (X0 + 5, F), (x1 - 5, F)
    if v == 1:
        for c, u in (("w", 12), ("e", n - 13)):
            murs[c].append(ronces(c, vit))
            seuils[c].append(seuil(u))
        if gain == "objet":  # la fiole au milieu de la course, sur le sol
            xm = next((x for d in range(30) for x in (X0 + n // 2 + d, X0 + n // 2 - d) if R.free(x - 2, F - 4, x + 2, F)), None)
            if xm is None:
                raise K.Impossible("pas de place pour la fiole")
            R.take(xm - 2, F - 4, xm + 2, F)
            _portes_en_bascule_tresor(K, xm, F, gain, "fiole")
        _trousses_sol(K, R, X0 + 14, x1 - 14, F, ["epines", "mobile", "tapis", "creature", "souche"])
        if not _trousses_haut(K, R, X0 + 14, x1 - 14, F - 5) and gain == "eclats":
            raise K.Impossible("pas de place pour les éclats du dessus")
        _trousses_etages(K, R, X0 + 3, x1 - 3, F - 10)
        _trousses_armer(K, dedans, refuges, seuils, murs)
        K.preuve(R, "la course devant les ronces, d'ouest en est", gauche, droite, mode="NO_DAMAGE", remplace=vite())
        K.preuve(R, "la course devant les ronces, d'est en ouest", droite, gauche, mode="NO_DAMAGE", remplace=vite())
    elif v == 2:
        c = "w" if s > 0 else "e"
        murs[c].append(ronces(c, vit))
        ub = X0 + 8 if s > 0 else x1 - 10  # le butin, sur une pierre, au-delà de l'escalier d'une porte
        if not R.free(ub - 1, F - 6, ub + 3, F):
            raise K.Impossible("pas de place pour le butin")
        R.take(ub - 1, F - 6, ub + 3, F)
        L.solid(ub, F - 1, ub + 2, F, K.ROCK)
        if gain == "objet":
            butin = L.obj("om_objet", [(ub + 1) * T - 8, (F - 1) * T - 28, 16, 16], props={"objet": "fiole", "n": 1})
        else:
            L.shards_line(ub + 1, F - 5.5, ub + 1, F - 2.5, 4)
            butin = L.data["objects"][-1]["id"]
        L.light(ub + 1, F - 4, "#ffd98a", 80, 0.1)
        L.event(butin, "collected", [{"type": "activate", "target": murs[c][0]}], delay=0.6)
        K.reussie(R, butin, "collected", retirer=murs[c])
        _trousses_sol(K, R, X0 + 14, x1 - 14, F, ["epines", "mobile", "tapis", "creature", "souche"])
        _trousses_etages(K, R, X0 + 3, x1 - 3, F - 5)
        pres, loin = (ub + 1, F - 1), (droite if s > 0 else gauche)  # sur la pierre du butin
        K.preuve(R, "la course devant les ronces, du butin à l'autre bout", pres, loin, mode="NO_DAMAGE",
                 remplace=[(murs[c][0], {"props": {"speed": round(vit / 0.7), "active": True}})])
        for p in K.passages(R):
            K.preuve(R, "le butin depuis " + p, p, butin)
    else:
        # Des fosses symétriques ; de chaque côté, un seuil 7 tuiles avant chacune lance un mur qui atteint la fosse en 1,9 s
        # (Nova, à 9 tuiles par seconde, y est en 1,1 s) : si vif que d'un seuil on ne gagne que la fosse suivante. Les murs passent au-dessus du plancher (sa ligne : F - 3).
        moitie = list(range(31, n // 2 - 3, 26))
        fosses = sorted(moitie + [n - 3 - f for f in moitie])
        for c in ("w", "e"):
            for f in (fosses if c == "w" else fosses[::-1]):
                u = f - 7 if c == "w" else f + 9  # le seuil : 7 tuiles avant la fosse, dans le sens de la course
                murs[c].append(ronces(c, round(((f - 2) if c == "w" else (n - 5 - f)) * T / 1.9)))  # au bord de la fosse en 1,9 s
                seuils[c].append(seuil(u))
        bords = [12] + [b for f in fosses for b in (f, f + 3)] + [n - 12]
        for u0, u1 in zip(bords[::2], bords[1::2]):
            L.solid(X0 + u0, F - 3, X0 + u1, F, K.ROCK)
        R.take(X0 + 12, F - 3, x1 - 12, F)
        for f in fosses:
            L.light(X0 + f + 1.5, F - 1, "#7cf0a8", 50, 0.1)
            K.calme(R, X0 + f, F - 3, X0 + f + 3, F)  # on s'y cache : aucune créature n'y est posée après (peupler)
        # Entre deux fosses, hors des 7 tuiles que l'on court d'un seuil à sa fosse, une épreuve.
        for a, b in zip([12] + [f + 3 for f in fosses], fosses + [n - 12]):
            lo = a + 7 if a != 12 else a + 1
            hi = b - 7 if b != n - 12 else b - 1
            _trousses_sol(K, R, X0 + lo, X0 + hi, F - 3, ["epines", "creature", "souche"])
        K.shards_over(X0 + n / 2 - 4, X0 + n / 2 + 4, F - 4.5, 4)
        if gain == "objet":  # au fond de la fosse du milieu
            _portes_en_bascule_tresor(K, X0 + fosses[len(fosses) // 2] + 1.5, F, gain, "fiole")
        _trousses_etages(K, R, X0 + 3, x1 - 3, F - 8)
        _trousses_armer(K, dedans, refuges, seuils, murs)
        # Le solveur ne sait pas attendre au fond d'un trou que le danger passe. Par tronçons : du bord à la première fosse,
        # devant les murs ; puis, de fosse en fosse, Nova au fond de l'une et son mur déjà sur elle : il passe, elle repart.
        # Hors du premier tronçon, elle ne passe pas par un bord : « dedans » et les seuils d'en face n'y sont pour rien.
        for c, o, depart, arrivee in (("w", "e", gauche, droite), ("e", "w", droite, gauche)):
            ordre = fosses if c == "w" else fosses[::-1]
            creux = [(X0 + f + 1.5, F) for f in ordre]
            K.preuve(R, "jusqu'à la première fosse, devant les ronces (%s)" % c, depart, creux[0], mode="NO_DAMAGE", remplace=vite())
            inertes = [(i, {"type": "light"}) for i in [dedans] + seuils[o]]
            for k, f in enumerate(ordre):
                q, u = K.objet(murs[c][k]), (f - 4 if c == "w" else f + 5)  # le mur k, deux tuiles avant sa fosse
                ici = {"rect": [(X0 + u) * T] + q["rect"][1:],
                       "props": {**q["props"], "dx": ((n - 12 - u) if c == "w" else -(u - 10)) * T, "active": True}}
                autres = [x for x in vite() if x[0] != murs[c][k]]
                K.preuve(R, "le mur %d (%s) passe au-dessus, puis la suite" % (k + 1, c), creux[k],
                         creux[k + 1] if k + 1 < len(creux) else arrivee, mode="NO_DAMAGE",
                         remplace=[(murs[c][k], ici)] + autres + inertes)
    if v != 2:
        for p in K.passages(R):
            K.preuve(R, "un bord de la salle depuis " + p, p, gauche if K.passages(R)[p][0] - X0 < n / 2 else droite)
    for c in ("w", "e"):
        L.sign(X0 + 9 if c == "w" else x1 - 9, F, _TROUSSES_TEXTES[v])
        K.calme(R, (X0 + 7) if c == "w" else (x1 - 11), F - 4, (X0 + 11) if c == "w" else (x1 - 7), F)
    L.emitter(X0, Y0, x1, F, "falling_leaves", 0.6)
    K.tiers(R, top_limit=F - 13)
    R.empreinte, R.ombre = empreinte, ombre


@type_de_salle(depuis=(0, 1, 1, 1), tension=1, forme="haute")
def grand_puits(K, R, v):
    """Un puits du haut en bas de la salle : on y monte par l'échelle, on s'y laisse tomber, on dirige sa chute.
    2, la plus simple, écrite en premier (règle 9) : Le fil d'éclats : une ligne d'éclats dessine la chute parfaite entre les
      corniches. 3 Le vent de travers : des courants poussent pendant la chute, il faut viser à côté.
    4 Le puits sans fond : le portail du bas rend Nova en haut ; on choisit à quel tour viser chaque niche, puis la sortie.
    (1, De flocon en flocon, et 5, D'une paroi à l'autre, ne sont pas écrites.)"""
    v = v - 1  # dans le code ci-dessous : 1 le fil d'éclats, 2 le vent de travers, 3 le puits sans fond
    L, F, T = K.L, R.F, K.T
    large, paroi = 14, 3
    a, b = _parcours_travee(K, R, R.Y0, F, large + 2 * paroi + 7, large + 2 * paroi + 7)
    cote = random.choice((1, -1))  # 1 : l'échelle est à gauche du puits
    px = a + (2 if cote > 0 else 5)  # le bord gauche du puits, parois comprises : 2 colonnes pour l'échelle, 5 de l'autre côté
    x0, x1 = px + paroi, px + paroi + large  # son dedans
    haut, bas = R.Y0 + 7, F - (6 if v == 3 else 5)  # on passe sous le puits
    gain = _parcours_fiche(K, R, ("eclats",))
    R.take(a, R.Y0, b, F)
    murs = [L.solid(px, haut, x0, bas, K.ROCK), L.solid(x1, haut, x1 + paroi, bas, K.ROCK)]
    for m in murs:
        K.objet(m)["props"]["grip"] = False  # ni frein ni remontée : dans le puits, on tombe
    xe = px - 1 if cote > 0 else x1 + paroi  # l'échelle, dehors, du sol au bord du puits
    L.ladder(xe, haut - 1, F)
    L.oneway(xe - 1 if cote > 0 else xe, xe + 1 if cote > 0 else xe + 2, haut, K.BRANCH)
    bord = ((px + 1.5) if cote > 0 else (x1 + 1.5), haut)  # debout sur la paroi, côté échelle
    L.light((x0 + x1) / 2, haut - 2, "#ffd98a", 110, 0.1)
    n0 = len(L.data["objects"])
    # Les corniches, d'un côté ou de l'autre : (ligne, côté, largeur). La chute passe par le vide qu'elles laissent.
    corniches, y, c = [], haut + random.randint(9, 11), random.choice((1, -1))
    while y < bas - (30 if v == 3 else 9):
        corniches.append((y, c, random.randint(4, 5) if v == 3 else random.randint(5, 7)))
        y, c = y + random.randint(11, 13), (-c if random.random() < 0.8 or v == 2 else c)  # dans le vent, toujours en face
    vide = lambda c, w: (x0 + w + x1) / 2 if c < 0 else (x0 + x1 - w) / 2  # le milieu du vide en face d'une corniche (c < 0 : elle est à gauche)
    pose = lambda yy, c, w: (x0, x0 + w) if c < 0 else (x1 - w, x1)
    if v in (1, 2):
        for yy, c, w in corniches:
            K.objet(L.solid(*pose(yy, c, w)[:1], yy, pose(yy, c, w)[1], yy + 1, K.ROCK))["props"]["grip"] = False
        fil = [((x0 + x1) / 2, haut + 3)] + [(vide(c, w), yy) for yy, c, w in corniches] + [((x0 + x1) / 2, bas + 2)]
        etages = []  # les éclats de chaque étage de la chute
        neufs = lambda k: [o["id"] for o in L.data["objects"][k:] if o["type"] == "shard"]
        if v == 1:
            for (xa, ya), (xb, yb) in zip(fil, fil[1:]):
                k = len(L.data["objects"])
                L.shards_line(xa, ya, xb - (xb - xa) / 4, yb - (yb - ya) / 4, 4)
                etages.append(neufs(k))
        else:
            # Un courant par étage, vers la corniche du dessous : sans rien faire on s'y pose ; les éclats sont dans le vide d'en face.
            for (xa, ya), (yy, c, w) in zip(fil, corniches):
                L.current(x0, ya + 1, x1, yy - 1, "left" if c < 0 else "right", speed=70)
                k = len(L.data["objects"])
                L.shards_line(vide(c, w), yy - 3, vide(c, w), yy + 1.5, 3)
                etages.append(neufs(k))
        L.shards_line(x0 + 3, F - 1.5, x1 - 3, F - 1.5, 3)
        texte = ("Monte par l'échelle et laisse-toi tomber dans le puits : les éclats dessinent la chute parfaite."
                 if v == 1 else "Monte par l'échelle et laisse-toi tomber dans le puits. Le vent pousse de côté pendant la chute : vise à côté.")
        arrivee = ((x0 + x1) / 2, F)
    else:
        # Le fond se resserre sur un portail ; son jumeau est en haut du puits. Des niches à éclats sur les parois ; la plus
        # basse traverse la paroi : c'est la sortie.
        cx = (x0 + x1) // 2
        for k in range(1, 5):  # un entonnoir en marches, sans prise
            for xa, xb in ((x0, cx - 6 + k), (cx + 6 - k, x1)):
                K.objet(L.solid(xa, bas - 14 + 2 * k, xb, bas - 12 + 2 * k, K.ROCK))["props"]["grip"] = False
        for xa, xb in ((x0, cx - 1), (cx + 1, x1)):
            L.solid(xa, bas - 4, xb, bas, K.ROCK)
        L.solid(px, bas, x1 + paroi, bas + 1, K.ROCK)  # le fond : le portail est posé dessus
        pa, pb = L.portals(cx, bas, cx, haut + 5)
        for yy, c, w in corniches:
            L.oneway(*pose(yy, c, w), yy, K.BRANCH)
            K.shards_over(*pose(yy, c, w), yy - 1.5, 2)
        # La sortie : une niche qui traverse la paroi côté opposé à l'échelle, au-dessus de l'entonnoir.
        ys = bas - 22  # trop haut pour y sauter depuis l'entonnoir
        K.objet(murs[1 if cote > 0 else 0])["rect"][3] = (ys - 4 - haut) * T  # la paroi s'arrête au-dessus de la sortie
        xs0, xs1 = (x1, x1 + paroi) if cote > 0 else (px, x0)
        K.objet(L.solid(xs0, ys, xs1, bas, K.ROCK))["props"]["grip"] = False
        L.oneway(*((x1 - 4, x1) if cote > 0 else (x0, x0 + 4)), ys, K.BRANCH)
        L.light((xs0 + xs1) / 2, ys - 2, "#7cf0a8", 70, 0.1)
        for i, y in enumerate(range(F - 4, ys, -4)):  # dehors, des branches jusqu'à la sortie
            xb = (xs1, xs1 + 3) if cote > 0 else (xs0 - 3, xs0)
            L.oneway(*xb, y, K.BRANCH)
        texte = ("Ce puits n'a pas de fond : le portail d'en bas te rend en haut. À chaque tour, vise une niche ; "
                 "la plus basse traverse la paroi, c'est la sortie.")
        arrivee = ((xs0 + xs1) / 2, ys)
    L.sign((px + 1.5) if cote > 0 else (x1 + 1.5), F, texte)  # sous la paroi, côté échelle
    K.calme(R, min(xe - 3, px), F - 5, max(xe + 4, x1 + paroi), F)
    L.emitter(x0, haut, x1, F, "falling_leaves", 0.8)
    K.tiers(R)
    K.preuve(R, "la chute, du bord du puits à la sortie", bord, arrivee)
    if v < 3:
        # La chute parfaite, étage par étage : d'une corniche (ou du bord), par les éclats, jusqu'au fond.
        sur = [bord] + [(sum(pose(yy, c, w)) / 2, yy) for yy, c, w in corniches] + [arrivee]
        for k, ids in enumerate(etages):
            # (le solveur ne revient pas sur un éclat manqué, et dans le puits on ne remonte pas : il prouve le bout de chaque
            # ligne, là où elle s'écarte le plus de la chute droite)
            K.preuve(R, "le bout de la ligne d'éclats de l'étage %d, en tombant" % (k + 1), sur[k], arrivee, etapes=ids[-1:], mode="HUNDRED_PERCENT")
    pied = (xe + 0.5, F)  # la montée est longue : le solveur la trouve en deux fois
    K.preuve(R, "l'échelle, du pied au bord du puits", pied, bord)
    for p in K.passages(R):
        K.preuve(R, "le pied de l'échelle depuis " + p, p, pied)


def _parcours_corniche(K, R, x0, x1, y, large=12, prise=False):
    """Une corniche à trésor de x0 à x1 sur la ligne y, hors de portée de tout sauf du moyen de la salle. Le contrôle d'accès des
    tests ne connaît ni les tyroliennes ni les trajets des plateformes : il lui faut un chemin qu'il comprend. C'est un marchepied
    8 tuiles sous la corniche, relié au sol : le Triple saut y monte (9,1 tuiles), le double saut non (6,4).
    `prise` : la place autour d'elle est déjà réservée par le type."""
    L, m = K.L, (x0 + x1) // 2
    if not prise and not (R.free(m - 3, y + 7, m + 3, R.F) and R.free(x0 - large, y - 8, x1 + large, y + 7)):
        raise K.Impossible("pas de place pour la corniche du trésor")
    R.take(m - 3, y + 7, m + 3, R.F)
    R.take(x0 - large, y - 8, x1 + large, y + 7)  # ni branche ni mur à moins de 12 tuiles : on n'y saute pas
    L.oneway(x0, x1, y, K.BRANCH)
    for yy in range(y + 8, R.F - 1, 4):
        L.oneway(m - 2, m + 2, yy, K.BRANCH)
    L.light((x0 + x1) / 2, y - 3, "#ffd98a", 90, 0.1)


def _parcours_montee(K, R, x0, x1, y, prise=False):
    """Des branches en quinconce du sol jusqu'à la ligne y, entre x0 et x1 (6 colonnes au moins). `prise` : la place est déjà réservée."""
    if not prise:
        if not R.free(x0, y + 1, x1, R.F):
            raise K.Impossible("pas de place pour monter")
        R.take(x0, y + 1, x1, R.F)
    for i, yy in enumerate(range(R.F - 3, y, -3)):
        K.L.oneway(*((x0, x0 + 4) if i % 2 else (x1 - 4, x1)), yy, K.BRANCH)


@type_de_salle(depuis=(1,), tension=2)
def voyage_suspendu(K, R, v):
    """Traverser le vide pendue aux câbles : on ne choisit ni la vitesse ni la direction, seulement l'instant où l'on lâche.
    1 Le réseau de gares : le premier câble passe au-dessus de la grande gare ; de là un second repart dans
      l'autre sens, sous le premier, et passe au-dessus de la corniche du trésor. Aucun ne s'y arrête : on lâche, ou l'on tombe."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, T, W = K.L, R.F, K.T, 56
    col, s = _parcours_bande(K, R, W, R.F - 30)
    gain = _parcours_fiche(K, R, ("eclats",), mecanique="lianes")
    X = lambda u: R.X0 + u if s > 0 else R.x1 - u  # une colonne à u tuiles du mur
    mid = lambda u0, u1: sum(col(u0, u1)) / 2
    cable = lambda u0, y0, u1, y1: L.zipline(X(u0), y0, X(u1), y1, speed=220)
    # Une lanterne pendue sous le câble, à la part t de sa longueur : elle montre la course, et sert d'étape au solveur.
    pendue = lambda u0, y0, u1, y1, t: L.light(X(u0 + (u1 - u0) * t), y0 + (y1 - y0) * t + 1.7, "#9fe8ff", 46, 0.2)
    yd = F - 23  # la gare de départ
    # Le mur du fond, lissé au-dessus de 8 tuiles : on ne gagne ni gare ni corniche en le grimpant.
    K.objet(L.solid(col(0, 1)[0], F - 30, col(0, 1)[1], F - 8, K.ROCK))["props"]["grip"] = False
    _parcours_montee(K, R, *col(W - 6, W), yd, prise=True)
    L.oneway(*col(W - 7, W), yd, K.BRANCH)
    depart = (mid(W - 5, W - 2), yd)
    k = random.randint(0, 1)
    ya = F - 17 + k  # la hauteur du premier câble au-dessus de la grande gare
    # Aucun câble ne s'arrête au-dessus de son but : il passe au-dessus et finit dans le vide. Il faut lâcher à temps.
    cable(W - 7.5, yd - 1.5, 3, ya + 2.5)  # au ras du bord de la gare : on la quitte d'un pas, la main sur le câble
    L.oneway(*col(7, 14), ya + 4, K.BRANCH)                       # la grande gare
    cable(14.5, ya + 2.5, 44, F - 12.4)
    # La corniche, sous un toit de racines hérissé de ronces, fermée du côté de la montée : on n'y saute ni de la gare, ni des
    # branches, ni du toit. Le second câble passe dessous, trois tuiles au-dessus d'elle : sans lâcher, on ne prend rien.
    K.objet(L.solid(col(28, 47)[0], F - 16, col(28, 47)[1], F - 15, K.ROCK))["props"]["grip"] = False
    L.spikes(*col(28, 47), F - 16)
    K.objet(L.solid(col(47, 48)[0], F - 16, col(47, 48)[1], F - 4, K.ROCK))["props"]["grip"] = False
    _parcours_corniche(K, R, *col(33, 40), F - 8, prise=True)
    tresor = _parcours_tresor(K, R, gain, *col(33, 40), F - 8)
    quai = (mid(34, 39), F - 8)
    etapes, gare = [pendue(W - 7.5, yd - 1.5, 3, ya + 2.5, 0.5)], (mid(8, 13), ya + 4)  # l'étape du solveur, à mi-câble
    L.light(mid(7, 14), ya, "#9fe8ff", 70, 0.1)
    texte = ("Quitte la gare d'un pas : ta main saisit le câble. Aucun câble ne s'arrête au bon endroit : saute pour le lâcher, "
             "d'abord au-dessus de la gare d'en face, puis au-dessus de la corniche du trésor, sous le toit de ronces.")
    L.sign(mid(W - 9, W - 7), F, texte)
    K.calme(R, col(W - 10, W - 6)[0], F - 4, col(W - 10, W - 6)[1], F)
    K.tiers(R, top_limit=F - 10)
    # Un câble par preuve : le solveur ne les enchaîne pas toujours.
    K.preuve(R, "le premier câble, jusqu'à la grande gare", depart, gare, etapes=etapes, mode="HUNDRED_PERCENT")
    K.preuve(R, "le second câble, de la grande gare au trésor", gare, quai)
    for p in K.passages(R):
        K.preuve(R, "la gare depuis " + p, p, depart)


@type_de_salle(depuis=(1, 1), tension=2)
def pas_mesure(K, R, v):
    """Traverser un vide dont les appuis s'allument et s'éteignent en cadence : la difficulté est dans le temps.
    1 Question et réponse : deux rangs décalés ; ce qui s'éteint en haut s'allume en bas, on avance d'un
      appui par temps. 2 L'aiguille : une grande aiguille tourne au milieu du vide ; on la traverse quand elle est à plat."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, T, W = K.L, R.F, K.T, 56
    yt = F - (13 if v == 1 else 16)  # l'aiguille plus haut : penchée, son bout bas reste hors de portée du sol
    col, s = _parcours_bande(K, R, W, R.F - 29)
    gain = _parcours_fiche(K, R, ("eclats",), mecanique="")
    mid = lambda u0, u1: sum(col(u0, u1)) / 2
    _parcours_montee(K, R, *col(W - 6, W), yt, prise=True)
    L.oneway(*col(W - 7, W), yt, K.BRANCH)
    # Le mur du fond, lissé au-dessus de 8 tuiles : on ne gagne pas la corniche en le grimpant.
    K.objet(L.solid(col(0, 1)[0], F - 29, col(0, 1)[1], F - 8, K.ROCK))["props"]["grip"] = False
    _parcours_corniche(K, R, *col(13, 20), yt, prise=True)
    _parcours_tresor(K, R, gain, *col(13, 20), yt)
    depart, quai = (mid(W - 5, W - 2), yt), (mid(14, 19), yt)
    if v == 1:
        bas = _parcours_rang(20, W - 7, 4, 3.5)
        pas = bas[1] - bas[0]
        temps = random.choice((1.4, 1.6))
        for i, u in enumerate(bas):
            L.beat_platform(col(u, u + 4)[0], yt, 4, period=2 * temps, on=temps, offset=0.0)
            if i:
                L.beat_platform(col(u - pas / 2, u - pas / 2 + 4)[0], yt - 4, 4, period=2 * temps, on=temps, offset=temps)
        texte = ("Les appuis du bas et ceux du haut ne sont jamais là ensemble : quand ceux du bas s'éteignent, ceux du haut "
                 "s'allument. Avance d'un appui à chaque temps.")
    else:
        m = 35
        L.clock_hand(mid(m, m), yt + 0.5, length_tiles=12, back_tiles=12, speed=random.choice((18, 22)), angle=90, max_slope=40,
                     world="serre")
        K.objet(L.solid(col(m - 1, m + 1)[0], yt + 1, col(m - 1, m + 1)[1], F, K.ROCK))["props"]["grip"] = False  # on n'y grimpe pas
        texte = ("La grande aiguille tourne sans s'arrêter. Quand elle est presque à plat, elle fait un pont : "
                 "traverse à ce moment-là, pas avant.")
    L.sign(mid(W - 9, W - 7), F, texte)
    K.calme(R, col(W - 10, W - 6)[0], F - 4, col(W - 10, W - 6)[1], F)
    K.tiers(R, top_limit=F - 8)
    K.preuve(R, "la traversée, du quai au trésor", depart, quai)
    for p in K.passages(R):
        K.preuve(R, "le quai depuis " + p, p, depart)


# --------------------------------------------------------------------------------------------------
# LES CONDUITS (région pas encore bâtie). Les variantes écrites ci-dessous portent la livraison ETEINT : aucune salle ne
# les tire avant que la livraison des Conduits y mette son numéro. Prouvées dans un monde d'essai seulement.


# --------------------------------------------------------------------------------------------------
# Le dédale des tuyaux : quatre compartiments fermés, deux étages contre un mur, reliés par des tuyaux et par rien d'autre.
# Dehors (0) et les compartiments (1 à 4) sont les nœuds d'un graphe, chaque paire de tuyaux un lien, à double sens :
# le tuyau par lequel on arrive ramène toujours d'où l'on vient.
_DEDALE_TUYAUX_METAL = "ancient_metal"   # le tuyau de fond dessiné ; la région y mettra son matériau


def _dedale_tuyaux_salle(K, R, dehors=2):
    """Le bloc bâti, sans tuyau : rend E, avec E.cols, E.x, E.s (comme _mur_qui_ment_bloc), E.sol[n] la ligne du sol du
    nœud n, E.places[n] les colonnes (depuis le mur) où poser ses tuyaux, de celle du milieu aux autres pour le dehors."""
    L, F = K.L, R.F
    larg = 22 + 3 * dehors + 3
    cols, x, s = _mur_qui_ment_bloc(K, R, larg, 14)
    E = collections.namedtuple("Dedale", "cols x s sol places larg")(cols, x, s, {0: F, 1: F, 2: F, 3: F - 7, 4: F - 7}, {}, larg)

    def roc(a, b, y0, y1):
        K.objet(L.solid(*cols(a, b)[:1], y0, cols(a, b)[1], y1, K.ROCK))["props"]["grip"] = False
    roc(0, 20, F - 14, F - 13)      # le toit
    roc(0, 19, F - 7, F - 6)        # la dalle entre les deux étages
    roc(9, 10, F - 13, F)           # la cloison
    roc(18, 20, F - 13, F)          # la façade, sans prise : on n'entre que par les tuyaux
    for n, u in ((1, 10), (2, 1), (3, 10), (4, 1)):
        E.places[n] = random.sample([u, u + 3, u + 6], 3)
        L.light(x(u + 4), E.sol[n] - 4.5, "#8fd0ff", 60, 0.06)
    E.places[0] = random.sample([22 + 3 * i for i in range(dehors)], dehors)
    return E


def _dedale_tuyaux_lien(K, E, a, b, places):
    """Une paire de tuyaux entre les nœuds a et b, chacun à la première place encore libre de son nœud. Rend
    {a: (id, x de la bouche, ligne de la bouche), b: …}."""
    ua, ub = places[a].pop(0), places[b].pop(0)
    ya, yb = E.sol[a] - 2, E.sol[b] - 2
    # (pas L.pipes : il nomme ses tuyaux d'après un compteur qu'il n'avance pas, deux appels de suite donnent les mêmes noms)
    ia = K.L.obj("pipe", [E.cols(ua, ua + 2)[0] * T, ya * T, 2 * T, 2 * T], props={"link": ""})
    ib = K.L.obj("pipe", [E.cols(ub, ub + 2)[0] * T, yb * T, 2 * T, 2 * T], props={"link": ia})
    K.objet(ia)["props"]["link"] = ib
    return {a: (ia, E.x(ua + 1), ya, ua), b: (ib, E.x(ub + 1), yb, ub)}


def _dedale_tuyaux_arbre(dehors, profondeur):
    """Un arbre tiré sur les nœuds 0 à 4 : `dehors` tuyaux au nœud 0, trois au plus ailleurs, et un compartiment au bout
    d'une branche, à `profondeur` tuyaux du dehors : celui du trésor. Rend (liens, trésor, chemin du dehors au trésor)."""
    for _ in range(2000):
        ordre = random.sample(range(1, 5), 4)
        pere = {n: random.choice([0] + ordre[:i]) for i, n in enumerate(ordre)}
        degre = collections.Counter(list(pere.values()) + list(pere))
        if degre[0] != dehors or max(degre[n] for n in ordre) > 3:
            continue

        def chemin(n):
            return [0] if n == 0 else chemin(pere[n]) + [n]
        bouts = [n for n in ordre if degre[n] == 1 and len(chemin(n)) - 1 == profondeur]
        if bouts:
            t = random.choice(bouts)
            return sorted((min(p, n), max(p, n)) for n, p in pere.items()), t, chemin(t)
    raise Impossible("pas de dédale à tirer")


def _dedale_tuyaux_trace(K, E, bouts, rangs):
    """Le trajet d'une paire de tuyaux, dessiné sur le mur du fond : il monte de chaque bouche jusqu'à sa ligne, et file
    de l'une à l'autre. `rangs` : les lignes encore libres, une par trajet, pour que deux trajets ne se confondent jamais."""
    L = K.L
    (_, xa, ya, _), (_, xb, yb, _) = bouts
    y = rangs.pop(0)

    def trait(x0, y0, x1, y1):
        L.solid(min(x0, x1), min(y0, y1), max(x0, x1), max(y0, y1), _DEDALE_TUYAUX_METAL, deco=False, layer="bg_decor", collision=False)
    for xm, ym in ((xa, ya), (xb, yb)):
        trait(xm - 0.5, min(y, ym), xm + 0.5, max(y + 1, ym))
    trait(min(xa, xb) - 0.5, y, max(xa, xb) + 0.5, y + 1)


def _dedale_tuyaux_tresor(K, R, E, n, gain, cote, arrivee):
    """Le trésor du compartiment n, à la place `cote` (une colonne libre de E.places), et la fin de la salle juste avant,
    du côté du tuyau par lequel Nova arrive (sa colonne : `arrivee`)."""
    u = cote + 1
    tresor = _portes_en_bascule_tresor(K, E.x(u), E.sol[n], gain, "cleargent" if gain == "cle" else "gfiole")
    v = u + 1.5 if arrivee > cote else u - 2.5
    xa, xb = sorted((E.x(v), E.x(v + 1)))
    fin = K.L.trigger(xa, E.sol[n] - 4, xb, E.sol[n])
    K.L.light(E.x(u), E.sol[n] - 2, "#ffd98a", 70, 0.1)
    return tresor, fin


def _dedale_tuyaux_grille(K, E, n, u):
    """Une grille qui coupe le compartiment n en deux, à u tuiles du mur. Rend son identifiant."""
    return K.L.door(E.cols(u, u + 1)[0], E.sol[n] - 6, 6)


@type_de_salle(depuis=(ETEINT, 0, ETEINT, ETEINT, ETEINT), tension=1)
def dedale_tuyaux(K, R, v):
    L = K.L
    gain = _portes_en_bascule_gain(K, R, ["cle", "objet"])
    K.fiche(R, recompense=gain)
    E = _dedale_tuyaux_salle(K, R, dehors=4 if v == 4 else 2)
    places = {n: list(p) for n, p in E.places.items()}
    retirer, remplace, etapes = [], [], []
    if v == 4:
        # L'écheveau : quatre bouches dehors, une par compartiment, et le trajet de chacune dessiné au mur du fond.
        liens, t = [(0, n) for n in range(1, 5)], random.randint(1, 4)
        chemins = [[0, t]]
    elif v == 1:
        # Tuyaux muets : deux bouches dehors, rien n'est écrit ; le trésor est à trois tuyaux, au bout d'une branche.
        liens, t, chemin = _dedale_tuyaux_arbre(2, 3)
        chemins = [chemin]
    else:
        # Quatre rôles tirés sur les quatre compartiments. a : où l'on arrive d'abord ; b : le détour ; t : le trésor.
        a, b, t, d = random.sample(range(1, 5), 4)
        u = {n: min(E.places[n]) for n in range(1, 5)}          # la première colonne de chaque compartiment
        cote = {n: random.sample([u[n], u[n] + 6], 2) for n in range(1, 5)}
        if v == 3:
            # Le tuyau condamné : dans a, une grille barre le tuyau du trésor ; son levier est dans b, par l'autre bouche.
            liens = [(0, a), (0, b), (a, t), (b, d)]
            places[a], places[b] = cote[a], cote[b]
            grille = _dedale_tuyaux_grille(K, E, a, u[a] + 4)
            levier = L.lever(E.x(u[b] + 4.5), E.sol[b], grille)
            L.light(E.x(u[b] + 4.5), E.sol[b] - 3, "#ffd98a", 55, 0.08)
            chemins = [[0, b], [b, 0, a, t]]
            etapes = [(levier, E.x(u[b] + 4.5), E.sol[b])]
            retirer, remplace = [grille], [(grille, {"props": {"open": True}})]
        else:
            # Le tuyau tourniquet : la paire marquée (dehors-a) bascule à chaque passage la grille du trésor, ouverte au
            # départ. Par le plus court (dehors, a, t) elle est fermée ; par le détour (dehors, b, a, t) elle est restée ouverte.
            liens = [(0, a), (0, b), (a, b), (a, t), (b, d)]
            places[t] = cote[t]
            grille = L.door(E.cols(u[t] + 4, u[t] + 5)[0], E.sol[t] - 6, 6, open_=True)
            chemins = [[0, b, a, t]]
            retirer = [grille]
    liens = [(min(l), max(l)) for l in liens]
    libre = places[t][-1]                           # le trésor prend la dernière place de son compartiment
    tuyaux = {l: _dedale_tuyaux_lien(K, E, *l, places) for l in liens}
    if v == 4:
        # Chaque trajet file à l'étage de son compartiment : aucun trait ne descend à travers un autre compartiment
        # (le générateur refuse d'ailleurs un trésor sous un trait).
        rangs = {0: random.sample([R.F - 5, R.F - 3], 2), 1: random.sample([R.F - 12, R.F - 10], 2)}   # jamais deux traits collés
        for l in liens:
            _dedale_tuyaux_trace(K, E, list(tuyaux[l].values()), rangs[l[1] > 2])
    if v == 5:
        for i, xm, ym, _ in tuyaux[0, a].values():
            L.event(i, "activate", [{"type": "toggle", "target": grille}], once=False)
            L.light(xm, ym - 1.5, "#c08bff", 45, 0.25)       # violet : une grille fermée luit déjà orange
    tresor, fin = _dedale_tuyaux_tresor(K, R, E, t, gain, libre, tuyaux[min(chemins[-1][-2:]), max(chemins[-1][-2:])][t][3])
    K.reussie(R, fin, "enter", retirer=retirer)
    L.sign(E.x(E.larg - 1.5), R.F, _DEDALE_TUYAUX_TEXTES[v])

    def bouche(m, n):
        return tuyaux[min(m, n), max(m, n)][m][1:3]
    for p in K.passages(R):
        K.preuve(R, "jusqu'à la première bouche depuis " + p, p, bouche(0, chemins[0][1]))
    for k, chemin in enumerate(chemins):            # de bouche en bouche : debout sur l'une, le solveur entre et ressort
        dernier = k == len(chemins) - 1
        for i in range(1, len(chemin)):
            if i < len(chemin) - 1:
                but, quoi = bouche(chemin[i], chemin[i + 1]), "la bouche suivante"
            elif dernier:
                but, quoi = tresor[0], "le trésor"
            else:
                but, quoi = etapes[k][1:], "le levier"
            K.preuve(R, "trajet %d, tuyau %d : %s" % (k + 1, i, quoi), bouche(chemin[i - 1], chemin[i]), but,
                     remplace=remplace if k else ())
    K.sans(R, [bt[0] for bt in tuyaux[min(chemins[-1][-2:]), max(chemins[-1][-2:])].values()], tresor)
    if v == 3:
        K.sans(R, [levier], tresor)
    K.tiers(R, top_limit=R.F - 16)


_DEDALE_TUYAUX_TEXTES = {
    1: "Des tuyaux tous pareils, et rien d'écrit. Entre, regarde où tu sors, retiens-le : le tuyau d'où tu sors te ramène toujours.",
    3: "Une grille barre le tuyau du trésor. Son levier est dans un autre compartiment : trouve par où l'on y va.",
    4: "Chaque tuyau est dessiné sur le mur du fond. Suis le bon des yeux avant d'entrer : un seul mène au trésor.",
    5: "Les tuyaux à la lueur violette font basculer la grille du trésor à chaque passage. Compte tes passages, ou trouve un chemin qui les évite.",
}


# --------------------------------------------------------------------------------------------------
# La longue mèche : une bombe posée s'allume quand Nova la touche (ou qu'un levier l'allume), éclate au bout de sa mèche,
# brise les murs fissurés de son rayon et blesse qui est resté là. Elle revient après quelques secondes : on recommence
# autant qu'on veut. Le rayon est petit (2 tuiles) pour qu'une bombe n'ouvre que son mur.
_LONGUE_MECHE_RAYON = 32
_LONGUE_MECHE_TEXTES = {
    1: "Allume la première bombe et recule : chacune allume la suivante. Suis les murs qui tombent sans les devancer, puis cours, la porte du fond ne reste pas ouverte.",
    3: "Trois fissures, trois bombes : touche une bombe et écarte-toi. Une seule chambre garde quelque chose : regarde bien avant d'allumer.",
}


def _longue_meche_bombe(K, x, sol, meche):
    return K.L.bomb(x, sol, fuse=meche, radius=_LONGUE_MECHE_RAYON)


@type_de_salle(depuis=(ETEINT, 0, ETEINT, 0, 0), tension=2)
def longue_meche(K, R, v):
    L, F = K.L, R.F
    gain = _portes_en_bascule_gain(K, R, ["objet", "eclats"])
    K.fiche(R, mecanique="sous_plateformes" if v == 3 else "", recompense=gain)

    def bloc(larg, haut):
        cols, x, s = _mur_qui_ment_bloc(K, R, larg, haut)

        def roc(a, b, y0, y1):
            K.objet(L.solid(*cols(a, b)[:1], y0, cols(a, b)[1], y1, K.ROCK))["props"]["grip"] = False
        return cols, x, roc

    def fissure(cols, a, y0, y1):
        return L.cracked_wall(cols(a, a + 2)[0], y0, y1)

    def tresor_en(x, sol):
        return _portes_en_bascule_tresor(K, x, sol, gain, "bombe", n=8 if gain == "eclats" else 2)

    if v == 3:
        # Le bon mur : trois chambres l'une sur l'autre, chacune derrière sa fissure, sa bombe sur une branche devant.
        cols, x, roc = bloc(17, 16)
        bon = random.randrange(3)
        murs, bombes = [], []
        for k in range(3):
            y = F - 5 * k
            roc(0, 8, y - 5, y - 4)
            murs.append(fissure(cols, 6, y - 4, y))
            if k:
                L.oneway(*cols(9, 15), y, K.BRANCH)     # pas à fleur du seuil : une branche qui touche un roc de même hauteur laisse glisser dedans
            bombes.append(_longue_meche_bombe(K, x(9.5), y, 2.0))
        y = F - 5 * bon
        tresor = tresor_en(x(2.5), y)
        L.light(x(3), y - 2, "#ffd98a", 110, 0.12)
        fin = L.trigger(*cols(4, 5)[:1], y - 4, cols(4, 5)[1], y)
        K.reussie(R, fin, "enter", retirer=[murs[bon]])
        L.sign(x(15.5), F, _LONGUE_MECHE_TEXTES[v])
        for p in K.passages(R):
            K.preuve(R, "devant la bonne bombe depuis " + p, p, (x(12.5), y))
        K.preuve(R, "la bombe touchée, le mur tombé, le trésor, sans une blessure", (x(12.5), y), tresor[0], mode="NO_DAMAGE")
        K.sans(R, [bombes[bon]], tresor)
    else:
        # Réaction en chaîne : un couloir bas, trois fissures, trois bombes. La première s'allume au toucher, chacune
        # allume la suivante en éclatant, la dernière ouvre la porte du fond, qui retombe peu après. Dedans, un levier
        # la rouvre : on ne reste jamais enfermé.
        cols, x, roc = bloc(35, 5)
        roc(0, 31, F - 4, F - 3)
        porte = L.door(cols(7, 8)[0], F - 3, 3)
        murs = [fissure(cols, a, F - 3, F) for a in (26, 19, 12)]
        bombes = [_longue_meche_bombe(K, x(u), F, m) for u, m in ((29.5, 1.5), (22.5, 1.0), (15.5, 1.0))]
        for a, b in zip(bombes, bombes[1:]):
            L.event(a, "activate", [{"type": "activate", "target": b}], once=False)
        L.event(bombes[2], "activate", [{"type": "open", "target": porte}], once=False)
        # La course après le dernier éclat : 11,5 tuiles, 1,25 s. Délai = course ÷ 0,7, au demi-pas au-dessus
        # (la marge 0.7 de l'outil de preuve ne resserre pas le délai d'un événement : elle est faite ici, à la main).
        L.event(bombes[2], "activate", [{"type": "close", "target": porte}], once=False, delay=2.0)
        dedans = L.lever(x(5), F, "", one_shot=False)
        L.event(dedans, "activate", [{"type": "open", "target": porte}], once=False)
        tresor = tresor_en(x(2.5), F)
        L.light(x(2.5), F - 2, "#ffd98a", 70, 0.1)
        fin = L.trigger(*cols(5.5, 6.5)[:1], F - 3, cols(5.5, 6.5)[1], F)
        K.reussie(R, fin, "enter", retirer=[porte] + murs, changer={dedans: {"used": True, "oneShot": True}})
        L.sign(x(33.5), F, _LONGUE_MECHE_TEXTES[v])
        for p in K.passages(R):
            K.preuve(R, "devant la première bombe depuis " + p, p, (x(32), F))
        K.preuve(R, "la chaîne allumée, la course jusqu'au trésor, sans une blessure", (x(32), F), tresor[0], mode="NO_DAMAGE")
        K.sans(R, [bombes[0]], tresor)
    K.tiers(R, top_limit=F - 17)


# --------------------------------------------------------------------------------------------------
# Les lueurs perdues : une tour noire contre un mur (une `dark_zone` : dès que Nova y entre, seules les lueurs restent).
# Aucune lampe ne s'allume dans le moteur d'aujourd'hui ; deux choses luisent selon leur état et font ici la lumière :
# une porte FERMÉE (lueur orange, et couchée c'est un plancher) et un rayon qui clignote. Jamais de vide : on retombe au sol.
_LUEURS_PERDUES_TEXTES = {
    1: "Il fait noir là-dedans. Chaque levier allume les prochaines marches : monte de lueur en lueur, le trésor est tout en haut.",
    2: "Il fait noir là-dedans. Là-haut, un rayon s'allume un instant, puis s'éteint longtemps : regarde les branches pendant l'éclair, monte pendant le noir.",
}


def _lueurs_perdues_marches(n, premier, dernier):
    """Les colonnes (depuis le mur) de n marches de 5 tuiles, de bas en haut : jamais l'une au-dessus de l'autre, toujours
    à portée de saut de la précédente ; la première dans `premier`, la dernière dans `dernier`."""
    for _ in range(3000):
        us = [random.randint(*premier)]
        while len(us) < n:
            us.append(us[-1] + random.choice((-1, 1)) * random.randint(3, 6))
        if all(2 <= u <= 18 for u in us) and dernier[0] <= us[-1] <= dernier[1]:
            return us
    raise Impossible("pas de montée à tirer")


@type_de_salle(depuis=(ETEINT, ETEINT, 0, 0, 0), tension=1)
def lueurs_perdues(K, R, v):
    L, F = K.L, R.F
    n = 5 if v == 1 else 3                          # les marches ; au-dessus, la corniche du trésor
    haut = 3 * (n + 1)
    cols, x, s = _mur_qui_ment_bloc(K, R, 27, haut + 6)
    gain = _portes_en_bascule_gain(K, R, ["eclats", "coeur"])   # pas d'objet du sac : le générateur le refuse dans une zone noire
    K.fiche(R, mecanique="sous_plateformes", recompense=gain)

    def roc(a, b, y0, y1):
        K.objet(L.solid(*cols(a, b)[:1], y0, cols(a, b)[1], y1, K.ROCK))["props"]["grip"] = False
    roc(0, 1, F - haut - 5, F)                      # le mur doublé, sans prise : on ne monte que par les marches
    roc(1, 7, F - haut, F - haut + 1)               # la corniche du trésor
    L.dark_zone(*cols(0, 24)[:1], F - haut - 6, cols(0, 24)[1], F, darkness=0.9)
    us = _lueurs_perdues_marches(n, (12, 18), (5, 10))
    tresor = _portes_en_bascule_tresor(K, x(3), F - haut, gain, "cleargent", n=8)
    fin = L.trigger(*cols(5, 6)[:1], F - haut - 3, cols(5, 6)[1], F - haut)
    L.sign(x(25.5), F, _LUEURS_PERDUES_TEXTES[v])
    if v == 1:
        # La traînée : les marches sont des portes couchées, ouvertes (des trous, sans lueur). Chaque levier ferme les
        # suivantes : elles deviennent des planchers, et luisent.
        marches = [L.obj("door", [cols(u, u + 5)[0] * T, (F - 3 * (i + 1)) * T, 5 * T, T], props={"open": True}, rotation=90)
                   for i, u in enumerate(us)]
        # Le dernier levier est à 9 tuiles sous la corniche : sans ses deux marches, un double saut n'y monte pas.
        lots = [marches[0:1], marches[1:3], marches[3:5]]
        places = [(x(22), F), (x(us[0] + 2.5), F - 3), (x(us[2] + 2.5), F - 9)]
        leviers = [L.lever(px, py, ",".join(lot)) for (px, py), lot in zip(places, lots)]
        fermee = {"props": {"open": False}}
        K.reussie(R, fin, "enter", changer={**dict.fromkeys(marches, {"open": False}),
                                            **dict.fromkeys(leviers, {"used": True, "oneShot": True})})
        for p in K.passages(R):
            K.preuve(R, "jusqu'au premier levier depuis " + p, p, leviers[0])
        for k in range(3):
            K.preuve(R, "levier %d tiré, %s" % (k + 1, "le trésor" if k == 2 else "le levier suivant"), places[k],
                     tresor[0] if k == 2 else leviers[k + 1], remplace=[(m, fermee) for lot in lots[:k + 1] for m in lot])
    else:
        # Le balayage : les marches sont des branches, toujours là, invisibles dans le noir. Au-dessus, dans une fente
        # close, un rayon s'allume une demi-seconde toutes les trois secondes : c'est la seule lumière.
        for i, u in enumerate(us):
            L.oneway(*cols(u, u + 5), F - 3 * (i + 1), K.BRANCH)
        roc(1, 26, F - haut - 3, F - haut - 2)      # la fente du rayon : un plafond, un toit, un bout fermé
        roc(1, 26, F - haut - 5, F - haut - 4)
        roc(25, 26, F - haut - 4, F - haut - 3)
        L.laser(x(24.5), F - haut - 3.5, 23, rotation=180 if s > 0 else 0, on=0.5, off=2.5, warn=0.0)
        K.reussie(R, fin, "enter")
        for p in K.passages(R):
            K.preuve(R, "le pied de la tour depuis " + p, p, (x(22), F))
        K.preuve(R, "la montée dans le noir, le trésor", (x(22), F), tresor[0])
    K.tiers(R, top_limit=F - haut - 8)


# --------------------------------------------------------------------------------------------------
# L'eau à la bonne hauteur : une cuve contre un mur, un fond d'eau qu'une marée (`tide`) monte jusqu'au bord. Ni souffle
# ni noyade dans le moteur : on nage sans limite. Le levier est AU FOND de la cuve et sert autant qu'on veut : dedans,
# eau basse, on le tire et l'eau porte jusqu'au bord ; eau haute, on sort à la nage. On n'y reste jamais enfermé.
_EAU_A_REGLER_TEXTES = {
    1: "Le trésor est tout en haut du puits, et rien n'y donne prise. Saute dans la cuve, tire le levier du fond, entre dans le puits par en bas et nage vers le haut.",
}


@type_de_salle(depuis=(ETEINT, 0, 0, 0, 0), tension=1)
def eau_a_regler(K, R, v):
    L, F = K.L, R.F
    cols, x, s = _mur_qui_ment_bloc(K, R, 26, 24)
    gain = _portes_en_bascule_gain(K, R, ["coeur", "eclats"])
    K.fiche(R, mecanique="sous_plateformes", recompense=gain)

    def roc(a, b, y0, y1):
        K.objet(L.solid(*cols(a, b)[:1], y0, cols(a, b)[1], y1, K.ROCK))["props"]["grip"] = False
    # Un puits d'ascenseur dans la cuve : sa paroi descend jusqu'à trois tuiles du fond, on n'y entre que par en bas, et
    # la corniche du trésor est à 17 tuiles du fond, sous un toit (Dash et Triple saut réunis n'y montent pas : seule l'eau).
    bord, corniche = F - 20, F - 17
    roc(0, 1, F - 23, F)                            # le mur doublé, sans prise
    roc(14, 16, bord, F)                            # la paroi de la cuve : on n'y entre que par le bord
    roc(1, 9, bord - 1, bord)                       # le toit du puits
    roc(8, 9, bord, F - 3)                          # sa paroi, ouverte en bas
    roc(1, 5, corniche, corniche + 1)               # la corniche
    eau = L.liquid(*cols(1, 14), F - 1, F, "water")
    maree = L.obj("tide", [cols(1, 14)[0] * T, (F - 2) * T, 13 * T, T], "gameplay", {"liquid": eau, "rise": 19 * T, "speed": 64})
    levier = L.lever(x(11), F, maree, one_shot=False)
    L.light(x(11), F - 3, "#7fd4ff", 60, 0.1)
    for i in range(5):                              # les branches jusqu'au bord, dehors
        L.oneway(*cols(*((16, 21), (19, 24))[i % 2]), F - 4 * (i + 1), K.BRANCH)
    tresor = _portes_en_bascule_tresor(K, x(3), corniche, gain, n=8)
    L.light(x(3), corniche - 2, "#ffd98a", 70, 0.1)
    fin = L.trigger(*cols(4, 5)[:1], corniche - 3, cols(4, 5)[1], corniche)
    K.reussie(R, fin, "enter", changer={maree: {"up": True}})   # l'eau reste haute : on y revient à la nage
    L.sign(x(24.5), F, _EAU_A_REGLER_TEXTES[v])
    haute = [(maree, {"props": {"up": True}})]
    for p in K.passages(R):
        K.preuve(R, "le bord de la cuve depuis " + p, p, (x(15), bord))
    K.preuve(R, "du bord au levier du fond, eau basse", (x(15), bord), levier)
    K.preuve(R, "du fond au trésor, eau haute", (x(11), F), tresor[0], remplace=haute)
    K.preuve(R, "du trésor à la sortie, eau haute", (x(3), corniche), (x(18), F), remplace=haute)
    K.preuve(R, "du trésor au levier, eau basse", (x(3), corniche), levier)
    K.tiers(R, top_limit=F - 26)


# ============================================================================== Parcours des Conduits
# Écrits et prouvés pour les Conduits, encore éteints (ETEINT) : la livraison de la région leur donnera son numéro.
def _conduits_lisse(K, x0, y0, x1, y1):
    """Une paroi sans prise : on ne la grimpe pas, on n'y prend pas appui."""
    i = K.L.solid(x0, y0, x1, y1, K.ROCK)
    K.objet(i)["props"]["grip"] = False
    return i


def _conduits_vent(K, x0, y0, x1, y1, vers, force):
    """Un courant d'air sur ce rectangle, s'il n'est pas vide ; `vers` : left, right, up ou down."""
    if x1 > x0 and y1 > y0:
        return K.L.current(x0, y0, x1, y1, vers, force)


def _conduits_degage(K, R, x0, y0, x1, y1):
    """Rien ne doit se trouver là (une branche d'escalier, un appui voisin) : sinon le type renonce ; la place est prise."""
    x0, x1 = max(x0, R.X0), min(x1, R.x1)
    if x1 > x0:
        if not R.free(x0, y0, x1, y1):
            raise K.Impossible("un appui voisin donnerait le trésor sans le vent")
        R.take(x0, y0, x1, y1)


@type_de_salle(depuis=(ETEINT, 0, 0, ETEINT, ETEINT), tension=2)
def contre_courant(K, R, v):
    """Un vent qui fait partie du terrain : on le remonte, on le subit ou on s'en sert, d'abri en abri.
    1 Le vent de côté : une cheminée à gravir ; à chaque étage le vent change de côté et déporte le saut, qu'il faut viser à
      côté. 4 Le vent d'en haut : des terrasses trop hautes pour un saut écrasé par le vent ; on prend sa hauteur sous l'auvent
      le plus proche de la marche, puis on sort dans le vent. 5 Dos au vent : la niche est hors de portée quand on passe dessous ;
      on remonte le vent jusqu'à l'abri du fond, on se retourne et l'on se jette avec lui.
    (2, Les colonnes d'air, et 3, Le delta, ne sont pas écrites.)"""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, T = K.L, R.F, K.T
    W, haut = {1: (24, 31), 4: (42, 25), 5: (42, 30)}[v]
    col, s = _parcours_bande(K, R, W, F - haut)
    if v != 1:  # au bord de la bande, ni escalier ni branche d'où sauter par-dessus le vent
        _conduits_degage(K, R, *col(W, W + 6), F - haut, F - 3)
    gain = _parcours_fiche(K, R, ("eclats", "objet") if v != 5 else ("eclats",), mecanique="")
    mid = lambda u0, u1: sum(col(u0, u1)) / 2
    lisse = lambda u0, y0, u1, y1: _conduits_lisse(K, col(u0, u1)[0], y0, col(u0, u1)[1], y1)
    vers_mur, vers_salle = ("left", "right") if s > 0 else ("right", "left")
    vent = lambda u0, y0, u1, y1, vers, force: _conduits_vent(K, col(u0, u1)[0], y0, col(u0, u1)[1], y1, vers, force)
    if v == 1:
        # La cheminée : close, sans prise, une entrée au pied du côté de la salle. Dedans, un étage tous les cinq rangs.
        lisse(0, F - 30, 1, F)
        lisse(17, F - 30, 18, F - 4)
        lisse(0, F - 31, 18, F - 30)
        etages = 4
        yh = F - 5 * etages - 4  # la tablette du trésor
        while True:  # le vent change de côté à chaque étage ; on vise un rang contre lui, sur place, ou quatre rangs avec lui
            sens, us, vents = random.choice((-1, 1)), [random.choice((3, 11))], []
            for k in range(1, etages + 1):
                sens = -sens
                vents.append(sens)
                us.append(us[-1] + sens * (4 if k == etages else random.choice((-1, 0, 4))))  # la tablette : toujours avec le vent
            if all(1 <= u <= 13 for u in us[:-1]) and 1 <= us[-1] <= 11:
                break
        places = []
        for k in range(1, etages + 1):
            y, u = F + 1 - 5 * k, us[k - 1]
            L.oneway(*col(u, u + 4), y, K.BRANCH)
            places.append((u, y))
            if k > 1:
                L.shard(mid(u, u + 4), y - 1.5)
            vent(1, y - 5, 17, y - 1.5, vers_salle if vents[k - 1] > 0 else vers_mur, 110)  # il ne touche pas qui se tient sur l'étage
        u = us[-1]
        lisse(u, yh, u + 6, yh + 1)
        tresor = _parcours_tresor(K, R, gain, *col(u, u + 6), yh)
        L.light(mid(2, 16), F - 2, "#9fe8ff", 70, 0.2)
        depart = (mid(14, 16), F)
        texte = ("Dans cette cheminée, le vent change de côté à chaque étage et déporte ton saut. "
                 "Regarde d'où il souffle avant de sauter, et vise à côté.")
        K.preuve(R, "la cheminée, du pied au trésor", depart, tresor[0])
        for k in (1, 2):  # une course longue : le solveur la trouve aussi par étages
            K.preuve(R, "la cheminée, de l'étage %d au trésor" % (k + 1), (mid(places[k][0], places[k][0] + 4), places[k][1]), tresor[0])
        signe, entree = mid(19, 21), depart
    elif v == 4:
        # Trois terrasses sans prise de quatre rangs chacune ; le vent pèse partout, sauf sous les auvents.
        marches = [31, 21, 11]  # la colonne de chaque marche, en s'éloignant de la salle
        sols = [F, F - 4, F - 8, F - 12]
        for k, r in enumerate(marches):
            lisse(0, sols[k + 1], r, sols[k])
        abris = []
        for k, r in enumerate(marches):  # le bon auvent touche presque la marche ; l'autre est trop loin : le vent rabat avant
            abris += [(r + 1, r + 4, sols[k] - 8), (r + 6, r + 9, sols[k] - 8)]
        abris.append((3, 9, sols[3] - 6))  # et un dernier, sur le trésor
        for a, b, y in abris:
            lisse(a, y, b, y + 1)
            L.light(mid(a, b), y + 2, "#9fe8ff", 46, 0.2)
        bornes = [W] + marches + [0]
        for k in range(4):  # le vent, colonne par colonne : jusqu'au sol, ou jusqu'au toit de l'auvent
            a, b = bornes[k + 1], bornes[k]
            coupes = sorted([(x0, x1, y) for x0, x1, y in abris if a <= x0 and x1 <= b])
            u = a
            for x0, x1, y in coupes:
                vent(u, F - 25, x0, sols[k], "down", 120)
                vent(x0, F - 25, x1, y, "down", 120)
                u = x1
            vent(u, F - 25, b, sols[k], "down", 120)
        tresor = _parcours_tresor(K, R, gain, *col(2, 10), sols[3])
        depart = (mid(W - 2, W), F)
        texte = ("Ici le vent tombe d'en haut et écrase tes sauts. Sous un auvent, il ne souffle pas : prends ta hauteur "
                 "sous celui qui touche presque la marche, puis sors dans le vent.")
        K.preuve(R, "les trois marches, d'auvent en auvent", depart, tresor[0])
        signe, entree = mid(W - 2, W), depart
    else:
        # Le vent vient du mur. En bas on le remonte, d'abri en abri ; en haut il porte le saut de l'abri du fond à la niche.
        ya, yn = F - 14, F - 13
        _parcours_montee(K, R, *col(1, 7), ya, prise=True)
        L.oneway(*col(1, 8), ya, K.BRANCH)
        _parcours_corniche(K, R, *col(27, 34), yn, prise=True)
        tresor = _parcours_tresor(K, R, gain, *col(27, 34), yn)
        # Dix-neuf rangs de vide : le double saut n'y suffit pas (13 rangs) ; avec le vent, on arrive de haut.
        vent(8, F - 30, 27, F - 8, vers_salle, 160)
        coupe = [(18, 21), (35, 38)]  # les abris du bas : un coupe-vent de deux rangs, trois colonnes de calme derrière lui
        u = 9
        for a, b in coupe:
            vent(u, F - 7, a - 1, F, vers_salle, 100)
            L.solid(col(a - 1, a)[0], F - 2, col(a - 1, a)[1], F, K.ROCK)
            L.light(mid(a, b), F - 3, "#9fe8ff", 46, 0.2)
            u = b
        vent(u, F - 7, W - 4, F, vers_salle, 100)  # l'entrée et le panneau restent au calme
        depart, abri = (mid(W - 4, W - 2), F), (mid(3, 6), ya)
        texte = ("Le vent vient du fond. Remonte-le d'abri en abri, grimpe au calme contre le mur, puis retourne-toi : "
                 "saute dos au vent, il te portera jusqu'à la niche.")
        K.preuve(R, "remonter le vent jusqu'à l'abri du fond", depart, abri)
        K.preuve(R, "le saut dos au vent, de l'abri à la niche", abri, tresor[0])
        signe, entree = mid(W - 2, W), depart
    L.sign(signe, F, texte)
    K.calme(R, signe - 2, F - 4, signe + 2, F)
    K.tiers(R, top_limit=F - (8 if v == 1 else 3))
    for p in K.passages(R):
        K.preuve(R, "l'entrée depuis " + p, p, entree)


@type_de_salle(depuis=(ETEINT, ETEINT), tension=2)
def piste_elan(K, R, v):
    """Prendre son élan sur un accélérateur et le garder jusqu'au grand saut : rien ne poursuit, on court pour aller loin.
    1 Contre les tapis : deux conduits bas mènent à l'accélérateur, chacun sur un tapis ; l'un porte, l'autre ramène. Puis le saut
      lancé par-dessus la cuvette. 2 Le tremplin à étages : trois corniches en face ; plus on garde de vitesse en l'air, plus
      haut on arrive.
    (3, La descente glissante, 4, La croûte trop mince, et 5, Le ricochet, ne sont pas écrites.)"""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, T = K.L, R.F, K.T
    vide = 16 if v == 1 else 17      # la cuvette : plus large que le double saut (13 rangs) ; le Dash, lui, peut la passer
    W, yt = vide + (26 if v == 1 else 23), F - 13
    col, s = _parcours_bande(K, R, W, F - 27)
    gain = _parcours_fiche(K, R, ("eclats",), mecanique="")
    mid = lambda u0, u1: sum(col(u0, u1)) / 2
    bord = 8 + vide                  # le bout de la piste
    vers_mur = "left" if s > 0 else "right"
    _conduits_lisse(K, col(0, 1)[0], F - 27, col(0, 1)[1], F)  # le mur d'en face : on n'y grimpe pas
    L.oneway(*col(bord, W - 6), yt, K.BRANCH)
    L.boost(*col(bord, bord + 5), yt, vers_mur, 700)
    _parcours_montee(K, R, *col(W - 6, W), yt - (4 if v == 1 else 0), prise=True)
    L.oneway(*col(W - 7, W), yt, K.BRANCH)
    depart = (mid(W - 5, W - 2), yt)
    if v == 1:
        # Deux conduits bas de plafond jusqu'à l'accélérateur, chacun sur un tapis qu'on ne peut pas sauter : l'un porte,
        # l'autre court plus vite que Nova et la ramène à l'entrée.
        L.oneway(*col(bord + 6, W), yt - 4, K.BRANCH)
        porte = random.choice((0, 1))
        for k, y in enumerate((yt, yt - 4)):
            L.conveyor(*col(bord + 7, W - 7), y, (-1 if s > 0 else 1) * (110 if k == porte else -260))
            _conduits_lisse(K, col(bord + 7, W - 7)[0], y - 2.5, col(bord + 7, W - 7)[1], y - 1.5)
        _parcours_corniche(K, R, *col(1, 8), yt, prise=True)
        tresor = _parcours_tresor(K, R, gain, *col(1, 8), yt)
        texte = ("Deux conduits mènent à l'accélérateur, chacun sur un tapis : regarde leur sens, l'un te porte, l'autre te ramène. "
                 "Puis cours sur l'accélérateur et saute au bout de la piste.")
        K.preuve(R, "le saut lancé par-dessus la cuvette", depart, tresor[0])
    else:
        # En face, trois corniches. La basse se prend du sol ; la moyenne demande l'élan ; la haute, l'élan gardé en l'air.
        L.oneway(*col(1, 8), F - 3, K.BRANCH)
        L.shards_line(col(1, 8)[0] + 2, F - 4.5, col(1, 8)[1] - 2, F - 4.5, 2)
        ym, yh = yt + 2, yt - 5
        L.oneway(*col(1, 8), ym, K.BRANCH)
        moyenne = [L.shard(mid(2, 4), ym - 1.5), L.shard(mid(6, 8), ym - 1.5)]
        L.oneway(*col(1, 8), yh, K.BRANCH)
        tresor = _parcours_tresor(K, R, gain, *col(1, 8), yh)
        texte = ("Trois corniches en face. Cours sur l'accélérateur et saute au bout : plus tu gardes de vitesse, plus haut "
                 "tu arrives. En l'air, lâche la direction : la tenir te freine.")
        K.preuve(R, "le saut lancé jusqu'à la corniche moyenne", depart, moyenne[0])
        K.preuve(R, "l'élan gardé jusqu'à la corniche haute", depart, tresor[0])
    L.sign(mid(W - 9, W - 7), F, texte)
    K.calme(R, col(W - 10, W - 6)[0], F - 4, col(W - 10, W - 6)[1], F)
    K.tiers(R, top_limit=F - 8)
    for p in K.passages(R):
        K.preuve(R, "le départ de la piste depuis " + p, p, depart)


# ------------------------------------------------------------------------------ le parcours de la Boule (éteint : ETEINT)
# Les parcours (docs/LEVEL_FORMAT.md « Les parcours », docs/OUTREMONDE.md « Les parcours de la Boule ») : une piste au sol
# qui enchaîne un turbo, un looping qui demande plus que la pointe de la Boule, un tremplin incliné par-dessus une haie, un
# second turbo et un battant (om_battant) que seule une Boule lancée pousse ; la récompense derrière. Sa géométrie est jouée
# par tests/test_parcours.cpp (« a course of the Boule ») : la Boule passe, Nova bute au battant, la Boule sans ses turbos
# lâche l'anneau. Le solveur des preuves ne joue que Nova : il prouve l'accès au départ ; la niche est « forme_seule ».


@type_de_salle(depuis=(ETEINT,), tension=2)
def parcours_boule(K, R, v):
    """En Boule, enchaîner turbo, looping, tremplin incliné et turbo pour pousser le battant au bout de la piste.
    1 La piste droite : turbo, looping (vitesse_min 330), tremplin à 30° par-dessus une haie de 3 tuiles, turbo, battant,
      la niche du trésor contre le mur.
    (2, Le quart de pipe, 3, Les rebonds en zigzag, 4, Le looping double, et 5, La piste à l'envers, ne sont pas écrites.)"""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, T = K.L, R.F, K.T
    W = 58
    col, s = _parcours_bande(K, R, W, F - 12)
    gain = _parcours_fiche(K, R, ("eclats", "objet"), mecanique="")
    x = lambda u0, u1: col(u0, u1)[0]
    vers_mur = "left" if s > 0 else "right"
    # La niche du trésor contre le mur, fermée par le battant (un mur pour Nova et son Dash).
    (a0, a1), (h0, h1) = col(0, 9), col(20, 23)
    L.solid(a0, F - 5, a1, F - 4, K.ROCK)
    L.obj("om_battant", [x(8, 9) * T, (F - 4) * T, T, 4 * T])
    tresor = _parcours_tresor(K, R, gain, *col(1, 7), F)
    # Le second turbo : la vitesse qui pousse le battant (240 px/s au moins).
    L.boost(*col(10, 15), F, vers_mur, 600)
    # La haie, et le tremplin qui la fait franchir (incliné vers le mur, son bas au ras du sol).
    L.solid(h0, F - 3, h1, F, K.ROCK)
    L.obj("bounce_slope", [x(26, 31) * T, F * T - 28, 5 * T, 16], props={"angle": -30 if s > 0 else 30, "restitution": 0.9, "min": 60, "max": 900})
    # Le looping : il demande 330 px/s, plus que la pointe de la Boule (300) ; le premier turbo les lui donne.
    L.obj("om_gouttiere", [x(32, 44) * T, (F - 7) * T, 12 * T, 7 * T], props={"style": "looping", "vitesse_min": 330})
    L.boost(*col(46, 52), F, vers_mur, 700)
    depart = (sum(col(54, 56)) / 2, F)
    L.sign(sum(col(53, 55)) / 2, F, "En Boule, roule vers le mur sans lâcher la direction : le turbo te lance dans le looping, le "
           "tremplin par-dessus la haie, le second turbo pousse le battant.")
    c0, c1 = col(0, W)
    K.calme(R, c0, F - 12, c1, F)
    K.tiers(R, top_limit=F - 13)
    for p in K.passages(R):
        K.preuve(R, "le départ de la piste depuis " + p, p, depart)
    # La niche n'est qu'à la Boule : comme les recoins des formes, l'accès de outremonde_preuve.py la laisse de côté, et
    # tests/test_parcours.cpp (« a course of the Boule ») joue cette piste : la Boule y entre, Nova bute au battant.
    R.fiche["forme_seule"] = [{"forme": "boule", "rect": [a0 * T, (F - 4) * T, (a1 - a0) * T, 4 * T]}]

# ------------------------------------------------------------------------------ les grandes salles et l'étal (éteints : 99)
# Rien d'ici n'entre dans le tirage pondéré : `grand_repere` et `antre_du_gardien` sont « unique » (poids 0), et `etal` attend sa
# livraison (ETEINT : la session qui livre le monde y met son numéro).


@type_de_salle(depuis=(ETEINT, ETEINT), tension=0)
def etal(K, R, v):
    """Lumen tient boutique loin du Seuil : un `om_marchand` de la boutique « epicerie », qui ne vend que les objets du
    catalogue. 1 : l'étal fixe, à deux passages au plus d'une balise. 2 : le marchand assiégé — il s'est barricadé, et sa grille
    se relève quand les créatures qui rôdent devant sont battues. (3, 4 et 5 attendent le moteur : voir la section 9.)"""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, T = K.L, R.F, K.T
    P = list(K.passages(R))
    if v == 1:
        if not any(n in K.balises for n in K.proches(R.id, 2)):
            raise K.Impossible("trop loin d'une balise")
        xs = K.floor_spots(R, 14)
        if not xs:
            raise K.Impossible("pas de place pour l'étal")
        x = random.choice(xs)
        K.fiche(R, recompense="aucune")
        R.take(x, F - 7, x + 14, F)
        L.obj("om_marchand", [(x + 5) * T, F * T - 72, 96, 72], props={"boutique": "epicerie"})
        L.sign(x + 2, F, "Lumen vend aussi ici : mêmes articles qu'au Seuil, au même tarif. Les éclats sont la monnaie.")
        K.calme(R, x, F - 7, x + 14, F)
        for dx in (1, 8, 13):
            L.light(x + dx, F - 5, "#ffd98a", 110, 0.08)
        K.tiers(R)
        for p in P:
            K.preuve(R, "l'étal depuis " + p, p, (x + 8, F))
    else:
        h = 6
        xd, x0, x1, s = constellation_loge(K, R, w=11, h=h, devant=4)
        K.fiche(R, recompense="aucune")
        porte = L.door(xd, F - h, h)
        xe = x0 + 1 if s > 0 else x0 + 4  # l'étal, au fond : 6 tuiles, loin de la grille
        L.obj("om_marchand", [xe * T, F * T - 72, 96, 72], props={"boutique": "epicerie"})
        fin = L.trigger(*((xd - 3, F - h, xd - 1) if s > 0 else (xd + 2, F - h, xd + 4)), F)
        L.light(xe + 3, F - 4, "#ffd98a", 100, 0.1)
        # Les assiégeants : deux ou trois créatures du pays, au sol, devant la grille.
        xs = [x + 2 for x in K.floor_spots(R, 4) if 7 <= s * (x + 2 - xd) <= 34]
        rodeurs = []
        for x in random.sample(xs, len(xs)):
            if len(rodeurs) < 3 and all(abs(x - o) >= 8 for o, i in rodeurs):
                n = len(L.data["objects"])
                K.foe(R, K.enemy_kind(R.id), x, F, 3)
                rodeurs += [(x, o["id"]) for o in L.data["objects"][n:] if o["type"] == "enemy"]
                R.take(x - 4, F - 4, x + 4, F)
        if len(rodeurs) < 2:
            raise K.Impossible("pas de place pour les assiégeants")
        betes = [i for x, i in rodeurs]
        circuit = L.circuit(xd + 0.5, F - h - 3, porte, need=len(betes))  # ses lampes : les créatures battues
        for i in betes:
            L.event(i, "killed", [{"type": "activate", "target": circuit, "params": {"by": i}}])
        L.sign(xd + 2.5 * s + 0.5, F, "Lumen s'est barricadé. Sa grille se relèvera quand les créatures qui rôdent ici seront battues.")
        K.reussie(R, fin, "enter", retirer=[porte])
        K.tiers(R)
        # La preuve met les rôdeurs dans une arène qui tient la grille : le solveur doit les battre pour entrer.
        loin = max(abs(x - xd) for x, i in rodeurs) + 5
        zone = [(xd + 3 if s > 0 else xd - loin) * T, (F - 8) * T, (loin - 3) * T, 8 * T]
        arene = {"type": "combat_zone", "rect": zone, "props": {"doors": porte, "waves": ",".join(betes), "lockCamera": False, "music": ""}}
        for p in P:
            K.preuve(R, "battre les rôdeurs, puis l'étal, depuis " + p, p, fin, mode="NO_DEATH", remplace=[(circuit, arene)])
        K.sans(R, betes, [fin])


def grand_repere_tronc(K, R, x0, w, haut, cote, branche):
    """L'arbre creux : un tronc de `w` tuiles (parois de 2), ouvert des deux côtés à la racine, des nœuds en quinconce
    dedans, un nid sous la cime. `cote` (+1 ou -1) : le côté de la maîtresse branche, creuse elle aussi, longue de
    `branche` tuiles. Rend la place du levier, la colonne de la grille, le fond de la branche, et le sol du nid."""
    L, F = K.L, R.F
    x1, nid, cime = x0 + w, F - haut + 6, F - haut
    bx0, bx1 = (x1, x1 + branche) if cote > 0 else (x0 - branche, x0)

    def bois(a, y0, b, y1):
        return L.solid(a, y0, b, y1, K.ROCK)
    paroi = x1 - 2 if cote > 0 else x0  # la paroi du côté de la branche s'arrête au nid : là s'ouvre la branche
    loin = x0 if cote > 0 else x1 - 2
    bois(loin, cime, loin + 2, F - 4)  # les deux parois, sur leurs arches de racine (4 tuiles de haut)
    bois(paroi, nid, paroi + 2, F - 4)
    bois(x0 - 1, cime - 1, x1 + 1, cime)  # la cime
    # Les nœuds : une marche tous les 4 rangs, d'un côté puis de l'autre ; le plus haut est du côté opposé à la branche.
    rangs = list(range(F - 5, nid + 3, -4))
    for i, y in enumerate(reversed(rangs)):
        gauche = (i % 2 == 0) == (cote > 0)
        bois(*((x0 + 2, y, x0 + 5, y + 1) if gauche else (x1 - 5, y, x1 - 2, y + 1)))
    # Le nid : un plancher qui laisse 3 tuiles pour monter, du côté opposé à la branche.
    bois(*((x0 + 5, nid, x1 - 2, nid + 1) if cote > 0 else (x0 + 2, nid, x1 - 5, nid + 1)))
    # La maîtresse branche : un boyau de 5 de haut, qui part du nid ; une grille la ferme.
    bois(bx0, cime, bx1, cime + 1)
    bois(bx0, nid, bx1, nid + 1)
    bois(*((bx1 - 1, cime + 1, bx1, nid) if cote > 0 else (bx0, cime + 1, bx0 + 1, nid)))
    R.take(min(x0, bx0) - 1, cime - 2, max(x1, bx1) + 1, F)
    levier = x0 + w / 2 + cote * 0.5
    fond = bx1 - 3.5 if cote > 0 else bx0 + 3.5
    return levier, paroi, fond, nid


@type_de_salle(depuis=(1,), tension=2)
def grand_repere(K, R, v):
    """Le grand repère des Racines : l'arbre creux. On passe sous ses racines, on le grimpe de l'intérieur de nœud en
    nœud ; au nid, un levier le réveille : ses lanternes s'allument du pied à la cime et sa maîtresse branche s'ouvre.
    Une case : la branche est une niche. Deux cases de large : c'est une galerie, et le trésor est au bout.
    Fréquence « unique » : essayé avant le tirage là où aucun autre n’est à moins de REPERE passages (2.200)."""
    if R.cases not in ((1, 1), (2, 1)):
        raise K.Impossible("une ou deux cases de large")
    L, F = K.L, R.F
    large = R.cases[0] == 2
    w, haut, branche = 13, 30, 22 if large else 6
    cote = random.choice((1, -1))
    places = [x for x in range(R.X0 + 8 + (branche if cote < 0 else 0), R.x1 - w - 8 - (branche if cote > 0 else 0))
              if R.free(x - 4 - (branche if cote < 0 else 0), F - haut - 3, x + w + 4 + (branche if cote > 0 else 0), F)]
    if not places:
        raise K.Impossible("pas de place pour l'arbre")
    milieu = (R.X0 + R.x1 - w) / 2 - cote * branche / 2
    x0 = min(places, key=lambda x: abs(x - milieu) + random.random())
    K.fiche(R, recompense="objet")
    xl, paroi, fond, nid = grand_repere_tronc(K, R, x0, w, haut, cote, branche)
    porte = L.door(paroi + (0 if cote > 0 else 1), nid - 5, 5)
    # Les lanternes du tronc : des lampes de circuit, dehors, du pied à la cime, du côté sans branche ; le levier les allume.
    lampes = [L.circuit(x0 + (-0.5 if cote > 0 else w + 0.5), F - 6 - 4 * i, "", need=1) for i in range(6)]
    levier = L.lever(xl, nid, ",".join([porte] + lampes))
    K.reussie(R, levier, "activate", retirer=[porte], changer={levier: {"used": True, "oneShot": True}})
    tresor = [L.obj("om_objet", [(fond + dx) * K.T - 12, nid * K.T - 30, 24, 24], props={"objet": "etoile", "n": 1}) for dx in (0,)]
    if large:  # le fil de la branche, jusqu'à trois tuiles du trésor
        L.shards_line(paroi + 1 + 4 * cote, nid - 1.5, fond - 3 * cote, nid - 1.5, 7)
    L.shards_line(x0 + w / 2, F - 6, x0 + w / 2, nid + 3, 6)  # le fil du tronc : on lève les yeux en passant dessous
    L.sign(x0 - 3 if cote > 0 else x0 + w + 3, F, "L'arbre creux. Passe sous ses racines et grimpe-le de l'intérieur : là-haut, un levier le réveille.")
    L.light(x0 + w / 2, nid - 3, "#ffd98a", 150, 0.12)
    L.light(x0 + w / 2, F - 3, "#7cf0a8", 110, 0.1)
    K.calme(R, x0 - 2, F - haut - 2, x0 + w + 2, F)
    K.tiers(R)
    pied = (x0 + w / 2, F)
    for p in K.passages(R):
        K.preuve(R, "sous les racines depuis " + p, p, pied)
    K.preuve(R, "grimper le tronc jusqu'au levier", pied, levier)
    K.preuve(R, "le levier, puis le bout de la branche", pied, tresor[0], etapes=[levier], mode="HUNDRED_PERCENT")
    K.sans(R, [levier], tresor)


ANTRE_GARDIENS = {"conduits": "ver_conduits"}  # l'antre des Racines est livré à part (room_antre, dans outremonde.py)


@type_de_salle(depuis=(ETEINT,), tension=3)
def antre_du_gardien(K, R, v):
    """L'antre du gardien, variante 1 : l'arène fermée. Aux Conduits, celle du Ver des conduits (boîte 120 × 44) : 60 tuiles
    sur 16, pour sa tarière (charge de 16 tuiles), sa purge (un rayon de 19 tuiles qui balaie vers le haut) et ses soupapes
    (trois colonnes qui sortent du sol jusqu'à 39 tuiles) ; quatre passerelles pour quitter le sol, aucune au-dessus de lui.
    Jamais tiré (fréquence « unique »). Sans `combat=True` au registre : l'antre livré compte déjà dans les fiches."""
    gardien = ANTRE_GARDIENS.get(K.region(R.id))
    if not gardien:
        raise K.Impossible("pas de gardien écrit pour cette région (l'antre des Racines est livré à part)")
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F = K.L, R.F
    P = list(K.passages(R))
    cotes = {p[0] for p in P}
    if len(P) != 1 or not cotes & {"O", "E"}:
        raise K.Impossible("un antre n'a qu'une porte, à l'ouest ou à l'est")
    ouest = "O" in cotes
    aw, ah = 60, 16
    if R.x1 - R.X0 < aw + 4:
        raise K.Impossible("pas de place pour l'arène")
    ax0 = R.X0 if ouest else R.x1 - aw
    ax1 = ax0 + aw
    K.fiche(R, recompense="coeur", ferme=True)
    if ax0 > R.X0:
        L.solid(R.X0, R.Y0, ax0, F, K.ROCK, deco=False)
    if ax1 < R.x1:
        L.solid(ax1, R.Y0, R.x1, F, K.ROCK, deco=False)
    L.solid(ax0, R.Y0, ax1, F - ah, K.ROCK)
    pres, fond = (ax0, ax1) if ouest else (ax1, ax0)
    s = 1 if ouest else -1
    porte = L.door(pres - (2 if ouest else 0), F - K.DOOR_H, K.DOOR_H, open_=True)
    for u, y in ((10, 5), (22, 9), (34, 5), (46, 9)):  # les passerelles : hors du sol quand les soupapes s'annoncent
        L.oneway(pres + s * u - 3, pres + s * u + 3, F - y, K.BRANCH)
    ver = L.enemy(gardien, fond - s * 18, F, patrol_tiles=8, face_left=ouest, dormant=True, boss=True)
    # La loge du cœur, au fond : sa grille ne se lève qu'avec l'arène, quand le gardien est vaincu.
    xg = fond - s * 7 - (1 if s > 0 else 0)
    L.solid(xg, F - ah, xg + 1, F - K.DOOR_H, K.ROCK)
    grille = L.door(xg, F - K.DOOR_H, K.DOOR_H)
    arene = L.combat(ax0 + 2, F - ah, ax1 - 2, F, doors=porte + "," + grille, waves=ver, lock=False, music="music/mycelia_boss.ogg")
    K.objet(arene)["props"]["announce"] = False
    L.camzone(ax0, F - ah - 2, ax1, F + 2, "clamp", 0.9)
    R.view = None
    L.solid(fond - s * 4 - 2, F - 2, fond - s * 4 + 2, F, "ruin_stone")
    coeur = L.heart(fond - s * 4, F - 4)
    K.objet(coeur)["props"]["hidden"] = True  # au gardien de le donner
    L.orb("health_orb", pres + s * 5, F - 1.5)
    L.event(ver, "bossDefeated", [{"type": "spawn", "target": coeur}, {"type": "hint", "params": {
        "text": "Le Ver des conduits se love et ne bouge plus. Le cœur de cristal qu'il gardait est à toi.", "duration": 4.0}}])
    for i in range(5):
        L.light(ax0 + 6 + i * 12, F - ah + 3, "#cfe0ff", 120, 0.2)
    R.take(R.X0, R.Y0, R.x1, F)
    K.reussie(R, ver, "bossDefeated", retirer=[arene, grille], changer={coeur: {"hidden": False}})
    for p in P:
        K.preuve(R, "vaincre le Ver, puis la loge du cœur, depuis " + p, p, (fond - s * 4, F - 2), mode="NO_DEATH")
    K.sans(R, [ver], [coeur])  # sans gardien à vaincre, la grille de la loge ne se lève jamais


# Les types de Combat qui suivent, écrits et prouvés, portent la livraison ETEINT : aucun tirage ne les prend avant que la
# livraison qui les allume n'y mette son numéro.

# ----------------------------------------------------------------------------------------------------------- Tenir bon
# Une salle close posée au sol, hors des passages. Tirer le levier fait tomber la grille et lance le compte : trois
# grilles en enfilade gardent l'alcôve et s'ouvrent l'une après l'autre (un tiers du compte chacune) : c'est le compte
# qu'on voit ; le levier à chrono le fait entendre. Rien à vaincre : il faut durer.
# Écrites : 1 (la peau de chagrin) et 3 (la pluie de rayons). Laissées : 2 (le poste de garde) et 4 (encore un peu) :
# rien n'annule un événement en attente ; 5 (la bête épargnée) : rien ne relève une créature tombée.

def tenir_bon_salle(K, R, large, haut, duree, paliers=3):
    """Les murs (`large` tuiles dedans, les quatre du fond pour l'alcôve et sa porte), le levier à deux pas de la grille,
    la fin gardée. Rend un sac de repères ; E.u(a, b) : de a à b tuiles depuis l'entrée."""
    import types
    L, F = K.L, R.F
    w = large + 2
    xs = [x for x in range(R.X0 + 1, R.x1 - w) if R.free(x, F - haut - 5, x + w, F)]
    if not xs:
        raise K.Impossible("pas de place pour la salle close")
    x0 = random.choice(xs)
    K.fiche(R, recompense="eclats", ferme=True)
    R.take(x0, F - haut - 5, x0 + w, F)
    K.calme(R, x0, F - haut - 5, x0 + w, F)
    s = random.choice((1, -1))  # 1 : l'entrée à gauche
    x1, A, top = x0 + w, F, F - haut
    xe, xf = (x0, x1 - 1) if s > 0 else (x1 - 1, x0)
    xa = xf - 4 * s
    xp = xa - 2 * (paliers - 1) * s  # la première grille du sas : une grille tous les deux pas, la dernière garde l'alcôve
    ar = (xe + 1, xp) if s > 0 else (xp + 1, xe)
    E = types.SimpleNamespace(x0=x0, x1=x1, A=A, top=top, s=s, ar=ar, duree=duree,
                              u=lambda a, b=None: (ar[0] + a if s > 0 else ar[1] - a) if b is None else ((ar[0] + a, ar[0] + b) if s > 0 else (ar[1] - b, ar[1] - a)))
    L.solid(x0, top - 1, x1, top, K.ROCK)
    L.solid(xe, top, xe + 1, A - 4, K.ROCK)
    for k in range(paliers):
        L.solid(xp + 2 * k * s, top, xp + 2 * k * s + 1, A - 4, K.ROCK)
    L.solid(xf, top, xf + 1, A, K.ROCK)
    E.grille = L.door(xe, A - 4, 4, open_=True)
    E.portes = [L.door(xp + 2 * k * s, A - 4, 4) for k in range(paliers)]  # le compte : elles s'ouvrent l'une après l'autre
    alc = (xa + 1, xf) if s > 0 else (xf + 1, xa)
    n = len(L.data["objects"])
    L.shards_line(alc[0] + 0.7, A - 2.6, alc[1] - 0.7, A - 2.6, 3)
    L.shards_line(alc[0] + 0.7, A - 1.0, alc[1] - 0.7, A - 1.0, 3)
    E.eclats = [o["id"] for o in L.data["objects"][n:]]
    L.light(sum(alc) / 2, A - 2, "#ffd98a", 50, 0.1)
    E.levier = L.timed_lever(E.u(1) + 0.5, A, "", duration=duree)  # son compte s'entend ; les portes suivent par événement
    L.event(E.levier, "activate", [{"type": "close", "target": E.grille}], once=True)
    # (tout par des retards, rien par « deactivate » : le solveur suit les retards, pas le minuteur du levier)
    E.apres = lambda t, actions: L.event(E.levier, "activate", actions, once=True, delay=t)
    E.fin = lambda actions: E.apres(duree, actions)
    # Chaque grille est la cible d'un circuit, qu'un retard allume : le solveur ne tient pour ouvrable qu'une porte visée
    # par un circuit ou un levier (une porte ouverte par un événement seul est un mur pour lui).
    E.circuits = [L.circuit(E.x0 + 4 + 6 * k, top - 4, [porte], need=1) for k, porte in enumerate(E.portes)]
    # De l'alcôve vers l'arène : la grille du côté de l'arène s'ouvre la dernière, le sas n'est jamais un abri.
    for k, c in enumerate(reversed(E.circuits), 1):
        E.apres(duree * k / paliers, [{"type": "open", "target": c, "params": {"by": E.levier}}])
    E.fin([{"type": "open", "target": E.grille}])
    L.light(E.u(1) + 0.5, A - 3, "#7cf0a8", 50, 0.1)
    L.sign(E.u(3) + 0.5, A, "Ce levier ferme la salle. Trois grilles gardent l'alcôve : elles s'ouvrent l'une après l'autre, la plus proche de toi en dernier.")
    K.reussie(R, E.levier, "deactivate", retirer=[E.grille, *E.portes, *E.circuits], changer={E.levier: {"used": True, "oneShot": True}})
    return E


def tenir_bon_preuves(K, R, E, eveil=()):
    """Depuis chaque passage : le levier, le compte entier, puis l'alcôve. Et la salle sans son levier ne donne rien.
    Le solveur ne suit pas le minuteur d'un levier à chrono (son état restauré n'est pas son état rejoué) : dans la preuve,
    le levier est un levier simple ; les événements, les retards et les dangers sont ceux de la salle."""
    for p in K.passages(R):
        K.preuve(R, "tenir depuis %s : le levier, le compte, puis l'alcôve" % p, p, E.eclats[0], etapes=[E.levier], mode="HUNDRED_PERCENT",
                 remplace=[(E.levier, {"props": {"duration": 0, "oneShot": True}}), *eveil])
    K.sans(R, [E.levier], E.eclats)


@type_de_salle(depuis=(ETEINT, 0, ETEINT), tension=3, combat=True)
def tenir_bon(K, R, v):
    """Le levier ferme la salle et lance un compte : survivre jusqu'au bout."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    {1: tenir_bon_chagrin, 3: tenir_bon_rayons}[v](K, R)
    K.tiers(R, top_limit=R.F - 16)


def tenir_bon_chagrin(K, R):
    """1. La peau de chagrin : vingt secondes. Le magma couvre le sol dès le levier ; cinq dalles au-dessus, qui tombent
    une à une, du levier vers le fond : il n'en reste qu'une à la fin, et une volante pour gêner."""
    L = K.L
    E = tenir_bon_salle(K, R, 30, 9, 20.0)
    A = E.A
    # Une tuile de roche à chaque bout, au pied des grilles : le magma est tenu de ses deux côtés (aucun liquide ne vole :
    # une porte n'est pas un bord, tests/test_liquid_containment.cpp).
    L.solid(E.ar[0], A - 1, E.ar[0] + 1, A, K.ROCK)
    L.solid(E.ar[1] - 1, A - 1, E.ar[1], A, K.ROCK)
    magma = L.obj("damage_zone", [(E.ar[0] + 1) * T, (A - 1) * T, (E.ar[1] - E.ar[0] - 2) * T, T], "gameplay",
                  {"style": "magma", "damage": 1, "interval": 0.8, "active": False, "rise": 1.0, "fall": 0.6, "bounce": True})
    dalles = [L.obj("crumble_platform", [min(E.u(3 + 4 * i, 6 + 4 * i)) * T, (A - 3 - i % 2) * T, 3 * T, T], "gameplay",
                    {"delay": 1.0, "respawn": 0.0, "onEvent": True}) for i in range(5)]
    L.event(E.levier, "activate", [{"type": "hint", "params": {"text": "Tiens bon vingt secondes : le sol va brûler, et les dalles tombent une à une, en partant du levier.", "duration": 4.0}}], once=True)
    L.event(E.levier, "activate", [{"type": "enable", "target": magma}], once=True, delay=1.5)
    ordre = dalles  # du levier vers le fond : un ordre qu'on lit, la dernière reste
    for k, d in enumerate(ordre[:4]):
        L.event(E.levier, "activate", [{"type": "break", "target": d}], once=True, delay=5.0 + 3.5 * k)
    E.fin([{"type": "disable", "target": magma}])
    volantes = [L.enemy(K.enemy_kind(R.id, flying=True), E.u(8 + 8 * i) + 0.5, A - 6, patrol_tiles=3, dormant=True)
                for i in range(2 if K.depth[R.id] > 7 else 1)]
    L.event(E.levier, "activate", [{"type": "spawn", "target": ",".join(volantes)}])
    # Le solveur ne rejoue pas une course où un événement réveille une créature : debout d'avance pour la preuve.
    tenir_bon_preuves(K, R, E, [(e, {"props": {"dormant": False}}) for e in volantes])


def tenir_bon_rayons(K, R):
    """3. La pluie de rayons : seize secondes, aucune créature. Un rayon au ras du sol et un autre à hauteur des branches
    alternent ; puis des rayons tombent du plafond, l'un après l'autre, sur les branches."""
    L = K.L
    E = tenir_bon_salle(K, R, 30, 8, 16.0)
    A, n = E.A, E.ar[1] - E.ar[0]
    cote = min(E.ar) if E.s < 0 else max(E.ar)  # les émetteurs au mur du fond de l'arène, tournés vers l'entrée
    sens = 180 if E.s > 0 else 0
    # D'un mur à l'autre : le levier n'est pas un abri. Chaque rayon s'allume éteint (sa phase commence après son temps
    # allumé) et prévient ; celui du bas et celui du haut alternent : sur une branche, puis au sol. Celui du haut passe
    # une demi-tuile au-dessus des branches : s'y accroupir n'y change rien.
    bas = L.laser(cote - (0.5 if E.s > 0 else -0.5), A - 0.5, n - 0.5, rotation=sens, on=1.6, off=2.4, warn=0.8, phase=1.6, active=False)
    haut = L.laser(cote - (0.5 if E.s > 0 else -0.5), A - 2.5, n - 0.5, rotation=sens, on=1.6, off=2.4, warn=0.8, phase=2.6, active=False)
    branches = [E.u(5, 8), E.u(11, 14), E.u(17, 20)]
    for a, b in branches:
        L.oneway(a, b, A - 2, K.BRANCH)
    pluie = [L.laser((a + b) / 2, E.top + 0.5, E.A - E.top - 2.6, rotation=90, on=1.2, off=2.8, warn=0.8, phase=1.2 + 0.8 * i, active=False)
             for i, (a, b) in enumerate(branches)]
    L.event(E.levier, "activate", [{"type": "close", "target": bas},
                                   {"type": "hint", "params": {"text": "Tiens bon seize secondes : les rayons s'allument l'un après l'autre.", "duration": 4.0}}], once=True)
    for k, r in enumerate([haut, *random.sample(pluie, 3)]):
        L.event(E.levier, "activate", [{"type": "close", "target": r}], once=True, delay=3.0 + 3.0 * k)
    E.fin([{"type": "open", "target": ",".join([bas, haut, *pluie])}])
    tenir_bon_preuves(K, R, E)


# --------------------------------------------------------------------------------------------------------- Pas un bruit
# Un couloir clos contre un mur : le trésor au fond derrière une grille OUVERTE, des dalles sur le sol, la garde en vue
# dans ses cages du plafond (éveillée et enfermée : un dormeur serait invisible, EnemyAttacks.cpp:795). Une dalle enfoncée
# brise la cloche (un bloc fissuré, qui ne sonne qu'une fois) : la grille tombe, les cages s'ouvrent. La garde vaincue,
# un circuit rouvre : l'erreur coûte, elle ne bloque pas. Seule Nova (ou une caisse) enfonce une dalle, pas une créature.
# Écrites : 5 (les dalles endormies, la première du type : règle 9), 1 (le plafond), 2 (l'alarme utile). Laissées : 3 (le
# colis) et 4 (le duel sur la pointe des pieds : une gardienne insensible aux tirs, à construire).

def pas_un_bruit_couloir(K, R, gardes=2, etage=False):
    """Le couloir (26 tuiles sur 11), le trésor et sa grille, la cloche, les cages près de l'entrée, le circuit de la
    garde. Rend un sac : E.m(u, u1) (de u à u1 tuiles depuis le mur du fond), E.sonne (ce qu'une dalle vise), etc."""
    import types
    L, F, w, h = K.L, R.F, 26, 11
    xd, a, b, s = K.alcove(R, w=w, h=h, devant=4, haut=h)
    gain = butin_piege_fiche(K, R, ["cle", "objet"])

    def m(u0, u1=None):
        if u1 is None:
            return a + u0 if s > 0 else b - u0
        return (a + u0, a + u1) if s > 0 else (b - u1, b - u0)
    E = types.SimpleNamespace(m=m, F=F, w=w, h=h, s=s, a=a, b=b, xd=xd, gain=gain)
    E.butin = butin_piege_tresor(K, m(1.5), F, gain)
    g0, g1 = m(4, 5)
    if etage:  # une seconde alcôve sur le trésor : sa porte, de F - 8 à F - 5, dans le même mur
        L.solid(g0, F - h, g1, F - 8, K.ROCK)
        L.solid(g0, F - 5, g1, F - 4, K.ROCK)
        E.porte = L.door(g0, F - 8, 3)
    else:
        L.solid(g0, F - h, g1, F - 4, K.ROCK)
    E.grille = L.door(g0, F - 4, 4, open_=True)
    E.troupe, E.trappes = [], []
    for i in range(gardes):
        u = w - 5 - 5 * i  # la cage : 3 colonnes de u à u + 3 sous le plafond, une paroi de chaque côté
        c0, c1 = m(u, u + 3)
        for p in ((u - 2, u), (u + 3, u + 5)):  # deux tuiles et sans prise : la lame n'y passe pas, on ne s'y accroche pas
            K.objet(L.solid(m(*p)[0], F - h, m(*p)[1], F - 7, K.ROCK))["props"]["grip"] = False
        E.troupe.append(L.enemy(random.choice(("bogue", "souchard") if K.depth[R.id] > 7 else ("bogue", "radicelle")),
                                (c0 + c1) / 2, F - 9, patrol_tiles=1))
        # Le plancher de la cage : une grille couchée, deux tuiles d'épaisseur (la lame en traverse une), que la première
        # dalle enfoncée ouvre pour de bon. Une porte, pas une dalle friable : le contrôle sait ainsi la garde atteignable.
        E.trappes.append(L.obj("door", [c0 * T, (F - 9) * T, 3 * T, 2 * T], props={"open": False}, rotation=90))
        L.light((c0 + c1) / 2, F - 6.5, "#ff8fb1", 50, 0.15)
    E.circuit = butin_piege_lampes(K, sum(m(6, 9)) / 2, F - h + 1.5, E.troupe, [E.grille])
    # La cloche : toutes les dalles la visent ; « open » la brise, une seule fois, et c'est elle qui donne l'alarme.
    E.cloche = L.cracked_wall(m(10, 12)[0], F - h, F - h + 1, 2)
    E.sonne = E.cloche
    L.event(E.cloche, "break", [{"type": "close", "target": E.grille},
                                {"type": "hint", "params": {"text": "Tu as fait du bruit : la grille tombe, la garde descend !", "duration": 4.0}}])
    E.dalles = []
    return E


def pas_un_bruit_dalle(K, E, u):
    """Une dalle vive de deux tuiles, de u à u + 2."""
    E.dalles.append(K.L.pressure_plate(E.m(u, u + 2)[0], E.F, E.sonne, w_tiles=2))
    K.L.event(E.dalles[-1], "pressed", [{"type": "open", "target": ",".join(E.trappes)}])


def pas_un_bruit_muette(K, E, u):
    """Une dalle endormie : plus de dalle du tout, des fleurs ont poussé à sa place ; une lueur verte la montre."""
    x0, x1 = E.m(u, u + 2)
    K.L.decor("glow_flowers", (x0 + x1) / 2, E.F, "bg_decor")
    K.L.light((x0 + x1) / 2, E.F - 1, "#7cf0a8", 26, 0.05)


def pas_un_bruit_fin(K, R, E, retirer=None):
    """La fin gardée et les preuves : le trésor sans un bruit depuis chaque passage (la garde ôtée : une dalle enfoncée
    fermerait la grille pour de bon), le retour, et l'alarme sonnée (la garde tombée, vaincue dans une arène de preuve)."""
    L, F = K.L, E.F
    K.reussie(R, E.butin, "collected", retirer=retirer or [E.grille, E.circuit, E.cloche, *E.trappes, *E.troupe, *E.dalles])
    P = list(K.passages(R))
    muets = [(e, {"type": "decor"}) for e in E.troupe]
    for p in P:
        K.preuve(R, "le trésor sans un bruit depuis " + p, p, E.butin, remplace=muets)
    K.preuve(R, "ressortir sans un bruit", (E.m(1.5), F), P[0], remplace=muets)
    lampe = L.light(sum(E.m(10, 11)) / 2, F - 3, "#ffd98a", 40, 0.1)
    x0, x1 = sorted((E.m(6), E.m(E.w)))
    K.preuve(R, "l'alarme sonnée : vaincre la garde, puis le trésor", (E.m(E.w - 12), F), E.butin, mode="NO_DEATH",
             remplace=[(E.grille, {"props": {"open": False}}), *[(t, {"type": "decor"}) for t in E.trappes], *[(d, {"type": "decor"}) for d in E.dalles],
                       butin_piege_arene(K, lampe, x0, F - E.h, x1, F, [], E.troupe)])


@type_de_salle(depuis=(ETEINT, ETEINT, 0, 0, ETEINT), tension=2, combat=True)
def pas_un_bruit(K, R, v):
    """Traverser sans toucher une dalle : le combat est la punition."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    {1: pas_un_bruit_plafond, 2: pas_un_bruit_alarme, 5: pas_un_bruit_endormies}[v](K, R)
    K.tiers(R, top_limit=R.F - 18)


def pas_un_bruit_endormies(K, R):
    """5. Les dalles endormies : le sol en est couvert. Là où des fleurs ont poussé, plus rien ne sonne : on saute de l'une à
    l'autre. La première, seule sur le seuil, le montre sans risque."""
    L = K.L
    E = pas_un_bruit_couloir(K, R)
    u, vives = 6, 0  # du trésor vers l'entrée : une endormie, puis une ou deux vives (deux ou quatre tuiles à sauter)
    while u + 2 <= E.w - 4:
        if vives == 0:
            pas_un_bruit_muette(K, E, u)
            vives = random.choice((1, 2, 2))
        else:
            pas_un_bruit_dalle(K, E, u)
            vives -= 1
        u += 2
    pas_un_bruit_muette(K, E, E.w - 2)  # le seuil : rien de vif autour d'elle
    L.sign(E.xd + 2.5 * E.s, E.F, "Pose le pied où les fleurs ont poussé : là, plus rien ne sonne. Une dalle enfoncée ferme la grille et lâche la garde.")
    K.calme(R, E.xd + 0.5 * E.s - 2, E.F - 4, E.xd + 4.5 * E.s + 2, E.F)
    pas_un_bruit_fin(K, R, E)


def pas_un_bruit_plafond(K, R):
    """1. Le plafond : tout le sol est piégé ; on traverse par le haut, de branche en branche."""
    L = K.L
    E = pas_un_bruit_couloir(K, R)
    for u in range(6, E.w - 3, 2):
        pas_un_bruit_dalle(K, E, u)
    u = E.w - 6
    while u - 3 >= 6:  # des branches de trois tuiles, quatre au-dessus du sol, deux ou trois tuiles de vide entre elles
        L.oneway(*E.m(u - 3, u), E.F - 4, K.BRANCH)
        u -= 3 + random.choice((2, 3))
    L.sign(E.xd + 2.5 * E.s, E.F, "Tout le sol sonne. Passe par les branches, sans poser le pied en bas.")
    K.calme(R, E.xd + 0.5 * E.s - 2, E.F - 4, E.xd + 4.5 * E.s + 2, E.F)
    pas_un_bruit_fin(K, R, E)


def pas_un_bruit_alarme(K, R):
    """2. L'alarme utile : trois dalles faciles à enjamber, et une seconde alcôve, au-dessus du trésor, que seule la garde
    vaincue ouvre : on peut sonner exprès."""
    L, F = K.L, R.F
    E = pas_un_bruit_couloir(K, R, etage=True)
    porte = E.porte
    for u in random.sample((8, 11, 14, 17), 3):
        pas_un_bruit_dalle(K, E, u)
    # La seconde alcôve : sur le trésor, derrière une porte que le circuit de la garde ouvre avec la grille.
    L.solid(E.m(0, 4)[0], F - 5, E.m(0, 4)[1], F - 4, K.ROCK)
    K.objet(E.circuit)["props"]["targets"] = "%s, %s" % (E.grille, porte)
    L.oneway(*E.m(5, 8), F - 5, K.BRANCH)
    n = len(L.data["objects"])
    L.shards_line(E.m(0, 4)[0] + 0.7, F - 6, E.m(0, 4)[1] - 0.7, F - 6, 4)
    eclats = [o["id"] for o in L.data["objects"][n:]]
    L.light(sum(E.m(0, 4)) / 2, F - 6.5, "#ffd98a", 40, 0.1)
    L.sign(E.xd + 2.5 * E.s, E.F, "Trois dalles gardent le trésor du bas. Celui du haut ne s'ouvre qu'à qui a vaincu la garde : à toi de choisir.")
    K.calme(R, E.xd + 0.5 * E.s - 2, E.F - 4, E.xd + 4.5 * E.s + 2, E.F)
    # Le trésor du bas pris, seule sa grille s'en va : la garde, les dalles et l'alcôve du haut restent à gagner.
    pas_un_bruit_fin(K, R, E, retirer=[E.grille])
    K.preuve(R, "la garde vaincue : l'alcôve du haut", (E.m(10), F), eclats[0],
             remplace=[(porte, {"props": {"open": True}}), *[(e, {"type": "decor"}) for e in E.troupe], *[(d, {"type": "decor"}) for d in E.dalles]])
    K.sans(R, E.troupe, eclats)


# ------------------------------------------------------------------------------- La tête de la meute, et le champion
# PRÉPARÉES, pas allumées : les créatures du bestiaire (chef de meute, champions) ne sont pas livrées. En attendant, des
# remplaçantes tiennent leur place (MEUTE_CHEF, CHAMPION) : changer ces deux tables suffira, les salles ne bougent pas.
# La meute : une arène dont l'unique vague est le chef, au fond sur sa corniche ; la meute, éveillée, ne compte pas : la
# sortie ne dépend que de lui. Le champion : seul dans son arène, deux branches pour lui passer dans le dos ; sans
# `boss` (une créature « boss » est aujourd'hui le gardien d'une région : son nom gardé, le test des antres).
MEUTE_CHEF = {"racines": "baliveau", "conduits": "avaloir"}  # le chef de meute de chaque région (Conduits : un remplaçant)
CHAMPION = {"racines": "ecorce", "conduits": "vanne_mere",  # un champion par région (2.248 : La Vanne-Mère aux Conduits)
            "lacs": "torpille_noire"}  # 2.248 : les Lacs (leur arène : outremonde_lacs_boss.py)
# 2.211 : cinq boss aux Racines (le gardien et quatre champions) : les variantes 2 à 4 sont trois autres bêtes, chacune sa récompense.
# (bête, largeur et hauteur de l'arène, récompense : un pouvoir ou "coeur", le réceptacle avec une clé d'argent)
# 2.248 : par région (bête, largeur, hauteur, récompense, vole-t-elle, branche haute au milieu) ; une région sans entrée n'en a pas.
CHAMPIONS = {"racines": {2: ("eperviere", 28, 18, "charge_shot", True, False), 3: ("deracine", 26, 15, "shield", False, False),
                         4: ("haute_voile", 30, 18, "coeur", True, True)},
             # 2.248 : Le Chaudronnier, La Murène de cuivre (elle vole), L'Étouffoir (il vole) ; un cœur et une clé d'argent chacun
             "conduits": {2: ("chaudronnier", 26, 18, "coeur", False, False), 3: ("murene_cuivre", 30, 18, "coeur", True, False),
                          4: ("etouffoir", 30, 18, "coeur", True, True)},
             # 2.248 : les trois autres champions des Lacs, chacun dans son arène des Lacs (outremonde_lacs_boss.SALLES)
             "lacs": {2: ("crabe_meule", 28, 16, "coeur", False, False), 3: ("meduse_cloche", 30, 18, "cle", True, True),
                      4: ("brochet_lame", 30, 16, "coeur", True, False)}}
# 1er janvier : les Sables creux à dix boss (tools/contentgen/outremonde_sables_boss.py) ; leurs arènes sont posées par le module de
# la région (outremonde_sables.BOSS), qui bâtit ces deux types dans les salles qu'il choisit.
CHAMPION["sables"] = "bousier"
CHAMPIONS["sables"] = {2: ("scolopendre", 28, 14, "coeur", False, False), 3: ("charognard", 30, 18, "coeur", True, True),
                       4: ("ceraste", 28, 14, "coeur", False, False)}
TABLETTE = {"charge_shot": "Le Tir chargé : maintiens Attaque, puis relâche pour un tir qui perce.",
            "shield": "Le Bouclier : tiens-le face aux tirs, il les arrête et les renvoie."}
CHAMPION_AVANT = {"racines": "aubier"}  # 2.201 : rencontré avant lui (sa fiche) : il apprend le dos faible que le champion reprend
# 2.201 : les rôles de la deuxième vague des Racines (tools/assetgen/characters/atelier_outremonde/racines_roles/fiches)
MEUTE_NID = {"racines": "couvain"}  # une source qui fait naître des volants
MEUTE_JUMEAUX = {"racines": "greffon"}  # deux liés (linkGroup) : l'un relève l'autre
MEUTE_TOTEM = {"racines": ("volubile", "tuteur")}  # protégées, et celui qui les tient (totem)
FUYARD = {"racines": "cupule"}  # une craintive qui ne se bat pas


def meute_salle(K, R, large, haut, recompense, ferme=True, ouverte=False):
    """Une salle close posée au sol : `large` tuiles dedans, dont les quatre du fond sont l'alcôve et sa porte. Rend un
    sac : E.u(a, b) (de a à b tuiles depuis l'entrée), E.A (le sol), E.top, E.grille, E.porte, E.alc (l'alcôve).
    `ferme` faux (2.201) : l'entrée n'a pas de grille, on peut ressortir ; seule l'alcôve attend la fin (E.grille : None).
    `ouverte` (2.226, les champions) : ni toit, ni murs, ni grille ; seule l'alcôve est close, son toit une tuile au-dessus de
    sa porte. Les tirages restent ceux de la salle close : la bête et sa récompense gardent leur place (la sauvegarde)."""
    import types
    L, F, w = K.L, R.F, large + 2
    xs = [x for x in range(R.X0 + 1, R.x1 - w) if R.free(x, F - haut - 4, x + w, F)]
    if not xs:
        raise K.Impossible("pas de place pour l'arène")
    x0 = random.choice(xs)
    E = types.SimpleNamespace(gain=butin_piege_fiche(K, R, recompense, ferme=ferme))
    R.take(x0, F - haut - 4, x0 + w, F)
    K.calme(R, x0, F - haut - 4, x0 + w, F)
    s = random.choice((1, -1))  # 1 : l'entrée à gauche
    x1, top = x0 + w, F - haut
    xe, xf = (x0, x1 - 1) if s > 0 else (x1 - 1, x0)
    xa = xf - 4 * s
    ar = (xe + 1, xa) if s > 0 else (xa + 1, xe)
    E.__dict__.update(x0=x0, x1=x1, A=F, top=top, s=s, ar=ar, n=ar[1] - ar[0], alc=(xa + 1, xf) if s > 0 else (xf + 1, xa),
                      u=lambda a, b=None: (ar[0] + a if s > 0 else ar[1] - a) if b is None else ((ar[0] + a, ar[0] + b) if s > 0 else (ar[1] - b, ar[1] - a)))
    if ouverte:  # la salle reste libre pour ses branches : seule l'alcôve est réservée
        R.taken.remove((x0, F - haut - 4, x0 + w, F))
        R.take(min(xa, xf) - 1, F - 7, max(xa, xf) + 2, F)
        L.solid(min(xa, xf), F - 5, max(xa, xf) + 1, F - 4, K.ROCK)
        L.solid(xf, F - 4, xf + 1, F, K.ROCK)
        E.grille, E.porte = None, L.door(xa, F - 4, 4)
        L.light(sum(E.alc) / 2, F - 6.5, "#ff8fb1", 50, 0.15)
        return E
    L.solid(x0, top - 1, x1, top, K.ROCK)
    L.solid(xe, top, xe + 1, F - 4, K.ROCK)
    L.solid(xa, top, xa + 1, F - 4, K.ROCK)
    L.solid(xf, top, xf + 1, F, K.ROCK)
    E.grille, E.porte = L.door(xe, F - 4, 4, open_=True) if ferme else None, L.door(xa, F - 4, 4)
    L.light(xe + 0.5, F - 5.5, "#ff8fb1", 50, 0.15)
    return E


def meute_fin(K, R, E, cible, autres, butin, quoi):
    """L'arène (sa seule vague : la cible), la fin gardée, les preuves."""
    L = K.L
    portes = [p for p in (E.grille, E.porte) if p]
    zone = L.combat(min(E.u(2), E.u(E.n)), E.top, max(E.u(2), E.u(E.n)), R.F, doors=",".join(portes), waves=cible, lock=False)
    K.objet(zone)["props"]["announce"] = False  # « Éliminez tous les ennemis » mentirait : un seul compte
    K.reussie(R, zone, "cleared", retirer=[zone, *portes, *autres])
    P = list(K.passages(R))
    for p in P:
        K.preuve(R, "%s depuis %s, puis l'alcôve" % (quoi, p), p, butin, mode="NO_DEATH")
    K.preuve(R, "%s vaincu, ressortir" % quoi, butin, P[0],
             remplace=[(zone, {"type": "decor"}), *[(p, {"props": {"open": True}}) for p in portes],
                       *[(e, {"type": "decor"}) for e in autres]])
    return zone


@type_de_salle(depuis=(2, 2, 2, 2), tension=3, combat=True)
def meute(K, R, v):
    """Un groupe tient tant qu'une cible précise tient debout : on la repère, puis on perce jusqu'à elle."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    (meute_chef, meute_nid, meute_jumeaux, meute_totem)[v - 1](K, R)
    K.tiers(R, top_limit=R.F - 18)


def meute_chef(K, R):
    """1. Le chef en retrait : la meute tient le sol, le chef sa corniche au fond ; des branches passent par-dessus la
    mêlée. Lui seul ferme la salle : tombé, tout s'ouvre."""
    L = K.L
    E = meute_salle(K, R, 30, 10, ["eclats"])
    A = E.A
    c0, c1 = E.u(E.n - 7, E.n - 2)  # la corniche du chef : cinq tuiles, trois au-dessus du sol, deux tuiles avant la porte
    L.solid(c0, A - 3, c1, A, K.ROCK)
    chef = L.enemy(MEUTE_CHEF[K.region(R.id)], (c0 + c1) / 2, A - 3, patrol_tiles=1, dormant=True)
    L.light((c0 + c1) / 2, A - 6, "#ff8fb1", 60, 0.2)
    troupe = [L.enemy(K.enemy_kind(R.id, flying=False), E.u(u) + 0.5, A, patrol_tiles=2) for u in random.sample((6, 8, 10, 12, 14, 16), 4)]
    for a, b in ((5, 9), (12, 16)):  # par-dessus la mêlée : quatre tuiles au-dessus du sol
        L.oneway(*E.u(a, b), A - 4, K.BRANCH)
    n = len(L.data["objects"])
    L.shards_line(E.alc[0] + 0.7, A - 2.6, E.alc[1] - 0.7, A - 2.6, 3)
    L.shards_line(E.alc[0] + 0.7, A - 1.0, E.alc[1] - 0.7, A - 1.0, 3)
    eclats = [o["id"] for o in L.data["objects"][n:]]
    L.light(sum(E.alc) / 2, A - 2, "#ffd98a", 50, 0.1)
    L.sign(E.u(1) + 0.5, A, "Plus loin, une meute tient le sol et son chef la corniche du fond. Lui tombé, tout s'ouvre.")
    zone = meute_fin(K, R, E, chef, troupe, eclats[0], "le chef")
    K.sans(R, [zone], eclats)


def meute_alcove(K, R, E, texte):
    """Les éclats de l'alcôve, sa lampe et l'écriteau de l'entrée : rend les éclats."""
    L, A = K.L, E.A
    n = len(L.data["objects"])
    L.shards_line(E.alc[0] + 0.7, A - 2.6, E.alc[1] - 0.7, A - 2.6, 3)
    L.shards_line(E.alc[0] + 0.7, A - 1.0, E.alc[1] - 0.7, A - 1.0, 3)
    eclats = [o["id"] for o in L.data["objects"][n:]]
    L.light(sum(E.alc) / 2, A - 2, "#ffd98a", 50, 0.1)
    L.sign(E.u(1) + 0.5, A, texte)
    return eclats


def meute_nid(K, R):
    """2. Le nid : au fond, un Couvain relâche des Phyllies, deux par deux, sans fin ; les abattre ne sert à rien. Lui
    seul ouvre l'alcôve. L'arène n'enferme pas : on peut ressortir reprendre son souffle."""
    L = K.L
    E = meute_salle(K, R, 24, 9, ["eclats"], ferme=False)
    # sa fiche : de 12 à 16 tuiles de l'entrée, 3 tuiles de sol et 4 d'air de chaque côté (ses Phyllies naissent à ±28 px)
    nid = L.enemy(MEUTE_NID[K.region(R.id)], E.u(random.choice((13, 14, 15))) + 0.5, E.A, patrol_tiles=0, dormant=True)
    L.light(E.u(14) + 0.5, E.A - 4, "#9be07a", 60, 0.2)
    eclats = meute_alcove(K, R, E, "Au fond, un nid relâche des Phyllies sans fin. Lui seul garde l'alcôve.")
    zone = meute_fin(K, R, E, nid, [], eclats[0], "le nid")
    K.sans(R, [zone], eclats)


def meute_jumeaux(K, R):
    """3. Les jumeaux : deux Greffons liés par un fil de sève ; celui qui tombe se relève tant que l'autre tient debout.
    On les use ensemble et on les achève à quelques secondes d'écart."""
    L = K.L
    E = meute_salle(K, R, 24, 9, ["eclats"], ferme=False)
    a = random.choice((6, 7, 8))
    lien = "greffon_" + R.id  # leur fiche : de 5 à 8 tuiles l'un de l'autre, même sol, le même linkGroup
    paire = [L.enemy(MEUTE_JUMEAUX[K.region(R.id)], E.u(u) + 0.5, E.A, patrol_tiles=2, dormant=True, linkGroup=lien)
             for u in (a, a + random.choice((5, 6, 7)))]
    eclats = meute_alcove(K, R, E, "Deux greffons liés par la sève : celui qui tombe se relève tant que l'autre tient.")
    zone = meute_fin(K, R, E, ",".join(paire), [], eclats[0], "les jumeaux")
    K.sans(R, [zone], eclats)


def meute_totem(K, R):
    """4. Le fil du totem : rien ne blesse les Volubiles tant que leur Tuteur les tient ; son fil vert passe à travers le
    pilier du fond. On saute le pilier, on brise le Tuteur, puis on revient les finir."""
    L = K.L
    E = meute_salle(K, R, 26, 9, ["eclats"], ferme=False)
    A = E.A
    protegee, tuteur = MEUTE_TOTEM[K.region(R.id)]
    p = E.u(E.n - 5)
    L.solid(min(p, p + E.s), A - 3, min(p, p + E.s) + 1, A, K.ROCK)  # le pilier : trois tuiles, on le saute
    tut = L.enemy(tuteur, E.u(E.n - 2) + 0.5, A, patrol_tiles=0, dormant=True)
    L.light(E.u(E.n - 2) + 0.5, A - 3, "#7cf0a8", 60, 0.2)
    bande = [L.enemy(protegee, E.u(u) + 0.5, A, patrol_tiles=2, dormant=True, totem=tut) for u in random.sample((6, 8, 10, 12), 2)]
    eclats = meute_alcove(K, R, E, "Un fil vert protège ces lianes. Suis-le jusqu'à celui qui le tient.")
    zone = meute_fin(K, R, E, ",".join(bande + [tut]), [], eclats[0], "le totem")
    K.sans(R, [zone], eclats)


@type_de_salle(depuis=(2, 12, 12, 12), tension=3, combat=True)
def champion(K, R, v):
    """Une bête au nom et à la barre ; sa chute ouvre l'alcôve. Depuis la 2.226, elle se bat dans toute la salle sous une
    carapace : trois leviers à minuterie, un par tiers de la salle à trois hauteurs, la mettent à nu 30 s chacun (comme
    l'Aïeule-Racine). 1. L'Écorcé : deux branches basses pour lui passer dans le dos, la clé d'argent. 2. L'Épervière
    (2.211) : deux corniches à cinq tuiles ; la tablette du Tir chargé. 3. Le Déraciné : sauter par-dessus sa roulade ; la
    tablette du Bouclier. 4. Haute-Voile : une graine qui ne se pose jamais ; un réceptacle de cœur et une clé d'argent."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    region = K.region(R.id)
    if v > 1 and v not in CHAMPIONS.get(region, {}):
        raise K.Impossible("ces bêtes sont celles des Racines")
    if any(f["type"] == "champion" and f["variante"] == v and K.region(n) == region for n, f in K.fiches(sauf=R.id).items() if n != "antre"):
        raise K.Impossible("une bête par région : elle a déjà son arène")  # 2.201 : une par région ; 2.211 : une par variante
    nom, large, haut, gain, vol, haute = (CHAMPION[region], 26, 15, "cle", False, False) if v == 1 else CHAMPIONS[region][v]
    arene_de_bete(K, R, nom, large, haut, ["coeur" if gain == "coeur" else "tablette" if v > 1 else "cle"], gain,
                  vol=vol, basses=v == 1 or not vol, haute=haute, avant=v == 1)


def arene_de_bete(K, R, nom, large, haut, fiche, gain, vol, basses, haute, avant=False):
    """L'arène d'une bête seule (le champion, 2.201 ; le seigneur des lieux, 2.232) : `vol` la lève de six tuiles, `basses` :
    ses deux branches à trois tuiles (sinon à cinq, plus larges), `haute` : une troisième au milieu, à dix ; `avant` : la
    bête de sa fiche rencontrée devant (CHAMPION_AVANT). Le reste est celui du champion depuis la 2.226 : toute la salle,
    trois leviers à minuterie, l'alcôve et sa récompense `gain`."""
    L = K.L
    region = K.region(R.id)
    E = meute_salle(K, R, large, haut, fiche, ouverte=True)
    A = E.A
    # boss : gardé une fois battu (« gardien_x_y » de la sauvegarde) ; hors d'un antre, il n'ouvre aucun voyage (Voyage.cpp)
    bete = L.enemy(nom, E.u(E.n / 2 + 2), A - (6 if vol else 0), patrol_tiles=5, dormant=True, boss=True)
    K.objet(bete)["props"]["armor"] = True
    if avant:
        # Devant l'entrée de l'ancienne arène, loin du mur et des portes de la salle (7 tuiles) : six tuiles de sol de chaque côté.
        # Les branches d'un escalier au-dessus ne gênent pas (il marche dessous) : seul compte ce qui tient le sol.
        a, b = (R.X0 + 8, E.x0 - 1) if E.s > 0 else (E.x1 + 1, R.x1 - 8)
        sol = [K.T * v for v in (a, R.F - 6, b - a, 6)]
        if CHAMPION_AVANT.get(region) and b - a >= 13 and not any(
                o["type"] not in ("oneway", "decor", "light", "emitter", "shard") and o["rect"][0] < sol[0] + sol[2] and sol[0] < o["rect"][0] + o["rect"][2]
                and o["rect"][1] < sol[1] + sol[3] and sol[1] < o["rect"][1] + o["rect"][3] for o in L.data["objects"]):
            L.enemy(CHAMPION_AVANT[region], (a + b) / 2, A, patrol_tiles=2)
    branches = []
    for a, b in ((5, 8), (E.n - 5, E.n - 2)) if basses else ((5, 9), (E.n - 6, E.n - 2)):
        L.oneway(*E.u(a, b), A - (3 if basses else 5), K.BRANCH)
        branches.append((*E.u(a, b), A - (3 if basses else 5)))
    if haute:
        L.oneway(*E.u(E.n // 2 - 2, E.n // 2 + 2), A - 10, K.BRANCH)
        branches.append((*E.u(E.n // 2 - 2, E.n // 2 + 2), A - 10))
    for a, b, y in branches:  # leur place, comme K.tiers la garde aux siennes
        R.take(a - 2, y - 3, b + 2, y + 1)
    x = sum(E.alc) / 2
    L.light(x, A - 1.5, "#cfe8ff", 70, 0.1)
    if gain == "cle":
        tresors = [L.obj("om_objet", [x * T - 8, A * T - 28, 16, 16], props={"objet": "cleargent", "n": 1})]
    elif gain == "coeur":
        tresors = [L.heart(x - 0.9, A - 1.5), L.obj("om_objet", [(x + 0.9) * T - 8, A * T - 28, 16, 16], props={"objet": "cleargent", "n": 1})]
    else:
        tresors = [L.power(x, A - 1.5, gain, TABLETTE[gain])]
    L.sign(E.u(1) + 0.5, A, "Une bête garde cette salle sous une carapace. Chaque levier la met à nu 30 secondes ; "
                            "elle tombée, l'alcôve s'ouvre.")
    # Toute la salle, comme l'antre de l'Aïeule-Racine : une rangée de branches toutes les 4 tuiles, 18 tuiles de l'une à
    # l'autre, chaque rangée décalée d'une demi-maille ; chaque branche à un double saut d'un appui (le sol, une branche de la
    # bête ou d'une rangée du dessous). Sans hasard : la place de chaque chose tirée avant ne bouge pas.
    for k, y in enumerate(range(R.F - 4, R.Y0 + 7, -4)):
        bx = R.X0 + 2 + (k % 2) * 9
        while bx < R.x1 - 9:
            appui = y >= R.F - 5 or any(0 < yb - y <= 5 and a - 4 <= bx + 7 and bx <= b + 4 for a, b, yb in branches)
            if appui and R.free(bx - 1, y - 3, bx + 8, y + 1):
                L.oneway(bx, bx + 7, y, K.BRANCH)
                R.take(bx - 1, y - 3, bx + 8, y + 1)
                branches.append((bx, bx + 7, y))
                bx += 18
            else:
                bx += 1
    # Un levier par tiers de la salle, sur une branche : bas, haut, à mi-hauteur. Jamais au-dessus de l'alcôve.
    third = (R.x1 - R.X0) / 3
    a0, a1 = min(E.alc) - 1, max(E.alc) + 2
    leviers = []
    for t, ou in ((0, -1), (1, 0), (2, None)):
        dans = sorted((y, x0, x1) for x0, x1, y in branches
                      if R.X0 + t * third <= (x0 + x1) / 2 < R.X0 + (t + 1) * third and not (x0 < a1 and a0 < x1))
        if not dans:  # un tiers sans branche (la salle est pleine ailleurs) : le levier au sol, au milieu de ce tiers
            sol = [x for x in K.floor_spots(R, 2) if R.X0 + t * third <= x + 1 < R.X0 + (t + 1) * third and not (x < a1 and a0 < x + 2)]
            if not sol:
                raise K.Impossible("un tiers de la salle sans place pour son levier")
            dans = [(R.F, sol[len(sol) // 2], sol[len(sol) // 2] + 2)]
        y, x0, x1 = dans[len(dans) // 2] if ou is None else dans[ou]
        leviers.append(L.timed_lever((x0 + x1) / 2, y, bete, duration=30.0))
        K.calme(R, (x0 + x1) / 2 - 1, y - 2, (x0 + x1) / 2 + 1, y)
    zone = L.combat(R.X0, R.Y0, R.x1, R.F, doors=E.porte, waves=bete, lock=False, music="music/mycelia_boss.ogg")
    K.objet(zone)["props"]["announce"] = False  # « Éliminez tous les ennemis » mentirait : un seul compte
    K.reussie(R, zone, "cleared", retirer=[zone, E.porte])
    P = list(K.passages(R))
    nue = [(bete, {"props": {"armor": False}})]  # le solveur ne joue pas les leviers : leur accès est prouvé à part
    for p in P:
        K.preuve(R, "le champion depuis %s, puis l'alcôve" % p, p, tresors[0], mode="NO_DEATH", remplace=nue)
    for i, lv in enumerate(leviers):  # la bête endormie : on prouve la route, pas l'esquive
        K.preuve(R, "le levier %d depuis %s" % (i + 1, P[0]), P[0], lv, remplace=[(zone, {"type": "decor"})])
    K.preuve(R, "le champion vaincu, ressortir", tresors[0], P[0],
             remplace=[(zone, {"type": "decor"}), (E.porte, {"props": {"open": True}})])
    K.sans(R, [zone], tresors)


# 2.232 : cinq boss de plus aux Racines (dix avec le gardien et les quatre champions) : les seigneurs des lieux, chacun dans
# son arène, celle du champion (bête, largeur et hauteur de l'arène, récompense, vole-t-elle). Ils jouent de la cage, du
# puits, de la crue (on attend sur les branches qu'elle redescende), des doubles et du bond.
SEIGNEURS = {"racines": {1: ("ronciere", 28, 16, "coeur", False), 2: ("grand_gui", 30, 18, "cle", True), 3: ("pleure_seve", 30, 18, "coeur", False),
                         4: ("coprin", 28, 16, "cle", False), 5: ("lucane", 30, 16, "coeur", False)},  # 2.248 : par région
             # 2.248 : les cinq des Conduits : l'égout en crue, la presse, la jauge qui passe d'un tuyau à l'autre, la rouille, les meules
             "conduits": {1: ("siphon", 30, 18, "coeur", False), 2: ("grand_piston", 28, 18, "cle", False),
                          3: ("manometre", 28, 16, "coeur", False), 4: ("rongefer", 30, 16, "cle", False),
                          5: ("broyeuse", 30, 16, "coeur", False)},
             # 2.248 : les cinq seigneurs des Lacs (leurs arènes : outremonde_lacs_boss.SALLES)
             "lacs": {1: ("mere_vase", 28, 16, "coeur", False), 2: ("tourbillonneur", 30, 18, "cle", True),
                      3: ("ammonite_reine", 30, 18, "coeur", False), 4: ("geysire", 28, 16, "cle", False),
                      5: ("silure_aveugle", 30, 16, "coeur", False)}}
# La Forge noyée : ses quatre champions et ses cinq seigneurs des lieux (tools/contentgen/outremonde_forge_boss.py). La région
# a son module (outremonde_forge.py, ARENES) : il bâtit leurs arènes avec arene_de_bete, dans ses salles à lui.
CHAMPION["forge"] = "marteleur"
CHAMPIONS["forge"] = {2: ("soufflerie", 30, 18, "coeur", True, True), 3: ("laminoir", 30, 15, "cle", False, False),
                      4: ("crassiere", 30, 16, "coeur", False, False)}
SEIGNEURS["forge"] = {1: ("coulee_mere", 30, 18, "coeur", False), 2: ("tisonnier", 28, 16, "cle", False),
                      3: ("cloche_noyee", 28, 18, "coeur", False), 4: ("creuset_roi", 28, 16, "cle", False),
                      5: ("grue_noyee", 30, 16, "coeur", False)}
SEIGNEURS["sables"] = {1: ("trombe", 30, 18, "cle", True), 2: ("fourmilion", 28, 16, "coeur", False), 3: ("obelisque", 28, 18, "cle", False),
                      4: ("fulgurine", 28, 16, "coeur", False), 5: ("scorpion_ambre", 30, 16, "cle", False)}  # 1er janvier (outremonde_sables.BOSS)
# 1er janvier : l'Archipel des lunes à dix boss (tools/contentgen/outremonde_archipel_boss.py) ; leurs arènes sont posées par le
# module de la région (outremonde_archipel.BOSS), dans les salles qu'il choisit.
CHAMPION["archipel"] = "bouc_meteore"
CHAMPIONS["archipel"] = {2: ("mante_eclipse", 30, 18, "coeur", True, True), 3: ("carapace_lune", 28, 15, "coeur", False, False),
                         4: ("albatros_orbite", 30, 18, "coeur", True, False)}
SEIGNEURS["archipel"] = {1: ("mere_marees", 30, 18, "coeur", False), 2: ("veilleur_eclipse", 30, 18, "cle", True),
                         3: ("grand_cometaire", 30, 16, "coeur", False), 4: ("avaleur_astres", 28, 16, "cle", False),
                         5: ("roi_selenite", 28, 18, "coeur", False)}
# 1er janvier: the regions whose arenas are chosen by their own module's plan (one beast per variant and per region): the
# rules of the draw that count over the whole world (signature, share: rules 3 and 4) do not judge them. A region of its
# own module adds itself here (the Archipel des lunes: from the Sables on, the signatures of the catalogue's arenas are
# all taken twice, and the final pass of the world would refuse every one of its nine arenas).
ARENES_PROPRES = {"conduits", "archipel"}
# 1er janvier : le Ciel des épaves à dix boss (tools/contentgen/outremonde_ciel_boss.py) ; leurs arènes sont posées par le module de
# la région (outremonde_ciel.BOSS), dans les salles qu'il choisit. La Voile-Spectre et l'Albatros volent.
CHAMPION["ciel"] = "figure_proue"
CHAMPIONS["ciel"] = {2: ("voile_spectre", 30, 18, "coeur", True, True), 3: ("cabestan", 28, 15, "coeur", False, False),
                     4: ("sainte_barbe", 30, 16, "coeur", False, False)}
SEIGNEURS["ciel"] = {1: ("timonier", 28, 16, "coeur", False), 2: ("albatros", 30, 18, "cle", True),
                     3: ("noeud_coulant", 28, 16, "coeur", False), 4: ("lanterne_mere", 28, 18, "cle", False),
                     5: ("brise_mats", 30, 16, "coeur", False)}
# 1er janvier : les Jardins à l'envers à dix boss (tools/contentgen/outremonde_jardins_boss.py) ; leurs arènes sont posées par le
# module de la région (outremonde_jardins.BOSS), dans les salles qu'il choisit.
CHAMPION["jardins"] = "mante_orchidee"
CHAMPIONS["jardins"] = {2: ("bourdon_pendu", 30, 18, "coeur", True, True), 3: ("herisson_ronces", 28, 14, "coeur", False, False),
                        4: ("chauve_fleur", 30, 18, "coeur", True, True)}
SEIGNEURS["jardins"] = {1: ("vigne_serpent", 30, 16, "coeur", False), 2: ("saule_envers", 30, 18, "cle", True),
                        3: ("dionee", 28, 16, "coeur", False), 4: ("epouvantail", 28, 18, "cle", False),
                        5: ("mere_chenille", 30, 16, "coeur", False)}
# 1er janvier : les Cavernes de cristal à dix boss (tools/contentgen/outremonde_cristal_boss.py) ; leurs arènes sont posées par
# le module de la région (outremonde_cristal.BOSS), dans les salles qu'il choisit. La Miroitière, le Chandelier et le
# Kaléidoscope volent. Bâtie après les autres régions, ni signature ni part ne comptent ses arènes (ARENES_PROPRES).
ARENES_PROPRES.add("cristal")
CHAMPION["cristal"] = "facetteur"
CHAMPIONS["cristal"] = {2: ("miroitiere", 30, 18, "coeur", True, True), 3: ("geode_mere", 30, 15, "coeur", False, False),
                        4: ("chandelier", 30, 18, "coeur", True, True)}
SEIGNEURS["cristal"] = {1: ("dame_reflets", 28, 16, "coeur", False), 2: ("rayonneur", 28, 16, "cle", False),
                        3: ("plasmere", 30, 18, "coeur", False), 4: ("druse_roi", 30, 16, "cle", False),
                        5: ("kaleidoscope", 30, 18, "coeur", True)}
# 1er janvier : les Galeries de poussière à dix boss (tools/contentgen/outremonde_galeries_boss.py) ; leurs arènes sont posées
# par le module de la région (outremonde_galeries.BOSS), qui bâtit ces deux types dans les salles qu'il choisit.
CHAMPION["galeries"] = "mante_cendre"
CHAMPIONS["galeries"] = {2: ("grande_phalene", 30, 18, "coeur", True, True), 3: ("scutigere", 30, 14, "coeur", False, False),
                         4: ("veuve_suie", 28, 18, "coeur", True, False)}
SEIGNEURS["galeries"] = {1: ("cloporte_roi", 30, 16, "coeur", False), 2: ("lampyre_mere", 30, 18, "cle", True),
                         3: ("bombyx", 30, 16, "coeur", False), 4: ("taupe_ombre", 28, 16, "cle", False),
                         5: ("mangelampe", 30, 16, "coeur", False)}
# 1er janvier: Le Ciel des épaves chooses its arenas itself (outremonde_ciel.BOSS, from the tree): neither signature nor share
# counts them (ARENES_PROPRES).
ARENES_PROPRES.add("ciel")
# 1er janvier : le Cœur de l'Outremonde (tools/contentgen/outremonde_coeur_boss.py ; posés par outremonde_coeur.BOSS) : Le Grand
# Nœud, L'Artère vive (elle vole), La Chambre close, La Navette d'or (elle vole) ; La Grande Valve (sa crue de sang), Le Caillot
# (il vole), Le Ventricule, La Redite-Mère (ses doubles), La Tresseuse.
CHAMPION["coeur"] = "grand_noeud"
CHAMPIONS["coeur"] = {2: ("artere_vive", 30, 18, "coeur", True, False), 3: ("chambre_close", 26, 18, "coeur", False, False),
                      4: ("navette_or", 30, 18, "coeur", True, True)}
SEIGNEURS["coeur"] = {1: ("grande_valve", 30, 18, "coeur", False), 2: ("caillot", 30, 18, "cle", True),
                      3: ("ventricule", 28, 18, "coeur", False), 4: ("redite_mere", 28, 16, "cle", False),
                      5: ("tresseuse", 30, 16, "coeur", False)}
ARENES_PROPRES.add("cite")  # 1er janvier : la Cité pose ses arènes, tirées après les autres régions (ni signature ni part)
# La Cité des engrenages (fermée, prête à ouvrir) : ses quatre champions et ses cinq seigneurs des lieux
# (tools/contentgen/outremonde_cite_boss.py) ; leurs arènes sont posées par le module de la région (outremonde_cite.BOSS), dans
# les salles qu'il choisit d'après l'arbre (aucun id de salle : la région sera tirée de nouveau à sa place finale).
CHAMPION["cite"] = "beffroi"
CHAMPIONS["cite"] = {2: ("herse", 28, 16, "coeur", False, False), 3: ("metronome", 28, 16, "coeur", False, False),
                     4: ("manege", 30, 16, "coeur", False, False)}
SEIGNEURS["cite"] = {1: ("balancier", 28, 16, "coeur", False), 2: ("remontoir", 30, 18, "cle", True),
                     3: ("lustre", 30, 18, "coeur", True), 4: ("reverbere_noir", 28, 16, "cle", False),
                     5: ("echappement", 30, 16, "coeur", False)}


@type_de_salle(depuis=(13, 13, 13, 13, 13), tension=3, combat=True)
def seigneur(K, R, v):
    """Une bête qui a pris toute une salle pour elle, l'arène du champion : sa carapace, ses trois leviers, l'alcôve.
    1. La Roncière : deux murs de ronces l'enferment avec Nova ; un cœur et une clé d'argent. 2. Le Grand Gui : une boule
    qui flotte et attire ; une clé d'argent. 3. Le Pleure-Sève : sa crue de sève remplit le bas de la salle, on attend sur
    les branches ; un cœur et une clé d'argent. 4. Le Coprin : il fond et reparaît, laisse un double ; une clé d'argent.
    5. Le Lucane : il charge, s'envole et retombe, son vrombissement repousse ; un cœur et une clé d'argent."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    region = K.region(R.id)
    if v not in SEIGNEURS.get(region, {}):
        raise K.Impossible("ces bêtes sont celles des Racines")
    if any(f["type"] == "seigneur" and f["variante"] == v and K.region(n) == region for n, f in K.fiches(sauf=R.id).items()):
        raise K.Impossible("une bête par variante et par région : elle a déjà son arène")
    nom, large, haut, gain, vol = SEIGNEURS[region][v]
    arene_de_bete(K, R, nom, large, haut, [gain], gain, vol=vol, basses=not vol, haute=vol)


@type_de_salle(depuis=(2,), tension=1, combat=True)
def fuyard(K, R, v):
    """1. La souricière : la Cupule garde la clé de la loge dans un enclos à deux portes ouvertes ; approchée, elle file par
    l'une d'elles. On les ferme d'abord aux deux leviers du dehors, puis on entre par le toit : enfermée, elle est à toi."""
    if R.cases != (1, 1):
        raise K.Impossible("pensée pour une case")
    L, F, w, h = K.L, R.F, 28, 8  # w : le dedans ; sa fiche : 18 tuiles au plus jusqu'au mur, il vient toujours avant sa course
    x0 = butin_piege_place(K, R, w + 18, h + 5, marge=1) + 8  # 8 tuiles devant pour la montée et le levier, 10 derrière
    x1 = x0 + w + 1
    gain = butin_piege_fiche(K, R, ["eclats", "cle"])
    R.take(x0 - 8, F - h - 5, x1 + 10, F)
    K.calme(R, x0 - 8, F - h - 2, x1 + 10, F)
    c = (x0 + x1) // 2
    L.solid(x0, F - h - 1, c - 2, F - h, K.ROCK)  # le toit, une trouée de quatre tuiles au milieu pour descendre
    L.solid(c + 2, F - h - 1, x1 + 1, F - h, K.ROCK)  # (ses bonds font deux tuiles : elle ne remonte pas par là)
    for xm in (x0, x1):  # les deux murs, une porte ouverte en bas de chacun
        L.solid(xm, F - h, xm + 1, F - 4, K.ROCK)
    portes = [L.door(x0, F - 4, 4, open_=True), L.door(x1, F - 4, 4, open_=True)]
    leviers = [L.lever(x0 - 2, F, portes[0]), L.lever(x1 + 3, F, portes[1])]
    L.oneway(x0 - 7, x0 - 3, F - 5, K.BRANCH)  # la montée vers le toit, devant l'enclos
    L.oneway(x1 + 1, x1 + 5, F - 4, K.BRANCH)  # et derrière : le second levier tiré, on remonte par la loge
    # La loge, derrière le second levier : sa porte s'ouvre quand la Cupule tombe.
    lx0, lx1 = x1 + 5, x1 + 10
    L.solid(lx0, F - 6, lx1 + 1, F - 5, K.ROCK)
    L.solid(lx1, F - 5, lx1 + 1, F, K.ROCK)
    loge = L.door(lx0, F - 5, 5)
    if gain == "cle":
        butins = [butin_piege_tresor(K, (lx0 + lx1 + 1) / 2, F, gain)]
    else:
        n = len(L.data["objects"])
        L.shards_line(lx0 + 1.5, F - 3.5, lx1 - 0.5, F - 3.5, 3)
        L.shards_line(lx0 + 1.5, F - 1.5, lx1 - 0.5, F - 1.5, 3)
        butins = [o["id"] for o in L.data["objects"][n:]]
    # Son nid : un creux au milieu de l'enclos, hors de l'aplomb de la trouée (elle verrait Nova descendre).
    xn = c + random.choice((-8, -7, 7, 8))
    cupule = L.enemy(FUYARD[K.region(R.id)], xn + 0.5, F, patrol_tiles=1)
    lampe = L.light(xn + 0.5, F - 2, "#ffe7a8", 50, 0.2)
    L.event(cupule, "killed", [{"type": "open", "target": i} for i in (loge, *portes)])  # les leviers sont dehors : tout se rouvre
    L.sign(x0 - 5, F, "Elle file dès qu'elle te voit. Ferme d'abord ses deux portes, puis entre par le haut.")
    K.reussie(R, cupule, "killed", retirer=[cupule, *portes, *leviers], changer={loge: {"open": True}})
    P = list(K.passages(R))
    # En morceaux, chacun à la portée du solveur : chaque levier, puis de chaque levier au toit portes fermées (comme ils
    # les laissent), puis la chasse depuis le toit. Il ne tue rien hors d'une arène : la lampe le devient.
    arene = butin_piege_arene(K, lampe, x0 + 1, F - h, x1, F, portes, [cupule])
    fermees = [(i, {"props": {"open": False}}) for i in portes]
    toit = (c, F - h - 1)
    for p in P:
        for cote, lv in zip(("ouest", "est"), leviers):
            K.preuve(R, "le levier %s depuis %s" % (cote, p), p, lv)
    for cote, lv in zip(("ouest", "est"), leviers):
        K.preuve(R, "portes fermées, du levier %s au toit" % cote, lv, toit, remplace=fermees)
    K.preuve(R, "portes fermées, du toit à la Cupule, puis la loge", (c - 4, F - h - 1), butins[0], mode="NO_DEATH", remplace=[arene, *fermees])
    K.preuve(R, "la Cupule tombée, ressortir", butins[0], P[0], remplace=[(cupule, {"type": "decor"}), (loge, {"props": {"open": True}})])
    K.sans(R, [cupule], butins)
    K.tiers(R, top_limit=F - h - 6)


# ------------------------------------------------------------------------------- Les salles de Combat dans les Conduits
# PRÉPARÉ, pas allumé. butin_piege et salle_piege nomment des créatures des Racines : ce qui suit joue la salle livrée, sans
# la toucher, avec celles des Conduits. Une seule variante n'y tient plus : « Le taureau » (salle_piege 2). Aucune créature
# des Conduits ne charge, et au sol toutes s'arrêtent au bord du vide (Enemy.cpp, moveTowards) sauf celles qui sautent :
# sa version à elle est `salle_piege_rivetins`.
# Pour ALLUMER : appeler combat_aux_conduits(K, R, type, v) à la place de la salle, dans cette région. Pour PROUVER :
# OM_ALLUME="conduits" (essais seulement).
COMBAT_CONDUITS = {"bogue": "fuitard", "radicelle": "rivetin", "souchard": "avaloir", "akene": "grenaillon", "marcotte": "cornevent"}


def combat_aux_conduits(K, R, batir, nom, v):
    """La salle `nom`, variante v, avec les créatures des Conduits. UN avaloir au plus : chaque aspiration s'ajoute aux
    autres (BossHazards.cpp, addPull : une par créature, 92 px/s au plus près) ; à deux, Nova, qui court à 150, n'en sort plus."""
    L, pose, avaloirs = K.L, K.L.enemy, []

    def enemy(sorte, *a, **k):
        sorte = COMBAT_CONDUITS.get(sorte, sorte)
        if sorte == "avaloir":
            sorte = "fuitard" if avaloirs else sorte
            avaloirs.append(sorte)
        return pose(sorte, *a, **k)
    dessous = L.__dict__.get("enemy")  # la pose des Conduits (outremonde_conduits._conduite), quand c'est elle qui bâtit
    L.enemy = enemy
    try:
        if (nom, v) == ("salle_piege", 2):
            if R.cases != (1, 1):
                raise K.Impossible("pensée pour une case")
            salle_piege_rivetins(K, R)
            K.tiers(R, top_limit=R.F - 16)
        else:
            batir(K, R, v)
    finally:
        if dessous:
            L.enemy = dessous
        else:
            del L.enemy  # la pose d'origine, celle de la classe


def salle_piege_rivetins(K, R):
    """2, aux Conduits. Les rivetins : aucun levier, une fosse ouverte entre deux blocs. Un rivetin saute vers Nova sans
    regarder où il retombe, et ne saute que deux tuiles : se montrer de l'autre côté du magma, et attendre."""
    L, F = K.L, R.F
    E = salle_piege_estrade(K, R, 9, 4, 10)
    for x in (E.g0, E.d1 - 1):  # les parapets, d'une tuile de plus : un rivetin monte d'une tuile et demie
        L.solid(x, E.D - 2, x + 1, E.D - 1, K.ROCK)
    L.sign(E.x0 + 1, F, "Un rivetin saute droit vers toi, sans regarder où il retombe.")
    # Pas à moins de trois tuiles de la fosse : en flânant, ils y tomberaient tout seuls.
    E.sols = [c for c in E.sols if min(abs(c - E.p0), abs(c + 1 - E.p0), abs(c - E.p1), abs(c + 1 - E.p1)) >= 3]
    troupe = salle_piege_meute(K, R, E, 5 if K.depth[R.id] > 7 else 4, ("rivetin",))
    for e in troupe:
        K.objet(e)["props"]["patrol"] = T
    salle_piege_preuves(K, R, E, troupe)
    # La même cage de preuve que « Le taureau » : le solveur ne sait pas appâter.
    D = E.D
    lampes = [L.light(x, D - 6, "#7cf0a8", 40, 0.1) for x in (E.p0 - 2, E.p1 + 2)]
    xg = E.p0 - 3 if E.miroir else E.p1 + 2
    cage = [(lampes[0], {"type": "door", "rect": [xg * T, (D - 4) * T, T, 4 * T], "props": {"open": False}}),
            (lampes[1], {"type": "solid", "layer": "terrain", "rect": [min(xg, E.p0) * T, (D - 5) * T, (abs(xg - (E.p1 if E.miroir else E.p0)) + 1) * T, T],
                         "props": {"material": K.ROCK}}),
            (E.circuit, {"props": {"targets": "%s, %s" % (E.porte, lampes[0])}})]
    en_face = (E.p1 + 0.5, E.p1 + 5) if E.miroir else (E.p0 - 5, E.p0 - 0.5)
    K.preuve(R, "les rivetins sautent dans la fosse, puis le caveau", (E.p0 - 0.6 if E.miroir else E.p1 + 0.6, D), E.eclats[0],
             mode="NO_DEATH", remplace=salle_piege_sur(K, troupe, *en_face) + cage)


if "conduits" in ids(os.environ.get("OM_ALLUME")):  # essais seulement
    for _nom in ("butin_piege", "salle_piege"):
        TYPES[_nom] = TYPES[_nom]._replace(batir=lambda K, R, v, _f=TYPES[_nom].batir, _n=_nom: combat_aux_conduits(K, R, _f, _n, v))
