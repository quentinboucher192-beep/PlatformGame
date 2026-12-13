[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)

# Clés API, avis et outil `cosmic-assets` (étape 4, 2.150)

Le site de gestion ([SITE.md](SITE.md)) s'utilise dans un navigateur, avec la session ouverte depuis le
jeu. Depuis la 2.150, un administrateur peut aussi confier **une partie** de ce qu'il fait sur les assets à
un script, à l'outil en ligne de commande `cosmic-assets` ou à une tâche planifiée (qui relève par exemple les
nouvelles propositions et donne son avis sous l'asset), avec une **clé API**. Une clé ne fait
jamais plus que le rôle administrateur de son propriétaire, et chaque usage refusé va au Journal.

## Créer une clé

Site de gestion › **Clés API et outil** › « Créer une clé » :

| Champ | Valeurs |
|---|---|
| Nom | 1 à 60 caractères (où la clé servira : « Claude — avis automatique », « Mon PC »…) |
| Droits | au moins un, parmi les quatre ci-dessous ; un droit que le rôle ne permet pas n'est pas cochable (et le serveur le refuse : 403 `API_KEY_RIGHT_NOT_ALLOWED`) |
| Expire dans | 30 jours, 90 jours (par défaut) ou 1 an |

| Droit | Libellé sur le site | Routes |
|---|---|---|
| `read` | Lire et télécharger les assets | `GET /site/assets/manifest`, `file`, `thumb`, `zip`, `revisions`, `revision/file`, `changes`, `comments`, `comment-images/file`, `template` |
| `comment` | Commenter (donner un avis) | `POST /site/assets/comments`, `POST /site/assets/comment-images` |
| `propose` | Proposer une nouvelle version | `POST /site/assets/upload` |
| `publish` | Publier pour tous les joueurs | `POST /site/assets/revision/try`, `end-trial`, `publish`, `reject`, `POST /site/assets/restore-original` |

La clé (`cpk_` suivi de 43 caractères base64url : 32 octets tirés au hasard) est **montrée une seule
fois**, avec « Copier » et l'avertissement « Copie-la maintenant : elle ne sera plus affichée ». Le
serveur n'en garde que l'empreinte SHA-256 et les 4 derniers caractères (affichés `cpk_••••3f2a`), avec
son propriétaire, ses droits, ses dates de création, d'expiration, de dernière utilisation (écrite au
plus une fois par minute) et de révocation. Une clé perdue se révoque et se recrée.

Au plus 20 clés valables par compte (409 `API_KEYS_FULL`), 20 créations par heure. La liste « Tes clés »
donne pour chacune son nom, ses droits, sa dernière utilisation, son expiration et « Révoquer » (avec
confirmation). Une clé ne gère jamais les clés : `GET|POST /site/keys` et `/site/keys/revoke` demandent la
session du site (cookie + CSRF).

## Utiliser une clé

Chaque route d'asset du site accepte, au choix :

* le cookie de session du site **et** les en-têtes CSRF (`X-Cosmic-Site: 1` et `Origin` du site) ;
* ou l'en-tête **`Authorization: Bearer cpk_…`** avec le droit que la route demande (pas de CSRF : il ne
  protège que le cookie).

C'est la même implémentation de chaque action dans les deux cas (`site.ts`, `requireAccess`). À **chaque**
requête, le serveur revérifie : la clé existe, n'est ni révoquée ni expirée, a le droit demandé, et son
propriétaire est encore un administrateur actif dont le rôle permet ce droit. Une action faite avec une clé
est celle de son propriétaire (Journal « via la clé « nom » ») ; un essai (`revision/try`) concerne le jeu
du propriétaire de la clé.

| Réponse | Code | Cause |
|---|---|---|
| 401 | `API_KEY_INVALID` | clé inconnue ou mal formée (comptée par adresse : 30 par quart d'heure, puis 429) |
| 401 | `API_KEY_REVOKED` | clé révoquée |
| 401 | `API_KEY_EXPIRED` | clé expirée |
| 403 | `API_KEY_OWNER_NOT_ADMIN` | le compte de la clé n'est plus administrateur (ou est suspendu) |
| 403 | `API_KEY_RIGHT_MISSING` | la clé n'a pas le droit de la route (`details.right`) |
| 429 | `RATE_LIMITED` | 1 200 requêtes par heure et par clé |

Les quatre refus d'une clé connue vont au Journal (`admin_key_refused`, raison `revoked`, `expired`,
`role` ou `right`), **une fois par heure** au plus par clé et par raison, pour qu'un script qui boucle ne
le remplisse pas.

`GET /api/v1/site/keys/me` (avec une clé seulement) rend ce qu'est la clé : `{key: {id, name, last4,
masked, rights, expires_at}, player: {id, username}, server: {api_version, environment, …}}` — jamais la
clé elle-même. `cosmic-assets login` s'en sert pour la vérifier.

## Journal

Type « Clés API » (`kind=key`) : `admin_key_created`, `admin_key_revoked`, `admin_key_refused`, avec
`key: {id, name, last4, rights, expires_at, right}`. Une action faite avec une clé porte aussi `key` dans
ses détails (« via la clé « nom » » dans ADMINISTRATION › Journal et dans le Journal du site). Les avis :
`admin_asset_commented` (type « Textures »), avec `asset_comment: {id, parent, images, excerpt}`.

## Avis sous un asset

Sous la fiche d'une texture, la carte **« Avis »** (le serveur accepte tout chemin du paquet : l'outil peut
aussi donner un avis sur un son ou une animation) :

* un texte brut de 1 à 4 000 caractères, à propos de l'asset en général ou d'une de ses révisions
  (« À propos de ») ; des réponses sur un seul niveau (« Répondre ») ;
* jusqu'à **4 captures** PNG par avis (2 Mo et 3840 × 2160 pixels au plus, vérifiées comme un import :
  structure, format que le jeu lit, pixels décompressés entièrement), gardées dans R2
  `assetcomments/<sha256>.png`, **privées** (servies seulement au site et aux clés `read`) ; une capture
  envoyée mais jamais jointe à un avis est effacée au bout d'un jour ;
* les plus récents d'abord (200 au plus), chacun avec la révision dont il parle (un clic la montre dans la
  comparaison), ses vignettes (agrandies au clic), « Répondre » ;
* un avis envoyé avec une clé porte le badge « Automatique » et « via la clé « nom » », et dessous
  « Un avis ne publie ni ne refuse rien. » : **un avis ne change jamais l'état d'une révision**.

Routes : `GET /site/assets/comments?path=` → `{path, comments: [{id, parent_id, revision: {id, revision} |
null, text, created_at, author: {id, username}, automatic, key: {name} | null, images: [{id, width, height,
bytes, sha256}], replies: […]}], total, max_text, max_images, …}` ; `POST /site/assets/comment-images` (le
PNG en corps, `image/png`) → 201 `{image: {id, …}}` ou 422 `COMMENT_IMAGE_REFUSED` (`details.checks`) ;
`POST /site/assets/comments {path, text, parent?, revision_id?, images?: [id…]}` → 201 `{comment}` ;
`GET /site/assets/comment-images/file?id=`. 120 avis et 120 captures par heure et par compte.

## Fiche pour une IA d'images

Sur la fiche d'un PNG : **« Pour une IA d'images »** › « Télécharger la fiche (.zip) »
(`GET /site/assets/template?path=`, droit `read`, 60 par heure). Le zip contient :

| Fichier | Contenu |
|---|---|
| `fiche.md`, `fiche.en.md` | Ce qu'est l'asset, ses dimensions, la grille et les animations, les règles (mêmes dimensions, transparence, pixels nets, ancrage et ligne du sol), comment renvoyer l'image (site ou `cosmic-assets propose`) et un prompt prêt à coller |
| `original.png` | La version que les joueurs voient (la révision publiée si elle a été faite sur l'original actuel, sinon l'original du paquet) |
| `gabarit.png` | Mêmes dimensions : la grille des images de la planche (cases utilisées plus marquées), le point d'ancrage et la ligne du sol de chaque case ; pour une image simple, son contour |
| `palette.png`, `palette.txt` | « Couleurs de l'original » : les couleurs les plus présentes et leur part (`#rrggbb  12.5%`). Le jeu n'a pas de palette par planète : c'est celle de l'image |

Les prompts à joindre à la fiche (style commun, palettes, gabarits par type d'asset, plusieurs IA dans le
même style) : [IA_IMAGES.md](../IA_IMAGES.md).

Un fichier verrouillé (lu par la simulation) a aussi sa fiche : elle dit qu'il ne peut pas être remplacé.

Depuis la 2.151, `&scale=2` ou `&scale=4` donne la fiche d'une texture **haute résolution** (la même grille à
×2 ou ×4, voir [SITE.md](SITE.md) « Haute résolution ») : `gabarit.png` et `original.png` à cette taille,
`fiche.md` et `fiche.en.md` disent la taille à dessiner. 409 `SCALE_NOT_ALLOWED` quand le fichier n'accepte
pas cette échelle (la réponse dit les tailles acceptées), `ASSET_LOCKED` pour un fichier verrouillé.

## L'outil `cosmic-assets`

Un exécutable en ligne de commande (`tools/cosmic_assets/`, cible CMake `cosmic-assets`), installé à
côté du jeu (`cosmic-assets.exe` sous Windows) et téléchargeable seul depuis le site (« Télécharger
cosmic-assets.exe (Windows) »). Il n'utilise que le client HTTP du jeu (WinHTTP sous Windows, libcurl
ailleurs) : aucune autre dépendance. Messages en français, en anglais quand la langue du système n'est pas
le français (`--lang fr|en` pour choisir).

```text
cosmic-assets login                         # demande la clé sans l'afficher, la vérifie, la garde
cosmic-assets status                        # nom, droits, expiration, compte (jamais la clé)
cosmic-assets list "Personnages/Nova"       # sous-dossiers et assets d'un dossier (ou son identifiant)
cosmic-assets get sprites/player/nova.png   # la révision publiée, sinon l'original (--original, --revision n)
cosmic-assets template sprites/player/nova.png          # nova-fiche.zip
cosmic-assets template sprites/player/nova.png --scale 2  # nova-fiche-x2.zip (haute résolution, 2.151)
cosmic-assets propose sprites/player/nova.png --file nova_v3.png
cosmic-assets comment sprites/player/nova.png --text "Les bords sont flous" --image capture.png --revision 3
cosmic-assets comments sprites/player/nova.png          # les avis, avec leur numéro (pour --reply)
cosmic-assets logout                        # oublie la clé sur cet ordinateur
```

**Où est gardée la clé.** Sous Windows, chiffrée pour le compte Windows (DPAPI) dans
`%APPDATA%\CosmicPlatformer\cosmic-assets.key`. Ailleurs, dans
`~/.config/cosmic-platformer/cosmic-assets.key` (ou `$XDG_CONFIG_HOME/cosmic-platformer/`), un fichier
lisible par son seul propriétaire (`0600`, dossier `0700`) : **c'est une protection par les droits du
fichier, pas un chiffrement** ; quiconque lit les fichiers du compte (ou root) lit la clé. La variable
d'environnement `COSMIC_ASSETS_KEY` passe avant la clé gardée (pour un script). `logout` efface le fichier ;
pour qu'une clé ne serve plus **nulle part**, il faut la révoquer sur le site.

**Quel serveur.** `--server <adresse>` ; sinon celui de la clé gardée ; sinon `COSMIC_ONLINE_URL` ; sinon
celui du jeu installé à côté (`data/online/config.json`) ; sinon celui de la compilation (le même
fichier, lu par CMake). Une adresse `https://` sans chemin (`http://` seulement vers cet ordinateur). La
clé gardée n'est **jamais envoyée à un autre serveur** que celui avec lequel elle a été vérifiée.

**Codes de sortie** : 0 réussi · 1 refusé par le serveur (vérifications, asset inconnu…) · 2 ligne de
commande incorrecte · 3 clé absente ou refusée · 4 serveur injoignable · 5 fichier local illisible ou
impossible à écrire.

## Pour une tâche planifiée (contrat HTTP)

Avec une clé « Lire + Commenter » (`read`, `comment`) et `SERVER` l'adresse du serveur :

```bash
H="Authorization: Bearer $KEY"
# 1. Les propositions importées depuis un instant (ISO 8601) : seuls les chemins qui en ont.
curl -s -H "$H" "$SERVER/api/v1/site/assets/changes?since=2026-12-13T07:00:00Z"
#    -> {ok, data: {generation, since, changes: [{path, in_pack, locked, published, proposals: [{id, revision, created_at, by}], trials, updated_at}]}}
# 2. Le PNG d'une révision (id d'une proposition), et l'original pour comparer.
curl -s -H "$H" -o r.png "$SERVER/api/v1/site/assets/revision/file?id=42&download=1"
curl -s -H "$H" -o o.png "$SERVER/api/v1/site/assets/file?path=sprites/player/nova.png&download=1"
# 3. Les captures (une requête par PNG), puis l'avis qui les joint.
curl -s -H "$H" -H "Content-Type: image/png" --data-binary @capture1.png "$SERVER/api/v1/site/assets/comment-images"
#    -> 201 {ok, data: {image: {id: 7, width, height, bytes, sha256}}}
curl -s -H "$H" -H "Content-Type: application/json" \
     -d '{"path":"sprites/player/nova.png","revision_id":42,"text":"…","images":[7]}' \
     "$SERVER/api/v1/site/assets/comments"
#    -> 201 {ok, data: {comment: {id, …}}}
```

`since` absent : toute la liste « Modifiés » (2.151 : chaque chemin qui a au moins une révision, avec `revisions`, leur nombre, même toutes refusées ou retirées). Un avis ne publie ni ne refuse rien ; publier
demande une clé `publish` (et une décision humaine).

## Sécurité

* La clé n'est jamais écrite par le serveur (ni en base, ni dans un journal, ni dans une réponse après sa
  création) ; elle n'est ni dans le dépôt ni dans le jeu.
* Les tables `api_keys` et `api_key_refusals` ne sont **pas sauvegardées** (une clé révoquée ne doit pas
  revenir avec une restauration : chacun recrée ses clés) ; les avis (`asset_comments`,
  `asset_comment_images`) et leurs captures R2 `assetcomments/` le sont. Les clés révoquées ou expirées
  depuis 30 jours sont effacées par la maintenance quotidienne.
* Le jeu reste jouable sans compte et sans Internet : rien de cette page ne le concerne.

## Livraison

* Migration **`0326_api_keys.sql`** (`api_keys`, `api_key_refusals`, `asset_comments`,
  `asset_comment_images`), à appliquer **avant** le déploiement du Worker de la 2.150
  (`wrangler d1 migrations apply DB --remote`, par environnement).
* L'outil de chaque version : la CI le copie à part dans l'artefact Windows `CosmicPlatformer-Setup`
  (`cosmic-assets.exe` à côté de l'installateur) ; le script de publication l'envoie dans R2 sous
  **`tools/cosmic-assets/<version>/cosmic-assets.exe`**. Le site propose celui de la dernière version
  Windows publiée (`GET /api/v1/site/tools`, `GET /api/v1/site/tools/cosmic-assets.exe` ; 404
  `TOOL_NOT_PUBLISHED` tant qu'il n'y est pas). Le préfixe R2 `tools/` n'est pas sauvegardé (il revient avec
  chaque version).

[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)
