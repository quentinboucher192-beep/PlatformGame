[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)

# Entités natives modifiées par un admin (2.46)

<p align="center"><img src="../media/enemy_editor.png" width="720" alt="L'éditeur d'ennemis, où un admin modifie une entité native avant de la publier"></p>

Les entités natives (ennemis et boss livrés avec le jeu, `data/enemies`) sont en lecture seule
dans l'éditeur d'ennemis du joueur (EN LIGNE › ATELIER). Un compte admin les modifie dans
ADMINISTRATION › **Ennemis** et publie une **révision** de leur définition, sans mise à jour du
jeu. La liste de l'onglet est rangée en **dossiers** par catégorie (chaque famille, *Boss*, *Pas encore
téléchargées* pour une entité créée en ligne que ce jeu n'a pas encore), dans l'ordre alphabétique à
l'intérieur ; chaque dossier s'ouvre ou se ferme par son en-tête (clic, Entrée, A), son état gardé d'une
session à l'autre ([../EDITORS.md](../EDITORS.md), *Bibliothèque : dossiers*).

Code : `server/src/enemyRevisions.ts` (routes), `server/migrations/0088_enemy_revisions.sql`,
`server/src/enemyCatalog.json` (copie des entités natives, `node scripts/enemies-catalog.mjs`),
`game/online/EnemyRevisions.*` (révisions gardées par le jeu), `game/online/EnemyPublication.*`
(préparation des niveaux), `editors/enemy_editor/EnemyEditAccess.*` (lecture seule),
`editors/enemy_editor/EnemyEditorPublish.cpp` (publication), `ui/screens/AdminEnemies.*` (onglet).

## 1. Une révision d'entité = une révision de chaque niveau qui l'utilise

L'empreinte classée d'un niveau contient les définitions de ses ennemis : changer une entité
change le contenu de chaque niveau de la campagne qui l'utilise (placée, ou amenée par une autre
entité : invocation, division…). Une publication est donc **un seul lot** côté serveur :

- la révision de l'entité (numéro `MAX + 1`, calculé par le serveur), sa définition gardée
  octet pour octet dans le bucket R2 privé (`enemies/<id>/<révision>-<sha256>.json`) ;
- pour chaque niveau concerné, sa révision suivante (même contenu, `metadata.revision` augmenté)
  dont le fichier porte la **liaison** `metadata.enemyRevisions` (`{"<id>": <révision>}`, pour
  toutes les entités natives qu'il joue à leur révision en ligne), qui fait partie de son
  empreinte ; sa note de difficulté est recalculée. Ce sont des révisions de campagne comme les
  autres ([CAMPAIGN_REVISIONS.md](CAMPAIGN_REVISIONS.md)) : manifeste, fichiers, historique de
  l'onglet Campagne.

**Choix des records, niveau par niveau** : avant d'envoyer, l'admin voit la liste des niveaux
qui utilisent l'entité (nom, planète, révision actuelle → nouvelle, nombre de meilleurs temps,
exemplaires placés) avec une case **« Réinitialiser les records »** par niveau (cochée par
défaut ; *Tout cocher* / *Tout décocher*) :

| Case | Effet |
|---|---|
| cochée (`records: "reset"`) | la révision du niveau a ses propres classements ; ceux d'avant restent archivés sous leur empreinte |
| décochée (`records: "keep"`) | les meilleurs temps et les classements de la semaine sont reportés (règle « Garder » des révisions de campagne) |

## 2. Replays exacts : jamais de définition globale

Le jeu garde **toutes** les révisions d'entités téléchargées (`<dossier utilisateur>/online/enemies/`).
Une révision d'entité n'est jouée que par les révisions de niveau liées à elle
(`ContentDatabase::enemyFor`) : une ancienne révision d'un niveau (record archivé, replay,
fantôme, défi déjà commencé) garde la définition avec laquelle elle a été publiée. Les niveaux de
la communauté et ceux du joueur gardent les définitions livrées avec le jeu (leurs records ne
changent pas). Aucune règle de simulation ne change (`kSimulationVersion`, `kRankingGeneration`).

Au démarrage (et toutes les 30 minutes en ligne), le jeu lit `/enemies/revisions` **avant**
`/campaign/revisions`, télécharge les révisions qui lui manquent, vérifie leur SHA-256 et leur
format, puis vérifie chaque révision de niveau avec les définitions auxquelles elle est liée.
Hors ligne, tout ce qui a été téléchargé reste joué. Une révision faite par un jeu plus récent
n'est pas utilisée.

Une version du jeu qui change la génération des empreintes (`kRankingGeneration`, 2.112) rend ces
révisions de niveau injouables : leur fichier s'y imprime autrement, le jeu joue son niveau livré.
L'enregistrement de ses niveaux rend alors courant le niveau livré, sous le numéro libre suivant
([CAMPAIGN_REVISIONS.md § 6](CAMPAIGN_REVISIONS.md)) ; pour retrouver la modification de l'entité,
la republier depuis ce jeu (nouvelle révision de l'entité et des niveaux qui l'utilisent).

## 3. Contrôles du serveur (jamais de confiance au client)

Rôle admin vérifié à chaque requête (`requireAdminRole` : `404` pour un autre compte, `401` sans
session). L'entité doit être une entité native du jeu (`enemyCatalog.json`, sinon `404
ENEMY_NOT_FOUND`) ; la définition (≤ 256 Kio) : JSON, format `cosmic.enemy`, cet identifiant, un
nom, une animation, `hp` de 1 à 10 000 000, chaque nombre fini et borné, listes et objets de
taille raisonnable (`422 DEFINITION_INVALID`). Chaque niveau (60 au plus) est vérifié comme une
révision de campagne (fichier, manifeste, empreinte déjà utilisée) et sa liaison doit nommer la
nouvelle révision de l'entité et, pour les autres, des révisions qui existent (`422
LEVEL_INVALID`). `base_revision` et chaque `base_version` doivent être les révisions en ligne :
sinon `409 BASE_CHANGED`, vérifié une seconde fois **dans** le lot (colonne `base_checked`) pour
que deux admins ne s'écrasent jamais. Publications et refus sont inscrits au Journal (filtre
« Ennemis » : qui, quand, entité, révision, niveaux et choix des records, meilleurs temps
reportés).

## 4. Routes

| Méthode | Route | Corps / réponse |
|---|---|---|
| GET | `/admin/enemies` | `{ enemies: [{ enemy_id, name, current: { revision, published_by, published_at } \| null, revisions }] }` |
| GET | `/admin/enemies/{id}/revisions` | `{ enemy_id, current_revision, next_revision, current_revisions, levels: [{ level_id, name, planet_id, version, next_version, content_hash, bests }], revisions: [{ revision, is_current, sha256, size, published_by, published_at, levels }] }` |
| POST | `/admin/enemies/{id}/revisions` | `{ definition, base_revision, game_version, levels: [{ level_id, base_version, records, level_file, manifest, rating? }] }` → `201 { enemy_id, revision, sha256, size, path, levels: [{ level_id, version, content_hash, records, carried_bests, file }] }` |
| GET | `/enemies/revisions` (public) | `{ format: "cosmic.enemy_revisions", enemies: [{ enemy_id, current, revisions: [{ revision, sha256, size, min_game_version, path }] }] }` |
| GET | `/enemies/{id}/revisions/{revision}/file` (public) | la définition, en-têtes `x-content-sha256`, `x-enemy-revision` ; `404 REVISION_NOT_FOUND` |
| POST | `/admin/enemies` | `{ definition, animation?, sprite? (base64), base_revision, origin, game_version }` → `201 { enemy_id, revision, sha256, size, path, animation, assets }` : une entité créée en ligne (ci-dessous) |
| GET | `/admin/enemies/{id}/usage` | où une entité créée en ligne est utilisée : `{ campaign: [{ level_id, name, version, next_version, content_hash, objects, bests }], community: [{ level_id, title, author, version, next_version, level_hash, objects, extreme }], used_by: [{ enemy_id, name }] }` ; une native : `409 NATIVE_ENTITY` |
| POST | `/admin/enemies/{id}/delete` | `{ confirm (son id), game_version, campaign: [{ level_id, base_version, level_file, manifest, rating? }], community: [{ level_id, base_version, package (base64), level_hash, race? }] }` → la pierre tombale et la nouvelle version de chaque niveau qui la place (`enemyDeletion.ts`) ; `409 NATIVE_ENTITY`, `ENEMY_DELETED`, `ENEMY_IN_USE`, `USAGE_CHANGED`, `BASE_CHANGED` ; `422 LEVEL_INVALID` |
| GET | `/enemies/assets/{animation\|sprite}/{nom}` (public) | une animation ou une planche d'une entité créée en ligne, en-tête `x-content-sha256` ; `404 ASSET_NOT_FOUND` |

Une entité ajoutée au jeu doit être recopiée dans `enemyCatalog.json`
(`node scripts/enemies-catalog.mjs`) avant de pouvoir être publiée.

## 5. Entités créées par un admin

ADMINISTRATION › Ennemis crée aussi des entités **qui ne sont pas dans le jeu** : *Créer nouveau*,
*Dupliquer*, *Importer…* (paquet `.cenemy`, ses trois fichiers glissés ou choisis un par un, un dossier qui
les contient, définition collée) ; *Exporter* écrit le paquet et un dossier de ses trois fichiers. Chacune est vérifiée par le
jeu puis par le serveur avec les mêmes règles ([../ENEMY_FORMAT.md](../ENEMY_FORMAT.md)), publiée en ligne
(`POST /admin/enemies`, tables `enemy_creations` et `enemy_assets`, migration `0260_enemy_creations.sql`)
avec son animation et sa planche, puis téléchargée par chaque jeu (écran « Nouveaux contenus »). Elle a des
révisions comme une native (sa révision 1 est sa création ; *Remplacer*, *Modifier le code* et *Publier…*
depuis son éditeur ajoutent les suivantes) ; les niveaux non liés jouent sa révision actuelle, une révision
de la campagne liée (`metadata.enemyRevisions`) garde la sienne. Son identifiant n'est jamais celui d'une
native (`409 NATIVE_ENTITY`) ni pris deux fois (`409 ENEMY_EXISTS`). Le manifeste public les liste avec
`created: true`, leur nom, l'animation de chaque révision et la liste `assets` ; un jeu d'avant les ignore.

*Supprimer…* ([../ENEMY_FORMAT.md](../ENEMY_FORMAT.md) § 1) en fait une pierre tombale (`enemy_deletions`,
migration `0252_enemy_deletions.sql`) : ses révisions et ses fichiers restent, le manifeste ne la liste plus et
donne la liste `deleted`, et chaque niveau (campagne modifiée en ligne, communauté) qui la place reçoit une
nouvelle version sans ses objets dans le même lot, ses anciennes versions intactes. Journal : `admin_enemy_deleted`.

---

[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)
