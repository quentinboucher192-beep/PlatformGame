[← Retour à l'accueil (README)](../README.md)

# Le compagnon de Nova (2.160, rythme et compte : 2.161)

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
**2.161** : après les **5 premiers niveaux** terminés dans la journée, chacun rapporte **moitié
moins** (revenir chaque jour compte plus que tout jouer d'un coup).

**2.161 : niveaux 1 à 50, puis des niveaux « étoiles » sans fin.** Jusqu'à 50,
`Companion::xpForLevel` : 120 × (n − 1) + 30 × (n − 1)(n − 2) lumen pour le niveau n (76 440 pour
Supernova) ; ensuite chaque niveau coûte 2 500 lumen de plus et ajoute une **étoile** (une
couronne de 10 étoiles au plus au-dessus de lui, un anneau doré par dizaine, trois au plus).
Repères (joueur régulier, environ 4 niveaux par jour, `tests/test_companion.cpp`) : la campagne
seule mène vers le niveau 15, Supernova arrive après environ trois mois, une étoile tous les
trois jours ensuite.

Cinq stades : **Étincelle** (1), **Lueur** (8 : une queue et deux flammes), **Feu follet**
(18 : des étincelles en orbite), **Astre** (32 : des rayons, une couronne), **Supernova** (50 :
un anneau). Neuf couleurs, chacune ouverte par un niveau (Cyan 1, Ambre 4, Violet 8, Rose 13,
Émeraude 18, Solaire 25, Givre 32, Nébuleuse 40, Supernova 50). Une sauvegarde de la 2.160
(niveaux 1 à 30, plus rapides) garde les couleurs qu'elle avait ouvertes ; son niveau est
recompté avec les règles de la 2.161.

## Règles techniques

* **Affichage seul** : la simulation, les replays, les empreintes et les classements ne lisent
  jamais le compagnon ; il est dessiné après le monde, en formes (aucune texture).
* Sauvegarde locale : `saves/companion.json` (`SaveFile`, version 2 ; la version 1 de la 2.160
  est migrée). Jouable hors ligne et sans compte.
* **2.161, avec un compte** : le compagnon voyage dans les copies de la progression (fichier
  `companion`, `docs/online/DEVICES.md`). En restaurant une copie : le plus de lumen, la série du
  dernier jour joué, le meilleur de chaque compteur ; le nom, la couleur et l'affichage choisis
  sur cet ordinateur restent (`Companion::merge`). Les lumen sont calculés par le jeu : le
  serveur borne la taille du fichier, ce n'est pas un anti-triche (rien de classé n'en dépend).
* Les lumen viennent des vraies parties (`RunResult` du niveau terminé) : aucune donnée fictive.
* Tests : `tests/test_companion.cpp`.
