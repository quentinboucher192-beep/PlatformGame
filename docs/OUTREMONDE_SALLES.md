[← Retour à L'Outremonde](OUTREMONDE.md)

# L'Outremonde : catalogue des types de salles

**État** : validé par le joueur le 22 décembre 2026. Les choix par défaut de la dernière section sont donc retenus, tant qu'il n'en change pas un. Deux types sont écrits dans le générateur (`halte`, `porte_qui_se_referme`) ; aucune salle livrée n'en vient encore. Pour en écrire un autre : section 9.

47 types, 141 variantes, 8 familles. **35 types se construisent avec le moteur d'aujourd'hui**, sans rien y ajouter ; 5 attendent des créatures ou un petit réglage, 7 attendent les formes, la base ou les compagnons.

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

Tension : 0 repos, 1 calme, 2 effort, 3 pression. Fréquence : courant (jusqu'à 18 salles par région), régulier (jusqu'à 10), rare (5 au plus), unique.

## 2. Les fiches

### Parcours

#### 1. La porte qui se referme (`porte_qui_se_referme`)

Nova tire un levier : une porte s'ouvre au loin pour quelques secondes, avec un compte à rebours visible. Il faut repérer le trajet au calme, puis le courir d'une traite.

- **Réussi quand** : Nova est passée ; le trésor est derrière, et un second levier sans chrono rouvre de l'intérieur.
- **Mécaniques** : `lever`, `door`, `oneway`, `bounce_pad`, `ladder`, `crumble_platform`, `moving_platform`, `updraft`, `trigger`
- **À construire** : rien
- **Variantes** : (a) Préparer la course : la route est coupée, on pose d'abord les raccourcis avec des leviers sans chrono, puis on part. (b) Le relais : chaque levier à chrono donne accès au suivant ; trois tronçons sans repos. (c) Le pont compté : le levier ne lance pas une porte mais une plateforme ou un souffle d'air, pour N secondes.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, La Cité des engrenages, Les Galeries de poussière, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil, Archipel (pas de couloir), Lacs sous l'eau.
- **Récompense** : clé, coffre ou réserve d'éclats. **Durée** : 3 min. **Fréquence** : courant. **Tension** : 2.
- **Ce qui le distingue** : Le joueur choisit quand il part et recommence sans dégât ; dans « Le danger aux trousses », c'est le danger qui décide.
- *Vient de* : parcours 3.

#### 2. Le sol interdit (`sol_interdit`)

Aller d'un bout à l'autre sans jamais poser le pied par terre. On invente sa ligne en l'air avec les murs, les branches et les rebonds.

- **Réussi quand** : La porte du trésor s'ouvre au départ et se referme dès que Nova touche le sol ; elle est encore ouverte si l'on n'a pas touché.
- **Mécaniques** : `trigger`, `door`, `bounce_pad`, `oneway`, `crumble_platform`, `bubble`, `solid`, `light`
- **À construire** : rien
- **Variantes** : (a) Le grand saut mural : presque aucune plateforme, seulement des piliers. (b) Un appui, une fois : les appuis s'effondrent, l'aller et le retour ne passent pas par les mêmes. (c) Les dos gelés : on fige des créatures volantes avec une Fiole de givre (objet du sac) et on marche dessus ; les tuer, c'est se priver du chemin.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, Les Jardins à l'envers, Les Galeries de poussière, Le Ciel des épaves. **Pas de sens** : Seuil, Archipel (il n'y a pas de sol).
- **Récompense** : coffre, objet, éclats posés haut. **Durée** : 3 min. **Fréquence** : courant. **Tension** : 2.
- **Ce qui le distingue** : C'est une consigne, pas un danger : on peut tout rater sans perdre un cœur.
- *Vient de* : parcours 4, combat 12 « Sur le dos des bêtes ».

#### 3. Le danger aux trousses (`danger_aux_trousses`)

Nova passe un seuil et un danger se met en marche derrière elle. Elle doit atteindre le bout avant d'être rattrapée, en choisissant ses sauts à la volée.

- **Réussi quand** : Le mur s'enfonce dans la roche au tournant : simple passage, avec les éclats pris en route.
- **Mécaniques** : `trigger`, `thorn_wall`, `damage_zone`, `crumble_platform`, `spikes`, `oneway`, `checkpoint`
- **À construire** : rien pour la fourche et le butin (mur d'épines, jamais livré : une salle d'essai d'abord) ; petit pour la montée : éteindre la pastille « Lave » du HUD quand la lave est arrêtée
- **Variantes** : (a) La fourche : chemin bas sûr et pauvre, chemin haut risqué et riche ; on décide en courant. (b) Le butin qui pèse : le mur ne part que lorsqu'on prend l'objet au fond d'un cul-de-sac, et il faut ressortir. (c) La montée : le bas devient mortel (lave montante), on lit une paroi vers le haut ; mortelle, balise juste avant.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, Les Jardins à l'envers, Les Galeries de poussière, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil, Archipel (pas de couloir), Ciel (trop ouvert).
- **Récompense** : éclats en route, objet, fragment de réceptacle au sommet. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : Seul type où l'on n'a pas le temps de réfléchir.
- *Vient de* : parcours 1 + 2.

#### 4. Le grand puits (`grand_puits`)

Nova se laisse tomber et dirige sa chute vers des niches aperçues en passant. Freiner, se décaler, se rattraper au mur : on corrige au lieu de sauter.

- **Réussi quand** : Simple passage : plusieurs fonds, un seul riche ; les niches manquées restent à prendre par l'échelle.
- **Mécaniques** : `solid`, `spikes`, `oneway`, `updraft`, `snowflake`, `current`, `ladder`, `shard`
- **À construire** : rien dans une salle de 40 tuiles de haut ; moyen (une fois pour tout le générateur) pour de vrais puits de deux cases : salles hautes
- **Variantes** : (a) De flocon en flocon : descente lente, on change de porteur avant qu'il ne fonde. (b) Le fil d'éclats : une ligne d'éclats dessine la chute parfaite ; c'est la trajectoire qui rapporte. (c) Le vent de travers : un courant pousse pendant la chute, il faut viser à côté.
- **Régions** : Les Racines suspendues, Les Conduits, L'Archipel des lunes. **Pas de sens** : Seuil, Jardins (la chute y va vers le haut : « La tête en bas »).
- **Récompense** : éclats, une clé dans la niche la plus difficile. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : Seule salle où la gravité fait le trajet.
- *Vient de* : parcours 5 + exploration 15.

#### 5. Le voyage suspendu (`voyage_suspendu`)

Traverser un vide accrochée : d'un câble à une tige, d'une tige à un canon. Tout est dans l'instant où l'on lâche.

- **Réussi quand** : Simple passage vers la corniche d'en face ; les lâchers difficiles mènent aux éclats.
- **Mécaniques** : `zipline`, `pendulum`, `cannon`, `ladder`, `flash_vine`, `bounce_pad`
- **À construire** : rien (pendule et canon jamais livrés : une salle d'essai d'abord)
- **Variantes** : (a) Le réseau de gares : plusieurs câbles se croisent, on arrive ailleurs selon l'endroit où l'on lâche. (b) La forêt de balanciers : on grimpe à la tige, on attend l'élan, on se lance. (c) La batterie de canons : chacun tire droit, on choisit dans lequel retomber.
- **Régions** : Les Racines suspendues, Les Jardins à l'envers, Le Ciel des épaves. **Pas de sens** : Seuil, Lacs, Conduits (plafond bas).
- **Récompense** : éclats sur les lignes, objet dans une gare cachée. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : On ne contrôle ni la vitesse ni la direction, seulement le moment du lâcher.
- *Vient de* : parcours 6.

#### 6. Le convoi (`convoi`)

Nova monte sur un porteur qui part et doit y rester pendant que la salle l'attaque. On esquive sur place, dans deux tuiles de large.

- **Réussi quand** : Le porteur arrive au quai ; la récompense n'est accessible que de là.
- **Mécaniques** : `moving_platform`, `bubble`, `laser`, `spikes`, `enemy`, `trigger`
- **À construire** : rien (les trajets à plusieurs arrêts, `path`, n'ont jamais servi dans un niveau livré)
- **Variantes** : (a) Tomber à côté : le porteur passe sous des obstacles ; on le quitte, on court en parallèle, on le rattrape. (b) Deux wagons : deux trajets croisés, on saute de l'un à l'autre selon ce qui arrive. (c) L'ascenseur assiégé : une nacelle étroite monte sous les attaques des créatures ; on défend quelques tuiles.
- **Régions** : Les Racines suspendues, La Cité des engrenages, Le Ciel des épaves. **Pas de sens** : Seuil, Conduits (trop étroits), Sables.
- **Récompense** : coffre au quai, éclats à saisir en route. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : La salle avance à sa vitesse et le joueur tient sa place ; ailleurs c'est lui qui avance.
- *Vient de* : parcours 7 + combat 13 « L'ascenseur assiégé ».

#### 7. La piste d'élan (`piste_elan`)

Prendre de la vitesse sur une piste et la garder jusqu'au grand saut final. Glisser sous, sauter par-dessus, ne jamais buter.

- **Réussi quand** : Le saut lancé passe le vide ; sans élan on retombe dans une cuvette qui ramène au départ.
- **Mécaniques** : `boost_pad`, `conveyor`, `solid`, `cannon`, `zipline`
- **À construire** : rien (accélérateur jamais livré : mesurer d'abord la portée du saut lancé) ; plus tard, pentes et loopings pour la forme Boule : moyen
- **Variantes** : (a) Contre les tapis : certains tapis freinent, on choisit les voies qui portent. (b) Le tremplin à étages : selon la vitesse gardée, on atteint la corniche basse, moyenne ou haute. (c) La descente glissante : aucun accélérateur, l'élan vient des chutes, et il faut savoir s'arrêter.
- **Régions** : Les Conduits, Les Sables creux, Le Ciel des épaves. **Pas de sens** : Seuil, Racines (lieu touffu), Galeries (on ne voit pas l'obstacle).
- **Récompense** : éclats en file, objet sur la corniche haute. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Rien ne poursuit : on court pour aller loin, pas pour survivre.
- *Vient de* : parcours 8.

#### 8. Au pas de la mesure (`pas_mesure`)

Traverser une salle dont les appuis apparaissent et disparaissent en cadence. On écoute, on compte, on saute avant que l'appui n'existe.

- **Réussi quand** : Simple passage, ou coffre au bout de la phrase.
- **Mécaniques** : `beat_platform`, `laser`, `escapement`, `clock_hand`, `gear`, `flash_vine`, `time_field`
- **À construire** : rien ; une seule horloge par salle (les plateformes au rythme suivent celle du niveau, les lasers celle de leur zone)
- **Variantes** : (a) Question et réponse : deux chemins alternés, ce qui s'éteint en haut s'allume en bas. (b) L'aiguille : on court sur une aiguille qui tourne tant qu'elle n'est pas trop penchée. (c) La bulle lente : roues et crans trop rapides, et une bulle de temps à atteindre pour les prendre au ralenti.
- **Régions** : Les Racines suspendues, La Cité des engrenages, Les Jardins à l'envers. **Pas de sens** : Seuil, Sables, Archipel.
- **Récompense** : éclats sur les temps, coffre à la fin. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : La difficulté est dans le temps, pas dans l'espace.
- *Vient de* : parcours 9.

#### 9. À contre-courant (`contre_courant`)

Remonter un vent ou un courant qui repousse Nova, d'abri en abri. Tenir la direction, gagner un peu, se poser au calme, repartir.

- **Réussi quand** : Le calme de l'autre côté ; au retour, la même force ramène vite et gratuitement.
- **Mécaniques** : `current`, `updraft`, `liquid`, `slow_zone`, `spikes`, `lever`
- **À construire** : rien pour un vent constant (jamais livré) ; petit pour des rafales : donner à `current` les actions que `updraft` a déjà
- **Variantes** : (a) Le vent de côté : il ne freine pas, il déporte ; chaque saut se vise à côté. (b) Les colonnes d'air : un levier choisit laquelle souffle ; on monte avec, on passe dessous sans. (c) Le delta : trois courants sous l'eau, on change de veine à l'embranchement.
- **Régions** : Les Conduits, Les Lacs du dessous, Le Ciel des épaves. **Pas de sens** : Seuil, Cité, Cavernes, Galeries.
- **Récompense** : éclats dans les veines, objet dans l'abri que le vent fait manquer. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : La force est continue et fait partie du terrain ; dans la piste d'élan elle vient d'un point et se garde.
- *Vient de* : parcours 12 + exploration 14 (souffle).

#### 10. La tête en bas (`tete_en_bas`)

Passer du sol au plafond et du plafond au sol pour contourner ce qui bloque. On lit la salle dans les deux sens et on choisit sur quelle face franchir chaque obstacle.

- **Réussi quand** : La niche du trésor n'est ouverte que d'une des deux faces.
- **Mécaniques** : `gravity_zone`, `lever`, `solid`, `spikes`, `door`
- **À construire** : rien (zone de gravité jamais livrée : une salle d'essai d'abord ; plafond plein obligatoire)
- **Variantes** : (a) Les bandes : zones fixes alternées, on change de gravité en plein vol. (b) Le grand retournement : un levier bascule toute la salle, le même couloir se parcourt deux fois. (c) Le levier du plafond : celui qui ouvre la porte du sol n'est atteignable qu'à l'envers.
- **Régions** : Les Jardins à l'envers, L'Archipel des lunes, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil, Racines, Sables (la surprise y serait gâchée).
- **Récompense** : coffre visible dès l'entrée, éclats au plafond. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : C'est Nova qui se retourne ; dans « Rouge ou bleu » ce sont les blocs qui changent.
- *Vient de* : parcours 10 + énigmes 14 + exploration 14 (sol et plafond).

#### 11. Le tour des lunes (`tour_des_lunes`)

Faire le tour de petites planètes et sauter de l'une à l'autre. Le saut part droit vers le dehors : tout est dans le point de départ.

- **Réussi quand** : Simple passage vers la dernière lune ; un tour complet ramasse la ceinture d'éclats.
- **Mécaniques** : `mini_planet`, `shard`, `spikes`, `cannon`, `grapple_point`, `moving_platform`
- **À construire** : rien (petites planètes jamais livrées : une salle d'essai d'abord ; pouvoirs et attaques au repos dans leur champ)
- **Variantes** : (a) La chaîne de lunes : la bonne sortie est à un endroit précis de chaque lune. (b) La ceinture d'épines : on tourne en sautant par-dessus, dans les deux sens. (c) La lune cachée : on saute dans le vide en suivant une traînée d'éclats.
- **Régions** : Les Jardins à l'envers, L'Archipel des lunes, Le Ciel des épaves. **Pas de sens** : Conduits, Sables, Galeries, Cité, Seuil (plafonds bas).
- **Récompense** : éclats en ceinture, fragment sur la lune isolée. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Ni haut ni bas fixes, aucun pouvoir : que du placement.
- *Vient de* : parcours 11.

### Combat

#### 12. Le butin piégé (`butin_piege`)

Un trésor est posé en vue, sans garde. Dès que Nova le prend, les issues se ferment et les créatures surgissent : on choisit l'instant, donc on prépare la salle avant.

- **Réussi quand** : Les portes se rouvrent ; le butin est déjà gardé, et la salle reste calme pour toujours.
- **Mécaniques** : `om_objet`, `om_coffre`, `heart_container`, `enemy`, `door`, `circuit`, `crumble_platform`
- **À construire** : rien
- **Variantes** : (a) La fuite : une porte reste ouverte huit secondes ; filer sans combattre est permis. (b) Le sol cède : on tombe dans une fosse habitée et il faut remonter. (c) Le gardien du coffre : on ouvre avec sa propre clé, en sachant que cela réveille quelque chose.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil.
- **Récompense** : le trésor lui-même : clé, objet, coffre. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : Le combat est une conséquence qu'on a choisie.
- *Vient de* : combat 1 + exploration 5 (gardien du coffre).

#### 13. L'arène qui se transforme (`arene_changeante`)

Tenir deux ou trois vagues dans une salle close dont le sol change après chacune. La bonne place de la première vague devient la mauvaise à la deuxième.

- **Réussi quand** : La dernière vague tombe, les portes et l'alcôve s'ouvrent.
- **Mécaniques** : `combat_zone`, `enemy`, `door`, `circuit`, `crumble_platform`, `damage_zone`, `moving_platform`, `gravity_zone`
- **À construire** : rien ; hors des passages obligés tant que la victoire n'est pas gardée
- **Variantes** : (a) Le sol s'ouvre : la dalle du centre disparaît, il reste deux bords. (b) La gravité bascule : Nova finit le combat depuis le plafond. (c) Le magma gagne : à chaque vague, un morceau de sol brûle ; les îlots sûrs rétrécissent.
- **Régions** : Les Racines suspendues, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil, Archipel, Conduits.
- **Récompense** : éclats ou coffre en fer. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : Le seul type à vagues annoncées ; une arène à sol fixe est interdite par la règle 14.
- *Vient de* : combat 2.

#### 14. La salle-piège (`salle_piege`)

Les créatures sont trop nombreuses pour la lame, mais la salle peut les vaincre. Nova sert d'appât, les attire au bon endroit, puis déclenche.

- **Réussi quand** : Une lampe par créature tombée ; la dernière ouvre la porte.
- **Mécaniques** : `enemy`, `lever`, `door`, `crumble_platform`, `damage_zone`, `liquid`, `circuit`
- **À construire** : rien (seuls la lave, l'acide et le magma blessent les créatures : ni pics, ni lasers, ni bombes posées)
- **Variantes** : (a) La trappe : tirer le levier quand elles sont dessus. (b) Le taureau : aucun levier ; faire charger la Bogue dans la fosse et s'écarter. (c) La coulée : le magma balaie le sol dix secondes, il faut être perché avant.
- **Régions** : Les Racines suspendues, La Forge noyée, La Cité des engrenages. **Pas de sens** : Lacs (l'eau ne les tue pas), Archipel, Seuil.
- **Récompense** : éclats, coffre en bois. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Frapper est le mauvais réflexe.
- *Vient de* : combat 7.

#### 15. Pas un bruit (`pas_un_bruit`)

Traverser une salle semée de dalles sans en toucher aucune. Une dalle enfoncée ferme le trésor et réveille la garde.

- **Réussi quand** : Trésor atteint grille ouverte, sans combat ; sinon, vaincre la garde rouvre : l'erreur coûte, elle ne bloque pas.
- **Mécaniques** : `pressure_plate`, `enemy`, `door`, `circuit`, `moving_platform`, `oneway`, `carry_block`
- **À construire** : rien ; petit pour montrer les dormeurs (un ennemi endormi est invisible aujourd'hui : il surgit)
- **Variantes** : (a) Le plafond : tout le sol est piégé, on traverse par le haut. (b) L'alarme utile : on la sonne exprès, car la garde vaincue ouvre une seconde alcôve. (c) Le colis : on traverse avec une caisse qui, posée sur une dalle, sonne aussi.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Cité des engrenages, Les Galeries de poussière, Le Ciel des épaves. **Pas de sens** : Forge (trop agitée), Lacs (on nage au-dessus), Seuil.
- **Récompense** : clé, coffre. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Le combat est la punition.
- *Vient de* : combat 8.

#### 16. Tenir bon (`tenir_bon`)

Tirer le levier ferme la salle et lance un compte à rebours visible. Il faut survivre jusqu'au bout : esquiver vaut mieux que frapper.

- **Réussi quand** : Le compte s'éteint, les portes et l'alcôve s'ouvrent.
- **Mécaniques** : `lever`, `circuit`, `door`, `enemy`, `laser`, `crumble_platform`, `pressure_plate`
- **À construire** : rien
- **Variantes** : (a) La peau de chagrin : les plateformes tombent une à une. (b) Le poste de garde : rester sur une dalle ; chaque absence referme la grille. (c) La pluie de rayons : aucun ennemi, des lasers qui s'allument l'un après l'autre.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, Les Cavernes de cristal. **Pas de sens** : Seuil, Archipel, Ciel.
- **Récompense** : clé, coffre en fer, éclats. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : La victoire vient du temps, pas du nombre de créatures vaincues.
- *Vient de* : combat 14.

#### 17. Le champion (`champion`)

Affronter une seule créature hors norme, avec un nom et une barre. On apprend sa défense particulière, puis on l'exploite.

- **Réussi quand** : La grille s'ouvre sur une clé d'argent ; le champion ne revient jamais.
- **Mécaniques** : `enemy`, `combat_zone`, `door`, `om_objet`, `om_coffre`, `solid`
- **À construire** : petit : une créature-champion par région (données et dessins), rien dans le moteur ; un test à élargir, qui compte aujourd'hui un seul boss par région
- **Variantes** : (a) L'écorcé : une armure à casser, passer derrière lui. (b) La garde de face : tourner plus vite qu'il ne se retourne. (c) Le rôdeur : sa ronde traverse deux ou trois salles ; on choisit où l'affronter, ou on passe dans son dos.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Seuil.
- **Récompense** : clé d'argent ou coffre en fer. **Durée** : 4 min. **Fréquence** : rare. **Tension** : 3.
- **Ce qui le distingue** : Une seule phase, une seule idée ; toujours plus petit que le gardien de la région.
- *Vient de* : combat 3 + 4.

#### 18. La tête de la meute (`meute`)

Un groupe est invincible, ou se renouvelle sans fin, tant qu'une cible précise tient debout. On la repère, puis on perce jusqu'à elle.

- **Réussi quand** : La cible tombe, le reste s'écroule ou fuit ; la sortie ne dépend que d'elle.
- **Mécaniques** : `enemy`, `door`, `circuit`, `combat_zone`
- **À construire** : petit : trois rôles de créature par région (chef, nid, jumeaux) ; le moteur sait déjà les jouer, aucune créature livrée ne s'en sert
- **Variantes** : (a) Le chef en retrait : passer par-dessus la mêlée pour l'atteindre. (b) Le nid : une source fait naître des créatures sans fin ; les combattre ne sert à rien, il faut la détruire. (c) Les jumeaux : l'un relève l'autre ; les user ensemble, les achever à quelques secondes d'écart.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil.
- **Récompense** : éclats, coffre en bois. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : La question est « qui d'abord ? », pas « où me placer ? ».
- *Vient de* : combat 5 + 10 + 11.

#### 19. Le fuyard (`fuyard`)

Une créature craintive porte le trésor et s'éloigne dès qu'elle voit Nova. On la rabat vers un cul-de-sac ou on lui coupe la route par le haut.

- **Réussi quand** : Elle tombe, la grille du trésor s'ouvre.
- **Mécaniques** : `enemy`, `door`, `lever`, `circuit`
- **À construire** : petit : une créature craintive par région (fuite de 480 px au plus, déjà dans le moteur)
- **Variantes** : (a) La souricière : fermer deux portes au levier avant de l'approcher. (b) Le terrier : elle se téléporte, il faut viser l'endroit où elle arrive. (c) La troupe : trois fuyards, un seul porte la clé.
- **Régions** : Les Racines suspendues, Les Sables creux, Le Ciel des épaves. **Pas de sens** : Seuil, Conduits (étroits), Forge, Cité.
- **Récompense** : éclats en nombre, parfois une clé. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : C'est Nova qui fait peur : aucun danger, tout est dans la trajectoire.
- *Vient de* : combat 6.

#### 20. Celle qui te suit (`ombre_suiveuse`)

Une ombre refait exactement le chemin de Nova, une seconde et demie derrière elle. Ni s'arrêter ni revenir sur ses pas : on dessine une boucle propre en touchant les dalles de la salle.

- **Réussi quand** : La dernière dalle ouvre la sortie et l'ombre se dissipe.
- **Mécaniques** : `enemy`, `pressure_plate`, `circuit`, `door`
- **À construire** : petit : une seule créature-ombre, réutilisable partout (la mécanique `shadow` existe, jamais livrée)
- **Variantes** : (a) Le cul-de-sac : il faut prévoir sa boucle avant d'y entrer. (b) L'ombre fragile : se retourner au bon moment et la frapper. (c) Deux retards : une ombre à une seconde, une autre à trois.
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
- **Variantes** : (a) Tout sous les yeux : trois leviers, quatre portes, une seule salle. (b) Le levier enfermé : un levier est derrière une porte qu'il faut d'abord ouvrir. (c) Ponts et rayons : les leviers lancent des plateformes et coupent des lasers au lieu d'ouvrir.
- **Régions** : Les Racines suspendues, Les Conduits, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, Les Cavernes de cristal. **Pas de sens** : Seuil, Archipel et Ciel (trop ouverts), Sables.
- **Récompense** : clé d'argent ou coffre. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : On raisonne sur des causes et des effets.
- *Vient de* : énigmes 2.

#### 22. Le code des cristaux (`code_des_cristaux`)

Un indice est donné par le décor : cristaux allumés, hauteurs, nombre de fleurs. On le cherche, on le comprend, puis on le recopie avec des leviers ou des dalles.

- **Réussi quand** : Une grille s'ouvre par étape juste ; la dernière libère le trésor.
- **Mécaniques** : `lever`, `pressure_plate`, `circuit`, `door`, `key_door`, `decor`, `light`
- **À construire** : rien (l'ordre imposé se fait par assemblage de circuits et de grilles : à éprouver en premier)
- **Variantes** : (a) Le miroir : la moitié gauche de la salle est le modèle, la droite est à remettre en symétrie. (b) L'ordre des cloches : quatre dalles à fouler dans le bon ordre. (c) L'indice ailleurs : la fresque est dans la salle voisine, il faut s'en souvenir.
- **Régions** : Les Racines suspendues, Les Jardins à l'envers, Les Cavernes de cristal. **Pas de sens** : Forge (pas le temps de lire), Seuil, Archipel.
- **Récompense** : fragment de réceptacle, clé de cristal. **Durée** : 3 min. **Fréquence** : rare. **Tension** : 1.
- **Ce qui le distingue** : On observe et on recopie ; les portes en bascule, elles, se déduisent.
- *Vient de* : énigmes 3 + 9.

#### 23. La caisse porteuse (`caisse_porteuse`)

Soulever une caisse, la porter, la lancer, et la poser là où elle sert : sur une dalle, comme marche, ou devant un rayon.

- **Réussi quand** : La dalle reste enfoncée, la porte reste ouverte, Nova passe.
- **Mécaniques** : `carry_block`, `pressure_plate`, `door`, `laser`, `balance`
- **À construire** : rien ; petit pour un vrai bouton « remettre la caisse » : transmettre l'action `reset` (elle existe, les événements ne la passent pas)
- **Variantes** : (a) Une caisse, deux dalles : tenir l'une soi-même, l'autre avec la caisse, dans le bon ordre. (b) Le bouclier : la caisse coupe le rayon d'un laser et ouvre un couloir. (c) Le contrepoids : charger un plateau de la balance pour monter sur l'autre.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Galeries de poussière, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Archipel (la caisse ignore la gravité des lunes), Jardins, Seuil.
- **Récompense** : clé, coffre. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : Le seul type où l'on transporte un poids et où sa place est la réponse. Avec l'Hélicoptère, la caisse se portera au crochet.
- *Vient de* : énigmes 4.

#### 24. La longue mèche (`longue_meche`)

Une bombe posée s'allume quand Nova la touche. Choisir laquelle allumer pour ouvrir le mur fissuré, puis s'écarter à temps.

- **Réussi quand** : Le mur éclate et découvre une chambre.
- **Mécaniques** : `bomb`, `cracked_wall`, `lever`, `door`
- **À construire** : rien ; petit pour que la Bombe du sac brise aussi ces murs (elle ne le fait pas aujourd'hui)
- **Variantes** : (a) Réaction en chaîne : trois bombes, trois murs, on court derrière les murs qui tombent. (b) À distance : un levier allume une bombe enfermée ; trouver lequel. (c) Le bon mur : une seule fissure sur trois mène au trésor.
- **Régions** : Les Conduits, La Forge noyée, Les Cavernes de cristal. **Pas de sens** : Lacs, Archipel, Seuil.
- **Récompense** : coffre, bombes pour le sac. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Une action à préparer, sans retour en arrière immédiat, puis une fuite courte.
- *Vient de* : énigmes 7.

#### 25. Le dédale des tuyaux (`dedale_tuyaux`)

La salle est coupée en compartiments fermés, reliés seulement par des tuyaux. On dresse la carte dans sa tête pour atteindre celui du trésor.

- **Réussi quand** : Nova sort dans le bon compartiment ; un tuyau ramène toujours au début.
- **Mécaniques** : `pipe`, `portal`, `solid`, `door`, `lever`
- **À construire** : rien
- **Variantes** : (a) Tuyaux muets : tous pareils, on apprend en essayant. (b) Portails de couleur : les couleurs disent les paires, il faut entrer avec le bon élan. (c) Le tuyau condamné : sa grille s'ouvre depuis un autre compartiment.
- **Régions** : Les Conduits, L'Archipel des lunes, Les Cavernes de cristal. **Pas de sens** : Lacs (on n'entre dans un tuyau que debout), Seuil.
- **Récompense** : coffre, clé. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : On s'oriente ; presque aucun saut difficile.
- *Vient de* : énigmes 8.

#### 26. Rouge ou bleu (`rouge_ou_bleu`)

Toucher le cristal échange deux mondes : les blocs rouges se vident quand les bleus se remplissent. On choisit quand basculer pour avoir un sol devant soi.

- **Réussi quand** : Nova atteint le trésor en ayant basculé au bon endroit.
- **Mécaniques** : `color_block`, `color_switch`
- **À construire** : petit : limiter la bascule à la salle (aujourd'hui elle retourne tous les blocs du monde entier)
- **Variantes** : (a) Deux étages : le cristal du bas prépare le haut. (b) Bascule en vol : le cristal est au milieu du saut, on atterrit sur ce qui n'existait pas. (c) La cage : la bascule ouvre devant et ferme derrière.
- **Régions** : La Cité des engrenages, Les Jardins à l'envers, Les Cavernes de cristal. **Pas de sens** : Seuil, Racines, Ciel.
- **Récompense** : coffre, éclats. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Un seul interrupteur change toute la salle, souvent en plein saut.
- *Vient de* : énigmes 11.

#### 27. À deux avec soi-même (`echo_de_soi`)

La salle repart en arrière toutes les dix à quinze secondes et un écho de Nova rejoue ce qu'elle vient de faire. Elle tient d'abord la dalle pour l'écho, puis passe la porte pendant que l'écho la tient.

- **Réussi quand** : Elle franchit la porte que son écho lui ouvre.
- **Mécaniques** : `time_loop`, `nova_echo`, `pressure_plate`, `lever`, `door`
- **À construire** : rien (déjà utilisé dans un raid ; l'écho ne sait ni utiliser un pouvoir ni porter une caisse)
- **Variantes** : (a) Tenir la porte : une dalle, une porte. (b) Double dalle : Nova et l'écho sur deux dalles en même temps. (c) Le relais : l'écho tire le levier lointain pendant que Nova attend à la porte.
- **Régions** : La Cité des engrenages, Les Galeries de poussière, Le Cœur de l'Outremonde. **Pas de sens** : Racines (trop tôt), Archipel, Lacs, Seuil.
- **Récompense** : fragment de réceptacle, coffre en cristal. **Durée** : 5 min. **Fréquence** : rare. **Tension** : 1.
- **Ce qui le distingue** : Le joueur planifie ses propres gestes.
- *Vient de* : énigmes 12.

#### 28. L'eau à la bonne hauteur (`eau_a_regler`)

Des leviers montent et baissent l'eau. Haute, elle porte Nova vers les corniches ; basse, elle découvre les passages du fond : on visite la salle dans ses deux états.

- **Réussi quand** : La porte du fond est ouverte et l'eau au niveau voulu.
- **Mécaniques** : `tide`, `liquid`, `lever`, `door`, `current`
- **À construire** : rien (marée jamais livrée : une salle d'essai d'abord ; ni souffle ni noyade dans le moteur)
- **Variantes** : (a) L'ascenseur : le bon levier est noyé, il faut nager jusqu'à lui et se poser au fond. (b) Deux bassins : un levier vide l'un et remplit l'autre. (c) Le gué de lave : baisser la lave découvre un passage ; jamais sans prévenir.
- **Régions** : Les Conduits, La Forge noyée, Les Lacs du dessous, Le Cœur de l'Outremonde. **Pas de sens** : Ciel, Archipel, Seuil.
- **Récompense** : coffre, cœur. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : On change la hauteur du monde, pas des portes.
- *Vient de* : énigmes 13 + exploration 14 (eau haute, eau basse).

### Secrets

#### 29. Le trésor sous verre (`tresor_sous_verre`)

Nova voit un trésor qu'elle ne peut pas encore prendre et lit ce qui lui manque. Son geste : retenir l'endroit, aller chercher la réponse ailleurs, revenir.

- **Réussi quand** : La barrière cède, le trésor est pris et ne revient pas.
- **Mécaniques** : `power_gate`, `grapple_point`, `updraft`, `om_coffre`, `heart_container`, `color_key`, `key_door`, `sign`, `light`
- **À construire** : rien ; pour la clé de couleur, quatre grilles au plus dans tout le monde tant qu'une clé ouvre partout (petit : la limiter à sa région)
- **Variantes** : (a) La serrure à pouvoir : le symbole du pouvoir manquant flotte sur la barrière. (b) La clé d'à côté : la clé est deux ou trois salles plus loin, au bout d'une boucle. (c) Deux coffres, une clé : les tablettes disent ce qu'ils contiennent, on choisit, et on reviendra pour l'autre.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Cœur (rien ne vient après).
- **Récompense** : coffre, cœur, fragment de réceptacle. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : La solution n'est jamais dans la salle : c'est lui qui fait revenir.
- *Vient de* : énigmes 1 + 5, exploration 5.

#### 30. Le mur qui ment (`mur_qui_ment`)

La salle paraît vide ou sans issue. On cherche ce qui cloche, et on traverse le bon mur.

- **Réussi quand** : Le mur devient transparent, le message de secret s'affiche.
- **Mécaniques** : `solid`, `secret_area`, `sign`, `light`, `decor`, `shard`, `hit_block`, `pipe`
- **À construire** : rien (petit au générateur : poser d'abord la cache, puis écrire la phrase d'après ce qui existe vraiment)
- **Variantes** : (a) La trace : un éclat à moitié pris dans la pierre, une lumière sans source. (b) L'intrus : quatre alcôves semblables, une seule diffère. (c) La phrase lue ailleurs : trois tablettes dans trois salles, chacune nomme la suivante.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Les Cavernes de cristal. **Pas de sens** : Ciel (peu de murs).
- **Récompense** : cœur, clé de cristal, éclats. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : Aucun mécanisme : on regarde.
- *Vient de* : énigmes 6 + exploration 13.

#### 31. Les lueurs perdues (`lueurs_perdues`)

La salle est noire. On avance de lueur en lueur et on la rallume morceau par morceau pour voir où aller.

- **Réussi quand** : Le dernier levier révèle la traînée qui mène au trésor.
- **Mécaniques** : `dark_zone`, `light`, `lever`, `energy_orb`, `laser`, `checkpoint`, `enemy`
- **À construire** : rien ; petit pour une vraie lampe qui s'allume, moyen pour la Lanterne portée
- **Variantes** : (a) La traînée : chaque levier montre la suite du chemin. (b) Le balayage : la seule lumière est un laser qui clignote ; mémoriser pendant l'éclair, avancer pendant le noir. (c) Les yeux : certaines lueurs sont des créatures.
- **Régions** : Les Conduits, Les Sables creux, Les Galeries de poussière. **Pas de sens** : Ciel, Seuil, Forge (trop de lueurs).
- **Récompense** : éclats, clé. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : C'est l'information qui manque, pas le chemin ; jamais de chute mortelle dans le noir.
- *Vient de* : énigmes 10 + parcours 13a.

### Exploration et repos

#### 32. La halte (`halte`)

Nova souffle, se soigne, regarde et choisit la suite. Aucun danger dans la salle.

- **Réussi quand** : Aucune : simple passage ; la balise s'allume.
- **Mécaniques** : `checkpoint`, `health_orb`, `sign`, `light`, `emitter`, `lever`, `door`, `ladder`
- **À construire** : rien
- **Variantes** : (a) La clairière : une balise au bord du chemin. (b) La croisée : trois ou quatre sorties qui disent ce qu'elles promettent ; un levier ouvre une route et ferme l'autre. (c) Le belvédère : on grimpe à une longue-vue ; l'image part vers un lieu encore hors d'atteinte, puis revient.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : aucune.
- **Récompense** : soin, balise, un renseignement vrai. **Durée** : 1 min. **Fréquence** : courant. **Tension** : 0.
- **Ce qui le distingue** : Seule salle sans rien à réussir.
- *Vient de* : exploration 1 + 3 + 4.

#### 33. L'étal (`etal`)

Dépenser sa bourse et comparer ce qu'on peut porter : clé, fiole, bombe ou rien.

- **Réussi quand** : L'achat lui-même.
- **Mécaniques** : `om_marchand`, `sign`, `door`, `enemy`, `circuit`
- **À construire** : rien pour un autre étal de Lumen ; petit par boutique nouvelle (articles et dessin) ; moyen pour le Marchand errant
- **Variantes** : (a) L'étal fixe : au bout d'un détour, jamais loin d'une balise. (b) Le marchand assiégé : battre les créatures relève sa grille. (c) Le Marchand errant (plus tard) : le trouver est le jeu.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Cœur.
- **Récompense** : ce qu'on achète. **Durée** : 2 min. **Fréquence** : rare. **Tension** : 0.
- **Ce qui le distingue** : Seule salle où l'on dépense.
- *Vient de* : exploration 2.

#### 34. Le passage retour (`passage_retour`)

Nova arrive par l'autre côté d'un mur déjà vu, le reconnaît et ouvre un raccourci vers une balise.

- **Réussi quand** : Elle ressort dans une salle connue.
- **Mécaniques** : `pipe`, `door`, `lever`, `zipline`, `moving_platform`, `portal`, `carry_block`, `pressure_plate`
- **À construire** : rien pour le toboggan (un tuyau sans lien est déjà un sens unique) ; moyen pour une porte qui reste ouverte : la mémoire des salles
- **Variantes** : (a) Le toboggan : tuyau ou tyrolienne, retour seulement. (b) La grille : un levier du côté intérieur l'ouvre dans les deux sens. (c) La porte jumelle : apporter une caisse au socle réveille un portail vers une salle lointaine.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : aucune.
- **Récompense** : le raccourci. **Durée** : 2 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : Il change la carte, pas la salle.
- *Vient de* : exploration 8 + 9.

#### 35. Le chantier abandonné (`chantier`)

Apporter des matériaux et remettre un lieu en état : la salle change pour toujours. On revient avec ce qu'il faut.

- **Réussi quand** : Le pont, la fontaine ou le logis est réparé et sert.
- **Mécaniques** : `sign`, `door`, `moving_platform`, `om_marchand`
- **À construire** : moyen, après la base : un objet du monde qui prend N objets du sac, et la mémoire des salles
- **Variantes** : (a) Le pont : il ouvre une branche. (b) La fontaine : la salle devient une halte. (c) Le logis : son occupant part tenir boutique au Seuil.
- **Régions** : Le Seuil, La Forge noyée, Le Ciel des épaves. **Pas de sens** : Cœur.
- **Récompense** : la salle transformée, un plan. **Durée** : 3 min. **Fréquence** : rare. **Tension** : 0.
- **Ce qui le distingue** : Seule salle où l'on donne.
- *Vient de* : exploration 10.

### Défis facultatifs

#### 36. La constellation (`constellation`)

Toucher les étoiles de la salle ; chacune allume une lampe au-dessus de la porte. On trace un parcours qui passe partout.

- **Réussi quand** : Le compte est bon, la porte s'ouvre.
- **Mécaniques** : `energy_orb`, `circuit`, `door`, `crumble_platform`, `bud`, `light`
- **À construire** : rien (des orbes d'énergie, jamais des éclats : un éclat déjà pris ne revient pas et bloquerait la porte)
- **Variantes** : (a) Cinq sur huit : on choisit les étoiles les moins chères. (b) Le fil : une seule est visible, chacune fait paraître la suivante, jusqu'à une cache. (c) L'éclosion : elles sont sur des fleurs qui s'ouvrent à l'approche et se referment.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Seuil (sauf un jeu d'accueil).
- **Récompense** : clé, éclats ou raccourci. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : But complet, sans chrono et sans déduction : la salle calme des défis.
- *Vient de* : exploration 6 + 7, parcours 13.

#### 37. Les trois grilles (`trois_grilles`)

Un levier ouvre trois grilles au bout du parcours ; elles se referment l'une après l'autre. On recommence pour mieux faire.

- **Réussi quand** : La grille atteinte est la médaille : bronze, argent ou or, chacune avec sa récompense gardée.
- **Mécaniques** : `lever`, `door`, `conveyor`, `boost_pad`, `energy_orb`, `circuit`
- **À construire** : rien pour jouer ; moyen pour garder et montrer la médaille : la mémoire des salles
- **Variantes** : (a) La course : aller vite, proprement. (b) La cueillette : toucher toutes les étoiles avant la fermeture, dans l'ordre qu'on veut. (c) L'aller-retour : le levier est au fond, le chemin du retour n'est pas celui de l'aller.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal. **Pas de sens** : Seuil.
- **Récompense** : bronze 5 éclats, argent une clé, or un fragment de réceptacle. **Durée** : 4 min. **Fréquence** : rare. **Tension** : 3.
- **Ce qui le distingue** : La seule salle qu'on refait pour le plaisir ; toujours facultative.
- *Vient de* : exploration 11.

#### 38. L'épreuve du pouvoir (`epreuve_du_pouvoir`)

Un parcours pensé pour un seul pouvoir, celui de la région. Le geste est répété, varié, puis combiné au saut.

- **Réussi quand** : La porte du fond s'ouvre, le trésor est derrière.
- **Mécaniques** : `power_unlock`, `power_gate`, `grapple_point`, `updraft`, `receptor`, `door`, `circuit`
- **À construire** : rien ; un tracé à écrire par pouvoir (petit chacun)
- **Variantes** : (a) La leçon : juste après le sanctuaire, trois passages sans danger. (b) Sans toucher terre : le pouvoir enchaîné, avec la règle du sol interdit. (c) Le détournement : le pouvoir sert à autre chose que son usage évident.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil.
- **Récompense** : coffre de fer ou de cristal, éclats pour la leçon. **Durée** : 4 min. **Fréquence** : rare. **Tension** : 2.
- **Ce qui le distingue** : Si la salle se passe sans le pouvoir, ce n'est pas ce type.
- *Vient de* : parcours 14.

### Salles uniques

#### 39. Le grand repère (`grand_repere`)

Découvrir une salle dessinée à la main, unique au monde, et y faire la chose qu'on ne fait que là.

- **Réussi quand** : Le lieu répond : il s'ouvre, s'éteint ou se met en marche.
- **Mécaniques** : `flash_vine`, `clock_hand`, `hour_clock`, `tide`, `mini_planet`
- **À construire** : rien pour une salle d'une ou deux cases de large ; moyen (une fois) pour les salles hautes ; une fonction écrite à la main par salle
- **Variantes** : (a) Racines, l'arbre creux : le grimper de l'intérieur. (b) Cité, la grande horloge : passer sur les aiguilles à la bonne heure. (c) Lacs, le barrage : vider le lac pour visiter le fond.
- **Régions** : Le Seuil, Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : aucune.
- **Récompense** : relique ou réceptacle. **Durée** : 7 min. **Fréquence** : unique. **Tension** : 2.
- **Ce qui le distingue** : Jamais tiré au hasard : c'est de lui qu'on dit « près de l'horloge ».
- *Vient de* : exploration 12.

#### 40. L'antre du gardien (`antre_du_gardien`)

Affronter le gardien de la région dans une arène faite pour lui. On apprend ses attaques, puis on s'en sert.

- **Réussi quand** : Le gardien est vaincu pour toujours ; sa récompense paraît.
- **Mécaniques** : `combat_zone`, `enemy`, `door`, `heart_container`, `camera_zone`
- **À construire** : rien pour l'arène fermée (déjà livrée aux Racines) ; un gardien et son arène par région
- **Variantes** : (a) L'arène fermée : celle des Racines, livrée. (b) L'arène à étages : le gardien change de niveau, il faut le suivre. (c) Le terrain est l'arme : la mécanique de la région sert à le découvrir.
- **Régions** : Les Racines suspendues, Les Conduits, Les Sables creux, La Forge noyée, Les Lacs du dessous, La Cité des engrenages, Les Jardins à l'envers, Les Galeries de poussière, L'Archipel des lunes, Le Ciel des épaves, Les Cavernes de cristal, Le Cœur de l'Outremonde. **Pas de sens** : Seuil.
- **Récompense** : une forme, un plan ou une clé. **Durée** : 8 min. **Fréquence** : unique. **Tension** : 3.
- **Ce qui le distingue** : Un par région ; seul combat à plusieurs phases.
- *Vient de* : existant (`room_antre`).

#### 41. La tresse (`tresse`)

Deux types déjà connus, venus de deux régions, sont noués dans la même salle : chaque moitié ouvre l'autre. On passe de l'un à l'autre sans arrêt.

- **Réussi quand** : Les deux bouts se rejoignent, la porte centrale s'ouvre.
- **Mécaniques** : `circuit`, `door`, `lever`, `pressure_plate`
- **À construire** : rien de plus que les deux types noués ; chaque tresse est dessinée à la main
- **Variantes** : (a) L'un ouvre l'autre : quatre étapes alternées, une énigme, un parcours, une énigme, un parcours. (b) L'un dans l'autre : régler l'eau pendant qu'on porte une caisse. (c) À rebours : on commence par la fin d'un type qu'on croit connaître.
- **Régions** : Le Cœur de l'Outremonde. **Pas de sens** : tout sauf le Cœur.
- **Récompense** : relique, réceptacle. **Durée** : 6 min. **Fréquence** : rare. **Tension** : 3.
- **Ce qui le distingue** : Seul type qui mêle deux gestes à égalité ; partout ailleurs, un geste commande.
- *Vient de* : nouveau (la règle « deux types mêlés » des énigmes).

### Formes et compagnons

#### 42. Dans la machine (`dans_la_machine`)

En Mini, le décor devient géant : galeries d'une case, sauts plus bas, un coup coûte deux cœurs. On se faufile et on évite tout.

- **Réussi quand** : La sortie est de l'autre côté du mur que Nova normale ne pouvait que regarder.
- **Mécaniques** : `solid`, `pipe`, `gear`, `spikes`, `lever`
- **À construire** : gros : le système des formes (déjà décidé, étape 3) ; la salle elle-même est petite
- **Variantes** : (a) Les coulisses : la même salle vue de l'intérieur de ses murs. (b) Le mécanisme : débloquer de l'intérieur une machine vue de l'extérieur. (c) Le mauvais moment : reprendre sa taille au bon endroit, pas avant.
- **Régions** : Les Conduits, La Cité des engrenages. **Pas de sens** : première visite des Racines, sinon comme promesse visible.
- **Récompense** : coffre, salle cachée. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : Seul type où tout le reste devient trop grand.
- *Vient de* : parcours 15a.

#### 43. La salle ensevelie (`salle_ensevelie`)

En Foreuse, creuser sa propre route dans la terre meuble vers une salle dont on ne voit que des indices. Chaque galerie reste : on dessine le chemin.

- **Réussi quand** : La galerie débouche dans la salle enterrée.
- **Mécaniques** : `solid`, `shard`, `light`
- **À construire** : gros : la forme Foreuse et la terre meuble (aucun type du moteur aujourd'hui)
- **Variantes** : (a) Le sondage : des lueurs sous le sable indiquent où creuser. (b) Ce qui tombe : creuser sous une caisse ou une créature la fait descendre. (c) La terre comptée : on ne peut creuser que tant de cases avant de revenir à l'air.
- **Régions** : Les Sables creux. **Pas de sens** : toutes les régions sans terre meuble.
- **Récompense** : clé de région, coffre, relique. **Durée** : 5 min. **Fréquence** : courant. **Tension** : 1.
- **Ce qui le distingue** : Le seul type où le joueur fabrique le chemin.
- *Vient de* : nouveau (forme Foreuse de la maquette), repris de parcours 15.

#### 44. La grande casse (`grande_casse`)

En Géante, tout ce qu'on touche se brise, mais on saute peu. On choisit quoi casser pour se garder un escalier.

- **Réussi quand** : Le barrage cède, ou la dernière corniche tient encore.
- **Mécaniques** : `cracked_wall`, `solid`, `enemy`
- **À construire** : gros : la forme Géante ; puis petit : murs et sols fissurés sensibles à son pas
- **Variantes** : (a) L'escalier fragile : casser dans le mauvais ordre coupe la route (tout revient en sortant). (b) Le barrage : ouvrir la voie de l'eau pour la salle d'après. (c) La piétineuse : les créatures fuient, on les pousse là où elles servent.
- **Régions** : Les Racines suspendues, La Forge noyée, Les Lacs du dessous. **Pas de sens** : Seuil, Conduits, Archipel.
- **Récompense** : coffre en fer, passage. **Durée** : 3 min. **Fréquence** : régulier. **Tension** : 1.
- **Ce qui le distingue** : La force est facile, c'est la retenue qui est difficile.
- *Vient de* : parcours 15b.

#### 45. Passer inaperçu (`passer_inapercu`)

En Ombre, avancer lentement sous les yeux des gardes et à travers les grilles, en évitant la lumière. On observe, on attend, on glisse.

- **Réussi quand** : Nova reprend corps de l'autre côté de la grille.
- **Mécaniques** : `light`, `laser`, `enemy`, `door`
- **À construire** : gros : la forme Ombre ; plus moyen : un regard des ennemis (aucun champ de vision trouvé dans le moteur) et la lumière qui fait fondre
- **Variantes** : (a) Les îlots de noir : passer d'une ombre à l'autre entre deux balayages. (b) Le détour : les gardes tournent, on choisit derrière lequel marcher. (c) La main vide : l'Ombre ne prend rien ; il faut ouvrir depuis l'intérieur puis revenir en Nova.
- **Régions** : La Cité des engrenages, Les Galeries de poussière, Les Cavernes de cristal. **Pas de sens** : Seuil, Racines.
- **Récompense** : clé, coffre de cristal. **Durée** : 4 min. **Fréquence** : régulier. **Tension** : 2.
- **Ce qui le distingue** : On gagne en étant lent ; « Pas un bruit » se joue sur des dalles, ici sur des regards.
- *Vient de* : parcours 15 (Ombre).

#### 46. Les huit corps (`huit_corps`)

Une salle qu'aucune forme ne traverse seule : on change de corps plusieurs fois, au bon endroit et dans le bon ordre.

- **Réussi quand** : Le dernier passage n'accepte que la forme qu'on a su garder pour la fin.
- **Mécaniques** : `solid`, `liquid`, `current`, `gravity_zone`, `cracked_wall`
- **À construire** : gros : les huit formes
- **Variantes** : (a) L'enchaînement : une forme par tronçon, sans arrêt. (b) Le choix : deux formes au plus pour toute la salle ; lesquelles ? (c) Le relais : ce qu'une forme ouvre ne reste ouvert que pour la suivante.
- **Régions** : Le Cœur de l'Outremonde. **Pas de sens** : tout sauf le Cœur.
- **Récompense** : relique, morceau de la fin. **Durée** : 7 min. **Fréquence** : régulier. **Tension** : 3.
- **Ce qui le distingue** : Partout ailleurs une salle attend une forme ; ici elle les attend toutes.
- *Vient de* : nouveau (« Les 8 formes » de la maquette).

#### 47. À quatre pattes (`a_quatre_pattes`)

Demander à son compagnon de rester sur une dalle pendant que Nova passe, ou suivre celui qui a senti quelque chose. Appeler, poster, rappeler.

- **Réussi quand** : La porte tenue par le compagnon laisse passer Nova ; il la rejoint.
- **Mécaniques** : `pressure_plate`, `door`, `solid`, `laser`
- **À construire** : moyen, après les compagnons : un ordre « reste / viens » qui passe par les entrées, et le compagnon compté sur une dalle
- **Variantes** : (a) La sentinelle : il tient la dalle. (b) Le flair : l'éclaireur montre le bon mur parmi cinq. (c) Le bouclier : il pare le rayon pendant qu'on avance derrière lui.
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
| 2 | Même variante : au moins six passages entre deux salles du même type et de la même variante. | même parcours, profondeur 5, sur la paire (type, variante) |
| 3 | Signature : un type + une variante + une mécanique de région ne revient pas plus de 2 fois dans la région. Changer la taille, le miroir ou les créatures ne compte pas comme du neuf. (Halte, étal et passage retour exceptés.) | compteur sur le triplet (région, type, variante, mécanique) ; `assert <= 2` |
| 4 | Part : aucun type au-dessus de 12 % des salles de sa région, aucune variante au-dessus de 5 %. | compte par région, divisé par le nombre de salles |
| 5 | Diversité : au moins 18 types différents par région (8 au Seuil, 15 au Cœur). | taille de l'ensemble des types de la région |
| 6 | Exclusifs : au moins 2 types signature par région, présents dans 3 régions au plus (le Cœur, qui mélange tout, ne compte pas ; l'étal est la seule exception, 2 par région hors du Seuil). | ensemble des régions où le type signature est présent |
| 7 | Nouveauté : sur le chemin le plus court entre l'entrée d'une région et n'importe quelle salle, cinq salles de suite contiennent toujours une signature jamais vue plus tôt sur ce chemin ; pendant les 24 premières, un type jamais vu dans la région au moins toutes les 4 salles. | plus court chemin entrée → salle, fenêtre glissante de 5 (signatures) et de 4 (types) |
| 8 | Rythme : chaque type porte une tension de 0 à 3. Jamais deux salles de tension 3 côte à côte, une salle de tension 0 ou 1 au moins toutes les 4 salles, une halte juste avant chaque gardien. | table des tensions par type ; voisins directs, puis fenêtre de 4 sur les mêmes chemins ; voisins de l'antre |
| 9 | Apprendre avant de compliquer : la première salle d'un type dans une région est sa variante la plus simple, sans danger mortel ; chaque mécanique de région apparaît seule avant d'être combinée. | ordre par distance à l'entrée : la première occurrence a la variante 1 et le drapeau `mortelle` faux |
| 10 | Deux mécaniques au plus par salle : une qui commande, une qui complique (les tresses du Cœur exceptées). | liste `mecanique` de la salle, longueur 2 au plus |
| 11 | Repères : au moins une salle dessinée à la main (grand repère, antre, champion, leçon de pouvoir) par tranche de 30 salles d'une région. | compte des salles faites à la main ≥ salles de la région / 30 |
| 12 | Aucune salle vide : toute salle a un but écrit et quelque chose à prendre, à ouvrir ou à apprendre ; des éclats posés sur des branches ne sont pas un but. | champ `recompense` non vide et type connu ; un modèle « sans but » n'existe plus dans la liste des nouvelles salles |
| 13 | Récompense : jamais la même deux salles de suite sur un chemin ; toute impasse finit par une récompense gardée ou un raccourci. | récompenses de deux voisines sur les mêmes chemins ; salles à un seul lien |
| 14 | Combat : pas d'arène à vagues sur un sol fixe ; au plus 3 salles de combat sur 10 ; au moins 6 passages entre deux salles qui enferment Nova. | part de la famille ; distance entre salles qui ferment des portes |
| 15 | Créatures : jamais deux fois la même troupe dans une région ; chaque créature apparaît d'abord seule. | multiensemble des créatures de chaque salle, comparé dans la région |
| 16 | Jamais bloqué : une énigme garde un trésor, pas le passage ; toute salle se retraverse et se retente ; tout trésor sous verre a sa réponse quelque part dans le monde. | `routesFrom` du test actuel avec les portes FERMÉES (`closedDoors`, à exposer) pour les passages ; ouvertes pour les trésors ; pouvoir ou clé demandés, présents dans le monde |
| 17 | Salle cachée : c'est une place, pas un type ; elle suit les mêmes règles et n'a jamais le type de la salle qui la cache. | type de la salle cachée comparé à celui de sa salle mère |

**Où c'est fait** : `tools/levelgen/outremonde_salles.py` (`interdit`, `verifier`) ; ce qui est jugé, affiché ou laissé à l'auteur est dans la section 9, « Ce que le tirage décide ». Quand une salle ne trouve pas de type, on écrit une variante, on ne relâche pas la règle.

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

**Le Seuil** (Ta base ; Boutiques ; Téléporteurs) : 8 types, 40 salles conseillées. Signatures : L'étal, Le chantier abandonné. Aucun combat. Les Téléporteurs donnent la « porte jumelle » du passage retour ; la base donne les chantiers ; les boutiques, les étals.

**Les Racines suspendues** (Lianes ; Sous-plateformes ; Salles dans les troncs) : 30 types, 230 salles conseillées. Signatures : Le voyage suspendu, Le fuyard. Lianes : elles poussent et fanent (`flash_vine`), elles portent (`zipline`, `pendulum`). Sous-plateformes : le sol interdit et la salle-piège (la Bogue qui charge dans le vide). Troncs : les caches et l'arbre creux.

**Les Conduits** (Tuyaux ; Courants d'air ; Passages d'une case) : 29 types, 220 salles conseillées. Signatures : Le dédale des tuyaux, Dans la machine. Tuyaux : le dédale et le toboggan du retour. Courants d'air : puits au vent de travers, colonnes d'air à levier. Passages d'une case : Mini dans la machine.

**Les Sables creux** (Terre meuble ; Salles enterrées ; Sables mouvants) : 25 types, 205 salles conseillées. Signatures : La salle ensevelie, La piste d'élan. Terre meuble : la salle ensevelie, et des murs qui mentent à creuser. Sables mouvants (à construire, sinon `slow_zone`) : le sol interdit et la fuite. La Boule transforme la piste d'élan.

**La Forge noyée** (Lave montante ; Tapis roulants ; Sols fissurés) : 26 types, 205 salles conseillées. Signatures : La longue mèche, La salle-piège. Lave montante : la montée aux trousses, la coulée de la salle-piège, le gué de lave. Tapis roulants : portes à chrono où le sol freine, caisses emportées. Sols fissurés : la mèche et l'arène qui s'ouvre.

**Les Lacs du dessous** (Eau profonde ; Courants ; Glace) : 23 types, 190 salles conseillées. Signatures : L'eau à la bonne hauteur, La grande casse. Eau profonde : les deux hauteurs d'eau. Courants : le delta, puis les raccourcis du Poisson. Glace : appuis qui fondent (`melt_ice`) dans le sol interdit. Le barrage s'ouvre en Géante.

**La Cité des engrenages** (Portes à chrono ; Plateformes au rythme ; Circuits) : 28 types, 225 salles conseillées. Signatures : Au pas de la mesure, À deux avec soi-même. Portes à chrono : le relais à trois tronçons. Plateformes au rythme : question et réponse, l'aiguille. Circuits : bascules, dalles, l'écho qui tient la porte.

**Les Jardins à l'envers** (Gravité inversée ; Fleurs-ressorts ; Pluie qui monte) : 26 types, 195 salles conseillées. Signatures : La tête en bas, Le code des cristaux. Gravité inversée : la tête en bas, l'arène qui bascule. Fleurs-ressorts : `bud` et `bounce_pad` dans l'éclosion et le sol interdit. Le code est écrit à l'envers. Pluie qui monte : un `updraft` à grande largeur.

**Les Galeries de poussière** (Le noir ; Lanternes ; Nuages de poussière) : 25 types, 185 salles conseillées. Signatures : Les lueurs perdues, Celle qui te suit. Le noir : les lueurs, le fil d'étoiles, la garde qu'on entend. Lanternes : elles élargissent la vue sans changer les salles. Nuages : ralentissent la fuite (`slow_zone`).

**L'Archipel des lunes** (Mini-planètes ; Grands sauts ; Vide) : 18 types, 150 salles conseillées. Signatures : Le tour des lunes, Le grand puits. Mini-planètes : les tours. Grands sauts : puits au Planeur. Vide : jumeaux sur deux lunes, dédale de portails. Peu de types s'y prêtent : c'est la région la plus pauvre du catalogue.

**Le Ciel des épaves** (Vaisseaux échoués ; Vent ; Hauteurs) : 24 types, 190 salles conseillées. Signatures : Le convoi, À contre-courant. Vaisseaux échoués : nacelles, cales à butin piégé, chantiers. Vent : le vent de côté sur chaque saut. Hauteurs : gares de tyroliennes et belvédères.

**Les Cavernes de cristal** (Blocs de couleur ; Murs de cristal ; Lasers) : 26 types, 205 salles conseillées. Signatures : Rouge ou bleu, Passer inaperçu. Blocs de couleur : rouge ou bleu. Murs de cristal : trésors sous verre au Dash. Lasers : caisse-bouclier, pluie de rayons, îlots de noir de l'Ombre.

**Le Cœur de l'Outremonde** (Toutes les mécaniques ; Les 8 formes) : 17 types, 60 salles conseillées. Signatures : La tresse, Les huit corps. Rien de neuf à apprendre : tout est noué. Les deux tiers des salles sont des tresses ou des salles aux huit corps, dessinées à la main.

## 5. Le compte honnête

**Ce que le catalogue contient vraiment**

- 47 types × 3 variantes = **141 façons de jouer** différentes dans la main ;
- 305 couples type-région ;
- au plus **environ 1 200 signatures** (type + variante + mécanique de région), en comptant 3 mécaniques compatibles pour un type courant, 2 pour un régulier, 1 pour un rare. C'est un plafond : certaines combinaisons ne marcheront pas. Si un quart tombe, il en reste environ 900.
- Les créatures changent le combat, pas la chose à faire : je ne les multiplie pas.

| | 6 000 salles | 2 300 salles |
|---|---|---|
| Chaque signature revient | 5 fois | 2 fois |
| Chaque façon de jouer revient | 43 fois | 16 fois, dans un autre lieu |

**Verdict : 6 000 salles, non.** Avec ce catalogue, ce serait la répétition redoutée, moins visible qu'avec cinq modèles, mais réelle. **2 300 salles**, dont 400 cachées et 550 grandes, est ce que les règles 3 et 4 laissent placer.

**Les heures** (estimations, aucune mesure)

| Poste | Calcul | Heures |
|---|---|---|
| Salles d'une case | 1 750 × 3 min | 88 |
| Grandes salles en trois temps (2 à 4 cases) | 550 × 8 min | 73 |
| Retours avec une forme, un pouvoir ou une clé | 600 × 4 min | 40 |
| Gardiens, boss cachés, essais | | 17 |
| Trajets, vies perdues, recherche des caches | un quart en plus | 50 |
| Base, compagnons, collections, médailles | | 25 |
| **Total** | | **environ 290, arrondi à 300** |

La moyenne des durées de mes fiches est de 3 minutes par salle, essais compris : à elles seules, 2 300 salles ne font que 115 heures. Ce sont les grandes salles et les retours qui portent le reste.

**Et 500 heures ?** Au même rythme, il faudrait environ 4 200 salles et 2 100 signatures, soit cinq variantes par type au lieu de trois. C'est faisable, en ajoutant des variantes région après région. Étirer le catalogue actuel jusqu'à 500 heures ne l'est pas sans lasser. Avant de promettre un chiffre : jouer 40 salles des nouveaux types et chronométrer.

**Limite technique** : le monde est chargé en entier (59 salles, 3 334 objets). Des centaines de salles demandent d'abord le chargement par morceaux.

## 6. L'ordre de construction

### a) Tout de suite, sans toucher au moteur, dans les Racines et les Conduits

31 types. Les huit premiers, dans l'ordre : **La porte qui se referme**, **Le sol interdit**, **La constellation**, **Le butin piégé**, **La salle-piège**, **Les portes en bascule**, **La caisse porteuse**, **Le mur qui ment**. Leviers, dalles, caisses, embuscades, courses et secrets : huit gestes différents, avec les créatures des Racines et des objets déjà posés dans un niveau livré (sauf la balance du contrepoids, à essayer d'abord).

Ensuite : Le danger aux trousses, Le grand puits, Le voyage suspendu, Le convoi, La piste d'élan, Au pas de la mesure, À contre-courant, L'arène qui se transforme, Pas un bruit, Tenir bon, Le code des cristaux, La longue mèche, Le dédale des tuyaux, L'eau à la bonne hauteur, Le trésor sous verre, Les lueurs perdues, La halte, L'étal, Le passage retour, Les trois grilles, L'épreuve du pouvoir, Le grand repère, L'antre du gardien.

À savoir avant de poser la première :
- **Un test refuserait Le champion** (`tests/test_outremonde.cpp`) : le nombre de créatures `boss` doit égaler le nombre d'antres. À élargir en même temps (petit).
- **Le contrôle d'accès des tests** ne connaît pas les tyroliennes, canons, pendules, petites planètes, courants, marées, la gravité, ni les trajets de plateformes : un trésor gardé atteint seulement par eux serait déclaré hors d'atteinte. En attendant, poser au bout un accès que le contrôle comprend, ou lui apprendre ces objets (`accessOf`).
- **Jamais livrés, donc une salle d'essai d'abord** : `thorn_wall`, `pendulum`, `cannon`, `boost_pad`, `current`, `tide`, `gravity_zone`, `mini_planet`, `balance`.
- **Coffres et clés** livrés sont figés dans `LIVRES` (`tools/levelgen/outremonde_om_objets.py`) : à chaque livraison, y copier l'entrée affichée par le générateur avant `--freeze`. `python3 tools/levelgen/outremonde_essai.py` vérifie qu'une salle ajoutée ne déplace rien.
- `targets` n'est pas renommé par le générateur : un levier vise une porte, jamais un objet gardé.

### b) Les ajouts, du plus rentable au moins rentable

| | Quoi | Taille | Débloque ou améliore |
|---|---|---|---|
| 1 (fait) | La fiche de chaque salle et son contrôle : champs `type`, `variante`, `mecanique`, `tension`, `recompense`, plus deux marques (« mortelle », « ferme ses portes »), à côté de `kind`, tirage qui regarde les voisines, 17 vérifications ; deux tests du monde à élargir (récompense cachée montrée par autre chose qu'un gardien ; plus d'un boss par région). Aucun code de jeu. | petit | La constellation, Les lueurs perdues, Le champion |
| 2 (fait, sauf la médaille) | La mémoire des salles réussies : porte, levier, embuscade restent acquis (section 9, « La fin d'une salle »). | moyen | Le passage retour, L'arène qui se transforme, Tenir bon, Les trois grilles, Les portes en bascule, Le code des cristaux, La caisse porteuse, La longue mèche, Le dédale des tuyaux, Pas un bruit, Le chantier abandonné |
| 3 | Des créatures à rôle, région par région : chef, nid, jumeaux, craintive, champion, ombre. Le moteur sait jouer 14 mécaniques d'ennemis qu'aucune créature livrée n'emploie ; il manque les données et les dessins, déjà prévus dans le bestiaire. | petit | La tête de la meute, Le fuyard, Le champion, Celle qui te suit |
| 4 | Couleurs et clés limitées à leur salle ou à leur région, par une propriété de l'Outremonde pour ne pas changer la campagne. | petit | Rouge ou bleu, Le trésor sous verre |
| 5 (fait) | Salles hautes, larges ou carrées dans le générateur (section 9, « Les formes »). | moyen | Le grand puits, Le danger aux trousses, Le convoi, Le voyage suspendu, Le grand repère, L'antre du gardien |
| 6 | Retouches : pastille de lave éteinte quand la lave s'arrête, `current` qu'on allume et éteint, action `reset` transmise aux caisses, `light` qui s'allume, dormeurs visibles, Bombe du sac sur les murs fissurés. | petit | Le danger aux trousses, À contre-courant, La caisse porteuse, Les lueurs perdues, Pas un bruit, La longue mèche |
| 7 | Le contrôle d'accès des tests (`LevelAnalyzer`) apprend tyrolienne, canon, gravité, petites planètes et courants : aujourd'hui il ne les connaît pas et refuserait un trésor gardé qu'on n'atteint que par eux. | moyen | Le voyage suspendu, La tête en bas, Le tour des lunes, La piste d'élan, À contre-courant |
| 8 | Le chargement du monde par morceaux : ne débloque aucun type, mais obligatoire avant quelques centaines de salles (tout le monde est chargé et parcouru à chaque pas). | gros | le nombre de salles |
| 9 | Les formes de Nova (étape 3), puis ce que chacune demande : terre meuble, pentes et loopings, regard des ennemis. | gros | Dans la machine, La salle ensevelie, La grande casse, Passer inaperçu, Les huit corps |
| 10 | Donner des objets à un lieu (après la base) : N objets du sac contre une salle réparée. | moyen | Le chantier abandonné |
| 11 | Poster son compagnon (après les compagnons) : ordre « reste / viens » par les entrées, compagnon compté sur une dalle. | moyen | À quatre pattes |

### c) Ce qui attend

- **Leur région** (moteur prêt) : La tête en bas (Jardins), Le tour des lunes (Archipel), À deux avec soi-même (Cité), La tresse (Cœur).
- **Les formes** : Dans la machine, La salle ensevelie, La grande casse, Passer inaperçu, Les huit corps.
- **La base** : Le chantier abandonné.
- **Les compagnons** : À quatre pattes.

Aucun de ces types ne doit être annoncé au joueur avant de marcher.

## 7. Décisions ouvertes

| Question | Retenu par défaut |
|---|---|
| Combien de salles ? | 2 300, dont 400 cachées, livrées région par région ; pas 6 000. Le compte monte seulement quand de nouvelles variantes arrivent. |
| Garde-t-on la promesse « 500 heures » ? | On annonce environ 300 heures, à confirmer en mesurant les Racines ; 500 redevient un but si l'on passe de 3 à 5 variantes par type. |
| Une salle réussie reste-t-elle réussie ? | Oui : portes ouvertes et embuscades finies pour toujours ; seules les petites créatures reviennent. |
| Une énigme peut-elle barrer le chemin principal ? | Non : elle garde un trésor. Exception : la mécanique d'entrée de la région, si l'on peut réessayer sans limite. |
| Des salles qui tuent d'un coup ? | Une seule variante (la montée devant la lave), 3 à 5 par région au plus, balise juste avant ; le puits et le noir ne tuent jamais d'un coup. |
| Affiche-t-on le nom du type à l'entrée ? | Non : la salle se comprend en la regardant. La carte montre une icône une fois la salle visitée, et une marque quand elle est réussie. |
| Que devient l'ancienne région des Racines ? | Ses 48 salles ordinaires livrées restent telles quelles (les sauvegardes nomment leurs éclats) ; les nouveaux types vont dans les salles ajoutées autour. |
| Les médailles des trois grilles comptent-elles pour « tout visiter » ? | Non : le bronze suffit pour marquer la salle ; l'argent et l'or sont pour le plaisir. |
| Combien de grandes salles ? | Une sur quatre (550), de deux à quatre cases, en trois temps ; les autres restent d'une case. |
| L'Archipel est pauvre (18 types) : on l'enrichit ou on le réduit ? | On le réduit à 150 salles plutôt que de répéter. |

## 8. Ce qui n'est pas vérifié

- Rien n'a été joué : confort, difficulté, durées, lisibilité.
- Le nombre de mécaniques compatibles par type (3, 2, 1) est une hypothèse ; la faisabilité des règles sur un vrai graphe de 200 salles aussi : aucun placement n'a été lancé.
- L'ordre imposé (« L'ordre des cloches ») vient d'un assemblage de circuits lu dans le code, jamais monté.
- Les formes, la base et les compagnons sont menés dans d'autres sessions ; leur code n'a pas été lu.
- Écart avec la maquette : la somme de ses 13 régions fait 4 750 salles, pas 4 800.

## 9. Écrire un type de salle

Tout se passe dans `tools/levelgen/outremonde_salles.py`. Un type du catalogue y est **une fonction**, `nom_du_type(K, R, v)` :
son nom est l'identifiant du catalogue, `K` donne les outils, `R` est la salle, `v` la variante (1 à 3). Elle bâtit la salle
**entière**, ou lève `K.Impossible("raison")` ; le tirage essaie alors un autre type. Deux modèles sont écrits et prouvés :
`halte` et `porte_qui_se_referme`.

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

* `depuis` : la livraison à partir de laquelle existe **chaque variante écrite** ; `(1, 1, 2)` = les variantes 1 et 2 à la
  livraison 1, la 3 à la 2. La livraison à venir est `len(DELIVERED)` dans `outremonde.py`.
* `tension` : 0 repos, 1 calme, 2 effort, 3 pression (elle est dans la fiche du type, plus haut). `combat=True` pour les
  salles de combat.
* `forme="haute"` ou `forme="large"` : ce type demande au moins deux cases dans ce sens (voir « Les formes »).
* À l'import, le fichier vérifie que l'identifiant est au catalogue (`docs/media/outremonde_salles.json`) et prévu dans la
  région. La fréquence est lue là : ne rien recopier. Un type `unique` (le grand repère, l'antre) n'est jamais tiré : rien ne le
  place encore.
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
| Récepteur | `L.receptor(x, yg, cibles)` | `activate`, `deactivate` | demande un tir : vérifier que la région en donne un |
| Récompenses | `L.shard`, `L.shards_line(x0, y0, x1, y1, n)`, `L.heart(x, y)`, `L.orb("energy_orb", x, y)`, `L.obj("om_objet", [px, 16, 16], props={"objet": "fiole", "n": 1})`, `L.obj("om_coffre", [px, 32, 32], props={"sorte": "bois", "butin": [["eclat", 20]]})` | `collected` | l'orbe d'énergie revient à chaque visite, le reste jamais. Objets : ceux marqués `"pret": true` dans `data/outremonde/objets.json` |
| Texte | `L.sign(x, yg, texte)`, `L.secret(x0, y0, x1, y1, texte)` | rien | à traduire |

**Ce que Nova sait faire** : 10 × 22 pixels, 3 cœurs, 9,4 tuiles par seconde ; saut 3,6 tuiles, double saut 6,4, triple 9,1 ; Dash 4,3.
`K.zone(R.id)` à `None` : exiger seulement le double saut. Derrière un mur de cristal : le Dash en plus. Le Triple saut n'est jamais que pour un bonus.

### Ce que le tirage décide

Pour chaque salle ordinaire d'une livraison 1 ou plus, de la plus proche du Seuil à la plus lointaine : les types de la région
qui existent à sa livraison, tirés selon leur fréquence (courant 18, régulier 10, rare 5 ; unique : jamais), ceux qui demandent
une grande salle d'abord s'ils en ont une, écartés si une
règle l'interdit **ici**, essayés l'un après l'autre. Aucun ne va : un des anciens modèles (`ARCHETYPES`), compté et affiché.
Les distances se comptent en passages.

| Règle | Au tirage et à la vérification |
|---|---|
| 1 | jamais le même type à 2 passages ou moins |
| 2 | jamais la même variante à moins de 6 passages |
| 3 | une signature (type, variante, mécanique) 2 fois au plus ; halte, étal et passage retour exceptés |
| 4 | un type : 12 % des salles de la région au plus (et 18, 10 ou 5 salles selon sa fréquence) ; une variante : 5 % |
| 8 | pas deux salles de tension 3 côte à côte ; jamais 4 salles de tension 2 ou 3 de suite |
| 9 | la première salle d'un type est sa variante 1, non mortelle. « Première » : par livraison, puis par profondeur dans l'arbre des salles ; une boucle peut mener plus tôt à une autre |
| 12 | une fiche, et la récompense annoncée présente |
| 13 | pas la même récompense que la salle d'à côté ; une impasse a une récompense |
| 14 | 3 salles de combat sur 10 au plus ; 6 passages entre deux salles qui enferment (l'antre compte) ; pas de vagues sur un sol fixe |
| 16 | portes fermées, tous les passages se rejoignent : une énigme garde un trésor, jamais le passage |
| 5, 6 | affichées ; exigées (18 types, 2 exclusifs) à partir de 150 salles typées dans la région |
| 7, 11, 15 | affichées seulement : suites sans rien de neuf, repères, troupes de créatures répétées |

Les règles 10 (deux mécaniques au plus) et 17 (salles cachées), la fin de la 9 (chaque mécanique d'abord seule) et le reste de
la 15 ne sont pas jugées : à l'auteur d'y veiller. **La halte** n'est pas tirée : elle vient avec sa balise. Elle échappe aux
règles 2 et 4 et à l'impasse de la 13 ; une variante déjà vue à moins de 6 passages passe seulement après les autres.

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

`tout` contrôle chaque salle typée et sort en erreur s'il manque une preuve : **l'accès** (les passages se rejoignent sans rien
ouvrir, tout ce qui est gardé est atteint en ouvrant), **le solveur** (`cosmic_tas`, le vrai jeu) d'un passage à l'autre dans les deux
sens, **les preuves déclarées**, puis **les `sans`**. Une salle ordinaire se prouve aussi, si `--salles` la nomme : traverser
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
* Des créatures à tuer hors d'une arène se prouvent en les mettant dans une `combat_zone` (`remplace`). Une embuscade se prouve
  avec `mode="NO_DEATH"`.
* `marge` raccourcit toutes les `duration` de la salle, pas le `delay` d'un événement.
* Trouvés seulement avec une étape : tyrolienne, clé de couleur, levier dans le dos. Jamais passés au solveur : trajets à plusieurs
  arrêts, zone de gravité, tapis, laser, récepteur, dormeurs, gardien complet.
* Le solveur ne voit ni coffre ni marchand ; un `om_objet` y est un éclat du même nom.
* Le budget est en temps d'horloge (2 minutes par course) : sur une machine chargée, relancer avec `--fils 1` ou `--budget 5`.
* L'outil prévient quand le solveur n'a pas la simulation du jeu : recompiler `cosmic_tas`, puis refaire l'arbre.

Pour voir son type dans beaucoup de salles, retirer dans l'arbre d'essai les règles 1 à 4 (`K.interdit`). Mesuré sur les 59 salles
livrées : 154 trajets de porte à porte, tous trouvés, en 11 minutes.

**La liste avant de rendre un type** : une `K.fiche`, une fin si la salle garde quelque chose derrière une porte, une preuve du trésor
depuis chaque passage, une avec `marge=0.7` par chrono, un `K.sans` par serrure, `K.calme` sur les commandes, `tout` à 0 manque, et
les tests C++ sur le monde de l'arbre, où seul celui d'`outremonde_kept.txt` échoue (il attend la livraison) :
`SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy $S/essai/bin/cosmic_tests "outremonde"` (`arbre` copie aussi `cosmic_tests`).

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

---

[← Retour à L'Outremonde](OUTREMONDE.md)
