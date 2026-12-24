# Racines suspendues, seconde vague « à rôle » : notes d'intégration (à appliquer APRÈS 2.200.0)

Rien de ce qui suit n'est appliqué. Les scripts sont poussés **dormants** : aucune image sous `assets/`, aucune définition sous
`data/`, rien dans le jeu. Ces notes disent ce qu'il faudra faire, et ce qui diffère des fiches.

## Ce qui est livré

- `tools/assetgen/characters/om_kit_racines2.py` : le kit de la vague (marques des fiches P/E/T/EFFACE, cœur à six niveaux, crête
  couchée/dressée, coupes en moitiés, aides de mort). Démonstration : `python3 om_kit_racines2.py --demo FICHIER.png` ;
  vérification : `python3 om_kit_racines2.py`.
- Dix créatures, un script chacune : `outremonde_baliveau.py`, `_couvain.py`, `_greffon.py`, `_cupule.py`, `_ombelle.py`,
  `_volubile.py`, `_tuteur.py`, `_aubier.py`, `_ecorce.py` (boss), `_eperviere.py` (boss volant).
- La planche des tirs : `tools/assetgen/outremonde_projectiles_racines_roles.py` (drupe, volute, ligule ; 16×16, pivot [8, 8],
  4 images à 14 i/s, en boucle, dans cet ordre).
- Chaque planche a été relue, critiquée par un relecteur neuf qui n'avait pas vu le script, puis retouchée.

## Attention : `outremonde_sheets.py` sans identifiants

`tools/assetgen/characters/outremonde_sheets.py` importe tous les `outremonde_*.py`. Lancé **sans identifiants** (et sans
`--assets`), il écrirait aussi ces dix planches dans `assets/`. Aucune CI ne le lance (vérifié), mais d'ici l'intégration :
toujours lui donner les identifiants voulus, ou `--assets <dossier hors dépôt>`.

## Cadres agrandis par rapport aux fiches

Les dessins de repos des fiches touchaient souvent le bord de l'image (et les poses en sortaient). Chaque planche a donc un cadre
plus grand, le dessin y est décalé de `SHIFT` ; **la boîte et le pivot suivent le dessin**. Les JSON générés portent déjà le bon
pivot ; ce sont les valeurs de `data/enemies/<id>.json` (taille, origines des attaques relatives au pivot) qu'il faut recaler si
elles ont été calculées sur l'image de la fiche. Les origines comptées depuis le pivot ne changent pas.

| id | fiche | planche livrée (boîte = boîte de la fiche + SHIFT) | SHIFT | clips (images) |
|---|---|---|---|---|
| baliveau | 48×64, pivot [26, 62] | 62×65, pivot [36, 64], boîte x 29..43 y 24..64 | (10, 2) | idle 6, walk 6, telegraph 5, attack 4, hurt 2, death 8 |
| couvain | 56×48, pivot [28, 46] | 64×50, pivot [32, 48], boîte x 17..47 y 18..48 | (4, 2) | idle 6, telegraph 6, summon 4, hurt 2, death 8 |
| greffon | 36×40, pivot [18, 38] | 58×48, pivot [24, 46], boîte x 17..31 y 20..46 | (6, 8) | idle 6, walk 6, telegraph 5, attack 4, hurt 3, death 7 |
| cupule | 32×44, pivot [16, 42] | 58×54, pivot [30, 52], boîte x 24..36 y 32..52 | (14, 10) | idle 6, walk 5, run 6, hurt 2, death 8 |
| ombelle | 48×44, pivot [24, 42] | 58×46, pivot [29, 44], boîte x 24..34 y 22..44 | (5, 2) | idle 6, move 6, hurt 2, death 8 |
| volubile | 46×36, pivot [20, 34] | 65×41, pivot [27, 39], boîte x 18..36 y 21..39 | (7, 5) | idle 6, walk 6, telegraph 5, attack 4, dizzy 4, hurt 2, death 8 |
| tuteur | 40×60, pivot [20, 58] | 70×62, pivot [35, 60], boîte x 25..45 y 14..60 | (15, 2) | idle 8, hurt 2, death 8 |
| aubier | 44×44, pivot [20, 42] | 57×50, pivot [24, 48], boîte x 14..34 y 18..48 | (4, 6) | idle 6, walk 6, telegraph 5, attack 4, recover 4, hurt 2, death 8 |
| ecorce | 144×104, pivot [74, 100] | 166×106, pivot [76, 104], boîte x 48..104 y 44..104 | (2, 4) | idle 8, walk 8, telegraph_belier 6, belier 6, telegraph_claque 6, claque 4, telegraph_bourriche 5, bourriche 4, telegraph_racines 6, racines 4, recover 6, roar 8, hurt 2, death 8 |
| eperviere | 128×112, pivot [64, 88] | 132×136, pivot [66, 110], boîte x 44..88 y 66..110 | (2, 22) | idle 8, move 8, telegraph_fauche 6, fauche 6, telegraph_effeuillage 6, effeuillage 4, telegraph_rafale 5, rafale 6, telegraph_moulinet 5, moulinet 4, recover 6, roar 8, hurt 2, death 8 |

Toutes les planches ×4 restent sous 16 384 px de côté et 67 108 864 pixels (la plus grande : l'Épervière, 4 224 × 7 616).

## Écarts assumés avec les fiches (à reporter dans les fiches ou à revoir)

- **Cœur n1** : la fiche dit « grossi d'1 px, plein et centre éclaircis d'un ton ». Le ton suivant de la palette étant le ton
  clair, n1 se confondait avec n2. Le kit garde donc le plein au ton vif (grossi d'1 px) et grossit le centre au ton clair ; n2 est
  inchangé (plein clair dans un anneau vif). Un relecteur l'a demandé deux fois.
- **Cœurs à quatre marques** (Tuteur, L'Écorcé, L'Épervière : un anneau #2fb98a ou #e08a2c autour du cœur clair) : le niveau
  s'applique au « cœur clair » ; l'anneau reste, et prend les tons éteints à la mort.
- **Bandes ajoutées pour la lisibilité** : un jour sombre entre les fanions du Baliveau, quatre entailles à jour entre les festons
  du Couvain et ses griffes en trois pointes, un troisième tour de ligature au Greffon (la fiche en annonce trois), trois écailles
  en arc à la Cupule, une gorge de crête arrondie et une vrille ouverte à la Volubile.
- **Planche des tirs** : les dessins de la fiche touchaient le bord du 16×16 ; la queue et la feuille de la drupe, et la ligule
  (13 px de long au lieu de 15), sont rentrées d'un ou deux pixels. Les tirs gardent leur rayon de coup.
- **Aubier** : au repos, la plaie du dos (x 5..18) déborde déjà du dos (x 10..20) ; « le n2 dépasse de la silhouette » ne fait donc
  pas de différence de forme. Défaut de la fiche, laissé tel quel : à trancher (rentrer la plaie à x ≥ 9 changerait l'ombre).
- **Couvain, mort image 2** : la fiche parle de « cire brisée », le Couvain n'a pas de cire. Dessiné sans.
- **Volubile, Écorcé** : `dizzy` et `belier` sont des clips en boucle (loop=True écrit dans le script, comme le `dizzy` du Tufarque).

## Ordre d'intégration proposé (après 2.200.0)

1. Générer les planches ×1 dans `assets/` : `python3 tools/assetgen/characters/outremonde_sheets.py baliveau couvain greffon cupule
   ombelle volubile tuteur aubier ecorce eperviere` et `python3 tools/assetgen/outremonde_projectiles_racines_roles.py`.
2. Définitions dans `tools/contentgen/outremonde.py` (Couvain d'ombre = planche du Couvain, sa fiche est dans celle de l'Ombelle) ;
   tailles et origines recalées sur le tableau ci-dessus.
3. Tirs : ajouter `outremonde_projectiles_racines_roles` à la liste où le jeu cherche les planches de tirs (`kMoreProjectiles`).
4. Traductions (`data/i18n/en.json` : noms et descriptions anglaises données dans chaque fiche), catalogues, éditeurs, placement des
   salles par `tools/levelgen` (jamais à la main), puis `--i18n-audit`.
5. Si une règle de simulation change (totem du Tuteur, étourdissement de la Volubile…) : `kSimulationVersion` et les empreintes
   de `tests/test_determinism.cpp`.
