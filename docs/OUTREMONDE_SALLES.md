[← Retour à L'Outremonde](OUTREMONDE.md)

# L'Outremonde : catalogue des types de salles

**État** : validé par le joueur le 22 décembre 2026. Les choix par défaut de la dernière section sont donc retenus, tant qu'il n'en change pas un. Il a ensuite choisi de viser 500 heures : le catalogue passe de trois à cinq variantes par type ; les deux dernières de chaque fiche, (d) et (e), sont nouvelles et n'ont pas encore été relues par lui. Dix-neuf types sont écrits dans le générateur (les fonctions `@type_de_salle` de `tools/levelgen/outremonde_salles.py` : `halte`, `porte_qui_se_referme`, `portes_en_bascule`, `mur_qui_ment`, `code_des_cristaux`, `caisse_porteuse`, `tresor_sous_verre`, `butin_piege`, `salle_piege`, `arene_changeante`, `constellation`, `trois_grilles`, `epreuve_du_pouvoir`, `passage_retour`, `sol_interdit`, `danger_aux_trousses`, `grand_puits`, `voyage_suspendu`, `pas_mesure`) ; `convoi` est écrit à part et n'est pas livré ; aucune salle livrée n'en vient encore. Pour en écrire un autre : section 9.

47 types, 235 variantes, 8 familles. **35 types se construisent avec le moteur d'aujourd'hui**, sans rien y ajouter, au moins pour leurs premières variantes ; 5 attendent des créatures ou un petit réglage, 7 attendent les formes, la base ou les compagnons.

Un type est **une chose à faire**, pas un décor : la région donne le décor, les créatures et la mécanique ; le type donne le but et le geste. Aujourd'hui les cinq modèles de salle ordinaire font presque tous faire la même chose : monter des branches et prendre des éclats.

**Source** : fusion des 59 types des quatre propositions, avec les deux inventaires. Les objets cités sont comparés au registre `EntityFactory.cpp`. Fiches écrites en lisant le code : durées et difficultés sont des visées, seuls les types écrits sont passés au solveur (section 8).

## 1. Vue d'ensemble

| Famille | Types |
|---|---|
| **Parcours** : On traverse, on court, on tombe, on s'accroche : le geste est la réponse. | La porte qui se referme, Le sol interdit, Le danger aux trousses, Le grand puits, Le voyage suspendu, Le convoi, La piste d'élan, Au pas de la mesure, À contre-courant, La tête en bas, Le tour des lunes |
| **Combat** : Chaque salle pose une question différente : où me placer, qui d'abord, comment ne pas me battre. | Le butin piégé, L'arène qui se transforme, La salle-piège, Pas un bruit, Tenir bon, Le champion, La tête de la meute, Le fuyard, Celle qui te suit (à construire) |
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
- **Dans le générateur (2.219, commentaire du joueur sur r-6_34)** : la poursuite prend **toute la salle**. Le mur de ronces (`thorn_wall` « Caché au repos », `hidden`) fait toute la hauteur et part du côté par où Nova est entrée : il reste invisible et sans danger tant qu'il dort, surgit derrière elle, balaie la salle d'un mur à l'autre et disparaît au bout. Au sol, à la suite : épines, plateformes mobiles au-dessus d'une fosse d'épines, tapis qui poussent vers des épines, créatures, souches ; en haut, des branches qui cèdent, riches en éclats, et des étages de branches jusqu'au plafond. (d) : un plancher surélevé percé de fosses, un mur rapide par fosse, qui atteint la fosse en 1,9 s. (c) La montée : la sève monte dans toute la salle (1,2 à 1,6 tuile par seconde), on grimpe d'un bout à l'autre ; sa dalle est sur un socle, 3 tuiles au-dessus du sol, pour que qui traverse la salle passe dessous. La place des passages percés depuis est gardée (`_ombre`) : rien d'autre du monde ne bouge ; la garniture de ces salles évite ce qu'elles posent maintenant (`R.pris`), celle des voisines voit l'ancienne version (`R.ombre`).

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

- **Réussi quand** : La grille s'ouvre sur sa récompense (une clé d'argent, une tablette de pouvoir ou un cœur) ; le champion ne revient jamais.
- **Mécaniques** : `enemy`, `combat_zone`, `door`, `lever`, `om_objet`, `om_coffre`, `power_unlock`, `heart`, `solid`, `oneway`
- **Toute la salle (2.226)** : plus d'arène close au sol. Le champion se bat dans toute sa salle, sous une carapace (`armor`) :
  trois leviers à minuterie, un par tiers de la salle (le plus bas du premier, le plus haut du deuxième, celui du milieu du
  troisième ; au sol quand un tiers n'a pas de branche), la mettent à nu 30 s chacun, comme l'antre de l'Aïeule-Racine.
  Des rangées de branches toutes les 4 tuiles, sans hasard, couvrent la salle ; seule l'alcôve de la récompense reste close.
  La bête et sa récompense gardent leur place (la sauvegarde les nomme ainsi) ; les 3 éclats de la niche de chaque salle
  sont perdus. Les preuves : le champion sans carapace depuis chaque passage, chaque levier depuis l'entrée (la bête
  endormie), puis ressortir.
- **Livré (2.211)** : quatre champions aux Racines, un par variante : L'Écorcé (a, clé d'argent), L'Épervière (b, tablette du Tir chargé, `r-4_48`), Le Déraciné (c, tablette du Bouclier, `r0_47`), Haute-Voile (d, un cœur de plus et une clé d'argent, `r-5_47`). Les trois derniers gardent leur arène (pas encore de ronde d'une salle à l'autre) ; table `CHAMPIONS` de `tools/levelgen/outremonde_salles.py`.
- **À construire** : petit : une créature-champion par région (données et dessins), rien dans le moteur ; un test à élargir, qui compte aujourd'hui un seul boss par région ; variante « Le renvoyeur » : petit — une défense qui n'accepte que les tirs renvoyés ; variante « Le repousseur » : petit — tirs et explosions refusés par ses données, avec un signe qui le montre ; pour les autres champions, dire si les tirs portent : Nova tire dès la troisième salle
- **Variantes** : (a) L'écorcé : une armure à casser, passer derrière lui. (b) L'Épervière : elle recule sans cesse à hauteur de saut ; la plaquer contre un mur plein, puis la toucher au double saut. (c) Le Déraciné : un arbre tombé qui roule et bondit ; sauter par-dessus sa roulade, le frapper quand il se relève. (d) Haute-Voile : une graine qui ne se pose jamais ; passer sous sa traversée, la frapper quand elle claque sa voile. (e) Le repousseur : son souffle éteint les tirs et tient Nova à distance, au sol on n'avance presque plus ; il faut grimper et se laisser tomber sur lui quand sa ronde le mène sous la corniche.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Seuil.
- **Récompense** : clé d'argent ou coffre en fer. **Durée** : 4 min. **Fréquence** : rare. **Tension** : 3.
- **Ce qui le distingue** : Une seule phase, une seule idée ; toujours plus petit que le gardien de la région.
- *Vient de* : combat 3 + 4.

#### 17 bis. Le seigneur des lieux (`seigneur`, 2.232)

Affronter une bête qui a pris toute une salle pour elle, avec un nom et une barre : l'arène du champion (toute la salle,
la carapace, trois leviers à minuterie, l'alcôve), mais chaque bête joue d'une règle de boss qu'aucun champion n'a.

- **Réussi quand** : La grille s'ouvre sur sa récompense (une clé d'argent, ou un cœur de plus et une clé d'argent) ; la bête ne revient jamais.
- **Mécaniques** : `enemy`, `combat_zone`, `door`, `timed_lever`, `om_objet`, `heart`, `solid`, `oneway`
- **Livré (2.232)** : cinq seigneurs aux Racines, un par variante, tous dans les trois rangs ajoutés au fond : (1) La Roncière
  (deux murs de ronces l'enferment avec Nova, une ronce court sous la terre ; un cœur et une clé d'argent), (2) Le Grand Gui
  (vole, ses baies collent, son cœur attire ; une clé d'argent), (3) Le Pleure-Sève (sa crue de sève remplit le bas de la
  salle, on attend sur les branches ; un cœur et une clé d'argent), (4) Le Coprin (il fond et reparaît, laisse un double ;
  une clé d'argent), (5) Le Lucane (charge, s'envole et retombe, son vrombissement repousse ; un cœur et une clé d'argent).
  Table `SEIGNEURS` de `tools/levelgen/outremonde_salles.py` ; l'arène est celle du champion (`arene_de_bete`), sans
  changement pour les champions livrés.
- **Régions** : Les Racines suspendues.
- **Récompense** : clé d'argent, ou réceptacle de cœur et clé d'argent. **Durée** : 4 min. **Fréquence** : rare. **Tension** : 3.
- **Ce qui le distingue** : du champion, une règle de boss (cage, puits, crue, doubles, bond) au lieu d'une défense ; deux phases.

#### 18. La tête de la meute (`meute`)

Un groupe est invincible, ou se renouvelle sans fin, tant qu'une cible précise tient debout. On la repère, puis on perce jusqu'à elle.

- **Réussi quand** : La cible tombe, le reste s'écroule ou fuit ; la sortie ne dépend que d'elle.
- **Mécaniques** : `enemy`, `door`, `circuit`, `combat_zone`, `solid`
- **À construire** : petit : trois rôles de créature par région (chef, nid, jumeaux) ; le moteur sait déjà les jouer : aux Lacs du dessous, la Bercelame est cheffe de meute et le Tufarque est protégé par un totem, les autres rôles restent à dessiner ; variante « Le fil du totem » : petit — une créature protégée et son totem, un rôle de plus ; variante « Le chef colérique » : petit — un signe visible qui annonce la colère de sa bande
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
- **À construire** : rien pour la salle entière à carapace (livrée aux Racines dans la 2.218) ; un gardien et son arène par région ; variante « Le marché » : petit — une action d'événement qui retire une attaque, et un signe qui dit laquelle ; variante « Celui qui apprend » : petit — une résistance par sorte de coup, qui monte à chaque usage et retombe lentement, montrée par une couleur et un signe
- **Variantes** : (a) La carapace : celle des Racines, livrée dans la 2.218. Le gardien se bat dans toute la salle, couverte de branches jusqu'au plafond ; sa carapace arrête tous les coups, et trois leviers à minuterie (`armor`), un par tiers de la salle à trois hauteurs, la lèvent 30 s chacun. (b) L'arène à étages : le gardien change de niveau, il faut le suivre. (c) Le terrain est l'arme : la mécanique de la région sert à le découvrir. (d) Le marché : trois leviers devant la porte ; chacun retire une attaque au gardien et un abri à l'arène. On règle le combat avant d'y entrer, et on peut changer d'avis après un échec. (e) Celui qui apprend : plus on répète un coup, plus sa carapace en prend la couleur et moins ce coup porte ; elle ne pâlit que lentement. On use de la lame, des pouvoirs et des objets tour à tour, en gardant tout neuf le plus fort pour l'instant où il se découvre.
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
| 16 | Jamais bloqué : une énigme garde un trésor, pas le passage ; toute salle se retraverse et se retente ; tout trésor sous verre a sa réponse quelque part dans le monde. | portes FERMÉES pour les passages, ouvertes pour les trésors (`accessOf` dans `tests/test_outremonde.cpp`) ; pouvoir ou clé demandés, présents dans le monde |
| 17 | Salle cachée : c'est une place, pas un type ; elle suit les mêmes règles et n'a jamais le type de la salle qui la cache. | type de la salle cachée comparé à celui de sa salle mère |

**Où c'est fait** : `tools/levelgen/outremonde_salles.py` (`interdit`, `verifier`) ; ce qui est jugé, affiché ou laissé à l'auteur est dans la section 9, « Ce que le tirage décide ». Quand une salle ne trouve pas de type, on écrit une variante, on ne relâche pas la règle. Une variante se désigne par son type et son numéro, jamais par son titre : « Le relais » et « Le bouclier » reviennent sous plusieurs types.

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
| Le seigneur des lieux |  | r |  |  |  |  |  |  |  |  |  |  |  |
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
- **Un test refuserait Le champion** (`tests/test_outremonde.cpp`) : le nombre de créatures `boss` doit égaler le nombre d'antres. À élargir en même temps (petit).
- **Le contrôle d'accès des tests** ne connaît pas les tyroliennes, canons, pendules, petites planètes, courants, marées, la gravité, ni les trajets de plateformes : un trésor gardé atteint seulement par eux serait déclaré hors d'atteinte. En attendant, poser au bout un accès que le contrôle comprend, ou lui apprendre ces objets (`accessOf`).
- **Jamais livrés, donc une salle d'essai d'abord** : `thorn_wall`, `pendulum`, `cannon`, `boost_pad`, `current`, `tide`, `gravity_zone`, `mini_planet`, `balance`.
- **Coffres et clés** livrés sont figés dans `LIVRES` (`tools/levelgen/outremonde_om_objets.py`) : à chaque livraison, y copier l'entrée affichée par le générateur avant `--freeze`. `python3 tools/levelgen/outremonde_essai.py` vérifie qu'une salle ajoutée ne déplace rien.
- **Une salle livrée ne change que par son passage** (`passe`, `a_blanc`, `tools/levelgen/outremonde.py`) : le générateur pose d'abord chaque salle ordinaire telle qu'elle a été livrée, puis n'ouvre un passage ajouté depuis que là où rien d'elle ne gêne — seuls des branches, des éclats et des orbes peuvent se trouver dans la place du passage, et ils y restent ; l'escalier vient à côté. Aucune créature, aucun éclat ne disparaît ni ne bouge. Si aucune place ne convient, la case est refusée (« no way into … »). L'essai et le test « a save of a version released… » échouent dès qu'une créature ou un éclat livré manque ou a bougé (le témoin de chaque version les liste).
- **Des salles gardées ordinaires pour les coffres et les clés** (`reserver`, `tools/levelgen/outremonde.py`) : coffres et clés d'une livraison ne sont tirés que dans ses salles ordinaires, et un catalogue assez riche n'en laisserait aucune. Dès quatre salles nouvelles, une livraison en garde donc une sur cinq, jamais moins de deux (un coffre et la clé qui l'ouvre), réparties le long du chemin et prises parmi les salles en bout de chemin quand il y en a deux ; jamais une balise (une halte) ni un groupe de cases. Le générateur les nomme (« release N: … rooms kept plain for its chests and keys »). Une livraison de moins de quatre salles n'a ni coffre ni clé. L'essai inscrit douze types de plus et vérifie qu'il reste ces salles, un coffre et une clé.
- `targets` n'est pas renommé par le générateur : un levier vise une porte, jamais un objet gardé.

### b) Les ajouts, du plus rentable au moins rentable

| | Quoi | Taille | Débloque ou améliore |
|---|---|---|---|
| 1 (fait) | La fiche de chaque salle et son contrôle : champs `type`, `variante`, `mecanique`, `tension`, `recompense`, plus deux marques (« mortelle », « ferme ses portes »), à côté de `kind`, tirage qui regarde les voisines, 17 vérifications ; deux tests du monde à élargir (récompense cachée montrée par autre chose qu'un gardien ; plus d'un boss par région). Aucun code de jeu. | petit | La constellation, Les lueurs perdues, Le champion |
| 2 (fait, sauf la médaille) | La mémoire des salles réussies : porte, levier, embuscade restent acquis (section 9, « La fin d'une salle »). | moyen | Le passage retour, L'arène qui se transforme, Tenir bon, Les trois grilles, Les portes en bascule, Le code des cristaux, La caisse porteuse, La longue mèche, Le dédale des tuyaux, Pas un bruit, Le chantier abandonné |
| 3 | Des créatures à rôle, région par région : chef, nid, jumeaux, craintive, champion, ombre. Le moteur sait jouer des mécaniques d'ennemis que peu de créatures livrées emploient (la Forge noyée et les Lacs du dessous ont commencé) ; il manque les données et les dessins, déjà prévus dans le bestiaire. | petit | La tête de la meute, Le fuyard, Le champion, Celle qui te suit |
| 4 | Couleurs et clés limitées à leur salle ou à leur région, par une propriété de l'Outremonde pour ne pas changer la campagne. | petit | Rouge ou bleu, Le trésor sous verre |
| 5 (fait) | Salles hautes, larges ou carrées dans le générateur (section 9, « Les formes »). | moyen | Le grand puits, Le danger aux trousses, Le convoi, Le voyage suspendu, Le grand repère, L'antre du gardien |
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

- Aucun joueur n'a essayé une salle typée : confort, difficulté, durées, lisibilité. Le solveur, lui, a traversé les types écrits dans des mondes d'essai (section 9, « Prouver une salle ») ; les preuves des types Parcours n'ont pas été rejouées depuis leur dernière fusion.
- Le nombre de mécaniques compatibles par type (3, 2, 1) est une hypothèse ; la faisabilité des règles sur un vrai plan de 430 salles aussi : aucun placement n'a été lancé, les distances viennent d'un petit graphe de 59 salles.
- L'ordre imposé (« L'ordre des cloches ») vient d'un assemblage de circuits lu dans le code, jamais monté.
- Les 94 nouvelles variantes ont été relues une fois par deux contradicteurs (la joueuse, le moteur) ; 25 ont été refusées et réécrites, puis relues par deux autres : 13 ont encore changé de texte, puis ont été relus une fois par un contrôleur, qui n'a rien joué ; il a fait retoucher quelques mots de deux d'entre eux, « Le duel sur la pointe des pieds » et « Où l'eau s'arrête ». Les portées citées (saut lancé, ricochet, fil attrapé en vol) sont à mesurer.
- Le compte des signatures ne retire pas les variantes qui ne vont pas dans toutes les régions de leur type.
- Des idées voisines reviennent sous des types différents (la caisse ou le bloc qui devient une marche, l'attente réglée au levier avant l'épreuve) : les règles comptent par type et ne les voient pas. La section 4 nomme celles à éloigner à la main. Une règle d'écart « par idée » demanderait un champ de plus sur les 235 variantes : elle n'est pas ajoutée.
- **Huit grands repères restent à inventer**, un par région restante (le Seuil, les Sables, les Jardins, les Galeries, l'Archipel, le Ciel, les Cavernes, le Cœur) : les cinq écrits vont aux Racines, à la Cité, aux Lacs, à la Forge et aux Conduits.
- Les formes, la base et les compagnons sont menés dans d'autres sessions ; des formes, seuls Mini et la roue ont été lus, des deux autres, rien.
- Écart avec la maquette : la somme de ses 13 régions fait 4 750 salles, pas 4 800.

## 9. Écrire un type de salle

Tout se passe dans `tools/levelgen/outremonde_salles.py`. Un type du catalogue y est **une fonction**, `nom_du_type(K, R, v)` :
son nom est l'identifiant du catalogue, `K` donne les outils, `R` est la salle, `v` la variante (1 à 5). Elle bâtit la salle
**entière**, ou lève `K.Impossible("raison")` ; le tirage essaie alors un autre type. Deux modèles sont écrits et prouvés,
chacun dans sa première variante : `halte` et `porte_qui_se_referme`.

### Le plus court exemple

```python
@type_de_salle(depuis=(1,), tension=1)
def mur_qui_ment(K, R, v):
    """Ce que le joueur fait, en une ligne."""
    L = K.L
    xd, x0, x1, s = K.alcove(R, w=14, h=8)             # pas la place : lève K.Impossible
    K.fiche(R, recompense="eclats")                     # obligatoire ; lève K.Impossible si une règle l'interdit ici
    L.fake_wall(xd, R.F - 8, xd + 1, R.F, K.ROCK)
    L.shards_line(x0 + 2, R.F - 1.5, x1 - 2, R.F - 1.5, 6)
    K.tiers(R, top_limit=R.F - 12)                      # des branches dans la place qui reste
```

* `depuis` : la livraison à partir de laquelle existe **chaque variante**, cinq au plus ; `(1, 1, 2)` = les variantes 1 et 2 à la
  livraison 1, la 3 à la 2. `0` : pas encore écrite ; `(0, 1)` = la 2 seule. **La plus simple s'écrit en premier** : la 1, sauf
  pour les sept types que nomme la règle 9 (`PREMIERE`). La livraison à venir est `len(DELIVERED)` dans `outremonde.py`.
* `tension` : 0 repos, 1 calme, 2 effort, 3 pression (elle est dans la fiche du type, plus haut). `combat=True` pour les
  salles de combat.
* `forme="haute"` ou `forme="large"` : ce type demande au moins deux cases dans ce sens (voir « Les formes »).
* À l'import, le fichier vérifie que l'identifiant est au catalogue (`docs/media/outremonde_salles.json`) et prévu dans la
  région. La fréquence est lue là : ne rien recopier. Une **variante** qui ne va pas dans toutes les régions de son type (fin de la
  section 4) n'est connue que du texte : la fonction lève `K.Impossible` d'après `K.region(R.id)`. Un type `unique` (le grand repère, l'antre)
  n'est jamais tiré : rien ne le place encore.
* **Une fois livré, un type ne bouge plus** : sa fonction, ses tirages, sa ligne de registre, sa fréquence et ses régions au
  catalogue. Une variante ou un type de plus prend le numéro de la livraison à venir.

### La salle, telle que le type la reçoit

Tout se compte en **tuiles** (16 px), y vers le bas. L'intérieur va de `R.X0` à `R.x1` et de `R.Y0` à `R.F` (le sol) : 70 × 38
pour une case. `K.passages(R)` rend `{nom: (x, y)}` : `O0`…, `E0`… (portes ouest et est, de haut en bas ; x : le bord de la
salle, y : la ligne où l'on marche), `H0`…, `B0`… (trous du plafond et du sol, de gauche à droite ; x : la première des 6
colonnes du trou). **Une salle ne choisit pas ses passages** : la fonction marche avec tous, ou lève `K.Impossible`. Sont déjà
réservés : 7 × 9 tuiles devant une porte, 12 × 6 au-dessus d'un trou du sol, et l'escalier d'un trou du plafond (**19 tuiles de
large sur toute la hauteur**, déjà bâti). Si la salle a une balise, elle est posée : `R.balise` est sa colonne, et le type tiré est toujours `halte`.

`R.free(x0, y0, x1, y1)` dit si une place est libre, `R.take(...)` la réserve. **Réserver tout ce qui doit rester fermé ou
vide** : les branches de `K.tiers` et les passages des livraisons suivantes s'installent dans ce qui ne l'est pas.

Les objets se posent avec `K.L`, les méthodes de `tools/levelgen/levelkit.py` ; presque toutes rendent l'identifiant de l'objet.
Le hasard : `random` librement, jamais `random.seed`.

### Les formes

Une salle prend une case, ou un groupe de deux à quatre cases en rectangle (une lettre minuscule dans `GRID` :
[OUTREMONDE.md](OUTREMONDE.md), « Agrandir le monde »). `R.cases` dit laquelle : `(largeur, hauteur)` en cases, `(1, 1)` le plus
souvent. L'intérieur fait `72 × largeur - 2` sur `40 × hauteur - 2` tuiles, sans mur ni plafond au milieu ; `R.X0`, `R.x1`, `R.Y0` et
`R.F` sont ceux du groupe entier, et la caméra suit Nova dans toute la salle.

* **Un type qui demande une grande salle** : `forme="haute"` (`R.cases[1] >= 2`) ou `forme="large"` (`R.cases[0] >= 2`). Il ne va que là,
  et passe avant les autres dans une grande salle. Un carré convient aux deux.
* **Un type pour une seule case** : `if R.cases != (1, 1): raise K.Impossible("pensée pour une case")`, comme
  `porte_qui_se_referme`. Sans cela il est aussi essayé dans les grandes salles : il doit savoir les remplir. Même règle pour
  une seule variante : tester `R.cases` avec `v`.
* **Une salle haute a des portes à mi-hauteur**, au bas de chacune de ses cases. Sont déjà bâtis et réservés : un palier de 7 tuiles
  devant la porte et, sur 5 tuiles, des branches le long du mur jusqu'au sol (ou jusqu'à la porte du dessous). Un type n'a donc
  pas à assurer la montée, mais ses portes ne sont pas toutes au sol : lire `K.passages(R)`.
* `K.alcove`, `K.floor_spots` et les aides de sol travaillent tout en bas (`R.F`). `K.tiers` monte jusqu'en haut sans `top_limit`.

### Les aides de K

| Aide | Ce qu'elle fait |
|---|---|
| `K.fiche(R, mecanique="", recompense=…, mortelle=False, ferme=False)` | la fiche de la salle, **obligatoire**. `mecanique` : `""`, `lianes`, `sous_plateformes`, `troncs`. `recompense` : `eclats`, `coeur`, `coffre`, `objet`, `cle`, `raccourci`, `relique`, `aucune` ; l'objet annoncé doit être dans la salle. `ferme` : elle enferme Nova |
| `K.reussie(R, source, trigger, retirer=(), changer=None)` | la fin de la salle (plus bas) |
| `K.preuve(...)`, `K.sans(...)` | ce que l'outil de preuve doit vérifier (plus bas) |
| `K.alcove(R, w=14, h=8, devant=3, haut=None)` | une niche contre un mur sans porte : toit, place dedans, `devant` tuiles réservées devant, sur `haut` tuiles. Rend `(xd, x0, x1, sens)` : la colonne de la porte, le dedans, et 1 si la salle est à droite de la porte, -1 sinon. **La porte reste à poser** : `L.door(xd, R.F - h, h)` |
| `K.calme(R, x0, y0, x1, y1)` | le décor tiré au sort (plantes, lianes, lueurs) ne pose rien là : à faire sur chaque levier, lampe et porte |
| `K.passages(R)` | les passages : `{nom: (x, y)}` (plus haut) ; `for p in K.passages(R)` donne leurs noms |
| `K.objet(id)` | l'objet déjà posé, pour lire ou changer ses propriétés |
| `K.tiers`, `K.floor_spots`, `K.foe`, `K.enemy_kind`, `K.shards_over` | des branches, des colonnes de sol libres, une créature (jamais près d'une balise), la créature qui convient à la profondeur, des éclats au-dessus d'une branche |
| `K.zone(R.id)`, `K.depth`, `K.ROCK`, `K.BRANCH`, `K.DOOR_H`, `K.HOLE_W` | le mur de cristal devant la salle (`None` : route libre, exiger seulement le double saut), la profondeur, les matières, les tailles |

**Une salle abandonnée ne laisse aucune trace** : quand un type lève `Impossible`, le tirage remet les objets, les événements,
les places prises et le hasard comme avant. On peut donc renoncer à tout moment ; mieux vaut le faire tôt.

### Les mécaniques

En tuiles ; `yg` : la ligne du sol où l'objet est posé. **(essayé)** : joué dans une salle ou un petit niveau. Le reste est lu dans le
code : l'essayer d'abord seul. Trois façons de relier, pas plus : `targets` (une ou plusieurs identifiants séparés par des
virgules), un champ à part (`doors`, `waves`, `link`, `liquid`), ou un événement
`L.event(source, "déclencheur", [{"type": "action", "target": "id1,id2"}], once=True)`. Actions d'événement : `open`, `close`, `toggle`,
`activate`, `enable`, `disable`, `spawn`, `break`, `kill` ; une action que la cible ne comprend pas ne dit rien.

| Objet | Écrire | Émet | À savoir |
|---|---|---|---|
| Levier (essayé) | `L.lever(x, yg, cibles, one_shot=True)` | `activate`, `deactivate` | envoie `toggle` : il inverse |
| Levier à chrono (essayé) | `L.timed_lever(x, yg, cibles, duration=8.0)` | idem | `open`, puis `close` à la fin ; durée = distance / 9,4 × 1,45 + 1 |
| Circuit (essayé) | `L.circuit(x, y, cibles, need=2)` | rien | `need=1` : OU ; `need` = nombre d'entrées : ET. Une entrée est reconnue par `by`, que seuls les leviers donnent |
| Plaque (essayé) | `L.pressure_plate(x_gauche, yg, cibles, w_tiles=2)` | `pressed`, `released` | `open` tant qu'on pèse dessus. Une par entrée de circuit : événement avec `"params": {"by": plaque}` |
| Zone de passage (essayé) | `L.trigger(x0, y0, x1, y1, once=True)` | `enter`, `exit` | pour répéter : `once=False` ici **et** dans l'événement |
| Porte (essayé) | `L.door(x, y_haut, h, open_=False)` | rien | une tuile de large. Trappe couchée : `L.obj("door", [x*T, y*T, w*T, T], props={"open": True}, rotation=90)` (avec `T = K.T`) |
| Clé et porte de couleur (essayé) | `L.color_key(x, y, couleur)`, `L.key_door(x, y_haut, h, couleur)` | `collect` ; `open` | `red`, `blue`, `green`, `yellow` ; quatre grilles au plus dans tout le monde |
| Bombe et mur fissuré (essayé) | `L.bomb(x, yg, fuse=2.0, radius=80)`, `L.cracked_wall(x, y0, y1, w_tiles=2)` | `activate` ; `break` | `radius` en pixels ; la Bombe du sac ne casse pas ce mur |
| Embuscade (essayé) | `L.combat(x0, y0, x1, y1, doors="a,b", waves="e1,e2;e3", lock=False)` | `start`, `cleared` | créatures : `L.enemy(sorte, x, yg, patrol_tiles=6, dormant=True)` ; `;` sépare les vagues. `doors` se ferment à l'entrée, s'ouvrent à la fin : une niche posée fermée ne s'ouvre qu'à la victoire. Pas de `K.foe` ici |
| Créature | `K.foe(R, K.enemy_kind(R.id), x, yg, ronde)` | `killed`, `bossDefeated` | seuls lave, acide et magma la blessent, pas les pics |
| Faux mur | `L.fake_wall(x0, y0, x1, y1, K.ROCK)` | rien | on le traverse |
| Plateformes | `L.oneway(x0, x1, y, K.BRANCH)` (essayé), `L.moving(x, y, w, dx, dy, speed=60, active=True, triggered=False)` (essayé avec `triggered`), `L.crumble(x, y, w, delay=0.45, respawn=3.0)` (essayé), `L.beat_platform(x, y, w, period=3.0, on=1.5)` (essayé), `L.vanish_floor(x0, x1, y, respawn=…)` (essayé) | rien | `active=False` + levier : elle part quand on le tire. `triggered` : part quand Nova monte et ne s'arrête plus. Une seule `period` par salle. `vanish_floor` sans `respawn` : la salle se bloque |
| Rebond, échelle | `L.bounce(x, yg, power=430)`, `L.ladder(x, y0, y1)` | `activate` ; rien | 430 : environ 7 tuiles, 560 : 12 |
| Tuyaux, portails (essayés) | `L.pipes(ax, haut_a, bx, haut_b)`, `L.portals(ax, ayg, bx, byg)` | `activate` | par paires. Une course par un tuyau est trouvée, mais la relecture la refuse (« passe à travers un solide ») : l'outil la compte trouvée et le dit |
| Tyrolienne (essayé) | `L.zipline(xa, ya, xb, yb)` | rien | `ya < yb` obligatoire |
| Pendule (essayé), canon (essayé) | `L.pendulum(x, y_pivot, length_tiles=8)`, `L.obj("cannon", [x*T, y*T, 32, 32], props={"dir": "up", "speed": 700, "range": 240})` | rien ; `activate` | `range` en pixels ; `up`, `right`, `left`, `up_right`, `up_left` |
| Accélérateur, tapis, vent | `L.boost(x0, x1, yg, "right")` (essayé), `L.conveyor(x0, x1, yg, vitesse)`, `L.current(x0, y0, x1, y1, "right")` (essayé), `L.updraft(x0, x1, y_haut, y_bas)` | — | seul `updraft` se commande |
| Caisse | `L.carry_block(x, yg, size_tiles=2)` (essayé), `L.push_block(x, yg)` | rien | portée, elle traverse les murs ; poussée dans un coin, elle est perdue |
| Blocs de couleur | `L.color_block(x0, y0, x1, y1, "red")`, `L.color_switch(x, yg)` | `activate` | rouge plein au départ |
| Laser | `L.laser(x, y, longueur, rotation=0, on=1.5, off=1.5)` | rien | `open` l'éteint, `close` l'allume ; `off=0` : sans pause |
| Pics, liquide, dégâts | `L.spikes(x0, x1, yg)`, `L.liquid(x0, x1, y0, y1, "acid")` (essayé), `L.obj("damage_zone", [px…], props={"damage": 1, "interval": 0.8, "style": "toxic", "active": True, "visible": True})` | rien | `acid` et `lava` tuent, `water` se nage ; une `damage_zone` n'obéit qu'à `enable`, `disable`, `toggle` |
| Mur d'épines, marée (essayés) | `L.thorn_wall(x, y0, y1, trajet, speed=70)`, `L.obj("tide", [px, 16, 16], props={"liquid": id, "rise": 96, "speed": 40, "up": False})` | rien | `activate` lance le mur ; `rise` en pixels |
| Gravité | `L.obj("gravity_zone", [px…], props={"active": True})` | rien | `open`, `close` ; fermer le haut par du plein |
| Récepteur | `L.receptor(x, yg, cibles)` | `activate`, `deactivate` | demande un tir : l'Onde, prise dans `r2_1`. Le contrôle d'accès des tests C++ l'ouvre dès que la tablette de l'Onde est atteinte |
| Récompenses | `L.shard`, `L.shards_line(x0, y0, x1, y1, n)`, `L.heart(x, y)`, `L.orb("energy_orb", x, y)`, `L.obj("om_objet", [px, 16, 16], props={"objet": "fiole", "n": 1})`, `L.obj("om_coffre", [px, 32, 32], props={"sorte": "bois", "butin": [["eclat", 20]]})` | `collected` | l'orbe d'énergie revient à chaque visite, le reste jamais. Objets : ceux marqués `"pret": true` dans `data/outremonde/objets.json` |
| Texte | `L.sign(x, yg, texte)`, `L.secret(x0, y0, x1, y1, texte)` | rien | à traduire |

**Ce que Nova sait faire** : 10 × 22 pixels, 3 cœurs, 9,4 tuiles par seconde ; saut 3,6 tuiles, double saut 6,4, triple 9,1 ; Dash 4,3.
`K.zone(R.id)` à `None` : exiger seulement le double saut. Derrière un mur de cristal : le Dash en plus. Le Triple saut n'est jamais que pour un bonus.

### Ce que le tirage décide

Pour chaque salle ordinaire d'une livraison 1 ou plus, de la plus proche du Seuil à la plus lointaine : les types de la région
qui existent à sa livraison, tirés selon leur fréquence (courant 30, régulier 20, rare 10 ; unique : jamais), ceux qui demandent
une grande salle d'abord s'ils en ont une, écartés si une
règle l'interdit **ici**, essayés l'un après l'autre. Aucun ne va : un des anciens modèles (`ARCHETYPES`), compté et affiché.
Les distances se comptent en passages.

| Règle | Au tirage et à la vérification |
|---|---|
| 1 | jamais le même type à 2 passages ou moins |
| 2 | jamais la même variante à moins de 8 passages |
| 3 | une signature (type, variante, mécanique) 2 fois au plus ; halte, étal et passage retour exceptés |
| 4 | un type : 12 % des salles de la région au plus (et 30, 20 ou 10 salles selon sa fréquence) ; une variante : 3 %. 5 salles par type et 2 par variante passent toujours |
| 8 | pas deux salles de tension 3 côte à côte ; jamais 4 salles de tension 2 ou 3 de suite |
| 9 | la première salle d'un type est sa variante la plus simple (`PREMIERE` ; sinon la 1), non mortelle. « Première » : par livraison, puis par profondeur dans l'arbre des salles ; une boucle peut mener plus tôt à une autre |
| 12 | une fiche, et la récompense annoncée présente |
| 13 | pas la même récompense que la salle d'à côté ; une impasse a une récompense |
| 14 | 3 salles de combat sur 10 au plus ; 6 passages entre deux salles qui enferment (l'antre compte) ; pas de vagues sur un sol fixe |
| 16 | portes fermées, tous les passages se rejoignent : une énigme garde un trésor, jamais le passage |
| 5, 6 | affichées ; exigées (18 types, 2 exclusifs) à partir de 150 salles typées dans la région |
| 7, 11, 15 | affichées seulement : suites sans rien de neuf, repères, salles dont la troupe de créatures est déjà vue |

Depuis la 2.201.0, la 15 compte aussi au tirage : à partir de la livraison 2, les types et les variantes qui arrivent avec
la livraison sont essayés avant les autres, tant qu'aucune salle de la livraison ne les a encore. Un champion n'a qu'une
arène par région.

Les règles 10 (deux mécaniques au plus) et 17 (salles cachées), la fin de la 9 (chaque mécanique d'abord seule) et le reste de
la 15 ne sont pas jugées : à l'auteur d'y veiller. **La halte** n'est pas tirée : elle vient avec sa balise. Elle échappe aux
règles 2 et 4 et à l'impasse de la 13 ; une variante déjà vue à moins de 8 passages passe seulement après les autres.

**Pourquoi mon type n'est-il pas là ?** Le générateur l'affiche : `porte_qui_se_referme, écarté : règle 3 (signature déjà prise
2 fois) 13, pas de place pour la niche 3`.

**Ce qui est livré ne bouge pas.** Une livraison se construit avec les seules salles qui la précèdent, puis la suivante
s'accroche là où il reste de la place. Une salle typée n'est jamais redessinée : un passage ajouté plus tard n'y apporte que
son escalier, dans une place libre. Conséquence : une salle pleine n'accueille pas de voisine (surtout pas au-dessus, il faut
19 colonnes libres) ; le générateur choisit alors une autre voisine, ou s'arrête (« no way into »).

### Ce qui est vérifié à chaque lancement

Une faute arrête tout, sans rien écrire : largeur ou hauteur nulle ; `targets`, `doors`, `waves`, `link`, `liquid` ou cible
d'événement absents de la salle ; déclencheur que la source n'émet pas ; passage barré ; porte que rien n'ouvre ; levier ou
trésor **derrière la porte qu'il ouvre**. Ce dernier contrôle ne connaît ni les sauts ni le temps : « hors d'atteinte » est sûr,
« atteint » reste à prouver.

### La fin d'une salle

`K.reussie(R, source, trigger, retirer=[…], changer={id: {propriétés}})` : quand `source` émet `trigger`, la salle est réussie pour
toujours. À la visite suivante, les objets de `retirer` n'existent plus et ceux de `changer` prennent ces propriétés. Une seule
fin par salle. Une embuscade retirée emmène ses créatures.

* **Retirer la porte**, ne pas la garder ouverte : un levier, une dalle ou un événement la refermerait (refusé par le générateur).
* Un levier fini : `{"used": True, "oneShot": True}` (les deux, sinon refusé).
* Un trésor caché (`hidden`) doit être montré par ce même événement, et porter `{"hidden": False}` dans `changer`.
* `K.reussie`, `K.preuve` et `K.sans` reçoivent l'identifiant rendu par `L.heart`, `L.lever`… : si l'objet est gardé, le générateur y
  écrit son nom définitif.
* `door`, `circuit`, `tide` et `laser` **n'émettent rien**. Fin sûre d'une énigme : un `L.trigger` derrière la dernière porte, `enter`.
* **Une salle à gardien** finit par le `bossDefeated` du gardien, jamais par le `cleared` de sa zone : il arrive un instant plus tard et,
  si Nova tombe avec lui, il est perdu pour toujours.
* Un trésor qui fait foi (un butin piégé, un cœur) n'a pas besoin de fin. Une salle qui finit par un **coffre** en a besoin :
  arrivé sans la clé, il faudrait tout refaire.

### Les preuves

```python
K.preuve(R, "course", "O0", levier_du_fond, etapes=[chrono], mode="HUNDRED_PERCENT", marge=0.7,
         remplace=[(herse, {"props": {"open": True}})])
K.sans(R, [chrono], tresor)          # sans ce levier, le trésor doit être hors d'atteinte
```

* Départ et arrivée : un passage, un identifiant, ou `(x, y)` en tuiles. Un passage ajouté par une livraison suivante peut décaler
  les numéros (`E0` devient `E1`) : le générateur corrige les noms dans les preuves. Traverser la salle de passage à passage n'est pas à
  déclarer.
* **Le solveur fonce droit sur son but.** Une étape (`etapes`, toujours avec `HUNDRED_PERCENT`) le fait passer par un levier ; un
  détour (monter par-dessus un mur) se prouve en deux courses. L'ordre de plusieurs étapes n'est pas garanti : une course par
  tronçon, avec dans `remplace` la porte que le tronçon précédent a ouverte.
* `remplace` sert aussi à dire au solveur ce qu'il ne comprend pas : un sol interdit devient de l'acide (`{"type": "liquid", …}`).
* `marge=0.7` : le chrono doit suffire avec 30 % de temps en moins.
* Sans `mode`, `K.preuve` joue en `ANY_PERCENT`. `NO_DAMAGE` pour une salle de dangers.

### Prouver une salle

Une salle n'est livrée que si un programme l'a traversée et réussie. L'outil est `tools/levelgen/outremonde_preuve.py` : il n'écrit jamais
dans le dépôt, tout va dans un arbre d'essai (binaires copiés, monde et générateur à soi). Il faut `CosmicPlatformer` et `cosmic_tas`
déjà compilés. Depuis la racine du dépôt :

```
S=/un/dossier/hors/du/depot
python3 tools/levelgen/outremonde_preuve.py essai $S/controle             # l'outil marche-t-il encore ? (moins d'une minute)
python3 tools/levelgen/outremonde_preuve.py arbre $S/essai                # le jeu de build/bin ; ailleurs : --bin <dossier>
#   écrire son type dans $S/essai/tools/levelgen/outremonde_salles.py, agrandir GRID dans outremonde.py à côté, puis :
python3 $S/essai/tools/levelgen/outremonde.py --preuves $S/preuves.json
python3 tools/levelgen/outremonde_preuve.py tout $S/essai --preuves $S/preuves.json          # --salles r0_-1,r3_-1 ; --fils 1
python3 tools/levelgen/outremonde_essai.py                                # le type recopié dans le dépôt : rien de livré ne bouge
```

`tout` contrôle chaque salle typée et sort en erreur s'il manque une preuve, ou si une salle à récompense n'en déclare aucune :
**l'accès** (les passages se rejoignent sans rien ouvrir, tout ce qui est gardé est atteint en ouvrant ; ce que seule une forme ouvre est laissé à
`cosmic_tests "formes"`), **le solveur** (`cosmic_tas`, le vrai jeu) d'un passage à l'autre dans les deux sens, **les preuves déclarées**, puis **les `sans`**. Une salle ordinaire se prouve aussi, si `--salles` la nomme : traverser
seulement. Une liste qui commence par un nom à tiret s'écrit `--salles=r-1_3,…`.

Pour regarder une salle de près :

```
P=tools/levelgen/outremonde_preuve.py
python3 $P salle  $S/essai r1_1                                            # ses passages, avec leur place
python3 $P salle  $S/essai r1_1 O0 E0 --id mon_essai                       # en petit niveau ; --etapes <levier>, --pouvoirs dash, --marge 0.7
python3 $P prouve $S/essai mon_essai                                       # avec des étapes : ajouter HUNDRED_PERCENT
python3 $P acces  $S/essai mon_essai                                       # atteint ou HORS D'ATTEINTE, et ce qui ouvre quoi
python3 $P photo  $S/essai r1_1 $S/r1_1.png                                # la salle entière, sur demande seulement
```

* **« Trouvé » est une preuve ; « pas trouvé » ne prouve pas l'impossible.** Pour l'accès c'est l'inverse : « HORS D'ATTEINTE » est sûr
  pour les mécaniques qu'il connaît, « atteint » ne prouve rien. Il ignore les blocs de couleur, les zones de gravité et les tapis,
  et ne suit pas un levier qui **ferme** : portes en bascule et code des cristaux se prouvent en parcourant tous leurs états dans
  leur propre fonction.
* Une niche de moins de 2 tuiles, ou à paroi d'une demi-tuile, peut sortir « atteinte » à tort dans un `sans`.
* Ce qu'une salle réserve à une forme se déclare dans sa fiche : `R.fiche["forme_seule"] = [{"forme": "boule", "rect": [x, y, w, h]}]`
  (px du monde). L'accès laisse de côté ce qui y est gardé, comme dans les recoins des formes ; un test du jeu doit jouer
  la forme (le « parcours de la Boule » : `cosmic_tests "parcours: a course"`).
* Des créatures à tuer hors d'une arène se prouvent en les mettant dans une `combat_zone` (`remplace`). Une embuscade se prouve
  avec `mode="NO_DEATH"`.
* `marge` raccourcit toutes les `duration` de la salle, pas le `delay` d'un événement.
* Trouvés seulement avec une étape : tyrolienne, clé de couleur, levier dans le dos. Jamais passés au solveur : trajets à plusieurs
  arrêts, zone de gravité, tapis, laser, récepteur, dormeurs, gardien complet.
* Le solveur ne voit ni coffre ni marchand ; un `om_objet` y est un éclat du même nom.
* Le budget est en temps d'horloge (2 minutes par course) : sur une machine chargée, relancer avec `--fils 1` ou `--budget 5`.
* L'outil prévient quand le solveur n'a pas la simulation du jeu : recompiler `cosmic_tas`, puis refaire l'arbre.

Pour voir son type dans beaucoup de salles, retirer dans l'arbre d'essai les règles 1 à 4 (`K.interdit`). Mesuré sur les 59 salles
livrées où Nova entre : 154 trajets de porte à porte, tous trouvés, en 11 minutes.

**La liste avant de rendre un type** : une `K.fiche`, une fin si la salle garde quelque chose derrière une porte, une preuve du trésor
depuis chaque passage, une avec `marge=0.7` par chrono, un `K.sans` par serrure, `K.calme` sur les commandes, `tout` à 0 manque, et
les tests C++ sur le monde de l'arbre, où seul celui d'`outremonde_kept.txt` échoue (il attend la livraison) :
`TMPDIR=$S SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy $S/essai/bin/cosmic_tests "outremonde|formes"` (`arbre` copie aussi
`cosmic_tests` ; `TMPDIR` : deux suites lancées ensemble effaceraient sinon le même dossier d'utilisateur).

**Juger sa salle dans un monde agrandi.** Dans l'arbre d'essai, agrandir `GRID` (à l'est ou au sud seulement, tant que le repère
du Seuil n'est pas livré : au nord ou à l'ouest, le camp et les sacs des sauvegardes glisseraient), relancer le générateur de
l'arbre, puis `cosmic_tests "outremonde: |formes|vif "` depuis `<arbre>/bin`. La référence, mesurée avec une case ajoutée et
des haltes seules : tout est vert sauf `outremonde_kept.txt lists exactly…` (les noms ne sont figés qu'à la livraison). Avec
un filtre plus large (`outremonde|formes|vif |pause m`), cinq autres tests sont rouges dans un arbre même avec le monde livré,
parce qu'ils lisent des fichiers que l'arbre n'a pas : `antichambre: its film` et quatre `pause menu …`. Tout autre rouge
vient de la salle ajoutée. « vif 3 » imprime les nombres d'un monde pas encore livré au lieu de les exiger. Le contrôle
d'accès des tests connaît les porteurs d'après leurs données (`withCarriers`, `tests/test_outremonde.cpp`) : tyrolienne et
bulle à sens unique, du départ à l'arrivée ; trajet droit ou en orbite d'une plateforme mobile ; plateforme au rythme ;
aiguille d'horloge ; balancier ; tir d'un canon jusqu'à la première roche. Il ne connaît pas encore `path` et `loop` des
plateformes, la gravité, les petites planètes, les courants ni les marées : un trésor gardé atteint seulement par eux reste
« hors d'atteinte ». Depuis la 2.198.0 un magma qui ne monte pas est permis : il brûle un cœur, jamais une plaque (« vif 19 »).

### Les pièges

1. `L.oneway(x0, x1, y)` mais `L.moving(x, y, largeur, …)`, `L.crumble(x, y, largeur)` ; `L.liquid(x0, x1, y0, y1)`.
2. **Tout mur se grimpe**, sans pouvoir. Pour un mur infranchissable : `K.objet(L.solid(...))["props"]["grip"] = False`.
3. Un levier **inverse** ses cibles : deux leviers sur une porte passent par `L.circuit(x, y, porte, need=1)`. Une plaque ne donne
   pas son nom à un circuit : passer par un événement avec `"params": {"by": plaque}`.
4. Un levier à chrono n'agit pas sur une `damage_zone`, et `open` **éteint** un laser.
5. Une `combat_zone` descend jusqu'à `R.F` (c'est le centre de Nova qui compte) et commence 2 ou 3 tuiles après la porte.
6. Ne pas viser un objet gardé (éclat, cœur, coffre…) par `targets` : il change de nom. Un événement, lui, suit.
7. Ne jamais compter des éclats pour ouvrir une porte : déjà pris, ils ne reviennent pas. Compter des `energy_orb`.
8. Les `health_orb` d'une salle typée sont toutes écrites ; ailleurs dans le monde, une sur deux disparaît à l'enregistrement.
9. `hit_block` : seulement `brick`, `vine` ou `health` ; ses éclats et ses cœurs reviendraient sans fin.
10. `color_switch` bascule tous les blocs du monde, `color_key` ouvre toutes les portes de sa couleur.
11. Les coffres et les clés tirés au sort (`outremonde_om_objets.py`) ne vont jamais dans une salle typée. Un type qui donne un
    coffre pose lui-même un `om_coffre`, et sa clé doit exister ailleurs dans la même livraison.
12. Un passage ajouté plus tard à une grande salle livrée demande sa place libre : une porte à mi-hauteur, 7 colonnes le long du mur
    jusqu'en bas. Un type qui réserve tout son bord ferme ce côté aux voisines suivantes.
13. `L.shards_line` posée à `R.F - 1.5` se ramasse en courant ; plus haut, Nova en manque la moitié.
14. Une course : 9,4 tuiles par seconde. Double saut : 6,4 tuiles. Un trou sans aide : 10 tuiles au plus.
15. Tout texte lisible par le joueur a son anglais dans `data/i18n/en.json`.

**Combat : ce que les types de la famille ont appris** (butin piégé, salle-piège, arène qui se transforme).

16. Une `combat_zone` **démarre dès que Nova y entre** et ramène ses créatures ; elle n'émet que `start` et `cleared`, rien par
    vague (0,9 s entre deux vagues, sans pause possible). Pour un combat qui commence par un geste (prendre un butin) : pas de
    zone, des grilles fermées par l'événement `collected`, les dormeurs réveillés par `spawn`, et un `L.circuit(need=n)` qui
    compte les `killed` (`{"type": "open", "target": circuit, "params": {"by": creature}}`) et rouvre. Pour changer le sol
    après UNE vague : un circuit qui compte les créatures de cette vague et envoie « open » à ce qui change.
17. « open » agit sur une dalle friable (elle casse), une `tide` (elle monte), une `gravity_zone` (elle s'allume), une porte, une
    `moving_platform`, un `cracked_wall` (il éclate et émet `break`). **Pas** sur une `damage_zone`, qui attend `enable` ou
    `disable` : un `cracked_wall` visé par le circuit sert de relais, ses événements `break` font le reste.
18. Le magma (`damage_zone`, `style: magma`) brûle les créatures éveillées et Nova, sans tuer d'un coup ; `bounce: True` la
    renvoie en l'air ; `active: False`, puis `enable` par un événement retardé. L'action `warn` de la zone n'est **pas**
    transmise par les événements (`EventSystem.cpp` l'ignore) : prévenir par une bulle (`hint`) et le `delay`.
19. `K.chemin` ne compte pas un `om_objet` ni un `om_coffre` parmi ce qui ouvre : une porte fermée que seul le butin rouvre
    est refusée (« hors d'atteinte »). Ce que le butin déclenche se fait par des dalles friables `onEvent: True, respawn: 0`
    (planchers de cages) ou des grilles ouvertes qu'il **ferme**.
20. Un `om_objet` ou un `om_coffre` se pose sur du plein sous toute sa largeur, sans rien qui le touche (ni mur, ni créature).
    Une créature ne touche pas la roche : l'Akène (44 px) ne tient pas sous deux tuiles ; l'essai compte chaque contact.
21. Une créature qui marche s'arrête au bord ; la **Bogue qui charge** ne regarde pas le sol (charge à 90 px, jusqu'à 225 px) :
    une fosse de 4 tuiles au plus devant elle. Une créature voit à 130 px, en ligne droite dégagée.
22. Un levier sans cible (`L.lever(x, y, "")`) est permis : ses événements `activate` font tout. Le `delay` d'un événement
    n'est **pas** réduit par `marge` (seule la `duration` d'un levier à chrono l'est).

**Combat : ce que le solveur sait prouver, et comment le lui demander.**

23. Il ne tue que dans une arène : pour prouver « vaincre la troupe » hors d'une `combat_zone`, la preuve remplace une lampe
    (ou un décor du type) par une zone : `remplace=[(lampe, {"type": "combat_zone", "rect": …, "props": {"waves": …}})]`.
24. Il ne rejoue pas une course où un événement **réveille un dormeur** (`spawn`) : « la course trouvée ne termine pas la
    catégorie ». La preuve met la troupe debout d'avance : `remplace=[(e, {"props": {"dormant": False}})]`, et la fiche du
    type le dit. `(i, {"type": "decor"})` retire un objet de la preuve.
25. Il **n'appâte pas et n'attend pas** de lui-même. Une preuve « passive » : poser Nova et la troupe là où le geste est déjà
    fait (sur la trappe, sur la dalle qui cède, face à la fosse) et, au besoin, une cage de preuve (une porte et un toit par
    `remplace`) qui la garde à l'abri pendant que la salle travaille.
26. Avec `etapes`, les autres éclats sont retirés, et l'arrivée ne doit pas se trouver sur le chemin de l'aller (sinon la
    course s'arrête avant l'étape). Une fuite se prouve du dedans : départ dans la chambre, arrivée à 1,5 tuile dehors.
27. **Il n'attend pas la fin d'un compte** : une porte que seul le temps ouvre (`deactivate` d'un levier à chrono, circuit
    `invert`, événement retardé) n'est pas prouvable aujourd'hui, même pour une seconde, alors que la même porte ouverte tout
    de suite l'est en 3 s. « Tenir bon » attend cela (l'attente dans le solveur est un chantier d'outil). Une attente passe
    quand la porte s'ouvre par un circuit de créatures tombées (la coulée de la salle-piège : dix secondes sur un perchoir).
28. Un type dont le butin est en vue par dessein (le butin piégé) ne déclare pas de `K.sans` : rien n'y est « hors d'atteinte ».
29. L'essai des fondations (`outremonde_essai.py`) nomme ses types `essai_…` et force son tirage par `OM_FORCE="type:1,2;autre"`,
    que lit `K.batir` : pour les essais seulement, jamais pour bâtir le monde livré.
30. Dans une `combat_zone`, **toutes** les vagues sont dormantes, la première comprise : éveillée, elle se tue depuis le
    seuil avant le début du combat, et la zone la fait renaître. Une créature ne voit pas à travers un solide, mais à
    travers une branche (`oneway`) : un perchoir d'où l'on appâte est une branche.
31. Un `om_objet` de plusieurs pièces (`n` > 1) qui n'entre qu'en partie dans le sac reste en place sans émettre
    `collected` : un butin qui déclenche quelque chose est d'une seule pièce.
32. Un événement retardé ne s'annule pas : une grille qui tombe « huit secondes après » retomberait sur une salle déjà
    gagnée. La faire passer par un circuit relais (`need=1`, allumé au début, éteint par le retard, rallumé par la victoire).

33. **Ce qui vainc une créature sans la lame** : le magma (`damage_zone` de style `magma`, `coulee` ou `rising` : 1 dégât
    par `interval`, sauf dormeuses et gardiens) et les liquides mortels (`liquid` acide ou lave : la marcheuse meurt d'un
    coup, pas la volante). **Ni les pics, ni les ronces, ni les lasers, ni les bombes posées** ne blessent une créature :
    un piège à créatures bâti sur des pics ne se gagne jamais.
34. Un `liquid` acide ou lave **tue Nova d'un coup** (retour à la balise) : la salle est `mortelle`, ce que la règle 9
    interdit à la première variante d'un type. Le vif ne s'en mêle pas (« vif 18 »).
35. **Tranché (2.198.0)** : un `damage_zone` de style `magma`, `coulee` ou `toxic` brûle **un cœur, jamais une plaque**
    (`DamageInfo::pastArmour`, test « vif 19 ») : c'est ce que la fiche de l'armure disait déjà (« La lave et les liquides
    mortels ignorent l'armure »). La salle-piège (variantes 1, 2, 3, 5) et l'arène qui se transforme (variante 3) peuvent
    donc entrer au tirage ; les pics, les ronces et les lasers brisent toujours une plaque.
36. Un liquide ne s'allume ni ne se retire ; seule une `tide` le fait monter et redescendre. Un magma `rising` monte pour
    de bon : pour une mare immobile ou une coulée qu'on allume et qu'on retire, c'est le style `magma` (`active`, `enable`,
    `disable`), admis depuis la 2.198.0 (point 35).
37. **Les types de Combat encore éteints** (`ETEINT`) : `tenir_bon` (1, 3), `pas_un_bruit` (5, 1, 2), `meute` (1),
    `champion` (1). Les deux derniers ont des créatures remplaçantes (tables `MEUTE_CHEF`, `CHAMPION`) : ne pas les allumer
    avant leurs vraies créatures.
38. Le solveur **ne suit pas l'extinction d'un levier à chrono** : une fin portée par son `deactivate` n'est jamais
    trouvée, même à une seconde. « Tenir bon » garde donc le levier à chrono pour le joueur (le compte s'entend) et fait
    tout ouvrir par des événements différés partis de son `activate` ; dans la preuve, le levier devient simple.
    `remplace` **fusionne** les propriétés : pour en ôter une il faut l'écraser (`"duration": 0`), pas l'omettre.
39. Tant que le levier de la preuve reste à chrono, aucune attente n'est trouvée, quelle que soit la façon d'ouvrir.
    Levier simple, « Tenir bon » se prouve jusqu'à vingt secondes, en un palier comme en trois : chaque événement différé
    allume un `circuit` (`need=1`, `params.by`) qui vise sa grille. Les trois grilles en enfilade sont aussi le compte
    que le joueur voit. Elles s'ouvrent de l'alcôve vers l'arène : dans l'autre sens, le sas ouvert serait un abri dès le premier
    tiers du compte. (L'ouverture directe d'une porte par l'événement n'a pas été réessayée avec un levier simple.)
40. Rien n'annule un événement en attente (`EventSystem.cpp`, la file `pending_`) : pas de compte qu'on rallonge ni qu'on
    arrête (« Encore un peu », « Le poste de garde »).
41. Une `pressure_plate` ne sent que Nova, ses échos, une caisse poussée ou portée : jamais une créature. Une alarme
    qui ne doit sonner qu'une fois passe par un `cracked_wall` (« open » le brise, il émet `break` une seule fois).
42. Une créature `dormant` **n'est pas dessinée** (`EnemyAttacks.cpp`, `render`) : pour une garde qu'on voit avant de la
    réveiller, l'enfermer éveillée (une cage dont le plancher est une grille couchée de deux tuiles : la lame en
    traverse une). Une créature `boss` est aujourd'hui le gardien d'une région (nom gardé, test des antres) : un champion
    se pose sans `boss` tant que le test ne les distingue pas.
43. La lame passe une paroi d'une tuile (22 px devant Nova) : une cage a des parois de **deux** tuiles, sans prise. Une
    garde tuée avant l'alarme allumerait son circuit trop tôt : il ne se rejoue pas, et la grille ne rouvrirait plus.
44. Ce qu'on met dans `retirer` disparaît **au prochain chargement**, quelle que soit la façon dont la salle fut réussie :
    ne pas y mettre la porte d'un second trésor que la fin ne donne pas.
45. Un `solid` sans collision se dessine arrondi à la tuile, dans la matière du sol : il se lit comme une marche. Pour
    marquer un endroit sans rien y poser, un `decor`.
46. L'action `break` fait tomber une dalle **sur-le-champ** (`delay` ne vaut que sous le pas) : l'ordre doit se lire.
47. **Aux Conduits** : une créature au sol s'arrête au bord du vide, sauf celle qui saute (`hop` : le rivetin). Aucune ne
    charge : « Le taureau » (`salle_piege` 2) n'y marche pas (4 salles sur 14 sans preuve avec le fuitard, et son panneau
    parle de la Bogue) ; sa version est `salle_piege_rivetins`. Les autres variantes de `butin_piege` et `salle_piege`
    nomment en dur des créatures des Racines : `combat_aux_conduits` les joue avec celles des Conduits (éteint ;
    `OM_ALLUME="conduits"` pour prouver).
48. **Un avaloir au plus par salle** : les aspirations s'additionnent (92 px/s chacune au plus près) et Nova court à 150.
    Une troupe tirée au hasard doit le compter.

### Ce que les énigmes ont appris

Constats des cinq types d'énigmes (`portes_en_bascule`, `caisse_porteuse`, `mur_qui_ment`, `code_des_cristaux`,
`tresor_sous_verre`), chacun payé d'une salle refusée ou d'une faute prouvée à la relecture.

**Le solveur**
1. Il ne résout pas une logique : il essaie Interagir, mais ne trouve pas un ordre de leviers. Une énigme se prouve donc en deux
   moitiés. La logique : la fonction du type parcourt elle-même tous les états (levier tiré ou non, dalle foulée ou non) et
   garde le plus court ordre qui ouvre. Le trajet : une `K.preuve` par étape de cet ordre, les portes mises par `remplace`
   dans l'état que l'étape leur donne, les leviers faux figés.
2. Il soulève et lance UNE caisse, sur une suite courte : la preuve se découpe (« jusqu'à la caisse », puis « la caisse lancée,
   le trésor »), la cible du lancer est au pied d'un mur qui arrête la caisse, à moins de 7 tuiles, budget 3 minutes. Trois
   caisses à poser de suite ne se prouvent pas (« La mise qui rapporte », écrite puis retirée).
3. Une caisse posée par `remplace` (son `rect`) sur une dalle pèse dès le départ : c'est ainsi qu'on prouve la suite d'un lancer.

**Interagir**
4. Interagir choisit l'objet le plus proche : un panneau ou une seconde caisse à portée prend la place de la caisse portée
   (elle n'est pas lancée) ou du levier. Rien d'interactif à moins de 2 tuiles d'un levier ni de l'endroit d'où l'on lance.

**Caisses, portes et rayons**
5. Une caisse lancée TRAVERSE une paroi d'une tuile, porte fermée comprise : portée, elle dépasse Nova de 11 px de chaque
   côté, et le moteur ignore ce qu'elle chevauche déjà. Toute paroi qui doit arrêter une caisse a DEUX épaisseurs (deux
   portes côte à côte, deux blocs) : un seul bloc de deux tuiles ne suffit pas.
6. Une caisse lancée vole 8 tuiles et glisse 2,5 ; contre un mur de 5 tuiles ou plus, elle tombe à son pied.
7. Un rayon est un segment sans épaisseur. Il ne tue qu'avec la propriété `damage` (99) : sinon Nova le traverse, invulnérable
   après le premier coup. Le Dash rend invulnérable 0,21 s et la glissade passe sous un rayon à 12 px du sol : un rayon qui
   barre un couloir bas se pose en double, à 12 et à 5 px. Une caisse l'arrête.
8. Le Dash visé vers le haut, après un double saut, franchit 10 tuiles : aucune hauteur ne garde un trésor d'une Nova qui a
   le Dash. Seul un `power_gate` ou une porte le fait.
9. Le contrôle d'accès ne connaît ni les rayons ni les pouvoirs : pas de `K.sans` possible pour un rayon ou un `power_gate`.
   Leur anti-contournement se prouve à la main (une preuve qui doit rester « pas trouvé » dans une salle d'essai).

**Circuits**
10. Un levier et un événement de dalle (`"params": {"by": dalle}`) donnent leur nom à un circuit ; un circuit qui en commande
    un autre lui donne UNE entrée sans nom, allumée et éteinte avec lui : les circuits s'enchaînent (« dans l'ordre »).
11. `invert` sur un circuit ferme ses cibles quand il s'allume : c'est le « tout sauf ceux-là » d'un code.
12. `L.lever` veut pour cible un identifiant, pas une liste.

**Le générateur**
13. Un `om_objet` est refusé dès qu'il touche un déclencheur, un faux mur ou le rectangle d'un rayon : la fin de salle se pose
    à côté du trésor, et une cache derrière un faux mur ne donne que cœur ou éclats.
14. Une fin qui retire des portes couchées retire des planchers : ne retirer que ce qui barre, et fermer le reste par `changer`
    (`{"open": False}`), pour qu'un trésor laissé se reprenne à la visite suivante.
15. Derrière un mur de cristal (`K.zone(R.id)`), Nova a le Dash : une serrure « reviens avec le Dash » y serait fausse.
    Dans un arbre d'essai à la grille agrandie, presque toutes les salles neuves sont dans ce cas : une variante réservée à
    la route ouverte n'y sort jamais.
16. Quand toutes les salles d'une livraison sont typées, les coffres et les clés tirés au sort n'ont plus de salle ordinaire :
    `outremonde_essai.py` s'arrête à l'étape « livraison 1 » (défaut connu du générateur, pas du type).

**Les Conduits (types écrits avant la région, éteints)**
17. Un type d'une région pas encore bâtie s'inscrit quand même : sa région est dans `REGIONS` (aucune salle ne la porte, donc
    aucun tirage ne le prend) et ses variantes écrites portent la livraison `ETEINT` (999) au lieu d'un numéro ; un `depuis`
    tout à 0 est refusé par la règle 9. La livraison de la région remplace `ETEINT` par son numéro. Pour l'essayer : dans
    l'arbre d'essai seulement, `ETEINT = 1` et `PREVUS["racines"] |= PREVUS["conduits"]`.
18. **Tuyaux.** Le solveur les prend (debout sur une bouche, il entre et ressort) : une preuve par tuyau, de bouche en bouche.
    Le contrôle d'accès suit leurs liens : `K.sans` sur la dernière paire marche. Un tuyau envoie `activate` quand on y
    entre : c'est la dalle d'un « tourniquet ». `L.pipes` et `L.portals` nomment leurs objets d'après un compteur qu'ils
    n'avancent pas : deux appels de suite donnent les mêmes noms ; créer les tuyaux par `L.obj` et relier `link` à la main.
19. **Dessiner au mur du fond** : `L.solid(…, layer="bg_decor", collision=False)` trace un trait d'une tuile (le trajet d'un
    tuyau, d'après les vrais liens). Un `om_objet` sous un tel trait est refusé : garder les traits hors des trésors.
20. **Bombes.** Rayon mesuré du centre de la bombe au rectangle du mur ; à 32 px, une bombe n'ouvre que le mur qu'elle touche
    presque (les murs empilés à 5 tuiles restent debout). Elle revient après 4 s et se rallume au toucher. Une bombe en
    allume une autre par un événement sur son `activate` (envoyé quand elle éclate). Le générateur refuse une bombe
    enfermée, même allumée par un levier (« hors d'atteinte ») : « À distance » attend que le contrôle d'accès suive
    levier → bombe → fissure.
21. **Le noir.** `dark_zone` n'assombrit que si Nova est dedans, et un `om_objet` y est refusé (éclats ou cœur seulement).
    Aucune `light` ne s'allume ni ne s'éteint. Ce qui luit selon son état : une porte FERMÉE (orange ; couchée, c'est un
    plancher lumineux qu'un levier fait apparaître), un rayon qui clignote (le loger dans une fente close), un levier
    (orange, puis turquoise une fois tiré), une bombe allumée.
22. **L'eau.** Une `tide` montée par un levier se prouve en deux états (`remplace` : `{"up": True}`). Ce que l'eau donne et
    que rien d'autre ne donne, c'est une montée sans limite : garder le trésor à plus de 14 tuiles du dernier sol, sous un
    toit, l'entrée du puits en bas — sinon on saute du bord sur la corniche. Le levier au fond de la cuve, réutilisable :
    aucun état n'enferme. Les parois de la cuve ne retiennent rien : le liquide est une zone, pas un fluide.
23. La marge 0.7 de l'outil de preuve ne resserre que la durée d'un `timed_lever`, pas le délai d'un événement. La resserrer à la main :
    délai = course mesurée ÷ 0,7, arrondi au demi-pas supérieur (la porte de la réaction en chaîne : 1,25 s de course, 2 s).

**Éteinte** : une variante écrite et prouvée qu'aucune livraison n'a allumée porte `ETEINT` dans `depuis` (0 reste « pas
écrite ») ; la livraison qui l'allume remplace `ETEINT` par son numéro. Le registre refuse une livraison qui s'en approche.

**Les types des Conduits écrits** (la vérité est `depuis` dans le code) :
- `dedale_tuyaux` : variantes 1, 3, 4, 5 écrites, éteintes ; prouvées au solveur dans 4, 4, 3 et 4 salles d'essai, de bouche en bouche.
- `longue_meche` : variantes 1 et 3 écrites, éteintes ; 4 salles d'essai chacune, sans blessure.
- `lueurs_perdues` : variantes 1 et 2 écrites, éteintes ; 4 salles d'essai chacune (le solveur ne voit pas le noir : seul le trajet est prouvé).
- `eau_a_regler` : variante 1 écrite, éteinte ; 4 salles d'essai, eau basse et eau haute, sorties comprises.

### Ce que les défis ont appris

Écrit par la session des défis facultatifs (`constellation`, `trois_grilles`, `epreuve_du_pouvoir`, `passage_retour`, `etal`).

1. **Ce qui est caché doit être montré par la fin de la salle.** Un objet `hidden` demande un événement dont la source et le
   déclencheur sont ceux de `K.reussie`, avec une action `spawn` sur lui, et `changer={id: {"hidden": False}}`. Sinon le jeu
   refuse le monde (« objet caché que rien ne montre »). `outremonde_preuve.py tout` ne le voit pas : lancer aussi
   `cosmic_tests "the world as built"` dans l'arbre d'essai.
2. **Compter N choses distinctes.** Un circuit compte ses entrées par leur nom (`params.by`). Un circuit qui agit sur un autre
   circuit n'envoie pas de nom : toutes ses entrées n'en font qu'une. Chaque source vise donc le compteur elle-même, avec son `by`.
3. **Le compte d'un circuit ne se remet pas à zéro.** `reset` n'est pas une action d'événement, et une étoile prise ne revient
   pas dans la visite. C'est ce qui manque à `constellation` 4 (d'un seul trait) : une action qui vide le compte d'un circuit et
   fait reparaître ce qui a été ramassé.
4. `L.trigger` ne joue qu'une fois par défaut : `once=False` pour une zone qui doit resservir.
5. Un `om_objet` se pose à l'unité (`n: 1`, plusieurs objets côte à côte) : avec `n` plus grand, un sac presque plein le duplique.
   Son identifiant est renommé `objet_…` par le générateur ; il ne se pose pas sous un déclencheur.
6. **« Impossible sans tel pouvoir » ne se déclare pas.** `K.sans` et `acces` jouent avec tous les pouvoirs du monde. On le
   vérifie à la main : `salle` puis `prouve` sans `--pouvoirs`. « Pas trouvé » n'est pas une preuve : garder de la marge dans
   les mesures.
7. Mesures prises au solveur : deux sauts sans Dash passent 13 tuiles de vide, pas 15 ; saut, saut, Dash en passe plus de 20 ;
   trois sauts montent de 9 tuiles. Un mur `grip: False` empêche aussi le saut mural.
8. **Les étapes d'une preuve.** Le solveur tient pour franchie une étape placée derrière le départ. Une zone qui déclenche la
   même chose qu'un éclat de preuve fausse la course : la remplacer par un décor (`remplace`). `marge` raccourcit les
   `duration`, pas les `delay` des événements.
9. Des créatures à battre hors d'une embuscade se prouvent en remplaçant leur compteur par une `combat_zone` (`remplace`), en
   mode `NO_DEATH`.
10. Un levier à minuterie ne se tire pas pendant que sa minuterie court ; il se retire ensuite. Tout ce qu'il a ouvert doit donc
    supporter un second essai sans rien donner deux fois.
11. Une récompense derrière une grille qui retombe demande une sortie de l'intérieur (un levier dans la loge).
12. **Traduction.** Un mot en minuscules d'un panneau qui est aussi une clé JSON lue par le C++ (« boutique », « prix ») fait
    entrer cette clé dans le catalogue comme un texte à traduire : `extract.py --check` signale alors deux manques. Reformuler.
13. **L'arbre d'essai.** Avec une grille agrandie, le test de `outremonde_kept.txt` échoue toujours : c'est attendu. Un monde
    qui contient un `etal` échoue aussi sur « outremonde objets: the world as built » tant que ce test veut un seul marchand,
    au Seuil.
14. Quand assez de types tiennent pour typer toutes les salles d'une livraison, aucun coffre ni clé n'est tiré, et
    `outremonde_essai.py` s'arrête faute de ligne « for LIVRES » : c'est un défaut du générateur, pas du type.

Écarts aux fiches, acceptés pour l'instant :

- **Récompenses.** `constellation` 2 donne une grande fiole et `constellation` 5 une étoile filante ; `trois_grilles` donne des
  éclats (bronze), deux fioles (argent) et une étoile filante (or) ; `epreuve_du_pouvoir` 2 donne une étoile filante et la 3
  deux orbes. Les fiches parlent de clé, de fragment de réceptacle ou de coffre : un coffre veut sa clé dans la même livraison,
  et clés et fragments sont comptés par le générateur (piège 11).
- **`passage_retour`** est un raccourci, pas un « retour seulement » : tous les passages d'une salle doivent se joindre sans
  rien ouvrir.
- **`etal`** (1 l'étal fixe, 2 le marchand assiégé) est écrit et prouvé, mais **éteint** : `depuis=(ETEINT, ETEINT)`. Il vend à la
  boutique « epicerie ». L'allumer demande deux choses. D'abord le test `tests/test_outremonde_objets.cpp`, cas « the world as
  built — chests, their keys, the shop » : chaque `om_marchand` doit aujourd'hui être dans la salle `seuil`, et le compte est
  fixe (`CHECK(shops == 2)`, l'Épicerie et la Brocante) ; la règle à écrire est « ceux du Seuil, plus un par salle dont la fiche
  dit `type: etal` ». Ensuite `outremonde_essai.py`, dont `om()` nomme un étal par sa boutique (`om_marchand:epicerie`) : deux
  étals de la même boutique s'y écrasent.

### Ce que les parcours ont appris

Le solveur prouve ce qu'on lui demande, pas le geste de la salle. Ce qui suit a coûté une salle refaite chacun.

1. **Le solveur ne sait pas attendre** (dans une fosse, sur une souche, sur un quai) et ne quitte pas un porteur pour le rejoindre.
   Un danger « à laisser passer » se prouve en segments : la course jusqu'à l'abri, puis l'abri jusqu'à la suite avec le danger
   déjà placé au-dessus (`remplace`). Une salle qui n'existe que par l'attente ne se prouve pas : ne pas l'écrire.
2. **Il ne revient pas chercher un éclat manqué.** Une ligne d'éclats se prouve par son dernier éclat en étape, l'arrivée au bout ;
   une longue course, en deux fois par un point de passage.
3. **Une étape est un nom d'objet** (une lanterne `L.light` suffit). Des coordonnées passent dans `outremonde_preuve.py` mais
   `outremonde_essai.py` les compte « inconnus ».
4. **Un éclat est gardé** : le test C++ veut que `LevelAnalyzer` l'atteigne, et il ne connaît ni tyroliennes, ni trajets de
   plateformes mobiles, ni `beat_platform`, ni aiguilles. La parade : poser le trésor sur une corniche à marchepied (un appui
   8 tuiles plus bas : le Triple saut y monte, pas le double saut), que la mécanique de la salle sert sans pouvoir.
5. **`om_objet` et `om_coffre`** reposent à 12 px au-dessus d'un `solid` plein (`y*T - 28`), jamais sur un `oneway` (le générateur
   s'arrête : « has no floor under it »), et ne touchent aucun autre objet, zones `trigger` comprises.
6. **Tyrolienne** : départ 1,5 tuile au-dessus du quai et 0,5 au-delà de son bord (on la saisit en quittant le bord), une étape à
   mi-câble. La cavalière a les pieds 24 px sous le câble : un éclat à moins de 2 tuiles sous lui se prend sans lâcher.
7. **Porteurs mobiles** : `oneway=True`. Un porteur plein fait traverser Nova (« passe à travers un solide »).
8. **Les contournements se mesurent en diagonale** : une branche 6 tuiles plus haut à 12 tuiles de côté suffit à un double saut.
   Doubler de `grip: False` les murs, piliers et toits voisins du trésor, et fermer ce qui le surplombe.
9. **Un levier sans chrono n'émet que `activate`** ; un mur de ronces arrivé au bout ne repart qu'après une mort (pas d'action de
   remise à zéro) : ne pas bâtir une salle sur son retour.
10. **Réserver tout ce qu'on creuse ou pose** (`R.take`, panneau compris) et couvrir chaque panneau et levier d'un `K.calme`,
    sinon l'essai échoue en « décor sur un levier ou un panneau ».
11. **Arbre d'essai** : des groupes seulement hors des lignes et colonnes livrées ; garder une référence « halte seule » des tests
    C++ et juger ses types par la différence. Après `extract.py`, restaurer `tools/i18n/catalog.json` s'il ramène un texte d'autrui.
12. **Faire relire par un tiers avant de rendre** : la relecture a prouvé dix défauts dans des salles toutes « prouvées ».

**Les Conduits, famille Parcours (écrit, prouvé, éteint).** `contre_courant` (variantes 1, 4, 5) et `piste_elan` (1, 2) sont à la
fin de `outremonde_salles.py`, inscrits avec `ETEINT` : aucun tirage ne les voit avant que la livraison de la région ne leur
donne son numéro. Pour les essayer, un arbre d'essai rend `"conduits"` dans `region()` et remplace `ETEINT` par 1.

13. **Le vent (`current`) déplace, il ne donne pas de vitesse** : il s'ajoute à la course (150 px/s), tant que la boîte de Nova
    touche son rectangle. Un vent de face de 100 se remonte à 50 px/s ; à 150 et plus, on n'avance plus à pied. Il pousse aussi
    qui se tient immobile : un appui où l'on doit se poser reste hors du rectangle (22 px au-dessus de l'appui), et le trésor
    aussi. Un vent vers le bas de 120 écrase le saut (12 px au lieu de 58) : quatre rangs deviennent infranchissables.
14. **`current` ne se commande pas** (aucune action), et **`updraft` ne porte que Nova qui plane** (pouvoir `glide`) : sans ce
    pouvoir, il ralentit seulement la chute. « Les colonnes d'air » et tout souffle lancé par un levier attendent une ligne de
    moteur (donner à `current` les actions `open` / `close` / `toggle` d'`updraft`).
15. **L'accélérateur (`boost_pad`) ne vaut qu'au bord** : au sol, hors de lui, 700 px/s retombent à 150 en 0,3 s ; un tapis
    (`conveyor`) déplace sans donner de vitesse au saut. Le saut lancé à 700 passe 16 et 17 rangs de vide, le double saut 13 ; avec le Dash
    (plus de 20) l'accélérateur n'est plus nécessaire : la largeur seule ne tient pas un pouvoir en échec. En l'air, tenir la direction freine (1100) plus que la lâcher (450).
16. **Prouver que la mécanique compte** : `K.sans` ne sert pas ici (l'analyseur ignore le vent et l'accélérateur). Ôter la
    mécanique dans le monde d'essai et rejouer la preuve : elle doit échouer (fait : vent sous les auvents, piste sans
    accélérateur).
17. **Une salle typée ne reçoit aucune créature** que son type ne pose pas. Les huit créatures des Conduits, posées à la main
    sur le trajet de `porte_qui_se_referme`, `sol_interdit`, `danger_aux_trousses` et `grand_puits` (6 salles, 48 essais) :
    46 tiennent ; seule la ligne d'éclats suivie en tombant du grand puits casse (rivetin, girovanne dans le puits), et la
    montée du pan de la porte coûte un cœur (rivetin, grenaillon). Le solveur ne dit rien de l'injustice ressentie : un type
    qui veut des créatures les pose lui-même, hors du trajet prouvé. Un tapis (`conveyor`) ne barre que sous un plafond
    bas : sinon on le saute.
18. **Mini ne se prouve pas encore** : ni le solveur ni l'analyseur ne connaissent une forme, et `cosmic_tests "formes"` ne
    sait que marcher tout droit dans un passage à une seule fissure. `dans_la_machine` attend un départ « en Mini » pour le
    solveur.

#### Les grandes salles et l'étal (second lot des défis)

Trois types écrits et prouvés dans un monde d'essai, tous **éteints** : rien n'entre dans un tirage.

| Type | Variantes écrites | Éteint par | Prouvé (monde d'essai) |
|---|---|---|---|
| `grand_repere` | 1, l'arbre creux (Racines), une ou deux cases de large | fréquence « unique » (poids 0), et `depuis=(ETEINT,)` | 13 salles, dont 3 de deux cases |
| `antre_du_gardien` | 1, l'arène fermée, pour le Ver des conduits | fréquence « unique », `depuis=(ETEINT,)`, et aucune salle des Conduits au générateur | 2 salles |
| `etal` | 1 et 2 | `depuis=(ETEINT, ETEINT)` | 9 salles par variante |

- **Éteindre.** Le tirage ne garde qu'une variante dont `0 < depuis <= livraison` : `ETEINT` (999) l'écarte de toute livraison, et le
  registre refuse `0` partout pour un type neuf. La session qui livre remplace `ETEINT` par son numéro.
- **Prouver un type éteint ou unique.** Dans l'arbre d'essai seulement : lire `ETEINT` comme `1`, donner un poids aux « unique »,
  puis `OM_FORCE=type:variantes`.
- **Placer un grand repère (demande à la session qui agrandit le monde).** `grand_repere` demande une salle d'une case, ou de
  deux cases de large, dont le sol est libre sur 21 colonnes et 33 rangs (43 colonnes pour deux cases) ; les passages peuvent être
  à l'ouest, à l'est, au plafond ou au sol hors de cette bande. Il faut au générateur : une liste « telle case = tel repère »
  (comme l'antre a sa lettre `A` dans la grille) qui appelle `TYPES["grand_repere"].batir(K, R, 1)` avant le tirage, un seul par
  région et par variante, à 8 passages au moins d'un autre repère, et son nom dans la fiche de la salle pour la carte.
- **L'antre du Ver.** 60 tuiles sur 16, une seule porte (ouest ou est). Le cœur est dans une loge dont la grille est tenue par
  l'arène : elle ne se lève qu'au gardien vaincu, et c'est ce que la preuve joue (`NO_DEATH`, 35 s de combat, 8 dégâts reçus : le
  combat est dur). L'inscrire avec `combat=True` changerait la règle 14 pour l'antre livré : il est inscrit sans. La musique est
  celle de l'antre des Racines, faute d'une musique du Ver.
- **Placer un antre (demande à la même session).** Le jeu veut chaque gardien dans une salle de sorte « gardien »
  (`tests/test_outremonde.cpp`, `guardians == lay.count("gardien")`) : bâti par le type dans une salle ordinaire, l'antre du Ver
  fait échouer ce seul contrôle. Il faut donc que la case de l'antre soit déclarée comme telle par le générateur (la lettre `A`
  d'aujourd'hui, par région), qui appellera `TYPES["antre_du_gardien"].batir(K, R, 1)` au lieu de `room_antre`, et des salles de
  région `conduits` dans `region()` (`REGIONS` la connaît déjà).
- **Les créatures des Conduits.** `halte`, `passage_retour`, `constellation`, `trois_grilles` et `epreuve_du_pouvoir` ne posent
  aucune créature : rien n'y change. Seul `etal` 2 en pose (`K.enemy_kind`, au sol) : rejoué avec fuitard, rivetin, grenaillon,
  avaloir, cornevent et lichevent à la place des créatures des Racines, 9 salles, 0 manque, 3 dégâts au plus. Aucune variante
  nouvelle n'a été nécessaire. Les volantes (girovanne, cymbalune) n'y sont jamais tirées.
- **Non vérifié.** L'achat et la sauvegarde à un étal hors du Seuil sont joués (test « lives, purse and bag are kept », le
  premier marchand du monde d'essai étant un étal) : la bourse et le sac sont justes après l'achat. Mais le dernier contrôle de ce
  test échoue là : après une chute, la fiole achetée n'est plus dans le sac sauvegardé, alors qu'elle y reste au Seuil. La cause
  n'est pas trouvée. La pause et le sac ouverts devant un étal ne sont pas joués.

---

[← Retour à L'Outremonde](OUTREMONDE.md)

## 10. Garnir (2.209)

La dernière passe du générateur (`tools/levelgen/outremonde_garnir.py`, appelée tout au bout de
`outremonde.py`, après les créatures de la découverte et les embuscades) remplit chaque salle (`kind` « salle »,
typée ou non) jusqu'à environ 80 % de sa place. Elle ne déplace rien de ce qui est posé avant elle : les ids
déjà livrés restent les mêmes.

- **La mesure** : chaque objet de jeu (pas le décor, pas les zones) couvre sa boîte agrandie de 4 tuiles ; on compte
  la part de l'intérieur de la salle (sans sa bordure d'une tuile) ainsi couverte. Les grandes dalles (plus du quart
  de la salle) et ce qui touche le bord ne comptent pas.
- **Ce qui est gardé libre** : les portes, les trous, les places au sol déjà livrées, les zones calmes, la balise,
  une marge autour de chaque objet (plus large dans une salle typée).
- **Ce qu'elle pose, dans cet ordre** : une niche à pouvoir (porte de l'Onde ou du Dash, roche fêlée et sa bombe, ou
  une poche de trois briques sous un toit), une liane qui pousse d'un bloc frappé (11 tuiles), puis des branches
  (5, 6 ou 8 tuiles, à portée de saut de ce qui les porte) jusqu'à la cible, dont une ou deux en orbite.
- **Encore sous la cible (2.212)** : des branches au-dessus des créatures (leur boîte seule compte, sans marge),
  la plus haute d'abord, même sans gain tant que le vide reste à portée ; puis, dans une salle ordinaire (ni typée,
  ni halte, ni à balise, ni à dalle), des créatures volantes (Samarelle, Phyllie) là où le vide en l'air est le
  plus grand, à trois tuiles de toute autre créature, jusqu'à deux de plus que ce que la salle veut à la découverte.
  Une salle déjà au-dessus de la cible ne change pas d'un octet. Ce qui reste sous 80 % : les salles où une
  corniche du Triple saut (32 colonnes sans appui), une cheminée ou ce qui est livré au sol gardent le vide, et les
  salles dont l'épreuve est le vide.
- **Des mécanismes en série (2.213, 2.214)** : les salles ordinaires (ni typées, ni halte, ni à balise, ni à
  dalle ; choisies par leur nom, `zlib.crc32` de l'id, pour que le hasard des autres reste le même) changent toutes
  les branches posées ici en un même mécanisme, répété, dès qu'il y en a trois. « Rythme » : des appuis au rythme
  qu'on traverse par-dessous comme une branche (`oneway`, nouveau dans le jeu), allumés 2 s sur 3, avec une demi-période
  d'écart sur leurs voisins à portée de saut (du bas vers le haut) ; une fois sur deux en « vague », l'écart suivant
  leur place d'un mur à l'autre (le temps éteint balaie la salle). « Tapis » : un tapis roulant sur chaque branche,
  70 px/s, un sens sur deux, et jusqu'à trois tapis au sol (6 à 10 tuiles libres, 60 px/s). Les chemins de la salle
  ne passent pas par ces branches (posées après tout le reste) : ils ne changent pas. Résultat 2.213 : 723 appuis
  au rythme dans 101 salles (340 en vague), 704 tapis dans 110. « Effrite » (2.214, le dernier tiers) : chaque
  branche devient une plateforme friable traversable par-dessous (`oneway`, nouveau dans le jeu), qui cède 0,45 s
  après qu'on s'y pose et repousse 3 s plus tard : 748 dans 93 salles.
- **Une niche cachée (2.221)** : juste après la liane, avant les branches, une salle ordinaire non calme sur trois
  sortes tirées par son nom reçoit une petite pièce secrète à quatre fragments (ou trois), posée sur un appui libre
  (le sol d'abord) : « liane » — un bloc invisible (`hit_block` `invisible`, on le trouve en sautant dessous) dont la
  liane de 8 cases mène à une niche sous un toit, avec sa zone secrète et son message ; « couleur » — un interrupteur
  et des blocs du groupe de la salle (`group`) : la marche bleue n'est là qu'une fois l'interrupteur touché, la bouche
  rouge de la niche se ferme alors, un second interrupteur dedans la rouvre ; « minuterie » — un levier à 6 s qui fait
  paraître deux marches vertes (`color` `green`) jusqu'à la niche. Seul ce que les pièces prennent doit être vide (une
  tuile autour de la niche), le chemin du saut sans rien de dur (une branche se traverse, une créature bouge) ; aucun
  appui ne doit mener à une niche « liane » ou « minuterie » sans son mécanisme. Si la sorte de la salle n'y tient
  pas, les deux autres sont essayées (les plus rares d'abord). Résultat : 142 lianes, 11 couleurs, 16 minuteries,
  dans 169 salles.
- **Ce qu'elle ne pose pas** : bouclier et téléportation attendront que leurs tablettes soient dans le monde ; les
  salles où le sol est l'épreuve (la montée, sol interdit, danger aux trousses…) ne reçoivent que la niche et la
  liane, jamais de branches.
- **La caméra** : chaque salle a son recul (0,75 dans une salle d'une case, 0,6 au-delà) ; une salle cachée garde
  la vue du jeu.
- **Les espèces rares** : au sol, une sur dix (une sur cinq passé 40) est une espèce plus rare, selon la profondeur :
  Lumignon dès 20, Baliveau dès 30, Couvain dès 40 (un seul nid par salle).
- **Vérifié** : `outremonde_preuve.py tout … --acces-seul` sur toutes les salles (passages, gardés atteints, rien
  perdu) ; les courses du solveur sur les salles typées seulement.

## 11. La force selon la distance (2.210, simulation 36)

Plus loin du Seuil, les **mêmes** créatures sont plus fortes. Après la passe Garnir, `outremonde.py` écrit sur chaque
créature placée (jamais un gardien ni un champion, `boss`) la propriété `force` de sa salle :
`min(2, 1 + 0,25 × (profondeur // 20))` — × 1 jusqu'à 19, × 1,25 de 20 à 39, × 1,5 de 40 à 59, × 1,75 de 60 à 79,
puis × 2. Le jeu (`Enemy::strengthen`, appelé par `EnemySpawnEntity::respawn`) multiplie par la force ses PV, ses
coups (contact et attaques, 50 au plus) et le vif qu'elle rapporte, et la fait attaquer (force + 1) / 2 fois plus
souvent (sa « pression » : ses temps de recharge divisés d'autant). Une force de 1 ou moins ne change rien : les
niveaux de la campagne et les anciennes parties gardent leurs empreintes (`kRankingGeneration` 9) ; la coopération
passe à 19 (une partie d'une version plus ancienne est refusée, les records gardés).
