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
`editors/enemy_editor/EnemyEditorPublish.cpp` (publication), `ui/screens/AdminEnemies.*` (onglet),
`game/online/EnemySync.*` (téléchargement), `game/online/EnemyChanges.*` et `ui/screens/AssetUpdateScene.*`
(la fenêtre « Nouvelles entités natives », § 6).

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

L'Outremonde (2.224) n'est pas un niveau du contenu et n'a pas de classement : ses fichiers (identifiants
`outremonde` et `outremonde_antichambre`) jouent la révision courante de chaque entité native, la plus récente du
serveur que ce jeu a reçue (`ContentDatabase::setNativeCurrent`, donnée par `EnemyRevisionStore::applyCreated` à
chaque lecture du manifeste, au démarrage et à chaque installation). Une révision publiée depuis ce jeu y est jouée
dès la partie suivante ; ailleurs, dès que le jeu l'a téléchargée. Avant la 2.224, l'Outremonde jouait toujours la
définition livrée, même après une publication du site.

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
| GET | `/enemies/revisions` (public) | `{ format: "cosmic.enemy_revisions", enemies: [{ enemy_id, current, revisions: [{ revision, sha256, size, min_game_version, path, levels: [{ level_id, records: "reset"\|"keep" }] }] }] }` (`levels`, 2.150 : le choix des records de chaque niveau republié, § 6 ; un jeu d'avant l'ignore) |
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
avec son animation et sa planche, puis téléchargée par chaque jeu (fenêtre « Nouvelles entités », § 6). Elle a des
révisions comme une native (sa révision 1 est sa création ; *Remplacer*, *Modifier le code* et *Publier…*
depuis son éditeur ajoutent les suivantes) ; les niveaux non liés jouent sa révision actuelle, une révision
de la campagne liée (`metadata.enemyRevisions`) garde la sienne. Son identifiant n'est jamais celui d'une
native (`409 NATIVE_ENTITY`) ni pris deux fois (`409 ENEMY_EXISTS`). Le manifeste public les liste avec
`created: true`, leur nom, l'animation de chaque révision et la liste `assets` ; un jeu d'avant les ignore.

*Supprimer…* ([../ENEMY_FORMAT.md](../ENEMY_FORMAT.md) § 1) en fait une pierre tombale (`enemy_deletions`,
migration `0252_enemy_deletions.sql`) : ses révisions et ses fichiers restent, le manifeste ne la liste plus et
donne la liste `deleted`, et chaque niveau (campagne modifiée en ligne, communauté) qui la place reçoit une
nouvelle version sans ses objets dans le même lot, ses anciennes versions intactes. Journal : `admin_enemy_deleted`.

## 6. La fenêtre « Nouvelles entités natives » (2.150)

Ce que le jeu télécharge des entités (natives modifiées, entités créées en ligne) passe par **la même
fenêtre** que les textures remplacées ([../ASSET_OVERRIDES.md](../ASSET_OVERRIDES.md) § 6,
`ui/screens/AssetUpdateScene`) ; l'ancien écran « Nouveaux contenus » (`ContentSyncScene`) n'existe plus.

**Quand.** Au même **moment sûr** que les textures (`GameServices::atSafeMoment`, `openAssetUpdateIfDue`) :
un menu de la liste (menu principal, carte des planètes, niveaux d'une planète, paramètres, succès,
collection, notifications, ADMINISTRATION hors TAS), rien en cours. Jamais pendant un niveau, un raid,
une partie en coopération, un replay, un film, le TAS ou un éditeur ; pas non plus sur les résultats d'un
niveau (le monde du niveau tourne encore dessous) : la fenêtre attend le menu suivant. Rien n'est
téléchargé avant qu'elle soit ouverte (`EnemySync::open`), et une révision n'est donnée au contenu
qu'à un moment sûr (aucun niveau joué). Le jeu reste jouable sans compte et sans Internet.

**Ce qu'elle montre.** Titre « Nouvelles entités natives » (« Nouvelles entités » avec une entité créée en
ligne ; « Nouvelles entités et textures » avec des textures : deux onglets), « L'équipe a modifié N
entités du jeu… ». À droite, la liste : nom, catégorie (« Ennemis · Sylvanox », « Boss · Glacior » : la
planète des niveaux de la campagne républiés avec elle), état (« En attente », un pourcentage,
« Vérification… », une coche une fois installée, « Refusé », « Échec »). À gauche, l'entité choisie :

* **CE QUI CHANGE** (`enemychanges::compare`) : points de vie, vitesse (px/s), puis les dégâts et la
  recharge (secondes) de chaque attaque, appariées par leur identifiant, **avant** (la définition jouée
  jusque-là : la plus récente révision gardée, sinon celle du jeu) → **après** (la révision installée).
  Les valeurs changées sont mises en avant, les autres plus pâles ; si tout ne tient pas, les valeurs
  inchangées sont laissées de côté d'abord (comptées : « 17 valeurs inchangées non affichées »). Les
  nombres sont lus dans les définitions, jamais calculés ni devinés. Une entité créée en ligne nouvelle
  pour ce jeu n'a pas d'« avant » : la fenêtre le dit (« rien à comparer »). D'autres réglages changés
  (comportement, apparence…) sont signalés sans détail ;
* **Records des niveaux où il apparaît** : « remis à zéro », « gardés » ou « remis à zéro dans 2 niveaux
  sur 5 » (le choix de l'administrateur à la publication, donné par le manifeste : `levels`). Remis à
  zéro, les anciens classements restent archivés par le serveur ; gardés, le record et les classements
  restent valables. Un serveur d'avant 2.150 ne donne pas ce choix : la ligne n'est pas affichée.

Sous la carte, ce qui reste exact, vérifié dans le code : les **défis déjà tirés** gardent la version de
leurs niveaux, donc l'ancienne définition (§ 2) ; un **replay** ou un **fantôme** d'une autre version
d'un niveau n'est jamais rejoué avec la nouvelle (refusé seul, sa trajectoire enregistrée dans une
comparaison, marqué « autre version »). Une entité créée en ligne peut changer un niveau de la communauté
qui n'est lié à aucune révision : la phrase sur les défis n'est alors pas écrite.

**La suite.** Une barre (les octets reçus de toutes les révisions, puis la vérification sur un fil de
travail : SHA-256, et pour une entité créée en ligne toutes les règles d'un import) et un pied de
fenêtre. « Continuer » quand tout est installé (une révision refusée garde l'ancienne version). Un
téléchargement raté (réseau, serveur) ou 30 s sans progrès : « Réessayer » (les révisions ratées sont
redemandées) ou « Jouer avec l'ancienne version » (ce qui est installé reste ; la prochaine lecture du
manifeste réessaie). Clavier, manette et souris ; mise en page mesurée, vérifiée de 960 × 540 à
1920 × 1080 en français et en anglais (`tests/test_enemy_update_modal.cpp`).

---

[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)
