[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)

# Événements en direct (2.165)

Des **événements** se programment depuis le [site de gestion](SITE.md) (section « Événements ») et le jeu
les lit au serveur : pas besoin d'une nouvelle version du jeu pour en lancer un, le modifier ou l'arrêter.
Le jeu reste jouable sans compte et sans Internet (sans événement, tout simplement).

| Sorte (`kind`) | Nom | Ce qu'elle fait |
|---|---|---|
| `star_shower` | Pluie d'étoiles | Typiquement 48 h. Ambiance `shooting_stars` (étoiles filantes dans le ciel des niveaux, dessinées par le jeu) ; lumen du compagnon ×2 (`lumen_multiplier`, appliqué par le jeu à son compagnon). |
| `bonus_weekend` | Week-end bonus | Lumen ×2 et/ou défis ×2 pour les récompenses des défis (`reward_multiplier`, appliqué **par le serveur**, voir plus bas). |
| `festival` | Fête saisonnière | Noël cosmique (ambiance `snow`), Nuit des ombres (`shadows`), Nouvel an (`fireworks` : feux d'artifice à la sortie du niveau). Facultatif : `reward_cosmetic`, un cosmétique **existant** du catalogue offert. |

Les champs ne dépendent pas de la sorte : chacun vaut pour tout événement (la sorte choisit surtout les
valeurs proposées par le site et le dessin du jeu). Plusieurs événements peuvent se chevaucher ; pour un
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
                "lumen_multiplier": 2, "reward_multiplier": 1, "ambiance": "shooting_stars", "reward_cosmetic": null } ] }
```

- `events` : les événements **non arrêtés** dont `ends_at` > `now` et `starts_at` < `now` + 7 jours (en
  cours, et ceux qui commencent dans la semaine), triés par `starts_at`. Un événement arrêté disparaît.
- Dates ISO UTC (horloge du serveur ; `now` aide le jeu à corriger une horloge locale fausse).
- `title`/`body` : le français ; `title_en`/`body_en` : l'anglais, **vide** = le jeu montre le français.
- `ambiance` : `""`, `shooting_stars`, `snow`, `shadows` ou `fireworks`. Multiplicateurs entiers de 1 à 3.
- `reward_cosmetic` : `null` ou l'id d'un élément de `server/src/cosmeticCatalog.json`.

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
- Un événement arrêté finit à son `stopped_at` pour ces deux règles.

## Page « Événements » du site de gestion

Section `#/events` (`server/site/events.js`), session du site seulement (cookie + CSRF, rôle admin
revérifié à chaque requête) :

- listes **En cours**, **À venir** et **Passés** (terminés ou arrêtés depuis 30 jours) : sorte, état,
  dates dans l'heure locale du navigateur, multiplicateurs, ambiance, cosmétique offert, auteur ;
- **Programmer un événement** : choisir la sorte pré-remplit textes français et anglais, dates et
  réglages (Pluie d'étoiles : 48 h à partir de l'heure suivante ; Week-end bonus : samedi 00:00 → lundi
  00:00, heure locale ; Fête saisonnière : Noël cosmique 24 déc. → 2 janv., neige ; Nuit des ombres
  31 oct. → 2 nov., ombres ; Nouvel an 31 déc. → 2 janv., feux d'artifice). Tout reste modifiable ;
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
| `kind` | `star_shower`, `bonus_weekend`, `festival` | `VALIDATION_ERROR` |
| `title_fr` / `title_en` | 1 à 60 caractères / 0 à 60, une ligne | `VALIDATION_ERROR` |
| `body_fr` / `body_en` | 0 à 240 caractères, une ligne | `VALIDATION_ERROR` |
| `starts_at`, `ends_at` | ISO UTC (`2026-12-15T12:00:00.000Z`), date réelle ; un début passé devient « maintenant » | `VALIDATION_ERROR` |
| dates | fin après maintenant, après le début, 31 jours au plus | `EVENT_ALREADY_OVER`, `EVENT_ENDS_BEFORE_START`, `EVENT_TOO_LONG` |
| `lumen_multiplier`, `reward_multiplier` | entiers de 1 à 3 | `VALIDATION_ERROR` |
| `ambiance` | `""`, `shooting_stars`, `snow`, `shadows`, `fireworks` | `VALIDATION_ERROR` |
| `reward_cosmetic` | `null` ou un élément du catalogue qui n'est pas l'élément par défaut d'une catégorie | `VALIDATION_ERROR` |
| modifier | pas terminé ni arrêté ; commencé : même `starts_at` | `EVENT_ENDED`, `EVENT_START_LOCKED` |
| arrêter / supprimer | en cours / pas commencé | `EVENT_NOT_ACTIVE` / `EVENT_STARTED` |

## Fichiers

| Fichier | Rôle |
|---|---|
| `server/migrations/0342_live_events.sql` | Table `live_events` (index sur `ends_at`) |
| `server/src/liveEvents.ts` | `GET /events`, routes du site, vérifications, cosmétique des fêtes |
| `server/src/challengeRewards.ts` | Défis ×N (`verifiedChallengesSql`) |
| `server/site/events.js` | Page « Événements » |
| `server/test/liveEvents.test.ts` | Tests |

[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)
