[← Retour : Spécification des assets](ASSET_SPEC.md) · [Accueil (README)](../README.md)

# Prompts pour les IA d'images (sprites, décors, fonds, icônes, illustrations)

Ce guide sert à faire dessiner par une IA d'images (Copilot ou une autre) des textures qui ressemblent au
jeu, et à faire travailler **plusieurs IA dans le même style**. Les règles viennent du style réel du jeu
([ASSET_SPEC.md](ASSET_SPEC.md)). Le résultat se renvoie par le site de gestion ou par
`cosmic-assets propose` ([online/API_KEYS.md](online/API_KEYS.md)), puis on l'essaie dans son jeu avant de
publier.

Les prompts sont en anglais : les IA d'images suivent en général plus précisément les consignes techniques
en anglais. Les explications sont en français.

Deux styles possibles :

* **pixel art à la taille de l'original** (§ 1 à § 7) : le style actuel du jeu ;
* **style lisse haute résolution** (§ 8, depuis la 2.151) : une texture 2 ou 4 fois plus détaillée, au
  dessin net et lisse proche du vectoriel, que le jeu dessine à la taille de l'original.

## 1. La méthode, en 4 blocs

Chaque demande se compose toujours de la même façon, dans cet ordre :

1. le **bloc de style commun** (§ 2), copié tel quel, sans jamais le changer d'une IA à l'autre ;
2. le **bloc de palette** de la planète (§ 3) ;
3. le **gabarit du type d'asset** (§ 4), rempli avec les valeurs de la fiche de l'asset (taille, grille,
   animations) ;
4. le **bloc « à éviter »** (§ 5).

Joignez à chaque demande les **mêmes 2 ou 3 images de référence** : des textures déjà validées de la même
famille, plus `original.png` et `gabarit.png` de la fiche (.zip) de l'asset.

### Le point le plus important : dessiner en grand, réduire ensuite

Les IA d'images ne savent pas produire une vraie image de 24 × 16 pixels. Demandez donc l'image **8 fois
plus grande**, où chaque pixel du jeu est un carré net de 8 × 8, puis réduisez-la à la taille du jeu
**sans lissage** (« plus proche voisin »). Pour un sprite de 32 × 32, demandez 256 × 256 ; pour une
planche de 10 × 30 images de 32 × 32, demandez une image par animation (voir § 4.1), pas la planche
entière.

## 2. Bloc de style commun (à coller en tête de chaque prompt)

```text
STYLE — "Cosmic Platformer" (keep exactly this style for every image):
- Crisp 2D pixel art for a side-scrolling platformer, native resolution 480x270, rendered at 8x scale:
  every game pixel is a perfectly square, hard-edged 8x8 block. No anti-aliasing, no blur, no sub-pixel detail.
- Limited palette (see PALETTE block), flat colour areas with 2-3 tone shading ramps, no gradients
  except for glowing light.
- 1-pixel dark outline (#0b0f1e or a darker shade of the local colour) around characters, enemies and props.
  Glowing parts have no outline on their lit side.
- Light comes from the top-left. Shadows toward the bottom-right.
- Mood: alien worlds at dusk, ancient technological ruins, bioluminescent glows (cyan, violet, amber).
- Characters and enemies face RIGHT, side view, feet on the bottom row, centred horizontally.
- Readable silhouette at 1x: big simple shapes first, small details last. Enemies look hostile
  (red / pink / amber accents, visible eyes).
- Transparent background unless told otherwise.
```

## 3. Blocs de palette par planète

Pour Sylvanox, les couleurs exactes du jeu ; pour les autres planètes, la direction artistique documentée.
Le mieux reste de joindre `palette.png` de la fiche de l'asset (« Couleurs de l'original »).

```text
PALETTE — Sylvanox (use only these colours, small shading variations allowed):
outline #0b0f1e | night sky #121a33 #1a2747 #22365a #2e4a73 | ruin stone #1d2b3a #2a3e4f #3b5466 #577286 #7d97a8
moss #0f3b3a #135c50 #1f8a6a #35b583 | cyan glow #1fb8b0 #39f0d8 #8ffff0 #e6fffb | violet glow #6a2bb8 #b04cff #e08aff
amber tech lights #c8741f #ffb347 #ffd98a | toxic acid #2f7a1a #4fbf26 #9dff3a #e4ffb0 | enemy accents #a3123a #ff4d6d #ff8a3d
```

```text
PALETTE — Pyralis: basalt and charcoal greys, lava oranges and yellows, obsidian glints, rusted metal. Outline #0b0f1e.
PALETTE — Glacior: deep navy, ice blues, snow whites, frost cyan, aurora green and violet. Outline #0b0f1e.
PALETTE — Aethra: deep violet night (#0a0618, #3a1c5e), sanctum stone #6e6698, nebula rock #4a3474, prismatic highlights.
PALETTE — Les Confins: cracked black glass over living fire, purple sky, falling ash, ember orange glows.
```

Le personnage Nova garde partout sa combinaison `#e8eef5 #c3d0de #9fb3c8 #6c819a`, sa visière
`#39f0d8 #8ffff0` et son écharpe `#b8421e #ff7a45 #ffb08a`.

## 4. Gabarits par type d'asset

Remplacez ce qui est entre `<…>` par les valeurs de la fiche (`fiche.md`) de l'asset.

### 4.1 Sprite animé (personnage, ennemi, objet)

Une demande **par animation** (une ligne de la planche), pas pour la planche entière : les IA tiennent bien
mieux 6 images qu'une planche de 300.

```text
[STYLE block] [PALETTE block]
SUBJECT: <name> — <short description from the fiche, e.g. "small bioluminescent beetle, glowing cyan back, red eyes">.
SHEET: one horizontal strip of <N> frames, each frame exactly <W>x<H> game pixels (<8W>x<8H> px at 8x scale),
frames side by side with no gap, same character size and position in every frame.
ANIMATION: "<clip>" — <what happens frame by frame, e.g. "walk cycle: legs alternate, body bobs 1 pixel">.
The character's feet stay on the bottom row; the body stays centred on the same vertical axis.
Same design, colours and proportions in every frame (match the reference images exactly).
```

### 4.2 Boss (grande planche)

Même gabarit que 4.1, une animation à la fois, en ajoutant :

```text
This is a large boss (<W>x<H> game pixels per frame). Keep the exact same silhouette, armour pieces and
glowing core in every frame. Telegraph frames must clearly announce the attack (raised limbs, brightening glow).
```

### 4.3 Objet de décor ou image fixe (prop)

```text
[STYLE block] [PALETTE block]
SUBJECT: <name> — <description>. A single prop, <W>x<H> game pixels (<8W>x<8H> px at 8x scale),
anchored at the bottom centre, transparent background, side view.
```

### 4.4 Fond à parallaxe (backgrounds)

Les fonds font 640 × 360, se raccordent horizontalement et sont transparents sauf le ciel. Chaque planète a
six calques : `sky` (0), `far` (0,12), `mid` (0,3), `near` (0,55), `abyss` (0,5), et un calque de premier plan.

```text
[STYLE block, but: "rendered at 3x scale (each game pixel a 3x3 block)"] [PALETTE block]
BACKGROUND LAYER "<layer>" for planet <planet>: 640x360 game pixels (1920x1080 at 3x),
horizontally SEAMLESS (the left edge continues the right edge exactly).
<layer content, e.g. "far: very distant floating ruins and megastructure silhouettes, low contrast, mist">.
Transparent everywhere except the drawn shapes (the sky layer is the only opaque one).
Less contrast and detail the farther the layer is.
```

### 4.5 Tuiles de terrain (tilesets)

Les atlas de tuiles (256 × 64, cases de 16 × 16 avec leurs bords et leurs coins) sont trop précis pour une
IA. Faites-lui dessiner seulement l'**échantillon de matière** ; la découpe en bords et coins se fait ensuite
par programme.

```text
[STYLE block] [PALETTE block]
A tileable square texture sample of "<material>" (e.g. "ancient ruin stone with glowing cyan veins"),
64x64 game pixels at 8x scale, seamless on all four sides, flat front view, no perspective.
Plus a separate 64x16 strip of its top surface (moss / snow / ash lip) seen from the side.
```

### 4.6 Icônes (interface, pouvoirs, médailles, HUD)

```text
[STYLE block] [PALETTE block]
A set of <N> game icons, each exactly <S>x<S> game pixels (<8S>x<8S> px at 8x scale), in one row, no gap:
<icon 1>, <icon 2>, ...
Bold readable shapes centred in each cell with a 1-pixel margin, 1-pixel dark outline, same lighting
(top-left) and same line weight for every icon. Transparent background. No text, no letters.
```

### 4.7 Illustrations des histoires (images de 960 × 540)

```text
[STYLE block, but: "detailed pixel-art illustration, rendered at 2x scale (each game pixel a 2x2 block)"]
[PALETTE block]
A cinematic story illustration, 960x540 game pixels (1920x1080 at 2x), 16:9:
<scene description from the story>. Characters exactly as in the reference images (same colours,
proportions, scarf, visor). Strong silhouette, clear focal point, dusk lighting from the top-left.
```

## 5. Bloc « à éviter » (à coller à la fin de chaque prompt)

```text
AVOID: blur, anti-aliasing, soft edges, photorealism, 3D render, painterly brush strokes, noise, JPEG artefacts,
text, letters, logos, watermark, signature, frame or border, drop shadow on the background, perspective views
(top-down or 3/4), characters facing left, extra limbs, inconsistent sizes between frames.
```

## 6. Faire travailler plusieurs IA dans le même style

* **Les mêmes blocs, mot pour mot** : le bloc de style (§ 2), la palette (§ 3) et le bloc « à éviter » (§ 5)
  ne changent jamais. Seule la partie « sujet » change.
* **Les mêmes images de référence** jointes à chaque demande, choisies une fois pour toutes : commencez par
  faire valider 3 à 5 images d'une famille, puis donnez-les comme modèles à toutes les IA.
* **Une seule IA par famille** : tous les ennemis d'une planète par la même IA, toute l'interface par la même.
  Un écart de style se voit bien moins entre deux familles qu'à l'intérieur d'une famille.
* **Graine ou référence de style** : si l'IA en propose (graine, « style reference »), réutilisez toujours la
  même valeur.
* **Toujours réduire sans lissage** à la taille du jeu, puis ramener les couleurs à la palette : deux IA
  différentes donnent alors des images bien plus proches.
* **Comparer avant de publier** : la nouvelle image à côté de ses voisines de la même famille, puis
  « Essayer d'abord dans mon jeu » sur le site.

## 7. Vérifications avant `cosmic-assets propose`

* La taille est **exactement** celle de `gabarit.png` : celle de l'original, ou depuis la 2.151 ×2 ou ×4
  pour une texture haute résolution (fiche `--scale 2|4`, voir [online/SITE.md](online/SITE.md)
  « Haute résolution ») ; le serveur refuse toute autre taille. La grille des images est la même que dans
  `gabarit.png`.
* Les pieds sont sur la ligne du sol du gabarit, le personnage regarde à droite.
* Le fond est vraiment transparent (pas un damier dessiné, pas de blanc).
* Pas de flou : un pixel du jeu = un carré net (à ×2 ou ×4, un dessin lisse et détaillé convient, sans gros
  pixels carrés).
* Les couleurs restent dans la palette de la planète.
* Le même personnage est identique d'une image à l'autre de l'animation.

## 8. Style lisse haute résolution (×2 / ×4, depuis la 2.151)

Une texture remplacée peut être **2 ou 4 fois plus grande** que l'original, sur les deux côtés. Le jeu la
dessine à la taille de l'original, avec un lissage adapté : un dessin net et lisse, proche du vectoriel,
y gagne en finesse ; de gros pixels carrés n'y apportent rien. Les règles techniques sont dans
[ASSET_SPEC.md](ASSET_SPEC.md) § 22 et [ASSET_OVERRIDES.md](ASSET_OVERRIDES.md) § 8.

### 8.1 Choisir l'échelle

* **×4** pour ce qui se voit de près : Nova, les ennemis, les boss, les objets, les icônes. À 1920 × 1080, un
  pixel du jeu fait 4 × 4 pixels à l'écran, donc un ×4 est affiché pixel pour pixel.
* **×2** pour les grandes images : fonds, illustrations des histoires, grandes planches. C'est deux fois moins
  lourd que ×4 dans chaque sens ; le serveur refuse une image de plus de 16 384 pixels de côté ou de plus de
  67 108 864 pixels au total (les planches géantes des gigaboss : ×2).
* Téléchargez la fiche à la bonne échelle : sur le site, ou avec `cosmic-assets template <fichier> --scale 4`.
  Son `gabarit.png` a alors la taille exacte attendue, avec une case par image de l'animation.
* **Toute une famille à la même échelle** (tous les ennemis d'une planète, toute l'interface) : un ennemi
  lisse à côté d'ennemis en pixel art se voit tout de suite.

### 8.2 Bloc de style lisse (remplace le bloc du § 2)

```text
STYLE — "Cosmic Platformer HD" (keep exactly this style for every image):
- Clean, smooth 2D game art for a side-scrolling platformer, crisp vector-like shapes with sharp,
  anti-aliased edges. NOT pixel art: no visible square pixels, no dithering.
- Flat colour areas with 2-3 tone cel shading and soft glows; gradients only for light and glow.
- Clean dark outline (#0b0f1e or a darker shade of the local colour), about 1/32 of the character's height,
  the same weight on every image of the family. Glowing parts have no outline on their lit side.
- Light comes from the top-left. Shadows toward the bottom-right.
- Mood: alien worlds at dusk, ancient technological ruins, bioluminescent glows (cyan, violet, amber).
- Characters and enemies face RIGHT, side view, feet on the bottom of their cell, centred horizontally.
- Readable silhouette when shrunk to a quarter of its size: big simple shapes first, details last.
  Enemies look hostile (red / pink / amber accents, visible eyes).
- Transparent background unless told otherwise.
```

Les blocs de palette du § 3 restent les mêmes : avec ce style, des nuances intermédiaires entre deux
couleurs de la palette sont acceptées (dégradés de lumière, bords lissés).

### 8.3 Adapter les gabarits du § 4

Les gabarits du § 4 servent tels quels, en remplaçant les tailles :

* `<W>x<H> game pixels (<8W>x<8H> px at 8x scale)` devient
  `<kW>x<kH> pixels per frame` (k = 2 ou 4, la taille d'une case de `gabarit.png`) ;
* demandez l'image **2 fois plus grande** que le gabarit, puis réduisez-la à sa taille exacte **avec
  lissage** (« Lanczos » ou « bicubique » dans un logiciel d'images) : les bords restent nets et propres ;
* fonds (§ 4.4) : `640x360 game pixels` devient `1280x720 pixels` à ×2 ; illustrations (§ 4.7) :
  `960x540` devient `1920x1080` à ×2 ;
* tuiles (§ 4.5) : l'échantillon de matière se demande toujours seul, à ×2 ou ×4 de 64 × 64.

### 8.4 Bloc « à éviter » du style lisse (remplace celui du § 5)

```text
AVOID: pixel art, visible square pixels, dithering, blur, muddy soft focus, photorealism, 3D render,
painterly brush strokes, noise, JPEG artefacts, text, letters, logos, watermark, signature, frame or border,
drop shadow on the background, perspective views (top-down or 3/4), characters facing left, extra limbs,
inconsistent sizes or line weights between frames.
```

### 8.5 Vérifications propres au style lisse

* La taille est **exactement** celle de `gabarit.png` de la fiche ×2 ou ×4 (une image ×3 ou d'une autre taille
  est refusée par le site et par le jeu) ; chaque image de l'animation reste dans sa case, rien ne dépasse.
* Réduisez une copie à la taille de l'original : la silhouette doit rester lisible. Le jeu fait cette
  réduction lui-même quand le joueur règle « Paramètres › Graphismes › Textures haute résolution » sur
  Désactivées, ou en mode Auto quand la mémoire manque.
* Le contour a la même épaisseur sur toutes les images de la famille.
* Essayez toujours dans votre jeu (« Essayer d'abord dans mon jeu ») avant de publier : le site montre l'avant
  et l'après à la même taille.

## 9. Faire dessiner Claude en vectoriel : `tools/texture_ai`

Claude ne produit pas d'images en pixels, mais il écrit des dessins **SVG** (vectoriels). L'outil
`tools/texture_ai/draw_textures.py` relie les deux clés :

| Clé | Où la créer | Ce qu'elle fait dans l'outil | Où la ranger |
|---|---|---|---|
| Clé Cosmic | Site de gestion › Clés API et outil, droits « Lire et télécharger » et « Proposer une nouvelle version » ([online/API_KEYS.md](online/API_KEYS.md)) | télécharge la fiche de la texture, envoie la proposition | variable `COSMIC_ASSETS_KEY`, ou secret réseau de l'environnement pour l'hôte du serveur |
| Clé Claude | Claude Console › Clés API | les dessins (c'est elle qui dépense les crédits) | variable `COSMIC_CLAUDE_KEY` (ou `ANTHROPIC_API_KEY` sur un PC) |

Dans une session Claude Code dans le cloud, la variable `ANTHROPIC_API_KEY` de l'environnement n'arrive pas aux
commandes (Claude Code la garde pour lui) : range la clé Claude sous **`COSMIC_CLAUDE_KEY`** (environnement ›
Modifier › Variables d'environnement), puis ouvre une **nouvelle** session (les variables sont lues au démarrage).

Pour chaque case de la planche (une icône, une image d'animation), l'outil :

1. télécharge la fiche (`original.png`, palette) à l'échelle demandée (×4 par défaut) ;
2. montre la case d'origine et la palette à Claude, avec le style lisse du § 8, et lui demande un SVG ;
3. refuse un SVG qui contient une image, du texte, un script ou un lien externe, ou dont le cadre n'est pas
   celui de la case ;
4. le convertit en PNG à la taille exacte (`raster.cjs`, le Chromium de Playwright) et le **montre à Claude**,
   qui le valide ou le corrige (`--review 1` par défaut) ;
5. donne les deux premières cases réussies comme modèles aux suivantes, pour garder le même style ;
6. assemble la planche, vérifie sa taille et, avec `--propose`, l'envoie comme **proposition**.

Rien n'est publié par l'outil : sur le site, « Essayer d'abord dans mon jeu », puis publier ou refuser.

```bash
python3 tools/texture_ai/draw_textures.py ui/icons_medals.png --cell 32x32 --budget 3
python3 tools/texture_ai/draw_textures.py ui/icons_medals.png --cell 32x32 --cells 0,1 --propose
```

* `--cell LxH` : la taille d'une case en pixels de l'original, pour les planches sans animation (icônes) ;
  sinon la grille vient de la fiche, ou l'image entière est une seule case.
* `--budget` (5 $ par défaut) : l'outil s'arrête avant l'appel qui dépasserait cette dépense **estimée** ;
  réglez aussi une limite de dépense dans la Claude Console, qui fait foi.
* `--model` : `claude-opus-5-5` par défaut (le plus soigné), `claude-sonnet-5-5` deux fois moins cher.
* Les résultats vont dans `texture_ai_out/<nom>/` : un SVG et un PNG par case, la fiche et la planche.

Ce que Claude dessine bien en SVG : icônes, interface, objets de décor, silhouettes des fonds. Moins bien :
les personnages et les longues animations, où garder le même personnage d'une image à l'autre est difficile.

Il faut Python 3 avec `pip install anthropic pillow`, et Node.js avec Playwright (déjà présents dans les
sessions cloud de Claude Code). Dans une session cloud, la clé Claude ne peut pas être un secret réseau : elle
va dans une variable d'environnement de l'environnement, que seule une nouvelle session voit.

[← Retour : Spécification des assets](ASSET_SPEC.md) · [Accueil (README)](../README.md)
