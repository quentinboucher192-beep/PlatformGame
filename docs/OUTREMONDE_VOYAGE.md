[← Retour à L'Outremonde](OUTREMONDE.md)

# Voyager loin dans l'Outremonde : cahier des charges

**Lots 0 et 1 construits** (la mesure de la relance ; le voyage et la « Grande carte » à un onglet) : ce qui existe vraiment est décrit
dans [OUTREMONDE.md](OUTREMONDE.md#voyager-loin--la--grande-carte-) et, pour la mesure, dans [PERFORMANCE.md](PERFORMANCE.md) ; la
section « LOTS » ci-dessous dit ce qui diffère de ce cahier. **Lots 2 et 3 (épingles, route) : pas encore construits.**
Demande du joueur (23 décembre 2026) : dans un monde de plusieurs milliers de salles, aller loin ne doit pas
coûter deux heures ; trois outils, qui ne s'ouvrent pas tout de suite. Ce cahier sort d'un atelier de conception (trois lectures du code,
trois conceptions, une synthèse, une relecture contradictoire) fait sur l'arbre de la 2.197.0 (commit fd01ccef) : les numéros de ligne
cités datent de cet arbre. Rien n'y a été compilé ni joué ; « mesuré » veut dire : par des scripts Python sur le monde livré ou sur des
mondes fabriqués. GS = ui/screens/GameScene.cpp. Chaque lot livré remplace sa partie par la description de ce qui existe vraiment.

## RÉSUMÉ

1. Dans la pause, onglet « Carte », une ligne « Grande carte » ouvre un plan : un rectangle par salle visitée, de la couleur de sa région.
2. En haut du plan, un onglet par outil : Voyager, puis Épingles, puis Route. Fermé, il dit sous son nom ce qui manque : « bats un gardien », « encore 7 salles », « encore 27 salles ».
3. 20 salles visitées : les épingles. 40 : la route. Un gardien battu : le réseau de balises de sa région s'allume, et celui du Seuil avec le premier.
4. Voyager : près d'une balise allumée, ou au Seuil, les flèches sautent de balise en balise, Entrée : un fondu, Nova est là-bas. Gratuit.
5. À l'ouverture, le curseur est déjà sur le trajet utile : le Seuil si l'on est à une balise ; la balise d'où l'on vient si l'on est au Seuil.
6. Depuis le Seuil seulement, on repart aussi vers la dernière balise de CHAQUE région encore fermée : faire ses courses, ou un détour ailleurs, ne coûte pas une heure.
7. Épingles : Entrée sur une salle la marque. Chaque région dit ce qu'il y reste à faire, d'après ce qui a été vu.
8. Route : on choisit une salle visitée, une flèche dorée mène à la prochaine sortie, voyages compris ; elle se recalcule à chaque salle.
9. Une partie déjà avancée gagne tout à l'ouverture, en une seule annonce. Rien d'inconnu n'est montré.
10. Côté moteur : le voyage est un ordre (22) sur le chemin de la Pierre de retour ; route et épingles ne sont que de l'affichage.

## DÉBLOCAGE

PRINCIPE : aucun droit n'est écrit « débloqué » ; il se recalcule de ce qui est déjà gardé. Seul est gardé ce qui a été annoncé.

(a) CONDITIONS ET SOURCE
| Partie | Condition | Comment le jeu le sait |
|---|---|---|
| Épingles, « reste à faire » | `omSave_.visited.size() >= 20` (`kSallesEpingles`) | `Save::visited`, game/outremonde/Outremonde.h:65, rempli à l'entrée d'une salle, GS:3062. Seuil et cachées comptent |
| Route | `omSave_.visited.size() >= 40` (`kSallesRoute`) | idem |
| Voyage, région R | une salle `kind: "gardien"` de R dont TOUS les `enemy` `boss: true` sont dans `Save::taken` | écrit par « bossDefeated », GS:3020-3025 ; `keptOnceTaken`, Outremonde.cpp:262-265 ; même lecture que `formesEarned`, FormesMonde.cpp:5-19 |
| Voyage, région du Seuil | la région qui contient la salle `kind: "seuil"` : un antre vaincu, n'importe où | idem |
| Balise touchée | son nom est dans la clé NEUVE `balises` | aujourd'hui seule la dernière est gardée (`checkpoint`, Outremonde.h:73, GS:3036-3038) |
- La taille de `visited`, pas `visitedOf` : un outil gagné ne se referme pas si une salle disparaît du monde.
- « Un antre vaincu », pas « tous les antres de la région » : une région ouverte ne se referme pas si une livraison ajoute un second antre. Un boss hors d'un antre n'ouvre rien.
- Toute AUTRE région sans antre (livrée par morceaux) reste fermée, avec un texte vrai : « Le gardien de cette région n'est pas encore là. »
- Pas les trophées (retardés quand le sac est plein, Base.cpp:363-369), ni la forme gagnée (une région peut n'en donner aucune).

(b) LES SEUILS TIENNENT (mesuré)
- Sans pouvoir : 10 salles non cachées, dont celle du Dash (`r3_4`, à 9 passages). Avec le Dash : 52, soit 51 sans l'antre. Avec les cachées : 59. Avec Mini : 65.
- 20 et 40 s'atteignent donc sans salle cachée et sans battre le gardien (11 salles de marge pour 40). Le plus court chemin vers l'antre traverse 30 salles : les épingles viennent toujours avant le voyage, la route avant ou après.
- Au gain, le voyage sert : 12 balises, trajet moyen entre deux salles 3,1 passages au lieu de 11,5 ; au pire 6 au lieu de 31.
- À 4 200 salles pour 500 h (7 min par salle) : 20 salles vers 2 h 20, 40 vers 4 h 45. Une région s'allume à chaque gardien.
- Aujourd'hui, le premier gardien ouvre Le Seuil ET Les Racines : aucune région « encore fermée » n'existe après le gain. Cette règle ne se verra qu'à la deuxième région ; un monde d'essai la prouve.

UN RÉGLAGE ANNONCÉ NE TIENT PAS À LA LETTRE : « la dernière balise touchée ».
- Au Seuil, Nova arrive à x = 6832, l'Épicerie est à 7168, et la balise du Seuil, éteinte à chaque retour, est entre les deux : aller à l'Épicerie en ferait la dernière touchée, et le chemin du retour serait perdu.
- Un détour par une autre région, ouverte ou fermée, l'effacerait aussi.
- RETENU : la dernière balise de CHAQUE région encore fermée, « dernière » voulant dire la dernière où Nova s'est tenue : touchée, quittée ou rejointe par un voyage. Toujours au moins aussi généreux, et l'on ne saute toujours pas de balise en balise dans une région fermée.

DÉPART D'UNE RÉGION ENCORE FERMÉE : PERMIS.
- Permet : quitter une région en cours pour ses courses, puis revenir exactement d'où l'on est parti ; finir ailleurs.
- Empêche toujours : voyager à l'intérieur d'une région fermée. On n'y revient que depuis Le Seuil, sur une seule balise, atteinte à pied.
- L'interdire obligerait à une Pierre de retour (60 éclats) à chaque course.

(c) CE QUE LE JOUEUR VOIT
- Pause, onglet Carte : la ligne « Grande carte » dit le prochain gain : « Épingles : encore 7 salles à visiter », puis « Tracer la route : encore … », puis « Voyager : bats un gardien ». Tout gagné : ce qu'elle sait faire.
- Grande carte : un onglet fermé reste choisissable ; cadenas, ce qui manque sous son nom, la phrase entière dans le panneau. Son bouton porte cette phrase et répond par `ui_error` : jamais un bouton muet.
- Une balise touchée d'une région fermée reste désignable (drapeau creux) : « Bats le gardien de cette région pour y voyager. »
- Au gain : un titre de 5 s, « Ta carte s'enrichit », sous-titre « Pause › Carte : épingles ». Fonction `outremondeCarteNews()`, copie d'`outremondeFormeNews()` (GS:3179), appelée juste après elle ; elle attend `outremondeAnnonce()` (GS:3142) : jamais sur « VAINCU », une chute, un film ou en Mode concentré.
- Pas de badge « nouveau » : le titre et la ligne de la pause suffisent.

(d) SAUVEGARDE DÉJÀ AVANCÉE
- Même calcul à la première image possible : tout ce qui est gagné et absent d'`annonces` part dans UN titre : « Pause › Carte : épingles · tracer la route · voyager (Les Racines suspendues) ». Les outils sont joints par « · », les régions par une virgule : avec des virgules partout, deux régions gagnées à la fois casseraient l'anglais (mesuré).
- Un lot livré plus tard s'annonce de la même façon à ceux qui ont déjà le compte.
- 2.191 à 2.197, clé `balises` absente : une fois, on compte comme touchées les balises des salles de `visited`, `checkpoint` en fin de liste. Même méthode que `vues` (GS:2921-2930). Un peu généreux, et sans danger : la salle a été atteinte à pied.

(e) RIEN NE SE CONTOURNE
- Le moteur vérifie deux fois : à l'ordre (`Partie::refusVoyage`, la fonction même que lit l'écran) et à l'arrivée (`Partie::arrivee` : une marque `voyage` vers une balise non permise est effacée, et l'arrivée est celle d'aujourd'hui).
- Épingles et route : `GameScene::outremondeEpingler` et `outremondeTracer` refusent sous le seuil et hors des salles visitées, pas seulement l'écran.
- Parties enregistrées : aucune visite de l'Outremonde n'est enregistrée (GS:194-215) et le format des replays ne porte pas `command` (game/online/Replay.cpp:84-100). `kSimulationVersion` reste 35.
- Limite honnête : qui écrit à la main un gardien dans `taken` obtient sa région. C'est déjà vrai de tout le fichier ; il est local, sans classement ni succès.

(f) OÙ C'EST EXPLIQUÉ
- La ligne de la pause et chaque onglet, en permanence ; le titre du gain.
- Antichambre, carte 1 (`om_monde`, game/tutorial/Tutorial.cpp:65) : « … la carte de la pause se dessine à mesure, et gagne des outils quand tu explores. » Pas de carte neuve : l'essai n'a que 6 salles, rien ne s'y essaierait.
- docs/OUTREMONDE.md : section neuve « Voyager loin » ; « Les règles » (:58-60), « La sauvegarde », table des ordres (:558).

## RÈGLES

### VOYAGER
DESTINATIONS : une balise touchée d'une région ouverte ; Le Seuil (« ta base »), dès le premier gardien battu ; depuis Le Seuil seulement, la dernière balise de chaque région encore fermée. La balise du Seuil n'est pas une destination à part : Le Seuil en est une, avec l'arrivée de la Pierre de retour.

DÉPART : à moins de 48 px d'une balise ALLUMÉE (`presBalise`, Vif.cpp:395), ou n'importe où dans la salle `kind: "seuil"`. Une balise touchée à une visite d'avant est éteinte : la toucher la rallume. La balise portable n'est ni départ ni destination.

« DERNIÈRE » : le nom d'une balise passe en fin de `balises` à trois moments : on la touche, on en part (même si elle était déjà allumée), on y arrive par un voyage.

REFUS, une seule fonction, le premier qui s'applique :
| Cas | Message |
|---|---|
| rien n'est enregistré pendant cette visite (`Save::newer`) | « Rien n'est enregistré pendant cette visite : le voyage est fermé. » |
| aucun gardien battu | « Bats un premier gardien pour voyager. » |
| balise jamais touchée | « Tu n'as pas encore touché cette balise. » |
| région fermée, balise qui n'en est pas la dernière | « Bats le gardien de cette région pour y voyager. » (sans antre : « Le gardien de cette région n'est pas encore là. ») |
| dernière balise d'une région fermée, départ hors du Seuil | « Vers cette balise, on ne part que du Seuil. » |
| destination = salle de Nova | « Tu y es déjà. » |
| `activeBoss()`, `activeAmbush()`, ou salle `gardien` | « Pas en plein combat, ni dans l'antre d'un gardien. » |
| ni balise allumée, ni Seuil | « Approche-toi d'une balise allumée, ou va au Seuil. » |
Nova tombée, départ déjà demandé, rang hors liste : rien, sans message, comme `ordreVif` (Vif.cpp:441).

COMBAT ORDINAIRE : pas de refus. Seuls un gardien ou un boss engagé et une embuscade empêchent de partir ; ailleurs, atteindre la balise suffit. C'est voulu : le générateur ne met aucune créature à portée d'une balise (`foe()`, tools/levelgen/outremonde.py:516-520), même dans les 4 salles à balise livrées qui en ont une (r2_5, r-4_3, r5_2, r-3_2). À écrire tel quel dans docs/OUTREMONDE.md.

COÛT : aucun, ni objet ni délai. Son `teleport_out.wav`, fondu existant (0,3 s). Pas de message d'arrivée : le titre de la région s'affiche déjà.

| Élément | Après un voyage (comme après la Pierre de retour) |
|---|---|
| Ennemis, orbes, murs de cristal, portes et leviers des salles non réussies | reviennent |
| Coffres, objets, éclats, salles réussies, gardiens battus | gardés |
| Cœurs, vers une balise | tels quels ; elle est rallumée sans soigner |
| Cœurs, vers Le Seuil | tels quels à l'arrivée, mais la balise du Seuil, éteinte, les rend tous 96 px plus loin, comme après une Pierre. VOULU : rentrer à sa base soigne. Avantage neuf, car le voyage est gratuit : à dire au joueur et à écrire dans la doc |
| Énergie, recharges | remises à neuf |
| Forme, vif, armures, plaques | gardés ; pas de réparation à l'arrivée, ni par la balise du Seuil (Vif.cpp:281) ; la marque de la Rancune se perd |
| Compagnon | suit ; il redit son rôle |
| Sac, objet rapide, bourse, vies, sacs tombés, route, épingles | gardés |
| Balise portable posée | reste posée, non consommée |
| Lit | un voyage passe avant lui ; si Nova « dort », sa prochaine chute l'y ramène, règle inchangée |
| Point de retour après une chute (`checkpoint`) | la balise d'arrivée ; un voyage vers Le Seuil ne le change pas |
| Dernière vie perdue | `checkpoint` effacé comme aujourd'hui ; `balises` reste |
- La Pierre de retour est inchangée : de n'importe où, combat compris, sans rien avoir gagné.
- Antichambre : la ligne « Grande carte » n'y est pas ; l'ordre y est refusé.

### ÉPINGLES (lot 2)
- Une par salle visitée. Entrée fait tourner : aucune, « Coffre fermé », « À revoir en Mini » (une par forme GAGNÉE dont Nova a vu un passage dans cette salle), « À revoir avec une autre forme », « Repère », aucune.
- Passage d'une forme : `metadata.outremonde.passages`, rattaché à la salle de `mouth` (pas à celle de `rect` : pour 6 passages sur 11, `rect` est dans un recoin). Il ne compte que si `explored().seenPoint(mouth)`.
- Une forme encore inconnue n'est jamais nommée : la roue écrit exprès « Forme inconnue » (ui/screens/OutremondeFormes.cpp:219).
- Quand une forme est gagnée (`outremondeFormes`, GS:3130), chaque épingle « autre forme » d'une salle où Nova a vu un passage de CETTE forme devient « À revoir en … », dessinée pleine et non plus creuse. Une forme déjà possédée à la pose ne trompe donc jamais.
- Reste à faire, par région : « Salles à découvrir » (cachées jamais comptées), « Gardien à battre » (l'antre), « Coffres fermés », « Pouvoirs à prendre », « Cœurs de cristal à prendre », « Épingles », « À revoir en Mini : 2 ». Objets : seulement dans une salle visitée, au point déjà vu, non `hidden` : la règle des icônes de la carte. Lignes à zéro omises ; tout à zéro : « Rien d'autre en vue ici. », jamais « région finie ».
- Coût : UNE passe à l'ouverture de l'écran, le monde étant arrêté : trier d'abord par type (coffre, cœur, tablette, boss), chercher la salle ensuite, garder les comptes par région. Sans ce tri, 220 000 objets × 4 200 salles = près d'un milliard de comparaisons, `Layout::roomAt` relisant toutes les salles (Outremonde.cpp:55-66). Poser une épingle ne recompte que les épingles.

### ROUTE (lot 3)
- But : une salle visitée. Une seule route. Elle survit à la relance et au jeu quitté.
- Nœuds : les salles visitées. Arêtes : les `liaisons` du monde entre deux salles visitées, condition remplie : pouvoir TROUVÉ (même non porté) ou forme gagnée. Un mur de cristal revient à chaque relance : jamais « déjà ouvert ».
- Voyages : un nœud « réseau ». Y mènent Le Seuil et toute salle à balise touchée ; il mène au Seuil et aux balises touchées des régions ouvertes. Le Seuil mène aussi à la dernière balise de chaque région fermée. Rien de cela sans gardien battu.
- Coûts, en une seule file de priorité : un passage 1000 ; entrer dans le réseau 1000, en sortir 1001 ; Seuil vers une région fermée 2001. Un voyage vaut donc deux passages et, à longueur égale, le chemin qui voyage le moins gagne toujours, où que l'égalité se joue.
- PIÈGE, né de « on en part, elle devient la dernière » : en région fermée, balises A puis B touchées, Nova revenue en A, but près de B. Le chemin « A, Seuil, B » serait faux (partir de A fait de A la dernière) et la flèche tournerait en rond pour toujours. Donc : si le chemin trouvé part d'une balise d'une région fermée puis y revient par Le Seuil, refaire le calcul sans le retour vers cette région (une région de moins à chaque tour ; à pied, elle reste atteignable). Reproduit puis corrigé dans l'annexe B.
- Refait quand Nova change de salle et après une sauvegarde de la visite (balise, gardien, pouvoir, forme) ; jamais par image.
- Arrivée : la route s'efface, « Te voilà arrivée. » Aucun chemin : « Aucun chemin connu jusque-là. », rien n'est posé. But disparu du monde : ignoré.
- Flèche vers la prochaine liaison : « Route · 42 m », « Équipe : Dash · 42 m » (trouvé, pas porté), « Forme Mini · 42 m » (pas la forme en cours). Prochain pas = voyage : vers la balise de la salle, « Voyager · 12 m » ; au Seuil, pas de flèche, une phrase une fois : « Ta route continue par un voyage : ouvre la grande carte. »
- Aucune liaison n'est à sens unique aujourd'hui (la « trappe » se remonte) : rien n'est écrit pour ce cas.

## DONNÉES

### LE MONDE (lot 3 seulement)
`metadata.outremonde.liaisons`, à côté de `passages` (tools/levelgen/outremonde.py:1092), par la fonction `liaisons()` de l'annexe A :
{"a": "r-3_2", "b": "r-2_2", "x": 3472, "y": 1920, "pouvoir": "dash"}
{"a": "r3_0", "b": "recoin_288_34", "x": 10344, "y": 640, "forme": "mini"}
(x, y) : les pieds dans le passage. 66 liaisons, 65 salles reliées, le reste du fichier identique ligne pour ligne (essai sur une copie, par le lecteur « monde »). Livrer data/outremonde/outremonde.json régénéré dans le même commit (outremonde_essai.py, essai 0, à l'octet). Rien dans `rooms` (clés contrôlées, tests/test_outremonde.cpp:405-409).
Lues par une fonction à part, `liaisonsDe(level, layout)`, une fois dans `outremondePrepare` : pas dans `Layout::of`, appelée quatre fois et qui copie le JSON. Salle inconnue : ligne ignorée ; liste absente (Antichambre) : vide.

### LA SAUVEGARDE (`outremonde.json`, `version` reste 1)
| Clé | Contenu | Lot | Lecture |
|---|---|---|---|
| `balises` | noms des balises touchées, la dernière où Nova s'est tenue à la fin | 1 | 1 à 64 caractères, sans doublon, 4 096 au plus |
| `annonces` | « epingles », « route », « voyage:racines » | 1 | `idSet` |
| `objets.voyage` | nom de la balise d'arrivée, présent entre l'ordre et l'arrivée | 1 | 1 à 64 caractères |
| `epingles` | {"r3_4": "coffre"} : coffre, repere, forme, forme:mini (forme gagnée) ; autre valeur ignorée | 2 | `goodId`, `kMaxIds` |
| `route` | nom de la salle visée | 3 | 1 à 64 caractères |
- `balises`, `annonces`, `epingles`, `route` au premier niveau, PAS dans `objets` : une 2.197 garde les clés inconnues du premier niveau (Outremonde.cpp:104-107) mais réécrit `objets` sans elles.
- `balises` est toujours écrite, même vide : sa présence dit que la reprise est faite. À chaque ouverture, `checkpoint` y est ajouté s'il manque (partie passée par une 2.197).
- Tout par nom, jamais en pixels. Un nom que le monde ne connaît plus est gardé et n'est pas proposé.
- L'ordre de `balises` suffit pour « la dernière de chaque région » : aucune donnée de plus.
- `Save::newer` (fichier d'une version plus récente, ou illisible et impossible à mettre de côté, Outremonde.cpp:200-216) : rien n'est écrit, donc le voyage est refusé avec sa phrase.
- `annonce` ne change pas (0 à 3) : le test « 77 devient 3 » reste.

### AVEC LE LOT « GRAND MONDE »
On ne lit que `rooms`, les noms d'objets, `visited` et `seenPoint`. Ni PauseMap, ni image gardée, ni `map.origine`. S'il découpe le fichier du monde, `rooms`, `liaisons`, `passages`, balises et gardiens restent dans la partie toujours chargée.

## ENTRÉES

### PAR LA SIMULATION : LE VOYAGE SEUL
`Ordre::Voyager = 22` (game/outremonde/Commande.h ; réservé à « Téléporter », Base.h:63), traité dans le `switch` de `Partie::ordre`, donc avant `Base::ordre`. b << 8 | c = rang dans le réseau, 0xFFFF = Le Seuil. Le réseau est la liste des balises du monde TEL QUE CONSTRUIT, dans l'ordre du fichier : le rang ne dépend pas de l'ordre des balises touchées.

Fichier neuf game/outremonde/Voyage.cpp (ramassé par le GLOB_RECURSE, CMakeLists.txt:90), dans `Partie` :
```cpp
struct Relais { std::string id, region; int salle; Vec2 pieds; };                    // sauf la balise du Seuil
struct Antre { std::string region; std::vector<std::string> gardiens; bool battu; };
static constexpr int kVersSeuil = 0xFFFF;
std::vector<std::string> balises;                          // Save::balises, the last one she stood at at the end
void lireReseau(const LevelData& bati, const Layout& l, const Save& s);  // + reprise 2.191-2.197, Save::newer
void lireGardiens(const std::set<std::string>& pris);
bool voyageGagne() const;                                  // un antre battu, n'importe où
bool regionOuverte(const std::string& region) const;       // un antre battu ici ; région du Seuil : voyageGagne() ; sinon non
bool derniereDeSaRegion(int rang) const;                   // aucun nom de la même région après elle dans balises
std::string refusDestination(int rang, bool duSeuil) const; // sert aussi à la route
std::string refusVoyage(const GameWorld& w, int rang) const;
const Relais* arrivee();                                   // la marque vérifiée, effacée si refusée
void noterBalise(const std::string& id);                   // passe en fin de liste, modifie_
```
- ORDRE ACCEPTÉ : `if (const CheckpointEntity* b = balisePres(w)) noterBalise(b->id());` puis, vers une balise, `etat.voyage = id` ; vers Le Seuil, `etat.auSeuil = true` avec `annonce` à 0 (sinon « Pierre de retour… » s'afficherait). Enfin `suite_ = Suite::Retour`, `modifie_ = true`. `Suite::Retour` est réemployée : `outremondeFollow` (GS:3111) et `restart()` marchent sans changement. Refusé : `repondre(w, refus)`.
- `balisePres(w)` : le corps de `presBalise` rendant l'entité ; `presBalise` reste et rend un booléen (cinq contrôles des essais du vif le comparent à un booléen).
- BALISE TOUCHÉE : dans `apresPasVif`, où `w.checkpointId() != baliseVue_` est déjà testé (Vif.cpp:279) : `noterBalise`.
- GARDIEN BATTU : dans `outremondeEvent`, à côté de `recompenser` (GS:3025) : `lireGardiens(omSave_.taken)`. Une seule source, `taken`, pendant la visite comme à la suivante.
- ARRIVÉE, `outremondePrepare` (GS:2947-2949), entre `auSeuil` et la balise portable : `else if (const Relais* r = omPartie_->arrivee()) { omSave_.balise = r->id; opt_.spawn = r->pieds; }`. `arrivee` note la balise. `outremondeStart` rallume déjà `omSave_.balise` sans soin (GS:2962-2964).
- `Partie::demarrer` (Partie.cpp:272) : la balise portable n'est consommée que si `etat.voyage` est vide aussi ; puis `voyage` effacé, `modifie_ = true`.
- `outremondeSave` : écrit `omSave_.balises = omPartie_->balises`.

TRAJET : grande carte -> `outremondeOrder(k.pack())` -> pas immobile -> sauvegarde -> l'écran se ferme (`outremondeLeaving()`) -> la pause se ferme -> `restart()`. Jeu coupé entre-temps : la visite suivante arrive à destination. Entre l'ordre et la relance, `suite_` empêche déjà de perdre cœurs ou vie (Partie.cpp:721, 726).

`kSimulationVersion` (35), `kRankingGeneration` et les empreintes ne bougent pas : preuve, tests/test_determinism.cpp vert SANS modification.

### AFFICHAGE PUR
Plan, curseur, onglets, épingles, reste à faire, route, flèche, annonces : la simulation ne les lit jamais, donc aucun ordre.

## INTERFACE

### ONGLET CARTE DE LA PAUSE
- Une ligne « Grande carte » sous la carte, si `inOutremonde() && !outremondeEssai()` : `menu_.row({"grandecarte", "Grande carte", <prochain gain>, "campaign", couleur})`, puis `resumeFocus_ = "pause/grandecarte"` et `pushScene`.
- PIÈGE 1 : `reserveRows(1)` ne suffit pas. `drawMapTab` prend toute la place (ui/screens/PauseScene.cpp:435) et `take` ajoute `blockGap`, plus que les 6 u réservés : la ligne ne serait jamais dessinée (PauseMenu.cpp:664-673). Écrire `menu_.reserveRows(1, menu_.layout().blockGap)`.
- PIÈGE 2 : il n'existe pas d'icône « map », et un nom inconnu ne dessine rien (ui/widgets/CosmicStyle.cpp:95-108) : prendre `campaign`.
- Au retour : `omLeave_ = game_.outremondeLeaving();` en tête de `PauseScene::onResume` (avant son retour anticipé) ; la ligne 263 ferme alors la pause.
- Atteinte par ↓ après « Retour à la carte », ou ↑ depuis REPRENDRE. L'onglet garde le rang 1 ; ← → font toujours défiler la carte.

### ÉCRAN « GRANDE CARTE » (ui/screens/OutremondeCarte.h/.cpp, neuf)
`isOverlay()` faux : rien n'est redessiné dessous, l'image gardée de la pause n'est pas touchée. Accès neuf en lecture à `omLayout_` et `omRoom_` (`outremondeSaveData()` existe).

PLACEMENT, tout mesuré, à la suite (u = `ui.scale()`, 1 px à 960 x 540 = 2 u ; polices ≥ 11,5 px par `outils::readable`) :
1. En-tête : titre ajusté (25 % de la largeur au plus), puis les onglets, deux lignes chacun (nom, état), une même taille pour tous, réduite puis tronquée ; hauteur = les deux lignes mesurées + 14 u.
2. Pied : une ligne d'aides (`Glyphs::drawHint`), autant qu'il en tient.
3. Panneau à droite : 28 % de la largeur, entre 320 u et 470 u. D'abord réservés en bas : « Fermer », le bouton, la phrase de refus (hauteur de la plus longue, `measureWrapped`). Puis de haut en bas : « ‹ région › », salles visitées, état du réseau, la salle visée (libellé, distance), reste à faire. Une ligne qui ne tient pas n'est pas dessinée ; un essai exige que tout tienne à 960 x 540.
4. Le plan : le reste. Calculé, à mesurer : environ 695 x 470 à 960 x 540, 927 x 627 à 1280 x 720.

ÉCHELLE UNIQUE, SANS ZOOM : la plus grande qui fait tenir la plus vaste région visitée, bornée pour qu'une salle d'une case fasse 96 à 184 u de large, soit 48 x 27 à 92 x 51 px à 960 x 540 (58 x 32 aujourd'hui). Une région plus vaste que le cadre se parcourt : la vue suit le curseur. Seules les salles du cadre sont dessinées.

RECOINS : à l'échelle, les six recoins livrés feraient 12 à 16 x 4 à 5 px. Toute salle a donc une taille minimale de dessin ET de clic, 28 x 20 u (14 x 10 px à 960 x 540). Un recoin agrandi reste collé au mur de sa salle et grandit dans sa propre case ; dessiné après les autres, testé en premier au clic.

UNE PLACE PAR SIGNE, dans la moitié haute de la salle : à gauche la balise (ou la maison du Seuil), au milieu Nova, à droite l'épingle, 20 x 24 u chacun (à 48 px de large : 2 à 12, 19 à 29, 36 à 46). La visée est un cadre épais autour de la salle. Lot 3 : la route passe sous les signes, trait doré, voyage en pointillé. Dans un recoin, un seul signe : Nova, sinon l'épingle.
Une FORME par signe, pas seulement une couleur : balise voyageable (drapeau plein), touchée mais fermée (drapeau creux), vue jamais touchée (drapeau gris barré), Seuil (maison), Nova (anneau), épingles (coffre par `drawMapChest`, losange creux « autre forme », losange plein « À revoir en Mini », point). Salle visitée pleine ; connue par une Carte de région, contour seul ; cachée non visitée, rien.

GESTES
| | Clavier | Manette | Souris |
|---|---|---|---|
| Viser | flèches | croix, stick gauche | clic sur une salle |
| Agir | Entrée, Espace | A | clic sur le bouton du panneau |
| Onglet | MenuTabPrev / Next (Q E, Page préc. / suiv.) | LB RB | clic |
| Région suivante, précédente | Tab, Maj+Tab | Y, X | clic sur « › », « ‹ » |
| Déplacer la vue | suit la visée | suit la visée | glisser ; molette : haut et bas, Maj + molette : côtés |
| Fermer | Échap | B | « Fermer » |
- Vue déplacée à la souris : elle reste là jusqu'à la prochaine visée aux flèches.
- Touches existantes : `ViewPartNext` / `ViewPartPrev`, lues comme dans ui/widgets/HitPartsView.cpp:639-644. Les aides viennent des touches réglées.
- Le seul widget à focus est le bouton du panneau (`outils::bouton`), focus redonné chaque image : Entrée agit toujours sur la salle visée. Les flèches sont lues par l'écran, puis `consumeNavigation(true, true)`. Tout le reste est en `mouseClick`, qui ne prend pas le focus (UIContext.cpp:448).
- Clic ou glisser : plus de 6 px entre l'appui et le relâchement = glisser (`mouseClick` répond aussi après un glisser). Un clic vise, il ne voyage jamais.
- Cibles : Voyager, Le Seuil et les balises touchées ou vues ; Épingles et Route, les salles visitées.
- SAUT, fonction pure sur une liste de points (`cibleSuivante(points, courante, direction)`) : dans un cône de 45°, la cible qui minimise « le long + de côté » ; cône vide, la même chose dans tout le demi-plan. La v1 comptait deux fois l'écart de côté : sur 300 mondes fabriqués de 66 balises, 13 avaient une balise qu'aucune flèche n'atteint. Avec le poids 1 : aucun sur 1 500, ni à 400 salles et 40 recoins, ni à 800 cibles, ni sur le monde livré. En moyenne 4,7 appuis dans une région de 66 balises, 13 au plus.
- Région suivante : la dernière balise de cette région (Voyager), sinon sa première salle visitée.
- À l'ouverture : onglet Voyager si Nova peut partir, sinon le premier onglet gagné, sinon Voyager. Visée : la destination du prochain voyage de la route s'il y en a un ; au Seuil, la dernière de `balises` où l'on peut aller ; à une balise, Le Seuil ; sinon la cible la plus proche de Nova.
- Boutiques et retour, une fois la grande carte ouverte : Entrée à l'aller, Entrée au retour, là d'où l'on est parti.
- `refusVoyage` (qui lit toutes les entités) et « Reste à faire » : à l'ouverture, et `refusVoyage` quand la visée change ; jamais par image.

### FLÈCHE (lot 3)
- La construction des zones à éviter (GS:1712-1746) sort de `drawEnemyArrows` dans `arrowKeepOut(l)`, car elle est sautée quand aucun ennemi n'est hors champ (GS:1710).
- `drawRouteArrow(view)` après `drawEnemyArrows` (GS:2436) : `TeamArrows::draw` avec un seul `Mate{-1, view.toScreen(rect 32 x 48), kOr, TeamArrows::label(mots, false, distance)}`, `enemyArrowAreas_` ajoutée à l'évitement puis complétée.
- Sortie visible à l'écran : `TeamArrows` ne dessine rien ; un anneau doré est posé dessus, sauf s'il touche une zone à éviter.
- Mêmes silences que les autres flèches (film, hors `Playing`, roue ouverte). Sans route, rien. Pas de réglage neuf : « Effacer la route » l'éteint.

### TEXTES (français / anglais, data/i18n/en.json)
LOT 1
- Grande carte / Large map ; Voyager / Travel ; bats un gardien / beat a guardian ; Voyager : bats un gardien / Travel: beat a guardian ; Voyager de balise en balise / Travel from beacon to beacon
- D'une balise allumée à une autre, sans rien dépenser. / From one lit beacon to another, at no cost.
- Réseau allumé / Network lit ; Réseau éteint / Network dark ; Dernière balise touchée / Last beacon touched
- Rien n'est enregistré pendant cette visite : le voyage est fermé. / Nothing is saved during this visit: travelling is closed.
- Bats un premier gardien pour voyager. / Beat a first guardian to travel.
- Tu n'as pas encore touché cette balise. / You have not touched this beacon yet.
- Bats le gardien de cette région pour y voyager. / Beat this region's guardian to travel there.
- Le gardien de cette région n'est pas encore là. / This region's guardian is not here yet.
- Vers cette balise, on ne part que du Seuil. / You can only leave for this beacon from the Threshold.
- Tu y es déjà. / You are already there.
- Pas en plein combat, ni dans l'antre d'un gardien. / Not during a fight, nor in a guardian's den.
- Approche-toi d'une balise allumée, ou va au Seuil. / Get close to a lit beacon, or go to the Threshold.
- Ta carte s'enrichit / Your map grows ; Pause › Carte : {0} / Pause › Map: {0} ; voyager ({0}) / travel ({0})
- La carte 1 de l'Antichambre, retouchée ; les aides de l'écran ; une ligne de note de version.
LOT 2
- Épingles / Pins ; épingles / pins ; Voyager et épingler / Travel and pin ; encore {0} salles / {0} more rooms ; encore 1 salle / 1 more room
- Épingles : encore {0} salles à visiter / Pins: {0} more rooms to visit ; Épingles : encore 1 salle à visiter / Pins: 1 more room to visit
- Marque une salle pour ne pas l'oublier. / Mark a room so you do not forget it.
- Changer l'épingle, Retirer l'épingle / Change the pin, Remove the pin (« Épingler » / Pin et « Repère » / Marker existent)
- À revoir en {0} / Come back as {0} ; À revoir en {0} : {1} / Come back as {0}: {1} ; À revoir avec une autre forme / Come back in another form
- Reste à faire / Left to do ; Salles à découvrir : {0} / Rooms to discover: {0} ; Gardien à battre / Guardian to beat ; Coffres fermés : {0} / Locked chests: {0} ; Pouvoirs à prendre : {0} / Powers to take: {0} ; Cœurs de cristal à prendre : {0} / Crystal hearts to take: {0} ; Épingles : {0} / Pins: {0} ; Rien d'autre en vue ici. / Nothing else in sight here.
LOT 3
- Route / Route ; Tracer la route / Plot the route ; tracer la route / plot a route ; Effacer la route / Clear the route ; Voyager, épingler, tracer la route / Travel, pin, plot a route
- Tracer la route : encore {0} salles à visiter / Plot a route: {0} more rooms to visit ; et le singulier
- Choisis une salle déjà visitée : une flèche t'y mène. / Choose a room you have visited: an arrow leads you there.
- Salles : {0} / Rooms: {0} ; voyages : {0} / trips: {0} (joints par « · », sans pluriel à accorder)
- Aucun chemin connu jusque-là. / No known way there. ; Te voilà arrivée. / You have arrived. ; Ta route continue par un voyage : ouvre la grande carte. / Your route goes on by travelling: open the large map. ; Équipe : {0} / Equip: {0}
Existent déjà : Coffre fermé, Balise, Forme {0}, Salles visitées : {0} / {1}. Vérifier par `--i18n-audit`.

## ESSAIS

### LOT 1 : tests/test_outremonde_voyage.cpp (neuf ; monde d'essai fabriqué : un Seuil, deux régions gardées, une région sans antre)
- « voyage 1 : une ancienne sauvegarde » : sans clé `balises`, celles des salles visitées, `checkpoint` à la fin ; clé vide : `checkpoint` seul ; noms inconnus gardés, jamais proposés ; fichier hostile ; aller-retour identique.
- « voyage 2 : région par région » : rien sans gardien, même toutes balises touchées ; le premier ouvre sa région et Le Seuil, ni l'autre région gardée ni celle sans antre ; antre à deux boss : les deux ; un boss hors d'un antre n'ouvre rien ; même résultat pendant la visite et à la suivante.
- « voyage 3 : chaque refus » : son message, `Etat` et `balises` identiques, `suite()` nulle ; gardien engagé, embuscade, antre, loin d'une balise, sauvegarde `newer` ; rang 65534, Nova tombée, départ déjà demandé : rien.
- « voyage 4 : revenir d'où l'on part », région fermée : (1) A, B, retour à A allumée, départ : le retour est A ; (2) arrivée par voyage en D, S touchée ensuite, départ de D : le retour est D ; (3) région ouverte, arrivée par voyage en X, puis Le Seuil : la visée d'ouverture est X ; (4) l'Épicerie et la balise du Seuil n'y changent rien ; (5) refusée d'ailleurs que du Seuil ; (6) survit à la dernière vie.
- « voyage 5 : deux régions fermées entamées » : les deux retours permis depuis Le Seuil, une seule balise dans chacune.
- « voyage 6 : mêmes entrées, même visite » : deux fois ; `Etat`, `balises`, `suite()` et `simulationStateHash` égaux (l'empreinte ne voit pas `Etat`).
- « voyage 7 : arrivée » (vraie boucle, modèle tests/test_outremonde_boucle.cpp:74) : lit occupé ET balise portable posée, Nova est à la balise choisie ; cœurs, forme, sac, plaques inchangés ; balise portable toujours posée ; marque effacée. Vers Le Seuil : `checkpoint` inchangé, aucun message de Pierre, la balise du Seuil rend les cœurs.
- « voyage 8 : fichier modifié, jeu coupé » : marque vers une région fermée, un nom inconnu ou une balise non touchée : effacée, arrivée ordinaire ; quitté entre l'ordre et la relance, la visite suivante est à destination.
- « voyage 9 : le monde livré » : toute région sauf celle du Seuil a son antre ; l'antre des Racines a pour seul boss `gardien_1888_4448` (un boss de plus refermerait la région chez ceux qui l'ont battu) ; aucune balise dans un antre ; une balise au plus par salle.
- « voyage 10 : annonces » : gardien battu, un seul titre, jamais redit ; pas pendant « VAINCU » ; aucune dans l'essai ; le sous-titre anglais entier avec une puis deux régions (lots 2 et 3 : avec deux puis trois outils).
- « grande carte 1 : la ligne de la pause » : dessinée et atteignable à 960 x 540 et 1280 x 720 ; absente de l'essai.
- « grande carte 2 : clavier, manette, souris » : ouvrir, viser, voyager, tout se ferme ; un glisser et la molette ne choisissent rien, un clic ne voyage pas ; Échap revient à la pause.
- « grande carte 3 : placement » : français et anglais, 960 x 540, 1280 x 720, 1920 x 1080, onglets fermés et ouverts : aucun texte coupé ni superposé (modèle `checkPause`, tests/test_pause_menu.cpp:182) ; à 960 x 540, les 65 salles visitées se visent toutes au clic, recoins compris, et les signes d'une même salle ne se recouvrent pas.
- « grande carte 4 : toute cible s'atteint aux flèches » : `cibleSuivante` seule, sans charger de monde : monde livré (12 balises, 65 salles), et dispositions fabriquées à graine fixe (66 balises ; 400 salles et 40 recoins ; 800 cibles).
- « grande carte 5 : rien de caché » : une salle cachée non visitée n'est ni dessinée, ni visée, ni comptée.
- À étendre : tests/test_pause_menu.cpp:623 (la ligne, et 960 x 540). tests/test_determinism.cpp : vert sans y toucher.

### LOT 2 : tests/test_outremonde_epingles.cpp
- « épingles 1 » : refusées à 19 salles, posées à 20, gardées après relance ; salle non visitée refusée ; fichier abîmé.
- « épingles 2 : les formes » : passage jamais vu : ni nommé ni proposé ; forme inconnue : jamais nommée ; Mini gagnée : l'épingle « autre forme » de la salle dont le passage a été vu devient « À revoir en Mini », les autres non ; un passage d'une forme déjà possédée ne change pas une épingle « autre forme » ; passage de recoin rattaché à la salle de `mouth`.
- « reste 1 » : coffre ouvert, objet pris, objet `hidden`, point jamais vu : jamais comptés à tort. « grande carte 3 » et « 5 » rejouées.

### LOT 3 : tests/test_outremonde_route.cpp
- « liaisons » : autant que d'ouvertures dans les murs hors recoins (`passagesOf`, tests/test_outremonde.cpp:1010) ; toutes les salles reliées ; un `power_gate` sur chaque liaison `pouvoir` et sur aucune autre.
- « route 1 : le plus court » : boucle, cristal avec et sans Dash trouvé, recoin avec et sans Mini, salle non visitée, voyage plus court ; égalité au MILIEU du chemin et à la dernière étape, salles données dans les deux ordres : on marche.
- « route 2 : jamais un voyage refusé » : réseau éteint ; vers une région fermée, depuis Le Seuil seulement, deux régions fermées à la fois ; de A vers B dans la même région fermée : à pied, et suivre la route jusqu'au bout arrive toujours.
- « route 3 : vraie scène » : refusée à 39 salles ; s'écarter recalcule ; arriver efface ; survit à une relance.
- « route 4 : flèche » : hors écran, sortie visible, rien sans route ; ni sur le HUD, ni sur les autres flèches. tests/test_outremonde_formes.cpp:1984-2039 rejoué.
- « route 5 : 4 200 salles » : temps affiché. outremonde_essai.py : dans `juger`, les liaisons livrées sont toujours là.

## LOTS

Un installateur, une ligne de note de version et son anglais à la fin de chacun.

LOT 0, LA MESURE : FAIT (23 décembre 2026). Moteur Release, sans fenêtre. Avant la correction du lot « grand monde » : la relance coûtait 0,1 s sur le monde livré (65 salles), 2,1 à 3,2 s sur un monde d'essai de 965 salles, 41 à 49 s à 4 200 salles ; le critère de 2 s à 965 salles n'était PAS tenu, à cause d'une fonction qui n'est pas du voyage (`outremonde::formesEarned`, qui recopiait le tableau des salles pour chaque salle). Après cette correction : 0,09 s, 0,58 à 0,73 s (critère TENU) et 2,8 à 3,6 s à 4 200 salles. Détail, mémoire, sauvegarde, autres limites trouvées (50 000 objets par niveau, terrain trop grand à cuire, règle des 18 types du générateur) et façon de refaire la mesure : docs/PERFORMANCE.md, « La relance d'une visite de L'Outremonde, monde par monde ». CONSÉQUENCE : le lot 1 se livre ; à 4 200 salles, la relance reste à accélérer avant le grand monde.

LOT 1, LE VOYAGE ET LA GRANDE CARTE : FAIT (un seul onglet : Voyager ; rien n'annonce ce qui n'existe pas encore). Description de ce qui existe : docs/OUTREMONDE.md, « Voyager loin : la « Grande carte » ».
- Fichiers : game/outremonde/Commande.h, Base.h (commentaire), Partie.h/.cpp, Voyage.cpp (neuf), Vif.cpp, Outremonde.h/.cpp (`balises`, `annonces`) ; ui/screens/GameScene.h/.cpp, PauseScene.cpp, OutremondeCarte.h/.cpp (neufs) ; game/tutorial/Tutorial.cpp, data/i18n/en.json, docs/OUTREMONDE.md, docs/OUTREMONDE_ANTICHAMBRE.md, docs/PERFORMANCE.md.
- Essais : « voyage 1 » à « 10 », « grande carte 1 » à « 5 » (tests/test_outremonde_voyage.cpp), tests/test_pause_menu.cpp étendu (la ligne, 960 x 540).
- Simulation : un ordre de plus (22), dans l'Outremonde seulement, jamais enregistré ; `kSimulationVersion` et empreintes inchangées, tests/test_determinism.cpp non modifié.
- CE QUI DIFFÈRE DE CE CAHIER :
  - La ligne de la pause ne parle que du voyage (« Voyager : bats un gardien », puis « Voyager de balise en balise ») : les épingles et la route n'existent pas encore, rien ne les annonce. L'écran n'a qu'un onglet, qui dit « ouvert » ou « bats un gardien ».
  - `balises` n'est écrite qu'une fois lue ou reprise (une sauvegarde jamais ouverte par cette version ne gagne pas de clé vide), puis toujours, même vide.
  - Un nom hors du réseau (inconnu du monde, ou la balise du Seuil) n'entre jamais dans `balises` ; ceux déjà dans le fichier y restent, à leur place.
  - À l'arrivée, la marque `voyage` est revérifiée comme si Nova partait du Seuil (le seul endroit d'où la dernière balise d'une région fermée s'atteint) ; l'ordre, lui, a vérifié d'où elle partait vraiment.
  - Le monde livré a 12 balises : 11 dans le réseau, plus celle du Seuil, qui n'est pas une destination à part.
  - Les flèches ‹ › de région et l'aide « Région suivante » n'apparaissent qu'avec deux régions visitées au moins.
  - Deux textes de plus que la liste : « ouvert » (l'état de l'onglet gagné) et « Aucune balise dans cette salle. » (une salle sans balise visée au clic).
  - Dans l'essai de l'Antichambre, l'ordre est refusé par la phrase « Rien n'est enregistré pendant cette visite : le voyage est fermé. »
  - Le plan n'a qu'une échelle (une case de 96 à 184 unités d'interface de large), sans zoom ; une salle plus petite qu'un signe (un recoin) est agrandie dans sa propre case pour rester visible et cliquable.

LOT 2, LES ÉPINGLES ET LE RESTE À FAIRE
- Fichiers : Outremonde.h/.cpp, GameScene.*, OutremondeCarte.cpp, en.json, docs. Avant la route : rien à changer dans le monde, et le joueur les gagne en premier.
- Essais : « épingles 1 », « 2 », « reste 1 », « voyage 10 » à deux outils. Simulation : rien.

LOT 3, LA ROUTE
- Fichiers : tools/levelgen/outremonde.py, outremonde_essai.py, data/outremonde/outremonde.json, Outremonde.h/.cpp, game/outremonde/Route.h/.cpp (neuf, calcul pur), GameScene.*, OutremondeCarte.cpp, en.json, docs (corriger docs/OUTREMONDE.md:103 « trappe à sens unique » et :106 « ne demande que ce que Nova a au départ » : il faut le Dash dès la onzième salle).
- Essais : « liaisons », « route 1 » à « 5 », « voyage 10 » à trois outils. Simulation : rien (`liaisons` n'est lue que par l'affichage).

PEUT ATTENDRE : touche directe (M / Vue) ; vue « monde » et zoom ; Conduits en lignes express ; liaisons à sens unique ; noms de salles ; texte libre d'épingle ; réglage de la flèche ; badge « nouveau » ; refus pendant un film (aucun ne se joue dans le monde livré) .

LE TÉLÉPORTEUR (simulation 52) : le meuble « Téléporteur » de la base se fait à l'établi avec le plan de l'Amiral fantôme
(« plantelep », Ciel des épaves) et 6 bois flottés. Posé sur le terrain, il ouvre du Seuil toutes les balises touchées d'une
région encore fermée, et non plus sa seule dernière (`Partie::teleporteur`, `Partie::joignable`, `refusDestination`) ; la
carte montre ces balises comme joignables. Rien d'autre ne change : on ne part toujours que d'une balise allumée ou du Seuil.

## MODE ADMIN (2.212)

Pour tester le monde sans le parcourir : la pause (onglet « Carte ») offre la ligne « Mode admin » aux seuls comptes
administrateurs (`OnlineService::isAdmin`, le rôle du profil que le serveur a rendu). Elle ouvre
`ui/screens/OutremondeAdmin.cpp` : chaque salle du monde, des deux fichiers, rangée dans des dossiers qui se plient
et se déplient (`ui/widgets/FolderList.h`, tous fermés à l'ouverture) — « Boss » d'abord (Aïeule-Racine, L'Écorcé,
L'Épervière, Le Déraciné, Haute-Voile, chacun avec sa salle), puis Le Seuil, les antres, les sanctuaires, les salles
cachées, chaque type du catalogue sous son nom, et les salles ordinaires. Clavier, manette et souris ; Échap ou B ferme.

* **Les données** : le générateur écrit dans chaque salle de son fichier un point d'arrivée (`rooms[].arrivee`, les
  pieds de Nova, deux tuiles et demie dans sa première porte de côté, sinon à côté d'un trou ; pas les recoins), et
  l'index du monde (`data/outremonde/monde.json`) la liste des salles de chaque fichier (`liste` : id, type sinon
  sorte, région, boss, et depuis la 2.216 la force de ses autres créatures) et le nom de chaque type (`types`,
  traduit). Les deux sont facultatifs : une entrée abîmée est laissée de côté, jamais l'index.
* **La force** (2.216) : une salle dont les créatures sont plus fortes qu'au Seuil (« force » d'`outremonde.py`, un
  quart de plus tous les 20 de profondeur, × 2 au plus) le dit sur sa ligne avant qu'on y aille : « créatures : PV et
  coups +50 %, attaques 25 % plus fréquentes » (PV et coups × la force, attaques (f + 1) / 2 fois plus souvent). Les
  boss ont leur propre force et ne sont pas comptés ; une salle à la force du Seuil n'affiche rien de plus. Depuis la
  2.220, la force montrée est celle que le site a réglée pour son palier (« Force selon la distance », plus bas).
* **Rejouer un boss** (2.220) : une ligne du dossier « Boss » donne `Commande::admin(rang, true)` (l'octet a à 1). Le
  monde garde aussi `Etat::rejouer` (clé « rejouer », effacée à l'arrivée avec « admin ») ; la scène, pour un compte
  administrateur, construit la visite avec `apply(niveau, sauvegarde, salle)` : dans cette salle, ses gardiens, leur
  zone de combat et ce que la salle réussie avait changé sont là comme avant le combat. La sauvegarde n'est pas
  touchée : le boss reste battu, sa récompense déjà prise ne revient pas, et une chute pendant le combat ramène à la
  dernière balise, boss parti (on le rechoisit dans la liste pour recommencer).
* **Force selon la distance** (2.220) : chaque créature ordinaire porte la force de son palier de 20 salles (1, 1,25
  … 2, `force_de`). Le site peut donner à chaque palier son propre pourcentage (Admin › Config › Force selon la
  distance, de 0 à 300 %, `GET /outremonde/forces`) ; le jeu le lit au retour au menu et le garde hors ligne
  (`<utilisateur>/online/outremonde_forces.json`), et `appliquerForces` le pose sur la visite suivante (une entrée, une
  chute), pas dans l'Antichambre. Les boss se règlent à part (« Boss et gardiens »).
* **Les attaques plus loin** (2.222, simulation 41) : une attaque porte le palier dès lequel une créature s'en sert
  (`outremondeDes`, 0 par défaut ; `Enemy::keepAttacks`) ; chaque créature des Racines qui attaque en gagne une plus
  forte à 40 ou 60 salles du Seuil (tools/contentgen/outremonde.py `racines_plus_loin` : la Volée d'aigrettes de l'akène,
  la Souche tremblante du souchard…). Le palier d'une créature vient de sa force (`force_de`), ou de « bande » quand le
  site l'a changée. Le site peut aussi régler chaque créature à part, palier par palier (Admin › Config › Créatures selon
  la distance, `GET /outremonde/creatures`) : ses PV (`forcePv`) et ses coups (`forceCoups`) séparément, et les attaques
  qu'elle garde (`attaques`) ; `appliquerForces` les pose comme la force, gardés hors ligne
  (`<utilisateur>/online/outremonde_creatures.json`).
  2.223 (simulation 42, coopération 25) : `attaques` peut nommer l'attaque d'une autre créature (`créature:attaque`) ;
  `keepAttacks` la copie sur celle-ci, tirée de son propre corps (`hasOrigin` effacé) et jouée avec ses animations
  (`telegraph` / `attack` quand elle n'a pas les noms de l'autre), puis ses coups s'y appliquent comme aux siennes.
  Une attaque ou une créature inconnue est ignorée (le serveur les refuse déjà).
* **L'ordre** : choisir une salle donne `Ordre::Admin` (`Commande::admin(rang)`, le rang dans la liste des fichiers mis
  bout à bout) par les entrées, comme le voyage. Le monde garde la marque (`Etat::admin`, clé « admin ») et relance la
  visite ; la scène place Nova au point d'arrivée **seulement si le compte est toujours administrateur** (une marque
  écrite à la main, un replay joué par un autre : la visite reprend où elle serait allée). Une salle de l'autre
  fichier : ce fichier s'ouvre (la couture), la marque gardée dans la sauvegarde pour l'arrivée.
* **Ce qui ne change pas** : rien d'autre de la partie (cœurs, sac, formes). Pas dans l'essai d'une salle.
* **Formes de Nova** (2.232) : le premier dossier n'a qu'une ligne, « Toutes les formes à l'essai » (son détail nomme
  les formes que le jeu sait jouer, `formesJouables`), puis « Arrêter l'essai des formes » une fois l'essai lancé. Elle
  donne `Commande::adminFormes(rang)` (l'octet a à 2, le rang de la salle où est Nova, 0xFFFF dans un recoin) par les
  entrées : le monde bascule `Etat::essaiFormes` (clé « essaiFormes », gardée tant que l'essai dure) et relance la
  visite dans cette salle. Au départ d'une visite, la scène donne alors à Nova, **pour un compte administrateur
  seulement**, ses formes et toutes les formes jouables, même celles d'une autre région (la roue des formes les
  offre) ; la sauvegarde garde les formes gagnées, et l'essai arrêté les lui rend seules. Pas dans l'essai d'une salle.
* **Commenter cette salle** (2.217) : le bouton à gauche de « Fermer » ouvre un champ (1 000 caractères) sur la salle où
  est Nova ; « Envoyer » le poste (`POST /outremonde/comments` : la salle, le texte, la version du jeu ; session du jeu,
  rôle admin vérifié par le serveur), Retour quitte l'écriture avant le mode. La ligne sous le titre dit la réponse
  (« Envoyé… », sinon « Pas envoyé : » et le message du serveur). Rien ne passe par la partie : ni entrée, ni replay.
  La suite est sur le site, Admin › Config › Commentaires des salles (docs/online/SITE.md).
* **Éditer cette salle** (2.228) : le bouton à gauche de « Commenter » ouvre l'éditeur de niveaux sur la salle où est
  Nova (`game/outremonde/Retouche.h`, `salleAEditer`) : ses objets (ceux dont le centre est dans la salle, la plus
  petite qui le tient, comme `Layout::roomAt`) et ses événements, modifiables ; autour, les murs et plateformes des
  salles voisines (une bande de `kMarge`) sur un calque verrouillé « Autour de la salle (non modifiable) » ; Nova au
  point d'arrivée de la salle. Ctrl+S, ou
  Fichier › « Envoyer la retouche », vérifie que tout est encore dans la salle (sinon les objets sortis sont choisis
  et nommés) puis l'envoie (`POST /outremonde/retouches` : la salle, ses objets, ses événements, la version ; session
  du jeu, rôle admin vérifié). Le serveur ne garde que ce qu'il a vérifié (la salle de son monde, chaque objet bien
  formé et dans la salle, chaque événement venant d'un de ses objets) dans D1 (`outremonde_retouches`, migration
  0405) et R2 (`outremonde/retouches/<n>.json`, plus l'index `outremonde/retouches.json`). Le site la montre aussitôt,
  sur la carte, avant / après (Admin › Config › Retouches des salles) : « en attente », « dans le monde » ou
  « remplacée ». En attente d'envoi, l'éditeur garde la retouche dans sa sauvegarde automatique ; quitter propose
  d'envoyer. Rien ne passe par la partie : ni entrée, ni replay.
  **Dans le monde** : `tools/release/pull_retouches.sh [salles…]` rapatrie la plus récente de chaque salle dans
  `tools/levelgen/retouches/<salle>.json` ; `tools/levelgen/outremonde.py` les remet à chaque régénération
  (`outremonde_retouches.py` : la salle vidée de ses objets et de leurs événements, ceux de la retouche à la place ;
  un objet gardé par sa place — fragment, cœur, tablette, balise, gardien… — garde son nom s'il est encore là, les
  autres prennent le nom de l'objet de même type et même place, sinon `rt_<salle>_<n>` ; la salle « réussie » ne
  garde que ce qui y est encore ; `metadata.outremonde.retouches` nomme chaque salle retouchée et son numéro). Un objet
  hors de sa salle, un nom déjà pris ailleurs : le générateur s'arrête sans rien écrire. Les liens d'autres salles vers
  un objet ôté sont seulement signalés. Puis le monde part sans installateur (`publish_outremonde.sh`, dont le
  manifeste porte aussi `retouches`) ou avec la version suivante ; le site passe la retouche « dans le monde ».
  Limites : une salle retouchée garde la retouche même si le générateur change plus tard sa façon de la remplir (on
  retire le fichier pour la rendre au générateur) ; « Essayer » joue la salle seule, hors de la partie.
* Tests : « mode admin 1 » (chaque salle listée a son arrivée, dans la salle, hors de tout solide ; les cinq boss ;
  les rangs ; la marque) et « mode admin 2 » (la ligne absente sans compte admin, l'ordre sans effet ; avec, la salle
  de L'Écorcé puis celle du Déraciné, dans l'autre fichier). « mode admin 3 » : le commentaire écrit puis envoyé (la salle de
  Nova, le texte, la version), Retour qui quitte d'abord l'écriture. « mode admin 4 » : l'essai des formes (l'ordre et sa
  marque, rien de donné sans compte admin, toutes les formes jouables avec, la sauvegarde inchangée, l'essai arrêté).

## RISQUES

### SUITE DONNÉE À LA RELECTURE (chaque point vérifié dans le code)
Corrigés : retour d'où l'on part ; une dernière balise par région fermée ; taille et place des signes ; soin gratuit au Seuil, assumé et écrit ; combat ordinaire ; épingles de formes, avec le nom des formes gagnées ; coût de « Reste à faire » ; critère de durée ; région sans antre ; `Save::newer` ; essais à grande échelle et molette ; départage de la route.
Là où le relecteur se trompe, en tout ou partie :
- « Le traducteur ne découpe jamais sur la virgule » : faux. `byParts` a une seconde boucle sur `kSeparators`, virgule comprise (engine/core/I18n.cpp:189 et 491-519) ; un portage Python du traducteur rend bien « Pause › Map: pins, plot a route, travel (The Hanging Roots) ». Sa correction (« · ») est pourtant la bonne : deux régions gagnées à la fois, « voyager (A, B) », seraient coupées dans la parenthèse. Adoptée pour cette raison.
- « Les recoins sont contenus dans la salle voisine » : faux dans le monde livré. Les six occupent chacun une case vide, collés au mur ; `roomAt` ne prévoit le recouvrement que par prudence. Le reste du défaut (cibles de 5 px de haut) est exact.
- « Phrase : cette partie vient d'une version plus récente » : fausse dans l'autre cas où `newer` est posé (fichier illisible tenu par un autre programme). Une phrase vraie dans les deux cas la remplace.
Trouvés en corrigeant, absents de la relecture : le saut aux flèches laissait une balise inatteignable dans 13 mondes sur 300 ; « repartir d'où l'on part » faisait tourner la route en rond dans une région fermée. Tous deux corrigés et essayés.

### CHOIX TENUS DE LA V1
Écran à part plutôt que la carte de l'onglet, que « grand monde » modifie ; un onglet par outil et un seul bouton ; pas de touche M / Vue (quatre appuis suffisent) ; tous les boss d'UN antre ouvrent la région ; `Suite::Retour` et `au_seuil` réemployés ; un voyage vaut deux passages.

### RISQUES
- Durée d'une relance dans un grand monde : NON MESURÉE, le risque principal. Le monde est refait en entier (fichier d'environ 63 Mo à 4 200 salles), comme à chaque chute. Trop lente, c'est la relance qu'il faut accélérer, pas un second mécanisme à écrire.
- Aujourd'hui le voyage arrive tard : 30 salles au moins, au fond de l'unique région. C'est la règle du joueur ; à lui de le dire après essai.
- Une région de 320 salles reste longue tant que son gardien vit : placer l'antre à une soixantaine de salles au plus de l'entrée (choix du générateur).
- `presBalise` et `roomAt` lisent tout le monde : à indexer avec « grand monde ».
- Une salle à combat sans `combat_zone` (« Le butin piégé ») n'est vue par aucun refus ; seule l'obligation d'être à une balise l'écarte.
- La Pierre de retour, elle, reste sans effet durable quand `Save::newer` est posé : défaut d'aujourd'hui, hors de ce lot.
- Les numéros de ligne bougeront après la fusion ; `seenPoint` doit garder son sens.

### NON VÉRIFIÉ
Aucune compilation, aucun essai du jeu ; tailles à l'écran calculées, pas mesurées ; anglais vérifié par un portage partiel du traducteur, à confirmer par `--i18n-audit` ; `kSimulationVersion` inchangé est une déduction, à confirmer par test_determinism ; la liste des liaisons a été essayée par le lecteur « monde », je ne l'ai pas refaite ; le lot « grand monde » n'a pas été lu.

### TRANCHÉ (23 décembre 2026, par le responsable du projet ; le joueur peut revenir dessus)
1. « La dernière balise touchée » devient « la dernière balise de chaque région encore fermée » : OUI. Plus généreux, et l'on ne saute toujours pas de balise en balise dans une région fermée.
2. Voyager vers Le Seuil soigne (sa balise est à trois pas) : GARDÉ. Rentrer à sa base soigne ; à dire au joueur et dans la note de version.
3. Une épingle ne nomme que les formes gagnées ; les autres restent « une autre forme » : OUI.
4. La dernière vie perdue n'efface pas les balises touchées : OUI.
5. La grande carte s'ouvre dès le début, sans aucun outil : OUI, c'est elle qui montre ce qui se gagne.
6. Le critère de 2 s pour une relance à 965 salles : RETENU comme repère, à mesurer avant d'écrire le code (lot 0).

## ANNEXE A : LES LIAISONS DU MONDE (lot 3)

Note du lecteur « monde » de l'atelier ; GEN = tools/levelgen/outremonde.py.

Une clé `liaisons`, à côté de `passages`, un objet par paire de salles, `a` à gauche ou au-dessus de `b` :

```json
{"a": "r-3_2", "b": "r-2_2", "x": 3472, "y": 1920, "pouvoir": "dash"}
{"a": "r3_0", "b": "recoin_288_34", "x": 10344, "y": 640, "forme": "mini"}
```

* `x`, `y` : px du monde, les pieds dans le passage (pour un recoin : devant). Porte : milieu du mur (`cx * CW * T + T`, `(cy + 1) * CH * T`). Trou : milieu de la
  trappe (`(hx + HOLE_W // 2) * T`, `cy * CH * T`). Recoin : son `mouth`.
* `pouvoir` / `forme` : seulement s'il en faut un.
* **Pas de champ `sens` aujourd'hui** : il serait vide partout. Le jour d'une vraie liaison à sens unique, ajouter `"sens": 1` (de `a` vers `b`) ;
  absent = deux sens. L'orientation (gauche/droite/haut/bas) se lit dans les deux rectangles.
* Ne pas écrire « secret » : `kind: cachee` le dit déjà.

Où : dans GEN, juste avant `meta = d["metadata"]` (1084), donc après toutes les livraisons et après `outremonde_formes.lay` (1055) :

```python
def liaisons():
    """Une par paire de salles reliées : a à gauche ou au-dessus de b, (x, y) les pieds dans le passage."""
    out = []
    for cy in range(GY):
        for cx in range(GX):
            if (cx, cy) in door_cut:
                out.append({"a": room_of[cx - 1, cy], "b": room_of[cx, cy], "x": cx * CW * T + T, "y": (cy + 1) * CH * T,
                            **({"pouvoir": "dash"} if door_cut[cx, cy] == "crystal" else {})})
            if (cx, cy) in hole_cut:
                out.append({"a": room_of[cx, cy - 1], "b": room_of[cx, cy], "x": (hole_cut[cx, cy][0] + HOLE_W // 2) * T, "y": cy * CH * T})
    salle = lambda x, y: min((r["rect"][2] * r["rect"][3], r["id"]) for r in meta_rooms
                             if r["rect"][0] <= x < r["rect"][0] + r["rect"][2] and r["rect"][1] <= y < r["rect"][1] + r["rect"][3])[1]
    for p in passages:
        if p["kind"] != "cage":  # un recoin : ce que seule une forme atteint
            (mx, my), (x, y, w, h) = p["mouth"], p["rect"]
            out.append({"a": salle(mx, my - 1), "b": salle(x + w / 2, y + h / 2), "x": mx, "y": my, "forme": p["forme"]})
    return out
```

MESURÉ : cette fonction, telle quelle, donne 66 liaisons (60 et les 6 recoins : r3_0, r-3_1, r-4_2, r5_2, r5_5, r3_6) et relie les 65 salles. Le fichier livré ne
nomme pas la salle hôte : ne pas y toucher.

**Rien ne casse** (MESURÉ : le reste du fichier est identique ligne pour ligne, 410 lignes ajoutées) :

* identifiants : aucun objet créé, aucun tirage, aucun `L._next` ; `outremonde_kept.txt` (476 noms, GEN:893-898, 1146-1162), `DELIVERED`
  (GEN:74), `LIVRES` et `--freeze` ne voient rien ;
* sauvegardes : elles ne nomment aucune liaison ; aucune version à monter ;
* `outremonde_essai.py` : l'essai 0 compare le monde refait au dépôt à l'octet (283-289) → livrer `outremonde.json` refait **dans le même commit**.
  Y ajouter une ligne dans `juger` (223-243) : les liaisons livrées, comptées depuis le Seuil, sont toujours là ;
* `outremonde_preuve.py`, `outremonde_temoin.py`, `tests/test_outremonde*.cpp` : ils lisent des clés nommées, une de plus ne les gêne pas.
  Le seul contrôle de clés interdites porte sur les SALLES (`test_outremonde.cpp:405-409`) : ne rien ajouter dans `rooms` ;
* traduction : `extract.py` ne ramasse que certaines clés (`DATA_KEYS`, `tools/i18n/extract.py:590-596`) ; `a`, `b`, `pouvoir`, `forme` n'en sont pas ;
* simulation : c'est une donnée d'affichage ; `kSimulationVersion` n'est pas concerné par la liste elle-même.

**Le test à écrire** a déjà son outil : `passagesOf(level)` (`test_outremonde.cpp:1010-1035`) lit les ouvertures dans les murs et rend
deux points par ouverture. Autant d'ouvertures que de liaisons (hors recoins), chacune au bord commun de `a` et `b` ; toute salle atteinte
depuis le Seuil ; un `power_gate` à cheval sur chaque liaison `pouvoir`, et sur aucune autre.

**Écarté : retrouver les liaisons dans le jeu à partir des murs.** Possible (l'outil de preuve le fait), mais coûteux à 4 200 salles,
et inutile quand le générateur les connaît.

**Le calcul.** Un parcours en largeur sur 4 205 salles prend 6 ms en Python (MESURÉ) : négligeable en C++ même refait à chaque
changement de salle. Avec un point en px par liaison, un plus court chemin en distance est possible aussi. Un saut de balise s'ajoute comme une arête entre
balises touchées.

## ANNEXE B : DEUX ESSAIS DE L'ATELIER (références, à refaire en C++ dans les tests)

La route qui tournait en rond dans une région fermée, et sa correction (une région écartée à chaque tour) :

```python
# La boucle : region fermee, balises A et B touchees, Nova revenue a A (depart egal : A devient la derniere). But : pres de B.
import heapq
P=1000
def route(adj,bal,region,last,start,goal,ouvertes=()):
    interdits=set()
    while True:
        h=[(0,start,None)];par={};
        while h:
            c,a,p=heapq.heappop(h)
            if a in par: continue
            par[a]=p
            if a==goal: break
            for b in adj.get(a,()): heapq.heappush(h,(c+P,b,a))
            if a in bal or a=='seuil': heapq.heappush(h,(c+P,'*',a))
            if a=='*':
                for b in ['seuil']+[x for x in bal if region[x] in ouvertes]: heapq.heappush(h,(c+P+1,b,a))
            if a=='seuil':
                for r,b in last.items():
                    if r not in ouvertes and r not in interdits: heapq.heappush(h,(c+2*P+1,b,a))
        if goal not in par: return None
        ch=[goal]
        while par[ch[-1]]: ch.append(par[ch[-1]])
        ch.reverse()
        parti=set();faux=None
        for i,x in enumerate(ch):
            if x=='*' and region.get(ch[i-1]) not in ouvertes and ch[i-1]!='seuil': parti.add(region[ch[i-1]])
            if x=='seuil' and i+1<len(ch) and ch[i+1]!='*' and ch[i+1] not in adj['seuil'] and region[ch[i+1]] in parti: faux=region[ch[i+1]]
        if not faux: return ch
        print('  faux chemin ecarte:',ch);interdits.add(faux)
n=14
adj={'seuil':['r0']};adj.update({f'r{i}':[f'r{j}' for j in (i-1,i+1) if 0<=j<n] for i in range(n)});adj['r0'].append('seuil')
reg={f'r{i}':'R' for i in range(n)};bal={'r2','r12'}
print(route(adj,bal,reg,{'R':'r12'},'r2','r12'))
print(route(adj,bal,reg,{'R':'r12'},'seuil','r12'))
```

Le saut aux flèches (`nxt` = `cibleSuivante` ; cône de 45° puis demi-plan, poids 1 pour l'écart de côté ; `un` dit si une cible reste hors d'atteinte ; `monde` fabrique une disposition à graine fixe) :

```python
import random,collections
import numpy as np
def nxt(P,cones,w):
    n=len(P);X=P[:,0][None,:]-P[:,0][:,None];Y=P[:,1][None,:]-P[:,1][:,None];out=[]
    for al,pe in ((X,abs(Y)),(-X,abs(Y)),(Y,abs(X)),(-Y,abs(X))):
        r=np.full(n,-1)
        for c in cones:
            ok=(al>0)&(pe<=al*c);C=np.where(ok,al+w*pe,np.inf);k=C.argmin(1);f=np.isfinite(C.min(1))&(r<0);r=np.where(f,k,r)
        out.append(r)
    return np.array(out).T
def un(N):
    n=len(N);tot=0;mx=0
    # fortement connexe <=> 0 atteint tout, et tout atteint 0
    def bfs(adj):
        D={0:0};q=collections.deque([0])
        while q:
            a=q.popleft()
            for b in adj[a]:
                if b not in D:D[b]=D[a]+1;q.append(b)
        return D
    f=[[b for b in r if b>=0] for r in N];g=[[] for _ in N]
    for a,r in enumerate(f):
        for b in r:g[b].append(a)
    return len(bfs(f))<n or len(bfs(g))<n
def monde(s,n,cote,rec):
    random.seed(s);cells=random.sample([(x,y) for x in range(cote) for y in range(cote)],n)
    p=[(x*1152+576,y*640+320) for x,y in cells]
    p+=[(x*1152+(136 if random.random()<.5 else 1016),y*640+592) for x,y in random.sample(cells,rec)]
    return np.array(p,float)
if __name__=="__main__":
  for nom,cones,w in (("cone45+plan w2",(1,1e9),2),("cone63+plan w2",(2,1e9),2),("plan w2",(1e9,),2),("plan w3",(1e9,),3),("plan w4",(1e9,),4),("plan w1.5",(1e9,),1.5)):
      print(nom,[ (n,rec,sum(un(nxt(monde(s,n,c,rec),cones,w)) for s in range(t)),t) for n,c,rec,t in ((12,12,0,300),(66,20,0,300),(66,20,10,150),(400,20,40,4))])
```

---

[← Retour à L'Outremonde](OUTREMONDE.md)
