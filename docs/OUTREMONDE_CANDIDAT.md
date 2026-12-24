# Le monde à 242 salles : livré dans la 2.200.0

**Figé le 24 décembre 2026** : la grille 242 est dans `GRID` et `DELIVERED`, ses coffres dans `LIVRES[1]`, `--freeze` a récrit
`outremonde_kept.txt`. Les 65 salles d'avant gardent leurs objets et leurs leçons ; 177 sont nouvelles, dont 135 bâties par
20 types du catalogue. 236 créatures, 46 balises, 14 cœurs, 4 grands repères. Empreinte : `outremonde_candidat.py monde <arbre>
242` dit « le monde mesuré ».

* **Preuves au solveur** : 134 salles typées sur 135, 987 preuves sur 988. Pas trouvée : r-8_2, `butin_piege` 4, « du toit du
  kiosque à H0, la troupe debout » (1 012 s, section 1 non finie). « Pas trouvé » ne prouve pas l'impossible.
* **Tension** : elle monte maintenant avec la distance au Seuil (`eloignement`, MONTEE = 0,6), mesurée livraison par livraison.
* **Repères** : un grand repère (arbre creux) tous les 20 passages au moins ; 4 dans ce monde.
* **Cœurs** : 14 pour un plafond de 10, voulu : le jeu change les suivants en vies.
* **Essais** (`OM_FORCE`, `OM_LECON`) : ils ne touchent que les salles de la livraison la plus récente ; les salles livrées
  gardent leur type, leur leçon, et ne comptent pas dans les règles des salles nouvelles.

**Avant le prochain agrandissement** (`outremonde_essai.py` sur le monde à 242 salles, le 24 décembre) : l'étape 0 passe (le monde
se refait à l'octet, 1 403 noms gardés), puis :

1. 56 des 84 cases voisines sont refusées (« no way into ») : les salles du bord sont bâties par un type et n'ont plus la place
   d'un passage. Il faudra des portes réservées sur le bord, ou grandir depuis les 28 cases possibles.
2. L'essai s'arrête aux 28 salles d'un coup : les Racines passeraient 150 salles typées avec un seul type exclusif
   (`voyage_suspendu`) ; les règles 5 et 6 en demandent 2, et `fuyard` n'est jamais posé. Le rendre possible avant d'en ajouter.

Ce qui suit est l'histoire du candidat, gardée pour qui refait un monde.

## Le refaire à l'identique

```
python3 tools/levelgen/outremonde_candidat.py monde <dossier neuf hors du dépôt> 244     # deux secondes, sans le jeu
python3 tools/levelgen/outremonde_candidat.py arbre <dossier neuf hors du dépôt> 244     # l'arbre d'essai (il faut build/bin)
TMPDIR=<à toi> python3 tools/levelgen/outremonde_preuve.py tout <arbre> --preuves <arbre>/preuves.json --fils 3
python3 tools/levelgen/outremonde_carte.py <dossier>/data/outremonde/outremonde.json <image.png>
```

La commande dit « le monde mesuré » (salles, mécanismes, événements ; le butin des coffres et le décor peuvent changer sans
rien ôter aux preuves) ou « PAS le monde mesuré ». Dans le second cas le catalogue ou le générateur a
changé : les preuves et les chiffres ci-dessous ne valent plus, et une autre grille peut être meilleure (`cherche`).

## Les deux grilles

| | 244 (relue par la session principale) | 242 (trouvée après) |
|---|---|---|
| Salles nouvelles | 179 | 177 |
| Typées hors haltes / haltes / ordinaires faute de type | 100 / 36 / 8 | 103 / 34 / 5 |
| Types ; le moins posé | 19 ; `porte_qui_se_referme` 1 fois | 19 ; tous 2 fois au moins |
| Profondeur la plus grande (passages) | 52 | 41 |
| Preuves au solveur | faites (ci-dessous) | **aucune** |

La 242 tient la demande « chaque type au moins deux fois », la 244 non. Forme commune : 23 × 13 cases, deux ailes et trois
racines qui descendent ; images : `docs/media/outremonde_candidat_240.png` (la 244) et
`docs/media/outremonde_candidat_242.png`.

Mesures de la 244 : 14 840 objets (refus à 45 000), fichier 3,5 Mo, générateur 1,6 s, 48 balises, toute salle à 3 passages au
plus d'une balise, aucun couloir sans embranchement de plus de 6 passages, 24 salles de combat, 14 cœurs, `origine` = [-6912, 0].

## Preuves au solveur (244)

132 salles typées sur 136, 961 preuves sur 966. Les quatre en défaut, déjà relancées avec 8 minutes de budget :

| Salle | Type | Preuve non trouvée | Lecture |
|---|---|---|---|
| r-8_4 | grand_puits 3 | bout de la ligne d'éclats, étage 2 | en 4 s, « ne termine pas la catégorie » : cause non cherchée |
| r11_5 | grand_puits 2 | idem, étages 6 et 9 | idem |
| r2_9 | constellation 5 | toutes les étoiles puis la loge depuis O0 | budget épuisé |
| r-11_4 | sol_interdit 4 | de la ligne haute au trésor sans toucher le sol | budget épuisé |

« Pas trouvé » ne prouve pas l'impossible. Pour les reprendre : `--salles r-8_4,r11_5,r2_9,r-11_4 --budget <minutes>`.

## Tests C++ (244)

`cosmic_tests "outremonde|formes|vif |pause m"` depuis `<arbre>/bin`, **sur le jeu d'avant la 2.198.0** : 208 verts, 14 rouges,
887 s.

* Attendus tant que rien n'est figé : `outremonde_kept.txt lists exactly…`, `the delivered world plays the same to the bit`.
* À revoir pour un monde dont l'origine n'est plus 0, 0 : deux « outremonde grand monde » (`a save of 2.191-2.194 is read in the
  delivered world…` exige 0, 0 ; `in a world grown to the left and upward…`).
* `a save of a version released…` : le test oubliait `Save::poser`. Corrigé depuis ; **pas encore rejoué sur le candidat**.
* **`vif 3`, un vrai écart à comprendre** : le nombre de salles payées n'est pas celui des salles. Le test nomme maintenant la
  salle ; pas encore rejoué. Le monde rend 233 créatures battues, 41 455 points avec la gardienne.
* L'arbre n'a pas tous les fichiers : quatre `pause menu`, le film de l'Antichambre, et sans doute les trois qui chargent un
  niveau de la campagne (`platforms and camera zones`, `no route drawn up`, `compagnons écrans`) — à vérifier.

Pas mesurés : le pas de simulation et le chargement de ce candidat (`COSMIC_OM_BANC`, `tests/test_outremonde_charge.cpp`), les
mécanismes par zone, les tests du serveur.

## L'essai du générateur

`outremonde_essai.py`, après la fusion de la 2.198.0 : **2 échecs**, « types, livraison 2 » et « fins de salle » (il était à 0
avant). Les deux attendent que le type d'essai `essai_coeur_cache` soit tiré ; il ne l'est plus depuis que des types ont rejoint
le catalogue (l'essai imprime « 0 de ces nouveautés », et rien de livré n'y change ni ne s'y perd). À régler dans l'essai avant de
figer : tirer ce type à coup sûr (`OM_FORCE`), sans retirer l'exigence.

## Les pièges

* La place manque à certains types (niche, estrade, bande contre un mur) à cause des **portes et de leurs escaliers**, pas du
  remplissage : le type est déjà tiré avant le remplissage ordinaire. Il leur faut une impasse ; c'est pourquoi la réserve des
  coffres prend d'abord les carrefours (`reserver`).
* La règle 3 (une signature deux fois) borne les salles typées à environ deux fois le nombre de variantes écrites.
* Tout changement du catalogue, des coffres (`tirer`) ou des tablettes **refait** le candidat : figer en dernier.
* Un seul `cosmic_tests` à la fois, et ne rien fusionner dans le dépôt pendant qu'un arbre tourne (ses données sont des liens).

## Attendu par d'autres sessions, pas fait

* Deux tablettes de plus aux Racines (Tir chargé au milieu, Bouclier au fond, sur un chemin qu'on ne peut pas manquer avant
  l'antre) et `K.lecon(R)` : le pouvoir de la tablette ancêtre la plus proche, à 6 passages au plus, sinon `None`.
* Bois flotté (~40 ramassages, et dans ~15 coffres), un plan de serre, 6 à 8 graines : seulement quand ces objets sont prêts.
* Déjà fusionnés : les deux marchands du Seuil et les trois trésors des coffres. Reste, si elle n'y est pas, la ligne du gardien pour les
  salles « champion » : écrite par la session Combat, à fusionner **avant** de figer.

## Livrer

Fait pour la 2.200.0 (voir en tête). Pour un monde suivant : la même liste, dans le même ordre, puis une ligne dans la table
de `vif 3`, les empreintes de `tests/test_outremonde_charge.cpp`, un témoin (`outremonde_temoin.py <version>`), les comptes de
`OUTREMONDE.md` et de la page des salles, les types d'objets dans `server/scripts/outremonde-types.mjs`.
