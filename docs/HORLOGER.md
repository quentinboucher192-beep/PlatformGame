[← Retour aux raids de clan (RAIDS.md)](RAIDS.md)

# Raid 2 « L'Horloger »

Sous le dôme de l'Échappement, la montre grande comme une lune des films de transition
([RAIDS.md §34](RAIDS.md#34--le-balancier--et--encore-un-tour---les-films-de-transition-avant-premières-du-raid-2-282)),
six mondes sont disposés comme les heures d'un cadran, chacun avec sa loi du temps et le gigaboss qui le garde.

## Les gigaboss de l'Horloger

| Monde | Sa loi du temps | Son gigaboss | Son attribut | Générateur | Planches |
|---|---|---|---|---|---|
| Serre d'Avant (vert) | les lianes poussent trop vite | le Jardinier | ses cisailles | `boss_o_jardinier.py` | `jardinier*` |
| Glacier de Demain (bleu glace) | la neige tombe au ralenti | le Colosse de givre | son sablier gelé | `boss_o_colosse.py` | `colosse_givre*` |
| Forge en Boucle (orange lave) | la même heure recommence | le Forgeron-fourneau | son marteau | `boss_o_forgeron.py` | `forgeron_fourneau*` |
| Ruines d'Aethra (violet) | elles se relèvent à rebours | le Pèlerin | son auréole d'aiguilles | `boss_o_pelerin.py` | `pelerin*` |
| Archives Figées (gris argent) | tout est figé entre deux secondes | le Bibliothécaire | ses six bras | `boss_o_bibliothecaire.py` | `bibliothecaire*` |
| Cadran Central (blanc et or) | le sol est un cadran | la Sentinelle | son visage de cadran | `boss_o_sentinelle.py` | `sentinelle_cadran*` |

L'Innommé n'est pas dessiné. Les générateurs sont dans `tools/assetgen/characters/` ; les planches dans
`assets/sprites/enemies/`, leurs animations dans `assets/animations/`.

**Dessinés avant leur combat.** Les cinq derniers n'ont pas encore de définition (`data/enemies`) : rien d'eux
n'apparaît en jeu, aucun boss inachevé ne peut être rencontré. Leur combat viendra monde par monde ; leurs clips portent
déjà le nom de leurs attaques, et les noms communs d'un boss (`idle`, `move`, `telegraph`, `attack`, `telegraph_special`,
`special`, `summon`, `hurt`, `roar`, `death`) désignent les mêmes images.

### Une même famille

Le Jardinier (sa v3 validée) donne le style ; les cinq autres le suivent, avec le kit commun
`tools/assetgen/characters/boss_o_kit.py` :

* images de **320 × 320**, pivot **[160, 308]** (le milieu des pieds au sol), dessinées à l'échelle 2,5 dans une arène de
  raid : une taille de gigaboss comparable à ceux d'Asterion ;
* **trois quarts face, tournés à droite** (le jeu les retourne), **une seule lumière**, en haut à gauche ;
* des **masses modelées** : chaque masse est l'union de quelques formes ombrée comme **un seul volume** (une hauteur tirée
  de sa distance à son propre bord, ses normales éclairées, plus un dégradé sur toute la masse), jamais un empilement de
  primitives ; les étoffes tombent en **plis** (arêtes éclairées, creux francs) ;
* l'**ombre portée** d'une partie de devant sur celles de derrière, un **contour d'1 px** très sombre teinté de ce qu'il
  borde, l'**anti-crénelage à la main** (marches du contour à demi remplies, coins adoucis), une **lueur tramée** autour de
  ce qui brille ;
* **à moitié là** : un double de leur bord décalé de 2 px, dans la couleur de leur phase ;
* **trois phases qui changent la silhouette**, pas seulement la couleur ; des **poses vraiment différentes** pour chaque
  attaque (armer, frapper, l'effet).

Chaque générateur écrit aussi la planche des **effets de ses attaques** (`<planche>_fx`) et des **parties de frappe de
départ** pour chaque image (`assets/hitparts/<planche>.json`, profil « rig » : chaque pixel garde la partie du corps pour
laquelle il a été dessiné, découpée par les fonctions de `tools/assetgen/hitparts.py`). Tant que `data/enemies` ne les nomme
pas, `hitparts.py` les garde telles quelles (`AWAITING`) ; quand leur combat sera codé, elles seront affinées comme celles
de tout autre boss ([HITPARTS.md](HITPARTS.md)).

```
python3 tools/assetgen/characters/boss_o_colosse.py              # écrit ses planches
python3 tools/assetgen/characters/boss_o_colosse.py --check      # les fichiers sont-ils sa sortie ?
python3 tools/assetgen/characters/boss_o_colosse.py --review x.png   # l'aperçu agrandi, légendé en français
```

### Le Colosse de givre (Glacier de Demain)

Un géant de neige tassée et de glace de glacier qui marche sur ses poings : crinière de neige, poitrine de cuir sombre,
tête basse sous une arcade de glace (yeux froids, défenses de glace), avant-bras et tibias cuirassés de glace, engrenages
de laiton aux coudes ; sur son dos, sanglé, son **sablier gelé** (cadre de laiton, sable figé en plein vol).

* Phase 1 « Le temps suspendu » : entier. Phase 2 « Le givre gagne » : des lances de glace lui sortent du dos et des
  épaules, une défense cassée, le verre fêlé. Phase 3 « Le sablier brisé » : le bulbe brisé, son sable devenu une couronne
  de cristaux, l'avant-bras pris dans une massue de glace ; il se redresse.
* Clips : `poing` (coup de poing), `sablier` (il lève son sablier au-dessus de sa tête et le retourne : tout ralentit),
  `suspension` (ses éclats restent suspendus puis repartent ensemble), `flocons` (poings levés puis abattus : des flocons
  géants écrasent le sol), `gel` (tête baissée, son souffle gèle un joueur).
* Effets : l'éclat (formation, suspendu, vol), le flocon géant (chute, écrasement), la glace qui tient un joueur (elle se
  forme, tient, se fêle sous les coups des alliés, éclate), l'anneau du temps ralenti.
* Parties : tête, sablier, torse, bras, poings, jambes, glace.

### Le Forgeron-fourneau (Forge en Boucle)

Un forgeron qui est son propre fourneau : un tonneau de fonte rivetée cerclé de bronze, la porte du foyer dans le ventre,
une cheminée dans le dos, un dôme de poêle pour tête (visière en V, fente de feu), son grand **marteau** ; dans son dos, un
bras de bronze lui tend son **balancier** (le briser empêche de rembobiner ses PV).

* Phase 1 « La première heure » : porte fermée, fumée. Phase 2 « La surchauffe » : porte arrachée sur un gond, flammes à
  la cheminée, marteau rougi. Phase 3 « La boucle folle » : le dôme arraché (la tête en brasier), le tonneau fendu sur un
  cœur blanc, le marteau fondu en masse hérissée, des anneaux de temps autour du balancier.
* Clips : `frappe` (le marteau levé puis abattu : les ondes de choc), `balayage`, `rembobine` (porte ouverte sur un
  échappement cyan qui tourne à l'envers, le balancier bat à rebours, une spirale de temps).
* Effets : l'onde de choc, l'écho d'un coup de la boucle d'avant (un marteau fantôme cyan), le balancier seul (il bat,
  touché, brisé), le cadran du temps rembobiné.
* Parties : tête, fourneau, cheminée, balancier, bras, marteau, jambes.

### Le Pèlerin (Ruines d'Aethra)

Un grand pèlerin voûté qui remonte le temps : robe violette haute et étroite à plis profonds dont l'ourlet s'effiloche en
mèches et flotte au-dessus du sol (des pierres y tombent vers le haut), pèlerine découpée qui flotte au vent du temps,
capuche profonde sur un grand masque de pierre (deux fentes de lumière violette, une aiguille gravée au front), mains
de pierre sur son bâton de laiton terminé par un spiral d'où pend un petit balancier ; derrière sa tête, son **auréole
d'aiguilles**.

* Phase 1 « Le retour » : douze aiguilles. Phase 2 « L'usure » : la robe en lambeaux (son armature de laiton paraît), un
  second anneau d'aiguilles qui tourne à l'envers, des pierres en orbite. Phase 3 « Le commencement » : la capuche tombée,
  sa tête de pierre fêlée de lumière au centre d'une roue de 24 aiguilles.
* Clips : `frappe` et `frappe_envers` (le même coup joué à rebours : la marque d'abord), `aiguilles` (son auréole se vide)
  puis `retour` (elle se remplit), `colonnes` (il s'incline sur son bâton planté).
* Effets : l'aiguille lancée et qui revient, la marque du coup avant le coup, une colonne qui se relève, une pierre qui
  tombe vers le haut.
* Parties : tête, auréole, robe, bras, bâton, pierres.

### Le Bibliothécaire (Archives Figées)

Un grand archiviste d'argent et de laiton en redingote gris ardoise (épaules marquées, taille cintrée, pans et basques
en tranches de pages), une poitrine de dos de livres, un haut col de couvertures bordeaux et, pour tête, une **lanterne**
dont la flamme éclaire une grande lentille-œil. **Six bras**, chacun son outil, son attaque et sa partie de frappe (chacun
peut être brisé) : deux bras en manches de redingote (le livre, la plume) et quatre bras de laiton ouvragé sortis du dos
par paires (le sceau et la loupe levés, la montre et le coupe-papier).

* Phase 1 « Le catalogue » : rangé. Phase 2 « Les feuillets » : sa poitrine s'ouvre comme un livre, deux couvertures en
  ailes, un éventail de pages. Phase 3 « L'index » : le verre de la lanterne brisé (flamme blanche), le toit de travers, le
  bas de la redingote déchiré : il flotte sur un tourbillon de pages.
* Clips : `plume`, `pages` (ses pages-lames), `tampon`, `coupe`, `rayon` (la loupe), `fige` (sa montre levée : le temps
  se fige, les couleurs se vident).
* Effets : la page-lame (elle tourne ; figée, elle sert de marche vers sa tête), la marque du sceau, l'encre, la tache de
  lumière de la loupe, l'anneau du temps figé, un bras brisé.
* Parties : tête, torse, jambes, pages, bras plume, bras livre, bras coupe-papier, bras tampon, bras loupe, bras montre.

### La Sentinelle (Cadran Central)

Une grande chevalière de porcelaine blanche et d'or au **visage de cadran** (émail cerclé d'or, ses douze marques, deux
petites aiguilles qui disent l'heure, deux yeux de lumière à dix heures et deux heures), cape bleu nuit ; ses armes sont
les deux aiguilles d'une horloge géante : la grande, une lance d'or à fleuron, la petite, une large épée à pointe en pique.

* Phase 1 « L'heure juste » : dix heures dix. Phase 2 « Le contretemps » : porcelaine fêlée, verre étoilé, aiguilles à
  l'envers, un grand balancier spiral tourne dans son dos. Phase 3 « Midi » : armure éclatée sur des engrenages d'or, midi
  sur son visage, une couronne de rayons, ses deux armes jointes en une grande lame.
* Clips : `estoc`, `balayage` (ses aiguilles balaient l'arène), `heure` (son chiffre flamboie sur son visage : l'attaque
  qu'il annonce), `midi` (ses deux aiguilles levées se rejoignent).
* Effets : les douze chiffres I à XII (clip `chiffres`, une image par heure), la case sûre de midi et son alerte,
  l'étincelle d'un balayage ; `sentinelle_cadran_aiguilles` : les aiguilles géantes qui balaient l'arène (minute, heure,
  en alerte).
* Parties : cadran, torse, cape, bras, lance, épée, jambes, roue.

### Dans les films de transition

Les six silhouettes des plans `monde_*` de « Le Balancier » et « Encore un tour » sont faites de ces dessins
(`story_horloger_art.guardian3`) : chaque gigaboss au repos (phase 1), lu dans sa planche (pour le Jardinier, une copie de
ses images de repos : `tools/assetgen/environment/horloger_gardiens/jardinier.png`), devenu une ombre (couleurs plongées
dans la nuit de son monde, seul ce qui brille brille encore, liseré de lumière en haut), qui respire, tournée vers le
milieu de l'image, et toujours à moitié là (ondulation, couleurs dédoublées, vacillement).

### Tests

`tests/test_horloger_gigaboss.cpp` : chaque planche est la sortie de son générateur (`--check`, sauté sans
python3 + numpy + Pillow) ; trois planches de phase chacun, au format de la famille, avec les clips d'un boss et ceux de
ses attaques, des parties de frappe pour chaque image, la planche de ses effets ; aucun ennemi de `data/enemies` ne les
utilise encore.

[← Retour aux raids de clan (RAIDS.md)](RAIDS.md)
