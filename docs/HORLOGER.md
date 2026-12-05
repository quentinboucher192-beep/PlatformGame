[← Retour aux raids de clan (RAIDS.md)](RAIDS.md) · [← Retour à l'accueil (README)](../README.md)

# Raid de clan « L'Horloger »

Le raid 2 : les six mondes sous le dôme de l'Échappement, la montre grande comme une lune des films de transition
([RAIDS.md §34](RAIDS.md#34--le-balancier--et--encore-un-tour---les-films-de-transition-avant-premières-du-raid-2-282)).

## Le Jardinier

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
  mur, sur 216 px de haut : le sol et les deux premiers étages) tant que son écorce tient ; elles blessent (aucun bouclier
  n'arrête les épines où l'on se tient) et rejettent vers le milieu. Quand son ressort se bloque, elles reculent (160 px/s) : la pression de placement se relâche.
* **Les remontoirs** (phases 2 et 3, son écorce : rien ne le blesse) : ses **quatre remontoirs** (deux au sol, à 58 tuiles
  des murs ; deux sur des corniches hautes, à 44 tuiles des murs : tous hors de portée des ronces), le cadre des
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

### Son arène (`tools/levelgen/raid_jardinier.py`)

`lair(A, spec, n, low=None, objective=…)` écrit la zone `n` d'une branche avec le module du raid (`A` : `Zone`, `tr`,
`T`, comme `raid_skullmaw.lair`) : l'antichambre (son passage vers la zone `low`), puis l'arène au format des antres
(`metadata.raid.arena` : 200 tuiles de large, sol à la rangée 62), six étages de corniches, ses remontoirs, ses orbes
de vie cachés révélés à chaque phase, et ses règles (`rules()`, les nombres que lit sa routine). Le raid « L'Horloger »
la posera derrière la porte scellée de sa Serre d'Avant (identifiant d'ennemi `jardinier`).

En attendant, lancé seul, le script écrit son **arène d'essai** (`data/raids/essais/jardinier` : une branche d'une
zone, son antre) : `raid::Branch::builtin("jardinier")` la lit (jamais dans les branches d'Asterion ni dans « Simuler un
raid complet ») ; ADMINISTRATION › Raids › « Tester le raid » la propose après les branches du titan
(`raid::Branch::trials()`, `testable()`) ; `--raid-test jardinier:1:8:<phase> --raid-bot` la filme
([BUILDING.md](BUILDING.md)). `--check` compare sans écrire.

### Sa fiche et ses statistiques

`data/raids/horloger_sheets.json` (le format des fiches d'Asterion : des mots, chaque nombre lu dans ses règles) :
CLANS › RAIDS › Fiches (la liste devient « FICHES DES RAIDS ») et STATISTIQUES › Boss (catégorie « RAID L'HORLOGER ») :
son nom, ses phases, ses attaques dépliables avec leur exemple joué par le moteur, ses six mécanismes avec un schéma
animé (le coin des cisailles, la graine et la liane, les ronces, les remontoirs, la sève, le cadran de l'heure folle),
sa difficulté, ses statistiques (vie de 2 à 8 joueurs, phases, dégâts en cœurs, parties), « Où frapper ». Pas de badge :
ses récompenses viendront avec son raid ; son combat d'essai ne compte pour rien.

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

`kSimulationVersion`, `kCoopSimulationVersion`, `kRankingGeneration` et les empreintes de référence ne changent pas :
l'arène et le combat sont nouveaux, `setArenaTempo` vaut 1 partout ailleurs (mêmes calculs, l'empreinte ne le lit que
s'il diffère de 1), et aucun niveau solo, de coopération ni d'Asterion ne contient le Jardinier. `TITAN_REVISION` (Asterion)
ne change pas ; son arène d'essai a sa propre révision (`TRIAL_REVISION` 1). Fichiers générés mis à jour : ses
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

[← Retour aux raids de clan (RAIDS.md)](RAIDS.md) · [← Retour à l'accueil (README)](../README.md)
