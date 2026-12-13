[← Retour à l'accueil (README)](../README.md)

# Textures remplacées depuis le site de gestion (2.149, côté jeu)

Le site de gestion ([online/SITE.md](online/SITE.md)) permet à l'équipe de **remplacer une texture du
jeu sans recompiler** : une image PNG du dossier `assets/`, remplacée par une autre **de la même taille
exacte** (largeur × hauteur). Ce document décrit ce que fait le jeu ; le serveur (routes, statuts,
migration 0323) est décrit avec le site.

* Seules les **textures** (PNG) : ni sons, ni musiques, ni polices, ni données (JSON).
* **Affichage seulement** : la simulation (120 Hz, déterministe) et les replays ne lisent aucune image
  (voir « Sécurité de la simulation »). Un remplacement ne change ni les records, ni les replays, ni les
  empreintes des niveaux ; `kSimulationVersion` ne change pas.
* Le jeu reste jouable **sans compte et sans Internet** : ce qui est déjà copié sur le PC est appliqué au
  démarrage, même hors ligne ; une mise à jour impossible laisse l'ancienne version.

## 1. Sécurité de la simulation (fichiers verrouillés)

Recherche faite pour 2.149 dans tout le code du jeu (`IMG_Load`, `pngSize`, `width()`/`height()` des
textures, boîtes visibles des planches) :

| Lecture d'une image | Qui la lit | Pour quoi |
|---|---|---|
| `ResourceManager` (textures, planches) | rendu | affichage |
| `GameRenderer::outlineOf` | rendu | contour des sprites (cache par fichier) |
| `ResourceManager::visibleBox` | HUD, Statistiques | affichage |
| `SuitTextureCache` (`sprites/player/nova.png`) | menus, rendu | combinaisons créées en ligne |
| `TeamArrows`, `ShieldPower::render`, `PlayerActions` (taille de l'image de Nova) | rendu | affichage (commenté « Display only ») |
| `CreationImages`, `EnemyPackage`, `AssetPreview`, `Thumbnail`, `CollectionScene`, éditeurs | interface, outils | aperçus, exports, vérification de paquets en ligne |
| `ui/online/OnlineWidgets.cpp` : `online/earth_countries.png` | globe de Cosmic Online | **données** : la couleur de chaque pixel est l'indice d'un pays (survol, clic), jamais dessinée |

Les boîtes de collision (hitparts), les matériaux et les niveaux sont des **JSON**, lus par la
simulation, jamais remplaçables ici. Les tests qui comparent ces boîtes aux sprites
(`test_raid_hitbox_sprites`, `test_hitparts_classics`) lisent les fichiers installés.

Résultat : **aucune image n'est lue par la simulation ni par les replays**. Une seule image est lue comme
des données : la carte des pays du globe. Le catalogue (`--asset-catalog`, `game/content/AssetCatalogJson`)
écrit pour chaque asset un champ `locked` : `null`, ou la raison — `"simulation"` (aucune aujourd'hui),
`"data"` (`online/earth_countries.png`). `tools/assets/pack_assets.py` le reprend dans le manifeste
([ASSET_PACK.md](ASSET_PACK.md)) ; le serveur refuse le remplacement d'un fichier verrouillé ; le jeu
l'ignore de toute façon (`assetovr::lockedReason`, `assetovr::replaceable`).

Une image ajoutée plus tard et lue par la simulation devra être ajoutée à `lockedReason` avec la raison
`"simulation"` (et sa lecture documentée ci-dessus).

## 2. Ce que le jeu garde : `<dossier du joueur>/asset_overrides/`

```
asset_overrides/
  index.json        { "format": "cosmic.asset_overrides", "version": 1,
                      "generation", "etag", "etagFor",
                      "files": [ { "path", "revision", "sha256", "baseSha256", "trial", "date", "by",
                                   "bytes", "width", "height", "file" } ] }
  files/<k>-<sha>.png   les remplacements (k : les 16 premiers chiffres hexadécimaux du SHA-256 du
                        chemin de l'asset ; <sha> : le SHA-256 du fichier — un nom jamais réutilisé
                        pour d'autres octets)
  incoming/             les téléchargements en cours (un « .part » renommé une fois complet)
  originals.json        le SHA-256 des originaux installés qui sont remplacés, gardé par taille et date
```

* Toute écriture passe par un fichier temporaire puis un renommage (jamais un demi-fichier).
* `generation`, `etag`, `etagFor` : la liste du serveur appliquée **en entier** la dernière fois, son
  ETag (renvoyé en `If-None-Match`) et le compte avec lequel elle a été lue. L'ETag n'est gardé que si ce
  que le PC tient est exactement la liste du serveur (un fichier refusé l'efface : la liste est relue en
  entier la fois suivante).

## 3. Les vérifications (jamais confiance au serveur)

Avant d'être dessiné, au démarrage (sur un fil de travail) comme à chaque mise à jour, chaque fichier
est vérifié (`assetovr::check`) :

1. son **SHA-256** est celui annoncé par la liste, son poids aussi ;
2. c'est un **PNG** de la **taille annoncée** ;
3. l'original installé existe, a **la même taille**, et son SHA-256 est le **`baseSha256`** de la
   liste : sinon le jeu installé est une autre version que celle pour laquelle le remplacement a été
   fait, et ce remplacement est **ignoré** (l'original reste dessiné).

Le SHA-256 des originaux n'est calculé que pour les chemins remplacés, et gardé par taille et date
(`originals.json`) : un original n'est relu que s'il a changé (mise à jour du jeu). Un fichier abîmé sur
le disque est écarté au démarrage (l'index réécrit sans lui).

Le décodeur est le même des deux côtés : le serveur valide avec stb_image, et le jeu lit ses PNG par
SDL3_image 3.4 (moteur STB, sans libpng ni WIC), qui passe par `SDL_LoadPNG_IO` de SDL 3.4, donc par
stb_image lui aussi. Les PNG de 16 bits par canal (ramenés à 8 bits) et entrelacés (Adam7) acceptés par
le site sont donc lus par le jeu ; un PNG RGBA 16 bits entrelacé est décodé pixel par pixel et dessiné
dans `tests/test_asset_overrides.cpp`.

## 4. Chargement et rechargement à chaud

`ResourceManager::setDisplayOverrides` (moteur) : chemin de l'asset → fichier du remplacement. Les
remplacements passent **avant** le fichier installé, pour l'affichage seulement (`texture`, `animation`,
`prefetch…`, `pinTexture`, `resolveDisplay`) ; `resolve`/`exists` (exports, paquets, vérifications)
gardent le fichier installé.

Au changement, chaque texture déjà faite pour un chemin changé **garde son objet** (tous ceux qui la
tiennent voient le changement) : elle est reclassée sous son nouveau fichier, ses pixels rendus, puis
relus depuis le nouveau fichier (un fil de travail les décode tout de suite si elle était affichée ;
`reloadsPending` dit ce qui reste). Suivent aussi : les textures épinglées, les boîtes visibles des
planches, le fichier des animations déjà faites (`AnimationSet::textureFile`, donc le contour des
sprites de `GameRenderer`), les décodages et envois en cours de l'ancien fichier (abandonnés). Les
combinaisons créées en ligne relisent la planche de Nova (`SuitTextureCache::reset`), l'icône de la
fenêtre est remise si `ui/app_icon.png` change.

**Ce qui ne se recharge pas à chaud** (relu au prochain lancement ou à la prochaine ouverture) :

* les **vignettes des niveaux** (images rendues et gardées sur le disque, `ui/screens/Thumbnail`) et
  les dessins des niveaux de l'écran Statistiques (cibles de rendu) — Statistiques n'est pas un moment
  sûr, et ces images sont refaites à leur prochaine création ;
* les **morceaux de terrain** déjà cuits d'un monde ouvert (aucun monde n'est ouvert à un moment sûr :
  le niveau suivant les cuit avec les nouvelles tuiles) ;
* **ADMINISTRATION › Assets** et le **Studio de créations** montrent toujours les fichiers **installés**
  (ce sont les originaux qu'ils décrivent) ;
* les polices et l'icône lues au démarrage hors `ResourceManager` (les polices ne sont pas des PNG) ;
* une planche chargée hors du cache du `ResourceManager` par un éditeur ouvert (aucun éditeur n'est
  ouvert à un moment sûr).

## 5. Détection

* **Avec un compte** : `GET /api/v1/social/unread` (toutes les 30 s) donne `assetsGeneration`, un
  compteur global ; une valeur nouvelle, différente de celle de la dernière liste lue, fait relire la
  liste (au plus toutes les 10 s). Un compte ouvert ou fermé relit la liste aussitôt (un administrateur
  reçoit ses propres essais ; ils disparaissent à la déconnexion).
* **Sans compte** (ou serveur plus ancien sans `assetsGeneration`) : la liste au démarrage et au retour
  au menu principal, **au plus toutes les 5 minutes**, avec `If-None-Match` (304 : rien à faire).
* La liste (`GET /api/v1/assets/overrides`, avec la session quand il y en a une) est lue en arrière-plan
  (fil réseau d'`OnlineService`), sans rien dire au joueur ; elle est comparée sur un fil de travail à ce
  que le PC tient (`assetovr::diff`) : seule une **vraie différence** (nouvelle, modifiée, retour à
  l'original, essai ajouté ou terminé) prépare une mise à jour. Une révision renumérotée seule n'en est
  pas une.
* Hors ligne, une lecture ratée est refaite une fois Cosmic Online de nouveau joignable.

## 6. Le « moment sûr » et la fenêtre « Nouvelles textures »

La fenêtre (`ui/screens/AssetUpdateScene`) ne s'ouvre qu'à un **moment sûr** (`assetovr::safeMoment`,
via `GameServices::atSafeMoment` et `openAssetUpdateIfDue`, appelés par `main.cpp`) : chaque écran de la
pile est l'un de ceux-ci (`Scene::safeMomentName`) — menu principal, carte des planètes, niveaux d'une
planète, paramètres, succès, collection, notifications, ADMINISTRATION (sauf la page TAS) — aucun
changement d'écran en cours, aucune partie à plusieurs gardée pour y revenir, aucun texte en cours de
saisie. Donc **jamais** pendant un niveau (même en pause), un raid, une partie en coopération, un salon,
un replay ou un fantôme regardé, un film, une histoire, le TAS ou un éditeur. L'écran des résultats d'un
niveau n'en est pas un non plus : le monde du niveau continue de tourner sous lui ; la fenêtre attend le
menu suivant.

2.150 : c'est **la même fenêtre** que celle des entités changées en ligne (« Nouvelles entités
natives », [online/ENEMY_REVISIONS.md](online/ENEMY_REVISIONS.md) § 6). Quand les deux arrivent
ensemble : titre « Nouvelles entités et textures », deux onglets (« Entités », « Textures », chacun
avec son nombre ; Q / E, LB / RB ou un clic), chacun sa carte et sa liste ; **une** barre (les octets
des deux) et **un** pied de fenêtre ; « Continuer » quand tout est installé, « Réessayer » et « Jouer
avec l'ancienne version » si l'un des deux a échoué.

La fenêtre est **bloquante** (rien dessous ne réagit ; les notifications attendent) :

* titre « Nouvelles textures » (« Essai de textures » quand ce n'est qu'un essai d'administrateur,
  « visible seulement par toi ») ; la liste des fichiers (vignette, nom, ce qui change, état : « En
  attente », « 45 % », « Reçu », « Copié », « Rétabli », « Refusé », « Échec ») ;
* le fichier choisi, **avant / après**, sur un damier (une planche d'animation : sa première image,
  celle du clip « idle » sinon du premier clip) ;
* la barre : les octets reçus, puis la vérification et la copie, puis le rechargement ;
* « Continuer » quand tout est copié et dessiné (les textures changent **pendant** la fenêtre) ;
* en cas d'échec (pas d'Internet, serveur en panne) : « Réessayer » ou « Jouer avec l'ancienne
  version » (rien ne change ; nouvel essai 5 minutes plus tard, au moment sûr suivant) ;
* un fichier refusé par les vérifications garde l'ancienne version de son chemin (les autres
  s'appliquent) et n'est plus proposé pendant la session ;
* les retours à l'original (remplacement retiré, essai terminé) sont montrés aussi, puis l'original est
  redessiné. Un essai terminé (« Terminer l'essai » du site, ou refus) sort de la liste et fait avancer
  `assetsGeneration` : le jeu de l'administrateur revient à la version publiée du chemin (téléchargée
  si besoin), ou à l'original s'il n'y en a pas ;
* un fichier que le serveur ne sert plus (404 `OVERRIDE_NOT_FOUND` : refusé ou retiré entre la liste
  et le téléchargement) : « Réessayer » relit d'abord la liste, la fenêtre revient avec la nouvelle.

Clavier (flèches, Entrée, Échap), manette (croix, A, B) et souris ; tout est mesuré (titre ajusté,
textes coupés ou repliés dans leur place) ; vérifié à 960 × 540 (la plus petite fenêtre), 1280 × 720
et 1920 × 1080 en français et en anglais par `tests/test_asset_overrides.cpp` (et, pour les entités,
`tests/test_enemy_update_modal.cpp`).

## 7. Journal d'ADMINISTRATION

Les actions du site sur les textures (journal « Textures », `kind` « asset ») sont décrites avec leurs
vraies données (`asset: {path, revision, previous_revision, sha256, width, height, scale, bytes}`).
Depuis la 2.151, une révision haute résolution (`scale` 2 ou 4, voir
[online/SITE.md](online/SITE.md) « Haute résolution ») ajoute « ×2 » ou « ×4 » après sa taille réelle :

| Action | Ligne |
|---|---|
| `admin_asset_uploaded` | a proposé la révision N de `chemin` · L × H · (×2 ou ×4) · poids |
| `admin_asset_trial` | essaie la révision N de `chemin` dans son jeu · L × H · (×2 ou ×4) · poids |
| `admin_asset_trial_ended` | a terminé l'essai de la révision N de `chemin` (fin sans décision) |
| `admin_asset_published` | a publié la révision N de `chemin` · L × H · (×2 ou ×4) · poids · remplace la révision M (ou l'original) |
| `admin_asset_rejected` | a refusé la révision N de `chemin` · motif |
| `admin_asset_restored` | a rendu l'original à `chemin` · révision M retirée |

## 8. Fichiers

* `game/content/AssetOverrides.{h,cpp}` : liste du serveur, différences, magasin, vérifications,
  moment sûr (sans réseau ni écran, testable seul) ;
* `game/online/AssetOverrideSync.{h,cpp}` : le service (démarrage, détection, téléchargements, copie,
  application) ;
* `engine/resources/ResourceManager` : `setDisplayOverrides`, `resolveDisplay`, `reloadsPending` ;
* `ui/screens/AssetUpdateScene.{h,cpp}` : la fenêtre (textures et, depuis 2.150, entités) et
  `openAssetUpdateIfDue` ;
* `tests/test_asset_overrides.cpp` : tout ce qui précède, contre un faux serveur.

[← Retour à l'accueil (README)](../README.md)
