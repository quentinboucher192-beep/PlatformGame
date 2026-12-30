[← Retour à L'Outremonde](OUTREMONDE.md)

# Conception finale : le bestiaire à ombres de l'Outremonde

> **Construit** (onglet « Bestiaire » de la pause). Ce document reste la conception telle qu'elle a été jugée ; ce qui
> a été construit autrement est dit dans « Écarts à la construction », juste dessous. `docs/OUTREMONDE.md` décrit le monde entier.

## Écarts à la construction

| Conception | Construit | Pourquoi |
|---|---|---|
| Trophée : 6e rangée d'`assets/ui/outremonde_hud.png`, `IconVaincu = 5` | planche à part `assets/ui/outremonde_bestiaire.png` (256 x 32, une rangée de 8 images), `kBestiaireSheet` ; même générateur (`BESTIAIRE` dans `tools/assetgen/outremonde_objets.py`) | une texture livrée n'est pas modifiée, et l'onglet « Pouvoirs » voulait la même rangée ; `OutremondeHud.h` ne change pas |
| Tests dans `test_outremonde.cpp` et `test_outremonde_ecrans.cpp` | un fichier : `tests/test_outremonde_bestiaire.cpp` (cas 1 à 7 bis, mêmes numéros qu'au § 7) | plusieurs sessions écrivent dans les deux autres |
| `outremondePrendreNeuves()` appelée tant que l'onglet n'est pas dessiné | ses réponses s'ajoutent (`merge`) au lieu de se remplacer | une fenêtre trop basse pour l'onglet aurait perdu les nouvelles à la deuxième image |
| Fiche d'une ombre de gardien : « Pas encore rencontrée. » | « Pas encore rencontré. », comme dans sa bande | accord avec « Gardien » |
| Défilement à l'ouverture : non précisé | la rangée de la créature décrite d'abord est amenée dans la vue | le dévoilement se fait sous les yeux du joueur |
| Cases d'au moins 108 u | au moins 120 u | 108 u donnait cinq colonnes, et des noms coupés à 960x540 ; 120 u donne les quatre colonnes du § 2 |
| Focus du clavier à l'arrivée dans la grille : non précisé | la première fois, il va à la rangée de la créature décrite (`OutremondeBestiaireVue::arrive`) | sinon la première rangée remplaçait aussitôt la créature nouvelle dans la fiche |
| Sauvegarde jamais réécrite (`Save::newer`) | `vues` ne vit alors que le temps d'une scène : après une vie perdue, les mêmes créatures se dévoilent de nouveau | accepté : rien n'est écrit sur un fichier d'une version plus récente |
| `omNeuves_` perdu quand la scène est refaite (vie perdue, « Recommencer », pierre de retour) | passé à la visite refaite (`PlayOptions::outremondeNeuves`) ; perdu seulement en quittant le monde | rencontrer une créature et mourir contre elle est le cas courant : le dévoilement attend la prochaine pause |
| Régions à venir invisibles tant que leurs salles ne sont pas livrées | tout le monde est listé : après les régions construites, celles dont les créatures sont déjà dans le jeu (Conduits, Sables creux, Forge noyée, Lacs du dessous, Cité des engrenages), en ombres, nom de la région affiché, couleur de son gardien ; leur fiche dit « Région pas encore ouverte. » et leur titre « Pas encore ouverte » à la place du compte (`Fiche::ouverte`) ; la liste se lit dans le champ `outremonde` des définitions, seuls les noms sont une table (`kNoms`, ordre du monde ; une région sans nom s'affiche « Outremonde », après les autres) | demande du joueur : « voir toutes les entités que je dois trouver dans tout le monde » ; l'ombre dit honnêtement qu'il n'y a rien à y chercher aujourd'hui |
| Un seul genre de boss (le gardien), une case par créature sans lien entre elles | genres de boss et formes aînées, voir « La deuxième vague » plus bas | plan du monde complet : 16 espèces + 8 aînées et 5 à 6 boss par région |
| Rencontrer : éveillée, à l'écran, dans la salle de Nova | et **montrée** : une créature encore déguisée (`Enemy::disguised()`, le Perlaguet des Lacs, qui passe pour une orbe d'énergie) ne compte qu'une fois découverte ; la galerie de la campagne suit la même règle | l'annonce « nouvelle créature » aurait dit à l'avance laquelle des orbes est fausse |
| ×4 du trophée | `outremonde_objets.py --scale 4 --out DOSSIER` l'écrit avec les autres (1024 x 128) ; à proposer sur le site à la livraison | hors dépôt, comme toute ×4 |

Demande : « faire comme un pokedex avec les ennemis rencontrés et ceux pas rencontrés on verrait que leur ombre pareil avec les boss ici ».
Base : proposition « sobre », corrigée par le jury, avec deux idées de « plaisir ». Arbre 2.192.0 non commis lu tel quel ; **rien compilé, lancé ni
vu à l'écran**. Se repérer par NOM : les lignes bougent.

**Quatre idées portent tout.**
1. Un onglet « Bestiaire » dans la pause de l'Outremonde, sur le modèle du « Sac ». Aucune nouvelle scène, aucun fichier de code nouveau.
2. Une seule donnée gardée en plus : `Save::vues`. La liste sort de `content.enemies()`, « vaincu » de `Save::taken`.
3. L'ombre est le vrai dessin animé teint en noir : `drawCreature(…, Color{0, 0, 0, 255})`. Toute créature future a la sienne sans travail.
4. À l'ouverture de l'onglet, les créatures rencontrées depuis la dernière fois passent de l'ombre à la couleur sous les yeux du joueur.

## Le jugement

| | Promesse | Technique | Taille | Risque | Plaisir | **Note** |
|---|---|---|---|---|---|---|
| **sobre** (gagnante) | 9 | 8 | 9 | 9 | 6 | **8,5** |
| plaisir | 9 | 8 | 5 | 6 | 9 | **7** |

- Les deux reposent sur du code qui existe : `drawCreature`, `noteCreaturesMet`, `idSet`, `Save::extra` / `newer`, `PauseMenu::stop` / `choiceStep`,
  `opt_.level` gardé tel que construit ; pour « plaisir », `Partie::surOrdre`, `donner`, `Conteneur::place`, `OnlineToasts::placeBanner`.
- « plaisir » ajoute une scène, une carte en plein jeu, une récompense, un ordre et trois ensembles sauvés : rien de cela n'est demandé, et elle a cinq lots.
- Son argument contre l'onglet ne tient pas : **mesuré avec la vraie police**, six onglets (« Pouvoirs » compris) prennent, en français, 276 px sur 282 au moins
  à 960x540, 323 sur 376 à 1280x720 et 484 sur 564 à 1920x1080, pour des touches LB / RB de 60 unités (valeur supposée large). C'est juste à
  960x540 : le test 7 le garde.

**Corrigé dans « sobre »** : « 0/1 gardiens » (singulier) ; « Pas encore rencontrée. » sous le mot « Gardien » (accord) ; nom de la gardienne coupé dans une
case étroite (83 px pour 58 à 960x540) ; fiche trop étroite (40 % au lieu de 36) ; image de case trop basse pour doubler les dessins de 48 px ; rang
d'onglet écrit en dur dans les tests. **Greffé de « plaisir »** : la bande large du gardien, et le dévoilement (sans donnée sauvée ni planche).

---

## 1. Ce que voit et fait le joueur

1. Il croise une Radicelle. Dès qu'elle est **éveillée, à l'écran, dans la salle où est Nova**, elle est notée et sauvée. Rien ne l'interrompt.
2. Il ouvre la pause : « Partie », « Carte », « Sac », **« Bestiaire »**, « Réglages » (« Pouvoirs », s'il est livré, vient juste après « Sac »).
3. Il ouvre l'onglet. Les créatures rencontrées depuis la dernière fois passent du noir à leurs couleurs (0,6 s, son `story_glow` une fois).
4. Il voit, région par région, toutes les créatures, puis le gardien dans une bande large à bord doré.
   - **Rencontrée** : dessin animé en couleur, nom dessous.
   - **Pas rencontrée** : ombre noire animée sur un halo de la couleur de la région ; aucun nom.
5. À droite, la fiche de la case visée : grand dessin animé, nom, description, points de vie, attaques. Pour une ombre : la grande ombre et « Pas
   encore rencontrée. », rien d'autre.
6. **Gardien, même règle** : une ombre jusqu'à ce que son combat s'ouvre (endormi dans son antre, il ne compte pas). Rencontré : dessin, nom, fiche et
   « Pas encore vaincu. ». Battu : « Vaincu » et un trophée animé.

| Geste | Clavier | Manette | Souris |
|---|---|---|---|
| Aller à l'onglet | Q / E | LB / RB | clic sur l'onglet |
| Rangée | ↑ ↓ | croix ou stick | survol |
| Case dans la rangée | ← → | croix ou stick | survol |
| Défiler | suit le focus | suit le focus | molette ou barre |
| Reprendre | Échap | B | REPRENDRE |

Les touches affichées viennent des réglages du joueur. Viser une case montre sa fiche ; Entrée, A et clic n'ont rien à faire, donc aucun bouton n'est dessiné. La
dernière fiche reste quand la souris quitte la grille. À l'ouverture : la première créature nouvelle, sinon la première connue, sinon la première ombre.

## 2. L'écran

Contenu de l'onglet (`PauseMenuLayout::content`) : 996 x 591 unités de référence ; `u` = `menu.layout().unit`. Police plancher : `readable()` (11,5 px écran).
Toute ligne simple passe par `ligne()` (`fitFont`, puis `elide`), locale à `OutremondeScreens.cpp`. Le moteur traduit à la mesure comme à
l'affichage : la règle vaut en français et en anglais.

```
 ( 3/8 créatures ) ( 0/1 gardien )
 ┌ grille, défile ───────────────────────┐ ┌ fiche, fixe (40 %) ┐
 │ Les Racines suspendues            3/9 │ │                    │
 │ [Akène ][ombre][Lumi. ][ombre]        │ │    grand dessin    │
 │ [ombre ][Radi. ][ombre][ombre]        │ │       animé        │
 │ [   ombre large   | Gardien         ] │ │ Radicelle          │
 │ [                 | Pas encore …    ] │ │ description        │
 │ (région suivante)                     │ │ Points de vie    2 │
 └───────────────────────────────────────┘ │ Attaques : Pinc.   │
                                           └────────────────────┘
```

| Zone | Contenu | Pourquoi rien ne se recouvre |
|---|---|---|
| Pastilles | rencontrées / livrées : « 3/8 créatures » (icône 7), « 0/1 gardien » (icône 8) | `menu.chips()` mesure et passe à la ligne |
| Fiche | 40 % de la largeur, à droite, 12 u d'écart avec la grille, marge intérieure 12 u | voir ci-dessous |
| Grille | le reste ; `ui.beginScroll("best", …)`, 14 u gardées pour la barre ; **seule zone qui défile** | hauteur du contenu = somme des titres et des rangées, calculée avant de dessiner |
| Titre de région | nom dans sa couleur (`Region::name`), « 3/9 » à droite, gardien compris | compte mesuré d'abord, le nom reçoit le reste |
| Case | dessin dans 96 u de haut (marge 6 u), puis une bande de nom **réservée**, même vide | nom par `ligne()` dans la largeur de la case |
| Bande du gardien | toute la largeur, même hauteur qu'une case, bord doré ; dessin sur 40 % ; à droite trois lignes : « Gardien », nom, état | hauteurs mesurées, centrées ensemble ; trophée carré d'une hauteur de ligne, avant « Vaincu », sa largeur ôtée du texte |

**Colonnes** : autant de cases d'au moins 108 u que la largeur en contient (1 au minimum), élargies pour la remplir : 4. Une rangée hors de la vue déclare son
arrêt et son `hotspot`, mais ne dessine rien : sa planche n'est pas chargée.

**Bande d'une ombre** : « Gardien », puis « Pas encore rencontré. » ; pas de troisième ligne. **Connu** : « Gardien », nom, « Pas encore vaincu. » ou « Vaincu ».

**La fiche se mesure de bas en haut ; l'image prend le reste.**
1. nom (`ligne`, gras, 26) ;
2. description (`measureWrapped`, puis `labelWrapped`, 17) ;
3. « Points de vie » à gauche, valeur à droite, mesurée d'abord ;
4. « Attaques », puis les noms séparés par « · » (`measureWrapped`, puis `labelWrapped`).

Repli si l'image tombait sous 60 u : attaques sur une ligne tronquée ; puis description de même ; si la place manque encore, pas d'image. Une zone trop basse
pour une rangée : l'onglet ne dessine que ses pastilles, comme le Sac.

**Calculé avec la vraie police, 9 natives, français et anglais** (à confirmer par le test 7) :

| Fenêtre | Case | Nom le plus large (hors gardienne) | Image de la fiche, cas le pire (L'Aïeule-Racine) |
|---|---|---|---|
| 960x540 | 68 px | 65 px | 109 u, soit 55 px |
| 1280x720 | 91 px | 65 px | 236 u |
| 1920x1080 | 137 px | 86 px | 244 u |

**Ombre lisible.** La teinte multiplie : du noir sur `kCase{14, 22, 46}` serait invisible. Fond d'une case d'ombre : `{46, 60, 98}`, plus un `ui.r().drawGlow` de la
couleur de la région, au souffle lent. Pas de « ? », qui cacherait la silhouette.

**Dévoilement** : au premier dessin de l'onglet, la teinte des créatures nouvelles va de `{0,0,0}` à blanc en 0,6 s (`Color::lerp`), case, bande et fiche ensemble.
Leur nom est écrit tout de suite : rien n'attend l'animation.

## 3. Les données

| Donnée | Où | Règle |
|---|---|---|
| `vues` | `outremonde::Save`, `std::set<std::string>`, clé `"vues"` à la racine d'`outremonde.json` | ids de créatures ; lue par `idSet` (64 caractères, 200 000 au plus) |
| vaincu | rien de neuf | l'objet `enemy` à `boss` vrai du monde **tel que construit** est dans `taken` |
| liste | rien de neuf | `content.enemies()` : `builtin`, et `outremonde` égal à une région de `Layout::regions` |
| nouvelles | `GameScene::omNeuves_`, mémoire seule | passées à la visite refaite (`PlayOptions::outremondeNeuves`) ; perdues seulement en quittant le monde avant l'ouverture : une animation de moins, rien d'autre |

- **Version** : `kVersion` reste 1, une clé s'ajoute. Une version plus ancienne la garde (`Save::extra`).
- **Ancienne sauvegarde** (2.191 à 2.194 : clé absente) : à l'entrée d'une vraie visite, les créatures posées dans les salles déjà visitées sont
  connues (`GameScene::outremondePrepare`), sans annonce « nouvelle créature » ; celles des autres salles restent en ombre, les gardiens battus
  restent connus par `taken`. Une seule fois : la sauvegarde écrite ensuite porte la clé, même vide. `Save::fromJson` ne devine toujours rien.
- **2.191** : la gardienne était Mycélia, sous le même id d'objet (`gardien_1888_4448`). `taken` vaut donc « rencontré et vaincu », sinon son ombre serait
  éternelle.
- **Fichier modifié à la main** : on parcourt les définitions, jamais `vues` ; un id inconnu, de la campagne ou d'une région absente ne change rien.
- **Hors ligne, sans compte** : identique. **Compte** : `outremonde.json` n'est pas synchronisé aujourd'hui, donc le bestiaire non plus ; aucun texte ne dit le contraire.
- **Écriture** : seulement à une première rencontre (`insert(…).second`), par `outremondeSave()`.
- **Essai de l'Antichambre** : `Save::newer` empêche l'écriture, rien à prévoir, pas même `outremondeEssai()`. Sa seule région est `antichambre`, qui n'a pas de
  native : liste vide, **onglet absent** pendant l'essai. Sa Marcotte n'est pas révélée dans la vraie partie.
- **Régions à venir** : listées après les régions construites, en ombres (`Fiche::ouverte` faux, « Région pas encore ouverte. ») ; un id de ces régions écrit à la main dans `vues` ne lève rien. La région ajoutée au générateur passe d'elle-même en tête, ouverte. Une région livrée sans son nom dans `bestiaire()` fait échouer le test 2.
- Rencontrer est un constat d'affichage, pas un choix : ni ordre `InputFrame`, ni `kSimulationVersion`, ni `kRankingGeneration`. `setTraining(true)` ne bouge pas ; rien
  n'entre dans `collection.met`, les statistiques ou les succès.

## 4. La technique

**Fichiers à créer : aucun.** L'onglet va dans `OutremondeScreens.cpp`, où `ligne`, `readable`, `lineHeight`, `width` et les couleurs sont locaux.

| Fichier | Changement |
|---|---|
| `game/outremonde/Outremonde.h/.cpp` | `Save::vues` (une entrée dans `toJson`, une ligne dans `fromJson`) ; `Fiche` ; `bestiaire()` |
| `ui/screens/GameScene.h/.cpp` | `noteCreaturesMet()` : branche Outremonde ; `omNeuves_` ; deux accès publics |
| `ui/screens/OutremondeScreens.h/.cpp` | `kOutremondeBestiaireTab`, `OutremondeBestiaireVue`, `drawOutremondeBestiaire()` |
| `ui/screens/OutremondeHud.h` | `IconVaincu = 5` dans `HudIcon` |
| `ui/screens/PauseScene.h/.cpp` | membre `omBest_` ; `onEnter`, `tabs`, `render` |
| `tools/assetgen/outremonde_objets.py` | une entrée dans `HUD` |

**`Outremonde.h`** (déclarations anticipées de `ContentDatabase` et `EnemyDefinition`) :
```cpp
std::set<std::string> vues;  // Save: creatures of this world met (their definitions' ids)

/// A creature of the bestiary: met (its drawing, its name) or not (its shadow).
struct Fiche {
    const EnemyDefinition* def = nullptr;
    Region region;
    bool vue = false, vaincu = false;  // vaincu: a guardian beaten
};
/// Every creature of the regions of `construit` (the world as built: a beaten guardian is still in it), region by
/// region, the guardians last.
std::vector<Fiche> bestiaire(const ContentDatabase& content, const LevelData& construit, const Save& s);
```
```cpp
std::set<std::string> battus;
for (const LevelObject& o : construit.objects)
    if (o.type == "enemy" && o.prop<bool>("boss", false) && s.taken.contains(o.id)) battus.insert(o.propStr("enemy"));
const auto tous = content.enemies();  // the guardians last already
std::vector<Fiche> out;
for (const Region& r : Layout::of(construit).regions)
    for (const EnemyDefinition* d : tous)
        if (d->builtin && d->outremonde == r.id) {
            const bool b = battus.contains(d->id);
            out.push_back({d, r, b || s.vues.contains(d->id), b});
        }
return out;
```
Les pointeurs visent les définitions du jeu (`builtin`), chargées au démarrage ; la liste ne vit que le temps d'une pause.

**`GameScene`** — `noteCreaturesMet()` est déjà appelée toutes les 0,25 s (`metTimer_`), après `outremondeUpdate` :
```cpp
void GameScene::noteCreaturesMet() {
    const bool om = opt_.outremonde;  // its own bestiary, in its own save (a training for everything else)
    if (om ? omAgain_ || omRoom_ < 0 : world_->training()) return;
    Rect seen = world_->camera().visibleArea(g_.app.renderer().width(), g_.app.renderer().height());
    if (om) seen = seen.intersection(omLayout_.rooms[static_cast<size_t>(omRoom_)].rect);  // not one glimpsed next door
    bool neuve = false;
    for (const auto& e : world_->enemies()) {
        if (!e->alive() || e->dormant() || !seen.intersects(e->box)) continue;
        const std::string& id = e->def().id;
        if (!om) {
            if (g_.collection.met.insert(id).second) collectionDirty_ = true;
        } else if (!e->def().outremonde.empty() && omSave_.vues.insert(id).second) {
            omNeuves_.insert(id);
            neuve = true;
        }
    }
    if (neuve) outremondeSave();
}
// public (.h), defined in the .cpp
std::vector<outremonde::Fiche> outremondeBestiaire() const;  // empty outside L'Outremonde; reads *opt_.level and omSave_
/// The creatures met since the tab was last drawn (they show their colours there), then none.
std::set<std::string> outremondePrendreNeuves() { return std::exchange(omNeuves_, {}); }
// private
std::set<std::string> omNeuves_;
```
Jamais `Save::load()` depuis la pause : l'essai montrerait la vraie partie.

**`OutremondeScreens.h`** :
```cpp
/// What the pause keeps of the bestiary while it is open.
struct OutremondeBestiaireVue {
    std::vector<outremonde::Fiche> fiches;  // read once, as the pause opens: the world waits
    std::set<std::string> neuves;           // met since the last time: from shadow to colours
    float depuis = -1.0f;                   // when the tab was first drawn (UIContext::time; -1: not yet)
    int col = 0;                            // the column the keys are on
    int choisi = -1;                        // the creature described (-1: chosen at the first drawing)
};
inline constexpr const char* kOutremondeBestiaireTab = "Bestiaire";
void drawOutremondeBestiaire(GameServices& g, PauseMenu& menu, OutremondeBestiaireVue& vue);
```
Dessin, dans cet ordre :
1. pastilles, puis `menu.take(menu.room())` ; rectangle vide ou zone trop basse : retour ;
2. **rangées** (premier indice, nombre de cases, titre ou non) : une région commence une rangée ; un gardien (`def->isBoss`) en fait une à lui seul ;
3. `ui.beginScroll("best", …)` ; pour **chaque** rangée, visible ou non : `menu.stop("best<n>", true)` et `ui.hotspot("best<n>", rect)`. Le rectangle de la première rangée
   d'une région englobe son titre : le défilement qui suit le focus le ramène à l'écran ;
4. si `ui.focused(id)` : ← → par `menu.choiceStep(id)`, borné à la rangée ; souris par `ui.usingPointer()` et `ui.mouseOver(case)`, comme `drawOutremondeSac` ;
5. dessin des cases qui coupent la vue, `ui.endScroll()`, puis la fiche.

Noms d'attaques : chacun par `i18n::tr`, joints par « · », puis `i18n::keep`. Points de vie : `std::format("{:g}", def->hp)`. Son : `g.uiSound("story_glow")`, une fois,
seulement si `neuves` n'est pas vide.

**`PauseScene`** : `onEnter` : `omBest_.fiches = game_.outremondeBestiaire()` ; `tabs()` ajoute l'onglet juste avant « Réglages » si la liste n'est pas vide ;
`render` :
```cpp
else if (tab == kOutremondeBestiaireTab) {
    if (omBest_.depuis < 0.0f) omBest_.neuves = game_.outremondePrendreNeuves();
    drawOutremondeBestiaire(g_, menu_, omBest_);
}
```
`spec.mapTab` reste 1, « Sac » reste au rang 2.

**Ne changent pas** : `CollectionScene`, `CreatureArt`, `PauseMenu`, `Partie`, `Commande.h`, `NewsCenter`, statistiques, succès. Hors de l'Outremonde, rien ne trahit ce monde.

## 5. Les dessins

| Dessin | Travail |
|---|---|
| Créatures et ombres | aucun : planches livrées, clip `idle`, teinte blanche ou noire |
| Trophée « vaincu » | 6e rangée de `assets/ui/outremonde_hud.png` : `("vaincu", "trophy", "#f2c36b", "#c58d55")` à la fin de `HUD` ; la forme `trophy` existe. 8 images de 32 x 32 (`icon_frames` : flotte, un reflet passe). ×1 : 256 x 160 devient **256 x 192** |
| Le même en ×4 | `outremonde_objets.py --scale 4 --out DOSSIER` : **1024 x 768**, 8 images de 128 x 128 ; hors dépôt, proposé sur le site |

Si une ×4 de cette planche est déjà proposée ou publiée, la refaire : il lui manquerait la rangée. Une seule planche est écrite dans le dépôt : vérifier que
les cinq premières rangées et les autres fichiers du script sortent identiques. Cadres, halos et bords : primitives du moteur, comme le Sac. Pas d'icône
d'onglet : la barre de pause n'en a pas.

## 6. Les textes

| Français | Anglais | État |
|---|---|---|
| gardien | guardian | **à ajouter** (pastille, total de 1) |
| gardiens | guardians | **à ajouter** (pastille, total de 2 et plus) |
| Pas encore rencontré. | Not met yet. | **à ajouter** (gardien) |
| Bestiaire / créatures / Gardien | Bestiary / creatures / Guardian | existent |
| Pas encore rencontrée. / Pas encore vaincu. / Vaincu | Not met yet. / Not defeated yet. / Defeated | existent |
| Points de vie / Attaques | Health points / Attacks | existent |
| noms, descriptions et attaques des 9 natives, noms des régions | | existent |

**Note de version.** FR : « Outremonde : un bestiaire dans la pause — chaque créature rencontrée y a son dessin animé, son nom et sa fiche ; les autres, gardiens
compris, n'y montrent que leur ombre ». EN : *Otherworld: a bestiary in the pause menu — every creature you have met has its animated drawing, its name and
its entry; the others, guardians included, show only their shadow*.

## 7. Les tests

`tests/test_outremonde.cpp` :
1. **Sauvegarde** (dans les cas existants) : `vues` relue comme écrite ; absente = vide ; nombre et id de 65 caractères écartés ; version toujours 1 ; `newer` n'écrit rien.
2. **Liste** : partie neuve = 8 créatures et 1 gardienne, toutes en ombre, gardienne en dernier ; `taken` avec `gardien_1888_4448` = vue et vaincue, sans `vues` ; un id inconnu
   ou de la campagne ne change rien ; un niveau sans région `racines` = liste vide.
3. **Complétable** : chaque créature listée est posée dans le monde, ou invoquée (`AttackDef::summonId` d'une attaque `Summon`, `deathSpawnId`) par une créature posée. Une
   région livrée avec une ombre impossible à lever est refusée ici.
4. **Rencontre, vraie boucle** : Nova près d'une radicelle = dans `vues` et dans le fichier ; `collection.met` inchangé ; gardienne endormie = non notée, combat ouvert = notée ;
   créature de la salle voisine dans le champ = non notée ; gardée à la visite suivante ; `outremondePrendreNeuves()` la rend une seule fois.
   **4 bis** : fichier sans clé `vues` et une salle visitée = ses créatures connues, les autres en ombre, rien d'annoncé ; clé présente et vide = rien.

`tests/test_outremonde_ecrans.cpp` (`Visite`, à qui l'on ajoute une taille de fenêtre et une sauvegarde de départ) :
5. **Ombre** : aucun nom, description ni attaque d'une créature non rencontrée n'est dessiné ; une fois dans `vues`, oui. Même chose pour la gardienne, puis « Pas encore
   vaincu. » et « Vaincu ».
6. **Clavier et souris** : E jusqu'à l'onglet (rang lu dans `PauseScene::tabs()`), ↓ jusqu'à `best0`, → change la fiche, ↓ passe à `best1`, survol d'une case change la fiche,
   Échap reprend. « Sac » toujours au rang 2. Liste vide : pas d'onglet.
7. **Mise en page** : tout en ombre, puis tout connu, chaque fiche visée ; 960x540, 1280x720, 1920x1080 ; français et anglais. Aucun texte n'en recouvre un autre ni ne sort de sa
   zone (écouteur : boîte et découpe) ; aucun libellé d'onglet tronqué. Avec 100 fiches factices, passées à `drawOutremondeBestiaire` dans un petit écran de test : dernière
   rangée atteinte au clavier et visible.

Restent verts sans retouche : `test_new_badges`, `test_pause_menu`, `test_determinism`.

## 8. Les lots

**Préalable** : la 2.192 livrée, l'arbre propre. L'Antichambre et « Pouvoirs » touchent aussi `PauseScene`, `GameScene`, `Outremonde` : **l'un après l'autre**, pas en même
temps. L'ordre entre eux est libre ; ce lot-ci ne prend aucun numéro d'ordre.

**Contrat commun** : `Save::vues` ; `Fiche{def, region, vue, vaincu}` ; `bestiaire(content, construit, save)` ; `GameScene::outremondeBestiaire()` et
`outremondePrendreNeuves()` ; `kOutremondeBestiaireTab` ; `IconVaincu = 5` (6e rangée).

| Lot | Fichiers | Rend |
|---|---|---|
| A. Données | `game/outremonde/Outremonde.h/.cpp`, `ui/screens/GameScene.h/.cpp`, `tests/test_outremonde.cpp` | tests 1 à 4 |
| B. Écran | `ui/screens/OutremondeScreens.h/.cpp`, `ui/screens/OutremondeHud.h`, `ui/screens/PauseScene.h/.cpp`, `tests/test_outremonde_ecrans.cpp` | tests 5 à 7 ; compile dès que les deux en-têtes de A sont posés (A commence par eux) |
| C. Dessin | `tools/assetgen/outremonde_objets.py`, `assets/ui/outremonde_hud.png` | la 6e rangée ; la ×4 hors dépôt |
| Final | `tools/i18n/catalog.json`, `data/i18n/en.json`, `data/assets/asset_versions.json` (et `code_refs.json` si son test le demande), `docs/OUTREMONDE.md`, `data/news/changelog.json`, version | `--i18n-audit` propre, tous les tests, ×4 proposée, CI, installateur |

A, B et C en parallèle ; Final seul, à la fin. Dans `docs/OUTREMONDE.md` : l'onglet, la clé `vues` (« La sauvegarde »), et pour les régions suivantes : « rien à faire, le test
« complétable » vérifie que chaque créature se rencontre ».

## 9. Décisions ouvertes (valeur retenue si le joueur ne dit rien)

1. **Gardien rencontré, pas battu** : révélé dès le début du combat, marqué « Pas encore vaincu. » (défaut). Autre choix : une ombre jusqu'à la victoire, comme dans la Collection.
2. **Nom des régions** : toujours affiché, même au-dessus d'ombres seules (défaut). Autre choix : caché avant la première visite.
3. **Parties déjà commencées** : tout en ombre, sauf les gardiens battus (défaut) ; aucune rencontre passée n'a été enregistrée.
4. **Message en jeu à chaque nouvelle créature** : non (défaut) ; la surprise attend dans l'onglet.
5. **Récompense pour une région complète** : non (défaut) ; « plaisir » proposait une Étoile de vie. Possible plus tard sans rien refaire.

## 10. Laissé de côté

- **Carte en jeu, prime, sceau de région, phases du gardien, écran plein** (« plaisir ») : non demandés ; ils doublaient presque le travail.
- **Bouton « Animation suivante »**, dégâts au contact, points faibles : le dessin au repos, la vie et les attaques suffisent à la fiche.
- **Entrée depuis la Collection ou la carte des planètes** : elle trahirait le monde caché.
- **Nombre de victoires, meilleur temps** : rien ne les compte ici ; il faudrait les inventer.
- **Total « / 100 », numéros, recherche, filtres** : on compte ce qui est livré ; un numéro changerait à chaque région.
- **Synchronisation au compte** : à faire un jour pour tout `outremonde.json`, pas pour le bestiaire seul.

**Non vérifié** : lisibilité réelle des ombres sur leur halo ; largeur exacte des touches LB / RB ; mémoire quand une centaine de planches (×4 comprises) ont défilé (seules les
rangées visibles chargent la leur) ; état de la ×4 d'`outremonde_hud.png` sur le site.

[← Retour à L'Outremonde](OUTREMONDE.md)

## La deuxième vague : genres de boss, formes aînées, saut de région (2.199)

Le monde complet prévoit par région 16 espèces, 8 formes aînées et 5 à 6 boss. L'écran s'y prépare sans qu'aucune
créature livrée ne change : deux champs **d'affichage seul** dans la définition (`docs/ENEMY_FORMAT.md`), lus par le
bestiaire et par personne d'autre — aucune règle du jeu, aucune empreinte, `kSimulationVersion` inchangée.

| Champ | Valeurs | Effet dans le bestiaire |
|---|---|---|
| `bossKind` | `gardien` (aussi quand il manque ou vaut autre chose), `champion`, `errant`, `cache` | le gardien garde la bande large ; les autres boss ont une **case ordinaire à bord doré**, dans une rangée à eux, avant la bande. Fiche : « Gardien », « Champion », « Errant », « Boss caché » |
| `elderOf` | l'`id` de l'espèce | **une case par aînée**, rangée juste après son espèce (même région, espèce non aînée ; sinon elle garde sa place par nom) ; insigne « Aînée » sur la case, « Forme aînée » sur la fiche. Le compte de région reste un seul nombre |

- **Ordre dans une région** (`outremonde::bestiaire`, `rangDe`) : créatures par nom, chaque aînée après son espèce ;
  puis champions, errants, boss cachés ; les gardiens en dernier. `Fiche::genre`, `Fiche::ainee`.
- **Pastilles du haut** : créatures, puis les boss par genre (« gardiens », « champions », « errants », « boss cachés »)
  tant qu'ils tiennent sur une ligne (`PauseMenu::chipLines`), sinon un seul compte « boss ».
- **Saut de région** : Page préc. / Page suiv. au clavier, **gâchettes** à la manette (les touches de « image
  précédente / suivante », réglables), clic sur la pastille d'une région à la souris. Le focus va à la première case de
  la région, son titre en haut de la grille. LB / RB et Q / E restent les onglets : sur cet onglet seulement, Page
  préc. / Page suiv. ne changent plus d'onglet (`PauseMenu::Spec::pagesTab`, `pageStep()`). Annoncé dans la barre du
  bas (« Régions ») quand les autres indications laissent la place.
- **Pastilles de région** (au-dessus de la grille, dès deux régions) : leur nom tant qu'une ligne les tient toutes,
  sinon leur compte, sinon leur couleur seule — mesuré, jamais coupé (`OutremondeBestiaireVue::pastilles`).
- **Paquets et copies** : les règles des paquets acceptent les deux champs (texte, 40 caractères) ; une créature de
  joueur qui les porte n'entre pas dans le bestiaire (il ne lit que les définitions du jeu à champ `outremonde`).
  Une copie faite dans l'éditeur et un renommage **ne les gardent pas** (comme `outremonde`).
- **« Vaincu » d'un boss qui n'est pas un objet posé (errant)** : pas encore écrit. Aujourd'hui « vaincu » se lit
  dans `taken` par l'objet du niveau marqué `boss` — un champion ou un boss caché **posés** le sont donc déjà. Un
  errant aura sa trace dans une clé à part de la sauvegarde (à côté de `vues`, ignorée par les versions d'avant
  via `Save::extra`), dès que la règle du monde est fixée.
- **Mémoire** : le test 9 imprime le nombre de textures et d'animations chargées après le parcours de toutes les
  fiches (rien n'est encore rendu en quittant la pause) ; à relire quand les ~285 planches arrivent.
- **Tests** : 8 (rangement, genres, les deux champs lus, écrits, acceptés par un paquet, perdus par une copie), 9
  (écran à 960×540 en français et en anglais : chaque fiche mesurée, cases dorées côte à côte, bande du seul gardien,
  insigne et fiche d'une aînée, saut par les pages, les gâchettes et un clic, indication du bas).

[← Retour à L'Outremonde](OUTREMONDE.md)
