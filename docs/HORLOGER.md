[← Retour à l'accueil (README)](../README.md)

Les raids d'Asterion, dont celui-ci reprend le format (branches, instances de 8, consensus) : [docs/RAIDS.md](RAIDS.md).

# Raid 2 « L'HORLOGER » — l'ossature : le Dôme, la Serre d'Avant et ses quatre missions

L'Échappement est une montre grande comme une lune près de Lyse. Sous son dôme, **six mondes** disposés comme les heures
d'un cadran, chacun brisé par une loi du temps devenue folle. Les clans les réparent **ensemble**, mission après mission,
puis affrontent leur gardien ; une fois les six gardiens tombés, **« La Montée vers l'atelier »** mène tous les groupes à
l'Horloger, et le dernier combat, **l'Innommé**, le vrai maître, se livre à tous les groupes réunis.

Cette étape pose **l'ossature complète, de bout en bout**, sur un premier monde, **la Serre d'Avant** : le Dôme, l'entrée
dans un monde, les quatre missions jouées dans la simulation, la réparation partagée, le film du monde réparé, le portail,
le vestiaire et la porte **scellée** de l'arène (« Le Jardinier — prochaine version »). Le raid est **réservé aux tests des
administrateurs** tant qu'il n'est pas complet : le serveur n'en publie aucun événement (`HORLOGER_PUBLIC = false`).

## 1. Le déroulement

1. **Le Dôme** (`ui/screens/HorlogerDome`) : les six mondes en cadran (la Serre à 2 h, le Glacier de Demain à 4 h, la Forge
   en Boucle à 6 h, les Ruines d'Aethra à 8 h, les Archives Figées à 10 h, le Cadran Central à 12 h), pour chacun son état de
   réparation (0 à 100 %) et celui de son gardien (**endormi**, **éveillé**, **tombé**) ; au centre, la route finale et
   l'Innommé, scellés jusqu'à la chute des six gardiens (« 0 / 6 gardiens tombés »). Un monde choisi ouvre son panneau : sa
   loi du temps, sa réparation (jauge), son gardien et sa vie partagée, ses missions avec **qui les a faites**
   (« [AUBE]·2 »), les groupes qui y sont, et « Entrer dans le monde ». Un monde sans carte est **fermé**, sa raison dite
   (« Sa carte arrive avec les mécanismes d'horlogerie de la prochaine étape ») : jamais une carte vide.
   Clavier (flèches, Entrée, Échap), manette (stick, A, B) et souris ; chaque texte est mesuré (`fit`, `elide`).
2. **Entrer dans un monde** : chaque groupe a **sa propre copie** du monde (son instance de 8) ; plusieurs groupes peuvent
   partager un monde, son état de réparation est **commun** à tous.
3. **Le monde** : une immense carte de **5 étages × 5 secteurs** (§2), ses embuscades de mini-boss, ses barrages, ses
   monte-charge, ses missions réparties sur les étages, et au milieu le **puits central** où l'on voit le mécanisme se
   réparer.
4. **À 100 %** : la loi du monde se calme (la Poussée des ronces s'arrête), **le film du monde réparé** se joue pour tous
   les joueurs présents dans le monde (le combat continue dessous), et **le portail** s'ouvre au centre du puits.
5. **Le portail** mène au **vestiaire de l'arène** (les tablettes de pouvoirs, la plaque « Prêts » qui fait partir tous les
   joueurs présents ensemble), puis à l'antichambre de l'arène : **sa porte est scellée** (« Le Jardinier — prochaine
   version »). Les métadonnées de l'arène (`metadata.raid.arena` : `rect`, `floor`, `door`, `entry`, et la place de son
   boss : `boss: "jardinier"`, `boss_at`) sont prêtes pour le boss, qu'un autre chantier code.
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
  ×1,25 à quatre ou cinq). Des renforts arrivent tant qu'une clé est remontée.
* **Tenir les plaques** (`hold`) : trois plaques (2, 2 et 1 joueur) tenues au même pas pendant qu'**un autre** joueur
  actionne le levier. Le nombre demandé **suit les joueurs en jeu** : un joueur est au levier, les autres se partagent les
  plaques dans leur ordre — seul, aucune plaque (le levier suffit) ; à deux, un joueur sur la première plaque ; **jamais de
  blocage à 1 ou 2**. Des renforts arrivent tant qu'un joueur est sur une plaque.
* **Défendre la réparation** (`defend`) : Interagir au mécanisme lance sa réparation (40 s pour un pressoir, 50 s pour la
  grande roue) pendant que des vagues l'attaquent (une toutes les 14 s, 12 ennemis au plus). Le mécanisme a des **PV** (100,
  120 pour la grande roue) : chaque ennemi proche lui en prend 3 par seconde ; sans ennemi proche, il en regagne 6 par
  seconde. **Sous 35 % de ses PV, la réparation recule** (au quart de son rythme) ; à zéro, elle perd un quart et le
  mécanisme retrouve la moitié de ses PV.

Une mission faite : son objectif (le bit de la mission dans l'état du monde), son alerte (« MISSION · … : accomplie ·
réparation 54 % »), la contribution de **chaque joueur qui y a pris part** (les porteurs de ses pièces, ceux qui ont remonté
ses clés, ceux de ses plaques et de son levier, ses défenseurs), et son **rapport « mission »** au serveur avec ses sièges.
Le tableau des contributions liste, sous la ligne d'un joueur ouverte, **les missions auxquelles il a pris part**.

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

* **défense d'un pressoir** : quatre vagues en boucle — fouisseur, photophore, éclat stellaire ; **écho de Thornwarden**, feu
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
le plus récent, jamais l'un sur l'autre.

Aucune meute d'ennemis hors d'une embuscade (vérifié à la génération) : ce qui ressemble à une embuscade en est une.

## 5. Le serveur (`server/src/raidHorloger.ts`, `raidHorlogerCatalog.ts`, migration **0279**)

* **Un type d'événement « horloger »** à côté d'Asterion (`RAIDS.horloger`) : il dure **deux heures** quel que soit son
  format ; **jamais publié** (`adminPublish` répond `HORLOGER_NOT_READY`).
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
  part **des autres** (`RAID_STATE`, comme le Cœur d'Asterion). Les arènes restant scellées dans cette version, ces règles
  attendent leurs boss.
* **Lecture pour le Dôme** — `GET /raids/events/{id}/horloger` : les six mondes dans l'ordre des heures (ouvert ou fermé et
  sa raison, réparation, missions et qui les a faites, gardien et sa vie, groupes présents, le mien), la route finale
  (« 0 / 6 », scellée) et l'Innommé.
* **Entrer** — `POST /raids/events/{id}/horloger/worlds/{part}/join` : l'instance de mon groupe dans ce monde (créée une
  fois : un groupe, un monde, une instance), ma place, le relais (niveau `raid:horloger_serre`, empreinte
  `<révision du monde>.<HORLOGER_REVISION>.d<difficulté>`). Un monde fermé : `WORLD_CLOSED` et sa raison ; la route finale :
  `HORLOGER_FINAL_SEALED` ; la route des groupes d'Asterion refuse un événement de l'Horloger (`HORLOGER_DOME`). Le joueur
  est **toujours celui de la session**, son groupe celui des inscrits de son clan **par groupes de 8 complets** (dans l'ordre
  d'inscription, le chef de raid d'abord) : un clan de 8 joue ensemble.
* La migration **0279** (`horloger_mission_players`, `horloger_world_repairs`, `horloger_boss_damage`,
  `horloger_boss_falls`) est à appliquer avant le déploiement ; **le serveur se déploie avec le jeu** (le catalogue
  `raidHorloger.json` et `HORLOGER_REVISION`).

## 6. Le test des administrateurs, de bout en bout en local

ADMINISTRATION › Raids › **« L'Horloger »** › **« Ouvrir le Dôme (test local) »** : le Dôme ; un monde ouvert se joue comme
le test d'une zone (`raid::TestSession`) — vous et vos **joueurs simulés**, ses embuscades, ses missions, son portail et son
vestiaire, jusqu'à la porte scellée de son gardien. Rien n'est envoyé ; l'état de chaque monde (ses missions faites) reste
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
(`horloger simulated raid`) joue la Serre avec 8 joueurs simulés invincibles jusqu'à la porte scellée.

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

La grille 5 × 5 (`GridBuilder`, `build_grid`) sert par défaut aux cinq autres mondes : un monde s'y décrit par son plan
(`SERRE_PLAN` : la mission et la montée de chaque aile, les vagues de chaque embuscade), ses renforts, ses gardes, sa loi du
temps et son thème. Tant qu'ils n'ont pas de carte (elles viennent avec les mécanismes d'horlogerie de la prochaine étape),
le Dôme les montre **fermés** avec leur raison ; le serveur refuse d'y entrer.

## 8. Versions

* `HORLOGER_REVISION` **1** (nouveau ; `horloger.json` et `server/src/raidHorloger.json`) et la révision de la Serre **1** :
  l'empreinte d'un monde `<révision du monde>.<HORLOGER_REVISION>`.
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
* `server/test/raidHorloger.test.ts` : le catalogue et ses règles pures, la publication refusée, le Dôme, l'entrée (monde
  fermé, route finale, route d'Asterion, groupes de 8), le consensus des missions (avant ses embuscades, minoritaire, une
  fois pour tous, qui y a pris part), la réparation dite une fois, le gardien (seulement réparé et dans son arène, la plus
  grande part gardée, la part des autres au relais, sa chute une fois, figé).

## 10. Ce qui reste

Les cinq autres mondes et leurs cartes ; les dix-huit mécanismes d'horlogerie (arrivés en 2.124 comme objets de niveau)
placés dans les mondes ; les combats des six gardiens (dessinés en 2.124, §11 ; le Jardinier se code à part : l'arène est
prête à le recevoir) ; la route finale et l'Innommé ; puis l'ouverture au public.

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

**Dessinés avant leur combat.** Les cinq derniers n'ont pas encore de définition (`data/enemies`) : rien d'eux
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

---

[← Retour à l'accueil (README)](../README.md)
