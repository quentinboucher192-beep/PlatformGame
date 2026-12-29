[← Retour à l'accueil (README)](../README.md)

# Performance, blocages et plantages

Le jeu mesure en permanence sa propre fluidité, pour un coût négligeable. Il écrit des **rapports** quand vous le
demandez, quand une session a eu des saccades, quand il ne répond plus pendant quelques secondes et quand il plante.
Ces rapports se lisent dans **ADMINISTRATION › Rapports**. Le nombre d'images affichées par seconde se règle dans
**Paramètres › Graphismes › « Images par seconde »**. Il n'est plus limité à 60.

Tout reste **sur cet ordinateur**. Le jeu n'envoie aucun rapport, et le serveur Cosmic Online n'en reçoit aucun :
cette partie n'existe pas.

## Images par seconde

| Choix | Effet |
|---|---|
| **Illimitées** (par défaut) | Le jeu affiche autant d'images que l'ordinateur le permet (pas de synchronisation verticale, pas d'attente). |
| **Synchronisation verticale** | Une image par rafraîchissement de l'écran, sans déchirure. |
| **60, 120, 144, 165, 240** | Le jeu affiche au plus ce nombre d'images par seconde. |

Le plafond **ne monopolise pas un cœur du processeur**. Entre deux images, le jeu dort pendant presque toute
l'attente, puis surveille l'horloge pendant le dernier instant (1,2 ms), en rendant la main au système à chaque
tour. Les échéances se suivent exactement, si bien qu'en moyenne le jeu affiche le nombre d'images choisi. Une image
très en retard (un chargement) relance le rythme à partir de là, au lieu de rattraper par une rafale d'images.
Fenêtre réduite, le jeu affiche au plus 30 images par seconde.

**Les règles du jeu ne changent pas.** La simulation avance toujours par **pas fixes de 1/120 s**. La vitesse de
Nova, les sauts, le chronomètre, les replays, les empreintes de vérification et les classements sont identiques
quel que soit le choix : la version de la simulation (`kSimulationVersion`) n'a pas changé. Seul le **dessin**
change. Entre deux pas, chaque image montre les corps **entre leurs deux dernières positions** (interpolation) :
joueurs, ennemis et boss, projectiles, plateformes mobiles, fantômes, ainsi que la caméra, sa position comme son
zoom. Un pas qui ne déplace rien montre les corps à leur dernière position, sans va-et-vient : un arrêt sur image
après un coup, le choix d'un pouvoir, une scène en pause.

Un ancien fichier de paramètres, qui n'avait qu'un interrupteur « vsync », passe à **Illimitées**. Le fichier garde
cet interrupteur (vrai seulement pour la synchronisation verticale) pour les versions d'avant.

Les parties sans fenêtre restent intactes : tests, captures (`--headless --shot`), replays et courses de la machine
(TAS) avancent à leur propre pas et ne sont jamais plafonnés.

## Le compteur d'images

**Paramètres › Graphismes › « Afficher les FPS »** montre, partout où une partie se joue ou se regarde (seul, le
tutoriel, un défi, un entraînement de section ou de boss, l'équipe sur un même PC, en réseau local ou en ligne, un
raid, un replay, la Somme des meilleurs, un joueur regardé), une pastille sombre : les **images par seconde de
l'instant**, le **temps d'une image** (« 6,9 ms ») et le **« 1 % bas »** (les images par seconde du 1 % des images les
plus lentes des 5 dernières secondes). Elle est dessinée en dernier, par-dessus tout.

Sa place est mesurée, jamais devinée : le premier coin de l'écran (en bas à gauche, en bas à droite, en haut à droite,
en haut à gauche, puis le milieu du bas et du haut) que la scène n'occupe pas pour de bon (blocs de l'interface de
jeu, bandeaux, panneaux), décalée au-delà d'eux s'ils prennent le coin. Elle garde la place de l'image précédente tant
qu'elle reste libre (elle ne saute pas). Ce qui se déplace sur l'image (flèches vers les ennemis, noms des pouvoirs,
barres flottantes des boss, bandeaux placés dans un coin libre) l'évite. Elle ne sert qu'à l'affichage : rien d'une
partie n'en dépend (test « FPS display », 1280 × 720 et 1920 × 1080, français et anglais).

## Le moniteur de performance

`engine/core/Perf.h` tient le compte de chaque image du fil principal. Il ne fait aucune allocation et ne prend
aucun verrou pendant la partie : des anneaux et des tables de taille fixe, écrits par le seul fil principal. Il
mesure :

* **les images** : nombre, moyenne, histogramme (le 1 % et le 0,1 % les plus lents), les pires, les **saccades**
  (≥ 50 ms) et les **arrêts** (≥ 250 ms), chacun avec l'**action qui l'explique** (la plus profonde qui pèse au moins
  la moitié de la plus longue de l'image), l'écran et le niveau. Depuis 2.145, la part d'une phase qu'aucune action
  ne mesure peut l'expliquer aussi, sous le nom de la phase (« Affichage à l'écran » : l'attente de la carte graphique
  et de l'écran ; « Simulation (120 Hz) », « Mise à jour »…), celle de « Rendu » sous le nom « Rendu : partie non
  détaillée », et le temps de l'image passé hors des phases sous « Boucle : hors des phases ». Chaque saccade porte
  aussi le temps de chacune des phases de son image (`phases_ms`) et les **défauts de page** du jeu pendant cette
  image (`page_faults` : Windows les compte tous, `PageFaultCount` ; Linux, ceux de `getrusage`) : des milliers
  disent que le système rendait au jeu de la mémoire qu'il lui avait reprise, pas que le jeu travaillait ;
* **les phases de la boucle** : événements, simulation (120 Hz), mise à jour, rendu, affichage à l'écran, attente
  de la limite d'images (moyenne et pire par image) ;
* **les actions coûteuses**, marquées dans le code par `PERF_SCOPE("…")` : chargement du niveau, changement
  d'écran, préparation du rendu du niveau, chargement d'une texture ou d'un son, lecture et écriture d'un fichier,
  lecture d'un replay, lecture du contenu du jeu, réponses du serveur, mise en place des fantômes, ouverture et
  enregistrement d'un niveau dans l'éditeur, lecture des records des TAS. Pour chacune, le moniteur compte combien
  de fois elle a eu lieu, son temps total, son pire temps (où et quand), combien de fois elle a été **lente**
  (≥ 8 ms, environ une image à 120 Hz) et **bloquante** (≥ 50 ms) ;
* **la session** : une entrée par seconde (moyenne et pire image), les 1 200 dernières images, et un **fil des
  événements** (changements d'écran, saccades, actions bloquantes) que reprennent les rapports de blocage et de
  plantage ;
* **l'historique de toutes les images depuis le lancement** (`engine/core/FrameHistory.h`), dans une mémoire fixe
  (environ 0,7 Mo, quelle que soit la durée de la session) : les 32 768 dernières images une à une, la dernière heure
  seconde par seconde, et toute la session en 2 048 cases de 10 s au départ ; quand elles sont toutes prises, deux
  voisines se fondent (20 s, puis 40 s…) : le lancement est toujours là, seulement moins fin. Chaque case garde son
  nombre d'images, leur total, la plus courte, la plus longue, les saccades et les arrêts, de façon exacte.

Les noms des actions sont des chaînes littérales en français, traduites à l'affichage comme tous les textes du jeu
(`data/i18n/en.json`). Hors du fil principal (tâches de fond, recherche de la machine), `PERF_SCOPE` ne fait rien.

## Les rapports

Ce sont des fichiers JSON du dossier utilisateur, sous-dossier `reports/` (à côté de `saves/` ; voir « Données
utilisateur » dans le [README](../README.md)). Il en existe quatre sortes :

| Sorte | Fichier | Quand |
|---|---|---|
| **Performance** | `performance_<date>_<n>.json` | Sur demande : « Générer un rapport de performance » dans ADMINISTRATION › Rapports. |
| **Lenteur** | `slow_…json` | Avec la surveillance des performances : écrit seul à la fin d'une session qui a eu un arrêt ou au moins 3 saccades. Les 5 premières secondes, le temps que le jeu démarre, ne comptent pas. |
| **Blocage** | `hang_…json` | Avec la surveillance des performances : le jeu ne répond plus depuis 5 s (voir plus bas). Le rapport est marqué « résolu » quand le jeu reprend. |
| **Plantage** | `crash_…json` (+ `.dmp` sous Windows) | Après un plantage, ou une session qui ne s'est pas fermée normalement, au lancement suivant. |

### Surveillance des performances (2.146.1)

Le réglage **« Surveillance des performances »** (Paramètres › Graphismes, **désactivé par défaut**) décide des
rapports de lenteur et de blocage : désactivé, la surveillance des blocages ne tourne pas, aucune session ne finit sur
un rapport de lenteur et le résumé du tas (« tas » des rapports, `heap_mb`) n'est pas mesuré. Il prend effet tout de
suite (`diag::setMonitoring`). Les **rapports de plantage ne dépendent jamais de lui** : toujours actifs, ils ne se
désactivent pas. Ce qu'un plantage raconte (l'écran, les dernières actions, la mémoire du processus, les ressources)
reste donc mesuré. Le rapport de performance sur demande (ADMINISTRATION › Rapports) reste possible.

Chaque rapport porte son format (`"format": "cosmic.report"`), sa sorte, sa date (UTC), la version du jeu, un
**résumé en français** (« 143 images/s en moyenne · 2 saccades · Chargement du niveau : 412 ms ») et l'ordinateur
(système et version, moteur de rendu, définition de l'écran, processeurs logiques, mémoire, réglage « Images par
seconde »). Les rapports de performance et de lenteur ajoutent les images, les phases, les actions, la session
seconde par seconde, les dernières saccades et le fil des événements. Le jeu garde les **30 rapports les plus
récents de chaque sorte** : une série de rapports de performance n'efface jamais un plantage.

**Rien de personnel** : ni pseudonyme, ni adresse, ni nom de l'ordinateur. Le dossier personnel s'écrit `~`, et
tout autre chemin vers un dossier personnel (`/home/<nom>/`, `C:\Users\<nom>\`) perd son nom. Chaque texte d'un
rapport est nettoyé à l'écriture (`reports::stripSecrets`) : la valeur de ce qui ressemble à un jeton, un mot de
passe, une session, un cookie, une clé d'API ou un en-tête `Authorization` devient `[retiré]`, une adresse électronique
`[courriel]` et une adresse IP `[adresse IP]` (sauf `127.0.0.1`). Aucune position, même approximative.

## Ce qu'un rapport contient

Un rapport doit suffire, à lui seul, pour trouver et corriger le problème. En plus de ce qui précède, chaque rapport
(performance, lenteur, blocage, plantage) porte :

* **la compilation** : version du jeu, commit, compilateur, Debug ou Release, versions de la simulation
  (`kSimulationVersion`) et des classements (`kRankingGeneration`), et l'identité exacte de l'exécutable (GUID et âge
  de son PDB sous Windows, build-id sous Linux) ;
* **l'ordinateur** : système, processeur (nom, cœurs logiques), mémoire, carte graphique et pilote (DXGI sous
  Windows), moteur de rendu, définition, réglages (`fps_limit`, plein écran, taille de la fenêtre, langue), temps
  depuis le lancement ;
* **la mémoire** du jeu (mémoire de travail et son pic, mémoire privée, engagée et son pic, espace d'adressage) et de
  l'ordinateur (totale, libre, occupation, mémoire d'échange, mémoire engageable restante), **au moment du rapport**,
  et son **historique** : au lancement, toutes les 5 minutes et à chaque rapport (les 16 derniers relevés). Une
  mémoire qui ne fait que monter se voit d'un coup d'œil ;
* **les budgets du jeu** : textures chargées et leur mémoire, celles qui attendent leurs pixels (jamais dessinées ou
  rendues à la mémoire), les plus grosses (nom, taille et Mo), les morceaux de terrain en mémoire et leurs Mo, la
  mémoire des textes et celle des sons, animations, sons, appels de dessin par image, images par seconde (voir
  « Mémoire et chargements ») ;
* **le contexte du jeu** (`engine/core/DiagState.h`, tenu sans allocation, lisible pendant un plantage) : l'écran, le
  niveau, le mode (solo, coop sur un même PC ou en ligne, raid, replay, Somme des meilleurs, spectateur…), le pas de
  la simulation, le nombre d'objets du niveau et de joueurs, l'état de la connexion ;
* **les 48 dernières lignes du journal** et **les 96 dernières entrées** de la simulation, telles qu'elle les a
  prises : « pas · joueur · octets », 16 octets par entrée (boutons tenus, appuyés et relâchés sur 4 octets chacun,
  petit-boutiste, puis l'axe horizontal, l'axe vertical, les drapeaux et le choix de l'`InputFrame`) ;
* **les erreurs des tâches de fond** de la session (voir plus bas) ;
* **les modules chargés** : nom, adresse de base, taille, version, horodatage, PDB (GUID, âge) ou build-id.

Un **rapport de blocage** ajoute la **pile du fil principal**, lue par la surveillance au moment du blocage :
Windows suspend le fil un instant, lit son contexte et ses registres, puis le relâche ; Linux lui envoie un signal
qui lit sa propre pile. Elle nomme la fonction où le jeu est coincé, en plus des actions `PERF_SCOPE` en cours.

Un **rapport de plantage** ajoute :

* l'**exception** : code et nom (`EXCEPTION_ACCESS_VIOLATION`, `SIGSEGV`…), adresse, module et décalage ;
* pour un accès mémoire invalide : **lecture, écriture ou exécution**, l'**adresse visée** et si c'est un **pointeur
  nul** ;
* les **registres** du fil qui a planté ;
* pour une exception C++ : son **type** et son **message** (`what()`), lus dans l'exception elle-même sous Windows
  (enregistrement `0xE06D7363`) ;
* pour un arrêt : son **message** (une assertion ratée : expression, fichier, ligne, fonction ; une vérification du
  tas de la bibliothèque C) ; sous Windows, un **paramètre invalide** passé à la bibliothèque C ou un **appel
  virtuel pur** sont rapportés avant que la bibliothèque ne ferme le jeu ;
* la **pile de chaque fil** du jeu (Windows), ou la pile du fil principal en plus de celle du plantage (Linux) ;
* le **minidump** (Windows) : chaque fil, la mémoire que leurs piles désignent, les modules (même déchargés), les
  poignées. Il est écrit par un fil qui attend depuis le lancement (jamais par le fil qui a planté). S'il échoue,
  le rapport dit à quelle étape et avec quelle erreur (`GetLastError`), puis un minidump plus petit est tenté ; un
  fichier vide n'est jamais gardé.

## Mémoire et chargements

**Mesure de la mémoire (2.146.1)** : ce qui interroge le système sur la mémoire (la mémoire du processus, le résumé du
tas — `HeapSummary` sous Windows —, le tas rendu au système) passe par un fil à lui (`SystemProbe`), jamais par le fil
principal : sur un PC à court de mémoire, le résumé du tas coûtait au fil principal 10 à 56 ms toutes les 5 s
(« Mesure de la mémoire » dans les rapports de la 2.145.2). Le fil principal demande une mesure toutes les 5 s et lit
la dernière finie, sans jamais l'attendre ; la ligne « Mémoire (écran) » du journal, à chaque changement d'écran, est
écrite par ce fil (celle de la fin de la session, avant que le jeu se ferme).

Depuis 2.143, une image du jeu ne tient sa place en mémoire (celle de la carte graphique, partagée avec le système
sur un portable) que lorsqu'elle est dessinée :

* **Lue au premier dessin** : une image PNG demandée par le fil principal est rendue tout de suite avec sa taille (lue
  dans l'en-tête du fichier), sans ses pixels ; ils sont lus quand elle est dessinée pour la première fois
  (`Texture::sdl`, `ResourceManager`). Une zone d'un raid qu'on ne voit pas, un groupe d'un raid simulé, ne lisent
  jamais leurs images.
* **Préchargée** : en entrant dans une zone d'un raid, l'écran demande d'avance ce qu'elle dessinera
  (`game/content/WorldAssets.h` : ses ennemis, ses boss et leurs deux premières phases, ses décors, ses tuiles, ses
  sons, la porte d'une arène), puis la phase suivante de chaque boss quand il en change. Deux fils (un sur un PC de
  deux cœurs) décodent les images et lisent les boîtes visibles des planches ; le fil principal les donne à la carte
  graphique **3 ms par image au plus** (`ResourceManager::pumpPrefetch`, action « Envoi d'une texture préchargée »).
  Une image dessinée avant n'attend que son propre décodage. Les sons sont lus par une tâche de fond
  (`AudioSystem::prefetch`).
* **Rendue à la mémoire** : une image encore tenue mais **non dessinée depuis 45 s** (15 s quand les textures pèsent
  plus de 256 Mo) et d'au moins 1 Mo rend ses pixels ; elle les relit à son prochain dessin
  (`ResourceManager::releaseUnused`). Le journal le note (« Images rendues à la mémoire »). Une image que plus
  personne ne tient est libérée comme avant.
* **Le terrain** se cuit en morceaux de 256 px (288 avec la marge) **autour de la vue** seulement : ceux qu'on
  dessine (la même image qu'avant), et deux de plus par image à côté de la vue ; un morceau sorti de la vue depuis
  3 s est libéré, 160 au plus par calque (`TerrainRenderer`). Une longue zone de raid gardait ses 195 morceaux
  (62 Mo) toute sa vie.

Les planches géantes des gigaboss (jusqu'à 3840 × 2560) ne sont pas réduites : elles sont dessinées plus grandes que
leurs pixels, et leurs boîtes de touche (`assets/hitparts/`) sont comptées en pixels de leurs images.

### Jamais de lecture au moment du dessin (2.143.1)

Un rapport d'un portable (i5-1235U, carte graphique intégrée, 7,8 Go, écran 4K) montrait des images de 0,3 à 4,5 s
dans « Rendu » qu'aucune action n'expliquait, et 860 Mo de mémoire engagée que rien ne comptait. Depuis 2.143.1 :

* **Le dessin n'attend plus rien** : dans le jeu, une image dessinée avant d'avoir ses pixels ne les lit pas. Elle est
  mise en tête de la file des fils de décodage, rien n'est dessiné à sa place pendant une ou deux images, puis elle
  apparaît (`ResourceManager::setDrawWaits(false)`, `givePixels`). Les **boîtes visibles** d'une planche
  (`visibleBox` : barres des boss, flèches, art des statistiques) aussi : le cadre entier en attendant, lu par un fil
  avec la planche. Avant, une planche de boss de 4096 × 1792 était lue et copiée au milieu du dessin, sans action
  pour le dire. Les vérifications automatiques (`--headless`), les tests et ce qui est dessiné une seule fois puis
  gardé (aperçus de niveaux, images du Studio, art des statistiques : `ResourceManager::DrawWaitScope`) attendent
  leurs pixels comme avant : leurs images sont exactes à leur image près.
* **Les grandes images partent en morceaux** : une image d'au moins 4 Mo de pixels (**1 Mo depuis 2.145**) est
  convertie par son fil au format de la carte graphique, puis envoyée par bandes de lignes d'1 Mo au plus, toujours
  dans le budget de **3 ms par image** (`sendPiece`) ; ses détenteurs la reçoivent avec le dernier morceau. Depuis
  2.145, le jeu mesure le débit de ses envois (ms par Mo, moyenne glissante) : après le premier envoi d'une image,
  le suivant n'est commencé que s'il doit finir dans ce qui reste du budget, et un morceau est réduit (jusqu'à
  256 Ko) quand un morceau entier n'y tiendrait pas. Un rapport d'un portable (carte graphique intégrée, 670 Mo de
  mémoire libre) montrait cinq envois de 8 à 14 ms à la suite (une planche de 1568 × 1344, des images de 2,5 et
  3,4 Mo envoyées entières) : chacune part maintenant en morceaux, un par image au plus quand le débit est faible.
  Les mondes construits par un fil (un raid simulé, un replay) reçoivent leurs images sans pixels, comme le fil
  principal, au lieu de toutes les décoder d'un coup.
* **La zone montrée est épinglée** (`prefetchTexture(…, pin)`, `pinTexture`) : ses images, celles des phases à venir
  de ses boss une fois lues, Nova et sa combinaison, les tirs, les effets, les icônes de l'interface, la minicarte et
  les contributions du raid (`prefetchRuntime`) ne sont ni libérées ni rendues à la mémoire avant la zone suivante
  (`unpinAll`). Une vue sur un autre groupe (spectateur, raid simulé) précharge et épingle la sienne.
* **Moins de va-et-vient** quand la mémoire ne manque pas (moins de 85 % occupée et plus de 1,5 Go libres) : une image
  que plus personne ne tient reste **180 s** (au lieu de 60), une petite image (icône, tuile : 256 Ko au plus)
  **600 s**, une image tenue mais non dessinée rend ses pixels après **180 s** ; mémoire courte ou textures lourdes,
  les anciens délais. Après une libération, le tas est rendu au système par une tâche de fond (`malloc_trim` sous
  Linux, `HeapCompact` sous Windows, au plus toutes les 20 s), et sous Linux les blocs d'1 Mo ou plus sont pris
  directement au système (`M_MMAP_THRESHOLD`) : ils lui reviennent dès qu'ils sont libérés.
* **Le son** : une musique ou une ambiance qui n'est pas en mémoire est lue par une tâche de fond ; celle qui joue
  continue jusque-là. La durée des musiques de **Collection › Musiques** est lue de même, une à la fois. Une musique
  demandée par un monde construit hors du fil principal est jouée par le fil principal.

**Ce qu'un rapport compte maintenant** (le contexte ; dans le journal, à chaque changement d'écran et à la fin de la
session : « Mémoire (écran) : engagée…, tas…, textures…, pixels décodés…, sons…, libre… » suivi des détenteurs
enregistrés, par exemple `raid_sim_mb 7 (7)`) :

| Clé | Ce qu'elle compte |
|---|---|
| `texture_mb`, `textures_waiting`, `top_textures` | les images des caches, celles sans leurs pixels, les plus grosses |
| `images_mb` | toutes les images sur la carte graphique, celles des écrans (aperçus…) comprises |
| `target_mb` | les surfaces où l'on dessine (lumières, transitions, captures) |
| `terrain_mb`, `text_mb`, `sound_mb` | le terrain cuit, les textes, les sons |
| `hires_mb`, `hires_textures`, `hires_reduced` | 2.151 : les images tenues à ×2 / ×4, leur nombre, celles de fichiers ×2 / ×4 réduites à ×1 ([ASSET_OVERRIDES.md](ASSET_OVERRIDES.md) « Haute résolution ») |
| `decoded_mb` | les pixels décodés pas encore envoyés, et les boîtes visibles gardées |
| `decoding` | les images en file, en cours de décodage, en cours d'envoi ; les épinglées ; les polices ouvertes |
| `heap_mb` | le tas : utilisé / gardé par le jeu (`mallinfo2`, `HeapSummary`) |
| `online_cache_mb`, `online_cache_entries` | les réponses de Cosmic Online gardées en mémoire (24 Mo au plus) |
| `raid_sim_mb`, `raid_sim_groups` | les mondes d'un raid simulé (le tas pris à leur construction), ses groupes |
| `mem_other_mb` | l'engagée moins le tas et les images : pilote graphique, code, piles des fils, logiciels injectés |
| `screen` | le bureau (pixels, échelle) et les pixels de la fenêtre, que chaque image remplit |

**Mesures** (Linux, `--headless`, rendu logiciel `SDL_RENDER_DRIVER=software` : les images y sont dans la mémoire du
jeu ; pic de la mémoire résidente, puis la ligne « Mémoire (fin de la session) » de 2.143.1) :

| Session | 2.142.2 | 2.143.1 | Tas utilisé / gardé | Images |
|---|---|---|---|---|
| `--raid-sim 56:1 --frames 1200` | 213 Mo | 202 Mo | 111 / 122 Mo (`raid_sim_mb` 7 Mo, 7 groupes) | 11 Mo |
| `--admin --frames 600` | 178 Mo | 171 Mo | 89 / 94 Mo | 6 Mo |
| `--collection 0 --frames 600` (Vestiaire) | 198 Mo | 198 Mo | 115 / 125 Mo | 31 Mo |
| `--collection 2 --frames 600` (Musiques) | 173 Mo | 172 Mo | 90 / 100 Mo | 7 Mo |
| `--collection 3 --frames 600` (Galerie) | 413 Mo | 407 Mo | 304 / 315 Mo | 219 Mo |

Le jeu lui-même (tas et images) reste sous 0,5 Go sur ces écrans : les 860 Mo non comptés du rapport sont hors de
ce qu'il alloue (pilote graphique, code chargé, logiciels injectés), ce que `mem_other_mb` dira au prochain
rapport. Avec le rendu OpenGL de Mesa llvmpipe (sans carte graphique, `SDL_VIDEODRIVER=offscreen`), les onglets Vestiaire, Route
des étoiles, Musiques et Galerie de **Collection** font grossir la mémoire du pilote de plusieurs Mo par image
(2 Go en 600 images, dans `SDL_RenderPresent`, avant comme après 2.143.1) ; pas avec le rendu logiciel : à mesurer
sous Windows avant d'en conclure quoi que ce soit.

Les tests : `build/bin/cosmic_tests "memory budget"` (`tests/test_memory_budget.cpp`).

## Les symboles

Une pile n'est utile que si elle nomme les fonctions.

* **Windows** : la version Release est compilée avec les informations de débogage (`/Z7`) et liée en
  `/DEBUG:FULL /OPT:REF /OPT:ICF` : l'exécutable reste aussi rapide, et **`CosmicPlatformer.pdb` est installé à côté
  de `CosmicPlatformer.exe`** par l'installateur. dbghelp lit alors chaque adresse comme « fonction + décalage
  (fichier:ligne) », avec son module et son décalage dans le module (`CosmicPlatformer.exe+0x…`). Le PDB pèse
  plusieurs dizaines de Mo, mais se compresse bien dans l'installateur.
* **Linux** : l'exécutable est lié avec `-rdynamic`, ses fonctions ont donc un nom pour `backtrace()` et `dladdr`.
  Chaque adresse garde son module et son décalage, que `addr2line -f -C -e CosmicPlatformer 0x…` lit avec la ligne.
  Le build-id du rapport désigne le binaire exact.
* Sans symboles, une adresse garde toujours son module et son décalage (RVA), et le rapport donne l'identité du
  binaire : on la relit plus tard avec le bon PDB ou le bon exécutable (la fin de la version lisible le rappelle).

## Une erreur dans une tâche de fond

Le travail du jeu hors du fil principal (tracé de la progression d'un niveau, parcours d'une course, replays,
images, fichiers…) démarre par `COSMIC_ASYNC(…)` au lieu de `std::async` (`engine/core/Tasks.h`). Le résultat est le
même (`std::future`), mais une exception qui sort de la tâche est notée avant d'atteindre le `future` : quelle tâche
(le fichier et la ligne qui l'ont lancée), sur quel fil, son type, son message et **là où elle a été lancée** (la
pile au moment du `throw` : sous Windows par un gestionnaire d'exceptions vectorisé, sous Linux par la fonction de
lancement elle-même). Elle va dans le fil des événements, le journal et le marqueur de la session : un plantage qui
suit nomme la tâche, pas seulement le fil principal qui a appelé `get()`.

Là où le jeu peut s'en passer, le résultat se prend par `takeIfReady(future, "Parcours du niveau")` (chaque image,
sans attendre) ou `takeWaiting` (`engine/core/WorkerResult.h`, 2.132), ou par `task::take(future, …)` qui attend :
une exception ne remonte jamais au fil principal. Elle est notée (`noteWorkerFailure` : le journal, « Échec en
arrière-plan : Parcours du niveau (bad allocation) » dans le fil des événements) et écrite dans un **rapport de
plantage « rattrapé »** (« Erreur rattrapée dans une tâche de fond · std::bad_alloc : bad allocation · tâche
GameScene.cpp:156 », avec la pile du `throw` quand `COSMIC_ASYNC` l'a lancée) ; **le jeu continue** sans ce
résultat (au plus 5 de ces rapports par session).

## Écrans sans à-coup

Depuis la 2.143, les écrans de menu ne figent plus une image pour lire ou préparer ce qu'ils montrent (mesuré par les
rapports sur un PC à carte graphique intégrée et peu de mémoire) :

* **Textes** (`engine/rendering/Text.cpp`) : `measureWrapped` ne fabrique plus la texture d'un texte pour le mesurer.
  Il prend la taille que SDL_ttf calcule avec le même découpage en lignes que le dessin (`TTF_GetStringSizeWrapped`),
  exactement celle de la texture que `drawWrapped` fabriquera, et la garde. Une longue liste (**NOTIFICATIONS**)
  mesure toutes ses cartes à chaque image pour le prix d'une recherche ; seules les cartes visibles sont dessinées.
  Les textures des textes restent **60 s** après leur dernier dessin, quel que soit le nombre d'images par seconde
  (180 images, l'ancienne règle, ne faisaient que 0,7 s à 250 images par seconde), et pèsent **48 Mo** au plus : au-delà,
  les moins récemment dessinées partent les premières.
* **CLASSEMENTS** : les deux images de la Terre sont décodées par une tâche de fond (le globe montre une sphère unie le
  temps de quelques images), comme les décors des planètes derrière lui et au menu principal. L'aperçu d'un niveau
  (`LevelThumbnails`, `ui/screens/Thumbnail.h`) est lu par une tâche de fond, dessiné au plus un par image, puis
  gardé dans `<dossier utilisateur>/cache/thumbnails` (nommé d'après le contenu du niveau et la version de l'image, `kPictureKind`,
  jamais d'après celle du jeu : une mise à jour ne fait pas redessiner tous les aperçus) : la fois suivante, il est
  seulement relu. Le badge **EXTRÊME** vient du catalogue du contenu (`LevelEntry::extreme`), sans
  relire tout le niveau.
* **Coopération** : le salon lit à l'avance, par une tâche de fond, le niveau choisi (`game/levels/LevelPreload.h`) ;
  la partie le reprend s'il est toujours le contenu de son fichier (même fichier, même taille, même date
  d'écriture), sinon elle lit le fichier comme avant. Le même fichier donne le même niveau : la simulation ne change
  pas, et le départ d'une partie en ligne se synchronise comme avant.
* **Raids** : les branches des raids sont lues par une tâche de fond quelques secondes après le démarrage
  (`raid::Branch::warmUp`) ; **ADMINISTRATION** et l'invitation à un test de raid les trouvent prêtes. Un écran qui
  les demande pendant la lecture attend qu'elle finisse : jamais de liste à moitié lue.

Les tests : `build/bin/cosmic_tests "screen loading"` (`tests/test_screen_loading.cpp`).

### Entrer dans un raid

« Simuler un raid complet » construisait les mondes des sept groupes dans l'image qui ouvrait l'écran (421 ms mesurées
sur un portable). Depuis 2.143.1, un fil les construit derrière la carte d'attente (« Préparation des mondes du
raid… », « Quitter le test » reste possible) ; la simulation est la même, construite de la même façon, et son premier
pas vient quand elle est prête. Un test relayé (son lien l'attend) et les vérifications automatiques la construisent
comme avant. Les images de la zone montrée sont préchargées et épinglées (voir « Mémoire et chargements »).

### Écritures sans à-coup

Un rapport montrait **ADMINISTRATION** figée 1,7 s par l'écriture d'une réponse du serveur, et 156 écritures de
fichiers par le fil principal (120 à 185 ms chacune sur un PC dont l'antivirus lit chaque fichier écrit). Depuis
2.143.1 :

* **Les réponses gardées** de Cosmic Online (`game/online/OnlineCache.cpp`) sont écrites par un fil à elles, dans
  l'ordre, le dossier élagué de temps en temps ; elles restent en mémoire (24 Mo au plus) et se relisent comme avant.
* **Les sauvegardes** (`SaveFile` : paramètres, progression, records, statistiques…), les succès, la collection et les
  petits fichiers de Cosmic Online sont écrits par un fil d'écriture (`FileUtil::writeTextAtomicSoon`), toujours par un
  fichier temporaire puis un renommage. Le dernier contenu demandé pour un fichier gagne ; un fichier qui attend son
  écriture se relit tel quel (`readText`, `loadJson`, `exists`) ; tout est écrit avant que le jeu se ferme.
  Les vérifications automatiques et les tests écrivent tout de suite.
* **ADMINISTRATION** dit en bas de l'écran ce qui attend encore (« Enregistrement sur le disque : 3 fichiers en
  attente »).
* **Le JSON des réponses** est lu par le fil du réseau ; le fil principal n'en prend que les parties.
* **Collection › Galerie** : « Enregistrer en image (PNG) » lit, empile et écrit les calques par une tâche de fond
  (« Enregistrement de l'image… » sur le bouton).

Les tests : `build/bin/cosmic_tests "main thread writes"` (`tests/test_main_thread_writes.cpp`).

### Le HUD d'un raid (2.145)

Un rapport (2.143.0, portable à carte graphique intégrée, plein écran 1920 × 1080, surtout en raid) donnait à « Rendu :
interface du niveau » 1,18 ms par image en moyenne, 15,5 ms au pire. Ce qui se refaisait à chaque image :

* **Où est chaque fichier** (`ResourceManager::resolve`) : chaque icône du HUD, à chaque image, demandait au système de
  fichiers où était son fichier (une ou deux requêtes chacune, lentes sous Windows avec un antivirus) : 19 par image en
  raid, 26 au menu principal. Le chemin trouvé est gardé 1 s pour les dossiers montés (`kResolveKeepNs`) ; un fichier
  absent est toujours cherché à nouveau (un téléchargement, une image du Studio se voient tout de suite) ; rien n'est
  gardé pour un monde construit dans une arène (la recherche de la machine). Une texture déjà faite est retrouvée sans
  construire son chemin.
* **La taille d'un texte** (`TextRenderer::measure`) : un texte ajusté à sa place (`fitFont`, `elide`, les lignes d'un
  panneau) était mesuré par SDL_ttf plusieurs fois par image. Sa taille est gardée comme celle des textes à la ligne
  (60 s après sa dernière mesure, 16 384 tailles au plus). La clé d'un texte s'écrit dans un tampon gardé : plus
  d'allocation par texte dessiné.
* Les panneaux du raid (groupe, minicarte, objectifs, discussion) ont leur ligne, « Rendu : interface du raid » ; ils
  n'étaient comptés nulle part.

Mesuré sans écran (rendu logiciel, `--raid-test forgeron:1:8`, valgrind), le HUD du niveau et du raid d'une image
ordinaire : **3,09 → 2,56 millions d'instructions (− 17 %)**, et **1,42 → 0,88 million (− 38 %)** hors du tracé des
formes par SDL (propre au rendu logiciel) ; les mesures de SDL_ttf (0,49 million par image) disparaissent ; les requêtes
au système de fichiers passent de 19 par image à une par fichier et par seconde (11 525 → 506 sur 600 images, démarrage
compris). La première image du HUD : 145 → 121 millions. Le gain sous Windows (requêtes de fichiers bien plus chères,
pilote Direct3D) ne se mesure que par les rapports.

### Les images d'une histoire gardées (2.229)

Un rapport de la 2.226.0 (portable i5-1235U, carte graphique intégrée, 7,8 Go dont 356 Mo libres, 95 % occupés) :
55 images/s en moyenne, 250 saccades, 36 arrêts, presque tous pendant **250 s de bande-annonce** en boucle sur le menu
principal (BossStoryScene, mode attente). « Envoi d'une texture préchargée » : 21 197 envois, 65 s en tout, jusqu'à
1,26 s pour un seul, et des dizaines de milliers de défauts de page dans chaque saccade ; au journal, « Images rendues à
la mémoire (non dessinées depuis 15 s) » toutes les deux secondes et 500 Mo de pixels décodés en attente d'envoi.

La cause : une histoire (bande-annonce, histoire d'un giga-boss, film) charge toutes ses images à son début pour n'en
lire aucune pendant qu'elle joue. Mais au-delà de 256 Mo d'images (la bande-annonce, ses versions ×2 et le décor du
menu derrière elle), une image non dessinée depuis 15 s rend ses pixels (« Mémoire et chargements ») : un tour de
bande-annonce dure bien plus que 15 s, si bien qu'à chaque tour presque toutes ses images étaient relues, décodées et
renvoyées à la carte graphique, sur un PC dont la mémoire était déjà rendue au disque.

Depuis 2.229, une histoire **épingle ses images** tant qu'elle est montrée (`ResourceManager::pinTexture`, qui dit
maintenant s'il a épinglé, et `unpinTexture`) : peintures, calques, planches des sprites et planche du boss de la carte
de titre. Elle ne retire en partant que les épingles qu'elle a posées : celles de l'écran du dessous (la zone d'un raid)
restent. Mesuré (test « trailer: its images stay while it loops », la vraie bande-annonce sur le vrai menu, la règle
des 15 s appliquée chaque seconde) : sur deux tours, **84 images rendues puis relues avant, 0 après**.

### « Activées », sur un PC à court de mémoire (2.237)

Rapports 2.235.0 (Intel UHD, 7,8 Go dont 93 % déjà pris dans le menu) : « Textures haute résolution » sur **Activées**,
1 060 Mo d'images ×2 / ×4 tenues dans L'Outremonde (le budget d'Auto : 384 Mo), 52 Mo libres — le joueur y voyait
7 images/s. Une carte intégrée prend sa mémoire dans celle du PC : au-delà, Windows pagine. Depuis 2.237, tant que le PC
est à court de mémoire (`Application` : 85 % pris ou moins de 1,5 Go libres ; il n'en sort qu'à 75 % et 3 Go, pour ne
pas aller et venir), « Activées » tient le budget d'Auto (`ResourceManager::setShortOfMemory`) : les images au-delà sont
relues à ×1 par un ouvrier, les plus grosses d'abord, et les nouvelles décidées comme en Auto. Paramètres › Graphismes
le dit sous l'option ; les rapports ont `hires_guard` = 1. Auto et Désactivées ne changent pas. Vérifié par
`tests/test_asset_hires.cpp` (« « Activées » keeps to Auto's budget… »).

### Les envois à la carte graphique (2.238)

Rapports 2.236.1 et 2.237.0 (Intel UHD, 7,8 Go de mémoire) : dans L'Outremonde, le jeu engageait 3,3 à 3,9 Go
alors que le tas, les textures et les sons n'en expliquaient que 600 Mo (`mem_other_mb` 2 873). Le PC, plein à 92 %,
paginait : 8 à 20 images/s pendant des minutes, et même 20 images/s dans le menu principal, où « Affichage à l'écran »
prenait 50 ms par image pour un rendu de 0,5 ms. Quand ces 3 Go sont partis (le pilote les a rendus, 20 s après la
sortie du jeu), le menu est revenu aussitôt à 60 images/s. Les deux rapports montraient la même image, vers 85 s, dans
la pause : « Rendu : terrain », 2,2 s et 782 000 défauts de page, soit environ 3 Go touchés d'un coup. Le blocage du
rapport 2.235.0 avait d'ailleurs sa pile dans `igd10um64xe.DLL` sous `TerrainRenderer::renderStill`.

La cause est la façon dont SDL envoie les dessins en Direct3D 11 (`SDL_render_d3d11.c`, `D3D11_UpdateVertexBuffer`) :
- SDL a 8 tampons de sommets, utilisés tour à tour. Chacun prend la taille du plus long envoi qu'il a reçu, et ne
  rapetisse jamais.
- Chaque envoi est écrit en mode « discard ». Tant que la carte lit encore les envois précédents de l'image, le pilote
  donne donc un tampon neuf, de toute la taille du tampon, même pour un envoi minuscule.
- L'image de la carte de la pause (`GameScene::renderMapView`) dessine tout le monde exploré. Ses objets partaient en
  envois de plusieurs Mo, puis le terrain en un envoi par morceau (le `SDL_FlushRenderer` de 2.193 dans
  `renderStill`, contre la file de SDL qui ne rend jamais sa mémoire) : des milliers de petits envois, chacun dans un
  tampon de plusieurs Mo.

Depuis 2.238, `Renderer` compte ce qu'il met dans la file et l'envoie au plus tous les `Renderer::kMaxBatchVertices`
sommets (12 288 : 2 048 images, 384 Ko). Les tampons de SDL ne dépassent donc plus 384 Ko. Le pilote ne prend plus que
le volume réellement dessiné, et la file de SDL reste petite elle aussi : l'envoi par morceau de `renderStill` est
retiré. Les changements de cible passent par `Renderer::setTarget` ou `setTargetRaw`, pour que le compte reparte de
zéro là où SDL envoie lui-même.

Mesure sur le monde livré, entièrement exploré (`COSMIC_OM_BANC=data/outremonde/outremonde.json cosmic_tests "outremonde
banc carte"`), avec le modèle des 8 tampons de SDL :

| image de la carte | envois | plus long envoi | pris au pilote pour l'image | pour l'image de jeu suivante |
|---|---|---|---|---|
| avant (2.237) | 8 888 | 7,2 Mo | 2 282 Mo | 19 Mo |
| après (2.238) | 412 | 384 Ko | 154 Mo (le volume dessiné) | 7,5 Mo |

Les pixels sont les mêmes : `tests/test_memory_budget.cpp` (« what is drawn goes to the graphics card in queues of at
most 2 048 images ») compare l'image avec et sans la borne, et vérifie qu'aucun envoi ne la dépasse. Les 154 Mo restants
sont le volume réel de l'image : environ 840 000 images de terrain et d'objets pour un monde entier.

### Le rapport écrit pendant la partie (2.237)

Rapport 2.236.1 (L'Outremonde, 25 min) : des minutes entières entre 15 et 35 images/s, écrit seulement parce que le
joueur l'a demandé ; le rapport « lenteur » n'était écrit qu'à une fin normale (`diag::finish`, « session_end ») : un jeu
tué ou planté pendant qu'il rame n'en laissait aucun. Depuis 2.237, le moniteur compte les secondes de suite à moins de
`perf::kLowFps` (20) images (`Monitor::lowSeconds` ; remis à zéro par une seconde plus rapide, une pause ou la fenêtre
réduite) ; à `perf::kLowFpsSeconds` (30), `diag::checkSustainedSlow` (à chaque image, après le tic) prend l'instantané et
le fil de la sonde (`SystemProbe::post`) bâtit et écrit le rapport : déclencheur `low_fps`, « écrit pendant la partie
(images/s très basses) » dans ADMINISTRATION › Rapports. Trois au plus par session, à 10 min d'écart au moins ; seulement
avec « Surveillance des performances ». Vérifié par `tests/test_perf.cpp` (« half a minute under 20 images/s writes a
« lenteur » report during the game ») : 36 s à 6,7 images/s comptent 33 secondes lentes, une seconde à 60 remet à zéro ;
un rapport écrit, et aucun second dans la demi-minute qui suit.

### Le pas de simulation de L'Outremonde (2.237)

Rapport 2.236.1 (i5-1235U, Intel UHD) : dans L'Outremonde, la phase « Simulation (120 Hz) » prenait 35 à 90 ms par
image, avec peu de défauts de page (du calcul, pas de la mémoire) : 25 à 35 images/s en jeu, 60 dès le retour au menu.
Le banc (`COSMIC_OM_BANC=data/outremonde/outremonde.json`, `tests/test_outremonde_charge.cpp` ; 582 salles,
36 649 entités, 4 934 créatures toutes zones éveillées) le reproduit : **11,7 ms par pas** tout éveillé, plus que le
temps réel (8,33 ms à 120 Hz). Profil (30 échantillons `gdb` pendant le pas) : `GameWorld::carryBodies` 8/30 — pour
**chaque** plateforme mobile, **toutes** les créatures testées — et `EnemySpawnEntity::fixedUpdate` 4/30, qui relisait sa
propriété « boss » dans le JSON de l'objet à chaque pas. Depuis 2.237, `carryBodies` choisit une fois par pas les
créatures éveillées qu'une plateforme peut atteindre (cases de 256 px autour du dessus des plateformes, grandies de la
somme de leurs pas) et garde la même boucle, dans le même ordre, sur elles seules ; « boss » est lu une fois. Mesure,
même banc : **début de visite 3,0 → 2,05 ms, tout éveillé 11,7 → 6,8 ms** (pire 17,3 → 11,1 ms). Rien du jeu ne change :
empreintes de `tests/test_determinism.cpp` identiques, et celles du monde livré (`golden digests`) identiques avec et
sans ce changement.

### Les écritures du démarrage (2.237)

Le même rapport 2.234.0 : « Arrêt : 746 ms · Écriture d'un fichier » sur l'écran de démarrage. Mesuré ici (`strace` des
ouvertures en écriture du fil principal, deuxième lancement d'un même dossier) : à chaque démarrage, le fil principal
réécrivait les réponses de Cosmic Online (`online/campaign/unlocks.json`, `online/outremonde_prices.json`,
`_forces`, `_creatures`, `_formes`), `saves/news.json` et les index des révisions (`online/campaign/index.json`,
`online/enemies/index.json`) — un antivirus qui lit chaque fichier écrit en fait un arrêt. Depuis 2.237 elles passent
par l'écriture en arrière-plan (`FileUtil::saveJsonSoon`, `writeTextAtomicSoon`), relues aussitôt comme les sauvegardes.
Les défis du jour (`saves/challenges/daily-…json`, six au premier lancement de chaque jour) aussi. Mesure (`strace`,
jeu fenêtré) : deuxième lancement, 7 fichiers écrits par le fil principal avant, 0 après ; premier lancement d'un dossier
neuf, 18 avant, 5 après (ceux d'une installation neuve, une seule fois). Vérifié par `tests/test_main_thread_writes.cpp` (« the files Cosmic Online gives back at each start… »).

### La fenêtre réduite hors des mesures (2.236.1)

Rapport « slow » 2.234.0 : « 32 images/s en moyenne » sur NotificationsScene, la phase la plus lourde étant « Attente
de la limite d'images ». La fenêtre était réduite : le jeu se limite alors exprès à `kFpsBackground` (30 images/s,
`Application::paceFrame`), et le sommeil du système dépasse parfois (50 à 110 ms) — de fausses saccades, et une moyenne
qui ne disait rien de ce qu'on voit. Depuis 2.236.1, ces images restent hors des mesures, comme une pause (`Monitor::setHidden`) :
le rapport les compte à part (`hidden_frames`, `hidden_s`, « N min fenêtre réduite, hors des mesures ») et deux lignes des
événements disent quand la fenêtre a été réduite et rétablie. `tests/test_perf.cpp` (« a minimised window's frames ») :
10 min réduite à 30 images/s, la moyenne reste à 62,5 et aucune saccade n'est comptée.

### La carte de la pause (2.236.1)

Rapport 2.235.0 (Intel UHD, 7,8 Go de mémoire, textures haute résolution activées) : dans L'Outremonde, l'onglet
« Carte » de la pause bloquait le jeu 7 à 12 s. La carte dessine le vrai niveau, en petit, dans une image gardée
(`GameScene::renderMapView`) : chaque ennemi de ce qui a été exploré y passe, et chaque planche que le jeu n'avait pas
encore lue l'était… à sa propre échelle ×4 (`sprites/enemies/aieule_racine.png` : 168 Mo, pour un dessin de quelques
pixels). Les textures sont passées de 502 Mo à 1 078 Mo, sur un PC qui n'avait plus que 52 Mo libres : le pilote
graphique attendait la mémoire paginée (pile du blocage : `igd10um64xe.DLL` sous `TerrainRenderer::renderStill`, puis
sous le `Present`).

Depuis 2.236.1, l'image de la carte est un « dessin en petit » (`ResourceManager::beginSmallDraw` / `endSmallDraw`) : une
image lue pour elle l'est à ×1 (16 fois moins de mémoire pour un fichier ×4, hors du budget Auto), et rendue
(`releaseSmall`) quand la pause se ferme ; celles que le jeu tenait déjà restent telles qu'elles sont. La partie reprise,
le jeu relit à son échelle ce qu'il dessine de nouveau. Vérifié par `tests/test_asset_hires.cpp` (« an image read for
the pause map… ») : 5 120 octets au lieu de 81 920, rendue ensuite, en lecture directe et par le préchargement.

### La carte graphique réinitialisée (2.230)

Un rapport de plantage de la 2.228.0 (le même portable, carte graphique intégrée Intel UHD, Direct3D 11) : en pause dans
L'Outremonde, avec 539 Mo d'images ×2 / ×4 sur une carte qui prend sa mémoire dans celle du PC, deux arrêts de 0,4 et
3,2 s dans « Rendu : terrain », puis au journal « Texture update failed … Texture is not currently available », puis un
accès à l'adresse 0x18 dans SDL, depuis `LightMap::apply` (« Rendu : lumières »).

La cause : la carte graphique a cessé de répondre (le pilote l'a relancée ; Direct3D le dit à la présentation d'une image,
DXGI_ERROR_DEVICE_REMOVED). SDL refait alors son lien avec la carte, mais toutes les textures faites avant restent vides
(Direct3D 11 libère leurs données) et SDL l'annonce par SDL_EVENT_RENDER_DEVICE_RESET. Le jeu ne refaisait que son
terrain et l'image de la carte : la cible de la carte des lumières, gardée d'une image à l'autre, était remise à SDL, et
`SDL_SetRenderTarget` lit les données d'une texture vide sans les vérifier (un pointeur nul).

La correction : à cet événement (Application, quel que soit l'écran), toute texture faite avant est « morte »
(`Texture::stale()`, un numéro de génération de la carte) et n'est plus jamais remise à SDL. Une image du jeu rend ses
pixels et les relit de son fichier à son prochain dessin ; un texte, un morceau de terrain, la lueur des lumières et les
cibles gardées (lumières, histoires, transitions, styles, carte, raid, éditeur du HUD) sont refaits ; `Renderer::setTarget`
refuse une cible morte. Mesuré (tests/test_memory_budget.cpp, la réinitialisation simulée) : la cible faite avant est
refusée, l'image, le texte, la lueur et le terrain sont refaits, le terrain aux mêmes pixels qu'avant.

### Le menu principal (2.145)

Le même rapport donnait à « Menu principal : boutons » 37,5 et 51,6 ms à ses premières images, et 46,1 ms au retour
d'une partie. Sa première image fabriquait d'un coup tous ses textes (41 textures), ouvrait seize tailles de police en
relisant leur fichier et lisait dans ce fichier chaque caractère nouveau ; au retour, les textes, plus dessinés depuis
plus de 60 s, étaient tous refaits dans la même image.

* **Les polices** sont lues une fois en mémoire (quelques centaines de Ko, `Text.cpp`) : une taille ou un caractère
  nouveau ne lit plus le disque.
* **Un texte entièrement transparent** (une plaque avant qu'elle n'apparaisse) est seulement mesuré : sa texture est
  faite quand il se montre. L'apparition échelonnée des plaques et des losanges répartit ce travail sur les images de
  l'animation : 28 textures à la première image au lieu de 41.
* **Les textes du menu** sont gardés 30 min après leur dernier dessin (`TextRenderer::KeepScope` ; 60 s pour les
  autres écrans, et la limite de 48 Mo vaut toujours) : au retour d'une partie, ils sont prêts.
* Ses icônes et ses images ne demandent plus où sont leurs fichiers à chaque image (voir le HUD d'un raid).

Mesuré sans écran (valgrind), la première image des boutons hors de l'aperçu de la planète (que seul le mode sans
écran décode sur-le-champ) : **14,1 → 10,3 millions d'instructions (− 27 %)** ; une image ordinaire : 0,97 → 0,89.

Les tests : `build/bin/cosmic_tests "screen loading"`, `"memory budget"`, `"perf monitor"`.

### « Rendu » en détail

Les rapports nomment les parties d'une image : « Rendu : décor de fond », « Rendu : terrain », « Rendu : objets du
niveau », « Rendu : personnages et tirs », « Rendu : lumières », « Rendu : interface du niveau », « Rendu : interface
du raid » (2.145 : les panneaux d'un raid, groupe, minicarte, objectifs, discussion), « Rendu d'un texte »,
« Ouverture d'une police », « Lecture des boîtes visibles d'une planche », « En ligne : lecture d'une réponse »,
« Menu principal : décor animé », « Menu principal : boutons ». L'affichage à l'écran (`SDL_RenderPresent`) a sa
propre phase.

Depuis 2.145 :

* **« Rendu : partie non détaillée »** est une ligne des actions comme les autres (nombre, total, pire) : ce que
  « Rendu » a pris sans qu'aucune de ses parties ne le mesure. Elle dit d'un coup d'œil si une saccade du rendu vient
  d'une partie nommée ou d'ailleurs (ses images lentes ne s'ajoutent pas aux actions lentes : sur une carte graphique
  faible, elles le seraient toutes ; une saccade la nomme).
* **« Rendu : envoi à la carte graphique »** : à la fin du rendu, les commandes de l'image sont données au pilote
  (`SDL_FlushRenderer`), dans le rendu. « Affichage à l'écran » n'est plus que l'**attente** de la carte graphique
  (le travail des images précédentes) et de l'écran (synchronisation verticale) : une carte graphique intégrée à la
  peine se voit là, et non plus mêlée au travail du processeur.

**Plein écran sur un écran 4K** : le plein écran du jeu est une fenêtre sans bord à la définition du bureau, en pixels
réels (SDL3 déclare le jeu « per-monitor v2 » sous Windows) ; la taille de fenêtre des paramètres ne sert qu'en
fenêtre. Dans un rapport, `window=` (clé `settings`) est la taille **réellement dessinée** : `fullscreen=1
window=1920x1080` veut dire que le bureau de cet écran était en 1920 × 1080, et que l'écran agrandissait lui-même
l'image. Un bureau en 3840 × 2160 (à 200 %) fait dessiner 8,3 millions de pixels par image, quatre fois plus, avec
l'interface à l'échelle 2 : le même aspect, quatre fois le remplissage pour une carte graphique intégrée. La clé
`screen` des rapports (bureau, échelle, pixels de la fenêtre) le dit maintenant.

### La relance d'une visite de L'Outremonde, monde par monde (mesure du 23 décembre 2026)

Dans L'Outremonde, tomber, utiliser une Pierre de retour ou voyager de balise en balise
(`docs/OUTREMONDE_VOYAGE.md`) **refait le monde en entier** depuis la sauvegarde
(`GameScene::restart`, action « Changement d'écran » puis « Chargement du niveau »). Sa durée a été mesurée avant
d'écrire le voyage, sur le monde livré et sur deux mondes d'essai fabriqués par une copie du générateur
(`tools/levelgen/outremonde.py`, grille agrandie ; aucun n'est dans le dépôt) : moteur Release, jeu sans fenêtre
(`SDL_VIDEODRIVER=offscreen`, rendu logiciel, 1920 × 1080), dans le conteneur Linux de la session de développement. Les valeurs sont des
ordres de grandeur : un PC de joueur a une vraie carte graphique, mais souvent un processeur plus lent.

| Monde | Salles | Objets | Fichier | L'image de la relance, **avant** | dont `formesEarned` | L'image de la relance, **après** |
|---|---|---|---|---|---|---|
| livré (2.197) | 65 | 3 445 | 0,8 Mo | 93 à 107 ms (une image ordinaire : 45 à 50 ms) | non isolé | 85 à 97 ms |
| essai | 965 | 56 815 | 13,8 Mo | **2,1 à 3,2 s** | 1,6 à 2,4 s | **0,58 à 0,73 s** |
| essai | 4 200 | 249 935 | 60,8 Mo | **41 à 49 s** | 43 à 46 s | **2,8 à 3,6 s** |

« Avant » : l'arbre de la 2.197 avec le voyage. « Après » : le même, une fois fusionné le socle du lot « grand monde »,
qui lit le tableau des salles en place (voir ci-dessous). Dix relances par monde et par colonne (sauvegarde neuve, puis
toutes salles visitées : même durée).

| Monde | Lire le fichier du monde (JSON seul / niveau entier) | Mémoire au pic du banc | Écrire `outremonde.json` (tout visité) | Sa taille | Le relire |
|---|---|---|---|---|---|
| 65 salles | 12 ms / 17 à 25 ms | 255 Mo | moins de 1 ms | 0,02 Mo | 1 ms |
| 965 salles | 125 ms / 335 à 470 ms | 682 Mo (901 Mo avant) | 5 à 6 ms | 0,32 Mo | 6 à 9 ms |
| 4 200 salles | 0,7 s / 1,5 à 1,8 s | 2 145 Mo | 26 à 37 ms | 1,5 Mo | 46 à 68 ms |

La sauvegarde mesurée est celle d'une partie qui a tout visité : toutes les salles, un objet du monde sur trois « pris »
(plus qu'un monde n'en garde vraiment), une balise par salle, toute la carte vue. La mémoire est celle du processus
entier du banc (deux entrées et dix relances, sans carte graphique : les textures sont en mémoire vive).

Ce que la mesure dit :

* **Le critère de 2 s à 965 salles n'était pas tenu avant la correction** (2,1 à 3,2 s), **et l'est après** (0,58 à
  0,73 s), à cause d'une fonction étrangère au voyage. À 4 200 salles la relance reste au-dessus (2,8 à 3,6 s) : le
  voyage se livre pour le monde actuel, où il coûte ce que coûte une Pierre de retour (une image d'un dixième de
  seconde sous le fondu), et **la relance à 4 200 salles reste à accélérer avant le grand monde**.
* **Avant, presque tout le temps venait d'une seule fonction** : `outremonde::formesEarned`
  (`game/outremonde/FormesMonde.cpp`), appelée à chaque départ de visite, demandait pour chaque salle `formeOfRoom`
  (`game/outremonde/Formes.cpp`), qui **recopiait tout le tableau des salles** du monde avant d'y chercher la sienne
  (`jfield` rend une copie). Le coût croissait comme le carré du nombre de salles : invisible à 65 salles, 2 s à 965,
  43 s à 4 200. Le lot « grand monde » lit maintenant ce tableau en place.
* **Le reste croît comme le monde** : à 4 200 salles, « Chargement du niveau » prend 2,0 à 2,6 s, dont la construction
  du monde (`GameWorld::load`, 1,0 à 1,3 s mesurés avant la correction), la copie du niveau tel que bâti
  (`level_ = *opt_.level`, 60 à 80 ms), `outremondePrepare` (75 à 100 ms) et la fin de `GameScene::onEnter` (HUD,
  parcours : 180 ms). Le fichier du monde n'est pas relu à une relance (le niveau bâti est gardé en mémoire) : ses
  1,5 à 1,8 s ne comptent qu'à l'entrée dans L'Outremonde.
* **La sauvegarde ne pèse rien** : 26 à 37 ms et 1,5 Mo à 4 200 salles, tout visité.
* **Deux limites arrêtent un grand monde avant la relance** : le moteur refuse un niveau de plus de 50 000 objets
  (« trop d'objets », `LevelData::fromJson`) — le monde de 965 salles en a 56 815, la limite a été levée le temps de
  la mesure, puis remise — ; et à 4 200 salles le terrain ne se cuit plus (« Terrain layer 'terrain' too large to
  bake », une erreur au journal à chaque relance). Le générateur, lui, refuse une région de plus de 150 salles qui
  n'a pas 18 types de salles (règles 5 et 6), ce qu'aucune région d'aujourd'hui n'a : la règle a été levée dans la
  copie, et rien d'autre.
* **Une image ordinaire** coûte, sans carte graphique, 45 à 50 ms à 65 salles, 67 à 73 ms à 965 et 118 à 167 ms à
  4 200 : le dessin et la simulation parcourent encore tout le monde (c'est le sujet du lot « grand monde »).
* Lire le réseau des balises (`Partie::lireReseau`, écrit pour le voyage) coûte 18 ms à 4 200 salles.

**Refaire la mesure.** Rien de cette mesure n'est dans le jeu : les chronomètres posés dans `GameScene` le temps de
la mesure ont été retirés, et les mondes d'essai ne sont pas dans le dépôt. Deux fichiers de `tools/perf` les refont
(le second n'est compilé que sur demande) :

```sh
# 1. Un monde d'essai hors du dépôt (965 salles : 30 s et 14 Mo ; 4 200 salles : 8 min et 61 Mo). La copie du générateur
#    n'écarte qu'une règle : celle qui refuse une région de plus de 150 salles sans 18 types de salles.
python3 tools/perf/outremonde_grand_monde.py . /tmp/monde965 965
# 2. Le banc, compilé dans cosmic_tests (pour un monde de plus de 50 000 objets, lever le temps de la mesure la limite
#    « trop d'objets » de game/levels/LevelData.cpp), puis lancé depuis le dossier du monde d'essai (il lit ses données : bin/..).
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCOSMIC_EXTRA_TESTS_DIR=$PWD/tools/perf && cmake --build build
mkdir -p /tmp/monde965/bin && cp build/bin/cosmic_tests /tmp/monde965/bin/
(cd /tmp/monde965 && SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy ./bin/cosmic_tests "lot0")
```

« lot0 relance » entre dans le monde, joue 30 images, relance cinq fois la visite (sauvegarde neuve, puis toutes salles
visitées) et écrit les actions du moniteur ; « lot0 sauvegarde » écrit et relit cinq fois la sauvegarde d'une partie qui
a tout visité. Les deux effacent `outremonde.json` du dossier du joueur : ne pas les lancer pendant qu'une autre suite
tourne, ni sur un dossier où l'on joue.

## Blocages

Un fil de surveillance regarde, quatre fois par seconde, quand le fil principal a commencé sa dernière image. Après
**5 s** sans nouvelle image, le jeu est bloqué. La surveillance écrit alors un rapport de blocage : où en était le
jeu (ses actions en cours, de l'extérieur vers l'intérieur, avec leur durée), l'écran, le niveau, les dernières
images et le fil des événements. Elle **n'arrête jamais le jeu**. Quand les images reviennent, le rapport devient
« Bloqué 7,3 s, puis le jeu a repris ». Une pause de tout le programme (ordinateur en veille, débogueur) n'est pas un
blocage : la surveillance qui se réveille très en retard recommence son compte. La surveillance ne tourne pas dans
les parties sans fenêtre, ni quand « Surveillance des performances » est désactivée (2.146.1).

## Plantages

Chaque session garde ouvert un **marqueur** dans `reports/` (`session_<pid>.marker`), verrouillé tant que le jeu
tourne. Il dit quel jeu tourne, et la surveillance y note ses rapports de blocage. En cas de plantage, le
gestionnaire écrit ce qu'il sait à la fin de ce fichier déjà ouvert, sans rien allouer :

* **Windows** : `SetUnhandledExceptionFilter`, avec l'exception, son module et son décalage, la pile d'appels (noms
  lus par dbghelp dans le PDB installé), les piles des autres fils et un **minidump** complet rangé à côté du rapport
  (voir « Ce qu'un rapport contient ») ; `_set_invalid_parameter_handler` et `_set_purecall_handler` pour les arrêts
  de la bibliothèque C, qu'aucun filtre d'exception ne voit. dbghelp n'est lié que sous Windows ;
* **Linux** : les signaux SIGSEGV, SIGBUS, SIGFPE, SIGILL et SIGABRT (pile lue par `backtrace()`, sur une pile de
  secours pour qu'un débordement de pile soit lui aussi rapporté ; le message d'un arrêt lu dans `__abort_msg` de la
  glibc), puis le signal suit son cours normal ;
* **partout** : `std::set_terminate`, pour une exception que personne n'a rattrapée (avec son type et son message).

Une fermeture normale efface le marqueur. Au lancement suivant, tout marqueur qu'aucun jeu en cours ne tient devient
un **rapport de plantage** : avec le plantage écrit dedans, ou « Le jeu s'est fermé de façon inattendue » quand rien
n'a pu l'être (fermé de force, coupure de courant), ou « Le jeu a été fermé pendant un blocage ». Le jeu le signale
alors par une notification (« Le jeu s'est fermé de façon inattendue la dernière fois. Un rapport a été enregistré
sur cet ordinateur (rien n'est envoyé). »). Un minidump peut contenir une partie de la mémoire du jeu : il reste sur
cet ordinateur, comme le reste.

## ADMINISTRATION › Rapports

Cet onglet est réservé aux administrateurs, comme toute l'ADMINISTRATION.

* **En haut** : « Générer un rapport de performance » (photographie du moniteur prise sur l'instant, fichier écrit
  en tâche de fond, puis sélectionné), « Ouvrir le dossier », « Actualiser », et les filtres « Tous · n »,
  « Performance · n », « Lenteur · n », « Blocage · n », « Plantage · n ».
* **À gauche, la liste** : du plus récent au plus ancien. Chaque ligne montre l'icône de la sorte
  (`ui/report_icons.png`), la sorte (« résolu » ou « non résolu » pour un blocage), la date à l'heure locale et le
  résumé. Les fichiers sont lus hors du fil principal, et seules les lignes visibles sont dessinées.
* **À droite, l'aperçu** du rapport choisi, avec « Supprimer » (après confirmation, le fichier et son minidump sont
  effacés) :
  * performance et lenteur : les chiffres clés (images/s en moyenne et du 1 % le plus lent, pire image, saccades,
    arrêts, durée), le **temps d'image au fil de la session** (moyenne et pire de chaque seconde), les phases de la
    boucle, le tableau des **actions les plus lentes** (nom, nombre, total, pire, avec le détail dans une
    info-bulle), les dernières saccades, le contexte et le fil des événements ;
  * blocage : son état, sa durée, le seuil, le moment de la session, où en était le jeu, les dernières images avant
    le blocage et le fil des événements ;
  * plantage : la cause, le code, l'adresse, l'accès (lecture, écriture, exécution), l'adresse visée, le type et le
    message de l'exception, la tâche d'où elle vient, les actions en cours, la **pile d'appels** (ou pourquoi il n'y
    en a pas) et le minidump (ou son erreur) ;
  * puis l'ordinateur et le fichier (nom, taille) ;
  * enfin, en **sections repliables** (titre et nombre de lignes ; A / Entrée ou un clic les ouvre et les ferme) : les
    registres, la pile du fil principal, les erreurs des tâches de fond, les autres fils, la mémoire et son
    historique, le contexte du jeu, les dernières lignes du journal, les dernières entrées, les modules chargés et la
    compilation. Seules les lignes visibles sont dessinées.
* **« Copier le rapport »** met dans le presse-papiers la version lisible du rapport (Markdown, dans la langue du jeu)
  suivie du JSON complet : de quoi le coller dans un message.
* **« Exporter »** écrit, à côté du rapport, un `.zip` du même nom avec le rapport JSON, sa version lisible (`.md`) et
  son minidump s'il en a un (en tâche de fond ; « Supprimer » l'efface avec le rapport).

### Courbe en direct

La première ligne de la liste, « Courbe en direct » (avec sa marque « EN DIRECT » qui bat au rythme des images),
montre dans l'aperçu les images de **cette session depuis le lancement**, lues dans l'historique du moniteur à chaque
image (rien n'est copié, sinon les colonnes visibles) :

* la courbe des images par seconde (ou du temps d'une image), la bande entre l'image la plus lente et la plus rapide
  de chaque colonne derrière elle, les **saccades** (ambre) et les **arrêts** (rouge) marqués en haut ;
* sous elle, la **vue d'ensemble** de toute la session, la partie montrée encadrée : un clic ou un glissement y mène ;
* la souris : la molette zoome autour du pointeur, un glissement fait défiler ; le clavier : ← → déplacent le
  curseur (la courbe défile à ses bords), + − zooment, Origine le lancement, Fin les dernières images ; la manette :
  la croix, les gâchettes ou le stick droit pour zoomer, LB / RB le lancement / les dernières images ;
* **« En direct »** suit les dernières images ; revenir en arrière arrête de suivre, revenir au bout reprend.

Chaque colonne donne toutes ses valeurs dans son info-bulle : quand, combien d'images, leur moyenne, la plus lente et
la plus rapide, les saccades avec l'action qui les a causées.

Tout se fait au clavier, à la manette et à la souris : ↑ ↓ dans la liste, puis l'aperçu qui défile en suivant le
curseur ; A / Entrée sur un bouton ; la molette fait défiler. Les textes sont mesurés et ajustés à leur place
(test « ADMINISTRATION > Rapports », 1280 × 720 et 1920 × 1080, français et anglais).

## Pour les développeurs

* Marquer une action coûteuse : `PERF_SCOPE("Chargement du niveau");` en tête du bloc. Le nom est une chaîne
  littérale en français, jamais construite à l'exécution, et reçoit sa traduction dans `data/i18n/en.json`
  (`python3 tools/i18n/extract.py --check`).
* Mesurer sans interface (2.145) : `--perf-report <fichier.json>` écrit à la fin de la partie le rapport du moniteur
  (images, phases, actions, saccades), par exemple `SDL_VIDEODRIVER=offscreen CosmicPlatformer --headless --raid-test
  forgeron:1:8 --frames 1200 --perf-report raid.json` : la moyenne et le pire de « Rendu : interface du niveau » et
  « Rendu : interface du raid » se comparent d'une version à l'autre (voir « Le HUD d'un raid »).
* Lancer une tâche de fond : `COSMIC_ASYNC([…] { … })` (jamais `std::async` directement), et lire son résultat par
  `takeIfReady(future, "Ce que la tâche prépare")` (`WorkerResult.h`) ou `task::take` là où le jeu peut s'en passer ;
  le libellé, littéral et en français, reçoit sa traduction.
* Tenir le contexte des rapports : `diag::setContext("clé", valeur)` (fil principal, clé littérale) ; les entrées
  d'une partie par `noteInputForReports` (`game/gameplay/InputReport.h`), au moment où la simulation les prend.
* Le code : `engine/core/FramePacer.h` (plafond), `Perf.h` (moniteur), `FrameHistory.h` (historique des images),
  `PerfReport.h` (rapports de performance et de blocage), `Reports.h` (fichiers, liste, nettoyage), `ReportExtras.h`
  (compilation, mémoire, contexte, version lisible, export, secrets), `StackTrace.h` (piles, symboles, modules, pile
  du fil principal), `SystemStats.h` (mémoire, processeur, carte graphique), `DiagState.h` (contexte, journal,
  entrées), `Tasks.h` (tâches de fond), `Watchdog.h` (surveillance), `CrashGuard.h` (marqueur et gestionnaires),
  `Diagnostics.h` (mise en route par `main.cpp`), `ui/widgets/FpsPill.h` (le compteur d'images),
  `ui/screens/AdminReports.h` et `AdminReportsLive.cpp` (l'onglet, la courbe). Les icônes sont générées par
  `tools/assetgen/environment/report_icons.py` (`--check`).
* Les tests : `build/bin/cosmic_tests "perf"`, `"reports"`, `"watchdog"`, `"crash reports"`, `"crash debug"`,
  `"frame history"`, `"frame rate"`, `"FPS display"`, `"ADMINISTRATION > Rapports"` (`tests/test_perf.cpp`,
  `tests/test_crash_debug.cpp`, `tests/test_fps_pill.cpp`), et `tests/test_determinism.cpp`, inchangé. Sous Linux,
  `"crash debug"` fait vraiment planter un processus enfant (pointeur nul, assertion ratée) et relit son rapport.

---

[← Retour à l'accueil (README)](../README.md)
