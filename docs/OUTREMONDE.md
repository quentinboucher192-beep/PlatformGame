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
6. les pouvoirs ouvrent le monde dans l'ordre, et rien de ce qui est gardé n'est hors d'atteinte
   (ce que seule une forme atteint est vérifié à part, voir « Les formes de Nova ») ;
7. dans la vraie boucle du jeu, ce qui est trouvé est gardé d'une visite à la suivante ; une chute ramène Nova
   vivante à la dernière balise, et quitter pendant la chute quitte bien.

## Vies et objets (étape 2)

Ce que l'étape ajoute, tel que la maquette le décrit :

* **Cœurs** : 3 au départ, 10 au plus. Un cœur de cristal (réceptacle) en donne un ; quatre **fragments de
  réceptacle** en font un aussi, pour toujours. Les cœurs restent ce qu'ils étaient d'une visite à la suivante
  (quitter ou « Recommencer » ne soigne pas) ; ils sont tous rendus après une vie perdue.
* **Vies** : 5 au départ, 99 au plus (à 99, Nova porte une **couronne d'étoiles**, quelle que soit sa forme ou
  sa combinaison, tant qu'elle les garde). Plus de cœurs = une vie en moins et retour à la dernière balise, avec tout
  ce qui est porté. **+1 vie tous les 100 éclats ramassés** : le compte ne suit que ce qui est ramassé, dépenser
  ne le retarde jamais. À la dernière vie perdue : retour au Seuil avec 5 vies, **la moitié de la bourse** perdue,
  et **le sac reste par terre** là où Nova est tombée — marcher dessus le rend en entier (ce qui ne tient pas
  attend sur place). La carte, les pouvoirs, les coffres ouverts ne se perdent jamais.
* **Bourse** : les éclats sont la monnaie. Une sauvegarde de l'étape 1 retrouve dans sa bourse les éclats déjà
  pris.
* **Sac** : 24 cases (48 prévues avec les poches), chaque objet s'empile jusqu'à sa limite (`pile`). Onglet
  **« Sac »** de la pause : choisir une case puis une autre déplace, empile ou échange ; « Utiliser »,
  « Objet rapide », « Trier ». L'**objet rapide** s'utilise en jeu avec **Haut + Interagir** (quand rien d'autre
  n'est à portée d'interaction) et s'affiche en haut de l'écran avec ce qu'il en reste.
* **Coffres à clés** : bois (clé de bronze), fer (clé d'argent), cristal (clé de cristal) ; le passe-partout ouvre
  n'importe lequel. Un coffre ne s'ouvre que si son contenu tient dans le sac ; ouvert, il le reste. Le monde en
  pose 14, chacun avec sa clé ailleurs (par terre, ou dans un coffre d'une sorte plus simple).
* **L'Épicerie de Lumen**, au Seuil : Interagir devant Lumen ouvre l'écran d'achat (le monde attend dessous).
* **En haut de l'écran** : les vies, la barre vers la prochaine vie (« 37/100 »), la bourse, l'objet rapide.

### Les objets

`data/outremonde/objets.json` porte les **54 objets** de la maquette (nom, catégorie, effet, où le trouver,
prix, pile, revente) et les boutiques. Chaque objet a son icône animée (8 images) sur
`assets/ui/outremonde_objets.png`, écrite par `tools/assetgen/outremonde_objets.py` avec le reste des images
de l'étape (coffres, sac tombé, Lumen, icônes du haut de l'écran) : l'ordre des lignes est celui du catalogue.

Un objet porte `"pret": true` quand **son effet marche** ; seuls ceux-là peuvent être vendus ou trouvés (un
test le vérifie sur les boutiques et sur le monde construit). Une boutique ne montre pas ses articles qui ne
marchent pas encore.

| Marche | Objets | Où |
|---|---|---|
| oui | Fiole de soin, Grande fiole, Étoile de vie, Bombe, Fiole de givre | Épicerie, coffres |
| oui | Pierre de retour | Épicerie, coffres de cristal |
| oui | Plume du phénix, Passe-partout, Orbe d'énergie, Fragment de réceptacle | coffres |
| oui | Clés de bronze, d'argent, de cristal | par terre, coffres |
| oui | Éclat, Réceptacle de cœur | le monde (étape 1), coffres pour les éclats |
| pas encore | Corde, Friandise stellaire (prévues à l'Épicerie) | — corde : à faire ; friandise : étape 5 |
| pas encore | Graine de vie, Lanterne, Balise portable, Boussole des secrets, Carte de région, Clé de région, Charme de garde, Poche de sac, Batterie de forme, Plan de la base, Collier de rôle, Sifflet de rappel | étapes 3 à 6 |
| pas encore | Matériaux (5), meubles et coffres de la base (15), trésors à revendre (5) | étape 4 (établi, Brocante, vitrine) |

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
| la base | 16 à 31 | libres pour l'étape 4 |
| les compagnons | 32 à 47 | libres pour l'étape 5 |

Conteneurs : 0 le sac, 1 le coffre ouvert devant Nova (`Partie::coffreOuvert`, que l'étape 4 renseigne).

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
| `tools/levelgen/outremonde_om_objets.py` | coffres, clés et Épicerie, posés après tout le reste (rien d'autre ne bouge) |

La mort : `Partie` retire la vie dès que Nova tombe (quitter pendant la chute ne l'évite pas) ; la relance
est celle du socle (`GameScene::fixedUpdate`, puis `restart()`), qui repart de la dernière balise — ou du Seuil
quand `Partie::suite()` le dit (dernière vie, pierre de retour). La plume du phénix relève Nova sur place avant
que la relance n'ait lieu.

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
  À la souris : cliquer la pastille « Forme » en bas de l'écran, puis la forme voulue.
* La roue et la pastille n'apparaissent qu'une fois la première forme gagnée.
* La roue est un **papyrus de l'Outremonde** déroulé entre deux rouleaux à cristaux : fibres tissées, bords
  brûlés où luisent des spores, formes peintes en médaillons d'encre, sceau de cire pour celles qui restent à
  gagner, feuille d'or autour de la forme en cours. La pastille est une étiquette du même papyrus. Images
  générées par `tools/assetgen/environment/outremonde_parchemin_art.py` (pièces répétées à un zoom entier).
* Tant que la roue est ouverte, Nova ne fait rien d'autre (le monde, lui, continue).
* Pas la place de changer ici (Mini dans une fissure ne peut pas redevenir Nova) : la roue refuse, un son le dit.
* Après une mort, Nova revient à la balise sous sa propre forme.
* **Le changement se voit** (0,42 s, affichage seul, la simulation change de forme d'un coup) : la forme quittée
  se ramasse en boule de lumière, la nouvelle s'en déplie en dépassant un peu sa taille avant de s'y poser.
* **Une forme garde les pouvoirs et les montures de Nova.** Seule la Géante ne monte aucune créature
  (`FormeInfo::mount`). En selle, la roue reste fermée : on descend pour changer de forme. Mini sur une
  créature ne marche pas sur les fils (trop lourd).

| Forme | Ouvre | Limite | Donnée par | État |
|---|---|---|---|---|
| Mini (haut) | fissures et tuyaux d'une case, fils | saute moitié moins haut, un coup coûte 2 cœurs | la Mère-Racine (salle `antre`) | jouable |
| Foreuse (droite) | terre meuble, creusée dans tous les sens | lente hors de la terre, ni saut ni attaque | le Ver des conduits | prête dans le moteur, **hors de portée** tant que son gardien n'existe pas |
| Boule, Géante, Poisson, Ressort, Ombre, Hélicoptère | — | — | — | à venir : affichées « ? » sur la roue, impossibles à prendre |

### Ce que Mini ouvre dans le monde

`tools/levelgen/outremonde_formes.py`, appelé à la fin de `outremonde.py` (rien de ce qui existait ne bouge,
aucun identifiant ne change) :

* des **cages** de pierre posées dans des salles (la première au Seuil, avec un bout de tuyau) : des fragments
  que Nova voit sans pouvoir les prendre ;
* des **recoins** creusés dans la roche derrière le mur de certaines salles : une fissure ou un tuyau d'une
  case au ras du sol, une petite salle au bout (fragments, un cœur de cristal dans les deux premiers tuyaux),
  parfois un **fil** tendu au-dessus d'une fosse de pics. Chaque recoin est une salle cachée de plus
  (`kind` `cachee`, `acces` `mini`, identifiant `recoin_<x>_<y>` compté depuis le Seuil).

`metadata.outremonde.passages` liste chaque passage (`forme`, `kind`, `mouth` : où Nova se tient devant,
`dir` : le sens d'entrée, `rect` : ce qui est derrière). La forme donnée par une salle est écrite sur la
**salle** (`rooms[].forme`), jamais sur l'identifiant du gardien : remplacer la créature ne change rien.

### Les objets (éditeur compris)

| Objet | Rôle |
|---|---|
| `crevice` « Fissure » / « Tuyau étroit » (`style` `fissure` ou `tuyau`) | passage d'une case : solide pour tout le monde, sauf Mini |
| `wire` « Fil » | plateforme que seule Mini sent sous ses pieds |
| `soft_earth` « Terre meuble » | solide ; la Foreuse y entre et s'y déplace à 150 px/s sans gravité, chaque case touchée reste creusée pour tout le monde |

Dessins : `sprites/objects/outremonde_formes.png` (`tools/assetgen/environment/outremonde_formes_art.py`) ;
planches de Nova : `sprites/player/nova_mini.png`, `nova_foreuse.png` (`tools/assetgen/characters/nova_formes.py`).

### Comment c'est fait

* Tout passe par les **entrées enregistrées** : la commande « Roue des formes » est un bit de plus de
  l'`InputFrame` (`kFormBit`, après les 21 actions), posé seulement pendant une visite de l'Outremonde ; la
  souris ne fait qu'écrire ce bit et une direction dans les images suivantes (`ui/screens/OutremondeFormes.cpp`).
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
passage du monde** : Nova atteint l'entrée, ne prend rien, Mini prend tout et ressort).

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
* Deux régions seulement ; les ennemis sont encore ceux de Sylvanox et le gardien est Mycélia.
* Pas encore de formes ni de base ; une seule boutique (l'Épicerie), qui ne vend pas encore la corde ni la
  friandise. Les objets qui ne marchent pas encore ne se trouvent nulle part (tableau « Les objets »).
* Les coffres de la base, le coffre lié, la revente et « Jeter » sont prévus dans le modèle, pas exposés.
* Les ordres donnés depuis la pause ou une boutique ne sont pas enregistrés dans un replay (l'Outremonde n'en
  enregistre pas).
* Pas encore de vies, d'inventaire, de boutiques ni de base.
* Formes : Mini seulement ; la Foreuse attend son gardien (les Conduits), les six autres sont à venir.

[← Retour à l'accueil (README)](../README.md)
