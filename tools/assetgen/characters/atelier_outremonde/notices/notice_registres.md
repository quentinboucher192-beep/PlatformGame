## 1. Ce qui existe

- **Définitions** : `/home/user/PlatformGame/data/enemies/<id>.json` (`"format": "cosmic.enemy"`), 146 fichiers dont 67 avec un bloc `boss`. `ContentDatabase` lit le dossier : aucun registre à éditer. Ces fichiers sont **écrits par des générateurs**, un par famille, dans `/home/user/PlatformGame/tools/contentgen/` (`drakonys.py`, `phenix.py`, `bosses.py`… ; `enemies.py` ne fait que relire les 7 de la v1). Nouvelle famille = nouveau script (`_atk` de `bosses.py`, `enemy()` et `echo()` de `drakonys.py`).
- **Exemptions connues des tests** : `variantOf` (écho), `tutorial`, `raid`, id `astrarque`, préfixe `dragon_`, 8 phases ou plus (giga-boss, `/home/user/PlatformGame/game/content/BossStories.h:237`). **Rien pour l'Outremonde** : `/home/user/PlatformGame/data/outremonde/outremonde.json` n'est pas dans `content.levels()` ; l'atlas des lieux (`/home/user/PlatformGame/game/content/CreaturePlaces.cpp`) et la galerie ne le lisent pas.
- **Copies à régénérer** :
  - `/home/user/PlatformGame/server/src/enemyCatalog.json` ← `node server/scripts/enemies-catalog.mjs` ;
  - `/home/user/PlatformGame/server/src/enemyFormat.json` ← test « server keeps » (clips de chaque animation native) ;
  - `/home/user/PlatformGame/tools/i18n/catalog.json` et `/home/user/PlatformGame/data/i18n/en.json` ← `tools/i18n/extract.py` ;
  - `/home/user/PlatformGame/assets/hitparts/<planche>.json` ← `tools/assetgen/hitparts.py` (boss seulement) ;
  - `/home/user/PlatformGame/data/assets/asset_versions.json` et `code_refs.json` ← `tools/assets/code_refs.py` ;
  - `/home/user/PlatformGame/data/news/new_features.json` (pastilles « NOUVEAU », à la main).
- **Rien à faire par ennemi** : installateur (`/home/user/PlatformGame/cmake/Install.cmake:39-40` copie `assets/` et `data/` entiers), paquet d'assets (refait à chaque publication, `/home/user/PlatformGame/tools/release/publish_staging.sh:60-62`), wiki du site (`/home/user/PlatformGame/server/scripts/wiki-catalog.mjs`, régénéré au déploiement), `challengeCatalog.json` (boss des niveaux de campagne seulement). Aucun test du serveur ne compte les ennemis ; aucun « 146 » codé en dur.
- **Compteurs** : `kills_<famille>` (8 familles, `/home/user/PlatformGame/game/gameplay/RunCounters.cpp:14`). Je n'ai trouvé ni « kills par ennemi » ni pourcentage « tous les ennemis vaincus ». `creatures_met` (succès à 15 et 30) compte tout natif non-boss vu à l'écran, Outremonde compris (`/home/user/PlatformGame/game/GameServices.cpp:681-684`) ; `boss_distinct` et `boss_total` comptent tout boss vaincu enregistré, sans filtre de campagne (`/home/user/PlatformGame/game/achievements/Achievements.cpp:155-161`).

## 2. Recette (N ennemis dont B blocs `boss`, échos compris)

Depuis `/home/user/PlatformGame`. Vérification : `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy ./build/bin/cosmic_tests "<filtre>"` (sous-chaîne du nom du test ; les données se relisent sans recompiler, un test modifié non).

1. Ajouter d'abord la version à venir dans `data/news/changelog.json` (le générateur de l'Outremonde dit 2.191 ; la plus récente y est 2.190.0) : sinon les nouveaux assets gardent pour toujours l'ancienne version.
2. Planches `assets/sprites/enemies/<id>.png` et `assets/animations/<id>.json` : clips `idle`, `hurt`, `death`, plus chaque `telegraphAnim` et `attackAnim`.
3. `python3 tools/contentgen/<famille>.py` (id `^[a-z0-9_]{3,40}$` ; projectiles pris dans `assets/animations/projectiles.json`). Filtres : `"content: every enemy"`, `"Enemy package: a valid package"`.
4. Boss : entrée `RIGS` dans `tools/assetgen/hitparts.py` et `--rig-labels` (profil `rig`), puis `python3 tools/assetgen/hitparts.py`, puis `--check` (lancé par la CI). Passer `CHECK(bosses == 67)` à 67 + B (`/home/user/PlatformGame/tests/test_hitparts.cpp:151`). Filtres : `"hit parts (2.76.0)"`, `"hit stage"`, `"enemy editor parts"`.
5. Placer : listes `GROUND_EASY`, `GROUND_HARD`, `FLYING` (l. 292-294) et gardien (l. 594) de `tools/levelgen/outremonde.py`, puis `python3 tools/levelgen/outremonde.py`. Filtre : `"outremonde"`.
6. Combats : `"bosses:"`, `"boss difficulty"`, `"boss attack"`, `"boss places"`, `"stellar core"`, `"tutorial: its boss"`, `"orbit (2.75.2)"`, `"beams"`.
7. Garde-fous des anciennes définitions : `"Enemy egg: the format"`, `"Enemy mechanics: each block"`, `"Enemy shots: the rules"`, `"guardians: twelve"`, `"phenix: two"`, `"liche: two"`, `"monolithe: three"`, `"pyrrhax: four"`, `"titan: three"`.
8. Traductions : `python3 tools/i18n/extract.py --todo <fichier hors dépôt>`, remplir, `--merge <fichier>`, puis `--check`. Même un nom propre inchangé reçoit son entrée. Filtre : `"i18n:"`.
9. Pastilles dans `new_features.json` : créature `{"id":"gallery.creature.<id>","version":"X.Y.Z","parents":["gallery.tab.creatures"]}` ; boss `boss.<id>` (parent `stats.bosses`) et `gallery.boss.<id>` (parent `gallery.tab.bosses`) ; rien pour les échos. Filtre : `"new badges"`.
10. `python3 tools/assets/code_refs.py`, puis `--check`. Filtres : `"asset versions"`, `"asset catalogue"`.
11. Serveur : `node server/scripts/enemies-catalog.mjs` ; `COSMIC_WRITE_ENEMY_FORMAT=1 ./build/bin/cosmic_tests "server keeps"` ; `cd server && node scripts/site-i18n.mjs && npx tsc --noEmit && npx vitest run`.

## 3. Pièges

- **Un boss présent seulement dans l'Outremonde casse, en l'état** : `/home/user/PlatformGame/tests/test_creature_places.cpp:55` (aucun lieu officiel) et `:82` (`guardians == 21`, écho exigé dans `noyau_01`), `/home/user/PlatformGame/tests/test_level_noyau.cpp:103-108` (`originals.size() == 16`), `/home/user/PlatformGame/tests/test_boss_attack_sheet.cpp:406` (`neutral <= 2`, un déjà pris). Il faut une exemption nouvelle dans ces tests : décision de conception, à ne pas contourner avec `raid`.
- **Moins de 8 phases** : à 8 c'est un giga-boss (10 étoiles et histoire en six plans exigées, refusé par `/home/user/PlatformGame/tests/test_outremonde.cpp`). Tout autre boss reste sous 10 étoiles, un écho a les étoiles de son original, et **aucun boss ne doit noter moins que `mycelia`** (`/home/user/PlatformGame/tests/test_tutorial.cpp:340-361`).
- **S'inspirer du Phénix sans ses règles** : les types `sunbeam` et `sweep`, les phases `rebirth` ou `ashes` sont réservés à l'id `phenix` (`/home/user/PlatformGame/tests/test_phenix.cpp:215-222`). De même `glyph`, `hex`, `phylactery`, `curse` (liche), `heat` et `stall` (titan), `armor`, `vulnerability`, `egg`, `fuse`, `link`, `movement: bounce`, et les règles de tir `shot` (réservées à `dragon_*`, `echo_dragon_*`, `dragonnet_*`, `tricephale` : `/home/user/PlatformGame/tests/test_enemy_shots.cpp:176-182`). Sinon, élargir ces listes.
- `/home/user/PlatformGame/tests/test_bosses.cpp:220-262`, pour chaque boss : 13 attaques en 40 s, 3 attaques distinctes dès la phase 1, 4 coups sur un joueur mobile, 2 sur un joueur perché, et `enrageTime` (boss ou phase). Chaque attaque sert dans une phase ou dans `finalAttacks`.
- Une attaque `orbit` dont la boîte dépasse le rayon (`max(size) × 0,5 × scale + 34` > `radius`, 150 par défaut) casse `fixed == 3` (`/home/user/PlatformGame/tests/test_raid_hitbox_sprites.cpp:193`).
- Boss : `partsFromVersion` 17 ; garder le JSON du générateur (relu octet pour octet) ; noms de parties déjà traduits (corps, tête, cou, ailes, pattes, queue) ; un `laser` a un `beamTexture` de `animations/beams.json`.
- **Déterminisme** : des données seules ne changent pas `kSimulationVersion` (35, `/home/user/PlatformGame/game/online/LevelFingerprint.h:25`). Un type d'attaque ou une règle du moteur, si : constante, tests qui l'affirment, empreintes de `/home/user/PlatformGame/tests/test_determinism.cpp`, `enemyFormat.json`.
- **Monde caché dévoilé** : le wiki du site, la liste des boss des statistiques (`/home/user/PlatformGame/ui/screens/StatisticsScene.cpp:215-225`) et les nouveautés (`/home/user/PlatformGame/game/progression/NewsCenter.cpp:149-152`) listent tout natif. La galerie ne montre que les créatures de la campagne, alors que la pastille reste exigée.
- `enemyCatalog.json` n'est surveillé par aucun test : oubli silencieux. Les sommes de `/home/user/PlatformGame/tests/test_new_badges.cpp:223` et `:228` cassent si l'on ajoute succès ou récompenses ; `/home/user/PlatformGame/tests/test_folder_list.cpp:198` si l'on ajoute une famille.

## 4. Exemples à copier

1. Simple : `/home/user/PlatformGame/tools/contentgen/enemies.py` et `/home/user/PlatformGame/data/enemies/dragonnet_braise.json`.
2. Boss et escorte : `/home/user/PlatformGame/tools/contentgen/phenix.py` (structure du script seulement).
3. Famille complète : `/home/user/PlatformGame/tools/contentgen/drakonys.py`, `/home/user/PlatformGame/data/enemies/dragon_braise.json`, et la liste des fichiers du commit `f143da21` (`git show --stat f143da21`).

Non vérifié : aucun test lancé (lecture seule, build en cours), les échecs annoncés sont lus dans le code ; l'extinction des pastilles et la proposition ×4 sur le site ne sont pas étudiées.
Risque principal : les tests de lieux et d'échos, sans exemption pour l'Outremonde.