[← Retour à l'accueil (README)](../README.md)

# L'Outremonde (2.191 : le socle ; 2.192 : son bestiaire, les vies et les objets)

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
* **Tomber à zéro cœur** ou choisir « Recommencer » : retour à la dernière balise, avec tout ce qui a été trouvé.
  Depuis l'étape 2, une vie perdue rend tous les cœurs ; « Recommencer » et quitter puis revenir n'en rendent
  aucun (la balise d'arrivée est déjà allumée ; les autres soignent encore, une fois par visite).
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
   générateur s'arrête. Le lancer sans option : il n'écrit rien si un nom livré disparaît, ni si un coffre, une clé ou
   l'Épicerie livrés n'ont plus leur place (plus de sol dessous, quelque chose dessus). Il affiche les coffres et les
   clés tirés pour les salles nouvelles. Avant et après : `python3 tools/levelgen/outremonde_essai.py` (il ajoute une
   salle dans chaque case voisine, sur des copies, et vérifie que rien de livré ne bouge).
2. **À chaque livraison** : copier la grille à la fin de `DELIVERED` (une grille par livraison, jamais modifiée
   ensuite), relancer sans option et copier l'entrée affichée (« release N, for LIVRES ») dans `LIVRES` de
   `tools/levelgen/outremonde_om_objets.py` (jamais modifiée ensuite non plus), puis relancer avec `--freeze`, refusé
   tant que cette entrée manque : les nouveaux noms entrent dans `tools/levelgen/outremonde_kept.txt`, à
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
dans la salle : leur nom ne dit plus leur position. Le compte du joueur reste juste. Cœurs, tablettes, balises, gardien,
coffres et clés ne bougent pas.

**Les coffres à clés et leurs clés** : ceux qui sont livrés sont écrits dans `LIVRES` (salle, colonne, sorte, butin) et
posés tels quels, pour toujours ; l'Épicerie et son panneau aussi (`ETAL`, `PANNEAU`). Seules les salles d'une
livraison nouvelle en reçoivent d'autres : à peu près une salle sur trois a un coffre (il faut au moins deux salles
nouvelles), et chaque coffre a sa clé dans la même livraison. Aucun nouveau fragment de réceptacle : les quatre du
monde font un cœur. Une salle redessinée garde ces places libres, et un trou ajouté s'ouvre à côté ; si une place
livrée ne peut plus exister, le générateur s'arrête et la nomme.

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
6. les pouvoirs ouvrent le monde dans l'ordre, et rien de ce qui est gardé n'est hors d'atteinte
   (ce que seule une forme atteint est vérifié à part, voir « Les formes de Nova ») ;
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

## Vies et objets (étape 2)

Ce que l'étape ajoute, tel que la maquette le décrit :

* **Cœurs** : 3 au départ, 10 au plus. Un cœur de cristal (réceptacle) en donne un ; quatre **fragments de
  réceptacle** en font un aussi, pour toujours (même s'ils reviennent par le sac repris) ; à 10 cœurs, les quatre
  fragments deviennent une vie (à 99 vies, ils attendent dans le sac). Les cœurs restent ce qu'ils étaient d'une
  visite à la suivante (quitter ou « Recommencer » ne soigne pas) ; ils sont tous rendus après une vie perdue.
* **Vies** : 5 au départ, 99 au plus (à 99, Nova porte une **couronne d'étoiles**, quelle que soit sa forme ou
  sa combinaison, tant qu'elle les garde). Plus de cœurs = une vie en moins et retour à la dernière balise, avec tout
  ce qui est porté. **+1 vie tous les 100 éclats ramassés** : le compte ne suit que ce qui est ramassé, dépenser
  ne le retarde jamais. À la dernière vie perdue : retour au Seuil avec 5 vies, **la moitié de la bourse** perdue,
  et **le sac, s'il n'est pas vide, reste par terre** là où Nova est tombée, marqué sur la carte de la pause
  (triangle corail, « Ton sac ») — marcher dessus le rend en entier (ce qui ne tient pas attend sur place) ; deux
  sacs tombés au même endroit n'en font qu'un. La carte, les pouvoirs, les coffres ouverts ne se perdent jamais.
* **Bourse** : les éclats sont la monnaie. Une sauvegarde de l'étape 1 retrouve dans sa bourse les éclats déjà
  pris.
* **Sac** : 24 cases, +6 par Poche de sac (48 au plus ; clé `cases` de la sauvegarde), chaque objet s'empile jusqu'à sa limite (`pile`). Onglet
  **« Sac »** de la pause : choisir une case puis une autre déplace, empile ou échange (à la souris, survoler
  une case suffit à lire ce que fait son objet) ; « Utiliser », « Objet rapide », « Trier » (← → de l'un à
  l'autre ; au clavier et à la manette, prendre l'objet puis descendre aux boutons : ils agissent sur l'objet
  pris). L'**objet rapide** s'utilise en jeu avec **Haut + Interagir** (quand rien d'autre n'est à portée
  d'interaction) et s'affiche en haut de l'écran avec ce qu'il en reste ; l'onglet montre ses touches ; épuisé,
  le jeu répond « Tu n'en as plus. » et une case vide permet de le retirer.
* **Coffres à clés** : bois (clé de bronze), fer (clé d'argent), cristal (clé de cristal) ; le passe-partout ouvre
  n'importe lequel. Un coffre ne s'ouvre que si son contenu tient dans le sac ; ouvert, il le reste, et ce qu'il
  contenait s'affiche. Le monde en
  pose 14, chacun avec sa clé ailleurs (par terre, ou dans un coffre d'une sorte plus simple).
* **L'Épicerie de Lumen**, au Seuil : Interagir devant Lumen ouvre l'écran d'achat (le monde attend dessous).
* **En haut de l'écran** : les vies, la barre vers la prochaine vie (« 37/100 »), la bourse, l'objet rapide. Le
  bloc reste entier à l'écran, où que le joueur l'ait placé dans l'éditeur de HUD.

### Les objets

`data/outremonde/objets.json` porte les **54 objets** de la maquette (nom, catégorie, effet, où le trouver,
prix, pile, revente) et les boutiques. Chaque objet a son icône animée (8 images) sur
`assets/ui/outremonde_objets.png`, écrite par `tools/assetgen/outremonde_objets.py` avec le reste des images
de l'étape (coffres, sac tombé, Lumen, icônes du haut de l'écran) : l'ordre des lignes est celui du catalogue.
Le même dessin en plus fin : `python3 tools/assetgen/outremonde_objets.py --scale 4 --out DIR` (jamais sous
`assets/`).

Un objet porte `"pret": true` quand **son effet marche** ; seuls ceux-là peuvent être vendus ou trouvés (un
test le vérifie sur les boutiques et sur le monde construit). Une boutique ne montre pas ses articles qui ne
marchent pas encore.

| Marche | Objets | Où |
|---|---|---|
| oui | Fiole de soin, Grande fiole, Étoile de vie, Bombe, Fiole de givre | Épicerie, coffres |
| oui | Pierre de retour | Épicerie, coffres de cristal |
| oui | Plume du phénix, Passe-partout, Orbe d'énergie, Fragment de réceptacle | coffres |
| oui | Clés de bronze, d'argent, de cristal | bronze : par terre ; argent : coffres en bois et quelques salles ; cristal : coffres en fer. Un coffre sans sa clé le dit (`sansCle`) |
| oui | Poche de sac (+6 cases, 48 au plus ; refusée à l'achat quand elle ne servirait plus) | Épicerie (500) |
| oui | Carte de région (les salles de la région où se tient Nova, sauf les cachées, sur la carte de la pause), Balise portable (le prochain retour — chute, « Recommencer », nouvelle visite — se fait là où elle a été posée, une fois ; la dernière vie perdue l'efface) | Épicerie (200, 150), en attendant le Cartographe et la Forge d'Ardoise ; les coffres des salles à venir en tiendront (tables FER et CRISTAL), ceux déjà livrés ne changent pas (`LIVRES`) |
| oui | Éclat, Réceptacle de cœur | le monde (étape 1), coffres pour les éclats |
| pas encore | Corde, Friandise stellaire (prévues à l'Épicerie) | — corde : à faire ; friandise : étape 5 |
| pas encore | Graine de vie, Lanterne, Boussole des secrets, Clé de région, Charme de garde, Batterie de forme, Collier de rôle, Sifflet de rappel | étapes 3 à 6 |
| oui | Coffre en bois, Coffre en fer, Lit, Fontaine, Vitrine, Lampe, Plante en pot | la Brocante (étape 4, « La base ») |
| oui | Statue de gardien, Plan de la base | un gardien vaincu (étape 4) |
| pas encore | Matériaux (5), les 7 autres meubles de la base, trésors à revendre (5) | étape 4 (établi, serre, téléporteur) et les nouvelles salles |

Pour brancher un objet : écrire son effet (`Partie::utiliser` pour un objet qu'on utilise, sinon le code de
l'étape qui s'en sert, par `Partie::etat.sac`), passer `pret` à vrai, puis lui donner une source (un article de
boutique, le butin d'un coffre dans `tools/levelgen/outremonde_om_objets.py`).

### Le canal des commandes

Ce que le joueur décide autrement que par une touche — utiliser un objet, déplacer une pile, acheter — voyage
dans l'entrée de son pas de simulation, comme le choix d'un pouvoir (`InputFrame::choice`) :
`InputFrame::command`, 32 bits, zéro quand il n'y a rien (`game/outremonde/Commande.h`).

| Bits | Rôle |
|---|---|
| 31 | `InputFrame::kCommandStill` : le pas applique l'ordre et ne simule rien d'autre (ordre donné depuis la pause ou une boutique) |
| 24-30 | l'ordre (`Ordre`) |
| 16-23, 8-15, 0-7 | ses trois octets `a`, `b`, `c` |

| Ordre | N° | Octets |
|---|---|---|
| Utiliser | 1 | a : conteneur, b : case |
| Déplacer | 2 | a : case prise, b : case d'arrivée, c : conteneur pris × 16 + conteneur d'arrivée |
| Trier | 3 | a : conteneur |
| Acheter | 4 | a : boutique (rang dans le catalogue), b : article (rang dans la boutique) |
| Objet rapide | 5 | a : case du sac (255 : aucun) |
| Jeter | 6 | réservé (non traité) |
| Poser (base) | 16 | a : case du sac qui porte le meuble, b : colonne, c : rang demandé (0 : le sol) |
| Ranger (base) | 17 | a : colonne, b : rang d'une case du meuble |
| Bouger (base) | 18 | a : une case du meuble (rang × 16 + colonne), b : colonne, c : rang demandé |
| Coffre (base) | 19 | a : une case du coffre à ouvrir (rang × 16 + colonne), 255 : le fermer |
| Vendre (base) | 20 | a : case du sac (255 : tous les trésors du sac), b : combien de la pile (0 : toute la pile) ; devant la Brocante |
| Agrandir (base) | 23 | a : case du sac qui porte un plan de la base : le terrain passe à la taille suivante |
| la base | 21, 22, 24 à 31 | réservés à l'étape 4 (fabriquer, téléporter…) |
| les compagnons | 32 à 47 | libres pour l'étape 5 |

Conteneurs : 0 le sac, 1 le coffre ouvert devant Nova (`Partie::coffreOuvert` : un coffre de la base, ouvert par l'ordre 19).

* `stepWorld` donne l'ordre à `GameWorld::outremonde` (`Partie::ordre`) **avant** le pas, puis lui montre le pas
  (`Partie::apresPas`). Hors de l'Outremonde ce pointeur est nul et `command` vaut zéro : la campagne ne change
  pas (empreintes inchangées).
* Une autre étape prend sa plage d'ordres par `Partie::surOrdre(premier, dernier, fonction)` et reçoit les
  mêmes trois octets ; `Commande{ordre, a, b, c}.pack()` fabrique la valeur.
* L'interface n'applique jamais rien elle-même : elle appelle `GameScene::outremondeOrder(commande)`, qui joue
  un pas immobile portant l'ordre. Le monde revérifie tout (objet présent, bourse suffisante, Nova devant la
  boutique, place dans le sac) : un ordre impossible ne fait rien.
* Si l'ordre renvoie Nova ailleurs (pierre de retour), l'écran qui l'a donné se ferme
  (`GameScene::outremondeLeaving`) et la visite repart de la sauvegarde.

### Dans le code

| Fichier | Rôle |
|---|---|
| `game/outremonde/Objets.h` | le catalogue (`Catalogue`, `Objet`, `Boutique`) et les cases (`Conteneur`, `Pile`) |
| `game/outremonde/Partie.h` | les règles d'une visite (`Partie`) et ce que la sauvegarde en garde (`Etat`) |
| `game/outremonde/Commande.h` | les ordres et leur codage |
| `game/outremonde/ObjetsMonde.h` | les objets du monde : `om_coffre`, `om_objet`, `om_sac`, `om_marchand` |
| `ui/screens/OutremondeHud.h` | le haut de l'écran |
| `ui/screens/OutremondeScreens.h` | l'onglet « Sac » de la pause, l'écran d'une boutique |
| `tools/levelgen/outremonde_om_objets.py` | coffres, clés et Épicerie (ceux qui sont livrés, écrits dans `LIVRES`, et le tirage des livraisons à venir), posés après tout le reste, à l'écart des créatures du sol (rien d'autre ne bouge, sauf le décor derrière l'étal, retiré) |
| `tools/levelgen/outremonde_essai.py` | l'essai « agrandir le monde » : une salle ajoutée dans chaque case voisine, puis plusieurs livraisons de suite, sur des copies ; rien de livré ne doit bouger |

La mort : `Partie` retire la vie dès que Nova tombe (quitter pendant la chute ne l'évite pas : à la dernière vie,
`GameScene::outremondeSave` efface la balise dès la première sauvegarde, et la visite suivante part du Seuil) ; la relance
est celle du socle (`GameScene::fixedUpdate`, puis `restart()`), qui repart de la dernière balise — ou du Seuil
quand `Partie::suite()` le dit (dernière vie, pierre de retour). La plume du phénix relève Nova sur place avant
que la relance n'ait lieu, protégée 2,5 s (apparition de 0,75 s comprise).

### La capacité du sac et les cases prêtées (pour l'étape 5)

`Partie::capaciteSac()` = `Etat::capacite` (24 + 6 par poche) + le bonus prêté, 48 au plus. Un seul point d'entrée
pour prêter des cases : **`Partie::bonusCases(int n)`** (0 pour les reprendre), à appeler depuis la simulation (le pas
d'une entité, un ordre), jamais depuis l'interface ; le bonus n'est pas sauvegardé, qui le prête le redit à chaque
visite. Quand le bonus s'en va, les cases au-delà de la capacité (« en trop », `Conteneur::ouvertes` /
`accueil()`) restent tant qu'elles contiennent quelque chose : on peut les vider ou utiliser leur objet, rien n'y
entre (ni ajout, ni déplacement, ni tri) ; vidées, elles disparaissent (`Conteneur::resserrer`). Rien ne tombe, la
sauvegarde les garde telles quelles (`tenues`).

### La clé `objets` de la sauvegarde

```json
"objets": {"version": 1, "vies": 5, "bourse": 120, "ramasses": 437, "coeurs": 1, "sante": 3,
           "rapide": "fiole", "cases": 24, "sac": [[0, "fiole", 3], [4, "clebronze", 1]],
           "chutes": [{"x": 5120.0, "y": 1904.0, "piles": [["bombe", 2]]}]}
```

* `ramasses` : tous les éclats ramassés depuis le début (une vie tous les 100) ; `bourse` : ce qui reste à
  dépenser ; `coeurs` : cœurs faits de fragments ; `sante` : cœurs pleins à la dernière image (0 : tous).
* `sac` : `[case, objet, nombre]` des cases occupées ; `chutes` : les sacs laissés par terre (8 au plus).
* `annonce` et `au_seuil` n'existent que le temps d'une relance (vie perdue, pierre de retour).
* `cases` : les cases propres au sac (24, +6 par poche, 48 au plus) ; `tenues` : les cases gardées en plus (prêtées, ou
  encore pleines après un bonus repris), absente quand il n'y en a pas ; `cartes` : les régions dont la carte a été lue (32 au plus) ;
  `camp` : `{x, y}`, les pieds de Nova là où une balise portable est posée (absente : aucune).
* Clé absente = état de départ. Chaque valeur est bornée à la lecture ; un objet inconnu est ignoré.
* Les coffres ouverts et les objets ramassés sont dans `taken`, comme le reste (`coffre_x_y`, `objet_x_y`).

`./build/bin/cosmic_tests "outremonde objets"` : le catalogue et ses icônes, les cases, la sauvegarde (relue,
ancienne, hostile), les ordres portés par les entrées, cœurs/vies/bourse (100 éclats, vie perdue, dernière vie,
sac repris, plume du phénix), le monde construit (une clé par coffre, rien qui ne marche pas), coffre et
boutique en jeu, et la vraie boucle du jeu d'une visite à la suivante.
## Les formes de Nova (étape 3)

Dans l'Outremonde, Nova change de forme. Une forme, c'est un passage qu'elle ouvre et une limite qu'elle
accepte. Les formes se gagnent sur les gardiens ; la première, **Mini**, est donnée par la Mère-Racine.

### En jeu

* **La roue des formes** : maintenir « Roue des formes » (clavier **C**, manette **L3**, modifiables dans
  Options → Commandes), pousser une direction, relâcher. Relâcher sans direction : Nova redevient elle-même.
  Une forme pointée le reste 0,2 s après la direction lâchée (on ne lâche jamais les deux touches au même
  instant), puis la roue repointe son centre : « sans direction : Nova » est vrai aussi après une direction.
  Une direction vers une forme pas encore gagnée ne pointe rien : la roue écrit « Forme inconnue ».
  À la souris : cliquer la pastille « Forme » en bas de l'écran, puis la forme voulue (le centre : Nova) ;
  cliquer hors du papyrus, ou recliquer la pastille, referme la roue sans rien changer. Touche tenue, la forme
  sous le pointeur est celle que prend le relâchement. Le pointeur de la souris, caché pendant une visite, se
  montre roue ouverte et 2,5 s après un mouvement de souris dès qu'une forme est possédée.
* La roue et la pastille n'apparaissent qu'une fois la première forme gagnée.
* La roue est un **papyrus de l'Outremonde** déroulé entre deux rouleaux à cristaux : fibres tissées, bords
  brûlés où luisent des spores, formes peintes en médaillons d'encre, sceau de cire pour celles qui restent à
  gagner, feuille d'or autour de la forme en cours. La pastille est une étiquette du même papyrus. Images
  générées par `tools/assetgen/environment/outremonde_parchemin_art.py` (pièces répétées à un zoom entier).
* Tant que la roue est ouverte, Nova ne fait rien d'autre (le monde, lui, continue).
* Pas la place de changer ici (Mini dans une fissure ne peut pas redevenir Nova) : la roue refuse, un son le dit.
  Même refus (pastille secouée, son) quand la roue ne peut pas s'ouvrir : en selle, pendant un coup, un dash.
* Après une vie perdue, Nova revient à la balise (ou au Seuil) sous sa propre forme, et la sauvegarde le dit.
  La Plume du phénix la relève là où **Nova elle-même** tenait debout en dernier — jamais dans un tuyau ni sur
  un fil ; faute d'un tel sol, elle garde la forme dans laquelle elle est tombée.
* Une pause, ou tout écran ouvert par-dessus une roue ouverte, la referme sur la forme en cours.
* En « Mode concentré » et pendant un film, la pastille n'est pas dessinée (la roue s'ouvre toujours à la touche).
  Roue ouverte, ni les flèches (gardien, ennemis hors champ) ni les noms des pouvoirs ne sont dessinés ; ils
  évitent la pastille, comme la bannière d'une invitation.
* L'objet rapide (Haut + Interagir) ne part pas roue ouverte.
* Une forme gagnée s'annonce par un titre, jamais par-dessus un autre (« VAINCU », le nom d'une région) : il
  attend sa fin. Un gardien déjà vaincu avant que sa forme existe : annoncée à l'arrivée, une fois.
* **Le changement se voit** (0,42 s, affichage seul, la simulation change de forme d'un coup) : la forme quittée
  se ramasse en boule de lumière, la nouvelle s'en déplie en dépassant un peu sa taille avant de s'y poser.
* **Une forme garde les pouvoirs et les montures de Nova.** Seule la Géante ne monte aucune créature
  (`FormeInfo::mount`). En selle, la roue reste fermée : on descend pour changer de forme. Mini sur une
  créature ne marche pas sur les fils (trop lourd).

| Forme | Ouvre | Limite | Donnée par | État |
|---|---|---|---|---|
| Mini (haut) | fissures et tuyaux d'une case, fils | saute moitié moins haut, un coup coûte 2 cœurs | la Mère-Racine (salle `antre`) | jouable |
| Foreuse (droite) | terre meuble, creusée dans tous les sens | lente hors de la terre, ni saut ni attaque | le Ver des conduits | prête dans le moteur, **hors de portée** tant que son gardien n'existe pas |
| Boule, Géante, Poisson, Ressort, Ombre, Hélicoptère | — | — | — | à venir : un sceau de cire fermé sur la roue (« Forme inconnue »), impossibles à prendre |

### Ce que Mini ouvre dans le monde

`tools/levelgen/outremonde_formes.py`, appelé à la fin de `outremonde.py` (rien de ce qui existait ne bouge,
aucun identifiant ne change) :

* des **cages** de pierre posées dans des salles (la première au Seuil, avec un bout de tuyau) : des fragments
  que Nova voit sans pouvoir les prendre ;
* des **recoins** creusés dans la roche derrière le mur de certaines salles : une fissure ou un tuyau d'une
  case au ras du sol, une petite salle au bout (fragments, un cœur de cristal dans les deux premiers tuyaux),
  parfois un **fil** tendu au-dessus d'une fosse de pics. Chaque recoin est une salle cachée de plus
  (`kind` `cachee`, `acces` `mini`, identifiant `recoin_<x>_<y>` compté depuis le Seuil).

Les passages livrés sont **figés** dans `tools/levelgen/outremonde_formes_livres.txt` (creusements, objets, salles
cachées) et refaits tels quels à chaque génération : le monde peut grandir sans les déplacer, les sauvegardes
nomment ce qu'il y a derrière. Les **six cases des recoins sont réservées** (`r4_0`, `r-4_1`, `r-5_2`, `r6_2`,
`r6_5`, `r4_6`, comptées depuis le Seuil) : une salle posée dans l'une d'elles avalerait le recoin, le générateur
s'arrête donc (« cell … is kept for the delivered recoin ») et `outremonde_essai.py` compte ce refus comme attendu. Sans ce fichier ils sont tirés ; `outremonde.py --freeze` l'écrit à la sortie qui
les livre et inscrit leurs identifiants dans `outremonde_kept.txt`. Ne jamais le retoucher à la main.

`metadata.outremonde.passages` liste chaque passage (`forme`, `kind`, `mouth` : où Nova se tient devant,
`dir` : le sens d'entrée, `rect` : ce qui est derrière). La forme donnée par une salle est écrite sur la
**salle** (`rooms[].forme`), jamais sur l'identifiant du gardien : remplacer la créature ne change rien.

### Les objets (propres à l'Outremonde, jamais dans l'éditeur)

Déclarés par `outremonde::declarerFormes` à côté de ceux de l'étape 2 (`EntityFactory`), **absents** de la palette,
de `ObjectTypes` et de `server/src/objectTypes.json` : aucun niveau de joueur ne peut en contenir, et un jeu de mêmes
règles qui ne les connaît pas ne rencontre jamais un monde différent. Dans un niveau ordinaire, où Nova n'a aucune
forme, ce seraient un mur, rien du tout et un bloc plein. Le détecteur de chemins (`LevelAnalyzer`) compte la fissure
et la terre meuble comme des murs et ignore le fil : il mesure les chemins de Nova elle-même. Un `crevice` plus haut
que large se dessine debout ; `soft_earth` se découpe en cases de 16 px.

| Objet | Rôle |
|---|---|
| `crevice` « Fissure » / « Tuyau étroit » (`style` `fissure` ou `tuyau`) | passage d'une case : solide pour tout le monde, sauf Mini |
| `wire` « Fil » | plateforme que seule Mini sent sous ses pieds |
| `soft_earth` « Terre meuble » | solide ; la Foreuse y entre et s'y déplace à 150 px/s sans gravité, chaque case touchée reste creusée pour tout le monde |

Dessins : `sprites/objects/outremonde_formes.png` (`tools/assetgen/environment/outremonde_formes_art.py`) ;
planches de Nova : `sprites/player/nova_mini.png`, `nova_foreuse.png` (`tools/assetgen/characters/nova_formes.py`).

**Versions ×2 / ×4** (docs/ASSET_OVERRIDES.md § 8) : les trois scripts acceptent `--scale 2|4 --out DOSSIER` et
écrivent l'image seule sous `DOSSIER/sprites/…` (cadres, pivots et clips restent ceux du ×1 ; rien n'est installé :
elles se proposent par le site). Parchemin et objets : redessinés à cette taille. Mini ×2 : le cadre de Nova
lui-même ; Mini ×4 et Foreuse : les mêmes pixels affinés (escaliers arrondis), jamais floutés.

### Comment c'est fait

* Tout passe par les **entrées enregistrées** : la commande « Roue des formes » est un bit de plus de
  l'`InputFrame` (`kFormBit`, après les 21 actions), posé seulement pendant une visite de l'Outremonde ; la
  souris ne fait qu'écrire ce bit et une direction dans les images suivantes (`ui/screens/OutremondeFormes.cpp`) :
  bit tenu tant que la roue reste ouverte, direction de la forme sous le pointeur ou cliquée (bit **appuyé de
  nouveau** pour le centre), et relâchement seulement quand l'état de la simulation montre cette forme pointée
  (`FormeState::point`) — un pas que le monde ne joue pas (arrêt d'impact) ne perd donc rien. Les pas sans
  direction (`FormeState::idle`, 24 pas) font partie de l'état et de son empreinte.
* Un fichier de replay ne garde que les 21 actions : le bit de la roue n'en ressort jamais. Une visite n'est pas
  enregistrée (pas de classement) ; le jour où elle le serait, le masque de `ReplayData` devra s'élargir.
* Les touches des pouvoirs : dans l'Outremonde, « Roue des formes » compte parmi les commandes réservées
  (`powerKeyScope`) — un pouvoir réglé sur sa touche n'en a pas, et l'écran des touches dit « la commande l'emporte ».
* Un cœur de cristal pris au-delà des dix (les deux derrière les tuyaux, une fois les sept autres pris) donne
  une vie, avec son message (`Partie::regleCoeurs`, comme quatre fragments).
* Une sauvegarde ne possède que les formes qu'une salle du monde donne (`formesOffered`) : « foreuse » écrit à la
  main n'est pas cru tant qu'aucune salle ne la donne.
* `Layout::roomAt` rend la plus petite salle qui contient le point : la fosse d'un recoin est le recoin, pas la
  salle voisine. Un rayon (`PhysicsWorld::raycast`) ne s'arrête pas sur un fil.
* Une forme remplace la configuration de Nova (taille, vitesses, saut : `formeConfig`), filtre ce qu'elle peut
  faire et ce qu'elle traverse (`ColliderTag::MiniPass`, `LightOnly`, `Soft`). Code : `game/outremonde/Formes.*`,
  `FormesEntities.*`, `FormesMonde.*`.
* Un joueur qui ne possède aucune forme — toute la campagne, les raids, la coop — n'exécute rien de tout
  cela : versions de simulation et empreintes inchangées.
* Sauvegarde, clé `formes` (absente tant qu'aucune forme n'est gagnée ; absente, abîmée ou nommant une forme
  inconnue : état de départ) :

```json
"formes": {"owned": ["mini"], "current": "mini"}
```

  Les formes gagnées sont aussi recomptées à chaque arrivée d'après les gardiens vaincus (`taken`) : une
  sauvegarde d'avant l'étape 3 où la Mère-Racine est déjà battue reçoit Mini.

Vérifications : `./build/bin/cosmic_tests "formes"` (sauvegarde, commande et anciens réglages, roue rejouée à
l'identique, saut et dégâts de Mini, fissure / fil / terre meuble, récompense de l'antre, et pour **chaque
passage du monde** : Nova atteint l'entrée, ne prend rien, Mini prend tout et ressort ; la roue recentrée, les
images écrites par la souris rejouées à l'identique, la pause, la selle, la Plume du phénix dans un tuyau et sur
un fil, le cœur de trop, la touche réservée ; et dans le vrai jeu, à la souris seule : pastille, roue, disque).

## La base (étape 4)

Un **terrain** au Seuil, tout à gauche contre le mur, à aménager avec des meubles. La **Brocante**, à droite de la
trappe, les vend.

* **Le terrain** : une grille de cases de 24 pixels, 8 × 4 au départ, 16 × 7 au plus (cinq tailles ; l'agrandissement
  par un plan de la base, donné par chaque gardien vaincu). Ses dalles et sa borne montrent
  jusqu'où il va.
* **Aménager** : Interagir sur le terrain (là où aucun meuble ne s'utilise) ouvre l'écran de pose, le monde attend
  dessous. On choisit un meuble du sac puis une case : il **tombe** jusqu'au sol ou sur un autre meuble (une case
  occupée vise le premier rang libre au-dessus) ; deux meubles ne se chevauchent jamais, aucun ne sort du terrain
  (« Pas la place ici. »). Seul le **décor** (lampe, plante, tapis, statue…) s'empile : ce qui s'utilise (coffre,
  lit, fontaine, vitrine, établi…) se pose **au sol**, où Nova l'atteint (« Ce meuble se pose au sol, pas sur un
  autre. ») ; **un seul lit** par terrain. Un meuble posé se **prend** (une pression), puis se déplace vers une autre
  case ou revient dans le sac par le bouton **« Ranger dans le sac »** ; ce qu'il portait tombe. Les avis de l'écran
  ne laissent pas de bulle dans le monde. Les meubles ne sont pas solides : Nova passe devant.
* **Les coffres de la base** : en bois (12 cases), en fer (24), en cristal (48). Interagir devant un coffre posé ouvre
  son écran : ses cases et celles du sac, un objet puis sa case d'arrivée (déplacer, empiler, échanger), « Trier le
  coffre », « Trier le sac ». Ce sont les conteneurs de l'étape 2 : les mêmes ordres 2 et 3, conteneur 1. Un coffre qui
  contient quelque chose ne se range pas (« Vide d'abord ce coffre. »). Le **coffre lié** partage un seul contenu de
  12 cases entre tous les coffres liés (il marche, mais ne peut pas encore se trouver).
* **La Brocante** : Interagir devant l'étal ouvre l'écran d'achat de l'étape 2 (ordre 4). Elle ne montre que ce qui
  marche : aujourd'hui le coffre en bois, le coffre en fer, le lit, la fontaine, la lampe et la plante en pot.
* **La revente** : quand le sac porte un objet que la Brocante rachète (un trésor à `revente`, dès qu'il est
  `pret`), son écran montre « Vendre » : une pile choisie, puis « Vendre un », « Vendre la pile » ou « Tout
  vendre » (ordre 20). Les éclats d'une vente vont dans la bourse sans compter pour une vie (ils ne sont pas
  « ramassés »). Aujourd'hui aucun trésor ne se trouve encore : le bouton ne paraît donc pas.
* **Les gardiens** : un gardien vaincu donne, une seule fois, une **statue**, un **plan de la base** et son
  **trophée** — aussi à qui l'avait vaincu avant cette version (lecture de `taken` au début de la visite). Sac
  plein : la récompense attend la visite suivante, rien n'est donné à moitié. Le plan, dans l'écran « Ta base » :
  « Agrandir le terrain » (ordre 23), jusqu'à 16 × 7. La **vitrine** (à la Brocante) montre le trophée dès qu'il
  y en a un ; Interagir devant elle (« Regarder ») dit combien elle en expose.
* **La fontaine** : Interagir devant elle (« Boire ») remet tous les cœurs. **Le lit** : Interagir devant lui
  (« Dormir ») en fait l'endroit où Nova revient (une vie perdue, « Recommencer », la visite suivante), à la place
  de la dernière balise, **tant qu'elle ne se lève pas** : Interagir de nouveau devant le lit (« Se lever ») ou le
  ranger rend le retour à la dernière balise. Les balises touchées n'y changent rien. Une balise portable posée
  passe avant le lit, une fois (le lit le dit). L'aide de « Recommencer », dans la pause, dit où l'on revient
  (balise portable, lit ou dernière balise). Une pierre de retour
  et « Plus de vies » mènent toujours au Seuil. Ces deux gestes sont des pressions d'Interagir, donc dans les
  entrées : aucun ordre de plus.
* Tout passe par les entrées : l'écran appelle `GameScene::outremondeOrder`, le monde revérifie tout (Nova sur le
  terrain, meuble dans le sac, place libre, sac non plein) ; un ordre impossible ne fait rien.

| Meuble | Cases | Ce qu'il fait | Aujourd'hui |
|---|---|---|---|
| Coffre en bois, en fer, en cristal | 1 × 1 | 12, 24, 48 cases de stockage | bois et fer : à la Brocante ; cristal : pas encore (établi) |
| Coffre lié | 1 × 1 | un contenu commun à tous les coffres liés | marche, introuvable pour l'instant |
| Lampe (1 × 2), Plante en pot (1 × 1) | | décor (la lampe éclaire) | à la Brocante |
| Tapis | 2 × 1 | décor | pas encore (établi) |
| Lit (2 × 1), Fontaine (2 × 2) | | réapparition à la base, tous les cœurs | à la Brocante |
| Vitrine (2 × 2), Statue (1 × 2) | | trophées des gardiens vaincus, décor | vitrine : à la Brocante ; statue : un gardien vaincu |
| Établi (2 × 1), Serre (3 × 2), Téléporteur (2 × 2), Niche (2 × 1) | | fabrication, graines, balises, compagnons | pas encore |

### Dans le code

| Fichier | Rôle |
|---|---|
| `game/outremonde/Base.h/.cpp` | le modèle : `Meuble` (la table des 15 meubles), `EtatBase` (la sauvegarde), `Base` (cases, gravité, ordres 16 à 31) |
| `game/outremonde/BaseMonde.h/.cpp` | dans le monde : `om_terrain` (dalles, borne, meubles posés) et `om_base_main` (« la main » : la seule chose avec laquelle interagir sur le terrain — le meuble devant Nova, sinon le terrain) |
| `ui/screens/OutremondeBase.h/.cpp` | l'écran de pose et l'écran d'un coffre de la base |
| `tools/levelgen/outremonde_om_base.py` | le terrain (colonnes 2 à 26) et la Brocante (colonnes 33 à 38, entre la trappe et le passage Mini) au Seuil, à des colonnes fixes ; il s'arrête si un objet livré par une autre étape s'y trouve (`places` : le générateur n'y creuse plus rien) |
| `tools/assetgen/outremonde_base.py` | les images : `assets/sprites/objects/outremonde_meubles.png` (une ligne par meuble ou état, 8 images de 72 × 48) et la Brocante ; `--scale 4 --out DIR` pour la version 4 fois plus fine (jamais sous `assets/`) |

`Partie::base` porte la base de la visite (`Base::creer`, qui prend ses ordres par `Partie::surOrdre`).
`GameScene.cpp` ne fait que la créer depuis la sauvegarde, l'écrire, et ouvrir ses écrans sur les événements
`base_amenager` et `base_coffre` de « la main ». Pour brancher un meuble : son usage dans `invite()` et
`MainEntity::interact` (`BaseMonde.cpp`), `pret` à vrai dans `objets.json`, une source (la Brocante, l'établi).

### La clé `base` de la sauvegarde

```json
"base": {"version": 1, "niveau": 0,
         "meubles": [{"id": "lampe", "x": 0, "y": 0}, {"id": "cfer", "x": 3, "y": 0, "cases": [[0, "fiole", 2]]}],
         "lie": [[0, "bombe", 1]]}
```

* `trophees` (absent si vide) : les gardiens dont la récompense a été donnée (leur sorte : `aieule_racine`).
* `lit` (vrai, sinon absent) : Nova a dormi dans son lit, elle revient là ; ignoré si aucun lit n'est posé.
* `niveau` : la taille du terrain (0 à 4) ; `meubles` : la case en bas à gauche de chaque meuble (`x` colonne depuis
  le mur, `y` rang **depuis le sol**) et, pour un coffre, ses `cases` occupées `[case, objet, nombre]` ; `lie` : le
  contenu commun des coffres liés.
* Clé absente (sauvegarde d'avant l'étape 4) = terrain vide. La clé est lue et réécrite par `Save::extra` : les étapes
  qui ne la connaissent pas la gardent telle quelle.
* Chaque valeur est vérifiée à la lecture : un meuble inconnu, hors du terrain ou sur un autre est ignoré, un meuble
  resté en l'air (fichier modifié à la main) retombe.

`./build/bin/cosmic_tests "outremonde base"` : la table des meubles et leurs images, les cases et la gravité, la
sauvegarde (relue, ancienne, hostile), les ordres portés par les entrées (refusés loin du terrain), les coffres et le
coffre lié, le monde construit (terrain sur un sol plein, Brocante), « la main » et la vraie boucle du jeu d'une
visite à la suivante.

## Le plan en six étapes

| Étape | Contenu |
|---|---|
| 1. Le socle | Monde en salles, sauvegarde, carte qui se dévoile, le Seuil et les Racines suspendues |
| 2. Vies et objets | Cœurs, vies, +1 vie tous les 100 éclats, inventaire, coffres, première boutique |
| 3. Formes | La roue des formes, Mini et Foreuse, les Conduits et les Sables creux |
| 4. La base | Terrain au Seuil, meubles, établi, coffres posés, fontaine, téléporteurs (en cours : terrain, pose, coffres, Brocante) |
| 5. Compagnons | Les rôles, les friandises, le second compagnon |
| 6. Le reste du monde | Les neuf autres régions, leurs gardiens, les boss errants et cachés, puis le Cœur |

En parallèle, un **bestiaire inédit** arrive région par région : nouvelles entités, nouvelles attaques, un
gardien par région. Aucun giga-boss dans ce monde (un test le garantit).

La maquette validée est gardée telle quelle dans [media/outremonde_maquette.html](media/outremonde_maquette.html)
(source de la page, sans ses images) : c'est la référence des étapes 2 à 6 — les 54 objets (`IT`), les
régions (`RG`), les formes (`FM`), les pouvoirs (`PW`), les compagnons (`CP`), les boss (`BB`), les boutiques
(`SHP`), les meubles (`FU`) et les règles de vies, de sac et de coffres.

**Les types de salles** (catalogue validé par le joueur le 22 décembre 2026, avec ses choix par défaut) : [OUTREMONDE_SALLES.md](OUTREMONDE_SALLES.md)
décrit 47 types — chacun une chose à faire, pas un décor —, leurs variantes, les 17 règles contre la répétition, le
tableau régions × types et l'ordre de construction. Les mêmes données sont dans
[media/outremonde_salles.json](media/outremonde_salles.json) ; `python3 tools/docs/outremonde_salles_page.py
docs/media/outremonde_salles.json docs/media/outremonde_salles.html` refait la page de présentation. Rien de ce
catalogue n'est encore dans le jeu : le monde livré n'a que cinq modèles de salle ordinaire ; les salles déjà livrées
restent telles quelles, les types arrivent par des salles nouvelles.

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
* La base a ses coffres, son lit, sa fontaine et son décor (pas encore d'établi, de
  serre ni téléporteur) ; l'Épicerie ne vend pas encore la corde ni la friandise. Les objets qui ne marchent pas encore ne se trouvent nulle part (tableau « Les objets »).
* La revente attend les premiers trésors (elle s'allume avec leur `pret`) ; « Jeter » est prévu dans le modèle, pas exposé ; le coffre lié marche mais ne se trouve nulle part.
* Les ordres donnés depuis la pause ou une boutique ne sont pas enregistrés dans un replay (l'Outremonde n'en
  enregistre pas).
* Un trou ajouté à une salle livrée peut s'ouvrir sous sa balise (elle garde son nom, au-dessus de la trappe) : vu
  seulement dans des mondes d'essai déjà agrandis, à vérifier à chaque agrandissement.
* Une entrée de `LIVRES` retouchée à la main (sorte, butin) n'est pas détectée : comme `DELIVERED`, ne jamais la
  modifier.
* Trois rondes de créatures passent encore sur un coffre ou une clé (r1_3, r5_2, r0_1) : aucune n'y naît.
* Formes : Mini seulement ; la Foreuse attend son gardien (les Conduits), les six autres sont à venir.

[← Retour à l'accueil (README)](../README.md)
