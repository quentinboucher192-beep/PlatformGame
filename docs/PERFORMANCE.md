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

## Le moniteur de performance

`engine/core/Perf.h` tient le compte de chaque image du fil principal. Il ne fait aucune allocation et ne prend
aucun verrou pendant la partie : des anneaux et des tables de taille fixe, écrits par le seul fil principal. Il
mesure :

* **les images** : nombre, moyenne, histogramme (le 1 % et le 0,1 % les plus lents), les pires, les **saccades**
  (≥ 50 ms) et les **arrêts** (≥ 250 ms), chacun avec l'**action qui l'explique** (la plus profonde qui pèse au moins
  la moitié de la plus longue de l'image), l'écran et le niveau ;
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
  plantage.

Les noms des actions sont des chaînes littérales en français, traduites à l'affichage comme tous les textes du jeu
(`data/i18n/en.json`). Hors du fil principal (tâches de fond, recherche de la machine), `PERF_SCOPE` ne fait rien.

## Les rapports

Ce sont des fichiers JSON du dossier utilisateur, sous-dossier `reports/` (à côté de `saves/` ; voir « Données
utilisateur » dans le [README](../README.md)). Il en existe quatre sortes :

| Sorte | Fichier | Quand |
|---|---|---|
| **Performance** | `performance_<date>_<n>.json` | Sur demande : « Générer un rapport de performance » dans ADMINISTRATION › Rapports. |
| **Lenteur** | `slow_…json` | Écrit seul à la fin d'une session qui a eu un arrêt ou au moins 3 saccades. Les 5 premières secondes, le temps que le jeu démarre, ne comptent pas. |
| **Blocage** | `hang_…json` | Le jeu ne répond plus depuis 5 s (voir plus bas). Le rapport est marqué « résolu » quand le jeu reprend. |
| **Plantage** | `crash_…json` (+ `.dmp` sous Windows) | Après un plantage, ou une session qui ne s'est pas fermée normalement, au lancement suivant. |

Chaque rapport porte son format (`"format": "cosmic.report"`), sa sorte, sa date (UTC), la version du jeu, un
**résumé en français** (« 143 images/s en moyenne · 2 saccades · Chargement du niveau : 412 ms ») et l'ordinateur
(système et version, moteur de rendu, définition de l'écran, processeurs logiques, mémoire, réglage « Images par
seconde »). Les rapports de performance et de lenteur ajoutent les images, les phases, les actions, la session
seconde par seconde, les dernières saccades et le fil des événements. Le jeu garde les **30 rapports les plus
récents de chaque sorte** : une série de rapports de performance n'efface jamais un plantage.

**Rien de personnel** : ni pseudonyme, ni adresse, ni nom de l'ordinateur. Le dossier personnel s'écrit `~`, et
tout autre chemin vers un dossier personnel (`/home/<nom>/`, `C:\Users\<nom>\`) perd son nom.

## Blocages

Un fil de surveillance regarde, quatre fois par seconde, quand le fil principal a commencé sa dernière image. Après
**5 s** sans nouvelle image, le jeu est bloqué. La surveillance écrit alors un rapport de blocage : où en était le
jeu (ses actions en cours, de l'extérieur vers l'intérieur, avec leur durée), l'écran, le niveau, les dernières
images et le fil des événements. Elle **n'arrête jamais le jeu**. Quand les images reviennent, le rapport devient
« Bloqué 7,3 s, puis le jeu a repris ». Une pause de tout le programme (ordinateur en veille, débogueur) n'est pas un
blocage : la surveillance qui se réveille très en retard recommence son compte. La surveillance ne tourne pas dans
les parties sans fenêtre.

## Plantages

Chaque session garde ouvert un **marqueur** dans `reports/` (`session_<pid>.marker`), verrouillé tant que le jeu
tourne. Il dit quel jeu tourne, et la surveillance y note ses rapports de blocage. En cas de plantage, le
gestionnaire écrit ce qu'il sait à la fin de ce fichier déjà ouvert, sans rien allouer :

* **Windows** : `SetUnhandledExceptionFilter`, avec l'exception, son module et son décalage, la pile d'appels (noms
  lus par dbghelp quand les symboles sont présents) et un **minidump** (`MiniDumpNormal`) rangé à côté du rapport.
  dbghelp n'est lié que sous Windows ;
* **Linux** : les signaux SIGSEGV, SIGBUS, SIGFPE, SIGILL et SIGABRT (pile lue par `backtrace()`, sur une pile de
  secours pour qu'un débordement de pile soit lui aussi rapporté), puis le signal suit son cours normal ;
* **partout** : `std::set_terminate`, pour une exception que personne n'a rattrapée (avec son message).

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
  * plantage : la cause, le code, l'adresse, le message, les actions en cours, la **pile d'appels** (ou pourquoi il
    n'y en a pas) et le minidump ;
  * puis l'ordinateur et le fichier (nom, taille).

Tout se fait au clavier, à la manette et à la souris : ↑ ↓ dans la liste, puis l'aperçu qui défile en suivant le
curseur ; A / Entrée sur un bouton ; la molette fait défiler. Les textes sont mesurés et ajustés à leur place
(test « ADMINISTRATION > Rapports », 1280 × 720 et 1920 × 1080, français et anglais).

## Pour les développeurs

* Marquer une action coûteuse : `PERF_SCOPE("Chargement du niveau");` en tête du bloc. Le nom est une chaîne
  littérale en français, jamais construite à l'exécution, et reçoit sa traduction dans `data/i18n/en.json`
  (`python3 tools/i18n/extract.py --check`).
* Le code : `engine/core/FramePacer.h` (plafond), `Perf.h` (moniteur), `PerfReport.h` (rapports de performance et de
  blocage), `Reports.h` (fichiers, liste, nettoyage), `Watchdog.h` (surveillance), `CrashGuard.h` (marqueur et
  gestionnaires), `Diagnostics.h` (mise en route par `main.cpp`), `ui/screens/AdminReports.h` (l'onglet). Les icônes
  sont générées par `tools/assetgen/environment/report_icons.py` (`--check`).
* Les tests : `build/bin/cosmic_tests "perf"`, `"reports"`, `"watchdog"`, `"crash reports"`, `"frame rate"`,
  `"ADMINISTRATION > Rapports"` (`tests/test_perf.cpp`), et `tests/test_determinism.cpp`, inchangé.

---

[← Retour à l'accueil (README)](../README.md)
