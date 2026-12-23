## 1. Ce qui existe

**Définition.** Un boss est un ennemi `/home/user/PlatformGame/data/enemies/<id>.json` qui porte un bloc `boss` (référence : `/home/user/PlatformGame/docs/ENEMY_FORMAT.md` § 4 ; lecture : `/home/user/PlatformGame/game/enemies/EnemyDefinition.cpp:556-570`).
- `boss` : `title` (défaut `name` ; titre du début de combat, sous-titré par `description`, et de la barre de vie), `barIcon`, `barColor`, `darkPhase`, `enrageTime` (secondes, 0 = jamais), `finalAttacks` (dernier souffle, 12 max), `finalText`, `phases` (8 max).
- Phase : `name`, `hpThreshold` (triées par seuil décroissant), `attacks` (ids ; vide = toutes), `speedMultiplier`, `cooldownMultiplier`, `telegraphMultiplier`, `combo` 1-5, `enterText`, `enterSound`, `summonOnEnter`, `lightColor`, `animation` (autre planche, apparence seule), `enrageTime` ; spéciaux : `rebirth` et `ashes` (Phénix), `stall`, `phylactery`, `heat`.
- Rythme des 56 boss à 3 phases : seuils 1 / 0,66 / 0,33 ; vitesse 1 / 1,1 / 1,2 ; recharge 1 / 0,9 / 0,75 ; combo 1 / 2 / 3 ; `enrageTime` 75.
- Moteur (`/home/user/PlatformGame/game/enemies/Enemy.cpp`) : chaque changement de phase donne 1,6 s d'invulnérabilité, le clip `roar`, `enterText` et l'événement `bossPhase` (lignes 736-786) ; la rage donne vitesse × 1,2, recharge × 0,7, télégraphe × 0,85 (338-360). Un boss ne chancelle pas et ne fuit pas.

**Parties de frappe.** `/home/user/PlatformGame/assets/hitparts/<planche>.json` : polygones convexes par image, écrits par `/home/user/PlatformGame/tools/assetgen/hitparts.py`, jamais à la main. Elles servent aux points faibles : dans la définition, `"parts": {"profile": …, "roles": {…}}` et `"partsFromVersion": 17` ; rôles `weak` × 2, `normal` × 1, `armour` × 0,5, `hurt` (blesse). Sans `parts` : une seule partie, `corps`. Voir `/home/user/PlatformGame/docs/HITPARTS.md`.

**Tailles d'un boss de planète.** Boîtes : 48×48 (Sentinelle), 56×40 (wyrms), 60×64 (Mycélia), 70×60 avec `scale` 1,25 (dragons) ; 75 à 150 PV. Images de 96×96 à 128×128 (dragons 160×112), pivot aux pieds, une ligne par clip, 9 à 14 clips, PNG jusqu'à 1792×1664. Le Phénix, giga-boss : boîte 80×120, images 256×192, 720 PV.

**Placement.** `enemy(kind, x, y_sol, patrol_tiles, face_left, dormant, boss)` et `combat(x0, y0, x1, y1, doors, waves, lock, music)` dans `/home/user/PlatformGame/tools/levelgen/levelkit.py` (lignes 551 et 540). Motif de référence, `boss_arena` (`/home/user/PlatformGame/tools/levelgen/sylvanox_common.py:121`) : boss `dormant=True, boss=True` ; zone `waves=<id du boss>`, `doors`, `lockCamera: false`, `music`, `announce: false` (sinon « Embuscade ! ») ; `camzone` « clamp ». Arènes mesurées : 50×30, 46×18 et 44×18 tuiles. Moteur : `/home/user/PlatformGame/game/gameplay/entities/ZoneEntities.cpp` et `GameWorld::startBoss` (`/home/user/PlatformGame/game/gameplay/GameWorld.cpp:1719`). L'Outremonde le fait déjà : `room_antre`, `/home/user/PlatformGame/tools/levelgen/outremonde.py:578` (antre de 56×18 tuiles ; deux antres `A`, tous deux Mycélia).

**Écrans.**
- STATISTIQUES › Boss (`/home/user/PlatformGame/ui/screens/BossStatsScene.cpp:111`) : tout boss hors `tutorial` et `raid` y entre seul et allonge « Boss vaincus X / N ».
- Collection › Gardiens (`/home/user/PlatformGame/ui/screens/CollectionScene.cpp:1407`) : seulement les boss placés sur une planète de la campagne.
- Succès : cibles fixes, lues dans les fiches de boss ; aucun total « tous les boss ».
- L'Outremonde se joue en entraînement (`/home/user/PlatformGame/ui/screens/GameScene.cpp:2715`) : `/home/user/PlatformGame/game/records/BossStats.cpp:151` n'y enregistre rien.

**Giga-boss.** Une seule règle, `/home/user/PlatformGame/game/content/BossStories.cpp:474` : `isBoss && variantOf.empty() && phases.size() >= 8` (`story::kGigaPhases`).

## 2. Recette

1. Planche : un générateur dans `/home/user/PlatformGame/tools/assetgen/characters/` (classe `Sheet` de `sheet.py`) écrit `assets/sprites/enemies/<id>.png` et `assets/animations/<id>.json`. Clips exigés : `idle`, `hurt`, `death`, un de `move`, `walk`, `run`, puis `telegraph` et `attack` ; `roar` et `summon` retombent sur `idle`.
2. Définition : copier `mycelia.json`, garder 3 à 5 phases, `enrageTime` 75, trois attaques au moins en phase 1, et citer chaque attaque dans une phase ou dans `finalAttacks`.
3. Parties : profil `regions` (polygones sur l'image `idle`, sans toucher au générateur) ou `rig` (`cv.tag` dans le générateur, entrée `RIGS`, branche dans `rig_generate` si le module n'est pas `boss_c_<id>.py`, puis `--rig-labels`). Lancer `python3 tools/assetgen/hitparts.py --only <id>`, puis `--check`.
4. Placement : dans `room_antre(R)`, choisir le boss et la musique selon la salle, puis `python3 tools/levelgen/outremonde.py`.
5. Textes : `python3 tools/i18n/extract.py --todo todo.json`, remplir l'anglais, `--merge todo.json` (nom, description, titre, noms des phases et des attaques, `enterText`).
6. Nouveautés : `boss.<id>` (parent `stats.bosses`) et `gallery.boss.<id>` (parent `gallery.tab.bosses`) dans `/home/user/PlatformGame/data/news/new_features.json`.
7. Mettre à jour les tests à compteurs (voir les pièges).
8. Vérifier sans interface : `COSMIC_DEBUG_BOSS=<id> cosmic_tests bosses` (trace ses touches) ; captures `CosmicPlatformer --headless --boss-stats <id>:fiche` (ou `:attaques`, `:frapper`), `--enemy-editor <id> --enemy-attack <attaque>` ; et, pour un niveau de `data/levels`, `--level <niveau> --spawn x,y --boss-phase <n> --boss-attack <attaque> --frames 600 --shot 300:f.png`.

## 3. Pièges

- **Giga-boss** : rester à 7 phases au plus (3 à 5 ici) et ne créer aucun `data/stories/<id>.json`. Huit phases exigent une histoire (`/home/user/PlatformGame/tests/test_boss_stories.cpp:61`) et font échouer `/home/user/PlatformGame/tests/test_outremonde.cpp:182`, qui vérifie déjà chaque créature posée. Sous 8 phases, `test_boss_difficulty.cpp` exige moins de 10 étoiles : des PV de gardien, pas 700. Une planche par phase ne rend pas giga ; seul le nombre de phases compte.
- **Compteurs en dur** : `/home/user/PlatformGame/tests/test_hitparts.cpp:151` (`bosses == 67`) et `/home/user/PlatformGame/tests/test_creature_places.cpp:81` (`guardians == 21`).
- **Lieu officiel** : l'Outremonde n'est pas un niveau de `ContentDatabase`. Un boss posé là seulement échoue à `test_creature_places.cpp:46` (« sans lieu ») et à l'écho `echo_<id>` exigé dans `noyau_01` (ligne 79, et `/home/user/PlatformGame/tests/test_level_noyau.cpp:107`). Les seules exclusions existantes, `tutorial` et `raid`, ne conviennent pas : il faut décider d'une exclusion nouvelle, qui reste à écrire.
- **100 %** : sans elle, « Boss vaincus X / N » gagne un boss impossible à vaincre, et son entraînement reste verrouillé (« placé dans aucun niveau », `/home/user/PlatformGame/ui/screens/BossTrainingScene.cpp:716`).
- **`test_bosses.cpp`** : 13 attaques en 40 s, 3 attaques différentes en phase 1, 4 touches sur un joueur mobile, 2 sur un joueur perché à 160 px (prévoir Arc, Rain, Eruption, Leap ou Summon pour un boss au sol), rage atteinte, toutes les phases, mort.
- **Musique** : `startBoss` joue le `bossMusic` du niveau s'il existe, et l'Outremonde n'en a qu'un. Pour une musique par boss, le vider et garder le `music` de chaque zone (déduit du code, non essayé).
- Laser de boss sans `beamTexture` : `test_beams.cpp:29` échoue. `egg`, `fuse`, `link`, `disguise` et `shadow` sont interdits sur un boss.
- **Déterminisme** : une définition nouvelle ne change rien ; un nouveau type d'attaque ou une règle de combat fait passer `kSimulationVersion` (35). Poser le boss dans un niveau de campagne en change l'empreinte.
- `--outremonde` ignore `--spawn`, `--boss-attack` et `--boss-phase` (`/home/user/PlatformGame/main.cpp:956`).
- `boss.brainVersion` (25 fichiers) n'est lu par aucun code trouvé.

## 4. Exemples à copier

1. `/home/user/PlatformGame/data/enemies/mycelia.json` et `/home/user/PlatformGame/tools/assetgen/characters/boss_c_mycelia.py` : boss au sol, 3 phases, profil `rig`, déjà dans l'Outremonde.
2. `/home/user/PlatformGame/data/enemies/dragon_ronce.json` et `/home/user/PlatformGame/tools/assetgen/characters/drakonys_sheets.py` : plus gros (150 PV, 9 clips) ; `--scale 4 --out <dossier>` écrit la planche ×4 hors de `assets/`.
3. `/home/user/PlatformGame/data/enemies/phenix.json` et `/home/user/PlatformGame/tools/assetgen/characters/boss_h_phenix.py` : l'inspiration demandée (une planche par phase, `lightColor`, `rebirth` et `ashes`, profil `regions`, `finalAttacks`). C'est un giga-boss de 8 phases : reprendre l'allure, réduire à 3-5 phases et baisser les PV.

Non vérifié : les effets complets du champ `raid`, la proposition des planches ×4 sur le site, `--level` avec un niveau hors de `data/levels` ; rien n'a été compilé ni lancé. Risque principal : sans exclusion décidée, un boss propre à l'Outremonde casse trois tests et fausse « Boss vaincus X / N ».