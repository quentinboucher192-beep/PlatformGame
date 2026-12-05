[← Retour à l'accueil (README)](../README.md)

# Courses de la machine (TAS)

Pour chaque niveau de la campagne et chaque catégorie des classements (ANY%, 100 %, Sans mort,
Sans dégât), une **course calculée par la machine** : un programme joue le moteur du jeu, qui est
déterministe, et garde la course la plus rapide qu'il trouve. C'est le **meilleur temps trouvé par
la machine**, jamais un optimum prouvé : une recherche plus longue, ou meilleure, peut trouver
plus vite.

* Un seul algorithme, le même pour tous les niveaux et toutes les catégories : aucun niveau n'est
  scripté, rien dans la recherche ne connaît un niveau.
* La recherche tourne **hors ligne**, sur nos machines ou sur l'ordinateur d'un administrateur
  (`cosmic_tas`, installé à côté du jeu et lancé par ADMINISTRATION › TAS), jamais d'elle-même
  sur l'ordinateur d'un joueur, jamais sur Cosmic Online.
* Le résultat est un **replay ordinaire**, au format du jeu, que le vrai moteur rejoue exactement.
* Il est rangé avec les niveaux (`data/tas/`), ou publié en ligne par un administrateur et
  **rejoué par chaque jeu** avant d'être montré ; il n'entre **jamais** dans les records ni les
  classements officiels.

## Les fichiers

Un fichier par niveau et par catégorie (`categoryId()` : `ANY_PERCENT`, `HUNDRED_PERCENT`,
`NO_DEATH`, `NO_DAMAGE`), son replay à côté :

```
data/tas/<niveau>/<CATÉGORIE>.json
data/tas/<niveau>/<CATÉGORIE>.cprz
```

```json
{
 "format": "cosmic.tas",
 "level": "sylvanox_01",
 "levelVersion": 1,
 "levelHash": "<64 hex : l'empreinte des classements, fingerprintRankedLevel>",
 "simVersion": 19,
 "category": "ANY_PERCENT",
 "timeMs": 41250,
 "splits": [{"checkpoint": "o63", "timeMs": 8125}],
 "explored": 1843200,
 "computedAt": "2026-11-27",
 "tool": "cosmic_tas 1 / 2.92.0 / sim 19",
 "routeIntervalMs": 250,
 "route": [[144.0, 928.0], [171.5, 928.0]],
 "deaths": 0, "damageTaken": 0, "collectibles": 12, "totalCollectibles": 75,
 "replay": "ANY_PERCENT.cprz"
}
```

| Champ | Sens |
|---|---|
| `levelHash` | l'empreinte du niveau que les classements utilisent pour cette version (`LevelFingerprints`) |
| `simVersion` | `kSimulationVersion` du jeu qui a calculé la course |
| `timeMs` | le chronomètre du niveau à la sortie, compté comme un record (`llround(temps × 1000)`) |
| `splits` | chaque point de passage atteint (son objet) et le chronomètre à ce moment |
| `explored` | les essais simulés : chaque suite d'entrées essayée depuis un état sauvegardé |
| `route` | les pieds de Nova toutes les 0,25 s du chronomètre, pour dessiner le tracé |
| `deaths`, `damageTaken`, `collectibles` | pour la fiche de la course |
| `replay` | le nom du replay, dans le même dossier (format CPRZ du jeu, `game/online/Replay.h`) |
| `guidedBy` | (2.99, absent sans guide) les courses de joueurs qui ont guidé la recherche : `player`, `timeMs` (son temps quand elle finit la catégorie, sinon 0), `replayId` ; voir « Les guides » |

Lecture (`game/tas/TasFile.h`) : `tasFor(content, fingerprints, niveau, catégorie)` rend la
course **seulement** si son fichier existe et se lit, si son `levelHash` est l'empreinte du niveau
aujourd'hui, si son `simVersion` est celle du jeu et si son replay est là. Sinon rien : **la course
reste cachée jusqu'à son nouveau calcul** (la règle du joueur). `tasForLevel` donne toutes les
catégories visibles d'un niveau, `loadTasReplay` son replay (à rejouer avec `ReplaySimulator` sur
un monde qui vient de charger le niveau, comme tout replay). Le libellé honnête de tous les écrans
est `tasTimeLabel()` : « Meilleur temps trouvé par la machine ».

## Lancer une recherche

```
cmake --build build --target cosmic_tas
./build/bin/cosmic_tas sylvanox_01 ANY_PERCENT --budget 20
./build/bin/cosmic_tas sylvanox_01 NO_DAMAGE --budget 60 --seed-replay ma_course.cprz
```

| Option | Rôle |
|---|---|
| `--budget <minutes>` | temps de recherche (30 par défaut) |
| `--threads <n>` | fils de recherche (2 par défaut) |
| `--beam <n>` | états gardés par fil et par génération (40 ; le faisceau s'élargit quand il piétine) |
| `--seed <n>` | les choix aléatoires de la recherche |
| `--seed-replay <fichier>` | une course de départ (replay exact de ce niveau) : la recherche part d'elle et l'améliore |
| `--keep-seed-sections <n>` | les `n` premières sections de la course de départ gardées telles quelles (mise au point) |
| `--save-partial <fichier>` | la course après chaque section, en replay de ses entrées (pour repartir de là avec `--seed-replay`) |
| `--out <dossier>` | ailleurs que `data/tas/` |
| `--probe <repère> <y>` | les distances vers un repère le long d'une ligne du niveau (vérifier le parcours), rien d'autre |
| `--until-stopped` | un entraînement : des tours de recherche, chacun parti de la meilleure course, jusqu'à l'arrêt (sans budget) |
| `--round <minutes>` | la durée d'un tour (10 par défaut) : sa meilleure course est vérifiée et écrite à la fin de chacun ; sans course encore, le tour suivant repart des sections atteintes, deux fois plus long (60 min au plus) |
| `--progress <fichier>` | la progression, réécrite (atomiquement) toutes les demi-secondes : `game/tas/TasProgress.h` |
| `--stop-file <fichier>` | s'arrêter proprement dès que ce fichier existe |
| `--stop-on-stdin` | s'arrêter proprement quand l'entrée standard lit `stop` ou se ferme (le jeu fermé, même par un plantage) |
| `--no-planner` | sans le planificateur (« Le planificateur », ci-dessous) : pour comparer |
| `--portfolio` | le portefeuille de stratégies (faisceau, exploration, polissage, affinage) et la séparation et évaluation : [Le portefeuille](#le-portefeuille) |
| `--arms <a,b,…>` | le portefeuille avec ces bras seulement (`beam`, `explore`, `timing`, `refine`, ou un bras ajouté) |
| `--slice <secondes>` | la durée d'une tranche du portefeuille (45 ; une passe du faisceau : trois tranches au plus) |
| `--no-bnb`, `--bound-slack <s>` | sans séparation et évaluation ; ou avec une marge sur le temps à battre |
| `--user-dir <dossier>`, `--server <url>` | le niveau tel que le jeu le joue sur cet ordinateur : les révisions en ligne (campagne, entités) que le jeu a téléchargées |
| `--guide <replay> [--guide-name <joueur>]` | (2.99, plusieurs fois, 8 au plus) une course d'un joueur qui guide la recherche : un replay exact de **cette version** du niveau et de la simulation ; d'une autre version du même niveau, son **tracé** seulement (jamais ses entrées) ; d'un autre niveau, refusé (« Guide refusé (…) : … ») ; voir « Les guides » |
| `--phase`, `--phase-source <replay>`, `--realign <replay>` | le réalignement de phase : une arrivée en avance continuée par la suite des autres courses, après les attentes qui remettent le niveau en phase ; voir [Le réalignement de phase](#le-réalignement-de-phase) |
| `--branch <replay> [--branch-through <n>]` | une branche : les `n` premières sections du replay gardées, la suite entraînée avec sa propre meilleure course ; voir [La branche](#la-branche) |
| `--no-phase-leads` | sans les pistes de phase (pour comparer) |
| `--target <objet>:<but>[,…]` | (2.106) le faisceau sur la section où l'arène de cet ennemi est combattue, l'ennemi pesé comme un conseil le dit (`first`, `faster`, `spare`, `avoid`), `--budget` minutes ; voir [Priorités dans une arène](#priorités-dans-une-arène-2106) |
| `--target-out <fichier>` | (2.106) avec `--target` : son arrivée en avance qui ne rejoint pas la meilleure course, écrite pour une branche |
| `--rotate-windows` | (2.106) les fenêtres tournent sur tout le niveau comme avant 2.106, au lieu du front (pour comparer) ; voir [Le front](#le-front-2106) |
| `--split-bound`, `--finish-bound` | (2.111) la séparation et évaluation d'avant (le temps au point de passage seul), ou la borne de la fin seule ; par défaut, la règle hybride : voir [Le plancher](#le-plancher-la-borne-de-la-fin) |
| `--floor-2111` | (2.111.1) les planchers de 2.111 (tous les pouvoirs du niveau comptés partout, +25 %) au lieu du kit de chaque section : pour comparer ; voir [Le plancher](#le-plancher-la-borne-de-la-fin) |
| `--no-tt`, `--no-share` | (2.111) sans la table de transposition, sans le partage des essayeurs (le front les prend tous) ; avec `--split-bound`, c'est la recherche d'avant 2.111 (pour comparer) |
| `--rendezvous-early` | (2.111) le rendez-vous des arrivées en avance après chaque tour (éteint par défaut : il n'a rien converti dans la [mesure](#mesure-ab), ni sous la simulation 22 en 2.114 : [mesure](#mesure-de-lassemblage-ab) ; `--no-rendezvous` reste accepté) |
| `--no-assembly` | (2.114) sans l'assemblage des meilleures sections (pour comparer) : voir [L'assemblage des meilleures sections](#lassemblage-des-meilleures-sections-2114) |
| `--assemble <replay>` | (2.114, plusieurs fois) l'assemblage seul, sur ces courses et la course de départ (les meilleures courses de plusieurs entraînements, une branche…), pendant `--budget` : la meilleure fois de chaque section parmi elles, leur somme, la course la plus rapide faite de leurs sections, vérifiée et écrite comme toute course |
| `--research`, `--no-research` | (2.115) la recherche depuis une avance dans l'assemblage : éteinte par défaut dans un entraînement (`--research` l'allume), allumée avec `--assemble` (`--no-research` l'éteint) ; voir [La recherche depuis une avance](#la-recherche-depuis-une-avance-2115) |
| `--mid-joins` | (2.115) les jointures en cours de section dans l'assemblage (éteintes par défaut : rien converti) |
| `--assembly-dump <dossier>`, `--assembly-verbose` | (2.115) chaque course que le lot de l'assemblage prend, écrite en replay (pour la rejouer avec `--assemble`) ; avec `--assemble`, le journal de chaque recherche depuis une avance et l'écart de chaque raccord qui échoue |
| `--rendezvous <replay> [--rendezvous-through <n>]` | (2.111) le diagnostic d'une arrivée en avance (ses `n` premières sections) contre la meilleure course — le chrono, l'état de sortie de Nova, le monde, où la suite de la meilleure course la quitte —, puis le rendez-vous sur tous les fils pendant `--budget` ; `--rz-horizon`, `--rz-window`, `--rz-behind` (secondes) |
| `--continue <replay> [--continue-through <n>]` | (2.111) la recherche de la suite de ce préfixe jusqu'à l'arrivée, la meilleure course pour guide, la séparation et évaluation comme dans un entraînement (mesurer le piège d'un optimum local) |
| `--value` | le réseau de neurones guide le faisceau (l'ordre de ses candidats, les coups donnés à chaque état ; jamais un élagage) et apprend pendant la recherche ; voir [Le réseau de neurones](#le-réseau-de-neurones) |
| `--value-learn`, `--no-value-learn` | le réseau apprend sans guider la recherche ; ou, avec `--value`, il guide tel qu'il est (sans apprendre : la recherche reste déterministe) |
| `--train-value [--value-run <replay>]… [--value-epochs <n>] [--value-holdout <replay>]… [--value-fresh] [--value-refit] [--value-quantile <q>]` | l'entraînement du réseau hors recherche : les courses données ajoutées à ses situations, `n` passes (30), son erreur sur les courses mises à part et le long de chaque `--value-holdout`, puis rien d'autre ; `--value-fresh` repart de rien, `--value-refit` refait le réseau sur les situations gardées, `q` le quantile visé (0,25) |
| `--value-eval <replay>` | l'erreur du réseau le long de cette course (jamais apprise), puis rien d'autre |
| `--value-dir <dossier>` | ailleurs que `<dossier utilisateur>/tas/value/` |
| `--zones`, `--first-refine <s>`, `--whole-round-sections` | (2.116, éteints : la mesure) la section principale d'un tour choisie par le partage au lieu du front ; la première course trouvée affinée `s` secondes au plus, puis le tour finit ; sans course, une section qui peut prendre le reste du tour ; voir [le diagnostic](#la-simulation-22-en-partant-de-rien--le-diagnostic-2116) |
| `--boss-hp`, `--no-charge-moves`, `--back-keys` | (2.116) un boss compté par sa santé sur tout le combat au lieu de phase par phase ; sans les coups qui chargent un pouvoir (pour comparer) ; les trajectoires qui tirent un pouvoir en se retournant (mesuré, éteint : « Un récepteur dépassé ») |
| `--no-waits`, `--waits` | (2.118, **allumées par défaut** : la mesure) sans les attentes devant un mécanisme (pour comparer), ou avec : où la meilleure course attend devant un récepteur, un levier, une porte, une plateforme mobile ; la touche qui l'ouvre essayée au plus tôt, un tour sur sa section, une branche sur son arrivée en avance ; voir [Les attentes devant un mécanisme](#les-attentes-devant-un-mécanisme-2118) |
| `--waits-report [--waits-out <dossier>]` | (2.118) les attentes de la course de départ seules : chacune dite, la plus longue qu'une touche ouvre sondée (la touche au plus tôt, chaque façon), ses candidats (une course plus rapide vérifiée et écrite), puis rien d'autre ; `--waits-out` écrit chaque candidat en replay |
| `--no-arena`, `--no-arena-plans`, `--no-arena-moves` | (2.119, **allumé par défaut** : la mesure) sans le planificateur d'arène (pour comparer), ou sans l'une de ses deux parties : les plans du combat proposés au faisceau, les coups visés ; voir [Le planificateur d'arène](#le-planificateur-darène-2119) |
| `--arena-report <replay> [--arena-report <replay>]… [--arena-verbose]` | (2.119) les arènes de chaque course (portes fermées et ouvertes, vagues, ordre des victoires, où passe le temps), puis le combat planifié depuis la fermeture des portes, chaque ordre des cibles ; `--arena-verbose` : chaque plan étudié comme une course ; puis rien d'autre |
| `--arena-search <replay> [--arena-zone <objet>]` | (2.119) la recherche de la section de la première arène du replay (ou de celle-là) depuis l'image où ses portes se ferment, `--budget` minutes : la fin de la section et le temps de l'arène, puis rien d'autre (mesurer le planificateur seul) |
| `--platforms`, `--platform-rounds`, `--no-platforms` | (2.120, **éteints par défaut** : la mesure) les plans d'embarquement dans le faisceau ; avec `--platform-rounds`, aussi le tour sur le passage aux plateformes où la meilleure course perd du temps ; `--no-platforms` les garde éteints ; voir [Les plateformes et l'horloge des zones](#les-plateformes-et-lhorloge-des-zones-2120) |
| `--platform-report <replay> [--platform-report <replay>]… [--platform-joins] [--platform-plans]` | (2.120) les passages de chaque course aux plateformes mobiles (le temps à attendre, tombée ou à remonter, porté, sans avancer ; chaque embarquement avec l'horloge de sa zone et la phase de la plateforme) ; `--platform-joins`, avec deux courses ou plus : chaque raccord à un point de passage d'une arrivée plus tôt avec la suite d'une autre : finit-il plus tôt, sinon ce qui diffère (Nova, les horloges des zones, chaque cycle et l'écart modulo sa période) et si une pause qui remet les cycles en phase le sauve ; `--platform-plans` : depuis l'état de la course avant chaque passage où elle perd du temps, les plans du planificateur et ceux d'embarquement joués dans le vrai jeu ; puis rien d'autre |
| `--routes`, `--no-routes` | (2.123, **allumé par défaut** : la mesure ; `--no-routes` l'éteint) le graphe de routes : ses plans dans le faisceau et, dans un entraînement, la course plus rapide vérifiée aussitôt ou le tour sur la section où un de ses itinéraires, joué dans le vrai jeu, bat la meilleure course ; voir [Le graphe de routes](#le-graphe-de-routes-2123) |
| `--route-report <replay> [--route-report <replay>]… [--route-plans] [--route-trace <x0> <x1>]`, `--route-survey` | (2.123) chaque section de chaque course contre le graphe de routes (son itinéraire le plus rapide, les itinéraires par d'autres sols, les sols et les doubles sauts de la course) ; `--route-plans` : le planificateur le long des itinéraires, et le planificateur seul, joués dans le vrai jeu depuis l'état de la course au début de la section ; `--route-trace` : la course image par image entre deux x ; `--route-survey` : sans course, le graphe de chaque section depuis le niveau chargé ; puis rien d'autre |

La course trouvée est **vérifiée** avant d'être écrite ; un fichier qui garde une course plus
rapide (ou égale) du même niveau et de la même simulation n'est pas remplacé. Arrêtée (fichier ou
entrée standard), la recherche finit avec la meilleure course qu'elle tient, la vérifie, l'écrit si
elle est plus rapide, puis s'arrête : quelques secondes.

Le fichier de progression (`--progress`) :

```json
{"format": "cosmic.tas.progress", "phase": "searching", "level": "sylvanox_01", "category": "ANY_PERCENT",
 "elapsedMs": 61250, "explored": 30144, "seedMs": 86692, "bestMs": 86650, "candidateMs": 86601,
 "improvements": 1, "round": 2, "threads": 4, "sequence": 123, "message": "…"}
```

2.99 : `bestSplits` (les temps de `bestMs` à chaque point de passage), `bestSource`, `verifying` (un
candidat en vérification), `guides` (les courses de joueurs qui la guident : `player`, `timeMs`,
`splits`). `phase` : `starting`, `searching`, `verifying`, `stopped`, `failed` ; `bestMs` : la meilleure course
vérifiée de la session (celle de départ ou une plus rapide écrite) ; `candidateMs` : une course plus
rapide que la recherche tient, pas encore vérifiée ; `improvements` : les courses plus rapides que
celle de départ, vérifiées et écrites.

## La recherche

`tools/tas/` : `Course` (ce qu'une catégorie demande dans un niveau), `Search` (la recherche),
`Output` (l'enregistrement et la vérification).

**Le parcours, depuis la géométrie du niveau.** Les points de passage dans l'ordre de la route,
puis la sortie ; en 100 %, chaque éclat et chaque relique aussi, chacun dans la section où il fait
le plus court détour, l'ordre dans chaque section cherché (plus proche voisin puis 2-opt sur les
distances du niveau). Les distances viennent du modèle de déplacement de l'analyse des niveaux
(`LevelNavigator`, `game/levels/LevelAnalyzer.h` : la grille de 8 px, tomber partout, monter et
aller de côté à portée d'un appui, tous les pouvoirs, les portes ouvertes) : un champ de distance
vers chaque repère. La navigation des joueurs simulés des raids (`game/raid/nav`) ne sert pas à
cette distance (elle est faite pour les zones d'un raid et des cibles qui bougent) ; sa copie des
mouvements de Nova et du terrain sert au **planificateur** (ci-dessous).

**La progression d'un état** : la distance le long des repères déjà passés moins la distance des
pieds de Nova au suivant, plus ce que le monde a fait en route, lu de façon générique : portes et
leviers ouverts, récepteurs allumés, arènes vidées (`LevelEntity::keepState`), barrières de
pouvoir brisées, pouvoirs portés, phases et blessures des boss, cœurs restants. **Un monstre hors
d'une arène ne compte pas** (2.101) : ni ses blessures, ni sa mort ; le frapper coûte du temps le
plus souvent, et seul le temps de la course dit si c'était utile (« si tuer un monstre le fait
ralentir il ne doit pas le tuer »). Les ennemis d'une arène en combat comptent (ses portes restent
fermées jusqu'à la fin de ses vagues). Les doubles sauts font partie des coups essayés (le saut
relâché puis repris en l'air, dans la recherche comme dans le planificateur). Une
arène (une zone de combat dont les portes se ferment jusqu'à la fin de ses vagues) compte ses
ennemis restants de la même façon avant et après son début : y entrer ne coûte rien, la commencer
est un pas en avant ; pendant son combat, la progression est mesurée depuis son centre et aller
vers ses ennemis compte.

**Section par section.** De point de passage en point de passage (puis jusqu'à la sortie) ; chaque
fil part du même état avec son propre faisceau et ses propres tirages, la meilleure arrivée de
tous (la plus tôt, un cœur perdu comptant pour du temps perdu) devient le départ de la section
suivante. Chaque section garde sa meilleure arrivée pour chaque jeu de pouvoirs portés : quand une
section ne peut pas être finie, la recherche revient à la section d'avant et prend son arrivée
suivante (quelques fois au plus). Après chaque section, la recherche vérifie que le monde est le
même dans tous les fils.

**Un faisceau synchrone.** Tous les états d'une génération ont joué le même nombre de pas ; ils
sont classés par leur progression et gardés variés (un par endroit et par situation). Quand la
progression piétine, le faisceau s'élargit, les coups s'allongent et on en essaie davantage ; ils
reviennent à la normale dès qu'elle repart. **Une mort n'est jamais gardée**, quelle que soit la
catégorie : le faisceau continue avec les états en vie, et s'il n'en reste aucun (une impasse prise
trop vite, par exemple sur des plateformes mobiles au-dessus de l'acide), la section recommence,
avec un faisceau plus large.

**Les coups** : quelques pas d'entrées d'un joueur — une direction, un saut tenu un temps, un
second saut, une attaque, une interaction, la touche d'un pouvoir porté, Bas ou Haut — et, quand
un pouvoir est proposé, chaque réponse (le laisser, ou le mettre à la place de chaque
emplacement). Les choix passent par les entrées (`InputFrame`), comme ceux d'un joueur. Une
cinématique qu'on peut passer est passée comme un joueur la passe : la touche tenue 0,8 s.

**Les règles des catégories sont des contraintes** : Sans mort et Sans dégât rejettent l'essai à
la première mort ou au premier coup reçu ; 100 % suit son ordre de ramassage et compte chaque
collectible, et une course qui n'a pas tout ramassé à la sortie est refusée.

**Affinage.** La course trouvée est rejouée avec un changement d'entrée (l'appui ou le relâchement
d'une touche : saut, Dash, pouvoir, attaque, direction) avancé ou retardé d'un ou deux pas, ou un
appui supprimé ; un changement est gardé quand la course finit encore la catégorie, plus tôt (ou
aussi tôt avec moins d'entrées). Les états sauvegardés tous les 2 s de la course évitent de la
rejouer depuis le début.

**Course de départ** (`--seed-replay`) : jouée d'abord ; si elle finit la catégorie, c'est la
course à battre (la « meilleure course ») et elle guide toute la recherche (ci-dessous) ;
l'affinage part d'elle si rien n'est plus rapide.

### La meilleure course guide la recherche

* **Ses images, à chaque section, même après une divergence.** Chaque section est proposée aux
  faisceaux avec les images de la meilleure course pour cette section : par l'index de la section
  et, quand la course trouvée l'a quittée, aussi depuis l'instant où Nova y était la plus proche de
  son état présent (position et vitesse, à ± 1 s). Elles sont jouées depuis l'état où la recherche
  se trouve (l'appui de la jointure recalculé comme un joueur appuierait) ; leurs états rejoignent
  le faisceau à chaque génération (le faisceau peut en partir), et leur arrivée est une arrivée
  comme les autres. Avant, elles n'étaient proposées que tant que la course restait identique à
  la meilleure : à la première divergence, les sections suivantes étaient cherchées à l'aveugle.
* **Les raccords.** À la fin de chaque section, les meilleures arrivées (et celles de la meilleure
  course) sont jouées jusqu'à la sortie **avec la suite de la meilleure course**, reprise à
  quelques endroits proches (là où Nova y était la plus proche, et sa propre arrivée à ± 2 pas) :
  un raccord qui finit plus vite est une course entière plus rapide, aussitôt (rejouée depuis le
  départ avant d'être gardée, puis vérifiée par la lecture normale des replays comme toute course).
* **Le gagnant d'une section** est l'arrivée qui donne **la meilleure fin mesurée** (par son
  raccord) ; seulement quand aucune ne se raccorde, la meilleure fin estimée (sa propre arrivée plus
  le reste de la meilleure course depuis la sienne, un cœur perdu compté en temps, une marge de
  0,25 s). Une arrivée plus tôt mais dans un plus mauvais état ne passe plus devant : sur
  `sylvanox_01`, des arrivées de plus d'une seconde en avance au premier point de passage ne se
  raccordent jamais (elles ont laissé derrière elles ce dont la suite a besoin), et la recherche
  d'avant s'y perdait jusqu'à la fin de son budget.

### Le planificateur

`tools/tas/Planner.h` : une **source de plus** de candidats pour les faisceaux, à côté des images de
la meilleure course. Les coups tirés au hasard du faisceau enchaînent mal les dashs, les sauts
longs, les sauts muraux et les pouvoirs ; le planificateur les **planifie**, depuis l'état réel de
la course, vers le prochain repère (la fin de la section).

* **Où il planifie** : dans la copie légère des mouvements de Nova des joueurs simulés des raids
  (`game/raid/nav/BodySim`, vérifiée contre le vrai joueur par `tests/test_raid_nav.cpp` : la
  course, le saut et sa hauteur tenue, le temps de coyote et le saut tamponné, le double et le
  triple saut, la glissade et le saut mural, l'accroupi et la glissade au sol, la descente à
  travers une plateforme, les échelles, l'eau, les courants d'air, le dash et le saut long, la
  poussée ; **son énergie, sa régénération et ses temps de recharge**), contre une copie de la
  physique du niveau (`game/raid/nav/Terrain` : les plateformes mobiles là où elles **seront**, les
  plateformes qui s'effondrent, les zones). Un pas de la copie coûte environ 0,4 µs, contre 20 à
  75 µs pour un pas du vrai moteur et 0,1 à 0,3 ms pour restaurer un état sauvegardé : un plan de
  12 s se cherche en quelques dizaines de millisecondes.
* **Comment** : un faisceau synchrone dans le temps, sur des manœuvres de 8 pas : courir, le saut
  tenu (sa hauteur), relâché puis appuyé de nouveau à deux moments (le double saut, le saut mural,
  **le saut appuyé avant l'atterrissage**, que le tampon garde), un saut bas, Bas (glissade, chute
  rapide, descente à travers une plateforme), le dash à plat et en diagonale, **le saut long** (un
  saut appuyé pendant le dash au sol), le dash fini par un saut en l'air, la poussée. Un dash n'est
  proposé **que si l'énergie, la recharge et les usages en l'air le permettent** dans la manœuvre :
  sinon le faisceau attend la régénération ou fait autre chose. Tous les états d'une génération
  ont joué le même nombre de pas : la première arrivée est la plus rapide trouvée. Les états sont
  classés par une estimation du temps qui reste : la distance du niveau au repère (`LevelNavigator`)
  là où Nova est et là où son élan la portera un instant plus tard (**garder l'élan** plutôt
  qu'arriver « près » mais lent), moins un peu pour l'énergie et les sauts gardés ; un seul état par
  endroit, vitesse et ressources. Sans arrivée dans l'horizon (12 s), les plans les plus avancés.
* **Validé par le vrai jeu** : la copie ne connaît ni les ennemis, ni les coups, ni les dégâts.
  Chaque plan est joué dans le vrai monde de la recherche, morceau par morceau comme les images
  de la meilleure course ; **chacun de ses préfixes est proposé au faisceau, qui ne le garde que
  sur son mérite réel** (pas de place réservée, contrairement à la meilleure course) ; son
  arrivée est une arrivée comme les autres, classée, raccordée et vérifiée de la même façon ; la
  course finale est toujours vérifiée par la lecture normale des replays.
* **Quand** : au début de chaque section (depuis l'état de départ) et toutes les 8 générations
  depuis le meilleur état du faisceau (6 plans en cours au plus par fil). Les mêmes entrées
  donnent les mêmes plans (rien d'aléatoire).
* **La borne inférieure** (`Planner::lowerBoundSeconds`, `lowerBoundToFinish`) : un temps que Nova
  ne peut **jamais** battre pour toucher un repère (ou la sortie, en ligne droite : une course peut
  laisser des repères de côté), pour l'élagage des autres sources (« horloge + borne ≥ meilleur
  temps intermédiaire connu » : inutile de continuer). Par axe, l'écart entre la boîte de Nova et
  celle du repère divisé par la vitesse la plus grande possible sur cet axe : la course, la
  glissade, les sauts, le saut mural, le recul d'un coup, les tremplins et les plateformes mobiles
  du niveau, et les pouvoirs — portés, ou que le niveau peut encore donner (comptés comme portés) ;
  **le dash et la poussée ne comptent qu'à partir du moment où l'énergie et la recharge les
  permettent** ; une téléportation couvre sa distance d'un coup (une par recharge) ; un retour en
  arrière (le rappel) annule la borne. Admissible par construction (lignes droites, vitesses
  maximales), donc large : vérifiée sur la course livrée de `sylvanox_01` (une borne tous les
  30 pas vers chaque repère encore devant, jamais au-dessus du temps réellement mis) et sous les
  temps d'une force brute et du planificateur sur de petits mondes (`tests/test_tas_planner.cpp`).
  Ce qu'elle suppose : aucune mort ne rapproche du repère (la réapparition se fait à un point de
  passage déjà touché, derrière).
* **Ce qu'il compte** (journal, `SearchOutcome::planner`) : plans proposés, plans dont un état a
  été gardé par un faisceau, plans arrivés au bout de la section dans le vrai jeu, sections dont la
  gagnante vient d'un plan, et **l'écart entre la copie et le vrai jeu** (les pieds de Nova, en
  pixels, par nombre de pas joués du plan).
* **Un chemin humain** (facultatif, `SearchOptions::routeHints` : les positions et les temps de la
  trajectoire d'un fantôme) : seulement un point de départ (un chemin humain n'est pas la limite).
  Le planificateur vise toujours le repère, et aussi le point de ce chemin une seconde plus loin
  que Nova (une étape intermédiaire), tant qu'il est sur le chemin du repère ; de moins en moins
  souvent (un plan sur 2, 4… 16) dès que Nova y est aussi tôt que l'humain, ou plus tôt.
* Chaque plan est une `Lead` de source `planner` (comme la meilleure course et les guides, mais sans
  place réservée) : une section gagnée par un plan et une course plus rapide qui en vient le disent
  (`bestSource`).
* Une section ne s'arrête pas (quelques générations après la première arrivée) tant que les images
  de la meilleure course et des guides jouent encore : une arrivée plus tôt (celle d'un plan) ne
  doit pas cacher celle qui se raccorde.
* `--no-planner` l'arrête (pour comparer).

**Mesure du planificateur** (`sylvanox_01` ANY%, depuis la course livrée 1:26.692, 7 min, 1 fil,
graine 1, une recherche du niveau entier ; les deux recherches en même temps sur 4 cœurs partagés) :

| Point de passage (chrono) | livrée | sans planificateur | avec |
|---|---|---|---|
| CP1 (Seuil des Anciens) | 11,0 s | 10,975 s | **9,167 s** |
| CP2 (Canopée brisée) | 30,1 s | 29,525 s | **25,275 s** |
| CP3 | 39,7 s | 45,850 s | 40,592 s |
| CP4 | 51,4 s | 58,733 s | 55,267 s |
| CP5 | 64,7 s | 71,458 s | 67,067 s |
| sortie (la recherche seule) | 1:26,692 | 1:35,033 | 1:34,542 |

Le planificateur gagne 1,8 s sur la première section et 2,4 s de plus sur la deuxième (le joueur
le plus rapide : 1,8 s et 4,1 s devant la course livrée). Ces arrivées ne se raccordent pas à la
course livrée (fin estimée) et le combat du boss, cherché de zéro en quelques minutes, reste bien
plus lent que celui de la course livrée : la course gardée reste 1:26,692 (1:26,675 sans le
planificateur, par un raccord après la section 1). Le gain vient des faisceaux qui partent des
préfixes des plans (63 plans sur 144 gardés au moins une fois), aucun plan entier n'est arrivé tel
quel au bout de sa section dans le vrai jeu. Écart copie / jeu : 8,5 px en moyenne sur les 32
premiers pas d'un plan, 38 px jusqu'à 128 pas, 79 px au-delà (les ennemis, les coups et les
plateformes hors de la fenêtre de la copie). Coût : 6,2 s de planification sur 3,5 min (16 M pas de
la copie, environ 0,4 µs chacun) ; les essais par seconde ne baissent pas de façon mesurable.

### Les tours

Un entraînement (`--until-stopped`) cherche par **tours** (`--round`, 10 min dans le jeu). Le
**premier tour** cherche tout le niveau, section par section, guidé comme ci-dessus. Dès le
**deuxième** (avec une course vérifiée), un tour cherche une **fenêtre** d'une ou deux sections
consécutives (une seule pour un niveau d'une ou deux sections) :

* les sections de la meilleure course **avant** la fenêtre sont **gardées exactement** (l'affinage
  n'y touche pas non plus) ; **après** la fenêtre, la course **rejoint la meilleure course** par
  ses raccords (si aucun ne finit, la recherche continue section par section, guidée, jusqu'à un
  raccord ou la sortie) ;
* la fenêtre est cherchée **en plusieurs passes**, de plus en plus profondes (faisceau ×1 à ×4,
  plus de coups par état, plus de générations après la première arrivée) ; sur une fenêtre de deux
  sections, une passe sur deux part de l'arrivée la plus tôt de la première section (son gain peut
  n'apparaître qu'avec la section suivante cherchée) ; le dernier sixième du tour est l'affinage, à
  partir du début de la fenêtre ;
* **les fenêtres tournent sur tout le niveau** (`WindowPlanner`, gardé tant que le processus vit) :
  d'abord les sections cherchées il y a le plus longtemps, et plus tôt de nouveau celles où un tour
  a gagné du temps (le poids d'un gain diminue de moitié à chaque tour qui n'y gagne rien) ;
* **jamais pire** : seule une course vérifiée plus rapide remplace la meilleure.

La progression (`--progress`) donne la fenêtre du tour (`focusFirst`, `focusLast` ; 0 : tout le
niveau) ; la courbe l'affiche (« Tour 3 · sections 4 à 5 (le reste suit la meilleure course) »).
Pendant une fenêtre, **« Finis » reste bas** : les essais du faisceau s'arrêtent à la fin de la
section cherchée ; ne vont jusqu'à la sortie que les raccords et l'affinage.

**Mesure** (2.98, `sylvanox_01` ANY%, depuis la course livrée 1:26.692, 4 fils, graine 1) : avant,
3 tours de 4 min restent à 1:26.692 (chaque tour recherchait tout le niveau, ne finissait pas la
section 3 dans son budget et rendait la course de départ) ; après, 2 tours de 3 min donnent
1:26.667 (tour 1 : raccords après les sections 1 et 4) puis 1:26.650 (tour 2, fenêtre 1 à 2).

### Le portefeuille

`--portfolio` (ou `--arms faisceau,…`) : un **portefeuille de stratégies** se partage chaque tour
(`tools/tas/Portfolio.*`). Avec une course de départ qui finit la catégorie, chaque tour cherche
une fenêtre dès le **premier** tour (`WindowPlanner` : d'abord les sections 1 et 2) et se découpe
en **tranches** (`--slice`, 45 s ; une passe du faisceau : deux tranches au plus) :

| Bras (`--arms`) | Stratégie | Fichiers |
|---|---|---|
| `beam` (faisceau) | une passe du faisceau sur la fenêtre (ci-dessus), raccords compris | `Search.cpp` |
| `explore` (exploration) | Go-Explore, ci-dessous | `Explore.*` |
| `timing` (polissage) | le polissage des timings, ci-dessous | `Timing.*` |
| `refine` (affinage) | l'affinage existant (dernier sixième du tour) | `Search.cpp` |
| autres | un bras ajouté par `Portfolio::addArm` (propositions du planificateur, raccords de guides…) | — |

* **Le bandit** (`Bandit`) : chaque tranche va, avec tous les fils, au bras tiré par
  *échantillonnage de Thompson* sur son **taux de gain** (millisecondes gagnées par seconde de
  calcul, loi gamma ; les tranches récentes pèsent plus, ×0,9 par tranche), avec un **plancher** :
  un bras sous 8 % du temps (moins s'ils sont nombreux) passe d'abord ; l'exploration garde
  **20 %** quoi que gagnent les autres (ses gains sont rares, et c'est elle qui cherche au-delà des
  routes connues, celle d'un joueur comprise). Le faisceau tourne pendant
  les cinq premiers sixièmes du tour, l'affinage seulement dans le dernier ; l'exploration, le
  polissage et les bras ajoutés partout.
* **Qui a trouvé quoi** : chaque course plus rapide est créditée au bras dont la tranche tournait ;
  le journal l'écrit (« Tranche exploration (45 s) : meilleure course … (améliorée) », puis
  « Portefeuille : faisceau 41 % du temps, … ») et le fichier de progression les donne
  (`strategies` : temps, gain, nombre de courses par bras). La courbe d'entraînement en fait deux
  lignes sous les comptes (« Trouvé par : exploration 2 · polissage 1 », « Part du temps : … »).
* **Les temps aux points de passage** de la course de départ et de chaque course écrite sont dans
  le journal (« Temps aux points de passage : CP1 10.975 CP2 30.110 … »).

**Go-Explore** (`Explore.*`) : une archive de **cellules** — l'endroit de Nova (grille de 24 px),
sa vitesse (par 50 px/s, montée ou chute), au sol ou non, sauts en l'air et Dash restants, énergie
(par quart), cœurs, pouvoirs portés et prêts, repère, ce que le monde a fait (jalons) — qui garde
pour chacune **le chemin le plus rapide connu** (ses entrées depuis le chargement, en arbre partagé,
et son état sauvegardé tant que la mémoire le permet : 140 par fil, les plus anciens oubliés et
rejoués depuis leur ancêtre le plus proche). On tire une cellule selon sa **promesse** (son avance
sur la meilleure course à progression égale, peu choisie, améliorée récemment) et selon son
**endroit** (la case de la grille, le repère, les jalons — pas la vitesse ni les sauts) : le poids
d'un endroit est partagé entre ses cellules, si bien qu'un endroit atteint par une seule cellule (le
premier pas d'un détour) est tiré aussi souvent que le sol le long de la meilleure course, connu à
toutes les vitesses. On y **revient** par son état sauvegardé, on **explore** quelques coups au
hasard (un saut tenu à la fin d'un coup l'est parfois encore au suivant : un saut complet, 58 px,
tient la touche plus longtemps qu'un coup ne dure) et ceux d'un planificateur, si un crochet
`proposals` en fournit ; chaque état **nouveau ou atteint plus tôt** devient ou améliore une
cellule. Rien n'est jeté pour être « loin du prochain repère » : c'est ce qui laisse vivre
d'autres routes. Une fin de section atteinte **plus tôt** que la meilleure course est jouée
jusqu'à la sortie avec la suite de la meilleure course (raccord réaligné) ; plus rapide, elle est
rejouée depuis le chargement puis offerte. L'exploration va **une section au-delà de la fenêtre** :
une arrivée plus tôt qui ne se raccorde pas tout de suite peut y trouver son propre chemin. L'archive vit tant que le processus vit (tour après tour,
une par fil : un état sauvegardé n'appartient qu'à son arène), bornée à 6 000 cellules par fil (quand
elle est réduite, la cellule la plus tôt de chaque endroit passe avant les autres : la carte des
endroits atteints reste entière) ; la course de chaque tour y entre comme une suite de cellules
« ancres » (toutes les 0,5 s). Des
**indices de route**, facultatifs (`GoExplore::routeHints` : des positions avec leur temps, prises
par exemple de la trajectoire d'un fantôme), favorisent les cellules proches de ce chemin (×1,5, et
jusqu'à ×3,5 quand elles y sont aussi tôt que l'indice ou plus tôt : ses temps aux points de
passage sont des cibles souples). Ils ne font qu'**amorcer** l'exploration : leur faveur diminue de
moitié toutes les 1 500 visites, et la nouveauté (cellules peu choisies, nouvelles ou améliorées)
comme l'avance sur la meilleure course continuent de choisir, hors de ce chemin aussi : la route
d'un joueur est un départ, pas la limite. Sans eux, l'archive trouve ses routes seule.

**Le polissage des timings** (`Timing.*`) : la fenêtre de la meilleure course vue comme ses
**événements d'entrée** (appui et relâchement de chaque touche, à leur image), puis, contre le vrai
jeu depuis des états sauvegardés toutes les secondes :

1. chaque événement **décalé de ±1 à ±3 images** (force brute image par image, comme les
   brute-forcers de TAS), d'abord ceux qui précèdent une **perte de vitesse** (vitesse horizontale
   qui chute, atterrissage, mur) ;
2. des **appuis courts ajoutés** (saut, touche d'un pouvoir, direction ; 1, 6 ou 12 images, juste
   avant ces pertes) ou **relâchés un instant**, des **appuis courts supprimés** ; puis ±4 à ±6 ;
3. une **évolution différentielle** (population 10) sur le vecteur des décalages des 8 événements
   les plus proches des pertes, arrondi aux images : les changements conjoints.

Mesure : la progression de Nova (le score de la recherche) à l'image où la meilleure course finit la
fenêtre ; une modification plus avancée est jouée jusqu'à la sortie avec la suite (raccord) ; plus
rapide, elle est rejouée depuis le chargement. Les images d'avant la fenêtre, d'une cinématique,
d'un passage de cinématique ou d'une réponse à un pouvoir ne changent jamais.

### Séparation et évaluation

Avec le portefeuille (`--no-bnb` pour l'enlever, `--bound-slack <s>` pour une marge), le faisceau
et l'exploration **abandonnent un état** quand son chrono plus une **borne inférieure** du temps
qu'il lui faut encore pour finir sa section dépasse le temps de la meilleure course à ce point de
passage (plus le retard pris avant la section, pour ne pas condamner une course déjà en retard)
(`Bound.*`). La borne doit rester **admissible** (jamais plus que la vérité) :

* horizontalement, l'écart à la boîte du point de passage (moins ce qu'une téléportation portée
  franchit d'un coup) sur la plus grande vitesse horizontale du jeu de pouvoirs : course, glissade,
  saut mural, recul, chaque vitesse des pouvoirs portés (Dash, Impulsion, Grappin…), sa vitesse du
  moment et la plus grande vitesse de la meilleure course (tremplins, vents), le tout **+25 %** ;
* le long du parcours, la distance du champ de `LevelNavigator` (×0,7 : sa grille et sa portée
  sont grossières) jusqu'au point de passage, ou jusqu'à la région où il compte comme dépassé, sur
  la plus grande vitesse dans toutes les directions (chutes, sauts) ;
* un crochet `Portfolio::lowerBound` prend une borne plus serrée d'ailleurs (le planificateur) :
  la plus grande de deux bornes admissibles l'est encore.

Le test (`tests/test_tas_portfolio.cpp`) rejoue la course livrée de `sylvanox_01` image par image :
la borne ne dépasse **jamais** le temps qu'il lui restait vraiment, aucun de ses états n'est abandonné,
et la même course retardée de 2 s l'est avant le premier point de passage. Les états que le
faisceau proposait lui-même (ses images de la meilleure course) ne sont jamais abandonnés ; une
génération entièrement abandonnée termine la section au lieu de la recommencer.

**Depuis 2.111, la fin d'abord.** Comparer au temps de la meilleure course **au point de passage**
condamne un état qui arrive plus tard au point de passage mais finirait plus tôt (une autre sortie de
section, une avance perdue puis regagnée) : c'est ce qui empêchait l'avance de l'arène de devenir une
course (voir [Convertir le potentiel](#convertir-le-potentiel-2111)). La règle par défaut est
**hybride** : la borne de la **fin** (admissible) toujours, le point de passage seulement pour un état
dont la section a commencé au plus tôt comme celle de la meilleure course — un état qui porte une
avance n'est jugé que par la fin. `--split-bound` remet la règle d'avant, `--finish-bound` la fin seule.

### Mesure du portefeuille

`sylvanox_01` ANY%, depuis la course livrée (1:26.692), entraînement en tours de 5 min, 2 fils,
graine 1, 20 min chacun, l'un après l'autre (machine de 4 cœurs partagée avec d'autres
compilations : les temps sont bruités). Meilleure course **vérifiée** à la fin de chaque tour :

| Configuration | 5 min | 10 min | 15 min | 20 min | Essais (20 min) | Gains trouvés par |
|---|---|---|---|---|---|---|
| Recherche d'avant (tour 1 : tout le niveau) | 1:26.675 | 1:26.667 | 1:26.667 | 1:26.642 | 1,84 M | faisceau (raccords) |
| Portefeuille entier (`--portfolio`) | 1:26.675 | 1:26.675 | 1:26.650 | **1:26.092** | 1,76 M | faisceau 6, exploration 0, polissage 0, affinage 0 |
| Exploration seule (`--arms explore`) | 1:26.675 | 1:26.675 | 1:26.675 | 1:26.675 | — | exploration 1 |
| Faisceau seul dans le portefeuille (`--arms beam,refine`) | 1:26.675 | 1:26.675 | 1:26.650 | 1:26.175 | 2,71 M | faisceau 3, affinage 1 |

Temps aux points de passage de la course finale (CP1 « Seuil des Anciens », CP2 « Canopée brisée ») :

| Course | CP1 | CP2 | CP3 | CP4 | CP5 | CP6 | Fin |
|---|---|---|---|---|---|---|---|
| Livrée | 11.025 | 30.142 | 39.658 | 51.433 | 64.667 | 83.525 | 86.692 |
| Recherche d'avant, 20 min | 10.983 | 30.117 | 39.633 | 51.408 | 64.617 | 83.475 | 86.642 |
| Portefeuille, 20 min | 10.983 | 30.125 | 39.642 | 51.417 | 64.625 | **82.917** | 86.092 |
| Exploration seule, dès 3 min | **10.850** | 30.125 | 39.642 | 51.417 | 64.650 | 83.508 | 86.675 |
| Faisceau seul dans le portefeuille, 20 min | 10.983 | 30.125 | 39.642 | 51.417 | 64.625 | 82.942 | 86.175 |

Ce que cela dit, honnêtement :

* **Le gain de 0,55 s du portefeuille est au segment du boss** (CP5 → CP6 : 18,29 s au lieu de
  18,86 s), trouvé par le **faisceau** pendant le tour 4, dont la fenêtre était les sections 6 et 7 :
  avec le portefeuille, les fenêtres commencent dès le tour 1 (sections 1-2, 2-3, 4-5, 6-7), alors
  que la recherche d'avant passe son premier tour sur tout le niveau et n'y était pas encore au bout
  de 20 min (1-2, 2-3, 4-5). Le faisceau seul dans le même cadre (fenêtres dès le tour 1,
  séparation et évaluation) trouve le même gain (1:26.175) : **il vient du calendrier des fenêtres
  et du faisceau, pas de l'exploration ni du polissage**, qui ont pris 39 % du temps sans gain ici
  (l'écart 1:26.092 / 1:26.175 est du bruit entre deux tirages). Le portefeuille n'est donc pas
  activé par défaut.
* **L'exploration finit le segment 1 en 10,850 s** (0,13 s plus tôt que le faisceau, 0,18 s plus tôt
  que la course livrée) : le gain à la fin n'est que de 17 ms, parce que **CP2 tombe à 30,125 s dans
  toutes les courses** : quelque chose du monde (une plateforme, une porte à minuterie…) fixe ce
  temps, et une avance au segment 1 est absorbée. Les arrivées jusqu'à 0,6 s plus tôt à CP2 que le
  faisceau trouve ne se raccordent pas à la suite de la meilleure course (leur monde n'est plus en
  phase) ; la séparation et évaluation les coupe à la section suivante quand elles ne peuvent plus
  battre le temps du point de passage. Gagner des secondes aux segments 1 et 2 demande donc de
  chercher **les sections suivantes depuis ces arrivées**, pas de rejouer la fin de la meilleure.
* **Le polissage** n'a rien trouvé sur cette course (7 tranches, ±1 à ±6 images, ajouts, retraits,
  évolution) : l'affinage d'avant l'a déjà beaucoup décalée image par image, et la plupart des
  décalages n'y changent rien (98 sur 130 au segment 1) ou cassent la suite (32) : le temps y est
  fixé plus loin. Il retrouve une image perdue quand elle compte (test).
* **Sur le petit niveau du test** (un mur, une porte au pied qui s'ouvre à 12 s, le champ de
  distance disant « par la porte », trois marches de 50 px menant au rebord au-dessus du mur) :
  avant la simulation 20, l'exploration passait en 11,8 s parce qu'une glissade traversait la porte
  FERMÉE (défaut corrigé). Ensuite, elle ne trouvait plus que la porte : **15,900 s en 150 s**
  (240 000 visites). Les cellules des marches et du rebord étaient bien atteintes, mais presque
  jamais tirées, puis **jetées à la réduction de l'archive** : la montée coûte du temps à progression
  égale (avance de -0,2 à -0,8 s), et des milliers de cellules du sol (mêmes endroits, autres
  vitesses, autres sauts) passaient avant elles ; de plus, un coup au hasard ne tenait jamais le
  saut plus de 24 images (48,6 px, moins qu'une marche : il fallait le double saut à chaque
  marche). Avec le poids par endroit, la carte des endroits gardée et le saut tenu d'un coup à
  l'autre : **12,167 s en 2 822 visites (1,4 s)**, le mur passé à 6,54 s par le rebord. Sur
  8 graines, trouvé chaque fois, entre 2 800 et 8 200 visites (sans le saut tenu : entre 1 000 et
  16 600 ; et alors, en 60 s, le poids par endroit seul échoue sur une graine sur quatre, la carte
  gardée seule sur deux). Sur `sylvanox_01` (sections 1-2, 90 s, un fil), ni avant ni après aucun
  gain : 4 039 visites au lieu de 3 007, 23 910 cellules nouvelles au lieu de 14 925.
### Les guides (2.99)

Une recherche qui reste près de sa meilleure course ne trouve pas un autre chemin ni une autre
technique : sur `sylvanox_01`, le PB d'un joueur avait plus de 4 s d'avance avant le boss (ses
segments 1 à 5 : 1,8 s, 4,1 s, 0,7 s, 0,7 s et 0,9 s plus rapides ; la machine, 10,6 s plus rapide
sur le boss). **Les rounds reviennent-ils sur les points de passage déjà passés ?** Oui : les
fenêtres tournent sur toutes les sections (`WindowPlanner`). Mais chaque fenêtre cherche **près de
la meilleure course** : un raccourci, un autre chemin, un autre ordre ou un autre usage des
pouvoirs restent hors de portée, sauf si un **guide** les apporte.

* `--guide <replay>` (plusieurs) : des courses de joueurs, chacune un replay exact de cette version
  du niveau (empreinte de classement, `kSimulationVersion`, touches par emplacement, course seule) ;
  sinon refusée avec la raison. Au départ, chacune est **mesurée** : son temps quand elle finit la
  catégorie (vérifiée comme une course de la machine), ses temps à chaque point de passage.
* Comme la meilleure course, chaque guide est **offert à chaque section** (par l'index de la section
  et réaligné sur la position de Nova : `Lead`, une suite d'entrées nommée par sa source, que le
  faisceau suit et dont il part) et chaque arrivée est **raccordée** à la meilleure course **et à
  chaque guide** qui finit (la fin la plus rapide).
* **L'assemblage** (la première chose qu'un tour fait avec des guides, puis à chaque meilleure
  course nouvelle) : depuis le départ, section par section, la voie de chaque source (la meilleure
  course, chaque guide : par l'index de la section et réalignée) est jouée depuis où l'assemblage
  en est ; les arrivées sont classées par la fin qu'elles donnent (raccordées, mesurées) et la
  meilleure est prise : une « somme des meilleurs segments » **qui se joue vraiment** (les états
  aux points de passage diffèrent : vitesse, énergie, santé, pouvoirs ; le raccord autour de chaque
  point de passage les absorbe, et ce qui ne se raccorde pas n'est pas pris). Une course entière
  plus rapide est rejouée depuis le départ puis vérifiée comme toute course ; le tour cherche
  ensuite **à partir d'elle**.
* **Honnêteté** : la course écrite dit qui l'a guidée (`guidedBy` : joueur, temps, replay) ; la
  courbe le dit (« Guidé par la course de NovaRider (1:18.442) ») ; elle reste « meilleur temps
  trouvé par la machine », jamais dans les classements ; aucun guide n'est cru : la course finale
  est vérifiée par la lecture normale des replays.
* **Dans le jeu** : l'entraînement d'une paire reçoit le **PB de cet ordinateur** (la tentative la
  plus rapide de la catégorie sur cette version du niveau dont le replay est gardé, non refusée ;
  « Guide : votre PB (oui / non) » dans les réglages, gardé dans `settings.json`).
* **Le tracé d'une ancienne version.** Une course d'une **autre version** du niveau (ses animations,
  ses cinématiques ont pu changer : ses entrées ne se rejouent plus pareil) n'est **jamais**
  rejouée ni assemblée : `--guide` la prend pour son **tracé** (`RouteHint` : les positions
  enregistrées dans son replay, à sa cadence, et ses temps aux points de passage). À chaque
  génération d'une section, en plus de sa sélection, le faisceau garde quelques états qui suivent
  ce tracé le plus loin (à 24 px d'un de ses points) : la recherche cherche les entrées
  d'aujourd'hui qui prennent le chemin du joueur, avec les règles d'aujourd'hui, et toute course
  est vérifiée comme d'habitude. La liste `routeHints` est générique (d'autres modules peuvent en
  proposer). Dit honnêtement : « Guidé par le tracé de la course de NovaRider (ancienne version du
  niveau) », et ses temps « CP5 : TAS +4,200 s sur NovaRider (ancienne version) » (une partie de
  l'écart peut venir du niveau changé, pas du jeu) ; ils n'entrent pas dans la somme des meilleurs
  segments. Le jeu passe le PB de cette version, sinon celui d'une ancienne version.
* **Un départ, jamais un plafond.** Un temps de joueur à un point de passage est une borne à
  battre : rien ne s'arrête ni ne ralentit quand la machine l'égale ; le tracé n'attire plus une
  section dès que la meilleure course y arrive aussi tôt que lui ; après un gain par un guide, les
  tours continuent comme d'habitude (fenêtres, affinage) ; l'écart passe au vert quand la machine
  passe devant.
* **Ce qui n'est pas encore fait** : les records du monde en ligne et les replays des meilleurs
  segments comme guides (le téléchargement des replays vérifiés existe, le lien avec
  l'entraînement non) ; un choix guide par guide ; les ensembles d'arrivées de Pareto aux points
  de passage (une arrivée plus lente mais plus rapide en vitesse ou en énergie gardée pour la
  suite ; la phase du monde, elle, est couverte par les attentes du réalignement de phase).

Mesure (2.99, `sylvanox_01` ANY%, 2 fils, depuis la course livrée 1:26.692 avec comme guide une
course 1:26.617 d'un autre entraînement) : 1:26.600 vérifiée et écrite **6 s** après le départ (un
raccord dans le guide après la section 1), 1:26.592 à 24 s, 1:26.567 au deuxième tour (1 min 40).
Avec le record de NovaRider (1:34.392, jeu 2.88, simulation 17 : son tracé seulement), 1 fil : la
recherche arrive au CP1 en 9,667 s (la machine 11,025 s, le joueur 9,225 s), mais l'avance fond
aux CP2 (28,825 s) et CP3 (39,433 s) et ne se raccorde pas à la meilleure course : **continuer
après une arrivée de plusieurs secondes en avance** reste la limite (les éléments du niveau qui
bougent avec le temps ne sont plus au même endroit pour les images de la meilleure course).

### Le réalignement de phase

**Le problème mesuré.** Une arrivée en avance à un point de passage ne joue plus la suite de la
meilleure course : ce qui bouge avec le temps (plateformes mobiles, lasers, patrouilles) n'est plus
au même endroit pour ses images. Sur `sylvanox_01`, l'entraînement « fresh » de la nuit (sans course
de départ, avec le planificateur) arrive au CP2 en 23,925 s, 6,2 s avant la meilleure course d'alors
(30,125 s), mais au CP3 en 39,517 s, presque en même temps qu'elle (39,642 s) ; sa course entière,
1:19.275, garde surtout l'avance des sections 1, 2, 4, 5 et du boss.

**Ce qui fixe le CP3 vers 39,5 s** (mesuré avec `--study`, le chemin de Nova toutes les 0,25 s) :
pas un minuteur du niveau. La course « fresh » reste **4 s devant la porte o171** (x ≈ 4300, de
27,9 s à 32,0 s) avant de se retourner pour tirer l'onde sur le récepteur o172 qu'elle a dépassé
(énergie 150 → 140 à 31,65 s) ; la meilleure course le tire en chemin et passe la porte à 32,4 s :
les deux passent la porte à 0,3 s près, puis les plateformes mobiles (o186 à o188 : périodes 7,4 s,
5,26 s et 6,76 s) du même cycle. Rejouer les images de la meilleure course derrière l'arrivée en
avance passe la porte (après 16 images d'attente : l'énergie) mais tombe aux plateformes : avec
6,1 s d'avance et des périodes de 6,8 et 7,4 s, la seule attente qui remet ces deux plateformes en
phase est l'avance entière. Gagner là demande un autre passage des plateformes (le faisceau, le
planificateur), plus tôt dans leur cycle — d'où les pistes de phase ci-dessous, qui donnent ce
départ au faisceau.

**Le CP2 « fixé » vers 30,1 s** des mesures d'avant ne l'était pas par le niveau : la meilleure
course d'alors perd environ 3 s à monter vers x ≈ 1870 (de 13,4 s à 17,9 s ; « fresh » y monte en
1,5 s) et 0,5 s arrêtée vers x ≈ 3665 ; mais toute arrivée au CP2 entre 22,6 s et 30,5 s environ
passe les plateformes de la section 3 au même cycle et arrive au CP3 vers 39,5 s : la fin mesurée ne
change pas, et le gagnant d'une section (classé par la fin mesurée) ne préférait jamais un CP2 plus tôt.

**Le réalignement** (`tools/tas/Phase.h`, générique : rien n'y connaît un niveau) :

* **Les éléments périodiques** du niveau (`periodicElements`) : une plateforme mobile (ni
  déclenchée ni à l'arrêt) a pour période l'aller et retour, attentes comprises
  (2 × (longueur / vitesse + attente)) ; une orbite 2πr / vitesse ; un laser allumé + éteint. La
  **période rencontrée** par une section (`periodMet`) : la plus longue de ceux dont la zone (élargie
  de 96 px) touche le chemin de la source dans la section.
* **Les attentes** : depuis l'arrivée en avance, les images de la source pour la section, jouées
  après k images sans rien appuyer, k de 0 à min(avance + 0,5 s, période rencontrée + 0,5 s, 8 s)
  (0,5 s au moins), toutes les 4 images puis image par image juste sous les meilleures ; depuis le
  début de la section de la source et depuis l'image où Nova y était la plus proche (après
  l'attente). k = l'avance remet tout le monde périodique en phase : la recherche ne perd jamais
  l'avance par l'attente, elle cherche **la plus petite** attente qui marche.
* **Hors de phase** : un essai à plus de 96 px du chemin de la source 40 images de suite s'arrête ;
  les deux qui sont allés le plus loin reçoivent **une seconde attente** au dernier endroit, avant
  leur sortie du chemin, où la source avait les pieds au sol (un arrêt propre), dans ce qui reste de
  l'avance. Un essai qui ne peut plus arriver avant les arrivées gardées (au rythme de la source,
  moins 0,5 s), ou plus de 1,5 s après le temps de la source pour la section, s'arrête aussi ; une
  mort n'est jamais gardée.
* **Plusieurs sources** : chaque section essaie chaque source qui l'a (la meilleure course, les
  guides, les `--phase-source`, la branche, les arrivées en avance du tour) : une course peut prendre
  la section d'une source après l'arrivée d'une autre, remise en phase — une somme des meilleurs
  segments qui se joue vraiment. La course entière est rejouée depuis le chargement, puis vérifiée
  par la lecture normale des replays comme toute course (source `phase`).
* **Les touches des pouvoirs suivent les pouvoirs** (`remapSlots`, `Sim.h`) : un replay appuie la
  touche d'un **emplacement** ; une source qui porte d'autres pouvoirs, ou les mêmes à d'autres
  emplacements (« dash, onde, impulsion » contre « dash, onde, bouclier, impulsion »), voit ses
  touches d'emplacement (et la réponse à une offre de pouvoir) déplacées vers l'emplacement qui porte
  le même pouvoir dans le monde joué ; un pouvoir que ce monde ne porte pas : sa touche est retirée.
  `RunStudy` garde pour chaque image la disposition des emplacements de la source.
* **Quelles arrivées continuent** (aux fins de section) : d'abord la suite **pure** de la source dont
  le préfixe est le début (ses sections suivantes, sans attente) — le réalignement ne fait jamais pire
  que cette source ; puis un **ensemble de Pareto** : les arrivées les plus tôt (un cœur perdu compte
  0,25 s), et une plus tardive seulement si elle garde plus d'énergie ou de santé que toutes celles
  déjà gardées (6 au plus). Mesuré : la section 4 de « fresh » derrière le CP3 de « main » arrive
  1,5 s plus tôt, mais le boss de « main » ne se refait plus derrière elle : sans la suite pure, la
  seule suite qui finissait était perdue.
* **Pareto par phase** : une arrivée plus tôt qui attend atteint, debout, toutes les phases plus
  tardives du monde périodique ; les attentes jusqu'à l'avance couvrent donc les arrivées plus
  tardives qui ne diffèrent que par la phase. Ce qu'elles ne couvrent pas : la vitesse et l'énergie
  gardées (l'ensemble de Pareto ci-dessus) et les ennemis déplacés par Nova (la position d'un ennemi
  dépend d'elle).
* **Rien ne finit** : `--realign-out` écrit alors la voie réalignée la plus avancée (jusqu'à la fin
  de sa dernière section atteinte) : le point de départ d'une **branche** (ci-dessous), où le
  faisceau cherche ce que les images d'une source ne refont pas (un combat).

**Dans la recherche** :

* **Les pistes de phase** (`SearchOptions::phaseLeads`, `--no-phase-leads` pour comparer) : quand la
  course est en avance d'au moins 0,25 s sur la meilleure course (ou un guide) au début d'une section,
  les images de cette source pour la section sont aussi offertes au faisceau **après l'attente qui
  les mène le plus loin sur leur chemin** (`Worker::phaseWait` : k de 0 à l'avance + 0,5 s, 8 s au
  plus, toutes les 4 images ; deux pistes : la plus courte attente qui arrive, si elle garde au moins
  0,25 s d'avance, et celle qui va le plus loin pour le temps attendu — images sur le chemin moins
  images d'attente, une seconde au moins — : passé une porte, jusqu'au prochain élément hors de phase) :
  une piste comme les autres (place gardée dans le faisceau, qui en part) ; son arrivée est classée,
  raccordée et vérifiée comme toutes (source `phase`). Le journal le dit (« phase : la course en
  avance de 6,20 s sur un guide ; ses images de la section 3 : […] le plus loin sur son chemin après
  0,133 s d'attente »).
* **Les arrivées en avance gardées** (`SearchOutcome::early`) : à la fin de chaque section, les
  arrivées au moins 0,25 s avant la meilleure course qui ne se raccordent pas (les deux plus tôt par
  section, aussi saines ou plus) ; un entraînement avec `--phase` les réaligne après le tour.

**Dans un entraînement** (`cosmic_tas`) :

| Option | Rôle |
|---|---|
| `--realign <replay>` | les premières sections du replay gardées (jusqu'à chacune de ses sections, ou `--realign-through <n>`), la suite réalignée sur la meilleure course (`--seed-replay`), le replay lui-même et chaque `--realign-source <replay>` ; une course plus rapide est vérifiée et écrite ; `--realign-out <fichier>` : la plus rapide trouvée, plus rapide ou non ; sans `--until-stopped`, rien d'autre |
| `--phase` | au début de chaque tour dont les sources ont changé, chaque préfixe d'une source qui, suivi des meilleurs segments des autres, pourrait battre la plus rapide (0,1 s au moins ; les plus prometteurs d'abord), réaligné sur toutes, une avance par fil (`--threads`) ; après chaque tour, ses arrivées en avance |
| `--phase-source <replay>` | (plusieurs) une course de ce niveau relue **à chaque tour** (le meilleur fichier d'un autre entraînement) : une source du réalignement et un guide du tour ; implique `--phase` |
| `--phase-budget <minutes>` | le temps d'un réalignement (3) |
| `--phase-wait <s>`, `--phase-keep <n>` | l'attente la plus longue (8 s) ; les arrivées gardées par section (3) |
| `--phase-trace` | chaque essai dans le journal (mesures) |
| `--phase-min-wait <s>` | l'attente tentée même sans élément périodique rencontré (0,5 s) |
| `--study <replay> [de à]` | le chemin de Nova toutes les 0,25 s du chrono (pieds, vitesse, énergie, santé, pouvoirs portés) et les fins de section, rien d'autre |

> **Simulation 20 (2.100) : ces temps ne tiennent plus.** Les mesures de cette partie et de « La
> branche » ont été faites en simulation 19 : les courses « main » (1:12.958 à 1:12.975), « fresh »
> (1:18.767 à 1:19.275) et les branches en 1:12.x **passaient la porte fermée o345 de l'arène de
> Thornwarden en glissant contre elle**, le Gardien vivant (la boîte de la glissade, plus large que
> celle de Nova debout, commençait dans la porte, et les collisions ne voient un mur que devant la
> boîte) : « le boss en 5,3 s » n'était pas un combat gagné. La simulation 20 corrige ce bug
> (`kSlideInWallsSimulation`, `tests/test_slide_walls.cpp`) ; ces courses ne finissent plus. Les
> mécanismes mesurés (phase, réalignement, branche) restent valables, leurs temps non : voir « La
> nuit sur le jeu corrigé ».

**Mesure** (`sylvanox_01` ANY%, 1 fil, la machine partagée avec deux entraînements sur 4 cœurs) :

| Essai | Résultat |
|---|---|
| `--realign` de la course « fresh » (1:19.275, CP2 à 23,925 s) jusqu'au CP2, sur la meilleure course « main » (1:26.025) et sur elle-même | **1:19.175** vérifiée et écrite en 28 s (2 706 essais) : la section 7 de « main » après le CP6 de « fresh », 2 images d'attente (3,175 s au lieu de 3,258 s) ; les sections 3 à 6 restent celles de « fresh » |
| Les images de « main » pour la section 3 derrière le CP2 de « fresh » (`--phase-trace`) | sans attente, bloquées à la porte o171 ; dès 16 images d'attente (l'énergie de l'onde), la porte passée vers 26,4 s, mais chute aux plateformes o186 à o188 pour toute attente sous l'avance (6,1 s) : leurs périodes (6,76 et 7,4 s) dépassent l'avance ; la seconde attente arrive au mieux à 40,04 s |
| Piste de phase dans une branche (préfixe de « fresh » jusqu'au CP2, un tour de 6 min) | la piste « 0,133 s d'attente » met le faisceau après la porte à 27,1 s (x = 4589 ; « fresh » y restait jusqu'à 32,0 s) ; le faisceau attend ensuite le même cycle des plateformes : CP3 à 39,267 s au mieux (0,25 s d'avance), CP5 à 61,833 s (0,73 s), sans course plus rapide |
| Réalignement des arrivées en avance de ce tour (CP3 39,267 s, CP4 47,858 s, CP5 61,833 s) | aucune ne finit avec la suite d'une source : l'arène de la section 4 et le boss (section 6) dépendent de l'état (ennemis réveillés autrement, énergie, santé), pas d'une phase |
| `--realign` de « main » (1:12.975, le boss en 5,3 s) jusqu'au CP3, sur « main » et « fresh » (1:18.767), touches remappées | la section 4 de « fresh » (dash, onde) arrive au CP4 en 49,900 s au lieu de 51,367 s ; la section 5 de « main » au CP5 en 64,325 s (0,24 s d'avance) ; mais le boss de « main » ne se refait pas : la course gardée est « main » elle-même (1:12.975, sa suite pure), la voie jusqu'au CP5 écrite pour une branche |

Ce que cela dit : la phase compte là où le niveau est **périodique** (plateformes, lasers : la section 7, la porte de la section 3) ; les arènes et le boss ne se « réalignent » pas, ils se cherchent. **Le CP3 vers 39,5 s est fixé par le cycle des plateformes o186 et o188** (une arrivée au CP2 vers 22,6 s, ou un autre passage, le précédent) — la course de NovaRider (version 2.88 du niveau) l'a pris au cycle précédent (CP3 à 33,04 s). Le boss se bat en **5,3 s** dans la course « main » de la nuit (1:12.975, trouvée par son faisceau : la porte o345 s'ouvre quand le Gardien tombe), contre 13,45 s dans « fresh » ; ses images ne refont pas ce combat derrière une autre arrivée (même 0,24 s plus tôt et avec plus d'énergie) : un combat se cherche, il ne se rejoue pas — d'où la branche engagée sur le CP5 de « fresh » (2 s devant « main ») avec « main » comme guide. **La fin est quantifiée** par l'ascenseur o364 de la dernière section (période 6,12 s) : des arrivées au CP6 jusqu'à 0,52 s plus tôt que la course 1:12.358 (une branche, tour 1) finissent toutes, réalignées, en 1:12.358 — une avance plus courte que la période est absorbée par l'attente, et le classement par la fin mesurée ne la voit pas ; de même le CP3 avec les plateformes de la section 3. Pour gagner là : une période entière d'avance (la branche garde une avance qui ne paie pas encore).

### La branche

`--branch <replay> [--branch-through <n>]` (`tools/tas/Branch.h`) : un entraînement qui **s'engage**
sur les `n` premières sections du replay (2 par défaut : une arrivée en avance), gardées exactement,
et entraîne **la suite**, tour après tour, fenêtres comprises (elles tournent sur les sections après
le préfixe seulement), depuis **sa propre meilleure course** :

* sa meilleure course est **gardée même plus lente que la meilleure course** (vérifiée par la
  lecture normale des replays, écrite dans son propre fichier : `--branch-out <dossier>`, par défaut
  `<--out>/branch` ; jamais `data/tas`) ; au redémarrage, la branche repart de ce fichier si sa course
  commence par le préfixe ;
* `--branch-share <f>` : la part des tours de la branche (0,5 : un sur deux) ; un tour de la branche
  commence par réaligner le préfixe sur toutes les sources (sa meilleure course, la meilleure course,
  les guides, les `--phase-source`), puis cherche sa fenêtre ; sans course encore, il cherche depuis
  la fin du préfixe ;
* **le retour** : une course de la branche plus rapide que la meilleure course (dès le départ aussi)
  **est** la meilleure course (vérifiée et écrite comme d'habitude) ; dans les tours de la meilleure course, la meilleure
  course de la branche est un guide (ses sections offertes, réalignées, raccordées, assemblées) et
  une source du réalignement de phase.

**Mesure** (`sylvanox_01` ANY%, 1 fil, tours de 5 min) : une branche engagée sur les 5 premières
sections de « fresh » (1:18.767 ; CP5 à 62,567 s, 2 s devant « main ») avec « main » (1:12.958 ; le
boss en 5,3 s) comme meilleure course, donc comme guide : au premier tour, la deuxième passe du
faisceau sur le boss arrive au CP6 en **69,025 s** (6,46 s de combat ; « fresh » : 13,45 s), puis la
piste de phase de la section 7 de « main » (0,167 s d'attente : l'ascenseur o364, période 6,12 s)
finit : **1:12.367**, vérifiée par la lecture normale des replays et écrite (branche et meilleure
course), 1,2 min après le départ — plus rapide que les deux entraînements de la nuit (1:12.958 et
1:18.767), là où ni le réalignement seul (le combat ne se rejoue pas) ni « fresh » seul (sans la course
de « main » pour guide) n'y arrivaient.
Puis une branche engagée sur les 2 premières sections de cette course (CP2 à 23,925 s ; tours de
8 min, sections 3 à 7) : 1:12.283 au troisième tour (sa fenêtre 6 à 7 : une meilleure sortie), puis
1:12.267 par l'affinage ; ses arrivées en avance aux CP3 (0,25 s), CP5 (0,73 s) et CP6 (0,52 s)
réalignées finissent en 1:12.358 : l'avance est absorbée par les plateformes et l'ascenseur.

### La nuit sur le jeu corrigé (2.100)

`sylvanox_01` ANY%, simulation 20 (la glissade ne traverse plus les murs, les portes fermées ni les
plafonds bas), `--portfolio --round 10`, la course de NovaRider pour guide, les courses de la nuit
(rejouées en simulation 20 : elles s'arrêtent à la porte) en `--phase-source` ; 3 fils, puis un
second entraînement à 1 fil (`--branch` sur les 5 premières sections d'une course de la nuit).
Chaque meilleure course est passée au détecteur de traversée (la boîte de Nova dans un solide,
image par image) : aucune.

| Heure (Paris) | Meilleure course | Trouvée par |
|---|---|---|
| départ | 1:26.025 | la meilleure course propre de la simulation 19 |
| 4h15 | 1:25.217 | faisceau (sections 3 à 7), affinage, polissage |
| 6h10 | 1:24.367 | faisceau 85.183 → 84.750 (une sortie de section), exploration 84.717 → 84.700, faisceau → 84.408, affinage |
| 7h20 | **1:23.900** | faisceau 84.342 → 84.042 → 83.983, affinage → 83.925, faisceau → 83.900 |

Points de passage de la course livrée : CP1 10,983 s, CP2 27,017 s, CP3 39,550 s, CP4 51,317 s,
CP5 64,525 s, CP6 80,875 s, arrivée 83,900 s (le boss : 16,35 s du CP5 au CP6). Le faisceau donne
l'essentiel des gains (une meilleure sortie de section, puis l'affinage la règle à l'image près) ;
l'exploration n'en donne qu'un. Ce qui reste : au CP3, la course attend encore 3,1 s le cycle des
plateformes o186 et o188 (7,4 s) — une arrivée au CP2 assez tôt pour le cycle précédent gagnerait
une période entière ; et la fin attend l'ascenseur o364 (6,12 s).

### Vérification au fil de l'eau (2.99)

Chaque course entière plus rapide que la recherche tient (raccord, assemblage, course trouvée,
affinage) est confiée **aussitôt** à un fil de vérification (`SearchOptions::onRun`) pendant que la
recherche continue : vérifiée par la lecture normale des replays (ci-dessous), **écrite** si elle
est plus rapide, sinon rien. Une plus lente en attente est oubliée au profit de la plus rapide. La
progression le dit en quelques secondes : `candidateMs` et `verifying` (« candidat 1:26.642 ·
vérification… »), puis `bestMs`, ses temps aux points de passage et l'origine du gain
(`bestSplits`, `bestSource` : `beam` la recherche, `guide`, `splice` l'assemblage, `polish`
l'affinage, `planner` le planificateur ; avec le portefeuille, `explore` et `timing` ; `phase` le
réalignement de phase, `branch` une branche qui part plus vite que la meilleure course). Le tour
suivant part de la meilleure course vérifiée. Jamais une course non vérifiée n'est écrite.

## L'IA du TAS (2.101)

Une IA **intégrée** à `cosmic_tas` (aucun modèle de langage, aucun service : tout tourne sur
l'ordinateur de l'administrateur, déterministe pour une graine et un nombre de cœurs donnés). Son but :
**passer le moins de temps possible à chaque endroit du niveau** tout en faisant ce que la catégorie
demande. Elle a trois parties.

### Les trajectoires

`tools/tas/Trajectory.h` : à chaque endroit où la meilleure course **perd de la vitesse** (Nova
ralentit, attend, se cogne), l'optimiseur part de l'état sauvegardé de cet instant et essaie
**toutes les variations** du passage : le moment du saut (à l'image près), la durée pendant
laquelle il est tenu (un saut tenu plus longtemps va plus haut), le **double saut** (quand, tenu
combien), la glissade, la chute rapide, le lâcher d'une plateforme, et chaque **pouvoir** prêt
(quand, dans quelle direction, tenu combien). Chaque essai est joué jusqu'à ce qu'il **rejoigne**
la meilleure course (même position, même vitesse à quelques pixels près) : l'avance au point de
jonction est le gain. Le meilleur essai est raccordé à la suite de la course et vérifié. Une avance
qui ne tient pas jusqu'au bout (la suite ne se rejoue plus : une plateforme, un ennemi au mauvais
moment) n'est pas perdue : elle donne le début de la course jusqu'au point de passage le plus loin
qu'elle atteint en avance, et **une branche** (ci-dessus) entraîne la suite depuis là, toute seule.

`cosmic_tas --trajectories [--traj-from <s>] [--traj-to <s>] [--traj-out <dossier>]` : seulement les
trajectoires de la meilleure course (sans le reste de la recherche), les passages et leurs gains
écrits au fur et à mesure.

### La mémoire

`tools/tas/Memory.h` : chaque passage résolu (une avance d'au moins 6 images) est retenu sous la
forme d'une **configuration** : la grille des solides devant Nova (16 × 10 cases de 16 px, une
derrière elle, le sol sous ses pieds sur la dernière ligne), sa vitesse (par 25 px/s), au sol ou en
l'air, ses sauts en l'air et son énergie restants, ses pouvoirs prêts. Avec elle, la suite de
touches qui l'a résolue et ce qu'elle a fait gagner. Retrouvée plus tard, **dans ce niveau ou un
autre**, la configuration est rejouée aussitôt (« j'ai déjà fait cette configuration de saut ») au
lieu des milliers de variations ; si elle ne rejoint pas la course à cet endroit, la recherche
complète reprend. Fichier : `<dossier utilisateur>/tas/memory.json` (4 000 configurations au plus ;
la moins utile laisse sa place). `--memory <fichier>` ou `--no-memory`. Le fichier est écrit une fois à la fois,
dans l'ordre des changements (2.112.1) : les trajectoires, l'essayeur d'un conseil, les verdicts du vérificateur et
« Oublier… » la changent chacun depuis son fil, et deux écritures à la fois partageaient sa copie temporaire (un
fichier cassé : une mémoire vide à l'entraînement suivant ; ou une liste plus ancienne écrite en dernier).

### Le directeur et ses pensées

`tools/tas/Director.h` : après le faisceau de chaque tour, le directeur décide, tranche après
tranche, ce que fait **chaque cœur** (un « essayeur ») ; plusieurs stratégies tournent **côte à côte**,
chacune sur ses cœurs et ses propres mondes :

* une course plus rapide vient d'être trouvée : **l'affinage** sur tous les cœurs ;
* il reste des passages de la meilleure course à chercher : **les trajectoires** sur tous les cœurs
  sauf un, laissé à **l'exploration** (les routes que rien n'indique) ;
* sinon : la stratégie qui a le plus gagné pour son temps (le portefeuille, ci-dessus).

Chaque décision et chaque découverte est une **pensée** (`Thought` : un code et ses nombres, jamais
une phrase : le jeu la formule dans la langue du joueur, `game/tas/TasProgress.cpp`) : un passage
lent repéré, une trajectoire trouvée (saut à +n images tenu m images, double saut…), une
configuration rappelée ou apprise, une branche, une course vérifiée, une course refusée. Le
fichier de progression garde les 60 dernières, l'état de chaque essayeur (sa stratégie, ses
sections, ses essais) et les configurations de la mémoire qui ont le plus gagné.

**Les pensées gardées (2.116).** Le fichier de progression garde 60 pensées ; pendant qu'elles cherchent, les
trajectoires en ajoutent plusieurs par seconde (« À x … la course perd … », « … aucune ne rejoint la course plus
tôt ») : dans un tour en fenêtre de `sylvanox_01`, 56 des 60 pensées en étaient, et ce que l'entraînement avait
décidé (le front, le partage, la course vérifiée) disparaissait en une minute de l'onglet « IA ». Quand la liste est
pleine, la plus ancienne de ces observations part d'abord ; les décisions, les gains et les vérifications restent
(`tas::pushThought`, `tests/test_tas_map.cpp`, « the thoughts kept »).

**Deux défauts corrigés (2.116).**

* **Des trajectoires sans endroit à chercher.** Quand les trajectoires ont cherché chaque endroit de la meilleure
  course (« Tous les passages de la course en … ont été cherchés »), le bandit pouvait encore les tirer : leur
  plancher (15 % du temps) les mettait d'abord tant que leur part restait dessous, et une tranche sans endroit
  revient aussitôt — sa part ne montait presque pas. Chaque tirage rejouait la meilleure course pour rien ; à côté
  de l'exploration (le partage « trajectoires + exploration » du directeur), leurs cœurs attendaient la fin de la
  tranche de l'exploration. (Lu dans le code ; dans la mesure de cette nuit — un tour de 10 min sur la section 1,
  les trajectoires épuisées à 6,9 min avec déjà 2,5 min de temps —, le bandit ne les a plus tirées : le défaut ne
  se montre que quand elles s'épuisent sous leur plancher, une petite fenêtre vite cherchée.) Maintenant le
  portefeuille note la meilleure course où elles n'ont plus rien
  (`Portfolio::trajectoryDone`) et ne les tire plus, ni dans la part du faisceau ni après, jusqu'à une course plus
  rapide (`tests/test_tas_portfolio.cpp`, « the trajectories are never drawn while they have no place left »).
* **Jamais avant le départ du chrono.** Les endroits des trajectoires commençaient à l'image 0 : pendant l'intro et
  l'apparition de Nova, une variation « rejoignait la course 0,608 s plus tôt » en images (l'intro passée plus tôt)
  au même chrono — aucune course plus rapide, et la mémoire retenait le départ du niveau comme une configuration
  de 0,608 s (vu sur `sylvanox_01`, `memory.json` : `clock 0, leadFrames 73`). Les trajectoires ne cherchent plus
  qu'à partir du départ du chrono (`tests/test_tas_mind.cpp`, « the trajectories never search before the clock
  starts », sur une course de la simulation 22 : `tests/data/tas_v22/sylvanox_01/ANY_PERCENT.cprz`, 1:18.867,
  trouvée de rien par un entraînement du diagnostic).

**Un récepteur dépassé (2.116, mesuré, éteint : `--back-keys`).** La meilleure course d'un entraînement de 2.114
(`sylvanox_01` ANY%, 1:25.567) passe le récepteur o172 à 25,8 s avec 135 d'énergie, attend 6 s devant la porte o171
(x ≈ 4310), puis se retourne et tire l'onde (31,88 s) : la porte s'ouvre à 31,975 s. Les trajectoires ne pouvaient pas
le voir : elles n'appuyaient la touche d'un pouvoir que tournées dans le sens de l'endroit (jamais en arrière), et ne
cherchaient le retour sur la meilleure course que 2 s après leurs variations (la meilleure course ne repart que 6 s plus
tard). Avec `--back-keys` (`TrajectoryOptimizer::Options::backKeys`) : la touche aussi appuyée en se retournant ; quand
la meilleure course reste sur place (à 48 px de là où elle était une seconde avant), le retour cherché jusqu'à la fin de
son attente (10 s de plus au plus) puis 2 s ; un retour d'une seconde ou plus que la suite de la meilleure course ne porte
pas jusqu'à la fin de la section est donné comme une avance au milieu de sa section (la variation, puis la suite de la
meilleure course tant qu'elle reste sur son chemin, moins une seconde), pour une branche. Mesuré :

* les trajectoires seules sur 24 à 32 s de cette course (2 fils, graine 3) : avant, au mieux 0,292 s plus tôt ; avec
  l'option, l'onde tirée en arrière à 26,06 s **rejoint la course 5,508 s plus tôt** de l'autre côté de la porte
  (`tests/test_tas_mind.cpp`, « a receptor passed is lit turned back », sur cette course :
  `tests/data/tas_v22/sylvanox_01/ANY_PERCENT_receptor_wait.cprz`) ;
* mais cette avance **ne s'est pas convertie** : la suite de la meilleure course la perd aux plateformes o186 à o188 de
  la même zone (rencontrées 5 s plus tôt dans leur cycle) ; une branche engagée sur l'avance (jusqu'à 29,0 s, x 4781)
  n'a pas fini la section 3 en 9 min ; la section 3 cherchée depuis CP2 avec l'avance pour guide : 1:25.075 en 12 min
  (−0,49 s, pas le gain du récepteur) ; un entraînement de 24 min (tours de 3 min, graine 61) : 1:25.250 avec l'option,
  1:23.858 sans (le front n'avait pas atteint la section 3 ; l'écart vient d'une branche des sections 3 et 4). Une autre
  recherche, partie d'un autre état au CP2, a tiré à 24,775 s et gagné 3,1 s dans la section 3 : le gain existe, il
  demande de chercher les plateformes après le tir plus tôt — pas seulement de trouver le tir ;
* deux paires d'entraînements de 20 min (tours de 3 min, 1 fil, depuis cette course, graines 71 et 72, les deux bras
  ensemble) : 1:25.400 avec l'option contre 1:25.375 sans, 1:25.308 contre 1:25.283 — rien (l'écart entre deux
  entraînements pareils va jusqu'à 4,4 s selon que l'onde est tirée tout de suite ou non : 1:25.458 et 1:21.092). Dans
  aucun des quatre les trajectoires n'ont travaillé devant le récepteur (leur meilleure avance : 0,158 s) : les fenêtres
  sont restées sur les sections 1 et 2. L'option reste éteinte. Depuis 2.118, [les attentes devant un mécanisme](#les-attentes-devant-un-mécanisme-2118)
  repèrent cette attente, tirent l'onde au plus tôt (vers l'avant) et donnent un tour à la section 3, puis une branche à son arrivée en avance.

**Le même monde pour rejoindre la course (2.116).** Un retour sur la meilleure course comparait la place, la vitesse,
l'état de Nova, ses sauts et son énergie — pas le monde : devant la porte o171, une variation « rejoignait la course
6,067 s plus tôt » à l'instant où la meilleure course s'y tenait, mais porte ouverte ; sa suite se heurtait à la porte
fermée (un faux retour : des essais perdus, une fausse avance pour une branche ou pour la mémoire). Le retour demande
maintenant aussi ce que le monde a fait (`Progress::milestones` : portes, leviers, récepteurs, arènes, barrières).

### Jamais à travers un mur

Chaque course gardée (meilleure course ou branche) passe d'abord par `Sim::clipAt` : rejouée image
par image, la boîte de Nova vivante ne doit **jamais** recouvrir un solide. Sinon elle est refusée
(pensée « course refusée : Nova passe à travers un solide à t s ») et rien n'est écrit. C'est ce
contrôle qui a trouvé le défaut corrigé en simulation 21 : un pouvoir lancé pendant une glissade sous
un plafond bas remettait Nova debout dans le plafond, et elle le traversait.

### Mesure (`sylvanox_01` ANY%)

À 7,908 s, la meilleure course (1:23.900) franchit une tour d'un saut simple et perd sa vitesse sur
le bord ; les trajectoires trouvent un **double saut** (saut aussitôt tenu 13 images, second saut
32 images plus tard tenu 44 images) qui passe sans rien perdre : **1,233 s d'avance**, encore
1,225 s au CP1. La suite ne se rejouant plus, une branche est partie de là et a fini en 1:16.850 ;
mais cette course contenait le défaut du pouvoir sous un plafond (49,567 à 49,975 s) : refusée, elle
ne compte pas. L'entraînement reprend en simulation 21, avec le refus de toute traversée.

## Le réseau de neurones

Un petit réseau de neurones, écrit dans `cosmic_tas` (aucune bibliothèque, aucun service, rien
d'envoyé), qui **estime le temps qui reste jusqu'à l'arrivée** depuis un état du jeu. Il ne fait
que **guider** la recherche : l'ordre du faisceau et les essais donnés à chaque état. Chaque course
gardée ou publiée reste **vérifiée par la lecture normale des replays** : le réseau peut faire
chercher ailleurs, jamais rendre une course plus rapide qu'elle ne l'est. Rien de la simulation :
ni `kSimulationVersion`, ni les empreintes. Derrière une option (`--value`), et mesuré (ci-dessous).

**Ce qu'il est** (`tools/tas/Value.h`) : un perceptron de 76 entrées, deux couches cachées de 96
unités (ReLU), une sortie : 16 801 poids en float32. Ses entrées sont mises à la même échelle (moyenne
et écart type des situations sur lesquelles il a été fait), sa sortie en secondes ; il est **refait**
(échelles reprises, 20 passes au moins) quand ses situations ont quadruplé depuis. Ses premiers poids
viennent d'une graine (splitmix64) : la même graine, les mêmes données et les mêmes lots donnent le
même réseau, bit pour bit (les mêmes additions dans le même ordre à l'entraînement et à l'estimation,
sans contraction en FMA). Adam par lots de 128, une perte de Huber (une étiquette fausse — une fin
seulement estimée — pèse moins qu'au carré) **asymétrique** : une estimation trop haute coûte trois fois
plus qu'une trop basse, le réseau vise le **quartile bas** des étiquettes (le temps des bonnes courses
depuis un état, pas la moyenne de toutes celles qui y sont passées).

**Ce qu'il voit d'un état** (`tools/tas/Features.h`, 76 nombres, quelques microsecondes, déterministe,
sans rien écrire dans le monde) :

* où en est Nova : sa progression le long de la route (`Course::measure`), dans sa section, jusqu'au
  prochain repère et jusqu'à la sortie (en distance du niveau et en décalage), le repère, le chrono ;
* son corps : sa vitesse, au sol ou contre un mur, le dash, la glissade, l'échelle ou l'eau, les sauts
  en l'air qui restent, son énergie, sa santé, le sens où elle regarde ;
* ses pouvoirs : combien, combien de prêts, chacun rangé (par son nom) dans une de 8 cases ;
* le monde : jalons, boss, ennemis que les arènes demandent encore, arène en combat (portes fermées),
  pouvoir proposé ;
* 12 rayons (tous les 30°, 240 px) jusqu'aux solides autour d'elle (les plateformes à sens unique pour
  les rayons qui descendent) ;
* les 3 ennemis les plus proches (décalage, santé) et combien sont près ; les 2 plateformes mobiles les
  plus proches (décalage et vitesse : leur phase vue de Nova).

`kFeatureVersion` change quand cette liste change : un réseau et des données d'une autre version
sont laissés de côté.

**D'où il apprend** (`tools/tas/ValueData.h`) : des **situations** — les entrées d'un état, et le
temps que le chrono a encore couru de là jusqu'à l'arrivée sur une course qui y est arrivée :

* chaque course **vérifiée** (la course de départ, chaque course plus rapide écrite, chaque course
  d'une branche) : tous ses états, toutes les 8 images ;
* les **arrivées au bout d'une section** (`SearchOptions::onArrival`) et les meilleures manières de
  passer la dernière section d'une fenêtre (`onWindowEnd`), étiquetées par la fin qu'elles donnent :
  **mesurée** quand l'arrivée rejoint la meilleure course jusqu'à la sortie (poids 1), **estimée**
  sinon (poids 0,3) ; leurs états à partir de 0,5 s avant l'endroit où elles quittent la meilleure
  course (avant, ce sont les siens).

Les situations sont gardées dans un **réservoir** de 65 536 au plus par niveau et par catégorie (une
nouvelle y entre avec une probabilité qui ne descend jamais sous 20 % : les courses récentes, plus
rapides, continuent d'entrer). Une course sur huit (par l'empreinte de ses entrées) est **mise à
part** : jamais apprise, elle mesure l'erreur.

**Ses fichiers** : `<dossier utilisateur>/tas/value/<niveau>.<CATÉGORIE>.cvnet` (le réseau et sa
dernière erreur, 68 Ko) et `.cvdata` (ses situations, 316 octets chacune : 21 Mo au plus), à côté de la
mémoire du TAS. Chacun dit l'empreinte du niveau, la simulation et la version des entrées avec
lesquelles il a été fait : d'une autre version, il est laissé de côté et remplacé.

**Comment il apprend** (`tools/tas/ValueTrain.h`) : avec `--value` ou `--value-learn`, un fil à part,
à la **priorité la plus basse** (il ne prend que ce que la recherche laisse), rejoue les courses qu'on
lui donne dans son propre monde, en tire les situations, s'entraîne 3 passes toutes les 2 000
situations nouvelles (20 quand il est refait ; 45 s au plus), mesure son erreur sur les courses mises à part, publie le
réseau à la recherche et l'enregistre toutes les 2 minutes et à l'arrêt. Hors recherche :
`cosmic_tas <niveau> <catégorie> --train-value`. L'erreur (moyenne et 90e centile, en ms) et le
nombre de situations vont dans le fichier de progression (`value` : `samples`, `maeMs`, `p90Ms`,
`trainedAt`), et une ligne de l'onglet **IA** les dit (« Réseau : 11 599 situations apprises · erreur
±0,33 s ») dès que la paire a un réseau.

**Comment la recherche s'en sert** (`tools/tas/ValueGuide.h`, `--value`) :

* chaque état mesuré par la recherche reçoit `Progress::value`, le temps que le réseau attend jusqu'à
  l'arrivée, **jamais sous la borne admissible** jusqu'à la sortie (`TimeBound`, « Séparation et
  évaluation ») ;
* **l'ordre** : les candidats d'une génération, classés par la mesure de la course, sont reclassés :
  deux places sur trois par la fin attendue (chrono + valeur, la plus tôt d'abord), une sur trois dans
  l'ordre de la mesure (la part de l'exploration) ; la première reste la meilleure de la mesure. Le
  faisceau garde autant d'états qu'avant, choisis de la même façon (un par endroit et situation,
  quelques-uns au hasard) ;
* **les essais** : chaque état du faisceau garde au moins la moitié de ses coups ; l'autre moitié va,
  par rang, aux états dont la fin attendue est la plus tôt (le total ne change pas) ;
* **jamais d'élagage par le réseau** : seules les bornes admissibles élaguent (séparation et
  évaluation). Avec un réseau qui n'apprend pas (`--no-value-learn`), la recherche reste
  déterministe pour une graine et un nombre d'essayeurs ; s'il apprend pendant qu'elle cherche, non.

**Ses limites** : il n'apprend que ce que les courses lui montrent, presque toutes proches de la
meilleure course : loin d'elle (une autre route), il devine. Une étiquette dit le temps qu'**une**
course a mis depuis là, pas le meilleur temps possible (un état d'une course lente est noté lent).
Ses entrées ne voient ni les projectiles, ni les portes au-delà de 240 px, ni l'état exact d'une
plateforme qui s'effondre. Un réseau par niveau et par catégorie : il ne sert pas d'un niveau à
l'autre. Pas encore de « priors » sur les coups (quel coup essayer d'abord) : seulement la valeur.

### Mesure du réseau (`sylvanox_01` ANY%)

Le 3 décembre 2026, depuis la révision 26 de l'entraînement (1:11.258), sur une machine de 4 cœurs
qu'un autre entraînement occupait en même temps (charge de 4 à 7).

**Ses situations** : un entraînement de 25 minutes (1 essayeur, `--value-learn` : la recherche n'est
pas guidée, elle a trouvé 1:11.250 puis 1:11.233 à la section 5) a donné **11 599 situations** de
108 courses : 3,7 Mo de données, 68 Ko de réseau. Pendant la recherche, l'apprenti s'est entraîné 16
fois (0,2 à 1 s chaque fois, au fil le plus bas ; c'était avant le quartile bas et le réseau refait) ;
son erreur sur les courses mises à part :

| situations | 1 644 | 2 403 | 3 678 | 5 259 | 7 828 | 10 009 |
|---|---|---|---|---|---|---|
| erreur moyenne (90e centile) | 6,96 s (9,63) | 1,33 s (2,61) | 0,67 s (1,42) | 0,36 s (0,70) | 0,42 s (0,96) | 0,42 s (0,90) |

**Son erreur** (hors recherche, `--train-value --value-refit`, 40 passes en une dizaine de secondes ;
moyenne / 90e centile, en ms ; trois courses jamais apprises : la course livrée 1:12.908, une branche
1:12.583 et une course lente 1:23.758) :

| réseau | courses mises à part | livrée 1:12.908 | branche 1:12.583 | lente 1:23.758 |
|---|---|---|---|---|
| les 11 599 situations, quantile 0,5 | 354 / 743 | 1 570 / 2 241 | 1 299 / 2 085 | 7 837 / 12 404 |
| les mêmes, quantile 0,25 (**gardé**) | **333 / 715** | 1 398 / 2 116 | 1 162 / 1 876 | 7 588 / 12 324 |
| + 41 courses entières plus anciennes, quantile 0,5 | 2 661 / 8 530 | 2 133 / 7 203 | 2 350 / 7 607 | 2 508 / 4 955 |
| + les mêmes 41 courses, quantile 0,25 | 1 758 / 5 438 | 1 421 / 4 301 | 1 529 / 4 688 | 2 817 / 7 042 |

(Les courses mises à part des deux dernières lignes ne sont pas les mêmes : celles des 41 courses s'y
ajoutent.) Sur les trois courses jamais apprises, l'erreur est surtout un **biais** : le réseau attend
moins (−0,6 à −7,6 s) que ces courses, plus lentes que les siennes, n'ont mis — ce qu'il doit faire
s'il estime le temps des bonnes courses. Ajouter de vieilles courses lentes le rend meilleur sur la
course lente et pire partout ailleurs : il apprend du temps qu'**une** course a mis, pas du meilleur.

**Contre une simple table** : sur les mêmes 1 480 situations mises à part, une table qui donne, pour
chacun de 200 morceaux de la route, la fin médiane des situations apprises (moins le chrono) se trompe
de 257 ms en moyenne (90e centile 1 133 ms) ; le réseau, de 333 ms (715 ms). Une constante : 17,7 s.
Le réseau ne fait donc **pas mieux qu'une table en moyenne** ; il se trompe moins souvent de beaucoup.

**Son coût** : 6,9 µs par état estimé seul, 14 à 17 µs pendant la recherche sur la machine chargée
(un pas de simulation : 20 à 30 µs) ; la recherche guidée a simulé 4,6 % d'essais de moins dans le
même temps (graine 1 ci-dessous).

**A/B** (`--seed-replay` de la révision 26, `--until-stopped --round 3`, 2 essayeurs de chaque côté,
lancés ensemble, la même graine, le même temps ; A sans réseau, B `--value --no-value-learn` avec le
réseau gardé ci-dessus, gelé) :

| graine, durée | A (sans) | B (`--value`) |
|---|---|---|
| 1, 15 min (sections 1 à 4) | 1:11.250 (1 239 873 essais) | 1:11.250 (1 183 372 essais) |
| 2, 30 min (toutes les sections) | **1:11.100** | 1:11.200 |

Avec la graine 2, A a gagné 92 ms à la section 6 (une arène) que B n'a pas trouvés, puis chacun a gagné
à la section 7 (A 34 ms, B 42 ms), en plus des affinages habituels (8 ms chacun). **Aucun gain
mesuré** : sur deux essais, le réseau n'a rien trouvé de plus, et une fois moins. Deux essais ne
suffisent pas à dire qu'il nuit (le hasard d'une passe pèse plus), mais rien ne justifie de
l'activer par défaut : `--value` reste une option. Les pistes pour la suite : lui donner en entrée la
fin que la meilleure course connue a depuis le même endroit de la route (la table ci-dessus, dont il
n'apprendrait que l'écart), des situations plus loin de la meilleure course (les branches perdues
des faisceaux), et des « priors » sur les coups.

## La carte du TAS (2.104)

ADMINISTRATION › TAS, une paire ouverte : ses onglets sont **Courbe** (la courbe d'entraînement,
ci-dessous), **Carte**, **un onglet par section** (DÉPART → CP1, CP1 → CP2 … CPn → ARRIVÉE, avec
sous son nom ce que la meilleure course y gagne — vert — ou y perd — rouge — sur la course de
départ de la session) et **IA** (ses pensées, ses essayeurs, sa mémoire). Les versions plus
anciennes du niveau ne sont plus montrées (leurs courbes restent sur l'ordinateur). La carte et
les sections prennent toute la page, la ligne de la paire gardée en haut (ses actions : Arrêter,
Publier…). Écran : `ui/screens/AdminTasMap.cpp`.

**Carte.** Le **vrai niveau**, dessiné par le moteur du jeu lui-même (`GameRenderer`, son terrain
cuit en quelques images, la partie montrée d'abord), réduit dans la vue :

* zoom à la molette, aux boutons − / +, aux touches + et −, aux gâchettes ou au stick droit ;
  déplacement en glissant, aux flèches, au stick gauche ; « Tout le niveau » (Y), « Suivre les
  essayeurs » (la vue sur ce qu'ils jouent) ;
* la **meilleure course** (or) et la **course de départ** (tirets) : leurs trajets, Nova toutes les
  4 images, depuis le fichier des trajets que `cosmic_tas` écrit quand la meilleure course change
  (`X.progress.runs.json`, `TasRuns`) ;
* les **points d'accroche** des trajectoires (vert : la meilleure variation rejoint la course plus
  tôt ; gris : non) avec le **vrai trajet** de leur meilleure variation ; « Tests utiles
  seulement » (par défaut) ne garde que ceux qui rejoignent la meilleure course actuelle plus tôt ;
  une bulle sur chacun (l'instant, le lieu, les variations essayées, la meilleure, le gain) ;
* les **essais en cours** : ce que joue chaque essayeur des trajectoires (ou d'un conseil) en ce
  moment, son trajet réel, quelques fois par seconde ;
* les **apprentissages** : où chaque configuration de la mémoire a été apprise dans ce niveau ;
* les **conseils** envoyés (leur cadre, où ils en sont) ; les bords des sections et leur nom ;
* dessous, le **niveau entier** : la partie montrée, les sections numérotées, l'activité (un trait
  par point d'accroche), les essayeurs ; un clic y va. À droite : les essayeurs (stratégie,
  sections, lieu, variation jouée, essais), les dernières pensées, les apprentissages, les conseils.

**Les onglets des sections (2.106).** Sous le nom de chaque section, son **temps sur la meilleure
course** (vert : plus rapide que sur la course de départ ; rouge : plus lent ; « — » quand il n'est pas
connu, jamais un 0 inventé). Un badge bleu qui pulse compte les **essayeurs qui y essaient en ce
moment** (leur essai en direct, placé par son instant sur la meilleure course ; sinon les sections
qu'ils cherchent) ; un badge vert (« −0,12 s ») dit qu'**une amélioration y a été trouvée** depuis la
dernière fois que l'onglet a été regardé, jusqu'à ce qu'il le soit.

**Meilleure course (2.106).** Un onglet de plus : la meilleure course que l'entraînement a trouvée (sa
course vérifiée ; avant elle, sa course jusqu'où elle va, ses sections faites), **en direct** (relue
quand l'entraînement en écrit une plus rapide), **jouée par le jeu** (Lecture / Pause, image par image,
×0,25 / ×0,5 / ×1, un clic sur la chronologie y va), contre **le TAS que le niveau montre aujourd'hui**
(le livré ou celui publié en ligne) : l'en-tête dit l'écart total (« 1:12.908 · −0,017 s vs TAS actuel
1:12.925 », ou « Rien de plus rapide … pour l'instant ») ; chaque endroit où elle gagne ou perd est
**entouré** avec son écart (vert « −0,025 s », rouge « +0,010 s ») sur la vraie carte, sur la chronologie
et par section (DÉPART → CP1 …). Les écarts viennent de la courbe d'écart des deux replays
(`game/ghost/ReplayGap.h` : leurs trajectoires enregistrées le long du parcours, exactes aux points de
passage), découpée en tronçons où l'écart va dans le même sens de 0,010 s au moins ; un clic sur un
cercle va à ce moment du replay. Les conseils y sont aussi : leurs cadres sur la carte, leurs passages
sur la chronologie ; un cercle dans le cadre d'un conseil dont la course a été gardée est le sien
(« conseil n°2 · −0,025 s ») et un clic l'ouvre (ses mots, où il en est). `ui/screens/AdminTasBest.cpp`.

**Le meilleur potentiel en calcul (2.109).** « Ce n'est pas censé être le record TAS actuel, c'est le
meilleur potentiel qui est en train d'être calculé par les calculateurs. » Depuis 2.109 l'onglet montre
d'abord **la candidate en tête** de l'entraînement : la course que les essayeurs calculent qui donne
l'arrivée la plus tôt, **même partielle et pas encore vérifiée**.

* **Ce qu'est une candidate** (outil, `tools/tas/main.cpp`) : une arrivée au bout d'une section
  (classée par la recherche, `SearchOptions::onArrival` : ses entrées depuis le chargement, son chrono
  là, sa fin **estimée** — son chrono plus le reste de la meilleure course depuis là, comme le
  classement de la recherche) ; une avance des trajectoires ou d'un conseil (`onLead`) ; ou une course
  entière vérifiée (son temps). La meilleure course de départ (vérifiée) est la première. Une autre la
  remplace si elle finit plus tôt, ou à la même fin vérifiée, ou si elle prolonge la même ligne
  (mêmes entrées, plus loin, pas plus tard) ; une estimation plus lente que la meilleure course n'est
  jamais une candidate.
* **Ce que l'outil écrit** : son replay (ses entrées, sa trajectoire enregistrée toutes les 4 images,
  jusqu'où elle va) à côté du fichier d'avancement, `X.progress.candidate.cprz` (écrit entier puis
  renommé), quand elle change ; dans le fichier d'avancement, `candidate` (numéro `seq`, sections
  faites, chrono, fin estimée, avance sur la meilleure course, vérifiée ou non, ce qui l'a trouvée,
  quand, son chrono à chaque point de passage) et `sectionBests` (le meilleur temps de chaque section
  dans cet entraînement, depuis le début de la section jusqu'à sa fin, quel que soit le chemin : ce
  qui l'a trouvé, à quel tour). Le jeu efface la candidate d'un entraînement précédent au lancement
  du suivant.
* **Ce que l'onglet montre** : l'en-tête « Candidate en tête : CP4 à 0:35,883 · fin estimée 1:11.620
  (−1,288 s vs TAS actuel 1:12.908) » (ou « 1:12.583, course entière (−0,325 s …) » une fois
  vérifiée), puis « candidate en cours — pas encore vérifiée jusqu'à l'arrivée · trouvée par
  faisceau (29/11 · 15:54) · en direct » ; relue dès que son numéro change (au plus toutes les 2 s). Son replay
  joue jusqu'où elle va ; ses gains et pertes contre le TAS actuel sont entourés sur la carte, la
  chronologie et par section (la courbe d'écart d'une course qui n'est pas finie : estimée le long du
  parcours, exacte aux points de passage). Entraînement arrêté : sa dernière candidate (fichiers
  gardés sur l'ordinateur), avec sa date (« entraînement arrêté, dernière candidate du 29/11 ·
  14:02 »). Avant toute candidate : la meilleure course vérifiée de cet ordinateur, dite comme telle
  (« Pas encore de candidate · meilleure course vérifiée ici : … »).
* **Le potentiel** : « Potentiel (meilleures sections) : 1:11.412 », la **somme** du meilleur temps de
  chaque section dans cet entraînement ; son infobulle (souris, clavier, manette) donne chaque section,
  son temps, ce qui l'a trouvé et à quel tour, et rappelle que **ce n'est pas une seule course** (les
  meilleures sections ne s'enchaînent pas forcément). Tant qu'une section n'a pas de temps : « Potentiel :
  4 sections sur 7 mesurées ». Mesuré sur sylvanox_01 (3 essayeurs, depuis 1:12.908) : au bout de
  20 s, une arrivée au CP1 à 9,083 s, fin estimée 1:12.483 (0,425 s d'avance, faisceau) ; potentiel
  1:12.233, puis 1:12.192 au 4e tour (7 min 20 s). Aucune course entière plus rapide vérifiée dans ce
  temps : la candidate reste dite « pas encore vérifiée ».

## Les essayeurs en direct (2.109)

« Pouvoir modifier les cœurs en live, genre ajouter/supprimer des essayeurs, ne doit pas poser de
problèmes. » Pendant un entraînement, « Essayeurs − / + » (la barre de réglages de la page TAS et le
panneau « EN DIRECT » de la carte, au clavier, à la manette et à la souris) change le nombre
d'essayeurs **sans relancer l'entraînement** : de 1 à tous les cœurs de l'ordinateur sauf un (le
jeu), le panneau dit « 3 → 4 » tant que l'entraînement ne les a pas pris et « sur 4 cœurs (1 pour le
jeu) ».

* Le choix est gardé (`settings.json`, `threadsPerJob`) pour les entraînements suivants.
* Il passe par le fichier de conseils de l'entraînement : une **commande** `threads` (jamais comptée
  parmi les conseils, appliquée une seule fois par numéro). L'outil arrête le tour en cours comme un
  conseil `focus` : ce que ce tour a trouvé est gardé (ses courses vérifiées, sa candidate, les
  meilleures sections), le suivant tourne sur le nouveau nombre d'essayeurs (le directeur répartit
  ses stratégies sur eux, les nouveaux partent du front ; leurs compteurs gardés, les nouveaux à 0 ;
  pensée « Essayeurs : 2 → 4, dès ce tour »). Le tour coupé n'est pas compté comme cherché : le front
  reste sur sa section. Retirer un essayeur ne coupe donc jamais un essai au milieu de sa
  vérification ; aucune course n'est perdue. Mesuré sur sylvanox_01 (tours de 2 min, depuis
  1:12.908) : 3 → 2 puis 2 → 3 essayeurs pris en 2 s chacun, le front resté sur la section 1. La simulation n'en dépend pas (les
  essayeurs ne font que chercher des entrées ; chaque course est vérifiée par la lecture normale).
* L'IA du TAS désactivée (pas de fichier de conseils) : le nombre changera au prochain entraînement
  (dit).
* Testé par `tests/test_tas_training.cpp` (« the essayeurs changed live… ») : un vrai `cosmic_tas`
  lancé comme le jeu le lance, 1 → 3 → 1 essayeurs pendant qu'il tourne, sa meilleure course jamais
  plus lente, son fichier d'avancement cohérent (autant d'essayeurs listés que de cœurs), arrêté
  proprement, sa candidate écrite.

## Les deux phases d'un entraînement, à l'écran (2.112.1)

« On ne comprend jamais ce qui se passe : pourquoi je vois des 8 partout, les essais montent mais dans chaque
section je vois 0 essai sur tous les essayeurs, je vois aucune flèche, rien. » Un entraînement sans course
commence par une **première phase** : des tours sur tout le niveau où le **faisceau** cherche une première
course complète, section par section ; puis, dès qu'une course est vérifiée, la **deuxième phase** : les tours
l'améliorent une section à la fois (le front, une autre section à côté : « Le partage des essayeurs »). Avant
2.112.1, rien de la première phase n'arrivait aux écrans :

* seuls les bras du portefeuille (trajectoires, exploration…) créditaient leurs essais à un essayeur : le
  faisceau, qui fait toute la première phase, n'en créditait aucun (« 0 essai » partout, le total montant) ;
* seules les trajectoires et les conseils disaient ce qu'ils jouent en direct : aucune flèche du faisceau ;
* la fenêtre d'un essayeur du faisceau était tout le niveau : son badge sur **chaque** section, « En ce
  moment » aussi ;
* une section que le faisceau avait cherchée restait « Pas encore essayée », sa progression « 0 % ».

Depuis 2.112.1 (`SearchOptions::firstWorker`, `Director::stage`, `Director::live`) :

* chaque fil du faisceau est un essayeur : ses essais lui sont comptés (ceux des sections, des raccords, des
  attentes de phase, de l'assemblage, de l'affinage), et **la somme des essayeurs est le total** ; la
  section cherchée à côté du front a les siens (les derniers essayeurs) ;
* quand le faisceau passe à une section, ses essayeurs y sont (« faisceau », cette section seule) : le badge
  d'une section et « En ce moment » comptent les essayeurs **qui y sont maintenant** — un essayeur sur tout le
  niveau qui ne dit pas où il est (l'affinage d'une course entière) n'est compté sur aucune ;
* chaque essayeur du faisceau dit ce qu'il joue, quelques fois par seconde (toutes les 0,12 s au plus) : le
  coup qu'il essaie et le chemin de Nova depuis les derniers coups de son état (40 points au plus, un toutes
  les 4 images) — les flèches de la carte et des sections, son saut ou son pouvoir dans sa ligne ;
* les essais de chaque section sont comptés (`sectionTries` dans le fichier de progression) : une section
  cherchée n'est plus « pas encore essayée » ; sa carte « Progression de la section » dit « 12 345 essais
  dans cette section » (et « points d'accroche : après la première course » tant qu'il n'y en a pas) ;
* une ligne sous les onglets de la paire dit la phase : « Phase 1 · première course complète : le faisceau
  cherche section par section (section 3/7) », puis « Phase 2 · amélioration de la meilleure course : sections
  4 et 6 » ; l'« À propos » (« Le principe ») l'explique en un paragraphe.

Mesuré (`sylvanox_01` ANY%, de rien, 2 essayeurs, 45 s) : les deux essayeurs « faisceau » sur la section 2
avec 35 700 et 34 932 essais (le total : 70 632), chacun en direct (sa flèche de 32 et 40 points), les
sections 1 et 2 avec 38 390 et 32 242 essais (« En cours d'exploration »), les autres « Pas encore essayée ».
Testé par `tests/test_tas_map.cpp` (« during the first phase the beam's essayeurs are counted, shown live,
in the section they search ») : une recherche de 8 s sur `sylvanox_01`, chaque essayeur crédité, au moins un
essai en direct avec son chemin, les badges sur la seule section cherchée, ses essais comptés, la phase dite.

## La simulation 22 en partant de rien : le diagnostic (2.116)

Depuis la simulation 22, un entraînement sans course de cette version part de rien. Quatre entraînements lancés
comme le jeu les lance (`--until-stopped --portfolio --director --memory … --save-partial …`, 2 essayeurs, tours de
3 min pour en voir plus, sans graine de course), deux à la fois sur une machine de 4 cœurs déjà chargée (charge de
7 à 18 : un pas coûte 30 à 90 µs au lieu de 15 à 30) :

| Niveau (genre) | 15 à 20 min de rien | Où il bloque |
|---|---|---|
| `sylvanox_01` (le premier) | **1:18.942** au 3ᵉ tour (11,6 min), puis 1:18.867 par l'affinage | — |
| `confins_01` (un boss : Pyrrhax, 760 PV, huit phases, une seule vie) | aucune course | le boss : sa progression ne monte presque pas |
| `sylvanox_03` (vertical, plateformes mobiles) | aucune course | section 3 : une arène de 12 ennemis |
| `pyralis_04` (plateformes mobiles, lave) | aucune course | section 2 : « Tir chargé sur le récepteur, puis courez » |

Ce qui a été trouvé, et corrigé (chaque fois avec son test) :

* **La table de transposition pendant l'intro** (« La table de transposition ») : 14 recommencements du faisceau à
  chaque départ du niveau.
* **La durée des tours** (« Entraînement depuis ADMINISTRATION ») : une première section trop dure ne recevait jamais
  plus de temps ; la durée doublée restait après la première course.
* **Rien de la première phase à l'écran** (« Les deux phases d'un entraînement, à l'écran »).
* **Des trajectoires sans endroit, et avant le chrono** (« L'IA du TAS »), **la mémoire écrite par plusieurs fils**
  (« La mémoire »).
* **Le tir chargé.** Les coups du faisceau tenaient une touche 16 images au plus (48 quand il piétine) ; le tir
  chargé demande 0,25 s pour commencer à charger (0,85 s plein) : jamais tiré, le récepteur de `pyralis_04` jamais
  allumé, la porte jamais ouverte. `chargedKeys` : les pouvoirs portés qu'on charge en tenant leur touche (un
  paramètre « chargeTime » ou « chargeMax » : tir chargé, boomerang chargé) ; de temps en temps (à chaque état
  quand le faisceau piétine), un coup plus long tient la touche (la plus petite charge, une charge pleine, un peu
  plus) puis la lâche, vers un côté ou sur place. Mesuré (la section 2 cherchée depuis la fin de la section 1,
  12 min, 1 fil, la même graine, les deux à la fois ; `--no-charge-moves` pour comparer) : **passée en 6 s
  (8 730 essais)**, contre jamais (ni en 12 min, ni dans les 15 min de l'entraînement ci-dessus).
* **Le boss compté phase par phase.** La mesure d'un état comptait un boss par sa santé sur tout le combat : une
  phase de Pyrrhax valait 400 points, une blessure de 1 en valait 0,5 (un pas en avant : 1, un cœur perdu : 30) — le
  faisceau esquivait et ne se battait pas, puis piétinait (faisceau 96, coups de 48 pas). Maintenant chaque phase
  vaut 1 de son seuil au suivant (`Course::bossProgress`) : une blessure vaut environ 4 points. Mesuré
  (`confins_01` de rien, 12 min, 1 fil, la même graine, les deux à la fois ; `--boss-hp` pour comparer) : le boss
  à **6,44** (sa septième phase, 44 %) contre 1,24 (sa deuxième, 24 %). Aucun des deux ne finit en 12 min ; dans un
  entraînement, le tour suivant dure deux fois plus (« La durée des tours »).

Ce qui a été mesuré et **laissé éteint** :

* **Les zones (`--zones`)** : sous la simulation 22 une section se joue pareil quelle que soit l'heure d'arrivée ;
  au lieu du front, le tour cherche la section que le partage juge la plus rentable (gain par minute, écart au
  plancher, la moins cherchée), une autre à côté. Mesuré (depuis la course 1:18.867, tours de 3 min, 30 min, 2
  essayeurs chacun, graine 31, les deux à la fois) : le front **1:17.200** (−1,667 s, dont −1,442 s par une branche
  engagée sur une avance de la section 4), les zones 1:18.775 (−0,092 s ; elles sont restées sur le boss et la
  dernière section, au plus grand écart au plancher : il ignore les combats). Le front reste la règle. Mesuré sans l'assemblage des meilleures sections (ci-dessous), arrivé ensuite : deux sections améliorées dans le même tour ne se combinaient pas encore ; à remesurer avec lui.
* **L'affinage de la première course (`--first-refine <s>`)** : la première course trouvée est affinée jusqu'à la
  fin de son tour (sur `sylvanox_01` : 9 min, −75 ms). Les tours suivants n'ont pas fait mieux au même rythme
  (le front ci-dessus : −84 ms en 15 min, puis la branche) : rien ne justifie de couper l'affinage ; l'option reste
  pour la mesure.
* **Une section de la première phase qui prend le reste du tour (`--whole-round-sections`)** : sans course, une
  section reçoit au plus trois parts du tour ; coupée là, le tour finit et le suivant la reprend depuis son début
  (l'arène de 12 de `sylvanox_03` laissée à 2 ennemis, puis recommencée). Avec l'option, elle peut prendre le reste du
  tour (la suivante ne peut pas être cherchée avant elle). Mesuré (`sylvanox_03` de rien, tours de 3 min, 24 min,
  2 essayeurs, graine 51, les deux à la fois) : première course à **10,8 min** (1:48.033) contre 13,8 min
  (1:44.008) ; au bout des 24 min, 1:48.025 contre **1:43.992**. Graine 52 (la machine au repos) : première course à
  **4,8 min** (1:39.867) contre 14,5 min (1:31.975) ; au bout des 24 min, 1:38.825 contre **1:31.975**. Sur les deux
  graines, la première course bien plus tôt mais 4 à 7 s plus lente au bout des 24 min : laissé éteint.
* **Ce qui reste** : l'arène de 12 ennemis de `sylvanox_03` est lente (la première course en 10 à 15 min avec ces corrections) ; un boss de
  huit phases ne finit pas en 12 min (6,44 phases sur 8) ; la mémoire des configurations et le réseau de neurones n'ont pas été remesurés
  sous la simulation 22 cette nuit.

**Section.** Le temps de la section sur la meilleure course et sur la course de départ, le gain ou
la perte, et la **progression** : les points d'accroche cherchés sur la meilleure course actuelle
parmi ceux qu'elle a (le **recensement** de l'outil). Sa carte (les points cherchés pleins et
colorés par résultat, les autres creux, les trajets essayés, les trois meilleurs nommés, la course
de départ en tirets), ses points d'accroche dans le temps (hauteur : variations ; couleur :
résultat), ses meilleurs essais (un clic les centre) et les essayeurs qui la cherchent. Quand la
course de départ y passait plus vite, une **Piste** propose le raccord : l'assemblage de
`cosmic_tas` (section par section, la plus rapide des manières, « Raccord après la section … »)
avec la course de départ pour guide.

**Ce que l'outil exporte** (`tools/tas/Map.h`, fichier de progression, borné) :

* `anchors` : 64 points d'accroche au plus (ceux de la meilleure course actuelle d'abord, les plus
  grandes avances, puis d'anciens qui rejoignaient leur course plus tôt) : instant, image, pieds,
  section, variations, meilleure variation (`TasManeuver`, formulée par le jeu en français ou en
  anglais), avance en images, image de jonction, gain d'une course entière, et le trajet de sa
  meilleure variation (48 points au plus, toutes les 4 images ou plus) ;
* `spots` : le **recensement** de la meilleure course (400 au plus) : chaque endroit où les
  trajectoires cherchent, trouvé sur toute la course comme l'optimiseur les trouve
  (`trajectoryPlaces`), cherché ou non : un endroit est cherché quand un point d'accroche a la même
  **clé** sur cette course (ses images jusqu'à sa portée : `trajectoryKeyAt`) ; `sectionSpots` : par
  section, trouvés et cherchés ;
* chaque essayeur en direct (`workers[].live`, son trajet échantillonné), les entrées de la mémoire
  apprises dans ce niveau avec leur lieu (`memoryHere`), les temps intermédiaires de la course de
  départ (`seedSplits`), l'état des conseils (`advice`) ;
* le recensement et le fichier des trajets sont faits par un fil à part (une étude de chaque
  nouvelle meilleure course) ; le jeu lit les deux fichiers sur un fil, jamais sur le sien.

Rien de cela ne change la simulation : ni `kSimulationVersion`, ni les empreintes.

## Conseiller l'IA (2.104)

« Encadrer une zone pour conseiller l'IA » (E, ou X à la manette) : un cadre tracé à la souris sur
la carte (ou sur celle d'une section), ou un rectangle déplacé aux flèches / au stick gauche,
dimensionné avec Maj / le stick droit, validé par Entrée / A. Une bulle s'ouvre : on y écrit ce que
l'IA doit essayer, en **français ou en anglais**. L'IA du TAS **n'est pas un modèle de langage** :
`tasParseAdvice` (`game/tas/TasAdvice.cpp`) reconnaît le vocabulaire du TAS — saut / jump, double
saut / double jump, sans saut, maintenu longtemps / held long, pas longtemps, court / short,
premier / first, deuxième / second, « 12 images » / « 12 frames », glissade / slide, plus tôt /
earlier, plus tard / later, les pouvoirs (leur nom français, anglais, leur identifiant), raccord /
splice — et montre ce qu'elle a compris en **étiquettes** qu'un clic corrige ; les mots qu'elle ne
comprend pas sont en orange et ne sont pas envoyés. Exemple : « essaie le double saut maintenu
longtemps sur le premier et pas longtemps sur le deuxième » donne : double saut, premier appui long
(30 à 44 images), deuxième court (1 à 8 images), la zone, la section, 1 cœur · 10 min · priorité
haute.

**Un vocabulaire plus large (2.122).** L'IA reste sans modèle de langage : tout ce qui suit est une table
de mots et quelques règles, dans `game/tas/TasAdvice.cpp`, testées phrase par phrase
(`tests/test_tas_advice_words.cpp`).

* **Fautes de frappe** : un mot connu à une lettre près (fausse, manquante, en trop ou deux lettres
  inversées ; deux lettres pour un mot de 8 lettres ou plus) est compris, **jamais** sous 4 lettres et
  **jamais** quand le mot tapé est aussi proche de deux mots de sens différents (« lats » : *last* ou
  *late* ; « sait » : saut ou fait) ni d'un mot courant (« sauf » n'est pas « saut », « cours » pas
  « court »). L'étiquette montre la correction en vert (« « glisade » → glissade ») ; un clic la refuse :
  le mot reste tel quel (en orange s'il n'est pas compris).
* **Formes des mots** : une petite règle de terminaisons françaises et anglaises (sautez, sautant,
  sauté, glissez, glissées, jumped, jumping, slid, dashing, tapped…) ramène un mot à celui de la table.
* **Nombres et durées** : les nombres en lettres (un… vingt, dix-sept, one… twenty), « 12f », « 12 f »,
  « 100 ms », « 0,1 s », « 0.25 s » sont convertis en images (120 Hz, arrondi, borné de 1 à 120 comme
  « N images ») ; « troisième / 3e / third » appui est compris mais dit en orange (deux appuis au plus) ;
  « dernier / last » est le deuxième appui d'un double saut, sinon le premier.
* **Jargon** (seulement là où le sens est sûr) : DJ, 2e saut, deuxième saut, air jump, second jump →
  double saut ; tap, petit saut, short hop, léger, bref → appui court (et un saut) ; full, full hop, à
  fond, max, grand saut, big jump → appui long ; en avance, tôt, early → plus tôt ; en retard, tard, au
  dernier moment, au bord, at the edge, coyote, late → plus tard ; « dash » et les autres pouvoirs par
  leur nom — **seulement ceux que le niveau donne** (au départ, ses stations, ses tablettes) : un autre
  pouvoir est compris mais dit en orange (« « Triple saut » : pas dans ce niveau ») et jamais envoyé.

**Des nuances qui changent vraiment la recherche (2.122).** Le fichier des conseils gagne des champs
facultatifs (`noSlide`, `noDouble`, `noPowers`, `shift`, `keep`, `order`, `during` : un fichier plus ancien
se lit comme avant, et l'outil refuse un conseil dont une valeur sort de ses bornes) ; `adviceVariations`
(`tools/tas/Advice.cpp`) les applique, puis ne garde que les variations qui les respectent
(`adviceAllows`) — c'est ce que joue l'optimiseur des trajectoires (en conseil, il ne joue rien d'autre) :

* **négations** — « pas de glissade », « ne glisse pas », « sans glisser », « no slide » : aucune
  variation ne glisse ; « jamais de double saut », « no double jump » : aucun second appui (un saut
  « quelconque » devient un saut simple) ; « sans dash », « n'utilise pas le dash », « ne fais jamais de
  dash », « don't use the dash », « without the energy wave » : jamais la touche de ce pouvoir ; « ne
  saute pas », « never jump » : sans saut. Deux mots contraires (« glissade, pas de glissade ») : ni
  l'un ni l'autre n'est envoyé, l'étiquette orange le dit ;
* **quantités relatives**, comptées depuis **l'appui de la meilleure course à cet endroit** (lu dans ses
  entrées : `spotManeuver`, sinon son décollage) — « un peu plus tôt / tard », « slightly », « a bit » :
  1 à 4 images ; « beaucoup », « bien », « much », « a lot » : 5 à 20 ; « 3 images plus tôt », « plus tôt
  de 3 images », « earlier by 3 frames », « 100 ms plus tard » : exactement ce nombre ;
* **« garde le même saut »** (« keep the same jump ») : la manœuvre de la meilleure course à cet endroit
  (son appui, sa tenue, son second appui, sa glissade, sa touche de pouvoir) ; seul ce que disent les
  autres mots varie (« garde le même saut, 3 images plus tôt » : une seule variation, la même 3 images
  plus tôt ; « …, sans dash » : la même sans le dash) ;
* **ordre** — « glissade puis double saut », « slide before the double jump » : la glissade avant le
  premier appui ; « dash avant le saut » / « dash puis saut » : la touche avant le premier appui ; « dash
  après le saut » : après ; « double saut puis dash » : après le second appui ; « dash pendant le saut » :
  en l'air, entre le premier appui et la fin de la montée (`order`, `during`). Ce que l'optimiseur ne
  sait pas jouer est dit en orange et **n'est pas envoyé** : une glissade après un saut (elle se fait au
  sol), deux pouvoirs à la suite (une seule touche par variation), « pendant » sans pouvoir.

**L'aide sous les mots en orange.** Sous chaque mot pas compris (tant que la bulle a la place) :
« Voulais-tu dire… » et jusqu'à trois mots compris les plus proches (un clic l'écrit à la place du mot),
et **« Apprendre ce mot »**. Le bouton **« Mots compris »** (en bas de la bulle) ouvre le dictionnaire :
chaque notion par catégorie (le saut, la durée d'un appui, quel appui, le moment, la glissade, les
pouvoirs du niveau, ne pas faire, l'ordre, le raccord, les ennemis d'une arène), ses mots en français et en
anglais et un exemple dans chaque langue ; défilant (molette, barre, focus), clavier, manette et souris,
fermé par Échap / B / « Fermer » ; un clic sur une notion écrit son mot dans le conseil. « Apprendre ce
mot » ouvre la même fenêtre pour choisir ce que veut dire le mot : il est gardé sur cet ordinateur
(`<dossier utilisateur>/tas/advice_words.json`, 64 mots au plus, de 2 à 24 lettres ou chiffres, jamais un
mot déjà connu ; relu borné et vérifié, rien de plus cru), compris dès lors par la bulle, et listé
(« Retirer ») sous « Mots appris ». Les mots envoyés sans être compris sont comptés au même endroit
(24 au plus, les plus fréquents d'abord) et montrés sous « À ajouter ? », chacun avec « Apprendre ».

**Envoyé, il est vraiment testé.** Le jeu écrit les conseils dans un fichier à côté du fichier de
progression (`X.progress.advice.json`, `cosmic_tas --advice`), que l'outil relit toutes les
demi-secondes (`tools/tas/Advice.h`, chaque valeur bornée, rien de plus cru) :

* un conseil de **trajectoire** : le directeur lui donne **un cœur, en premier**, le temps demandé ;
  l'optimiseur des trajectoires n'y cherche que les points d'accroche de la meilleure course **dans
  le cadre**, et seulement les variations que les mots permettent (`adviceVariations` : le moment
  du premier appui — partout, plus tôt ou plus tard que la course —, sa durée, le second appui et
  la sienne, une glissade, un pouvoir prêt là ; 1 500 variations au plus par point) ; une course plus
  rapide passe par **la même vérification** que toutes les autres (lecture normale des replays,
  jamais à travers un mur) avant d'être écrite ;
* un conseil de **raccord** : la course de départ devient un guide de l'assemblage du tour suivant
  (le tour en cours s'arrête pour lui).

Le fichier de progression dit où en est chacun (`advice` : en attente, en test, testé ; variations
jouées sur le total, meilleure avance, course trouvée et son verdict : gardée, refusée, dépassée),
et ses pensées le racontent (« Conseil 1 reçu : 3 points d'accroche dans le cadre, 1 884 variations
à essayer sur un cœur en priorité », « Conseil 1 testé : … »).

## Configurations mémorisées (2.104)

ADMINISTRATION › TAS › **IA** a deux sous-onglets : « Pensées et essayeurs » (l'IA de l'entraînement
en cours) et **« Configurations mémorisées »** : la mémoire du TAS (`<dossier utilisateur>/tas/
memory.json`, relue sur un fil quand elle change), commune à tous les niveaux. « Ce niveau (n) » ou
« Tous les niveaux (n) » (ce niveau d'abord), triées par plus grande avance, plus utilisées, gain
total ou récentes. Chaque ligne : un dessin de la situation (le sol, son trou, sa marche, les sauts
de la manœuvre), son nom (Saut, Double saut, Glissade puis double saut…), la situation et la
manœuvre, son avance.

**Où elle a été apprise.** Depuis la 2.104, l'outil garde avec chaque configuration le niveau et la
catégorie, **la course** où il l'a apprise (son replay, une seule fois par course :
`memory_runs/<empreinte des entrées>.cprz` à côté du fichier de mémoire), l'image du point
d'accroche, l'image de la course rejointe et **les images que la manœuvre a jouées** jusque-là
(`game/tas/TasMemoryFile.h`). La configuration choisie se **rejoue vraiment** : la course gardée, la
manœuvre jouée à son point d'accroche, puis la course rejointe, simulées par le jeu
(`ReplayPlayback`) et dessinées par son moteur, d'un peu avant (0,75 s) à un peu après ;
Lecture / Pause, image par image, ×0,25 / ×0,5 / ×1, Boucle. En dessous, ses entrées (droite ou
gauche, saut, glissade, pouvoir, avec leur durée en images) et l'image montrée ; un clic y va. À
droite : la situation, ce que l'IA y fait, l'avance, les réutilisations, le gain total, l'énergie,
l'empreinte, l'avance d'avant sa dernière amélioration. « Ouvrir dans le lecteur de replays » ouvre
le lecteur du jeu sur cette course, à cet instant. « Oublier… » (confirmé) la retire de la mémoire :
du fichier, et de l'entraînement en cours (un conseil `forget` : il l'oublie avant de réécrire sa
mémoire). Les configurations apprises avant la 2.104 se chargent toujours, sans replay (« Replay non
disponible », avec la raison) : leurs entrées viennent alors de la description de leur manœuvre.

**Sur la vraie carte (2.106).** Le détail d'une configuration montre « **Carte** » (par défaut) ou
« **Replay** ». La carte est le vrai niveau, dessiné par le jeu comme l'onglet Carte, recadré sur son
endroit, avec **le trajet de sa manœuvre** (les pieds de Nova toutes les 4 images, tels que l'outil l'a
jouée) ; zoom à la molette, + / −, gâchettes, déplacement en glissant, flèches, stick ; « Recentrer ».
Les lignes de la liste montrent la même carte en petit (sinon le dessin de la situation). Pourquoi
le replay pouvait manquer : les configurations apprises avant 2.104 n'ont pas gardé leur course ; un
défaut faisait aussi refuser un replay de la bonne version quand l'écran le lisait avant d'avoir
recensé les niveaux de cet ordinateur (« le niveau a changé ») : il attend maintenant ce recensement.
Une configuration sans course (ou sans trajet) **reçoit les siens à sa prochaine utilisation** : quand
un entraînement la rejoue et qu'elle rejoint la course, l'outil garde cette course et le trajet
(`TrajectoryMemory::keepRun`) ; c'est ce que l'écran dit.

**Commentaires et conseils.** Les commentaires restent attachés à la configuration, sur cet
ordinateur (`<dossier utilisateur>/tas/memory_comments.json`). **« On peut aller plus vite ici »**
envoie un vrai conseil (`config`, par le même chemin que ceux de la carte) à l'entraînement en
cours : le directeur lui donne **un cœur pendant 10 minutes** ; l'optimiseur des trajectoires ne
cherche que les points d'accroche de la meilleure course où Nova est **dans cette configuration**,
avec ses variations élargies (`configVariations` : tenues de 50 % à 150 %, appui ±12 images, une
glissade avant, les pouvoirs prêts) ; la mémoire ne la remplace que par une manœuvre qui rejoint
plus tôt, et une course plus rapide passe par la même vérification que toutes les autres. Sa
progression (variations jouées sur le total, ce qu'il a trouvé, le verdict) s'affiche sous le
bouton, et un badge « plus vite ? » sur sa ligne tant qu'il est en test.

## Une configuration améliorée (2.104)

Quand l'IA améliore une configuration de sa mémoire (une avance plus grande au même endroit, ou
ailleurs), les courses qui utilisent l'ancienne manœuvre **ne sont pas périmées** : elles restent
valides, mais elles peuvent aller plus vite. L'outil note donc chaque **utilisation** (niveau,
catégorie, image, empreinte des entrées de la course jusqu'à la fin de la manœuvre, avance de la
manœuvre alors ; 16 par configuration). Une utilisation dont l'avance est sous celle de la
configuration, et dont l'empreinte est celle d'une course de cet ordinateur (ses entraînements, la
course téléchargée, la course livrée : leurs replays relus sur un fil), rend cette course
**« améliorable »** : une petite alarme sur sa ligne d'ADMINISTRATION › TAS, dans l'en-tête de
l'écran du TAS et sur la ligne de la configuration, avec « La configuration n°X a été améliorée
(+0,0xx s) : cette course peut aller plus vite. Relancez l'entraînement pour la mettre à jour. »

Au prochain entraînement de ce niveau et de cette catégorie, l'outil **applique d'abord** chaque
configuration améliorée là où la meilleure course l'utilise (un conseil `apply` de l'outil lui-même,
sur le cœur des conseils, 3 minutes) : la meilleure course jusqu'au point d'accroche, la nouvelle
manœuvre, puis la recherche jusqu'à la fin avec les mêmes moyens que les autres (le retour sur la
course, sinon une branche), vérifiée comme toute course. L'alarme s'éteint quand la course plus rapide
est **vérifiée et gardée** (« Configuration n°X appliquée : une course 0,xxx s plus rapide, je la
vérifie. ») ou quand l'IA trouve que la nouvelle manœuvre ne fait rien gagner à cet endroit (« … je la
laisse telle quelle. ») — dans les deux cas dit dans ses pensées.

**Essayée 3 fois sans gain (2.106).** Une manœuvre qui rejoint la course plus tôt sans tenir jusqu'à
l'arrivée (son avance proposée au directeur pour une branche), une application qui épuise son temps,
ou une course trouvée mais refusée ou dépassée à la vérification, est un **essai sans gain**, compté
sur l'utilisation (`tries` dans `memory.json`). Au **troisième entraînement** sans course plus rapide
vérifiée depuis elle, l'utilisation devient « essayée 3 fois sans gain » (`resolved: "tried"`) :
l'alarme s'éteint, et une pensée le dit (« Configuration n°X : essayée 3 fois sans gain à cet endroit
de la course, je ne l'y applique plus (« Réessayer » sur sa ligne la relance). »). Sa ligne dans
« Configurations mémorisées » garde une petite note grise (« essayée 3 fois sans gain »), et son détail
le bouton **« Réessayer »** (clavier, manette, souris) : le compte remis à zéro dans le fichier, et
dans l'entraînement en cours par un conseil `retry` (il garde la mémoire et la réécrit) ; le prochain
entraînement de la paire l'applique de nouveau.

Mesure (`sylvanox_01` ANY%, course livrée, 2 cœurs) : en 5 minutes l'outil apprend 7 configurations
avec leur course (un seul replay de 2 Ko pour les 7) ; rejouées par le jeu, chaque manœuvre posée dans
sa course arrive à la place de la course à l'image rejointe à 0,7 à 3 px près, avec son avance de
6 à 148 images. Une utilisation écrite à la main (configuration n°4, avance 136 → 148 images) : au
départ de l'entraînement suivant, « La configuration n°4 a été améliorée (+0,100 s) : je l'applique
d'abord … », testée sur le cœur des conseils à la première tranche du portefeuille (1,7 min, après la
première passe du faisceau) ; elle rejoint 1,233 s plus tôt, ne tient pas jusqu'à l'arrivée, garde
1,225 s d'avance à la fin de la section 1, et le directeur fait de cette avance la branche du tour
suivant.

## Priorités dans une arène (2.106)

Dans une arène, l'ordre des ennemis compte : « dans la première arène elle peut tuer le chien plus vite ;
ensuite elle peut tuer le volant de gauche en premier pour ne pas aller devoir le tuer à la fin ». Ce
combat n'est pas celui des trajectoires (qui varient les sauts d'un passage) mais celui du **faisceau**,
qui sans priorité compte tous les ennemis d'une arène de la même façon et va vers le plus proche.

**Les mots** (français ou anglais, `tasParseAdvice`) : « tue X en premier / kill X first », « tue X plus
vite / kill X faster » (aussi « plus tôt », « sooner »), « ne tue pas X / don't kill X » (« épargne »,
« spare »), « évite X / avoid X ». X est l'ennemi **encadré**, **cliqué** sur la carte (E, puis un clic
sur lui) ou **nommé** par son genre dans les deux langues — chien / dog (traqueur), volant / flyer (tout
ce qui vole : les sentinelles), sentinelle, drone, glowmite, scarabée, golem, et les mots du nom de chaque
ennemi — avec « de gauche / left » ou « de droite / right » pour choisir parmi plusieurs (ceux du cadre
et ceux des arènes qu'il touche). Une phrase peut en dire plusieurs (une par proposition, 4 au plus).
Ce que l'IA a compris s'affiche en étiquettes : « Priorité : sentinelle de gauche (o219) », puis
« Tuer en premier » (un clic change la priorité) ; un ennemi qu'elle ne peut pas désigner (plusieurs
volants sans « de gauche ») est dit en orange et le conseil n'est pas envoyé.

**Le poids** (`Course::setTargets`, `TargetPriority`) : dans la mesure d'un état du faisceau, l'ennemi
pèse son poids au lieu de 1 — sa mort (300 par ennemi restant), ses blessures (100), le chemin vers lui
(la distance divisée par le poids) : ×4 « en premier », ×2,5 « plus vite », ×0,25 « ne pas tuer » et
« éviter » dans une arène (il doit tomber pour que les portes s'ouvrent : le dernier). Hors d'une arène,
« ne pas tuer » coûte ses blessures et sa mort, « éviter » la proximité de Nova (120 px). Rien de la
simulation ne change : seul le classement des états de la recherche.

**L'essayeur du conseil** (`tools/tas/Target.h`, `AdviceArm::tick`) : un fil à lui, sur le cœur que le
directeur donne au conseil (le tour en cours prend un cœur de moins pendant ce temps), lance le
faisceau sur **la section où l'arène est combattue**, depuis l'état de la meilleure course au début de
la section (les sections d'avant gardées, la suite qui rejoint la meilleure course), avec ces poids,
pour ses minutes. Il étudie d'abord l'arène dans la meilleure course (quand elle commence, quand elle
est vidée, l'ordre des victoires : pensée « Conseil N reçu : la meilleure course tue sentinelle de
gauche (o219) à 39,9 s (3 sur 3 de sa vague) et vide l'arène à … ; je cherche la section 4 avec cette
priorité sur un cœur. »), puis, à chaque passe, chaque chemin trouvé par la section : ce qu'il fait
dans l'arène, et le plus rapide de ceux qui **font ce que le conseil demande** (en premier : il tombe
le premier de sa vague ; plus vite : plus tôt que dans la meilleure course). Une course entière plus
rapide passe par la même vérification que toutes les autres ; la pensée de fin dit le résultat
honnête (« … une course 0,xxx s plus rapide … » ou « … le plus rapide vide l'arène à … et finit en …,
pas plus vite que … : aucun gain. »). `cosmic_tas --target o218:faster,o219:first` fait la même chose
en ligne de commande.

Quand le chemin le plus rapide qui fait ce que le conseil demande arrive en avance au bout de la section
sans rejoindre la meilleure course (son monde n'est plus en phase pour la suite), son avance est donnée au
directeur : la branche la porte jusqu'à l'arrivée (« Concentrer les essayeurs », ci-dessous).
`--target-out <fichier>` l'écrit pour `--branch <fichier> --branch-through <n>`.

**Mesure** (`sylvanox_01` ANY%, depuis la course livrée 1:12.908) : voir [Résultats](#résultats).

## Où en est un conseil (2.106)

Chaque conseil montre où il en est, **lu dans le fichier de progression** (jamais supposé) : dans la
liste des conseils, sur son cadre de la carte et dans l'onglet de sa section. « envoyé, l'IA le lit… »,
puis, si l'outil ne l'a pas lu au bout de 6 s, « pas encore lu : l'entraînement est-il lancé ? » ;
« reçu par l'IA · en attente de son cœur » ; « en cours : 1 essayeur, 12 345 essais, meilleur
−0,050 s » ; « terminé : gain de 0,025 s » ou « terminé : aucun gain (raison) ». Le gain d'un conseil
est celui de **sa** course vérifiée et gardée (l'outil sait quel conseil a proposé chaque course) ;
jamais un gain trouvé par une autre stratégie.

## Concentrer les essayeurs (2.106)

* **À la main** : « Concentrer les essayeurs ici » dans l'onglet d'une section envoie un conseil
  `focus` : le tour en cours s'arrête, le suivant cherche la fenêtre qui commence à cette section (le
  reste suit la meilleure course).
* **D'elle-même** : la première amélioration d'une section qui ne tient pas jusqu'à l'arrivée (son
  avance proposée pour une branche, 0,05 s au moins) arrête le tour en cours ; le directeur engage
  aussitôt la branche qui la porte, section après section, jusqu'à l'arrivée (pensée « Section k
  améliorée de x s mais la suite ne tient pas : je concentre les essayeurs sur la suite, depuis là
  jusqu'à l'arrivée. »). Les onglets des sections montrent où sont les essayeurs (le badge).

## Le front (2.106)

« Pourquoi elles travaillent des sections du CP4-5 alors que ça va changer si on améliore le début ? »
Depuis 2.106, un entraînement met **tous les essayeurs sur la même section** : le **front**, la
première section qui a encore du potentiel, depuis la meilleure course du moment (`WindowPlanner`,
mode `Frontier`).

* Un tour cherche la fenêtre d'une section, le front ; tout le reste suit la meilleure course (les
  raccords), le directeur répartit ses stratégies (trajectoires, exploration…) dans cette fenêtre.
* **Adopter aussitôt** : chaque tour part de la meilleure course vérifiée ; une amélioration n'est
  jugée qu'à l'arrivée (une course entière plus rapide, vérifiée), jamais au temps de la section.
  Une arrivée plus tôt au bout du front qui ne gagne rien à l'arrivée (absorbée plus loin : une
  plateforme, un cycle, une attente) est dite comme telle (pensée « … ce n'est pas une
  amélioration »). Une avance qui ne tient pas jusqu'au bout part dans une branche, portée jusqu'à
  l'arrivée (ci-dessus).
* Un tour qui gagne garde le front sur sa section (3 tours de suite au plus) ; un tour sans gain le
  fait avancer d'une section ; après la dernière, une **nouvelle passe** depuis le début, plus
  profonde (le faisceau ×2, puis ×3). Pensée à chaque tour : « Front : CP2 → CP3, 3 essayeurs (passe
  1) ; amélioration adoptée −0,031 s, on poursuit jusqu'à l'arrivée. »
* Exceptions : un conseil garde son cœur (il peut viser une autre section) ; un « Concentrer les
  essayeurs ici » prend le tour suivant.
* `--rotate-windows` : l'ancienne rotation des fenêtres (pour comparer). Mesure : voir
  [Résultats](#résultats).

## Convertir le potentiel (2.111)

« Une candidate a gagné −1,667 s entre CP3 et CP4 (la première arène, o222), mais l'entraînement n'a
jamais trouvé de suite pour CP4 → CP5 (« — ») : l'avance n'a jamais été convertie. » La somme des
meilleures sections (1:08.815) est loin de la meilleure course (1:11.258, révision 26) : la recherche
trouve des sections plus rapides qu'elle ne sait pas enchaîner. Cette partie dit pourquoi, mesuré, et
ce qui a changé.

### Diagnostic : l'avance du CP4

Mesuré sur `sylvanox_01` ANY%, depuis la révision 26 (1:11.258 ; CP3 34,433 s, CP4 45,892 s, CP5
55,583 s, CP6 68,367 s). Le conseil « tue le chien plus vite » (`--target o218:faster --target-out`,
10 min sur un fil) vide l'arène o222 à 42,083 s au lieu de 43,675 s et arrive au CP4 à **43,550 s,
2,342 s plus tôt**. Puis `--rendezvous` (le diagnostic) et `--continue` (la recherche de la suite) :

* **Personne ne cherchait la suite d'une avance du faisceau.** Une passe du front s'arrête dès qu'une
  arrivée de sa section se raccorde à la meilleure course (« raccord après la section 4 », à chaque passe
  du conseil) : l'arrivée en avance, qui ne se raccorde pas, devient la candidate (« CP4 −1,667 s »), est
  gardée pour le réalignement de phase (absent d'un entraînement lancé par le jeu), et rien de plus — seules
  les avances des trajectoires et des conseils partaient dans une branche. D'où le « — » de CP4 → CP5.
* **L'état de sortie diffère** : au CP4, Nova court au sol à 194 px/s avec 39,5 d'énergie ; la meilleure
  course y arrive en l'air, au milieu d'un dash sauté (304 px/s, −304 px/s) avec **66,8 d'énergie**.
  Jouées depuis l'arrivée en avance, les images de la meilleure course quittent son chemin **0,67 s plus
  tard** (x 6805). Ce n'est **pas une phase** : le réalignement de phase (ses attentes) ne peut pas
  rendre l'énergie ni la vitesse.
* **Le monde diffère** : 42 entités ailleurs (plateformes, éléments mobiles en avance de phase), 9
  ennemis ailleurs (les patrouilles de la section 5 décalées jusqu'à 50 px), et **le générateur aléatoire
  du jeu** dans un autre état (`3666f325…` contre `8cb97c1e…` : les ennemis de l'arène ne l'ont pas
  consommé de la même façon). Les attaques du Gardien (le boss de la section 6) tirent dans ce générateur :
  ses choix ne sont plus ceux du combat de la meilleure course, quel que soit l'état de Nova. (Depuis la
  simulation 22, en 2.112, plus jamais : chaque ennemi tire de son propre flux et chaque zone attend les
  joueurs, voir [Simulation 22](#simulation-22-2112--chaque-zone-se-joue-à-son-heure).)
* **La séparation et évaluation coupait la suite** (`--continue … --split-bound`, l'ancienne règle) :
  la section 5 cherchée depuis l'avance arrive au CP5 à 54,792 s (**0,79 s d'avance** : 1,55 s perdus
  dans la section, surtout pour l'énergie qui manque aux dashs), puis **les 1 355 états du boss sont
  abandonnés** — aucun ne peut atteindre le CP6 avant 68,367 s — : pas de suite, le « — » de
  l'entraînement. L'élément périodique o186 (x 4864) est dans la section 3, avant l'arène : il n'est pour
  rien dans cette avance-ci (il absorbe celles des sections 1 et 2).
* **Avec la règle hybride** (la fin seulement pour un état qui porte une avance), la suite existe : le
  boss en **17,5 s au lieu de 12,8 s** (un combat cherché en une minute contre un combat affiné pendant
  des heures, sur d'autres tirages aléatoires), CP6 à 72,333 s, arrivée **75,658 s : 4,4 s plus lent** —
  ce que la branche mesurait en 2.106 (« 4 s plus lent »).
* **Le rendez-vous** rejoint la meilleure course dans 37 essais sur 56 (4 min, un fil), juste après le CP4,
  **1,0 à 1,9 s en avance** (après la station de l'Impulsion, qui rend l'énergie). Mais la suite de la
  meilleure course reprise de là meurt dans la section 5 (x 7300 à 7550 : les patrouilles et les éléments
  mobiles décalés) ou au boss (les tirages) : aucune course entière plus rapide, et le réalignement de
  phase ne peut pas partir (la suite n'atteint pas le CP5).

Conclusion : l'avance de l'arène est réelle, mais elle laisse **une autre sortie** (énergie, vitesse) et
**un autre monde** (patrouilles, tirages aléatoires du boss). Elle ne se convertit qu'en cherchant les
sections 5 et 6 **depuis elle** — ce que l'ancienne borne interdisait au boss —, longtemps : le combat
de la meilleure course a demandé des heures.

### Le plancher (la borne de la fin)

`FinishBound` (`tools/tas/Bound.h`) : une borne inférieure **admissible** du temps jusqu'à **l'arrivée**.
Depuis un état de la section `s` : la borne jusqu'à la fin de sa section (celle d'avant, et la même sur
le kit de la section), puis le **plancher** de chaque section suivante (« temps théorique » en 2.111) : le
plus court qu'une course de la recherche peut y mettre.

**Le kit de la section** (2.111.1). Seulement les pouvoirs que Nova **peut avoir** là : ceux du départ du
niveau, ceux que ses évènements donnent, et chaque tablette (station de pouvoirs comprise) à partir de la
section de la route où elle est — son tronçon entre deux points de passage au moindre détour (distances du
niveau), le plus tôt de ceux à 96 px près ; hors de portée du modèle : dès la première. La meilleure course
le vérifie : un pouvoir qu'elle porte plus tôt avance sa tablette. Sur `sylvanox_01`, la section 1 n'a aucun
pouvoir, le dash vient dans la section 2, l'onde et le bouclier dans la 3, l'impulsion et la téléportation
dans la 5.

**Le déplacement**, par section, avec son kit :

* **la vitesse qu'elle garde** : la course (150 px/s), mais aussi **la glissade enchaînée** : une glissade
  part à 235 px/s, et un saut hors de la glissade garde cette vitesse ; sous un plafond bas, glissade, saut
  et atterrissage s'enchaînent en quelques images. Le plancher compte donc 235 px/s (`slideSpeed`), le
  planeur s'il est là (175 px/s). Mesuré sur la révision 26 : sur les mêmes 3 s (image 1300), la glissade
  enchaînée fait 145,6 px/s contre 120,1 en courant ; un plancher à la vitesse de course ne serait pas
  admissible ;
* **ce que chaque pouvoir ajoute au plus par utilisation**, limité par sa **recharge** (une utilisation par
  recharge, la première tout de suite) et par **l'énergie** (son maximum, sa régénération, les éclats et
  orbes de la section ; pas de limite avec une tablette ou des ennemis dans la section : un échange rend
  100, les ennemis lâchent des orbes) : le dash, sa vitesse au-dessus de 235 px/s pendant sa durée
  (430 px/s × 0,16 s : 31,5 px par 0,45 s) ; la téléportation, sa distance (80 px par 1,1 s, 25 d'énergie) ;
  le grappin, sa traction sur sa portée puis ce qui reste de son élan ; le recul d'un tir en l'air (onde,
  tir chargé) et un recul de dégât (×2 au plus, une fois par invulnérabilité), ce qui en reste pendant qu'il
  s'éteint (380 px/s² au plus lent) ; la poussée du bouclier hors d'un rideau de plasma (46 px) ;
* **le transport des plateformes mobiles** dont le parcours touche la section (sa vitesse horizontale, au plus
  son trajet par cycle) ;
* les vitesses connues par les définitions sont **exactes** (+1 %) ; la marge de 25 % ne reste que pour
  l'inconnu : un comportement de pouvoir que le plancher ne connaît pas, un tapis roulant d'un boss, ou la
  meilleure course plus rapide que le modèle dans une section — ces sections gardent le plancher de 2.111 ;
* le plancher est le plus petit temps `T` où la distance couverte atteint l'écart horizontal entre le point de
  passage du départ et celui de la fin — un point de passage compte aussi un peu après lui (plus près du
  suivant : 48 px de plus de chaque côté) — (bissection : jamais au-dessus du vrai) ; et toujours au moins la
  distance du niveau entre eux (×0,7) sur la plus grande vitesse dans toutes les directions (marge gardée :
  chutes, tremplins), et au moins le plancher de 2.111.

**Les attentes obligatoires** : une arène de la route (une zone de combat que la meilleure course combat
dans cette section : ses portes restent fermées jusqu'à sa dernière vague) attend **0,9 s entre deux
vagues** ; un état dans une arène en combat attend ce qui en reste.

Ce qui n'est **pas** compté, honnêtement : les **ennemis** (la durée d'un combat, les phases d'un boss) et
les **plateformes à attendre** (que la route doive attendre une plateforme n'est pas prouvable avec le
modèle de navigation du niveau) ; le temps de monter (le déplacement vertical ne compte que par la distance
du niveau). Un état qui porte un pouvoir que le kit d'une section ne compte pas est jugé, pour elle, avec
le plancher de 2.111 (`FinishBound::looseSection`).

Sur `sylvanox_01` (ANY%), par section — avant (2.111 : tous les pouvoirs du niveau comptés dès le départ,
+25 %) / plancher (2.111.1) / meilleure course (révision 26, 1:11.258) :

| Section | 1 | 2 | 3 | 4 | 5 | 6 | 7 | Total |
|---|---|---|---|---|---|---|---|---|
| 2.111 | 1,919 | 3,244 | 2,815 | 1,103 | 2,815 | 1,293 | 0,758 | 13,948 |
| plancher | 5,455 | 6,750 | 4,687 | 1,867 | 4,400 | 1,800 | 1,100 | 26,058 |
| meilleure | 9,692 | 14,350 | 10,392 | 11,458 | 9,692 | 12,783 | 2,892 | 71,258 |

Les sections 4 et 6 restent loin : leurs arènes (la section 6 : le boss) ne comptent que leurs attentes
entre vagues, pas le combat. Admissible pour les courses de la recherche (elles passent par les points de
passage de la route, dans l'ordre) : vérifié image par image (une image sur dix) le long des trois courses
de `sylvanox_01` du dépôt — livrée (1:12.908), ancienne (1:23.900), révision 26 (1:11.258) : jamais
au-dessus du temps restant, chaque plancher sous le temps réel de sa section, jamais une de leurs images
élaguée (`tests/test_tas_rendezvous.cpp`, « tas floor »). Ces trois courses sont de la simulation 21 : depuis
la 22 (2.112, hasard et horloges par zone), le test les rejoue avec les règles de la 21 (`tas::Sim` prend une
version) — le déplacement de Nova, que le plancher compte, n'a pas changé ; les chiffres ci-dessus sont ceux
de la 21, le TAS de la 22 reste à recalculer. Les autres niveaux de la campagne n'ont pas de course dans le
dépôt : leur plancher n'est vérifié que par sa construction (et par la meilleure course de chaque
entraînement, qui corrige le kit).

**La règle** (`Pruner::Rule`) : `Hybrid` par défaut, `Split` avec `--split-bound` (avant 2.111), `Finish`
avec `--finish-bound`. Le journal compte les états abandonnés par chaque règle à chaque section.

**L'état de sortie.** Une arrivée qui ne se raccorde pas était classée par son chrono au point de passage
plus le reste de la meilleure course depuis le sien. Elle l'est maintenant par **son état de sortie** :
l'état de la meilleure course le plus proche du sien (place et vitesse, à ±2 s), le reste de la meilleure
course depuis **cet** état, une seconde par 200 px d'écart. Une arrivée plus tard au point de passage mais
plus loin sur le chemin de la meilleure course, et plus vite, n'est plus classée derrière ; une section
garde en plus ses deux meilleures arrivées selon cette estimation (en plus des six plus tôt).

### Le rendez-vous

`tools/tas/Rendezvous.h`. Le réalignement de phase remet en phase une course **en avance** en attendant :
il ne sait rien faire quand ce qui diffère est **l'état de sortie** de Nova. Le rendez-vous la ramène sur
la meilleure course : depuis l'état dévié, un court faisceau (des coups de joueur, comme ceux de la
recherche, le saut déjà tenu pouvant l'être encore) dont les états sont classés par ce qu'ils ont de plus
proche d'un état **plus tard** de la meilleure course, et par leur avance sur lui ; une **rencontre** est
un état de la meilleure course retrouvé à 3 px, au sol ou en l'air comme lui, à 20 px/s (40 en l'air, les
mêmes sauts restants), sans moins d'énergie, et **le même monde** (portes, arènes, ennemis vaincus,
pouvoirs : `Course::measure`). De là, les entrées de la meilleure course sont reprises jusqu'à l'arrivée ;
sinon, la meilleure course jusqu'à la fin de la section de la rencontre puis le réalignement de phase.
Les doublons sont écartés (table de transposition). Chaque course gardée est rejouée depuis le chargement
et vérifiée par la lecture normale des replays.

Dans un entraînement **avec `--rendezvous-early`** (éteint par défaut depuis la [mesure](#mesure-ab) : trois
rendez-vous sur trois rejoints, aucun converti ; revu sous la simulation 22 en 2.114, toujours rien converti : voir
[Mesure de l'assemblage](#mesure-de-lassemblage-ab)), après chaque tour, ses **arrivées en avance** qui ne se
raccordent pas (les plus grandes avances d'abord, trois au plus) passent au rendez-vous sur tous les essayeurs, quelques secondes
chacune (un dixième du tour, de 10 à 60 s en tout). Une avance non convertie d'au moins 0,5 s part dans
**une branche** (le directeur l'engage au tour suivant, comme une avance des trajectoires), qui cherche la
suite depuis elle — avec la règle hybride, elle n'est plus coupée au boss.

Mesuré (`tests/test_tas_rendezvous.cpp`, course livrée) : depuis son propre état à 5 s, le rendez-vous la
rejoint aussitôt et sa suite finit en 83,900 s, vérifiée ; après un arrêt de 0,1 s là où elle court, il la
rejoint 0,092 s derrière — mais la suite reprise de là meurt plus loin : la course livrée ne tolère pas un
décalage de 0,1 s (ce qui bouge avec le temps). Sur l'avance du CP4 : voir le diagnostic ci-dessus.

### La table de transposition

`tools/tas/Transposition.h`. Un état de la recherche **déjà atteint** — à la même image (un doublon) ou
plus tard (le même état, en retard) — est écarté ; le plus tôt est gardé. La clé : l'empreinte des replays
(`simulationStateHash` : Nova, les ennemis, les projectiles, chaque entité, le générateur aléatoire)
**sans le chrono**, plus ce qu'elle ne voit pas de Nova (l'état privé de son mouvement — sauts restants,
coyote, saut tamponné, minuteurs du mur, de la glissade, du dash, de l'attaque —, son énergie, la recharge
de chaque pouvoir) et les touches tenues. Bornée : une LRU par tranche d'une seconde d'images, 64 tranches
au plus (les plus loin d'abord). Dans le faisceau, la table est vidée à chaque section et à chaque reprise
(une passe plus profonde doit pouvoir repasser où la précédente est passée). Ce que la clé ne voit pas (les
minuteurs propres d'un ennemi) peut écarter un état à tort : aucune course n'en dépend (toutes sont
vérifiées).

Mesuré : 15 % des essais du faisceau sont des doublons dans la section 5 depuis l'avance du CP4 (3 678 sur
24 478), 17 % des essais du rendez-vous (44 819 sur 266 147).

**Jamais pendant l'intro (2.112.1).** Tant qu'un niveau attend son chrono — son intro, puis l'apparition de
Nova — ou qu'une cinématique joue, le monde ne bouge pas avec les pas, et les minuteurs de l'intro et de
l'apparition ne sont pas dans l'empreinte : chaque état avait l'empreinte de celui d'avant, était « déjà
atteint plus tôt », et **tous** les candidats d'une génération étaient écartés ; le faisceau recommençait sa
section, encore et encore. Sur `sylvanox_01`, à chaque recherche depuis le départ du niveau (le premier tour,
chaque passe d'une fenêtre sur la section 1) : 14 recommencements et environ 110 générations avant le départ
du chrono (le faisceau élargi en plus à chaque fois), là où sans la table la génération 25 est déjà à 1,8 s
au chrono. La table ne juge plus que le niveau en jeu, chrono parti, sans cinématique (`tas::transposable`,
faisceau et rendez-vous) : la génération 25 à 1,8 s, aucun recommencement (`tests/test_tas_rendezvous.cpp`,
« the level's intro is never judged by the table »).

### Le partage des essayeurs

`tools/tas/Allocation.h`. Le front (2.106) prenait tous les essayeurs. Il garde la **priorité**, mais une
**part** : un bandit (UCB, sans tirage : la même histoire donne le même plan) donne à chaque section un
score — son gain par minute de calcul (les tours récents pèsent plus, ×0,8 par tour), son écart à son
plancher, un terme d'exploration pour les moins cherchées — ; la section au meilleur score après le
front reçoit les essayeurs dont le front n'a pas besoin : le front en garde au moins la moitié, tous quand
son score domine (et s'il n'y a qu'un essayeur). Elle est cherchée à côté du front, par le faisceau, sa
propre séparation et évaluation, le reste du niveau suivant la meilleure course ; ses courses sont vérifiées
comme les autres (source « autre section »). Un conseil garde son cœur, « Concentrer les essayeurs ici »
prend tout le tour, les tours d'une branche sont à la branche. Le panneau de la carte montre le partage
(« PARTAGE DES ESSAYEURS » : par section, ses essayeurs et sa part du temps).

### Pourquoi une section est bloquée

Pour chaque section, l'outil écrit un **diagnostic** (le jeu le formule en français ou en anglais) :

| Diagnostic | Quand |
|---|---|
| **absorbée** | une arrivée en avance à sa fin a rejoint la meilleure course, mais sa suite ne finit pas plus tôt : l'avance s'est perdue en attendant (le cycle de l'élément mobile que la meilleure course rencontre ensuite est dit quand il y en a un) ; sans le rendez-vous, une arrivée en avance au bout du front qui ne donne rien à l'arrivée |
| **déviée** | (avec `--rendezvous-early`) une arrivée en avance à sa fin ne rejoint jamais la meilleure course : sa sortie est autre, pas encore de rendez-vous |
| **optimale** | son temps sur la meilleure course est à 5 % (0,15 s au moins) de son plancher |
| **en exploration** | des essayeurs y sont, ou des tours l'ont cherchée, sans verdict |
| **pas essayée** | aucun tour ne l'a encore cherchée |

Une nouvelle meilleure course remet les verdicts à zéro. Avec une borne aussi lâche, « optimale » n'arrive
pas sur `sylvanox_01` : c'est dit tel quel, pas maquillé.

**Le fichier de progression** (champs facultatifs, en bloc à part) : `sectionTheory`
(`[{theoreticalMs, diag: {kind, text, leadMs, periodS}}]`), `theoreticalTotalMs`, `search`
(`{prunedByBound, duplicates, triesPerSec}`) et `allocation` (`[{section, trainers, share}]`).

**À l'écran** (ADMINISTRATION › TAS) : l'onglet d'une section montre « Plancher · meilleur · actuel »
(« Théorique » en 2.111 ; « récupérable » quand une autre manière de passer la section a déjà été vue plus
rapide dans l'entraînement) sur une barre, la pastille du diagnostic et ses mots ; le pointeur sur cette ligne
dit ce que le plancher compte et ignore (« Le plus court possible avec les pouvoirs déjà obtenus, l'énergie
et les recharges ; ignore les ennemis et les plateformes à attendre. », en lignes mesurées) ; sous le nom de
chaque section, un trait (son plancher sur son temps actuel) et la couleur de son diagnostic. L'en-tête de
**Carte** et d'**IA** donne le plancher total et l'efficacité de la recherche (essais par seconde, part
élaguée par la borne, part de doublons). Le glossaire de l'« À propos » définit « Plancher ».

### Mesure (A/B)

Depuis la révision 26 (1:11.258), deux entraînements côte à côte pendant **60 min, 2 fils chacun**, la même
graine, le même conseil (o218 « plus vite », qui donne l'avance de 3,433 s au CP4, et sa branche), sur une
machine de 4 cœurs (à partir de la 31e minute, un autre calcul de 4 fils la partageait : les deux bras
ralentis de même). **Avant** : `--split-bound --no-tt --no-rendezvous --no-share` ; **après** : tout ce qui
précède allumé, le rendez-vous compris.

| | avant | après |
|---|---|---|
| meilleure course | 1:11.258 (aucun gain) | **1:11.250** (−8 ms, la section 6 cherchée à côté du front : le partage) |
| branche de l'avance du CP4 (3,433 s) | 1:15.400 (+4,142 s) | 1:13.475 (+2,225 s) |
| tours (dont de la branche) | 7 (2) | 6 (3) |
| essais comptés | 1 806 512 | 3 067 905 |
| abandonnés par la borne | 19 053 (1,1 %) | 30 292 (1,0 %) ; dans les sections du faisceau : 10 292 au point de passage, 567 à la fin |
| doublons écartés | — | 578 562 (18,9 % des essais) |
| rendez-vous | — | 3 (0,608 s au CP1 ; 3,433 et 2,092 s au CP4) : tous rejoints (au CP4 avec 2,817 et 1,983 s d'avance), aucun plus rapide à l'arrivée |

Ce qui se lit, sans l'arranger :

* **L'avance du CP4 ne se convertit pas** en 60 min, ni avant ni après : la branche finit 2,2 s derrière la
  meilleure course (avant : 4,1 s). Les 1,9 s gagnées viennent du faisceau dans le troisième tour de la
  branche (sections 6 et 7 : le boss), un tour que l'ancien comportement n'a pas eu dans l'heure : la
  mesure ne sépare pas la part de la borne de celle du calendrier. Ce qui est sûr (diagnostic ci-dessus) :
  avec l'ancienne règle seule, la suite de l'avance est coupée au boss.
* **Le partage** donne le seul gain de la meilleure course.
* **Le rendez-vous ne convertit rien** : la suite de la meilleure course, reprise là où il la rejoint, perd
  l'avance plus loin (les patrouilles décalées, les tirages du boss : le monde n'est plus le sien). Il est
  donc **éteint par défaut** (`--rendezvous-early` l'allume ; `--rendezvous <replay>` reste le diagnostic) ;
  le verdict « absorbée » vient alors du front, comme avant.
* **La table de transposition** écarte un essai sur cinq. Isolée (`--continue` depuis l'avance du CP4, un
  fil, la même passe) : CP5 à **54,792 s** avec la table, 54,858 s sans, pour le même nombre d'essais
  (24 467 contre 24 476). Elle reste allumée.
* **La borne de la fin** n'abandonne que 5 % des états abandonnés par la borne (567 contre 10 292) : elle
  était lâche (13,9 s de temps théorique pour 71,3 s ; 26,1 s de plancher depuis 2.111.1). Son effet est
  ailleurs : elle laisse vivre la suite d'une avance au boss, et l'état de sortie classe les arrivées. Elle
  reste allumée.
* Les « essais comptés » ne mesurent pas la vitesse : les méthodes du portefeuille ne comptent pas leurs essais
  de la même façon, et l'essai par seconde de l'en-tête est celui du moment (après : 1 721 à la fin).

**Le plancher (2.111.1).** Depuis la révision 26, deux entraînements côte à côte pendant **10 min, 2 fils
chacun**, la même graine (7), des tours de 2 min (5 tours, le partage dès le premier), sur une machine de
4 cœurs chargée par d'autres calculs (les deux bras ralentis de même) : le plancher par section (26,058 s)
contre `--floor-2111` (13,948 s).

| | plancher (2.111.1) | `--floor-2111` |
|---|---|---|
| meilleure course | 1:11.258 (aucun gain) | 1:11.258 (aucun gain) |
| essais comptés | 268 225 | 273 345 |
| abandonnés par la borne | 2 724 (1,02 %) | 2 845 (1,04 %) |
| doublons écartés | 38 639 | 39 283 |

Ce qui se lit : **aucun effet mesurable** sur la recherche en 10 min. Dans un tour en fenêtre, les états
partent du point où la meilleure course part : c'est la règle du point de passage qui les juge (la règle
hybride), pas la borne de la fin ; et même 26 s de plancher laissent 45 s de marge sous la meilleure course
— la borne de la fin ne tranche que pour un état qui a déjà perdu presque tout ce temps. Le plancher sert
d'abord à **dire vrai** : à l'écran (la section 1 : 5,455 s au lieu de 1,919 s pour 9,692 s), dans l'écart
qui guide le partage des essayeurs, et dans le verdict « optimale ».

## L'assemblage des meilleures sections (2.114)

`tools/tas/Assembly.h`. Depuis la [simulation 22](#simulation-22-2112--chaque-zone-se-joue-à-son-heure), une section
se joue de la même façon quelle que soit l'heure à laquelle on l'atteint : ce qui s'y passe ne dépend que de **l'état
dans lequel on y entre**. La « somme des meilleures sections » des courses qu'un entraînement a jouées devient donc
atteignable partout où leurs états se rejoignent à un point de passage. Avant, améliorer une section changeait la chance
de la suite (mesuré en 2.111 : 3,4 s d'avance au CP4, finies 2,2 s plus lentement).

**Le lot.** Les courses que l'entraînement joue, entières ou seulement jusqu'à la fin de leurs premières sections : la
course de départ (même quand elle ne va plus jusqu'au bout), les guides, les courses de la mémoire où ses configurations de
cette paire ont été apprises (`memory_runs/`), chaque course vérifiée (gardée ou battue), celles de la branche, les arrivées
que la recherche signale (les meilleures estimées de chaque section), les arrivées en avance de chaque tour (le front et
l'autre section) et les avances des trajectoires et des conseils. Chacune est jouée une fois depuis le chargement : où elle
finit chaque section, son chrono là, et son **état de frontière** là. Une course où Nova passe dans un solide ne garde que
ses sections d'avant ([jamais à travers un mur](#jamais-à-travers-un-mur)). Le lot ne garde que ce qui peut servir : à
chaque point de passage, les trois arrivées les plus tôt, les trois sections les plus rapides et les trois suites les plus
rapides (96 courses au plus).

**L'état de frontière** (`frontierStateDigest`, `tools/tas/Transposition.h`) : l'empreinte de la table de transposition,
**sans le chrono** (Nova, son mouvement, son énergie, ses pouvoirs et leurs recharges, les touches tenues), limitée à ce
que la suite peut rencontrer : chaque zone éveillée ou non et, devant, les pas depuis son réveil (son horloge), ses
ennemis (leur flux aléatoire compris), ses objets, les projectiles à portée ; **derrière** (les zones avant celle que le
point de passage ouvre, lue à la place du point de passage, jamais à celle de Nova, qui peut être encore à quelques pixels
sur le tronçon d'avant), seulement ce qui se transporte — les ennemis encore vivants de chaque zone, les ramassages faits — et ce qui
est à moins de 320 px de Nova (un ennemi qui la suit, une plateforme au bord du point de passage). Deux courses qui ont le
même état de frontière à un point de passage jouent pareil ensuite, quel que soit leur chrono.

**Les jointures.**

* **États égaux** : une programmation dynamique sur les sections garde, pour chaque état de frontière, le chemin le plus
  tôt pour y arriver (le début d'une course, ou une chaîne de sections de plusieurs courses qui se rejoignent) ; une course
  entière qui passe par cet état finit de là en son propre temps. La course assemblée est le début, puis la suite telle
  qu'elle a été jouée.
* **Raccord** : pas d'état égal. Depuis la fin du début, les entrées de la suite jouées telles quelles, reprises à son
  image de point de passage (à ± 2 images, et là où Nova y était la plus proche de son état). Une suite qui quitte son
  chemin (elle ne finit pas, ou pas plus tôt) est **réparée** par un court [rendez-vous](#le-rendez-vous) vers la course
  d'où elle vient (2 s de pilotage au plus), puis son reste.
* Une jointure n'est essayée que si elle **prédit** un gain (le temps du début plus celui de la suite depuis le point de
  passage, au moins une image de moins que la meilleure course) ; les états égaux d'abord, puis les raccords par gain
  prédit, 24 au plus par appel ; une jointure essayée ne l'est plus (et des états égaux qui donnent les mêmes entrées, une
  seule fois).
* **Chaque course assemblée est rejouée depuis le chargement** (son temps est mesuré là, jamais additionné ; une course où
  Nova passe dans un solide n'est pas rendue), puis vérifiée par la lecture normale des replays avant d'être gardée ou
  proposée, comme toute course du TAS (source « assemblage »).

**Dans l'entraînement** : après chaque tour (sur tous les essayeurs, un dixième du tour, 10 à 60 s ; rien de nouveau à
essayer : aussitôt), et pendant un tour quand la meilleure fois d'une section s'améliore (sur un fil, 10 s, au plus une
fois par minute). Le journal : « Assemblage des meilleures sections : lot de N course(s) (M entière(s)), somme des
meilleures sections …, meilleure course … ; K jointure(s) essayée(s) … (états égaux a/b, raccords c/d, réparés e/f) »,
puis la course trouvée (« Assemblage : 1:10.950 (raccord après la section 3 : early + best), prévu 1:10.900 »). Le fichier
de progression a un bloc `assembly` (`pool`, `whole`, `sectionBestMs`, `sumOfBestMs`, `bestWholeMs`, `assembledMs`,
`sharedStates`, `tried` et `kept` : états égaux, raccords, réparés). `--no-assembly` l'éteint (pour comparer).

**À l'écran** (ADMINISTRATION › TAS) : l'onglet d'une section a, sous son titre, la ligne de l'assemblage — « Somme des
meilleures sections : … · meilleure course … · cette section au mieux : … (… sur la meilleure course) · assemblée : … »,
les parties qui tiennent, mesurées —, et son infobulle (chaque section, les courses du lot, les jointures gardées). La
source « assemblage des sections » est dite partout où une course dit d'où elle vient (historique, candidate, meilleure
course).

**Hors entraînement** : `cosmic_tas <niveau> <catégorie> --seed-replay <course> --assemble <replay> [--assemble …]
--budget <min>` assemble ces courses seules (les meilleures courses de plusieurs entraînements, d'une branche) : chaque
section au mieux, leur somme, la course assemblée, vérifiée et écrite comme toute course.

### Mesure de l'assemblage (A/B)

Sur une machine de 4 cœurs partagée et chargée (charge de 6 à 12 : d'autres calculs, et jusqu'à cinq entraînements en même
temps), chaque bras sur **2 fils**, tours de 5 min, `--portfolio --director`, graine 1, mémoire vide ; les bras d'une même
mesure lancés ensemble (ralentis de même).

**La première course de la simulation 22** (`sylvanox_01` ANY%, `--seed-replay data/tas/sylvanox_01/ANY_PERCENT.cprz`,
qui diverge vers 23,7 s) : le premier tour (5 min) ne finit pas la section 3, le deuxième (10 min, repris des sections
atteintes) donne **1:25.567** à 13 min ; `aethra_01`, sans course de départ : 1:05.217 puis **1:05.183** au troisième tour
(20 min). Sans course entière, l'assemblage n'a rien à faire (le lot ne tient que des débuts) : les bras sont identiques
jusque-là. Les mesures suivantes partent donc de ces courses, 20 min chacune.

| | `sylvanox_01`, sans (`--no-assembly`) | avec | `aethra_01`, sans | avec |
|---|---|---|---|---|
| meilleure course après 20 min | 1:25.517 | 1:25.517 | 1:05.167 | 1:05.167 |
| essais comptés | 442 187 | 436 455 (−1,3 %) | 511 627 | 503 595 (−1,6 %) |
| lot (courses entières) | — | 10 (4) | — | 14 (2) |
| somme des meilleures sections du lot | — | **1:24.642** | — | **1:04.501** |
| jointures : états égaux / raccords / réparés (gardées) | — | 0 / 13 / 12 (0) | — | 0 / 9 / 9 (0) |
| course assemblée plus rapide | — | aucune | — | aucune |

Ce qui se lit, sans l'arranger :

* **Aucune course plus rapide** en 20 min sur les deux niveaux. La somme des meilleures sections est 0,875 s (`sylvanox_01`)
  et 0,666 s (`aethra_01`) sous la meilleure course, mais ses meilleures sections viennent surtout des avances (une avance
  de 0,142 s au CP1 portée par une branche, une section 2 plus rapide de 0,733 s) dont **l'état de sortie diffère** :
  la suite de la meilleure course, reprise telle quelle, ne finit pas plus tôt depuis elles, et le rendez-vous court (2 s)
  ne les ramène pas sur un chemin plus rapide. La somme reste un potentiel, dit comme tel à l'écran.
* **Des états égaux existent** entre courses de stratégies différentes : dans une première mesure (la même, avec le
  premier état du code), l'assemblage a refait une chaîne de trois courses aux états égaux à deux points de passage (la
  course de départ, puis une course du polissage, puis une de l'autre section) en 1:25.375, 0,142 s de mieux que la
  meilleure course, exactement le temps prévu. Elle a été **refusée** : la section de l'autre section passait dans un
  solide à 36,3 s (refusée elle aussi à sa propre vérification). Depuis, une course du lot ne garde que ses sections
  d'avant un tel passage, et une course assemblée qui en contient un n'est pas rendue.
* **Le coût** : 1,3 à 1,6 % d'essais en moins (une première mesure : 1,5 %), du même ordre que l'écart entre deux bras
  identiques (0,1 à 0,5 %). L'assemblage reste **allumé par défaut** ; `--no-assembly` l'éteint.
* Le test (`tests/test_tas_assembly.cpp`), sur une course de cette mesure : deux courses ralenties (au départ, après
  CP1) donnent la course elle-même par états égaux au CP1, exactement au temps prévu, et des raccords de 9 et 25 ms plus
  rapides qu'elle (une section de la course ralentie, jouée après sa pause, est plus rapide que la sienne) ; tout vérifié.

**Le rendez-vous revu sous la simulation 22** (`--rendezvous-early`, les mêmes mesures, un troisième bras sans
l'assemblage) : `sylvanox_01`, un seul rendez-vous en 20 min (une arrivée en avance de 0,283 s à la fin de la section 3),
rejointe, mais la suite de la meilleure course ne finit pas plus tôt : 1:25.517 comme sans lui ; `aethra_01`, aucune
arrivée en avance à lui donner : 1:05.167 comme sans lui. Il ne convertit toujours rien : il reste **éteint par défaut**.

**Ce qu'il ne sait pas faire.** Un état de frontière égal est rare entre deux courses différentes : il faut que Nova
arrive au bit près dans le même état (une même suite d'entrées depuis un même état) ; l'essentiel passe par les raccords,
qui ne savent pas corriger un état de sortie trop différent (une autre vitesse, une autre énergie). La clé ne voit pas les
minuteurs propres d'un élément ni une zone de derrière où la course revient : la vérification rattrape tout. Une seule
jointure par raccord dans un appel (la course assemblée rejoint le lot, l'appel suivant peut la joindre encore). Le temps
d'une section reste celui de sa course : une section rapide d'une course qui y entre dans un état que personne d'autre
n'atteint ne sert à rien. Sur 20 min, le lot est petit (10 à 14 courses) : son intérêt grandit avec les heures
d'entraînement, quand le front et l'autre section gagnent chacun de leur côté.

### La recherche depuis une avance (2.115)

**Le constat de 2.114.** Les sections les plus rapides du lot viennent surtout des avances (trajectoires, conseils,
l'autre section, la branche) : elles arrivent plus tôt à un point de passage, mais **dans un autre état**, et ni la
suite de la meilleure course reprise telle quelle (le raccord) ni le rendez-vous court ne finissent plus tôt depuis
là. La somme des meilleures sections restait un potentiel (0,875 s sous la meilleure course sur `sylvanox_01`,
0,666 s sur `aethra_01`).

**Ce qui casse les jointures : l'horloge de la zone, pas seulement Nova.** Chaque recherche (et, avec
`--assembly-verbose`, chaque raccord qui échoue) dit ce qui diffère au point de passage : la place, la vitesse et
l'énergie de Nova, et l'**horloge de chaque zone** devant (les pas depuis son réveil : ce que font ses plateformes,
lasers et patrouilles). Mesuré :

* le test (`tests/test_tas_assembly.cpp`) : une course arrivée au CP1 de `sylvanox_01` avec **Nova dans le même
  état** que la meilleure course (0 px, 3 px/s, la même énergie), seule l'horloge de la zone 1 en avance de
  **91 images** (la zone s'est éveillée plus tôt pour elle) : le raccord échoue ;
* un entraînement de `sylvanox_01` : au CP1, Nova à 1 px, même vitesse, même énergie, zone 1 à −17 images : le raccord
  échoue ; au CP2, Nova à 9 px, même vitesse, énergie −16, zone 2 à −90 images : il échoue aussi.

Une zone s'éveille quand Nova arrive à moins de 1 056 × 608 px de son point de contrôle ou d'un de ses éléments : une
avance prise après ce réveil arrive au point de passage avec une autre **phase** des éléments de la zone, et la suite
d'une autre course, jouée telle quelle, ne les rencontre plus au même moment. Attendre quelques images est une entrée
permise : la recherche le fait d'elle-même (le coup « rien » du faisceau ; les pistes de phase quand l'avance dépasse
0,25 s).

**La recherche depuis une avance** (`AssemblyOptions::research` ; **allumée par `--assemble`, éteinte par défaut dans
un entraînement** — `--research` l'allume —, voir la mesure plus bas). Pour chaque chemin du lot qui arrive à un point
de passage **plus tôt** que la meilleure course du lot (0,05 s au moins) dans un **autre état** (aucune jointure à états
égaux), la recherche du TAS (`tools/tas/Search.h`, celle des tours) repart de **sa fin exacte** :

* la section suivante, avec la meilleure course pour guide (ses images de la section, réalignées, et ses pistes de
  phase) ;
* **la cible** : arriver au point de passage suivant **au plus tard** au temps de la meilleure course là-bas (la
  séparation et évaluation par ce temps de passage : un état qui ne peut plus y arriver à temps est abandonné) ;
* chaque arrivée y est **raccordée** à la meilleure course (sa suite, réalignée de quelques images) : une fin plus
  rapide est une course, rejouée depuis le chargement (jamais à travers un mur), puis vérifiée par la lecture normale
  des replays comme toute course (source « assemblage ») ;
* tant qu'elle garde une avance, la section d'après (2 sections au plus) ;
* ses arrivées qui ne se raccordent pas rejoignent le lot : l'appel suivant en repart, un point de passage plus loin.

Le choix : les plus grandes avances d'abord, 3 au plus par appel, un chemin jamais cherché deux fois contre la même
meilleure course ; un chemin dont la section suivante ne tient pas dans ce qui reste de l'appel (1,5 s de recherche
par seconde de cette section sur la meilleure course) attend un appel plus long (sans cette règle, la première mesure
a passé ses 19 s, deux fois, sur une avance de 2 s au CP5 dont la section suivante dure 21 s). **Le budget** : celui
de l'assemblage (dans un entraînement : un dixième du tour, 10 à 60 s, sur tous les essayeurs ; avec `--assemble` :
`--budget`, chaque chemin jusqu'au quart de `--budget`) ; quand il y a un chemin à chercher, les jointures n'en ont que le premier tiers (`researchShare` : 65 %
gardés pour la recherche), et seulement dans les appels de 20 s au moins (la fin d'un tour, jamais les appels courts
pendant un tour). Ses essais sont comptés à part (`assembly.research.explored`), pas dans ceux de l'entraînement : ce
que la recherche principale y perd se lit dans ses essais.

**D'où vient le gain** (`sylvanox_01`, une avance de 0,875 s au CP2, prise par une branche d'un entraînement de 2.114,
contre sa meilleure course 1:25.517 ; `cosmic_tas --assemble`) : la recherche depuis le CP2 trouve la section 3 en
12,06 s au lieu de 15,13 s, raccordée ensuite à la meilleure course : **1:21.567**, vérifiée (dans le test, le même
chemin a donné 9,94 s et 1:19.467). Tout le gain est dans la section 3 : la meilleure course arrive devant la porte
scellée o171 (le récepteur o172 l'ouvre à l'Onde énergétique, ramassée juste après le CP2) à 25,8 s avec 135
d'énergie, puis **n'appuie sur rien pendant 6 s** et ne tire l'onde qu'à 31,88 s (la porte s'ouvre à 31,98 s) ; la
course trouvée tire l'onde dès 24,78 s (la porte s'ouvre à 24,84 s), passe la porte ouverte, puis perd environ 2,7 s
sur les plateformes mobiles (elle tombe le long du mur o196 et le remonte par sauts muraux). Rien d'anormal : Nova
n'est jamais dans la porte fermée, `clipAt` ne trouve aucun passage dans un solide sur toute la course, et le jeu la
rejoue (voir la mesure). C'est une **attente inutile de la meilleure course** que les tours n'avaient pas corrigée
depuis l'état de la meilleure course au CP2, et que la recherche corrige depuis un autre état. (Les tours d'un
entraînement peuvent la trouver aussi : dans une des mesures, le bras sans la recherche a fini à 1:21.092, sa section 3
en 9,25 s, par un raccord réparé.)

**Les jointures en cours de section** (`AssemblyOptions::midJoins`, `--mid-joins` ; **éteintes par défaut** : rien
converti). Chaque course du lot garde, image par image, l'état de Nova (place, vitesse, au sol ou en l'air, état,
sauts restants, énergie, ce que le monde a fait). Une course **en avance** sur une des trois courses entières les plus
rapides, à un endroit où Nova est presque dans l'état qu'elle a là dans cette course (3 px, le même sol ou air, état
et sauts, 20 px/s en travers, 40 en hauteur, pas moins d'énergie, le même monde), est jointe à sa suite (à ± 2
images), son temps mesuré depuis le chargement ; le temps du début : le sien, ou le chemin le plus tôt vers son état
à son dernier point de passage, puis ses images. Le test les vérifie (une course en avance d'une seconde, dans les
états de la plus lente : la course elle-même). Sur de vrais lots : 18 trouvées, 12 essayées, aucune plus rapide avec
`--assemble` ; 12 trouvées, 9 essayées, aucune dans un entraînement — l'horloge des zones, encore.

**Où on le lit.** Le journal : « Recherche depuis l'avance : 0.875 s d'avance à la fin de la section 2 (lead) ;
section 3 atteinte avec une avance de 3.950 s ; course plus rapide : 81.567 s ; 43077 essais en 32.0 s ; au point de
passage : Nova à 9 px et 0 px/s de son état dans la meilleure course, énergie -16 ; horloges : zone 2 -90 image(s) »
(et « Jointures en cours de section : … » quand elles sont allumées). Le fichier de progression : `assembly.research`
(`tried` ; `ahead` : arrivées au point de passage suivant à temps ; `kept` ; `explored`) et `assembly.mid` (`found`,
`tried`, `kept`), quand elles ont servi. `--assembly-dump <dossier>` écrit chaque course que le lot prend
(« 0012_lead_2.cprz ») pour la rejouer avec `--assemble` ; `--assembly-verbose` (avec `--assemble`) ajoute le journal
de chaque recherche et l'écart de chaque raccord qui échoue.

### Mesure de la recherche depuis une avance (A/B)

Le protocole de 2.114 : machine de 4 cœurs partagée avec un autre entraînement (deux `cosmic_tas` de plus), chaque bras
sur **2 fils**, tours de 5 min, `--portfolio --director`, graine 1, mémoire vide, 20 min, les deux bras lancés ensemble ;
A sans la recherche (`--no-research`, l'assemblage de 2.114), B avec. Les courses de départ : 1:25.567
(`sylvanox_01`) et 1:05.183 (`aethra_01`).

| | `sylvanox_01` (1) A | B | `sylvanox_01` (2) A | B | `aethra_01` A | B |
|---|---|---|---|---|---|---|
| meilleure course après 20 min | 1:25.458 | 1:25.492 | **1:21.092** | 1:23.083 | 1:03.592 | 1:03.592 |
| essais comptés | 1 630 982 | 1 528 310 (−6,3 %) | 1 177 276 | 1 026 760 (−12,8 %) | 1 552 898 | 1 508 726 (−2,8 %) |
| recherches : essayées / à temps / gardées | — | 4 / 1 / 0 | — | 6 / 1 / 2 | — | 3 / 0 / 0 |
| jointures en cours de section : trouvées / essayées / gardées | — | 12 / 9 / 0 | — | — | — | — |
| somme des meilleures sections du lot | 1:21.600 | 1:21.384 | 1:16.184 | 1:21.451 | 1:03.067 | 1:03.125 |

(1) : la première version (sans la règle « la section doit tenir », avec les jointures en cours de section) ; (2) :
la version livrée.

Ce qui se lit, sans l'arranger :

* **Hors entraînement, elle convertit** : sur les courses d'un entraînement de 2.114 (`--assemble`, 3 min, 2 fils),
  1:25.517 → **1:21.567** (le test : 1:19.467), là où 2 jointures, 6 raccords et 6 réparations ne donnaient rien.
* **Dans un entraînement, aucun gain mesuré** : la recherche y a gardé deux courses (1:23.492 → 1:23.383 → 1:23.325,
  depuis une avance de 0,267 s au CP6), mais le bras sans elle a fini plus vite ou pareil dans les trois paires, et elle
  coûte 3 à 13 % des essais (18 à 80 s de recherche par entraînement de 20 min, sur tous les essayeurs). Le hasard des tours
  domine : deux bras A identiques ont fini à 1:25.458 et 1:21.092 (le second a trouvé de lui-même la porte o171 tirée
  tout de suite). Elle reste donc **éteinte par défaut** dans un entraînement (`--research` l'allume) et **allumée avec
  `--assemble`**, où elle n'enlève rien à une recherche.
* **Les jointures en cours de section** n'ont rien converti (0 sur 12 hors entraînement, 0 sur 9 dedans) : éteintes par
  défaut (`--mid-joins`).
* Les deux courses de la recherche (1:21.567 et 1:19.467) sont rejouées par le jeu lui-même (`CosmicPlatformer
  --headless --replay`, la visionneuse des replays, jusqu'à l'arrivée) : « Partie rejouée à l'identique · 170 contrôles
  vérifiés » (1:21,567) et « … 165 contrôles vérifiés » (1:19,467), aucune désynchronisation. Dans la seconde, l'onde
  part à 25,11 s, la porte s'ouvre à 25,16 s et Nova la passe ouverte à 25,57 s, sans tomber ensuite : sa section 3 en
  9,94 s.

## Les attentes devant un mécanisme (2.118)

`tools/tas/Wait.h`. **Le constat de 2.116** : la meilleure course d'un entraînement de `sylvanox_01` (1:25.567) arrive
devant la porte scellée o171 à 25,8 s, **n'appuie sur rien pendant 6 s**, puis se retourne et tire l'Onde énergétique
sur le récepteur o172 (31,88 s) : la porte s'ouvre à 31,975 s. Deux entraînements pareils de 20 min finissaient à
1:25.458 et 1:21.092 selon que l'onde était tirée tout de suite ou non : le hasard dominait. Rien ne disait au directeur
que la meilleure course attendait dans la section 3 (le front n'y arrive pas en 20 min : tours de 10 min, sections 1
puis 1 ou 2), et rien ne proposait « le pouvoir que demande le mécanisme, maintenant, à la première image où il marche ».

### Repérer une attente

La meilleure course est rejouée une fois depuis le chargement, image par image (`studyWaits`) : sa **progression** (la
distance le long du parcours, la plus loin atteinte), l'état de chaque **porte**, le collisionneur sous les pieds de
Nova, l'arène qui combat, les jalons du monde. Une **attente** : la progression ne gagne pas 24 px pendant au moins
0,75 s de chrono (le chrono en marche), puis repart. Ce que le monde y fait la nomme :

* une porte **fermée** quand la course s'arrête, **ouverte** avant qu'elle reparte (la plus proche de Nova, à moins de
  640 px) : ce qui l'ouvre, lu dans le niveau — un objet dont les cibles (`targets`) la nomment (un **récepteur**, un
  **levier**…), une arène dont les portes (`doors`) la nomment —, sinon la **porte** elle-même ;
* sinon une **plateforme mobile** sur laquelle Nova monte quand la course repart (elle l'attendait) ;
* une **arène** combattue la plus grande partie du temps : son combat, pas une attente (non dit : la mesure d'un état
  compte déjà ses ennemis) ;
* rien de tout cela : pas une attente devant un mécanisme (non dite).

Sur cette course : « récepteur o172 (porte o171) », 6,075 s (de 26,083 à 32,158 s), section 3, la porte ouverte à
32,025 s (le test : `tests/test_tas_wait.cpp`, sur `tests/data/tas_v22/sylvanox_01/ANY_PERCENT_receptor_wait.cprz`).

### La touche au plus tôt

Pour une attente qu'une touche abrège (un récepteur : un pouvoir qui l'allume ; un levier : Interagir), la **sonde**
(`probeEarliest`) appuie chaque touche que Nova a là **par-dessus les entrées de la meilleure course** (ses déplacements
gardés, la direction changée seulement aux images où la touche agit) : chaque pouvoir porté qui n'est pas passif (un
pouvoir qu'on charge — le tir chargé de `pyralis_04`, le boomerang chargé — tenu le temps de sa plus petite charge, puis
de sa charge pleine, puis lâché), **vers l'avant et en se retournant**, visé vers le haut ou le bas quand le mécanisme
est au-dessus ou au-dessous de Nova, et Interagir pour un levier. Depuis l'endroit où Nova s'approche du mécanisme
(900 px, 12 s au plus avant l'attente), une image sur quatre, puis, à la première qui marche, chacune de celles d'avant ;
chaque essai est joué jusqu'à l'appui de la course elle-même (ce qui ouvre la porte ensuite est le sien) : **la
première image où la porte s'ouvre plus tôt**. Rien n'est propre à un niveau : la porte qui s'ouvre est le seul juge.
Sur cette course : l'onde vers l'avant à **25,192 s** (la porte ouverte à 25,608 s, avant que Nova y arrive), visée vers
le bas à 25,283 s, en se retournant à 25,875 s ; 11 s de calcul (372 260 images simulées, une fois par meilleure course).

### Les candidats

Pour chaque façon trouvée (la plus tôt d'abord), la touche à sa première image, puis 8, 20 et 40 images plus tard
(`waitCandidates`) :

* **le raccord** : la course avec la touche, puis, toutes les 6 images autour de l'endroit où elle commençait à attendre,
  **sa suite reprise après que la porte s'est ouverte dans la meilleure course** là où Nova y est au même endroit
  (40 px), dans le même sens et **dans le même monde** (les mêmes jalons : la règle des trajectoires de 2.116), les trois
  plus proches jouées jusqu'à l'arrivée — une suite qui finit plus tôt est une course, vérifiée aussitôt (source
  « attentes devant un mécanisme ») ;
* **le raccord après une pause** : le meilleur raccord, Nova arrêtée 0,1 à 6 s avant de reprendre la suite (les
  éléments mobiles de la zone rencontrés à un autre moment de leur cycle) : la plus courte pause après laquelle la suite
  finit plus tôt est une course ; 0,4, 0,8, 1,6 et 3,2 s sont des chemins pour la recherche ;
* **la touche seule** : la course avec la touche, ses entrées ensuite telles qu'elles sont.

Sur cette course, aucun ne finit plus tôt : le raccord rejoint la meilleure course **6,09 s plus tôt** de l'autre côté de
la porte, mais sa suite tombe aux plateformes o186 à o188 (rencontrées 6 s plus tôt dans leurs cycles de 5,3 à 7,4 s),
et aucune pause ne la remet en phase (le chemin de la meilleure course y est serré). Le gain demande de chercher **un
autre chemin** à travers les plateformes, depuis la porte ouverte plus tôt — ce que fait le tour suivant.

### Dans un entraînement

À chaque nouvelle meilleure course (avant un tour qui n'est pas celui d'une branche) :

1. ses attentes sont repérées et dites (le journal, l'onglet IA : « La meilleure course attend 6.1 s devant le
   récepteur o172 (section 3) : j'essaie Onde énergétique plus tôt, dès 25.192 s. ») ;
2. la plus longue (1 s au moins) qu'une touche abrège, pas déjà cherchée deux tours, est sondée et ses candidats faits ;
   un candidat qui finit plus tôt est vérifié tout de suite, et la course qui en sort étudiée à son tour ;
3. **le tour suivant cherche la section de la touche** au lieu du front (« Ce tour cherche la section 3, où la meilleure
   course attend 6.1 s devant le récepteur o172 (8 chemins avec le pouvoir plus tôt). » ; un conseil « Concentrer les
   essayeurs ici » passe avant) : **tous les essayeurs** sur cette section (pas de partage) ; **ses passes au faisceau**
   (le bandit du portefeuille, qui juge sur ce que les stratégies ont gagné ailleurs, ne lui en donnait qu'une en 10 min) ;
   les candidats proposés au faisceau comme les images de la meilleure course — joués, leurs états gardés à chaque
   génération, le faisceau partant d'eux ; leurs raccords rejoignent aussi le lot de l'assemblage ;
4. à la fin de ce tour, l'assemblage **cherche depuis les avances** (la recherche de 2.115, même éteinte ailleurs) ; et la
   plus grande arrivée en avance à la fin de la section (une demi-seconde au moins, jamais à travers un mur) qui n'a rien donné est **gardée par
   une branche** (le directeur l'engage au tour suivant, comme une avance des trajectoires) : les sections d'après
   cherchées depuis elle. L'attente n'est plus cherchée ; sinon, elle l'est au plus deux tours dans un entraînement ;
5. le front reprend où il était.

`--no-waits` éteint tout cela (pour comparer) ; `--waits-report` le fait sur la course de départ seule (`--waits-out`
écrit chaque candidat en replay). Rien ne change la simulation : ni `kSimulationVersion`, ni les empreintes.

### Ce que la mise au point a montré (`sylvanox_01`, graine 101)

Chaque étape mesurée contre le même bras sans les attentes, les deux lancés ensemble, comme le jeu les lance :

* **le tour sur la section 3 seul** (partage gardé, passes au bandit) : le faisceau passe la porte à 27,4 s (au lieu de
  32,2), atteint x 5 200 à 30,7 s, puis tombe aux plateformes ; 1:25.175 contre 1:25.483 (sa section 3 n'est plus
  attendue que 5,9 s) ;
* **le bandit** ne donnait au faisceau qu'une passe sur dix minutes (polissage et exploration avaient gagné quelques
  millisecondes ailleurs) : avec toutes les passes, le faisceau arrive au CP3 **6,3 s plus tôt** (somme des meilleures
  sections du lot 1:19.218), mais **dans un autre état** : 33 d'énergie de moins (la meilleure course se rechargeait
  pendant ses 6 s d'attente), les horloges des zones 3 et 4 décalées de 73 et 62 images ; la suite de la meilleure
  course ne s'y raccorde pas, et la recherche depuis l'avance (30 s) n'atteint le CP4 qu'avec 1,075 s d'avance (l'arène
  de la section 4 coûte l'énergie qui manque) ;
* **la branche** sur cette avance : la section 3 finie 6,433 s plus tôt, le tour suivant entraîne les sections 4 à 7
  depuis elle : **1:22.400** à 13,6 min, puis 1:22.358.

### Mesure des attentes (A/B)

Le protocole : `sylvanox_01` ANY%, depuis la course 1:25.567 (`ANY_PERCENT_receptor_wait.cprz`), chaque bras lancé comme
le jeu le lance (`--until-stopped --round 10 --threads 2 --portfolio --director --advice … --memory … --save-partial …`,
mémoire vide), 20 min, les deux bras d'une graine ensemble (deux `cosmic_tas` à la fois, 2 fils chacun, sur 4 cœurs) ;
A sans les attentes (`--no-waits`), B avec.

| Graine | A : meilleure course | B : meilleure course | ≤ 1:21.6 (A / B) | essais (A / B) | B : première course sans l'attente d'o172 |
|---|---|---|---|---|---|
| 101 | 1:25.483 | **1:22.358** | non / non | 1 256 642 / 1 152 503 | 13,6 min (1:22.400, la branche) |
| 102 | 1:25.517 | **1:21.308** | non / **oui** | 1 326 021 / 1 327 950 | 13,5 min (1:21.333, la branche) |
| 103 | **1:24.817** | 1:25.533 | non / non | 1 441 690 / 1 128 982 | 13,5 min (1:22.192, la branche), **refusée** : Nova passe à travers un solide à 81,1 s |
| 104 | 1:25.517 | **1:25.300** | non / non | 1 329 167 / 1 452 090 | aucune gardée : 1:23.817 (6,8 min) puis la branche (1:22.967 à 1:23.050), toutes **refusées** : à travers un solide à 34,283 s et 29,358 s |

Ce qui se lit, sans l'arranger :

* **Le tour sur l'attente trouve l'arrivée en avance à chaque graine** : la section 3 finie 6,4, 5,9, 5,1 et 6,3 s plus
  tôt que la meilleure course ; la suite de la meilleure course ne s'y raccorde jamais (autre énergie, autres horloges de
  zones), la recherche depuis l'avance non plus en 30 s (le CP4 atteint avec 1,050 s de retard, 3,133 s d'avance, 0,425 s
  de retard, 1,525 s d'avance, sans course plus rapide) ; **la branche** la convertit en 13,5 min : 1:22.400, 1:21.333,
  1:22.192 (et 1:22.967 sur un chemin refusé).
* **Sans les attentes**, aucune des quatre courses finales ne tire l'onde plus tôt : la meilleure course attend toujours
  devant o171 (5,1 s, 6,1 s, 5,9 s, 6,0 s). Le front n'atteint pas la section 3 en 20 min ; A 103 gagne 0,75 s par une
  branche de la section 1.
* **Graines 103 et 104 : des courses plus rapides refusées.** La branche de B 103 a trouvé 1:22.192, 1:22.175 puis
  1:22.167, refusées par le contrôle « jamais à travers un mur » (Nova dans un solide à 81,1 s) ; en 104, le tour sur
  l'attente a trouvé 1:23.817 (dans un solide à 34,283 s), et son arrivée en avance passait elle-même dans un solide
  (29,358 s) : les six courses de sa branche (1:22.967 à 1:23.050) refusées, un tour perdu. Rien n'est écrit, B reste à
  1:25.533 et 1:25.300. Le contrôle a fait son travail ; le défaut de physique qu'il attrape, dans la section 3 (les bras
  A en butent aussi : leurs branches refusées à 35,6, 35,75 et 36,3 s), reste à corriger dans le jeu. **Depuis cette
  mesure** (non remesuré) : une arrivée en avance dont le chemin passe dans un solide n'est plus donnée à une branche (la
  branche garde son début tel quel : toutes ses courses seraient refusées), la suivante l'est.
* **Le coût** : un tour de 10 min sur la section de l'attente au lieu du front, puis un tour de branche ; l'étude d'une
  meilleure course, 11 s (une fois par meilleure course). Les essais comptés de B : −8,3 %, +0,1 %, −21,7 % et +9,2 %.
* **Par défaut : allumé** (`--no-waits` l'éteint) : sur quatre graines, la meilleure course de B est plus rapide de
  3,125 s, 4,209 s et 0,217 s, plus lente de 0,716 s une fois (sa course de 1:22.192 refusée) : −1,7 s en moyenne ; une
  course sous 1:21.6 sur quatre (1:21.308) au lieu d'aucune. Le hasard reste grand (l'écart entre deux graines d'un même
  bras va jusqu'à 4,2 s), mais il ne décide plus seul si l'onde est tirée tôt : avec les attentes, chaque graine l'a
  trouvé au premier tour.

**Un deuxième niveau : `pyralis_04` en partant de rien** (le récepteur o81 qu'allume un tir chargé, sa porte o80 fermée
de nouveau 5,5 s après). Les deux bras ensemble (graine 201, sans course de départ) : la **première course entière à
1,4 min** dans les deux (1:36.200 ; le diagnostic de 2.116 n'en trouvait aucune en 15 à 20 min : le tir chargé de
2.116 l'a débloquée), 1:35.850 et 1:36.008 au bout du premier tour (10 min, arrêtés là). Les attentes n'y changent
rien, et le disent : la course tire le récepteur en chemin (aucune attente devant lui) ; les seules attentes trouvées
sont trois plateformes mobiles de 0,8 s (o59, o119, o121), dites dans le journal (« Attente : la meilleure course
attend 0.783 s … : plateforme mobile o59 ») ; sous une seconde, ni pensée ni tour. La sonde des tirs chargés (la plus
petite charge, la charge pleine) n'y a donc pas encore été mesurée sur une vraie attente.

## Le planificateur d'arène (2.119)

`tools/tas/Arena.h`. **Le constat** (`cosmic_tas --arena-report`, sur la meilleure course d'un entraînement de 2.116 de
`sylvanox_03`, 1:31.975, faite de rien) : l'arène o201 de la section 3 (trois vagues de 5, 4 et 5 ennemis, 58 PV, dont 20
de volants qui restent 200 px au-dessus de son sol) garde ses portes fermées **35,567 s** (de 18,350 à 53,917 s : la
section 3 entière dure 47,3 s). Ses vagues durent 12,0, 4,5 et 17,2 s, plus deux pauses de 0,9 s que l'arène impose.
Dans ces 35,6 s :

* **22,1 s** par tranches d'une demi-seconde ou plus où aucun ennemi ne perd de santé ;
* **18,9 s** sans assez d'énergie pour une onde (10) : Nova entre dans l'arène avec 3 d'énergie (dépensée en dashs pour
  y arriver), et chaque dépense remet à zéro l'attente de 0,7 s avant la régénération ;
* 8 attaques et 36 pouvoirs en tout, aucun cœur perdu.

Une autre course de la même mesure (1:38.825) : 38,7 s dans o201, dont 28,5 s sans coup porté. Le boss de la section 6
(o372, la Sentinelle Prime, 80 PV) : 19,8 s, dont 11,5 s sans coup porté. Sur `sylvanox_01` (la course des tests,
1:18.867), l'arène o222 (deux vagues de 3, 25 PV) prend 8,9 s, dont 4,9 s sans coup porté.

**Ce qui manquait.** Les coups du faisceau sont tirés au hasard (une direction, un saut, parfois une touche). Un tir de
l'onde vers le haut et de côté — ce qu'il faut contre les volants — demande la touche du pouvoir, une direction et Haut à
la même image : environ un coup sur trois cents. Rien ne disait quel ennemi viser d'abord, où attendre la vague suivante,
ni quand garder l'énergie pour un tir.

### Les arènes d'une course

`studyArenas` (la course rejouée une fois depuis le chargement, image par image) : pour chaque zone de combat, l'image où
ses portes se ferment et celle où elles s'ouvrent, chaque vague (ses ennemis éveillés, le dernier vaincu), l'ordre des
victoires, et où passe le temps : les pauses entre les vagues, les tranches d'au moins 0,5 s **sans coup porté**, sans
touche qui frappe, **à court d'énergie** (moins que le tir le moins cher porté), l'énergie à l'entrée, au plus bas et à
la sortie, les cœurs perdus, les attaques et les pouvoirs, et pour un boss chaque changement de phase.

### Le combat planifié

`ArenaPlanner` : un contrôleur joué dans le **vrai monde** (jamais une copie : les ennemis, leurs coups et leurs vols sont
ceux du jeu), image par image, depuis un état où une arène combat. À chaque image :

* **la cible**, parmi les ennemis de la vague en cours, selon un **ordre** : le plus proche, le plus faible, les volants
  d'abord, ceux qui marchent d'abord, de gauche à droite, de droite à gauche ; gardée tant qu'elle vit (sauf une bien
  meilleure) ;
* **le chemin** vers elle : contre un ennemi qui marche, jusqu'à la portée de l'attaque, jamais contre son corps (il
  blesse) ; sous un volant hors de portée, au plus près sous lui ou sur une de ses diagonales (là où un tir le rencontre) ;
  un saut vers une cible au-dessus, ou contre ce qui arrête Nova ; entre deux vagues, là où la suivante apparaît (le
  premier ennemi que l'ordre prendrait) ;
* **frapper** quand la boîte de la cible est dans la portée de l'attaque (devant, au-dessus, au-dessous en l'air), là où
  les deux seront quand le coup porte ;
* **tirer** : un pouvoir qui blesse avec une vitesse et une portée (l'onde…), dans celle des huit directions du stick dont
  le tir rencontre un ennemi le plus tôt (son vol, le mouvement de l'ennemi, aucun solide entre eux), si l'énergie garde la
  réserve de l'ordre ;
* **le dash** dans un ennemi à sa hauteur (il blesse, et rien ne blesse Nova pendant), ou vers une cible lointaine s'il
  reste de quoi tirer ;
* **esquiver** un tir ennemi ou un corps qui la toucherait dans 0,22 s : le dash à travers, sinon un saut par-dessus ce qui
  vient bas, sinon un pas de côté ;
* **l'énergie** : à court, l'orbe d'énergie le plus proche (260 px au plus).

Un plan par ordre, plus le plus proche sans dash et le plus proche avec une réserve de 30 d'énergie : huit plans. Un plan
où Nova meurt est coupé une seconde avant, là où elle a encore plus d'un cœur (jeté s'il n'a rien fait) ; les trois qui
vident l'arène le plus tôt (un cœur perdu compte 30 images) sont gardés, sinon ceux qui laissent le moins d'ennemis.
Rien n'y est propre à un niveau, un ennemi ou un pouvoir : un tir est un pouvoir qui a des dégâts, une vitesse et une
portée ; un dash, un pouvoir au comportement « dash ».

Depuis la fermeture des portes de o201 dans la course 1:31.975 (`--arena-report`, 0,1 à 0,2 s de calcul par plan) : le plus
faible d'abord la vide en **32,700 s** (2 cœurs perdus ; la course : 35,567 s), le plus proche en 35,017 s, de gauche à
droite en 38,133 s, les volants d'abord en 38,508 s ; la première vague en 6,5 s au lieu de 12,0 s, mais la deuxième en 9,0 s
au lieu de 4,5 s. Le contrôleur seul ne vaut donc pas un faisceau : il lui donne des **départs**. Contre la Sentinelle
Prime (80 PV) il ne finit pas : coupé avant sa mort, 42 PV debout.

### Dans la recherche

* **Les coups visés** (`ArenaPlanner::aims`, `SearchOptions::arenaMoves`) : dans un état où une arène combat, les touches
  qui blessent maintenant — l'attaque à portée, chaque tir qui rencontre un ennemi (le plus tôt par direction), un dash dans
  un ennemi à sa hauteur —, quatre au plus, chacun un coup du faisceau (le stick visé pour l'appui, puis vers l'ennemi), à la
  place d'autant de coups au hasard.
* **Les plans** (`SearchOptions::arenaPlans`) : quand le meilleur état du faisceau combat, les plans du contrôleur depuis
  lui — au début d'une section qui commence dans le combat, puis quand un ennemi tombe (six générations au moins après les
  derniers), ou toutes les vingt-quatre générations ; trois plans au plus en cours, 24 appels au plus par section —, proposés
  comme ceux du planificateur : joués dans le vrai jeu, leurs états gardés **sur leur mérite**, le faisceau part d'eux.
* Une arrivée dont le chemin passe par un plan ou un coup visé a pour source `arena` (« planificateur d'arène » : « Trouvé
  par », la courbe, la candidate). Le journal compte : « Planificateur d'arène : n appels, n plans (n vident l'arène), n
  gardés par les faisceaux, … ; n coups visés essayés ».

**Chaque partie seule** (`--arena-search` : la section 3 de `sylvanox_03` cherchée depuis la fermeture des portes de o201
dans la course 1:31.975, sans meilleure course à suivre, 1,5 min sur 2 fils ; la fin de la section, au chrono ; la course :
54,992 s) :

| Graine | sans (`--no-arena`) | coups visés seuls | plans seuls | les deux |
|---|---|---|---|---|
| 1 | 60,867 s | 49,992 s | 53,267 s | 49,808 s |
| 2 | 57,725 s | 48,067 s | 56,875 s | 49,267 s |
| 3 | 61,008 s | 47,458 s | 48,683 s | **45,500 s** |
| moyenne | 59,867 s | 48,506 s | 52,942 s | **48,192 s** |

Sur `sylvanox_01` (la course des tests, graine 1, les deux bras ensemble) : o222 vidée en **6,542 s** au lieu de 9,683 s
(1 min ; la section 4 finie à 41,017 s au lieu de 44,450 s) ; le boss o351 en 15,692 s au lieu de 16,925 s (1,5 min), mais
la section 6 finie à 72,942 s au lieu de 71,792 s (le chemin après le combat).

### Dans un entraînement

À chaque nouvelle meilleure course, quand aucune attente ne demande le tour (les attentes d'abord) : ses arènes étudiées
et dites (le journal, l'onglet IA : « La meilleure course passe 35.6 s dans l'arène o201 (section 3, 14 ennemis), dont
18.9 s sans assez d'énergie pour un tir ; le combat planifié (le plus faible d'abord) la vide en 32.7 s. ») ; le combat
planifié depuis la fermeture des portes de chacune ; pour chaque plan qui la vide, la suite de la meilleure course reprise
après (là où Nova est le plus près de son état) : une course plus rapide est vérifiée aussitôt (« Arène o201 vidée en … au
lieu de … par le combat planifié : la course finit en …, je la vérifie. ») ; sinon, quand le plan la vide 0,5 s plus tôt au
moins, **le tour suivant cherche la section de l'arène** comme celui d'une attente : tous les essayeurs sur elle, les plans
proposés au faisceau comme des pistes depuis l'état de la meilleure course, l'arrivée en avance portée par une branche ;
deux tours au plus par arène. La fenêtre « À propos » (le front, le glossaire : « Combat planifié ») le dit.

Essayé sur la course 1:31.975 (un entraînement de 4 min, tours de 1,5 min) : le combat planifié la vide en 32,7 s au lieu de
35,6 s, la suite de la meilleure course reprise après ne finit pas plus tôt, et le tour suivant cherche la section 3 avec
ses trois plans (pensées « arena_seen », « arena_focus »).

### Mesure du planificateur d'arène (A/B)

Le protocole de 2.118 : chaque bras lancé comme le jeu le lance (`--until-stopped --round 10 --threads 2 --portfolio
--director --advice … --memory … --save-partial …`, mémoire vide), **20 min**, les deux bras d'une graine ensemble (deux
`cosmic_tas` à la fois, 2 fils chacun, sur 4 cœurs) ; A sans le planificateur (`--no-arena`), B avec. `sylvanox_03` ANY%
**de rien** (aucune course de cette simulation n'existe : la première phase, puis le front).

| Graine | A : meilleure course | B : meilleure course | première course (A / B) | o201 dans la meilleure (A / B) | o372, le boss (A / B) | CP3 (A / B) | essais (A / B) |
|---|---|---|---|---|---|---|---|
| 1 | 1:47.200 | **1:25.692** | 1:47.208 à 7,1 min / 1:25.942 à 6,9 min | 45,067 / **26,417 s** | 23,867 / 20,433 s | 64,858 / 45,742 s | 1 212 076 / 1 185 619 |
| 2 | 1:43.958 | **1:26.558** | 1:44.375 à 6,5 min / 1:26.717 à 4,7 min | 42,508 / **26,150 s** | 24,658 / 20,417 s | 62,300 / 46,825 s | 1 373 619 / 1 280 531 |
| 3 | 1:44.450 | **1:24.400** | 1:44.458 à 6,3 min / 1:24.575 à 6,3 min | 49,900 / **26,208 s** | 18,467 / 19,892 s | 69,858 / 46,592 s | 1 341 780 / 1 358 269 |
| moyenne | 1:45.203 | **1:25.550** | — | 45,825 / **26,258 s** | 22,331 / 20,247 s | 65,672 / 46,386 s | — |

Ce qui se lit, sans l'arranger :

* **B gagne aux trois graines, de 17,4 à 21,5 s (19,65 s en moyenne)**, et presque tout le gain est dans l'arène o201 :
  26,2 à 26,4 s au lieu de 42,5 à 49,9 s (19,6 s en moyenne) ; le boss o372 gagne 3,4 et 4,2 s aux graines 1 et 2, en perd
  1,4 à la graine 3. Les trois courses de B battent aussi la meilleure course du diagnostic de 2.116 (1:31.975 en 24 min).
* La première course arrive au même moment ou plus tôt (4,7 à 6,9 min contre 6,3 à 7,1 min) : la section 3 du premier tour
  finit dans les deux bras, mais celle de B arrive au CP3 15,5 à 23,3 s plus tôt.
* **Les tours sur une arène n'ont pas servi** : dans les trois entraînements B, le combat planifié depuis la fermeture des
  portes de la meilleure course (26,2 à 26,4 s) ne vide pas l'arène dans son horizon (1,25 fois le temps de la course) : aucun
  tour sur la section 3, le front a continué. Le gain vient de la recherche elle-même (les coups visés surtout, et les plans
  — voir « Chaque partie seule »). Le coût : 2 à 7 % d'essais en moins à la graine 1 et 2, 1 % de plus à la graine 3.
**Un deuxième niveau : `confins_01` de rien** (Pyrrhax, 760 PV, huit phases, une seule vie, un seul tronçon : le
diagnostic de 2.116 n'y trouvait aucune course en 12 à 20 min). Le même protocole, trois graines ; « boss » : la phase la
plus loin que le journal montre (tous les 25 générations du premier fil), 8 quand il tombe.

| Graine | A : meilleure course | B : meilleure course | première course (A / B) | boss (A / B) | essais (A / B) |
|---|---|---|---|---|---|
| 1 | aucune | **7:42.467** | — / 7:42.692 à 10,0 min | 7,54 / 8 | 7 991 108 / 5 898 547 |
| 2 | 8:18.500 | **7:15.592** | 8:18.500 à 10,0 min / 7:15.625 à 9,7 min | 8 / 8 | 6 641 388 / 5 848 607 |
| 3 | aucune | aucune | — / — | 7,13 / 7,81 | 7 697 832 / 7 929 778 |

* **Les premières courses de `confins_01` sous la simulation 22** : B en trouve à deux graines sur trois (7:42.467 et
  7:15.592), A à une (8:18.500, 62,9 s plus lente que celle de B à la même graine). La troisième graine ne finit dans aucun bras
  (B plus loin : 7,81 phases contre 7,13).
* Le combat y est presque tout : dans la course 7:42.467, les portes de l'arène o87 se ferment à 6,5 s et s'ouvrent à
  459,8 s ; **371 s** sans coup porté (Pyrrhax vole à 250 px de Nova, ses phases changent toutes les 40 à 77 s). Le combat
  planifié, lui, n'y tient pas : depuis la fermeture des portes, ses huit plans sont coupés avant la mort de Nova après 18 s
  (8 PV pris sur 760). Le faisceau garde des états de ces plans (14 au deuxième tour de la graine 1), et il a ses coups
  visés ; la part de chacun n'est pas mesurée sur ce niveau.
* Le choix des pouvoirs (quatre emplacements : le dash, le grappin, le planeur et le tir chargé au départ, quinze tablettes
  avant l'arène) reste celui du faisceau.
* **Par défaut : allumé** (`--no-arena` l'éteint) : il gagne sur les deux niveaux, à chaque graine où une course existe.

`--no-arena` éteint tout (pour comparer) ; `--no-arena-plans`, `--no-arena-moves` une partie. Rien ne change la
simulation : ni `kSimulationVersion`, ni les empreintes.

## Les plateformes et l'horloge des zones (2.120)

`tools/tas/Platform.h`. Depuis la [simulation 22](#simulation-22-2112--chaque-zone-se-joue-à-son-heure), les plateformes
mobiles, les lasers et les patrouilles d'une zone restent tels que placés jusqu'à ce qu'un joueur passe à moins de
1 056 × 608 px de son point de contrôle ou d'un de ses éléments, puis vivent sur **l'horloge de la zone** (les images depuis
ce réveil). Où est une plateforme quand Nova y arrive dépend donc du temps qu'elle a mis **depuis le réveil de sa zone**, pas
du chrono du niveau : une amélioration faite entre le réveil et les plateformes (la porte o171 ouverte 6 s plus tôt, une
arène vidée plus vite) les fait rencontrer à un autre moment de leurs cycles, et la suite de la meilleure course, jouée de
là, les manque ou tombe.

### Ce que la mesure a montré d'abord

`--platform-report` (`studyPlatforms`) : pour chaque zone qui a des plateformes, le **passage** de la course (ses pieds
dans les balayages des plateformes, 64 px de chaque côté, 128 au-dessus et tout ce qui est dessous ; depuis l'endroit où
elle s'arrête pour attendre la première quand elle le fait), et dedans : le temps **à attendre** (debout au sol, immobile),
**tombée ou à remonter** (sa progression à 48 px ou plus sous la plus loin atteinte), **portée** (sur une plateforme), **sans
avancer** (les tranches d'une demi-seconde ou plus où la progression la plus loin gagne moins de 24 px : l'attente sur une
plateforme aussi) ; chaque embarquement avec **l'horloge de sa zone** et la phase de la plateforme dans son cycle. Le temps
**perdu** : le plus grand de « sans avancer » et de « attendre + tombée ».

Deux lots, faits pour cette mesure : un entraînement de 20 min de `sylvanox_01` depuis la course 1:25.567 des tests (2.118 :
`ANY_PERCENT_receptor_wait.cprz`), et un de `pyralis_04` de rien (dix plateformes, deux qui attendent Nova, quatre lasers :
première course 1:34.067 à 1,4 min, 1:30.025 au bout des 20 min) ; `--no-platforms --assembly-dump`, 2 fils chacun, les deux
ensemble.

| Course | passages | temps aux plateformes | perdu | où |
|---|---|---|---|---|
| `sylvanox_01`, 1:18.867 (les tests) | 3 | 4,375 s | **0** | o186, o187, o188 pris sans attendre (section 3) |
| `sylvanox_01`, 1:25.567 (la course de départ) | 3 | 6,317 s | 1,067 s | section 5 (zone 4 : l'ascenseur o266, le laser o274), dont 0,308 s tombée |
| `sylvanox_01`, 1:15.008 (la meilleure du lot) | 3 | 6,450 s | 1,058 s | la même |
| `sylvanox_01`, les six candidats de l'attente (2.118 : l'onde tirée à 25,2 s, la suite de la meilleure course reprise après la porte) | 4 à 6 | 9,7 à 11,6 s | **7,0 à 7,7 s** | section 3, dont 4,37 s tombée |
| `pyralis_04`, 1:30.025 (la meilleure du lot) | 3 | 11,933 s | 2,150 s | 0,69 s debout avant o20 et 0,38 s avant o21 (section 1), 1,07 s sans avancer sur l'ascenseur o59 (section 2), 0,39 s avant o121 (section 3) |

Les 29 courses entières du lot de `pyralis_04` ont le même arrêt de 1,06 s sur l'ascenseur o59 : elles partagent ces sections. Dans le tour
de `sylvanox_01` sur l'attente (la section 3 cherchée après la porte ouverte 6 s plus tôt), le meilleur état du faisceau est
**sous les plateformes** à 30,6-30,7 s dans chacune des quatre premières passes (pieds à (4990, 847), (5132, 783),
(5256, 873), (5275, 874) ; leur dessus est à y 704-768) et n'atteint le CP3 qu'à 37,6-38,6 s, contre 31,1 s pour la course
1:18.867 ; les arrivées finales de la section (le lot) les passent en 3,1 à 3,7 s, sans rien perdre.

**Les raccords** (`--platform-joins`, `clockJoins` : à chaque point de passage, l'arrivée d'une course plus tôt qu'une autre,
puis la suite de l'autre, reprise à ± 2 images et là où Nova y était le plus près ; 8 courses de `sylvanox_01` : les trois
ci-dessus, 1:23.350, deux arrivées en avance au CP3, une au CP5, un candidat de l'attente) : **38 raccords**, 8 finissent
plus tôt que la course de la suite (2 plus tôt que les deux courses : −0,808 s, le début de 1:18.867 jusqu'au CP5 puis la
suite de 1:25.567 ; −0,008 s), 30 non :

* **2 par les horloges seules** (Nova à 0 px, 10 px/s, 41 d'énergie de plus ; la zone 4 éveillée 267 images de moins), 28 par
  Nova et les horloges ensemble, aucun par Nova seule ; **37 raccords sur 38** arrivent avec d'autres horloges de zones ;
* l'écart d'horloge va de 12 à 362 images, contre des périodes de 312 à 888 images : de 2 % à 99 % d'une période, sans
  rien de régulier ;
* **une pause qui remet la zone en phase** (l'écart, ou l'écart modulo la période de chaque cycle de la zone, plus courte que
  l'avance) : essayée sur chaque raccord qui ne finit pas, elle en sauve **un sur 30** (au CP3, 211 images de pause : 85,517 s
  au lieu de 85,567 s ; 1,775 s d'avance mangées à 0,05 s près), jamais une course plus rapide que les deux. Les plateformes
  d'une zone n'ont pas la même période (o186 7,4 s, o187 5,26 s, o188 6,76 s) : aucune pause ne les remet toutes en phase,
  sauf l'avance entière.

**Le réveil.** La zone 2 de `sylvanox_01` s'éveille à 18,16-18,38 s dans toutes ces courses, quand Nova passe à 1 056 px du
CP2 (x ≈ 2 770, dans la section 2) ; o186 est pris 10,6 s (1:18.867) à 17,1 s (1:25.567) plus tard : la phase à
l'embarquement est le temps passé entre le réveil et les plateformes (la porte o171, son récepteur), pas l'instant du réveil,
qui se fait au même endroit sur toutes les routes. Choisir « quand réveiller la zone » revient à aller plus ou moins vite
entre le réveil et les plateformes : ce que la recherche fait déjà.

**Les plans du planificateur dans le vrai jeu** (`--platform-plans`, depuis l'état de la course une seconde avant le passage, à
son entrée, et une demi-seconde avant sa première chute ; trois plans chacun, joués jusqu'à ce qu'ils soient aussi loin sur le
parcours que la course à la fin du passage) :

* **deux candidats de l'attente** qui tombent (quatre passages chacun : ils tombent, réapparaissent et retombent) : depuis
  19 des 24 départs, le meilleur plan passe **1,18 à 2,26 s plus tôt** que le candidat ; les 5 autres partent d'un état
  déjà mal engagé (en l'air au-dessus du vide, ou trop tôt pour la plateforme) ;
* **`pyralis_04`, l'ascenseur o59** : depuis l'entrée du passage, **1,32 s plus tôt** (13,250 s au lieu de 14,567 s) ;
* les autres passages des meilleures courses : rien (−0,08 à +0,12 s à la section 5 de `sylvanox_01`, l'attente y est celle
  de l'ascenseur et du laser) ; aux sections 1 et 3 de `pyralis_04`, aucun plan ne passe (le faisceau de la copie meurt).
* Centrer la copie sur les plateformes plutôt que sur Nova n'a changé aucun plan (à ces endroits, les plateformes sont déjà
  à moins de 720 px de Nova) ; garder deux corps debout en a changé (section 3 de `pyralis_04` : à 22 px de passer, au lieu
  d'un faisceau mort ; ailleurs parfois plus lent) ; éviter les lasers dans la copie n'a rien donné.

Ce qui en sort : **le temps perdu aux plateformes l'est surtout par la recherche elle-même, quand une amélioration plus tôt
change leur phase** (les candidats de l'attente : 7 s ; les passes du tour sur l'attente : 6 s), bien plus que dans les
meilleures courses (1 à 2 s, qu'aucun plan ne rattrape sauf à l'ascenseur de `pyralis_04`) ; les plans du planificateur
passent mieux, **depuis un état au sol avant le vide** — le planificateur de la recherche part du meilleur état du faisceau,
souvent déjà en l'air au-dessus du vide ; et remettre un raccord en phase par une pause ne sauve presque rien.

### Les plans d'embarquement

**Le planificateur d'embarquement** (`BoardingPlanner`) : le planificateur de la recherche (`tools/tas/Planner.h` :
la copie légère de Nova, `BodySim`, contre la copie du niveau, `Terrain`), avec deux différences.

* **La copie centrée sur les plateformes**, pas sur Nova : `Terrain` place chaque plateforme mobile là où **l'horloge de
  sa zone** la mettra à chaque pas (la prédiction exacte de son entité : `MovingPlatformEntity::predict`, son arithmétique
  même), mais seulement dans une fenêtre de 1 440 × 1 200 px autour du point qu'on lui donne ; au-delà, une plateforme
  reste où elle est. Le planificateur ordinaire centre cette fenêtre sur Nova ; celui d'embarquement la centre sur
  **la zone de plateformes** (les balayages de ses plateformes, 64 px de chaque côté, 128 au-dessus) : toutes ses
  plateformes sont prévues, même celles que Nova n'a pas encore approchées. Il ne planifie que quand la zone est
  **éveillée** (endormie, ses plateformes restent où elles sont jusqu'au réveil, ce que la copie ne sait pas).
* **Attendre est permis** : le faisceau de la copie classe ses états par la distance au but ; un corps qui attend une
  plateforme ne s'en rapproche pas, et ceux qui sautent en avant passent devant lui jusqu'à leur chute. Chaque appel
  planifie deux fois : comme le planificateur de la recherche (trois plans), puis avec deux corps debout au sol gardés dans
  le faisceau en plus des meilleurs (`PlanBudget::still`, la moitié du faisceau : son meilleur plan, s'il est autre).

**Dans la recherche** (`SearchOptions::platformPlans`, **éteint par défaut**, `--platforms` l'allume : la mesure plus bas) :
quand le faisceau est dans une zone de plateformes ou à moins de 360 px (ou dessous : tombé), sa zone éveillée, les plans
d'embarquement depuis **son meilleur état debout au sol** (une plateforme comprise ; sinon son meilleur état), vers la fin
de la section, toutes les 8 générations au plus, 16 appels au plus par section, 4 en cours au plus ; joués dans le vrai jeu
comme les plans du planificateur, leurs états gardés **sur leur mérite**, le faisceau partant d'eux. Une arrivée dont le chemin passe par l'un d'eux a pour source `platform` (« plans
d'embarquement »). Le journal : « Plans d'embarquement : n appels, n plans (n arrivent dans la copie), n gardés par les
faisceaux, n arrivés au bout de leur section, n sections gagnées ».

**Dans un entraînement** (avec `--platform-rounds`, **éteint par défaut** : la mesure ci-dessous), à chaque nouvelle
meilleure course, quand ni une attente ni une arène ne demandent le tour : ses passages aux plateformes (`studyPlatforms`) sont dits (journal ; l'onglet IA : « La meilleure course perd 2.7 s aux
plateformes mobiles de la section 3 (0.4 s à les attendre, 2.3 s tombée ou à remonter). ») ; pour le passage qui perd le
plus (0,5 s au moins), les plans d'embarquement depuis l'état de la meilleure course une seconde avant le passage, à son
entrée et une demi-seconde avant sa première chute ; chaque plan joué dans le vrai jeu : là où il est aussi loin sur le
parcours que la course à la fin du passage, la suite de la meilleure course reprise (là où Nova est le plus près de son
état) ; une course plus rapide est vérifiée aussitôt (source `platform`, pensée « platform_gain ») ; sinon, quand un plan
passe les plateformes 0,5 s plus tôt au moins, **le tour suivant cherche cette section** comme pour une attente : tous les
essayeurs, les plans proposés au faisceau comme des pistes, l'arrivée en avance portée par une branche (pensée
« platform_focus ») ; deux tours au plus par passage.

### Mesure des plans d'embarquement (A/B)

Le protocole de 2.118 et 2.119 : chaque bras lancé comme le jeu le lance (`--until-stopped --round 10 --threads 2 --portfolio
--director --advice … --memory … --save-partial …`, mémoire vide), **20 min**, les deux bras d'une graine ensemble (deux
`cosmic_tas` à la fois, 2 fils chacun, sur 4 cœurs) ; A sans les plans d'embarquement (`--no-platforms`), B avec.
`sylvanox_01` depuis la course 1:25.567 (le protocole de 2.118 : la porte o171 ouverte 6 s plus tôt change la phase des
plateformes de la section 3) ; `pyralis_04` depuis la course 1:30.025 du lot ci-dessus.

**Première mesure : tout allumé** (B : les plans dans le faisceau **et** le tour sur le passage où la meilleure course perd
du temps). « Section 3 » : son temps sur la meilleure course (les plateformes o186 à o188) ; « premier gain » : quand le
tour sur l'attente (2.118) trouve sa première course plus rapide que celle de départ ; « plans » : appels, plans, gardés
par les faisceaux, sections gagnées.

| Graine | A : meilleure course | B : meilleure course | B − A | section 3 (A / B) | premier gain (A / B) | plans de B | essais (A / B) |
|---|---|---|---|---|---|---|---|
| `sylvanox_01` 401 | 1:18.092 | **1:16.658** | −1,434 s | 8,750 / 8,450 s | 446 / **50 s** | 112, 370, 144, 3 | 1 613 999 / 1 585 823 |
| `sylvanox_01` 402 | 1:16.567 | **1:15.325** | −1,242 s | 9,517 / 8,850 s | 524 / **68 s** | 98, 334, 136, 1 | 1 585 339 / 1 487 233 |
| `sylvanox_01` 403 | **1:14.625** | 1:23.908 | +9,283 s | 8,617 / 13,500 s | 98 / 346 s | 105, 357, 168, 0 | 1 764 771 / 1 659 872 |
| `pyralis_04` 411 | **1:27.450** | 1:30.025 | +2,575 s | — | — | 171, 630, 356, 2 | 3 799 048 / 3 050 001 |
| `pyralis_04` 412 | **1:25.475** | 1:30.017 | +4,542 s | — | — | 188, 714, 421, 2 | 3 926 786 / 2 870 642 |
| `pyralis_04` 413 | 1:28.292 | **1:27.692** | −0,600 s | — | — | 146, 558, 357, 0 | 2 196 062 / 3 884 713 |

Ce qui se lit, sans l'arranger :

* **Sur `sylvanox_01`, les plans d'embarquement font passer les plateformes juste après la porte ouverte plus tôt** : dans
  le tour sur l'attente (2.118), B trouve sa première course plus rapide en **50 et 68 s** aux graines 401 et 402 (A : 446 et
  524 s), une section gagnée par un plan à la graine 401 ; la section 3 de sa meilleure course est 0,3 et 0,7 s plus courte.
  Ensuite les deux bras font la même chose (la branche portée sur l'avance de la section 3 : 6,4 à 6,8 s) et B finit 1,43 et
  1,24 s devant. À la graine 403, la branche de B trouve **1:17.175, refusée** (« Nova passe à travers un solide à
  75,792 s » : le défaut de physique que 2.118 a déjà rencontré, que le contrôle « jamais à travers un mur » arrête) : B reste
  à 1:23.908, 9,3 s derrière A. Le tour sur les plateformes ne s'est jamais lancé sur ce niveau en 20 min (l'attente, puis la
  branche, passent avant ; à la graine 401, il partait à la 20ᵉ minute, sur l'ascenseur de la section 5, ses plans 1,075 s
  plus tôt que la course).
* **Sur `pyralis_04`, le tour sur les plateformes coûte** : à chaque graine, B le donne à l'ascenseur o59 de la section 2 (un
  plan y passe 1,3 à 1,6 s plus tôt) ; tous les essayeurs y finissent la section 1,1 à 1,4 s plus tôt, mais la suite de la
  meilleure course ne s'y raccorde pas, et la branche qui porte l'avance finit 7 s plus lente (1:37.225 à 411, 1:32.692 à
  412) en un tour. Pendant ce temps, A cherche la section 1 avec le partage des essayeurs, dont l'autre section, le boss de
  la section 5 : c'est là que viennent ses gains (2,3 à 4,5 s). Ce tour est donc **éteint par défaut** (`--platform-rounds`
  l'allume).
* **Le coût** des plans dans le faisceau : 10 à 12 s de planification par entraînement de 20 min sur `sylvanox_01`, 57 à 74 s
  sur `pyralis_04` (dix plateformes, souvent près de Nova) ; les essais comptés de B : −2 à −7 % sur `sylvanox_01`.

Le temps **perdu aux plateformes** (`--platform-report`) par la meilleure course de chaque bras à la fin : `sylvanox_01`
401 : A 1,083 s / B 0,942 s ; 402 : 1,700 / 0,892 s ; 403 : 0,742 / 3,458 s (la course 1:23.908 du tour sur l'attente) ;
`pyralis_04` : A 1,458 s aux trois graines, B 2,150 s (la course de départ ; la section 2 reste à 7,583 s dans les six
meilleures courses).

**Deuxième mesure : les plans dans le faisceau seuls** (B : `--no-platform-rounds` dans le binaire de la mesure, ce qui est
devenu `--platforms`), sur `pyralis_04`, les trois mêmes graines, les deux bras ensemble de nouveau (les bras A refaits
donnent les mêmes temps qu'à la première mesure : la recherche est déterministe pour une graine et un nombre d'essayeurs).
« Sections 1 / 2 » : leurs temps sur la meilleure course (les plateformes o18 à o21 ; les ascenseurs o58 à o61).

| Graine | A : meilleure course | B : meilleure course | B − A | sections 1 / 2 (A) | sections 1 / 2 (B) | perdu aux plateformes (A / B) | plans de B | essais (A / B) |
|---|---|---|---|---|---|---|---|---|
| 411 | 1:27.450 | 1:27.450 | 0 | 9,825 / 7,583 s | 9,825 / 7,583 s | 1,458 / 1,458 s | 85, 297, 128, 0 | 3 896 117 / 3 881 151 |
| 412 | **1:25.475** | 1:26.017 | +0,542 s | 9,825 / 7,583 s | 9,800 / 7,583 s | 1,458 / 1,458 s | 87, 311, 145, 0 | 3 737 748 / 3 779 471 |
| 413 | 1:28.292 | **1:27.683** | −0,609 s | 9,800 / 7,575 s | **9,692 / 7,183 s** | 1,458 / **0,400 s** | 66, 231, 94, 2 | 2 061 326 / 2 121 004 |

* À la graine 413, deux sections gagnées par un plan : l'arrêt de 1,07 s sur l'ascenseur o59 disparaît (la section 2 en
  7,183 s au lieu de 7,575 s), B passe le CP4 0,57 s devant A et finit 0,61 s devant. Le même bras a trouvé **1:23.892**,
  refusée (Nova à travers un solide à 34,683 s ; A a aussi quatre courses refusées, à travers un solide, à cette graine).
  À 411 les deux bras font exactement la même course ; à 412, B perd 0,54 s au boss (section 5), pas aux plateformes.
* En moyenne B − A : **−0,02 s** (une graine gagnée, une perdue, une égale). Coût : 12 à 17 s de planification par
  entraînement de 20 min.

**Par défaut : éteint.** Les plans gagnent quand une amélioration plus tôt change la phase des plateformes (`sylvanox_01`
401 et 402 : la première course plus rapide du tour sur l'attente en 50 et 68 s au lieu de 446 et 524 s ; `pyralis_04` 413 :
l'ascenseur), mais en moyenne : **+2,20 s** sur `sylvanox_01` (une branche refusée à la graine 403), **+2,17 s** sur
`pyralis_04` avec le tour sur les plateformes, **−0,02 s** sans lui. Ils ne gagnent pas en moyenne : `--platforms` les allume
(dans le faisceau), `--platform-rounds` avec le tour. `--platform-report` (l'étude, les raccords, les plans joués) reste
l'outil de la mesure. Rien ne change la simulation : ni `kSimulationVersion`, ni les empreintes.

**Ce qui n'a pas été construit, et pourquoi** : un **plancher qui compte les plateformes à attendre** (il faudrait prouver
qu'aucun chemin ne passe sans une plateforme, et l'attente dépend de l'état d'arrivée ; et le plancher n'a pas changé la
recherche en 2.111.1) ; **choisir quand réveiller une zone** (le réveil se fait au même endroit sur toutes les routes,
ci-dessus) ; **le raccord remis en phase par une pause** dans l'assemblage (un raccord sauvé sur 30). La copie du
planificateur ne sait pas encore qu'une zone endormie ne bouge pas (`Terrain` fait bouger ses plateformes dès qu'elles sont à
moins de 720 px du point qu'on lui donne) : le planificateur d'embarquement ne planifie donc que dans une zone éveillée.

## Le graphe de routes (2.123)

`tools/tas/Route.h`. **La question** : l'IA optimise très bien le chemin qu'elle a, mais n'en essaie presque jamais un
vraiment autre — un début qui marche est gardé, et rien ne renvoie le faisceau regarder cet endroit-là de nouveau. Le plan :
une carte des endroits où Nova peut se tenir, reliés par les sauts, doubles sauts, sauts au mur, dashs et chutes qu'elle peut
réellement y faire, calculée depuis la vraie physique ; on y cherche l'itinéraire le plus rapide de chaque section, que le
planificateur et le faisceau réalisent ensuite image par image.

### Ce que la mesure a montré d'abord

`--route-report` (`studyRoutes`) : pour chaque section d'une course, le graphe bâti depuis le monde de la course au début de
la section (ses portes, ses barrières, les pouvoirs que Nova porte), l'itinéraire le plus rapide de là jusqu'à la fin de la
section, les itinéraires **par d'autres sols** (une suite de sols différente, à 50 % au plus du plus rapide), les sols de la
course et ce qu'elle y fait ; `--route-plans` joue en plus, dans le vrai jeu, le planificateur le long des trois premiers
itinéraires et le planificateur seul, depuis l'état de la course au début de la section (Nova en main).

**Le double saut au départ de `sylvanox_01`.** Nova l'a dès le départ (`airJumps` 1, aucun pouvoir au départ du niveau) ; les
deux courses des tests **s'en servent dès le début** : la 1:25.567 (`ANY_PERCENT_receptor_wait.cprz`) à 0,317 s (pieds en
(184, 887), 9 doubles sauts dans la section 1), la 1:18.867 (`ANY_PERCENT.cprz`) à 0,550 s (8 dans la section 1). Le graphe,
lui, monte la première marche (o5, 48 px) d'un saut simple depuis x 287, puis enchaîne 4 doubles sauts : ses deux itinéraires
de la section 1 (sols 1-2-4-5-7-8-9 en 9,372 s, 1-2-4-5-6-7-8-9 en 9,581 s ; la course passe par le sol 6, le oneway o46),
**joués dans le vrai jeu, finissent la section à 9,108 et 9,117 s** — la course : 9,092 s (la 1:25.567) et 9,108 s (la
1:18.867) ; le planificateur seul, du même état : 10,408 s. Sur ces deux courses, le début n'est donc pas un chemin sans
double saut gardé par défaut : le graphe ne trouve pas de départ plus rapide.

**Section par section** (les deux courses des tests ; « le graphe » : son itinéraire le plus rapide, ses coûts en images
simulées ; « itinéraires » : par d'autres sols à 50 % ; « dans le jeu » : le meilleur plan le long d'eux joué dans le vrai jeu) :

| Section | 1:25.567 : la course | le graphe | itinéraires | dans le jeu | 1:18.867 : la course | le graphe | dans le jeu |
|---|---|---|---|---|---|---|---|
| 1 (départ → o63) | 9,092 s | 9,372 s | 2 | 9,108 s (+0,017) | 9,108 s | 9,372 s | 9,108 s (0) |
| 2 (→ o140) | 15,083 s | aucun (bloqué en (3450, 800)) | — | — | 14,542 s | aucun | — |
| 3 (→ o206) | 15,158 s | aucun (plateformes o186-o188) | — | — | 9,117 s | aucun | — |
| 4 (→ o252, arène o222) | 10,042 s | 3,307 s, porte ouverte | 3 | ne la finit pas | 10,967 s | 3,250 s, porte ouverte | ne la finit pas |
| 5 (→ o311) | 11,925 s | aucun (l'ascenseur o266) | — | — | 10,075 s | aucun | — |
| 6 (→ o359, le boss) | 21,025 s | 3,910 s, porte ouverte | 4 | ne la finit pas | 21,783 s | 3,910 s, porte ouverte | ne la finit pas |
| 7 (→ la sortie) | 3,242 s | 2,833 s | 12 | **85,508 s** au lieu de 85,567 s (−0,059) | 3,275 s | 2,833 s | 79,125 s au lieu de 78,867 s (+0,258) |

Ce qui se lit, sans l'arranger :

* **Le graphe ne couvre que les sections de mouvement** : 1 et 7 entières, 2 jusqu'au trou de 224 px après o123 (x 3 450).
  Les sections 3 et 5 passent par des plateformes mobiles (leur place dépend de l'horloge de leur zone : 2.120), qui ne sont
  pas dans le graphe ; les sections 4 et 6 n'ont d'itinéraire que les portes ouvertes (l'arène, le boss : un mécanisme, pas un
  chemin — leurs plans ne finissent jamais la section, la porte reste fermée).
* **La section 2 a montré deux choses que le graphe ne savait pas faire.** (1) La racine o73 (208 px) : la course la monte par
  un saut, un double saut, puis, en retombant contre elle, une glissade qui rend le double saut, un saut au mur, un double
  saut, encore une glissade et un double saut **droit le long du mur** (la direction lâchée une image : la glissade s'arrête,
  le saut qu'elle a rendu reste) — `--route-trace 1850 1935`. La bibliothèque des raids ne connaît que les sauts au mur d'une
  cheminée ; le graphe a maintenant ces **escalades** (`Climb` : avant le mur, les sauts au mur, puis ces « recharges ») et
  passe o73. (2) Le trou après o123 : la course le franchit en sortant du bord (le temps de coyote), un dash à plat, un double
  saut, et rattrape le mur d'en face par une glissade ; aucun mouvement du graphe ne le fait encore.
* **Les itinéraires différents existent** (12 dans la section 7 à 50 %, 2 dans la section 1), mais sur `sylvanox_01` la course
  optimisée est déjà sur l'un des plus rapides : la meilleure réalisation du graphe fait **−0,059 s** sur la 1:25.567 (la
  section 7 par les sols 0-10-12-9, une course plus rapide vérifiée aussitôt dans un entraînement : 1:25.508), **+0,258 s** sur
  la 1:18.867 (qui passe par le sol 6, un autre chemin, plus rapide que les trois du graphe dans le jeu).
* **L'écart du graphe n'est pas réel tel quel** : ses temps sont ceux de ses mouvements (une marche à 150 px/s, 273 px/s avec
  le dash enchaîné, mesurés en simulant ; un saut de la bibliothèque), pas ceux du faisceau, qui fait mieux (les doubles sauts
  au coyote, les dashs enchaînés en l'air) ; sur la section 7, le graphe annonce 2,833 s, ses plans font 3,2 à 4,2 s dans le jeu
  (la course : 3,24 et 3,28 s).

**Un deuxième niveau : `aethra_01`**, choisi par `--route-survey` (le graphe de chaque section depuis le niveau chargé, sans
course) : sa section 3 (de o148, la Clairière, à o213, le Sous-bois, la canopée en étages) a **12 itinéraires par d'autres
sols** à 50 % du plus rapide, et Nova y a le dash dès le départ (les pouvoirs du graphe : dash, impulsion, sauts) ; les autres
niveaux sondés en ont moins (`sylvanox_01` 2 sections sur 7 avec plusieurs itinéraires, `pyralis_04` aucune, `glacior_02`
aucune) ou ne donnent pas de course entière en 20 min (`sylvanox_02` : son arène de la section 5). Sur la course de départ
d'une recherche d'une minute (les trois premières sections, 21,9 s) :

| Section | la course | le graphe | itinéraires | sols (course / graphe) |
|---|---|---|---|---|
| 1 | 8,017 s | 7,887 s | 1 | les mêmes |
| 2 | 6,833 s | aucun (bloqué en (2170, 608)) | — | — |
| 3 | 7,050 s | 6,587 s | 12 (le 2e : 6,705 s) | 0-11-12-1-3-5 / 0-11-13-2-3-5 |

La section 3 y est **un autre chemin que celui de la course**, annoncé 0,46 s plus rapide ; joués dans le vrai jeu, les plans le
long des trois premiers itinéraires (et le planificateur seul) ne finissent pas la section (le dernier saut vers o213, en haut).

**Jamais une borne.** Un itinéraire du graphe est fait des mouvements que sa bibliothèque connaît, pas de tous ceux qui
existent : la course bat le graphe dans la section 1 de `sylvanox_01` (9,092 s contre 9,372 s). Une borne qui dépasse la
vérité élague des états qui finissaient plus vite : le plancher (2.111.1) ne s'en sert donc pas (le test le vérifie).

### Le graphe

* **Les places** : le dessus de chaque sol, plateforme à sens unique et plateforme qui s'effrite d'une portion du niveau (la
  section, 640 px de chaque côté), une tous les 16 px, la place pour le corps de Nova au-dessus, hors des pics et des liquides
  mortels ; les échelles, tous les 16 px. Les places reliées en marchant ou par une échelle forment un **sol**.
* **Les mouvements**, tous simulés (`BodySim`, la copie de Nova du planificateur, vérifiée contre le vrai `Player`) : marcher
  (au plus vite qu'elle tient sur un sol : 150 px/s en courant, 273 px/s en enchaînant les dashs, mesurés en simulant les
  deux), monter à l'échelle, et de chaque sol vers chaque surface d'un autre sol à portée, depuis ses deux meilleurs départs, à
  l'arrêt et lancée, **chaque** mouvement de la bibliothèque des raids (chute, sauts tenus plus ou moins, double et triple
  saut, dash en l'air et au sol, saut long, impulsion, sauts au mur d'une cheminée) et les escalades d'un mur devant : **le
  plus rapide** qui se pose sur cette surface, par ensemble de pouvoirs qu'il demande. Son coût : les images de la simulation.
  Les trampolines lancent le corps comme dans le jeu ; une barrière de pouvoir que le niveau donne est ouverte, les mouvements
  qui la traversent demandent ce pouvoir.
* **Les pouvoirs** : l'itinéraire est cherché sur (place, pouvoirs portés) ; une tablette au-dessus d'une place (à un saut)
  ajoute le sien.
* **Pas dedans** : les plateformes mobiles, les ennemis, le grappin, le planeur et la téléportation (que `BodySim` ne joue
  pas), les portes qu'un mécanisme ouvre (fermées, elles bloquent ; le rapport les ouvre pour dire qu'une section est derrière
  un mécanisme). Ni les mécanismes d'**horlogerie** (simulation 23, [LEVEL_FORMAT.md](LEVEL_FORMAT.md#horlogerie-simulation-23) :
  engrenages, aiguilles, balanciers, échappements, champs temporels, boucles et échos…) : le graphe ne les modélise pas (ils
  bougent avec leur horloge de zone, comme les plateformes mobiles). La recherche, elle, joue la vraie simulation : un niveau
  qui en contient se joue, se vérifie et se rejoue exactement ; seules les places qu'ils portent manquent au graphe.

Bâti en 50 à 400 ms par section (150 à 370 places, 450 à 1 170 mouvements, 1 700 à 8 500 simulations), une fois par section et
par état des portes dans un processus (partagé par les fils).

### Les itinéraires

Dijkstra sur (place, pouvoirs) jusqu'à une place où le corps touche la boîte de la fin de la section ; les **itinéraires par
d'autres sols** : chacun le plus rapide avec un changement de sol d'un itinéraire déjà trouvé interdit, de plus en plus
(12 au plus, à 50 % au plus du plus rapide).

### Le planificateur le long d'un itinéraire

`RoutePlanner` : la copie du planificateur (`planOn`, sur `Terrain` : les plateformes mobiles là où elles seront) visant
**chaque sol où l'itinéraire se pose**, tour à tour (n'importe où sur lui : la première arrivée), puis la fin de la section
(la distance du niveau) ; chaque étape repart de l'état où la précédente laisse la copie (ses plateformes à leur image :
`planOn` reçoit maintenant le `Terrain::Run` d'où partir). Il s'arrête à une tablette (le pouvoir change Nova : le vrai jeu
décide) ou quand une étape n'arrive pas. 70 à 280 ms par itinéraire.

### Dans la recherche

`SearchOptions::routePlans` (allumé par défaut dans `cosmic_tas`, `--no-routes` l'éteint) : au début de chaque section, puis toutes les 24 générations depuis le meilleur état
du faisceau au sol, l'itinéraire le plus rapide et le plus rapide par d'autres sols, planifiés le long et **proposés au faisceau
comme des pistes** (source `route`, « graphe des routes ») : joués dans le vrai jeu, leurs états gardés sur leur mérite, le
faisceau partant d'eux ; 4 appels au plus par section, aucun dans une section sans itinéraire. Le journal : « Graphe des
routes : n appels, n plans (n arrivent dans la copie), n gardés par les faisceaux, n arrivés au bout de leur section, n
sections gagnées ».

### Dans un entraînement

À chaque nouvelle meilleure course, quand ni une attente, ni une arène, ni des plateformes ne demandent le tour : chaque
section étudiée et dite (journal ; l'onglet IA : « Le graphe des routes traverse la section 7 en 2.8 s (la meilleure course :
3.2 s) ; 12 itinéraires par d'autres sols. ») ; dans chaque section qui a un itinéraire (pas derrière un mécanisme), le
planificateur le long des trois premiers, depuis l'état de la meilleure course au début de la section, joué dans le vrai jeu :
un plan qui finit la section plus tôt, la suite de la meilleure course reprise après (ou la course finie, à la dernière
section) : une course plus rapide **vérifiée aussitôt** (source `route`, pensée « route_gain ») ; quand un plan finit la section
0,25 s plus tôt au moins, **le tour suivant cherche cette section** comme pour une attente (tous les essayeurs, les plans
proposés au faisceau comme des pistes, l'arrivée en avance portée par une branche ; pensée « route_focus ») ; deux tours au plus
par section. L'étude d'une meilleure course : 1,4 à 6,0 s (dans les entraînements de la mesure). La fenêtre « À propos » (le
glossaire : « Graphe des routes ») le dit.

### Mesure du graphe de routes (A/B)

Le protocole de 2.118 à 2.120 : chaque bras lancé comme le jeu le lance (`--until-stopped --round 10 --threads 2 --portfolio
--director --advice … --memory … --save-partial …`, mémoire vide), **20 min**, les deux bras d'une graine ensemble (deux
`cosmic_tas` à la fois, 2 fils chacun, sur 4 cœurs) ; A `--no-routes`, B `--routes`, le même binaire. **La machine n'était pas
au repos** : un autre agent y compilait et testait (`-j2`) pendant toutes les paires, et nos propres compilations (`-j1`) et
tests ont tourné pendant une partie des paires 501 à 503 et 511 à 512 ; les deux bras d'une paire, lancés ensemble, en ont
pris leur part.

`sylvanox_01` depuis la course 1:25.567 des tests ; `aethra_01` depuis une course faite pour la mesure : un entraînement de
25 min, le graphe éteint (1:00.375 à 1,1 min, **48,608 s** au bout). « Graphe des routes dans B » : ses appels dans le faisceau,
ses plans, ceux gardés par les faisceaux, arrivés au bout de leur section, les sections qu'ils ont gagnées ; et les courses
plus rapides vérifiées aussitôt par l'étude d'une meilleure course (`planRoutes`).

| Graine | A : meilleure course | B : meilleure course | B − A | CP3 (A / B) | graphe des routes dans B | essais (A / B) |
|---|---|---|---|---|---|---|
| `sylvanox_01` 501 | 1:21.233 | **1:19.342** | −1,891 s | 34,992 / 34,525 s | aucun appel ; **une course plus rapide** : la section 7, 1:19.442 → 1:19.375 | 905 433 / 1 043 505 |
| `sylvanox_01` 502 | 1:20.708 | **1:19.433** | −1,275 s | 34,192 / 33,000 s | 4 appels, 6 plans, 3 gardés, 1 arrivé, 0 section | 1 188 739 / 945 908 |
| `sylvanox_01` 503 | 1:22.092 | **1:21.800** | −0,292 s | 37,425 / 37,425 s | 2 appels, 4 plans, 4 gardés, 0 arrivé, 0 section | 955 996 / 959 499 |
| moyenne | 1:21.344 | **1:20.192** | **−1,153 s** | | | |
| `aethra_01` 511 | **48,175 s** | 48,333 s | +0,158 s | 21,842 / 21,883 s | 11 appels, 11 plans, 7 gardés, 0 arrivé, 0 section | 2 038 946 / 1 752 818 |
| `aethra_01` 512 | 48,117 s | 48,117 s | 0 | 21,708 / 21,708 s | 10 appels, 10 plans, 7 gardés, 0 arrivé, 0 section | 1 471 320 / 1 515 872 |
| `aethra_01` 513 | 48,283 s | **47,883 s** | −0,400 s | 21,742 / 21,792 s | 22 appels, 22 plans, 15 gardés, 0 arrivé, 0 section | 2 452 268 / 2 276 777 |
| moyenne | 48,192 s | **48,111 s** | **−0,081 s** | | | |

Ce qui se lit, sans l'arranger :

* **B est devant en moyenne sur les deux niveaux** (−1,153 s et −0,081 s ; quatre graines gagnées, une égale, une perdue), mais
  **presque rien ne vient des plans du graphe eux-mêmes** : sur les six paires, 53 plans dans le faisceau, 36 gardés, un seul
  arrivé au bout de sa section, **aucune section gagnée** ; aucun tour sur une section (aucun plan ne finissait une section
  0,25 s plus tôt dans le jeu) ; une seule course plus rapide vient directement du graphe : **−0,067 s** (501, la section 7). Le
  reste vient de la recherche qui a pris d'autres chemins dans B — le temps du graphe (ses études, ses plans) décale celui des
  essayeurs, et un entraînement de 20 min suit alors un autre fil :
  * **501, décidée par le défaut de physique** : la branche de A (portée sur l'avance de 1,85 s du tour sur l'attente) trouve
    1:16.808 puis jusqu'à **1:16.767, toutes refusées** (« Nova passe à travers un solide à 75,550 s ») : sans elles A finissait
    2,6 s devant B ; A reste à 1:21.233. B trouve 1:21.067 puis 1:19.442 dans le tour sur l'attente, puis 1:19.375 par le graphe.
  * **502** : le tour sur l'attente donne 1:20.708 à A ; à B, seulement 1:25.533 mais une arrivée en avance de 6,317 s, portée par
    une branche : 1:19.500 puis 1:19.433.
  * **503** : les deux bras suivent le même fil (le tour sur l'attente, la même branche de 1,908 s ; l'avance de 2,542 s passe à
    travers un solide, pas de branche sur elle) ; la branche de B finit 0,292 s plus vite.
  * **`aethra_01`** : 512, la même course dans les deux bras ; 511 et 513, le deuxième tour d'un bras sur la section 1 et de
    l'autre sur la section 2 (le front a décidé autrement ; l'autre essayeur sur la section 5, le boss, dans les quatre) : en
    513, B gagne 0,45 s dans la dernière section (20,708 s contre 21,158 s) ; en 511, A gagne 0,06 s dans la section 1 et
    0,12 s dans la dernière.
* **Les itinéraires d'`aethra_01` ne se réalisent pas dans le jeu** : l'étude de chaque meilleure course y trouve les sections 1,
  3 et 4 plus rapides dans le graphe (−0,1 s, −0,37 s, −0,76 s, la section 3 par d'autres sols), mais aucun plan le long d'eux ne
  finit la section dans le vrai jeu ; sur `sylvanox_01`, la section 2 au-delà de x 3 450 et les sections à plateformes
  restent hors du graphe.
* **Le coût** : l'étude d'une meilleure course 1,4 à 6,0 s ; les plans du faisceau 0,6 à 3,4 s par recherche ; les essais
  comptés de B : +15 %, −20 %, +0,4 % sur `sylvanox_01`, −14 %, +3 %, −7 % sur `aethra_01`.
* **Par défaut : allumé** (`--no-routes` l'éteint), selon la règle de la mesure (B devant en moyenne sur les deux niveaux) ; mais
  ce que le graphe apporte lui-même est petit (une course 0,067 s plus rapide en six paires), et l'écart des moyennes est du
  même ordre que celui de deux graines d'un même bras. Ce qui le rendrait utile : réaliser ses itinéraires dans le jeu (le
  planificateur le long d'eux ne finit pas les sections d'`aethra_01`), et les mouvements qui lui manquent (ci-dessous).

`--no-routes` éteint tout (pour comparer) ; `--route-report`, `--route-plans`, `--route-trace`, `--route-survey` restent les
outils du diagnostic. Rien ne change la simulation : ni `kSimulationVersion`, ni les empreintes.

### Ce qui n'a pas été construit, et pourquoi

* **Un plancher tiré du graphe** : il n'est pas admissible (ci-dessus : la course le bat dans une section) ; prouver qu'un
  chemin plus court n'existe pas demanderait tous les mouvements, pas une bibliothèque.
* **Les plateformes mobiles dans le graphe** : leur place dépend de l'horloge de leur zone (2.120) ; un itinéraire qui en a
  besoin dépend de quand Nova y arrive.
* **Le trou de la section 2 de `sylvanox_01`** (coyote, dash à plat, double saut, glissade contre le mur d'en face) et le
  grappin, le planeur, la téléportation : à ajouter à la bibliothèque des mouvements (et à `BodySim` pour les pouvoirs).
* **Le tour 2 de B en 501 (la section 1 de `sylvanox_01`)** : le graphe n'y a planifié aucune fois, le planificateur non plus ;
  le faisceau ne lui demande ses plans que depuis un état au sol (pas encore regardé de plus près).

## « À propos » de l'IA (fenêtre d'explication)

ADMINISTRATION › TAS › **IA** a, à droite de ses sous-onglets, un petit bouton **« À propos »**
(`ui/screens/AdminTasAbout.cpp`) qui ouvre une fenêtre : la liste de sept sujets à gauche, le sujet à
droite, avec son schéma dessiné par les primitives du moteur (rectangles, lignes, triangles, textes
mesurés). Échap, B de la manette ou « Fermer » la ferment ; LB / RB et les flèches changent de sujet ;
ce qui est dessous ne réagit pas tant qu'elle est ouverte. Les sujets : le principe (la simulation
rejouée, essayeurs → candidates → vérification → TAS ; 2.112.1 : les deux phases d'un entraînement), le front des essayeurs, juger à l'arrivée, la
mémoire (« améliorable », « essayée 3 fois sans gain »), les conseils (reçu → en cours → terminé), ce
qu'elle optimise et ce qu'elle ne fait jamais, un glossaire.

**Elle dit ce que ce document dit** (le front : « Le front » ci-dessus ; la mémoire : « La mémoire » et
« Configurations mémorisées » ; les conseils : « Conseiller l'IA » et « Où en est un conseil ») : en cas de
changement de l'IA, ses textes sont à relire avec lui. Aucun chiffre vivant : les chiffres des schémas
(un niveau de 7 sections, « 12 345 essais », « −0,050 s », la configuration d'exemple) sont donnés pour
des **exemples**, et le seul chiffre réel est le cas mesuré d'un entraînement : 0,58 s d'avance à la
section 3, entièrement absorbés par l'attente d'une plateforme (le tracé autour est un schéma, dit
comme tel). Le texte de chaque sujet est placé à la plus grande taille qui tient dans la fenêtre
(mesuré, par langue), jamais coupé. Testé par `tests/test_tas_map.cpp` (« tas about… ») : 1280 × 720 et
1920 × 1080, français et anglais, aucun texte sur un autre ni sous un bouton, aucun reste de français
en anglais.

## Vérification

Avant d'écrire quoi que ce soit (`tools/tas/Output.cpp`, les étapes 2 et 3 dans
`game/tas/TasVerify.cpp`, que chaque jeu utilise aussi pour une course téléchargée) :

1. les entrées sont jouées dans un monde ordinaire (tas normal, réglages d'une vraie partie),
   enregistrées par l'enregistreur du jeu (`ReplayRecorder`, comme `GameScene` enregistre une
   course officielle), l'outro jouée jusqu'au bout comme un joueur ;
2. le replay obtenu, tel qu'il est écrit, est rejoué par la lecture normale des replays
   (`ReplaySimulator` sur un monde neuf, comme le lecteur de replays) : aucune désynchronisation,
   le niveau terminé, le **temps annoncé** au chronomètre ;
3. la catégorie est vérifiée avec les règles des records (`eligibleCategories`).

Sinon la course est refusée et rien n'est écrit.

## Entraînement depuis ADMINISTRATION

ADMINISTRATION › **TAS** (`ui/screens/AdminTas.cpp`, seulement pour un compte administrateur ; le
serveur vérifie le rôle de la session à chaque requête) liste **chaque niveau livré avec le jeu**
(la campagne dans son ordre, puis les autres ; les raids ne sont pas des niveaux) et **chaque
catégorie** (ANY%, 100 %, Sans mort, Sans dégât), avec :

* la course **livrée** avec le jeu (`data/tas`) ;
* la course **publiée** en ligne pour cette version du niveau, son numéro, sa date et son auteur ;
* le **temps d'entraînement total** et les **essais explorés** de tous les administrateurs et de
  toutes les sessions pour cette version (comptés par le serveur), la session en cours en direct ;
* l'**état** : « Libre », « En entraînement ici » (durée, meilleur temps contre le temps en ligne,
  améliorations), « En entraînement par X » (depuis…), « En file d'attente », « Amélioration
  locale non publiée », « À recalculer (niveau modifié) », ou l'échec du dernier entraînement.

**L'entraînement tourne sur l'ordinateur de l'administrateur**, jamais sur Cloudflare : chaque
paire en entraînement est **un processus `cosmic_tas` enfant du jeu** (`game/tas/TasTraining.cpp`,
`SDL_CreateProcess`, sans fenêtre), lancé avec `--until-stopped`, `--threads` (« Threads par
entraînement »), `--progress`, `--stop-file`, `--stop-on-stdin` et, quand le jeu a déjà une course
valide de la paire pour cette version (la sienne, une téléchargée, la livrée), `--seed-replay` : il
en repart pour l'améliorer ; sinon il part de rien, ou de la course partielle qu'un entraînement
précédent de cette version a laissée (`--save-partial`, `saves/tas_local/.training/`, gardée après
chaque section : une première course plus longue qu'une session n'est pas perdue). Le jeu ne lie
jamais la recherche ni son `operator new`.

* **Un niveau et une catégorie à la fois** (2.101) : tous les cœurs alloués vont à une seule
  paire. « Cœurs alloués » (par défaut : les cœurs de l'ordinateur moins un), « Durée » (sans
  limite par défaut), « IA du TAS » (oui : `--portfolio --director`) et « Mémoire » (oui :
  `--memory`, le fichier de cet ordinateur), réglages gardés dans `saves/tas_local/settings.json`.
  Lancer une paire arrête celle qui tournait ; « Arrêter l'entraînement » l'arrête. La page de la
  paire montre l'avancement (meilleur temps vérifié, repères, segments, la recherche en ce moment,
  qui trouve les gains) et, sous la courbe, **l'IA du TAS** : ses pensées, ses essayeurs, sa mémoire
  (dans son onglet « IA », après les sections ; sous la courbe aussi quand la colonne est haute).
* **Le verrou** : avant de lancer `cosmic_tas`, le jeu prend le verrou de la paire **pour cette
  version du niveau** (`POST /admin/tas/{niveau}/{catégorie}/lease`) ; un battement par minute le
  garde ; trois minutes sans battement et il expire (un ordinateur éteint ou planté libère ses
  paires tout seul). Un autre administrateur voit « En entraînement par X » et ne peut pas la
  lancer. Si le battement est refusé (verrou perdu) ou ne passe plus
  depuis près de trois minutes, l'entraînement s'arrête.
* **« Arrêter l'entraînement »** : `cosmic_tas` reçoit l'ordre (fichier
  d'arrêt et fin de son entrée standard), garde sa meilleure course (vérifiée, écrite dans
  `saves/tas_local/`), et le verrou est rendu **dès qu'il a fini** (sa dernière vérification,
  quelques secondes ; 20 s au plus) : sa dernière amélioration part avec le verrou rendu (voir
  « Courbe d'entraînement »), les autres voient la paire libre, et le temps de la session s'ajoute
  au total. Le budget par paire arrête de même. **Fermer le jeu** rend chaque verrou aussitôt
  (avant de quitter ; un plantage ferme l'entrée standard des enfants, qui s'arrêtent seuls ; le
  verrou expire alors en trois minutes).
* **« Publier »** (une paire) et **« Publier toutes les améliorations »** envoient la fiche et le
  replay de `saves/tas_local/` (`POST /admin/tas/{niveau}/{catégorie}/publish`), chacun vérifié par
  le serveur comme une publication seule : format, tailles, niveau et sa révision en ligne,
  catégorie et ses règles, en-tête du replay (niveau, empreinte, simulation, temps), plus rapide que
  la course publiée pour la même version ; le serveur garde aussi qui, quand, et les totaux
  d'entraînement de ce moment. Routes : [API.md](online/API.md) (« Courses de la machine »).

`cosmic_tas` est **installé à côté du jeu** (`cmake/Install.cmake`, ligne à part dans
`installer/CosmicPlatformer.iss` : un installateur sans lui ne se compile pas). Il ne contient aucun
secret et ne parle à aucun serveur ; pour un joueur, il ne sert à rien (la page n'existe que pour un
administrateur).

**Essai des catégories** (2.93, `sylvanox_01`, 5 min et 1 fil chacune, sans course de départ) :
Sans dégât trouve et vérifie une course (1:37.917, 0 mort, 0 dégât) ; 100 % et Sans mort ne
finissent pas le niveau dans ce budget et s'arrêtent proprement avec la raison (« section 2 / 3 non
terminée dans le budget ») sans rien écrire. En entraînement (`--until-stopped`), un tour qui n'a
pas encore de course ne recommence pas de zéro : le suivant repart des sections atteintes (gardées
telles quelles) avec un tour deux fois plus long (60 min au plus), jusqu'à une première course.

**La durée des tours (2.112.1, `tas::nextRoundSeconds`).** Avant 2.112.1, un tour sans course ne doublait que s'il
avait fini au moins une section : une première section plus dure que sa part d'un tour était cherchée sans
fin avec le même temps (un niveau d'une section, un boss : jamais plus long). Et la durée doublée restait
après la première course : sur `sylvanox_01` (tours de 3 min, première course au troisième tour, de 12 min),
tous les tours suivants auraient duré 12 min — le front avançait quatre fois moins vite. Maintenant : deux fois
plus long après chaque tour sans course, qu'il ait fini une section ou non, et `--round` dès qu'il y a une
course (`tests/test_tas_search.cpp`, « a training's rounds are twice as long while there is no run »).

### Sans Internet (2.106)

Un entraînement est un calcul de cet ordinateur : il **démarre sans Internet**, sans compte, ou quand le
serveur ne répond pas (« Entraîner » ne demande plus d'être connecté). Il tourne alors **sans verrou** :
sa ligne dit « En entraînement ici · hors ligne » (la bulle de son état l'explique en une ligne), son
temps et ses essais sont comptés ici, ses nouveaux meilleurs temps et ses fenêtres d'essais gardés pour
le serveur. Toutes les minutes, il redemande le verrou ; dès que le serveur répond et le donne, ce qui a
été fait hors ligne part avec **le premier battement** (les points de la courbe, les fenêtres, les essais
de la séance : le serveur les compte une fois, comme ceux de tout battement — il ne crédite que le temps
qu'il mesure lui-même). Si un autre administrateur tient le verrou pendant ce temps, l'entraînement
continue ici et sa ligne dit « aussi entraîné par X » ; publier reste en ligne (le serveur revérifie).
Un verrou **refusé** quand le serveur répond (`TAS_LOCKED` au départ) reste un refus : l'entraînement ne
démarre pas. Un verrou perdu en cours de route (le serveur muet trop longtemps, ou pris) n'arrête plus
l'entraînement : il continue hors ligne et redemande le verrou. Tests : `tests/test_tas_offline.cpp`.

## Courbe d'entraînement

Chaque paire (niveau, catégorie) a sa **courbe d'entraînement**, **par version du niveau**
(empreinte de classement et `kSimulationVersion`) : un niveau modifié commence une nouvelle courbe,
les anciennes restent, en lecture seule (rien ne les entraîne plus). Modèle :
`game/tas/TasCurve.h` ; écran : `ui/screens/AdminTasCurve.cpp`.

**Des données réelles, jamais inventées.** `cosmic_tas --progress` écrit, en plus de son état :

* `bestMs`, `bestElapsedMs`, `bestExplored` : le meilleur temps vérifié, le moment de la session où
  il l'a été et les essais simulés alors ;
* `section` / `sections` : la section cherchée (0 : l'affinage d'une course entière) ;
* `focusFirst` / `focusLast` (2.98) : la fenêtre du tour (0 : tout le niveau ; absents des
  fichiers d'avant : tout le niveau) ; `checkpoints` : les points de passage du niveau que les
  fenêtres comptent, CP1 d'abord (l'ordre du parcours, leur nom dans le niveau) ;
* `windows` : les **fenêtres d'essais** (les 24 dernières, les plus anciennes d'abord) : les essais de la
  recherche sont **comptés, jamais listés**, par fenêtre de 5 s (fermée plus tôt quand la section
  ou le tour change) : combien, combien **finissent** (la sortie atteinte, la catégorie gardée) et
  leurs temps **meilleur / médian / pire** (médiane d'un échantillon de 256 temps au plus), et pour
  les autres la **section où ils se sont arrêtés**, combien d'entre eux sont **morts** (ou touchés
  en Sans dégât) et jusqu'où ils sont allés sur le parcours (médiane et maximum, en ‰). Un essai
  du faisceau qui casse la catégorie compte là où son coup commençait ; un essai de l'affinage
  (une course entière rejouée) est mesuré là où il s'arrête. Depuis 2.98, chaque fenêtre garde
  aussi ses **nuages** : **chaque essai fini** (son temps et son instant, 400 au plus par fenêtre ;
  au-delà, un échantillon uniforme où son meilleur est toujours) et, **par point de passage**
  (CP1, CP2… : les points de passage du niveau, comme les temps intermédiaires les numérotent ; un
  essai l'atteint quand il l'allume), combien d'essais l'ont atteint, leurs temps meilleur /
  médian / pire (la médiane d'un échantillon) et un **échantillon** de 32 temps au plus (son
  meilleur toujours). Les fichiers d'avant se lisent toujours (sans nuage).

Le jeu lit ce fichier toutes les demi-secondes (`TasTraining::noteCurve`) :

* un **point** chaque fois que le meilleur temps s'améliore (strictement), placé au **temps
  d'entraînement cumulé** de la version à ce moment (le total que montre la page : celui du serveur
  à son dernier battement, plus le temps depuis) et aux essais cumulés ; le premier, s'il vient de
  la course de départ vérifiée, est marqué « Départ » ;
* chaque **fenêtre d'essais**, placée de même ;
* les **courses publiées** sont des marques de la courbe de leur version (le serveur les donne,
  avec le temps d'entraînement au moment de la publication, la session en cours comprise).

Les nuages sont bornés : 30 000 points d'essais finis et autant de temps aux points de passage par
version sur cet ordinateur (au-delà, les plus anciennes fenêtres ne gardent que leur meilleur) ;
un battement en emporte au plus 96 par fenêtre et 8 par point de passage (4 fenêtres) ; le serveur
les vérifie comme les fenêtres (rôle de la session, bornes, chaque point dans sa fenêtre et entre
son meilleur et son pire temps, jamais plus de points que d'essais), les place sur sa propre mesure
du temps d'entraînement et en garde 60 000 par version (au-delà, une fenêtre ne garde que ses
meilleurs points ; migration `0235_tas_curve_clouds.sql`). Un serveur qui ne les connaît pas encore
les refuse : le jeu renvoie alors la courbe sans eux.

**Gardée sur cet ordinateur** (`saves/tas_local/.training/<niveau>_<CATÉGORIE>.curve.json`, lue et
écrite sur un fil à part : jamais sur le fil principal ; au plus 1 000 points et 1 500 fenêtres par
version, les fenêtres voisines d'une même session, d'un même tour et d'une même section fusionnées
au-delà) **et partagée** : les nouveaux points (16 au plus) et un **résumé** des fenêtres (4 au
plus : les fenêtres fusionnées, médianes pondérées, donc approchées) partent avec le **battement**
ou le **verrou rendu** (`curve`, `attempts`). Le serveur ne croit rien : il place chaque point et
chaque fenêtre sur **sa propre mesure** du temps d'entraînement et des essais, dans ce que ce
battement a compté (le jeu ne dit que « il y a combien de temps ») ; il refuse un appel mal formé
(types, bornes, comptes incohérents, plus d'essais que le temps n'en permet), ne garde un point
que s'il est **strictement plus rapide** que tous ceux de sa version (sinon il le compte comme
refusé) et en garde **1 000 au plus** (au-delà, le dernier cède la place : la courbe garde son
départ et son meilleur temps) ; 1 500 fenêtres au plus (au-delà, une fenêtre s'ajoute à la
dernière de sa session). Un point ou une fenêtre que le serveur n'a pas pris (verrou perdu,
réseau coupé au moment de rendre le verrou) reste sur cet ordinateur, marqué « cet ordinateur
seulement ». Un serveur qui ne connaît pas encore la courbe refuse ces champs : le jeu renvoie
alors le battement sans eux (le verrou n'est jamais perdu pour la courbe) et garde la courbe ici.
Chaque administrateur voit la même courbe : `GET /admin/tas` donne les points de chaque paire,
`GET /admin/tas/{niveau}/{catégorie}/curve` aussi ses fenêtres (demandées à l'ouverture, puis
toutes les 30 s) ; ce jeu garde ses propres fenêtres, plus fines, pour ses sessions, et prend
celles du serveur pour les sessions des autres ordinateurs. Routes : [API.md](online/API.md)
(« Courses de la machine »).

**Dans ADMINISTRATION › TAS** :

* chaque ligne : une **petite courbe en escalier** du meilleur temps le long de l'entraînement, et
  les essais en bref (« 1 800 finis · 0,03 % », « meilleur 1:25.100 »), mesurés à côté des
  autres colonnes ;
* une ligne **sélectionnée** (clic, Entrée / A ; flèches et croix pour y aller) ouvre sa courbe
  **sous le tableau** (le tableau garde trois lignes au moins, à 1280 × 720 comme à 1920 × 1080) ;
  Échap / B, « Fermer » ou la même ligne la referment ;
* **des onglets** (2.104) : **« Courbe »** (la course entière : les temps à l'arrivée), **« Carte »**,
  un onglet par **section** et **« IA »** (voir « La carte du TAS (2.104) ») ; à la souris, ou au
  clavier et à la manette quand la rangée a le focus (← →, LB / RB : ADMINISTRATION ne change alors
  pas d'onglet) ; mesurés, ils tiennent sur une ligne à 1280 × 720 comme à 1920 × 1080 (plus
  étroits ensemble, les étiquettes ajustées, quand il y a beaucoup de sections) ;
* **les nuages** : derrière la ligne du meilleur temps, chaque essai fini est un petit point
  translucide (la densité se voit), le meilleur de chaque fenêtre plus vif ; l'échelle des temps s'arrête au 95ᵉ centile du
  nuage : les points plus lents sont des marques sur le bord haut, comptés dans une note (« Hors de
  la vue : 12 plus lents ») ; quand le nuage n'est qu'un échantillon, il le dit (« Nuage : 1 234
  points sur 5 678 ») ; au-delà de 16 000 points dans la vue, une part régulière est dessinée (les
  meilleurs de chaque fenêtre toujours) ;
* **le zoom**, sur chaque axe indépendamment (`ui/widgets/ChartView.h`), jusqu'à 3 s
  d'entraînement et 4 ms à l'écran (1:26.658 et 1:26.660 bien séparés) : la molette autour du
  curseur (Maj ou Ctrl + molette : les temps seulement), glisser pour se déplacer, clic droit
  glissé (ou Maj + glisser) pour zoomer dans un rectangle ; au clavier, un réticule (← → ↑ ↓,
  + / − pour zoomer autour de lui, 0 ou Origine pour revenir) ; à la manette, le stick gauche ou la
  croix, les gâchettes ou le stick droit, Y pour revenir. Zoomée, une **vue d'ensemble** en haut à
  droite de la courbe montre où l'on est, et « Réinitialiser le zoom » est au-dessus de la courbe ;
  les graduations suivent (millisecondes en ordonnée, secondes en abscisse : « 5 h 02:13 »),
  mesurées et éclaircies quand elles se serrent. En direct, la vue par défaut suit les nouvelles
  données, une vue zoomée reste où elle est ;
* **la courbe** : en abscisse le temps d'entraînement cumulé (graduations « 30 min », « 2 h »,
  « 1 h 30 »), en ordonnée le meilleur temps (« 1:26.692 ») ; une ligne en escalier qui descend
  jusqu'au temps d'entraînement actuel, un point plein par amélioration, un anneau pour la course
  de départ, un losange par course publiée ; les temps **livré** et **en ligne** en lignes
  pointillées, nommées à leur droite ; derrière, pour chaque fenêtre, un trait fin du meilleur au
  pire temps des essais finis et une marque à leur médiane (les fenêtres sans nuage : d'avant
  2.98, ou d'autres ordinateurs) ; sous l'axe, les **tours** de `cosmic_tas` avec ce qu'ils
  cherchent quand c'est connu (« Tour 3 (en cours) · sections 4 à 5 ») ; un tour recommence à 1 à
  chaque session : quand la courbe en a plusieurs, chaque marque dit la sienne (« S2 · Tour 3 ») ;
  les marques trop serrées sont éclaircies, le détail reste dans la bulle de la bande ; en dessous,
  la bande des **sections atteintes** (par
  fenêtre, la part de ses essais qui atteint chaque section, l'arrivée en haut : plus c'est sombre,
  moins ils y arrivent) ; une légende de chaque marque ; une grille discrète, des textes dans les
  couleurs du texte, des formes distinctes (pas seulement des couleurs) ;
* **ce que fait le tour**, à droite sous ses chiffres : « Tour 3 · sections 4 à 5 (le reste suit
  la meilleure course) », et pourquoi « Finis » reste bas pendant une fenêtre ;
* **les chiffres**, à droite : pour **tout l'entraînement** et pour **le tour en cours** (ou le
  dernier) : essais, essais finis et leur part, meilleur / médian / pire temps des essais finis,
  morts ; puis les **arrêts par section** (une barre, la part des morts en rouge, le nombre, les
  morts, ceux du tour), l'arrivée en dernier (toujours visible) ; quand toutes les sections ne
  tiennent pas, « … N autres sections » (souris, Entrée / A) les déplie toutes dans une zone qui
  défile (molette, barre, flèches, croix), « Réduire » les replie ; quand des essais ont été faits avant le suivi par
  fenêtre, la part détaillée est dite (« Détail de 1,2 M essais sur 12,3 M ») ;
* une **bulle** sur chaque point (temps, gain sur le précédent, temps d'entraînement, essais, date,
  l'ordinateur de quel administrateur, en attente de partage ou non) et sur chaque fenêtre (tour et
  section, essais, finis, meilleur · médian · pire, parcours des non finis, morts, sections
  atteintes) : à la souris, ou au clavier et à la manette (← → sur la courbe ou la bande) ;
* tout se met à jour **en direct** pendant que la paire s'entraîne ici ; une paire jamais entraînée
  pour cette version le dit (« Cette paire n'a jamais été entraînée pour cette version du
  niveau. »). Les courbes des anciennes versions du niveau restent sur l'ordinateur, sans être
  montrées (2.104).

### Où est le gain (2.99)

Chaque meilleur temps vérifié garde ses **temps aux points de passage** (CP1 d'abord, la
numérotation des onglets ; `bestSplits` de la progression, `splits` du point de la courbe), et
d'où vient le gain (`source`). Comparés au meilleur point d'avant, ils disent **dans quel segment**
est le gain (`tasSegmentDeltas`) :

* la **bulle** d'une amélioration : « CP2 → CP3 : −16 ms », « Autres segments : = », « Trouvée par :
  l'assemblage des guides » ;
* la **ligne** de la paire en entraînement : « meilleur 1:26.642 · dernier gain −16 ms · CP2 → CP3 » ;
* chaque **onglet de section** (2.104) : son gain sur la course de départ sous son nom, et dans la
  section son temps sur la meilleure course et sur la course de départ.

Les temps aux points de passage partent avec le point (battement, verrou rendu : bornés, 32 au
plus) ; le serveur les vérifie comme le reste de la courbe (entiers, croissants, dans le temps du
point ; `source` : un mot court) et les garde (migration `0240_tas_curve_splits.sql`). Un serveur
qui ne les connaît pas les refuse avec les nuages : le jeu renvoie la courbe sans eux et les garde
ici. Les fichiers d'avant se lisent toujours (sans temps aux points de passage).

**Publier pendant l'entraînement** : dès que `cosmic_tas` a écrit une course plus rapide, le jeu
relit ses courses (quelques secondes) et « Publier » devient possible ; publier n'arrête, ne met
en pause ni ne remet à zéro l'entraînement (la courbe marque la publication). Grisé, sa bulle dit
pourquoi : « Rien de plus rapide que la version en ligne », « Vérification en cours… », « Tenu
par X ».

## Courses publiées en ligne

Chaque jeu lit la liste publique (`GET /api/v1/tas`, quelques centaines d'octets par course) une
minute après le démarrage puis toutes les 20 minutes (6 heures avant la 2.104) (`game/tas/TasOnline.cpp`). Il ne télécharge que
les courses **de sa version du niveau** (empreinte et simulation) **plus rapides** que la meilleure
qu'il a déjà, vérifie que les octets sont ceux annoncés (SHA-256, taille) et que la fiche dit ce que
dit la liste, puis **rejoue la course** sur un fil à part, avec son propre contenu (les révisions en
ligne de cet ordinateur comprises), exactement comme un replay (`verifyTasReplay` : aucune
désynchronisation, le niveau fini, le temps annoncé, les règles de la catégorie, les morts, dégâts et
collectibles de la fiche). Refusée, elle est oubliée (et ne sera pas retéléchargée) ; vérifiée, elle
est gardée dans `saves/tas_online/runs/` (la disposition de `data/tas`). `tasFor()` rend la course
valide **la plus rapide** des livrées et des téléchargées ; hors ligne, les courses déjà vérifiées et
les livrées restent là.

## Historique des TAS

Chaque publication est une **révision** de sa paire (niveau, catégorie) : n°1, n°2… Le serveur les
garde toutes (`tas_runs`, leurs fichiers dans R2, jamais supprimés) et la liste publique les donne
toutes, en plus de `runs` : `history`, une entrée par paire `{ level_id, category, total, revisions }`,
les révisions de la plus récente à la plus ancienne (100 au plus, `total` les compte toutes), chacune
avec son temps, sa date de publication, sa version (`level_hash`, `level_version`, `sim_version`), ses
fichiers (chemins, SHA-256, tailles), `current` (la course actuelle de la paire) et `current_version`
(de la même version que l'actuelle). Un jeu plus ancien ignore ce champ ; `runs` ne change pas
([API.md §8.10 septies](online/API.md#810-septies-courses-de-la-machine-tas--entraînement-et-publication)). Rien de nouveau dans la base : pas de migration.

**Dans le jeu** (`game/tas/TasHistory.h`) : l'historique reçu est gardé dans
`saves/tas_online/history/index.json` (montré hors ligne aussi ; un autre serveur l'efface, ses numéros
sont les siens). Une fois les courses actuelles téléchargées et vérifiées (`TasOnline`), le jeu
télécharge en arrière-plan, une à une, les révisions **de sa version du niveau et de sa simulation**
qu'il n'a pas encore : les octets contrôlés (SHA-256, taille), la fiche relue contre la liste, puis la
course **rejouée** sur le fil de vérification exactement comme la course actuelle (`TasVerifier`,
`verifyTasReplay`). Vérifiée, ses deux fichiers sont écrits **hors du fil principal** dans
`saves/tas_online/history/<niveau>/<CATÉGORIE>.<révision>.json` et `.cprz` ; refusée, le refus est
retenu (jamais retéléchargée, jamais montrée comme course). Une révision d'une autre version du niveau
ou de la simulation n'est jamais téléchargée : elle ne peut pas être rejouée ici.

**La course livrée compte comme sa révision** (et la course actuelle téléchargée aussi) : même niveau,
même catégorie, même empreinte, même simulation et **même temps** (le serveur refuse une deuxième
course du même temps pour une version) ; elle n'est alors pas retéléchargée. Une course de cet
ordinateur qu'aucun historique ne nomme (hors ligne avant toute liste) reste montrée, « TAS » sans
numéro.

**Ce que chaque révision est pour ce jeu** (`ui/screens/TasRevisions.h`) :

| État | Affiché | Proposée |
|---|---|---|
| vérifiée ici (ou livrée, ou l'actuelle téléchargée) | « actuel » / « rejouable » | oui |
| de cette version, pas encore vérifiée | « en attente de vérification », « vérification en cours… », « à télécharger (en ligne) » | non |
| refusée | « ne se rejoue pas à l'identique : non montré » (et pourquoi) | non |
| d'une autre version | « ancienne version du niveau : non rejouable » (« … du jeu », « version plus récente… ») | non |

Nom : « TAS n°5 · 1:12,925 · 29/11 » (numéro, temps à la milliseconde, jour de publication),
l'actuelle marquée « actuel » ; le gain d'une révision est mesuré sur la précédente **de sa version**.

**Où les révisions servent** (seulement celles rejouées ici) :

* **Course contre des fantômes** : la ligne « TAS » (« TAS n°5 · ANY% · actuel ») et une ligne par autre
  révision (« TAS n°3 · ANY% · 28/11 », son gain) ; plusieurs peuvent courir ensemble, la première
  cochée est la référence des écarts ; « Comparer deux replays… » les reprend ;
* **Comparer deux replays** : chaque révision est une ligne (A ou B) : TAS n°3 contre TAS n°5, TAS n°4
  contre ma course, avec l'écart par point de passage et par segment de la comparaison ;
* **lecteur de replay** : la référence « TAS » de l'écart ; appuyer de nouveau sur « TAS n°5 » passe à
  la révision suivante (sa courbe, son fantôme « TAS n°4 », son encadré) ; en regardant une révision,
  les autres restent des références ; « Autre replay… » les propose aussi ;
* **Historique des TAS** (Fiche du TAS → « Historique… ») : par catégorie (Q / E, LB / RB), chaque
  révision avec son temps, son gain sur la précédente, sa date et son état ; « Regarder » (le lecteur
  sur ce replay) et « Comparer » (« Comparer deux replays », A : cette révision, B : l'actuelle, ou la
  précédente pour l'actuelle, sinon mon record).

**Regarder le TAS** (2.126 : fiche, tracé cliqué, segments, historique) : le lecteur s'ouvre tout de suite
sur « Chargement du TAS… » ; le replay est lu, le niveau construit et la course simulée jusqu'à l'instant
cliqué **hors du fil principal**, la barre suivant les pas simulés (« Avance jusqu'à 0:42,5 »), « Annuler »
(Échap, B) revient à la fiche (`docs/GHOST_RACING.md` § « Lecteur de replay avancé »).

Tests : `server/test/tas.test.ts` (« the history of each pair »), `tests/test_tas_history.cpp`
(liste lue et bornée, gardée, autre serveur, téléchargements voulus, course livrée reconnue, révision
rejouée et refusée, états et noms, écrans dessinés en français et en anglais sans chevauchement).

## Quand un niveau change

Un niveau change de **version** quand son empreinte de classement change (le niveau modifié dans
ADMINISTRATION › Campagne, régénéré par `tools/levelgen`, une révision d'une entité qu'il utilise) ou
quand la simulation change (`kSimulationVersion`). Alors :

* **Joueurs** : une course dont `levelHash` ou `simVersion` n'est pas celle du niveau tel que le jeu le
  joue n'est jamais montrée, livrée ou téléchargée ; une course d'une autre version de la liste en
  ligne n'est même pas téléchargée.
* **Serveur** : les courses sont rangées **par version** (`level_hash`, `sim_version`) et jamais
  supprimées ; une publication pour une version que le serveur sait dépassée est refusée
  (`LEVEL_VERSION_OUTDATED` : « Ce niveau a changé : sa version en ligne est la révision N… ») ; la
  liste de l'administration donne la course de la version en cours et, à part, la dernière d'une
  ancienne version (« archive ») ; les verrous et les totaux d'entraînement sont **par version**.
* **ADMINISTRATION › TAS** : une paire qui n'a de course que pour une ancienne version montre
  « À recalculer (niveau modifié) », l'ancien temps marqué « ancienne version, non comparable » ;
  elle compte comme jamais entraînée pour la nouvelle version.
  L'entraînement de la nouvelle version **part de rien** : une ancienne course n'est jamais donnée
  comme course de départ (rien ne dit jusqu'où elle vaut sur le niveau changé), et rien n'est
  publié qui n'a pas été vérifié sur la version en cours.
* **Tests** : `tests/test_tas.cpp` rejoue chaque course livrée de la version en cours (une course
  qui annonce l'empreinte actuelle et ne se reproduit pas est un échec) ; une course livrée d'une
  ancienne version n'est qu'un **avertissement** qui liste les fichiers à recalculer (les niveaux
  sont régénérés souvent : la construction continue).

### Simulation 22 (2.112) : chaque zone se joue à son heure

**Le problème mesuré.** Jusqu'à la simulation 21, tout le niveau vivait dès le chargement et tous les
ennemis tiraient leurs choix d'**un seul** générateur aléatoire, dans l'ordre des pas. La recherche a
trouvé une course arrivée au CP5 de `sylvanox_01` 0,79 s avant le record, mais finie 4,4 s plus
lentement : arrivée plus tôt, elle avait tiré un autre nombre de valeurs avant le boss, et le
Gardien (Thornwarden) avait fait d'autres choix (17,5 s de combat au lieu de 12,8 s). Aller plus vite
pouvait être puni par la chance.

**Depuis la simulation 22** (`kZoneClockSimulation`, détails dans
[Déterminisme](online/REPLAY_FORMAT.md#déterminisme)) :

* chaque ennemi tire ses choix de **son propre flux**, semé par la graine du niveau et son identité
  (l'objet du niveau, ou son parent et son rang pour ce qu'un ennemi fait naître) : un combat ne
  dépend que de ce qui s'y passe, jamais de ce que les autres ennemis ont tiré avant ;
* chaque **zone** (entre deux points de contrôle le long de la route) attend, telle que placée, qu'un
  joueur passe à moins de 1 056 × 608 px de son point de contrôle ou d'un de ses éléments, puis vit
  sur sa propre horloge. Les cycles d'une zone (plateformes, lasers, patrouilles) partent de son
  réveil : une arrivée en avance **n'a plus à attendre un cycle commun au niveau** (le « CP3 fixé
  vers 39,5 s » et la fin « quantifiée » par l'ascenseur o364, ci-dessus, venaient de là). Le
  réalignement de phase ne sert plus qu'aux cycles d'une même zone, entre son réveil et le passage.

**Ce qui compte encore** à l'entrée d'une zone : l'état de Nova (vitesse, vie, énergie, pouvoirs) ;
et, dans la zone, le moment de chaque action : c'est l'habileté (celle de la machine aussi), plus
jamais la chance. Le test `tests/test_zone_clocks.cpp` le vérifie : le combat du Gardien après un
détour de 29 s (20 s au départ, 6 s sous le feu de la première fleur à spores) est, au bit près, celui
d'une arrivée directe ; avec les règles de 21, le même détour change la zone et le combat.

**Les courses d'avant.** La course livrée de la simulation 21 (`sylvanox_01` ANY%, révision 26,
71 258 ms) n'est plus montrée ni livrée (« Quand un niveau change », ci-dessus) : aucune course de la
machine n'existe pour la simulation 22 tant qu'une nouvelle n'est pas calculée et publiée. Pour en
repartir : `--seed-replay data/tas/sylvanox_01/ANY_PERCENT.cprz` (ses entrées sont lues sans contrôle
de version ; elles ne vont plus jusqu'à la sortie — « Course de départ : ne termine pas la catégorie
(utilisée jusqu'où elle va) » —, mais chaque section offre ses images à la recherche, qui continue
au-delà de l'endroit où la course diverge : vérifié sur 3 minutes, sans plantage), ou `--guide` (son
tracé seulement). Une nouvelle course livrée demande un entraînement complet (ADMINISTRATION › TAS ou
`--until-stopped`).

## États sauvegardés

`game/tas/ArenaWorld.h`, `engine/core/ArenaHeap.h`. Une course solo (son `GameWorld` et tout ce
qu'il possède — joueur, pouvoirs, entités, ennemis, boss et leurs parties, physique, événements,
minuteries, cinématiques, générateur aléatoire —, le `ResourceManager` et l'`AudioSystem` qu'il
utilise, et le nombre de pas) est construite **dans une arène** : un bloc de mémoire à adresse fixe
dont l'allocateur garde aussi sa comptabilité dans le bloc. Tant que l'arène est celle du fil
(`ArenaScope`), toutes les allocations C++ de ce fil s'y font (`operator new`, remplacé par
`tools/tas/HeapHooks.cpp` dans l'outil et les tests seulement — **jamais dans le jeu**). Un état
sauvegardé est la copie des octets utilisés du bloc ; le restaurer les recopie : chaque objet,
chaque pointeur entre objets et l'allocateur lui-même redeviennent exactement ce qu'ils étaient.
Rien du monde ne peut être oublié, quels que soient ses membres : c'est une copie profonde de toute
la mémoire de la course.

Ce qui doit rester hors de l'arène — la mémoire qui appartient à autre chose que le monde et qui
dure au-delà de l'appel qui l'alloue (le journal, le cache des traductions, les feuilles de parties
des boss lues une fois, les tables construites au premier usage, l'atlas des décors) — ouvre une
portée `ArenaOutside` : ses allocations vont au tas normal. Un état n'est valable que pour son
arène (ses pointeurs sont ceux de son bloc) : chaque fil de la recherche a la sienne.

Les tests (`tests/test_tas_savestate.cpp`) : sur le premier niveau de chaque planète et dans un
combat de boss (le giga-boss du Noyau en phase 5), N pas, un état sauvegardé, M pas (les caches
globaux lus une fois, comme les feuilles de parties d'un boss, se remplissent) ; restauré, les mêmes
M pas, deux fois, redonnent **la même empreinte à chaque pas** et **la même arène** (octets
utilisés, allocations vivantes, disposition de tous ses blocs : `Arena::layoutDigest`) ; pendant
ces pas, tout ce qui a été pris au tas normal (derrière `ArenaOutside`) lui est rendu : **rien de la
course ne reste hors de son arène** (compteurs des crochets, `heap::outsideCount`) ; après d'autres
entrées puis une nouvelle restauration, la même course encore, la mémoire libérée par la
restauration écrasée (rien ne doit encore s'en servir). Un monde dans une arène joue exactement
comme un monde sur le tas normal.

Les octets eux-mêmes ne sont pas comparés (2.95.1) : deux courses identiques peuvent laisser des
octets différents que personne n'a écrits — le bourrage d'une structure, la fin inutilisée d'une
chaîne courte que `std::string` de MSVC copie en entier depuis la pile (la pile, elle, n'est pas la
même d'une fois à l'autre). C'est ce que voyait le test sous Windows (« aethra_01 : les mêmes
entrées ne laissent pas les mêmes octets ») alors que la course était la même à chaque pas. La
restauration, elle, recopie tous les octets, ceux-là compris.

**Coût** (mesuré sur nos machines, 4 cœurs partagés et chargés) : un état sauvegardé de
« Les Ruines Suspendues » fait **1,3 Mo** (1,6 Mo au plus sur les premiers niveaux des planètes) ;
le sauver ou le restaurer coûte **0,2 à 0,3 ms**, le temps de 4 à 6 pas de simulation (un pas : 50 à
75 µs sur ce niveau). L'outil affiche ces coûts au début de chaque recherche.

## Audit du déterminisme

`tests/test_start_audit.cpp` : le premier niveau de chaque planète, lancé de six façons — intro
passée au premier pas, passée après 0,5 s, regardée jusqu'au bout ; avec l'affichage, le son, les
particules, les secousses, les préchargements du HUD et les temps de référence d'une vraie partie,
ou silencieux sans particules —, est le même monde au premier pas où Nova peut bouger, et le reste
après 20 s des mêmes entrées.

Un second test vérifie que l'audit voit une différence quand il y en a une : avec les règles de 18
(avant 2.92, le niveau continuait pendant l'intro), l'intro regardée ou passée ne donne pas le même
monde.

**Résultat (2.92.0, simulation 19)** : aucune divergence trouvée. Le départ retenu en 2.92 (le
niveau attend son chronomètre) rend bien le même monde quelle que soit la façon de lancer le
niveau ; rien n'a eu à changer dans la simulation (ni `kSimulationVersion`, ni empreintes). La
recherche vérifie aussi, après chaque section, que le monde est le même dans les arènes de tous
ses fils, et la course finale est rejouée sur le tas normal avec d'autres réglages d'affichage.

## Résultats

| Niveau | Catégorie | Meilleur temps trouvé par la machine | Essais simulés | Livrée avec | Morts, dégâts, collectibles |
|---|---|---|---|---|---|
| Les Ruines Suspendues (`sylvanox_01`) | ANY% | **1:12.908** | 23 225 603 | 2.106 (simulation 21) | 0 mort, 1 dégât, 20 sur 75 |

Points de passage : 9,758 s, 24,108 s, 35,092 s, 46,550 s, 56,908 s et 69,808 s. Trouvée par un
entraînement de nuit (l'IA du TAS, simulation 21) parti de la course livrée avant elle (1:23.900, 2.100 :
gardée pour les tests qui dépendent de sa forme, `tests/data/tas_old/sylvanox_01/`), vérifiée par la
lecture normale des replays du jeu (`verifyTasReplay`) et jamais à travers un mur. La première course
de la machine (1:26.692, 2.92, 20 min sur 2 fils) est dans l'historique du dépôt.

**Le front contre la rotation des fenêtres (2.106).** `sylvanox_01` ANY%, depuis la course livrée 1:12.908,
les deux entraînements en même temps sur la même machine (4 cœurs), 2 fils chacun, tours de 5 min, graine 1,
mémoire vide, 45 min chacun (`--rotate-windows` contre le front) :

| Stratégie | Meilleure course après 45 min | Premier gain vérifié | Tours (sections) |
|---|---|---|---|
| Rotation des fenêtres | 1:12.700 (−0,208 s) | tour 5 (sections 6 à 7), entre 20 et 25 min | 1-2, 3-4, 5-6, branche, 6-7, branche, 1-2, branche, 3-4 |
| Front | **1:12.583 (−0,325 s)** | tour 7 (section 7), entre 30 et 35 min | 1, 2, 3, 4, 5, 6, 7, branche, 7 (resté : il y gagnait) |

Les deux ont trouvé leurs gains dans la fin du niveau (sections 6 et 7 : le boss) ; le front y est arrivé
plus tard (une section par tour sans gain sur 1 à 6) mais y est resté tant qu'il gagnait, et finit 0,117 s
devant. Une seule mesure, une seule graine : l'écart est réel pour cette mesure, pas une loi ; la rotation
reste disponible (`--rotate-windows`). Le front est la stratégie par défaut.

**Priorités dans une arène (2.106).** La même course, la première arène (o222, section 4 : de 35,883 s à
44,350 s ; victoires : glowmites o216 36,408 s et o217 37,142 s, traqueur o218 37,975 s, golem o221
42,733 s, sentinelles o220 43,450 s et o219 44,342 s — le volant de gauche tué en dernier, comme le joueur
l'a vu). `cosmic_tas --target`, 10 min sur 2 fils par conseil :

| Conseil | Chemins qui le font | Le plus rapide d'entre eux : arène vidée | sa fin | Course entière plus rapide |
|---|---|---|---|---|
| « tue le chien plus vite » (o218:faster) | 17 sur 32 | **42,750 s** (−1,600 s ; o218 à 37,500 s) | estimée 70,683 s (ne rejoint pas) | non |
| « tue le volant de gauche en premier » (o219:first) | 0 sur 32 | — | — | non |
| les deux ensemble | 7 sur 61 | 43,392 s (−0,958 s ; o219 premier de sa vague à 42,050 s) | estimée 71,400 s | non |

Résultat honnête : la priorité change vraiment le combat (le chien tombe 0,475 s plus tôt, l'arène est
vidée jusqu'à 1,6 s plus tôt), mais ces arrivées en avance ne rejoignent pas la suite de la meilleure
course (son monde n'est plus en phase) : aucune course entière plus rapide en 10 minutes. Seul, « le
volant de gauche en premier » n'a donné aucun chemin où il tombe le premier de sa vague. Depuis, une telle
avance est donnée au directeur pour une branche qui la porte jusqu'à l'arrivée (ci-dessus) :

mesuré sur « tue le chien plus vite » (`--target o218:faster --target-out`, 8 min sur 2 fils : 23 chemins
sur 45 le font, le plus rapide arrive au CP4 **2,475 s** plus tôt que la meilleure course), puis la branche
qui garde ces quatre sections et entraîne la suite (`--branch … --branch-through 4`, 20 min sur 3 fils,
tours de 5 min, la moitié pour la branche) : **1:16.958**, 4,050 s plus lent que la meilleure course. L'avance
de l'arène ne tient pas : la suite, cherchée depuis un monde décalé, reste loin des sections 5 à 7 de la
meilleure course (affinées pendant des heures). Aucun gain mesuré pour ces deux conseils, ni seuls, ni
ensemble, ni portés par une branche en 20 minutes.

---

[← Retour à l'accueil (README)](../README.md)
