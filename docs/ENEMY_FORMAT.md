[← Retour à l'accueil (README)](../README.md) · [Entités modifiées par un admin](online/ENEMY_REVISIONS.md)

# Format des entités (`cosmic.enemy`) et paquet `.cenemy`

Ce document décrit **complètement** le format d'une entité (ennemi ou boss) tel que le jeu le lit, et les
règles qu'une entité **créée par un administrateur** doit suivre : pour les admins qui écrivent ou retouchent
une entité à la main, et pour les outils extérieurs qui en produisent (générateurs, éditeurs de sprites).

Une entité, ce sont **trois fichiers** :

| Fichier | Contenu |
|---|---|
| `enemy.json` | la définition (format `cosmic.enemy`) : statistiques, comportement, attaques, pouvoirs, boss… |
| `animation.json` | le découpage de sa planche : taille d'une image, pivot, clips |
| `sprite.png` | sa planche : PNG RGBA 8 bits, une ligne par clip, images de gauche à droite |

Dans ADMINISTRATION › **Ennemis** : *Créer nouveau*, *Dupliquer*, *Importer…*, *Exporter*, *Supprimer…*, et le code brut
de l'entité sélectionnée (*Copier*, *Modifier le code* → *Appliquer*). Toute entité créée, dupliquée ou
importée est vérifiée par le jeu, **publiée en ligne d'abord** (le serveur la vérifie de nouveau avec les
mêmes règles), puis **téléchargée par chaque jeu** à sa connexion, au moment sûr suivant (fenêtre « Nouvelles entités »,
[online/ENEMY_REVISIONS.md](online/ENEMY_REVISIONS.md) § 6). Les entités
natives (livrées avec le jeu) restent en lecture seule : leurs révisions se publient depuis leur éditeur
([online/ENEMY_REVISIONS.md](online/ENEMY_REVISIONS.md)).

Code : `game/enemies/EnemyDefinition.*` (le parseur), `game/enemies/EnemyPackage.*` (les règles, le paquet),
`game/online/EnemyRevisions.*` et `game/online/EnemySync.*` (téléchargement), `ui/screens/AdminEnemies*`
(l'onglet), `ui/screens/AssetUpdateScene.*` (la fenêtre bloquante, commune avec les textures), `server/src/enemyFormat.ts` et
`server/src/enemyFormat.json` (les mêmes règles côté serveur), `server/src/enemyRevisions.ts` (routes) ; les mécaniques
facultatives (§ 2.3) : `game/enemies/EnemyEgg.cpp`, `game/enemies/EnemyMechanics*.cpp`.

## 1. Le paquet `.cenemy`

Une archive **ZIP** (deflate) qui contient **exactement** trois fichiers, à la racine, sans dossier :

```
enemy.json       "animation": "animation.json"
animation.json   "texture": "sprite.png"
sprite.png
```

Refusé : une autre entrée (dossier, lien, `readme.txt`…), un fichier en double ou manquant, `enemy.json` de
plus de 256 Kio, `animation.json` de plus de 64 Kio, `sprite.png` de plus de 4 Mio, un paquet de plus de
16 Mio, un taux de compression supérieur à 250 (bombe ZIP), une archive abîmée (CRC).

*Exporter* écrit, dans le **dossier des exports** du jeu, celui des paquets `.cplanet`
(`<dossier utilisateur>/exports`), **les deux formes** de l'entité, sous le même nom (puis `<id>_2`… : jamais
par-dessus un paquet ou un dossier existant) :

```
exports/<id>.cenemy          le paquet
exports/<id>/enemy.json      ses trois fichiers, exactement comme dans le paquet
exports/<id>/animation.json  ("animation": "animation.json", "texture": "sprite.png") :
exports/<id>/sprite.png      le dossier se réimporte tel quel (glissé, ou ses fichiers choisis)
```

La fenêtre affiche les deux chemins (*Copier* sur chacun) et *Ouvrir le dossier* (celui des trois fichiers).
Une entité native exportée peut ne pas passer l'import (la planche d'un boss dépasse souvent 2048 pixels) : la
fenêtre le dit.

*Importer…* ouvre une petite fenêtre qui accepte, **glissés sur la fenêtre du jeu** (la zone « Glissez ici… »
s'allume pendant le glisser) ou choisis :

1. un paquet `.cenemy` (reconnu à son nom ou à son contenu ZIP) : lu aussitôt ;
2. ses **trois fichiers**, un par un ou ensemble, dans n'importe quel ordre, en plusieurs fois : chacun va dans
   sa **case** (`enemy.json`, `animation.json`, `sprite.png`) selon **son contenu**, jamais son nom — le PNG à
   sa signature, la définition à `"format": "cosmic.enemy"`, l'animation à `clips` / `frameWidth`. Chaque case
   montre le nom du fichier reçu et ✓, ou pourquoi il est refusé (« c'est la planche PNG, pas la définition »,
   « JSON illisible, ligne 4 », « fichier trop grand »…), et se vide avec *Retirer*. *Choisir…* sous une case
   ouvre le sélecteur de fichiers pour ce seul fichier (clavier, manette) ; *Trois fichiers…* en choisit
   plusieurs d'un coup. Dès que les trois cases sont pleines, la vérification et l'aperçu s'ouvrent ; *Retour*
   garde les cases (un fichier corrigé, glissé de nouveau, remplace l'ancien et relance la vérification) ;
3. un **dossier** qui contient les trois fichiers (ses `.json` et `.png`, à sa racine ; à défaut, son paquet
   `.cenemy`) : le dossier d'*Exporter*, par exemple ;
4. une définition JSON **collée depuis le presse-papiers**, dont `animation` nomme une animation déjà dans le
   jeu (liste en § 6.5).

Des fichiers glissés sur l'onglet **Ennemis** alors que la fenêtre est fermée l'ouvrent et la remplissent ; un
`.json` ou un `.png` seul n'est jamais pris pour un paquet. Un fichier qui n'est rien des trois est refusé avec
sa raison (« notes.json : JSON ni de définition (format cosmic.enemy) ni d'animation (clips) »).

Tout est vérifié (§ 5), puis un **aperçu** montre ses animations (chaque clip à tour de rôle, *<* et *>*),
ses statistiques et ses attaques ; rien n'est publié avant *Importer*. Un identifiant déjà pris propose
*Renommer* (un identifiant libre est proposé : `<id>_2`…) ou, pour une entité créée en ligne seulement,
*Remplacer* (sa révision suivante) ; une entité native n'est jamais remplacée.

À la publication, les fichiers prennent leurs chemins définitifs, nommés d'après l'entité et les 12 premiers
chiffres hexadécimaux de leur SHA-256 (jamais remplacés : une ancienne révision garde ses fichiers) :

```
animations/online/<id>_<sha12 de animation.json>.json      "texture": "sprites/enemies/online/<id>_<sha12>.png"
sprites/enemies/online/<id>_<sha12 du PNG>.png
enemy.json : "animation": "animations/online/<id>_<sha12>.json"
```

*Supprimer…* (une entité créée en ligne seulement : une native est livrée avec le jeu et la campagne,
générée par `tools/levelgen`, l'utilise ; son bouton est grisé avec la raison) ouvre une fenêtre qui
montre où elle est utilisée, lu dans les fichiers eux-mêmes : les niveaux de la communauté et les niveaux de
la campagne modifiés en ligne dont la version actuelle la place (le serveur les lit ; le nombre d'objets de
chacun), les niveaux de l'éditeur de cet ordinateur, et les entités qui la nomment (une invocation… : elles
bloquent la suppression). Son identifiant se tape pour confirmer. La suppression est une **pierre tombale**
(`enemy_deletions`, migration `0252_enemy_deletions.sql`), jamais un effacement : ses révisions et ses
fichiers restent, son identifiant n'est jamais repris, les anciennes versions des niveaux, leurs replays et
leurs records restent vérifiables. Elle quitte le manifeste public (liste `deleted` : les nouveaux jeux ne la
téléchargent plus, les jeux qui l'ont la gardent pour ces anciennes versions, cachée de leurs listes et
palettes), aucune définition ni aucun niveau publié ensuite ne peut la nommer. Chaque niveau en ligne qui la
place reçoit, dans le même lot, une **nouvelle version sans ses objets** préparée par le jeu de l'admin (une
révision de campagne : empreinte, manifeste, note ; un niveau de la communauté : son paquet reconstruit),
que le serveur vérifie (exactement ces niveaux, chacun l'ancien fichier sans ses objets) ; ses anciennes
versions ne changent pas, ses classements repartent de zéro. Un niveau de l'éditeur du joueur la perd à sa
prochaine ouverture (fichier enregistré sans elle, une fois, avec « N objets retirés : entité supprimée »).

*Dupliquer* copie l'entité sélectionnée (native ou non) sous `<id>_copie` (puis `<id>_copie_2`…) et le nom
« … (copie) », **avec sa propre copie** de l'animation et de la planche (des chemins à son nom) : modifier
l'une ne change jamais l'autre. *Créer nouveau* publie une entité minimale (nom, identifiant libre, sans
attaque) sur une animation du jeu choisie dans la liste, avec son aperçu, puis ouvre son éditeur ; un import
avec *Remplacer* lui donne ensuite sa propre animation.

## 2. `enemy.json`

Un objet JSON. Tout champ inconnu est **refusé** (une faute de frappe ne passe pas). Les champs absents
prennent leur défaut. Nombres : finis, dans leur plage (sinon refusé, jamais ramené dans la plage).

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `animation` **(obligatoire)** | chemin | — | 1 à 160 car. | son animation : `animation.json` dans un paquet ; une animation du jeu (`animations/glowmite.json`…) pour une définition collée |
| `armorPlates` | objet | — | *armorPlates* | armure cassable : des plaques avant ses PV (§ 2.3) |
| `attackRange` | nombre | `28` | 0 à 5000 | distance à laquelle il attaque |
| `attacks` | liste | `[]` | 48 au plus | ses attaques (voir *Attaques*) |
| `boss` | objet | — | *boss* | présent = c'est un boss (voir *Boss*) |
| `bossKind` | texte | `""` | 0 à 40 car. | affichage seul : le genre d'un boss dans le bestiaire de l'Outremonde — `gardien` (aussi quand le champ manque), `champion`, `errant`, `cache`. Lu par aucune règle du jeu ; n'entre pas dans les empreintes ; une copie faite dans l'éditeur ne le garde pas |
| `bounce` | objet | — | *bounce* | réglages du rebond (avec `"movement": "bounce"`, § 2.3) |
| `chaseSpeedMultiplier` | nombre | `1.6` | 0,1 à 5 | × vitesse pendant une poursuite |
| `contactDamage` | nombre | `1` | 0 à 50 | dégâts infligés au contact de Nova |
| `damageMultipliers` | objet | `{}` | valeurs -4 à 10 | `{type de dégâts: multiplicateur}` (1 = normal, 0 = immunisé, < 0 : le soigne, § 2.3) |
| `deathSpawn` | objet | — | *deathSpawn* | `{id, count}` : entités qui apparaissent à sa mort (division) |
| `description` | texte | `""` | 0 à 600 car. | texte libre de la fiche |
| `detectionRange` | nombre | `140` | 0 à 5000 | distance à laquelle il repère Nova |
| `disguise` | objet | — | *disguise* | mimique : déguisée en objet jusqu'à ce que Nova approche (§ 2.3) |
| `egg` | objet | — | *egg* | l'œuf : à sa première mort, il éclot en sa rage s'il n'est pas brisé à temps (§ 2.3) |
| `elderOf` | texte | `""` | 0 à 40 car. | affichage seul : forme aînée de cette espèce (son `id`), rangée juste après elle dans le bestiaire de l'Outremonde. Lu par aucune règle du jeu ; n'entre pas dans les empreintes ; une copie faite dans l'éditeur ne le garde pas |
| `enrage` | objet | — | *enrage* | rage au seuil de PV, une fois (§ 2.3) |
| `family` | liste | `ground` | `family` | famille (liste plus bas) : icône et classement |
| `fleeHealthRatio` | nombre | `0` | 0 à 1 | fuit sous cette part de ses PV (0 = jamais) |
| `fleeMaxDistance` | nombre | `88` | 16 à 480 | distance de fuite au plus (px) |
| `flying` | booléen | `false` |  | vole (ignore la gravité) |
| `format` **(obligatoire)** | texte | `cosmic.enemy` | `cosmic.enemy` | toujours `cosmic.enemy` |
| `frontShield` | objet | — | *frontShield* | garde de face : bloque les coups venus de devant (§ 2.3) |
| `fuse` | objet | — | *fuse* | compte à rebours : explose à 0 (§ 2.3) |
| `hopVelocity` | nombre | `220` | 0 à 2000 | impulsion des sauts (`hop`) |
| `hp` | nombre | `2` | 1 à 10000 | points de vie |
| `id` **(obligatoire)** | texte | — | `a-z`, `0-9`, `_`, 3 à 40 car. | identifiant unique : 3 à 40 caractères parmi `a-z`, `0-9`, `_` ; jamais celui d'une entité native |
| `knockbackResist` | nombre | `0` | 0 à 1 | résistance au recul (0 = aucune, 1 = totale) |
| `light` | objet | `{}` | *light* | `{color, radius}` : sa lumière |
| `link` | objet | — | *link* | jumeaux liés : se relèvent l'un l'autre (§ 2.3) |
| `loseRange` | nombre | `260` | 0 à 10000 | distance à laquelle il la perd (au moins `detectionRange`) |
| `mount` | objet | — | *mount* | domptable : Nova la monte une fois affaiblie (§ 2.3) |
| `movement` | liste | `patrol` | `movement` | déplacement au repos (liste plus bas) |
| `name` **(obligatoire)** | texte | — | 1 à 80 car. | nom affiché (éditeurs, bestiaire, barre du boss) |
| `needsLineOfSight` | booléen | `true` |  | doit la voir pour la repérer |
| `outremonde` | texte | `""` | 0 à 40 car. | native de l'Outremonde : la clé de sa région (`racines`, `conduits`, `sables`, `forge`, `lacs`). Hors campagne (ni galerie, ni statistiques, ni nouveautés) ; dossier « Outremonde › sa région » des éditeurs. N'entre pas dans les empreintes des niveaux |
| `packId` | texte | `""` | 0 à 40 car. | sa meute (celle d'un `packLeader`, § 2.3) |
| `packLeader` | objet | — | *packLeader* | chef de meute (§ 2.3) |
| `phase` | objet | — | *phaseCycle* | intangible par cycles (§ 2.3) |
| `powers` | objet | `{}` | *powers* | pouvoirs : `teleport`, `defend`, `reinforcements` (voir plus bas) |
| `preferredDistance` | nombre | `110` | 0 à 5000 | distance gardée par `keepDistance` |
| `pullAura` | objet | — | *pullAura* | aura d'aimant : attire ou repousse Nova (§ 2.3) |
| `reaction` | liste | `chase` | `reaction` | réaction quand il la repère (liste plus bas) |
| `rewards` | objet | `{}` | *rewards* | `{score, drops}` : score et objets lâchés |
| `scale` | nombre | `1` | 0,25 à 4 | échelle du dessin (la boîte ne change pas) |
| `shadow` | objet | — | *shadow* | écho de Nova : refait son chemin avec un retard (§ 2.3) |
| `size` | [x, y] | `[14, 10]` | 2 à 400 | boîte de collision `[largeur, hauteur]` en pixels du monde |
| `sounds` | objet | `{}` | *sounds* | `{hurt, death, alert}` : ses sons |
| `speed` | nombre | `40` | 0 à 1000 | vitesse de déplacement (px/s) |
| `stealPower` | objet | — | *stealPower* | voleur de pouvoir (§ 2.3) |
| `tint` | couleur | `#ffffff` | `#rrggbb[aa]` | couleur multipliée sur son sprite (blanc = ses couleurs) |
| `totem` | objet | — | *totem* | invulnérable tant que son totem tient (§ 2.3) |
| `variantOf` | entité | `""` | une entité ou `""` | identifiant de l'entité dont c'est une variante |

### 2.1 Pouvoirs (`powers`)

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `defend` | objet | — | *defend* | `{enabled, duration, cooldown}` : se protège |
| `reinforcements` | objet | — | *reinforcements* | `{enabled, radius}` : alerte ses voisins |
| `teleport` | objet | — | *teleport* | `{enabled, cooldown, range}` : se téléporte |

`powers.teleport` :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `cooldown` | nombre | `4` | 0,1 à 60 | délai (s) |
| `enabled` | booléen | `false` |  | actif |
| `range` | nombre | `110` | 0 à 2000 | portée (px) |

`powers.defend` :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `cooldown` | nombre | `3.5` | 0 à 60 | délai (s) |
| `duration` | nombre | `1.2` | 0 à 10 | durée (s) |
| `enabled` | booléen | `false` |  | actif |

`powers.reinforcements` :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `enabled` | booléen | `false` |  | actif |
| `radius` | nombre | `220` | 0 à 2000 | rayon d'alerte (px) |

### 2.2 Récompenses, division, lumière, sons

`rewards` :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `drops` | liste | `[]` | 8 au plus | objets lâchés `[{type, chance}]` |
| `score` | entier | `100` | 0 à 100000 | score à sa mort |

Un objet de `rewards.drops` :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `chance` | nombre | `0.5` | 0 à 1 | probabilité (0..1) |
| `type` **(obligatoire)** | liste | `energy_orb` | `drop` | objet (liste plus bas) |

`deathSpawn` :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `count` | entier | `2` | 0 à 6 | combien |

Un **boss** à `deathSpawn` se divise (2.240, simulation 51) : à ses premiers PV à zéro, il disparaît et laisse ses `count` enfants (qui peuvent se diviser à leur tour) ; sa barre de vie suit ce qui reste de sa descendance, et il ne meurt (« bossDefeated », récompenses) qu'avec le dernier d'entre eux.

| `id` **(obligatoire)** | entité | — | une entité | entité qui apparaît (jamais elle-même) |

`light` :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `color` | couleur | `#ff4d6d` | `#rrggbb[aa]` | couleur |
| `radius` | nombre | `30` | 0 à 1000 | rayon (px) |

`sounds` :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `alert` | nom | `sounds/enemy_alert.wav` | `sound` ou `""` | repère Nova |
| `death` | nom | `sounds/enemy_death.wav` | `sound` ou `""` | mort |
| `hurt` | nom | `sounds/enemy_hurt.wav` | `sound` ou `""` | touché |

### 2.3 Mécaniques facultatives

Chacune est un bloc facultatif (ou `"movement": "bounce"`) que **toute** entité peut porter, seule ou avec
d'autres. Absent, l'entité joue exactement comme avant (sa définition, l'empreinte de ses niveaux, les
classements et les replays ne changent pas). Tout se joue dans la simulation à 120 Hz, sans hasard : les
records, les replays et le TAS les rejouent à l'identique (l'empreinte d'état de chaque pas contient ce que
chaque mécanique active retient). Code : `game/enemies/EnemyEgg.cpp`, `game/enemies/EnemyMechanics*.cpp` ;
éditeur : onglet **IA › Mécaniques** (chaque mécanique une case à cocher, ses réglages dessous) et l'onglet
**<dev>** (le JSON). Les champs de chaque bloc suivent les règles du § 5 (plages, listes, noms qui existent).

Ne vont pas sur un **boss** (il a ses phases) : `egg`, `fuse`, `link`, `disguise`, `shadow`. Un œuf et des
jumeaux liés s'excluent (chacun décide de sa première mort).

#### L'œuf (`egg`)

À sa **première mort**, l'entité laisse un œuf là où elle est tombée (il tombe au sol, même d'un volant) :
sa petite boîte (`size`), ses PV (`hp`), son clip (`anim` : ses images sont ses fissures, de l'œuf intact à
l'éclosion, choisies par le temps écoulé), un anneau qui se vide au-dessus de lui (rouge sur son dernier tiers),
un battement de plus en plus rapide et un tremblement avant l'éclosion. Il ne bouge pas, ne blesse pas, ne
résiste à aucun coup (aucune immunité) et ne gèle pas. **Brisé à temps** (ou perdu : un liquide mortel, un
trou) : c'est sa vraie fin (score, objets lâchés, « killed » du niveau). **Pas brisé** : au bout de
`hatchSeconds` il éclot, une seule fois, en sa **rage** (elle-même avec `rage`, ou l'entité `rageId`, jamais
un boss), qui ne pond plus ; sa fin en rage est sa vraie fin. L'entité garde son identifiant d'objet, son
invocateur et ses créatures : les arènes et les statistiques la suivent comme une seule.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `anim` | clip | `egg` | un clip de l'animation | clip de l'œuf (ses fissures, image par image) |
| `hatchSeconds` | nombre | `6` | 1 à 60 | secondes avant l'éclosion |
| `hp` | nombre | `3` | 1 à 10000 | PV de l'œuf |
| `rage` | objet | `{}` | *rage* | sa forme éclose (voir ci-dessous) |
| `rageId` | entité | `""` | une entité ou `""` | entité qui éclot (`""` = elle-même ; jamais elle-même nommée) |
| `size` | [x, y] | `[10, 12]` | 2 à 400 | boîte de l'œuf |

`rage` (et `enrage`, ci-dessous, qui y ajoute `hpRatio` mais pas `hp`) :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `anim` | clip | `rage` | un clip | clip joué au repos et en mouvement (absent de la planche : `idle` / `move`) |
| `cooldownMultiplier` | nombre | `1` | 0,1 à 4 | × délais de ses attaques |
| `damageMultiplier` | nombre | `1` | 0 à 4 | × dégâts de ses attaques et de son contact (50 au plus) |
| `hp` | nombre | `0` | 0 à 10000 | `rage` seulement : ses PV en rage (0 = les siens) |
| `light` | objet | — | *light* | sa lumière en rage |
| `scaleMultiplier` | nombre | `1` | 0,5 à 2 | × taille du dessin (sa boîte ne change pas) |
| `score` | entier | `= rewards.score` | 0 à 100000 | score de sa vraie fin en rage |
| `speedMultiplier` | nombre | `1` | 0,2 à 4 | × vitesse |
| `tint` | couleur | `#ffffff` (`enrage` : `#ff9080`) | `#rrggbb[aa]` | teinte multipliée sur son sprite |

Clips : `egg.anim`, et `rage.anim` quand elle éclot en elle-même.

```json
"egg": {"hatchSeconds": 6, "hp": 3, "anim": "egg", "size": [12, 14],
        "rage": {"hp": 5, "speedMultiplier": 1.35, "cooldownMultiplier": 0.6, "scaleMultiplier": 1.15,
                 "light": {"color": "#ffd23c", "radius": 40}, "score": 300, "anim": "rage"}}
```

#### Rage au seuil (`enrage`)

Quand ses PV tombent à `hpRatio` de son maximum, **une seule fois**, elle entre en rage : un éclair blanc, sa
teinte (rouge par défaut) qui pulse, et les mêmes réglages que `rage` (sans `hp` : elle garde ses PV).

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `hpRatio` | nombre | `0.3` | 0,01 à 0,99 | part de ses PV où elle enrage |
| … | | | | les champs de `rage` ci-dessus, sauf `hp` |

Clip : `enrage.anim` (`rage` par défaut). Exemple : `"enrage": {"hpRatio": 0.3, "speedMultiplier": 1.4, "anim": "rage"}`.

#### Compte à rebours (`fuse`)

Allumée (`trigger` : à son apparition, quand elle voit Nova, ou quand elle est touchée), ses secondes
s'affichent au-dessus d'elle, elle pulse de plus en plus vite et bipe chaque seconde. À 0 elle **explose**
(dégâts et recul dans `radius`, l'effet `effect`, le son `sound`) et meurt : battue, mais **sans score ni objet**.
Tuée allumée, elle explose aussitôt, sauf `defuseByKill` ; tuée éteinte, elle n'explose pas.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `beep` | nom | `sounds/timer_tick.wav` | `sound` ou `""` | bip de chaque seconde |
| `chain` | booléen | `false` | | son explosion allume la mèche des autres dans son rayon |
| `damage` | nombre | `2` | 0 à 50 | dégâts de l'explosion |
| `defuseByKill` | booléen | `false` | | tuée avant 0, elle n'explose pas |
| `effect` | nom | `explosion` | `effect` | effet de l'explosion |
| `knockback` | nombre | `280` | 0 à 3000 | recul |
| `radius` | nombre | `48` | 8 à 400 | rayon de l'explosion (px) |
| `resetOnHit` | booléen | `false` | | un coup relance le compte |
| `seconds` | nombre | `3` | 0,5 à 60 | durée du compte |
| `sound` | nom | `sounds/bomb_explode.wav` | `sound` ou `""` | son de l'explosion |
| `trigger` | liste | `sight` | `spawn`, `sight`, `hit` | ce qui l'allume |

Exemple : `"fuse": {"seconds": 3, "trigger": "sight", "radius": 56, "damage": 2, "chain": true}`.

#### Rebond (`"movement": "bounce"`, `bounce`)

Elle se déplace comme une balle, à sa vitesse (`speed`), sa trajectoire renvoyée par les sols, les murs et les
plafonds ; chaque rebond l'accélère de `gain` jusqu'à `maxSpeed`. Avec `bouncyTop`, Nova qui tombe sur sa tête
**rebondit** (élan `boost`) au lieu d'être blessée. `bounce` n'est accepté qu'avec `"movement": "bounce"`.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `angle` | nombre | `45` | 5 à 85 | direction de départ (degrés au-dessus de l'horizontale, vers où elle regarde) |
| `boost` | nombre | `360` | 100 à 900 | élan vers le haut que Nova prend sur sa tête |
| `bouncyTop` | booléen | `false` | | Nova rebondit sur sa tête |
| `gain` | nombre | `0` | 0 à 200 | vitesse gagnée à chaque rebond (px/s) |
| `maxSpeed` | nombre | `0` | 0 à 1000 | vitesse maximale (0 = sa vitesse) |

Exemple : `"movement": "bounce", "speed": 90, "bounce": {"gain": 8, "maxSpeed": 160, "bouncyTop": true}`.

#### Jumeaux liés (`link`)

Deux entités liées par un rayon : celles dont les objets du niveau ont la même propriété `linkGroup`, sinon la
plus proche de la même entité (deux apparues ensemble). Quand l'une tombe, l'autre la **relève** avec tous ses PV
après `reviveSeconds` (un anneau le montre), sauf si elle tombe aussi à temps : c'est alors leur vraie fin à
toutes les deux. Tombée, elle est traversée par les coups. Le rayon peut blesser Nova (`beamDamage`).

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `beamColor` | couleur | `#96e6ff` | `#rrggbb[aa]` | couleur du rayon |
| `beamDamage` | nombre | `0` | 0 à 50 | dégâts du rayon à Nova (0 = aucun) |
| `range` | nombre | `480` | 32 à 4000 | au-delà, pas de lien |
| `reviveSeconds` | nombre | `4` | 0,5 à 60 | délai avant de relever l'autre |

Exemple : `"link": {"reviveSeconds": 3, "beamDamage": 1, "beamColor": "#b48cff"}`.

#### Garde de face (`frontShield`)

Les coups venus du cône devant elle (`angle`) sont **bloqués** (étincelles, un son, son arc s'illumine) ; elle
tourne vers Nova à `turnSpeed` : Nova peut passer derrière elle ou au-dessus.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `angle` | nombre | `120` | 10 à 300 | angle gardé (degrés) |
| `sound` | nom | `sounds/shield_block.wav` | `sound` ou `""` | son d'un coup bloqué |
| `turnSpeed` | nombre | `2.5` | 0,1 à 30 | vitesse de rotation (radians par seconde) |

Exemple : `"frontShield": {"angle": 110, "turnSpeed": 1.8}`.

#### Mimique (`disguise`)

Elle a l'air d'un objet du jeu (l'éclat, l'orbe de vie ou l'orbe d'énergie, dessinés avec leurs planches) jusqu'à
ce que Nova arrive à `revealRange` (ou la frappe) : elle se révèle (son clip `anim`) et se bat. Ce n'est pas un
objet : elle ne compte pas dans les objets du niveau, et ne blesse pas tant qu'elle est déguisée.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `anim` | clip | `reveal` | un clip | clip de sa révélation |
| `as` | liste | `shard` | `shard`, `health_orb`, `energy_orb` | objet imité |
| `revealRange` | nombre | `40` | 4 à 400 | distance de révélation (px) |

Clip : `disguise.anim`. Exemple : `"disguise": {"as": "shard", "revealRange": 48, "anim": "reveal"}`.

#### Totem (`totem`)

Invulnérable tant que son totem tient : une autre entité placée dans le niveau (la propriété `totem` de son
objet nomme l'objet du totem) ou apparue à `offset` de ses pieds (x vers où elle regarde), reliée par un rayon.
Le totem brisé, elle est étourdie `stun` secondes et peut être blessée.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `beamColor` | couleur | `#78ffaa` | `#rrggbb[aa]` | couleur du rayon |
| `id` **(obligatoire)** | entité | — | une entité (jamais elle-même) | entité qui apparaît comme son totem |
| `offset` | [x, y] | `[-40, 0]` | -1000 à 1000 | où il apparaît, depuis ses pieds |
| `stun` | nombre | `2` | 0 à 30 | secondes d'étourdissement quand il tombe |

Exemple : `"totem": {"id": "totem_de_braise", "offset": [-48, 0], "stun": 2}`.

#### Écho de Nova (`shadow`)

Une ombre qui refait le chemin de Nova `delay` secondes derrière elle (ses positions de la simulation, pas à
pas) ; elle blesse au contact et peut être indestructible.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `delay` | nombre | `1.5` | 0,2 à 10 | retard (s) |
| `destructible` | booléen | `true` | | peut être détruite |

Exemple : `"shadow": {"delay": 1.2, "destructible": true}`.

#### Chef de meute (`packLeader`, `packId`)

À la mort du chef, les entités de sa meute (même `packId`) **fuient**, **enragent** (leur `enrage`, sinon
vitesse × 1,3 et délais × 0,7) ou sont **étourdies**, pendant `seconds`.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `effect` | liste | `flee` | `flee`, `enrage`, `stun` | ce que fait la meute |
| `packId` **(obligatoire)** | texte | — | 1 à 40 car. | sa meute |
| `seconds` | nombre | `5` | 0,5 à 60 | durée de la fuite ou de l'étourdissement |

`packId` (texte, 0 à 40 car., à la racine) : la meute dont l'entité fait partie. Exemple :
`"packLeader": {"packId": "loups_de_cendre", "effect": "flee", "seconds": 4}` sur le chef,
`"packId": "loups_de_cendre"` sur les membres.

#### Voleur de pouvoir (`stealPower`)

Ses coups (contact, attaques, tirs) prennent à Nova un de ses pouvoirs actifs pendant `seconds` : sa touche ne
fait plus rien, son icône est grisée avec le temps restant. Le voleur tué, le pouvoir revient aussitôt.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `seconds` | nombre | `6` | 0,5 à 60 | durée du vol |

Exemple : `"stealPower": {"seconds": 6}`.

#### Absorbeur d'élément (`damageMultipliers` négatifs)

Un multiplicateur **négatif** soigne l'entité de |multiplicateur| × les dégâts de ce type (jamais au-delà de ses
PV), avec des particules de soin et un nombre vert. Exemple : `"damageMultipliers": {"projectile": -1}`.

#### Armure cassable (`armorPlates`)

`plates` plaques de `plateHp` chacune prennent les coups avant ses PV : fissures sur la plaque entamée, une
plaque brisée tombe. Avec `weakBack`, un coup de dos atteint ses PV.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `plateHp` | nombre | `2` | 0,1 à 1000 | solidité d'une plaque |
| `plates` | entier | `3` | 1 à 12 | nombre de plaques |
| `weakBack` | booléen | `false` | | point faible dans le dos |

Exemple : `"armorPlates": {"plates": 3, "plateHp": 2, "weakBack": true}`.

#### Phase (`phase`)

Tous les `cycleSeconds`, pendant `phaseSeconds`, elle devient **intangible** (translucide, traversée par les
coups et les tirs, elle ne blesse pas) ; elle clignote `telegraph` secondes avant.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `cycleSeconds` | nombre | `5` | 0,5 à 60 | durée d'un cycle |
| `phaseSeconds` | nombre | `1.5` | 0,1 à 60 | durée intangible (plus courte que le cycle) |
| `telegraph` | nombre | `0.5` | 0 à 5 | annonce (s) |

Exemple : `"phase": {"phaseSeconds": 1.5, "cycleSeconds": 4, "telegraph": 0.5}`.

#### Aura d'aimant (`pullAura`)

Dans `radius`, Nova est attirée (`strength` > 0) ou repoussée (< 0), toujours moins vite qu'elle ne court ; dans
`coreRadius`, elle est blessée.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `coreDamage` | nombre | `1` | 0 à 50 | dégâts du cœur |
| `coreRadius` | nombre | `0` | 0 à 400 | rayon du cœur qui blesse (0 = aucun) |
| `radius` | nombre | `120` | 8 à 1000 | portée (px) |
| `strength` | nombre | `50` | -140 à 140 | attraction (px/s ; < 0 : repousse) |

Exemple : `"pullAura": {"radius": 140, "strength": 60, "coreRadius": 14, "coreDamage": 1}`.

#### Domptable (`mount`, 2.155)

Affaiblie sous `tameRatio` de ses PV, Nova la dompte avec la touche Interagir : elle quitte le niveau (comptée
vaincue, sans score ni objets) et Nova la monte jusqu'à la fin du niveau. Ses PV encaissent les coups et les pièges à
la place de ceux de Nova ; à 0, elle s'enfuit et Nova est éjectée, invulnérable un instant. Son endurance paie le vol
(`flyer`), l'escalade (`climber`) et ses attaques ; elle revient au sol (dans l'eau pour `swimmer`). Un volant se
pilote (2.157, simulation 25) : Saut tenu en l'air garde l'altitude, Haut monte, Bas descend ; Saut relâché, ses ailes
freinent la chute (Bas seul pour piquer). À 0, il plane.

**Chaque monture se déplace à sa façon (2.168, simulation 26, `game/player/MountFeel.h`)** — la maquette validée en
2.167, chiffrée pour la créature de référence de chaque sorte (`drake_coureur`, `wyverne`, `drake_grimpeur`,
`drake_nageur`) ; une autre créature de la même sorte la met à l'échelle de ses données (`speed` : vitesses,
`jump` : vitesse du saut, `effortSpeed` : battements, escalade, nage et coup de queue, `effortCost` : leurs coûts,
`staminaRegen` : la récupération), comparées à celles de la référence ; depuis la 2.236, `accel`, `weight` et `glide`
(1 par défaut : la référence telle quelle) changent son départ, sa chute et son vol plané. Saut tenu 0,14 s d'avance, 0,12 s après le
bord ; l'endurance revient 0,35 s après le dernier effort.

* **Coureur** : trot (180 px/s), puis après 0,55 s d'élan dans la même direction le galop (jusqu'à 270 px/s) ; au
  galop, son bond monte 30 % plus haut et l'élan se garde en l'air. Un mur ou un demi-tour le remet au trot.
* **Volant** : Saut tenu en l'air bat des ailes en rythme (un battement toutes les 0,28 s, 10 d'endurance, Haut :
  plus fort), sinon il plane (55 px/s de descente, élan jusqu'à 230 px/s) ; Bas pique (jusqu'à 500 px/s) et, en
  sortant du piqué, sa vitesse se change en élan vers l'avant. Son endurance revient aussi en vol plané, au quart de
  son rythme au sol : jamais assez pour voler sans fin (un battement le monte de 3 px par point d'endurance).
* **Grimpeur** : il s'agrippe au mur qu'il touche (en tombant, en poussant vers lui, ou avec Haut ; depuis le sol avec
  Haut), y tient presque sans effort (4 par seconde, 16 en grimpant), se hisse seul sur le rebord en haut ; Saut :
  saut mural, Haut + Saut : bond le long du mur ; à bout de souffle, il glisse.
* **Nageur** : dans l'eau il nage avec élan dans toutes les directions, remonte flotter à la surface (60 % dans
  l'eau) qui le retient ; Saut : coup de queue (14 d'endurance), seul moyen de jaillir hors de l'eau, élan gardé.

Hors de son élément dans l'eau, une monture nage comme Nova. Les replays des simulations 24 et 25 gardent les
déplacements d'avant (ceux de Nova, multipliés). Interagir la fait descendre (au sol, sauf un volant ; dans l'eau pour un nageur) : elle attend là, comme elle
a été laissée. Sur elle, ni pouvoirs ni coups de Nova : ses attaques à la place (Attaque, puis les touches des
pouvoirs 1 à 3) : le HUD montre alors ses attaques (icônes `ui/icons_mount.png`, touche, coût, recharge) au lieu des
pouvoirs, et le menu pause son « Guide de la monture ». Pas de boss (`boss`) domptable. Les replays d'avant la 2.155 (simulation 24) ne domptent jamais.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `accel` | nombre | `1` | 0,5 à 2 | (2.236) × son départ, son arrêt, ses demi-tours, son pilotage en l'air et sa nage ; écrit seulement s'il n'est pas 1 |
| `attacks` | liste | `[]` | 0 à 4 *mountAttack* | ses attaques une fois domptée |
| `effortCost` | nombre | `30` | 0 à 1000 | endurance par seconde de vol ou d'escalade |
| `effortSpeed` | nombre | `170` | 20 à 600 | vitesse du vol, de l'escalade ou de la nage (px/s) |
| `glide` | nombre | `1` | 0,5 à 2 | (2.236) × la descente d'un volant en vol plané (sous 1 : il plane plus longtemps) |
| `lava` | booléen | `false` | | (2.242, simulation 50) elle flotte sur la lave : montée, elle vogue sur un bassin de lave à 6 px de fond, monte et descend avec ses vagues, dévale leurs pentes (elle surfe), Saut la fait bondir ; on n'en descend qu'au sol ; un geyser de lave la brûle (elle s'enfuit, Nova tombe, épargnée 1 s par les jets). Sauvage, la lave ne la tue pas. Clips en plus : `float` (à flot, immobile), `surf` (à flot, en mouvement). Exemple : la Scorielle (`tools/contentgen/outremonde.py`, planche `tools/assetgen/characters/outremonde_scorielle.py`) |
| `current` | nombre | `1` | 0 – 1 | (2.241, simulation 54) la part de la poussée d'un courant qu'elle subit, montée ou sauvage (1 : comme Nova ; 0,25 : la Plombeline, qui nage contre les plus forts) |
| `surf` | booléen | `false` | | (2.241, simulation 54, nageuse) à la surface, elle chevauche l'eau à 40 % de sa hauteur, monte et descend avec la houle et dévale ses pentes ; son coup de queue (Saut) traverse un courant ou un jet. Exemple : l'Ondoyelle |
| `dive` | booléen | `false` | | (2.241, simulation 54, nageuse) laissée à elle-même sous l'eau, elle garde sa profondeur (elle ne remonte plus) ; Bas l'envoie au fond plus vite. Clip en plus : `dive` (elle descend, le nez en avant). Exemple : la Plombeline (`tools/contentgen/outremonde.py`, planche `tools/assetgen/characters/outremonde_plombeline.py`) |
| `hp` | nombre | `6` | 1 à 1000 | ses PV une fois domptée |
| `jump` | nombre | `1.15` | 0,5 à 2 | saut (× celui de Nova) |
| `kind` | liste | `runner` | `runner`, `flyer`, `climber`, `swimmer` | coureur, volant, grimpeur (s'accroche aux murs), nageur |
| `seat` | nombre | `0.45` | 0 à 1 | hauteur de la selle, comptée depuis ses pattes (part de sa hauteur sous Nova, assise dessus depuis la 2.157) |
| `speed` | nombre | `1.3` | 0,5 à 3 | course (× celle de Nova) |
| `stamina` | nombre | `100` | 10 à 1000 | endurance |
| `staminaRegen` | nombre | `35` | 0 à 1000 | endurance rendue par seconde |
| `tameRatio` | nombre | `0.35` | 0,05 à 1 | domptable sous cette part de ses PV |
| `weight` | nombre | `1` | 0,5 à 2 | (2.236) son poids : × sa chute (gravité en tombant, chute la plus rapide, piqué) et, divisée, sa flottaison |

*mountAttack* :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `count` | entier | `1` | 1 à 7 | tirs du souffle |
| `cooldown` | nombre | `0.5` | 0,05 à 30 | recharge (s) |
| `damage` | nombre | `2` | 0 à 50 | dégâts |
| `effect` | texte | `hit_spark` | un effet | effet à l'impact |
| `fire` | booléen | `false` | | (simulation 52) ses tirs (souffle) sont du feu : ils font fondre les cristaux fondants (`crystal_melt`) qu'ils touchent. Écrit seulement s'il est vrai. La Scorielle, la Wyverne |
| `kind` | liste | `bite` | `bite`, `breath`, `charge`, `stomp` | morsure (devant), souffle (tirs), charge (ruée), piétinement (autour) |
| `name` | texte | `Morsure` | 1 à 80 car. | nom affiché (bestiaire) |
| `projectile` | texte | `fireball` | un clip de tir | dessin du souffle |
| `range` | nombre | `28` | 4 à 600 | portée (souffle, morsure), distance (charge) ou rayon (piétinement) |
| `sound` | texte | `sounds/slash.wav` | un son | son |
| `speed` | nombre | `260` | 20 à 1200 | vitesse des tirs (px/s) |
| `spread` | nombre | `12` | 0 à 90 | écart entre les tirs (°) |
| `stamina` | nombre | `10` | 0 à 1000 | endurance par attaque |

Exemple : `"mount": {"kind": "flyer", "tameRatio": 0.4, "hp": 8, "stamina": 120, "effortCost": 35, "attacks":
[{"name": "Souffle", "kind": "breath", "damage": 1, "stamina": 15, "count": 3, "range": 160}]}`.

#### Les entités de démonstration

`tools/assetgen/enemy_packages.py` dessine et écrit des paquets `.cenemy` prêts à importer qui combinent ces
mécaniques (leurs copies de test : `tests/data/enemies/`, vérifiées par `--check`, par `tests/test_enemy_egg.cpp`
et par `tests/test_enemy_mechanics.cpp`). À publier dans cet ordre (une entité nommée doit déjà exister) :

| Paquet | Entité | Mécaniques |
|---|---|---|
| `mini_rapace` | Mini-rapace | (appelé par le mini phénix) |
| `mini_phenix` | Mini Phénix | œuf et rage, appel des mini-rapaces |
| `bombillon` | Bombillon | compte à rebours en chaîne |
| `rebondeur` | Rebondeur | rebond, tête rebondissante, rage au seuil |
| `jumeau_spectral` | Jumeau spectral | jumeaux liés (rayon qui blesse), phase |
| `templier` | Templier | garde de face, rage au seuil |
| `coffre_affame` | Coffre affamé | mimique (un éclat), absorbe les tirs |
| `totem_chaman` | Totem du chaman | (le totem du chaman) |
| `chaman_cendre` | Chaman de cendre | totem, chef de meute (la bande du chaman) |
| `ombre_de_nova` | Ombre de Nova | écho de Nova |
| `voleur_eclat` | Voleur d'éclat | voleur de pouvoir, armure cassable (dos nu), membre de la bande du chaman |

## 3. Attaques (`attacks`)

Chaque attaque est **annoncée** (`telegraph`), **active** (`active`), puis suivie d'une **récupération**
(`recover`) pendant laquelle l'entité est vulnérable. Tous les champs sont acceptés sur toute attaque ;
chaque type n'utilise que les siens (table 3.1), les autres sont ignorés.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `accel` | nombre | `0` | -3000 à 3000 | accélération du tir le long de sa trajectoire (px/s² ; < 0 : il freine, s'arrête et reste suspendu, § 3.2) |
| `active` | nombre | `0.2` | 0 à 10 | durée de l'attaque elle-même (s) |
| `armor` | nombre | `0` | 0 à 1 | `shell` : dégâts reçus dans sa carapace (0 = 0,35) |
| `armSeconds` | nombre | `1` | 0 à 10 | une mine : posée, elle s'arme après ce temps (s, § 3.2) |
| `arms` | entier | `0` | 0 à 8 | `spiral`, `orbit`, `prism` (2 = deux rayons) : bras |
| `attackAnim` | clip | `attack` | un clip de l'animation | clip joué pendant l'attaque (doit exister) |
| `beamTexture` | nom | `""` | `beam` ou `""` | `laser`, `prism` : texture du rayon (liste plus bas ; apparence seulement) |
| `beamWidth` | nombre | `14` | 4 à 48 | épaisseur du rayon texturé (apparence seulement) |
| `boomerang` | booléen | `false` | | le tir va jusqu'à la portée `range` puis revient à son tireur (§ 3.2) |
| `bounceDamping` | nombre | `0` | 0 à 1 | part du rebond perdue sur un sol (§ 3.2) |
| `bounceOnPlayerAttack` | booléen | `false` | | un coup de Nova le renvoie à son tireur (parade, § 3.2) |
| `stunShooter` | nombre | `0` | 0 à 10 | paré, il étourdit son tireur ce temps (s) quand il le touche (0 = il le blesse seulement, § 3.2) |
| `bounceSpeed` | nombre | `1` | 0,1 à 1,5 | vitesse gardée à chaque rebond (§ 3.2) |
| `bounces` | entier | `0` | 0 à 6 | `prism`, `shell` : rebonds ; projectiles : ricochets (§ 3.2) |
| `burstInterval` | nombre | `0.3` | 0,05 à 3 | secondes entre deux salves |
| `bursts` | entier | `1` | 1 à 8 | salves pendant l'attaque |
| `color` | couleur | `#ff4d6d` | `#rrggbb[aa]` | `laser`, `prism` : couleur du rayon |
| `cooldown` | nombre | `1.5` | 0 à 60 | délai avant de la refaire (s) |
| `count` | entier | `1` | 1 à 24 | projectiles par tir |
| `curse` | nombre | `0` | 0 à 1 | `hex` : part de ses sauts que garde Nova maudite (0 = 0,72) |
| `damage` | nombre | `1` | 0 à 50 | dégâts |
| `duration` | nombre | `0` | 0 à 60 | types de boss : durée de l'effet (0 = celle du type) |
| `eruptionEffect` | nom | `eruption_fire` | `effect` | `eruption` : effet de l'éruption |
| `explosionRadius` | nombre | `0` | 0 à 200 | > 0 : les projectiles explosent |
| `fuse` | nombre | `0` | 0 à 10 | > 0 : tir à retardement, explose après ce temps (s, § 3.2) |
| `gravity` | nombre | `0` | -3000 à 3000 | gravité des projectiles |
| `grip` | nombre | `0` | 0 à 1 | `frost_floor` : adhérence du sol gelé (1 = normale) |
| `height` | nombre | `0` | 0 à 600 | types de boss : hauteur (0 = celle du type) |
| `hitEffect` | nom | `""` | `effect` ou `""` | effet de particules à l'impact (`""` = celui par défaut) |
| `homing` | nombre | `0` | 0 à 12 | les projectiles tournent vers Nova (rad/s) |
| `homingTime` | nombre | `1.2` | 0 à 6 | … pendant ce temps (s) |
| `id` **(obligatoire)** | texte | `attack` | 1 à 40 car. | identifiant unique dans l'entité (`a-z`, `A-Z`, `0-9`, `_`, `-`) |
| `knockback` | nombre | `170` | 0 à 3000 | recul infligé |
| `laserLength` | nombre | `320` | 0 à 5000 | `laser`, `prism` : longueur du rayon |
| `lead` | nombre | `0` | 0 à 1 | 0..1 : vise où Nova sera |
| `leapTime` | nombre | `0.8` | 0,3 à 2 | `leap` : durée du vol |
| `look` | liste | `""` | `look` ou `""` | apparence d'un effet durable (liste plus bas) |
| `lungeSpeed` | nombre | `260` | 0 à 3000 | `lunge`, `charge` (et types de boss) : vitesse de l'élan |
| `maxSummoned` | entier | `4` | 1 à 16 | `summon` : en même temps au plus |
| `mine` | booléen | `false` | | le tir est une mine de proximité (§ 3.2) |
| `maxSpeed` | nombre | `0` | 0 à 3000 | vitesse maximale du tir qui accélère (0 = 3 × la sienne) |
| `minRange` | nombre | `0` | 0 à 5000 | distance minimale pour la choisir |
| `name` | texte | `= id` | 1 à 80 car. | nom affiché |
| `orbitFirst` | nombre | `0` | 0 à 10 | les tirs tournent autour du tireur ce temps (s) avant de partir vers Nova (§ 3.2) |
| `orbitRadius` | nombre | `0` | 0 à 300 | rayon de leur orbite (0 = juste autour de lui) |
| `origin` | [x, y] | — | -1000 à 1000 | point de départ des tirs `[x, y]` depuis ses pieds (x vers où il regarde) |
| `pierce` | entier | `0` | 0 à 8 | le tir traverse ce nombre de joueurs touchés (§ 3.2) |
| `pierceWalls` | booléen | `false` | | le tir traverse le décor (§ 3.2) |
| `projectile` | nom | `drone_bolt` | `projectile` | projectile (liste plus bas) |
| `projectileRadius` | nombre | `0` | 0 à 40 | rayon de collision (0 = automatique) |
| `projectileSpeed` | nombre | `160` | 0 à 3000 | vitesse des projectiles |
| `pull` | nombre | `0` | 0 à 140 | `vortex`, `well`, `belt` : vitesse d'aspiration (toujours sous celle de Nova) |
| `radius` | nombre | `0` | 0 à 600 | types de boss : rayon (0 = celui du type) |
| `rainHeight` | nombre | `220` | 40 à 800 | `rain` : hauteur d'apparition au-dessus de Nova |
| `range` | nombre | `28` | 0 à 5000 | portée à laquelle elle est choisie |
| `recover` | nombre | `0.5` | 0 à 10 | récupération, où il est vulnérable (s) |
| `shotHp` | entier | `0` | 0 à 3 | Nova détruit le tir en ce nombre de coups ou de tirs (0 = jamais, § 3.2) |
| `slow` | nombre | `0` | 0 à 1 | > 0 : ralentit Nova à cette part de sa vitesse |
| `slowDuration` | nombre | `0` | 0 à 10 | durée du ralentissement (s) |
| `stun` | nombre | `0` | 0 à 5 | 2.236 : > 0, un coup reçu paralyse Nova ce temps (s) : ses entrées sont ignorées ; jamais raccourci par un coup plus faible (simulation 56 : porté par toutes les attaques et leurs tirs, plus seulement `slam`) |
| `poison` | nombre | `0` | 0 à 12 | simulation 56 : > 0, un coup reçu empoisonne Nova ce temps (s) : un cœur perdu toutes les 2 s, jamais le dernier ; pendant ce temps ses fioles de soin soignent moitié moins (le demi-cœur passe à la fiole suivante) ; ni l'armure, ni le bouclier, ni le clignotement d'après un coup ne l'arrêtent |
| `burn` | nombre | `0` | 0 à 6 | simulation 56 : > 0, un coup reçu enflamme Nova ce temps (s) : un cœur perdu toutes les 0,75 s, jusqu'au dernier ; l'eau (nager, plonger) l'éteint aussitôt, et rien ne s'enflamme dans l'eau |
| `quake` | booléen | `false` | | 2.236, `slam` et `leap` : à l'impact, le sol de toute la salle tremble (L'Outremonde : la salle de l'impact ; ailleurs, son arène ou 640 px de chaque côté) : chaque joueuse au sol y est touchée (dégâts, `stun`), même loin ; en l'air, épargnée |
| `sound` | nom | `""` | `sound` ou `""` | son de l'attaque (`""` = aucun) |
| `split` | entier | `0` | 0 à 12 | > 0 : à sa fin, le tir éclate en autant de fragments (§ 3.2) |
| `splitDamage` | nombre | `0` | 0 à 50 | dégâts d'un fragment (0 = ceux de l'attaque) |
| `splitProjectile` | nom | `""` | `projectile` ou `""` | projectile des fragments (`""` = `shard_small`) |
| `splitSpeed` | nombre | `0` | 0 à 3000 | vitesse des fragments (0 = 0,75 × celle du tir) |
| `splitSpread` | nombre | `0` | 0 à 360 | écart entre les fragments (degrés, 0 = tout autour) |
| `spread` | nombre | `0` | -360 à 360 | écart entre projectiles (degrés) |
| `sticky` | nombre | `0` | 0 à 10 | le tir colle où il touche le décor ce temps (s), puis tombe (§ 3.2) |
| `stagger` | nombre | `0` | 0 à 1 | `rain`, `eruption` : impacts l'un après l'autre (s) |
| `summonCount` | entier | `2` | 1 à 8 | `summon` : entités par appel |
| `summonId` | entité | `glowmite` | une entité | `summon` : entité appelée (doit exister) |
| `sweepDegrees` | nombre | `0` | -360 à 360 | `laser` : balayage (degrés) |
| `telegraph` | nombre | `0.5` | 0 à 10 | durée de l'avertissement (s) |
| `telegraphAnim` | clip | `telegraph` | un clip de l'animation | clip joué pendant l'avertissement (doit exister) |
| `telegraphSound` | nom | `sounds/enemy_telegraph.wav` | `sound` ou `""` | son de l'avertissement (`""` = aucun) |
| `trail` | liste | `""` | `trail` ou `""` | le tir laisse une traînée dangereuse : `fire`, `ice`, `poison`, `shock` (§ 3.2) ; un `dive` aussi, sur tout son piqué (2.240) |
| `trailDamage` | nombre | `1` | 0 à 50 | dégâts de la traînée toutes les 0,5 s (0 = son effet seul) |
| `trailDuration` | nombre | `0` | 0 à 10 | durée d'une flaque de la traînée (s, 0 = 2) |
| `trailSpacing` | nombre | `0` | 0 à 200 | une flaque tous les … pixels (0 = 18) |
| `triggerRadius` | nombre | `32` | 8 à 200 | une mine : Nova dans ce rayon la déclenche (§ 3.2) |
| `type` | liste | `melee` | `attackType` | type d'attaque (liste plus bas) |
| `vulnerability` | nombre | `0` | 0 à 4 | `perch`, `shell` : dégâts reçus posé / étourdi (0 = 1,5) ; `sweep` (2.240) : > 0, le boss reste empêtré après son balayage (le temps de `recover`), immobile, et reçoit ses dégâts × cette valeur |
| `warningEffect` | nom | `eruption_warning_fire` | `effect` | `eruption`, `rain` : effet d'avertissement au sol |
| `wave` | nombre | `0` | 0 à 200 | > 0 : le tir ondule de part et d'autre de sa trajectoire (px, § 3.2) |
| `waveFrequency` | nombre | `0` | 0 à 10 | ... à cette fréquence (Hz, 0 = 2) |
| `weight` | nombre | `1` | 0,01 à 100 | poids dans le tirage entre ses attaques |
| `outremondeDes` | entier | `0` | 0 à 4 | 2.222 (simulation 41), l'Outremonde : le palier de distance au Seuil (20 salles chacun) dès lequel la créature s'en sert ; écrit seulement s'il n'est pas 0 |

### 3.1 Champs par type d'attaque

| Types | Champs utilisés (en plus des communs) |
|---|---|
| tous | `id`, `name`, `type`, `damage`, `range`, `minRange`, `telegraph`, `active`, `recover`, `cooldown`, `weight`, `telegraphAnim`, `attackAnim`, `knockback`, `sound`, `telegraphSound`, `origin`, `slow`, `slowDuration`, `stun`, `poison`, `burn`, `lead`, `bursts`, `burstInterval`, `homing`, `homingTime` |
| `contact`, `melee` | les communs seulement |
| `slam` | `quake` |
| `projectile`, `spread`, `arc`, `rain`, `eruption` | `projectile`, `projectileSpeed`, `count`, `spread`, `gravity`, `projectileRadius`, `explosionRadius`, `hitEffect`, `stagger` ; les comportements de leurs tirs (§ 3.2) : `fuse`, `bounces`, `bounceSpeed`, `bounceDamping`, `bounceOnPlayerAttack`, `stunShooter`, `split`, `splitSpread`, `splitSpeed`, `splitProjectile`, `splitDamage`, `boomerang`, `mine`, `armSeconds`, `triggerRadius`, `wave`, `waveFrequency`, `accel`, `maxSpeed`, `trail`, `trailDuration`, `trailSpacing`, `trailDamage`, `pierce`, `pierceWalls`, `orbitFirst`, `orbitRadius`, `shotHp`, `sticky` |
| `rain` | + `rainHeight`, `warningEffect` |
| `eruption` | + `warningEffect`, `eruptionEffect` |
| `lunge`, `charge` | `lungeSpeed` |
| `summon` | `summonId`, `summonCount`, `maxSummoned` |
| `laser` | `laserLength`, `sweepDegrees`, `color`, `beamTexture`, `beamWidth` |
| `leap` | `leapTime`, `quake` |
| `tracker`, `cage`, `vortex`, `mirror`, `frost_floor`, `prism`, `orbit`, `spiral`, `flood`, `well`, `blink`, `ring` | `projectile`, `projectileSpeed`, `count`, `spread`, `burstInterval`, `projectileRadius`, `hitEffect`, `duration`, `pull`, `radius`, `height`, `bounces`, `arms`, `grip`, `look` ; `prism` : + `laserLength`, `color`, `beamTexture`, `beamWidth` |
| `dive`, `perch`, `cloud_shot`, `gust` | `projectile`, `projectileSpeed`, `count`, `spread`, `gravity`, `burstInterval`, `lungeSpeed`, `projectileRadius`, `hitEffect`, `duration`, `pull`, `radius`, `height`, `arms`, `vulnerability`, `look` |
| `shell`, `quake`, `skyfall` | les mêmes sauf `look`, + `bounces`, `armor` |
| `sunbeam`, `sweep` | `projectile`, `projectileSpeed`, `count`, `spread`, `burstInterval`, `projectileRadius`, `hitEffect`, `duration`, `radius`, `height`, `arms` ; `sweep` : + `vulnerability` |
| `glyph`, `hex` | `count`, `spread`, `burstInterval`, `duration`, `radius`, `height`, `arms`, `curse` |
| `press`, `missile`, `belt` | `count`, `spread`, `burstInterval`, `duration`, `pull`, `radius`, `height`, `arms` |

Les durées, rayons et hauteurs à `0` des types de boss prennent la valeur du type (une attaque faite dans
l'éditeur marche tout de suite).

### 3.2 Projectiles à comportement

Les tirs des attaques à projectiles (`projectile`, `spread`, `arc`, `rain`, `eruption`) peuvent avoir un
**comportement** en plus de leur vol : chaque champ ci-dessous est désactivé par défaut (`0`, `false`) et un tir
sans aucun d'eux vole exactement comme avant. Ils se combinent (une grenade qui rebondit puis se pose et explose,
une mine qui se fragmente…). Code : `game/enemies/EnemyProjectiles.cpp` ; dans l'éditeur d'ennemis, onglet
*Attaques*, section « Projectiles à comportement » (le bouton « Tester : <attaque> » de l'arène les montre).

| Comportement | Champs | Ce que fait le tir |
|---|---|---|
| À retardement | `fuse` | se pose (ou colle) et reste ; affiche son compte à rebours (les secondes au-dessus de lui, une lumière qui clignote, des bips de plus en plus rapides) ; explose à 0 (`explosionRadius`, 0 = 40 ; `damage`, `knockback`). Il ne blesse jamais au contact. Un coup ou l'onde de Nova l'éloigne (il se repose plus loin, son compte à rebours continue). |
| Rebond avancé | `bounces`, `bounceSpeed`, `bounceDamping`, `bounceOnPlayerAttack`, `stunShooter` | ricoche `bounces` fois sur les murs, les plafonds, les sols et le dessus des plateformes (quand il tombe), sa vitesse × `bounceSpeed` à chaque rebond ; sur un sol son rebond perd en plus `bounceDamping` (une grenade qui sautille de plus en plus bas ; trop lente pour rebondir, elle s'arrête : un tir à retardement s'y pose). `bounceOnPlayerAttack` : un coup ou l'onde de Nova le **pare** (un éclair, des étincelles, un son d'acier) et le renvoie vers son tireur, plus vite : c'est alors un tir de Nova (deux fois ses dégâts) qui blesse les ennemis. `stunShooter` (2.237, la Lune lancée du Berger des lunes) : paré, quand il touche son propre tireur il l'**étourdit** ce temps (s) : plus d'attaque en cours, il chancelle (clip `dizzy`, sinon `stunned`, sinon `hurt`), et ses parties `whileStunned` se frappent ([HITBOX_PARTS.md](HITBOX_PARTS.md)). |
| Fragmentation | `split`, `splitSpread`, `splitSpeed`, `splitProjectile`, `splitDamage` | à sa fin (un impact, la fin de sa vie, son explosion) il éclate en `split` tirs ordinaires : en éventail autour de sa direction, `splitSpread` degrés entre eux, ou tout autour (`0`) ; contre un mur ou un sol, sur le demi-cercle qui s'en éloigne. Ils volent à `splitSpeed` (0 = 0,75 × sa vitesse), avec la gravité de l'attaque, 1,5 s au plus ; projectile `splitProjectile` (`""` = `shard_small`), dégâts `splitDamage` (0 = ceux de l'attaque). Un seul niveau : un fragment n'éclate jamais. |
| Boomerang | `boomerang` | vole tout droit jusqu'à la portée de l'attaque (`range`, 48 à 600 px ; un mur le renvoie plus tôt), puis revient vers son tireur à travers tout (son tireur disparu : là d'où il est parti), où il est rattrapé. Il blesse une fois à l'aller et une fois au retour, sans s'arrêter ; il tourne sur lui-même. |
| Mine de proximité | `mine`, `armSeconds`, `triggerRadius` | tombe (tiré droit, il chute) et se pose sur un sol ou le dessus d'une plateforme ; il s'arme `armSeconds` après (son cercle se remplit), puis Nova dans `triggerRadius` le déclenche : un bip, un éclair rouge et il explose 0,3 s plus tard (`explosionRadius`, 0 = 36). Son cercle de détection est toujours visible. Il ne blesse jamais au contact ; personne ne s'approche : il s'éteint sans danger après 15 s (avec `fuse`, il explose à la fin de son compte à rebours). |
| Trajectoire ondulée | `wave`, `waveFrequency` | ondule de part et d'autre de sa trajectoire, en sinusoïde : `wave` pixels de chaque côté, `waveFrequency` fois par seconde (0 = 2). Sa trajectoire droite garde sa gravité, son guidage et ses rebonds ; l'ondulation les suit. |
| Accélération | `accel`, `maxSpeed` | sa vitesse le long de sa trajectoire change de `accel` px/s² : > 0, d'un départ lent (`projectileSpeed`) jusqu'à `maxSpeed` (0 = 3 × sa vitesse de départ) ; < 0, il freine, s'arrête et **reste suspendu** en l'air (il enfle et palpite de plus en plus vite) jusqu'à la fin de sa vie, puis éclate (avec `split` : ses fragments). |
| Traînée dangereuse | `trail`, `trailDuration`, `trailSpacing`, `trailDamage` | laisse sur sa trajectoire (en l'air aussi) une flaque tous les `trailSpacing` pixels (0 = 18), qui dure `trailDuration` s (0 = 2) : `fire` (du feu : Nova est un peu projetée), `ice` (de la glace : elle est ralentie), `poison` (ses sauts sont alourdis 2 s) ou `shock` (2.240, de la foudre : elle est repoussée). Un `dive` (2.240) la laisse sur tout son piqué. Dedans, Nova subit son effet et `trailDamage` dégâts toutes les 0,5 s (0 = l'effet seul). Une flaque n'appartient à aucun ennemi : elle dure son temps (192 à la fois au plus, la plus ancienne s'efface). |
| Traversant | `pierce`, `pierceWalls` | `pierce` : il blesse un joueur et continue, `pierce` fois (jamais deux fois le même joueur) ; `pierceWalls` : il traverse les murs, les sols et les plateformes (il vole jusqu'à la fin de sa vie). |
| Orbitaux avant tir | `orbitFirst`, `orbitRadius` | (`projectile`, `spread`, `arc`) les tirs d'une salve tournent d'abord autour de leur tireur, répartis sur le cercle (`orbitRadius`, 0 = juste autour de lui ; environ un tour en 2 s), en le suivant, pendant `orbitFirst` s ; puis chacun part tout droit vers Nova à `projectileSpeed` (son tireur mort : tout de suite). Ils blessent déjà en tournant ; leur guidage (`homingTime`) compte à partir de leur départ. |
| Destructible | `shotHp` | Nova l'abat : chaque coup (son attaque, sa lame boomerang, son onde) ou chacun de ses tirs qui le touche lui retire un point (un tir de Nova s'y arrête, son onde continue) ; des points au-dessus de lui montrent ceux qui restent. Au dernier il **éclate**, sans danger (ni explosion, ni nuage, ni fragments). |
| Collant | `sticky` | il colle là où il touche le décor (un mur, un plafond, un sol), y reste `sticky` s en blessant au contact (une goutte s'étire quand il va tomber), puis se détache, tombe et éclate où il retombe. Avec `fuse`, il reste collé jusqu'à son explosion (une grenade collante) ; avec `bounces`, il rebondit d'abord puis colle. |

Exemple, une grenade lancée en cloche qui explose 2,5 s après son lancer :

```json
{
  "id": "grenade",
  "name": "Grenade",
  "type": "arc",
  "damage": 2,
  "range": 260,
  "projectile": "grenade",
  "projectileSpeed": 240,
  "gravity": 520,
  "explosionRadius": 40,
  "fuse": 2.5
}
```

La même, qui sautille trois fois de plus en plus bas avant de se poser, et un orbe à parer :

```json
{"id": "grenade_rebond", "type": "arc", "projectile": "grenade", "projectileSpeed": 240, "gravity": 520,
 "explosionRadius": 40, "fuse": 2.5, "bounces": 3, "bounceSpeed": 0.8, "bounceDamping": 0.45}
```

```json
{"id": "orbe", "type": "projectile", "projectile": "wave_orb", "projectileSpeed": 190, "bounces": 4,
 "bounceOnPlayerAttack": true}
```

Un obus qui éclate en six fragments à l'impact :

```json
{"id": "obus", "type": "projectile", "projectile": "wave_orb", "projectileSpeed": 220, "split": 6,
 "splitSpeed": 150, "splitProjectile": "shard_small", "splitDamage": 1}
```

Une lame qui va à 230 px et revient :

```json
{"id": "lame", "type": "projectile", "range": 230, "projectile": "blade_boomerang", "projectileSpeed": 230,
 "boomerang": true}
```

Une mine lancée en cloche, armée 0,8 s après s'être posée :

```json
{"id": "mine", "type": "arc", "projectile": "mine", "projectileSpeed": 150, "gravity": 420, "explosionRadius": 42,
 "mine": true, "armSeconds": 0.8, "triggerRadius": 34}
```

Trois orbes qui ondulent de 14 px, un peu plus d'une fois par seconde :

```json
{"id": "ondes", "type": "spread", "count": 3, "spread": 16, "projectile": "wave_orb", "projectileSpeed": 80,
 "wave": 14, "waveFrequency": 1.2}
```

Une comète partie lentement qui accélère jusqu'à 300 px/s, et un obus qui freine, s'arrête puis éclate :

```json
{"id": "comete", "type": "projectile", "projectile": "comet", "projectileSpeed": 60, "accel": 420, "maxSpeed": 300}
```

```json
{"id": "obus", "type": "projectile", "projectile": "wave_orb", "projectileSpeed": 240, "accel": -260, "split": 6}
```

Une boule de feu qui laisse une traînée de feu de 2,4 s :

```json
{"id": "sillage", "type": "projectile", "projectile": "fireball", "projectileSpeed": 150, "trail": "fire",
 "trailDuration": 2.4, "trailSpacing": 16, "trailDamage": 1}
```

Un trait qui traverse les murs et deux joueurs :

```json
{"id": "trait", "type": "projectile", "projectile": "solar_bolt", "projectileSpeed": 260, "pierce": 2,
 "pierceWalls": true}
```

Une couronne de trois lames qui tournent 1,4 s autour du tireur avant de fondre sur Nova :

```json
{"id": "couronne", "type": "projectile", "count": 3, "projectile": "blade_boomerang", "projectileSpeed": 210,
 "orbitFirst": 1.4, "orbitRadius": 24}
```

Des bulles lentes qui ondulent, à crever en deux coups :

```json
{"id": "bulles", "type": "spread", "count": 3, "spread": 16, "projectile": "bubble", "projectileSpeed": 70,
 "wave": 14, "waveFrequency": 1.2, "shotHp": 2}
```

Une grenade collante : elle colle au premier mur et y explose 2,2 s après son lancer :

```json
{"id": "grenade_collante", "type": "projectile", "projectile": "sticky_glob", "projectileSpeed": 200, "gravity": 120,
 "explosionRadius": 34, "sticky": 2, "fuse": 2.2}
```

Certaines règles ne vont pas ensemble, et sont refusées : `pierceWalls` avec `bounces`, `fuse`, `mine` ou `sticky`
(un tir qui traverse le décor ne le touche jamais) ; `boomerang` avec `fuse`, `mine` ou `sticky` (un boomerang ne se
pose jamais).

Quatre entités de démonstration les utilisent, en paquets `.cenemy` à importer : « Grenadier », « Lanceur de lames »,
« Semeur de mines » et « Tourelle à fragmentation » (`tools/assetgen/characters/demo_shooters.py`, qui dessine aussi
leurs planches ; une copie dans `tests/data/enemy_shots`).

## 4. Boss (`boss`)

Présent : l'entité est un boss (barre de vie, phases). Ses phases sont triées par `hpThreshold`
décroissant.

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `barColor` | couleur | `""` | `#rrggbb[aa]` ou `""` | couleur de l'icône (`""` = or) |
| `barIcon` | liste | `portrait` | `barIcon` | icône de la barre de progression (liste plus bas) |
| `darkPhase` | entier | `0` | 0 à 8 | à partir de cette phase l'arène s'assombrit (0 = jamais) |
| `enrageTime` | nombre | `0` | 0 à 3600 | rage après ce temps de combat (0 = jamais) |
| `finalAttacks` | liste | `[]` | 12 au plus | dernier carré : attaques jouées avant de mourir |
| `finalText` | texte | `""` | 0 à 200 car. | message du dernier carré |
| `phases` | liste | `[]` | 8 au plus | ses phases (voir ci-dessous) |
| `title` | texte | `= name` | 0 à 80 car. | titre affiché |

Une phase (`boss.phases[]`) :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `animation` | chemin | `""` | 0 à 160 car. | autre animation pendant la phase (une animation du jeu ; apparence seulement) |
| `ashes` | booléen | `false` |  | cendres sur l'arène |
| `attacks` | liste | `[]` | 48 au plus | identifiants de ses attaques jouées dans cette phase (doivent exister dans `attacks`) |
| `combo` | entier | `1` | 1 à 5 | attaques enchaînées sans récupération complète |
| `cooldownMultiplier` | nombre | `1` | 0,1 à 4 | × délais |
| `enrageTime` | nombre | `0` | 0 à 3600 | rage après ce temps dans la phase (0 = jamais) |
| `enterSound` | nom | `""` | `sound` ou `""` | son joué à l'entrée |
| `enterText` | texte | `""` | 0 à 200 car. | message affiché à l'entrée |
| `heat` | nombre | `0` | 0 à 1 | jauge de surchauffe remplie par attaque |
| `hpThreshold` | nombre | `1` | 0 à 1 | commence quand la part de PV restante passe sous ce seuil |
| `lightColor` | couleur | — | `#rrggbb[aa]` | couleur de sa lumière pendant la phase |
| `name` | texte | `Phase` | 0 à 80 car. | nom de la phase |
| `phylactery` | entité | `""` | une entité ou `""` | entité où il cache son âme (doit exister) |
| `rebirth` | nombre | `0` | 0 à 1 | renaît de ses cendres avec cette part de PV (0 = non) |
| `speedMultiplier` | nombre | `1` | 0,2 à 4 | × vitesse |
| `stall` | entité | `""` | une entité ou `""` | entités (valves) du calage (doit exister) |
| `summonOnEnter` | booléen | `false` |  | appelle ses renforts en entrant |
| `telegraphMultiplier` | nombre | `1` | 0,4 à 2 | × avertissements (< 1 : plus courts) |

## 5. Les règles de validation

Appliquées par le jeu (import, *Appliquer*, duplication, création, et **chaque fichier téléchargé**) et de
nouveau par le serveur (`POST /admin/enemies`, `POST /admin/enemies/{id}/revisions`) — les mêmes, copiées en
données dans `server/src/enemyFormat.json` (`tests/test_enemy_package.cpp` vérifie la copie). Chaque refus
dit sa raison et, quand il le peut, sa **ligne** dans le fichier.

**Définition (`enemy.json`)**

* JSON valide (sinon la ligne de l'erreur), un objet, 256 Kio au plus ;
* `format` = `cosmic.enemy` ;
* `id` : 3 à 40 caractères parmi `a-z`, `0-9`, `_` ; s'il est pris : *Renommer*, ou *Remplacer* pour une
  entité créée en ligne seulement (jamais une native : `409 NATIVE_ENTITY`) ;
* `name` (1 à 80 caractères), `animation` obligatoires ; aucun champ inconnu, à aucun niveau ;
* chaque champ de son type, chaque nombre dans sa plage (tables ci-dessus), chaque entier entier ;
* chaque valeur de liste connue (§ 6) ; les clés de `damageMultipliers` des types de dégâts connus ;
* les noms donnés existent : `projectile` (§ 6.1), `beamTexture` (§ 6.2), `hitEffect` / `warningEffect` /
  `eruptionEffect` (§ 6.3), les sons (§ 6.4), `summonId`, `deathSpawn.id`, `variantOf`, `phylactery`,
  `stall` (une entité du jeu ou créée en ligne, ou elle-même ; `deathSpawn.id` jamais elle-même) ;
* les `id` des attaques uniques ; les attaques nommées par `boss.phases[].attacks` et
  `boss.finalAttacks` existent ;
* les comportements de leurs tirs compatibles entre eux (§ 3.2) : ni `pierceWalls` avec `bounces`, `fuse`, `mine` ou
  `sticky`, ni `boomerang` avec `fuse`, `mine` ou `sticky` ;
* `tutorial` et `raid` ne sont pas acceptés (les créatures du tutoriel et des raids ne s'importent pas) ;
* les mécaniques (§ 2.3) : `egg`, `fuse`, `link`, `disguise`, `shadow` jamais sur un boss ; `egg` et `link` pas
  ensemble ; `egg.rageId` et `totem.id` jamais elle-même ; `bounce` seulement avec `"movement": "bounce"` ;
  `phase.phaseSeconds` plus court que `phase.cycleSeconds` ;
* `animation` : dans un paquet, `animation.json` ; collée, une animation du jeu (§ 6.5).

**Clips obligatoires** (ceux que l'entité joue ; avec les mécaniques du § 2.3 : `egg.anim`, `egg.rage.anim` quand
elle éclot en elle-même, `enrage.anim`, `disguise.anim`) : `idle`, `hurt`, `death` ; un clip de déplacement `move`,
`walk` ou `run` sauf pour `"movement": "stationary"` ; pour chaque attaque, son `telegraphAnim` et son
`attackAnim` (par défaut `telegraph` et `attack` : une entité avec des attaques aux noms par défaut a donc
besoin de `telegraph` et `attack`).

**Animation (`animation.json`)**

* JSON valide, un objet, 64 Kio au plus ; champs : `texture`, `frameWidth`, `frameHeight`, `pivot`, `clips`
  (rien d'autre) ;
* `texture` : `sprite.png` dans un paquet ;
* `frameWidth`, `frameHeight` : entiers de 1 à **256** ;
* `pivot` `[x, y]` **dans l'image** : 0 ≤ x ≤ `frameWidth`, 0 ≤ y ≤ `frameHeight` (défaut : le milieu du
  bas) ;
* `clips` : 1 à 64 clips nommés `a-z`, `0-9`, `_` (32 caractères au plus), chacun :

| Champ | Type | Défaut | Valeurs | Sens |
|---|---|---|---|---|
| `row` **(obligatoire)** | entier | — | 0 à 255 | sa ligne dans la planche |
| `count` **(obligatoire)** | entier | — | 1 à 64 | ses images, depuis la première colonne |
| `fps` | nombre | `10` | 0,1 à 60 | images par seconde |
| `durations` | liste | — | `count` nombres de 0,001 à 10 | durée de chaque image (s), à la place de `fps` |
| `loop` | booléen | `true` | | rejoue en boucle |
| `next` | texte | `""` | un clip de l'animation | clip suivant (un clip sans boucle) |
| `events` | liste | `[]` | 16 au plus, `{frame, name}` | évènements (`frame` < `count`, `name` 1 à 40 car.) : `hit` déclenche le coup |

* `start` (un clip au milieu d'une ligne) n'est **pas** accepté : chaque clip commence à la première colonne
  de sa ligne.

**Planche (`sprite.png`)**

* un PNG (signature, en-tête IHDR et son CRC, chaque bloc entier jusqu'à IEND, des pixels) lisible, 4 Mio au
  plus ;
* **RGBA 8 bits** (type de couleur 6, 8 bits par canal) ;
* **exactement** `frameWidth` × (le plus grand `count`) de large et `frameHeight` × (la plus grande `row` + 1)
  de haut ;
* **2048 × 2048** pixels au plus.

Le serveur refuse en plus : un jeu trop ancien, un rôle qui n'est pas admin (`404`), une animation qui n'est
ni celle du jeu ni une des siennes, des chemins qui ne sont pas ceux des fichiers envoyés, une base qui a
changé (`409 BASE_CHANGED`), un identifiant déjà pris (`409 ENEMY_EXISTS`).

## 6. Listes et noms connus

Le jeu et le serveur n'acceptent que ces valeurs (les libellés sont ceux de l'éditeur d'ennemis).

### Familles (`family`)

| Valeur | Libellé |
|---|---|
| `ground` | Créature terrestre |
| `robot` | Robot |
| `flying` | Créature volante |
| `turret` | Tourelle |
| `fast` | Ennemi rapide |
| `heavy` | Ennemi lourd |
| `caster` | Utilisateur de pouvoirs |
| `miniboss` | Mini-boss |

### Déplacements (`movement`)

| Valeur | Libellé |
|---|---|
| `idle` | Immobile (garde) |
| `patrol` | Patrouille |
| `guard` | Surveillance |
| `fly` | Vol |
| `hop` | Sauts |
| `stationary` | Fixe (tourelle) |
| `bounce` | Rebond |

### Réactions (`reaction`)

| Valeur | Libellé |
|---|---|
| `none` | Aucune |
| `chase` | Poursuite |
| `keepDistance` | Garde ses distances (tir) |
| `flee` | Fuite |
| `guardZone` | Protège sa zone |
| `above` | Plane au-dessus de vous (2.236 : une créature volante se tient juste au-dessus de Nova, à `preferredDistance`, pour piquer droit dessus ; au sol, elle la suit sur le sol) |

### Types d'attaque (`attacks[].type`)

| Valeur | Libellé |
|---|---|
| `contact` | Contact |
| `melee` | Corps à corps |
| `lunge` | Bond |
| `projectile` | Projectile visé |
| `spread` | Salve en éventail |
| `arc` | Tir en cloche |
| `slam` | Onde de choc au sol |
| `charge` | Charge |
| `laser` | Rayon laser |
| `summon` | Appel de renforts |
| `rain` | Pluie de projectiles |
| `eruption` | Éruption au sol |
| `leap` | Saut sur le joueur |
| `tracker` | Racine traqueuse |
| `cage` | Cage de ronces |
| `vortex` | Aspiration |
| `mirror` | Reflets (doubles) |
| `frost_floor` | Sol gelé |
| `prism` | Prisme rebondissant |
| `orbit` | Couronne de flammes |
| `spiral` | Spirale de tirs |
| `flood` | Marée de lave |
| `well` | Puits gravitationnel |
| `blink` | Pas de l'ombre |
| `ring` | Onde en anneau |
| `dive` | Piqué traversant |
| `perch` | Atterrissage et souffle au sol |
| `cloud_shot` | Boule de feu à nuage |
| `gust` | Rafale qui repousse |
| `shell` | Carapace roulante |
| `quake` | Tremblement de terre |
| `skyfall` | Bond titanesque |
| `sunbeam` | Colonnes solaires |
| `sweep` | Lame d'ailes |
| `glyph` | Runes funestes |
| `hex` | Maléfice |
| `press` | Presses hydrauliques |
| `missile` | Missiles à verrouillage |
| `belt` | Tapis roulants |

### Types de dégâts (clés de `damageMultipliers`)

| Valeur | Libellé |
|---|---|
| `melee` | Lame d'énergie |
| `wave` | Onde énergétique |
| `dash` | Dash |
| `impulse` | Impulsion |
| `contact` | Contact |
| `projectile` | Projectile |
| `hazard` | Piège |
| `explosion` | Explosion |
| `ground_pound` | Frappe sismique |
| `charge_shot` | Tir chargé |

### Objets lâchés (`rewards.drops[].type`)

| Valeur | Libellé |
|---|---|
| `energy_orb` | Orbe d'énergie |
| `health_orb` | Orbe de vie |
| `shard` | Éclat |

### Icône de la barre du boss (`boss.barIcon`)

| Valeur | Libellé |
|---|---|
| `portrait` | Portrait (son sprite) |
| `crown` | Couronne |
| `skull` | Crâne |
| `flame` | Flamme |
| `snowflake` | Flocon |
| `eye` | Œil |
| `star` | Étoile |

### Traînée d'un tir (`attacks[].trail`)

| Valeur | Effet |
|---|---|
| `fire` | Feu : Nova est un peu projetée |
| `ice` | Glace : Nova est ralentie (55 % de sa vitesse, 1,2 s) |
| `poison` | Poison : ses sauts sont alourdis (70 % de leur hauteur, 2 s) |
| `shock` | Foudre (2.240) : Nova est repoussée, des étincelles crépitent |

### Apparence d'un effet durable (`attacks[].look`)

| Valeur | Libellé |
|---|---|
| `plasma` | Plasma stellaire (Flood) |
| `star` | Lumière d'étoile (Cage) |
| `tide` | Eau sombre (Flood) |
| `tentacle` | Tentacules (Cage) |
| `ink` | Encre (CloudShot, Perch) |
| `ash` | Cendre (CloudShot) |
| `bone` | Os (Cage) |

Les marées (`flood`) se dessinent toutes de la même façon (2.128, `game/gameplay/LiquidBody.h`) à partir de la
planche de leur liquide, `animations/flood_<liquide>.json` (lave sans `look`, `plasma`, `tide`, et l'acide de
Voidworm) : corps texturé plus sombre en profondeur, crête en vagues qui se propagent, houles qui arrivent des murs
pendant la montée puis s'apaisent, traces humides ou braises qui s'éteignent pendant le reflux ; leur alerte est le
sol qui se fissure ou suinte, des bulles de plus en plus nombreuses, une brume jusqu'au niveau qu'elles atteindront
et leur future crête qui y miroite. Seul l'affichage en dépend : hauteur, durées et dégâts sont ceux de l'attaque.

### 6.1 Projectiles (`attacks[].projectile`)

Les clips de `animations/projectiles.json`, ceux que le jeu dessine lui-même (`feather`, `soul`, `bone`,
`shockwave`) et les noms que donnent les entités natives (`root_spike` : la pointe d'une racine traqueuse) :

`acid_glob`, `aurora_shard`, `blade_boomerang`, `bomb`, `bone`, `boss_orb`, `boss_thorn`, `bubble`, `charge_shot`, `comet`, `drone_bolt`, `ember`, `energy_disc`, `feather`, `fireball`, `frost_orb`, `grapple_hook`, `grenade`, `ice_shard`, `magma_glob`, `meteor`, `mine`, `player_wave`, `pollen`, `rock`, `root_spike`, `shard_small`, `shockwave`, `solar_bolt`, `solar_flame`, `soul`, `spore`, `spore_big`, `star_shard`, `sticky_glob`, `void_star`, `wave_orb`, `web`, `wisp_orb`

Ceux des projectiles à comportement (§ 3.2, `tools/assetgen/characters/shot_projectiles.py`) : `grenade` (une
grenade et sa lumière qui clignote), `mine` (une mine posée sur sa base), `shard_small` (un éclat : les fragments de
`split`), `blade_boomerang` (une lame à deux branches), `sticky_glob` (une boule de glu), `wave_orb` (un orbe
ondulant), `comet` (une comète et sa traîne bleue), `bubble` (une bulle à crever).

D'autres planches, `animations/outremonde_projectiles.json` (Racines suspendues),
`animations/outremonde_projectiles_conduits.json` (Conduits : `rivet`, `bille`, `tortillon`, `ecrou`, `goutte`,
`colonne`), `animations/outremonde_projectiles_sables.json` (Sables creux : `note_sel`, `motte_lourde`, `jet_sable`,
`bouffee`, `petale_gypse`, `jarre`, `filet_sable`), `animations/outremonde_projectiles_forge.json` (Forge noyée :
`goutte_fonte`, `etincelle_fer`, `larme_scorie`, `creuset_plein`, `limaille`) puis
`animations/outremonde_projectiles_lacs.json` (Lacs du dessous : `bulle_fond`, `larme_blanche`, `bulle_berceuse`,
`perle_caverne`, `embrun_pale`, `lait_de_lune`), puis
`animations/outremonde_projectiles_galeries.json` (Galeries de poussière : `flocon`, `fil`, `ecaille`, `lueur`), les planches
des régions suivantes (liste complète : `kMoreProjectiles`, `game/gameplay/Projectile.h`) et
`animations/outremonde_projectiles_racines_tirs.json` (les tirs propres des Racines, 31 décembre : `pelote_pollen`,
`lueur_lucelle`, `spore_brumille`, `grain_pollinelle`, `spore_morille`, `spore_vesse`, `encre`, `goutte_encre`,
`motte_racine`, `pepin_voile`, `baie_gui`, `epine_ronce`, `souffle_elytre`), portent les clips ajoutés depuis (une planche existante n'est jamais
redessinée, on en ajoute une) : un nom absent de la première est cherché dans les suivantes, dans cet ordre ; un nom
présent dans plusieurs reste dessiné par la première qui l'a.

### 6.2 Textures de rayon (`attacks[].beamTexture`, `animations/beams.json`)

`flame`, `frost`, `plasma`, `prism`, `star`, `thorn`

### 6.3 Effets de particules (`hitEffect`, `warningEffect`, `eruptionEffect`, `data/effects`)

`abyss_motes`, `acid_bubbles`, `acid_burst`, `acid_dissolve`, `alert_wave`, `ash_cloud`, `ash_fall`, `aurora_motes`, `barrier_dissolve`, `blizzard`, `block_sparks`, `boomerang_catch`, `boomerang_trail`, `boomerang_turn`, `boss_death`, `boss_phase`, `bounce_spores`, `bubbles`, `burrow_dirt`, `charge_hit`, `charge_muzzle`, `charge_ready`, `charge_spark`, `checkpoint`, `collect_relic`, `collect_shard`, `crumble_debris`, `crystal_shatter`, `dash_burst`, `dash_trail`, `dive_trail`, `door_sparks`, `double_jump_ring`, `dust_land`, `dust_run`, `embers_rising`, `enemy_death`, `enemy_spawn`, `energy_gain`, `eruption_fire`, `eruption_ice`, `eruption_spore`, `eruption_warning_fire`, `eruption_warning_ice`, `eruption_warning_spore`, `explosion`, `falling_leaves`, `fire_burst`, `fire_cloud`, `fire_smoke`, `fireflies`, `frost_burst`, `frost_mist`, `frost_nova`, `frost_nova_shards`, `frosted`, `glide_open`, `glide_trail`, `grapple_hit`, `grapple_trail`, `heal`, `heart_pickup`, `hit_spark`, `hit_weak`, `hologram_break`, `hologram_in`, `ice_burst`, `impulse_ring`, `jump_puff`, `laser_sparks`, `lava_bubbles`, `lava_burn`, `muzzle_enemy`, `player_death`, `player_hit`, `portal_burst`, `pound_charge`, `pound_impact`, `pound_trail`, `power_unlock`, `projectile_burst`, `quake_rocks`, `recall_arrive`, `recall_fade`, `recall_set`, `receptor_on`, `reform`, `rock_shatter`, `rune_glow`, `shield_hit`, `shield_up`, `shockwave_dust`, `slam_dust`, `slash_sparks`, `snowfall`, `splash_acid`, `splash_water`, `split_splash`, `spore_cloud`, `spores`, `steam_burst`, `steam_puff`, `teleport_in`, `teleport_in_enemy`, `teleport_out`, `teleport_out_enemy`, `toxic_mist`, `triple_jump_ring`, `updraft_wind`, `wall_dust`, `wave_hit`, `wave_muzzle`, `web_burst`, `wing_ash`

### 6.4 Sons (`sounds.*`, `sound`, `telegraphSound`, `enterSound`)

`sounds/bat_screech.wav`, `sounds/bomb_drop.wav`, `sounds/bomb_explode.wav`, `sounds/boomerang_return.wav`, `sounds/boomerang_throw.wav`, `sounds/boss_phase.wav`, `sounds/boss_phase_clear.wav`, `sounds/boss_roar.wav`, `sounds/boss_roar_fire.wav`, `sounds/boss_roar_ice.wav`, `sounds/bounce.wav`, `sounds/burrow.wav`, `sounds/charge_loop.wav`, `sounds/charge_ready.wav`, `sounds/charge_shot.wav`, `sounds/checkpoint.wav`, `sounds/collect_orb.wav`, `sounds/collect_relic.wav`, `sounds/collect_shard.wav`, `sounds/crumble.wav`, `sounds/dash.wav`, `sounds/decoy_spawn.wav`, `sounds/door_open.wav`, `sounds/double_jump.wav`, `sounds/eclipse_ring.wav`, `sounds/enemy_alert.wav`, `sounds/enemy_death.wav`, `sounds/enemy_hurt.wav`, `sounds/enemy_shoot.wav`, `sounds/enemy_telegraph.wav`, `sounds/energy_low.wav`, `sounds/explosion.wav`, `sounds/fireball.wav`, `sounds/footstep_a.wav`, `sounds/footstep_b.wav`, `sounds/freeze.wav`, `sounds/frost_nova.wav`, `sounds/glide_loop.wav`, `sounds/glide_open.wav`, `sounds/golem_slam.wav`, `sounds/grapple_fire.wav`, `sounds/grapple_hit.wav`, `sounds/gravity_well.wav`, `sounds/heart_pickup.wav`, `sounds/ice_floor.wav`, `sounds/ice_shatter.wav`, `sounds/impulse.wav`, `sounds/inhale.wav`, `sounds/jump.wav`, `sounds/land.wav`, `sounds/laser_charge.wav`, `sounds/laser_fire.wav`, `sounds/lava_bubble.wav`, `sounds/lava_rise.wav`, `sounds/lever.wav`, `sounds/mech_alarm.wav`, `sounds/medal.wav`, `sounds/mirror_split.wav`, `sounds/orbit_flames.wav`, `sounds/player_death.wav`, `sounds/player_hurt.wav`, `sounds/portal.wav`, `sounds/pound_dive.wav`, `sounds/pound_impact.wav`, `sounds/power_unlock.wav`, `sounds/prism.wav`, `sounds/recall_set.wav`, `sounds/recall_warp.wav`, `sounds/respawn.wav`, `sounds/root_burst.wav`, `sounds/score_tick.wav`, `sounds/shadow_step.wav`, `sounds/shell_shatter.wav`, `sounds/shield_block.wav`, `sounds/shield_down.wav`, `sounds/shield_up.wav`, `sounds/slash.wav`, `sounds/slash_hit.wav`, `sounds/slide.wav`, `sounds/slime_split.wav`, `sounds/spiral.wav`, `sounds/spore_spit.wav`, `sounds/star_roar.wav`, `sounds/story_amb_cave.wav`, `sounds/story_amb_crypt.wav`, `sounds/story_amb_deep.wav`, `sounds/story_amb_fire.wav`, `sounds/story_amb_foundry.wav`, `sounds/story_amb_magma.wav`, `sounds/story_amb_night.wav`, `sounds/story_amb_space.wav`, `sounds/story_beacon.wav`, `sounds/story_bones.wav`, `sounds/story_bubbles.wav`, `sounds/story_candle.wav`, `sounds/story_chain.wav`, `sounds/story_chisel.wav`, `sounds/story_clang.wav`, `sounds/story_collapse.wav`, `sounds/story_devour.wav`, `sounds/story_drain.wav`, `sounds/story_egg_crack.wav`, `sounds/story_flame.wav`, `sounds/story_freeze.wav`, `sounds/story_glow.wav`, `sounds/story_gong.wav`, `sounds/story_heartbeat.wav`, `sounds/story_holo.wav`, `sounds/story_ignite.wav`, `sounds/story_launch.wav`, `sounds/story_puff.wav`, `sounds/story_reveal.wav`, `sounds/story_servo.wav`, `sounds/story_sing.wav`, `sounds/story_soul.wav`, `sounds/story_steam.wav`, `sounds/story_stone.wav`, `sounds/story_tear.wav`, `sounds/story_thread.wav`, `sounds/story_tick.wav`, `sounds/story_tick_faux.wav`, `sounds/story_titan_roar.wav`, `sounds/story_tock.wav`, `sounds/story_wings.wav`, `sounds/summon.wav`, `sounds/supernova.wav`, `sounds/teleport_in.wav`, `sounds/teleport_out.wav`, `sounds/thorn_wall.wav`, `sounds/timer_tick.wav`, `sounds/timer_warning.wav`, `sounds/triple_jump.wav`, `sounds/ui_back.wav`, `sounds/ui_confirm.wav`, `sounds/ui_error.wav`, `sounds/ui_move.wav`, `sounds/updraft_loop.wav`, `sounds/wall_jump.wav`, `sounds/wave_cast.wav`, `sounds/wave_hit.wav`, `sounds/web_hit.wav`, `sounds/wisp_teleport.wav`, `sounds/wyrm_roar.wav`

### 6.5 Animations du jeu réutilisables (définition collée, *Créer nouveau*)

Une définition sans planche à elle peut jouer une de ces animations (avec ses clips), ou celle d'une entité
déjà créée en ligne (`animations/online/…`).

| Animation | Clips |
|---|---|
| `animations/ash_wing.json` | attack, death, hurt, idle, move, telegraph |
| `animations/asterion_coeur.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special |
| `animations/asterion_ventricule.json` | death, hurt, idle |
| `animations/aurorax.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, walk |
| `animations/bomber.json` | attack, death, hurt, idle, move, telegraph |
| `animations/bulwark.json` | attack, death, defend, hurt, idle, telegraph, walk |
| `animations/burrower.json` | attack, death, hurt, idle, move, telegraph, teleport_in, teleport_out |
| `animations/cinder_bloom.json` | attack, death, hurt, idle, telegraph |
| `animations/cryo_bomber.json` | attack, death, hurt, idle, move, telegraph |
| `animations/cryo_drone.json` | attack, death, hurt, idle, move, telegraph |
| `animations/cryowyrm.json` | breath, death, dive, hurt, idle, meteor, move, roar, summon, telegraph_breath, telegraph_dive, telegraph_meteor |
| `animations/dreadfang.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special |
| `animations/dreadfang_griffe.json` | death, hurt, idle |
| `animations/dreadfang_jointure.json` | death, hurt, idle |
| `animations/ember_mite.json` | attack, death, hurt, idle, telegraph, walk |
| `animations/ember_weaver.json` | attack, death, hurt, idle, telegraph, walk |
| `animations/fire_wisp.json` | attack, death, hurt, idle, move, summon, telegraph, teleport_in, teleport_out |
| `animations/forge_bomber.json` | attack, death, hurt, idle, move, telegraph |
| `animations/forge_bulwark.json` | attack, death, defend, hurt, idle, telegraph, walk |
| `animations/forge_core.json` | beam, death, hurt, idle, move, roar, slam, summon, telegraph_beam, telegraph_slam, telegraph_volley, volley |
| `animations/forge_drone.json` | attack, death, hurt, idle, move, telegraph |
| `animations/frost_bloom.json` | attack, death, hurt, idle, telegraph |
| `animations/frost_bulwark.json` | attack, death, defend, hurt, idle, telegraph, walk |
| `animations/frost_hydra.json` | bite, death, hurt, idle, roar, spores, summon, telegraph_bite, telegraph_spores, telegraph_vines, vines |
| `animations/frost_mite.json` | attack, death, hurt, idle, telegraph, walk |
| `animations/frost_weaver.json` | attack, death, hurt, idle, telegraph, walk |
| `animations/frost_wing.json` | attack, death, hurt, idle, move, telegraph |
| `animations/frost_wisp.json` | attack, death, hurt, idle, move, summon, telegraph, teleport_in, teleport_out |
| `animations/glaciarch.json` | barrage, charge, death, hurt, idle, laser, roar, slam, summon, telegraph_barrage, telegraph_charge, telegraph_laser, telegraph_slam, walk |
| `animations/gloop.json` | attack, death, hurt, idle, telegraph, walk |
| `animations/glowmite.json` | attack, death, hurt, idle, telegraph, walk |
| `animations/golem.json` | attack, death, defend, hurt, idle, telegraph, walk |
| `animations/graviton.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, walk |
| `animations/graviton_coeur.json` | death, hurt, idle |
| `animations/heartbreaker.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special |
| `animations/heartbreaker_coeur.json` | death, hurt, idle |
| `animations/heartbreaker_plaque.json` | death, hurt, idle |
| `animations/ice_burrower.json` | attack, death, hurt, idle, move, telegraph, teleport_in, teleport_out |
| `animations/ice_gloop.json` | attack, death, hurt, idle, telegraph, walk |
| `animations/ice_golem.json` | attack, death, defend, hurt, idle, telegraph, walk |
| `animations/ignivore.json` | breath, death, dive, hurt, idle, meteor, move, roar, summon, telegraph_breath, telegraph_dive, telegraph_meteor |
| `animations/kraken.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, walk |
| `animations/lava_burrower.json` | attack, death, hurt, idle, move, telegraph, teleport_in, teleport_out |
| `animations/lava_stalker.json` | attack, death, hurt, idle, recover, run, telegraph |
| `animations/liche.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, walk |
| `animations/magma_gloop.json` | attack, death, hurt, idle, telegraph, walk |
| `animations/magma_golem.json` | attack, death, defend, hurt, idle, telegraph, walk |
| `animations/magmaroth.json` | barrage, charge, death, hurt, idle, laser, roar, slam, summon, telegraph_barrage, telegraph_charge, telegraph_laser, telegraph_slam, walk |
| `animations/monolithe.json` | attack, crouch, curl, death, dizzy, fall, hurt, idle, land, leap, move, quake, roar, roll, special, summon, telegraph, telegraph_special, uncurl, walk |
| `animations/mycelia.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, teleport_in, teleport_out, walk |
| `animations/nightwing.json` | attack, death, hurt, idle, move, telegraph |
| `animations/nyxara.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, teleport_in, teleport_out, walk |
| `animations/phenix.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, walk |
| `animations/phylactere.json` | death, hurt, idle |
| `animations/prime_sentinel.json` | beam, death, hurt, idle, move, roar, slam, summon, telegraph_beam, telegraph_slam, telegraph_volley, volley |
| `animations/pyroclast.json` | attack, crouch, curl, death, dizzy, fall, hurt, idle, land, leap, move, quake, roar, roll, special, summon, telegraph, telegraph_special, uncurl, walk |
| `animations/pyroclast_noyau.json` | death, hurt, idle |
| `animations/pyrogyre.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, walk |
| `animations/pyrrhax.json` | attack, death, dive, hurt, idle, move, roar, special, summon, telegraph, telegraph_dive, telegraph_special, walk |
| `animations/sentinel.json` | attack, death, hurt, idle, move, telegraph |
| `animations/singularis.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, teleport_in, teleport_out, walk |
| `animations/skullmaw.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special |
| `animations/skullmaw_cristal.json` | death, hurt, idle |
| `animations/skullmaw_oeil.json` | death, hurt, idle |
| `animations/snow_stalker.json` | attack, death, hurt, idle, recover, run, telegraph |
| `animations/spore_queen.json` | bite, death, hurt, idle, roar, spores, summon, telegraph_bite, telegraph_spores, telegraph_vines, vines |
| `animations/sporeflower.json` | attack, death, hurt, idle, telegraph |
| `animations/stalker.json` | attack, death, hurt, idle, recover, run, telegraph |
| `animations/thornwarden.json` | barrage, charge, death, hurt, idle, laser, roar, slam, summon, telegraph_barrage, telegraph_charge, telegraph_laser, telegraph_slam, walk |
| `animations/titan.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, walk |
| `animations/titanus.json` | attack, crouch, death, fall, hurt, idle, land, leap, move, quake, roar, special, summon, telegraph, telegraph_special, walk |
| `animations/titanus_entrave.json` | death, hurt, idle |
| `animations/titanus_genou.json` | death, hurt, idle |
| `animations/vanne.json` | death, hurt, idle |
| `animations/voidworm.json` | attack, death, hurt, idle, move, roar, special, summon, telegraph, telegraph_special, walk |
| `animations/voidworm_anneau.json` | death, hurt, idle |
| `animations/voidworm_poche.json` | death, hurt, idle |
| `animations/weaver.json` | attack, death, hurt, idle, telegraph, walk |
| `animations/wisp.json` | attack, death, hurt, idle, move, summon, telegraph, teleport_in, teleport_out |

## 7. Publication et téléchargement

* **Publication** (`POST /admin/enemies`, admin seulement) : `{definition, animation?, sprite? (PNG en
  base64), base_revision, origin, game_version}` ; `base_revision` 0 crée l'entité, sa révision actuelle
  publie la suivante (*Remplacer*, *Modifier le code*). Le serveur vérifie tout de nouveau, garde les fichiers
  dans le bucket R2 privé (`enemies/<id>/<révision>-<sha256>.json`, `enemy-assets/<chemin>`), les inscrit
  (`enemy_creations`, `enemy_assets`, `enemy_revisions` ; migration `0260_enemy_creations.sql`) et au
  Journal (« Ennemis » : `admin_enemy_created`, `admin_enemy_published`).
* **Manifeste public** `GET /enemies/revisions` : chaque entité (natives révisées et entités créées, avec
  `created: true` et leur nom), chaque révision (SHA-256, taille, chemin, animation ; 2.150 : `levels`, le
  choix des records des niveaux de la campagne republiés) et la liste `assets` des animations et planches
  (`GET /enemies/assets/{animation|sprite}/<nom>`, avec `x-content-sha256`).
* **Téléchargement** : à son lancement, à son retour en ligne et toutes les 30 minutes, le jeu compare le
  manifeste avec ce qu'il a (identifiants et SHA-256). S'il lui manque quelque chose, la fenêtre bloquante
  **« Nouvelles entités »** (2.150, la même que celle des textures : chaque entité, ce qui change, une barre ;
  [online/ENEMY_REVISIONS.md](online/ENEMY_REVISIONS.md) § 6) s'ouvre au moment sûr suivant — jamais pendant
  un niveau, ni sur ses résultats : elle attend un menu, et rien n'est téléchargé avant. Les fichiers
  arrivent par le fil réseau, chaque révision est vérifiée sur un fil de travail (SHA-256, puis toutes les
  règles du § 5), donnée au jeu entre deux images. Un fichier refusé est signalé et sauté, le reste
  s'installe ; après un échec ou 30 s sans progrès, **« Réessayer »** ou **« Jouer avec l'ancienne
  version »** (le jeu garde ce qu'il a ; le reste est retéléchargé à la lecture suivante du manifeste). Hors
  ligne, tout ce qui a été téléchargé reste jouable
  (`<dossier utilisateur>/online/enemies`, `<dossier utilisateur>/online/enemy_assets`, vérifiés par leur
  SHA-256 au démarrage).
* **Niveaux et records** : une entité créée en ligne s'utilise dans l'éditeur de niveaux et dans les niveaux
  en ligne dès son téléchargement. Les niveaux qui ne sont pas liés à une révision jouent sa **révision
  actuelle** (l'empreinte d'un niveau contient la définition de ses ennemis, donc son nom de fichier
  d'animation : un changement d'entité fait un nouveau classement). Les niveaux de la campagne suivent les
  règles des révisions ([online/ENEMY_REVISIONS.md](online/ENEMY_REVISIONS.md)) : *Publier…* depuis son
  éditeur publie une nouvelle révision de chaque niveau qui l'utilise, avec le choix des records niveau par
  niveau ; une révision de la campagne liée (`metadata.enemyRevisions`) garde la définition avec laquelle
  elle a été publiée.

## 8. Exemples complets

### 8.1 Une créature terrestre au corps à corps

`enemy.json` :

```json
{
  "format": "cosmic.enemy",
  "id": "lame_de_mousse",
  "name": "Lame de mousse",
  "description": "Une petite bête des sous-bois qui charge tout ce qui bouge.",
  "family": "ground",
  "animation": "animation.json",
  "size": [16, 12],
  "scale": 1,
  "hp": 4,
  "contactDamage": 1,
  "speed": 45,
  "chaseSpeedMultiplier": 1.7,
  "flying": false,
  "knockbackResist": 0.2,
  "detectionRange": 150,
  "attackRange": 26,
  "loseRange": 280,
  "needsLineOfSight": true,
  "movement": "patrol",
  "reaction": "chase",
  "attacks": [
    {
      "id": "coup_de_corne",
      "name": "Coup de corne",
      "type": "melee",
      "damage": 1,
      "range": 26,
      "telegraph": 0.45,
      "active": 0.2,
      "recover": 0.6,
      "cooldown": 1.4,
      "knockback": 180,
      "sound": "",
      "telegraphSound": "sounds/enemy_telegraph.wav"
    },
    {
      "id": "bond",
      "name": "Bond",
      "type": "lunge",
      "damage": 1,
      "range": 90,
      "minRange": 40,
      "telegraph": 0.6,
      "active": 0.35,
      "recover": 0.8,
      "cooldown": 3,
      "weight": 0.5,
      "lungeSpeed": 240
    }
  ],
  "damageMultipliers": {"projectile": 1.5},
  "rewards": {"score": 120, "drops": [{"type": "energy_orb", "chance": 0.4}]},
  "light": {"color": "#7cf08a", "radius": 24},
  "sounds": {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/enemy_death.wav", "alert": "sounds/enemy_alert.wav"}
}
```

`animation.json` (images de 24 × 16, la planche fait 6 × 24 = 144 pixels de large et 6 × 16 = 96 de haut) :

```json
{
  "texture": "sprite.png",
  "frameWidth": 24,
  "frameHeight": 16,
  "pivot": [12, 16],
  "clips": {
    "idle": {"row": 0, "count": 4, "fps": 6, "loop": true},
    "walk": {"row": 1, "count": 6, "fps": 12, "loop": true},
    "telegraph": {"row": 2, "count": 3, "durations": [0.12, 0.12, 0.16], "loop": false},
    "attack": {"row": 3, "count": 4, "durations": [0.06, 0.06, 0.1, 0.12], "loop": false, "events": [{"frame": 2, "name": "hit"}]},
    "hurt": {"row": 4, "count": 2, "durations": [0.08, 0.12], "loop": false},
    "death": {"row": 5, "count": 6, "fps": 10, "loop": false}
  }
}
```

### 8.2 Une créature volante qui tire à distance

`enemy.json` :

```json
{
  "format": "cosmic.enemy",
  "id": "guetteur_ardent",
  "name": "Guetteur ardent",
  "description": "Il plane hors de portée et crache des boules de feu.",
  "family": "flying",
  "animation": "animation.json",
  "size": [18, 16],
  "hp": 6,
  "contactDamage": 1,
  "speed": 60,
  "flying": true,
  "detectionRange": 260,
  "attackRange": 200,
  "loseRange": 380,
  "needsLineOfSight": true,
  "movement": "fly",
  "reaction": "keepDistance",
  "preferredDistance": 150,
  "attacks": [
    {
      "id": "boule_de_feu",
      "name": "Boule de feu",
      "type": "projectile",
      "damage": 1,
      "range": 220,
      "telegraph": 0.6,
      "active": 0.1,
      "recover": 0.5,
      "cooldown": 2.2,
      "projectile": "fireball",
      "projectileSpeed": 170,
      "count": 1,
      "lead": 0.4,
      "origin": [6, -10]
    },
    {
      "id": "eventail",
      "name": "Éventail de braises",
      "type": "spread",
      "damage": 1,
      "range": 160,
      "telegraph": 0.8,
      "active": 0.1,
      "recover": 0.9,
      "cooldown": 4,
      "weight": 0.6,
      "projectile": "ember",
      "projectileSpeed": 140,
      "count": 3,
      "spread": 18
    }
  ],
  "powers": {"teleport": {"enabled": false, "cooldown": 4, "range": 110}, "defend": {"enabled": false, "duration": 1.2, "cooldown": 3.5}, "reinforcements": {"enabled": true, "radius": 200}},
  "rewards": {"score": 180, "drops": [{"type": "health_orb", "chance": 0.25}]},
  "light": {"color": "#ff9a3c", "radius": 40}
}
```

`animation.json` (images de 24 × 24, la planche fait 4 × 24 = 96 pixels de large et 6 × 24 = 144 de haut) :

```json
{
  "texture": "sprite.png",
  "frameWidth": 24,
  "frameHeight": 24,
  "pivot": [12, 24],
  "clips": {
    "idle": {"row": 0, "count": 4, "fps": 8, "loop": true},
    "move": {"row": 1, "count": 4, "fps": 10, "loop": true},
    "telegraph": {"row": 2, "count": 3, "fps": 8, "loop": false},
    "attack": {"row": 3, "count": 4, "fps": 12, "loop": false, "events": [{"frame": 1, "name": "hit"}]},
    "hurt": {"row": 4, "count": 2, "fps": 10, "loop": false},
    "death": {"row": 5, "count": 4, "fps": 8, "loop": false}
  }
}
```

---

[← Retour à l'accueil (README)](../README.md) · [Entités modifiées par un admin](online/ENEMY_REVISIONS.md)
