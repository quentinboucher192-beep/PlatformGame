[← Retour à L'Outremonde](OUTREMONDE.md)

# L'Outremonde : le grand monde (4 200 salles, 13 régions)

Le monde livré (2.191 à 2.194) est **un seul niveau de 65 salles**, lu et simulé en entier à chaque pas.
Le monde voulu en compte environ **4 200**, en 13 régions reliées à pied. Ce document dit jusqu'où le niveau
unique tient (mesures), ce qui casse et pourquoi, les trois façons d'y répondre, celle qui est retenue, et
dans quel ordre la construire. De ce qui est décrit à partir de « La conception retenue », seules les étapes 1 à 3
sont construites (§ 5).

## 1. Les mesures

**Comment.** Des mondes d'essai de 65, 240, 600, 800 et 1 200 salles, fabriqués **hors du dépôt** par
`tools/levelgen/outremonde_banc.py` (il copie le générateur dans un dossier d'essai, agrandit la grille autour
des 65 salles livrées et relance la fabrication ; à 65 salles il redonne le fichier livré **à l'octet**).
Les salles ajoutées sont des salles ordinaires (sans type du catalogue), avec le bestiaire des Racines.
Deux instruments :

* le banc `tests/test_outremonde_charge.cpp` (`COSMIC_OM_BANC=<outremonde.json> COSMIC_OM_BANC_OUT=<json>
  cosmic_tests "outremonde banc"`) : chaque coût mesuré seul, sans affichage ;
* le jeu entier, sans fenêtre : `SDL_VIDEODRIVER=offscreen CosmicPlatformer --headless --outremonde
  --frames 600 --perf-report <fichier>`, carte de la pause fermée puis ouverte (`--pause-after`).

Machine : conteneur Linux, 8 cœurs, GCC, version optimisée, machine au repos. Le rendu y est logiciel :
les temps d'« envoi à la carte graphique » ne valent rien et ne sont pas donnés ; seuls les temps de calcul
le sont. **Avant l'étape 1** (moteur de la 2.194 tel quel) :

| | 65 (livré) | 240 | 600 | 800 | 1 200 |
|---|---|---|---|---|---|
| Fichier | 0,82 Mo | 3,4 Mo | 8,8 Mo | 11,7 Mo | 17,7 Mo |
| Objets du fichier | 3 450 | 14 410 | 36 601 | 48 794 | 73 572 (**refusé**) |
| Entités simulées | 2 413 | 10 093 | 25 545 | 34 156 | 51 503 |
| **Un pas de simulation**, début de visite (moyen / p99 / pire, ms) | 0,11 / 0,22 / 0,38 | 0,81 / 0,96 / 1,0 | **1,8 / 2,9 / 3,4** | 2,3 / 3,6 / 6,2 | 4,5 / 5,6 / 8,7 |
| Un pas, toutes les zones éveillées (ms) | 0,23 / 0,33 / 0,48 | 0,82 / 1,4 / 1,6 | **3,5 / 4,8 / 8,9** | 4,7 / 6,8 / 7,2 | **9,7 / 11,9 / 21,8** |
| Simulation par image, dans le jeu (moyenne / pire, ms) | 0,43 / 1,8 | 1,6 / 5,1 | 5,3 / 16,7 | 7,0 / 23,7 | 11,0 / 35,1 |
| **Chargement du niveau** (bloque l'écran ; refait à chaque chute) | 57 ms | 190 ms | 0,73 s | 1,04 s | 2,43 s |
| dont lecture du JSON / `LevelData` / `GameWorld::load` (ms) | 11 / 4 / 9 | 45 / 14 / 46 | 157 / 57 / 114 | 157 / 48 / 111 | 319 / 99 / 211 |
| Mémoire du jeu (maximum) | 200 Mo | 349 Mo | 602 Mo | 734 Mo | 1 011 Mo |
| dont niveau + JSON / monde simulé | 8 / 7 Mo | 28 / 18 Mo | 72 / 36 Mo | 93 / 48 Mo | 143 / 69 Mo |
| Rendu « objets du niveau » (4 passes par image, ms l'une) | 0,05 | 0,23 | 0,71 | 0,92 | 1,6 |
| Carte de la pause : cases à dessiner (le rendu logiciel ne permet pas d'en mesurer le coût) | 15 407 | 54 365 | 119 595 | 154 077 | 227 891 |
| Sauvegarde, tout ramassé : taille / mise en texte | 22 Ko / 0,4 ms | 91 Ko / 0,7 ms | 232 Ko / 3,4 ms | 309 Ko / 5,9 ms | 469 Ko / 5,6 ms |
| Écriture du fichier (hors fil principal) | 0,14 ms | 0,13 ms | 0,16 ms | 0,20 ms | 0,17 ms |
| Générateur | 0,3 s | 0,8 s | 2,5 s | 2,9 s | 7,5 s |
| Tests du monde (`cosmic_tests "outremonde*"`) | 68 s | 96 s | 226 s | 313 s | non lancés |

### Où ça casse, et pourquoi

Le budget : un pas doit tenir dans 8,33 ms (120 Hz) avec une marge de 4, soit **2,08 ms**.

| Ce qui casse | À combien de salles | Pourquoi |
|---|---|---|
| Le pas dépasse 2,08 ms en moyenne | **≈ 450 à 500** au début d'une visite, **≈ 400** tout éveillé | voir le profil |
| Le pas dépasse 2,08 ms au p99 | **≈ 350** | idem |
| Le pas dépasse le temps réel (8,33 ms) | **≈ 1 100**, tout éveillé | idem |
| Le jeu refuse le fichier (« trop d'objets ») | **≈ 815** | `LevelData.cpp` : plus de 100 000 objets depuis la 2.209 (50 000 avant), garde contre les fichiers malveillants |
| Le chargement se voit (plus de 100 ms d'écran figé) | **≈ 120** ; 1 s à 800 | ≈ 1 ms par salle, sur le fil principal, **refait à chaque chute** (`GameScene::restart`) |
| La mémoire dépasse 500 Mo | **≈ 450** | ≈ 0,68 Mo par salle. Profil du tas à 240 salles (massif, pic 192 Mo) : ≈ 52 Mo pour le **tracé du parcours** (`buildProgressTrack`, une grille de tout le niveau, calculée en tâche de fond pour la barre de progression et le « Parcours » de la pause), ≈ 25 Mo de JSON, le reste réparti (niveau, monde, rendu) |
| La carte de la pause | ne casse pas le calcul ; elle ne **se lit** plus au-delà d'une région | elle ne défile qu'horizontalement (`PauseScene.cpp`) et tient tout le monde dans un écran |
| La sauvegarde | ne casse pas avant 1 200 (0,47 Mo, 6 ms) ; à 4 200 : ≈ 1,6 Mo et ≈ 20 ms de mise en texte **sur le fil principal** à chaque ramassage | une ligne par objet pris, un seul fichier |
| Les tests du monde | ≈ 5 min à 800 (et deux vérifications s'arrêtent tôt : sous-estimé) | plusieurs boucles « chaque salle × chaque salle » (`Layout::roomAt` linéaire, `Layout::around`) |

**Le profil du pas** (callgrind, 600 salles) : `GameWorld::carryBodies` **45 %** et
`GameWorld::followCamera` **27 %**. Les deux font un `dynamic_cast` sur **toutes** les entités du monde à
chaque pas (pour trouver les plateformes mobiles ; pour trouver la zone de caméra où est Nova) : 65 % du pas
est du `dynamic_cast`. Viennent ensuite `updateEnemies` 10 %, `updatePlayerOverlaps` 5 %,
`CollectibleEntity::fixedUpdate` 5 %. **Le profil du chargement** (800 salles) : ≈ 70 % dans
`outremonde::formeOfRoom`, qui recopie tout le tableau des salles du fichier à chaque appel, une fois par
salle.

**Ce que ça dit.** Le monde entier dans un seul niveau est exclu (refus à 815 salles, 2,4 s d'écran figé à
1 200, 1 Go). Mais les deux gros postes du pas sont des balayages inutiles, pas de la simulation : une
région de 300 à 430 salles tient dans un seul niveau une fois ces balayages retirés (étape 1, mesures
à la fin de ce document).

## 2. Trois approches

**A. Une région = un niveau, un fondu aux coutures.** Treize fichiers ; à la couture, on change de niveau par
le chemin qui sert déjà aux chutes (la scène est reconstruite), sous un fondu.
**B. Un seul monde continu, par morceaux.** Un fichier par bloc de salles ; le moteur charge et décharge
les blocs autour de Nova pendant la partie, sans jamais d'écran noir.
**C. Le mélange.** Un fichier par région, chacun dans son repère, avec sa place dans le monde (`origine`) et
un index du monde ; le passage est préparé à l'avance pour ne pas se voir ; à l'intérieur d'une région,
les salles lointaines dorment.

Trois contradicteurs les ont jugées, chacun sous un angle :

| Angle | Classement | Ce qu'il a exigé ou retiré |
|---|---|---|
| Le joueur | B > C > A | C n'est acceptable que si la couture est une salle de halte (ni créature ni chrono, une balise de chaque côté), que rien ne se perd au passage, que le fondu dure moins de 0,3 s, qu'on **voit** l'autre région avant d'y passer, et que la carte montre le monde |
| La simplicité | A renforcée > C > B | retirer le sommeil des salles (inutile après l'étape 1, et il change le jeu des salles livrées), remettre à plus tard le préchargement découpé et l'onglet « Monde » ; faire d'abord les listes, `origine`, le niveau partagé |
| Sauvegardes et déterminisme | C, sous conditions écrites | les formes, les cœurs et les éclats se **recomptent sur le fichier chargé** : avec deux fichiers, on les perdrait hors de leur région ; la carte d'une région écraserait l'autre ; les sacs tombés et le camp sont en pixels du fichier |

B est ce que le joueur préfère, mais c'est l'approche qui touche le plus le cœur déterministe (la liste des
entités change en cours de partie, les flux aléatoires des créatures naissent au chargement, l'état d'un
bloc déchargé doit être rendu à l'identique) : elle n'est pas retenue comme première construction. Elle
reste la cible de l'étape 8, **sur mesure**, quand les coutures existeront et qu'on saura ce qu'elles coûtent.

## 3. La conception retenue : C, amendée

1. **Un fichier par région**, de 430 salles au plus (4 200 / 13 ≈ 320 en moyenne). Le générateur refuse
   un fichier de plus de **90 000 objets** depuis la 2.209, qui garnit les salles (45 000 avant ; le jeu en refuse 100 000).
2. **Le fichier livré reste celui des Racines** : `data/outremonde/outremonde.json`, mêmes salles, mêmes
   identifiants, même graine (2191). Il **grandit sur place**. Les identifiants sont des lieux comptés
   depuis le Seuil : ils ne bougent pas quand la grille grandit.
3. **Le repère du Seuil est gelé.** Les sacs tombés (`objets.chutes`) et le camp (`objets.camp`) sont
   enregistrés en pixels du fichier livré. Chaque fichier porte donc `origine` : la place de son coin
   dans **le repère du monde, celui du fichier livré de la 2.191** (0, 0 pour lui aujourd'hui). Quand
   la grille des Racines grandit vers la gauche ou le haut, son `origine` devient négative et **seule la
   scène** convertit (monde ↔ fichier) en lisant et en écrivant la sauvegarde ; la simulation ne connaît
   que les pixels du fichier. Une sauvegarde 2.191–2.194 veut donc dire la même chose, sans conversion
   d'elle-même.
4. **Un index du monde**, `data/outremonde/monde.json`, écrit par le générateur : pour chaque région son
   fichier, son `origine`, son contour, et pour chaque salle son identifiant, sa case, ce qu'elle offre
   qui se compte (forme, cœurs, éclats, balise) ; puis la liste des coutures. **Tout ce qui se compte sur
   le monde se compte sur l'index et la sauvegarde, jamais sur le fichier chargé** : formes offertes et
   gagnées (`GameScene.cpp`, `owned &= formesOffered(...)`), cœurs (`Outremonde.cpp`, `Partie.cpp`),
   éclats, « salles visitées N / total ». C'est une condition : **avant** tout second fichier.
5. **Les identifiants restent uniques dans le monde.** Les objets non gardés `o<N>` et les événements
   d'une nouvelle région portent le préfixe de leur région ; le fichier livré garde les siens. Le niveau
   garde un seul identifiant (`outremonde`) : les flux aléatoires d'une créature viennent de son
   identifiant d'objet, déjà unique.
6. **La couture** est une paire de salles de passage (une par région), sans créature ni chrono, une
   balise de chaque côté, la porte de l'une donnant sur la porte de l'autre ; depuis la salle on voit le
   décor de l'autre région. Dès que Nova **entre** dans la salle de passage, l'autre région est préparée
   **hors du fil principal** (lecture du JSON, `LevelData`) ; au seuil de la porte, un fondu de 0,3 s
   (plafond écrit : 0,6 s) pendant lequel le monde est bâti « au noir », jamais sur une image visible
   (aujourd'hui la scène d'une chute est bâtie avant le fondu : c'est le gel de 57 ms qu'on voit déjà).
   L'arrivée par couture est une arrivée à part : elle ne touche ni au camp, ni à la balise portative,
   ni à l'annonce du Seuil. La couture est refusée tant qu'une suite est en cours (`suite() != Aucune`)
   ou que Nova est morte. Rien ne se perd : vies, sac, forme, compagnon, vif passent par la sauvegarde
   comme lors d'une chute.
   **Ce que le joueur verra à une couture** : aucun écran de chargement, aucun texte, aucune barre ; en
   franchissant la porte d'une salle de passage, l'image passe au noir environ un tiers de seconde (jamais
   plus de 0,6 s) et Nova ressort par la porte d'en face, dans l'autre région, avec tout ce qu'elle portait.
   Elle peut revenir sur ses pas tout de suite, par la même porte et au même prix. C'est une étape
   provisoire : le but reste le monde continu, sans noir du tout (étape 8).
7. **Tout ce qui change de fichier passe par l'index** : chute, « Recommencer », pierre de retour,
   dernière vie. Le fichier d'arrivée est choisi par la balise, chargé de la même façon, le fondu attend.
8. **Pas de sommeil des salles** dans cette construction. Il changerait le jeu des salles livrées
   (donc `kSimulationVersion`), et l'étape 1 le rend inutile jusqu'à 430 salles. Les zones entre balises
   (simulation 22) restent telles quelles.
9. **La carte.** La carte de la pause reste celle de la région chargée ; elle gagne le défilement
   vertical et un zoom (clavier, manette, souris). `map` dans la sauvegarde reste **la carte du fichier
   livré** ; chaque autre région écrit la sienne sous une clé nouvelle (`cartes.<région>`), que les
   versions d'avant gardent sans la lire (`Save::extra`). Un onglet « Monde » (étape 7) dessine les
   régions **déjà vues** depuis l'index et la sauvegarde (jamais depuis les entités), avec le compte de
   chaque région ; les régions jamais vues et les salles cachées n'y figurent pas.
10. **La sauvegarde** garde `version` 1 et aucune clé ne change de forme. Sa mise en texte quitte le fil
    principal (l'écriture l'a déjà quitté) : à 4 200 salles elle coûterait ≈ 20 ms.
11. **Le générateur.** `outremonde.py --region <nom>` : une grille, une graine et une liste de livraisons
    par région (les Racines gardent `random.seed(2191)` et la formule de graine par salle, donc leurs
    65 salles ne bougent pas) ; `outremonde_kept.txt` devient une liste par région, celle des Racines
    restant le fichier actuel. Les preuves de salle (`outremonde_preuve.py`) restent par salle. Les tests
    du monde tournent par fichier de région, plus des tests de l'index (chaque couture existe des deux
    côtés, identifiants uniques, comptes de l'index = comptes des fichiers).

### Ce que les conditions des contradicteurs deviennent

| Condition | Où elle est tenue |
|---|---|
| Les formes, cœurs, éclats ne se perdent pas hors de leur région | étape 4 (index), **avant** le second fichier |
| Une carte n'en écrase pas une autre | étape 4 (`cartes.<région>`) |
| Sacs tombés, camp et carte vue au bon endroit quand la grille grandit | étape 2 (`origine`), construite |
| La balise portative n'est pas consommée à une couture | étape 5 |
| Rien ne charge sur une image visible | étape 5 (bâti au noir, lecture hors du fil principal) |
| La liste des plateformes et des zones de caméra donne le même jeu que le balayage | étape 1, prouvé à chaque pas par un test |

## 4. Les étapes, dans l'ordre

Chaque étape se livre seule et ne change rien pour le joueur tant qu'elle n'est pas finie.

1. **Retirer ce qui est balayé à chaque pas** (fait, voir § 5) : listes des plateformes mobiles et des
   zones de caméra tenues par `GameWorld` ; `formeOfRoom` sans copie ; le banc ; les **empreintes de
   référence du monde livré** (`cosmic_tests "outremonde grand monde"`) : le monde livré se joue à
   l'identique, au bit près, depuis le Seuil et depuis une balise (un départ par région livrée).
2. **Geler le repère** : `origine` dans le fichier, conversion des sacs et du camp par la scène, le
   générateur calcule `origine` d'après la case du Seuil (le Seuil reste donc au même point du monde, par
   construction) ; test avec une sauvegarde
   2.191–2.194 relue dans un monde agrandi à gauche et en haut.
3. **Alléger le niveau unique**, sur mesure (fait pour ce qui était utile, voir § 5) : refus du générateur à
   45 000 objets. **Les Racines peuvent passer à 240 salles dans leur fichier**, sans aucun mécanisme
   nouveau : c'est le chemin le plus court vers plus de 200 salles (à 240, après l'étape 1 : pas de
   0,16 ms, chargement ≈ 0,1 s, 350 Mo). Mesuré et **laissé** : l'index de `Layout::roomAt` (1 µs l'appel
   à 800 salles), le compteur des salles visitées (0,06 ms à 800 salles), la copie du niveau à chaque chute
   (3 ms à 240 salles). Le tracé du parcours n'est plus calculé dans l'Outremonde
   (décidé : la 2.195 y retire déjà la barre de progression ; voir § 5). La mise en texte de la sauvegarde hors du fil principal
   attend l'étape 6 (0,7 ms à 240 salles ; elle ne pèse qu'avec plusieurs régions).
4. **L'index du monde** : `monde.json`, `--region`, comptes sur l'index, `cartes.<région>`, préfixes.
5. **La couture** : salles de passage, lecture hors du fil principal, monde bâti au noir, arrivée par
   couture ; tests : aller-retour sans rien perdre, refus pendant une suite, replay exact à travers une
   couture (les entrées d'une partie restent par fichier).
6. **Les Conduits dans leur fichier** : la première seconde région, avec ce que l'étape 5 a mesuré.
7. **La carte** : défilement vertical, zoom, onglet « Monde ».
8. **Sur mesure seulement** : garder en mémoire la région quittée (retour immédiat), supprimer le fondu
   (deux régions vivantes à la couture), sommeil des salles si une région dépasse le budget.

## 5. Après l'étape 1

Mêmes mondes d'essai, même machine. Le monde livré se joue à l'identique : les empreintes de référence (une par région livrée)
(relevées avant l'étape, moteur intact) n'ont pas bougé, et un test compare à chaque pas les deux listes au
balayage de toutes les entités (Outremonde et un niveau de la campagne, avec un butin qui naît, une
plateforme et une zone qui partent, un autre monde chargé).

| | 65 (livré) | 240 | 600 | 800 |
|---|---|---|---|---|
| Un pas, début de visite, avant (moyen / p99, ms) | 0,11 / 0,22 | 0,81 / 0,96 | 1,8 / 2,9 | 2,3 / 3,6 |
| **après** | **0,04 / 0,12** | **0,16 / 0,28** | **0,61 / 0,93** | **0,84 / 1,2** |
| Un pas, tout éveillé, avant (ms) | 0,23 / 0,33 | 0,82 / 1,4 | 3,5 / 4,8 | 4,7 / 6,8 |
| **après** | **0,07 / 0,17** | **0,54 / 0,79** | **1,5 / 2,3** | **2,3 / 3,3** |
| Simulation par image dans le jeu, avant → après (ms) | 0,43 → 0,27 | 1,6 → 0,85 | 5,3 → 2,5 | 7,0 → 3,5 |
| Chargement du niveau, avant → après | 57 → ≈ 60 ms | 190 → ≈ 100 ms | 0,73 → ≈ 0,21 s | 1,04 → ≈ 0,3 s |
| Mémoire du jeu | inchangée | inchangée | inchangée | inchangée |

Lecture : au début d'une visite, une région de 800 salles tient maintenant le budget de 2,08 ms au p99 ;
toutes zones éveillées (le pire cas, après des heures dans la même région sans la quitter), le budget tient
en moyenne jusqu'à ≈ 700 salles et au p99 jusqu'à ≈ 500. **La limite de 430 salles par région tient donc
sans sommeil des salles**, avec de la marge. Le chargement reste trop long pour une image (0,1 s à 240
salles) : c'est l'objet des étapes 3 et 5. La mémoire n'a pas bougé : étape 3.

### Étape 2, construite : le repère du Seuil est gelé

* **`metadata.outremonde.origine`** (écrite par le générateur, lue par `outremonde::origineOf`) : la place du
  coin du fichier dans le repère du monde, `monde = fichier + origine`. Le repère du monde est celui du fichier
  livré en 2.191 (la première case du Seuil est la sixième de la première ligne) : le fichier livré porte
  donc `[0, 0]`, et c'est la seule chose qui change en lui. Une valeur qui n'est pas un lieu (pas deux
  entiers finis) se lit `[0, 0]`.
* **La sauvegarde reste dans le repère du monde.** `Save::poser(origine)` amène dans le repère du fichier
  les lieux gardés en pixels (`objets.chutes`, `objets.camp`) ; `Save::toJson` les réécrit dans celui du
  monde. Le calcul se fait en double, comme dans le fichier : à l'origine `[0, 0]` rien n'est touché (une
  sauvegarde 2.191–2.194 ressort à l'octet) ; ailleurs, un lieu est arrondi une fois au flottant du jeu
  (moins d'un millième de pixel), puis ne bouge plus d'une visite à l'autre.
* **La carte vue** est replacée case par case (`ExploredMap::place`) d'après le lieu de sa première case
  (`map.origine`, absente à `[0, 0]`). Avant, toute grille d'une autre taille, même agrandie vers la droite,
  faisait perdre la carte fine sans le dire (il ne restait que les salles visitées, entières) ; ce repli
  ne sert plus qu'à une carte qui n'est pas sur les cases.
* La balise, ce qui est pris, les salles visitées et réussies sont des identifiants : rien à convertir.
* **Preuves** (`cosmic_tests "outremonde grand monde"`) : une sauvegarde 2.191–2.194 relue dans le monde
  livré et réécrite à l'octet ; la même dans un monde agrandi de cinq salles à gauche et deux en haut :
  balise, sac tombé, balise portative et carte aux mêmes lieux, puis relue dans le monde livré sans dérive.
  Avec le vrai générateur, hors du dépôt (`outremonde_banc.py`, 240 salles, origine `[-5760, -1280]`) : les
  65 salles et les 476 objets gardés sont aux mêmes lieux du monde ; à 65 salles le fichier ne diffère du
  livré que par la clé `origine`. `kSimulationVersion` n'a pas bougé.
* **Pas construit** : un sac enregistré hors de toute salle (fichier modifié à la main) reste où il est,
  comme avant ; l'identifiant d'un sac (`sac_x_y`) est encore celui de sa place dans le fichier : à rendre
  unique dans le monde à l'étape 4.

### Étape 3, construite pour ce que les mesures demandaient

Le générateur refuse d'écrire un fichier de plus de 45 000 objets (90 000 depuis la 2.209) (« Nothing was written », avec le renvoi à
ce document) : vérifié hors du dépôt, 800 salles ordinaires refusées (48 794 objets), 700 acceptées (42 743).
Le banc seul passe outre (`outremonde_banc.py`, sans `--limite`), hors du dépôt. Le reste de l'étape a été
mesuré et laissé (§ 4, étape 3).

### Le tracé du parcours n'est plus calculé dans l'Outremonde

`buildProgressTrack` (un modèle de tout le niveau, pour la barre de progression et le « Parcours » de la
pause) n'est plus lancé quand la scène est l'Outremonde : un monde à explorer n'a pas d'arrivée. La pause n'y
montre donc plus de « Parcours » ; un niveau de la campagne garde le sien, barre comprise (un test le dit
des deux côtés). Mémoire maximale du jeu, avant → après : **194 → 188 Mo à 65 salles, 351 → 281 Mo à 240
salles** (≈ 0,3 Mo par salle en moins), et un cœur n'est plus occupé à l'arrivée.

### Un monde de 240 salles avec leurs mécanismes (salles typées)

Monde d'essai hors du dépôt (`outremonde_banc.py <dépôt> <dossier> 240 --types --limite`) : 107 salles
typées sur 240, 13 822 objets (58 par salle : une salle typée ne pèse pas plus qu'une salle ordinaire),
mémoire 281 Mo, chargement 163 ms. Le pas, toutes zones éveillées, coûtait 2,0 ms en moyenne et 3,5 ms
au 99ᵉ centile — au ras du budget de 2,08 ms. Le profil désignait une seule chose : chaque plaque de
pression parcourait toutes les entités du monde à chaque pas pour y chercher les blocs qui pèsent
(69 % du pas). `GameWorld` tient maintenant cette liste (`weights()`), comme celles de l'étape 1, et le
même test compare la liste au balayage à chaque pas : 0,59 ms en moyenne, 0,83 ms au 99ᵉ centile.

La scène est aussi éprouvée pour de vrai sur un fichier dont le coin a bougé (test « the scene opens a
save in a file whose corner moved… ») : même départ, même carte, même sac, sauvegarde réécrite dans le
repère du monde ; une carte rognée par un monde plus petit rend entières les salles visitées qui n'ont
plus une case.

### Étape 4, commencée : l'index du monde

`data/outremonde/monde.json` dit, pour chaque fichier du monde, où il se trouve et ce qu'il contient,
sans qu'il faille l'ouvrir. Il est écrit par `tools/levelgen/outremonde_monde.py` à partir des fichiers
eux-mêmes (jamais à la main ; `--check` dit s'il est à jour) :

| Clé | Sens |
|---|---|
| `fichiers[].id` | nom court et durable du fichier (ce qu'une sauvegarde nommera) |
| `fichiers[].fichier` | le fichier de niveau, sous `data/` |
| `fichiers[].origine` | son coin dans le monde (la clé `origine` du fichier) |
| `fichiers[].rect` | sa boîte dans le monde (bornes du fichier + origine) ; deux boîtes ne se recouvrent pas |
| `fichiers[].regions`, `salles`, `balises` | ce qu'il contient |
| `regions[]` | chaque région (`id`, `name`, `color`) et le fichier où elle est, dans l'ordre où elles s'ouvrent |

Le jeu le lit par `outremonde::Monde` (`game/outremonde/Monde.h`) : chaque champ est vérifié, un index
abîmé est refusé en entier et le jeu joue alors son seul fichier livré. L'entrée dans l'Outremonde ouvre
le premier fichier de l'index. Le test « outremonde monde » compare l'index à chaque fichier (place,
salles, régions, balises) : **après toute régénération du monde, relancer l'outil**, sinon ce test le dit.

Depuis la 2.208, l'index nomme deux fichiers (étape 5 ci-dessous).

### Étape 5, construite : la couture (2.208)

Le fichier des Racines était plein (44 725 objets pour 45 000 permis). Le monde passe donc à **deux
fichiers** : `seuil` (`data/outremonde/outremonde.json`, les rangs 0 à 33, inchangé à la salle de la
couture près) et `profondeurs` (`data/outremonde/profondeurs.json`, les rangs 34 et plus, toujours la
région des Racines). Le générateur (`outremonde.py`, `COUPES`, `FICHIERS`, `partager()`) bâtit le monde
d'un bloc puis le coupe par rangée ; les deux fichiers ont **le même repère** (même coin, même
`origine`) et se partagent la bande de roche de deux tuiles entre eux (l'index l'accepte, 32 px au plus).
Une région peut donc tenir dans plusieurs fichiers ; `fichierDe` donne le premier.

**Ce qui se compte sur le monde.** Chaque fichier porte `outremonde.ailleurs` : ce que contiennent les
autres fichiers et qui se compte (pouvoirs, formes, cœurs de cristal par identifiant, nombre de
fragments, antres et leurs gardiens, identifiants des salles). Le jeu s'en sert pour : les pouvoirs
gardés (`apply`), les cœurs (pris d'après `taken`), les éclats (fragments pris ailleurs), les formes
offertes, le voyage et le plafond des cœurs (antres battus ailleurs), et « Salles visitées N / total ».

**La couture elle-même** : deux tuyaux debout, l'un au sol de la salle `r-2_33` (premier fichier),
l'autre au sol de `r-2_34` (second), avec un panneau chacun. Un tuyau de couture porte `fichier` (l'id de
l'autre fichier dans l'index) et `vers` (l'id de l'autre tuyau) ; il n'a pas de `link`. Bas sur sa
bouche : Nova s'enfonce comme dans tout tuyau, puis la simulation demande la couture
(`GameWorld::requestCouture`) ; la scène lit l'autre fichier **hors du fil principal** (elle commence
dès que Nova entre dans la salle du tuyau), enregistre la partie avec `fichier`, puis rebâtit la scène
sur l'autre fichier, sous le même fondu qu'une chute, Nova debout sur l'autre tuyau. Pendant l'attente
le monde est figé. La couture est refusée pendant une suite, Nova morte, une embuscade ou un gardien ;
refusée ou impossible (fichier illisible), Nova ressort par la bouche du tuyau. La salle du bas a une
balise, et aucune embuscade ne ferme une salle de couture.

**La sauvegarde** nomme le fichier où Nova se trouve (`fichier`, absent pour le premier : une
sauvegarde du premier fichier est celle d'avant, à la clé près). « Recommencer » ou une pierre de retour
vers le Seuil depuis le second fichier rouvrent le premier ; une vie perdue ramène à la dernière balise touchée,
dans le fichier où elle est (avec deux fichiers : l'autre, si elle n'est pas dans celui-ci). La carte de la pause garde les cases vues de
l'autre fichier (cadre du monde entier, `omCadre_`).

**Provisoire, écrit ici pour ne pas l'oublier** :
* le voyage de balise en balise ne va que vers les balises du fichier où l'on est et vers le Seuil ;
* la carte de la pause ne dessine que le fichier ouvert (les cases vues de l'autre sont gardées) ;
* une partie qui passe une couture est un replay par fichier (les entrées d'une partie restent par
  fichier, comme prévu à l'étape 5) ;
* aucune salle de passage « de région à région » : la couture d'aujourd'hui est dans une seule région.

### Ce qu'une chute coûte vraiment (vérifié dans le moteur)

À une chute, l'écran fond au noir (0,3 s), la scène suivante est bâtie **écran noir**
(`Application` : `onEnter` entre les deux fondus, son temps n'est pas compté dans l'image suivante),
puis l'image revient. Le fichier du monde n'est pas relu. Bâtir le monde prend 71 ms à 65 salles et
163 ms à 240 : ni image figée ni saccade, le noir dure simplement plus longtemps d'autant. **La couture
de l'étape 5 reprendra ce chemin tel quel** (même fondu, scène rebâtie sur l'autre fichier, arrivée à la
salle de passage) ; seule la lecture du fichier voisin se fera d'avance, hors du fil principal.

## 6. Ce qui n'est pas vérifié

* **Aucune mesure sous Windows** ni avec une vraie carte graphique : les temps de rendu donnés sont ceux
  du calcul, pas de l'affichage. Les ordres de grandeur du pas et du chargement devraient tenir ; à
  confirmer avec `--perf-report` sur l'installateur.
* Les mondes d'essai n'ont **que des salles ordinaires** des Racines. Les types du catalogue et les
  bestiaires des autres régions peuvent peser plus par salle (≈ 61 objets par salle ici) : la limite de
  430 salles par région est à revoir avec de vraies salles typées (le refus à 45 000 objets protège).
* Que `LevelData::fromJson` puisse tourner **hors du fil principal** n'est pas prouvé (il lit des fichiers
  de données ; pas de texture, à première lecture). `GameWorld::load`, lui, reste sur le fil principal,
  sous le fondu : 46 ms à 240 salles, 111 ms à 800 avant l'étape 1.
* Le fondu de 0,3 s suppose qu'une région de 430 salles se bâtit en moins de 0,3 s une fois `formeOfRoom`
  corrigé : à mesurer à l'étape 5.
* Les durées des tests du monde au-delà de 800 salles, et avec des salles typées.
* Les empreintes de référence du monde livré dépendent aussi des **chiffres du bestiaire** : une session
  qui change une créature des Racines les fera changer, à dessein (le test le dit et donne les nouvelles
  valeurs à écrire).
* L'approche B (monde continu) n'a pas été prototypée.

## 7. Le plan des 800 salles par région (30 décembre, pour la 2.241 et après)

Le joueur : « toutes les régions doivent avoir 800 salles environ ». En 2.240 : 1 150 salles, dont 893 dans les Racines
(`seuil` + `profondeurs`), 97 dans la Mer de nuages, une quarantaine dans chacune des autres. Il en faut donc
**≈ 8 000 de plus** : ≈ 700 pour la Mer de nuages, ≈ 760 pour chacune des neuf autres.

**Ce qui ne bouge pas.** Les salles livrées gardent leurs cases (le générateur refuse sinon) ; la grille garde ses 23
colonnes. Les Sables, la Forge et les Conduits sont **coincés** entre deux régions livrées (rangs 60 à 76) : ils ne
peuvent grandir sur place que de quelques salles. Les Lacs sont la dernière région livrée : ils grandissent vers le bas,
sur place. Les régions fermées (Cité, Jardins, Archipel, Ciel, Cristal, Cœur) changent encore de rang et de taille.

### Où chaque région grandit

Une région n'est plus « des rangs consécutifs » mais **une liste de bandes** de rangs (`BANDES` dans `outremonde.py`,
qui remplace les seuils `SABLES`, `FORGE`… de `region()` et de `matiere()`). Une région coincée garde sa bande livrée et
reçoit **une suite** : une bande à elle plus bas dans la grille, reliée à sa bande livrée par une **couture lointaine**
(un tuyau dans une salle du bas de la bande livrée, l'autre en haut de la suite ; le jeu sait déjà ouvrir n'importe quel
fichier de l'index par son tuyau, `GameScene::outremondeCoudre`). Les rangs, avec ≈ 15 salles par rang (la densité des
Racines, des salles de 2 à 4 cases comprises) :

| Rangs | Bande | Salles visées | Fichiers |
|---|---|---|---|
| 0 – 52 | Racines (livrées) | 893 | `seuil`, `profondeurs` |
| 53 – 59 | Mer de nuages (livrée) | 97 | `nuages` |
| 60 – 76 | Sables, Forge, Conduits (livrés) | 36 / 40 / 43 | un chacun |
| 77 – 148 | **Lacs, sur place** (livrés + 66 rangs) | 863 | `lacs`, `lacs_2`, `lacs_3` |
| ≈ 149 – 420 | **suites** de la Mer de nuages, des Sables, de la Forge, des Conduits (≈ 66 rangs chacune) | ≈ 700 / 760 / 760 / 760 | 3 par suite |
| ≈ 421 – 850 | Cité, Jardins, Archipel, Ciel, Cristal, Cœur (fermés, ≈ 72 rangs chacun) | ≈ 800 chacun | 3 par région |

(Mesuré : une bande tirée par `outremonde_grilles.py` tient **≈ 12,5 salles par rang**, pas 15 : la roche laissée entre
les salles et les salles de deux à quatre cases. Les chiffres ci-dessus en tiennent compte.)

Les suites viennent avant les régions fermées : une fois livrées, elles ne bougent plus, et les régions fermées, en
dessous, gardent toute leur liberté. **Une région qui s'ouvre ne gêne plus aucune autre** : chacune a sa place pour
grandir encore.

### Combien de fichiers, quel poids

* **Trois fichiers par bande neuve** (un par morceau de 24 rangs), ≈ 300 salles l'un (la limite de 430 salles par fichier du § 3 : le pas, le
  chargement et la mémoire mesurés au § 5), coupés à mi-hauteur par une couture ordinaire. Le monde passe de 7 à
  **≈ 37 fichiers**.
* **Poids des données** : ≈ 18 Ko par salle (les fichiers de 2.240) → **≈ 165 Mo de JSON** dans `data/outremonde`
  (25 Mo aujourd'hui). Le JSON du monde se comprime à 1/20 (xz : `outremonde.json` 13,3 Mo → 0,62 Mo) :
  **l'installateur grandit de ≈ 7 Mo**.
* **L'index** (`monde.json`, la liste du mode admin) passe de 103 Ko à ≈ 0,9 Mo ; `ailleurs` (ce que tient le reste du
  monde, dans chaque fichier) de quelques Ko à ≈ 100 Ko par fichier.
* **Génération** : 4 min 11 s aujourd'hui pour 1 150 salles (conteneur à 4 cœurs, en compilant à côté). Linéaire,
  ce serait ≈ 35 min pour 9 000 salles ; une boucle est **quadratique** sur les salles d'une livraison
  (`pousser`, qui recalcule les hôtes de toutes les salles restantes à chaque salle posée) :
  elle est refaite d'abord, à résultat identique. Visé : moins de 20 min pour le monde entier.

### Ce qu'il faut changer

Dans le générateur (cette session, ce soir) :
1. `BANDES` : la liste des bandes de chaque région, ses rangs et ses fichiers ; `region()`, `matiere()`, `COUPES` et
   `FICHIERS` en sont tirés. Le monde livré ne change pas d'un octet (vérifié par la régénération).
2. **Les coutures lointaines** (d'un fichier à n'importe quel autre, plusieurs par fichier) ; `pousser` accroche la
   première salle d'une suite à la bande livrée de sa région.
3. **Un repère par fichier neuf** : ses lieux comptés depuis son propre coin, `origine` disant où il est. À 540 000 px du
   Seuil (rang 850), un `float` ne tient plus qu'au 1/32 de pixel ; dans son repère, un fichier reste sous 35 000 px. Les
   fichiers livrés gardent le leur (rien ne bouge pour une sauvegarde) ; le jeu passe déjà tout lieu du monde par
   `origine` (étape 2).
4. `outremonde_grilles.py` : la grille d'une bande neuve tirée d'une graine (salles d'une à quatre cases, quelques trous
   de roche, l'antre au bout), que chaque module de région appelle pour sa suite (`SUITE`) ; les modules qui lisent un
   `PLAN` par case (Forge, Cité) reçoivent pour les salles de la suite une lettre tirée de la salle seule.
5. `pousser` sans boucle quadratique.

Dans le jeu (à mesurer sur le monde entier, puis la principale décide) : `Monde::lire` lu une fois et gardé (il est relu à
chaque couture, chute ou ouverture de la Grande carte) ; la liste du mode admin (9 000 salles : défilement et
recherche) ; la Grande carte (9 000 rectangles : un tracé par région, gardé) ; la sauvegarde (≈ 1,6 Mo tout ramassé, la
mise en texte hors du fil principal, prévue à l'étape 6) ; le wiki du site (une page par région, pas par salle).

### Le remplissage

Chaque bande neuve se bâtit avec le module de sa région (ses genres de salles, ses créatures, ses mécanismes) : les
salles neuves ne sont que des cases de plus pour lui. La progression d'une bande, posée par le module d'après l'arbre :
une balise à trois salles au plus de toute salle (déjà la règle du générateur), une boutique par ≈ 100 salles, trois
coffres et leurs clés par ≈ 150 salles, les recoins à forme (`outremonde_secrets.py`) partout, et pour les régions
fermées le gardien au bout de la dernière bande. Une suite de région coincée finit sur une salle à trésor (un cœur de
cristal) ; son gardien reste celui de la bande livrée.

Ordre : **ce soir** la capacité (points 1 à 5), puis la Cité (fermée) et les Lacs (ouverts, sur place) vers 800 salles ;
**ensuite**, une région par livraison : les suites des Sables, de la Forge, des Conduits, de la Mer de nuages, puis les
régions fermées à leur ouverture (Jardins, Archipel, Ciel, Cristal, Cœur), chacune avec ses tests du grand monde
(empreintes de référence, couture aller et retour, sauvegarde relue).

### Construit le 30 décembre

* **Les bandes** (`outremonde.py`) : `BANDES` (une région = ses bandes de rangs ; `region()`, `matiere()`, `COUPES`,
  `FICHIERS` en sont tirés). Sans bande neuve, le monde sort **identique** (régénéré et comparé).
* **`GRANDES`** : une région y reçoit, sous sa grille, une bande tirée par `outremonde_grilles.py` (≈ 760 salles), un
  fichier par morceau de 24 rangs (`lacs_2`, `lacs_3`, `cite_2`…), les tuyaux entre deux morceaux avec leurs panneaux
  (traduits). Livré : `{"cite": 760}` (fermée : rien ne change pour le joueur). Essai : `OM_GRANDES=lacs,cite`. Depuis la 2.249, le module d'une région fermée demande lui-même sa bande (`GRANDE = 760` dans `outremonde_<id>.py`) : elle est bâtie dès que la région est dessinée (`--ouvrir <id>`, puis à son ouverture).
* **`SUITES`** (essai seulement, `OM_SUITES=sables`) : la suite d'une région coincée, sous un rang de roche, et la
  **couture lointaine** (`coudre_loin`) qui la relie à une salle de sa région (une halte si elle a la place) ; les régions
  fermées, sous les suites, s'accrochent de même aux Lacs.
* **Les noms des objets** : un objet d'une bande neuve est nommé par un compte à lui (`lacs-o12`) ; le compte du monde
  (`o<N>`) ne glisse donc plus de milliers quand une bande grandit. Il glisse encore de quelques-uns quand une salle
  livrée reçoit un passage vers la bande : **les empreintes de référence du monde livré** (`cosmic_tests "outremonde grand
  monde"`) sont à refaire à chaque bande livrée, comme à chaque région ouverte.
* **La progression des bandes** : `G.progression_bande(région)` (un coffre et sa clé pour ≈ 50 salles, la clé sur le chemin
  du coffre, une grande salle pour ≈ 250) ; les Lacs et les Sables tirent le plan de leur grille livrée sans leur bande,
  puis y ajoutent celui de la bande. La Cité garde le sien (une clé, puis son coffre, une salle sur quatre).
* **L'index** (`outremonde_monde.py`) suit `<région>_2`, `_3`… ; le générateur efface un morceau périmé.
* **Vitesse du générateur** : `pousser` sans boucle quadratique, `region()` gardée, `placed(GRID)` calculé une fois.

| Monde généré | Salles | Fichiers | Génération (4 cœurs) |
|---|---|---|---|
| 2.240 tel quel | 1 150 | 7 | 3 min 39 s (4 min 11 s avant) |
| + Lacs à 863 salles | 1 972 | 9 | 5 min 50 s |
| + Lacs et Cité (819 salles) | 2 791 | 12 | 7 min 52 s |
| + suite des Sables (36 + 779 = 815 salles, rangs 150 et au-delà) | 3 570 | 16 | 11 min 7 s |
| 2.240 + suite des Nuages seule (97 + 916 = 1 013 salles) | 2 066 | 10 | ≈ 7 min |
| 2.240 + suite de la Forge seule (40 + 760 = 800 salles) | 1 910 | 10 | ≈ 7 min |
| 2.240 + suite des Conduits seule (43 + 840 = 883 salles) | 1 990 | 10 | ≈ 7 min |
| **Tout d'un bloc** : Lacs, Cité, suites des Nuages, Sables, Forge, Conduits | **6 089** | 24 | 33 min |

Poids : 16 Ko par salle (`lacs.json` 5,6 Mo pour 344 salles). Le jeu ouvre un fichier neuf (`lacs_2`) par sa sauvegarde
et compte les salles du monde entier (« 1 / 1 972 salles visitées »). Avec la suite des Sables, les 36 salles livrées des
Sables sortent identiques et aucun des 12 811 ids gardés ne se perd ; les `o<N>` non gardés glissent encore (≈ 1 400
objets des Sables) : empreintes à refaire.

Le monde entier d'un bloc : 105 Mo de JSON, 5,3 Mo en xz -9 (l'installateur), 57 433 objets au plus dans un fichier
(plafond 90 000). Le jeu ouvre `nuages_4` (y ≈ 135 000 px) et compte « 2 / 6 089 salles ». Une salle livrée sous une
bande se dessine comme livrée : son module ne voit que les passages et les voisines de sa livraison (les Lacs du bas
se redessinaient : leur genre suit leurs voisines) ; il n'y reste que des recoins pas encore livrés.
Corrigé en chemin : une ligne d'éclats sans longueur (une salle étroite de la Forge) posait ses éclats au même point ; les
rôles des Nuages (clé, coffre) comptaient la suite et décalaient les coffres livrés ; le tuyau lointain ne se pose plus là
où une sauvegarde nomme quelque chose ; l'index est réécrit quand un morceau périmé est effacé. Deux salles livrées des
Conduits reçoivent un type de salle quand la suite s'y accroche (le tirage voit le passage neuf) : à régler avant de livrer
cette suite.

**Ce qu'il reste** : le repère propre des fichiers neufs (avant les suites : au-delà du rang 220, 140 000 px) ; les
suites livrées ; les régions fermées à leur ouverture ; `Monde::lire` gardé ; le film de l'Outremonde
(`story_outremonde.py`, `outremonde_film.py`) redessine le monde entier et suit sa taille.

### Notes du 31 décembre

* Nuages : 18 paires clé-coffre prévues dans la suite, 13 coffres posés. Les 5 autres salles n'ont aucun nuage fixe (leurs
  passages prennent tout) : rien n'y tient un coffre sans gêner un passage. Les clés de bronze ouvrent tout coffre de bois :
  une clé de plus se dépense ailleurs (les Nuages livrés en ont déjà 11 pour 10 coffres).
* Repère propre aux fichiers lointains : pas encore utile. Un `float` reste au 1/64 de pixel jusqu'à 262 144 px (≈ 409 rangs) ;
  le monde entier à 800 salles par région descend à ≈ 170 000 px.
* Les embuscades lisent les objets de leur salle par un index (le monde livré : 2 min 51 au lieu de 3 min 40, identique) ; les
  deux tiers du temps restant sont dans `outremonde_secrets.poser` (signalé à sa session).
* `--ouvrir ciel` (seul, ou avec archipel, cité et jardins) va jusqu'au bout.

### Les salles cachées accrochées (pour la session des secrets, 31 décembre)

`outremonde_secrets.cachees(G)`, si le module la définit, est appelée une fois, après l'arbre de la dernière livraison et
avant les murs. Elle accroche ses salles par `G.accrocher_cachee(salle, côté)` (« o »/« w », « e », « n », « s ») : la
première case de roche libre le long de ce côté, dans le même fichier et la même région, jamais un rang de roche entre deux
bandes ni une case qu'un recoin livré de la salle creuse ; l'id est sa place (`r<x>_<y>`), None s'il n'y a pas de place.
Elle n'a ni passage ni porte (le module perce l'entrée et meuble) ; elle entre dans `G.rooms` et les fiches (kind
« cachee », « hote », « arrivee ») une fois les autres salles bâties : le plan d'un module ne la compte jamais. Ce que le
module y pose passe par `with G.dans_cachee(rid):` (ids « <rid>-o1 »..., un compte à elle) ; ses murs et sa zone de caméra
aussi, et la roche qu'elle remplace garde son numéro. Essai de 30 salles : 30 roches ôtées, aucun autre objet changé, 90
objets neufs. À la livraison, la liste des demandes se gèle comme les recoins livrés.

[← Retour à L'Outremonde](OUTREMONDE.md)
