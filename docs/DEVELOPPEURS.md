[← Retour à l'accueil (README)](../README.md)

# Travailler à plusieurs sur Cosmic Platformer

Ce guide s'adresse à un développeur qui rejoint le projet, seul ou avec son propre assistant Claude.
Il dit comment obtenir l'accès, comment se partager le travail sans se gêner, et renvoie aux guides
détaillés plutôt que de les recopier. Les règles du projet sont dans `CLAUDE.md`, à la racine du dépôt :
les lire avant toute modification (Claude les lit tout seul à chaque session).

## 1. Obtenir l'accès

1. **Dépôt GitHub** : le propriétaire vous invite comme collaborateur
   (`quentinboucher192-beep/PlatformGame` › Settings › Collaborators › Add people). Acceptez
   l'invitation reçue par courriel ou sur GitHub.
2. **Avec Claude dans le navigateur** : reliez votre compte GitHub à votre compte Claude
   (<https://claude.ai/connect-github>), puis ouvrez une session sur <https://claude.ai/code> avec
   ce dépôt. Chaque développeur a **ses propres sessions** : une conversation ne se partage pas
   d'un compte à l'autre, le dépôt et sa documentation font le lien.
3. **Sur votre ordinateur** : `git clone`, puis compilez ([BUILDING.md](BUILDING.md) : Windows avec
   Visual Studio 2022, Linux avec GCC ou Clang, CMake ≥ 3.24).

Ce qui **n'est pas** dans le dépôt, et ne doit jamais y entrer : les clés Cloudflare, les jetons
d'administration, les mots de passe. Ils restent dans l'environnement de celui qui publie
([online/SECRETS.md](online/SECRETS.md)). Le jeu se compile, se teste et se joue sans eux.

## 2. Compiler et tester

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target cosmic_tests CosmicPlatformer cosmic_tas
./build/bin/cosmic_tests "pyralis"      # seulement les tests dont le nom contient « pyralis »
./build/bin/cosmic_tests                # toute la suite (environ une heure)
cd server && npm ci && npx vitest run   # le serveur Cosmic Online (Node.js 22)
```

Avant de pousser, en plus des tests touchés par la modification :

| Vérification | Commande |
|---|---|
| Traductions (tout texte nouveau a son anglais) | `python3 tools/i18n/extract.py --check` ([I18N.md](I18N.md)) |
| Liens de la documentation | `python3 tools/docs/check_links.py` |
| Catalogues des assets (après un ajout d'image) | `python3 tools/assets/asset_versions.py --check` et `python3 tools/assets/code_refs.py --check` |

## 3. Se partager le travail

**Une branche par développeur.** Chacun pousse sur la sienne (par exemple `dev-prenom`) et
récupère souvent celle de l'autre (`git fetch` puis `git merge`). Deux sessions qui poussent sur
la même branche se marchent dessus.

**Un seul responsable à la fois pour ce qui ne se fusionne pas bien** :

| Sujet | Pourquoi | Règle |
|---|---|---|
| Versions de la simulation : `kSimulationVersion`, `kCoopSimulationVersion` (`game/online/LevelFingerprint.h`), `COOP_SIMULATION_VERSION` (`server/src/coopRace.ts`) | toute règle qui change le déroulement d'une partie les fait passer, avec les empreintes de référence des tests (`tests/test_determinism.cpp`, `tests/test_tutorial.cpp` ; le monde livré de l'Outremonde a les siennes, une par région livrée, dans `tests/test_outremonde_charge.cpp` : elles suivent aussi les chiffres de son bestiaire, et le test donne les valeurs à réécrire quand ils changent exprès) | annoncer le changement ; un seul passage de version par livraison |
| Numéro de version du jeu et migrations du serveur (`server/migrations/NNNN_*.sql`) | deux publications ne peuvent pas prendre le même numéro | seul celui qui publie y touche |
| Niveaux de la campagne (`data/levels/*.json`) | ils sont **générés** par `tools/levelgen`, jamais édités à la main | une personne par planète à la fois |
| Textures (`assets/`) | une texture réservée par l'autre ne se modifie pas | ajouter une nouvelle planche plutôt que modifier une existante |
| Fichiers générés (`data/assets/asset_versions.json`, `data/assets/code_refs.json`, `server/src/objectTypes.json`) | ils se recalculent | après une fusion, les régénérer au lieu de résoudre les conflits à la main |

## 4. Modifier un niveau de la campagne

1. Modifier le script du niveau (`tools/levelgen/<niveau>.py`, outils communs dans
   `tools/levelgen/levelkit.py`) et augmenter sa `revision`.
2. Générer : `python3 tools/levelgen/<niveau>.py`.
3. Passer la chaîne de la campagne, en régénérant le niveau entre deux étapes :
   `CosmicPlatformer --headless --seal-levels tools/levelgen/seals`,
   `--plan-stations tools/levelgen/stations`, `--plan-power-keys tools/levelgen/power_keys`,
   `--rate-levels data/levels/ratings.json`, puis `--analyze-levels <dossier>` pour vérifier que
   le niveau se termine ([LEVEL_FORMAT.md](LEVEL_FORMAT.md), [CAMPAIGN_ARENAS.md](CAMPAIGN_ARENAS.md)).
4. Maquette pour relire le niveau d'un coup d'œil :
   `python3 tools/levelgen/mockup.py data/levels/<niveau>.json maquette.png`.
5. Temps des médailles : à partir de la course de la machine (`cosmic_tas`, [TAS.md](TAS.md)).
6. Un niveau modifié change d'empreinte : ses classements repartent de zéro
   ([online/CAMPAIGN_REVISIONS.md](online/CAMPAIGN_REVISIONS.md)).

## 5. Publier une version (une seule personne)

1. `python3 tools/release/bump_version.py X.Y.Z notes.json` (notes en `[[français, anglais], …]`),
   puis `python3 tools/assets/asset_versions.py` et `python3 tools/assets/code_refs.py`.
   Le numéro entre dans le code par un en-tête que CMake écrit, `CosmicVersion.h`
   (`cmake/CosmicVersion.h.in`) : un fichier qui utilise `COSMIC_VERSION_STRING` l'inclut, et une nouvelle
   version ne recompile que ces fichiers-là (une quarantaine), plus tout le jeu.
2. Commit, push : la CI de GitHub compile, teste et fabrique l'installateur Windows (artefact
   « CosmicPlatformer-Setup », environ une heure ; toute la CI environ deux heures)
   ([BUILDING.md](BUILDING.md#installateur-windows)).
3. Staging, une fois la CI réussie et le jeu recompilé à la nouvelle version :
   `tools/release/publish_staging.sh X.Y.Z <run de la CI> <numéro de migration>`, puis commit de la
   migration créée, avec `[skip ci]` ([online/DEPLOYMENT.md](online/DEPLOYMENT.md)).
4. La production ne se touche qu'avec l'accord du propriétaire.

## 6. Où en est le projet

À la 2.197.0 (décembre 2026) : simulation 35, coopération 18, génération des classements 9 ;
prochaine migration du serveur : 0380. L'historique de chaque version est dans le
[README](../README.md#historique-des-versions) ; la liste des chantiers à venir est tenue par le
propriétaire du projet, à demander avant de commencer un gros sujet.

[← Retour à l'accueil (README)](../README.md)
