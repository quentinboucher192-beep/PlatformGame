[← Retour à L'Outremonde](OUTREMONDE.md)

# L'Outremonde : catalogue des types de salles

**État** : validé par le joueur le 22 décembre 2026. Les choix par défaut de la dernière section sont donc retenus, tant qu'il n'en change pas un. Il a ensuite choisi de viser 500 heures : le catalogue passe de trois à cinq variantes par type ; les deux dernières de chaque fiche, (d) et (e), sont nouvelles et n'ont pas encore été relues par lui. Rien n'est encore construit dans le jeu.

47 types, 235 variantes, 8 familles. **35 types se construisent avec le moteur d'aujourd'hui**, sans rien y ajouter, au moins pour leurs premières variantes ; 5 attendent des créatures ou un petit réglage, 7 attendent les formes, la base ou les compagnons.

Un type est **une chose à faire**, pas un décor : la région donne le décor, les créatures et la mécanique ; le type donne le but et le geste. Aujourd'hui les cinq modèles de salle ordinaire font presque tous faire la même chose : monter des branches et prendre des éclats.

**Source** : fusion des 59 types des quatre propositions, avec les deux inventaires. Les objets cités sont comparés au registre `EntityFactory.cpp`. Lecture du code seulement : rien n'a été joué ni compilé ; durées et difficultés sont des visées.

## 1. Vue d'ensemble

| Famille | Types |
|---|---|
| **Parcours** : On traverse, on court, on tombe, on s'accroche : le geste est la réponse. | La porte qui se referme, Le sol interdit, Le danger aux trousses, Le grand puits, Le voyage suspendu, Le convoi, La piste d'élan, Au pas de la mesure, À contre-courant, La tête en bas, Le tour des lunes |
| **Combat** : Chaque salle pose une question différente : où me placer, qui d'abord, comment ne pas me battre. | Le butin piégé, L'arène qui se transforme, La salle-piège, Pas un bruit, Tenir bon, Le champion (à construire), La tête de la meute (à construire), Le fuyard (à construire), Celle qui te suit (à construire) |
| **Énigmes** : On comprend d'abord, on agit ensuite ; l'énigme garde un trésor, jamais le passage. | Les portes en bascule, Le code des cristaux, La caisse porteuse, La longue mèche, Le dédale des tuyaux, Rouge ou bleu (à construire), À deux avec soi-même, L'eau à la bonne hauteur |
| **Secrets** : On voit, on retient, on soupçonne : ce sont ces salles qui font revenir. | Le trésor sous verre, Le mur qui ment, Les lueurs perdues |
| **Exploration et repos** : On souffle, on choisit sa route, on relie le monde. | La halte, L'étal, Le passage retour, Le chantier abandonné (à construire) |
| **Défis facultatifs** : Pour qui veut faire mieux ; rien d'obligatoire derrière. | La constellation, Les trois grilles, L'épreuve du pouvoir |
| **Salles uniques** : Dessinées à la main : celles dont on se souvient et dont on se sert pour se repérer. | Le grand repère, L'antre du gardien, La tresse |
| **Formes et compagnons** : Le corps ou l'ami change la salle ; elles arrivent avec les étapes suivantes. | Dans la machine (à construire), La salle ensevelie (à construire), La grande casse (à construire), Passer inaperçu (à construire), Les huit corps (à construire), À quatre pattes (à construire) |

Tension : 0 repos, 1 calme, 2 effort, 3 pression. Fréquence : courant (jusqu'à 30 salles par région), régulier (jusqu'à 20), rare (10 au plus), unique. Pour une région donnée, c'est la lettre du tableau de la section 4 qui compte : une signature y est souvent plus fréquente que sur sa fiche (la tresse, rare, est courante au Cœur).

## 2. Les fiches

### Parcours

#### 1. La porte qui se referme (`porte_qui_se_referme`)

Nova tire un levier : une porte s'ouvre au loin pour quelques secondes, avec un compte à rebours visible. Il faut repérer le trajet au calme, puis le courir d'une traite.

- **Réussi quand** : Nova est passée ; le trésor est derrière, et un second levier sans chrono rouvre de l'intérieur.
- **Mécaniques** : `lever`, `door`, `oneway`, `bounce_pad`, `ladder`, `crumble_platform`, `moving_platform`, `updraft`, `trigger`, `circuit`, `receptor`, `solid`
- **À construire** : rien
- **Variantes** : (a) Préparer la course : la route est coupée, on pose d'abord les raccourcis avec des leviers sans chrono, puis on part. (b) Le relais : chaque levier à chrono donne accès au suivant ; trois tronçons sans repos. (c) Le pont compté : le levier ne lance pas une porte mais une plateforme ou un souffle d'air, pour N secondes. (d) Acheter du temps : d'autres leviers, un peu à l'écart de la route, rallongent chacun le compte à rebours ; mais le détour en mange aussi, et tous ne valent pas la peine. (e) La cible qu'on touche de loin : pas de levier, mais un récepteur qu'un tir réveille à distance ; on cherche d'où tirer, assez dégagé pour que le tir passe, assez près de la porte pour y arriver à temps.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, La Cité des engrenages, Les Galeries de poussière, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil, Archipel (pas de couloir), Lacs sous l'eau.
- **Récompense** : clé, coffre ou réserve d'éclats. **Durée** : 3 min. **Fréquence** : courant. **Tension** : 2.
- **Ce qui le distingue** : Le joueur choisit quand il part et recommence sans dégât ; dans « Le danger aux trousses », c'est le danger qui décide.
- *Vient de* : parcours 3.

#### 2. Le sol interdit (`sol_interdit`)

Aller d'un bout à l'autre sans jamais poser le pied par terre. On invente sa ligne en l'air avec les murs, les branches et les rebonds.

- **Réussi quand** : La porte du trésor s'ouvre au départ et se referme dès que Nova touche le sol ; elle est encore ouverte si l'on n'a pas touché.
- **Mécaniques** : `trigger`, `door`, `bounce_pad`, `oneway`, `crumble_platform`, `bubble`, `solid`, `light`, `lever`, `decor`, `carry_block`
- **À construire** : rien
- **Variantes** : (a) Le grand saut mural : presque aucune plateforme, seulement des piliers. (b) Un appui, une fois : les appuis s'effondrent, l'aller et le retour ne passent pas par les mêmes. (c) Les dos gelés : on fige des créatures volantes avec une Fiole de givre (objet du sac) et on marche dessus ; les tuer, c'est se priver du chemin. (d) L'aller à pied : la grille du trésor est près de l'entrée, son levier tout au fond ; on y va par le sol, sans rien craindre, en suivant des yeux les deux lignes d'appuis au-dessus de sa tête. Une seule va jusqu'au trésor, et une fois le levier tiré, toucher le sol referme la grille. (e) La marche qu'on jette : des caisses attendent sur les corniches ; lancées dans le vide, elles deviennent des îlots où se poser. Il y a moins de caisses que de vides, on choisit lesquels combler.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, Les Jardins à l'envers, Les Galeries de poussière, Le Ciel des épaves. **Pas de sens** : Seuil, Archipel (il n'y a pas de sol).
- **Récompense** : coffre, objet, éclats posés haut. **Durée** : 3 min. **Fréquence** : courant. **Tension** : 2.
- **Ce qui le distingue** : C'est une consigne, pas un danger : on peut tout rater sans perdre un cœur.
- *Vient de* : parcours 4, combat 12 « Sur le dos des bêtes ».

#### 3. Le danger aux trousses (`danger_aux_trousses`)

Nova passe un seuil et un danger se met en marche derrière elle. Elle doit atteindre le bout avant d'être rattrapée, en choisissant ses sauts à la volée.

- **Réussi quand** : Le mur s'enfonce dans la roche au tournant : simple passage, avec les éclats pris en route.
- **Mécaniques** : `trigger`, `thorn_wall`, `damage_zone`, `crumble_platform`, `spikes`, `oneway`, `checkpoint`, `solid`, `enemy`, `lever`, `circuit`, `door`
- **À construire** : rien pour la fourche et le butin (mur d'épines, jamais livré : une salle d'essai d'abord) ; petit pour la montée : éteindre la pastille « Lave » du HUD quand la lave est arrêtée
- **Variantes** : (a) La fourche : chemin bas sûr et pauvre, chemin haut risqué et riche ; on décide en courant. (b) Le butin qui pèse : le mur ne part que lorsqu'on prend l'objet au fond d'un cul-de-sac, et il faut ressortir. (c) La montée : le bas devient mortel (lave montante), on lit une paroi vers le haut ; mortelle, balise juste avant. (d) Se laisser doubler : le mur va plus vite que Nova, courir ne sert à rien ; on repère la fosse ou la corniche où il passe sans la toucher, puis on continue derrière lui jusqu'au suivant. (e) Fermer derrière soi : c'est une bande de créatures qui poursuit ; des leviers au passage font tomber une grille dans son dos pour quelques secondes. S'arrêter pour tirer, ou filer ?
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, Les Jardins à l'envers, Les Galeries de poussière, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil, Archipel (pas de couloir), Ciel (trop ouvert).
- **Récompense** : éclats en route, objet, fragment de réceptacle au sommet. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : Seul type où l'on n'a pas le temps de réfléchir.
- *Vient de* : parcours 1 + 2.

#### 4. Le grand puits (`grand_puits`)

Nova se laisse tomber et dirige sa chute vers des niches aperçues en passant. Freiner, se décaler, se rattraper au mur : on corrige au lieu de sauter.

- **Réussi quand** : Simple passage : plusieurs fonds, un seul riche ; les niches manquées restent à prendre par l'échelle.
- **Mécaniques** : `solid`, `spikes`, `oneway`, `updraft`, `snowflake`, `current`, `ladder`, `shard`, `portal`
- **À construire** : rien dans une salle de 40 tuiles de haut ; moyen (une fois pour tout le générateur) pour de vrais puits de deux cases : salles hautes
- **Variantes** : (a) De flocon en flocon : descente lente, on change de porteur avant qu'il ne fonde. (b) Le fil d'éclats : une ligne d'éclats dessine la chute parfaite ; c'est la trajectoire qui rapporte. (c) Le vent de travers : un courant pousse pendant la chute, il faut viser à côté. (d) Le puits sans fond : le portail du bas rend Nova en haut, et la chute recommence ; à chaque passage on retient un peu mieux où sont les niches, puis on choisit à quel tour les viser. (e) D'une paroi à l'autre : on descend en glissant contre le mur pour freiner, mais les épines passent d'un côté à l'autre ; il faut changer de paroi avant de les atteindre.
- **Régions** : Les Racines suspendues, Les Conduits, L'Archipel des lunes. **Pas de sens** : Seuil, Jardins (la chute y va vers le haut : « La tête en bas »).
- **Récompense** : éclats, une clé dans la niche la plus difficile. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : Seule salle où la gravité fait le trajet.
- *Vient de* : parcours 5 + exploration 15.

#### 5. Le voyage suspendu (`voyage_suspendu`)

Traverser un vide accrochée : d'un câble à une tige, d'une tige à un canon. Tout est dans l'instant où l'on lâche.

- **Réussi quand** : Simple passage vers la corniche d'en face ; les lâchers difficiles mènent aux éclats.
- **Mécaniques** : `zipline`, `pendulum`, `cannon`, `ladder`, `flash_vine`, `bounce_pad`, `lever`
- **À construire** : rien (pendule et canon jamais livrés : une salle d'essai d'abord)
- **Variantes** : (a) Le réseau de gares : plusieurs câbles se croisent, on arrive ailleurs selon l'endroit où l'on lâche. (b) La forêt de balanciers : on grimpe à la tige, on attend l'élan, on se lance. (c) La batterie de canons : chacun tire droit, on choisit dans lequel retomber. (d) Le balancier arrêté : des leviers arrêtent et relancent les balanciers depuis le quai ; figé au bon instant, chacun devient une prise fixe au bon endroit du vide. (e) La hauteur à dépenser : tous les câbles descendent ; aller au bout rapproche mais fait perdre de la hauteur, et il en faut encore assez pour attraper le dernier. Un seul rebond en rend.
- **Régions** : Les Racines suspendues, Les Jardins à l'envers, Le Ciel des épaves. **Pas de sens** : Seuil, Lacs, Conduits (plafond bas).
- **Récompense** : éclats sur les lignes, objet dans une gare cachée. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : On ne contrôle ni la vitesse ni la direction, seulement le moment du lâcher.
- *Vient de* : parcours 6.

#### 6. Le convoi (`convoi`)

Nova monte sur un porteur qui part et doit y rester pendant que la salle l'attaque. On esquive sur place, dans deux tuiles de large.

- **Réussi quand** : Le porteur arrive au quai ; la récompense n'est accessible que de là.
- **Mécaniques** : `moving_platform`, `bubble`, `laser`, `spikes`, `enemy`, `trigger`, `lever`, `circuit`, `door`
- **À construire** : rien (les trajets à plusieurs arrêts, `path`, n'ont jamais servi dans un niveau livré)
- **Variantes** : (a) Tomber à côté : le porteur passe sous des obstacles ; on le quitte, on court en parallèle, on le rattrape. (b) Deux wagons : deux trajets croisés, on saute de l'un à l'autre selon ce qui arrive. (c) L'ascenseur assiégé : une nacelle étroite monte sous les attaques des créatures ; on défend quelques tuiles. (d) Le wagon à relancer : le porteur s'arrête au bout de quelques secondes ; des leviers au bord de la voie le relancent au passage. On choisit où le laisser mourir : avant le rayon, on attend ; dessous, on subit. (e) Deux tours de manège : le porteur tourne en rond sans jamais s'arrêter ; au premier tour on tire au passage les leviers qui éteignent les rayons et ouvrent le quai du second.
- **Régions** : Les Racines suspendues, La Cité des engrenages, Le Ciel des épaves. **Pas de sens** : Seuil, Conduits (trop étroits), Sables.
- **Récompense** : coffre au quai, éclats à saisir en route. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : La salle avance à sa vitesse et le joueur tient sa place ; ailleurs c'est lui qui avance.
- *Vient de* : parcours 7 + combat 13 « L'ascenseur assiégé ».

#### 7. La piste d'élan (`piste_elan`)

Prendre de la vitesse sur une piste et la garder jusqu'au grand saut final. Glisser sous, sauter par-dessus, ne jamais buter.

- **Réussi quand** : Le saut lancé passe le vide ; sans élan on retombe dans une cuvette qui ramène au départ.
- **Mécaniques** : `boost_pad`, `conveyor`, `solid`, `cannon`, `zipline`, `crumble_platform`
- **À construire** : rien (accélérateur jamais livré : mesurer d'abord la portée du saut lancé) ; plus tard, pentes et loopings pour la forme Boule : moyen ; à mesurer avant la première salle : en l'air, tenir la direction freine l'élan plus que la lâcher, et le Dash va presque aussi loin ; variante « Le ricochet » : petit — au besoin, ne plus freiner ainsi dans l'Outremonde
- **Variantes** : (a) Contre les tapis : certains tapis freinent, on choisit les voies qui portent. (b) Le tremplin à étages : selon la vitesse gardée, on atteint la corniche basse, moyenne ou haute. (c) La descente glissante : aucun accélérateur, l'élan vient des chutes, et il faut savoir s'arrêter. (d) La croûte trop mince : des dalles cèdent sous qui marche et ne portent que qui passe lancé ; ralentir, c'est tomber dans la cuvette. (e) Le ricochet : une corniche pend au milieu du vide, trop haute pour s'y poser en passant dessous ; en face, seulement un mur nu, trop loin pour un saut ordinaire. Lancée, Nova l'atteint, s'y accroche, monte un peu et repart en arrière vers la corniche.
- **Régions** : Les Conduits, Les Sables creux, Le Ciel des épaves. **Pas de sens** : Seuil, Racines (lieu touffu), Galeries (on ne voit pas l'obstacle).
- **Récompense** : éclats en file, objet sur la corniche haute. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Rien ne poursuit : on court pour aller loin, pas pour survivre.
- *Vient de* : parcours 8.

#### 8. Au pas de la mesure (`pas_mesure`)

Traverser une salle dont les appuis apparaissent et disparaissent en cadence. On écoute, on compte, on saute avant que l'appui n'existe.

- **Réussi quand** : Simple passage, ou coffre au bout de la phrase.
- **Mécaniques** : `beat_platform`, `laser`, `escapement`, `clock_hand`, `gear`, `flash_vine`, `time_field`, `winding_key`, `solid`, `ladder`
- **À construire** : rien ; une seule horloge par salle (les plateformes au rythme suivent celle du niveau, les lasers celle de leur zone)
- **Variantes** : (a) Question et réponse : deux chemins alternés, ce qui s'éteint en haut s'allume en bas. (b) L'aiguille : on court sur une aiguille qui tourne tant qu'elle n'est pas trop penchée. (c) La bulle lente : roues et crans trop rapides, et une bulle de temps à atteindre pour les prendre au ralenti. (d) Le ressort qui se détend : crans et roues ne tournent qu'après un coup sur leur clé, vite d'abord, puis de plus en plus lentement jusqu'à l'arrêt. Partir tôt dans la cadence rapide, ou attendre la lente et risquer la panne ? (e) La descente en cadence : l'appui s'efface sous les pieds de Nova et la lâche ; elle ne choisit pas quand elle tombe, seulement de quel bord, pour trouver dessous celui qui vient de s'allumer.
- **Régions** : Les Racines suspendues, La Cité des engrenages, Les Jardins à l'envers. **Pas de sens** : Seuil, Sables, Archipel.
- **Récompense** : éclats sur les temps, coffre à la fin. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : La difficulté est dans le temps, pas dans l'espace.
- *Vient de* : parcours 9.

#### 9. À contre-courant (`contre_courant`)

Remonter un vent ou un courant qui repousse Nova, d'abri en abri. Tenir la direction, gagner un peu, se poser au calme, repartir.

- **Réussi quand** : Le calme de l'autre côté ; au retour, la même force ramène vite et gratuitement.
- **Mécaniques** : `current`, `updraft`, `liquid`, `slow_zone`, `spikes`, `lever`, `solid`, `oneway`
- **À construire** : rien pour un vent constant (jamais livré) ; petit pour des rafales : donner à `current` les actions que `updraft` a déjà
- **Variantes** : (a) Le vent de côté : il ne freine pas, il déporte ; chaque saut se vise à côté. (b) Les colonnes d'air : un levier choisit laquelle souffle ; on monte avec, on passe dessous sans. (c) Le delta : trois courants sous l'eau, on change de veine à l'embranchement. (d) Le vent d'en haut : il pèse sur la tête et écrase les sauts ; sous les auvents il ne souffle pas. On cherche sous lequel prendre de la hauteur avant de ressortir dans le vent. (e) Dos au vent : la niche est hors de portée quand on passe devant ; il faut remonter jusqu'à l'abri d'après, se retourner et se jeter avec le vent, qui porte le saut par-dessus le vide.
- **Régions** : Les Conduits, Les Lacs du dessous, Le Ciel des épaves. **Pas de sens** : Seuil, Cité, Cavernes, Galeries.
- **Récompense** : éclats dans les veines, objet dans l'abri que le vent fait manquer. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : La force est continue et fait partie du terrain ; dans la piste d'élan elle vient d'un point et se garde.
- *Vient de* : parcours 12 + exploration 14 (souffle).

#### 10. La tête en bas (`tete_en_bas`)

Passer du sol au plafond et du plafond au sol pour contourner ce qui bloque. On lit la salle dans les deux sens et on choisit sur quelle face franchir chaque obstacle.

- **Réussi quand** : La niche du trésor n'est ouverte que d'une des deux faces.
- **Mécaniques** : `gravity_zone`, `lever`, `solid`, `spikes`, `door`, `carry_block`, `pressure_plate`
- **À construire** : rien (zone de gravité jamais livrée : une salle d'essai d'abord ; plafond plein obligatoire) ; variante « Ce qui tombe droit » : petit — porter la caisse quand Nova est à l'envers, la lâcher sans élan vers le haut, et pouvoir la remettre en place
- **Variantes** : (a) Les bandes : zones fixes alternées, on change de gravité en plein vol. (b) Le grand retournement : un levier bascule toute la salle, le même couloir se parcourt deux fois. (c) Le levier du plafond : celui qui ouvre la porte du sol n'est atteignable qu'à l'envers. (d) La ligne d'entre-deux : en bas on tombe vers le haut, en haut on tombe vers le bas ; Nova monte et descend autour de la limite et traverse ainsi un vide sans sol ni plafond, entre les épines. (e) Ce qui tombe droit : Nova se retourne, la caisse non ; portée au plafond puis lâchée au bon endroit, elle tombe au fond d'une cheminée hérissée de pics, bien trop haute pour qu'on y saute depuis le sol, sur la dalle qui l'attend.
- **Régions** : Les Jardins à l'envers, L'Archipel des lunes, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil, Racines, Sables (la surprise y serait gâchée).
- **Récompense** : coffre visible dès l'entrée, éclats au plafond. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : C'est Nova qui se retourne ; dans « Rouge ou bleu » ce sont les blocs qui changent.
- *Vient de* : parcours 10 + énigmes 14 + exploration 14 (sol et plafond).

#### 11. Le tour des lunes (`tour_des_lunes`)

Faire le tour de petites planètes et sauter de l'une à l'autre. Le saut part droit vers le dehors : tout est dans le point de départ.

- **Réussi quand** : Simple passage vers la dernière lune ; un tour complet ramasse la ceinture d'éclats.
- **Mécaniques** : `mini_planet`, `shard`, `spikes`, `cannon`, `grapple_point`, `moving_platform`
- **À construire** : rien (petites planètes jamais livrées : une salle d'essai d'abord ; pouvoirs et attaques au repos dans leur champ)
- **Variantes** : (a) La chaîne de lunes : la bonne sortie est à un endroit précis de chaque lune. (b) La ceinture d'épines : on tourne en sautant par-dessus, dans les deux sens. (c) La lune cachée : on saute dans le vide en suivant une traînée d'éclats. (d) Le satellite : une nacelle tourne autour de la lune, hors de portée de son attraction ; on choisit d'où sauter et quand, pour se poser dessus et se faire conduire à la lune suivante. (e) La lune hérissée : impossible de s'y poser, elle est couverte d'épines ; on entre dans son champ, on en longe la courbe en tombant, et on garde son saut en l'air pour ressortir de l'autre côté.
- **Régions** : Les Jardins à l'envers, L'Archipel des lunes, Le Ciel des épaves. **Pas de sens** : Conduits, Sables, Galeries, Cité, Seuil (plafonds bas).
- **Récompense** : éclats en ceinture, fragment sur la lune isolée. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Ni haut ni bas fixes, aucun pouvoir : que du placement.
- *Vient de* : parcours 11.

### Combat

#### 12. Le butin piégé (`butin_piege`)

Un trésor est posé en vue, sans garde. Dès que Nova le prend, les issues se ferment et les créatures surgissent : on choisit l'instant, donc on prépare la salle avant.

- **Réussi quand** : Les portes se rouvrent ; le butin est déjà gardé, et la salle reste calme pour toujours.
- **Mécaniques** : `om_objet`, `om_coffre`, `heart_container`, `enemy`, `door`, `circuit`, `crumble_platform`, `lever`
- **À construire** : rien
- **Variantes** : (a) La fuite : une porte reste ouverte huit secondes ; filer sans combattre est permis. (b) Le sol cède : on tombe dans une fosse habitée et il faut remonter. (c) Le gardien du coffre : on ouvre avec sa propre clé, en sachant que cela réveille quelque chose. (d) Du bon côté des barreaux : prendre le trésor fait tomber les grilles autour de Nova, pas autour des créatures ; à l'abri, elle les regarde rôder, puis choisit lequel des trois côtés ouvrir pour sortir. (e) Les cages calées : quatre cages s'ouvriront quand on prendra le trésor ; des leviers perchés permettent d'en condamner d'avance, et l'on choisit combien de détours risqués valent un combat plus court.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil.
- **Récompense** : le trésor lui-même : clé, objet, coffre. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : Le combat est une conséquence qu'on a choisie.
- *Vient de* : combat 1 + exploration 5 (gardien du coffre).

#### 13. L'arène qui se transforme (`arene_changeante`)

Tenir deux ou trois vagues dans une salle close dont le sol change après chacune. La bonne place de la première vague devient la mauvaise à la deuxième.

- **Réussi quand** : La dernière vague tombe, les portes et l'alcôve s'ouvrent.
- **Mécaniques** : `combat_zone`, `enemy`, `door`, `circuit`, `crumble_platform`, `damage_zone`, `moving_platform`, `gravity_zone`, `liquid`, `tide`, `lever`
- **À construire** : rien ; hors des passages obligés tant que la victoire n'est pas gardée
- **Variantes** : (a) Le sol s'ouvre : la dalle du centre disparaît, il reste deux bords. (b) La gravité bascule : Nova finit le combat depuis le plafond. (c) Le magma gagne : à chaque vague, un morceau de sol brûle ; les îlots sûrs rétrécissent. (d) L'eau monte : la première vague se bat à pied ; quand elle tombe, l'eau emplit la salle, et c'est à la nage qu'on atteint les tireurs jusque-là hors de portée sur leurs corniches. (e) Le terrain choisi : entre deux vagues, le calme dure tant qu'on veut ; deux leviers, l'un ouvre le sol en son milieu, l'autre lance un pont en hauteur ; on n'en tire qu'un, et il appelle la vague suivante.
- **Régions** : Les Racines suspendues, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil, Archipel, Conduits.
- **Récompense** : éclats ou coffre en fer. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : Le seul type à vagues annoncées ; une arène à sol fixe est interdite par la règle 14.
- *Vient de* : combat 2.

#### 14. La salle-piège (`salle_piege`)

Les créatures sont trop nombreuses pour la lame, mais la salle peut les vaincre. Nova sert d'appât, les attire au bon endroit, puis déclenche.

- **Réussi quand** : Une lampe par créature tombée ; la dernière ouvre la porte.
- **Mécaniques** : `enemy`, `lever`, `door`, `crumble_platform`, `damage_zone`, `liquid`, `circuit`
- **À construire** : rien (seuls la lave, l'acide et le magma blessent les créatures : ni pics, ni lasers, ni bombes posées) ; variante « La mèche qui court » : petit — deux créatures par région, la porteuse de mèche et la carapace (données et dessins), une règle (éteinte elle garde son poste, allumée elle suit Nova) et un levier qui les rappelle
- **Variantes** : (a) La trappe : tirer le levier quand elles sont dessus. (b) Le taureau : aucun levier ; faire charger la Bogue dans la fosse et s'écarter. (c) La coulée : le magma balaie le sol dix secondes, il faut être perché avant. (d) La mèche qui court : une seule créature s'allume quand on la frappe ; la carapace des autres arrête la lame comme les tirs, et seul l'éclat d'une voisine les allume : elles courent alors après Nova. On porte ainsi le feu d'un groupe au suivant avant qu'il ne s'éteigne. (e) Le pont vermoulu : aucun levier ; les dalles cèdent peu après le pas de Nova, au-dessus du magma ; se laisser serrer de près pour que la meute soit encore dessus quand elles tombent.
- **Régions** : Les Racines suspendues, La Forge noyée, La Cité des engrenages. **Pas de sens** : Lacs (l'eau ne les tue pas), Archipel, Seuil.
- **Récompense** : éclats, coffre en bois. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Frapper est le mauvais réflexe.
- *Vient de* : combat 7.

#### 15. Pas un bruit (`pas_un_bruit`)

Traverser une salle semée de dalles sans en toucher aucune. Une dalle enfoncée ferme le trésor et réveille la garde.

- **Réussi quand** : Trésor atteint grille ouverte, sans combat ; sinon, vaincre la garde rouvre : l'erreur coûte, elle ne bloque pas.
- **Mécaniques** : `pressure_plate`, `enemy`, `door`, `circuit`, `moving_platform`, `oneway`, `carry_block`, `decor`
- **À construire** : rien ; petit pour montrer les dormeurs (un ennemi endormi est invisible aujourd'hui : il surgit) ; variante « Les dalles endormies » : petit — une dalle muette ; variante « Le duel sur la pointe des pieds » : petit — une gardienne insensible aux tirs et aux explosions (données), avec un signe qui le montre
- **Variantes** : (a) Le plafond : tout le sol est piégé, on traverse par le haut. (b) L'alarme utile : on la sonne exprès, car la garde vaincue ouvre une seconde alcôve. (c) Le colis : on traverse avec une caisse qui, posée sur une dalle, sonne aussi. (d) Le duel sur la pointe des pieds : une créature que les tirs n'entament pas garde le seul accès au trésor, au milieu des dalles ; on la bat à la lame, sur deux pas de sol sûr, car un recul ou un saut mal retombé réveille toutes les autres. (e) Les dalles endormies : le sol en est couvert, impossible de toutes les éviter ; celles où l'herbe a poussé ne sonnent plus, et la première, seule sur le seuil, le montre sans risque.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Cité des engrenages, Les Galeries de poussière, Le Ciel des épaves. **Pas de sens** : Forge (trop agitée), Lacs (on nage au-dessus), Seuil.
- **Récompense** : clé, coffre. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Le combat est la punition.
- *Vient de* : combat 8.

#### 16. Tenir bon (`tenir_bon`)

Tirer le levier ferme la salle et lance un compte à rebours visible. Il faut survivre jusqu'au bout : esquiver vaut mieux que frapper.

- **Réussi quand** : Le compte s'éteint, les portes et l'alcôve s'ouvrent.
- **Mécaniques** : `lever`, `circuit`, `door`, `enemy`, `laser`, `crumble_platform`, `pressure_plate`
- **À construire** : rien ; variante « Encore un peu » : petit — annuler un événement en attente et afficher le compte du palier suivant
- **Variantes** : (a) La peau de chagrin : les plateformes tombent une à une. (b) Le poste de garde : rester sur une dalle ; chaque absence referme la grille. (c) La pluie de rayons : aucun ennemi, des lasers qui s'allument l'un après l'autre. (d) Encore un peu : à chaque palier tenu, une grille de plus s'ouvre et la salle durcit ; un second levier arrête tout quand on veut, et l'on garde ce qui est déjà ouvert. (e) La bête épargnée : une seule créature, et une lampe qui ne brille que tant qu'elle vit ; il faut la laisser debout jusqu'au bout du compte, la frapper à mort oblige à tout relancer.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, Les Cavernes de cristal. **Pas de sens** : Seuil, Archipel, Ciel.
- **Récompense** : clé, coffre en fer, éclats. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : La victoire vient du temps, pas du nombre de créatures vaincues.
- *Vient de* : combat 14.

#### 17. Le champion (`champion`)

Affronter une seule créature hors norme, avec un nom et une barre. On apprend sa défense particulière, puis on l'exploite.

- **Réussi quand** : La grille s'ouvre sur une clé d'argent ; le champion ne revient jamais.
- **Mécaniques** : `enemy`, `combat_zone`, `door`, `om_objet`, `om_coffre`, `solid`, `oneway`
- **À construire** : petit : une créature-champion par région (données et dessins), rien dans le moteur ; un test à élargir, qui compte aujourd'hui un seul boss par région ; variante « Le renvoyeur » : petit — une défense qui n'accepte que les tirs renvoyés ; variante « Le repousseur » : petit — tirs et explosions refusés par ses données, avec un signe qui le montre ; pour les autres champions, dire si les tirs portent : Nova tire dès la troisième salle
- **Variantes** : (a) L'écorcé : une armure à casser, passer derrière lui. (b) La garde de face : tourner plus vite qu'il ne se retourne. (c) Le rôdeur : sa ronde traverse deux ou trois salles ; on choisit où l'affronter, ou on passe dans son dos. (d) Le renvoyeur : la lame glisse sur sa carapace ; seuls ses propres tirs, renvoyés d'un coup au bon moment, l'entament. (e) Le repousseur : son souffle éteint les tirs et tient Nova à distance, au sol on n'avance presque plus ; il faut grimper et se laisser tomber sur lui quand sa ronde le mène sous la corniche.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Seuil.
- **Récompense** : clé d'argent ou coffre en fer. **Durée** : 4 min. **Fréquence** : rare. **Tension** : 3.
- **Ce qui le distingue** : Une seule phase, une seule idée ; toujours plus petit que le gardien de la région.
- *Vient de* : combat 3 + 4.

#### 18. La tête de la meute (`meute`)

Un groupe est invincible, ou se renouvelle sans fin, tant qu'une cible précise tient debout. On la repère, puis on perce jusqu'à elle.

- **Réussi quand** : La cible tombe, le reste s'écroule ou fuit ; la sortie ne dépend que d'elle.
- **Mécaniques** : `enemy`, `door`, `circuit`, `combat_zone`, `solid`
- **À construire** : petit : trois rôles de créature par région (chef, nid, jumeaux) ; le moteur sait déjà les jouer, aucune créature livrée ne s'en sert ; variante « Le fil du totem » : petit — une créature protégée et son totem, un rôle de plus ; variante « Le chef colérique » : petit — un signe visible qui annonce la colère de sa bande
- **Variantes** : (a) Le chef en retrait : passer par-dessus la mêlée pour l'atteindre. (b) Le nid : une source fait naître des créatures sans fin ; les combattre ne sert à rien, il faut la détruire. (c) Les jumeaux : l'un relève l'autre ; les user ensemble, les achever à quelques secondes d'écart. (d) Le fil du totem : un rayon protège toute la bande et file à travers la paroi ; on quitte la mêlée pour le suivre jusqu'au totem, dans une galerie voisine, puis on revient finir le travail. (e) Le chef colérique : sa chute ouvre la sortie mais rend sa meute furieuse ; le viser d'abord et courir vers la porte, ou éclaircir les rangs avant de le toucher.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil.
- **Récompense** : éclats, coffre en bois. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : La question est « qui d'abord ? », pas « où me placer ? ».
- *Vient de* : combat 5 + 10 + 11.

#### 19. Le fuyard (`fuyard`)

Une créature craintive porte le trésor et s'éloigne dès qu'elle voit Nova. On la rabat vers un cul-de-sac ou on lui coupe la route par le haut.

- **Réussi quand** : Elle tombe, la grille du trésor s'ouvre.
- **Mécaniques** : `enemy`, `door`, `lever`, `circuit`, `solid`, `oneway`
- **À construire** : petit : une créature craintive par région (fuite de 480 px au plus, déjà dans le moteur) ; variante « De terrasse en terrasse » : petit — une version sauteuse de la craintive et un essai scripté ; toutes les craintives refusent les tirs et les explosions (données), avec un signe qui le montre : Nova tire dès la troisième salle, et la poursuite n'existerait plus
- **Variantes** : (a) La souricière : fermer deux portes au levier avant de l'approcher. (b) Le terrier : elle se téléporte, il faut viser l'endroit où elle arrive. (c) La troupe : trois fuyards, un seul porte la clé. (d) Se faire oublier : approchée, elle file, et les tirs glissent sur elle ; hors de sa vue, elle finit par revenir à son nid. On se perche au-dessus, derrière un rebord qui la cache, on attend, et l'on tombe sur elle à son retour. (e) De terrasse en terrasse : les tirs glissent sur elle ; elle bondit toujours à l'opposé de Nova et ne sait que descendre. Toutes les marches mènent à la fosse, mais les unes tout droit, les autres par un long détour : on choisit de quel côté se montrer.
- **Régions** : Les Racines suspendues, Les Sables creux, Le Ciel des épaves. **Pas de sens** : Seuil, Conduits (étroits), Forge, Cité.
- **Récompense** : éclats en nombre, parfois une clé. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : C'est Nova qui fait peur : aucun danger, tout est dans la trajectoire.
- *Vient de* : combat 6.

#### 20. Celle qui te suit (`ombre_suiveuse`)

Une ombre refait exactement le chemin de Nova, une seconde et demie derrière elle. Ni s'arrêter ni revenir sur ses pas : on dessine une boucle propre en touchant les dalles de la salle.

- **Réussi quand** : La dernière dalle ouvre la sortie et l'ombre se dissipe.
- **Mécaniques** : `enemy`, `pressure_plate`, `circuit`, `door`, `moving_platform`
- **À construire** : petit : une seule créature-ombre, réutilisable partout (la mécanique `shadow` existe, jamais livrée)
- **Variantes** : (a) Le cul-de-sac : il faut prévoir sa boucle avant d'y entrer. (b) L'ombre fragile : se retourner au bon moment et la frapper. (c) Deux retards : une ombre à une seconde, une autre à trois. (d) Le carrefour : les trois branches de la salle se rejoignent en un seul point ; on recoupe forcément sa propre trace, et il faut passer juste avant l'ombre ou juste après elle. (e) Le quai : la dernière dalle est de l'autre côté du vide, et la plateforme qui y mène n'est pas pressée ; l'attendre sans jamais rester en place, en petites boucles qui ne se touchent pas.
- **Régions** : La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, Le Cœur de l'Outremonde. **Pas de sens** : Lacs, Conduits (pas de boucle), Seuil.
- **Récompense** : clé de cristal, fragment de réceptacle. **Durée** : 2 min. **Fréquence** : rare. **Tension** : 2.
- **Ce qui le distingue** : L'adversaire est ton propre trajet ; dans « À deux avec soi-même », ce double aide.
- *Vient de* : combat 9.

### Énigmes

#### 21. Les portes en bascule (`portes_en_bascule`)

Chaque levier ouvre certaines portes et en ferme d'autres. Trouver la combinaison qui ouvre le chemin du trésor, en allant et venant.

- **Réussi quand** : Toutes les portes du chemin sont ouvertes en même temps ; le coffre est au bout.
- **Mécaniques** : `lever`, `door`, `solid`, `oneway`, `moving_platform`, `laser`
- **À construire** : rien (le générateur essaie toutes les positions et ne garde que ce qui se résout en trois coups ou plus)
- **Variantes** : (a) Tout sous les yeux : trois leviers, quatre portes, une seule salle. (b) Le levier enfermé : un levier est derrière une porte qu'il faut d'abord ouvrir. (c) Ponts et rayons : les leviers lancent des plateformes et coupent des lasers au lieu d'ouvrir. (d) Les portes lointaines : les leviers sont en bas, les portes à l'étage, hors de vue ; on tire, on monte voir ce qui a bougé, et on dresse soi-même la liste de ce que chacun commande. (e) Les portes couchées : à plat, une porte fermée est un plancher et une porte ouverte un trou ; le levier qui ouvre la voie du haut retire le sol du bas.
- **Régions** : Les Racines suspendues, Les Conduits, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, Les Cavernes de cristal. **Pas de sens** : Seuil, Archipel et Ciel (trop ouverts), Sables.
- **Récompense** : clé d'argent ou coffre. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : On raisonne sur des causes et des effets.
- *Vient de* : énigmes 2.

#### 22. Le code des cristaux (`code_des_cristaux`)

Un indice est donné par le décor : cristaux allumés, hauteurs, nombre de fleurs. On le cherche, on le comprend, puis on le recopie avec des leviers ou des dalles.

- **Réussi quand** : Une grille s'ouvre par étape juste ; la dernière libère le trésor.
- **Mécaniques** : `lever`, `pressure_plate`, `circuit`, `door`, `key_door`, `decor`, `light`
- **À construire** : rien (l'ordre imposé se fait par assemblage de circuits et de grilles : à éprouver en premier)
- **Variantes** : (a) Le miroir : la moitié gauche de la salle est le modèle, la droite est à remettre en symétrie. (b) L'ordre des cloches : quatre dalles à fouler dans le bon ordre. (c) L'indice ailleurs : la fresque est dans la salle voisine, il faut s'en souvenir. (d) Le faux modèle : deux fresques se contredisent ; l'une se trompe sur un détail de la salle que l'on a sous les yeux, et c'est l'autre qu'il faut recopier. (e) La traduction : la fresque parle en fleurs, les leviers sont rangés par hauteur ; un exemple déjà résolu, dans un coin, dit quelle fleur vaut quelle hauteur.
- **Régions** : Les Racines suspendues, Les Jardins à l'envers, Les Cavernes de cristal. **Pas de sens** : Forge (pas le temps de lire), Seuil, Archipel.
- **Récompense** : fragment de réceptacle, clé de cristal. **Durée** : 3 min. **Fréquence** : rare. **Tension** : 1.
- **Ce qui le distingue** : On observe et on recopie ; les portes en bascule, elles, se déduisent.
- *Vient de* : énigmes 3 + 9.

#### 23. La caisse porteuse (`caisse_porteuse`)

Soulever une caisse, la porter, la lancer, et la poser là où elle sert : sur une dalle, comme marche, ou devant un rayon.

- **Réussi quand** : La dalle reste enfoncée, la porte reste ouverte, Nova passe.
- **Mécaniques** : `carry_block`, `pressure_plate`, `door`, `laser`, `balance`, `circuit`
- **À construire** : rien ; petit pour un vrai bouton « remettre la caisse » : transmettre l'action `reset` (elle existe, les événements ne la passent pas) ; variante « Le puits qui rend » : petit — un signe visible qui relie le fond du puits au socle
- **Variantes** : (a) Une caisse, deux dalles : tenir l'une soi-même, l'autre avec la caisse, dans le bon ordre. (b) Le bouclier : la caisse coupe le rayon d'un laser et ouvre un couloir. (c) Le contrepoids : charger un plateau de la balance pour monter sur l'autre. (d) La mise qui rapporte : la première caisse ouvre l'alcôve d'une deuxième, les deux ensemble en ouvrent une troisième ; une caisse reprise referme ce qu'elle tenait, il faut trouver lesquelles laisser. (e) Le puits qui rend : jetée au fond du puits, la caisse reparaît sur son socle, de l'autre côté de la grille ; la perdre exprès est la seule façon de peser là-bas depuis ici.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Galeries de poussière, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Archipel (la caisse ignore la gravité des lunes), Jardins, Seuil.
- **Récompense** : clé, coffre. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : Le seul type où l'on transporte un poids et où sa place est la réponse. Avec l'Hélicoptère, la caisse se portera au crochet.
- *Vient de* : énigmes 4.

#### 24. La longue mèche (`longue_meche`)

Une bombe posée s'allume quand Nova la touche. Choisir laquelle allumer pour ouvrir le mur fissuré, puis s'écarter à temps.

- **Réussi quand** : Le mur éclate et découvre une chambre.
- **Mécaniques** : `bomb`, `cracked_wall`, `lever`, `door`, `circuit`, `solid`
- **À construire** : rien ; petit pour que la Bombe du sac brise aussi ces murs (elle ne le fait pas aujourd'hui) ; variante « Une bombe pour deux » : petit — un essai scripté de l'arc du lancer
- **Variantes** : (a) Réaction en chaîne : trois bombes, trois murs, on court derrière les murs qui tombent. (b) À distance : un levier allume une bombe enfermée ; trouver lequel. (c) Le bon mur : une seule fissure sur trois mène au trésor. (d) Le coup double : deux bombes aux mèches inégales ; le coffre ne cède que si elles éclatent ensemble, alors on allume la longue, on court à la courte et on compte. (e) Une bombe pour deux : aucune bombe posée ici, il faut en lancer une de son sac ; deux fissures se touchent presque, et bien placée elle ouvre les deux, sinon il en coûtera une seconde.
- **Régions** : Les Conduits, La Forge noyée, Les Cavernes de cristal. **Pas de sens** : Lacs, Archipel, Seuil.
- **Récompense** : coffre, bombes pour le sac. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Une action à préparer, sans retour en arrière immédiat, puis une fuite courte.
- *Vient de* : énigmes 7.

#### 25. Le dédale des tuyaux (`dedale_tuyaux`)

La salle est coupée en compartiments fermés, reliés seulement par des tuyaux. On dresse la carte dans sa tête pour atteindre celui du trésor.

- **Réussi quand** : Nova sort dans le bon compartiment ; un tuyau ramène toujours au début.
- **Mécaniques** : `pipe`, `portal`, `solid`, `door`, `lever`, `decor`, `light`
- **À construire** : rien ; variante « L'écheveau » : petit — un décor de tuyau de fond tracé d'après les vrais liens
- **Variantes** : (a) Tuyaux muets : tous pareils, on apprend en essayant. (b) Portails de couleur : les couleurs disent les paires, il faut entrer avec le bon élan. (c) Le tuyau condamné : sa grille s'ouvre depuis un autre compartiment. (d) L'écheveau : le trajet de chaque tuyau est dessiné sur le mur du fond, tout emmêlé ; on le suit des yeux avant d'entrer, et l'on choisit la bonne bouche du premier coup. (e) Le tuyau tourniquet : un tuyau marqué d'une lumière bascule la grille du trésor à chaque passage ; le chemin le plus court arrive devant une grille fermée, il faut un détour pour y repasser une fois de plus.
- **Régions** : Les Conduits, L'Archipel des lunes, Les Cavernes de cristal. **Pas de sens** : Lacs (on n'entre dans un tuyau que debout), Seuil.
- **Récompense** : coffre, clé. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : On s'oriente ; presque aucun saut difficile.
- *Vient de* : énigmes 8.

#### 26. Rouge ou bleu (`rouge_ou_bleu`)

Toucher le cristal échange deux mondes : les blocs rouges se vident quand les bleus se remplissent. On choisit quand basculer pour avoir un sol devant soi.

- **Réussi quand** : Nova atteint le trésor en ayant basculé au bon endroit.
- **Mécaniques** : `color_block`, `color_switch`, `carry_block`, `pressure_plate`, `door`
- **À construire** : petit : limiter la bascule à la salle (aujourd'hui elle retourne tous les blocs du monde entier)
- **Variantes** : (a) Deux étages : le cristal du bas prépare le haut. (b) Bascule en vol : le cristal est au milieu du saut, on atterrit sur ce qui n'existait pas. (c) La cage : la bascule ouvre devant et ferme derrière. (d) Les cristaux encombrants : il y en a partout sur la route et chaque contact retourne la salle ; on se faufile entre eux et on ne touche que ceux qui tombent bien. (e) L'écluse à caisse : une caisse repose sur les blocs d'un puits ; chaque bascule la fait tomber d'un étage, et il faut l'arrêter à hauteur de la dalle sans se couper sa propre route.
- **Régions** : La Cité des engrenages, Les Jardins à l'envers, Les Cavernes de cristal. **Pas de sens** : Seuil, Racines, Ciel.
- **Récompense** : coffre, éclats. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Un seul interrupteur change toute la salle, souvent en plein saut.
- *Vient de* : énigmes 11.

#### 27. À deux avec soi-même (`echo_de_soi`)

La salle repart en arrière toutes les dix à quinze secondes et un écho de Nova rejoue ce qu'elle vient de faire. Elle tient d'abord la dalle pour l'écho, puis passe la porte pendant que l'écho la tient.

- **Réussi quand** : Elle franchit la porte que son écho lui ouvre.
- **Mécaniques** : `time_loop`, `nova_echo`, `pressure_plate`, `lever`, `door`
- **À construire** : rien (déjà utilisé dans un raid ; l'écho ne sait ni utiliser un pouvoir ni porter une caisse)
- **Variantes** : (a) Tenir la porte : une dalle, une porte. (b) Double dalle : Nova et l'écho sur deux dalles en même temps. (c) Le relais : l'écho tire le levier lointain pendant que Nova attend à la porte. (d) La partition : l'écho doit tenir une dalle, puis courir à la suivante ; on joue d'abord ses deux rôles, en laissant à la Nova d'après le temps de franchir chaque porte. (e) Le même geste ailleurs : l'écho répète les gestes, pas le chemin ; on marche sur une trappe fermée, puis au tour suivant on l'ouvre devant lui, et il tombe sur la dalle enfermée dessous.
- **Régions** : La Cité des engrenages, Les Galeries de poussière, Le Cœur de l'Outremonde. **Pas de sens** : Racines (trop tôt), Archipel, Lacs, Seuil.
- **Récompense** : fragment de réceptacle, coffre en cristal. **Durée** : 5 min. **Fréquence** : rare. **Tension** : 1.
- **Ce qui le distingue** : Le joueur planifie ses propres gestes.
- *Vient de* : énigmes 12.

#### 28. L'eau à la bonne hauteur (`eau_a_regler`)

Des leviers montent et baissent l'eau. Haute, elle porte Nova vers les corniches ; basse, elle découvre les passages du fond : on visite la salle dans ses deux états.

- **Réussi quand** : La porte du fond est ouverte et l'eau au niveau voulu.
- **Mécaniques** : `tide`, `liquid`, `lever`, `door`, `current`, `circuit`
- **À construire** : rien (marée jamais livrée : une salle d'essai d'abord ; ni souffle ni noyade dans le moteur) ; variante « Les salles jumelles » : petit — poser les deux salles ensemble, avec un signe qui montre quelle eau chaque levier règle ; variante « Où l'eau s'arrête » : petit — le calcul du bassin rempli d'après les vannes et le filet d'eau dessiné
- **Variantes** : (a) L'ascenseur : le bon levier est noyé, il faut nager jusqu'à lui et se poser au fond. (b) Deux bassins : un levier vide l'un et remplit l'autre. (c) Le gué de lave : baisser la lave découvre un passage ; jamais sans prévenir. (d) Les salles jumelles : le levier d'ici règle l'eau d'à côté, celui d'à côté règle l'eau d'ici ; on traverse chaque salle dans l'état qu'on lui a laissé depuis l'autre. (e) Où l'eau s'arrête : elle entre par le haut et dévale de bassin en bassin jusqu'à la première vanne fermée ; ce bassin-là se remplit, tous ceux d'en dessous restent à sec. On cherche dans quel ordre ouvrir et fermer les vannes pour monter de l'un à l'autre.
- **Régions** : Les Conduits, La Forge noyée, Les Lacs du dessous, Le Cœur de l'Outremonde. **Pas de sens** : Ciel, Archipel, Seuil.
- **Récompense** : coffre, cœur. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : On change la hauteur du monde, pas des portes.
- *Vient de* : énigmes 13 + exploration 14 (eau haute, eau basse).

### Secrets

#### 29. Le trésor sous verre (`tresor_sous_verre`)

Nova voit un trésor qu'elle ne peut pas encore prendre et lit ce qui lui manque. Son geste : retenir l'endroit, aller chercher la réponse ailleurs, revenir.

- **Réussi quand** : La barrière cède, le trésor est pris et ne revient pas.
- **Mécaniques** : `power_gate`, `grapple_point`, `updraft`, `om_coffre`, `heart_container`, `color_key`, `key_door`, `sign`, `light`, `solid`, `oneway`, `moving_platform`, `lever`, `decor`
- **À construire** : rien ; pour la clé de couleur, quatre grilles au plus dans tout le monde tant qu'une clé ouvre partout (petit : la limiter à sa région) ; variante « Le câble à suivre » : petit — un câble dessiné d'une salle à l'autre ; la nacelle relancée est gardée par la mémoire des salles
- **Variantes** : (a) La serrure à pouvoir : le symbole du pouvoir manquant flotte sur la barrière. (b) La clé d'à côté : la clé est deux ou trois salles plus loin, au bout d'une boucle. (c) Deux coffres, une clé : les tablettes disent ce qu'ils contiennent, on choisit, et on reviendra pour l'autre. (d) L'autre entrée : ni serrure ni symbole ; derrière le verre, une ouverture au plafond montre que la cage se rejoint d'ailleurs, et c'est sur la carte qu'on cherche de quelle salle. (e) Le câble à suivre : la nacelle qui mènerait au trésor est arrêtée ; son câble court au mur et passe dans la salle voisine. On le suit de salle en salle jusqu'au levier qui la relance.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Cœur (rien ne vient après).
- **Récompense** : coffre, cœur, fragment de réceptacle. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : La solution n'est jamais dans la salle : c'est lui qui fait revenir.
- *Vient de* : énigmes 1 + 5, exploration 5.

#### 30. Le mur qui ment (`mur_qui_ment`)

La salle paraît vide ou sans issue. On cherche ce qui cloche, et on traverse le bon mur.

- **Réussi quand** : Le mur devient transparent, le message de secret s'affiche.
- **Mécaniques** : `solid`, `secret_area`, `sign`, `light`, `decor`, `shard`, `hit_block`, `pipe`, `enemy`
- **À construire** : rien (petit au générateur : poser d'abord la cache, puis écrire la phrase d'après ce qui existe vraiment)
- **Variantes** : (a) La trace : un éclat à moitié pris dans la pierre, une lumière sans source. (b) L'intrus : quatre alcôves semblables, une seule diffère. (c) La phrase lue ailleurs : trois tablettes dans trois salles, chacune nomme la suivante. (d) Le passeur : à chaque ronde, une créature s'enfonce dans la pierre et en ressort ; on la laisse vivre, on suit sa route des yeux, puis on passe où elle passe. (e) L'étage trop court : deux couloirs l'un sur l'autre portent les mêmes lampes à la même distance ; celui du bas s'arrête deux lampes plus tôt, et le reste est derrière le mur.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Les Cavernes de cristal. **Pas de sens** : Ciel (peu de murs).
- **Récompense** : cœur, clé de cristal, éclats. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : Aucun mécanisme : on regarde.
- *Vient de* : énigmes 6 + exploration 13.

#### 31. Les lueurs perdues (`lueurs_perdues`)

La salle est noire. On avance de lueur en lueur et on la rallume morceau par morceau pour voir où aller.

- **Réussi quand** : Le dernier levier révèle la traînée qui mène au trésor.
- **Mécaniques** : `dark_zone`, `light`, `lever`, `energy_orb`, `laser`, `checkpoint`, `enemy`, `decor`, `solid`
- **À construire** : rien ; petit pour une vraie lampe qui s'allume, moyen pour la Lanterne portée
- **Variantes** : (a) La traînée : chaque levier montre la suite du chemin. (b) Le balayage : la seule lumière est un laser qui clignote ; mémoriser pendant l'éclair, avancer pendant le noir. (c) Les yeux : certaines lueurs sont des créatures. (d) Le ciel troué : des centaines de points brillent au fond du noir ; là où il en manque, il y a de la pierre. On lit les formes sombres pour deviner le sol, les murs et l'ouverture. (e) Semer sa route : des carrefours tous pareils dans le noir, un levier à chacun ; tiré, sa lueur passe de l'orange au turquoise, et c'est Nova qui marque où elle est déjà passée.
- **Régions** : Les Conduits, Les Sables creux, Les Galeries de poussière. **Pas de sens** : Ciel, Seuil, Forge (trop de lueurs).
- **Récompense** : éclats, clé. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : C'est l'information qui manque, pas le chemin ; jamais de chute mortelle dans le noir.
- *Vient de* : énigmes 10 + parcours 13a.

### Exploration et repos

#### 32. La halte (`halte`)

Nova souffle, se soigne, regarde et choisit la suite. Aucun danger dans la salle.

- **Réussi quand** : Aucune : simple passage ; la balise s'allume.
- **Mécaniques** : `checkpoint`, `health_orb`, `sign`, `light`, `emitter`, `lever`, `door`, `ladder`, `moving_platform`, `enemy`
- **À construire** : rien
- **Variantes** : (a) La clairière : une balise au bord du chemin. (b) La croisée : trois ou quatre sorties qui disent ce qu'elles promettent ; un levier ouvre une route et ferme l'autre. (c) Le belvédère : on grimpe à une longue-vue ; l'image part vers un lieu encore hors d'atteinte, puis revient. (d) Le banc d'essai : à côté de la balise, la mécanique des salles suivantes est là, seule, sans pics ni vide ; on la touche, on la dérègle, on recommence autant qu'on veut, ou l'on passe son chemin. (e) L'affût : derrière une grille du sol au plafond, une créature encore inconnue tourne, charge et bute ; on étudie ses coups à l'abri avant de la croiser en face.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : aucune.
- **Récompense** : soin, balise, un renseignement vrai. **Durée** : 1 min. **Fréquence** : courant. **Tension** : 0.
- **Ce qui le distingue** : Seule salle sans rien à réussir.
- *Vient de* : exploration 1 + 3 + 4.

#### 33. L'étal (`etal`)

Dépenser sa bourse et comparer ce qu'on peut porter : clé, fiole, bombe ou rien.

- **Réussi quand** : L'achat lui-même.
- **Mécaniques** : `om_marchand`, `sign`, `door`, `enemy`, `circuit`
- **À construire** : rien pour un autre étal de Lumen ; petit par boutique nouvelle (articles et dessin) ; moyen pour le Marchand errant ; variante « L'ardoise » : petit — une dette gardée dans la sauvegarde et un achat à crédit ; variante « Le troc » : petit — un prix en objets du sac
- **Variantes** : (a) L'étal fixe : au bout d'un détour, jamais loin d'une balise. (b) Le marchand assiégé : battre les créatures relève sa grille. (c) Le Marchand errant (plus tard) : le trouver est le jeu. (d) L'ardoise : la bourse est trop courte, Lumen avance quand même un article ; tant qu'on ne l'a pas remboursé, plus aucun étal ne vend. (e) Le troc : ici Lumen ne veut pas d'éclats mais un objet du sac ; il montre ce qu'il cherche et ce qu'il donne en échange, et l'on décide de quoi l'on accepte de se passer.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Cœur.
- **Récompense** : ce qu'on achète. **Durée** : 2 min. **Fréquence** : rare. **Tension** : 0.
- **Ce qui le distingue** : Seule salle où l'on dépense.
- *Vient de* : exploration 2.

#### 34. Le passage retour (`passage_retour`)

Nova arrive par l'autre côté d'un mur déjà vu, le reconnaît et ouvre un raccourci vers une balise.

- **Réussi quand** : Elle ressort dans une salle connue.
- **Mécaniques** : `pipe`, `door`, `lever`, `zipline`, `moving_platform`, `portal`, `carry_block`, `pressure_plate`, `push_block`, `solid`, `cracked_wall`, `light`
- **À construire** : rien pour le toboggan (un tuyau sans lien est déjà un sens unique) ; moyen pour une porte qui reste ouverte : la mémoire des salles ; variante « La marche tombée » : petit — une dalle qui ne sent que le bloc, et la marche déjà posée au chargement ; variante « Trois fentes » : petit — la Bombe du sac, et elle seule, sur les murs fissurés ; une caméra qui déborde sur les salles voisines ; chaque mur retenu à part
- **Variantes** : (a) Le toboggan : tuyau ou tyrolienne, retour seulement. (b) La grille : un levier du côté intérieur l'ouvre dans les deux sens. (c) La porte jumelle : apporter une caisse au socle réveille un portail vers une salle lointaine. (d) La marche tombée : Nova débouche sur la corniche qu'elle n'atteignait pas d'en bas ; elle y pousse un bloc dans le vide, et il devient la marche qui manquait. (e) Trois fentes : trois murs fissurés laissent chacun voir un morceau d'une salle déjà visitée ; on reconnaît laquelle est derrière, et l'on dépense sa bombe sur le raccourci le plus utile.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : aucune.
- **Récompense** : le raccourci. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : Il change la carte, pas la salle.
- *Vient de* : exploration 8 + 9.

#### 35. Le chantier abandonné (`chantier`)

Apporter des matériaux et remettre un lieu en état : la salle change pour toujours. On revient avec ce qu'il faut.

- **Réussi quand** : Le pont, la fontaine ou le logis est réparé et sert.
- **Mécaniques** : `sign`, `door`, `moving_platform`, `om_marchand`, `crumble_platform`, `solid`
- **À construire** : moyen, après la base : un objet du monde qui prend N objets du sac, et la mémoire des salles ; variante « Un seul bras » : petit — deux fins retenues par la mémoire des salles
- **Variantes** : (a) Le pont : il ouvre une branche. (b) La fontaine : la salle devient une halte. (c) Le logis : son occupant part tenir boutique au Seuil. (d) Un seul bras : le lot de matériaux ne répare qu'un côté à la fois, la nacelle qui monte ou la passerelle qui traverse ; on voit où mènent les deux, on choisit laquelle d'abord. (e) Le rafistolage : quelques planches suffisent pour une passerelle qui cède derrière Nova, à refaire à chaque visite ; le compte entier donne un pont pour toujours.
- **Régions** : Le Seuil, La Forge noyée, Le Ciel des épaves. **Pas de sens** : Cœur.
- **Récompense** : la salle transformée, un plan. **Durée** : 3 min. **Fréquence** : rare. **Tension** : 0.
- **Ce qui le distingue** : Seule salle où l'on donne.
- *Vient de* : exploration 10.

### Défis facultatifs

#### 36. La constellation (`constellation`)

Toucher les étoiles de la salle ; chacune allume une lampe au-dessus de la porte. On trace un parcours qui passe partout.

- **Réussi quand** : Le compte est bon, la porte s'ouvre.
- **Mécaniques** : `energy_orb`, `circuit`, `door`, `crumble_platform`, `bud`, `light`, `vanish_floor`
- **À construire** : rien (des orbes d'énergie, jamais des éclats : un éclat déjà pris ne revient pas et bloquerait la porte) ; variante « D'un seul trait » : petit — remise à zéro du compte des étoiles ; variante « La figure sur la porte » : petit — un beau dessin d'étoile (un circuit à une entrée sert déjà de lampe)
- **Variantes** : (a) Cinq sur huit : on choisit les étoiles les moins chères. (b) Le fil : une seule est visible, chacune fait paraître la suivante, jusqu'à une cache. (c) L'éclosion : elles sont sur des fleurs qui s'ouvrent à l'approche et se referment. (d) D'un seul trait : le sol s'efface derrière Nova ; dessiner d'avance la ligne qui passe par toutes les étoiles sans jamais repasser. (e) La figure sur la porte : les lampes y sont placées comme les étoiles dans la salle ; quand toutes celles qu'on voit sont prises, la dernière lampe éteinte dit où se cache celle qui manque.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Seuil (sauf un jeu d'accueil).
- **Récompense** : clé, éclats ou raccourci. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : But complet, sans chrono et sans déduction : la salle calme des défis.
- *Vient de* : exploration 6 + 7, parcours 13.

#### 37. Les trois grilles (`trois_grilles`)

Un levier ouvre trois grilles au bout du parcours ; elles se referment l'une après l'autre. On recommence pour mieux faire.

- **Réussi quand** : La grille atteinte est la médaille : bronze, argent ou or, chacune avec sa récompense gardée.
- **Mécaniques** : `lever`, `door`, `conveyor`, `boost_pad`, `energy_orb`, `circuit`, `crumble_platform`, `carry_block`, `pressure_plate`
- **À construire** : rien pour jouer ; moyen pour garder et montrer la médaille : la mémoire des salles ; variante « À l'heure juste » : petit — un cadran par grille ; annuler un événement en attente, pour recommencer sans attendre la fin
- **Variantes** : (a) La course : aller vite, proprement. (b) La cueillette : toucher toutes les étoiles avant la fermeture, dans l'ordre qu'on veut. (c) L'aller-retour : le levier est au fond, le chemin du retour n'est pas celui de l'aller. (d) À l'heure juste : chaque grille ne s'ouvre qu'un instant, à l'heure que montre le cadran posé au-dessus ; le sol cède devant elle et les appuis sûrs sont rares. On choisit sur lequel laisser passer le temps, pour se lancer ni trop tôt ni trop tard. (e) Le témoin : une grille ne s'ouvre que si l'on pose une caisse sur sa dalle avant la fin ; la lancer devant soi fait gagner du temps, la rater en fait perdre.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Seuil.
- **Récompense** : bronze 5 éclats, argent une clé, or un fragment de réceptacle. **Durée** : 4 min. **Fréquence** : rare. **Tension** : 3.
- **Ce qui le distingue** : La seule salle qu'on refait pour le plaisir ; toujours facultative.
- *Vient de* : exploration 11.

#### 38. L'épreuve du pouvoir (`epreuve_du_pouvoir`)

Un parcours pensé pour un seul pouvoir, celui de la région. Le geste est répété, varié, puis combiné au saut.

- **Réussi quand** : La porte du fond s'ouvre, le trésor est derrière.
- **Mécaniques** : `power_unlock`, `power_gate`, `grapple_point`, `updraft`, `receptor`, `door`, `circuit`, `solid`, `oneway`
- **À construire** : rien ; un tracé à écrire par pouvoir (petit chacun)
- **Variantes** : (a) La leçon : juste après le sanctuaire, trois passages sans danger. (b) Sans toucher terre : le pouvoir enchaîné, avec la règle du sol interdit. (c) Le détournement : le pouvoir sert à autre chose que son usage évident. (d) Le geste retenu : à pleine portée, le pouvoir emmène trop loin ; l'écourter, en lâchant l'ancre plus tôt, en repliant les ailes ou en butant contre un pilier, pour se poser sur l'appui d'avant. (e) Un seul par saut : le pouvoir ne revient qu'en touchant un appui ; trois obstacles le réclament, et l'on cherche lesquels passer d'un simple saut pour le garder à celui qui n'en laisse pas le choix.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil.
- **Récompense** : coffre de fer ou de cristal, éclats pour la leçon. **Durée** : 4 min. **Fréquence** : rare. **Tension** : 2.
- **Ce qui le distingue** : Si la salle se passe sans le pouvoir, ce n'est pas ce type.
- *Vient de* : parcours 14.

### Salles uniques

#### 39. Le grand repère (`grand_repere`)

Découvrir une salle dessinée à la main, unique au monde, et y faire la chose qu'on ne fait que là.

- **Réussi quand** : Le lieu répond : il s'ouvre, s'éteint ou se met en marche.
- **Mécaniques** : `flash_vine`, `clock_hand`, `hour_clock`, `tide`, `mini_planet`, `liquid`, `lever`, `door`, `pressure_plate`, `current`, `solid`
- **À construire** : rien pour une salle d'une ou deux cases de large ; moyen (une fois) pour les salles hautes ; une fonction écrite à la main par salle ; variante « Conduits, le grand orgue » : petit — un `current` qu'on allume et qu'on éteint
- **Variantes** : (a) Racines, l'arbre creux : le grimper de l'intérieur. (b) Cité, la grande horloge : passer sur les aiguilles à la bonne heure. (c) Lacs, le barrage : vider le lac pour visiter le fond. (d) Forge, le grand moule : des vannes envoient la coulée dans l'un des moules ; refroidie, elle donne un pont, une marche ou une échelle, mais il n'y a du métal que pour une pièce à la fois. (e) Conduits, le grand orgue : chaque dalle du clavier fait souffler son tuyau quelques secondes ; on court la phrase dans l'ordre qui laisse assez d'air pour monter de colonne en colonne.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : aucune.
- **Récompense** : relique ou réceptacle. **Durée** : 7 min. **Fréquence** : unique. **Tension** : 2.
- **Ce qui le distingue** : Jamais tiré au hasard : c'est de lui qu'on dit « près de l'horloge ».
- *Vient de* : exploration 12.

#### 40. L'antre du gardien (`antre_du_gardien`)

Affronter le gardien de la région dans une arène faite pour lui. On apprend ses attaques, puis on s'en sert.

- **Réussi quand** : Le gardien est vaincu pour toujours ; sa récompense paraît.
- **Mécaniques** : `combat_zone`, `enemy`, `door`, `heart_container`, `camera_zone`, `lever`
- **À construire** : rien pour l'arène fermée (déjà livrée aux Racines) ; un gardien et son arène par région ; variante « Le marché » : petit — une action d'événement qui retire une attaque, et un signe qui dit laquelle ; variante « Celui qui apprend » : petit — une résistance par sorte de coup, qui monte à chaque usage et retombe lentement, montrée par une couleur et un signe
- **Variantes** : (a) L'arène fermée : celle des Racines, livrée. (b) L'arène à étages : le gardien change de niveau, il faut le suivre. (c) Le terrain est l'arme : la mécanique de la région sert à le découvrir. (d) Le marché : trois leviers devant la porte ; chacun retire une attaque au gardien et un abri à l'arène. On règle le combat avant d'y entrer, et on peut changer d'avis après un échec. (e) Celui qui apprend : plus on répète un coup, plus sa carapace en prend la couleur et moins ce coup porte ; elle ne pâlit que lentement. On use de la lame, des pouvoirs et des objets tour à tour, en gardant tout neuf le plus fort pour l'instant où il se découvre.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil.
- **Récompense** : une forme, un plan ou une clé. **Durée** : 8 min. **Fréquence** : unique. **Tension** : 3.
- **Ce qui le distingue** : Un par région ; seul combat à plusieurs phases.
- *Vient de* : existant (`room_antre`).

#### 41. La tresse (`tresse`)

Deux types déjà connus, venus de deux régions, sont noués dans la même salle : chaque moitié ouvre l'autre. On passe de l'un à l'autre sans arrêt.

- **Réussi quand** : Les deux bouts se rejoignent, la porte centrale s'ouvre.
- **Mécaniques** : `circuit`, `door`, `lever`, `pressure_plate`, `decor`, `moving_platform`, `tide`, `liquid`
- **À construire** : rien de plus que les deux types noués ; chaque tresse est dessinée à la main
- **Variantes** : (a) L'un ouvre l'autre : quatre étapes alternées, une énigme, un parcours, une énigme, un parcours. (b) L'un dans l'autre : régler l'eau pendant qu'on porte une caisse. (c) À rebours : on commence par la fin d'un type qu'on croit connaître. (d) Ce qu'on a vu en courant : la réponse de l'énigme est semée le long du parcours, à des endroits qu'on ne fait que traverser ; et l'énigme résolue change la route du parcours, avec d'autres signes au passage. (e) Ce qui déteint : on commence par la moitié qu'on veut, mais la première finie change l'autre ; l'eau réglée inonde la course, la course finie met en marche les plateformes du bassin.
- **Régions** : Le Cœur de l'Outremonde. **Pas de sens** : tout sauf le Cœur.
- **Récompense** : relique, réceptacle. **Durée** : 6 min. **Fréquence** : rare. **Tension** : 3.
- **Ce qui le distingue** : Seul type qui mêle deux gestes à égalité ; partout ailleurs, un geste commande.
- *Vient de* : nouveau (la règle « deux types mêlés » des énigmes).

### Formes et compagnons

#### 42. Dans la machine (`dans_la_machine`)

En Mini, le décor devient géant : galeries d'une case, sauts plus bas, un coup coûte deux cœurs. On se faufile et on évite tout.

- **Réussi quand** : La sortie est de l'autre côté du mur que Nova normale ne pouvait que regarder.
- **Mécaniques** : `solid`, `pipe`, `gear`, `spikes`, `lever`, `crevice`, `enemy`, `wire`
- **À construire** : petit : la salle elle-même ; la forme Mini est faite, on la gagne en battant L'Aïeule-Racine
- **Variantes** : (a) Les coulisses : la même salle vue de l'intérieur de ses murs. (b) Le mécanisme : débloquer de l'intérieur une machine vue de l'extérieur. (c) Le mauvais moment : reprendre sa taille au bon endroit, pas avant. (d) Le chat et le trou : une grosse créature garde la galerie, percée de fissures où elle ne passe pas ; on l'attire devant l'une, on ressort par l'autre dans son dos. (e) Le fil attrapé en vol : Mini tient sur les fils mais saute trop bas pour les atteindre ; Nova saute assez haut mais passe au travers. On s'élance en Nova et l'on devient Mini juste au-dessus du fil ; trop tôt ou trop tard, on retombe au départ.
- **Régions** : Les Conduits, La Cité des engrenages. **Pas de sens** : première visite des Racines, sinon comme promesse visible.
- **Récompense** : coffre, salle cachée. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Seul type où tout le reste devient trop grand.
- *Vient de* : parcours 15a.

#### 43. La salle ensevelie (`salle_ensevelie`)

En Foreuse, creuser sa propre route dans la terre meuble vers une salle dont on ne voit que des indices. Chaque galerie reste : on dessine le chemin.

- **Réussi quand** : La galerie débouche dans la salle enterrée.
- **Mécaniques** : `solid`, `shard`, `light`, `soft_earth`, `push_block`, `pressure_plate`, `door`, `enemy`, `lever`
- **À construire** : la salle qui donne la Foreuse : la forme et la terre meuble sont dans le moteur, mais aucune salle ne la donne encore ; variante « La route du bloc » : petit — remise à zéro de la salle, terre comprise ; variante « Les voisins du dessous » : petit — un signe visible qui distingue les poches habitées
- **Variantes** : (a) Le sondage : des lueurs sous le sable indiquent où creuser. (b) Ce qui tombe : creuser sous une caisse ou une créature la fait descendre. (c) La terre comptée : on ne peut creuser que tant de cases avant de revenir à l'air. (d) La route du bloc : la Foreuse creuse, puis Nova reprend sa taille et pousse un bloc par la galerie jusqu'à la dalle ; il descend une marche mais ne remonte jamais, la pente doit être juste. (e) Les voisins du dessous : des poches habitées luisent sous le sable ; percer la mauvaise libère ses occupants dans les galeries, qui servent à tout le monde.
- **Régions** : Les Sables creux. **Pas de sens** : toutes les régions sans terre meuble.
- **Récompense** : clé de région, coffre, relique. **Durée** : 5 min. **Fréquence** : courant. **Tension** : 1.
- **Ce qui le distingue** : Le seul type où le joueur fabrique le chemin.
- *Vient de* : nouveau (forme Foreuse de la maquette), repris de parcours 15.

#### 44. La grande casse (`grande_casse`)

En Géante, tout ce qu'on touche se brise, mais on saute peu. On choisit quoi casser pour se garder un escalier.

- **Réussi quand** : Le barrage cède, ou la dernière corniche tient encore.
- **Mécaniques** : `cracked_wall`, `solid`, `enemy`, `push_block`, `current`, `lever`
- **À construire** : gros : la forme Géante ; puis petit : murs et sols fissurés sensibles à son pas ; variante « La bonne colonne » : petit — remise à zéro de la salle, murs fissurés compris ; variante « Le souffle retenu » : petit — un `current` qu'on allume et qu'on éteint
- **Variantes** : (a) L'escalier fragile : casser dans le mauvais ordre coupe la route (tout revient en sortant). (b) Le barrage : ouvrir la voie de l'eau pour la salle d'après. (c) La piétineuse : les créatures fuient, on les pousse là où elles servent. (d) La bonne colonne : des piliers fissurés, serrés l'un contre l'autre, portent des blocs qui tombent tout droit quand on les abat. En Nova, on pousse d'abord les blocs d'un sommet à l'autre ; en Géante, on choisit quels piliers abattre pour que l'escalier se forme au bon endroit. (e) Le souffle retenu : derrière chaque mur fissuré pousse un courant, que l'on voit filtrer par les fentes ; trop lourde pour sauter loin, la Géante libère celui qui la portera au-dessus du vide.
- **Régions** : Les Racines suspendues, La Forge noyée, Les Lacs du dessous. **Pas de sens** : Seuil, Conduits, Archipel.
- **Récompense** : coffre en fer, passage. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : La force est facile, c'est la retenue qui est difficile.
- *Vient de* : parcours 15b.

#### 45. Passer inaperçu (`passer_inapercu`)

En Ombre, avancer lentement sous les yeux des gardes et à travers les grilles, en évitant la lumière. On observe, on attend, on glisse.

- **Réussi quand** : Nova reprend corps de l'autre côté de la grille.
- **Mécaniques** : `light`, `laser`, `enemy`, `door`, `lever`
- **À construire** : gros : la forme Ombre ; plus moyen : un regard des ennemis (aucun champ de vision trouvé dans le moteur) et la lumière qui fait fondre
- **Variantes** : (a) Les îlots de noir : passer d'une ombre à l'autre entre deux balayages. (b) Le détour : les gardes tournent, on choisit derrière lequel marcher. (c) La main vide : l'Ombre ne prend rien ; il faut ouvrir depuis l'intérieur puis revenir en Nova. (d) Se faire voir : Nova se montre exprès au garde pour l'attirer au bout du couloir, puis devient Ombre et glisse dans son dos pendant qu'il cherche. (e) Un garde de moins : trois rondes tiennent la salle et la grille n'en retient qu'une ; on choisit laquelle enfermer, au moment où elle passe dessous, puis on se glisse dans le trou qu'elle laisse.
- **Régions** : La Cité des engrenages, Les Galeries de poussière, Les Cavernes de cristal. **Pas de sens** : Seuil, Racines.
- **Récompense** : clé, coffre de cristal. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : On gagne en étant lent ; « Pas un bruit » se joue sur des dalles, ici sur des regards.
- *Vient de* : parcours 15 (Ombre).

#### 46. Les huit corps (`huit_corps`)

Une salle qu'aucune forme ne traverse seule : on change de corps plusieurs fois, au bon endroit et dans le bon ordre.

- **Réussi quand** : Le dernier passage n'accepte que la forme qu'on a su garder pour la fin.
- **Mécaniques** : `solid`, `liquid`, `current`, `gravity_zone`, `cracked_wall`, `soft_earth`, `push_block`
- **À construire** : gros : les huit formes ; variante « Une fois chacun » : petit — une salle qui éteint une forme sur la roue et les rend toutes en sortant
- **Variantes** : (a) L'enchaînement : une forme par tronçon, sans arrêt. (b) Le choix : deux formes au plus pour toute la salle ; lesquelles ? (c) Le relais : ce qu'une forme ouvre ne reste ouvert que pour la suivante. (d) Une fois chacun : tout corps quitté s'éteint sur la roue jusqu'à la sortie de la salle ; à chaque obstacle, on dépense celui qui manquera le moins plus loin. (e) Trois fois le même couloir : chaque corps y laisse sa trace pour de bon, une galerie creusée, un mur abattu, un bloc déplacé ; on choisit dans quel ordre passer pour que chaque trace serve à la suivante.
- **Régions** : Le Cœur de l'Outremonde. **Pas de sens** : tout sauf le Cœur.
- **Récompense** : relique, morceau de la fin. **Durée** : 7 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : Partout ailleurs une salle attend une forme ; ici elle les attend toutes.
- *Vient de* : nouveau (« Les 8 formes » de la maquette).

#### 47. À quatre pattes (`a_quatre_pattes`)

Demander à son compagnon de rester sur une dalle pendant que Nova passe, ou suivre celui qui a senti quelque chose. Appeler, poster, rappeler.

- **Réussi quand** : La porte tenue par le compagnon laisse passer Nova ; il la rejoint.
- **Mécaniques** : `pressure_plate`, `door`, `solid`, `laser`, `circuit`, `moving_platform`
- **À construire** : moyen, après les compagnons : un ordre « reste / viens » qui passe par les entrées, et le compagnon compté sur une dalle ; variante « L'appel bien placé » : petit — un compagnon qui marche jusqu'à Nova au lieu de reparaître près d'elle
- **Variantes** : (a) La sentinelle : il tient la dalle. (b) Le flair : l'éclaireur montre le bon mur parmi cinq. (c) Le bouclier : il pare le rayon pendant qu'on avance derrière lui. (d) L'appel bien placé : appelé, il vient droit vers Nova et foule tout ce qu'il croise ; on choisit d'où l'appeler pour que sa course passe sur les bonnes dalles et pas sur les autres. (e) Le rappel : posté sur la dalle, il arrête la nacelle ; on le poste quand elle passe à portée, on y monte, puis on le rappelle pour la faire repartir.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil, première visite des Racines.
- **Récompense** : friandise, coffre ; toujours facultatif. **Durée** : 3 min. **Fréquence** : rare. **Tension** : 1.
- **Ce qui le distingue** : Le partenaire obéit tout de suite ; l'écho, lui, répète le passé.
- *Vient de* : énigmes 15.

### Ce qui a été fondu ou écarté

- Fondus parce qu'ils se jouaient pareil : les deux « grand puits » ; mur aux trousses et montée talonnée ; plafond marchable et tête en bas ; ascenseur assiégé et convoi ; chef de meute, nid et jumeaux (« qui d'abord ? ») ; champion et rôdeur ; code des cristaux et ordre des cloches ; fil de lumière et jardin, dans la constellation ; chambre forte et clé d'à côté, dans le trésor sous verre ; jeu de piste, dans le mur qui ment ; aiguillage et belvédère, dans la halte ; porte jumelle, dans le passage retour ; salle à deux visages, répartie entre l'eau, la gravité et le vent.
- Écartés : arène à vagues sur sol fixe (c'est la répétition redoutée), escorte et infiltration sans la forme Ombre (rien dans le moteur), souffle sous l'eau (n'existe pas), dressage de montures (une créature et ses planches par région), pêche et culture.
- Les cinq modèles livrés (sous-bois, racines, épines, champignons, lianes) ne sont **pas** des types : ils deviennent des décors possibles.

## 3. Les règles contre la répétition

Le générateur refuse d'écrire le monde si une seule n'est pas tenue. Les salles déjà livrées ne sont pas jugées, mais comptent comme voisines.

| | Règle | Comment on le vérifie |
|---|---|---|
| 1 | Voisines : jamais deux salles du même type à deux passages ou moins l'une de l'autre (comptés en portes du monde, pas en cases). | parcours en largeur (profondeur 2) depuis chaque salle sur le graphe des liens ; `assert` type différent |
| 2 | Même variante : au moins huit passages entre deux salles du même type et de la même variante (six au Seuil et au Cœur, trop petits). | même parcours, profondeur 7 (5 au Seuil et au Cœur), sur la paire (type, variante) |
| 3 | Signature : un type + une variante + une mécanique de région ne revient pas plus de 2 fois dans la région. Changer la taille, le miroir ou les créatures ne compte pas comme du neuf. (Halte, étal et passage retour exceptés.) | compteur sur le triplet (région, type, variante, mécanique) ; `assert <= 2` |
| 4 | Part : aucun type au-dessus de 12 % des salles de sa région, aucune variante au-dessus de 3 %. Au Seuil : 20 % et 5 %. Au Cœur : 20 % pour la tresse et les huit corps, et 5 % par variante. Les parts se jugent sur la région finie ; pendant les livraisons, 5 salles par type et 2 par variante sont toujours permises. | compte par région finie, divisé par le nombre de salles ; pendant les livraisons, au plus 5 salles par type et 2 par variante, ou la part |
| 5 | Diversité : au moins 18 types différents par région (8 au Seuil, 15 au Cœur). | taille de l'ensemble des types de la région |
| 6 | Exclusifs : au moins 2 types signature par région, présents dans 3 régions au plus (le Cœur, qui mélange tout, ne compte pas ; l'étal est la seule exception, 4 par région hors du Seuil). | ensemble des régions où le type signature est présent ; compte des étals |
| 7 | Nouveauté : sur le chemin le plus court entre l'entrée d'une région et n'importe quelle salle, cinq salles de suite contiennent toujours une signature jamais vue plus tôt sur ce chemin ; pendant les 24 premières, un type jamais vu dans la région au moins toutes les 4 salles. | plus court chemin entrée → salle, fenêtre glissante de 5 (signatures) et de 4 (types) |
| 8 | Rythme : chaque type porte une tension de 0 à 3. Jamais deux salles de tension 3 côte à côte, une salle de tension 0 ou 1 au moins toutes les 4 salles, une halte juste avant chaque gardien. | table des tensions par type ; voisins directs, puis fenêtre de 4 sur les mêmes chemins ; voisins de l'antre |
| 9 | Apprendre avant de compliquer : la première salle d'un type dans une région est la plus simple de ses cinq variantes, sans danger mortel : la variante 1, sauf pour « Le sol interdit » (4), « Le grand puits » (2), « La tête en bas » (2), « Pas un bruit » (5), « La longue mèche » (3), « Le dédale des tuyaux » (4), « La grande casse » (2) ; le grand repère et l'antre, attachés à leur lieu, ne sont pas concernés ; chaque mécanique de région apparaît seule avant d'être combinée. | ordre par distance à l'entrée : la première occurrence a la variante la plus simple de son type (la 1, ou celle que la règle nomme ; dans les fiches, (a) est la 1 et (e) la 5) et le drapeau `mortelle` faux |
| 10 | Deux mécaniques au plus par salle : une qui commande, une qui complique (les tresses du Cœur exceptées). | liste `mecanique` de la salle, longueur 2 au plus |
| 11 | Repères : au moins une salle dessinée à la main (grand repère, antre, champion, leçon de pouvoir) par tranche de 30 salles d'une région. | compte des salles faites à la main ≥ salles de la région / 30 |
| 12 | Aucune salle vide : toute salle a un but écrit et quelque chose à prendre, à ouvrir ou à apprendre ; des éclats posés sur des branches ne sont pas un but. | champ `recompense` non vide et type connu ; un modèle « sans but » n'existe plus dans la liste des nouvelles salles |
| 13 | Récompense : jamais la même deux salles de suite sur un chemin ; toute impasse finit par une récompense gardée ou un raccourci. | récompenses de deux voisines sur les mêmes chemins ; salles à un seul lien |
| 14 | Combat : pas d'arène à vagues sur un sol fixe ; au plus 3 salles de combat sur 10 ; au moins 6 passages entre deux salles qui enferment Nova. | part de la famille ; distance entre salles qui ferment des portes |
| 15 | Créatures : jamais deux fois la même troupe dans les salles de combat d'une région ; ailleurs, jamais la même troupe à moins de huit passages ; chaque créature apparaît d'abord seule. | multiensemble des créatures de chaque salle de combat, comparé dans la région ; pour les autres salles, comparé jusqu'à sept passages |
| 16 | Jamais bloqué : une énigme garde un trésor, pas le passage ; toute salle se retraverse et se retente ; tout trésor sous verre a sa réponse quelque part dans le monde. | `routesFrom` du test actuel avec les portes FERMÉES (`closedDoors`, à exposer) pour les passages ; ouvertes pour les trésors ; pouvoir ou clé demandés, présents dans le monde |
| 17 | Salle cachée : c'est une place, pas un type ; elle suit les mêmes règles et n'a jamais le type de la salle qui la cache. | type de la salle cachée comparé à celui de sa salle mère |

**Où le faire** : un champ par salle dans `metadata.outremonde.rooms` (sans toucher à `kind`, dont les tests se servent), une fonction `verifier(salles, liens)` en fin de `tools/levelgen/outremonde.py`, et les règles 1, 3, 5 et 6 relues par `tests/test_outremonde.cpp` pour qu'un monde modifié autrement soit refusé aussi. Le tirage `random.choice(ARCHETYPES…)` devient un quota par région, puis un placement qui essaie une autre salle quand une règle casse. Si le quota ne se place pas, le générateur dit quelle variante manque : on écrit une variante, on ne relâche pas la règle. Une variante se désigne par son type et son numéro, jamais par son titre : « Le relais » et « Le bouclier » reviennent sous plusieurs types.

**La première rencontre (règle 9)** : la variante 5 de « Pas un bruit » (une dalle muette) et la 4 du « Dédale des tuyaux » (un tuyau dessiné sur le mur) demandent un petit ajout, à faire avant leur première salle.

## 4. Régions × types

C courant, R régulier, r rare (ou unique). **En gras** : signature de la région.

| Type | Seuil | Racines | Conduits | Sables | Forge | Lacs | Cité | Jardins | Galeries | Archipel | Ciel | Cavernes | Cœur |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| La porte qui se referme |  | R | R | R | R |  | C |  | r |  |  | R | R |
| Le sol interdit |  | C | r | R | r | R |  | R | r |  | R |  |  |
| Le danger aux trousses |  | r | R | R | R | R |  | R | R |  |  | r | R |
| Le grand puits |  | r | R |  |  |  |  |  |  | **C** |  |  |  |
| Le voyage suspendu |  | **C** |  |  |  |  |  | R |  |  | R |  |  |
| Le convoi |  | R |  |  |  |  | R |  |  |  | **C** |  |  |
| La piste d'élan |  |  | r | **C** |  |  |  |  |  |  | r |  |  |
| Au pas de la mesure |  | r |  |  |  |  | **C** | r |  |  |  |  |  |
| À contre-courant |  |  | R |  |  | R |  |  |  |  | **C** |  |  |
| La tête en bas |  |  |  |  |  |  |  | **C** |  | R |  | r | r |
| Le tour des lunes |  |  |  |  |  |  |  | r |  | **C** | r |  |  |
| Le butin piégé |  | R | R | R | R | R | R | R | R | R | R | R | R |
| L'arène qui se transforme |  | r |  | r | R | r | R | R |  |  | R | R | R |
| La salle-piège |  | R |  |  | **C** |  | r |  |  |  |  |  |  |
| Pas un bruit |  | R | R | r |  |  | R |  | R |  | R |  |  |
| Tenir bon |  | R | r | R | R | R | R | R | r |  |  | r |  |
| Le champion |  | r | r | r | r | r | r | r | r | r | r | r |  |
| La tête de la meute |  | R | R | R | R | R | R | R | R | R | R | R | R |
| Le fuyard |  | **R** |  | R |  |  |  |  |  |  | R |  |  |
| Celle qui te suit |  |  |  |  |  |  | r | r | **R** |  |  |  | r |
| Les portes en bascule |  | r | R |  | R | R | R | r | R |  |  | R |  |
| Le code des cristaux |  | r |  |  |  |  |  | **R** |  |  |  | R |  |
| La caisse porteuse |  | R | r | R | R | r | R |  | R |  | r | R |  |
| La longue mèche |  |  | r |  | **C** |  |  |  |  |  |  | r |  |
| Le dédale des tuyaux |  |  | **C** |  |  |  |  |  |  | R |  | r |  |
| Rouge ou bleu |  |  |  |  |  |  | r | r |  |  |  | **C** |  |
| À deux avec soi-même |  |  |  |  |  |  | **R** |  | r |  |  |  | r |
| L'eau à la bonne hauteur |  |  | r |  | r | **C** |  |  |  |  |  |  | r |
| Le trésor sous verre | r | R | R | R | R | R | R | R | R | R | R | R |  |
| Le mur qui ment | r | R | R | R | R | R | R | R | R | R |  | R |  |
| Les lueurs perdues |  |  | r | r |  |  |  |  | **C** |  |  |  |  |
| La halte | C | C | C | C | C | C | C | C | C | C | C | C | r |
| L'étal | **C** | r | r | r | r | r | r | r | r | r | r | r |  |
| Le passage retour | R | R | R | R | R | R | R | R | R | R | R | R | r |
| Le chantier abandonné | **C** |  |  |  | r |  |  |  |  |  | r |  |  |
| La constellation | r | R | R | R | R | R | R | R | R | R | R | R |  |
| Les trois grilles |  | r | r | r | r | r | r | r | r | r | r | r |  |
| L'épreuve du pouvoir |  | r | r | r | r | r | r | r | r | r | r | r | r |
| Le grand repère | r | r | r | r | r | r | r | r | r | r | r | r | r |
| L'antre du gardien |  | r | r | r | r | r | r | r | r | r | r | r | r |
| La tresse |  |  |  |  |  |  |  |  |  |  |  |  | **C** |
| Dans la machine |  |  | **C** |  |  |  | r |  |  |  |  |  |  |
| La salle ensevelie |  |  |  | **C** |  |  |  |  |  |  |  |  |  |
| La grande casse |  | r |  |  | r | **C** |  |  |  |  |  |  |  |
| Passer inaperçu |  |  |  |  |  |  | r |  | r |  |  | **C** |  |
| Les huit corps |  |  |  |  |  |  |  |  |  |  |  |  | **C** |
| À quatre pattes |  | r | r | r | r | r | r | r | r | r | r | r | r |

**Le Seuil** (Ta base ; Boutiques ; Téléporteurs) : 8 types, 60 salles conseillées. Signatures : L'étal, Le chantier abandonné. Aucun combat. Les Téléporteurs donnent la « porte jumelle » du passage retour ; la base donne les chantiers ; les boutiques, les étals.

**Les Racines suspendues** (Lianes ; Sous-plateformes ; Salles dans les troncs) : 30 types, 430 salles conseillées. Signatures : Le voyage suspendu, Le fuyard. Lianes : elles poussent et fanent (`flash_vine`), elles portent (`zipline`, `pendulum`). Sous-plateformes : le sol interdit et la salle-piège (la Bogue qui charge dans le vide). Troncs : les caches et l'arbre creux.

**Les Conduits** (Tuyaux ; Courants d'air ; Passages d'une case) : 29 types, 410 salles conseillées. Signatures : Le dédale des tuyaux, Dans la machine. Tuyaux : le dédale et le toboggan du retour. Courants d'air : puits au vent de travers, colonnes d'air à levier. Passages d'une case : Mini dans la machine.

**Les Sables creux** (Terre meuble ; Salles enterrées ; Sables mouvants) : 25 types, 380 salles conseillées. Signatures : La salle ensevelie, La piste d'élan. Terre meuble : la salle ensevelie, et des murs qui mentent à creuser. Sables mouvants (à construire, sinon `slow_zone`) : le sol interdit et la fuite. La Boule transforme la piste d'élan.

**La Forge noyée** (Lave montante ; Tapis roulants ; Sols fissurés) : 26 types, 385 salles conseillées. Signatures : La longue mèche, La salle-piège. Lave montante : la montée aux trousses, la coulée de la salle-piège, le gué de lave. Tapis roulants : portes à chrono où le sol freine, caisses emportées. Sols fissurés : la mèche et l'arène qui s'ouvre.

**Les Lacs du dessous** (Eau profonde ; Courants ; Glace) : 23 types, 350 salles conseillées. Signatures : L'eau à la bonne hauteur, La grande casse. Eau profonde : les deux hauteurs d'eau. Courants : le delta, puis les raccourcis du Poisson. Glace : appuis qui fondent (`melt_ice`) dans le sol interdit. Le barrage s'ouvre en Géante.

**La Cité des engrenages** (Portes à chrono ; Plateformes au rythme ; Circuits) : 28 types, 410 salles conseillées. Signatures : Au pas de la mesure, À deux avec soi-même. Portes à chrono : le relais à trois tronçons. Plateformes au rythme : question et réponse, l'aiguille. Circuits : bascules, dalles, l'écho qui tient la porte.

**Les Jardins à l'envers** (Gravité inversée ; Fleurs-ressorts ; Pluie qui monte) : 26 types, 365 salles conseillées. Signatures : La tête en bas, Le code des cristaux. Gravité inversée : la tête en bas, l'arène qui bascule. Fleurs-ressorts : `bud` et `bounce_pad` dans l'éclosion et le sol interdit. Le code est écrit à l'envers. Pluie qui monte : un `updraft` à grande largeur.

**Les Galeries de poussière** (Le noir ; Lanternes ; Nuages de poussière) : 25 types, 350 salles conseillées. Signatures : Les lueurs perdues, Celle qui te suit. Le noir : les lueurs, le fil d'étoiles, la garde qu'on entend. Lanternes : elles élargissent la vue sans changer les salles. Nuages : ralentissent la fuite (`slow_zone`).

**L'Archipel des lunes** (Mini-planètes ; Grands sauts ; Vide) : 18 types, 250 salles conseillées. Signatures : Le tour des lunes, Le grand puits. Mini-planètes : les tours. Grands sauts : puits au Planeur. Vide : jumeaux sur deux lunes, dédale de portails. Peu de types s'y prêtent : c'est la région la plus pauvre du catalogue.

**Le Ciel des épaves** (Vaisseaux échoués ; Vent ; Hauteurs) : 24 types, 350 salles conseillées. Signatures : Le convoi, À contre-courant. Vaisseaux échoués : nacelles, cales à butin piégé, chantiers. Vent : le vent de côté sur chaque saut. Hauteurs : gares de tyroliennes et belvédères.

**Les Cavernes de cristal** (Blocs de couleur ; Murs de cristal ; Lasers) : 26 types, 380 salles conseillées. Signatures : Rouge ou bleu, Passer inaperçu. Blocs de couleur : rouge ou bleu. Murs de cristal : trésors sous verre au Dash. Lasers : caisse-bouclier, pluie de rayons, îlots de noir de l'Ombre.

**Le Cœur de l'Outremonde** (Toutes les mécaniques ; Les 8 formes) : 17 types, 80 salles conseillées. Signatures : La tresse, Les huit corps. Rien de neuf à apprendre : tout est noué. Deux salles sur cinq sont des tresses ou des salles aux huit corps, dessinées à la main (16 et 16) : les deux tiers annoncés d'abord auraient cassé les règles 4 et 8. Cette part attend l'accord du joueur.

**Les nouvelles variantes qui ne vont pas partout où va leur type** : « La marche qu'on jette » partout sauf : Les Jardins à l'envers ; « Fermer derrière soi » partout sauf : Les Lacs du dessous ; « L'eau monte » seulement : Les Lacs du dessous, Le Cœur de l'Outremonde ; « L'écluse à caisse » partout sauf : Les Jardins à l'envers ; « Où l'eau s'arrête » partout sauf : La Forge noyée ; « L'affût » partout sauf : Le Seuil, Le Cœur de l'Outremonde ; « Forge, le grand moule » seulement : La Forge noyée ; « Conduits, le grand orgue » seulement : Les Conduits ; « Le chat et le trou » seulement : Les Conduits ; « Le souffle retenu » partout sauf : Les Racines suspendues. « La cible qu'on touche de loin » attend l'Onde, trouvée dans la salle `r2_1`, la troisième après le Seuil : elle peut servir partout après elle.

**À poser avec soin** :
- « Le banc d'essai » (La halte) : une fois par mécanique et par région, avant sa première salle ;
- autour du grand orgue des Conduits, « Les colonnes d'air » et « Le pont compté » à huit passages au moins : ils reprennent son souffle d'air ;
- idées cousines, à huit passages au moins l'une de l'autre : « Le câble à suivre » et « Le fil du totem » ; « Trois fentes » et « Le bon mur » ; « Ce qu'on a vu en courant » et « L'indice ailleurs ».

## 5. Le compte honnête

**Ce que le catalogue contient vraiment**

- 47 types × 5 variantes = **235 façons de jouer** différentes dans la main ;
- 305 couples type-région ;
- au plus **environ 2 000 signatures** (type + variante + mécanique de région), sans compter les haltes, les étals et les passages retour, avec 3 mécaniques compatibles pour un type courant, 2 pour un régulier, 1 pour un rare. C'est un plafond : certaines combinaisons ne marcheront pas. Si un quart tombe, il en reste environ 1 500, et la place descend à environ 3 650 salles.
- Les créatures changent le combat, pas la chose à faire : je ne les multiplie pas.

| | 6 000 salles | 4 200 salles |
|---|---|---|
| Chaque signature revient | 3 fois | 2 fois |
| Chaque façon de jouer revient | 26 fois | 18 fois, dans un autre lieu |

**Verdict : 6 000 salles, toujours non.** Avec cinq variantes par type, les règles laissent la place d'environ 4 650 salles. **4 200 salles**, dont 730 cachées et 1 000 grandes, en occupent 90 % ; les 2 300 d'avant occupaient 82 % de la leur : la marge est plus mince.

**Les heures** (estimations, aucune mesure)

| Poste | Calcul | Heures |
|---|---|---|
| Salles d'une case | 3 200 × 3 min | 160 |
| Grandes salles en trois temps (2 à 4 cases) | 1 000 × 8 min | 133 |
| Retours avec une forme, un pouvoir ou une clé | 1 100 × 4 min | 73 |
| Gardiens, errants et boss cachés, essais compris | (12 + 20 + 8) × 25 min | 17 |
| Trajets, vies perdues, recherche des caches | un quart en plus des salles et des retours | 92 |
| Base, compagnons, collections, médailles | ne dépend pas du nombre de salles | 25 |
| **Total** | | **environ 500** |

La moyenne des durées de mes fiches est de 3 minutes par salle, essais compris : à elles seules, 4 200 salles ne font que 210 heures. Ce sont les grandes salles et les retours qui portent le reste : si une grande salle ne tient pas vraiment ses trois temps, les 500 heures sont fausses.

**Les 500 heures : ce qui est décidé.** Le joueur a choisi de les viser : cinq variantes par type au lieu de trois, et environ 4 200 salles, livrées région par région. Elles valent pour qui veut tout voir ; sans les retours et leurs trajets, on s'arrête vers 410 heures, et finir l'histoire en demande bien moins. Étirer le catalogue à trois variantes jusque-là aurait lassé.

**Ce qui reste à mesurer.** Tout. Le premier lot des Racines, 40 salles des nouveaux types dont 10 grandes, est prévu pour 30 × 3 + 10 × 8 = 170 minutes hors trajets. On chronomètre plusieurs joueurs, puis on corrige : heures = 42 + 458 × (temps mesuré ÷ 170 min). Avec 140 minutes au lieu de 170, il resterait environ 420 heures. Le même lot doit dire si l'on a envie de continuer, pas seulement combien de temps il dure. Le chiffre annoncé au joueur suivra la mesure, jamais l'inverse.

**Le travail à la main.** La règle 11 demande 145 salles dessinées à la main pour 4 200 salles. En comptant 13 grands repères, 12 antres et deux leçons de pouvoir par région hors du Seuil (24), il reste 96 champions à faire, bien plus que « un par région ». Et deux régions ne peuvent pas la tenir : le Seuil en demande 2 et n'a que son grand repère ; les Racines en demandent 15, pour 14 possibles. La règle est gardée telle quelle : au joueur de choisir (une par tranche de 60 salles et le Seuil exempté, par exemple).

**Limite technique** : le monde est chargé en entier (65 salles, 3 450 objets, 0,8 Mo). Au même rythme, 4 200 salles feraient environ 220 000 objets et 53 Mo, davantage avec les grandes. Le chargement par morceaux est obligatoire bien avant.

## 6. L'ordre de construction

### a) Tout de suite, au moins pour les premières variantes, dans les Racines et les Conduits

31 types. Les huit premiers, dans l'ordre : **La porte qui se referme**, **Le sol interdit**, **La constellation**, **Le butin piégé**, **La salle-piège**, **Les portes en bascule**, **La caisse porteuse**, **Le mur qui ment**. Leviers, dalles, caisses, embuscades, courses et secrets : huit gestes différents, avec les créatures des Racines et des objets déjà posés dans un niveau livré (sauf la balance du contrepoids, à essayer d'abord).

Ensuite : Le danger aux trousses, Le grand puits, Le voyage suspendu, Le convoi, La piste d'élan, Au pas de la mesure, À contre-courant, L'arène qui se transforme, Pas un bruit, Tenir bon, Le code des cristaux, La longue mèche, Le dédale des tuyaux, L'eau à la bonne hauteur, Le trésor sous verre, Les lueurs perdues, La halte, L'étal, Le passage retour, Les trois grilles, L'épreuve du pouvoir, Le grand repère, L'antre du gardien.

À savoir avant de poser la première :
- **« Pas un bruit » et « Le dédale des tuyaux »** attendent chacun un petit ajout, parce que la règle 9 les fait commencer par la variante qui le demande (section 3).
- **Deux tests refuseraient ces salles** (`tests/test_outremonde.cpp`) : un objet caché doit aujourd'hui être montré par la défaite d'un gardien, et le nombre de créatures `boss` doit égaler le nombre d'antres. À élargir en même temps (petit).
- **Le contrôle d'accès** ne connaît pas les tyroliennes, canons, petites planètes, courants ni la gravité : un trésor gardé atteint seulement par eux serait déclaré hors d'atteinte. En attendant, poser au bout un accès que le contrôle comprend, ou lui apprendre ces objets. À l'inverse il croit toutes les portes ouvertes : il ne prouve pas qu'une énigme se résout ; c'est au générateur de le faire.
- **Jamais livrés, donc une salle d'essai d'abord** : `thorn_wall`, `pendulum`, `cannon`, `boost_pad`, `current`, `tide`, `gravity_zone`, `mini_planet`, `balance`.
- **Coffres et clés** livrés sont figés dans `LIVRES` (`tools/levelgen/outremonde_om_objets.py`) : à chaque livraison, y copier l'entrée affichée par le générateur avant `--freeze`. `python3 tools/levelgen/outremonde_essai.py` vérifie qu'une salle ajoutée ne déplace rien.
- `targets` n'est pas renommé par le générateur : un levier vise une porte, jamais un objet gardé.

### b) Les ajouts, du plus rentable au moins rentable

| | Quoi | Taille | Débloque ou améliore |
|---|---|---|---|
| 1 | La fiche de chaque salle et son contrôle : champs `type`, `variante`, `mecanique`, `tension`, `recompense`, plus deux marques (« mortelle », « ferme ses portes »), à côté de `kind`, tirage qui regarde les voisines, 17 vérifications ; deux tests du monde à élargir (récompense cachée montrée par autre chose qu'un gardien ; plus d'un boss par région). Aucun code de jeu. | petit | La constellation, Les lueurs perdues, Le champion |
| 2 | La mémoire des salles réussies : porte, levier, embuscade et médaille restent acquis, en branchant sur la sauvegarde de l'Outremonde `keepState` / `restoreKept`, déjà utilisés par les raids ; y ajouter `key_door` et `cracked_wall`. | moyen | Le passage retour, L'arène qui se transforme, Tenir bon, Les trois grilles, Les portes en bascule, Le code des cristaux, La caisse porteuse, La longue mèche, Le dédale des tuyaux, Pas un bruit, Le chantier abandonné |
| 3 | Des créatures à rôle, région par région : chef, nid, jumeaux, craintive, champion, ombre. Le moteur sait jouer 14 mécaniques d'ennemis qu'aucune créature livrée n'emploie ; il manque les données et les dessins, déjà prévus dans le bestiaire. | petit | La tête de la meute, Le fuyard, Le champion, Celle qui te suit |
| 4 | Couleurs et clés limitées à leur salle ou à leur région, par une propriété de l'Outremonde pour ne pas changer la campagne. | petit | Rouge ou bleu, Le trésor sous verre |
| 5 | Salles hautes dans le générateur : plafond intérieur ôté, portes à tous les étages, groupes de cases. Le jeu les accepte déjà. | moyen | Le grand puits, Le danger aux trousses, Le convoi, Le voyage suspendu, Le grand repère, L'antre du gardien |
| 6 | Retouches : pastille de lave éteinte quand la lave s'arrête, `current` qu'on allume et éteint, action `reset` transmise aux caisses, `light` qui s'allume, dormeurs visibles, Bombe du sac sur les murs fissurés. | petit | Le danger aux trousses, À contre-courant, La caisse porteuse, Les lueurs perdues, Pas un bruit, La longue mèche |
| 7 | Remettre une salle à zéro par un levier : caisses, blocs, murs fissurés, terre creusée et compte des étoiles (aujourd'hui, seule une vie perdue ou « Recommencer » le fait, et un mur fissuré ne se relève pas). | petit | La caisse porteuse, La constellation, La tête en bas, La salle ensevelie, La grande casse |
| 8 | Annuler un événement en attente, pour recommencer ou s'arrêter avant la fin. | petit | Tenir bon, Les trois grilles |
| 9 | Retenir plusieurs étapes par salle dans la mémoire des salles, qui n'en garde qu'une réussite. | petit | Le passage retour, Le chantier abandonné |
| 10 | Le contrôle d'accès des tests (`LevelAnalyzer`) apprend tyrolienne, canon, gravité, petites planètes et courants : aujourd'hui il ne les connaît pas et refuserait un trésor gardé qu'on n'atteint que par eux. | moyen | Le voyage suspendu, La tête en bas, Le tour des lunes, La piste d'élan, À contre-courant |
| 11 | Le chargement du monde par morceaux : ne débloque aucun type, mais obligatoire avant quelques centaines de salles (tout le monde est chargé et parcouru à chaque pas). | gros | le nombre de salles |
| 12 | Les formes de Nova (étape 3 ; Mini et Foreuse sont faites), puis ce que chacune demande : pentes et loopings, regard des ennemis. | gros | Dans la machine, La salle ensevelie, La grande casse, Passer inaperçu, Les huit corps |
| 13 | Donner des objets à un lieu (après la base) : N objets du sac contre une salle réparée. | moyen | Le chantier abandonné |
| 14 | Poster son compagnon (après les compagnons) : ordre « reste / viens » par les entrées, compagnon compté sur une dalle. | moyen | À quatre pattes |

**Ce que demandent les nouvelles variantes.** Beaucoup se jouent avec le moteur d'aujourd'hui ; les autres attendent un petit ajout, écrit dans leur fiche. Trois ajouts servent à plusieurs salles, donc à écrire une seule fois (lignes 7 à 9 du tableau) :
- **remettre une salle à zéro** : sortir à pied ne remet rien en place, seule une vie perdue ou « Recommencer » le fait, et un mur fissuré ne se relève pas ; aucun événement ne transmet `reset` ; utile aux caisses, aux blocs, à la terre creusée et aux comptes d'étoiles ;
- **annuler un événement en attente** : « Encore un peu » ; « À l'heure juste » s'en passe pour jouer, pas pour recommencer sans attendre ;
- **retenir plusieurs étapes dans la mémoire des salles** : elle ne garde qu'une réussite par salle ; « Trois fentes » et « Un seul bras » en demandent plusieurs.

À savoir avant d'écrire ces salles, lu dans le code :
- **Nova tire dès la troisième salle.** Toute créature qu'il faut approcher (le fuyard, le repousseur, la gardienne des dalles) refuse les tirs et les explosions par ses données, sans rien ajouter au moteur, et un signe le montre.
- **La lame passe à travers une grille d'une case** : une grille qui protège en fait deux.
- **Les dalles ne disent pas leur nom au circuit** qu'elles commandent, et un circuit non plus : deux dalles y comptent pour une seule et la porte ne s'ouvre pas. Cela touche « Une caisse, deux dalles », « Double dalle » et « L'ordre des cloches ». En attendant une ligne dans le moteur, passer par un événement par dalle qui écrit son propre `by`.
- **Un levier et un déclencheur ne servent qu'une fois** par défaut : les régler pour resservir partout où l'on recommence.

Avant de compter sur un mur sans prise, le contrôle d'accès doit apprendre `grip` : aujourd'hui il prend tout mur pour une échelle.

### c) Ce qui attend

- **Leur région** (moteur prêt) : La tête en bas (Jardins), Le tour des lunes (Archipel), À deux avec soi-même (Cité), La tresse (Cœur).
- **La salle elle-même** (Mini est jouable) : Dans la machine. La salle ensevelie attend la salle qui donne la Foreuse.
- **Les formes** : La grande casse, Passer inaperçu, Les huit corps.
- **La base** : Le chantier abandonné.
- **Les compagnons** : À quatre pattes.

Aucun de ces types ne doit être annoncé au joueur avant de marcher.

### d) Le rythme des livraisons

- **Il reste 4 135 salles** (4 200 moins les 65 qui existent). À 90 au plus par livraison, cela fait environ 50 livraisons : 5 pour chacune des régions les plus grandes, 4 pour les Lacs, les Galeries et le Ciel, 3 pour l'Archipel, 1 ou 2 pour le Cœur ; le Seuil gagne ses salles petit à petit.
- **Les variantes d'abord.** Une région n'atteint son nombre que si ses types ont leurs cinq variantes jouables. Le grand repère fait exception : une région n'en a qu'un, le sien. Les Racines en demandent 56 des 94 nouvelles ; avec trois variantes, elles s'arrêteraient à 284 salles.
- **Ce qui est livré ne change plus.** On ajoute des salles autour, jamais dedans. Un nouveau passage peut rapprocher deux salles livrées : les règles 1 et 2 se revérifient sur tout le monde.
- **Ce qui bloque.** Avec les seuls types prêts, les Racines s'arrêtent à 402 salles sur 430 et le monde à environ 3 800, une fois faits les petits ajouts des nouvelles variantes : le reste attend les créatures à rôle, les formes, la base et les compagnons.

## 7. Décisions

Les lignes « Décidé » sont le choix du joueur ; les autres sont retenues tant qu'il n'en change pas.

| Question | Retenu |
|---|---|
| Combien de salles ? | Décidé : 4 200, dont 730 cachées, livrées région par région ; pas 6 000. Ce nombre demande les 5 variantes de chaque type : une région n'atteint son nombre que lorsque les siennes sont écrites et jouables. |
| Garde-t-on la promesse « 500 heures » ? | Décidé : on vise 500 heures pour qui veut tout voir, avec 5 variantes par type. C'est une estimation, pas une mesure : la première région, les Racines, sera chronométrée, et le chiffre annoncé au joueur suivra la mesure. |
| Une salle réussie reste-t-elle réussie ? | Oui : portes ouvertes et embuscades finies pour toujours ; seules les petites créatures reviennent. |
| Une énigme peut-elle barrer le chemin principal ? | Non : elle garde un trésor. Exception : la mécanique d'entrée de la région, si l'on peut réessayer sans limite. |
| Des salles qui tuent d'un coup ? | Une seule variante (la montée devant la lave), 3 à 5 par région au plus, balise juste avant ; le puits et le noir ne tuent jamais d'un coup. |
| Affiche-t-on le nom du type à l'entrée ? | Non : la salle se comprend en la regardant. La carte montre une icône une fois la salle visitée, et une marque quand elle est réussie. |
| Que devient l'ancienne région des Racines ? | Ses 48 salles ordinaires livrées restent telles quelles (les sauvegardes nomment leurs éclats) ; les nouveaux types vont dans les salles ajoutées autour. |
| Les médailles des trois grilles comptent-elles pour « tout visiter » ? | Non : le bronze suffit pour marquer la salle ; l'argent et l'or sont pour le plaisir. |
| Combien de grandes salles ? | Retenu : 1 000, un peu moins d'une sur quatre, de deux à quatre cases, en trois temps ; les 3 200 autres restent d'une case. |
| L'Archipel est pauvre (18 types) : on l'enrichit ou on le réduit ? | Retenu : il reste la plus petite des grandes régions, avec 250 salles. Les 5 variantes lui en permettraient 302 au plus ; on garde une marge plutôt que de répéter. |

## 8. Ce qui n'est pas vérifié

- Rien n'a été joué : confort, difficulté, durées, lisibilité.
- Le nombre de mécaniques compatibles par type (3, 2, 1) est une hypothèse ; la faisabilité des règles sur un vrai plan de 430 salles aussi : aucun placement n'a été lancé, les distances viennent d'un petit graphe de 59 salles.
- L'ordre imposé (« L'ordre des cloches ») vient d'un assemblage de circuits lu dans le code, jamais monté.
- Les 94 nouvelles variantes ont été relues une fois par deux contradicteurs (la joueuse, le moteur) ; 25 ont été refusées et réécrites, puis relues par deux autres : 13 ont encore changé de texte, puis ont été relus une fois par un contrôleur, qui n'a rien joué ; il a fait retoucher quelques mots de deux d'entre eux, « Le duel sur la pointe des pieds » et « Où l'eau s'arrête ». Les portées citées (saut lancé, ricochet, fil attrapé en vol) sont à mesurer.
- Le compte des signatures ne retire pas les variantes qui ne vont pas dans toutes les régions de leur type.
- Des idées voisines reviennent sous des types différents (la caisse ou le bloc qui devient une marche, l'attente réglée au levier avant l'épreuve) : les règles comptent par type et ne les voient pas. La section 4 nomme celles à éloigner à la main. Une règle d'écart « par idée » demanderait un champ de plus sur les 235 variantes : elle n'est pas ajoutée.
- **Huit grands repères restent à inventer**, un par région restante (le Seuil, les Sables, les Jardins, les Galeries, l'Archipel, le Ciel, les Cavernes, le Cœur) : les cinq écrits vont aux Racines, à la Cité, aux Lacs, à la Forge et aux Conduits.
- Les formes, la base et les compagnons sont menés dans d'autres sessions ; des formes, seuls Mini et la roue ont été lus, des deux autres, rien.
- Écart avec la maquette : la somme de ses 13 régions fait 4 750 salles, pas 4 800.

---

[← Retour à L'Outremonde](OUTREMONDE.md)
