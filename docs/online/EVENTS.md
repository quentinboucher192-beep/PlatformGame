[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)

# Événements en direct (2.165, 2.166, 2.168)

Des **événements** se programment depuis le [site de gestion](SITE.md) (section « Événements ») et le jeu
les lit au serveur : pas besoin d'une nouvelle version du jeu pour en lancer un, le modifier ou l'arrêter.
Le jeu reste jouable sans compte et sans Internet (sans événement, tout simplement).

| Sorte (`kind`) | Nom | Ce qu'elle fait |
|---|---|---|
| `star_shower` | Pluie d'étoiles | Typiquement 48 h. Ambiance `shooting_stars` (étoiles filantes dans le ciel des niveaux, dessinées par le jeu) ; lumen du compagnon ×2 (`lumen_multiplier`, appliqué par le jeu à son compagnon). |
| `bonus_weekend` | Week-end bonus | Lumen ×2 et/ou défis ×2 pour les récompenses des défis (`reward_multiplier`, appliqué **par le serveur**, voir plus bas). |
| `festival` | Fête saisonnière | Noël cosmique (ambiance `snow`), Nuit des ombres (`shadows`), Nouvel an (`fireworks` : feux d'artifice à la sortie du niveau). Facultatif : `reward_cosmetic`, un cosmétique **existant** du catalogue offert. |
| `eclipse` (2.166) | Éclipse | Une planète de la campagne (`planet`) plongée dans l'ombre, ambiance `eclipse`. Facultatif : `reward_cosmetic`, gagné avec une partie vérifiée **d'un niveau de cette planète**. |
| `comet` (2.166) | Comète rare | Chaque partie de la campagne vérifiée reçue pendant l'événement tire un fragment (tirage du serveur) ; `fragments_needed` fragments gagnent `reward_cosmetic` (**obligatoire**). |
| `wandering_boss` (2.166) | Boss errant | Objectif de la communauté : `goal` victoires sur le niveau `level_id` où se combat `boss` ; atteint, chaque joueur qui a au moins une victoire gagne `reward_cosmetic`. |
| `mystery_egg` (2.168) | Œuf mystère | Typiquement 7 jours. Chaque joueur connecté qui finit pendant l'événement `egg_levels` niveaux **différents** de la campagne (parties vérifiées ; 1 par défaut, 1 à 50 ; 2.169.1) gagne l'œuf d'un **compagnon** qui ne s'obtient nulle part ailleurs, **Mirage** (`mirage`), à la place d'un cosmétique : `reward_cosmetic` toujours `null`. |

Les champs de 2.165 ne dépendent pas de la sorte : chacun vaut pour tout événement (la sorte choisit
surtout les valeurs proposées par le site et le dessin du jeu). Ceux de 2.166 sont propres à leur sorte
(`planet` : éclipse ; `drop_chance`, `daily_cap`, `fragments_needed` : comète ; `boss`, `level_id`,
`goal` : boss errant) et refusés sur une autre ; `mystery_egg` (2.168) refuse `reward_cosmetic` et prend `egg_levels` (2.169.1, migration 0349 : niveaux différents à finir, 1 à 50, 1 si absent). Plusieurs événements peuvent se chevaucher ; pour un
même instant, le multiplicateur des défis retenu est le plus grand.

## Contrat du jeu : `GET /api/v1/events`

Sans compte, mis en cache en bordure comme les autres lectures publiques (`{ cacheable: true }`).
Réponse dans l'enveloppe habituelle (`{ ok, data, request_id }`), `data` :

```json
{ "now": "2026-12-15T12:00:00.000Z",
  "events": [ { "id": "6f1c2a4e-1b7d-4c55-9d1e-2f0a9b3c4d5e", "kind": "star_shower",
                "title": "Pluie d'étoiles", "title_en": "Star shower",
                "body": "Des étoiles filantes traversent le ciel des niveaux…", "body_en": "Shooting stars streak across…",
                "starts_at": "2026-12-15T11:00:00.000Z", "ends_at": "2026-12-17T11:00:00.000Z",
                "lumen_multiplier": 2, "reward_multiplier": 1, "ambiance": "shooting_stars", "reward_cosmetic": null,
                "planet": null, "fragments_needed": null, "boss": null, "level_id": null, "goal": null, "progress": null } ] }
```

- `events` : les événements **non arrêtés** dont `ends_at` > `now` et `starts_at` < `now` + 7 jours (en
  cours, et ceux qui commencent dans la semaine), triés par `starts_at`. Un événement arrêté disparaît.
- Dates ISO UTC (horloge du serveur ; `now` aide le jeu à corriger une horloge locale fausse).
- `title`/`body` : le français ; `title_en`/`body_en` : l'anglais, **vide** = le jeu montre le français.
- `ambiance` : `""`, `shooting_stars`, `snow`, `shadows` ou `fireworks`. Multiplicateurs entiers de 1 à 3.
- `ambiance` vaut aussi `eclipse` (2.166).
- `reward_cosmetic` : `null` ou l'id d'un élément de `server/src/cosmeticCatalog.json`.
- 2.166, présents sur **chaque** événement, `null` quand la sorte n'en a pas :
  `planet` (éclipse : id d'une planète de la campagne, ex. `glacior`), `fragments_needed` (comète),
  `boss` (id d'un ennemi de `server/src/enemyCatalog.json`), `level_id` (niveau de la campagne où il se
  combat), `goal` (victoires à atteindre) et `progress` (boss errant : victoires de la communauté jusqu'ici ;
  peut dépasser `goal`).

## Ma part : `GET /api/v1/events/me` (2.166)

Avec un compte (session du jeu) ; le joueur est **celui de la session**, jamais un id lu dans la requête.
Jamais mis en cache. `data` :

```json
{ "now": "2026-12-15T12:00:00.000Z",
  "events": [ { "id": "0b7e9c1d-2a3f-4e5d-8c6b-7a8f9e0d1c2b", "kind": "wandering_boss", "fragments": 0, "contribution": 2, "rewarded": false } ] }
```

- `events` : les événements commencés et pas terminés (ou arrêtés) depuis plus de 7 jours, triés par
  `starts_at` (toutes sortes).
- `kind` (2.167) : la sorte de l'événement, pour les succès du jeu (« Chasseur de comètes », « Tous ensemble »)
  même quand l'événement terminé n'est plus dans `GET /events` ; un jeu plus ancien l'ignore.
- `fragments` : fragments de comète gagnés (0 pour les autres sortes).
- `contribution` : mes parties de la campagne **vérifiées** que l'événement compte, reçues pendant lui,
  chacune une fois (une partie comptée dans plusieurs catégories, ou reçue deux fois, est une partie) :
  sur sa planète pour une éclipse, mes victoires sur son niveau pour un boss errant ; 2.169.1, pour un œuf mystère : mes
  niveaux **différents** finis pendant lui.
- `rewarded` : son cosmétique est gagné (2.168 : son œuf, pour un `mystery_egg`).
- Avant de répondre, le serveur fait les tirages de comète dus et écrit les cosmétiques gagnés.

## Règles du serveur (rien n'est cru du jeu)

- **Défis ×N** (`reward_multiplier`) : un défi dont une partie **vérifiée** a été **reçue par le serveur**
  pendant l'événement (`challenge_runs.created_at`, ou un essai « Finir le niveau » vérifié qui atteint un
  palier) compte `reward_multiplier` fois dans les conditions « N défis à tel palier »
  ([CHALLENGES_PERIODS.md §6](CHALLENGES_PERIODS.md#6-récompenses-des-défis-2350)), au palier que cette
  partie a atteint (un Bronze pendant l'événement et un Or après : Or ×1, Bronze ×2). Les séries de jours
  ne changent pas. Calcul : `verifiedChallengesSql` dans `server/src/challengeRewards.ts`, le même pour
  `GET /challenges/me` (`verified`), ce qui peut être porté en ligne et les « possède déjà » des Cadeaux.
- **Cosmétique d'une fête** (`reward_cosmetic`) : gagné par un joueur connecté qui a **au moins une partie
  de la campagne vérifiée** (`records`, statut `VERIFIED`) **reçue pendant l'événement** — une partie
  vérifiée plus tard compte si elle a été reçue pendant l'événement. Écrit comme les autres récompenses
  gagnées (`player_won_rewards`, `challenge_id` = `event:<id>`, comme `gift:<id>` pour un cadeau) quand le
  joueur lit `GET /players/me/rewards` ou quand le serveur décide de ce qu'il peut porter ; **gardé** après
  la fin de l'événement, jamais repris.
- **Éclipse** (2.166) : comme une fête, mais seule compte une partie d'un niveau de sa planète
  (`levels.planet_id`).
- **Comète rare** (2.166) : chaque partie de la campagne vérifiée reçue pendant l'événement (une par
  `attempt_id` : jamais deux tirages pour une même partie) tire un fragment sur le serveur (générateur
  aléatoire cryptographique du Worker, jamais le jeu) avec la probabilité `drop_chance` (0,01 à 1 ; 0,2 par
  défaut). Au plus `daily_cap` fragments (1 à 20 ; 3 par défaut) par joueur et par **jour UTC de réception**
  de la partie. À `fragments_needed` fragments (1 à 100 ; 10 par défaut), `reward_cosmetic` est gagné.
  Tirages gardés dans `live_event_runs` (clé `event_id, player_id, attempt_id` : un tirage par partie,
  même lu deux fois en même temps). Une partie vérifiée plus tard est tirée à ce moment-là.
- **Boss errant** (2.166) : une partie vérifiée ne dit pas au serveur les dégâts infligés à un boss (le
  replay est contrôlé pour sa vraisemblance, pas rejoué) : une **contribution est une victoire**, une
  partie terminée et vérifiée de `level_id` reçue pendant l'événement (chaque partie une fois). `goal` est
  donc un nombre de victoires de la communauté ; quand elles l'atteignent, chaque joueur qui en a au moins
  une gagne `reward_cosmetic`, une seule fois (`INSERT OR IGNORE`).
- **Œuf mystère** (2.168) : gagné quand les parties de la campagne vérifiées reçues pendant l'événement couvrent
  `egg_levels` niveaux différents (2.169.1 ; `NULL` : 1 ; un niveau fini avant l'événement compte s'il est refini pendant),
  une fois, gardé. Depuis 2.169.1, le jeu envoie pendant un événement chaque partie terminée de la campagne, même
  sans record battu (avant, seules les améliorations partaient, et refaire un niveau ne comptait pas). Écrit dans `player_won_rewards` avec `reward_kind` =
  `companion`, `reward_ref` = `mirage` (`MYSTERY_EGG` dans `server/src/liveEvents.ts`) et `challenge_id` =
  `event:<id>`. `GET /players/me/rewards` le donne (`"kind": "companion", "ref": "mirage", "companion":
  {"id": "mirage", "name": "Mirage"}`) ; ce n'est jamais un cosmétique (`wonRewards` l'ignore : rien à
  porter). Les jeux 2.166 et plus anciens ignorent une récompense et une sorte d'événement qu'ils ne
  connaissent pas. Le jeu 2.168 ne débloque le compagnon que d'après cette liste (gardée pour le dernier
  compte, hors ligne compris), jamais d'après ses fichiers ni la copie du compte : voir
  [COMPANION.md](../COMPANION.md#œuf-mystère-et-mirage-2167).
- Ces cosmétiques, ces œufs et les tirages se règlent quand le joueur lit `GET /players/me/rewards` ou
  `GET /events/me`, ou quand le serveur décide de ce qu'il peut porter (pas de tâche planifiée).
- Un événement arrêté finit à son `stopped_at` pour toutes ces règles.

## Page « Événements » du site de gestion

Section `#/events` (`server/site/events.js`), session du site seulement (cookie + CSRF, rôle admin
revérifié à chaque requête) :

- listes **En cours**, **À venir** et **Passés** (terminés ou arrêtés depuis 30 jours) : sorte, état,
  dates dans l'heure locale du navigateur, multiplicateurs, ambiance, cosmétique offert, auteur ;
- **Programmer un événement** : choisir la sorte pré-remplit textes français et anglais, dates et
  réglages (Pluie d'étoiles : 48 h à partir de l'heure suivante ; Week-end bonus : samedi 00:00 → lundi
  00:00, heure locale ; Fête saisonnière : Noël cosmique 24 déc. → 2 janv., neige ; Nuit des ombres
  31 oct. → 2 nov., ombres ; Nouvel an 31 déc. → 2 janv., feux d'artifice ; Éclipse : 48 h, ambiance
  éclipse, choix de la planète ; Comète rare et Boss errant : 7 jours, avec leurs réglages — chance en %,
  plafond par jour, fragments ; boss et niveau, objectif ; Œuf mystère : 7 jours, sans cosmétique, le
  compagnon offert nommé). La liste montre aussi la planète, les réglages
  de la comète, les victoires d'un boss errant (`progress` / `goal`) et l'œuf d'un œuf mystère. Tout reste modifiable ;
  **aperçu** de la bannière du jeu en français et en anglais (titre, texte, « jusqu'au <date> ») ;
- **Modifier** un événement qui n'est pas terminé (une fois commencé, son début ne change plus) ;
  **Arrêter maintenant** (en cours, après confirmation : `stopped_at`) ; **Supprimer** (pas encore commencé,
  après confirmation).

Chaque changement va au Journal (type « Événements » : `admin_event_created`, `admin_event_updated`,
`admin_event_stopped`, `admin_event_deleted`, avec `{id, kind, title, starts_at, ends_at, stopped_at}`).

Routes (détail : [`server/openapi.yaml`](../../server/openapi.yaml)) : `GET|POST /api/v1/site/events`,
`PUT|DELETE /api/v1/site/events/{id}`, `POST /api/v1/site/events/{id}/stop`. Écritures limitées comme les
autres écritures du site (`site_write`).

### Vérifications à chaque écriture

| Champ | Règle | Refus |
|---|---|---|
| `kind` | `star_shower`, `bonus_weekend`, `festival`, `eclipse`, `comet`, `wandering_boss`, `mystery_egg` | `VALIDATION_ERROR` |
| `title_fr` / `title_en` | 1 à 60 caractères / 0 à 60, une ligne | `VALIDATION_ERROR` |
| `body_fr` / `body_en` | 0 à 240 caractères, une ligne | `VALIDATION_ERROR` |
| `starts_at`, `ends_at` | ISO UTC (`2026-12-15T12:00:00.000Z`), date réelle ; un début passé devient « maintenant » | `VALIDATION_ERROR` |
| dates | fin après maintenant, après le début, 31 jours au plus | `EVENT_ALREADY_OVER`, `EVENT_ENDS_BEFORE_START`, `EVENT_TOO_LONG` |
| `lumen_multiplier`, `reward_multiplier` | entiers de 1 à 3 | `VALIDATION_ERROR` |
| `ambiance` | `""`, `shooting_stars`, `snow`, `shadows`, `fireworks`, `eclipse` | `VALIDATION_ERROR` |
| `reward_cosmetic` | `null` ou un élément du catalogue qui n'est pas l'élément par défaut d'une catégorie ; obligatoire pour une comète, refusé pour un œuf mystère | `VALIDATION_ERROR`, `EVENT_REWARD_REQUIRED` |
| champs d'une sorte | refusés sur une autre sorte | `VALIDATION_ERROR` |
| `planet` (éclipse) | obligatoire, une planète de la campagne (`server/src/challengeCatalog.json`, `planets`) | `VALIDATION_ERROR`, `EVENT_PLANET_UNKNOWN` |
| `drop_chance`, `daily_cap`, `fragments_needed` (comète) | nombre de 0,01 à 1 ; entiers de 1 à 20 et de 1 à 100 ; absents : 0,2, 3, 10 | `VALIDATION_ERROR` |
| `boss`, `level_id`, `goal` (boss errant) | obligatoires ; un boss combattu dans ce niveau de la campagne (`bosses` du catalogue) ; entier de 1 à 1 000 000 | `VALIDATION_ERROR`, `EVENT_BOSS_NOT_IN_LEVEL` |
| modifier | pas terminé ni arrêté ; commencé : même `starts_at` | `EVENT_ENDED`, `EVENT_START_LOCKED` |
| arrêter / supprimer | en cours / pas commencé | `EVENT_NOT_ACTIVE` / `EVENT_STARTED` |

## Introduction d'un événement (2.170)

Un événement qui vient de commencer est présenté une fois par une animation de son type
(`ui/screens/EventIntroScene.cpp`) : pluie d'étoiles, feux d'artifice (fête, week-end bonus), éclipse,
comète, ondes du boss errant, œuf mystère ; puis « NOUVEL ÉVÉNEMENT », son titre et son texte tels que le
site les a donnés, le temps restant et « Continuer » (fermable après 1,2 s).

- **Quand** : le jeu lit les événements toutes les 2 minutes (et au lancement ; 2.170.3). L'introduction s'ouvre
  dès que l'écran du dessus le permet (`Scene::announcementMoment`) : un menu (accueil, carte, choix du
  niveau, paramètres, collection, succès, notifications, statistiques, compagnon, défis) **sans partie
  dessous**, ou la fin d'une partie (résultats d'un niveau, fin d'un défi, fin de la partie coop pour
  tous, fin du raid). Jamais pendant un niveau (même en pause), une partie coop ou un raid en cours,
  un film, un changement d'écran ou une saisie.
- **Une seule fois** : `Progression::eventIntros` garde les événements présentés (les 32 derniers,
  réunis avec la sauvegarde du compte). Plusieurs nouveaux : le plus anciennement commencé d'abord.
- **Événement raté** : seuls les événements en cours sont présentés ; un événement terminé avant la
  prochaine ouverture du jeu ne montre rien. Aucun compte n'est nécessaire (les événements sont publics).

## Fichiers

| Fichier | Rôle |
|---|---|
| `server/migrations/0342_live_events.sql` | Table `live_events` (index sur `ends_at`) |
| `server/migrations/0344_live_events_2_166.sql` | Nouvelles sortes et colonnes, table `live_event_runs` (tirages des comètes), index `records (level_id, created_at)` |
| `server/migrations/0347_mystery_egg.sql` | Sorte `mystery_egg` (sans `reward_cosmetic`) et `reward_kind` `companion` dans `player_won_rewards` (tables reconstruites, lignes gardées) |
| `server/src/liveEvents.ts` | `GET /events`, `GET /events/me`, routes du site, vérifications, cosmétiques, tirages des comètes |
| `server/src/challengeCatalog.json` | Planètes de la campagne (`planets`) et boss de chaque niveau (`bosses`), écrits par `server/scripts/challenge-catalog.mjs` |
| `server/src/challengeRewards.ts` | Défis ×N (`verifiedChallengesSql`) |
| `server/site/events.js` | Page « Événements » |
| `server/test/liveEvents.test.ts`, `server/test/liveEvents166.test.ts`, `server/test/liveEventsMysteryEgg.test.ts` | Tests |

## Succès des événements (2.167)

Le jeu tient, dans `saves/achievements.json`, les ensembles d'ids d'événements lus dans `GET /events/me`
(jamais retirés, la fenêtre de 7 jours du serveur n'efface rien) : `events_joined` (une partie comptée,
un fragment ou la récompense), `events_rewarded` (la récompense gagnée), `events_comets` (celle d'une
comète) et `events_goals` (un boss errant : sa récompense, ou, sans récompense, l'objectif atteint avec
une victoire à soi). Six succès de la catégorie « Événements » les lisent (`data/achievements/achievements.json`).

[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)
