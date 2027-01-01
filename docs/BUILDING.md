[← Retour à l'accueil (README)](../README.md)

# Compilation, tests et installateur

## Prérequis

| Plateforme | Outils |
|---|---|
| Windows | Visual Studio 2022 (charge de travail « Développement Desktop en C++ ») ou Build Tools 2022, CMake ≥ 3.24, Git ; Inno Setup 6 pour l'installateur |
| Linux | GCC ≥ 12 ou Clang ≥ 15, CMake ≥ 3.24, Ninja (conseillé), Git, paquets de développement X11 / Wayland / audio requis par SDL3 (voir `.github/workflows/build.yml`), `libcurl4-openssl-dev` pour Cosmic Online |
| Serveur Cosmic Online (facultatif) | Node.js 22 — voir [online/INSTALL.md](online/INSTALL.md) |

Les dépendances sont téléchargées par CMake (`FetchContent`) au premier configure, à des
versions épinglées avec empreinte SHA-256 (`cmake/Dependencies.cmake`) :
SDL 3.4, SDL_image 3.4 (décodeurs intégrés), SDL_ttf 3.2 (FreeType intégré), SDL_mixer 3.2
(décodeurs intégrés), nlohmann/json 3.12, miniz 3.1. Ensuite, aucune connexion n'est
nécessaire, ni pour compiler ni pour jouer.

Option : `-DCOSMIC_USE_SYSTEM_DEPS=ON` utilise des bibliothèques déjà installées
(`find_package`) au lieu de les télécharger.

Client HTTP de Cosmic Online : WinHTTP sous Windows (fourni par le système), libcurl ailleurs
(`find_package(CURL)`). Sans libcurl, ou avec `-DCOSMIC_ONLINE_HTTP=OFF`, le jeu se compile
sans réseau : Cosmic Online indique alors « Réseau indisponible ».

## Windows (Visual Studio)

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
build\bin\CosmicPlatformer.exe
```

Le runtime MSVC est lié statiquement : le jeu ne nécessite aucun redistribuable.
Le dossier `build/bin/` contient le jeu, les DLL SDL et les tests ; lancé depuis l'arbre de
compilation, le jeu trouve `assets/` et `data/` dans les sources.

On peut aussi ouvrir le dossier directement dans Visual Studio (« Ouvrir un dossier »,
prise en charge CMake native).

## Linux

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/bin/CosmicPlatformer
```

## Les tests

`ctest` lance `cosmic_tests --jobs 4` : la suite sur quatre processus, chacun prenant le test suivant que personne n'a encore
pris (l'ordre du registre), avec son propre dossier temporaire. Chaque test dit son temps en finissant, et la fin liste les
vingt plus longs. La CI lance le programme lui-même (pas `ctest`, qui ne montre rien avant la fin) et l'arrête au bout de
5 heures, avant la limite de 6 heures du travail : un travail trop long échoue en disant où il en était, au lieu d'être
annulé. Un filtre (une partie du nom, plusieurs séparées par « | ») : `cosmic_tests --jobs 4 "outremonde lecons|formes"`.

## Compilation croisée Windows depuis Linux (MinGW-w64)

```
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-win
```

Les exécutables produits ne dépendent que des DLL système et des DLL SDL3 fournies
(libstdc++, libgcc et winpthread sont liés statiquement). Les tests peuvent tourner sous
Wine : `wine build-win/bin/cosmic_tests.exe`.

## Tests

`cosmic_tests` regroupe :

* tests unitaires : maths, collisions SAT, physique (sol, plateformes traversables),
  chemins sûrs, entrées et sérialisation des contrôles, sauvegardes versionnées et
  migration v1 → v2, chrono indépendant de la fréquence d'images, records / médailles /
  score ;
* gameplay : hauteur de saut conforme aux paramètres, accélération / friction, double saut
  et Dash, ennemi qui détecte, attaque et meurt ;
* niveau : chargement et aller-retour JSON du premier niveau, puis **traversée simulée**
  des passages obligatoires (mur de double saut, gouffre du Dash, falaise à l'Impulsion,
  passage en glissade, barrière de téléportation, arène à vagues, mini-boss en 3 phases,
  sortie et cinématique de fin) ;
* packages : SHA-256, export complet, import sur un « autre PC » sans les assets
  d'origine, refus des archives corrompues et malveillantes (chemin `..`, bibliothèque
  `.dll`, empreinte modifiée, version future, bombe ZIP, fichier non-ZIP) ;
* Cosmic Online (`cosmic_tests online`, `cosmic_tests globe`) : enveloppes JSON, cache,
  session protégée, format et enregistrement des replays, file locale, renouvellement et perte
  de session, repli sur le cache hors ligne, synchronisation après coupure, non-blocage du
  thread principal, client HTTP réel face à un serveur TCP local défaillant (refus, délai,
  coupure, réponse illisible, réponse trop grosse, annulation), logique du globe. Le test de
  bout en bout contre un vrai serveur s'active avec `COSMIC_ONLINE_TEST_URL` et
  `COSMIC_ONLINE_TEST_ADMIN_TOKEN` (voir [online/INSTALL.md](online/INSTALL.md)).

Les tests utilisent un dossier utilisateur temporaire et ne touchent jamais aux vraies
sauvegardes. `cosmic_tests <filtre>` n'exécute que les tests dont le nom contient le filtre.

## Vérifications automatiques en jeu

L'exécutable accepte des options pour les vérifications sans intervention :

```
CosmicPlatformer --headless --level sylvanox_01 --frames 900 --shot 600:zone1.png
CosmicPlatformer --headless --level sylvanox_01 --spawn 3200,700 --input "0:right;60:right,jump;90:" --frames 300
```

`--headless` utilise une fenêtre cachée et des images de 1/60 s fixes ; `--shot <image>:<fichier>`
enregistre une capture PNG au chemin donné (F12 en jeu écrit dans `screenshots/` du dossier
utilisateur) ; `--input` rejoue des actions scriptées (identifiants d'`Action` : `jump`,
`attack`, `interact`… ; depuis la 2.24 les pouvoirs se déclenchent par la touche de leur
emplacement, `power_slot_1` à `power_slot_8`) ; `--user-dir` isole les données.
`--ride <monture>` (2.157, ex. `--ride wyverne`) fait partir Nova sur cette monture (une
créature domptable de `data/enemies`), en entraînement : la partie ne compte pour aucun record.

### Captures pour la documentation (2.70)

Les images et mini-films de `docs/media/` sont tournés par le jeu lui-même, sans écran
(`SDL_VIDEODRIVER=offscreen`), une capture `--shot` par image du film. Pour mettre en scène une
partie à plusieurs, deux options **réservées aux captures** (elles ne font rien sans `--headless`,
ne touchent ni la simulation, ni les classements, ni le serveur) :

```
CosmicPlatformer --headless --raid-test bras_droit:8:4:2 --spawns "2180,576;672,416;1856,224;2976,416" \
    --input "60:attack;68:" --input2 "0:" --input3 "0:" --input4 "0:" --frames 1800 --shot 900:raid.png
CosmicPlatformer --headless --coop-test confins_02:3 --spawns "1320,618;1380,618;1440,618" \
    --input "0:right" --input2 "0:left" --input3 "30:right,jump;60:right" --frames 1200 --shot 600:coop.png
```

* `--raid-test <branche>:<zone>[:<joueurs>[:<phase>[:<invincible 0|1>]]]` : le test des
  administrateurs (ADMINISTRATION › Raids › « Tester le raid »), sans compte : seul, en local,
  jamais rapporté, badge « TEST ADMIN · non classé » ; le gigaboss réglé pour `<joueurs>` (2 à 8)
  et commencé à `<phase>` ; invincible par défaut. `<zone>` = `vestiaire` : le vestiaire de la
  branche (2.76.2). 2.78 : `--raid-contrib` ouvre le « Tableau des contributions » par-dessus le menu du raid (celui
  de la pause depuis le §42 de RAIDS.md) à la première zone terminée (les vrais chiffres du test, rien n'est envoyé ; [RAIDS.md §26](RAIDS.md#26-chacun-sa-zone-toutes-les-embuscades-avant-lantre-le-vestiaire-de-lantre-et-le-tableau-des-contributions-278)).
  `<branche>` peut aussi être l'arène d'essai d'un gigaboss (`jardinier:1` : le Jardinier, `colosse:1` : le Colosse de givre,
  `forgeron:1` : le Forgeron-fourneau, `pelerin:1` : le Pèlerin, `sentinelle:1` : la Sentinelle du raid « L'Horloger », [HORLOGER.md](HORLOGER.md)) ; `--raid-bot` fait jouer le siège 1 par un joueur simulé dès le début
  (sinon il passe en pilote automatique au bout de 15 s sans touche). `--rule-seed <n>` (le Cadran Central,
  `horloger_cadran:1`) : la graine qui tire les règles de ses salles instables (0 : l'ordre du générateur ; HORLOGER.md §19).
* `--i18n-audit <fichier>` (2.76.2) : chaque texte dessiné resté dans l'autre langue, une ligne JSON
  par texte (avec `--lang en` : ce qui reste en français ; voir [I18N.md](I18N.md)).
* `--raid-sim <joueurs 14-56>[:<vitesse 1|2|4>[:<onglet 0-6>]]` (2.77 ; §41 de RAIDS.md : toujours sept groupes) : « Simuler un raid complet »
  sans compte (en local, rien n'est envoyé), vous dans le groupe 1 ; l'onglet ouvre le panneau du raid (groupes,
  contributions, événements du monde, carte du titan, et depuis le §42 ce qu'il reste à faire, groupe, journal). `--raid-sim-menu` : ses réglages, tels que « Tester le raid »
  les montre (rien n'est lancé).
* `--coop-test <niveau>[:<joueurs>]` : une équipe de 2 ou 3 sur un même PC, sur n'importe quel niveau
  (hors classement, comme toute partie sur un même PC). 2.131 : `--coop-view <k>` montre l'écran du joueur k tel
  qu'une partie en ligne le montre (sa caméra le suit seul, son HUD de joueur seul, les flèches vers les autres).
* Chaque siège joue son script : `--input` pour le joueur 1, `--input2` … `--input8` pour les
  suivants (même format que `--input`) ; un siège sans script reste libre dans un raid. `--spawns
  "x,y;x,y;;x,y"` place chaque joueur (pieds, pixels du monde ; une place vide garde celle du niveau).
* `--asterion-film [<secondes>]` et `--story <boss>@<secondes>` lancent le film d'Asterion et les
  histoires des giga-boss à partir de cet instant ; `--asterion-ensemble [<secondes>]` (§43 de RAIDS.md) « Le Balancier »
  tel qu'il se regarde ensemble après la chute, sa carte des clans avec son texte générique (« Après Asterion » et
  `--asterion-apres` n'existent plus).
* `--raid-screen <event|titan|branch|results|world>:<id de l'événement>[:<branche>]` ouvre la fiche,
  la carte du titan, la carte d'une branche, les résultats ou le classement mondial d'un événement de
  raid, comme depuis CLANS › RAIDS (avec le compte connecté et ses vraies données).

Les images sont ensuite assemblées en GIF avec ffmpeg (palette optimisée : `palettegen` /
`paletteuse`, 640 px de large, 10 à 12 images par seconde). `python3 tools/docs/check_links.py`
vérifie que chaque lien et chaque image des fichiers `.md` mène à un fichier du dépôt, et que
chaque page atteinte depuis le README a son lien « ← Retour » en tête et en fin.

## Installateur Windows

```
powershell -ExecutionPolicy Bypass -File installer\build_installer.ps1
```

Le script configure, compile en Release, exécute les tests, prépare l'installation avec
`cmake --install build --config Release --prefix build\stage`, puis compile
`installer\CosmicPlatformer.iss` avec Inno Setup. Résultat :
`installer\Output\CosmicPlatformer-Setup-2.1.0.exe`.

### Releases GitHub automatiques (2.93)

Le job « Release GitHub (automatique) » de `.github/workflows/build.yml` publie une release GitHub
**une fois par version**, pour chaque envoi sur la branche de développement, dès que le job Windows
a produit l'installateur (2.95 : même si l'un de ses tests a échoué — les notes le disent alors ;
un job annulé ou sans installateur ne publie rien). Il ajoute l'installateur et des notes en français et en anglais, prises
dans `data/news/changelog.json` pour toutes les versions depuis la release précédente
(`tools/release/notes.py`), avec le SHA-256 de l'installateur. Une version déjà publiée est
ignorée : les envois suivants à la même version ne changent rien. Les releases sont marquées
« pré-version » tant que le jeu n'est livré que sur le serveur de test.

L'installateur :

* demande d'abord la **langue** (français ou anglais, présélectionnée d'après Windows) :
  il s'affiche dans cette langue (licence `license_fr.txt` / `license_en.txt` comprise) et
  l'écrit dans `language.ini` à côté du jeu, qui démarre dans cette langue (voir
  [I18N.md](I18N.md)) ;
* installe dans `C:\Program Files\Cosmic Platformer` (ou dans le profil si l'utilisateur
  n'est pas administrateur) ;
* crée les raccourcis du menu Démarrer (jeu, éditeur de niveaux, éditeur d'ennemis,
  documentation, dossier des sauvegardes, désinstallation) et, en option, sur le Bureau ;
* associe, en option, les fichiers `.cplanet` au jeu (double-clic = écran d'import) ;
* propose de lancer le jeu à la fin ;
* à la désinstallation, **conserve** les sauvegardes, records, créations et packages
  (`%APPDATA%\CosmicStudio\CosmicPlatformer`) sauf si l'utilisateur répond *Oui* à la
  question dédiée (réponse par défaut : *Non*).

Le workflow GitHub Actions `.github/workflows/build.yml` effectue la même chaîne sur
Windows (MSVC + tests + installateur publié en artefact) et compile / teste sous Linux.

## Régénérer le contenu

* Assets : `python3 tools/assetgen/generate_all.py` (Python 3, Pillow, NumPy ; ffmpeg pour
  l'encodage OGG). Déterministe (graines fixes), écrit dans `assets/`.
* Niveau officiel : `python3 tools/levelgen/sylvanox_01.py` réécrit
  `data/levels/sylvanox_01.json`.

---

[← Retour à l'accueil (README)](../README.md)
