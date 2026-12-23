## 1. Ce qui existe

**Trois fichiers par ennemi natif, aucune déclaration ailleurs.**
- Définition `/home/user/PlatformGame/data/enemies/<id>.json` (`"format": "cosmic.enemy"`), animation `/home/user/PlatformGame/assets/animations/<id>.json`, planche `/home/user/PlatformGame/assets/sprites/enemies/<id>.png`. Lien : `"animation": "animations/<id>.json"`, puis dans l'animation `"texture": "sprites/enemies/<id>.png"`. 146 définitions, dont 79 sans bloc `boss`.
- Chargement : `ContentDatabase::loadEnemiesFrom` (`/home/user/PlatformGame/game/content/ContentDatabase.cpp` l.137-160, appelé l.49) lit chaque `*.json` du dossier (non récursif) dont `format` vaut `cosmic.enemy` ; la clé est le champ `id`, pas le nom du fichier. Ni index, ni champ `planet`, ni catégorie.
- Palette de l'éditeur : le dossier d'un ennemi est sa `family`, ou « Boss » (`folders::enemyFolder`, `/home/user/PlatformGame/ui/widgets/FolderList.cpp` l.177-187 ; appelé par `/home/user/PlatformGame/editors/level_editor/LevelEditorLayout.cpp` l.419-422, l'éditeur d'entités et `/home/user/PlatformGame/ui/screens/AdminEnemies.cpp`). Aucun champ ne porte un « monde » : une palette « Outremonde » exige du C++ (et `/home/user/PlatformGame/tests/test_folder_list.cpp` l.190-197).

**Champs et défauts** (`/home/user/PlatformGame/game/enemies/EnemyDefinition.h` l.422-536 ; bornes strictes `/home/user/PlatformGame/game/enemies/EnemyPackage.cpp` l.41-96) : `id` (3 à 40 caractères `a-z 0-9 _`), `name`, `description`, `family` (`ground, robot, flying, turret, fast, heavy, caster, miniboss`), `animation`, `size` [14,10] (boîte de collision), `scale` 1 (dessin seul), `hp` 2, `contactDamage` 1 (toutes les 0,5 s), `speed` 40, `chaseSpeedMultiplier` 1.6, `flying` false, `knockbackResist` 0 (dès 0,75 un coup ne l'étourdit plus), `detectionRange` 140, `attackRange` 28, `loseRange` 260, `needsLineOfSight` true, `movement` patrol, `reaction` chase, `fleeHealthRatio` 0, `fleeMaxDistance` 88, `preferredDistance` 110, `hopVelocity` 220, `attacks` (48 au plus), `powers`, `damageMultipliers`, `rewards` (score 100, `drops`), `deathSpawn`, `light`, `tint`, `variantOf`, `sounds`, et les blocs de mécaniques `egg, enrage, fuse, bounce, link, frontShield, disguise, totem, shadow, packLeader, packId, stealPower, armorPlates, phase, pullAura, mount`.

**Comportements : aucun champ `behavior` ni `ai`.** Tout se compose (`/home/user/PlatformGame/game/enemies/Enemy.cpp`) :
- `movement`, au repos (`stepIdle` l.459) : `patrol` (va-et-vient de ± `patrol` px autour du point de pose, demi-tour au vide et au mur), `guard` (immobile, se retourne toutes les 2,2 s), `idle` et `stationary` (immobiles), `fly` (plane en sinusoïde), `hop` (bond toutes les 0,9 s), `bounce` (balle, avec le bloc `bounce`).
- `reaction`, joueur repéré (`stepEngaged` l.519) : `chase` (vitesse × `chaseSpeedMultiplier`), `keepDistance` (recule sous 0,8 × `preferredDistance`, avance au-delà de 1,3 ×), `guardZone` (ne poursuit qu'à moins de 1,5 × `patrol` de son origine), `none`.
- Détection (`sense` l.163) : distance ≤ `detectionRange`, puis `loseRange` une fois engagé ; ligne de vue selon `needsLineOfSight` ; abandon après 2,5 s sans voir.
- Gravité commune et fixe (`kGravity` 900, `kMaxFall` 420, l.15-16) ; `flying: true` la supprime.
- `powers`, chacun avec `enabled` : `teleport` (`cooldown` 4, `range` 110 ; un terrestre s'enfouit), `defend` (`duration` 1.2, `cooldown` 3.5), `reinforcements` (`radius` 220).
- Attaques (`AttackDef`, même en-tête l.70-175) : `telegraph` 0.5, `active` 0.2, `recover` 0.5, `cooldown` 1.5, `damage` 1, `range` 28, tirage pondéré par `weight` (`/home/user/PlatformGame/game/enemies/EnemyAttacks.cpp` l.33). 39 types ; les natifs ordinaires n'emploient que `melee, lunge, projectile, spread, arc, slam, charge, summon`.
- « Dormant », distance de patrouille et orientation sont des propriétés de l'objet de niveau `enemy` (`/home/user/PlatformGame/game/levels/ObjectTypes.cpp` l.1050-1053 : `enemy`, `faceLeft`, `patrol` 96, `dormant`, `boss`) ; réveil par les actions `spawn, activate, wake, enable` (`/home/user/PlatformGame/game/gameplay/entities/ZoneEntities.cpp` l.465).

**Clips obligatoires** : `idle`, `hurt`, `death` ; `move`, `walk` ou `run` sauf `stationary` ; `telegraph` et `attack` (ou les noms de `telegraphAnim` et `attackAnim`) ; `teleport_out` et `teleport_in` pour un téléporteur terrestre ; `defend` si `defend`. Un événement `sfx:<nom>` joue `sounds/<nom>.wav` ; je n'ai trouvé aucun code ennemi qui lise `hit` ou `fire` (le rythme vient des durées de l'attaque).

**Données pures** : toute combinaison ci-dessus, planches, clips, teinte. **C++ nécessaire** : nouveau `movement`, `reaction` ou type d'attaque, gravité propre, nouvelle mécanique, nouvelle palette.

## 2. Recette

1. Planche et animation : un générateur calqué sur `/home/user/PlatformGame/tools/assetgen/characters/drakonys_sheets.py` (classe `Sheet` de `/home/user/PlatformGame/tools/assetgen/characters/sheet.py` : une rangée par clip, écrit PNG et JSON). Son option `--scale 4 --out DIR` produit la version ×4 hors de `assets/`.
2. Définition : par convention un script, ici `/home/user/PlatformGame/tools/contentgen/outremonde.py` (à créer), calqué sur `/home/user/PlatformGame/tools/contentgen/drakonys.py` (fonction `enemy(...)` l.48, écriture l.566-569), lancé depuis la racine : `python3 tools/contentgen/outremonde.py`.
3. Placement : listes `GROUND_EASY`, `GROUND_HARD`, `FLYING` de `/home/user/PlatformGame/tools/levelgen/outremonde.py` l.291-293, posées par `L.enemy(kind, x, y_ground, patrol_tiles, face_left, dormant, boss)` (`/home/user/PlatformGame/tools/levelgen/levelkit.py` l.551, qui lit `size` dans la définition : la créer d'abord) ; puis `python3 tools/levelgen/outremonde.py`.
4. Traduction : `python3 tools/i18n/extract.py --todo <fichier>`, remplir l'anglais, `--merge <fichier>` (`name`, `description` et noms d'attaques sont extraits).
5. Règles du serveur : `COSMIC_WRITE_ENEMY_FORMAT=1 cosmic_tests "server keeps"` réécrit `/home/user/PlatformGame/server/src/enemyFormat.json`.
6. Tests, le build en cours terminé : `/home/user/PlatformGame/tests/test_content.cpp`, `/home/user/PlatformGame/tests/test_enemy_package.cpp`, `/home/user/PlatformGame/tests/test_asset_catalog.cpp`, `/home/user/PlatformGame/tests/test_i18n.cpp`.

## 3. Pièges

- Lecture tolérante : un champ mal orthographié ou une valeur d'énumération inconnue est ignoré sans message (défaut appliqué), et le test strict relit `toJson()`, pas le fichier : personne ne le verra.
- Ce test (`/home/user/PlatformGame/tests/test_enemy_package.cpp` l.195-201) refuse `hp` < 1 et tout effet, son, projectile ou entité inconnus.
- `/home/user/PlatformGame/tests/test_content.cpp` l.41 : planche, clips, sons, `summonId`, `deathSpawn.id` doivent exister ; écrire les invoqués avant les invocateurs, jamais soi-même.
- « server keeps » (`test_enemy_package.cpp` l.503) échoue à chaque nouvelle animation native tant que l'étape 5 n'est pas faite.
- `reaction: "flee"` ne fait pas fuir (même code que `none`, `Enemy.cpp` l.651) : la fuite se règle par `fleeHealthRatio` > 0.
- Un volant en `patrol` reste sur place : `movement: "fly"`. `scale` n'agrandit pas la boîte. `bounce` exige `movement: "bounce"` ; `egg` exclut `link`.
- Aucun natif ne porte `egg`, `enrage`, `fuse`… (seulement `mount` ×4 et `deathSpawn` ×3) : seuls les 12 paquets de `/home/user/PlatformGame/tests/data/enemies/` les portent. `guardZone`, `idle`, `bounce` : aucun natif non plus.
- Planche : RGBA 8 bits, largeur = `frameWidth` × plus grand `count`, hauteur = `frameHeight` × nombre de rangées. Limites des paquets : planche de 2048 px, image de 256 px.
- Déterminisme : l'empreinte d'un niveau contient les définitions de ses ennemis (`/home/user/PlatformGame/game/online/LevelFingerprint.cpp` l.67-69). Ajouter un natif ne change rien ; en modifier un existant invalide les records de ses niveaux. Toute règle C++ nouvelle fait passer `kSimulationVersion` (35, `/home/user/PlatformGame/game/online/LevelFingerprint.h` l.25) et les empreintes de `/home/user/PlatformGame/tests/test_determinism.cpp`.
- Ne jamais reprendre un id natif ; `tutorial` et `raid` sont réservés.

## 4. Exemples à copier

1. Le plus simple : `/home/user/PlatformGame/data/enemies/glowmite.json` et `/home/user/PlatformGame/assets/animations/glowmite.json` (marcheur : `patrol`, `chase`, une `melee`).
2. Plante fixe : `/home/user/PlatformGame/data/enemies/sporeflower.json` (`stationary`, `none`, `speed` 0, tir `arc`). Volant tireur : `/home/user/PlatformGame/data/enemies/dragonnet_braise.json` (`fly`, `keepDistance`, `projectile` avec `origin`).
3. Les plus riches : `/home/user/PlatformGame/data/enemies/burrower.json` (`powers.teleport`, deux attaques) et `/home/user/PlatformGame/data/enemies/drake_coureur.json` (`charge`, bloc `mount`). Commentées : `/home/user/PlatformGame/docs/ENEMY_FORMAT.md` § 8.1 et 8.2.

Côté phénix : `/home/user/PlatformGame/tests/data/enemies/mini_phenix.cenemy` est un ennemi ordinaire (volant tireur, `egg` : son œuf éclot en rage), écrit par `/home/user/PlatformGame/tools/assetgen/enemy_packages.py` l.633 ; le Phénix Stellaire est un giga-boss, à reprendre pour le style seul.

Non lu : le code d'exécution des mécaniques et des projectiles (`/home/user/PlatformGame/game/enemies/EnemyMechanics.cpp`, `/home/user/PlatformGame/game/enemies/ShotRules.cpp`) ni `/home/user/PlatformGame/docs/ASSET_SPEC.md` § 22 (versions ×4) ; `docs/OUTREMONDE.md`, cité par le générateur, n'existe pas.
Aucun test lancé (build en cours) : les étapes 5 et 6 restent à constater ; allonger les listes de l'étape 3 peut décaler les tirages `random` du générateur (non vérifié).