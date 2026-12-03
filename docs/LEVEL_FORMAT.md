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
  vitesse relative à la caméra, `fill`, `offset`, `repeatX`, `tint`…).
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
plus de pouvoirs à la suite que d'emplacements reçoit une station au milieu. Les pouvoirs
des zones facultatives (reliques, cœurs) y sont aussi proposés, pour que tout reste
récupérable.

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
| Terrain | `solid` — `material` : `ruin_stone`, `ancient_metal`, `crystal`, `root` (Sylvanox), `basalt`, `obsidian`, `forge_metal` (Pyralis), `glacier_ice` (glissante), `snow_rock`, `frost_metal` (Glacior) |
| Plateformes | `oneway` (`style` : `ruin_bridge`, `tech_ledge`, `root_branch`, `basalt_ledge`, `chain_grate`, `ice_ledge`, `snow_bridge`), `moving_platform` (2.33 : `orbit` — elle tourne autour de sa place, `dx` / `dy` = rayons de l'ellipse, `phase` = angle de départ, signe de `dx` = sens), `crumble_platform` (`style` : `ruins`, `basalt`, `ice`, `star` ; 2.33 : `onEvent` — elle ne cède qu'à une action `activate` / `break`, et reste cassée), `power_gate` (`power` : `dash` mur de cristal, `teleport` barrière de phase, `wave` barrière d'énergie — aussi dissoute par le Tir chargé —, `impulse` rocher fissuré, `shield` rideau de plasma, `ground_pound` sol fissuré), `bounce_pad`, `ladder`, `bubble` (2.64 : bulle porteuse — elle part quand Nova s'y pose, la porte de `dx`, `dy` à `speed` px/s, éclate au bout et renaît à sa place après `respawn` s) |
| Dangers | `spikes`, `liquid` (`kind` : `acid`, `water`, `lava`, `icewater` — l'eau et l'eau glacée se nagent), `damage_zone` (2.33 : `active` faux = éteinte jusqu'à un `enable` ; `style` : `toxic`, `plasma` ; `bounce` : projette vers le haut), `slow_zone` (`style` du nuage : `spores`, `frost`, `ash`), `laser` |
| Gameplay | `player_start`, `checkpoint` (`label` ; `optional` : point d'une route alternative ou d'un détour, que le détecteur de raccourcis n'exige pas), `exit`, `shard`, `relic`, `health_orb` (`amount`, 2 par défaut ; 2.33 : `hidden` — invisible et intouchable jusqu'à une action `spawn` / `activate`), `energy_orb`, `power_unlock` (`power` parmi les 10 pouvoirs), `heart_container` (`hearts` : cœurs maximum en plus pour le niveau) |
| Interactifs | `door`, `lever`, `receptor` (activé par l'Onde ou le Tir chargé), `sign`, `grapple_point` (point d'ancrage du Grappin) |
| Ennemis | `enemy` (`enemy` = identifiant de définition, `patrol`, `faceLeft`, `dormant`, `boss`) |
| Zones | `trigger`, `combat_zone` (`doors`, `waves` = vagues d'ennemis séparées par `;`, `lockCamera`, `music`, `announce`, `skullColor` couleur de la tête de mort sur la barre de progression, `bossKeepsDamage` — vrai par défaut — le boss de l'arène garde ses blessures et sa phase quand le joueur meurt ; un boss vaincu le reste), `camera_zone`, `secret_area`, `updraft` (courant ascendant : `strength` vitesse de montée, `vent` grille au sol ; activable par événements) |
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
  `checkpoint`, `powerUsed`, `unlocked`, `levelStart`, `time` (avec `params.seconds`).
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
