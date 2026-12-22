[← Retour à l'accueil (README)](../README.md)

# L'Outremonde (2.191 : le socle)

Le monde caché derrière le **portail** de la carte des planètes. Ce n'est pas un niveau à finir : c'est un
grand monde fait de **salles**, à explorer librement. Le but est d'en visiter le plus possible ; tout ce qu'on
y trouve est gardé d'une visite à l'autre.

## Y entrer

Le portail de la carte des planètes s'ouvre avec **30 reliques secrètes** (`Progression::kPortalRelics`).
On y entre à la souris (clic sur le portail) ou avec « onglet suivant » (E au clavier, RB à la manette).
Un administrateur peut l'essayer sans les reliques (« essai administrateur »).

Pour le lancer directement (essais, captures) :

```bash
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy ./build/bin/CosmicPlatformer --headless --user-dir /tmp/essai --outremonde --frames 240 --shot 230:/tmp/essai/salle.png
```

## Ce que contient le socle (étape 1)

| Élément | Aujourd'hui |
|---|---|
| Salles | 59 : le Seuil, 48 salles, 7 salles cachées, 2 sanctuaires, l'antre du gardien |
| Régions | Le Seuil (le point de départ) et Les Racines suspendues |
| Pouvoirs | Aucun au départ ; le **Dash** puis le **Triple saut**, chacun dans un sanctuaire |
| Ce qu'ouvrent les pouvoirs | Le Dash casse les 6 murs de cristal ; le Triple saut atteint les 7 corniches hautes |
| Balises | 12 (une à trois salles au plus de n'importe quelle salle) |
| Cœurs de cristal | 7 (salles cachées, corniches, antre du gardien) |
| Gardien | La Mère-Racine, au fond des Racines |

## Les règles

* **Ce qui est gardé pour toujours** : les salles visitées, la carte vue, les éclats, les cœurs de cristal,
  les tablettes de pouvoir, les reliques, le gardien vaincu, la dernière balise touchée.
* **Ce qui revient à chaque visite** : les ennemis ordinaires et les orbes de soin.
* Le **cœur de cristal de l'antre** n'apparaît qu'une fois la gardienne vaincue (objet `hidden`, montré par son
  événement `bossDefeated`) ; s'il n'a pas été pris, il est encore là à la visite suivante (`apply`, `game/outremonde/Outremonde.cpp`).
* **Tomber à zéro cœur** ou choisir « Recommencer » : retour à la dernière balise, avec tout ce qui a été trouvé
  et tous ses cœurs.
* **Quitter** (« Retour à la carte ») : rien n'est perdu, aucune confirmation n'est demandée.
* Il n'y a ni chronomètre, ni médaille, ni classement : l'écran affiche le nombre de **salles visitées** et le
  nom de la région.
* Rien de ce monde n'est compté ailleurs : ni record, ni succès, ni statistiques (le temps passé ici n'est
  ajouté ni au temps de jeu ni au temps d'entraînement).
* La **carte** de la pause ne montre que ce qui a déjà été vu ; une salle cachée reste invisible tant qu'on n'y
  est pas entré (la caméra reste dans la salle où se trouve Nova).

## Comment c'est fait

| Fichier | Rôle |
|---|---|
| `tools/levelgen/outremonde.py` | Le générateur : la grille de salles, les liens, le contenu de chaque salle |
| `data/outremonde/outremonde.json` | Le monde généré (ne pas l'éditer à la main) ; `metadata.outremonde` liste régions et salles |
| `game/outremonde/Outremonde.h/.cpp` | Les salles (`Layout`), la sauvegarde (`Save`), le monde tel que la sauvegarde le fait (`apply`) |
| `ui/screens/GameScene.cpp` | `outremondePrepare`, `outremondeStart`, `outremondeEvent`, `outremondeUpdate`, `outremondeSave` |
| `tests/test_outremonde.cpp` | Les vérifications (voir plus bas) |

Régénérer le monde, depuis la racine du dépôt :

```bash
python3 tools/levelgen/outremonde.py
```

### Le monde

* Une grille de 12 × 7 cases de 72 × 40 tuiles ; chaque case est une salle (le Seuil et l'antre en prennent deux).
* Les salles sont reliées par un arbre tiré au hasard depuis le Seuil, plus quelques boucles : une porte au sol
  entre deux salles voisines, ou un trou dans le sol fermé par une trappe à sens unique, avec un escalier de
  branches en dessous.
* Le chemin principal ne demande que ce que Nova a au départ. Le Dash ouvre des branches (dont le second
  sanctuaire) ; le Triple saut ouvre les corniches.
* Chaque salle tire son contenu d'un hasard qui ne dépend que de **sa place** : modifier un type de salle ne
  change pas les autres salles.
* Autour d'une balise, aucun ennemi ne peut atteindre Nova (la plus longue attaque porte à 16 tuiles).
* L'Outremonde n'est pas un niveau de la campagne : ni sceau, ni station de pouvoirs, ni note.

### La sauvegarde

Un fichier `outremonde.json` dans le dossier du joueur, écrit à chaque découverte (nouvelle salle, objet pris,
pouvoir, balise) et en quittant :

```json
{"format": "cosmic.outremonde", "version": 1,
 "visited": ["seuil", "r1_0"], "taken": ["fragment_-120_616"], "powers": ["dash"],
 "checkpoint": "balise_1168_616",
 "map": {"columns": 217, "rows": 71, "runs": [54, 109, 108]}}
```

* Les identifiants sont des **positions** comptées depuis le Seuil (salles : cases ; objets : pixels), jamais
  l'ordre de construction : le monde peut grandir sans qu'une sauvegarde désigne autre chose.
* `map` est la carte vue, ligne par ligne, en longueurs de plages (vu / non vu) ; si elle ne correspond plus
  au monde, la carte repart des salles visitées.
* Un fichier abîmé donne ce qui peut en être lu : chaque champ est vérifié, le reste est ignoré.
* Un fichier qui n'est plus une sauvegarde (coupé, vide) est mis de côté sous le nom `outremonde.json.corrupt`,
  jamais écrasé ; Nova repart alors du Seuil.
* Si ce fichier ne peut être ni lu ni mis de côté (un autre programme le tient), rien n'est écrit pendant la
  visite : il n'est jamais remplacé par la sauvegarde d'un nouveau joueur.
* Les clés que cette version ne connaît pas (celles des étapes suivantes : vies, sac, formes, compagnons) sont
  gardées et réécrites telles quelles (`Save::extra`).
* Un fichier dont `version` est plus grande que celle du jeu est lu pour ce qui est compris, mais **jamais
  réécrit** (`Save::newer`, un avertissement au journal) : la visite n'est alors pas enregistrée. Une étape qui
  ajoute des clés n'a donc pas à monter `version` ; changer la forme d'une clé existante, si.
* Une tablette notée prise reste dans le monde tant que son pouvoir n'est pas dans `powers` (Nova la reprend et
  la sauvegarde se répare) ; seuls les pouvoirs que donnent les tablettes du monde sont portés.
* L'écriture passe par le fil d'écriture du jeu (`FileUtil::writeTextAtomicSoon`), jamais dans l'image en cours.
* Les cœurs de cristal déjà pris sont recomptés d'après la liste `taken` (rien d'autre n'est stocké).
* La sauvegarde reste sur l'ordinateur ; elle n'est pas encore liée au compte en ligne.

### La mort

Le monde est joué comme un entraînement (rien n'y compte) : `GameWorld` y laisse Nova cachée après sa chute.
C'est la scène qui la ramène (`GameScene::fixedUpdate` puis `finishRun`) : elle enregistre, puis se refait depuis
la sauvegarde, comme « Recommencer ». Nova cachée par un film n'est pas tombée, et une scène déjà en train de
partir (« Retour à la carte » pendant la chute) part. La simulation n'est pas touchée.

### Les vérifications

`./build/bin/cosmic_tests "outremonde"` :

1. la sauvegarde relue est celle écrite, et un fichier abîmé ou hostile ne casse rien ;
2. un fichier coupé est mis de côté et non écrasé, les clés inconnues survivent à une écriture, le fichier d'une
   version plus récente n'est pas réécrit ;
3. le monde tel qu'il est construit : salles sans chevauchement, objets gardés nommés et dans une salle, ennemis
   connus, **aucun giga-boss** ;
4. une visite repart de ce qui a été trouvé (objets pris absents, pouvoirs portés, dernière balise ; une tablette
   prise sans son pouvoir reste à prendre) ;
5. Nova arrive debout et indemne au Seuil et à chaque balise ;
6. les pouvoirs ouvrent le monde dans l'ordre, et rien de ce qui est gardé n'est hors d'atteinte ;
7. dans la vraie boucle du jeu, ce qui est trouvé est gardé d'une visite à la suivante ; une chute ramène Nova
   vivante à la dernière balise, et quitter pendant la chute quitte bien.

## Le plan en six étapes

| Étape | Contenu |
|---|---|
| 1. Le socle | Monde en salles, sauvegarde, carte qui se dévoile, le Seuil et les Racines suspendues |
| 2. Vies et objets | Cœurs, vies, +1 vie tous les 100 éclats, inventaire, coffres, première boutique |
| 3. Formes | La roue des formes, Mini et Foreuse, les Conduits et les Sables creux |
| 4. La base | Terrain au Seuil, meubles, établi, coffres posés, fontaine, téléporteurs |
| 5. Compagnons | Les rôles, les friandises, le second compagnon |
| 6. Le reste du monde | Les neuf autres régions, leurs gardiens, les boss errants et cachés, puis le Cœur |

En parallèle, un **bestiaire inédit** arrive région par région : nouvelles entités, nouvelles attaques, un
gardien par région. Aucun giga-boss dans ce monde (un test le garantit).

La maquette validée est gardée telle quelle dans [media/outremonde_maquette.html](media/outremonde_maquette.html)
(source de la page, sans ses images) : c'est la référence des étapes 2 à 6 — les 54 objets (`IT`), les
régions (`RG`), les formes (`FM`), les pouvoirs (`PW`), les compagnons (`CP`), les boss (`BB`), les boutiques
(`SHP`), les meubles (`FU`) et les règles de vies, de sac et de coffres.

### Travailler à plusieurs sur les étapes

Les étapes avancent en même temps, chacune dans son coin, sur la même branche :

- chaque étape range son code dans ses propres fichiers de `game/outremonde/` et sa propre clé de la
  sauvegarde ; `ui/screens/GameScene.cpp` ne fait que les appeler ;
- `data/outremonde/outremonde.json` est généré : en cas de conflit de fusion, garder un côté puis relancer
  `python3 tools/levelgen/outremonde.py` (jamais de fusion à la main) ;
- traductions (`tools/i18n/catalog.json`, `data/i18n/en.json`) : en cas de conflit, garder la version de la
  branche, puis relancer `extract.py` et `--merge` avec son fichier de textes ;
- rien de ce monde ne change une partie de la campagne : `kSimulationVersion` et les empreintes de
  `tests/test_determinism.cpp` ne bougent pas ;
- chaque envoi laisse le jeu livrable : une fonction est finie (clavier, manette, souris, traduite,
  testée) ou reste hors de portée du joueur. Les versions ne sont coupées qu'à un seul endroit.

## Étape 5 : les compagnons

Le compagnon qui suit Nova (celui choisi sur l'écran Compagnon, « L'emmener dans les niveaux » coché) prend un
**rôle** dans l'Outremonde. Il agit vraiment dans le monde ; un badge en bas de l'écran dit son nom, son rôle et où
il en est (« Prêt », le temps restant, ce qu'il fait). La pause (onglet « Partie ») rappelle ce rôle et ce qu'il fait
(`OutremondeCompanions::pause`, appelé par `PauseScene::drawRunTab`).

| Compagnon | Rôle | Ce qu'il fait aujourd'hui | Niveau 1 → 10 |
|---|---|---|---|
| Lumi | Éclaireur | signale la salle cachée pas encore visitée ou le mur à briser le plus proche (anneaux sur place, flèche près de lui, un message la première fois) | toutes les 8 s → 4 s, à 700 px → 1 300 px |
| Mousse | Soigneur | rend 1 cœur ; cœurs pleins, il garde son soin pour le prochain coup reçu | toutes les 60 s → 40 s |
| Braise | Attaquant | crache une braise (1 dégât) sur l'ennemi le plus proche qu'aucun mur ne cache | toutes les 2,6 s → 1,4 s, à 260 px → 320 px |
| Frimas | Gardien | pare un coup d'ennemi (corps, attaque, tir), même mortel ; jamais un piège | toutes les 20 s → 12 s |
| Pépite | Chercheuse | attire vers Nova les éclats de la salle qu'elle voit | à 80 px → 170 px |
| Drakko | Attaquant lourd | charge l'ennemi le plus proche ; sans ennemi, la roche ou le sol fissurés à portée, qui cèdent | toutes les 9 s → 5 s, 2 → 4 dégâts |
| Ombre | Leurre | pose un leurre derrière l'ennemi qui approche : les ennemis le visent à la place de Nova | toutes les 24 s → 14 s, pendant 3 s → 5 s |
| Ondine | Porteuse | **en attente** du sac (étape 2) et de l'eau : elle suit Nova sans badge | +6 cases |
| Mirage | Copieur | **en attente** du second compagnon : il suit Nova sans badge | le rôle de l'autre, deux fois moins souvent |

### Règles

* Les rôles font partie du déroulement d'une visite : ils avancent au pas fixe de 120 Hz, juste après le pas du
  monde (`GameScene` : `stepWorld`, puis `OutremondeCompanions::step`), ne lisent que le monde et leur propre état,
  et s'arrêtent quand le monde attend (un pouvoir à choisir). La même visite avec les mêmes entrées se déroule
  pareil (`CompanionRoles::digest`, vérifié par un test).
* Rien n'existe hors de l'Outremonde : la campagne, la coopération, les raids, leurs replays et leurs empreintes ne
  voient jamais un rôle. Le seul point commun est `GameWorld::blowGuard`, demandé par `Player::hurt` pour un coup qui
  allait porter ; il est nul partout ailleurs.
* Le compagnon actif est celui du jeu (`Companion::species`, `shown`) : aucun choix propre à l'Outremonde. Caché
  (« L'emmener dans les niveaux » décoché) ou pas encore éclos, il n'a pas de rôle.
* Les braises sont les tirs du rôle lui-même (pas des projectiles du monde) ; le leurre d'Ombre est le leurre du
  monde (`GameWorld::setDecoy`) ; la charge de Drakko frappe comme une Impulsion et une Frappe sismique
  (`powerHit`), ce qui casse la roche et les sols fissurés (`power_gate` « impulse » et « ground_pound ») — jamais
  les murs de cristal, qui restent au Dash.
* Une visite ne s'ouvre jamais sur un soin : Mousse attend son premier tour. La parade et le leurre sont prêts à
  l'arrivée.

### Niveaux de rôle et friandises

Un rôle a 10 niveaux. Chaque **friandise stellaire** mangée compte pour un ; passer du niveau n au niveau n + 1
en demande 2 n (2, 4, 6… : 90 en tout pour le niveau 10). `CompanionsSave::feed` nourrit un compagnon (jamais plus
que le dernier niveau n'en demande) ; les friandises sont des objets du sac (étape 2) : tant que le sac n'est pas
branché, tous les rôles sont au niveau 1 et rien n'en parle à l'écran.

### Sauvegarde : la clé `companions`

```json
"companions": {"treats": {"sylvanox": 6, "glacior": 2}}
```

Les friandises mangées par chaque compagnon, par identifiant d'espèce (`Companion::allSpecies`). Une clé absente
(sauvegarde plus ancienne) : aucun compagnon nourri. Une espèce inconnue, un nombre négatif ou pas entier sont
ignorés ; un nombre trop grand est ramené à 90.

### Fichiers

| Fichier | Rôle |
|---|---|
| `game/outremonde/Compagnons.h/.cpp` | Les rôles (`roles`), leurs réglages par niveau (`tuningOf`), la clé de sauvegarde, les règles (`CompanionRoles`) |
| `ui/screens/OutremondeCompagnons.h/.cpp` | Le compagnon au travail, ses effets, son badge |
| `tools/assetgen/outremonde_compagnons.py` | La planche des effets et des icônes (`assets/sprites/companions/outremonde_roles.png`) |
| `tests/test_outremonde_compagnons.cpp` | `./build/bin/cosmic_tests "outremonde compagnons"` |

### Ce qui attend d'autres étapes

* **Friandises** : brancher `CompanionsSave::feed` sur l'objet du sac, puis montrer le niveau dans le badge.
* **Ondine** : `CompanionRoles::bagBonus()` donne déjà +6 cases (3 pour sa copie) ; la bulle d'air attend l'eau.
* **Pépite** : le flair des coffres attend les coffres.
* **Mirage et le second compagnon** : `CompanionRoles::start(premier, niveau, second, niveau)` sait déjà mener deux
  compagnons et la copie de Mirage (testé) ; il manque le plan du « Second nid » et le choix du second.
* Il n'y a pas encore de roche ni de sol fissurés dans le monde généré : Drakko n'y trouve que des ennemis.

## Limites connues

* Le monde est un seul niveau, chargé en entier.
* Deux régions seulement ; les ennemis sont encore ceux de Sylvanox et le gardien est Mycélia.
* Pas encore de vies, d'inventaire, de boutiques, de formes ni de base.
* Compagnons : un seul à la fois, tous au niveau 1 ; Ondine et Mirage n'ont pas encore de rôle en service.

[← Retour à l'accueil (README)](../README.md)
