[← Retour à Cosmic Online](README.md)

# Le wiki de l'Outremonde (site communautaire)

L'onglet **Outremonde** du wiki du site (`/site/communaute.html#/wiki/outremonde`) détaille tout le monde caché :
ses régions, ses salles et ce que chacune contient, le butin exact des coffres, les créatures et les gardiens, les
objets et les boutiques avec leurs prix, les pouvoirs, les formes, les armures et les compagnons. La page le dit dès
l'entrée : **cette partie du wiki dévoile tout** (salles cachées, coffres, gardiens).

Rien n'y est écrit à la main : tout est tiré des données du jeu de la version livrée, et des tests échouent quand le
wiki est en retard sur le jeu.

## D'où vient chaque donnée

| Ce que montre le wiki | Source | Lu par |
|---|---|---|
| Régions ouvertes, salles (place, sorte, forme exigée, forme donnée), passages étroits | `data/outremonde/outremonde.json`, `metadata.outremonde` (écrit par `tools/levelgen/outremonde.py`) | `readWorld()` |
| Contenu d'une salle : créatures, coffres et butin, objets posés, éclats, cœurs, orbes, balise, tablette, mur de pouvoir, marchand, panneaux, mécaniques | les objets du même fichier dont le centre tombe dans la salle, **selon la règle du jeu** (`Layout::roomAt` : la plus petite salle qui le contient, un recoin se prolongeant sous son sol de la profondeur de sa fosse, `recoinFosse` du registre) ; un mur de pouvoir, posé entre deux salles, est dit dans les deux | `outremondeCatalog()` |
| Objets, catégories, boutiques et prix | `data/outremonde/objets.json` — seuls les objets `pret: true` ; les autres sont rangés à part, « Pas encore en jeu » | `outremondeCatalog()` |
| « Où le trouver » d'un objet | **calculé** : boutiques qui le vendent, coffres et salles du monde qui le contiennent (jamais le champ `where`, écrit à la main) | `outremondeCatalog()` |
| Créatures et gardiens : points de vie, attaques, phases | `data/enemies/*.json` portant `"outremonde": "<région>"` ; les mots des sortes d'attaque et des familles viennent de `server/src/enemyFormat.json` | `outremondeCatalog()` |
| Pouvoirs : effet, tablette, salles qui le demandent | `data/powers/*.json` pour ceux que le monde donne (`power_unlock`) ou demande (`power_gate`) | `outremondeCatalog()` |
| Formes, armures, prix du vif, rôles des compagnons, clé de chaque coffre, profondeur de la fosse d'un recoin, récompense d'un gardien vaincu (statue et plan), nom des régions du bestiaire | les tables du code du jeu, exportées dans `server/src/outremondeRegistre.json` | `tests/test_outremonde_registre.cpp` |
| Nom des types d'objets (« Tablette de pouvoir », « Cœur de cristal »…) | `server/src/objectTypes.json` (écrit par le jeu) | `outremondeCatalog()` |
| Anglais de chaque texte du jeu | `data/i18n/en.json` ; un texte sans anglais arrête la génération | `outremondeCatalog()` |
| Version du jeu décrite | `project(CosmicPlatformer VERSION …)` de `CMakeLists.txt` | `site-i18n.mjs` |

Une région dont seul le bestiaire existe (Conduits, Sables creux, Forge noyée aujourd'hui) est montrée « pas encore
ouverte » : ses créatures ont leur ligne, aucune salle n'est inventée.

### L'appellation des salles

Les salles n'ont pas de nom dans le jeu, seulement un identifiant (`r3_4`). Le wiki les nomme d'après leur région et
leur place sur la grille, comptée depuis le Seuil : `<Région sans article> <E|O><colonnes>·<étage>` — `r3_4` est
« Racines suspendues E3·4 », `r-5_3` « Racines suspendues O5·3 », `r0_1` « Racines suspendues 0·1 » (en anglais
« Hanging Roots W5·3 »). La place est calculée depuis le rectangle de la salle, comptée depuis le Seuil et non depuis le coin du fichier (`origin`, `cell` de `readWorld()` ; la clé « origine » du grand monde, lue en `offset`, ne change donc aucun nom),
pas depuis son identifiant. Un **recoin** (salle où seule une forme entre, au bout d'un passage) n'occupe pas une
case : il porte le nom de la salle d'où l'on y entre — « Racines suspendues E3·0, recoin ».

Un passage étroit est dit dans la salle d'où il part (juste au-dessus de sa bouche) et dans celle où il mène ; un
gardien est la créature que le monde pose comme telle (`boss`), et une forme n'est « donnée » que par une salle qui
la nomme **et** contient un gardien, comme le jeu (`FormesMonde.cpp`).

Un **mur secret** (sol `secret: true, collision: false`, « Mur secret (traversable) » de l'éditeur) est dit dans les
deux salles qu'il sépare (`secret_walls`) : c'est le « Pour y entrer » d'une salle cachée. Une chose posée entre deux
salles (mur secret, mur de pouvoir, passage vers un recoin) porte sur la carte les deux salles (`rooms`) : chacune offre
de la montrer.

### Les types d'objets

`server/scripts/outremonde-types.mjs` range chaque type d'objet du monde dans une des deux listes : `SHOWN_TYPES`
(montré dans la page d'une salle) ou `HIDDEN_TYPES` (écarté exprès : murs, sols, décor, lumières, caméra, départ).
Un type qui n'est dans aucune arrête la génération et fait échouer un test.

## Comment le wiki se régénère

`server/scripts/site-i18n.mjs` — que Wrangler lance avant **chaque** `wrangler deploy` et `wrangler dev`, et vitest
avant chaque suite — appelle `outremonde-catalog.mjs` et écrit `server/src/wikiOutremonde.generated.json` et, à part, les cartes des régions dans
`server/src/wikiOutremondeCartes.generated.json` (un seul fichier dépassait, en 2.235, ce que vitest envoie au Worker ;
tous deux ignorés par git). Chaque déploiement porte donc le contenu de la version qu'il livre ; il n'y a rien d'autre à faire.

**Un seul sceau.** L'index, les salles et la carte d'une région portent le même `seal` (version du jeu, révision du
monde, empreinte de toutes les données). La page les demande à des moments différents : si un sceau diffère, elle
redemande tout **une seule fois**, en contournant le cache du navigateur, et se refait ; s'il diffère encore, elle le dit
(`omLoader()` de `outremonde-data.js`).

**Une image manquante arrête la mise en ligne** : `site-i18n.mjs` compare ce que le monde demande (`index.art`) aux deux
planches du site (`missingPictures()` de `outremonde-types.mjs`) et sort en erreur en nommant chaque image absente.
Lancer alors `python3 tools/site/outremonde_art.py`, puis de nouveau `site-i18n.mjs`.

Le format du monde est lu par **une** fonction, `readWorld()` : c'est le seul endroit à changer si le monde passe en
plusieurs fichiers.

Le registre du jeu se réécrit par le test qui le vérifie :

```
COSMIC_WRITE_OUTREMONDE_REGISTRE=1 ./build/bin/cosmic_tests "Outremonde registre"
```

## Routes (publiques, lecture seule)

| Route | Réponse |
|---|---|
| `GET /api/v1/web/wiki/outremonde` | l'index : version du jeu, régions, créatures, objets, boutiques, pouvoirs, formes, armures, compagnons |
| `GET /api/v1/web/wiki/outremonde/regions/{id}` | les salles d'une région ouverte, avec tout leur contenu (`404 WIKI_REGION_NOT_FOUND` sinon) |

| `GET /api/v1/web/wiki/outremonde/regions/{id}/carte` | la carte d'une région ouverte : son sol, ses branches, son décor, ses lumières et chaque chose à sa place (`404 WIKI_REGION_NOT_FOUND` sinon) |

Le site charge l'index, puis les salles **région par région** quand une page en a besoin (la vue d'ensemble n'en
charge aucune ; la recherche et les « où » les chargent toutes). Aucune donnée de joueur : la progression d'un joueur
dans l'Outremonde est dans sa sauvegarde locale, le serveur ne la connaît pas.

## Pages du site

`#/wiki/outremonde` (vue d'ensemble ; avec `?q=` : la recherche dans tout l'Outremonde), puis `/salles/<région>`,
`/creatures`, `/gardiens`, `/objets`, `/boutiques`, `/pouvoirs`, `/formes` et `/tout/<région>` (« Tout afficher » :
la région entière écrite dans la page, pour la recherche du navigateur). `?voir=<id>` montre une ligne d'une liste,
`?salle=<id>` une salle de « Tout afficher ». `/carte` : la carte (ci-dessous). Code : `server/site/outremonde.js` (affichage) et
`server/site/outremonde-data.js` (adresses, recherche — sans DOM, testé).

## Les fiches et « Où tout débloquer »

Chaque chose a sa page d'encyclopédie, à son adresse : `#/wiki/outremonde/fiche/<type>/<id>`, `<type>` parmi
`creature` (gardiens compris), `objet`, `boutique`, `pouvoir`, `forme`, `region`, `salle`. Une page a un titre, un
encadré de faits sur le côté avec l'image de la chose, un sommaire, des sections avec tableaux, des liens vers tout ce
qu'elle nomme et, en pied, la boîte de toutes les pages de la même sorte (`omNavbox()` : créatures par région, objets
par catégorie, salles de la même région). L'habillage est celui du site ; rien n'est repris d'un autre site.
`omHref()` mène désormais à la fiche (une armure ou un compagnon : à sa ligne de la page des formes) ; les listes
(`?voir=`), « Tout afficher » (`?salle=`) et la carte gardent leurs adresses.

Une fiche n'écrit que ce que le catalogue contient ; une section sans rien à dire n'est pas écrite ; une région pas
encore ouverte a sa fiche (son bestiaire est dans le jeu) et dit qu'elle n'a pas de salle ; un objet `pret: false`
n'a pas de fiche.

`#/wiki/outremonde/debloquer` — « Où tout débloquer » — liste les formes jouables, les pouvoirs, les cœurs de cristal,
les salles où seule une forme entre et les objets, chacun avec **chaque** façon dont le monde le donne (`omUnlocks()`,
calculé du catalogue : gardien vaincu et son antre, tablette et sa salle, boutique et prix, coffre et sa salle, posé
dans une salle) ; ce que le monde ne donne nulle part est dit « nulle part dans le monde pour l'instant ».

Images des fiches : `server/site/outremonde-fiches-art.js`, seconde planche écrite par le même
`tools/site/outremonde_art.py` (toutes les créatures, tous les objets en jeu, les pouvoirs, les formes jouables, les
boutiques ; liste : `index.art.fiches`), chargée par les fiches seulement. Une créature, un gardien ou une forme y joue
son clip à la place de son image fixe (« Sprites animés » ci-dessous).

## Sprites animés

Là où le mouvement explique quelque chose, la page joue les vrais clips du jeu au lieu d'une image fixe :

| Où | Ce qui bouge |
|---|---|
| Créatures (onglet et fiche) | sa marche, son vol ou son repos (selon son `movement`) ; dans le tableau des attaques de la fiche, chaque attaque (son clip de préparation puis son coup) |
| Gardiens (onglet et fiche) | sa marche, et **chaque** attaque du tableau avec son propre clip (`telegraphAnim` + `attackAnim` de `data/enemies/<id>.json`, comme `Enemy.cpp` les garde) |
| Montures (fiche) | « En monture » : la course (Cerfrêne), l'escalade (Grimpaud), le vol (Cirrelle), la nage (Ondoyelle), la glisse sur la lave (Scorielle), le clip que `PlayerMount.cpp` joue |
| Formes (onglet et fiche) | ce que fait la forme : la Boule roule et rebondit, l'Hélico vole et pique, le Poisson nage et bondit, la Foreuse creuse, la Mini court et glisse, la Géante marche et frappe, le Ressort se comprime et bondit, l'Ombre court et fonce (`FORM_CLIPS`) |
| Pouvoirs (onglet et fiche) | le geste de Nova (son élan, son double saut, son geste, sa charge, sa plongée) et ce que le pouvoir lance, à la même échelle (`POWER_CLIPS`) ; l'aimant n'a pas de clip : son icône reste fixe |
| Salles (onglet et fiche de salle) | « Mécaniques en mouvement » : geyser, bloc écraseur, plateforme fragile, champignon rebond, courant ascendant (`MECHANICS`) |

Restent fixes : les objets, les coffres, les clés, les boutiques (le mouvement n'y apprend rien), et la carte. Le
courant et la marée pilotée sont dessinés par le jeu en traits et en liquide, sans planche : ils restent en mots.

**D'où viennent les images.** `tools/site/outremonde_art.py` (même commande, même ordre que les autres images) découpe
les images dans les planches du jeu et lit leur rythme dans ses JSON d'animation (`assets/animations/`). Peu d'images
par clip (`FRAMES` : 3 pour un déplacement, 1 de préparation et 2 de coup pour une attaque, 4 pour une forme ou un
pouvoir) : un clip plus long est échantillonné régulièrement et chaque image gardée dure autant que celles qu'elle
remplace, si bien que le clip garde sa durée. Trois mécaniques sont assemblées comme le jeu les dessine : le geyser
(sa couronne sur sa colonne, `LiquidJetsDraw.cpp`), l'écraseur (son image, chaude quand il prévient, frappe et tient,
descendue selon ses réglages par défaut, `CrusherEntity`) et la plateforme fragile (pleine, qui tremble sur ses rangées
1 et 2, absente 3 s, `CrumblePlatformEntity`). Chaque chose a sa petite planche, en PNG à palette exacte (aucune couleur
perdue, moins de la moitié du poids d'une grande planche RVBA). Trois fichiers, chargés par les pages qui s'en
servent : `outremonde-anims.js` (les clips, les formes, les pouvoirs, les mécaniques), `outremonde-anims-creatures.js`,
`outremonde-anims-gardiens.js`.

**Lecture.** `server/site/outremonde-sprites.js` : un canvas par sprite, pixels entiers et nets ; **une seule** boucle
`requestAnimationFrame` pour toute la page, qui ne tourne que tant qu'un sprite est à l'écran (`IntersectionObserver`) ;
`prefers-reduced-motion` montre une image fixe (la première d'un déplacement, le coup d'une attaque) et aucune boucle.
Chaque sprite a une taille fixée avant d'être dessiné (rien ne bouge autour) ; à côté d'un texte, il est dans une case
de largeur fixe et le texte passe à la ligne à côté de lui. Si un fichier ne se charge pas, la page garde ses mots et
ses images fixes.

## La carte

`#/wiki/outremonde/carte` montre le monde **sous sa vraie forme**, pas un schéma : le sol est redessiné avec les
tuiles du jeu et la règle du jeu (`omTiles()` reprend `TerrainRenderer::drawTiles` : masque des quatre voisins,
variantes tirées par `hash2`, coins intérieurs, habillage des sommets), les branches, le décor et les lumières sont
ceux du fichier du monde, et chaque chose qu'un joueur rencontre — créature, coffre, objet posé, marchand, balise,
tablette, mur de pouvoir, éclat, orbe, cœur, panneau, pics, rebond, plateforme mobile, porte, passage étroit, terrain
de la base, point d'arrivée — est posée à sa vraie place et se clique : la page dit ce que c'est (le butin du coffre,
l'étal du marchand, la fiche de la créature…) et tout ce que contient sa salle. `?salle=<id>` ouvre la carte sur une
salle ; l'adresse suit la salle choisie, pour la partager. Les images sont celles du jeu, posées comme le jeu les
pose (décor d'arrière-plan derrière le sol, décor d'avant-plan devant tout, pivot des créatures au sol de leur boîte,
mur de cristal pavé depuis le haut, pics alternés ; un décor teinté a sa propre image, teinte cuite : `sprite@rrggbb`) ;
seuls les passages, les murs secrets, la porte ouverte (que le jeu ne dessine pas), le terrain de la base et un mur de
pouvoir sans image (`GATE_PICTURES`) sont des symboles : un cadre en pointillés. La légende le dit, ainsi que ce que la
carte ne montre pas (ciel, pénombre, particules, animations). Une chose cachée à l'arrivée (le cœur que
garde l'Aïeule-Racine) est dessinée à demi et dite telle.

* **Se promener** : glisser (souris ou doigt), molette ou pincement pour zoomer, boutons + − « Tout voir » ; au
  clavier, les flèches déplacent la vue (Maj : plus loin), `+` `−` `0` zooment, `Entrée` choisit ce qui est sous la
  croix. Les touches du navigateur (Ctrl+F…) ne sont jamais prises. Sous la carte, la liste « Montrer sur la carte »
  de la salle choisie donne chaque chose au clavier (sauf les éclats, les orbes, les pics et les rebonds, comptés dans la
  salle) ; les homonymes sont numérotés (« Tablette ancienne 2/5 »).
* **De loin** (échelle < 0,3) la carte est un plan : la roche dans la couleur de sa matière, les branches en traits,
  ce qui compte en points ; **de près**, le monde lui-même. « Mettre en évidence » entoure tous les coffres, balises,
  marchands, tablettes, gardiens… à n'importe quel zoom (choisir recoche la case qui les masquait) ; cinq cases masquent créatures, trésors, éclats, décor, noms.
* **Images** : `server/site/outremonde-art.js` (généré, versionné) porte UNE planche découpée dans celles du jeu par
  `python3 tools/site/outremonde_art.py` — ce dont le monde a besoin est listé par le catalogue (`index.art`). À
  relancer quand le monde reçoit une matière, un décor, une créature, une boutique ou une tablette de plus : le test
  `wikiOutremondeCarte.test.ts` échoue tant que l'image manque.
* **Grand monde** : la carte ne charge la carte d'une région que lorsque la vue l'atteint, ne dessine que ce que la
  vue montre, cuit le sol par carrés de 512 px (six par image au plus, à demi-taille vu de loin) et relâche les
  carrés éloignés : la mémoire reste celle d'un écran, quel que soit le nombre de salles.

Code : `server/site/outremonde-carte.js` (le dessin et les gestes), `outremonde-data.js` (vue, zoom, ce qui est sous
le pointeur, choix des tuiles — sans DOM, testé), `pageMap()` de `outremonde.js` (outils, détail, légende).

## Ma progression (2.200)

La case « Ma progression » de la carte (cochée d'office pour un joueur connecté au site) montre ce que le jeu a
envoyé en dernier pour lui : les salles où il n'est jamais entré restent dans le noir, les salles réussies ont un
cadre vert, un point orange cerclé de blanc marque Nova à sa place dans sa salle. La page relit
`GET /players/me/outremonde` toutes les 10 secondes tant qu'elle est à l'écran (rien quand l'onglet est caché) et
dit, sous les outils, combien de salles sont visitées et réussies et quand le jeu l'a envoyée. Sans envoi, elle le
dit (« Rien de reçu du jeu pour l'instant ») au lieu de montrer une carte vide ; sans connexion, elle invite à se
connecter. Personne d'autre ne voit la progression d'un joueur : la route ne sert que la sienne.

Le jeu envoie (`PUT /players/me/outremonde`) à partir de la 2.200.0, en arrière-plan et seulement connecté ; sans
compte ni Internet, rien ne change dans le jeu. Route, limites et stockage : `API.md`, § 8.9 nonies bis. Code :
`server/src/outremondeLive.ts`, `setProgress()` de `outremonde-carte.js`, `readMine()` de `pageMap()` ; tests :
`server/test/outremondeLive.test.ts`.

## Poids (mesurés à la 2.197, monde de 65 salles)

| | JSON | gzip |
|---|---|---|
| Index | 66 Ko | 17 Ko |
| Région « Racines suspendues » (64 salles) | 33 Ko | 3 Ko |
| Simulation : une région de 320 salles | 166 Ko | 12 Ko |
| Simulation : 13 régions, 4 160 salles | 2,2 Mo | 0,15 Mo |
| Carte de la région « Racines suspendues » (257 blocs de sol, 765 branches, 1 466 décors, 595 choses) | 102 Ko | 18 Ko |
| Planche d'images de la carte (`outremonde-art.js`, 48 images) | 85 Ko | 63 Ko |
| Code de la carte (`outremonde-carte.js`) | 29 Ko | 9 Ko |
| Planche d'images des fiches (`outremonde-fiches-art.js`, 72 images) | 147 Ko | 110 Ko |
| Paquet du Worker entier (`wrangler deploy --dry-run`) | 4 026 Kio | 1 176 Kio |

Sprites animés (mesurés le 1er janvier 2027 à la 2.249, les treize régions à dix boss : 1 332 clips, 3 918 images) :

| | Taille | gzip |
|---|---|---|
| `outremonde-anims.js` (clips, formes, pouvoirs, mécaniques) | 339 Ko | 104 Ko |
| `outremonde-anims-creatures.js` (les créatures) | 500 Ko | 350 Ko |
| `outremonde-anims-gardiens.js` (gardiens, boss et leurs attaques) | 1 231 Ko | 921 Ko |
| `outremonde-sprites.js` (le lecteur) | 7 Ko | 2 Ko |
| **Total ajouté au Worker** | **2 077 Ko** | **1 377 Ko** |

Le Worker porte les fichiers du site en morceaux de 512 Kio (`src/siteFiles.parts/`, écrits par `scripts/site-i18n.mjs`) :
le pool de tests envoie chaque module en un seul message, et le site entier en un module approchait la limite (5,8 Mio).

Une page ne charge que ce qu'elle montre (l'onglet Créatures : 583 Ko ; une fiche de gardien : 949 Ko). Les attaques des
gardiens pèsent le plus (leurs images vont jusqu'à 176 × 128) ; chaque créature de plus ajoute 1 à 3 Ko, chaque gardien
environ 11 Ko. Les planches sont déjà en palette exacte : les compresser n'y gagne rien. `wikiOutremondeAnims.test.ts`
échoue au-delà de 1 400 Ko : plus, ce serait moins d'images par clip
(`FRAMES`), ou les planches servies autrement — par exemple les planches du jeu, déjà dans le paquet d'assets (R2),
lues par le wiki sur une route publique en lecture seule limitée aux planches qu'il montre : le Worker n'emporterait plus que les clips (60 Ko) et chaque clip aurait toutes ses images.

L'index ne grandit pas avec le nombre de salles (seulement les listes « où » des créatures et des objets) ; une salle
pèse environ 520 octets. La limite d'un Worker (3 Mio compressés en offre gratuite, 10 Mio en offre payante) laisse
de la marge au monde complet.

## Ce que les tests garantissent

`server/test/wikiOutremonde.test.ts` recompte le fichier du monde de son côté et compare avec ce que le site sert :

* autant de salles (mêmes rectangles, sortes, régions), de coffres, de créatures, de balises, d'éclats, de cœurs,
  d'objets posés, de marchands, de tablettes et de murs de pouvoir que dans le fichier du monde ;
* **salle par salle**, le même contenu que celui que la règle du jeu y range (créatures, butins, objets, éclats,
  cœurs, balise, tablettes, mécaniques, gardien, passages) ;
* le butin de chaque coffre et l'étal de chaque boutique, à l'objet et au prix près ;
* une ligne pour chaque créature « outremonde » et chaque objet « pret », et aucun objet « pret: false » présenté
  comme trouvable ;
* chaque type d'objet du monde est montré ou écarté par une liste explicite ;
* chaque lien interne mène quelque part (`omResolve(omHref(…))`), chaque résultat de recherche aussi ;
* chaque texte du jeu affiché a son anglais ;
* la version affichée est celle de `CMakeLists.txt`.

`server/test/wikiOutremondeCarte.test.ts` fait de même pour la carte : chaque bloc de sol, chaque branche, chaque
décor (avec sa matière, son style, son image, son sens) et chaque chose du fichier du monde est sur la carte, une
fois, à sa place, avec ce que le monde en dit (butin, étal, pouvoir, texte) ; la salle de chaque chose est celle du
catalogue ; la planche a une image pour tout ce que le monde demande ; `omHash2` donne les nombres du jeu et
`omTiles` ses tuiles ; la vue, le zoom et le pointeur se comportent comme dit.

`server/test/wikiOutremondeFiches.test.ts` : une fiche, à son adresse, pour chaque créature, objet en jeu, boutique,
pouvoir, forme, région et salle (et aucune pour un objet pas encore en jeu) ; la boîte de pied contient chaque page de
la sorte, une fois ; « Où tout débloquer » est recompté depuis le fichier du monde (tablettes, antres, butins, étals
et prix, objets posés, cœurs, salles à forme) ; une image pour chaque fiche qui en montre une.

`server/test/wikiOutremondeAnims.test.ts` : chaque créature a son déplacement, chaque attaque d'un gardien son clip,
chaque monture son clip monté, chaque forme, chaque pouvoir (sauf l'aimant) et chaque mécanique annoncée le sien ;
chaque image est dans sa planche et dans le cadre de son clip ; le poids reste sous la borne dite plus haut.

`tests/test_outremonde_registre.cpp` (suite du jeu) échoue quand `outremondeRegistre.json` ne correspond plus aux
tables du jeu.

[← Retour à Cosmic Online](README.md)
