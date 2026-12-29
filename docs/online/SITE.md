[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)

# Site de gestion (étape 1 : assets, journal, état du serveur ; étape 2 : textures remplacées ; étape 4 : clés API, avis, outil ; étape 6 : haute résolution)

Le **site de gestion** est une page web servie par le Worker Cosmic Online sous `/site/admin`
(`https://<worker>/site/admin` ; 2.180 : `/site/` est le site public, `/site/index.html` renvoie ici). Il
est réservé aux comptes **administrateurs** et s'ouvre depuis le jeu (ADMINISTRATION › Assets › « Ouvrir le
site de gestion ») ou, depuis 2.180, depuis le site public : un admin connecté y voit « ⚙ Administration »
(menu du compte et barre du haut), qui ouvre cette page. Il montre les assets du jeu
publiés avec chaque version, le Journal des admins et l'état réel du serveur. Depuis l'étape 2
(2.149), il **remplace les textures** (les images PNG du paquet) sans nouvel installateur : voir
[Textures remplacées](#textures-remplacées-étape-2-2149) ; tout le reste y est en lecture seule. Depuis
l'étape 4 (2.150), des **clés API** ouvrent les mêmes routes d'asset à un script, à l'outil en ligne de
commande `cosmic-assets` ou à une tâche planifiée, un asset reçoit des **avis** (avec captures) et une
texture a sa **fiche pour une IA d'images** : voir [Clés API, avis, outil](#clés-api-avis-fiche-pour-une-ia-dimages-outil-étape-4-2150)
et [API_KEYS.md](API_KEYS.md).

| Section | Contenu |
|---|---|
| **Assets** | Arbre des dossiers (« Favoris » en premier, puis « Tous les assets » et « Modifiés », dépliable en dossiers), recherche (nom, chemin, dossier, type, « utilisé par »), filtres par type, vignettes chargées à la demande avec une étoile (favori), fiche de l'asset : aperçu sur damier (images en pixels nets, animations jouées clip par clip, lecteur audio, police, texte), faits (type, taille, dimensions, images, durée, dossier, empreinte SHA-256), « Utilisé par », « Télécharger », « Télécharger le dossier (.zip) » ; pour une image, « Ouvrir la fiche » (avant / après, import, décisions, historique) et, pour un PNG remplaçable, « Remplacer par un PNG… » (ou un PNG glissé sur l'aperçu) : la fiche s'ouvre et y importe le fichier, comme une proposition ; des PNG, un dossier ou un .zip glissés sur un dossier deviennent des révisions des assets du même nom ; Ctrl+clic dans tous les dossiers, « Redessiner avec Claude » (l'Atelier Claude) et, dans « Modifiés », « Publier la sélection » et « Tout publier » |
| **Clés API et outil** | (2.150) Créer une clé (nom, droits, expiration), la clé montrée une fois avec « Copier », « Tes clés » et « Révoquer », « Outil en ligne de commande » avec « Télécharger cosmic-assets.exe (Windows) » et ses commandes |
| **Événements** | (2.165) Programmer, modifier, arrêter ou supprimer un événement du jeu (Pluie d'étoiles, Week-end bonus, Fête saisonnière) avec l'aperçu de sa bannière : voir [EVENTS.md](EVENTS.md) |
| **Journal** | Le Journal des admins (les mêmes lignes que ADMINISTRATION › Journal), filtre par type d'action, pages |
| **État du serveur** | Environnement, version de l'API et du Worker, heure du serveur, D1 (requête chronométrée), paquet d'assets actuel et présence de ses fichiers dans R2, dernière version publiée, joueurs (comptes, en ligne, admins), modération (ce qui attend), sauvegardes |

Langues : français par défaut, anglais si le navigateur le préfère, bouton FR/EN (choix gardé
dans le navigateur). Utilisable au clavier (lien « Aller au contenu », tout est bouton ou lien
atteint par Tab, focus visible), à la souris et sur un écran étroit.

Non fait à cette étape (rien n'est affiché à leur place) : les cartes « Défis » et « Raids » du
Tableau de bord du jeu (elles dépendent du catalogue des niveaux et de l'état des raids, lus par
le jeu) et le filtre du Journal par admin (la route `actor=` existe ; la liste des admins n'est
pas encore offerte au site).

## Connexion

```
Jeu (session + rôle admin)                Worker                               Navigateur
POST /api/v1/admin/site/link {}  ───────► jeton : 32 octets aléatoires,
                                          5 min, usage unique, lié au compte ;
                                          seul son SHA-256 est gardé (D1)
          ◄─────── {url: "<origine>/site/admin#login=<jeton>", expiresInSec: 300}
le jeu ouvre l'URL ──────────────────────────────────────────────────────► /site/admin#login=…
                                                                               le site retire le
                                                                               fragment (replaceState)
                                          POST /api/v1/site/session {token} ◄── X-Cosmic-Site: 1
                                          vérifie, marque « servi » (atomique),
                                          session 8 h (SHA-256 gardé)
                                          Set-Cookie: cosmic_site=…; HttpOnly; Secure;
                                          SameSite=Strict; Path=/api/v1/site; Max-Age=28800 ──►
```

* Le jeton est dans le **fragment** (`#login=`) : le navigateur ne l'envoie à aucun serveur ni
  dans un `Referer` ; le site l'efface de la barre d'adresse avant de le poster.
* `POST /admin/site/link` exige la session du jeu **et** le rôle admin (404 sans le rôle,
  comme une route inconnue ; 401 sans session) ; 20 liens par heure et par compte. Journal :
  « a demandé un lien de connexion au site de gestion » (`admin_site_link`).
* `POST /site/session` : lien inconnu, déjà servi ou expiré → 401 (`LINK_INVALID`, `LINK_USED`,
  `LINK_EXPIRED`) ; le compte doit être encore admin et actif. 30 essais par 15 minutes et par
  adresse. Journal : « Connexion au site de gestion » (`site_login`, type « Site de gestion »).
  Aucune adresse IP ni localisation n'est gardée pour la session (le Journal garde, comme pour
  toute action d'admin, l'empreinte salée de l'adresse — jamais l'adresse).
* 2.180 — `POST /site/session/web {}` : la session du **site public** (cookie web, jamais un
  `player_id` envoyé) ouvre une session du site de gestion, si le compte est admin et actif. Sans
  session web → 401 (`WEB_SESSION_REQUIRED`) ; compte non admin → 404 (comme une route inconnue) ;
  même CSRF et même limite que `session`. Journal : `site_login` avec `via: "web"` (`"link"` pour le
  lien du jeu). Le site de gestion l'essaie de lui-même quand il n'a pas encore de session.
* Toute route `/api/v1/site/*` (sauf `session` et `session/web`) exige le cookie **et** revérifie à chaque requête
  que le compte est admin et actif : sans cookie → 401 `SITE_SESSION_REQUIRED` ; session expirée
  ou inconnue → 401 `SITE_SESSION_EXPIRED` (cookie effacé) ; rôle retiré ou compte suspendu →
  404 et **toutes** les sessions du site de ce compte sont supprimées.
* **CSRF** : toute requête autre que GET/HEAD exige l'en-tête `X-Cosmic-Site: 1` et un `Origin`
  égal à l'origine du Worker (403 `CSRF_REJECTED`) ; le cookie est `SameSite=Strict` et limité
  à `/api/v1/site`.
* « Déconnexion » (`POST /site/logout`) supprime la session. La maintenance quotidienne efface
  les liens et sessions expirés. Les liens et sessions ne sont jamais sauvegardés
  (`backups.ts`, tables exclues).

## Sécurité des pages

Les pages (`server/site/` : HTML, CSS, modules JavaScript sans bibliothèque, sans police ni CDN
extérieurs) sont servies par le Worker, qui ajoute :
`Content-Security-Policy: default-src 'self'; img-src 'self' blob: data:; media-src 'self';
script-src 'self'; style-src 'self'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none';
form-action 'none'`, `X-Content-Type-Options: nosniff`, `Referrer-Policy: no-referrer`,
`X-Frame-Options: DENY`, `Cross-Origin-Opener-Policy: same-origin`, `Permissions-Policy`,
`Cache-Control: no-cache`. Aucun script ni style en ligne ; le site n'écrit jamais de HTML venu
du serveur (texte seulement). Les fichiers d'assets sont servis avec `nosniff`,
`Cross-Origin-Resource-Policy: same-origin` et une CSP `sandbox`.

## Paquet d'assets

Le paquet est construit avec chaque version du jeu (outil du jeu, hors du serveur) :

* R2 `assetpacks/<sha256>/pack.bin` : les fichiers mis bout à bout, puis les vignettes ;
* R2 `assetpacks/<sha256>/manifest.json` : `{format: "cosmic.asset_pack", formatVersion: 1,
  gameVersion, packSha256, packBytes, folders: [{id, name, parent, order, count, bytes}],
  assets: [{path, name, folder, type, bytes, sha256, crc32, offset, length, width, height, sheet,
  frames, clips, durationMs, uses, unused, thumb: {offset, length, width, height} | null}]}` ;
* D1 `asset_packs` (migration `0321_site_assets.sql`) : une ligne par paquet publié. Le paquet
  **actuel** est celui dont `published_at` est le plus récent. Sans ligne, le site le dit
  (« Aucun paquet d'assets n'est encore publié. ») et ne montre aucun asset.

Le serveur vérifie la ligne et le manifeste avant de servir quoi que ce soit : clés R2 égales à
`assetpacks/<sha256>/…`, `packSha256` = `sha256`, `packBytes` = `pack_bytes`, format et version ;
sinon 503 `ASSET_PACK_UNAVAILABLE`. Une entrée invalide (chemin non sûr, doublon, position hors du
paquet, taille incohérente) est écartée et comptée (`pack.dropped`, affiché). Un fichier n'est lu
que par **son chemin exact** du manifeste (jamais une clé R2 construite à partir de la requête),
par une lecture partielle de `pack.bin` (`offset`, `length`) ; les requêtes HTTP `Range` sont
honorées (206/416). Le ZIP d'un dossier (sous-dossiers compris) est un ZIP **STORED** écrit à la
volée avec une longueur exacte et les CRC-32 du manifeste, limité à **300 Mo et 20 000 fichiers**
(au-delà : 413 `ZIP_TOO_LARGE`, message en français ; le site grise le bouton et l'explique).

Favoris : par compte, chemin d'un asset du paquet actuel, 1 000 au plus ; un favori dont l'asset a
quitté le paquet est montré à part (« n'est plus dans le paquet actuel ») avec « Retirer ».

### Ce que le script de publication doit faire

Pour chaque version publiée (après la migration `0321` et le déploiement du Worker) :

1. Construire `pack.bin` et `manifest.json` (outil du jeu). `<sha256>` = SHA-256 de `pack.bin`, en
   hexadécimal minuscule ; `manifest.packSha256` = `<sha256>` ; `manifest.packBytes` = taille de
   `pack.bin`.
2. Envoyer les deux fichiers dans le bucket R2 de l'environnement, **avant** la ligne D1 :
   ```bash
   cd server
   npx wrangler r2 object put cosmic-online-staging-files/assetpacks/<sha256>/pack.bin \
       --file pack.bin --content-type application/octet-stream --remote --env staging
   npx wrangler r2 object put cosmic-online-staging-files/assetpacks/<sha256>/manifest.json \
       --file manifest.json --content-type application/json --remote --env staging
   ```
   (production : bucket `cosmic-online-prod-files`, sans `--env`.)
3. Enregistrer le paquet (une migration de la version, ou `wrangler d1 execute`) :
   ```sql
   INSERT INTO asset_packs (sha256, game_version, pack_key, manifest_key, pack_bytes, asset_count, published_at)
   VALUES ('<sha256>', '<version du jeu>', 'assetpacks/<sha256>/pack.bin', 'assetpacks/<sha256>/manifest.json',
           <taille de pack.bin>, <nombre d'assets>, '<date ISO UTC, ex. 2026-12-13T10:00:00.000Z>')
   ON CONFLICT (sha256) DO NOTHING;
   ```
   `pack_bytes` doit être exactement `manifest.packBytes`. Un paquet identique (même empreinte)
   n'est pas republié ; pour le remettre « actuel », il faut une nouvelle ligne ou mettre à jour
   `published_at`.
4. Vérifier : « État du serveur » du site montre la version, « Fichiers dans R2 : présents ».

Les fichiers `assetpacks/` ne sont pas copiés par les sauvegardes du serveur (ils se reconstruisent
depuis le dépôt) ; la table `asset_packs` l'est.

## Textures remplacées (étape 2, 2.149)

Une texture du paquet (fichier PNG de type `image`) peut être remplacée en ligne. **Affichage
seulement** : la simulation déterministe ne lit jamais un fichier remplacé ; un PNG que la
simulation ou les replays lisent est marqué `"locked": "simulation"` dans le manifeste (outil du
jeu) et le serveur refuse de le remplacer. Les parties, replays et records ne changent donc pas.

### Sur le site

* **Fiche d'une texture** (panneau de l'explorateur › « Ouvrir la fiche », adresse
  `#/assets?f=…&a=<chemin>&v=fiche`, « Retour à l'explorateur » ou « Précédent ») :
  * **Avant / après** : deux listes (« Avant », « Après » : l'original ou une révision), en
    « Côte à côte » (défilement lié) ou « Curseur superposé » (l'après recouvre l'avant à partir du
    curseur, réglable à la souris ou au clavier), zoom « Ajuster » (échelle entière, pixels nets),
    ×1, ×2, ×4, ×8, fond damier / sombre / clair. Pour une planche, « Animations » joue les clips du
    manifeste (les animations dont `sheet` est ce fichier) sur les deux versions en même temps.
  * **Vérifications du serveur** de la version « après » (celles enregistrées à l'import), et une
    alerte quand la révision a été faite sur un autre original.
  * **Importer une nouvelle version** : glisser-déposer un PNG ou « Choisir un fichier… » ; le
    résultat (révision créée, ou la liste des vérifications avec celles qui échouent) s'affiche.
  * **Décision** pour la version « après », chaque bouton avec une confirmation (Échap annule) :
    « Publier pour tous les joueurs », « Essayer d'abord dans mon jeu » / « Arrêter l'essai dans mon
    jeu », « Refuser la proposition », « Republier cette révision » (une révision retirée : c'est
    ainsi qu'on rétablit une ancienne version), « Revenir à l'original ».
  * **Historique** : de la plus récente à l'original, chaque version cliquable (elle passe en
    « après ») avec son état, qui l'a importée, publiée, retirée ou refusée, qui l'essaie, et
    « Télécharger ».
* **« Modifiés »** (arbre ; « Modifiés et propositions » jusqu'à la 2.151) : tous les assets qui ont **au moins
  deux versions**, l'original et une révision, quel que soit son état (en ligne, proposée, essayée, refusée ou
  retirée), les plus récents d'abord ; ceux qui ont quitté le paquet sont listés à part. Il se déplie en
  **les mêmes dossiers que l'arbre**, réduits à ceux qui contiennent un asset modifié, avec leur nombre
  (sous-dossiers compris) ; chacun liste ses assets modifiés (adresse `#/assets?f=@modifies:<dossier>`). Les
  vignettes portent des pastilles « Modifié », « Proposition », « Essai », « ×2 » / « ×4 », et « N versions »
  quand aucune révision n'est en ligne ni en attente (toutes refusées ou retirées).
* **Plusieurs fichiers à la fois** (2.151, `site/bulk.js`) :
  * **Importer** : des PNG, un dossier ou un `.zip` glissés sur la grille d'un dossier (ou choisis avec
    « Importer des PNG ou un .zip… »). Le `.zip` est ouvert dans le navigateur (fichiers stockés ou
    compressés, ni ZIP64 ni mot de passe), seuls ses PNG sont envoyés. Chaque PNG va à **l'asset du même
    nom** dans le dossier affiché et ses sous-dossiers (« Tous les assets » : tout le paquet) ; un suffixe
    `_x2`, `_x4`, `@2x`, `@4x` est ignoré ; si deux assets portent ce nom, le chemin du fichier dans le `.zip`
    ou le dossier départage (ses derniers dossiers), sinon il est écarté. La liste est montrée d'abord
    (reconnus, non importés avec la raison : autre dossier, nom ambigu, verrouillé, plus de 16 Mo, en
    double ; fichiers ignorés), puis « Importer N révisions » envoie chaque fichier par la route d'import
    (trois à la fois) : une **proposition** par fichier, rien n'est publié, chaque refus du serveur est
    dit ligne par ligne. Au plus 1 000 PNG par import, et la limite d'imports par heure s'applique.
  * **Publier** : **Ctrl+clic** (ou Ctrl+Entrée, Cmd sur Mac) sélectionne des vignettes, dans tous les
    dossiers depuis la 2.152 (la sélection reste d'un dossier à l'autre) ; dans « Modifiés », « Publier la sélection (N) » et « Tout
    publier (N) » (les assets de la vue, filtres compris) publient la **dernière proposition en attente**
    de chacun, après une confirmation qui les nomme, l'une après l'autre par la route de publication (même
    contrôle, même Journal) ; un asset sans proposition en attente ne change pas.
* Une texture modifiée montre **sa version publiée** dans la vignette, l'aperçu (une note le dit),
  l'animation qui l'utilise et le ZIP du dossier ; le panneau offre « Télécharger la version
  publiée » et « Télécharger l'original ».

### États d'une révision

`proposed` (importée, en attente) → `published` (en ligne pour tous ; la révision publiée avant
devient `retired`) → `retired` (gardée, republiable) ; `rejected` (refusée : jamais servie au jeu).
« Essai » n'est pas un état stocké : une ligne `asset_override_trials` (un essai par admin et par
chemin) sur une révision `proposed` ou `retired` ; l'API dit `status: "trial"` tant qu'un admin
actif l'essaie (`stored_status` garde l'état réel). Une seule révision publiée par chemin (index
unique partiel). Publier, essayer, refuser et revenir à l'original vérifient l'état dans le même
lot D1 (`REVISION_CHANGED` si une autre décision est passée avant).

### L'import et ses vérifications

`POST /api/v1/site/assets/upload?path=…`, corps = le PNG (`image/png`), 16 Mo au plus, 300 imports
par heure et par compte. Toutes les vérifications sont faites et rendues en liste (texte français,
modèle et arguments pour la traduction du site) ; une seule échoue → 422 `ASSET_CHECKS_FAILED` et
**rien n'est enregistré** :

1. le chemin est dans le paquet actuel, de type image, et l'original est un PNG lisible ;
2. il n'est pas verrouillé (`locked`) ;
3. poids (non vide, 16 Mo au plus) ;
4. signature PNG ; IHDR en premier (13 octets, CRC juste, méthodes connues, largeur et hauteur > 0) ;
5. chaque bloc entier avec son CRC-32, jusqu'à IEND (vide), rien après ; types de blocs valides ;
   pas de bloc critique inconnu ; PLTE, tRNS et IDAT là où le décodeur du jeu les veut ; IDAT d'un
   seul tenant ;
6. image fixe (pas d'APNG : `acTL`, `fcTL`, `fdAT`) ;
7. format que le jeu lit : le jeu décode avec SDL3_image construit sur **stb_image**
   (`cmake/Dependencies.cmake`) : gris 1/2/4/8/16 bits, RVB 8/16, palette 1/2/4/8, gris + alpha
   8/16, RVBA 8/16 ; 16 bits et entrelacement Adam7 acceptés (le jeu les lit ; 16 bits est signalé
   en information), un profil de couleur aussi (signalé : le jeu l'ignore) ;
8. **la taille** : celle de l'original (×1), ou depuis la 2.151 la même grille à **×2 ou ×4**
   (exactement 2 ou 4 fois sa largeur et sa hauteur ; voir « Haute résolution ») ;
9. les pixels : le flux IDAT décompressé entièrement (`DecompressionStream("deflate")`, zlib avec
   Adler-32) donne exactement le nombre d'octets attendu (un octet de filtre 0–4 par ligne, passes
   Adam7), jamais plus ni moins ;
10. différent de l'original et de toute révision non refusée du chemin.

Puis le fichier va dans R2 (`assetoverrides/<sha256>.png`, une seule copie par contenu), puis sa
ligne (`asset_overrides`, révision n + 1, `proposed`, avec le SHA-256 de l'original remplacé
`base_sha256`, le paquet et la version du jeu, et les vérifications).

### Pour le jeu

* `GET /api/v1/assets/overrides` (session de jeu facultative) : `{generation, overrides: [{path,
  revision, sha256, bytes, width, height, baseSha256, trial, publishedAt, by}]}` ; les révisions
  publiées, et pour la session d'un admin actif ses propres essais (qui remplacent la révision
  publiée du même chemin dans sa liste). `ETag` / `If-None-Match` → 304. Depuis la 2.151,
  `?scales=1,2,4` (voir « Haute résolution ») : chaque entrée porte aussi `scale`.
* `GET /api/v1/assets/overrides/file?sha=<sha256>` : le PNG d'une révision publiée
  (`public, max-age=31536000, immutable`) ou d'un essai de l'admin appelant (`private`, même durée) ;
  tout le reste (refusée, retirée, essai d'un autre) → 404 `OVERRIDE_NOT_FOUND`.
* `GET /api/v1/social/unread` porte `assetsGeneration` : un compteur global (table
  `asset_override_state`) relevé par chaque changement d'un ensemble en ligne (publication, essai
  posé ou arrêté, retour à l'original, refus d'une révision essayée, import d'une sauvegarde) dans
  le même lot D1 que le changement. Le jeu relit la liste quand il change.
* Le jeu n'applique une révision que sur un original livré dont le SHA-256 est `baseSha256`, et
  vérifie le fichier téléchargé (SHA-256, taille PNG) ; il ignore un chemin `locked`.

### Journal

Type « Textures » (`kind=asset`) : `admin_asset_uploaded`, `admin_asset_trial`,
`admin_asset_trial_ended`, `admin_asset_published`, `admin_asset_rejected`, `admin_asset_restored`,
avec `asset: {path, revision, previous_revision, sha256, width, height, scale, bytes}` (révision 0 =
l'original ; un retour à l'original ajoute `trials_ended` ; `scale` depuis la 2.151 : 1, 2 ou 4).

### Sauvegardes

Les tables `asset_overrides` et `asset_override_trials` **sont sauvegardées**, et les fichiers R2
`assetoverrides/` avec elles (ils ne se reconstruisent pas depuis le dépôt). Le compteur
`asset_override_state` ne l'est pas (table exclue : il ne fait que croître) ; l'import d'une
sauvegarde le relève dans son dernier lot, pour que chaque jeu relise la liste.

### Livraison

La migration **`0323_asset_overrides.sql`** (après la `0322` de la 2.148) doit être appliquée
**avant** le déploiement du Worker de la 2.149 (`wrangler d1 migrations apply DB --remote`, par
environnement). Rien d'autre à envoyer : les fichiers remplacés arrivent par le site.

## Clés API, avis, fiche pour une IA d'images, outil (étape 4, 2.150)

Le détail (droits, refus, contrat HTTP d'une tâche planifiée, l'outil) est dans [API_KEYS.md](API_KEYS.md).

* **Clés API** (page « Clés API et outil ») : `cpk_…`, montrée une fois ; droits `read`, `comment`,
  `propose`, `publish` ; 30 jours, 90 jours ou 1 an ; le serveur n'en garde que l'empreinte SHA-256 et les
  4 derniers caractères. Chaque route d'asset accepte le cookie + CSRF **ou** `Authorization: Bearer
  cpk_…` avec le droit qu'elle demande (`site.ts` `requireAccess`, une seule implémentation par action) ;
  une clé ne fait jamais plus que le rôle admin de son propriétaire, revérifié à chaque requête. Journal :
  type « Clés API » (`admin_key_created`, `admin_key_revoked`, `admin_key_refused`).
* **Avis** (carte « Avis » sous la fiche) : texte de 1 à 4 000 caractères, réponses sur un niveau, 4
  captures PNG au plus (2 Mo, 3840 × 2160), privées dans R2 `assetcomments/<sha256>.png` ; un avis par une
  clé porte « Automatique » et « via la clé « nom » ». Un avis ne change jamais l'état d'une révision.
  Journal : `admin_asset_commented` (type « Textures »).
* **Fiche pour une IA d'images** (carte « Pour une IA d'images » › « Télécharger la fiche (.zip) ») :
  `original.png`, `gabarit.png` (grille, ancrage, ligne du sol), `palette.png` + `palette.txt` (« Couleurs
  de l'original »), `fiche.md` et `fiche.en.md`. Sous l'import, la commande `cosmic-assets propose …` à
  copier.
* **`cosmic-assets`** : outil en ligne de commande (login, list, get, template, propose, comment…),
  installé à côté du jeu et téléchargeable sur la page « Clés API et outil ».
* **« Modifiés et propositions »** accepte `?since=<instant ISO 8601>` : seulement les propositions
  importées depuis cet instant (pour une tâche planifiée).

### Livraison (2.150)

* La migration **`0326_api_keys.sql`** doit être appliquée **avant** le déploiement du Worker de la 2.150
  (`wrangler d1 migrations apply DB --remote`, par environnement).
* **L'outil** : la CI copie `cosmic-assets.exe` à part dans l'artefact Windows `CosmicPlatformer-Setup`, à
  côté de `CosmicPlatformer-Setup-<version>.exe`. Le script de publication l'envoie dans R2 (bucket des
  fichiers de l'environnement) sous la clé **`tools/cosmic-assets/<version>/cosmic-assets.exe`**, par
  exemple :

  ```bash
  npx wrangler r2 object put "<bucket>/tools/cosmic-assets/2.150.0/cosmic-assets.exe" \
      --file cosmic-assets.exe --content-type application/vnd.microsoft.portable-executable --remote --env staging
  ```

  Le site propose celui de la **dernière version Windows publiée** (`client_releases`) ; tant qu'il n'est
  pas dans R2, le bouton n'est pas affiché et la route répond 404 `TOOL_NOT_PUBLISHED`. Le préfixe `tools/`
  n'est pas sauvegardé (il revient avec chaque version).
* Les tables `api_keys` et `api_key_refusals` ne sont pas sauvegardées ; `asset_comments`,
  `asset_comment_images` et les fichiers R2 `assetcomments/` le sont.

## Haute résolution ×2 / ×4 (étape 6, 2.151)

Une texture remplacée peut être **2 ou 4 fois plus grande** que l'original, sur la même grille à
l'échelle : le jeu la dessine à la taille de l'original, plus détaillée (voir
[ASSET_OVERRIDES.md](../ASSET_OVERRIDES.md) pour le jeu). Affichage seulement, comme toute texture
remplacée : ni la simulation, ni les replays, ni les records ne changent.

**Échelles acceptées** (`pngCheck.ts` `allowedScales`) : ×1 toujours (la taille du jeu livré) ; ×2 et
×4 seulement si les deux côtés restent à **16 384 pixels** au plus et la surface à **67 108 864
pixels** au plus (la limite de texture du jeu ; 2.154, 8192 et 16 777 216 avant). Exemple : un original
de 320 × 960 accepte 320 × 960 (×1), 640 × 1920 (×2) et 1280 × 3840 (×4) ; un fond de 8192 × 16 n'accepte
que ×1 et ×2. La fiche pour une IA lit 16 mégapixels au plus : une révision en ligne plus grande (une
planche de gigaboss en ×2) y est remplacée par l'original. Le poids
reste de 16 Mo au plus, à toutes les échelles. Un fichier verrouillé est refusé à toutes.

**L'import** (`POST /site/assets/upload`, vérification « dimensions ») : ×1 → « Mêmes dimensions que
l'original : L × H pixels » ; ×2 ou ×4 permis → « Résolution ×2 de l'original (acceptées : ×1, ×2 ou
×4) » ; ×2 ou ×4 hors limites → « Résolution ×4 refusée : … dépasse les limites du jeu (16 384 pixels
de côté, 67 108 864 pixels en tout) ; ce fichier accepte ×2 au plus » ; toute autre taille (×3, ×8,
une autre forme, plus petite) → la liste des tailles que ce fichier accepte. La ligne de
`asset_overrides` garde `scale` (migration `0327_asset_hires.sql`, 1 par défaut) ; `width` et
`height` restent la taille réelle du PNG.

**Sur le site** (`fiche.js`, `anim.js`, `assets.js`, `avis.js`) :

* chaque révision dit « ×2 de l'original » ou « ×4 de l'original » (sous l'avant / après, dans
  l'historique : « Taille de l'original (×1) » sinon) ;
* l'avant / après (côte à côte, curseur superposé, animations) montre les deux versions **à la même
  taille**, celle de l'original fois le zoom, à chaque zoom : une image agrandie garde des pixels nets,
  une image réduite (un ×4 au zoom ×1) est lissée ; les clips d'une planche ×2 lisent chaque case à
  ×2 ;
* sous « Importer une nouvelle version » : « Tailles acceptées pour ce fichier : 320 × 960 (×1),
  640 × 1920 (×2), 1 280 × 3 840 (×4) ; 16 Mo au plus » (`asset.accepted_sizes` de
  `GET /site/assets/revisions`, `[{scale, width, height}]`, vide pour un fichier verrouillé) ;
* la décision d'une révision ×2 / ×4 rappelle que seuls les jeux 2.151 ou plus récents la reçoivent ;
* « Modifiés et propositions » et le panneau d'un asset : une pastille « ×2 » / « ×4 » (révision en
  ligne ou proposée, détail au survol), l'échelle de la révision en ligne et des propositions ; la
  vignette et l'aperçu d'une version ×2 / ×4 sont lissés (réduits) ;
* « Pour une IA d'images » : le choix ×1 / ×2 / ×4 parmi les tailles acceptées ; la fiche
  (`GET /site/assets/template?path=&scale=2|4`, `<nom>-fiche-x2.zip`) donne `gabarit.png` (chaque
  trait épais d'un pixel de l'original) et `original.png` à cette taille (l'original agrandi sans
  lissage ; une révision publiée ×4 réduite à ×2 en moyennant chaque carré, transparence comprise),
  et `fiche.md` / `fiche.en.md` la taille à dessiner. Refus : 409 `SCALE_NOT_ALLOWED` (avec les
  tailles acceptées), `ASSET_LOCKED` à ×2 / ×4 pour un fichier verrouillé ;
* Journal : l'échelle (`asset.scale`) suit le chemin et la révision (« ×2 de l'original ») ; dans le
  jeu, la ligne porte « ×2 » ou « ×4 ».

**Pour le jeu** : `GET /api/v1/assets/overrides?scales=1,2,4` (le jeu 2.151) : chaque entrée porte
`scale`. **Sans `scales`** (un jeu 2.149 ou 2.150), seules les révisions ×1 sont servies, sans `scale`,
octet pour octet comme avant (même ETag : pas de nouveau téléchargement après le déploiement) ; un essai
×2 / ×4 est écarté avant de remplacer quoi que ce soit, ce jeu garde donc la version ×1 publiée. Les
`scales` inconnues sont ignorées (×1 toujours compris) ; l'ETag dépend des échelles demandées.
`assetsGeneration` ne change pas.

**L'outil** : `cosmic-assets template <chemin> --scale 2|4` (`<nom>-fiche-x2.zip`) ; `propose` envoie
toute taille et affiche les vérifications du serveur, qui décide ; `list` dit « révision 3 en ligne
(×2) ».

Tests : `server/test/assetHires.test.ts` (import ×1 / ×2 / ×4 et refus, limites 16 384 et 67 108 864,
fichier verrouillé, liste du jeu avec et sans `scales`, ETag, essai ×4 d'un admin sur un ×1 publié,
« Modifiés et propositions », Journal, fiche à ×2 / ×4, réduction et agrandissement, codec PNG) ;
`assetOverrides.test.ts` (×3 et autre forme refusés) ; `tests/test_cosmic_assets.cpp` (`--scale`).

### Livraison (2.151)

* La migration **`0327_asset_hires.sql`** (colonne `scale` de `asset_overrides`) doit être appliquée
  **avant** le déploiement du Worker de la 2.151 (`wrangler d1 migrations apply DB --remote`, par
  environnement). Les révisions déjà importées valent ×1.
* Le Worker 2.151 sert les jeux 2.149 et 2.150 comme avant (ils ne demandent pas `scales`).

## Atelier Claude (2.152)

Claude redessine des textures en dessin vectoriel, case par case, depuis le site, en direct.

* **Ouvrir** : Ctrl+clic sur des vignettes (dans n'importe quel dossier), puis « Redessiner avec Claude
  (N) » : N compte les PNG remplaçables de la sélection (non verrouillés ; une animation compte pour sa
  planche). L'atelier remplace l'explorateur ; « Retour aux assets » le ferme, sauf pendant un dessin :
  Claude continue alors en arrière-plan, un bandeau en haut d'Assets donne l'avancée de chaque texture et
  « Revenir à l'atelier » ; une sélection faite pendant ce temps s'ajoute à la file (« Ajouter à
  l'atelier (N) »). Fermer l'onglet pendant un dessin demande confirmation.
* **Découpage** : `GET /site/ai/plan` donne la grille des animations de la planche et les cases que leurs
  clips utilisent ; une image sans animation est coupée en carrés de sa hauteur (une bande d'icônes), ou
  de sa largeur si elle est debout, sinon gardée entière ; « Découpage en cases » change la taille tant
  que rien n'est dessiné. Les cases vides (transparentes) sont sautées.
* **Réglages** : taille du dessin (×1, ×2, ×4 parmi celles que le fichier accepte, la plus grande par
  défaut ; changer de taille redessine les cases depuis leur SVG, sans rappeler Claude), soin de Claude
  (`effort` low / medium / high), relecture (un appel de plus par case : Claude voit son rendu à côté de
  l'original et répond « OK » ou corrige), consignes pour toute la planche.
* **Dessiner** : trois cases à la fois (la première d'une planche seule : elle sert de modèle aux autres) ;
  la discussion reste sur la case qu'elle montre tant que celle-ci se dessine. Claude reçoit la case agrandie en pixels nets sur fond sombre, la
  palette de l'original, les deux premiers SVG déjà acceptés de la planche (même trait, même lumière) et
  les consignes. Le navigateur vérifie chaque SVG (une seule racine `<svg>`, `viewBox="0 0 L H"` de la
  case, liste d'éléments permis, ni `on…`, ni référence externe, ni `data:`, 200 000 caractères au plus)
  et le dessine comme **image** (jamais comme page) ; un SVG refusé est renvoyé une fois avec la raison.
  « Enchaîner avec les textures suivantes » continue sur la file ; « Arrêter » coupe la réponse en cours.
* **Relances** : un refus qui passe (réseau coupé, serveur ou Claude occupé : 429, 5xx, réponse
  interrompue) est redemandé tout seul après 10, 20, 40, 60 puis 60 s (ou le `retry-after` du serveur),
  avec une note dans la discussion de la case. Les **notifications Windows** du navigateur (permission
  demandée au premier « Dessiner ») disent chaque relance et la fin d'une série : « dessins terminés »
  (avec le nombre de cases) ou « arrêté » (avec la raison).
* **Rien n'est perdu** : chaque case dessinée est gardée tout de suite dans le navigateur (localStorage,
  avec les réglages de sa texture) : un plantage, un onglet fermé ou un redémarrage ne perd rien ; rouvrir
  la texture remet ses dessins (sans la discussion d'avant : un message repart du dessin). Quitter
  l'atelier ne demande confirmation que pendant un dessin.
* **Reprendre** : une série arrêtée (refus qui ne passe pas après les relances) montre un bandeau en
  haut de l'atelier, « Reprendre où ça en était » ; un travail non fini (plantage pendant une série, ou
  dessins pas encore proposés) montre un bandeau en haut d'Assets : « Reprendre où ça en était » (rouvre
  la file, remet les dessins, dessine les cases restantes), « Oublier ces dessins ». « Relancer
  automatiquement » (gardé dans le navigateur) relance seul : après 60 s dans l'atelier (15 min quand le
  plafond du jour est atteint ; jamais pour une clé absente ou refusée), après 20 s dans Assets quand une
  série a été coupée par un plantage. La notification « arrêté » n'est pas répétée pour la même erreur.
* **Deux postes** : chaque poste a sa propre session du site (même compte possible) ; une seule clé
  Claude, celle du serveur, sert à tous. Une texture de la file de l'atelier pas encore proposée (en
  cours ou **en attente**, les 200 premières), ou dont une case se dessine, est **tenue** par la session de ce poste (`ai_locks`, 3 minutes,
  renouvelées chaque minute par `POST /site/ai/locks` et par chaque réponse ; libérée en quittant
  l'atelier ; chaque onglet ne relâche que les siennes, `release`). L'autre poste la voit marquée **✎**
  dans Assets (sur la vignette et sur ses dossiers, relu toutes les 10 s et dès le retour sur l'onglet ; un ✎ qui disparaît fait relire « Modifiés », où le dessin
  proposé apparaît) et dans la file de l'atelier,
  ne peut pas la dessiner (409 `AI_TEXTURE_BUSY`, `details.by`, `details.since`, `details.key`) et la
  saute en enchaînant. Une **clé API** (droit `propose`) peut tenir une texture aussi
  (`POST /site/ai/locks {paths, release, progress}`) : un dessin fait hors du site (cosmic-assets, Claude
  Code) est marqué ✎ de la même façon. Le badge ✎ dit l'avancement et qui dessine : « ✎ 40 % · ce poste »,
  « ✎ 40 % · <nom de la clé> » ou « ✎ 40 % · <compte> » (`progress` 0 à 100, dit par celui qui dessine :
  l'atelier l'envoie après une case dessinée, au plus toutes les 30 s ; migration 0331).
* **Discussion** : une case choisie montre sa conversation ; la réponse s'écrit en direct (le SVG est
  résumé à sa longueur, le dessin montré dessous) ; un message (Entrée envoie, Maj+Entrée va à la ligne)
  demande une correction à Claude, qui garde la conversation de la case ; « Redessiner cette case »
  repart de zéro ; « Garder l'original pour cette case ».
* **Proposer la planche** : l'original agrandi en pixels nets, chaque case dessinée à sa place, envoyé par
  la route d'import (`POST /site/assets/upload`) : une **proposition** avec toutes les vérifications d'un
  import, à essayer puis publier depuis sa fiche. « Télécharger le PNG » donne la même planche.
* **Serveur** (`server/src/aiDraw.ts`) : la clé est le secret `ANTHROPIC_API_KEY` du Worker
  ([SECRETS.md](SECRETS.md)), jamais envoyée au navigateur ; le modèle, le prompt système (style HD, règles
  SVG, format des réponses) et la longueur des réponses sont ceux du serveur. `POST /site/ai/turn`
  reconstruit la conversation champ par champ (rôles alternés ; texte et PNG en base64 de l'administrateur,
  60 messages, 16 images de 2 Mo au plus ; seuls les blocs de Claude reviennent) et relaie la réponse en
  `text/event-stream` : les événements de l'API Messages tels qu'ils arrivent, **sans les lire** (la page
  assemble la réponse ; les lire un à un dépassait les 10 ms de CPU d'une requête de l'offre gratuite de
  Workers : « Worker exceeded CPU time limit »), puis `done` | `failed` (coût, dépense du jour) ; le
  serveur ne lit que `message_start`, `message_delta` et `error`, à la fin. Un refus du modèle passe
  au modèle de repli du serveur d'Anthropic (`fallback`). Chaque réponse est comptée dans `ai_usage`
  (jetons et coût estimé, jamais la conversation) ; le plafond du jour (`AI_DAILY_BUDGET_USD`, 10 $ par
  défaut, jour UTC) est vérifié avant chaque appel (409 `AI_BUDGET_REACHED`). Session du site seulement
  (pas de clé API), 600 réponses par heure et par compte. La dépense affichée est une estimation ; la
  facture réelle est dans la Claude Console.
* **Livraison** : appliquer les migrations **`0329_ai_usage.sql`** et **`0330_ai_locks.sql`** avant le Worker ; sans le secret, l'atelier
  s'ouvre et explique comment l'ajouter. Tests : `server/test/aiDraw.test.ts` (Claude simulé).

## Éditeur de niveaux et d'entités

Section **Éditeur** (`#/editor`, `server/site/editor.js`, `server/src/siteEditor.ts`, migration 0356).

* **Ouvrir** : un niveau de la campagne ou une entité, depuis le serveur (sa révision publiée par un
  administrateur, `GET /site/editor/level|enemy`) ou depuis un fichier du jeu (`data/levels/<id>.json`,
  `data/enemies/<id>.json`) quand sa version en ligne est celle du jeu (le serveur n'a pas ces fichiers).
* **Niveau** : canvas (terrain et objets aux couleurs de l'éditeur du jeu, zoom à la molette, défilement en
  glissant le fond), sélection, déplacement et redimensionnement (grille du type, Alt : sans grille), flèches,
  Suppr, Ctrl+Z, « Aller à l'objet… », ajout au centre de la vue, panneau des propriétés tiré des définitions du
  jeu. **Entité** : formulaire sur son JSON (nombres, textes, oui/non ; listes et objets en JSON).
* **Claude** (la clé reste sur le Worker, `aiDraw.streamMessages`, plafond du jour commun avec l'Atelier) :
  il répond par petites opérations (`add`, `set`, `del`, `doc`, une ligne JSON chacune dans un bloc
  ` ```ops `) ; la page applique chacune dès qu'elle arrive, après `POST /site/editor/check` (types et
  propriétés connus, bornes) : objet surligné, vue centrée, une ligne au journal. Une opération refusée est
  montrée et n'est pas appliquée (Claude l'apprend au tour suivant). Tout reste un brouillon : diff complet,
  « Annuler la dernière étape », « Tout annuler », « Accepter ».
* **Publier sur le jeu** : choix obligatoire « Garder les records » / « Réinitialiser les records ». Le serveur
  revérifie tout (taille, JSON, format, types et propriétés connus) et met la demande en file
  (`site_publications`). L'empreinte classée, le manifeste et les étapes de la campagne (sceaux, stations,
  note) ne se calculent que dans le jeu : **le jeu de l'administrateur qui a demandé** (même compte, connecté,
  ADMINISTRATION) la prend à un « moment sûr » (`game/GameServicesSitePublications.cpp`), la prépare comme ses
  éditeurs, la publie par les routes habituelles (`POST /admin/campaign/{id}/revisions`,
  `POST /admin/enemies/{id}/revisions`) avec le choix des records, puis rend compte ; le site suit l'état
  (en attente, en cours, publiée, échec).
* **Resynchronisation** : `contentStamp` (`GET /social/unread`, toutes les 30 s avec un compte) et
  `content_stamp` (`GET /events`, toutes les 2 min sans compte) changent à chaque publication ; le jeu relit
  alors les manifestes 20 s plus tard (cache du bord), aussi à son retour en ligne, et toutes les 30 min (10 sans
  tampon). Ce qui arrive pendant une partie n'est appliqué qu'au prochain « moment sûr » (le prochain
  chargement joue la nouvelle version). Hors ligne et sans compte, le jeu joue ce qu'il a.
* **Catalogue des types** : `server/src/objectTypes.json`, exporté depuis `game/levels/ObjectTypes.cpp` par
  `COSMIC_WRITE_OBJECT_TYPES=1 cosmic_tests "Object types"` (le test échoue s'il n'est plus à jour). Chaque type
  et propriété porte `since`, la première version du jeu qui le connaît (gardée d'un export à l'autre ; un
  nouveau reçoit la version du jeu qui l'exporte). La version demandée par un niveau (la plus haute de ses
  types et propriétés) est enregistrée avec la demande : un jeu plus ancien ne la prend pas
  (`GAME_UPDATE_REQUIRED`), et la révision publiée ne va qu'aux jeux d'au moins la version de celui qui l'a
  publiée.
* **Livrer le site seul** : `cd server && npm run deploy:production` (après `npm run db:migrate:production`
  pour 0356) ; aucune version du jeu n'est nécessaire. **Nouvelle mécanique** : l'ajouter au jeu
  (`ObjectTypes.cpp`), régénérer `objectTypes.json` (commande ci-dessus), redéployer le serveur ; le site la
  propose aussitôt, et ses niveaux ne vont qu'aux jeux qui la connaissent.

### Config › Boss et gardiens, Prix des boutiques (2.216)

Admin › Config a trois onglets : **Reliques** (2.178), **Boss et gardiens** et **Prix des boutiques** (un quatrième depuis la 2.217, plus bas). Le second ouvre un boss ou un gardien
(les entités qui ont un bloc `boss`) sur sa révision en ligne, sinon sur la définition du jeu
(`server/src/bossCatalog.json`, écrit par `node scripts/enemies-catalog.mjs` ; le test C++ « Boss catalogue » échoue
s'il n'est plus à jour). On y règle ses points de vie, ses dégâts au contact, les dégâts, la recharge et l'annonce de
chaque attaque, et à chaque phase son seuil de PV, les attaques qu'elle peut lancer, son multiplicateur de recharge
(moins de 1 : plus souvent), de vitesse et son combo. « Publier sur le jeu » envoie la même demande que l'éditeur
(`POST /site/editor/publications`, contrôlée par le serveur puis par le jeu de l'administrateur, connecté avec ce
compte) ; chaque jeu prend la révision au retour au menu, l'Outremonde compris (vraiment depuis la 2.224 :
[ENEMY_REVISIONS.md § 2](ENEMY_REVISIONS.md)). Le formulaire suit l'avancement de sa demande (en attente, publiée,
échec).

2.224 : chaque attaque a son image et son « Aperçu » (`site/attack-preview.js`, le même que les créatures : planches
du jeu, chiffres ; le catalogue de l'éditeur donne le nom des genres d'attaques et les feuilles des tirs dans l'ordre du
jeu, `projectileSheets` de `src/bossCatalog.json`). « Hériter d'une autre entité » : on choisit une entité (sa
révision en ligne, sinon la définition du jeu) et on coche ses attaques ; chacune est copiée entière dans les attaques
du boss sous l'identifiant `<entité>:<attaque>` (son point de départ fixe retiré, ses animations gardées seulement si
la planche du boss les a), puis se coche dans les phases comme les siennes ; décochée ou « Retirée », elle quitte aussi
chaque phase. Le serveur la contrôle comme le reste de la définition, et le jeu la joue avec les règles de son genre
(une attaque propre à une arène peut ne rien faire ailleurs).

**Prix des boutiques** liste chaque boutique de l'Outremonde et ses articles, avec le prix du monde de cette livraison
(le catalogue du wiki, `src/wikiOutremonde.generated.json`) ; un champ vide garde celui du monde. Les prix changés vont
dans `outremonde_prices` (migration 0391, `src/outremondePrices.ts`), au Journal (`admin_outremonde_prices`), et dans
le « content stamp » : chaque jeu en ligne les relit aussitôt (`GET /outremonde/prices`, public), les applique par-dessus
ceux du monde (`Catalogue::setPrix` : seulement un objet qu'une boutique vend, de 1 à 99 999 éclats) et les garde pour
jouer hors ligne (`<utilisateur>/online/outremonde_prices.json`). Ils restent valables d'une version du monde à l'autre.

### Config › Force selon la distance (2.220)

Un onglet liste les cinq paliers de distance au Seuil du monde (0 à 19 salles, 20 à 39, 40 à 59, 60 à 79, 80 et plus),
chacun avec le pourcentage du monde (+0, +25, +50, +75, +100 % de PV et de coups) et celui qu'on y met (0 à 300 %, vide :
celui du monde). Les créatures attaquent moitié autant plus souvent ; les boss ne changent pas. Les pourcentages vont
dans `outremonde_forces` (migration 0396, `src/outremondeForces.ts`), au Journal (`admin_outremonde_forces`) et dans le
« content stamp » : chaque jeu en ligne les relit (`GET /outremonde/forces`, public), les garde hors ligne
(`<utilisateur>/online/outremonde_forces.json`) et les pose sur la prochaine visite construite (une entrée dans
l'Outremonde, une chute) ; une visite commencée garde les siens.

### Config › Formes de Nova (2.235)

Une section par forme de Nova dans l'Outremonde (Mini, Foreuse, Boule, Géante, Poisson, Ressort, Ombre, Hélicoptère) ;
chaque réglage (tous les nombres qui règlent la forme : taille de sa boîte, vitesses, sauts, contrôle en l'air, recul,
cœurs perdus par coup, élan de la Boule, méga-rebond du Ressort, rotor de l'Hélicoptère…) avec son nom et son unité
(`FORME_REGLAGES` de `config.js`), sa valeur d'origine, ses bornes et un bouton « Valeur d'origine » (vide le champ ;
« Enregistrer » remet alors l'origine). Les ids, origines et bornes viennent du serveur (`src/outremondeFormes.ts`, la
même table que le jeu, `game/outremonde/FormesReglages.cpp` : tests/test_outremonde_reglages.cpp les compare) ; il
refuse un id inconnu, une valeur hors bornes ou non entière là où il faut un entier. Les valeurs changées vont dans
`outremonde_formes` (migration `9999_outremonde_formes.sql`, à renuméroter), au Journal (`admin_outremonde_formes`) et
dans le « content stamp » : chaque jeu en ligne les relit (`GET /outremonde/formes`, public), les garde hors ligne
(`<utilisateur>/online/outremonde_formes.json`), les borne à son tour et les écrit dans la prochaine visite construite
(son niveau : `metadata.outremonde.reglagesFormes`, docs/OUTREMONDE.md « Les réglages des formes ») ; une visite
commencée garde les siens.

### Config › Créatures selon la distance (2.222)

On choisit une créature ordinaire de l'Outremonde (par région ; les boss se règlent dans « Boss et gardiens ») ; pour
chacun des cinq paliers de distance au Seuil, on lui donne ses PV en plus et ses coups en plus à part (0 à 300 %, vide :
le pourcentage du palier de « Force selon la distance », sinon celui du monde) et, en cochant « Choisir les attaques »,
les attaques qu'elle peut lancer (sinon : celles que sa définition ouvre à ce palier, `outremondeDes`, montré « débloquée
dès N salles »). Les créatures et leurs attaques viennent de `src/creatureCatalog.json` (écrit par
`scripts/enemies-catalog.mjs`, vérifié par tests/test_object_types_export.cpp) : le serveur refuse une créature ou une
attaque qu'il ne connaît pas. Les réglages vont dans `outremonde_creatures` (migration 0399,
`src/outremondeCreatures.ts`), au Journal (`admin_outremonde_creatures`) et dans le « content stamp » : chaque jeu en
ligne les relit (`GET /outremonde/creatures`, public), les garde hors ligne (`<utilisateur>/online/outremonde_creatures.json`)
et les pose sur la prochaine visite construite.

2.223 : chaque créature a son image (celle du wiki, `outremonde-fiches-art.js`, réduite à sa case) dans une liste par
région où l'on cherche par le nom (le `picker` des boss, `bosses.js`), et chaque attaque la sienne (la première image de
son tir, sinon l'image d'attaque de la créature). Dans chaque palier, « Hériter d'une autre créature » coche ou décoche
les attaques des autres créatures de l'Outremonde (`créature:attaque`, 24 attaques au plus par palier) : la créature les
lance avec ses propres animations (`Enemy::keepAttacks`, simulation 42). « Aperçu » joue l'attaque avec les planches du
jeu (le paquet d'assets, `GET /assets/file`) : préparation, coup, repos et recharge à leur durée, tirs à leur vitesse,
leur écart et leur gravité, portée marquée ; puis ses chiffres (genre, dégâts, portée, temps, tirs, recul). Le schéma ne
dessine ni le guidage des tirs ni les règles propres à certaines attaques, et le dit. Le catalogue porte pour cela
l'animation et la taille de chaque créature, ses attaques entières et la planche de chaque tir (`projectileSheet`, de
`animations/projectiles.json` ou de `kMoreProjectiles`).

### Config › Commentaires des salles (2.217)

Le quatrième onglet liste, du plus récent au plus ancien, les commentaires qu'un administrateur envoie du mode admin
du jeu (« Commenter cette salle », `POST /outremonde/comments`, session du jeu avec le rôle admin : la salle, le texte de
1 à 1 000 caractères, la version du jeu). Ils sont gardés dans `outremonde_comments` (migration 0393,
`src/outremondeComments.ts`), notés au Journal (`admin_outremonde_comment`) et copiés, tous, dans R2
`outremonde/commentaires.json` après chacun : c'est là que le développeur les lit (`wrangler r2 object get`). Il répond
dans R2 `outremonde/commentaires_suivi.json` : `{"<id>": {"status": "lu" | "en_cours" | "corrige" | "ecarte",
"note": {"fr", "en"}, "version": "2.218.0", "rooms": ["r0_1", …]}}`. L'onglet (`GET /site/config/comments`) montre
chaque commentaire avec cet avancement : l'état, la note (en anglais si le site l'est et qu'elle existe), la version
qui livre la correction et les autres salles du même genre changées avec elle. Une entrée mal formée du suivi est
laissée de côté ; sans suivi, « Envoyé, pas encore lu ». L'onglet ne fait que lire : on écrit depuis le jeu.

### Config › Retouches des salles (2.228)

Les salles qu'un administrateur a refaites dans l'éditeur du jeu (mode admin › « Éditer cette salle » › « Envoyer la
retouche », `POST /outremonde/retouches`, docs/OUTREMONDE_VOYAGE.md « Mode admin »), de la plus récente à la plus
ancienne (`GET /site/config/retouches`, `src/outremondeRetouches.ts`, D1 `outremonde_retouches`, migration 0405). Chaque
carte dit la salle, sa région, qui l'a envoyée, quand, avec quelle version du jeu, combien d'objets et d'événements, et
où elle en est : « dans le monde » quand le monde livré avec ce serveur (`index.world.retouches` du wiki) ou le monde
publié depuis (R2 `outremonde/actuel.json`, `retouches`) la nomme, « remplacée » quand une plus récente existe pour la
même salle, sinon « en attente ». Sa carte se dessine en arrivant à l'écran : la salle telle que les joueurs l'ont, et
« Après la retouche » / « Avant (en ligne) » pour passer de l'une à l'autre (le fichier : `GET
/site/config/retouches/{id}`, R2 `outremonde/retouches/<id>.json`). L'onglet ne fait que lire : on retouche depuis le jeu.

## Classements publics (2.175)

`/site/classements.html` : la seule page du site ouverte à tous, sans compte ni connexion (lecture seule ; un
lien « Classements publics » y mène depuis l'en-tête du site de gestion). Quatre onglets, chacun lu dans l'API
publique de la même origine (rien n'est inventé quand c'est vide) :

- **Campagne** : les planètes dans l'ordre de la campagne, leurs niveaux classés (`GET /meta`, sans les niveaux
  EXTRÊME), puis `GET /leaderboards/level/{id}` (meilleur temps vérifié de chaque joueur, version actuelle) ;
- **Joueurs** : les points cosmiques (`GET /leaderboards/global`) ;
- **EXTRÊME** : les niveaux officiels dont la version actuelle a une course (`extreme` de `GET /meta`) et les
  niveaux en ligne EXTRÊME (`GET /community/levels?extreme=1`), classés par `GET /races/board` (score du serveur) ;
- **Niveaux en ligne** : `GET /community/levels?sort=popular`, puis `GET /community/levels/{id}/leaderboard`.

Un pays masqué par le joueur ne s'affiche pas (l'API le donne déjà `null`) ; les performances en attente ne sont
jamais classées. Podium des trois premiers, puis les suivants ; FR / EN comme le reste du site.

## Site communautaire (2.175)

`/site/communaute.html` (`communaute.js`, `communaute.css`) : le site de tous les joueurs, pleine largeur, façon
forum. Les sprites du jeu (Nova, reliques, éclats, portail, créatures des planètes, combinaisons) et les bannières
des planètes viennent de `communaute-art.css` / `communaute-art.js`, écrits par `python3 tools/site/community_art.py`
(data URIs : le Worker n'emporte que des fichiers texte, et la CSP du site refuse tout style en ligne : les styles
calculés passent par le CSSOM, `dom.js`).

Pages : accueil (statistiques `GET /web/stats`, « En direct » `GET /web/activity`, niveaux populaires et récents),
niveaux (filtres, tri, grille ou liste), page d'un niveau (Envoyer au jeu, `.cplanet`, favori, note, fiche,
classement vérifié, commentaires avec réponses, réactions et signalements, versions), créateurs, profils (le pays
seulement s'il est visible), forum, mon espace (file « À jouer », notifications, confidentialité).
Classements (`#/classements/<onglet>`, même mise en page que Niveaux) : campagne (`/leaderboards/level`), joueurs
(`/leaderboards/global`), Duo et Trio (`/coop/times/board`, niveaux non EXTRÊME, officiels et en ligne), EXTRÊME
solo (`/races/board`) ou Duo/Trio (`/coop/board`), niveaux en ligne. Lecture sans compte : niveaux, classements,
créateurs et forum s'affichent pour un visiteur ; seules les actions (envoyer, noter, commenter…) demandent la connexion.

**Connexion.** Le compte du jeu, de deux façons : son mot de passe (`POST /web/login`, sans lier d'ordinateur), ou
dans le jeu « Niveaux en ligne › Ouvrir mon compte sur le site » (`POST /web/link` avec la session du jeu : lien à
usage unique de 5 minutes, `#web=<jeton>`, échangé par `POST /web/session`). Le serveur garde la session dans le
cookie `cosmic_web` (HttpOnly, Secure, SameSite=Strict, Path=/api/v1) ; elle n'ouvre que les routes de la liste
`WEB_ROUTES` (auth.ts : lecture publique, notes, favoris, commentaires, forum, file, notifications, abonnements,
réglages de confidentialité), jamais l'administration, l'export ni la suppression du compte. Chaque changement
porte l'en-tête `x-cosmic-site: 1` et l'origine du site (CSRF). Une requête avec ce cookie n'est jamais mise en
cache de bord.

**Envoyer au jeu.** `POST /web/queue {level_id}` met un niveau publié dans la file du joueur (50 au plus ; renvoyé :
téléchargé de nouveau). Le jeu du même compte voit `siteQueue` dans `GET /social/unread` (toutes les 30 s),
lit `GET /web/queue?pending=1`, télécharge le paquet, l'installe à un « moment sûr » avec les vérifications de tout
paquet (`game/GameServicesSiteQueue.cpp`), puis `POST /web/queue/{id}/delivered` : le site affiche « Installé » et
le niveau est dans « Niveaux en ligne › Du site ». Un paquet refusé reste « En attente du jeu » (dit dans le jeu).

**Fiche.** `PATCH /community/levels/{id} {title?, description?, difficulty?}` : l'auteur seul, sans nouvelle version
(le niveau, ses records et ses notes ne changent pas).

## Forum (2.175)

Catégories fixes (`forum.ts` : annonces — l'équipe seule —, niveaux, speedrun, éditeur, entraide, idées, coop,
hors-sujet). Un sujet (`POST /forum/categories/{c}/topics {title, body}`) est un fil du moteur de commentaires
(`forum_posts`, `FORUM_STORE` de workshop.ts) : mêmes réponses, réactions, modifications, signalements et
modération que les commentaires des niveaux. Son auteur ou un administrateur le ferme (`DELETE /forum/topics/{id}`).

## Fichiers et routes

| Fichier | Rôle |
|---|---|
| `server/site/` | Les pages : `index.html`, `style.css`, `app.js` (connexion, en-tête, sections), `assets.js`, `fiche.js` (fiche d'une texture), `anim.js` (clips des planches), `journal.js`, `status.js`, `api.js`, `i18n.js`, `dom.js` |
| `server/src/site.ts` | Connexion, sessions, CSRF, routes du site |
| `server/src/assetPack.ts` | Lecture et vérification du manifeste, fichiers, vignettes, ZIP |
| `server/src/index.ts` | `serveSite` : `/site/*` depuis `src/siteFiles.generated.ts`, en-têtes de sécurité |
| `server/scripts/site-i18n.mjs` | Traductions du site, puis `src/siteFiles.generated.ts` ; écrit la **version du site** (empreinte de tous ses fichiers) dans `index.html` (`<meta name="site-version">`) et dans `/site/version.json`. Une page ouverte relit `version.json` chaque minute et au retour sur l'onglet : à une nouvelle version, elle se recharge seule (sans Ctrl+F5) si rien ne risque d'être perdu — personne ne s'en sert depuis 20 s ou l'onglet est caché, ni atelier ouvert, ni import ou envoi en cours, ni clé affichée une seule fois, ni dialogue, ni texte tapé — sinon un bandeau le dit, avec « Recharger maintenant » |
| `server/src/assetOverrides.ts` | Textures remplacées : import, révisions, décisions, routes du jeu, compteur |
| `server/src/pngCheck.ts` | Vérifications d'un PNG importé (structure, format, pixels) |
| `server/src/apiKeys.ts` | (2.150) Clés API : création, révocation, vérification à chaque requête, refus au Journal |
| `server/src/assetComments.ts` | (2.150) Avis sous un asset et leurs captures |
| `server/src/assetTemplate.ts`, `pngCodec.ts`, `zip.ts` | (2.150) Fiche pour une IA d'images : gabarit, palette, fiche FR/EN, zip |
| `server/site/keys.js`, `avis.js` | (2.150) Page « Clés API et outil » ; cartes « Avis » et « Pour une IA d'images » |
| `server/site/events.js`, `server/src/liveEvents.ts` | (2.165) Page « Événements » et ses routes ([EVENTS.md](EVENTS.md)) |
| `server/site/bulk.js` | (2.151) Import de plusieurs PNG ou d'un .zip, publication groupée |
| `server/site/atelier.js`, `server/src/aiDraw.ts` | (2.152) Atelier Claude : page, et relais vers Claude avec plafond de dépense |
| `server/migrations/0329_ai_usage.sql` | (2.152) `ai_usage` : jetons et coût estimé de chaque réponse de Claude |
| `server/migrations/0330_ai_locks.sql` | (2.152) `ai_locks` : textures tenues par la session d'un poste dans l'atelier |
| `tools/cosmic_assets/` | (2.150) L'outil en ligne de commande `cosmic-assets` |
| `server/migrations/0326_api_keys.sql` | `api_keys`, `api_key_refusals`, `asset_comments`, `asset_comment_images` |
| `server/migrations/0327_asset_hires.sql` | (2.151) `asset_overrides.scale` : 1, 2 ou 4 |
| `server/migrations/0321_site_assets.sql` | `asset_packs`, `site_login_links`, `site_sessions`, `site_favorites` |
| `server/migrations/0323_asset_overrides.sql` | `asset_overrides`, `asset_override_trials`, `asset_override_state` |
| `server/scripts/site-i18n.mjs` | Écrit l'anglais du site (`site/i18n.en.json`, `site/names.en.json`) depuis `data/i18n/en.json`, et `src/siteFiles.generated.ts` (les fichiers du site portés par le Worker) |
| `server/test/site.test.ts`, `siteI18n.test.ts`, `assetOverrides.test.ts` (+ `png.ts`), `apiKeys.test.ts`, `assetComments.test.ts`, `assetTemplate.test.ts` (+ `siteFixture.ts`), `assetHires.test.ts` (2.151) ; `tests/test_cosmic_assets.cpp` | Tests |

Routes (détail dans [`server/openapi.yaml`](../../server/openapi.yaml), tag « Management site ») :
`POST /api/v1/admin/site/link`, `POST /api/v1/site/session`, `POST /api/v1/site/logout`,
`GET /api/v1/site/me`, `GET /api/v1/site/assets/manifest`, `GET /api/v1/site/assets/file?path=&download=1`,
`GET /api/v1/site/assets/thumb?path=&v=`, `GET /api/v1/site/assets/zip?folder=`,
`GET|PUT|DELETE /api/v1/site/favorites`, `GET /api/v1/site/journal?kind=&limit=&offset=`,
`GET /api/v1/site/status` ; étape 2 : `POST /api/v1/site/assets/upload?path=`,
`GET /api/v1/site/assets/revisions?path=`, `GET /api/v1/site/assets/revision/file?id=&download=1`,
`GET /api/v1/site/assets/changes`, `POST /api/v1/site/assets/revision/try|end-trial|publish|reject`
`{id}`, `POST /api/v1/site/assets/restore-original {path}`, et pour le jeu
`GET /api/v1/assets/overrides`, `GET /api/v1/assets/overrides/file?sha=` ; étape 4 :
`GET|POST /api/v1/site/keys`, `POST /api/v1/site/keys/revoke {id}`, `GET /api/v1/site/keys/me` (clé
seulement), `GET /api/v1/site/assets/changes?since=`, `GET|POST /api/v1/site/assets/comments`,
`POST /api/v1/site/assets/comment-images`, `GET /api/v1/site/assets/comment-images/file?id=`,
`GET /api/v1/site/assets/template?path=`, `GET /api/v1/site/tools`,
`GET /api/v1/site/tools/cosmic-assets.exe` ; étape 6 : `GET /api/v1/site/assets/template?path=&scale=2|4`,
`GET /api/v1/assets/overrides?scales=1,2,4` ; 2.152 : `GET /api/v1/site/ai/status`,
`GET /api/v1/site/ai/plan?path=`, `POST /api/v1/site/ai/turn`, `GET`/`POST /api/v1/site/ai/locks` ; 2.165 :
`GET|POST /api/v1/site/events`, `PUT|DELETE /api/v1/site/events/{id}`, `POST /api/v1/site/events/{id}/stop`.

Service des pages : le Worker porte lui-même les fichiers du site. Avant chaque `wrangler deploy`,
`wrangler dev`, `npm run typecheck` et `vitest` (étape `build` de `wrangler.jsonc`, `vitest.config.ts`,
CI), `scripts/site-i18n.mjs` écrit `src/siteFiles.generated.ts` (ignoré par git) : chaque fichier de
`server/site/`, son type et son ETag. `serveSite` y répond (304 sur `If-None-Match`) et ajoute les
en-têtes. `/site` et `/site/index.html` redirigent vers `/site/`. Pas de Workers Static Assets : son
envoi séparé demande son propre jeton, que le proxy de l'environnement de livraison ne laisse pas passer
(401 au déploiement de la 2.148.0).

## Traductions

Chaque texte français du site (`t("…")`, `N_("…")` dans les scripts, `data-t`, `data-t-aria-label`,
`data-t-title`, `data-t-placeholder` dans le HTML) a son anglais dans `data/i18n/en.json` :
`tools/i18n/extract.py` lit `server/site/` et `test/siteI18n.test.ts` échoue s'il en manque un.
L'étape `build` de `wrangler.jsonc` lance `node scripts/site-i18n.mjs` avant chaque déploiement
et `wrangler dev` : elle écrit `site/i18n.en.json` (les textes du site) et `site/names.en.json`
(les noms courts du jeu, pour les dossiers et usages que le manifeste donne en français), deux
fichiers générés et ignorés par git, et échoue si un texte n'a pas d'anglais.

## Essayer en local

```bash
cd server
npx wrangler d1 migrations apply DB --local --env dev
npm run dev                                   # http://127.0.0.1:8787/site/
# un compte admin local, puis le lien :
curl -s -X POST http://127.0.0.1:8787/api/v1/admin/site/link \
     -H "authorization: Bearer <jeton du compte admin>" -H 'content-type: application/json' -d '{}'
```

Sans paquet publié, la section Assets le dit ; pour essayer avec un paquet, envoyer les deux
fichiers avec `wrangler r2 object put … --local --env dev` et la ligne `asset_packs` avec
`wrangler d1 execute DB --local --env dev`.

[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)
