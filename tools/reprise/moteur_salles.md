# Reprise : « le moteur des salles »

**Base exacte du patch** : `95d46041a4332ea40e630d3c900560cea2018284`. Il contient TOUT le travail (61 fichiers, nouveaux compris).

```bash
git worktree add --detach ../salles 95d4604
cd ../salles && git apply --index --binary <dépôt>/tools/reprise/moteur_salles.patch
```

**Ne pas l'appliquer tel quel sur la branche** : il monte la simulation (35 → 36) et la coopération (18 → 19, serveur compris).

## Ce qui a été compilé et testé, ce qui ne l'a pas été

- **Aucun test du jeu n'a tourné, ni sur la base, ni sur ce patch.** Le build de référence de la base (`cosmic_tests`, `CosmicPlatformer`)
  a été arrêté en route, sans erreur vue jusque-là (environ 1 220 fichiers objets) : la base n'est donc PAS prouvée verte.
- Fichiers `.cpp` modifiés : passés un à un au contrôle de syntaxe de GCC (`-fsyntax-only -Wall -Wextra`). Jamais liés, jamais exécutés.
  Pas de MSVC. `editors/` et `tools/tas` sont dans ce contrôle ; après les corrections de la relecture, seuls les fichiers retouchés
  y sont repassés (pas `Mechanics5.cpp`, ni `ObjectTypes.cpp`, dont un texte seul a changé).
- Serveur : `coop`, `coopRace`, `coopTimes` : 34 tests verts avec la version 19. `tsc` échouait seulement sur des fichiers générés absents
  (`node scripts/site-i18n.mjs` et les autres générateurs n'avaient pas été lancés). La suite entière n'a pas tourné.
- `tools/levelgen/levelkit.py` : les quatre niveaux Pyralis régénérés sont identiques à ceux du dépôt ; deux appels de suite donnent des noms
  différents. Contrôle fait avant les dernières retouches de la preuve, qui ne touchent pas ce fichier.
- `outremonde_preuve.py` : il se compile (Python) ; aucune preuve n'a été lancée (`essai` compris).
- Traductions : les 18 textes nouveaux ont leur anglais, deux ont été corrigés ensuite dans le code, `en.json` et `catalog.json` ;
  `extract.py --check` est à relancer.
- Aucune faute volontaire n'a encore été faite : aucun test n'est prouvé capable d'échouer.

## Règle par règle

« Écrit » : code, test et texte d'aide écrits, jamais exécutés. Tests dans `tests/test_room_rules.cpp`, sauf mention.

| Point | État | Où, et comment |
|---|---|---|
| A1 `cancel` | écrit | `EventSystem.cpp` ; la cible nomme la SOURCE des événements annulés (objet, `level`, pouvoir) ; validateur de l'éditeur adapté |
| A2 levier à chrono, `open` | écrit | `LeverEntity::handleAction` ; `params.seconds`, sinon sa `duration` ; n'émet pas `activate` ; ignoré s'il est tiré et `oneShot` |
| A3 créature `asleep` | écrit | reste `Dormant`, mais dessinée assombrie. Le bestiaire (`GameScene::noteCreaturesMet`) et les compagnons (`Compagnons.cpp`, `awake`) écartent déjà les dormantes : lu, pas testé |
| A4 plaque `mute` | écrit | `ClockworkMachines.cpp` : rien ne l'enfonce |
| A5 | répondu | aucune règle ne s'appuie sur `boss` |
| B1 circuit `window` | écrit | ses entrées sont des impulsions : `close` ignoré, elles s'éteignent seules ; allumé, il le reste jusqu'à `reset` |
| B2 Bombe du sac | écrit | `breakCrackedWalls` (Mechanics5), partagé avec `BombEntity::blow` ; `Projectile::breaksWalls` |
| B3 `current` | écrit | `open/enable/activate`, `close/disable`, `toggle` (`switchBy`, `Entity.h`) |
| B4 `light` | écrit | propriété `on`, mêmes actions ; affichage seul |
| B5 `oneway` au ras d'une roche | cause trouvée, mesure pas faite | voir plus bas ; rien n'est changé dans le code |
| B6 indication et invite | écrit | `Hud.cpp`, `abovePrompt` : au-dessus de l'invite, et hors des panneaux de `setHintAvoid` |
| B7 circuit `reset` | écrit | les étoiles reparaissent grâce à `returns` sur `energy_orb` + action `spawn` : aucune règle existante touchée |
| B8 nom de l'envoyeur | écrit | `params.sender` ajouté par les événements et `actOn` ; seul un circuit `distinct` le lit |
| B9 portail endormi | écrit | propriété `active` ; une paire ne marche que les deux éveillés |
| C1 solveur en Mini | écrit | `metadata.essai.forme`, lu par `cosmic_tas` seul (`trialFormes`, `TasVerify.*`) ; `BodySim`/`Route` prennent la boîte et les fissures ; `--forme mini` et champ `forme` dans la preuve |
| C2 marge, récepteur de loin | écrit | la marge resserre `duration`, `window`, `seconds` et le délai de ce qui referme un passage (jamais ce qui éteint un danger) ; `acces` tire dans huit directions |
| C2 chrono qui s'éteint | pas commencé | le solveur n'attend pas : une porte que seul le temps ouvre reste improuvable |
| C3 noms, retrait | écrit | `Level._pair` ; une propriété à `None` dans `remplace` est retirée (dans `outremonde_preuve.py`) |
| C4 levier → bombe → fissure | écrit | dans `outremonde_preuve.py` ; pour `outremonde_salles.py`, diff ci-dessous, PAS dans le patch |
| D1 meute | écrit | `EnemyMechanics.cpp` ; test dans `test_enemy_mechanics.cpp` (dont une rafale interrompue) |
| D2 bête sans valeur | écrit | `Vif.cpp` ; test « vif 27 » |
| Version 36 / 19 | écrit | constantes, commentaires, assertions des tests, jumelle du serveur. Empreintes de référence PAS relancées : attendues identiques |
| `server/src/objectTypes.json` | pas fait | `COSMIC_WRITE_OBJECT_TYPES=1 cosmic_tests "Object types"` |

## Décisions prises

- Ce qui change la réponse d'un objet existant (levier, courant, portail, meute) est limité par `GameWorld::roomRules()` :
  simulation 36 ou plus. Le reste est une propriété nouvelle, éteinte par défaut.
- `setRoomRules` existe parce qu'un niveau sans intro émet `levelStart` PENDANT `load`, avant que la version du replay soit posée.
  `ReplayPlayback` et `ArenaWorld` l'appellent avant `load`. Poser la version entière avant `load` a été écarté : risque pour les vieux replays.
- `digest()` n'ajoute une valeur que si l'état diffère du départ (ou avec `window`), pour garder les empreintes des anciens niveaux.
- Une boucle temporelle remet courant, portail, lampe et circuit à fenêtre à leur départ. Un circuit SANS fenêtre n'y est toujours pas
  remis : défaut d'avant, laissé tel quel (le corriger changerait des niveaux existants), à signaler.
- `kRankingGeneration` reste 9.
- Données lues : aucun niveau livré ne vise un courant, un portail ou un levier à chrono par un événement ; aucune créature livrée n'a de `packLeader`.

## B5 : la branche au ras de la roche

`Player::dropThrough` prend le `oneway` rendu par `groundBelow` (à hauteur égale, le premier trouvé est gardé), puis fait `box.y += 1`
sans regarder les solides. Un pixel dans la roche, `PhysicsWorld::move` ne l'arrête plus (il exige `c.box.y >= box.bottom() - kEps`) :
Nova tombe au travers. Plus petit correctif : refuser si `overlapsSolid(box.translated({0, 1}), moveOptions())`, à partir d'une version.
Même code dans `game/raid/nav/BodySim.cpp` et `game/gameplay/Clockwork.cpp` (l'écho). Cause trouvée en lisant, pas reproduite. Reste à
mesurer quelles parties enregistrées divergeraient (l'appliquer, lancer « tas » et « determinism », l'enlever).

## Relecture contradictoire

Faite (l'unique atelier : quatre relecteurs, un vérificateur) sur l'état d'avant les corrections : 17 défauts, dont plusieurs doublons, tous
confirmés, tous corrigés dans le patch ou couverts par un test. **Ces corrections n'ont été ni relues ni exécutées.**

## Pièges

- Sur la tête `d12a8f86`, `git apply --check` ne refuse que `data/i18n/en.json` (textes voisins ajoutés depuis) : appliquer sur la base,
  puis fusionner ; en cas de conflit, garder les deux côtés.
- `near` et `far` interdits en C++ (MSVC). `CHECK` ne prend pas d'accolades avec virgule sans doubles parenthèses.
- `pending_` : une action due au même pas que `cancel` est déjà partie ; un événement `once` annulé reste joué.
- `test_enemy_mechanics.cpp` enregistre ses créatures dans le dossier utilisateur des tests.
- La version 19 de la coopération impose de déployer le serveur avec le jeu.
- Ne jamais lancer les générateurs de niveaux dans le dépôt pour comparer : ils écrivent `data/levels`.

## Prochaine étape

1. Compiler la base et lancer ses tests : « determinism|fingerprint|tas|coop|clockwork|event|enemy|editor|Object types|server keeps|outremonde ».
2. Appliquer le patch, compiler, lancer « room rules », « Enemy mechanics », « vif 27 », puis la liste ci-dessus ; empreintes et parties
   enregistrées doivent passer sans retouche. Une seule fusion de la tête de la branche, avant la montée de version.
3. Faute volontaire par règle ; `objectTypes.json` ; `extract.py --check` ; serveur (`site-i18n`, `tsc`, `vitest`) ; `outremonde_preuve.py essai`
   et une preuve en Mini ; mesure de B5.
4. Un commit par règle, version en dernier, message « prêt », puis attendre « à toi ».

Note de version : « Outremonde : les salles ont de nouveaux mécanismes — courants, portails et lampes qu'un levier commande, circuits à
déclencher coup sur coup, créatures endormies — et la Bombe du sac brise les murs fissurés. » / "Otherworld: the rooms have new mechanisms —
currents, portals and lamps driven by a lever, circuits to trigger in quick succession, sleeping creatures — and the bag's Bomb breaks cracked walls."

## Diff pour `tools/levelgen/outremonde_salles.py` (C1 et C4, écrit sur la base, compilé seulement)

```diff
--- a/tools/levelgen/outremonde_salles.py
+++ b/tools/levelgen/outremonde_salles.py
@@ -109,15 +109,16 @@
                 retirer += [e for e in ids(props(self.objet(i)).get("waves")) if e not in retirer]
         R.reussie = {"source": source, "trigger": trigger, "objets": {**dict.fromkeys(retirer), **(changer or {})}}
 
-    def preuve(self, R, nom, depart, arrivee, etapes=(), mode="ANY_PERCENT", pouvoirs=(), remplace=(), marge=None):
+    def preuve(self, R, nom, depart, arrivee, etapes=(), mode="ANY_PERCENT", pouvoirs=(), remplace=(), marge=None, forme=None):
         """Une course que le solveur doit trouver. `depart`, `arrivee` : un passage, un id, ou (x, y) en tuiles, comme partout ici ;
-        `remplace` : [(id, ce qui change dans cet objet : {"props": {…}}, {"type": …})]."""
+        `remplace` : [(id, ce qui change dans cet objet : {"props": {…}}, {"type": …})] ; une propriété à None est retirée.
+        `forme` : « mini », Nova la joue ainsi de bout en bout."""
         p = {"nom": nom, "depart": self.lieu(R, depart), "arrivee": self.lieu(R, arrivee), "etapes": list(etapes), "mode": mode,
              "pouvoirs": list(pouvoirs), "remplace": []}
         for i, par in remplace:
             o = copy.deepcopy(self.objet(i))
             p["remplace"].append({"id": i, "par": {**o, **par, "props": {**props(o), **par.get("props", {})}}})
-        R.preuves["preuves"].append({**p, **({"marge": marge} if marge else {})})
+        R.preuves["preuves"].append({**p, **({"marge": marge} if marge else {}), **({"forme": forme} if forme else {})})
 
     def sans(self, R, retirer, hors_atteinte):
         """L'anti-contournement : ces objets ôtés, ces cibles ne doivent plus pouvoir être atteintes."""
@@ -400,8 +401,26 @@
             return ["règle 16 : une porte fermée ou un mur barre le passage entre deux sorties"]
         faits, compte = set(), collections.defaultdict(set)
 
+        def eclate(o):  # une bombe touchée, ou allumée de loin (levier, événement) : les murs fissurés de son rayon
+            centre = o["rect"][0] + o["rect"][2] / 2, o["rect"][1] + o["rect"][3] / 2
+            for c in [c for c in fermees if objs[c]["type"] == "cracked_wall" and rayon(centre, objs[c]) <= props(o).get("radius", 80) ** 2]:
+                del fermees[c]
+
+        def suites(i):  # ce que font ses événements
+            for e in evs:
+                if e["source"] == i:
+                    for a in e["actions"]:
+                        if a["type"] in ("open", "toggle", "activate", "break"):
+                            for c in ids(a.get("target")):
+                                ouvre(c, (a.get("params") or {}).get("by", i))
+
         def ouvre(i, par):
             o = objs[i]
+            if o["type"] == "bomb" and i not in faits:
+                faits.add(i)
+                eclate(o)
+                suites(i)
+                return
             if o["type"] == "circuit":
                 compte[i].add(par)
                 if len(compte[i]) >= props(o).get("need", 2) and i not in faits:
@@ -419,15 +438,10 @@
                 o, p = objs[i], props(objs[i])
                 for c in ids(p.get("targets")) + ids(p.get("doors")):
                     ouvre(c, i)
-                for e in evs:
-                    if e["source"] == i:
-                        for a in e["actions"]:
-                            if a["type"] in ("open", "toggle", "activate", "break"):
-                                for c in ids(a.get("target")):
-                                    ouvre(c, (a.get("params") or {}).get("by", i))
-                centre = o["rect"][0] + o["rect"][2] / 2, o["rect"][1] + o["rect"][3] / 2
-                for c in [c for c in fermees if (o["type"] == "color_key" and objs[c]["type"] == "key_door" and props(objs[c])["color"] == p["color"])
-                          or (o["type"] == "bomb" and objs[c]["type"] == "cracked_wall" and rayon(centre, objs[c]) <= p.get("radius", 80) ** 2)]:
+                suites(i)
+                if o["type"] == "bomb":
+                    eclate(o)
+                for c in [c for c in fermees if o["type"] == "color_key" and objs[c]["type"] == "key_door" and props(objs[c])["color"] == p["color"]]:
                     del fermees[c]
             vus = atteint()
         return ["%s : rien de ce qu'on atteint ne l'ouvre" % i for i in fermees] + \
```
