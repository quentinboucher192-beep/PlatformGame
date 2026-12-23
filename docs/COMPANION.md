[← Retour à l'accueil (README)](../README.md)

# Le compagnon de Nova (2.160, rythme et compte : 2.161, compagnons des planètes : 2.162, œuf mystère : 2.168)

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

## Les compagnons des planètes (2.162)

Chaque planète **terminée** (tous ses niveaux officiels, `Progression::planetCompleted`) confie à
Nova un nouvel œuf. Lumi est là dès le départ ; les sept autres, dans l'ordre de la campagne :

| Planète | Compagnon | Ce qui le distingue |
|---|---|---|
| Sylvanox | Mousse, esprit-feuille | une pousse sur la tête, une crête de feuilles, des feuilles qui tombent |
| Pyralis | Braise, salamandre de braise | une queue enroulée à la flamme, quatre pattes, des braises qui montent |
| Glacior | Frimas, chouette de givre | des aigrettes, des ailes qui battent, de grands yeux cerclés, un bec |
| Aethra | Ondine, méduse céleste | une collerette, des tentacules au lieu de la traîne |
| Noyau stellaire | Pépite, petite étoile | cinq pointes qui tournent, plus longues à chaque stade |
| Drakonys | Drakko, bébé dragon | deux cornes, des ailes de chauve-souris |
| Les Confins | Ombre, ombre du vide | un corps sombre, des volutes qui vacillent, des yeux qui brillent |

* **Un seul à la fois** suit Nova : on le choisit dans la rangée en haut de l'écran Compagnon
  (souris, clavier, manette). Une planète pas encore terminée y montre « ? » et « Terminer … ».
* Chacun a **son propre niveau, son nom, sa couleur** (la première est sa couleur « Naturel ») et
  ses couleurs gardées ; seul celui qui suit Nova gagne des lumen. La série de jours, le bonus du
  jour et le compte des niveaux de la journée sont **communs**.
* Un nouvel œuf est annoncé sur l'écran de fin du niveau qui termine la planète, et la pastille
  du menu principal le signale tant qu'il n'a pas été choisi (`Companion::newEggs`).
* Débloqués par la progression (jamais par un objet placé dans les niveaux) : les niveaux, leurs
  empreintes et les classements ne changent pas.

## En coopération et en raid (2.163)

En coopération (même PC, réseau local, en ligne), **chaque joueur a son compagnon** qui le suit, à sa couleur et à
son stade ; dans un raid, on voit le sien. Il se réjouit des éclats de l'équipe, s'attriste de ses chutes et fête la
sortie. Affichage seulement (`docs/COOP.md` § 19) : un compagnon caché sur l'écran Compagnon ne se montre pas aux
autres non plus.

## Dessins (2.164)

Les compagnons et leur œuf sont **dessinés en textures** (`tools/assetgen/characters/companion_art.py`, construit et
vérifié avec le lot D par `world_fx.py`) : une planche par espèce (`sprites/companions/companion_<espèce>.png`,
cadres de 160 px, le corps un disque de rayon 32 au centre) en trois couches posées l'une sur l'autre — `glow`
(blanc, teinté de la lueur de sa couleur, son contour sombre compris), `core` (blanc, teinté de son cœur), `ink`
(couleurs fixes : reflets, cornes, bec, flamme) — en boucle (ailes, queue, tentacules, pousse) ; la petite étoile et
l'ombre ont en plus `spin` (branches, volutes) que le jeu fait tourner. `companion_parts.png` porte le visage (yeux
des cinq humeurs, reflets, joues, bouches), les crêtes de flammes ou de feuilles des stades 2, 3 et 4-5, les rayons,
l'anneau, les perles, les éclats, la feuille et l'œuf. La couleur choisie teinte les couches, le regard déplace le
visage, la salamandre est retournée quand elle regarde à gauche : `ui/widgets/CompanionView.cpp` ne trace plus
aucune forme (vérifié par `tests/test_world_fx.cpp`).

## Œuf mystère et Mirage (2.168)

**Mirage**, esprit prismatique, ne s'obtient qu'avec un **œuf mystère**, gagné pendant un événement « Œuf mystère »
de Cosmic Online ([EVENTS.md](online/EVENTS.md)) : terminer un niveau de la campagne avec un compte (partie
vérifiée reçue par le serveur pendant l'événement). Une créature irisée aux oreilles de cristal, une gemme au front,
six éclats de prisme qui tournent autour d'elle (`spin`) ; sa couleur « Naturel » chatoie, son œuf est violet sombre
avec un tourbillon qui change de teinte (`egg_glyph`, dans sa planche).

* Sur l'écran Compagnon, il est dans la rangée (dernier, après Ombre), **verrouillé** tant que l'œuf n'est pas gagné :
  « Œuf d'événement », et le choisir explique comment l'obtenir. Une fois gagné, il est comme un compagnon des
  planètes : son œuf à faire éclore (pastille du menu principal), ses niveaux, ses stades, ses couleurs ; il suit Nova
  et se montre aux autres en coopération.
* **Seule source du déblocage** : les récompenses que le serveur dit gagnées (`GET /players/me/rewards`, une ligne
  `"kind": "companion", "ref": "mirage"`), lues par `ChallengeService` et gardées dans `saves/challenges/state.json`
  pour le dernier compte connecté : l'œuf reste après une partie hors ligne ou un redémarrage sans Internet.
  `Companion::eventEggs` est recalculé de cette liste (`Companion::setEventEggs`, appelé par
  `GameServices::companionEggs`), **jamais** lu ni écrit dans `saves/companion.json` : modifier ce fichier ou
  restaurer la copie du compte (`stable`, `species`) ne le débloque pas. Sans la récompense (autre compte connecté),
  Lumi reprend sa place ; les lumen de Mirage sont gardés pour quand la récompense revient.
* À son arrivée : « Œuf mystère reçu ! » (bulle), et la carte de l'événement au menu principal dit qu'il attend dans
  Compagnon. L'aperçu des administrateurs (`--admin`) montre tous les compagnons d'événement.
* Coopération : espèce 8 (`coopnet::kCompanionSpecies` passe à 9). Elle n'est envoyée qu'à un relais qui l'annonce
  (`kFeatureEventCompanion`, bit 128 du WELCOME, `docs/COOP.md` § 19) ; à un relais plus ancien, le jeu envoie
  « aucun compagnon » (il fermerait la connexion sur une espèce qu'il ne connaît pas).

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
**2.165** : pendant un événement de Cosmic Online qui le prévoit (« Pluie d'étoiles »,
[EVENTS.md](online/EVENTS.md)), les lumen sont multipliés en plus (×2, ×3 au plus), le titre de
l'événement s'affiche sur l'écran de résultats. Le compagnon n'est pas la simulation : les
replays et les records n'en dépendent pas.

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

## Succès (2.167)

La catégorie « Compagnon » de SUCCÈS lit des maxima que le jeu relève avant chaque vérification des succès
(`GameServices::noteCompanionStats`, jamais baissés) : `companion_hatched` (compagnons éclos),
`companion_planet_hatched` (compagnons de planète éclos), `companion_level` (le plus haut niveau d'un
compagnon éclos), `companion_stars` (ses étoiles, niveau − 50) et `companion_streak` (la meilleure série de
jours). Onze succès : l'éclosion, Lueur (8), Feu follet (18), Astre (32), Supernova (50), la première étoile,
10 étoiles, 7 et 30 jours d'affilée, un puis les 7 compagnons de planète. Un compagnon déjà avancé les obtient
au lancement ; l'aperçu d'administration (tout débloqué) ne laisse rien derrière lui.

## Règles techniques

* **Affichage seul** : la simulation, les replays, les empreintes et les classements ne lisent
  jamais le compagnon, sauf dans l'Outremonde, où il prend un rôle (docs/OUTREMONDE.md, étape 5) ; il est dessiné
  après le monde, en formes (aucune texture).
* Sauvegarde locale : `saves/companion.json` (`SaveFile`, version 3 ; la version 1 de la 2.160
  est migrée, la version 2 de la 2.161 se lit telle quelle : Lumi seul). Le compagnon actif est
  `species`, les autres attendent dans `stable` (leurs propres champs). Jouable hors ligne et sans compte.
* **2.161, avec un compte** : le compagnon voyage dans les copies de la progression (fichier
  `companion`, `docs/online/DEVICES.md`). En restaurant une copie : le plus de lumen, la série du
  dernier jour joué, le meilleur de chaque compteur ; le nom, la couleur et l'affichage choisis
  sur cet ordinateur restent (`Companion::merge`). 2.162 : compagnon par compagnon, celui choisi
  sur cet ordinateur reste actif. Les lumen sont calculés par le jeu : le
  serveur borne la taille du fichier, ce n'est pas un anti-triche (rien de classé n'en dépend).
* Les lumen viennent des vraies parties (`RunResult` du niveau terminé) : aucune donnée fictive.
* **2.168** : un compagnon d'événement (`CompanionSpecies::event`) ne se débloque que par les récompenses du
  serveur (voir plus haut) ; jamais par la sauvegarde ni la copie du compte.
* Tests : `tests/test_companion.cpp`.

[← Retour à l'accueil (README)](../README.md)
