[← Retour à l'accueil (README)](../README.md)

# Format des niveaux (`cosmic.level`, version 1)

<p align="center"><img src="media/level_editor.png" width="720" alt="Un niveau (Les Ruines Suspendues) ouvert dans l'éditeur : ses calques, ses objets et leurs propriétés"></p>
<p align="center"><sub>Ce que décrit ce format, vu dans l'éditeur de niveaux : calques, objets, propriétés.</sub></p>

Un niveau est un fichier JSON unique. Les niveaux officiels sont dans `data/levels/`, les
créations dans `levels/` du dossier utilisateur, les niveaux importés dans
`packages/<id>/`. Toutes les coordonnées sont en pixels (tuile = 16 px), origine en haut à
gauche, y vers le bas. Les chemins d'assets sont relatifs au dossier `assets/`.

L'éditeur de niveaux lit et écrit ce format ; le niveau officiel
`data/levels/sylvanox_01.json` est généré par `tools/levelgen/sylvanox_01.py`.

## En-tête

```json
{
  "format": "cosmic.level", "formatVersion": 1,
  "id": "sylvanox_01", "name": "Les Ruines Suspendues", "description": "…",
  "planet": "sylvanox", "author": "Cosmic Studio", "version": "1.0", "difficulty": 2,
  "music": "music/sylvanox_level.ogg", "bossMusic": "music/sylvanox_boss.ogg",
  "ambience": "music/sylvanox_ambience.ogg",
  "bounds": [0, 0, 10560, 1216], "killY": 1240, "cameraZoom": 1.0,
  "ambientLight": "#7480a8", "backgroundColor": "#0b0f1e",
  "background": [ { "texture": "backgrounds/sylvanox/sky.png", "factor": [0, 0], "fill": true }, … ],
  "timer":  { "mode": "limited", "limit": 900, "onExpire": "gameover", "referenceTime": 210, "challengeMaxDeaths": 0 },
  "medals": { "bronze": {}, "silver": { "maxTime": 420 }, "gold": { "maxTime": 270 },
              "platinum": { "maxTime": 200, "maxDeaths": 0 } },
  "startPowers": [],
  "powerKeys": { "dash": { "key": "K", "pad": { "button": "b" } }, … },
  "layers": [ … ], "objects": [ … ], "events": [ … ],
  "intro": { … }, "outro": { … }, "metadata": { … }
}
```

* `background` : couches de parallaxe, de la plus lointaine à la plus proche (`factor` =
  vitesse relative à la caméra, `fill`, `offset`, `repeatX`, `tint`…). `scroll` (px/s) fait dériver une couche
  avec le temps montré du monde (jamais l'horloge de l'ordinateur : un replay donne la même image). Dans l'Outremonde,
  une région peut déclarer ses propres couches (docs/OUTREMONDE.md, « Le décor d'une région »).
* `timer.mode` : `unlimited`, `limited` (temps maximum), `timeAttack` (chrono mis en avant,
  pas de limite), `challenge` (limite + nombre de morts maximum).
  `onExpire` : `gameover`, `restartCheckpoint` ou `continue`. `referenceTime` sert au score.
* `medals` : pour chaque médaille, `maxTime` (secondes) et/ou `maxDeaths` ; un objet vide
  = obtenue en terminant le niveau.
* `startPowers` : identifiants des pouvoirs disponibles dès le départ.
* `maxPowers` (2.3) : pouvoirs portés en même temps, 4 par défaut (absent = 4), 0 = sans
  limite ; jamais moins que le nombre de pouvoirs de départ. Toucher une tablette quand tout
  est pris ouvre le choix « remplacer un pouvoir porté » ou « laisser celui-ci » ; le pouvoir
  remplacé reste sur la tablette (rien n'est jamais perdu). Les tablettes d'un pouvoir déjà
  porté restent visibles, estompées.
* Propriété `needsPower` (tout objet) : pouvoir que cet obstacle demande, pour le calcul des
  stations de pouvoirs (`CosmicPlatformer --plan-stations`), quand le type de l'objet ne le
  dit pas (chute de lave que seul le bouclier traverse, récepteur hors de portée de l'onde…).
  Plusieurs pouvoirs au choix s'écrivent `"a|b"` : l'un d'eux suffit, le premier est proposé.

### Touches des pouvoirs (`powerKeys`, 2.31)

Un pouvoir qui s'utilise avec une touche à lui (pas un pouvoir passif, ni un pouvoir utilisé
avec un mouvement : planeur, triple saut, frappe sismique, tir chargé, grappin) garde la même
touche dans tout le niveau, quel que soit son emplacement dans le HUD. Facultatif :

```json
"powerKeys": {
  "dash": { "key": "K", "pad": { "button": "b" } },
  "wave": { "key": "Mouse4", "pad": { "axis": "righttrigger", "dir": 1 } },
  "shield": { "key": "O" }
}
```

* Clé : l'identifiant d'un pouvoir du niveau qui utilise une touche (pouvoirs de départ,
  tablettes et stations `power_unlock`, pouvoirs donnés par l'action `givePower`).
* `key` : une touche du clavier ou de la souris, écrite comme dans les paramètres : le nom SDL
  de la touche (`"K"`, `"Left Shift"`, `"Space"`…), `"Mouse1"` à `"Mouse32"`, `"WheelUp"`,
  `"WheelDown"`. Les touches sont des positions physiques : `"Q"` est la touche A d'un
  clavier AZERTY (le jeu affiche toujours le nom de la disposition du joueur).
* `pad` : un bouton (`{"button": "b"}`, noms SDL : `a`, `b`, `x`, `y`, `leftshoulder`,
  `rightstick`…) ou une direction d'axe (`{"axis": "lefttrigger", "dir": 1}`).
* Un pouvoir absent (ou sans `key` / `pad`) prend la **touche suggérée** de sa définition
  (`suggestedKey`, `suggestedPad` dans `data/powers/<id>.json`) : les suggestions ne se
  chevauchent dans aucun niveau de la campagne et ne prennent aucune touche par défaut des
  commandes de base (déplacements, saut, attaque, interagir, pause, mode concentré,
  fantômes, R / Vue pour recommencer). Les anciens niveaux, sans `powerKeys`, utilisent ces
  suggestions.
* Chaque joueur peut changer les touches d'un niveau pour lui seul (choix du niveau ›
  *Touches…*, pause › *Touches de ce niveau*, `saves/power_keys.json`), puis revenir à
  celles du niveau (*Par défaut*). Ordre : le choix du joueur, puis celui du niveau, puis la
  suggestion. Une touche d'une commande de base du joueur reste à la commande (le pouvoir
  n'a alors pas de touche, signalé). Deux pouvoirs sur la même touche : le choix du joueur,
  puis celui du niveau, puis le premier pouvoir dans l'ordre du niveau la garde ; l'autre
  reçoit la première touche libre d'une liste fixe (déterministe, signalé).
* **Hors du jeu proprement dit** : `powerKeys` ne fait partie d'aucune empreinte (classée,
  communauté, fantômes) ; le choisir ou le changer garde les records, replays et fantômes du
  niveau. Les entrées enregistrées restent les bits des emplacements (`PowerSlot1..8`) : la
  scène de jeu relie chaque emplacement à la touche du pouvoir qu'il porte.
* Campagne : `CosmicPlatformer --plan-power-keys tools/levelgen/power_keys` écrit les touches
  de chaque niveau (les suggestions, sans conflit, les mêmes d'un niveau à l'autre), que
  `tools/levelgen` recopie dans les niveaux générés.

### Stations de pouvoirs (campagne)

Les niveaux de la campagne portent au plus 4 pouvoirs. `tools/levelgen` fixe les pouvoirs de
départ (`START_POWERS`) puis ajoute les stations calculées par `--plan-stations` : la route
prévue est coupée à chaque checkpoint et, pour chaque section, les pouvoirs que demandent ses
obstacles (barrières, anneaux, courants d'air, récepteurs, `needsPower`) qui ne sont pas
assurés à l'entrée sont proposés par des tablettes posées en hauteur après le checkpoint (un
saut pour prendre celle qu'on veut), avec un panneau qui les annonce. Une section qui demande
plus de pouvoirs à la suite que d'emplacements reçoit une station au milieu. Depuis la 2.158, un
boss (`"boss": true`) demande une attaque à distance (onde, tir chargé, boomerang, boomerang
chargé ou bombe à plasma) : jamais de boss avec le seul dash et l'attaque au corps à corps ; son
`needsPower` choisit laquelle est proposée (`BOSS_RANGED` de `levelkit.py`). Les pouvoirs
des zones facultatives (reliques, cœurs) y sont aussi proposés, pour que tout reste
récupérable.

### Mondes (`worlds`, simulation 33, 2.184)

Un niveau peut être découpé en **mondes** : des sections côte à côte, séparées par du vide et
reliées par des portails (`"portal"`, propriété `link`). `"worlds": [{"id": "w1", "name":
"Monde 1", "x": 0, "w": 1920}, {"id": "w2", "name": "Grotte", "x": 2176, "w": 1920}]` : chaque
monde va de `x` à `x + w` sur toute la hauteur des limites. Un mur invisible ferme le bord droit
de chaque monde (sauf le dernier) et le bord gauche de chaque monde (sauf le premier), et la
caméra se cadre sur le monde où est Nova. Validé au chargement : au moins 2 mondes, au plus 12,
`w` ≥ 480, dans les limites, dans l'ordre, sans chevauchement ; sinon la liste est ignorée (le
niveau reste d'un seul tenant). Un niveau d'un seul monde n'écrit pas la clé.

## Calques

```json
{ "id": "terrain", "name": "Terrain", "order": 10, "visible": true, "locked": false }
```

`order` fixe l'ordre de rendu ; `"foreground": true` dessine le calque devant le joueur.
Le niveau officiel utilise `bg_decor`, `terrain`, `gameplay`, `fg_decor`.

## Objets

```json
{ "id": "o186", "type": "moving_platform", "layer": "gameplay",
  "rect": [4864, 768, 48, 16], "rotation": 0, "flipX": false, "z": 0,
  "props": { "dx": 144, "dy": 0, "speed": 45, "wait": 0.5, "phase": 0, "active": true,
             "triggered": false, "oneway": false } }
```

`props` dépend du type ; le schéma de chaque type (clé, libellé, type, valeur par défaut,
bornes, choix possibles) est défini dans `game/levels/ObjectTypes.cpp` et sert à la fois au
jeu, à l'éditeur (panneau de propriétés) et à l'exporteur (dépendances). Une propriété
absente prend sa valeur par défaut.

| Catégorie | Types |
|---|---|
| Terrain | `solid` — `material` : `ruin_stone`, `ancient_metal`, `crystal`, `root` (Sylvanox), `basalt`, `obsidian`, `forge_metal` (Pyralis), `glacier_ice` (glissante), `snow_rock`, `frost_metal` (Glacior), `sanctum_stone`, `nebula_rock` (Aethra), `conduit_iron`, `hollow_sandstone`, `drowned_slag` (L'Outremonde : Conduits, Sables creux, Forge noyée), `heart_stone` (le Cœur de l'Outremonde, la pierre chair), `crystal_rock` (les Cavernes de cristal), `brass_cobble` (la Cité des engrenages), `packed_dust` (les Galeries de poussière). Un nom inconnu est dessiné en `ruin_stone`, sans erreur |
| Plateformes | `oneway` (`style` : `ruin_bridge`, `tech_ledge`, `root_branch`, `basalt_ledge`, `chain_grate`, `ice_ledge`, `snow_bridge`, `conduit_pipe`, `sand_shelf`, `forge_grate`, `cloud_puff` (2.235, la Mer de nuages), `braid_ledge` (le Cœur de l'Outremonde, une tresse tendue), `crystal_ledge` (les Cavernes de cristal), `gear_catwalk` (la Cité des engrenages), `silk_beam` (les Galeries de poussière) — ceux de L'Outremonde ; un nom inconnu est dessiné en `ruin_bridge`), `moving_platform` (2.33 : `orbit` — elle tourne autour de sa place, `dx` / `dy` = rayons de l'ellipse, `phase` = angle de départ, signe de `dx` = sens ; 2.187 : `path` — après `dx` / `dy`, d'autres arrêts « x,y; x,y » en px depuis sa place, 16 au plus, et `loop` — circuit fermé : elle revient à sa place et repart sans pause, toujours dans le même sens, à vitesse constante ; sans `loop` elle va jusqu'au dernier arrêt, attend `wait` et revient par les mêmes ; 2.235 (simulation 45) : `weighted` — elle ne suit son déplacement `dx` / `dy` qu'à `speed` px/s tant qu'un joueur est dessus, s'arrête au bout, et revient vers sa place à `back` px/s (30 par défaut) dès qu'il la quitte, en ligne droite (`path`, `loop` et `orbit` ignorés ; `dy` > 0 : un nuage qui s'enfonce, < 0 : un nuage qui monte) ; `style` : `engine` (les moteurs, par défaut) ou une ligne de la feuille des plateformes traversables, comme `cloud_puff`), `crumble_platform` (`style` : `ruins`, `basalt`, `ice`, `star` ; 2.33 : `onEvent` — elle ne cède qu'à une action `activate` / `break`, et reste cassée), `power_gate` (`power` : `dash` mur de cristal, `teleport` barrière de phase, `wave` barrière d'énergie — aussi dissoute par le Tir chargé —, `impulse` rocher fissuré, `shield` rideau de plasma, `ground_pound` sol fissuré, `time_slow` (simulation 53) herse d'horloge — levée tant que le temps est ralenti et qu'un joueur est à 12 cases d'elle au plus, retombée ensuite quand personne n'est dessous ; une action `open` la garde levée), `bounce_pad`, `ladder`, `bubble` (2.64 : bulle porteuse — elle part quand Nova s'y pose, la porte de `dx`, `dy` à `speed` px/s, éclate au bout et renaît à sa place après `respawn` s) |
| Dangers | `spikes`, `liquid` (`kind` : `acid`, `water`, `lava`, `icewater` — l'eau et l'eau glacée se nagent ; lot E, 2.236 : `forme` `bassin` par défaut, posé et tenu par des rives solides sur ses côtés et son dessous — `tests/test_liquid_containment.cpp` —, ou `bulle`, `ovale`, `capsule`, `coussin` : une bulle qui flotte dans les airs, inscrite dans le cadre, qu'on traverse par tous ses côtés et où l'on nage ou brûle comme dans son liquide ; en haut d'une bulle, Saut en bondit hors d'elle ; simulation 48 : vagues `swell`, voir « Geysers et vagues »), `geyser` (simulation 48, voir « Geysers et vagues »), `crusher` (simulation 50, voir « Blocs écraseurs »), `damage_zone` (2.33 : `active` faux = éteinte jusqu'à un `enable` ; `style` : `toxic`, `plasma`, `abyss`, `embers`, `souls`, `magma`, `rising` — 2.171 : la lave montante d'une tour, voir plus bas — 2.128 : chaque style est un liquide dessiné par `game/gameplay/LiquidBody.h`, bassin si la zone est plus large que haute, rideau sinon (un voile translucide, sauf la cascade de `magma`) ; `bounce` : projette vers le haut), `slow_zone` (`style` du nuage : `spores`, `frost`, `ash`), `laser`, `black_hole` (simulation 47, la Mer de nuages : une bande au bas d'une salle sans sol qui avale, coûte `damage` cœurs et rend Nova à son dernier appui sûr ; `pull` cases d'appel d'air au-dessus — docs/OUTREMONDE.md « Le trou noir ») |
| Gameplay | `player_start`, `checkpoint` (`label` ; `optional` : point d'une route alternative ou d'un détour, que le détecteur de raccourcis n'exige pas), `exit`, `shard`, `relic`, `health_orb` (`amount`, 2 par défaut ; 2.33 : `hidden` — invisible et intouchable jusqu'à une action `spawn` / `activate`), `energy_orb`, `power_unlock` (`power` parmi les 10 pouvoirs), `heart_container` (`hearts` : cœurs maximum en plus pour le niveau) |
| Interactifs | `door`, `lever`, `receptor` (activé par l'Onde ou le Tir chargé), `sign`, `grapple_point` (point d'ancrage du Grappin) |
| Ennemis | `enemy` (`enemy` = identifiant de définition, `patrol`, `faceLeft`, `dormant`, `boss`, `force` : 2.210, simulation 36, de 1 à 4 — PV, coups (50 au plus) et vif × la force, attaques (force + 1) / 2 fois plus souvent ; l'Outremonde l'écrit selon la distance au Seuil ; 2.222, simulation 41 : `forcePv` et `forceCoups` à la place de `force` pour les PV et pour les coups, `bande` le palier de distance (sinon tiré de `force`) qui garde les attaques d'`outremondeDes` au plus, `attaques` la liste des attaques gardées (le site, Créatures selon la distance ; 2.223, simulation 42 : « créature:attaque » prend celle d'une autre créature) ; `armor` : 2.218, simulation 38 — une carapace qu'aucun coup ne traverse, levée tant qu'un levier à minuterie (`lever` à `duration`) qui le vise court ; de retour après une mort, telle que les leviers la laissent) |
| Zones | `trigger`, `combat_zone` (`doors`, `waves` = vagues d'ennemis séparées par `;`, `lockCamera`, `music`, `announce`, `skullColor` couleur de la tête de mort sur la barre de progression, `bossKeepsDamage` — vrai par défaut — le boss de l'arène garde ses blessures et sa phase quand le joueur meurt ; un boss vaincu le reste ; 2.135 : `viewAbove`, en pixels, laisse la caméra du combat de boss monter d'autant au-dessus de l'arène pour montrer une voûte plus haute que le combat — affichage seul : l'arène du boss, ses attaques et les zones réveillées restent celles du rectangle), `camera_zone`, `secret_area`, `updraft` (courant ascendant : `strength` vitesse de montée, `vent` grille au sol ; activable par événements) |
| Décor | `decor` (élément d'un atlas de décor : `sprites/decor/<planète>_decor.json`, noms uniques), `light`, `emitter` (particules) |

Les références entre objets (portes d'une arène, cibles d'un levier, vagues…) utilisent
les `id` d'objets.

**Zones (2.112, simulation 22).** Les points de contrôle (hors `optional`) découpent le niveau en
zones le long de sa route (départ → points de contrôle → sortie). Ce qui vit à son propre rythme —
`enemy`, `moving_platform`, `bubble`, `crumble_platform`, `laser`, `damage_zone`, `slow_zone`,
`updraft` et les objets à ramasser — appartient à la zone du tronçon le plus proche et **reste
immobile, tel que placé, jusqu'à ce qu'un joueur arrive à moins d'environ un écran** de cette zone
(1 056 px en largeur, 608 px en hauteur : la vue la plus large de la caméra et un écran de marge) ;
il démarre alors, avec les décalages du niveau entre les éléments d'une même zone. Une zone se joue
donc toujours de la même façon, quel que soit le moment où on l'atteint : pour qu'un rythme soit le
même pour tous, placez ses éléments dans la même zone (entre les deux mêmes points de contrôle).
Chaque ennemi tire ses choix de son propre hasard, semé par la graine du niveau et l'`id` de son
objet. Détails : [Déterminisme](online/REPLAY_FORMAT.md#déterminisme).

### Horlogerie (simulation 23)

Les mécanismes de l'Échappement, la montre géante du raid 2 « L'Horloger » ([RAIDS.md §34](RAIDS.md)),
sont des objets ordinaires (catégorie **Horlogerie** de l'éditeur) : ils se posent dans n'importe quel
niveau, se jouent seul, en coopération et dans les zones d'un raid. Chacun a la propriété `world`
(`serre`, `glacier`, `forge`, `ruines`, `archives`, `cadran`) : ses couleurs, d'après les six mondes
de la montre (`BIOMES` de `tools/assetgen/environment/story_horloger_art.py`). Leurs images :
`sprites/objects/clockwork/<type>.png` (une rangée par monde) et `<type>_icon.png` (la bibliothèque),
faites par `tools/assetgen/characters/clockwork.py`. Les aides de `tools/levelgen/levelkit.py`
(`gear`, `gear_train`, `pendulum`, `escapement`, `escapement_stairs`, `winding_key`, `time_field`,
`flash_vine`, `bud`, `thorn_wall`, `snowflake`, `frozen_hourglass`, `time_loop`, `nova_echo`,
`pressure_plate`, `rewind_stone`, `rewind_bridge`, `rising_rubble`, `suspended_second`,
`suspended_page`, `clock_hand`, `hour_clock`) les placent dans les niveaux générés.

**Le temps de chaque chose.** Tout mécanisme est zoné (il attend sa zone, puis vit sur **son horloge** :
le temps écoulé depuis le réveil de sa zone, voir *Zones* ci-dessus) : une zone se joue toujours
pareil. Un champ temporel (`time_field`) ou un gel (sablier frappé, seconde suspendue) multiplie le
temps de ce qui s'y trouve : Nova et les joueurs (jamais gelés), ennemis, tirs, plateformes et
pièges ; le Ralenti temporel s'y ajoute (ennemis et tirs). Un remontoir multiplie celui des mécanismes
qu'il entraîne par la force de son ressort.

| Objet | Propriétés | Rôle |
|---|---|---|
| `gear` (Engrenage, H1) | `teeth`, `speed` (degrés/s, signe = sens), `phase` (0-1 tour), `master` (id de la roue qui la mène), `active`, `solid` (moyeu solide) | On se tient sur sa couronne (le haut du rectangle carré, rayon = demi-côté) : elle emporte Nova dans son sens, trop pentue elle glisse puis tombe. Menée par une autre, elle tourne en sens inverse au rapport des dents. |
| `pendulum` (Balancier, H2) | `amplitude` (degrés), `period` (s), `phase` (0-1), `grip`, `active` | Axe en haut du rectangle, longueur = sa hauteur, masse (plateforme) = sa largeur. On se tient sur la masse ou on s'accroche à la tige (Haut) ; sauter garde l'élan de la masse. |
| `escapement` (Échappement, H3) | `dx`, `dy` (un cran), `steps`, `interval` (s par cran), `move` (durée du déplacement), `back` (`pingpong`, `rewind`, `loop`), `phase` (s), `solid`, `active` | Avance par crans (tic, arrêt, tac). Solide : un mur qui pousse (jamais dans un mur). |
| `winding_key` (Remontoir, H4) | `targets` (ids), `duration` (s de ressort), `ramp` (s de ralentissement final) | Frappée (attaque, pouvoir qui touche) ou action `activate` : envoie `open` à ses cibles et les entraîne ; elles ralentissent puis s'arrêtent quand le ressort est à plat (`close`). Déclencheurs `wound`, `unwound`. |
| `time_field` (Champ temporel, H5) | `factor` (0,2 à 3), `active` | Bulle (l'ellipse du rectangle) où tout va `factor` fois plus vite ; Nova en sort à sa vitesse. La `slow_zone` (qui ne ralentit que Nova) reste distincte. |
| `flash_vine` (Liane éclair, H6) | `form` (`ladder`, `bridge`), `grow`, `hold`, `wither`, `rest`, `phase` (s) | Pousse, tient, fane, repousse en boucle : une échelle (grimpable comme `ladder`, depuis le bas) ou un pont (depuis la gauche, `flipX` : la droite). |
| `bud` (Bourgeon, H7) | `radius` (px), `stay`, `regrow` (s) | S'ouvre en plateforme quand un joueur ou un écho approche, fane après `stay` s, repousse. |
| `thorn_wall` (Ronces envahissantes, H8) | `dx`, `dy` (sa course), `speed`, `damage`, `active`, `resetOnRespawn`, `hidden` | Mur d'épines qui avance (action `activate` d'un événement : déclencheur, plaque…) jusqu'au bout de sa course ; il blesse au contact et revient au départ quand Nova réapparaît. 2.219 (simulation 39, coopération 22) : avec `hidden` (« Caché au repos »), il n'est ni dessiné ni dangereux tant qu'il n'est pas lancé, jaillit du sol quand il part et disparaît au bout de sa course : posé contre une porte, il ne la bouche pas. |
| `snowflake` (Flocon porteur, H9) | `fall` (px), `speed`, `respawn` (s), `sway` (px), `phase` (0-1) | Plateforme qui descend lentement, fond en bas, se reforme en haut. |
| `frozen_hourglass` (Sablier gelé, H10) | `radius`, `duration`, `cooldown` | Frappé (ou `activate`) : fige ennemis, tirs et plateformes dans son rayon ; un tir figé ne blesse plus et sert de marche. Déclencheur `frozen`. |
| `time_loop` (Boucle, H11) | `period` (s), `targets` (ids liés en plus), `phase` | Toutes les `period` s, ce que la zone contient (pièges, ennemis, plateformes, portes, leviers, mécanismes) et ses objets liés reviennent à leur état de départ — jamais les joueurs ni ce qu'on ramasse ; un cadran annonce le retour. Déclencheur `loop`. |
| `nova_echo` (Écho de Nova, H12) | `loop` (id de la boucle), `levers` | À chaque tour, un fantôme rejoue les entrées (`InputFrame`) de chaque joueur entré dans la boucle au tour précédent, depuis l'endroit où il est entré : il tient les plaques, actionne les leviers (Interagir), frappe remontoirs et sabliers ; il ne blesse pas Nova, ne meurt pas, ne compte pas pour la sortie. |
| `pressure_plate` (Plaque de pression, H13) | `targets`, `invert` | `open` à ses cibles tant qu'un joueur, un coéquipier ou un écho se tient dessus, `close` quand il part (`invert` : l'inverse). Déclencheurs `pressed`, `released`. |
| `rewind_stone` (Pierre à rebours, H14) | `mode` (`approach`, `cycle`), `drop`, `rise`, `stay` (0 = toujours), `radius`, `period`, `phase` | Bloc tombé `drop` px sous sa place (le rectangle) qui y remonte à l'approche — le pont se reconstruit sous les pieds — ou sur un cycle. |
| `rising_rubble` (Gravats montants, H15) | `count`, `speed`, `damage`, `phase` | Pierres qui montent dans la colonne (ascenseur), blessent qui les heurte par-dessous, réapparaissent en bas. |
| `suspended_second` (Seconde suspendue, H16) | `frozen`, `running`, `phase` (s) | Zone et métronome : pendant le figé, ennemis, tirs et plateformes de la zone s'arrêtent, seuls les joueurs bougent. |
| `suspended_page` (Page suspendue, H16) | `second` (id ; vide = celle qui la contient), `drift` (`fall`, `fly`), `distance` | Plateforme pendant le figé ; au retour du temps elle tombe ou s'envole, puis revient. |
| `clock_hand` (Aiguille, H17) | `length`, `back`, `speed` (degrés/s), `angle` (départ, 0 = midi), `ticks` (crans par tour, 0 = continu), `maxSlope`, `active` | Barre qui tourne autour du centre de l'objet : on court dessus ; plus pentue que `maxSlope` Nova glisse, au-delà elle tombe — jamais à travers. |
| `hour_clock` (Heures, H18) | `hour` (s par heure), `start` (1-12), `targets` (`porte@3-5, laser`), `hours` (heures par défaut, ex. `3-5, 9`), `mode` (`open` : ouvrir ; `active` : activer) | Horloge visible : ses cibles ne s'ouvrent (ou ne s'activent) qu'à leurs heures. Déclencheur `hour` (paramètre `hour` pour une heure précise). |

Rotation (engrenage, aiguille) : le moteur est en rectangles ; sous chaque corps qui s'y tient, une
plateforme traversable suit la surface (une chaîne de segments portés par le cercle ou la barre) et le
transporte comme une plateforme mobile, sans jamais le faire entrer dans un solide.

## Événements

```json
{ "id": "ev1", "name": "Gardien vaincu", "source": "o349", "trigger": "bossDefeated",
  "once": true, "delay": 1.5,
  "actions": [ { "type": "hint", "target": "", "params": { "text": "Le passage est ouvert.", "duration": 4 } } ] }
```

* `source` : `id` de l'objet surveillé, `level` pour les déclencheurs globaux, ou
  identifiant de pouvoir pour `powerUsed` / `unlocked`.
* `trigger` : `enter`, `exit`, `activate`, `cleared`, `start`, `killed`, `bossStart`,
  `bossPhase` (avec `params.phase`, 1 = la première), `bossEnrage` (2.33 : le boss entre en
  rage), `bossLastStand` (2.33 : son dernier souffle commence), `bossDefeated`, `collected`,
  `checkpoint`, `powerUsed`, `unlocked`, `levelStart`, `time` (avec `params.seconds`) ;
  Horlogerie (simulation 23) : `wound` / `unwound` (remontoir), `pressed` / `released` (plaque
  de pression), `loop` (boucle : retour au départ), `hour` (horloge ; `params.hour` 1-12 pour
  une heure précise), `frozen` (sablier gelé frappé).
  Un entraînement qui commence à une phase rejoue d'un coup les `bossPhase` d'avant : l'arène
  est dans l'état où le combat l'aurait laissée (Singularis, 2.33).
* `actions[].type` : `open`, `close`, `toggle`, `activate`, `disable`, `enable`, `spawn`,
  `startBoss`, `showText`, `hint`, `dialogue`, `cameraPan`, `lockCamera`, `unlockCamera`,
  `shake`, `flash`, `playMusic`, `playSound`, `effect`, `addTime`, `givePower`, `heal`,
  `killPlayer`, `completeLevel`, `tutorial` (2.64 : `params.card` = une explication du didacticiel, `game/tutorial/Tutorial.h` ; le jeu s'arrête jusqu'à « Compris, je continue », chaque carte une fois) ; `target` = `id` de l'objet visé.

Les événements sont interprétés par `EventSystem` : ce sont des **données**, jamais du code.

## Cinématiques

```json
"intro": { "skippable": true, "letterbox": true, "steps": [
  { "type": "fade", "duration": 0.01, "params": { "to": 1 } },
  { "type": "cut", "duration": 0.01, "params": { "x": 2000, "y": 640 } },
  { "type": "camera", "duration": 3.0, "wait": true, "params": { "x": 600, "y": 700, "ease": "inOutSine" } },
  { "type": "text", "duration": 4.0, "wait": false, "params": { "text": "SYLVANOX", "subtitle": "Les Ruines Suspendues" } }
] }
```

Types d'étapes : `camera`, `focus`, `cut`, `zoom`, `fade`, `flash`, `shake`, `text`,
`dialogue`, `sound`, `music`, `effect`, `letterbox`, `spawnPlayer`, `hidePlayer`,
`playerWalk`, `playerAnim`, `action` (exécute une action d'événement), `wait`.
`wait: false` lance l'étape suivante sans attendre la fin de celle-ci.

Depuis la 2.92 (simulation 19), un niveau qui s'ouvre sur son `intro` attend son chronomètre : pendant
l'intro, puis la matérialisation de Nova, rien du niveau ne bouge (ennemis, plateformes, événements,
dangers) ; seuls la cinématique, la caméra et l'affichage (décor, liquides, lumières, animations des
ennemis sur place) continuent. Le niveau démarre au pas où Nova peut bouger, dans le même état pour
tous, que l'intro soit regardée ou passée. Une `action` d'intro s'applique (au passage, d'un coup) mais
ce qu'elle met en mouvement attend aussi le chronomètre, et `playerWalk` ne déplace pas Nova dans une
intro (elle ne bouge qu'à partir du chronomètre, comme quand l'intro est passée).

## Compatibilité

`formatVersion` est vérifié au chargement ; un niveau d'une version future est refusé avec
un message clair. Les champs inconnus sont ignorés, les champs absents prennent leur valeur
par défaut, ce qui permet d'ajouter des propriétés sans casser les anciens niveaux.

## Plafond et détecteur de raccourcis

Chaque niveau a un plafond invisible 48 px au-dessus du haut de ses limites (`bounds`), et
un bloc `solid` qui touche le haut du niveau monte jusqu'à ce plafond : on ne sort jamais par
le haut et on ne passe jamais au-dessus d'un mur qui atteint le haut du niveau.

`CosmicPlatformer --analyze-levels <dossier>` analyse les niveaux de la campagne
(`game/levels/LevelAnalyzer`) : espace où tient le joueur, hauteur et distance qu'il peut
franchir avec ses pouvoirs dans ce niveau, route la plus courte comparée à la route qui passe
par tous les points de contrôle (non optionnels), portes fermées au départ (arènes, leviers)
contournables. Il écrit une carte PPM par niveau (jaune : route la plus courte, bleu : route
prévue, magenta : contournement d'une porte). `--seal-levels tools/levelgen/seals` ajoute des
colonnes depuis le plafond aux endroits contournés (sans toucher aux secrets, reliques, cœurs,
lianes, courants ni ancrages) ; `tools/levelgen/levelkit.py` les intègre aux niveaux générés.
2.185 : le modèle prend les portails liés (`portal`, `link`) : entrer dans l'un fait sortir de l'autre.
`routesFrom` mesure les routes d'un point à d'autres dans ce modèle ; `tests/test_level_pyralis.cpp`
s'en sert pour vérifier que chaque relique, cœur, éclat et salle secrète est atteignable depuis le
départ, et que la sortie l'est depuis chaque secret (pas de piège). `tools/levelgen/mockup.py` dessine
la maquette d'un niveau généré (`--rows n` : bandes horizontales ; `--cols n` : tranches d'une tour).

## Note de difficulté (calculée)

La difficulté affichée (carte des planètes, fiche du niveau, éditeur) n'est **pas saisie** :
elle est calculée à partir du niveau par `game/levels/DifficultyRating.cpp` (formule versionnée,
`kRatingVersion`). Le champ `difficulty` du fichier n'est plus qu'un arrondi en étoiles de cette
note, gardé pour la compatibilité.

Le parcours prévu (départ → chaque point de passage dans l'ordre → sortie, donné par le
détecteur de raccourcis) est parcouru et on mesure ce que le joueur y rencontre :

| Composante | Mesure |
|---|---|
| Sauts | chaque passage en l'air comparé au saut complet du joueur (double saut compris : ~165 px de portée, ~100 px de hauteur avec `data/player.json`) ; au-delà de 55 % le saut compte, d'autant plus qu'il est long ou haut, **×2 si un raté est mortel** (lave, acide, pics, vide) |
| Pièges | pics (longueur, dégâts, mort instantanée), lasers (part du temps allumés), liquides mortels traversés, zones de dégâts, plateformes fragiles (délai court, sans réapparition), plateformes mobiles, glace glissante sous les pieds, points d'ancrage |
| Ennemis | ennemis à moins de 192 px du parcours : santé, dégâts, rapidité des attaques (temps d'annonce), attaques à distance, vol, téléportation, garde, renforts |
| Boss | temps qu'il faut au joueur pour le vaincre comparé au temps qu'il lui faut pour vaincre le joueur (dégâts par seconde de ses attaques, pondérés par la difficulté à les esquiver selon leur temps d'annonce, phases) |
| Points de passage | distance moyenne et maximale entre deux points de passage (ce que coûte une erreur) |
| Soins | orbes de santé et cœurs par 100 tuiles (fait **baisser** la note) |
| Temps | temps limité serré par rapport à la longueur du parcours |

Sauts, pièges et ennemis sont des **densités par 100 tuiles** de parcours. La somme pondérée
passe par une courbe saturante `5 × (1 − exp(−(brut − 6) / 8))`, arrondie à la demi-étoile.

* Campagne : `CosmicPlatformer --rate-levels data/levels/ratings.json` écrit les notes (avec le
  détail de chaque composante) ; un test vérifie que ce fichier correspond à la formule.
  `CosmicPlatformer --rate-levels` seul affiche le détail.
* Niveaux des joueurs et importés : notés en arrière-plan par le jeu (le fil principal
  n'attend jamais) ; l'éditeur affiche la note et son résumé dans *Niveau* (bouton
  *Recalculer*).

Limite connue : c'est une estimation à partir de la géométrie et des données ; elle ne joue
pas le niveau. Le détecteur suppose un joueur très habile (il prend la route la plus courte
possible) : les sauts mesurés sont ceux de cette route.

## Planètes (`data/planets/<id>.json`)

`levels` (ordre de la campagne), `unlock` : `always`, `never`, `planet:<id>` (cette planète
terminée), `planets:<id>,<id>,…` (toutes ces planètes terminées : le Noyau stellaire s'ouvre
avec `planets:sylvanox,glacior,pyralis`), `level:<id>` (ce niveau terminé). `orbit.radius`
à 0 place la planète au centre de la carte : c'est l'étoile du système (type `star`), dessinée
par le soleil de la carte.

Un niveau à une seule vie (mode `challenge`, `challengeMaxDeaths` 0, comme l'Arène des Échos)
peut n'avoir aucun checkpoint : la première chute met fin à la partie.

## Règles du niveau (2.8)

`damageFactor` (×0,25 à ×5, 1 par défaut) multiplie les dégâts que reçoit le joueur (jamais
moins d'un cœur par coup) ; `lives` (0 = illimitées) est le nombre de vies pour tout le niveau. `tutorial` (2.64, écrit seulement s'il est vrai : le didacticiel `data/tutorial/premier_envol.json`) : aucune chute n'est mortelle — Nova revient aussitôt sur la dernière terre ferme immobile (jamais une bulle ni une plateforme mobile) — et une vie perdue la ramène aussitôt au dernier point de passage.
Les deux ne sont écrits que s'ils diffèrent de leur valeur par défaut, et font partie de
l'empreinte de gameplay. La fiche du niveau affiche toujours « Dégâts reçus : ×… — Vies : … »
(le mode défi compte `challengeMaxDeaths + 1` vies).

---

[← Retour à l'accueil (README)](../README.md)

## Lave montante (2.171)

Une `damage_zone` de `style` `rising` (palette de l'éditeur : « Lave montante ») monte du bas de sa zone et
s'arrête en haut ; la toucher tue. Elle part éteinte (`active` faux) et un événement l'allume (`enable`, en
général l'`enter` d'un déclencheur) ; `disable` la fige là où elle est.

| Propriété | Sens |
|---|---|
| `speeds` | `hauteur:vitesse` séparés par des virgules : à partir de cette hauteur (cases au-dessus du bas de la zone), cette vitesse (cases par seconde). Ex. `0:1.6,16:1.08` |
| `level` | part de la zone déjà sous la lave au départ (0 à 1) |
| `margin` | à la réapparition, la lave revient à la hauteur qu'avait vue le dernier checkpoint, jamais à moins de `margin` cases sous le joueur (10) |
| `grace` | secondes où elle reste figée après une réapparition (2) |
| `maxGap` | 2.172 : plus de ces cases sous le joueur, elle rattrape son retard (0 : jamais) |
| `catchUp` | 2.172 : vitesse de ce rattrapage en cases par seconde (8) |

Le HUD montre la distance de la lave quand elle est sous l'écran. Exemple : `pyralis_04`, « La Tour de Magma »
(`tools/levelgen/pyralis_04.py`). Règle de simulation : `kSimulationVersion` 27 (28 avec `maxGap`).

## Geysers et vagues (simulation 48)

Deux mécaniques des liquides (`game/gameplay/LiquidJets.h`), réglables dans l'éditeur du jeu et dans celui du site.
Une « case » vaut 16 px. Toutes deux tournent sur l'horloge de leur zone (`LevelZones`) : elles attendent, figées,
qu'un joueur approche, puis jouent pareil quel que soit le moment où on arrive.

**Geyser** (`geyser`, palette : « Geyser d'eau », « Geyser de lave », « Geyser d'acide », « Pilier de sable ») : une colonne de liquide
jaillit de sa **bouche**, au milieu du bas de son cadre. La bouche bouillonne (`warnTime`), le jet monte (un quart du
jet, 0,3 s au plus), tient, retombe (0,3 du jet, 0,45 s au plus), puis repos jusqu'au cycle suivant.

| Propriété | Sens (défaut) |
|---|---|
| `kind` | liquide : `water`, `lava`, `acid`, `icewater`, ou `sand` : un pilier de sable (`water`) |
| `columnWidth` | largeur de la colonne en cases (2, de 1 à 16) |
| `columnHeight` | hauteur du jet au-dessus de la bouche en cases (8, de 1 à 60) |
| `period` | secondes d'un jet au suivant (4) |
| `jetTime` | secondes de la sortie du jet à son retour dans la bouche, montée et retombée comprises (1,8) ; aussi long que `period` : il monte une fois et ne retombe plus |
| `warnTime` | secondes de bouillonnement avant le jet (0,8 ; raccourci pour tenir entre deux jets) |
| `phase` | avance du cycle en secondes, pour décaler plusieurs geysers (0) |

Lave et acide tuent comme leur bassin (Nova et les ennemis qui marchent). L'eau et l'eau glacée soulèvent Nova
(330 px/s vers le haut) jusqu'au sommet de la colonne, qui est une plateforme traversable par-dessous : elle peut s'y
poser, monte et descend avec elle, et retombe quand le jet rentre dans la bouche. Le sable (`sand`, simulation 49) est inoffensif et ne
soulève personne : seul son sommet compte, une plateforme qui la porte en montant et en descendant. Un geyser sort toujours d'une
**surface plate** : un sol plat sous toute sa bouche (le dessus du solide à la hauteur de la bouche), ou un bassin
**sans vagues** (`swell` à 0) où la bouche est posée. Hors de ces cas, son cadre passe au rouge dans l'éditeur du jeu
et celui du site, et `tests/test_liquid_containment.cpp` le signale pour les niveaux livrés. À l'écran, c'est du pixel
art aux couleurs des liquides du jeu, jamais étiré (`tools/assetgen/environment/liquid_geysers.py`) : la colonne (ses
deux bords et un milieu répété sur sa largeur, qui défile vers le haut), une tête d'écume qui déborde de 4 px, et un
pied d'écume posé sur la surface (8 px de chaque côté) qui sort de la surface pendant l'alerte ; pour le sable, un
sommet plat et un monticule. Un jet dans un bassin est dessiné à partir du niveau du bassin au repos.

**Un seul dessin pour tous les liquides** : les bassins (`liquid` de `forme` `bassin`), avec ou sans vagues, sont
dessinés par `drawLiquidBody` comme la lave qui monte, les inondations des boss et le magma des raids — la lave et
l'acide avec leurs planches, l'eau et l'eau glacée avec celle de l'eau sombre dans leurs couleurs
(`liquidPoolLook`). Avec des vagues, le corps est rempli tranche par tranche sous la surface même qui blesse.

**Vagues** d'un bassin (`liquid` de `forme` `bassin`, n'importe quel `kind` ; palette : « Lave à vagues ») : le haut du
cadre est le niveau au repos ; les crêtes montent au-dessus, les creux descendent d'autant.

| Propriété | Sens (défaut) |
|---|---|
| `swell` | hauteur des crêtes au-dessus du niveau au repos, en cases (0 : surface calme ; au plus la profondeur moins 8 px) |
| `swellLength` | longueur d'onde : d'une crête à la suivante, en cases (12) |
| `swellFrequency` | crêtes qui passent en un point par seconde ; sur place, gonflements par seconde (0,5) |
| `swellMotion` | `right` (vers la droite), `left` (vers la gauche), `standing` (sur place) |

La zone qui blesse suit exactement la surface dessinée : 5 px sous elle, comme pour un bassin calme. Les nageurs y
flottent à sa hauteur, les caisses y dansent. Les rives doivent dépasser la plus haute crête (`swell` cases au-dessus du
cadre) : le test de confinement le vérifie. `waveHeight` (« Clapotis de la surface ») reste un simple frémissement
dessiné, sans effet sur le jeu.

Textures : `tools/assetgen/environment/liquid_geysers.py` (colonne, bouche, gerbe du sommet et écume des crêtes, pour
chaque liquide ; `--check` compare avec les fichiers du dépôt, `--x4 DOSSIER` écrit la version ×4 dans DOSSIER, aux
chemins des assets du jeu, pour la proposer sur le site). Règle de simulation : `kSimulationVersion` 48, coopération 31 (2.238) ; le pilier de sable : 49, coopération 32.

## Blocs écraseurs (simulation 50)

**Bloc écraseur** (`crusher`, `game/gameplay/entities/CrusherEntity.h` ; palette : « Bloc écraseur », « Pilon au guet »,
« Mur écraseur ») : un bloc **solide** qui va de sa place (son cadre) au bout de sa course (`dx`, `dy`) et revient, sur
l'horloge de sa zone. Nova peut s'y tenir : il l'emporte. Celle qui est sur son chemin est poussée devant lui ; prise
entre lui et un solide (sol, mur, plafond, autre bloc), elle est **écrasée** : elle perd une vie et revient au point de
sauvegarde, comme dans les autres pièges. Les petites créatures prises ainsi meurent ; un boss est seulement poussé. Il
marche partout, sous l'eau comme sous la lave (avec la combinaison de lave).

| Propriété | Sens (défaut) |
|---|---|
| `mode` | `slam` (au rythme : repos, alerte, frappe en accélérant, tient, remonte), `route` (trajet : aller-retour à vitesse égale, attente à chaque bout), `watch` (au guet : au repos jusqu'à ce qu'un joueur soit sur son chemin, puis comme `slam`) |
| `dx`, `dy` | course en px depuis sa place (0, 128 : vers le bas) |
| `slamSpeed` | vitesse au bout de la frappe, px/s ; il part de zéro et accélère (640) |
| `backSpeed` | vitesse du retour, px/s (70) |
| `speed` | vitesse du trajet, px/s, `route` seulement (80) |
| `rest` | repos à sa place avant de frapper, alerte comprise ; au guet, le repos minimal entre deux frappes (1,5) |
| `warn` | secondes où il tremble et rougit avant de frapper (0,5) |
| `hold` | secondes où il tient au bout (0,6) |
| `wait` | attente à chaque bout, `route` seulement (0,6) |
| `phase` | avance du cycle en secondes, pour décaler plusieurs blocs (0 ; sans effet au guet) |
| `active` | en marche au départ (vrai) ; sinon l'action « Activer » d'un événement le lance (« Désactiver » l'arrête, « Basculer ») |
| `style` | apparence : `forge` (fonte de la Forge), `basalt`, `steel` |

Une écrasée se décide ainsi, à chaque pas : le bloc avance, pousse hors de lui ce qui le chevauche (dans le sens de sa
course, ou par le côté le plus proche quand le corps ne le touche que de 4 px au plus) ; s'il reste plus d'1 px de
chevauchement, le corps était coincé. Textures : `tools/assetgen/environment/crusher.py` (`--check`, `--x4 DOSSIER`).
Règle de simulation : `kSimulationVersion` 50, coopération 33 ; `kRankingGeneration` ne change pas.

## Combinaison de lave (simulation 50)

`lava_suit` (Gameplay, 24×24) : la ramasser met à Nova la combinaison de lave pour le reste du niveau. Elle nage alors
sous la lave d'un bassin comme sous l'eau, le temps de sa réserve (8 s : la jauge « Combinaison » du HUD se vide dans la
lave et se remplit, 2 s pour 1, dehors) ; la réserve vide, la lave la tue comme sans combinaison. Les geysers de lave
tuent toujours. Dans L'Outremonde, c'est l'objet `combinaison` du catalogue (`data/outremonde/objets.json`), gardé dans
la sauvegarde (`Etat::combinaison`) : un coffre (`["combinaison", 1]`) ou l'étal le donne pour toujours.
La **lanterne de braise** (`lanterne_braise`, 2.242, affichage seul) l'accompagne : gardée pour toujours
(`Etat::lanterneBraise`, jamais dans le sac), elle porte la lumière de Nova sous la lave d'environ 5 à 15 cases ; à poser
avec des `dark_zone` sur la lave. Un coffre la donne (`["lanterne_braise", 1]`).
L'analyse d'accès (`LevelAnalyzer`) compte une `lava_suit` posée dans le niveau comme portée dès le départ, la lave d'un
bassin comme de l'eau, sans suivre la réserve (généreuse) ; `tools/levelgen/outremonde_preuve.py` en pose une au départ de
chaque salle quand le monde donne la combinaison. Une combinaison portée dès le départ peut aussi se dire par
`kLavaSuitPower` (`"lava_suit"`) dans `LevelAnalyzerOptions::extraPowers`. L'acide et les geysers de lave tuent toujours.
L'analyse suit la **réserve** : une case où la tête de Nova est sous la lave n'est nagée qu'à moins de la moitié de ce que
la réserve nage (90 px/s × 8 s) de l'air le plus proche, en passant par la lave ; aucune traversée sous la lave n'est donc
plus longue que 720 px. Une **monture qui flotte sur la lave** (la Scorielle, `"lava": true`) posée dans le niveau, ou
`kLavaMountPower` (`"lava_mount"`) dans `extraPowers`, fait du dessus de chaque bassin de lave un sol ; elle ne plonge pas.
Un niveau sans combinaison ni monture de lave est analysé comme avant.

## Murs secrets et reliques (2.172)

Un `solid` avec `grip` faux (2.183, « Accrochable sur les côtés » décoché) ne donne aucune prise sur ses côtés : Nova
n'y glisse pas et ne peut pas sauter dessus (elle tombe le long du mur) ; l'éditeur marque ses côtés en orange.

Un `solid` avec `secret` vrai (palette : « Mur secret (traversable) », qui a aussi `collision` faux) se raccorde
au terrain voisin comme s'il en faisait partie, mais se dessine devant les personnages et devient
translucide quand Nova passe derrière : c'est un passage secret. Affichage seulement, la simulation ne change pas.

Les objets `relic` sont les pièces secrètes d'un niveau (3 par niveau des planètes) : le HUD et
la fiche du niveau montrent une case par relique, de gauche à droite ; une relique déjà trouvée est
dessinée en transparence. Elles comptent quand le niveau est terminé (`relicsFound` des records).

2.178 : une planète (`data/planets/*.json`) demande `relics` reliques secrètes trouvées (toute la campagne) et
chacun de ses niveaux `levelRelics[i]` (le premier s'ouvre avec elle) ; ni médailles ni niveau précédent. Le joueur
ouvre ensuite le monde ou le niveau avec « Débloquer » (`Progression::unlockPlanet` / `unlockLevel`, gardé dans
`unlocked`) ; ce qui était déjà joué reste ouvert. Le site de gestion (Config) peut changer ces nombres sans nouvelle
version : `GET /api/v1/campaign/unlocks`, gardé hors ligne dans `online/campaign/unlocks.json`
(`server/src/campaignUnlocks.json` copie les valeurs du jeu, vérifié par `tests/test_level_noyau.cpp`). Chaque
ouverture est révélée une fois par une animation (`ui/screens/UnlockRevealScene.cpp`, `Progression::revealed`). Le monde caché n'est encore qu'un
portail sur la carte (son ombre dans la poussière, `ui/map/portal_*.png`) : il demande
`Progression::kPortalRelics` reliques et reste scellé tant que ses niveaux n'existent pas.

## Les parcours (surface rebondissante, turbo orienté)

Deux objets de la palette (catégorie Plateformes) pour bâtir des parcours, surtout pour la Boule de l'Outremonde, qui
marchent avec Nova et chacune de ses formes (`game/gameplay/entities/Parcours.h`). Ils n'existaient pas avant : un
niveau qui n'en a pas se joue exactement comme avant.

| Objet | Rôle et propriétés |
|---|---|
| `bounce_slope` « Surface rebondissante » (« Tremplin incliné » : `angle` 30) | une plaque de 8 px d'épaisseur, aussi longue que le rectangle est large, passant par son centre, inclinée de `angle` degrés (−90 à 90, au degré près ; positif : le bord droit plus haut). Personne ne s'y pose : on y rebondit **des deux côtés**, en gardant son élan. La vitesse d'arrivée à travers la plaque est rendue × `restitution` (0,9), jamais moins que `min` (260 px/s), au plus `max` (900 px/s) ; la vitesse le long de la plaque est gardée ; la vitesse totale reste sous `max`. Plus on arrive vite, plus on repart vite, dans le sens que donne l'angle (une chute droite sur une plaque à 30° repart à 30° au-dessus de l'horizontale, vers le bas de la pente). Un dash, un pouvoir qui la déplace (grappin, frappe sismique), un tuyau, une gouttière ou la terre meuble la traversent. Événement `activate` à chaque rebond |
| `boost_pad` + `angle` « Turbo orienté » | `angle` (degrés, −90 à 90 ; 0 : l'accélérateur posé sur le sol, comme avant) : l'élévation du jet au-dessus du sol dans le sens `dir` (90 : droit vers le haut). Quiconque se trouve dans son rectangle (ou posé dessus), au sol ou en l'air, est amené à `speed` px/s dans cette direction (s'il va déjà plus vite par là, rien ne change) ; le reste de sa vitesse est gardé |

Chaque forme à sa façon (`surfaceFeel`) — rebond : multiplicateur de `restitution` / de `min` ; turbo : de `speed`

| Forme | Rebond | Turbo | Pourquoi |
|---|---|---|---|
| Nova (et le joueur de la campagne, qui n'a pas de forme), Ombre | 0,75 / 1 | 1 | un rebond simple |
| Boule | 1 / 1 | 1 | elle rend tout son élan : c'est son jeu |
| Ressort | 1,1 / 1,2 | 1 | un ressort |
| Mini | 0,85 / 1,2 | 1 | légère : renvoyée plus haut |
| Géante | 0,5 / 0,7 | 0,7 | lourde |
| Foreuse | 0,45 / 0,7 | 0,6 | une machine |
| Hélicoptère | 0,6 / 0,85 | 0,8 | tenue par son rotor |
| Poisson | 0,75 / 1 | 0,8 | hors de l'eau |

Monté sur une créature, on rebondit comme Nova. L'accélérateur posé à plat (`angle` 0) garde sa règle d'avant pour
toutes les formes (`speed` donnée telle quelle).

Dessins : `sprites/objects/parcours.png` (`tools/assetgen/environment/parcours_art.py`, `--scale 4 --out DOSSIER`
pour le ×4) : plaque, embouts, membrane qui vibre au rebond, chevron qui montre le sens du jet ; flammes du turbo.

## Mécaniques 2.176

Règles de simulation (`kSimulationVersion` 29, coop 12), toutes dans la palette de l'éditeur (« Mur de lave »,
« Porte à chrono (levier) », « Bloc rouge », « Bloc bleu », « Interrupteur de couleur », « Plateforme au rythme »,
« Accélérateur », « Bloc à pousser », « Tapis roulant ») :

| Objet | Rôle et propriétés |
|---|---|
| `damage_zone` `rising` + `dir` | « Mur de lave » : `dir` `up` (défaut), `right` ou `left` ; la lave avance dans ce sens sur la largeur de sa zone. `speeds`, `maxGap`, `margin` se comptent alors en cases le long de ce sens ; le HUD dit « N cases derrière vous » |
| `lever` + `duration` | « Porte à chrono » : avec `duration` > 0 (s), il ouvre ses `targets`, montre un compte à rebours, puis les referme ; on peut le tirer à nouveau une fois le temps écoulé |
| `color_block` | `color` `red` (solide au départ) ou `blue` ; une seule couleur est solide à la fois ; un bloc qui doit réapparaître attend qu'aucun joueur ne soit dedans. Une mort remet le rouge. 2.221 : `group` (vide : tout le niveau) ; un interrupteur ou un bloc d'un groupe n'inverse que les blocs de ce groupe, un interrupteur sans groupe les inverse tous. `color` `green` : un passage, absent au départ, là tant qu'il est ouvert (`open`/`on`, `close`/`off`, `toggle`/`activate` : un levier à `duration` l'ouvre quelques secondes) ; une mort le referme |
| `color_switch` | Nova le touche (ou l'action `toggle`) : toutes les couleurs s'inversent ; avec `group` (2.221), seulement celles de son groupe |
| `beat_platform` | solide pendant `on` s sur chaque `period` s de l'horloge du niveau, décalé de `offset` ; clignote `warn` s avant de disparaître ; ne réapparaît jamais dans un joueur |
| `boost_pad` | posé comme un tapis (le haut sur le sol) : un joueur qui s'y tient est lancé à `speed` px/s (520) dans le sens `dir` ; avec `angle` (voir « Les parcours ») c'est un turbo orienté |
| `conveyor` + `speed` | tapis roulant autonome (px/s, négatif vers la gauche) : il emporte les joueurs posés dessus ; 0 garde l'ancien tapis du Titan Mécanique |
| `push_block` | caisse que Nova pousse en marchant contre elle au sol, à `speed` px/s (110) ; elle tombe, porte les joueurs, n'entre jamais dans un joueur ; une mort ou l'action `reset` la remet à sa place ; 2.229 : elle suit une plateforme mobile et monte avec elle au lieu de la traverser |
| `melt_ice` | glace qui fond : `melt` s passées dessus (en tout ; elle regèle deux fois plus lentement quand on la quitte) et elle disparaît `refreeze` s |
| `vanish_floor` | sol en cases de 16 px : une case où Nova a marché s'efface `delay` s après qu'elle l'a quittée ; revient après `respawn` s (0 : seulement à la mort) |
| `current` | zone de courant (vent, eau) : emporte les joueurs dedans dans le sens `dir` (`right`, `left`, `up`, `down`) à `speed` px/s, en plus de leur mouvement ; `active` (actions `activate`, `disable`, `toggle`). Simulation 54 (2.241, `game/player/WaterMounts.h`) : il emporte aussi les créatures (un boss tient bon, une créature lourde selon sa résistance au recul, une monture selon sa part `current`), les caisses que personne ne porte et les montures montées (leur part `current`) ; `dir` `cw` / `ccw` en fait un tourbillon (autour du centre de son ellipse, `pull` de 0 — il fait tourner — à 1 — il tire droit vers son centre) ; `on` > 0 et `off` > 0 en font un jet : `on` s de jet, `off` s de pause dont les `warn` dernières font des bulles, `phase` (part du cycle) pour décaler. Préréglages : « Courant fort », « Tourbillon », « Tourbillon aspirant », « Jet d'eau ». Un tourbillon se dessine avec sa texture animée (`tools/assetgen/environment/whirlpools.py` → `sprites/objects/whirlpool.png`, et `server/site/whirlpool-art.js` pour l'éditeur du site) : un entonnoir d'eau vu d'en haut, étiré à son cadre, serré quand `pull` vaut 0,5 ou plus, tournant au rythme de `speed`, en miroir pour `ccw` ; un courant droit, par des stries d'eau et d'écume qui filent dans son sens à sa `speed`, un jet entre deux bouffées par ses bulles (`tools/assetgen/environment/current_flow.py` → `sprites/objects/current_flow.png`, `server/site/current-flow-art.js`) |
| `color_key` | clé de couleur (`color` : `red`, `blue`, `green`, `yellow`) ramassée en la touchant ; gardée même après une mort |
| `key_door` | porte de couleur : s'ouvre pour de bon quand un joueur la touche avec une clé de sa couleur (la clé est dépensée) ; action `open` |
| `portal` | portail relié à `link` (id d'un autre portail) : on ressort en bas de l'autre, avec son élan ; il faut en sortir avant qu'il ne reprenne le joueur |
| `cannon` | canon : le joueur qui le touche y est tenu `delay` s, puis tiré tout droit vers `dir` (`up`, `up_right`, `up_left`, `right`, `left`) à `speed` px/s sur `range` px (comme un dash), et retombe |
| `zipline` | tyrolienne du coin haut-gauche de la boîte au coin bas-droit (`dir` `right`) ou du haut-droit au bas-gauche (`left`) : attrapée en l'air, elle emporte le joueur jusqu'au bout à `speed` px/s ; un saut la fait lâcher |
| `tide` | marée pilotée (2.177) : ciblée par un levier, une plaque ou un récepteur, `open` monte de `rise` px la surface du liquide `liquid` (son fond reste) à `speed` px/s, `close` la redescend, `toggle` inverse ; `up` : haute au départ |
| `balance` | balance (2.177) : deux plateaux de `pan` px aux bouts de la boîte ; le côté le plus chargé (joueurs, caisses) descend jusqu'à (hauteur − 16) / 2 px et soulève l'autre, à `speed` px/s ; à poids égal, les deux reviennent à niveau |
| `cracked_wall` | mur fissuré (2.177) : solide, brisé pour de bon par l'explosion d'une bombe (ou l'action `break`) |
| `crystal_block` | cristal résistant (simulation 52, les Cavernes de cristal ; `game/gameplay/entities/CrystalEntities.h`) : solide, il éclate pour de bon après `hits` coups (1 à 9, 3 par défaut) : coup d'épée, Dash, charge, morsure ou piétinement d'une monture, Impulsion, Frappe sismique, tir chargé. Deux coups d'une même attaque (moins de 0,3 s d'écart) ne comptent qu'une fois ; il se fend à chaque coup (4 états dessinés). Action `break` : il éclate. Émet `break` |
| `crystal_melt` | cristal fondant (simulation 52) : solide, aucun coup ne l'entame (il le dit une fois) ; seuls les tirs de feu d'une monture (`fire` d'une attaque de monture : la Scorielle, la Wyverne) le font fondre, pour de bon, après `heat` tirs (1 à 9, 3 par défaut). Action `break` : il fond. Émet `break`. Textures des deux : `tools/assetgen/environment/cristaux_cavernes.py` (`--check`, `--x4 DOSSIER`), qui habille aussi une barrière de Dash posée contre la roche des Cavernes (`crystal_rock`) |
| `crystal_regrow` | cristal repoussant (simulation 55) : solide, un seul coup (les mêmes que pour `crystal_block`) le brise, et il repousse `regrow` s plus tard (1 à 20, 4 par défaut), jamais sur un joueur ni une créature (il attend que la place soit libre) ; il clignote sa dernière seconde. Une vie perdue le remet entier. Actions : `break` le brise, `close` le fait repousser dès que possible. Émet `break` et `regrow` |
| `crystal_chime` | cristal chantant (simulation 55) : suspendu, on le traverse ; il sonne quand on le frappe (coups de `crystal_block`, Onde, boomerang), sa note d'autant plus aiguë que son rang `order` (1 à 9) est haut, et il porte autant d'encoches. Les cristaux d'un même `group` frappés dans l'ordre 1, 2, 3… s'allument ; au dernier, le groupe est résolu pour de bon et chacun ouvre (`open`) ses `targets`. Un coup hors de son tour les éteint tous. Action `reset` (s'il n'est pas résolu). Émet `solve` |
| `bomb` | bombe (2.177) : touchée (ou `activate`), sa mèche brûle `fuse` s puis elle explose : `damage` aux joueurs à moins de `radius` px, murs fissurés brisés dans ce rayon ; elle revient `respawn` s plus tard |
| `dark_zone` | zone d'obscurité (2.177, affichage seulement) : tant que le joueur suivi est dedans, le monde s'assombrit de `darkness` (0 à 1), seules les lumières restent |
| `circuit` | circuit logique (2.179) : leviers, plaques et récepteurs le ciblent ; dès que `need` de ses entrées sont actives (1 : OU, toutes : ET), il envoie `open` à ses `targets`, puis `close` quand elles retombent sous `need` ; `invert` inverse les deux. Chaque émetteur compte une fois (un levier sans durée bascule sa propre entrée) |
| `carry_block` | caisse à porter (2.179) : au sol à côté d'elle, Interagir la soulève au-dessus de la tête, Interagir encore la lance devant à `throw` px/s, Bas + Interagir la pose au sol devant elle (2.216, s'il n'y a rien là ; avant, Interagir soulevait aussi une seconde caisse plus proche, il prend désormais toujours celle qu'on porte) ; portée, elle ne bloque rien ; posée, elle tombe, glisse jusqu'à l'arrêt et sert de marche ; la mort de son porteur (ou `reset`) la remet à sa place, comme une chute de plus de 10 tuiles sous sa place (`back` : de plus de tant de px, 2.216 ; depuis la 2.229, seulement une fois arrêtée là, jamais en plein vol, ou dès qu'elle sort du bas du niveau) ; posée sur une plaque de pression ou un plateau de balance, elle pèse comme un bloc à pousser. 2.229 (simulation 43) : lancée, elle part d'au-dessus de sa tête telle qu'elle est alors, ou de devant elle sous un plafond ; sur la tête d'un joueur, elle continue sa course au lieu de s'arrêter en l'air ; elle suit une plateforme mobile, qui la soulève au lieu de la traverser (le bloc à pousser aussi). 2.230 (simulation 44) : qui se tient dessus (ou sur un bloc à pousser) pendant qu'une plateforme l'emporte part avec elle ; `float` (vrai par défaut, « Flottable ») : dans l'eau ou l'eau glacée elle flotte, son tiers haut hors de l'eau, et sert de radeau ; faux, elle coule comme avant ; la lave et l'acide la font toujours couler |
| `gravity_zone` | gravité inversée (2.181, simulation 31) : tant qu'elle est `active` (`open`, `close`, `toggle` d'un levier, d'une plaque ou d'un récepteur), un joueur dont le centre est dedans tombe vers le haut : le plafond devient son sol, Bas reste « vers ses pieds », son dash et son grappin visent toujours à l'écran. Sortir de la zone (ou mourir) rend la gravité du niveau ; tomber au-dessus du haut du niveau est une chute. Sans effet sur une monture |
| `mini_planet` | mini-planète (2.181, simulation 31) : un corps rond de rayon `core` px au centre de sa boîte ; dans le cercle inscrit dans la boîte (son champ), un joueur est attiré vers son centre et en fait le tour (Gauche/Droite le long de son sol, Saut s'en éloigne) ; ses pouvoirs et attaques se reposent dans le champ ; en sortir (un saut assez fort) rend la gravité du niveau avec la vitesse acquise. Les tuiles du champ arrêtent le joueur : laisser le champ vide. `spin` (°/s) ne fait que tourner son dessin. Sans effet sur une monture |

### Tuyaux et blocs à frapper (2.186, simulation 34, coop 17)

Dans la palette : « Tuyau », « Tuyau au plafond », « Brique », « Bloc à fragments », « Bloc à cœur »,
« Bloc à liane ». Dessins : `sprites/objects/pipes_blocks.png` (`tools/assetgen/environment/pipes_blocks_art.py`).

| Objet | Rôle et propriétés |
|---|---|
| `pipe` | tuyau solide relié à `link` (id d'un autre tuyau ; posé dans l'éditeur, le second se relie tout seul au premier). Debout sur son ouverture (`dir` `up`, le milieu du joueur au-dessus de l'ouverture), Bas (debout, accroupi, ou une glissade qui y arrive) le fait entrer : il s'enfonce 0,45 s, ressort du tuyau relié en 0,45 s (en montant d'un tuyau `up`, en tombant d'un tuyau `down` posé au plafond) ; pendant le trajet il ne bouge pas, ne prend aucun coup. Il ne reprend le joueur qu'une fois Bas relâché (la touche elle-même, lue à chaque pas : rejouable). Sans `link` : une sortie seulement. Déclencheur `activate` à chaque entrée |
| `hit_block` | bloc solide frappé par la tête d'un joueur qui saute dessous (son propre bloc seulement, pas son voisin) ou par une frappe sismique par-dessus. `contents` : `brick` (défaut : il casse pour de bon, déclencheur `break`), `shards` (un fragment par coup, `count` coups ; comptés dans les fragments du niveau), `heart` (un cœur de cristal : +1 cœur maximum, sans effet pendant un défi), `health` (soin de 1), `vine` (une liane grimpable de `count` cases de 16 px pousse au-dessus de lui, à 160 px/s). Une fois donné, il reste un bloc vide et solide. Déclencheur `activate` à chaque don. 2.221 : `invisible` — ni vu ni solide (on le traverse, on tombe au travers) tant qu'une tête ne l'a pas frappé par-dessous ; il apparaît alors, solide, et donne ce qu'il contient |

Le détecteur de chemins (`LevelAnalyzer`) passe par les tuyaux reliés, compte une brique comme une
plateforme (cassée par-dessous, traversée par une frappe sismique) et la liane comme une échelle.

[← Retour à l'accueil (README)](../README.md)
