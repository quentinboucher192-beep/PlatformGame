[← Retour à l'accueil (README)](../README.md)

# Textures remplacées depuis le site de gestion (2.149, côté jeu)

Le site de gestion ([online/SITE.md](online/SITE.md)) permet à l'équipe de **remplacer une texture du
jeu sans recompiler** : une image PNG du dossier `assets/`, remplacée par une autre **de la même taille
exacte** (largeur × hauteur) ou, depuis 2.151, **2 ou 4 fois plus grande** (§ 8, « Haute résolution »).
Ce document décrit ce que fait le jeu ; le serveur (routes, statuts, migration 0323) est décrit avec le
site.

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
                                   "bytes", "width", "height", "scale", "file" } ] }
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
3. l'original installé existe, le fichier en mesure **×1, ×2 ou ×4** (l'échelle annoncée, § 8), et son
   SHA-256 est le **`baseSha256`** de la liste : sinon le jeu installé est une autre version que celle
   pour laquelle le remplacement a été fait, et ce remplacement est **ignoré** (l'original reste dessiné).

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
* le **Studio de créations** montre toujours les fichiers **installés** (ce sont les originaux qu'il
  décrit) ; **ADMINISTRATION › Assets** montre depuis 2.153 l'image **active** (le remplacement affiché,
  ×2 / ×4 compris, ses vignettes rouvertes quand il change) et dit laquelle (« Version active ») ;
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

## 8. Haute résolution : textures ×2 et ×4 (2.151)

Une texture peut être remplacée par une image **2 ou 4 fois plus grande** que l'original (le même facteur
sur les deux axes) : un dessin lisse fait à la résolution de l'écran. À 1920 × 1080, un pixel du monde
fait 4 pixels de la fenêtre : une image ×4 y est copiée texel pour pixel, tous ses détails visibles.
**Rien d'autre ne change** : la taille logique de la texture reste celle de l'original, et avec elle les
rectangles des planches, les ancres (pivots), les boîtes visibles, les boîtes de touche (des JSON) ; la
simulation ne lit aucune image (§ 1) : `kSimulationVersion`, replays, records et empreintes ne changent pas.

### Échelles acceptées

* **×1, ×2, ×4** (`engine/resources/HighRes.h`), et au-dessus de ×1 seulement si les deux côtés restent
  **≤ 16 384** et l'image **≤ 67 108 864 pixels** (256 Mo une fois décodée ; 2.154, 8192 et
  16 777 216 avant) : les cartes DirectX 11 tiennent 16 384 pixels de côté. Sur les 773 PNG du jeu, les
  773 permettent ×2 (les planches géantes des gigaboss aussi) et 725 ×4. **Une carte qui tient moins**
  (le moteur de rendu le dit : `SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER` ; 8192 s'il ne dit rien) lit
  le fichier à la plus grande échelle qu'elle tient (un ×4 en ×2, sinon ×1 : la taille de l'original
  tient toujours), réduit sur le fil qui le décode comme en mode « Désactivées »
  (`ResourceManager::decideScale`). Les jeux d'avant 2.154 ignorent un élément hors de leurs limites
  (compté dans `skipped`) et gardent l'original de ce chemin. Un ×3, des facteurs différents en largeur et en hauteur, une taille qui n'est
  pas un multiple de l'original : refusés.
* **La liste du serveur** donne `scale` (1, 2 ou 4) ; `width` et `height` sont la vraie taille du PNG.
  Absent : 1 (tous les serveurs d'avant). Un élément d'échelle inconnue, d'une taille qui n'en est pas
  le multiple ou hors des limites est ignoré (`assetovr::readServerList`, compté dans `skipped`).
* **Les anciens jeux n'en reçoivent jamais** : le jeu 2.151 demande
  `GET /api/v1/assets/overrides?scales=1,2,4` (`AssetOverrideSync::kListRoute`) ; sans `scales`, le serveur
  laisse de côté les échelles au-dessus de ×1, et les jeux 2.149 et 2.150 gardent l'original de ces
  chemins. L'ETag dépend des échelles demandées ; `assetsGeneration` ne change pas.
* **L'index du PC** garde `scale` pour chaque fichier ; un index écrit avant 2.151 (sans `scale`) se lit
  ×1, comme avant.

**Vérifications** (`assetovr::check`, § 3) : la taille de l'original est lue dans le fichier installé, et le
fichier reçu doit en être exactement ×1, ×2 ou ×4 — l'échelle annoncée. Les refus, dans la fenêtre
« Nouvelles textures » : « Image de L × H : une texture de remplacement mesure ×1, ×2 ou ×4 de
l'original (l × h). », « Image de L × H : trop grande pour une texture ×4 (16 384 pixels de côté et
67 108 864 pixels au plus). », « Image ×2 de l'original, annoncée ×4. ». `assetovr::applicable` écarte
de même un fichier dont l'échelle sur l'original installé n'est pas celle annoncée.

### Le dessin : un seul endroit change d'échelle

* **La texture porte son échelle** (`Texture::scale`) : `width()` / `height()` restent la taille logique
  (celle de l'original : le PNG divisé par l'échelle) ; `pixelWidth()`, `pixelHeight()` et `bytes()`
  comptent ses vrais texels. Tout le code du jeu continue de parler en pixels logiques.
* **`Renderer::drawTexture`** (et `drawNineSlice`) multiplie le rectangle source par l'échelle
  (`Renderer::texelRect`) ; **les rectangles de destination ne changent pas**. `createTarget(…, scale)`
  fait une cible de rendu de w × h logiques à l'échelle voulue.
* **Où les pixels du monde atteignent la fenêtre** : la caméra donne `WorldView::scale` = hauteur de la
  fenêtre / 270 × zoom (2,67 à 720p, 4 à 1080p, 5,33 à 1440p, 8 à 2160p) ; les sprites, décors, fonds
  (`Parallax`), effets et l'interface sont dessinés **directement dans la fenêtre** : leur détail arrive à
  la résolution de la fenêtre. Le seul cache à la résolution du monde est le **terrain** (ci-dessous) ;
  la carte des lumières (demi-résolution de la fenêtre) n'en dépend pas.
* **Le terrain** : un morceau (`TerrainRenderer`, 256 px et sa marge) est cuit à l'échelle du jeu de
  tuiles le plus fin qu'il dessine (un ×2 / ×4 qui tient ses pixels ; réduit à ×1, il compte ×1), **pas
  plus fin que l'écran ne montre le monde** (au plus ⌈échelle de la vue⌉ : ×2 à 720p, ×4 à 1080p). Une
  tuile de son échelle y est copiée texel pour texel ; une tuile ×1 y est agrandie par texels entiers
  (son pixel art reste net). Un morceau ×4 pèse 1152 × 1152 × 4 = 5,3 Mo (16 fois un ×1) : un calque
  garde **128 Mo** de morceaux au plus (`kMaxChunkBytesPerLayer`, en plus des 160 morceaux), rien n'est
  cuit d'avance au-delà, les moins récemment dessinés partent d'abord (jamais un morceau en vue) ; la
  cuisson d'avance des aperçus s'arrête à 64 Mo (`kMaxPrebakedBytes`). Sans ×2 / ×4 : les mêmes morceaux
  qu'avant (les 160 morceaux ×1 pèsent 53 Mo).

**Le filtrage, mesuré** : SDL 3.4 offre `NEAREST`, `LINEAR` et `PIXELART` (pas de mipmaps). Mesure
(`filter_measure.py`, hors du dépôt) : les trois échantillonneurs des shaders de SDL (D3D11, Vulkan, GL),
appliqués comme le jeu dessine (destination arrondie au pixel, rectangle source de `texelRect`), sur
16 positions de caméra, comparés à la moyenne exacte de l'image ×4 sous chaque pixel de la fenêtre. Écart
quadratique moyen (0 à 255), pour une planche de Nova lissée à ×4 (bicubique) :

| Pixels de la fenêtre par pixel du monde | ×2 `NEAREST` | ×2 `LINEAR` | ×2 `PIXELART` | ×4 `NEAREST` | ×4 `LINEAR` | ×4 `PIXELART` |
|---|---|---|---|---|---|---|
| 2,67 (720p) | 8,62 | **3,01** | 4,41 | 4,98 | **0,89** | 1,61 |
| 3 (1080p, zoom 0,75) | 7,70 | **3,87** | 4,42 | 4,23 | **1,02** | 2,16 |
| 4 (1080p) | 7,50 | **4,69** | 6,91 | 0 | 0 | 0 |
| 5,33 (1440p) | 8,80 | **4,62** | 7,02 | 3,83 | 1,17 | **1,15** |
| 8 (2160p) | 9,65 | **6,34** | 8,35 | 0 (\*) | 3,92 | 1,11 |

Sur une image d'essai plus dure (anneaux de fréquence croissante, cercles, traits fins), `LINEAR` l'emporte
aussi partout sauf ×4 à 2160p. D'où : **`PIXELART` pour ×1** (le pixel art, comme avant), **`LINEAR` pour ×2
et ×4** (`Renderer::scaleModeFor`). (\*) À 2160p, un ×4 est agrandi exactement ×2 : la mesure, faite sur
les texels de l'image ×4 elle-même, donne raison aux blocs ; seul cas où `PIXELART` ferait mieux.

**Les bords d'une image d'une planche** : agrandie (plus de pixels que de texels), le filtre lisse des
premiers et derniers pixels lirait jusqu'à un demi-texel au-delà du rectangle : l'image voisine de la
planche (jusqu'à 25 % de son texel au bord d'un ×2 à 1080p, 12,5 % pour un ×4 à 1440p : un trait le long
de l'image). `texelRect` en retire juste ce qu'il faut de chaque côté, (N − n) / (2 (N − 1)) texel pour n
texels sur N pixels ; une copie texel pour pixel ou une réduction reste exacte. Mesuré (même mesure, sans
image voisine) : retirer un demi-texel à chaque dessin agrandi ou réduit triplait l'écart de la planche
×4 (2,63 au lieu de 0,89 à 720p) et ajoutait jusqu'à 2,7 à celui du ×2 ; ce retrait ajusté reste à 0,2
au plus du rectangle exact pour le ×4, à 1,1 pour le ×2.

**Ce qui reste à ×1** : le contour des sprites (`GameRenderer::outlineOf`, sa planche réduite à ×1 par le
filtre de surface, dessinée avec les mêmes rectangles), les combinaisons créées en ligne
(`SuitTextureCache` : la planche de Nova réduite à ×1 avant d'être recoloriée, leurs couleurs étant
données au pixel de l'original), les vignettes des niveaux et l'art des statistiques (rendus à leur
taille). Les boîtes visibles d'une planche (`visibleBox`) sont lues dans ses texels et rendues en pixels
logiques : celles d'un agrandissement sont celles de l'original.

**La fenêtre « Nouvelles textures »** montre l'avant / après à la même taille (l'image du fichier ×2 / ×4
découpée à son échelle, lissée) et ajoute « · ×2 » / « · ×4 » à la légende ; **le journal
d'ADMINISTRATION** (§ 7) ajoute « ×2 » / « ×4 » après la taille quand l'action porte `scale` > 1.

### La mémoire : « Textures haute résolution »

Une image ×4 pèse 16 fois l'original. *Paramètres › Graphismes › « Textures haute résolution »* (clavier,
manette, souris ; gardé dans `settings.json`, `"graphics": {"hiresTextures": "auto" | "on" | "off"}`) :

* **Auto** (par défaut) : une image ×2 / ×4 est lue à son échelle tant que les images ×2 / ×4 qui tiennent
  leurs pixels (`Texture::hiresBytes`), celles en cours de décodage (réservées, pour que deux fils ne
  passent pas ensemble) et elle-même restent sous le budget **`hires::kAutoBudgetBytes` = 384 Mo** ;
  au-delà, elle est réduite à ×1. Une image rendue à la mémoire rend sa place ; une image réduite le reste
  jusqu'à sa prochaine lecture.
* **Activées** : toujours à leur échelle.
* **Désactivées** : réduites à ×1 à leur lecture.

**La réduction** se fait **une fois, au décodage**, sur le fil de travail qui lit le PNG, jamais sur le fil
principal (`ResourceManager::decodeAt`, `downscaleArea`) : un filtre de surface (chaque pixel la moyenne
de son bloc, les couleurs pesées par leur opacité : un bord lisse garde sa couleur, jamais de liseré
sombre). La texture est alors ×1, de la taille de l'original. Un changement du réglage s'applique tout
de suite : les images dont l'échelle ne correspond plus sont relues sur place (le même objet, comme au
§ 4 ; le journal le dit : « Textures haute résolution : N image(s) relue(s) »). Sous le réglage, une ligne
dit ce qui est fait, avec les vrais chiffres (le budget, la mémoire des images ×2 / ×4, combien sont
réduites), seulement si elle tient dans la page.

**Le budget, mesuré sur la machine de développement** (Linux, 4 cœurs, 16 Go, `--headless`, rendu
logiciel `SDL_RENDER_DRIVER=software` : les images y sont dans la mémoire du jeu ; 1920 × 1080 ; ligne
« Mémoire (fin de la session) » et pic de la mémoire résidente) :

| Scène | Images | dont ×2 / ×4 | Pic résident |
|---|---|---|---|
| zone d'un gigaboss (`--raid-test bras_droit:8:4:2`, 600 images), ×1 | 90 Mo | — | 325 Mo |
| *Collection › Galerie* (`--collection 3`), ×1 | 219 Mo | — | 415 Mo |
| Sylvanox 1 (`--level sylvanox_01 --spawn 300,900`, 600 images), ×1 | 13 Mo | — | 235 Mo |
| la même, 173 fichiers ×2 / ×4 gardés (1,34 Go décodés en tout), « Activées » | 37 Mo | 25 Mo | 266 Mo |
| la même, « Auto » | 37 Mo | 25 Mo | 266 Mo |

Une scène ne lit que ce qu'elle dessine (images lues au premier dessin, 2.143) : 173 remplacements
(Nova, tuiles, décors, objets, tirs, effets, interface) n'ajoutent que 25 Mo au début de Sylvanox 1. La
scène de jeu la plus lourde tient 90 Mo d'images à ×1 ; à 512 Mo (`Application::kHeavyTextureBytes`), le
jeu rend plus tôt les pixels des images non dessinées. **384 Mo = 512 − 128** : la scène la plus lourde et
ses images ×2 / ×4 restent sous ce seuil (environ vingt planches de Nova à ×4, de 18,75 Mo chacune).
Le budget compte les pixels des textures, ce que garde la carte graphique (ou la mémoire partagée d'un
portable) ; « Désactivées » reste le choix d'un PC à court de mémoire.

Les rapports comptent `hires_mb`, `hires_textures`, `hires_reduced`
([PERFORMANCE.md](PERFORMANCE.md) « Mémoire et chargements ») ; la ligne « Mémoire » du journal dit
« textures N Mo (dont ×2 / ×4 H ; … ».

### Rechargement à chaud et tests

Le rechargement à chaud de 2.149 (§ 4) vaut pour les ×2 / ×4 : `setDisplayOverrides` reçoit pour chaque
chemin le fichier et son échelle (`hires::DisplayFile`) ; une texture passe de ×1 à ×4 et revient, sur
place, ses détenteurs n'y voient que le changement d'image.

`tests/test_asset_hires.cpp` : les échelles (×3 refusé, limites, liste du serveur, index d'avant 2.151) ;
un ×2 et un ×4 dessinés avec les mêmes rectangles logiques que l'original (mêmes pixels pour un
agrandissement net), leurs rectangles sources multipliés, les bords ; une animation (images, pivot,
boîtes visibles) inchangée et dessinée au même endroit ; le filtre de réduction ; les trois modes du
réglage et sa sauvegarde ; le budget d'Auto jamais dépassé, même par des images lues en même temps ; les
morceaux de terrain à l'échelle de leurs tuiles et dans leur poids ; un ×2 gardé sur le PC appliqué au
démarrage hors ligne, un ×3 refusé.

## 9. Fichiers

* `game/content/AssetOverrides.{h,cpp}` : liste du serveur, différences, magasin, vérifications,
  moment sûr (sans réseau ni écran, testable seul) ;
* `game/online/AssetOverrideSync.{h,cpp}` : le service (démarrage, détection, téléchargements, copie,
  application) ;
* `engine/resources/ResourceManager` : `setDisplayOverrides`, `resolveDisplay`, `reloadsPending`, et
  depuis 2.151 `displayScale`, `setHiresMode`, `setHiresBudget`, la réduction au décodage ;
* `engine/resources/HighRes.h`, `engine/rendering/Texture.h`, `engine/rendering/Renderer` (`texelRect`,
  `scaleModeFor`), `game/levels/TerrainRenderer` : la haute résolution (§ 8) ;
* `ui/screens/AssetUpdateScene.{h,cpp}` : la fenêtre (textures et, depuis 2.150, entités) et
  `openAssetUpdateIfDue` ;
* `tests/test_asset_overrides.cpp` : tout ce qui précède, contre un faux serveur ;
  `tests/test_asset_hires.cpp` : la haute résolution.

[← Retour à l'accueil (README)](../README.md)
