[← Retour à l'accueil (README)](../README.md)

# L'Outremonde (2.191 : le socle ; 2.192 : son bestiaire)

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
| Gardien | L'Aïeule-Racine, au fond des Racines |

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

### Agrandir le monde

Les sauvegardes désignent les salles et les objets gardés par leur nom : agrandir le monde ne doit en perdre aucun.

1. **Agrandir `GRID`** dans `tools/levelgen/outremonde.py` : ajouter des salles (`R`), au besoin des lignes ou des
   colonnes, de n'importe quel côté. Les salles déjà livrées, le Seuil et l'antre gardent leurs cases ; sinon le
   générateur s'arrête. Le lancer sans option : il n'écrit rien si un nom livré disparaît.
2. **À chaque livraison** : copier la grille à la fin de `DELIVERED` (une grille par livraison, jamais modifiée
   ensuite), puis relancer avec `--freeze` : les nouveaux noms entrent dans `tools/levelgen/outremonde_kept.txt`, à
   valider dans git avec le monde. Un test refuse une liste qui n'est pas exactement celle du monde.
3. **Une perte voulue** (balise déplacée, salle refaite) : `--accept-lost` retire de la liste les noms disparus. Ce
   qui a été pris sous ces noms est à reprendre, et une balise perdue renvoie au Seuil. Les nouveaux noms entrent ensuite avec
   `--freeze`, comme à chaque livraison.

**Les types de salles** sont tirés dans `ARCHETYPES`, une liste par livraison : la liste 0 pour les salles de la première,
la liste 1 pour les suivantes (une copie au départ). Chaque liste livrée reste figée, et les fonctions qu'elle nomme
aussi : changer sa longueur, son ordre ou les tirages d'une de ses salles déplace ses éclats (ils gardent des noms
livrés loin de leur place : le générateur dit combien, salle par salle) et arrête tout si un objet gardé disparaît. Pour un nouveau type de
salle, écrire une nouvelle fonction et la mettre dans la liste de la livraison à venir (numéro : le nombre de grilles
de `DELIVERED`) ; si cette liste n'existe pas encore, copier la dernière sous ce numéro. Une salle très riche
(bien plus que les 12 éclats au plus d'aujourd'hui) peut ne pas avoir assez de sol libre pour les replacer si elle est
redessinée : le générateur s'arrête alors sans rien écrire.

**Six cases sont impossibles seules** autour du monde de la 2.191 : `r-6_3`, `r-3_6`, `r-1_7`, `r1_7`, `r2_7` et `r3_7`.
Elles ne touchent que des salles cachées ou l'antre, qui sont des culs-de-sac : une salle nouvelle ne s'y accroche jamais.
Elles deviennent possibles en ajoutant aussi une voisine reliée au reste (par exemple `r-5_4` et `r-6_4` pour `r-6_3`).

**Les éclats d'une salle redessinée** : une salle livrée qui reçoit une porte ou un trou est redessinée. Elle garde au
moins autant d'éclats, et tous leurs noms, mais certains (6 à 12 dans les essais d'une salle ajoutée) changent de place
dans la salle : leur nom ne dit plus leur position. Le compte du joueur reste juste. Cœurs, tablettes, balises et gardien
ne bougent pas.

### La sauvegarde

Un fichier `outremonde.json` dans le dossier du joueur, écrit à chaque découverte (nouvelle salle, objet pris,
pouvoir, balise) et en quittant :

```json
{"format": "cosmic.outremonde", "version": 1,
 "visited": ["seuil", "r1_0"], "taken": ["fragment_-120_616"], "powers": ["dash"],
 "checkpoint": "balise_1168_616",
 "map": {"columns": 217, "rows": 71, "runs": [54, 109, 108]}}
```

* Les identifiants sont des **noms fixes**, tirés de la position à la première livraison et comptés depuis le Seuil
  (salles : cases ; objets : pixels), jamais de l'ordre de construction : le monde peut grandir sans qu'une sauvegarde
  désigne autre chose (« Agrandir le monde », plus haut : un éclat d'une salle redessinée garde son nom, pas toujours sa place).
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
8. `tools/levelgen/outremonde_kept.txt` liste exactement ce que les sauvegardes peuvent nommer dans ce monde
   (objets gardés et balises) : une livraison sans `--freeze`, ou une liste vidée, est refusée.

## Le bestiaire (2.192 : les Racines suspendues)

Chaque région a ses propres créatures et sa gardienne, jamais celles de la campagne.

| Créature | Rôle dans le monde | Ce qu'elle demande au joueur |
|---|---|---|
| Radicelle | sol, zones faciles | elle trottine et pince : sauter par-dessus |
| Bogue | sol | elle roule droit devant elle, puis reste sonnée contre un mur |
| Souchard | sol, zones profondes | il se protège de son bras d'écorce et lance une onde au sol |
| Marcotte | sol, zones profondes | ses pousses jaillissent sous les pieds : ne pas rester en place |
| Akène | sol, zones profondes | sa graine suit lentement, longtemps : la semer |
| Samarelle | vol | un rideau de graines ailées qui tombe : ne pas rester dessous |
| Phyllie | vol | un piqué en fléchette, puis un instant d'étourdissement |
| Lumignon | plante fixe | des bulles de sève qui montent et traversent les branches |
| **L'Aïeule-Racine** | gardienne, dans l'antre (`aieule_racine`) | trois phases, sept attaques ; jamais un giga-boss |

* Les définitions (`data/enemies/<id>.json`) sortent de `tools/contentgen/outremonde.py` : changer une valeur là, le
  relancer, jamais les fichiers à la main. Chaque créature porte `"outremonde": "racines"` : elle est rangée dans le
  dossier « Outremonde › Racines suspendues » des éditeurs et reste hors de la campagne (bestiaire des planètes,
  succès, arènes, statistiques de boss).
* Les planches (`assets/sprites/enemies/<id>.png`, `assets/animations/<id>.json`) sortent des générateurs
  `tools/assetgen/characters/outremonde_<id>.py` (pièces communes : `outremonde_common.py`) ; les quatre tirs
  (`samare`, `bulle_seve`, `aigrette`, `pousse`) de `tools/assetgen/outremonde_projectiles.py`, sur une seconde
  planche de tirs (`assets/animations/outremonde_projectiles.json`).
* Le même dessin se rend 4 fois plus fin : `python3 tools/assetgen/characters/outremonde_sheets.py --scale 4 --out DOSSIER`.
  Le ×4 n'entre jamais dans le dépôt : il se propose sur le site (Textures), une fois le ×1 livré
  ([ASSET_OVERRIDES.md](ASSET_OVERRIDES.md) § 8).
* Le signal commun à tout ce monde : chaque créature a un cœur de sève et une crête ; pendant l'annonce d'une
  attaque le cœur gonfle et blanchit (la crête se dresse aussi, sauf avant le saut de la gardienne, où elle se
  couche) ; à la mort le cœur s'éteint.
* La gardienne ne s'appelle pas « la Mère-Racine » : c'est le surnom de Mycélia, gardienne d'une planète.
* Une révision d'une de ces créatures ne se publie pas depuis l'administration : l'Outremonde joue toujours la
  définition du jeu (l'éditeur d'entités le dit et refuse). Une copie faite dans un éditeur perd la marque
  `outremonde` : c'est la créature du joueur.
* Le générateur du monde les place par rôle (`GROUND_EASY`, `GROUND_HARD`, `FLYING`, la plante, la gardienne) ; ces
  listes changent librement sans déplacer autre chose.
* Les parties de frappe de la gardienne : `python3 tools/assetgen/hitparts.py --only aieule_racine --rig-labels`, à
  relancer si sa planche change.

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

## Limites connues

* Le monde est un seul niveau, chargé en entier.
* Deux régions seulement.
* Une copie d'une créature faite dans l'éditeur d'entités ne garde ni la vitesse de l'onde d'un « slam » ou d'un
  « leap », ni l'annonce d'une « rain » (`AttackDef::toJson`, comme pour les autres boss) : les créatures du jeu,
  elles, ne sont pas touchées.
* Pas encore de vies, d'inventaire, de boutiques, de formes ni de base.

[← Retour à l'accueil (README)](../README.md)
