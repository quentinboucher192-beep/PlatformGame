[← Retour à l'accueil (README)](../README.md)

# Paquet des assets du site de gestion (2.148)

Le site de gestion de Cosmic Online montre aux administrateurs les assets installés du jeu, comme
**ADMINISTRATION › Assets** : le même arbre de dossiers, une vignette pour chaque image et chaque
animation, ce qui utilise chaque fichier, et le téléchargement des fichiers. Pour cela, la publication
d'une version envoie au serveur un **paquet** : `pack.bin` (les octets) et `manifest.json` (où est quoi).

Ce document décrit comment le paquet se fabrique (côté jeu et outils) et comment le jeu ouvre le site.
Les routes du serveur et le site lui-même sont décrits avec le serveur (`docs/online/`).

## 1. Fabriquer le paquet d'une version

Trois commandes, depuis la racine du dépôt, avec le jeu compilé de **cette** version :

```sh
SDL_VIDEODRIVER=offscreen ./build/bin/CosmicPlatformer --headless \
    --asset-catalog /tmp/pack-2.148.0/catalog.json --user-dir /tmp/pack-2.148.0/user
python3 tools/assets/pack_assets.py --catalog /tmp/pack-2.148.0/catalog.json --assets assets \
    --game-version 2.148.0 --out-dir /tmp/pack-2.148.0/out
python3 tools/assets/pack_assets.py --check /tmp/pack-2.148.0/out
```

* `--asset-catalog <fichier.json>` construit le catalogue des assets **sans fenêtre** (le même que
  l'écran ADMINISTRATION › Assets : `AssetCatalog::build`), l'écrit et quitte : code 0 si tout va bien,
  2 si le catalogue est vide ou la commande incomplète, 3 si le fichier ne peut pas être écrit (message
  dans la console et dans le journal). `--user-dir` garde le dossier de l'utilisateur hors de la machine
  de publication (facultatif).
* `pack_assets.py` (Python 3 et Pillow, rien d'autre) écrit `pack.bin`, `manifest.json` et `pack.json`
  dans `--out-dir`, puis affiche le SHA-256, la taille et le nombre d'assets. Il refuse (code 1, message
  en français) un catalogue d'une autre version que `--game-version`, un catalogue qui ne décrit pas
  exactement le dossier `assets/` (fichier absent ou en trop) et un fichier dont la taille a changé.
* `--check <dossier>` relit un paquet et vérifie tout (voir § 5) : code 0 s'il est intact, 1 sinon.

Les fichiers produits ne vont **jamais** dans le dépôt : ils se fabriquent à chaque publication, dans un
dossier temporaire.

**Mesures réelles** (jeu 2.147.0, Linux, 4 cœurs) : 1 563 assets, 70 dossiers dans le catalogue (69 dans
le manifeste, sans la racine), `pack.bin` de 148 969 282 octets (142,1 Mo) dont 744 vignettes distinctes
pour 1 245 images et animations ; SHA-256
`db17972def4b0545a01ab353703e8682c6310d4f34ea425a91b5e52528be022e`. Catalogue 0,4 s, paquet 20 s,
vérification 0,5 s : environ 21 s en tout.

## 2. Le catalogue (`cosmic.asset_catalog`, version 1)

Écrit par `writeAssetCatalogJson` (`game/content/AssetCatalogJson.h`), testé par
`tests/test_asset_catalog_json.cpp`. C'est l'entrée de `pack_assets.py`, pas un fichier publié :

* `format`, `formatVersion`, `gameVersion`, `assetCount`, `unusedCount`, `totalBytes` ;
* `folders` dans l'ordre de l'arbre (un dossier avant ses enfants), la racine « Tous les assets »
  d'abord (clé `""`, `parent` null) : `key` (clé stable : `characters/nova`), `name`, `parent` (clé),
  `depth`, `order` (rang parmi ses frères), `count` (assets du dossier et de ses sous-dossiers), `own`
  (assets du dossier seul), `bytes` ;
* `assets` dans l'ordre de l'arbre : tous les champs d'`AssetEntry` — `path` (relatif à `assets/`),
  `name`, `type` (`image`, `animation`, `sound`, `music`, `font`, `data`), `folder` (clé), `bytes`,
  `width`, `height`, `sheet`, `frames`, `clips` (`name`, `frames`, `seconds` arrondi à la milliseconde,
  `loop`), `durationMs`, `sampleRate`, `channels`, `uses` (`kind` : le libellé français de l'écran,
  `kindId` : un mot stable, `id`, `name`, `literal`, `count`), `unused` et `locked` (2.149 : pourquoi le
  site de gestion ne peut jamais remplacer ce fichier — `"simulation"`, `"data"` —, sinon `null` ; voir
  [ASSET_OVERRIDES.md](ASSET_OVERRIDES.md)).

## 3. Le manifeste (`cosmic.asset_pack`, version 1)

`manifest.json` est écrit en JSON compact (UTF-8, sans échappement des accents), champs dans cet ordre :

```json
{
  "format": "cosmic.asset_pack", "formatVersion": 1,
  "gameVersion": "2.148.0", "packSha256": "<SHA-256 de pack.bin>", "packBytes": 148969282,
  "folders": [ {"id": "characters", "name": "Personnages", "parent": "", "order": 0, "count": 24, "bytes": 1077282} ],
  "assets": [ {
    "path": "animations/nova.json", "name": "nova.json", "folder": "characters/nova",
    "type": "animation",
    "bytes": 3301, "sha256": "<hex>", "crc32": 567514752, "offset": 0, "length": 3301,
    "width": 32, "height": 32,
    "sheet": "sprites/player/nova.png", "frames": 139,
    "clips": [ {"name": "idle", "frames": 6, "seconds": 0.857, "loop": true} ],
    "durationMs": 0,
    "uses": [ {"kind": "Moteur du jeu", "name": "Chargé à chaque partie", "count": 1} ],
    "unused": false,
    "locked": null,
    "thumb": {"offset": 144180804, "length": 535, "width": 96, "height": 96}
  } ]
}
```

* `folders` : les dossiers du catalogue sans la racine, dans l'ordre de l'arbre ; `id` est la clé stable
  du jeu, `parent` vaut `""` au premier niveau ; `order` est le rang parmi les frères ; `count` et `bytes`
  comptent aussi les sous-dossiers.
* `assets` : dans l'ordre du catalogue, qui est aussi l'ordre des octets dans `pack.bin`.
  * `type` : celui du catalogue, sauf les données : `.json` reste `data`, `.txt` et `.md` (licences des
    polices…) deviennent `text`, le reste `other`.
  * `bytes` = `length` = la taille du fichier ; `offset` sa place dans `pack.bin` ; `sha256` et `crc32`
    (CRC-32 de zlib, en entier non signé : celui que le serveur écrit dans les ZIP « stockés ») sont ceux
    du fichier seul.
  * `uses[].kind` est le libellé français de l'écran (« Boss », « Niveau », « Code du jeu »…).
  * `thumb` : la vignette dans `pack.bin`, ou `null` pour les sons, musiques, polices et données.
  * `locked` (2.149) : repris du catalogue — `"simulation"` (une image lue par la simulation ou les
    replays : aucune aujourd'hui), `"data"` (une image lue comme des données, jamais dessinée :
    `online/earth_countries.png`, la carte des pays du globe), sinon `null`. Le serveur refuse tout
    remplacement d'un fichier verrouillé ; le jeu l'ignore aussi ([ASSET_OVERRIDES.md](ASSET_OVERRIDES.md)).
* `pack.json` : `{"sha256", "bytes", "assets", "gameVersion"}` pour le script de publication.

`pack.bin` : chaque fichier, mis bout à bout dans l'ordre du manifeste, puis les vignettes. Une vignette
identique à une autre (une planche et son animation, deux animations sur la même image) n'est écrite
qu'**une** fois : plusieurs assets pointent alors vers les mêmes octets.

## 4. Les vignettes

PNG RGBA 96 × 96 à fond transparent, l'image centrée :

* **Planche d'animation** (une image désignée par une animation de `assets/animations/` ; celle du même
  nom si plusieurs, sinon la première par chemin) : la **première image du premier clip** — `idle` s'il
  existe, sinon le premier clip par rangée, puis colonne, comme la vignette du jeu
  (`ui/widgets/AssetPreview.cpp`) — découpée à sa boîte opaque. Si cette image est entièrement
  transparente (une apparition en fondu), la première image visible qui la suit dans les clips.
* **Animation** (`animations/*.json`) : la même règle appliquée à sa propre planche et à ses propres
  clips ; quand le résultat est celui de la planche, les deux pointent vers les mêmes octets.
* **Autre image** : l'image entière ajustée dans 96 × 96.
* **Mise à l'échelle** : le pixel art (tout sauf `stories/`, `online/` et `ui/planets/`, comme
  `pixelArtOf` dans le jeu) est agrandi d'un **facteur entier** au plus proche voisin quand il tient
  dans 96 px, et réduit en douceur (Lanczos) s'il est plus grand ; une peinture est ajustée en douceur à
  96 px (Lanczos). Les proportions sont toujours gardées.
* Le pivot de l'animation n'est pas utilisé : l'image découpée est simplement centrée dans la vignette.

## 5. Déterminisme et vérification

Mêmes entrées ⇒ mêmes octets pour `pack.bin`, `manifest.json` et `pack.json` (vérifié : deux paquets
successifs identiques) : ordre fixe des fichiers et des champs, aucune date, PNG écrits par le script
(IHDR, IDAT, IEND seulement, filtre « None », zlib niveau 9). Les octets des vignettes dépendent de zlib
et de Pillow (Lanczos) : pour comparer deux paquets à l'octet près, les fabriquer avec les mêmes versions
(mesures du § 1 : Python 3.13, Pillow 12.3.0 — celle de la CI pour les outils d'assets —, zlib 1.3).

`--check` vérifie : format et version du manifeste ; taille et SHA-256 de `pack.bin` ; dossiers (ordre
de l'arbre, parents connus) ; pour chaque asset, des `offset` qui se suivent depuis 0, `length` =
`bytes`, SHA-256 et CRC-32 recalculés, type connu, dossier connu ; chaque vignette après les fichiers,
dans `pack.bin`, un PNG lisible de 96 × 96 ; une vignette pour chaque image (et chaque animation dont la
planche est dans le paquet), aucune pour les autres types ; `pack.json` d'accord avec le manifeste.
Un octet changé dans un fichier, dans une vignette ou un CRC-32 faux dans le manifeste : code 1 et
la liste des erreurs.

## 6. Ouvrir le site depuis le jeu

**« Ouvrir le site de gestion »** est proposé aux administrateurs connectés (pas hors ligne, pas aux
autres comptes) :

* en haut à droite de **ADMINISTRATION › Assets**, dans la barre de recherche (bouton mesuré : il se
  réduit, puis s'abrège, pour ne jamais recouvrir les filtres) ;
* sur une carte **Site de gestion** du **Tableau de bord** (la palette **Aller à…** ne liste que des
  sections et des joueurs, pas d'actions).

Clavier (Entrée), manette (A) ou souris. Le jeu appelle `POST /api/v1/admin/site/link` (corps `{}`, avec
la session du joueur ; réponse `200 {"url", "expiresInSec"}`) hors du thread principal, puis ouvre le
lien avec `engine/core/UrlOpener.h` (son propre thread). Pendant ce temps le bouton affiche
« Ouverture… ». Ensuite :

* navigateur ouvert : « Site ouvert dans ton navigateur (lien valable 5 minutes) », et le jeu oublie le
  lien ;
* navigateur introuvable : le message d'erreur et **« Copier le lien »**, qui met vraiment le lien dans
  le presse-papiers (SDL) ; une fois le délai passé, le lien est effacé et le bouton redevient « Ouvrir
  le site de gestion » ;
* refus du serveur ou réseau coupé : le message d'erreur, sans lien ; 404 `NOT_FOUND` (le rôle
  d'administrateur retiré) ferme ADMINISTRATION comme les autres routes d'administration.

Le lien est **à usage unique** et court : il n'est jamais écrit dans le journal ni sur le disque, il est
effacé de la mémoire dès qu'il a servi, et le jeu n'ouvre qu'un lien `https://` (ou `http://` vers
`localhost` pour un serveur de développement), sans identifiant dans l'adresse ni caractère douteux.

Code : `ui/screens/AdminSiteLink.*` (lecture de la réponse, étapes, boutons mesurés),
`ui/screens/AdminAssets.*` (barre d'outils), `ui/screens/AdminScene.cpp` (carte du tableau de bord).

## 7. Tests

```sh
TMPDIR=/tmp/ct_game SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy \
    ./build/bin/cosmic_tests "asset catalogue|admin site link"
python3 tools/assets/pack_assets.py --check <dossier du paquet>
```

* `tests/test_asset_catalog_json.cpp` : un catalogue synthétique (image, planche et animation, son,
  musique, police, licence, nom accentué) et le vrai catalogue du jeu : JSON valide, dossiers avant
  leurs enfants, dossier de chaque asset connu, comptes et tailles cohérents, deux écritures identiques.
* `tests/test_admin_site_link.cpp` : lecture de la réponse et sûreté de l'adresse, étapes (attente,
  ouverture, échec du navigateur, copie, expiration), barre d'outils et boutons mesurés en 1280 × 720 et
  1920 × 1080, en français et en anglais, puis le parcours complet avec un faux serveur et un faux
  navigateur au clavier, à la manette et à la souris (refus 403, 404 qui ferme l'écran, carte du tableau
  de bord) ; hors ligne, rien n'est proposé.

---

[← Retour à l'accueil (README)](../README.md)
