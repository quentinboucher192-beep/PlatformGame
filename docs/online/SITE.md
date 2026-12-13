[← Retour à Cosmic Online](README.md)

# Site de gestion (étape 1 : assets, journal, état du serveur)

Le **site de gestion** est une page web servie par le Worker Cosmic Online sous `/site/`
(`https://<worker>/site/`). Il est réservé aux comptes **administrateurs** et ne s'ouvre que depuis
le jeu : ADMINISTRATION › Assets › « Ouvrir le site de gestion ». Il est en **lecture seule** :
il montre les assets du jeu publiés avec chaque version, le Journal des admins et l'état réel du
serveur ; les décisions restent dans le jeu.

| Section | Contenu |
|---|---|
| **Assets** | Arbre des dossiers (« Favoris » en premier, puis « Tous les assets »), recherche (nom, chemin, dossier, type, « utilisé par »), filtres par type, vignettes chargées à la demande avec une étoile (favori), fiche de l'asset : aperçu sur damier (images en pixels nets, animations jouées clip par clip, lecteur audio, police, texte), faits (type, taille, dimensions, images, durée, dossier, empreinte SHA-256), « Utilisé par », « Télécharger », « Télécharger le dossier (.zip) » |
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
          ◄─────── {url: "<origine>/site/#login=<jeton>", expiresInSec: 300}
le jeu ouvre l'URL ───────────────────────────────────────────────────────────► /site/#login=…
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
* Toute route `/api/v1/site/*` (sauf `session`) exige le cookie **et** revérifie à chaque requête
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

## Fichiers et routes

| Fichier | Rôle |
|---|---|
| `server/site/` | Les pages : `index.html`, `style.css`, `app.js` (connexion, en-tête, sections), `assets.js`, `journal.js`, `status.js`, `api.js`, `i18n.js`, `dom.js` |
| `server/src/site.ts` | Connexion, sessions, CSRF, routes du site |
| `server/src/assetPack.ts` | Lecture et vérification du manifeste, fichiers, vignettes, ZIP |
| `server/src/index.ts` | `serveSite` : `/site/*` depuis `src/siteFiles.generated.ts`, en-têtes de sécurité |
| `server/migrations/0321_site_assets.sql` | `asset_packs`, `site_login_links`, `site_sessions`, `site_favorites` |
| `server/scripts/site-i18n.mjs` | Écrit l'anglais du site (`site/i18n.en.json`, `site/names.en.json`) depuis `data/i18n/en.json` |
| `server/test/site.test.ts`, `siteI18n.test.ts` | Tests |

Routes (détail dans [`server/openapi.yaml`](../../server/openapi.yaml), tag « Management site ») :
`POST /api/v1/admin/site/link`, `POST /api/v1/site/session`, `POST /api/v1/site/logout`,
`GET /api/v1/site/me`, `GET /api/v1/site/assets/manifest`, `GET /api/v1/site/assets/file?path=&download=1`,
`GET /api/v1/site/assets/thumb?path=&v=`, `GET /api/v1/site/assets/zip?folder=`,
`GET|PUT|DELETE /api/v1/site/favorites`, `GET /api/v1/site/journal?kind=&limit=&offset=`,
`GET /api/v1/site/status`.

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
