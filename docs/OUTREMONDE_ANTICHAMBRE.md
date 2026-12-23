[← Retour à L'Outremonde](OUTREMONDE.md) · [Accueil (README)](../README.md)

# Conception finale : l'Antichambre, didacticiel d'entrée de l'Outremonde, et son mini film

> **Construite.** Ce document est la conception d'origine de l'Antichambre et de son mini film, gardée comme description ; les écarts entre elle et ce qui est livré sont notés à la fin (« Écarts à la livraison »).


Base : « bac à sable », corrigée et allégée par le jury. Dépôt lu à 49afb400 + modifications non commises ; rien compilé ni lancé.
Les fonctions, champs, clips, sons et formats cités ont été relus dans le code. Se repérer par NOM de fonction : les lignes bougent.

**Trois idées portent tout.**
1. L'Antichambre est une visite d'Outremonde ordinaire (`PlayOptions::outremonde = true`) dont la `Save` vit en mémoire avec
   `newer = true` : `Save::write()` rend déjà la main sans rien écrire. Aucun appel de sauvegarde n'est à modifier.
2. Un geste est prouvé par une porte, pas par un texte. Pas de système d'objectifs.
3. L'état « vu » va dans `Progression` (il suit le compte et déverrouille le film) ; `outremonde.json` n'est jamais écrit par l'essai.

---

## 1. Le parcours du joueur

1. **Carte des planètes, portail ouvert.** `outremondeTutorial` vide -> l'accueil de Bip ; sinon l'Outremonde comme aujourd'hui.
2. **L'accueil** (scène existante `TutorialWelcomeScene`, autres textes) :
   - titre : « L'Outremonde s'ouvre » / *The Otherworld opens*
   - texte : « Derrière le portail, les règles changent : des vies, un sac, des coffres, et aucune ligne d'arrivée. Je te propose de les
     essayer d'abord, en quatre minutes environ. Rien n'y touche à ta partie, et tu pourras le refaire depuis la pause. » /
     *Beyond the portal, the rules change: lives, a bag, chests, and no finish line. I suggest you try them out first, in about four
     minutes. Nothing in it touches your game, and you can do it again from the pause menu.*
   - bouton principal (focus) : « Commencer le didacticiel » (texte existant)
   - second bouton : « Aller au Seuil » / *Go to the Threshold*, ou « Reprendre ma partie » / *Resume my game* si `Save::load().visited`
     n'est pas vide. Pas de seconde confirmation : ce n'est pas définitif.
   - Échap / B : retour à la carte des planètes, rien n'est décidé, l'accueil reviendra.
3. **L'Antichambre** : 6 salles, 7 cartes (« BIP T'EXPLIQUE · 3 / 7 »), Bip vole près de Nova. Environ 4 minutes (estimation).
4. **L'anneau de sortie** : fondu au noir, « finished » écrit et sauvé, puis le **film** (31 s, passable).
5. **Le Seuil**, ou la dernière balise de celui qui avait déjà une partie. Que le film soit fini ou passé.

Vies de l'essai : les vraies règles. Vie perdue après la balise -> on repart de la balise avec une vie de moins. « Recommencer », dernière
vie, pierre de retour, ou vie perdue sans balise -> l'essai repart à neuf, depuis l'Arrivée.

## 2. Les leçons

Marcher, sauter et frapper ne sont pas enseignés (le portail demande 30 reliques). Textes FR de 186 à 234 caractères, EN de 181 à 233
(la plus longue carte actuelle : 250). Une carte = `tutorial::Card` ; elle s'ouvre par un événement du niveau et arrête le jeu.

| N° / id | Ouverte par | Ce que le joueur fait | Réussite, vérifiée par le jeu |
|---|---|---|---|
| 1 `om_monde` | `level` / `levelStart`, 0,4 s | passe dans la 2e salle | `omLayout_.roomAt` : « Salles visitées » 1/6 -> 2/6 |
| 2 `om_eclats` | zone à l'entrée du Verger / `enter` | ramasse des éclats, achète à Lumen | `Partie::acheter` réussi -> `sac` / `achat` -> porte A |
| 3 `om_coffre` | zone à l'entrée du Coffre / `enter` | grimpe, prend la clé, ouvre le coffre | `Partie::ouvrir` dépense la clé -> coffre / `collected` |
| 4 `om_sac` | coffre / `collected`, 0,8 s | utilise un objet, par le sac ou en objet rapide | `Partie::utiliser` réussi -> `sac` / `utilise` -> porte B |
| 5 `om_balise` | balise / `checkpoint`, 0,5 s | touche la balise (impossible à éviter) | `checkpoint` -> `omSave_.balise` : le retour s'y fait |
| 6 `om_creature` | zone à l'entrée de la Clairière / `enter` | évite les pousses, bat la Marcotte | Marcotte / `killed` -> porte C |
| 7 `om_pouvoir` | `dash` / `unlocked`, 0,6 s | casse le mur de cristal, entre dans l'anneau | `power_gate` ne cède qu'au Dash ; sortie -> `Completed` |

Touches (glyphes réellement réglés) : 1 « Voir la carte » {Pause} · 2 « Acheter » {Interact} · 3 « Sauter » {Jump}, « Ouvrir » {Interact} ·
4 « Ouvrir la pause » {Pause}, « Objet rapide » {MoveUp, Interact} **ensemble** (« + ») · 5 aucune · 6 « Sauter » {Jump}, « Attaquer » {Attack} ·
7 « Dash » {power "dash"}. Libellés neufs : « Voir la carte » / *See the map*, « Ouvrir la pause » / *Open the pause menu*.

| N° | FR | EN |
|---|---|---|
| 1 | **Un seul grand monde** — Ni chrono, ni ligne d'arrivée : un seul monde, fait de salles. Va où tu veux, reviens quand tu veux ; la carte de la pause se dessine à mesure, et gagne des outils quand tu explores. Ici, c'est un essai : ta vraie partie ne bouge pas. | **One big world** — No timer, no finish line: one single world, made of rooms. Go where you like, come back when you like; the map in the pause menu draws itself as you go, and gains tools as you explore. This is a trial: your real game does not change. |
| 2 | **Les éclats et Lumen** — Les éclats sont ta monnaie, et 100 ramassés donnent une vie. Il te manque un cœur : remplis ta bourse, puis achète une Fiole de soin à Lumen, au bout de la salle. Ton achat ouvrira la porte. | **Shards and Lumen** — Shards are your money, and 100 picked up give a life. You are missing a heart: fill your purse, then buy a Healing vial from Lumen, at the end of the room. Your purchase will open the door. |
| 3 | **Un coffre, une clé** — Un coffre en bois demande une clé de bronze. La sienne brille là-haut, sur la corniche : grimpe par les branches, prends-la et reviens ouvrir. Dans l'Outremonde, la clé est toujours ailleurs. | **A chest, a key** — A wooden chest needs a bronze key. Its key shines up there, on the ledge: climb the branches, take it and come back to open the chest. In the Otherworld, the key is always somewhere else. |
| 4 | **Ton sac** — Ce que tu portes est dans ton sac : pause, onglet « Sac ». Choisis un objet, puis « Utiliser », ou « Objet rapide » pour t'en servir sans quitter le jeu. Un objet utilisé, et la porte de droite s'ouvre. | **Your bag** — What you carry is in your bag: pause, "Bag" tab. Pick an object, then "Use", or "Quick object" to use it without leaving the action. Use one object, and the door on the right opens. |
| 5 | **Balises et vies** — Balise allumée : tes cœurs sont rendus, et tu repartiras d'ici. Plus de cœurs : une vie en moins. Plus de vies : retour au Seuil, la moitié de la bourse perdue, et ton sac t'attend où tu es tombée. | **Beacons and lives** — Beacon lit: your hearts are given back, and you will start again from here. No hearts left: one life less. No lives left: back to the Threshold, half the purse lost, and your bag waits where you fell. |
| 6 | **Regarde son cœur** — Ici, chaque créature prévient : son cœur gonfle et blanchit juste avant l'attaque. Bouge à ce moment-là ! Les pousses de la Marcotte jaillissent sous tes pieds : écarte-toi, puis frappe. | **Watch its heart** — Here every creature gives a warning: its heart swells and whitens just before the attack. Move at that moment! The Layerling's shoots burst out under your feet: step aside, then strike. |
| 7 | **Tes pouvoirs, un par un** (livré ; « Un pouvoir à la fois » au dessin) — Dans l'Outremonde, tu commences sans tes pouvoirs : des tablettes te les rendent un par un, pour de bon. Voici le Dash, prêté pour cet essai : fonce dans le mur de cristal ! | **One power at a time** — In the Otherworld you start without your powers: tablets give them back one by one, for good. Here is the Dash, on loan for this trial: rush into the crystal wall! |

Le texte 4 reste vrai si un objet a déjà servi (la porte est alors ouverte). Le texte 7 ne dit pas comment on change de pouvoir : ce choix
n'est pas livré. Indication unique des portes A, B, C (action `hint`) : « La porte s'ouvre. » / *The door opens.*

**Jamais bloqué** (prix lus dans `objets.json` : bombe 25, fiole 30, fgivre 50, pierre de retour 60)
- 40 éclats avant Lumen : bombe ou fiole achetables, chacune ouvre la porte A. Au sol 12, par branche 8 à 12 : il faut en visiter au moins deux.
- L'essai commence à 2 cœurs sur 3 (`objets.sante = 2`) : la fiole sert vraiment.
- Le coffre donne 2 fioles de givre (utilisables toujours) et 80 éclats : porte B toujours ouvrable, même bourse vide ; et au moins 25 + 80 = 105
  éclats ramassés : la vie gagnée est vécue à coup sûr.
- Objet utilisé avant le coffre : porte B ouverte d'avance, sans conséquence. Le coffre ouvert n'est plus « interactable » : il ne gêne pas
  l'objet rapide.
- Rien ne blesse avant la balise. Après elle, tout ce qui reste est devant soi ; le Dash est gardé dans la `Save` en mémoire.
- Pierre de retour (achetable après le coffre) : l'essai repart à neuf. C'est la correction du défaut relevé par le jury.

## 3. Le lieu

`data/outremonde/antichambre.json`, écrit par `tools/levelgen/outremonde_antichambre.py` (sur `levelkit.Level`).
`Level("outremonde_antichambre", "L'Antichambre", 286, 26)` ; plafond rangées 0-2, sol F = 24. Un écran = 40 x 22,5 cases.

```
 x  0       42              104         146        188        230             286
    |ARRIVÉE | VERGER  [Lumen]A  COFFRE   B BALISE    CLAIRIÈRE C  PASSAGE     |
 y10|        |                | ▀▀clé▀▀   |          |          |              |
 y16|        |   ▬▬3▬▬        |      ▬ ▬  | ▓▓▓▓▓▓▓  |          |     ▓        |
 y20|        | ▬1▬   ▬2▬      |        ▬  | ▓▓▓▓▓▓▓  | ▬        |     ▓        |
 y24|_Nova___|_o_o_o_o__[##]__|___[■]_____|____!_____|____M_____|__T__◊___O____|
```
Murs de 2 cases aux x 0, 42, 104, 146, 188, 230, 284 ; ouvertures de 7 cases (y 17-24), roche pleine au-dessus. Portes `L.door(x, 17, 7)`.

| Salle (id) | Intérieur x | Contenu (cases) |
|---|---|---|
| `ac_arrivee` | 2-42 | départ x 8 ; `ruin_arch`, lumière violette |
| `ac_verger` | 44-104 | zone de carte 46-48 ; 40 `shard` : 12 au sol (x 50-72, y 22,8), 8 sur la branche 1 (x 50-58, y 20), 8 sur la 2 (x 64-72, y 20), 12 sur la 3 (x 56-66, y 16) ; `om_marchand` `epicerie` `[88*16+16, 24*16-72, 96, 72]` ; porte A x 104 |
| `ac_coffre` | 106-146 | zone 108-110 ; corniche pleine x 106-122, y 10-12 ; `om_objet` `clebronze` n 1 à x 116, `[116*16, 10*16-28, 16, 16]` ; `om_coffre` bois `[126*16, 24*16-32, 32, 32]`, butin `[["fgivre",2],["eclat",80]]` ; branches x 134-141 y 20, x 128-134 y 16, x 125-131 y 12 ; porte B x 146 |
| `ac_balise` | 148-188 | masse pleine x 160-176, y 2-20 : couloir de 4 cases ; balise (3 cases de haut) x 168 : on la touche forcément |
| `ac_clairiere` | 190-230 | zone 192-194 ; `marcotte` x 214, patrouille 4 ; branche refuge x 202-209, y 20 ; porte C x 230 |
| `ac_passage` | 232-284 | tablette `dash` x 242, y 22,5 ; `L.gate(256, 17, 2, 7, "dash")`, roche y 2-17 au-dessus ; `L.exit(272, 24)` |

La clé est VISIBLE du sol (la caméra tient toute la hauteur de la salle) et hors de portée sans les branches (14 cases ; double saut 6,4).

- Présentation : `L.planet("sylvanox")`, puis comme `outremonde.py` : matières `root` / `root_branch`, `ambientLight #8a90b8`,
  `backgroundColor #07110f`, fonds teintés, cette fois en violet (`#5a4f7a`). `flora`, `vines` de `sylvanox_common`. Musique de la planète.
- `timer` `unlimited`, `medals {}`, `startPowers []`, `maxPowers 4`. **Pas** de `"tutorial": true` (il ranimerait Nova sur place).
- `intro {}` ; `outro` sur le modèle de `tutorial.py` : `zoom` 1,4 s, `camera` joueur, `playerAnim victory` 1,6 s, `fade` à 1 en 0,8 s (l'écran
  reste noir jusqu'au film), sans texte, `skippable`.
- `metadata.outremonde` : `version` 1 ; une région `antichambre`, « L'Antichambre » / *The Antechamber*, `#c8a0ff` ; les 6 salles, `kind` `salle`,
  rects contigus en pixels (`[0,0,672,416]`, `[672,0,992,416]`, `[1664,0,672,416]`, `[2336,0,672,416]`, `[3008,0,672,416]`, `[3680,0,896,416]`).
  Une `L.camzone(..., "clamp")` par salle, murs compris. Titre, compteur et carte de la pause marchent alors sans code.
- Événements créés **dans l'ordre des leçons** (`tutorial::levelCards` donne « 3 / 7 » dans l'ordre des événements). Portes : un seul événement
  `once`, `delay` 0,5, actions `open` + `hint` ; un achat ou un objet utilisé depuis la pause laisse le délai en attente : la porte s'ouvre sous
  les yeux du joueur quand le jeu reprend.
- Assertions du générateur : 40 éclats ; bombe et fiole ≤ 40 < fgivre ; une clé, un coffre ; objets du butin `pret` ; rects contigus.
- Rien dans `outremonde.json`, `outremonde_kept.txt`. Aucun type d'objet, ennemi ou décor nouveau.

## 4. Le film « L'OUTREMONDE » : 31 s, 5 plans

`data/outremonde/film_seuil.json` (`cosmic.film`, `kind: film`, `boss: outremonde`, couleur `#8fe8a0`, accent `#c8a0ff`) et
`film_seuil_scenes.json`, écrits par `tools/levelgen/outremonde_film.py` (forme d'`entry_films.py`). Joué par `BossStoryScene`.
Fil conducteur : **la sève lumineuse** part du Seuil et allume le monde salle par salle.
Unités 960 x 540 ; un pixel d'image = 2 unités à l'échelle 1 (`kStoryPixel`), donc 640 x 360 à 0,75 = plein cadre.
Sur chaque plan : `"particles": "none"` (poussière posée en élément) et `zoom` 1,0 (la caméra fait tout).

| Plan | Durée | Image et mouvement | Couches (du fond vers l'avant) | Sons | Texte FR / EN |
|---|---|---|---|---|---|
| 1 `passage` | 5 s | Noir violet ; l'anneau tourne dans sa poussière. Nova court de gauche (`run`), bondit à 2,6 s (`jump`), file dedans à 3,2 s (`dash`) ; éclair violet à 3,4 s, noir. Caméra 1,0 -> 1,35 vers l'anneau | `ui/map/portal_dust.png` x 3 (rot lente), `ui/map/portal_ring.png` (rot 0 -> 40°), lueur `#c8a0ff` r 220, `nova` éch. 2, poussière | `story_amb_cave` en boucle, `portal` à 3,3 s | « De l'autre côté du portail, il n'y a pas de ligne d'arrivée. » / *On the other side of the portal, there is no finish line.* |
| 2 `monde` | 7 s | Le monde en coupe, éteint. Gros plan (2,4) sur le Seuil allumé ; à 0,8 s la sève part et gagne les salles rang par rang ; recul continu jusqu'à tout voir (1,0 à 6 s) | **coupe** prof. 1,0 ; **seve** (`allume` à 0,8 s, puis `bat`) même cadrage ; 10 lueurs posées sur des salles, alpha à clés décalées ; lucioles ; **voute** prof. 1,3 | `story_glow` à 0,8 / 2 / 3,2 / 4,4 s | « Un seul monde, des salles à perte de vue. Va où tu veux, reviens quand tu veux. » / *One single world, rooms as far as the eye can see. Go where you like, come back when you like.* |
| 3 `seuil` | 6 s | Lumen à son étal salue ; travelling de 240 unités à droite ; un coffre de cristal fermé, seul dans l'ombre, s'ouvre à 4,2 s (`cristal_ouvre`), un cœur de cristal en monte | fonds Sylvanox `sky`, `far`, `mid`, `near` teintés `#8a6f9a` (prof. 0 / 0,2 / 0,45 / 0,7) ; `outremonde_epicerie` (`idle`, `salut` à 0,8 s) éch. 2 ; `checkpoint` `active` ; `outremonde_coffre` ; `heart_container` ; lueurs `#f2c36b` ; **voute** | `story_beacon` à 0,4 s, `collect_relic` à 4,2 s | « Au Seuil, Lumen garde une lampe allumée. Au loin, des coffres attendent leur clé. » / *At the Threshold, Lumen keeps a lamp lit. Far off, chests await their key.* |
| 4 `racines` | 6 s | Presque noir. Trois ombres (Akène, Samarelle, Phyllie) annoncent l'une après l'autre (`telegraph` à 1,2 / 2,0 / 2,8 s), leur cœur blanchit. À 3,8 s, derrière elles, un cœur bien plus grand s'allume dans une silhouette immense (`telegraph_coeur`, puis `roar` à 4,6 s) ; secousse 5 à 4,6 s. Zoom 1,0 -> 1,15 | fonds Sylvanox teintés `#1a2420` ; `aieule_racine` éch. 3 teintée `#0a0f0e` ; `akene`, `samarelle`, `phyllie` éch. 2 teintés `#101816` ; lueurs de cœur blanches ; spores | `story_heartbeat` à 1,2 / 2,0 / 2,8 / 3,8 s | « Et tout au fond, quelque chose garde les racines. » / *And at the very bottom, something guards the roots.* |
| 5 `titre` | 7 s | Nova de dos sur une corniche, à côté d'une balise allumée ; devant elle, tout le monde éclairé, la sève qui bat. Recul 1,08 -> 1,0 | **coupe**, **seve** (`bat`), **voute** (sa corniche), `nova` `idle` éch. 2, `checkpoint` `active`, lucioles | `story_reveal` à 0,6 s | titre « L'OUTREMONDE » / *THE OTHERWORLD*, sous-titre « Va partout. Rien ne presse. » / *Go everywhere. There is no rush.* (0,8 -> 6,6 s, `pos [0.5,0.32]`, `width 0.84`, `size 60`) |

- Musique : `music/sylvanox_depths.ogg` (existante). Aucun fichier audio nouveau.
- La gardienne n'est ni nommée ni dite « giga-boss ». Rien de ce qui n'existe pas encore n'est montré.
- Passer (plan suivant), Quitter, Mode Film : ceux du lecteur, clavier, manette et souris. `locked` reste faux.

## 5. Sauvegarde, passer, rejouer, joueurs qui ont déjà une partie

| Situation | Ce qui se passe |
|---|---|
| État | `Progression::outremondeTutorial` : `""`, `"skipped"`, `"finished"` ; fusion entre appareils par `furthestTutorial` |
| Déjà une sauvegarde 2.191 / 2.192 | même accueil, une seule fois ; « Reprendre ma partie » en un appui ; sa sauvegarde n'est jamais écrite par l'essai |
| Passer à l'accueil | « skipped » écrit, puis le Seuil, sans film |
| Passer en route | pause › QUITTER : « Passer le didacticiel » (confirmé en place, textes existants), « L'Outremonde t'attend ; il se refait depuis la pause » / *The Otherworld awaits you; it can be done again from the pause menu* ; « skipped », jamais par-dessus « finished » |
| Jeu fermé au milieu | rien n'est écrit, l'accueil revient |
| Refaire | pause de l'Outremonde, onglet Partie, rangée « Refaire le didacticiel » / *Do the tutorial again*, « Ta partie est gardée : tu la reprendras à ta dernière balise » / *Your game is kept: you will resume it at your last beacon* |
| Revoir le film | Collection › Galerie › Films, dès « finished ». Avant, la ligne n'est **pas listée** pour le joueur : le portail affiche « ??? » tant qu'il est fermé, une ligne verrouillée « L'OUTREMONDE » vendrait la mèche |
| Niveau ou film illisible | on entre quand même dans l'Outremonde ; rien ne bloque |

Gardé de l'essai dans la vraie partie : rien (ni vie, ni bourse, ni objet, ni pouvoir, ni créature rencontrée : `noteCreaturesMet` s'arrête déjà en `training()`).

## 6. La technique

**Réutilisé tel quel** : action d'événement `tutorial`, file et arrêt du jeu, `TutorialCardScene`, Bip, `Partie`, HUD, sac, boutique, carte de la pause,
`Save::newer`, `story::loadFilm`, `makeFilmPlay`, `FilmCatalog`, `GameScene::leaveFor`, `tutorial::levelCards`.

### À créer
| Fichier | Contenu |
|---|---|
| `tools/levelgen/outremonde_antichambre.py` -> `data/outremonde/antichambre.json` | § 3 |
| `tools/levelgen/outremonde_film.py` -> `data/outremonde/film_seuil.json`, `film_seuil_scenes.json`, `assets/ui/films/outremonde_seuil.png` | § 4 ; options `--check`, `--en FICHIER` |
| `tools/assetgen/environment/story_outremonde.py` | § 7 |
| `ui/screens/OutremondeFilm.h/.cpp` | `namespace cosmic::outremondefilm` : `std::shared_ptr<const BossStory> film();` · `std::unique_ptr<Scene> make(GameServices& g);` (`makeFilm(g, film(), false)`) · `void play(GameServices& g, std::function<void()> then);` |
| `tests/test_outremonde_antichambre.cpp` | § 8 |

`play`, sur le modèle de `horlogerfilm::playVictory` : `app.headless()`, film ou scène nuls -> `then()` tout de suite ; sinon
`FilmPlay p; p.onClose = [then](bool) { then(); };` puis `pushScene(makeFilmPlay(...))`. Jamais `makeFilm(..., onEnd)` : il ne vient pas si l'on passe.

### À modifier
| Fichier | Changement |
|---|---|
| `game/outremonde/Partie.cpp` | avant le `return true` final d'`acheter` : `w.emit("sac", "achat");` et d'`utiliser` : `w.emit("sac", "utilise");`. Marche pendant un pas immobile (`stepWorld` appelle `ordre` avant de s'arrêter, `EventSystem::signal` agit ou met en attente aussitôt) |
| `game/outremonde/Outremonde.h/.cpp` | `kAntichambreFile = "outremonde/antichambre.json"` ; `loadLevel(std::string* error = nullptr, const char* file = kLevelFile)` ; `static Save Save::essai()` : `newer = true`, `objets = {{"sante", 2}}` |
| `game/progression/Progression.h/.cpp` | `std::string outremondeTutorial;` ; `toJson` / `fromJson` (clé `outremondeTutorial`, toute valeur autre que `skipped` / `finished` lue comme vide) |
| `game/online/ProgressMerge.cpp` | `out["outremondeTutorial"] = Progression::furthestTutorial(...)`, à côté de `tutorial` |
| `ui/screens/Navigation.h` | `PlayOptions::outremondeEssai` (`std::shared_ptr<const outremonde::Save>`, déclaration anticipée ; nul = vraie visite) ; `makeTutorialWelcome(GameServices& g, bool outremonde = false)` ; `makeOutremondeEssai(g)` ; `makeOutremondeEntree(g)` ; `makeSeuil(g)` |
| `ui/screens/GameScene.h/.cpp` | voir ci-dessous |
| `ui/screens/PlanetMapScene.cpp` | `enterPortal` : `makeOutremonde(g_)` -> `makeOutremondeEntree(g_)` |
| `ui/screens/PauseScene.cpp` | branches `outremondeEssai()` AVANT `inOutremonde()` : puce « Didacticiel », aide de Recommencer « Le didacticiel repart du début » / *The tutorial starts again from the beginning*, QUITTER (§ 5). `drawRunTab` : `reserveRows(1)` puis la rangée « Refaire le didacticiel » si `inOutremonde() && !outremondeEssai()` ; activée : `popScene()` puis `game_.leaveFor(makeOutremondeEssai(g_))` ; fabrique nulle -> `ui_error`, on reste |
| `game/tutorial/Tutorial.h/.cpp` | `KeyRow::ensemble` (`bool`, faux, **en dernier** : les initialisations actuelles restent valides) ; `const std::vector<Card>& outremondeCards()` (7) ; `card(id)` cherche dans les deux listes ; `cards()` inchangée (un test l'exige à 9) ; `Preview::{Salles, Bourse, Coffre, Sac, Annonce}` |
| `ui/screens/TutorialScenes.h/.cpp` | aperçus (§ 7) ; séparateur `ensemble ? "+" : "/"` dans `tutorialKeyRowWidth` (pas `Glyphs::drawKeys` : son « + » est en couleur claire, illisible sur la carte) ; `layoutTutorialWelcome(ui, bool confirm, Accueil a = Accueil::Envol)` avec `enum class Accueil { Envol, Outremonde, OutremondeReprise }` ; `TutorialWelcomeScene(g, outremonde)` : sans étape de confirmation, Échap -> `makePlanetMap`, Commencer -> `makeOutremondeEssai`, second bouton -> « skipped » + `makeSeuil` |
| `ui/screens/FilmCatalog.cpp` | `kKindOutremonde = "Film de l'Outremonde"` / *Otherworld film* ; entrée `outremonde_seuil` avant la bande-annonce, **absente** si `forPlayer` et pas « finished » ; `where` « Outremonde : à la fin du didacticiel d'entrée, devant le Seuil » / *Otherworld: at the end of the entrance tutorial, before the Threshold* ; `makeFilmScene` -> `outremondefilm::make(g)` |
| `game/content/AssetCatalog.cpp` | usages du film (même boucle que l'Horloger) ; dossier `stories/outremonde` nommé « L'Outremonde » |
| `main.cpp` | `--outremonde-didacticiel` : l'essai directement, avec les mêmes options de pause que `--outremonde` |

### `GameScene`
```cpp
bool outremondeEssai() const { return opt_.outremondeEssai != nullptr; }   // .h, public

// outremondePrepare
omSave_ = opt_.outremondeEssai ? *opt_.outremondeEssai : outremonde::Save::load();

// restart(), branche Outremonde, après outremondeSave() et la création de `o`
if (opt_.outremondeEssai)  // les portes d'avant la balise se referment : on ne reprend que depuis elle, sinon l'essai repart à neuf
    o.outremondeEssai = std::make_shared<const outremonde::Save>(
        omPartie_->suite() == outremonde::Partie::Suite::Balise && !omSave_.balise.empty() ? omSave_ : outremonde::Save::essai());

// finishRun, en tête de la branche Outremonde
if (completed && opt_.outremondeEssai) { finirEssai(); return; }

// quitToMenu, en tête de la branche Outremonde
if (opt_.outremondeEssai) {
    g_.progression.outremondeTutorial = Progression::furthestTutorial(g_.progression.outremondeTutorial, "skipped");
    g_.progression.save();
    g_.app.switchScene(makeSeuil(g_), 0.4f);
    return;
}

void GameScene::finirEssai() {
    ended_ = true;
    g_.progression.outremondeTutorial = "finished";  // avant le film : le jeu fermé pendant lui ne perd rien
    g_.progression.save();
    outremondefilm::play(g_, [&g = g_] { g.app.switchScene(makeSeuil(g), 0.6f); });
}

// checkTutorialCard, dans la boucle, après le test existant : une vie perdue refait le niveau, chaque carte ne vient qu'une fois
if (opt_.outremondeEssai && !omSave_.taken.insert("carte:" + *c).second) continue;
```
- Bip : la condition `opt_.tutorial` devient `opt_.tutorial || opt_.outremondeEssai` aux trois endroits d'affichage (`update`, `showCompanion` en négatif,
  appel de `drawTutorialWorld`). Les autres `opt_.tutorial` ne changent pas.
- `makeOutremondeEssai(g)` : `loadLevel(&err, kAntichambreFile)`, `outremonde = true`, `outremondeEssai = make_shared<const Save>(Save::essai())` ;
  illisible -> journal + `nullptr`.
- `makeSeuil(g)` : `makeOutremonde(g)`, ou `makePlanetMap(g)` s'il est illisible.
- `makeOutremondeEntree(g)` : `outremondeTutorial` vide -> `makeTutorialWelcome(g, true)`, sinon `makeOutremonde(g)`. Si l'essai est illisible, le
  bouton Commencer écrit « skipped » et va à `makeSeuil`.
- `makeOutremonde` ne change pas : `--outremonde` et les tests existants restent valables.
- La touche qui ferme le film n'agit pas au Seuil : `GameScene::onEnter` vide déjà les appuis en attente.

**Simulation** : aucun changement de campagne (`w.outremonde` nul) ; `kSimulationVersion`, empreintes et `kRankingGeneration` intacts. Achats et objets
passent déjà par `InputFrame::command`. Serveur, migration : rien.

## 7. Les dessins

Générateur `tools/assetgen/environment/story_outremonde.py`, déterministe. Couches fines par `story_pyrrhax_layers.Fine`, planches par
`story_stage.sheet_from`. `--scale 4 --out DIR` : le même dessin en ×4, proposé sur le site, jamais dans le dépôt (reprendre la première moitié de
`story_stage.generate_fine` : la seconde relit `data/stories/<boss>.json`).

| Image (`assets/stories/outremonde/`) | ×1 | ×4 | Animation (`assets/animations/stories/outremonde_<nom>.json`) |
|---|---|---|---|
| `coupe.png` : le monde en coupe, salles éteintes prises dans les racines, plafond et abîme | 640 x 360 | 2560 x 1440 | décor fixe sous la sève (toujours couvert par elle) |
| `seve.png` : sève et fenêtres allumées, même cadrage, transparente | images de 640 x 360 : 6 + 4 en 2 rangées = 3840 x 720 | 15360 x 2880 | `allume` 6 images à 1,7 i/s, une fois : la lumière gagne les rangs ; `bat` 4 images à 4 i/s, en boucle |
| `voute.png` : cadre de racines, feuilles et corniche au premier plan, transparent | 4 images de 560 x 300 = 2240 x 300 | 8960 x 1200 | `idle` 4 images à 3 i/s : les feuilles bougent |
| `assets/ui/films/outremonde_seuil.png` : vignette, plan 5 rendu par `story_stage.render`, 128 couleurs | 320 x 180 | comme les autres vignettes : aucune | fixe |

- **La coupe vient des vraies salles** : `data/outremonde/outremonde.json`, `metadata.outremonde.rooms`, sauf `kind == "cachee"` (de la roche à leur place,
  comme sur la carte de la pause). Case `(x // 1152, y // 640)`, dessinée 50 x 36 px, 12 x 7 cases = 600 x 252 centrées ; si le monde grandit, la
  case se réduit pour tenir. Le Seuil est doré, les autres d'un vert éteint. Les veines de sève suivent la grille depuis le Seuil : décoratives,
  elles ne prétendent pas montrer les passages. À relancer quand le monde grandit.
- `allume` : le rang d'une salle est sa distance en cases au Seuil, répartie en 6 images.
- Limites tenues : ×1 ≤ 4096 par côté et ≤ 4 194 304 px (la plus grande : 2,76 M) ; ×4 ≤ 16 384 et ≤ 67 108 864 px (44,2 M).
- Style original en pixel art, palette Sylvanox assombrie, violet du portail. Rien n'est repris d'un autre jeu.

**Aperçus des cartes** (planches existantes seulement) : 1 `Salles` : Nova court, trois salles s'allument l'une après l'autre ; 2 `Bourse` : Nova ramasse
des `shard` puis Lumen salue (`outremonde_epicerie`) ; 3 `Coffre` : icône `clebronze` puis `bois_ouvre` ; 4 `Sac` : quatre cases, la `fgivre` passe
dans la case rapide ; 5 `Lantern` (existant) ; 6 `Annonce` : `marcotte` `telegraph` puis `attack`, Nova saute ; 7 `Dash` (existant).

## 8. Les tests (`tests/test_outremonde_antichambre.cpp`)

1. **Sauvegarde** : après achat, objet, vie perdue, « Recommencer », dernière vie, pierre de retour, abandon et fin, `outremonde.json` est identique
   octet pour octet ; et toujours absent s'il l'était.
2. **Relance** : vie perdue après la balise -> à la balise, 4 vies ou une de moins, pas de carte relue ; « Recommencer », dernière vie, vie perdue sans
   balise -> essai neuf, 5 vies, 2 cœurs. Pierre achetée puis utilisée APRÈS la balise -> essai neuf, encore finissable.
3. **Portes** : chacune fermée avant son geste, ouverte après ; bombe au lieu de fiole -> A s'ouvre ; toute la bourse dépensée -> B s'ouvre encore ;
   Marcotte -> C. Prix lus dans le vrai catalogue.
4. **Parcours** : un robot d'entrées (forme du `TutorialBot` de `test_tutorial.cpp`), sans téléportation, finit le niveau ; au moins une vie gagnée ;
   6 / 6 salles.
5. **Niveau** : `levelCards` == identifiants de `outremondeCards()`, même ordre ; cibles des événements présentes ; pas de `tutorial`, pas de boss.
6. **Entrée et fin** : état vide -> accueil ; `skipped` / `finished` -> visite ; sauvegarde existante -> « Reprendre ma partie » ; Échap -> carte des
   planètes, rien d'écrit ; fin -> « finished » écrit AVANT le film, puis visite du Seuil ; `then` appelé sans écran et sans film ; « skipped »
   n'efface pas « finished ». Aller-retour JSON et fusion du champ.
7. **Mise en page** : 7 cartes et 2 accueils à 960x540, 1280x720, 1600x900, FR et EN, sans chevauchement ni débordement ; la rangée « + ».
8. **Film** : tous les fichiers cités existent, anglais présent, non listé puis listé pour le joueur ; `outremonde_film.py --check` (passé sans Python).

À ajuster : `tests/test_asterion_aftermath.cpp`, `+ 10` -> `+ 11`. Doivent rester verts sans retouche : `test_tutorial`, `test_outremonde*`,
`test_determinism`, `test_pause_menu`, `test_i18n*`, `test_asset_catalog` (registres régénérés).

## 9. Les lots

**Préalable** : la 2.192 poussée et l'arbre propre (elle touche `Partie.cpp`, `GameScene.cpp`, `PauseScene.cpp`, `en.json`, `outremonde.json`).
Lot 1 d'abord ; lots 2 à 5 en parallèle, fichiers disjoints ; lot 6 seul, à la fin. Personne d'autre que le lot 6 ne touche `en.json`.
**Contrat commun** : les 7 identifiants `om_*` ; `sac` / `achat`, `sac` / `utilise` ; `outremondeTutorial` ; `outremondeEssai` ; les signatures du § 6.

| Lot | Fichiers | Rend |
|---|---|---|
| 1. Socle | `game/progression/Progression.h/.cpp`, `game/online/ProgressMerge.cpp`, `ui/screens/Navigation.h`, `game/outremonde/Outremonde.h/.cpp`, `game/outremonde/Partie.cpp`, `ui/screens/OutremondeFilm.h` | les champs, signatures et les deux événements ; compile |
| 2. Niveau | `tools/levelgen/outremonde_antichambre.py`, `data/outremonde/antichambre.json` | le niveau écrit, assertions vertes, liste des textes FR / EN |
| 3. Cartes et accueil | `game/tutorial/Tutorial.h/.cpp`, `ui/screens/TutorialScenes.h/.cpp` | 7 cartes, 5 aperçus, « + », accueil ; textes FR / EN |
| 4. Film et dessins | `tools/assetgen/environment/story_outremonde.py`, `tools/levelgen/outremonde_film.py`, `data/outremonde/film_seuil.json`, `film_seuil_scenes.json`, `assets/stories/outremonde/*`, `assets/animations/stories/outremonde_*.json`, `assets/ui/films/outremonde_seuil.png`, `ui/screens/OutremondeFilm.cpp`, `ui/screens/FilmCatalog.cpp`, `game/content/AssetCatalog.cpp`, `tests/test_asterion_aftermath.cpp` | film jouable, planches ×1 et ×4 (hors dépôt), `--check` vert |
| 5. Branchement | `ui/screens/GameScene.h/.cpp`, `ui/screens/PauseScene.cpp`, `ui/screens/PlanetMapScene.cpp`, `main.cpp` | le parcours complet, de l'accueil au Seuil |
| 6. Finition | `tests/test_outremonde_antichambre.cpp`, `data/i18n/en.json`, `tools/i18n/catalog.json`, `data/assets/code_refs.json`, `asset_versions.json`, `tools/levelgen/outremonde.py` + `data/outremonde/outremonde.json` (panneau et description), `docs/OUTREMONDE.md`, `COLLECTION.md`, `README.md`, `data/news/changelog.json`, version | tests verts, `--i18n-audit` propre, ×4 proposées sur le site, CI, installateur |

Lot 6, textes devenus faux depuis la 2.192, à corriger dans `outremonde.py` puis régénérer (les noms gardés ne bougent pas) :
- panneau du Seuil -> « L'Outremonde : chaque salle visitée compte, et la carte (pause) garde tout ce que tu as vu. Les balises gardent ton chemin. » /
  *The Otherworld: every room you visit counts, and the map (pause) keeps everything you have seen. The beacons keep your way.*
- description du monde : retirer « Rien de ce qui est trouvé ne se perd. »

Risques à surveiller : un chemin qui perdrait `outremondeEssai` et relirait la vraie sauvegarde (test 1) ; une étape à venir (formes, base, compagnons,
bestiaire à ombres) qui écrirait ailleurs que par `Save::write` : elle doit tester `outremondeEssai()` ; les positions du § 3, à prouver par le
robot. Pour enseigner plus tard une nouveauté : une carte, une salle, et le filtre « déjà vue » marche déjà.

## 10. Décisions ouvertes

Aucune ne bloque ; la valeur par défaut est retenue si le joueur ne dit rien.
1. **Nom du lieu** : « L'Antichambre ».
2. **Joueurs qui ont déjà une partie** : on le leur propose une fois (défaut), plutôt que de le laisser seulement dans la pause.
3. **Récompense de fin** : aucune (défaut) ; le film et le Seuil sont la récompense.

Laissé de côté : objectifs à l'écran, mort forcée, coffres de fer et de cristal, tri du sac, salle cachée (elle reste une découverte), reprise au milieu,
didacticiel dans la liste de l'administration, musique ou voix nouvelles, option de ligne de commande pour le film.

[← Retour à L'Outremonde](OUTREMONDE.md)

## Écarts à la livraison

Ce qui est livré suit la conception ci-dessus, sauf :

- **Film, plan 1** : l'anneau et la poussière du portail tournent grâce à deux fiches d'animation d'une image
  (`assets/animations/stories/outremonde_anneau.json`, `outremonde_poussiere.json`) posées sur les textures existantes de
  la carte, inchangées : le moteur des films ne fait tourner que les éléments `sprite`.
- **Film, plan 3** : scène de 1200×540 (et non 960×540), pour que la caméra ait la place de son travelling.
- **Film, plan 4** : pas de ciel ; la gardienne n'apparaît qu'à 3,5 s, et les cœurs sont des lueurs blanches posées sur
  les silhouettes.
- **Film, plan 5** : le monde s'assombrit quand le titre arrive, sinon ses lettres se perdent dans le vert des salles.
- **Cartes sans second dessin** : la scène des cartes ne demande plus d'animation au nom vide (une erreur au journal).
- `--outremonde-film [secondes]` (captures) s'ajoute à `--outremonde-didacticiel`.
- **Pause de l'essai** : sous QUITTER, « Passer le didacticiel » puis « Confirmer : passer le didacticiel », avec l'aide
  « Refaisable depuis la pause » ; l'aide de « Recommencer » est « Repart du début » ; ni tracé vers un portail ni rôle
  du compagnon. Dans la vraie visite, la ligne « Refaire le didacticiel » dit « … tu la reprendras à ta balise
  portable » quand une balise portable est posée, « … à ta base, dans ton lit » quand elle dort dans son lit,
  « … à ta dernière balise » sinon.
- **Passage au Seuil sans fondu** après le film ; pendant que le film se ferme, la partie d'essai peint du noir dessous
  (une scène de fin passée n'a plus son propre noir).
- **Manette débranchée pendant l'essai** : « Quitter la partie » ramène à la carte des planètes, rien n'est écrit
  (l'accueil reviendra) ; seul « Passer le didacticiel » de la pause mène au Seuil.
- **Carte 7** : « Tes pouvoirs, un par un », qui renvoie à l'onglet « Pouvoirs » de la pause (quatre emplacements depuis
  la 2.194.0).
- **Cartes 1 et 4** : les salles et les cases du sac viennent d'une planche animée (`assets/ui/outremonde_cartes.png`,
  générateur `tools/assetgen/outremonde_cartes.py`), pas de formes tracées par le code.
- **L'essai qui reprend du début** (dernière vie perdue, pierre de retour) le dit à l'arrivée : « Ici, c'est un essai :
  il reprend du début. »
- **Barre de progression** : masquée dans tout l'Outremonde (ce monde n'a pas de ligne d'arrivée).
- `--tutorial-welcome --outremonde-didacticiel` (captures) : l'accueil de l'Outremonde.

### 2.199 — le didacticiel à jour

L'Outremonde a grandi depuis la 2.196 (vif et armures, bestiaire, pouvoirs changeables, base, Brocante, compagnons, forme
Mini). Règle suivie : **un concept du monde a sa carte ; ce qui se comprend au moment où on le rencontre garde sa phrase en
jeu**. L'Antichambre a maintenant **neuf cartes** et se finit en trois minutes environ (l'accueil le dit).

| Système | Où le joueur l'apprend |
|---|---|
| Salles, carte de la pause | carte 1 « Un seul grand monde » ; panneau du Seuil |
| Éclats, Épicerie, 100 ramassés = une vie | carte 2 ; panneau de l'Épicerie ; à 99 vies, l'avis de la couronne |
| Coffres et clés (bronze/bois, argent/fer, cristal/cristal) | carte 3 (« la clé est souvent loin du coffre ») ; phrases devant un coffre sans clé |
| Sac, objet rapide | carte 4 « Ton sac » |
| Balises, vies, dernière vie | carte 5 (dit aussi que l'essai, lui, reprend du début) |
| Annonce des créatures, contact | carte 6 (« Leur contact, lui, blesse sans prévenir. ») |
| **Vif et armures** | **carte 7 « Le vif et les armures »**, après la Marcotte vaincue ; puis l'avis « assez de vifs pour une armure » |
| Pouvoirs rendus un par un, quatre portés | carte 8 « Tes pouvoirs, un par un » |
| **Base, Brocante, compagnon, bestiaire, gardienne et forme** | **carte 9 « Au Seuil et au-delà »** (une phrase chacun), puis les phrases en jeu : terrain de la base, bulle du compagnon, panneau du tuyau, messages des gardiens |
| Bestiaire | phrase en jeu ajoutée, une fois, à la première créature rencontrée : « Créature rencontrée : elle est dans ton bestiaire (pause, onglet « Bestiaire »). » |
| Balise portable, Carte de région, Pierre de retour, Poche | leur fiche à l'étal (pas de carte) |

- **Étal de l'essai** : la Friandise stellaire n'y est pas vendue (aucun compagnon dans l'essai).
- **Anciennes sauvegardes** : `Progression::outremondeCards` garde le nombre de cartes du didacticiel fini (fusionné au
  plus grand entre appareils). Qui l'a fini avec moins de cartes lit une fois, en arrivant dans l'Outremonde, « Du nouveau
  dans l'Antichambre : pause, « Refaire le didacticiel ». » ; rien ne l'y renvoie d'office.
- **Film, plan 3** : le coffre de cristal donne une Plume du phénix (ce qu'un coffre de cristal du monde donne), plus un
  cœur de cristal.
- **Planches des cartes** : fiches rangées sous `assets/animations/` (`outremonde_cartes.json`, et
  `outremonde_cartes_vif.json` posée sur la planche existante du vif), écrites par `tools/assetgen/outremonde_cartes.py`.
- La section 2 ci-dessus décrit les sept cartes d'origine ; les textes livrés sont ceux de `game/tutorial/Tutorial.cpp`.

À relancer quand le monde grandit : `tools/assetgen/environment/story_outremonde.py`, puis
`tools/levelgen/outremonde_film.py` (la coupe du film est tirée des salles réelles). Les deux ont `--check` ; le test du film
(`cosmic_tests "outremonde antichambre"`) les lance et nomme les deux commandes quand le monde a bougé.

[← Retour à L'Outremonde](OUTREMONDE.md) · [Accueil (README)](../README.md)
