[← Retour à l'accueil (README)](../README.md)

# L'Outremonde (2.191 : le socle ; 2.192 : son bestiaire, les vies et les objets ; 2.193 : les formes)

Le monde caché derrière le **portail** de la carte des planètes. Ce n'est pas un niveau à finir : c'est un
grand monde fait de **salles**, à explorer librement. Le but est d'en visiter le plus possible ; tout ce qu'on
y trouve est gardé d'une visite à l'autre.

## Y entrer

Le portail de la carte des planètes s'ouvre avec **30 reliques secrètes** (`Progression::kPortalRelics`).
On y entre à la souris (clic sur le portail) ou avec « onglet suivant » (E au clavier, RB à la manette).
Un administrateur peut l'essayer sans les reliques (« essai administrateur »).

**La première fois**, Bip propose **l'Antichambre**, le didacticiel d'entrée : six salles pour essayer les règles
de l'Outremonde (les salles et la carte, les éclats et Lumen, un coffre et sa clé, le sac, les balises et les vies,
une Marcotte, le Dash prêté), puis un mini film devant le Seuil. Sa sauvegarde vit en mémoire : rien de ce qui s'y
passe n'est écrit dans `outremonde.json`. On peut le passer (« Aller au Seuil », ou « Passer le didacticiel » dans
la pause) ; il n'est proposé qu'une fois (`Progression::outremondeTutorial` : `skipped` ou `finished`, gardé au plus
avancé à la fusion des sauvegardes) et se refait depuis la pause de l'Outremonde, onglet « Partie », « Refaire le
didacticiel ». Tout est décrit dans [OUTREMONDE_ANTICHAMBRE.md](OUTREMONDE_ANTICHAMBRE.md).
Dans l'Antichambre, le compagnon n'a **pas de rôle** : c'est Bip qui accompagne Nova, rien n'attaque, ne pare, ne soigne
ni ne prête de cases à sa place, sa ligne n'est pas dans la pause, et une friandise n'y est pas mangée. Pendant le film,
rien de lui n'agit ni ne s'affiche.

Pour le lancer directement (essais, captures) :

```bash
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy ./build/bin/CosmicPlatformer --headless --user-dir /tmp/essai --outremonde --frames 240 --shot 230:/tmp/essai/salle.png
```

`--outremonde-didacticiel` lance l'Antichambre de la même façon (avec `--pause` ou `--pause-after N` pour sa pause).
`--outremonde-film [secondes]` montre son film par-dessus le menu, à l'instant demandé.

## Ce que contient le monde

| Élément | Aujourd'hui |
|---|---|
| Salles | 242 depuis la 2.200.0 (65 avant) : le Seuil, 225 salles dont 135 bâties d'après le catalogue des types, 7 salles cachées, 2 sanctuaires, l'antre du gardien, et les 6 recoins que seule Mini atteint |
| Régions | Le Seuil (le point de départ) et Les Racines suspendues |
| Pouvoirs | Aucun au départ ; l'**Onde énergétique** dans la troisième salle après le Seuil (`r2_1`, 2.193), puis le **Dash** et le **Triple saut**, chacun dans un sanctuaire |
| Ce qu'ouvrent les pouvoirs | L'Onde n'ouvre rien (elle frappe de loin) ; le Dash casse les 6 murs de cristal ; le Triple saut atteint les 7 corniches hautes |
| Balises | 46 (12 avant la 2.200.0 ; une à trois salles au plus de n'importe quelle salle) |
| Cœurs de cristal | 14 (9 avant la 2.200.0 : salles cachées, corniches, antre du gardien, deux recoins de Mini ; puis des salles du catalogue). Au-delà du plafond, un cœur trouvé devient une vie : 10 cœurs, puis 5 de plus par antre battu (2.203), 50 au plus |
| Gardien | L'Aïeule-Racine, au fond des Racines |
| Créatures | 236 posées (55 avant la 2.200.0), des 8 espèces des Racines ; leur deuxième vague viendra après |
| Grands repères | 4 arbres creux (2.200.0), à 20 passages au moins l'un de l'autre |
| La Mer de nuages (2.235) | 41 salles sous les Racines, dans leur propre fichier (`nuages.json`). Depuis la 2.237, **aucun sol** : au bas de chaque salle, un trou noir (« Le trou noir » plus bas) ; depuis la 2.238 il va d'un mur à l'autre, et ce qui était au sol (le palier d'une porte, le pied d'un escalier, la balise, le tuyau de la couture) se tient sur un nuage juste au-dessus. Les nuages sont à 6 à 9 cases l'un de l'autre, parfois 10 à 12 (un saut et le Dash) ; le Triple saut mène aux éclats hauts. Des **nuages qui s'enfoncent** (`moving_platform` `weighted`, `dy` > 0) descendent sous Nova jusque dans l'orage, des **nuages qui montent** (`dy` < 0) la portent vers des éclats ; laissés, ils reviennent doucement à leur place. Trois créatures depuis la 2.236 (Virebise, Piqueciel, Tonnebond) ; son gardien depuis la 2.237 : **Le Berger des lunes**, un volant, dans la bergerie (à droite de r7_54), qui donne l'Hélicoptère. **Agrandie en 2.239** : 56 salles de plus sur quatre rangs (97 en tout), dont des salles de 2 × 2, 1 × 3, 1 × 4 et 2 × 1 cases ; les salles neuves seulement (âge ≥ `NUAGES_NEUVES`, des tirages à elles : les livrées ne bougent pas) ont des nuages au rythme (`beat_platform`), des nuages qui s'effritent (`crumble_platform` « star »), des courants d'air (`current`), des vents qui retiennent une chute (`updraft`), une tyrolienne, des canons vers un nuage haut ; une sur quatre a un orage (`dark_zone` et éclairs, des `laser` verticaux entre deux nuages) ; une clé de bronze et un coffre en bois sur les nuages, l'une puis l'autre. Un trou percé depuis dans le plancher d'une salle livrée (`puits_tard`) ne la redessine pas : `mer_tard` ouvre son puits dans le trou noir, un nuage de seuil de chaque côté |

## Les règles

* **Ce qui est gardé pour toujours** : les salles visitées, la carte vue, les éclats, les cœurs de cristal,
  les tablettes de pouvoir, les reliques, le gardien vaincu, la dernière balise touchée, les **salles réussies**.
* **Une salle réussie reste réussie** : ses portes restent ouvertes, son embuscade ne recommence pas, son levier reste tiré, et
  sa récompense, si elle a été laissée, est encore là. Cela vaut après une vie perdue, après « Recommencer » et à la visite
  suivante. Une salle finie pendant que Nova tombe ne compte pas, sauf si elle finit par un gardien, qui, vaincu, ne revient
  pas. Les 65 salles déjà livrées n'ont pas de fin.
* **Ce qui revient à chaque visite** : les ennemis ordinaires et les orbes de soin.
* Le **cœur de cristal de l'antre** n'apparaît qu'une fois la gardienne vaincue (objet `hidden`, montré par son
  événement `bossDefeated`) ; s'il n'a pas été pris, il est encore là à la visite suivante (`apply`, `game/outremonde/Outremonde.cpp`).
* **Le plafond des cœurs** (2.203, `Partie::plafondCoeurs`) : 10 avant tout gardien, 5 de plus par antre dont tous les
  gardiens sont tombés (lus dans la sauvegarde, puis au moment même où le dernier tombe : `victime`, dans la simulation),
  50 au plus. Le moment où il monte est dit (« Gardien vaincu : tu peux maintenant porter 15 cœurs. »). Les cœurs de
  cristal pris au-delà de l'ancien plafond (devenus des vies) comptent dès qu'il monte : la sauvegarde ne garde que la
  liste `taken`. Au-delà de 15 cœurs, le HUD les range par rangées de 10. Rien ne change hors de l'Outremonde :
  ni `kSimulationVersion` ni les empreintes.
* **Tomber à zéro cœur** ou choisir « Recommencer » : retour à la dernière balise, avec tout ce qui a été trouvé.
  Depuis l'étape 2, une vie perdue rend tous les cœurs ; « Recommencer » et quitter puis revenir n'en rendent
  aucun (la balise d'arrivée est déjà allumée ; les autres soignent encore, une fois par visite).
* **Quitter** (« Retour à la carte ») : rien n'est perdu, aucune confirmation n'est demandée.
* **Voyager de balise en balise** : une fois un gardien battu, depuis une balise allumée ou depuis Le Seuil, la
  « Grande carte » de la pause emmène Nova à une balise déjà touchée, sans rien dépenser
  ([Voyager loin](#voyager-loin--la--grande-carte-)). Les balises touchées sont gardées pour toujours.
* Il n'y a ni chronomètre, ni médaille, ni classement : l'écran affiche le nombre de **salles visitées** et le
  nom de la région.
* Rien de ce monde n'est compté ailleurs : ni record, ni succès, ni statistiques (le temps passé ici n'est
  ajouté ni au temps de jeu ni au temps d'entraînement).
* La **carte** de la pause ne montre que ce qui a déjà été vu, et les salles des régions dont la Carte de région
  a été lue ; une salle cachée reste invisible tant qu'on n'y est pas entré (la caméra reste dans la salle où se
  trouve Nova ; marquer une salle ne découvre plus la bande de sa voisine de droite ni de celle du dessous).
  Les salles connues seulement par une carte sont **plus sombres** (un voile, `kMapKnownVeil`) et ont leur ligne dans
  la légende (« Vue sur une carte ») : `ExploredMap::seen` vaut 1 pour ce que Nova a vu, 2 pour ce qu'une carte
  montre (`markKnown`, qui ne touche pas au vu ; `mark` prend la case dès qu'elle y passe). La sauvegarde ne garde
  que le vu (`seenOnly`) : les salles des cartes sont redites à chaque visite depuis la clé `cartes`.
  Les versions 2.193 et 2.194 écrivaient les salles d'une carte lue comme vues : au chargement, les salles d'une
  région lue où Nova n'est jamais entrée (`visited`) repassent sous le voile ; ce qu'elle a vu dans les salles
  visitées reste tel quel, case par case. **Limite** : revenir exactement à la 2.192 après avoir lu une carte dans
  une version plus récente perd les salles connues par la carte (la 2.192 réécrit `objets` sans la clé `cartes`).

## Comment c'est fait

| Fichier | Rôle |
|---|---|
| `tools/levelgen/outremonde.py` | Le générateur : la grille de salles, les liens, le contenu de chaque salle |
| `tools/levelgen/outremonde_salles.py` | Les types de salles du catalogue ([OUTREMONDE_SALLES.md](OUTREMONDE_SALLES.md)) pour les livraisons suivantes : le registre, le tirage, les règles, les types |
| `tools/levelgen/outremonde_formes.py` | Les passages de Mini, posés après tout le reste (« Les formes de Nova ») |
| `tools/levelgen/outremonde_essai.py` | L'essai « agrandir le monde » : une salle ajoutée dans chaque case voisine, puis plusieurs livraisons de suite, sur des copies ; rien de livré ne doit bouger, les salles typées à l'octet près |
| `tools/levelgen/outremonde_preuve.py` | La preuve qu'une salle se traverse et se réussit, dans un arbre d'essai hors du dépôt ([« Prouver une salle »](OUTREMONDE_SALLES.md)) |
| `data/outremonde/outremonde.json` | Le monde généré (ne pas l'éditer à la main) ; `metadata.outremonde` liste régions et salles |
| `data/outremonde/profondeurs.json` | Le second fichier du monde (2.208, rangs 34 et plus), généré avec le premier ; un tuyau de couture les relie (`docs/OUTREMONDE_GRAND_MONDE.md`, étape 5) |
| `data/outremonde/nuages.json` | Le troisième fichier (2.235, rangs 53 et plus) : la Mer de nuages, reliée au bas des Racines par un second tuyau de couture |
| `data/outremonde/monde.json` | L'index du monde : ses fichiers, leur place et ce qu'ils contiennent (`tools/levelgen/outremonde_monde.py`) |
| `game/outremonde/Outremonde.h/.cpp` | Les salles (`Layout`), la sauvegarde (`Save`), le monde tel que la sauvegarde le fait (`apply`) |
| `ui/screens/GameScene.cpp` | `outremondePrepare`, `outremondeStart`, `outremondeEvent`, `outremondeUpdate`, `outremondeSave` |
| `tests/test_outremonde.cpp` | Les vérifications (voir plus bas) |

Régénérer le monde, depuis la racine du dépôt :

```bash
python3 tools/levelgen/outremonde.py
```

### Le monde

* Une grille de 12 × 7 cases de 72 × 40 tuiles ; chaque case est une salle (le Seuil et l'antre en prennent deux ; une lettre
  minuscule en réunit de deux à quatre, pour les livraisons suivantes).
* Les salles sont reliées par un arbre tiré au hasard depuis le Seuil, plus quelques boucles : une porte au sol
  entre deux salles voisines, ou un trou dans le sol fermé par une trappe à sens unique, avec un escalier de
  branches en dessous.
* Le chemin principal ne demande que ce que Nova a au départ ; l'Onde énergétique s'y trouve et
  n'ouvre rien. Le Dash ouvre des branches (dont le second sanctuaire) ; le Triple saut ouvre les corniches.
* Chaque salle tire son contenu d'un hasard qui ne dépend que de **sa place** : modifier un type de salle ne
  change pas les autres salles.
* La tablette de l'Onde énergétique a sa place écrite dans le générateur (`ONDE` : salle, colonne), comme les coffres de
  `LIVRES` : posée après tout le reste (passages compris), sans tirage, jamais modifiée une fois livrée. Si cette
  place n'est plus libre, le générateur s'arrête sans rien écrire. Elle flotte une case plus bas que celles des deux
  sanctuaires : on la prend en marchant sur sa pierre, sans sauter (c'est la première tablette rencontrée).
* Les hauteurs (à partir de la livraison 3, la 2.202) : entre deux salles de cette livraison ou des suivantes, une porte sur
  trois est percée en haut du mur (`HAUT` = 22 tuiles au-dessus du sol), avec son palier et son escalier de branches ; et
  une salle ordinaire reçoit une cheminée le long d'un mur quand il a la place (10 tuiles de large, du sol au plafond), qu'on
  remonte en sautant d'une paroi à l'autre jusqu'à un recoin derrière un faux mur, tout en haut (`recoin_haut` : des éclats,
  parfois un cœur). Les salles ordinaires livrées avant en reçoivent un aussi, posé après tout le reste là où la bande du mur
  ne contient que du décor : rien de livré ne bouge ni ne change de nom. Leurs éclats ne sont jamais dus au sol de la salle
  quand elle est redessinée (`du_recoin`) : le recoin, posé après, les remet à leur place (jusqu'à la 2.203, le générateur
  ne pouvait plus se relancer sur son propre monde). Leur liste (`RECOINS_ANCIENS`) s'écrit à cette
  livraison comme `LIVRES` (le générateur l'affiche ; `--freeze` est refusé tant qu'elle manque), et les passages des
  livraisons suivantes ne percent jamais la bande d'un recoin livré (`passe`). Chaque recoin est prouvé par le solveur depuis
  le pied de la cheminée (`outremonde_preuve.py tout` prend les salles ordinaires qui déclarent une preuve). Les cœurs des recoins tirés
  pendant le tracé à blanc d'une livraison (`a_blanc`) ne comptent plus dans les trois du monde depuis la livraison 6
  (`BLANC_COMPTE`) : sinon, chaque agrandissement redessinait les salles livrées depuis la 2.202.
* L'embuscade (2.206, `embuscade`) : dans une salle ordinaire, celles déjà livrées comprises, ses passages se ferment au
  milieu de la salle et des vagues de créatures endormies se lèvent, comme dans les niveaux classiques ; 2 vagues de 3 près
  du Seuil, 2 de 4 puis 3 de 4, jusqu'à 3 vagues de 5 passé 40 passages (`embuscade_troupe`). Gagnée, la salle est réussie et l'embuscade ne
  revient plus. Jamais dans une salle à balise ni tout près du Seuil. Posée après tout le reste, créatures de la découverte
  comprises (ses dormeuses restent à trois cases de toute créature éveillée), par des tirages à elle :
  rien de livré ne bouge ni ne change de nom.
* Les créatures à la découverte (2.206, `peupler`) : au moins 3 dans une salle d'une case, 5 dans deux, 7 dans trois, 10
  au-delà (les vagues endormies d'une embuscade ne comptent pas). Ni au Seuil, ni chez un gardien, ni dans un sanctuaire,
  une salle cachée, une salle à balise, une halte, ni là où une dalle se foule. Même règle de tirages à part. Jamais sur
  une créature déjà éveillée (une case et demie autour d'elle) ni à moins de deux cases l'une de l'autre (`espaces`, de
  même pour les dormeurs d'une vague) ; ce que le sol ne peut pas tenir vole, même près du Seuil : le compte d'abord.
  Aucune, éveillée ou endormie, sur un coffre, un objet posé ou un marchand (`TRESORS`).
* Autour d'une balise, aucun ennemi ne peut atteindre Nova (la plus longue attaque porte à 16 tuiles).
* L'Outremonde n'est pas un niveau de la campagne : ni sceau, ni station de pouvoirs, ni note.

### Agrandir le monde

Les sauvegardes désignent les salles et les objets gardés par leur nom : agrandir le monde ne doit en perdre aucun.

La case au-dessus du Seuil (`r0_-1`) ne s'ouvre pas par lui : le terrain de la base et la bouche du passage Mini
occupent son plafond (un trou demande 19 colonnes libres). Elle s'ouvrira par ses voisines, `r-1_-1` ou `r1_-1`.

1. **Agrandir `GRID`** dans `tools/levelgen/outremonde.py` : ajouter des salles (`R`, ou une lettre de groupe), au besoin des lignes ou des
   colonnes, de n'importe quel côté. Les salles déjà livrées, le Seuil et l'antre gardent leurs cases ; sinon le
   générateur s'arrête. Le lancer sans option : il n'écrit rien si un nom livré disparaît, ni si un coffre, une clé ou
   l'Épicerie livrés n'ont plus leur place (plus de sol dessous, quelque chose dessus). Il affiche les coffres et les
   clés tirés pour les salles nouvelles. Avant et après : `python3 tools/levelgen/outremonde_essai.py` (il ajoute une
   salle dans chaque case voisine, sur des copies, et vérifie que rien de livré ne bouge ; ce que prouve chaque essai est en
   tête du fichier).
2. **À chaque livraison** : copier la grille à la fin de `DELIVERED` (une grille par livraison, jamais modifiée
   ensuite), relancer sans option et copier l'entrée affichée (« release N, for LIVRES ») dans `LIVRES` de
   `tools/levelgen/outremonde_om_objets.py` (jamais modifiée ensuite non plus), puis relancer avec `--freeze`, refusé
   tant que cette entrée manque : les nouveaux noms entrent dans `tools/levelgen/outremonde_kept.txt`, à
   valider dans git avec le monde. Un test refuse une liste qui n'est pas exactement celle du monde.
3. **Une perte voulue** (balise déplacée, salle refaite) : `--accept-lost` retire de la liste les noms disparus. Ce
   qui a été pris sous ces noms est à reprendre, et une balise perdue renvoie au Seuil. Les nouveaux noms entrent ensuite avec
   `--freeze`, comme à chaque livraison.
4. **Les preuves** : `--preuves <fichier>` écrit en plus ce que chaque salle typée demande de prouver. Agrandir d'abord la `GRID`
   d'un arbre d'essai et y lancer `outremonde_preuve.py tout` ([OUTREMONDE_SALLES.md](OUTREMONDE_SALLES.md), « Prouver une salle ») :
   une salle n'est livrée que prouvée.

**Les grandes salles.** Une lettre minuscule nomme un groupe : les cases voisines qui portent la même lettre font **une seule salle**,
de deux à quatre cases en rectangle, sinon le générateur s'arrête.

```
"..RRRaRRbb..",     a : une salle haute de deux cases ; b : une salle large de deux cases
"..RRRaccRR..",     c : un carré de quatre cases
"..RRR.ccR...",
```

La sauvegarde la nomme par sa première case (en haut à gauche), comme les autres : `r<x>_<y>`. Deux groupes qui se touchent prennent
deux lettres ; des groupes éloignés peuvent porter la même. Une salle livrée garde ses cases : ni case ajoutée à un groupe livré, ni
salle livrée changée en groupe. Une salle haute a des portes au bas de chacune de ses cases, avec un palier et des branches le long du
mur pour y monter.

**Les types de salles.** Les salles de la première livraison viennent de `ARCHETYPES[0]`, figée. Les suivantes sont bâties d'après
le catalogue : un type par salle, tiré selon les règles, dans `tools/levelgen/outremonde_salles.py`. Pour en écrire un :
[OUTREMONDE_SALLES.md](OUTREMONDE_SALLES.md), « Écrire un type de salle ». Quand aucun type ne convient, la salle est tirée dans la
dernière liste d'`ARCHETYPES` que sa livraison permet (sans les racines ni les lianes dans une grande salle : elles sont pensées
pour une case), et le générateur dit combien. Une liste livrée reste figée, et les fonctions
qu'elle nomme aussi : changer sa longueur, son ordre ou ses tirages déplace des éclats (le générateur dit combien, salle par
salle) et arrête tout si un objet gardé disparaît. Une salle ordinaire très riche (bien plus que 12 éclats) peut ne pas avoir assez
de sol libre pour les replacer si elle est redessinée : le générateur s'arrête alors sans rien écrire.

**La fiche d'une salle typée**, dans `metadata.outremonde.rooms` : `type`, `variante`, `mecanique`, `tension`, `recompense`, `mortelle`,
`ferme`, et `reussie` si elle a une fin. Les salles sans type gardent leur fiche courte (`id`, `rect`, `region`, `kind`).

**Une salle typée livrée ne change plus**, même si une salle nouvelle s'y accroche : elle n'est pas redessinée, le passage prend une
place libre. Si elle n'en a pas, la salle nouvelle s'accroche ailleurs, ou le générateur s'arrête (« no way into »). Elle ne reçoit pas
de coffre ni de clé tirés au sort.

**Douze des 27 cases voisines sont impossibles seules.** Six sont réservées pour toujours aux recoins de Mini (« Ce que Mini ouvre
dans le monde ») : aucune salle n'y ira jamais. Les six autres, `r-6_3`, `r-3_6`, `r-1_7`, `r1_7`, `r2_7` et `r3_7`, ne touchent que
des salles cachées ou l'antre, qui sont des culs-de-sac : une salle nouvelle ne s'y accroche jamais.
Elles deviennent possibles en ajoutant aussi une voisine reliée au reste (par exemple `r-5_4` et `r-6_4` pour `r-6_3`).

**Les éclats d'une salle redessinée** : une salle livrée sans type qui reçoit une porte ou un trou est redessinée. Elle garde tous
ses noms d'éclats, ceux qui manquent étant rendus au sol (ceux des cages de Mini, posés à part, ne bougent pas), mais certains
(6 à 12 dans les essais d'une salle ajoutée) changent de place dans la salle : leur nom ne dit plus leur position.
Le compte du joueur reste juste. Cœurs, tablettes, balises, gardien,
coffres et clés ne bougent pas.

**Les coffres à clés et leurs clés** : ceux qui sont livrés sont écrits dans `LIVRES` (salle, colonne, sorte, butin) et
posés tels quels, pour toujours ; l'Épicerie et son panneau aussi (`ETAL`, `PANNEAU`). Seules les salles d'une
livraison nouvelle en reçoivent d'autres : à peu près une salle sur trois a un coffre (il faut au moins deux salles
nouvelles), et chaque coffre a sa clé dans la même livraison. Depuis la 2.207, un coffre tiré loin du Seuil est plus
riche (`plus_fort`) : les objets qui s'empilent (éclats, pièces, bombes, fioles, orbes, gemmes) font une fois et demie
leur nombre à 30 passages et plus, le double à 60 et plus, sans dépasser leur pile ; passé 60, un coffre de fer ou de
cristal a une gemme de plus. Les coffres déjà livrés gardent leur butin. Aucun nouveau fragment de réceptacle : les quatre du
monde font un cœur. Une salle redessinée garde ces places libres, comme celles des cages et des entrées des
passages de Mini, et un trou ajouté s'ouvre à côté ; si une place livrée ne peut plus exister, le générateur s'arrête et la nomme.

### Le décor d'une région

L'Outremonde est un seul niveau, avec un seul fond. Une région peut déclarer le sien dans
`metadata.outremonde.regions[]`, par trois champs **facultatifs** :

```json
{ "id": "forge", "name": "La Forge noyée", "color": "#ff5f3d",
  "background": [ { "texture": "backgrounds/outremonde_forge/sky.png", "factor": [0, 0], "fill": true }, … ],
  "backgroundColor": "#0c0708",
  "ambientLight": "#dac8c2" }
```

* `background` : les plans, écrits comme ceux d'un niveau (docs/LEVEL_FORMAT.md) ; 16 au plus. `backgroundColor` : la
  couleur derrière eux. `ambientLight` : la lumière de la région. Un champ absent garde celui du niveau : Le Seuil et
  Les Racines suspendues ne déclarent rien et ne changent pas d'un pixel.
* Le jeu montre le décor de la région de la salle où se trouve Nova (`GameRenderer::showRegion`, appelé à chaque image
  d'après `Layout::roomAt`), avec un fondu de 0,6 s du temps montré du monde au passage d'une région à l'autre, sans
  fondu à l'arrivée. Entre deux salles, la dernière région reste. La carte de la pause montre la même région. Les
  images des plans sont chargées et empaquetées avec le niveau (`AssetCatalog`, `DependencyCollector`).
* Les plans qui déclarent `scroll` (px/s) dérivent avec le **temps montré du monde** (`GameWorld::shownTime`), jamais
  avec l'horloge de l'ordinateur : une partie rejouée donne la même image, et la pause les arrête. Avant cette
  version le jeu leur donnait toujours 0 : ils ne bougeaient pas.
* Rien de cela ne fait partie de la simulation.

**La référence verticale des plans.** Un plan se déplace de (hauteur de la caméra − référence) × `factor[1]`. Après
la construction du rendu, la référence est le milieu du niveau entier (l'éditeur, les aperçus) ; **en jeu, dans
l'Outremonde, `GameScene::outremondeUpdate` la replace à chaque image sur le milieu de la salle où est Nova**
(`setParallaxReference`, en glissant d'une salle à l'autre). L'image est donc la même dans toutes les salles, tout en
haut comme tout en bas du monde, et un facteur vertical non nul est permis. Il est borné par la salle : dans une salle de
640 px vue sur 270 px, la caméra s'écarte d'au plus 185 px du milieu, et un plan de 360 px sans `fillAbove` /
`fillBelow` ne peut glisser que de 45 px avant de montrer son bord — donc `factor[1]` ≤ 0,24 sans décalage, moins avec
un `offset`. Les Conduits et la Forge noyée utilisent 0,05 à 0,2, avec `fillAbove` et `fillBelow` sur leur plan proche ;
les Sables creux gardent 0 partout (dessinés ainsi). Un plan de premier plan à `factor[1]` = 1 (la vapeur des Conduits,
comme les lianes des Racines) est posé dans le monde : son `offset` de −330 le met sous le plafond d'une salle de 640 px.

La règle, en une ligne : **référence = milieu de la salle où est Nova ; déplacement d'un plan ≤ (hauteur de la salle −
hauteur de la vue) / 2 × `factor[1]`**. Pour une salle : (640 − 270) / 2 = 185 px, soit 9 px à 0,05, 22 px à 0,12 et
37 px à 0,2, sous les 45 px de marge. Pour la plus petite salle du monde livré, un recoin caché de 80 px (les autres
font 96 px) : (80 − 270) / 2 est négatif, la salle ne borne rien ; la caméra cadre alors Nova dans le recoin et la
cellule de 640 px où il est creusé, et le déplacement reste sous les 185 px de cette cellule. Ce sont donc les salles
de 640 px qu'il faut prévoir ; toutes les salles du monde livré font 640 px de haut ou sont un tel recoin.

**L'éditeur, les aperçus, la pause.** Le canevas de l'éditeur de niveaux garde une image fixe du fond du niveau (plans
au temps 0, aucune région suivie), comme avant ; un monde construit sans être joué (aperçus, vignettes) est au temps 0.
Le temps montré n'avance que par les pas joués : la pause, la carte et les écrans de la base ne le font ni avancer ni
reculer, le fond reprend où il en était.

**Où sont rangés les décors.** `tools/levelgen/outremonde_decors.py` tient, par identifiant de région, le matériau
des murs, le style des plateformes et les trois champs ci-dessus. Quand une région s'ouvre, le générateur du monde
l'importe : `DECORS["forge"]["material"]` et `["platform"]` pour ses salles (à la place de `ROCK`, `BRANCH`), et
`**region_fields("forge")` dans son entrée de `regions`. Les murs secrets de la région reçoivent le même
`"material"` (l'entrée de la palette est en `ruin_stone`). `python3 tools/levelgen/outremonde_decors.py --check`
vérifie que les textures existent, que matériaux et styles sont déclarés dans le jeu et qu'aucun plan ne montre son
bord dans une salle. Les images viennent de `tools/assetgen/environment/outremonde_<région>.py` (docs/ASSET_SPEC.md,
§ 25). Essais : `tests/test_outremonde_decors.cpp`.

| Région | Matériau | Plateforme | Ce qui bouge dans le fond |
|---|---|---|---|
| Les Conduits (`conduits`) | `conduit_iron` | `conduit_pipe` | deux bancs de vapeur (5 et 8 px/s) |
| Les Sables creux (`sables`) | `hollow_sandstone` | `sand_shelf` | la poussière, derrière et devant (4 et 14 px/s) |
| La Forge noyée (`forge`) | `drowned_slag` | `forge_grate` | la houle de lave (5 px/s) |
| La Mer de nuages (`nuages`) | `cloud_bank` | `cloud_puff` | la brume, devant (10 px/s) |
| Les Galeries de poussière (`galeries`) | `packed_dust` (poussière tassée en strates, frange de poussière dessus, fils de soie dessous ; cocons, ailes de phalène, terriers, lichen froid) | `silk_beam` (poutre de poussière liée de soie) | les grains de poussière devant (6 px/s, et 2 vers le bas) ; au fond, la bouche des tunnels et leur lueur froide, les piliers et leurs toiles, les dunes de poussière |
| Le Cœur de l'Outremonde (`coeur`) | `heart_stone` | `braid_ledge` | des spores qui dérivent devant (6 px/s) |
| La Cité des engrenages (`cite`) | `brass_cobble` | `gear_catwalk` | un banc de suie derrière (6 px/s), des flocons de suie devant (12 px/s) |

Pour les salles : `"decorTop": false` sur le sol des passages d'une case (les décors du dessus n'y encombrent pas la
vue) ; des murs d'au moins deux cases près d'un angle rentrant (les coudes intérieurs ne se posent que sur une case
entourée de quatre pleines). Les tuiles et les plateformes ne s'animent pas : ce qui bouge dans une salle vient des
émetteurs de particules (`emitter`) et des décors animés.

### La sauvegarde

Un fichier `outremonde.json` dans le dossier du joueur, écrit à chaque découverte (nouvelle salle, objet pris,
pouvoir, balise) et en quittant :

```json
{"format": "cosmic.outremonde", "version": 1,
 "visited": ["seuil", "r1_0"], "taken": ["fragment_-120_616"], "powers": ["dash"],
 "checkpoint": "balise_1168_616", "reussies": [],
 "map": {"columns": 217, "rows": 71, "runs": [54, 109, 108]}}
```

* Les identifiants sont des **noms fixes**, tirés de la position à la première livraison et comptés depuis le Seuil
  (salles : cases ; objets : pixels), jamais de l'ordre de construction : le monde peut grandir sans qu'une sauvegarde
  désigne autre chose (« Agrandir le monde », plus haut : un éclat d'une salle redessinée garde son nom, pas toujours sa place).
* `map` est la carte vue, ligne par ligne, en longueurs de plages (vu / non vu) ; si elle ne correspond plus
  au monde, la carte repart des salles visitées.
* `reussies` : les **salles** réussies, par leur nom de case. Absente d'une sauvegarde plus ancienne, elle vaut une liste vide ;
  `version` reste 1. Ce qu'une salle réussie change vient du monde, jamais de la sauvegarde : sa fiche porte
  `"reussie": {"source": "<objet>", "trigger": "<événement>", "objets": {"<objet>": null | {propriétés}}}`. Quand `source` émet
  `trigger`, la salle entre dans `reussies` et le fichier est écrit aussitôt (`GameScene::outremondeEvent`). À la visite
  suivante, `apply` retire les objets à `null` et pose les propriétés des autres ; un nom inconnu est ignoré.
* `vues` : les **créatures rencontrées** (onglet « Bestiaire » de la pause), par l'identifiant de leur définition.
  Absente d'une sauvegarde plus ancienne, elle vaut une liste vide : tout est en ombre, sauf les gardiens battus
  (lus dans `taken`) ; `version` reste 1. Écrite à la première rencontre seulement.
* `fichier` (2.208) : le fichier du monde où Nova se trouve, par son id dans `data/outremonde/monde.json`
  (`profondeurs`). Absente pour le premier fichier : une sauvegarde d'avant la 2.208 est une sauvegarde du premier.
  Un id inconnu ou un fichier illisible rouvre le premier fichier. Les noms de `visited`, `taken`, `reussies` valent
  pour le monde entier ; `checkpoint` est une balise du fichier nommé, `map` couvre le cadre du monde entier.
* Un fichier abîmé donne ce qui peut en être lu : chaque champ est vérifié, le reste est ignoré.
* Un fichier qui n'est plus une sauvegarde (coupé, vide) est mis de côté sous le nom `outremonde.json.corrupt`,
  jamais écrasé ; Nova repart alors du Seuil.
* Si ce fichier ne peut être ni lu ni mis de côté (un autre programme le tient), rien n'est écrit pendant la
  visite : il n'est jamais remplacé par la sauvegarde d'un nouveau joueur.
* Les clés que cette version ne connaît pas (celles des étapes suivantes : vies, sac, formes, compagnons) sont
  gardées et réécrites telles quelles (`Save::extra`).
* Un fichier dont `version` est plus grande que celle du jeu est lu pour ce qui est compris, mais **jamais
  réécrit** (`Save::newer`, un avertissement au journal) : la visite n'est alors pas enregistrée. Une étape qui
  ajoute des clés n'a donc pas à monter `version` ; changer la forme d'une clé existante, si.
* Une tablette notée prise reste dans le monde tant que son pouvoir n'est pas dans `powers` (Nova la reprend et
  la sauvegarde se répare) ; seuls les pouvoirs que donnent les tablettes du monde sont portés.
* `equipped` : les pouvoirs que le joueur a choisi de **porter** (pause, onglet « Pouvoirs » ; `Save::equipes`), dans l'ordre
  choisi. Absente (sauvegarde plus ancienne, jamais choisi) : les premiers trouvés sont portés ; une liste vide est un
  choix (tout retiré). `powers` reste la liste des pouvoirs **trouvés**, jamais raccourcie. `apply` ne fait porter que des
  pouvoirs trouvés et donnés par les tablettes de ce monde, quatre au plus (`maxPowers`). `version` reste 1.
* L'écriture passe par le fil d'écriture du jeu (`FileUtil::writeTextAtomicSoon`), jamais dans l'image en cours.
* Les cœurs de cristal déjà pris sont recomptés d'après la liste `taken` (rien d'autre n'est stocké).
* La sauvegarde reste sur l'ordinateur ; elle n'est pas encore liée au compte en ligne.

### La mort

Le monde est joué comme un entraînement (rien n'y compte) : `GameWorld` y laisse Nova cachée après sa chute.
C'est la scène qui la ramène (`GameScene::fixedUpdate` puis `finishRun`) : elle enregistre, puis se refait depuis
la sauvegarde, comme « Recommencer ». Nova cachée par un film n'est pas tombée, et une scène déjà en train de
partir (« Retour à la carte » pendant la chute) part. La simulation n'est pas touchée.

### Les vérifications

`./build/bin/cosmic_tests "outremonde"` :

1. la sauvegarde relue est celle écrite, et un fichier abîmé ou hostile ne casse rien ;
2. un fichier coupé est mis de côté et non écrasé, les clés inconnues survivent à une écriture, le fichier d'une
   version plus récente n'est pas réécrit ;
3. le monde tel qu'il est construit : salles sans chevauchement, objets gardés nommés et dans une salle, ennemis
   connus, **aucun giga-boss** ;
4. une visite repart de ce qui a été trouvé (objets pris absents, pouvoirs portés, dernière balise ; une tablette
   prise sans son pouvoir reste à prendre) ;
5. Nova arrive debout et indemne au Seuil et à chaque balise ;
6. les pouvoirs ouvrent le monde dans l'ordre (l'Onde énergétique, dans `r2_1`, se prend sans aucun pouvoir et n'ouvre
   rien ; une sauvegarde d'avant la 2.193 l'y trouve aussi), et rien de ce qui est gardé n'est hors d'atteinte
   (ce que seule une forme atteint est vérifié à part, voir « Les formes de Nova ») ;
7. dans la vraie boucle du jeu, ce qui est trouvé est gardé d'une visite à la suivante ; une chute ramène Nova
   vivante à la dernière balise, et quitter pendant la chute quitte bien ;
8. `tools/levelgen/outremonde_kept.txt` liste exactement ce que les sauvegardes peuvent nommer dans ce monde
   (objets gardés et balises) : une livraison sans `--freeze`, ou une liste vidée, est refusée. `--freeze` récrit aussi
   `outremonde_garnis.txt` (les éclats que pose Garnir) : les deux se livrent ensemble, sinon une salle refaite pose
   au sol des éclats que Garnir pose déjà, et le monde ne se régénère plus (2.217) ;
9. une salle réussie le reste : levier inerte et passage libre, porte fermée sinon ;
10. portes fermées comptées comme des murs, ce qui est atteint ouvre le reste : toutes les balises et tous les passages sont
    atteints sans rien ouvrir (« une énigme garde un trésor, jamais le passage »), et tout ce qui est gardé finit par l'être
    (les passages de Mini à part, comme au point 6) ;
11. chaque fin de salle peut arriver, ce qu'elle change existe, et, toutes les salles réussies, tout ce qui est gardé reste
    atteint. Ces deux contrôles sont généreux : un refus est sûr pour les mécaniques qu'ils connaissent, « atteint » ne prouve
    rien (la preuve, c'est `outremonde_preuve.py`).

## Le bestiaire (2.192 : les Racines suspendues ; 2.193 : les Conduits ; 2.194 : les Sables creux ; 2.197 : la Forge noyée ; 2.199 : les Lacs du dessous)

Chaque région a ses propres créatures et sa gardienne, jamais celles de la campagne.

**Plus dangereuses (30 décembre).** Une passe du générateur, `tools/contentgen/outremonde_durcir.py`, règle toutes les
créatures ordinaires (ni boss, ni monture) dans le même sens : des tirs ×1,5 plus rapides, davantage pour les tirs lents (un
tir qui suit reste plus lent que Nova), des ruées 30 % plus vives, une détection ×1,5, une poursuite plus rapide et moins de
temps mort entre deux attaques ; l'annonce de chaque attaque ne change pas. Selon la profondeur de la région, un cœur de
plus au corps à corps dès la Forge noyée, et pour les tirs isolés et le contact dès les Cavernes de cristal (la distance au
Seuil multiplie ensuite le tout comme avant). Quelques créatures par région ralentissent (la glu, le sable, le givre…),
paralysent un instant (une onde au sol, un bond, la note de sel, l'onde de marée), empoisonnent (les spores et le pollen des
Racines et des Jardins) ou brûlent (les étincelles et la fonte de la Forge, le feu follet du Ciel, le plasma des Cavernes, le
soleil des Nuages) ; celles qui ne faisaient qu'appeler, maudire ou geler le
sol ont reçu une vraie attaque. Seules la cupule (qui fuit) et le tuteur (le totem) ne se battent toujours pas.

| Créature | Rôle dans le monde | Ce qu'elle demande au joueur |
|---|---|---|
| Radicelle | sol, zones faciles | elle trottine et pince : sauter par-dessus |
| Bogue | sol | elle roule droit devant elle, puis reste sonnée contre un mur |
| Souchard | sol, zones profondes | il se protège de son bras d'écorce et lance une onde au sol |
| Marcotte | sol, zones profondes | ses pousses jaillissent sous les pieds : ne pas rester en place |
| Akène | sol, zones profondes | sa graine suit lentement, longtemps : la semer |
| Samarelle | vol | un rideau de graines ailées qui tombe : ne pas rester dessous |
| Phyllie | vol | un piqué en fléchette, puis un instant d'étourdissement |
| Lumignon | plante fixe | des bulles de sève qui montent et traversent les branches |
| Ronceau (2.223) | sol, profondeur 10 et plus | il fouette de sa canne épineuse ; plus loin du Seuil, ses ronces jaillissent du sol sur toute sa portée |
| Épinette (2.223) | sol, profondeur 10 et plus | ses épines jaillissent sous les pieds ; plus loin, une haie de quatre |
| Mûrelle (2.223) | vol, profondeur 10 et plus | une grêle de mûres tombe sur toi ; plus loin, une averse de cinq |
| Glandin (2.225) | sol, profondeur 4 et plus | il sautille sur place puis bondit droit sur toi ; plus loin, de presque deux fois plus loin |
| Strobile (2.225) | sol, profondeur 16 et plus | il roule au sol, s'arrête et lance trois écailles en éventail ; plus loin, cinq |
| Crosselle (2.225) | sol, profondeur 12 et plus | elle garde sa place et fouette de sa crosse à bout de bras ; plus loin, de plus loin encore |
| Chardonne (2.225) | sol, profondeur 15 et plus | elle garde ses distances et tire une épine rapide ; plus loin, trois en éventail |
| Morillon (2.225) | sol, profondeur 15 et plus | trois arcs de spores qui retombent ; plus loin, cinq |
| Traçante (2.225) | sol, profondeur 20 et plus | une racine sort sous les pieds et suit au sol : ne pas s'arrêter ; plus loin, plus souvent |
| Vesseloup (2.225) | plante fixe, profondeur 25 et plus | un anneau de spores tout autour, avec une seule ouverture : la trouver ; plus loin, plus large |
| Rossolis (2.225) | plante fixe, profondeur 32 et plus | il t'attire, puis referme ses feuilles sur qui s'approche ; plus loin, il attire plus fort |
| Lucelle (2.225) | vol, profondeur 14 et plus | elle vise puis crache un grain de pollen lumineux ; plus loin, trois |
| Cétoine (2.225) | vol, profondeur 12 et plus | elle fonce tête la première ; plus loin, de plus loin et plus vite |
| Éventaille (2.225) | vol, profondeur 22 et plus | elle bat fort et te repousse ; plus loin, une bourrasque plus longue et plus forte |
| Pollinelle (2.225) | vol, profondeur 20 et plus | une couronne de pollen tourne autour d'elle ; plus loin, quatre grains au lieu de trois |
| Ortille (2.227) | sol, profondeur 2 et plus | sa piqûre brûle et ralentit un moment ; plus loin, de plus loin et plus longtemps |
| Gousset (2.227) | sol, profondeur 12 et plus | une gousse en cloche qui éclate en trois pois là où elle tombe ; plus loin, cinq |
| Bardane (2.227) | sol, profondeur 14 et plus | ses capitules rebondissent trois fois au sol ; plus loin, trois capitules à la fois |
| Lierrette (2.227) | plante qui garde sa place, profondeur 18 et plus | des baies de glu qui collent aux murs un moment avant de tomber ; plus loin, trois |
| Écussonne (2.227) | sol, profondeur 22 et plus | sa carapace arrête tout ce qui vient de face (passer derrière ou sauter par-dessus) ; elle fonce ; plus loin, de plus loin |
| Résinelle (2.227) | plante fixe, profondeur 24 et plus | un jet de résine brûlante droit devant ; plus loin, plus long et qui balaie |
| Libelline (2.227) | vol, profondeur 14 et plus | elle trace une ligne vers toi, pique le long et remonte ; plus loin, plus vite |
| Méandrine (2.227) | vol, profondeur 16 et plus | des graines qui ondulent en vol, de haut en bas ; plus loin, deux qui ondulent plus large |
| Bourdonne (2.227) | vol, profondeur 20 et plus | une pelote de pollen qui te suit ; plus loin, trois |
| Brumille (2.227) | vol, profondeur 24 et plus | intangible par moments ; des spores en spirale sur trois bras ; plus loin, cinq bras |
| Impatiente (2.231) | sol, profondeur 6 et plus | elle s'allume en te voyant et éclate trois secondes plus tard (`fuse`) ; abattue avant, elle n'éclate pas ; plus loin, un coup de cosse plus long |
| Belladone (2.231) | sol, profondeur 10 et plus | déguisée en orbe de vie jusqu'à ce que tu approches (`disguise`), puis elle bondit pour mordre ; plus loin, de plus loin |
| Virevolte (2.231) | sol, profondeur 12 et plus | une boule qui rebondit partout, plus vite à chaque rebond ; sa tête te relance vers le haut (`movement bounce`) ; plus loin, des épines plus longues |
| Bulbille (2.231) | sol, profondeur 14 et plus | lance ses bulbilles en cloche ; à sa mort, deux Radicelles sortent de terre (`deathSpawn`) ; plus loin, trois bulbilles |
| Népenthe (2.231) | plante fixe, profondeur 16 et plus | t'aspire doucement vers sa bouche, qui brûle (`pullAura`) ; plus loin, une lèvre plus longue |
| Guêpine (2.231) | vol, profondeur 18 et plus | pique sur toi ; blessée de moitié, elle entre en rage, plus vive et plus souvent (`enrage`) ; plus loin, de plus loin |
| Noyelle (2.231) | sol, profondeur 20 et plus | abattue, elle laisse son noyau : pas brisé à temps, il germe en Noyelle furieuse (`egg`) ; plus loin, elle roule de plus loin |
| Cuscute (2.231) | sol, profondeur 16 et plus | son fouet te prend un pouvoir quelques secondes, rendu dès qu'elle tombe (`stealPower`) ; plus loin, un fouet plus long |
| Drageonne (2.231) | sol, profondeur 12 et plus | file sous la terre et ressort tout près de toi (`powers.teleport`) ; plus loin, un coup plus long |
| Grillonne (2.231) | sol, profondeur 10 et plus | stridule en te voyant : les créatures d'alentour accourent (`powers.reinforcements`) ; plus loin, un coup de patte de plus loin |
| Cerfrêne (2.236) | sol, une monture, profondeur 8 et plus (69 dans le monde de la 2.236) | il charge bois en avant ; affaibli, il se dompte et se monte : un coureur ([Les montures](#les-montures-2236)) |
| Grimpaud (2.236) | sol, une monture, profondeur 10 et plus (74) | il crache une bulle de sève qui ralentit et fouette de sa langue ; affaibli, un grimpeur à monter |
| Cirrelle (2.236) | vol, une monture, profondeur 55 et plus (71) | trois aigrettes en éventail, puis un piqué ; affaiblie, une volante à monter |
| **La Roncière** (2.232) | seigneur des lieux, une arène à elle (`ronciere`, type `seigneur` 1) | 36 points de vie, deux phases : deux murs de ronces l'enferment avec Nova (`cage`), puis une ronce court sous la terre jusqu'à elle (`tracker`) ; un cœur et une clé d'argent |
| **Le Grand Gui** (2.232) | seigneur des lieux, vol (`grand_gui`, type `seigneur` 2) | 36 points de vie, deux phases : baies qui collent (`rain` gluant), couronne de baies autour de lui (`orbit`), graine qui suit Nova, puis son cœur attire (`well`) ; une clé d'argent |
| **Le Pleure-Sève** (2.232) | seigneur des lieux (`pleure_seve`, type `seigneur` 3) | 38 points de vie, deux phases : larmes de sève, puis sa crue remplit le bas de la salle (`flood`, on attend sur les branches) et sa résine roule en ondes (`ring`) ; un cœur et une clé d'argent |
| **Le Coprin** (2.232) | seigneur des lieux (`coprin`, type `seigneur` 4) | 34 points de vie, deux phases : nuage et spirale d'encre, il fond pour reparaître ailleurs (`blink`), puis laisse un double (`mirror`) ; une clé d'argent |
| **Le Lucane** (2.232) | seigneur des lieux (`lucane`, type `seigneur` 5) | 38 points de vie, deux phases : coup de pince, ruée tête basse (`charge`), envol lourd et retombée (`leap`), puis son vrombissement repousse (`gust`) ; un cœur et une clé d'argent |
| **L'Aïeule-Racine** | gardienne, dans l'antre (`aieule_racine`) | 60 points de vie, trois phases, sept attaques ; jamais un giga-boss. Depuis la 2.218 elle se bat dans toute la salle, sous une carapace : trois leviers à minuterie, un par tiers de la salle à trois hauteurs, la mettent à nu 30 s chacun |

* Les définitions (`data/enemies/<id>.json`) sortent de `tools/contentgen/outremonde.py` : changer une valeur là, le
  relancer, jamais les fichiers à la main. Chaque créature porte `"outremonde": "racines"` : elle est rangée dans le
  dossier « Outremonde › Racines suspendues » des éditeurs et reste hors de la campagne (bestiaire des planètes,
  succès, arènes, statistiques de boss).
* Les planches (`assets/sprites/enemies/<id>.png`, `assets/animations/<id>.json`) sortent des générateurs
  `tools/assetgen/characters/outremonde_<id>.py` (pièces communes : `outremonde_common.py`) ; les quatre tirs
  (`samare`, `bulle_seve`, `aigrette`, `pousse`) de `tools/assetgen/outremonde_projectiles.py`, sur une seconde
  planche de tirs (`assets/animations/outremonde_projectiles.json`).
* Depuis le 31 décembre, plus aucune créature des Racines ne tire ceux de la campagne : leurs tirs propres sont sur
  `assets/animations/outremonde_projectiles_racines_tirs.json` (`tools/assetgen/outremonde_projectiles_racines_tirs.py`) :
  `pelote_pollen` (Bourdonne), `lueur_lucelle` (Lucelle), `spore_brumille` (Brumille), `grain_pollinelle` (Pollinelle),
  `spore_morille` (Morillon), `spore_vesse` (Vesseloup), `encre` et `goutte_encre` (Le Coprin), `motte_racine` (Le
  Déraciné), `pepin_voile` (La Haute-Voile), `baie_gui` (Le Grand Gui), `epine_ronce` (La Roncière) et `souffle_elytre`
  (Le Lucane). Seul le dessin change : la taille d'un tir est son `projectileRadius`, aucune règle ne bouge.
* Le même dessin se rend 4 fois plus fin : `python3 tools/assetgen/characters/outremonde_sheets.py --scale 4 --out DOSSIER`.
  Le ×4 n'entre jamais dans le dépôt : il se propose sur le site (Textures), une fois le ×1 livré
  ([ASSET_OVERRIDES.md](ASSET_OVERRIDES.md) § 8).
* Le signal commun à tout ce monde : chaque créature a un cœur de sève et une crête ; pendant l'annonce d'une
  attaque le cœur gonfle et blanchit (la crête se dresse aussi, sauf avant le saut de la gardienne, où elle se
  couche) ; à la mort le cœur s'éteint.
* La gardienne ne s'appelle pas « la Mère-Racine » : c'est le surnom de Mycélia, gardienne d'une planète.
* Les ronces (2.223) : à partir de la profondeur 10, une créature sur trois parmi la Bogue et l'Akène devient une
  Épinette, le Souchard et la Marcotte un Ronceau, la Samarelle et la Phyllie une Mûrelle. Le générateur
  (`tools/levelgen/outremonde.py`, `ronce` et `poser_ronces`) tire la créature comme avant, puis la change en ronce
  une fois le monde posé, à la même place (même pied, même milieu) : aucun autre objet du monde ne bouge. Leur tir
  vient des planches existantes (`pousse` pour les épines, `drupe` pour les mûres).
* La troisième vague (2.225) : de la même clé que les ronces, une autre part. Parmi les créatures qui ne deviennent
  pas ronces, une sur trois devient l'une des douze, chacune à partir de sa profondeur (tableau ci-dessus) : la
  Radicelle et la Bogue un Glandin, la Bogue aussi un Strobile, l'Aubier une Crosselle, l'Akène une Chardonne, la
  Marcotte un Morillon, le Souchard une Traçante, le Lumignon un Vesseloup, le Baliveau un Rossolis ; deux sur trois
  pour les volants (la Samarelle une Lucelle ou une Éventaille, la Phyllie une Cétoine ou une Pollinelle). Même
  passage que les ronces (`NOUVELLES`, `ronce` et `poser_ronces`) : même pied, même milieu, rien d'autre ne bouge.
  Leurs tirs viennent des planches existantes (`ligule`, `pollen`, `aigrette`, `root_spike`).
* La quatrième vague (2.227) : la part qui n'avait aucune place dans la troisième (une sur trois) se partage en trois
  par une autre part de la même clé, si bien qu'aucune créature posée avant ne change : la Radicelle une Ortille,
  la Bogue une Bardane, l'Akène un Gousset, la Marcotte une Lierrette, le Souchard une Écussonne, le Lumignon une
  Résinelle ; la Samarelle une Méandrine ou une Bourdonne, la Phyllie une Libelline ou une Brumille. Elles apportent
  au bestiaire des règles du moteur jusque-là réservées aux autres régions : bouclier de face (`frontShield`),
  intangibilité par moments (`phase`), tirs qui ralentissent, collent, ondulent ou rebondissent. Restent libres pour
  la vague suivante : les places 1 à 4 de l'Aubier et du Baliveau, et les dernières des autres.
* La cinquième vague (2.231) prend les places restées libres, sur les espèces qu'on croise le plus loin du Seuil :
  l'Akène une Bulbille, une Impatiente ou une Drageonne, la Bogue une Virevolte ou une Grillonne, la Marcotte une
  Belladone ou une Cuscute, le Souchard une Noyelle ou une Népenthe, la Phyllie une Guêpine ; aucune créature posée
  avant ne change. Cinquante créatures aux Racines, chacune avec une règle du moteur qu'elles n'avaient pas : la
  mèche (`fuse`), la mimique (`disguise`), le rebond (`movement bounce`), la division (`deathSpawn`), l'aura qui
  attire (`pullAura`), la rage au seuil (`enrage`), l'œuf (`egg`), le vol d'un pouvoir (`stealPower`), la
  téléportation et l'alerte des voisines (`powers`). Restent libres : les places 1 à 4 de l'Aubier et du Baliveau,
  2 à 4 de la Radicelle et du Lumignon, la dernière de la Samarelle. (2.236 : les montures prennent les places 2 et 3
  de l'Aubier et la dernière de la Samarelle, [Les montures](#les-montures-2236) ; reste la place 1 de l'Aubier.)

### L'onglet « Bestiaire » de la pause

Dans la pause de l'Outremonde, juste avant « Réglages » : région par région, les créatures **rencontrées** en couleur
(dessin animé, nom) et les autres en **ombre noire** sur un halo de la couleur de la région, sans nom ; le gardien
dans une bande large à bord doré. À droite, la fiche de la case visée : description, points de vie, attaques — rien
de cela pour une ombre. Un gardien rencontré porte « Pas encore vaincu. », battu « Vaincu » et un trophée — d'où
que Nova regarde (2.232) : ceux des autres fichiers du monde sont lus dans l'index `monde.json`, qui note l'objet de
chaque boss de chaque salle (6ᵉ champ de « liste », dans l'ordre de ses boss). Les
créatures rencontrées depuis la dernière ouverture passent de l'ombre à la couleur sous les yeux du joueur.
Détail de l'écran, des données et des tests : [OUTREMONDE_BESTIAIRE.md](OUTREMONDE_BESTIAIRE.md).

* **Rencontrer** : la créature est éveillée, à l'écran, dans la salle où est Nova (`GameScene::noteCreaturesMet`) ;
  un gardien endormi dans son antre ne compte pas, ni une créature encore déguisée (le Perlaguet, tant qu'il passe pour
  une orbe). C'est un constat d'affichage : ni ordre, ni simulation.
* **La liste** sort des définitions (`outremonde::bestiaire`) : les créatures du jeu dont le champ `outremonde`
  nomme une région du monde construit. Rien n'est à faire pour une région nouvelle : le test « outremonde bestiaire
  3 » refuse une créature listée que le monde ne pose ni n'invoque nulle part (son ombre ne se lèverait jamais).
* Hors de l'Outremonde, ou dans un monde sans créature (liste vide), l'onglet n'existe pas.

### Les Conduits (2.193)

Le bestiaire de la deuxième région est livré avant ses salles : ses créatures sont dans les éditeurs (dossier
« Outremonde › Conduits »), pas encore dans le monde. Elles portent `"outremonde": "conduits"`.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Fuitard | sol, patrouille | un court jet de vapeur visé au début de l'annonce : bouger pendant qu'il siffle |
| Rivetin | sol, par bonds | deux rivets lancés en cloche : avancer sous l'arc ou reculer |
| Grenaillon | sol, patrouille | une bille d'acier qui ricoche (6 rebonds), et une ruade de près |
| Avaloir | fixe, à l'affût | il aspire Nova vers lui : courir à contre-courant, sinon son pavillon claque |
| Cornevent | sol, patrouille | son souffle repousse et charrie des tortillons de vapeur |
| Girovanne | vol | trois écrous tournent autour de lui : frapper entre deux passages |
| Cymbalune | vol | une onde en anneau qui ne laisse qu'une ouverture : la viser |
| Lichévent | plante fixe | un jet de vapeur qui se lève du bas vers le haut comme un rideau : passer avant |
| **Le Ver des conduits** | gardien (`ver_conduits`) | 70 points de vie, trois phases, sept attaques ; jamais un giga-boss |

* Mêmes outils que pour les Racines : `tools/contentgen/outremonde.py` écrit leurs définitions (les Racines
  restent identiques à l'octet), `tools/assetgen/characters/outremonde_<id>.py` les planches. Les six tirs (`rivet`,
  `bille`, `tortillon`, `ecrou`, `goutte`, `colonne`) sortent de `tools/assetgen/outremonde_projectiles_conduits.py`,
  sur leur propre planche (`assets/animations/outremonde_projectiles_conduits.json`).
* Une région de plus = une planche de tirs de plus, jamais une planche redessinée : une ligne dans
  `kMoreProjectiles` (`game/gameplay/Projectile.h`, lues dans l'ordre), et son dossier dans
  `ui/widgets/FolderList.cpp` (`enemyFolderOrder` : Boss, Racines, Conduits, Sables creux, Forge noyée,
  Lacs du dessous, Cité des engrenages).
* Le Ver se touche partie par partie (cœur = point faible ×2, anneaux = blindage ×0,5, tête dangereuse pendant le
  coup de tarière) : `python3 tools/assetgen/hitparts.py --only ver_conduits --rig-labels` après tout changement de
  sa planche.
* Grenaillon est la première créature ordinaire dont un tir rebondit, et Avaloir, Cornevent, Girovanne et Cymbalune
  les premières à employer aspiration, souffle, ronde et anneau, jusqu'ici réservés aux gardiens : le moteur les
  joue tels quels (aucune règle de simulation ne change).
* Une révision d'une de ces créatures ne se publie pas depuis l'administration : l'Outremonde joue toujours la
  définition du jeu (l'éditeur d'entités le dit et refuse). Une copie faite dans un éditeur perd la marque
  `outremonde` : c'est la créature du joueur.
* Le générateur du monde les place par rôle (`GROUND_EASY`, `GROUND_HARD`, `FLYING`, la plante, la gardienne) ; ces
  listes changent librement sans déplacer autre chose.
* Les parties de frappe de la gardienne : `python3 tools/assetgen/hitparts.py --only aieule_racine --rig-labels`, à
  relancer si sa planche change.

### Les Sables creux (2.194)

Le bestiaire de la troisième région est livré avant ses salles, comme celui des Conduits : ses créatures sont dans les
éditeurs (dossier « Outremonde › Sables creux »), pas encore dans le monde. Elles portent `"outremonde": "sables"`.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Bêchon | sol, patrouille | il plonge sous le sable et ressort près de là où Nova était : ne pas rester en place |
| Crissel | sol, patrouille | trois notes lentes en file, à hauteur de tête : glisser ou s'accroupir dessous, ou sauter par-dessus |
| Portejarre | sol, garde sa place | à sa mort, deux Bêchons sortent de son urne : reculer de deux pas au dernier coup |
| Enlisard | sol, garde sa place | sa motte alourdit, puis il bondit : éviter la motte, sinon sauter par-dessus lui |
| Sillonnier | sol, avance sans reculer | un sillon de geysers court jusqu'à Nova : fuir, ou double saut vers lui |
| Gouttambre | vol | son rayon brûle l'endroit où Nova était, et y reste : choisir son côté sans changer d'avis |
| Voilesel | vol | deux doubles tombent avec lui : le vrai est plein, les doubles sont transparents |
| Fumerose | plante fixe | sa poudre reste en l'air et ferme le passage : la faire tirer ailleurs, ou double saut |
| **La Reine des sables** | gardienne (`reine_sables`) | 80 points de vie, trois phases, huit attaques ; jamais un giga-boss |

La Reine ne marche pas, sa robe glisse. Ses trois phases (seuils 100, 66 et 33 % de sa vie) :

1. **Sable dormant** : Retombée de strates, Poignée de mottes, Couronne effeuillée, Grand sillage ;
2. **Palais des reflets** : Retombée de strates, Grand sillage, Émergence, Cour des reflets ;
3. **La voûte s'écoule** : Retombée de strates, Grand sillage, Couronne effeuillée, Émergence, Jarres de poussière,
   Voûte percée, par enchaînements de deux.

| Attaque | Ce qu'elle fait | La réponse |
|---|---|---|
| Retombée de strates | ses plaques retombent : deux ondes au ras du sol | un saut |
| Poignée de mottes | cinq mottes en cloche qui ralentissent, là où Nova va | attendre le jet, puis fuir |
| Couronne effeuillée | quatre pétales en éventail, le milieu vide | s'arrêter dès qu'elle s'incline, ou s'éloigner si elle est proche ; jamais vers elle |
| Grand sillage | quinze geysers l'un après l'autre, de ses lames jusqu'à Nova | fuir, ou double saut ; casser d'abord le double qui barre la route |
| Émergence | elle s'enfonce et ressort dans le dos de Nova | deux pas droit devant, puis se retourner : la meilleure ouverture |
| Cour des reflets | deux doubles qui copient ses autres attaques | un coup casse un double ; la vraie n'est pas transparente |
| Jarres de poussière | trois jarres, trois nuages qui restent | se loger entre deux marques |
| Voûte percée | si Nova est loin (15 cases au moins) : six filets de sable tombent de la voûte, l'un après l'autre | s'arrêter entre deux marques, sans sauter |

* Mêmes outils que pour les autres régions : `tools/contentgen/outremonde.py` écrit leurs définitions,
  `tools/assetgen/characters/outremonde_<id>.py` les planches. Les sept tirs (`note_sel`, `motte_lourde`, `jet_sable`,
  `bouffee`, `petale_gypse`, `jarre`, `filet_sable`) sortent de `tools/assetgen/outremonde_projectiles_sables.py`, sur
  leur propre planche (`assets/animations/outremonde_projectiles_sables.json`), dessinés couchés, tête à droite : le
  jeu les tourne selon leur vitesse.
* Les trois signes de la région, sur chaque créature : des strates de grès couchées, une crête de gypse dressée
  pendant toute annonce, un cœur de fulgurite turquoise qui gonfle puis blanchit, et s'éteint à la mort.
* La Reine se touche partie par partie (cœur = point faible ×2 ; corps, tête, robe, lames et pétales ×1) :
  `python3 tools/assetgen/hitparts.py --only reine_sables --rig-labels` après tout changement de sa planche. Aucun
  blindage, exprès : ses doubles se battent avec les mêmes parties, et un coup doit toujours en casser un.
* Fumerose est la première créature ordinaire à lancer un nuage qui reste, et Voilesel la première à se dédoubler,
  jusqu'ici réservés aux gardiens (aucune règle de simulation ne change).
* À placer avec soin, le jour où la région a ses salles : Voilesel dans une salle d'au moins 24 cases de large (ses
  doubles naissent à 170 px de chaque côté), Bêchon et Portejarre à 4 cases au moins d'un mur mince (le terrier ne
  regarde pas les murs), aucun Enlisard au bord d'un trou (son bond non plus).

### La Forge noyée (2.197)

Le bestiaire de la quatrième région est livré avant ses salles, comme ceux des Conduits et des Sables : ses créatures
sont dans les éditeurs (dossier « Outremonde › Forge noyée »), pas encore dans le monde. Elles portent
`"outremonde": "forge"`. Ce sont des outils de fonderie qui ont pris vie dans la lave.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Lingotin | sol, patrouille | le premier coup le met en rage : le finir d'affilée, ou ne pas le toucher |
| Tenaillon | sol, garde ses distances | ses étincelles retombent toujours aux mêmes distances : l'abri est juste devant lui, à longueur de bras |
| Creusard | sol, garde sa place puis suit | son creuset pare tout de face et tourne vers Nova : un saut bas par-dessus lui, deux ou trois coups dans le dos |
| Gueusard | sol, patrouille | il bascule du côté où l'élan de Nova l'emporte : reculer d'un pas, ou le feinter |
| Roulebande | sol, patrouille | le sol repousse autour de lui : entrer en courant, frapper, se laisser porter dehors avant le bélier |
| Coulaile | vol | elle se pose là où Nova était, puis verse vers elle une nappe brûlante : quitter la marque, puis sauter par-dessus elle |
| Croquepalan | vol | son piqué emporte un pouvoir pendant 8 s : s'écarter de la ligne une fois figée ; le tuer rend le pouvoir |
| Lingotière | moule fixe | elle démoule des Lingotins, deux au plus à la fois : casser le moule d'abord, de l'autre côté |
| **Le Fondeur** | gardien (`fondeur`) | 90 points de vie, trois phases, sept attaques ; jamais un giga-boss |

Le Fondeur porte deux creusets au bout d'un joug qui a poussé dans ses épaules. Ses trois phases (seuils 100, 66 et
33 % de sa vie) :

1. **Le vieux joug** : Coup de balancier, Vagues de fonte, Éclats du joug, Égouttée ;
2. **Les scories montent** : Coup de balancier, Égouttée, Trait de scorie, Creusets renversés ;
3. **Le joug se fend** : les six attaques des deux premières phases, par enchaînements de deux.

À bout de vie, il ne tombe pas tout de suite : il rugit et lance sa septième attaque, Dernière coulée (`finalAttacks`).

| Attaque | Ce qu'elle fait | La réponse |
|---|---|---|
| Coup de balancier | son creuset avant part au bout de sa chaîne, au ras du sol | reculer dès l'annonce ; aucun saut simple ne la passe |
| Vagues de fonte | deux coulées de trois gouttes en cloche, chacune là où est Nova quand elle part | courir sans s'arrêter |
| Éclats du joug | trois paires d'étincelles, juste au-dessus et juste au-dessous de Nova | ne pas bouger : de près, fuir est puni aussi |
| Égouttée | onze larmes de scorie tombent l'une après l'autre, de lui vers Nova et au-delà | courir devant la file ; dos au mur, se tenir entre deux marques |
| Trait de scorie | un trait qui rebondit deux fois, son trajet montré une seconde avant | sortir du dessin d'un pas |
| Creusets renversés | deux creusets, l'un après l'autre, là où est Nova ; chacun laisse une flaque qui brûle | courir dans un seul sens, sans demi-tour |
| Dernière coulée | son dernier souffle : sept grosses gouttes tombent d'un coup | se glisser entre deux marques |

* Mêmes outils que pour les autres régions : `tools/contentgen/outremonde.py` écrit leurs définitions,
  `tools/assetgen/characters/outremonde_<id>.py` les planches. Les cinq tirs (`goutte_fonte`, `etincelle_fer`,
  `larme_scorie`, `creuset_plein`, `limaille`) sortent de `tools/assetgen/outremonde_projectiles_forge.py`, sur leur
  propre planche (`assets/animations/outremonde_projectiles_forge.json`), dessinés tournés vers la droite : le jeu les
  tourne selon leur vitesse. `limaille` est au Tenaillon, les quatre autres au Fondeur.
* Les quatre signes de la région, sur chaque créature : un vide dans la silhouette (anneau, anse, crochet, mâchoires
  ouvertes), la lumière qui vient du dessous, une crête d'acier bleui de deux lames (quatre pour Le Fondeur) toujours
  du même côté et dressée pendant toute annonce, un cœur vert acide qui gonfle puis blanchit, et s'éteint à la mort.
  Dans les salles de la Forge, ce vert reste réservé aux cœurs et aux nappes de scorie : ni poison ni acide verts.
* Le Fondeur se touche partie par partie (cœur = point faible ×2, creusets = blindage ×0,5 ; corps, tête, joug,
  manteau, bras et chaînes ×1) : `python3 tools/assetgen/hitparts.py --only fondeur --rig-labels` après tout
  changement de sa planche. Le cœur se prend de face, d'un petit saut sous le creuset avant.
* Ses `attackRange` (140) et l'écart des marques de l'Égouttée (`spread` 50) vont ensemble : il s'arrête à 0,7 fois
  cette portée, ce qui laisse à Nova, dos au mur, la place d'éviter le balancier et de tenir entre deux larmes.
* Lingotin, Creusard, Roulebande et Croquepalan sont les premières créatures du jeu à employer la rage au premier
  coup (`enrage`), le bouclier qui tourne (`frontShield`), l'aura qui repousse (`pullAura` négative) et le vol d'un
  pouvoir (`stealPower`), jusqu'ici offerts aux seuls éditeurs (aucune règle de simulation ne change).
* À placer avec soin, le jour où la région a ses salles : `lingotin.json` s'écrit avant `lingotiere.json` (qui
  l'invoque) ; Creusard sous 90 px de plafond libre au moins et 60 px de sol de chaque côté ; Lingotière avec 64 px de
  sol libre de chaque côté et 100 px de plafond ; Roulebande à 48 px au moins de toute cloison mince (son aura traverse
  les murs) et à 80 px d'une fosse de lave ; Gueusard une fois au moins à 40 à 60 px d'une fosse (il y bascule) ;
  Croquepalan après la première tablette de pouvoir ; dans l'antre du Fondeur, des perchoirs de 144 px de haut au plus.


#### La Forge noyée, seconde vague : neuf boss et onze créatures

Neuf boss de plus (`tools/contentgen/outremonde_forge_boss.py`), chacun seul dans son arène sous une carapace que trois
leviers à minuterie mettent à nu (`arene_de_bete`), dans neuf salles de la suite (`outremonde_forge.py`, `ARENES`,
rangées 290 à 342, aucune qui garde un secret ou un mécanisme livré) : les champions le Marteleur, la Soufflerie, le
Laminoir et la Crassière, les seigneurs des lieux la Coulée-mère, le Tisonnier, la Cloche noyée, le Creuset-roi et la
Grue noyée. Ils brûlent, frappent de près et tirent vite (la passe des boss plus durs, `outremonde_boss_durs.py`).

Onze créatures ordinaires de plus (`tools/contentgen/outremonde_forge_creatures.py`), vingt en tout avec la Scorielle,
chacune une attaque de près et une de loin, avec brûlure, étourdissement ou ralentissement :

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Bullefonte | vol, dans la lave | elle gonfle puis éclate en anneau de gouttes : s'éloigner pendant qu'elle gonfle |
| Nagefonte | vol, dans la lave | elle mord en passant, puis crache trois scories : sortir de sa ligne |
| Braisillon | vol, au ras de la lave et dedans | ses braises en éventail, puis son piqué : frapper quand il remonte |
| Fondelle | sol | sa morsure brûle, ses gouttes retombent où Nova va : changer de sens |
| Mâchelot | sol | son bond étourdit : l'attendre, puis frapper pendant qu'il se relève |
| Enclumot | sol, lourd | son onde file au sol : sauter par-dessus |
| Rivelame | sol | elle fonce, puis projette ses rivets : l'éviter par le haut |
| Coquefer | sol, lourd | il se ferme et roule : frapper quand il se rouvre |
| Tuyaulin | tuyau fixe | ses braises en rafales, la fonte qui jaillit sous Nova : ne pas rester en place |
| Cendreuse | vol | son nuage ralentit, son souffle pousse vers la lave : garder le bord |
| Crochetier | vol | il tire Nova vers lui, puis plonge : courir contre le treuil |

Elles s'ajoutent après les créatures de la première vague, tirées à part (`_seconde_vague`) : aucune créature posée avant
ne bouge. La Lingotière, le Creusard et la Roulebande y reviennent plus souvent ; les salles noyées, vides jusque-là, ont
deux à quatre nageuses (`_peupler_noyee`).

### Les Lacs du dessous (2.199)

Le bestiaire de la cinquième région est livré avant ses salles, comme les trois précédents : ses créatures sont dans les
éditeurs (dossier « Outremonde › Lacs du dessous »), pas encore dans le monde. Elles portent `"outremonde": "lacs"`. Ce
sont des bêtes pâles des eaux sans jour, moitié chair laiteuse, moitié calcaire.

> **Deux règles à ne pas manquer le jour où la région a ses salles** (rien dans le moteur ne les garde) :
>
> 1. **aucune créature de la meute des Lacs (Perlaguet, Souffleau, Tirecoque, Affleurine) n'est posée endormie dans un
>    monde qui contient une Bercelame.** Sa mort étourdit toute la meute du monde, sans regarder la distance ni le
>    sommeil (`EnemyMechanics::onKilled`) : elle réveillerait des bêtes endormies plusieurs salles plus loin ;
> 2. **aucune salle à Buvonde avant celle qui donne l'Onde énergétique** : tout ce qu'elle apprend, c'est à ne pas s'en
>    servir.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Perlaguet | sol, déguisé en orbe d'énergie | il s'ouvre quand Nova est à 64 px : s'arrêter, ou le frapper dès qu'il se montre |
| Souffleau | sol, garde ses distances | deux bulles montent à 30 px de chaque côté de Nova : ne pas bouger ; son corps ne blesse pas |
| Tufarque | porte vivante, fixe | rien ne l'entame tant que respire le Souffleau relié derrière lui : sauter par-dessus, tuer le petit, puis frapper le gros, étourdi 2,6 s |
| Tirecoque | sol, patrouille | quatre plaques, un coup en casse une, petit ou gros : sauter sa charge, puis frapper vite et souvent |
| Affleurine | sol, patrouille | elle devient eau 2,2 s sur 4,4 s, et les coups la traversent : attendre qu'elle reprenne corps, en reculant (pâle, elle frappe encore) |
| Bercelame | vol, cheffe de la meute | sa mort étourdit la meute 2,5 s : la garder pour l'instant où l'on est débordé |
| Larmière | vol | cinq larmes de suite, chacune là où est Nova : marcher dans un seul sens, sans s'arrêter ni se retourner |
| Buvonde | vasque fixe | l'Onde énergétique la soigne : l'épée, de près, et sauter la vague qu'elle verse |
| Ondoyelle (2.236) | sol et eau, une monture | elle crache de l'eau et mord ; affaiblie, elle se dompte et se monte ([Les montures](#les-montures-2236)) |
| **Le Léviathan pâle** | gardien (`leviathan_pale`) | 100 points de vie, trois phases, six attaques ; jamais un giga-boss |

Ses trois phases (seuils 100, 66 et 33 % de sa vie) :

1. **La nappe immobile** : Lame de fond, Souffle du fond, Perles de caverne, Embruns pâles ;
2. **Le lait des grottes** : Lame de fond, Souffle du fond, Perles de caverne, Lait de lune ;
3. **Le gel du fond** : les six attaques, par enchaînements de deux.

| Attaque | Ce qu'elle fait | La réponse |
|---|---|---|
| Lame de fond | il se dresse et retombe : le sol sous lui, et une vague de chaque côté | un saut sur place ; tout près, reculer d'abord |
| Souffle du fond | cinq bulles montent ensemble, une là où Nova va, deux de chaque côté | un seul pas de côté, puis ne plus bouger |
| Perles de caverne | trois perles en cloche, une là où Nova va, une de chaque côté | changer d'allure ; dos au mur, un pas vers lui après le lancer |
| Embruns pâles | deux paires d'embruns filent au ras du sol, puis montent | reculer ; dos au mur, un double saut |
| Lait de lune | quatre gouttes tombent ensemble autour de Nova, aucune sur elle ; elles engourdissent | ne pas bouger |
| Verglas de fond | le sol gèle 2,5 s, sans blesser | décider tôt et bouger peu, ou sauter (en l'air, le givre ne compte pas) |

Toutes les 10 s il pâlit, après 0,8 s de tremblement : pendant 1,6 s les coups le traversent et Nova peut passer au
travers, mais ses attaques continuent.

* Mêmes outils que pour les autres régions : `tools/contentgen/outremonde.py` écrit leurs définitions,
  `tools/assetgen/characters/outremonde_<id>.py` les planches. Les six tirs (`bulle_fond`, `larme_blanche`,
  `bulle_berceuse`, `perle_caverne`, `embrun_pale`, `lait_de_lune`) sortent de
  `tools/assetgen/outremonde_projectiles_lacs.py`, sur leur propre planche
  (`assets/animations/outremonde_projectiles_lacs.json`), dessinés tournés vers la droite : le jeu les tourne selon leur
  vitesse. `bulle_fond` sert au Souffleau et au Léviathan, `larme_blanche` à la Larmière, `bulle_berceuse` à la
  Bercelame, les trois autres au Léviathan.
* Les quatre signes de la région : deux matières qui se touchent sans se mêler (chair laiteuse gris mauve, calcaire
  rongé) ; aucun œil, mais trois pores (quatre pour Le Léviathan pâle, aucun sur le Perlaguet) ; la lumière qui vient du
  dessus ; une veine sombre du cœur à la crête (non visible sur le Perlaguet et la Larmière). Le cœur corail gonfle puis
  blanchit et la crête de branchies se dresse pendant toute annonce ; le cœur s'éteint à la mort. Dans les salles des
  Lacs, ce corail reste réservé aux cœurs : ni autre rouge, ni rose.
* Le Léviathan pâle se touche partie par partie (cœur = point faible ×2, pied = blindage ×0,5 ; corps, crête et draperies
  ×1) : `python3 tools/assetgen/hitparts.py --only leviathan_pale --rig-labels` après tout changement de sa planche. Le
  cœur se prend d'un petit saut sur place, à 52 à 58 px de son centre ; au plus près (51 à 54 px, le contact commence à
  50), un coup debout l'atteint aussi, de justesse.
* Trois réglages du Léviathan pâle vont ensemble : `attackRange` 140 (il s'arrête à 0,7 fois cette portée, soit 98 px),
  `minRange` 110 des Perles et `range` 110 des Embruns. Le nombre pair de gouttes du Lait de lune (4) et impair de bulles
  du Souffle (5) est voulu : c'est lui qui fait « ne pas bouger » ou « un pas de côté ».
* Perlaguet, Tufarque, Tirecoque, Affleurine, Bercelame et Buvonde sont les premières créatures du jeu à employer le
  déguisement (`disguise`), le lien qui protège (`totem`), les plaques (`armorPlates`), l'intangibilité (`phase`), la
  cheffe de meute (`packLeader`) et le soin par un pouvoir (`damageMultipliers`, `wave` à -1), jusqu'ici offerts aux seuls
  éditeurs (aucune règle de simulation ne change).
* À placer avec soin, en plus des deux règles du haut :
  * `souffleau.json` s'écrit avant `tufarque.json` (qui l'appelle) ;
  * Perlaguet jamais sur le premier chemin d'une salle ; toujours une vraie orbe visible dans la même salle, et lui à
    l'écart ; jamais là où Nova peut passer à moins de 72 px de lui derrière un mur, un sol ou un plafond (il se
    découvre sans la voir) ;
  * Tufarque tourné vers la seule entrée, 130 px de sol plat libre derrière lui, 100 px de plafond libre ;
  * Tirecoque avec 190 px de sol plat ou un mur plein de chaque côté, sur un banc de 480 px au moins ;
  * Larmière à 80 px au moins d'un mur ou d'un cul-de-sac ;
  * Bercelame avec deux ou trois bêtes de la meute, et 60 px de vide au moins sous elle. L'étourdissement arrête aussi
    l'horloge de l'Affleurine : étourdie pâle, elle reste intouchable les 2,5 s, puis finit sa pâleur ; étourdie pleine,
    elle reste touchable tout ce temps. Ne pas faire reposer une salle à Bercelame sur la seule Affleurine ;
  * l'antre du Léviathan pâle : 56 cases sur 18, au sec, des perchoirs de 144 px de haut au plus.

#### Les salles des Lacs (`tools/levelgen/outremonde_lacs.py`)

* La grille tient en six rangées, de 77 à 82, sous les Conduits (71 à 76), qui s'y raccordent par leur seul bord : 40
  salles et le gouffre du Léviathan pâle (lettre `L`). Le fichier est `data/outremonde/lacs.json` ; un tuyau de couture y
  descend depuis les Conduits. La région ne s'ouvre qu'après les Conduits (`--ouvrir conduits --ouvrir lacs`).
* Chaque salle tient d'un genre, jamais le même que sa voisine : `ilots` (des piliers et l'eau entre eux), `courants`
  (des courants qui portent d'un pilier à l'autre), `poches` (des murs pendus du plafond qui plongent sous l'eau, une
  poche d'air en cloche derrière chacun), `bulles` (des bulles d'eau en l'air, d'où l'on bondit), `vagues` (un bassin
  qui gonfle, ses berges plus hautes que sa crête), `grotte` (au sec, des marches et une niche que seule la Géante ouvre)
  et `ondoyelle` (les trois plus grands lacs, où attendent les Ondoyelles à apprivoiser). La salle d'entrée est une
  grotte. Tout bassin est tenu sur ses côtés et tout son dessous (`tests/test_liquid_containment.cpp`), jamais par un
  faux mur.
* Le chemin obligé descend du gouffre vers l'entrée de la région : la tablette du **Ralenti temporel** (`time_slow`) est
  posée sur ce chemin, dans l'avant-dernière salle avant le gardien, sur un socle de pierre ; à côté, si la place y est,
  une leçon (deux lasers qui battent, un pilon d'acier) et un panneau qui l'explique. Le Ralenti ouvre la Cité des
  engrenages.
* Trois coffres de bois (loot de bois) au bout de culs-de-sac hors du chemin, leurs clés de bronze sur le chemin ; coffres
  et clés sont posés sur un sol sec réservé avant que l'eau ne remplisse la salle. Les balises restent au sec.
* Les recoins des formes (2.243) s'y posent comme ailleurs ; quatre salles (dont la dernière poche d'air, qui garde un
  cœur) sont du genre `poches` d'office.
* **Les abysses (2.241)** : trois salles neuves aux places libres de la grille (`ABYSSES`), entièrement sous l'eau : un dédale de puits et de galeries (celui de la Forge noyée, `outremonde_forge._labyrinthe`) tout rempli, tenu par la roche sur ses côtés et son dessous ; des courants qui portent le long des galeries, des jets qui battent dans les puits, des tourbillons aux carrefours, des pilons, des éclats au fond des culs-de-sac ; deux Plombelines au plus y attendent d'être apprivoisées. On n'y noie pas. Au-dessus d'un cul-de-sac du haut, derrière un faux mur, une grotte cachée sous les eaux (seul le Poisson y monte par le courant qui en ressort, `forme_seule`), qui garde elle-même un coffret de forme double (`outremonde_secrets.coffret`, un secret dans le secret) ; ses passages vont dans `metadata.outremonde.passages`. L'Ondoyelle a ses rôles dans les lacs : un courant de surface et un jet au milieu du lac, qu'elle passe d'un coup de queue.
* Les créatures suivent les règles ci-dessus : Tufarque tourné à droite (son Souffleau naît 84 px derrière, sur le
  même dessus) sur un dessus de 11 cases avec 7 cases de plafond libre, la Buvonde (vasque fixe) sur un dessus de 5
  cases sous 3 cases libres, un seul gros (Tufarque ou Buvonde) par salle ; Tirecoque seulement sur un dessus de 30
  cases ; Perlaguet jamais à moins de 12 cases d'une porte, toujours avec une vraie orbe d'énergie sur un autre dessus
  de la salle ; Larmière à 5 cases de tout mur ; Bercelame (une par salle au plus) seulement s'il y a déjà deux bêtes
  de la meute et 4 cases de vide sous elle. Aucune n'est endormie, sauf le Léviathan pâle dans son antre, dont le sol
  est sec ; un bassin d'eau dormante est tenu contre le mur du fond, hors de sa ronde, et le cœur de cristal qu'il
  garde apparaît près de la porte à sa défaite.
* Décor : roche `pale_limestone` (calcaire mauve pâle), corniches `calcite_ledge`, fonds `backgrounds/outremonde_lacs`
  (`tools/assetgen/environment/outremonde_lacs.py`, `tools/levelgen/outremonde_decors.py`).
* **Les boss des Lacs (neuf de plus)** : quatre champions — la Torpille noire (raie électrique, décharge qui paralyse,
  ruée qui laisse la foudre dans l'eau), le Crabe-Meule (pince qui broie et paralyse, ruée de côté, gravats de tuf), la
  Méduse-Cloche (filaments et pluie urticante qui empoisonnent, étreinte qui attire), le Brochet-Lame (morsure, dents de
  verre en éventail, traversées en piqué) — et cinq seigneurs des lieux : la Mère-Vase (vase qui empoisonne, marée de
  vase), le Tourbillonneur (aspiration, remous qui paralyse, écailles en spirale), l'Ammonite reine (tentacules qui
  ralentissent, roulade de coquille, encre), la Geysire (ébouillantage et colonnes qui brûlent) et le Silure aveugle
  (gueule qui empoisonne, saut hors de l'eau, vague de boue). Définis dans `tools/contentgen/outremonde_lacs_boss.py`,
  durcis comme les autres (`outremonde_boss_durs`) ; leurs arènes dans `tools/levelgen/outremonde_lacs_boss.py`
  (`SALLES`) : neuf grandes salles 2 × 2 de la région, un bassin profond de 8 cases pour les boss de l'eau (ils se battent
  dedans et au-dessus), un sol sec et une mare contre le mur du fond pour les autres, un treillis de corniches de
  calcite, les portes fermées pendant le combat ; les éclats de la salle y sont reposés (autant), les recoins livrés
  gardent leur place (2.249 : sur de la roche de calcaire, là où le sol de l'ancienne salle n'est plus, jusqu'au sol de
  l'arène s'il est à trois cases ou moins, sinon une case). À la victoire, un cœur de cristal caché (« coeur ») ou une ligne de cinq éclats cachée (« cle »)
  paraît près de l'entrée. Aucune règle nouvelle du moteur.
* **Onze créatures de plus** (`tools/contentgen/outremonde_lacs_faune.py`) : au sol le Vasard (crachat de vase qui
  ralentit, s'enfonce et ressort près de Nova), l'Écrevine (pinces levées : bouclier de face), la Grenouve (bonds, langue
  qui colle), la Limnette (deux plaques de tuf, crachat qui empoisonne), la Bouillonne (jets bouillants qui brûlent) ;
  dans l'eau et l'air l'Alevine (piqué, rage), la Médusette (par moments intouchable, aiguilles qui empoisonnent), la
  Lampriole (vole un pouvoir), l'Anguillette (étincelle qui paralyse), la Nacrelle (éventail de nacre, libère deux
  Alevines) et la Leurrine (déguisée en éclat). Elles prennent, dans les salles ordinaires, la place d'une créature déjà
  tirée de la même allure, sur les mêmes pieds (`nouvelles`) ; Tirecoques et Tufarques y gagnent aussi des places où
  leurs règles tiennent, et les abysses reçoivent des Plombelines de plus et des nageuses (`abysse`).

### La Cité des engrenages

Le bestiaire de la Cité est livré avant que la région ouvre : ses créatures sont dans les éditeurs (dossier
« Outremonde › Cité des engrenages »), pas encore dans le monde. Elles portent `"outremonde": "cite"`. Ce sont des
mécanismes de laiton, d'acier et d'émail qui battent chacun leur mesure : un temps vaut 0,4 s, et toute annonce dure
deux temps (quatre pour Le treizième coup). Leurs salles sont écrites (`tools/levelgen/outremonde_cite.py`, 39 salles et
l'antre) mais fermées (`OUVERTE = False`) ; `--ouvrir cite` les essaie. Simulation 52 : son entrée (la salle sous la
couture, où Nova sort du tuyau) est fermée par deux herses d'horloge (`power_gate` « time_slow »), du sol au plafond, de
part et d'autre du tuyau : une herse ne se lève que pendant un Ralenti temporel lancé à 12 cases d'elle au plus, et retombe
ensuite, jamais sur quelqu'un. Le Ralenti est au fond des Lacs du dessous : la Cité le demande vraiment.
Son gardien (et ceux du Ciel, du Cristal et du Cœur) a son cri (`roar_cite`, `roar_ciel`, `roar_cristal`,
`roar_coeur`, tools/assetgen/audio/sfx/outremonde.py) au lieu du rugissement de la campagne.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Rigodon | sol, patrouille | il remonte son ressort en quatre crans : entrer pendant le remontage et le tuer avant le quatrième |
| Ostinet | sol, lent | il frappe « toc, toc, toc » : frapper entre deux coups, pas pendant |
| Octrave | barrière fixe | sa perche tombe comme une barrière de péage : un saut par-dessus lui, vers lui, dès qu'il lève, puis frapper dans son dos |
| Pavane | sol, patrouille | son coup de pavé lance une onde à 120 px/s : un saut par mesure, sans cesser d'avancer |
| Sarabande | sol, berceau | elle va puis revient : sauter l'aller, ne pas frapper, sauter le retour, puis frapper |
| Syncope | vol bas | au tic elle vise ta place (un petit pas), au tac à côté (ne pas bouger) |
| Tocsine | vol | elle sonne l'alerte et réveille la rue : la prendre de loin (l'Onde), ou ne pas passer dans son œil |
| Quadrille | fixe | deux bras à plat, deux debout : entrer pendant la ligne debout |
| **L'Horloge sans aiguilles** | gardien (`horloge_sans_aiguilles`) | 110 points de vie, trois phases, sept attaques ; donne la forme Ressort |

Ses trois phases (seuils 100, 66 et 33 % de sa vie) :

1. **Le quart** : L'heure pile, Volée fêlée, Roue de compte, Saut de l'heure ;
2. **La demie** : les mêmes et Les petites heures (elle appelle un Ostinet, deux au plus) ;
3. **L'heure pleine** : L'heure pile, Volée fêlée, Saut de l'heure, Les petites heures, La minute volée, Le treizième
   coup, par enchaînements de deux.

| Attaque | Ce qu'elle fait | La réponse |
|---|---|---|
| L'heure pile | le marteau long tombe à deux temps du premier clic ; deux ondes à 150 px/s | un saut simple ; plus près que 56 px, reculer d'abord |
| Volée fêlée | quatre salves de trois timbres, là où était Nova et à 73 px de chaque côté | danser : un petit pas, un arrêt, un pas dans l'autre sens |
| Roue de compte | trois rangs de dents : droit, en biais, droit | sauter le premier, laisser passer le deuxième, sauter le troisième |
| Les petites heures | un Ostinet sort de son socle | reculer à 90–110 px et le tuer hors du marteau |
| Saut de l'heure | elle saute là où Nova sera ; deux ondes au choc | courir sous elle, vers elle |
| La minute volée | un creux de temps aspire Nova contre elle 2,4 s ; elle ne fait rien d'autre | courir à l'opposé |
| Le treizième coup | après deux clics et deux temps de silence, un gros éclat lent qui suit Nova | sauter quand il est à 30–50 px |

* Mêmes outils que pour les autres régions : `tools/contentgen/outremonde.py` écrit leurs définitions (`ostinet.json`
  avant `horloge_sans_aiguilles.json`, qui l'appelle), `tools/assetgen/characters/outremonde_<id>.py` les planches, avec
  le kit de la région `tools/assetgen/characters/om_kit_cite.py`. Les six tirs (`tintement`, `grelot_sourd`,
  `picot_tournant`, `timbre_fele`, `dent_de_compte`, `treizieme_coup`) sortent de
  `tools/assetgen/outremonde_projectiles_cite.py`, sur leur propre planche
  (`assets/animations/outremonde_projectiles_cite.json`).
* Les signes de la région : laiton, acier et émail ; un cœur double d'améthyste (#ea5cff) qui bat tic, tac, devient une
  barre claire pendant l'annonce et blanchit au coup, puis s'éteint à la mort ; une crête en peigne de lames violettes
  qui se dresse ; la lueur chaude d'un réverbère sur le bord arrière gauche. La mort : l'arrêt, puis la détente (le
  ressort se relâche, les pièces tombent).
* L'Horloge sans aiguilles se touche partie par partie (cœur = point faible ×2 ; verre, arche et socle ×1 ; marteaux et
  poids = blindage ×0,5) : `python3 tools/assetgen/hitparts.py --only horloge_sans_aiguilles --rig-labels` après tout
  changement de sa planche. Le ralenti temporel la ralentit aussi, sans jamais être nécessaire.
* Réglages liés : `attackRange` 150 fixe sa place d'arrêt (105 px), sur laquelle les réponses dos au mur sont
  calculées ; `count` 3 et `spread` 70 de la Volée fêlée font la danse. La copie de l'éditeur perd `projectileSpeed` du
  coup de pavé (Pavane, 120) et de L'heure pile (150) : la définition générée fait foi.
* À placer avec soin (les salles de `outremonde_cite.py` suivent ces règles) : un seul Rigodon par passage, 130 px libres
  devant lui ; Octrave à 8 tuiles au moins des murs ; Quadrille à 8 tuiles au moins d'une entrée ; Sarabande sur 20
  tuiles de sol plat, jamais deux dans une salle ; deux Ostinets au plus ; une Tocsine seulement avec deux ou trois bêtes
  de sol à moins de 8 tuiles, jamais endormies, et jamais avec une Sarabande.

#### La Cité à dix boss et vingt créatures (prête à ouvrir, toujours fermée)

Comme les autres régions, la Cité se prépare à 800 salles (`GRANDE = 760` : la bande sous sa grille, construite dès que la
région est tirée) et à dix boss : L'Horloge sans aiguilles, quatre champions et cinq seigneurs des lieux
(`tools/contentgen/outremonde_cite_boss.py`), chacun dans l'arène de son type de salle (`outremonde_salles.champion` et
`seigneur`, leur entrée « cite »), dans la première salle d'une case de son tronçon de la région où elle tient
(`outremonde_cite.BOSS` : les salles sont choisies dans l'arbre, jamais par leur place ; `OM_CITE_BOSS=1` dit pourquoi une
salle refuse). Sa bande reçoit un coffre toutes les 50 salles et sa clé avant lui (`progression_bande`) et une boutique de
Lumen (`om_marchand` « epicerie ») toutes les 100 salles, à côté d'une balise.

| Boss | Rôle | Ce qu'il fait |
|---|---|---|
| Le Beffroi | champion 1 | marche sur quatre pieds, coup de battant, volée de battants, glas (anneau), pluie de cloches |
| La Herse | champion 2 | tombe de tout son poids, pointes de vert-de-gris (poison), ruée, herses tombantes |
| Le Métronome | champion 3 | coup de balancier, balayage de palettes, saut de mesure, accélérando ; ralentit |
| Le Manège | champion 4 | coup de barre, roulade, ronde et volée de rivets rougis, plancher tournant |
| Le Balancier | seigneur 1 | frappe de presse, flans en éventail, presses, pluie de flans |
| Le Remontoir | seigneur 2 (vole) | tour de clé, détente (piqué), aspiration du ressort, spirale de dents |
| Le Lustre | seigneur 3 (vole) | griffes de bronze, pluie de pampilles, chute, nuage de vert-de-gris |
| Le Réverbère noir | seigneur 4 | coup de hampe, rayon de lanterne, flamme de gaz (brûlure), jets de gaz |
| L'Échappement | seigneur 5 | croc d'ancre, pas de l'ancre (il saute d'un cran à l'autre), palettes, cage |

Les douze créatures de plus (`tools/contentgen/outremonde_cite_faune.py`), placées par `peupler` :

| Créature | Déplacement | Sa règle |
|---|---|---|
| Gavotte | sol | sa cymbale arrête les coups de face (`frontShield`) : passer dans son dos |
| Bourrée | sol, bonds | retombe en une onde qui fige |
| Gigue | sol, rebonds | son ressort renvoie très haut qui lui saute dessus |
| Chaconne | sol, lourde | deux plaques d'émail devant, une poupe nue (`armorPlates`, dos faible) |
| Menuet | sol | frappé, sa mèche s'allume : il éclate au bout de 3 s avec ses voisins (`fuse`) ; deux au plus par salle |
| Passacaille | sol | blessée de moitié, elle s'emballe (`enrage`, clip `rage`) |
| Courante | vol | ses coups démontent un pouvoir 6 s (`stealPower`) |
| Canon | vol, par deux | reliés (`link`) : les abattre à quelques secondes d'écart |
| Soupir | vol | n'est que de l'air entre deux temps (`phase`) ; ses bouffées ralentissent |
| Croche | vol, piqué | abattue, lâche deux Soupirs (`deathSpawn`) |
| Tarentelle | vol | t'enroule vers son cœur (`pullAura`) ; une par salle |
| Fugue | vol | disparaît et reparaît plus loin (`teleport`) |

* Planches : `tools/assetgen/characters/outremonde_<id>.py`, avec le kit de la seconde vague
  `tools/assetgen/characters/om_kit_cite2.py` (classe `Machine` ; couleurs vert-de-gris et flamme de gaz ajoutées à
  `_style.md`). Tirs des boss : `tools/assetgen/outremonde_projectiles_cite_boss.py` (`battant_de_cloche`,
  `goutte_de_vert_de_gris`, `palette_d_acier`, `rivet_rougi`, `flan_de_laiton`, `pampille`, `flammeche_de_gaz`), sur leur
  propre planche, inscrite dans `kMoreProjectiles`.
* Parties de frappe des neuf boss : `python3 tools/assetgen/hitparts.py --only <id>` (profil silhouette).

### La Mer de nuages (2.236)

Les trois premières créatures de la sixième région, posées dans ses salles dès leur arrivée (`peupler_nuages` dans
`tools/levelgen/outremonde.py`, par des tirages à elles : rien d'autre ne bouge). Elles portent `"outremonde": "nuages"` et
sont dans les éditeurs (dossier « Outremonde › Mer de nuages »). Trois à dix par salle selon sa taille : le Virebise et le
Tonnebond sur les nuages qui ne bougent pas, loin des passages, un par nuage et un seul Tonnebond par salle (une salle sur
deux) ; les Piqueciels dans le ciel au-dessus.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Virebise | sol, garde ses distances | son croissant de bise (`boomerang`) va jusqu'à sa portée puis revient vers lui : sauter à l'aller, et encore au retour |
| Piqueciel | vol, réaction `above` | il se tient au-dessus de Nova, à sa distance préférée, et pique tout droit sur elle trois fois de suite : un pas de côté à chaque piqué, puis le frapper quand il remonte |
| Tonnebond | sol, lourd | il bondit sur Nova ; à l'atterrissage (`quake`), le sol de toute la salle tremble : qui est au sol, même loin, est blessé et paralysé 1,5 s (`stun`) ; en l'air, rien |

La paralysie (`stun`, 0 à 5 s, attaque de n'importe quelle créature) ignore les entrées de la joueuse le temps qu'elle dure,
sans jamais être raccourcie par un coup plus faible ; elle passe dans la simulation (`Player::Motion::stunTimer`), pour les
replays, la coopération et le bot de raid. Le HUD l'affiche (« Paralysée 2 s ») comme la malédiction. La « salle » de l'onde
est celle de l'impact dans le monde de l'Outremonde (`Partie::salleOu`) ; ailleurs, l'arène du combat ou 640 px de chaque côté.

**Le poison et la brûlure** (simulation 57, « des boss plus durs », `game/gameplay/Afflictions.h`) : deux effets de plus
qu'une attaque déclare dans sa fiche, à côté de `slow` et `stun`. Le **poison** (`poison`, 0 à 12 s) coûte un cœur toutes les
2 s, jamais le dernier, et pendant ce temps une fiole de soin ne soigne que la moitié (`Player::vialHeal` : le demi-cœur
passe à la fiole suivante ; la grande fiole, la moitié des cœurs qui manquent) : il punit le soin. La **brûlure** (`burn`,
0 à 6 s) coûte un cœur toutes les 0,75 s et peut tuer ; l'eau (nager, plonger) l'éteint aussitôt, rien ne s'enflamme dans
l'eau. Ni l'armure, ni le bouclier, ni le clignotement d'après un coup ne les arrêtent. Depuis la même version, la
paralysie et ces deux effets passent par toutes les attaques et leurs tirs (avant : la paralysie d'un `slam` seulement).
L'écran les montre d'un coup d'œil : une rangée d'icônes animées sous les cœurs, avec les secondes qui restent
(`ui/afflictions.png`, `tools/assetgen/environment/ui_afflictions.py`, ×4 avec `--scale 4 --out DIR`), Nova teintée (vert,
orange, bleu, jaune), un son (`poison_hit`, `poison_tick`, `burn_hit`, `burn_tick`, `burn_out` :
`tools/assetgen/audio/sfx/afflictions.py`), et une ligne « Poison et brûlure » dans « Ce qui vous touche ».

* Mêmes outils que pour les autres régions : `tools/contentgen/outremonde.py` (`nuages()`), les planches
  `tools/assetgen/characters/outremonde_{virebise,piqueciel,tonnebond}.py`, le croissant `bise` sur sa propre planche
  (`tools/assetgen/outremonde_projectiles_nuages.py`).

### Des boss plus durs (simulation 57)

Les gardiens et les champions de L'Outremonde (tous ceux de `boss` avec une région, 25) se battaient à l'épée simple,
de près, en buvant des fioles. `tools/contentgen/outremonde_boss_durs.py` reprend chaque fiche juste avant son écriture
(`durcir(d)`, appelé par `tools/contentgen/outremonde.py` ; les trois champions des Racines sans générateur, `deracine`,
`eperviere`, `haute_voile`, depuis leur fiche gardée dans `tools/contentgen/outremonde_boss_base/`) :

* des coups plus forts : +1 cœur à chaque attaque et au contact, +1 encore de près à partir de la Cité ;
* des effets néfastes par région (`EFFETS`) : celui « de près » sur toutes ses attaques au corps à corps, celui « de loin »
  sur son tir le plus fort ; au moins trois attaques à effet chez chacun. Le poison des Racines, du Cœur, des Jardins et
  des Galeries punit les fioles (elles soignent moitié moins) ;
* plus de corps à corps : plus rapide (× 1,35), il poursuit Nova de plus près, ses attaques de près reviennent plus vite
  (recharge × 0,65) et plus souvent (poids × 2) ; les volants planent au-dessus d'elle pour piquer, ou la poursuivent ;
* les réserves de fioles comptées : plus de points de vie (× 1,45 aux Racines, × 1,9 aux Galeries), une dernière phase
  plus rapide, la rage à 60 s ;
* chaque attaque reste annoncée (× 0,9, jamais sous 0,55 s, 0,7 s pour la Mer de nuages).

Mesuré par le robot à l'épée simple de `tests/test_boss_bench.cpp` (`COSMIC_BOSS_BENCH=1 cosmic_tests "boss bench"` : il
n'esquive pas, ses cœurs remplis à chaque pas, on compte les coups et les cœurs perdus) : il gagne toujours, mais perd
2,8 fois plus de cœurs (530 → 1 467), prend 1,9 fois plus de coups (334 → 642) et se bat 1,55 fois plus longtemps.

| Boss | Durée avant → après (s) | Coups | Cœurs perdus |
|---|---|---|---|
| Haute-Voile | 20,6 → 30,1 | 5 → 16 | 5 → 24 |
| L'Amiral fantôme | 68,6 → 99,1 | 35 → 52 | 69 → 154 |
| L'Aïeule-Racine | 20,1 → 28,4 | 12 → 17 | 24 → 51 |
| L'Horloge sans aiguilles | 34,1 → 53,8 | 11 → 18 | 14 → 44 |
| L'Éclairaie | 40,8 → 67,3 | 11 → 20 | 11 → 40 |
| L'Écorcé | 11,8 → 16,8 | 2 → 7 | 2 → 10 |
| L'Épervière | 20,9 → 28,9 | 5 → 12 | 5 → 18 |
| La Fileuse d'orbites | 48,4 → 92,4 | 18 → 36 | 24 → 88 |
| La Mère-Brume | 70,3 → 90,6 | 13 → 13 | 13 → 20 |
| La Reine des sables | 49,3 → 76,1 | 24 → 38 | 39 → 96 |
| La Roncière | 20,8 → 29,4 | 4 → 18 | 5 → 27 |
| Le Berger des lunes | 57,1 → 66,3 | 28 → 32 | 46 → 77 |
| Le Coprin | 21,3 → 31,1 | 9 → 23 | 9 → 36 |
| Le Cœur lui-même | 65,7 → 116,7 | 10 → 15 | 10 → 30 |
| Le Déraciné | 21,4 → 29,9 | 7 → 22 | 14 → 42 |
| Le Fileciel | 40,8 → 66,9 | 6 → 9 | 6 → 16 |
| Le Fondeur | 34,1 → 48,2 | 10 → 14 | 14 → 34 |
| Le Grand Gui | 21,4 → 28,8 | 4 → 12 | 4 → 16 |
| Le Jardinier renversé | 63,7 → 104,6 | 17 → 66 | 25 → 120 |
| Le Lucane | 22,1 → 32,6 | 6 → 27 | 11 → 50 |
| Le Léviathan pâle | 33,8 → 57,6 | 11 → 17 | 18 → 46 |
| Le Pleure-Sève | 17,8 → 25,1 | 5 → 11 | 5 → 18 |
| Le Prisme | 37,1 → 64,6 | 21 → 36 | 41 → 107 |
| Le Tisseur de poussière | 56,5 → 103,0 | 34 → 61 | 67 → 179 |
| Le Ver des conduits | 43,4 → 67,6 | 26 → 50 | 49 → 124 |

Depuis, le Fileciel garde sa vitesse (× 1) : plus rapide, pris dans son fil, il glissait hors de sa fenêtre d'exposition
(`tests/test_nuages_boss.cpp`) ; ses chiffres ci-dessus sont ceux d'avant ce réglage.

#### Des boss plus durs : la campagne

Les gardiens des sept planètes, les dragons de Drakonys, l'Astrarque, les giga-boss (les Confins, Singularis, le
Tricéphale) et les échos des deux Arènes des Échos (Noyau stellaire, Drakonys) : 49 fiches, reprises par
`tools/contentgen/campagne_boss_durs.py` depuis leur fiche d'avant, gardée dans `tools/contentgen/campagne_boss_base/`
(`--garder ID` la rafraîchit après un changement de son générateur ; le script se relance sans rien changer). Les raids
(Astérion, l'Horloger) ne sont pas touchés, sauf que les zones de l'Horloger reprennent ces gardiens et ces échos
endormis : ils y frappent plus fort aussi (les tests des raids passent).

* Un effet par planète (`BOSS`) : le poison à Sylvanox, le ralentissement et la paralysie à Glacior, la brûlure à
  Pyralis, la paralysie et le ralentissement à Aethra ; un par dragon à Drakonys (braise, givre, orage, ronce, abysse) ;
  au Noyau et aux Confins, celui de chaque boss. L'effet « de près » sur ses attaques au corps à corps, celui « de loin »
  sur son tir le plus fort, comme dans L'Outremonde.
* Trois sortes (`PROFILS`) :
  * gardiens, dragons, Astrarque : PV × 1,35 à × 1,5 selon la planète, +1 cœur par coup (3 au plus), plus vite (× 1,35),
    plus près de Nova, attaques de près plus fréquentes, rage à 60 s au plus tard ;
  * giga-boss : PV × 1,25, +1 cœur par coup (3 au plus) ; leur vitesse, leur rage et leur chorégraphie (distances,
    annonces, rythme) restent les leurs, réglées au pas près (les presses du Titan, ses phases) ;
  * échos : une seule vie et aucun soin d'un écho à l'autre, donc PV × 1,2, un peu plus vite (× 1,2), plus de corps à
    corps et les effets de leur planète, sans coup plus fort ; jamais plus d'étoiles que leur original.
* Chaque attaque reste annoncée (× 0,9, jamais sous 0,55 s ; inchangée pour les giga-boss).
* Le premier gardien du jeu (Thornwarden, sylvanox_01) et son écho restent tels quels : son TAS de référence et les
  replays des tests le jouent ; c'est aussi la première rencontre.

Les empreintes des niveaux comprennent leurs boss (`fingerprintRankedLevel`) : les 24 niveaux de ces boss ont une
nouvelle empreinte, leurs classements repartent (les anciens gardés sous la leur), comme pour les arènes de 2.135 ;
les replays d'avant de ces niveaux ne se rejouent plus à l'identique. Aucune règle ne change : ni `kSimulationVersion`,
ni `kRankingGeneration`. Les notes des niveaux (`data/levels/ratings.json`, `--rate-levels`) montent avec leurs boss.

Mesuré au même banc (`COSMIC_BOSS_BENCH=campagne cosmic_tests "boss bench"`, l'arène nue, 420 s au plus) :

* gardiens, dragons et Astrarque (21) : cœurs perdus 1 445 → 3 334 (× 2,31), coups 808 → 1 227 ;
* giga-boss (8) : cœurs perdus 2 993 → 4 884 (× 1,63), coups 1 530 → 1 696 ;
* échos (20) : cœurs perdus 1 343 → 1 601 (× 1,19), coups 761 → 919.

« NON » : le robot à l'épée simple ne l'a pas vaincu en 420 s. Cinq giga-boss ne l'étaient déjà pas avant (leurs
mécaniques demandent plus que l'épée simple) ; Mycélia, qui lui prenait 273 s, ne l'est plus : le robot n'esquive pas
et ses coups de près paralysent.

| Boss | Sorte | Effets (de près / de loin) | Durée avant → après (s) | Coups | Cœurs perdus |
|---|---|---|---|---|---|
| Abyssale | gardien | ralentissement / poison | 86,6 → 128,4 | 51 → 77 | 102 → 227 |
| Archonte des Catacombes | gardien | poison / poison | 51,4 → 69,6 | 30 → 44 | 60 → 126 |
| Astrarque | gardien | brûlure / paralysie | 110,1 → 162,9 | 64 → 104 | 128 → 294 |
| Aurorax | gardien | paralysie / ralentissement | 68,1 → 99,1 | 31 → 47 | 61 → 137 |
| Braisard | gardien | brûlure / brûlure | 83,6 → 124,4 | 49 → 78 | 98 → 220 |
| Cryowyrm | gardien | ralentissement / paralysie | 28,1 → 39,3 | 17 → 23 | 19 → 49 |
| Cœur du Creuset | gardien | brûlure / brûlure | 63,1 → 90,1 | 37 → 61 | 74 → 165 |
| Forgeron Primordial | gardien | brûlure / brûlure | 30,1 → 41,8 | 18 → 34 | 21 → 64 |
| Fulgor | gardien | paralysie / paralysie | 53,8 → 79,6 | 32 → 47 | 64 → 141 |
| Givrelle | gardien | ralentissement / ralentissement | 85,3 → 127,8 | 23 → 38 | 33 → 94 |
| Glaciarque | gardien | ralentissement / paralysie | 51,6 → 73,6 | 29 → 42 | 36 → 92 |
| Hydre de Givre | gardien | ralentissement / paralysie | 52,6 → 66,3 | 31 → 39 | 31 → 78 |
| Ignivore | gardien | brûlure / brûlure | 25,6 → 37,6 | 15 → 29 | 18 → 55 |
| Kraken | giga-boss | ralentissement / poison | 271,1 → 334,2 | 159 → 198 | 318 → 589 |
| Liche | giga-boss | poison / ralentissement | 420,0 (NON) → 420,0 (NON) | 226 → 224 | 432 → 650 |
| Magmaroth | gardien | brûlure / brûlure | 41,8 → 54,4 | 25 → 32 | 26 → 65 |
| Monolithe | giga-boss | paralysie / ralentissement | 420,0 (NON) → 420,0 (NON) | 244 → 236 | 488 → 708 |
| Mycélia | gardien | paralysie / ralentissement | 272,9 → 420,0 (NON) | 172 → 265 | 344 → 795 |
| Nyxara | gardien | paralysie / ralentissement | 51,9 → 73,9 | 31 → 43 | 62 → 129 |
| Phénix | giga-boss | brûlure / brûlure | 420,0 (NON) → 420,0 (NON) | 96 → 161 | 145 → 306 |
| Pyrogyre | gardien | paralysie / ralentissement | 62,9 → 85,8 | 37 → 50 | 73 → 150 |
| Pyrrhax | giga-boss | brûlure / brûlure | 420,0 (NON) → 420,0 (NON) | 245 → 245 | 490 → 735 |
| Reine Sporale | gardien | poison / poison | 38,8 → 52,1 | 23 → 31 | 23 → 62 |
| Ronceroi | gardien | poison / poison | 89,3 → 132,4 | 52 → 77 | 104 → 231 |
| Sentinelle Prime | gardien | poison / poison | 29,1 → 39,1 | 17 → 33 | 20 → 61 |
| Singularis | giga-boss | ralentissement / paralysie | 264,4 → 324,4 | 155 → 190 | 310 → 570 |
| Titan Mécanique | giga-boss | paralysie / paralysie | 420,0 (NON) → 420,0 (NON) | 245 → 244 | 490 → 732 |
| Tricéphale | giga-boss | brûlure / poison | 273,1 → 338,7 | 160 → 198 | 320 → 594 |
| Wyrm Hurlante | gardien | ralentissement / paralysie | 40,8 → 56,8 | 24 → 33 | 48 → 99 |
| Écho : Abyssale | écho | ralentissement / poison | 86,6 → 103,1 | 51 → 62 | 102 → 122 |
| Écho : Archonte des Catacombes | écho | poison / poison | 52,6 → 62,1 | 31 → 45 | 62 → 81 |
| Écho : Aurorax | écho | paralysie / ralentissement | 68,1 → 81,3 | 32 → 37 | 63 → 73 |
| Écho : Braisard | écho | brûlure / brûlure | 83,6 → 99,9 | 49 → 58 | 98 → 116 |
| Écho : Cryowyrm | écho | ralentissement / paralysie | 27,4 → 36,8 | 16 → 22 | 17 → 27 |
| Écho : Cœur du Creuset | écho | brûlure / brûlure | 65,6 → 75,3 | 38 → 53 | 76 → 97 |
| Écho : Forgeron Primordial | écho | brûlure / brûlure | 30,1 → 35,3 | 18 → 27 | 19 → 30 |
| Écho : Fulgor | écho | paralysie / paralysie | 53,6 → 62,8 | 32 → 37 | 64 → 74 |
| Écho : Givrelle | écho | ralentissement / ralentissement | 85,3 → 101,4 | 24 → 30 | 36 → 47 |
| Écho : Glaciarque | écho | ralentissement / paralysie | 53,3 → 60,6 | 31 → 35 | 35 → 41 |
| Écho : Hydre de Givre | écho | ralentissement / paralysie | 52,1 → 59,9 | 31 → 35 | 31 → 35 |
| Écho : Ignivore | écho | brûlure / brûlure | 26,3 → 31,4 | 16 → 26 | 18 → 30 |
| Écho : Magmaroth | écho | brûlure / brûlure | 38,4 → 45,9 | 23 → 27 | 25 → 27 |
| Écho : Mycélia | écho | paralysie / ralentissement | 296,4 → 330,3 | 187 → 208 | 374 → 416 |
| Écho : Nyxara | écho | paralysie / ralentissement | 50,8 → 61,4 | 30 → 36 | 60 → 72 |
| Écho : Pyrogyre | écho | paralysie / ralentissement | 57,8 → 68,1 | 34 → 40 | 68 → 80 |
| Écho : Reine Sporale | écho | poison / poison | 41,6 → 43,9 | 25 → 26 | 25 → 26 |
| Écho : Ronceroi | écho | poison / poison | 89,3 → 106,4 | 52 → 62 | 104 → 124 |
| Écho : Sentinelle Prime | écho | poison / poison | 29,4 → 35,1 | 18 → 25 | 20 → 27 |
| Écho : Wyrm Hurlante | écho | ralentissement / paralysie | 39,4 → 49,6 | 23 → 28 | 46 → 56 |

### Des créatures plus vives (les régions ouvertes)

Le joueur : « beaucoup d'entités sont nulles et leurs projectiles ne vont pas assez vite ». Nova court à 150 px/s : un tir
plus lent, ou qui vise où elle était, s'évite en marchant ; un mordeur à 25-80 px/s, elle le sème au pas.
`tools/contentgen/outremonde_creatures_vives.py` reprend, après la passe de `outremonde_durcir.py`, les créatures
ordinaires des régions dont le bestiaire est posé dans le monde (les Racines, les Conduits, les Sables, la Forge, les Lacs,
la Mer de nuages : 75 fiches changent). Fiches seulement : `lead` et `bursts` existent déjà, aucune règle ni version de
simulation ne change.

* Des tirs plus rapides : les tirs droits (projectile, éventail, spirale) et les lobs jamais sous 240 px/s (× 1,35 et
  × 1,25 sinon), les pluies et les éruptions × 1,2, les ondes au sol jamais sous 200 ; un tir qui suit Nova passe à
  140 px/s (95 à 125 avant) : toujours plus lent qu'elle à la course, mais plus en marchant.
* Ils visent où elle sera : les tirs droits 0,85, les lobs 1 (le moteur prédit le temps d'un tir droit, distance ÷ vitesse,
  à peu près le vol d'un lob à 240 px/s) ; les pluies et les éruptions gardent leur visée (leurs impacts se répandent
  autour d'elle).
* Une cadence plus vive : les attaques de loin reviennent plus vite (× 0,8, jamais sous 0,9 s) ; un tir seul part en deux
  salves visées (`bursts` 2, 0,35 s).
* Les mordeurs qui ne faisaient que mordre gagnent un « Bond » qui retombe où elle sera, avec ses deux ondes, rare (4 s,
  poids 0,5) : la morsure reste leur coup. Pas pour une morsure qui empoisonne (l'ortille : c'est sa menace), ni pour les
  pièges, les plantes immobiles, la virevolte, la cupule et le tuteur.
* Chaque attaque reste annoncée : `telegraph` ne change pas.

Les tirs (droits et lobs, 42) : vitesse médiane 187 → 243 px/s, le plus lent 74 → 140, sous la course de Nova 14 → 6 (les
six tirs qui la suivent, exprès), visés en avant 0 → 34.

Mesuré par `tests/test_creature_bench.cpp` (`COSMIC_CREATURE_BENCH=1 cosmic_tests "creature bench"`) : Nova ne fait que
courir, sans jamais frapper, dans l'arène nue, en trois styles de 40 s (aller-retour à pleine course entre 120 et 380 px de
la créature, entre 140 et 600 px, à la marche entre 100 et 300 px), un saut toutes les 1,5 s ; on compte les coups reçus
et les cœurs perdus. « Inoffensives » : aucune ne lui a pris un cœur. Les créatures de courte portée (les étincelles du
tenaillon, la vapeur du lichevent) restent sans prise sur qui reste à distance : c'est leur rôle.

| Région | Créatures | Coups reçus avant → après | Cœurs perdus | Inoffensives |
|---|---|---|---|---|
| Les Racines | 50 | 775 → 872 | 781 → 877 | 9 → 8 |
| Les Conduits | 8 | 68 → 83 | 68 → 83 | 1 → 1 |
| Les Sables | 8 | 72 → 100 | 76 → 115 | 1 → 0 |
| La Forge | 8 | 81 → 112 | 104 → 189 | 2 → 1 |
| Les Lacs | 8 | 105 → 125 | 128 → 149 | 2 → 2 |
| La Mer de nuages | 11 | 170 → 178 | 205 → 224 | 1 → 1 |
| **Toutes** | 93 | 1271 → 1470 | 1362 → 1637 | 16 → 13 |

### La Mer de nuages, suite : cinq créatures du ciel

Cinq créatures de plus pour la sixième région (`nuages_ciel()` dans `tools/contentgen/outremonde.py`), toutes à la règle
du joueur : les salles n'ont pas de sol, le bas de chacune est le trou noir. Quatre volent ; la cinquième, le Givron, ne vit
que sur un nuage (`stationary`, `knockbackResist` 1 : rien ne la pousse dans le vide). Leurs règles sont déjà dans le
moteur (aucune version de la simulation ne change), mais aucune créature de l'Outremonde ne les portait, et chacune vise
le vide.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Zébrelle | vol, garde ses distances | une colonne marquée sur Nova (là où elle va, `lead` 0,5), puis 0,7 s plus tard la foudre la traverse du haut de la salle jusqu'au trou noir (`sunbeam`, une colonne) : changer de place, souvent de nuage |
| Alourdine | vol, lente | un cercle de signes violets se referme autour de Nova en 1,2 s (`hex`) ; restée dedans, elle saute 0,7 fois moins haut pendant 4 s : le saut vers le nuage suivant manque. Le cercle ne la suit pas |
| Jumeclair | vol, par deux | deux boules liées par un fil d'éclair qui blesse et rejette (`link`, `beamDamage` 1) ; de part et d'autre d'un vide, il barre le saut. L'une abattue, l'autre la relève en 4 s : abattre les deux à la suite |
| Crèvenue | vol, garde ses distances | trois marques de grêle sur le nuage où se tient Nova, jamais au-dessus du vide (`glyph`) : armées après 0,5 s, une marque crève quand elle y pose le pied, toutes au bout de 2,5 s. Il faut changer de nuage |
| Givron | sol, immobile sur son nuage | son haleine gèle pour 4,5 s tous les nuages autour de lui et au-dessus (`frost_floor`, adhérence 0,15) : on y glisse jusqu'au bord, et le bord mène au trou noir |

* Les planches : `tools/assetgen/characters/outremonde_{zebrelle,alourdine,jumeclair,crevenue,givron}.py` (kit
  `om_kit_nuages`) ; aucune n'a de tir à dessiner (le jeu dessine la colonne, le cercle, le fil, les marques et le givre).
* Le placement : `peupler_ciel` (appelé par `peupler_nuages`, `tools/levelgen/outremonde.py`), par des tirages à lui :
  ce que les salles tenaient déjà ne bouge pas, et chaque créature a un id à elle (`<salle>_ciel_<n>`), aucun autre numéro du
  monde ne bouge. Une à trois de plus par salle selon sa taille (les salles à balise n'en ont pas) : une salle sur trois, un
  Givron sur un nuage resté libre ; une salle sur trois, une paire de Jumeclairs au-dessus des deux bords du vide entre deux
  nuages voisins (6 à 12 cases), 5 cases au-dessus du plus haut ; le reste dans le ciel, Zébrelle, Alourdine ou Crèvenue, loin
  des Piqueciels. À la première génération : 38 créatures (11 Zébrelles, 9 Crèvenues, 7 Alourdines, 4 paires de Jumeclairs,
  3 Givrons).

### La Mer de nuages, 1er janvier : six seigneurs du ciel, douze créatures, trois astres

Toutes volent : les salles des Nuages n'ont pas de sol, sous les nuages le trou noir.

* **Six seigneurs du ciel** (`tools/contentgen/outremonde_nuages_seigneurs.py`), des champions à trois phases, durcis comme
  les autres (`outremonde_boss_durs`) : La Cyclonelle (martinet des tornades : bec, lames de vent, tourbillon qui aspire, double
  piqué), Le Grêleur (nuage de grêle : poings qui paralysent, averse, grêlons, haleine qui gèle les nuages, chute de glace),
  L'Embrasée (grue du couchant : serres et piqué qui brûlent, plumes de feu, couronne de flammes, boules de couchant), Le Tonnant
  (taureau d'orage : cornes qui paralysent, ruée, onde de tonnerre, colonnes d'éclairs), La Nocturle (chouette d'éclipse :
  serres et pas d'éclipse qui empoisonnent, plumes chercheuses, doubles, cercle qui alourdit les sauts), Le Serpentarc (serpent
  d'arc-en-ciel : morsure qui empoisonne, rayon qui brûle, prisme, coup de queue). Chacun vient souvent au corps à corps (3 de
  dégâts et un effet), et ses tirs vont de 280 à 340 px/s.
* **Leurs salles** (`SEIGNEURS`, `seigneur()` dans `tools/levelgen/outremonde_nuages_boss.py`) : six salles ordinaires de deux
  cases sur deux, sans point de passage (r4_54, r-3_159, r6_175, r-5_198, r3_211, r7_220), rien d'autre n'y change. Le seigneur
  dort dans le ciel au plus loin de l'entrée ; la zone de combat couvre la salle, sans porte (la caméra suit Nova de nuage en
  nuage) ; tombé, il montre un cœur de cristal caché sur un nuage immobile (« spawn », rejoué au chargement pour un seigneur
  déjà battu), et un message.
* **Douze créatures** (`tools/contentgen/outremonde_nuages_faune.py`) : Brisaile, Grêlinette, Orageon, Flammèche, Volétine,
  Ombrelune, Bulleciel, Arcelet, Tournevent, Plumeau, Nimbule, Comételle ; chacune à partir de sa distance à l'entrée de la
  région (`FAUNE_DES`, `tools/levelgen/outremonde_nuages_faune.py`), une à trois par salle ordinaire, par des tirages à elles.
  Les deux rares d'avant sont plus présentes : sept salles sur dix un Givron de plus, trois sur cinq une paire de Jumeclairs.
* **Trois astres** (`tools/levelgen/outremonde_nuages_astres.py`), au plus un par salle, à côté du chemin : une mini-planète au-dessus
  d'un nuage (le bas de son champ à 4 à 6 cases, sa ceinture d'éclats), deux ancres de grappin au-dessus du vide entre deux
  nuages (des éclats sous elles), ou un pont renversé (une dalle de banc de nuage à 8 à 10 cases au-dessus d'un nuage, une zone de
  gravité inversée sous elle, son bas à 4 cases du nuage ; des éclats sous la dalle). Rien n'est posé sur un passage ni sur un
  objet, ni sur la place d'un recoin ou d'un mécanisme livré.
* Planches : `tools/assetgen/characters/outremonde_<id>.py` (kit `om_kit_nuages_vol`, sur `om_kit_nuages`) ; `--scale 4 --out
  DOSSIER` fait la version ×4. Tests : `tests/test_nuages_seigneurs.cpp`, `tests/test_nuages_astres.cpp`.

### Les Jardins à l'envers (bestiaire)

Le bestiaire de la huitième région est livré avant ses salles, comme ceux des Conduits et de la Forge : ses créatures sont
dans les éditeurs (dossier « Outremonde › Jardins à l'envers »), pas encore dans le monde. Elles portent
`"outremonde": "jardins"`. Un jardin qui a poussé du plafond, où la pluie remonte ; les créatures pendues au plafond volent
sur place (`flying`, `stationary`). Leurs règles sont déjà toutes dans le moteur (aucune version de la simulation ne change).

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Bruinelle | sol, garde ses distances | ses trois gouttes partent à l'horizontale puis remontent (gravité négative) : de loin elles passent au-dessus de Nova ; de près, ne pas sauter ; au plafond, elles viennent la chercher |
| Ressorelle | sol, sautille | sa corolle est un ressort (`bouncyTop`, élan 640) : lui sauter sur la tête relance Nova très haut ; mieux vaut la garder en vie |
| Fauchette | pendue au plafond | une lame de pétales traverse la salle (`sweep`) : basse, sauter ; haute, rester au sol |
| Limaçonne | sol, lente | elle roule dans sa coquille en rebondissant sur les murs (`shell`), blindée pendant le roulement, sonnée et fragile ensuite |
| Pollinaire | vol, garde ses distances | deux cercles de pollen suivent Nova puis se figent ; une graine tombe sur chacun (`missile`) : bouger |
| Pendeloque | pendue au plafond | ses graines lourdes tombent et prennent racine en mines (`mine`) : ne pas marcher sur les pousses |
| Treillade | treillage fixe | deux murs de treillage autour de Nova, des pétales tombent entre eux (`cage`) : sortir avant qu'ils se ferment |
| Courtilière | sol, patrouille | une bosse court sous le sol jusqu'à Nova, puis une racine jaillit (`tracker`) : changer de place |
| **Le Jardinier renversé** | gardien (`jardinier_renverse`), vol | 84 points de vie, trois phases, sept attaques ; jamais un giga-boss |

Le Jardinier renversé pend du plafond par les racines de ses bottes, tête en bas, arrosoir dans une main (il verse vers le
haut), cisaille dans l'autre. Ses phases (seuils 100, 66 et 33 %) : **Le potager suspendu** (Coup de sécateur, Arrosoir
renversé, Graines minées), **L'arène bascule** (Coup de sécateur, Arrosoir renversé, Semis, Treillage) et **La grande
taille** (toutes, par deux). « L'arène bascule » : la salle de son antre pose une zone de gravité inversée que l'événement
`bossPhase` (phase 2) allume ; Nova se bat alors au plafond, sous la pluie qui monte. À bout de vie, l'Averse montante
(`finalAttacks`) : neuf gouttes à l'horizontale qui remontent d'un coup. Le Semis fait pousser deux Bruinelles (trois au plus).

* Outils : `tools/contentgen/outremonde.py` (`jardins()`, `jardinier_renverse()`), les planches
  `tools/assetgen/characters/outremonde_<id>.py` (kit `om_kit_jardins` : une tige au sommet de chaque créature, une goutte
  de rosée qui monte au-dessus d'elle, un cœur orchidée), les tirs `goutte_montante`, `petale` et `graine_lourde` sur leur
  planche (`tools/assetgen/outremonde_projectiles_jardins.py`). Pas de parties de coup pour le gardien.
* À placer avec soin, le jour où la région a ses salles : `bruinelle.json` avant `jardinier_renverse.json` (qui l'invoque) ;
  la Fauchette et la Pendeloque sous un plafond plein, le haut de leur boîte contre lui ; la Ressorelle là où son rebond
  mène quelque part ; la Limaçonne entre deux murs à 200 px au moins l'un de l'autre.
* ×4 des planches : `python3 tools/assetgen/characters/outremonde_sheets.py --scale 4 --out DOSSIER bruinelle ressorelle
  fauchette limaconne pollinaire pendeloque treillade courtiliere jardinier_renverse` et
  `python3 tools/assetgen/outremonde_projectiles_jardins.py --scale 4 --out DOSSIER` (hors du dépôt).

### Le Ciel des épaves (bestiaire)

Le bestiaire de la région facultative des hauteurs est livré avant ses salles, comme ceux des Conduits, des Sables et de la
Forge : ses créatures sont dans les éditeurs (dossier « Outremonde › Ciel des épaves ») et dans l'onglet Bestiaire de la
pause (ombres d'une région à venir), pas encore dans le monde. Elles portent `"outremonde": "ciel"`. Ce sont les restes d'une
flotte coulée dans le ciel : des épaves suspendues dans le vent, leur équipage de fantômes et ce qui traînait sur leurs ponts.
Nova y arrive avec l'Hélicoptère et n'y trouve aucun pouvoir de combat neuf (`SANS_COMBAT_NEUF`) : tout s'y prend avec ce
qu'elle a déjà, et chaque créature vise le vide ou le vent.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Moussaillon | vol bas, poursuit | il disparaît et reparaît juste à côté de Nova (`powers.teleport`, clips `teleport_out` et `teleport_in`), puis frappe de son faubert : se retourner |
| Canonnet | canon fixe | il allume sa mèche, recule et lâche un boulet en cloche qui rebondit deux fois sur le pont (`bounces`) : sauter au-dessus du boulet qui roule |
| Ancrelle | sol, lourde | autour d'elle, le pont glisse vers elle (`pullAura` 70, rayon 96) ; elle retombe sur sa couronne (une onde au sol) : ne pas s'arrêter près d'un bord, sauter l'onde |
| Voilure | vol, garde ses distances | elle se creuse puis souffle une rafale qui repousse Nova 2 s (`gust`, 120) : sur un pont, c'est vers le vide ; s'abriter derrière un mât ou voler contre |
| Lanterneau | vol, garde ses distances | par moments il n'est plus tout à fait là (`phase` : les coups le traversent) ; son feu follet suit Nova lentement : frapper quand il revient |
| Vigie | nid de vigie fixe | sa longue-vue balaie le pont d'un rayon brûlant sur 70° (`laser`, `sweepDegrees`) : passer dessous ou sauter par-dessus |
| Poudrin | sol, garde ses distances | il lance un tonnelet qui se pose, compte 2 s et saute (`fuse`) : s'éloigner, ou le renvoyer d'un coup |
| Gaffeline | vol | elle jette son crochet et tire Nova vers elle 1,4 s (`vortex`), puis pique (`lunge`) : courir contre la traction, puis s'écarter de la ligne |
| **L'Amiral fantôme** | gardien (`amiral_fantome`), vole | 96 points de vie, trois phases, sept attaques ; jamais un giga-boss |

L'Amiral fantôme, le fantôme de l'amiral qui a perdu toute sa flotte dans le ciel, plane au-dessus des ponts. Ses trois
phases (seuils 100, 66 et 33 % de sa vie) :

1. **La revue des épaves** : Coup de sabre, Bordée, Ancre jetée, Vent arrière ;
2. **Tout l'équipage sur le pont** : Coup de sabre, Bordée, Vent arrière, Appel de l'équipage (deux Moussaillons, trois au
   plus), Mitraille ; il appelle son équipage en y entrant ;
3. **Le vaisseau amiral sombre** : les sept attaques, par enchaînements de deux.

| Attaque | Ce qu'elle fait | La réponse |
|---|---|---|
| Coup de sabre | il lève son sabre, puis l'abat devant lui | reculer dès l'annonce |
| Bordée | deux salves de trois boulets en éventail, droit vers où est Nova quand il crie « Feu ! » | bouger entre les deux salves |
| Ancre jetée | une ancre en cloche qui rebondit deux fois sur le pont | la sauter quand elle roule |
| Vent arrière | sa rafale repousse Nova 2,4 s vers le bord de l'épave (la Voilure, en grand) | s'abriter derrière un mât, ou voler contre |
| Appel de l'équipage | deux Moussaillons apparaissent (trois au plus) | les finir vite : ils reparaissent à côté de Nova |
| Mitraille | six balles tombent en file autour de Nova, l'une après l'autre, aucune sur elle (nombre pair) | ne pas bouger, ou courir devant la file |
| Boulets ramés | deux demi-boulets liés par une chaîne, qui ondulent en vol (`wave`) | lire l'onde et passer dans un creux |

* Mêmes outils que pour les autres régions : `tools/contentgen/outremonde.py` (`ciel()`, `amiral_fantome()`), les planches
  `tools/assetgen/characters/outremonde_{moussaillon,canonnet,ancrelle,voilure,lanterneau,vigie,poudrin,gaffeline,amiral_fantome}.py`
  (kit `om_kit_ciel` : le bois délavé des épaves, le laiton rouillé, la toile, le fer et la lueur verte des fantômes), les sept
  tirs sur leur propre planche (`tools/assetgen/outremonde_projectiles_ciel.py`, `assets/animations/outremonde_projectiles_ciel.json`).
* Les signes de la région, sur chaque créature : un morceau de navire (planche, voile, cordage, ferrure), la lueur verte qui
  vient de l'intérieur, et le cœur, un petit feu follet (#5ff0d8) dans une cage de bois ou de laiton, qui gonfle puis blanchit
  pendant toute annonce et s'éteint à la mort.
* L'Amiral fantôme se touche partie par partie, régions de son dessin au repos (profil « regions », `hitparts.py --only
  amiral_fantome`) : son cœur-lanterne au milieu de la poitrine (point faible × 2), son bicorne (× 1), son habit sous la
  ceinture (blindage × 0,5), le reste de son corps (× 1).
* Aucune règle de simulation ne change : toutes ces mécaniques sont déjà dans le moteur.
* À placer avec soin, le jour où la région a ses salles : `moussaillon.json` s'écrit avant `amiral_fantome.json` (qui
  l'appelle) ; l'Ancrelle à 96 px au moins de toute cloison mince (son aura traverse les murs) et jamais au bord d'un pont
  sans un appui derrière Nova ; la Vigie avec 34 px de plafond libre au-dessus de son nid ; le Canonnet sur un pont d'au moins
  10 cases (ses boulets roulent) ; la Voilure jamais seule au-dessus d'un vide sans un mât ou une cloison où s'abriter ; dans
  l'arène de l'Amiral, des mâts ou des cloisons pour tenir contre son Vent arrière.

**Ses salles** (`tools/levelgen/outremonde_ciel.py`, `OUVERTE = False`) : 40 salles sur six rangées dès la rangée 107
(fichier `data/outremonde/ciel.json`), sous l'Archipel, et l'antre « amiraute » (lettre M de la grille). Cinq genres
alternent d'une salle à sa voisine : le pont (coques suspendues, une colonne d'air au-dessus du grand vide : planer),
les rafales (courants qui poussent), les haubans (un mât, son nid de pie, une tyrolienne pour redescendre), la bordée
(des canons qui tirent vers le haut) et le gréement (planches qui s'effritent, planches qui battent). Au milieu du
chemin, la tablette de la Balise de rappel et sa leçon : une cabine fermée, un levier en hauteur qui l'ouvre 5 s. Trois
coffres hors du chemin, trois clés sur le chemin, des balises posées sur un pont, des recoins à forme. Toutes les
traversées sont prouvées par le solveur (`outremonde_preuve.py tout … --salles` : 40 salles, 322 preuves). Pour
l'essayer, avec la région du dessus : `python3 tools/levelgen/outremonde.py --ouvrir archipel --ouvrir ciel`.
Le gardien donne son cœur de cristal et (simulation 53) le plan du téléporteur (`om_objet` « plantelep », caché jusqu'à son
`bossDefeated`) : à l'établi de la base, avec 6 bois flottés, il fait le téléporteur (`telep`), qui ouvre du Seuil toutes
les balises touchées d'une région encore fermée, pas seulement sa dernière (`Partie::teleporteur`, docs/OUTREMONDE_VOYAGE.md).

### Le Cœur de l'Outremonde (dernière région)

Le bestiaire de la dernière région est livré avant ses salles, comme ceux des régions précédentes : ses créatures sont dans
les éditeurs (dossier « Outremonde › Cœur de l'Outremonde »), pas encore dans le monde. Elles portent `"outremonde": "coeur"`.
Ce sont des nœuds des huit fils du monde caché (un par forme trouvée : or, bleu, turquoise, vert, corail, soleil, violet,
blanc) autour d'un cœur qui bat. Rien de neuf à apprendre : elles reprennent ce que Nova a déjà vu, noué.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Nouette | sol, patrouille | un petit nœud qui trottine et lance une boucle de près : sauter par-dessus, ou la frapper la première |
| Pulsine | sol, lourde | son battement envoie une onde au sol de chaque côté : sauter au battement |
| Redite | refait le chemin de Nova | un écho (`shadow`) qui marche 1,6 s derrière elle et blesse au contact : ne pas revenir sur ses pas ; un coup le défait |
| Bobinelle | sol, patrouille | elle se jette en roulant droit devant ; défaite, elle tombe en deux Nouettes (`deathSpawn`) |
| Tisseline | vol, garde ses distances | un éventail de trois fils qui collent et ralentissent 1,2 s : ne pas rester dans l'éventail |
| Navetine | vol | elle passe dans la trame et ressort juste derrière Nova (`blink`) : se retourner à la marque |
| Chapelet | souche fixe | sept perles sur huit tournent loin autour de lui (`orbit`) : la place vide est le passage |
| Valvule | valve fixe | son pouls part en anneau avec une seule brèche (`ring`) : la trouver |
| **Le Cœur lui-même** | gardien (`coeur_lui_meme`) | 120 points de vie, trois phases, huit attaques ; jamais un giga-boss |

Le Cœur lui-même se tient sur huit racines tressées, une de chaque fil ; quatre aortes effilochées se dressent à chaque
annonce. Ses trois phases (seuils 100, 66 et 33 % de sa vie) :

1. **Le premier battement** : Battement, Pouls, Fils tendus, Gouttes de cœur ;
2. **Les huit fils** (des Nouettes à l'entrée) : Battement, Pouls, Ronde des huit, Nœuds, Écho ;
3. **Tout est noué** : les sept attaques, par enchaînements de deux.

À bout de vie, il lance sa dernière attaque, Dernier battement (`finalAttacks`).

| Attaque | Ce qu'elle fait | La réponse |
|---|---|---|
| Battement | il bat et le sol bat avec lui : une onde de chaque côté | un saut au battement |
| Pouls | un anneau qui s'élargit, une seule brèche | aller à la brèche |
| Fils tendus | deux salves de trois fils qui ralentissent | sortir de l'éventail entre les deux salves |
| Gouttes de cœur | dix gouttes tombent l'une après l'autre, de lui vers Nova et au-delà | courir devant la file ; dos au mur, entre deux marques (comme l'Égouttée du Fondeur) |
| Ronde des huit | sept perles tournent loin autour de lui pendant 3,2 s | se tenir dans la place vide, ou hors de portée |
| Nœuds | deux Nouettes, quatre au plus | les frapper d'abord |
| Écho | une Redite se lève et refait le chemin de Nova | ne pas revenir sur ses pas, la défaire d'un coup |
| Dernier battement | huit grosses gouttes lentes tombent d'un coup | se glisser entre deux marques |

* Mêmes outils que pour les autres régions : `tools/contentgen/outremonde.py` écrit leurs définitions,
  `tools/assetgen/characters/outremonde_<id>.py` les planches (kit `om_kit_coeur.py`, sur celui de la seconde vague des
  Racines). Les trois tirs (`fil_coeur`, `perle_huit`, `goutte_coeur`) sortent de `tools/assetgen/outremonde_projectiles_coeur.py`,
  sur leur propre planche (`assets/animations/outremonde_projectiles_coeur.json`).
* Les quatre signes de la région : la tresse (deux à quatre fils qui se croisent, toujours dans le même ordre de couleurs) ;
  la pierre chair (prune sombre, une chair rose aux coutures) ; le cœur orchidée (#e070ff) dans une chambre, qui bat deux fois
  au repos, gonfle et blanchit à chaque annonce et s'éteint à la mort ; l'effilochure (les bouts des fils, couchés au repos,
  dressés à chaque annonce). À la mort, le nœud se défait : les fils tombent, la pierre se fend.
* Le Cœur lui-même se touche partie par partie (cœur = point faible ×2, racines = blindage ×0,5 ; corps, lobes et aortes ×1) :
  `python3 tools/assetgen/hitparts.py --only coeur_lui_meme --rig-labels` après tout changement de sa planche.
* À placer avec soin, le jour où la région a ses salles : `nouette.json` avant `bobinelle.json` et le gardien (qui la font
  naître) ; une Redite seulement dans une salle où Nova entre près d'elle (l'écho suit Nova partout où elle va) ; Chapelet et
  Valvule dans une salle assez large pour leur ronde (64 px) et leur anneau (130 px).

**Les salles** (`tools/levelgen/outremonde_coeur.py`, rangées 119 à 123 de la grille, fichier `data/outremonde/coeur.json`) :
35 salles et la chambre du Cœur (lettre `Z` de la grille, l'antre « chambre », par une porte sur son côté). Chaque salle
est une tresse de deux gestes de deux régions d'avant, sur un sol où l'on marche toujours d'un passage à l'autre, ce qu'ils
gardent en hauteur : `pouls` (dalles qui battent, `beat_platform`, deux battements par mesure, sur des tapis de chair),
`souffle` (le vent des Conduits au sol, des corniches de scorie qui cèdent au-dessus), `fils` (plateformes qui courent le
long d'un fil tendu entre deux tresses, piliers de pierre chair), `envol` (une colonne d'air jusqu'à une tresse haute),
`vannes` (deux tuyaux du sol à une corniche haute, des dalles qui battent pour y monter aussi) ; deux voisines n'ont jamais
le même. Les huit corps : chaque salle ordinaire reçoit ses recoins à forme (`outremonde_secrets.py`). Aucune tablette ;
trois coffres hors du chemin (deux de bois, un de fer), leurs clés sur le chemin. Les créatures tournent d'une salle à
l'autre (chacune du bestiaire est rencontrée), Chapelet et Valvule dans les salles de deux cases et plus. La chambre : Le
Cœur lui-même endormi au fond, quatre tresses pour quitter le sol quand il bat, la musique `singularis_boss.ogg`, le cœur de
cristal sur le palier de la porte une fois vaincu ; il ne donne rien d'autre. Essai : `python3 tools/levelgen/outremonde.py
--ouvrir coeur` — tant que les Cavernes de cristal (rangées 113 à 118) n'existent pas, l'essai pose le Cœur juste sous la
dernière rangée du monde pour l'y accrocher (jamais livré ainsi : `OUVERTE = True` attend les régions au-dessus de lui).

#### Le Cœur, 1er janvier : dix boss, vingt créatures, 800 salles

Neuf boss de plus (`tools/contentgen/outremonde_coeur_boss.py`), chacun seul dans son arène sous une carapace que trois
leviers à minuterie mettent à nu (`arene_de_bete`) : les champions Le Grand Nœud (il serre, roule, fouette de ses tresses
qui collent), L'Artère vive (volante : morsure qui empoisonne, jet de sang qui brûle), La Chambre close (claque de valve,
bond, cage de fils) et La Navette d'or (volante : elle passe dans la trame et ressort derrière Nova) ; les seigneurs des
lieux La Grande Valve (sa crue de sang remplit le bas de la salle), Le Caillot (volant : aspiration, nuage qui empoisonne),
Le Ventricule (double frappe, double onde), La Redite-Mère (ses doubles, ses âmes qui suivent) et La Tresseuse (perles,
fil d'or qui balaie, cocon). Ils passent par la passe des boss durs (le poison de près, la paralysie de loin). Le Cœur
lui-même vient désormais au corps à corps (Étreinte des huit racines, Ruée du Cœur) : 250 PV, le plus dur de l'Outremonde.

Douze créatures de plus (`tools/contentgen/outremonde_coeur_faune.py`), vingt en tout, chacune une attaque de près et une
de loin : au sol le Tressin, la Grumelle, le Battoir, le Ganglion, la Fuselle, la Cordelle ; fixe la Saignée ; dans les
airs la Plaquette, la Globuline, l'Effilure, la Batteline, la Bouclette. Le Cœur est compté parmi les régions « vives »
(`outremonde_creatures_vives.py`). Planches : kit `om_kit_coeur` (et `om_kit_coeur_petites`, `om_kit_coeur_sol`,
`om_kit_coeur_vol`).

Les salles : `GRANDE = 760` (une bande sous la grille, `coeur_2`, `coeur_3`…). Les neuf arènes sont tirées du plan
(`BOSS`, `_boss_candidates` : les salles d'une case libres, en neuf tranches de l'entrée au fond ; la première où l'arène
tient la prend), rien n'est réglé pour une salle d'une place absolue. La bande reçoit ses coffres et leurs clés
(`G.progression_bande`, `BUTINS`) et un étal de Lumen pour environ 110 salles (`etal` 1 du catalogue).

### L'Archipel des lunes : le bestiaire (30 décembre)

Huit créatures et une gardienne neuve pour l'Archipel des lunes (`"outremonde": "archipel"`), dans leur propre module
(`tools/contentgen/outremonde_archipel.py`, écrit à la fin de `tools/contentgen/outremonde.py`). Dans le jeu dès maintenant
(éditeurs : dossier « Outremonde › Archipel des lunes » ; bestiaire : ombres de « L'Archipel des lunes », « Région pas encore
ouverte. »), mais hors du monde tant que la région n'est pas ouverte (`tools/levelgen/outremonde_archipel.py`, `OUVERTE`).
De petites lunes dans le vide : six créatures volent, la Cratérelle tient son rocher (`stationary`) et le Sautelune saute
d'un rocher à l'autre. Leurs règles sont dans le moteur (aucune version de la simulation ne change), mais aucune autre
créature de l'Outremonde ne les assemble ainsi, et toutes visent le vide.

| Créature | PV | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|---|
| Lunule | 3 | vol, garde ses distances | deux petites lunes qui freinent, restent suspendues dans le vide puis éclatent en trois éclats (`accel` −150, `split` 3) : ne pas sauter à travers |
| Hameçonne | 4 | vol, garde ses distances | un hameçon de lumière qui suit Nova 2,5 s (`homing`) ; un coup, l'Onde ou un tir le brise (`shotHp` 1) |
| Cométon | 3 | vol, garde ses distances | une comète lente qui file de plus en plus vite (`accel` 260, jusqu'à 210 px/s) et laisse une traînée de glace qui ralentit (`trail` `ice`) |
| Éclipsine | 4 | vol, poursuit | toutes les 5 s, 1,8 s d'éclipse totale (annoncée 0,6 s) : rien ne la touche, elle ne touche rien (`phase`) ; puis elle fond sur Nova |
| Géodelune | 6 | vol lent, poursuit | trois plaques de 2 avant ses PV, ses cristaux de dos nus (`armorPlates`, `weakBack`) ; brisée, deux Lunules en sortent (`deathSpawn`) |
| Densette | 6 | vol très lent | elle attire Nova dans 110 px (60 px/s, moins vite que la course) et son cœur brûle (`pullAura`, `coreRadius` 14) ; une onde de marée tout autour (`ring`) |
| Cratérelle | 5 | immobile sur son rocher | ses mottes de poussière, lancées en cloche, se posent, s'arment en 0,8 s et attendent qu'on s'approche (`mine`, 26 px) |
| Sautelune | 3 | sol | approché à moins de 90 px, il disparaît et reparaît plus loin (`powers.teleport`, toutes les 3 s au plus), puis revient mordre |

**La Fileuse d'orbites** (`fileuse_orbites`, 80 PV, volante, barre couleur de régolithe `#ddd8c4`) : une araignée de nuit dont
l'abdomen est une petite lune, trois lunes au bout de ses fils. Trois phases : « La couronne » (fauchée de pattes, couronne de
lunes `orbit` : trois lunes à 90 px, 3 s ; lunes rebondies : deux lunes en cloche qui rebondissent trois fois, la leçon de la
Bombe plasma trouvée juste avant elle), « Le fil d'argent » (+ son fil qui balaie 90°, `laser` ; le puits des marées, `well`,
70 px/s pendant 3,5 s), « La pluie d'étoiles filantes » (+ trois météores verrouillés, `missile` ; deux Lunules pondues, trois
au plus). Elle laisse le plan de la Lunette des marées : depuis la 2.237, le Berger des lunes garde la Mer de nuages et donne
l'Hélicoptère (`tools/levelgen/outremonde_tablettes.py`, où l'Archipel devient une branche, `FACULTATIVES`). Pas de parties de
coup (comme les champions des Racines) : tout son corps se frappe.

* Les planches : `tools/assetgen/characters/outremonde_{lunule,hameconne,cometon,eclipsine,geodelune,densette,craterelle,sautelune,fileuse_orbites}.py`
  (kit `om_kit_archipel` : le kit de la seconde vague des Racines, les couleurs de la région ajoutées — régolithe, nuit,
  opale, comète, un cœur de glace de comète). Les tirs `lunette`, `hamecon`, `comete`, `motte` :
  `tools/assetgen/outremonde_projectiles_archipel.py` (sa planche est la dernière de `kMoreProjectiles`) ; les éclats des
  lunes qui éclatent sont `eclat_lune`, ceux du Berger.
* Les ×4, hors du dépôt :
  `python3 tools/assetgen/characters/outremonde_sheets.py --scale 4 --out DOSSIER lunule hameconne cometon eclipsine geodelune densette craterelle sautelune fileuse_orbites`
  et `python3 tools/assetgen/outremonde_projectiles_archipel.py --scale 4 --out DOSSIER`.

### L'Archipel des lunes : le décor et les salles (30 décembre)

* **Le décor** (`tools/levelgen/outremonde_decors.py`, `"archipel"` ; dessiné par `tools/assetgen/environment/outremonde_archipel.py`) :
  le régolithe lunaire (`moon_regolith`, roche pâle poudrée sur le dessus, cratères sur les variantes), l'éclat de lune
  (`moon_shard`, rangée 18 de `platforms.png` : une dalle de pierre de lune, une veine d'opale dessous), et la nuit du vide en
  cinq plans (ciel et bande de galaxie, petites lunes lointaines, la grande lune à anneau, rochers à la dérive en haut et en
  bas, poussière d'étoiles devant). Le ×4, hors du dépôt : `python3 tools/assetgen/environment/outremonde_archipel.py --scale 4 --out DOSSIER`.
* **Les salles** (`tools/levelgen/outremonde_archipel.py`, rangées 101 à 106, fichier `data/outremonde/archipel.json`) : 35 à 36 salles
  (selon les régions ouvertes avec elle) et l'antre de la Fileuse (`O`, deux cases, une porte sur son côté). Le sol de chaque salle se traverse à pied et au double saut ;
  ce que la région ajoute est au-dessus : des mini-planètes (`mini_planet`) et leur ceinture d'éclats, des ancres
  (`grapple_point`) vers une corniche haute, des rochers, des cratères hérissés d'épines. La tablette du Grappin au début du chemin
  (sa leçon : deux ancres à la suite au-dessus d'un cratère), celle de la Bombe plasma dans la salle d'avant l'antre (une roche
  fissurée derrière une corniche) ; trois coffres de bois hors du chemin, leurs clés de bronze sur le chemin. Les balises et
  les recoins des formes viennent du générateur (`poser_balise`, `outremonde_secrets.py`). Battue, la Fileuse montre le cœur de
  cristal et le plan de la base qu'elle donne (`om_objet` « plan » caché, `hidden`, jusqu'à son `bossDefeated`).
* **L'essayer** : `python3 tools/levelgen/outremonde.py --ouvrir archipel` (jamais avec `--freeze`). Tant que les régions
  d'au-dessus (Cité, Jardins, Galeries) ne sont pas ouvertes, l'essai la pose juste sous la dernière rangée du monde (`ESSAI` :
  rangées 83 à 88 sous les Lacs), avec son propre fichier ; fermée, elle n'en a pas ; à l'ouverture, elle reprend sa rangée 101.
  Preuves (`outremonde_preuve.py tout`) : 36 salles sur 36, 295 preuves sur 295.

### L'Archipel des lunes : dix boss, vingt créatures, 800 salles (1er janvier)

Prête à ouvrir, laissée fermée (`OUVERTE = False`) : la session qui livre l'ouvre, régénère et gèle.
* **Neuf boss de plus** (`tools/contentgen/outremonde_archipel_boss.py`, tables `CHAMPION`, `CHAMPIONS`, `SEIGNEURS` « archipel »
  de `tools/levelgen/outremonde_salles.py`), `bossKind` champion, deux phases, passés par `outremonde_boss_durs.py` comme les
  autres : quatre champions — Le Bouc-Météore (charge, cratère, pluie de météores), La Mante d'éclipse (vole ; pas de l'ombre,
  piqué, spirale qui brûle), La Carapace-Lune (roulade, gravité qui attire, poussière qui empoisonne), L'Albatros d'orbite
  (vole ; piqué, coup d'ailes, lunes en orbite) — et cinq seigneurs des lieux — La Mère des marées (marée d'opale qui monte,
  filaments qui paralysent), Le Veilleur d'éclipse (vole ; regard qui balaie, cage de lumière, reflets), Le Grand Cométaire
  (comètes verrouillées, galop de glace, chute de comète), L'Avaleur d'astres (aspiration, nuée qui empoisonne, bond du
  fond), Le Roi-Sélénite (presses, cratères en feu, rayon qui rebondit). Chacun porte poison, brûlure, ralentissement ou
  paralysie, vient au corps à corps et tire vite (280 à 420 px/s). Leurs arènes (`arene_de_bete`, carapace et trois leviers)
  sont posées par `outremonde_archipel.py` (`BOSS`) : neuf tranches de la région par profondeur, chacun dans la première salle
  d'une case de sa tranche où son arène tient — choisies par l'arbre, jamais par une place (la région bouge à l'ouverture).
* **Douze créatures de plus** (`tools/contentgen/outremonde_archipel_faune.py`) : Orbitelle, Bolidon, Marégrise, Sélénelle,
  Nébulin, Fusétoile, Crochelune (elles volent) ; Régolard, Gravilune, Astroche, Phasmelune, Volcanule (le sol ; le Volcanule ne
  bouge pas). Une attaque de près, une de loin, un effet néfaste chacune. Les créatures de l'Archipel passent aussi par
  `outremonde_creatures_vives.py` (ajoutée par `tools/contentgen/outremonde_archipel.py`).
* **Les planches** : `tools/assetgen/characters/outremonde_<id>.py`, classe `Lunaire` du kit `om_kit_archipel.py` (l'assistant
  `rangs` de la Forge, aux couleurs de l'Archipel). Le ×4 : `--scale 4 --out DOSSIER`.
* **800 salles** : `GRANDE = 760` dans `outremonde_archipel.py` (une bande sous sa grille, `archipel_2`, `archipel_3`…). Trois
  genres de plus pour la bande et la grille : `filins` (un pilier de régolithe et sa tyrolienne au-dessus d'un cratère),
  `geysers` (des colonnes d'air qui montent vers des corniches hautes), `eclipse` (la salle dans l'ombre, des corniches qui
  s'effacent sous les pieds). La progression de la bande (`G.progression_bande`) : un coffre et sa clé pour ≈ 50 salles ; une
  boutique de Lumen (`om_marchand` « epicerie ») pour ≈ 100 salles, à côté d'une balise. Les recoins et les salles cachées des
  formes, les mécanismes et le platforming durci viennent des passes communes.
* **Les arènes d'un module au passage final** : `ARENES_PROPRES` (`outremonde_salles.py`) nomme les régions dont un module pose
  lui-même les arènes (les Conduits, l'Archipel ; les Jardins ont leur ligne à côté) : les règles 3 et 4 du tirage, comptées sur
  le monde entier, ne les jugent pas. Sans cela, le monde se bâtit deux fois (à blanc, puis pour de bon) et au second passage
  les signatures des arènes du catalogue étaient déjà prises deux fois : les neuf boss disparaissaient sans bruit
  (`OM_ARCHIPEL_BOSS=1` dit chaque refus). Un champion au-delà du premier garde un cœur (une autre récompense annonce une tablette).
* **Preuves** (`--ouvrir archipel`, monde d'essai, 1er janvier) : 913 salles (dont 30 cachées), dix boss posés, huit boutiques.
  L'accès (`outremonde_preuve.py tout --acces-seul`) sur les 913 : les 30 salles cachées n'ont pas de passage (une forme y
  mène) ; 24 « BOUCHÉ » sont des chambres de recoin sous une façade (`facade_…`, sans collision) que `mures` ne connaît pas ;
  les 10 fragments « hors d'atteinte » tournent autour d'une mini-planète (l'accès ne connaît pas la gravité) : le solveur les
  prend tous (6 à 241 s). Les neuf arènes au solveur (boss battu, alcôve, leviers, ressortir, les « sans ») : 93 preuves sur
  96, sept arènes entières. Pas trouvées en 12 à 15 minutes : la Mère des marées battue (r-5_431, depuis E0 et B0) et, chez
  le Roi-Sélénite (r7_472), la traversée E0 → H0 (H0 → E0 et le boss battu passent). « Pas trouvé » ne prouve pas l'impossible.
* **Ils lisent le combat** (`cosmic_tests "bosses:"`, le joueur qui court et celui qui campe sur une corniche) : un volant qui
  garde ses distances, ou une bête du sol sans coup qui monte, a quatre attaques dès sa phase 1 (`_deux(..., premiere=4)`) :
  la Mante (sa spirale), l'Albatros (son coup d'ailes), le Bouc (son bond), l'Avaleur (son surgissement), la Mère des marées
  (un jet d'opale en cloche, qui atteint la corniche). La Carapace-Lune garde sa roulade, longue, pour la phase 2 ; son
  crachat en cloche porte à 900 px, toutes les 1,5 s.

### Le trou noir (simulation 47)

Les salles de la Mer de nuages n'ont pas de sol : au bas de chacune, à la place de la mer d'orage, un **trou noir**
(objet `black_hole`, `game/gameplay/entities/BlackHole.cpp`), une bande sur toute la largeur de la salle, de 2 cases de
haut environ. Le générateur (`tools/levelgen`) le pose ; il est aussi dans les deux éditeurs (« Trou noir », catégorie
« Pièges & dangers »), avec deux réglages :

| Réglage | Défaut | Effet |
|---|---|---|
| `pull` | 4 | hauteur (en cases) au-dessus de la bande où Nova est attirée vers le bas : de rien en haut de cette zone à 260 px/s² contre la bande. Assez doux pour qu'un saut, le Dash ou l'Hélicoptère l'en sortent ; jamais au sol ni pendant un Dash |
| `damage` | 1 | cœurs perdus à chaque chute (0 à 20) |

* **Avalée** : Nova qui touche la bande est aspirée (0,6 s) : elle tourne de plus en plus vite et rapetisse vers le cœur du
  tourbillon, ses entrées ignorées, rien ne la blesse. Puis elle perd ses `damage` cœurs — l'armure ne les prend pas, et
  une chute coûte même juste après un coup. Si c'était le dernier, c'est la mort habituelle de L'Outremonde (une vie,
  retour à la balise ; la Plume du phénix la relève).
* **Réapparition** : sur le **dernier appui sûr** de la salle où elle se tenait (une plateforme, un nuage ; un nuage qui
  bouge la reprend là où il est maintenant, s'il n'est pas descendu jusqu'au bord du trou), à défaut **l'entrée** par où elle
  est arrivée dans la salle (la zone de caméra au-dessus de la bande), avec la courte matérialisation et l'invulnérabilité
  habituelles. En coopération, chaque joueur pour lui-même.
* **Le reste** : une créature qui y tombe disparaît sans butin (les gardiens et les volants passent au-dessus : tous les
  boss des nuages volent) ; un tir s'y éteint ; une caisse retourne à sa place (jamais perdue).
* Ce n'est pas un liquide : le test de confinement (`tests/test_liquid_containment.cpp`) ne le compte pas ; l'analyse des
  niveaux et la note de difficulté le tiennent pour mortel.
* **Dessin** : un tourbillon original violet et indigo répété sur toute la bande, des yeux en spirale qui tournent chacun
  dans son sens, des poussières d'étoiles aspirées et, au-dessus, le voile de l'appel d'air et ses traînées. Une planche,
  `sprites/objects/black_hole.png`, faite par `tools/assetgen/environment/black_hole.py` (`--x4 DOSSIER` écrit la même
  ×4 sous `DOSSIER/sprites/objects/`, `--check` vérifie celle de `assets/`).
* Tests : `tests/test_black_hole.cpp` (un petit niveau à lui, rien dans `data/`).
* **D'un mur à l'autre** (2.238, demandé par les joueurs : « le sol n'est pas un vrai trou noir ») : plus aucun morceau de
  sol nu. Ce qui avait besoin d'un sol se pose sur un nuage (`oneway` `cloud_puff`) à `LEVE` = 3 cases du sol, juste au-dessus
  de la bande : le palier d'une porte au sol (7 cases ; son seuil dans le mur, un banc de nuage `appui_<cx>_<cy>`, monte
  d'autant, l'ouverture garde ses 7 cases), le pied de l'escalier d'un trou du plafond (19 cases, sa première marche fondue
  dedans), la balise et son orbe de vie (16 cases), le tuyau de la couture et son panneau (12 cases). Seule la trappe d'un
  trou dans le sol garde son **puits** à travers la bande, de la largeur de la trappe (6 cases, un nuage elle aussi : Bas +
  Saut pour la passer), avec un petit nuage de 3 cases de chaque côté. Les nouveaux objets ont un id à eux
  (`<salle>_palier_<x>`, `<salle>_trou_noir_<x>`, `appui_…`) : les numéros des autres objets du monde ne changent pas.
* **Les balises gardent leur nom** : un id de balise est sa place (`balise_<x>_<y>`) ; celles des Nuages, montées sur leur
  nuage, gardent le nom de la place où elles ont été livrées, au sol (`_place` dans le générateur), que les sauvegardes
  nomment. La réapparition se fait sur le nuage (le bas de la balise).

### Les Galeries de poussière : le bestiaire

Huit créatures et le gardien de la septième région (`galeries()` et `tisseur_poussiere()` dans
`tools/contentgen/outremonde.py`). Elles portent `"outremonde": "galeries"` et restent hors du monde tant que la région
n'est pas ouverte (le bestiaire de la pause les montre en ombres, dans la couleur du gardien) ; elles sont dans les
éditeurs (dossier « Outremonde › Galeries de poussière »). Leurs règles sont déjà dans le moteur : aucune version de la
simulation ne change.

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Poudrille | sol, par bonds | une morsure qui ralentit (0,6 pendant 1,2 s) : ne pas la laisser approcher dans un couloir |
| Fileuse | vol, pendue à son fil | des rideaux de soie qui enferment Nova (`cage`) : sortir avant qu'ils ne se ferment |
| Leurrette | vol | des lueurs perdues, ses doubles (`mirror`), et un grain de lueur froide : trouver la vraie |
| Stridule | sol, par bonds | un chant en anneau qui étourdit (`ring`, 0,7 s) puis un bond vers Nova (`leap`) |
| Suivante | sol | disparaît et reparaît dans le dos de Nova (`blink`) : se retourner à temps |
| Roulecendre | sol, lourd | roulée en boule, une charge (`charge`) ; les coups et les ondes la touchent deux fois moins, un piqué deux fois et demie plus |
| Phalénuit | vol | une couronne d'écailles qui tourne autour d'elle (`orbit`), puis une pique vers Nova (`lunge`) |
| Cocondre | sol | un crachat de poussière en cloche qui ralentit (`arc`) ; elle pond un cocon qui éclot en Fileuse au bout de 5 s s'il n'est pas brisé (`egg`) |

**Le Tisseur de poussière** (gardien, 84 PV, vol, garde ses distances) : coup de patte, métier à tisser (une cage de
fils), pluie de poussière qui ralentit, fil tendu (un rayon qui balaie), descente dans le dos, appel des Fileuses, doubles
de poussière, et en dernier recours la dernière trame (un anneau). Trois phases : « La trame », « La chaîne » (aux deux
tiers, il appelle des Fileuses), « Le dernier fil » (au tiers, deux attaques à la suite). Ses parties de coup
(`assets/hitparts/tisseur_poussiere.json`) : le fuseau sous son ventre est son point faible (× 2), les pattes sont
blindées (× 0,5).

* Les planches : `tools/assetgen/characters/outremonde_{poudrille,fileuse,leurrette,stridule,suivante,roulecendre,phalenuit,cocondre,tisseur_poussiere}.py`
  (kit `om_kit_galeries`, qui ajoute aux marques une partie de coup) ; les tirs `flocon`, `fil`, `ecaille` et `lueur` sur
  leur propre planche (`tools/assetgen/outremonde_projectiles_galeries.py`).
* Le ×4 se génère hors du dépôt : `outremonde_sheets.py --scale 4 --out DOSSIER <ids>` et
  `outremonde_projectiles_galeries.py --scale 4 --out DOSSIER`.

### Les Galeries de poussière : les salles (30 décembre)

* **Les salles** (`tools/levelgen/outremonde_galeries.py`, rangées 95 à 100, fichier `data/outremonde/galeries.json`) :
  38 salles, dont l'antre du Tisseur (`W`, « metier », deux cases, une porte sur son côté). Chaque salle est dans le
  noir (une `dark_zone` sur toute la salle, 0,6 ; 0,88 pour le genre « noir ») ; des lichens froids (petites lumières)
  marquent les poutres de soie. Les genres, tirés par la salle seule, jamais deux voisines pareilles : **noir** (des tas
  de poussière, presque rien ne se voit), **toiles** (des toiles tendues entre deux piliers au ras du sol : `slow_zone`,
  Nova y avance lentement), **éboulis** (un escalier de corniches qui s'effritent jusqu'à une poutre haute), **terrier**
  (une chambre sous la poussière, de la terre tendre que seule la Foreuse creuse : `forme_seule`), **piliers** (des
  piliers de poussière tassée reliés par des poutres). Partout, des poutres de soie jusqu'en haut de la salle.
* **Le chemin** : l'entrée (sous la couture) est une halte calme ; la tablette du **Leurre holographique** est au milieu
  du chemin vers l'antre, dans une salle sans balise, avec sa leçon : un guetteur (Phalénuit) sur une poutre au milieu,
  deux Leurrettes sur des poutres de part et d'autre (le leurre posé d'un côté, on passe de l'autre). Trois coffres de
  bois hors du chemin, leurs clés de bronze sur le chemin.
* **Le gardien** : Le Tisseur de poussière dort dans son métier (deux cases, à moitié dans l'ombre), trois rangs de
  poutres pour esquiver sa pluie de poussière. Battu, il montre le cœur de cristal et le plan de la base qu'il donne
  (`om_objet` « plan » caché, `hidden`, jusqu'à son `bossDefeated`), comme la Fileuse de l'Archipel. Le « second nid »
  que nomme `outremonde_tablettes.py` n'a pas encore de meuble à lui dans la base : c'est le plan ordinaire.
* **La Lanterne** (vendue par le Cartographe) : dans le sac, elle éclaire autour de Nova (environ 14 cases, une lumière
  chaude ; `Player::lanterne`, réglé par `Partie::demarrer` et à chaque pas par `Partie::apresPas`). Affichage seul :
  ni l'empreinte ni la simulation ne la lisent (`tests/test_outremonde_galeries.cpp`). Elle n'est pas « portée » : vendue,
  prêtée à un coffre ou perdue avec le sac, la lumière s'en va.
* **L'essayer** : `python3 tools/levelgen/outremonde.py --ouvrir galeries` (jamais avec `--freeze`), puis
  `python3 tools/levelgen/outremonde_monde.py` pour l'index. Tant que les Jardins ne sont pas ouverts, l'essai la pose juste
  sous la dernière rangée du monde (`ESSAI`), avec son propre fichier ; fermée, elle n'en a pas (`GALERIES_ICI`) et le monde
  livré ne change pas. Preuves (`outremonde_preuve.py tout`, sous les Lacs, simulation 52) : 38 salles sur 38,
  216 courses sur 216.

### Les Cavernes de cristal (préparées, région pas encore ouverte)

Le bestiaire de la région où Nova arrive avec la forme Ombre, livré avant ses salles comme ceux des Conduits et des Lacs :
ses créatures sont dans les éditeurs (dossier « Outremonde › Cavernes de cristal »), pas encore dans le monde ; elles portent
`"outremonde": "cristal"` et n'entrent dans le monde qu'avec la région (`tools/levelgen/outremonde_cristal.py`, `OUVERTE`).
Des prismes, des lasers et des barrières de plasma ; aucun pouvoir de combat neuf dans la région (`SANS_COMBAT_NEUF`).

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Reflétin | refait le chemin de Nova, 1,3 s derrière elle (`shadow`) | ne jamais revenir sur ses pas : son contact blesse ; deux coups le brisent |
| Géodine | sol, patrouille lente | le premier coup allume sa mèche (`fuse`, au coup) : 3 s puis elle éclate (56 px, 2 dégâts) et fait éclater les géodes voisines ; frapper puis reculer, ou l'attirer contre ses sœurs |
| Ricochelle | rebondit d'un mur à l'autre (`bounce`) | ses flancs coupent ; lui tomber sur la tête renvoie Nova très haut (`bouncyTop`) : les corniches hautes l'attendent |
| Lentillard | lentille fixe | un rayon d'un mur à l'autre, à 15 px du sol, annoncé 1 s : le sauter, ou s'abriter derrière un rebord |
| Prismouche | vol, garde ses distances | son rayon rebondit une fois sur les murs, son trajet montré avant : sortir du dessin |
| Plasmide | vol lent | son aura attire (70 px/s) vers un cœur qui brûle ; son onde repousse : ne jamais s'arrêter près d'elle |
| Clignotin | sol, presque fixe | il s'éteint et se rallume à côté de Nova (`blink`), puis taille : se retourner dès qu'il disparaît |
| Drusard | sol, lourd | les tirs, l'Onde et le Tir chargé le soignent (`damageMultipliers` à -1) : l'épée et le Dash seulement ; sauter son éboulis |
| **Le Prisme** | gardien (`le_prisme`) | 96 points de vie, trois phases, huit attaques ; jamais un giga-boss |

Ses trois phases (seuils 100, 66 et 33 % de sa vie) :

1. **La lumière captive** : Coup de facette, Rayon brisé, Éclats de facette, Pluie d'éclats ;
2. **Les reflets** : Coup de facette, Rayon brisé, Faisceau tournant, Reflets, Pas de lumière ;
3. **Le cristal se fend** : Coup de facette, Rayon brisé, Éclats de facette, Pluie d'éclats, Faisceau tournant, Pas de lumière
   et Couronne prismatique, par enchaînements de deux.

| Attaque | Ce qu'elle fait | La réponse |
|---|---|---|
| Coup de facette | sa lame de cristal balaie devant lui | reculer dès l'annonce |
| Rayon brisé | un rayon qui rebondit deux fois, son trajet montré une seconde avant | sortir du dessin d'un pas |
| Éclats de facette | deux salves de trois éclats en éventail | se glisser entre deux éclats, ou sauter |
| Pluie d'éclats | neuf éclats tombent l'un après l'autre, de lui vers Nova, où qu'elle soit dans la caverne | courir devant la file |
| Faisceau tournant | un rayon part du sol devant lui et monte de 80° | rester à plat sous lui et attendre qu'il passe, ou passer derrière |
| Reflets | il se dédouble 6 s ; un seul des reflets est vrai | frapper celui qui attaque vraiment |
| Pas de lumière | il disparaît et réapparaît à côté de Nova | s'écarter dès qu'il s'éteint |
| Couronne prismatique | un anneau de lumière part de lui | le sauter |

* Mêmes outils que pour les autres régions : `tools/contentgen/outremonde.py` (`cristal()`, `le_prisme()`), les planches
  `tools/assetgen/characters/outremonde_<id>.py`, dessinées par marques avec le kit `om_kit_cristal.py` (celui de la
  deuxième vague des Racines, avec les couleurs de la région : quartz, améthyste, roche des cavernes, plasma). Le tir
  `eclat_prisme` sort de `tools/assetgen/outremonde_projectiles_cristal.py`, sur sa propre planche
  (`assets/animations/outremonde_projectiles_cristal.json`, ajoutée à `kMoreProjectiles`).
* Les quatre signes de la région : des facettes (polygones plats, jamais ronds, sauf la Plasmide qui est du plasma), une arête
  blanche en haut à gauche de chaque cristal, un cœur de plasma (#f24fc8 ; celui du Prisme, de lumière captive, #7ff8ff) qui
  gonfle puis blanchit pendant toute annonce, et un corps qui se fend le long de ses facettes à la mort, en laissant des
  éclats au sol.
* Le Prisme se touche partie par partie (cœur = point faible ×2, facettes du bas = blindage ×0,5 ; corps et couronne ×1) :
  `python3 tools/assetgen/hitparts.py --only le_prisme --rig-labels` après tout changement de sa planche.
* Reflétin, Géodine et Ricochelle sont les premières créatures de l'Outremonde à employer l'écho de Nova (`shadow`, jamais
  livré avant), la mèche allumée au coup (`fuse`, `trigger` « hit ») et le rebond sur la tête ; aucune règle de simulation ne
  change.
* À placer avec soin, le jour où la région a ses salles : un seul Reflétin par salle, jamais dans une salle à aller-retour
  obligé ; les Géodines par deux ou trois, à moins de 56 px l'une de l'autre, loin de la balise ; le Lentillard tourné vers un
  passage qu'on peut sauter, jamais vers une porte ; jamais un Drusard hors de portée de l'épée (sur une corniche que seul un tir atteint).


#### Le décor et les salles des Cavernes de cristal

Le décor (`tools/assetgen/environment/outremonde_cristal.py`, `outremonde_decors.py` « cristal ») : la roche
`crystal_rock` (bords en dents de scie, veines de quartz et d'améthyste, pointes de cristal dessus), la corniche
`crystal_ledge` (style 12 de `platforms.json`), un fond à cinq plans (voûte et stalactites, forêt de prismes, éclats au
premier plan). Dans l'éditeur : « Roche des cavernes » et « Corniche de cristal ».

Les salles (`tools/levelgen/outremonde_cristal.py`, rangées 113 à 118, fichier `data/outremonde/cristal.json`) : 38 salles
dont l'antre du Prisme (« cathedrale », lettre X de la grille, par une porte sur son côté). Chaque salle tire un genre
(jamais celui d'une voisine) : prismes (piliers coiffés, un laser qui bat de chapiteau à chapiteau au-dessus des éclats),
barrières (alcôves fermées par une barrière de plasma, la `power_gate` « teleport »), géode (coque de cristal qu'on n'ouvre
qu'en Ombre, par une `om_grille`), druses, éboulis (dalles qui cèdent jusqu'à une corniche haute), rideaux (lasers qui
tombent sous la voûte entre les corniches). La tablette de la Téléportation courte est au début du chemin, avec sa leçon
dans la même salle : une alcôve à barrière, puis une alcôve entre deux lasers qui battent ; trois coffres de bois hors du
chemin, leurs clés sur le chemin. Aucune barrière ne ferme un passage ; les recoins de l'Ombre sont des « forme_seule ».
Le Prisme laisse un cœur de cristal et (simulation 53) la clé du Cœur (`om_objet` « clecoeur », cachée jusqu'à sa défaite) :
elle ouvre la serrure de l'entrée du Cœur de l'Outremonde (`om_serrure`, deux portes de pierre chair autour du tuyau
d'arrivée) et reste dans le sac.
Les cristaux (simulation 52, `game/gameplay/entities/CrystalEntities.h`, `docs/LEVEL_FORMAT.md`) : le deuxième coffre est
derrière un gros cristal résistant (`crystal_block`, 5 coups), le troisième derrière un cristal fondant (`crystal_melt`,
3 tirs de feu) que seul le crachat d'une monture fond : une Scorielle sauvage attend sur le sol nu devant lui, à portée de
crachat, avec un panneau (l'affaiblir, la monter, cracher). Des niches d'éclats scellées par un cristal résistant (3 à
5 coups) dans certaines salles des genres prismes, druses et éboulis. Une barrière de Dash posée contre la roche des
Cavernes prend l'habit d'une druse violette (même règle). Les preuves passent avec le cristal ôté (`remplace` en
« decor ») ; que les cristaux cèdent, c'est `tests/test_crystals.cpp` qui le prouve, Scorielle montée comprise. Leur
planche : `tools/assetgen/environment/cristaux_cavernes.py`.
Puis (simulation 55) le cristal repoussant (`crystal_regrow` : un coup le brise, il repousse après quelques secondes) devant des niches
d'éclats, et les cristaux chantants (`crystal_chime`) : trois cristaux suspendus, frappés dans l'ordre de leurs encoches,
ouvrent une porte d'énergie devant une niche d'éclats. L'outil des preuves les compte parmi ce qui ouvre (`CLES`).
Essai avant l'ouverture : `python3 tools/levelgen/outremonde.py --ouvrir cristal` ; tant que les régions au-dessus
d'elle n'existent pas, l'essai pose les Cavernes juste sous la dernière rangée du monde (comme celui du Cœur), et leur
fichier suit le dernier fichier du monde.

#### Les Cavernes de cristal, seconde vague : neuf boss, douze créatures et 800 salles (1er janvier)

Neuf boss de plus (`tools/contentgen/outremonde_cristal_boss.py`, durcis par `outremonde_boss_durs.py` : ralentissement et
étourdissement, coups de près, tirs rapides), chacun seul dans son arène sous une carapace que trois leviers à minuterie
mettent à nu (`arene_de_bete` ; `CHAMPION`, `CHAMPIONS` et `SEIGNEURS["cristal"]` dans `outremonde_salles.py`) : les champions
le Facetteur, la Miroitière (elle vole), la Géode-Mère et le Chandelier de quartz (il vole) ; les seigneurs des lieux la Dame
des reflets, le Rayonneur, la Plasmère, le Druse-Roi et le Kaléidoscope (il vole). Leurs planches : le kit
`om_kit_cristal2.py` (`Cristalline`, les rangs de la Forge aux couleurs des Cavernes) ; leurs tirs `eclat_prisme`,
`eclat_amethyste` et `perle_plasma` (`outremonde_projectiles_cristal.py`).

Le module de la région (`outremonde_cristal.py`) choisit leurs salles d'après l'arbre (`BOSS`, neuf tranches de profondeur,
le bâti essayé et défait s'il ne tient pas, comme aux Sables) ; venue après toutes les autres régions, la région est dans
`ARENES_PROPRES` (ni signature ni part ne comptent ses arènes, sinon la règle 3 les refuse toutes au passage final).
Sa bande (`GRANDE = 760`, 870 salles à l'essai) a ses coffres et leurs clés (`G.progression_bande`), un étal de Lumen
(« epicerie ») par ≈ 100 salles de la bande, les recoins et salles cachées à forme (`outremonde_secrets.py`) et le
platforming durci (`outremonde_durcir.py`, `outremonde_mecaniques.py`).

Douze créatures de plus (`tools/contentgen/outremonde_cristal_creatures.py`, vingt en tout), chacune une attaque de près et
un tir, posées en seconde vague (`seconde_vague`, leurs propres tirages : la première vague ne bouge pas) :

| Créature | Déplacement | Ce qu'elle demande au joueur |
|---|---|---|
| Quartzelle | sol | elle mord en courant, puis lâche ses élytres en éventail : se glisser entre les éclats |
| Tailleroc | sol | il fonce pince en avant, puis lance l'améthyste par-dessus les druses : l'attendre sous le tir |
| Lamelle | sol | elle tranche en passant, son éclat file droit : sauter |
| Améthis | sol | ses pointes jaillissent du sol autour de Nova : quitter la place à l'annonce |
| Irisard | sol | son rayon rebondit sur le sol : ne pas rester dans sa ligne |
| Stalagmard | sol, lourd | il retombe de tout son poids et l'onde file au sol : sauter par-dessus |
| Miroiton | sol, lourd | son trait de miroir passe à hauteur des genoux : le sauter |
| Scintille | vol | étincelles en éventail, puis piqué : frapper quand elle remonte |
| Luminelle | vol | sa perle de plasma suit Nova un moment : courir, puis revenir |
| Facettin | vol | piqué ailes fermées, puis deux éclats : s'écarter du piqué |
| Plasméduse | vol | son cœur éclate en anneau : s'éloigner pendant qu'elle gonfle |
| Givrelle | vol | sa pluie d'aiguilles tombe sur Nova : ne pas rester dessous |

Avant l'ouverture (la session principale) : passer « pret » à vrai pour `plan_facette` et `cristal` dans
`data/outremonde/objets.json` (l'armure de la région, La Facette, n'est posée qu'ainsi).

## Vies et objets (étape 2)

Ce que l'étape ajoute, tel que la maquette le décrit :

* **Cœurs** : 3 au départ, 10 au plus. Un cœur de cristal (réceptacle) en donne un ; quatre **fragments de
  réceptacle** en font un aussi, pour toujours (même s'ils reviennent par le sac repris) ; à 10 cœurs, les quatre
  fragments deviennent une vie (à 99 vies, ils attendent dans le sac). Les cœurs restent ce qu'ils étaient d'une
  visite à la suivante (quitter ou « Recommencer » ne soigne pas) ; ils sont tous rendus après une vie perdue.
* **Vies** : 5 au départ, 99 au plus (à 99, Nova porte une **couronne d'étoiles**, quelle que soit sa forme ou
  sa combinaison, tant qu'elle les garde). Plus de cœurs = une vie en moins et retour à la dernière balise, avec tout
  ce qui est porté. **+1 vie tous les 100 éclats ramassés** : le compte ne suit que ce qui est ramassé, dépenser
  ne le retarde jamais. À la dernière vie perdue : retour au Seuil avec 5 vies, **la moitié de la bourse** perdue,
  et **le sac, s'il n'est pas vide, reste par terre** là où Nova est tombée, marqué sur la carte de la pause
  (triangle corail, « Ton sac ») — marcher dessus le rend en entier (ce qui ne tient pas attend sur place) ; deux
  sacs tombés au même endroit n'en font qu'un. La carte, les pouvoirs, les coffres ouverts ne se perdent jamais.
* **Bourse** : les éclats sont la monnaie. Une sauvegarde de l'étape 1 retrouve dans sa bourse les éclats déjà
  pris.
* **Sac** : 24 cases, +6 par Poche de sac (48 au plus ; clé `cases` de la sauvegarde), chaque objet s'empile jusqu'à sa limite (`pile`). Onglet
  **« Sac »** de la pause : choisir une case puis une autre déplace, empile ou échange (à la souris, survoler
  une case suffit à lire ce que fait son objet) ; « Utiliser », « Épingler à la barre », « Trier » (← → de l'un à
  l'autre ; au clavier et à la manette, prendre l'objet puis descendre aux boutons : ils agissent sur l'objet
  pris). La rangée au-dessus de la grille est la **barre d'objets** (ci-dessous).
* **La barre d'objets** (2.205) : cinq cases toujours à l'écran, sous les pouvoirs (`outremonde::barreDessiner`,
  dans la place des pouvoirs du HUD). Chaque case montre l'icône, son chiffre et ce qu'il en reste (grisée à 0,
  gardée tant que le joueur ne la retire pas). **Touches 1 à 5** : utiliser l'objet de la case (dans l'Outremonde,
  jamais données à un pouvoir) ; **molette** : choisir la case suivante ou précédente qui porte un objet ;
  **Bas + Interagir** (manette) : la case suivante ; **Haut + Interagir** : utiliser celle choisie (cadre doré, nom
  à droite). Un objet utilisable nouveau dans le sac (absent du sac juste avant) s'épingle de lui-même dans la
  première case libre ; dans l'onglet « Sac », prendre un objet puis choisir une case de la rangée l'y épingle,
  valider une case sans objet tenu la vide. Tout passe par des ordres `Barre` dans les entrées
  (`GameScene::outremondeBarre`, `Partie::ordreBarre`), d'où des replays exacts sans changer la version de la
  simulation : les anciennes entrées font la même chose (l'ordre « Objet rapide » épingle dans la case choisie).
  Épuisé, le jeu répond « Tu n'en as plus. »
* **Coffres à clés** : bois (clé de bronze), fer (clé d'argent), cristal (clé de cristal) ; le passe-partout ouvre
  n'importe lequel. Un coffre ne s'ouvre que si son contenu tient dans le sac ; ouvert, il le reste, et ce qu'il
  contenait s'affiche. **Son ouverture** (`ui/screens/OutremondeCoffre.cpp`) est celle des cadeaux, avec le coffre
  lui-même : il tremble de plus en plus fort, la lumière de sa sorte (ambre, argent, cyan) filtre sous le couvercle,
  il s'ouvre dans une gerbe d'étoiles et ses objets en sortent un à un, chacun avec son nom et son nombre, puis
  « Continuer ». Valider, Interagir (la touche qui a ouvert le coffre : E, Y à la manette), Retour ou un clic
  abrègent l'attente, jamais le contenu, puis ferment l'écran. Le coffre de la salle, lui, passe aussitôt à « ouvert », sans son ni gerbe à lui : l'écran a les siens. Ce n'est qu'un affichage : le
  monde a déjà tout donné (`CoffreEntity::interact`, puis l'événement `om_butin` que la scène de jeu écoute) et attend
  dessous ; les secousses suivent le réglage « Tremblements de l'écran ». **Ouvrir un coffre met Nova à l'abri** : rien ne la blesse au pas de l'ouverture ni pendant les 2 secondes de jeu qui suivent (`kCoffreAbri`, `Player::setInvulnerable`), le temps de reprendre la main après l'écran ; un coffre resté fermé n'abrite pas. Le monde en
  pose 14, chacun avec sa clé ailleurs (par terre, ou dans un coffre d'une sorte plus simple).
* **Le Cartographe et la Forge d'Ardoise**, au Seuil, à droite de l'Épicerie (`tools/levelgen/outremonde_om_boutiques.py`,
  colonnes 114 et 121 du Seuil, jamais déplacés une fois livrés ; images : `tools/assetgen/outremonde_boutiques.py`) :
  le Cartographe, une chouette à lunettes, vend la Carte de région ; la Forge d'Ardoise, un golem d'ardoise à
  l'enclume, vend la Balise portable. Même entité `om_marchand` et même écran d'achat que Lumen ; les objets qui ne
  marchent pas encore (Lanterne, Charme, Batterie) n'y sont pas montrés ; le Cartographe vend aussi la Boussole des secrets. La carte et la balise ne sont plus
  vendues à l'Épicerie : tant que Nova n'a jamais ouvert la boutique qui les vend, l'écran de Lumen le dit en une
  ligne (`renvois` de la boutique dans `data/outremonde/objets.json`, `Partie::renvoi`), d'abord pour le Cartographe,
  puis pour la Forge. Les boutiques ouvertes sont gardées dans la sauvegarde (`Etat::boutiques`, 16 noms au plus) ;
  une sauvegarde d'avant n'en nomme aucune : Lumen renvoie donc au Cartographe dès la première visite.
* **L'Épicerie de Lumen**, au Seuil : Interagir devant Lumen ouvre l'écran d'achat (le monde attend dessous).
  Une colonne tant que chaque article garde sa ligne entière (nom et effet) ; au-delà, deux colonnes dans un
  panneau plus large ; et si deux colonnes ne suffisent pas, des lignes d'une seule ligne (le nom). L'Épicerie tient
  en une colonne ; le test remplit la boutique (16 puis 24 articles) pour mesurer les deux autres dispositions, en
  français et en anglais, à 960 × 540 et 1280 × 720.
* **En haut de l'écran** : les vies, la barre vers la prochaine vie (« 37/100 »), la bourse. Le
  bloc reste entier à l'écran, où que le joueur l'ait placé dans l'éditeur de HUD.

### Les objets

`data/outremonde/objets.json` porte les **54 objets** de la maquette (nom, catégorie, effet, où le trouver,
prix, pile, revente) et les boutiques. Chaque objet a son icône animée (8 images) sur
`assets/ui/outremonde_objets.png`, écrite par `tools/assetgen/outremonde_objets.py` avec le reste des images
de l'étape (coffres, sac tombé, Lumen, icônes du haut de l'écran) : l'ordre des lignes est celui du catalogue.
Le même dessin en plus fin : `python3 tools/assetgen/outremonde_objets.py --scale 4 --out DIR` (jamais sous
`assets/`).

Un objet porte `"pret": true` quand **son effet marche** ; seuls ceux-là peuvent être vendus ou trouvés (un
test le vérifie sur les boutiques et sur le monde construit). Une boutique ne montre pas ses articles qui ne
marchent pas encore.

| Marche | Objets | Où |
|---|---|---|
| oui | Fiole de soin, Grande fiole, Étoile de vie, Bombe, Fiole de givre | Épicerie, coffres |
| oui | Pierre de retour | Épicerie, coffres de cristal |
| oui | Plume du phénix, Passe-partout, Orbe d'énergie, Fragment de réceptacle | coffres |
| oui | Clés de bronze, d'argent, de cristal | bronze : par terre ; argent : coffres en bois et quelques salles ; cristal : coffres en fer. Un coffre sans sa clé le dit (`sansCle`) ; si la clé est dans le sac tombé, il dit cela et nomme la région du sac (`Partie::regionDe`) |
| oui | Poche de sac (+6 cases, 48 au plus ; refusée à l'achat quand elle ne servirait plus) | Épicerie (75 : quatre poches coûtent moins de la moitié des éclats du monde, un test le vérifie) |
| oui | Carte de région (les salles de la région où se tient Nova, sauf les cachées, sur la carte de la pause ; refusée et gardée dans une région d'une seule salle non cachée, comme le Seuil, ou déjà lue ; refusée à l'achat quand les cartes lues et portées couvrent chaque région à découvrir), Balise portable (le prochain retour — chute, « Recommencer », nouvelle visite — se fait là où elle a été posée, une fois ; posée ailleurs, elle déplace ce point ; la dernière vie perdue l'efface ; refusée et gardée en l'air, à moins d'une tuile de celle déjà posée, sur un sol qui bouge (plateforme mobile, ennemi gelé) et là où seule une forme tient — fissure, tuyau, fil : Nova y reviendrait sous sa propre forme, dans la roche) | le Cartographe (carte, 200) et la Forge d'Ardoise (balise, 150), au Seuil ; les coffres des salles à venir en tiendront (tables FER et CRISTAL), ceux déjà livrés ne changent pas (`LIVRES`) |
| oui | Éclat, Réceptacle de cœur | le monde (étape 1), coffres pour les éclats |
| oui | Friandise stellaire (étape 5 : le compagnon la mange, son rôle monte) | Épicerie |
| pas encore | Corde (prévue à l'Épicerie) | — à faire |
| oui | Boussole des secrets : 10 minutes de jeu comptées en pas de simulation (`kBoussolePas`, gardées dans la sauvegarde, `Etat::boussole`) ; tant qu'elle marche, son icône en haut de l'écran, avec le temps qui reste, s'agite d'autant plus fort qu'une salle cachée jamais visitée est proche (`Partie::boussoleSignal`, portée `kBoussolePortee` = 960 pixels du monde, toutes régions) ; refusée et gardée dans le sac quand la région où se tient Nova n'a plus de salle cachée à trouver, ou quand une boussole marche déjà ; elle dit quand elle s'arrête | le Cartographe (80) ; les coffres en fer des salles à venir |
| oui | Trésors à revendre : Pièce d'épave (40), Gemme brute (80), Statuette ancienne (150) | les coffres du Seuil, des Racines et des Profondeurs (tables BOIS, FER et CRISTAL de `tools/levelgen/outremonde_om_objets.py`, gardées dans `LIVRES`) ; la Brocante les rachète à leur prix |
| oui | Trésors de la Mer de nuages (2.236) : Perle de rosée (60), Ambre d'orage (120), Lune de verre (250) | un par salle de la Mer de nuages, posé sur un nuage où rien d'autre ne tient (`room_nuages`, son propre tirage : le reste de la salle ne bouge pas) ; sur les nuages hauts, l'Ambre ou la Lune ; la Brocante les rachète à leur prix |
| pas encore | Lanterne, Clé de région, Charme de garde, Batterie de forme | étapes 3 à 6 |
| oui | Collier de rôle (300, un par compagnon, pour toujours), Sifflet de rappel (220) : voir « La niche, le collier et le sifflet » (étape 5). Refusés à l'achat quand ils ne serviraient pas (un seul compagnon éclos, sifflet ou collier déjà en poche, tous les compagnons équipés) | la Brocante |
| oui | Coffre en bois, Coffre en fer, Lit, Fontaine, Vitrine, Lampe, Plante en pot, Niche des compagnons | la Brocante (étape 4, « La base ») |
| oui | Statue de gardien, Plan de la base | un gardien vaincu (étape 4) |
| oui | Établi, Bois flotté (15 éclats pièce), Tapis | la Brocante pour l'établi et le bois ; l'établi pour le tapis (étape 4) |
| pas encore | Les 4 autres matériaux, Serre et Graine de vie, Coffre en cristal, Coffre lié, Relique, Trophée | les nouvelles salles, le voyage |

Pour brancher un objet : écrire son effet (`Partie::utiliser` pour un objet qu'on utilise, sinon le code de
l'étape qui s'en sert, par `Partie::etat.sac`), passer `pret` à vrai, puis lui donner une source (un article de
boutique, le butin d'un coffre dans `tools/levelgen/outremonde_om_objets.py`).

### Le canal des commandes

Ce que le joueur décide autrement que par une touche — utiliser un objet, déplacer une pile, acheter — voyage
dans l'entrée de son pas de simulation, comme le choix d'un pouvoir (`InputFrame::choice`) :
`InputFrame::command`, 32 bits, zéro quand il n'y a rien (`game/outremonde/Commande.h`).

| Bits | Rôle |
|---|---|
| 31 | `InputFrame::kCommandStill` : le pas applique l'ordre et ne simule rien d'autre (ordre donné depuis la pause ou une boutique) |
| 24-30 | l'ordre (`Ordre`) |
| 16-23, 8-15, 0-7 | ses trois octets `a`, `b`, `c` |

| Ordre | N° | Octets |
|---|---|---|
| Utiliser | 1 | a : conteneur, b : case |
| Déplacer | 2 | a : case prise, b : case d'arrivée, c : conteneur pris × 16 + conteneur d'arrivée |
| Trier | 3 | a : conteneur |
| Acheter | 4 | a : boutique (rang dans le catalogue), b : article (rang dans la boutique) |
| Objet rapide | 5 | a : case du sac (255 : aucun) — épingle dans la case choisie de la barre |
| Jeter | 6 | réservé (non traité) |
| Barre | 7 | a : 0 utiliser, 1 choisir, 2 épingler ; b : case de la barre (0 à 4) ; c : case du sac (255 : retirer) |
| Poser (base) | 16 | a : case du sac qui porte le meuble, b : colonne, c : rang demandé (0 : le sol) |
| Ranger (base) | 17 | a : colonne, b : rang d'une case du meuble |
| Bouger (base) | 18 | a : une case du meuble (rang × 16 + colonne), b : colonne, c : rang demandé |
| Coffre (base) | 19 | a : une case du coffre à ouvrir (rang × 16 + colonne), 255 : le fermer |
| Vendre (base) | 20 | a : case du sac (255 : tous les trésors du sac), b : combien de la pile (0 : toute la pile) ; devant la Brocante |
| Agrandir (base) | 23 | a : case du sac qui porte un plan de la base : le terrain passe à la taille suivante |
| Voyager | 22 | b × 256 + c : le rang de la balise dans le réseau du monde (65 535 : Le Seuil) ; a : zéro |
| Fabriquer (base) | 21 | a : la recette (sa place dans `recettes()`) ; devant l'établi |
| la base | 24 à 31 | réservés |
| les compagnons | 32 à 47 | 32 « Emmener », 33 « Rôle », 34 « Collier » (`game/outremonde/Niche.h`) ; 35 à 47 libres |
| Équiper / retirer un pouvoir | 48 | a : rang du pouvoir dans `Partie::trouves`, b : 1 porté, 0 retiré |
| Forger une armure | 49 | a : armure (l'ordre de `Armure`, game/outremonde/Vif.h : 1 la Ramure, 2 la Rancune, 3 à 14 celles des régions) |
| Verser un vif | 50 | — |
| Réparer les plaques | 51 | — |
| Porter une armure | 52 | a : armure |
| Lier une armure à l'Unisson | 53 | a : armure (2.244 : ajoutée, ou retirée si elle y est ; deux au plus, la plus ancienne part) |
| le vif, la suite | 53 à 63 | libres pour ses prochaines livraisons |

Conteneurs : 0 le sac, 1 le coffre ouvert devant Nova (`Partie::coffreOuvert` : un coffre de la base, ouvert par l'ordre 19).

* `stepWorld` donne l'ordre à `GameWorld::outremonde` (`Partie::ordre`) **avant** le pas, puis lui montre le pas
  (`Partie::apresPas`). Hors de l'Outremonde ce pointeur est nul et `command` vaut zéro : la campagne ne change
  pas (empreintes inchangées).
* Une autre étape prend sa plage d'ordres par `Partie::surOrdre(premier, dernier, fonction)` et reçoit les
  mêmes trois octets ; `Commande{ordre, a, b, c}.pack()` fabrique la valeur.
* L'interface n'applique jamais rien elle-même : elle appelle `GameScene::outremondeOrder(commande)`, qui joue
  un pas immobile portant l'ordre. Le monde revérifie tout (objet présent, bourse suffisante, Nova devant la
  boutique, place dans le sac) : un ordre impossible ne fait rien.
* Si l'ordre renvoie Nova ailleurs (pierre de retour, voyage de balise en balise), l'écran qui l'a donné se ferme
  (`GameScene::outremondeLeaving`) et la visite repart de la sauvegarde.

### Dans le code

| Fichier | Rôle |
|---|---|
| `game/outremonde/Objets.h` | le catalogue (`Catalogue`, `Objet`, `Boutique`) et les cases (`Conteneur`, `Pile`) |
| `game/outremonde/Partie.h` | les règles d'une visite (`Partie`) et ce que la sauvegarde en garde (`Etat`) |
| `game/outremonde/Commande.h` | les ordres et leur codage |
| `game/outremonde/ObjetsMonde.h` | les objets du monde : `om_coffre`, `om_objet`, `om_sac`, `om_marchand` |
| `ui/screens/OutremondeHud.h` | le haut de l'écran |
| `ui/screens/OutremondeScreens.h` | l'onglet « Sac » de la pause, l'écran d'une boutique |
| `ui/screens/OutremondePouvoirs.h` | l'onglet « Pouvoirs » de la pause ([OUTREMONDE_POUVOIRS.md](OUTREMONDE_POUVOIRS.md)) |
| `tools/levelgen/outremonde_om_objets.py` | coffres, clés et Épicerie (ceux qui sont livrés, écrits dans `LIVRES`, et le tirage des livraisons à venir), posés après tout le reste, à l'écart des créatures du sol (rien d'autre ne bouge, sauf le décor derrière l'étal, retiré) |

La mort : `Partie` retire la vie dès que Nova tombe (quitter pendant la chute ne l'évite pas : à la dernière vie,
`GameScene::outremondeSave` efface la balise dès la première sauvegarde, et la visite suivante part du Seuil) ; la relance
est celle du socle (`GameScene::fixedUpdate`, puis `restart()`), qui repart de la dernière balise — ou du Seuil
quand `Partie::suite()` le dit (dernière vie, pierre de retour). La plume du phénix relève Nova sur place avant
que la relance n'ait lieu, protégée 2,5 s (apparition de 0,75 s comprise).

### La capacité du sac et les cases prêtées (pour l'étape 5)

`Partie::capaciteSac()` = `Etat::capacite` (24 + 6 par poche) + le bonus prêté, 48 au plus. Un seul point d'entrée
pour prêter des cases : **`Partie::bonusCases(int n)`** (0 pour les reprendre), à appeler depuis la simulation (le pas
d'une entité, un ordre), jamais depuis l'interface ; le bonus n'est pas sauvegardé, qui le prête le redit à chaque
visite. Quand le bonus s'en va, les cases au-delà de la capacité (« en trop », `Conteneur::ouvertes` /
`accueil()`) restent tant qu'elles contiennent quelque chose : on peut les vider ou utiliser leur objet, rien n'y
entre (ni ajout, ni déplacement, ni tri) ; vidées, elles disparaissent (`Conteneur::resserrer`). Rien ne tombe, la
sauvegarde les garde telles quelles (`tenues`).

### La clé `objets` de la sauvegarde

```json
"objets": {"version": 1, "vies": 5, "bourse": 120, "ramasses": 437, "coeurs": 1, "sante": 3,
           "rapide": "fiole", "barre": ["fiole", "bombe", "", "", ""], "cases": 24, "sac": [[0, "fiole", 3], [4, "clebronze", 1]],
           "chutes": [{"x": 5120.0, "y": 1904.0, "piles": [["bombe", 2]]}]}
```

* `ramasses` : tous les éclats ramassés depuis le début (une vie tous les 100) ; `bourse` : ce qui reste à
  dépenser ; `coeurs` : cœurs faits de fragments ; `sante` : cœurs pleins à la dernière image (0 : tous).
* `sac` : `[case, objet, nombre]` des cases occupées ; `chutes` : les sacs laissés par terre (8 au plus).
* `annonce` et `au_seuil` n'existent que le temps d'une relance (vie perdue, pierre de retour, voyage vers Le Seuil) ;
  `voyage` aussi : le nom (1 à 64 caractères) de la balise où la prochaine visite arrive, écrit par l'ordre 22 et
  effacé à l'arrivée ([Voyager loin](#voyager-loin--la--grande-carte-)).
* `cases` : les cases propres au sac (24, +6 par poche, 48 au plus) ; `tenues` : les cases gardées en plus (prêtées, ou
  encore pleines après un bonus repris), absente quand il n'y en a pas ; `cartes` : les régions dont la carte a été lue (32 au plus) ;
  `camp` : `{x, y}`, les pieds de Nova là où une balise portable est posée (absente : aucune).
* Clé absente = état de départ. Chaque valeur est bornée à la lecture ; un objet inconnu est ignoré.
* Les coffres ouverts et les objets ramassés sont dans `taken`, comme le reste (`coffre_x_y`, `objet_x_y`).

`./build/bin/cosmic_tests "outremonde objets"` : le catalogue et ses icônes, les cases, la sauvegarde (relue,
ancienne, hostile), les ordres portés par les entrées, cœurs/vies/bourse (100 éclats, vie perdue, dernière vie,
sac repris, plume du phénix), le monde construit (une clé par coffre, rien qui ne marche pas), coffre et
boutique en jeu, et la vraie boucle du jeu d'une visite à la suivante.

## Les formes de Nova (étape 3)

Dans l'Outremonde, Nova change de forme. Une forme, c'est un passage qu'elle ouvre et une limite qu'elle
accepte. Les formes se gagnent sur les gardiens ; la première, **Mini**, est donnée par L'Aïeule-Racine.

### En jeu

* **La roue des formes** : maintenir « Roue des formes » (clavier **C**, manette **L3**, modifiables dans
  Options → Commandes), pousser une direction, relâcher. Relâcher sans direction : Nova redevient elle-même.
  Une forme pointée le reste 0,2 s après la direction lâchée (on ne lâche jamais les deux touches au même
  instant), puis la roue repointe son centre : « sans direction : Nova » est vrai aussi après une direction.
  Une direction vers une forme pas encore gagnée ne pointe rien : la roue écrit « Forme inconnue ».
  À la souris : cliquer la pastille « Forme » en bas de l'écran, puis la forme voulue (le centre : Nova) ;
  cliquer ailleurs (papyrus compris), ou recliquer la pastille, referme la roue sans rien changer. Touche tenue, la forme
  sous le pointeur est celle que prend le relâchement — sauf si une direction est tenue : le clavier et la manette
  l'emportent sur un pointeur resté posé sur un disque (ou sur le centre), et dès qu'une direction a pointé, ce
  pointeur ne dit plus rien tant que la souris n'a pas bougé de nouveau (une direction lâchée un pas avant la touche
  ne lui rend pas la main). Le pointeur de la souris, caché pendant une visite, se
  montre roue ouverte et 2,5 s après un mouvement de souris dès qu'une forme est possédée.
* La roue et la pastille n'apparaissent qu'une fois la première forme gagnée.
* La roue est un **papyrus de l'Outremonde** déroulé entre deux rouleaux à cristaux : fibres tissées, bords
  brûlés où luisent des spores, formes peintes en médaillons d'encre, sceau de cire pour celles qui restent à
  gagner, feuille d'or autour de la forme en cours. La pastille est une étiquette du même papyrus. Images
  générées par `tools/assetgen/environment/outremonde_parchemin_art.py` (pièces répétées à un zoom entier).
* Tant que la roue est ouverte, Nova ne fait rien d'autre (le monde, lui, continue).
* Pas la place de changer ici (Mini dans une fissure ne peut pas redevenir Nova) : la roue refuse, un son le dit.
  Même refus (pastille secouée, son) quand la roue ne s'ouvrira pas : en selle (touche ou clic), et pour un clic sur
  la pastille pendant un coup ou un dash. La touche tenue pendant un coup ou un dash n'est pas un refus : la roue
  s'ouvre dès qu'elle le peut, sans son.
* Après une vie perdue, Nova revient à la balise (ou au Seuil) sous sa propre forme, et la sauvegarde le dit.
  La Plume du phénix la relève là où **Nova elle-même** tenait debout en dernier — jamais dans un tuyau ni sur
  un fil ; faute d'un tel sol, elle garde la forme dans laquelle elle est tombée.
* Une pause, ou tout écran ouvert par-dessus une roue ouverte, la referme sur la forme en cours — la fenêtre qui perd
  le focus et la manette débranchée comprises (la roue est fermée avant les pas joués d'ici la pause). Roue ouverte,
  les messages du niveau et l'invite d'interaction ne sont pas dessinés (le papyrus passerait dessus), et la bannière
  d'une invitation attend que la roue soit refermée (jamais sur le papyrus).
* En « Mode concentré » et pendant un film, la pastille n'est pas dessinée (la roue s'ouvre toujours à la touche).
  Roue ouverte, ni les flèches (gardien, ennemis hors champ) ni les noms des pouvoirs ne sont dessinés ; ils
  évitent la pastille, comme la bannière d'une invitation. La pastille, elle, ne bouge pas pour une flèche qui
  passe près d'elle (c'est la flèche qui s'écarte).
* Aucun texte de la pastille ni de la roue sous 11,5 px à l'écran, quelle que soit la fenêtre (`FormesHud::petit`,
  `FormesHud::courant`, et le titre « FORMES DE NOVA » qui demande plus que ses 20 unités en 960×540) : à 1280×720
  les lignes sont agrandies, la pastille et le papyrus avec elles.
* L'objet rapide (Haut + Interagir) ne part pas roue ouverte.
* Une forme gagnée s'annonce par un titre, jamais par-dessus un autre (« VAINCU », le nom d'une région) : il
  attend sa fin. Un gardien déjà vaincu avant que sa forme existe : annoncée à l'arrivée (l'annonce attend que les messages
  soient affichés). Ce qui reste à annoncer est dans la sauvegarde (`formes.annonce`, liste facultative, effacée quand
  le titre est montré) : une vie perdue pendant « VAINCU », ou le jeu quitté avant le titre, et la visite suivante
  l'annonce. Le titre n'est jamais montré à une Nova qui tombe (le monde se joue encore pendant sa chute).
* **Le changement se voit** (0,42 s, affichage seul, la simulation change de forme d'un coup) : la forme quittée
  se ramasse en boule de lumière, la nouvelle s'en déplie en dépassant un peu sa taille avant de s'y poser.
* **Une forme garde les pouvoirs et les montures de Nova.** Seule la Géante ne monte aucune créature
  (`FormeInfo::mount`). En selle, la roue reste fermée : on descend pour changer de forme. Mini sur une
  créature ne marche pas sur les fils (trop lourd).

| Forme | Ouvre | Limite | Donnée par | État |
|---|---|---|---|---|
| Mini (haut) | fissures et tuyaux d'une case, fils | saute moitié moins haut, un coup coûte 2 cœurs | L'Aïeule-Racine (salle `antre`) | jouable |
| Foreuse (droite) | terre meuble, creusée dans tous les sens | lente hors de la terre, ni saut ni attaque | le Ver des conduits | prête dans le moteur, **hors de portée** tant que son gardien n'existe pas |
| Boule (bas) | gouttières (pentes, loopings), battants | n'attaque pas, ne s'arrête pas net | La Reine des sables | prête dans le moteur, **hors de portée** : aucune salle du monde ne la donne (`rooms[].forme`), aucune ne contient ses objets ; à l'essai en mode admin |
| Géante (gauche) | murs et sols fissurés (`cracked_wall`) brisés par son poids, petites créatures écrasées | deux fois la taille de Nova (rien ne passe sous 3 cases), lente, saute peu et une seule fois, ne monte aucune créature | Le Fondeur | prête dans le moteur, **hors de portée** : aucune salle du monde ne la donne ; à l'essai en mode admin |
| Poisson (haut-droite) | nage libre et rapide sous l'eau, sans poids ; remonte les courants (ils ne la portent qu'au quart) ; bondit hors de l'eau | hors de l'eau, de petits bonds lents, aucun second saut ; n'attaque pas | Le Léviathan pâle | prête dans le moteur, **hors de portée** : aucune salle du monde ne la donne ; à l'essai en mode admin |
| Ressort (bas-droite) | un saut chargé très haut (Saut tenu au sol), rebondit d'un mur à l'autre (cheminées) | ne court pas : avance par bonds ; n'attaque pas | L'Horloge sans aiguilles | prête dans le moteur, **hors de portée** : aucune salle du monde ne la donne ; à l'essai en mode admin |
| Ombre (bas-gauche) | passe les grilles et les rideaux de plasma ; aucune créature ne la voit quand elle avance lentement (un boss, si) | ne ramasse rien, n'ouvre aucun coffre, n'attaque pas ; fond au cœur d'une lumière | Le Jardinier renversé | prête dans le moteur, **hors de portée** : aucune salle du monde ne la donne ; à l'essai en mode admin |
| Hélicoptère (haut-gauche) | vole lentement vers le haut (Saut tenu) ; souffle les nuages de poussière ; emporte une caisse au crochet | rotor limité à 3 s de vol (barre « Rotor »), qui revient au sol ; n'attaque pas | Le Berger des lunes | **en jeu depuis la 2.237** : la bergerie de la Mer de nuages (à droite de r7_54) la donne, son gardien battu ; à l'essai en mode admin |

### La Boule

Le moteur n'a **pas de pentes** : `PhysicsWorld` ne connaît que des boîtes droites. « Monte les pentes et les
loopings » est donc tenu par un objet, la gouttière, qui porte la Boule le long d'une ligne.

* **La forme** (`formeConfig`, `Player::stepRoll`) : une boule de 14 px ; sa pointe est le double de la course de
  Nova (300 px/s). Elle met 1,2 s à l'atteindre (`kRollAccel`), roule encore 2,5 s quand on la lâche
  (`kRollFriction`) et freine en 0,7 s quand on pousse à l'opposé (`kRollBrake`) : elle ne s'arrête jamais net. En
  l'air elle ne ralentit presque pas. Un seul saut, court (40 px) ; pas d'attaque ; elle ignore les échelles, ne
  glisse pas, ne s'accroupit pas et ne s'accroche à aucun mur.
* **Le rebond** : un mur touché à plus de 60 px/s la renvoie avec 70 % de sa vitesse (`kBounceMin`,
  `kBounceKeep`) ; plus lentement, elle s'y arrête.
* **Ce qu'elle garde** : les pouvoirs et les montures de Nova, comme toute forme. En selle elle ne roule pas (la
  créature se déplace à sa façon) : aucune gouttière ne la prend, aucun battant ne s'ouvre. Dans l'eau elle nage
  comme Nova. Un coup lui coûte un cœur.
* **La place** : elle tient partout où Nova tient. C'est le retour à Nova depuis un passage d'une case de haut que
  la roue refuse (même règle que Mini).
* **Sur une gouttière** (`Player::stepRail`) : sa vitesse suit son poids le long de la ligne (la moitié de sa
  pesanteur, `kRailGravity`) ; sa poussée n'y ajoute presque rien (`kRailPush`) : une pente se monte **avec de
  l'élan** (au plus 7 cases de haut à pleine vitesse) ou se redescend ; Saut la lâche avec la vitesse acquise ; un
  coup, un dash, un pouvoir de déplacement ou un changement de forme la lâchent aussi. Arrivée au bout, elle
  repart seule dans le sens et à la vitesse que la gouttière lui a donnés (un bout en l'air est un tremplin). Un mur
  posé en travers la renvoie d'où elle vient.
* **Rien ne reste accroché** : la mort, un téléport, un tuyau, un changement de forme et le retour à la balise
  effacent aussitôt l'état du rail (`Player::leaveRail`). La gouttière confirme à chaque pas qu'elle porte encore la
  Boule (`holdRail`) : retirée du monde ou endormie avec sa zone, elle la lâche. **La sauvegarde ne garde que les
  formes gagnées et la forme en cours**, jamais la gouttière : une visite reprise commence au sol, à la balise ou au
  Seuil, comme toujours.
* Affichage seul : la planche tourne à la vitesse de la boule (`chooseAnimation`), un écrasement bref au rebond.
  La gouttière se lit « pas pour moi » quand Nova est elle-même (un trait pâle, en retrait) et comme un chemin quand
  elle est la Boule (métal clair, lumières qui la parcourent) : `GutterEntity::shown`, un tiers de seconde.
  La couronne des 99 vies se pose sur la boule, reste droite et suit Nova entre deux pas (`CouronneEntity::posee`).
* La simulation de la campagne ne change pas (`kSimulationVersion` inchangé) : rien de tout cela ne s'exécute
  sans la forme, et la gouttière qui la porte n'entre dans l'empreinte que pour une joueuse qui possède une forme.

### La Géante

Nova deux fois plus grande (20×44, `formeConfig`), en bronze et fer de forge. Ce qu'elle gagne, elle le doit à son
poids ; ce qu'elle perd, à sa taille.

* **Lente et lourde** : 60 % de la vitesse de Nova, démarre et tourne moins vite ; un saut de 34 px (`kGeanteJump`,
  Nova : 58) sous la même gravité, aucun second saut ; les coups la repoussent moins (40 %) ; son coup porte 1,8 fois
  plus loin et fait deux fois plus mal. Elle grimpe et nage, plus lentement.
* **Les murs fissurés cèdent sous elle** (`CrackedWallEntity::fixedUpdate`) : un `cracked_wall` qu'elle touche par un
  côté ou sur lequel elle se tient (à 1,5 px près, `kGeanteReach`) se brise comme sous une bombe ; sa tête, jamais.
  Nova et les autres formes ne les brisent pas.
* **Les petites créatures sont écrasées** (`Enemy::crushedBy`) : une créature qui la touche, pas plus haute que 55 %
  d'elle (`kGeanteCrush`) et qui n'est pas un boss, meurt d'un coup (dégât de type `GroundPound`, compté pour elle,
  qui casse une garde) et ne la blesse pas. Une créature que son poids ne peut toucher (immunisée, protégée, hors
  d'atteinte), une grande ou un boss la blessent comme Nova.
* **Rien sous 3 cases** : sa taille est vérifiée quand on la prend (`Player::takeForme`) ; sous un plafond plus bas
  qu'elle, la roue la refuse et Nova reste Nova. Elle ne monte aucune créature (`FormeInfo::mount`).
* Planche : les cadres de Nova repeints (`GEANTE_SUIT` : les gris de la combinaison en bronze et fer ; visière,
  écharpe et contour gardés), deux fois plus grands sans flou (`finer`), mêmes clips : `sprites/player/nova_geante.png`,
  cadres de 64×64, pivot [32, 64] (`tools/assetgen/characters/nova_formes.py geante`).
* Elle ne change rien sans elle : sans Géante en jeu, la simulation est la même (preuve : les empreintes de chaque pas
  de trois mondes joués, identiques avant et après).

### Le Poisson

Un petit poisson de 14×10 (`formeConfig`) aux couleurs de Nova : sa visière fait la tête, son écharpe une bande
derrière elle, une nageoire cyan bat à l'arrière.

* **Sous l'eau, elle nage où pointe le stick** (`Player::stepFish`) à 220 px/s (`kPoissonSwim`, Nova : 90 et 70 %
  de sa course), dans les huit directions ; Saut fait monter, comme pour Nova. Sans poids : lâchée, elle reste où
  elle est (Nova coule). Il n'existe pas de limite d'air dans le jeu : la sienne non plus.
* **La surface la retient** à 60 % sous l'eau tant que Saut n'est pas tenu ; Saut tenu, elle sort avec sa vitesse et
  bondit (environ 30 px, plus haut que ses bonds à terre).
* **Les courants** (`current`) ne la portent qu'au quart (`kPoissonCurrent`) : elle remonte un courant de 120 px/s
  que Nova ne remonte pas.
* **Hors de l'eau**, de petits bonds de 14 px (`kPoissonHop`) sous la gravité de Nova, à 40 % de sa vitesse, aucun
  second saut ; un mur ne la renvoie que de côté, jamais vers le haut. Elle n'attaque pas, monte les créatures.
* Planche : `sprites/player/nova_poisson.png` (`tools/assetgen/characters/nova_poisson.py` : cadres de 24×16, pivot
  [12, 16], ses clips `swim` et `hop`, les autres clips de Nova en alias). Le jeu joue `swim` dans l'eau pour toute
  planche qui en a un (affichage seulement).
* Elle ne change rien sans elle : sans Poisson en jeu, la simulation est la même (preuve : les empreintes de chaque
  pas de trois mondes joués, identiques avant et après).

### Le Ressort

Un ressort de 10×18 (`formeConfig`) : trois spires sur une semelle, le casque de Nova en haut, visière et écharpe.

* **Elle ne court pas** (`Player::stepSpring`) : au sol, elle reste où elle est ; le stick la fait avancer par bonds
  de 16 px (`kRessortHop`) à 130 px/s (`kRessortStride`), jamais plus vite. Dans l'air, le stick la dirige.
* **Saut tenu au sol charge son saut** (`FormeState::charge`, dans l'empreinte tant qu'elle charge) : lâché, elle
  bondit de 40 px (`kRessortLow`, une pression brève) à 150 px (`kRessortHigh`, chargé 0,8 s : `kRessortCharge`),
  plus de deux fois Nova ; un saut de ressort se fait en entier (lâcher Saut ne le coupe pas). Pas de second saut.
* **Le méga-rebond** (2.235) : Saut pressé au moment où elle touche le sol — jusqu'à 0,08 s avant, en l'air
  (`kRessortMegaAvant`, `FormeState::springAir`), ou dans les 0,05 s qui suivent le contact (`kRessortMegaApres`,
  `FormeState::springLand` ; tous deux dans l'empreinte tant qu'ils courent) — la renvoie à 210 px (`kRessortMega`),
  bien plus haut qu'un saut chargé à fond. Fenêtre ratée : son saut ordinaire (une pression brève : 40 px ; Saut
  encore tenu : la charge). Seulement par les entrées enregistrées (les pressions de l'`InputFrame`), donc un replay
  rebondit pareil. Un écrasement plus fort puis un étirement de la planche, un anneau de lumière et des étincelles à
  ses pieds, le son du triple saut (affichage seul). Hauteur et fenêtres sont des réglages du site.
* **Un mur la renvoie** : touché en l'air à plus de 60 px/s, elle repart à sa vitesse de l'autre côté avec 40 px de
  hauteur (`kRessortKick`), et vole 0,35 s comme le mur l'a envoyée, stick ignoré (`kRessortFree`). Dans une
  cheminée (jusqu'à environ trois cases), elle monte de mur en mur ; contre un seul mur, elle retombe.
* Elle ne glisse pas le long des murs, ne grimpe pas aux échelles, n'attaque pas, monte les créatures ; dans l'eau,
  elle nage comme Nova.
* Planche : `sprites/player/nova_ressort.png` (`tools/assetgen/characters/nova_ressort.py` : cadres de 16×24, pivot
  [8, 24], ses clips `charge`, `hop`, `wall`, les autres clips de Nova en alias).
* Elle ne change rien sans elle (même preuve que les autres formes).

### L'Ombre

La taille de Nova et ses gestes (saut, course, échelles, montures), en silhouette violette à visière lilas.

* **Elle passe les grilles** (`om_grille`, tag `ShadowPass`) : des barreaux de fer, un mur pour tout le reste (Nova,
  les autres formes, les créatures). Et **les rideaux de plasma** (`power_gate` « shield ») : un mur sans bouclier,
  qui blesse Nova ; l'Ombre les traverse sans dégâts.
* **Lente, personne ne la voit** (`Player::unseen`, `Enemy::sense`) : à 60 px/s ou moins (`kOmbreSneak`), aucune
  créature ordinaire ne la repère, même tout près ; qui l'a déjà repérée la perd au bout de son délai ordinaire.
  Plus vite, on la voit comme Nova. **Un boss la voit toujours.**
* **Elle ne prend rien** (`Player::canTake`) : ni fragment, ni objet du monde, ni sac tombé ; un coffre lui dit de
  reprendre sa forme. Ce qu'elle a laissé l'attend : redevenue Nova, elle le ramasse.
* **Elle fond à la lumière** : au cœur d'une lumière (`light`, la moitié de son rayon), 0,5 s suffit
  (`kOmbreMelt`, `FormeState::melt`, dans l'empreinte tant qu'elle fond) pour qu'elle redevienne Nova. Le halo,
  plus loin, ne lui fait rien.
* Elle n'attaque pas ; dans l'eau, elle nage comme Nova.
* Planche : `sprites/player/nova_ombre.png` (`tools/assetgen/characters/nova_ombre.py` : la planche de Nova, mêmes
  cadres et clips, repeinte en ombre).
* Elle ne change rien sans elle (même preuve que les autres formes).

### L'Hélicoptère

2.235 : ce n'est plus une cabine (18×16) mais **Nova elle-même**, le casque surmonté d'une hélice aux couleurs de sa
combinaison (un mât court, un moyeu qui brille du cyan de son cœur, deux pales gris sombre à pointes cyan qui
tournent). Au sol, debout, l'hélice au ralenti ; en vol, le corps penché vers l'avant, les bras tendus en arrière,
les jambes pliées, l'hélice floue ; en piqué (chute rapide), tête la première. Sa boîte : 12×22 px (la hauteur de
Nova, un peu plus large : ses bras en vol) — ce que Nova passe debout, elle le passe.

* **Elle vole lentement** (`Player::stepRotor`) : Saut tenu, le rotor la monte à 80 px/s (`kHelicoLift`) tant qu'il
  lui reste du vol, 3 s en tout (`kHelicoRotor`, `FormeState::rotor`, dans l'empreinte tant qu'il n'est pas
  reposé). Lâché ou épuisé, elle retombe comme Nova ; **le rotor ne revient qu'au sol**, 1,5 s de vol par seconde
  posée (`kHelicoRest`). La barre « Rotor », sous l'énergie, montre ce qui reste. De côté : 110 px/s, au sol comme
  en l'air. Ni second saut, ni mur, ni attaque ; dans l'eau, elle nage comme Nova.
  2.237 : **Bas tenu arrête le rotor** — Bas + Saut sur une plateforme traversable la fait passer dessous, comme
  Nova, au lieu de la soulever ; et le rotor s'entend en vol (`sounds/helico_rotor.wav`, une boucle tant qu'il la monte).
* **Elle souffle la poussière** (`om_poussiere`) : un nuage solide pour tout le monde, même pour elle au sol. Son
  rotor qui la soulève à 40 px ou moins du nuage (`kHelicoBlow`) pendant 0,4 s (`kHelicoBlowTime`) le dissipe pour
  le reste de la visite.
* **Elle emporte une caisse au crochet** (`carry_block`) : prise comme Nova (Interagir), elle reste au-dessus d'elle
  au sol ; en vol, dès qu'il y a la place sous elle, elle pend à son crochet. Interagir en vol la lâche : elle tombe
  droit, de là où elle pend. Au sol, Interagir la lance comme Nova. Pas de coffre au crochet : la fiche le dit.
* Planche : `sprites/player/nova_helico.png` (`tools/assetgen/characters/nova_helico.py` : le pantin de Nova
  (`nova_rig`) et son hélice, cadres de 32×32, pivot [16, 32] comme les siens ; ses clips `idle`, `run`, `fly`,
  `jump`, `fall`, `dive` (le piqué, joué en chute rapide), `land`, `hurt`, `death`, `respawn`, `victory`, les autres
  clips de Nova en alias).
* Elle ne change rien sans elle (même preuve que les autres formes).

### Les recoins des formes dans toutes les salles (2.243)

`tools/levelgen/outremonde_secrets.py` (`poser(G)`, appelé par `outremonde.py` après tout le reste : coffres, passages
des formes, créatures, Garnir) pose dans les salles ordinaires de toutes les régions (sans type du catalogue) jusqu'à
trois recoins, de formes différentes, dans l'ordre que tire le nom de la salle. Un recoin est un coffret de pierre (sur
le sol, sur une dalle à deux tuiles d'une plateforme fixe, ou creusé dans un massif de roche) ; au pied d'un de ses
murs, ce que sa forme seule passe : une fissure ou un tuyau (Mini), de la terre meuble (Foreuse), un battant précédé de
sa rigole et de son élan (Boule), un mur fêlé loin de toute bombe (Géante), une grille (Ombre), un nuage de poussière
(Hélicoptère : le puits d'air) ; une cuve d'eau à courant (Poisson) ; une dalle hors de portée sous le méga-rebond
(Ressort). Dedans : des éclats, parfois un cœur de cristal. Une salle cachée en reçoit un de plus, coupé par un second
mur d'une autre forme : le secret dans le secret, un cœur au fond.

* Seules les formes qu'un gardien du monde donne reçoivent leurs recoins (aujourd'hui Mini et l'Hélicoptère) ; une forme
  qui arrive avec sa région reçoit les siens à sa livraison, dans les places restées libres. `--secrets-toutes` les pose
  toutes, pour essayer.
* Jamais sur un passage, un objet, une créature (son lieu de naissance ne bouge pas), devant une porte, sous un trou.
* Chaque recoin est un passage (`metadata.outremonde.passages`, `"secret": 1`, `"dans"` pour le secret dans le secret).
  `cosmic_tests "secrets"` : Nova atteint la bouche et rien derrière ; la forme prend tout.
* Livrés (`--freeze`), ils sont écrits dans `outremonde_secrets_livres.txt` et posés de nouveau tels quels.

### Les passages cachés

Un passage qu'une forme seule passe peut être **camouflé** : la prop `camoufle` (booléen, faux par défaut) sur `crevice`
(Mini), `soft_earth` (Foreuse), `om_battant` (Boule), `cracked_wall` (Géante), `om_grille` (Ombre), `om_poussiere`
(Hélicoptère), et sur la rigole de la Boule (`om_gouttiere`). Le générateur (`tools/levelgen/outremonde_secrets.py`) la pose ; dans l'éditeur, c'est la case
« Camouflé (dessiné comme la roche) » de ces objets.

* **À l'œil, c'est de la roche.** `TerrainRenderer::prepare` cuit ses cases avec le terrain, dans la matière, le calque
  et la végétation du solide le plus proche : les tuiles voisines continuent par-dessus (bords, joints, coins), rien ne
  le distingue. L'objet ne se dessine pas tant qu'il est camouflé.
* **La rigole de la Boule** n'est pas un mur : camouflée, elle n'est pas peinte en roche (ce serait mentir sur ce qu'on
  traverse) mais simplement pas dessinée (ni ligne, ni étais, ni lumières) jusqu'à ce qu'une Boule la prenne.
* **Sa forme le trouve** : Mini qui y entre (à 2 px), la Foreuse qui y creuse une case, une Boule qui pousse le battant,
  la Géante (ou une bombe) qui brise le mur, l'Ombre qui se glisse dans la grille, le rotor de l'Hélicoptère qui souffle
  le nuage. Dès lors il se montre et s'ouvre comme avant : `GameRenderer` rend ses cases à la salle
  (`TerrainRenderer::reveal`, les morceaux touchés cuits de nouveau). Pour la visite : à la suivante, il est de
  nouveau caché.
* **Le seul indice** : de temps en temps (toutes les 5 à 9 s, près de Nova seulement), un filet de poussière porté par un
  courant d'air sort de ses côtés ouverts sur la salle (`secret_draught`, `data/effects/effects_extra.json`) ; des
  bulles sous l'eau. Aucune icône, aucun son. La Boussole des secrets s'agite près des salles cachées (`kind: "cachee"`
  dans `metadata.outremonde.rooms`), anciennes ou nouvelles.
* **Rien d'autre ne change** : mêmes collisions, mêmes règles, aucune empreinte (tout est dans `update()`, l'affichage ;
  `LevelEntity::camouflaged()` n'est dans aucun digest). `cosmic_tests "camouflage"` : mêmes empreintes pas à pas avec
  et sans la prop.
* **Les cartes** : une salle cachée n'est ni sur la carte de la pause ni sur la Grande carte tant que Nova n'y est pas
  entrée, même avec la carte de sa région ; ensuite elle s'y montre avec une gemme dorée (contour doré sur la Grande
  carte) et compte dans « Secrets trouvés » (panneau de la Grande carte, par région, sans total).

### Le lot 2 des recoins et les mécanismes des régions (2.244)

**Recoins, lot 2** (`outremonde_secrets.poser_plus`, appelé à la fin de `poser`, d'un monde où le premier lot est posé :
il n'en déplace aucun) : dans chaque salle ordinaire de chaque région, celles des régions de leur propre module et de la
Mer de nuages comprises, jusqu'à trois recoins de plus (deux dans les Nuages, un dans les Racines), **seulement des
formes gagnées dans cette région ou avant** (Mini aux Racines, l'Hélicoptère dès les Nuages, la Boule dès les Sables,
la Géante dès la Forge, la Foreuse dès les Conduits, le Poisson dès les Lacs) : jamais une forme qu'on ne peut pas encore
avoir à cet endroit. Une forme peut revenir deux fois dans une salle. Dans une salle sur trois environ des régions à
module, le premier est un secret dans le secret (des éclats au fond, pas de cœur ; jamais la Boule au fond : derrière la
fente de Mini, sur deux tuiles de haut, elle ne passe pas son battant). Le lot 2 se perche aussi jusqu'à trois tuiles
au-dessus de sa plateforme (`perche_haut` : un simple saut par-dessus les deux tuiles libres ; jamais au-dessous, où Nova
ne descend pas, ni pour la Boule, qui saute trop bas et se perche comme au premier lot), ce qui donne leurs recoins au
grand vide du haut des salles (la Forge au-dessus de sa lave, le ciel). Livré avec le premier (`"lot": 2` dans
`outremonde_secrets_livres.txt`) ; il ne compte pas dans les trois du premier lot.

**L'analyseur et les recoins** (`game/levels/LevelAnalyzer.cpp`, l'analyse seule, pas la simulation) : un `cracked_wall`
est un mur pour qui n'a pas la Géante, sauf si une bombe du niveau l'atteint (le rayon de `BombEntity::blow`) ; un
`current` montant plus vite que la nage, dans l'eau, ne se descend pas (les cuves du Poisson) ; la « combinaison » posée
dans la Forge (`om_objet`) compte comme une combinaison de lave du niveau. Le test « secrets: every nook » parcourt ainsi
tous les recoins jusqu'à la marche en jeu.

**Recoins camouflés (2.245)** (`outremonde_secrets.camoufler`, à la fin de `poser`) : aucun recoin ne se voit à l'œil nu.
Sa barrière (crevice, soft_earth, om_battant, cracked_wall, om_grille, om_poussiere) porte `camoufle: true` (dessinée
comme la roche de la salle, `game/outremonde/Camouflage.h`) ; les pierres de son coffret prennent la matière de la roche
la plus proche de la salle ; la lumière colorée de sa forme est ôtée. Place, ids et collisions ne changent pas : les
recoins livrés sont posés tels quels, puis camouflés comme les nouveaux. Seuls indices : la poussière (ou les bulles) de
ses côtés ouverts et la Boussole des secrets. Les pierres prennent aussi le décor (`decorTop`) de la roche choisie, et la
matière de la région quand aucune roche n'est proche. L'intérieur, qui se verrait de côté, est caché par une façade : un mur
secret (2.174 : un `solid` `collision: false`, `secret: true`, dessiné comme la roche et transparent quand Nova est
derrière) sur chaque chambre, de la roche du coffret, id `facade_<x>_<y>` (aucun `o<N>` ne glisse). La rigole de la Boule
(`om_gouttiere`) porte aussi `camoufle` : elle n'est pas dessinée tant qu'aucune Boule n'y a roulé. 2.249 : la dalle du
Ressort a aussi sa façade (sa récompense, posée dessus et ouverte au ciel, se voyait de partout) : un bloc de roche en l'air,
Nova traverse son dessus et se pose sur la dalle.

**Salles cachées accrochées (2.245)** (`outremonde_secrets.cachees` et `amenager`) : avant les murs, `cachees(G)` demande
à `G.accrocher_cachee(salle, côté)` (session Grand monde) des cases de roche contre le mur ouest ou est des salles de
chaque région, deux par salle voulue (environ une sur deux n'a pas d'entrée) ; huit à la Forge noyée depuis la 2.250
(`CACHEES_DEMANDES_REGION` : la lave contre ses murs n'en laissait entrer que 10 sur 120, 22 depuis). Après les recoins, `amenager` en meuble au
plus 60 par région (30 avant la 2.249) : la case est remplie de la roche de son rang, et un coffret double y est creusé, sa porte au bord de
la roche de l'hôte qui court jusqu'au mur commun (au plus 16 tuiles), Nova au sol devant. Il contient la barrière d'une
forme gagnée dans la région ou avant (camouflée), une chambre d'éclats, la barrière d'une seconde forme (le secret dans le
secret, Mini quand elle peut l'être) et un cœur au fond. Les Racines n'ont que Mini : un seul mur. Une case sans entrée
redevient de la roche, sans fiche : la Boussole ne la montre jamais. Tout ce qui est posé dans la case porte un id à elle
(`G.dans_cachee`) : aucun id du monde ne glisse. Leurs passages portent `"salle"` et leur fiche `"arrivee"` est dans la
chambre la plus profonde. Livrées dans `outremonde_cachees_livres.txt` (`--freeze`) : hôte, côté, id, forme(s), sol et
colonne de la porte ; une salle livrée qui ne retrouve pas sa case ou son entrée arrête le générateur.

**Mécanismes** (`tools/levelgen/outremonde_mecaniques.py`, `poser(G)`, appelé par `outremonde.py` après les recoins) :
dans chaque salle ordinaire d'une région de son propre module, jusqu'à deux petites épreuves posées à côté du chemin,
jamais dessus, qui montent d'une plateforme (ou du sol) vers une corniche d'éclats :

| Région | Mécanismes |
|---|---|
| Mer de nuages | nuages éphémères en escalier (`beat_platform`), colonne de vent (`current` vers le haut) |
| Sables creux | piliers de sable qui s'enfoncent (`moving_platform` `weighted`), dalles de grès qui s'éboulent, escalier au-dessus du sable mouvant (`slow_zone`) |
| Forge noyée | grilles de basalte qui cèdent (`crumble_platform`), corniche sous le pilon (`crusher` au rythme) |
| Conduits | soufflerie (courant montant d'une grille au sol), grilles rouillées qui cèdent, placard à vanne (porte et levier) |
| Lacs du dessous | bulles porteuses qui montent (`bubble`), dalles qui cèdent |
| Régions fermées | les mêmes, à leurs couleurs (`CATALOGUE`, `STYLES`), quand elles s'ouvrent |

* Toujours jouable : une corniche que l'analyse du jeu ne suit pas (vent, éphémères, bulles) est à 8 tuiles au plus de
  son départ (le Triple saut l'atteint aussi) ; cinq tuiles libres sous chaque marche (rien ne coupe une montée) ; rien
  devant une porte, sous un trou, sur une balise, un recoin, un passage des formes ni là où naît une créature.
* Livrés (`--freeze`), ils sont écrits dans `outremonde_mecaniques_livres.txt` et posés de nouveau tels quels.

**Un platforming plus dur** (`tools/levelgen/outremonde_durcir.py`, `poser(G, premier)`, appelé par `outremonde.py` en
tout dernier, après les mécanismes) : dans chaque salle ordinaire de toutes les régions (ni typée, ni cachée), avec son
propre hasard, les branches rapetissent (des sauts plus justes et plus longs), certaines s'effritent, suivent un rythme
ou glissent d'un bord à l'autre de leur ancienne place, et des bandes de pointes coupent le sol libre sous les sauts
(un appui sûr entre deux, une bande jamais plus large que ce qu'un saut franchit). Le dosage (`NIVEAU`) monte avec la
région et la profondeur : les Racines restent abordables (branches un peu plus courtes, bandes de 3), le fond devient
exigeant (branches de 2 tuiles, bandes de 5 à 6 qui ôtent 2 PV, une branche sur deux qui cède, rythme ou glisse).

* Rien n'est ajouté qui porterait Nova plus haut ou plus loin qu'avant : une plateforme reste dans sa place d'avant.
  Les recoins des formes, les mécanismes, les objets gardés, les portes, les trous, les balises, les places livrées et ce
  qui se tient sur une branche ne bougent pas : aucun id livré ne change.
* Chaque salle durcie passe l'accès (`outremonde_preuve.py tout --salles … --acces-seul`) ; une salle qu'une preuve
  refuse va dans `EPARGNEES` et revient à sa version d'avant.
* `python3 tools/levelgen/outremonde_durcir.py mesure data/outremonde` : par région, l'écart moyen des sauts, la largeur
  moyenne des plateformes, les pièges et les tuiles de pointes.

### Les réglages des formes (Admin › Config › Formes de Nova)

Chaque nombre qui règle une forme est un **réglage nommé** (`game/outremonde/FormesReglages.h/.cpp`, la même table
que `server/src/outremondeFormes.ts`) : sa valeur d'origine (celle que le jeu jouait avant : au bit près, aucune
empreinte ne bouge), ses bornes et son nom français (sur le site, `server/site/config.js` `FORME_REGLAGES`). Ce sont
les tailles de boîte, vitesses, hauteurs de saut, contrôle en l'air, recul, portée et dégâts de l'attaque, cœurs
perdus par coup (`formeConfig`, `formeCoups`), et ce que les pas propres aux formes lisent : l'élan, le roulement, le
freinage, les rebonds et les gouttières de la Boule (`stepRoll`, `stepRail`, `GutterEntity`, `FlapEntity`), le creusage
de la Foreuse (`stepDig`), la nage, le courant et la surface du Poisson (`stepFish`, `CurrentEntity`), les bonds, la
charge et les murs du Ressort (`stepSpring`), la discrétion et la fonte de l'Ombre (`Player::unseen`, `stepFormes`),
le rotor, la montée et le souffle de l'Hélicoptère (`stepRotor`, `PoussiereEntity`), l'écrasement et le poids de la
Géante (`Enemy::crushedBy`, `CrackedWallEntity`). Les constantes `k…` de `Formes.h` ne sont plus que leurs origines.

* **Le site** (onglet « Formes de Nova » de Config : une section par forme ; chaque réglage avec son unité, sa valeur
  d'origine, ses bornes et un bouton « Valeur d'origine ») les change : `GET/PUT /site/config/formes` (session du
  site, journal `admin_outremonde_formes`), table D1 `outremonde_formes` (une ligne par réglage changé). Le serveur
  refuse un id inconnu, une valeur hors bornes ou non entière là où il faut un entier.
* **Le jeu** les lit (`GET /api/v1/outremonde/formes`, public : `{"formes": {"mini.largeur": 7, …}}`, au démarrage
  et à chaque changement du tampon de contenu), les garde pour jouer hors ligne
  (`<dossier joueur>/online/outremonde_formes.json`) et ne leur fait pas confiance : un id inconnu ou une valeur qui
  n'est pas un nombre est ignoré, une valeur hors bornes ramenée dedans (`Reglages::set`).
* **Ils font partie de la visite** : à la visite construite ensuite (l'Antichambre comprise, où on les essaie),
  `appliquerReglagesFormes` écrit dans son niveau (`metadata.outremonde.reglagesFormes`) les seules valeurs qui ne
  sont pas leur origine ; le monde qui la joue les relit (`GameWorld::formesReglages()`), et l'empreinte de la
  simulation (`simulationStateHash`) les compte dès qu'une diffère. Une visite rejouée depuis son niveau et ses
  entrées reprend donc exactement les mêmes valeurs ; une visite déjà commencée garde les siennes.

### Ce que Mini ouvre dans le monde

`tools/levelgen/outremonde_formes.py`, appelé à la fin de `outremonde.py` (rien de ce qui existait ne bouge,
aucun identifiant ne change) :

* des **cages** de pierre posées dans des salles (la première au Seuil, avec un bout de tuyau) : des fragments
  que Nova voit sans pouvoir les prendre ;
* des **recoins** creusés dans la roche derrière le mur de certaines salles : une fissure ou un tuyau d'une
  case au ras du sol, une petite salle au bout (fragments, un cœur de cristal dans les deux premiers tuyaux),
  parfois un **fil** tendu au-dessus d'une fosse de pics. Chaque recoin est une salle cachée de plus
  (`kind` `cachee`, `acces` `mini`, identifiant `recoin_<x>_<y>` compté depuis le Seuil).

Les passages livrés sont **figés** dans `tools/levelgen/outremonde_formes_livres.txt` (creusements, objets, salles
cachées) et refaits tels quels à chaque génération : le monde peut grandir sans les déplacer, les sauvegardes
nomment ce qu'il y a derrière. Les **six cases des recoins sont réservées** (`r4_0`, `r-4_1`, `r-5_2`, `r6_2`,
`r6_5`, `r4_6`, comptées depuis le Seuil) : une salle posée dans l'une d'elles avalerait le recoin, le générateur
s'arrête donc (« cell … is kept for the delivered recoin ») et `outremonde_essai.py` compte ce refus comme attendu. Une salle
redessinée n'ouvre ni porte ni trou et ne pose rien devant une entrée ou une cage. Sans ce fichier ils sont tirés ;
`outremonde.py --freeze` l'écrit à la sortie qui les livre et inscrit leurs identifiants dans
`outremonde_kept.txt`. Ne jamais le retoucher à la main.

**Les salles ajoutées ensuite** peuvent recevoir leurs propres recoins, tirés par `outremonde_formes.py`
(`_draw_more`) après les passages livrés, qui ne bougent pas :

* le lot d'une salle **ne dépend que d'elle** (son identifiant, sa région), jamais de l'ordre ni du nombre des autres
  salles : si elle tire un recoin (`PART`, la part des salles de sa région), le style par lequel elle commence parmi
  ceux de sa région (`STYLES`), le mur qu'elle essaie d'abord. Un recoin par salle au plus, derrière le mur à hauteur
  de son sol, dans la moitié de la case vide qui est de son côté (deux salles de part et d'autre d'une case ne se
  gênent pas). Seulement les salles ordinaires (`kind` `salle`) ;
* une région absente de `STYLES` ne reçoit **rien** : c'est le cas des Racines (leurs nouvelles salles n'ont aucun
  recoin tant que le propriétaire du monde ne le demande pas). Les Conduits : tuyau, terre, fissure, tuyau, fil,
  terre ; une salle sur deux tire ; six recoins au plus dans la région, ceux déjà livrés comptés (`PLAFOND` : les
  salles sont prises dans l'ordre de leur propre rang, une salle au-dessus du plafond est dite) ;
* la **« terre »** est le recoin de la Foreuse : son entrée est de la terre meuble de deux cases de haut à travers le
  mur (Nova et Mini rencontrent un mur), des éclats derrière ; elle n'est posée que si une salle du monde donne la
  Foreuse (`rooms[].forme`), sinon la salle passe à son style suivant ; sa salle cachée dit `acces` `foreuse` ;
* ni cœur de cristal (le monde a ses dix) ni **cage** : les créatures d'une salle bâtie par un type marchent sur
  tout son sol, une cage n'y trouve pas de place (essayé) ;
* chaque case prise est **imprimée** (« formes: recoin en rX_Y (style, forme) contre salle ») ; une case que le monde
  veut garder libre va dans `EXCLUES` ;
* ce qui se tient devant le mur appartient à la salle : tant qu'elle n'est pas livrée, un meuble qui change peut lui
  faire perdre ou gagner son recoin. Au `--freeze` de sa livraison, les recoins rejoignent le fichier livré **à la
  suite** des anciens (`livraisons` y compte les livraisons couvertes : une salle livrée sans recoin n'en reçoit
  plus), sont ensuite rejoués comme eux, et leur case est gardée comme les six premières.

Ce tirage est **inactif** tant que `outremonde.py` ne passe pas l'âge des salles (`age=age`) à
`outremonde_formes.lay` : la décision est celle du propriétaire du monde, à l'ouverture des Conduits. `python3
tools/levelgen/outremonde_formes_essai.py` l'essaie sur des copies (rien n'est écrit dans le dépôt) : monde
d'aujourd'hui identique à l'octet, rien pour les Racines avec les réglages du dépôt, passages livrés inchangés, mêmes
recoins pour une salle quand on retire les autres, plafond, exclusions, terre meuble seulement avec la Foreuse, gel
puis rejeu identique, case gardée après le gel.

`metadata.outremonde.passages` liste chaque passage (`forme`, `kind`, `mouth` : où Nova se tient devant,
`dir` : le sens d'entrée, `rect` : ce qui est derrière). La forme donnée par une salle est écrite sur la
**salle** (`rooms[].forme`), jamais sur l'identifiant du gardien : remplacer la créature ne change rien.

### Les objets (propres à l'Outremonde, jamais dans l'éditeur)

Déclarés par `outremonde::declarerFormes` à côté de ceux de l'étape 2 (`EntityFactory`), **absents** de la palette,
de `ObjectTypes` et de `server/src/objectTypes.json` : aucun niveau de joueur ne peut en contenir, et un jeu de mêmes
règles qui ne les connaît pas ne rencontre jamais un monde différent. Le serveur refuse un niveau de la communauté dont
le fichier, édité à la main, en contient un (`crevice`, `wire`, `soft_earth` ou un type `om_*` :
`server/src/community.ts`, `uploadPackage`, « ce niveau contient un objet réservé à l'Outremonde » — à l'envoi seulement :
`inspectPackage`, qui relit aussi les paquets déjà publiés, n'en dit rien). Dans un niveau ordinaire, où Nova n'a aucune
forme, ce seraient un mur, rien du tout et un bloc plein. Le détecteur de chemins (`LevelAnalyzer`) compte la fissure
et la terre meuble comme des murs et ignore le fil : il mesure les chemins de Nova elle-même. Un `crevice` plus haut
que large se dessine debout ; `soft_earth` se découpe en cases de 16 px. Les deux objets de la Boule portent un type
en `om_` (le serveur les refuse donc déjà) ; le détecteur de chemins compte le battant comme un mur et ignore la
gouttière.

| Objet | Rôle |
|---|---|
| `crevice` « Fissure » / « Tuyau étroit » (`style` `fissure` ou `tuyau`) | passage d'une case : solide pour tout le monde, sauf Mini |
| `wire` « Fil » | plateforme que seule Mini sent sous ses pieds |
| `soft_earth` « Terre meuble » | solide ; la Foreuse y entre et s'y déplace à 150 px/s sans gravité, chaque case touchée reste creusée pour tout le monde |
| `om_gouttiere` « Gouttière » (`style` `pente`, `looping` ou `quart`, `flip` : la pente — ou le quart de pipe — monte vers la gauche ; `vitesse_min` pour un looping) | ni mur ni sol pour personne : une ligne en travers de son rectangle qui porte la Boule seule. `pente` : du bas d'un côté au haut de l'autre, 8 px à plat à chaque bout (le haut arrive au ras du bord supérieur du rectangle : y poser la corniche). `looping` : le long du bas, un tour d'anneau haut comme le rectangle, puis la suite du bas. Elle prend une Boule qui roule ou retombe sur sa ligne (partout sur une pente, aux deux bouts plats d'un looping). Un looping de 6 cases de haut demande ~256 px/s au pied (`GutterEntity::ringSpeed`, 85 % de la pointe) : sans cet élan, elle ressort par où elle est entrée. `vitesse_min` (px/s, 0 : aucune) : une Boule entrée dans l'anneau moins vite que cela le lâche dans sa moitié haute et retombe (`GutterEntity::holds` : sa vitesse et la hauteur montée, v² + 2 g h, comparées à `vitesse_min`²) ; plus vite, elle fait le tour et ressort avec son élan. `quart` (les parcours) : un quart de pipe, le long du bas puis un quart d'anneau jusqu'à son côté droit (gauche avec `flip`), qui la lance droit vers le haut et la reprend quand elle retombe dessus (prise partout le long de sa ligne, partie raide comprise). Pour Nova et les autres formes, c'est un décor qu'elles traversent : rien où se poser, rien où se coincer. Garder le rectangle libre de murs |
| `om_battant` « Battant » | un mur pour tout le monde (Nova, son dash, les créatures) ; une Boule qui arrive dessus à 240 px/s ou plus (`kFlapSpeed`, 80 % de sa pointe) le pousse et passe, dans un sens comme dans l'autre ; il retombe 0,25 s après son passage, **une fois la place libre** : il attend tant qu'un joueur, une créature ou un bloc poussé s'y trouve (il n'enferme et n'écrase personne) ; un compagnon n'a pas de corps, un battant refermé ne le retient pas. Prévoir de chaque côté la place de l'élan (~8 cases de plat depuis l'arrêt). C'est le passage que **seule** la Boule ouvre, et seulement lancée |
| `om_grille` « Grille » | des barreaux de fer de haut en bas, par cases de 16 px : un mur pour tout le monde (Nova, les autres formes, les créatures) ; l'Ombre passe entre ses barreaux (tag `ShadowPass`). C'est le passage que **seule** l'Ombre ouvre |
| `om_poussiere` « Nuage de poussière » | un mur de poussière épaisse, par cases de 16 px : solide pour tout le monde ; le rotor de l'Hélicoptère qui la soulève tout près (40 px) pendant 0,4 s le dissipe pour le reste de la visite. C'est le passage que **seul** l'Hélicoptère ouvre |

**Les parcours de la Boule** (objets de l'éditeur, pour tous : [LEVEL_FORMAT.md](LEVEL_FORMAT.md), « Les parcours »)
: la surface rebondissante inclinable (`bounce_slope`), qui rend l'élan selon son angle et sa restitution, et le turbo
orienté (`boost_pad` + `angle`), avec le looping à `vitesse_min` et le quart de pipe de la gouttière ci-dessus. Chaque
forme y réagit à sa façon (`surfaceFeel`) : la Boule rend tout son élan, Nova fait un rebond simple, la Géante (lourde)
et la Foreuse moins, la Mini (légère) et le Ressort plus. `tests/test_surfaces_formes.cpp` passe en revue chaque surface
(plateformes mobiles, nuages lestés, tapis, rebonds, plateformes fragiles et au rythme) avec chaque forme.

Dessins : `sprites/objects/outremonde_formes.png` (`tools/assetgen/environment/outremonde_formes_art.py`) ;
planches de Nova : `sprites/player/nova_mini.png`, `nova_foreuse.png`, `nova_geante.png`
(`tools/assetgen/characters/nova_formes.py`).
La Boule a ses propres scripts, qui n'écrivent que des images neuves : `sprites/player/nova_boule.png`
(`tools/assetgen/characters/nova_boule.py` : cadres de 20×20, pivot [10, 20], ses clips `roll` et `bounce`, les autres
clips de Nova en alias) et `sprites/objects/outremonde_boule.png`
(`tools/assetgen/environment/outremonde_boule_art.py` : rail, lumière du rail, jambe de force, battant, charnière).
Le Poisson, le Ressort, l'Ombre et l'Hélicoptère aussi : `sprites/player/nova_poisson.png`, `nova_ressort.png`,
`nova_ombre.png`, `nova_helico.png` (`tools/assetgen/characters/nova_poisson.py`, `nova_ressort.py`, `nova_ombre.py`,
`nova_helico.py`), `sprites/objects/outremonde_ombre.png` (`tools/assetgen/environment/outremonde_ombre_art.py` :
grille, linteau, reflet qui descend un barreau) et `sprites/objects/outremonde_helico.png`
(`tools/assetgen/environment/outremonde_helico_art.py` : cases de poussière qui tournent, bouffées arrachées).

**Versions ×2 / ×4** (docs/ASSET_OVERRIDES.md § 8) : ces scripts acceptent `--scale 2|4 --out DOSSIER` et
écrivent l'image seule sous `DOSSIER/sprites/…` (cadres, pivots et clips restent ceux du ×1 ; rien n'est installé :
elles se proposent par le site). Parchemin et objets : redessinés à cette taille. Mini ×2 : le cadre de Nova
lui-même ; Mini ×4, Foreuse, Géante, Boule, Poisson, Ressort, Ombre et Hélicoptère : les mêmes pixels affinés (escaliers arrondis), jamais floutés.

### Comment c'est fait

* Tout passe par les **entrées enregistrées** : la commande « Roue des formes » est un bit de plus de
  l'`InputFrame` (`kFormBit`, après les 21 actions), posé seulement pendant une visite de l'Outremonde ; la
  souris ne fait qu'écrire ce bit et une direction dans les images suivantes (`ui/screens/OutremondeFormes.cpp`) :
  bit tenu tant que la roue reste ouverte, direction de la forme sous le pointeur ou cliquée (bit **appuyé de
  nouveau** pour le centre), et relâchement seulement quand l'état de la simulation montre cette forme pointée
  (`FormeState::point`) — un pas que le monde ne joue pas (arrêt d'impact) ne perd donc rien. Les pas sans
  direction (`FormeState::idle`, 24 pas) font partie de l'état et de son empreinte.
* Un fichier de replay ne garde que les 21 actions : le bit de la roue n'en ressort jamais. Une visite n'est pas
  enregistrée (pas de classement) ; le jour où elle le serait, le masque de `ReplayData` devra s'élargir.
* Les touches des pouvoirs : dans l'Outremonde, « Roue des formes » compte parmi les commandes réservées
  (`powerKeyScope`) — un pouvoir réglé sur sa touche n'en a pas, et l'écran des touches dit « la commande l'emporte ».
  À chaque arrivée, un message nomme ce pouvoir — s'il est trouvé, et pour l'appareil en main (clavier ou manette) —
  et renvoie à « Pause › Touches de ce niveau » (`GameScene::outremondeKeysAvis`) ; les touches que le jeu propose ne tombent jamais sur celles de la roue.
* Un cœur de cristal pris au-delà des dix (les deux derrière les tuyaux, une fois les sept autres pris) donne
  une vie, avec son message (`Partie::regleCoeurs`, comme quatre fragments).
* Une sauvegarde ne possède que les formes qu'une salle du monde donne (`formesOffered`) : « foreuse » écrit à la
  main n'est pas cru tant qu'aucune salle ne la donne.
* `Layout::roomAt` rend la plus petite salle qui contient le point : la fosse d'un recoin est le recoin, pas la
  salle voisine. Un rayon (`PhysicsWorld::raycast`) ne s'arrête pas sur un fil.
* Une forme remplace la configuration de Nova (taille, vitesses, saut : `formeConfig`), filtre ce qu'elle peut
  faire et ce qu'elle traverse (`ColliderTag::MiniPass`, `LightOnly`, `Soft`). Code : `game/outremonde/Formes.*`,
  `FormesEntities.*`, `FormesMonde.*`.
* Un joueur qui ne possède aucune forme — toute la campagne, les raids, la coop — n'exécute rien de tout
  cela : versions de simulation et empreintes inchangées.
* Sauvegarde, clé `formes` (absente tant qu'aucune forme n'est gagnée ; absente, abîmée ou nommant une forme
  inconnue : état de départ) :

```json
"formes": {"owned": ["mini"], "current": "mini"}
```

  Les formes gagnées sont aussi recomptées à chaque arrivée d'après les gardiens vaincus (`taken`) : une
  sauvegarde d'avant l'étape 3 où L'Aïeule-Racine est déjà battue reçoit Mini.

Vérifications : `./build/bin/cosmic_tests "formes"` (sauvegarde, commande et anciens réglages, roue rejouée à
l'identique, saut et dégâts de Mini, fissure / fil / terre meuble, récompense de l'antre, et pour **chaque
passage du monde** : Nova atteint l'entrée, ne prend rien, Mini prend tout et ressort ; la roue recentrée, les
images écrites par la souris rejouées à l'identique, la pause, la selle, la Plume du phénix dans un tuyau et sur
un fil, le cœur de trop, la touche réservée ; et dans le vrai jeu, à la souris seule : pastille, roue, disque).

## Le vif et les armures

Battre des créatures et visiter des salles remplit une barre ; chaque barre pleine donne un **vif**. Les vifs
forgent et réparent une **armure** : des plaques qui tournent autour de Nova et prennent un coup à la place d'un
cœur. Rien dans le monde ne l'exige : aucune porte, aucune salle, aucun gardien.

### Gagner des vifs

| Ce que fait le joueur | Points |
|---|---|
| Battre une créature ordinaire | sa valeur (`score` dans ses données), avec l'usure ci-dessous |
| Battre une espèce pour la première fois | +300, une fois par espèce |
| Entrer dans une salle neuve | +100, une fois par salle (le Seuil ne paie pas) |
| Battre un gardien | sa valeur (L'Aïeule-Racine 5 000, le Ver des conduits 6 000), une seule fois |

* Peu importe qui a donné le coup (épée, pouvoir, bombe, piège) : une créature paie si elle tombe dans la salle de
  Nova ou dans une salle voisine, coin compris.
* Ne paient rien : une créature appelée par une autre, née d'une division ou disparue avec son maître, apprivoisée, ou
  qui explose toute seule.
* **L'usure** : les 3 premières victoires sur une espèce paient plein tarif, les 3 suivantes la moitié, ensuite
  1 point. Une salle neuve, ou vingt minutes de jeu (la pause ne compte pas), reposent d'un cran les deux espèces
  les plus lasses. Un message l'explique la première fois.
* **Le prix d'un vif** : 200, 300, 400 puis 500 points pour les quatre premiers, 600 pour tous les suivants. Il dépend
  des vifs gagnés depuis le début : dépenser ne change jamais un prix.
* La réserve s'arrête à 999 : la barre reste pleine, et les points gagnés pendant ce temps ne comptent pas.
* La barre est sous le bloc des vies : la goutte et la réserve, 24 traits, les plaques, le dernier gain (brillant au
  plein tarif, pâle à la moitié, gris à 1 point). Elle apparaît au premier point gagné et s'écarte seule des autres blocs.
* Trois avis ne sont donnés qu'une fois : une espèce est lasse, la réserve est pleine, la première armure peut être
  forgée. Ils attendent que les messages soient visibles (ni « Mode concentré », ni roue des formes ouverte, ni film, ni
  titre à l'écran).

### Dépenser

Pause, onglet « Sac », ligne « Armure », **à 3 tuiles au plus d'une balise allumée** (la balise portable ne compte
pas). Plus loin, tout se regarde et le panneau dit pourquoi rien ne se fait.

| Usage | Prix |
|---|---|
| Forger la première armure, avec sa première plaque | 4 vifs |
| Forger l'autre | 8 vifs |
| Deuxième plaque | 15 vifs, versés un par un |
| Troisième plaque, la dernière | 40 vifs, versés un par un |
| Réparer toutes les plaques | 1 vif |
| Changer d'armure | gratuit, ne répare rien |

* Les plaques appartiennent à Nova, pas à l'armure : une armure neuve se porte aussitôt avec les mêmes.
* Une balise allumée pendant la visite répare gratuitement, une fois. La balise de l'arrivée ne répare pas (on peut y
  forger) ; celle du Seuil non plus, de toute la visite, quand la visite commence au Seuil.

### Les coups

* L'ordre des protections : l'instant sans danger après un coup, le Bouclier, la monture, la plaque, les cœurs, la
  Plume du phénix. Une plaque prend 1 dégât, le reste continue ; un coup entièrement pris repousse Nova et la
  laisse 1,5 s sans danger, comme un autre.
* Mini n'a qu'**une** plaque, qui prend son dégât avant qu'il ne soit doublé. Brisée, Mini n'en a plus jusqu'à une
  réparation, même en changeant de forme entre-temps. Sous cette forme, la barre assombrit les plaques qui ne la
  protègent pas et le panneau le dit en une phrase.
* La lave, les liquides mortels et une chute hors du monde ignorent l'armure.
* Une vie perdue, la dernière vie, « Recommencer », quitter : rien du vif n'est perdu, et les plaques brisées restent
  brisées.

| Armure | Quand une plaque se brise (une fois par coup) |
|---|---|
| **La Ramure** | un souffle part de l'endroit du coup, repousse les créatures à 3 tuiles et les arrête, attaque coupée, le temps du recul (0,2 à 0,5 s). Au moins une tuile de recul : celles du bord finissent jusqu'à 4 tuiles. Aucun dégât ; sans effet sur les gardiens ni les créatures fixes |
| **La Rancune** | la créature qui a frappé est marquée 8 s : battue pendant ce temps, elle rend une plaque. Un gardien : 8 coups pendant ces 8 s, puis aucun gardien n'est marqué pendant 20 s ; un même geste ne compte qu'une fois. Jamais une créature appelée, ni un pic. Une seule marque à la fois : si la créature marquée brise une autre plaque, les coups déjà comptés restent et les 8 s repartent ; si c'est une autre, la marque passe à elle |

### Dans le code du vif

| Fichier | Rôle |
|---|---|
| `game/outremonde/Vif.h`, `Vif.cpp` | les nombres, le calcul des vifs, la sauvegarde (`Vif`), et les règles : les méthodes du vif de `Partie` y sont écrites |
| `game/outremonde/VifDessin.*` | les plaques, les effets et les grains autour de Nova |
| `ui/screens/OutremondeVifHud.*` | la barre |
| `ui/screens/OutremondeArmure.*` | le panneau « Armure » |
| `tools/assetgen/outremonde_vif.py`, `outremonde_armures.py` | les dessins |

* Le monde n'appelle le vif que derrière `GameWorld::outremonde` : une créature battue (`onEnemyKilled`), un coup
  porté (`noteEnemyDamaged`), un coup reçu (`Player::hurt`), la fin du pas (`Partie::apresPas`, dernière ligne). La
  campagne, les raids et la coop ne changent pas : `kSimulationVersion` et les empreintes non plus.
* `GameWorld::hurtEnemyUid()` dit qui frappe pendant un coup (le tireur, pour un tir).
* Un avis donné une seule fois attend dans `Partie::avisGardes()` ; `GameScene::outremondeVifAvis` le montre.
* Sous le panneau et dans la boutique, le monde est arrêté et les messages ne vieillissent pas : une réponse y remplace la
  précédente (`Partie::repondre`), sans quoi quinze vifs versés laisseraient quinze messages empilés.
* `Partie::refusVif` juge un ordre ; le panneau appelle la même fonction pour dire ce qui manque.

### La clé `vif` de la sauvegarde

```json
"vif": {"points": 11400, "depenses": 19, "armures": ["ramure"], "portee": "ramure", "verses": 15,
        "entieres": 2, "mini_brisee": false, "especes": {"radicelle": 3}, "repos": 5120,
        "payes": ["r1_3", "gardien_1888_4448"], "dits": 1}
```

* `points` : gagnés depuis le début (10 millions au plus) ; `depenses` : les vifs dépensés, jamais plus que gagnés ;
  `verses` : vers la 2e plaque (15) puis la 3e (55 en tout) ; `entieres` : les plaques entières ; `especes` : l'usure
  de chaque espèce battue (0 à 6) ; `repos` : les pas joués vers le prochain repos ; `payes` : les salles et les gardiens déjà
  payés ; `dits` : les messages donnés une seule fois.
* Écrite à chaque sauvegarde ; chaque valeur est ramenée dans ses bornes à la lecture. Absente ou abîmée : le vif
  commence à zéro, puis les salles déjà visitées et les gardiens déjà battus sont payés une fois (20 vifs pour qui
  a tout vu des Racines).
* Ce qu'une version plus récente y aura ajouté est gardé tel quel : les sous-clés inconnues, et dans `armures` les noms
  inconnus (16 au plus, de 32 caractères au plus). Une armure inconnue ne se voit pas et ne se porte pas ici (`portee`
  revient à une armure connue, ou à rien), mais ses plaques restent à Nova.

## La base (étape 4)

Un **terrain** au Seuil, tout à gauche contre le mur, à aménager avec des meubles. La **Brocante**, à droite de la
trappe, les vend.

* **Le terrain** : une grille de cases de 24 pixels, 8 × 4 au départ, 16 × 7 au plus (cinq tailles ; l'agrandissement
  par un plan de la base, donné par chaque gardien vaincu). Ses dalles et sa borne montrent
  jusqu'où il va.
* **Premier passage** : la première fois que Nova marche sur son terrain, une phrase dit à quoi il sert (« Ta base :
  achète des meubles à La Brocante, juste à droite, puis pose-les ici avec « Aménager ». »). Elle n'est dite qu'une
  fois (clé `vu` de la base, écrite aussitôt), et jamais sur un terrain déjà meublé.
* **Aménager** : Interagir sur le terrain (là où aucun meuble ne s'utilise) ouvre l'écran de pose, le monde attend
  dessous. À la **borne** (le bout droit du terrain), c'est toujours « Aménager », même devant un meuble : un sol
  rempli de meubles utiles (fontaine, lit, vitrine, deux coffres : les 8 cases du départ) garde ainsi son entrée. **Haut tenu**, un objet rapide choisi et sans meuble devant Nova, la main s'efface : Haut + Interagir reste
  l'objet rapide, sur le terrain comme ailleurs (Haut doit être tenu un pas avant Interagir). On choisit un meuble du sac puis une case : il **tombe** jusqu'au sol ou sur un autre meuble (une case
  occupée vise le premier rang libre au-dessus) ; deux meubles ne se chevauchent jamais, aucun ne sort du terrain
  (« Pas la place ici. »). Seul le **décor** (lampe, plante, tapis, statue…) s'empile : ce qui s'utilise (coffre,
  lit, fontaine, vitrine, établi…) se pose **au sol**, où Nova l'atteint (« Ce meuble se pose au sol, pas sur un
  autre. ») ; **un seul lit** par terrain. Un meuble posé se **prend** (une pression), puis se déplace vers une autre
  case ou revient dans le sac par le bouton **« Ranger dans le sac »** ; ce qu'il portait tombe. Les avis de l'écran
  ne laissent pas de bulle dans le monde. Les meubles ne sont pas solides : Nova passe devant.
* **Les coffres de la base** : en bois (12 cases), en fer (24), en cristal (48). Interagir devant un coffre posé ouvre
  son écran : ses cases et celles du sac, un objet puis sa case d'arrivée (déplacer, empiler, échanger), « Trier le
  coffre », « Trier le sac ». Ce sont les conteneurs de l'étape 2 : les mêmes ordres 2 et 3, conteneur 1. Un coffre qui
  contient quelque chose ne se range pas (« Vide d'abord ce coffre. »). Le **coffre lié** partage un seul contenu de
  12 cases entre tous les coffres liés (il marche, mais ne peut pas encore se trouver).
* **La Brocante** : Interagir devant l'étal ouvre l'écran d'achat de l'étape 2 (ordre 4). Elle ne montre que ce qui
  marche : aujourd'hui le coffre en bois, le coffre en fer, le lit, la vitrine, la fontaine, la lampe et la plante en pot.
  Un second lit n'est pas vendu (un seul se pose).
* **La revente** : quand le sac porte un objet que la Brocante rachète (un trésor à `revente`, dès qu'il est
  `pret`), son écran montre « Vendre » : une pile choisie, puis « Vendre un », « Vendre la pile » ou « Tout
  vendre » (ordre 20). Les éclats d'une vente vont dans la bourse sans compter pour une vie (ils ne sont pas
  « ramassés »). Aujourd'hui aucun trésor ne se trouve encore : le bouton ne paraît donc pas.
* **Les gardiens** : un gardien vaincu donne, une seule fois, une **statue**, un **plan de la base** et son
  **trophée** — aussi à qui l'avait vaincu avant cette version (lecture de `taken` au début de la visite). Sac
  plein : rien n'est donné à moitié, la récompense attend et arrive dès que deux cases sont libres (retentée à
  chaque pas, `Base::retenter` — cases prêtées par un compagnon comprises). Le plan, dans l'écran « Ta base » :
  « Agrandir le terrain » (ordre 23), jusqu'à 16 × 7. La **vitrine** (à la Brocante) montre le trophée dès qu'il
  y en a un ; Interagir devant elle (« Regarder ») dit combien elle en expose.
* **La fontaine** : Interagir devant elle (« Boire ») remet tous les cœurs. **Le lit** : Interagir devant lui
  (« Dormir ») en fait l'endroit où Nova revient (une vie perdue, « Recommencer », la visite suivante), à la place
  de la dernière balise, **tant qu'elle ne se lève pas** : Interagir de nouveau devant le lit (« Se lever ») ou le
  ranger rend le retour à la dernière balise. Les balises touchées n'y changent rien. Une balise portable posée
  passe avant le lit, une fois (le lit le dit). L'aide de « Recommencer », dans la pause, dit où l'on revient
  (balise portable, lit ou dernière balise). Une pierre de retour
  et « Plus de vies » mènent toujours au Seuil. Ces deux gestes sont des pressions d'Interagir, donc dans les
  entrées : aucun ordre de plus.
* **L'établi** (2 × 1, à la Brocante, 150 éclats) : Interagir devant lui (« Fabriquer ») ouvre l'écran « L'établi » :
  une ligne par recette, celle choisie montre ce qu'il faut et ce que le sac en porte, puis « Fabriquer »
  (ordre 21, `a` = rang de la recette dans `recettes()`). Le monde revérifie tout : Nova devant un établi posé,
  recette ouverte, matériaux et éclats dans le sac (pas dans les coffres), place pour le produit une fois les
  matériaux partis ; sinon rien ne bouge et l'établi dit pourquoi. Une recette est **ouverte** quand son produit et
  tous ses matériaux marchent dans cette version (`pret`) ; les autres sont montrées **fermées**, avec la région
  qui donnera le matériau (« Pierre de lune : 6 — viendra de : Archipel des lunes »), sans pouvoir être demandées —
  elles s'ouvrent d'elles-mêmes quand le matériau devient `pret`. L'établi frappe deux secondes après une
  fabrication (affichage seulement).

  | Recette | Il faut | Aujourd'hui |
  |---|---|---|
  | Tapis | 3 Bois flotté | ouverte |
  | Coffre en bois | 6 Bois flotté + 20 éclats (100 à la Brocante) | ouverte |
  | Coffre en fer | 4 Bois flotté + 6 Pierre de lune | fermée (Archipel des lunes) |
  | Poche de sac | 3 Pierre de lune + 4 Soie de poussière | fermée (Archipel, Galeries) |
  | Coffre en cristal | 4 Bois flotté + 12 Cristal brut | fermée (Galeries, Cité) |
* **La serre** (3 × 2, dans un coffre des Racines suspendues) : pas d'écran, tout se fait par Interagir devant elle,
  donc par les entrées. « Planter » : une **graine de vie** du sac va en terre (trois au plus). Chaque graine donne
  une fiole de soin toutes les **20 minutes de jeu** : `kSerrePas` = 144 000 pas de la simulation joués dans
  l'Outremonde (`Base::pousser`, à chaque pas de la visite) — jamais l'horloge de l'ordinateur ; le monde arrêté
  (pause, écrans) ne compte pas. Une graine mûre attend (une fiole en attente au plus par graine) : « Cueillir »
  donne les fioles que le sac peut prendre, la graine reste et repart de zéro. Sinon « Regarder » dit le temps
  restant. Rien ne pousse si la serre n'est pas posée ; rangée, elle rend ses graines au sac (leur pousse est
  perdue). La serre montre une plante par graine, à son stade (quatre stades).
* **Ce qui est allumé** (choix du joueur, 23 décembre 2026) : la Brocante vend l'**établi** (150) et le **Bois
  flotté** à l'unité (15 éclats, un appui par morceau, l'étal reste ouvert) ; le tapis et le coffre en bois se
  fabriquent donc dès maintenant. Le coffre fabriqué avec du bois acheté coûte 6 × 15 + 20 = 110 éclats, contre 100
  tout fait : trouver le bois reste le bon plan (le bois ramassé arrive avec les salles nouvelles). **Aucune boucle
  ne rapporte d'éclats** : la Brocante ne rachète que les trésors (`revente`), qui ne s'achètent ni ne se
  fabriquent ; ni le bois, ni un meuble fabriqué ne se revendent (test « the game as delivered »).
* **Ce qui attend** : la **serre** et la **graine de vie** ne sont pas `pret` tant que la serre ne se trouve pas dans
  le monde (un coffre des Racines suspendues, avec l'agrandissement) : la Brocante ne montre pas la graine, rien
  n'est annoncé. Pour ouvrir : `pret` à vrai sur `serre` et `graine` dans `objets.json` (les tests jouent déjà ce
  catalogue-là). Pour changer le prix du bois ou le retirer de l'étal : sa ligne dans `objets.json` (`prix`) et
  dans les `articles` de la Brocante.
* Tout passe par les entrées : l'écran appelle `GameScene::outremondeOrder`, le monde revérifie tout (Nova sur le
  terrain, meuble dans le sac, place libre, sac non plein) ; un ordre impossible ne fait rien.

| Meuble | Cases | Ce qu'il fait | Aujourd'hui |
|---|---|---|---|
| Coffre en bois, en fer, en cristal | 1 × 1 | 12, 24, 48 cases de stockage | bois et fer : à la Brocante ; à l'établi : bois (recette prête), fer et cristal (recettes fermées) |
| Coffre lié | 1 × 1 | un contenu commun à tous les coffres liés | marche, introuvable pour l'instant |
| Lampe (1 × 2), Plante en pot (1 × 1) | | décor (la lampe éclaire) | à la Brocante |
| Tapis | 2 × 1 | décor | à l'établi |
| Lit (2 × 1), Fontaine (2 × 2) | | réapparition à la base, tous les cœurs | à la Brocante |
| Vitrine (2 × 2), Statue (1 × 2) | | trophées des gardiens vaincus, décor | vitrine : à la Brocante ; statue : un gardien vaincu |
| Niche des compagnons (2 × 1) | | Interagir (« Appeler ») : change de compagnon, donne un rôle par un collier (étape 5) ; les compagnons éclos qui ne suivent pas Nova y dorment | à la Brocante (120) ; une seule |
| Établi (2 × 1) | | fabrication | à la Brocante |
| Serre (3 × 2) | | graines de vie | construite et testée, éteinte tant qu'elle ne se trouve pas dans le monde |
| Téléporteur (2 × 2) | | du Seuil, toutes les balises touchées d'une région encore fermée | à l'établi : le plan de l'Amiral fantôme et 6 bois flottés |

### Dans le code

| Fichier | Rôle |
|---|---|
| `game/outremonde/Base.h/.cpp` | le modèle : `Meuble` (la table des 15 meubles), `EtatBase` (la sauvegarde), `Base` (cases, gravité, ordres 16 à 31) |
| `game/outremonde/BaseMonde.h/.cpp` | dans le monde : `om_terrain` (dalles, borne, meubles posés) et `om_base_main` (« la main » : la seule chose avec laquelle interagir sur le terrain — le meuble devant Nova, sinon le terrain) |
| `game/outremonde/BaseAtelier.cpp` | l'établi (`recettes()`, `Base::fabriquer`, `recetteRefus`) et la serre (`Base::serre`, `pousser`, `inviteSerre`) |
| `ui/screens/OutremondeBase.h/.cpp` | l'écran de pose, l'écran d'un coffre de la base, la vente, l'écran de l'établi |
| `tools/levelgen/outremonde_om_base.py` | le terrain (colonnes 2 à 26) et la Brocante (colonnes 33 à 38, entre la trappe et le passage Mini) au Seuil, à des colonnes fixes ; il s'arrête si un objet livré par une autre étape s'y trouve (`places` : le générateur n'y creuse plus rien) |
| `tools/assetgen/outremonde_base.py` | les images : `assets/sprites/objects/outremonde_meubles.png` (une ligne par meuble ou état, 8 images de 72 × 48) et la Brocante ; `--scale 4 --out DIR` pour la version 4 fois plus fine (jamais sous `assets/`) |
| `tools/assetgen/outremonde_atelier.py` | les images de l'établi au travail et de la serre en couches (fond, une plante par graine à quatre stades, devant) : `assets/sprites/objects/outremonde_atelier.png`, mêmes images de 72 × 48 ; `--scale 4 --out DIR` hors du dépôt. La planche des meubles n'est pas touchée |

`Partie::base` porte la base de la visite (`Base::creer`, qui prend ses ordres par `Partie::surOrdre`).
`GameScene.cpp` ne fait que la créer depuis la sauvegarde, l'écrire, et ouvrir ses écrans sur les événements
`base_amenager`, `base_coffre` et `base_etabli` de « la main ». Pour brancher un meuble : son usage dans `invite()` et
`MainEntity::interact` (`BaseMonde.cpp`), `pret` à vrai dans `objets.json`, une source (la Brocante, l'établi).

### La clé `base` de la sauvegarde

```json
"base": {"version": 1, "niveau": 0,
         "meubles": [{"id": "lampe", "x": 0, "y": 0}, {"id": "cfer", "x": 3, "y": 0, "cases": [[0, "fiole", 2]]}],
         "lie": [[0, "bombe", 1]]}
```

* `trophees` (absent si vide) : les gardiens dont la récompense a été donnée (leur sorte : `aieule_racine`).
* `vu` (vrai, sinon absent) : la phrase du premier passage a été dite. Tant qu'elle est à l'écran (huit secondes
  et demie, comptées en pas de simulation), la main ne propose rien : l'invite « Aménager » serait dessinée sous elle.
* `serre` (absent si vide) : les graines plantées, pour chacune les pas de simulation qu'elle a poussé (0 à 144 000 ;
  144 000 : une fiole attend) ; trois au plus ; ignoré si aucune serre n'est posée.
* `lit` (vrai, sinon absent) : Nova a dormi dans son lit, elle revient là ; ignoré si aucun lit n'est posé.
* `niveau` : la taille du terrain (0 à 4) ; `meubles` : la case en bas à gauche de chaque meuble (`x` colonne depuis
  le mur, `y` rang **depuis le sol**) et, pour un coffre, ses `cases` occupées `[case, objet, nombre]` ; `lie` : le
  contenu commun des coffres liés.
* Clé absente (sauvegarde d'avant l'étape 4) = terrain vide. La clé est lue et réécrite par `Save::extra` : les étapes
  qui ne la connaissent pas la gardent telle quelle.
* Chaque valeur est vérifiée à la lecture : un meuble hors du terrain est ignoré, un meuble resté en l'air (fichier
  modifié à la main) retombe. Les meubles et les clés **inconnus** (écrits par une version plus récente) sont gardés
  tels quels et réécrits — 64 meubles, 16 clés, 16 Ko chacun au plus —, jamais montrés ni utilisés ; les meubles
  inconnus sont écrits **avant** les autres. Un meuble connu écrit sur les cases d'un autre n'est pas perdu : il va à
  la première place libre (du sol vers le haut) ; s'il n'y en a aucune, il est gardé de côté avec les inconnus, écrit
  en dernier, et revient à la visite suivante (à la lecture de la sauvegarde), dès qu'une place est libre. Les
  meubles dont les cases sont libres sont lus d'abord, les recouverts ensuite : un meuble déplacé ne prend jamais la
  place d'un meuble bien écrit. Seules les 512 premières entrées de « meubles » sont lues. Un second lit est gardé de côté de la même façon.

`./build/bin/cosmic_tests "outremonde base"` : la table des meubles et leurs images, les cases et la gravité, la
sauvegarde (relue, ancienne, hostile), les ordres portés par les entrées (refusés loin du terrain), les coffres et le
coffre lié, le monde construit (terrain sur un sol plein, Brocante), « la main » et la vraie boucle du jeu d'une
visite à la suivante.

## Voyager loin : la « Grande carte »

Premier des trois outils du cahier des charges [OUTREMONDE_VOYAGE.md](OUTREMONDE_VOYAGE.md) (les épingles et la route
viendront après ; rien ne les annonce encore). La mesure de la relance qui l'a précédé est dans
[PERFORMANCE.md](PERFORMANCE.md) (« La relance d'une visite de L'Outremonde, monde par monde »).

**Pour le joueur.** Dans la pause, onglet **Carte**, une ligne **Grande carte** s'ouvre sous la carte (pas dans
l'essai de l'Antichambre). Elle dit « Voyager : bats un gardien », puis, le premier gardien battu, « Voyager de balise
en balise » (« Voyager : fermé pendant cette visite » quand la sauvegarde vient d'une version plus récente du jeu :
rien n'y est écrit, l'onglet dit « fermé »). L'écran montre un rectangle par salle visitée, de la couleur de sa région (le contour seul pour une salle
connue par une carte lue ; une salle cachée jamais visitée n'est ni dessinée, ni comptée), et cinq signes : un
drapeau plein (une balise où l'on peut voyager), un drapeau creux (touchée, dans une région encore fermée), un drapeau
gris barré (vue, jamais touchée), une maison (Le Seuil), un anneau (Nova).

| | Clavier | Manette | Souris |
|---|---|---|---|
| Viser une balise | flèches (elles sautent de balise en balise) | croix, stick | clic sur une salle (ne voyage jamais) |
| Région suivante / précédente | Tab / Maj + Tab | Y / X | ‹ › du panneau |
| Voyager | Entrée | A | le bouton « Voyager » |
| Déplacer la vue | — | — | glisser, molette (Maj : de côté) |
| Fermer | Échap | B | « Fermer » |

À l'ouverture, le trajet utile est déjà visé : Le Seuil quand Nova est à une balise ; au Seuil, la dernière balise où
elle s'est tenue et où elle peut aller. Un voyage refusé dit pourquoi sous le bouton et répond par le son d'erreur :
le bouton n'est jamais muet.

**Les règles** (`game/outremonde/Voyage.cpp`, une seule fonction pour l'écran et pour le moteur :
`Partie::refusVoyage`).

* **Gagner** : rien n'est écrit « débloqué ». Une région s'ouvre quand tous les boss d'une de ses salles
  `kind: "gardien"` sont dans `taken` ; la région du Seuil s'ouvre avec n'importe quel antre vaincu. Un boss hors d'un
  antre n'ouvre rien ; une région sans antre reste fermée (« Le gardien de cette région n'est pas encore là. »).
* **Destinations** : une balise touchée d'une région ouverte ; Le Seuil ; et, depuis Le Seuil seulement, la dernière
  balise de chaque région encore fermée (« dernière » : la dernière où Nova s'est tenue — touchée, quittée par un
  voyage, ou rejointe par un voyage). La balise du Seuil et la balise portable ne sont ni départ ni destination.
* **Départ** : à moins de 48 px d'une balise **allumée**, ou n'importe où dans la salle du Seuil.
* **Refus**, le premier qui s'applique, chacun avec sa phrase : rien n'est enregistré pendant cette visite (sauvegarde
  d'une version plus récente, essai de l'Antichambre) ; aucun gardien battu ; balise jamais touchée ; région fermée ;
  dernière balise d'une région fermée visée d'ailleurs que du Seuil ; « Tu y es déjà. » ; un gardien, un boss ou une
  embuscade engagés, ou la salle d'un antre ; ni balise allumée ni Seuil. Nova tombée, départ déjà demandé, rang hors
  du réseau : rien, sans message.
* **Combat ordinaire : pas de refus.** Seuls un gardien ou un boss engagé et une embuscade empêchent de partir ;
  ailleurs, atteindre la balise suffit. C'est voulu : le générateur ne place aucune créature à portée d'une balise.
* **Coût** : aucun. Le son `teleport_out.wav`, le fondu de la relance ; le titre de la région sert de message d'arrivée.
* **Ce qu'un voyage change** : exactement ce que change une Pierre de retour. Les ennemis, les orbes et les salles non
  réussies reviennent ; les cœurs, la forme, le vif, les armures, le sac, la bourse, les vies restent tels quels ; la
  balise d'arrivée est rallumée **sans soigner** et devient le point de retour après une chute (un voyage vers Le
  Seuil ne le change pas). La balise portable posée **reste posée**, le lit occupé n'est pas quitté : le voyage passe
  avant eux.
* **Rentrer au Seuil soigne** : à l'arrivée les cœurs sont ceux du départ, mais la balise du Seuil, éteinte à chaque
  retour, les rend tous quelques pas plus loin, comme après une Pierre de retour. Voulu, et neuf, puisque le voyage est
  gratuit : rentrer à sa base soigne.
* **Rien ne se contourne** : le moteur vérifie à l'ordre (`Partie::refusVoyage`) et à l'arrivée (`Partie::arrivee`,
  comme si Nova partait du Seuil) : une marque `voyage` écrite à la main vers une balise non permise, inconnue ou
  jamais touchée est effacée, et l'arrivée est l'arrivée ordinaire. Limite honnête : qui écrit un gardien dans `taken`
  obtient sa région, comme pour tout le reste de ce fichier local, sans classement.
* **L'annonce** : un titre de 5 s, « Ta carte s'enrichit », sous-titre « Pause › Carte : voyager (Les Racines
  suspendues) », une fois par région, jamais sur « VAINCU » ni sur un autre titre (`GameScene::outremondeCarteNews`,
  après `outremondeFormeNews`). Une partie déjà avancée reçoit tout en un seul titre à sa première visite. Rien dans
  l'essai, ni quand rien ne peut être écrit.

**Par les entrées.** Le voyage est l'ordre 22 du [canal des commandes](#le-canal-des-commandes), joué dans un pas
immobile (`GameScene::outremondeOrder`) : l'écran ne déplace jamais Nova lui-même. L'ordre écrit la marque
(`objets.voyage`, ou `au_seuil`), la visite est sauvegardée puis refaite (`Partie::Suite::Retour`, le chemin de la
Pierre de retour). Le jeu coupé entre l'ordre et la relance : la visite suivante arrive à destination.
`kSimulationVersion` et les empreintes ne bougent pas : hors de l'Outremonde, `command` vaut zéro.

**La sauvegarde** (`version` reste 1 ; les deux clés sont au premier niveau du fichier, gardées telles quelles par
les versions 2.191 à 2.197, qui ne les lisent pas) :

```json
"balises": ["balise_2752_616", "balise_1712_1896"],
"annonces": ["voyage:racines"]
```

* `balises` : les noms des balises du réseau que Nova a touchées, la dernière où elle s'est tenue à la fin (textes de
  1 à 64 caractères, 4 096 au plus, un nom écrit deux fois garde sa dernière place). Un nom que le monde ne connaît
  plus est gardé à sa place et n'est jamais proposé. **Clé absente** (sauvegarde des 2.191 à 2.197) : une fois, les
  balises des salles déjà visitées comptent comme touchées, `checkpoint` en fin de liste ; la clé est écrite à la
  sauvegarde suivante, même vide.
* `annonces` : ce qui a déjà été annoncé (`voyage:<région>`), pour ne pas le redire.
* Le réseau lui-même n'est pas gardé : il est relu du monde tel qu'il est bâti (`Partie::lireReseau` : les balises
  hors de la salle du Seuil, dans l'ordre du fichier ; 11 dans le monde livré, plus celle du Seuil).

**Dans le code.** `game/outremonde/Voyage.cpp` (réseau, règles, ordre, arrivée), `Commande.h` (`Ordre::Voyager`),
`Partie.h` (`Etat::voyage`, `Relais`, `Antre`), `Vif.cpp` (`balisePres`, la balise notée quand elle est touchée),
`Outremonde.h/.cpp` (`Save::balises`, `annonces`) ; `ui/screens/OutremondeCarte.h/.cpp` (l'écran : tout y est mesuré,
rien n'y est placé à l'œil ; `outremonde::carte::cibleSuivante`, le saut des flèches, est une fonction pure),
`GameScene` (`outremondeCarteLigne`, `outremondeCarteNews`, l'arrivée dans `outremondePrepare`), `PauseScene` (la
ligne).

Captures : `--outremonde --pause --online-open carte` ouvre la pause sur l'onglet « Carte », `--online-open grandecarte`
la « Grande carte » par-dessus.

`./build/bin/cosmic_tests "voyage |grande carte"` (`tests/test_outremonde_voyage.cpp`) : « voyage 1 » à « 10 » (ancienne
sauvegarde et fichier hostile, région par région, chaque refus, revenir d'où l'on part, deux régions entamées, mêmes
entrées même visite, arrivée avec lit et balise portable, fichier modifié et jeu coupé, le monde livré, les annonces
et leur anglais) et « grande carte 1 » à « 5 » (la ligne de la pause, clavier / manette / souris, le placement en
français et en anglais à 960 × 540, 1280 × 720 et 1920 × 1080 avec les 65 salles visées au clic, toute cible atteinte
aux flèches, rien de caché).

## Le plan en six étapes

| Étape | Contenu |
|---|---|
| 1. Le socle | Monde en salles, sauvegarde, carte qui se dévoile, le Seuil et les Racines suspendues |
| 2. Vies et objets | Cœurs, vies, +1 vie tous les 100 éclats, inventaire, coffres, première boutique |
| 3. Formes | La roue des formes, Mini et Foreuse, les Conduits et les Sables creux |
| 4. La base | Terrain au Seuil, meubles, établi, coffres posés, fontaine, téléporteurs (en cours : terrain, pose, coffres, Brocante) |
| 5. Compagnons | Les rôles, les friandises, le second compagnon |
| 6. Le reste du monde | Les neuf autres régions, leurs gardiens, les boss errants et cachés, puis le Cœur |

En parallèle, un **bestiaire inédit** arrive région par région : nouvelles entités, nouvelles attaques, un
gardien par région. Aucun giga-boss dans ce monde (un test le garantit).

La maquette validée est gardée telle quelle dans [media/outremonde_maquette.html](media/outremonde_maquette.html)
(source de la page, sans ses images) : c'est la référence des étapes 2 à 6 — les 54 objets (`IT`), les
régions (`RG`), les formes (`FM`), les pouvoirs (`PW`), les compagnons (`CP`), les boss (`BB`), les boutiques
(`SHP`), les meubles (`FU`) et les règles de vies, de sac et de coffres.

**Le grand monde** (4 200 salles, 13 régions : mesures du niveau unique, chargement par région, carte, étapes) : [OUTREMONDE_GRAND_MONDE.md](OUTREMONDE_GRAND_MONDE.md)

**Les types de salles** (catalogue validé par le joueur le 22 décembre 2026, avec ses choix par défaut) : [OUTREMONDE_SALLES.md](OUTREMONDE_SALLES.md)
décrit 47 types — chacun une chose à faire, pas un décor —, leurs cinq variantes (235 en tout, depuis que le joueur
vise 500 heures et environ 4 200 salles), les 17 règles contre la répétition, le tableau régions × types, le nombre de
salles de chaque région et l'ordre de construction. Les mêmes données sont dans
[media/outremonde_salles.json](media/outremonde_salles.json) ; `python3 tools/docs/outremonde_salles_page.py
docs/media/outremonde_salles.json docs/media/outremonde_salles.html` refait la page de présentation. Aucune salle du
catalogue n'est encore dans le jeu (dix-neuf types sont écrits dans le générateur, voir l'état en tête du catalogue) : le monde livré n'a
que cinq modèles de salle ordinaire. Les salles déjà livrées restent telles quelles, les types arrivent par des salles nouvelles.

**Le vif et les armures** (concept validé par le joueur le 22 décembre 2026, décisions de la première livraison) : [OUTREMONDE_VIF.md](OUTREMONDE_VIF.md)

**Voyager loin** (cahier des charges du 23 décembre 2026, pas encore construit) : [OUTREMONDE_VOYAGE.md](OUTREMONDE_VOYAGE.md) — le voyage
entre balises et la grande carte, les épingles, la route tracée ; chacun se gagne en jouant.

**Les pouvoirs à choisir** (construits, 2.194.0) : [OUTREMONDE_POUVOIRS.md](OUTREMONDE_POUVOIRS.md) — les pouvoirs trouvés un par un
et changeables depuis la pause, onglet « Pouvoirs ».

**Deux demandes du joueur construites en 2.195.0**, chacune avec sa page :
[OUTREMONDE_BESTIAIRE.md](OUTREMONDE_BESTIAIRE.md) — le bestiaire à ombres, onglet « Bestiaire » de la pause (créatures et gardiens rencontrés ou non) ;
[OUTREMONDE_ANTICHAMBRE.md](OUTREMONDE_ANTICHAMBRE.md) — l'Antichambre, didacticiel d'entrée, et son mini film.

### Travailler à plusieurs sur les étapes

Les étapes avancent en même temps, chacune dans son coin, sur la même branche :

- chaque étape range son code dans ses propres fichiers de `game/outremonde/` et sa propre clé de la
  sauvegarde ; `ui/screens/GameScene.cpp` ne fait que les appeler ;
- `data/outremonde/outremonde.json` est généré : en cas de conflit de fusion, garder un côté puis relancer
  `python3 tools/levelgen/outremonde.py` (jamais de fusion à la main) ;
- traductions (`tools/i18n/catalog.json`, `data/i18n/en.json`) : en cas de conflit, garder la version de la
  branche, puis relancer `extract.py` et `--merge` avec son fichier de textes ;
- rien de ce monde ne change une partie de la campagne : `kSimulationVersion` et les empreintes de
  `tests/test_determinism.cpp` ne bougent pas ;
- chaque envoi laisse le jeu livrable : une fonction est finie (clavier, manette, souris, traduite,
  testée) ou reste hors de portée du joueur. Les versions ne sont coupées qu'à un seul endroit.

## Étape 5 : les compagnons

Le compagnon qui suit Nova (celui choisi sur l'écran Compagnon, « L'emmener dans les niveaux » coché) prend un
**rôle** dans l'Outremonde. Il agit vraiment dans le monde ; un badge en bas de l'écran dit son nom, son rôle et où
il en est (« Prêt », le temps restant, ce qu'il fait), en bas à droite. Quand Nova prend une forme plus petite (la Mini), il est dessiné
à sa proportion (`OutremondeCompanions::formScale`, affichage seul) et passe avec elle. La pause (onglet « Partie ») rappelle ce rôle et ce qu'il fait
(`OutremondeCompanions::pause`, appelé par `PauseScene::drawRunTab`).

Avec le reste de l'Outremonde (un test par règle, `tests/test_outremonde_compagnons.cpp`) :

- **Le vif et les armures.** Dans `Player::hurt`, la parade de Frimas vient juste après l'invulnérabilité, avant la
  monture, la plaque d'armure et les cœurs : un coup paré ne brise aucune plaque et ne marque personne pour La Rancune.
  Un coup pris par une plaque n'enlève pas de cœur : Mousse garde son soin. Une créature battue par Braise ou Drakko
  passe par `GameWorld::damageEnemies` (`fromPlayer`) et paie le vif comme une autre.
- **Le sac.** Ondine prête 6 cases par `Partie::bonusCases`, dans la limite des 48 cases du sac : avec quatre poches,
  elle n'ajoute rien. Quand elle ne suit plus Nova (autre compagnon, aucun, sauvegarde relue sans elle), les cases
  prêtées qui contiennent un objet restent (on peut les vider, rien n'y entre) et partent une fois vides : rien ne
  se perd ni ne se double.
- **La roue des formes.** Roue ouverte, le badge n'est pas dessiné (comme les messages du niveau) ; il ne l'est pas
  non plus en mode concentration ni pendant une cinématique. La bannière d'une invitation en ligne l'évite.
- **Les films.** Pendant un film (`cinematic().active()`, le monde reste « Playing » dessous), aucun rôle n'agit : le
  compagnon ne frappe pas, ne pare pas (la parade de Frimas est gardée pour après), ne soigne pas ; ce qui était
  commencé s'arrête, il suit Nova. Tout reprend à la fin du film.
- **Les murs des pouvoirs.** Un mur qui demande un pouvoir est une porte du monde : Drakko ne brise la roche ou le sol
  fissurés (« impulse », « ground_pound ») que si Nova a trouvé ce pouvoir ; sinon il ne les vise pas et sa charge
  sur une créature collée au mur laisse le mur debout.
- **Ondine et le sac plein.** Le badge et la pause disent ce que le sac a vraiment pris
  (`capaciteSac()` moins la capacité du sac) : « +6 cases au sac », ou « Sac déjà au maximum » avec quatre poches.
- **La place du badge.** Fixe : le coin bas droit de l'écran, pendant de la pastille « Forme » en bas à gauche
  (`OutremondeCompanions::placeHud`). Si un bloc du HUD déplacé par le joueur s'y trouve, il glisse vers la gauche le
  long du bas ; il ne monte jamais dans la bande où Nova se tient. Les barres des boss, les flèches des ennemis et les
  noms des pouvoirs s'écartent de lui (mêmes listes que la pastille de la forme). Si Nova passe quand même dessous,
  il s'estompe comme les blocs du HUD (`HudFade`).
- **Le nom du compagnon** n'est jamais traduit (« Braise » reste « Braise », un nom choisi « Clé » reste « Clé ») :
  les phrases qui le contiennent sont composées dans la langue en cours puis dessinées telles quelles (`say`).
- **La carte.** Lumi lit les salles visitées (`Save::visited`) et n'en marque aucune : une salle cachée signalée
  n'apparaît sur la carte de la pause qu'une fois Nova entrée.
- **Le retour à une balise.** À plus de douze hauteurs de Nova, le compagnon la rejoint d'un coup.

| Compagnon | Rôle | Ce qu'il fait aujourd'hui | Niveau 1 → 10 |
|---|---|---|---|
| Lumi | Éclaireur | signale une salle cachée des environs pas encore visitée, sinon le mur à briser le plus proche (anneaux sur place, flèche près de lui, un message la première fois) ; une salle cachée à portée passe avant un mur, même plus proche ; il ne signale pas les six recoins de Mini (salles cachées sans mur secret) | toutes les 8 s → 4 s, à 700 px → 1 300 px |
| Mousse | Soigneur | rend 1 cœur ; cœurs pleins, il garde son soin pour le prochain coup reçu | toutes les 60 s → 40 s |
| Braise | Attaquant | crache une braise (1 dégât) sur l'ennemi le plus proche qu'aucun mur ne cache | toutes les 2,6 s → 1,4 s, à 260 px → 320 px |
| Frimas | Gardien | pare un coup d'ennemi (corps, attaque, tir), même mortel ; jamais un piège | toutes les 20 s → 12 s |
| Pépite | Chercheuse | attire vers Nova les éclats de la salle qu'elle voit | à 80 px → 170 px |
| Drakko | Attaquant lourd | charge l'ennemi le plus proche ; sans ennemi, la roche ou le sol fissurés à portée, qui cèdent — seulement si Nova a déjà trouvé le pouvoir qui les brise (`Partie::trouve`, porté ou non) | toutes les 9 s → 5 s, 2 → 4 dégâts |
| Ombre | Leurre | pose un leurre derrière l'ennemi qui approche : les ennemis le visent à la place de Nova | toutes les 24 s → 14 s, pendant 3 s → 5 s |
| Ondine | Porteuse | Prête 6 cases au sac tant qu'elle suit Nova (`Partie::bonusCases`, redit par la simulation à chaque visite, jamais sauvegardé) ; son rôle n'a pas de niveau, elle ne mange pas de friandise. La bulle d'air attend l'eau | +6 cases |
| Mirage | Copieur | **en attente** du second compagnon : il suit Nova sans badge | le rôle de l'autre, deux fois moins souvent |

Contre un gardien, seuls (calcul : le gardien en vue et à portée tout du long, sans ses moments intouchables, Nova
en vie) — aucune règle ne les en empêche, un compagnon qui frappe aide vraiment :

| Gardien | Braise niv. 1 | Braise niv. 10 | Drakko niv. 1 | Drakko niv. 10 |
|---|---|---|---|---|
| 60 PV | 2 min 36 | 1 min 24 | ≈ 4 min 40 | ≈ 1 min 20 |
| 70 PV | 3 min 02 | 1 min 38 | ≈ 5 min 25 | ≈ 1 min 35 |
| 80 PV | 3 min 28 | 1 min 52 | ≈ 6 min 10 | ≈ 1 min 45 |

Braise, Drakko et Ombre ne visent pas une créature encore déguisée (le Perlaguet des Lacs) : ils la dénonceraient avant
que Nova l'approche. Une fois découverte, ils agissent comme contre les autres.

Limite de Pépite : un éclat en vue dans une fissure droite de la salle où se tient Nova vient à elle (les recoins de
Mini, salles à part, gardent les leurs).

### Règles

* Les rôles font partie du déroulement d'une visite : ils avancent au pas fixe de 120 Hz, juste après le pas du
  monde (`GameScene` : `stepWorld`, puis `OutremondeCompanions::step`), ne lisent que le monde et leur propre état,
  et s'arrêtent quand l'horloge du monde s'arrête (un pouvoir à choisir). Pendant la courte pause d'un impact
  (`GameWorld::hitStop`, 8 pas), l'horloge du monde avance : les compagnons continuent d'agir (braises, charge,
  attentes), alors que le leurre du monde, lui, attend. La même visite avec les mêmes entrées se déroule
  pareil (`CompanionRoles::digest`, vérifié par un test).
* Rien n'existe hors de l'Outremonde : la campagne, la coopération, les raids, leurs replays et leurs empreintes ne
  voient jamais un rôle. Le seul point commun est `GameWorld::blowGuard`, demandé par `Player::hurt` pour un coup qui
  allait porter ; il est nul partout ailleurs.
* Le compagnon actif est celui du jeu (`Companion::species`, `shown`) : aucun choix propre à l'Outremonde. Caché
  (« L'emmener dans les niveaux » décoché) ou pas encore éclos, il n'a pas de rôle.
* Les braises sont les tirs du rôle lui-même (pas des projectiles du monde) ; le leurre d'Ombre est le leurre du
  monde (`GameWorld::setDecoy`) ; la charge de Drakko frappe comme une Impulsion et une Frappe sismique
  (`powerHit`), ce qui casse la roche et les sols fissurés (`power_gate` « impulse » et « ground_pound ») — jamais
  les murs de cristal, qui restent au Dash.
* Le compagnon ne se tient jamais dans la roche : son point de repos, derrière l'épaule de Nova, est ramené devant
  le premier solide rencontré depuis elle (dos au mur, plafond bas), et il voit et agit depuis elle s'il s'y trouve
  quand même un instant. À côté de Mini, ses rayons (vue, braises, charge) traversent les fissures qu'elle emprunte.
* Ombre garde son leurre quand un mur ne laisse pas de place derrière la créature (le leurre se briserait sur elle).
* Une charge de Drakko arrivée sur une créature intouchable un instant (Nova vient de la frapper) insiste tant que
  la charge dure ; l'impact (secousse, son) ne se joue que si un coup a porté ou si quelque chose a cédé.
* Une visite ne s'ouvre jamais sur un soin : Mousse attend son premier tour. La parade et le leurre sont prêts à
  l'arrivée.

### Niveaux de rôle et friandises

Un rôle a 10 niveaux. **Aujourd'hui le monde livré contient 665 éclats, soit 44 friandises : le niveau 7 au plus**
(le niveau 10 demande 90 friandises, 1 350 éclats) ; le prix est gardé, le monde va grandir. Aucun texte du jeu ne
promet le niveau 10 aujourd'hui (« 40 s au niveau max » décrit le rôle). Chaque **friandise stellaire** mangée compte pour un ; passer du niveau n au niveau n + 1
en demande 2 n (2, 4, 6… : 90 en tout pour le niveau 10). `CompanionsSave::feed` nourrit un compagnon (jamais plus
que le dernier niveau n'en demande).

La friandise est un objet du sac (étape 2, usage `friandise`, vendue 15 éclats à l'Épicerie). « Utiliser » passe par
le canal des commandes (`Ordre::Utiliser`, donc par les entrées) : `Partie::utiliser` confie les usages qu'elle ne
connaît pas à `Partie::autreUsage`, que `OutremondeCompanions::start` renseigne (`OutremondeCompanions::feed`). Le
compagnon qui suit Nova la mange ; son niveau monte aussitôt dans les règles (`CompanionRoles::setLevel`, sa copie
suit) et la sauvegarde est écrite. Elle reste dans le sac, avec un avis, quand personne ne peut la manger : pas de
compagnon emmené, un compagnon sans niveau à gagner (Ondine, dont le rôle n'en a pas ; Mirage, pas encore en service), un rôle déjà au niveau 10. Ondine a sa propre
réponse (« Le rôle de … n'a pas de niveau : garde la friandise pour un autre compagnon. »). L'avis passe par
`Partie::repondre` : plusieurs friandises mangées à la suite depuis la pause laissent un seul message. Le badge et la
pause montrent le niveau.

### La niche, le collier et le sifflet (2.199)

Trois objets de la Brocante, chacun avec son effet (`game/outremonde/Niche.h/.cpp`) :

| Objet | Prix | Ce qu'il fait | Refusé |
|---|---|---|---|
| Niche des compagnons (meuble 2 × 1) | 120 | Posée sur le terrain, Interagir devant elle (« Appeler ») ouvre son écran : les compagnons éclos, leur rôle, leur niveau, qui suit Nova. « Emmener » fait venir un autre compagnon à la place de celui qui suit, tout de suite | à l'achat : une seule niche (posée, au sac ou dans un coffre) |
| Collier de rôle | 300 | Un collier par compagnon, pour toujours (choix du joueur, 23 décembre). À la niche, « Mettre le collier » le pose sur le compagnon qui suit Nova (il quitte le sac). Ce compagnon prend ensuite, à la niche, le rôle d'un autre de ses compagnons éclos (« Apprendre son rôle ») ou reprend le sien (« Reprendre son rôle »), autant de fois qu'elle veut, sans rien payer ; il garde son propre niveau. Le collier se voit : sur le compagnon en jeu, dans la niche et dans la liste | à l'achat : un seul compagnon éclos, un collier déjà en poche (un seul d'avance), ou tous les compagnons à rôle déjà équipés ; à la pose : loin de la niche, compagnon déjà équipé, Mirage (pas encore de rôle à lui) ; au changement de rôle : pas de collier porté, rôle déjà porté, rôle qu'aucun compagnon éclos n'a, rôle qui ne s'apprend pas (Porteuse : ses cases tiennent au sac d'Ondine ; Copieur) |
| Sifflet de rappel | 220 | « Utiliser » depuis le sac, n'importe où : le compagnon éclos suivant (dans l'ordre des rôles) remplace celui qui suit Nova. Jamais consommé | à l'achat : un seul compagnon éclos, ou un sifflet déjà en poche ; à l'usage : personne d'autre à appeler (une phrase le dit, le sifflet reste) |

* **Par les entrées.** « Emmener » et le collier sont deux ordres de la plage des compagnons (`OrdreCompagnon` :
  32 `Emmener`, a = rang de l'espèce dans `roles()` ; 33 `Role`, a = rang du rôle ; 34 `Collier`), le sifflet passe par
  « Utiliser » (`Partie::autreUsage`). Le monde revérifie tout (niche posée et Nova devant, compagnon éclos, collier
  au sac) : l'écran seul ne change rien. Les compagnons éclos et leurs niveaux sont des conditions de départ de la
  visite (`CompanionRoles::kennel`), comme le compagnon emmené.
* **Pas de soin ni de parade gagnés en alternant.** Un compagnon qui arrive (niche, sifflet) ou qui change de rôle
  attend un tour entier de son rôle avant d'agir, la parade de Frimas et le leurre d'Ombre compris
  (`CompanionRoles::swap`, `reworn`).
* **Un seul compagnon « emmené ».** Après un échange, le profil suit (`Companion::takeAlong`, écrit dans son
  fichier) : le même compagnon dans les menus, la campagne et l'Outremonde. Un compagnon laissé à la maison peut
  être emmené depuis la niche.
* **Ondine** peut porter un collier et apprendre un rôle ; si elle quitte Nova (ou change de rôle), ce que tenaient
  ses 6 cases reste dans le sac et ses cases reviennent avec elle (testé). Son rôle de Porteuse n'est appris par
  personne. **Mirage** attend le second nid : pas de collier pour lui.
* **Le sifflet** dit qui arrive et son rôle (« Mousse te rejoint : Soigneur. ») ; il est permis pendant un combat de
  gardien, le tour d'attente entier suffit comme garde-fou.
* **Friandises** : elles vont au compagnon qui suit Nova, quel que soit le rôle qu'il porte ; un compagnon qui porte
  le rôle de Porteuse n'en mange pas (ce rôle n'a pas de niveau).
* **À l'écran.** Les compagnons qui restent dorment dans la niche (animés, affichage seul) : quatre au plus, ou
  trois et une pastille « +N », sans sortir de ses 2 × 1 cases ; le sifflet, l'arrivée, le collier posé et le
  collier porté ont leurs images (`assets/sprites/companions/outremonde_niche.png`, générée par
  `tools/assetgen/outremonde_niche.py` ; `--check`, et `--scale 4 --out DOSSIER` pour une planche ×4 hors du dépôt).
  Le badge et la pause nomment le compagnon présent et le rôle qu'il porte.
* **Achat refusé** : `Partie::autreRefus` (posé par la scène) demande à `refusAchat` ; la phrase est dite, les éclats
  restent.

### Sauvegarde : la clé `companions`

```json
"companions": {"treats": {"sylvanox": 6, "glacior": 2}, "colliers": ["lumi"], "roles": {"lumi": "healer"}}
```

`colliers` (2.199) : les espèces qui portent un collier. `roles` (2.199) : le rôle que joue en ce moment un
compagnon à collier (identifiant du rôle : `RoleInfo::id`) ; sans entrée, il joue le sien. Clés absentes
(sauvegarde plus ancienne, ou aucun collier) : chacun a son propre rôle, et rien n'est écrit. À la lecture sont
ignorés : un collier sur une espèce inconnue ou sur Mirage ; un rôle sans collier, inconnu, qui ne s'apprend pas,
ou le propre rôle de l'espèce. À l'écriture, les espèces inconnues de cette version restent telles quelles dans les
deux clés, comme pour `treats`.

Les friandises mangées par chaque compagnon, par identifiant d'espèce (`Companion::allSpecies`). Une clé absente
(sauvegarde plus ancienne) : aucun compagnon nourri. Une espèce inconnue, un nombre négatif ou pas entier sont
ignorés ; un nombre trop grand est ramené à 90.
À l'écriture, la clé repart de ce qui a été lu : une sous-clé ou une espèce écrite par une version plus récente
reste telle quelle ; seuls les comptes des espèces connues de cette version sont remplacés.

### Fichiers

| Fichier | Rôle |
|---|---|
| `game/outremonde/Compagnons.h/.cpp` | Les rôles (`roles`), leurs réglages par niveau (`tuningOf`), la clé de sauvegarde, les règles (`CompanionRoles`) |
| `ui/screens/OutremondeCompagnons.h/.cpp` | Le compagnon au travail, ses effets, son badge |
| `tools/assetgen/outremonde_compagnons.py` | La planche des effets et des icônes (`assets/sprites/companions/outremonde_roles.png`) ; `--check`, et `--scale 4 --out DOSSIER` pour une planche ×4 hors du dépôt. Les icônes des rôles sont animées (10 images, un reflet, le bord qui respire) |
| `game/outremonde/Niche.h/.cpp` | La niche, le collier, le sifflet : les ordres 32 et 33, `emmener`, `siffler`, `apprendre`, `refusAchat` |
| `ui/screens/OutremondeNiche.h/.cpp` | L'écran de la niche (clavier, manette, souris ; une ligne choisie par appui, puis son bouton) |
| `tools/assetgen/outremonde_niche.py` | La planche de la niche (sommeil, sifflet, arrivée, collier) |
| `tests/test_outremonde_compagnons_niche.cpp` | Achat, pose, effet, refus, sauvegarde et reprise des trois objets |
| `tests/test_outremonde_compagnons_ecrans.cpp` | Le badge, les textes anglais et le pas des rôles dans la vraie scène ; l'écran de la niche à 960 × 540 et 1280 × 720, en français et en anglais (`COSMIC_NICHE_SHOTS=DOSSIER` en garde des captures) |
| `tests/test_outremonde_compagnons.cpp` | `./build/bin/cosmic_tests "outremonde compagnons"` |

### Ce qui attend d'autres étapes

* **Ondine** : la bulle d'air attend l'eau (sa copie par Mirage prêtera 3 cases, avec le second compagnon).
* **Pépite** : le flair des coffres attend les coffres.
* **Mirage et le second compagnon** : `CompanionRoles::start(premier, niveau, second, niveau)` sait déjà mener deux
  compagnons et la copie de Mirage (testé) ; il manque le plan du « Second nid » et le choix du second.
* Il n'y a pas encore de roche ni de sol fissurés dans le monde généré : Drakko n'y trouve que des ennemis.

## Les montures (2.236)

Les montures du jeu classique (« Domptable », [ENEMY_FORMAT.md](ENEMY_FORMAT.md) § 2.18 : dompter une créature affaiblie
avec Interagir, son endurance, ses PV qui prennent les coups, ses attaques) existent aussi dans l'Outremonde, avec quatre
espèces à lui, une par catégorie du jeu classique. Chacune vit dans une région et a des données **légèrement différentes
de sa cousine** de Drakonys (de 10 à 25 %, dans le sens de la bête) :

| Monture | Catégorie, région | Cousine | Ce qui change (par rapport à la cousine) |
|---|---|---|---|
| **Cerfrêne** | coureur, Racines suspendues | Drake coureur | plus léger (`weight` 0,85) : part plus vite (`accel` 1,2), bondit plus haut (saut 1,55 au lieu de 1,35), mais court moins vite (1,4 au lieu de 1,6) et s'essouffle plus tôt (endurance 85 au lieu de 100, revient à 40/s au lieu de 35) ; 5 PV au lieu de 6 |
| **Grimpaud** | grimpeur, Racines suspendues | Drake grimpeur | grimpe plus vite (180 px/s au lieu de 150) et à moindre effort (16/s au lieu de 20), saute plus haut (1,2 au lieu de 1,05), mais lent et lourd au sol (vitesse 1,0 au lieu de 1,15, `accel` 0,85, `weight` 1,15) ; endurance 125 au lieu de 110 ; 7 PV |
| **Cirrelle** | volante, Racines suspendues (montée de la Mer de nuages) | Wyverne | plane bien plus longtemps (`glide` 0,75 : sa descente 25 % plus lente), plus vite en vol plané (1,4 au lieu de 1,25), bat des ailes à moindre coût (20 au lieu de 25), mais chaque battement la monte moins (120 au lieu de 140) ; endurance 140 au lieu de 120, plus légère (`weight` 0,85) ; 5 PV |
| **Ondoyelle** | nageuse, Lacs du dessous | Drake nageur | nage plus vite (305 px/s au lieu de 260) et vire plus sec (`accel` 1,2), endurance 120 au lieu de 100, mais chaque coup de queue coûte plus (12 au lieu de 10), lente sur la terre (0,85 au lieu de 1,0), saute moins (0,9), plus lourde (`weight` 1,15 : elle flotte moins) ; (2.241) elle surfe (`surf`) : à la surface elle chevauche la houle et dévale ses pentes, et son coup de queue la fait passer à travers un courant ou un jet ; elle ne subit que la moitié des courants (`current` 0,5) |
| **Plombeline** (2.241) | nageuse, Lacs du dessous (les abysses) | Drake nageur | une raie lourde sous un dôme de calcaire semé de perles ; elle plonge (`dive`) : laissée à elle-même elle garde sa profondeur, Bas l'envoie au fond ; elle ne subit qu'un quart des courants (`current` 0,25) et nage contre les plus forts (230 px/s) ; lente et lourde à terre (0,6, `weight` 1,6) ; 9 PV, endurance 140 ; attaques : Coup de dôme (charge), Remous, Morsure |

* **Les réglages ajoutés au moteur** (`EnemyMount` : `accel`, `weight`, `glide`, [ENEMY_FORMAT.md](ENEMY_FORMAT.md)) : des
  multiplicateurs de la façon de bouger de sa catégorie (`game/player/MountFeel.h`, `mountFeel`). À 1, leur valeur par
  défaut, rien ne change, au bit près : ils ne sont écrits que s'ils ne valent pas 1, si bien que les montures d'avant
  gardent leurs définitions et les empreintes de leurs niveaux. Aucune partie existante ne change (ni
  `kSimulationVersion`, ni les empreintes de `tests/test_determinism.cpp`).
* **Dompter et monter** : comme dans le jeu classique ; toute forme qui monte (`FormeInfo::mount`) le peut, la Géante,
  trop grande, ni ne dompte ni ne monte (Interagir ne fait rien). En selle, la roue des formes reste fermée.
* **De salle en salle** : le monde est un seul niveau ; montée, la créature passe les portes avec Nova. Laissée debout
  (Interagir pour descendre), elle attend dans sa salle, là où Nova l'a laissée, jusqu'à la fin de la visite.
* **La sauvegarde** (clé `monture` de `outremonde.json`, `outremonde::MontureSave`) :
  `{"espece": "cerfrene", "pv": 4, "montee": true}` — la dernière créature domptée ou montée, ses PV, et si Nova était
  dessus. Écrite quand elle monte, descend ou que sa monture s'enfuit (ses PV à 0 : la clé disparaît), et à chaque
  sauvegarde (ses PV du moment). Une **visite nouvelle** (vie perdue, « Recommencer », voyage, tuyau vers l'autre fichier,
  retour plus tard) la ramène où Nova arrive : sous elle si elle la montait et si sa forme monte, sinon debout à côté
  d'elle (derrière elle si la roche le permet). Une vie perdue la rend entière, comme les cœurs ; la mort de Nova en selle
  ne la fait pas fuir pour de bon dans l'Outremonde. Seule une monture de ce monde est ramenée (créature du jeu, avec un
  bloc `mount`, une région de l'Outremonde, pas un boss) : un nom écrit à la main, une monture de la campagne ou une entité
  faite en ligne sont oubliés. L'Antichambre ne garde rien.
* **Dans le monde** (`tools/levelgen/outremonde.py`, `NOUVELLES`) : comme les vagues des Racines, elles prennent des
  places restées libres d'espèces déjà posées, une fois le monde posé, au même pied et au même milieu (`poser_ronces`) :
  aucune autre créature ne change. Le Cerfrêne prend la troisième place de l'Aubier (profondeur 8 et plus), le Grimpaud sa
  quatrième (10 et plus), la Cirrelle la cinquième de la Samarelle (55 et plus) : une place sur neuf de leur espèce, soit
  69 Cerfrênes (44 dans `outremonde.json`, 25 dans `profondeurs.json`), 74 Grimpauds (46 et 28) et 71 Cirrelles (9 et 62)
  dans le monde de la 2.236. La deuxième place de l'Aubier reste libre (`("", 999)`). L'Ondoyelle attend l'eau des Lacs du
  dessous (région pas encore ouverte : une ombre au bestiaire, comme les autres créatures des Lacs).
* **Les planches** (`tools/assetgen/characters/outremonde_<id>.py`, kit `om_kit_racines2`, l'Ondoyelle dans les couleurs
  des Lacs, `STYLE_LACS`) : idle, walk, run, jump, fall, telegraph, attack, hurt, death, et selon la catégorie fly (et
  move, le vol de la créature sauvage), climb ou swim. Le ×4 : `--scale 4 --out DOSSIER` (jamais dans le dépôt).
* **Vérifications** : `./build/bin/cosmic_tests "outremonde montures"` (données comparées à la cousine, réglages à 1
  identiques à la catégorie, dompter et monter dans le monde construit, la Géante refusée, la sauvegarde lue, écrite et
  rejouée dans la vraie boucle du jeu).

## Limites connues

* Le monde est un seul niveau, chargé en entier.
* Deux régions seulement.
* Une copie d'une créature faite dans l'éditeur d'entités ne garde ni la vitesse de l'onde d'un « slam » ou d'un
  « leap », ni l'annonce d'une « rain » (`AttackDef::toJson`, comme pour les autres boss) : les créatures du jeu,
  elles, ne sont pas touchées.
* Ondine et un retour à la 2.192.0 : une sauvegarde qui tient des objets dans les cases prêtées (24 à 29), rouverte
  par la 2.192.0, les perd (elle ne lit pas « tenues » ; la 2.193.0 et les suivantes, si).
* La base a ses coffres, son lit, sa fontaine, sa vitrine, son décor, son établi et sa niche (la serre est construite
  mais éteinte, pas encore de téléporteur) ; l'Épicerie ne vend pas encore la corde. Les objets qui ne marchent pas encore ne se
  trouvent nulle part (tableau « Les objets »).
* La revente attend les premiers trésors (elle s'allume avec leur `pret`) ; « Jeter » est prévu dans le modèle, pas exposé ; le coffre lié marche mais ne se trouve nulle part.
* Les ordres donnés depuis la pause ou une boutique ne sont pas enregistrés dans un replay (l'Outremonde n'en
  enregistre pas).
* Un trou ajouté à une salle livrée peut s'ouvrir sous sa balise (elle garde son nom, au-dessus de la trappe) : vu
  seulement dans des mondes d'essai déjà agrandis, à vérifier à chaque agrandissement.
* Une entrée de `LIVRES` retouchée à la main (sorte, butin) n'est pas détectée : comme `DELIVERED`, ne jamais la
  modifier.
* Trois rondes de créatures passent encore sur un coffre ou une clé (r1_3, r5_2, r0_1) : aucune n'y naît.
* La « Grande carte » n'a qu'un outil, le voyage : ni épingles ni route pour l'instant, une seule échelle, pas de
  zoom ni de touche directe. Un voyage refait le monde en entier, comme une chute : imperceptible aujourd'hui, trop
  long dans un monde bien plus grand tant que la relance n'est pas accélérée ([PERFORMANCE.md](PERFORMANCE.md)).
* Le vif : deux armures seulement ; ni agrafes, ni trempes, ni teintes, ni échange contre des éclats pour l'instant.
* Le vif : l'effet durable posé par une créature ordinaire pendant un combat de gardien est attribué au gardien (la
  Rancune marquerait donc le gardien) ; aucune créature des Racines n'en pose.
* Le vif : un magma qui ne monte pas blesse comme un pic, donc une plaque le prendrait ; le monde n'en contient pas.
* Le vif : une créature tombée dans un trou sans fond n'est pas battue et ne paie rien.
* Le vif : un avis donné une seule fois, encore en attente quand la visite s'arrête ou recommence, n'est pas redonné.
* Le vif : la barre ne s'affiche pas si le joueur a empilé ses blocs au point de ne lui laisser aucune place ; la
  réserve se lit dans la pause.
* Formes : Mini seulement ; la Foreuse attend son gardien (les Conduits) et la Boule le sien (les Sables creux),
  toutes deux prêtes dans le moteur ; les cinq autres sont à venir.
* Compagnons : un seul à la fois ; Mirage n'a pas encore de rôle en service ; Ondine n'a pas encore sa bulle d'air.

[← Retour à l'accueil (README)](../README.md)
