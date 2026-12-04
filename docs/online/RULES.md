[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)

# Règles des classements et validation des records

## Identité d'un classement

Un classement est toujours défini par : **niveau** (`level_id`), **révision exacte**
(`level_version` + `level_hash`, SHA-256 du JSON canonique du niveau), **mode** (`STANDARD`),
**catégorie**, et une **version compatible du jeu** (≥ `min_game_version` de la révision et ≥
`MIN_GAME_VERSION` du serveur). Deux révisions d'un niveau ne sont jamais mélangées : quand
une nouvelle révision est publiée, l'ancienne devient *legacy* (consultable, figée).

L'empreinte est calculée par le jeu (`game/online/LevelFingerprint.cpp`) sur le JSON du
fichier relu puis réécrit par nlohmann::json (clés triées, nombres dans leur forme la plus
courte) : elle ne dépend ni des espaces ni des fins de ligne, donc Windows et Linux donnent la
même valeur. Seuls les niveaux livrés avec le jeu, lancés depuis leur début (sans point de
départ forcé, hors test de l'éditeur), produisent des performances classées.

### Générations de classement

L'empreinte d'un niveau inclut aussi la **génération de classement** du jeu
(`kRankingGeneration`) et les définitions qu'il utilise (ennemis, pouvoirs, joueur). Quand une
règle change le déroulement des parties au point que les anciens records ne sont plus
comparables, la génération change : chaque niveau de la campagne reçoit une nouvelle révision
(migration générée par `server/scripts/levels-migration.mjs`) et les classements repartent à
zéro ; les records de l'ancienne révision restent consultables, figés. Une règle qui ne fait
qu'ajouter une possibilité sans rendre invalide une ancienne partie garde la génération (2.17 :
s'accroupir ; 2.71 : l'attaque vers le haut et vers le bas, dont les anciens replays se rejouent
avec les règles de leur époque). La caméra et l'affichage ne font pas partie de la simulation.

- Génération 6 : jusqu'à la 2.16.
- Génération 8 (2.17) : coûts d'énergie des pouvoirs selon leur force, les créatures invoquées
  disparaissent avec leur boss. Révision 8 de chaque niveau de la campagne. Un niveau de la
  communauté publié avant la 2.17 n'est plus classé tant que son auteur n'en publie pas une
  nouvelle version (son empreinte dépend des règles).

## Catégories

| Catégorie | Identifiant | Règle |
|---|---|---|
| ANY% | `ANY_PERCENT` | terminer le niveau, le plus vite possible |
| 100% | `HUNDRED_PERCENT` | terminer avec **tous** les éclats et reliques du niveau (`collectibles == total_collectibles` de la révision) |
| SANS MORT | `NO_DEATH` | terminer sans mourir (`deaths == 0`) |
| SANS DÉGÂT | `NO_DAMAGE` | terminer sans mourir ni subir de dégâts (`deaths == 0`, `damage_taken == 0`) |

La catégorie SPEEDRUN a été retirée en 2.40.1 : elle reprenait les mêmes runs qu'ANY% (et doublait
les notifications). Le serveur la refuse et ses anciens records ont été effacés.

Un même run compte dans toutes les catégories qu'il remplit (une soumission par catégorie,
même `attempt_id`). Le jeu n'envoie une catégorie que si le temps améliore le meilleur temps
local de cette catégorie pour cette révision.

Le temps est celui du chronomètre du niveau (millisecondes) : il démarre quand le joueur prend
le contrôle et s'arrête à la sortie.

## Classements

| Classement | Calcul |
|---|---|
| Niveau (mondial) | meilleur temps **vérifié** de chaque joueur sur la révision courante ; égalité départagée par la date du record |
| Pays | même chose, limité aux joueurs qui affichent ce pays (les joueurs à localisation masquée n'y apparaissent pas) ; le rang mondial reste indiqué |
| Amis | vous et vos amis acceptés |
| Hebdomadaire | meilleur temps vérifié réalisé depuis lundi 00:00 UTC (remise à zéro logique : rien n'est effacé) |
| Historique | meilleur temps vérifié de tous les temps (table `player_bests`) |
| Planète | somme des meilleurs temps sur **tous** les niveaux classés de la planète (seuls les joueurs qui les ont tous terminés) |
| Global (points cosmiques) | somme sur tous les niveaux classés de `1000 × record mondial / votre meilleur temps` |

Les records **PENDING** et **REJECTED** n'apparaissent jamais dans un classement ni sur le
globe. Un joueur voit sa propre performance en attente à part (« EN ATTENTE »).

## Validation d'un record (serveur)

Dans l'ordre :

1. **Authentification** : le joueur est celui de la session. Le champ `player_id` est refusé.
2. **Schéma** : champs connus uniquement, types et bornes (`time_ms` entier de 1 ms à 24 h,
   `attempt_id` UUID v4, `level_hash` 64 hexadécimaux, version `x.y.z`...). Corps limité à 4 Kio.
3. **Niveau** existant et classé (`ranking_enabled`), **révision** exacte (retrouvée par son
   empreinte : le numéro du fichier peut différer de celui du serveur,
   [CAMPAIGN_REVISIONS.md § 6](CAMPAIGN_REVISIONS.md)), révision active (sinon
   `LEVEL_VERSION_MISMATCH` / `LEVEL_VERSION_RETIRED`).
4. **Version du jeu** compatible (sinon 426 `GAME_VERSION_UNSUPPORTED`).
5. **Règles de la catégorie** (sinon 422 `CATEGORY_RULES_NOT_MET`, rien n'est enregistré).
6. **Cohérence de progression** : total d'objets identique à la révision, objets ≤ total
   (sinon 422 `INCONSISTENT_PROGRESS`).
7. **Doublons** : même tentative et même catégorie → réponse idempotente (`duplicate: true`) ;
   même tentative avec d'autres données → 409 `ATTEMPT_CONFLICT`.
8. **Temps impossibles** : sous `min_time_ms` de la révision (35 % du temps de référence du
   concepteur, au moins 10 s) → **REJECTED** `IMPOSSIBLE_TIME` et niveau de confiance remis à 0 ;
   au-delà de la limite de temps → **REJECTED** `TIME_OVER_LIMIT`.
9. **Replay** (envoyé ensuite, voir ci-dessous) et **niveau de confiance** → décision.

## Analyse du replay

Le serveur décompresse (taille plafonnée à 4 Mio, protection contre les bombes de
décompression), lit le format (voir [REPLAY_FORMAT.md](REPLAY_FORMAT.md)) et vérifie :

* même niveau, même révision, même tentative que le record ;
* durée du replay = temps soumis (± 0,5 s) et nombre d'échantillons cohérent ;
* nombre de morts et d'objets du replay = valeurs du record ; pas de dégâts pour SANS DÉGÂT ;
* présence de l'événement de fin ; départ à moins de 96 px du point de départ mesuré du
  niveau ; arrivée dans la sortie (± 160 px) ;
* positions dans les limites du niveau ;
* aucun déplacement impossible entre deux échantillons (vitesse maximale de la révision avec
  25 % de marge ; sauts autorisés uniquement autour des morts, réapparitions et téléportations).

Un replay illisible est refusé (422, rien n'est stocké, le jeu peut réessayer). Un replay
lisible mais incohérent rend le record **REJECTED** (`REPLAY_INVALID`, raisons détaillées).

## Statuts et niveaux de confiance

| Confiance | Obtention |
|---|---|
| 0 | nouveau compte, ou record refusé dans les 30 derniers jours |
| 1 | au moins 3 records vérifiés avec replay |
| 2 | au moins 15 records vérifiés avec replay, aucun refus récent |
| 3 | attribué par un modérateur |

Décision (`decide()` dans `server/src/records.ts`) :

* replay invalide → **REJECTED** ;
* sur un classement **établi** (au moins 5 joueurs classés) :
  * nouveau record mondial battant l'ancien de plus de 20 % (confiance < 3) → **PENDING**
    (revue manuelle) ;
  * nouveau record mondial, confiance < 2 → **PENDING** (revue manuelle) ;
* sur un classement jeune (moins de 5 joueurs), le record mondial n'est pas encore une
  référence fiable (souvent une seule partie tranquille) : ces deux règles ne s'appliquent pas,
  le plancher de temps du niveau (`min_time_ms`, temps impossible → **REJECTED**) et l'analyse
  du replay décident ;
* replay valide → **VERIFIED** ;
* sans replay : confiance ≥ 2 → **VERIFIED**, sinon **PENDING** en attendant le replay.

Les statuts côté joueur : **LOCAL** (pas encore envoyé), **EN ATTENTE** (PENDING),
**VÉRIFIÉ**, **REFUSÉ**. Le jeu interroge régulièrement le serveur pour les records en attente
et notifie le joueur du résultat.

Réévaluation : un record **PENDING** dont le replay a été vérifié est redécidé avec les règles
en vigueur quand son propriétaire consulte son statut (le jeu le fait toutes les 90 s quand il
est connecté) et lors de la maintenance quotidienne (03:17 UTC). Une décision manuelle n'est
jamais annulée : seuls les records encore en attente sont concernés.

## Course à la vérification (niveaux EXTRÊME)

Un niveau EXTRÊME (une seule vie) a, en plus de ses classements de temps, un classement de
**progression** : chaque tentative compte, même sans arriver au bout. Le score (0 à 100) vaut
40 points pour le parcours (la plus lointaine avancée sur le tracé prévu) et 60 points pour les
combats (2 parts par boss selon la vie qui lui a été retirée, 1 part par embuscade selon les
vagues battues). Seule une tentative qui atteint la sortie vaut 100 ; le premier joueur à y
arriver devient le **vérificateur** du niveau. Chaque joueur est classé avec sa meilleure
tentative ; à égalité, la plus ancienne passe devant. Les tentatives sont classées séparément
pour chaque version d'un niveau (jamais mélangées).

Le jeu calcule le même score pour l'afficher (une estimation) ; le score classé est **celui du
serveur**, recalculé à partir du replay. Les limites ci-dessous s'appliquent aussi : la vie des
boss et les vagues viennent des événements du replay, vérifiés pour leur cohérence (avec la
déclaration du joueur, la trajectoire, les morts et le temps), pas re-simulés.

## Limites de l'anti-triche (honnêtement)

Le client est un programme distribué : il peut être modifié. Le serveur ne fait jamais
confiance aux données reçues et l'analyse de replay rend la triche coûteuse (il faut fabriquer
une trajectoire plausible, cohérente avec le niveau, les morts, les objets et le temps), mais
**elle ne la rend pas impossible**. Depuis la version 2.1.2, le moteur est déterministe et
chaque replay contient les entrées de chaque pas avec des empreintes de l'état : n'importe quel
joueur peut rejouer exactement un record dans le jeu (une partie fabriquée se désynchronise),
mais **le serveur ne re-simule pas encore** les replays ; il vérifie leur trajectoire et la
cohérence de leurs entrées. C'est pourquoi les records mondiaux des comptes peu fiables, sur un
classement établi, passent par une revue manuelle (`/api/v1/admin/records`). La re-simulation
côté serveur est prévue plus tard ; les entrées sont déjà conservées pour elle.

---

[← Retour : Cosmic Online](README.md) · [Accueil (README)](../../README.md)
