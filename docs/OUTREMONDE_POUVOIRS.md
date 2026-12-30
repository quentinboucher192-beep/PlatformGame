[← Retour à L'Outremonde](OUTREMONDE.md)

# Conception finale : les pouvoirs de l'Outremonde

> **Construite** (règles, sauvegarde, onglet « Pouvoirs », cadre « porté », tests). Ce document est la conception d'origine ; ce qui a été bâti autrement est listé juste dessous.

**Tel que construit — écarts à la conception**
- **Fichiers** : l'onglet vit dans `ui/screens/OutremondePouvoirs.h/.cpp` (et non dans `OutremondeScreens.cpp`) et ses tests dans
  `tests/test_outremonde_pouvoirs.cpp` (règles) et `tests/test_outremonde_pouvoirs_ecrans.cpp` (écran), pour que le Bestiaire et le vif,
  construits en même temps, ne touchent pas les mêmes fichiers.
- **Dessin** : le cadre « porté » est une planche à lui, `assets/ui/outremonde_pouvoirs.png` (une rangée de 8 images), faite par
  `tools/assetgen/outremonde_pouvoirs.py` ; `outremonde_hud.png` n'est pas touchée (pas de `HudIcon::IconPorte`). Le cadre est dessiné
  dans `r.expanded(0.1 w)` : l'anneau tombe juste sur le bord de la case.
- **Sauvegarde** : `GameScene::outremondeSave` n'écrit `equipped` qu'une fois la visite démarrée (`Partie::demarree()`), pour qu'une
  écriture faite avant ne note jamais « rien de porté » ; une clé `equipped` qui n'est pas une liste est lue comme « jamais choisi ».
- **Onglet** : tant qu'un changement attend le sol, la ligne du bas le redit sous chaque case (`Partie::pouvoirsEnAttente()`) ; la
  touche « Équiper / Retirer » n'est annoncée que lorsque la grille a le focus (en arrivant par l'onglet, Entrée agit encore sur
  « Reprendre ») ; une tablette endormie dit seulement « Elle attend quelque part dans ce monde. » (l'Onde énergétique n'est pas dans
  un sanctuaire).
- **Retour d'une version plus ancienne** : un pouvoir trouvé dans une version qui ne connaît pas `equipped` revient retiré, même avec
  des emplacements libres ; un appui dans l'onglet l'équipe.
- **Règles, après relecture contradictoire** : un pouvoir retiré puis remis avant le sol n'attend rien (Nova porte déjà le choix, dans
  son ordre) ; la recharge d'un pouvoir retiré est gardée en secondes restantes et ne descend pas pendant que Nova est morte ou
  réapparaît ; à dos de monture, un pouvoir
  « actif » ne retient pas le changement ; un pouvoir donné par le monde lui-même (événement, essai qui le prête) est adopté comme
  trouvé et choisi pour la visite ; l'indice du mur ne parle pas quand le Dash est déjà choisi et attend le sol ; une clé `equipped`
  d'une version plus récente garde les pouvoirs que ce monde ne donne pas.
- **Suites (2.195.0)** : à dos de monture, un pouvoir retiré encore en usage est terminé par `Power::cancel` avant de partir (un bouclier
  ne reste pas sur Nova) ; la recharge d'un pouvoir retiré ne descend plus pendant un arrêt sur image (`GameWorld::frozenStep()`) ;
  `Partie` compare à chaque pas ce que Nova porte à ce qu'elle portait à la fin du pas précédent : ce que le monde DONNE (un pouvoir
  trouvé puis retiré compris) entre dans le choix, ce que le monde REPREND en sort, et n'est plus « trouvé » si seule la main du monde
  l'avait donné (un prêt) ; les touches se résolvent sur le monde TEL QUE CONSTRUIT (`GameScene::powerKeyLevel()` :
  toutes les tablettes, trouvées ou non, dans l'ordre du monde, sans pouvoirs de départ — ceux du niveau joué sont le choix du joueur,
  et ses tablettes seulement celles qui restent à trouver), puis ordre de découverte : une touche ne dépend ni de ce que Nova porte
  ni de ce qu'elle a déjà trouvé, et « Touches de ce niveau » reçoit ce même niveau, donc dit ce que le jeu fait ; à l'écriture, un
  pouvoir d'une version plus récente garde dans `equipped` la place qu'il y avait. Limites connues : un pouvoir donné par le monde
  lui-même ne vaut que pour la visite — il n'est pas écrit dans `powers`, et le chargement suivant (une chute comprise) l'oublie ; la
  fin d'un prêt n'est vue que tant que Nova PORTE le pouvoir (un prêt rangé dans l'onglet puis repris par le monde reste dans
  `trouves` et `pretes_` ; un pouvoir redonné pendant un retrait en attente est ignoré). Rien de cela n'est atteignable aujourd'hui
  (aucun `givePower` dans le monde, rien ne reprend un pouvoir) : la première règle qui reprendra un pouvoir devra appeler une
  fonction explicite de `Partie`.
- **Tablettes du monde** : trois aujourd'hui (Onde énergétique, Dash, Triple saut), plus deux comme à l'écriture de la conception.


## Le plan des tablettes du monde (pour le monde agrandi, 2.199.0 puis région par région)

Les données, lues par le générateur : `tools/levelgen/outremonde_tablettes.py` (`REGIONS`, `TABLETTES`, `BANDES`) ; ses preuves :
`python3 tools/levelgen/outremonde_tablettes.py --check`, rejoué par `tests/test_outremonde_pouvoirs.cpp`. Ce plan ne pose aucune salle.

**Les 19 pouvoirs du jeu** (`data/powers`), chacun placé une fois. Profondeur : la part du chemin de l'entrée de la région à l'antre
de son gardien — début (premier tiers), milieu, fond (dernier tiers). « Chemin obligé » : nul ne peut la manquer.

| Région (pour entrer) | Pouvoir | Profondeur | Pourquoi là | La leçon qui suit (« L'épreuve du pouvoir ») |
|---|---|---|---|---|
| Les Racines suspendues (rien) | **Onde énergétique** (`wave`) | début, chemin obligé, avant le gardien — **livrée** (`r2_1`) | La première attaque, dès la troisième salle : Nova ne traverse jamais une région les mains nues. | Toucher de loin : un récepteur derrière une grille, puis un ennemi sur une corniche, puis deux alignés. |
| Les Racines suspendues (rien) | **Dash** (`dash`) | milieu, chemin obligé — **livrée** (`r3_4`) | Le premier verrou de la région : les murs de cristal ouvrent ses branches. | Foncer dans un pan de cristal : au sol, en l'air, au plafond. *(tracé écrit)* |
| Les Racines suspendues (rien) | **Triple saut** (`triple_jump`) | milieu — **livrée** (`r-2_3`) | Derrière un mur de cristal : les corniches hautes, donc les cœurs et les reliques. | Trois sauts comptés : une colonne, puis un vide large, puis les deux à la suite. |
| Les Racines suspendues (rien) | **Tir chargé** (`charge_shot`) | fond, gardé par L'Épervière (champion) — **livrée** en 2.211 (`r-4_48`) | Une seconde attaque sans touche nouvelle (maintenir Attaque) : la récompense de L'Épervière. | Charger puis relâcher : percer trois cibles alignées, puis charger pendant un saut. |
| Les Racines suspendues (rien) | **Bouclier** (`shield`) | fond, gardé par Le Déraciné (champion) — **livrée** en 2.211 (`r0_47`) | Tenir sous les salves, renvoyer les tirs : la récompense du Déraciné. | Lever la bulle au bon moment : un tir renvoyé sur son tireur, puis un rideau traversé. |
| Les Conduits (Frappe sismique, par la Forge noyée) | **Ruée aérienne** (`air_dash`) | début | La suite du Dash, là où les courants d'air portent : un Dash de plus avant le sol. | Deux Dash sans toucher terre : d'un courant à l'autre au-dessus du vide. |
| Les Conduits (Frappe sismique, par la Forge noyée) | **Lame boomerang** (`boomerang`) | fond, avant le gardien | Dans les tuyaux, une lame qui revient frappe ce qui est derrière un coude. | Toucher à l'aller et au retour : deux cibles dos à dos, puis une cible derrière un angle. |
| Les Sables creux (rien) | **Aimant** (`magnet`) | début | Les salles ensevelies sèment leurs éclats dans le sable : l'Aimant les ramène. | Passer près sans s'arrêter : une traînée d'éclats au-dessus d'un sable mouvant. |
| Les Sables creux (rien) | **Frappe sismique** (`ground_pound`) | fond, chemin obligé, avant le gardien | Ouvre la Forge noyée (sols fissurés) et écrase ce qui s'enterre : sur le chemin obligé. | Plonger sur un sol fissuré : une dalle, puis deux empilées, puis un ennemi sous Nova. |
| La Forge noyée (pouvoir : Frappe sismique) | **Nova de givre** (`frost_nova`) | milieu, avant le gardien | Geler dans la fonderie : un ennemi gelé devient une marche au-dessus de la lave. | Geler puis monter : un ennemi figé sert de plateforme, puis deux en escalier. |
| Les Lacs du dessous (forme Géante) | **Ralenti temporel** (`time_slow`) | fond, chemin obligé, avant le gardien | Ouvre la Cité des engrenages (portes à chrono) : sur le chemin obligé, avant le Léviathan. | Ralentir pour passer : entre deux tirs, puis sous une herse qui retombe. |
| La Cité des engrenages (pouvoir : Ralenti temporel) | **Boomerang chargé** (`boomerang_charge`) | milieu, avant le gardien | La mesure de la Cité : charger, relâcher au temps juste. | Tenir puis lâcher : la lame chargée tourne sur la première cible ; la garder sur un rouage. |
| Les Jardins à l'envers (forme Ressort) | **Impulsion** (`impulse`) | début, avant le gardien | Tête en bas, la propulsion verticale devient un plongeon : elle ouvre les jardins. | Monter d'un coup : briser une roche fissurée au-dessus, repousser un ennemi du bord. |
| Les Jardins à l'envers (forme Ressort) | **Planeur** (`glide`) | fond, chemin obligé | Ouvre l'Archipel des lunes (grands sauts) : sur le chemin obligé, sous la pluie qui monte. | Tenir Saut en chute : un vide trop large pour trois sauts, puis un couloir de vent. |
| Les Galeries de poussière (objet : Lanterne) | **Leurre holographique** (`decoy`) | milieu, avant le gardien | Dans le noir, ce qui chasse Nova suit sa copie lumineuse. | Poser le leurre, passer derrière : un guetteur détourné, puis deux tirs croisés. |
| L'Archipel des lunes (pouvoir : Planeur) | **Grappin** (`grapple`) | début | D'une lune à l'autre : les ancres remplacent le sol. | Viser une ancre : une, puis deux à la suite sans toucher terre. |
| L'Archipel des lunes (pouvoir : Planeur) | **Bombe plasma** (`plasma_bomb`) | fond, avant le gardien | Une bombe qui rebondit fait le tour d'une petite lune. | Lancer pour le rebond : une roche fissurée derrière un angle, puis une cible de l'autre côté. |
| Le Ciel des épaves (forme Hélicoptère) | **Balise de rappel** (`recall`) | milieu | Dans les hauteurs, poser une balise avant un saut dont on peut tomber. | Poser, tenter, revenir : un interrupteur loin au-dessus du vide, retour avant que la porte se ferme. |
| Les Cavernes de cristal (forme Ombre) | **Téléportation courte** (`teleport`) | début | Les barrières de plasma et les lasers des prismes : passer au travers. | Traverser une barrière : une, puis une barrière entre deux lasers qui battent. |

Le Seuil et le Cœur n'ont pas de tablette : le Seuil est la base, et tout est trouvé quand le Cœur s'ouvre.

**Ce que le plan garantit** (`--check`) :
- **Les portes.** La Forge noyée demande la Frappe sismique : sa tablette est au fond des Sables creux, sur le chemin obligé. La Cité
  des engrenages demande le Ralenti temporel : au fond des Lacs du dessous. L'Archipel des lunes demande le Planeur : au fond des
  Jardins à l'envers. Ordre d'ouverture calculé : Le Seuil → Les Racines suspendues → La Mer de nuages → Les Sables creux → Les Conduits → La Forge noyée → Les Lacs du dessous → La Cité des engrenages → Les Jardins à l'envers → Les Galeries de poussière → L'Archipel des lunes → Le Ciel des épaves → Les Cavernes de cristal → Le Cœur de l'Outremonde. (La Lanterne des Galeries de
  poussière est un objet : hors de ce plan, le générateur la pose.)
- **Un pouvoir de combat neuf avant chaque gardien**, la toute première tablette étant une attaque. Exceptions déclarées
  (`SANS_COMBAT_NEUF`) : la Mer de nuages (sans tablette ; son gardien, Le Berger des lunes, donne l'Hélicoptère depuis la 2.237), le Ciel des épaves et les Cavernes de cristal. Le jeu a onze pouvoirs de combat (huit d'attaque, plus Bouclier,
  Ralenti temporel et Leurre) pour onze gardiens hors Cœur ; en donner trois aux Racines — la plainte du joueur porte sur le premier
  gardien — en laisse huit pour dix.
  Ce qui compense là-bas, sans rien déplacer pour le masquer : au Ciel des épaves, Nova arrive avec la forme Hélicoptère
  toute neuve (qui n'attaque pas : le combat se fait à pied, avec les dix pouvoirs de combat déjà trouvés) et la Balise de rappel ;
  aux Cavernes de cristal, avec la forme Ombre et la Téléportation courte ; dans les deux, ses compagnons et leurs rôles. Aucun
  pouvoir de COMBAT neuf, donc : c'est une limite du plan, pas une ruse.
- **Les dépendances et les branches.** La Ruée aérienne (« avec le Dash ») n'est jamais trouvée avant le Dash (`DEPEND`). Une
  tablette qui ouvre une région est au milieu ou au fond d'une région que tout joueur traverse, jamais dans une branche : les
  Galeries de poussière, l'Archipel des lunes et le Ciel des épaves sont les trois branches (`FACULTATIVES`, recalculées : les régions dont le Cœur ne
  dépend pas). Depuis que le Berger des lunes garde la Mer de nuages et donne l'Hélicoptère (2.237), l'Archipel a son gardien à lui,
  **La Fileuse d'orbites**, qui laisse le plan de la Lunette des marées : le Ciel des épaves ne passe plus par l'Archipel. Le Cœur ne donne rien, n'a pas de tablette et ne demande aucun pouvoir : les huit formes et la clé, chacune donnée
  par un gardien, une fois.
- **Les trois tablettes livrées** restent dans leurs salles d'aujourd'hui (`r2_1`, `r3_4`, `r-2_3`), lues dans `outremonde.json`.

**Les Racines à ~240 salles : deux tablettes de plus**, donc cinq — une toutes les ~48 salles (**décidé par le joueur** le
23 décembre 2026 : « 5 tablettes » ; quatre ou trois n'auraient changé que le dictionnaire `TABLETTES`, le `--check` les accepte). Le **Tir chargé** au milieu (une
seconde attaque, sans touche nouvelle : on maintient Attaque) et le **Bouclier** au fond, dernière halte avant l'Aïeule-Racine.

**Le rythme, dit honnêtement** : 19 pouvoirs pour ~4 200 salles font une tablette toutes les ~220 salles. « Pas 150 salles sans rien de
neuf » ne tient donc pas par les seuls pouvoirs : il faut compter les huit formes, les objets et les plans que le générateur pose
entre deux tablettes. Régions à une seule tablette (~400 salles) : la Forge, les Lacs, la Cité, les Galeries, le Ciel, le Cristal.

### Les leçons (« L'épreuve du pouvoir »)

Le type `epreuve_du_pouvoir` (`tools/levelgen/outremonde_salles.py`) a cinq variantes, qui sont cinq **styles** de leçon : 1 la leçon,
2 sans toucher terre, 3 le détournement, 4 le geste retenu, 5 un seul par saut. Un **tracé** est un couple (pouvoir, style),
écrit dans une fonction `_lecon_<pouvoir>_<style>(K, R)` et inscrit par `@lecon(pouvoir, style)`. Livrés : les styles 1, 2, 3 du Dash.

**L'aiguillage** (une ligne en tête du type) : le pouvoir enseigné est `K.lecon(R)` ; sans `K.lecon`, ou s'il rend `None`, le type
fait ce qu'il a toujours fait (le Dash, derrière un mur de cristal) — le monde livré se réécrit à l'octet, `outremonde_essai.py`
« 0 échec ». Un tracé n'est tiré que s'il est dans **`TRACES_PROUVES`** ; un (pouvoir, style) sans tracé prouvé rend
`K.Impossible("pas de tracé pour ce pouvoir")` et le tirage passe à autre chose.

**`K.lecon(R)`, à fournir par `outremonde.py`** (la session qui agrandit le monde), d'après `outremonde_tablettes.py` :
1. il rend l'identifiant d'un pouvoir, ou `None` ;
2. c'est le pouvoir de la tablette la plus proche **en amont** de R sur le chemin depuis le Seuil (dans l'arbre des salles),
   dans la même région ; à égalité, la plus récente dans l'ordre de `TABLETTES[région]` ;
3. garantie : Nova a FORCÉMENT ce pouvoir en entrant — la salle de la tablette est un ancêtre de R (tout chemin y passe) ;
4. `None` au Seuil, sans tablette en amont dans la région, à plus de 6 passages de la tablette, ou si une leçon de ce pouvoir et de
   ce style est déjà posée ;
5. absent ou `None`, rien ne change : c'est la règle d'aujourd'hui (Dash par `K.zone`).

**Les tracés écrits** (les quatre des Racines agrandies, style 1) :

| Tracé | La salle | Preuve | Tiré ? |
|---|---|---|---|
| Triple saut, 1 | Galerie 25 × 17. Trois murs sans prise pris chacun depuis le sol (un linteau entre deux empêche de partir du sommet d'avant) : 5 tuiles (deux sauts), 8 (trois sauts), 12 (trois sauts et le Dash vers le haut). Demande un mur de cristal devant la salle (le Dash). | Solveur : 16 courses sur 16. Contre-épreuve : le deuxième mur n'est pas trouvé sans pouvoir, le dernier ni avec le Dash seul ni avec le Triple saut seul (60 s chacun ; « pas trouvé » ne prouve pas l'impossible). Limite : le Dash seul passe le deuxième mur. | oui |
| Bouclier, 1 | Galerie 33 × 8. Trois rideaux de plasma de 2, 3 et 5 tuiles. Levé devant le premier, le Bouclier (2,2 s) tient pour les trois ; tombé entre deux, on l'attend (5 s). | Le jeu : `outremonde lecons`, la marche Bouclier levé prend le trésor sans un dégât ; la même marche sans lui n'avance pas et se brûle. Solveur : accès, passages, trésor rideaux ôtés ; l'accès dit le trésor « HORS D'ATTEINTE » sans le Bouclier et « atteint » avec. | **non** : elle attend que la tablette du Bouclier soit dans le monde ; ajouter alors `("shield", 1)` à `TRACES_PROUVES` après une preuve « tout » verte. |
| Onde, 1 | Galerie 33 × 8. Une barrière d'énergie au sol, une en fenêtre (on tire en sautant), un récepteur qui ouvre la porte du fond. | Le jeu : même test, 552 pas, trésor pris ; sans tirer, rien ne s'ouvre. Solveur : 8 preuves sur 8. | oui |
| Tir chargé, 1 | Galerie 32 × 8. Un socle de 4 tuiles met le tir à la hauteur d'une meurtrière d'une tuile ; le récepteur est au fond d'un conduit fermé, 25 tuiles plus loin ; la porte est sous la meurtrière, le trésor sous le conduit. Ce qui distingue vraiment les deux tirs dans le code : la portée (Onde 300 px, Tir chargé 420 px) et le nombre d'ennemis traversés (1 et 3) ; la leçon prend la portée. | Le jeu : pleine charge du socle (et de son bord arrière) → porte ouverte, trésor pris ; charge de 0,5 s → rien ; l'Onde du même endroit → rien. Non joué : l'Onde tirée en l'air contre la meurtrière (21,8 tuiles à franchir pour 20,4 de portée, par le calcul seulement). | **non** : le contrôle d'accès de `outremonde_preuve.py` veut un récepteur atteint à pied et dit le trésor « HORS D'ATTEINTE ». À décider par qui tient cet outil : compter un récepteur touché quand un lieu d'où on le voit, à portée, est atteint. |

**Triple saut, style 5 (un seul par saut) : pas abouti.** Essayé dans l'arbre d'essai, pas dans le dépôt : une seule envolée
au-dessus de l'acide, deux cascades d'acide basses puis un rebord haut et loin. Le solveur trouve l'envolée à 14 tuiles × 6 de
haut, mais il la trouve aussi avec le Dash seul (la leçon n'y demande donc pas le Triple saut) ; à 16 × 6 et au-delà il ne trouve
plus rien en une minute, même avec tout. Il reste à régler la distance. Les variantes 4 et 5 restent donc éteintes.

**Sûreté.** Une leçon ne ferme jamais le chemin : sa galerie est une boîte fermée posée sur le sol, dans la place libre de la
salle (`R.free`, `R.take`), et la preuve vérifie pour chaque salle bâtie que « les passages se rejoignent sans rien ouvrir »
(vrai pour les quatre). Le tirage, lui, ne réserve pas ce type aux salles qui ne sont pas un passage obligé : la garantie tient
à la construction et à ce contrôle, pas au choix de la salle.

**Bâtir une leçon pour l'essayer** : `python3 tools/levelgen/outremonde_lecons_essai.py <pouvoir> <style> <niveau.json>` (copie du
générateur hors dépôt, douze salles de plus, `OM_FORCE` et `OM_LECON`) ; `--liste` dit les tracés et ceux qui sont tirés.

**Les seize leçons qui restent** (`--check` : « 16 leçons à écrire »), dans l'ordre où le monde s'ouvre. Le geste vient de
`data/powers` ; « à lire » : je n'ai pas lu dans le code ce que le monde garantit pour ce pouvoir.

| Pouvoir | Le geste | Plan de salle (tuiles) | Preuve |
|---|---|---|---|
| Tir chargé | maintenir Attaque 0,85 s, relâcher | écrit (ci-dessus) | test du jeu fait ; reste l'accès de la preuve |
| Bouclier | lever le Bouclier devant le rideau, traverser | écrit (ci-dessus) | test du jeu fait ; reste la preuve avec sa tablette dans le monde |
| Ruée aérienne | un Dash de plus en l'air (passif) | trou d'acide de 24 à 26 tuiles : plus que saut, double saut et un Dash (plus de 20), moins qu'avec deux | solveur, s'il joue le second Dash (à lire) ; sinon test du jeu |
| Lame boomerang | lancer, la lame revient | récepteur derrière un coude où le tir droit ne va pas, ou éclats au-dessus de l'acide que la lame rapporte | test du jeu (le récepteur accepte `boomerang` : lu) |
| Aimant | passif : les éclats proches viennent | couloir bordé d'éclats derrière une vitre d'une tuile ; rayon à lire | test du jeu : éclats pris sans y toucher |
| Frappe sismique | en l'air, Bas + Attaque | trois sols fissurés (`power_gate` `ground_pound`) l'un sous l'autre, 4 tuiles entre deux | test du jeu ; le mur de pouvoir casse sur `ground_pound` (lu) |
| Nova de givre | geler un ennemi proche : il devient une plateforme | rebord à 5 tuiles, un ennemi lent dessous ; gelé, il sert de marche | test du jeu ; durée du gel à lire |
| Ralenti temporel | ralentir ennemis et tirs | couloir de tourelles croisées, impassable sans dégât à vitesse normale | test du jeu : traversée sans dégât ralentie, avec dégâts sinon |
| Boomerang chargé | maintenir, relâcher : la lame tourne sur le premier ennemi | un ennemi solide garde un levier ; la lame chargée le défait de loin | test du jeu (ceux de `test_boomerang_charge.cpp` donnent le geste) |
| Impulsion | propulsion verticale, une par saut | roche fissurée au plafond (`power_gate` `impulse`), puis un rebord à 9 tuiles | solveur s'il joue l'Impulsion (à lire) ; le mur casse sur `impulse` (lu) |
| Planeur | tenir Saut en chute | trois courants ascendants (`updraft`) au-dessus de l'acide, 12 tuiles entre deux | solveur ou test du jeu ; portée du plané à mesurer |
| Leurre holographique | poser une copie que les ennemis visent | une tourelle garde un couloir ; le leurre posé d'un côté, on passe de l'autre | test du jeu ; ce que visent les tourelles à lire |
| Grappin | Interagir près d'une ancre | trois ancres (`grapple_point`) au-dessus de l'acide ; c'est aussi le style 4, lâcher plus tôt | test du jeu ; portée de l'ancre à lire |
| Bombe plasma | lancer une bombe qui rebondit | roche fissurée derrière une marche que seule la bombe, en rebondissant, atteint | test du jeu ; la description dit qu'elle brise la roche comme l'Impulsion (à lire dans le code) |
| Balise de rappel | poser, puis revenir dans les 5 s | un levier ouvre une porte 4 s, loin d'elle : poser la balise à la porte, tirer le levier, revenir | test du jeu |
| Téléportation courte | se téléporter dans la direction visée | trois barrières de phase (`power_gate` `teleport`) : au sol, en l'air, vers le haut | test du jeu ; la barrière porte `ColliderTag::Phase` (lu) |

**Le jeu tel qu'il est, vérifié** (tests `outremonde pouvoirs`) :
- **L'onglet « Pouvoirs »** tient 8, 12 et 19 tablettes à 960×540, en français et en anglais : une rangée de dix cases, puis une
  seconde ; chaque case lue, aucun texte sur un autre ni hors de l'onglet. Le total « trouvés / tablettes de ce monde » suit le monde
  (5/8, 9/12, 16/19 dans le test) et les tablettes pas encore trouvées sont des « tablettes endormies » en fin de grille. Au-delà de
  vingt tablettes il faudrait une troisième rangée : la grille la dessine (les cases rapetissent), mais ce n'est pas mesuré.
- **Il n'y a pas de roue des pouvoirs** : le choix se fait dans cette grille (clavier, manette, souris, déjà testés) ; la roue du jeu
  est celle des formes.
- **Les touches**, mesurées par le test « nineteen tablets in the world » : sur les 19 pouvoirs, **12 se déclenchent par une touche à
  eux** (les 7 autres sont passifs ou se font avec Saut, Attaque, Interagir). Au clavier, les 12 ont chacun leur touche, sans
  aucun partage (trente touches de repli, `kKeyFallback` : il en reste). À la manette, il y a dix entrées libres (`kPadFallback`) :
  avec 12 pouvoirs à touche, chacun garde un bouton mais **quatre boutons sont demandés par deux pouvoirs** : Lame boomerang et Bouclier, Leurre et
  Téléportation, Nova de givre et Impulsion, Balise de rappel et Ralenti temporel. Portés ENSEMBLE, ils ne se gênent pas : le jeu
  donne au second un bouton libre (`applyPowerSlotKeys`, prouvé par `tests/test_level_power_keys.cpp`). La limite réelle : à la
  manette, le bouton d'un de ces pouvoirs peut donc changer selon ce que Nova porte avec lui et dans quel ordre ; l'écran « Touches
  de ce niveau » le dit et montre le bouton en cours. Rien à changer pour 19 tablettes.

## La conception d'origine (2.192.0)

Arbre 2.192.0 lu tel quel (modifications non commises comprises) ; rien compilé, lancé ni vu à l'écran. Se repérer par NOM : les lignes
bougent. Le code « existant » cité a été relu ; les extraits neufs sont à compiler par les lots.

**Quatre idées portent tout.**
1. **Un ensemble, pas des emplacements.** Chaque pouvoir garde SA touche où qu'il soit (`PowerKeys.h`) : le joueur dit seulement « je le porte /
   je ne le porte plus ». Échanger = deux appuis.
2. **L'ordre change le CHOIX ; le monde s'y accorde au premier instant sûr** (pieds au sol, aucun pouvoir retiré en cours d'usage). Le choix est
   accepté à tout moment ; sauts infinis, bouclier éternel et Dash coupé dans un mur sont impossibles, sans appeler `Power::cancel`.
3. **La recharge est gardée** quand un pouvoir est retiré puis remis.
4. **Aucun fichier nouveau** : un ordre, un champ de sauvegarde, une fonction d'écran, une rangée dans une planche existante.

## 0. Le jugement

| Critère (sur 10) | sobre | plaisir |
|---|---|---|
| Promesse tenue (« à tout moment ») | 9 | 7 : en combat de gardien, « plus tard » |
| Justesse technique | 8 | 7 |
| Taille du travail (10 = petit) | 9 | 5 : 6 lots, une planche neuve, un paramètre au guide des pouvoirs |
| Risque pour l'existant (10 = aucun) | 9 | 6 : la pause s'ouvre seule, les quatre pouvoirs sont refaits d'un coup |
| Plaisir du joueur | 7 | 9 |
| **Moyenne** | **8,4** | **6,8** |

**Gagnante : la sobre.** Les fonctions et champs existants dont dépendent les deux propositions ont été retrouvés : `outremonde::apply`, `Save::extra`, `Partie::ordre`,
`Partie::apresPas`, `Player::offerPower` / `removePower` / `grantPower` / `powerSlots`, `Power::active` / `onLand`, `GameScene::outremondePrepare`,
`powerKeyExtra_`, `Glyphs::drawPowerUse`, `PauseMenu::stop` / `choiceStep` / `chips`, `outremonde::icone`. Ordre 48 libre. Les 19 rangées de
`power_unlock.png` suivent bien `PowerDefinition::icon`. En revanche le « ??? » de la plaisir n'est pas « déjà traduit » : la clé manque.

**Défauts de la sobre corrigés ici**
- `Partie::dire` appelle `GameWorld::hint`, qui **ajoute** un message par texte différent : huit changements en pause auraient laissé huit messages à la
  reprise. Les réponses de l'onglet passent maintenant par `noter` (texte pour l'onglet, rien dans le monde).
- Tablette touchée pendant qu'un changement attend le sol : le pouvoir pouvait être donné, puis repris, en annonçant « places prises ». Dans l'Outremonde,
  la tablette suit désormais le choix (`trouver`), pas ce que Nova porte à cet instant.
- `powerSlots()` à 0 veut dire « sans limite » : le test de place le respecte.
- Les touches en haut de l'écran restaient celles d'avant tant que la pause était ouverte : `syncPowerKeys()` après l'ordre.

**Greffes de la plaisir** (aucun lot de plus) : les tablettes pas encore trouvées, éteintes, avec un vrai total ; l'annonce « Tes pouvoirs sont prêts. » quand un
changement attendait. Refusés : § 10.

---

## 1. Ce que voit et fait le joueur

1. **Il trouve un pouvoir** dans un sanctuaire : la fête d'aujourd'hui. S'il en porte moins de quatre, le pouvoir s'équipe tout seul.
2. **Le cinquième** : même fête ; le pouvoir est à lui pour toujours, la tablette disparaît. Plus de fenêtre « Lequel remplacer ? » dans ce monde. Sous-titre :
   « Tous tes emplacements sont pris : équipe-le depuis la pause, onglet « Pouvoirs ». »
3. **Il ouvre la pause, onglet « Pouvoirs »** (après « Sac ») : les pouvoirs trouvés, animés, dans l'ordre où il les a trouvés ; ceux qu'il porte ont un cadre
   doré animé. Après eux, les tablettes du monde encore endormies, sombres et fixes. Rien ne change de place quand il choisit.
4. **Il choisit** : un appui sur un pouvoir porté le retire, un appui sur un autre l'équipe.

| | Clavier | Manette | Souris |
|---|---|---|---|
| Aller à l'onglet | Q / E | LB / RB | clic sur l'onglet |
| Lire un pouvoir | flèches | croix ou stick | survol |
| Équiper / retirer | Entrée | A | clic |
| Reprendre | Échap | B | « Reprendre » |

5. **Quatre sont déjà portés** : la ligne du bas l'annonce *avant* l'appui (« … retire d'abord un pouvoir. ») ; appuyer quand même ne change rien, son de refus.
6. **Au sol**, c'est fait tout de suite, pause ouverte. **En l'air, dans l'eau, sur une échelle, ou si le pouvoir retiré sert en ce moment**, le cadre change aussitôt
   et la ligne dit « Ce sera fait dès que possible : pieds au sol, aucun pouvoir en cours. » Nova se pose : « Tes pouvoirs sont prêts. » Un pouvoir qui sert encore
   finit d'abord : au plus long, une balise de rappel (5 s), un leurre (3 s), un bouclier (2,2 s).
7. **Devant un mur de cristal avec un Dash trouvé mais pas porté**, le coup d'épée dit : « Tu as le pouvoir qu'il faut : équipe-le depuis la pause, onglet
   « Pouvoirs ». » au lieu de « un Dash pourrait le briser ».
8. Vie perdue, « Recommencer », pierre de retour, retour à la carte, jeu fermé : le choix est gardé.

**Le garde-fou « pas de changement pendant un combat de gardien » est infirmé** (raison : § 9, décision 1).

## 2. L'écran

Onglets : « Partie », « Carte », « Sac », **« Pouvoirs »**, (« Bestiaire » s'il est livré), « Réglages ». La carte garde le rang 1 (`Spec::mapTab`), le Sac le
rang 2 (un test l'attend).

Place d'après `pauseMenuLayout`, calculée à la main : 996 x 591 unités en 1920x1080, environ 648 x 420 au plus serré.

```
 [* 4/4 pouvoirs équipés]  [v 6/8 pouvoirs trouvés]                    pastilles : menu.chips
 +====+ +====+ +----+ +====+ +====+ +----+ [::::] [::::]               grille : 10 colonnes
 |Dash| |Tri.| |Grap| |Imp.| |Plan| |Frap|                             === porté  --- trouvé  ::: endormie
 +====+ +====+ +----+ +====+ +====+ +----+
 Grappin                                              [ F / X ]        nom .......... sa touche ou son geste
 Près d'un point d'ancrage, Interagir lance une ligne d'énergie...     description : 3 lignes au plus
 Sans énergie  ·  Portée 170 px  ·  ...                                powerStatsLine
 [Entrée] Équiper                                                      l'action, ou la dernière réponse
```
(Exemple futur : aujourd'hui « 2/2 », deux cases.)

Tout est mesuré, puis placé du haut vers le bas ; le bas est réservé AVANT de fixer la taille des cases (méthode de `drawOutremondeSac`).

| Zone | Contenu | Pourquoi rien ne se recouvre, en français et en anglais |
|---|---|---|
| Pastilles | portés / emplacements ; trouvés / tablettes de ce monde | `PauseMenu::chips` mesure et passe à la ligne |
| Grille | trouvés, puis endormies ; **aucun texte dedans** | `cell = min(84 u, (area.w - 9 cg) / 10, (area.h - below - (rows - 1) cg) / rows)`, `cg = 6 u`. Sous 18 u, l'onglet ne dessine pas la grille ni la fiche (règle du sac) |
| Nom + touche | nom à gauche, `Glyphs::drawPowerUse(…, game.powerKeys(), …)` à droite | la touche d'abord (`draw = false`), sa hauteur réduite si elle dépasse la moitié de la largeur ; le nom reçoit le reste moins 16 u, par `ligne()` (`fitFont` puis `elide`). Hauteur = max(ligne du nom, 1,4 x hauteur de la touche) |
| Description | `def.description` (163 caractères au plus en français) | `labelWrapped` si `measureWrapped` tient en 3 lignes, sinon une ligne par `ligne()` |
| Chiffres | `powerStatsLine(def, 5)` | `ligne()` |
| Action ou réponse | une seule des deux | réponse : `ligne()`. Action : `Glyphs::drawAction(MenuConfirm)`, dont la largeur est retirée de la place de `ligne()` |

- `below` = 8 u + nom + 3 lignes + chiffres + action, chacune par `lineHeight` à la police `readable()` (11,5 pixels écran au moins). Au plus serré, à la main :
  environ 220 u en bas, 75 de pastilles, il reste deux rangées de 59 u.
- **Rien ne défile** : 19 pouvoirs au plus dans le jeu, donc 2 rangées.
- Trois états lisibles sans la couleur : porté = cadre + mouvement ; trouvé = mouvement sans cadre ; endormie = fixe et sombre. Case choisie : contour cyan (`kCyan`).
- Tablette endormie choisie : nom « Tablette endormie », description « Elle attend quelque part dans ce monde. », ni touche, ni chiffres, ni action. Un appui :
  son de refus, aucun ordre.
- Le total vient du monde livré (`Partie::tablettes`), jamais « / 19 ».

## 3. Les données

| Où | Champ | Clé JSON | Règle |
|---|---|---|---|
| `outremonde::Save` | `powers` (existant) | `powers` | **inchangé** : trouvés, dans l'ordre, jamais moins |
| `outremonde::Save` | `std::optional<std::vector<std::string>> equipes` | `equipped` | les portés ; absent = jamais choisi |
| `outremonde::Start` | `std::vector<std::string> trouves, tablettes` | jamais écrits | les trouvés que CE monde donne ; tous ceux qu'il donne |
| `outremonde::Partie` | `trouves`, `equipes`, `tablettes`, et l'état privé du § 4 | jamais écrits | la visite |

`kVersion` reste 1 : une clé ajoutée ne la monte pas (règle de `docs/OUTREMONDE.md`).

| Situation | Ce qui se passe |
|---|---|
| Sauvegarde 2.191 / 2.192 (pas de clé) | les quatre premiers trouvés sont portés : deux pouvoirs existent, rien ne change pour personne |
| Liste vide | respectée : le joueur a tout retiré |
| Fichier modifié ou hostile | mêmes contrôles que `powers` (texte, 64 caractères, sans doublon, 64 au plus) ; `apply` n'équipe que trouvés ET donnés par ce monde, `level.maxPowers` au plus |
| Version plus ancienne qui réécrit | la clé est à la racine : `Save::extra` la garde |
| Compte en ligne | rien : l'Outremonde n'est pas synchronisé ; ne pas annoncer le contraire |
| Hors ligne, sans compte | identique |
| Essai de l'Antichambre | rien à prévoir : tout passe par `Save::write()` (muet, `newer`) ; une vie perdue recopie `omSave_`, choix compris. L'onglet lit la partie en cours, jamais `Save::load()` |

L'écriture part avec l'ordre : `modifie_` -> `prendModifie()` -> `outremondeFollow` -> `outremondeSave`.

## 4. La technique

**À créer : aucun fichier.** À modifier :

| Fichier | Changement |
|---|---|
| `game/outremonde/Commande.h` | `Ordre::Pouvoir = 48` ; `static constexpr Commande pouvoir(int rang, bool porter)` ; le commentaire des plages |
| `game/outremonde/Partie.h/.cpp` | ci-dessous ; `case Ordre::Pouvoir: porter(w, k.a, k.b != 0); return;` dans `ordre` ; `accorder` à la fin de `apresPas` |
| `game/outremonde/Outremonde.h/.cpp` | `Save::equipes` (`toJson`, `fromJson`) ; `Start::trouves`, `Start::tablettes` ; `apply` ; retirer le commentaire `shortcut:` devenu faux |
| `game/powers/Power.h` | `void setCooldown(float seconds) { cooldown_ = seconds; }` (la campagne ne l'appelle pas) |
| `game/gameplay/entities/PickupEntities.cpp` | `PowerUnlockEntity::onPlayerEnter`, `celebrate` |
| `game/gameplay/entities/PlatformEntities.cpp` | `PowerGateEntity::onPowerHit` : l'indice du mur |
| `ui/screens/GameScene.cpp` | `outremondePrepare`, `outremondeSave`, `outremondeOrder` : cinq lignes |
| `ui/screens/OutremondeScreens.h/.cpp` | `kOutremondePouvoirsTab`, `OutremondePouvoirsVue`, `drawOutremondePouvoirs` |
| `ui/screens/PauseScene.h/.cpp` | membre `omPouvoirs_` ; un `push_back` dans `tabs()` après le Sac ; un `else if` dans `render` |
| `ui/screens/OutremondeHud.h` | `HudIcon::IconPorte = 5` |

### Les règles (`Partie`)

```cpp
// Commande.h
static constexpr Commande pouvoir(int rang, bool porter) {   // a: its rank in Partie::trouves, b: 1 carried, 0 put away
    return {Ordre::Pouvoir, static_cast<uint8_t>(rang), static_cast<uint8_t>(porter ? 1 : 0), 0, false};
}

// Partie.h, public
/// The powers: found (in the order found; an order names one by its rank here), chosen by the player to be carried, and
/// all those the tablets of this world give. Nova carries the choice from the first moment nothing is gained by it (accorder).
std::vector<std::string> trouves, equipes, tablettes;
bool trouve(const std::string& id) const;
/// A tablet's power is found, and chosen when a slot is free. False: found, every slot taken.
bool trouver(GameWorld& w, const std::string& id);
// private
void porter(GameWorld& w, int rang, bool oui);
bool accorder(GameWorld& w);            // true: what Nova carries is the choice
void noter(const std::string& text);    // the notice for the screens alone: nothing over the world
bool aAccorder_ = false;
bool attendu_ = false;                  // the player was told to wait: said when it is done
std::map<std::string, float> pretA_;    // world time at which a power put away is ready again

// Partie.cpp ; aides locales : contient(liste, id) ; plein(w, n) : powerSlots() > 0 && n >= powerSlots()
void Partie::noter(const std::string& text) { avis_ = text; ++avisCompte_; }   // dire() l'appelle aussi, puis w.hint

bool Partie::trouver(GameWorld& w, const std::string& id) {
    if (!contient(trouves, id)) trouves.push_back(id);
    if (!contient(equipes, id) && !plein(w, equipes.size())) equipes.push_back(id);
    aAccorder_ = modifie_ = true;
    return contient(equipes, id);
}

void Partie::porter(GameWorld& w, int rang, bool oui) {
    if (rang < 0 || rang >= static_cast<int>(trouves.size())) return;
    const std::string id = trouves[static_cast<size_t>(rang)];
    const PowerDefinition* def = w.content().power(id);
    if (!def || contient(equipes, id) == oui) return;
    if (oui && plein(w, equipes.size())) {
        noter("Tous tes emplacements sont pris : retire d'abord un pouvoir.");
        return;
    }
    if (oui) equipes.push_back(id);
    else std::erase(equipes, id);
    aAccorder_ = modifie_ = true;
    attendu_ = !accorder(w);
    if (attendu_) noter("Ce sera fait dès que possible : pieds au sol, aucun pouvoir en cours.");
    else noter(oui ? std::format("Équipé : {}.", def->name) : std::format("Retiré : {}.", def->name));
}

bool Partie::accorder(GameWorld& w) {
    if (!aAccorder_) return true;
    Player& p = w.player();
    // On the ground only: in the air, a power put on would give a jump, a dash or an impulse back.
    if (!p.alive() || !p.grounded()) return false;
    std::vector<std::string> partent;
    for (const auto& pw : p.powers())
        if (!contient(equipes, pw->id())) {
            if (pw->active()) return false;  // it ends by itself (a shield inside a curtain, a dash)
            partent.push_back(pw->id());
        }
    for (const std::string& id : partent) {
        pretA_[id] = w.time() + p.power(id)->cooldownRemaining();
        p.removePower(id);
    }
    for (const std::string& id : equipes)
        if (const PowerDefinition* def = p.hasPower(id) ? nullptr : w.content().power(id)) {
            p.grantPower(*def);
            if (auto it = pretA_.find(id); it != pretA_.end()) p.power(id)->setCooldown(std::max(0.0f, it->second - w.time()));
        }
    for (const auto& pw : p.powers()) pw->onLand();  // on the ground: the Dash counts the Ruée aérienne put on or away now
    aAccorder_ = false;
    return true;
}

// apresPas, à la fin
if (accorder(w) && attendu_) { attendu_ = false; dire(w, "Tes pouvoirs sont prêts."); }
```

- Un pas immobile saute `apresPas`, d'où l'appel dans `porter`. Sans demande, `accorder` coûte un test de booléen par pas.
- `demarrer` part du porté réel : `equipes` = identifiants de `w.player().powers()`, ajoutés à `trouves` s'ils y manquent. Les mondes de test qui donnent un
  pouvoir à la main ne bougent pas : `accorder` n'agit qu'après une demande.
- `grantPower` ne remplace jamais un autre pouvoir ici : `sharesExclusiveInput` rend faux quand les touches sont par emplacement (`GameWorld::setKeysPerSlot(true)`, posé par
  `GameScene`). La valeur par défaut est faux : le petit niveau de test doit l'appeler avant `load`.
- Doublon, pouvoir inconnu ou non trouvé impossibles (rang dans `trouves`) ; limite revérifiée ici. L'écran ne décide rien.
- Nova morte : le choix est noté, sauvé et porté à la visite suivante. Vol de pouvoir (`stealPower`) : retenu par identifiant dans `Player`, retirer puis
  remettre ne le rend pas. À dos de monture : le choix s'applique, les pouvoirs restent au repos.
- Deux textes entiers et non un motif « {} : {} » : `extract.py` en fait les clés « Équipé : {0}. » et « Retiré : {0}. ».

### La sauvegarde et la scène

```cpp
// Save::toJson            if (equipes) j["equipped"] = *equipes;
// Save::fromJson          la boucle de « powers » devient un lambda, appelé aussi pour « equipped » si la clé est un tableau
// apply : « given » (un set, donc par ordre d'identifiant) remplit st.tablettes ; puis, à la place de la boucle finale sur s.powers
for (const std::string& p : s.powers)
    if (given.contains(p)) st.trouves.push_back(p);
for (const std::string& p : s.equipes ? *s.equipes : st.trouves)
    if (contient(st.trouves, p) && !contient(level.startPowers, p) &&
        (level.maxPowers <= 0 || static_cast<int>(level.startPowers.size()) < level.maxPowers))
        level.startPowers.push_back(p);

// GameScene::outremondePrepare, après la création de omPartie_
omPartie_->trouves = st.trouves;
omPartie_->tablettes = st.tablettes;
powerKeyExtra_ = st.trouves;   // a power found and not carried keeps its key (« Touches de ce niveau », the tab)
// GameScene::outremondeSave, avec les autres copies de omPartie_
if (omPartie_) omSave_.equipes = omPartie_->equipes;
// GameScene::outremondeOrder, après outremondeFollow(false) (un pas immobile n'a pas de syncPowerKeys)
syncPowerKeys();
```

`outremondeEvent("unlocked")` reste tel quel (il alimente `omSave_.powers`). `startPowers` ne dépasse plus 4 : `LevelData::powerSlots()` ne grandit plus. Un pouvoir
trouvé pendant la visite a sa touche : sa tablette est encore dans `level_`, que lit `levelKeyPowers`.

### La tablette et le mur

```cpp
// PowerUnlockEntity::onPlayerEnter
std::string message = obj_.propStr("message");
if (outremonde::Partie* om = w.outremonde.get()) {
    if (om->trouve(power_)) return;
    // Found for good, carried when a slot is free: nothing is ever left on the tablet, no choice stops the world.
    if (om->trouver(w, power_)) w.player().offerPower(*def);   // a change still waiting holds the slot: accorder gives it
    else message = "Tous tes emplacements sont pris : équipe-le depuis la pause, onglet « Pouvoirs ».";
} else {
    switch (w.player().offerPower(*def)) { /* inchangé */ }
}
// puis inchangé : énergie, celebrate(…, message), collected, unlocked, removed
// celebrate, après la recherche de l'emplacement : sinon le HUD écrirait « — pour l'utiliser »
if (m.powerSlot < 0) m.power.clear();

// PowerGateEntity::onPowerHit, dans la branche « melee » : un premier cas devant le texte actuel
w.outremonde && w.outremonde->trouve(power_) && !w.player().hasPower(power_)
    ? "Tu as le pouvoir qu'il faut : équipe-le depuis la pause, onglet « Pouvoirs »." : /* le texte actuel */
```

Les deux fichiers incluent `game/outremonde/Partie.h`. En campagne `w.outremonde` est nul et `powerSlot` toujours trouvé : rien ne bouge.
`kSimulationVersion`, `kRankingGeneration` et les empreintes sont inchangés. `Player::replacePower` n'est ni utilisé ni corrigé.

### L'écran

```cpp
struct OutremondePouvoirsVue {
    int choisi = 0;   // the cell described under the grid: the powers found (Partie::trouves), then the sleeping tablets
    int avis = -1;    // Partie::avisCompte() when another cell was last shown: only a newer notice is shown
};
inline constexpr const char* kOutremondePouvoirsTab = "Pouvoirs";
void drawOutremondePouvoirs(GameServices& g, GameScene& game, PauseMenu& menu, OutremondePouvoirsVue& vue);
```

- Dans `OutremondeScreens.cpp`, pour réutiliser `ligne`, `readable`, `lineHeight`, `width` et les couleurs du sac.
- Cases = `trouves`, puis les `tablettes` absentes de `trouves`. Aucune : seules les pastilles.
- Un arrêt par rangée (`pouv0`, `pouv1`) : `menu.stop(id, true)`, `ui.hotspot`, `menu.choiceStep(id)`, `ui.usingPointer()`, `ui.mouseOver` : la boucle des
  rangées du sac, sans objet « tenu ». Colonne : `choisi % 10`, bornée à la rangée. À la souris, le survol choisit ; un clic entre deux cases ne fait rien.
- Appui sur le rang `i < trouves.size()` : `game.outremondeOrder(Commande::pouvoir(i, !porté).pack())` ; `ui_confirm` si `equipes` a changé, sinon `ui_back`.
- Changer de case remet `avis` à `avisCompte()` : la ligne reparle de la case montrée.
- Aucun bouton : l'appui sur la case EST l'action, écrite dessous. « Touches de ce niveau » et « Guide des pouvoirs » sont déjà dans « Réglages ».

## 5. Les dessins

| Dessin | ×1 | ×4 | Images |
|---|---|---|---|
| Pouvoir et tablette endormie | existe : `sprites/objects/power_unlock.png`, 19 rangées x 8 (`def.icon * 8 + image`) | rien à faire ici | 8, à 8 i/s ; endormie : image 0 |
| **Cadre « porté »** : anneau doré parcouru par un reflet | **une rangée de plus** à `ui/outremonde_hud.png` : 256x160 -> 256x192 | 1024x768, même générateur, hors dépôt, proposé sur le site | 8, à 8 i/s |

- `tools/assetgen/outremonde_objets.py` : dans `SH`, `"worn": '<rect x="1.5" y="1.5" width="21" height="21" rx="4" fill="none" stroke="C1" stroke-width="2"/>'`
  plus quatre petits coins `C2` ; `("porte", "worn", "#f2c36b", "#ffe9b8")` à la fin de `HUD` ; dans `icon_frames`, pas de flottement pour cette forme (un cadre qui monte et
  descend autour d'une icône tremblerait). Les cinq premières rangées doivent sortir au pixel près.
- Affichage par `outremonde::icone` : pouvoir dans `r.expanded(-0.12 w)` ; cadre dans `r.expanded(0.15 w)` (dessin de 26 px dans une case de 32 : il tombe sur le bord, sans
  toucher la voisine).
- Teintes : porté, blanc ; trouvé, `{165,172,195,255}` ; endormie, `{58,68,100,255}`. Pas d'ombre noire : toutes les tablettes ont le même contour.

## 6. Les textes

| Français | Anglais | Où |
|---|---|---|
| Pouvoirs | Powers (existe) | onglet |
| pouvoirs équipés | powers equipped | pastille « 4/4 » |
| pouvoirs trouvés | powers found | pastille « 2/2 » |
| Équiper / Retirer | Equip / Remove (existent, ne pas y toucher) | ligne d'action |
| Équipé : {0}. | Equipped: {0}. | réponse |
| Retiré : {0}. | Removed: {0}. | réponse |
| Ce sera fait dès que possible : pieds au sol, aucun pouvoir en cours. | It will be done as soon as possible: feet on the ground, no power in use. | réponse |
| Tes pouvoirs sont prêts. | Your powers are ready. | en jeu, après une attente |
| Tous tes emplacements sont pris : retire d'abord un pouvoir. | All your slots are taken: remove a power first. | action, réponse |
| Tous tes emplacements sont pris : équipe-le depuis la pause, onglet « Pouvoirs ». | All your slots are taken: equip it from the pause menu, "Powers" tab. | cinquième pouvoir |
| Tu as le pouvoir qu'il faut : équipe-le depuis la pause, onglet « Pouvoirs ». | You have the power it takes: equip it from the pause menu, "Powers" tab. | mur |
| Tablette endormie | Sleeping tablet | nom d'une case |
| Elle attend quelque part dans ce monde. | It is waiting somewhere in this world. | sa description |

Noms et descriptions des pouvoirs : déjà traduits.

**Didacticiel, leçon 7** (à remplacer dans sa conception une fois l'onglet livré ; 225 et 208 caractères, plus longue carte actuelle : 250) :
- FR : « Dans l'Outremonde, des tablettes te rendent tes pouvoirs un par un, pour de bon. Tu en portes quatre : change-les quand tu veux, pause, onglet
  « Pouvoirs ». Voici le Dash, prêté pour cet essai : fonce dans le mur de cristal ! »
- EN : *In the Otherworld, tablets give your powers back one by one, for good. You carry four: change them whenever you like, pause, "Powers" tab. Here is
  the Dash, on loan for this trial: rush into the crystal wall!*

Retirer le Dash pendant l'essai ne bloque rien : le mur dit de le remettre.

**Note de version** : « Outremonde : change tes quatre pouvoirs quand tu veux, depuis l'onglet « Pouvoirs » de la pause. Un pouvoir trouvé l'est pour toujours, même
quand tu en portes déjà quatre. » / *Otherworld: change your four powers whenever you like, from the "Powers" tab of the pause menu. A power you find is yours for
good, even when you already carry four.*

## 7. Les tests

Dans les fichiers existants (`Visite` y est déjà). Le vrai monde n'a que deux tablettes : un petit niveau de test en porte six.

`tests/test_outremonde.cpp`
1. **Sauvegarde** : `equipped` relu tel quel ; absent -> quatre premiers trouvés ; vide -> rien ; hostile (doublon, nombre, non trouvé, non donné par le monde, six
   noms) -> quatre au plus, tous légitimes ; `powerSlots()` reste 4 avec six trouvés ; `Start::tablettes` = dash et triple_jump dans le vrai monde.

`tests/test_outremonde_objets.cpp`
2. **Ordre** : `pack` / `unpack` ; rang hors liste, déjà porté, déjà retiré, cinquième : rien ne change ; `w.time()` n'avance pas ; dix changements en pause n'ajoutent
   aucun `WorldMessage`.
3. **Cinquième tablette** : pas de `powerOffer()`, tablette partie, cinq trouvés, quatre portés ; en campagne (`outremonde` nul) l'offre s'ouvre toujours. Un retrait
   demandé en l'air puis une tablette touchée : le nouveau est porté une fois au sol.
4. **Pas de triche** : Ralenti utilisé, retiré, remis -> il reste sa recharge ; Triple saut remis en l'air -> aucun saut avant le sol, puis « Tes pouvoirs sont prêts. »
   une seule fois ; Bouclier actif retiré -> porté jusqu'à sa fin, puis `shieldActive()` faux ; Ruée aérienne équipée au sol -> deux Dash dès le premier saut.
5. **Gardien** : le changement marche avec `activeBoss()` non nul (fixe la décision 1).
6. **Mur** : Dash trouvé non porté -> l'indice neuf ; non trouvé -> l'ancien ; équipé, le mur casse.

`tests/test_outremonde_ecrans.cpp`
7. **Clavier et souris**, vraie boucle : E trois fois -> onglet au rang 3 ; Entrée retire, Entrée remet ; clic sur une case ; tablette endormie : aucun ordre, aucun nom
   de pouvoir parmi les textes ; le choix est dans `outremonde.json` et porté à la visite suivante. La manette passe par les mêmes actions `Menu*`.
8. **Mise en page** : 0, 1, 4, 5 et 19 trouvés, 960x540, 1280x720 et 1920x1080, français et anglais : les rectangles des textes de l'onglet
   (`TextRenderer::setListener`) sont disjoints et dans `layout().content` ; les cinq onglets tiennent dans `layout().tabs`. (L'anglais n'est probant qu'après le lot D.)

Doivent rester verts sans retouche : `test_determinism`, `test_power_slots`, `test_power_keys`, `test_pause_menu`, `test_outremonde_boucle`.

## 8. Les lots

**Préalable** : la 2.192 poussée et l'arbre propre (`Partie`, `Outremonde`, `GameScene`, `OutremondeScreens`, `en.json` et le générateur de dessins y sont modifiés).
**Contrat commun** : les signatures du § 4 (publiques de `Partie`, `Commande::pouvoir`), `IconPorte = 5`, les identifiants `pouv0` et `pouv1`, les textes du § 6
au caractère près.

| Lot | Fichiers | Rend |
|---|---|---|
| A. Règles | `game/outremonde/Commande.h`, `Partie.h/.cpp`, `Outremonde.h/.cpp`, `game/powers/Power.h`, `game/gameplay/entities/PickupEntities.cpp`, `PlatformEntities.cpp`, `ui/screens/GameScene.cpp`, `tests/test_outremonde.cpp`, `tests/test_outremonde_objets.cpp` | tests 1 à 6 |
| B. Écran | `ui/screens/OutremondeScreens.h/.cpp`, `PauseScene.h/.cpp`, `tests/test_outremonde_ecrans.cpp` | tests 7 et 8 ; compile dès que les en-têtes de A et C sont là |
| C. Dessin | `tools/assetgen/outremonde_objets.py`, `assets/ui/outremonde_hud.png`, `ui/screens/OutremondeHud.h` | la rangée ×1 ; la planche ×4 hors dépôt |
| D. Finition, seul, à la fin | `data/i18n/en.json`, `tools/i18n/catalog.json`, `data/assets/code_refs.json`, `data/assets/asset_versions.json`, `docs/OUTREMONDE.md` (ordre 48, clé `equipped`, « Pouvoirs »), `README.md`, `data/news/changelog.json`, version | `--i18n-audit` propre, suite complète, CI, installateur |

A, B et C sont disjoints. **Voisins** : le bestiaire touche aussi `PauseScene`, `OutremondeScreens`, `Outremonde.h`, `GameScene` et peut-être la planche `outremonde_hud.png`
(rangée suivante : 6) ; le didacticiel touche `Partie.cpp`, `outremondePrepare` et `PauseScene`. Construire ces étapes l'une après l'autre.

## 9. Décisions ouvertes

1. **Changer pendant un combat de gardien ? Oui (défaut).** Le joueur a demandé « à tout moment » ; les portes de l'antre se ferment, donc une interdiction, même
   « appliqué après le combat », punirait d'une vie celui qui entre avec les mauvais pouvoirs ; l'abus visé (tout enchaîner sans recharge) n'existe plus, recharges et
   énergie étant gardées ; la maquette n'en prévoit pas. Reste possible : varier ses attaques en passant par la pause, au prix de l'énergie. Pour l'interdire un jour : une condition en
   tête de `porter` (`w.activeBoss() && w.activeBoss()->alive()`) et un texte.
2. **Combien à la fois ? Quatre (défaut)**, `maxPowers` du générateur ; 8 au plus sans toucher au code.
3. **Un pouvoir trouvé s'équipe seul s'il reste une place ? Oui (défaut).**
4. **Montrer les tablettes pas encore trouvées ? Oui (défaut)**, éteintes et sans nom ; leur signe se devine un peu.

## 10. Laissé de côté

- **Changement reporté après le combat** (plaisir) : contredit « à tout moment ».
- **Pause ouverte seule au cinquième pouvoir** (plaisir) : elle interrompt le jeu ; le sous-titre dit où aller.
- **Fragment de réceptacle quand une région est complète** (plaisir) : bonne idée, non demandée, une règle et une donnée de plus. À proposer quand une troisième région existera.
- **Places numérotées, échange en deux temps** : elles suggéreraient qu'un emplacement a une touche, ce qui est faux.
- **Éveil animé, sablier, « Voir en action » dans l'onglet** : le cadre animé et la ligne de réponse suffisent ; la démonstration est dans « Guide des pouvoirs » (Réglages).
- **Panoplies enregistrées, roue rapide en jeu** : non demandées.
- **Indices des rideaux de plasma, barrières de phase et d'énergie** pour un pouvoir trouvé non porté : aucun n'existe dans ce monde ; à faire avec la région qui les apporte.
- **Bouton de manette exact au-delà de 10 pouvoirs à touche** (`sharedPad`) : l'onglet pourrait montrer le bouton conseillé plutôt que le réattribué. À revoir au onzième.
- **Défaut possible de `replacePower` en campagne** (Bouclier retiré actif) : hors sujet, il demanderait `kSimulationVersion`.

**Non vérifié** : rendu et tailles à l'écran, teintes des trois états, largeur des cinq onglets (le test 8 tranche). L'échange n'a d'usage réel qu'au cinquième pouvoir, la troisième
région de la maquette : d'ici là seuls les tests l'éprouvent.

[← Retour à L'Outremonde](OUTREMONDE.md)
