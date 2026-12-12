[← Retour à l'accueil (README)](../README.md)

Les raids d'Asterion, dont celui-ci reprend le format (branches, instances de 8, consensus) : [docs/RAIDS.md](RAIDS.md).

# Raid 2 « L'HORLOGER » — l'ossature : le Dôme, la Serre d'Avant et ses quatre missions

L'Échappement est une montre grande comme une lune près de Lyse. Sous son dôme, **six mondes** disposés comme les heures
d'un cadran, chacun brisé par une loi du temps devenue folle. Les clans les réparent **ensemble**, mission après mission,
puis affrontent leur gardien ; une fois les six gardiens tombés, **« La Montée vers l'atelier »** mène tous les groupes à
l'Horloger, et le dernier combat, **l'Innommé**, le vrai maître, se livre à tous les groupes réunis.

Cette étape pose **l'ossature complète, de bout en bout**, sur un premier monde, **la Serre d'Avant** : le Dôme, l'entrée
dans un monde, les quatre missions jouées dans la simulation, la réparation partagée, le film du monde réparé, le portail,
le vestiaire et l'arène de son gardien, **le Jardinier**, qui ne tombe qu'une fois pour tous (§12). Le raid a été **réservé aux tests des
administrateurs** tant qu'il n'était pas complet ; depuis la 2.135, un administrateur peut publier un de ses événements
(`HORLOGER_PUBLIC = true`).

## 1. Le déroulement

1. **Le Dôme** (`ui/screens/HorlogerDome`) : les six mondes en cadran (la Serre à 2 h, le Glacier de Demain à 4 h, la Forge
   en Boucle à 6 h, les Ruines d'Aethra à 8 h, les Archives Figées à 10 h, le Cadran Central à 12 h), pour chacun son état de
   réparation (0 à 100 %) et celui de son gardien (**endormi**, **éveillé**, **tombé**) — la Serre, le Glacier (§13), la
   Forge (§14), les Ruines (§15), le Cadran Central (§19) et les Archives Figées (§20) : les six sont ouverts — ; au centre, la route finale et
   l'Innommé, scellés jusqu'à la chute des six gardiens (« 0 / 6 gardiens tombés »). Un monde choisi ouvre son panneau : sa
   loi du temps, sa réparation (jauge), son gardien et sa vie partagée, ses missions avec **qui les a faites**
   (« [AUBE]·2 »), les groupes qui y sont, et « Entrer dans le monde ». Un monde sans carte est **fermé**, sa raison dite
   (« Sa carte arrive avec les mécanismes d'horlogerie de la prochaine étape ») : jamais une carte vide.
   Clavier (flèches, Entrée, Échap), manette (stick, A, B) et souris ; chaque texte est mesuré (`fit`, `elide`).
   Depuis le §23, le Dôme est un **mécanisme vivant** dessiné en textures et animations (rouages, balancier, aiguilles,
   six portails animés, la Montée au centre) et la liste des mondes se tient à côté de lui.
   Son bouton **« Contributions »**, à droite du titre, ouvre le tableau des contributions par boss en plein écran
   (`ui/screens/RaidContribScene`, [RAIDS.md §53](RAIDS.md#53-le-tableau-des-contributions-par-boss--longlet--contributions--de-la-pause)) :
   le Dôme (la réparation des six mondes, les missions de chaque joueur), chaque gardien et l'Innommé (sprite animé, vie partagée,
   endormi, tombé et depuis quand, scellé), les groupes de votre clan, « Mon groupe ». Le même tableau est l'onglet
   « Contributions » de la pause d'un monde.
2. **Entrer dans un monde** : chaque groupe a **sa propre copie** du monde (son instance de 8) ; plusieurs groupes peuvent
   partager un monde, son état de réparation est **commun** à tous.
3. **Le monde** : une immense carte de **5 étages × 5 secteurs** (§2), ses embuscades de mini-boss, ses barrages, ses
   monte-charge, ses missions réparties sur les étages, et au milieu le **puits central** où l'on voit le mécanisme se
   réparer.
4. **À 100 %** : la loi du monde se calme (la Poussée des ronces s'arrête), **le film du monde réparé** se joue pour tous
   les joueurs présents dans le monde (le combat continue dessous), et **le portail** s'ouvre au centre du puits.
5. **Le portail** mène au **vestiaire de l'arène** (les tablettes de pouvoirs, la plaque « Prêts » qui fait partir tous les
   joueurs présents ensemble), puis à l'antichambre et à **l'arène du Jardinier** (§12) : sa vie est partagée par toutes
   les instances qui le combattent, sa chute est écrite une fois pour tous et le Dôme le dit « tombé ». Les métadonnées de l'arène (`metadata.raid.arena` : `rect`, `floor`, `door`, `entry`, et la place de son
   boss : `boss: "jardinier"`, `boss_at`) et ses règles (`metadata.raid.gigaboss`) viennent de
   `tools/levelgen/raid_jardinier.py` (`fight()`), appelé par `raid_horloger.py` (révision du monde 2).
6. **Le raid dure 2 h** (décision du propriétaire) : la défaite arrive à 120 min si l'Innommé est encore debout, avec la même
   fin que les raids d'Asterion.

Les six gardiens : **le Jardinier** (Serre d'Avant), **le Colosse de givre** (Glacier de Demain), **le Forgeron-fourneau**
(Forge en Boucle), **le Pèlerin** (Ruines d'Aethra), **le Bibliothécaire** (Archives Figées), **la Sentinelle** (Cadran
Central). Chaque gardien ne tombe **qu'une fois pour tous** : une vie partagée par toutes les instances qui le combattent
(§5).

## 2. La Serre d'Avant : 5 étages × 5 secteurs

Générée par `tools/levelgen/raid_horloger.py` (jamais à la main ; sortie stable) :

* **la grille** : 5 étages superposés (dalles), 5 secteurs par étage ; le secteur du milieu est **le puits central**, sur
  toute la hauteur, ouvert jusqu'au ciel ; deux secteurs à l'ouest, deux à l'est (une **aile** de deux secteurs par côté et
  par étage) ;
* **chaque aile** : un **point de contrôle** à l'arrivée, puis **l'embuscade** (sa salle sur deux niveaux de corniches,
  cinq vagues) fermée par un **barrage** (un mur jusqu'à la dalle du dessus et sa porte, qui attend toutes les embuscades de
  l'aile jusqu'à cet étage), puis le secteur de la **mission**, puis la **montée** vers l'étage suivant ;
* **les chemins entre étages**, plusieurs et différents : des **escaliers de corniches** dans un puits de 8 tuiles, des
  **monte-charge** (ouest du 2e au 3e étage, est du 3e au 4e : ils démarrent quand 3 joueurs sont dessus, puis font la
  navette tout seuls) et **le puits central**, où l'on peut sauter de n'importe quel étage (les porteurs de pièces y
  descendent) ;
* **des balcons** au-dessus du puits, de chaque côté de chaque étage : la réparation du mécanisme s'y voit ;
* **le fond du puits** : l'apparition, le mécanisme brisé (ses engrenages reviennent avec la réparation, il tourne une fois
  entier), la mission de **la grande roue** et le **portail** (verrou `repair`) ;
* **la loi du monde** : « Les lianes poussent trop vite » — la **Poussée des ronces** balaie le premier étage, à l'ouest,
  toutes les 75 s, jusqu'à la réparation.

Les étages hauts s'ouvrent **par la progression** : un barrage ne s'ouvre qu'avec les embuscades de son aile, une mission
attend les embuscades entre elle et le puits (`ambushes` de chaque mission), un monte-charge attend celles de son aile. Les
seules montées sont les escaliers et les monte-charge, au bout des ailes, derrière leurs barrages : **avec les embuscades des
deux ailes battues jusqu'à l'étage k, rien au-dessus de l'étage k + 1 n'est atteint** (vérifié avec le graphe des joueurs
simulés). Le puits, lui, ne fait que **descendre** : de ses balcons, on peut retomber dans un étage plus bas de l'autre aile ;
on n'y gagne rien, car une mission ne fait rien avant ses propres embuscades (règle de la simulation, et le serveur la
refuse) et le portail les attend toutes. Les monte-charge sont encastrés dans leur dalle : on marche dessus, au départ
comme à l'arrivée.

**Durée estimée pour 8 joueurs : 53,0 min** (`estimate_minutes`, le modèle d'Asterion : 2 tuiles/s, 4 PV/s, 8 s par vague,
30 s par mécanisme ; le groupe se partage les deux ailes) — dans la cible du propriétaire (40 à 55 min ; le script refuse
d'écrire une Serre hors de cette plage). La densité règle la durée, pas le nombre d'étages.

La vue d'ensemble (les étages, les embuscades et leurs mini-boss, les missions, les montées, le puits) s'écrit avec
`--map <fichier.png>` ; ses étiquettes sont rangées dans un tableau sous la carte, jamais l'une sur l'autre.

## 3. Les quatre missions (dans la simulation)

Onze missions dans la Serre (la grande roue du puits et dix missions d'aile : deux par étage), poids total 100 %. Toutes se
jouent **dans la simulation déterministe à 120 Hz** (`game/raid/Missions`, menées par `raid::RaidRun` autour du pas de
chaque monde) : leur état est dans l'empreinte de l'instance, rien ne lit l'horloge, la caméra ni l'interface. Les choix des
joueurs passent par leurs entrées (`InputFrame`) : Interagir prend une pièce, actionne un levier, lance une réparation.

* **Porter des pièces** (`carry`) : des rouages ou des ressorts posés sur l'étage, à rapporter au mécanisme du puits.
  Interagir en prend une ; **en portant, ni dash ni tir** (les touches de ces pouvoirs sont retirées de la trame dans la
  simulation : le replay garde la trame telle qu'envoyée, la règle est la même partout) ; **touché, on la lâche** là où l'on
  est (elle tombe au sol ; tombée dans le vide, elle revient à sa place) ; n'importe qui peut la reprendre. Leurs pièces
  sont gardées par un mini-boss et un volant (§4).
* **Remonter les clés** (`wind`) : trois clés, frappées (un coup, une onde, un tir chargé, un boomerang, une impulsion :
  `GameWorld::powerHitObserver`) avant que leur ressort ne se vide ; la mission est faite au pas où **toutes sont remontées
  en même temps**. Le ressort dure plus longtemps quand moins de joueurs sont en jeu (×2,5 seul, ×1,8 à deux, ×1,5 à trois,
  ×1,25 à quatre ou cinq). Des renforts arrivent tant qu'une clé est remontée : les vagues de sa liste, **une fois
  chacune** (§17).
* **Tenir les plaques** (`hold`) : trois plaques (2, 2 et 1 joueur) tenues au même pas pendant qu'**un autre** joueur
  actionne le levier. Le nombre demandé **suit les joueurs en jeu** : un joueur est au levier, les autres se partagent les
  plaques dans leur ordre — seul, aucune plaque (le levier suffit) ; à deux, un joueur sur la première plaque ; **jamais de
  blocage à 1 ou 2**. Des renforts arrivent tant qu'un joueur est sur une plaque : les vagues de sa liste, **une fois
  chacune** (§17).
* **Défendre la réparation** (`defend`) : Interagir au mécanisme lance sa réparation (40 s pour un pressoir, 50 s pour la
  grande roue) pendant que des vagues l'attaquent (les quatre de sa liste, une toutes les 14 s, **chacune une seule fois** :
  §17 ; 12 ennemis au plus). Le mécanisme a des **PV** (100,
  120 pour la grande roue) : chaque ennemi proche lui en prend 3 par seconde ; sans ennemi proche, il en regagne 6 par
  seconde. **Sous 35 % de ses PV, la réparation recule** (au quart de son rythme) ; à zéro, elle perd un quart et le
  mécanisme retrouve la moitié de ses PV.

Une mission faite : son objectif (le bit de la mission dans l'état du monde), son alerte (« MISSION · … : accomplie ·
réparation 54 % »), la contribution de **chaque joueur qui y a pris part** (les porteurs de ses pièces, ceux qui ont remonté
ses clés, ceux de ses plaques et de son levier, ses défenseurs), et son **rapport « mission »** au serveur avec ses sièges.
Le tableau des contributions liste, sous la ligne d'un joueur ouverte, **les missions auxquelles il a pris part** ; l'onglet
« Contributions » de la pause et le bouton du Dôme les comptent pour chaque joueur, tous ses mondes additionnés (l'entrée
« Le Dôme », RAIDS.md §53).

Une mission faite par un autre groupe est faite ici aussi (`RAID_STATE`) : ses pièces disparaissent, ses vagues aussi.

## 4. Le bestiaire : d'autres monstres qu'Asterion

Le propriétaire veut **d'autres monstres que ceux d'Asterion** : aucun ennemi du raid 1 (ses zones, ses embuscades, ses
vagues, ses gigaboss, et tout identifiant d'ennemi que nomment ses générateurs `tools/levelgen/raid_*.py`) n'est dans
l'Horloger. Le générateur le vérifie (`asterion_enemies`, `check_bestiary`, et chaque niveau du monde), le test aussi
(`horloger bestiary`). Chaque monde a **son bestiaire**, à son thème, puisé dans tout `data/enemies` (`WORLD_ENEMIES`) ; les
cinq mondes sans carte ont déjà le leur (le Glacier : Glaciarque, Hydre de givre, Cryowyrm, Aurorax, Wyrm hurlante et leurs
échos ; la Forge : Magmaroth, Ignivore, Cœur du Creuset, Pyrogyre, Forgeron primordial et leurs échos ; les Ruines : Archonte
des catacombes, Nyxara ; les Archives : Astrarque, Aurorax, Nyxara ; le Cadran : Sentinelle Prime, Forgeron primordial,
Astrarque).

**La Serre d'Avant** (végétal, spores, insectes, lianes) :

* **ses mini-boss** — les gardiens de Sylvanox et leurs échos : **Thornwarden** (lourd : charge, frappe le sol, ronces),
  **Reine sporale** (enracinée : morsures, pluie de spores), **Mycélia** (cages, tourbillons, spores qui suivent), **écho de
  Thornwarden**, **écho de la Reine sporale**, **écho de Mycélia** ; toujours au sol d'une embuscade ou dans les vagues d'une
  mission ;
* **ses créatures** — le **fouisseur** (un ver qui ressurgit sous les joueurs), les fleurs carnivores sur les corniches
  (**fleur à spores**, **fleur de cendre**, **fleur de givre** : elles tirent en cloche), les volants (**photophore**, une lueur qui
  crache des bulles de lumière ; **éclat stellaire**, qui tire des éclats ; **feu follet gelé**, qui se téléporte et en appelle
  d'autres).

Chaque embuscade a **sa propre composition** (jamais la même deux fois, vérifié), ses rôles mêlés (lourd, enraciné,
tireurs, volants, invocateur) ; ses mini-boss arrivent à partir de sa troisième vague : un, puis **deux ensemble** dans sa
dernière, **trois** dans les deux plus dures (le cinquième étage) ; jamais trois fois le même dans une vague. Les mini-boss
sont **en gras**.

| Étage, aile | Mission | Vague 1 | Vague 2 | Vague 3 | Vague 4 | Vague 5 |
|---|---|---|---|---|---|---|
| 1 est | plaques | fouisseur, fleur à spores, fleur de givre, éclat stellaire | fouisseur ×2, fleur de cendre, photophore | **Mycélia**, fleur à spores, éclat stellaire, photophore | fouisseur, fleur de givre, fleur de cendre, feu follet gelé | **Thornwarden**, **écho de la Reine sporale**, fleur de cendre, éclat stellaire |
| 1 ouest | clés | fouisseur ×2, fleur à spores, photophore | fouisseur, fleur de cendre, fleur à spores, éclat stellaire | **Thornwarden**, fouisseur, fleur de givre, photophore | fouisseur ×2, fleur à spores, fleur de cendre, feu follet gelé | **Reine sporale**, **écho de Thornwarden**, fleur à spores, photophore |
| 2 est | défense | fouisseur, fleur de givre, fleur à spores, photophore | fouisseur ×2, fleur de cendre, éclat stellaire | **écho de Thornwarden**, fleur à spores, photophore, éclat stellaire | fouisseur, fleur de cendre, fleur de givre, feu follet gelé | **Mycélia**, **écho de la Reine sporale**, fleur à spores, éclat stellaire |
| 2 ouest | pièces | fouisseur ×2, fleur de cendre, éclat stellaire | fouisseur, fleur à spores, photophore, feu follet gelé | **écho de Mycélia**, fouisseur, fleur de givre | fouisseur, fleur à spores, fleur de cendre, photophore | **Reine sporale**, **Thornwarden**, fleur de givre, feu follet gelé |
| 3 est | clés | fouisseur, fleur de cendre, fleur à spores, éclat stellaire | fouisseur, fleur de givre, fleur à spores, photophore | fouisseur ×2, fleur à spores, feu follet gelé, photophore | **écho de Thornwarden**, fouisseur, fleur de cendre, éclat stellaire | **Mycélia**, **écho de la Reine sporale**, fleur de givre, photophore |
| 3 ouest | plaques | fouisseur ×2, fleur à spores, feu follet gelé | fouisseur ×2, fleur de cendre, photophore | fouisseur, fleur de givre, fleur à spores, éclat stellaire, photophore | **écho de la Reine sporale**, fouisseur, fleur de cendre, photophore | **écho de Mycélia**, **Thornwarden**, fleur à spores, éclat stellaire |
| 4 est | pièces | fouisseur, fleur à spores, fleur de cendre, photophore | fouisseur ×2, fleur de givre, éclat stellaire | fouisseur ×2, fleur de cendre, feu follet gelé | **Mycélia**, fouisseur, fleur à spores, photophore | **Thornwarden**, **écho de Mycélia**, fleur de givre, éclat stellaire, photophore |
| 4 ouest | défense | fouisseur ×2, fleur de givre, photophore, éclat stellaire | fouisseur, fleur à spores, feu follet gelé, éclat stellaire | fouisseur, fleur de cendre, fleur de givre, photophore | **Thornwarden**, fouisseur, fleur à spores, éclat stellaire | **Reine sporale**, **écho de Thornwarden**, fleur de cendre, photophore, feu follet gelé |
| 5 est | plaques | fouisseur, fleur de givre, fleur à spores, photophore, éclat stellaire | fouisseur ×2, fleur de cendre, feu follet gelé, photophore | **Thornwarden**, fouisseur, fleur à spores, photophore | fouisseur ×2, fleur de givre, éclat stellaire, feu follet gelé | **Reine sporale**, **écho de Thornwarden**, **écho de Mycélia**, fleur de cendre, photophore |
| 5 ouest | clés | fouisseur ×2, fleur de cendre, fleur à spores, éclat stellaire | fouisseur, fleur de givre, fleur de cendre, photophore, feu follet gelé | **Reine sporale**, fouisseur, fleur à spores, éclat stellaire | fouisseur, fleur de cendre, fleur de givre, photophore | **Mycélia**, **Thornwarden**, **écho de la Reine sporale**, fleur à spores, éclat stellaire |

Dans les missions :

* **défense d'un pressoir** : quatre vagues, chacune une fois (§17) — fouisseur, photophore, éclat stellaire ; **écho de Thornwarden**, feu
  follet gelé ; fouisseur ×2, photophore ; **écho de Mycélia**, éclat stellaire ;
* **la grande roue du puits** : fouisseur, photophore, éclat stellaire ; **Thornwarden**, feu follet gelé ; fouisseur, éclat
  stellaire, photophore ; **Mycélia**, photophore ;
* **clés** (renforts) : **écho de Thornwarden** et photophore, puis fouisseur, éclat stellaire et feu follet gelé ;
* **plaques** (renforts) : **Thornwarden** et éclat stellaire, puis fouisseur, photophore et éclat stellaire ;
* **pièces** : leurs gardiens, la **Reine sporale** et un photophore au deuxième étage, l'**écho de Mycélia** et un éclat
  stellaire au quatrième ;
* **la montée** de chaque aile (sauf les pièces) est gardée par deux créatures, à tour de rôle (fouisseur et photophore,
  fleur de cendre et éclat stellaire, fleur de givre et feu follet gelé, fleur à spores et fouisseur).

Les gardiens sont des boss de la campagne : une embuscade de la Serre le reste pourtant (l'arène est marquée `ambush` dans
son niveau, `CombatZoneEntity` la garde comme embuscade : ses vagues, ses flèches violettes), sans combat de boss (ni titre
ni caméra) ; quand plusieurs gardiens parlent à la fois (leurs phases, leur rage), le HUD des raids n'affiche que le titre
le plus récent, jamais l'un sur l'autre. **2.129** : chaque gardien d'une embuscade a sa **barre de vie flottante** au-dessus
de lui (nom, état, phases ; deux gardiens proches empilent leurs barres, jamais sous un panneau du HUD :
[RAIDS.md §48](RAIDS.md#48-barre-flottante-des-boss-dembuscade--un-écran-qui-ne-tremble-que-pour-soi-2129)).

Aucune meute d'ennemis hors d'une embuscade (vérifié à la génération) : ce qui ressemble à une embuscade en est une.

## 5. Le serveur (`server/src/raidHorloger.ts`, `raidHorlogerCatalog.ts`, migration **0280**)

* **Un type d'événement « horloger »** à côté d'Asterion (`RAIDS.horloger`) : il dure **deux heures** quel que soit son
  format ; publié par un administrateur depuis la 2.135 (avant : `adminPublish` répondait `HORLOGER_NOT_READY`). Ses
  récompenses (2.142) sont au [§ 26](#26-les-récompenses-de-lhorloger).
* **Un état par monde** pour tout l'événement : un monde est une branche du format d'Asterion (`horloger_<monde>` : zones,
  liens, objectifs — ses embuscades, ses missions avec leur poids, son gardien), son état est l'ensemble de ses objectifs
  acceptés (`raid_branch_objectives`, branche = le monde), **le même pour toutes les instances de tous les clans** : une
  mission faite compte **une seule fois** pour tous. Sa réparation est le poids de ses missions faites.
* **Le consensus des rapports « mission »** : comme un objectif (clé `o:<id>`, la majorité des joueurs en jeu de
  l'instance), avec ses **sièges** (qui a pris part : `horloger_mission_players`, le joueur qui tenait chaque siège).
  Refusés : une mission rapportée comme un objectif (ou l'inverse), une mission **avant ses embuscades** (acceptées pour le
  monde, ou par l'instance elle-même), une valeur minoritaire. Une mission déjà faite par un autre groupe n'est ni recomptée
  ni créditée à un second groupe.
* **Le monde réparé** (toutes ses missions) : écrit une fois (`horloger_world_repairs`), journalisé, les inscrits prévenus
  **une fois**.
* **Le gardien d'un monde** : rapports « world_boss » (la part de sa vie partagée prise par l'instance, en dix-millièmes),
  **seulement dans son arène, le monde réparé**, à un rythme possible ; la plus grande part de chaque instance gardée
  (`horloger_boss_damage`, `MAX`), sa chute **une fois pour tous** quand les parts atteignent sa vie
  (`horloger_boss_falls`, son objectif dans l'état du monde), figée ensuite. Le relais d'une instance donne à ses jeux la
  part **des autres** (`RAID_STATE`, comme le Cœur d'Asterion). Le jeu envoie ces rapports pour le Jardinier
  (`raid::Report::Kind::WorldBoss`, sa part tous les 10 s et à sa chute) et ne rapporte jamais l'objectif du gardien
  lui-même : le serveur l'écrit quand les parts atteignent sa vie.
* **Lecture pour le Dôme** — `GET /raids/events/{id}/horloger` : les six mondes dans l'ordre des heures (ouvert ou fermé et
  sa raison, réparation, missions et qui les a faites, gardien et sa vie, groupes présents, le mien), la route finale
  (« 0 / 6 », scellée) et l'Innommé.
* **Entrer** — `POST /raids/events/{id}/horloger/worlds/{part}/join` : l'instance de mon groupe dans ce monde (créée une
  fois : un groupe, un monde, une instance), ma place, le relais (niveau `raid:horloger_serre`, empreinte
  `<révision du monde>.<HORLOGER_REVISION>.d<difficulté>`). Un monde fermé : `WORLD_CLOSED` et sa raison ; la route finale :
  `HORLOGER_FINAL_SEALED` ; la route des groupes d'Asterion refuse un événement de l'Horloger (`HORLOGER_DOME`). Le joueur
  est **toujours celui de la session**, son groupe celui des inscrits de son clan **par groupes de 8 complets** (dans l'ordre
  d'inscription, le chef de raid d'abord) : un clan de 8 joue ensemble.
* La migration **0280** (`horloger_mission_players`, `horloger_world_repairs`, `horloger_boss_damage`,
  `horloger_boss_falls`) est à appliquer avant le déploiement ; **le serveur se déploie avec le jeu** (le catalogue
  `raidHorloger.json` et `HORLOGER_REVISION`).

## 6. Le test des administrateurs, de bout en bout en local

ADMINISTRATION › Raids › « Tester le raid » › raid **« L'Horloger »** › « Une zone », branche **« Le Dôme »** (depuis le §22, plus
de menu à part) : le Dôme ; un monde ouvert se joue comme
le test d'une zone (`raid::TestSession`) — vous et vos **joueurs simulés**, ses embuscades, ses missions, son portail et son
vestiaire, jusqu'à l'arène de son gardien et sa chute (§12). Rien n'est envoyé ; l'état de chaque monde (ses missions faites) reste
pour la session (le Dôme montre la réparation, le test suivant repart de là).

Les **joueurs simulés** (`game/raid/RaidBots`) font les quatre missions : ils prennent les pièces et les portent au puits
(sans dash), remontent les clés à l'onde ou au corps à corps, tiennent les plaques et actionnent le levier une fois les
plaques tenues, lancent une réparation et la défendent ; **une mission de groupe à la fois** (celle en cours d'abord), une
mission de plaques attend d'avoir assez de joueurs libres ; les monte-charge attendent leurs embuscades, des joueurs qui
peuvent y aller, et que les missions de l'étage soient faites.

**Mesuré** (`COSMIC_HORLOGER_BENCH=1`, la Serre du départ à la porte scellée, 8 joueurs simulés « Confirmé ») :

| Joueurs simulés | Arrivés devant la porte scellée | Missions | Embuscades | Sauvetages du test |
|---|---|---|---|---|
| 8 invincibles | en **24,4 min** de jeu | 11 / 11 | 10 / 10 | 453 |
| 8 qui peuvent tomber (réanimations) | en **75,3 min** de jeu | 11 / 11 | 10 / 10 | 986 |

Ils viennent donc à bout de toutes les embuscades à plusieurs mini-boss et des quatre missions, mais pas encore dans la durée
visée pour des joueurs (40 à 55 min) quand ils peuvent tomber, et ils ont souvent besoin des « sauvetages » du test (un
joueur simulé coincé remis sur son chemin) : leur conduite dans une carte à étages reste à affiner. Deux défauts trouvés en
le mesurant sont corrigés : un orbe de vie d'un autre étage (proche à vol d'oiseau, pas par les chemins) n'est plus visé, et
tous les joueurs libres qui peuvent l'atteindre viennent défendre une réparation lancée. Le test par défaut
(`horloger simulated raid`) joue la Serre avec 8 joueurs simulés invincibles jusqu'à la chute du Jardinier dans son arène
(le Dôme le dit alors « tombé »). La mesure ci-dessus date de la porte scellée (2.125) : le combat lui-même est mesuré au §12.
Depuis `HORLOGER_REVISION` 2 (les étages et les ennemis comptés, §17) : **33,5 min** quand ils peuvent tomber (549 sauvetages),
28,3 min invincibles.

Les bulles posées sur le monde (pièces, clés, plaques, portail) ne passent jamais sous un panneau du HUD ni sur une autre
bulle (sous leur point, ou un cran plus haut, sinon rien : le HUD dit la même chose) ; la pièce portée est sur le dos du
porteur (son nom reste lisible) ; dans les raids, un long panneau se replie sur deux lignes entre les panneaux du HUD (le
chat). Le tableau des contributions de l'Horloger n'a pas de titan : ses tableaux seuls.

Dans tous les raids, ce qui est écrit sur le monde ne passe plus jamais sous le HUD ni sur un titre : le nom au-dessus d'un
joueur évite les panneaux du HUD et les titres (glissé à côté, de moins que sa largeur, sinon masqué :
`Hud::placeWorldLabel`) ; les flèches au bord de l'écran évitent les noms et les titres ; les bulles des joueurs simulés se
rangent sans se chevaucher, les plus proches du milieu de la vue d'abord, les autres réduites à un point de leur couleur, et
évitent les panneaux, les noms, les titres et les flèches (avec leurs « ×2 »). Le titre le plus récent seul est affiché.

Captures (sans fenêtre) : `--horloger-dome` (le Dôme), `--horloger-state horloger_serre=<masque>` (l'état des mondes),
`--raid-test horloger_serre:1:<joueurs>` (un monde).

## 7. Les autres mondes

La grille 5 × 5 (`GridBuilder`, `build_grid`) sert à tous les mondes (le Glacier de Demain la reprend, §13, la Forge en Boucle
aussi, §14, les Ruines d'Aethra, §15, le Cadran Central, §19, et les Archives Figées, §20) : un monde s'y décrit par sa
description (`SERRE_WORLD`, `GLACIER_WORLD`, `FORGE_WORLD`, `RUINES_WORLD`, `CADRAN_WORLD`, `ARCHIVES_WORLD`, construits par
`grid_world()`) : son plan (`SERRE_PLAN`, `GLACIER_PLAN`, `FORGE_PLAN`, `RUINES_PLAN`, `CADRAN_PLAN`, celui de `raid_archives.py` :
la mission et la montée de chaque aile, les vagues de chaque embuscade), ses renforts, ses gardes, sa loi du
temps et son thème. Tant qu'ils n'ont pas de carte,
le Dôme les montre **fermés** avec leur raison ; le serveur refuse d'y entrer.

## 8. Versions

* `HORLOGER_REVISION` **1** (nouveau ; `horloger.json` et `server/src/raidHorloger.json`) et la révision de la Serre **1** :
  l'empreinte d'un monde `<révision du monde>.<HORLOGER_REVISION>`. `HORLOGER_REVISION` **2** : les étages et les ennemis
  comptés (§17). `HORLOGER_REVISION` **3** : les sept arènes et les sept vestiaires de la maquette, et le court film d'entrée
  qui retient le groupe à la première entrée de chaque arène (§24).
* `kSimulationVersion`, `kRankingGeneration`, `kCoopSimulationVersion` et `TITAN_REVISION` **ne changent pas** : rien ne
  change pour le solo, la coopération ni Asterion (les missions ne tournent que dans une zone qui en a ; l'empreinte d'une
  zone d'Asterion est celle d'avant).

## 9. Tests

* `tests/test_raid_horloger.cpp` : le catalogue (six mondes en heures, la Serre ouverte, les autres fermées avec leur
  raison) ; la Serre (le puits, ses dix balcons, onze missions de quatre sortes pesant 100 %, chacune après ses embuscades,
  le portail fermé jusqu'à la réparation, l'arène et la place du `jardinier`) ; les plaques demandées selon les joueurs
  (jamais de blocage à 1 ou 2) et le ressort plus long à moins ; **porter** (Interagir, ni dash ni tir, lâchée touché,
  reprise, posée, rapport « mission » et ses sièges ; rien avant les embuscades) ; **remonter** (les coups des joueurs, un
  ressort qui se vide, toutes en même temps) ; **tenir** (le levier résiste, puis cède ; seul, le levier suffit) ;
  **défendre** (lancée, ses vagues, trop abîmée elle recule, défendue jusqu'au bout) ; **les mêmes pas, la même empreinte**
  à 2 et 8 sièges ; **le Dôme** (cadran, centre, panneau et touches sans chevauchement, dans l'écran, à 1280 × 720 et
  1920 × 1080, en français et en anglais) ; **le monde atteint** (toutes les places de chaque mission atteintes une fois ses
  embuscades battues, monte-charge en marche ; jamais celles d'un étage avant son embuscade ; rien au-dessus de l'étage
  k + 1) ; **le raid simulé** (8 joueurs simulés : les dix embuscades, les onze missions, le portail, le vestiaire, l'arène
  et sa porte qui reste fermée, aucun rapport) ; **le bestiaire** (aucun ennemi d'Asterion, chaque embuscade la sienne, avec ses
  mini-boss) ; **le HUD des raids** (noms près des panneaux, bulles serrées : aucun rectangle sur un autre ni sur un panneau,
  un titre ou une flèche, à 1280 × 720 et 1920 × 1080) ; une mesure des joueurs simulés dans la Serre (`COSMIC_HORLOGER_BENCH=1`).
* `tests/test_horloger_floors.cpp` (§17) : les étages (un ennemi, un mini-boss aussi, ne vise ni ne blesse un joueur d'un
  autre étage, vise aussitôt celui du sien ; un tir meurt en quittant son étage), les ennemis comptés (les vagues d'une
  mission, sa liste une fois ; une boucle ne relève pas les morts ; le budget d'un invocateur) et les alliés à terre sur les
  cartes (leur marque à leur âme, la flèche au bord, les légendes mesurées à 1280 × 720 et 1920 × 1080, en français et en
  anglais).
* `server/test/raidHorloger.test.ts` : le catalogue et ses règles pures, la publication refusée, le Dôme, l'entrée (monde
  fermé, route finale, route d'Asterion, groupes de 8), le consensus des missions (avant ses embuscades, minoritaire, une
  fois pour tous, qui y a pris part), la réparation dite une fois, le gardien (seulement réparé et dans son arène, la plus
  grande part gardée, la part des autres au relais, sa chute une fois, figé).

## 10. Ce qui reste

Les six mondes et leur carte (le Glacier de Demain a la sienne, §13, la Forge en Boucle aussi, §14, les Ruines d'Aethra
aussi, §15, le Cadran Central aussi, §19, les Archives Figées aussi, §20) ; les autres mécanismes d'horlogerie (arrivés
en 2.124 comme objets de niveau) placés dans leurs mondes ; le combat des gardiens (dessinés en 2.124, §11 ; celui du
Jardinier est au §12, celui du Colosse de givre au §13, celui du Forgeron-fourneau au §14, celui du Pèlerin au §15, celui
de la Sentinelle au §19, celui du Bibliothécaire au §20) ; puis l'ouverture au public (la route finale et l'Innommé sont
au §16). Côté serveur (2.126), un rapport « objective » de l'objectif d'un
gardien est **refusé** (`server/src/raidZones.ts`, testé dans `raidHorloger.test.ts`) : le gardien ne tombe que par les parts
« world_boss » de sa vie partagée, jamais parce qu'un jeu le dit.

## 11. Les gigaboss de l'Horloger dessinés (2.124)

Sous le dôme de l'Échappement, la montre grande comme une lune des films de transition
([RAIDS.md §34](RAIDS.md#34--le-balancier--et--encore-un-tour---les-films-de-transition-avant-premières-du-raid-2-282)),
six mondes sont disposés comme les heures d'un cadran, chacun avec sa loi du temps et le gigaboss qui le garde.

### Les gigaboss de l'Horloger

| Monde | Sa loi du temps | Son gigaboss | Son attribut | Générateur | Planches |
|---|---|---|---|---|---|
| Serre d'Avant (vert) | les lianes poussent trop vite | le Jardinier | ses cisailles | `boss_o_jardinier.py` | `jardinier*` |
| Glacier de Demain (bleu glace) | la neige tombe au ralenti | le Colosse de givre | son sablier gelé | `boss_o_colosse.py` | `colosse_givre*` |
| Forge en Boucle (orange lave) | la même heure recommence | le Forgeron-fourneau | son marteau | `boss_o_forgeron.py` | `forgeron_fourneau*` |
| Ruines d'Aethra (violet) | elles se relèvent à rebours | le Pèlerin | son auréole d'aiguilles | `boss_o_pelerin.py` | `pelerin*` |
| Archives Figées (gris argent) | tout est figé entre deux secondes | le Bibliothécaire | ses six bras | `boss_o_bibliothecaire.py` | `bibliothecaire*` |
| Cadran Central (blanc et or) | le sol est un cadran | la Sentinelle | son visage de cadran | `boss_o_sentinelle.py` | `sentinelle_cadran*` |

L'Innommé n'est pas dessiné. Les générateurs sont dans `tools/assetgen/characters/` ; les planches dans
`assets/sprites/enemies/`, leurs animations dans `assets/animations/`.

**Dessinés avant leur combat.** Le Colosse de givre a désormais son combat (§13) ; les quatre derniers n'ont pas encore de
définition (`data/enemies`) : rien d'eux

n'apparaît en jeu, aucun boss inachevé ne peut être rencontré. Leur combat viendra monde par monde ; leurs clips portent
déjà le nom de leurs attaques, et les noms communs d'un boss (`idle`, `move`, `telegraph`, `attack`, `telegraph_special`,
`special`, `summon`, `hurt`, `roar`, `death`) désignent les mêmes images.

#### Une même famille

Le Jardinier (sa v3 validée) donne le style ; les cinq autres le suivent, avec le kit commun
`tools/assetgen/characters/boss_o_kit.py` :

* images de **320 × 320**, pivot **[160, 308]** (le milieu des pieds au sol), dessinées à l'échelle 2,5 dans une arène de
  raid : une taille de gigaboss comparable à ceux d'Asterion ;
* **trois quarts face, tournés à droite** (le jeu les retourne), **une seule lumière**, en haut à gauche ;
* des **masses modelées** : chaque masse est l'union de quelques formes ombrée comme **un seul volume** (une hauteur tirée
  de sa distance à son propre bord, ses normales éclairées, plus un dégradé sur toute la masse), jamais un empilement de
  primitives ; les étoffes tombent en **plis** (arêtes éclairées, creux francs) ;
* l'**ombre portée** d'une partie de devant sur celles de derrière, un **contour d'1 px** très sombre teinté de ce qu'il
  borde, l'**anti-crénelage à la main** (marches du contour à demi remplies, coins adoucis), une **lueur tramée** autour de
  ce qui brille ;
* **à moitié là** : un double de leur bord décalé de 2 px, dans la couleur de leur phase ;
* **trois phases qui changent la silhouette**, pas seulement la couleur ; des **poses vraiment différentes** pour chaque
  attaque (armer, frapper, l'effet).

Chaque générateur écrit aussi la planche des **effets de ses attaques** (`<planche>_fx`) et des **parties de frappe de
départ** pour chaque image (`assets/hitparts/<planche>.json`, profil « rig » : chaque pixel garde la partie du corps pour
laquelle il a été dessiné, découpée par les fonctions de `tools/assetgen/hitparts.py`). Tant que `data/enemies` ne les nomme
pas, `hitparts.py` les garde telles quelles (`AWAITING`) ; quand leur combat sera codé, elles seront affinées comme celles
de tout autre boss ([HITPARTS.md](HITPARTS.md)).

```
python3 tools/assetgen/characters/boss_o_colosse.py              # écrit ses planches
python3 tools/assetgen/characters/boss_o_colosse.py --check      # les fichiers sont-ils sa sortie ?
python3 tools/assetgen/characters/boss_o_colosse.py --review x.png   # l'aperçu agrandi, légendé en français
```

#### Le Colosse de givre (Glacier de Demain)

Un géant de neige tassée et de glace de glacier qui marche sur ses poings : crinière de neige, poitrine de cuir sombre,
tête basse sous une arcade de glace (yeux froids, défenses de glace), avant-bras et tibias cuirassés de glace, engrenages
de laiton aux coudes ; sur son dos, sanglé, son **sablier gelé** (cadre de laiton, sable figé en plein vol).

* Phase 1 « Le temps suspendu » : entier. Phase 2 « Le givre gagne » : des lances de glace lui sortent du dos et des
  épaules, une défense cassée, le verre fêlé. Phase 3 « Le sablier brisé » : le bulbe brisé, son sable devenu une couronne
  de cristaux, l'avant-bras pris dans une massue de glace ; il se redresse.
* Clips : `poing` (coup de poing), `sablier` (il lève son sablier au-dessus de sa tête et le retourne : tout ralentit),
  `suspension` (ses éclats restent suspendus puis repartent ensemble), `flocons` (poings levés puis abattus : des flocons
  géants écrasent le sol), `gel` (tête baissée, son souffle gèle un joueur).
* Effets : l'éclat (formation, suspendu, vol), le flocon géant (chute, écrasement), la glace qui tient un joueur (elle se
  forme, tient, se fêle sous les coups des alliés, éclate), l'anneau du temps ralenti.
* Parties : tête, sablier, torse, bras, poings, jambes, glace.

#### Le Forgeron-fourneau (Forge en Boucle)

Un forgeron qui est son propre fourneau : un tonneau de fonte rivetée cerclé de bronze, la porte du foyer dans le ventre,
une cheminée dans le dos, un dôme de poêle pour tête (visière en V, fente de feu), son grand **marteau** ; dans son dos, un
bras de bronze lui tend son **balancier** (le briser empêche de rembobiner ses PV).

* Phase 1 « La première heure » : porte fermée, fumée. Phase 2 « La surchauffe » : porte arrachée sur un gond, flammes à
  la cheminée, marteau rougi. Phase 3 « La boucle folle » : le dôme arraché (la tête en brasier), le tonneau fendu sur un
  cœur blanc, le marteau fondu en masse hérissée, des anneaux de temps autour du balancier.
* Clips : `frappe` (le marteau levé puis abattu : les ondes de choc), `balayage`, `rembobine` (porte ouverte sur un
  échappement cyan qui tourne à l'envers, le balancier bat à rebours, une spirale de temps).
* Effets : l'onde de choc, l'écho d'un coup de la boucle d'avant (un marteau fantôme cyan), le balancier seul (il bat,
  touché, brisé), le cadran du temps rembobiné.
* Parties : tête, fourneau, cheminée, balancier, bras, marteau, jambes.

#### Le Pèlerin (Ruines d'Aethra)

Un grand pèlerin voûté qui remonte le temps : robe violette haute et étroite à plis profonds dont l'ourlet s'effiloche en
mèches et flotte au-dessus du sol (des pierres y tombent vers le haut), pèlerine découpée qui flotte au vent du temps,
capuche profonde sur un grand masque de pierre (deux fentes de lumière violette, une aiguille gravée au front), mains
de pierre sur son bâton de laiton terminé par un spiral d'où pend un petit balancier ; derrière sa tête, son **auréole
d'aiguilles**.

* Phase 1 « Le retour » : douze aiguilles. Phase 2 « L'usure » : la robe en lambeaux (son armature de laiton paraît), un
  second anneau d'aiguilles qui tourne à l'envers, des pierres en orbite. Phase 3 « Le commencement » : la capuche tombée,
  sa tête de pierre fêlée de lumière au centre d'une roue de 24 aiguilles.
* Clips : `frappe` et `frappe_envers` (le même coup joué à rebours : la marque d'abord), `aiguilles` (son auréole se vide)
  puis `retour` (elle se remplit), `colonnes` (il s'incline sur son bâton planté).
* Effets : l'aiguille lancée et qui revient, la marque du coup avant le coup, une colonne qui se relève, une pierre qui
  tombe vers le haut.
* Parties : tête, auréole, robe, bras, bâton, pierres.
* Son combat (les aiguilles du retour, le renvoi, les colonnes, l'annulation, les pierres en orbite) : §15.

#### Le Bibliothécaire (Archives Figées)

Un grand archiviste d'argent et de laiton en redingote gris ardoise (épaules marquées, taille cintrée, pans et basques
en tranches de pages), une poitrine de dos de livres, un haut col de couvertures bordeaux et, pour tête, une **lanterne**
dont la flamme éclaire une grande lentille-œil. **Six bras**, chacun son outil, son attaque et sa partie de frappe (chacun
peut être brisé) : deux bras en manches de redingote (le livre, la plume) et quatre bras de laiton ouvragé sortis du dos
par paires (le sceau et la loupe levés, la montre et le coupe-papier).

* Phase 1 « Le catalogue » : rangé. Phase 2 « Les feuillets » : sa poitrine s'ouvre comme un livre, deux couvertures en
  ailes, un éventail de pages. Phase 3 « L'index » : le verre de la lanterne brisé (flamme blanche), le toit de travers, le
  bas de la redingote déchiré : il flotte sur un tourbillon de pages.
* Clips : `plume`, `pages` (ses pages-lames), `tampon`, `coupe`, `rayon` (la loupe), `fige` (sa montre levée : le temps
  se fige, les couleurs se vident).
* Effets : la page-lame (elle tourne ; figée, elle sert de marche vers sa tête), la marque du sceau, l'encre, la tache de
  lumière de la loupe, l'anneau du temps figé, un bras brisé.
* Parties : tête, torse, jambes, pages, bras plume, bras livre, bras coupe-papier, bras tampon, bras loupe, bras montre.

#### La Sentinelle (Cadran Central)

Une grande chevalière de porcelaine blanche et d'or au **visage de cadran** (émail cerclé d'or, ses douze marques, deux
petites aiguilles qui disent l'heure, deux yeux de lumière à dix heures et deux heures), cape bleu nuit ; ses armes sont
les deux aiguilles d'une horloge géante : la grande, une lance d'or à fleuron, la petite, une large épée à pointe en pique.

* Phase 1 « L'heure juste » : dix heures dix. Phase 2 « Le contretemps » : porcelaine fêlée, verre étoilé, aiguilles à
  l'envers, un grand balancier spiral tourne dans son dos. Phase 3 « Midi » : armure éclatée sur des engrenages d'or, midi
  sur son visage, une couronne de rayons, ses deux armes jointes en une grande lame.
* Clips : `estoc`, `balayage` (ses aiguilles balaient l'arène), `heure` (son chiffre flamboie sur son visage : l'attaque
  qu'il annonce), `midi` (ses deux aiguilles levées se rejoignent).
* Effets : les douze chiffres I à XII (clip `chiffres`, une image par heure), la case sûre de midi et son alerte,
  l'étincelle d'un balayage ; `sentinelle_cadran_aiguilles` : les aiguilles géantes qui balaient l'arène (minute, heure,
  en alerte).
* Parties : cadran, torse, cape, bras, lance, épée, jambes, roue.
* Son combat (les heures et les lois des six mondes, elle vous observe, midi et ses cases sûres) : §19.

#### Dans les films de transition

Les six silhouettes des plans `monde_*` de « Le Balancier » et « Encore un tour » sont faites de ces dessins
(`story_horloger_art.guardian3`) : chaque gigaboss au repos (phase 1), lu dans sa planche (pour le Jardinier, une copie de
ses images de repos : `tools/assetgen/environment/horloger_gardiens/jardinier.png`), devenu une ombre (couleurs plongées
dans la nuit de son monde, seul ce qui brille brille encore, liseré de lumière en haut), qui respire, tournée vers le
milieu de l'image, et toujours à moitié là (ondulation, couleurs dédoublées, vacillement).

#### Tests

`tests/test_horloger_gigaboss.cpp` : chaque planche est la sortie de son générateur (`--check`, sauté sans
python3 + numpy + Pillow) ; trois planches de phase chacun, au format de la famille, avec les clips d'un boss et ceux de
ses attaques, des parties de frappe pour chaque image, la planche de ses effets ; aucun ennemi de `data/enemies` ne les
utilise encore.

## 12. Le Jardinier : son combat (Serre d'Avant)

Le gardien du premier monde, la **Serre d'Avant** (« une serre où les lianes poussaient trop vite »), est un **gigaboss
de raid** pour huit joueurs, bâti comme ceux d'Asterion ([RAIDS.md §7, §13](RAIDS.md#13-phase-4b-269--voidworm-graviton-titanus)) :
sa définition `data/enemies/jardinier.json` (le cerveau de ses attaques), sa routine `game/raid/JardinierRoutine`
(ses mécanismes, dans la simulation), les règles de son arène (`metadata.raid.gigaboss`, écrites par
`tools/levelgen/raid_jardinier.py`), la tactique des joueurs simulés `game/raid/bots/TacticJardinier.cpp`, sa fiche
(`data/raids/horloger_sheets.json`) et ses sprites (`tools/assetgen/characters/boss_o_jardinier.py`).

### Lui

Un vieux jardinier-automate voûté, d'une seule masse : un long manteau de feuilles cousues en écailles, serré d'une
ceinture de laiton, une bosse dans le dos ; sa tête posée au-dessus de ses épaules voûtées, un peu en avant : un
**masque de laiton long et creusé** au **long nez**, un sourcil de laiton qui descend vers le nez, des **yeux-cadrans**
enfoncés qui luisent en vert (l'œil proche a ses graduations et ses aiguilles), une fente de bouche à grille, des
aiguilles d'horloge sur le front, une **barbe de racines et de mousse**, et un grand **chapeau de jardinier** à large bord
en feuilles de laiton tressées ; une main devenue de **grandes cisailles**, l'autre une main de racines qui sème à la
volée ; des **jambes de ressorts** sous le manteau ; des lianes qui débordent des coutures ; son **balancier** bat
derrière une lucarne de laiton, sur sa poitrine. À moitié là, comme sa silhouette du film : un double de son contour,
un peu décalé. Ses trois phases changent sa silhouette : en phase 2, une haie de ronces lui pousse sur le dos et les
épaules et envahit son chapeau et sa barbe ; en phase 3, son grand ressort jaillit de son dos et se déroule, le cadran
de ses yeux s'emballe (aiguilles floues, lueurs cyan), des plaques de son manteau tombent (ses engrenages se voient),
des traînées de vitesse le suivent.

Images de 320 × 320 (pivot [160, 308]), dessinées 2,5 fois plus grandes en jeu ; sa boîte : 220 × 440 px. Ses
parties de frappe (profil « regions », [HITPARTS.md](HITPARTS.md)) : le **balancier** (point faible, × 2), la
**bosse** (blindée, × 0,5), les **cisailles** (blessent pendant ses attaques), la tête, les ressorts et le manteau.

### Le combat

| Phase | Seuil | Attaques (sa définition) | Mécanismes (sa routine) |
|---|---|---|---|
| 1 « La taille » | 100 % | racine traçante, volée d'épines, saut du ressort, pluie de pollen | coup de cisailles, semis |
| 2 « Les ronces » | 66 % | + tonnelle d'épines | coup de cisailles, semis, **ronces**, **remontoirs** (son écorce) |
| 3 « L'heure folle » | 33 % | ruée du Jardinier, racine, épines, tonnelle, saut | double coup de cisailles, semis, ronces, remontoirs, **l'heure folle** |

Son dernier ressort (dernier souffle) : dernier saut, dernière pluie de pollen.

* **Coup de cisailles** (toutes les phases) : ses cisailles s'ouvrent vers un joueur — un **coin** part de leur
  charnière, long de 1 500 px, annoncé 1,5 s (teinté, son bord se remplit) — puis ses lames se referment sur son
  milieu en 0,3 s et coupent qui s'y trouve (2 cœurs). On en sort au-dessus, au-dessous, au-delà de sa portée, ou
  **derrière un mur ou une liane** (la liane est coupée). Deux coups vers deux joueurs en phase 3.
* **Semis** (toutes les phases) : une graine sous **chaque joueur en jeu** ; deux secondes (du temps de la serre) plus
  tard, elle devient une **liane** de 96 px. Qui est encore dessus est **saisi** à son pied (tenu, piqué toutes les
  2,5 s) jusqu'à ce qu'un allié brise son **nœud** (un sauvetage) ou qu'elle le lâche au bout de 6 s. La liane reste
  10 s : son sommet est une **plateforme** (un collisionneur à sens unique du monde), sa tige un **abri** contre les
  cisailles.
* **Les ronces** (phases 2 et 3) : elles avancent depuis **les deux murs** (12 puis 15 px/s, jusqu'à 620 px de chaque
  mur, sur 64 px de haut : le sol seul depuis `HORLOGER_REVISION` 3, §24 ; 216 px avant) tant que son écorce tient ; elles blessent (aucun bouclier
  n'arrête les épines où l'on se tient) et rejettent vers le milieu. Quand son ressort se bloque, elles reculent (160 px/s) : la pression de placement se relâche.
* **Les remontoirs** (phases 2 et 3, son écorce : rien ne le blesse) : ses **quatre remontoirs** (§24 : deux sur les jardinières basses
  du 1er étage, à 18 tuiles des murs ; deux sur celles du 4e étage, à 68 tuiles des murs : tous au-dessus des ronces), le cadre des
  évents de Pyroclast : 2,5 s sur un remontoir le bloque 20 s (× 1,35 à deux joueurs, × 2 seul) ; un remontoir libre
  crache un jet de sève à tour de rôle. Les quatre bloqués ensemble : **son ressort se bloque**, il s'effondre au sol
  16 s, prend × 2,5 dégâts, son **balancier** et ses deux **ressorts** sont à nu (chacun brisé lui ôte 5 % de sa vie).
* **L'heure folle** (phase 3) : **le temps de toute l'arène va plus vite** — × 1,25, et toutes les 22 s un
  **emballement** de 8 s à × 1,6, annoncé 3 s avant par un **tic-tac qui s'emballe** (le son, une alerte, un cadran
  au-dessus de lui dont les aiguilles accélèrent, l'arène teintée de cyan) : ses déplacements et ses attaques, ses
  tirs, les effets qui durent, ses lianes, ses ronces, ses cisailles et les plateformes mobiles. **Les joueurs gardent
  leur temps** (ce qui garde le combat juste et lisible : une annonce de 1,5 s dure moins longtemps, mais on court
  toujours à la même vitesse), et le **Ralenti** (`time_slow`) ralentit la serre comme les autres ennemis. Quand son
  ressort se bloque, le temps reprend son cours.

À l'écran (`ui/screens/RaidGameScene.cpp`, l'affichage seul) : le coin des cisailles (teinté, son bord qui se remplit,
« CISAILLES » à sa charnière, puis ses deux lames qui se referment), la graine sous chaque joueur (un anneau qui se
ferme, à ses pieds, sous son nom), la liane qui pousse et le nœud d'un joueur saisi (« LIBÉREZ-LE »), les ronces le long
des murs, le cadran de l'heure folle au-dessus de lui et la serre teintée de cyan. Pour tous les gigaboss : les
étiquettes des marques sont dessinées après toutes les marques, et celle qu'un panneau du HUD ou un nom au-dessus d'un
joueur couvrirait ne l'est pas (jamais à moitié cachée) ; un nom au-dessus d'un joueur que couvrirait un panneau de
l'écran du raid (minicarte, objectifs, discussion…) n'est pas dessiné (`Hud::setLabelKeepOut`) ; les flèches du bord de
l'écran évitent les noms des joueurs, et les pensées des joueurs simulés d'un test évitent ces étiquettes et ces flèches
(dessinées juste avant elles).

Tout est dans la simulation à 120 Hz : ses horloges sont en **millièmes de pas** de la serre (1 000 par pas au tempo
normal), entiers, dans l'empreinte du gigaboss ; le tempo est appliqué par `GameWorld::setArenaTempo` (les ennemis, leurs
tirs, `BossHazards`, les plateformes mobiles ; × 1 partout ailleurs : mêmes nombres qu'avant, empreinte inchangée hors
de l'heure folle) ; les lianes sont des collisionneurs dynamiques « mobiles » (le graphe des joueurs simulés ne les
compte pas). Sa vie : celle de sa définition × `hpScale` × (1 + 0,55 × (joueurs − 1)), × la difficulté
([RAIDS.md §37](RAIDS.md#37-titan-13--des-décomptes-plus-de-plateformes-des-onglets-qui-ne-défilent-plus-des-gigaboss-à-leur-mesure)).

Ses marques sont des textures ([RAIDS.md §47](RAIDS.md#47-les-marques-des-gigaboss-en-textures)) : le coin de ses
cisailles en lumière de sève, ses deux lames d'acier qui se ferment avec leur traînée de coupe, la couture qui se remplit
avant le coup ; ses graines en sceaux qui se remplissent ; l'heure folle en brume dorée où dérivent des engrenages, sous un
cadran de laiton et de verre dont les aiguilles tournent au tempo de la serre. Les mécanismes de la Serre aussi : portail
de réparation en tourbillon, plaques lumineuses et levier de la mission « Tenir », clés, socles, barres et panneau de la
réparation.

### Son arène (`tools/levelgen/raid_jardinier.py`)

`fight(A, z, th, objective)` dessine, à partir de `z.x` d'une zone, l'arène au format des antres (`metadata.raid.arena` :
200 tuiles de large, sol à la rangée 62), six étages de corniches, ses remontoirs, ses orbes de vie cachés révélés à chaque
phase, le Jardinier, son combat, son objectif et ses règles (`rules()`, les nombres que lit sa routine).
**La Serre d'Avant l'appelle** (`tools/levelgen/raid_horloger.py`, `arena()` : sa zone 2, après l'antichambre où l'on
arrive du vestiaire ; objectif `serre_jardinier`, révision du monde 2) : la porte scellée « prochaine version » n'existe
plus, on entre dans l'arène et il se réveille. `lair(A, spec, n, …)` écrit une zone entière (antichambre et `fight()`).

**Sa vie partagée.** Dans un monde de l'Horloger, toutes les instances combattent le même Jardinier : sa routine prend la
part des autres instances que le relais donne à chaque pas (`RAID_STATE`, `raid::HeartShared::others`, en dix-millièmes,
appliquée au même pas sur tous les ordinateurs de l'instance) et compte la sienne ; `raid::RaidRun` la rapporte
(`Report::Kind::WorldBoss`, « world_boss » : tous les 10 s quand elle change, et à sa chute) ; le serveur garde la plus
grande part de chaque instance et écrit sa chute **une fois pour tous** quand les parts atteignent sa vie (son objectif
dans l'état du monde : le Dôme le dit « tombé »). Le jeu ne rapporte jamais l'objectif du gardien lui-même. Dans un test
local (le Dôme des administrateurs), sa chute est l'objectif accompli de la session : le Dôme le dit « tombé » aussi.

Lancé seul, le script écrit aussi son **arène d'essai** (`data/raids/essais/jardinier` : une branche d'une
zone, son antre) : `raid::Branch::builtin("jardinier")` la lit (jamais dans les branches d'Asterion ni dans « Simuler un
raid complet ») ; ADMINISTRATION › Raids › « Tester le raid » ne la liste plus (§22 : seules les parties du raid choisi ;
le Jardinier s'y teste dans son monde, zone 2) ; `--raid-test jardinier:1:8:<phase> --raid-bot` la filme
([BUILDING.md](BUILDING.md)). `--check` compare sans écrire.

### Sa fiche et ses statistiques

`data/raids/horloger_sheets.json` (le format des fiches d'Asterion : des mots, chaque nombre lu dans ses règles) :
CLANS › RAIDS › « Fiches de L'Horloger » (« FICHES DE L'HORLOGER » : ses boss seulement, voir « Chaque écran d'un événement
suit son raid ») et STATISTIQUES › Boss (catégorie « RAID L'HORLOGER ») :
son nom, ses phases, ses attaques dépliables avec leur exemple joué par le moteur, ses six mécanismes avec un schéma
animé (le coin des cisailles, la graine et la liane, les ronces, les remontoirs, la sève, le cadran de l'heure folle),
sa difficulté, ses statistiques (vie de 2 à 8 joueurs, phases, dégâts en cœurs, parties), « Où frapper ». Son badge
(« Cisailles du Jardinier », 2.142) et les récompenses du raid sont au [§ 26](#26-les-récompenses-de-lhorloger) ; son
combat d'essai ne compte pour rien.

### Les joueurs simulés (`game/raid/bots/TacticJardinier.cpp`)

Le coin des cisailles est lu comme un secteur (le `Danger::Line` d'un rayon qui balaie : sa charnière, son milieu, son
demi-angle, sa portée, son instant), chaque graine comme une zone à quitter avant qu'elle pousse (et sa tige), les
ronces comme une zone qui dure (avec ce qu'elles couvriront dans les deux secondes), ses remontoirs comme des places à
tenir ensemble (`readCommon`), le nœud d'un allié saisi comme la première cible ; leurs tirs prévus au tempo de l'arène.
Bouclier gardé pour ses cisailles, à nu tous sur un point faible à la fois.

### Mesure

Le banc des gigaboss ([RAIDS.md §36](RAIDS.md#36-joueurs-simulés-contre-les-gigaboss--mesure-sur-plusieurs-départs-carapaces-tenues-ensemble-284)),
sur son arène d'essai : huit joueurs simulés « Expert », sans invincibilité ni secours, plusieurs départs
(`COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=jardinier COSMIC_GOAT_SEEDS=8 cosmic_tests "raid GOAT bench"`). Le but : un
combat difficile mais gagnable, de 4 à 8 minutes pour huit bons joueurs.

| Réglage | Victoires | Durée des victoires | Ce qui a changé ensuite |
|---|---|---|---|
| 1 : vie × 0,22, ronces jusqu'à 680 px, remontoirs près des murs | 4 / 6 | 193 à 207 s | deux défaites en phase 3 (à 24 et 25 %) : les ronces sur les remontoirs, les réanimateurs morts dans les ronces ; trop court |
| 2 : vie × 0,36, ronces jusqu'à 620 px, remontoirs hors de leur portée | 6 / 6 | 296 à 860 s (moyenne 495 s) | le coin des cisailles restait où il avait été annoncé quand il marchait : sa charnière suit désormais sa main |
| 3 (retenu) : + la charnière qui suit, les ronces à travers le bouclier, aucun réanimateur envoyé dans les ronces | **7 / 8** | **265 à 503 s (moyenne 363 s, 6 min)** | — |

Au réglage retenu, la défaite (graine 2) tombe en phase 3 à 6 % de sa vie, après 555 s ; de 2 à 23 morts par
partie (11 en moyenne). Ce qui tue : d'abord ses **cisailles** (on reste dans le coin), puis sa ruée, ses lianes
(saisi sous une graine) et son saut. Le test `raid GOAT (L'Horloger)` (8 joueurs simulés, une graine) le garde
gagnable en moins de 15 minutes.

### Versions

Le Jardinier ne change ni `kSimulationVersion` (23 depuis l'horlogerie de la 2.124.0), ni `kCoopSimulationVersion` (6),
ni `kRankingGeneration` (9), ni les empreintes de référence : l'arène et le combat sont nouveaux, `setArenaTempo` vaut 1 partout ailleurs (mêmes calculs, l'empreinte ne le lit que
s'il diffère de 1), et aucun niveau solo, de coopération ni d'Asterion ne contient le Jardinier. `TITAN_REVISION` (Asterion)
ne change pas ; son arène d'essai a sa propre révision (`TRIAL_REVISION` 1). La Serre d'Avant, qui l'accueille désormais
dans sa zone 2, passe à la révision de monde 2 (`WORLD_REVISION` de `raid_horloger.py` : l'empreinte du relais
« <révision du monde>.<HORLOGER_REVISION> » change, une instance ne mêle pas les deux arènes) ; `HORLOGER_REVISION` ne change pas. Fichiers générés mis à jour : ses
assets dans `data/assets/code_refs.json` et `asset_versions.json` (`python3 tools/assets/code_refs.py`), ses
animations dans les règles que garde le serveur (`server/src/enemyFormat.json` :
`COSMIC_WRITE_ENEMY_FORMAT=1 cosmic_tests "server keeps"`), le catalogue des textes (`tools/i18n/extract.py`) ; le
compte des boss à parties de `tests/test_hitparts.cpp` passe à 50.

### Tests

`tests/test_raid_jardinier.cpp` : ses sprites et son arène sont la sortie de leurs générateurs ; énorme, trois phases,
sa vie de 2 à 8 joueurs ; la même empreinte sur deux ordinateurs et par le relais, à 2 et 8 joueurs (phase 3 comprise) ;
ses cisailles coupent qui est dans leur coin, pas à côté ; une graine sous chaque joueur, la liane plateforme, le joueur
saisi tenu puis libéré ; les ronces qui avancent puis reculent, les quatre remontoirs, son point faible ; l'heure folle
(annoncée, emballée, jamais le temps des joueurs, normal quand il est à terre) ; ce que l'écran dessine ; la tactique ;
8 joueurs simulés invincibles bloquent son ressort depuis sa phase 2 ; sa fiche (sans problème, ses mécanismes par
phase) et ses panneaux mesurés en 1280 × 720 et 1920 × 1080, en français et en anglais.

## 13. Le Glacier de Demain et son gardien, le Colosse de givre

Le deuxième monde, à 4 h sur le cadran : **« la neige y tombe au ralenti »**. Il suit le chemin de la Serre à l'identique : la
même grille, les mêmes quatre missions, la même réparation partagée, le même film, le même portail, le même vestiaire, et un
gardien qui ne tombe qu'une fois pour tous. Le Dôme le montre désormais **ouvert** (sa réparation, ses missions et qui les a
faites, son gardien endormi, éveillé ou tombé) ; le serveur y fait entrer les groupes.

### La carte (`tools/levelgen/raid_horloger.py`, `glacier()`)

`grid_world()` construit la Serre et le Glacier avec le même `GridBuilder` : un monde y est décrit par `SERRE_WORLD` ou
`GLACIER_WORLD` (son plan, ses renforts, ses gardes, ses défenses, sa loi, sa lumière, la mission de son puits). La sortie de la
Serre est **inchangée à l'octet**. Le Glacier : 524 × 80 tuiles, 5 étages × 5 secteurs autour du puits central, les balcons, un
point de contrôle par aile, les barrages, deux chemins par étage (escaliers ; monte-charge à l'est du 2e au 3e étage et à
l'ouest du 3e au 4e), **dix embuscades à plusieurs mini-boss**, **onze missions** (le grand sablier du puits à défendre ;
plaques ×3, clés ×3, pièces ×2, défense ×2 dans les ailes ; poids total 100 %), chacune après ses embuscades. Son gardien :
`glacier_colosse` (zone 2).

**Sa loi du temps se joue dans la carte**, avec les mécanismes de l'Échappement (`docs/LEVEL_FORMAT.md`, Horlogerie), tous de
son monde (`world: glacier`) :

* **la glace qui glisse** (`glacier_ice`) à l'arrivée de chaque aile, avant son point de contrôle ;
* **un champ temporel lent** (H5, × 0,5) avant chaque montée : la neige — et qui la traverse — y va deux fois moins vite ;
* **un sablier gelé** (H10) dans chaque salle d'embuscade et près de chaque pressoir défendu : frappé, il fige ennemis et tirs
  autour de lui 4 s ;
* **des flocons porteurs** (H9) : deux dans chaque secteur de mission, et une colonne de trois qui descend le puits central ;
* **l'avalanche au ralenti**, son danger périodique (premier étage, à l'est, toutes les 75 s, jusqu'à la réparation : montez sur
  les corniches), dessinée en textures (style `snow` d'une zone de dégâts).

**Le bestiaire** (`WORLD_ENEMIES["glacier"]`, aucun ennemi d'Asterion, vérifié) : les gardiens de Glacior et leurs échos en
mini-boss — **Glaciarque**, **Hydre de givre**, **Cryowyrm**, **Aurorax**, **Wyrm hurlante** — et des créatures de glace (fouisseur
de glace, gloop de glace, **tisseuse de givre** ajoutée pour les vagues, fleur de givre sur les corniches, feu follet gelé et
bombardier cryogénique dans l'air). Ses gardiens sont plus lourds que ceux de la Serre (80 à 120 PV contre 60 à 95) : chaque
embuscade a deux mini-boss ensemble dans sa dernière vague (un lourd et un plus léger), **trois** aux deux du cinquième étage,
et un de plus dans une vague plus tôt à partir du quatrième étage (26 mini-boss en tout) ; jamais la même composition deux
fois, jamais trois fois le même dans une vague. Les mini-boss sont **en gras**.

| Étage, aile | Mission | Vague 1 | Vague 2 | Vague 3 | Vague 4 | Vague 5 |
|---|---|---|---|---|---|---|
| 1 est | clés | fouisseur de glace, fleur de givre ×2, bombardier cryogénique | fouisseur de glace, gloop de glace, tisseuse de givre, feu follet gelé | gloop de glace, tisseuse de givre, fleur de givre, bombardier cryogénique, feu follet gelé | gloop de glace, fouisseur de glace, fleur de givre, bombardier cryogénique | **Glaciarque**, **écho de l'Hydre de givre**, fleur de givre, feu follet gelé |
| 1 ouest | plaques | fouisseur de glace, gloop de glace, fleur de givre, feu follet gelé | gloop de glace, tisseuse de givre, fleur de givre, bombardier cryogénique | fouisseur de glace ×2, fleur de givre, feu follet gelé, bombardier cryogénique | fouisseur de glace, gloop de glace, fleur de givre, tisseuse de givre, bombardier cryogénique | **Aurorax**, **écho du Cryowyrm**, fleur de givre, feu follet gelé |
| 2 est | pièces | gloop de glace ×2, fleur de givre, bombardier cryogénique | fouisseur de glace, tisseuse de givre, fleur de givre, feu follet gelé | fouisseur de glace, gloop de glace, tisseuse de givre, bombardier cryogénique ×2 | gloop de glace, fleur de givre, tisseuse de givre, bombardier cryogénique, feu follet gelé | **écho de la Wyrm hurlante**, **Cryowyrm**, fleur de givre, feu follet gelé |
| 2 ouest | défense | fouisseur de glace ×2, fleur de givre, feu follet gelé | gloop de glace, fleur de givre, tisseuse de givre, bombardier cryogénique | fouisseur de glace, gloop de glace, fleur de givre, feu follet gelé ×2 | fouisseur de glace, tisseuse de givre, fleur de givre, bombardier cryogénique, feu follet gelé | **écho d'Aurorax**, **Hydre de givre**, fleur de givre, bombardier cryogénique |
| 3 est | plaques | gloop de glace, tisseuse de givre, fleur de givre, bombardier cryogénique | fouisseur de glace ×2, fleur de givre, feu follet gelé, bombardier cryogénique | gloop de glace, fouisseur de glace, fleur de givre ×2, feu follet gelé | fouisseur de glace, fleur de givre, tisseuse de givre, bombardier cryogénique | **Wyrm hurlante**, **Hydre de givre**, fleur de givre, feu follet gelé |
| 3 ouest | pièces | fouisseur de glace, fleur de givre ×2, feu follet gelé | gloop de glace, fouisseur de glace, tisseuse de givre, bombardier cryogénique | fouisseur de glace, tisseuse de givre, fleur de givre, bombardier cryogénique, feu follet gelé | gloop de glace ×2, fleur de givre, feu follet gelé | **écho du Glaciarque**, **écho du Cryowyrm**, fleur de givre, bombardier cryogénique |
| 4 est | défense | gloop de glace, fleur de givre, tisseuse de givre, feu follet gelé | fouisseur de glace ×2, fleur de givre, bombardier cryogénique | gloop de glace, tisseuse de givre, fleur de givre, bombardier cryogénique, feu follet gelé | **Hydre de givre**, gloop de glace, fleur de givre, feu follet gelé | **écho d'Aurorax**, **Cryowyrm**, tisseuse de givre, bombardier cryogénique |
| 4 ouest | clés | fouisseur de glace, gloop de glace, fleur de givre, bombardier cryogénique, feu follet gelé | tisseuse de givre, fleur de givre ×2, bombardier cryogénique | fouisseur de glace, gloop de glace, tisseuse de givre, feu follet gelé | **écho du Cryowyrm**, fouisseur de glace, fleur de givre, bombardier cryogénique | **Aurorax**, **écho de l'Hydre de givre**, fleur de givre, feu follet gelé, bombardier cryogénique |
| 5 est | clés | gloop de glace ×2, fleur de givre, feu follet gelé, bombardier cryogénique | fouisseur de glace, tisseuse de givre, fleur de givre, feu follet gelé | **Cryowyrm**, fouisseur de glace, fleur de givre, bombardier cryogénique | gloop de glace, fleur de givre, tisseuse de givre, feu follet gelé, bombardier cryogénique | **écho de la Wyrm hurlante**, **écho de l'Hydre de givre**, **écho du Cryowyrm**, fleur de givre, bombardier cryogénique |
| 5 ouest | plaques | fouisseur de glace, gloop de glace, fleur de givre ×2, bombardier cryogénique | fouisseur de glace, tisseuse de givre, feu follet gelé, bombardier cryogénique | **écho de l'Hydre de givre**, gloop de glace, fleur de givre, feu follet gelé | fouisseur de glace, tisseuse de givre, fleur de givre, bombardier cryogénique | **Glaciarque**, **écho du Cryowyrm**, **Hydre de givre**, fleur de givre, feu follet gelé |

Dans les missions : clés (renforts) — **écho du Cryowyrm** et feu follet gelé, puis fouisseur, bombardier et gloop ; plaques —
**Hydre de givre** et bombardier, puis gloop, feu follet et tisseuse ; défenses — quatre vagues (une fois chacune), l'**écho du Cryowyrm**
dans la troisième ; le grand sablier — le **Glaciarque** dans sa troisième vague ; pièces — gardées par l'**Hydre de givre** (2e
étage) et l'**écho de l'Hydre de givre** (3e étage).

**Durée estimée pour 8 joueurs : 53,5 min** (`estimate_minutes`, le modèle de la Serre ; les champs lents traversés y sont comptés ;
le script refuse un Glacier hors de 45 à 55 min). La vue d'ensemble : `python3 tools/levelgen/raid_horloger.py --map
glacier.png glacier` (ses mécanismes y sont dessinés et légendés).

### Le Colosse de givre : son combat

Sa définition `data/enemies/colosse_givre.json` (le cerveau de ses attaques : coup de poing, pics de glace, grêle de givre,
ruée sur les poings, bond ; son dernier souffle : dernier bond, dernière grêle), ses dessins validés
(`tools/assetgen/characters/boss_o_colosse.py` : 320 × 320, échelle 2,5, sa boîte 260 × 420 px) et leurs parties de frappe
« rig » (écrites par son générateur ; `hitparts.py` les garde : `KIT_RIGS`) : le **sablier** (point faible, × 2), les **poings**
(blessent pendant ses attaques), la **glace** (blindée, × 0,5), la tête, le torse, les bras et les jambes. Sa routine
`game/raid/ColosseRoutine` (dans la simulation, ses horloges en pas entiers, dans l'empreinte du gigaboss), les règles de son arène
(`metadata.raid.gigaboss`, écrites par `tools/levelgen/raid_colosse.py`).

| Phase | Seuil | Attaques (sa définition) | Mécanismes (sa routine) |
|---|---|---|---|
| 1 « Le temps suspendu » | 100 % | coup de poing, pics de glace, grêle de givre | éclats suspendus, souffle de givre |
| 2 « Le givre gagne » | 66 % | + ruée sur les poings | éclats, souffle, **flocons géants**, **balanciers gelés** (sa carapace) |
| 3 « Le sablier brisé » | 33 % | + bond du Colosse | deux éclats chacun, deux joueurs gelés à la fois, flocons, balanciers, **le sablier retourné** |

* **Éclats suspendus** (toutes les phases) : des éclats de glace se forment autour de chaque joueur en jeu (un, deux en phase 3),
  visent l'endroit où il se tient et **restent suspendus** 2,2 s (2 s, 1,8 s), une ligne de givre montrant leur trajet ; puis
  **ils repartent tous en même temps**, en ligne droite, à 760 px/s (un mur les arrête). On quitte leur ligne pendant qu'ils
  sont suspendus.
* **Souffle de givre** (toutes les phases) : sa marque suit un joueur 1,6 s, se fige 0,45 s, puis **gèle** qui se trouve au bout
  (un mur entre lui et le joueur l'en protège) : le joueur est tenu dans un **bloc de glace** (un ennemi, la glace du Colosse),
  blessé toutes les 2,5 s, jusqu'à ce que **ses alliés brisent la glace en la frappant** (un sauvetage) ou qu'elle fonde au bout de
  7 s. Deux joueurs à la fois en phase 3, jamais tous les joueurs (il en reste toujours un pour briser la glace).
* **Flocons géants** (phases 2 et 3) : un flocon géant tombe **au ralenti** (3 s) au-dessus de chaque joueur, sur le sol sous lui,
  puis écrase 72 px de chaque côté de sa marque (2 cœurs). On a le temps de quitter la marque.
* **Le sablier retourné** (phase 3) : toutes les 20 s, il lève son sablier et le retourne : un **cercle de temps ralenti** de
  560 px s'étend autour de lui, annoncé 2,5 s ; qui est dedans quand il le retourne est **ralenti (× 0,5) pendant 6 s**
  (`Player::applySlow`, dans la simulation) — tout ralentit autour de lui, pas lui.
* **Les balanciers gelés**, sa mécanique de groupe (phases 2 et 3, sa carapace de givre : rien ne le blesse) : ses **quatre
  balanciers** (deux au sol, deux sur des corniches hautes près des murs : les « évents » des règles, comme les remontoirs du
  Jardinier) se relancent en 2,5 s de présence (× 1,35 à deux joueurs, × 2 seul) et se figent de nouveau au bout de 20 s ; un
  balancier encore gelé souffle une **bise** à tour de rôle (une colonne de 128 px). Les quatre relancés ensemble, **le temps
  reprend** : sa carapace éclate, il **tombe à genoux** 16 s, prend × 2,5 dégâts, son **sablier** est à nu (un point faible qui
  lui ôte 10 % de sa vie).

Sa vie : celle de sa définition × 0,34 × (1 + 0,55 × (joueurs − 1)), × la difficulté. **Sa vie est partagée** par toutes les
instances du Glacier exactement comme celle du Jardinier (§12) : la part des autres instances prise au même pas
(`RAID_STATE`), la sienne rapportée (« world_boss », tous les 10 s et à sa chute), sa chute écrite une fois pour tous par le
serveur ; le jeu ne rapporte jamais l'objectif `glacier_colosse` lui-même.

**À l'écran, que des textures** (règle du propriétaire : aucun effet en formes brutes) : chaque marque de son combat est une
image (`BossMark::Kind::Clip`, et `BossMark::sheet` pour une planche à elle ; ses règles disent `textured` : l'anneau de l'écran
autour de ses balanciers n'est pas dessiné) :

| Effet | Texture |
|---|---|
| éclat qui se forme, suspendu, en vol | `colosse_givre_fx` : `eclat_forme`, `eclat`, `eclat_vol` (ses dessins validés) |
| ligne d'un éclat suspendu, ligne de son souffle | `colosse_givre_marques` : `trace` (des grains de givre en pointillé) |
| bout de son souffle (« GEL »), joueur gelé (« LIBÉREZ-LE »), son sablier levé (« SABLIER ») | `colosse_givre_marques` : `cible` (un anneau de cristaux qui se remplit) |
| glace qui tient un joueur | l'ennemi `colosse_givre_glace` : `colosse_givre_fx` `gel`, `gel_fele`, `gel_brise` |
| marque d'un flocon géant, sa chute, son écrasement | `colosse_givre_marques` : `marque_sol` ; `colosse_givre_fx` : `flocon`, `flocon_impact` |
| cercle du temps ralenti, joueur ralenti | `colosse_givre_fx` : `ralenti` |
| balancier relancé, balancier gelé, relance en cours, bise | `colosse_givre_marques` : `balancier`, `balancier_gele`, `jauge`, `bise` |
| son sablier à nu (point faible) | l'ennemi `colosse_givre_sablier` : `colosse_givre_fx` `ralenti`, `eclat_forme`, `gel_brise` |
| champ temporel (H5), bulle d'un sablier gelé frappé (H10) | `sprites/objects/clockwork/temps_fx.png` : `bulle`, `gel` (teintées aux couleurs du monde ; partout où ces mécanismes servent) |
| avalanche au ralenti | `avalanche_lente` : `surface`, `body` |

Ces textures sont dessinées par `tools/assetgen/environment/horloger_glace_fx.py` (déterministe, `--check`) ; les deux petits
ennemis du combat (`colosse_givre_sablier`, `colosse_givre_glace`) prennent leurs images dans la planche d'effets validée, sans
nouveau dessin (leurs animations sont écrites par `boss_o_colosse.py`, ses planches inchangées à l'octet).

### Son arène, sa fiche, ses joueurs simulés

`tools/levelgen/raid_colosse.py` : `fight()` dessine l'arène au format des antres (200 tuiles, sol à la rangée 62, six étages
de corniches de glace, ses quatre balanciers, ses orbes de vie cachés révélés à chaque phase) et ses règles (`rules()`) ; le
Glacier l'appelle (`arena()`, zone 2) ; lancé seul, il écrit son **arène d'essai** `data/raids/essais/colosse`
(`--raid-test colosse:1:8:<phase> --raid-bot` ; « Tester le raid » : le Glacier, zone 2, §22). Dans une arène d'essai (sans monde à réparer),
la barre « RÉPARATION » n'est plus affichée (elle l'était aussi pour celle du Jardinier).

Sa fiche (`data/raids/horloger_sheets.json`, le monde « GLACIER DE DEMAIN ») : ses phases, ses attaques, ses six mécanismes
avec leur schéma animé (en textures : les éclats suspendus, le souffle et la glace, les flocons, le cercle du temps ralenti, les
balanciers, la bise), ses statistiques (STATISTIQUES › Boss, « RAID L'HORLOGER »).

Les joueurs simulés (`game/raid/bots/TacticColosse.cpp`) lisent la ligne de chaque éclat (jusqu'à leur envol), la marque de son
souffle, la marque de chaque flocon, son cercle de temps ralenti, ses balanciers à tenir ensemble (`readCommon`), et la glace d'un
allié gelé comme première cible.

### Mesure

* **Le combat** (le banc des gigaboss, son arène d'essai, 8 joueurs simulés « Expert », sans invincibilité ni secours, 6 départs :
  `COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=colosse COSMIC_GOAT_SEEDS=6 cosmic_tests "raid GOAT bench"`) : **6 victoires sur 6**, en
  **362 à 565 s (moyenne 456 s, 7,6 min)**, de 9 à 26 morts par partie (16 en moyenne) ; ce qui tue d'abord : les pics de
  glace, la ruée sur les poings, la grêle.
* **Le monde** (`horloger simulated raid … Glacier`, 8 joueurs simulés invincibles « Confirmé ») : les dix embuscades, les onze
  missions, le portail et le vestiaire en **32,5 min** de jeu (617 sauvetages du test), puis le Colosse tombe en **375 s** ; le
  Dôme le dit « tombé ».

### Versions

`kSimulationVersion` (23), `kCoopSimulationVersion` (6), `kRankingGeneration` (9), `TITAN_REVISION`, `HORLOGER_REVISION` (1) et
les empreintes de référence ne changent pas : le Glacier et son combat sont nouveaux, la Serre est la même à l'octet, les
textures du champ temporel et du sablier gelé ne sont que de l'affichage. Le Glacier a sa propre révision de monde
(`WORLD_REVISIONS["glacier"]` = 1 : l'empreinte de son relais « 1.1 ») ; l'arène d'essai du Colosse `TRIAL_REVISION` 1. Aucune
migration : le serveur garde le même schéma (0280) ; son catalogue `server/src/raidHorloger.json` (régénéré) contient le Glacier
et **se déploie avec le jeu**. Fichiers générés à jour : `data/assets/code_refs.json`, `asset_versions.json`,
`server/src/enemyFormat.json`, le catalogue des textes ; le compte des boss à parties de `tests/test_hitparts.cpp` passe à 51.

### Tests

`tests/test_raid_colosse.cpp` : son arène d'essai est la sortie de son générateur ; énorme, trois phases, sa vie de 2 à 8
joueurs ; la même empreinte sur deux ordinateurs et par le relais, à 2 et 8 joueurs (phase 3 comprise) ; ses éclats frappent qui
reste sur leur ligne, pas qui l'a quittée ; son souffle gèle, tient, la glace brisée libère ; ses flocons écrasent leur marque,
pas à côté ; son sablier ralentit qui est dans son cercle, pas dehors ; ses quatre balanciers relancés ensemble : à genoux, son
sablier à nu, sa part de vie ; sa vie partagée dans le Glacier (« world_boss », jamais son objectif) ; **l'écran ne dessine que
des textures** ; la tactique ; 8 joueurs simulés brisent sa carapace ; sa fiche et ses panneaux mesurés (1280 × 720,
1920 × 1080, français et anglais). `tests/test_raid_horloger.cpp` : la Serre et le Glacier ouverts dans le catalogue et le
Dôme, chacun atteint étage par étage, le bestiaire des deux, le raid simulé du Glacier jusqu'à la chute du Colosse.
`server/test/raidHorloger.test.ts` : le catalogue du Glacier (missions, embuscades, portail, gardien, empreinte du relais), le
Dôme et l'entrée dans le Glacier.

## 14. La Forge en Boucle et son gardien, le Forgeron-fourneau

Le troisième monde, à 6 h sur le cadran : **« la même heure recommence »**. Il suit le chemin de la Serre et du Glacier : la même
grille, les mêmes quatre missions, la même réparation partagée, le même film, le même portail, le même vestiaire, et un gardien
qui ne tombe qu'une fois pour tous. Le Dôme le montre **ouvert** ; le serveur y fait entrer les groupes.

### La carte (`tools/levelgen/raid_horloger.py`, `forge()`)

`grid_world()` la construit avec le même `GridBuilder`, décrite par `FORGE_WORLD` (`FORGE_PLAN`, ses renforts, ses gardes, ses
défenses, sa loi, sa lumière, la mission de son puits). Les sorties de la Serre et du Glacier sont **inchangées à l'octet**. La
Forge : 524 × 80 tuiles, 5 étages × 5 secteurs autour du puits central, les balcons, un point de contrôle par aile, les barrages,
deux chemins par étage (escaliers ; monte-charge à l'est du 2e au 3e étage et à l'ouest du 3e au 4e), **dix embuscades à
plusieurs mini-boss**, **onze missions** (le grand balancier du puits à défendre ; plaques ×3, clés ×3, pièces ×2, défense ×2
dans les ailes ; poids total 100 %), chacune après ses embuscades. Son gardien : `forge_forgeron` (zone 2).

**Sa loi du temps se joue dans la carte**, avec les mécanismes de l'Échappement (`docs/LEVEL_FORMAT.md`, Horlogerie), tous de son
monde (`world: forge`) :

* **la salle de la boucle**, à l'arrivée de chaque aile (dix en tout), avant son embuscade : une **boucle temporelle** (H11)
  la couvre — toutes les 8 s, ce qu'elle tient revient à son départ —, avec **l'écho de Nova** (H12 : chaque joueur entré y
  rejoue le tour d'avant), des **marches d'échappement** (H3) qui montent vers un **engrenage** (H1, un orbe d'énergie sur sa
  couronne) que la boucle ramène au départ, et sa **vanne** : un mur et sa porte, ouverts pour de bon quand **un joueur et un
  écho** tiennent sa **plaque** (H13) ensemble (`metadata.raid.coop`, nouveau champ `echoes` : `game/raid/RaidRun` compte les
  échos montrés sur la plaque). Seul, on reste un tour sur la plaque et on y trouve son écho au tour suivant ; un groupe laisse
  l'un des siens le faire. La vanne attend les embuscades des étages du dessous de son aile. Le compteur de la plaque dit
  « joueurs + échos / besoin » ;
* **la coulée de lave**, son danger périodique (premier étage, à l'est, toutes les 75 s, jusqu'à la réparation : montez sur les
  grilles) : la lave **coule depuis le mur de son aile** et s'étale le long du sol (style `coulee` d'une zone de dégâts, sa
  propriété `from`), dessinée comme un liquide (`LiquidBody`, l'aspect `magma`), un halo sur son front qui avance ;
* **les enclumes** de la Forge (`horloger_enclume`) parmi les décors de ses secteurs, des braises qui montent.

**Le bestiaire** (`WORLD_ENEMIES["forge"]`, aucun ennemi d'Asterion, vérifié) : les gardiens de Pyralis et leurs échos en
mini-boss — **Magmaroth**, **Ignivore**, **Cœur du Creuset**, **Pyrogyre**, **Forgeron Primordial** — et des créatures de la
forge (tisseuse ardente, petit gloop de magma, fleur de cendre sur les grilles, drone du Titan dans l'air). Chaque embuscade a
deux mini-boss ensemble dans sa dernière vague, **trois** aux deux du cinquième étage, et un de plus dans une vague plus tôt à
partir du quatrième étage (26 mini-boss en tout) ; jamais la même composition deux fois, jamais trois fois le même dans une
vague. Les mini-boss sont **en gras**.

| Étage, aile | Mission | Vague 1 | Vague 2 | Vague 3 | Vague 4 | Vague 5 |
|---|---|---|---|---|---|---|
| 1 est | clés | petit gloop de magma ×2, fleur de cendre, drone du Titan | tisseuse ardente, fleur de cendre ×2 | tisseuse ardente, petit gloop de magma, fleur de cendre, drone du Titan | tisseuse ardente ×2, fleur de cendre | **Magmaroth**, **écho du Forgeron Primordial**, fleur de cendre, drone du Titan |
| 1 ouest | plaques | tisseuse ardente, petit gloop de magma, fleur de cendre, drone du Titan | tisseuse ardente ×2, fleur de cendre | petit gloop de magma ×2, fleur de cendre, drone du Titan | tisseuse ardente, fleur de cendre, drone du Titan | **écho de Magmaroth**, **Ignivore**, fleur de cendre, drone du Titan |
| 2 est | pièces | tisseuse ardente ×2, fleur de cendre | petit gloop de magma, fleur de cendre, drone du Titan ×2 | tisseuse ardente, petit gloop de magma, fleur de cendre ×2 | tisseuse ardente, fleur de cendre, drone du Titan | **Magmaroth**, **Forgeron Primordial**, fleur de cendre, drone du Titan |
| 2 ouest | défense | tisseuse ardente, petit gloop de magma, fleur de cendre, drone du Titan | petit gloop de magma ×2, fleur de cendre, drone du Titan | tisseuse ardente ×2, fleur de cendre, drone du Titan | tisseuse ardente, fleur de cendre ×2 | **Forgeron Primordial**, **écho de Magmaroth**, fleur de cendre, drone du Titan |
| 3 est | plaques | tisseuse ardente, fleur de cendre, drone du Titan | tisseuse ardente, petit gloop de magma ×2, fleur de cendre | petit gloop de magma, fleur de cendre ×2, drone du Titan | tisseuse ardente ×2, fleur de cendre | **écho du Forgeron Primordial**, **écho d'Ignivore**, fleur de cendre, drone du Titan |
| 3 ouest | clés | petit gloop de magma ×2, fleur de cendre ×2 | tisseuse ardente ×2, fleur de cendre, drone du Titan | tisseuse ardente, fleur de cendre, drone du Titan ×2 | tisseuse ardente, petit gloop de magma, fleur de cendre | **Forgeron Primordial**, **écho d'Ignivore**, fleur de cendre, drone du Titan |
| 4 est | défense | tisseuse ardente ×2, fleur de cendre | petit gloop de magma, fleur de cendre, drone du Titan | **écho du Cœur du Creuset**, tisseuse ardente, fleur de cendre | tisseuse ardente, petit gloop de magma, fleur de cendre, drone du Titan | **Pyrogyre**, **écho de Magmaroth**, fleur de cendre, drone du Titan |
| 4 ouest | pièces | tisseuse ardente, petit gloop de magma, fleur de cendre, drone du Titan | tisseuse ardente ×2, fleur de cendre | **écho de Pyrogyre**, petit gloop de magma, fleur de cendre, drone du Titan | tisseuse ardente, fleur de cendre ×2 | **Cœur du Creuset**, **écho d'Ignivore**, fleur de cendre, drone du Titan |
| 5 est | clés | petit gloop de magma ×2, fleur de cendre, drone du Titan | tisseuse ardente, fleur de cendre ×2 | **Pyrogyre**, tisseuse ardente, fleur de cendre | tisseuse ardente ×2, fleur de cendre, drone du Titan | **Ignivore**, **écho de Magmaroth**, **écho de Pyrogyre**, fleur de cendre, drone du Titan |
| 5 ouest | plaques | tisseuse ardente, petit gloop de magma, fleur de cendre, drone du Titan | tisseuse ardente ×2, fleur de cendre | **Cœur du Creuset**, petit gloop de magma, fleur de cendre, drone du Titan | tisseuse ardente, petit gloop de magma, fleur de cendre | **Magmaroth**, **écho d'Ignivore**, **écho du Forgeron Primordial**, fleur de cendre, drone du Titan |

Dans les missions : clés (renforts) — **écho d'Ignivore** et drone, puis tisseuse, petit gloop et drone ; plaques —
**Ignivore** et drone, puis tisseuse, petit gloop et drone ; défenses — quatre vagues (une fois chacune), l'**écho de Magmaroth** dans la troisième ; le grand
balancier — **Magmaroth** dans sa troisième vague ; pièces — gardées par l'**écho de Magmaroth** (2e étage) et l'**écho du
Forgeron Primordial** (4e étage) ; les escaliers gardés par des tisseuses, des petits gloops, des fleurs de cendre et des
drones.

**Durée estimée pour 8 joueurs : 54,3 min** (`estimate_minutes`, le modèle de la Serre ; chaque vanne y compte un tour de boucle
et l'ouverture ; le script refuse une Forge hors de 45 à 55 min). La vue d'ensemble : `python3 tools/levelgen/raid_horloger.py
--map forge.png forge` (ses boucles, vannes, marches d'échappement, engrenages et plaques y sont dessinés et légendés).

### Le Forgeron-fourneau : son combat

Sa définition `data/enemies/forgeron_fourneau.json` (le cerveau de ses attaques : coup de marteau, balayage du marteau, gerbe de
la cheminée, pluie de scories, ruée du fourneau ; son dernier souffle : deux derniers coups de marteau), ses dessins validés
(`tools/assetgen/characters/boss_o_forgeron.py`, §11 ; échelle 2,5, sa boîte 240 × 440 px) et leurs parties de frappe « rig »
(`KIT_RIGS` de `hitparts.py`) : le **balancier** (point faible, × 2), le **marteau** (blesse), les **bras** (blessent pendant ses
coups de marteau et ses balayages), la **cheminée** (blindée, × 0,5), la tête, le fourneau et les jambes. Sa routine
`game/raid/ForgeronRoutine` (dans la simulation, ses horloges en pas entiers, dans l'empreinte du gigaboss), les règles de son
arène (`metadata.raid.gigaboss`, écrites par `tools/levelgen/raid_forgeron.py`).

| Phase | Seuil | Attaques (sa définition) | Mécanismes (sa routine) |
|---|---|---|---|
| 1 « La première heure » | 100 % | coup de marteau, balayage, gerbe de la cheminée | le rembobinage, le balancier (un joueur de chaque côté) |
| 2 « La surchauffe » | 66 % | + pluie de scories | rembobinage, balancier, **les échos de la boucle** |
| 3 « La boucle folle » | 33 % | + ruée du fourneau | rembobinage, balancier (**deux** de chaque côté), échos **qui relancent leurs ondes de choc** |

* **Ses coups de marteau** (toutes les phases) : le marteau s'abat devant lui et deux **ondes de choc** courent le long du sol
  jusqu'aux murs : on les saute, ou on se tient sur les grilles de ses quatre étages.
* **Le rembobinage** (toutes les phases) : son combat tourne en **boucles de 20 s**. 10 s avant la fin d'une boucle, il retient
  l'heure (sa vie d'alors) ; à la fin, il **rembobine sa vie jusqu'à cette heure**, sauf si son balancier est brisé : ce qu'on lui
  a pris dans les 10 dernières secondes revient.
* **Le balancier**, sa mécanique de groupe : 8 s avant chaque rembobinage, son **balancier** sort dans son dos (un ennemi,
  `forgeron_fourneau_balancier`, ses PV selon les joueurs), pendu sous celui que son bras de bronze tient dans ses planches
  (`WHEEL` de `raid_forgeron.py` : sa tige part du disque dessiné ; pas par-dessus, car un tir qui touche une partie de son corps
  est pour son corps, le premier ennemi atteint). Il est **gardé** (rien ne l'entame) tant que le Forgeron n'est pas
  **pris en tenaille** : des joueurs **des deux côtés de lui**, à moins de 760 px (420 px avant les gradins de §24) et 320 px de haut (un par côté, **deux en
  phase 3** ; un seul quand cinq joueurs ou moins sont en jeu ; aucun seul). Brisé, l'heure ne revient pas et il chancelle 3 s.
  Tant que le balancier est sorti, il ne se retourne pas.
* **Les échos de la boucle** (à partir de la phase 2) : chaque coup de marteau de la boucle précédente **revient au même moment
  de la boucle, là où il est tombé** : la chaleur monte du sol 1,2 s, puis un **marteau fantôme** frappe sa marque (220 × 150 px,
  un cœur) ; en phase 3, il relance ses deux ondes de choc depuis là.

**Sa vie est partagée** par toutes les instances de la Forge (« world_boss », §12) : la part des autres instances prise au même
pas, la sienne rapportée tous les 10 s et à sa chute, sa chute écrite une fois pour tous par le serveur (le jeu ne rapporte
jamais l'objectif `forge_forgeron` lui-même). Le rembobinage **ne rend jamais ce que les autres instances ont pris** : il ne
reprend que la part de cette instance, jusqu'à l'heure retenue, et sa vie ne dépasse jamais celle du monde. **La part rapportée
reste vraie** : seulement ce qu'aucun rembobinage ne peut plus reprendre (la part à l'heure retenue, toute la part une fois le
balancier brisé ou à sa chute) ; jamais plus que ce qui a été vraiment pris, jamais moins que ce qui a déjà été rapporté (le
MAX du serveur tient).

Sa vie : celle de sa définition × 0,3 × (1 + 0,55 × (joueurs − 1)), × la difficulté ; son balancier : 6 × (1 + 0,25 × (joueurs
− 1)), × la difficulté.

**À l'écran, que des textures** (règle du propriétaire : aucun effet en formes brutes) : chaque marque de son combat est une
image (`BossMark::Kind::Clip`) de la planche de son combat (ses règles : `fx`), les secousses ne tremblent que l'écran de qui
est près (`shakeAt`) :

| Effet | Texture |
|---|---|
| onde de choc d'un coup (et d'un écho en phase 3) | le projectile `shockwave` ; dans sa fiche : `forgeron_fourneau_combat` `onde` |
| marque d'un écho (la chaleur qui monte), le marteau fantôme | `forgeron_fourneau_combat` : `marque`, `echo` |
| son cadran qui tourne à l'envers (rembobinage annoncé, en cours) | `forgeron_fourneau_combat` : `rembobinage` |
| les deux côtés de la tenaille (en attente, tenus) | `forgeron_fourneau_combat` : `tenaille`, `tenaille_tenue` |
| son balancier (il bat, touché, brisé) | l'ennemi `forgeron_fourneau_balancier` : planche `forgeron_fourneau_balancier` |
| la boucle d'une salle (ses coins, le voile et le reflux quand elle revient au départ) | `sprites/objects/clockwork/boucle_fx.png` : `coin`, `voile`, `reflux` |
| le compteur d'une vanne (joueurs + échos) | `markart::pill` (`ui/screens/RaidMarkArt`) |
| la coulée de lave et son front | `drawLiquidBody` (aspect `magma`, `LiquidZones`) et un halo texturé |

`boucle_fx.png` est dessinée par `tools/assetgen/environment/horloger_forge_fx.py` (déterministe, `--check`) ; la planche du
combat et celle du balancier par `boss_o_forgeron.py` (§11).

### Son arène, sa fiche, ses joueurs simulés

`tools/levelgen/raid_forgeron.py` : `fight()` dessine l'arène au format des antres (200 tuiles, sol à la rangée 62, une fonderie
de quatre étages de grilles en quinconce au-dessus d'un long sol où courent ses ondes, ses enclumes, ses cheminées, ses orbes de
vie cachés révélés à chaque phase) et ses règles (`rules()`) ; la Forge l'appelle (zone 2) ; lancé seul, il écrit son **arène
d'essai** `data/raids/essais/forgeron` (`--raid-test forgeron:1:8:<phase> --raid-bot` ; « Tester le raid » : la Forge, zone 2, §22).

Sa fiche (`data/raids/horloger_sheets.json`, le monde « FORGE EN BOUCLE ») : ses phases, ses attaques, ses quatre mécanismes
avec leur schéma animé (en textures : l'onde, le rembobinage, la tenaille, l'écho), ses statistiques (STATISTIQUES › Boss,
« RAID L'HORLOGER »).

Les joueurs simulés (`game/raid/bots/TacticForgeron.cpp`) lisent la marque de chaque écho jusqu'à son coup, se répartissent des
deux côtés de lui quand son balancier sort et frappent le balancier. `Plan::bodyHarmless` (son corps ne blesse personne) : son
corps n'est pas un danger, ils le traversent, et ils tirent sur le balancier depuis l'autre côté de lui — d'une place d'où aucun
tir ne traverse une partie de son corps, qui arrêterait le tir (`RaidBots::chooseSpot`). Dans la Forge, ils tiennent la plaque
d'une vanne un tour pour y trouver leur écho.

### Mesure

* **Le combat** (le banc des gigaboss, son arène d'essai, 8 joueurs simulés « Expert », sans invincibilité ni secours, 8 départs :
  `COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=forgeron COSMIC_GOAT_SEEDS=8 cosmic_tests "raid GOAT bench"`) : **8 victoires sur 8**, en
  **401 à 479 s (moyenne 433 s, 7,2 min)**, de 4 à 11 morts par partie (7,5 en moyenne) ; ce qui tue d'abord : la ruée du
  fourneau, la gerbe de la cheminée et le coup de marteau, puis le balayage et la pluie de scories.
* **Le monde** (`horloger forge simulated raid`, 8 joueurs simulés invincibles « Confirmé ») : les dix vannes (chacune avec
  l'écho d'un joueur), les dix embuscades, les onze missions, le portail et le vestiaire en **29,0 min** de jeu (498 sauvetages
  du test), puis le Forgeron tombe en **442 s** ; le Dôme le dit « tombé ».
* **Son balancier** (8 joueurs simulés « Expert » invincibles) : pris en tenaille et brisé à la quatrième boucle (trois
  rembobinages avant) ; dans l'arène d'essai, un groupe qui le tient des deux côtés le brise dès la première.

### Versions

`kSimulationVersion` (23), `kCoopSimulationVersion` (6), `kRankingGeneration` (9), `TITAN_REVISION`, `HORLOGER_REVISION` (1) et
les empreintes de référence ne changent pas : la Forge et son combat sont nouveaux, la Serre et le Glacier sont les mêmes à
l'octet (le nouveau champ `echoes` des plaques coopératives vaut 0 ailleurs ; les textures de la boucle et le front de la coulée
ne sont que de l'affichage). La Forge a sa propre révision de monde (`WORLD_REVISIONS["forge"]` = 1 : l'empreinte de son relais « 1.1 ») ; l'arène
d'essai du Forgeron `TRIAL_REVISION` 1. Aucune migration : le serveur garde le même schéma ; son catalogue
`server/src/raidHorloger.json` (régénéré) contient la Forge et **se déploie avec le jeu**. Fichiers générés à jour :
`data/assets/code_refs.json`, `asset_versions.json`, `server/src/enemyFormat.json`, le catalogue des textes ; le compte des boss à parties de
`tests/test_hitparts.cpp` passe à 52.

### Tests

`tests/test_raid_forgeron.cpp` : ses dessins et son arène d'essai sont la sortie de leurs générateurs ; énorme, trois phases, ses
règles, sa vie de 2 à 8 joueurs ; la même empreinte sur deux ordinateurs, à 2 et 8 joueurs ; son rembobinage ne reprend que sa
propre part de l'heure retenue, jamais ce que les autres ont pris ni au-dessus de la vie du monde, la part rapportée ne descend
jamais ; son balancier ne se brise que pris en tenaille des deux côtés, brisé pas de rembobinage ; ses coups d'une boucle
reviennent en échos à la suivante (phase 2), aux mêmes endroits ; **l'écran ne dessine que des textures** ; la tactique ; 8
joueurs simulés le prennent en tenaille et brisent son balancier ; sa fiche et ses panneaux mesurés (1280 × 720, 1920 × 1080,
français et anglais). `tests/test_raid_forge.cpp` : la Forge (5 × 5, onze missions, une boucle et sa vanne à l'arrivée de chaque
aile, sa coulée, son arène) ; une vanne ne s'ouvre qu'avec un joueur et un écho sur sa plaque ; le raid simulé de la Forge
jusqu'à la chute du Forgeron. `tests/test_raid_horloger.cpp` : la Serre, le Glacier et la Forge ouverts dans le catalogue et le
Dôme, chacun atteint étage par étage (les vannes de la Forge ouvertes avec leurs embuscades), le bestiaire des trois (les
générateurs des gardiens de l'Horloger, `raid_forgeron.py` compris, ne comptent pas comme raid 1). `server/test/raidHorloger.test.ts` : le catalogue de la Forge, le
Dôme et l'entrée.

## 15. Les Ruines d'Aethra et leur gardien, le Pèlerin

Le quatrième monde, à 8 h sur le cadran : **« le temps se rembobine »**. Il suit le chemin de la Forge : la même grille, les
mêmes quatre missions, la même réparation partagée, le même film, le même portail, le même vestiaire, et un gardien qui ne
tombe qu'une fois pour tous. Le Dôme le montre **ouvert** ; le serveur y fait entrer les groupes.

### La carte (`tools/levelgen/raid_horloger.py`, `ruines()`)

`grid_world()` la construit avec le même `GridBuilder`, décrite par `RUINES_WORLD` (`RUINES_PLAN`, ses renforts, ses gardes,
ses défenses, sa loi, sa lumière violette, la mission de son puits : **défendre le grand cadran**). Les sorties de la Serre, du
Glacier et de la Forge sont **inchangées à l'octet**. Les Ruines : 524 × 80 tuiles, 5 étages × 5 secteurs autour du puits
central, des temples flottants (le thème d'Aethra : pierre des ruines, ponts brisés, arches et piliers, une poussière d'âmes),
les balcons, un point de contrôle par aile, les barrages, deux chemins par étage (escaliers ; monte-charge à l'est du 2e au 3e
étage et à l'ouest du 3e au 4e), **dix embuscades à plusieurs mini-boss**, **onze missions** (le grand cadran du puits à
défendre ; clés ×3, plaques ×3, pièces ×2, défense ×2 dans les ailes ; poids total 100 %), chacune après ses embuscades. Son
gardien : `ruines_pelerin` (zone 2).

**Sa loi du temps se joue dans la carte**, avec les mécanismes de l'Échappement (`docs/LEVEL_FORMAT.md`, Horlogerie), tous de son
monde (`world: ruines`) :

* **la brèche**, à l'arrivée de chaque aile (dix en tout), après son point de contrôle et avant son embuscade : deux terrasses
  de pierre de temple (2 rangs) et, entre elles, un **pont à rebours** (H14, `rewind_stone`, `mode: approach`) dont les pierres
  gisent **au ras du fond** de la brèche. **Elles remontent à leur place quand on s'approche** (0,3 s, à 56 px), tiennent 3 s,
  puis retombent (jamais sous quelqu'un) : on traverse pendant qu'il tient ; **qui tombe dans la brèche est remonté par ses
  pierres** jusqu'au pont. Aucune place n'est laissée sous le pont : personne n'y reste enfermé, une âme tombée au fond se
  relève depuis le pont (32 px, dans la portée d'une réanimation) et aucun orbe n'y attend — l'orbe de vie de l'aile est sur
  la terrasse d'arrivée, un orbe d'énergie au-dessus du pont, un panneau qui le dit (avant le correctif des joueurs simulés
  mortels, ci-dessous : une brèche de 3 rangs, des pierres posées 1 rang au-dessus du fond et l'orbe de vie sous le pont, où
  ni un joueur ni une âme ne se rejoignaient) ;
* **les gravats montants** (H15, `rising_rubble`) dans chaque salle d'embuscade : une colonne de pierres qui **tombent vers le
  haut**, jusqu'au pont haut de la salle — un ascenseur au milieu du combat (inoffensif ici) ;
* **l'échappement qui se rembobine** (H3, `back: rewind`) dans le secteur de chaque mission, contre son pont haut : il monte
  cran par cran (5 crans, un toutes les 0,8 s), puis **revient d'un coup** au départ ; on monte avec lui et on saute avant ;
* **l'aiguille géante** (H17, `clock_hand`) dans le même secteur : une aiguille de 4 tuiles qui tourne par crans (12 au tour),
  on monte dessus jusqu'à un orbe d'énergie ;
* **la remontée des gravats**, son danger périodique (premier étage, à l'est, toutes les 75 s, jusqu'à la réparation : montez
  sur les ponts).

La gravité inversée (H19, aiguilles qui retournent la gravité) **n'est pas dans les Ruines** : le propriétaire l'a rendue
facultative, et elle demanderait des règles de saut et de caméra à part pour tous les joueurs simulés ; le rembobinage (pont à
rebours, échappement, annulation du Pèlerin) porte déjà la loi du monde.

**Le bestiaire** (`WORLD_ENEMIES["ruines"]`, aucun ennemi d'Asterion, vérifié) : les gardiens des catacombes, de la nuit et
des temples en mini-boss — **Archonte des Catacombes**, **Nyxara**, **Sentinelle Prime** et leurs échos, **l'Astrarque** —, et
des créatures des ruines (fouisseur, gloop dormeur, fleur à spores et fleur de cendre sur les corniches, photophore abyssal,
éclat stellaire et feu follet gelé dans l'air). Chaque embuscade a deux mini-boss ensemble dans sa dernière vague, **trois**
aux deux du cinquième étage, et un de plus dans une vague plus tôt à partir du quatrième étage (26 mini-boss en tout) ; jamais
la même composition deux fois. L'Astrarque n'est que dans la dernière. Les mini-boss sont **en gras**.

| Étage, aile | Mission | Vague 1 | Vague 2 | Vague 3 | Vague 4 | Vague 5 |
|---|---|---|---|---|---|---|
| 1 est | plaques | gloop dormeur ×2, fleur de cendre, éclat stellaire | fouisseur, fleur à spores, fleur de cendre | fouisseur, gloop dormeur, fleur à spores, photophore abyssal | fouisseur ×2, fleur de cendre | **écho de l'Archonte des Catacombes**, **écho de la Sentinelle Prime**, fleur à spores, feu follet gelé |
| 1 ouest | clés | fouisseur, gloop dormeur, fleur à spores, photophore abyssal | fouisseur ×2, fleur de cendre | gloop dormeur ×2, fleur à spores, éclat stellaire | fouisseur, fleur de cendre, feu follet gelé | **Archonte des Catacombes**, **Sentinelle Prime**, fleur à spores, photophore abyssal |
| 2 est | défense | fouisseur ×2, fleur à spores | gloop dormeur, fleur de cendre, photophore abyssal, éclat stellaire | fouisseur, gloop dormeur, fleur à spores, fleur de cendre | fouisseur, fleur de cendre, feu follet gelé | **Archonte des Catacombes**, **écho de la Sentinelle Prime**, fleur à spores, photophore abyssal |
| 2 ouest | pièces | fouisseur, gloop dormeur, fleur de cendre, photophore abyssal | gloop dormeur ×2, fleur à spores, éclat stellaire | fouisseur ×2, fleur de cendre, feu follet gelé | fouisseur, fleur à spores, fleur de cendre | **Nyxara**, **écho de l'Archonte des Catacombes**, fleur à spores, éclat stellaire |
| 3 est | clés | fouisseur, fleur à spores, photophore abyssal | fouisseur, gloop dormeur ×2, fleur de cendre | gloop dormeur, fleur à spores, fleur de cendre, éclat stellaire | fouisseur ×2, fleur à spores | **écho de l'Archonte des Catacombes**, **Sentinelle Prime**, fleur de cendre, feu follet gelé |
| 3 ouest | plaques | gloop dormeur ×2, fleur à spores, fleur de cendre | fouisseur ×2, fleur de cendre, éclat stellaire | fouisseur, fleur à spores, photophore abyssal, feu follet gelé | fouisseur, gloop dormeur, fleur de cendre | **écho de Nyxara**, **Sentinelle Prime**, fleur à spores, éclat stellaire |
| 4 est | pièces | fouisseur ×2, fleur à spores | gloop dormeur, fleur de cendre, feu follet gelé | **écho de l'Archonte des Catacombes**, fouisseur, fleur à spores | fouisseur, gloop dormeur, fleur de cendre, éclat stellaire | **écho de Nyxara**, **Sentinelle Prime**, fleur à spores, photophore abyssal |
| 4 ouest | défense | fouisseur, gloop dormeur, fleur de cendre, photophore abyssal | fouisseur ×2, fleur à spores | **écho de la Sentinelle Prime**, gloop dormeur, fleur de cendre, éclat stellaire | fouisseur, fleur à spores, fleur de cendre | **Nyxara**, **Archonte des Catacombes**, fleur à spores, photophore abyssal |
| 5 est | clés | gloop dormeur ×2, fleur de cendre, éclat stellaire | fouisseur, fleur à spores, fleur de cendre | **Sentinelle Prime**, fouisseur, fleur à spores | fouisseur ×2, fleur de cendre, photophore abyssal | **Astrarque**, **écho de l'Archonte des Catacombes**, **écho de la Sentinelle Prime**, fleur à spores, éclat stellaire |
| 5 ouest | plaques | fouisseur, gloop dormeur, fleur à spores, photophore abyssal | fouisseur ×2, fleur de cendre | **écho de Nyxara**, gloop dormeur, fleur à spores, éclat stellaire | fouisseur, gloop dormeur, fleur de cendre | **Archonte des Catacombes**, **écho de la Sentinelle Prime**, **écho de l'Archonte des Catacombes**, fleur à spores, feu follet gelé |

Dans les missions : clés (renforts) — **écho de l'Archonte** et photophore, puis fouisseur, éclat stellaire et gloop dormeur ;
plaques — **écho de la Sentinelle Prime** et éclat stellaire, puis gloop dormeur, photophore et feu follet ; défenses — quatre
vagues, l'**écho de l'Archonte** dans la troisième ; le grand cadran du puits — l'**Archonte des Catacombes** dans sa
troisième vague ; pièces — gardées par l'**Archonte des Catacombes** (2e étage) et l'**écho de l'Archonte** (4e étage), au sol (l'écho de
Nyxara, volant, qui les gardait d'abord, quittait ses pièces derrière les joueurs, d'étage en étage par le puits) ; les escaliers
gardés par des fouisseurs, des gloops dormeurs, des fleurs et des photophores. Toutes ces vagues sont **finies** : aucun
renfort sans fin, aucun ennemi qui revient.

**Durée estimée pour 8 joueurs : 53,5 min** (`estimate_minutes`, le modèle de la Serre ; chaque brèche y compte sa traversée ;
le script refuse des Ruines hors de 45 à 55 min). La vue d'ensemble : `python3 tools/levelgen/raid_horloger.py --map
ruines.png ruines` (ses ponts à rebours, gravats montants, échappements et aiguilles y sont dessinés et légendés).

### Le Pèlerin : son combat

Sa définition `data/enemies/pelerin.json` (le cerveau de ses attaques : coup de bâton, **coup à rebours**, colonnes du retour,
glissade à rebours en phase 3 ; son dernier souffle : deux derniers coups à rebours), ses dessins validés
(`tools/assetgen/characters/boss_o_pelerin.py`, §11 ; échelle 2,5, sa boîte 180 × 460 px) et leurs parties de frappe « rig »
(`KIT_RIGS` de `hitparts.py`) : l'**auréole** (point faible, × 2), le **bâton** (blesse), les **bras** (blessent pendant ses
coups de bâton et son dernier coup), les **pierres** (blindées, × 0,5), la tête et la robe. Sa routine
`game/raid/PelerinRoutine` (dans la simulation, ses horloges en pas entiers, dans l'empreinte du gigaboss), les règles de son
arène (`metadata.raid.gigaboss`, écrites par `tools/levelgen/raid_pelerin.py`).

| Phase | Seuil | Attaques (sa définition) | Mécanismes (sa routine) |
|---|---|---|---|
| 1 « Le retour » | 100 % | coup de bâton, coup à rebours, colonnes | **12 aiguilles du retour**, le renvoi, les colonnes du retour (sous 2 joueurs) |
| 2 « L'usure » | 66 % | les mêmes | 12 aiguilles + **un second anneau à rebours** (12), renvoi, colonnes (3), **l'annulation**, **3 pierres en orbite** |
| 3 « Le commencement » | 33 % | + glissade à rebours | **une roue de 24 aiguilles**, renvoi, colonnes (4), annulation plus fréquente, **5 pierres en orbite** |

Ses règles sont **toutes annoncées** et se jouent toujours de la même façon : rien n'est tiré au hasard sinon l'angle de
chaque salve d'aiguilles (jamais deux fois les mêmes lignes), dit à l'écran avant qu'elles partent.

* **Le coup à rebours** (sa définition, toutes les phases) : son coup de bâton **joué à l'envers** — **la marque de l'impact
  d'abord** (`marque_envers`, trois marques au sol, 1,4 s), puis le coup qui s'y abat : on quitte la marque. Ses colonnes
  (sa définition) jaillissent de même sur des points marqués avant.
* **Les aiguilles du retour** (toutes les phases) : toutes les 13 s (12 en phase 3), les aiguilles de son auréole sont
  annoncées 1,4 s par **leurs lignes pointillées** (`aim`) et l'anneau au bout de chacune ; elles partent de son auréole le long
  de leur ligne (720 px, ou un mur), **pendent** au bout 3,5 s (3,2, puis 3), puis **reviennent exactement d'où il les a
  lancées, par le même chemin**. Une aiguille en vol blesse qui elle croise (aller comme retour). La ligne reste dessinée
  tant que l'aiguille peut revenir : on sait où elle passera. En phase 2, le **second anneau à rebours** apparaît d'abord au
  bout de ses lignes (entre les autres), y pend, puis vole vers lui.
* **Le renvoi**, sa mécanique de groupe : une aiguille qui pend est un ennemi, **son point faible** (`pelerin_aiguille`, le
  `weakEnemy` de ses règles, ses PV selon les joueurs : deux coups d'énergie à huit) ; **frappée, elle lui est renvoyée** le
  long de sa ligne (inoffensive pour les joueurs, elle lui prend 0,4 % de sa vie en arrivant : le `weakShare` de ses règles,
  et compte comme un point faible brisé pour qui la frappe). Celles du bas (au sol, sur les ponts, contre les murs) sont à
  portée ; celles qui montent sous la voûte ne le sont pas : elles ne font que revenir. **Quand assez d'aiguilles d'une même
  salve sont renvoyées** (3, 4, puis 5 pour huit joueurs ; moins quand moins
  jouent : jamais plus que ce qu'un groupe peut faire), il est **désaccordé** : il chancelle 2,5 s, le reste de sa salve tombe,
  il prend **× 2** pendant 9 s, **et sa prochaine annulation échouera**. Le compteur « renvoyées / besoin » est à l'écran.
* **Les colonnes du retour** (toutes les phases) : toutes les 10 s (9,5, puis 9), sous 2, 3 puis 4 joueurs à tour de rôle, une
  marque (un sceau) 1,6 s, puis **une colonne des ruines se relève** là (un coup, 64 × 112 px) ; son sommet est une
  **plate-forme** 8 s, puis elle retombe et **ses pierres restent au sol**. Quitter la marque compte en dégâts évités.
* **L'annulation** (à partir de la phase 2) : toutes les 24 s (19 en phase 3), **son cadran tourne à l'envers** à l'écran (un
  cadran de laiton, « ANNULATION ») ; il l'annonce **4 s** avant. **3 s avant** le coup, la place de chaque joueur est
  marquée (un sceau en spirale à ses pieds : « vous reviendrez ici ») ; au coup, **chacun revient à sa marque** (sauf si
  quelque chose de solide s'y trouve maintenant) et **ses colonnes tombées se relèvent** (sans coup : elles soulèvent qui est
  dessus). On s'y prépare : être, 3 s avant, là où l'on veut revenir — une plate-forme, loin d'une ligne d'aiguille. **Désaccordé
  (le renvoi), son cadran est grippé** : il l'annonce (« GRIPPÉ »), et l'annulation **échoue**. Elle n'est **jamais** tirée au
  hasard, et elle **ne touche jamais la vie** : ce que chacun a pris reste pris (sa vie partagée, les parts rapportées et le
  compte des points faibles ne reviennent pas en arrière).
* **Les pierres en orbite** (à partir de la phase 2) : 3 puis 5 pierres tournent autour de lui (230 px, 55 puis 75 ° par
  seconde) ; **leur sens s'inverse toutes les 8 s**, dit à l'écran ; une pierre blesse qui elle touche.

**Sa vie est partagée** par toutes les instances des Ruines (« world_boss », §12) : la part des autres instances prise au même
pas, la sienne rapportée tous les 10 s et à sa chute, sa chute écrite une fois pour tous par le serveur (le jeu ne rapporte
jamais l'objectif `ruines_pelerin` lui-même). L'annulation ne ramène que des **places** : jamais sa vie, jamais une part
rapportée (le MAX du serveur tient).

Sa vie : celle de sa définition × 0,3 × (1 + 0,55 × (joueurs − 1)), × la difficulté ; une aiguille : 1,4 × (1 + 0,25 × (joueurs
− 1)), × la difficulté.

**À l'écran, que des textures** (règle du propriétaire : aucun effet en formes brutes) : chaque marque de son combat est une
image de la planche de son combat (ses règles : `fx` → `animations/pelerin_fx.json`), une ligne de visée texturée ou un sceau :

| Effet | Texture |
|---|---|
| la marque d'un coup à rebours | `pelerin_fx` : `marque_envers` |
| la ligne pointillée d'une aiguille et l'anneau au bout | la ligne de visée `aim`, un sceau (`BossMark::Kind::Target`) |
| une aiguille qui part, qui revient, renvoyée | `pelerin_fx` : `aiguille`, `aiguille_retour` |
| une aiguille qui pend (l'ennemi `pelerin_aiguille`) | `pelerin_fx` : `aiguille` ; touchée `aiguille_retour` ; brisée `marque_envers` |
| la marque d'une colonne, la colonne relevée, ses pierres tombées | un sceau (`fist`) ; `pelerin_fx` : `colonne`, `pierre` |
| les pierres en orbite | `pelerin_fx` : `pierre` |
| son cadran qui tourne à l'envers (annulation, grippé) et les marques de retour | le cadran de laiton (`BossMark::Kind::Dial`, à rebours) ; un sceau (`spiral`) |

### Son arène, sa fiche, ses joueurs simulés

`tools/levelgen/raid_pelerin.py` : `fight()` dessine l'arène au format des antres (un temple sous voûte, ses étages de ponts
brisés, ses arches de lumière, ses deux aiguilles géantes, ses orbes de vie cachés révélés à chaque phase) et ses règles
(`rules()`) ; les Ruines l'appellent (zone 2) ; lancé seul, il écrit son **arène d'essai** `data/raids/essais/pelerin`
(`--raid-test pelerin:1:8:<phase> --raid-bot` ; « Tester le raid » : les Ruines, zone 2, §22).

Sa fiche (`data/raids/horloger_sheets.json`, le monde « RUINES D'AETHRA ») : ses phases, ses attaques, ses cinq mécanismes
(les aiguilles, le renvoi, les colonnes, l'annulation à partir de la phase 2, les pierres en orbite là où elles sont), son
point faible (l'aiguille suspendue : un point faible qui n'est pas collé à lui, sans place sur son corps — `game/raid/RaidSheets`
le lit du `weakEnemy` de ses règles et le nomme sans compte), ses statistiques (STATISTIQUES › Boss, « RAID L'HORLOGER »).

Les joueurs simulés (`game/raid/bots/TacticPelerin.cpp`) lisent la ligne de chaque aiguille (à l'aller, quand elle pend, au
retour) et la quittent, frappent de loin les aiguilles qui pendent (une chacun, les plus basses d'abord), fuient la marque des colonnes et
des coups à rebours, évitent les pierres en orbite, et frappent le Pèlerin désaccordé.

### Mesure

* **Le combat** (le banc des gigaboss, son arène d'essai, 8 joueurs simulés « Expert », sans invincibilité ni secours, 8 départs :
  `COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=pelerin COSMIC_GOAT_SEEDS=8 cosmic_tests "raid GOAT bench"`) : **8 victoires sur 8**, en
  **247 à 307 s (moyenne 281 s, 4,7 min)**, de 4 à 9 morts par partie (6,6 en moyenne) ; ce qui tue d'abord : le coup de bâton,
  puis une pierre en orbite et une colonne. Les aiguilles ne tuent pas un groupe qui lit leurs lignes.
* **Le renvoi** (8 joueurs simulés « Expert » invincibles, `raid Pèlerin: 8 simulated players`) : désaccordé à la quatrième
  salve (6 aiguilles renvoyées) ; avant le réglage (aiguilles plus solides, 3 s suspendues, 4 à renvoyer), ils n'en renvoyaient
  que 1,7 par salve et ne le désaccordaient jamais : d'où les chiffres de ses règles.
* **Le monde** (`horloger ruines simulated raid`, 8 joueurs simulés invincibles « Confirmé ») : les dix ponts à rebours, les dix
  embuscades, les onze missions, le portail et le vestiaire en **26,6 min** de jeu (469 sauvetages du test), puis le Pèlerin
  tombe en **257 s** ; le Dôme le dit « tombé ». Depuis les §17 et §18 : 27,9 min (487 sauvetages), puis 264 s ; **qui
  peuvent tomber** (§18), les joueurs simulés les finissent en 34,7 à 40,4 min, puis 252 à 294 s de combat.

### Versions

`kSimulationVersion` (23), `kCoopSimulationVersion` (6), `kRankingGeneration` (9), `TITAN_REVISION`, `HORLOGER_REVISION` (1) et
les empreintes de référence ne changent pas : les Ruines et leur combat sont nouveaux, la Serre, le Glacier et la Forge sont
les mêmes à l'octet (le film et le verrou du portail accordent leur texte à un nom au pluriel : « Les Ruines d'Aethra sont
réparées », sans rien changer aux autres ; l'alerte et la notification de la réparation s'accordent aussi au nom du monde,
hors simulation : « Les Ruines d'Aethra sont réparées », « Le Glacier de Demain est réparé », « La Serre d'Avant est
réparée »). Les Ruines ont leur propre révision de monde (`WORLD_REVISIONS["ruines"]` = 1 : l'empreinte de leur relais
« 1.1 ») ; l'arène d'essai du Pèlerin `TRIAL_REVISION` 1. Aucune migration : le serveur garde le même schéma ; son catalogue
`server/src/raidHorloger.json` (régénéré) contient les Ruines et **se déploie avec le jeu**. Fichiers générés à jour :
`data/assets/code_refs.json`, `asset_versions.json` (`animations/pelerin_aiguille.json` en 2.133.0),
`server/src/enemyFormat.json`, le catalogue des textes ; le compte des boss à parties de `tests/test_hitparts.cpp` passe à 53
(le Pèlerin quitte `AWAITING` pour `KIT_RIGS`).

### Tests

`tests/test_raid_pelerin.cpp` : ses dessins et son arène d'essai sont la sortie de leurs générateurs ; énorme, trois phases, ses
règles, sa vie de 2 à 8 joueurs ; la même empreinte sur deux ordinateurs, à 2 et 8 joueurs ; ses aiguilles partent, pendent et
reviennent **à leur point de départ par la même ligne** ; le renvoi (une aiguille frappée lui prend sa part, assez d'une salve
et il est désaccordé, puis son annulation échoue) ; **l'annulation ramène chacun à sa marque, relève les colonnes, et ne
touche ni sa vie ni la part des autres** ; une colonne se relève, sert de plate-forme, retombe ; **l'écran ne dessine que des
textures** ; la tactique ; 8 joueurs simulés le désaccordent ; sa fiche et ses panneaux mesurés (1280 × 720, 1920 × 1080,
français et anglais). `tests/test_raid_ruines.cpp` : les Ruines (5 × 5, onze missions, dix embuscades, quatre sortes de
missions, un pont à rebours à l'arrivée de chaque aile, gravats, échappements qui se rembobinent, aiguilles, son arène) ; une
pierre du pont remonte à l'approche et retombe ensuite ; le raid simulé des Ruines jusqu'à la chute du Pèlerin.
`tests/test_raid_horloger.cpp` : la Serre, le Glacier, la Forge et les Ruines ouverts dans le catalogue et le Dôme, chacun
atteint étage par étage, le bestiaire des quatre (`raid_pelerin.py` ne compte pas comme raid 1). `tests/test_raid_goat.cpp` :
le banc du Pèlerin. `server/test/raidHorloger.test.ts` : le catalogue des Ruines, le Dôme, l'entrée, leurs missions, et leur
gardien (jamais par un rapport d'objectif, la plus grande part gardée, sa chute une fois pour tous).

## 16. La Montée, l'Horloger et l'Innommé

La fin du raid 2 : un dernier parcours, l'atelier de l'Horloger, puis le combat de tous les groupes contre l'Innommé, le vrai
maître de l'Échappement. Tout est généré par `tools/levelgen/raid_montee.py` (appelé par `raid_horloger.py`, `--check`
compare sans écrire ; `--map FICHIER.png` dessine la vue d'ensemble de la Montée pour les relectures).

### La Montée vers l'atelier (`data/raids/horloger/montee`)

* **Scellée** au centre du Dôme tant qu'un gardien est debout ; elle s'ouvre **pour tous les groupes** quand les six sont
  tombés. C'est le serveur qui le vérifie (`finalOpenIn` de `server/src/raidHorloger.ts` : les six mondes cartographiés et
  leurs six gardiens tombés) ; avant, `POST …/horloger/worlds/horloger_montee/join` répond `HORLOGER_FINAL_SEALED`, et
  `HORLOGER_INNOMME_PUSHED` une fois l'Innommé repoussé.
* **Zone 1, la Montée** : un parcours vertical **sans embuscade** qui mêle les six lois du temps, une section par monde
  (croissance, ralenti, boucle, retour arrière, figé, instabilité), praticable par un groupe de 8 comme par plusieurs groupes.
  Puis l'armurerie et la porte de l'atelier.
* **Zone 2, l'atelier** : les horloges arrêtées, l'Horloger au centre qui se retourne et dit ses trois répliques
  (« Vous avez donc réussi à remonter jusqu'ici… », « Vous avez détruit mes six Gardiens. », puis, après un silence,
  « Alors vous ne comprenez toujours pas ce que vous avez libéré. ») ; il ouvre une fenêtre sur la silhouette derrière les
  six mondes. Il devient un allié temporaire et ambigu : on ne le combat jamais, il n'est jamais un boss. Au-delà de l'atelier,
  l'arène de l'Innommé : sa porte ne s'ouvre qu'après les répliques et la fenêtre (20 s après l'entrée du premier joueur),
  si bien que l'Innommé ne se réveille jamais pendant que l'Horloger parle.

### L'Innommé (`game/raid/InnommeRoutine.cpp`, `data/enemies/innomme.json`)

Son dessin : `tools/assetgen/characters/boss_o_innomme.py` (une silhouette d'ombre étoilée où flottent des fragments des six
mondes ; ses mains d'ombre de la dernière phase ; ses marques). Sa vie est **partagée par tous les groupes** (« world_boss »,
comme les gardiens) : chaque instance rapporte la part qu'elle a retirée, le serveur garde **la plus grande part par
instance** et l'écrit une seule fois (`storeBossDamage`).

* **Hors du temps** : rien ne le blesse hors de ses **fenêtres**, que le groupe ouvre en remplissant l'objectif de la loi
  qu'il tient (une fenêtre dure 12 s).
* **Une phase par monde, dans l'ordre où les mondes ont été réparés** (le serveur le donne à l'entrée : `instance.order` ;
  le test local : l'ordre des réparations de la session, puis l'ordre des heures), chacune avec la loi de son monde :
  | loi (monde) | son danger, annoncé puis frappé | son objectif collectif |
  |---|---|---|
  | la croissance (Serre) | des ronces qui s'élargissent à chaque coup | briser trois nœuds de ronces |
  | le ralenti (Glacier) | des cercles de givre qui ralentissent | briser trois sabliers **ensemble** (4 s) |
  | la boucle (Forge) | les coups reviennent là où les joueurs étaient 8 s plus tôt | briser le balancier de son dos, **pris en tenaille** (un joueur de chaque côté) |
  | le retour arrière (Ruines) | la marque vient avant le coup (une colonne monte) | tenir trois colonnes en même temps (2 s) |
  | le figé (Archives) | des pages figées au-dessus des joueurs, qui tombent | allumer les sceaux dans l'ordre affiché |
  | l'instabilité (Cadran) | la loi change à chaque cycle, parmi les cinq autres | celui de la loi du cycle |
* Un **cycle** (30 s) sans son objectif finit par « Le temps se venge » : un coup sur tous les joueurs en jeu, annoncé 4 s
  avant.
* **La dernière seconde** (16 % de sa vie) : il **efface des secondes** (des bandes de l'arène, annoncées puis effacées),
  pendant que l'Horloger, visible au-dessus de l'arène, **retient la montre de ses quatre bras**. Ses mains d'ombre sortent
  sur les quatre mécanismes et les rongent : le groupe brise les mains et se tient sur les mécanismes pour les réparer ; un
  mécanisme rongé jusqu'au bout efface une seconde (un coup sur tous) ; un cycle sans seconde effacée ouvre sa fenêtre.
* Tout est annoncé et lisible, jamais au hasard : ses choix suivent les joueurs à tour de rôle et les étapes du combat ;
  son cadran (« lois ») montre la loi tenue, et le HUD l'objectif du moment.
* **La victoire le repousse derrière la montre, sans le détruire** : elle est écrite une seule fois, pour tous
  (`horloger_innomme_pushed` au journal ; `outcomeOf` : « Victoire : l'Innommé est repoussé »). La défaite à 120 min est la
  même fin que celle des raids d'Asterion (« L'Innommé est encore debout à la fin du raid. »).

Le Dôme montre la route finale et l'Innommé « scellé », « ouvert » ou « repoussé », ses sept phases dans l'ordre, et les
groupes en route (`GET …/horloger` : `final`, `innomme`, `order`).

### Les films de la fin (`ui/screens/HorlogerFilm.cpp`)

Quatre films, en français et en anglais, dessinés avec les dessins des films de l'Horloger et la planche de l'Innommé
(`data/raids/horloger_innomme_*.json`, leurs scènes dans `horloger_innomme_scenes.json`) :

* **« L'Horloger se retourne »** et **« L'Innommé »** : à la première entrée du joueur dans l'atelier (une fois ; en ligne,
  le raid continue dessous ; un test local attend) ;
* **« L'Innommé repoussé »** puis **« Après le générique »** (l'Horloger seul : « Six mondes remis en marche… Il ne reste
  plus que la mienne. », la montre de poche et sa septième aiguille, écran noir, « Tic. Tac. À SUIVRE. ») : à la victoire,
  pour tous les groupes, avant l'écran de fin.

Chacun reste ensuite dans **Collection › Galerie › Films** (`Progression::horlogerFilms`, gardé des deux côtés par
`ProgressMerge`) et dans **ADMINISTRATION › Films**. Leurs vignettes (`assets/ui/films/horloger_innomme_*.png`) sont rendues
depuis leurs scènes par le même générateur.

### Le test local (ADMINISTRATION › Raids › « Tester le raid » › L'Horloger › « Une zone », branche « Le Dôme »)

Au centre du Dôme, le bouton **« Marquer les six gardiens tombés (test) »** (et `--horloger-state six` en ligne de commande)
marque les six gardiens tombés dans la session de test seulement, jamais en ligne ; « Gravir la Montée » lance alors la
Montée avec les joueurs simulés, puis l'atelier et l'Innommé jusqu'à la fin et ses films. Les joueurs simulés
(`game/raid/bots/TacticInnomme.cpp`) gravissent la Montée, remplissent les objectifs de chaque loi, brisent les mains et
tiennent les mécanismes de la dernière seconde ; ils ne servent qu'au test local.

Pour un combat seul : ADMINISTRATION › Raids › « Tester le raid », raid « L'Horloger », branche « L'INNOMMÉ » (§22) ; sa
« Phase de départ » va de 1 à 7 (la 7 : la dernière seconde), comme `--raid-test innomme:1:8:<phase>` ; un test
relayé avec des joueurs invités la garde (`start_phase` de 1 à 7 côté serveur).

Captures (sans fenêtre) : `--horloger-dome --horloger-state six` (le Dôme, la route ouverte), `--raid-test innomme:1` (l'arène
d'essai : l'atelier et l'Innommé), `--horloger-film <revelation|apparition|victoire|generique>[:<secondes>]` (un film de la fin).

### Mesure

Banc de `tests/test_raid_goat.cpp` (`COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=innomme COSMIC_GOAT_SEEDS=6`) : 8 joueurs
simulés « Expert », **sans invincibilité ni sauvetage**, six départs, depuis l'entrée dans l'atelier (les répliques de
l'Horloger et sa fenêtre, environ 25 s, comprises) : **6 / 6 victoires**, en 644, 652, 681, 688, 779 et 787 s de jeu
(moyenne 705 s, soit 10 à 13 minutes de combat), de 0 à 9 morts. Les morts viennent surtout de « Le temps se venge » (un
objectif manqué) et de l'« Effleurement de l'ombre ».

Le raid simulé complet (`innomme simulated raid`) : les 8 joueurs simulés gravissent la Montée en un peu plus d'une minute
(sans embuscade, quelques chutes), traversent l'armurerie, écoutent l'Horloger, puis repoussent l'Innommé.

Réglages qui en sortent (`tools/levelgen/raid_montee.py`) : `hpScale` 0,2 ; les nœuds et les sabliers apparaissent près
du groupe, jamais sous son corps ; les mécanismes de la dernière seconde sur les étages bas (rongés à 6 % par seconde,
deux mains toutes les 11 s) ; le givre du Glacier hors des marches de la Montée (un saut ralenti ne les montait pas).

### Versions

`kSimulationVersion` ne change pas : un nouveau boss et une nouvelle branche ne changent aucune partie existante, et l'ordre
des mondes ne sert qu'à l'Innommé. `HORLOGER_REVISION` reste à 1 ; la Montée a sa propre révision (`MONTEE_REVISION` = 1).
Aucune migration D1 : les tables `horloger_world_repairs`, `horloger_boss_damage` et `horloger_boss_falls` suffisent.

### Tests

`tests/test_raid_innomme.cpp` : la Montée (deux zones, sans embuscade, scellée jusqu'aux six chutes), l'ordre des phases du
test local, le centre du Dôme (rien ne se chevauche, 1280 × 720 et 1920 × 1080, en français et en anglais), les quatre films
(lus dans les deux langues, dans les listes avec leurs vignettes, débloqués une fois vus, fusionnés des deux côtés), les
phases dans l'ordre des réparations et la même empreinte deux fois, et le raid simulé (la Montée puis l'Innommé repoussé).
`tests/test_raid_goat.cpp` : l'Innommé battu par 8 joueurs simulés (Expert), sans invincibilité ni sauvetage, en 15 min au
plus. `server/test/raidHorloger.test.ts` : la route finale scellée tant qu'un gardien est debout, l'ordre des réparations,
l'Innommé repoussé une seule fois.

## 17. Les étages et les ennemis comptés (`HORLOGER_REVISION` 2)

Le propriétaire : « les boss ne doivent pas prendre un focus s'ils ne sont pas sur le même étage, ni lancer des attaques à
travers les étages » ; « les monstres ne doivent pas réapparaître à l'infini ». Ces deux règles ne valent que dans les mondes
de l'Horloger (`RaidRun::loadZone` les donne à leurs zones : `GameWorld::setFloors`, `GameWorld::setFiniteFoes`) : le solo,
la coopération, la campagne (son Horlogerie comprise) et Asterion n'ont ni étages ni ennemis comptés, leurs empreintes ne
changent pas. Les six mondes les ont : la Serre, le Glacier, la Forge, les Ruines d'Aethra (§15), le Cadran Central (§19) et les Archives Figées (§20), et chaque monde à
venir les aura sans rien de plus (sa grille suffit). La Montée (§16) n'a ni grille, ni ennemi, ni mission : rien n'y
change ; l'arène de l'Innommé n'a qu'un étage, et ses nœuds, ses sabliers, sa roue et ses mains sont les mécanismes de son
combat (ils viennent et s'en vont avec ses phases), pas des renforts. Les alliés à terre se voient sur les cartes de toutes
les zones d'un raid, la Montée et l'arène de l'Innommé comprises (docs/RAIDS.md).

### Un ennemi ne voit que son étage

* **Les étages** sont ceux de la grille du monde (`metadata.raid.grid.tops`, lus dans `ZoneRules::floorLimits`). Un étage
  tient sa salle **et la dalle qui la porte** (2 tuiles sous son sol) : la limite entre deux étages est le bas de la dalle.
  L'étage d'un corps est celui de son **centre**, à sa hauteur, **partout**. Les arènes des gardiens n'ont pas de grille :
  un seul étage, rien n'y change (le Pèlerin vise et frappe dans son arène comme avant ; ses aiguilles qui pendent sont
  son attaque, pas des renforts : elles tombent à son désaccord et à sa chute).
* **Sa cible** : un ennemi — créature, garde d'une montée ou d'une pièce, renfort, mini-boss, écho — ne prend pour cible que
  **le joueur le plus proche de son étage** (`GameWorld::aimIndex`). Personne sur son étage : il **ne vise personne**
  (`GameWorld::enemyBlind`), lâche le combat aussitôt et garde son poste ou sa ronde ; un joueur de son étage arrive, il le
  voit comme avant.
* **Ses attaques** ne traversent jamais un étage : ses coups, ses tirs et ses dangers (attraction, marée, murs, nuages,
  failles, runes, presses, missiles, jets : par l'étage de leur lanceur, `BossHazards`) ne blessent que les joueurs de son
  étage (`GameWorld::FloorScope` autour de son pas ; `damagePlayer`). Un tir ennemi porte l'étage de son tireur
  (`Projectile::floor`) : il **passe à travers** un joueur d'un autre étage, **disparaît** dès qu'il quitte son étage (par le
  puits, une cage de monte-charge, un trou) et, à tête chercheuse, ne suit qu'un joueur de son étage.
* **Le puits central et les monte-charge** (le cas limite) : la même règle, à la hauteur. Un joueur qui descend le puits ou
  qui monte dans un monte-charge est, à chaque instant, sur l'étage dont il traverse la hauteur : les ennemis de cet étage le
  voient tant qu'il y est, ceux de l'étage qu'il quitte le lâchent dès qu'il passe la dalle (sans le poursuivre), et un tir
  qui le suivait s'arrête à la limite. Un volant qui monte ou descend le puits change d'étage de même. C'est la règle la plus
  juste et la plus lisible : on n'est attaqué que par ce qui est à sa hauteur, jamais depuis un balcon d'un autre étage ni à
  travers une dalle, et il n'y a pas de cas à apprendre (le puits n'est pas un « étage de plus »). Les tirs **des joueurs**
  ne sont pas limités (un tir arrêté par la roche l'est comme avant) : aider un autre étage depuis un balcon reste possible.

### Aucune réapparition sans fin

Les sources trouvées, et ce qui est fait (`GameWorld::finiteFoes`) :

| Source | Avant | Maintenant |
|---|---|---|
| Renforts des clés et des plaques (`Missions::waves`) | une vague toutes les 22 s, **leur liste en boucle** (`vague % taille`) tant qu'une clé est remontée ou une plaque tenue : sans fin | les vagues de sa liste, **une fois chacune** (2 vagues), puis plus rien |
| Vagues d'une défense | une toutes les 14 s, en boucle pendant toute la réparation et ses reculs | ses **4 vagues une fois** (4 × 14 s = 56 s : elles couvrent les 40 s d'un pressoir et les 50 s de la grande roue, le générateur le vérifie) ; ses ennemis tombés, plus rien ne le mord, sa réparation va au bout |
| Taille d'une vague | toujours sa liste entière | ajustée aux joueurs en jeu (`Missions::waveSize`) : toute dès 4 joueurs ; 1 joueur un quart, 2 la moitié, 3 les trois quarts (arrondi au-dessus, jamais zéro : ses premiers ennemis, le mini-boss en tête) |
| Boucles (H11, `time_loop`) | un tour **relevait les ennemis morts** dans sa boîte (`EnemySpawnEntity::loopReset`) | un tour remet les vivants à leur place (tels qu'ils sont) et ses mécanismes ; **les morts restent morts** (aucun ennemi n'est aujourd'hui dans une boucle de la Forge, les Ruines n'ont pas de boucle : la règle est sûre pour la suite ; les pierres du retour, les échappements qui rembobinent et les éboulis montants des Ruines ne touchent pas aux ennemis) |
| Embuscades | `CombatZoneEntity::startWave` relevait l'ennemi d'une vague déjà tué (une zone rechargée) | un ennemi tué ne revient pas (`EnemySpawnEntity::slain`) ; une embuscade battue le reste (la mémoire des zones, comme avant) |
| Une arène qui n'est pas une embuscade, quand un joueur réapparaît | remise à zéro (ses morts relevés) | suspendue telle qu'elle est, comme une embuscade |
| Action « spawn / activate / wake / enable » d'un événement | relevait un ennemi mort | sans effet sur un ennemi tué |
| Invocateurs (Thornwarden, Reine sporale, Mycélia, Glaciarque, Hydre de givre, Cryowyrm, Wyrm hurlant, Magmaroth, Cœur du creuset, Ignivore, Noyau de forge, Archonte des Catacombes, Sentinelle Prime, Nyxara, Astrarque, leurs échos, le feu follet gelé) | jusqu'à `maxSummoned` créatures **en vie à la fois**, sans fin dans le temps | `maxSummoned` créatures **dans toute sa vie** (`Enemy::summonSpent`) |

Déjà finis, gardés tels quels : les gardes des montées et des pièces (posés une fois), les ennemis d'une zone tués avant son
rechargement (« partis » dans sa mémoire), les embuscades battues (« vaincues »), les créatures d'une entrée de phase (une
fois par phase), le gloop de glace qui se scinde en deux petits (une fois), les doubles d'Aurorax (ils disparaissent avec
lui). Une mission en cours quand sa zone est rechargée repart de zéro avec sa liste : un nouvel essai, pas un flot sans fin.

### Mesure

`COSMIC_HORLOGER_BENCH=1 COSMIC_HORLOGER_MORTAL=1` (la Serre du départ à la porte scellée, 8 joueurs simulés « Confirmé » qui
peuvent tomber), avant et après :

| 8 joueurs simulés « Confirmé » | Arrivés devant la porte scellée | Missions | Embuscades | Sauvetages du test |
|---|---|---|---|---|
| qui peuvent tomber, avant (`HORLOGER_REVISION` 1) | en **75,3 min** de jeu | 11 / 11 | 10 / 10 | 986 |
| qui peuvent tomber, après (`HORLOGER_REVISION` 2) | en **33,5 min** de jeu | 11 / 11 | 10 / 10 | 549 |
| invincibles, avant | en 24,4 min de jeu | 11 / 11 | 10 / 10 | 453 |
| invincibles, après | en 28,3 min de jeu | 11 / 11 | 10 / 10 | 461 |

Quand ils peuvent tomber, ils arrivent **deux fois plus vite** et ont presque deux fois moins besoin des sauvetages du test :
ils ne sont plus pris pour cible depuis un autre étage ni usés par des renforts sans fin, et tombent bien moins. Invincibles,
ils mettent un peu plus longtemps : les ennemis d'un autre étage ne viennent plus à eux, il faut aller les chercher à leur
étage (une embuscade attend que tous les siens soient tombés). Le Glacier (26,8 min, invincibles) et la Forge (28,6 min,
invincibles, le Forgeron tombé) restent faits de bout en bout par les tests des raids simulés.

Les Ruines d'Aethra (le même test, `horloger ruines simulated raid`), avant et après : invincibles, l'arène en **26,6 min**
puis en **32,4 min** de jeu (11 / 11 missions, 10 / 10 embuscades, le Pèlerin tombé après 257 puis 264 s de combat) ; qui
peuvent tomber, les joueurs simulés ne les finissent **ni avant ni après** en 70 min (avant : 48 %, 5 missions,
6 embuscades ; après : 39 %, 4 missions, 4 embuscades, retenus à l'embuscade du troisième étage par l'écho de Nyxara, ses
joueurs à terre pas toujours relevés) : une difficulté des Ruines pour des joueurs simulés mortels, antérieure à ces règles
(le test, lui, les joue invincibles). Le §18 les leur fait finir.

### Versions

`HORLOGER_REVISION` **2** (`horloger.json`, `server/src/raidHorloger.json` régénérés : l'empreinte du relais d'un monde passe
à `<révision du monde>.2`, une instance ne mêle pas les deux règles). `kSimulationVersion` (23), `kCoopSimulationVersion` (6),
`kRankingGeneration` (9), `TITAN_REVISION` et les empreintes de référence **ne changent pas** (`test_determinism`, les tests
d'Asterion et du titan). Les cartes, les arènes et les catalogues des mondes sont les mêmes à l'octet. L'icône `ally_down` de
la minimap (`ui/raids/minimap.png` + `.json`, ajoutée à la fin de la planche) : docs/RAIDS.md « Les alliés à terre sur les
cartes ».

### Tests

`tests/test_horloger_floors.cpp` : un ennemi et un mini-boss sous la dalle ne visent ni ne blessent les joueurs au-dessus,
visent aussitôt celui de leur étage ; un tir ennemi meurt en quittant son étage par un trou (sans étages, il vole) ; un tour
de boucle remet un vivant à sa place, ne relève pas un mort (ni l'action « spawn ») — la campagne relève comme avant ; un
invocateur n'invoque pas plus que son budget dans sa vie ; les plaques de la Serre tenues quatre minutes : ses renforts, sa
liste une fois, à la taille de deux joueurs, puis plus rien ; les défenses des cinq mondes couvertes par leurs vagues ; les
alliés à terre sur les cartes (leur marque à leur âme, la flèche au bord, les légendes mesurées à 1280 × 720 et
1920 × 1080, en français et en anglais).

## 18. Les Ruines d'Aethra pour des joueurs qui peuvent tomber

Huit joueurs simulés « Confirmé » qui peuvent tomber (et se relèvent entre eux) ne finissaient pas les Ruines (§17 : 39 %,
4 missions, 4 embuscades en 70 min de jeu), quand ils finissent la Serre, le Glacier et la Forge. Leurs traces
(`COSMIC_HORLOGER_TRACE=1`, ci-dessous) montrent ce qui les retenait.

### Ce qui les retenait

* **La brèche.** L'orbe de vie de chaque aile attendait au fond de la brèche, **sous le pont à rebours** : les blessés
  montaient sur le pont pour l'atteindre et y restaient, à 1 ou 2 points de vie, sur des pierres qui ne retombent jamais sous
  un joueur. Une âme tombée au fond (trois rangs, 48 px sous le pont) n'était à portée de personne sur le pont, et un corps
  pouvait rester enfermé dans la chambre de 32 px sous les pierres posées.
* **Les embuscades et les âmes échangées.** Chaque plan (huit fois par seconde) redonnait chaque embuscade et chaque âme
  au plus proche **à vol d'oiseau** : deux embuscades aux deux bouts d'un étage, ou deux âmes sur deux étages, passaient d'un
  joueur à l'autre à chaque plan ; tous faisaient l'aller-retour, jusqu'à 16 min de suite.
* **Le gardien de pièces du deuxième étage**, l'écho de Nyxara : volant, il clignait d'étage en étage par le puits derrière
  les joueurs, loin de ses pièces, et ne tombait pas.
* **Le levier.** Un levier ne s'actionne qu'au contact ; le joueur simulé s'arrêtait à la portée d'une pièce (12 px) et
  appuyait à côté : 16 min devant les plaques du premier étage.
* **Les missions de groupe échangées.** Les clés du cinquième étage laissées se détendre par un renfort, ou un joueur à terre
  aux plaques du troisième, et le groupe passait d'une mission à l'autre, d'un bout à l'autre de la carte, un quart d'heure
  durant.

### Ce qui change

* **La carte** (`ruines()`, `tools/levelgen/raid_horloger.py`) : la brèche a **deux rangs** (`BRECHE_UP` = 2), ses pierres
  tombées gisent **au ras du fond** et, en remontant, **relèvent qui est tombé dedans** jusqu'au pont ; aucune place sous le
  pont ; une âme au fond se relève depuis le pont (32 px, dans `kReviveReachY` = 48) ; l'orbe de vie de l'aile est sur la
  terrasse d'arrivée, jamais dans la colonne d'une pierre. Les pièces du deuxième étage sont gardées par l'**Archonte des
  Catacombes**, au sol. `check_world` refuse une pierre tombée qui ne serait pas au ras du fond et un orbe dans sa colonne.
  Les autres mondes sont les mêmes à l'octet ; la durée estimée des Ruines passe de 53,7 à 53,5 min.
* **Les joueurs simulés** (`game/raid/RaidBots.cpp`, raid 2 seulement, dans ses mondes, jamais au combat d'un gardien) :
  celui qui allait relever une âme la garde ; celui qu'on a envoyé à une embuscade la garde tant qu'il peut l'atteindre ; la
  mission de groupe du plan précédent passe d'abord, et des plaques en cours attendent ceux qui relèvent un allié et ceux à
  terre plutôt que de céder la place ; un levier, il va jusqu'à le toucher.

### Mesure

`COSMIC_HORLOGER_BENCH=1 COSMIC_HORLOGER_MORTAL=1 cosmic_tests "horloger ruines simulated"` (8 joueurs simulés « Confirmé »
qui peuvent tomber et se relèvent entre eux, 70 min de jeu au plus, puis le Pèlerin), les correctifs ajoutés un à un :

| Les Ruines, qui peuvent tomber | Arène | Missions | Embuscades | Réparation | Chutes | Sauvetages du test | Le Pèlerin |
|---|---|---|---|---|---|---|---|
| avant (§17) | pas atteinte en 70 min | 4 / 11 | 4 / 10 | 39 % | 37 | 690 | debout |
| + la brèche | pas atteinte en 70 min | 9 / 11 | 9 / 10 | 84 % | 127 | 1 662 | debout |
| + embuscades et âmes gardées | pas atteinte en 70 min | 11 / 11 | 10 / 10 | 100 % | 125 | 1 293 | debout |
| + levier, gardien au sol | **42,1 min** | 11 / 11 | 10 / 10 | 100 % | 94 | 932 | tombé en 271 s |
| + mission de groupe gardée | **34,7 min** | 11 / 11 | 10 / 10 | 100 % | 73 | 723 | tombé en 283 s |
| le même, départ 1 (`COSMIC_HORLOGER_SEED=1`) | **40,4 min** | 11 / 11 | 10 / 10 | 100 % | 85 | 652 | tombé en 252 s |
| le même, départ 2 | **39,6 min** | 11 / 11 | 10 / 10 | 100 % | 65 | 671 | tombé en 294 s |

Les Ruines se finissent donc en **39 à 45 min** de jeu, combat compris (le départ 1, avant la mission de groupe gardée :
60,2 min, puis 293 s de combat), comme la Forge (ci-dessous : 42,7 min, puis 477 s) ; l'estimation pour 8 joueurs
humains est de 53,5 min. Les chutes ne baissent qu'à la fin : bloqués, les joueurs simulés tombaient peu (ils ne se battaient plus).

Les joueurs simulés étant ceux de tous les mondes du raid 2, les quatre mondes sont mesurés à nouveau avec le code final
(avant : les mesures du §17) :

| 8 joueurs simulés « Confirmé » | Avant | Après |
|---|---|---|
| la Serre, qui peuvent tomber (`horloger bench: la Serre`) | arène en 33,5 min, 549 sauvetages | arène en **30,8 min**, 604 sauvetages |
| la Forge, qui peuvent tomber (`horloger forge simulated`) | non mesurée | arène en **42,7 min**, 754 sauvetages, le Forgeron tombé en 477 s |
| la Serre, invincibles (`horloger simulated raid`) | arène en 28,3 min | arène en 24,5 min, le Jardinier tombé en 375 s |
| le Glacier, invincibles | arène en 26,8 min | arène en 24,4 min, le Colosse tombé en 394 s |
| la Forge, invincibles | arène en 28,6 min | arène en 32,0 min, le Forgeron tombé en 376 s |
| les Ruines, invincibles | arène en 32,4 min | arène en 27,9 min, le Pèlerin tombé en 264 s |

Les quatre mondes restent faits de bout en bout (11 / 11 missions, 10 / 10 embuscades, leur gardien tombé). La Forge
invincible y met 3,4 min de plus ; qui peuvent tomber, elle se finissait en 40,1 min (659 sauvetages, le Forgeron en 431 s)
avec les premiers correctifs, avant la mission de groupe gardée.

### Versions

`HORLOGER_REVISION` reste **2** (pas encore livrée : seuls les fichiers des Ruines sont régénérés), `WORLD_REVISIONS["ruines"]`
reste 1. `kSimulationVersion` (23), `kCoopSimulationVersion` (6), `kRankingGeneration` (9), `TITAN_REVISION` et les
empreintes de référence ne changent pas : les joueurs simulés ne sont que des entrées, les règles du jeu sont les mêmes.
Fichiers régénérés : `data/raids/horloger/ruines/zone_1.json`, `data/raids/horloger/ruines/branch.json`,
`server/src/raidHorloger.json` (la durée des Ruines) ; la Serre, le Glacier, la Forge et `horloger.json` sont les mêmes à
l'octet.

### Tests

`tests/test_raid_ruines.cpp` : **qui tombe dans une brèche est remonté par ses pierres** (un joueur posé au fond, sur une
pierre tombée, se retrouve au niveau du pont quand elle remonte), aucune pierre tombée à plus de `kReviveReachY` du pont,
aucun orbe dans la colonne d'une pierre, sur les dix brèches ; le raid simulé des Ruines, invincible, jusqu'à la chute du
Pèlerin. Sa variante qui peut tomber est un banc (`COSMIC_HORLOGER_BENCH=1 COSMIC_HORLOGER_MORTAL=1`, au choix
`COSMIC_HORLOGER_SEED`), avec ses traces : `COSMIC_HORLOGER_TRACE=1`, `COSMIC_HORLOGER_EVERY` (en secondes),
`COSMIC_HORLOGER_FROM` (en minutes de jeu) — chaque joueur, sa tâche, son but, ses points de vie, les dangers près de lui
et les mini-boss vivants. `tests/test_raid_horloger.cpp` (le bestiaire) ne lit plus `raid_montee.py`, la fin du raid 2,
comme un générateur du raid 1 : il y prenait la pièce du Colosse que nomme l'Innommé (`colosse_givre_sablier`) pour un
ennemi d'Asterion, et échouait depuis la fusion de la fin.

## 19. Le Cadran Central et sa gardienne, la Sentinelle

Le sixième monde, à 12 h sur le cadran : **« les zones changent de règle »**. Les lois des autres mondes y changent d'heure en
heure. Il suit le chemin des quatre autres mondes ouverts : la même grille, les mêmes quatre missions, la même réparation partagée, le même
film, le même portail, le même vestiaire, et une gardienne qui ne tombe qu'une fois pour tous. Le Dôme le montre **ouvert** ; le
serveur y fait entrer les groupes.

### La carte (`tools/levelgen/raid_horloger.py`, `cadran()`)

`grid_world()` la construit avec le même `GridBuilder`, décrite par `CADRAN_WORLD` (`CADRAN_PLAN`, ses renforts, ses gardes,
ses défenses, sa lumière et sa poussière d'or, la mission de son puits : **le grand cadran** à défendre) ; son thème est celui
de l'arène (`raid_sentinelle.CADRAN` : métal ancien du Noyau, porcelaine blanche et or). Les sorties des autres mondes sont
**inchangées à l'octet**. Le Cadran : 5 étages × 5 secteurs autour du puits central, les balcons, un point de contrôle par
aile, les barrages, deux chemins par étage (escaliers ; monte-charge du 2e au 3e étage à l'ouest et du 3e au 4e à l'est),
**dix embuscades à plusieurs mini-boss**, **onze missions** (le grand cadran du puits ; plaques ×3, clés ×3, pièces ×2,
défense ×2 dans les ailes ; poids total 100 %), chacune après ses embuscades. Sa gardienne : `sentinelle_cadran` (zone 2).

**Sa loi, l'instabilité, se joue dans la carte** (`rule_room()`), avec les mécanismes de l'Échappement de son monde
(`world: cadran`) :

* **la salle instable** : la salle d'embuscade de chaque aile (dix en tout) a son **cadran de règle** (H18, mode « active »,
  au-dessus de l'entrée de la salle, hors de ses champs et de la portée de son sablier : ses heures ne vont jamais plus vite,
  plus lentement ni ne se figent). Son aiguille avance d'une heure toutes les **4 s** ; chaque règle tient **trois heures**
  (12 s) de ses douze, puis la suivante :
  * **Accélération** (la loi de la Serre) : un champ de temps (H5) × **1,5** sur toute la salle ;
  * **Ralenti** (celle du Glacier) : un champ × **0,6** ;
  * **Figé** (celle des Archives) : un **sablier gelé** (H10) sous la dalle fige les ennemis et leurs tirs **11,5 s** (presque toute sa règle) ;
  * **Heure juste** : rien.
* **la règle est annoncée avant de s'appliquer** : le cadran de la salle tourne vers elle, et au-dessus de la salle une
  pastille mesurée dit « Règle : Ralenti · ensuite Figé dans 7 s » (dorée, **rouge les 3 dernières secondes** ;
  `ui/online/HorlogerView`, `RaidRun::ruleRooms()`). Un panneau à l'entrée de chaque salle le dit aussi ;
* **l'ordre des règles est tiré par la graine de l'instance**, connu d'avance et rejouable (`RaidRun::ruleOrder`, salle par
  salle : Fisher–Yates sur un mélange de la graine et de l'identifiant de la salle, dans la simulation). En ligne, la graine
  est celle de l'événement de l'instance (`GoInfo.seed`, la même sur tous les ordinateurs du relais et à chaque replay :
  `RaidRun::ruleSeedOf`) ; dans le test local, chaque entrée par le Dôme en tire une nouvelle, et `--raid-test
  horloger_cadran:1:8 --rule-seed <n>` en choisit une. La graine 0 garde l'ordre du générateur (Accélération, Ralenti, Figé,
  Heure juste). Les cibles et les heures de chaque règle sont dans `metadata.raid.instability` (`RaidBranch::RuleRoom`) ;
* **à la réparation** (100 %), chaque salle retrouve l'**heure juste** pour de bon (son cadran sans règle, ses champs
  éteints, plus de pastille) : « Chaque salle retrouve l'heure juste » ;
* **ses autres mécanismes**, dans le secteur de chaque mission, hors du chemin : une **aiguille d'horloge** (H17) qui tourne
  au-dessus du sol (une plate-forme où monter), un **engrenage** (H1) sous la dalle avec un orbe d'énergie sur sa couronne ;
* **la grande aiguille**, son danger périodique (premier étage, à l'est, toutes les 75 s, jusqu'à la réparation : montez sur
  les passerelles).

`check_world()` refuse un Cadran dont une salle instable n'a pas son cadran en mode « active », ses trois cibles (deux champs
éteints au départ et un sablier, dans la salle), ses douze heures couvertes, son embuscade, ou dont le cadran est dans un champ
ou à portée du sablier.

**Le bestiaire** (`WORLD_ENEMIES["cadran"]`, aucun ennemi d'Asterion, vérifié) : les sentinelles et les machines du cadran en
mini-boss — la **Sentinelle Prime**, le **Forgeron Primordial** et leurs échos, et l'**Astrarque** (190 PV, seulement dans la
dernière vague la plus dure) — et des créatures mécaniques (fouisseur au sol, fleur de cendre sur les corniches, drone du Titan,
éclat stellaire et bombardier cryogénique dans l'air). Un mini-boss dès la troisième vague et dans la dernière, deux ensemble à
partir du troisième étage, trois au cinquième (30 mini-boss en tout) ; jamais la même composition deux fois. Les mini-boss sont
**en gras**.

| Étage, aile | Mission | Vague 1 | Vague 2 | Vague 3 | Vague 4 | Vague 5 |
|---|---|---|---|---|---|---|
| 1 ouest | plaques | fouisseur ×2, fleur de cendre, drone du Titan | fouisseur, fleur de cendre, éclat stellaire, drone du Titan | **écho de la Sentinelle Prime**, fouisseur, fleur de cendre | fouisseur ×2, fleur de cendre, éclat stellaire | **Sentinelle Prime**, fouisseur, fleur de cendre, drone du Titan |
| 1 est | clés | fouisseur, fleur de cendre ×2, éclat stellaire | fouisseur ×2, fleur de cendre, drone du Titan | **écho du Forgeron Primordial**, fleur de cendre, bombardier cryogénique | fouisseur, fleur de cendre, drone du Titan, éclat stellaire | **Forgeron Primordial**, fouisseur, fleur de cendre, éclat stellaire |
| 2 ouest | pièces | fouisseur ×2, fleur de cendre, bombardier cryogénique | fouisseur, fleur de cendre ×2, drone du Titan | **Sentinelle Prime**, fouisseur, fleur de cendre, éclat stellaire | fouisseur, fleur de cendre, bombardier cryogénique, drone du Titan | **écho de la Sentinelle Prime**, fouisseur, fleur de cendre, drone du Titan |
| 2 est | défense | fouisseur, fleur de cendre, drone du Titan, bombardier cryogénique | fouisseur ×2, fleur de cendre ×2 | **écho du Forgeron Primordial**, fouisseur, fleur de cendre, drone du Titan | fouisseur, fleur de cendre, éclat stellaire, bombardier cryogénique | **Forgeron Primordial**, fouisseur, fleur de cendre, éclat stellaire |
| 3 ouest | défense | fouisseur ×2, fleur de cendre, éclat stellaire | fouisseur, fleur de cendre, drone du Titan, bombardier cryogénique | **écho de la Sentinelle Prime**, fleur de cendre ×2, drone du Titan | fouisseur ×2, fleur de cendre, bombardier cryogénique | **Sentinelle Prime**, **écho du Forgeron Primordial**, fleur de cendre, éclat stellaire, drone du Titan |
| 3 est | pièces | fouisseur, fleur de cendre, bombardier cryogénique, éclat stellaire | fouisseur ×2, fleur de cendre, drone du Titan | **Forgeron Primordial**, fouisseur, fleur de cendre | fouisseur, fleur de cendre ×2, éclat stellaire | **écho de la Sentinelle Prime**, **Forgeron Primordial**, fleur de cendre, bombardier cryogénique |
| 4 ouest | clés | fouisseur ×2, fleur de cendre, drone du Titan, éclat stellaire | fouisseur, fleur de cendre, bombardier cryogénique | **Sentinelle Prime**, **écho du Forgeron Primordial**, fleur de cendre, drone du Titan | fouisseur, fleur de cendre ×2, éclat stellaire | **Sentinelle Prime**, **écho de la Sentinelle Prime**, fleur de cendre, drone du Titan |
| 4 est | plaques | fouisseur, fleur de cendre ×2, drone du Titan | fouisseur ×2, fleur de cendre, bombardier cryogénique, éclat stellaire | **écho de la Sentinelle Prime**, **Forgeron Primordial**, fleur de cendre | fouisseur, fleur de cendre, drone du Titan | **écho du Forgeron Primordial**, **Sentinelle Prime**, fleur de cendre, éclat stellaire |
| 5 ouest | clés | fouisseur ×2, fleur de cendre ×2, éclat stellaire | fouisseur, fleur de cendre, drone du Titan, bombardier cryogénique | **Forgeron Primordial**, fouisseur, fleur de cendre, éclat stellaire | fouisseur, fleur de cendre, drone du Titan | **Astrarque**, **écho de la Sentinelle Prime**, **écho du Forgeron Primordial**, fleur de cendre, drone du Titan |
| 5 est | plaques | fouisseur, fleur de cendre, éclat stellaire, drone du Titan | fouisseur ×2, fleur de cendre, bombardier cryogénique | **Sentinelle Prime**, fouisseur, fleur de cendre ×2 | fouisseur, fleur de cendre, éclat stellaire, bombardier cryogénique | **Forgeron Primordial**, **Sentinelle Prime**, **écho de la Sentinelle Prime**, fleur de cendre, drone du Titan |

Dans les missions : clés (renforts) — **écho de la Sentinelle Prime** et drone, puis fouisseur, éclat stellaire et
bombardier ; plaques — **écho du Forgeron Primordial** et éclat stellaire, puis fouisseur, drone et bombardier ; défenses —
quatre vagues, chacune une fois (4 × 14 s couvrent les 40 s d'un pressoir et les 50 s du grand cadran, §17), l'**écho de la
Sentinelle Prime** dans la troisième ; le grand cadran — la **Sentinelle Prime** dans
sa troisième vague ; pièces — gardées par la **Sentinelle Prime** (2e étage) et l'**écho du Forgeron Primordial** (3e étage) ;
les escaliers gardés par des fouisseurs, des fleurs de cendre, des drones, des éclats et des bombardiers.

**Durée estimée pour 8 joueurs : 53,6 min** (`estimate_minutes`, le modèle de la Serre ; un champ de temps éteint au départ —
ceux des salles instables — n'y compte pas ; le script refuse un Cadran hors de 45 à 55 min). La vue d'ensemble : `python3
tools/levelgen/raid_horloger.py --map cadran.png cadran` (ses salles instables, leurs cadrans, champs et sabliers, ses
aiguilles et engrenages y sont dessinés et légendés).

### La Sentinelle : son combat

Sa définition `data/enemies/sentinelle_cadran.json` (le cerveau de ses attaques : l'estoc de la grande aiguille, le balayage
des aiguilles, le balayage à rebours ; son dernier souffle : deux derniers balayages), ses dessins validés
(`tools/assetgen/characters/boss_o_sentinelle.py`, §11 ; échelle 2,4, sa boîte 190 × 520 px) et leurs parties de frappe « rig »
(`KIT_RIGS` de `hitparts.py`). Sa routine `game/raid/SentinelleRoutine` (dans la simulation, ses horloges en pas entiers, dans
l'empreinte du gigaboss), les règles de son arène (`metadata.raid.gigaboss`, écrites par `tools/levelgen/raid_sentinelle.py`).

| Phase | Seuil | Attaques (sa définition) | Mécanismes (sa routine) |
|---|---|---|---|
| 1 « L'heure juste » | 100 % | estoc, balayage | les heures **dans l'ordre** (toutes les 8 s), midi toutes les 12 heures (4 cases sûres) |
| 2 « Le contretemps » | 66 % | + balayage à rebours | les heures (7 s), **elle vous observe**, midi toutes les 8 heures (3 cases sûres) |
| 3 « Midi » | 33 % | les mêmes, en combo | les heures (6 s), elle vous observe, midi toutes les **6** heures (3 cases sûres) |

* **L'arène est un cadran** : son sol est coupé en **douze cases** (12 tuiles chacune à partir de 28 tuiles de son mur ouest
  depuis §24 ; 16 tuiles avant), un grand cadran derrière le combat dit son heure, quatre étages de passerelles dorées ; **ses aiguilles géantes** balaient l'arène à chacun de ses
  balayages (dessinées depuis son bras à travers l'arène ; à rebours, l'aiguille des heures).
* **Les heures** : toutes les 8, 7 puis 6 s, son heure avance, **annoncée 1,6 s avant par son chiffre** au-dessus de sa tête
  (« L'HEURE · III — La même heure : … ») et ses marques au sol. Chaque heure joue **la loi d'un monde**, les six concepts :
  * I et VII, **les ronces** (la Serre) : une marque sous chaque joueur, là où il est ; elles jaillissent à l'heure (quittez-la) ;
  * II et VIII, **le gel** (le Glacier) : sur le groupe le plus serré, un cercle de givre de 300 px qui frappe et ralentit 4 s
    (dispersez-vous) ;
  * III et IX, **la même heure** (la Forge) : les marques de l'heure d'avant reviennent aux mêmes endroits (ou son balayage à
    rebours, ou le même tempo, une fois de plus) ;
  * IV et X, **à rebours** (les Ruines) : ses aiguilles balaient à rebours, jusqu'aux passerelles (passez derrière elle) ;
  * V et XI, **la mémoire** (les Archives) : elle frappe **là où chacun était 3 s plus tôt** (bougez) ;
  * VI, **l'instabilité** (le Cadran) : le temps de l'arène (les ennemis, leurs tirs et les plates-formes) passe à **× 1,4**,
    puis à **× 0,6** la fois suivante, pour une heure.
* **Elle vous observe** (à partir de la phase 2) : toutes les 0,5 s, elle compte ce que fait chaque joueur en jeu (immobile,
  près d'elle, en hauteur, en groupe serré) ; ce que la majorité a fait pendant l'heure choisit **l'heure qui le contre**, celle
  de cette loi la plus proche sur son cadran : immobiles → la mémoire, près d'elle → les ronces, en hauteur → à rebours, groupés
  → le gel ; jamais deux fois la même loi de suite (alors l'instabilité). **Annoncé** comme toute heure, avec sa raison :
  « ELLE VOUS OBSERVE · Vous restez immobiles → V — La mémoire : elle frappe là où vous étiez : bougez ! ». Déterministe : les
  mêmes pas, la même heure sur tous les ordinateurs.
* **Midi**, la mécanique de groupe : toutes les 12, 8 puis 6 heures, ses **deux aiguilles se rejoignent sur XII**. Quelques
  cases du cadran sont sûres (4, 3 puis 3, une par groupe de cases, tirées dans la simulation), montrées **10 s** avant, le temps de traverser un groupe de cases en courant
  (un anneau d'or sur les sûres, les autres en alerte, « DANGER · MIDI … Tenez les 3 cases sûres du cadran ») ; au coup de
  midi, **tout ce qui n'est pas sur une case sûre est frappé** (3 points, quelle que soit la hauteur, et les marges près des
  murs). Si **chaque case sûre est tenue** par un joueur au sol, elle est **remise à l'heure** : figée 6 s et découverte
  8 s (dégâts × 2). Sinon elle garde son heure.

**Sa vie est partagée** par toutes les instances du Cadran (« world_boss », §12), comme celle des quatre autres gardiens : la
part des autres instances prise au même pas, la sienne rapportée toutes les 10 s et à sa chute, sa chute écrite une fois pour
tous par le serveur (un rapport « objective » de `cadran_sentinelle` est refusé). Sa vie : celle de sa définition (640) × 0,3 ×
(1 + 0,55 × (joueurs − 1)), × la difficulté.

Les **dégâts évités** de ses contributions : une marque de ronces ou de mémoire quittée par le joueur sous qui elle était posée,
et le coup de midi esquivé sur une case sûre.

**À l'écran, que des textures** (`BossMark::Kind::Clip`, `Clock`, `Hand`, `Zone`, de la planche de son combat
`animations/sentinelle_cadran_fx.json` et de celle de ses aiguilles `sentinelle_cadran_aiguilles`) : son grand cadran (ses
aiguilles des heures et des minutes), le chiffre de l'heure (`chiffres`), les marques de chaque loi avec les textures du gardien
de son monde, les cases de midi (`case_sure`, `case_alerte`), ses aiguilles géantes quand elle balaie.

### Son arène, sa fiche, ses joueurs simulés

`tools/levelgen/raid_sentinelle.py` : `fight()` dessine l'arène au format des antres (200 tuiles, sol à la rangée 62 : ses douze
cases, sa voûte et son grand cadran, quatre étages de passerelles qui ne couvrent jamais une case entière, ses orbes de vie
cachés révélés aux phases 2 et 3) et ses règles (`rules()`) ; le Cadran l'appelle (zone 2) ; lancé seul, il écrit son **arène
d'essai** `data/raids/essais/sentinelle` (`--raid-test sentinelle:1:8:<phase> --raid-bot` ; « Tester le raid » : le Cadran, zone 2, §22).

Sa fiche (`data/raids/horloger_sheets.json`, le monde « CADRAN CENTRAL ») : ses phases, ses attaques, ses quatre mécanismes
(les heures, les aiguilles, midi, elle vous observe — ce dernier à partir de la phase 2) avec leur schéma animé en textures, ses
statistiques (STATISTIQUES › Boss, « RAID L'HORLOGER »).

Les joueurs simulés (`game/raid/bots/TacticSentinelle.cpp`) lisent chaque marque annoncée comme un danger jusqu'à son coup ; à
midi, ils se répartissent une **place par case sûre** (et tiennent les autres cases pour un danger qu'on ne bloque pas) : d'abord
un joueur par case, la case la plus loin du groupe en premier, puis les autres ; l'heure d'avant midi, un joueur se place dans
chaque groupe de cases (une case sûre y sera tirée) ; puis ils frappent la Sentinelle découverte. Dans le Cadran, ils
traversent les salles instables sous toutes les règles.

### Mesure

* **Le combat** (le banc des gigaboss, son arène d'essai, 8 joueurs simulés « Expert », sans invincibilité ni secours, 8 départs :
  `COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=sentinelle COSMIC_GOAT_SEEDS=8 cosmic_tests "raid GOAT bench"`) : **8 victoires sur 8**,
  en **279 à 357 s (moyenne 313 s, 5,2 min)**, de 15 à 28 morts par partie (20,9 en moyenne) ; ce qui tue d'abord : l'estoc de
  la grande aiguille, puis le balayage des aiguilles et le balayage à rebours. Avant le réglage de l'estoc (annoncé 1 s au lieu
  de 0,8, recharge 4 s au lieu de 3,4, 1 point au lieu de 2), le même banc gagnait aussi 8 fois sur 8, mais avec 21 à 38 morts ;
  avant que les joueurs simulés se placent pour midi (ci-dessous), en 287 à 403 s (moyenne 340 s). Les mêmes chiffres après les
  étages et les ennemis comptés (§17) : son arène n'a qu'un étage, et elle n'appelle aucun renfort.
* **Le monde** (`horloger cadran simulated raid`, 8 joueurs simulés « Confirmé », trois graines d'instance) : les dix salles
  instables sous toutes leurs règles, les dix embuscades, les onze missions (réparation 100 %), le portail et le vestiaire, puis
  la Sentinelle tombe ; le Dôme la dit « tombée ». **Qui peuvent tomber** (`COSMIC_HORLOGER_BENCH=1 COSMIC_HORLOGER_MORTAL=1`,
  relevés par les leurs), avant et après les étages et les ennemis comptés (§17), puis avec les joueurs simulés du §18 :

  | Graine (`COSMIC_CADRAN_SEED`) | Règles | Arène atteinte | La Sentinelle tombe après | Le monde en tout | Sauvetages du test |
  |---|---|---|---|---|---|
  | 2026 | avant (`HORLOGER_REVISION` 1) | 41,0 min de jeu | 284 s | 45,7 min | 726 |
  | 2026 | après (`HORLOGER_REVISION` 2) | 43,8 min | 302 s | **48,8 min** | 708 |
  | 7 | avant | 45,8 min | 286 s | 50,6 min | 835 |
  | 7 | après | 48,2 min | 334 s | **53,8 min** | 1100 |
  | 1234567 | avant | 62,1 min | 272 s | 66,6 min | 894 |
  | 1234567 | après | 46,1 min | 290 s | **50,9 min** | 783 |
  | 2026 | après, joueurs simulés du §18 | 50,5 min | 280 s | **55,2 min** | 957 |
  | 7 | après, joueurs simulés du §18 | 41,7 min | 321 s | **47,1 min** | 717 |
  | 1234567 | après, joueurs simulés du §18 | 46,0 min | 341 s | **51,7 min** | 830 |

  Après, les trois graines finissent le monde, la Sentinelle comprise, entre 48,8 et 53,8 min, puis entre 47,1 et 55,2 min
  avec les joueurs simulés du §18 (les âmes et les embuscades gardées, la mission de groupe d'abord) : dans la cible (45 à
  60 min), sans réglage du générateur. Les ennemis comptés resserrent les écarts (la graine 1234567 perdait un quart d'heure aux
  renforts sans fin des clés et des plaques) ; ne viser que son étage rallonge un peu les autres (il faut aller chercher chaque
  ennemi à son étage). **Invincibles**, la graine 2026 : avant, l'arène en 31,7 min (546 sauvetages, la Sentinelle tombée
  après 311 s) ; après, en 30,8 min (509 sauvetages, 281 s) ; avec les joueurs simulés du §18, en 35,2 min (574 sauvetages,
  271 s). Avant ces règles, invincibles, les graines 7 et 1234567 :
  33,3 min (660, 281 s) et 26,8 min (426, 271 s). Les salles instables ne relèvent aucun ennemi (leur cadran change leurs
  champs et leur sablier, jamais leur embuscade : `horloger cadran: its unstable rooms never bring a slain enemy back`).

* **Midi** (8 joueurs simulés « Expert » invincibles, son arène d'essai, `raid Sentinelle: 8 simulated players`) : **midi tenu
  3 fois sur 4**, chaque fois remise à l'heure ; elle tombe en 272 s. Annoncé 6 s, midi n'était jamais tenu (un joueur à
  150 px/s ne traversait pas un groupe de cases à temps) : d'où ses **10 s**. Ensuite, les joueurs simulés envoyés case par
  case dans l'ordre du cadran ne le tenaient qu'une fois sur 5 (les plus proches partaient tous vers les cases proches, la
  plus loin restait vide) : d'où la case la plus loin d'abord et un joueur dans chaque groupe de cases l'heure d'avant.

### Versions

`kSimulationVersion` (23), `kCoopSimulationVersion` (6), `kRankingGeneration` (9), `TITAN_REVISION`, `HORLOGER_REVISION` (2 depuis
les étages et les ennemis comptés, §17 : le Cadran ne la change pas) et les empreintes de référence ne changent pas : le Cadran et son combat sont nouveaux, les autres mondes sont les mêmes à l'octet
(le nouveau champ `instability` n'existe que dans le Cadran ; le cadran H18 gagne `setEntries`, appelé seulement pour ses
salles ; la pastille des règles n'est que de l'affichage). Le Cadran a sa propre révision de monde
(`WORLD_REVISIONS["cadran"]` = 1) ; l'arène d'essai de la Sentinelle `TRIAL_REVISION` 1. Aucune migration : le serveur garde le
même schéma ; son catalogue `server/src/raidHorloger.json` (régénéré) contient le Cadran et **se déploie avec le jeu**. Fichiers
générés à jour : `data/assets/code_refs.json`, `server/src/enemyFormat.json`, le catalogue des textes ; le compte des boss à
parties de `tests/test_hitparts.cpp` passe à 55 (avec le Pèlerin et l'Innommé).

### Tests

`tests/test_raid_sentinelle.cpp` : ses règles et son arène d'essai sont la sortie de leur générateur ; ses règles, sa vie de 2 à
8 joueurs ; la même empreinte sur deux ordinateurs, à 2 et 8 joueurs, phases 1 et 3 ; ses heures dans l'ordre, chacune annoncée
avant son coup ; en phase 2, elle observe et contre (immobiles → la mémoire, puis l'instabilité plutôt que deux fois la même) ;
midi tenu la remet à l'heure (découverte, personne n'est blessé), midi manqué blesse ; **l'écran ne dessine que des textures** ; la
tactique ; 8 joueurs simulés la battent en tenant midi ; sa fiche et ses panneaux mesurés (1280 × 720, 1920 × 1080, français et
anglais). `tests/test_raid_cadran.cpp` : le Cadran (onze missions pesant 100 %, dix embuscades, dix salles instables et leurs
mécanismes, sa grande aiguille, son arène) ; l'ordre des règles est une permutation, le même pour la même graine ; ce que dit
la pastille est ce que font les mécanismes (graines 0, 7 et 1234567, deux parties la même empreinte, deux graines différentes
non) ; une minute de changements de règle ne relève aucun ennemi tué de ses salles ; à la réparation, l'heure juste partout ;
le raid simulé du Cadran jusqu'à la chute de la Sentinelle
(`COSMIC_CADRAN_SEED`). `tests/test_raid_horloger.cpp` : la Serre, le Glacier, la Forge, les Ruines et le Cadran ouverts dans
le catalogue et le Dôme, le Cadran atteint étage par étage, le bestiaire des cinq (`raid_sentinelle.py` et `raid_montee.py` ne
comptent pas comme raid 1). `tests/test_horloger_floors.cpp` : les défenses du Cadran couvertes par leurs vagues, ses cinq étages.
`tests/test_raid_goat.cpp` : la Sentinelle au banc des gigaboss. `server/test/raidHorloger.test.ts` : le
catalogue du Cadran, le Dôme et l'entrée, la majorité des missions, la chute de la gardienne une fois pour tous ; réparé et sa
gardienne tombée, le Cadran compte parmi les six gardiens de la route finale et dans l'ordre de réparation des phases de
l'Innommé (le test « six gardiens tombés », qui attendait la carte des Archives Figées, §20, passe avec elle).

## 20. Les Archives Figées et leur gardien, le Bibliothécaire

Le cinquième monde, à 10 h sur le cadran : **« tout est figé entre deux secondes »**. Il suit le chemin des autres : la même
grille, les mêmes quatre missions, la même réparation partagée, le même film, le même portail, le même vestiaire, et un gardien
qui ne tombe qu'une fois pour tous. Le Dôme le montre **ouvert** ; le serveur y fait entrer les groupes.

### La carte (`tools/levelgen/raid_archives.py`, appelé par `raid_horloger.py`)

`grid_world()` la construit avec le même `GridBuilder` ; `raid_archives.py` donne ce qui est à elle (son thème, son bestiaire, son
plan, ses registres, sa loi, ses vérifications). Les sorties des autres mondes sont **inchangées à l'octet**. Les Archives :
5 étages × 5 secteurs autour du puits central, les balcons, un point de contrôle par aile, les barrages, deux chemins par étage
(escaliers ; monte-charge à l'ouest du 2e au 3e étage et à l'est du 3e au 4e), **dix embuscades à plusieurs mini-boss**, **onze
missions** (le grand registre du puits à défendre ; plaques ×3, clés ×3, pièces ×2, défense ×2 dans les ailes ; poids total
100 %), chacune après ses embuscades, et **deux registres** (rôle `archive`). Son gardien : `archives_bibliothecaire` (zone 2).
Un monde a 24 objectifs au plus : 10 embuscades, 11 missions, 2 registres et son gardien.

**Sa loi du temps se joue dans la carte**, avec les mécanismes de l'Échappement (`docs/LEVEL_FORMAT.md`, Horlogerie), tous de son
monde (`world: archives`) :

* **la seconde suspendue** (H16) de chaque salle d'embuscade : toutes les 7,5 s, elle **fige 2,5 s** ses ennemis, leurs tirs, les
  tirs des joueurs et ses pages (seuls les joueurs bougent ; un tir figé est une marche), chaque aile à son propre rythme ; trois
  **pages suspendues** (H16) par salle, des plateformes tant que le temps est figé, qui tombent quand il repart — jamais dans
  le sol : tant qu'elle porte encore, une page s'arrête au moins 8 px au-dessus de ce qui est sous elle (sa chute est
  raccourcie, de 48 à 160 px, et le générateur le vérifie), sinon elle emporterait dans le sol ceux qui sont dessus ;
* **sa mémoire : les deux registres** (H18, H11, H12), au 2e étage à l'ouest et au 4e à l'est, à l'arrivée de l'aile, avant son
  embuscade (voir plus bas) ;
* **la marée d'encre**, son danger périodique (premier étage, à l'est, toutes les 75 s, jusqu'à la réparation : montez sur les
  corniches).

**Le bestiaire** (`WORLD_ENEMIES["archives"]`, aucun ennemi d'Asterion, vérifié) : les étoiles arrêtées des Confins en mini-boss —
**Astrarque** (la plus lourde, au 5e étage seulement), **Aurorax** et son **écho**, **Nyxara** — et des créatures des archives
(gloop dormeur, fouisseur, fleur de givre sur les corniches, éclat stellaire, feu follet gelé et photophore abyssal dans l'air).
Deux mini-boss ensemble dans la dernière vague de chaque embuscade ; jamais la même composition deux fois, jamais trois fois
le même dans une vague. Deux réglages mesurés avec des joueurs simulés qui tombent (« Mesure » plus bas) : les créatures
volantes ne viennent qu'avec la dernière vague (dans les quatre premières, elles tenaient sous leur feu ceux qui venaient
relever un joueur à terre) ; et du plan d'origine — **trois** mini-boss aux deux du cinquième étage, un de plus dans une vague
plus tôt à partir du quatrième — il ne reste que les deux de la dernière vague (`TOP_FLOORS_TWO_MINIBOSSES` : le groupe, partagé
entre les embuscades des deux ailes, y tombait encore et encore).

| Étage, aile | Mission | Vague 1 | Vague 2 | Vague 3 | Vague 4 | Vague 5 |
|---|---|---|---|---|---|---|
| 1 ouest | clés | gloop dormeur, fouisseur, fleur de givre | fouisseur ×2, fleur de givre | gloop dormeur ×2, fleur de givre | fouisseur, fleur de givre | **Aurorax**, **écho d'Aurorax**, fleur de givre, feu follet gelé |
| 1 est | plaques | gloop dormeur ×2, fleur de givre | fouisseur, fleur de givre ×2 | gloop dormeur, fouisseur, fleur de givre | fouisseur ×2, fleur de givre | **Nyxara**, **écho d'Aurorax**, fleur de givre, éclat stellaire |
| 2 ouest | pièces ; **registre** | fouisseur, gloop dormeur, fleur de givre | gloop dormeur ×2, fleur de givre | fouisseur ×2, fleur de givre | fouisseur, fleur de givre ×2 | **écho d'Aurorax**, **Aurorax**, fleur de givre, éclat stellaire |
| 2 est | défense | fouisseur ×2, fleur de givre | gloop dormeur, fleur de givre | fouisseur, gloop dormeur, fleur de givre ×2 | fouisseur, fleur de givre | **Aurorax**, **écho d'Aurorax**, fleur de givre, feu follet gelé |
| 3 ouest | plaques | gloop dormeur ×2, fleur de givre ×2 | fouisseur ×2, fleur de givre | fouisseur, fleur de givre | fouisseur, gloop dormeur, fleur de givre | **Aurorax**, **écho d'Aurorax**, fleur de givre, photophore abyssal |
| 3 est | pièces | fouisseur, fleur de givre | fouisseur, gloop dormeur ×2, fleur de givre | gloop dormeur, fleur de givre ×2 | fouisseur ×2, fleur de givre | **Nyxara**, **Aurorax**, fleur de givre, éclat stellaire |
| 4 ouest | défense | fouisseur, gloop dormeur, fleur de givre | fouisseur ×2, fleur de givre | fouisseur, gloop dormeur, fleur de givre | fouisseur, fleur de givre ×2 | **écho d'Aurorax**, **Aurorax**, fleur de givre, photophore abyssal |
| 4 est | clés ; **registre** | fouisseur ×2, fleur de givre | gloop dormeur, fleur de givre | fouisseur ×2, fleur de givre | fouisseur, gloop dormeur, fleur de givre | **Nyxara**, **écho d'Aurorax**, fleur de givre, feu follet gelé |
| 5 ouest | clés | fouisseur, gloop dormeur, fleur de givre | fouisseur ×2, fleur de givre | fouisseur, gloop dormeur, fleur de givre | fouisseur, gloop dormeur, fleur de givre | **Nyxara**, **Aurorax**, fleur de givre, photophore abyssal |
| 5 est | plaques | gloop dormeur ×2, fleur de givre | fouisseur, fleur de givre ×2 | fouisseur ×2, fleur de givre | fouisseur ×2, fleur de givre | **Astrarque**, **Aurorax**, fleur de givre, feu follet gelé |

Dans les missions : renforts de créatures (fouisseur, gloop, éclat, feu follet) ; pièces gardées par l'**écho d'Aurorax**
(2e étage) et **Aurorax** (3e étage) ; défenses — quatre vagues en boucle, l'**écho d'Aurorax** dans la troisième ; le grand
registre du puits — **Aurorax** dans sa troisième vague ; les escaliers gardés par des fouisseurs, des gloops, des fleurs de
givre, des éclats et des feux follets.

**Durée estimée pour 8 joueurs : 54,1 min** (`estimate_minutes`, le modèle de la Serre ; chaque registre y compte une ronde de son
horloge pour lire le livre, puis ses trois mécanismes ; le script refuse des Archives hors de 45 à 55 min). La vue d'ensemble : `python3
tools/levelgen/raid_horloger.py --map archives.png archives` (ses secondes suspendues, ses pages et ses registres y sont dessinés
et légendés).

### Les registres : le livre obligatoire

Chaque registre est une salle à l'arrivée de son aile, **fermée par sa porte** (un mur de la dalle du dessus jusqu'au sol : on ne
passe pas sans elle). Son **livre** est ouvert sur un pupitre ; au-dessus, **l'horloge des heures** (H18, une heure toutes les
1,5 s, un tour en 18 s) ; trois **mécanismes** (des leviers : au sol, sur une corniche, près de la porte).

* **Le livre montre** le jour où la porte s'est ouverte : trois mécanismes actionnés l'un après l'autre, **chacun à son heure**.
  Qui se tient au pupitre le voit, **dessiné et animé, jamais un questionnaire** : au-dessus de chaque levier, un cadran dont
  l'aiguille montre son heure et son rang (1, 2, 3) ; le levier dont c'est l'heure à l'horloge s'illumine ; un panneau « Le
  registre se souvient » redessine la salle (les leviers à leur place, leur cadran et leur rang, la porte qui s'ouvre après la
  troisième heure), placé à côté du livre sans chevaucher l'interface. Un joueur seul le lit, le retient, puis va actionner.
* **On le rejoue** : les trois mécanismes dans le même ordre, chacun pendant son heure (un dixième de seconde de retard compte
  encore). La porte s'ouvre, l'objectif du registre est accompli. **Un mauvais** (un autre levier, une autre heure, un levier
  repris) **les bloque** : tous les leviers remontent, la séquence recommence (les leviers clignotent en rouge). Avant les
  embuscades de son aile sous lui, ses mécanismes ne répondent pas.
* **Déterministe** : l'ordre (une des six permutations) et les trois heures (montantes, 3 ou 4 heures d'écart, le temps d'aller au
  levier suivant) sont tirés de la **graine de l'instance** (celle du « GO », `RaidRun::sequenceOf`), les mêmes sur tous ses
  ordinateurs, dans l'empreinte ; le pas de chaque séquence et son dernier blocage aussi. Les tirages, l'horloge et les
  leviers sont dans la simulation (le levier passe par l'interaction, donc par les entrées) ; ce qui est dessiné n'est que de
  l'affichage.
* **Il aide vraiment les autres groupes** : rejoué, le registre est un objectif du monde, rapporté au serveur comme une mission
  (à la majorité de l'instance, **jamais avant ses embuscades**, refusé comme mission, compté une fois). Pour les autres groupes,
  le registre est alors **transcrit** : chaque cadran et chaque rang brillent sur leurs propres leviers en permanence, sans lire
  le livre (« Transcrit par un autre groupe : chaque levier à son heure ») — leur porte reste à ouvrir, mais en une ronde.
* Le panneau des objectifs le dit : « Registre : lire son livre, puis chaque levier à son heure » (ou « transcrit par un autre
  groupe »), « {pas} / 3 », « Registre ouvert ».

Les joueurs simulés le font : un lit le livre au pupitre (sauf transcription), trois autres vont chacun à leur levier et ne
l'actionnent que pendant son heure, à son rang.

### Le Bibliothécaire : son combat

Sa définition `data/enemies/bibliothecaire.json` (le cerveau de ses attaques : trait de plume, volée de pages, coup de tampon,
coup de coupe-papier, rayon de la loupe, pluie d'étoiles arrêtées ; son dernier souffle : la dernière page), ses dessins validés
(`tools/assetgen/characters/boss_o_bibliothecaire.py`, §11 ; échelle 2,5, sa boîte 200 × 520 px) et leurs parties de frappe
« rig » (`KIT_RIGS` de `hitparts.py`) : la **tête** (sa lanterne), le torse, les jambes, ses pages et **six bras**. Sa routine
`game/raid/BibliothecaireRoutine` (dans la simulation, ses horloges en pas entiers, dans l'empreinte du gigaboss), les règles de son
arène (`metadata.raid.gigaboss`, écrites par `tools/levelgen/raid_bibliothecaire.py`).

| Phase | Seuil | Attaques (sa définition) | Bras qui comptent (sa routine) |
|---|---|---|---|
| 1 « Le catalogue » | 100 % | plume, pages, étoiles, coupe-papier, tampon | Vitesse (montre), Plateformes (livre), Mémoire (plume) |
| 2 « Les feuillets » | 66 % | + rayon de la loupe | + Gravité (tampon), Ennemis (coupe-papier) |
| 3 « L'index » | 33 % | les six | + Projectiles (loupe) : ses six règles tour à tour |

Chaque bras **blesse au contact pendant sa propre attaque** (`hurtDuring` de ses parties : la plume pendant le trait de plume,
le livre pendant la volée de pages, la montre pendant la pluie d'étoiles, la loupe pendant le rayon, le coupe-papier et le
tampon pendant leurs coups) ; le reste de son corps ne blesse pas (`Plan::bodyHarmless`).

* **Le temps figé** (toutes les phases) : la **seconde suspendue** de sa salle (H16) **fige le temps 5 s puis le laisse courir
  11 s**, annoncé 3 s avant (son cadran au-dessus de lui, l'alerte « Le temps se fige dans 3 s … à la reprise, sa règle « … » »).
  Figé, il ne bouge plus, ses tirs non plus, et **sa tête est à nu : × 3** (× 0,25 quand le temps court) ; son invulnérabilité
  brève s'use quand même (il ne fait pas de pas, `Enemy::easeInvulnerability`). Les joueurs ne sont jamais figés.
* **Les pages-lames** : 1,2 s avant chaque gel, son livre lance **8 pages-lames de chaque côté** ; elles coupent en vol et
  arrivent à leur place au gel : figées, ce sont des **marches** (`Clockwork::syncFrozenShots`) qui montent **jusqu'à sa tête**.
  On s'écarte de leur trajet, puis on les monte marche à marche ; à la reprise, elles repartent.
* **Sa tête est son point faible** : sa fiche le dit (« weakParts » de sa fiche, lu par `RaidSheets` : une partie de lui-même,
  pas un ennemi à part), avec ses valeurs lues dans ses règles (× 0,25 quand le temps court, × 3 quand il est figé). Il n'a
  pas de carapace : « À nu » sur sa fiche, c'est sa tête figée.
* **Six bras, six règles** : chaque bras porte une attaque et commande une règle ; il compte à partir de sa phase et **se brise
  quand il a pris 8 % de sa vie** (les coups sur lui seulement : `Enemy::watchParts` tient le compte de chaque partie touchée) ;
  brisé, **son attaque disparaît** (`Enemy::banAttacks`) et **sa règle se retourne contre lui**, annoncé (« Son bras « … » est
  brisé ») et dessiné (ses éclats). À chaque reprise, les pages (Plateformes) puis la règle annoncée au gel, à tour de rôle parmi
  les bras de la phase :

| Règle (bras) | Intacte, à la reprise | Brisée, contre lui |
|---|---|---|
| Plateformes (livre) | ses pages repartent | ses pages reviennent le blesser (0,15 % chacune) |
| Vitesse (montre) | ses coups × 1,35 pendant 4 s | il ralentit : × 0,6 pendant 4 s |
| Mémoire (plume) | l'encre tombe où chacun était au gel (1 dégât) | l'encre notée retombe sur lui (0,6 % par tache) |
| Gravité (tampon) | son tampon marque le sol sous chacun 1,5 s avant, puis écrase (1,5 dégât) | deux colonnes soulèvent les joueurs jusqu'à sa tête pendant le gel |
| Ennemis (coupe-papier) | 2, 2 puis 3 éclats stellaires (4 au plus) | ses éclats découpés, 1 % de sa vie chacun |
| Projectiles (loupe) | un éclat suspendu au-dessus de chacun (une marche figée) tombe | vos coups × 2 pendant 4 s |

Ce qui le blesse lui-même ne le tue jamais : sa chute est celle des joueurs.

**Sa vie est partagée** par toutes les instances des Archives (« world_boss », §12) : la part des autres instances prise au même
pas, la sienne rapportée tous les 10 s et à sa chute, sa chute écrite une fois pour tous par le serveur (le jeu ne rapporte jamais
l'objectif `archives_bibliothecaire` lui-même). Pas de rembobinage ici : **la part rapportée ne descend jamais** et n'est jamais
plus que ce que l'instance a vraiment pris ; une partie annulée ou rejouée ne fausse ni la vie partagée ni les parts (le MAX du
serveur tient). Sa vie : celle de sa définition × 0,27 × (1 + 0,55 × (joueurs − 1)), × la difficulté.

**À l'écran, que des textures** : chaque marque de son combat est une image (`BossMark::Kind::Clip`, le cadran `Dial`, la cible
`Target` des éclats) de la planche de son combat (`bibliothecaire_fx`) :

| Effet | Texture |
|---|---|
| le gel qui vient (son cadran qui ralentit) | `markart::dial` |
| sa tête à nu, temps figé | `bibliothecaire_fx` : `fige` |
| où vont ses pages, ses pages figées en marches | `bibliothecaire_fx` : `page`, `page_figee` ; en vol : le projectile `feather` |
| l'encre de la Mémoire, la marque du tampon | `bibliothecaire_fx` : `encre`, `sceau` |
| les colonnes de la Gravité brisée | `bibliothecaire_fx` : `loupe` |
| un éclat suspendu au-dessus d'un joueur | le projectile `star_shard`, sa cible |
| un bras brisé | `bibliothecaire_fx` : `bras_brise` |
| le livre d'un registre | `bibliothecaire_fx` : `page_figee` ; les cadrans et les leviers : `markart::dial`, `raid_mark_seals` |

### Son arène, sa fiche, ses joueurs simulés

`tools/levelgen/raid_bibliothecaire.py` : `fight()` dessine sa salle de lecture (200 tuiles, deux rangées basses de rayonnages
en quinconce au-dessus d'un long sol — sa tête ne s'atteint que par ses pages ou par ses règles —, sa seconde suspendue sur toute
l'arène, ses orbes de vie cachés révélés à chaque phase) et ses règles (`rules()`) ; les
Archives l'appellent (zone 2) ; lancé seul, il écrit son **arène d'essai** `data/raids/essais/bibliothecaire`
(`--raid-test bibliothecaire:1:8:<phase> --raid-bot` ; « Tester le raid » : les Archives, zone 2, §22).

Sa fiche (`data/raids/horloger_sheets.json`, le monde « ARCHIVES FIGÉES ») : ses phases, ses attaques, ses quatre mécanismes (le
temps figé, les pages-lames, six bras six règles, les règles de la reprise) avec leurs valeurs lues dans ses règles, ses
statistiques (STATISTIQUES › Boss, « RAID L'HORLOGER »).

Les joueurs simulés (`game/raid/bots/TacticBibliothecaire.cpp`) frappent ses bras tant que le temps court, sa tête quand il est
figé (une cible faible, prioritaire), quittent l'encre, les sceaux et l'aplomb des éclats avant la reprise, montent dans les
colonnes de la Gravité brisée ; `Plan::bodyHarmless`, ils tirent en courant.

### Mesure

**Le combat** (`COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=bibliothecaire COSMIC_GOAT_SEEDS=6`, 8 joueurs simulés « Expert », sans
invincibilité) : **6 victoires sur 6, de 333 à 421 s (moyenne 370 s, 6,2 min)**, une seule chute en tout (graine 4, le rayon de
la loupe). Ils reçoivent de 10 à 22 coups par combat (surtout le rayon de la loupe, le coup de tampon et le coupe-papier) et en
parent 400 à 700 sous leur bouclier : pour des joueurs simulés « Expert », il reste clément. Ce qui y a mené : un bras se brise à
8 % de sa vie (à 4,5 %, ses bras tombaient trop vite : 389 s en moyenne, presque aucun coup reçu), sa vie × 0,27 (× 0,3 : 410 s
en moyenne), le tampon dès la phase 1 et la loupe dès la phase 2, ses bras qui blessent au contact pendant leur attaque.

**Le monde, invincibles** (`horloger simulated raid: 8 simulated players do the Archives`, 8 joueurs simulés « Confirmé »
invincibles) : les dix embuscades, les onze missions, les deux registres (chaque livre lu, ses trois mécanismes à leur heure), le
portail et le vestiaire en **23,4 min** de jeu (458 sauvetages du test), puis le Bibliothécaire tombe en **438 s** ; 31 min en
tout (avant les réglages ci-dessous : 26,2 min, puis 366 s). Le modèle du générateur (`estimate_minutes`) compte **50,8 min**
pour 8 joueurs (53,5 avant les réglages) : des joueurs qui découvrent la carte, ses livres et le combat.

**Le monde, qui peuvent tomber** (le même test, `COSMIC_HORLOGER_MORTAL=1 COSMIC_HORLOGER_MINUTES=80`, le départ
`COSMIC_HORLOGER_SEED`) : 8 joueurs simulés « Confirmé » qui tombent et se relèvent entre eux, 80 min de jeu au plus. Le temps
jusqu'à la chute du Bibliothécaire (arène atteinte + combat), les correctifs ajoutés un à un ; « — » : pas fini en 80 min.

| Départ | 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| avant (§17) | 47,4 min | 62,7 min | — (100 % à 34 min, puis le balcon) | 69,9 min | non mesuré | non mesuré |
| + volantes à la dernière vague, balcon, registre appelé de loin | 44,2 min | — (arène à 73,5 min) | 65,9 min | 42,7 min | 54,2 min | — (57 %, le levier) |
| + deux mini-boss en haut | — (66 %, le levier) | 46,3 min | 46,2 min | 51,8 min | 56,5 min | 41,8 min |
| + les joueurs simulés du §18 (**final**) | **46,1 min** | **46,4 min** | **44,2 min** | **34,8 min** | — (57 %, le pressoir) | **29,0 min** |

Le combat y dure de 371 à 462 s. Ce qui les retenait, dans l'ordre (leurs traces : `COSMIC_HORLOGER_TRACE=1`, « Tests ») :

* **Les volantes des premières vagues** (éclats stellaires, feux follets, photophores) tenaient sous leur feu, des minutes
  durant, ceux qui venaient relever un joueur à terre (« attend que ça passe ») : elles ne viennent plus qu'avec la dernière
  vague (`FIRST_WAVES_FLYERS`).
* **Le balcon du puits** (`game/raid/nav/Pilot.cpp`, code commun) : une plateforme traversable à côté d'un sol plein, la même
  dans chaque monde ; la simulation du pilote y laissait passer une descente que le jeu garde au sol, et la même descente était
  planifiée à nouveau à chaque pas (le départ 2 : 46 min sur place, la réparation finie). Une descente sortie de sa trace avant
  de quitter le sol est mise de côté 3 s, comme une descente qu'aucune recherche ne trouve.
* **Le registre de l'est** (`game/raid/RaidBots.cpp`) : un registre n'appelait le groupe que de près (900 px) ; monté par l'ouest
  jusqu'au 5e étage, le groupe attendait pour toujours celui de l'est, derrière lequel restaient les dernières embuscades et
  missions de l'aile (le départ 3 : 50 min immobiles). Un registre l'appelle désormais de loin quand il n'a plus rien d'autre à
  faire.
* **Le haut des Archives** : partagé entre les embuscades des deux ailes (quatre joueurs de chaque côté), le groupe tombait
  encore et encore devant trois ou quatre mini-boss au 4e et au 5e étage, et les échos d'Aurorax suivaient les âmes jusqu'au
  1er : deux mini-boss, dans la dernière vague (`TOP_FLOORS_TWO_MINIBOSSES`).
* **Le levier des plaques** (pressé à côté) **et les embuscades échangées** : réglés par les joueurs simulés du §18.

Il en reste un : au départ 4, l'**écho d'Aurorax** de la troisième vague du pressoir du 4e étage (ouest) s'en prend au
pressoir ; les huit joueurs simulés, tous envoyés contre lui, le cherchent depuis la corniche de la salle du 3e étage, juste
sous la dalle du 4e, sans jamais monter à son étage, et le pressoir n'est jamais réparé (57 % en 80 min). C'est une faiblesse
de leur placement au combat (code commun : un ennemi à l'étage au-dessus), pas de la carte : elle est corrigée au §21.
Les cinq autres départs finissent les Archives en **29 à 46 min**,
Bibliothécaire compris (avant : 47 à 70 min, et un départ sur quatre jamais).

### Versions

`kSimulationVersion` (23), `kCoopSimulationVersion` (6), `kRankingGeneration` (9), `TITAN_REVISION`, `HORLOGER_REVISION` (2 :
celle des étages comptés, §17, que les Archives suivent ; elles ne la font pas passer) et les empreintes de référence ne changent
pas : les Archives et leur combat sont nouveaux, les autres mondes sont les mêmes à
l'octet (les crochets ajoutés aux ennemis — `watchParts`, `banAttacks`, `easeInvulnerability` — ne servent qu'au Bibliothécaire ;
l'empreinte d'une instance ne prend sa graine que si elle en a une). Les Archives ont leur révision de monde
(`WORLD_REVISIONS["archives"]` = 1) ; l'arène d'essai du Bibliothécaire `TRIAL_REVISION` 1. Aucune migration : le serveur garde le
même schéma (il accepte l'objectif d'un registre après ses embuscades, comme une mission) ; son catalogue
`server/src/raidHorloger.json` (régénéré) contient les Archives et **se déploie avec le jeu**. Fichiers générés à jour :
`data/assets/code_refs.json`, `asset_versions.json`, `server/src/enemyFormat.json`, le catalogue des textes ; le compte des boss à
parties de `tests/test_hitparts.cpp` passe à 56 (avec le Pèlerin, la Sentinelle du Cadran et l'Innommé).

**Le givre de deux gardiens** (`game/enemies/BossHazards.cpp`, code commun) : deux sols gelés de deux ennemis sur une même surface
(Aurorax et son écho dans une même vague, au Glacier comme aux Archives) la laissaient **gelée pour toujours** : le second gel
gardait le givre du premier comme adhérence d'origine et la lui rendait en fondant après lui. Les joueurs simulés y glissaient
sans fin (au balcon du puits, au 4e étage, après la dernière embuscade, leur saut calculé sur un sol normal). Chaque gel garde
désormais l'adhérence d'origine ; la surface reste gelée tant qu'un gel la tient et retrouve la sienne quand le dernier fond,
dans n'importe quel ordre (`tests/test_guardians.cpp`). Seules les parties où deux gels se recouvrent changent — aucun niveau de
la campagne (un seul ennemi qui gèle par niveau), aucune partie de référence : `kSimulationVersion` et les empreintes restent.

**Les joueurs simulés et les embuscades réglées** (`game/raid/nav/Pilot.cpp` et `game/raid/RaidBots.cpp`, code commun ;
`tools/levelgen/raid_archives.py`, « Mesure » plus haut) : les joueurs simulés ne sont que des entrées (`InputFrame`), comme au
§18 ; les embuscades réglées ne changent que les Archives (les autres mondes et `horloger.json` sont les mêmes à l'octet).
`kSimulationVersion`, `HORLOGER_REVISION` et les empreintes restent ; les Archives, pas encore livrées, gardent
`WORLD_REVISIONS["archives"]` = 1 ; `server/src/raidHorloger.json` est régénéré (leur durée estimée : 50,8 min).

### Tests

`tests/test_raid_bibliothecaire.cpp` : ses dessins et son arène d'essai sont la sortie de leurs générateurs ; énorme, trois
phases, six bras et six règles, sa vie de 2 à 8 joueurs ; la même empreinte sur deux ordinateurs, à 2 et 8 joueurs ; avant chaque
gel ses pages volent à leur place, figées ce sont des marches jusqu'à sa tête (un joueur s'y tient), sa tête × 3 puis × 0,25 ; un
bras ne se brise que par les coups sur lui, son attaque disparaît, sa règle se retourne (Vitesse ralentie, pages qui le
blessent) ; sa part rapportée ne descend jamais, celle des autres prise ici, il tombe une fois ; **l'écran ne dessine que des
textures** ; la tactique ; sa fiche et ses panneaux mesurés (1280 × 720, 1920 × 1080, français et anglais) ; les registres :
l'ordre et les heures tirés de l'instance (les six ordres, la même graine la même empreinte), ouverts par les trois mécanismes à
leur heure et dans l'ordre, bloqués par un mauvais, muets avant leurs embuscades, transcrits pour un autre groupe.
`tests/test_raid_horloger.cpp` : les Archives ouvertes dans le catalogue, atteintes étage par étage (chaque livre et chaque
mécanisme atteints avec leurs embuscades ; sans leurs registres, jamais le 5e étage), leur bestiaire ; le raid simulé des Archives (registres compris) jusqu'à la chute du
Bibliothécaire ; sa variante qui peut tomber, `COSMIC_HORLOGER_MORTAL=1` (au choix `COSMIC_HORLOGER_SEED`,
`COSMIC_HORLOGER_MINUTES`), avec ses traces (`COSMIC_HORLOGER_VERBOSE=1` : chaque minute ; `COSMIC_HORLOGER_TRACE=1` et
`COSMIC_HORLOGER_EVERY` : chaque joueur, sa tâche, son but, les ennemis et les tirs près de lui, l'état du monde — le masque de
ses objectifs) et, pour une enquête, `COSMIC_HORLOGER_STATE` (les objectifs déjà faits), `COSMIC_HORLOGER_AT=x,y` (tous partent
de là) et `COSMIC_HORLOGER_FINE=<minute>` (le joueur 0 pas à pas, 6 s). `tests/test_horloger_floors.cpp` : les vagues de ses
défenses couvrent leur réparation.
`tests/test_raid_goat.cpp` : le Bibliothécaire par 8 joueurs simulés « Expert ». `server/test/raidHorloger.test.ts` :
le catalogue des Archives, le Dôme et l'entrée, un registre accepté à la majorité et jamais avant ses embuscades, sa vie partagée ; avec elles, les six mondes ont leur carte et le test « six gardiens tombés » (la route finale ouverte, l'ordre de réparation) passe au lieu d'être sauté.

## 21. Les joueurs simulés et l'ennemi d'un autre étage

Au départ 4 des Archives (§20), 8 joueurs simulés « Confirmé » qui peuvent tomber s'arrêtaient à 57 % : au pressoir du
4e étage (ouest), l'**écho d'Aurorax** de sa troisième vague, sur la dalle du 4e étage, et les huit, tous envoyés contre lui,
sur la corniche traversable de la salle du 3e étage, juste sous cette dalle, jusqu'à la fin des 80 min. Un ennemi ne vise et
ne blesse que les joueurs de son étage (§17) : il ne les voyait pas, eux ne l'atteignaient pas, le pressoir n'était jamais
réparé. Code commun des joueurs simulés (`game/raid/RaidBots.cpp`), pas de la carte.

### La cause

* **Le tir du haut d'un saut, sous une dalle.** La place d'où frapper (`chooseSpot`) acceptait la corniche : du haut d'un double
  saut (96 px plus haut), une vague l'aurait atteint, au-dessus de la dalle ; mais la dalle arrête le saut.
* **La place de secours, à l'étage du joueur.** Sans place qui le voie, le joueur simulé allait près de lui à la plus basse des
  deux hauteurs (la sienne ou celle de l'ennemi) : la sienne, sous la dalle.
* **L'ennemi le plus proche, à travers les dalles.** Les ennemis d'une mission, d'une embuscade, étaient donnés au plus proche
  à vol d'oiseau, de n'importe quel étage.

### Le correctif (dans un monde à étages seulement : `GameWorld::floored()`, le raid 2 hors des arènes)

* **Un ennemi se combat depuis son étage** : chaque place d'où le frapper (la place qui le voit, celle sous lui, celle du
  corps à corps, celle de secours) est à son étage — ses étages, du haut au bas de son corps : une créature qui flotte à la
  hauteur d'une dalle en a deux. Le chemin pour y monter ou descendre, c'est la navigation.
* **Jamais un tir du haut d'un saut qu'un plafond arrête** (la place choisie, la recherche d'une place contre un ennemi en
  l'air, le saut pour tirer sur place).
* **Les ennemis d'une mission** : ceux de son étage d'abord, le plus proche ; un d'un autre étage seulement si le graphe de
  navigation l'y mène (`Navigator::reaches`), sinon il est laissé (il ne le voit ni ne le blesse). Celui d'un autre étage frappé
  au plan précédent passe avant les autres d'autres étages (sans quoi, au premier essai, un éclat stellaire à la hauteur d'une
  dalle des Ruines était donné puis repris d'un plan à l'autre : le départ 1 restait à 30 %), jamais avant un de son étage (au
  deuxième essai, gardé avant tout, un éclat sous la dalle laissait debout l'écho de la Sentinelle qui tirait sur eux au
  pressoir du 3e étage du Cadran : le raid simulé invincible restait à 48 %). **Les embuscades** : un ennemi de son étage
  d'abord. **Les gardes d'une défense** : à l'étage de son mécanisme, jamais sur la corniche sous sa dalle.
* **Qui tient une plaque la défend** : sur sa plaque, il tire sur les créatures de son étage à moins de 240 px qu'une vague
  atteint (« défend sa plaque »), sans en descendre. Sans tir à travers les dalles, les renforts des plaques du 5e étage
  prenaient leurs porteurs l'un après l'autre (au premier essai, les départs 2 et 5 des Archives : 65,9 et 69,4 min).
* **Inchangé** : après 4 s sans un pas vers sa cible (`Bot::shootFor`), il la frappe d'où une vague l'atteint, comme avant ;
  les combats de gardien (arènes sans étages) et les mondes d'Asterion ne changent pas.

### Le vestiaire (code commun : `game/raid/nav/Pilot.cpp`, `game/raid/RaidBots.cpp`)

Mesurés à nouveau, les départs 1 et 2 des Ruines finissaient la réparation, puis restaient au vestiaire jusqu'à la fin des
80 min (« Sortie vers Arène du Pèlerin » ; le départ 1 déjà avant ce correctif). Un joueur simulé, passé seul au vestiaire avant
les autres, y tenait seul la plaque « Prêts » (tous les joueurs présents : lui) et partait seul dans l'arène ; les autres,
arrivés ensuite, allaient vers le passage, sa porte ouverte, sans jamais l'atteindre :

* la navigation garde ses joueurs hors de la plaque d'un passage de groupe (2.78, `docs/RAIDS.md`), et cette plaque est le
  seul chemin vers la porte. **Une plaque déjà tenue redevient un sol** : ils la traversent ;
* ils se regroupaient ensuite près du passage, chacun à sa place, et la place d'un joueur pouvait être de l'autre côté : il
  sautait par-dessus le passage et restait là, sans élan pour revenir, et les autres l'attendaient. **Une plaque déjà tenue,
  personne ne se regroupe** : chacun entre dans le passage (il les prend un à un) et rejoint l'arène.

Rien d'autre ne change : sans plaque tenue avant leur arrivée, les parties sont les mêmes au pas près (la Forge et la Serre,
rejouées avec et sans ces deux changements : les mêmes minutes).

### Le balcon du puits (code commun : `game/raid/nav/Pilot.cpp`)

Mesuré à nouveau, le départ 3 des Archives finissait la réparation en 33 min, puis les 8 joueurs simulés allaient et venaient
au 4e étage jusqu'à la fin (« Sortie vers Arène du Bibliothécaire », 47 min). Le plus court chemin vers le portail passe par la
descente du balcon du puits que le jeu garde au sol (§20 : sortie de sa trace avant de quitter le sol, elle est mise de côté
3 s) ; 3 s plus tard, à mi-chemin du long chemin par les escaliers, c'était de nouveau le plus court, et ils y retournaient,
par la même descente ou celle d'à côté (le chemin part du nœud où il se tient, à 16 px près). **Une descente ratée de nouveau
au même endroit dans les 3 min** (un nœud du même sol à moins de 64 px) **met de côté toutes les descentes de cet endroit pour
3 min** : le long chemin a le temps de les descendre.

### Mesure

8 joueurs simulés « Confirmé » qui peuvent tomber et se relèvent entre eux (`COSMIC_HORLOGER_MORTAL=1`, 80 min de jeu au plus) :
le temps jusqu'à la chute du gardien (arène atteinte + combat) ; « — » : pas fini en 80 min.

| Monde (départ des joueurs simulés) | Avant | Après | Après : arène atteinte / combat |
|---|---|---|---|
| Archives 0 | 46,1 min | 45,9 min | 39,5 min / 386 s |
| Archives 1 | 46,4 min | 40,2 min | 33,7 min / 387 s |
| Archives 2 | 44,2 min | 52,1 min | 45,7 min / 382 s |
| Archives 3 | 34,8 min | 36,8 min | 29,9 min / 414 s |
| Archives 4 | — (57 %, le pressoir du 4e étage) | **40,3 min** | 33,9 min / 383 s |
| Archives 5 | 29,0 min | 44,7 min | 38,2 min / 390 s |
| Ruines 0 | 49,5 min | 43,2 min | 38,3 min / 295 s |
| Ruines 1 | — (réparées en 36 min, le vestiaire) | **43,6 min** | 39,1 min / 267 s |
| Ruines 2 | 58,4 min | 45,0 min | 40,9 min / 249 s |
| Cadran 0 | 43,8 min | 46,2 min | 41,2 min / 297 s |
| Serre 0 | 41,1 min | 37,8 min | 29,8 min / 477 s |
| Glacier 0 | 67,1 min | 58,1 min | 50,4 min / 463 s |
| Forge 0 | 45,1 min | 41,6 min | 34,2 min / 444 s |

Avant : 11 parties finies sur 13 (de 29,0 à 67,1 min, 46,0 en moyenne). Après : les 13, gardien compris, de 36,8 à 58,1 min
(44,3 en moyenne). Deux départs sont plus longs (Archives 2 : + 7,9 min ; Archives 5 : + 15,7 min) : un ennemi d'un autre
étage se combat désormais depuis son étage, au prix du chemin pour y monter (non tracé en détail). Le raid simulé invincible
du Cadran (« horloger cadran simulated raid », graine 2026) atteint l'arène en 32,5 min (avant : 32,9 min), la Sentinelle
tombée en 299 s.

### Versions

Les joueurs simulés ne sont que des entrées (`InputFrame`) : `kSimulationVersion` (23), `kCoopSimulationVersion` (6),
`kRankingGeneration` (9), `TITAN_REVISION`, `HORLOGER_REVISION` (2) et les empreintes de référence ne changent pas ; aucune
carte n'est régénérée (`tools/levelgen` inchangé).

### Tests

`tests/test_raid_horloger.cpp`, « horloger bots (§21) » : le pressoir du 4e étage des Archives démarré, son écho d'Aurorax sur
la dalle du 4e étage et les 8 joueurs simulés posés sur la corniche de la salle du 3e : qui le vise depuis un autre étage n'y
reste jamais 10 s (avant le correctif : 151 s). Les raids simulés de la Serre et du Glacier prennent aussi
`COSMIC_HORLOGER_MORTAL`, `COSMIC_HORLOGER_MINUTES` et `COSMIC_HORLOGER_VERBOSE` (invincibles par défaut) ; la trace des Ruines
(`COSMIC_HORLOGER_TRACE=1`, à partir de `COSMIC_HORLOGER_FROM`) suit chaque joueur dans sa zone (le monde, le vestiaire,
l'arène), dit sa cible et son étage, les portes de chaque zone et les plaques ; celles des Archives et du Cadran commencent
aussi à `COSMIC_HORLOGER_FROM` (minutes), et `COSMIC_HORLOGER_FINE=<minute>` suit pas à pas le siège 0 des Archives pendant 6 s.

## 22. « Tester le raid » : les mêmes menus qu'Asterion, et « Simuler un raid complet »

ADMINISTRATION › Raids › « Tester le raid » a **les deux mêmes menus pour chaque raid du catalogue** (`data/raids/*.json`,
`game/raid/RaidCatalog`), aux mêmes places ; l'écran ne nomme aucun raid (`tests/test_admin_raids.cpp`). L'ancien menu à part
« Ouvrir le Dôme (test local) » n'existe plus : le Dôme est une entrée de la liste des branches.

### « Une zone »

Branche, Zone, Joueurs simulés (sans vous, 0 à 7), Phase de départ, Niveau des joueurs simulés, Difficulté, Inviter des
joueurs connectés…, Invincible (admin), **Joueurs simulés invincibles**, Lancer le test.

* **Branche** : les parties du raid choisi, dans l'ordre de son catalogue (`raid::Branch::ofParts`) : pour l'Horloger, ses six
  mondes, « LA MONTÉE VERS L'ATELIER », « L'INNOMMÉ » (son arène), puis **« Le Dôme »** (le `hub_name` de son catalogue :
  chaque monde ouvert s'y joue comme le test d'une zone, avec ces réglages). Seules les parties du raid choisi : les arènes
  d'essai des gardiens (`data/raids/essais`) ne sont plus dans la liste d'Asterion ; elles restent pour `--raid-test`.
* **Zone** : les zones de la partie (un monde : 1, le monde ; 2, l'arène de son gardien), son vestiaire, celui de son antre
  quand elle en a un ; le Dôme : « Le choix d'une partie (test local) ». Le combat du gardien est choisi par défaut.
* **Phase de départ** : 1 à 3 pour un gardien, 1 à 4 pour le Cœur d'Asterion, **1 à 7 pour l'Innommé** (sa routine le dit).
* **Joueurs simulés invincibles** : un réglage de test seulement (`RaidTestSetup::botsInvincible`, relayé avec les joueurs
  invités) ; jamais dans un vrai raid. Le Dôme n'invite personne (la ligne le dit : « choisissez d'abord une partie »).
* Chaque réglage est mesuré avant d'être placé : deux côte à côte seulement si leurs libellés et leurs valeurs tiennent à
  la moitié de la largeur, sinon chacun sur sa ligne ; une valeur trop longue même sur toute la largeur est raccourcie
  (« … ») ; la région défile quand le panneau est trop court.

### « Simuler un raid complet »

Joueurs du raid (vous compris) et la ligne des groupes, Niveau, Difficulté, Vitesse des groupes non regardés, Invincible
(admin), Joueurs simulés invincibles, Inviter…, Lancer la simulation, puis le texte qui le décrit (mesuré, coupé au panneau).
Le bloc `simulation` du catalogue dit la forme du raid : Asterion, 14 à 56 joueurs, **un groupe par branche** (inchangé,
`"finished": "wait"`) ; l'Horloger, **8 à 56 joueurs en groupes de 8 complets, le dernier le reste** (48 par défaut : 6 groupes
de 8 ; 52 : 6 de 8 et un de 4), `"finished": "move"` (un raid dont les parties sont partagées entre les groupes ; Horloger 7 :
un groupe fini va d'abord dans un monde que personne n'a commencé, puis les règles d'Asterion, ci-dessous).

Pour l'Horloger, `raid::RaidSimulation` (la même que pour Asterion) joue **tout le raid en local** :

* les groupes sont répartis sur les **six mondes** dans l'ordre des heures (le groupe k dans le monde k mod 6) ; ils
  réparent leur monde (missions, embuscades, réparation : les règles du monde, chaque groupe dans son instance) puis
  affrontent son gardien ; la **vie d'un gardien est partagée** par les groupes qui le combattent (la part de chaque
  instance, `GigabossRoutine::sharedOwn`, donnée aux autres comme le ferait le serveur) ;
* un monde réparé : « Monde réparé (n / 6) : {gardien} s'éveille » ; son gardien à terre : « {monde} : son gardien,
  {gardien}, est à terre (n / 6 gardiens) » (des textes justes pour chaque gardien, la Sentinelle comme le Jardinier) ;
  **Horloger 7** (ci-dessous, « Un monde libre d'abord ») : quelques secondes plus tard, le groupe qui l'a abattu part vers un
  monde qu'**aucun groupe n'a encore commencé** (« EN ROUTE · … a fini …, son gardien à terre : aucun groupe n'a encore
  commencé …, il y va ») ; s'il n'en reste aucun, ses joueurs deviennent **spectateurs** (« SPECTATEURS · … a fini le
  monde … », les règles d'Asterion, docs/RAIDS.md §55) ;
* un groupe **éliminé** regarde jusqu'à la fin du raid, sans retour ; sa place attend ; un groupe fini **spectateur** (tous
  les mondes pris) la **reprend telle quelle**, dans la même instance (« APPEL À L'AIDE · … reprend sa place : tout y reste
  comme il l'a laissé »), **même si d'autres groupes jouent encore dans ce monde** ; aucun : la place attend ;
* les six gardiens tombés, **tous les groupes gravissent la Montée**, puis l'atelier et **l'Innommé**, ses six premières
  phases dans l'ordre où les mondes ont été réparés (`RaidRun::setWorldOrder`) ; sa vie est **une seule pour tous** (les parts
  de toutes les instances additionnées) ; sa chute est la victoire ; **120 min** (le format du catalogue) écoulées avant, la
  défaite ;
* l'administrateur a sa place dans le groupe 1 ; depuis la pause, il **rejoint** un autre groupe (il y remplace un joueur
  simulé) ou le **regarde** ; l'onglet « Les mondes » du panneau du raid dit chaque monde (réparé à n %, gardien éveillé ou
  tombé, sa vie partagée, ses groupes) et la route finale (scellée, ouverte, vaincue) ;
* comme pour Asterion : rien n'est envoyé, aucun résultat, aucune récompense ; même commandes, même raid (l'empreinte
  d'Asterion ne change pas : ce qui est propre au raid 2 n'y entre qu'en mode « move »).

### Un monde libre d'abord (`HORLOGER_REVISION` 7)

Avec l'Horloger 6, un groupe qui avait abattu le gardien de son monde devenait spectateur aussitôt : avec moins de groupes que
de mondes (16 joueurs : 2 groupes pour 6 mondes), les quatre autres mondes n'étaient jamais commencés et le raid ne pouvait
pas finir. Désormais :

| Un groupe a abattu le gardien de son monde | Ce qui se passe |
|---|---|
| Un monde qu'**aucun groupe n'a commencé** reste (aucune instance de l'événement, quel que soit le clan ; son gardien debout) | le groupe entier y va, dans une instance neuve, depuis le début du monde : **le premier dans l'ordre des heures** (le catalogue) ; plusieurs groupes finis en même temps : le plus tôt fini d'abord, chacun le suivant |
| **Tous les mondes sont pris** (commencés, en jeu ou finis) | ses joueurs deviennent **spectateurs** ; ils reprennent la place d'un groupe éliminé (la relève telle quelle de l'Horloger 6) |

Tant qu'un monde libre reste, un groupe fini ne relève personne : il va d'abord dans ce monde ; la place du groupe éliminé
attend un spectateur. Un groupe éliminé ne revient jamais. Asterion ne change pas (ses groupes gardent leur branche).

* **Le serveur** (`server/src/raidHorloger.ts`) : `freeWorldOf` (le premier monde sans aucune instance dans l'événement, son
  gardien debout) et `sendToFreeWorld` : l'instance du groupe y est créée **seulement si ce monde n'a encore aucune instance**
  et si le groupe n'en a pas de plus récente (deux groupes finis au même moment prennent deux mondes ; jamais deux mondes pour
  une même chute), ses placements suivent (journal « monde_libre »). Le serveur l'envoie lui-même à la chute du gardien
  (`raidWipe.ts answerCalls`, avant les appels à l'aide, les clans dans l'ordre où ils sont entrés dans ce monde) et au
  prochain `…/horloger/worlds/{monde}/join` d'un de ses joueurs ; un joueur d'un groupe envoyé quelque part (relève ou monde
  libre) y entre quel que soit le monde demandé. `GET …/watch` le dit (`group.free_world`). Aucune migration.
* **Le jeu** : un groupe fini voit « UN MONDE LIBRE — votre groupe repart » (« Aucun groupe n'avait encore commencé … ») et
  rejoint ce monde par la route du Dôme ; tous les mondes pris, « MONDE TERMINÉ — vous devenez spectateurs ».
* **La simulation** (`raid::RaidSimulation::freeWorld`, `dispatch`) : les mêmes règles, `kSpectateAfter` (5 s) après la chute
  vue par ses joueurs ; l'administrateur assis dans le groupe part avec lui.
* **Versions** : `HORLOGER_REVISION` **7** (`tools/levelgen/raid_horloger.py`, `data/raids/horloger/horloger.json`,
  `server/src/raidHorloger.json`) ; aucun monde ne change ; `kSimulationVersion`, `kRankingGeneration`,
  `kCoopSimulationVersion` et `TITAN_REVISION` inchangés.
* **Tests** : `tests/test_raid_sim_rules.cpp` (« Horloger 7 » : 2 groupes, 6 mondes — la Forge d'abord, puis le Cadran pris,
  l'autre groupe spectateur qui relève le groupe éliminé), `server/test/raidRelief.test.ts` (le monde libre par `join` et à
  la chute, deux groupes dans deux mondes, la relève seulement quand tous les mondes sont pris).

### Mesure

`COSMIC_RAID_SIM_BENCH=1 COSMIC_RAID_SIM_RAID=horloger COSMIC_RAID_SIM_PLAYERS=48 COSMIC_RAID_SIM_SKILL=2
COSMIC_RAID_SIM_INVINCIBLE=1` (48 joueurs simulés « Expert » **invincibles**, 6 groupes de 8, Release, sans affichage) : tout
le raid joué de bout en bout, **victoire en 44:14 de jeu** (19 min 24 s de calcul). Mondes réparés de 22:31 (Archives) à
32:11 (Forge) ; gardiens à terre de 29:33 (Jardinier) à 40:04 (Forgeron-fourneau) ; 8 trajets « EN ROUTE » (le Glacier et
la Forge, les plus longs, aidés par les groupes finis) ; la Montée ouverte à 40:04, les six groupes dans l'atelier vers 41:10,
l'Innommé à 25 / 50 / 75 % à 42:30 / 43:04 / 43:34, vaincu à 44:14 ; 135 sauvetages du test (un joueur simulé coincé remis
sur son chemin). Cette mesure date des règles de l'Horloger 5 (les groupes finis allaient aider ailleurs) ; elle n'a pas été
refaite avec celles de l'Horloger 6 ni de l'Horloger 7. Avec 16 joueurs (2 groupes, la Serre et le Glacier), la Serre est réparée en 23:27 et son groupe entre dans
l'arène du Jardinier à 24:07. Des joueurs simulés **qui peuvent tomber** n'ont pas été mesurés sur le raid entier (le §21
mesure chaque monde seul).

### Les fiches, seulement pendant un événement mondial

Côté joueurs (CLANS › RAIDS › Fiches, STATISTIQUES › Boss, la fiche ouverte depuis une affiche…), les fiches de l'Horloger
(ses six gardiens et **l'Innommé**) n'apparaissent que si le serveur publie un événement mondial de ce raid, programmé,
inscriptions ouvertes, imminent ou en cours (`raids::raidsWithWorldEvent` sur la liste `world` de `GET /api/v1/raids`) ; sans
lui, la liste reste « FICHES D'ASTERION ». Hors ligne : seulement si le dernier état connu (mis en cache) en a un ; jamais de
donnée inventée. Les administrateurs les ouvrent toujours depuis ADMINISTRATION › Raids (l'affiche du raid › « Fiche du
raid › » : un aperçu, `makeRaidSheets(…, preview = true)`), comme les captures `--raid-sheets`.

**La fiche de l'Innommé** (`data/raids/horloger_sheets.json`, le monde « ATELIER DE L'HORLOGER ») : même format que les
autres, chaque nombre lu dans ses règles (`metadata.raid.gigaboss` de `data/raids/essais/innomme/zone_1.json`) : ses sept
phases (une par monde réparé, puis la dernière seconde), ses neuf mécanismes (« Hors du temps », « Une loi par monde réparé »,
la loi de chacun des six mondes, « La dernière seconde »), son cœur (« Où frapper »), ses statistiques, son portrait (sa
définition `data/enemies/innomme.json`).

**Le serveur** : depuis la 2.135, `HORLOGER_PUBLIC` vaut `true` (`server/src/raidHorlogerCatalog.ts`) : un administrateur
publie un événement de l'Horloger comme ceux d'Asterion, et les joueurs voient ces fiches tant qu'il est programmé, imminent
ou en cours.

### Chaque écran d'un événement suit son raid

« Dans les fiches n'afficher que les boss du raid actuel » : un événement de l'Horloger ne montre plus rien d'Asterion.
Le raid d'un événement est son champ `raid` (`GET /raids`, `GET /raids/events/{id}`) ; les réponses qui ne le donnent pas
(classement mondial, résultats) le reprennent des réponses gardées en cache (`raids::raidOfEvent`, `raidOfEventKnown`) — jamais
deviné : inconnu, le titre se passe du nom du raid.

* **La liste des fiches** (`ui/screens/RaidSheetsScene`, `raid::sheetIdsOf`) ne tient que les boss d'**un** raid : « FICHES
  D'ASTERION » (le titan, ses sept Gigaboss, son cœur) ou « FICHES DE L'HORLOGER » (ses six gardiens et l'Innommé). Ouverte
  depuis un événement (sa carte, sa fiche › « Fiches ») : le raid de l'événement (`makeRaidSheetsOf`) ; depuis une fiche
  précise (carte d'une branche, aperçu des administrateurs) : le raid de cette fiche. Sans raid nommé (onglet pas encore lu)
  et deux raids montrés : un onglet par raid au-dessus de la liste (« Asterion », « L'Horloger », boutons mesurés, clavier,
  manette, souris). L'onglet « Lieu et récompenses » n'a pas changé.
* **La carte de CLANS › RAIDS** : « Fiches de L'Horloger » (largeur mesurée), « Revoir la cinématique » joue « LE
  BALANCIER » (le film qui présente la montre près de Lyse, le vieil horloger et les six mondes avec l'ombre de leur
  gardien ; il n'y a pas d'autre film d'ouverture de l'Horloger, ses quatre « Films de l'Horloger » sont sa fin), et à la
  place du titan **le Dôme** (`ui/screens/HorlogerFigure` : le mécanisme vivant de `DomeArt`, sans texte) dans l'état réel de
  l'événement : avant son début, le Dôme du départ (chaque monde qui a sa carte ouvert, rien de réparé, gardiens endormis,
  l'Innommé scellé) ;
  en cours ou fini, celui du serveur (`GET /raids/events/{id}/horloger`, redemandé chaque minute pendant l'événement) ;
  sinon le mécanisme seul. Pendant l'événement, un clic (Entrée, A) ouvre le Dôme de l'événement. Le nombre de groupes du
  clan suit la règle de l'Horloger (groupes de 8 complets, pas de minimum de 14 : `raids::clanGroupsFor`).
* **La fiche de l'événement** : le Dôme à la place du titan, « Le Dôme » à la place de « Carte du titan », « chaque groupe
  choisit son monde dans le Dôme de l'Horloger », « jusqu'à 7 groupes de 8 joueurs », les groupes du clan refaits comme le
  serveur les forme pour l'Horloger (les mêmes joueurs dans le même ordre, par 8 complets, sans branche ni chef de groupe :
  `raids::groupsForRaid`), pas d'avertissement « 14 inscrits », pas de film d'Asterion à la première visite.
* **Classement mondial, résultats** : « Classement mondial · L'Horloger », « Résultats du raid — L'Horloger ».
* **Le combat** : pas de « LE DÉVOREUR DE MONDES » à la première entrée dans un monde de l'Horloger, pas d'« ENCORE UN TOUR »
  (Asterion debout) à sa défaite : l'écran de fin directement.

Pas encore suivi : la **fiche récapitulative** d'un clan (`RaidRecapScene`, `server/src/raidRecap.ts`) reste construite sur
les parties du titan ; le serveur, lui, donne encore à un événement de l'Horloger les sept groupes d'Asterion dans
`GET /raids/events/{id}` (la fiche les refait) et le minimum de 14 dans `my_clan`.

### Versions

Aucune règle d'une partie réelle ne change : `kSimulationVersion`, `kRankingGeneration`, `HORLOGER_REVISION` et les empreintes
de référence restent les mêmes ; « Joueurs simulés invincibles » ne touche que les tests.

### Tests

`tests/test_raid_sim_rules.cpp` (« raid simulation (raid 2) ») : les groupes du catalogue (8 complets, le dernier le reste),
un groupe dont le gardien est tombé part aider le monde qui a le moins de groupes, les six tombés : tous à la route finale,
l'ordre des phases de l'Innommé, la même empreinte pour les mêmes pas, un test relayé (son raid, ses bornes, ses groupes).
`tests/test_gigaboss_stats.cpp` : les deux menus mesurés pour chaque raid du catalogue (1280 × 720 et 1920 × 1080, français et
anglais : rien hors de sa région ni sur un autre réglage, chaque libellé et chaque valeur dans sa place, le texte sous les
réglages, les mêmes réglages aux mêmes places pour chaque raid), et les statistiques des fiches de l'Horloger.
`tests/test_raid_innomme.cpp` (« innomme sheet ») : sa fiche, et les fiches montrées seulement avec un événement publié.
`server/test/raidTests.test.ts` : un test relayé de son raid complet (8 à 56 joueurs, groupes de 8, un raid inconnu refusé).
Mesure : `COSMIC_RAID_SIM_BENCH=1 COSMIC_RAID_SIM_RAID=horloger` (le banc du §41 de [RAIDS.md](RAIDS.md)).

## 23. Le Dôme, un mécanisme vivant

Le Dôme n'était que des formes (des cartes plates posées sur un cercle de traits : rien ne bougeait, l'avancement ne se
lisait qu'en petit texte, l'Innommé n'était qu'un mot dans un cadre). Il est désormais dessiné comme la maquette validée :
**uniquement des textures, des animations et des lumières douces**, aucune forme brute (rectangle, ligne, anneau…).
Affichage seulement : la simulation, le serveur et les règles du raid ne changent pas.

### Ce qu'il montre (`ui/screens/DomeArt.h`, `DomeStage`)

La scène tient dans une fenêtre aux proportions de la maquette (888 × 740 unités, `horlogerdome::Layout::stage` et `unit`),
à gauche de l'écran ; tout s'y place en unités de la maquette, puis à l'échelle de l'écran.

* **Le fond** : une nuit (`ui/raids/dome/ciel.png`), les étoiles des films (`stories/horloger/etoiles.png`, un second voile
  qui dérive et scintille), les étoiles filantes (`filantes.png`) qui traversent, un halo de la couleur de chaque monde,
  six **rouages** des films (`horloger_engrenage_*`) qui tournent dans les coins, chacun à sa vitesse et dans son sens.
* **Le balancier** et son **échappement** (`horloger_echappement`, clip `regle`) en haut à droite : la tige et la boule se
  balancent (± 0,12 rad, une seconde par aller), une lueur sous la boule.
* **Le cadran** de laiton (`cadran.png` : lunette, guillochage, 60 traits, chiffres romains), ses **rayons** qui tournent
  lentement, et sur sa jante **l'arc de chaque monde** à son heure, rempli de sa couleur selon sa réparation
  (`horloger_dome_jante`, 24 pas).
* **Les aiguilles** : celle des heures suit **la réparation des six mondes** (sa moyenne : 0 % à midi, 100 % un tour), elle
  respire à peine ; celle des minutes avance d'un cran chaque seconde (un pas adouci).
* **Six portails** à leurs heures : derrière leur verre, l'image du monde (celle des films, `monde_<dossier>.png`) qui
  dérive, trois remous de sa couleur qui tournent, et **son gardien** tiré de sa propre feuille (clip `idle`) : endormi
  (assombri, il respire lentement), **éveillé** (en pleine lumière, plus vite, une lueur rouge sous lui et un anneau
  d'alerte qui bat), **tombé** (gris, immobile). Autour : la lunette, la piste et **la jauge de réparation** (du haut, dans
  le sens des aiguilles, 40 pas) ; à 100 % un halo doré qui pulse, avant une étincelle à la tête de la jauge. Le monde choisi
  est un peu plus grand, entouré d'un anneau pointillé doré qui tourne. Un monde **fermé** a son iris clos, son image
  éteinte, et rien n'en sort.
* **Les particules de sa loi du temps** (au plus 14 par monde, jamais d'un monde fermé) : feuilles de la Serre (projetées
  tant que les lianes poussent trop vite), neige du Glacier (au ralenti), braises de la Forge, pierres des Ruines (qui
  remontent, puis retombent une fois la loi calmée), pages des Archives (figées entre deux secondes), petits rouages du
  Cadran (dans un sens puis l'autre). Une loi calmée (réparé à 100 %) change le mouvement.
* **La Montée** au centre : la couronne des films, une colonne de lumière, **14 marches** en spirale qui tournent, allumées
  **une par part de gardien tombé** (arrondi de tombés / 6 × 14), toutes quand la route est ouverte. Au sommet : scellée,
  l'Innommé dans l'ombre derrière **le sceau des six** (six segments, chacun de la couleur de son monde quand son gardien
  est tombé, gris sinon) ; les six tombés, la **faille** s'ouvre, l'Innommé y attend (sa feuille, en couleurs) et une
  colonne de lumière descend du dôme ; repoussé, la faille se referme sur une lumière calme.
* **Les étiquettes** : à côté de chaque portail (à leurs places de la maquette), le nom du monde et son état (« réparé à
  40 % », « gardien éveillé · 53 % », « réparé · gardien tombé », « fermé · prochaine étape ») ; au pied de la Montée,
  « scellée · 2 / 6 gardiens tombés », « ouverte · l'Innommé attend » ou « ouverte · l'Innommé repoussé ». Chacune est
  mesurée dans la langue affichée, jamais plus large que sa place (`fit` : réduite jusqu'aux trois quarts, puis « … »).
* Une poussière dorée qui monte, une **vignette** qui assombrit les bords, le cadre de la fenêtre.

À droite, **la liste** des six mondes et de la Montée (sa pastille, son nom, son état court : « réparé à 40 % »,
« gardien éveillé », « gardien tombé », « fermé » ; « scellée · 2 / 6 », « ouverte », « repoussé »), puis **la carte** du
monde choisi : sa loi du temps (sur deux lignes si besoin), sa réparation et sa jauge, son gardien, ses missions et qui les a
faites, et ses boutons (« Retour », « Entrer dans le monde » ; au centre « Gravir la Montée » et, dans le test local,
« Marquer les six gardiens tombés (test) »).

**Tout vient de l'état du Dôme** (`raid::DomeState` : celui du serveur, ou celui du test local) : réparation, gardien,
monde ouvert ou fermé, gardiens tombés, route ouverte (`finalOpen`, jamais déduite), Innommé scellé, ouvert ou repoussé.
Rien n'est inventé ; les particules et la poussière ont leurs propres tirages (jamais ceux du jeu) et ne touchent à rien.

**Clavier, manette, souris** : pointer un portail ou le centre le choisit ; Entrée / A sur un portail, le centre ou une ligne
de la liste le choisit **et passe sur « Entrer »** (un second appui entre) ; les lignes de la liste se choisissent au clavier,
à la manette ou d'un clic (pas en les survolant, pour qu'aller vers « Entrer » ne change pas le monde choisi) ; Échap / B :
retour.

**Performance** : le cadran, ses rayons, la vignette et le ciel sont des images toutes faites ; les portails découpent
l'image du monde et le gardien en bandes au cercle du verre (pas de forme, pas de cible de rendu) ; environ 800 dessins par
image, quelques textes mis en cache.

### Les images (`tools/assetgen/characters/horloger_dome.py`)

Générées (numpy, déterministe ; `--check` compare au dépôt, `--review fichier.png` une planche) :
`animations/horloger_dome_pieces` (moyeu, boule, pastille, point, feuille, braise, pierre, marches allumée et éteinte, segment
et cœur du sceau, colonne, tige, et les neuf-tranches `fond`, `bord`, `bord_fort`, `cadre`), `horloger_dome_anneaux`
(lunette, ombre, remous, piste, halo, alerte, sélection, iris), `horloger_dome_jauge` (40 pas), `horloger_dome_jante` (piste
et 24 pas, pivot au centre du cadran), `horloger_dome_aiguilles`, `horloger_dome_faille` (48 images) ; et les images fixes
`ui/raids/dome/cadran.png`, `rayons.png`, `vignette.png`, `ciel.png`. Le reste vient des films (`stories/horloger/`) et des
feuilles des gardiens.

### Versions

Affichage seulement : `kSimulationVersion`, `kRankingGeneration`, `HORLOGER_REVISION`, les empreintes et le serveur ne
changent pas ; aucune carte n'est régénérée.

### Tests

`tests/test_horloger_dome.cpp` : aucune forme brute dans `HorlogerDome.cpp` ni `DomeArt.cpp` ; chaque feuille, clip et image
dessinés existent (les gardiens avec leur `idle`, six sortes de particules), les feuilles sont la sortie de leur générateur ;
ce qui est dessiné suit l'état (marches allumées, sceau, route ouverte seulement quand les six sont tombés : cinq ne suffisent
pas) ; étiquettes, liste et carte sans chevauchement, dans la scène et le panneau, à 1280 × 720 et 1920 × 1080, en français et
en anglais (chaque étiquette garde ses deux lignes entières) ; les particules restent bornées, aucune d'un monde fermé ; la
scène dessine le test local scellé puis les six tombés. Les tests du §1 (`horloger Dôme`, `innomme Dôme`) passent toujours.

Captures (sans fenêtre) : `--horloger-dome --horloger-state six` (les six tombés), `--horloger-state horloger_serre=0xffffffff`
(la Serre réparée, son gardien tombé), avec `--width`, `--height` et `--lang en`.

## 24. Les arènes et les vestiaires de la maquette (`HORLOGER_REVISION` 3)

La maquette validée par le propriétaire (« Arènes de l'Horloger ») redessine **les sept arènes des gardiens** et **leurs sept
vestiaires**. Tout passe par `tools/levelgen` (jamais un JSON à la main) ; le format des arènes ne change pas : 200 tuiles de
large depuis `ax0`, le sol à la rangée 62, leurs étages aux mêmes rangées (6, 12, 18, 24 tuiles au-dessus du sol), un seul
étage au sens du §17 (une arène n'a pas de grille). `tools/levelgen/horloger_arenas.py` porte ce que les sept partagent : une
rangée y de la maquette (tuiles de 32 px) est la rangée 2·y du jeu ; un x de la maquette est **étiré** entre ses murs et ceux
de l'arène (`stretch`) ; une forme courbe est un escalier de rectangles (`bands`), la voûte en ogive (`ogive`). Aucune règle de
combat ne change hors ce qui est dit ci-dessous ; ce qui ne fait que se voir est du décor (textures et sprites, jamais une
forme brute).

### Les arènes

| Gardien (monde) | La forme de la maquette | Ce qui change pour le combat |
|---|---|---|
| Jardinier (Serre) | une grande serre sous un toit de verre en ogive (métal ancien) ; ses étages sont onze **jardinières** de racines aux rangées des étages, lianes dessous ; vitres, rais de lumière, rouages de son ressort dans le faîte | ses remontoirs : deux sur les jardinières basses (1er étage, à 18 tuiles des murs), deux sur celles du 4e (à 68 tuiles) ; **ses ronces n'ont plus que 64 px de haut** (le sol : à 216 px, elles couvraient les jardinières des remontoirs) ; il part de 111 tuiles de son mur ouest |
| Colosse de givre (Glacier) | un **sablier de glace** : deux bulbes en marches de glace sous leur neige, joints par **un col au-dessus de sa tête** (rangées 26 à 31, à 71 tuiles des murs ; le bas des épaules à 560 px, sa tête à 572 px) ; corniches de glace le long du bulbe bas ; piliers dorés aux lèvres du col, sabliers dont le sable d'or coule | ses balanciers : les bas à 22 tuiles des murs (1er étage), les hauts à 41 tuiles, 36 tuiles au-dessus du sol ; les orbes de sa phase 3 à 40 tuiles des murs, 38 tuiles plus haut |
| Forgeron-fourneau (Forge) | un **amphithéâtre de basalte** : quatre gradins de chaque côté (24, 18, 12 et 6 tuiles) jusqu'à la fosse du fourneau, l'entrée sous les gradins ouest ; la gueule du fourneau, son balancier derrière lui, marteaux-pilons, tapis | les gradins sont ses étages (ni corniches ni appuis) ; **la tenaille compte jusqu'à 760 px** (420 avant) : on le prend entre les deux gradins les plus bas ; ses orbes sur les gradins |
| Pèlerin (Ruines) | une **colonnade brisée à ciel ouvert** : colonnes et arche coupée de pierre du sanctuaire, derrière le combat (sans collision), des corniches sur leurs sommets ; deux îlots flottants ; une grande aiguille du ciel qui tourne à rebours (on peut la monter, H17) ; un cadran solaire dont l'ombre recule | il part de 130 tuiles de son mur ouest ; ses étages aux mêmes rangées. Au premier essai, colonnes pleines : 3 victoires sur 3 mais 387 s et 16 à 24 morts (il restait coincé entre une colonne et une souche, l'appât ne l'en tirait plus) : les colonnes passent derrière |
| Bibliothécaire (Archives) | une **nef haute** de pierre du sanctuaire : des mezzanines le long des rayonnages (1er et 2e étage), des échelles roulantes, la rosace qui tourne au-dessus de lui, des vitraux, des pages figées en vol, de l'encre au sol | son milieu reste ouvert (ses pages figées sont le chemin vers sa tête) : des appuis près des mezzanines seulement |
| Sentinelle (Cadran) | un **octogone** de métal ancien aux angles coupés ; des passerelles dorées en zigzag le long des murs ; horloges murales, rouages du mouvement | **ses douze cases** : 12 tuiles chacune à partir de 28 tuiles de son mur ouest (16 tuiles depuis 4 avant) ; son grand cadran derrière le combat (centre 32 tuiles au-dessus du sol, rayon 24) ; elle part du milieu. Au premier essai, sans appuis au milieu : 2 victoires sur 3 (419 s), ses balayages prenaient ceux du milieu : les appuis de chaque étage y sont rendus |
| Innommé (atelier de l'Horloger) | **l'établi de l'Horloger** : murs et voûte d'obsidienne, une planche de métal de forge pour sol, les corniches des niches et des mécanismes ; derrière lui, la **montre géante ouverte**, arrêtée sur sa dernière seconde (l'aiguille rouge tremble sans passer), son couvercle, des fils d'or ; **les six niches des mondes** sur leurs corniches | ses plaques : les colonnes et les sceaux au sol, les quatre mécanismes aux places de la maquette (deux au sol, deux sur les corniches à 18 tuiles) ; leurs mains là |

Les niches de l'atelier s'allument l'une après l'autre (un cycle à elles, 24 s) : les accorder à la loi de la phase en cours
demanderait à l'écran de combat (`ui/screens/RaidGameScene.cpp`) de les piloter.

### Les vestiaires (`VESTIAIRES`, `vestiaire_shell()` et `vestiaire_decor()` de `raid_horloger.py`)

Leur fonction ne change pas : les 19 tablettes sur leurs corniches à 3 et 6 tuiles (`raid_armory.check_reach`), la plaque
« Prêts » (tous les joueurs présents), la porte, les passages. Changent, d'après la maquette : le sol, les murs (l'est
au-dessus du passage) et le plafond, le style des corniches, la couleur de la lumière de la plaque, les effets dans l'air et le
décor (à leurs places de la maquette au bout de la salle ; ses motifs le long de toute la salle).

| Monde | Sol | Murs et plafond | Corniches | Plafond | Décor |
|---|---|---|---|---|---|
| Serre | racines | métal givré | glace | 5 voûtes par 70 tuiles (rangée 6, + 2,6) | vitres sous les voûtes, lianes, rais de lumière ; feuilles et spores |
| Glacier | glace (glissante) | roche enneigée | pont de neige | dents (rangée 5,2, 1,4 plus bas toutes les 1,4 tuile) | deux grands sabliers (x 92 et 118), deux petits, stalactites ; neige lente et poussière d'or |
| Forge | pierre du sanctuaire | métal de forge | pont des ruines | 6 voûtes (rangée 6, + 2,2) | deux enclumes, deux fourneaux qui rougeoient (x 102 et 120), chaînes, braseros ; braises et cendre |
| Ruines | pierre des ruines | pierre du sanctuaire | corniche technique | dents (4,8 ; 1,2 ; toutes les 3 tuiles) | colonnes brisées sans collision (dont x 88, 98, 108, 119), lueur mauve ; spores |
| Archives | pierre du sanctuaire | pierre des ruines | corniche technique | 5 voûtes (6,4 ; + 3) | rayonnages tout du long, vitraux en ogive, pages figées en vol ; poussière d'or |
| Cadran | métal ancien | pierre du sanctuaire | branche | 7 voûtes (6 ; + 2) | horloges murales (dont x 94 et 116), rouages ; poussière d'or |
| Montée | roche de nébuleuse | métal de forge | grille à chaînes | plat (rangée 5) | grands rouages (x 92, 100 et 118), un balancier (x 109) ; motes mauves |

La porte du vestiaire garde son objet (`door`) ; son allure propre à chaque monde (la serre, le sablier, le fourneau…) et le
court film d'entrée de chaque arène viennent du travail des transitions et des films, sous la même révision.

### L'atlas de décor `horloger_decor`

`tools/assetgen/environment/decor_horloger.py` (`generate.py decor_horloger`) écrit `assets/sprites/decor/horloger_decor.png`
et `.json` (le format des atlas des planètes, 1024 px de large), le laiton des films de l'Échappement
(`story_horloger_art.py`) : trois rouages qui tournent, la vitre et le rai de lumière de la serre, le sablier et le pilier doré
du glacier, la gueule du fourneau, son balancier, le marteau-pilon et le tapis de la forge, le cadran solaire des ruines, le
rayonnage, la rosace, le vitrail, la page et l'encre des archives, l'horloge murale du cadran, la montre ouverte, son couvercle,
le fil d'or et les six niches de l'atelier. Il est chargé avec les autres (`DecorAtlas::builtinAtlases()`, que
`AssetCatalog` relit ; `DECOR` de `levelkit.py`) et vérifié par `validate.py` ; `tools/assets/code_refs.py` et
`asset_versions.py` sont à jour.

### Mesure

Le banc des gardiens (`COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=<gardien> COSMIC_GOAT_SEEDS=<n> cosmic_tests "raid GOAT bench"`,
leur arène d'essai, 8 joueurs simulés « Expert », sans invincibilité) :

| Gardien | Avant (sections précédentes) | Après |
|---|---|---|
| Jardinier | 7 / 8, moyenne 363 s | **3 / 3**, 308 à 343 s (moyenne 322 s), 8 à 9 morts |
| Colosse de givre | 6 / 6, moyenne 456 s, 9 à 26 morts | **5 / 5**, moyenne 604 s, 11 à 35 morts (le premier sablier, son col plus bas : 2 / 5) |
| Forgeron-fourneau | 8 / 8, moyenne 433 s, 4 à 11 morts | **3 / 3**, moyenne 402 s, 6 à 11 morts |
| Pèlerin | 8 / 8, moyenne 281 s, 4 à 9 morts | **4 / 4**, 266 à 301 s (moyenne 278 s), 5 à 7 morts |
| Bibliothécaire | 6 / 6, moyenne 370 s | **3 / 3**, 364 à 527 s (moyenne 451 s), 0 à 2 morts |
| Sentinelle | 8 / 8, moyenne 313 s, 15 à 28 morts | **4 / 4**, 273 à 314 s (moyenne 294 s), 8 à 15 morts |
| Innommé | 6 / 6, moyenne 705 s, 0 à 9 morts | **3 / 3**, 570 à 582 s (moyenne 576 s), 5 à 13 morts |

Les raids simulés des six mondes (« horloger simulated raid », « horloger forge / ruines / cadran simulated raid » : 8 joueurs
simulés, le monde, son portail, **son vestiaire refait** et son arène) finissent tous, leur gardien tombé. Avec des joueurs
simulés « Confirmé » qui peuvent tomber (`COSMIC_HORLOGER_MORTAL=1 COSMIC_HORLOGER_MINUTES=80`, le départ 0 de chaque monde ;
« avant » : le tableau du §21) :

| Monde | Avant : arène atteinte / combat (total) | Après : arène atteinte / combat (total) |
|---|---|---|
| Serre | 29,8 min / 477 s (37,8 min) | 29,8 min / 371 s (**36,0 min**) |
| Glacier | 50,4 min / 463 s (58,1 min) | 50,4 min / 546 s (**59,5 min**) |
| Forge | 34,2 min / 444 s (41,6 min) | 34,2 min / 377 s (**40,5 min**) |
| Ruines | 38,3 min / 295 s (43,2 min) | 38,3 min / 291 s (**43,2 min**) |
| Archives | 39,5 min / 386 s (45,9 min) | 39,5 min / 462 s (**47,2 min**) |
| Cadran (graine 2026) | 41,2 min / 297 s (46,2 min) | 41,2 min / 325 s (**46,6 min**) |

L'arène est atteinte à la même minute qu'avant : le vestiaire refait ne retient personne (le sol de glace du Glacier
compris) ; les six gardiens tombent, de 36,0 à 59,5 min en tout.

### Versions

`HORLOGER_REVISION` **3** (`raid_horloger.py`, `horloger.json`, `server/src/raidHorloger.json`) ; la révision de chaque monde
passe d'un cran (Serre 3, Glacier, Forge, Ruines, Archives et Cadran 2 ; `MONTEE_REVISION` 2 ; chaque arène d'essai 2) :
l'empreinte `<révision du monde>.<HORLOGER_REVISION>` change, une instance ne mêle jamais deux cartes. Seule la géométrie
change (et la hauteur des ronces, la portée de la tenaille, les cases de la Sentinelle, des données des arènes) :
`kSimulationVersion` (23), `kCoopSimulationVersion` (6) et `kRankingGeneration` (9) ne changent pas ; aucune migration du
serveur.

### Tests

Les tests de chaque gardien (« raid Jardinier », « raid Colosse », « raid Forgeron », « raid Pèlerin », « raid
Bibliothécaire », « raid Sentinelle », « innomme ») relisent leurs arènes régénérées (leurs places, leurs plaques, leurs
cases) ; « raid GOAT (L'Horloger) » les fait gagner sans invincibilité ; « raid marks » (aucune forme brute) ; le catalogue
des assets et leurs versions ; `server/test/raidHorloger.test.ts` (les révisions des mondes).

## 25. Les films d'entrée des gardiens (HORLOGER_REVISION 4)

Chaque gardien a son **mini-film d'entrée** (10 s ; 12 s pour l'Innommé), joué à la première arrivée du groupe dans son
arène par la plaque « Prêts » du vestiaire : la Serre (le Jardinier), le Glacier (le Colosse de givre), la Forge (le
Forgeron-fourneau), les Ruines (le Pèlerin), les Archives (le Bibliothécaire), le Cadran (la Sentinelle), la Montée
(l'Innommé, dans l'atelier). La zone est tenue par la simulation le temps de la transition, du film et de son fondu
(1 440 pas, 1 680 pour l'Innommé) : le gardien dort, les joueurs sont figés, les joueurs simulés attendent ; le serveur
refuse un rapport « world_boss » avant la fin. La transition prend le motif de l'arène (lianes, sable du sablier, grille du
fourneau, voile violet, page, aiguille du cadran, couvercle de montre) et la porte du vestiaire le style du gardien. Pour
l'Innommé, la révélation et l'apparition (§ « La Montée ») viennent après le film d'entrée.

Tout est décrit dans [RAIDS.md § 51](RAIDS.md#51-entrer-dans-larène-dun-gigaboss--son-film-sa-transition-ses-portes-titan-20-horloger-4).
`HORLOGER_REVISION` passe à 4 (`data/raids/horloger/horloger.json`, `server/src/raidHorloger.json`) ; `kSimulationVersion`,
`kCoopSimulationVersion` et `kRankingGeneration` ne changent pas.

## 26. Les récompenses de l'Horloger

(2.142) Le raid a **ses propres récompenses**, les pendants de celles d'Asterion, dans le même système : accordées par le
**serveur seul**, d'après les **résultats validés** (le consensus de chaque instance et les chutes partagées que le
serveur écrit une seule fois, `horloger_boss_falls`), une fois par joueur, récompense et événement (`raid_reward_grants`,
`INSERT OR IGNORE`), puis récupérées par le joueur (CLANS › RAIDS, bouton « Récupérer » : `POST /raids/rewards/claim`).
Un badge récupéré devient un succès que seul ce compte peut déclarer ; un objet entre dans la Collection. Rien ne vient
d'un jeu que ce que son instance a validé ; le combat d'essai d'un gardien ne compte jamais. **Aucune migration** : les
tables d'Asterion suffisent (les identifiants des récompenses sont du texte).

| Récompense (FR / EN) | Genre | Comment on l'obtient | Pendant chez Asterion |
|---|---|---|---|
| « Cisailles du Jardinier » / *Gardener's Shears* | badge ★★★ | présent à la chute validée du Jardinier | un badge par gigaboss |
| « Sablier de givre » / *Frost Hourglass* | badge ★★★ | présent à la chute validée du Colosse de givre | 〃 |
| « Marteau du Forgeron » / *Smith's Hammer* | badge ★★★ | présent à la chute validée du Forgeron-fourneau | 〃 |
| « Auréole du Pèlerin » / *Pilgrim's Halo* | badge ★★★ | présent à la chute validée du Pèlerin | 〃 |
| « Lanterne du Bibliothécaire » / *Librarian's Lantern* | badge ★★★ | présent à la chute validée du Bibliothécaire | 〃 |
| « Aiguilles de la Sentinelle » / *Sentinel's Hands* | badge ★★★ | présent à la chute validée de la Sentinelle | 〃 |
| « La Septième Aiguille » / *The Seventh Hand* | badge ★★★★★ | présent quand l'Innommé est repoussé (sa chute validée) | « Cœur d'Asterion » |
| « Carillon des six mondes » / *Chimes of the Six Worlds* | effet de victoire | 1 minute validée dans la Montée et l'atelier, l'Innommé repoussé | « Supernova d'Asterion » |
| « Cadran des six mondes » / *Dial of the Six Worlds* | cadre de profil | les 10 meilleurs scores mixtes des combattants de la Montée, à la fin d'un événement où l'Innommé a été repoussé (une fois) | cadre « Cœur d'Asterion » |
| « Veilleurs de l'heure juste » / *Keepers of the True Hour* | titre de clan collectif | chaque clan présent quand l'Innommé est repoussé (et l'objet à ses joueurs qui ont contribué) | « Briseurs d'étoile » |
| « Rhabilleur des six mondes » / *Mender of the Six Worlds* | titre | 5 minutes de combat validées dans le raid | « Assaillant d'Asterion » |
| « Maître des rouages » / *Master of the Gears* | titre | score de contribution d'au moins 1 500 | « Briseur de magma » |
| « Fléau des gardiens » / *Bane of the Guardians* | titre | les 3 meilleurs scores de l'événement parmi les présents à la chute validée d'un gardien ou de l'Innommé (à la fin) | « Fléau de Pyroclast » |
| « Laiton de l'Échappement » / *Escapement Brass* | combinaison | événement mondial : 5 minutes de combat validées | « Écorce d'Asterion » |
| « Laiton de l'Échappement argenté » / *Silver Escapement Brass* | combinaison | session de rattrapage : 5 minutes validées | « Écorce d'Asterion argentée » |
| « Remonteurs de la montre » / *Winders of the Watch* | titre de clan | le clan dans le top 10 du classement mondial officiel | « Dévoreurs dévorés » |

Le **Dôme** n'a pas de récompense à lui : la carte du titan d'Asterion n'en a pas non plus.

**Le serveur** (`server/src/raidHorlogerRewards.ts` : la table ; `raidHorlogerGrants.ts` : les chutes partagées) :

* Le badge d'un gardien n'est donné qu'aux joueurs **présents à sa chute** (leur table le dit, `gigaboss = 1`, et le
  combat de leur instance accepté à la phase 4) **et** une fois sa chute partagée écrite par le serveur : une instance qui
  annonce seule la phase 4 ne donne rien. `grantFor` lit la chute de chaque monde dans `horloger_boss_falls` ; aucun
  gardien ne reçoit le badge de Pyroclast (ce que faisait la 2.141 : un nom inconnu de `GIGABOSS_BADGES` retombait sur
  `pyroclast_badge`).
* Les règles d'Asterion (participation, performance, top 3, combinaisons, top 10 des clans) donnent, pour un événement
  de l'Horloger, **ses** objets (`rewardFor`, `HORLOGER_EQUIVALENT`) : un événement de l'Horloger ne donne plus
  « Assaillant d'Asterion », l'« Écorce d'Asterion » ni « Dévoreurs dévorés ».
* À la chute partagée d'un monde (`raidZones` → `grantBossFall`), ce que ses joueurs ont vu est accordé tout de suite ;
  de nouveau à chaque table suivante d'une de ses instances (une table arrivée après la chute compte aussi).
* L'Innommé repoussé : « Carillon », titre de clan et son objet tout de suite (`grantInnomme`, à la chute et à chaque table
  suivante d'une instance de la Montée), les inscrits prévenus **une fois** (notification « L'Innommé est repoussé ! »,
  `innomme_pushed`) ; le cadre du top 10 et le titre « Fléau des gardiens » à la fin de l'événement (la première lecture
  de ses résultats, sinon la tâche planifiée `grantEndedTops` dans les 7 jours), une fois.
* Le texte des récompenses de l'événement (`RAIDS.horloger.rewards_text`) les annonce ; le récapitulatif d'un raid les
  range (celles de l'Innommé d'abord, les badges des gardiens à part) ; les cadeaux des administrateurs peuvent les offrir.

**Le jeu** :

* Les badges sont des succès « raid_reward » (catégorie Communauté, `condition.raid` = `horloger`), leurs objets ont
  `"raid": "horloger"` dans `data/cosmetics/cosmetics.json` (Collection : « Raid de clan L'Horloger »).
* La fiche de chaque gardien et de l'Innommé (onglet « Lieu et récompenses », CLANS › RAIDS › Fiches) montre son badge
  (et pour l'Innommé, son effet et son cadre), puis la carte « Récompenses de tout le raid » (les titres, les
  combinaisons, les titres de clan : `RaidSheets::raidRewards`) ; la fiche d'Asterion ne montre plus que les siennes.
* Les images : les médailles des sept badges (`ui/raids/dome/horloger_badges.png`, un gardien et son emblème dans la
  couleur de son monde, l'Innommé sur la nuit avec les lumières des six mondes), la cloche et la gerbe d'aiguilles du
  carillon (`sprites/fx/horloger_carillon.png`, 12 images), tirées de `tools/assetgen/characters/horloger_dome.py`
  (déterministe, `--check`) ; les deux combinaisons de `tools/assetgen/characters/nova_suits.py` (`laiton`,
  `laiton_argent`). Les badges de l'Horloger sont dessinés avec leur médaille et leurs étoiles
  (`ui/screens/ProfileBadgesUi.cpp`), le cadre et l'effet par `ui/screens/CosmeticFx.cpp` (`horloger_cadran`,
  `horloger_carillon`).

**Tests** : `server/test/raidHorlogerRewards.test.ts` (le catalogue ; le badge seulement après la chute partagée, jamais
celui de Pyroclast ; les objets de l'Horloger et pas ceux d'Asterion ; la récupération et le succès déclarable ; le top à
la fin ; l'Innommé repoussé, son titre de clan, la notification une fois, le cadre du top 10 une fois) ; côté jeu, « raid
sheets » (les récompenses des fiches) et les tests des succès, de la Collection et des nouveautés.

**Limites connues** : les événements de l'Horloger joués avant la 2.142 ont pu recevoir des récompenses d'Asterion (le
badge de Pyroclast pour la chute d'un gardien, « Assaillant d'Asterion », l'« Écorce d'Asterion ») ; elles restent
acquises (aucune migration ne les retire). La phrase des résultats officiels d'un événement mondial (« Asterion est
tombé / a survécu ») reste celle d'Asterion.

[← Retour à l'accueil (README)](../README.md)
