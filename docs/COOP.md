[← Retour à l'accueil (README)](../README.md)

# Coopération à 2 ou 3 joueurs (tous les niveaux)

Ce document fixe l'architecture, les formats, les règles et la sécurité de la coopération.
**2.121** : la coopération se joue sur **tous les niveaux** — la campagne et la communauté, EXTRÊME ou non —,
sur un même PC, en réseau local ou en ligne (§ 12) ; les niveaux qui ne sont pas EXTRÊME ont des classements
Duo et Trio **au temps** (§ 13) ; les salons en ligne sont publics ou privés, une invitation est unique et
s'annule (§ 14). **0305** : une invitation est montrée tout de suite, même en pleine partie (§ 14), et le niveau
d'un salon en ligne se change avant la partie par son hôte ou un administrateur présent (§ 15). **2.145** : le
niveau s'affiche en grand en haut du salon pour tous, « Choisir le niveau » ouvre une seule liste (recherche,
niveau actuel marqué) et le choix ne se perd plus (§ 17).
Il a été écrit **avant** le code et sert de référence aux quatre étapes :

1. le cœur de la simulation (N joueurs dans `GameWorld`) et le HUD d'équipe ;
2. le jeu sur **un même PC** (2 ou 3 manettes, ou clavier + manettes) ;
3. le jeu **en ligne** (relais Durable Object) et **en réseau local** (un PC fait le relais) ;
4. les classements **Duo** et **Trio** de la course à la vérification.

<p align="center"><img src="media/coop_trio.gif" width="640" alt="Trois joueurs ensemble dans l'arène d'un niveau EXTRÊME, sous une caméra commune"></p>
<p align="center"><sub>Trois joueurs sur un même PC, une caméra commune (joueurs pilotés par des scripts pour la capture).</sub></p>

Les clans ne font pas partie de ce travail : une équipe a seulement la place d'un tag de
clan facultatif (`clan_tag`, toujours vide pour l'instant).

## 1. Règles du jeu

| Règle | Détail |
|---|---|
| Équipe | 2 ou 3 joueurs, sur tous les niveaux depuis 2.121 (§ 12 ; avant : les niveaux EXTRÊME seulement). Une vie chacun, mêmes règles qu'en solo (cœurs, pouvoirs, chrono, dégâts du niveau). |
| Pas de coups entre alliés | Attaques, tirs, explosions et pouvoirs ne touchent que les ennemis (et les objets du niveau). Un tir renvoyé par le bouclier redevient un tir de joueur : il ne touche que les ennemis. |
| Joueurs qui se traversent (2.75) | Les joueurs **se traversent** : ils ne sont plus solides les uns pour les autres, aucun ne pousse ni n'arrête un allié. Les autres joueurs sont dessinés **nettement transparents** (35 % d'opacité depuis les règles 5 ; 50 % avant, trop proche du sien) avec un liseré de leur couleur et leur nom au-dessus ; le joueur de ce PC reste **opaque**, « Vous » au-dessus de lui. Sur un même PC, tous restent opaques, chacun avec le liseré de sa couleur et « J1 · nom », « J2 · nom »… au-dessus (affichage seulement). Les tentatives enregistrées avant 2.75 (règles de coopération 1) se rejouent avec leurs joueurs solides. |
| Pas d'appui sur un allié (2.75) | On ne peut plus se poser sur un allié : on le traverse comme le reste de l'équipe. Quand un joueur tombe, **personne d'autre ne bouge** ni ne réapparaît au dernier point de passage ; lui ne revient qu'une fois réanimé, près de son âme. Les tentatives d'une autre version des règles (`kCoopSimulationVersion` 2) sont refusées par le serveur ; les records Duo/Trio existants sont gardés. |
| Ennemis | Chaque ennemi vise **le joueur en jeu le plus proche** de son centre (distance au carré ; à égalité, le plus petit numéro). Le leurre holographique reste prioritaire. Les coups, tirs et dangers d'un ennemi touchent **tous** les joueurs qu'ils atteignent, pas seulement sa cible. |
| À terre | Un joueur qui tombe (cœurs à zéro ou chute dans le vide) est **à terre** : après l'animation de chute, il laisse une **âme** (2.77, règles 3) qui **tombe à la verticale**, comme un objet lâché, du point de sa mort jusqu'au **premier sol ferme dessous** : tué en plein saut au-dessus du sol, il attend juste dessous. L'âme va plutôt sur son **dernier endroit sûr** quand, sous ce point, il y a le vide ou la sortie du niveau, un liquide mortel, des pics ou un autre danger, un sol à plus de 6 tuiles (96 px), un sol qui bouge, s'effrite, se brise ou s'ouvre, une porte, ou pas la place de se tenir. Le dernier endroit sûr est un sol ferme (ni plateforme mobile ni plateforme qui s'effrite, ni porte ni barrière), hors de tout liquide et de tout danger, tenu à jour pas à pas par la simulation, donc toujours atteignable à pied. Mort dans un liquide mortel (magma, acide, eau toxique, liquide qui monte), sur des pics, en l'air, dans le vide ou écrasé, il peut donc toujours être rejoint et relevé. À l'écran, l'âme **glisse** du point de la mort jusqu'à son point de repos, une **marque au sol** montre où réanimer, et une **flèche** de sa couleur au bord de l'écran la montre quand elle n'est pas visible. Si un liquide qui monte recouvre l'âme, elle remonte au sol sûr le plus proche **au-dessus** de son niveau le plus haut. L'âme n'est pas solide et ne gêne personne. Règles 1 et 2 (replays d'avant 2.77) : l'âme reste là où il est tombé (sur son dernier sol ferme après une chute dans le vide). **2.77.2** (affichage) : le joueur à terre voit en haut de l'écran « À TERRE — en attente de réanimation », ce qu'il faut (un allié maintient Interagir 2 s près de son âme), la jauge quand un allié le relève, les réanimations restantes de l'équipe et où est son âme ; un léger filtre sur l'image dit qu'il ne joue plus ([RAIDS.md §23](RAIDS.md#23-à-terre-ou-groupe-éliminé--deux-états-clairs-une-vue-qui-ne-tremble-plus-2772)). |
| Réanimation | Un allié en jeu près de l'âme (à moins de 40 px de large et 48 px de haut) qui **maintient « Interagir »** (`Action::Interact`, dans ses entrées `InputFrame` : replays exacts) **2 s sans interruption** relève le joueur ; relâcher la touche ou s'éloigner interrompt la réanimation (le compte repart de zéro). Une jauge circulaire autour de l'âme montre la progression (2.128 : l'âme, le fil vers celui qui la relève, sa marque et ce sceau qui se remplit sont des textures, [ASSET_SPEC.md §18](ASSET_SPEC.md#18-2128-the-worlds-other-drawings-as-textures-lot-d)), et le joueur à côté voit « Maintenir [sa vraie touche Interagir, clavier ou manette] : réanimer ». Le joueur revient à un endroit libre près de l'âme (jamais dans un allié), avec **tous ses cœurs** et 2 s d'invulnérabilité (règles 5 ; règles 1 à 4, leurs replays : la moitié de ses cœurs, arrondie au-dessus). **2 réanimations par équipe et par tentative.** Sans réanimation restante, l'âme reste visible mais ne relève plus personne. Règles 1 et 2 : rester près de l'âme suffisait. |
| Tous à terre | Quand plus aucun joueur n'est en jeu (tous à terre, en veille ou partis), la tentative s'arrête : elle compte dans la course à la vérification comme une tentative solo qui tombe. |
| Déconnexion (veille) | Un joueur déconnecté passe **en veille** : il est intouchable, n'est plus solide, ne déclenche rien, et les ennemis l'ignorent. Il a **60 s** pour revenir : son jeu rattrape la partie puis il **réapparaît près de l'équipe** (endroit libre près de l'allié en jeu le plus proche). Après 60 s, il est **parti** : l'équipe continue et la tentative est classée **incomplète**. Un joueur à terre qui se déconnecte reste à terre ; s'il est relevé pendant sa veille, il revient en veille. |
| Caméra | Sur un même PC, la caméra commune cadre toute l'équipe (zoom jusqu'à `Camera::kMinFitZoom`). En ligne et en réseau local (2.131, affichage), chaque PC **suit son joueur** comme en solo, des **flèches** au bord de l'écran montrant les coéquipiers hors de la vue ([plus bas](#la-caméra-de-chaque-joueur-et-les-flèches-vers-les-coéquipiers-2131-affichage)). Un joueur **hors du cadre de la règle depuis 3 s** revient près de l'allié le plus proche (sur le dernier sol ferme de cet allié, à un endroit libre), avec 1 s d'invulnérabilité. |
| Passages qui se ferment (2.80, règles 4) | Un passage qui se ferme derrière les joueurs — les portes d'une arène (boss ou embuscade), une porte, une barrière de pouvoir ou un laser qu'un événement ferme — **attend toute l'équipe** : il reste ouvert tant qu'un joueur encore là n'est pas passé, puis se ferme comme avant. Son côté intérieur est celui de ce qui l'a fermé (l'arène, le déclencheur, le levier, l'ennemi…) ; sans objet (le chrono du niveau), le côté où se trouve toute l'équipe. Comptent : les joueurs en jeu (par leur corps : dans l'embrasure, pas encore passés) et les joueurs **à terre** (par leur âme, tant qu'une réanimation peut encore les relever) ; ne comptent pas : un joueur déconnecté (en veille : à son retour il revient près d'un allié en jeu, donc du bon côté), parti, ou ailleurs (une autre zone d'un raid). Un joueur qui ne vient jamais ne piège personne : le passage reste ouvert (le combat a commencé, rien d'autre n'attend) ; un joueur resté loin revient de toute façon près de l'équipe au bout de 3 s hors du cadre (règle du cadre), et un joueur à terre sans réanimation restante ne compte plus. Le HUD dit qui il attend et à quelle distance : « Porte : en attente de MVP (12 m) », « … de Nova (à terre, 30 m) » (sous le HUD et le bandeau « À TERRE », `ui/screens/PassageWaitView`). Seul, rien ne change : le passage se ferme aussitôt. |
| Sortie | Le premier joueur qui atteint la sortie termine le niveau pour toute l'équipe. |
| Pouvoirs (règles 5) | Chaque joueur porte ses propres pouvoirs. Une tablette de pouvoir offerte à un joueur dont les emplacements sont pleins **n'arrête plus le monde** : seul ce joueur est **mis à l'écart** (`Presence::Aside`) jusqu'à son choix — figé là où il est, visible (un halo de sa couleur, « nom · choisit un pouvoir » au-dessus de lui pour les autres, « choisit un pouvoir » dans le panneau d'équipe), intouchable et invulnérable, ignoré des ennemis, sans rien déclencher ; les autres continuent de jouer. Son choix arrive par ses propres entrées (`InputFrame::choice`) : replays exacts. Il compte comme encore là (la tentative ne s'arrête pas, un passage qui se ferme l'attend par son corps) ; ses indicateurs « dedans » restent : revenu en jeu sur la tablette, elle ne se propose pas de nouveau. La fenêtre est **celle du solo** (`PowerChoiceScene`, mêmes cartes, mêmes touches), sur l'écran de ce joueur seulement ; sur un même PC, à l'écran commun, pilotée par **son seul périphérique** (sa manette : ses glyphes, le clavier et les autres manettes continuent de jouer ; au clavier : le clavier et la souris, les manettes restent aux autres). Un joueur qui passe en veille ou dont la place se libère laisse le pouvoir sur sa tablette. Règles 1 à 4 (leurs replays) : le monde entier attendait ce choix. |
| Cinématiques | Une cinématique passable est passée dès qu'un joueur la passe (drapeau `SkipCinematic` de ses entrées). |
| Hors ligne | Le jeu sur un même PC fonctionne sans compte et sans Internet. Le réseau local n'a besoin d'aucun serveur. |

### Le cadre de la caméra (règle de simulation)

Le retour des joueurs hors du cadre change le déroulement : il ne peut pas dépendre de la
caméra affichée (taille de la fenêtre, lissage). La simulation utilise donc un **cadre
fixe** : la vue la plus large de la caméra, `Camera::kViewWidth / kMinFitZoom` ×
`Camera::kViewHeight / kMinFitZoom` (≈ 1143 × 643 px du monde), moins une marge de 64 px en
largeur et 96 px en hauteur. Chaque pas, parmi les joueurs en jeu, la simulation garde **le
plus grand groupe** qui tient dans ce cadre (à égalité, celui qui contient le plus petit
numéro de joueur). Les autres sont « hors du cadre » ; au bout de 3 s, ils reviennent. Sur un
même PC, la caméra affichée cadre ce même groupe : ce que la règle appelle « hors de l'écran »
est toujours hors de l'écran. En ligne et en réseau local (2.131), la caméra suit son joueur :
le cadre de la règle ne change pas (il ne dépend d'aucun écran), un coéquipier peut donc être hors
de la vue sans être hors du cadre — les flèches le montrent.

### La caméra de chaque joueur et les flèches vers les coéquipiers (2.131, affichage)

Avant 2.131, la caméra cadrait toute l'équipe sur chaque PC : deux joueurs éloignés faisaient dézoomer jusqu'à
`Camera::kMinFitZoom` (0,42), et chacun voyait son personnage minuscule. Désormais :

* **En ligne et en réseau local** (et dans un raid, comme avant), la caméra de chaque PC **suit son joueur** avec les
  règles du solo (`GameWorld::followCamera`) : le zoom du niveau, l'avance dans le sens de la course, les zones de caméra
  et l'arène géante qui contiennent ce joueur. À terre, elle suit son âme (le bandeau le dit : « La caméra reste sur
  votre âme ») ; le spectateur d'un ami suit l'ami.
* **Sur un même PC**, il n'y a qu'un écran pour tous : la caméra commune **garde** le cadre de l'équipe (sans lui, un
  joueur sortirait de l'écran de tous), avec un zoom borné par le cadre de la règle — personne n'est jamais hors de
  l'écran plus de 3 s. Les flèches servent alors pour un joueur à terre dont l'âme n'est plus dans la vue.
* **Les flèches** (`game/gameplay/TeamArrows`, texture générée `assets/ui/teammate_arrow.png` par
  `tools/assetgen/teammate_arrow.py` — jamais des formes brutes) : pour chaque coéquipier hors de la vue, une balise de sa
  couleur au bord de l'écran, pointée vers lui, avec une étiquette mesurée « nom · 42 m » (distance à son propre joueur,
  16 px par mètre). Un coéquipier **à terre** a une balise à part (un fantôme qui pulse, une croix de réanimation) et
  « nom à terre · 42 m » ; elle montre son âme, à réanimer. Les flèches sont placées comme celles des ennemis
  (`EnemyArrows::layout`, l'étiquette comprise) : jamais sous le HUD mesuré, les panneaux, les titres, les bandeaux, ni
  les unes sous les autres. Elles remplacent l'ancienne flèche triangulaire « Âme de … » des alliés à terre (une seule
  flèche par coéquipier). Paramètres › Jeu › « Flèches vers les coéquipiers hors écran » (activé par défaut).
  Depuis la 2.192, un coéquipier en jeu trop loin n'a plus de flèche : au-delà d'un écran d'écart autour de la vue par
  défaut, réglable (Paramètres › Jeu › « Distance des flèches vers les coéquipiers » : 1 à 3 salles ou écrans, ou
  « Sans limite »). Un coéquipier à terre garde la sienne à toute distance : il faut trouver son âme pour le réanimer.
* Dans un raid, les mêmes flèches montrent les alliés ; la pastille « ×N » d'une flèche d'ennemis évite désormais les
  pastilles des portes d'embuscade (« Embuscade à vaincre d'abord ») et le cadran du Horloger, qu'elle recouvrait.

Affichage seulement : la caméra n'est pas dans la simulation ; les mêmes trames donnent les mêmes empreintes quel que
soit le joueur suivi (`tests/test_team_arrows.cpp`). Pour une capture d'un écran en ligne :
`--coop-test … --coop-view 1` (docs/BUILDING.md).

### Une indication pour toute l'équipe (2.131, affichage)

En coopération (et en raid), une indication **déjà donnée à un joueur** n'est plus répétée à un autre qui repasse au même
endroit : le panneau qui s'affiche tout seul, l'indice d'une barrière de pouvoir (« Il faut le Dash… »), la sortie
scellée, le texte d'un événement de niveau (`hint`, `showText`, `dialogue` d'un déclencheur qui se répète) apparaissent
une fois pour l'équipe (`GameWorld::teamNotice`). Un objectif validé l'est pour tous : un mur violet cassé au Dash par un
joueur est cassé pour l'équipe, un secret trouvé compte une fois, et sa notification ne revient pas à un joueur resté loin
qui passe ensuite. Les actions d'un événement qui changent la partie (temps ajouté, portes, apparitions…) restent celles de
la simulation, inchangées. Ce qui ne concerne **qu'un joueur** (« Énergie insuffisante », le panneau qu'il lit lui-même avec
Interagir, une balise bloquée) ne s'affiche que sur l'écran de ce joueur. Seul, rien ne change. Les messages ne sont pas
dans l'empreinte : aucune version ne bouge (`tests/test_coop_notices.cpp`).

### Secousses de l'écran : seulement pour soi (2.129, affichage)

En coopération (même PC, réseau local, en ligne) et en raid, l'écran d'un PC ne tremble que pour **ses** joueurs
(`GameWorld::viewers`, les places jouées sur ce PC) :

* **ce que fait son joueur** — son pouvoir (Dash, Impulsion, Frappe sismique, Tir chargé, Nova de givre…), son coup qui
  touche, son Onde ou sa Bombe plasma qui touche ou explose, son atterrissage lourd, ce qu'il déclenche ou casse pendant son
  pas (une barrière brisée, un ennemi ou un boss abattu par son coup) ;
* **ce qui lui arrive** — touché, tué, avalé par Voidworm.

Ce que font ou subissent **les autres joueurs** ne secoue jamais sa caméra. Les secousses **du monde** — un boss qui rugit,
change de phase, entre en rage, atterrit, frappe le sol ; une onde, un poing de magma, une presse, une explosion ennemie ;
un mécanisme (un magma qui monte) ; l'action `shake` d'un événement du niveau, d'une cinématique ; le début d'un combat de
boss — restent, mais **faibles** (la moitié de leur force, jamais au-delà de `GameWorld::kWorldShakeMax`, 0,35, même
quand plusieurs arrivent à la fois) et **seulement si son joueur est concerné** : leur lieu dans sa vue, ou son joueur dans
l'arène de l'ennemi qui secoue ; celles du niveau, sans lieu, tant que son joueur est dans ce monde. La chute d'un boss secoue
pleinement le joueur qui l'abat et faiblement les autres qui la voient. Le spectateur d'un raid (aucune place sur ce PC)
ressent les secousses du joueur qu'il suit. Sur un même PC, il n'y a qu'une vue (la caméra commune de l'équipe) : elle est
celle de tous les joueurs du PC et tremble pour chacun d'eux, avec la même règle pour le monde. **Seul**, rien ne change.

Affichage seulement : la caméra ne fait pas partie de la simulation (`GameWorld::ShakeScope` dit qui fait le pas en cours,
le tir d'un joueur garde sa place, `Projectile::seat`) ; aucune empreinte, aucun replay, aucune version ne bouge
(`tests/test_shake_view.cpp` : mon joueur secoue ma vue, un allié non, en coopération et en raid simulé ; les mêmes trames
donnent les mêmes empreintes quel que soit le PC qui regarde).

### Ordre de résolution (déterminisme)

Tout ce qui concerne plusieurs joueurs se résout **dans l'ordre des numéros de joueur**
(1, 2, 3), à chaque pas de 1/120 s :

1. entrées du pas (une `InputFrame` par joueur), veille et retour des joueurs ;
2. entités du niveau ; transport par les plateformes mobiles ;
3. pour chaque joueur, dans l'ordre : chevauchements avec les entités (avec ses propres
   indicateurs « dedans »), puis son pas de simulation contre le décor **et les corps des
   autres joueurs à leur position du moment** (le joueur 2 voit donc la nouvelle position du
   joueur 1) ;
4. ennemis (chacun avec sa cible), dangers persistants, projectiles ;
5. chute dans le vide, réanimations, cadre de la caméra, « tous à terre ».

Deux joueurs qui se chevauchent déjà (cas limite : une plateforme qui monte en soulève un
contre un autre) ne se bloquent pas tant qu'ils se chevauchent : ils se séparent dès qu'ils
bougent ; aucune correction ne les pousse. Les apparitions (début du niveau, réanimation,
retour de veille, retour dans le cadre) cherchent toujours un endroit libre : de l'endroit
voulu, puis de 18 px en 18 px à droite et à gauche, sans décor ni allié dans la boîte et avec
un sol sous les pieds ; à défaut, la place libre la plus proche sans sol ; à défaut, l'endroit
voulu.

## 2. Simulation

### `GameWorld` à N joueurs

* `GameWorld::setTeamSize(n)` (1 à 3), **avant** `load()`. Avec 1 (par défaut), rien ne
  change : une partie solo garde exactement le même déroulement et les mêmes empreintes
  (`tests/test_determinism.cpp` inchangé).
* `player()` reste l'accès au joueur « courant » : le joueur 1 hors de tout contexte, le
  joueur simulé pendant son pas, la **cible** d'un ennemi pendant le pas de cet ennemi.
  Tout le code des ennemis, des pouvoirs et des entités qui lit `w.player()` voit donc le
  bon joueur sans le savoir.
* `playerCount()`, `playerAt(i)`, `forEachPlayer(f)` (joueurs en jeu, dans l'ordre, chacun
  devenant le joueur courant pendant `f`) ; `nearestPlayer(p)` (cible d'un ennemi).
* Chaque coup d'ennemi, danger persistant, tir, explosion ou piège est testé contre **tous**
  les joueurs en jeu (`forEachPlayer`) ; en solo la boucle passe une fois sur le joueur 1,
  avec exactement les mêmes tests qu'avant.
* Les corps des joueurs sont des collisionneurs dynamiques marqués `ColliderTag::Teammate` :
  activés seulement pendant le pas des joueurs (et le transport par les plateformes), jamais
  vus par les ennemis, les tirs ou les rayons (`raycast`). Le corps d'un joueur à terre, en
  veille ou parti est désactivé.
* Les entités gardent un indicateur « dedans » par joueur (`LevelEntity::insideMask`) ;
  `playerInside` vaut celui du joueur courant pendant ses rappels et « au moins un » ensuite.
* `stepTeam(world, frames, n, dt)` fait un pas avec une `InputFrame` par joueur ;
  `stepWorld` (une seule entrée) reste celui du solo.
* `InputFrame::Standby` (bit 1 de `flags`) : posé **par le relais seulement** sur les
  entrées d'un joueur absent ; jamais accepté venant d'un client.

### Versions et empreintes

* `kSimulationVersion` (solo) ne change pas : aucune règle solo n'a changé.
* `kCoopSimulationVersion` (dans `game/online/LevelFingerprint.h`) : version des règles
  de coopération. Elle fait partie de l'empreinte des tentatives d'équipe ; toute règle de
  coopération qui change le déroulement la fait passer, avec les empreintes de référence de
  `tests/test_coop.cpp`. **1** (2.62) : joueurs solides ; **2** (2.75) : ils se traversent ; **3** (2.77) : âme qui tombe
  sous le point de la mort (ou sur le dernier endroit sûr), réanimation en maintenant « Interagir » ; **4** (2.80) : un passage qui se ferme
  derrière les joueurs attend toute l'équipe (`GameWorld::teamThrough`) ; **5** : un joueur réanimé revient avec **tous ses
  cœurs**, et une tablette offerte à un joueur aux emplacements pleins ne met à l'écart que lui (`GameWorld::offersSetAside`,
  `powerOfferFor`), le monde continue (les raids aussi : `TITAN_REVISION` 18). Un replay d'équipe se rejoue avec la version qu'il a
  enregistrée (`GameWorld::setCoopVersion`) : mêmes empreintes. Le serveur refuse une tentative d'une autre version
  (`COOP_SIMULATION_VERSION`, `server/src/coopRace.ts`, 6 : la 5 et toute version inconnue refusées) ; les records Duo/Trio sont
  gardés (ceux d'avant la 5 ont été faits avec des règles plus dures). Les empreintes de la version 5 sont celles de la 4 tant que
  personne n'est réanimé ni ne reçoit de tablette (`tests/test_coop.cpp`). **6** (2.124) : les objets d'horlogerie du raid
  « L'Horloger » (simulation 23) peuvent être dans le monde d'une équipe ; un jeu plus ancien, qui ne les connaît pas, est refusé
  au lieu de se désynchroniser. Rien d'autre ne change : sans horlogerie, une partie se joue comme en version 5.
* `simulationStateHash` ajoute, **seulement quand l'équipe a plus d'un joueur**, l'état de
  chaque autre joueur (boîte, vitesse, cœurs, état, pouvoirs), l'état d'équipe de chacun
  (en jeu, à terre, en veille, parti ; âme, réanimation en cours, veille écoulée, temps hors
  du cadre) et les réanimations restantes. L'empreinte solo est inchangée.

## 3. Jeu sur un même PC

<p align="center"><img src="media/coop_lobby.png" width="820" alt="Salon de la coopération : le niveau, l'équipe, un périphérique par joueur et les règles"></p>

* **Un périphérique par joueur** (2.65, `engine/input/Devices.h`) : le clavier et la souris vont
  ensemble et ne servent qu'à un seul joueur ; chaque manette, à un seul joueur. Le joueur 1
  commence au clavier ; les joueurs 2 et 3 prennent une place avec **Start** ou **A / Croix**
  d'une manette libre et la quittent avec **B / Rond**. « Changer de périphérique » (sur la carte
  de chaque joueur) passe au périphérique libre suivant : le clavier, puis les manettes par numéro.
  La manette qui reçoit une place vibre une fois (si ses vibrations sont activées).
* **Numéros stables** : chaque manette vue pendant la session a un numéro (« Manette Xbox
  (n° 1) ») ; débranchée puis rebranchée (SDL lui donne un autre identifiant), elle le retrouve
  (même GUID, même numéro de série quand SDL le donne). Le type (Xbox, PlayStation, Switch,
  générique) donne les glyphes : sur Switch, B en bas et A à droite, L / R, ZL / ZR, + / −.
* **Le salon** montre pour chaque place son périphérique, ses boutons qui s'allument quand on
  appuie (pour vérifier que c'est bien le sien), « Changer de périphérique » et « Touches… », puis
  la liste des périphériques branchés, en direct (une manette débranchée y reste 10 s ; une
  ligne s'allume quand on appuie sur un bouton de cette manette).
* **Touches par joueur** : profils J1, J2, J3 dans `saves/settings.json` (`input` pour J1,
  `coopInput` pour J2 et J3 : touches du clavier et de la souris, boutons et réglages de la
  manette) ; touches des pouvoirs de chaque niveau dans `saves/power_keys.json` (J1),
  `power_keys_j2.json`, `power_keys_j3.json`. « Touches de ce niveau » a un onglet par joueur,
  Paramètres › Clavier / Manette un bouton par joueur, avec les touches du périphérique de ce
  joueur et ses glyphes, les conflits vérifiés pour ce périphérique, « Copier les touches de
  Jn » et « Par défaut ». Changer de manette change les glyphes de l'onglet, jamais les réglages
  du joueur. En solo, rien ne change : J1 seulement, sans onglet.
* Chaque manette est lue séparément (`engine/input/LocalPad`) avec le profil de son joueur ; en
  partie, le gestionnaire d'entrées ne lit plus aucune manette pour jouer
  (`InputManager::setGamepadGameplay(false)`) : le joueur du clavier joue au clavier et à la
  souris seulement, avec son profil.
* Pause (Échap ou Start de n'importe quelle manette du PC) : toute l'équipe s'arrête.
* **Manette débranchée en partie** (aussi en solo, `GameScene`) : la partie **et le chrono**
  s'arrêtent — hors simulation : simplement aucun pas — et « MANETTE DÉBRANCHÉE · J2 · Lyra ·
  Manette Xbox (n° 1) » s'affiche. La même manette rebranchée (ou réveillée) : 3, 2, 1, la partie
  reprend. **A** sur une autre manette libre : elle prend la place du joueur, avec ses touches.
  **Entrée** : le joueur passe au clavier, s'il est libre. « Continuer sans <joueur> » (même PC
  seulement) : ce PC décide son absence comme le relais en ligne (trames `Standby`, 60 s pour
  revenir — sa manette rebranchée ou A sur une manette libre —, puis parti : équipe incomplète).
  « Quitter la partie » (confirmé). Seuls les joueurs dont le périphérique est encore branché
  peuvent choisir. En solo : même écran, sans « Continuer sans… ».
* En ligne et en réseau local, chacun gère le sien : une manette débranchée ne met pas l'équipe en
  pause (une ligne dans le panneau d'équipe), la règle des 60 s de reconnexion ne change pas.
* **Pile faible** (seulement si SDL donne la charge, sur batterie, 15 % ou moins) : une ligne dans
  le panneau d'équipe, sans pause.
* **La pause** (2.113, la même qu'en solo : [README › Menu pause](../README.md#menu-pause)) : sur un même
  PC elle arrête toute l'équipe (*Recommencer* une nouvelle tentative, *Guide des pouvoirs*, l'éditeur du
  HUD depuis *Mode concentré*) ; en ligne et en réseau local la partie continue : bandeau rouge, voile plus
  léger, pas de *Recommencer*. Son onglet **Groupe** : les éclats, morts,
  ennemis et réanimations de l'équipe, chaque joueur (cœurs, « À TERRE », distance au joueur de ce PC et
  latence quand elle est mesurée, en ligne) et le parcours de l'équipe.
* **Les touches depuis la pause** (onglet *Réglages*, comme en solo) : **« Touches de ce niveau »** (`LevelPowerKeysScene`)
  et **« Commandes »** (Paramètres, sur l'onglet Clavier / souris ou Manette). Sur un même PC : un onglet par joueur, d'abord
  celui du joueur qui a ouvert la pause (Échap : le joueur au clavier ; Start : celui de cette manette), chacun avec les
  touches et les glyphes de **son** périphérique (`GameServices::localTeam` remis à jour avec les périphériques du moment).
  En ligne et en réseau local : les touches de ce joueur ; la partie **continue** sous ces écrans (`Scene::updatesWhenCovered` :
  ses trames partent, neutres comme pendant la pause — il peut être touché, la pause le dit). Au retour, les touches sont relues
  (commandes du joueur au clavier, touches de chaque pouvoir, boutons de chaque manette).
* **« Rejouer en équipe »** (fin de tentative, équipe à terre ou niveau fini) : sur un même PC, une nouvelle tentative pour toute
  l'équipe, aussitôt (une seule, même si on clique deux fois pendant le fondu). En ligne et en réseau local, depuis 2.131,
  **« Rejouer »** relance le même niveau avec la même équipe **dans le même salon**, sans repasser par le salon ni le menu
  ([§ 4 « Rejouer ensemble »](#rejouer-ensemble-2131)) ; **« Quitter le salon »** ramène au salon sur ce niveau (hors de la
  salle). Avec un relais d'avant 2.131, « Rejouer en équipe » ramène au salon comme avant, une ligne disant ce qu'il faut
  (l'hôte crée un salon et réinvite l'équipe, ou héberge de nouveau). Le temps d'équipe d'un niveau fini (§ 13) part avant :
  le bouton ne l'annule pas, et la tentative suivante a son propre identifiant. Au salon, « Revenir dans la partie » ne reste
  proposé que pour une partie quittée ou coupée en cours, jamais pour une tentative finie (plus de relais où revenir).
* **Le HUD de l'équipe** (affichage seulement) : en ligne et en réseau local, le joueur de ce PC a **le HUD du solo** lui-même (ses
  cœurs, son énergie, ses pouvoirs avec leurs touches, à leurs places, réglables dans l'éditeur du HUD) et le panneau d'équipe, à
  droite sous le chrono, donne les autres ; sur un même PC, le panneau d'équipe en haut à gauche donne chaque joueur. Chaque ligne
  du panneau utilise **les pièces du HUD du solo** (`Hud::drawVitalsOf`, `drawPowersOf` : mêmes cœurs, même barre d'énergie avec
  ses repères de coût, mêmes cases de pouvoir avec leur recharge, leur cadre doré pointillé, leurs emplacements libres et
  « n / m ») à l'échelle qui tient dans la ligne, mesurée ; un joueur à terre, absent ou parti y est grisé. Rien ne se chevauche de
  1280 × 720 à 2560 × 1440 (`tests/test_coop_hud.cpp`).
* Rien de tout cela ne touche la simulation : les choix passent par les trames (`InputFrame`),
  les empreintes de référence ne changent pas.
* Un joueur local n'a pas besoin de compte. Il peut se connecter à son compte dans le salon
  (« Se connecter », jeton gardé en mémoire seulement, jamais écrit) : c'est nécessaire pour
  que l'équipe soit classée (voir § 6).

## 4. Réseau : verrouillage par entrées

### Principe

* **Verrouillage par entrées (lockstep)** : chaque jeu simule le même monde avec les mêmes
  entrées. Seules les entrées circulent (14 octets par joueur et par pas), jamais l'état.
* **Délai d'entrée** `D` : l'entrée lue au pas `t` est jouée au pas `t + D`. `D` est fixé
  au départ par le relais d'après les liaisons mesurées dans le salon :
  `D = clamp(ceil((pire aller-retour + 16 ms) / 8,33 ms), 3, 15)` (3 images ≈ 25 ms sur un
  réseau local). Les pas `0 … D-1` sont vides pour tous.
* **Relais** : il reçoit les entrées de chaque siège, les **ordonne** et diffuse pour chaque
  pas la trame d'équipe complète. Un jeu ne simule un pas qu'avec la trame du relais : tous
  les jeux simulent exactement les mêmes trames.
* **Absence décidée par le relais** : un siège dont la connexion se ferme, ou dont rien n'est
  reçu depuis 3 s, est marqué absent à partir du premier pas non encore diffusé ; ses trames
  sont alors vides avec le drapeau `Standby`, pareil pour tout le monde. La simulation compte
  la veille (60 s = 7 200 pas) : la règle des 60 s est donc dans le déroulement lui-même.
* **Retour** : le jeu qui revient reçoit l'historique des trames et le **rejoue en accéléré
  dans un fil d'exécution à part** (le monde, chargé par le fil principal, est confié à ce fil :
  ni son, ni vibration, ni particule ; une texture demandée hors du fil principal n'est créée
  qu'après, par lui — `ResourceManager::finishDeferred`) ; l'écran montre l'avancement. Puis il
  annonce qu'il est à jour (`CATCHUP_DONE`). Le relais choisit le pas de retour
  `R = dernier pas diffusé + D + 1` et le diffuse (`REJOIN`) ; à partir de `R`, les trames du
  siège portent à nouveau ses entrées. Un retour au-delà de 60 s de veille est refusé.
  2.144 : dans une partie d'équipe dont chaque jeu le sait (`CAPS`), l'absence n'est plus de la veille
  mais une **partie suspendue** (ci-dessous) : aucun pas, aucun rattrapage.

### Partie suspendue (2.144)

Quand la liaison d'un joueur tombe, ou qu'il clique **« Quitter »**, la partie **s'arrête pour toute l'équipe, 60 s
au plus** :

* **Le relais n'avance plus** : il ne donne plus aucun pas tant que le siège est **tenu** (`HOLD`), et n'injecte rien
  pour lui — ni veille, ni trame vide. Chaque autre écran le dit sur la carte **« Partie suspendue »** : qui manque, la
  raison (« a perdu la liaison », « a quitté la partie »), le compte à rebours (« reprise sans lui dans 42 s »), et un
  vrai bouton **« Continuer sans <nom> »** (clavier, manette, souris). Personne ne voit « Liaison perdue ».
* **Le joueur parti garde son monde** : son écran montre **« Liaison perdue »** (ou il revient au salon après
  « Quitter »), son monde reste en mémoire — **un seul**, gardé par `GameServices::keptGame` (la scène entière, par
  `Scene::onDiscard`), libéré à la fin de la fenêtre ou dès qu'une autre partie commence. Il se reconnecte de lui-même
  (toutes les 2 s) ; au salon, **« Revenir dans la partie (42 s) »** le ramène. Le jeu redemande sa place avec son pas
  (`HELLO` étendu : le pas de son monde, celui de sa prochaine entrée, la tentative du `GO`) ; le relais vérifie (sa
  place, tenue ; la même tentative ; ce pas déjà donné) et répond `RESUME` (en jeu) puis `GO` : **tout le monde reprend
  au même pas, avec zéro trame à rattraper** (les pas entre le dernier donné et sa prochaine entrée, s'il y en a, sont
  remplis d'une trame neutre, la même pour tous).
* **Après 60 s, ou « Continuer sans <nom> »** (`SETTLE`, accepté seulement d'un autre siège de l'équipe) : le relais
  **règle le siège au pas où ses trames se sont arrêtées** — ses trames sont la veille de toujours depuis ce pas, la
  même pour tous — et la partie reprend aussitôt sans lui (la simulation le compte parti au bout de ses 60 s de veille,
  comme avant). Son jeu, s'il revient, l'apprend (`END` 7 : « L'équipe a continué sans vous : cette partie ne peut
  plus être rejointe. ») et libère le monde gardé ; jamais un retour depuis le pas 0.
* **Le chrono et les records** : le temps d'une partie est celui de la simulation (`GameWorld::timer`, les pas joués) ;
  pendant la suspension aucun pas n'est joué, donc **aucun temps n'est compté pour personne** — exactement comme une
  pause en solo. Un joueur suspendu ne joue pas non plus : la pause ne donne aucun avantage (personne ne peut bouger, ni
  préparer quoi que ce soit dans le monde, ni le voir avancer). Le replay d'équipe enregistre les mêmes pas que ceux
  joués : il reste exact et vérifiable comme avant.
* **Versions** : `WELCOME` annonce `kFeatureResume` ; un jeu 2.144 répond `CAPS` (`kCapsHold`). Le relais ne suspend que si
  **chaque** jeu de l'équipe l'a dit ; sinon (un jeu plus ancien), la veille d'avant. Un jeu n'envoie le `HELLO` étendu
  qu'à un relais qui l'annonce. Sur un même PC rien ne change ; en réseau local, l'hôte qui part arrête son relais (la
  partie s'arrête pour tous, comme avant).
* Tests : `server/test/coop.test.ts` (« a held game… » : retour dans les 60 s sans trame à rattraper, réglage après
  60 s au même pas pour trois jeux, « Quitter » puis « Continuer sans lui », un jeu sans `CAPS`) et
  `tests/test_coop_net.cpp` (le relais du réseau local : même monde, même empreinte au retour, zéro trame avant son pas ;
  le réglage au même pas pour tous ; `SETTLE`).

### Messages (binaires, little-endian)

Un message = un octet de type puis son contenu. Sur WebSocket : un message binaire par
message ; en réseau local (TCP) : chaque message est précédé de sa longueur (u32).

Une **entrée** est écrite **par rapport à la précédente du même joueur dans le message** : un
octet de masque (bit 0 `held` changé, 1 `pressed` non nul, 2 `released` non nul, 3 `moveX`
changé, 4 `moveY` changé, 5 `flags` non nul, 6 `choice` non nul ; bit 7 interdit), puis
seulement les champs annoncés (`u32` pour les actions, `i8`/`u8` pour le reste). Un pas où
rien ne change coûte **un octet** par joueur. La relecture refuse tout bit d'action inconnu,
tout drapeau autre que `SkipCinematic`/`Standby`, tout choix hors de 1 … 8 et 255, un stick à
-128 ; le relais refuse en plus `Standby` venant d'un jeu.

| Type | Sens | Contenu |
|---|---|---|
| 1 `HELLO` | jeu → relais | `u8 protocole (1)`, `u8 siège voulu (255 : libre ; un retour : le sien)`, chaîne `nom` (u8 longueur + UTF-8, ≤ 24), chaîne `compte` facultative (≤ 64), puis (2.80) `u8 règles` (`kCoopSimulationVersion` ; absent avant 2.80 : 3), puis (2.144, un retour avec son monde, à un relais `kFeatureResume` seulement) `u32 pas`, `u32 prochaine entrée`, chaîne `tentative`. Un salon joue les règles de son premier joueur (l'hôte ; sur le réseau local, celles du PC qui héberge) : un jeu d'une autre version est refusé (`END` 5 « règles », « mettez le jeu à jour »). Un raid vérifie lui-même sa version (empreinte de `GO`, `TITAN_REVISION`). |
| 2 `INPUT` | jeu → relais | `u32 premier pas`, `u8 n (1 … 32)`, `n` entrées |
| 3 `PING` | jeu → relais | `u32 horloge du jeu (ms)`, `u16 dernier aller-retour mesuré (0xFFFF : aucun)` |
| 4 `READY` | jeu → relais | `u8 prêt (0/1)` (salon), puis (2.145, à un relais `kFeatureLevelCheck` seulement) chaîne `empreinte` du niveau pour lequel le joueur est prêt : une autre que celle du salon laisse la place « pas prête » (§ 17) |
| 5 `START` | jeu → relais | (hôte seulement, salon) `u8 nombre de joueurs`, puis (2.145, `kFeatureLevelCheck`) chaîne `empreinte` du niveau que l'hôte voit : une autre ne lance rien, le `LOBBY` est redit (§ 17) |
| 6 `CATCHUP_DONE` | jeu → relais | `u32 dernier pas simulé` |
| 7 `LEAVE` | jeu → relais | — (le joueur quitte : absent tout de suite) |
| 8 `RESULT` | jeu → relais | `u32 pas de la tentative` (en ligne : le relais note l'empreinte des entrées de ces pas ; 2.131 : le siège peut demander « Rejouer ». Avant 2.131, le relais du réseau local prenait ce message pour une erreur et coupait la connexion à la fin de chaque partie) |
| 10 `WELCOME` | relais → jeu | `u8 siège`, `u8 protocole`, puis (2.95) `u8 fonctions` facultatif : 1 la discussion d'un raid, 2 « Rejouer » (2.131, un salon d'équipe), 4 partie suspendue et 8 relance d'un test (2.144), 16 niveau vérifié de `READY` et `START` (2.145, un salon d'équipe, en ligne ou en réseau local) |
| 11 `LOBBY` | relais → jeu | JSON (UTF-8) : sièges (nom, prêt, liaison en ms, connecté), niveau, hôte ; 2.121, en ligne : `visibility` (`public` / `private`) et, à l'hôte seulement, `invited` (les joueurs invités, pour « Annuler l'invitation ») |
| 12 `GO` | relais → jeu | `u64 graine`, `u8 joueurs`, `u8 D`, chaîne `niveau`, chaîne `empreinte`, chaîne `tentative` (UUID) |
| 13 `FRAMES` | relais → jeu | `u32 premier pas`, `u16 n`, puis pour chaque siège ses `n` entrées compactes |
| 14 `PONG` | relais → jeu | `u32 horloge du jeu renvoyée` |
| 15 `REJOIN` | relais → jeu | `u8 siège`, `u32 pas de retour` |
| 16 `END` | relais → jeu | `u8 raison` (0 fin normale, 1 hôte parti, 2 trop long, 3 refusé, 4 retiré d'un test, 5 autres règles de coopération : 2.80, 6 invitation annulée par l'hôte : 2.121, 7 siège réglé sans lui et 8 retour impossible : 2.144) |
| 23 `AGAIN` | jeu → relais | (2.131) `u8 (1 : rejouer, 0 : annulé)`, après son `RESULT` (avant : ignoré) ; jamais dans un raid ni au salon |
| 23 `AGAIN` | relais → jeu | (2.131) `u8 joueurs`, `u8 demandé` (un bit par siège), `u8 parti` (un bit par siège qui n'est plus connecté) |
| 24 `CAPS` | jeu → relais | (2.144) `u8` (1 : il garde son monde et montre une partie suspendue), après `WELCOME` si le relais annonce `kFeatureResume` (4) |
| 25 `SETTLE` | jeu → relais | (2.144) `u8 siège` : « Continuer sans lui » (un siège tenu, jamais le sien) |
| 26 `HOLD` | relais → jeu | (2.144) `u8 n`, puis `n` × (`u8 siège`, `u8 raison` 0 liaison perdue / 1 parti, `u16 secondes restantes`) : les sièges que l'équipe attend |
| 27 `RESUME` | relais → jeu | (2.144) `u32 pas`, `u8 mode` (1 : en jeu tout de suite ; 0 : un retour de raid, rattrapage puis `REJOIN`), avant son `GO` |
| 28 `TEST_RELAUNCH` | jeu → relais | (2.144) l'administrateur d'un test relance (place 0 seulement, `kFeatureRelaunch` 8) |

Le relais refuse (et ferme) tout message mal formé : type inconnu, longueur incohérente,
siège invalide, entrée avec des bits hors des actions enregistrées (21 bits), drapeau autre
que `SkipCinematic`, choix hors de 1 … 8 et 255, pas déjà diffusé ou trop loin devant
(> dernier pas diffusé + 64), plus de 200 messages par seconde. Une partie dure au plus 2 h.

### En ligne : `CoopRoom` (Durable Object)

* `GET /api/v1/coop/invitations` : les salons où l'on m'a invité depuis 2 h (encore ouverts), **une ligne par
  salon** (2.121, § 14), et les invitations d'un administrateur à un test d'Asterion (`raid_tests`).
* `POST /api/v1/coop/rooms` (compte requis) crée un salon (un Durable Object par salon,
  identifiant aléatoire) dont le créateur est l'hôte, pour un niveau donné (2.121 : tout niveau),
  **privé** (par défaut : sur invitation) ou **public** (`visibility`, § 14).
* `POST /api/v1/coop/rooms/{id}/invite {player_id}` : l'hôte invite un **ami accepté**
  (aucun blocage dans un sens ou l'autre) ; l'invité reçoit une notification
  `coop_invite` (une seule par salon : réinviter la rafraîchit). L'hôte l'annule
  (`DELETE /api/v1/coop/rooms/{id}/invitations/{joueur}`, § 14). Entrent l'hôte, les invités et, dans un
  salon public, tout joueur connecté (jamais un joueur bloqué, § 14).
* `GET /api/v1/coop/rooms/{id}/socket` (WebSocket, jeton d'accès dans l'en-tête
  `Authorization`) : le Worker vérifie le compte et l'invitation (ou le salon public), puis passe la connexion au
  salon avec l'identifiant du joueur. Le salon garde tout **en mémoire** (salon, trames,
  historique pour les retours), borné à 2 h de pas, et l'oublie 2 min après la fin.
* Le salon note, pour la fin de la tentative, l'empreinte SHA-256 de toutes les trames
  diffusées et la liste des joueurs connectés à leur compte (`coop_sessions` en D1) : le
  serveur sait ainsi **quelles entrées ont vraiment été jouées et par qui** (§ 6).

### En réseau local

* Un PC du réseau local **héberge** : il fait tourner le même relais (`game/coop/CoopRelay`,
  la même logique que le Durable Object) dans un fil d'exécution, sur le port TCP 47 620, et
  répond aux recherches sur le port UDP 47 621 (`COSMIC-COOP?` → nom de l'hôte, niveau,
  places libres, port TCP). Son propre jeu s'y connecte comme les autres (127.0.0.1).
* Les autres PC cherchent les parties (diffusion UDP sur le réseau local) ou entrent
  l'adresse de l'hôte. Aucun serveur, aucun compte n'est nécessaire.
* Le relais du PC hôte (`game/coop/LanHost`) vit tant que la connexion de son propre jeu
  (`NetCoopLink::keepAlive`) : du salon jusqu'à la fin de la partie — et des parties relancées par
  « Rejouer » ; quand l'hôte quitte le salon, les autres le voient (« Le salon est fermé »).

### Rejouer ensemble (2.131)

À la fin d'une tentative (niveau fini ou toute l'équipe à terre), en ligne et en réseau local, le bouton **« Rejouer »**
est un **interrupteur** : cliqué, le joueur est en attente — le bouton dit « En attente… (1/2) » et « cliquer pour
annuler » — et un nouveau clic annule. Chaque joueur voit qui est prêt (une coche et « Prêt à rejouer » à côté de son
nom, mesurés : le nom garde la place qui reste) et qui est parti (« a quitté le salon »). Dès que **tous** les joueurs ont
cliqué, le **relais** relance lui-même le même niveau pour les mêmes sièges : un nouveau `GO` (une nouvelle tentative, sa
graine, son délai d'entrée mesuré de nouveau), les pas depuis le premier ; chaque jeu passe directement dans la nouvelle
partie avec la même connexion (`NetCoopLink` vide ses trames, `CoopLink::takeRestart`), sans salon ni nouvelle salle.
Clavier, manette et souris : le bouton a le focus à la fin de la tentative.

* **« Quitter le salon »** (le troisième bouton) quitte la salle : la connexion se ferme, les autres le voient aussitôt
  (« Lyra a quitté le salon : l'équipe ne peut plus rejouer ensemble. ») et leur « Rejouer » est grisé (le focus passe
  sur « Quitter le salon »). Un joueur qui se déconnecte compte de même ; son éventuelle demande disparaît avec lui. En
  réseau local, si l'hôte quitte, son relais s'arrête : « Le salon est fermé ».
* **Ne jamais croire le jeu** : le relais n'accepte `AGAIN` que d'un siège de la salle, partie commencée, salon
  d'équipe (jamais un raid ni un test) et **après le `RESULT` de ce siège** (avant : ignoré) ; un message mal formé ferme
  la connexion. La nouvelle tentative a son propre identifiant et sa propre ligne `coop_sessions` (mêmes comptes) : son
  temps et ses records sont valables comme ceux d'un nouveau salon (§ 6, § 13). Les spectateurs d'un ami (§ 11) de la
  tentative finie sont prévenus qu'elle est finie.
* **Versions** : un relais d'avant 2.131 n'annonce pas la fonction (`WELCOME`) : le bouton garde l'ancien comportement
  (retour au salon). Un jeu d'avant 2.131 ignore `AGAIN` ; son joueur qui clique « Rejouer en équipe » retourne au salon,
  ce que les autres voient comme un départ. Sur un même PC, rien ne change : la nouvelle tentative part aussitôt.
* Affichage et réseau seulement : aucune règle du jeu ne change, les replays restent exacts (`tests/test_coop_again.cpp`,
  `server/test/coop.test.ts`).

## 5. Replays d'équipe (format CPRP 5)

Un replay d'équipe est un replay CPRP de **format 5** : le format 3 du joueur 1 (trajectoire,
événements, entrées, empreintes d'état), puis une **section d'équipe** :

| Champ | Type | Notes |
|---|---|---|
| team_size | u8 | 2 ou 3 |
| coop_version | u16 | `kCoopSimulationVersion` |
| flags | u8 | bit 0 : équipe incomplète (un joueur parti) |
| revives | u8 | réanimations utilisées (0 … 2) |
| pour chaque autre joueur (2 … team_size) : | | |
| · frame_count, event_count | u32, u32 | sa trajectoire et ses événements (mêmes formats qu'au joueur 1) |
| · frames, events | | 12 et 8 octets chacun |
| · runs | u32 + runs × 18 octets | ses entrées, mêmes plages répétées que le joueur 1, autant de pas |

Les empreintes d'état (toutes les 0,5 s) portent sur **toute l'équipe**. Nouveaux
événements : `Revive = 15` (arg : joueur relevé), `Regroup = 16` (retour dans le cadre),
`Standby = 17` (veille), `Return = 18` (retour de veille), `Gone = 19` (parti).

Le lecteur de replays rejoue l'équipe et suit **un joueur au choix ou toute l'équipe**.

## 6. Classements Duo et Trio

Ce paragraphe décrit les classements **à la progression** des niveaux **EXTRÊME** (la course à la vérification).
Depuis 2.121, les autres niveaux ont des classements Duo et Trio **au temps** (§ 13), selon les mêmes principes
(jamais mélangés, une équipe = ses joueurs exacts, chaque joueur confirme, replay vérifié).

* Solo, Duo et Trio ne se mélangent **jamais** : `coop_runs.size` vaut 2 ou 3 et chaque
  tableau est lu pour une taille. Les records solo (`race_runs`) ne sont pas touchés : ils
  restent **tous** valides.
* **Une équipe = ses joueurs exacts** : `team_key` = identifiants des joueurs triés, joints
  par `+`. Changer un joueur fait une autre équipe. La place d'un tag de clan facultatif est
  prévue (`clan_tag`, vide).
* **Progression** = celle du joueur le plus avancé : itinéraire = le plus loin atteint par
  l'un des joueurs ; boss et embuscades = ce que l'équipe a fait (événements du joueur 1,
  identiques pour tous puisque le monde est commun). Classement : score décroissant, puis
  équipe complète avant incomplète, puis moins de réanimations, puis la plus tôt vérifiée.
* **Vérification** (comme en solo : cohérence et vraisemblance, sans re-simulation) : le
  serveur lit le replay d'équipe et vérifie **la trajectoire de chaque joueur** (départ,
  niveau, déplacements possibles ; sauts permis seulement aux réanimations, retours dans le
  cadre et retours de veille), le nombre de réanimations (≤ 2), une seule chute par joueur
  sans réanimation, la cohérence des entrées de chaque joueur (autant de pas que le joueur
  1), la fin du niveau. Pour une partie en ligne, l'empreinte des entrées doit être celle
  que le relais a notée (`coop_sessions`) : les entrées ont vraiment été jouées.
* **Chaque joueur confirme avec son propre compte** (`POST /coop/attempts/{tentative}/confirm`,
  depuis son propre jeu, à la fin de la tentative ; une confirmation peut arriver avant
  l'envoi) : l'hôte ne peut pas inscrire quelqu'un à son insu. La tentative n'est classée que
  lorsque **chaque joueur de l'équipe est connecté à son compte** et l'a confirmée ; une équipe
  avec un joueur sans compte peut jouer, mais n'est pas classée (le jeu le dit).
* Routes : `POST /coop/runs` (déclaration : niveau, tentative, temps, boss, vagues, mode
  `online` / `lan` / `same_pc`, joueurs par siège ; en ligne, la liste doit être celle que le
  relais a notée), `PUT /coop/runs/{id}/replay` (le replay d'équipe ; le serveur calcule le
  score), `GET /coop/board?size=2|3&kind=…&level_id=…` (le classement ; 2.85 : chaque ligne
  donne `comment_count`), `GET /coop/runs/{id}/replay` (le replay d'une tentative classée),
  `GET` / `POST /coop/runs/{id}/comments` (2.85 : ses commentaires, fil `coop:<tentative>`,
  [API.md § 8.9 decies](online/API.md)). Tables : migration
  `server/migrations/0140_coop.sql` (`coop_sessions`, `coop_runs`, `coop_run_members`,
  `coop_confirms`).
* Sur un même PC, seul le joueur 1 a son compte dans le jeu : une partie à plusieurs sur un
  même PC n'est donc pas classée tant que les autres joueurs ne peuvent pas se connecter à leur
  compte dans le salon (voir § 8). Il en va de même au temps (§ 13).

## 7. Sécurité

* Aucune donnée du client n'est crue : les entrées sont validées par le relais (bits,
  drapeaux, choix, pas, débit), le score est recalculé par le serveur depuis le replay, les
  membres d'une équipe sont ceux qui ont confirmé avec leur compte, et en ligne le relais
  atteste les entrées jouées.
* Aucun secret dans le dépôt ni dans le jeu : le salon en ligne n'utilise que le jeton de
  session du joueur ; le réseau local n'a ni compte ni secret.
* Le relais en ligne ne garde rien d'autre que le salon en cours, en mémoire ; seule
  l'empreinte des trames et la liste des joueurs vont en D1 pour la vérification.
* Localisation : aucune. Le réseau local n'expose que le nom choisi par l'hôte.

## 8. Limites connues

* **Connexion d'un invité sur un même PC** : le salon ne permet pas aux joueurs 2 et 3 de se
  connecter à leur propre compte. Depuis 2.47, un compte ne s'ouvre que depuis **son propre
  ordinateur** (`bindAtLogin`) : le connecter sur le PC d'un ami le lierait à ce PC, ou serait
  refusé. Une partie sur un même PC reste donc hors classement (elle se joue normalement, le
  salon le dit avant de jouer et le jeu à la fin) ; pour être classée, une équipe joue en
  réseau local ou en ligne, chacun sur son PC avec son compte. Changer cette règle demande une
  décision sur la liaison compte-ordinateur (par exemple une confirmation depuis le PC du
  joueur), hors de cette étape.
* Le cadre de la règle « hors de l'écran » est celui d'un écran 16:9 ; sur un écran plus étroit,
  un joueur peut sortir de l'image affichée un peu avant que la règle ne le compte hors du cadre.
* 2.121 — **Salons publics** : la liste lit ce que chaque salon écrit de lui-même (`coop_rooms`, mis à jour à chaque
  changement et toutes les 30 s tant que quelqu'un y attend) ; un salon que son objet durable a perdu disparaît de
  la liste au bout de 90 s au plus (avant, on peut le voir et ne pas y entrer : « Salon introuvable »). Les
  blocages sont vérifiés à chaque entrée contre les joueurs présents à cet instant : deux joueurs qui se sont
  bloqués et entrent dans la même seconde dans un salon public pourraient s'y croiser (rare : le second à entrer
  après l'autre est refusé). Le réseau local n'a pas de salons publics : sa liste des parties (UDP) montre déjà à
  tous les PC du réseau les parties hébergées.
* 2.121 — **Verrous de la campagne** : en ligne et en réseau local, l'**hôte** choisit le niveau parmi ceux que sa
  progression a ouverts (comme en solo) ; un invité joue le niveau du salon même s'il ne l'a pas encore ouvert chez
  lui.
* 2.121 — **Au temps**, seul un niveau **terminé** est classé ; la vérification, comme en solo, est une vérification
  de cohérence et de vraisemblance du replay d'équipe (sans re-simulation).
* Le relais en ligne d'une équipe de 2 ou 3 garde la partie en mémoire : si Cloudflare déplace
  l'objet durable pendant une partie (rare), la partie s'arrête pour toute l'équipe. (2.74 : celui
  d'une instance de raid la stocke et la retrouve, voir § 10.) Depuis 2.74, quand plus personne n'est
  en jeu, les pas s'arrêtent : le relais (en ligne comme en réseau local) ne donne plus de trames de
  veille à personne jusqu'à la limite de 2 h.

## 9. Niveaux EXTRÊME de la communauté (2.63.5)

2.121 : tous les niveaux de la communauté (EXTRÊME ou non) se jouent en coopération, avec les mêmes règles de
version (§ 12) ; ce paragraphe reste vrai pour chacun.

* **Le salon** proposait « Campagne / Communauté » (2.145 : une seule liste, « Choisir le niveau », § 17). La
  communauté, ce sont les niveaux installés depuis NIVEAUX EN LIGNE (2.121 : EXTRÊME ou non) dont la copie est
  **la version publiée** (son empreinte de
  jeu `fingerprintGameplay` est celle de la version) : titre, auteur, version (`game/coop/CoopLevels`). La page
  d'un niveau EXTRÊME de NIVEAUX EN LIGNE a « Jouer en coop » : elle télécharge la version courante si besoin
  et ouvre le salon sur ce niveau.
* **Le niveau d'un salon** : `source` `campaign` (`id` = niveau du jeu) ou `community` (`id` = identifiant en
  ligne, `version` = version publiée), et son empreinte `hash`. Le LOBBY (JSON) donne `source`, `version` et, en
  ligne, `size` (taille du paquet). En ligne, `POST /coop/rooms` vérifie qu'un niveau de la communauté est
  publié (2.121 : EXTRÊME ou non) et que `hash` est l'empreinte de cette version (sinon 409) ; le titre vient du
  serveur (2.145 : celui d'un niveau de la campagne aussi, quand le serveur le connaît).
* **Le même niveau pour tous** : un invité qui n'a pas le niveau dans cette version (même identifiant, même
  version, même empreinte) ne peut pas se dire « Prêt » ; il le reçoit d'abord, avec sa progression :
  * en ligne, depuis Cosmic Online (`GET /community/levels/{id}/package?version=N`, SHA-256 de l'en-tête
    `x-content-sha256` vérifié) ;
  * en réseau local, **par la liaison** (sans Internet) : `PACKAGE_ASK` (9, jeu → relais, `u32 position`) et
    `PACKAGE_PART` (17, relais → jeu : `u32 taille totale` (0 : aucun paquet), `u32 position`, 32 octets de
    SHA-256 du tout, puis au plus 48 Kio). Le PC hôte envoie le paquet qu'il a téléchargé, lu par le fil du relais
    (16 Mio au plus) ; les parties arrivent dans l'ordre, une demandée après l'autre ; le relais ferme une demande
    hors du paquet ou après le départ. Sans paquet chez l'hôte, l'invité le télécharge depuis Cosmic Online ;
    sinon un message clair le dit.
  * Le paquet est vérifié hors du fil principal (taille, SHA-256), puis installé comme tout paquet
    (`PackageImporter`) ; son empreinte de jeu doit être celle du salon, sinon il est retiré et la partie ne peut
    pas commencer. Au départ (`GO`), chaque jeu retrouve encore le niveau par identifiant, version et empreinte.
* **Classements** : `kind=community`, par version (`c:{id}:{version}`), Duo et Trio sur la page du niveau et à
  la fin de la partie. Les points de clan ne comptent que les niveaux officiels (inchangé).
* La partie elle-même ne change pas : `kCoopSimulationVersion` reste 1.

## 10. Jusqu'à 8 joueurs : les instances de raid (2.65, phase 2 des raids)

La même pile sert les instances des raids de clan (docs/RAIDS.md) : `coopnet::kMaxPlayers` et
`GameWorld::kMaxTeam` passent à **8**, la coopération d'un niveau reste à 2 ou 3
(`coopnet::kMaxCoopPlayers` dans le relais du réseau local, `MAX_PLAYERS` du `CoopRoom`). Rien ne
change pour une équipe de 2 ou 3 : mêmes règles, mêmes empreintes (`kCoopSimulationVersion` reste 1).

Le relais a un **mode raid** (`CoopRelay::setRaid`, `RoomInfo.raid` du `CoopRoom`) : 8 sièges,
n'importe quel siège lance, les sièges que personne ne tient reçoivent des trames `Vacant`
(drapeau 4, relais seulement), un joueur peut prendre un siège libre en cours de partie (rattrapage
puis `REJOIN`), un siège absent depuis 60 s est libéré, et `RAID_STATE` (18) donne l'état de la
branche à un pas. Le monde a un **mode raid** (`GameWorld::setRaidMode`) : sièges libres
(`Presence::Vacant`), pas de cadre d'équipe (chacun sa caméra), et `carryOf` / `restoreMember` pour
passer d'une zone à l'autre.

2.74 (phase 7 des raids, docs/RAIDS.md §15) : en mode raid, le relais **stocke sa partie** chaque seconde
(historique par parts de 4 s, sièges, états de la branche) et la retrouve après un redémarrage de l'objet
durable ; il garde la partie 60 s quand tous les liens tombent (sièges libérés à l'horloge quand personne ne
joue) ; une seconde connexion du même compte reprend sa place ; le jeu se reconnecte seul pendant ces 60 s
(`NetCoopLink::connectionLost`, `raid::Reconnect`). La coopération à 2 ou 3 ne change pas.

## 11. Regarder un ami en coopération en ligne (SOCIAL › Amis › « Regarder »)

« Regarder » ne suivait que la partie solo d'un ami (docs/online/API.md §8.7 bis). Un salon de coopération en ligne
(comme une instance de raid, docs/RAIDS.md §45) se regarde désormais **sur son relais** (`server/src/spectateRooms.ts`,
docs/online/API.md §8.7 ter) :

* **SOCIAL › Amis** : « **En coopération · <niveau>** » (le titre d'un niveau de la campagne vient du serveur, jamais
  de celui que le jeu de l'hôte a donné à son salon ; celui d'un niveau de la communauté est celui de sa version
  publiée) et « Regarder ».
* **Le serveur trouve le salon** depuis `coop_sessions` (la partie commencée, ses comptes par siège, depuis moins de 2 h),
  puis le salon confirme que l'ami y joue ; il donne une clé de spectateur (15 s, renouvelée toutes les 4 s avec les
  mêmes vérifications que la partie solo) et la socket qui regarde : `WELCOME` avec le siège `0xFE`, `GO`, l'historique,
  chaque pas. Elle n'envoie aucune entrée, ne prend aucun des 3 sièges, n'écrit jamais `RESULT` (l'empreinte des
  entrées pour le classement reste celle des joueurs), ne reçoit jamais le `LOBBY` (les comptes des sièges) ; son
  `HELLO` dit ses règles de coopération : d'autres que celles du salon sont refusées (`END` 5, « mettez le jeu à jour »).
* **Le spectateur** (`ui/screens/RoomSpectateScene.cpp`) a besoin du même niveau dans la même version (la campagne par son
  empreinte classée, la communauté installée dans la version du salon, son empreinte de jeu vérifiée ; sinon il le dit, et
  propose NIVEAUX EN LIGNE). Il rejoue la partie depuis son début (`GameWorld` à N joueurs, la graine du `GO`, sans son),
  puis la suit en direct. La caméra commune de l'équipe cadre tout le monde : ici elle **suit l'ami**, adoucie ; **◀ ▶**
  (Q / E, LB / RB) passent à ses coéquipiers qui laissent leurs amis les regarder (« Joueur N » sinon), **« Caméra
  libre »** (flèches, stick, molette). Le panneau d'équipe et les noms au-dessus des joueurs comme dans la partie.
  Niveau terminé, échec, salon vidé, ami parti : il le dit, puis revient à SOCIAL après 6 s.
* **En réseau local** : pas de serveur, donc rien à regarder de cette façon (le relais d'un PC du réseau local ne connaît
  pas les amis de Cosmic Online).

**Tests.** `server/test/spectateRooms.test.ts` : la liste d'amis (le titre du serveur), la clé, la socket qui reçoit
l'historique puis chaque pas, mêmes trames que les joueurs ; ses `INPUT`, `START`, `READY`, `CATCHUP_DONE`, `RESULT`
sans effet (deux sièges, rien de noté) ; les joueurs ne reçoivent rien de nouveau ; refusé à un inconnu, à une clé ou un
salon qui ne sont pas les bons, réglage décoché (la socket ouverte se ferme aussitôt), présence masquée, blocage dans un
sens ou dans l'autre, blocage avec un coéquipier ; « Joueur 2 » pour un coéquipier qui ne se laisse pas regarder ; un
salon pas commencé, un jeu d'autres règles ; la fin dite quand le salon se vide.

## 12. Tous les niveaux en coopération (2.121)

* **Le salon** (« COOPÉRATION ») propose **tous les niveaux** (`game/coop/CoopLevels`, `findCoopLevels`) :
  * **Campagne** : chaque planète dans l'ordre où le solo les joue (`ContentDatabase::campaignPlanets`), ses niveaux
    dans leur ordre, chacun avec son mode (« EXTRÊME · progression » ou « au temps »). Le choix d'un niveau montre
    un titre par planète, puis ses niveaux.
  * **Communauté** : les niveaux installés depuis NIVEAUX EN LIGNE (EXTRÊME ou non) dont la copie est **la version
    publiée** (même règle qu'au § 9), par nom, avec leur auteur et leur version. La page d'un niveau de NIVEAUX EN
    LIGNE a « Jouer en coop… » pour chacun.
* **Verrous** : un niveau de la campagne est verrouillé comme en solo, par la progression de **ce PC**
  (`coopLockReason` : planète pas encore ouverte, ou niveau précédent de la planète à terminer ;
  « Tout débloquer : planètes et niveaux » les ouvre) ; il est montré grisé avec la raison, jamais choisi. **Décision** : en
  ligne et en réseau local, c'est donc la progression de l'**hôte** qui compte (c'est lui qui choisit) ; un invité
  joue le niveau du salon, qu'il l'ait ouvert ou non. Un niveau de la communauté n'est jamais verrouillé.
* Le niveau est toujours le même pour toute l'équipe (même version, même empreinte : § 9 pour la communauté, la
  même empreinte classée pour la campagne) ; la simulation ne change pas (`kSimulationVersion`,
  `kCoopSimulationVersion` inchangés par ce paragraphe).
* **Passages qui se ferment** (§ 1) : `tests/test_coop_passages.cpp` vérifie chaque arène de **chaque niveau de la
  campagne** (plus seulement des niveaux EXTRÊME), à 2 et à 3 joueurs. L'arène du boss Thornwarden de
  `sylvanox_01` (`o351`), qui « ne démarrait pas » sous cet audit, était une limite du test : elle commence 48 px après
  sa porte, et le test posait le premier joueur 40 px après la porte, donc dans le couloir ; posé dans l'arène (ou en y
  marchant, test dédié), elle démarre et sa porte attend l'équipe comme les autres.

## 13. Classements Duo et Trio au temps (2.121)

* Un niveau **EXTRÊME** garde ses classements **à la progression** (§ 6). **Tout autre niveau** (campagne ou
  communauté) a un classement Duo et un classement Trio **au temps**, comme le classement solo d'un niveau, sans
  jamais s'y mélanger ni se mélanger entre eux (`coop_time_runs.size` vaut 2 ou 3, tables à part : les records solo
  ne changent pas).
* **Une équipe = ses joueurs exacts** (`team_key`, comme au § 6) ; chacun de ses temps est classé une fois que
  **chaque joueur l'a confirmé avec son propre compte** (`POST /coop/attempts/{tentative}/confirm`, depuis son jeu) ;
  le classement garde le meilleur temps de chaque équipe.
* **Seul un niveau terminé** est classé. Le jeu de l'hôte (le joueur 1 sur un même PC) déclare le temps
  (`POST /coop/times`) puis envoie le replay d'équipe (`PUT /coop/times/{id}/replay`) ; **le serveur ne croit rien du
  jeu** : il vérifie le replay comme une tentative d'équipe (trajectoire et entrées de chaque joueur, version du
  niveau et des règles de coopération, temps égal à la durée du replay, jamais sous le minimum du niveau ni au-delà
  de sa limite, fin du niveau atteinte ; en ligne, les entrées sont celles que le relais a données et les joueurs
  ceux qu'il a notés) — [API.md § 8.9 octies bis](online/API.md#89-octies-bis-coopération--salons-invitations-classements-duo-et-trio-262-2121).
* **Versions** : un classement est celui d'**une version** du niveau — un niveau de la campagne par son empreinte
  classée (avec les révisions qu'il a gardées, « Garder les records », comme le solo), un niveau de la communauté par
  sa version publiée (`c:<niveau>:<version>`). Les records de versions incompatibles ne se mélangent jamais ; une
  révision retirée se lit encore, sans nouveaux temps.
* **Où les voir** : à la fin d'une partie d'équipe (la meilleure équipe, la place de la sienne, « Classement Duo /
  Trio » ouvre « CLASSEMENT AU TEMPS ») ; dans CLASSEMENTS, onglet NIVEAU d'un niveau qui n'est pas EXTRÊME :
  **Solo / Duo / Trio** ; sur la page d'un niveau de la communauté (Duo et Trio, chacun ouvre son classement). Le
  replay de chaque temps classé se regarde (▶).
* Tables : migration `server/migrations/0271_coop_times.sql` (`coop_time_runs`, `coop_time_members` ; les
  confirmations restent `coop_confirms`).

## 14. Les salons en ligne : une invitation par salon, public ou privé (2.121)

* **Une invitation par salon et par invité** (`coop_invitations`, migration `0270_coop_rooms.sql`) : réinviter un ami
  **rafraîchit** son invitation (sa date) et sa notification (`coop_invite`, remise en non lue, jamais une
  seconde). « Invitations reçues » lit cette table — plus les notifications — et ne montre que les salons encore
  ouverts qui invitent encore le joueur, une ligne chacun (avec ses places : « 1/3 joueurs », ou « partie commencée :
  revenir »).
* **Annuler une invitation** : dans le salon, l'hôte a « Annuler l'invitation » à côté de chaque ami invité (sur la
  place libre qui l'attend, et dans « Inviter un ami ») ; `DELETE /coop/rooms/{salon}/invitations/{joueur}`. Le salon
  oublie l'invitation (`/uninvite` du `CoopRoom`) : l'invité ne la voit plus (ni sa notification), ne peut plus
  entrer avec elle, et s'il était déjà dans le salon, il en sort aussitôt (`END` 6 : « L'hôte a annulé votre
  invitation. »). Une fois la partie commencée, une invitation ne s'annule plus. Corrigé au passage : un joueur qui
  quittait le salon avant la partie décalait les places suivantes sans que le relais le sache (leurs messages
  étaient ignorés, puis la liaison coupée au bout de 3 s) ; chaque liaison retrouve maintenant sa place.
* **Public ou privé** : l'hôte choisit « Privé » (par défaut : sur invitation seulement) ou « Public » en créant le
  salon, et le change dans le salon tant que la partie n'a pas commencé (`PATCH /coop/rooms/{salon}`) ; tous les
  joueurs du salon le voient. Un salon **public** est listé pour tout joueur connecté dans **« Salons publics »**
  (`GET /coop/rooms/public`, relu toutes les 5 s) : le niveau, l'hôte, les places prises sur 3, son mode
  (« EXTRÊME · progression » ou « au temps », « Communauté v3 ») ; un salon complet ou commencé n'y est plus.
  N'importe quel joueur connecté y entre tant qu'il n'est ni complet ni commencé. Un salon d'une autre version des
  règles de coopération, ou d'une autre version d'un niveau de la campagne, est montré grisé avec la raison (« autre
  version… : mettez le jeu à jour »).
* **Blocages** : deux joueurs dont l'un a bloqué l'autre ne voient jamais leurs salons respectifs (ni celui où
  l'autre est assis) et n'y entrent jamais ; vérifié par le Worker à la liste et à chaque entrée (`enterRoom`), le
  salon ne laissant entrer un joueur ni invité que sur la parole du Worker (`x-coop-public`, jamais un en-tête du
  jeu). La route du salon d'une équipe ne mène jamais au relais d'un raid ou d'un test.
* **Limites de débit** : `coop_room` (30 salons / h), `coop_invite` (60 invitations ou annulations / h), `coop_write`
  (120 changements / h), `reads` pour les listes ([API.md § 3](online/API.md#3-limites-de-débit)).
* **Invitations d'un administrateur** (tests d'Asterion ou de L'Horloger, [RAIDS.md § 30](RAIDS.md#30-tester-avec-des-joueurs-invités-280)) :
  elles arrivent aussi dans « Invitations reçues » (`raid_tests` de `GET /coop/invitations`), en tête, avec
  « Accepter et rejoindre » (la même vérification d'empreinte que leur fenêtre) et « Refuser », et le temps qui
  reste ; accepté, le test s'ouvre par-dessus le salon, qui revient à sa fin. Chaque carte nomme son raid
  (« Test d'Asterion », « Test de L'Horloger »). Le message en jeu dit où répondre (COOPÉRATION ou NOTIFICATIONS).
  La livraison a été vérifiée de bout en bout (création, notification, messages non lus, liste, réponse :
  `server/test/coopRooms.test.ts`).
* **Prévenu tout de suite, même en pleine partie (0305)** : inviter un ami dans un salon (comme un test d'un
  administrateur ou un raid de clan) note l'heure de l'invitation sur son compte (`players.invited_at`, migration
  `0305_invitation_pulse.sql`). Son jeu la demande toutes les 4 s tant qu'il joue (15 s quand il est absent) par
  `GET /invitations/pulse` — une seule lecture de D1, celle de la session, sans écriture ni limiteur en base (limite
  en mémoire : 40 / min par joueur, 300 / min par adresse) — et ne relit les invitations (`GET /coop/invitations`)
  que quand elle a changé. Pendant une partie (seul, en équipe ou en raid), l'invitation s'affiche dans un
  **bandeau compact** en haut de l'écran, à la première place libre du HUD mesuré de la scène (jamais sur un bloc du
  HUD, Nova ou le boss ; aucun pendant une cinématique, une histoire, une carte du didacticiel, la pause ou la fin :
  il attend, son temps ne compte pas). Il dit comment répondre : la pause a alors une ligne **« Invitation reçue »**
  (« Invitations reçues (n) ») au-dessus de QUITTER, qui ouvre « INVITATIONS REÇUES » : les tests (« Quitter la
  partie et rejoindre », « Refuser »), les salons d'amis (« Quitter la partie et rejoindre », « Plus tard ») et les
  raids de clan (« Quitter la partie et voir le raid », « Ignorer »). Rejoindre quitte la partie comme QUITTER ; un
  test de l'éditeur et le didacticiel ne se quittent pas ainsi (refuser et « Plus tard » y restent possibles). Un
  serveur sans cette route (404) garde les lectures plus lentes (30 et 60 s). Vérifié par
  `server/test/invitationPulse.test.ts` et `tests/test_invitations.cpp`.

## 15. Changer le niveau d'un salon en ligne (0305)

Dans un salon **en ligne** dont la partie n'a pas commencé, l'hôte **et tout administrateur du jeu assis dans le
salon** ont « Choisir le niveau » (2.145, § 17 ; avant : « Changer de niveau… » et les onglets Campagne et
Communauté) : la liste des niveaux s'ouvre, et le niveau choisi devient celui du salon pour tous ses joueurs. En
réseau local, le niveau suit le PC qui héberge (2.145 : chacun y redit « Prêt » aussi).

* **Côté serveur** : `PATCH /coop/rooms/{salon}` avec `{level}` (le même objet qu'à la création : `source`, `id`,
  `hash`, `title`, `version` pour un niveau de la communauté), vérifié comme à la création (`readRoomLevel` : un
  niveau de la communauté doit exister, publié, dans cette version et avec cette empreinte ; son titre, sa taille et
  « EXTRÊME » viennent du serveur ; jamais un raid ni un test). Refusé à un joueur qui n'est pas dans le salon (404),
  à un invité qui n'est ni l'hôte ni administrateur (403 `NOT_ROOM_HOST`), une fois la partie commencée (409
  `ROOM_STARTED` : « La partie a déjà commencé : le niveau ne change plus. »). Seul l'hôte change la visibilité.
* **Le salon** (`CoopRoom`, route `/level`) remplace son niveau, **remet « Prêt » à zéro** pour chaque place et
  l'annonce à tous (`LOBBY` : niveau, empreinte, titre, source, version, taille) ; la ligne du salon en base suit
  (titre, niveau, empreinte : liste des salons publics, « Invitations reçues » et leurs notifications). La partie,
  ses `GO`, ses tentatives et ses classements Duo / Trio (EXTRÊME ou au temps) sont ceux du nouveau niveau.
* **Dans le jeu**, chaque joueur voit le niveau du salon — l'hôte aussi — et le télécharge s'il lui manque (Cosmic
  Online) ; « Je suis prêt » attend qu'il soit là, et « Lancer » de l'hôte aussi.
* **Journal de l'administration** : un administrateur qui change le niveau du salon d'un autre joueur y laisse une
  ligne (`admin_coop_level_changed`, filtre « Coop » de ADMINISTRATION › Journal : « a changé le niveau du salon de
  … : « ancien » → « nouveau » »). L'hôte qui change son propre salon n'y est pas.
* Vérifié par `server/test/coopRoomLevel.test.ts` (l'hôte, l'administrateur assis, l'invité refusé, l'étranger,
  la validation, après le lancement, le journal, la liste publique) et `tests/test_coop_lobby.cpp` (qui voit le bouton :
  l'hôte, un administrateur assis — jamais un invité, un spectateur, le réseau local, un salon commencé — ; le corps
  envoyé, campagne ou communauté avec sa version).

## 16. Ce qui concerne votre écran (2.142.2, affichage seulement)

Dans une équipe (coopération ou raid), un message du monde lié à un endroit — la phase, la rage ou la chute d'un boss,
une embuscade qui commence ou se termine — ne s'affiche que sur l'écran qui voit cet endroit (`GameWorld::seenHere` :
la dernière vue dessinée, 48 pixels de marge ; le début d'un combat de boss et sa chute aussi pour le joueur qui est dans
son arène). Son son et son éclair suivent la même règle. L'éclair rouge d'un coup ne colore que l'écran du joueur touché,
et jamais pour le contact d'une aura (le cœur d'une aura d'aimant, un cercle de feu, une marée de lave, un mur ou une haie
de ronces : `DamageInfo::lasting`). Seul, rien ne change. Rien de tout cela n'entre dans la simulation : les empreintes ne
changent pas.

## 17. Choisir le niveau : un seul bouton, le niveau en haut pour tous (2.145)

Le niveau de l'équipe s'affiche **en grand, en haut du salon**, pour tout le monde : son aperçu (l'image du niveau,
`LevelThumbnails`, celle de sa planète le temps qu'elle vienne), son nom, d'où il vient (« Campagne · planète »,
« Communauté · version N · par auteur »), le badge EXTRÊME, sa difficulté calculée, **votre record solo**, ses boss,
comment l'équipe est classée. Dans un salon (réseau local ou en ligne), c'est **toujours le niveau du salon** — jamais
le choix de ce PC pendant la connexion —, avec, s'il manque ici, comment il arrive (téléchargement, installation) ou
pourquoi pas.

* **« Choisir le niveau »** (à droite du bandeau) pour qui choisit : seul ou sur un même PC, toujours ; en réseau
  local, le PC qui héberge ; en ligne, l'hôte ou un administrateur assis dans le salon (§ 15). Les autres voient
  « Choisi par l'hôte » et son nom. Le bouton ouvre **une seule liste** : la campagne planète par planète (un niveau
  verrouillé comme en solo, avec sa raison, jamais choisi), puis la communauté ; EXTRÊME est une **étiquette** de la
  ligne, jamais une liste à part. Une **recherche** (nom, planète, auteur, « EXTRÊME », sans accents ni majuscules),
  le niveau actuel **marqué « actuel » et sélectionné** à l'ouverture, et à droite le niveau regardé (aperçu, faits).
  Une ligne choisie (A, Entrée, un clic) ou « Choisir ce niveau » le prend ; « Annuler », B ou Échap ferme sans rien
  changer. Clavier, manette et souris ; la fenêtre ouverte prend **toutes les entrées** (rien derrière ne réagit).
* **Le choix se garde** par sa clé (`coopLevelKey` : `campaign:<id>`, `community:<id en ligne>:<version>`), jamais
  par sa ligne : une liste relue (un niveau installé) ne le déplace plus. Le jeu **retient le dernier choix**
  (`Progression::coopLevel`, gardé par la migration de compte) et le reprend à l'ouverture du salon.
* **Ce qui rendait le choix peu fiable**, corrigé :
  * les gâchettes (LB / RB, Q / E) tournaient **deux barres d'onglets à la fois** : le mode et « Campagne /
    Communauté », qui changeait le niveau (souvent pour aucun) — il n'y a plus qu'une barre ;
  * parcourir « Communauté » changeait déjà le niveau, et revenir sur « Campagne » donnait son premier niveau ;
  * le salon ne terminait jamais son image (`UIContext::end`) : **les flèches, la croix et le stick de la manette
    ne déplaçaient pas le focus** — un niveau de la liste ne s'atteignait qu'à la souris ;
  * la liste ouverte ne donnait pas le focus au niveau actuel (chemin d'identifiant faux) et laissait tout réagir
    derrière elle : la flèche puis A pouvaient tomber sur « Retour » ;
  * en réseau local, changer de niveau **ne remettait pas « Prêt » à zéro** : l'hôte pouvait lancer un niveau
    que l'invité n'avait pas (l'invité était sorti de la partie). Le relais du PC qui héberge (`CoopRelay::setLevel`)
    remet maintenant chaque place à « pas prête » quand le niveau change ;
  * `READY` et `START` ne disaient pas pour quel niveau : un « Prêt » envoyé juste avant un changement, ou un
    « Lancer » pendant le changement, valaient pour le nouveau niveau. Un relais qui annonce `kFeatureLevelCheck`
    (16 ; les salons d'équipe, en ligne et en réseau local, jamais un raid ni un test) lit l'empreinte qu'ils
    portent : un `READY` pour un autre niveau laisse la place « pas prête », un `START` pour un autre niveau ne lance
    rien (le `LOBBY` est redit). Un jeu d'avant les envoie sans empreinte, lus comme avant ;
  * le bouton « Prêt » montrait le dernier souhait du jeu, pas ce que dit le relais : il suit maintenant le `LOBBY` ;
  * « Lancer » restait actif pendant un changement de niveau : il attend que le relais dise le nouveau niveau ;
  * le titre d'un niveau de la campagne venait du jeu de l'hôte (invitations, salons publics, notifications) : le
    serveur prend le nom de sa table `levels` quand il connaît le niveau (`readRoomLevel`).
* Vérifié par `tests/test_coop_lobby.cpp` (clés, recherche, liste ; le salon lui-même : gâchettes, ouverture sur le
  niveau actuel, flèches qui déplacent le focus, fenêtre qui prend les entrées, choix au clavier retenu, rien
  laissé en français à l'audit en anglais), `tests/test_coop_net.cpp` (relais du réseau
  local : « Prêt » remis à zéro, `READY` / `START` d'un autre niveau), `tests/test_progress_merge.cpp` et
  `server/test/coopRoomLevel.test.ts` (salon en ligne : fonction annoncée, `READY` / `START` d'un autre niveau, titre
  du serveur).

## 18. Le salon d'attente : Nova sur chaque carte, l'hôte aussi « Prêt », départ automatique (2.146)

Dans un salon **en réseau local ou en ligne**, chaque carte de joueur montre, de haut en bas et sans rien superposer :
« JOUEUR n », le nom, « vous » / le ping et « hôte », l'état (« Prêt » / « Pas encore prêt »), puis **Nova sur une
plateforme à la couleur du joueur**, et en bas, sur la carte des autres, ce que fait le joueur (« Prêt à partir »,
« Choisit encore… »). Tout est mesuré : le texte du bas d'abord, Nova prend la place qui reste entre lui et l'état
(`LobbyNova::update`, plafond par carte).

* **Le costume actif de chaque joueur** : le vôtre (`cosmeticLook("suit")`), celui des autres lu par le serveur sur
  leur profil (`cosmeticsOf`, champ `suit` de chaque place du `LOBBY` ; rien pour un profil privé ou sans costume :
  les couleurs de la place). Le même costume est porté **pendant la partie** (`coopSeatSkin`, `CoopSeat::suit`). En
  réseau local il n'y a pas de serveur : les couleurs de chaque place, comme avant.
* **Plus de déplacement de Nova dans le salon (2.146.1, choix du propriétaire)** : en 2.146.0, on pouvait faire marcher,
  sauter et tourner son Nova pendant l'attente ; pendant ce temps les touches ne servaient qu'à lui. C'est retiré : les
  touches, la manette et la souris ne servent plus qu'aux boutons du salon. Le message `POSE` (29) reste connu du relais
  et du serveur (un jeu de la 2.146.0 en envoie encore) ; ce jeu n'en envoie plus et ignore ceux qu'il reçoit.
* **« Prêt » fait tourner Nova** et lance des étincelles à la couleur du joueur, sur tous les écrans.
* **L'hôte aussi peut être « pas prêt »** : un jeu de la 2.146 dit `kCapsLobby` (2) dans `CAPS` ; le relais d'un
  salon d'équipe (`kFeatureLobby` = 32 dans `WELCOME`, jamais un raid ni un test) ne compte alors l'hôte prêt que
  sur son `READY`. Quand **tout le monde est prêt** (deux joueurs au moins), le relais lance la partie **3 secondes
  plus tard** (`countdown` dans le `LOBBY`, « Tout le monde est prêt — départ dans 3 ») ; un joueur qui n'est plus
  prêt l'arrête. Il n'y a plus de bouton « Lancer ». Le départ est décidé par le relais (alarme du salon en ligne,
  `CoopRelay::poll` en réseau local), jamais par un jeu.
* **Compatibilité** : un hôte d'avant la 2.146 (sans `kCapsLobby`) garde l'ancienne règle (prêt d'office,
  « Lancer ») ; un relais d'avant (sans `kFeatureLobby`) aussi. Le salon sur un même PC n'a pas ces cartes animées.
* **La place gardée pendant un gel de l'écran (2.146.1)** : le relais (et le serveur en ligne) met dehors une place
  silencieuse depuis `coopnet::kSilenceMs` (3 s). Jusqu'ici seul l'écran envoyait les `PING` (toutes les 500 ms) : un
  écran figé plus de 3 s (une image très longue, la fenêtre déplacée) perdait sa place, « La connexion au relais est
  perdue ». Dans le salon, le fil réseau de `NetCoopLink` envoie lui-même un `PING` quand rien n'est parti depuis
  `kKeepAliveMs` (1 s), tant que l'écran a donné signe de vie depuis moins de `kKeepAliveMaxMs` (20 s) ; jamais en
  partie. Ce `PING` porte l'horloge 0 : son `PONG` ne compte pas dans la mesure du ping.
* Vérifié par `tests/test_coop_net.cpp` (relais du réseau local : hôte pas prêt d'office, compte à rebours, annulé
  par un « plus prêt », départ ; `POSE` transmis, limité, refusé mal formé ; Nova : sauts, plafond, accroupi, tour,
  envois espacés) et `server/test/coop.test.ts` (« coop: the lobby » : même règle en ligne, ancien hôte, costumes,
  profil privé).

## 19. Le compagnon de chaque joueur (2.163, affichage seulement)

* **En partie, chaque joueur a son compagnon** (`docs/COMPANION.md`) qui le suit : celui de ce PC pour son joueur (sur
  un même PC, le joueur 1 seulement), celui des autres tel que leur jeu l'a dit. Dans un raid, chacun voit **le sien**
  seulement (pas en spectateur ni dans un test simulé). Jamais dans la simulation : ni les replays, ni les empreintes,
  ni les classements ne changent.
* **Protocole** : un relais d'un salon d'équipe dit `kFeatureCompanion` (64) dans `WELCOME` ; le jeu envoie alors
  une fois `COMPANION` (30) : u8 espèce (0..7, `kCompanionNone` = 255 : aucun — un œuf ou un compagnon caché), u8
  stade (1..5), u8 couleur (0..15, indice dans la palette de l'espèce), u16 étoiles (0..9999). Le relais (serveur en
  ligne et `CoopRelay` en réseau local) vérifie ces bornes (hors bornes ou mal formé : la connexion est fermée), en
  prend **un par seconde** au plus, l'ignore une fois la partie lancée et le donne dans son `LOBBY` :
  `"companion": [espèce, stade, couleur, étoiles]` par place. Le jeu relit ces valeurs à `GO`
  (`companionFromLobby`) : rien de faux ne s'affiche (hors bornes : aucun compagnon).
* C'est la parole du jeu du joueur : une apparence, jamais un avantage. Un relais d'avant la 2.163 ne dit pas
  `kFeatureCompanion` : le jeu n'envoie rien et les autres joueurs n'ont pas de compagnon.
* **2.168** : espèce 8, Mirage (le compagnon de l'événement « Œuf mystère », `docs/COMPANION.md`) ; les espèces vont
  de 0 à 8 (`kCompanionSpecies` = 9). Un relais 2.168 le dit avec `kFeatureEventCompanion` (128) dans `WELCOME` ; à un
  relais qui ne le dit pas (2.163 à 2.166, qui fermerait la connexion sur l'espèce 8), le jeu envoie
  `kCompanionNone` à la place. Un jeu 2.166 qui reçoit l'espèce 8 dans un `LOBBY` la lit comme hors bornes : aucun
  compagnon.
* Vérifié par `tests/test_coop_net.cpp` (« COMPANION ») et `server/test/coop.test.ts` (« each player's companion »).

## 20. Succès de coopération (2.167)

À la fin d'une partie en coopération (`CoopGameScene::noteCoopAchievements`), chaque ordinateur compte pour
son profil, sans rien changer à la simulation ni aux replays : `coop_revives` (les réanimations de toute
l'équipe pendant la partie), puis, si le niveau est terminé à au moins deux joueurs présents à la fin,
`coop_levels` (et `coop_levels_3` à trois ou plus), le niveau dans `coop_cleared_levels` (un niveau de la
campagne seulement) et `coop_boss` si un boss a été vaincu. Huit succès de la catégorie « Coopération » les
lisent, dont « Conquête partagée » (condition `coop_planet_any` : tous les niveaux d'une même planète).

---

[← Retour à l'accueil (README)](../README.md)
