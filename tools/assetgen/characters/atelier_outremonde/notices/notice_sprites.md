## 1. Ce qui existe

Générateurs Python 3 (numpy + Pillow, graines fixes, aucun README), lancés depuis `/home/user/PlatformGame` :

- `/home/user/PlatformGame/tools/assetgen/characters/raster.py` : `Mat(rampe clair→sombre, outline, emissive, thresholds)` (l. 76) ; `Canvas` (l. 125) et `TCanvas` (l. 611 : rotation, décalage, `scale=(sx, sy)`) avec `ellipse`, `disc`, `capsule`, `chain`, `poly`, `line` et leurs variantes `t…` ; `part(line=…)` pour les traits intérieurs ; `ik2` pour les membres ; `render()` (l. 362) pose la lumière haut-gauche (`LIGHT3`, l. 21) en tons francs, puis le contour d'un pixel (`outline_pass`, l. 487) ; sur l'image rendue : `flip_h` (miroir), `recolor`, `shift`, `paste`.
- Palettes : `/home/user/PlatformGame/tools/assetgen/common/palette.py` (`OUTLINE` `#0b0f1e`, `STONE`, `CYAN`, `VIOLET`, `AMBER`, `ACID`, `DANGER`), `/home/user/PlatformGame/tools/assetgen/characters/materials.py`, et `/home/user/PlatformGame/tools/assetgen/characters/drakonys_common.py` (`TYPES`/`PAL` par élément ; pièces `Head`, `limb`, `foot`, `wing`, `fin`, `tube`, `horn`, `flame`, `crystal`, `teeth`, `eye` ; écailles bruitées `_scales` ; `plate()` pour une planche de concepts).
- Effets au pixel : `/home/user/PlatformGame/tools/assetgen/characters/effects.py` (`dissolve`, `flash`, `sparkle`, `burst`, bruit à graine). Boss : `boss_a_common.py` (`mat`, `bezier`, `motes`, `ring`) et `boss_c_common.py` (`Pose`, `TIMING`, `standard_clips`, `build_sheet`), même dossier.
- Assemblage : `/home/user/PlatformGame/tools/assetgen/characters/sheet.py`, `Sheet(texture, fw, fh, pivot)` ; `add(nom, images, fps|durations, loop, next, events=[(image, nom)])` (l. 63) : une rangée par clip, dans l'ordre des `add`, largeur = le clip le plus long ; `save("animations/<id>.json")` écrit `assets/sprites/enemies/<id>.png` et le JSON. **Le JSON est généré, jamais écrit à la main.**

Convention (`/home/user/PlatformGame/docs/ASSET_SPEC.md` § 2, 4, 14) : tout regarde à droite, fond transparent, 1 texel = 1 pixel du monde, `pivot` = bas-centre de la boîte de collision (volants compris). Clips exigés par `/home/user/PlatformGame/tests/test_content.cpp` (l. 53-61) : `idle`, `hurt`, `death` ; `defend` si `canDefend` ; `teleport_out` et `teleport_in` pour un téléporteur au sol ; tout clip d'attaque nommé autrement que `telegraph`/`attack`. Replis (`/home/user/PlatformGame/game/enemies/Enemy.cpp`, `playClip`, l. 86) : `walk`↔`move`, `telegraph*`→`telegraph`, `summon`/`roar`/`defend`→`idle`. Nombres d'images usuels : idle 4-6, walk/move 6, telegraph 3-6, attack 4-5, hurt 2, death 6-8 ; un boss ajoute telegraph_special 6, special 4 (boucle), summon 6, roar 8, death 10-14. Événements admis : `footstep`, `hit`, `fire`, `impact`, `sfx:<son>` ; pour les ennemis, le jeu ne consomme que `footstep` et `sfx:` (`onAnimEvent`, l. 1044) : `fire`/`hit` marquent seulement l'image du coup.

Tailles de cadre relevées (207 planches) : petit 24x16, 24x20, 24x24, 32x24 ; moyen 32x32, 48x48 ; mini-boss 96x96 ou 160x112 ; boss 112x112, 128x96, 128x112, 128x128. De 192x192 à 320x320 : giga-boss, exclus.

×2/×4 : pas un agrandissement, le même dessin rendu plus fin (`Canvas.SCALE`, `Canvas.SS` pour le lissage, `Sheet.SCALE`). Pour des planches d'ennemis, seul `/home/user/PlatformGame/tools/assetgen/characters/drakonys_sheets.py` l'expose : `python3 tools/assetgen/characters/drakonys_sheets.py --scale 4 --out DIR [id…]` (`build_fine`, l. 492) écrit `DIR/sprites/enemies/<id>.png`, sans JSON, jamais dans `assets/`. Règles (§ 22 ; `/home/user/PlatformGame/docs/ASSET_OVERRIDES.md` § 8) : exactement ×2 ou ×4 de l'original, côtés ≤ 16 384, ≤ 67 108 864 pixels, 16 Mo par PNG ; cadres, pivots et parties de coup restent en pixels logiques.

Proposer (`/home/user/PlatformGame/docs/online/API_KEYS.md`) : `build/bin/cosmic-assets propose sprites/enemies/<id>.png --file DIR/sprites/enemies/<id>.png`, un fichier par appel, l'échelle se déduit de la taille. Clé : variable `COSMIC_ASSETS_KEY` (prioritaire) ou clé enregistrée par `login`, droit `propose` ; serveur : `--server`, sinon celui de la clé, sinon `COSMIC_ONLINE_URL`, sinon le `data/online/config.json` voisin de l'outil. Codes : 0 accepté, 1 refusé, 3 clé absente. Rien n'est publié : un humain essaie puis publie. Le site accepte aussi un `.zip` de PNG du même nom (`/home/user/PlatformGame/docs/online/SITE.md`). Dans mon shell, `COSMIC_ASSETS_KEY` et `COSMIC_ONLINE_URL` sont absentes.

Contrôles : `review.py` (planche-contact), `validate.py` (registre `ANIMS`), `/home/user/PlatformGame/tests/test_hitparts.cpp`, `/home/user/PlatformGame/tests/test_asset_hires.cpp` ; la CI lance `python3 tools/assetgen/hitparts.py --check`. Aucun `tests/test_assets*.cpp` n'existe.

## 2. Recette

1. Créer `tools/assetgen/characters/outremonde_<famille>.py` (classe avec `W, H`, `BOX`, `draw(pose)`) et `outremonde_sheets.py` calqué sur `drakonys_sheets.py` (`builders`, `build`, `build_fine`, `--scale`/`--out`) ; pivot = `[(x0 + x1) // 2, y1]` de `BOX`.
2. Tout dessiner sur le canevas, effets compris (`with_fx`, l. 52 ; `dissolve` local, l. 135) ; garder la gueule (`self.mouth`) pour l'`origin` des attaques.
3. `python3 tools/assetgen/characters/outremonde_sheets.py [id…]` : PNG x1 et JSON dans `assets/`.
4. À l'œil : `python3 tools/assetgen/characters/review.py <dossier-de-sortie> <id…>` (agrandi ×3 à ×8, grille, libellés « clip (n) »), puis lire les PNG.
5. Boss : sans champ `parts`, profil `silhouette` (une partie `corps`) ; sinon `cv.tag = "tête"`…, entrée dans `RIGS` (`/home/user/PlatformGame/tools/assetgen/hitparts.py`, l. 61), `"parts": {"profile": "rig", "roles": …}` dans `data/enemies/<id>.json`, puis `python3 tools/assetgen/hitparts.py --rig-labels --only <id>`, puis `--check`.
6. `python3 tools/assets/code_refs.py` (met à jour `data/assets/asset_versions.json`, exigé par `tests/test_new_badges.cpp`).
7. ×4 : `--scale 4 --out DIR` hors dépôt, réduire une copie au quart pour juger la silhouette, puis proposer.

## 3. Pièges

- `test_hitparts.cpp` l. 151 : `CHECK(bosses == 67)` ; chaque boss ajouté (bloc `boss`, famille `miniboss`) change ce nombre et doit avoir des parties sur chaque image de chaque clip : aucune image vide, même en fin de `death`.
- `hitparts.py` sans `--only` supprime les JSON inconnus de `assets/hitparts` ; le profil `rig` s'arrête si le générateur ne redonne pas exactement la planche installée.
- Le serveur refuse (422) un chemin absent du paquet d'assets publié : la planche x1 doit être livrée dans une version avant toute proposition ×4.
- `effects.py`, `motes`, `shake` ignorent `SCALE` : à éviter pour une planche destinée au ×4.
- ×4 impossible au-delà de 4 194 304 pixels ou 4 096 de côté en x1 : passer à ×2 (cf. `GIANT`, l. 489) ; une famille entière à la même échelle.
- Boss à parties : l'animation avance dans `fixedUpdate` (`Enemy.cpp`, l. 284) ; durées des clips et parties de coup entrent dans la simulation (`kSimulationVersion` si un boss existant change).
- `validate.py` ignore toute planche absente de `ANIMS` (les Drakonys n'y sont pas) et `generate.py` n'appelle pas `drakonys_sheets.py`.
- Ne jamais afficher une clé ; aucun PNG ×K dans le dépôt.

## 4. Exemples à copier

1. `/home/user/PlatformGame/tools/assetgen/characters/enemy_glowmite.py` : 117 lignes, 24x16, six clips (x1 seulement).
2. `/home/user/PlatformGame/tools/assetgen/characters/drakonys_dragonlets.py` avec `dragonlet_sheet` (`drakonys_sheets.py`, l. 429) : 32x24, six clips, x1 et ×4.
3. `/home/user/PlatformGame/tools/assetgen/characters/drakonys_minibosses.py` avec `miniboss_sheet` (l. 167) : mini-boss 160x112 étiqueté, neuf clips ; `/home/user/PlatformGame/tools/assetgen/characters/boss_c_mycelia.py` pour un boss 128x112 à treize clips (x1).

Phénix (`/home/user/PlatformGame/tools/assetgen/characters/boss_h_phenix.py`) : plumage sombre fixe, lumière sur cinq tons `P0..P4` échangés à chaque phase ; reprendre l'idée, pas son cadre 256x192 de giga-boss.

Non vérifié : aucun générateur lancé (lecture seule), donc ni le rendu ×4 ni un envoi réel ; je n'ai pas trouvé comment les ×2 des anciens boss ont été produits. Risque : Pillow 13.0.0 ici contre 12.3.0 en CI.