# Atelier du bestiaire de l'Outremonde

Matériel de travail pour dessiner et brancher une région du bestiaire de l'Outremonde
(huit créatures, un gardien, une planche de tirs). Rien ici n'est lu par le jeu ni par ses tests.

## Les quatre temps d'une région

1. **Conception** — les fiches : une par créature, `_style.md` (direction artistique de la région),
   `_projectiles.md` (les tirs), et `conception.json` (la même chose, structurée). Elles sont
   relues deux fois (moteur, puis jeu et originalité) avant tout dessin.
2. **Kit** — les pièces de dessin de la région (palette, matières, cœur, crête, mort type),
   écrites une fois, avec une planche de démonstration ; les dessinateurs ne font qu'assembler.
3. **Dessins** — un script Python par créature (`tools/assetgen/characters/outremonde_<id>.py`),
   planche ×1 dans `assets/`, ×4 à côté (hors dépôt), chaque planche regardée, critiquée par un
   œil neuf, retouchée.
4. **Intégration** — définitions (`tools/contentgen/outremonde.py`), planche de tirs
   (`kMoreProjectiles`), parties de frappe du gardien, nom de la région, traductions, catalogues,
   tests et docs.

## Ce que contient ce dossier

- `notices/` — ce que le moteur permet (format d'un ennemi, les types d'attaque, le bloc boss,
  les planches, les registres et les éditeurs). Écrites le 22 décembre : **le code fait foi**.
- `modeles/` — les consignes qui ont servi aux régions déjà faites, telles quelles (des scripts
  d'atelier : seul leur TEXTE compte ici). `conception.js` est celui de la Cité des engrenages,
  `kit.js`, `dessins.js` et `integration.js` ceux des Lacs du dessous. `<atelier>` y désigne un
  dossier de travail hors dépôt ; les chemins sous `<atelier>` n'existent pas ici. À adapter à la
  région, jamais à recopier : chaque région a ses signes, ses matières et ses pièges.
- `<région>/` — les fiches d'une région en cours (`conception.json`, `fiches/`). **Provisoire** :
  ce dossier est supprimé dans le commit qui intègre la région au jeu.

## Règles communes à toutes les régions

- Chaque créature a un **cœur lumineux** et une **crête** : pendant toute annonce d'attaque le
  cœur gonfle et blanchit, la crête se dresse ; à la mort le cœur s'éteint dès la 2e ou 3e image.
- On reconnaît chaque créature à son **ombre** (le bestiaire montre en ombre ce qu'on n'a pas
  rencontré) ; elle regarde à droite ; jamais de giga-boss dans ce monde.
- Rien qui rappelle un personnage ou un ennemi d'un jeu, d'un film ou d'un livre existant.
- Toutes les images sortent de scripts (numpy + Pillow), ×1 puis ×4 du **même** dessin ; on ne
  modifie jamais une planche déjà livrée, on en ajoute.
- Une « attaque inédite » est une combinaison neuve de ce que le moteur sait déjà faire : une
  règle nouvelle changerait la version de la simulation.

## La Cité des engrenages (sixième région) — où en est-on

- **Conception : faite** (version 3, après deux contre-épreuves) : `cite/conception.json`,
  `cite/fiches/` (une fiche par créature, `_style.md`, `_projectiles.md`) et trois aperçus dans
  `cite/apercus/` (ombres, couleurs, poses dressées : des ESQUISSES de conception, pas des planches).
  Rien n'a été compilé ni joué : les chiffres des fiches viennent du code relu et de scripts qui
  l'imitent ; le dessinateur vérifie dans le code ce dont il se sert.
- **Kit et dessins : à faire**, dans cet ordre, avec ces règles propres à cette région :
  - le kit va dans un module NEUF, `tools/assetgen/characters/om_kit_cite.py` (un nom qui ne
    commence pas par `outremonde_` : `outremonde_sheets.py` importe tout `outremonde_*.py` comme une
    créature). Il importe `outremonde_common` et y ajoute sa palette (`PAL["cite"]`) à l'import ;
    **on ne modifie pas `outremonde_common.py`** (une autre région y a des changements en attente) ;
  - un script par créature, `outremonde_<id>.py`, qui importe le kit ; la planche de tirs dans
    `tools/assetgen/outremonde_projectiles_cite.py` ;
  - les scripts sont poussés **dormants** : aucune image ni animation sous `assets/`, aucune
    définition sous `data/` tant que l'intégration n'a pas commencé (les planches se régénèrent à
    l'identique depuis les scripts ; `outremonde_sheets.py --assets <dossier hors dépôt>` et
    `--scale 4 --out <dossier>` servent à regarder) ;
  - chaque planche est regardée par son auteur, puis critiquée par un œil neuf qui n'a pas vu le
    script, puis retouchée ; la planche de contact (`--contact <dossier>`) sert de preuve.
- **Intégration : plus tard**, après celle des Lacs du dessous (les deux touchent les mêmes
  fichiers : définitions, planche de tirs, noms, traductions, comptes des tests).

## Les Racines suspendues, deuxième vague « à rôle » — où en est-on

- **Conception : faite** (version 3) : `racines_roles/conception.json`, `racines_roles/fiches/` (Baliveau,
  Couvain, Greffon, Cupule, Ombelle, Volubile, Tuteur, Aubier ; deux boss de salle, L'Écorcé et L'Épervière ;
  `_style.md`, `_projectiles.md`, `_monde.md` : tout ce que l'intégration devra toucher) et les ombres dans
  `racines_roles/apercus/`. Des esquisses, rien n'a été joué.
- **Kit et dessins : à faire**, avec les mêmes règles que la Cité (module neuf `om_kit_racines2.py`,
  scripts dormants, planche de tirs `tools/assetgen/outremonde_projectiles_racines_roles.py`).
- **Intégration : plus tard**, chaque définition dans la livraison où une salle la pose (`_monde.md`, B).

## Les Racines suspendues, formes aînées — où en est-on

- **Conception : arrêtée à la version 2** : `racines_ainees/conception_v2.json`, `racines_ainees/fiches/` (huit formes
  aînées, deux boss errants), ombres dans `racines_ainees/apercus/`.
- **Avant de dessiner** : écrire la version finale avec `racines_ainees/contre_epreuve.md` (question de la Radicelle
  aînée, piqué de la Phyllie aînée, volées de La Haute Voile près d'un mur, nom « Le Déraciné » à changer, trois
  ombres à revoir). `racines_ainees/definitions_v3.json` est un début de réponse, ni relu ni essayé en entier.
