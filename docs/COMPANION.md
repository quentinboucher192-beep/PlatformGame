[← Retour à l'accueil (README)](../README.md)

# Le compagnon de Nova (2.160)

Un petit être de lumière qui accompagne Nova. Il naît d'un **œuf stellaire** (menu principal ›
icône du compagnon › « Faire éclore »), la suit ensuite dans chaque niveau et grandit avec les
niveaux que le joueur termine.

## Ce qu'il fait

* **Dans les niveaux** : il flotte derrière l'épaule de Nova (un ressort souple : il traîne
  un peu, puis la rattrape), regarde où il va, saute de joie à chaque éclat ramassé, devient
  triste quand Nova tombe et fait la fête à l'arrivée. On peut le cacher (« L'emmener dans les
  niveaux », écran du compagnon). Il n'apparaît pas dans le tutoriel (Bip y est déjà).
* **Écran « COMPAGNON »** : la créature en grand (un clic ou « Caresser » : elle est contente),
  son niveau et ses lumen, la série de jours et le bonus du jour (avec le temps restant avant
  minuit), ses cinq stades, ses couleurs, son nom (« Lumi » par défaut) et l'option d'affichage.
  Un niveau gagné depuis la dernière visite y est fêté (une évolution plus fort).
* **Menu principal** : son icône le montre vivant ; une pastille signale l'œuf à faire éclore
  ou un niveau gagné pas encore vu. La carte de l'icône dit où en sont le bonus et la série.

## Lumen, niveaux, stades

Un niveau terminé (jamais un entraînement, un test de l'éditeur ni une partie avec
réapparitions) rapporte des **lumen** (`Companion::runLumen`) :

| Source | Lumen |
|---|---|
| Niveau terminé | 30 |
| Première victoire sur ce niveau | +60 |
| Éclats et reliques ramassés | +1 chacun, au plus +60 |
| Reliques | +15 chacune |
| Secrets | +20 chacun |
| Boss vaincus | +40 chacun |
| Médaille Bronze / Argent / Or / Platine | +10 / +20 / +35 / +50 |

**Bonus du jour** : le premier niveau terminé d'une journée (heure locale) compte **×2**, et
**×3** dès **7 jours d'affilée**. Un jour sans niveau terminé remet la série à 1.

Niveaux 1 à 30 (`Companion::xpForLevel` : 60 × (n − 1) + 12 × (n − 1)(n − 2) lumen pour le
niveau n). Cinq stades : **Étincelle** (1), **Lueur** (5 : une queue et deux flammes),
**Feu follet** (12 : des étincelles en orbite), **Astre** (20 : des rayons, une couronne),
**Supernova** (30 : un anneau). Neuf couleurs, chacune ouverte par un niveau (Cyan 1, Ambre 3,
Violet 6, Rose 9, Émeraude 13, Solaire 17, Givre 21, Nébuleuse 25, Supernova 30).

## Règles techniques

* **Affichage seul** : la simulation, les replays, les empreintes et les classements ne lisent
  jamais le compagnon ; il est dessiné après le monde, en formes (aucune texture).
* Sauvegarde locale : `saves/companion.json` (`SaveFile`, version 1). Hors ligne, sans compte.
* Les lumen viennent des vraies parties (`RunResult` du niveau terminé) : aucune donnée fictive.
* Tests : `tests/test_companion.cpp`.
