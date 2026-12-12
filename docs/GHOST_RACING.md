[← Retour à l'accueil (README)](../README.md)

# Ghost Racing, succès et mode concentré (2.18.0)

## Ghost Racing

Courir contre des **fantômes** : des courses déjà faites, rejouées en même temps que la
vôtre, sur le chronomètre du niveau.

### D'où viennent les fantômes

| Fantôme | Origine | Stockage |
|---|---|---|
| Mon meilleur temps | votre course la plus rapide sur **cette version** du niveau | `ghosts/local/<niveau>-<version>/pb.cprz` |
| Mon record précédent | le meilleur temps que le dernier a remplacé | `…/prev.cprz` |
| Ma dernière course | la dernière course terminée | `…/last.cprz` |
| Record mondial | 1re place du classement (officiel : Any%, classement « historique » ; niveau de joueur : version en cours) | `ghosts/cache/<record>.cprz` |
| Record d'un ami | classement des amis (officiel) ou amis présents au classement (niveau de joueur) | idem |
| Record du classement | autres records avec replay (officiel, 10 premiers) | idem |
| Replay choisi | « Importer un replay… » (fichier `.cprz`, vérifié puis copié) | `ghosts/files/` |
| TAS (machine) | la course de la machine de cette version (« TAS n°5 ») et chaque autre révision de son historique rejouée sur cet ordinateur (« TAS n°3 », [TAS.md](TAS.md#historique-des-tas)) ; jamais classée | `data/tas/`, `saves/tas_online/runs/`, `saves/tas_online/history/` |

Chaque replay garde à côté de lui une description `.json` (joueur, niveau, empreinte exacte
de la version, record, catégorie, durée, date, temps de passage, version du jeu, vérifié en
ligne ou non). Le replay lui-même n'est jamais modifié.

Les replays téléchargés sont gardés dans un **cache** (64 Mo par défaut, réglable dans
`saves/settings.json` → `ghosts.cacheMB`) ; les plus anciens partent en premier.

### Ce qu'est un fantôme (et ce qu'il n'est pas)

* Un fantôme montre la **trajectoire enregistrée** de la course (position des pieds,
  orientation, état d'animation, planeur, bouclier, 30 fois par seconde, interpolée entre
  deux échantillons). Ce n'est **pas** une re-simulation : le monde n'est pas rejoué pour lui.
* Il est **purement visuel** : aucune collision, aucun projectile, aucun ennemi, aucun
  mécanisme, aucun point de sauvegarde. Il n'entre jamais dans la simulation : une partie
  avec ou sans fantôme donne exactement la même simulation et le même replay.
* Un fantôme n'est **jamais une preuve** : seules les vérifications du serveur (inchangées)
  décident des records en ligne. Un fantôme « vérifié en ligne » vient d'un record que le
  serveur a vérifié ; un fantôme « local » n'a été vérifié par personne.

### Écarts

* **En direct** : le temps qu'il vous a fallu pour atteindre le point le plus avancé de la
  route du niveau (la même que celle de la barre de progression) moins le temps qu'il a
  fallu au fantôme pour le même point. « +2,450 s » : retard ; « -1,230 s » : avance ;
  « 0,000 s » : égalité. Entre deux points de sauvegarde, c'est une estimation (la route est
  une ligne, le joueur peut passer ailleurs).
* **Aux points de sauvegarde** : exact. Depuis la 2.18, chaque replay contient l'événement
  `Split` (temps de passage à la milliseconde) ; pour un replay plus ancien, le temps de
  passage est lu sur l'échantillon (environ 1/30 s près) et marqué comme approximatif.
  Les points de sauvegarde sont appariés **par position** (un point sauté ou repris ne décale
  pas la comparaison).
* Les écarts se comparent **à la milliseconde** : une égalité reste une égalité.
* **Segments** : la durée entre deux points (pas le temps cumulé) ; un segment plus court que
  votre meilleur est en **or**. L'écran « Segments » de fin de course sépare toujours les
  durées et les temps cumulés.

### Versions du niveau

Un fantôme est lié à l'**empreinte exacte** de la version du niveau sur laquelle il a été
fait. Un fantôme d'une autre version (niveau modifié après publication, règles du jeu
changées) reste utilisable mais est affiché « **autre version : comparaison non officielle** »
et n'est jamais compté comme une victoire dans les succès.

### Vérifications d'un replay avant la course

Lecture sûre (taille limitée à 4 Mo, conteneur vérifié), trajectoire présente, durée possible
(2 h au plus), nombre d'échantillons cohérent avec la durée, course terminée, positions dans
le niveau, aucun déplacement impossible hors mort, réapparition ou téléportation (3
tolérés : téléporteurs du niveau), temps de passage dans l'ordre. Un replay refusé est
annoncé (« Fantôme ignoré : … ») et la course continue sans lui.

### Mode entraînement

Départ à un point de sauvegarde choisi, arrivée au suivant (ou à la sortie ; 2.91 : ou plus loin,
un enchaînement, et depuis une startpos : voir plus bas). Les pouvoirs des
tablettes placées avant le départ sur la route sont donnés (les derniers si les
emplacements manquent). Le fantôme part du moment où il est passé à ce point. Le segment
recommence tout seul ; R (ou Vue à la manette) recommence à tout moment.
**Aucun record officiel, aucune progression, rien n'est envoyé en ligne** ; les temps comptent dans votre SOB personnelle (2.91, départs lancés et arrêtés compris depuis 2.146.2).

2.117 : l'entraînement d'un segment N ≥ 2 commence par un **départ lancé**, comme les points de
passage lancés de Trackmania : la dernière seconde avant son point de passage, rejouée par votre
meilleur temps du segment N − 1, puis Nova est à vous au point, dans l'état exact de cette course ;
le temps part là (voir « Départ lancé (2.117) »). Le segment 1 part du départ du niveau. De 2.95 à
2.117, l'essai partait du début du segment N − 1, joué en entier comme « élan » non compté.
2.146.2 : le temps d'un départ lancé ou arrêté **compte dans la SOB** (voir « Règles d'un segment »).

### Commandes

| Action | Clavier | Manette |
|---|---|---|
| Afficher / masquer les fantômes | G | clic du stick gauche |
| Mode concentré | T | Partage (Micro sur PS5) ou pavé tactile |
| Recommencer (contre-la-montre, entraînement) | R | Vue |

Toutes se changent dans *Paramètres → Contrôles*. Les options des fantômes (nombre à la fois,
opacité, couleurs, noms, écart, panneau) sont dans la pause (*Fantômes*, onglet *Segment* en
entraînement, *Réglages* sinon) et sur l'écran d'avant le départ.

**Jouer sans fantôme** (2.113) : *Fantômes visibles* (pause › Réglages), *Afficher les fantômes*
(options des fantômes) et **G** changent le même réglage, **enregistré aussitôt** et suivi par toutes
les parties suivantes, quels que soient les fantômes choisis avant le départ (écran des fantômes,
« Fantôme » d'un entraînement, enchaînements, défis) ; masqués, la partie le rappelle une fois
(« G : afficher les fantômes »), et l'écran des fantômes ne coche plus votre meilleur temps tout seul.
Avant 2.113, les fantômes choisis avant le départ s'affichaient malgré le réglage : décochés dans la
pause, ils revenaient à l'essai suivant, et G ne gardait rien.

### Performances

Les replays sont lus, vérifiés et placés sur la route **hors du fil principal** pendant le
chargement du niveau ; la mise à jour de 8 fantômes coûte environ 0,001 ms par image (test
`ghost: several ghosts at once`). Aucune requête réseau pendant la course : les
téléchargements se font avant le départ.

### Limites connues

* Le fantôme est la trajectoire enregistrée, pas une re-simulation : les ennemis, blocs et
  portes du monde ne sont pas montrés dans l'état où ils étaient pour lui.
* L'état des pouvoirs montré se limite au planeur et au bouclier (et à l'animation).
* En entraînement, au départ arrêté (2.117 : seulement sans meilleur temps rejouable du segment
  d'avant), l'état du niveau n'est pas celui d'une course complète arrivée à ce point (ennemis déjà
  vaincus, leviers, portes) : seuls les pouvoirs sont reconstitués. Le départ lancé et la startpos
  partent de l'état réel d'une course.
* L'écart en direct est une estimation entre deux points de sauvegarde.
* Les classements en ligne ne gardent un replay que pour les records vérifiés : un joueur
  sans record vérifié n'a pas de fantôme en ligne.

## Une seule somme des meilleurs, enchaînements, startpos et mesures (2.91)

### Règles d'un segment (2.95)

**Le défaut corrigé.** Un segment commençait à l'*allumage* de son point de passage. Un point
franchi sans être touché (sauté au-dessus de son cristal, comme Sanctuaire des Ruines Suspendues,
où le sceau laisse passer au-dessus) puis une chute plus loin (dans l'arène du boss, le boss
gardant ses blessures) ramenaient Nova au point d'avant : en repassant, elle allumait Sanctuaire
— et le segment du boss partait de cette **réapparition** (22 s, absurdes). Désormais :

1. **Première entrée.** Le temps d'un segment va du *premier* franchissement de sa borne de départ
   dans l'essai au premier franchissement de sa borne d'arrivée ; chutes et réapparitions sont
   dedans (le chrono continue). **Une réapparition ne fait jamais partir un segment** : un point
   allumé alors que Nova a déjà été plus loin que lui sur la route — à l'endroit d'une chute, ou
   là où l'essai est apparu (`TrainingSession` : le départ et chaque chute, situés sur le tracé du
   niveau, marge de 48 px) — n'est pas une borne de cet essai (son premier passage n'a pas été vu) :
   les segments qui en partent ou y arrivent ne comptent pas. Les statistiques reçoivent les mêmes
   temps (`PlayStatsRecorder::noteSegment`).
2. **Segment précédent joué en entier.** Un segment ne compte que si l'essai y est entré en
   jouant **tout** le segment d'avant (ou que c'est le premier de la route et que l'essai est parti
   du départ du niveau). Même chose pour un enchaînement k..m (k entré après avoir joué k − 1).
   Les courses complètes et vos courses vérifiées en ligne partent du départ : tout y compte. Un
   point sauté (jamais allumé) : le segment qui suit ne compte pas.
3. **Départ lancé ou arrêté (2.117 ; compté depuis 2.146.2).** L'entraînement du segment N ≥ 2,
   ou d'un enchaînement k..m (k ≥ 2), part de son point de passage par un départ lancé (ou, sans
   lui, un départ arrêté). **Ce premier segment compte** — meilleur temps, SOB, segment d'or,
   « SEGMENT D'OR » —, comme les suivants et l'enchaînement k..m lui-même : entraîner une section
   sert justement à améliorer sa SOB. Son temps part du franchissement du point (la main au départ
   lancé, dont le chronomètre est celui du replay ; 0 au départ arrêté) ; un départ lancé dont le
   point n'est jamais franchi ne compte rien. De 2.117 à 2.146.1, ce premier segment n'était jamais
   compté (« temps d'entraînement ») ; de 2.95 à 2.117, le segment N − 1 était joué en entier comme
   « élan » non compté.
4. **Ce qui ne compte jamais (2.146.2).** Un essai **Invincible** (administrateurs), et les segments
   où Nova tient un **pouvoir que la route ne donne pas encore** : les pouvoirs donnés au départ
   (choisis, ou ceux du replay d'un départ lancé) doivent être des pouvoirs de départ du niveau ou
   des tablettes placées avant ce point sur la route. Sinon, rien ne compte avant le premier point
   où la route les a tous donnés (`firstFairBoundary`, `game/ghost/TrainingSegments.h`, passé au
   magasin comme `BestPassage::countFrom`) ; un pouvoir que le niveau ne donne pas avant son dernier
   point : rien ne compte. Dans un enchaînement, les segments après la tablette comptent. L'écran
   d'avant la course le dit (« choisis · hors SOB » et une phrase sous les références), la fin de
   l'essai aussi (« Pouvoir pas encore obtenu ici : … »). Les anciens records restent (aucune remise
   à zéro : `"rules": 2` ne change pas).
5. **Startpos** (voir « Startpos sur le tracé de la SOB ») : l'état de départ est réel ; le segment
   où elle se trouve ne compte jamais (partiel), le suivant entré compte.

`PersonalBests::counted` donne les plages qu'un essai compte (ce qu'`add` enregistre et ce que
l'entraînement montre en direct). La simulation ne change pas : `kSimulationVersion`,
`kRankingGeneration` et les empreintes de référence ne bougent pas.

**Remise à zéro des SOB (génération de règles).** `bests.json` porte `"rules": 2` (et la version 2
du fichier : un jeu d'avant le lit sans jamais l'écrire). À l'ouverture d'un fichier d'avant : toutes
les plages (meilleurs segments, records d'enchaînements) et l'historique de la SOB sont effacés,
leurs copies de replays non citées supprimées ; les courses complètes, le PB, le record de la course
entière et leurs replays restent (**aucun record n'est retiré**) ; puis les segments sont repris
des courses complètes gardées dont les points sont connus (elles partent du départ du niveau : elles
suivent les règles), leur replay gardé quand le temps repris est le même. Rien d'avant ne revient :
`segments.json` et `training.json` ne donnent plus que leurs courses complètes (et les pouvoirs
choisis) ; les statistiques (`stats.json`, aussi celles d'une copie de la progression restaurée)
portent la génération de leurs segments (`"sr"`, `kSegmentRules`) : des segments d'avant ne sont
jamais lus (`importStats`), et sont oubliés (leurs meilleurs ; leurs temps restent) à la partie
suivante ou à la fusion avec une copie.

### Une seule SOB par version du niveau

Il n'existe plus qu'**une** somme des meilleurs segments (SOB) personnelle par version du
niveau (`GhostStore::levelKey`), tenue par `PersonalBests` (`game/ghost/PersonalBests.h`,
fichier `saves/bests.json`). Toutes les sources s'y rejoignent :

| Source (étiquette) | Ce qui compte |
|---|---|
| **Partie** | chaque course depuis le départ du niveau, terminée ou non : tout ce qu'elle a traversé en entier |
| **Entraînement** | l'entraînement d'un segment (« Répéter un segment »), départ lancé ou arrêté compris (2.146.2 ; de 2.117 à 2.146.1 : le segment 1 seulement) |
| **Enchaînement** | l'entraînement de plusieurs segments à la suite (ex. zone 1 → 2), tous ses segments et l'enchaînement lui-même (2.146.2) |
| **StartPos** | après une startpos (sur le tracé de la SOB, 2.95), chaque segment **entré** ensuite |
| **En ligne** | les courses du joueur vérifiées en ligne (jamais comptées deux fois) |

Chaque essai donne au magasin les **bornes** qu'il a franchies (départ du niveau, points de
passage, arrivée) avec son chronomètre à chacune. Pour **toute paire de bornes** qui se
suivent sur la route du niveau (aucun point sauté, aucun autre ordre) et que les règles comptent
(2.95, ci-dessus), le magasin compte un
**passage** et garde le **meilleur temps** (à la milliseconde : une égalité garde l'ancien),
sa source, sa date et le **replay exact** de l'essai qui l'a fait (copie dans
`ghosts/bests/<version>/`, gardée tant qu'un meilleur temps la désigne ; 256 Mo au plus,
les versions jouées il y a le plus longtemps perdent d'abord leurs replays) :

* une paire de bornes voisines = **un segment** : son meilleur temps est sa part de la SOB
  (la diagonale de la grille des enchaînements) ;
* une paire plus éloignée = **un enchaînement** : son record (les cases au-dessus de la
  diagonale). Chaque segment traversé pendant un enchaînement étant aussi un temps de
  segment, un enchaînement ne peut jamais battre la somme de ses meilleurs, au mieux
  l'égaler (case « OR ») ;
* (départ, arrivée) = la course entière. Les courses complètes (Partie, En ligne) sont aussi
  gardées à part (les 20 dernières, et la meilleure : le PB personnel avec ses temps de
  passage).

La **route** (l'ordre des points de passage) vient du niveau (`setRoute`, calculée par les
écrans d'entraînement) ; tant qu'elle n'est pas donnée, elle est apprise de la première
course complète. La SOB est la somme des meilleurs des segments de cette route ; elle est
inconnue (−1) tant qu'un segment n'a jamais été traversé. Ses changements sont notés jour
par jour (`sobHistory`, 60 points au plus, avec le PB du moment).

**Tout reste personnel** : rien de ce magasin n'est envoyé ; les records en ligne et les
records du monde ne comptent que les courses complètes vérifiées par le serveur, comme
avant.

#### Reprise des anciennes données

Au premier lancement, `saves/segments.json` (2.30 à 2.90) et `saves/training.json` sont **lus une
fois** : depuis 2.95, seules leurs courses complètes (et les pouvoirs choisis par segment) entrent ;
leurs segments d'or et meilleurs temps d'entraînement, mesurés selon les règles d'avant, non. Leurs
anciens dossiers de replays (`ghosts/golds`, `ghosts/training`) sont supprimés une fois le nouveau
fichier écrit (les deux anciens fichiers restent tels quels sur le disque). Puis les meilleurs temps
de segments des statistiques (`stats.json`, qui voyage avec la copie de la progression) sont
fusionnés une fois, et à nouveau après chaque restauration d'une copie (« Migrer vers un nouveau
compte ») — 2.95 : seulement ceux des règles d'aujourd'hui — : un temps meilleur devient le meilleur
(sans replay), les passages ne diminuent jamais. Un fichier abîmé est mis de côté (`bests.json.corrupt`) ;
un fichier écrit par un jeu plus récent est lu, jamais réécrit.

### Startpos sur le tracé de la SOB (2.95)

Une startpos se pose **sur le tracé de la SOB** (`game/ghost/SobPath.h`) : la trace des replays
exacts qui tiennent le meilleur de chaque segment de la route, chacun coupé à son segment (dessinée
en doré dans le niveau en entraînement, sur les bandes des écrans d'entraînement et dans l'aperçu).

* **Gardée** comme son segment et son endroit (`StartPosEntry::onPath`, `from`, `to`). À l'usage,
  elle s'ancre au replay qui tient le meilleur de ce segment **maintenant** (son échantillon le plus
  proche, le plus tôt à égalité, `sobAnchor`) : elle suit les progrès de la SOB.
* **Un essai depuis elle** rejoue ce replay depuis son propre départ (son réglage) jusqu'à cet
  instant (`SobPreroll` : le simulateur du replay, son départ, ses entrées, quelques millisecondes
  par image derrière « Préparation de la startpos… », jamais d'un bloc), puis rend Nova au joueur :
  l'**état réel** de cette course (cœurs, énergie, recharges, élan, ennemis, boss), aucun état
  fabriqué. Ces entrées sont celles de l'essai : son replay se rejoue à l'identique avec le même
  départ, et son chronomètre continue celui du replay (test `startpos on the SOB path: an attempt
  from it…`). Un replay qui ne se rejoue plus (autre version du jeu) : départ de l'entraînement, dit.
* **Refusée** là où la route n'a jamais été traversée (aucun meilleur temps avec son replay pour ce
  segment), trop loin du tracé (48 px), ou à l'endroit d'une autre (6 px). Un segment qui n'a plus de
  replay de son meilleur : ses startpos sont montrées **« à replacer »** et ne servent pas (aucun
  repli inventé : « Recommencer » part alors du départ de l'entraînement, en le disant).
* **En jeu**, F5 la pose au point du tracé le plus proche de Nova ; F6 / F7 choisissent ; F8 pose un
  point de mesure. 2.95 : en entraînement « Invincible » (administrateurs), la version du niveau
  n'était pas connue et F5 à F8 ne faisaient **rien** (les marques étaient jetées sans un mot) ;
  elle l'est toujours désormais, et une marque refusée le dit.
* **Depuis le menu** (ENTRAÎNEMENT › *Startpos et mesures*) : posée au point du tracé le plus proche
  de l'endroit choisi ; les flèches de l'aperçu la déplacent **le long du tracé** (point précédent /
  suivant, 8 avec Maj ou LB / RB) ; les portes de mesure restent libres au pixel.
* **Celles d'avant** (état pris en jeu, ou fabriqué depuis le menu en 2.92) : replacées sur le tracé
  quand il passe à moins de 48 px, sinon « à replacer ».
* **Compté** : le segment où elle se trouve jamais (partiel) ; le segment suivant entré, oui.

### Départ lancé (2.117)

Comme les points de passage lancés de Trackmania : l'entraînement d'un segment N ≥ 2 (« Répéter un
segment »), ou d'un enchaînement qui part d'un point de passage, ne fait plus rejouer au joueur le
segment d'avant (`game/ghost/LaunchedStart.h`, `ui/screens/GameScene.cpp`).

1. **Où part Nova.** Le replay qui tient votre meilleur temps du segment N − 1 (sa source dans votre
   SOB, `PersonalBests`) est rejoué en silence depuis son propre départ (`SobPreroll`, « Préparation
   du départ lancé… », quelques millisecondes par image) jusqu'à **1 s (120 pas) avant** qu'il
   franchisse le point qui ouvre N, jamais avant son propre départ (`planLaunchedStart`). L'état est
   celui de cette course : position, vitesse, énergie, recharges, pouvoirs, cœurs, ennemis, portes,
   récepteurs, horloges des zones ; aucun état fabriqué.
2. **La seconde lancée.** Elle se joue à l'écran avec les **propres entrées** de ce replay ; celles
   du joueur sont ignorées (clavier, manette, souris, marques F5 à F8 ; un choix de pouvoir est celui
   du replay). Un bandeau « DÉPART LANCÉ » le dit, avec son compte à rebours (« À vous à B dans 0,6 s
   · vos commandes sont ignorées ») et une barre qui se vide ; l'étiquette du bas dit « DÉPART LANCÉ ».
3. **La main.** Elle passe au joueur au pas exact où le point est franchi, dans l'état de cette course
   à ce point (son empreinte : test `launched start: 1 s before the checkpoint…`) ; le temps part là
   (chronomètre du HUD, fantômes, « Ce segment »), et « À VOUS ! » s'affiche un instant. Si le joueur
   ne tient rien, Nova garde **la direction horizontale** que cette course tenait à ce pas
   (« Direction gardée jusqu'à votre première commande »), jusqu'à sa première entrée (une touche, un
   bouton, le stick hors de son repos) ; s'il tient déjà quelque chose, ses entrées s'appliquent
   aussitôt. Tout passe par `InputFrame` : le replay de l'essai (celui de la SOB jusque-là, la seconde
   lancée, puis le joueur) se rejoue à l'identique depuis le même départ.
4. **Ce qui compte.** 2.146.2 : le segment entré par un départ lancé compte, depuis la main
   (« Règles d'un segment », règles 3 et 4) ; de 2.117 à 2.146.1, c'était un temps d'entraînement
   jamais compté. « TEMPS D'ENTRAÎNEMENT », « Ce segment (non compté) » et « non compté » dans les
   temps de passage ne restent que pour un essai Invincible ou un pouvoir donné avant sa tablette.
5. **Replis.** Segment 1, ou enchaînement depuis le départ du niveau : le départ du niveau, comme une
   course. Segment N − 1 sans meilleur temps, meilleur temps sans replay, replay qui ne se rejoue plus
   (une autre simulation) ou entraînement « Invincible » : **départ arrêté** au point (sa réapparition,
   les pouvoirs du segment), dit à l'écran d'avant la course et en jeu (« Pas encore de meilleur temps
   sur A → B : départ arrêté à B »…) ; son premier segment compte aussi (2.146.2), depuis 0.
6. **Recommencer** (R, Vue à la manette, et le nouvel essai automatique) refait le départ lancé : le
   replay rejoué jusqu'à la seconde lancée, jamais le segment d'avant par le joueur. Une startpos
   active (posée par F5, choisie par F6 / F7 ou « Partir de SP n ») reste le départ de « Recommencer »,
   comme avant ; Pause › Startpos et mesures › *Départ de l'entraînement* revient au départ lancé.
7. **Startpos** (« Partir de SP n ») : inchangé.
8. **Recommencer sans attendre (2.118).** En 2.117.0, chaque Recommencer refaisait la préparation :
   instantanée au début d'un niveau, une à deux secondes pour la dernière section d'un long niveau.
   Désormais l'essai en cours prépare le suivant pendant qu'il se joue (`ui/screens/PreparedStart.h`) :
   un second monde, construit comme celui de l'essai (`GameScene::newWorld`), **hors de vue**
   (`GameWorld::setOffstage` : ni musique, ni ambiance, ni son, ni vibration, ni particule), rejoué par
   le même replay jusqu'au même instant avec 2 ms de chaque image (8 ms une fois l'essai fini), ses pas
   enregistrés comme ceux de l'essai. Recommencer le lui donne : **prêt**, Nova est là tout de suite, la
   seconde lancée déjà en cours ; **à moitié**, la préparation continue d'où elle en est (l'écran de
   préparation prend désormais 12 ms par image au lieu de 6). Il n'est pris que pour exactement le même
   départ (le même replay, le même instant, la même version du niveau, les mêmes réglages
   d'affichage) ; sinon il est jeté et la préparation refaite comme avant. Il en va de même d'un essai
   depuis une startpos du tracé de la SOB. L'état est celui de la préparation refaite, pas à pas (même
   empreinte au point), et le replay de l'essai se rejoue à l'identique (tests `launched start: a world
   prepared out of sight…` et `training screens: the next attempt's start is prepared during this
   one…`). Les statistiques du joueur commencent au moment où il prend Nova : la course rejouée n'y
   entre jamais. Rien de la simulation ne change.

Pouvoirs : au départ lancé, ceux de cette course (l'écran d'avant la course le dit et n'en propose
pas d'autres) ; ceux choisis servent au départ arrêté et au segment 1. Rien de la simulation ne
change : `kSimulationVersion` (22), `kRankingGeneration` et les empreintes de référence ne bougent
pas. En ligne de commande (vérifications) : `--training-from <point> --training-launch <point|start>`
(`--training-to <point|exit>`).

### Startpos (principe de Geometry Dash, 2.91 – 2.94)

Ce qui suit décrit les startpos d'avant 2.95 (état pris à la pose) ; leurs marques passent toujours
par les entrées, mais un essai part désormais du tracé de la SOB (ci-dessus).

En entraînement, une **startpos** se pose n'importe où (`game/gameplay/StartPos.h`). Elle
prend Nova telle qu'elle est : position, direction, pouvoirs (dans l'ordre des
emplacements), cœurs (et cœurs bonus), énergie, et les points de passage déjà allumés. Un
essai qui part d'elle remet le niveau comme au début (ennemis, mécanismes), place Nova ainsi
(départ arrêté : recharges et élan remis à zéro ; c'est aussi son point de réapparition) et
rallume en silence les points déjà allumés (sans temps de passage : revenir sur l'un d'eux
ne fait pas partir un segment du mauvais côté).

* **Poser, choisir passent par les entrées** : `InputFrame::PlaceStartPos`,
  `PrevStartPos`, `NextStartPos` (et `PlaceMeasure` pour les points de mesure) sont des
  drapeaux de l'entrée du pas. Après ce pas, le monde lit l'état de Nova
  (`GameWorld::noteMarks`, `takeMarks`) : une lecture, jamais une partie de la simulation ni
  de son empreinte. Une course joue donc exactement pareil avec ou sans eux (même empreinte
  finale), et son replay, qui garde l'octet des drapeaux tel quel, rend les mêmes marques aux
  mêmes pas (test `startpos: placed through the inputs…`).
* **Un essai depuis une startpos** a pour départ `SectionTrainingStart::startPos` (le même
  départ que l'entraînement d'un segment, appliqué avant le premier pas par la course et par
  son replay) : son replay se rejoue à l'identique avec ce départ (test `startpos: an attempt
  from it…`).
* Aucune règle du déroulement d'une partie ne change (les courses existantes, leurs replays
  et leurs empreintes restent identiques) : `kSimulationVersion`, `kRankingGeneration` et les
  empreintes de référence ne bougent pas.
* Jamais une partie complète, ni un record, ni envoyée en ligne.
* **Rémanence** : les startpos restent d'une session à l'autre, par version du niveau
  (`StartPosStore`, `saves/startpos.json`, 32 par version), rangées dans l'ordre de la route
  (« SP 1 », « SP 2 »…, Précédente / Suivante en boucle). Une autre version du niveau a sa
  propre liste.
* **Posée depuis le menu (2.92)** : ENTRAÎNEMENT › *Startpos et mesures* pose une startpos
  sans course. Elle n'a pas d'état pris en jeu : elle part comme l'entraînement du segment où
  elle se trouve (`segmentStartPos`, `game/gameplay/StartPos.h`) — les pouvoirs choisis pour ce
  segment, sinon ceux du départ du niveau et des tablettes d'avant, cœurs et énergie pleins,
  les points de passage d'avant allumés. Elle est marquée « depuis ce menu » (`StartPosEntry::menu`,
  `"from_menu"` dans le fichier) ; déplacée, elle reprend l'état de son nouveau segment. Une
  startpos posée en jeu (F5) garde l'état qu'elle a pris. Dans les deux cas l'essai part de
  `SectionTrainingStart::startPos`, gardé avec son replay : le replay se rejoue à l'identique
  (test `startpos placed from the menu…`).
* **Jamais dans le décor** : le corps de Nova (`data/player.json`, `size`) ne doit toucher
  aucun solide du niveau ni sortir de ses bords (`startPosProblem`, lu dans le niveau seul) ;
  posée sur la bande, elle tombe sur le sol le plus proche sous l'endroit choisi
  (`standingSpot`).

### Points de mesure

Deux points de passage fictifs **A** puis **B** (`game/ghost/MeasurePoints.h`) : franchir A
lance un chrono, franchir B l'arrête. Une porte est verticale (de 12 m au-dessus des pieds de
Nova quand elle a été posée à 2 m en dessous ; **1 m = 1 tuile = 16 pixels**) et se franchit
dans les deux sens ; le moment exact est interpolé entre deux positions (même temps à 120 Hz
en jeu qu'à 30 Hz sur la trace d'un replay). Repasser A relance le chrono ; un saut de plus de
20 m entre deux positions (réapparition, saut dans un replay) l'arrête.

* `MeasureTimer` chronomètre un flux de positions (`feed(t, pieds)` rend le temps A → B
  quand B est franchi), `measureTimes` toute une trace : en entraînement et dans **tous les
  replays** (les vôtres et ceux en ligne).
* `MeasureStore` (`saves/measures.json`, par version du niveau, 16 paires au plus) garde les
  paires, leur nom, le meilleur temps de l'entraînement et les 20 derniers. Déplacer A ou B
  oublie ses temps (ils ne se comparent plus).
* Un temps A → B reste personnel : il ne touche ni la SOB ni aucun record.

### ENTRAÎNEMENT › Segments et enchaînements

Depuis l'écran d'avant la course (*Segments et enchaînements…*, à côté de « Répéter un
segment »), `ui/screens/ChainTrainingScene.cpp` :

* **La bande du niveau** (2.92 : le niveau lui-même) : son vrai décor sur toute sa largeur —
  terrain, tuiles et décors dessinés par le moteur du jeu, chaque colonne à la hauteur où passe
  la route —, fait hors du chemin de l'image par les images de l'écran *Statistiques*
  (`statsart::LevelArt::band`, `ui/screens/TrainingStrip.cpp`) ; tant qu'il n'est pas prêt, la
  barre schématique. Par-dessus, à leur vraie place : les séparations des segments aux points
  de passage, leurs noms en haut et les numéros des segments en bas sur un fond mesuré (placés
  seulement s'ils tiennent entre leurs voisins), la plage choisie éclairée, le reste assombri.
* **La grille de toutes les combinaisons** (segments qui se suivent) : lignes = où elle part,
  colonnes = où elle finit. La diagonale = chaque segment seul (sa part de la SOB) ; au-dessus,
  le record de chaque enchaînement, son écart à la somme des meilleurs de ses segments
  (« OR » quand il l'égale) et le nombre de passages (« arrivées » pour la course entière,
  marquée « PB » quand son meilleur est une partie ou une course en ligne). Chaque case est un
  élément qui prend le focus : flèches, croix ou souris la choisissent ; Entrée / A la lance.
* **L'enchaînement choisi** : départ et arrivée (choix en boucle), son meilleur (source et
  date), la somme des meilleurs de ses segments, ce qu'il reste à gagner, chacun de ses
  segments avec son meilleur et sa source, comment démarre un essai, puis
  **Lancer l'enchaînement** (un entraînement de section de son premier point à son dernier ; 2.117 :
  départ lancé à son premier point, ou départ arrêté sans meilleur temps rejouable du segment d'avant
  — pouvoirs du départ et des tablettes d'avant, ou ceux choisis pour ce passage — ; chrono à ce point,
  le premier segment non compté, les suivants oui), **Regarder** (les meilleurs de ses segments rejoués à la suite, chacun
  depuis le replay exact qui le tient, `buildMontagePlan` sur la plage) et **Fantôme** (le
  replay du record de la plage court avec l'essai).
* L'onglet **Startpos et mesures** montre les mêmes listes que la pause (ci-dessous) ;
  « Partir de SP n » y lance la plage choisie depuis cette startpos. Depuis 2.92, sa bande
  montre aussi le niveau, les fanions des startpos et les portes A / B à leur vraie place, et
  l'on y **ajoute, déplace et supprime** startpos et points de mesure :
  * *Ajouter une startpos* / *Ajouter A → B* (*Poser B n* pour une paire qui attend son B) :
    un clic sur la bande, ou son curseur avec les flèches (la croix) puis Entrée (A) ; Échap (B)
    annule. La startpos tombe sur le sol sous l'endroit choisi ; une paire se pose A puis B.
  * **Réglage fin** : l'aperçu montre le niveau autour du repère choisi, agrandi (×2 ou ×4),
    avec le fanion, la silhouette et le corps de Nova, ou la porte, à leur pixel exact ; sa
    position en pixels et en mètres (1 m = 1 tuile = 16 px). Les flèches ← → ↑ ↓ sous l'aperçu,
    les touches fléchées et la croix quand l'aperçu a le focus le déplacent d'un pixel, de
    8 avec Maj ou LB / RB maintenu ; un clic dans l'aperçu y amène le repère ; Échap (B) en sort.
  * Une startpos dont le corps de Nova serait dans le décor ou hors du niveau s'affiche en
    rouge, avec la raison, et n'est jamais gardée là (elle reste à sa dernière place valide).
    Déplacer une porte efface ses temps (ils ne se comparent plus).
  * *Supprimer* demande une confirmation (*Confirmer : supprimer*), pour une startpos comme
    pour une paire. Tout est gardé par version du niveau (`StartPosStore`, `MeasureStore`).
* Quitter un essai lancé d'ici ramène à cet écran, sur la même plage.

### En course

* Chaque essai (course depuis le départ, entraînement, enchaînement, essai depuis une
  startpos) note les points franchis sur le chronomètre (`ui/screens/TrainingSession.cpp`) ;
  quand il se termine — arrivée, fin de l'entraînement, chute, Recommencer, retour au menu —
  son passage rejoint la SOB unique, avec son replay exact (une seule fois).
* **Segment d'or** (entraînement, enchaînement, startpos) : dès qu'un segment **que les règles
  comptent** bat son meilleur, un bandeau « SEGMENT D'OR · −0,055 s » le dit, avec la SOB recalculée
  aussitôt (2.146.2 : aussi pour le segment d'un départ lancé ou arrêté ; jamais pour un essai
  Invincible ni avant la tablette d'un pouvoir donné trop tôt).
* **Départ lancé** (2.117, ci-dessus) : pendant la seconde lancée, le bandeau « DÉPART LANCÉ » et son
  compte à rebours, l'étiquette « ENTRAÎNEMENT · DÉPART LANCÉ » (« DÉPART ARRÊTÉ » au repli) ; puis
  « À VOUS ! », « Ce segment » et son temps depuis le point (2.146.2 : compté dans la SOB) ; « Ce
  segment (non compté) », « TEMPS D'ENTRAÎNEMENT » et la raison (« Invincible : … », « Pouvoir pas
  encore obtenu ici : … ») seulement quand il ne compte pas. Une entrée non vue (passée avant une
  chute plus loin) : « Entrée du segment non vue : essai non compté ».
* **Enchaînement** : un panneau « TEMPS DE PASSAGE · ESSAI n » donne chaque segment franchi,
  son temps et son écart au meilleur de ce segment (donc à la SOB unique), le segment en
  cours, l'écart cumulé à la SOB du début de l'essai, le **meilleur possible à l'arrivée**
  (temps au dernier point + meilleurs des segments restants) et le record de l'enchaînement.
  Le fantôme « Meilleur enchaînement » (ou « Meilleur segment ») est le replay de ce record.
* Les segments d'or d'une course complète (panneau des fantômes) se comparent eux aussi à la
  SOB unique ; l'écran « Segments » de fin de course montre « Somme des meilleurs (SOB) »,
  une seule ligne, et les dernières courses de cette SOB.
* **Startpos** : drapeau « SP n » et silhouette translucide de Nova à chaque startpos (si
  « Montrer les startpos » est coché) ; un panneau « STARTPOS k / n » (où elle est sur la
  route, en %, ce qu'elle a pris à la pose) ; « Recommencer » repart de la startpos active.
* **Points de mesure** : portes A et B en pointillés dorés ; un panneau « MESURE A → B »
  (chrono en cours ou dernier temps, meilleur, dernier, nombre d'essais, les 8 derniers en
  barres) ; chaque temps est gardé.
* Pause › **Startpos et mesures** (`TrainingMarksPanel`) : la bande du niveau (2.92 : le
  niveau dessiné, ses repères à leur place) avec ses repères, les startpos (où, quand et
  comment posée — en jeu ou depuis le menu —, essais depuis, pouvoirs, cœurs) — *Partir de
  SP n*, *Départ de l'entraînement*, *Supprimer* et *Tout effacer* (confirmés) — et les paires
  de mesure (nom, meilleur, dernier, barres) — *Renommer*, *Déplacer A / B* (les deux prochaines
  poses les replacent ; leurs anciens temps sont oubliés), *Supprimer* (confirmé) —, puis les options
  « Montrer les startpos dans le niveau (rémanence) », « Montrer les portes de mesure »,
  « Mesurer aussi dans les replays ».

| Action (entraînement) | Clavier | Manette |
|---|---|---|
| Poser une startpos ici | F5 | Vue maintenue + bas |
| Startpos précédente / suivante | F6 / F7 | Vue maintenue + gauche / droite |
| Point de mesure (A puis B) | F8 | Vue maintenue + haut |
| Recommencer (depuis la startpos active) | R | Vue seule (au relâchement) |

F5 à F8 ne servent à aucune autre commande en jeu (F5 n'est utilisée que dans l'éditeur de
niveaux, F3, F11 et F12 par le jeu) ; toutes se changent dans *Paramètres › Contrôles*
(section « Entraînement »).

## Lecteur de replay avancé (2.19)

*Voir le replay*, *Revoir la partie*, `CosmicPlatformer --replay fichier.cprz` : un replay exact
(format 2, même version du niveau) est **re-simulé** (voir `docs/online/REPLAY_FORMAT.md`).

* **Chargement (2.126)** : le lecteur s'ouvre tout de suite sur son **écran de chargement**
  (« Chargement du TAS… », « Chargement du record… », « Chargement de la comparaison… »,
  « Chargement des meilleurs segments… ») : une barre qui suit le travail réellement fait (les
  étapes, puis les pas simulés), l'étape en cours (« Téléchargement du replay », « Lecture du
  replay », « Préparation du niveau », « Construction du niveau », « Avance jusqu'à 1:05,0 »,
  « Préparation de l'affichage ») et « Annuler » (Échap, B, clic) qui arrête le travail et revient
  à l'écran précédent ; un chargement qui échoue affiche son erreur à la place de la barre. Tout
  ce qui peut l'être se fait **hors du fil principal** (`ui/screens/LoadingScreen.h`) : lecture
  et décodage du replay, lecture du niveau et ses deux empreintes, construction du monde et du
  décor, simulation jusqu'à l'instant demandé (le tracé du TAS cliqué) ; le fil principal ne fait
  ensuite que donner leurs pixels aux textures et cuire le terrain, quelques millisecondes par
  image. Même chose pour chaque « Regarder » (TAS, révision du TAS, segment, montage des
  meilleurs segments, records en ligne, replays téléchargés, comparaison). La course montrée est
  la même, pas pour pas (test `loading: « Regarder le TAS » from 1:05…`).
* **Lecture / pause**, **image par image** en avant et en arrière (une image = un pas de
  simulation, 1/120 s), **vitesses** ×0,25, ×0,5, ×1, ×2, ×4.
* **Barre de temps** : un clic ou un glissement va à n'importe quel instant (le replay saute
  quand on relâche le bouton) ; repères des points de sauvegarde au-dessus.
* **Sauts** au point de sauvegarde précédent / suivant (et à l'arrivée), ±5 s, début, fin.
* **Chronomètre exact** (celui du niveau, à la milliseconde), **temps de passage** de chaque
  point (temps cumulé et durée du segment ; un clic y va), **entrées du joueur** du pas en
  cours (touches maintenues), HUD du jeu (vie, énergie, pouvoirs, objets, boss).
* **Aller en arrière sans jamais fausser l'image** : la simulation ne sait qu'avancer et un
  monde ne se copie pas. Le lecteur garde donc des **points de reprise** : trois autres
  copies du niveau rejouées avec les mêmes entrées, à environ 0,75 s, 3 s et 12 s derrière
  l'instant montré (entretenues pendant la lecture ; depuis 2.126, chaque copie est chargée par
  un fil à part). Un retour en arrière repart de la plus proche (quelques dizaines de pas à
  simuler : immédiat) ; sans point de reprise, le niveau est rechargé par un fil à part (l'image
  montrée reste en attendant) et rejoué depuis le début (« Recherche de l'instant… », quelques
  millisecondes de simulation par image). Dans tous les cas, l'état montré est celui de la simulation à ce pas :
  le même qu'en lecture continue (test `replay: a jump in time gives the same state as
  playing continuously`). Un saut vers un temps va au premier pas où le chronomètre
  l'atteint (le chronomètre s'arrête pendant l'intro et les arrêts sur image).
* Un replay ancien (format 1) ou désynchronisé montre sa trajectoire enregistrée, sans les
  entrées.

| Action | Clavier | Manette | Souris |
|---|---|---|---|
| Lecture / pause | K (ou Entrée / Espace sur « Lecture ») | X (ou A sur « Lecture ») | bouton |
| Image précédente / suivante | `,` / `.` (`;` en AZERTY) | LT / RT (maintenus : répétés) | boutons « ‹ Image » / « Image › » |
| −5 s / +5 s | J / L | stick droit ← / → | boutons |
| Point précédent / suivant | Q / E (Page préc. / Page suiv.) | LB / RB | boutons, lignes des temps de passage |
| Vitesse | − / + | bouton « Vitesse » | bouton |
| Début / fin | Origine / Fin | bouton « Début » | barre de temps |
| Retour | Échap | B | bouton |

Les flèches (croix directionnelle, stick gauche) déplacent le choix entre les boutons, comme
dans tous les menus.

## Comparer deux replays (2.19)

Deux courses du même niveau côte à côte, pour voir où l'une gagne du temps sur l'autre.

### Accès et choix des replays

* Lecteur de replay → **Comparer…** (le replay en cours est A) ;
* écran **Segments** de fin de course → **Comparer des replays…** (A : cette course, B : mon
  record, ou celui qu'elle vient de battre) ;
* écran d'avant course des fantômes → **Comparer deux replays…** (les fantômes cochés) ;
* **classement en ligne** (niveau) → **Comparer…** (A : le record choisi, B : le meilleur autre
  record avec replay).

L'écran « Comparer deux replays » propose les mêmes sources que l'avant-course : mes courses
de ce niveau (meilleur temps, record précédent, dernière course), chaque révision du TAS rejouée
sur cet ordinateur (« TAS n°5 · 1:12,925 · 29/11 · actuel » : TAS n°3 contre TAS n°5, TAS n°4
contre ma course ; [TAS.md](TAS.md#historique-des-tas)), les replays téléchargés
(cache) ou importés, les records en ligne (record mondial, amis, 10 premiers ; téléchargés
quand on les choisit, **avant** la lecture), plus le replay en lecture. Chaque ligne a ses
boutons **A** et **B** ; « Échanger A et B » ; chaque fichier est relu et vérifié (mêmes
vérifications que les fantômes) avant l'ouverture.

### Ce qui est montré (et ce qui est exact)

* **A est rejoué** : re-simulé à l'identique s'il est un replay exact de la version installée
  du niveau (ennemis, HUD et caméra du jeu, contrôles d'empreinte) ; sinon sa trajectoire
  enregistrée.
* **B est un fantôme** : sa trajectoire enregistrée (positions à 30 Hz interpolées, comme en
  Ghost Racing), sur le chronomètre de A. Re-simuler deux mondes à la fois n'apporterait rien
  de plus exact pour B : sa trajectoire *est* ce que son monde a produit.
* Leurs **trajectoires** sont tracées (toute la course en léger, les 2 dernières secondes en
  vif, les points de sauvegarde passés entourés) ; « Tracés » les masque.
* **Caméra** : « Suivre A » (la caméra du jeu en re-simulation), « Suivre B », « Les deux »
  (cadre les deux, en dézoomant si besoin, dans la partie de l'écran que les panneaux
  laissent libre).

### Décalage de B

Le décalage **d** déplace B sur le chronomètre de A : à l'instant t de A, B est montré où il
était à t − d. « décalage +1,250 s » : B est montré 1,25 s plus tard qu'il n'a couru ;
« décalage -0,500 s » : 0,5 s plus tôt.

* Réglage fin ±10 ms, ±100 ms, gros ±1 s, **saisie directe** (« +1,250 », « -0,5 s »,
  « 250 ms », « 1:02,5 »), **Zéro** ;
* **Recaler B** sur un point de sauvegarde choisi (ou l'arrivée) : d = (passage de A) −
  (passage de B) à ce point, à la milliseconde. B y passe en même temps que A (écart 0,000).
* Le décalage est borné (± la somme des deux durées). Le chronomètre de la comparaison
  continue après l'arrivée de A tant que B (décalé) n'a pas fini.

**Tous les écarts affichés tiennent compte du décalage** et le disent : « décalage +1,250 s
compris », « B recalé sur Grand saut ». Le décalage ne change pas les durées des segments
(ce que chaque course a mis), seulement les passages de B sur l'horloge de A et les écarts.

### Écart et tableau

* **Écart A − B en direct** (au-dessus de la course depuis la 2.91, avec sa courbe en bas :
  voir « Écart à la référence » plus bas) : le temps de A pour atteindre le point le plus
  avancé de la route qu'il a atteint, moins celui de B (décalage compris) — l'estimation du
  Ghost Racing ; exact aux points de passage et quand les deux ont fini. Positif : A en
  retard ; négatif : A en avance.
* **Tableau segment par segment** (points appariés par position, comme en Ghost Racing) :
  durée de A, durée de B, **A − B** sur le segment, **écart** au point (A − (B + d)) ; la
  durée la plus rapide des deux est en **or** ; la ligne du point de recalage est marquée.
  Un point que B n'a pas passé laisse « — » (et la durée suivante de B, qui couvrirait deux
  segments, n'est pas comparée). Ligne **Total** : les deux temps, leur différence, l'écart
  final. Un clic sur une ligne va au passage de A à ce point.

### Versions du niveau

Deux replays de versions différentes du niveau restent comparables, marqués « **autre
version : comparaison non officielle** ». Un replay A d'une autre version que celle
installée ne peut pas être re-simulé : sa trajectoire est montrée.

### Lecture seule

Aucun record, aucune progression, aucun succès, rien n'est envoyé au serveur : la
comparaison ne fait que lire. Les replays en ligne sont téléchargés (dans le cache des
fantômes) avant la lecture ; aucune requête réseau pendant la lecture.

| Action (comparaison) | Clavier | Manette |
|---|---|---|
| Caméra A / B / les deux | C | Y |
| Recaler B sur le point choisi | R | bouton « Recaler B » |
| Afficher / masquer les tracés | T | bouton « Tracés » |
| Décalage, saisie, points | boutons du panneau (flèches + Entrée) | croix + A |

Code : `game/ghost/ReplayCompare.*` (décalage, recalage, tableau, écart),
`game/ghost/ReplayPlayback.*` (re-simulation avec sauts et points de reprise),
`ui/screens/ReplayScene.cpp` (lecteur et comparaison), `ui/screens/ReplayCompareSetupScene.cpp`
(choix de A et B). Tests : `tests/test_replay_compare.cpp`.

## Écart à la référence et mesures dans les replays (2.91)

Le lecteur de replay et la comparaison montrent **l'écart à une référence** tout au long de la
course : en direct au-dessus de la course, et en **courbe** sur toute la durée du replay en bas
de l'écran.

### Référence

* **Lecteur** : au choix (boutons au-dessus de la courbe, clavier, manette, souris)
  * **Record (PB)** : votre meilleur temps de **cette version** du niveau
    (`ghosts/local/<niveau>-<version>/pb.cprz`) ; si le replay regardé *est* ce record (« écart
    nul »), la somme des meilleurs est choisie d'elle-même quand elle existe ;
  * **Somme des meilleurs** : la SOB unique de `PersonalBests` (§ « Une seule SOB ») : chaque
    meilleur segment, quelle que soit sa source, lu sur le replay exact qui le tient, mis bout à
    bout. La courbe est **continue seulement si chaque meilleur segment a son replay** sur cet
    ordinateur ; sinon l'écart n'est comparé **qu'aux points de passage** (somme des meilleurs
    segments jusque-là), et l'écran le dit (« 3 segments sur 5 ont leur replay : comparé aux
    points de passage seulement ») ;
  * **TAS** (quand le niveau en a un pour cette version) : la course de la machine ; appuyé de
    nouveau, le bouton (« TAS n°5 ») passe à la révision suivante de son historique rejouée ici
    (« TAS n°4 ») ;
  * **Autre replay…** : l'écran « Comparer deux replays » choisit B (le replay regardé reste A) ;
    B devient la référence (choisir un autre A ouvre la comparaison complète).
* **Comparaison** : la référence est B, **décalage compris** (et dit : « décalage de B :
  +1,250 s, compris dans la courbe »).

La référence est dessinée en fantôme dans le lecteur (« Record (PB) · 22/11 »), sur le
chronomètre du replay ; celle de la somme des meilleurs passe d'un replay à l'autre à chaque
point de passage.

### Ce qui est mesuré (et ce qui est exact)

Tout vient de ce que les replays ont enregistré : leurs **trajectoires** (positions des pieds à
30 Hz) et leurs **temps de passage** (à la milliseconde) ; jamais une valeur inventée pour
l'affichage (`game/ghost/ReplayGap.*`).

* **Le trajet le long de la route** (`RouteRun`) : chaque position est projetée sur la route du
  niveau (celle de la barre de progression), sur ses segments et non seulement sur ses points ;
  on garde la distance la plus avancée atteinte (une chute en arrière ne la fait pas reculer),
  les positions loin de la route (plus de 200 px : chute, détour) ne comptent pas, la sortie est
  atteinte au temps final.
* **En temps** : le temps qu'il a fallu au replay pour atteindre le point le plus avancé de la
  route, moins celui de la référence (décalage compris) — l'estimation du Ghost Racing.
  **Exact** aux points de passage (les deux temps de passage, appariés par position, ou par
  identifiant de point pour la somme des meilleurs) et à l'arrivée. « +0,846 s » : en retard.
* **En distance** : où chacun se trouve sur la route à cet instant ; « 6,8 m derrière ».
  **1 m = 1 tuile = 16 pixels** (une convention : le jeu n'a pas d'unité de longueur ; dit à
  l'écran). Dans la courbe, « en retard » est toujours **au-dessus de zéro** (en distance :
  des mètres négatifs, derrière).
* La courbe a un point tous les 1/30 s au plus (3 000 en tout) plus chaque point de passage et
  l'arrivée ; elle est calculée une fois, puis gardée tant que la référence ou le décalage ne
  changent pas. Les replays de la référence sont lus et placés sur la route **hors du fil
  principal**.

### À l'écran

* **En direct** (en haut, au centre de la partie libre, sous la note d'administration, jamais
  sur la vie, les pouvoirs ou les objets : ceux-ci passent dessous) : « ÉCART AU RECORD (PB), EN
  DIRECT », « +0,846 s · 6,8 m derrière », « en retard sur le record à cet instant » ; aux
  points de passage seulement : l'écart au dernier passé (« … à Racines »). En retard / en
  avance est toujours **écrit**, jamais dit par la couleur seule.
* **La courbe** (en bas) **est la barre de temps** : un clic ou un glissement va à cet instant ;
  le curseur suit la lecture, une bulle donne l'écart (en temps et en distance) à l'instant
  montré ou sous la souris ; les points de passage sont en pointillés et nommés (chaque nom
  dans la place avant le suivant) ; en comparaison, les passages de B (sur l'horloge de A) sont
  marqués dessous. Rouge au-dessus de zéro : en retard ; bleu dessous : en avance. Boutons « En
  temps » / « En distance ».
* **Temps de passage** (lecteur) : une colonne « Écart » donne l'écart exact à chaque point
  passé.

### Points de mesure dans les replays

Les mêmes portes A / B qu'en entraînement (§ « Points de mesure », `MeasureStore`, par version
du niveau) sont chronométrées dans **tous les replays**, les vôtres et ceux en ligne, quand
« Mesurer aussi dans les replays » est activé ; leurs portes se dessinent dans le niveau
(« Montrer les portes de mesure »).

* **Lecteur** : « MESURE A1 → B1 · nom » : le temps de **ce replay** (« en cours · 2,734 s »
  entre A et B), **votre meilleur** (entraînement) et **le PB** sur A → B (lu sur la trajectoire
  du record).
* **Comparaison** : **A − B** sur A → B, **A** (rejoué : exact), **B** (sa trajectoire
  enregistrée, « à 0,03 s près », dit comme tel) et votre meilleur.
* **Exact ou à 0,03 s près** : un replay exact qu'on lit en continu à travers A et B est
  chronométré **sur la simulation** (1/120 s, interpolé) ; sinon (saut dans le temps, ancien
  replay, B) sur la trajectoire enregistrée (30 Hz, interpolée). Chaque valeur dit laquelle.
* Le passage de A entre les deux portes est **grisé en or** sur la courbe (« entre A1 et B1 »).
* **F8** (manette : **Vue + ↑**) pose une porte aux pieds de A, comme en entraînement (A, puis
  B de la même paire) ; ‹ › passent d'une paire à l'autre.
* **Lecture seule** : un temps mesuré dans un replay n'est jamais écrit (ni meilleur temps de la
  paire, ni statistiques, ni SOB, ni record) ; seule la porte posée est gardée.

| Action (écart, mesures) | Clavier | Manette | Souris |
|---|---|---|---|
| Référence, temps / distance | flèches + Entrée sur les boutons | croix + A | boutons |
| Aller à un instant | J / L, Q / E… (lecteur) | (lecteur) | clic ou glissement dans la courbe |
| Poser une porte de mesure | F8 | Vue + ↑ (Vue seule : infos) | — |
| Paire de mesure montrée | flèches + Entrée sur ‹ › | croix + A | ‹ › |

Code : `game/ghost/ReplayGap.*` (trajet sur la route, écart en temps et en distance, somme des
meilleurs bout à bout, passages A → B), `ui/screens/ReplayGapSources.*` (références lues hors
du fil principal), `ui/screens/ReplayGapView.*` (la courbe), `ui/screens/ReplayScene.cpp`.
Tests : `tests/test_replay_gap.cpp`.

## Succès

<p align="center"><img src="media/achievements.png" width="820" alt="Succès : la toile des succès par catégorie et la liste d'une catégorie"></p>

218 succès en 13 catégories (`data/achievements/achievements.json`), chacun avec 1 à 5 étoiles
de difficulté (597 étoiles). Ils se débloquent d'après les vraies sauvegardes
(progression, records, statistiques des boss) — y compris rétroactivement — et des compteurs
de partie gardés dans `saves/achievements.json` (ennemis vaincus, sauts, chutes, pouvoirs
utilisés, segments en or…). Certains succès en suivent d'autres (les fils de la toile) : un
succès ne se débloque qu'une fois les précédents obtenus.

* Les succès « niveau » (sans mourir, sans dégât, tout ramasser, tous les secrets, tous les
  ennemis) comptent les niveaux de la **campagne** joués depuis le départ. « Tout ramasser »
  et « tous les secrets » ne comptent que les 13 niveaux qui ont des éclats, des reliques ou
  des secrets (ni les niveaux des gardiens, ni le Noyau) ; certains se limitent à une planète
  (Aethra).
* Les pouvoirs passifs (Triple saut, Ruée aérienne, Aimant) se comptent en niveaux terminés
  en les possédant ; le Planeur à chaque ouverture.
* Depuis la 2.24 : les ennemis vaincus par famille (créatures terrestres, robots, créatures
  volantes, ennemis lourds, rapides, tourelles, utilisateurs de pouvoirs), l'or et le platine
  sur tous les niveaux d'une planète (Aethra), chaque phase d'un gardien d'Aethra battue
  sans être touché (pas forcément dans le même combat), les replays comparés et recalés
  (lecteur de replays), et la catégorie **Collection** : récompenses équipées, tenue complète,
  morceaux du juke-box entendus, créatures du bestiaire rencontrées, images des planètes
  enregistrées depuis la Galerie, musique du menu choisie.
* Les succès de la catégorie Communauté demandent Cosmic Online (commentaires publiés, niveaux
  notés : comptés quand le serveur les a acceptés) ; aucun n'est nécessaire au reste du jeu.

**Profil en ligne** : quand vous êtes connecté, la liste des succès débloqués est envoyée
(`PUT /api/v1/players/me/achievements`). Le serveur ne garde que les identifiants qu'il
connaît, recompte lui-même les étoiles avec sa copie du catalogue
(`server/src/achievementCatalog.json`, régénérée par `node scripts/achievements-catalog.mjs`)
et les affiche sur le profil comme **déclarées par le jeu, non vérifiées**.

## Mode concentré

Un HUD réduit : par défaut la vie, l'énergie, les pouvoirs et la vie du boss. Les éléments
gardés se choisissent dans l'éditeur du HUD (onglet « Mode concentré ») ; places et tailles
sont communes aux deux modes (deux éléments ne se chevauchent dans aucun des deux). Les
**messages du niveau** (indications, titres de pouvoirs et de boss) s'affichent ou non dans
chaque mode.

Dans le **menu pause** (onglet *Réglages*, 2.113), la ligne « Mode concentré » montre son état
(ACTIVÉ / DÉSACTIVÉ) et son interrupteur, comme la ligne « Invincible (admin) » des administrateurs
(onglet *Segment*) : un clic sur la ligne, Entrée ou A l'active ou le désactive. La flèche « › » au
bout de la ligne (ou →, la croix directionnelle à droite, quand la ligne a le focus) ouvre l'éditeur
du HUD directement sur son onglet « Mode concentré » ; au retour, la pause montre ce qui a été
enregistré, la ligne à nouveau choisie. Le reste du menu pause : [README › Menu pause](../README.md#menu-pause).

---

[← Retour à l'accueil (README)](../README.md)
