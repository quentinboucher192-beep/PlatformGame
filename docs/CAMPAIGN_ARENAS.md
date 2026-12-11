[← Retour à l'accueil (README)](../README.md)

# Les arènes des giga-boss de la campagne (2.135)

Jusqu'à la 2.134, les sept giga-boss de la campagne se battaient tous dans la même arène géante :
96 × 36 tuiles sous un toit plat (`tools/levelgen/stellar_core.py`, `Star.GIANT_*`). Depuis la 2.135,
**chaque arène a sa voûte** et sa **salle des tablettes** dans le même thème, d'après la maquette validée
avec les arènes. Le combat lui-même ne bouge pas : sol, fosses, corniches, débris, rideaux, portes et
machines restent où les boss les attendent.

| Niveau | Giga-boss | Arène | Voûte |
|---|---|---|---|
| `confins_01` « La Gueule du Dragon » | Pyrrhax | la gueule du dragon | le palais du dragon : crocs d'obsidienne, une brèche ouverte sur un soleil noir |
| `confins_02` « Le Cœur de Pierre » | le Monolithe | la géode des runes | un dôme de géode : bandes d'agate, cristaux suspendus, menhirs et cercle de runes |
| `confins_03` « La Fosse des Abysses » | le Kraken | la coque retournée | la coque d'un galion chaviré : quille, membrures, hublots, une brèche où tombe la lumière |
| `confins_04` « Le Nid de Cendres » | le Phénix | le nid de l'aube | un nid de branches tressées ouvert sur une aube qui se lève, coquilles d'œuf |
| `confins_05` « La Crypte des Noms » | la Liche | la crypte des noms | trois voûtes en ogive, un mur de niches à bougies, deux ossuaires |
| `confins_06` « La Fonderie Engloutie » | le Titan | la halle aux dents de scie | un toit d'usine en dents de scie, verrières, poutre de pont roulant, fourneaux, poche de coulée |
| `noyau_03` « Le Cœur d'une Étoile Mourante » | Singularis | la coquille de l'étoile morte | une coquille brisée, le cœur effondré de l'étoile visible par son trou |

Les noms des niveaux ne changent pas : « la coque retournée » et « la halle aux dents de scie » sont les
noms des arènes, pas ceux des niveaux.

## 1. La géométrie

* Les plans sont en tuiles, sol à 40, x depuis le mur gauche de l'arène (0) jusqu'à son mur droit (97).
  Les voûtes montent jusqu'à 14 tuiles au-dessus de l'ancien toit (y 4) : ces sept niveaux sont
  **14 tuiles plus hauts** (hauteur 70, sol à 54) et tout y est descendu de 14 tuiles. Chaque objet de
  jeu (tablettes, portes, plateformes, zones, ennemis, orbes, sortie) garde sa place par rapport au sol.
* La voûte est rastérisée depuis son polygone (`tools/levelgen/shapes.py` : échantillonnage 4 × 4 par
  tuile, couverture 0,5) puis fusionnée en rectangles. Les crocs de Pyrrhax, les cristaux du Monolithe,
  les membrures du Kraken et les piliers de la Liche sont des tuiles **sans collision** ; seule la poutre
  de la Fonderie (rangée juste au-dessus des presses, où passait l'ancien toit) est solide.
* La zone de combat de l'arène reste l'ancien rectangle (l'arène que lisent les boss). Sa propriété
  `viewAbove` (264 px, [format](LEVEL_FORMAT.md)) laisse la caméra du combat montrer la voûte au-dessus :
  affichage seulement (les zones réveillées et l'arène des boss restent l'arène elle-même).
* Le Bond titanesque du Monolithe reste hors de vue : au-dessus du toit de son arène, son corps s'efface
  et revient pendant sa chute (affichage seulement ; il était déjà intouchable là-haut).
* Pas de transition : la porte gauche de l'arène, ouverte, se ferme au début du combat, comme avant.

## 2. Les salles des tablettes

Les quinze tablettes de pouvoirs gardent leurs places. Chaque salle prend le plafond, les matériaux et le
décor de son arène :

| Arène | Toit / murs / sol de l'arène | Plafond de la salle | Décor de la salle |
|---|---|---|---|
| Pyrrhax | obsidienne | obsidienne en crocs | aiguilles d'obsidienne, braises roses, cendres |
| Monolithe | roche de nébuleuse | roche de nébuleuse, cristaux | menhirs de runes, cristaux de géode, poussière de géode |
| Kraken | racines / pierre ancienne | métal ancien, bordé de planches | hublots, varech qui ondule, bulles |
| Phénix | racines / basalte | racines tressées | brindilles du nid, plumes dorées, braises |
| Liche | pierre de sanctuaire / pierre ancienne | ogives de sanctuaire | niches à bougies, âmes errantes |
| Titan | métal ancien / obsidienne / métal de forge | obsidienne | bandes de danger, passerelle, chaînes, engrenages, vapeur |
| Singularis | obsidienne | obsidienne | coutures de la coquille, poussière d'étoile, braises |

## 3. Les décors

Tout est texture ou sprite, aucune forme brute :

* l'atlas `sprites/decor/confins_decor.png/.json` (31 sprites, dont 12 animés), dessiné par
  `tools/assetgen/environment/decor_confins.py` (`python3 generate.py decor_confins`, vérifié par
  `validate.py`) et chargé avec les autres atlas de décor ([ASSET_SPEC §20](ASSET_SPEC.md#20-2135-the-arenas-of-the-campaigns-giga-bosses)) ;
* les plans de fond des planètes, teintés pour chaque arène (géode bleue, abysses, aube, crypte, fonderie,
  coquille de l'étoile) et recalés pour ces niveaux plus hauts ;
* six effets de particules de `data/effects/effects.json` : `embers_rose`, `bubbles_rising`,
  `golden_feathers`, `geode_dust`, `soul_motes`, `star_motes` (affichage seulement).

## 4. Générer

Ne jamais éditer les niveaux à la main :

```
python3 tools/levelgen/stellar_core.py     # noyau_03 (et noyau_01, noyau_02, inchangés)
python3 tools/levelgen/confins.py          # confins_01 à confins_06
```

Les plans et le décor de chaque arène sont dans `tools/levelgen/giga_vaults.py` (une fonction par
giga-boss : voûte, matériaux, plafond de la salle, décor de l'arène et de la salle). Puis les étapes de
la campagne : `--seal-levels` (aucune porte à ajouter), `--plan-stations`, `--rate-levels`
([CAMPAIGN_REVISIONS.md § 3](online/CAMPAIGN_REVISIONS.md#3-avant-la-publication--les-étapes-de-la-campagne)).

## 5. Révisions et records

La géométrie change : chaque niveau reçoit une **nouvelle révision** et une nouvelle empreinte, et ses
classements repartent de zéro (`data/levels/kept_records.json` ne garde rien ; les anciens classements
restent lisibles, figés, jamais mélangés). Les règles du jeu ne changent pas : `kSimulationVersion` et
`kRankingGeneration` restent, les autres niveaux gardent leurs révisions et leurs records.

| Niveau | Révision |
|---|---|
| `confins_01`, `confins_02`, `noyau_03` | 11 → 12 |
| `confins_03` à `confins_06` | 9 → 10 |

L'enregistrement en ligne : `server/migrations/0295_campaign_arenas.sql` (`--online-manifest`, les sept
entrées, puis `scripts/levels-migration.mjs`) et le catalogue des défis
(`server/src/challengeCatalog.json`, `scripts/challenge-catalog.mjs`).

---

[← Retour à l'accueil (README)](../README.md)
